#!/usr/bin/env python3
"""Mismatch-tolerant match analysis: alignment lengths, identity, estimated cost."""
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

def extend(a, ra, i, rp, L, RL):
    # extend right allowing mismatches; stop when mismatch rate over last 64bp > 25%
    ml = 0; mm = 0
    lim = min(L - i, RL - rp)
    last_bad = 0
    while ml < lim:
        if a[i + ml] != ra[rp + ml]:
            mm += 1
        ml += 1
        if ml >= 64 and mm * 4 > ml:
            # trim back to last good window
            break
    return ml, mm

def main():
    t0 = time.time()
    seqs = load()
    n = len(seqs)
    rng = np.random.default_rng(11)
    N = 150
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
    print(f"table built in {time.time()-t0:.1f}s", flush=True)
    total_bases = 0
    aligned_bases = 0
    aligned_mm = 0
    align_lens = []
    for j, a in enumerate(enc):
        L = len(a)
        total_bases += L
        h = kmer_hashes(a, k)
        i = 0
        while i < L - k + 1:
            v = int(h[i])
            best = (0, 0, None)
            if v != 0xffffffffffffffff:
                for (rj, rp) in table[v]:
                    if rj == j: continue
                    ra = enc[rj]
                    ml, mm = extend(a, ra, i, rp, L, len(ra))
                    # score: length - 3*mismatches
                    score = ml - 3 * mm
                    if score > best[0]:
                        best = (score, ml, mm)
            if best[1] >= 40 and best[1] - 3 * best[2] >= 25:
                ml = best[1]; mm = best[2]
                aligned_bases += ml
                aligned_mm += mm
                align_lens.append((ml, mm))
                i += ml
            else:
                i += 1
    print(f"mismatch-tolerant matches: aligned {aligned_bases}/{total_bases} = {aligned_bases/total_bases*100:.2f}% of bases, mismatches {aligned_mm} ({aligned_mm/max(aligned_bases,1)*100:.1f}% identity loss), {len(align_lens)} alignments", flush=True)
    if align_lens:
        al = np.array([x[0] for x in align_lens])
        am = np.array([x[1] for x in align_lens])
        ident = 1.0 - am / np.maximum(al, 1)
        print(f"align len: mean={al.mean():.1f} median={np.median(al):.0f} p90={np.percentile(al,90):.0f} max={al.max()}", flush=True)
        for lo, hi in [(0.0, 0.7), (0.7, 0.8), (0.8, 0.85), (0.85, 0.9), (0.9, 0.95), (0.95, 1.01)]:
            sel = (ident >= lo) & (ident < hi)
            print(f"  identity [{lo:.2f},{hi:.2f}): count={int(sel.sum())} bases={int(al[sel].sum())} ({al[sel].sum()/total_bases*100:.2f}%) mean_len={al[sel].mean() if sel.any() else 0:.0f}", flush=True)
        for th in [40, 100, 200, 300]:
            sel = al >= th
            print(f"  alignments >= {th}: count={int(sel.sum())} bases={int(al[sel].sum())} ({al[sel].sum()/total_bases*100:.2f}%)", flush=True)
    print(f"done in {time.time()-t0:.1f}s")

if __name__ == "__main__":
    main()
