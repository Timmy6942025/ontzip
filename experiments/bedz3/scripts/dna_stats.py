import collections, math
def Hc(c):
    n=sum(c.values())
    if n==0: return 0.0
    return -sum(v*math.log2(v/n) for v in c.values() if v)/n
def code(ch): return {'A':0,'C':1,'G':2,'T':3}.get(ch,4)
path="corpora/wave4/bed/giab_hg001_happy.bed"
refs=[]; alts=[]
with open(path) as f:
    for line in f:
        p=line.rstrip('\n').split('\t')
        refs.append(p[3]); alts.append(p[4])
# multi-base ref alleles
multi=[r for r in refs if len(r)>1]
print("multi ref alleles", len(multi), "bases", sum(len(r) for r in multi))
# period match statistics for multi-base ref
for p in [1,2,3,4,5,6]:
    tot=0; hit=0
    for r in multi:
        for i in range(p,len(r)):
            tot+=1
            if r[i]==r[i-p]: hit+=1
    print(f"ref multi: P(base[i]==base[i-{p}]) = {hit/tot:.4f} (n={tot})")
# conditional entropy with exact prev k bases (k=1..4), plus fb/idx/len bucket
for k in [1,2,3,4]:
    ctx=collections.Counter(); joint=collections.Counter()
    for r in multi:
        n=len(r)
        for i in range(k,n):
            key=r[i-k:i]
            ctx[key]+=1; joint[(key,r[i])]+=1
    H=-sum(v*math.log2(v/ctx[key]) for (key,ch),v in joint.items())/sum(ctx.values())
    print(f"ref multi H(base | prev{k}) = {H:.4f} nctx={len(ctx)}")
# v2 ctx entropy on multi only
ctx=collections.Counter(); joint=collections.Counter()
for r in multi:
    n=len(r); rl=n; lb=min(rl,7)
    prevb=prev2b=prev3b=prev4b=firstb=5
    for i,ch in enumerate(r):
        cd=code(ch)
        idxc=0 if i==0 else (1 if i==1 else 2)
        fb=firstb if i>0 else 5
        c=((((((prevb*6+prev2b)*6+prev3b)*6+prev4b)*6+fb)*3+idxc)*8+lb)
        ctx[c]+=1; joint[(c,cd)]+=1
        if i==0: firstb=cd
        prev4b=prev3b; prev3b=prev2b; prev2b=prevb; prevb=cd
print("ref multi H(base | v2ctx) =", -sum(v*math.log2(v/ctx[c]) for (c,cd),v in joint.items())/sum(ctx.values()), "nctx used", len(ctx))
# v2 context but without fb, or without len, etc.
for name, fn in [
  ("prev4,fb,idx,lb", lambda prevs,fb,idx,lb: (((((prevs[0]*6+prevs[1])*6+prevs[2])*6+prevs[3])*6+fb)*3+idx)*8+lb),
  ("prev4,idx,lb", lambda prevs,fb,idx,lb: ((((prevs[0]*6+prevs[1])*6+prevs[2])*6+prevs[3])*3+idx)*8+lb),
  ("prev4,fb,lb", lambda prevs,fb,idx,lb: (((((prevs[0]*6+prevs[1])*6+prevs[2])*6+prevs[3])*6+fb))*8+lb),
  ("prev4 only", lambda prevs,fb,idx,lb: (((prevs[0]*6+prevs[1])*6+prevs[2])*6+prevs[3])),
  ("prev3,idx,lb", lambda prevs,fb,idx,lb: (((prevs[0]*6+prevs[1])*6+prevs[2])*3+idx)*8+lb),
  ("prev2,idx,lb", lambda prevs,fb,idx,lb: (((prevs[0]*6+prevs[1])*3+idx)*8+lb)),
  ("prev1,idx,lb", lambda prevs,fb,idx,lb: ((prevs[0]*3+idx)*8+lb)),
  ("idx,lb,fb", lambda prevs,fb,idx,lb: ((fb*3+idx)*8+lb)),
]:
    ctx=collections.Counter(); joint=collections.Counter()
    for r in multi:
        n=len(r); lb=min(n,7); prevs=[5,5,5,5]; fb=5
        for i,ch in enumerate(r):
            cd=code(ch); idx=0 if i==0 else (1 if i==1 else 2); f=fb if i>0 else 5
            c=fn(prevs,f,idx,lb)
            ctx[c]+=1; joint[(c,cd)]+=1
            if i==0: fb=cd
            prevs=[cd,prevs[0],prevs[1],prevs[2]]
    print(f"ref multi H(base | {name}) = {-sum(v*math.log2(v/ctx[c]) for (c,cd),v in joint.items())/sum(ctx.values()):.4f} nctx={len(ctx)}")
