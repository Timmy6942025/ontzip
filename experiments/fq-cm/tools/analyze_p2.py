#!/usr/bin/env python3
"""Phase 2 analysis: sequence overlap/repeats + richer quality contexts (sample every `step`-th read)."""
import gzip, sys, time, collections
import numpy as np
path = sys.argv[1] if len(sys.argv) > 1 else "corpora/gm24631_271.fastq.gz"
step = int(sys.argv[2]) if len(sys.argv) > 2 else 4
t0=time.time()
seqs=[]; quals=[]; lens=[]
with gzip.open(path,'rb') as f:
    while True:
        h=f.readline()
        if not h: break
        s=f.readline().rstrip(b'\n'); f.readline(); q=f.readline().rstrip(b'\n')
        seqs.append(s); quals.append(q); lens.append(len(s))
keep=np.arange(len(seqs))%step==0
seqs=[s for s,k in zip(seqs,keep) if k]; quals=[q for q,k in zip(quals,keep) if k]
lens=np.array([l for l,k in zip(lens,keep) if k],dtype=np.int64)
lut=np.zeros(256,dtype=np.uint8); lut[ord('A')]=0; lut[ord('C')]=1; lut[ord('G')]=2; lut[ord('T')]=3
seq=lut[np.frombuffer(b''.join(seqs),dtype=np.uint8)]
qual=np.frombuffer(b''.join(quals),dtype=np.uint8)-34
qual=np.where(qual>=88,qual-1,qual).astype(np.uint8)
N=len(seq)
read_id=np.repeat(np.arange(len(lens),dtype=np.int32),lens)
starts=np.zeros(N,dtype=bool); starts[np.repeat(np.cumsum(lens)-lens,lens)]=True
pos=np.arange(N,dtype=np.int64)-np.repeat(np.cumsum(lens)-lens,lens)
endpos=np.repeat(lens,lens)-1-pos
train=(read_id%5)!=0; test=~train
print("sample N",N,"reads",len(lens),flush=True)

def kt(ctx,sym,K,name):
    c=ctx.astype(np.int64); key=c*K+sym.astype(np.int64); nctx=int(c.max())+1
    tr_cnt=np.bincount(key[train],minlength=nctx*K); ctx_cnt=np.bincount(c[train],minlength=nctx)
    cnt_s=tr_cnt[key[test]]; tot=ctx_cnt[c[test]]
    p=(cnt_s+0.5)/(tot+0.5*K)
    bps=-np.log2(p).sum()/test.sum()
    print(f"{name:44s} ctxs={int((ctx_cnt>0).sum()):8d} bits={bps:.4f} est_MB={bps*123012560/8/1e6:.2f}",flush=True)
    return bps

# ---- sequence: shared k-mers across reads ----
print("\n== sequence shared k-mers across reads ==",flush=True)
for k in [15,19,25]:
    # sample k-mers from reads, count distinct reads containing each
    d=collections.defaultdict(set)
    for ri,s in enumerate(seqs):
        if len(s)<k: continue
        # sample every 10th k-mer for speed
        for j in range(0,len(s)-k+1,10):
            d[s[j:j+k]].add(ri)
    shared=sum(1 for v in d.values() if len(v)>1)
    tot=len(d)
    print(f"k={k}: sampled distinct={tot} shared_across_reads={shared} ({100*shared/max(tot,1):.2f}%)",flush=True)

# ---- sequence: canonical RC context entropy ----
print("\n== sequence canonical RC context ==",flush=True)
rc_lut=np.array([3,2,1,0],dtype=np.int64)  # A<->T, C<->G
for k in [8,10]:
    ctx=np.zeros(N,dtype=np.int64)
    for j in range(1,k+1):
        sh=np.zeros(N,dtype=np.int64); sh[j:]=seq[:-j]
        ctx=ctx*4+sh
    kt(ctx,seq,4,f"order-{k} plain")
    # canonical: min(ctx, rc(ctx))
    rc=np.zeros(N,dtype=np.int64)
    tmp=ctx.copy()
    for j in range(k):
        rc=rc*4+rc_lut[tmp&3]
        tmp>>=2
    canon=np.minimum(ctx,rc)
    kt(canon,seq,4,f"order-{k} canonical RC")
    del ctx,rc,canon

