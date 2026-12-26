import numpy as np, struct, sys, hashlib
from collections import Counter, defaultdict

PATH = "/Users/Timothy/ontzip/corpora/signal_subset.ontr"

def load_ontr(path=PATH):
    buf = open(path, "rb").read()
    assert buf[:4] == b"ONTR"
    ver, n_reads = struct.unpack_from("<IQ", buf, 4)
    pos = 16
    reads = []
    for r in range(n_reads):
        rid = buf[pos:pos+16]; pos += 16
        channel, well, pore, endr, forced = struct.unpack_from("<HBBBB", buf, pos); pos += 6
        read_number, start_sample = struct.unpack_from("<iq", buf, pos); pos += 12
        offset, scale, med_before, reserved = struct.unpack_from("<ffff", buf, pos); pos += 16
        ns, = struct.unpack_from("<I", buf, pos); pos += 4
        samples = np.frombuffer(buf, dtype="<i2", count=ns, offset=pos).astype(np.int32)
        pos += ns * 2
        reads.append(dict(rid=rid, channel=channel, well=well, pore=pore, endr=endr, forced=forced,
                          read_number=read_number, start_sample=start_sample, offset=offset, scale=scale,
                          med_before=med_before, reserved=reserved, samples=samples))
    assert pos == len(buf), (pos, len(buf))
    return reads

