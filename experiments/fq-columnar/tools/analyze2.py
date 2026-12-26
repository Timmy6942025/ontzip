#!/usr/bin/env python3
"""Entropy analysis: sequence order-k, homopolymer RLE, quality contexts."""
import gzip, sys, collections
import numpy as np

path = sys.argv[1] if len(sys.argv) > 1 else "corpora/gm24631_271.fastq.gz"

seqs = []
quals = []
with gzip.open(path, 'rb') as f:
    while True:
        h = f.readline()
        if not h:
            break
        s = f.readline().rstrip(b'\n')
        p = f.readline()
        q = f.readline().rstrip(b'\n')
        seqs.append(s)
        quals.append(q)

N = sum(len(s) for s in seqs)
print("records", len(seqs), "bases", N)

# ---------- sequence order-k ----------
lut = np.zeros(256, dtype=np.uint8)
lut[ord('A')] = 0; lut[ord('C')] = 1; lut[ord('G')] = 2; lut[ord('T')] = 3

def kt_entropy(counts, A):
    # counts: array (nctx, A) int64
    n = counts.sum(axis=1)
    tot = n.sum()
    nz = counts > 0
    c = counts[nz].astype(np.float64)
    nn = np.repeat(n, A).reshape(-1, A)[nz].astype(np.float64)
    # -sum c * log2((c+0.5)/(n+A/2)) / tot
    p = (c + 0.5) / (nn + A / 2.0)
    return float(-(c * np.log2(p)).sum() / tot)

print("\n== sequence order-k ==")
for k in range(0, 11):
    nctx = 4 ** k
    counts = np.zeros((nctx, 4), dtype=np.int64)
    for s in seqs:
        b = lut[np.frombuffer(s, dtype=np.uint8)]
        n = len(b)
        if n <= k:
            continue
        ctx = np.zeros(n - k, dtype=np.int64)
        for j in range(k):
            ctx = ctx * 4 + b[j:n - k + j]
        idx = ctx * 4 + b[k:]
        counts += np.bincount(idx, minlength=nctx * 4).reshape(nctx, 4)
    n = counts.sum(axis=1)
    nz = counts > 0
    c = counts[nz].astype(np.float64)
    nn = np.repeat(n, 4).reshape(-1, 4)[nz].astype(np.float64)
    plug = float(-(c * np.log2(c / nn)).sum() / N)
    kt = kt_entropy(counts, 4)
    # table cost: 4 freqs * 2 bytes per context (12-bit)
    print(f"k={k:2d} ctx={nctx:8d} plug={plug:.5f} kt={kt:.5f} bits/base  kt_bytes={kt*N/8:,.0f}  table12={nctx*4*2:,}")

# ---------- homopolymer runs ----------
print("\n== homopolymer runs ==")
run_lens = collections.Counter()
run_bases = collections.Counter()
total_runs = 0
for s in seqs:
    b = lut[np.frombuffer(s, dtype=np.uint8)]
    # boundaries
    ch = np.flatnonzero(np.diff(b)) + 1
    starts = np.concatenate(([0], ch))
    ends = np.concatenate((ch, [len(b)]))
    lens = ends - starts
    total_runs += len(lens)
    vals, cnts = np.unique(lens, return_counts=True)
    for v, c in zip(vals, cnts):
        run_lens[int(v)] += int(c)
print("total runs", total_runs, "mean run", N / total_runs)
print("run len top", run_lens.most_common(12))
# RLE entropy: H(runlen) + H(base | runlen) + H(base | prev base)
rl = np.array([run_lens[k] for k in sorted(run_lens)], dtype=np.float64)
p = rl / rl.sum()
H_len = float(-(p * np.log2(p)).sum())
print("H(runlen)", H_len, "bits/run ->", H_len / (N / total_runs), "bits/base")
# order-1 on run bases? approximate: base distribution given prev base
# compute run base sequence stats
trans = np.zeros((4, 4), dtype=np.int64)
for s in seqs:
    b = lut[np.frombuffer(s, dtype=np.uint8)]
    ch = np.flatnonzero(np.diff(b)) + 1
    rb = b[np.concatenate(([0], ch))]
    if len(rb) > 1:
        np.add.at(trans, (rb[:-1], rb[1:]), 1)
n = trans.sum(axis=1)
nz = trans > 0
c = trans[nz].astype(np.float64)
nn = np.repeat(n, 4).reshape(-1, 4)[nz].astype(np.float64)
H_base_prev = float(-(c * np.log2(c / nn)).sum() / trans.sum())
print("H(run base | prev run base)", H_base_prev, "bits/run ->", H_base_prev / (N / total_runs), "bits/base")
# runlen given base
rl_base = np.zeros((4, 64), dtype=np.int64)
for s in seqs:
    b = lut[np.frombuffer(s, dtype=np.uint8)]
    ch = np.flatnonzero(np.diff(b)) + 1
    starts = np.concatenate(([0], ch))
    ends = np.concatenate((ch, [len(b)]))
    lens = ends - starts
    rb = b[starts]
    for base in range(4):
        m = rb == base
        if m.any():
            l = lens[m]
            l = np.minimum(l, 63)
            rl_base[base] += np.bincount(l, minlength=64)