# alt mid bases
mid_seq=[]
for r,a in zip(refs,alts):
    rl,al=len(r),len(a)
    if rl==1 and al==1: continue
    p=0
    while p<min(rl,al) and r[p]==a[p]: p+=1
    sl=0
    while sl<min(rl-p,al-p) and r[rl-1-sl]==a[al-1-sl]: sl+=1
    mid=a[p:al-sl]
    if mid: mid_seq.append((mid, r[p-1] if p>0 else 'X', rl>1 and al==1, rl==1 and al>1))
print("mid strings", len(mid_seq), "bases", sum(len(m) for m,_,_,_ in mid_seq))
for p in [1,2,3]:
    tot=0; hit=0
    for m,anchor,t0,t1 in mid_seq:
        for i in range(p,len(m)):
            tot+=1
            if m[i]==m[i-p]: hit+=1
    print(f"mid P(base[i]==base[i-{p}]) = {hit/tot:.4f}")
for name,fn in [
  ("v2 (prev,anchor,isf)", lambda prevs,anchor,idx,mlen: 125+((prevs[0]*6+anchor)*2+(1 if idx==0 else 0))),
  ("prev1,prev2,anchor,isf", lambda prevs,anchor,idx,mlen: (((prevs[0]*6+prevs[1])*6+anchor)*2+(1 if idx==0 else 0))),
  ("prev2,anchor,isf", lambda prevs,anchor,idx,mlen: (((prevs[0]*6+prevs[1])*6+anchor)*2+(1 if idx==0 else 0))),
  ("prev2 only", lambda prevs,anchor,idx,mlen: (prevs[0]*6+prevs[1])),
  ("prev1,anchor", lambda prevs,anchor,idx,mlen: (prevs[0]*6+anchor)),
  ("prev3,anchor,isf", lambda prevs,anchor,idx,mlen: ((((prevs[0]*6+prevs[1])*6+prevs[2])*6+anchor)*2+(1 if idx==0 else 0))),
  ("prev1,anchor,isf,mlenb", lambda prevs,anchor,idx,mlen: (((prevs[0]*6+anchor)*2+(1 if idx==0 else 0))*8+min(mlen,7))),
  ("prev1,anchor,idx2", lambda prevs,anchor,idx,mlen: (((prevs[0]*6+anchor)*3+min(idx,2)))),
]:
    ctx=collections.Counter(); joint=collections.Counter()
    for m,anchor,t0,t1 in mid_seq:
        n=len(m); prevs=[code(anchor) if anchor!='X' else 5,5,5]
        for i,ch in enumerate(m):
            cd=code(ch); c=fn(prevs,code(anchor) if anchor!='X' else 5,i,n)
            ctx[c]+=1; joint[(c,cd)]+=1
            prevs=[cd,prevs[0],prevs[1]]
    print(f"mid H(base | {name}) = {-sum(v*math.log2(v/ctx[c]) for (c,cd),v in joint.items())/sum(ctx.values()):.4f} nctx={len(ctx)}")
