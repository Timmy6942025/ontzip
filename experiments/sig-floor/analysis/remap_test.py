import numpy as np, sys
sys.path.insert(0, ".")
from meta_quant import load_ontr

reads = load_ontr()
# Use first 30 reads for speed
sub = reads[:30]
all_s = np.concatenate([r["samples"] for r in sub])
lo, hi = int(all_s.min()), int(all_s.max())
cnt = np.bincount(all_s - lo, minlength=hi - lo + 1).astype(np.float64)
v = np.arange(lo, hi + 1)
k = 32
smooth = np.convolve(cnt, np.ones(k) / k, mode="same")
ratio = cnt / np.maximum(smooth, 1.0)
# mod-16 factor f
m = (v >= 400) & (v <= 1000)
f = np.zeros(16)
for r in range(16):
    mm = m & (v % 16 == r)
    f[r] = ratio[mm].mean()
print("mod16 factor f:", np.round(f, 4).tolist())
# Build companding map g(v) = round(cumsum(1/f[v mod 16])) scaled so that g is strictly increasing
# Use a simple map: g(v) = v + round(alpha * sum_{u<=v} (1/f[u mod 16] - 1)) with alpha small
for alpha in [0.25, 0.5, 1.0]:
    inv = 1.0 / f
    # cumulative sum of (inv - 1) over v from lo to hi
    delta = inv[v % 16] - 1.0
    cum = np.cumsum(delta)
    g = np.round(v + alpha * cum).astype(np.int64)
    # ensure strictly increasing (monotonic) by taking max with previous+1
    g = np.maximum.accumulate(g)
    # check strict monotonic
    strict = np.all(np.diff(g) > 0)
    # map samples
    w = g[all_s - lo]
    # delta entropy
    def H0(arr):
        u, c = np.unique(arr, return_counts=True)
        p = c / c.sum()
        return -(p * np.log2(p)).sum()
    dx = np.concatenate([np.diff(r["samples"]) for r in sub])
    # map per read to avoid cross-read diffs
    dw = np.concatenate([np.diff(g[r["samples"] - lo]) for r in sub])
    print(f"alpha={alpha} strict={strict} g range {g[0]}..{g[-1]} H0(dx)={H0(dx):.4f} H0(dw)={H0(dw):.4f} gain={H0(dx)-H0(dw):.4f}")
    # simple causal predictor: running mean with step reset (like codec) on x and w
    # skip for speed; just delta entropy
