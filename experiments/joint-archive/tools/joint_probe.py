#!/usr/bin/env python3
"""Track R1 joint run-level probe: signal + basecalls + quality.

Measures, on a pod5 + matching FASTQ pair (UUID match):
  1. Quality entropy H(Q), H(Q|prevQ), and MI(Q; base / runlen / signal chunk
     features). Signal chunk features are 12-sample chunks aligned nominally at
     12 samples/base (mean, std, mean |diff|), quantized to 8 levels (q8).
  2. Signal chunk-mean predictability from the basecall k-mer context
     (K=6, offset=2, 12-sample chunks): held-out-by-read R^2, Gaussian entropy
     reduction, and empirical histogram entropy of y vs residual.
  3. A ledger comparing the joint projection against the best separate codecs.

The probe is read-only over the inputs and writes one JSON result file.
"""
import argparse
import json
import math
import os
import random
import sys

import numpy as np
import pod5

BASE_MAP = {"A": 0, "C": 1, "G": 2, "T": 3}
QMAX = 94


def parse_fastq(path):
    recs = {}
    with open(path, "rb") as f:
        while True:
            h = f.readline()
            if not h:
                break
            seq = f.readline().rstrip(b"\r\n")
            plus = f.readline()
            qual = f.readline().rstrip(b"\r\n")
            if not h.startswith(b"@") or not plus.startswith(b"+"):
                raise ValueError("malformed FASTQ record")
            uid = h[1:37].decode("ascii", "ignore")
            recs[uid] = (seq.decode("ascii", "ignore"), qual)
    return recs


def entropy_from_counts(counts):
    c = np.asarray(counts, dtype=np.float64)
    tot = c.sum()
    if tot <= 0:
        return 0.0
    p = c[c > 0] / tot
    return float(-(p * np.log2(p)).sum())


def cond_entropy(joint):
    """joint[a, b] counts -> H(b | a)."""
    j = np.asarray(joint, dtype=np.float64)
    rs = j.sum(axis=1, keepdims=True)
    tot = j.sum()
    if tot <= 0:
        return 0.0
    p = j / tot
    pa = rs / tot
    out = 0.0
    nz = p > 0
    out = float(-(p[nz] * np.log2(p[nz] / np.broadcast_to(pa, p.shape)[nz])).sum())
    return out


def mi_from_joint(joint):
    j = np.asarray(joint, dtype=np.float64)
    tot = j.sum()
    if tot <= 0:
        return 0.0
    p = j / tot
    pa = p.sum(axis=1, keepdims=True)
    pb = p.sum(axis=0, keepdims=True)
    nz = p > 0
    return float((p[nz] * np.log2(p[nz] / (pa @ pb)[nz])).sum())


def quantize8(x, lo=None, hi=None):
    """Quantize to 8 equal-width levels (0..7); q8 = 8-level feature bin."""
    x = np.asarray(x, dtype=np.float64)
    if x.size == 0:
        return np.zeros(0, dtype=np.int32)
    if lo is None:
        lo = float(x.min())
    if hi is None:
        hi = float(x.max())
    if hi <= lo:
        return np.zeros(x.size, dtype=np.int32)
    idx = ((x - lo) / (hi - lo) * 8.0).astype(np.int32)
    return np.clip(idx, 0, 7)


