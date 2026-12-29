#!/usr/bin/env python3
import sys, math
import numpy as np
from collections import Counter

d = np.load(sys.argv[1] if len(sys.argv)>1 else '/tmp/vcf4work/giab_feat.npz')
N = len(d['pos'])
print(f"N={N}")

def H(counts):
    counts = np.asarray(counts, dtype=np.float64)
    n = counts.sum()
    if n <= 0: return 0.0
    p = counts[counts>0] / n
    return float(-(p*np.log2(p)).sum())

def Hcond(y, x):
    # x,y integer arrays; returns H(y|x) in bits and number of contexts
    order = np.argsort(x, kind='stable')
    xs = x[order]; ys = y[order]
    # boundaries
    b = np.flatnonzero(np.diff(xs)) + 1
    starts = np.concatenate(([0], b))
    ends = np.concatenate((b, [len(xs)]))
    total = 0.0
    for s,e in zip(starts, ends):
        cnt = np.bincount(ys[s:e])
        total += (e-s) * H(cnt)
    return total / len(y), len(starts)

def uniq_h(vals):
    u, c = np.unique(vals, return_counts=True)
    return H(c), len(u), c, u

pos = d['pos']; chrom = d['chrom']; cls = d['cls']; nalt = d['nalt']
gtq = d['gtq']; gtt = d['gtt']; qqq = d['qqq']; qqt = d['qqt']
bi = d['bi']; bd = d['bd']; bk = d['bk']; bvt = d['bvt']; blt = d['blt']
reg = d['reg']; fmt = d['fmt']; bsdelta = d['bsdelta']
rlen = d['rlen']; alen = d['alen']; snpref = d['snpref']; snpalt = d['snpalt']

# ---- QQ ----
print("== QQ ==")
print("qqq: dot", int((qqq==-1).sum()), "noncanon", int((qqq==-2).sum()), "canon", int((qqq>=0).sum()),
      "min", int(qqq[qqq>=0].min()), "max", int(qqq[qqq>=0].max()))
print("qqt: dot", int((qqt==-1).sum()), "noncanon", int((qqt==-2).sum()), "canon", int((qqt>=0).sum()),
      "min", int(qqt[qqt>=0].min()) if (qqt>=0).any() else -1, "max", int(qqt[qqt>=0].max()) if (qqt>=0).any() else -1)
for name, arr in [('qqq', qqq), ('qqt', qqt)]:
    m = arr >= 0
    c = arr[m]
    h, nu, cnts, u = uniq_h(c)
    print(f"  {name} canon: H(cents)={h:.4f} distinct={nu} top={sorted(zip(cnts,u), reverse=True)[:8]}")
    hi = c >> 6; lo = c & 63
    print(f"    H(hi)={uniq_h(hi)[0]:.4f} H(lo)={uniq_h(lo)[0]:.4f} H(lo|hi)={Hcond(lo, hi)[0]:.4f} H(hi,lo)={h:.4f}")
# combined both samples in stream order? VCF3 encodes sample0 then sample1 per record.
qq = np.where(qqt >= 0, qqt, qqq)  # rough: non-dot per record
m = (qq >= 0)
print("records with QQ canon (either):", int(m.sum()), "H(cents)=", f"{uniq_h(qq[m])[0]:.4f}")
# contexts on qqq canonical
m = qqq >= 0
c = qqq[m]
hi = c >> 6; lo = c & 63
reg_m = reg[m]; gt_m = gtq[m]; bi_m = bi[m]; bvt_m = bvt[m]; blt_m = blt[m]; cls_m = cls[m]
# prev hi/cents within full record stream (approx: previous record's qqq)
prev_c = np.concatenate(([-1], qqq[:-1]))
prev2_c = np.concatenate(([-1,-1], qqq[:-2]))
for label, ctx in [
    ('gt', gt_m), ('bi', bi_m), ('reg', reg_m), ('bvt', bvt_m), ('blt', blt_m), ('cls', cls_m),
    ('gt*bi', gt_m.astype(np.int64)*10 + bi_m),
    ('gt*bi*reg', (gt_m.astype(np.int64)*10 + bi_m)*256 + reg_m),
    ('gt*bi*reg%16', (gt_m.astype(np.int64)*10 + bi_m)*16 + (reg_m & 15)),
    ('reg%16', reg_m & 15),
    ('fmt', fmt[m]),
]:
    h, nc = Hcond(hi, ctx)
    h2, _ = Hcond(c, ctx)
    print(f"  H(hi|{label})={h:.4f} H(cents|{label})={h2:.4f} nctx={nc}")
