#!/usr/bin/env python3
"""POS delta: extra causal contexts (prev_snp, prev_alt_cls, chrom, weighted avg)."""
import collections, gzip, math, sys
VCF = "corpora/wave2/giab_hg001_happy.vcf.gz"
N = int(sys.argv[1]) if len(sys.argv) > 1 else 1000000
def zigzag(d): return (d << 1) if d >= 0 else ((-d << 1) - 1)
rows = []
prev_pos = 0; prev_chrom = None; prevb = 0; prev_conf = 0; prev_snp = 0; prev_ac = 0
hist = [0]*8; hist_n = 0; chrom_ids = {}
with gzip.open(VCF, "rt") as f:
    n = 0
    for line in f:
        if line.startswith("#"): continue
        p = line.rstrip("\n").split("\t")
        chrom = p[0]; pos = int(p[1])
        if chrom != prev_chrom:
            prev_pos = 0; prev_chrom = chrom; prevb = 0; prev_conf = 0; prev_snp = 0; prev_ac = 0; hist = [0]*8; hist_n = 0
        if chrom not in chrom_ids: chrom_ids[chrom] = len(chrom_ids)
        cid = chrom_ids[chrom]
        d = pos - prev_pos; prev_pos = pos
        u = zigzag(d); b = u.bit_length()
        conf = 1 if "CONF" in p[7] else 0
        ref = p[3]; alts = p[4].split(",")
        is_snp = 1 if (len(ref) == 1 and len(alts) == 1 and len(alts[0]) == 1) else 0
        if is_snp:
            ac = 1 if (ref, alts[0]) in (("A","G"),("G","A"),("C","T"),("T","C")) else 2
        else:
            dd = len(ref) - len(alts[0])
            ac = 3 if dd > 0 else (4 if dd < 0 else 9)
        avg4 = sum(hist[-4:]) // max(min(hist_n, 4), 1)
        wavg = (hist[-1]*4 + hist[-2]*2 + hist[-3] + hist[-4]) // 8 if hist_n >= 4 else avg4
        rows.append((u, b, prevb, prev_conf, avg4, wavg, prev_snp, prev_ac, cid))
        prevb = b; prev_conf = conf; prev_snp = is_snp; prev_ac = ac
        hist = hist[1:] + [b]; hist_n += 1
        n += 1
        if n >= N: break
print("records", n)
def eval_pos(name, ctxfn):
    counts = {}; ec = {}; bits = 0.0
    for (u, b, pb, pconf, avg4, wavg, psnp, pac, cid) in rows:
        ctx = ctxfn(pb, pconf, avg4, wavg, psnp, pac, cid)
        mm = 1
        for i in range(6, -1, -1):
            bit = (b >> i) & 1
            key = (ctx, mm)
            c = counts.get(key, 0)
            n0 = c & 0xFFFF; n1 = c >> 16; n = n0 + n1
            p1 = ((2 * n1 + 1) * 16777216 // (2 * n + 2)) >> 12
            p0 = 4096 - p1
            if p0 < 1: p0 = 1
            elif p0 > 4095: p0 = 4095
            p = p0 if bit == 0 else 4096 - p0
            bits += -math.log2(p / 4096.0)
            if bit == 0: n0 += 1
            else: n1 += 1
            if n0 + n1 >= 1024:
                n0 = (n0 + 1) >> 1; n1 = (n1 + 1) >> 1
            counts[key] = n0 | (n1 << 16)
            mm = (mm << 1) | bit
        if b >= 2:
            eb = b - 1; extra = u - (1 << (b - 1))
            for j in range(eb):
                bit = (extra >> (eb - 1 - j)) & 1
                key = (min(b, 31), j)
                c = ec.get(key, 0)
                n0 = c & 0xFFFF; n1 = c >> 16; n = n0 + n1
                p1 = ((2 * n1 + 1) * 16777216 // (2 * n + 2)) >> 12
                p0 = 4096 - p1
                if p0 < 1: p0 = 1
                elif p0 > 4095: p0 = 4095
                p = p0 if bit == 0 else 4096 - p0
                bits += -math.log2(p / 4096.0)
                if bit == 0: n0 += 1
                else: n1 += 1
                if n0 + n1 >= 1024:
                    n0 = (n0 + 1) >> 1; n1 = (n1 + 1) >> 1
                ec[key] = n0 | (n1 << 16)
    print(f"{name:52s}: {bits/len(rows):.4f} bits/record")
base = lambda pb,pconf,avg4,wavg,psnp,pac,cid: (min(pb,7)*16+min(avg4,15))*2+pconf
eval_pos("base (prevb,avg4,conf)", base)
eval_pos("+prev_snp", lambda pb,pconf,avg4,wavg,psnp,pac,cid: base(pb,pconf,avg4,wavg,psnp,pac,cid)*2+psnp)
eval_pos("+prev_ac", lambda pb,pconf,avg4,wavg,psnp,pac,cid: base(pb,pconf,avg4,wavg,psnp,pac,cid)*10+pac)
eval_pos("+chrom", lambda pb,pconf,avg4,wavg,psnp,pac,cid: base(pb,pconf,avg4,wavg,psnp,pac,cid)*32+cid)
eval_pos("wavg instead of avg4", lambda pb,pconf,avg4,wavg,psnp,pac,cid: (min(pb,7)*16+min(wavg,15))*2+pconf)
eval_pos("(prevb,wavg,conf,prev_snp)", lambda pb,pconf,avg4,wavg,psnp,pac,cid: ((min(pb,7)*16+min(wavg,15))*2+pconf)*2+psnp)
eval_pos("(prevb,avg4,conf,prev_snp,prev_ac)", lambda pb,pconf,avg4,wavg,psnp,pac,cid: (base(pb,pconf,avg4,wavg,psnp,pac,cid)*2+psnp)*10+pac)
