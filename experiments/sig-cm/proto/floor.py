import numpy as np, sys
sys.path.insert(0, "/Users/Timothy/ontzip/experiments/sig-dwell/analysis")
from load import load_ontr
reads = load_ontr()
tot = sum(len(r["samples"]) for r in reads)
# metadata
chans = [r["channel"] for r in reads]; wells = [r["well"] for r in reads]
print("unique channels", len(set(chans)), "unique wells", len(set(wells)))
from collections import Counter
cc = Counter(chans)
print("channel multiplicity top", cc.most_common(5))
# per-read robust sigma from median |d2| (sigma = med|d2| / (0.6745*sqrt(6)))
sig_d2 = []
for r in reads:
    s = r["samples"].astype(np.float64)
    d2 = np.diff(s, n=2)
    med = np.median(np.abs(d2))
    sig_d2.append(med / (0.6745 * np.sqrt(6.0)))
sig_d2 = np.array(sig_d2)
print("sigma(d2) min/p10/med/p90/max/mean", sig_d2.min(), np.percentile(sig_d2,10), np.median(sig_d2), np.percentile(sig_d2,90), sig_d2.max(), sig_d2.mean())
# weighted Gaussian noise entropy
lens = np.array([len(r["samples"]) for r in reads], dtype=np.float64)
h_gauss = 0.5 * np.log2(2 * np.pi * np.e * sig_d2**2)
print("weighted Gaussian noise entropy bits/sample: %.4f" % ((h_gauss * lens).sum() / lens.sum()))
print("unweighted mean h_gauss: %.4f" % h_gauss.mean())
# per-read empirical entropy of d2? no. Estimate noise from quiet windows: 16-sample windows with smallest std
# For each read, compute rolling 16-sample std via stride 8, take p10 and p50
p10s = []; p50s = []
for r in reads:
    s = r["samples"].astype(np.float64)
    n = len(s) // 16
    w = s[:n*16].reshape(n, 16)
    std = w.std(axis=1)
    p10s.append(np.percentile(std, 10)); p50s.append(np.percentile(std, 50))
p10s = np.array(p10s); p50s = np.array(p50s)
print("window16 std p10 per read: med %.2f, p50 per read: med %.2f" % (np.median(p10s), np.median(p50s)))
# quiet-window entropy: for windows with std < 10, compute residual after subtracting window mean, empirical entropy
res = []
for r in reads:
    s = r["samples"].astype(np.float64)
    n = len(s) // 16
    w = s[:n*16].reshape(n, 16)
    std = w.std(axis=1)
    quiet = w[std < 10.0]
    if len(quiet):
        rr = np.rint(quiet - quiet.mean(axis=1, keepdims=True)).astype(np.int32).ravel()
        res.append(rr)
if res:
    rr = np.concatenate(res)
    vals, cnts = np.unique(rr, return_counts=True)
    p = cnts / cnts.sum()
    print("quiet windows (std<10) n=%d empirical H0=%.4f bits, std=%.2f" % (len(rr), -(p*np.log2(p)).sum(), rr.std()))
# fraction of samples in quiet windows (std<10, <12, <15)
for th in [8, 10, 12, 15]:
    frac = 0; cnt = 0
    for r in reads:
        s = r["samples"].astype(np.float64)
        n = len(s) // 16
        w = s[:n*16].reshape(n, 16)
        std = w.std(axis=1)
        frac += (std < th).sum() * 16; cnt += n * 16
    print("fraction samples in 16-windows std<%d: %.3f" % (th, frac / cnt))
