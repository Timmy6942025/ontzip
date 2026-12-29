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
rlb=bitlen(zigzag(rl)); alb=bitlen(zigzag(al))
vals=delta
b=bitlen(zigzag(vals)).astype(np.int64)
p1=np.zeros(n,dtype=np.int64); p1[1:]=b[:-1]
p2=np.zeros(n,dtype=np.int64); p2[2:]=b[:-2]
plb=np.zeros(n,dtype=np.int64); plb[1:]=rlb[:-1]
# v2 ema
ema4=np.zeros(n,dtype=np.int64); e=0
for i in range(n):
    ema4[i]=min(e,15); e=(e*3+b[i])//4
v2ctx = (((np.minimum(p1,7)*16+ema4)*8+np.minimum(plb,7))*8+np.minimum(rlb,7))*2+changed
print("H(b)=",H_counts(np.bincount(b)),"H(b|v2)=",cond_H(b,v2ctx),"H(val|v2)=",cond_H(vals,v2ctx))
# causal means
cs=np.cumsum(b)
for k in [4,6,8,12,16,24,32]:
    mean=np.zeros(n,dtype=np.int64)
    idx=np.arange(n)
    lo=np.maximum(0, idx-k)
    cnt=np.maximum(1, idx-lo)
    mean=(cs-np.concatenate(([0],cs[:-1]))[lo])//cnt  # sum b[lo..i-1]
    print(f"mean{k:2d}: H(b|mean)={cond_H(b,mean):.4f} H(b|p1,mean)={cond_H(b,p1*32+mean):.4f} H(b|v2+mean)={cond_H(b,v2ctx*32+mean):.4f} H(val|v2+mean)={cond_H(vals,v2ctx*32+mean):.4f} H(val|p1,mean)={cond_H(vals,p1*32+mean):.4f}")
# proper EMA quantized
for W in [4,8,16,32,64,128]:
    em=np.zeros(n,dtype=np.int64); e=0
    for i in range(n):
        em[i]=min(e//16,31); e = e + ((b[i]*256 - e)//W)
    print(f"EMA{W:3d}: H(b|ema)={cond_H(b,em):.4f} H(b|p1,ema)={cond_H(b,p1*32+em):.4f} H(b|v2+ema)={cond_H(b,v2ctx*32+em):.4f} H(val|v2+ema)={cond_H(vals,v2ctx*32+em):.4f}")
# count of small gaps (b<=5) in last 8/16
small=(b<=5).astype(np.int64)
css=np.cumsum(small)
for k in [8,16]:
    lo=np.maximum(0, np.arange(n)-k)
    cnt=np.maximum(1, np.arange(n)-lo)
    c8=(css-np.concatenate(([0],css[:-1]))[lo])
    print(f"small{k}: H(b|c)={cond_H(b,c8):.4f} H(b|p1,c)={cond_H(b,p1*16+c8):.4f}")
# log gap EMA properly
lg=np.log2(np.maximum(np.abs(vals),1))
for W in [8,16,32,64]:
    em=np.zeros(n,dtype=np.int64); e=0.0
    for i in range(n):
        em[i]=int(min(max(e,0),15)*2)  # 0..30
        e = e + (lg[i]-e)/W
    print(f"logEMA{W:2d}: H(b|q)={cond_H(b,em):.4f} H(b|p1,q)={cond_H(b,p1*32+em):.4f} H(b|v2+q)={cond_H(b,v2ctx*32+em):.4f} H(val|v2+q)={cond_H(vals,v2ctx*32+em):.4f}")
