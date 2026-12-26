import numpy as np, sys
sys.path.insert(0, '.')
from load import load_ontr
reads = load_ontr()
stds = []; means = []
# use 32-sample windows with range <= 50 (flat), step 8
for rd in reads:
    x = rd["samples"].astype(np.float64)
    n = len(x)
    # vectorized: reshape into non-overlapping 32-sample blocks
    m = n // 32
    w = x[:m*32].reshape(m, 32)
    rng = w.max(axis=1) - w.min(axis=1)
    ok = rng <= 50
    if ok.any():
        ww = w[ok]
        stds.append(ww.std(axis=1))
        means.append(ww.mean(axis=1))
stds = np.concatenate(stds); means = np.concatenate(means)
print("flat 32-sample blocks (range<=50): n=%d (%.1f%% of blocks)" % (len(stds), 100*len(stds)/(sum(len(r['samples']) for r in reads)//32)))
print("std percentiles: p1 %.2f p5 %.2f p10 %.2f p25 %.2f p50 %.2f p75 %.2f p90 %.2f p95 %.2f p99 %.2f" % tuple(np.percentile(stds, [1,5,10,25,50,75,90,95,99])))
print("mean std %.2f, mean log2 std %.3f -> avg Gaussian entropy %.3f bits" % (stds.mean(), np.log2(stds).mean(), 2.0471 + np.log2(stds).mean()))
# correlation of std with level
print("corr(std, mean) = %.4f" % np.corrcoef(stds, means)[0,1])
# histogram of std
h, e = np.histogram(stds, bins=np.arange(0, 40, 2))
for i in range(len(h)):
    print("%2d-%2d: %6d (%.2f%%)" % (e[i], e[i+1], h[i], 100*h[i]/len(stds)))
# entropy of residual in flat blocks: subtract block mean, histogram
# collect residuals from blocks with std < 12
res = []
for rd in reads:
    x = rd["samples"].astype(np.float64)
    n = len(x); m = n // 32
    w = x[:m*32].reshape(m, 32)
    rng = w.max(axis=1) - w.min(axis=1)
    ok = (rng <= 50)
    if ok.any():
        ww = w[ok]
        rr = ww - ww.mean(axis=1, keepdims=True)
        res.append(rr.ravel())
res = np.concatenate(res)
# histogram with bin 1
vals, cnts = np.unique(np.round(res).astype(int), return_counts=True)
p = cnts/cnts.sum()
H = -(p*np.log2(p)).sum()
print("flat-block residual: n=%d std=%.3f kurt=%.3f H0(integer)=%.4f bits, Gaussian at std=%.4f" % (len(res), res.std(), ((res-res.mean())**4).mean()/res.var()**2, H, 0.5*np.log2(2*np.pi*np.e*res.var())))
