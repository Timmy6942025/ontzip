#!/usr/bin/env python3
"""POS delta context simulation with causal (previous-record) contexts."""
import collections, gzip, math, sys
VCF = "corpora/wave2/giab_hg001_happy.vcf.gz"
N = int(sys.argv[1]) if len(sys.argv) > 1 else 1000000

def zigzag(d):
    return (d << 1) if d >= 0 else ((-d << 1) - 1)

rows = []
regions_id = {}
prev_pos = 0; prev_chrom = None
prevb = 0; prev2b = 0; prev_rid = 0; prev_conf = 0
hist = [0, 0, 0, 0]; hist_n = 0
with gzip.open(VCF, "rt") as f:
    n = 0
    for line in f:
        if line.startswith("#"): continue
        p = line.rstrip("\n").split("\t")
        chrom = p[0]; pos = int(p[1])
        if chrom != prev_chrom:
            prev_pos = 0; prev_chrom = chrom; prevb = 0; prev2b = 0; prev_rid = 0; prev_conf = 0
            hist = [0, 0, 0, 0]; hist_n = 0
        d = pos - prev_pos; prev_pos = pos
        u = zigzag(d); b = u.bit_length()
        info = p[7]
        conf = 1 if "CONF" in info else 0
        reg = ""
        for kv in info.split(";"):
            if kv.startswith("Regions="):
                reg = kv[8:]; break
        if reg not in regions_id: regions_id[reg] = len(regions_id)
        rid = regions_id[reg]
        avg = (sum(hist) // 4) if hist_n >= 4 else (sum(hist) // max(hist_n, 1))
        rows.append((u, b, prevb, prev2b, prev_rid, prev_conf, avg, rid, conf))
        prev2b = prevb; prevb = b; prev_rid = rid; prev_conf = conf
        hist = hist[1:] + [b]; hist_n += 1
        n += 1
        if n >= N: break
print("records", n, "regions", len(regions_id), "mean bucket", sum(r[1] for r in rows)/len(rows))

def eval_pos(name, ctxfn, extra_ctxfn=None):
    counts = {}
    ec = {}
    bits = 0.0
    for (u, b, pb, p2b, prid, pconf, avg, rid, conf) in rows:
        ctx = ctxfn(pb, p2b, prid, pconf, avg, rid, conf)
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
                ectx = extra_ctxfn(pb, p2b, prid, pconf, avg, rid, conf, b, j) if extra_ctxfn else (min(b, 31), j)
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

eval_pos("VCF1 (prevb)", lambda pb,p2b,prid,pconf,avg,rid,conf: min(pb,7))
eval_pos("(prevb,prev_conf)", lambda pb,p2b,prid,pconf,avg,rid,conf: min(pb,7)*2+pconf)
eval_pos("(prevb,prev_rid)", lambda pb,p2b,prid,pconf,avg,rid,conf: min(pb,7)*128+prid)
eval_pos("(prevb,avg4)", lambda pb,p2b,prid,pconf,avg,rid,conf: min(pb,7)*16+min(avg,15))
eval_pos("(prevb,prev2b,avg4)", lambda pb,p2b,prid,pconf,avg,rid,conf: (min(pb,7)*8+min(p2b,7))*16+min(avg,15))
eval_pos("(prevb,avg4) extra+(prevb,conf)", lambda pb,p2b,prid,pconf,avg,rid,conf: min(pb,7)*16+min(avg,15), lambda pb,p2b,prid,pconf,avg,rid,conf,b,j: (min(b,31),j,min(pb,7),pconf))
eval_pos("(prevb,avg4,conf)", lambda pb,p2b,prid,pconf,avg,rid,conf: (min(pb,7)*16+min(avg,15))*2+conf)
eval_pos("(prevb,avg8)", lambda pb,p2b,prid,pconf,avg,rid,conf: min(pb,7)*16+min(avg,15))
