import numpy as np, sys
sys.path.insert(0, ".")
from meta_quant import load_ontr

reads = load_ontr()
all_s = np.concatenate([r["samples"] for r in reads])
lo, hi = int(all_s.min()), int(all_s.max())
cnt = np.bincount(all_s - lo, minlength=hi - lo + 1).astype(np.float64)
v = np.arange(lo, hi + 1)
k = 32
smooth = np.convolve(cnt, np.ones(k) / k, mode="same")
ratio = cnt / np.maximum(smooth, 1.0)
m = (v >= 400) & (v <= 1000)
seg = ratio[m] - 1.0
# autocorrelation of ratio
seg = seg - seg.mean()
ac = np.correlate(seg, seg, mode="full")[len(seg)-1:]
ac /= ac[0]
print("ratio autocorr lags 1..32:", [round(float(ac[l]), 3) for l in range(1, 33)])
# fold at periods
for p in [2, 4, 8, 16, 32, 64]:
    h = np.array([seg[(np.arange(len(seg)) % p) == r].mean() for r in range(p)])
    print(f"period {p}: {np.round(h, 3).tolist()}")
# sliding phase of mod-4 component: for windows of 64 values, compute mean ratio at each residue mod 4
print("sliding mod-4 ratio (windows of 64 values, step 64):")
for start in range(400, 1000, 64):
    mm = (v >= start) & (v < start + 64)
    r4 = [ratio[mm & (v % 4 == r)].mean() for r in range(4)]
    print(f"  {start}-{start+63}: {np.round(r4, 3).tolist()}")

# conditional entropy of x mod 4 given window mean mod 4 (32-sample windows, all)
print("--- conditional entropy of x mod 4 given window mean mod 4 ---")
tab = np.zeros((4, 4), dtype=np.int64)
for r in reads:
    s = r["samples"]; n = len(s)
    m = n // 32
    w = s[:m*32].reshape(m, 32)
    mu = np.round(w.mean(axis=1)).astype(int) % 4
    for j in range(len(w)):
        tab[mu[j]] += np.bincount(w[j] % 4, minlength=4)
print("rows=mean mod 4, cols=x mod 4:")
for i in range(4):
    p = tab[i] / tab[i].sum()
    print(i, tab[i].tolist(), "p=", np.round(p, 4).tolist(), "H=%.4f" % (-(p[p>0]*np.log2(p[p>0])).sum()))
tot = tab.sum(axis=0); p = tot / tot.sum()
print("uncond x mod 4:", np.round(p, 4).tolist(), "H=%.4f" % (-(p[p>0]*np.log2(p[p>0])).sum()))
Hcond = sum(tab[i].sum() * (-(lambda p: (p[p>0]*np.log2(p[p>0])).sum())(tab[i]/tab[i].sum())) for i in range(4)) / tab.sum()
print("H(x mod4 | mean mod4) = %.4f, gain = %.4f bits/sample" % (Hcond, (-(p[p>0]*np.log2(p[p>0])).sum()) - Hcond))

# conditional entropy of residual given round(win_mean) mod 8 for windows with range <= 40
print("--- residual entropy given pred mod 8 (quiet windows range<=40) ---")
# collect (residual, pred mod 8) pairs
res_list = []; ctx_list = []
for r in reads:
    s = r["samples"]; n = len(s)
    m = n // 32
    w = s[:m*32].reshape(m, 32)
    rng = w.max(axis=1) - w.min(axis=1)
    ok = rng <= 40
    if ok.any():
        ww = w[ok]
        mu = np.round(ww.mean(axis=1)).astype(int)
        res = ww - mu[:, None]
        res_list.append(res.ravel())
        ctx_list.append(np.repeat(mu % 8, 32))
res = np.concatenate(res_list); ctx = np.concatenate(ctx_list)
print("n=%d" % len(res))
# entropy of residual (clipped to -40..40) unconditioned and conditioned on ctx
def ent(vals, ctx=None, nctx=1):
    if ctx is None: ctx = np.zeros(len(vals), dtype=int)
    H = 0.0; N = len(vals)
    for c in range(nctx):
        vv = vals[ctx == c]
        if len(vv) == 0: continue
        uu, cc = np.unique(vv, return_counts=True)
        p = cc / cc.sum()
        H += len(vv) * (-(p * np.log2(p)).sum())
    return H / N
for clip in [20, 40, 80]:
    rv = np.clip(res, -clip, clip).astype(int)
    H0 = ent(rv)
    H4 = ent(rv, ctx % 4, 4)
    H8 = ent(rv, ctx, 8)
    print(f"clip {clip}: H0={H0:.4f} H|ctx4={H4:.4f} (gain {H0-H4:.4f}) H|ctx8={H8:.4f} (gain {H0-H8:.4f})")
