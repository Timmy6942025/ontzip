#!/usr/bin/env python3
"""Entropy analysis of gm24631_271.fastq.gz for FASTQ Track B codec design.
Streams gzip -dc; never writes decompressed data to disk."""
import subprocess, sys, math, time
import numpy as np

FASTQ = "/Users/Timothy/ontzip/corpora/gm24631_271.fastq.gz"

def load():
    t0 = time.time()
    p = subprocess.Popen(["gzip", "-dc", FASTQ], stdout=subprocess.PIPE, bufsize=1 << 20)
    data = p.stdout.read()
    p.wait()
    lines = data.split(b"\n")
    if lines and lines[-1] == b"":
        lines.pop()
    assert len(lines) % 4 == 0, len(lines)
    n = len(lines) // 4
    hdrs = [lines[4 * i] for i in range(n)]
    seqs = [lines[4 * i + 1] for i in range(n)]
    plus = [lines[4 * i + 2] for i in range(n)]
    quals = [lines[4 * i + 3] for i in range(n)]
    print(f"loaded {n} records raw={len(data)} in {time.time()-t0:.2f}s")
    assert all(p == b"+" for p in plus), "plus lines vary"
    for s, q in zip(seqs, quals):
        assert len(s) == len(q)
    return hdrs, seqs, quals

def entropy_from_counts(counts):
    # counts: array of counts per (ctx, sym); returns (bits, n, n_ctx)
    c = counts.reshape(-1, counts.shape[-1]).astype(np.float64)
    tot = c.sum(axis=1)
    nz = c > 0
    # H = sum over ctx,sym c*log2(tot/c)
    bits = 0.0
    rows = np.nonzero(tot > 0)[0]
    cc = c[rows]
    tt = tot[rows][:, None]
    with np.errstate(divide="ignore", invalid="ignore"):
        term = np.where(cc > 0, cc * np.log2(tt / np.where(cc > 0, cc, 1)), 0.0)
    bits = float(term.sum())
    return bits, float(tot.sum()), len(rows)

def adaptive_overhead(counts, alpha=1.0):
    # KT/Laplace-style redundancy estimate: per context (K_used-1)/2 * log2(n_c) + K_used/2*log2(1+...)
    c = counts.reshape(-1, counts.shape[-1])
    tot = c.sum(axis=1)
    rows = np.nonzero(tot > 0)[0]
    cc = c[rows]
    k = (cc > 0).sum(axis=1).astype(np.float64)
    n = tot[rows].astype(np.float64)
    # Dirichlet-multinomial (KT) code length: log2 Gamma(n+K/2) - sum log2 Gamma(c_i+1/2) + ...
    # use lgamma for exact KT code length
    from scipy.special import gammaln  # may not exist; fallback below
    return None

def kt_bits(counts, K):
    # exact KT (Dirichlet 1/2) code length per context using math.lgamma
    c = counts.reshape(-1, counts.shape[-1])
    tot = c.sum(axis=1)
    rows = np.nonzero(tot > 0)[0]
    bits = 0.0
    for r in rows:
        row = c[r]
        n = int(tot[r])
        nz = row[row > 0]
        k = len(nz)
        # log2( Gamma(n + K/2) / Gamma(K/2) * prod Gamma(1/2)/Gamma(c_i+1/2) )
        lg = math.lgamma
        b = (lg(n + K / 2.0) - lg(K / 2.0) - sum(lg(int(x) + 0.5) - lg(0.5) for x in nz)) / math.log(2)
        bits += b
    return bits

