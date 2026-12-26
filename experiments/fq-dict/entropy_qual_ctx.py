import json, time, math
import numpy as np
from fqcommon import *

t0=time.time()
headers, seqs, quals = load_fastq()
seq, qual, offsets, lengths = to_arrays(seqs, quals)
N=len(qual); A_q=89; SENT=89; ACTX=90
mask_test = split_mask(offsets, lengths, 5, 0)
q_tr = qual[~mask_test]; q_te = qual[mask_test]
res={'N':int(N),'N_test':int(mask_test.sum()),'variants':{}}
print('loaded',time.time()-t0, flush=True)

# prev1, prev2 with sentinel
ctx_prev2 = full_context(qual, offsets, lengths, 2, 'prev', ACTX, SENT)
prev1 = (ctx_prev2 % ACTX).astype(np.uint32)
prev2 = ((ctx_prev2 // ACTX) % ACTX).astype(np.uint32)
next1 = full_context(qual, offsets, lengths, 1, 'next', ACTX, SENT).astype(np.uint32)
print('prev/next ctx built',time.time()-t0, flush=True)
# p_prev2 heldout alpha=1.0
bits_prev, p_prev2 = heldout_dense_chain(qual, ctx_prev2, mask_test, 2, ACTX, A_q, alpha=1.0)
print('p_prev2 ready',bits_prev,time.time()-t0, flush=True)

# hp and pos arrays
hp = np.empty(N, dtype=np.uint32)
pos = np.empty(N, dtype=np.uint32)
pos_end = np.empty(N, dtype=np.uint32)
for s,l in zip(offsets,lengths):
    b = seq[s:s+l]
    same = np.empty(l, dtype=bool); same[0]=False; same[1:] = b[1:]==b[:-1]
    idx = np.arange(l, dtype=np.int64)
    start = np.maximum.accumulate(np.where(~same, idx, 0))
    hp[s:s+l] = (idx - start + 1).astype(np.uint32)
    ar = np.arange(l, dtype=np.int64)
    pos[s:s+l] = ar.astype(np.uint32)
    pos_end[s:s+l] = (l - 1 - ar).astype(np.uint32)
print('hp max',int(hp.max()),'pos max',int(pos.max()),time.time()-t0, flush=True)
hp4 = np.minimum(hp,4).astype(np.uint32)-1
hp8 = np.minimum(hp,8).astype(np.uint32)-1
hp16 = np.minimum(hp,16).astype(np.uint32)-1
pos64 = np.minimum(pos//64, 63).astype(np.uint32)
pos16 = np.minimum(pos//256, 15).astype(np.uint32)
poslog = np.floor(np.log2(pos.astype(np.float64)+1)).astype(np.uint32)
posend64 = np.minimum(pos_end//64, 63).astype(np.uint32)
base = seq.astype(np.uint32)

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

def eval_variant(name, ctx, ctx_space, alpha=1.0):
    t=time.time()
    key_all = ctx.astype(np.uint64)*np.uint64(A_q) + qual.astype(np.uint64)
    e = entropy_sparse_keys(key_all, A_q, N)
    del key_all
    c_te, n_te = sparse_lookup(ctx[~mask_test], q_tr, ctx[mask_test], q_te, A_q, ctx_space)
    p = (c_te + alpha*p_prev2)/(n_te + alpha)
    bits = float(-np.mean(np.log2(p)))
    res['variants'][name]={'ctx_space':int(ctx_space),'plugin':e,'heldout_a%s'%alpha:bits}
    print('%-32s space=%-12d plugin=%.6f H_mm=%.6f heldout=%.6f (%.1fs)'%(name,ctx_space,e['H'],e['H_mm'],bits,time.time()-t), flush=True)
    del c_te, n_te, p

p12 = prev1 + prev2*ACTX
eval_variant('prev1_prev2', p12, ACTX*ACTX)
eval_variant('prev1_prev2_base', p12 + base*(ACTX*ACTX), ACTX*ACTX*4)
eval_variant('prev1_prev2_hp8', p12 + hp8*(ACTX*ACTX), ACTX*ACTX*8)
eval_variant('prev1_prev2_hp4', p12 + hp4*(ACTX*ACTX), ACTX*ACTX*4)
eval_variant('prev1_prev2_hp16', p12 + hp16*(ACTX*ACTX), ACTX*ACTX*16)
eval_variant('prev1_prev2_pos64', p12 + pos64*(ACTX*ACTX), ACTX*ACTX*64)
eval_variant('prev1_prev2_pos16', p12 + pos16*(ACTX*ACTX), ACTX*ACTX*16)
eval_variant('prev1_prev2_poslog', p12 + poslog*(ACTX*ACTX), ACTX*ACTX*18)
eval_variant('prev1_prev2_posend64', p12 + posend64*(ACTX*ACTX), ACTX*ACTX*64)
eval_variant('prev1_prev2_base_hp8', p12 + base*(ACTX*ACTX) + hp8*(ACTX*ACTX*4), ACTX*ACTX*4*8)
eval_variant('prev1_prev2_base_pos64', p12 + base*(ACTX*ACTX) + pos64*(ACTX*ACTX*4), ACTX*ACTX*4*64)
eval_variant('prev1_prev2_base_hp8_pos64', p12 + base*(ACTX*ACTX) + hp8*(ACTX*ACTX*4) + pos64*(ACTX*ACTX*4*8), ACTX*ACTX*4*8*64)
eval_variant('prev1_base_hp8_pos64', prev1 + base*ACTX + hp8*(ACTX*4) + pos64*(ACTX*4*8), ACTX*4*8*64)
eval_variant('base_hp8_pos64', base + hp8*4 + pos64*(4*8), 4*8*64)
eval_variant('prev1_prev2_base_hp8_pos64_next1', p12 + base*(ACTX*ACTX) + hp8*(ACTX*ACTX*4) + pos64*(ACTX*ACTX*4*8) + next1*(ACTX*ACTX*4*8*64), ACTX*ACTX*4*8*64*ACTX)
with open('results/qual_ctx_entropy.json','w') as f: json.dump(res,f,indent=1)
print('done',time.time()-t0)
