import json, time, math
import numpy as np
from fqcommon import *

t0=time.time()
headers, seqs, quals = load_fastq()
seq, qual, offsets, lengths = to_arrays(seqs, quals)
N=len(qual); A_q=89; SENT=89; ACTX=90
mask_test = split_mask(offsets, lengths, 5, 0)
q_tr = qual[~mask_test]; q_te = qual[mask_test]
res={'N':int(N),'N_test':int(mask_test.sum()),'variants':{},'delta':{},'second_diff':{},'alpha_tune':{},'mix':{}}
print('loaded',time.time()-t0, flush=True)

# prev1, prev2, next1
ctx_prev2 = full_context(qual, offsets, lengths, 2, 'prev', ACTX, SENT)
prev1 = (ctx_prev2 % ACTX).astype(np.uint32)
prev2 = ((ctx_prev2 // ACTX) % ACTX).astype(np.uint32)
next1 = full_context(qual, offsets, lengths, 1, 'next', ACTX, SENT).astype(np.uint32)
# hp and pos arrays
hp = np.empty(N, dtype=np.uint32)
pos = np.empty(N, dtype=np.uint32)
posq = np.empty(N, dtype=np.uint32)
for s,l in zip(offsets,lengths):
    b = seq[s:s+l]
    same = np.empty(l, dtype=bool); same[0]=False; same[1:] = b[1:]==b[:-1]
    idx = np.arange(l, dtype=np.int64)
    start = np.maximum.accumulate(np.where(~same, idx, 0))
    hp[s:s+l] = (idx - start + 1).astype(np.uint32)
    ar = np.arange(l, dtype=np.int64)
    pos[s:s+l] = ar.astype(np.uint32)
    posq[s:s+l] = ((ar * 4) // l).astype(np.uint32)
hp8 = np.minimum(hp,8).astype(np.uint32)-1
base = seq.astype(np.uint32)
print('arrays ready',time.time()-t0, flush=True)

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

# baseline p_prev2 and p_base_hp8
bits_prev, p_prev2 = heldout_dense_chain(qual, ctx_prev2, mask_test, 2, ACTX, A_q, alpha=1.0)
print('p_prev2',bits_prev,time.time()-t0, flush=True)
p12 = prev1 + prev2*ACTX
ctx_bh = p12 + base*(ACTX*ACTX) + hp8*(ACTX*ACTX*4)
c_te, n_te = sparse_lookup(ctx_bh[~mask_test], q_tr, ctx_bh[mask_test], q_te, A_q, ACTX*ACTX*4*8)
p_bh = (c_te + 1.0*p_prev2)/(n_te + 1.0)
print('p_base_hp8 %.6f'%float(-np.mean(np.log2(p_bh))), time.time()-t0, flush=True)
del c_te, n_te

def eval_variant(name, ctx, ctx_space, backoff_name='prev2'):
    t=time.time()
    key_all = ctx.astype(np.uint64)*np.uint64(A_q) + qual.astype(np.uint64)
    e = entropy_sparse_keys(key_all, A_q, N); del key_all
    c_te, n_te = sparse_lookup(ctx[~mask_test], q_tr, ctx[mask_test], q_te, A_q, ctx_space)
    p = (c_te + 1.0*p_prev2)/(n_te + 1.0)
    b_prev2 = float(-np.mean(np.log2(p)))
    out={'ctx_space':int(ctx_space),'plugin':e,'heldout_bo_prev2':b_prev2}
    if backoff_name=='base_hp8':
        p2 = (c_te + 1.0*p_bh)/(n_te + 1.0)
        out['heldout_bo_base_hp8']=float(-np.mean(np.log2(p2)))
    res['variants'][name]=out
    print('%-36s plugin %.6f H_mm %.6f heldout_prev2 %.6f %s (%.1fs)'%(name,e['H'],e['H_mm'],b_prev2,
          ('heldout_bh %.6f'%out['heldout_bo_base_hp8']) if 'heldout_bo_base_hp8' in out else '', time.time()-t), flush=True)
    del c_te, n_te, p

eval_variant('prev1_hp8_posq', prev1 + hp8*ACTX + posq*(ACTX*8), ACTX*8*4)
eval_variant('prev1_prev2_hp8_posq', p12 + hp8*(ACTX*ACTX) + posq*(ACTX*ACTX*8), ACTX*ACTX*8*4)
eval_variant('prev1_prev2_base_hp8_posq', ctx_bh + posq*(ACTX*ACTX*4*8), ACTX*ACTX*4*8*4, backoff_name='base_hp8')
eval_variant('prev1_prev2_base_hp8_posq_next1', ctx_bh + posq*(ACTX*ACTX*4*8) + next1*(ACTX*ACTX*4*8*4), ACTX*ACTX*4*8*4*ACTX, backoff_name='base_hp8')

# ---- delta coding ----
# d_i = q_i - q_{i-1} signed; map +88 -> 0..176; sentinel 177 at read start
d = np.empty(N, dtype=np.int32)
d[0] = 0
d[1:] = qual[1:].astype(np.int32) - qual[:-1].astype(np.int32)
for s,l in zip(offsets,lengths):
    d[s] = 0
dsym = (d + 88).astype(np.uint16)  # 0..176; sentinel 177 for first position
for s,l in zip(offsets,lengths):
    dsym[s] = 177
prev_d = np.empty(N, dtype=np.uint16); prev_d[0]=177; prev_d[1:]=dsym[:-1]
for s,l in zip(offsets,lengths):
    prev_d[s] = 177
# H(d | prev_qual, hp8, posq) == H(q | prev1, hp8, posq) already computed; compute H(d | prev_delta, hp8, posq)
ctx_d = prev_d.astype(np.uint32) + hp8*178 + posq*(178*8)
# dense counts: context space 178*8*4=5696, symbols 178 (0..177)
def eval_dense_generic(ctx, sym, A_sym, ctx_space, name, alpha=1.0):
    s_tr=sym[~mask_test].astype(np.int64); s_te=sym[mask_test].astype(np.int64)
    c_tr=ctx[~mask_test].astype(np.int64); c_te=ctx[mask_test].astype(np.int64)
    key_tr=c_tr*A_sym+s_tr; key_te=c_te*A_sym+s_te
    counts=np.bincount(key_tr, minlength=ctx_space*A_sym)
    n_ctx=counts.reshape(-1,A_sym).sum(axis=1)
    c_te_v=counts[key_te].astype(np.float64); n_te_v=n_ctx[c_te].astype(np.float64)
    c0=np.bincount(s_tr, minlength=A_sym).astype(np.float64)
    p0=(c0[s_te]+alpha)/(len(s_tr)+alpha*A_sym)
    p=(c_te_v+alpha*p0)/(n_te_v+alpha)
    bits=float(-np.mean(np.log2(p)))
    key_all=ctx.astype(np.int64)*A_sym+sym.astype(np.int64)
    e=entropy_from_counts(np.bincount(key_all, minlength=ctx_space*A_sym), A_sym, N)
    res['delta'][name]={'heldout':bits,'plugin':e['H'],'H_mm':e['H_mm']}
    print('delta',name,'heldout %.6f plugin %.6f H_mm %.6f'%(bits,e['H'],e['H_mm']), flush=True)
    return bits
eval_dense_generic(ctx_d, dsym, 178, 178*8*4, 'prev_delta_hp8_posq')
# H(d | prev_delta) dense 178*178
ctx_d1 = prev_d.astype(np.uint32)
eval_dense_generic(ctx_d1, dsym, 178, 178, 'prev_delta')
# H(d | prev_qual, hp8, posq) equivalent to raw prev1_hp8_posq; report from variant
# ---- second difference ----
e2 = np.empty(N, dtype=np.int32)
e2[0]=0; e2[1]=0
e2[2:] = qual[2:].astype(np.int32) - 2*qual[1:-1].astype(np.int32) + qual[:-2].astype(np.int32)
for s,l in zip(offsets,lengths):
    e2[s]=0; e2[s+1]=0
esym = (e2 + 176).astype(np.uint16)  # 0..352; sentinel 353 for first two positions
for s,l in zip(offsets,lengths):
    esym[s]=353; esym[s+1]=353
prev_e = np.empty(N, dtype=np.uint16); prev_e[0]=353; prev_e[1:]=esym[:-1]
prev_e2 = np.empty(N, dtype=np.uint16); prev_e2[0]=353; prev_e2[1]=353; prev_e2[2:]=esym[:-2]
for s,l in zip(offsets,lengths):
    prev_e[s]=353; prev_e[s+1]=353
    prev_e2[s]=353; prev_e2[s+1]=353
# H(e | prev_e) dense 354*354
eval_dense_generic(prev_e.astype(np.uint32), esym, 354, 354, 'prev_e')
# H(e | prev_e, prev_e2) dense 354^2 * 354 = 44M bins (352 MB)
eval_dense_generic(prev_e.astype(np.uint32) + prev_e2.astype(np.uint32)*354, esym, 354, 354*354, 'prev_e_prev_e2')
# H(e | prev_e, hp8, posq) dense 354*8*4=11328 * 354 = 4M bins
eval_dense_generic(prev_e.astype(np.uint32) + hp8*354 + posq*(354*8), esym, 354, 354*8*4, 'prev_e_hp8_posq')

# ---- alpha tuning order 3 ----
for a in (2.0, 4.0, 8.0, 16.0):
    bits, _ = heldout_dense_chain(qual, ctx_prev2, mask_test, 3, ACTX, A_q, alpha=a)
    res['alpha_tune']['order3_a%s'%a]=bits[3]
    print('order3 alpha',a,'%.6f'%bits[3], flush=True)
# order 4 alpha 2,4,8 using sparse layer with p3 from alpha=1.0? compute p3 for each alpha then sparse lookup once
ctx4_tr = (ctx_prev2[~mask_test].astype(np.uint64) % np.uint64(ACTX**4)).astype(np.uint64)
ctx4_te = (ctx_prev2[mask_test].astype(np.uint64) % np.uint64(ACTX**4)).astype(np.uint64)
# Note ctx_prev2 only has order 2; need order 4 context! build full_context order 4
ctx_prev4 = full_context(qual, offsets, lengths, 4, 'prev', ACTX, SENT)
ctx4_tr = ctx_prev4[~mask_test]; ctx4_te = ctx_prev4[mask_test]
c4_te, n4_te = sparse_lookup(ctx4_tr, q_tr, ctx4_te, q_te, A_q, ACTX**4)
for a in (2.0, 4.0, 8.0):
    bits3, p3 = heldout_dense_chain(qual, ctx_prev4, mask_test, 3, ACTX, A_q, alpha=a)
    p4 = (c4_te + a*p3)/(n4_te + a)
    b4 = float(-np.mean(np.log2(p4)))
    res['alpha_tune']['order4_a%s'%a]=b4
    print('order4 alpha',a,'%.6f'%b4, flush=True)
del c4_te, n4_te

# ---- simple mixing of order1, order2, order3, base_hp8 ----
bits1, p1 = heldout_dense_chain(qual, ctx_prev2, mask_test, 1, ACTX, A_q, alpha=1.0)
bits2, p2 = heldout_dense_chain(qual, ctx_prev2, mask_test, 2, ACTX, A_q, alpha=1.0)
bits3, p3 = heldout_dense_chain(qual, ctx_prev2, mask_test, 3, ACTX, A_q, alpha=1.0)
# p_bh computed earlier (base_hp8)
best=(1e9,None)
for w1 in [0.0,0.05,0.1,0.2]:
    for w2 in [0.0,0.2,0.4,0.6,0.8]:
        for w3 in [0.0,0.1,0.2]:
            for wb in [0.0,0.1,0.2,0.3]:
                s=w1+w2+w3+wb
                if s<=0: continue
                p=(w1*p1+w2*p2+w3*p3+wb*p_bh)/s
                b=float(-np.mean(np.log2(p)))
                if b<best[0]: best=(b,(w1,w2,w3,wb))
res['mix']['best']={'bits':best[0],'weights':best[1]}
print('mix best',best, flush=True)
with open('results/qual_phase2.json','w') as f: json.dump(res,f,indent=1)
print('done',time.time()-t0)
