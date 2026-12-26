import json, time, math
import numpy as np
from fqcommon import *

t0=time.time()
headers, seqs, quals = load_fastq()
seq, qual, offsets, lengths = to_arrays(seqs, quals)
N=len(seq)
res={'N':int(N)}
print('loaded',time.time()-t0, flush=True)

def build_runs(x, sentinel, maxrl_hint=None):
    vals=[]; lens=[]; pvals=[]; plens=[]
    for s,l in zip(offsets,lengths):
        b=x[s:s+l]
        change=np.flatnonzero(b[1:]!=b[:-1])+1
        starts=np.concatenate(([0], change))
        ends=np.concatenate((change, [l]))
        rv=b[starts].astype(np.uint16)
        rl=(ends-starts).astype(np.uint32)
        pv=np.empty(len(rv), dtype=np.uint16); pv[0]=sentinel; pv[1:]=rv[:-1]
        pl=np.empty(len(rl), dtype=np.uint32); pl[0]=0; pl[1:]=rl[:-1]
        vals.append(rv); lens.append(rl); pvals.append(pv); plens.append(pl)
    return (np.concatenate(vals), np.concatenate(lens), np.concatenate(pvals), np.concatenate(plens))

# ---------------- BASE RLE ----------------
rb, rl, pb, prl = build_runs(seq, 4)
nrun=len(rb); maxrl=int(rl.max()); meanrun=N/nrun
print('base runs',nrun,'mean',meanrun,'maxrl',maxrl,time.time()-t0, flush=True)
A_b=4; S_b=4; A_rl=maxrl+1
def H1(counts, A, n):
    return entropy_from_counts(np.asarray(counts).reshape(1,-1), A, n)
base_counts=np.bincount(rb, minlength=A_b)
rl_counts=np.bincount(rl, minlength=A_rl)
base_rl=np.bincount(rb.astype(np.int64)*A_rl+rl, minlength=A_b*A_rl)
pb_base=np.bincount(pb.astype(np.int64)*A_b+rb, minlength=(S_b+1)*A_b)
pb_base_rl=np.bincount((pb.astype(np.int64)*A_b+rb)*A_rl+rl, minlength=(S_b+1)*A_b*A_rl)
pb_prl_base=np.bincount((pb.astype(np.int64)*A_rl+prl)*A_b+rb, minlength=(S_b+1)*A_rl*A_b)
pb_prl_base_rl=np.bincount(((pb.astype(np.int64)*A_rl+prl)*A_b+rb)*A_rl+rl, minlength=(S_b+1)*A_rl*A_b*A_rl)
pb_prl_rl=np.bincount((pb.astype(np.int64)*A_rl+prl)*A_rl+rl, minlength=(S_b+1)*A_rl*A_rl)
H_base=H1(base_counts,A_b,nrun)['H']
H_rl=H1(rl_counts,A_rl,nrun)['H']
H_rl_given_base=entropy_from_counts(base_rl,A_rl,nrun)['H']
H_base_given_pb=entropy_from_counts(pb_base,A_b,nrun)['H']
H_rl_given_base_pb=entropy_from_counts(pb_base_rl,A_rl,nrun)['H']
H_base_given_pb_prl=entropy_from_counts(pb_prl_base,A_b,nrun)['H']
H_rl_given_pb_prl_base=entropy_from_counts(pb_prl_base_rl,A_rl,nrun)['H']
H_rl_given_pb_prl=entropy_from_counts(pb_prl_rl,A_rl,nrun)['H']
res['base']={
 'n_runs':int(nrun),'mean_run':meanrun,'max_run':maxrl,
 'H_base_per_run':H_base,'H_runlen_per_run':H_rl,
 'H_base_runlen_per_run':H_base+H_rl_given_base,
 'H_base_given_prevbase':H_base_given_pb,
 'H_runlen_given_base_prevbase':H_rl_given_base_pb,
 'H_base_runlen_given_prevbase':H_base_given_pb+H_rl_given_base_pb,
 'H_base_given_prevbase_prevrunlen':H_base_given_pb_prl,
 'H_runlen_given_prevbase_prevrunlen':H_rl_given_pb_prl,
 'H_runlen_given_prevbase_prevrunlen_base':H_rl_given_pb_prl_base,
 'H_base_runlen_given_prevbase_prevrunlen':H_base_given_pb_prl+H_rl_given_pb_prl_base,
 'bits_per_base_simple':(H_base+H_rl_given_base)/meanrun,
 'bits_per_base_cond_prevbase':(H_base_given_pb+H_rl_given_base_pb)/meanrun,
 'bits_per_base_cond_prevbase_prevrunlen':(H_base_given_pb_prl+H_rl_given_pb_prl_base)/meanrun,
}
for k,v in res['base'].items():
    if isinstance(v,float): print('base',k,'%.6f'%v, flush=True)
    else: print('base',k,v, flush=True)
