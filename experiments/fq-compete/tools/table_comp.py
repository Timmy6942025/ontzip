#!/usr/bin/env python3
"""Measure compressibility of quality and sequence tables with order-0/order-1 models."""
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
    return [lines[4*i+1] for i in range(n)], [lines[4*i+3] for i in range(n)]

def quantize_row(c, M):
    tot = c.sum()
    if tot == 0: return np.zeros_like(c)
    f = np.floor(c * M / tot).astype(np.int64)
    f = np.where((c > 0) & (f < 1), 1, f)
    diff = M - f.sum()
    f[np.argmax(f)] += diff
    return f

def order0_bits(data):
    c = np.bincount(np.frombuffer(data, dtype=np.uint8), minlength=256).astype(np.float64)
    p = c[c > 0] / c.sum()
    return float(-(c[c > 0] * np.log2(p)).sum())

def order1_bits(data):
    a = np.frombuffer(data, dtype=np.uint8)
    if len(a) < 2: return 0.0
    ctx = a[:-1].astype(np.int32); sym = a[1:].astype(np.int32)
    idx = ctx * 256 + sym
    c = np.bincount(idx, minlength=65536).reshape(256, 256).astype(np.float64)
    tot = c.sum(axis=1)
    bits = 0.0
    for i in range(256):
        if tot[i] == 0: continue
        row = c[i][c[i] > 0]
        bits += float(-(row * np.log2(row / tot[i])).sum())
    return bits

def put_varint(out, x):
    while x >= 128:
        out.append((x & 0x7f) | 0x80); x >>= 7
    out.append(x)

def main():
    t0 = time.time()
    seqs, quals = load()
    allq = b"".join(quals)
    qa = np.frombuffer(allq, dtype=np.uint8)
    qc = np.bincount(qa, minlength=256)
    nzq = np.nonzero(qc)[0].astype(np.int32)
    K = len(nzq)
    remap = np.zeros(256, dtype=np.int32); remap[nzq] = np.arange(K, dtype=np.int32)
    bmap = np.zeros(256, dtype=np.int32)
    bmap[ord('A')] = 0; bmap[ord('C')] = 1; bmap[ord('G')] = 2; bmap[ord('T')] = 3; bmap[ord('N')] = 4
    def runlen_vec(a):
        L = len(a)
        if L == 0: return np.zeros(0, dtype=np.int32)
        idx = np.arange(L, dtype=np.int32)
        b = np.empty(L, dtype=bool); b[0] = True; b[1:] = a[1:] != a[:-1]
        starts = np.where(b, idx, 0); start = np.maximum.accumulate(starts)
        return idx - start + 1
    def hp_bucket(run, edges):
        b = np.zeros_like(run)
        for k, e in enumerate(edges): b[run > e] = k + 1
        return b
    nctx = (K + 1) * 5 * 7 * 5
    counts = np.zeros(nctx * K, dtype=np.int64)
    for s, q in zip(seqs, quals):
        qr = remap[np.frombuffer(q, dtype=np.uint8)]
        br = bmap[np.frombuffer(s, dtype=np.uint8)]
        hp = hp_bucket(runlen_vec(br), [1, 2, 3, 5, 9, 19])
        L = len(qr)
        prev = np.full(L, K, dtype=np.int64); prev[1:] = qr[:-1]
        pb = np.full(L, 4, dtype=np.int64); pb[1:] = br[:-1]
        ctx = (prev * 5 + pb) * 35 + br * 7 + hp
        counts += np.bincount(ctx * K + qr, minlength=nctx * K)
    counts = counts.reshape(nctx, K)
    used = np.nonzero(counts.sum(axis=1) > 0)[0]
    tbl = bytearray()
    for c in used:
        f = quantize_row(counts[c], 4096)
        nz = np.nonzero(f > 0)[0]
        put_varint(tbl, len(nz))
        prev_sym = -1
        for s in nz:
            tbl.append(int(s) - prev_sym - 1)
            put_varint(tbl, int(f[s]))
            prev_sym = int(s)
    tb = bytes(tbl)
    print(f"qual table: raw={len(tb)}B order0={order0_bits(tb)/8:.0f}B order1={order1_bits(tb)/8:.0f}B zstd={len(zstd.ZstdCompressor(level=19).compress(tb))}B")
    # seq table
    brs = [bmap[np.frombuffer(s, dtype=np.uint8)] for s in seqs]
    nctx_s = 65537
    cs = np.zeros(nctx_s * 4, dtype=np.int64)
    for b in brs:
        L = len(b)
        if L == 0: continue
        ctx = np.zeros(L, dtype=np.int64)
        for j in range(1, 9):
            prev = np.zeros(L, dtype=np.int64)
            if L > j: prev[j:] = b[:-j]
            ctx = ctx * 4 + prev
        # start context for first 8 positions
        ctx[:min(8, L)] = 65536
        cs += np.bincount(ctx * 4 + b, minlength=nctx_s * 4)
    cs = cs.reshape(nctx_s, 4)
    packed = np.zeros(nctx_s, dtype=np.uint32)
    for c in range(nctx_s):
        f = quantize_row(cs[c], 1024)
        if f[0] == 1024: f[0] = 1023; f[1] = 1
        elif f[1] == 1024: f[1] = 1023; f[0] = 1
        elif f[2] == 1024: f[2] = 1023; f[0] = 1
        elif f[3] == 1024: f[3] = 1023; f[0] = 1
        packed[c] = int(f[0]) | (int(f[1]) << 10) | (int(f[2]) << 20)
    raw = packed.tobytes()
    print(f"seq table: raw={len(raw)}B order0={order0_bits(raw)/8:.0f}B order1={order1_bits(raw)/8:.0f}B zstd={len(zstd.ZstdCompressor(level=19).compress(raw))}B")
    # delta of packed u32 between adjacent contexts
    d = np.diff(packed.astype(np.int64))
    dz = ((d << 1) ^ (d >> 63)).astype(np.uint64)
    # varint encode zigzag deltas
    out = bytearray()
    for v in dz:
        v = int(v)
        while v >= 128:
            out.append((v & 0x7f) | 0x80); v >>= 7
        out.append(v)
    print(f"seq table delta-varint: raw={len(out)}B order0={order0_bits(bytes(out))/8:.0f}B zstd={len(zstd.ZstdCompressor(level=19).compress(bytes(out)))}B")
    print(f"done in {time.time()-t0:.1f}s")

if __name__ == "__main__":
    main()
