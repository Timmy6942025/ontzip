#!/usr/bin/env python3
"""Causal quality context exploration + sequence high orders (sample every `step`-th read)."""
import gzip, sys, re, time
import numpy as np
path = sys.argv[1] if len(sys.argv) > 1 else "corpora/gm24631_271.fastq.gz"
step = int(sys.argv[2]) if len(sys.argv) > 2 else 4
t0 = time.time()
seqs=[]; quals=[]; lens=[]
with gzip.open(path,'rb') as f:
    while True:
        h=f.readline()
        if not h: break
        s=f.readline().rstrip(b'\n'); f.readline(); q=f.readline().rstrip(b'\n')
        seqs.append(s); quals.append(q); lens.append(len(s))
keep = np.arange(len(seqs)) % step == 0
seqs=[s for s,k in zip(seqs,keep) if k]; quals=[q for q,k in zip(quals,keep) if k]
lens=np.array([l for l,k in zip(lens,keep) if k],dtype=np.int64)
lut=np.zeros(256,dtype=np.uint8); lut[ord('A')]=0; lut[ord('C')]=1; lut[ord('G')]=2; lut[ord('T')]=3
seq=lut[np.frombuffer(b''.join(seqs),dtype=np.uint8)]
qual=np.frombuffer(b''.join(quals),dtype=np.uint8)-34
# map 122 gap: q>=88 -> q-1
qual=np.where(qual>=88, qual-1, qual).astype(np.uint8)
N=len(seq)
read_id=np.repeat(np.arange(len(lens),dtype=np.int32),lens)
starts=np.zeros(N,dtype=bool); starts[np.repeat(np.cumsum(lens)-lens,lens)]=True
pos=np.arange(N,dtype=np.int64)-np.repeat(np.cumsum(lens)-lens,lens)
endpos=np.repeat(lens,lens)-1-pos
train=(read_id%5)!=0; test=~train
print("N",N,"train",train.sum(),"test",test.sum(),flush=True)

def kt(ctx, sym, K, name):
    c=ctx.astype(np.int64); key=c*K+sym.astype(np.int64); nctx=int(c.max())+1
    tr_cnt=np.bincount(key[train],minlength=nctx*K); ctx_cnt=np.bincount(c[train],minlength=nctx)
    cnt_s=tr_cnt[key[test]]; tot=ctx_cnt[c[test]]
    p=(cnt_s+0.5)/(tot+0.5*K)
    bps=-np.log2(p).sum()/test.sum()
    print(f"{name:46s} ctxs={int((ctx_cnt>0).sum()):8d} bits={bps:.4f} est_MB={bps*123012560/8/1e6:.2f}",flush=True)
    return bps

K=89
si=np.where(starts)[0]
def prevk(k):
    a=np.zeros(N,dtype=np.int64)
    a[k:]=qual[:-k]
    for off in range(k):
        idx=si+off; idx=idx[idx<N]; a[idx]=0
    return a
