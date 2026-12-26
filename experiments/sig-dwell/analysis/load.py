import numpy as np, struct, sys

def load_ontr(path="/Users/Timothy/ontzip/corpora/signal_subset.ontr"):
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
        pos += ns*2
        reads.append(dict(rid=rid, channel=channel, well=well, pore=pore, endr=endr, forced=forced,
                          read_number=read_number, start_sample=start_sample, offset=offset, scale=scale,
                          med_before=med_before, reserved=reserved, samples=samples, meta=buf[pos-4-ns*2-50:pos-4-ns*2]))
    assert pos == len(buf), (pos, len(buf))
    return reads

if __name__ == "__main__":
    reads = load_ontr()
    tot = sum(len(r["samples"]) for r in reads)
    print("reads", len(reads), "samples", tot, "raw bytes", tot*2)
    lens = np.array([len(r["samples"]) for r in reads])
    print("len min/med/max", lens.min(), np.median(lens), lens.max())
    # per-read sigma from median |diff|
    sig = []
    for r in reads:
        s = r["samples"]
        d = np.diff(s)
        mad = np.median(np.abs(d))
        sig.append(mad / 0.6745 / np.sqrt(2))
    sig = np.array(sig)
    print("sigma robust: min %.2f p10 %.2f med %.2f p90 %.2f max %.2f mean %.2f" % (sig.min(), np.percentile(sig,10), np.median(sig), np.percentile(sig,90), sig.max(), sig.mean()))
    # global diff entropy
    all_d = np.concatenate([np.diff(r["samples"]) for r in reads])
    vals, cnts = np.unique(all_d, return_counts=True)
    p = cnts/cnts.sum()
    print("delta H0 bits", -(p*np.log2(p)).sum())
    # distribution of samples
    all_s = np.concatenate([r["samples"] for r in reads])
    print("sample min/max/mean/std", all_s.min(), all_s.max(), all_s.mean(), all_s.std())
    # kurtosis of diff and of second diff
    d = all_d.astype(np.float64)
    print("diff std %.2f kurt %.3f" % (d.std(), ((d-d.mean())**4).mean()/d.var()**2))
    d2 = np.concatenate([np.diff(r["samples"], n=2) for r in reads]).astype(np.float64)
    print("d2 std %.2f kurt %.3f" % (d2.std(), ((d2-d2.mean())**4).mean()/d2.var()**2))
    # autocorr of diff
    for lag in [1,2,3,4,8]:
        num = 0.0; den = 0.0
        for r in reads:
            dd = np.diff(r["samples"]).astype(np.float64)
            dd -= dd.mean()
            num += (dd[:-lag]*dd[lag:]).sum(); den += (dd*dd).sum()
        print("diff autocorr lag", lag, "%.4f" % (num/den))
