#!/usr/bin/env python3
"""Full-corpus QQ base context cost (hi (gt,bi,reg) 8-bit + lo (hi,i) 6-bit)."""
import gzip, math
VCF = "corpora/wave2/giab_hg001_happy.vcf.gz"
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
def qq_cents(v):
    if "." in v:
        ip, fp = v.split(".", 1)
        return int(ip) * 100 + int((fp + "00")[:2])
    return int(v) * 100
def step(counts, key, bit):
    c = counts.get(key, 0)
    n0 = c & 0xFFFF; n1 = c >> 16; n = n0 + n1
    p1 = ((2 * n1 + 1) * 16777216 // (2 * n + 2)) >> 12
    p0 = 4096 - p1
    if p0 < 1: p0 = 1
    elif p0 > 4095: p0 = 4095
    p = p0 if bit == 0 else 4096 - p0
    if bit == 0: n0 += 1
    else: n1 += 1
    if n0 + n1 >= 1024:
        n0 = (n0 + 1) >> 1; n1 = (n1 + 1) >> 1
    counts[key] = n0 | (n1 << 16)
    return -math.log2(p / 4096.0)
hi_counts = {}; lo_counts = {}; dot_counts = {}
hi_bits = 0.0; lo_bits = 0.0; dot_bits = 0.0
regions_id = {}
nvals = 0; nrec = 0
with gzip.open(VCF, "rt") as f:
    for line in f:
        if line.startswith("#"): continue
        p = line.rstrip("\n").split("\t")
        keys = p[8].split(":")
        v0 = dict(zip(keys, p[9].split(":")))
        v1 = dict(zip(keys, p[10].split(":")))
        info = dict(kv.split("=", 1) for kv in p[7].split(";") if "=" in kv)
        reg = info.get("Regions", "")
        if reg not in regions_id: regions_id[reg] = len(regions_id)
        rid = regions_id[reg]
        q0 = v0.get("QQ", "."); q1 = v1.get("QQ", ".")
        for si, q in ((0, q0), (1, q1)):
            if si == 1 and q0 != ".": continue
            v = v0 if si == 0 else v1
            gt = gt_class(v.get("GT", ".")); bd = bd_class(v.get("BD", ".")); bi = bi_class(v.get("BI", "."))
            dctx = (1 if v.get("GT", ".") == "." else 0) * 6 + min(bd, 5)
            if q == ".":
                dot_bits += step(dot_counts, dctx, 1)
                continue
            dot_bits += step(dot_counts, dctx, 0)
            cents = qq_cents(q); hi = cents >> 6; lo = cents & 63
            qctx = (min(gt, 6) * 10 + min(bi, 9)) * 128 + (rid & 127)
            mm = 1
            for i in range(7, -1, -1):
                bit = (hi >> i) & 1
                hi_bits += step(hi_counts, (qctx << 9) | mm, bit)
                mm = (mm << 1) | bit
            for i in range(5, -1, -1):
                bit = (lo >> i) & 1
                lo_bits += step(lo_counts, (hi << 7) | mm, bit)
                mm = (mm << 1) | bit
            nvals += 1
        nrec += 1
print(f"records={nrec} qq_values={nvals} regions={len(regions_id)}")
print(f"hi={hi_bits/nvals:.4f} lo={lo_bits/nvals:.4f} dot={dot_bits/nvals:.4f} total={(hi_bits+lo_bits+dot_bits)/nvals:.4f} bits/value")
print(f"bytes={(hi_bits+lo_bits+dot_bits)/8:.0f}")
