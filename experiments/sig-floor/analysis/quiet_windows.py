import numpy as np, sys
sys.path.insert(0, ".")
from meta_quant import load_ontr

reads = load_ontr()
# find quiet windows of length 64 with range <= 15 and print a few
found = 0
for ri, r in enumerate(reads):
    s = r["samples"]; n = len(s)
    for i in range(0, n - 64, 8):
        w = s[i:i+64]
        if w.max() - w.min() <= 15:
            print(f"read {ri} pos {i} mean {w.mean():.2f} min {w.min()} max {w.max()} range {w.max()-w.min()}")
            print("  seq:", w[:64].tolist())
            uu, cc = np.unique(w, return_counts=True)
            print("  hist:", list(zip(uu.tolist(), cc.tolist())))
            found += 1
            if found >= 8: break
    if found >= 8: break

# collect all quiet windows (range <= 15) and compute residual stats
res = []
for r in reads:
    s = r["samples"]; n = len(s)
    m = n // 32
    w = s[:m*32].reshape(m, 32)
    rng = w.max(axis=1) - w.min(axis=1)
    ok = rng <= 15
    if ok.any():
        ww = w[ok].astype(np.float64)
        rr = ww - ww.mean(axis=1, keepdims=True)
        res.append(rr.ravel())
res = np.concatenate(res)
print("quiet windows (32, range<=15): n=%d std=%.3f kurt=%.3f skew=%.3f" % (
    len(res), res.std(), ((res-res.mean())**4).mean()/res.var()**2, ((res-res.mean())**3).mean()/res.std()**3))
# histogram of rounded residuals
rr = np.round(res).astype(int)
uu, cc = np.unique(rr, return_counts=True)
p = cc / cc.sum()
H = -(p * np.log2(p)).sum()
print("rounded residual H0=%.4f bits, Gaussian at std=%.4f" % (H, 0.5*np.log2(2*np.pi*np.e*res.var())))
print("residual hist (-20..20):", [(int(u), int(c)) for u, c in zip(uu, cc) if -20 <= u <= 20])
# mod 8 of rounded residual
for mod in [2, 4, 8, 16]:
    h = np.bincount(rr % mod, minlength=mod)
    print(f"residual mod {mod}: {h.tolist()} H={-(lambda p: (p[p>0]*np.log2(p[p>0])).sum())(h/h.sum()):.4f}")
# autocorrelation of residuals within quiet windows (per window demeaned)
maxlag = 16
num = np.zeros(maxlag+1); den = 0.0; cnt = 0
for r in reads:
    s = r["samples"]; n = len(s)
    m = n // 32
    w = s[:m*32].reshape(m, 32)
    rng = w.max(axis=1) - w.min(axis=1)
    ok = rng <= 15
    if ok.any():
        ww = w[ok].astype(np.float64)
        rr = ww - ww.mean(axis=1, keepdims=True)
        den += (rr*rr).sum()
        for lag in range(1, maxlag+1):
            num[lag] += (rr[:, :-lag] * rr[:, lag:]).sum()
        cnt += ok.sum()
print("quiet window autocorr lags 1..16:", [round(num[l]/den, 4) for l in range(1, maxlag+1)])
# AR fit on quiet windows
ac = np.array([1.0] + [num[l]/den for l in range(1, maxlag+1)])
for p in [1,2,3,4,6,8,12,16]:
    R = np.array([[ac[abs(i-j)] for j in range(p)] for i in range(p)])
    rv = ac[1:p+1]
    a = np.linalg.solve(R, rv)
    frac = 1 - a @ rv
    print("AR(%d) coefs %s innovation var frac %.4f bits saved %.4f" % (p, np.round(a, 4), frac, 0.5*np.log2(1/frac)))
