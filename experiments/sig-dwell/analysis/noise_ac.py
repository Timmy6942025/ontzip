import numpy as np, sys
sys.path.insert(0, '.')
from load import load_ontr
reads = load_ontr()
# Find flat windows: 64-sample windows with range <= 45 (quiet dwells), compute autocorr of x - window mean
maxlag = 12
num = np.zeros(maxlag+1); den = 0.0; nwin = 0; npts = 0
# also compute for all samples using local mean over 64 excluding? Let's do flat windows first.
for rd in reads:
    x = rd["samples"].astype(np.float64)
    n = len(x)
    # sliding range via stride tricks on 64-sample windows, step 16
    for i in range(0, n-64, 16):
        w = x[i:i+64]
        if w.max() - w.min() <= 45:
            r = w - w.mean()
            den += (r*r).sum()
            for lag in range(1, maxlag+1):
                num[lag] += (r[:-lag]*r[lag:]).sum()
            nwin += 1; npts += 64
print("flat windows (range<=45): nwin=%d npts=%d" % (nwin, npts))
print("autocorr:", [round(num[l]/den, 4) for l in range(1, maxlag+1)])
# also all windows with range <= 80
num2 = np.zeros(maxlag+1); den2 = 0.0; nwin2 = 0
for rd in reads:
    x = rd["samples"].astype(np.float64)
    n = len(x)
    for i in range(0, n-64, 16):
        w = x[i:i+64]
        if w.max() - w.min() <= 80:
            r = w - w.mean()
            den2 += (r*r).sum()
            for lag in range(1, maxlag+1):
                num2[lag] += (r[:-lag]*r[lag:]).sum()
            nwin2 += 1
print("windows range<=80: nwin=%d autocorr:" % nwin2, [round(num2[l]/den2, 4) for l in range(1, maxlag+1)])
# Estimate AR coefficients from autocorrelation (Yule-Walker) for flat windows
ac = np.array([1.0] + [num[l]/den for l in range(1, maxlag+1)])
for p in [1,2,3,4,6,8]:
    R = np.array([[ac[abs(i-j)] for j in range(p)] for i in range(p)])
    r = ac[1:p+1]
    a = np.linalg.solve(R, r)
    # innovation variance fraction = 1 - a.r
    frac = 1 - a @ r
    print("AR(%d) coefs %s, innovation var frac %.4f, bits saved %.4f" % (p, np.round(a, 4), frac, 0.5*np.log2(1/frac)))
