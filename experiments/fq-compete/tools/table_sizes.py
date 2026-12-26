#!/usr/bin/env python3
"""Measure rANS table serialization sizes for candidate sequence/quality models."""
import subprocess, math, time, struct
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

def hp_bucket(run):
    b = np.zeros_like(run)
    b[run == 2] = 1
    b[run == 3] = 2
    b[(run >= 4) & (run <= 5)] = 3
    b[(run >= 6) & (run <= 9)] = 4
    b[(run >= 10) & (run <= 19)] = 5
    b[run >= 20] = 6
    return b

def quantize(counts, M=4096):
    # counts: (nctx, A) int; returns freqs (nctx, A) uint16 summing to M per used row
    c = counts.astype(np.float64)
    tot = c.sum(axis=1)
    f = np.zeros_like(counts, dtype=np.int64)
    used = tot > 0
    cu = c[used]; tu = tot[used]
    fu = np.floor(cu * M / tu[:, None]).astype(np.int64)
    # ensure >=1 for present symbols
    present = cu > 0
    fu = np.where(present & (fu < 1), 1, fu)
    # adjust to sum M: add to largest symbol, subtract from largest if over
    diff = M - fu.sum(axis=1)
    argmax = np.argmax(fu, axis=1)
    rows = np.arange(fu.shape[0])
    fu[rows, argmax] += diff
    # if any negative (shouldn't happen), fix
    assert (fu >= 0).all()
    f[used] = fu
    return f.astype(np.uint16)

def varint_len(x):
    n = 1
    while x >= 128:
        x >>= 7; n += 1
    return n

def zigzag(x):
    return (x << 1) ^ (x >> 63) if x < 0 else (x << 1)

def encode_table_sparse(freqs, A):
    # for each used context: ctx delta varint, n_present u8, then (sym u8, freq varint) pairs
    out = bytearray()
    used = np.nonzero(freqs.sum(axis=1) > 0)[0]
    prev = 0
    for ctx in used:
        d = int(ctx) - prev; prev = int(ctx)
        out += bytes([d & 0x7f | 0x80]) if d >= 128 else bytes([d])
        if d >= 128:
            d >>= 7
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

def encode_table_dense_delta(freqs, A, parent_shift):
    # dense: for each ctx, for each sym 0..A-2: zigzag varint(freq - parent_freq)
    out = bytearray()
    nctx = freqs.shape[0]
    for ctx in range(nctx):
        row = freqs[ctx]
        if row.sum() == 0:
            continue
        prow = freqs[ctx >> parent_shift] if parent_shift > 0 else None
        for s in range(A - 1):
            v = int(row[s]) - (int(prow[s]) if prow is not None else 0)
            z = (v << 1) ^ (v >> 63) if v < 0 else (v << 1)
            while z >= 128:
                out.append((z & 0x7f) | 0x80); z >>= 7
            out.append(z)
    return bytes(out)

def zsize(b):
    c = zstd.ZstdCompressor(level=19)
    return len(c.compress(b))

def main():
    t0 = time.time()
    seqs, quals = load()
    n = len(seqs)
    bmap = np.zeros(256, dtype=np.int32)
    bmap[ord('A')] = 0; bmap[ord('C')] = 1; bmap[ord('G')] = 2; bmap[ord('T')] = 3; bmap[ord('N')] = 4
    sr = [bmap[np.frombuffer(s, dtype=np.uint8)] for s in seqs]
    allq = b"".join(quals)
    qa = np.frombuffer(allq, dtype=np.uint8)
    qc = np.bincount(qa, minlength=256)
    nzq = np.nonzero(qc)[0].astype(np.int32)
    K = len(nzq)
    remap = np.zeros(256, dtype=np.int32); remap[nzq] = np.arange(K, dtype=np.int32)
    qr = [remap[np.frombuffer(q, dtype=np.uint8)] for q in quals]
    br = sr
    hpr = [hp_bucket(runlen_vec(b)) for b in br]
    print(f"loaded K={K} in {time.time()-t0:.1f}s", flush=True)

    # ---- sequence tables ----
    print("SEQUENCE tables (A=4):", flush=True)
    for order in [6, 7, 8, 9]:
        nctx = 5 ** order
        counts = np.zeros(nctx * 5, dtype=np.int64)
        for i in range(n):
            b = sr[i]; L = len(b)
            if L == 0: continue
            ctx = np.zeros(L, dtype=np.int64)
            for j in range(1, order + 1):
                prev = np.full(L, 4, dtype=np.int64)
                if L > j: prev[j:] = b[:-j]
                ctx = ctx * 5 + prev
            counts += np.bincount(ctx * 5 + b, minlength=nctx * 5)
        counts = counts.reshape(nctx, 5)
        freqs = quantize(counts, 4096)
        used = int((freqs.sum(axis=1) > 0).sum())
        # dense 12-bit packed: 4 freqs * 12 bits = 6 bytes per used ctx (store 3 freqs, 4th derived)
        dense3 = used * 6
        sp = encode_table_sparse(freqs, 5)
        dd = encode_table_dense_delta(freqs, 5, 2)
        print(f"  order-{order}: used_ctx={used} dense3={dense3/1e3:.1f}KB sparse={len(sp)/1e3:.1f}KB (zstd {zsize(sp)/1e3:.1f}KB) delta={len(dd)/1e3:.1f}KB (zstd {zsize(dd)/1e3:.1f}KB)", flush=True)
        del counts, freqs

    # ---- quality tables ----
    print("QUALITY tables (A=89):", flush=True)
    SENT = K; base = K + 1
    def q_table(name, order, extras=None):
        E = 1
        if extras:
            for _, nv in extras: E *= nv
        nctx = (base ** order) * E
        counts = np.zeros(nctx * K, dtype=np.int64)
        for i in range(n):
            q = qr[i]; L = len(q)
            if L == 0: continue
            ctx = np.zeros(L, dtype=np.int64)
            for j in range(1, order + 1):
                prev = np.full(L, SENT, dtype=np.int64)
                if L > j: prev[j:] = q[:-j]
                ctx = ctx * base + prev
            if extras:
                for arrs, nv in extras:
                    ctx = ctx * nv + arrs[i]
            counts += np.bincount(ctx * K + q, minlength=nctx * K)
        counts = counts.reshape(nctx, K)
        freqs = quantize(counts, 4096)
        used = int((freqs.sum(axis=1) > 0).sum())
        dense = used * K * 12 // 8
        sp = encode_table_sparse(freqs, K)
        dd = encode_table_dense_delta(freqs, K, 1)
        print(f"  {name:22s}: nctx={nctx} used={used} dense12={dense/1e3:.1f}KB sparse={len(sp)/1e3:.1f}KB (zstd {zsize(sp)/1e3:.1f}KB) delta={len(dd)/1e3:.1f}KB (zstd {zsize(dd)/1e3:.1f}KB)", flush=True)
        del counts, freqs

    q_table("order-1", 1)
    q_table("order-2", 2)
    q_table("order-1+base+hp", 1, extras=[(br, 5), (hpr, 7)])
    q_table("order-2+base", 2, extras=[(br, 5)])
    q_table("order-2+hp", 2, extras=[(hpr, 7)])
    print(f"done in {time.time()-t0:.1f}s")

if __name__ == "__main__":
    main()