# prev qq context
prevhi = np.concatenate(([-1], hi[:-1]))
print(f"  H(hi|prev_hi)={Hcond(hi, prevhi)[0]:.4f}")
# position delta
delta = np.diff(pos, prepend=pos[0])
# compute zigzag bit length per record; reset on chrom change
same_chrom = np.concatenate(([False], chrom[1:] == chrom[:-1]))
delta = np.where(same_chrom, delta, 0)
u = np.where(delta >= 0, delta*2, -delta*2 - 1)
bl = np.array([int(x).bit_length() for x in u], dtype=np.int32)
blm = bl[m]
print(f"  H(hi|pos_bucket)={Hcond(hi, blm)[0]:.4f}")
# prev qq cents bucket: previous hi
prev_hi_m = prevhi
print(f"  H(hi|gt*bi*reg%16,prev_hi)={Hcond(hi, ((gt_m.astype(np.int64)*10+bi_m)*16+(reg_m&15))*256 + (prev_hi_m+1))[0]:.4f}")

# ---- POS ----
print("== POS ==")
print("delta top:", Counter(delta.tolist()).most_common(15))
print("H(delta)=", f"{uniq_h(delta)[0]:.4f}", "distinct=", len(np.unique(delta)))
print("bitlen top:", Counter(bl.tolist()).most_common(15))
print("H(bitlen)=", f"{uniq_h(bl)[0]:.4f}")
# VCF3 bucket: for chrom change prev_pos reset? In codec, on chrom change prev_pos=0 then delta=pos-0? Let's check: enc_record resets prev_pos=0 when chrom changes BEFORE computing delta -> delta=pos. Wait in code it sets m.prev_pos=0 inside CHROM branch then computes delta = pos - m.prev_pos. Yes.
prev_pos_arr = np.empty(N, dtype=np.int64); pp = 0; pc = -1
deltas = np.empty(N, dtype=np.int32); buckets = np.empty(N, dtype=np.int32)
for i in range(N):
    ci = chrom[i]
    if ci != pc:
        pp = 0; pc = ci
    dd = int(pos[i]) - pp
    pp = int(pos[i])
    deltas[i] = dd
    uu = dd*2 if dd >= 0 else -dd*2 - 1
    buckets[i] = uu.bit_length()
