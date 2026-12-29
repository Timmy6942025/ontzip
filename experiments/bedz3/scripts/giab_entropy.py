import numpy as np, math, sys, time

def load_giab(path):
    chroms=[]; starts=[]; ends=[]; rl=[]; al=[]
    with open(path) as f:
        for line in f:
            p=line.rstrip('\n').split('\t')
            chroms.append(p[0]); starts.append(int(p[1])); ends.append(int(p[2])); rl.append(len(p[3])); al.append(len(p[4]))
    chrom_map={}
    cid=np.empty(len(chroms), dtype=np.int32)
    for i,c in enumerate(chroms):
        if c not in chrom_map: chrom_map[c]=len(chrom_map)
        cid[i]=chrom_map[c]
    return cid, np.array(starts,dtype=np.int64), np.array(ends,dtype=np.int64), np.array(rl,dtype=np.int64), np.array(al,dtype=np.int64)

def zigzag(v):
    return np.where(v>=0, v*2, -v*2-1).astype(np.int64)
def bitlen(u):
    b=np.zeros_like(u)
    x=u.copy()
    while x.max()>0:
        b += (x>0)
        x >>= 1
    return b.astype(np.int64)

def H_counts(counts):
    n=counts.sum()
    if n==0: return 0.0
    p=counts[counts>0]/n
    return float(-(p*np.log2(p)).sum())

def dense(c):
    u,inv=np.unique(c, return_inverse=True)
    return inv.astype(np.int64), len(u)

def cond_H(S, C):
    n=len(S)
    Cid, nc = dense(C)
    Sid, ns = dense(S)
    key = Cid * ns + Sid
    u, cnt = np.unique(key, return_counts=True)
    Hcs = H_counts(cnt)
    cc = np.bincount(Cid, minlength=nc)
    Hc = H_counts(cc)
    return Hcs - Hc

