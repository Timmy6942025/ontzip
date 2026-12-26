#!/usr/bin/env python3
"""Bidirectional / multi-phase quality context analysis (exact adaptive KT code length)."""
import gzip, sys, math
import numpy as np

path = sys.argv[1] if len(sys.argv) > 1 else "corpora/gm24631_271.fastq.gz"
quals = []
with gzip.open(path, 'rb') as f:
    while True:
        h = f.readline()
        if not h: break
        s = f.readline(); p = f.readline(); q = f.readline().rstrip(b'\n')
        quals.append(q)

enc = np.full(256, 255, dtype=np.uint8)
vals = [v for v in range(34, 124) if v != 122]
for i, v in enumerate(vals):
    enc[v] = i
Q = len(vals)
qs = [enc[np.frombuffer(q, dtype=np.uint8)].astype(np.int64) for q in quals]
N = sum(len(q) for q in qs)
print("alphabet", Q, "quals", N)

def kt_code_bits(counts, A):
    n = counts.sum(axis=1)
    active = n > 0
    n = n[active]
    c = counts[active]
    lg = lambda x: math.lgamma(x) / math.log(2.0)
    base = np.array([lg(v + A / 2.0) - lg(A / 2.0) for v in range(int(n.max()) + 1)])
    total = float(base[n].sum())
    nz = c > 0
    cv = c[nz]
    uniq, inv = np.unique(cv, return_inverse=True)
    tab = np.array([lg(v + 0.5) - lg(0.5) for v in uniq])
    total -= float(tab[inv].sum())
    return total

def report(name, ctx_list, q_list, nctx, A=Q):
    ctx = np.concatenate(ctx_list)
    q = np.concatenate(q_list)
    idx = ctx * A + q
    counts = np.bincount(idx, minlength=nctx * A).reshape(nctx, A)
    n = counts.sum(axis=1)
    nz = counts > 0
    c = counts[nz].astype(np.float64)
    nn = np.repeat(n, A).reshape(-1, A)[nz].astype(np.float64)
    plug = float(-(c * np.log2(c / nn)).sum() / len(q))
    kt = kt_code_bits(counts, A)
    active = int((n > 0).sum())
    nz_per = (counts > 0).sum(axis=1)
    print(f"{name:44s} ctx={nctx:8d} active={active:7d} plug={plug:.5f} kt={kt/len(q):.5f} bits  kt_bytes={kt/8:,.0f} nz/ctx={nz_per[n>0].mean():.1f} table12={nctx*A*2:,}")
    return kt

