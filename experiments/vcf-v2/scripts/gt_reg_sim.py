#!/usr/bin/env python3
"""Simulate GT and REGIONS context options on first N records (VCF2 cross-sample aware)."""
import collections, gzip, math, sys
VCF = "corpora/wave2/giab_hg001_happy.vcf.gz"
N = int(sys.argv[1]) if len(sys.argv) > 1 else 500000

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
def bi_class(v): return {".":0,"ti":1,"tv":2,"d1_5":3,"i1_5":4,"d6_15":5,"i6_15":6,"d16_plus":7,"i16_plus":8}.get(v,9)

gt_rows = []   # (sample, gt_str, prev_cls, prev2_cls, is_snp, bi_cls, n_alts, conf, reg_id)
reg_rows = []  # (reg_id, prev_rid, prev2_rid, is_snp, conf, chrom_id, pos_bucket, prev_conf)
gt_ids = {}
reg_ids = {}
chrom_ids = {}
prev_gt = [0, 0]; prev2_gt = [0, 0]
prev_rid = 0; prev2_rid = 0; prev_conf = 0; prev_pos = 0; prev_chrom = None; prev_pb = 0
with gzip.open(VCF, "rt") as f:
    n = 0
    for line in f:
        if line.startswith("#"): continue
        p = line.rstrip("\n").split("\t")
        chrom = p[0]; pos = int(p[1])
        if chrom != prev_chrom:
            prev_pos = 0; prev_chrom = chrom; prev_rid = 0; prev2_rid = 0; prev_conf = 0; prev_pb = 0
            prev_gt = [0, 0]; prev2_gt = [0, 0]
        d = pos - prev_pos; prev_pos = pos
        u = (d << 1) if d >= 0 else ((-d << 1) - 1)
        pb = u.bit_length()
        if chrom not in chrom_ids: chrom_ids[chrom] = len(chrom_ids)
        cid = chrom_ids[chrom]
        ref = p[3]; alt = p[4]
        alts = alt.split(",")
        is_snp = 1 if (len(ref) == 1 and len(alt) == 1 and "," not in alt) else 0
        info = p[7]
        conf = 1 if "CONF" in info else 0
        reg = ""
        for kv in info.split(";"):
            if kv.startswith("Regions="):
                reg = kv[8:]; break
        if reg not in reg_ids: reg_ids[reg] = len(reg_ids)
        rid = reg_ids[reg]
        reg_rows.append((rid, prev_rid, prev2_rid, is_snp, conf, cid, pb, prev_conf))
        keys = p[8].split(":")
        v0 = dict(zip(keys, p[9].split(":")))
        v1 = dict(zip(keys, p[10].split(":")))
        g0 = v0.get("GT", "."); g1 = v1.get("GT", ".")
        bi0 = bi_class(v0.get("BI", ".")); bi1 = bi_class(v1.get("BI", "."))
        # REF/ALT-derived class (available before GT decode)
        def alt_class(ref, alts):
            if len(ref) == 1 and len(alts) == 1 and len(alts[0]) == 1:
                return 1 if (ref, alts[0]) in (("A","G"),("G","A"),("C","T"),("T","C")) else 2
            d = len(ref) - len(alts[0])
            if d > 0: return 3 if d <= 5 else (5 if d <= 15 else 7)
            if d < 0:
                dd = -d
                return 4 if dd <= 5 else (6 if dd <= 15 else 8)
            return 9
        ac = alt_class(ref, alts)
        if g0 not in gt_ids: gt_ids[g0] = len(gt_ids)
        if g1 not in gt_ids: gt_ids[g1] = len(gt_ids)
        # sample 0 always encoded
        gt_rows.append((0, gt_ids[g0], prev_gt[0], prev2_gt[0], is_snp, bi0, len(alts), conf, rid, ac))
        prev2_gt[0] = prev_gt[0]; prev_gt[0] = gt_class(g0)
        # sample 1: encoded if sample 0 GT is "." or diff
        if g0 == "." or g0 != g1:
            gt_rows.append((1, gt_ids[g1], prev_gt[1], prev2_gt[1], is_snp, bi1, len(alts), conf, rid, ac))
            prev2_gt[1] = prev_gt[1]; prev_gt[1] = gt_class(g1)
        prev2_rid = prev_rid; prev_rid = rid; prev_conf = conf; prev_pb = pb
        n += 1
        if n >= N: break
print("records", n, "gt rows", len(gt_rows), "gt distinct", len(gt_ids), "regions", len(reg_ids))

