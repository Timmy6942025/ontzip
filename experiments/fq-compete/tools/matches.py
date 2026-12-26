#!/usr/bin/env python3
"""Analyze exact match structure between reads: match lengths, coverage, identity."""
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
    rng = np.random.default_rng(11)
    N = 300
    idx = rng.choice(n, size=N, replace=False)
    sample = [seqs[i] for i in idx]
    enc = [encode2bit(s) for s in sample]
    k = 19
    from collections import defaultdict
    table = defaultdict(list)
    for j, a in enumerate(enc):
        h = kmer_hashes(a, k)
        for p in range(len(h)):
            v = int(h[p])
            if v != 0xffffffffffffffff:
                lst = table[v]
                if len(lst) < 4:
                    lst.append((j, p))
    print(f"table built: {len(table)} distinct 19-mers in {time.time()-t0:.1f}s", flush=True)
    total_bases = 0
    matched_bases = 0
    match_lens = []
    for j, a in enumerate(enc):
        L = len(a)
        total_bases += L
        h = kmer_hashes(a, k)
        i = 0
        while i < L - k + 1:
            v = int(h[i])
            best_len = 0
            if v != 0xffffffffffffffff:
                for (rj, rp) in table[v]:
                    if rj == j: continue
                    ra = enc[rj]
                    ml = k
                    lim = min(L - i, len(ra) - rp)
                    while ml < lim and a[i + ml] == ra[rp + ml]:
                        ml += 1
                    if ml > best_len:
                        best_len = ml
            if best_len >= 30:
                matched_bases += best_len
                match_lens.append(best_len)
                i += best_len
            else:
                i += 1
    print(f"greedy exact matches >=30bp: matched {matched_bases}/{total_bases} = {matched_bases/total_bases*100:.2f}% of bases, {len(match_lens)} matches", flush=True)
    if match_lens:
        ml = np.array(match_lens)
        print(f"match len: mean={ml.mean():.1f} median={np.median(ml):.0f} p90={np.percentile(ml,90):.0f} max={ml.max()}", flush=True)
        for th in [30, 50, 100, 200, 500]:
            print(f"  matches >= {th}: count={int((ml>=th).sum())} bases={int(ml[ml>=th].sum())} ({ml[ml>=th].sum()/total_bases*100:.2f}%)", flush=True)
    print(f"done in {time.time()-t0:.1f}s")

if __name__ == "__main__":
    main()
