import numpy as np, sys
sys.path.insert(0, '.')
from load import load_ontr
reads = load_ontr()
# high-pass residual r_t = x_t - (x_{t-1}+x_{t+1})/2, variance 1.5 sigma^2 for white noise
all_r = []
sig_est = []
for rd in reads:
    s = rd["samples"].astype(np.float64)
    r = s[1:-1] - 0.5*(s[:-2] + s[2:])
    all_r.append(r)
    # robust sigma from central quantile: median |r| / 0.6745 / sqrt(1.5)
    sig_est.append(np.median(np.abs(r)) / 0.6745 / np.sqrt(1.5))
r = np.concatenate(all_r)
sig_est = np.array(sig_est)
print("sigma from highpass: min %.2f p10 %.2f med %.2f p90 %.2f max %.2f mean %.2f" % (sig_est.min(), np.percentile(sig_est,10), np.median(sig_est), np.percentile(sig_est,90), sig_est.max(), sig_est.mean()))
# histogram of r in central range
h, edges = np.histogram(r, bins=np.arange(-60.5, 61.5, 1.0))
p = h / h.sum()
nz = p > 0
H = -(p[nz]*np.log2(p[nz])).sum()
print("r histogram (|r|<=60) mass %.4f, entropy of r (bits) %.4f; for Gaussian sigma=%.2f, H(r)=%.4f" % (h.sum()/len(r), H, np.median(sig_est), 0.5*np.log2(2*np.pi*np.e*1.5*np.median(sig_est)**2)))
# kurtosis of central part
mask = np.abs(r) < 50
rc = r[mask]
print("central |r|<50: n=%d std=%.3f kurt=%.3f" % (mask.sum(), rc.std(), ((rc-rc.mean())**4).mean()/rc.var()**2))
# print histogram around 0
for i in range(35, 66):
    print("%4d %8d %.5f" % (edges[i], h[i], p[i]))
# autocorrelation of highpass residual
for lag in [1,2,3,4]:
    num = 0.0; den = 0.0
    for rd in reads:
        s = rd["samples"].astype(np.float64)
        rr = s[1:-1] - 0.5*(s[:-2] + s[2:])
        rr = rr[np.abs(rr) < 50]
        num += (rr[:-lag]*rr[lag:]).sum(); den += (rr*rr).sum()
    print("highpass residual autocorr lag", lag, "%.4f" % (num/den))
