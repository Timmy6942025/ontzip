#!/usr/bin/env python3
"""Fast vectorized train/test entropy analysis for FASTQ Track B."""
import subprocess, math, time
import numpy as np

FASTQ = "/Users/Timothy/ontzip/corpora/gm24631_271.fastq.gz"

def load():
    p = subprocess.Popen(["gzip", "-dc", FASTQ], stdout=subprocess.PIPE, bufsize=1 << 20)
    data = p.stdout.read(); p.wait()
    lines = data.split(b"\n")
    if lines and lines[-1] == b"": lines.pop()
    n = len(lines) // 4
    hdrs = [lines[4*i] for i in range(n)]
    seqs = [lines[4*i+1] for i in range(n)]
    quals = [lines[4*i+3] for i in range(n)]
    return hdrs, seqs, quals

def runlen_vec(a):
    # a: int32 array; returns run length at each position (1-based)
    L = len(a)
    if L == 0: return np.zeros(0, dtype=np.int32)
    idx = np.arange(L, dtype=np.int32)
    b = np.empty(L, dtype=bool); b[0] = True; b[1:] = a[1:] != a[:-1]
    starts = np.where(b, idx, 0)
    start = np.maximum.accumulate(starts)
    return idx - start + 1

def hp_bucket(run):
    b = np.zeros_like(run)
    b[run == 2] = 1
    b[run == 3] = 2
    b[(run >= 4) & (run <= 5)] = 3
    b[(run >= 6) & (run <= 9)] = 4
    b[(run >= 10) & (run <= 19)] = 5
    b[run >= 20] = 6
    return b

def pos_bucket(L):
    p = np.arange(L, dtype=np.int32)
    b = np.zeros(L, dtype=np.int32)
    edges = [1, 2, 3, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192]
    for k, e in enumerate(edges):
        b[p >= e] = k + 1
    return b

def concat_reads(arrays, pad, padval):
    # insert `pad` copies of padval before each read; returns (big, mask)
    parts = []
    for a in arrays:
        parts.append(np.full(pad, padval, dtype=np.int32))
        parts.append(a)
    big = np.concatenate(parts)
    mask = big != padval if padval >= 0 else np.ones(len(big), dtype=bool)
    return big, mask

def build_ctx(big, order, base, sentinel):
    L = len(big)
    ctx = np.zeros(L, dtype=np.int64)
    for j in range(1, order + 1):
        prev = np.full(L, sentinel, dtype=np.int64)
        if L > j: prev[j:] = big[:-j]
        ctx = ctx * base + prev
    return ctx

_KT_CACHE = {}
def kt_table(maxc, K):
    # cached per K; grows lazily
    key = K
    if key in _KT_CACHE and _KT_CACHE[key][0] >= maxc:
        return _KT_CACHE[key][1], _KT_CACHE[key][2]
    cap = max(maxc, 1024)
    if key in _KT_CACHE:
        cap = max(maxc, _KT_CACHE[key][0] * 2)
    lg_half = np.array([math.lgamma(c + 0.5) - math.lgamma(0.5) for c in range(cap + 1)])
    lg_n = np.array([math.lgamma(n + K / 2.0) - math.lgamma(K / 2.0) for n in range(cap + 1)])
    _KT_CACHE[key] = (cap, lg_half, lg_n)
    return lg_half, lg_n

def kt_bits_from_counts(counts, K):
    # counts: (nctx, K) int array; returns total KT code length in bits (full data adaptive)
    c = counts.reshape(-1, K)
    tot = c.sum(axis=1)
    rows = np.nonzero(tot > 0)[0]
    cc = c[rows]
    n = tot[rows]
    maxc = int(max(n.max(), cc.max()))
    lg_half, lg_n = kt_table(maxc, K)
    bits = lg_n[n].sum() - lg_half[cc].sum()
    return float(bits / math.log(2))