def main():
    t0=time.time()
    cid, starts, ends, rl, al = load_giab("corpora/wave4/bed/giab_hg001_happy.bed")
    n=len(starts)
    print("loaded", n, "in", round(time.time()-t0,1), flush=True)
    changed = np.zeros(n, dtype=np.int64); changed[0]=1
    changed[1:] = (cid[1:]!=cid[:-1]).astype(np.int64)
    delta = np.zeros(n, dtype=np.int64); delta[0]=starts[0]
    delta[1:] = np.where(changed[1:]==1, starts[1:], starts[1:]-starts[:-1])
    gap = np.zeros(n, dtype=np.int64); gap[0]=starts[0]
    gap[1:] = np.where(changed[1:]==1, starts[1:], starts[1:]-ends[:-1])
    reflen = ends-starts
    rlb = bitlen(zigzag(reflen))
    gb = bitlen(zigzag(gap))
    db = bitlen(zigzag(delta))
    print("gap bucket min/max", gb.min(), gb.max(), "ref len bucket min/max", rlb.min(), rlb.max(), flush=True)
    print("H(gap value)", H_counts(np.bincount(zigzag(gap))), "H(delta value)", H_counts(np.bincount(zigzag(delta))), flush=True)
    def lag(a,k):
        r=np.zeros_like(a)
        if k < len(a):
            r[k:] = a[:-k]
        return r
    pb1=lag(gb,1); pb2=lag(gb,2); pb3=lag(gb,3); pb4=lag(gb,4); pb5=lag(gb,5); pb6=lag(gb,6)
    rlc=np.minimum(rlb,15)
    tests = {
      "prev1": pb1,
      "prev1,prev2": pb1*64+pb2,
      "prev1,prev2,prev3": pb1*4096+pb2*64+pb3,
      "prev1,prev2,prev3,prev4": pb1*262144+pb2*4096+pb3*64+pb4,
      "prev1,currl": pb1*16+rlc,
      "prev1,prev2,currl": pb1*1024+pb2*16+rlc,
      "prev1,prev2,prev3,currl": pb1*65536+pb2*1024+pb3*16+rlc,
      "prev1,prev2,prev3,prev4,currl": pb1*1048576+pb2*16384+pb3*256+pb4*16+rlc,
      "prev1,prev2,prev3,prev4,prev5,prev6": pb1*32768+pb2*4096+pb3*512+pb4*64+pb5*8+pb6,
      "prev1..prev6,currl": (pb1*32768+pb2*4096+pb3*512+pb4*64+pb5*8+pb6)*16+rlc,
    }
    for name,ctx in tests.items():
        print(f"H(gb | {name}) = {cond_H(gb, ctx):.4f}", flush=True)
    def extra_bits_entropy(vals, b):
        u=zigzag(vals); tot=0.0
        for bk in range(2, int(b.max())+1):
            m=(b==bk); cnt=int(m.sum())
            if cnt==0: continue
            eb=bk-1; ex=u[m]-(1<<(bk-1))
            for i in range(eb):
                bit=(ex>>(eb-1-i))&1
                c=np.bincount(bit,minlength=2)
                tot += H_counts(c)*cnt
        return tot/len(vals)
    def extra_prefix_H(vals, b, prefix_bits=4):
        u=zigzag(vals); tot=0.0
        for bk in range(2, int(b.max())+1):
            m=(b==bk); cnt=int(m.sum())
            if cnt==0: continue
            eb=bk-1; ex=u[m]-(1<<(bk-1))
            pref=np.zeros(cnt,dtype=np.int64)
            for i in range(eb):
                bit=(ex>>(eb-1-i))&1
                if i < prefix_bits: ctx=pref
                else: ctx=np.full(cnt, 1<<prefix_bits)
                for c in np.unique(ctx):
                    mm=(ctx==c); bc=np.bincount(bit[mm],minlength=2)
                    tot += H_counts(bc)*int(mm.sum())
                pref=(pref<<1)|bit
        return tot/len(vals)
    print("H(extra | bucket) gap", extra_bits_entropy(gap, gb), "delta", extra_bits_entropy(delta, db), flush=True)
    print("H(extra | bucket, prefix4) gap", extra_prefix_H(gap, gb, 4), flush=True)
    print("H(extra | bucket, prefix8) gap", extra_prefix_H(gap, gb, 8), flush=True)
    # value entropy given ctx
    for name,ctx in [("prev1,prev2", pb1*64+pb2), ("prev1,prev2,prev3", pb1*4096+pb2*64+pb3), ("prev1,prev2,prev3,currl", pb1*65536+pb2*1024+pb3*16+rlc), ("prev1,prev2,prev3,prev4,prev5,prev6,currl", (pb1*32768+pb2*4096+pb3*512+pb4*64+pb5*8+pb6)*16+rlc)]:
        print(f"H(gap value | {name}) = {cond_H(gap, ctx):.4f}", flush=True)
    g_cap=np.minimum(gap, 1<<20)
    s4 = lag(g_cap,1)+lag(g_cap,2)+lag(g_cap,3)+lag(g_cap,4)
    dens4 = bitlen(zigzag(np.minimum(s4, 1<<20)))
    s8 = s4+lag(g_cap,5)+lag(g_cap,6)+lag(g_cap,7)+lag(g_cap,8)
    dens8 = bitlen(zigzag(np.minimum(s8, 1<<20)))
    print("H(gb | pb1,pb2,pb3,dens4)", cond_H(gb, pb1*512+pb2*64+pb3*8+dens4), flush=True)
    print("H(gb | pb1,pb2,pb3,dens8)", cond_H(gb, pb1*512+pb2*64+pb3*8+dens8), flush=True)
    print("H(gb | pb1,pb2,pb3,pb4,currl,dens4)", cond_H(gb, (pb1*4096+pb2*512+pb3*64+pb4*8+dens4)*16+rlc), flush=True)
    # delta-of-delta
    dd = np.zeros(n, dtype=np.int64); dd[1:] = gap[1:]-gap[:-1]
    ddb = bitlen(zigzag(dd))
    print("H(dd value)", H_counts(np.bincount(zigzag(dd))), "H(ddb|gb,gb2)", cond_H(ddb, gb*64+lag(gb,1)), flush=True)
    print("time", round(time.time()-t0,1))
main()
