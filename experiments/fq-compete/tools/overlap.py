#!/usr/bin/env python3
"""Measure cross-read sequence overlap in the FASTQ corpus (forward + reverse complement)."""
import subprocess, time
import numpy as np

FASTQ = "/Users/Timothy/ontzip/corpora/gm24631_271.fastq.gz"
B = np.uint64(0x9E3779B97F4A7C15)
INVB = np.uint64(pow(int(B), -1, 1 << 64))

def load():
    p = subprocess.Popen(["gzip", "-dc", FASTQ], stdout=subprocess.PIPE, bufsize=1 << 20)
    data = p.stdout.read(); p.wait()
    lines = data.split(b"\n")
    if lines and lines[-1] == b"": lines.pop()
    n = len(lines) // 4
    seqs = [lines[4*i+1] for i in range(n)]
    return seqs

def encode2bit(s):
    a = np.frombuffer(s, dtype=np.uint8)
    out = np.full(len(a), 4, dtype=np.uint8)
    out[a == ord('A')] = 0
    out[a == ord('C')] = 1
    out[a == ord('G')] = 2
    out[a == ord('T')] = 3
    return out

def rc_2bit(a):
    comp = np.array([3, 2, 1, 0, 4], dtype=np.uint8)
    return comp[a[::-1]]

def kmer_hashes(a, k):
    L = len(a)
    if L < k: return np.zeros(0, dtype=np.uint64)
    pw = np.multiply.accumulate(np.full(L, B, dtype=np.uint64))  # B^1..B^L
    P = np.zeros(L + 1, dtype=np.uint64)
    np.cumsum(a.astype(np.uint64) * pw, out=P[1:])
    ipw = np.multiply.accumulate(np.full(L, INVB, dtype=np.uint64))  # B^-1..B^-L
    h = (P[k:] - P[:-k]) * ipw[:L - k + 1]
    inv = np.cumsum((a >= 4).astype(np.int32))
    bad = (inv[k - 1:] - np.concatenate(([0], inv[:-k]))) > 0
    h[bad] = np.uint64(0xffffffffffffffff)
    return h

def minimizers(a, k, w):
    h = kmer_hashes(a, k)
    if len(h) == 0: return np.zeros(0, dtype=np.uint64)
    if len(h) < w:
        return np.array([h.min()], dtype=np.uint64)
    from numpy.lib.stride_tricks import sliding_window_view
    sw = sliding_window_view(h, w)
    mins = sw.min(axis=1)
    keep = np.ones(len(mins), dtype=bool)
    keep[1:] = mins[1:] != mins[:-1]
    return mins[keep]

def main():
    t0 = time.time()
    seqs = load()
    n = len(seqs)
    print(f"loaded {n} reads, {sum(len(s) for s in seqs)} bases in {time.time()-t0:.1f}s", flush=True)
    k = 19; w = 32
    t1 = time.time()
    all_min = []; read_of = []
    for i, s in enumerate(seqs):
        a = encode2bit(s)
        mf = minimizers(a, k, w)
        mr = minimizers(rc_2bit(a), k, w)
        all_min.append(mf); read_of.append(np.full(len(mf), i, dtype=np.int32))
        all_min.append(mr); read_of.append(np.full(len(mr), i, dtype=np.int32))
    mins = np.concatenate(all_min)
    rof = np.concatenate(read_of)
    print(f"total minimizers (fwd+rc): {len(mins)} in {time.time()-t1:.1f}s", flush=True)
    order = np.argsort(mins, kind='stable')
    ms = mins[order]; rs = rof[order]
    same = np.ones(len(ms), dtype=bool)
    same[1:] = ms[1:] != ms[:-1]
    gstart = np.nonzero(same)[0]
    gend = np.append(gstart[1:], len(ms))
    shared_m = 0
    shared_reads = np.zeros(n, dtype=bool)
    for a, b in zip(gstart, gend):
        if b - a >= 2:
            reads = np.unique(rs[a:b])
            if len(reads) >= 2:
                shared_m += b - a
                shared_reads[reads] = True
    print(f"minimizers in multi-read groups: {shared_m}/{len(ms)} = {shared_m/len(ms)*100:.3f}%", flush=True)
    print(f"reads with any shared minimizer: {shared_reads.sum()}/{n}", flush=True)
    # direct 19-mer hit rate: 50 query reads vs 50 ref reads
    rng = np.random.default_rng(1)
    ref_idx = rng.choice(n, size=50, replace=False)
    qry_idx = rng.choice(n, size=50, replace=False)
    ref_set = set()
    for i in ref_idx:
        a = encode2bit(seqs[i])
        h = kmer_hashes(a, k)
        h = h[h != np.uint64(0xffffffffffffffff)]
        ref_set.update(h.tolist())
    ref_arr = np.fromiter(ref_set, dtype=np.uint64)
    hits = 0; tot = 0
    for i in qry_idx:
        a = encode2bit(seqs[i])
        h = kmer_hashes(a, k)
        h = h[h != np.uint64(0xffffffffffffffff)]
        tot += len(h)
        hits += int(np.isin(h, ref_arr).sum())
    print(f"19-mer hit rate of 50 query reads against 50 ref reads: {hits}/{tot} = {hits/tot*100:.5f}%", flush=True)
    print(f"done in {time.time()-t0:.1f}s")

if __name__ == "__main__":
    main()