def eval_model(name, train_counts, test_counts, K, n_test, n_train):
    # static KT-smoothed test code length using train counts, chunked to bound memory
    alpha = 0.5
    tr2 = train_counts.reshape(-1, K)
    te2 = test_counts.reshape(-1, K)
    nctx = tr2.shape[0]
    bits = 0.0
    chunk = 32768
    for lo in range(0, nctx, chunk):
        hi = min(nctx, lo + chunk)
        tr = tr2[lo:hi].astype(np.float64)
        te = te2[lo:hi].astype(np.float64)
        ntr = tr.sum(axis=1)
        num = ntr + alpha * K
        den = tr + alpha
        with np.errstate(divide="ignore", invalid="ignore"):
            cost = np.where(te > 0, te * np.log2(num[:, None] / den), 0.0)
        bits += float(cost.sum())
    # adaptive KT on full data (chunked, unique-value lgamma)
    kt = 0.0
    for lo in range(0, nctx, chunk):
        hi = min(nctx, lo + chunk)
        full = tr2[lo:hi] + te2[lo:hi]
        tot = full.sum(axis=1)
        rows = np.nonzero(tot > 0)[0]
        if len(rows) == 0: continue
        n = tot[rows]
        un, inv = np.unique(n, return_inverse=True)
        lgn = np.array([math.lgamma(int(v) + K / 2.0) - math.lgamma(K / 2.0) for v in un])
        kt += float(lgn[inv].sum())
        nz = full[rows]
        nz = nz[nz > 0]
        uc, invc = np.unique(nz, return_inverse=True)
        lgh = np.array([math.lgamma(int(v) + 0.5) - math.lgamma(0.5) for v in uc])
        kt -= float(lgh[invc].sum())
    kt = kt / math.log(2)
    nctx_used = int(((tr2.sum(axis=1) + te2.sum(axis=1)) > 0).sum())
    print(f"  {name:34s} test={bits/n_test:.4f} bits/sym ({bits/8/1e6:6.2f} MB)  adaptiveKT={kt/n_test:.4f} ({kt/8/1e6:6.2f} MB)  ctx={nctx_used}", flush=True)
    return bits / n_test, kt / n_test

def counts_from_keys(keys, nctx, K):
    return np.bincount(keys, minlength=nctx * K).reshape(nctx, K)

