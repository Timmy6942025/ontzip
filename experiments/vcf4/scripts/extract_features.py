#!/usr/bin/env python3
"""Extract compact per-record features from a VCF(.gz) for model analysis.
Writes a .npz feature file (not the VCF) for offline entropy/adaptive simulation."""
import sys, gzip, time, re
import numpy as np

path = sys.argv[1]
outp = sys.argv[2]
t0 = time.time()

def open_any(p):
    if p.endswith('.gz'):
        return gzip.open(p, 'rb')
    return open(p, 'rb')

def parse_cents(v):
    # bytes; canonical decimal with up to 2 frac digits, stripped trailing zeros
    if len(v) == 1 and v[0] == 46:  # '.'
        return -1
    n = len(v)
    dot = v.find(b'.')
    try:
        if dot < 0:
            iv = int(v)
            if iv > 163 or (n > 1 and v[0] == 48):
                return -2
            return iv * 100
        iv = int(v[:dot]) if dot > 0 else -1
        fl = n - dot - 1
        if iv < 0 or iv > 163 or fl < 1 or fl > 2 or (dot > 1 and v[0] == 48):
            return -2
        fv = int(v[dot+1:])
        if fv % 10 == 0:
            return -2
        return iv * 100 + (fv * 10 if fl == 1 else fv)
    except Exception:
        return -2

def gt_class(g):
    if g == b'.': return 0
    if b'/' in g:
        x, y = g.split(b'/', 1)
    elif b'|' in g:
        x, y = g.split(b'|', 1)
    else:
        return 6
    xd = x == b'.'; yd = y == b'.'
    if xd and yd: return 0
    if xd or yd: return 1
    if x == y:
        return 5 if x == b'0' else 2
    if x == b'0' or y == b'0': return 3
    return 4

BI_MAP = {b'.':0, b'ti':1, b'tv':2, b'd1_5':3, b'i1_5':4, b'd6_15':5, b'i6_15':6, b'd16_plus':7, b'i16_plus':8}
TI = {(b'A',b'G'),(b'G',b'A'),(b'C',b'T'),(b'T',b'C')}

def alt_class(ref, alts):
    if len(alts) != 1: return 9
    alt = alts[0]
    if len(ref) == 1 and len(alt) == 1:
        return 1 if (ref, alt) in TI else 2
    d = len(ref) - len(alt)
    if d > 0:
        return 3 if d <= 5 else (5 if d <= 15 else 7)
    if d < 0:
        dd = -d
        return 4 if dd <= 5 else (6 if dd <= 15 else 8)
    return 9
BD_MAP = {b'.':0, b'TP':1, b'UNK':2, b'FP':3, b'FN':4}
BK_MAP = {b'.':0, b'gm':1, b'lm':2, b'am':3}
BVT_MAP = {b'NOCALL':0, b'SNP':1, b'INDEL':2}
BLT_MAP = {b'nocall':0, b'halfcall':1, b'homalt':2, b'het':3, b'hetalt':4, b'homref':5}

pos_l = []; chrom_l = []; cls_l = []; nalt_l = []
regconf_l = []; acls_l = []
gtqid_l = []; gttid_l = []
tbi_l = []; tbd_l = []; tbk_l = []; tbvt_l = []; tblt_l = []
gt_dict = {}
gtq_l = []; gtt_l = []; qqq_l = []; qqt_l = []
biq_l = []; bdq_l = []; bkq_l = []; bvtq_l = []; bltq_l = []
reg_l = []; fmt_l = []; bsdelta_l = []
rlen_l = []; alen_l = []; snpref_l = []; snpalt_l = []
# raw-ish strings for indel analysis later (store only for non-snps: ref/alt pairs? skip here)
reg_map = {}
fmt_map = {}
chrom_map = {}
nrec = 0
hdr_bytes = 0
prev_pos = 0; prev_chrom = -1
prev_bs = 0
BASE = {b'A':0,b'C':1,b'G':2,b'T':3}

