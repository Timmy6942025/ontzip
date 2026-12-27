#!/usr/bin/env python3
import collections, gzip, math
VCF = "corpora/wave2/giab_hg001_happy.vcf.gz"
pairs = collections.Counter(); ref_bases = 0; alt_bases = 0; n_indel = 0; n_multi = 0
ref_len_hist = collections.Counter(); mid_len_hist = collections.Counter()
plen_hist = collections.Counter(); slen_hist = collections.Counter()
ref_base_cnt = collections.Counter(); alt_base_cnt = collections.Counter()
with gzip.open(VCF, "rt") as f:
    for line in f:
        if line.startswith("#"): continue
        p = line.rstrip("\n").split("\t")
        ref = p[3]; alts = p[4].split(",")
        if len(ref) == 1 and len(alts) == 1 and len(alts[0]) == 1: continue
        n_indel += 1
        if len(alts) > 1:
            n_multi += 1
            continue
        a = alts[0]
        pr = 0
        while pr < len(ref) and pr < len(a) and ref[pr] == a[pr]: pr += 1
        su = 0
        while su < len(ref)-pr and su < len(a)-pr and ref[len(ref)-1-su] == a[len(a)-1-su]: su += 1
        mid = a[pr:len(a)-su]
        pairs[(len(ref), len(a))] += 1
        ref_len_hist[len(ref)] += 1; mid_len_hist[len(mid)] += 1
        plen_hist[pr] += 1; slen_hist[su] += 1
        ref_bases += len(ref); alt_bases += len(mid)
        for ch in ref: ref_base_cnt[ch] += 1
        for ch in mid: alt_base_cnt[ch] += 1
tot = sum(pairs.values())
h = -sum(c/tot*math.log2(c/tot) for c in pairs.values())
print("indels", n_indel, "multi", n_multi, "single", tot, "distinct pairs", len(pairs))
print("ref_bases", ref_bases, "alt_mid_bases", alt_bases, "avg ref", ref_bases/tot, "avg mid", alt_bases/tot)
print("pair entropy", h, "bits/indel")
print("ref_len top", ref_len_hist.most_common(12))
print("mid_len top", mid_len_hist.most_common(12))
print("plen", plen_hist.most_common(6), "slen", slen_hist.most_common(6))
print("ref bases", ref_base_cnt, "alt bases", alt_base_cnt)
print("est bits: pair", h*tot, "ref", ref_bases*1.88, "alt", alt_bases*1.84, "total bytes", (h*tot + ref_bases*1.88 + alt_bases*1.84)/8)
