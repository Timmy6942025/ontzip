#!/usr/bin/env python3
"""Simulate REGIONS/GT/BD/BK/FMT_PAT context variants on first N records."""
import gzip, math, sys
VCF = "corpora/wave2/giab_hg001_happy.vcf.gz"
N = int(sys.argv[1]) if len(sys.argv) > 1 else 1000000

def gt_class(gt):
    if gt == ".": return 0
    sep = "/" if "/" in gt else ("|" if "|" in gt else None)
    if sep is None: return 6
    x, y = gt.split(sep, 1)
    if x == "." and y == ".": return 0
    if x == "." or y == ".": return 1
    if x == y: return 5 if x == "0" else 2
    if x == "0" or y == "0": return 3
    return 4
def bd_class(v): return {".":0,"TP":1,"UNK":2,"FP":3,"FN":4}.get(v,5)
def bk_class(v): return {".":0,"gm":1,"lm":2,"am":3}.get(v,4)
def bi_class(v):
    m = {".":0,"ti":1,"tv":2,"d1_5":3,"i1_5":4,"d6_15":5,"i6_15":6,"d16_plus":7,"i16_plus":8}
    return m.get(v, 9)
def alt_class(ref, alt):
    if len(ref) == 1 and len(alt) == 1 and "," not in alt:
        return 0 if (ref, alt) in (("A","G"),("G","A"),("C","T"),("T","C")) else 1
    if "," in alt: return 8
    d = len(ref) - len(alt)
    if d > 0: return 2 if d <= 5 else (3 if d <= 15 else 4)
    if d < 0: return 5 if -d <= 5 else (6 if -d <= 15 else 7)
    return 9

rows = []
regions_id = {}
prev_reg = 0; prev2_reg = 0; prev_bi = 0; prev_gt = 0; prev_bd = 0; prev_bk = 0
prev_fmt = 0; prev2_fmt = 0; prev3_fmt = 0
prev_pos = 0; prev_chrom = None; prevb = 0; hist = [0]*4; hist_n = 0
with gzip.open(VCF, "rt") as f:
    n = 0
    for line in f:
        if line.startswith("#"): continue
        p = line.rstrip("\n").split("\t")
        chrom = p[0]; pos = int(p[1])
        if chrom != prev_chrom:
            prev_chrom = chrom; prev_pos = 0; prevb = 0; hist = [0]*4; hist_n = 0
        d = pos - prev_pos; prev_pos = pos
        u = (d << 1) if d >= 0 else ((-d << 1) - 1)
        pb = u.bit_length()
        avg4 = sum(hist) // max(hist_n, 1)
        ref = p[3]; alt = p[4]
        nalt = alt.count(",") + 1
        is_snp = 1 if (len(ref) == 1 and len(alt) == 1 and "," not in alt) else 0
        info = dict(kv.split("=", 1) for kv in p[7].split(";") if "=" in kv)
        reg = info.get("Regions", "")
        if reg not in regions_id: regions_id[reg] = len(regions_id)
        rid = regions_id[reg]
        conf = 1 if "CONF" in reg else 0
        keys = p[8].split(":")
        v0 = dict(zip(keys, p[9].split(":")))
        v1 = dict(zip(keys, p[10].split(":")))
        fmt = p[8]
        gt = gt_class(v0.get("GT", ".")); bd = bd_class(v0.get("BD", ".")); bk = bk_class(v0.get("BK", ".")); bi = bi_class(v0.get("BI", "."))
        ac = alt_class(ref, alt)
        rows.append((rid, is_snp, min(pb, 15), conf, prev_reg, prev2_reg, gt, bd, bk, bi, prev_bi, prev_gt, prev_bd, prev_bk,
                     fmt, prev_fmt, prev2_fmt, prev3_fmt, ac, min(nalt, 3), min(avg4, 15)))
        prev2_reg = prev_reg; prev_reg = rid
        prev_bi = bi; prev_gt = gt; prev_bd = bd; prev_bk = bk
        prev3_fmt = prev2_fmt; prev2_fmt = prev_fmt; prev_fmt = fmt
        prevb = pb; hist = hist[1:] + [pb]; hist_n = min(hist_n + 1, 4)
        n += 1
        if n >= N: break
