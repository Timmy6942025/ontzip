import numpy as np, math
def H_counts(counts):
    n=counts.sum()
    if n==0: return 0.0
    p=counts[counts>0]/n
    return float(-(p*np.log2(p)).sum())
def cond_H(S, C):
    uq, Cid = np.unique(C, return_inverse=True)
    uqS, Sid = np.unique(S, return_inverse=True)
    ns = len(uqS)
    key = Cid.astype(np.int64)*int(ns) + Sid.astype(np.int64)
    u,cnt = np.unique(key, return_counts=True)
    Hcs = H_counts(cnt)
    Hc = H_counts(np.bincount(Cid, minlength=len(uq)))
    return Hcs - Hc
def zigzag(v): return np.where(v>=0, v*2, -v*2-1).astype(np.int64)
def bitlen(u):
    b=np.zeros_like(u); x=u.copy()
    while x.max()>0:
        b += (x>0); x >>= 1
    return b.astype(np.int64)
def shift(a,k):
    r=np.zeros_like(a); r[k:]=a[:-k]; return r
path="corpora/wave4/bed/giab_hg001_happy.bed"
starts=[]; ends=[]; rl=[]; al=[]; chrom=[]
with open(path) as f:
    for line in f:
        p=line.rstrip('\n').split('\t')
        chrom.append(p[0]); starts.append(int(p[1])); ends.append(int(p[2])); rl.append(len(p[3])); al.append(len(p[4]))
n=len(starts)
chrom_id={}
cid=np.array([chrom_id.setdefault(c,len(chrom_id)) for c in chrom])
starts=np.array(starts,dtype=np.int64); ends=np.array(ends,dtype=np.int64); rl=np.array(rl,dtype=np.int64); al=np.array(al,dtype=np.int64)
changed=np.zeros(n,dtype=np.int64); changed[0]=1; changed[1:]=(cid[1:]!=cid[:-1])
delta=np.zeros(n,dtype=np.int64); delta[0]=starts[0]; delta[1:]=np.where(changed[1:]==1, starts[1:], starts[1:]-starts[:-1])
gap=np.zeros(n,dtype=np.int64); gap[0]=starts[0]; gap[1:]=np.where(changed[1:]==1, starts[1:], starts[1:]-ends[:-1])
rlb=bitlen(zigzag(rl)); alb=bitlen(zigzag(al))
for name, vals in [("delta",delta),("gap",gap)]:
    b=bitlen(zigzag(vals))
    p1=shift(b,1); p2=shift(b,2); p3=shift(b,3); p4=shift(b,4)
    ema=np.zeros(n,dtype=np.int64); e=0
    for i in range(n):
        ema[i]=e; e=(e*3+b[i])//4
    plb=shift(rlb,1)
    # recent density: sum of last 4/8/16 capped gaps
    gcap=np.minimum(np.abs(gap), 100000)
    s4=shift(gcap,1)+shift(gcap,2)+shift(gcap,3)+shift(gcap,4)
    s16=sum(shift(gcap,k) for k in range(1,17))
    d4=bitlen(zigzag(np.minimum(s4,1<<22)))
    d16=bitlen(zigzag(np.minimum(s16,1<<22)))
    # count small gaps in last 8
    small=(b<=5).astype(np.int64)
    cnt8=sum(shift(small,k) for k in range(1,9))
    print(f"=== {name}: H(b)={H_counts(np.bincount(b)):.4f}")
    tests = {
      "p1": p1,
      "p1,p2": p1*32+p2,
      "p1,p2,p3": p1*1024+p2*32+p3,
      "p1,p2,p3,p4": p1*32768+p2*1024+p3*32+p4,
      "v2": (((np.minimum(p1,7)*16+np.minimum(ema,15))*8+np.minimum(plb,7))*8+np.minimum(rlb,7))*2+changed,
      "p1(31),ema(16),plb(8),rlb(8),ch": (((p1*16+np.minimum(ema,15))*8+np.minimum(plb,7))*8+np.minimum(rlb,7))*2+changed,
      "p1,p2(31),plb7,rlb7": ((p1*32+p2)*8+np.minimum(plb,7))*8+np.minimum(rlb,7),
      "p1,p2(31),plb7,rlb7,ch": (((p1*32+p2)*8+np.minimum(plb,7))*8+np.minimum(rlb,7))*2+changed,
      "p1(7),ema(15),plb7,rlb7,alb7": ((((np.minimum(p1,7)*16+np.minimum(ema,15))*8+np.minimum(plb,7))*8+np.minimum(rlb,7))*8+np.minimum(alb,7))*2+changed,
      "p1(7),ema(15),plb7,rlb7,alb7,ch": ((((np.minimum(p1,7)*16+np.minimum(ema,15))*8+np.minimum(plb,7))*8+np.minimum(rlb,7))*8+np.minimum(alb,7))*2+changed,
      "p1(7),ema(15),plb7,rlb7,d4(8),ch": ((((np.minimum(p1,7)*16+np.minimum(ema,15))*8+np.minimum(plb,7))*8+np.minimum(rlb,7))*8+d4)*2+changed,
      "p1(7),ema(15),plb7,rlb7,cnt8(9),ch": ((((np.minimum(p1,7)*16+np.minimum(ema,15))*8+np.minimum(plb,7))*8+np.minimum(rlb,7))*16+cnt8)*2+changed,
      "p1,p2,p3(7),ema15,rlb7,plb7,ch": (((((np.minimum(p1,7)*8+np.minimum(p2,7))*8+np.minimum(p3,7))*16+np.minimum(ema,15))*8+np.minimum(plb,7))*8+np.minimum(rlb,7))*2+changed,
      "p1(7),p2(7),ema15,plb7,rlb7,ch": (((((np.minimum(p1,7)*8+np.minimum(p2,7))*16+np.minimum(ema,15))*8+np.minimum(plb,7))*8+np.minimum(rlb,7))*2+changed),
      "p1(7),ema15,plb7,rlb7,ch,chrom": (((((np.minimum(p1,7)*16+np.minimum(ema,15))*8+np.minimum(plb,7))*8+np.minimum(rlb,7))*2+changed)*32+cid),
    }
    for k,ctx in tests.items():
        print(f"  H({name} b | {k}) = {cond_H(b,ctx):.4f}")
