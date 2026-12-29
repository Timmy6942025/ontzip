#!/usr/bin/env python3
"""Profile GIAB happy VCF for VCF4 lever exploration (streaming, no disk writes)."""
import sys, gzip, collections, math, time

path = sys.argv[1] if len(sys.argv) > 1 else 'corpora/wave2/giab_hg001_happy.vcf.gz'

def H(counter):
    n = sum(counter.values())
    if n == 0: return 0.0
    s = 0.0
    for v in counter.values():
        p = v / n
        s -= p * math.log2(p)
    return s

def bit_length(u):
    return u.bit_length()

def zigzag(d):
    return (d << 1) if d >= 0 else ((-d << 1) - 1)

def gt_class(gt):
    # emulate? not needed exact; classify common values
    return gt

t0 = time.time()
nrec = 0
hdr_bytes = 0
ncols = None
pos_vals = []
pos_deltas = []
chroms = []
qual = collections.Counter()
filt = collections.Counter()
fmt = collections.Counter()
info_keys = collections.Counter()
info_pat = collections.Counter()
info_vals = collections.defaultdict(collections.Counter)
fmt_vals = collections.defaultdict(collections.Counter)
# per-record features for context analysis
records = []  # (pos, ref, alt, cls, gt_q, qq_cents, bi, bvt, blt, regions, bs, gt_t, qq_t)
# sample format values: for GIAB 2 samples TRUTH, QUERY
ref_len_hist = collections.Counter()
alt_len_hist = collections.Counter()
nalt_hist = collections.Counter()
# QQ
qq_cents_hist = collections.Counter()
qq_hi_hist = collections.Counter()
qq_lo_hist = collections.Counter()
qq_raw_noncanon = collections.Counter()
qq_by_gt = collections.defaultdict(collections.Counter)
qq_by_bi = collections.defaultdict(collections.Counter)
qq_by_reg = collections.defaultdict(collections.Counter)
qq_by_bvt = collections.defaultdict(collections.Counter)
# transition counts for GT, QQ, BI, etc.
gt_prev = None
gt_trans = collections.defaultdict(collections.Counter)
qq_prev = None
qq_trans = collections.defaultdict(collections.Counter)
pos_delta_by_prev = collections.defaultdict(collections.Counter)
# Regions
regions_vals = collections.Counter()
regions_trans = collections.defaultdict(collections.Counter)
prev_reg = None
# BS
bs_delta_hist = collections.Counter()
# SNP bases
snp_ref = collections.Counter()
snp_alt = collections.defaultdict(collections.Counter)
snp_prev_base = collections.defaultdict(collections.Counter)
# indel
indel_ref_first = collections.Counter()
indel_alt_mid = collections.Counter()
indel_prev_cls = collections.defaultdict(collections.Counter)
cls_seq = []
# last record per chrom
prev_pos = 0
prev_chrom = None
prev_cls = 0
prev_cls2 = 0
prev_regions = None
prev_bs_delta = 0
prev_refbase = b'?'
# sample cross-same
same_stats = collections.defaultdict(collections.Counter)

def parse_cents(v):
    if v == '.': return None
    try:
        if '.' in v:
            a,b = v.split('.')
            if len(b) == 1: return int(a)*100 + int(b)*10
            if len(b) == 2: return int(a)*100 + int(b)
            return None
        return int(v)*100
    except Exception:
        return None