def main():
    hdrs, seqs, quals = load()
    n = len(seqs)
    lens = np.array([len(s) for s in seqs], dtype=np.int64)
    print(f"records={n} bases={lens.sum()} mean_len={lens.mean():.1f} min={lens.min()} max={lens.max()}")
    print("len percentiles:", np.percentile(lens, [0, 1, 5, 25, 50, 75, 95, 99, 100]).astype(int).tolist())

    # base counts
    allseq = b"".join(seqs)
    bc = np.bincount(np.frombuffer(allseq, dtype=np.uint8), minlength=256)
    print("base counts:", {chr(c): int(bc[c]) for c in b"ACGTN" if bc[c]}, "other:", int(bc.sum() - sum(bc[c] for c in b"ACGTN")))

    # quality histogram
    allq = b"".join(quals)
    qa = np.frombuffer(allq, dtype=np.uint8)
    qc = np.bincount(qa, minlength=256)
    nzq = np.nonzero(qc)[0]
    print(f"qual distinct={len(nzq)} min={nzq.min()} max={nzq.max()} mean={qa.mean():.2f}")
    print("qual top:", [(int(v), int(qc[v])) for v in nzq[np.argsort(-qc[nzq])[:20]]])
    print("qual hist (byte:count):", [(int(v), int(qc[v])) for v in nzq])

    # Map quality bytes to 0..K-1 (K = distinct count), sentinel K
    qvals = nzq.astype(np.int32)
    K = len(qvals)
    remap = np.zeros(256, dtype=np.int32)
    remap[qvals] = np.arange(K, dtype=np.int32)
    SENT = K
    print(f"K={K}")

    # Build per-read remapped quality arrays
    qr = [remap[np.frombuffer(q, dtype=np.uint8)] for q in quals]
    total = int(lens.sum())

    # ---- Quality conditional entropies ----
    def q_ctx_entropy(order, extra=None, name=""):
        # dense bincount over ctx*K + q; ctx built from prev order symbols + optional extra
        # extra: list of per-read int arrays (same length), each in 0..E-1
        E = 1
        if extra is not None:
            for e in extra:
                E *= int(e.max()) + 1
        base_ctx = (SENT + 1) ** order
        nctx = base_ctx * E
        counts = np.zeros(nctx * K, dtype=np.int64)
        for i in range(n):
            q = qr[i]
            L = len(q)
            if L == 0:
                continue
            ctx = np.zeros(L, dtype=np.int64)
            for j in range(1, order + 1):
                prev = np.full(L, SENT, dtype=np.int64)
                if L > j:
                    prev[j:] = q[:-j]
                ctx = ctx * (SENT + 1) + prev
            if extra is not None:
                for e in extra:
                    ctx = ctx * (int(e.max()) + 1) + e[i]
            key = ctx * K + q
            counts += np.bincount(key, minlength=nctx * K)
        bits, nn, nctx_used = entropy_from_counts(counts)
        print(f"  H(q|{name}) = {bits/nn:.4f} bits/qual  ({bits/8/1e6:.2f} MB)  ctx_used={nctx_used}  n={int(nn)}")
        return counts, bits, nn

    print("Quality conditional entropies:")
    c1, b1, nn = q_ctx_entropy(1, name="prev1")
    c2, b2, _ = q_ctx_entropy(2, name="prev1,prev2")
    c3, b3, _ = q_ctx_entropy(3, name="prev1..prev3")
    # order 4 on subsample (every 4th read)
    def q_ctx_entropy_sub(order, extra_fn=None, name="", stride=4):
        counts = {}
        # use np.unique on keys for selected reads
        keys = []
        for i in range(0, n, stride):
            q = qr[i]
            L = len(q)
            if L == 0:
                continue
            ctx = np.zeros(L, dtype=np.int64)
            for j in range(1, order + 1):
                prev = np.full(L, SENT, dtype=np.int64)
                if L > j:
                    prev[j:] = q[:-j]
                ctx = ctx * (SENT + 1) + prev
            if extra_fn is not None:
                ctx = ctx * extra_fn[1] + extra_fn[0][i]
            keys.append(ctx * K + q)
        key = np.concatenate(keys)
        u, cnt = np.unique(key, return_counts=True)
        # aggregate per ctx
        ctxs = u // K
        # compute entropy: sum c*log2(tot_c/c)
        # sort by ctx (already sorted by key)
        starts = np.nonzero(np.diff(ctxs))[0] + 1
        seg = np.split(cnt, starts)
        bits = 0.0
        tot = 0
        for s in seg:
            t = s.sum()
            tot += t
            bits += float((s * np.log2(t / s)).sum())
        # scale to full corpus
        scale = n / len(range(0, n, stride))
        print(f"  H(q|{name}) [subsample {len(range(0,n,stride))} reads] = {bits/tot:.4f} bits/qual  (full est {bits*scale/8/1e6:.2f} MB)")
        return bits / tot

    q_ctx_entropy_sub(4, name="prev1..prev4")
    q_ctx_entropy_sub(5, name="prev1..prev5")

    # base and hp arrays per read
    bmap = np.zeros(256, dtype=np.int32)
    bmap[ord('A')] = 0; bmap[ord('C')] = 1; bmap[ord('G')] = 2; bmap[ord('T')] = 3; bmap[ord('N')] = 4
    br = [bmap[np.frombuffer(s, dtype=np.uint8)] for s in seqs]
    # hp run length bucket: 0 for run len 1, 1 for 2, 2 for 3, 3 for 4-5, 4 for 6-9, 5 for 10-19, 6 for 20+
    def hp_bucket(run):
        b = np.zeros_like(run)
        b[run == 2] = 1
        b[run == 3] = 2
        b[(run >= 4) & (run <= 5)] = 3
        b[(run >= 6) & (run <= 9)] = 4
        b[(run >= 10) & (run <= 19)] = 5
        b[run >= 20] = 6
        return b
    hpr = []
    for b in br:
        L = len(b)
        run = np.ones(L, dtype=np.int32)
        if L > 1:
            same = b[1:] == b[:-1]
            # compute run lengths
            r = np.ones(L, dtype=np.int32)
            for j in range(1, L):
                if same[j - 1]:
                    r[j] = r[j - 1] + 1
            run = r
        hpr.append(hp_bucket(run))
    # position bucket
    def pos_bucket(L):
        p = np.arange(L, dtype=np.int32)
        b = np.zeros(L, dtype=np.int32)
        edges = [1, 2, 3, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192]
        for k, e in enumerate(edges):
            b[p >= e] = k + 1
        return b
    posr = [pos_bucket(len(q)) for q in qr]

    print("Quality with extra context:")
    q_ctx_entropy(2, extra=[br], name="prev1,prev2,base")
    q_ctx_entropy(2, extra=[hpr], name="prev1,prev2,hp")
    q_ctx_entropy(2, extra=[br, hpr], name="prev1,prev2,base,hp")
    q_ctx_entropy(2, extra=[posr], name="prev1,prev2,pos")
    q_ctx_entropy(1, extra=[br, hpr], name="prev1,base,hp")
    q_ctx_entropy(1, extra=[posr], name="prev1,pos")
    q_ctx_entropy(2, extra=[br, posr], name="prev1,prev2,base,pos")
    q_ctx_entropy_sub(3, extra_fn=(br, 5), name="prev1..prev3,base")
    q_ctx_entropy_sub(3, extra_fn=(hpr, 7), name="prev1..prev3,hp")
    q_ctx_entropy_sub(4, extra_fn=(br, 5), name="prev1..prev4,base")
    q_ctx_entropy_sub(4, extra_fn=(hpr, 7), name="prev1..prev4,hp")
    q_ctx_entropy_sub(4, extra_fn=(posr, 16), name="prev1..prev4,pos")

    # quality run-length model
    print("Quality run-length model:")
    # runs: value v, length l; context prev value, prev runlen bucket
    vals = []
    lens_r = []
    prevv = []
    prevl = []
    for i in range(n):
        q = qr[i]
        L = len(q)
        if L == 0:
            continue
        ch = np.nonzero(np.diff(q))[0] + 1
        starts = np.concatenate(([0], ch))
        ends = np.concatenate((ch, [L]))
        v = q[starts]
        l = ends - starts
        vals.append(v)
        lens_r.append(l)
        pv = np.empty(len(v), dtype=np.int32); pv[0] = SENT; pv[1:] = v[:-1]
        prevv.append(pv)
        pl = np.empty(len(v), dtype=np.int32); pl[0] = 0; pl[1:] = np.minimum(l[:-1], 15)
        prevl.append(pl)
    vals = np.concatenate(vals); lens_r = np.concatenate(lens_r)
    prevv = np.concatenate(prevv); prevl = np.concatenate(prevl)
    nruns = len(vals)
    print(f"  runs={nruns} mean_run={lens_r.mean():.3f} frac_runs_gt1={(lens_r>1).mean():.4f}")
    # H(val | prev val)
    def ent2(a, b, na, nb, name):
        key = a.astype(np.int64) * nb + b
        cnt = np.bincount(key, minlength=na * nb).reshape(na, nb)
        bits, nn, _ = entropy_from_counts(cnt)
        print(f"  H({name}) = {bits/nn:.4f} bits/run  ({bits/8/1e6:.2f} MB)  n={int(nn)}")
        return bits
    ent2(prevv, vals, SENT + 1, K, "val|prevval")
    ent2(prevv, vals, SENT + 1, K, "val|prevval (check)")
    # H(val | prevval, prevlenbucket)
    key = (prevv.astype(np.int64) * 16 + prevl) * K + vals
    cnt = np.bincount(key, minlength=(SENT + 1) * 16 * K).reshape(-1, K)
    bits, nn, _ = entropy_from_counts(cnt)
    print(f"  H(val|prevval,prevlen) = {bits/nn:.4f} bits/run ({bits/8/1e6:.2f} MB)")
    # H(len | val) and H(len | val, prevlen)
    maxl = int(lens_r.max())
    print(f"  max runlen={maxl}")
    lb = np.minimum(lens_r, 63)
    key = vals.astype(np.int64) * 64 + lb
    cnt = np.bincount(key, minlength=K * 64).reshape(K, 64)
    bits, nn, _ = entropy_from_counts(cnt)
    print(f"  H(len|val) = {bits/nn:.4f} bits/run ({bits/8/1e6:.2f} MB)  [len capped 63]")
    key = (vals.astype(np.int64) * 16 + prevl) * 64 + lb
    cnt = np.bincount(key, minlength=K * 16 * 64).reshape(-1, 64)
    bits, nn, _ = entropy_from_counts(cnt)
    print(f"  H(len|val,prevlen) = {bits/nn:.4f} bits/run ({bits/8/1e6:.2f} MB)")
    # combined RLE total
    key = (prevv.astype(np.int64) * 16 + prevl) * K + vals
    cnt = np.bincount(key, minlength=(SENT + 1) * 16 * K).reshape(-1, K)
    b_val, _, _ = entropy_from_counts(cnt)
    key = (vals.astype(np.int64) * 16 + prevl) * 64 + lb
    cnt = np.bincount(key, minlength=K * 16 * 64).reshape(-1, 64)
    b_len, _, _ = entropy_from_counts(cnt)
    print(f"  RLE total (val|prevval,prevlen + len|val,prevlen) = {(b_val+b_len)/8/1e6:.2f} MB = {(b_val+b_len)/total:.4f} bits/qual")

    # delta model
    print("Quality delta model:")
    # delta = q - prev1 in -K+1..K-1, context prev1 bucket (exact prev1)
    deltas = []
    ctxs = []
    for i in range(n):
        q = qr[i]
        L = len(q)
        if L == 0:
            continue
        p = np.empty(L, dtype=np.int32); p[0] = SENT; p[1:] = q[:-1]
        deltas.append(q - p)
        ctxs.append(p)
    d = np.concatenate(deltas) + (K - 1)  # 0..2K-2
    p = np.concatenate(ctxs)
    D = 2 * K - 1
    key = p.astype(np.int64) * D + d
    cnt = np.bincount(key, minlength=(SENT + 1) * D).reshape(-1, D)
    bits, nn, _ = entropy_from_counts(cnt)
    print(f"  H(delta|prev1) = {bits/nn:.4f} bits/qual ({bits/8/1e6:.2f} MB)")
    # delta with prev1,prev2
    deltas = []; ctxs = []
    for i in range(n):
        q = qr[i]
        L = len(q)
        if L == 0:
            continue
        p1 = np.empty(L, dtype=np.int32); p1[0] = SENT; p1[1:] = q[:-1]
        p2 = np.empty(L, dtype=np.int32); p2[:min(2, L)] = SENT
        if L > 2: p2[2:] = q[:-2]
        deltas.append(q - p1)
        ctxs.append(p1 * (SENT + 1) + p2)
    d = np.concatenate(deltas) + (K - 1)
    p = np.concatenate(ctxs)
    key = p.astype(np.int64) * D + d
    cnt = np.bincount(key, minlength=(SENT + 1) ** 2 * D).reshape(-1, D)
    bits, nn, _ = entropy_from_counts(cnt)
    print(f"  H(delta|prev1,prev2) = {bits/nn:.4f} bits/qual ({bits/8/1e6:.2f} MB)")

    # ---- Sequence conditional entropies ----
    print("Sequence conditional entropies:")
    sr = [bmap[np.frombuffer(s, dtype=np.uint8)] for s in seqs]
    total_b = int(lens.sum())
    def s_ctx_entropy(order, extra=None, name=""):
        E = 1
        if extra is not None:
            for e in extra:
                E *= int(e.max()) + 1
        nctx = (5 ** order) * E
        counts = np.zeros(nctx * 5, dtype=np.int64)
        for i in range(n):
            b = sr[i]
            L = len(b)
            if L == 0:
                continue
            ctx = np.zeros(L, dtype=np.int64)
            for j in range(1, order + 1):
                prev = np.full(L, 4, dtype=np.int64)
                if L > j:
                    prev[j:] = b[:-j]
                ctx = ctx * 5 + prev
            if extra is not None:
                for e in extra:
                    ctx = ctx * (int(e.max()) + 1) + e[i]
            key = ctx * 5 + b
            counts += np.bincount(key, minlength=nctx * 5)
        bits, nn, nctx_used = entropy_from_counts(counts)
        print(f"  H(base|{name}) = {bits/nn:.4f} bits/base  ({bits/8/1e6:.2f} MB)  ctx_used={nctx_used}")
        return bits, nn

    for k in [4, 5, 6, 7, 8, 9, 10]:
        s_ctx_entropy(k, name=f"prev1..prev{k}")
    s_ctx_entropy(6, extra=[hpr], name="prev1..prev6,hp")
    s_ctx_entropy(8, extra=[hpr], name="prev1..prev8,hp")
    s_ctx_entropy(4, extra=[hpr], name="prev1..prev4,hp")

    # homopolymer RLE for sequence
    print("Sequence homopolymer RLE:")
    svals = []; slens = []; sprev = []; sprevl = []
    for i in range(n):
        b = sr[i]
        L = len(b)
        if L == 0: continue
        ch = np.nonzero(np.diff(b))[0] + 1
        starts = np.concatenate(([0], ch)); ends = np.concatenate((ch, [L]))
        v = b[starts]; l = ends - starts
        svals.append(v); slens.append(l)
        pv = np.empty(len(v), dtype=np.int32); pv[0] = 5; pv[1:] = v[:-1]
        sprev.append(pv)
        pl = np.empty(len(v), dtype=np.int32); pl[0] = 0; pl[1:] = np.minimum(l[:-1], 15)
        sprevl.append(pl)
    svals = np.concatenate(svals); slens = np.concatenate(slens)
    sprev = np.concatenate(sprev); sprevl = np.concatenate(sprevl)
    print(f"  runs={len(svals)} mean_run={slens.mean():.3f} frac_gt1={(slens>1).mean():.4f}")
    key = (sprev.astype(np.int64) * 16 + sprevl) * 5 + svals
    cnt = np.bincount(key, minlength=6 * 16 * 5).reshape(-1, 5)
    b_val, nn, _ = entropy_from_counts(cnt)
    print(f"  H(base|prevbase,prevlen) = {b_val/nn:.4f} bits/run ({b_val/8/1e6:.2f} MB)")
    slb = np.minimum(slens, 63)
    key = (svals.astype(np.int64) * 16 + sprevl) * 64 + slb
    cnt = np.bincount(key, minlength=5 * 16 * 64).reshape(-1, 64)
    b_len, nn, _ = entropy_from_counts(cnt)
    print(f"  H(len|base,prevlen) = {b_len/nn:.4f} bits/run ({b_len/8/1e6:.2f} MB)")
    print(f"  RLE total = {(b_val+b_len)/8/1e6:.2f} MB = {(b_val+b_len)/total_b:.4f} bits/base")

    # headers
    print("Headers:")
    print("  sample:", hdrs[0].decode())
    print("  sample:", hdrs[1].decode())
    toks = [h.split(b" ") for h in hdrs]
    print("  n tokens:", sorted(set(len(t) for t in toks)))
    for j in range(min(len(t) for t in toks)):
        vals_j = [t[j] for t in toks]
        uniq = len(set(vals_j))
        print(f"  tok{j}: uniq={uniq} sample={vals_j[0][:60]!r}")

if __name__ == "__main__":
    main()
