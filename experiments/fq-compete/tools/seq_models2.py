#!/usr/bin/env python3
"""Sequence model exploration: order-8 + hp features, precision."""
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
    return seqs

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
    seqs = load()
    n = len(seqs)
    ntrain = int(n * 0.8)
    bmap = np.zeros(256, dtype=np.int32)
    bmap[ord('A')] = 0; bmap[ord('C')] = 1; bmap[ord('G')] = 2; bmap[ord('T')] = 3; bmap[ord('N')] = 4
    br = [bmap[np.frombuffer(s, dtype=np.uint8)] for s in seqs]
    def shift_hp(h):
        out = np.zeros_like(h)
        if len(h) > 1: out[1:] = h[:-1]
        return out
    hp7 = [shift_hp(hp_bucket(runlen_vec(b), [1, 2, 3, 5, 9, 19])) for b in br]
    hp4 = [shift_hp(hp_bucket(runlen_vec(b), [1, 2, 4])) for b in br]
    print(f"loaded in {time.time()-t0:.1f}s", flush=True)

    def eval_model(name, order, extras, M):
        E = 1
        for _, nv in extras: E *= nv
        nctx = (4 ** order) * E
        def keys_for(lo, hi):
            parts = []
            for i in range(lo, hi):
                b = br[i]; L = len(b)
                if L == 0: continue
                ctx = np.zeros(L, dtype=np.int64)
                for j in range(1, order + 1):
                    prev = np.zeros(L, dtype=np.int64)
                    if L > j: prev[j:] = b[:-j]
                    ctx = ctx * 4 + prev
                for arrs, nv in extras:
                    ctx = ctx * nv + arrs[i]
                parts.append(ctx * 4 + b)
            return np.concatenate(parts)
        ktr = keys_for(0, ntrain); kte = keys_for(ntrain, n)
        tr = np.bincount(ktr, minlength=nctx * 4).reshape(nctx, 4)
        te = np.bincount(kte, minlength=nctx * 4).reshape(nctx, 4)
        alpha = 0.5
        bits = 0.0
        chunk = 16384
        for lo in range(0, nctx, chunk):
            hi = min(nctx, lo + chunk)
            t = tr[lo:hi].astype(np.float64); e = te[lo:hi].astype(np.float64)
            ntr = t.sum(axis=1)
            num = ntr + alpha * 4; den = t + alpha
            with np.errstate(divide="ignore", invalid="ignore"):
                bits += float(np.where(e > 0, e * np.log2(num[:, None] / den), 0.0).sum())
        n_test = len(kte)
        full = tr + te
        freqs = np.zeros_like(full)
        used = np.nonzero(full.sum(axis=1) > 0)[0]
        for c in used: freqs[c] = quantize_row(full[c], M)
        nz = np.nonzero(full)
        qbits = float(np.sum(full[nz] * np.log2(M / freqs[nz])))
        sp = encode_table_sparse(freqs)
        zs = len(zstd.ZstdCompressor(level=19).compress(sp))
        total_bases = sum(len(b) for b in br)
        est = qbits / 8 / 1e6
        print(f"  {name:24s} M={M:4d} test={bits/n_test:.4f} quant={qbits/total_bases:.4f} stream={est:.2f}MB table_sparse={len(sp)/1e3:.0f}KB zstd={zs/1e3:.0f}KB total={est+zs/1e6:.2f}MB used={len(used)}", flush=True)

    eval_model("order-8", 8, [], 1024)
    eval_model("order-8", 8, [], 2048)
    eval_model("order-8", 8, [], 4096)
    eval_model("order-8+hp4", 8, [(hp4, 4)], 1024)
    eval_model("order-8+hp7", 8, [(hp7, 7)], 1024)
    eval_model("order-7+hp7", 7, [(hp7, 7)], 1024)
    print(f"done in {time.time()-t0:.1f}s")

if __name__ == "__main__":
    main()
