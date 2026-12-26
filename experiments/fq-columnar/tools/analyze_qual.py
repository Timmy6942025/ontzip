#!/usr/bin/env python3
"""Quality conditional entropy analysis with 89-symbol alphabet + exact adaptive KT code length."""
import gzip, sys, math
import numpy as np

path = sys.argv[1] if len(sys.argv) > 1 else "corpora/gm24631_271.fastq.gz"
seqs = []; quals = []
with gzip.open(path, 'rb') as f:
    while True:
        h = f.readline()
        if not h: break
        s = f.readline().rstrip(b'\n'); p = f.readline(); q = f.readline().rstrip(b'\n')
        seqs.append(s); quals.append(q)

enc = np.full(256, 255, dtype=np.uint8)
vals = [v for v in range(34, 124) if v != 122]
for i, v in enumerate(vals):
    enc[v] = i
Q = len(vals)
lut = np.zeros(256, dtype=np.uint8)
lut[ord('A')] = 0; lut[ord('C')] = 1; lut[ord('G')] = 2; lut[ord('T')] = 3

allq = np.concatenate([enc[np.frombuffer(q, dtype=np.uint8)].astype(np.int64) for q in quals])
N = len(allq)

def kt_code_bits(counts, A):
    """Exact sequential KT code length (bits) with per-context reset, alpha=0.5."""
    n = counts.sum(axis=1)
    active = n > 0
    n = n[active]
    c = counts[active]
    # log2 Gamma(n + A/2) - log2 Gamma(A/2) - sum_s (log2 Gamma(c_s+0.5) - log2 Gamma(0.5))
    lg = lambda x: math.lgamma(x) / math.log(2.0)
    base = np.array([lg(v + A / 2.0) - lg(A / 2.0) for v in range(int(n.max()) + 1)])
    total = float(base[n].sum())
    nz = c > 0
    cv = c[nz]
    uniq, inv = np.unique(cv, return_inverse=True)
    tab = np.array([lg(v + 0.5) - lg(0.5) for v in uniq])
    total -= float(tab[inv].sum())
    return total

def cond_entropy(ctx, q, nctx, A=Q, name=""):
    idx = ctx * A + q
    counts = np.bincount(idx, minlength=nctx * A).reshape(nctx, A)
    n = counts.sum(axis=1)
    nz = counts > 0
    c = counts[nz].astype(np.float64)
    nn = np.repeat(n, A).reshape(-1, A)[nz].astype(np.float64)
    plug = float(-(c * np.log2(c / nn)).sum() / len(q))
    kt = kt_code_bits(counts, A)
    nz_per_ctx = (counts > 0).sum(axis=1)
    active = int((n > 0).sum())
    print(f"{name:30s} ctx={nctx:7d} active={active:6d} plug={plug:.5f} kt_adapt={kt/len(q):.5f} bits  kt_bytes={kt/8:,.0f} nz/ctx={nz_per_ctx[n>0].mean():.1f} table12={nctx*A*2:,}")
    return kt

def hp_bucket_fast(s):
    n = len(s)
    if n == 0: return np.zeros(0, dtype=np.int64)
    same = np.concatenate(([False], s[1:] == s[:-1]))
    idx = np.arange(n)
    last_change = np.maximum.accumulate(np.where(~same, idx, 0))
    return np.minimum(idx - last_change + 1, 4)

def build(fn):
    out = []
    for s, q in zip(seqs, quals):
        qq = enc[np.frombuffer(q, dtype=np.uint8)].astype(np.int64)
        ss = lut[np.frombuffer(s, dtype=np.uint8)].astype(np.int64)
        out.append(fn(qq, ss))
    return np.concatenate(out)

def prev1(q, s):
    c = np.zeros(len(q), dtype=np.int64); c[1:] = q[:-1]; return c
def prev2(q, s):
    c = np.zeros(len(q), dtype=np.int64); c[1:] = q[:-1]; c[2:] = q[:-2] * Q + q[1:-1]; return c
def prev2_bucket(B):
    def f(q, s):
        c = np.zeros(len(q), dtype=np.int64); c[1:] = q[:-1]; c[2:] = q[1:-1] * B + (q[:-2] * B // Q); return c
    return f
def next1(q, s):
    c = np.zeros(len(q), dtype=np.int64); c[:-1] = q[1:]; return c
def next2(q, s):
    c = np.zeros(len(q), dtype=np.int64); c[:-1] = q[1:]; c[:-2] = q[2:] * Q + q[1:-1]; return c
def pos_bucket(q, s):
    n = len(q); idx = np.arange(n)
    return np.minimum(idx // 16, 15)
def pos_bucket2(q, s):
    n = len(q); idx = np.arange(n)
    b = np.zeros(n, dtype=np.int64)
    b[idx >= 1] = 1; b[idx >= 2] = 2; b[idx >= 3] = 3; b[idx >= 4] = 4; b[idx >= 8] = 5
    b[idx >= 16] = 6; b[idx >= 32] = 7; b[idx >= 64] = 8
    return b

p1 = build(prev1)
cond_entropy(p1, allq, Q, name="prev1")
p2 = build(prev2)
cond_entropy(p2, allq, Q * Q, name="prev1,prev2")
for B in (4, 8, 16, 32):
    cond_entropy(build(prev2_bucket(B)), allq, Q * B, name=f"prev1,prev2_bucket{B}")
hp = build(lambda q, s: hp_bucket_fast(s))
cond_entropy(p1 * 4 + (hp - 1), allq, Q * 4, name="prev1,hp4")
pos = build(pos_bucket)
cond_entropy(p1 * 16 + pos, allq, Q * 16, name="prev1,pos16")
pos2 = build(pos_bucket2)
cond_entropy(p1 * 9 + pos2, allq, Q * 9, name="prev1,pos9")
cond_entropy(p2 * 4 + (hp - 1), allq, Q * Q * 4, name="prev1,prev2,hp4")
cond_entropy(p1 * 4 + (hp - 1) * 9 + pos2, allq, Q * 4 * 9, name="prev1,hp4,pos9")
n1 = build(next1)
cond_entropy(n1, allq, Q, name="next1")
n2 = build(next2)
cond_entropy(n2, allq, Q * Q, name="next1,next2")
cond_entropy(p1 * Q + n1, allq, Q * Q, name="prev1,next1")