with gzip.open(path, 'rb') as f:
    for line in f:
        if line.startswith(b'#'):
            hdr_bytes += len(line)
            if line.startswith(b'#CHROM'):
                ncols = line.count(b'\t') + 1
            continue
        nrec += 1
        if nrec % 500000 == 0:
            print(f"  ... {nrec} records, {time.time()-t0:.1f}s", file=sys.stderr)
        parts = line.rstrip(b'\n').split(b'\t')
        chrom = parts[0]
        pos = int(parts[1])
        idv = parts[2]
        ref = parts[3]
        alt = parts[4]
        qualv = parts[5]
        filtv = parts[6]
        infov = parts[7]
        fmtv = parts[8] if ncols >= 9 else b''
        qual[qualv] += 1
        filt[filtv] += 1
        fmt[fmtv] += 1
        # INFO
        pat = []
        for item in infov.split(b';'):
            eq = item.find(b'=')
            if eq >= 0:
                k = item[:eq]; v = item[eq+1:]
                pat.append(k + b'=')
                info_keys[k] += 1
                info_vals[k][v] += 1
                if k == b'Regions':
                    regions_vals[v] += 1
                elif k == b'BS':
                    pass
            else:
                pat.append(item)
                info_keys[item] += 1
        info_pat[b';'.join(pat)] += 1
        # REF/ALT
        alts = alt.split(b',')
        nalt_hist[len(alts)] += 1
        ref_len_hist[len(ref)] += 1
        for a in alts:
            alt_len_hist[len(a)] += 1
        is_snp = len(ref) == 1 and len(alts) == 1 and len(alts[0]) == 1
        if is_snp:
            rb = ref[0:1]; ab = alts[0][0:1]
            snp_ref[rb] += 1
            snp_alt[rb][ab] += 1
            if prev_pos > 0:
                snp_prev_base[prev_refbase][rb] += 1
            prev_refbase = rb
        else:
            if len(ref) >= 1:
                indel_ref_first[ref[0:1]] += 1
        cls = 0 if is_snp else 1
        # samples
        sfields = []
        for si in range(9, ncols):
            sv = parts[si]
            vals = sv.split(b':')
            sfields.append(vals)
        keys = fmtv.split(b':')
        # collect per-key values across samples
        for ki, k in enumerate(keys):
            for si in range(len(sfields)):
                if ki < len(sfields[si]):
                    v = sfields[si][ki]
                    fmt_vals[k][v] += 1
        # QUERY = sample 1 (index 1), TRUTH = sample 0
        def getv(si, key):
            try:
                ki = keys.index(key)
            except ValueError:
                return None
            if si < len(sfields) and ki < len(sfields[si]):
                return sfields[si][ki]
            return None
        gtq = getv(1, b'GT') or b'.'
        qqq = getv(1, b'QQ') or b'.'
        biq = getv(1, b'BI') or b'.'
        bvtq = getv(1, b'BVT') or b'.'
        bltq = getv(1, b'BLT') or b'.'
        gtt = getv(0, b'GT') or b'.'
        qqt = getv(0, b'QQ') or b'.'
        reg = None
        bs = None
        for item in infov.split(b';'):
            if item.startswith(b'Regions='): reg = item[8:]
            elif item.startswith(b'BS='): bs = item[3:]
        # QQ
        c = parse_cents(qqq)
        if c is not None:
            qq_cents_hist[c] += 1
            qq_hi_hist[c >> 6] += 1
            qq_lo_hist[c & 63] += 1
            qq_by_gt[gtq][c] += 1
            qq_by_bi[biq][c] += 1
            qq_by_reg[reg][c] += 1
            qq_by_bvt[bvtq][c] += 1
            if qq_prev is not None:
                qq_trans[qq_prev >> 6][c >> 6] += 1
            qq_prev = c
        else:
            qq_raw_noncanon[qqq] += 1
        # GT transition
        if gt_prev is not None:
            gt_trans[gt_prev][gtq] += 1
        gt_prev = gtq
        # POS delta
        if chrom != prev_chrom:
            prev_pos = 0
            prev_chrom = chrom
            prev_cls = 0; prev_cls2 = 0
            prev_regions = None
            prev_refbase = b'?'
        delta = pos - prev_pos
        u = zigzag(delta)
        bl = bit_length(u)
        pos_deltas.append(delta)
        prev_pos = pos
        # regions transition
        if prev_regions is not None and reg is not None:
            regions_trans[prev_regions][reg] += 1
        prev_regions = reg
        # BS delta
        if bs is not None:
            try:
                bsv = int(bs)
                bs_delta_hist[bsv - pos] += 1
            except Exception:
                pass
        # cls transitions
        cls_seq.append(cls)
        # record features (subsample for context studies? keep all compactly)
        records.append((pos, chrom, cls, gtq, c, biq, bvtq, bltq, reg, len(ref), len(alt), len(alts)))
        prev_cls2 = prev_cls
        prev_cls = cls

