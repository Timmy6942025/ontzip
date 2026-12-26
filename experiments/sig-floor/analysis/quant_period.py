import numpy as np, sys
sys.path.insert(0, ".")
from meta_quant import load_ontr

reads = load_ontr()
all_s = np.concatenate([r["samples"] for r in reads])
lo, hi = int(all_s.min()), int(all_s.max())
cnt = np.bincount(all_s - lo, minlength=hi - lo + 1).astype(np.float64)
v = np.arange(lo, hi + 1)

# smooth baseline: moving average over 16 values (excluding center? use convolution)
k = 16
smooth = np.convolve(cnt, np.ones(k) / k, mode="same")
ratio = cnt / np.maximum(smooth, 1.0)
# print ratio by residue mod 8 for the dense region 400..1000
m = (v >= 400) & (v <= 1000)
for mod in [2, 4, 8, 16]:
    r = np.zeros(mod); n = np.zeros(mod)
    for res in range(mod):
        mm = m & (v % mod == res)
        r[res] = ratio[mm].mean(); n[res] = cnt[mm].sum()
    print(f"mod {mod}: mean ratio={np.round(r, 4).tolist()} counts={n.astype(int).tolist()}")

# DFT of ratio in dense region 400..1000 (length 601)
seg = ratio[m] - 1.0
F = np.abs(np.fft.rfft(seg))
freqs = np.fft.rfftfreq(len(seg), d=1.0)
top = np.argsort(F)[-20:][::-1]
print("top DFT periods (in samples):", [(round(1.0 / freqs[i], 3) if freqs[i] > 0 else 0, round(float(F[i]), 1)) for i in top])

# check period 7, 8, 9, 10, 12, 16 by folding counts in dense region
for p in [3, 5, 6, 7, 8, 9, 10, 12, 14, 16, 24, 32]:
    h = np.zeros(p)
    for res in range(p):
        mm = m & (v % p == res)
        h[res] = ratio[mm].mean()
    print(f"period {p}: ratio range {h.min():.3f}..{h.max():.3f} vals={np.round(h, 3).tolist()}")

# print ratio for 600..700
print("v: ratio (600..700)")
print(" ".join(f"{int(v[i])}:{ratio[i]:.2f}" for i in range(len(v)) if 600 <= v[i] <= 700))

# Check if the pattern is stable across reads: compute mod 8 ratio per read for a few reads
print("per-read mod8 ratio (dense values 400..1000):")
for ri in range(0, 10):
    s = reads[ri]["samples"]
    mm = (s >= 400) & (s <= 1000)
    if mm.sum() < 1000: continue
    h = np.bincount(s[mm] % 8, minlength=8) / mm.sum()
    print(f"read {ri} n={mm.sum()}: {np.round(h, 4).tolist()}")

# Check whether the residue bias is correlated with the level: compute for each flat window the mean value and the residual mod 8
# Also check the distribution of values in flat windows (range<=12) centered around each level
print("flat window value histograms for a few windows:")
for ri in range(0, 5):
    s = reads[ri]["samples"]
    n = len(s); mm = n // 64
    w = s[:mm*64].reshape(mm, 64)
    rng = w.max(axis=1) - w.min(axis=1)
    ok = np.where(rng <= 12)[0]
    for j in ok[:3]:
        ww = w[j]
        uu, cc = np.unique(ww, return_counts=True)
        print(f"read {ri} win {j} mean {ww.mean():.1f} range {ww.min()}..{ww.max()}:", list(zip(uu.tolist(), cc.tolist())))
