#!/usr/bin/env python3
"""Simulate VCF2 QQ coding (after cross-sample) with context variants."""
import collections, gzip, math, sys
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
def bi_class(v): return {".":0,"ti":1,"tv":2,"d1_5":3,"i1_5":4,"d6_15":5,"i6_15":6,"d16_plus":7,"i16_plus":8}.get(v,9)
def qq_cents(v):
    if "." in v:
        ip, fp = v.split(".", 1)
        return int(ip) * 100 + int((fp + "00")[:2])
    return int(v) * 100

rows = []
regions_id = {}
with gzip.open(VCF, "rt") as f:
    n = 0
    for line in f:
        if line.startswith("#"): continue
        p = line.rstrip("\n").split("\t")
        keys = p[8].split(":")
        v0 = dict(zip(keys, p[9].split(":")))
        v1 = dict(zip(keys, p[10].split(":")))
        ref = p[3]; alt = p[4]
        is_snp = 1 if (len(ref) == 1 and len(alt) == 1 and "," not in alt) else 0
        info = dict(kv.split("=", 1) for kv in p[7].split(";") if "=" in kv)
        reg = info.get("Regions", "")
        if reg not in regions_id: regions_id[reg] = len(regions_id)
        rid = regions_id[reg]
        q0 = v0.get("QQ", "."); q1 = v1.get("QQ", ".")
        # sample 0: encode if non-dot
        if q0 != ".":
            rows.append((0, gt_class(v0.get("GT",".")), bd_class(v0.get("BD",".")), bk_class(v0.get("BK",".")),
                         bi_class(v0.get("BI",".")), is_snp, rid, qq_cents(q0)))
        # sample 1: encode if sample 0 QQ is dot (or diff, rare)
        if q1 != "." and q0 == ".":
            rows.append((1, gt_class(v1.get("GT",".")), bd_class(v1.get("BD",".")), bk_class(v1.get("BK",".")),
                         bi_class(v1.get("BI",".")), is_snp, rid, qq_cents(q1)))
        n += 1
        if n >= N: break
print("records", n, "encoded qq values", len(rows), "regions", len(regions_id))

def tree_cost(nbits, ctxfn, symfn):
    counts = {}
    bits = 0.0
    for r in rows:
        ctx = ctxfn(r)
        sym = symfn(r)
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
    return bits / len(rows)

# hi context variants (hi = cents >> 6, 8-bit tree)
def c_cur(r): return (r[1], r[2], r[3], r[4])
def c_reg(r): return (r[1], r[2], r[3], r[4], r[6])
def c_prevhi(r, prev):
    return (r[1], r[2], r[3], r[4], min(prev[r[0]] // 8, 15))
def c_reg_prevhi(r, prev):
    return (r[1], r[2], r[3], r[4], r[6], min(prev[r[0]] // 8, 15))
def c_gt_bi_reg(r): return (r[1], r[4], r[6])
def c_gt_bi(r): return (r[1], r[4])
def c_gt_bd_bk_bi_snp(r): return (r[1], r[2], r[3], r[4], r[5])
def c_hash(r, mask):
    h = (((((r[1]*6 + r[2])*5 + r[3])*10 + r[4])*128 + r[6])*2654435761) & 0xFFFFFFFF
    return h & mask

def eval_hi(name, ctxfn):
    prev = [0, 0]
    counts = {}
    bits = 0.0
    for r in rows:
        hi = r[7] >> 6
        ctx = ctxfn(r, prev)
        mm = 1
        for i in range(7, -1, -1):
            bit = (hi >> i) & 1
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
        prev[r[0]] = hi
    print(f"HI {name:40s}: {bits/len(rows):.4f} bits/value")

eval_hi("(gt,bd,bk,bi) [current]", lambda r,p: c_cur(r))
eval_hi("(gt,bd,bk,bi,reg)", lambda r,p: c_reg(r))
eval_hi("(gt,bd,bk,bi,prevhi_b8)", lambda r,p: c_prevhi(r,p))
eval_hi("(gt,bd,bk,bi,reg,prevhi_b8)", lambda r,p: c_reg_prevhi(r,p))
eval_hi("(gt,bi,reg)", lambda r,p: c_gt_bi_reg(r))
eval_hi("(gt,bi)", lambda r,p: c_gt_bi(r))
eval_hi("(gt,bd,bk,bi,snp)", lambda r,p: c_gt_bd_bk_bi_snp(r))
eval_hi("hash(gt,bd,bk,bi,reg) 4096", lambda r,p: c_hash(r, 4095))
eval_hi("hash(gt,bd,bk,bi,reg) 16384", lambda r,p: c_hash(r, 16383))

# lo bits (6 bits) with context variants
def eval_lo(name, ctxfn):
    counts = {}
    bits = 0.0
    for r in rows:
        cents = r[7]; hi = cents >> 6; lo = cents & 63
        for i in range(6):
            bit = (lo >> (5 - i)) & 1
            ctx = ctxfn(r, hi, i)
            key = (ctx,)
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
    print(f"LO {name:40s}: {bits/len(rows):.4f} bits/value")

eval_lo("VCF1 (hi&7,i)", lambda r,hi,i: ((hi & 7) * 6 + i))
eval_lo("(hi&7,i,gt)", lambda r,hi,i: ((hi & 7) * 6 + i) * 7 + r[1])
eval_lo("(hi&7,i,bi)", lambda r,hi,i: ((hi & 7) * 6 + i) * 10 + r[4])
eval_lo("(hi&7,i,gt,bi)", lambda r,hi,i: (((hi & 7) * 6 + i) * 7 + r[1]) * 10 + r[4])
eval_lo("(hi&15,i)", lambda r,hi,i: ((hi & 15) * 6 + i))
eval_lo("(hi,i)", lambda r,hi,i: (hi * 6 + i))
eval_lo("(hi&7,i,reg)", lambda r,hi,i: ((hi & 7) * 6 + i) * 128 + r[6])
eval_lo("(hi,i,gt)", lambda r,hi,i: (hi * 6 + i) * 7 + r[1])
eval_lo("(hi,i,bi)", lambda r,hi,i: (hi * 6 + i) * 10 + r[4])
eval_lo("(hi,i,gt,bi)", lambda r,hi,i: ((hi * 6 + i) * 7 + r[1]) * 10 + r[4])
eval_lo("(hi,i,reg)", lambda r,hi,i: (hi * 6 + i) * 128 + r[6])
eval_hi("hash(gt,bd,bk,bi,reg) 2048", lambda r,p: c_hash(r, 2047))
eval_hi("hash(gt,bd,bk,bi,reg) 8192", lambda r,p: c_hash(r, 8191))
eval_hi("(gt,bi,reg) 7bit?", lambda r,p: c_gt_bi_reg(r))
