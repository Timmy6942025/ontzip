#!/usr/bin/env python3
"""Full-corpus cross-sample equality + QQ distribution check."""
import collections, gzip, sys
VCF = "corpora/wave2/giab_hg001_happy.vcf.gz"
eq = collections.Counter(); tot = collections.Counter(); both = collections.Counter()
bd_pair = collections.Counter(); gt_pair = collections.Counter()
qq_int = collections.Counter(); qq_dec = collections.Counter()
qq_eq_by_bd = collections.Counter(); qq_both_by_bd = collections.Counter()
qq0_n = 0; qq1_n = 0; qq_both = 0; qq_eq = 0
n = 0
with gzip.open(VCF, "rt") as f:
    for line in f:
        if line.startswith("#"):
            continue
        p = line.rstrip("\n").split("\t")
        keys = p[8].split(":")
        v0 = dict(zip(keys, p[9].split(":")))
        v1 = dict(zip(keys, p[10].split(":")))
        bd0 = v0.get("BD", ""); bd1 = v1.get("BD", "")
        bd_pair[(bd0, bd1)] += 1
        gt_pair[(v0.get("GT", ""), v1.get("GT", ""))] += 1
        for k in keys:
            a = v0.get(k, ""); b = v1.get(k, "")
            tot[k] += 1
            if a == b:
                eq[k] += 1
            if a != "." and b != ".":
                both[k] += 1
                if a == b:
                    eq[k + "_both"] += 1
        q0 = v0.get("QQ", "."); q1 = v1.get("QQ", ".")
        if q0 != ".":
            qq0_n += 1
            ip = q0.split(".")[0]
            qq_int[ip] += 1
            qq_dec[len(q0.split(".")[1]) if "." in q0 else 0] += 1
        if q1 != ".":
            qq1_n += 1
            ip = q1.split(".")[0]
            qq_int[ip] += 1
            qq_dec[len(q1.split(".")[1]) if "." in q1 else 0] += 1
        if q0 != "." and q1 != ".":
            qq_both += 1
            qq_both_by_bd[(bd0, bd1)] += 1
            if q0 == q1:
                qq_eq += 1
                qq_eq_by_bd[(bd0, bd1)] += 1
        n += 1
print("n", n)
print("bd_pair", bd_pair.most_common(15))
print("gt_pair", gt_pair.most_common(15))
for k in sorted(tot):
    print(k, "eq", eq[k], "tot", tot[k], "both", both[k], "eq_both", eq[k + "_both"])
print("qq0_n", qq0_n, "qq1_n", qq1_n, "qq_both", qq_both, "qq_eq", qq_eq)
print("qq_both_by_bd", qq_both_by_bd.most_common(10))
print("qq_eq_by_bd", qq_eq_by_bd.most_common(10))
print("qq_dec", qq_dec)
print("qq_int_top", qq_int.most_common(20))
print("qq_int_minmax", min(int(x) for x in qq_int), max(int(x) for x in qq_int), "distinct", len(qq_int))
