#!/usr/bin/env python3
"""Evaluate quality models with order-1 table compression estimate."""
import subprocess, time
import numpy as np

FASTQ = "/Users/Timothy/ontzip/corpora/gm24631_271.fastq.gz"

def load():
    p = subprocess.Popen(["gzip", "-dc", FASTQ], stdout=subprocess.PIPE, bufsize=1 << 20)
    data = p.stdout.read(); p.wait()
    lines = data.split(b"\n")
    if lines and lines[-1] == b"": lines.pop()
    n = len(lines) // 4
    return [lines[4*i+1] for i in range(n)], [lines[4*i+3] for i in range(n)]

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

def put_varint(out, x):
    while x >= 128:
        out.append((x & 0x7f) | 0x80); x >>= 7
    out.append(x)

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
    pbr = []
    nbr = []
    p2br = []
    for b in br:
        pb = np.full(len(b), 4, dtype=np.int32)
        if len(b) > 1: pb[1:] = b[:-1]
        pbr.append(pb)
        nb = np.full(len(b), 4, dtype=np.int32)
        if len(b) > 1: nb[:-1] = b[1:]
        nbr.append(nb)
        p2 = np.full(len(b), 4, dtype=np.int32)
        if len(b) > 2: p2[2:] = b[:-2]
        p2br.append(p2)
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
        used = np.nonzero(full.sum(axis=1) > 0)[0]
        tbl = bytearray()
        qbits = 0.0
        for c in used:
            f = quantize_row(full[c], 4096)
            nz = np.nonzero(f > 0)[0]
            qbits += float(np.sum(full[c][nz] * np.log2(4096 / f[nz])))
            put_varint(tbl, len(nz))
            prev_sym = -1
            for s in nz:
                tbl.append(int(s) - prev_sym - 1)
                put_varint(tbl, int(f[s]))
                prev_sym = int(s)
        tb = bytes(tbl)
        o1 = order1_bits(tb) / 8
        total_bases = sum(len(q) for q in qr)
        stream_mb = qbits / 8 / 1e6
        print(f"  {name:40s} test={bits/n_test:.4f} stream={stream_mb:.2f}MB tbl_raw={len(tb)/1e3:.0f}KB tbl_o1={o1/1e3:.0f}KB total={stream_mb+o1/1e6:.2f}MB used={len(used)}", flush=True)

    eval_model("order-1+base+hp7+prevbase", 1, [(br, 5), (hp7, 7), (pbr, 5)])
    eval_model("order-1+base+hp7+prevbase+nextbase", 1, [(br, 5), (hp7, 7), (pbr, 5), (nbr, 5)])
    eval_model("order-1+base+hp7+prevbase+nextbase+prev2base", 1, [(br, 5), (hp7, 7), (pbr, 5), (nbr, 5), (p2br, 5)])
    eval_model("order-2+base+hp2", 2, [(br, 5), (hp7, 7)])
    eval_model("order-2+base+hp7", 2, [(br, 5), (hp7, 7)])
    print(f"done in {time.time()-t0:.1f}s")

if __name__ == "__main__":
    main()
