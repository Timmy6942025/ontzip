import numpy as np, struct, sys
sys.path.insert(0, "/Users/Timothy/ontzip/experiments/sig-dwell/analysis")
from load import load_ontr
reads = load_ontr()
tot = sum(len(r["samples"]) for r in reads)
print("reads", len(reads), "samples", tot)
lens = np.array([len(r["samples"]) for r in reads])
print("len min/p10/med/p90/max/mean", lens.min(), np.percentile(lens,10), np.median(lens), np.percentile(lens,90), lens.max(), lens.mean())
# per-read robust sigma
sigs = []
for r in reads:
    s = r["samples"]
    d = np.diff(s)
    mad = np.median(np.abs(d))
    sigs.append(mad / 0.6745 / np.sqrt(2))
sigs = np.array(sigs)
print("sigma robust min/p10/med/p90/max/mean", sigs.min(), np.percentile(sigs,10), np.median(sigs), np.percentile(sigs,90), sigs.max(), sigs.mean())
# per-read median
meds = np.array([np.median(r["samples"]) for r in reads])
print("median min/med/max", meds.min(), np.median(meds), meds.max())
# sample range
all_s = np.concatenate([r["samples"] for r in reads])
print("sample min/max/mean/std", all_s.min(), all_s.max(), all_s.mean(), all_s.std())
# delta H0
def H0(vals):
    vals = np.asarray(vals)
    _, cnts = np.unique(vals, return_counts=True)
    p = cnts / cnts.sum()
    return float(-(p * np.log2(p)).sum())
all_d = np.concatenate([np.diff(r["samples"]) for r in reads])
print("delta H0 bits", H0(all_d))
all_d2 = np.concatenate([np.diff(r["samples"], n=2) for r in reads])
print("d2 H0 bits", H0(all_d2))
# per-read delta H0 weighted
h = 0.0
for r in reads:
    d = np.diff(r["samples"])
    h += H0(d) * len(d)
print("per-read delta H0 bits", h / sum(len(r["samples"])-1 for r in reads))
# per-read d2 H0
h = 0.0
for r in reads:
    d = np.diff(r["samples"], n=2)
    h += H0(d) * len(d)
print("per-read d2 H0 bits", h / sum(len(r["samples"])-2 for r in reads))
# LPC per read via autocorrelation (float) residual H0
for p in [1,2,3,4,6,8]:
    h = 0.0; n_tot = 0
    for r in reads:
        s = r["samples"].astype(np.float64)
        n = len(s)
        if n < 64: continue
        x = s - s.mean()
        ac = np.array([np.dot(x[:n-k], x[k:]) for k in range(p+1)])
        if ac[0] <= 0: continue
        # Levinson-Durbin
        a = np.zeros(p+1); a[0] = 1.0; e = ac[0]
        for i in range(1, p+1):
            k = -(ac[i] + np.dot(a[1:i], ac[i-1:0:-1])) / e
            a_new = a.copy()
            for j in range(1, i):
                a_new[j] = a[j] + k * a[i-j]
            a_new[i] = k
            a = a_new
            e *= (1 - k*k)
        coef = -a[1:]
        pred = np.zeros(n)
        for k in range(1, p+1):
            pred[k:] += coef[k-1] * s[:-k]
        res = np.rint(s - pred).astype(np.int32)
        res = res[p:]
        h += H0(res) * len(res); n_tot += len(res)
    print(f"LPC p={p} per-read float residual H0 bits {h/n_tot:.4f}")
