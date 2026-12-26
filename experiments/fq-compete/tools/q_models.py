#!/usr/bin/env python3
"""Extra quality context model exploration (train/test KT + table size)."""
import subprocess, math, time
import numpy as np
import zstandard as zstd

FASTQ = "/Users/Timothy/ontzip/corpora/gm24631_271.fastq.gz"

def load():
    p = subprocess.Popen(["gzip", "-dc", FASTQ], stdout=subprocess.PIPE, bufsize=1 << 20)
    data = p.stdout.read(); p.wait()
    lines = data.split(b"\n")
    if lines and lines[-1] == b"": lines.pop()
    n = len(lines) // 4
    seqs = [lines[4*i+1] for i in range(n)]
    quals = [lines[4*i+3] for i in range(n)]
    return seqs, quals

def runlen_vec(a):
    L = len(a)
    if L == 0: return np.zeros(0, dtype=np.int32)
    idx = np.arange(L, dtype=np.int32)
    b = np.empty(L, dtype=bool); b[0] = True; b[1:] = a[1:] != a[:-1]
    starts = np.where(b, idx, 0)
    start = np.maximum.accumulate(starts)
    return idx - start + 1

def hp_bucket(run, edges):
    b = np.zeros_like(run)
    for k, e in enumerate(edges):
        b[run > e] = k + 1
    return b

def quantize(counts, M=4096):
    c = counts.astype(np.float64)
    tot = c.sum(axis=1)
    f = np.zeros_like(counts, dtype=np.int64)
    used = tot > 0
    cu = c[used]; tu = tot[used]
    fu = np.floor(cu * M / tu[:, None]).astype(np.int64)
    present = cu > 0
    fu = np.where(present & (fu < 1), 1, fu)
    diff = M - fu.sum(axis=1)
    argmax = np.argmax(fu, axis=1)
    rows = np.arange(fu.shape[0])
    fu[rows, argmax] += diff
    f[used] = fu
    return f.astype(np.uint16)

def encode_table_sparse(freqs):
    out = bytearray()
    used = np.nonzero(freqs.sum(axis=1) > 0)[0]
    prev = 0
    for ctx in used:
        d = int(ctx) - prev; prev = int(ctx)
        while d >= 128:
            out.append((d & 0x7f) | 0x80); d >>= 7
        out.append(d)
        row = freqs[ctx]
        nz = np.nonzero(row > 0)[0]
        out.append(len(nz))
        for s in nz:
            out.append(int(s))
            v = int(row[s])
            while v >= 128:
                out.append((v & 0x7f) | 0x80); v >>= 7
            out.append(v)
    return bytes(out)

