import numpy as np, sys
sys.path.insert(0, '.')
from load import load_ontr
reads = load_ontr()
sig_list = []
for rd in reads:
    x = rd["samples"].astype(np.float64)
    r = x[1:-1] - 0.5*(x[:-2] + x[2:])
    # local median |r| over windows of 64, step 32
    a = np.abs(r)
    n = len(a); m = (n - 64)//32 + 1
    if m <= 0: continue
    # build windows via stride tricks
    idx = np.arange(m)[:,None]*32 + np.arange(64)[None,:]
    w = a[idx]
    med = np.median(w, axis=1)
    sig = med / 0.6745 / np.sqrt(1.5)
    sig_list.append(sig)
sig = np.concatenate(sig_list)
print("local sigma (64-window median|highpass|): n=%d" % len(sig))
print("percentiles: p1 %.2f p5 %.2f p10 %.2f p25 %.2f p50 %.2f p75 %.2f p90 %.2f p95 %.2f p99 %.2f mean %.2f" % tuple(np.percentile(sig, [1,5,10,25,50,75,90,95,99]).tolist() + [sig.mean()]))
print("mean log2 sigma %.3f -> avg Gaussian entropy %.3f bits/sample" % (np.log2(sig).mean(), 2.0471 + np.log2(sig).mean()))
# Also: what is the distribution of local sigma in the quietest 50%? and correlation with time?
print("median sigma %.3f -> Gaussian entropy %.3f" % (np.median(sig), 2.0471 + np.log2(np.median(sig))))
# per-read mean sigma
