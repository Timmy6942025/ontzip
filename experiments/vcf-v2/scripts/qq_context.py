#!/usr/bin/env python3
"""Adaptive-model simulation for QQ context selection on first N records."""
import collections, gzip, math, sys
VCF = "corpora/wave2/giab_hg001_happy.vcf.gz"
N = int(sys.argv[1]) if len(sys.argv) > 1 else 1000000

def gt_class(gt):
    if gt == ".": return 0
    if "/" not in gt and "|" not in gt: return 6
    sep = "/" if "/" in gt else "|"
    x, y = gt.split(sep, 1)
    if x == "." and y == ".": return 0
    if x == "." or y == ".": return 1
    if x == y: return 5 if x == "0" else 2
    if x == "0" or y == "0": return 3
    return 4

def bd_class(v):
    return {".":0,"TP":1,"UNK":2,"FP":3,"FN":4}.get(v,5)
def bk_class(v):
    return {".":0,"gm":1,"lm":2,"am":3}.get(v,4)
def bi_class(v):
    return {".":0,"ti":1,"tv":2,"d1_5":3,"i1_5":4,"d6_15":5,"i6_15":6,"d16_plus":7,"i16_plus":8}.get(v,9)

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
        is_snp = len(ref) == 1 and len(alt) == 1 and "," not in alt
        info = dict(kv.split("=", 1) for kv in p[7].split(";") if "=" in kv)
        reg = info.get("Regions", "")
        if reg not in regions_id: regions_id[reg] = len(regions_id)
        rid = regions_id[reg]
        for si, v in enumerate((v0, v1)):
            q = v.get("QQ", ".")
            if q == ".": continue
            rows.append((si, gt_class(v.get("GT", ".")), bd_class(v.get("BD", ".")), bk_class(v.get("BK", ".")),
                         bi_class(v.get("BI", ".")), 1 if is_snp else 0, rid, qq_cents(q)))
        n += 1
        if n >= N: break
print("records", n, "qq values", len(rows), "regions", len(regions_id))

# exact adaptive binary-tree model (matches Blood TreeModel: 8 bits, limit 1024)
def eval_ctx(name, ctxfn, nbits=8):
    counts = {}
    prev_hi = [0, 0]
    bits = 0.0
    for (si, gtc, bdc, bkc, bic, snp, rid, cents) in rows:
        hi = cents >> 6
        ctx = ctxfn(si, gtc, bdc, bkc, bic, snp, rid, prev_hi, hi)
        mm = 1
        for i in range(nbits - 1, -1, -1):
            bit = (hi >> i) & 1
            key = (ctx, mm)
            c = counts.get(key, 0)
            n0 = c & 0xFFFF; n1 = c >> 16
            n = n0 + n1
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
        prev_hi[si] = hi
    print(f"{name:55s}: {bits/len(rows):.4f} bits/value (hi only)")

eval_ctx("VCF1-like (gt,bd,bk)", lambda si,g,b,k,bi,s,r,ph,hi: (min(g,3),min(b,3),min(k,3)))
eval_ctx("semantic (gt,bd,bk)", lambda si,g,b,k,bi,s,r,ph,hi: (g,b,k))
eval_ctx("(gt,bd,bk,bi)", lambda si,g,b,k,bi,s,r,ph,hi: (g,b,k,bi))
eval_ctx("(gt,bd,bk,bi,sample)", lambda si,g,b,k,bi,s,r,ph,hi: (g,b,k,bi,si))
eval_ctx("(gt,bd,bk,bi,prevhi_b8)", lambda si,g,b,k,bi,s,r,ph,hi: (g,b,k,bi,min(ph[si]//8,15)))
eval_ctx("(gt,bd,bk,bi,prevhi_b8,sample)", lambda si,g,b,k,bi,s,r,ph,hi: (g,b,k,bi,min(ph[si]//8,15),si))
eval_ctx("(gt,bd,bk,bi,prevhi_b8,sample,reg)", lambda si,g,b,k,bi,s,r,ph,hi: (g,b,k,bi,min(ph[si]//8,15),si,r))
eval_ctx("(gt,bd,bk,bi,prevhi_b8,sample,snp)", lambda si,g,b,k,bi,s,r,ph,hi: (g,b,k,bi,min(ph[si]//8,15),si,s))
eval_ctx("(gt,bd,bk,bi,prevhi_b8,sample,reg,snp)", lambda si,g,b,k,bi,s,r,ph,hi: (g,b,k,bi,min(ph[si]//8,15),si,r,s))
eval_ctx("(gt,bd,bk,bi,prevhi_b8,reg)", lambda si,g,b,k,bi,s,r,ph,hi: (g,b,k,bi,min(ph[si]//8,15),r))
eval_ctx("(gt,bi,prevhi_b8,sample)", lambda si,g,b,k,bi,s,r,ph,hi: (g,bi,min(ph[si]//8,15),si))
eval_ctx("(gt,bi,prevhi_b8,sample,reg)", lambda si,g,b,k,bi,s,r,ph,hi: (g,bi,min(ph[si]//8,15),si,r))
eval_ctx("(gt,bi,prevhi_b8,sample,reg,snp)", lambda si,g,b,k,bi,s,r,ph,hi: (g,bi,min(ph[si]//8,15),si,r,s))
eval_ctx("(gt,bd,bk,bi,prevhi_b8,sample,reg,snp) 7bit", lambda si,g,b,k,bi,s,r,ph,hi: (g,b,k,bi,min(ph[si]//8,15),si,r,s), nbits=8)
