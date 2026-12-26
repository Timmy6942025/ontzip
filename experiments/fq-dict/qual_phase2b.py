import json, time, math
import numpy as np
from fqcommon import *

t0=time.time()
headers, seqs, quals = load_fastq()
seq, qual, offsets, lengths = to_arrays(seqs, quals)
N=len(qual); A_q=89; SENT=89; ACTX=90
mask_test = split_mask(offsets, lengths, 5, 0)
q_tr = qual[~mask_test]; q_te = qual[mask_test]
res={'N':int(N),'N_test':int(mask_test.sum()),'variants':{},'mix':{}}
print('loaded',time.time()-t0, flush=True)

ctx_prev2 = full_context(qual, offsets, lengths, 2, 'prev', ACTX, SENT)
prev1 = (ctx_prev2 % ACTX).astype(np.uint32)
prev2 = ((ctx_prev2 // ACTX) % ACTX).astype(np.uint32)
# base features: prev base, next base, hp8, hp_next8, near_end, pos_half, gc4
base = seq.astype(np.uint32)
prev_base = np.empty(N, dtype=np.uint32); prev_base[0]=4; prev_base[1:]=base[:-1]
next_base = np.empty(N, dtype=np.uint32); next_base[:-1]=base[1:]; next_base[-1]=4
for s,l in zip(offsets,lengths):
    prev_base[s]=4; next_base[s+l-1]=4
hp = np.empty(N, dtype=np.uint32)
hp_next = np.empty(N, dtype=np.uint32)
near_end = np.empty(N, dtype=np.uint32)
pos_half = np.empty(N, dtype=np.uint32)
gc = np.empty(N, dtype=np.uint32)
for s,l in zip(offsets,lengths):
    b = seq[s:s+l]
    same = np.empty(l, dtype=bool); same[0]=False; same[1:] = b[1:]==b[:-1]
    idx = np.arange(l, dtype=np.int64)
    start = np.maximum.accumulate(np.where(~same, idx, 0))
    hp[s:s+l] = (idx - start + 1).astype(np.uint32)
    # hp_next: run length of identical base starting at current position (forward)
    same_f = np.empty(l, dtype=bool); same_f[l-1]=False; same_f[:-1] = b[:-1]==b[1:]
    # run length starting at i: next change index - i
    # compute by reversing: run length ending at reversed position
    rev_idx = np.arange(l, dtype=np.int64)
    rev_same = same_f[::-1]
    rev_start = np.maximum.accumulate(np.where(~rev_same, rev_idx, 0))
    hp_next[s:s+l] = (rev_idx - rev_start + 1)[::-1].astype(np.uint32)
    ar = np.arange(l, dtype=np.int64)
    near_end[s:s+l] = ((l - 1 - ar) < 64).astype(np.uint32)
    pos_half[s:s+l] = ((ar * 2) // l).astype(np.uint32)
    isgc = ((b == 1) | (b == 2)).astype(np.int64)
    cs = np.concatenate(([0], np.cumsum(isgc)))
    lo = np.maximum(0, ar - 8); hi = np.minimum(l, ar + 9)
    frac = (cs[hi] - cs[lo]) / (hi - lo)
    gc[s:s+l] = np.minimum((frac * 4).astype(np.uint32), 3)
hp8 = np.minimum(hp,8).astype(np.uint32)-1
hp_next8 = np.minimum(hp_next,8).astype(np.uint32)-1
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

bits_prev, p_prev2 = heldout_dense_chain(qual, ctx_prev2, mask_test, 2, ACTX, A_q, alpha=1.0)
bits1, p1 = heldout_dense_chain(qual, ctx_prev2, mask_test, 1, ACTX, A_q, alpha=1.0)
p12 = prev1 + prev2*ACTX
ctx_bh = p12 + base*(ACTX*ACTX) + hp8*(ACTX*ACTX*4)
c_te, n_te = sparse_lookup(ctx_bh[~mask_test], q_tr, ctx_bh[mask_test], q_te, A_q, ACTX*ACTX*4*8)
p_bh = (c_te + 1.0*p_prev2)/(n_te + 1.0)
print('p_bh %.6f'%float(-np.mean(np.log2(p_bh))), time.time()-t0, flush=True)
del c_te, n_te

def eval_variant(name, ctx, ctx_space):
    t=time.time()
    key_all = ctx.astype(np.uint64)*np.uint64(A_q) + qual.astype(np.uint64)
    e = entropy_sparse_keys(key_all, A_q, N); del key_all
    c_te, n_te = sparse_lookup(ctx[~mask_test], q_tr, ctx[mask_test], q_te, A_q, ctx_space)
    p_prev = (c_te + 1.0*p_prev2)/(n_te + 1.0)
    p_bh2 = (c_te + 1.0*p_bh)/(n_te + 1.0)
    b_prev2 = float(-np.mean(np.log2(p_prev)))
    b_bh = float(-np.mean(np.log2(p_bh2)))
    res['variants'][name]={'ctx_space':int(ctx_space),'plugin':e,'heldout_bo_prev2':b_prev2,'heldout_bo_bh':b_bh}
    print('%-40s plugin %.6f H_mm %.6f heldout_prev2 %.6f heldout_bh %.6f (%.1fs)'%(name,e['H'],e['H_mm'],b_prev2,b_bh,time.time()-t), flush=True)
    return p_bh2

p_best = eval_variant('bh_base_next', ctx_bh + next_base*(ACTX*ACTX*4*8), ACTX*ACTX*4*8*4)
p_v2 = eval_variant('bh_base_prev_next', ctx_bh + prev_base*(ACTX*ACTX*4*8) + next_base*(ACTX*ACTX*4*8*5), ACTX*ACTX*4*8*5*4)
p_v3 = eval_variant('bh_hp_next8', ctx_bh + hp_next8*(ACTX*ACTX*4*8), ACTX*ACTX*4*8*8)
p_v4 = eval_variant('bh_near_end', ctx_bh + near_end*(ACTX*ACTX*4*8), ACTX*ACTX*4*8*2)
p_v5 = eval_variant('bh_pos_half', ctx_bh + pos_half*(ACTX*ACTX*4*8), ACTX*ACTX*4*8*2)
p_v6 = eval_variant('bh_gc4', ctx_bh + gc*(ACTX*ACTX*4*8), ACTX*ACTX*4*8*4)
p_v7 = eval_variant('bh_base_next_hp_next8_near_end', ctx_bh + next_base*(ACTX*ACTX*4*8) + hp_next8*(ACTX*ACTX*4*8*4) + near_end*(ACTX*ACTX*4*8*4*8), ACTX*ACTX*4*8*4*8*2)

# finer mixing on subsample then full
rng=np.random.default_rng(12345)
sub=rng.choice(len(p_bh), size=min(2_000_000,len(p_bh)), replace=False)
ps=[p1[sub], p_prev2[sub], p_bh[sub], p_best[sub], p_v7[sub]]
best=(1e9,None)
for w1 in [0.0,0.02,0.04,0.06,0.08,0.1]:
    for w2 in [0.0,0.05,0.1,0.2]:
        for wb in [0.0,0.1,0.2,0.3,0.4]:
            for wv in [0.0,0.1,0.2,0.3,0.4]:
                s=w1+w2+wb+wv
                if s<=0: continue
                p=(w1*ps[0]+w2*ps[1]+wb*ps[2]+wv*ps[3])/s
                b=float(-np.mean(np.log2(p)))
                if b<best[0]: best=(b,(w1,w2,wb,wv))
print('mix subsample best',best, flush=True)
w1,w2,wb,wv=best[1]; s=w1+w2+wb+wv
pfull=(w1*p1+w2*p_prev2+wb*p_bh+wv*p_best)/s
bfull=float(-np.mean(np.log2(pfull)))
res['mix']={'weights':[w1,w2,wb,wv],'subsample_bits':best[0],'full_bits':bfull}
print('mix full best %.6f weights %s'%(bfull,best[1]), flush=True)
with open('results/qual_phase2b.json','w') as f: json.dump(res,f,indent=1)
print('done',time.time()-t0)
