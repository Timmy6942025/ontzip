import json, time, math
import numpy as np
from fqcommon import *

t0=time.time()
headers, seqs, quals = load_fastq()
seq, qual, offsets, lengths = to_arrays(seqs, quals)
N=len(qual); A_q=89; SENT=89; ACTX=90
mask_test = split_mask(offsets, lengths, 5, 0)
print('loaded',N,'test',int(mask_test.sum()),time.time()-t0, flush=True)
res={'N':int(N),'N_test':int(mask_test.sum()),'N_train':int((~mask_test).sum()),'prev':{},'next':{},'both':{}}

def sparse_lookup(ctx_tr, q_tr, ctx_te, q_te, A_q, ctx_space):
    key_tr = ctx_tr.astype(np.uint64) * np.uint64(A_q) + q_tr.astype(np.uint64)
    key_te = ctx_te.astype(np.uint64) * np.uint64(A_q) + q_te.astype(np.uint64)
    uk, cnt = np.unique(key_tr, return_counts=True)
    idx = np.searchsorted(uk, key_te)
    idxc = np.minimum(idx, len(uk)-1)
    hit = (idx < len(uk)) & (uk[idxc] == key_te)
    c_te = np.where(hit, cnt[idxc], 0).astype(np.float64)
    del uk, cnt, key_tr, key_te, idx, idxc, hit
    if ctx_space is not None and ctx_space <= 120_000_000:
        n_arr = np.bincount(ctx_tr.astype(np.int64), minlength=ctx_space)
        n_te = n_arr[ctx_te.astype(np.int64)].astype(np.float64)
        del n_arr
    else:
        uctx, ncnt = np.unique(ctx_tr.astype(np.uint64), return_counts=True)
        idx2 = np.searchsorted(uctx, ctx_te.astype(np.uint64))
        idx2c = np.minimum(idx2, len(uctx)-1)
        hit2 = (idx2 < len(uctx)) & (uctx[idx2c] == ctx_te.astype(np.uint64))
        n_te = np.where(hit2, ncnt[idx2c], 0).astype(np.float64)
        del uctx, ncnt, idx2, idx2c, hit2
    return c_te, n_te

# ---------- prev ----------
ctx_prev4 = full_context(qual, offsets, lengths, 4, 'prev', ACTX, SENT)
print('prev4 ctx built',time.time()-t0, flush=True)
for k in [1,2,3]:
    mod=ACTX**k
    ctx=(ctx_prev4.astype(np.int64) % mod)
    key=ctx*A_q + qual.astype(np.int64)
    counts=np.bincount(key, minlength=mod*A_q)
    e=entropy_from_counts(counts, A_q, N)
    res['prev'][str(k)]={'plugin':e}
    print('prev order',k,'plugin H=%.6f H_mm=%.6f mm=%.6f cells=%d ctx=%d'%(e['H'],e['H_mm'],e['mm'],e['cells'],e['contexts']), flush=True)
    del counts, ctx, key
# prev order 4 plug-in sparse
key4 = ctx_prev4.astype(np.uint64)*np.uint64(A_q) + qual.astype(np.uint64)
e=entropy_sparse_keys(key4, A_q, N)
res['prev']['4']={'plugin':e}
print('prev order 4 plugin H=%.6f H_mm=%.6f mm=%.6f cells=%d ctx=%d'%(e['H'],e['H_mm'],e['mm'],e['cells'],e['contexts']), flush=True)
del key4
# prev held-out: dense chain 0..3 for alpha 0.5,1.0; then sparse order 4
ctx_tr = ctx_prev4[~mask_test]; ctx_te = ctx_prev4[mask_test]
q_tr = qual[~mask_test]; q_te = qual[mask_test]
for a in (0.5, 1.0):
    bits, p3 = heldout_dense_chain(qual, ctx_prev4, mask_test, 3, ACTX, A_q, alpha=a)
    for k in range(0,4):
        res['prev'].setdefault(str(k),{})['heldout_a%s'%a]=bits[k]
    print('prev heldout a',a,'orders0-3',['%.6f'%x for x in bits], flush=True)
    c_te, n_te = sparse_lookup(ctx_tr, q_tr, ctx_te, q_te, A_q, ACTX**4)
    p4 = (c_te + a*p3)/(n_te + a)
    b4 = float(-np.mean(np.log2(p4)))
    res['prev']['4']['heldout_a%s'%a]=b4
    print('prev order4 heldout a',a,'%.6f'%b4, flush=True)
    if a==1.0:
        p_prev2 = None
    del c_te, n_te, p4
# recompute p_prev2 for backoff (alpha=1.0)
bits_prev, p_prev2 = heldout_dense_chain(qual, ctx_prev4, mask_test, 2, ACTX, A_q, alpha=1.0)
print('p_prev2 ready',time.time()-t0, flush=True)

# ---------- next ----------
ctx_next4 = full_context(qual, offsets, lengths, 4, 'next', ACTX, SENT)
print('next4 ctx built',time.time()-t0, flush=True)
for k in [1,2,3]:
    mod=ACTX**k
    ctx=(ctx_next4.astype(np.int64) % mod)
    key=ctx*A_q + qual.astype(np.int64)
    counts=np.bincount(key, minlength=mod*A_q)
    e=entropy_from_counts(counts, A_q, N)
    res['next'][str(k)]={'plugin':e}
    print('next order',k,'plugin H=%.6f H_mm=%.6f mm=%.6f cells=%d ctx=%d'%(e['H'],e['H_mm'],e['mm'],e['cells'],e['contexts']), flush=True)
    del counts, ctx, key
