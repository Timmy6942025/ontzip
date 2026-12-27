#!/usr/bin/env python3
"""Held-out context-entropy analysis for VCF1 fields (QQ and POS delta).

Streams the first 500k records of corpora/wave2/giab_hg001_happy.vcf.gz (no
decompressed file written), splits train/test 50/50, and evaluates richer
contexts with add-alpha smoothing/backoff against VCF1's current contexts.
"""
import collections, gzip, math, sys

VCF = "<repo>/corpora/wave2/giab_hg001_happy.vcf.gz"
NMAX = 500000

def ids(vals):
    m = {}; out = []
    for v in vals:
        if v not in m: m[v] = len(m)
        out.append(m[v])
    return out

def load():
    rows = []
    with gzip.open(VCF, "rt") as f:
        for line in f:
            if line.startswith("#"): continue
            p = line.rstrip("\n").split("\t")
            if len(p) < 11: continue
            d = dict(kv.split("=", 1) for kv in p[7].split(";") if "=" in kv)
            rec = dict(zip(p[8].split(":"), p[10].split(":")))
            rows.append((p[0], int(p[1]), p[3], p[4], d.get("Regions", ""),
                         rec.get("GT", "."), rec.get("QQ", "."), rec.get("BD", "."),
                         rec.get("BK", "."), rec.get("BI", ".")))
            if len(rows) >= NMAX: break
    return rows

def qq_cents(v):
    if "." in v:
        ip, fp = v.split("."); return int(ip) * 100 + int((fp + "00")[:2])
    return int(v) * 100

def main():
    rows = load(); n = len(rows)
    gt = ids([r[5] for r in rows]); bd = ids([r[7] for r in rows]); bk = ids([r[8] for r in rows]); bi = ids([r[9] for r in rows])
    hi = [qq_cents(r[6]) >> 6 for r in rows]; lo = [qq_cents(r[6]) & 63 for r in rows]
    qctx = [f"{min(a,3)},{min(c,3)},{min(d,3)}" for a, c, d in zip(gt, bd, bk)]
    prevh = [-1] + hi[:-1]
    split = n // 2
    def heldout(ctxs, alpha=8.0):
        fine = collections.defaultdict(collections.Counter); back = collections.defaultdict(collections.Counter)
        for i in range(split):
            fine[ctxs[i]][hi[i]] += 1; back[qctx[i]][hi[i]] += 1
        bits = 0.0
        for i in range(split, n):
            c = fine.get(ctxs[i]); tot = sum(c.values()) if c else 0
            b = back.get(qctx[i]); btot = sum(b.values()) if b else 0
            pb = ((b[hi[i]] if b else 0) + 1.0) / (btot + 1024.0)
            p = ((c[hi[i]] if c else 0) + alpha * pb) / (tot + alpha)
            bits += -math.log2(p)
        return bits / (n - split)
    print(f"records {n} (train {split} / test {n-split})")
    print(f"QQ hi VCF1 qctx(GT,BD,BK)          : {heldout(qctx):.4f} bits")
    print(f"QQ hi qctx+BI                      : {heldout([a+'|'+str(x) for a,x in zip(qctx,bi)]):.4f} bits")
    print(f"QQ hi qctx+prevhi_b8               : {heldout([a+'|'+str(min(x//8,15) if x>=0 else 16) for a,x in zip(qctx,prevh)]):.4f} bits")
    print(f"QQ hi qctx+prevhi_b8+BI            : {heldout([a+'|'+str(min(x//8,15) if x>=0 else 16)+'|'+str(y) for a,x,y in zip(qctx,prevh,bi)]):.4f} bits")
    # POS delta held-out (bucket + extra bits)
    delta = []; prev_pos = 0; prev_chrom = None
    for r in rows:
        if r[0] != prev_chrom: prev_pos = 0; prev_chrom = r[0]
        delta.append(r[1] - prev_pos); prev_pos = r[1]
    u = [2*d if d >= 0 else -2*d-1 for d in delta]; b = [x.bit_length() for x in u]
    prevb = [0] + b[:-1]; prev2b = [0, 0] + b[:-2]; reg = [r[4] for r in rows]
    def pos_eval(ctxs, alpha=4.0):
        cnt = collections.defaultdict(collections.Counter)
        for i in range(split): cnt[ctxs[i]][b[i]] += 1
        bits = 0.0
        for i in range(split, n):
            c = cnt.get(ctxs[i]); tot = sum(c.values()) if c else 0
            p = ((c[b[i]] if c else 0) + alpha/33.0) / (tot + alpha)
            bits += -math.log2(p)
        # extra bits with (ctx, bucket, bitpos)
        ec = collections.defaultdict(lambda: [0, 0])
        for i in range(split):
            bk_ = b[i]
            if bk_ < 2: continue
            eb = bk_ - 1; extra = u[i] - (1 << (bk_ - 1))
            for j in range(eb):
                bit = (extra >> (eb - 1 - j)) & 1; ec[(ctxs[i], bk_, j)][bit] += 1
        for i in range(split, n):
            bk_ = b[i]
            if bk_ < 2: continue
            eb = bk_ - 1; extra = u[i] - (1 << (bk_ - 1))
            for j in range(eb):
                bit = (extra >> (eb - 1 - j)) & 1; c = ec.get((ctxs[i], bk_, j)); n0, n1 = c if c else (0, 0)
                p = ((n1 if bit else n0) + 1.0) / (n0 + n1 + 2.0)
                bits += -math.log2(p)
        return bits / (n - split)
    print(f"POS VCF1 ctx min(prevb,7)          : {pos_eval([min(x,7) for x in prevb]):.4f} bits")
    print(f"POS ctx (prevb,prev2b)             : {pos_eval([(min(a,7),min(c,7)) for a,c in zip(prevb,prev2b)]):.4f} bits")
    print(f"POS ctx (prevb,region)             : {pos_eval([(min(a,7),r) for a,r in zip(prevb,reg)]):.4f} bits")

if __name__ == "__main__":
    main()
