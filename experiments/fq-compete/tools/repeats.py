#!/usr/bin/env python3
"""Quantify repeat content: shared 19-mers and long exact matches between reads."""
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
    return [lines[4*i+1] for i in range(n)]

def encode2bit(s):
    a = np.frombuffer(s, dtype=np.uint8)
    out = np.full(len(a), 4, dtype=np.uint8)
    out[a == ord('A')] = 0
    out[a == ord('C')] = 1
    out[a == ord('G')] = 2
    out[a == ord('T')] = 3
    return out

def kmer_hashes(a, k):
    L = len(a)
    if L < k: return np.zeros(0, dtype=np.uint64)
    pw = np.multiply.accumulate(np.full(L, B, dtype=np.uint64))
    P = np.zeros(L + 1, dtype=np.uint64)
    np.cumsum(a.astype(np.uint64) * pw, out=P[1:])
    ipw = np.multiply.accumulate(np.full(L, INVB, dtype=np.uint64))
    h = (P[k:] - P[:-k]) * ipw[:L - k + 1]
    inv = np.cumsum((a >= 4).astype(np.int32))
    bad = (inv[k - 1:] - np.concatenate(([0], inv[:-k]))) > 0
    h[bad] = np.uint64(0xffffffffffffffff)
    return h

def main():
    t0 = time.time()
    seqs = load()
    n = len(seqs)
    rng = np.random.default_rng(7)
    idx = rng.choice(n, size=1000, replace=False)
    k = 19
    hashes = []
    read_of = []
    pos_of = []
    for j, i in enumerate(idx):
        a = encode2bit(seqs[i])
        h = kmer_hashes(a, k)
        valid = h != np.uint64(0xffffffffffffffff)
        hashes.append(h[valid])
        read_of.append(np.full(int(valid.sum()), j, dtype=np.int32))
        pos_of.append(np.nonzero(valid)[0].astype(np.int32))
    H = np.concatenate(hashes); R = np.concatenate(read_of); P = np.concatenate(pos_of)
    print(f"sample: 1000 reads, {sum(len(seqs[i]) for i in idx)} bases, {len(H)} valid 19-mers in {time.time()-t0:.1f}s", flush=True)
    order = np.argsort(H, kind='stable')
    Hs = H[order]; Rs = R[order]; Ps = P[order]
    same = np.ones(len(Hs), dtype=bool)
    same[1:] = Hs[1:] != Hs[:-1]
    gstart = np.nonzero(same)[0]
    gend = np.append(gstart[1:], len(Hs))
    # count k-mers in groups with >=2 distinct reads
    shared = 0
    for a, b in zip(gstart, gend):
        if b - a >= 2:
            if len(np.unique(Rs[a:b])) >= 2:
                shared += b - a
    print(f"19-mers shared across >=2 reads: {shared}/{len(Hs)} = {shared/len(Hs)*100:.2f}%", flush=True)
    # coverage by maximal exact matches >= 50bp: for each read, mark positions covered by
    # any match of length >= 50 to another read (using shared 19-mer runs)
    # Build per-read arrays of shared positions: a position p is in a shared 19-mer if the k-mer at p is shared.
    # Then find runs of consecutive shared positions >= 50-19+1 = 32 -> match length >= 50.
    # Simpler: compute for each read the fraction of positions covered by shared 19-mers.
    covered = np.zeros(len(Hs), dtype=bool)
    for a, b in zip(gstart, gend):
        if b - a >= 2:
            if len(np.unique(Rs[a:b])) >= 2:
                covered[a:b] = True
    # per read: positions of covered kmers
    total_bases = 0; covered_bases = 0
    for j in range(1000):
        m = R == j
        if not m.any(): continue
        L = len(seqs[idx[j]])
        total_bases += L
        ps = np.sort(P[m][covered[m]])
        if len(ps) == 0: continue
        # merge intervals [p, p+k)
        # count union length
        starts = ps; ends = ps + k
        # merge
        cur_s = starts[0]; cur_e = ends[0]; cov = 0
        for s, e in zip(starts[1:], ends[1:]):
            if s <= cur_e:
                if e > cur_e: cur_e = e
            else:
                cov += cur_e - cur_s
                cur_s = s; cur_e = e
        cov += cur_e - cur_s
        covered_bases += cov
    print(f"bases covered by shared 19-mers: {covered_bases}/{total_bases} = {covered_bases/total_bases*100:.2f}%", flush=True)
    print(f"done in {time.time()-t0:.1f}s")

if __name__ == "__main__":
    main()
