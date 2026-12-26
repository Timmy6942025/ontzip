import json, time, math
import numpy as np
from fqcommon import *

t0=time.time()
headers, seqs, quals = load_fastq()
seq, qual, offsets, lengths = to_arrays(seqs, quals)
N=len(qual); A_q=89; SENT=89; ACTX=90
mask_test = split_mask(offsets, lengths, 5, 0)
res={'N':int(N),'N_test':int(mask_test.sum()),'neighbor_dist':{},'stride':{}}
print('loaded',time.time()-t0, flush=True)

def heldout_ctx_dense(ctx, q, mask_test, A_q, ctx_space, alpha=1.0, backoff='order0'):
    """ctx: full array (uint32/uint64) for all positions; q: full array.
    Dense counts over ctx_space*A_q. Backoff to order-0 (or left-only not here)."""
    q_tr=q[~mask_test].astype(np.int64); q_te=q[mask_test].astype(np.int64)
    c_tr=ctx[~mask_test].astype(np.int64); c_te=ctx[mask_test].astype(np.int64)
    key_tr=c_tr*A_q+q_tr; key_te=c_te*A_q+q_te
    counts=np.bincount(key_tr, minlength=ctx_space*A_q)
    n_ctx=counts.reshape(-1,A_q).sum(axis=1)
    c_te_v=counts[key_te].astype(np.float64); n_te_v=n_ctx[c_te].astype(np.float64)
    c0=np.bincount(q_tr, minlength=A_q).astype(np.float64)
    p0=(c0[q_te]+alpha)/(len(q_tr)+alpha*A_q)
    p=(c_te_v+alpha*p0)/(n_te_v+alpha)
    bits=float(-np.mean(np.log2(p)))
    # plugin + MM on full data
    key_all=ctx.astype(np.int64)*A_q+q.astype(np.int64)
    counts_all=np.bincount(key_all, minlength=ctx_space*A_q)
    e=entropy_from_counts(counts_all, A_q, N)
    return bits, e

# ---- neighbor distance table: H(q_i | q_{i-d}, q_{i+d}) ----
for d in [1,2,3,4,8,16]:
    left=np.full(N, SENT, dtype=np.uint16); right=np.full(N, SENT, dtype=np.uint16)
    left[d:]=qual[:-d]; right[:-d]=qual[d:]
    for s,l in zip(offsets,lengths):
        left[s:min(s+d,s+l)]=SENT
        e=s+l; right[max(s,e-d):e]=SENT
    ctx=(left.astype(np.uint32)*ACTX + right.astype(np.uint32))
    bits,e=heldout_ctx_dense(ctx, qual, mask_test, A_q, ACTX*ACTX, alpha=1.0)
    res['neighbor_dist'][str(d)]={'heldout':bits,'plugin':e}
    print('neighbor dist',d,'heldout %.6f plugin %.6f H_mm %.6f'%(bits,e['H'],e['H_mm']), flush=True)
    del left,right,ctx

# ---- hierarchical stride schemes ----
# Build pos_in_read array once
pos=np.empty(N, dtype=np.uint32)
for s,l in zip(offsets,lengths):
    pos[s:s+l]=np.arange(l, dtype=np.uint32)