def main():
    t0 = time.time()
    hdrs, seqs, quals = load()
    n = len(seqs)
    ntrain = int(n * 0.8)
    print(f"loaded {n} reads in {time.time()-t0:.2f}s; train={ntrain} test={n-ntrain}")

    # ---------- QUALITY ----------
    allq = b"".join(quals)
    qa = np.frombuffer(allq, dtype=np.uint8)
    qc = np.bincount(qa, minlength=256)
    nzq = np.nonzero(qc)[0].astype(np.int32)
    K = len(nzq)
    remap = np.zeros(256, dtype=np.int32)
    remap[nzq] = np.arange(K, dtype=np.int32)
    qr = [remap[np.frombuffer(q, dtype=np.uint8)] for q in quals]
    SENT = K
    base = K + 1
    total_q = sum(len(q) for q in qr)
    print(f"\nQUALITY K={K} total={total_q}")

    # base / hp / pos per read
    bmap = np.zeros(256, dtype=np.int32)
    bmap[ord('A')] = 0; bmap[ord('C')] = 1; bmap[ord('G')] = 2; bmap[ord('T')] = 3; bmap[ord('N')] = 4
    br = [bmap[np.frombuffer(s, dtype=np.uint8)] for s in seqs]
    hpr = [hp_bucket(runlen_vec(b)) for b in br]
    posr = [pos_bucket(len(q)) for q in qr]

    def q_eval(name, order, extras=None, bucket=None, split=True):
        # extras: list of (per-read arrays, nvals)
        E = 1
        if extras:
            for _, nv in extras: E *= nv
        nctx = (base ** order) * E
        def keys_for(lo, hi):
            parts = []
            for i in range(lo, hi):
                q = qr[i]
                L = len(q)
                if L == 0: continue
                ctx = np.zeros(L, dtype=np.int64)
                for j in range(1, order + 1):
                    prev = np.full(L, SENT, dtype=np.int64)
                    if L > j: prev[j:] = q[:-j]
                    if bucket is not None:
                        nb = (K + bucket - 1) // bucket
                        prev = np.where(prev == SENT, nb, prev // bucket)
                        ctx = ctx * (nb + 1) + prev
                    else:
                        ctx = ctx * base + prev
                if extras:
                    for arrs, nv in extras:
                        ctx = ctx * nv + arrs[i]
                parts.append(ctx * K + q)
            return np.concatenate(parts)
        # recompute nctx for bucket
        if bucket is not None:
            nb = (K + bucket - 1) // bucket
            nctx = ((nb + 1) ** order) * E
        ktr = keys_for(0, ntrain)
        kte = keys_for(ntrain, n)
        tr = counts_from_keys(ktr, nctx, K)
        te = counts_from_keys(kte, nctx, K)
        n_test = len(kte); n_train = len(ktr)
        return eval_model(name, tr, te, K, n_test, n_train)

    print("Quality models (train/test KT alpha=0.5):")
    q_eval("order-0", 0)
    q_eval("order-1", 1)
    q_eval("order-2", 2)
    q_eval("order-2 bucket2", 2, bucket=2)
    q_eval("order-2 bucket4", 2, bucket=4)
    q_eval("order-2 bucket8", 2, bucket=8)
    q_eval("order-2 bucket16", 2, bucket=16)
    q_eval("order-1 bucket2", 1, bucket=2)
    q_eval("order-1 bucket4", 1, bucket=4)
    q_eval("order-2+base", 2, extras=[(br, 5)])
    q_eval("order-2+hp", 2, extras=[(hpr, 7)])
    q_eval("order-2+base+hp", 2, extras=[(br, 5), (hpr, 7)])
    q_eval("order-2+pos", 2, extras=[(posr, 16)])
    q_eval("order-1+base+hp", 1, extras=[(br, 5), (hpr, 7)])
    q_eval("order-1+pos", 1, extras=[(posr, 16)])
    q_eval("order-2+base+pos", 2, extras=[(br, 5), (posr, 16)])
    q_eval("order-2 bucket4+base+hp", 2, extras=[(br, 5), (hpr, 7)], bucket=4)
    q_eval("order-2 bucket8+base+hp", 2, extras=[(br, 5), (hpr, 7)], bucket=8)

    # quality RLE model
    print("Quality RLE model:")
    def rle_stats(lo, hi):
        vals = []; lens = []; prevv = []; prevl = []
        for i in range(lo, hi):
            q = qr[i]
            L = len(q)
            if L == 0: continue
            ch = np.nonzero(np.diff(q))[0] + 1
            starts = np.concatenate(([0], ch)); ends = np.concatenate((ch, [L]))
            v = q[starts]; l = ends - starts
            vals.append(v); lens.append(l)
            pv = np.empty(len(v), dtype=np.int32); pv[0] = SENT; pv[1:] = v[:-1]
            prevv.append(pv)
            pl = np.empty(len(v), dtype=np.int32); pl[0] = 0; pl[1:] = np.minimum(l[:-1], 15)
            prevl.append(pl)
        return (np.concatenate(vals), np.concatenate(lens), np.concatenate(prevv), np.concatenate(prevl))
    vtr, ltr, pvtr, pltr = rle_stats(0, ntrain)
    vte, lte, pvte, plte = rle_stats(ntrain, n)
    print(f"  runs train={len(vtr)} test={len(vte)} mean_run={ltr.mean():.3f} frac_gt1={(ltr>1).mean():.4f}")
    # H(val|prevval)
    tr = np.bincount(pvtr.astype(np.int64) * K + vtr, minlength=(SENT + 1) * K).reshape(SENT + 1, K)
    te = np.bincount(pvte.astype(np.int64) * K + vte, minlength=(SENT + 1) * K).reshape(SENT + 1, K)
    eval_model("RLE val|prevval", tr, te, K, len(vte), len(vtr))
    # H(val|prevval,prevlen)
    tr = np.bincount((pvtr.astype(np.int64) * 16 + pltr) * K + vtr, minlength=(SENT + 1) * 16 * K).reshape(-1, K)
    te = np.bincount((pvte.astype(np.int64) * 16 + plte) * K + vte, minlength=(SENT + 1) * 16 * K).reshape(-1, K)
    eval_model("RLE val|prevval,prevlen", tr, te, K, len(vte), len(vtr))
    # len model: len capped 63
    lbtr = np.minimum(ltr, 63); lbte = np.minimum(lte, 63)
    tr = np.bincount(vtr.astype(np.int64) * 64 + lbtr, minlength=K * 64).reshape(K, 64)
    te = np.bincount(vte.astype(np.int64) * 64 + lbte, minlength=K * 64).reshape(K, 64)
    eval_model("RLE len|val", tr, te, 64, len(vte), len(vtr))
    tr = np.bincount((vtr.astype(np.int64) * 16 + pltr) * 64 + lbtr, minlength=K * 16 * 64).reshape(-1, 64)
    te = np.bincount((vte.astype(np.int64) * 16 + plte) * 64 + lbte, minlength=K * 16 * 64).reshape(-1, 64)
    eval_model("RLE len|val,prevlen", tr, te, 64, len(vte), len(vtr))
    # len with prevlen only
    tr = np.bincount(pltr.astype(np.int64) * 64 + lbtr, minlength=16 * 64).reshape(16, 64)
    te = np.bincount(plte.astype(np.int64) * 64 + lbte, minlength=16 * 64).reshape(16, 64)
    eval_model("RLE len|prevlen", tr, te, 64, len(vte), len(vtr))

    # delta model
    print("Quality delta model:")
    def delta_keys(lo, hi, order, bucket=None):
        parts = []
        for i in range(lo, hi):
            q = qr[i]; L = len(q)
            if L == 0: continue
            p1 = np.empty(L, dtype=np.int32); p1[0] = SENT; p1[1:] = q[:-1]
            d = q - p1 + (K - 1)  # 0..2K-2
            ctx = np.zeros(L, dtype=np.int64)
            for j in range(1, order + 1):
                prev = np.full(L, SENT, dtype=np.int64)
                if L > j: prev[j:] = q[:-j]
                if bucket is not None:
                    nb = (K + bucket - 1) // bucket
                    prev = np.where(prev == SENT, nb, prev // bucket)
                    ctx = ctx * (nb + 1) + prev
                else:
                    ctx = ctx * base + prev
            parts.append(ctx * (2 * K - 1) + d)
        return np.concatenate(parts)
    D = 2 * K - 1
    for order, bucket, nm in [(1, None, "delta|prev1"), (2, None, "delta|prev1,prev2"), (1, 2, "delta|prev1b2"), (1, 4, "delta|prev1b4"), (2, 2, "delta|prev1b2,prev2b2")]:
        nb = (K + bucket - 1) // bucket if bucket else K
        nctx = (nb + 1) ** order
        ktr = delta_keys(0, ntrain, order, bucket); kte = delta_keys(ntrain, n, order, bucket)
        tr = counts_from_keys(ktr, nctx, D); te = counts_from_keys(kte, nctx, D)
        eval_model(nm, tr, te, D, len(kte), len(ktr))

    # ---------- SEQUENCE ----------
    print("\nSEQUENCE")
    sr = [bmap[np.frombuffer(s, dtype=np.uint8)] for s in seqs]
    total_b = sum(len(b) for b in sr)
    shpr = [hp_bucket(runlen_vec(b)) for b in sr]

    def s_eval(name, order, extras=None):
        E = 1
        if extras:
            for _, nv in extras: E *= nv
        nctx = (5 ** order) * E
        def keys_for(lo, hi):
            parts = []
            for i in range(lo, hi):
                b = sr[i]; L = len(b)
                if L == 0: continue
                ctx = np.zeros(L, dtype=np.int64)
                for j in range(1, order + 1):
                    prev = np.full(L, 4, dtype=np.int64)
                    if L > j: prev[j:] = b[:-j]
                    ctx = ctx * 5 + prev
                if extras:
                    for arrs, nv in extras:
                        ctx = ctx * nv + arrs[i]
                parts.append(ctx * 5 + b)
            return np.concatenate(parts)
        ktr = keys_for(0, ntrain); kte = keys_for(ntrain, n)
        tr = counts_from_keys(ktr, nctx, 5); te = counts_from_keys(kte, nctx, 5)
        return eval_model(name, tr, te, 5, len(kte), len(ktr))

    for k in [2, 4, 5, 6, 7, 8, 9, 10]:
        s_eval(f"order-{k}", k)
    s_eval("order-6+hp", 6, extras=[(shpr, 7)])
    s_eval("order-8+hp", 8, extras=[(shpr, 7)])
    s_eval("order-4+hp", 4, extras=[(shpr, 7)])

    # sequence RLE
    print("Sequence RLE model:")
    def srle_stats(lo, hi):
        vals = []; lens = []; prevv = []; prevl = []
        for i in range(lo, hi):
            b = sr[i]; L = len(b)
            if L == 0: continue
            ch = np.nonzero(np.diff(b))[0] + 1
            starts = np.concatenate(([0], ch)); ends = np.concatenate((ch, [L]))
            v = b[starts]; l = ends - starts
            vals.append(v); lens.append(l)
            pv = np.empty(len(v), dtype=np.int32); pv[0] = 5; pv[1:] = v[:-1]
            prevv.append(pv)
            pl = np.empty(len(v), dtype=np.int32); pl[0] = 0; pl[1:] = np.minimum(l[:-1], 15)
            prevl.append(pl)
        return (np.concatenate(vals), np.concatenate(lens), np.concatenate(prevv), np.concatenate(prevl))
    vtr, ltr, pvtr, pltr = srle_stats(0, ntrain)
    vte, lte, pvte, plte = srle_stats(ntrain, n)
    print(f"  runs train={len(vtr)} test={len(vte)} mean_run={ltr.mean():.3f} frac_gt1={(ltr>1).mean():.4f}")
    tr = np.bincount((pvtr.astype(np.int64) * 16 + pltr) * 5 + vtr, minlength=6 * 16 * 5).reshape(-1, 5)
    te = np.bincount((pvte.astype(np.int64) * 16 + plte) * 5 + vte, minlength=6 * 16 * 5).reshape(-1, 5)
    eval_model("RLE base|prevbase,prevlen", tr, te, 5, len(vte), len(vtr))
    lbtr = np.minimum(ltr, 63); lbte = np.minimum(lte, 63)
    tr = np.bincount((vtr.astype(np.int64) * 16 + pltr) * 64 + lbtr, minlength=5 * 16 * 64).reshape(-1, 64)
    te = np.bincount((vte.astype(np.int64) * 16 + plte) * 64 + lbte, minlength=5 * 16 * 64).reshape(-1, 64)
    eval_model("RLE len|base,prevlen", tr, te, 64, len(vte), len(vtr))
    print(f"done in {time.time()-t0:.1f}s")

if __name__ == "__main__":
    main()