def main():
    t0 = time.time()
    seqs, quals = load()
    n = len(seqs)
    ntrain = int(n * 0.8)
    allq = b"".join(quals)
    qa = np.frombuffer(allq, dtype=np.uint8)
    qc = np.bincount(qa, minlength=256)
    nzq = np.nonzero(qc)[0].astype(np.int32)
    K = len(nzq)
    remap = np.zeros(256, dtype=np.int32); remap[nzq] = np.arange(K, dtype=np.int32)
    qr = [remap[np.frombuffer(q, dtype=np.uint8)] for q in quals]
    bmap = np.zeros(256, dtype=np.int32)
    bmap[ord('A')] = 0; bmap[ord('C')] = 1; bmap[ord('G')] = 2; bmap[ord('T')] = 3; bmap[ord('N')] = 4
    br = [bmap[np.frombuffer(s, dtype=np.uint8)] for s in seqs]
    hpr7 = [hp_bucket(runlen_vec(b), [1, 2, 3, 5, 9, 19]) for b in br]
    hpr4 = [hp_bucket(runlen_vec(b), [1, 2, 4]) for b in br]
    hpr10 = [hp_bucket(runlen_vec(b), [1, 2, 3, 4, 5, 7, 11, 19, 39]) for b in br]
    # next base
    nbr = []
    for b in br:
        nb = np.full(len(b), 4, dtype=np.int32)
        if len(b) > 1: nb[:-1] = b[1:]
        nbr.append(nb)
    # prev base
    pbr = []
    for b in br:
        pb = np.full(len(b), 4, dtype=np.int32)
        if len(b) > 1: pb[1:] = b[:-1]
        pbr.append(pb)
    # quality run length bucket 4: 1,2,3,4+
    qrun = []
    for q in qr:
        r = runlen_vec(q)
        b = np.zeros_like(r)
        b[r == 2] = 1; b[r == 3] = 2; b[r >= 4] = 3
        qrun.append(b)
    # pos bucket 4
    pos4 = []
    for q in qr:
        L = len(q); p = np.arange(L, dtype=np.int32)
        b = np.zeros(L, dtype=np.int32)
        b[p >= 1] = 1; b[p >= 4] = 2; b[p >= 16] = 3
        pos4.append(b)
    SENT = K; base = K + 1
    print(f"loaded K={K} in {time.time()-t0:.1f}s", flush=True)

    def eval_model(name, order, extras):
        E = 1
        for _, nv in extras: E *= nv
        nctx = (base ** order) * E
        def keys_for(lo, hi):
            parts = []
            for i in range(lo, hi):
                q = qr[i]; L = len(q)
                if L == 0: continue
                ctx = np.zeros(L, dtype=np.int64)
                for j in range(1, order + 1):
                    prev = np.full(L, SENT, dtype=np.int64)
                    if L > j: prev[j:] = q[:-j]
                    ctx = ctx * base + prev
                for arrs, nv in extras:
                    ctx = ctx * nv + arrs[i]
                parts.append(ctx * K + q)
            return np.concatenate(parts)
        ktr = keys_for(0, ntrain); kte = keys_for(ntrain, n)
        tr = np.bincount(ktr, minlength=nctx * K).reshape(nctx, K)
        te = np.bincount(kte, minlength=nctx * K).reshape(nctx, K)
        alpha = 0.5
        bits = 0.0
        chunk = 16384
        for lo in range(0, nctx, chunk):
            hi = min(nctx, lo + chunk)
            t = tr[lo:hi].astype(np.float64); e = te[lo:hi].astype(np.float64)
            ntr = t.sum(axis=1)
            num = ntr + alpha * K; den = t + alpha
            with np.errstate(divide="ignore", invalid="ignore"):
                bits += float(np.where(e > 0, e * np.log2(num[:, None] / den), 0.0).sum())
        n_test = len(kte)
        full = tr + te
        freqs = quantize(full, 4096)
        used = int((freqs.sum(axis=1) > 0).sum())
        sp = encode_table_sparse(freqs)
        zs = len(zstd.ZstdCompressor(level=19).compress(sp))
        total_mb = bits / n_test * (sum(len(q) for q in qr) / 8 / 1e6)
        print(f"  {name:34s} test={bits/n_test:.4f} bits/q  est={total_mb:.2f}MB  table_sparse={len(sp)/1e3:.0f}KB zstd={zs/1e3:.0f}KB  used={used}", flush=True)
        return bits / n_test

    eval_model("order-1+base+hp7", 1, [(br, 5), (hpr7, 7)])
    eval_model("order-1+base+hp4", 1, [(br, 5), (hpr4, 4)])
    eval_model("order-1+base+hp10", 1, [(br, 5), (hpr10, 10)])
    eval_model("order-1+base+hp7+prev2b2", 1, [(br, 5), (hpr7, 7), (None, 2)]) if False else None
    # prev2 bucket 2/4: build arrays
    p2b2 = []
    p2b4 = []
    for q in qr:
        L = len(q)
        p2 = np.full(L, SENT, dtype=np.int32)
        if L > 2: p2[2:] = q[:-2]
        p2b2.append(np.where(p2 == SENT, 2, p2 // 45))
        p2b4.append(np.where(p2 == SENT, 4, p2 // 23))
    eval_model("order-1+base+hp7+prev2b2", 1, [(br, 5), (hpr7, 7), (p2b2, 3)])
    eval_model("order-1+base+hp7+prev2b4", 1, [(br, 5), (hpr7, 7), (p2b4, 5)])
    eval_model("order-1+base+hp7+qrun4", 1, [(br, 5), (hpr7, 7), (qrun, 4)])
    eval_model("order-1+base+hp7+nextbase", 1, [(br, 5), (hpr7, 7), (nbr, 5)])
    eval_model("order-1+base+hp7+prevbase", 1, [(br, 5), (hpr7, 7), (pbr, 5)])
    eval_model("order-1+base+hp7+pos4", 1, [(br, 5), (hpr7, 7), (pos4, 4)])
    eval_model("order-1+base+hp4+prev2b2", 1, [(br, 5), (hpr4, 4), (p2b2, 3)])
    eval_model("order-1+base+hp10+prev2b2", 1, [(br, 5), (hpr10, 10), (p2b2, 3)])
    print(f"done in {time.time()-t0:.1f}s")

if __name__ == "__main__":
    main()