for k in [2,4,8,16]:
    # phase 0: positions with pos % k == 0; context = prev same-phase values (distance k, 2k)
    # build prev1/prev2 same-phase with sentinel
    prev1=np.full(N, SENT, dtype=np.uint16); prev2=np.full(N, SENT, dtype=np.uint16)
    prev1[k:]=qual[:-k]; prev2[2*k:]=qual[:-2*k]
    for s,l in zip(offsets,lengths):
        prev1[s:min(s+k,s+l)]=SENT
        prev2[s:min(s+2*k,s+l)]=SENT
    ctx0=(prev1.astype(np.uint32)*ACTX + prev2.astype(np.uint32))
    # phase 0 mask
    m0=(pos % k)==0
    # held-out on phase0 only: need custom mask combining test reads and phase0
    # compute dense counts on train phase0, test phase0
    m0_test = m0 & mask_test
    m0_train = m0 & (~mask_test)
    q_tr=qual[m0_train].astype(np.int64); q_te=qual[m0_test].astype(np.int64)
    c_tr=ctx0[m0_train].astype(np.int64); c_te=ctx0[m0_test].astype(np.int64)
    key_tr=c_tr*A_q+q_tr; key_te=c_te*A_q+q_te
    counts=np.bincount(key_tr, minlength=ACTX*ACTX*A_q)
    n_ctx=counts.reshape(-1,A_q).sum(axis=1)
    c_te_v=counts[key_te].astype(np.float64); n_te_v=n_ctx[c_te].astype(np.float64)
    c0=np.bincount(q_tr, minlength=A_q).astype(np.float64)
    p0=(c0[q_te]+1.0)/(len(q_tr)+A_q)
    p=(c_te_v+1.0*p0)/(n_te_v+1.0)
    bits0=float(-np.mean(np.log2(p)))
    # also order-1 phase0 (prev1 only)
    ctx0_1=prev1.astype(np.uint32)
    counts1=np.bincount(ctx0_1[m0_train].astype(np.int64)*A_q+q_tr, minlength=ACTX*A_q)
    n1=counts1.reshape(-1,A_q).sum(axis=1)
    p1=(counts1[ctx0_1[m0_test].astype(np.int64)*A_q+q_te].astype(np.float64)+1.0*p0)/(n1[ctx0_1[m0_test].astype(np.int64)].astype(np.float64)+1.0)
    bits0_1=float(-np.mean(np.log2(p1)))
    # plugin phase0 order2
    key_all=ctx0[m0].astype(np.int64)*A_q+qual[m0].astype(np.int64)
    e0=entropy_from_counts(np.bincount(key_all, minlength=ACTX*ACTX*A_q), A_q, int(m0.sum()))
    n0=int(m0.sum())
    print('stride',k,'phase0 n',n0,'order1 heldout %.6f order2 heldout %.6f plugin %.6f H_mm %.6f'%(bits0_1,bits0,e0['H'],e0['H_mm']), flush=True)
    del prev1,prev2,ctx0,ctx0_1,key_tr,key_te,counts,counts1,key_all
    # hierarchical levels: distances k//2, k//4, ..., 1
    levels=[]
    total_bits = n0 * bits0
    total_n = n0
    d=k//2
    while d>=1:
        # positions where pos % (2*d) == d  (midpoints between known positions at distance d)
        # left neighbor at i-d, right neighbor at i+d (may be sentinel at read boundary)
        left=np.full(N, SENT, dtype=np.uint16); right=np.full(N, SENT, dtype=np.uint16)
        left[d:]=qual[:-d]; right[:-d]=qual[d:]
        for s,l in zip(offsets,lengths):
            left[s:min(s+d,s+l)]=SENT
            e=s+l; right[max(s,e-d):e]=SENT
        ctx=(left.astype(np.uint32)*ACTX + right.astype(np.uint32))
        m=(pos % (2*d))==d
        m_test=m & mask_test; m_train=m & (~mask_test)
        q_tr=qual[m_train].astype(np.int64); q_te=qual[m_test].astype(np.int64)
        c_tr=ctx[m_train].astype(np.int64); c_te=ctx[m_test].astype(np.int64)
        key_tr=c_tr*A_q+q_tr; key_te=c_te*A_q+q_te
        counts=np.bincount(key_tr, minlength=ACTX*ACTX*A_q)
        n_ctx=counts.reshape(-1,A_q).sum(axis=1)
        c_te_v=counts[key_te].astype(np.float64); n_te_v=n_ctx[c_te].astype(np.float64)
        c0=np.bincount(q_tr, minlength=A_q).astype(np.float64)
        p0=(c0[q_te]+1.0)/(len(q_tr)+A_q)
        p=(c_te_v+1.0*p0)/(n_te_v+1.0)
        bits=float(-np.mean(np.log2(p)))
        key_all=ctx[m].astype(np.int64)*A_q+qual[m].astype(np.int64)
        e=entropy_from_counts(np.bincount(key_all, minlength=ACTX*ACTX*A_q), A_q, int(m.sum()))
        nm=int(m.sum())
        levels.append({'dist':d,'n':nm,'heldout':bits,'plugin':e['H'],'H_mm':e['H_mm']})
        total_bits += nm*bits; total_n += nm
        print('  level dist',d,'n',nm,'heldout %.6f plugin %.6f H_mm %.6f'%(bits,e['H'],e['H_mm']), flush=True)
        del left,right,ctx,key_tr,key_te,counts,key_all
        d//=2
    total_bits_per = total_bits/total_n
    res['stride'][str(k)]={'phase0_order1_heldout':bits0_1,'phase0_order2_heldout':bits0,'phase0_plugin':e0['H'],'phase0_H_mm':e0['H_mm'],'levels':levels,'total_bits_per_qual':total_bits_per,'total_n':total_n}
    print('STRIDE',k,'TOTAL bits/qual %.6f'%total_bits_per, flush=True)
with open('results/qual_bidir_ach.json','w') as f: json.dump(res,f,indent=1)
print('done',time.time()-t0)
