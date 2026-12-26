import numpy as np, sys
sys.path.insert(0, "/Users/Timothy/ontzip/experiments/sig-dwell/analysis")
from load import load_ontr
reads = load_ontr()
tot = sum(len(r["samples"]) for r in reads)
# local noise: 16-sample windows, linear detrend, residual std (bias corrected), weighted entropy
h_sum = 0.0; n_sum = 0
stds = []
for r in reads:
    s = r["samples"].astype(np.float64)
    n = len(s) // 16
    w = s[:n*16].reshape(n, 16)
    t = np.arange(16, dtype=np.float64)
    t = t - t.mean()
    # linear fit per window
    slope = (w * t).sum(axis=1) / (t*t).sum()
    intercept = w.mean(axis=1)
    fit = intercept[:, None] + slope[:, None] * t[None, :]
    res = w - fit
    var = (res * res).sum(axis=1) / 14.0  # unbiased for 2 params
    std = np.sqrt(var)
    stds.append(std)
    # floor at small sigma to avoid log(0)
    sig = np.maximum(std, 0.5)
    h = 0.5 * np.log2(2 * np.pi * np.e * sig * sig)
    h_sum += h.sum() * 16; n_sum += n * 16
stds = np.concatenate(stds)
print("local detrended std percentiles: p5 %.2f p10 %.2f p25 %.2f p50 %.2f p75 %.2f p90 %.2f p95 %.2f" % tuple(np.percentile(stds, [5,10,25,50,75,90,95])))
print("weighted local Gaussian entropy bits/sample: %.4f" % (h_sum / n_sum))
# empirical entropy of detrended residuals in quiet windows (std < 10)
res_all = []
for r in reads:
    s = r["samples"].astype(np.float64)
    n = len(s) // 16
    w = s[:n*16].reshape(n, 16)
    t = np.arange(16, dtype=np.float64); t = t - t.mean()
    slope = (w * t).sum(axis=1) / (t*t).sum()
    fit = w.mean(axis=1)[:, None] + slope[:, None] * t[None, :]
    res = w - fit
    std = np.sqrt((res*res).sum(axis=1) / 14.0)
    q = res[std < 10.0]
    if len(q): res_all.append(np.rint(q).astype(np.int32).ravel())
rr = np.concatenate(res_all)
vals, cnts = np.unique(rr, return_counts=True); p = cnts / cnts.sum()
print("quiet detrended windows (std<10) n=%d H0=%.4f std=%.2f" % (len(rr), -(p*np.log2(p)).sum(), rr.std()))
# fraction of samples with local std < 10, < 12, < 15
for th in [8, 10, 12, 15]:
    print("frac local std<%d: %.3f" % (th, (stds < th).mean()))