del rb,rl,pb,prl,base_rl,pb_base_rl,pb_prl_base,pb_prl_base_rl,pb_prl_rl

# ---------------- QUALITY RLE ----------------
qv, ql, qpv, qpl = build_runs(qual, 89)
nrunq=len(qv); maxrlq=int(ql.max()); meanrunq=N/nrunq
print('qual runs',nrunq,'mean',meanrunq,'maxrl',maxrlq,time.time()-t0, flush=True)
A_q=89; S_q=89; A_rlq=maxrlq+1
val_counts=np.bincount(qv, minlength=A_q)
rl_counts=np.bincount(ql, minlength=A_rlq)
val_rl=np.bincount(qv.astype(np.int64)*A_rlq+ql, minlength=A_q*A_rlq)
pv_val=np.bincount(qpv.astype(np.int64)*A_q+qv, minlength=(S_q+1)*A_q)
pv_val_rl=np.bincount((qpv.astype(np.int64)*A_q+qv)*A_rlq+ql, minlength=(S_q+1)*A_q*A_rlq)
# prev runlen bucket 8 (0 sentinel, 1..7 exact, 8 = >=8)
prl_b=np.minimum(qpl, 8).astype(np.int64)
NB=9
pv_prlb_val=np.bincount((qpv.astype(np.int64)*NB+prl_b)*A_q+qv, minlength=(S_q+1)*NB*A_q)
pv_prlb_val_rl=np.bincount(((qpv.astype(np.int64)*NB+prl_b)*A_q+qv)*A_rlq+ql, minlength=(S_q+1)*NB*A_q*A_rlq)
# bucketed current runlen 16 (1..15 exact, 16 = >=16)
rl_b=np.minimum(ql, 16).astype(np.int64); NB2=17
pv_prlb_val_rlb=np.bincount(((qpv.astype(np.int64)*NB+prl_b)*A_q+qv)*NB2+rl_b, minlength=(S_q+1)*NB*A_q*NB2)
H_val=H1(val_counts,A_q,nrunq)['H']
H_rlq=H1(rl_counts,A_rlq,nrunq)['H']
H_rlq_given_val=entropy_from_counts(val_rl,A_rlq,nrunq)['H']
H_val_given_pv=entropy_from_counts(pv_val,A_q,nrunq)['H']
H_rlq_given_val_pv=entropy_from_counts(pv_val_rl,A_rlq,nrunq)['H']
H_val_given_pv_prlb=entropy_from_counts(pv_prlb_val,A_q,nrunq)['H']
H_rlq_given_pv_prlb_val=entropy_from_counts(pv_prlb_val_rl,A_rlq,nrunq)['H']
H_rlb_given_pv_prlb_val=entropy_from_counts(pv_prlb_val_rlb,NB2,nrunq)['H']
res['qual']={
 'n_runs':int(nrunq),'mean_run':meanrunq,'max_run':maxrlq,
 'H_val_per_run':H_val,'H_runlen_per_run':H_rlq,
 'H_val_runlen_per_run':H_val+H_rlq_given_val,
 'H_val_given_prevval':H_val_given_pv,
 'H_runlen_given_val_prevval':H_rlq_given_val_pv,
 'H_val_runlen_given_prevval':H_val_given_pv+H_rlq_given_val_pv,
 'H_val_given_prevval_prevrunlen_b8':H_val_given_pv_prlb,
 'H_runlen_given_prevval_prevrunlen_b8_val':H_rlq_given_pv_prlb_val,
 'H_runlen_b16_given_prevval_prevrunlen_b8_val':H_rlb_given_pv_prlb_val,
 'H_val_runlen_given_prevval_prevrunlen_b8':H_val_given_pv_prlb+H_rlq_given_pv_prlb_val,
 'bits_per_qual_simple':(H_val+H_rlq_given_val)/meanrunq,
 'bits_per_qual_cond_prevval':(H_val_given_pv+H_rlq_given_val_pv)/meanrunq,
 'bits_per_qual_cond_prevval_prevrunlen_b8':(H_val_given_pv_prlb+H_rlq_given_pv_prlb_val)/meanrunq,
}
for k,v in res['qual'].items():
    if isinstance(v,float): print('qual',k,'%.6f'%v, flush=True)
    else: print('qual',k,v, flush=True)
with open('results/rle_entropy.json','w') as f: json.dump(res,f,indent=1)
print('done',time.time()-t0)