def eval_tree(name, rows, nbits, ctxfn, symfn):
    counts = {}
    bits = 0.0
    for r in rows:
        ctx = ctxfn(r); sym = symfn(r)
        mm = 1
        for i in range(nbits - 1, -1, -1):
            bit = (sym >> i) & 1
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
    print(f"{name:52s}: {bits/len(rows):.4f} bits/value")

# GT: r = (sample, gt_id, prev_cls, prev2_cls, is_snp, bi_cls, n_alts, conf, rid)
eval_tree("GT VCF1 (prev_cls,prev2_cls)", gt_rows, 5, lambda r: r[2]*8+r[3], lambda r: r[1])
eval_tree("GT (prev_cls,prev2_cls,is_snp)", gt_rows, 5, lambda r: (r[2]*8+r[3])*2+r[4], lambda r: r[1])
eval_tree("GT (prev_cls,prev2_cls,bi)", gt_rows, 5, lambda r: (r[2]*8+r[3])*10+r[5], lambda r: r[1])
eval_tree("GT (prev_cls,prev2_cls,conf)", gt_rows, 5, lambda r: (r[2]*8+r[3])*2+r[7], lambda r: r[1])
eval_tree("GT (prev_cls,prev2_cls,is_snp,conf)", gt_rows, 5, lambda r: ((r[2]*8+r[3])*2+r[4])*2+r[7], lambda r: r[1])
eval_tree("GT (prev_cls,prev2_cls,bi,is_snp)", gt_rows, 5, lambda r: ((r[2]*8+r[3])*10+r[5])*2+r[4], lambda r: r[1])
eval_tree("GT (prev_cls,prev2_cls,nalt)", gt_rows, 5, lambda r: (r[2]*8+r[3])*4+min(r[6],3), lambda r: r[1])
eval_tree("GT (prev_cls,prev2_cls,sample)", gt_rows, 5, lambda r: (r[2]*8+r[3])*2+r[0], lambda r: r[1])
eval_tree("GT (prev_cls,prev2_cls,is_snp,sample)", gt_rows, 5, lambda r: ((r[2]*8+r[3])*2+r[4])*2+r[0], lambda r: r[1])
eval_tree("GT (prev_cls,prev2_cls,alt_cls)", gt_rows, 5, lambda r: (r[2]*8+r[3])*10+r[9], lambda r: r[1])
eval_tree("GT (prev_cls,prev2_cls,alt_cls,is_snp)", gt_rows, 5, lambda r: ((r[2]*8+r[3])*10+r[9])*2+r[4], lambda r: r[1])
eval_tree("GT (prev_cls,prev2_cls,alt_cls,conf)", gt_rows, 5, lambda r: ((r[2]*8+r[3])*10+r[9])*2+r[7], lambda r: r[1])
eval_tree("GT (prev_cls,prev2_cls,alt_cls,nalt)", gt_rows, 5, lambda r: ((r[2]*8+r[3])*10+r[9])*4+min(r[6],3), lambda r: r[1])
eval_tree("REG (prev_rid,is_snp,pb)", reg_rows, 8, lambda r: (r[1]*2+r[3])*16+min(r[6],15), lambda r: r[0])
eval_tree("REG (prev_rid,is_snp,prev2_rid)", reg_rows, 8, lambda r: (r[1]*2+r[3])*128+r[2], lambda r: r[0])
eval_tree("REG (prev_rid,is_snp,chrom)", reg_rows, 8, lambda r: (r[1]*2+r[3])*32+r[5], lambda r: r[0])
eval_tree("REG (prev_rid,is_snp,prev_conf)", reg_rows, 8, lambda r: (r[1]*2+r[3])*2+r[7], lambda r: r[0])

# REGIONS: r = (rid, prev_rid, prev2_rid, is_snp, conf, cid, pb, prev_conf)
eval_tree("REG VCF1 (prev_rid)", reg_rows, 8, lambda r: r[1], lambda r: r[0])
eval_tree("REG (prev_rid,prev2_rid)", reg_rows, 8, lambda r: r[1]*256+r[2], lambda r: r[0])
eval_tree("REG (prev_rid,is_snp)", reg_rows, 8, lambda r: r[1]*2+r[3], lambda r: r[0])
eval_tree("REG (prev_rid,prev_conf)", reg_rows, 8, lambda r: r[1]*2+r[7], lambda r: r[0])
eval_tree("REG (prev_rid,prev2_rid,is_snp)", reg_rows, 8, lambda r: (r[1]*256+r[2])*2+r[3], lambda r: r[0])
eval_tree("REG (prev_rid,chrom)", reg_rows, 8, lambda r: r[1]*32+r[5], lambda r: r[0])
eval_tree("REG (prev_rid,pb)", reg_rows, 8, lambda r: r[1]*16+min(r[6],15), lambda r: r[0])
