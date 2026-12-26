import json, time, math
import numpy as np
from fqcommon import *

t0=time.time()
headers, seqs, quals = load_fastq()
seq, qual, offsets, lengths = to_arrays(seqs, quals)
N=len(qual); A_q=89; SENT=89
mask_test = split_mask(offsets, lengths, 5, 0)
res={'N':int(N),'N_test':int(mask_test.sum()),'b':{}}
print('loaded',time.time()-t0, flush=True)

def heldout_dense_generic(ctx, sym, mask_test, A_sym, ctx_space, alpha=1.0):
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
    return bits, e

for b in [1,2,3,4]:
    maxc = 88 >> b
    A_c = maxc + 1
    CS = A_c + 1  # sentinel = A_c
    c = (qual >> b).astype(np.uint16)
    r = (qual & ((1<<b)-1)).astype(np.uint16)
    # pass 1: causal order-2 on c with sentinel
    ctx1 = full_context(c, offsets, lengths, 2, 'prev', CS, A_c)
    bits1, e1 = heldout_dense_generic(ctx1, c, mask_test, A_c, CS*CS, alpha=1.0)
    # pass 2: residual context (c_i, c_left, c_right, r_left) with sentinel
    left=np.full(N, A_c, dtype=np.uint16); right=np.full(N, A_c, dtype=np.uint16)
    rleft=np.full(N, (1<<b), dtype=np.uint16)
    left[1:]=c[:-1]; right[:-1]=c[1:]; rleft[1:]=r[:-1]
    for s,l in zip(offsets,lengths):
        left[s]=A_c; rleft[s]=(1<<b)
        e=s+l; right[e-1]=A_c
    # context space: c_i (A_c) * left (CS) * right (CS) * rleft (2^b+1)
    ctx2 = c.astype(np.uint32) + left.astype(np.uint32)*A_c + right.astype(np.uint32)*(A_c*CS) + rleft.astype(np.uint32)*(A_c*CS*CS)
    space2 = A_c*CS*CS*((1<<b)+1)
    bits2, e2 = heldout_dense_generic(ctx2, r, mask_test, 1<<b, space2, alpha=1.0)
    # also pass2 without rleft
    ctx2b = c.astype(np.uint32) + left.astype(np.uint32)*A_c + right.astype(np.uint32)*(A_c*CS)
    space2b = A_c*CS*CS
    bits2b, e2b = heldout_dense_generic(ctx2b, r, mask_test, 1<<b, space2b, alpha=1.0)
    res['b'][str(b)]={'A_c':A_c,'pass1_heldout':bits1,'pass1_plugin':e1['H'],'pass1_H_mm':e1['H_mm'],
                      'pass2_heldout':bits2,'pass2_plugin':e2['H'],'pass2_H_mm':e2['H_mm'],
                      'pass2_norleft_heldout':bits2b,'pass2_norleft_plugin':e2b['H'],
                      'total_heldout':bits1+bits2,'total_norleft_heldout':bits1+bits2b}
    print('b',b,'A_c',A_c,'pass1 %.6f (plugin %.6f) pass2 %.6f (plugin %.6f, norleft %.6f) TOTAL %.6f'%(bits1,e1['H'],bits2,e2['H'],bits2b,bits1+bits2), flush=True)
    del ctx1, ctx2, ctx2b, left, right, rleft, c, r
with open('results/qual_twopass.json','w') as f: json.dump(res,f,indent=1)
print('done',time.time()-t0)