print("VCF3 delta top:", Counter(deltas.tolist()).most_common(15))
print("VCF3 bucket top:", Counter(buckets.tolist()).most_common(20))
print("H(VCF3 delta)=", f"{uniq_h(deltas)[0]:.4f}", "H(bucket)=", f"{uniq_h(buckets)[0]:.4f}")
# VCF3 context: prev_bucket min 7, avg of last 4 buckets min 15, prev_conf (region contains CONF)
# approximate cur_conf from reg id: need reg string; we didn't store mapping; use bd? skip prev_conf -> use 0
pb = np.empty(N, dtype=np.int32); pb[0] = 0; pb[1:] = buckets[:-1]
hist = np.zeros((N, 4), dtype=np.int32)
# compute avg of last 4 buckets (before current)
avg4 = np.zeros(N, dtype=np.int32)
for i in range(N):
    if i == 0:
        avg4[i] = 0
    else:
        avg4[i] = min((int(pb[i]) + (int(pb[i-1]) if i>=2 else 0) + (int(pb[i-2]) if i>=3 else 0) + (int(pb[i-3]) if i>=4 else 0)) // min(i,4), 15)
ctx_v3 = (np.minimum(pb, 7).astype(np.int64) * 16 + avg4) * 2
print(f"H(bucket|vcf3ctx(no conf))={Hcond(buckets, ctx_v3)[0]:.4f}")
# try richer contexts
prev2b = np.concatenate(([0,0], buckets[:-2]))
prev3b = np.concatenate(([0,0,0], buckets[:-3]))
ctx_b2 = (np.minimum(pb, 7).astype(np.int64)*8 + np.minimum(prev2b, 7))*16 + avg4
print(f"H(bucket|pb,prev2b,avg4)={Hcond(buckets, ctx_b2)[0]:.4f}")
# exact small delta model: map delta in [-?..?]
small = np.where((deltas >= 0) & (deltas < 60), deltas, 60)
print(f"H(small delta capped60)={uniq_h(small)[0]:.4f}")
ctx_small = np.minimum(pb, 15).astype(np.int64)
print(f"H(small|prev_bucket)={Hcond(small, ctx_small)[0]:.4f}")
# per-position bit model: extra bits distribution given bucket and bit index
# compute exact entropy of extra bits per (bucket, i) vs uniform
tot_extra = 0.0; cnt_extra = 0
for b in range(2, 32):
    mask = buckets == b
    n = int(mask.sum())
    if n == 0: continue
    uu = np.where(deltas[mask] >= 0, deltas[mask].astype(np.int64)*2, -deltas[mask].astype(np.int64)*2 - 1)
    extra = uu - (1 << (b-1))
    eb = b - 1
    for i in range(eb):
        bits = (extra >> (eb-1-i)) & 1
        p1 = bits.mean()
        if 0 < p1 < 1:
            h = -(p1*math.log2(p1)+(1-p1)*math.log2(1-p1))
        else:
            h = 0.0
        tot_extra += n * h
        cnt_extra += n
print(f"extra bits static H total per rec={tot_extra/N:.4f} bits ({tot_extra/8:.0f} bytes), n extra bits/rec={cnt_extra/N:.3f}")
# what if bucket tree had 256 contexts with limit etc; approximate ideal H(bucket|ctx) + extra

# ---- GT ----
print("== GT ==")
print("gtq top:", Counter(gtq.tolist()).most_common(10))
print("gtt top:", Counter(gtt.tolist()).most_common(10))
print("H(gtq)=", f"{uniq_h(gtq)[0]:.4f}", "H(gtq|prev_gtq)=", f"{Hcond(gtq, np.concatenate(([0],gtq[:-1])))[0]:.4f}")
print("H(gtq|reg)=", f"{Hcond(gtq, reg)[0]:.4f}", "H(gtq|bi)=", f"{Hcond(gtq, bi)[0]:.4f}", "H(gtq|bvt)=", f"{Hcond(gtq,bvt)[0]:.4f}", "H(gtq|blt)=", f"{Hcond(gtq,blt)[0]:.4f}")
print("H(gtq|cls)=", f"{Hcond(gtq, cls)[0]:.4f}", "H(gtq|posbucket)=", f"{Hcond(gtq, buckets)[0]:.4f}")
# ---- BI / BVT / BLT / BD / BK ----
print("== derived/other ==")
for name, arr in [('bi',bi),('bvt',bvt),('blt',blt),('bd',bd),('bk',bk),('fmt',fmt)]:
    h, nu, cnts, u = uniq_h(arr)
    print(f"{name}: H={h:.4f} distinct={nu} top={sorted(zip(cnts,u), reverse=True)[:6]}")
print("H(bi|gtq,cls)=", f"{Hcond(bi, gtq.astype(np.int64)*2+cls)[0]:.4f}")
print("H(bvt|cls)=", f"{Hcond(bvt, cls)[0]:.4f}", "H(blt|gtq)=", f"{Hcond(blt, gtq)[0]:.4f}")
print("H(bd|bk)=", f"{Hcond(bd, bk)[0]:.4f}", "H(bd|gtq,bk)=", f"{Hcond(bd, gtq.astype(np.int64)*8+bk)[0]:.4f}")
print("H(bk|gtq)=", f"{Hcond(bk, gtq)[0]:.4f}", "H(bk|bvt)=", f"{Hcond(bk, bvt)[0]:.4f}")
print("H(fmt|prev_fmt)=", f"{Hcond(fmt, np.concatenate(([0],fmt[:-1])))[0]:.4f}", "H(fmt)=", f"{uniq_h(fmt)[0]:.4f}")

# ---- REGIONS ----
print("== REGIONS ==")
h, nu, cnts, u = uniq_h(reg)
print(f"reg: H={h:.4f} distinct={nu} top={sorted(zip(cnts,u), reverse=True)[:8]}")
prev_reg = np.concatenate(([0], reg[:-1]))
print(f"H(reg|prev_reg)={Hcond(reg, prev_reg)[0]:.4f}")
print(f"H(reg|prev_reg,cls)={Hcond(reg, prev_reg.astype(np.int64)*2+cls)[0]:.4f}")
print(f"H(reg|prev_reg,cls,bucket15)={Hcond(reg, (prev_reg.astype(np.int64)*2+cls)*16+np.minimum(buckets,15))[0]:.4f}")
print(f"reg change rate={(reg != prev_reg).mean():.4f} nchanges={int((reg!=prev_reg).sum())}")
# ---- CLS ----
print("== CLS ==")
print(f"H(cls)={uniq_h(cls)[0]:.4f}")
for k in [1,2,3,4,6]:
    ctx = np.zeros(N, dtype=np.int64)
    for j in range(1, k+1):
        ctx = ctx*2 + np.concatenate((np.zeros(j, dtype=np.uint8), cls[:-j]))
    print(f"H(cls|prev{k}cls)={Hcond(cls, ctx)[0]:.4f}")
print(f"H(cls|bucket)={Hcond(cls, buckets)[0]:.4f} H(cls|prev2cls,bucket7)={Hcond(cls, (np.concatenate(([0,0],cls[:-2]))*2+np.concatenate(([0],cls[:-1])))*8+np.minimum(buckets,7))[0]:.4f}")

# ---- SNP bases ----
print("== SNP ==")
m = cls == 0
rc = snpref[m]; ac = snpalt[m]
print("n_snp", int(m.sum()), "H(ref)=", f"{uniq_h(rc)[0]:.4f}", "H(alt|ref)=", f"{Hcond(ac, rc)[0]:.4f}")
prev_rc = np.concatenate(([4], snpref[:-1]))[m]
prev_ac = np.concatenate(([4], snpalt[:-1]))[m]
print("H(ref|prev_ref)=", f"{Hcond(rc, prev_rc)[0]:.4f}")
print("H(alt|ref,prev_ref)=", f"{Hcond(ac, rc.astype(np.int64)*8+prev_rc)[0]:.4f}")
print("H(alt|ref,prev_alt)=", f"{Hcond(ac, rc.astype(np.int64)*8+prev_ac)[0]:.4f}")
print("H(alt|ref,prev_cls)=", f"{Hcond(ac, rc.astype(np.int64)*2+np.concatenate(([0],cls[:-1]))[m])[0]:.4f}")
# ---- Indels length/pair ----
print("== INDEL ==")
mi = cls == 1
print("n_indel", int(mi.sum()), "nalt dist", Counter(nalt[mi].tolist()).most_common(5))
print("rlen top", Counter(rlen[mi].tolist()).most_common(12))
print("alen top", Counter(alen[mi].tolist()).most_common(12))