# ---- quality richer contexts ----
print("\n== quality richer contexts ==",flush=True)
K=89
si=np.where(starts)[0]
def prevk(k):
    a=np.zeros(N,dtype=np.int64); a[k:]=qual[:-k]
    for off in range(k):
        idx=si+off; idx=idx[idx<N]; a[idx]=0
    return a
p1=prevk(1); p2=prevk(2); p3=prevk(3)
qsame=np.zeros(N,dtype=bool); qsame[1:]=(qual[1:]==qual[:-1])&(~starts[1:])
idx=np.arange(N)
last_break=np.maximum.accumulate(np.where(~qsame,idx,0))
run=np.minimum(idx-last_break+1,15)
qrun_prev=np.zeros(N,dtype=np.int64); qrun_prev[1:]=run[:-1]; qrun_prev[starts]=0
same=np.zeros(N,dtype=bool); same[1:]=(seq[1:]==seq[:-1])&(~starts[1:])
last_break=np.maximum.accumulate(np.where(~same,idx,0))
hp=np.minimum(idx-last_break+1,15)
nb=np.zeros(N,dtype=np.int64); nb[:-1]=seq[1:]; nb[np.repeat(np.cumsum(lens)-1,lens)]=0
pb=np.zeros(N,dtype=np.int64); pb[1:]=seq[:-1]; pb[starts]=0
base=seq.astype(np.int64)
posb=np.minimum(pos,63); endb=np.minimum(endpos,63)
rm=np.bincount(read_id,weights=qual.astype(np.float64),minlength=len(lens))/lens
rmb=np.clip((rm/4).astype(np.int64),0,20)[read_id]
cs=np.cumsum(qual.astype(np.float64))
start_off=np.repeat(np.cumsum(lens)-lens,lens)
i=np.arange(N); lo=np.maximum(i-8,start_off); hi=i
sums=cs[np.maximum(hi-1,0)]-np.where(lo>0,cs[np.maximum(lo-1,0)],0.0)
cnt=hi-lo; lmean=np.where(cnt>0,sums/np.maximum(cnt,1),0.0); lmb=np.clip((lmean/4).astype(np.int64),0,20)
# 3-mer around position (prev, cur, next)
kmer3=pb*16+base*4+nb
# order-3 hashed to 2^16
ctx3h=((p1*K+p2)*K+p3)&0xFFFF
c2=p1*K+p2
kt(c2,qual,K,"order-2")
kt(c2+base*K*K,qual,K,"o2+base")
kt(c2+base*K*K+hp*K*K*4,qual,K,"o2+base+hp")
kt(c2+base*K*K+hp*K*K*4+qrun_prev*K*K*64,qual,K,"o2+base+hp+qrun")
kt(c2+base*K*K+qrun_prev*K*K*4,qual,K,"o2+base+qrun")
kt(c2+hp*K*K+qrun_prev*K*K*16,qual,K,"o2+hp+qrun")
kt(c2+kmer3*K*K,qual,K,"o2+kmer3")
kt(c2+posb*K*K,qual,K,"o2+posb")
kt(c2+endb*K*K,qual,K,"o2+endposb")
kt(c2+rmb*K*K,qual,K,"o2+readmean")
kt(c2+lmb*K*K,qual,K,"o2+localmean8")
kt(ctx3h,qual,K,"order-3 hash16")
kt(c2+base*K*K+posb*K*K*4,qual,K,"o2+base+posb")
kt(c2+base*K*K+endb*K*K*4,qual,K,"o2+base+endposb")
kt(c2+base*K*K+rmb*K*K*4,qual,K,"o2+base+readmean")
kt(c2+base*K*K+lmb*K*K*4,qual,K,"o2+base+localmean8")
kt(c2+base*K*K+hp*K*K*4+posb*K*K*64,qual,K,"o2+base+hp+posb")
kt(c2+base*K*K+hp*K*K*4+endb*K*K*64,qual,K,"o2+base+hp+endposb")
kt(c2+base*K*K+hp*K*K*4+rmb*K*K*64,qual,K,"o2+base+hp+readmean")
kt(c2+base*K*K+hp*K*K*4+lmb*K*K*64,qual,K,"o2+base+hp+localmean8")
print("total %.1fs"%(time.time()-t0))
