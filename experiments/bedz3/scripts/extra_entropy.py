import numpy as np, math, collections
def H_counts(counts):
    n=counts.sum()
    if n==0: return 0.0
    p=counts[counts>0]/n
    return float(-(p*np.log2(p)).sum())
def cond_H_bits(bit, ctx):
    # returns total bits sum over samples
    uq, cid = np.unique(ctx, return_inverse=True)
    key = cid.astype(np.int64)*2 + bit.astype(np.int64)
    u,cnt = np.unique(key, return_counts=True)
    Hc = H_counts(np.bincount(cid, minlength=len(uq)))
    return (H_counts(cnt) - Hc) * len(bit)
path="corpora/wave4/bed/giab_hg001_happy.bed"
starts=[]; ends=[]; rl=[]; chrom=[]
with open(path) as f:
    for line in f:
        p=line.rstrip('\n').split('\t')
        chrom.append(p[0]); starts.append(int(p[1])); ends.append(int(p[2])); rl.append(len(p[3]))
n=len(starts)
chrom_id={}
cid=np.array([chrom_id.setdefault(c,len(chrom_id)) for c in chrom])
starts=np.array(starts,dtype=np.int64); ends=np.array(ends,dtype=np.int64); rl=np.array(rl,dtype=np.int64)
changed=np.zeros(n,dtype=np.int64); changed[0]=1; changed[1:]=(cid[1:]!=cid[:-1])
delta=np.zeros(n,dtype=np.int64); delta[0]=starts[0]; delta[1:]=np.where(changed[1:]==1, starts[1:], starts[1:]-starts[:-1])
gap=np.zeros(n,dtype=np.int64); gap[0]=starts[0]; gap[1:]=np.where(changed[1:]==1, starts[1:], starts[1:]-ends[:-1])
def zigzag(v): return np.where(v>=0, v*2, -v*2-1).astype(np.int64)
def bitlen(u):
    b=np.zeros_like(u); x=u.copy()
    while x.max()>0:
        b += (x>0); x >>= 1
    return b.astype(np.int64)
def shift(a,k):
    r=np.zeros_like(a); r[k:]=a[:-k]; return r
for name, vals in [("gap",gap),("delta",delta)]:
    u=zigzag(vals); b=bitlen(u)
    pb=shift(b,1); p2b=shift(b,2); p3b=shift(b,3)
    ema=np.zeros(n,dtype=np.int64)
    e=0
    for i in range(n):
        ema[i]=e
        e=(e*3+b[i])//4
    plb=shift(bitlen(zigzag(rl)),1)
    rlb=bitlen(zigzag(rl))
    # uniform reference: sum over bucket (b-1)
    uni = np.maximum(b-1,0).sum()
    # static H(extra | bucket) and variants
    tot_bucket = 0.0
    tot_ctx = {}
    for i in range(int(b.max())):
        m=(b==i)
        cnt=int(m.sum())
        if cnt==0 or i<2: continue
        eb=i-1; ex=u[m]-(1<<(i-1))
        # collect bits matrix
        bits=np.stack([((ex>>(eb-1-k))&1) for k in range(eb)], axis=1) if eb>0 else None
        if bits is None: continue
        for k in range(eb):
            bit=bits[:,k]
            tot_bucket += H_counts(np.bincount(bit,minlength=2)) * len(bit)
            # condition on prev bucket clipped 7, ema clipped 15, curr rl bucket, prev rl bucket
            for label, ctx in [("pb7", np.minimum(pb[m],7)), ("pb31", pb[m]), ("ema15", np.minimum(ema[m],15)), ("rlb7", np.minimum(rlb[m],7)), ("plb7", np.minimum(plb[m],7))]:
                if label not in tot_ctx: tot_ctx[label]=0.0
                tot_ctx[label] += cond_H_bits(bit, ctx)
            # combined
            ctx = (np.minimum(pb[m],7)*16 + np.minimum(ema[m],15))*8 + np.minimum(rlb[m],7)
            if "pb7_ema15_rlb7" not in tot_ctx: tot_ctx["pb7_ema15_rlb7"]=0.0
            tot_ctx["pb7_ema15_rlb7"] += cond_H_bits(bit, ctx)
            ctx2 = (np.minimum(pb[m],31)*32 + np.minimum(p2b[m],31))
            if "pb31_p2b31" not in tot_ctx: tot_ctx["pb31_p2b31"]=0.0
            tot_ctx["pb31_p2b31"] += cond_H_bits(bit, ctx2)
            ctx3 = np.minimum(pb[m],7)*16 + np.minimum(ema[m],15)
            if "pb7_ema15" not in tot_ctx: tot_ctx["pb7_ema15"]=0.0
            tot_ctx["pb7_ema15"] += cond_H_bits(bit, ctx3)
    print(f"=== {name}: uniform extra bits={uni/n:.4f} b/line, H(extra|bucket)={tot_bucket/n:.4f}")
    for k,v in tot_ctx.items():
        print(f"   H(extra | bucket, {k}) = {v/n:.4f}  (gain {((tot_bucket-v)/n):.4f} b/line)")