key4 = ctx_next4.astype(np.uint64)*np.uint64(A_q) + qual.astype(np.uint64)
e=entropy_sparse_keys(key4, A_q, N)
res['next']['4']={'plugin':e}
print('next order 4 plugin H=%.6f H_mm=%.6f mm=%.6f cells=%d ctx=%d'%(e['H'],e['H_mm'],e['mm'],e['cells'],e['contexts']), flush=True)
del key4
ctx_tr = ctx_next4[~mask_test]; ctx_te = ctx_next4[mask_test]
for a in (0.5, 1.0):
    bits, p3 = heldout_dense_chain(qual, ctx_next4, mask_test, 3, ACTX, A_q, alpha=a)
    for k in range(0,4):
        res['next'].setdefault(str(k),{})['heldout_a%s'%a]=bits[k]
    print('next heldout a',a,'orders0-3',['%.6f'%x for x in bits], flush=True)
    c_te, n_te = sparse_lookup(ctx_tr, q_tr, ctx_te, q_te, A_q, ACTX**4)
    p4 = (c_te + a*p3)/(n_te + a)
    b4 = float(-np.mean(np.log2(p4)))
    res['next']['4']['heldout_a%s'%a]=b4
    print('next order4 heldout a',a,'%.6f'%b4, flush=True)
    del c_te, n_te, p4
del ctx_tr, ctx_te

# ---------- both k=1 ----------
ctx_both1 = full_context(qual, offsets, lengths, 1, 'both', ACTX, SENT)
key = ctx_both1.astype(np.int64)*A_q + qual.astype(np.int64)
counts=np.bincount(key, minlength=ACTX**2*A_q)
e=entropy_from_counts(counts, A_q, N)
res['both']['1']={'plugin':e}
print('both k1 plugin H=%.6f H_mm=%.6f mm=%.6f'%(e['H'],e['H_mm'],e['mm']), flush=True)
del counts, key
ctx_b1_tr = ctx_both1[~mask_test]; ctx_b1_te = ctx_both1[mask_test]
key_tr = ctx_b1_tr.astype(np.int64)*A_q + q_tr.astype(np.int64)
key_te = ctx_b1_te.astype(np.int64)*A_q + q_te.astype(np.int64)
counts = np.bincount(key_tr, minlength=ACTX**2*A_q)
n_ctx = counts.reshape(-1, A_q).sum(axis=1)
c_te = counts[key_te].astype(np.float64); n_te = n_ctx[ctx_b1_te].astype(np.float64)
del counts, n_ctx, key_tr, key_te, ctx_b1_tr, ctx_b1_te
bits_prev1, p_prev1 = heldout_dense_chain(qual, ctx_prev4, mask_test, 1, ACTX, A_q, alpha=1.0)
for a in (0.5, 1.0):
    p = (c_te + a*p_prev1)/(n_te + a)
    b = float(-np.mean(np.log2(p)))
    res['both']['1']['heldout_a%s'%a]=b
    print('both k1 heldout a',a,'backoff prev1 %.6f'%b, flush=True)
    if a==1.0: p_both1 = p
del c_te, n_te, ctx_both1

# ---------- both k=2 ----------
ctx_both2 = full_context(qual, offsets, lengths, 2, 'both', ACTX, SENT)
key = ctx_both2.astype(np.uint64)*np.uint64(A_q) + qual.astype(np.uint64)
e=entropy_sparse_keys(key, A_q, N)
res['both']['2']={'plugin':e}
print('both k2 plugin H=%.6f H_mm=%.6f mm=%.6f cells=%d ctx=%d'%(e['H'],e['H_mm'],e['mm'],e['cells'],e['contexts']), flush=True)
del key
ctx_tr = ctx_both2[~mask_test]; ctx_te = ctx_both2[mask_test]
c_te, n_te = sparse_lookup(ctx_tr, q_tr, ctx_te, q_te, A_q, ACTX**4)
for a in (0.5, 1.0):
    for name, pb in [('prev2', p_prev2), ('both1', p_both1)]:
        p = (c_te + a*pb)/(n_te + a)
        b = float(-np.mean(np.log2(p)))
        res['both']['2']['heldout_a%s_bo_%s'%(a,name)]=b
        print('both k2 heldout a',a,'backoff',name,'%.6f'%b, flush=True)
        if a==1.0 and name=='both1': p_both2 = p
del c_te, n_te, ctx_tr, ctx_te

# ---------- both k=4 ----------
ctx_both4 = (ctx_prev4.astype(np.uint64) + ctx_next4.astype(np.uint64)*np.uint64(ACTX**4))
ctx_tr = ctx_both4[~mask_test]; ctx_te = ctx_both4[mask_test]
del ctx_both4, ctx_prev4, ctx_next4
c_te, n_te = sparse_lookup(ctx_tr, q_tr, ctx_te, q_te, A_q, None)
for a in (0.5, 1.0):
    p = (c_te + a*p_both2)/(n_te + a)
    b = float(-np.mean(np.log2(p)))
    res['both']['4']={'heldout_a%s'%a:b}
    print('both k4 heldout a',a,'backoff both2 %.6f'%b, flush=True)
del c_te, n_te, ctx_tr, ctx_te

with open('results/qual_order_entropy.json','w') as f: json.dump(res,f,indent=1)
print('done',time.time()-t0)
