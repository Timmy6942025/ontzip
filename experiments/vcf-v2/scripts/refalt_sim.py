#!/usr/bin/env python3
"""Simulate SNP/INDEL/BS context options on first N records."""
import collections, gzip, math, sys
VCF = "corpora/wave2/giab_hg001_happy.vcf.gz"
N = int(sys.argv[1]) if len(sys.argv) > 1 else 1000000

def is_ti(a, b):
    return (a, b) in (("A","G"),("G","A"),("C","T"),("T","C"))
def base_code(c):
    return {"A":0,"C":1,"G":2,"T":3}.get(c, 4)

snp_rows = []   # (ref, alt, prev_ref, prev_alt, prev2_ref, conf, prev_snp)
indel_rows = [] # (ref, alt, prev_ref_last, prev_alt_last, prev_pair, conf, n_alts)
bs_rows = []    # (delta, is_snp, prev_delta, alt_cls, conf)
prev_ref = 0; prev_alt = 0; prev2_ref = 0; prev_snp = 0; prev_pair = 0
prev_ref_last = 0; prev_alt_last = 0; prev_bs = 0
with gzip.open(VCF, "rt") as f:
    n = 0
    for line in f:
        if line.startswith("#"): continue
        p = line.rstrip("\n").split("\t")
        pos = int(p[1]); ref = p[3]; alt = p[4]
        alts = alt.split(",")
        info = p[7]
        conf = 1 if "CONF" in info else 0
        bs = None
        for kv in info.split(";"):
            if kv.startswith("BS="):
                try: bs = int(kv[3:])
                except ValueError: bs = None
                break
        is_snp = len(ref) == 1 and len(alts) == 1 and len(alts[0]) == 1
        if is_snp:
            rb = base_code(ref); ab = base_code(alts[0])
            snp_rows.append((rb, ab, prev_ref, prev_alt, prev2_ref, conf, prev_snp))
            prev_ref = rb; prev_alt = ab; prev2_ref = prev_ref
        else:
            if len(alts) == 1:
                pair = (len(ref), len(alts[0]))
            else:
                pair = (len(ref), -len(alts))
            indel_rows.append((ref, alts[0], prev_ref_last, prev_alt_last, prev_pair, conf, len(alts)))
            prev_pair = pair
        prev_ref_last = base_code(ref[-1]); prev_alt_last = base_code(alts[-1][-1])
        prev_snp = 1 if is_snp else 0
        if bs is not None:
            d = bs - pos
            if is_snp: ac = 1 if is_ti(ref, alts[0]) else 2
            else:
                dd = len(ref) - len(alts[0])
                ac = 3 if dd > 0 else (4 if dd < 0 else 9)
            bs_rows.append((d, 1 if is_snp else 0, prev_bs, ac, conf))
            prev_bs = d
        n += 1
        if n >= N: break
print("records", n, "snps", len(snp_rows), "indels", len(indel_rows), "bs", len(bs_rows))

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

# SNP: r = (rb, ab, prev_ref, prev_alt, prev2_ref, conf, prev_snp)
eval_tree("SNP ref VCF1", snp_rows, 2, lambda r: 0, lambda r: r[0])
eval_tree("SNP ref (prev_ref)", snp_rows, 2, lambda r: r[2], lambda r: r[0])
eval_tree("SNP ref (prev_ref,conf)", snp_rows, 2, lambda r: r[2]*2+r[5], lambda r: r[0])
eval_tree("SNP alt VCF1 (ref)", snp_rows, 2, lambda r: r[0], lambda r: r[1])
eval_tree("SNP alt (ref,prev_ref)", snp_rows, 2, lambda r: r[0]*4+r[2], lambda r: r[1])
eval_tree("SNP alt (ref,prev_alt)", snp_rows, 2, lambda r: r[0]*4+r[3], lambda r: r[1])
eval_tree("SNP alt (ref,conf)", snp_rows, 2, lambda r: r[0]*2+r[5], lambda r: r[1])
eval_tree("SNP alt (ref,prev_ref,conf)", snp_rows, 2, lambda r: (r[0]*4+r[2])*2+r[5], lambda r: r[1])
eval_tree("SNP pair 4bit (prev_ref)", snp_rows, 4, lambda r: r[2], lambda r: r[0]*4+r[1])
eval_tree("SNP pair 4bit (prev_ref,conf)", snp_rows, 4, lambda r: r[2]*2+r[5], lambda r: r[0]*4+r[1])

# BS: r = (delta, is_snp, prev_delta, alt_cls, conf)
def bs_sym(r, lo, hi):
    d = r[0]
    if d < lo or d > hi:
        return (hi - lo + 1)
    return d - lo
for lo, hi, nb in [(-8, 22, 5), (-16, 47, 6), (-32, 95, 7), (-64, 191, 8)]:
    esc = sum(1 for r in bs_rows if r[0] < lo or r[0] > hi)
    print(f"BS range [{lo},{hi}] nbits={nb} escapes={esc} ({esc/len(bs_rows)*100:.3f}%)")
eval_tree("BS VCF1 [-8,22] ctx is_snp", bs_rows, 5, lambda r: r[1], lambda r: bs_sym(r, -8, 22))
eval_tree("BS [-16,47] ctx is_snp", bs_rows, 6, lambda r: r[1], lambda r: bs_sym(r, -16, 47))
eval_tree("BS [-32,95] ctx is_snp", bs_rows, 7, lambda r: r[1], lambda r: bs_sym(r, -32, 95))
eval_tree("BS [-16,47] ctx (is_snp,prevb)", bs_rows, 6, lambda r: r[1]*8+min(max(r[2]+4,0),7), lambda r: bs_sym(r, -16, 47))
eval_tree("BS [-16,47] ctx (is_snp,conf)", bs_rows, 6, lambda r: r[1]*2+r[4], lambda r: bs_sym(r, -16, 47))
eval_tree("BS [-16,47] ctx (is_snp,alt_cls)", bs_rows, 6, lambda r: r[1]*10+r[3], lambda r: bs_sym(r, -16, 47))
