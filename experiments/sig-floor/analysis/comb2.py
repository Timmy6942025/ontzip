import numpy as np, sys
sys.path.insert(0, ".")
from meta_quant import load_ontr

reads = load_ontr()
# find quiet windows (range <= 25) at various levels and print histograms
found = 0
for ri, r in enumerate(reads):
    s = r["samples"]; n = len(s)
    for i in range(0, n - 64, 16):
        w = s[i:i+64]
        if w.max() - w.min() <= 25 and 500 <= w.mean() <= 1000:
            uu, cc = np.unique(w, return_counts=True)
            print(f"read {ri} pos {i} mean {w.mean():.2f} range {w.min()}..{w.max()} hist:", list(zip(uu.tolist(), cc.tolist())))
            found += 1
            if found >= 10: break
    if found >= 10: break

# collect quiet windows (range <= 25) and compute residual relative to round(mean), conditioned on round(mean) mod 8
res_by_m = np.zeros((8, 33), dtype=np.int64)  # residual -16..16
cnt_m = np.zeros(8, dtype=np.int64)
for r in reads:
    s = r["samples"]; n = len(s)
    m = n // 32
    w = s[:m*32].reshape(m, 32)
    rng = w.max(axis=1) - w.min(axis=1)
    ok = rng <= 25
    if ok.any():
        ww = w[ok]
        mu = np.round(ww.mean(axis=1)).astype(int)
        for j in range(len(ww)):
            mm = mu[j] % 8
            cnt_m[mm] += 1
            diff = ww[j] - mu[j]
            for d in diff:
                if -16 <= d <= 16:
                    res_by_m[mm, d + 16] += 1
print("quiet windows (range<=25): count by mean mod 8:", cnt_m.tolist())
for mm in range(8):
    row = res_by_m[mm]
    if row.sum() == 0: continue
    p = row / row.sum()
    H = -(p[p > 0] * np.log2(p[p > 0])).sum()
    print(f"mean mod 8 = {mm}: n={row.sum()} H={H:.4f} hist(-8..8)={row[8:25].tolist()}")

# Check the distribution of values in the whole corpus conditioned on value mod 16, but detrended by local mean?
# Compute the histogram of (x - local_median) mod 8 where local_median is median of 9-sample window
# Actually let's check the autocorrelation of the indicator (x % 8 == 7) within reads
for lag in [1, 2, 3, 4, 8, 16]:
    num = 0.0; den = 0.0
    for r in reads:
        b = ((r["samples"] % 8) == 7).astype(np.float64)
        b -= b.mean()
        num += (b[:-lag] * b[lag:]).sum(); den += (b * b).sum()
    print("indicator(x%8==7) autocorr lag", lag, "%.4f" % (num / den))

# Check the distribution of values in a single read: histogram of values 600..700 for read 0 vs read 1
for ri in [0, 1, 2]:
    s = reads[ri]["samples"]
    mm = (s >= 600) & (s < 700)
    h = np.bincount(s[mm], minlength=700)[600:700]
    print(f"read {ri} counts 600..700:", h.tolist())
