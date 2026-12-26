#!/usr/bin/env python3
"""Quality model exploration: homopolymer + read position features."""
import subprocess, time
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

def quantize_row(c, M):
    tot = c.sum()
    if tot == 0: return np.zeros_like(c)
    f = np.floor(c * M / tot).astype(np.int64)
    f = np.where((c > 0) & (f < 1), 1, f)
    diff = M - f.sum()
    f[np.argmax(f)] += diff
    return f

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
    hp7 = [hp_bucket(runlen_vec(b), [1, 2, 3, 5, 9, 19]) for b in br]
    hp10 = [hp_bucket(runlen_vec(b), [1, 2, 3, 4, 5, 7, 11, 19, 39]) for b in br]
    pbr = []
    for b in br:
        pb = np.full(len(b), 4, dtype=np.int32)
        if len(b) > 1: pb[1:] = b[:-1]
        pbr.append(pb)
    nbr = []
    for b in br:
        nb = np.full(len(b), 4, dtype=np.int32)
        if len(b) > 1: nb[:-1] = b[1:]
        nbr.append(nb)
    pos4 = []
    posq4 = []
    posq8 = []
    for q in qr:
        L = len(q); p = np.arange(L, dtype=np.int64)
        b = np.zeros(L, dtype=np.int32)
        b[p >= 1] = 1; b[p >= 4] = 2; b[p >= 16] = 3
        pos4.append(b)
        posq4.append(((p * 4) // max(L, 1)).astype(np.int32))
        posq8.append(((p * 8) // max(L, 1)).astype(np.int32))
    qrun = []
    for q in qr:
        r = runlen_vec(q)
        b = np.zeros_like(r)
        b[r == 2] = 1; b[r == 3] = 2; b[r >= 4] = 3
        qrun.append(b)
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
        freqs = np.zeros_like(full)
        used = np.nonzero(full.sum(axis=1) > 0)[0]
        for c in used: freqs[c] = quantize_row(full[c], 4096)
        nz = np.nonzero(full)
        qbits = float(np.sum(full[nz] * np.log2(4096 / freqs[nz])))
        sp = encode_table_sparse(freqs)
        zs = len(zstd.ZstdCompressor(level=19).compress(sp))
        total_bases = sum(len(q) for q in qr)
        stream_mb = qbits / 8 / 1e6
        print(f"  {name:36s} test={bits/n_test:.4f} quant={qbits/total_bases:.4f} stream={stream_mb:.2f}MB table_zstd={zs/1e3:.0f}KB total={stream_mb+zs/1e6:.2f}MB used={len(used)}", flush=True)

    eval_model("order-1+base+hp7+prevbase", 1, [(br, 5), (hp7, 7), (pbr, 5)])
    eval_model("order-1+base+hp7+prevbase+pos4", 1, [(br, 5), (hp7, 7), (pbr, 5), (pos4, 4)])
    eval_model("order-1+base+hp7+prevbase+posq4", 1, [(br, 5), (hp7, 7), (pbr, 5), (posq4, 4)])
    eval_model("order-1+base+hp7+prevbase+posq8", 1, [(br, 5), (hp7, 7), (pbr, 5), (posq8, 8)])
    eval_model("order-1+base+hp7+posq4", 1, [(br, 5), (hp7, 7), (posq4, 4)])
    eval_model("order-1+base+hp10+prevbase", 1, [(br, 5), (hp10, 10), (pbr, 5)])
    eval_model("order-1+base+hp7+prevbase+qrun4", 1, [(br, 5), (hp7, 7), (pbr, 5), (qrun, 4)])
    eval_model("order-1+base+hp7+prevbase+nextbase", 1, [(br, 5), (hp7, 7), (pbr, 5), (nbr, 5)])
    eval_model("order-1+base+hp7+prevbase+posq4+qrun4", 1, [(br, 5), (hp7, 7), (pbr, 5), (posq4, 4), (qrun, 4)])
    print(f"done in {time.time()-t0:.1f}s")

if __name__ == "__main__":
    main()
