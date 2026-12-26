import numpy as np, sys
sys.path.insert(0, ".")
from meta_quant import load_ontr

reads = load_ontr()
# 1) Periodogram of high-pass filtered signal (subtract moving average width 33), clipped to +-60
# Use first 40 reads to keep memory/time reasonable (~10M samples)
N = 0
psd_sum = None
psd_n = 0
win_len = 4096
hann = np.hanning(win_len)
freqs = np.fft.rfftfreq(win_len, d=1.0)  # cycles/sample
for ri, r in enumerate(reads[:40]):
    x = r["samples"].astype(np.float64)
    # moving average width 33 via convolution
    k = 33
    ma = np.convolve(x, np.ones(k) / k, mode="same")
    h = x - ma
    # clip outliers (steps)
    h = np.clip(h, -60, 60)
    # Welch: average periodograms over 4096-sample windows, 50% overlap
    step = win_len // 2
    for i in range(0, len(h) - win_len, step):
        seg = h[i:i+win_len] * hann
        P = np.abs(np.fft.rfft(seg)) ** 2
        if psd_sum is None: psd_sum = np.zeros_like(P)
        psd_sum += P; psd_n += 1
psd = psd_sum / psd_n
# find top peaks (excluding DC and very low freq < 0.002 cycles/sample = 10 Hz)
mask = freqs > 0.002
idx = np.argsort(psd * mask)[-30:][::-1]
print("Top spectral peaks (cycles/sample, Hz at 5kHz, power):")
for i in idx[:20]:
    print(f"  f={freqs[i]:.6f} cyc/sample = {freqs[i]*5000:.2f} Hz, power={psd[i]:.3e}")
# average power in bands
bands = [(0.002, 0.01), (0.01, 0.02), (0.02, 0.05), (0.05, 0.1), (0.1, 0.2), (0.2, 0.3), (0.3, 0.4), (0.4, 0.5)]
tot = psd[mask].sum()
for a, b in bands:
    mm = (freqs >= a) & (freqs < b)
    print(f"band {a:.3f}-{b:.3f} cyc/sample ({a*5000:.0f}-{b*5000:.0f} Hz): frac={psd[mm].sum()/tot:.4f}")
# check specific frequencies: 50, 60, 100, 120, 500, 1000, 2000 Hz
for fhz in [50, 60, 100, 120, 150, 200, 250, 300, 400, 500, 1000, 1500, 2000]:
    f = fhz / 5000.0
    i = np.argmin(np.abs(freqs - f))
    # compare to local median
    local = np.median(psd[max(0, i-20):i+21])
    print(f"  {fhz} Hz: power={psd[i]:.3e} local_median={local:.3e} ratio={psd[i]/local:.2f}")

# 2) autocorrelation of high-pass residual (h) at lags 1..64, averaged over reads
maxlag = 64
num = np.zeros(maxlag + 1); den = 0.0
for r in reads[:40]:
    x = r["samples"].astype(np.float64)
    k = 33
    ma = np.convolve(x, np.ones(k) / k, mode="same")
    h = np.clip(x - ma, -60, 60)
    h -= h.mean()
    den += (h * h).sum()
    for lag in range(1, maxlag + 1):
        num[lag] += (h[:-lag] * h[lag:]).sum()
print("high-pass residual autocorr lags 1..32:", [round(float(num[l] / den), 4) for l in range(1, 33)])
print("high-pass residual autocorr lags 33..64:", [round(float(num[l] / den), 4) for l in range(33, 65)])

# 3) bit-plane analysis: mutual information between bits of the sample value, and between adjacent samples' bits
# Use all samples (69M) - compute bit probabilities and pairwise correlations
all_s = np.concatenate([r["samples"] for r in reads]).astype(np.int32)
print("--- bit-plane analysis ---")
for b in range(11):
    bit = (all_s >> b) & 1
    p = bit.mean()
    H = -(p * np.log2(p) + (1 - p) * np.log2(1 - p)) if 0 < p < 1 else 0
    print(f"bit {b}: p1={p:.5f} H={H:.5f}")
# pairwise mutual information between bit planes (within same sample)
def mi(a, b):
    # a, b binary arrays
    p00 = np.mean((a == 0) & (b == 0)); p01 = np.mean((a == 0) & (b == 1))
    p10 = np.mean((a == 1) & (b == 0)); p11 = np.mean((a == 1) & (b == 1))
    pa1 = p10 + p11; pb1 = p01 + p11
    H = 0
    for p, x, y in [(p00, 0, 0), (p01, 0, 1), (p10, 1, 0), (p11, 1, 1)]:
        if p > 0: H -= p * np.log2(p)
    Ha = -(pa1 * np.log2(pa1) + (1 - pa1) * np.log2(1 - pa1)) if 0 < pa1 < 1 else 0
    Hb = -(pb1 * np.log2(pb1) + (1 - pb1) * np.log2(1 - pb1)) if 0 < pb1 < 1 else 0
    return Ha + Hb - H
bits = [(all_s >> b) & 1 for b in range(11)]
for i in range(11):
    row = []
    for j in range(i + 1, 11):
        row.append((j, round(float(mi(bits[i], bits[j])), 5)))
    print(f"MI bit{i} with higher bits:", row)
# adjacent sample bit correlation
for b in [0, 1, 2, 3, 4, 8]:
    num = 0.0; den = 0.0
    for r in reads[:40]:
        bb = ((r["samples"] >> b) & 1).astype(np.float64)
        bb -= bb.mean()
        num += (bb[:-1] * bb[1:]).sum(); den += (bb * bb).sum()
    print(f"bit {b} lag1 autocorr: {num/den:.5f}")