print(f"records={nrec} header_bytes={hdr_bytes} cols={ncols} time={time.time()-t0:.1f}s")
print(f"qual distinct={len(qual)} top={qual.most_common(5)}")
print(f"filt distinct={len(filt)} top={filt.most_common(5)}")
print(f"fmt distinct={len(fmt)} top={fmt.most_common(5)}")
print(f"info patterns={len(info_pat)} top={info_pat.most_common(5)}")
print(f"info keys={info_keys.most_common(20)}")
print(f"regions distinct={len(regions_vals)} top={regions_vals.most_common(5)}")
for k in fmt_vals:
    print(f"fmt {k.decode()}: distinct={len(fmt_vals[k])} total={sum(fmt_vals[k].values())} top={fmt_vals[k].most_common(8)}")
print(f"nalt={nalt_hist.most_common(8)}")
print(f"ref_len top={ref_len_hist.most_common(10)}")
print(f"alt_len top={alt_len_hist.most_common(10)}")
print(f"snp_ref={snp_ref.most_common()} n_snp={sum(snp_ref.values())} n_indel={nrec-sum(snp_ref.values())}")
for rb, cnt in snp_alt.items():
    tot = sum(cnt.values())
    print(f"  alt|ref={rb}: {[(k.decode(),v, round(v/tot,4)) for k,v in cnt.most_common()]} H={H(cnt):.4f}")
print(f"snp H(ref)={H(snp_ref):.4f} H(alt|ref)={sum(sum(c.values())/sum(snp_ref.values())*H(c) for c in snp_alt.values()):.4f}")
print(f"QQ cents distinct={len(qq_cents_hist)} total={sum(qq_cents_hist.values())} noncanon={qq_raw_noncanon.most_common(5)}")
print(f"QQ H(cents)={H(qq_cents_hist):.4f} H(hi)={H(qq_hi_hist):.4f} H(lo)={H(qq_lo_hist):.4f}")
print(f"QQ top cents={qq_cents_hist.most_common(15)}")
print(f"QQ hi range={min(qq_hi_hist)}..{max(qq_hi_hist)} top={qq_hi_hist.most_common(10)}")
print(f"QQ lo top={qq_lo_hist.most_common(10)}")
# conditional entropies
tot_qq = sum(qq_cents_hist.values())
for name, d in [('gt', qq_by_gt), ('bi', qq_by_bi), ('reg', qq_by_reg), ('bvt', qq_by_bvt)]:
    h = 0.0
    for k, cnt in d.items():
        w = sum(cnt.values()) / tot_qq
        h += w * H(cnt)
    print(f"QQ H(cents|{name})={h:.4f} (nctx={len(d)})")
# POS deltas
pos_h = H(collections.Counter(pos_deltas))
print(f"POS delta distinct={len(set(pos_deltas))} H(delta)={pos_h:.4f} top={collections.Counter(pos_deltas).most_common(15)}")
# entropy of delta bucketed like VCF3
def vcf3_pos_cost(deltas):
    # emulate adaptive TreeModel+BitModel with counts limit 1024? approximate static H(bucket)+extra bits
    pass
# QQ hi transition conditional entropy
tot_trans = sum(sum(c.values()) for c in qq_trans.values())
h = 0.0
for k, c in qq_trans.items():
    h += sum(c.values())/tot_trans * H(c)
print(f"QQ H(hi|prev_hi)={h:.4f} (nprev={len(qq_trans)})")
tot_gt = sum(sum(c.values()) for c in gt_trans.values())
h = 0.0
for k, c in gt_trans.items():
    h += sum(c.values())/tot_gt * H(c)
print(f"GT H(gt|prev_gt)={h:.4f} n={tot_gt} distinct={len(fmt_vals[b'GT'])} top={fmt_vals[b'GT'].most_common(8)}")
tot_r = sum(sum(c.values()) for c in regions_trans.values())
h = 0.0
for k, c in regions_trans.items():
    h += sum(c.values())/tot_r * H(c)
print(f"Regions H(reg|prev)={h:.4f} H(reg)={H(regions_vals):.4f} n={tot_r} distinct={len(regions_vals)}")
print(f"BS delta top={bs_delta_hist.most_common(10)} H={H(bs_delta_hist):.4f} n={sum(bs_delta_hist.values())}")
print(f"total time={time.time()-t0:.1f}s")