p1=prevk(1); p2=prevk(2); p3=prevk(3)
# causal qrun_prev: run length ending at i-1
qsame=np.zeros(N,dtype=bool); qsame[1:]=(qual[1:]==qual[:-1])&(~starts[1:])
qrun=np.zeros(N,dtype=np.int64)
# run length ending at i (including i)
run=np.ones(N,dtype=np.int64)
# vectorized: run length = i - last position where qsame false
idx=np.arange(N)
last_break=np.maximum.accumulate(np.where(~qsame,idx,0))
run=np.minimum(idx-last_break+1,15)
qrun_prev=np.zeros(N,dtype=np.int64); qrun_prev[1:]=run[:-1]; qrun_prev[starts]=0
# homopolymer run length of base at i (causal, seq known)
same=np.zeros(N,dtype=bool); same[1:]=(seq[1:]==seq[:-1])&(~starts[1:])
last_break=np.maximum.accumulate(np.where(~same,idx,0))
hp=np.minimum(idx-last_break+1,15)
# next base and prev base
nb=np.zeros(N,dtype=np.int64); nb[:-1]=seq[1:]; nb[np.repeat(np.cumsum(lens)-1,lens)]=0
pb=np.zeros(N,dtype=np.int64); pb[1:]=seq[:-1]; pb[starts]=0
base=seq.astype(np.int64)
posb=np.minimum(pos,63)
endb=np.minimum(endpos,63)
rm=np.bincount(read_id,weights=qual.astype(np.float64),minlength=len(lens))/lens
rmb=np.clip((rm/4).astype(np.int64),0,20)[read_id]
# local mean of last 8 quals (causal, excluding current): use cumsum per read
cs=np.cumsum(qual.astype(np.float64))
# subtract read start offset
start_off=np.repeat(np.cumsum(lens)-lens,lens)
# local mean over window [i-8, i-1]
i=np.arange(N)
lo=np.maximum(i-8, start_off)
hi=i
sums=cs[np.maximum(hi-1,0)] - np.where(lo>0, cs[np.maximum(lo-1,0)], 0.0)
# fix at read start: if hi==lo -> 0
cnt=hi-lo
lmean=np.where(cnt>0, sums/np.maximum(cnt,1), 0.0)
lmb=np.clip((lmean/4).astype(np.int64),0,20)

kt(p1*K+p2, qual, K, "order-2")
kt(p1*K+p2+qrun_prev*K*K, qual, K, "order-2 + qrun_prev")
kt(p1*K+p2+qrun_prev*K*K+base*K*K*16, qual, K, "order-2 + qrun_prev + base")
kt(p1*K+p2+base*K*K, qual, K, "order-2 + base")
kt(p1*K+p2+hp*K*K, qual, K, "order-2 + hp")
kt(p1*K+p2+base*K*K+hp*K*K*4, qual, K, "order-2 + base + hp")
kt(p1*K+p2+base*K*K+nb*K*K*4, qual, K, "order-2 + base + nextbase")
kt(p1*K+p2+pb*K*K+base*K*K*4+nb*K*K*16, qual, K, "order-2 + prevbase,base,nextbase")
kt(p1*K+p2+posb*K*K, qual, K, "order-2 + posb")
kt(p1*K+p2+endb*K*K, qual, K, "order-2 + endposb")
kt(p1*K+p2+lmb*K*K, qual, K, "order-2 + localmean8")
kt(p1*K+p2+rmb*K*K, qual, K, "order-2 + readmean")
kt(p1*K+p2+base*K*K+rmb*K*K*4, qual, K, "order-2 + base + readmean")
kt(p1*K+p2+base*K*K+lmb*K*K*4, qual, K, "order-2 + base + localmean8")
kt(p1*K+p2+base*K*K+qrun_prev*K*K*4, qual, K, "order-2 + base + qrun_prev")
kt(p1*K+p2+hp*K*K+qrun_prev*K*K*16, qual, K, "order-2 + hp + qrun_prev")
kt(p1*K+p2+base*K*K+hp*K*K*4+qrun_prev*K*K*64, qual, K, "order-2 + base + hp + qrun_prev")
kt(p1*K+p2+posb*K*K+base*K*K*64, qual, K, "order-2 + posb + base")
kt(p1*K+p2+endb*K*K+base*K*K*64, qual, K, "order-2 + endposb + base")

print("\n== sequence high orders ==",flush=True)
for k in [8,9,10,11]:
    ctx=np.zeros(N,dtype=np.int64)
    for j in range(1,k+1):
        sh=np.zeros(N,dtype=np.int64); sh[j:]=seq[:-j]
        ctx=ctx*4+sh
    kt(ctx, seq, 4, f"seq order-{k}")
    del ctx
# order-12 hashed to 2^20 contexts
ctx=np.zeros(N,dtype=np.int64)
for j in range(1,13):
    sh=np.zeros(N,dtype=np.int64); sh[j:]=seq[:-j]
    ctx=(ctx*4+sh)&((1<<20)-1)
kt(ctx, seq, 4, "seq order-12 hash20")
print("total %.1fs"%(time.time()-t0))
