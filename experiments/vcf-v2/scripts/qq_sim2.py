#!/usr/bin/env python3
"""QQ hi/lo context variants incl. prev-QQ and other causal features."""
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
    if v in m: return m[v]
    if v.startswith("c"): return 9
    return 9
def qq_cents(v):
    if "." in v:
        ip, fp = v.split(".", 1)
        return int(ip) * 100 + int((fp + "00")[:2])
    return int(v) * 100

rows = []
regions_id = {}
prev_hi = [0, 0]; prev2_hi = [0, 0]; prev_lo = [0, 0]
prev_gt = [0, 0]; prev_bi = [0, 0]; prev_rid = 0
prev_pos = 0; prev_chrom = None; prevb = 0; hist = [0]*4; hist_n = 0
chrom_ids = {}
with gzip.open(VCF, "rt") as f:
    n = 0
    for line in f:
        if line.startswith("#"): continue
        p = line.rstrip("\n").split("\t")
        chrom = p[0]; pos = int(p[1])
        if chrom != prev_chrom:
            prev_chrom = chrom; prev_pos = 0; prevb = 0; hist = [0]*4; hist_n = 0
        if chrom not in chrom_ids: chrom_ids[chrom] = len(chrom_ids)
        cid = chrom_ids[chrom]
        d = pos - prev_pos; prev_pos = pos
        u = (d << 1) if d >= 0 else ((-d << 1) - 1)
        pb = u.bit_length()
        avg4 = sum(hist) // max(hist_n, 1)
        keys = p[8].split(":")
        v0 = dict(zip(keys, p[9].split(":")))
        v1 = dict(zip(keys, p[10].split(":")))
        ref = p[3]; alt = p[4]
        nalt = alt.count(",") + 1
        is_snp = 1 if (len(ref) == 1 and len(alt) == 1 and "," not in alt) else 0
        info = dict(kv.split("=", 1) for kv in p[7].split(";") if "=" in kv)
        reg = info.get("Regions", "")
        if reg not in regions_id: regions_id[reg] = len(regions_id)
        rid = regions_id[reg]
        q0 = v0.get("QQ", "."); q1 = v1.get("QQ", ".")
        for si, q in ((0, q0), (1, q1)):
            if q == ".": continue
            if si == 1 and q0 != ".": continue
            v = v0 if si == 0 else v1
            gt = gt_class(v.get("GT", ".")); bd = bd_class(v.get("BD", ".")); bk = bk_class(v.get("BK", ".")); bi = bi_class(v.get("BI", "."))
            cents = qq_cents(q); hi = cents >> 6; lo = cents & 63
            rows.append((si, gt, bd, bk, bi, is_snp, rid, cents, hi, lo, prev_hi[si], prev2_hi[si], prev_lo[si],
                         prev_gt[si], prev_bi[si], prev_rid, cid, min(pb, 15), min(nalt, 3), min(pos >> 20, 7), min(avg4, 15)))
            prev2_hi[si] = prev_hi[si]; prev_hi[si] = hi; prev_lo[si] = lo
            prev_gt[si] = gt; prev_bi[si] = bi
        prev_rid = rid
        prevb = pb; hist = hist[1:] + [pb]; hist_n = min(hist_n + 1, 4)
        n += 1
        if n >= N: break
print("records", n, "encoded qq values", len(rows), "regions", len(regions_id))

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

base = lambda r: (min(r[1], 6) * 10 + min(r[4], 9)) * 128 + (r[6] & 127)
print("--- HI (8-bit tree) ---")
print(f"base (gt,bi,reg)                 : {tree_cost(8, base, lambda r: r[8], rows):.4f}")
print(f"+prevhi_b4                       : {tree_cost(8, lambda r: base(r)*16 + (r[10] >> 4), lambda r: r[8], rows):.4f}")
print(f"+prevhi_b8                       : {tree_cost(8, lambda r: base(r)*32 + (r[10] >> 3), lambda r: r[8], rows):.4f}")
print(f"+prevhi_b16                      : {tree_cost(8, lambda r: base(r)*64 + (r[10] >> 2), lambda r: r[8], rows):.4f}")
print(f"+prevhi_b64                      : {tree_cost(8, lambda r: base(r)*256 + r[10], lambda r: r[8], rows):.4f}")
print(f"+prev2hi_b8                      : {tree_cost(8, lambda r: base(r)*32 + (r[11] >> 3), lambda r: r[8], rows):.4f}")
print(f"+prevhi_b8+prev2hi_b4            : {tree_cost(8, lambda r: (base(r)*32 + (r[10] >> 3))*16 + (r[11] >> 4), lambda r: r[8], rows):.4f}")
print(f"(gt,bi,prevhi_b8)                : {tree_cost(8, lambda r: (min(r[1],6)*10 + min(r[4],9))*32 + (r[10] >> 3), lambda r: r[8], rows):.4f}")
print(f"+chrom                           : {tree_cost(8, lambda r: base(r)*32 + r[16], lambda r: r[8], rows):.4f}")
print(f"+pb                              : {tree_cost(8, lambda r: base(r)*16 + r[17], lambda r: r[8], rows):.4f}")
print(f"+bd                              : {tree_cost(8, lambda r: base(r)*6 + r[2], lambda r: r[8], rows):.4f}")
print(f"+bk                              : {tree_cost(8, lambda r: base(r)*5 + r[3], lambda r: r[8], rows):.4f}")
print(f"+prev_gt                         : {tree_cost(8, lambda r: base(r)*7 + r[13], lambda r: r[8], rows):.4f}")
print(f"+prev_bi                         : {tree_cost(8, lambda r: base(r)*10 + r[14], lambda r: r[8], rows):.4f}")
print(f"+nalt                            : {tree_cost(8, lambda r: base(r)*4 + r[18], lambda r: r[8], rows):.4f}")
print(f"+sample                          : {tree_cost(8, lambda r: base(r)*2 + r[0], lambda r: r[8], rows):.4f}")
print(f"+pos>>20                         : {tree_cost(8, lambda r: base(r)*8 + r[19], lambda r: r[8], rows):.4f}")
print(f"+avg4                            : {tree_cost(8, lambda r: base(r)*16 + r[20], lambda r: r[8], rows):.4f}")
print(f"+prev_rid                        : {tree_cost(8, lambda r: base(r)*128 + (r[15] & 127), lambda r: r[8], rows):.4f}")
print("--- LO (6-bit tree) ---")
print(f"base (hi,i)                      : {tree_cost(6, lambda r: r[8], lambda r: r[9], rows):.4f}")
print(f"(hi,i,gt)                        : {tree_cost(6, lambda r: r[8]*7 + r[1], lambda r: r[9], rows):.4f}")
print(f"(hi,i,bi)                        : {tree_cost(6, lambda r: r[8]*10 + r[4], lambda r: r[9], rows):.4f}")
print(f"(hi,i,prevhi_b8)                 : {tree_cost(6, lambda r: r[8]*32 + (r[10] >> 3), lambda r: r[9], rows):.4f}")
print(f"(hi,i,sample)                    : {tree_cost(6, lambda r: r[8]*2 + r[0], lambda r: r[9], rows):.4f}")
print(f"(hi,i,reg)                       : {tree_cost(6, lambda r: r[8]*128 + (r[6] & 127), lambda r: r[9], rows):.4f}")
print(f"(hi,i,bd)                        : {tree_cost(6, lambda r: r[8]*6 + r[2], lambda r: r[9], rows):.4f}")
print(f"(hi,i,prevlo_b4)                 : {tree_cost(6, lambda r: r[8]*16 + (r[12] >> 2), lambda r: r[9], rows):.4f}")
