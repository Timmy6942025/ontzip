#!/usr/bin/env python3
"""Analyze ONT raw signal statistics and baseline sizes from a .pod5 file.

Reports per-read and aggregate:
  - raw int16 bytes, VBZ (pod5.vbz_compress_signal) bytes, pod5 file size
  - order-0 entropy of first-difference zigzag residuals (bits/sample)
  - plateau-predictor residual entropy (bits/sample) for several thresholds
  - dwell length stats, step size stats, noise sigma estimates
"""
import sys, math, time
import numpy as np
import pod5


def entropy_bits(vals):
    """Order-0 empirical entropy in bits/symbol."""
    if len(vals) == 0:
        return 0.0
    _, counts = np.unique(vals, return_counts=True)
    p = counts.astype(np.float64) / len(vals)
    return float(-(p * np.log2(p)).sum())


def zigzag(x):
    return np.where(x >= 0, x * 2, -x * 2 - 1)


def plateau_residuals(sig, thresh=12, alpha=0.125):
    """Simple hysteresis plateau predictor: hold EWMA level, reset on big jump."""
    n = len(sig)
    res = np.empty(n, dtype=np.int32)
    p = float(sig[0])
    steps = 0
    dwell_lens = []
    cur_dwell = 0
    for i in range(n):
        x = int(sig[i])
        r = x - int(round(p))
        res[i] = r
        if abs(r) > thresh:
            steps += 1
            p = float(x)
            if cur_dwell > 0:
                dwell_lens.append(cur_dwell)
            cur_dwell = 1
        else:
            p += alpha * (x - p)
            cur_dwell += 1
    if cur_dwell > 0:
        dwell_lens.append(cur_dwell)
    return res, steps, dwell_lens


def main():
    src = sys.argv[1]
    t0 = time.time()
    total_samples = 0
    total_vbz = 0
    total_raw = 0
    ent_delta = 0.0
    ent_plateau = 0.0
    ent_plateau2 = 0.0
    ent_plateau3 = 0.0
    n_reads = 0
    all_dwell = []
    step_sizes = []
    sigmas = []
    vbz_sizes = []
    with pod5.Reader(src) as r:
        for rd in r.reads():
            s = np.asarray(rd.signal, dtype=np.int16)
            n = len(s)
            if n < 16:
                continue
            n_reads += 1
            total_samples += n
            total_raw += n * 2
            vbz = pod5.vbz_compress_signal(s)
            vbz_sizes.append(len(vbz))
            total_vbz += len(vbz)
            d = np.diff(s.astype(np.int32))
            ent_delta += entropy_bits(zigzag(d)) * (n - 1)
            for th, acc in ((8, 0), (12, 1), (20, 2)):
                res, steps, dwells = plateau_residuals(s, thresh=th)
                e = entropy_bits(zigzag(res)) * n
                if acc == 0:
                    ent_plateau += e
                elif acc == 1:
                    ent_plateau2 += e
                    all_dwell.extend(dwells)
                else:
                    ent_plateau3 += e
            # noise sigma from median absolute first difference during dwell-ish
            mad = np.median(np.abs(d))
            sigmas.append(mad / 0.6745 / math.sqrt(2))
    print(f"reads={n_reads} samples={total_samples} raw_bytes={total_raw}")
    print(f"pod5_file_bytes={__import__('os').path.getsize(src)}")
    print(f"vbz_sum_bytes={total_vbz}  bytes/sample={total_vbz/total_samples:.4f}  ratio={total_raw/total_vbz:.3f}x")
    print(f"vbz per-read: min={min(vbz_sizes)} median={int(np.median(vbz_sizes))} max={max(vbz_sizes)}")
    print(f"delta zigzag order-0 entropy: {ent_delta/total_samples:.3f} bits/sample ({ent_delta/total_samples/8:.4f} B/sample)")
    print(f"plateau(t=8)  residual entropy: {ent_plateau/total_samples:.3f} bits/sample")
    print(f"plateau(t=12) residual entropy: {ent_plateau2/total_samples:.3f} bits/sample")
    print(f"plateau(t=20) residual entropy: {ent_plateau3/total_samples:.3f} bits/sample")
    if all_dwell:
        dw = np.array(all_dwell)
        print(f"dwells(t=12): count={len(dw)} mean={dw.mean():.2f} median={np.median(dw):.1f} p90={np.percentile(dw,90):.1f} max={dw.max()}")
    print(f"noise sigma estimate: median={np.median(sigmas):.2f} p10={np.percentile(sigmas,10):.2f} p90={np.percentile(sigmas,90):.2f}")
    print(f"elapsed={time.time()-t0:.1f}s")


if __name__ == "__main__":
    main()
