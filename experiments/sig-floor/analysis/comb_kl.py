import numpy as np, sys
sys.path.insert(0, ".")
from meta_quant import load_ontr

reads = load_ontr()
all_s = np.concatenate([r["samples"] for r in reads])
lo, hi = int(all_s.min()), int(all_s.max())
cnt = np.bincount(all_s - lo, minlength=hi - lo + 1).astype(np.float64)
v = np.arange(lo, hi + 1)
p = cnt / cnt.sum()

# KL divergence of p(v) from a smooth baseline, in the dense region 400..1000
# use moving average of width k (excluding center? include center is fine for smooth trend)
for k in [8, 16, 32, 64]:
    sm = np.convolve(cnt, np.ones(k) / k, mode="same")
    m = (v >= 400) & (v <= 1000)
    pp = cnt[m] / cnt[m].sum()
    qq = sm[m] / sm[m].sum()
    kl = np.sum(pp * np.log2(pp / qq))
    print(f"KL(p || smooth k={k}) over 400..1000: {kl:.5f} bits/sample")
# KL restricted to mod-16 pattern: fit p(v) = smooth(v) * f(v mod 16)
sm = np.convolve(cnt, np.ones(32) / 32, mode="same")
m = (v >= 400) & (v <= 1000)
pp = cnt[m] / cnt[m].sum()
qq = sm[m] / sm[m].sum()
# estimate f(r) = sum_{v mod 16 = r} pp / sum qq
f = np.zeros(16)
for r in range(16):
    mm = (v[m] % 16 == r)
    f[r] = pp[mm].sum() / qq[mm].sum()
f /= (f * (qq.reshape(-1)[:len(qq)] * 0).sum() + 1)  # no-op
# normalize f so that sum_r f[r] * qq_r = 1
qq_r = np.array([qq[(v[m] % 16 == r)].sum() for r in range(16)])
f = f / np.sum(f * qq_r)
print("mod16 factor f:", np.round(f, 4).tolist())
kl16 = np.sum(pp * np.log2(pp / (qq * f[v[m] % 16])))
print("KL with mod16 factor: %.5f bits/sample" % kl16)
# mod 32
f32 = np.zeros(32)
for r in range(32):
    mm = (v[m] % 32 == r)
    f32[r] = pp[mm].sum() / qq[mm].sum()
qq_r32 = np.array([qq[(v[m] % 32 == r)].sum() for r in range(32)])
f32 = f32 / np.sum(f32 * qq_r32)
kl32 = np.sum(pp * np.log2(pp / (qq * f32[v[m] % 32])))
print("KL with mod32 factor: %.5f bits/sample" % kl32)
print("mod32 factor:", np.round(f32, 3).tolist())

# Check the comb in the full POD5 corpus (first 20 reads) using pod5
try:
    import pod5
    with pod5.Reader("/Users/Timothy/ontzip/corpora/chrom_acc_576.pod5") as rdr:
        vals = []
        for i, rec in enumerate(rdr.reads()):
            if i >= 20: break
            sig = rec.signal
            vals.append(np.asarray(sig, dtype=np.int32))
        s = np.concatenate(vals)
        print("POD5 first 20 reads: n=%d min=%d max=%d" % (len(s), s.min(), s.max()))
        for mod in [2, 4, 8, 16]:
            h = np.bincount(s % mod, minlength=mod)
            p = h / h.sum()
            H = -(p[p > 0] * np.log2(p[p > 0])).sum()
            print(f"  POD5 mod {mod}: H={H:.4f} counts={h.tolist()}")
except Exception as e:
    print("pod5 check failed:", e)