def bucket(x, B):
    return np.where(x >= Q, B, (x * B) // Q)

# ---- 2-phase: E = even indices, O = odd indices ----
# For each read: E[k]=q[2k], O[k]=q[2k+1]
E_list = [q[0::2] for q in qs]
O_list = [q[1::2] for q in qs]
print("\n== 2-phase (even first, then odd) ==")
# E causal prev1
ctxE1 = []; qE = []
for e in E_list:
    c = np.zeros(len(e), dtype=np.int64); c[1:] = e[:-1]
    ctxE1.append(c); qE.append(e)
report("E | prevE", ctxE1, qE, Q)
# E causal prev1,prev2
ctxE2 = []
for e in E_list:
    c = np.zeros(len(e), dtype=np.int64); c[1:] = e[:-1]; c[2:] = e[:-2] * Q + e[1:-1]
    ctxE2.append(c)
report("E | prevE,prev2E", ctxE2, qE, Q * Q)
# O contexts: for odd position i=2k+1, E_left=E[k]=q[2k], E_right=E[k+1]=q[2k+2] (if exists else sentinel Q)
# prev O = O[k-1], prev2 O = O[k-2]
def odd_ctx(mode):
    cl = []; ql = []
    for q in qs:
        n = len(q)
        idx = np.arange(1, n, 2)
        if len(idx) == 0: continue
        k = idx // 2
        el = q[idx - 1]
        er = np.where(idx + 1 < n, q[np.minimum(idx + 1, n - 1)], Q)
        po = np.where(idx - 2 >= 0, q[np.maximum(idx - 2, 0)], Q)
        p2o = np.where(idx - 4 >= 0, q[np.maximum(idx - 4, 0)], Q)
        if mode == "el,er":
            c = el * (Q + 1) + er
        elif mode == "po,el,er":
            c = (po * (Q + 1) + el) * (Q + 1) + er
        elif mode == "po,el":
            c = po * (Q + 1) + el
        elif mode == "po,p2o,el,er":
            c = ((po * (Q + 1) + p2o) * (Q + 1) + el) * (Q + 1) + er
        elif mode == "po,elb8,erb8":
            c = (po * 8 + bucket(el, 8)) * 8 + bucket(er, 8)
        elif mode == "po,elb16,erb16":
            c = (po * 16 + bucket(el, 16)) * 16 + bucket(er, 16)
        elif mode == "elb16,erb16":
            c = bucket(el, 16) * 16 + bucket(er, 16)
        elif mode == "po,elb32,erb32":
            c = (po * 32 + bucket(el, 32)) * 32 + bucket(er, 32)
        elif mode == "po,el,erb8":
            c = (po * (Q + 1) + el) * 8 + bucket(er, 8)
        elif mode == "po,elb8,er":
            c = (po * 8 + bucket(el, 8)) * (Q + 1) + er
        elif mode == "po,el,er,pos":
            pos = np.minimum(idx // 64, 3)
            c = (((po * (Q + 1) + el) * (Q + 1) + er) * 4) + pos
        cl.append(c); ql.append(q[idx])
    return cl, ql

for mode, nctx in [("el,er", (Q+1)**2), ("po,el", (Q+1)**2), ("po,el,er", (Q+1)**3),
                   ("po,elb8,erb8", (Q+1)*81), ("po,elb16,erb16", (Q+1)*289),
                   ("elb16,erb16", 289), ("po,elb32,erb32", (Q+1)*1089),
                   ("po,el,erb8", (Q+1)*(Q+1)*9), ("po,elb8,er", (Q+1)*9*(Q+1))]:
    cl, ql = odd_ctx(mode)
    report(f"O | {mode}", cl, ql, nctx)

# ---- 2-phase reverse: odd first causal, then even with both odd neighbors ----
print("\n== 2-phase reverse (odd first, then even) ==")
ctxO1 = []; qO = []
for o in O_list:
    c = np.zeros(len(o), dtype=np.int64); c[1:] = o[:-1]
    ctxO1.append(c); qO.append(o)
report("O | prevO", ctxO1, qO, Q)
ctxO2 = []
for o in O_list:
    c = np.zeros(len(o), dtype=np.int64); c[1:] = o[:-1]; c[2:] = o[:-2] * Q + o[1:-1]
    ctxO2.append(c)
report("O | prevO,prev2O", ctxO2, qO, Q * Q)
def even_ctx(mode):
    cl = []; ql = []
    for q in qs:
        n = len(q)
        idx = np.arange(0, n, 2)
        ol = np.where(idx - 1 >= 0, q[np.maximum(idx - 1, 0)], Q)
        orr = np.where(idx + 1 < n, q[np.minimum(idx + 1, n - 1)], Q)
        pe = np.where(idx - 2 >= 0, q[np.maximum(idx - 2, 0)], Q)
        if mode == "ol,or":
            c = ol * (Q + 1) + orr
        elif mode == "pe,ol,or":
            c = (pe * (Q + 1) + ol) * (Q + 1) + orr
        elif mode == "pe,olb8,orb8":
            c = (pe * 8 + bucket(ol, 8)) * 8 + bucket(orr, 8)
        elif mode == "pe,olb16,orb16":
            c = (pe * 16 + bucket(ol, 16)) * 16 + bucket(orr, 16)
        elif mode == "olb16,orb16":
            c = bucket(ol, 16) * 16 + bucket(orr, 16)
        cl.append(c); ql.append(q[idx])
    return cl, ql
for mode, nctx in [("ol,or", (Q+1)**2), ("pe,ol,or", (Q+1)**3), ("pe,olb8,orb8", (Q+1)*81),
                   ("pe,olb16,orb16", (Q+1)*289), ("olb16,orb16", 289)]:
    cl, ql = even_ctx(mode)
    report(f"E | {mode}", cl, ql, nctx)

# ---- 4-phase: positions mod 4 ----
print("\n== 4-phase (0 mod 4 first, then 2, then 1, then 3) ==")
def phase_arrays(q, r):
    idx = np.arange(r, len(q), 4)
    return idx
# phase 0: causal prev phase0
cl = []; ql = []
for q in qs:
    idx = phase_arrays(q, 0)
    if len(idx) == 0: continue
    v = q[idx]
    c = np.zeros(len(v), dtype=np.int64); c[1:] = v[:-1]
    cl.append(c); ql.append(v)
report("P0 | prevP0", cl, ql, Q)
cl = []; ql = []
for q in qs:
    idx = phase_arrays(q, 0)
    if len(idx) == 0: continue
    v = q[idx]
    c = np.zeros(len(v), dtype=np.int64); c[1:] = v[:-1]; c[2:] = v[:-2] * Q + v[1:-1]
    cl.append(c); ql.append(v)
report("P0 | prevP0,prev2P0", cl, ql, Q * Q)
# phase 2: neighbors at idx-2 (P0) and idx+2 (P0), prev P2 (idx-4)
def phase_ctx(r, mode):
    cl = []; ql = []
    for q in qs:
        n = len(q)
        idx = np.arange(r, n, 4)
        if len(idx) == 0: continue
        left = np.where(idx - 1 >= 0, q[np.maximum(idx - 1, 0)], Q)
        right = np.where(idx + 1 < n, q[np.minimum(idx + 1, n - 1)], Q)
        prev = np.where(idx - 4 >= 0, q[np.maximum(idx - 4, 0)], Q)
        prev2 = np.where(idx - 8 >= 0, q[np.maximum(idx - 8, 0)], Q)
        if mode == "l,r":
            c = left * (Q + 1) + right
        elif mode == "p,l,r":
            c = (prev * (Q + 1) + left) * (Q + 1) + right
        elif mode == "p,l,r,p2":
            c = ((prev * (Q + 1) + prev2) * (Q + 1) + left) * (Q + 1) + right
        elif mode == "p,lb8,rb8":
            c = (prev * 8 + bucket(left, 8)) * 8 + bucket(right, 8)
        elif mode == "p,lb16,rb16":
            c = (prev * 16 + bucket(left, 16)) * 16 + bucket(right, 16)
        elif mode == "lb16,rb16":
            c = bucket(left, 16) * 16 + bucket(right, 16)
        elif mode == "p,l,rb8":
            c = (prev * (Q + 1) + left) * 8 + bucket(right, 8)
        elif mode == "p,lb8,r":
            c = (prev * 8 + bucket(left, 8)) * (Q + 1) + right
        cl.append(c); ql.append(q[idx])
    return cl, ql
for r, nm in [(2, "P2"), (1, "P1"), (3, "P3")]:
    for mode, nctx in [("l,r", (Q+1)**2), ("p,l,r", (Q+1)**3), ("p,lb8,rb8", (Q+1)*81),
                       ("p,lb16,rb16", (Q+1)*289), ("lb16,rb16", 289),
                       ("p,l,rb8", (Q+1)*(Q+1)*9), ("p,lb8,r", (Q+1)*9*(Q+1))]:
        cl, ql = phase_ctx(r, mode)
        report(f"{nm} | {mode}", cl, ql, nctx)