n = rl_base.sum(axis=1)
nz = rl_base > 0
c = rl_base[nz].astype(np.float64)
nn = np.repeat(n, 64).reshape(-1, 64)[nz].astype(np.float64)
H_len_base = float(-(c * np.log2(c / nn)).sum() / rl_base.sum())
print("H(runlen | base)", H_len_base, "bits/run ->", H_len_base / (N / total_runs), "bits/base")
print("RLE total (H_len|base + H_base|prev)", (H_len_base + H_base_prev) / (N / total_runs), "bits/base")

# ---------- quality ----------
print("\n== quality ==")
Q = 89
allq = np.concatenate([np.frombuffer(q, dtype=np.uint8).astype(np.int16) - 33 for q in quals])
print("total quals", len(allq), "min", allq.min(), "max", allq.max())

def cond_entropy(ctx, q, nctx, A=Q, name=""):
    # ctx: int64 array same len as q
    idx = ctx * A + q
    counts = np.bincount(idx, minlength=nctx * A).reshape(nctx, A)
    n = counts.sum(axis=1)
    nz = counts > 0
    c = counts[nz].astype(np.float64)
    nn = np.repeat(n, A).reshape(-1, A)[nz].astype(np.float64)
    plug = float(-(c * np.log2(c / nn)).sum() / len(q))
    kt = kt_entropy(counts, A)
    nz_per_ctx = (counts > 0).sum(axis=1)
    active = int((n > 0).sum())
    print(f"{name:38s} ctx={nctx:7d} active={active:6d} plug={plug:.5f} kt={kt:.5f} kt_bytes={kt*len(q)/8:,.0f} nz/ctx={nz_per_ctx[n>0].mean():.1f} table12={nctx*A*2:,}")
    return kt

# Build per-record context arrays
def build_ctx(fn):
    out = []
    for s, q in zip(seqs, quals):
        qq = np.frombuffer(q, dtype=np.uint8).astype(np.int64) - 33
        ss = lut[np.frombuffer(s, dtype=np.uint8)].astype(np.int64)
        out.append(fn(qq, ss))
    return np.concatenate(out)

def prev1(q, s):
    c = np.zeros(len(q), dtype=np.int64)
    c[1:] = q[:-1]
    return c

def prev2(q, s):
    c = np.zeros(len(q), dtype=np.int64)
    c[1:] = q[:-1]
    c[2:] = q[:-2] * Q + q[1:-1]
    return c

def prev2_bucket(B):
    def f(q, s):
        c = np.zeros(len(q), dtype=np.int64)
        c[1:] = q[:-1]
        c[2:] = q[:-1] * B + (q[1:-1] * B // Q)
        return c
    return f

def hp_bucket(q, s):
    # homopolymer run length ending at position i (1..4+)
    n = len(s)
    hp = np.ones(n, dtype=np.int64)
    for i in range(1, n):
        if s[i] == s[i-1]:
            hp[i] = min(hp[i-1] + 1, 4)
    return hp

def hp_bucket_fast(q, s):
    # vectorized run length ending at i, capped at 4
    n = len(s)
    if n == 0:
        return np.zeros(0, dtype=np.int64)
    same = np.concatenate(([False], s[1:] == s[:-1]))
    # run length via cumulative reset
    idx = np.arange(n)
    last_change = np.maximum.accumulate(np.where(~same, idx, 0))
    hp = idx - last_change + 1
    return np.minimum(hp, 4)

def pos_bucket(q, s):
    n = len(q)
    idx = np.arange(n)
    # position bucket: log-ish or fixed 16
    return np.minimum(idx // 16, 15)

def next1(q, s):
    c = np.zeros(len(q), dtype=np.int64)
    c[:-1] = q[1:]
    return c

def next2(q, s):
    c = np.zeros(len(q), dtype=np.int64)
    c[:-1] = q[1:]
    c[:-2] = q[2:] * Q + q[1:-1]
    return c

p1 = build_ctx(prev1)
cond_entropy(p1, allq, Q, name="prev1")
p2 = build_ctx(prev2)
cond_entropy(p2, allq, Q * Q, name="prev1,prev2")
for B in (4, 8, 16, 32):
    cond_entropy(build_ctx(prev2_bucket(B)), allq, Q * B, name=f"prev1,prev2_bucket{B}")
hp = build_ctx(hp_bucket_fast)
cond_entropy(p1 * 4 + (hp - 1), allq, Q * 4, name="prev1,hp4")
pos = build_ctx(pos_bucket)
cond_entropy(p1 * 16 + pos, allq, Q * 16, name="prev1,pos16")
cond_entropy(p2 * 4 + (hp - 1), allq, Q * Q * 4, name="prev1,prev2,hp4")
cond_entropy(p2 * 16 + pos, allq, Q * Q * 16, name="prev1,prev2,pos16")
cond_entropy(p1 * 4 + (hp - 1) * 16 + pos, allq, Q * 4 * 16, name="prev1,hp4,pos16")
n1 = build_ctx(next1)
cond_entropy(n1, allq, Q, name="next1")
n2 = build_ctx(next2)
cond_entropy(n2, allq, Q * Q, name="next1,next2")
cond_entropy(p1 * Q + n1, allq, Q * Q, name="prev1,next1")
cond_entropy(p2 * Q + n1, allq, Q * Q * Q, name="prev1,prev2,next1")
