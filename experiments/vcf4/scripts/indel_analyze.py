#!/usr/bin/env python3
import sys, gzip, math, collections, time
path = sys.argv[1] if len(sys.argv)>1 else 'corpora/wave2/giab_hg001_happy.vcf.gz'
BASE={65:0,67:1,71:2,84:3}
def H(c):
    n=sum(c.values()); s=0.0
    for v in c.values():
        if v: p=v/n; s-=p*math.log2(p)
    return s
def order_entropy(seqs, order):
    # seqs: list of bytes; contexts reset per seq; returns bits total, n symbols, distinct ctx
    ctxs=collections.defaultdict(collections.Counter)
    n=0
    for s in seqs:
        prev=0
        for b in s:
            code=BASE.get(b,4)
            ctxs[prev][code]+=1; n+=1
            if code<4:
                prev=((prev<<2)|code)&((1<<(2*order))-1)
            else:
                prev=0
    tot=0.0
    for c in ctxs.values(): tot += sum(c.values())*H(c)
    return tot, n, len(ctxs)
def order_entropy_carry(refs, alts, order):
    # encode REF with ctx reset; encode ALT middle with ctx initialized from shared prefix (ref[0:p])
    ctxs=collections.defaultdict(collections.Counter); n=0
    for ref, alt in zip(refs, alts):
        prev=0
        for b in ref:
            code=BASE.get(b,4); ctxs[prev][code]+=1; n+=1
            prev=(((prev<<2)|code)&((1<<(2*order))-1)) if code<4 else 0
        # common prefix/suffix
        p=0; m=min(len(ref),len(alt))
        while p<m and ref[p]==alt[p]: p+=1
        s=0
        while s < min(len(ref)-p, len(alt)-p) and ref[len(ref)-1-s]==alt[len(alt)-1-s]: s+=1
        # init prev from prefix (ref[:p])
        prev=0
        for b in ref[:p]:
            code=BASE.get(b,4); prev=(((prev<<2)|code)&((1<<(2*order))-1)) if code<4 else 0
        mid=alt[p:len(alt)-s]
        for b in mid:
            code=BASE.get(b,4); ctxs[prev][code]+=1; n+=1
            prev=(((prev<<2)|code)&((1<<(2*order))-1)) if code<4 else 0
    tot=0.0
    for c in ctxs.values(): tot += sum(c.values())*H(c)
    return tot, n, len(ctxs)

t0=time.time()
refs=[]; alts=[]; pairs=collections.Counter(); n_indel=0; n_long=0; n_multi=0
prev_pair=None; pair_trans=collections.defaultdict(collections.Counter)
with gzip.open(path,'rb') as f:
    for line in f:
        if line[0:1]==b'#': continue
        p=line.rstrip(b'\n').split(b'\t')
        ref=p[3]; alt=p[4]
        if b',' in alt:
            n_multi+=1; continue
        if len(ref)==1 and len(alt)==1 and ref[0] in BASE and alt[0] in BASE:
            continue
        n_indel+=1
        if len(ref)>64 or len(alt)>64:
            n_long+=1
        if len(ref)<=64 and len(alt)<=64:
            refs.append(ref); alts.append(alt)
            pair=(len(ref),len(alt))
            pairs[pair]+=1
print(f"indels={n_indel} multi={n_multi} long={n_long} short={len(refs)} time={time.time()-t0:.1f}s")
print("top pairs", pairs.most_common(15), "distinct pairs", len(pairs))
print("pair H", H(pairs))
# entropy of pair conditioned on previous pair? and on ref_len / alt_len
for order in [0,1,2,3,4,5,6]:
    tot,n,nc = order_entropy(refs+alts, order)
    print(f"order{order}: bits={tot:.0f} bytes={tot/8:.0f} bits/base={tot/n:.4f} n={n} nctx={nc}")
for order in [2,3,4,5,6]:
    tot,n,nc = order_entropy_carry(refs, alts, order)
    print(f"carry order{order}: bits={tot:.0f} bytes={tot/8:.0f} bits/base={tot/n:.4f} n={n} nctx={nc}")
# prefix/suffix lengths entropy
pref=collections.Counter(); suf=collections.Counter()
for ref,alt in zip(refs,alts):
    p=0; m=min(len(ref),len(alt))
    while p<m and ref[p]==alt[p]: p+=1
    s=0
    while s<min(len(ref)-p,len(alt)-p) and ref[len(ref)-1-s]==alt[len(alt)-1-s]: s+=1
    pref[p]+=1; suf[s]+=1
print("pref H", H(pref), pref.most_common(10))
print("suf H", H(suf), suf.most_common(10))
# REF first base distribution vs alt etc
print("ref len H", H(collections.Counter(len(r) for r in refs)))
print("alt len H", H(collections.Counter(len(a) for a in alts)))
# conditional entropy of ref_len given alt_len etc
def Hcond(pairs):
    d=collections.defaultdict(collections.Counter)
    for (a,b),c in pairs.items(): d[b][a]+=c
    n=sum(pairs.values()); tot=0.0
    for k,c in d.items(): tot += sum(c.values())*H(c)
    return tot/n, len(d)
print("H(rlen|alen)=", Hcond(pairs))
# base entropy with context from previous record's ref end? skip
# counts of REF/ALT length > 31 (escape raw bits)
print("rlen>=31", sum(1 for r in refs if len(r)>=31), "alen>=31", sum(1 for a in alts if len(a)>=31))