with open_any(path) as f:
    for line in f:
        if line[0:1] == b'#':
            hdr_bytes += len(line)
            continue
        nrec += 1
        if (nrec & 0xFFFFF) == 0:
            print(f"  ... {nrec} rec {time.time()-t0:.1f}s", file=sys.stderr)
        p = line.rstrip(b'\n').split(b'\t')
        chrom = p[0]
        cid = chrom_map.get(chrom)
        if cid is None:
            cid = len(chrom_map); chrom_map[chrom] = cid
        pos = int(p[1])
        ref = p[3]; alt = p[4]
        alts = alt.split(b',') if b',' in alt else [alt]
        nalt = len(alts)
        rl = len(ref); al = len(alts[0])
        is_snp = (rl == 1 and nalt == 1 and al == 1 and ref in BASE and alts[0] in BASE)
        if is_snp:
            rc = BASE[ref]; ac = BASE[alts[0]]
        else:
            rc = 4; ac = 4
        # INFO: BS=...;Regions=...
        info = p[7]
        bs = None; reg = None
        for item in info.split(b';'):
            if item.startswith(b'BS='):
                bs = item[3:]
            elif item.startswith(b'Regions='):
                reg = item[8:]
        if bs is not None:
            try:
                bsv = int(bs)
                bsdelta = bsv - pos
            except Exception:
                bsdelta = 0
        else:
            bsdelta = 0
        if reg is None:
            reg = b''
        rid = reg_map.get(reg)
        if rid is None:
            rid = len(reg_map); reg_map[reg] = rid
        # FORMAT + samples
        fmt = p[8]
        fid = fmt_map.get(fmt)
        if fid is None:
            fid = len(fmt_map); fmt_map[fmt] = fid
        keys = fmt.split(b':')
        s0 = p[9].split(b':') if len(p) > 9 else []
        s1 = p[10].split(b':') if len(p) > 10 else []
        # map key -> value for each sample
        def field(s, key):
            try:
                ki = keys.index(key)
            except ValueError:
                return None
            return s[ki] if ki < len(s) else None
        gtq = field(s1, b'GT') or b'.'
        gtt = field(s0, b'GT') or b'.'
        qqv = field(s1, b'QQ')
        qtv = field(s0, b'QQ')
        qqq = parse_cents(qqv) if qqv is not None else -1
        qqt = parse_cents(qtv) if qtv is not None else -1
        # GT dict ids in exact VCF3 order (sample0 then sample1 per record)
        for gv in (gtt, gtq):
            if gv not in gt_dict:
                if len(gt_dict) < 31:
                    gt_dict[gv] = len(gt_dict)
                else:
                    gt_dict[gv] = 31
        gttid_l.append(gt_dict[gtt]); gtqid_l.append(gt_dict[gtq])
        tbi = BI_MAP.get(field(s0, b'BI'), 9)
        tbd = BD_MAP.get(field(s0, b'BD'), 5)
        tbk = BK_MAP.get(field(s0, b'BK'), 4)
        tbvt = BVT_MAP.get(field(s0, b'BVT'), 3)
        tblt = BLT_MAP.get(field(s0, b'BLT'), 6)
        tbi_l.append(tbi); tbd_l.append(tbd); tbk_l.append(tbk); tbvt_l.append(tbvt); tblt_l.append(tblt)
        regconf_l.append(1 if b'CONF' in reg else 0)
        acls_l.append(alt_class(ref, alts))
        bi = BI_MAP.get(field(s1, b'BI'), 9)
        bd = BD_MAP.get(field(s1, b'BD'), 5)
        bk = BK_MAP.get(field(s1, b'BK'), 4)
        bvt = BVT_MAP.get(field(s1, b'BVT'), 3)
        blt = BLT_MAP.get(field(s1, b'BLT'), 6)
        pos_l.append(pos); chrom_l.append(cid); cls_l.append(0 if is_snp else 1); nalt_l.append(nalt)
        gtq_l.append(gt_class(gtq)); gtt_l.append(gt_class(gtt))
        qqq_l.append(qqq); qqt_l.append(qqt)
        biq_l.append(bi); bdq_l.append(bd); bkq_l.append(bk); bvtq_l.append(bvt); bltq_l.append(blt)
        reg_l.append(rid); fmt_l.append(fid); bsdelta_l.append(bsdelta)
        rlen_l.append(min(rl, 65535)); alen_l.append(min(al, 65535))
        snpref_l.append(rc); snpalt_l.append(ac)

print(f"records={nrec} header_bytes={hdr_bytes} chroms={len(chrom_map)} regs={len(reg_map)} fmts={len(fmt_map)} time={time.time()-t0:.1f}s", file=sys.stderr)
np.savez(outp,
    pos=np.array(pos_l, dtype=np.int32), chrom=np.array(chrom_l, dtype=np.int16),
    cls=np.array(cls_l, dtype=np.uint8), nalt=np.array(nalt_l, dtype=np.uint8),
    gtq=np.array(gtq_l, dtype=np.uint8), gtt=np.array(gtt_l, dtype=np.uint8),
    qqq=np.array(qqq_l, dtype=np.int32), qqt=np.array(qqt_l, dtype=np.int32),
    bi=np.array(biq_l, dtype=np.uint8), bd=np.array(bdq_l, dtype=np.uint8),
    bk=np.array(bkq_l, dtype=np.uint8), bvt=np.array(bvtq_l, dtype=np.uint8),
    blt=np.array(bltq_l, dtype=np.uint8), reg=np.array(reg_l, dtype=np.uint16),
    fmt=np.array(fmt_l, dtype=np.uint8), bsdelta=np.array(bsdelta_l, dtype=np.int32),
    rlen=np.array(rlen_l, dtype=np.uint16), alen=np.array(alen_l, dtype=np.uint16),
    snpref=np.array(snpref_l, dtype=np.uint8), snpalt=np.array(snpalt_l, dtype=np.uint8),
    regconf=np.array(regconf_l, dtype=np.uint8), acls=np.array(acls_l, dtype=np.uint8),
    gtqid=np.array(gtqid_l, dtype=np.uint8), gttid=np.array(gttid_l, dtype=np.uint8),
    tbi=np.array(tbi_l, dtype=np.uint8), tbd=np.array(tbd_l, dtype=np.uint8),
    tbk=np.array(tbk_l, dtype=np.uint8), tbvt=np.array(tbvt_l, dtype=np.uint8),
    tblt=np.array(tblt_l, dtype=np.uint8))
print(f"saved {outp} time={time.time()-t0:.1f}s", file=sys.stderr)
