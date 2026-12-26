import numpy as np, struct, sys
sys.path.insert(0, ".")
from meta_quant import load_ontr

reads = load_ontr()
all_s = np.concatenate([r["samples"] for r in reads])
u, c = np.unique(all_s, return_counts=True)
lo, hi = int(u.min()), int(u.max())
print("range", lo, hi, "span", hi - lo + 1, "unique", len(u))
present = np.zeros(hi - lo + 1, dtype=bool)
present[u - lo] = True
missing = np.where(~present)[0] + lo
print("missing codes (%d):" % len(missing), missing.tolist())
print("missing mod 8:", np.bincount(missing % 8, minlength=8).tolist())
print("missing mod 4:", np.bincount(missing % 4, minlength=4).tolist())

# histogram in a window
for a in [600, 800, 1000]:
    print(f"--- counts for values {a}..{a+40} ---")
    row = []
    for v in range(a, a + 41):
        idx = np.searchsorted(u, v)
        cnt = int(c[idx]) if idx < len(u) and u[idx] == v else 0
        row.append((v, cnt))
    print(" ".join(f"{v}:{cnt}" for v, cnt in row))

# residue distribution by value range
for a, b in [(250, 400), (400, 600), (600, 800), (800, 1000), (1000, 1200), (1200, 1400)]:
    m = (all_s >= a) & (all_s < b)
    if m.sum() == 0: continue
    h = np.bincount(all_s[m] % 8, minlength=8)
    p = h / h.sum()
    H = -(p[p > 0] * np.log2(p[p > 0])).sum()
    print(f"range [{a},{b}): n={m.sum()} mod8={h.tolist()} H={H:.4f}")

# differences mod 8
d = np.concatenate([np.diff(r["samples"]) for r in reads])
h = np.bincount(d % 8, minlength=8)
print("diff mod 8:", h.tolist(), "H=%.4f" % (-(lambda p: (p[p>0]*np.log2(p[p>0])).sum())(h/h.sum())))
# small differences distribution
vals, cnts = np.unique(d, return_counts=True)
top = np.argsort(cnts)[-30:][::-1]
print("top diffs:", [(int(vals[i]), int(cnts[i])) for i in top])
print("diff==0 frac %.4f, |d|<=1 frac %.4f, |d|<=2 %.4f, |d|<=4 %.4f" % (
    (d == 0).mean(), (np.abs(d) <= 1).mean(), (np.abs(d) <= 2).mean(), (np.abs(d) <= 4).mean()))

# check if values are a linear image of a smaller integer lattice: fit s = round(a*k + b)?
# look at gaps between consecutive present values
gaps = np.diff(u)
print("gap histogram:", np.bincount(gaps).tolist()[:10])
print("gap positions (first 40):", [(int(u[i]), int(gaps[i])) for i in range(min(40, len(gaps)))])

# check counts per value mod 8 for top 100 values
top = np.argsort(c)[-100:][::-1]
print("top100 mod8:", np.bincount(u[top] % 8, minlength=8).tolist())
print("top100 mod16:", np.bincount(u[top] % 16, minlength=16).tolist())
# average count per residue
for m in [2, 4, 8, 16]:
    h = np.bincount(u % m, weights=c, minlength=m)
    print(f"count-weighted mod {m}:", np.round(h / h.sum(), 4).tolist())

# check LSB autocorrelation within reads
for lag in [1, 2, 3, 4, 8]:
    num = 0.0; den = 0.0
    for r in reads:
        b = (r["samples"] & 1).astype(np.float64)
        b -= b.mean()
        num += (b[:-lag] * b[lag:]).sum(); den += (b * b).sum()
    print("LSB autocorr lag", lag, "%.4f" % (num / den))
# check low 3 bits autocorrelation (as integer 0..7)
for lag in [1, 2, 3, 4]:
    num = 0.0; den = 0.0
    for r in reads:
        b = (r["samples"] & 7).astype(np.float64)
        b -= b.mean()
        num += (b[:-lag] * b[lag:]).sum(); den += (b * b).sum()
    print("low3 autocorr lag", lag, "%.4f" % (num / den))

# check whether (s - 7) mod 8 == 0 correlates with dwell levels: compute histogram of s for flat windows
# find flat windows and see value distribution
flat_vals = []
for r in reads:
    x = r["samples"]; n = len(x)
    m = n // 32
    w = x[:m*32].reshape(m, 32)
    rng = w.max(axis=1) - w.min(axis=1)
    ok = rng <= 20
    if ok.any():
        flat_vals.append(w[ok].ravel())
if flat_vals:
    fv = np.concatenate(flat_vals)
    h = np.bincount(fv % 8, minlength=8)
    print("flat(range<=20) n=%d mod8=%s" % (len(fv), h.tolist()))
    h = np.bincount(fv % 16, minlength=16)
    print("flat mod16=%s" % h.tolist())
    uu, cc = np.unique(fv, return_counts=True)
    top = np.argsort(cc)[-20:][::-1]
    print("flat top values:", [(int(uu[i]), int(cc[i])) for i in top])
