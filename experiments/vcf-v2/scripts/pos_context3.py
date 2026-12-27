#!/usr/bin/env python3
"""POS delta: extra-bit prefix contexts and finer density contexts."""
import collections, gzip, math, sys
VCF = "corpora/wave2/giab_hg001_happy.vcf.gz"
N = int(sys.argv[1]) if len(sys.argv) > 1 else 1000000

def zigzag(d):
    return (d << 1) if d >= 0 else ((-d << 1) - 1)

rows = []
prev_pos = 0; prev_chrom = None
prevb = 0; prev_conf = 0
hist = [0]*8; hist_n = 0
with gzip.open(VCF, "rt") as f:
    n = 0
    for line in f:
        if line.startswith("#"): continue
        p = line.rstrip("\n").split("\t")
        chrom = p[0]; pos = int(p[1])
        if chrom != prev_chrom:
            prev_pos = 0; prev_chrom = chrom; prevb = 0; prev_conf = 0; hist = [0]*8; hist_n = 0
        d = pos - prev_pos; prev_pos = pos
        u = zigzag(d); b = u.bit_length()
        conf = 1 if "CONF" in p[7] else 0
        avg4 = sum(hist[-4:]) // max(min(hist_n, 4), 1)
        avg8 = sum(hist) // max(hist_n, 1)
        rows.append((u, b, prevb, prev_conf, avg4, avg8))
        prevb = b; prev_conf = conf
        hist = hist[1:] + [b]; hist_n += 1
        n += 1
        if n >= N: break
print("records", n)

def eval_pos(name, ctxfn, extra_mode="base"):
    counts = {}
    ec = {}
    bits = 0.0
    for (u, b, pb, pconf, avg4, avg8) in rows:
        ctx = ctxfn(pb, pconf, avg4, avg8)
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
            prefix = 0
            for j in range(eb):
                bit = (extra >> (eb - 1 - j)) & 1
                if extra_mode == "base":
                    ectx = (min(b, 31), j)
                elif extra_mode == "prefix2":
                    ectx = (min(b, 31), j, prefix & 3)
                elif extra_mode == "prefix3":
                    ectx = (min(b, 31), j, prefix & 7)
                elif extra_mode == "prefix4":
                    ectx = (min(b, 31), j, prefix & 15)
                elif extra_mode == "tree8":
                    ectx = (min(b, 31), prefix) if b <= 9 else (min(b, 31), j, prefix & 3)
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
                prefix = (prefix << 1) | bit
    print(f"{name:52s}: {bits/len(rows):.4f} bits/record")

base_ctx = lambda pb,pconf,avg4,avg8: (min(pb,7)*16+min(avg4,15))*2+pconf
eval_pos("base (prevb,avg4,conf) extra base", base_ctx, "base")
eval_pos("base extra prefix2", base_ctx, "prefix2")
eval_pos("base extra prefix3", base_ctx, "prefix3")
eval_pos("base extra prefix4", base_ctx, "prefix4")
eval_pos("base extra tree8", base_ctx, "tree8")
eval_pos("(prevb,avg8,conf) extra base", lambda pb,pconf,avg4,avg8: (min(pb,7)*16+min(avg8,15))*2+pconf, "base")
eval_pos("(prevb,avg4,avg8,conf) extra base", lambda pb,pconf,avg4,avg8: ((min(pb,7)*16+min(avg4,15))*16+min(avg8,15))*2+pconf, "base")
eval_pos("(prevb,avg4,conf) extra tree8", base_ctx, "tree8")