def quality_stats(recs, sig_feats):
    """Quality entropy/MI over all matched bases.

    sig_feats: dict uid -> (mean_q, std_q, noise_q) arrays of length covered
    bases (nominal 12 samples/base), or None if no signal.
    """
    q_counts = np.zeros(QMAX, dtype=np.int64)
    prev_joint = np.zeros((QMAX, QMAX), dtype=np.int64)
    base_joint = np.zeros((5, QMAX), dtype=np.int64)
    run_joint = np.zeros((33, QMAX), dtype=np.int64)
    feat_joint = {k: np.zeros((8, QMAX), dtype=np.int64) for k in ("mean", "std", "noise")}
    prev_feat_joint = {k: np.zeros((QMAX, 8, QMAX), dtype=np.int64) for k in ("mean", "std", "noise")}
    n_bases = 0
    n_covered = 0
    for uid, (seq, qual) in recs.items():
        q = np.frombuffer(qual, dtype=np.uint8).astype(np.int32) - 33
        n = len(q)
        if n == 0:
            continue
        n_bases += n
        q_counts += np.bincount(q, minlength=QMAX)[:QMAX]
        if n > 1:
            np.add.at(prev_joint, (q[:-1], q[1:]), 1)
        # base identity
        b = np.full(n, 4, dtype=np.int32)
        sb = np.frombuffer(seq.encode("ascii"), dtype=np.uint8)
        for ch, idx in BASE_MAP.items():
            b[sb == ord(ch)] = idx
        np.add.at(base_joint, (b, q), 1)
        # homopolymer run length (capped at 32)
        change = np.empty(n, dtype=bool)
        change[0] = True
        if n > 1:
            change[1:] = sb[1:] != sb[:-1]
        starts = np.maximum.accumulate(np.where(change, np.arange(n), 0))
        runlen = np.minimum(np.arange(n) - starts + 1, 32)
        np.add.at(run_joint, (runlen, q), 1)
        # signal chunk features (nominal 12 samples/base)
        if sig_feats is not None and uid in sig_feats:
            m, s, nz = sig_feats[uid]
            c = min(n, len(m))
            if c > 0:
                n_covered += c
                qc = q[:c]
                for name, arr in (("mean", m[:c]), ("std", s[:c]), ("noise", nz[:c])):
                    np.add.at(feat_joint[name], (arr, qc), 1)
                    if c > 1:
                        np.add.at(prev_feat_joint[name], (qc[:-1], arr[1:], qc[1:]), 1)
    out = {
        "bases": int(n_bases),
        "covered_bases": int(n_covered),
        "H_Q": entropy_from_counts(q_counts),
        "H_Q_given_prevQ": cond_entropy(prev_joint),
        "MI_Q_base": mi_from_joint(base_joint),
        "MI_Q_runlen": mi_from_joint(run_joint),
    }
    for name in ("mean", "std", "noise"):
        out[f"MI_Q_sigchunk_{name}_q8"] = mi_from_joint(feat_joint[name])
        # H(Q | prevQ, feat) from the 3D joint (prevQ, feat, Q)
        j3 = prev_feat_joint[name]
        # flatten (prevQ, feat) -> Q
        out[f"H_Q_given_prevQ_sigchunk_{name}_q8"] = cond_entropy(j3.reshape(-1, QMAX))
    out["gain_prevQ_to_prevQ_sigchunk_mean"] = (
        out["H_Q_given_prevQ"] - out["H_Q_given_prevQ_sigchunk_mean_q8"]
    )
    out["gain_prevQ_to_prevQ_sigchunk_std"] = (
        out["H_Q_given_prevQ"] - out["H_Q_given_prevQ_sigchunk_std_q8"]
    )
    out["gain_prevQ_to_prevQ_sigchunk_noise"] = (
        out["H_Q_given_prevQ"] - out["H_Q_given_prevQ_sigchunk_noise_q8"]
    )
    return out


def kmer_code(seq_bytes, i, k, offset):
    code = 0
    start = i - offset
    if start < 0 or start + k > len(seq_bytes):
        return -1
    for j in range(start, start + k):
        v = BASE_MAP.get(chr(seq_bytes[j]))
        if v is None:
            return -1
        code = (code << 2) | v
    return code


