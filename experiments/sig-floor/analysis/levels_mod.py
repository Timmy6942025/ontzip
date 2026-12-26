import numpy as np, sys
sys.path.insert(0, ".")
from meta_quant import load_ontr

reads = load_ontr()
# 1) local means of quiet 16-sample windows (range <= 12) mod 8/16
means = []
for r in reads:
    s = r["samples"]; n = len(s)
    m = n // 16
    w = s[:m*16].reshape(m, 16)
    rng = w.max(axis=1) - w.min(axis=1)
    ok = rng <= 12
    if ok.any():
        means.append(w[ok].mean(axis=1))
means = np.concatenate(means)
print("quiet 16-win means: n=%d std=%.2f" % (len(means), means.std()))
for mod in [2, 4, 8, 16]:
    h = np.bincount(np.round(means).astype(int) % mod, minlength=mod)
    p = h / h.sum()
    H = -(p[p > 0] * np.log2(p[p > 0])).sum()
    print(f"means mod {mod}: {h.tolist()} H={H:.4f} uniform={np.log2(mod):.4f}")
# fractional part of means
frac = means - np.floor(means)
print("mean fractional part hist:", np.histogram(frac, bins=8, range=(0,1))[0].tolist())

# 2) large differences (steps) mod 8/16
d_all = []
for r in reads:
    d = np.diff(r["samples"])
    d_all.append(d)
d_all = np.concatenate(d_all)
for thr in [30, 50, 80, 120]:
    big = d_all[np.abs(d_all) > thr]
    print(f"|d|>{thr}: n={len(big)} ({len(big)/len(d_all):.4f})")
    for mod in [2, 4, 8, 16]:
        h = np.bincount(big % mod, minlength=mod)
        p = h / h.sum()
        H = -(p[p > 0] * np.log2(p[p > 0])).sum()
        print(f"  mod {mod}: H={H:.4f} uniform={np.log2(mod):.4f} counts={h.tolist()}")
    # sign
    print("  pos frac %.4f" % (big > 0).mean())

# 3) step sizes from a simple detector: |d|>40 and confirm next sample stays
steps = []
for r in reads:
    s = r["samples"]; n = len(s)
    i = 1
    while i < n - 1:
        d = int(s[i]) - int(s[i-1])
        if abs(d) > 40 and abs(int(s[i+1]) - int(s[i-1])) > 40:
            steps.append(d)
            i += 2
        else:
            i += 1
steps = np.array(steps)
print("detected steps: n=%d rate=%.4f mean|d|=%.2f" % (len(steps), len(steps)/sum(len(r['samples']) for r in reads), np.abs(steps).mean()))
for mod in [2, 4, 8, 16]:
    h = np.bincount(steps % mod, minlength=mod)
    p = h / h.sum()
    H = -(p[p > 0] * np.log2(p[p > 0])).sum()
    print(f"steps mod {mod}: H={H:.4f} counts={h.tolist()}")
# step size histogram
uu, cc = np.unique(steps, return_counts=True)
top = np.argsort(cc)[-20:][::-1]
print("top step sizes:", [(int(uu[i]), int(cc[i])) for i in top])
# check if step sizes are multiples of 8: fraction
print("steps divisible by 8: %.4f, by 4: %.4f, even: %.4f" % ((steps % 8 == 0).mean(), (steps % 4 == 0).mean(), (steps % 2 == 0).mean()))
# check step sizes mod 8 for positive and negative separately
for sgn in [1, -1]:
    st = steps[np.sign(steps) == sgn]
    h = np.bincount(st % 8, minlength=8)
    print(f"steps sign {sgn}: n={len(st)} mod8={h.tolist()}")

# 4) check dwell levels from oracle-ish segmentation: use running mean over quiet windows; check level differences mod 8
# 5) check sample values mod 8 conditioned on local mean mod 8: is the comb in the marginal due to levels or noise?
# For each quiet window, compute mean mod 8 and residual mod 8
res_by_meanmod = np.zeros((8, 8), dtype=np.int64)
for r in reads:
    s = r["samples"]; n = len(s)
    m = n // 16
    w = s[:m*16].reshape(m, 16)
    rng = w.max(axis=1) - w.min(axis=1)
    ok = rng <= 12
    if ok.any():
        ww = w[ok]
        mm = np.round(ww.mean(axis=1)).astype(int) % 8
        for j in range(len(ww)):
            for val in ww[j]:
                res_by_meanmod[mm[j], int(val) % 8] += 1
print("value mod 8 given window mean mod 8 (rows=mean mod 8):")
for i in range(8):
    row = res_by_meanmod[i]
    print(i, row.tolist(), "H=%.3f" % (-(lambda p: (p[p>0]*np.log2(p[p>0])).sum())(row/row.sum())))