print("records", n, "regions", len(regions_id))

def tree_cost(nbits, ctxfn, symfn, rows):
    counts = {}; bits = 0.0
    for r in rows:
        ctx = ctxfn(r); sym = symfn(r)
        mm = 1
        for i in range(nbits - 1, -1, -1):
            bit = (sym >> i) & 1
            key = (ctx << (nbits + 1)) | mm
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
    return bits / len(rows)

print("--- REGIONS (8-bit tree) ---")
base = lambda r: ((r[4] & 15) * 2 + r[1]) * 16 + r[2]
print(f"base (prev,is_snp,pb)            : {tree_cost(8, base, lambda r: r[0], rows):.4f}")
print(f"+prev2_reg                       : {tree_cost(8, lambda r: base(r)*128 + (r[5] & 127), lambda r: r[0], rows):.4f}")
print(f"+conf                            : {tree_cost(8, lambda r: base(r)*2 + r[3], lambda r: r[0], rows):.4f}")
print(f"+prev_bi                         : {tree_cost(8, lambda r: base(r)*10 + r[10], lambda r: r[0], rows):.4f}")
print(f"+prev_gt                         : {tree_cost(8, lambda r: base(r)*7 + r[11], lambda r: r[0], rows):.4f}")
print(f"+alt_cls                         : {tree_cost(8, lambda r: base(r)*10 + r[18], lambda r: r[0], rows):.4f}")
print(f"+avg4                            : {tree_cost(8, lambda r: base(r)*16 + r[20], lambda r: r[0], rows):.4f}")
print("--- GT (5-bit tree) ---")
gbase = lambda r: ((r[11] * 8 + r[12]) * 20 + r[18] * 2 + r[3])
print(f"base (prev,prev2,alt_cls,conf)   : {tree_cost(5, gbase, lambda r: r[6], rows):.4f}")
print(f"+prev_bi                         : {tree_cost(5, lambda r: gbase(r)*10 + r[10], lambda r: r[6], rows):.4f}")
print(f"+nalt                            : {tree_cost(5, lambda r: gbase(r)*4 + r[19], lambda r: r[6], rows):.4f}")
print(f"+prev_bd                         : {tree_cost(5, lambda r: gbase(r)*6 + r[12], lambda r: r[6], rows):.4f}")
print(f"+is_snp                          : {tree_cost(5, lambda r: gbase(r)*2 + r[1], lambda r: r[6], rows):.4f}")
print("--- BD (3-bit tree) ---")
bbase = lambda r: ((r[6] * 8 + r[8]) * 6 + r[12])
print(f"base (gt,bk,prev_bd)             : {tree_cost(3, bbase, lambda r: r[7], rows):.4f}")
print(f"+prev2_bd                        : {tree_cost(3, lambda r: bbase(r)*6 + r[12], lambda r: r[7], rows):.4f}")
print(f"+bi                              : {tree_cost(3, lambda r: bbase(r)*10 + r[9], lambda r: r[7], rows):.4f}")
print("--- BK (3-bit tree) ---")
kbase = lambda r: (r[6] * 5 + r[13])
print(f"base (gt,prev_bk)                : {tree_cost(3, kbase, lambda r: r[8], rows):.4f}")
print(f"+prev2_bk                        : {tree_cost(3, lambda r: kbase(r)*5 + r[13], lambda r: r[8], rows):.4f}")
print(f"+bi                              : {tree_cost(3, lambda r: kbase(r)*10 + r[9], lambda r: r[8], rows):.4f}")
print("--- FMT_PAT (3-bit tree) ---")
fbase = lambda r: r[3] * 64 + (r[15] & 7) * 8 + (r[16] & 7)
print(f"base (conf,prev,prev2)           : {tree_cost(3, fbase, lambda r: r[14], rows):.4f}")
print(f"+prev3                           : {tree_cost(3, lambda r: fbase(r)*8 + (r[17] & 7), lambda r: r[14], rows):.4f}")
print(f"+bi                              : {tree_cost(3, lambda r: fbase(r)*10 + r[9], lambda r: r[14], rows):.4f}")
print(f"+gt                              : {tree_cost(3, lambda r: fbase(r)*7 + r[6], lambda r: r[14], rows):.4f}")
