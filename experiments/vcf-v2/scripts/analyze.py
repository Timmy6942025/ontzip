#!/usr/bin/env python3
"""Stream a gzip/BGZF VCF and report field distributions + order-0 entropies."""
import collections
import json
import math
import subprocess
import sys

BGZIP = "bgzip"


def entropy(counter):
    n = sum(counter.values())
    if n == 0:
        return 0.0
    h = 0.0
    for c in counter.values():
        p = c / n
        h -= p * math.log2(p)
    return h


def cond_entropy(joint):
    # joint[(ctx..., sym)] -> count
    ctx_tot = collections.Counter()
    for k, c in joint.items():
        ctx_tot[k[:-1]] += c
    n = sum(joint.values())
    if n == 0:
        return 0.0
    h = 0.0
    for k, c in joint.items():
        p = c / n
        h -= p * math.log2(c / ctx_tot[k[:-1]])
    return h


def main(path):
    proc = subprocess.Popen([BGZIP, "-dc", path], stdout=subprocess.PIPE, bufsize=1 << 20)
    n = 0
    raw = 0
    hdr_bytes = 0
    hdr_lines = 0
    samples = 0
    chrom_runs = 0
    prev_chrom = None
    chrom_counts = collections.Counter()
    pos_delta = collections.Counter()
    pos_delta_ctx = collections.Counter()
    prev_pos = 0
    prev_delta_bucket = 0
    ids = collections.Counter()
    quals = collections.Counter()
    filters = collections.Counter()
    ref_len = collections.Counter()
    alt_len = collections.Counter()
    nalt = collections.Counter()
    cls = collections.Counter()
    refbase = collections.Counter()
    altbase = collections.Counter()
    refbase_ctx = collections.Counter()
    altbase_ctx = collections.Counter()
    indel_pair = collections.Counter()
    indel_plen = collections.Counter()
    indel_slen = collections.Counter()
    indel_midlen = collections.Counter()
    indel_mid_base = collections.Counter()
    indel_mid_base_ctx = collections.Counter()
    info_pat = collections.Counter()
    info_pat_ctx = collections.Counter()
    prev_pat = ""
    bs_delta = collections.Counter()
    bs_delta_ctx = collections.Counter()
    bs_multi = collections.Counter()
    regions = collections.Counter()
    fmt_pat = collections.Counter()
    fmt_pat_ctx = collections.Counter()
    prev_fmt = ""
    sample_vals = collections.defaultdict(collections.Counter)
    sample_vals_ctx = collections.defaultdict(collections.Counter)
    sample_pairs = collections.defaultdict(collections.Counter)
    gt_prev = collections.defaultdict(lambda: "")
    gt_prev2 = collections.defaultdict(lambda: "")
    gt_ctx = collections.Counter()
    qq_dot = collections.Counter()
    qq_vals = collections.Counter()
    qq_ctx = collections.Counter()
    qq_sem = collections.Counter()
    qq_prev = collections.Counter()
    qq_prev_val = collections.defaultdict(lambda: "")
    qq_cents = collections.Counter()
    qq_frac = collections.Counter()
    gt_sem_vals = collections.Counter()
    gt_sem_ctx = collections.Counter()
    gt_prev_sem = collections.defaultdict(lambda: "")
    gt_cross = collections.Counter()
    qq_cross = collections.Counter()
    qq_by_sample = collections.defaultdict(collections.Counter)
    qq_frac_by_sample = collections.defaultdict(collections.Counter)
    sample0_vals = collections.defaultdict(collections.Counter)
    bs_delta_by_cls = collections.defaultdict(collections.Counter)
    pos_delta_by_cls = collections.defaultdict(collections.Counter)
    pos_delta_prev = collections.Counter()
    pos_delta_prev2 = collections.Counter()
    prev_delta = 0
    prev_delta2 = 0
    pair_vals = collections.Counter()
    info_pat_n = collections.Counter()
    fmt_pat_n = collections.Counter()
    regions_ctx = collections.Counter()
    prev_regions = ""
    bs_ctx = collections.Counter()
    prev_bs_delta = 0
    indel_ctx_base = collections.Counter()
    ref_prev_base = collections.Counter()
    prev_ref_last = ""
    chrom_prev = ""
    chrom_trans = collections.Counter()
    bd_vals = collections.Counter()
    bk_vals = collections.Counter()
    bi_vals = collections.Counter()
    bvt_vals = collections.Counter()
    blt_vals = collections.Counter()
    bi_match = 0
    bvt_match = 0
    blt_match = 0
    bi_total = 0
    bvt_total = 0
    blt_total = 0
    bi_actual = collections.Counter()
    bvt_actual = collections.Counter()
    blt_actual = collections.Counter()
    bs_eq_pos = 0
    bs_total = 0
    bs_delta_hist = collections.Counter()
    sample_regular = collections.Counter()
    nvals_hist = collections.Counter()
    n_cols_hist = collections.Counter()
    trailing_nl = True
    last_byte = b""
    # derived helpers
    def derive_blt(gt):
        if gt == ".":
            return "nocall"
        if "/" not in gt:
            return None
        x, y = gt.split("/", 1)
        if x == "." and y == ".":
            return "nocall"
        if x == "." or y == ".":
            return "halfcall"
        if x == y:
            return "homref" if x == "0" else "homalt"
        if x == "0" or y == "0":
            return "het"
        return "hetalt"

    def derive_bvt(ref, alts, gt):
        if gt == ".":
            return "NOCALL"
        if len(ref) == 1 and all(len(a) == 1 for a in alts):
            return "SNP"
        return "INDEL"

    def derive_bi(ref, alt):
        if len(ref) == 1 and len(alt) == 1:
            if (ref == "A" and alt == "G") or (ref == "G" and alt == "A") or (ref == "C" and alt == "T") or (ref == "T" and alt == "C"):
                return "ti"
            return "tv"
        # indel: find prefix/suffix
        p = 0
        while p < len(ref) and p < len(alt) and ref[p] == alt[p]:
            p += 1
        s = 0
        while s < len(ref) - p and s < len(alt) - p and ref[len(ref) - 1 - s] == alt[len(alt) - 1 - s]:
            s += 1
        mid = alt[p:len(alt) - s]
        if len(ref) - p - s == 0:
            return "i%d_%d" % (len(mid), len(mid))
        if len(mid) == 0:
            return "d%d_%d" % (len(ref) - p - s, len(ref) - p - s)
        return "x"

    for line in proc.stdout:
        raw += len(line)
        if line.endswith(b"\n"):
            last_byte = b"\n"
        else:
            last_byte = b"x"
        if line.startswith(b"##"):
            hdr_lines += 1
            hdr_bytes += len(line)
            continue
        if line.startswith(b"#CHROM"):
            hdr_lines += 1
            hdr_bytes += len(line)
            samples = len(line.rstrip(b"\n").split(b"\t")) - 9
            continue
        n += 1
        f = line.rstrip(b"\n").split(b"\t")
        n_cols_hist[len(f)] += 1
        chrom = f[0]
        chrom_counts[chrom] += 1
        if chrom != prev_chrom:
            chrom_runs += 1
            chrom_trans[(prev_chrom, chrom)] += 1
            prev_chrom = chrom
            prev_pos = 0
            prev_delta_bucket = 0
            prev_delta = 0
            prev_delta2 = 0
        pos = int(f[1])
        d = pos - prev_pos
        pos_delta[d] += 1
        pos_delta_prev[(min(prev_delta.bit_length(), 15), d)] += 1
        pos_delta_prev2[(min(prev_delta.bit_length(), 7), min(prev_delta2.bit_length(), 7), d)] += 1
        prev_delta2 = prev_delta
        prev_delta = d
        # bucket: bit length of zigzag
        z = (d << 1) ^ (d >> 63)
        bl = z.bit_length()
        pos_delta_ctx[(min(prev_delta_bucket, 7), bl)] += 1
        prev_delta_bucket = bl
        prev_pos = pos
        ids[f[2]] += 1
        ref = f[3]
        alt = f[4]
        quals[f[5]] += 1
        filters[f[6]] += 1
        ref_len[len(ref)] += 1
        alts = alt.split(b",")
        alt_len[len(alt)] += 1
        nalt[len(alts)] += 1
        is_snp_rec = len(ref) == 1 and len(alts) == 1 and len(alts[0]) == 1
        pos_delta_by_cls["snp" if is_snp_rec else "indel"][d] += 1
        if len(ref) == 1 and len(alts) == 1 and len(alts[0]) == 1:
            cls["snp"] += 1
            rb = ref.decode()
            ab = alts[0].decode()
            refbase[rb] += 1
            altbase[ab] += 1
            refbase_ctx[(prev_chrom, rb)] += 1
            altbase_ctx[(rb, ab)] += 1
        else:
            cls["indel"] += 1
            if len(alts) == 1:
                a = alts[0].decode()
                r = ref.decode()
                p = 0
                while p < len(r) and p < len(a) and r[p] == a[p]:
                    p += 1
                s = 0
                while s < len(r) - p and s < len(a) - p and r[len(r) - 1 - s] == a[len(a) - 1 - s]:
                    s += 1
                mid = a[p:len(a) - s]
                indel_pair[(len(r), len(a))] += 1
                pair_vals[(len(r), len(a))] += 1
                indel_plen[p] += 1
                indel_slen[s] += 1
                indel_midlen[len(mid)] += 1
                for i, ch in enumerate(mid):
                    indel_mid_base[ch] += 1
                    indel_mid_base_ctx[(mid[i - 1] if i > 0 else "0", ch)] += 1
        # INFO
        info = f[7].decode()
        items = info.split(";")
        pat = ";".join(kv.split("=", 1)[0] + ("=" if "=" in kv else "") for kv in items)
        info_pat[pat] += 1
        info_pat_n[pat] += 1
        info_pat_ctx[(prev_pat, pat)] += 1
        prev_pat = pat
        for kv in items:
            if "=" not in kv:
                continue
            k, v = kv.split("=", 1)
            if k == "BS":
                bs_total += 1
                if v == str(pos):
                    bs_eq_pos += 1
                try:
                    bv = int(v)
                    dd = bv - pos
                    bs_delta[dd] += 1
                    bs_delta_hist[dd] += 1
                    bs_delta_ctx[(cls["snp"] > 0, dd)] += 1
                    bs_delta_by_cls["snp" if is_snp_rec else "indel"][dd] += 1
                    bs_ctx[(min(prev_bs_delta + 8, 15), dd)] += 1
                    prev_bs_delta = dd
                except ValueError:
                    bs_multi["bad"] += 1
            elif k == "Regions":
                regions[v] += 1
                regions_ctx[(prev_regions, v)] += 1
                prev_regions = v
        # FORMAT + samples
        if len(f) >= 9:
            fmt = f[8].decode()
            fmt_pat[fmt] += 1
            fmt_pat_ctx[(prev_fmt, fmt)] += 1
            prev_fmt = fmt
            keys = fmt.split(":")
            for si, sv in enumerate(f[9:]):
                vals = sv.decode().split(":")
                sample_regular[len(vals) == len(keys)] += 1
                nvals_hist[len(vals)] += 1
                vmap = {}
                for i, k in enumerate(keys):
                    v = vals[i] if i < len(vals) else ""
                    vmap[k] = v
                    sample_vals[(si, k)][v] += 1
                # cross-sample pairs
                if si == 1:
                    pass
                gt = vmap.get("GT", "")
                if "GT" in vmap:
                    gctx = (gt_prev[si], gt_prev2[si])
                    gt_ctx[(gctx, gt)] += 1
                    gt_prev2[si] = gt_prev[si]
                    gt_prev[si] = gt
                    sem = derive_blt(gt) or "other"
                    gt_sem_vals[sem] += 1
                    gt_sem_ctx[(gt_prev_sem[si], sem)] += 1
                    gt_prev_sem[si] = sem
                    if si == 0:
                        sample0_vals[k][v] += 1
                    if si == 1:
                        gt_cross[(gt_prev_sem[0], sem)] += 1
                if "QQ" in vmap:
                    q = vmap["QQ"]
                    if q == ".":
                        qq_dot[(gt == ".", vmap.get("BD", ""))] += 1
                    else:
                        qq_vals[q] += 1
                        qq_ctx[(gt, vmap.get("BD", ""), vmap.get("BK", ""), q)] += 1
                        sem = derive_blt(gt) or "other"
                        qq_sem[(sem, "snp" if is_snp_rec else "indel", q)] += 1
                        qq_prev[(qq_prev_val[si], q)] += 1
                        if si == 1:
                            qq_cross[(qq_prev_val[0], q)] += 1
                        qq_prev_val[si] = q
                        qq_by_sample[si][q] += 1
                        try:
                            cents = int(round(float(q) * 100))
                            qq_cents[cents] += 1
                            qq_frac[cents % 100] += 1
                            qq_frac_by_sample[si][cents % 100] += 1
                        except ValueError:
                            pass
                if "BD" in vmap:
                    bd_vals[vmap["BD"]] += 1
                if "BK" in vmap:
                    bk_vals[vmap["BK"]] += 1
                if "BI" in vmap:
                    bi_vals[vmap["BI"]] += 1
                    if len(alts) == 1:
                        bi_total += 1
                        actual = vmap["BI"]
                        bi_actual[actual] += 1
                        if actual == derive_bi(ref.decode(), alts[0].decode()):
                            bi_match += 1
                if "BVT" in vmap:
                    bvt_vals[vmap["BVT"]] += 1
                    bvt_total += 1
                    actual = vmap["BVT"]
                    bvt_actual[actual] += 1
                    if actual == derive_bvt(ref.decode(), [a.decode() for a in alts], gt):
                        bvt_match += 1
                if "BLT" in vmap:
                    blt_vals[vmap["BLT"]] += 1
                    blt_total += 1
                    actual = vmap["BLT"]
                    blt_actual[actual] += 1
                    if actual == derive_blt(gt):
                        blt_match += 1
                if si == 1:
                    for k in keys:
                        sample_pairs[k][(vmap.get(k, ""),)] += 1
    proc.wait()
    # sample pairs between sample 0 and 1
    out = {
        "records": n,
        "raw_bytes": raw,
        "header_lines": hdr_lines,
        "header_bytes": hdr_bytes,
        "samples": samples,
        "chrom_runs": chrom_runs,
        "chroms": len(chrom_counts),
        "chrom_top": [(k.decode(), v) for k, v in chrom_counts.most_common(5)],
        "n_cols_hist": dict(n_cols_hist),
        "ids": ids.most_common(10),
        "quals": quals.most_common(10),
        "filters": filters.most_common(10),
        "ref_len": dict(sorted(ref_len.items())[:15]),
        "alt_len": dict(sorted(alt_len.items())[:15]),
        "nalt": dict(nalt),
        "cls": dict(cls),
        "refbase": dict(refbase),
        "altbase": dict(altbase),
        "altbase_cond": cond_entropy(altbase_ctx),
        "indel_pair_top": indel_pair.most_common(15),
        "indel_plen": dict(sorted(indel_plen.items())[:10]),
        "indel_slen": dict(sorted(indel_slen.items())[:10]),
        "indel_midlen": dict(sorted(indel_midlen.items())[:15]),
        "indel_mid_base": dict(indel_mid_base),
        "indel_mid_base_cond": cond_entropy(indel_mid_base_ctx),
        "info_pat": info_pat.most_common(10),
        "info_pat_cond": cond_entropy(info_pat_ctx),
        "info_pat_entropy": entropy(info_pat),
        "bs_total": bs_total,
        "bs_eq_pos": bs_eq_pos,
        "bs_delta_top": bs_delta.most_common(20),
        "bs_delta_entropy": entropy(bs_delta),
        "regions": regions.most_common(10),
        "fmt_pat": fmt_pat.most_common(10),
        "fmt_pat_cond": cond_entropy(fmt_pat_ctx),
        "sample_regular": dict(sample_regular),
        "nvals_hist": dict(nvals_hist),
        "sample_vals": {f"{si}:{k}": {"entropy": entropy(c), "top": c.most_common(8), "n": sum(c.values())} for (si, k), c in sorted(sample_vals.items())},
        "gt_cond_entropy": cond_entropy(gt_ctx),
        "gt_entropy": entropy(sample_vals.get((0, "GT"), collections.Counter())),
        "qq_dot": dict(qq_dot),
        "qq_vals_n": sum(qq_vals.values()),
        "qq_vals_top": qq_vals.most_common(10),
        "qq_entropy": entropy(qq_vals),
        "qq_cond_entropy": cond_entropy(qq_ctx),
        "qq_sem_cond_entropy": cond_entropy(qq_sem),
        "qq_prev_cond_entropy": cond_entropy(qq_prev),
        "qq_cents_entropy": entropy(qq_cents),
        "qq_frac_entropy": entropy(qq_frac),
        "qq_frac_by_sample": {str(k): {"entropy": entropy(v), "top": v.most_common(10)} for k, v in qq_frac_by_sample.items()},
        "qq_by_sample": {str(k): {"entropy": entropy(v), "n": sum(v.values()), "top": v.most_common(5)} for k, v in qq_by_sample.items()},
        "gt_sem_vals": dict(gt_sem_vals),
        "gt_sem_cond_entropy": cond_entropy(gt_sem_ctx),
        "gt_cross_cond_entropy": cond_entropy(gt_cross),
        "sample0_vals": {k: {"entropy": entropy(v), "top": v.most_common(5), "n": sum(v.values())} for k, v in sample0_vals.items()},
        "bs_delta_by_cls": {k: {"entropy": entropy(v), "top": v.most_common(10)} for k, v in bs_delta_by_cls.items()},
        "bs_ctx_cond_entropy": cond_entropy(bs_ctx),
        "pos_delta_by_cls": {k: {"entropy": entropy(v), "top": v.most_common(10)} for k, v in pos_delta_by_cls.items()},
        "pos_delta_prev_cond_entropy": cond_entropy(pos_delta_prev),
        "pos_delta_prev2_cond_entropy": cond_entropy(pos_delta_prev2),
        "regions_cond_entropy": cond_entropy(regions_ctx),
        "chrom_trans": len(chrom_trans),
        "n_distinct_info_pat": len(info_pat),
        "n_distinct_fmt_pat": len(fmt_pat),
        "n_distinct_pair": len(pair_vals),
        "n_distinct_qq": len(qq_vals),
        "n_distinct_gt": len(sample_vals.get((0, "GT"), {})),
        "bd_vals": dict(bd_vals),
        "bk_vals": dict(bk_vals),
        "bi_vals": dict(bi_vals),
        "bvt_vals": dict(bvt_vals),
        "blt_vals": dict(blt_vals),
        "bi_match": [bi_match, bi_total],
        "bvt_match": [bvt_match, bvt_total],
        "blt_match": [blt_match, blt_total],
        "pos_delta_entropy": entropy(pos_delta),
        "pos_delta_cond_entropy": cond_entropy(pos_delta_ctx),
        "pos_delta_top": pos_delta.most_common(15),
        "last_byte": last_byte.decode(),
    }
    import pickle
    with open("experiments/vcf-v2/results/analyze.pkl", "wb") as pf:
        pickle.dump(out, pf)
    def conv(x):
        if isinstance(x, bytes):
            return x.decode("utf-8", "replace")
        if isinstance(x, dict):
            return {str(conv(k)): conv(v) for k, v in x.items()}
        if isinstance(x, (list, tuple)):
            return [conv(v) for v in x]
        return x
    print(json.dumps(conv(out), indent=1))


if __name__ == "__main__":
    main(sys.argv[1])
