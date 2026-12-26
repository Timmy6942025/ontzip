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

ctx_prev2 = full_context(qual, offsets, lengths, 2, 'prev', ACTX, SENT)
prev1 = (ctx_prev2 % ACTX).astype(np.uint32)
prev2 = ((ctx_prev2 // ACTX) % ACTX).astype(np.uint32)
base = seq.astype(np.uint32)
# hp8
hp = np.empty(N, dtype=np.uint32)
for s,l in zip(offsets,lengths):
    b = seq[s:s+l]
    same = np.empty(l, dtype=bool); same[0]=False; same[1:] = b[1:]==b[:-1]
    idx = np.arange(l, dtype=np.int64)
    start = np.maximum.accumulate(np.where(~same, idx, 0))
    hp[s:s+l] = (idx - start + 1).astype(np.uint32)
hp8 = np.minimum(hp,8).astype(np.uint32)-1
# centered k-mer codes with sentinel 4, base 5
def centered_kmer(k):
    half = k // 2
    code = np.zeros(N, dtype=np.uint32)
    for off in range(-half, half+1):
        sym = np.full(N, 4, dtype=np.uint32)
        if off < 0:
            d = -off
            sym[d:] = base[:-d]
            for s,l in zip(offsets,lengths):
                sym[s:min(s+d,s+l)] = 4
        elif off > 0:
            sym[:-off] = base[off:]
            for s,l in zip(offsets,lengths):
                e = s+l
                sym[max(s,e-off):e] = 4
        else:
            sym[:] = base
        code = code * 5 + sym
    return code
kmer3 = centered_kmer(3)
kmer5 = centered_kmer(5)
print('features ready',time.time()-t0, flush=True)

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
    print('%-36s plugin %.6f H_mm %.6f heldout_prev2 %.6f heldout_bh %.6f (%.1fs)'%(name,e['H'],e['H_mm'],b_prev2,b_bh,time.time()-t), flush=True)
    return p_bh2

p3 = eval_variant('prev12_kmer3', p12 + kmer3*(ACTX*ACTX), ACTX*ACTX*125)
p5 = eval_variant('prev12_kmer5', p12 + kmer5*(ACTX*ACTX), ACTX*ACTX*3125)
p35 = eval_variant('prev12_base_hp8_kmer3', ctx_bh + kmer3*(ACTX*ACTX*4*8), ACTX*ACTX*4*8*125)
# proper validation/test split within test positions
bits1, p1 = heldout_dense_chain(qual, ctx_prev2, mask_test, 1, ACTX, A_q, alpha=1.0)
n_test=len(p_bh); half=n_test//2
val_idx=np.arange(0,half); test_idx=np.arange(half,n_test)
rng=np.random.default_rng(7)
sub=rng.choice(val_idx, size=min(1_000_000,len(val_idx)), replace=False)
ps=[p1[sub], p_prev2[sub], p_bh[sub], p3[sub], p5[sub]]
best=(1e9,None)
for w1 in [0.0,0.05,0.1]:
    for w2 in [0.0,0.1,0.2]:
        for wb in [0.0,0.2,0.4]:
            for w3 in [0.0,0.1,0.2]:
                for w5 in [0.0,0.1,0.2]:
                    s=w1+w2+wb+w3+w5
                    if s<=0: continue
                    p=(w1*ps[0]+w2*ps[1]+wb*ps[2]+w3*ps[3]+w5*ps[4])/s
                    b=float(-np.mean(np.log2(p)))
                    if b<best[0]: best=(b,(w1,w2,wb,w3,w5))
print('mix val best',best, flush=True)
w1,w2,wb,w3,w5=best[1]; s=w1+w2+wb+w3+w5
pfull=(w1*p1[test_idx]+w2*p_prev2[test_idx]+wb*p_bh[test_idx]+w3*p3[test_idx]+w5*p5[test_idx])/s
bfull=float(-np.mean(np.log2(pfull)))
# baselines on same test half
b_bh=float(-np.mean(np.log2(p_bh[test_idx])))
b_prev2=float(-np.mean(np.log2(p_prev2[test_idx])))
res['mix']={'weights':[w1,w2,wb,w3,w5],'val_bits':best[0],'test_bits':bfull,'test_bh':b_bh,'test_prev2':b_prev2}
print('mix test %.6f (bh %.6f, prev2 %.6f) weights %s'%(bfull,b_bh,b_prev2,best[1]), flush=True)
with open('results/qual_seqctx_val.json','w') as f: json.dump(res,f,indent=1)
print('done',time.time()-t0)