def main():
    reads = load_ontr()
    n = len(reads)
    tot = sum(len(r["samples"]) for r in reads)
    print("reads", n, "samples", tot, "raw bytes", tot * 2)
    lens = np.array([len(r["samples"]) for r in reads])
    print("len min/p10/p50/p90/max/mean", lens.min(), np.percentile(lens, 10), np.median(lens), np.percentile(lens, 90), lens.max(), lens.mean())

    # metadata
    for k in ["channel", "well", "pore", "endr", "forced", "read_number", "start_sample", "offset", "scale", "med_before", "reserved"]:
        vals = [r[k] for r in reads]
        u = sorted(set(vals))
        print(f"META {k}: n_unique={len(u)} min={min(vals)} max={max(vals)} sample={vals[:6]}")
    ch = Counter(r["channel"] for r in reads)
    print("channels: unique", len(ch), "reads/channel hist", Counter(ch.values()))
    print("channel list sorted:", sorted(ch.items())[:20], "...")
    wells = Counter(r["well"] for r in reads)
    print("wells:", sorted(wells.items()))
    pores = Counter(r["pore"] for r in reads)
    print("pore types:", pores)
    endrs = Counter(r["endr"] for r in reads)
    print("end reasons:", endrs)
    # start_sample ordering
    ss = np.array([r["start_sample"] for r in reads], dtype=np.int64)
    print("start_sample sorted?", np.all(np.diff(ss) >= 0), "min/max", ss.min(), ss.max())
    # offset/scale relation to samples
    offs = np.array([r["offset"] for r in reads]); scs = np.array([r["scale"] for r in reads])
    print("offset unique", np.unique(offs)[:10], "scale unique", np.unique(scs)[:10])
    # check if sample = round(raw*scale + offset)? just report correlation of sample mean with offset/scale
    means = np.array([r["samples"].mean() for r in reads])
    print("corr(mean, offset)=%.4f corr(mean, scale)=%.4f corr(mean, med_before)=%.4f" % (
        np.corrcoef(means, offs)[0, 1], np.corrcoef(means, scs)[0, 1],
        np.corrcoef(means, [r["med_before"] for r in reads])[0, 1]))

    # duplicate reads
    hashes = [hashlib.sha256(r["samples"].tobytes()).hexdigest()[:16] for r in reads]
    print("duplicate sample hashes:", len(hashes) - len(set(hashes)))

    # global sample stats
    all_s = np.concatenate([r["samples"] for r in reads])
    print("sample min/max/mean/std", all_s.min(), all_s.max(), all_s.mean(), all_s.std())
    u, c = np.unique(all_s, return_counts=True)
    print("unique sample values:", len(u), "range span", all_s.max() - all_s.min() + 1, "missing codes", (all_s.max() - all_s.min() + 1) - len(u))
    # parity / mod
    for m in [2, 4, 8, 16, 32]:
        h = np.bincount(all_s % m, minlength=m)
        p = h / h.sum()
        H = -(p[p > 0] * np.log2(p[p > 0])).sum()
        print(f"mod {m}: counts={h.tolist()} H={H:.4f} (uniform={np.log2(m):.4f}) chi2={(h - h.mean())**2/h.mean()}")
    # LSB distribution by magnitude
    abs_s = np.abs(all_s)
    for lo, hi in [(0, 100), (100, 200), (200, 400), (400, 800), (800, 1600)]:
        m = (abs_s >= lo) & (abs_s < hi)
        if m.sum() > 0:
            lsb = all_s[m] & 1
            print(f"|x| in [{lo},{hi}): n={m.sum()} even_frac={1-lsb.mean():.4f}")
    # check quantization: gcd of differences? distribution of values mod 2/4/8 within a read
    # per-read stats
    sig_d2 = []; sig_d1 = []; rmean = []; rstd = []; rmin = []; rmax = []
    for r in reads:
        s = r["samples"]
        d2 = np.diff(s, n=2)
        med = np.median(np.abs(d2))
        sig_d2.append(med / 0.6745 / np.sqrt(6))
        d1 = np.diff(s)
        sig_d1.append(np.median(np.abs(d1)) / 0.6745 / np.sqrt(2))
        rmean.append(s.mean()); rstd.append(s.std()); rmin.append(s.min()); rmax.append(s.max())
    sig_d2 = np.array(sig_d2); sig_d1 = np.array(sig_d1)
    print("per-read sigma(d2 robust): min %.2f p10 %.2f p25 %.2f med %.2f p75 %.2f p90 %.2f max %.2f mean %.2f" % (
        sig_d2.min(), *np.percentile(sig_d2, [10, 25, 50, 75, 90]), sig_d2.max(), sig_d2.mean()))
    print("per-read sigma(d1 robust): min %.2f p10 %.2f p25 %.2f med %.2f p75 %.2f p90 %.2f max %.2f mean %.2f" % (
        sig_d1.min(), *np.percentile(sig_d1, [10, 25, 50, 75, 90]), sig_d1.max(), sig_d1.mean()))
    print("per-read std: min %.2f med %.2f max %.2f; mean range [%d,%d]" % (min(rstd), np.median(rstd), max(rstd), min(rmin), max(rmax)))
    # correlation of per-read sigma with metadata
    chans = np.array([r["channel"] for r in reads], dtype=np.float64)
    print("corr(sigma, channel)=%.4f corr(sigma, len)=%.4f corr(sigma, mean)=%.4f corr(sigma, std)=%.4f" % (
        np.corrcoef(sig_d2, chans)[0, 1], np.corrcoef(sig_d2, lens)[0, 1],
        np.corrcoef(sig_d2, rmean)[0, 1], np.corrcoef(sig_d2, rstd)[0, 1]))
    # per-channel sigma if multiple reads
    by_ch = defaultdict(list)
    for i, r in enumerate(reads):
        by_ch[r["channel"]].append(sig_d2[i])
    multi = {k: v for k, v in by_ch.items() if len(v) > 1}
    print("channels with >1 read:", len(multi), "max reads/channel", max(len(v) for v in by_ch.values()))
    for k, v in list(multi.items())[:10]:
        print("  channel", k, "n", len(v), "sigmas", np.round(v, 2).tolist())
    # per-well sigma
    by_well = defaultdict(list)
    for i, r in enumerate(reads):
        by_well[r["well"]].append(sig_d2[i])
    print("per-well sigma:", {k: (len(v), round(float(np.mean(v)), 2)) for k, v in sorted(by_well.items())})
    # per-pore-type sigma
    by_pore = defaultdict(list)
    for i, r in enumerate(reads):
        by_pore[r["pore"]].append(sig_d2[i])
    print("per-pore sigma:", {k: (len(v), round(float(np.mean(v)), 2)) for k, v in sorted(by_pore.items())})
    # sigma vs read_number / start_sample
    rn = np.array([r["read_number"] for r in reads], dtype=np.float64)
    print("corr(sigma, read_number)=%.4f corr(sigma, start_sample)=%.4f" % (
        np.corrcoef(sig_d2, rn)[0, 1], np.corrcoef(sig_d2, ss.astype(float))[0, 1]))
    # per-read parity
    even_fracs = np.array([(r["samples"] & 1).mean() for r in reads])
    print("per-read even frac: min %.4f med %.4f max %.4f" % (even_fracs.min(), np.median(even_fracs), even_fracs.max()))
    # check if any read has all even or all odd
    print("reads with even frac >0.55 or <0.45:", int(((even_fracs > 0.55) | (even_fracs < 0.45)).sum()))
    # sample value histogram top 20
    top = np.argsort(c)[-20:][::-1]
    print("top values:", [(int(u[i]), int(c[i])) for i in top])
    # check clipping at int16 bounds
    print("count at -32768:", int((all_s == -32768).sum()), "at 32767:", int((all_s == 32767).sum()))

if __name__ == "__main__":
    main()
