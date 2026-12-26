import numpy as np, sys
sys.path.insert(0, '.')
from load import load_ontr
reads = load_ontr()
rd = reads[0]
s = rd["samples"]
print("read0 len", len(s), "meta", {k: rd[k] for k in ["channel","well","pore","endr","forced","read_number","offset","scale","med_before"]})
print("first 300 samples:")
print(" ".join(str(x) for x in s[:300]))
# find a long quiet region: window of 64 with small range
best = None
for i in range(0, min(len(s)-64, 200000), 64):
    w = s[i:i+64]
    rng = w.max()-w.min()
    if best is None or rng < best[0]:
        best = (rng, i)
print("quietest window start", best[1], "range", best[0])
i = best[1]
print(" ".join(str(x) for x in s[i:i+128]))
# power spectrum of highpass residual in quiet windows: average over all reads, windows where local std small
# compute autocorrelation of x - local mean (window 33 centered) for samples where |x - local mean| < 40
num = np.zeros(9); den = 0.0
for rd in reads[:20]:
    x = rd["samples"].astype(np.float64)
    # centered moving average 33 via cumsum
    k = 33
    cs = np.cumsum(np.concatenate([[0.0], x]))
    ma = (cs[k:] - cs[:-k]) / k
    # ma[t] = mean(x[t..t+k-1]); center at t+16
    r = x[16:len(x)-16] - ma[:len(x)-k+1]
    m = np.abs(r) < 40
    r = r[m]
    den += (r*r).sum()
    for lag in range(1, 9):
        num[lag] += (r[:-lag]*r[lag:]).sum()
print("autocorr of x - MA33 (|r|<40):", [round(num[l]/den, 4) for l in range(1,9)])
# same but for diff of x - MA33
