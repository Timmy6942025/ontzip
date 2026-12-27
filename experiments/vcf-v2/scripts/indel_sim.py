#!/usr/bin/env python3
"""Simulate INDEL pair/base context options on first N records."""
import collections, gzip, math, sys
VCF = "corpora/wave2/giab_hg001_happy.vcf.gz"
N = int(sys.argv[1]) if len(sys.argv) > 1 else 1000000

def base_code(c): return {"A":0,"C":1,"G":2,"T":3}.get(c, 4)
def common_prefix(a, b):
    i = 0
    while i < len(a) and i < len(b) and a[i] == b[i]: i += 1
    return i
def common_suffix(a, b, p):
    i = 0
    while i < len(a)-p and i < len(b)-p and a[len(a)-1-i] == b[len(b)-1-i]: i += 1
    return i

rows = []  # (pair, prev_pair, conf, ref, alt, p, s, prev_ref_last, prev_alt_last)
prev_pair = (0, 0); prev_ref_last = 0; prev_alt_last = 0
with gzip.open(VCF, "rt") as f:
    n = 0
    for line in f:
        if line.startswith("#"): continue
        p = line.rstrip("\n").split("\t")
        ref = p[3]; alt = p[4]; alts = alt.split(",")
        is_snp = len(ref) == 1 and len(alts) == 1 and len(alts[0]) == 1
        conf = 1 if "CONF" in p[7] else 0
        if not is_snp and len(alts) == 1:
            a = alts[0]
            pr = common_prefix(ref, a); su = common_suffix(ref, a, pr)
            pair = (len(ref), len(a))
            rows.append((pair, prev_pair, conf, ref, a, pr, su, prev_ref_last, prev_alt_last))
            prev_pair = pair
        prev_ref_last = base_code(ref[-1]); prev_alt_last = base_code(alts[-1][-1])
        n += 1
        if n >= N: break
print("records", n, "single-alt indels", len(rows), "distinct pairs", len(set(r[0] for r in rows)))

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

# pair dict ids
pair_ids = {}
for r in rows:
    if r[0] not in pair_ids: pair_ids[r[0]] = len(pair_ids)
def pair_id(p): return pair_ids.get(p, 0)
def pair_bucket(p):
    d = p[0] - p[1]
    if d > 0: return 1 if d <= 5 else (2 if d <= 15 else 3)
    if d < 0: return 4 if -d <= 5 else (5 if -d <= 15 else 6)
    return 7
eval_tree("PAIR VCF1 (1 ctx)", rows, 8, lambda r: 0, lambda r: pair_id(r[0]))
eval_tree("PAIR (prev_pair)", rows, 8, lambda r: pair_id(r[1]), lambda r: pair_id(r[0]))
eval_tree("PAIR (prev_bucket)", rows, 8, lambda r: pair_bucket(r[1]), lambda r: pair_id(r[0]))
eval_tree("PAIR (conf)", rows, 8, lambda r: r[2], lambda r: pair_id(r[0]))
eval_tree("PAIR (prev_bucket,conf)", rows, 8, lambda r: pair_bucket(r[1])*2+r[2], lambda r: pair_id(r[0]))

# base coding: flatten (row, base) events
def eval_bases(name, events, nbits, ctxfn, symfn):
    counts = {}
    bits = 0.0
    for ev in events:
        ctx = ctxfn(ev); sym = symfn(ev)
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
    print(f"{name:52s}: {bits/len(events):.4f} bits/base ({bits/8/len(rows):.1f} B/indel)")

# REF base events: (prevb, is_first, prev_ref_last, prev_alt_last, conf, base_code)
ref_ev = []
alt_ev = []
for r in rows:
    pair, pp, conf, ref, alt, pr, su, prl, pal = r
    prevb = 0
    for i, ch in enumerate(ref):
        ref_ev.append((prevb, 1 if i == 0 else 0, prl, pal, conf, base_code(ch)))
        prevb = base_code(ch)
    mid = alt[pr:len(alt)-su]
    # VCF1: prevb starts 0
    prevb = 0
    for i, ch in enumerate(mid):
        alt_ev.append((prevb, 1 if i == 0 else 0, base_code(ref[pr-1]) if pr > 0 else 0, base_code(ref[pr]) if pr < len(ref) else 0, conf, base_code(ch)))
        prevb = base_code(ch)
print("ref bases", len(ref_ev), "alt mid bases", len(alt_ev))
eval_bases("REF VCF1 (prevb,alt_ctx=0)", ref_ev, 3, lambda e: e[0], lambda e: e[5])
eval_bases("REF (prevb,is_first,prev_ref_last)", ref_ev, 3, lambda e: e[0]*2+(e[2] if e[1] else 0), lambda e: e[5])
eval_bases("REF (prevb,is_first,prev_alt_last)", ref_ev, 3, lambda e: e[0]*2+(e[3] if e[1] else 0), lambda e: e[5])
eval_bases("REF (prevb,conf)", ref_ev, 3, lambda e: e[0]*2+e[4], lambda e: e[5])
eval_bases("ALT VCF1 (prevb,alt_ctx=1)", alt_ev, 3, lambda e: e[0], lambda e: e[5])
eval_bases("ALT (prevb, first=ref[p-1])", alt_ev, 3, lambda e: e[0], lambda e: e[5])
# with initial prevb = ref[p-1] for first mid base
alt_ev2 = []
for r in rows:
    pair, pp, conf, ref, alt, pr, su, prl, pal = r
    mid = alt[pr:len(alt)-su]
    prevb = base_code(ref[pr-1]) if pr > 0 else 0
    for i, ch in enumerate(mid):
        alt_ev2.append((prevb, 1 if i == 0 else 0, base_code(ref[pr-1]) if pr > 0 else 0, base_code(ref[pr]) if pr < len(ref) else 0, conf, base_code(ch)))
        prevb = base_code(ch)
eval_bases("ALT init=ref[p-1] (prevb)", alt_ev2, 3, lambda e: e[0], lambda e: e[5])
eval_bases("ALT init=ref[p-1] (prevb,next_ref)", alt_ev2, 3, lambda e: e[0]*5+(e[3] if e[1] else 0), lambda e: e[5])
