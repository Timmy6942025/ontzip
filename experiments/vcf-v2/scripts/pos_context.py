#!/usr/bin/env python3
"""Adaptive-model simulation for POS delta context selection."""
import collections, gzip, math, sys
VCF = "corpora/wave2/giab_hg001_happy.vcf.gz"
N = int(sys.argv[1]) if len(sys.argv) > 1 else 1000000

def zigzag(d):
    return (d << 1) if d >= 0 else ((-d << 1) - 1)

rows = []
regions_id = {}
prev_pos = 0; prev_chrom = None
prevb = 0; prev2b = 0
with gzip.open(VCF, "rt") as f:
    n = 0
    for line in f:
        if line.startswith("#"): continue
        p = line.rstrip("\n").split("\t")
        chrom = p[0]; pos = int(p[1])
        if chrom != prev_chrom:
            prev_pos = 0; prev_chrom = chrom; prevb = 0; prev2b = 0
        d = pos - prev_pos; prev_pos = pos
        u = zigzag(d); b = u.bit_length()
        info = p[7]
        conf = 1 if "CONF" in info else 0
        # regions value
        reg = ""
        for kv in info.split(";"):
            if kv.startswith("Regions="):
                reg = kv[8:]; break
        if reg not in regions_id: regions_id[reg] = len(regions_id)
        rid = regions_id[reg]
        ref = p[3]; alt = p[4]
        snp = 1 if (len(ref) == 1 and len(alt) == 1 and "," not in alt) else 0
        rows.append((u, b, prevb, prev2b, rid, conf, snp))
        prev2b = prevb; prevb = b
        n += 1
        if n >= N: break
print("records", n, "regions", len(regions_id))

def eval_pos(name, ctxfn, extra_ctxfn=None):
    counts = {}
    ec = {}
    bits = 0.0
    for (u, b, pb, p2b, rid, conf, snp) in rows:
        ctx = ctxfn(pb, p2b, rid, conf, snp)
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
            eb = b - 1
            extra = u - (1 << (b - 1))
            for j in range(eb):
                bit = (extra >> (eb - 1 - j)) & 1
                ectx = extra_ctxfn(pb, p2b, rid, conf, snp, b, j) if extra_ctxfn else (min(b, 31), j)
                key = (ectx,)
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
    print(f"{name:50s}: {bits/len(rows):.4f} bits/record")

eval_pos("VCF1 (prevb)", lambda pb,p2b,rid,conf,snp: min(pb,7))
eval_pos("(prevb,prev2b)", lambda pb,p2b,rid,conf,snp: min(pb,7)*8+min(p2b,7))
eval_pos("(prevb,conf)", lambda pb,p2b,rid,conf,snp: min(pb,7)*2+conf)
eval_pos("(prevb,prev2b,conf)", lambda pb,p2b,rid,conf,snp: (min(pb,7)*8+min(p2b,7))*2+conf)
eval_pos("(prevb,region)", lambda pb,p2b,rid,conf,snp: min(pb,7)*128+rid)
eval_pos("(prevb,prev2b,region)", lambda pb,p2b,rid,conf,snp: (min(pb,7)*8+min(p2b,7))*128+rid)
eval_pos("(prevb,region) extra+(prevb,conf)", lambda pb,p2b,rid,conf,snp: min(pb,7)*128+rid, lambda pb,p2b,rid,conf,snp,b,j: (min(b,31),j,min(pb,7),conf))
eval_pos("(prevb,prev2b,conf) extra+(prevb,conf)", lambda pb,p2b,rid,conf,snp: (min(pb,7)*8+min(p2b,7))*2+conf, lambda pb,p2b,rid,conf,snp,b,j: (min(b,31),j,min(pb,7),conf))
eval_pos("(prevb,conf,snp)", lambda pb,p2b,rid,conf,snp: (min(pb,7)*2+conf)*2+snp)
eval_pos("(prevb,prev2b,conf,snp)", lambda pb,p2b,rid,conf,snp: ((min(pb,7)*8+min(p2b,7))*2+conf)*2+snp)