def kmer_analysis(pod5_path, recs, max_bases, full_prefix, k, offset, chunk, lam, seed, test_frac, single_read):
    n_ctx = 1 << (2 * k)
    rng = random.Random(seed)
    uids = sorted(recs.keys())
    rng.shuffle(uids)
    n_test = max(1, int(round(len(uids) * test_frac)))
    test_set = set(uids[:n_test])
    train_cnt = np.zeros(n_ctx, dtype=np.float64)
    train_sum = np.zeros(n_ctx, dtype=np.float64)
    test_cnt = np.zeros(n_ctx, dtype=np.float64)
    test_sum = np.zeros(n_ctx, dtype=np.float64)
    test_sum2 = np.zeros(n_ctx, dtype=np.float64)
    test_y_sum = 0.0
    test_y2_sum = 0.0
    test_n = 0
    covered_samples = 0
    covered_bases = 0
    reads_used = 0
    reads_full = 0
    single = {"train_cnt": np.zeros(n_ctx), "train_sum": np.zeros(n_ctx),
              "test_cnt": np.zeros(n_ctx), "test_sum": np.zeros(n_ctx),
              "test_sum2": np.zeros(n_ctx), "test_y_sum": 0.0, "test_y2_sum": 0.0, "test_n": 0}
    reader = pod5.Reader(pod5_path)
    for rec in reader.reads():
        uid = str(rec.read_id)
        if uid not in recs:
            continue
        seq, _ = recs[uid]
        sb = seq.encode("ascii")
        sig = rec.signal
        n_sig = len(sig)
        cov = min(len(sb), n_sig // chunk)
        if full_prefix:
            if cov != len(sb) or cov == 0:
                continue
            reads_full += 1
        else:
            cov = min(cov, max_bases)
        if cov <= offset + k:
            continue
        reads_used += 1
        covered_bases += cov
        covered_samples += cov * chunk
        # chunk means for the covered prefix
        arr = np.asarray(sig[: cov * chunk], dtype=np.float64).reshape(cov, chunk)
        y = arr.mean(axis=1)
        is_test = uid in test_set
        is_single = single_read is not None and uid == single_read
        # position split for single-read within-read check
        single_split = int(cov * 0.8) if is_single else 0
        for i in range(offset, cov - (k - offset)):
            code = kmer_code(sb, i, k, offset)
            if code < 0:
                continue
            yi = y[i]
            if is_test:
                test_cnt[code] += 1
                test_sum[code] += yi
                test_sum2[code] += yi * yi
                test_y_sum += yi
                test_y2_sum += yi * yi
                test_n += 1
            else:
                train_cnt[code] += 1
                train_sum[code] += yi
            if is_single:
                if i < single_split:
                    single["train_cnt"][code] += 1
                    single["train_sum"][code] += yi
                else:
                    single["test_cnt"][code] += 1
                    single["test_sum"][code] += yi
                    single["test_sum2"][code] += yi * yi
                    single["test_y_sum"] += yi
                    single["test_y2_sum"] += yi * yi
                    single["test_n"] += 1
    global_mean = train_sum.sum() / max(1.0, train_cnt.sum())
    pred = (train_sum + lam * global_mean) / (train_cnt + lam)
    # test metrics
    test_pred_sum = float((pred * test_cnt).sum())
    test_pred2_sum = float((pred * pred * test_cnt).sum())
    test_y_pred_sum = float((pred * test_sum).sum())
    sse = test_sum2.sum() - 2.0 * test_y_pred_sum + test_pred2_sum
    sst = test_y2_sum - (test_y_sum * test_y_sum) / max(1, test_n)
    r2 = 1.0 - sse / sst if sst > 0 else 0.0
    var_y = sst / max(1, test_n)
    var_res = sse / max(1, test_n)
    gauss_bits = 0.5 * math.log2(var_y / var_res) if var_res > 0 and var_y > 0 else 0.0
    # empirical histogram entropy of rounded y and rounded residual on test
    # (recompute per-context residual histogram from sufficient stats is not
    # possible; use the Gaussian estimate plus a direct pass for the single
    # read if requested. For the full test set we report the variance-based
    # estimate and the empirical entropy of y from its histogram.)
    # Empirical entropy of y on test: approximate via rounded y histogram
    # accumulated in a second pass would be expensive; instead compute from
    # the test set in the same loop is not stored. We store a histogram of
    # rounded y for test reads in a second lightweight pass below.
    res = {
        "reads_used": reads_used,
        "reads_full_prefix": reads_full,
        "covered_bases": int(covered_bases),
        "covered_samples": int(covered_samples),
        "test_samples": int(test_n),
        "train_samples": int(train_cnt.sum()),
        "contexts_seen_train": int((train_cnt > 0).sum()),
        "contexts_seen_test": int((test_cnt > 0).sum()),
        "global_mean": float(global_mean),
        "heldout_R2": float(r2),
        "var_y": float(var_y),
        "var_resid": float(var_res),
        "gauss_bits_per_sample": float(gauss_bits),
        "gauss_bytes_on_covered": float(gauss_bits * covered_samples / 8.0),
    }
    if single_read is not None and single["test_n"] > 0:
        gm = single["train_sum"].sum() / max(1.0, single["train_cnt"].sum())
        sp = (single["train_sum"] + lam * gm) / (single["train_cnt"] + lam)
        sse_s = single["test_sum2"].sum() - 2.0 * float((sp * single["test_sum"]).sum()) + float((sp * sp * single["test_cnt"]).sum())
        sst_s = single["test_y2_sum"] - single["test_y_sum"] ** 2 / single["test_n"]
        res["single_read"] = {
            "uuid": single_read,
            "test_samples": int(single["test_n"]),
            "heldout_R2": float(1.0 - sse_s / sst_s) if sst_s > 0 else 0.0,
            "var_y": float(sst_s / single["test_n"]),
            "var_resid": float(sse_s / single["test_n"]),
            "gauss_bits_per_sample": float(0.5 * math.log2((sst_s / single["test_n"]) / (sse_s / single["test_n"])))
            if sse_s > 0 and sst_s > 0 else 0.0,
        }
    return res


def empirical_entropy_pass(pod5_path, recs, max_bases, full_prefix, k, offset, chunk, lam, seed, test_frac):
    """Second pass: histogram entropy of rounded y and rounded residual on test."""
    n_ctx = 1 << (2 * k)
    rng = random.Random(seed)
    uids = sorted(recs.keys())
    rng.shuffle(uids)
    n_test = max(1, int(round(len(uids) * test_frac)))
    test_set = set(uids[:n_test])
    train_cnt = np.zeros(n_ctx, dtype=np.float64)
    train_sum = np.zeros(n_ctx, dtype=np.float64)
    reader = pod5.Reader(pod5_path)
    for rec in reader.reads():
        uid = str(rec.read_id)
        if uid not in recs or uid in test_set:
            continue
        seq, _ = recs[uid]
        sb = seq.encode("ascii")
        sig = rec.signal
        cov = min(len(sb), len(sig) // chunk)
        if full_prefix:
            if cov != len(sb) or cov == 0:
                continue
        else:
            cov = min(cov, max_bases)
        if cov <= offset + k:
            continue
        arr = np.asarray(sig[: cov * chunk], dtype=np.float64).reshape(cov, chunk)
        y = arr.mean(axis=1)
        for i in range(offset, cov - (k - offset)):
            code = kmer_code(sb, i, k, offset)
            if code < 0:
                continue
            train_cnt[code] += 1
            train_sum[code] += y[i]
    gm = train_sum.sum() / max(1.0, train_cnt.sum())
    pred = (train_sum + lam * gm) / (train_cnt + lam)
    y_hist = {}
    r_hist = {}
    reader = pod5.Reader(pod5_path)
    for rec in reader.reads():
        uid = str(rec.read_id)
        if uid not in recs or uid not in test_set:
            continue
        seq, _ = recs[uid]
        sb = seq.encode("ascii")
        sig = rec.signal
        cov = min(len(sb), len(sig) // chunk)
        if full_prefix:
            if cov != len(sb) or cov == 0:
                continue
        else:
            cov = min(cov, max_bases)
        if cov <= offset + k:
            continue
        arr = np.asarray(sig[: cov * chunk], dtype=np.float64).reshape(cov, chunk)
        y = arr.mean(axis=1)
        for i in range(offset, cov - (k - offset)):
            code = kmer_code(sb, i, k, offset)
            if code < 0:
                continue
            yi = y[i]
            ri = yi - pred[code]
            ky = int(round(yi))
            kr = int(round(ri))
            y_hist[ky] = y_hist.get(ky, 0) + 1
            r_hist[kr] = r_hist.get(kr, 0) + 1
    def hist_entropy(h):
        tot = sum(h.values())
        if tot == 0:
            return 0.0
        return float(-sum((c / tot) * math.log2(c / tot) for c in h.values() if c > 0))
    return {
        "empirical_H_y_bits": hist_entropy(y_hist),
        "empirical_H_resid_bits": hist_entropy(r_hist),
        "y_hist_bins": len(y_hist),
        "resid_hist_bins": len(r_hist),
    }


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--pod5", required=True)
    ap.add_argument("--fastq", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--max-bases", type=int, default=4000)
    ap.add_argument("--full-prefix", action="store_true")
    ap.add_argument("--chunk", type=int, default=12)
    ap.add_argument("--k", type=int, default=6)
    ap.add_argument("--offset", type=int, default=2)
    ap.add_argument("--lambda", dest="lam", type=float, default=10.0)
    ap.add_argument("--seed", type=int, default=0)
    ap.add_argument("--test-frac", type=float, default=0.2)
    ap.add_argument("--single-read", default=None)
    ap.add_argument("--skip-quality", action="store_true")
    args = ap.parse_args()

    recs = parse_fastq(args.fastq)
    # signal chunk features for quality analysis (nominal 12 samples/base)
    sig_feats = {}
    if not args.skip_quality:
        reader = pod5.Reader(args.pod5)
        for rec in reader.reads():
            uid = str(rec.read_id)
            if uid not in recs:
                continue
            seq, _ = recs[uid]
            sig = rec.signal
            cov = min(len(seq), len(sig) // args.chunk)
            if cov <= 0:
                continue
            arr = np.asarray(sig[: cov * args.chunk], dtype=np.float64).reshape(cov, args.chunk)
            m = arr.mean(axis=1)
            s = arr.std(axis=1)
            nz = np.abs(np.diff(arr, axis=1)).mean(axis=1)
            sig_feats[uid] = (quantize8(m), quantize8(s, 0.0, max(1.0, float(s.max()))),
                              quantize8(nz, 0.0, max(1.0, float(nz.max()))))
    qstats = None if args.skip_quality else quality_stats(recs, sig_feats)
    kstats = kmer_analysis(args.pod5, recs, args.max_bases, args.full_prefix, args.k,
                           args.offset, args.chunk, args.lam, args.seed, args.test_frac,
                           args.single_read)
    emp = empirical_entropy_pass(args.pod5, recs, args.max_bases, args.full_prefix, args.k,
                                 args.offset, args.chunk, args.lam, args.seed, args.test_frac)
    kstats.update(emp)
    result = {
        "inputs": {
            "pod5": os.path.abspath(args.pod5),
            "fastq": os.path.abspath(args.fastq),
            "matched_records": len(recs),
        },
        "params": {
            "max_bases": args.max_bases,
            "full_prefix": args.full_prefix,
            "chunk": args.chunk,
            "k": args.k,
            "offset": args.offset,
            "lambda": args.lam,
            "seed": args.seed,
            "test_frac": args.test_frac,
        },
        "quality": qstats,
        "kmer": kstats,
    }
    with open(args.out, "w") as f:
        json.dump(result, f, indent=2)
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
