import numpy as np, sys
sys.path.insert(0, ".")
from meta_quant import load_ontr

reads = load_ontr()
# 1) all 32-sample window means mod 8 (round)
means = []
modes = []
for r in reads:
    s = r["samples"]; n = len(s)
    m = n // 32
    w = s[:m*32].reshape(m, 32)
    means.append(w.mean(axis=1))
    # mode per window
    for row in w:
        uu, cc = np.unique(row, return_counts=True)
        modes.append(uu[np.argmax(cc)])
means = np.concatenate(means)
modes = np.array(modes)
for name, arr in [("win32 means", np.round(means).astype(int)), ("win32 modes", modes)]:
    print(name, "n=", len(arr))
    for mod in [2, 4, 8, 16]:
        h = np.bincount(arr % mod, minlength=mod)
        p = h / h.sum()
        H = -(p[p > 0] * np.log2(p[p > 0])).sum()
        print(f"  mod {mod}: H={H:.4f} counts={h.tolist()}")

# 2) distribution of (x - round(win_mean)) mod 8 for all windows
resmod = np.zeros(8, dtype=np.int64)
resmod_by_rng = {}
for r in reads:
    s = r["samples"]; n = len(s)
    m = n // 32
    w = s[:m*32].reshape(m, 32)
    rng = w.max(axis=1) - w.min(axis=1)
    mu = np.round(w.mean(axis=1)).astype(int)
    diff = w - mu[:, None]
    for j in range(len(w)):
        b = int(rng[j] // 20)
        if b > 5: b = 5
        if b not in resmod_by_rng: resmod_by_rng[b] = np.zeros(8, dtype=np.int64)
        resmod_by_rng[b] += np.bincount(diff[j] % 8, minlength=8)
print("residual (x - round(win_mean)) mod 8 by window range bucket:")
for b in sorted(resmod_by_rng):
    h = resmod_by_rng[b]
    p = h / h.sum()
    H = -(p[p > 0] * np.log2(p[p > 0])).sum()
    print(f"  range bucket {b*20}-{b*20+19}: n={h.sum()} H={H:.4f} counts={h.tolist()}")

# 3) check raw value mod 8 vs value range for read 0 only
s = reads[0]["samples"]
for a, b in [(250, 400), (400, 600), (600, 800), (800, 1000), (1000, 1200)]:
    mm = (s >= a) & (s < b)
    if mm.sum() < 100: continue
    h = np.bincount(s[mm] % 8, minlength=8)
    p = h / h.sum()
    H = -(p[p > 0] * np.log2(p[p > 0])).sum()
    print(f"read0 range [{a},{b}): n={mm.sum()} H={H:.4f} counts={h.tolist()}")

# 4) check if the comb is in the *distribution of values* or in the *sequence*: shuffle test
# Take read 0, compute histogram mod 8; then compare to a smooth fit of the value histogram.
# Compute the value histogram c(v), and the ratio c(v)/smooth(v) for read 0.
s = reads[0]["samples"]
lo, hi = int(s.min()), int(s.max())
cnt = np.bincount(s - lo, minlength=hi - lo + 1).astype(float)
k = 16
smooth = np.convolve(cnt, np.ones(k)/k, mode="same")
ratio = cnt / np.maximum(smooth, 1)
v = np.arange(lo, hi + 1)
m = (v >= 400) & (v <= 1000)
print("read0 ratio by mod 8 (dense):", [round(float(ratio[m & (v % 8 == r)].mean()), 3) for r in range(8)])
print("read0 ratio by mod 16 (dense):", [round(float(ratio[m & (v % 16 == r)].mean()), 3) for r in range(16)])

# 5) check the distribution of values in a single long dwell: find the longest run of values within +-20 of a running median?
# Instead, print a 200-sample stretch of read 0 and look at values
print("read0 samples 10000..10100:", s[10000:10100].tolist())
print("read0 samples 50000..50100:", s[50000:50100].tolist())
