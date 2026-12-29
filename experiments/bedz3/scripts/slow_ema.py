import numpy as np, math
def H_counts(counts):
    n=counts.sum()
    if n==0: return 0.0
    p=counts[counts>0]/n
    return float(-(p*np.log2(p)).sum())
def cond_H(S, C):
    uqC, Cid = np.unique(C, return_inverse=True)
    uqS, Sid = np.unique(S, return_inverse=True)
    key = Cid.astype(np.int64)*len(uqS) + Sid.astype(np.int64)
    u,cnt = np.unique(key, return_counts=True)
    return H_counts(cnt) - H_counts(np.bincount(Cid, minlength=len(uqC)))
def zigzag(v): return np.where(v>=0, v*2, -v*2-1).astype(np.int64)
def bitlen(u):
    b=np.zeros_like(u); x=u.copy()
    while x.max()>0:
        b += (x>0); x >>= 1
    return b.astype(np.int64)
path="corpora/wave4/bed/giab_hg001_happy.bed"
starts=[]; ends=[]; rl=[]; al=[]; chrom=[]
with open(path) as f:
    for line in f:
        p=line.rstrip('\n').split('\t')
        chrom.append(p[0]); starts.append(int(p[1])); ends.append(int(p[2])); rl.append(len(p[3])); al.append(len(p[4]))
n=len(starts)
cmap={}; cid=np.array([cmap.setdefault(c,len(cmap)) for c in chrom])
starts=np.array(starts,dtype=np.int64); ends=np.array(ends,dtype=np.int64); rl=np.array(rl,dtype=np.int64); al=np.array(al,dtype=np.int64)
changed=np.zeros(n,dtype=np.int64); changed[0]=1; changed[1:]=(cid[1:]!=cid[:-1])
delta=np.zeros(n,dtype=np.int64); delta[0]=starts[0]; delta[1:]=np.where(changed[1:]==1, starts[1:], starts[1:]-starts[:-1])
gap=np.zeros(n,dtype=np.int64); gap[0]=starts[0]; gap[1:]=np.where(changed[1:]==1, starts[1:], starts[1:]-ends[:-1])
rlb=bitlen(zigzag(rl)); alb=bitlen(zigzag(al))
for name, vals in [("delta",delta),("gap",gap)]:
    b=bitlen(zigzag(vals)).astype(np.int64)
    p1=np.zeros(n,dtype=np.int64); p1[1:]=b[:-1]
    p2=np.zeros(n,dtype=np.int64); p2[2:]=b[:-2]
    plb=np.zeros(n,dtype=np.int64); plb[1:]=rlb[:-1]
    # fast ema (v2)
    ema4=np.zeros(n,dtype=np.int64); e=0
    for i in range(n):
        ema4[i]=min(e,15); e=(e*3+b[i])//4
    print(f"=== {name}: H(b)={H_counts(np.bincount(b)):.4f} H(b|p1)={cond_H(b,p1):.4f}")
    # slow EMAs of bucket with integer accumulation scaled by 256
    for W in [8,16,32,64,128,256]:
        em=np.zeros(n,dtype=np.int64); e=0
        for i in range(n):
            em[i]=e*16//256 if False else e//16  # store /16
            e = e + ((b[i]*256 - e)//W)
        # quantize to 64 levels (e//16 gives bucket scale 0..26)
        q = np.clip(em, 0, 31)
        print(f"  W={W:4d}: H(b|slowema)={cond_H(b,q):.4f}  H(b|p1,slowema)={cond_H(b,p1*32+q):.4f}  H(b|v2ctx+slowema)=", end="")
        v2ctx = (((np.minimum(p1,7)*16+ema4)*8+np.minimum(plb,7))*8+np.minimum(rlb,7))*2+changed
        print(f"{cond_H(b, v2ctx*32+q):.4f}")
    # mean of last k buckets (causal)
    for k in [8,16,32,64]:
        cs=np.cumsum(b)
        mean=np.zeros(n,dtype=np.int64)
        for i in range(n):
            lo=max(0,i-k); mean[i]=(cs[i]-cs[lo])//max(1,i-lo)
        print(f"  mean last {k:2d}: H(b|mean)={cond_H(b,mean):.4f} H(b|p1,mean)={cond_H(b,p1*32+mean):.4f}")
    # EMA of log2(gap) float quantized
    lg=np.log2(np.maximum(np.abs(vals),1))
    for W in [8,16,32,64]:
        em=np.zeros(n); e=0.0
        for i in range(n):
            em[i]=e; e = e + (lg[i]-e)/W
        q=np.clip((em*4).astype(np.int64)+64,0,127)
        print(f"  logEMA W={W:2d}: H(b|q)={cond_H(b,q):.4f} H(b|p1,q)={cond_H(b,p1*128+q):.4f}")
