#!/usr/bin/env python3
"""Test order-9 sequence table compression via delta from order-8 suffix."""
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
    return [lines[4*i+1] for i in range(n)]

def quantize_row(c, M):
    tot = c.sum()
    if tot == 0: return np.zeros_like(c)
    f = np.floor(c * M / tot).astype(np.int64)
    f = np.where((c > 0) & (f < 1), 1, f)
    diff = M - f.sum()
    f[np.argmax(f)] += diff
    return f

def main():
    t0 = time.time()
    seqs = load()
    bmap = np.zeros(256, dtype=np.int32)
    bmap[ord('A')] = 0; bmap[ord('C')] = 1; bmap[ord('G')] = 2; bmap[ord('T')] = 3; bmap[ord('N')] = 4
    br = [bmap[np.frombuffer(s, dtype=np.uint8)] for s in seqs]
    tables = {}
    for order in [8, 9]:
        nctx = 4 ** order
        counts = np.zeros(nctx * 4, dtype=np.int64)
        for b in br:
            L = len(b)
            if L <= order: continue
            n = L - order
            ctx = np.zeros(n, dtype=np.int64)
            for j in range(order):
                ctx = ctx * 4 + b[j:n + j]
            counts += np.bincount(ctx * 4 + b[order:], minlength=nctx * 4)
        counts = counts.reshape(nctx, 4)
        freqs = np.zeros_like(counts)
        used = np.nonzero(counts.sum(axis=1) > 0)[0]
        for c in used: freqs[c] = quantize_row(counts[c], 1024)
        packed = (freqs[:, 0] | (freqs[:, 1] << 10) | (freqs[:, 2] << 20)).astype(np.uint32)
        raw = packed.tobytes()
        zs = len(zstd.ZstdCompressor(level=19).compress(raw))
        print(f"order-{order}: used={len(used)} raw={len(raw)/1e3:.0f}KB zstd={zs/1e3:.0f}KB", flush=True)
        tables[order] = (counts, freqs)
    # delta of order-9 freqs from order-8 suffix freqs
    c9, f9 = tables[9]
    c8, f8 = tables[8]
    f9r = f9.reshape(4, 4**8, 4)
    d = f9r - f8[None, :, :]
    print("delta range", d.min(), d.max(), "nonzero frac", (d != 0).mean())
    nzctx = np.nonzero((d != 0).any(axis=2))
    print(f"contexts with nonzero delta: {len(nzctx[0])}/{4*4**8} = {len(nzctx[0])/(4*4**8)*100:.1f}%")
    vals = d[d != 0]
    vc = np.bincount((vals + 1024).astype(np.int32), minlength=2049)
    p = vc[vc > 0] / vc.sum()
    ent = -(p * np.log2(p)).sum()
    print(f"delta value entropy={ent:.2f} bits, count={len(vals)}, est={len(vals)*ent/8/1e3:.0f}KB")
    # sparse: per context with nonzero delta, store ctx index delta + 3 deltas as int16
    idx = nzctx[0].astype(np.int64) * 4**8 + nzctx[1]
    out = bytearray()
    prev = 0
    for i in idx:
        dd = int(i) - prev; prev = int(i)
        while dd >= 128:
            out.append((dd & 0x7f) | 0x80); dd >>= 7
        out.append(dd)
        for k in range(4):
            v = int(d.reshape(-1, 4)[i, k])
            zz = (v << 1) ^ (v >> 63)
            while zz >= 128:
                out.append((zz & 0x7f) | 0x80); zz >>= 7
            out.append(zz)
    print(f"sparse delta raw={len(out)/1e3:.0f}KB zstd={len(zstd.ZstdCompressor(level=19).compress(bytes(out)))/1e3:.0f}KB")
    print(f"done in {time.time()-t0:.1f}s")

if __name__ == "__main__":
    main()
