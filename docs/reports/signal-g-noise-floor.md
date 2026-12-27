# Signal G — noise-floor attack: can <5.2 bits/sample be reached?

Thread `experiment`. Work in `~/ontzip/experiments/sig-floor/` (package `sig_floor`, analysis tools in `analysis/`). No commits, no PR.

## Outcome

**Verdict: No. <5.2 bits/sample (<45 MB, 44,913,386 B) is not reachable losslessly on `corpora/signal_subset.ontr`.**

The measured free-side-info noise floor is **5.11–5.17 bits/sample (44.2–44.6 MB)**, just below the 45 MB target, but that bound gives the decoder the oracle dwell segmentation, dwell levels, slopes, and per-dwell noise scale for free. Paying only for the per-dwell sigma bucket (8 buckets) raises the cost to **5.4547 bits/sample = 47,113,278 B (47.11 MB)**, already above the 45 MB target. Paying for the dwell structure (lengths + level changes) raises the explicit decomposition to **~6.73–6.83 bits/sample (58.1–59.0 MB)**; the best joint causal codec is Signal E levels at **56,229,696 B = 6.5102 bits/sample** (Signal A experiment 56,266,915 B = 6.5145; integrated 56,376,557 B = 6.5272). The gap to 5.2 bits/sample is **~1.31 bits/sample (~11.3 MB)**.

### (a) Rigorous measured lower bound (assumptions stated)

**Assumptions.**
- The signal is `x_t = L_t + n_t`, where `L_t` is a piecewise-linear dwell process (constant level + linear drift within a dwell, steps between dwells) and `n_t` is stationary noise independent of `L_t`.
- Oracle segmentation: per-read robust sigma (`median |d| / 0.6745 / sqrt(2)`), running-mean threshold `k=2.0`, `m=2` consecutive outliers, 2-pass boundary refinement by SSE; **7,413,594 dwells** (0.10729/sample, mean len 9.320, median 6, p90 21, p99 54).
- Residuals are rounded to integer after subtracting the per-dwell least-squares line; entropy is empirical (no parametric assumption) unless noted.
- For a specific finite corpus no computable universal lower bound exists (Kolmogorov complexity is uncomputable); the bounds below are conditional on this model and on the structure tests in (b).

**Measured numbers** (all on 69,097,518 samples; commands below):

| Quantity | Value |
|---|---:|
| H0(linear residual, rounded), in-sample | **5.5190 bits/sample** |
| H0(linear residual), held-out (train even reads, test odd reads) | **5.5355 bits/sample** |
| H(residual \| per-dwell sigma bucket 8), in-sample | **5.1565 bits/sample** |
| H(residual \| per-dwell sigma bucket 8), held-out | **5.1693 bits/sample** |
| H(residual \| sigma_lin quantized 0.5, 82 buckets), in-sample | **5.1146 bits/sample** |
| Gaussian entropy at global sigma 11.9977 | 5.6318 bits/sample |
| Gaussian entropy, per-dwell sigma_lin avg | 5.3141 bits/sample |
| Gaussian entropy, per-dwell sigma_quad avg | 5.2407 bits/sample |
| Standardized residual kurtosis (z = e/sigma_lin), L>=8 / L>=16 | 3.2993 / 3.5977 |
| Overall residual kurtosis (mixture of sigmas) | 8.3025 |
| H(len) | 4.2362 bits/dwell = **0.4545 bits/sample** |
| H(delta level) = H(step) | 8.5830 bits/step = **0.9209 bits/sample** |
| H(slope q=1/16) | 8.7036 bits/dwell = 0.9338 bits/sample |
| H(sigma bucket 8), dwell-weighted | 2.6598 bits/dwell = **0.2854 bits/sample** |
| Level Markov gain H(level)-H(level\|prev), bin 1 | 0.5587 bits/dwell = 0.0599 bits/sample |
| Hazard non-geometric gain vs geometric | ~0.345 bits/dwell = 0.0370 bits/sample |
| Step sign H(sign\|prev2) gain | 0.0239 bits/step = 0.0026 bits/sample |

**Bounds.**

| Bound | bits/sample | Bytes | MB |
|---|---:|---:|---:|
| Target 5.2 bits/sample | 5.2000 | 44,913,386 | 44.91 |
| Free segmentation + free sigma (held-out) | 5.1693 | 44,648,224 | 44.65 |
| Free segmentation + free sigma q=0.5 (in-sample) | 5.1146 | 44,175,771 | 44.18 |
| Free segmentation + sigma bucket 8 side info (held-out) | **5.4547** | **47,113,278** | **47.11** |
| Free segmentation + sigma bucket + len + delta level (held-out) | 6.8301 | 58,992,870 | 58.99 |
| Same, minus level Markov/hazard/sign gains | 6.7306 | 58,133,469 | 58.13 |
| H0 linear residual (held-out) + len + delta level | 6.9109 | 59,690,755 | 59.69 |
| Best joint causal codec (Signal E levels) | **6.5102** | **56,229,696** | **56.23** |
| Signal A experiment (`sig_kalman bench`) | 6.5145 | 56,266,915 | 56.27 |
| Signal A integrated (root CLI, 8 MiB blocks) | 6.5272 | 56,376,557 | 56.38 |
| Signal B (sig-dwell) | 6.5684 | 56,732,772 | 56.73 |
| Signal D (sig-fast rANS) | 6.5826 | 56,854,889 | 56.85 |
| POD5 VBZ baseline | 6.9271 | 59,830,803 | 59.83 |

**Interpretation.** The noise floor with free oracle side info is 5.11–5.17 bits/sample; the target 5.2 is only 0.03–0.09 bits/sample above it, but the oracle side info is not free. The minimum real-codec cost is ~6.45–6.51 bits/sample (the causal codec is within ~0.05 bits/sample of the best causal floor measured by Signals A/B/D/E). <5.2 bits/sample is ~1.3 bits/sample below the floor.

### (b) Exploitable structures and measured bit savings

| # | Structure | Measured result | Verdict |
|---:|---|---|---|
| 1 | **ADC period-4/8/16 comb** (absolute value) | mod 4 counts [21.37%, 24.53%, 22.02%, **32.08%**], H=1.9800; mod 8 H=2.9754 (residue 7 = 17.9%); mod 16 H=3.9709 (residues 7/15 = 14.5%/14.3%); KL(p\|\|smooth k=32) over 400..1000 = 0.03699 bits/sample; mod-16 factor KL 0.00642; mod-32 factor KL 0.00559. Oracle residual: H(res\|pred mod 4)=5.4992 (gain 0.0198), mod 8=5.4946 (gain 0.0244), mod 16=5.4900 (gain 0.0290); on top of sigma bucket 5.1377 vs 5.1565 (gain 0.0188). Causal Signal A predictor: H(ctx156)=6.5045; H(ctx156 x predmod4)=6.5000 (gain 0.0045), mod 8=6.4967 (gain 0.0078), mod 16=6.4912 (gain 0.0133). Table overhead 156->624 contexts: 13,814 -> 53,469 B/block, +39,655 B/block, **+634,480 B over 16 blocks** vs ideal gain 38,867 B. Companding remap makes delta entropy worse by 0.0265–0.1019 bits/sample. | Real but tiny; **reject** (net negative with table overhead) |
| 2 | **Non-Gaussian residual shape** | Empirical H(R\|sigma) 5.1565 vs Gaussian per-dwell 5.3141 (gain 0.158 bits/sample); standardized kurtosis 3.30–3.60 | Already captured by empirical rANS tables |
| 3 | **Per-read sigma variation** | per-read sigma min 9.44, p25 11.53, p50 11.53, p75 12.58, p90 13.63, max 17.82, mean 12.13; mixture penalty 0.0128 bits/sample; per-well mean sigma 11.88–12.33; 13 channels with 2 reads, mean sigma 11.53–13.10 | Small; already captured by per-read sigma/context |
| 4 | **Level-dependent noise** | corr(\|res\|, level)=0.0124; rms by level bucket 11.1–12.5 (buckets 3–7) | Weak; no gain |
| 5 | **Residual autocorrelation** | quiet windows (32, range<=15) autocorr lags 1..16 [0.0983, 0.0728, 0.0367, 0.0016, -0.0115, ...]; AR(16) saves 0.0180 bits/sample; oracle res_lin L>=32 lag1 0.1536, L>=64 0.1975, L>=128 0.2197; res_quad L>=32 lag1 0.1086; res_cubic L>=64 lag1 0.1426, L>=128 0.1839; causal residual autocorr lag1 0.1349, lag2 -0.0013; adding AR(1) term to causal predictor makes H(ctx156) worse (6.5055 at ar=8, 6.5071 at ar=16, 6.5290 at ar=64 vs 6.5045 at ar=0) | Not exploitable by simple AR; **reject** |
| 6 | **Drift / quadratic-cubic detrending** | res_quad H0 5.3921 vs linear 5.5190 (gain 0.127 bits/sample); Gaussian per-dwell 5.2407 vs 5.3141 (gain 0.073); causal curvature predictor k2=1..32 gives 6.5046 vs 6.5045 (no gain) | Oracle-only; **reject** for simple 3-state predictor |
| 7 | **Step process** | steps 7,413,352, rate 0.10729, mean \|d\| 87.53, rms 107.16, H(step)=8.5830 bits/step = 0.9209 bits/sample; step mod 8 uniform; step autocorr lag1 -0.0542, lag2 -0.2437, lag3 -0.1750, lag4 -0.0790; step sign H=0.9881, H(sign\|prev)=0.9881, H(sign\|prev2)=0.9642 (gain 0.0026 bits/sample); hazard P(L=2)=0.267, then ~0.12 declining to 0.074 at age 30; H(len)=4.2362 bits/dwell = 0.4545 bits/sample; geometric H(len) ~4.583 bits/dwell (gain 0.037 bits/sample); inter-step interval H=4.2361 bits/interval = 0.4545 bits/sample; step indicator pair corr lag2 2.491, lag3 0.834, lag4 1.242, ... (short-range dwell length structure) | Step sizes dense and nearly memoryless; small gains already captured by age/level contexts |
| 8 | **Level Markov / dictionary** | 987 distinct levels of 7,413,594 dwells (min 257 max 1299); H(level bin=1)=8.8172 bits/dwell = 0.9460 bits/sample; H(level\|prev) gain 0.5587 bits/dwell = 0.0599 bits/sample (bin 1), 0.0550 (bin 10); H(level\|prev,prev2) bin5 5.7732 vs H(level\|prev) 5.9736 bits/dwell (gain 0.0215 bits/sample); level histogram KL from smooth (400..1000, k=32) = -0.00031 bits/dwell (smooth, no dictionary); level autocorr lag1 0.9912, lag2 0.9834, ..., lag8 0.9817 (short-range, no long-range peaks) | No dictionary; small Markov gain |
| 9 | **Bit-plane correlation** | bit0 p1=0.56606 H=0.98737; bit1 p1=0.54102 H=0.99514; bit2 p1=0.52237 H=0.99856; bit3 H=0.99945; bit4–7 H~1; bit8 p1=0.56918 H=0.98615; bit9 p1=0.98259 H=0.12665; bit10 p1=0.01651 H=0.12134; MI bit0-bit1 0.00249, bit1-bit2 0.00213, bit2-bit3 0.00129, bit6-bit7 0.07792, bit7-bit8 0.03313, bit9-bit10 0.1162; adjacent sample bit autocorr bit0 0.00203, bit1 0.00021, bit2 0.00092, bit3 0.00071, bit4 0.03085, bit8 0.87650 | Low bits nearly independent; no temporal bit-plane structure |
| 10 | **Periodic interference** | Welch PSD of high-pass residual (first 40 reads, 4096 window, Hann, 50% overlap): top peaks broad 100–250 Hz (dwell/step dominated); 50/60 Hz ratios 1.00; band fractions 10–50 Hz 2.53%, 50–100 Hz 11.44%, 100–250 Hz 53.99%, 250–500 Hz 15.94%, 500–1000 Hz 8.64%, 1000–1500 Hz 3.45%, 1500–2000 Hz 2.19%, 2000–2500 Hz 1.82% | No narrow periodic interference |
| 11 | **Cross-read / cross-channel** | 242 reads, 229 unique channels, 13 channels with 2 reads; all 13 pairs have negative time overlap (no overlapping reads on the same channel); no duplicate reads; pore_type all 0; end_reason 2 (25 reads) vs 4 (217), mean sigma 12.23 vs 12.29; forced 0/1; corr(sigma, channel)=-0.018, corr(sigma, len)=0.114, corr(sigma, read_number)=-0.068, corr(sigma, start_sample)=-0.081; metadata offset -304..-251, scale 0.18706985 constant, median_before 155.89..213.97 (6 NaN), reserved 0 | No cross-read/channel structure |
| 12 | **Quantization / dead codes** | sample range 254..1357, 1036 unique values, 68 missing codes all >=1260 (rare high tail); no clipping at int16 bounds; no even/odd beyond the comb; step sizes mod 8 uniform; quiet window means mod 8 uniform | Only the comb, already covered |
| 13 | **Full POD5 check** | 50 reads, 6,513,046 samples, sigma min 8.47 p25 11.50 p50 12.11 p75 12.56 max 17.55; mod 4 counts [1,431,547, 1,538,792, 1,492,348, 2,050,359] (residue 3 favored); mod 8 residue 7 favored 1,141,504 | Subset is representative; comb is a property of the ONT raw data |

### (c) Codec prototype

**No practical gain found, so no new codec was prototyped.** The only measured structure beyond the existing codecs is the comb (ideal causal gain 0.0045–0.0133 bits/sample = 39–115 KB), which is smaller than the frequency-table overhead of expanding the 156-context model by 4x–16x (+634,480 B over 16 blocks for 4x), and the companding remap makes delta entropy worse. The AR(1) and curvature predictor variants make the residual entropy worse. The existing codecs already capture the non-Gaussian shape, per-read sigma, level/age contexts, and drift.

### Commands

```sh
cd ~/ontzip/experiments/sig-floor/analysis
# metadata / quantization / comb / quiet windows / spectral / bit-plane / remap
~/.local/ontzip-venv/bin/python meta_quant.py
~/.local/ontzip-venv/bin/python quant_deep.py
~/.local/ontzip-venv/bin/python quant_period.py
~/.local/ontzip-venv/bin/python levels_mod.py
~/.local/ontzip-venv/bin/python comb_source.py
~/.local/ontzip-venv/bin/python comb_gain.py
~/.local/ontzip-venv/bin/python comb_kl.py
~/.local/ontzip-venv/bin/python quiet_windows.py
~/.local/ontzip-venv/bin/python spectral_bits.py
~/.local/ontzip-venv/bin/python remap_test.py
# oracle segmentation + residual/step/dwell stats (k=2.0; also 2.5, 3.0, 3.5, 4.0)
clang -O3 -o oracle oracle.c -lm && ./oracle ~/ontzip/corpora/signal_subset.ontr 2.0
# structure: quadratic/cubic, standardized kurtosis, long-dwell autocorr, step indicator, levels, slopes, comb, held-out
clang -O3 -o structure structure.c -lm && ./structure ~/ontzip/corpora/signal_subset.ontr 2.0
# causal Signal A predictor port: residual entropy, comb gain, table overhead
clang -O3 -fwrapv -o causal_ctx causal_ctx.c -lm && ./causal_ctx ~/ontzip/corpora/signal_subset.ontr
# AR(1) and curvature variants
clang -O3 -fwrapv -o causal_ar causal_ar.c -lm && ./causal_ar ~/ontzip/corpora/signal_subset.ontr 8
clang -O3 -fwrapv -o causal_curv causal_curv.c -lm && ./causal_curv ~/ontzip/corpora/signal_subset.ontr 8 256
# codec baselines
cd ~/ontzip && ./experiments/sig-kalman/sig_kalman bench corpora/signal_subset.ontr
./build/ontzip bench --codec signal --block-size 8M --threads 4 corpora/signal_subset.ontr
cd experiments/sig-floor && export PATH="$HOME/.blood/bin:$PATH" && blood check && blood lint && blood test && blood build && ./sig_floor
```

### Files

- `experiments/sig-floor/package.blood`, `src/main.blood`, `tests/floor_tests.blood` — Blood package `sig_floor`; `blood check` ok, `blood lint` 0 findings, `blood test` 1/1, `blood build` ok; prints the verdict and target/bound arithmetic.
- `experiments/sig-floor/analysis/`: `common.h`, `meta_quant.py`, `quant_deep.py`, `quant_period.py`, `levels_mod.py`, `comb_source.py`, `comb_gain.py`, `comb_kl.py`, `quiet_windows.py`, `spectral_bits.py`, `remap_test.py`, `oracle.c`, `structure.c`, `causal_ctx.c`, `causal_ar.c`, `causal_curv.c`, and their `.out` files (`oracle_k2.out`, `oracle_k2.5.out`, `oracle_k3.0.out`, `oracle_k3.5.out`, `oracle_k4.0.out`, `structure_k2.out`, `causal_ctx.out`, `meta_quant.out`, `quant_deep.out`, `quant_period.out`, `levels_mod.out`, `comb_source.out`, `comb_gain.out`, `comb_kl.out`, `quiet_windows.out`, `spectral_bits.out`, `remap_test.out`).
- Report: `docs/reports/signal-g-noise-floor.md`.

### Next steps

- No further noise-floor work is warranted on this corpus; the remaining gap to 5.2 bits/sample is the dwell structure cost (~1.3 bits/sample), not the noise.
- If a ~30 KB gain is ever wanted, a shared 4-phase comb correction (4×144-byte factor table per block, no context expansion) could capture part of the 0.0045 bits/sample ideal causal gain; not worth integrating for the target.
- Current best codec: Signal E levels at 56,229,696 B = 6.5102 bits/sample (single-block) / 56,250,698 B at 64 MiB blocks; Signal A integrated 56,376,557 B at 8 MiB blocks. The Phase 2 target <45 MB / <5.2 bits/sample is not reachable losslessly on this corpus.

## PR

None. No commits, no PR; work is in `experiments/sig-floor/` and this report.

## Needs

None. No blockers; no access or credentials needed.

## Cost

$0.00 (no_charge route), 19,970,986 tokens (306,774 uncached input, 19,492,736 cache read, 171,476 output, 110,159 reasoning), 100 turns. Workspace: `experiments/sig-floor/` 512 KB; project total 509 MB (<600 MB); debug binaries pruned.

## Lesson

- Per-read sigma segmentation lowers the oracle noise floor from the global-sigma 5.47–5.81 bits/sample (Signal D floor) to 5.16–5.52 bits/sample; the free-side-info floor with per-dwell sigma is 5.11–5.17 bits/sample (44.2–44.6 MB), just below the 45 MB target, but the sigma bucket side info alone (0.2854 bits/sample) pushes it to 47.11 MB.
- The target <5.2 bits/sample is not a noise-floor problem; it is a dwell-structure problem: step sizes cost 0.92 bits/sample (H(step)=8.583 bits/step at 0.1073 steps/sample) and lengths cost 0.45 bits/sample (H(len)=4.236 bits/dwell), totaling ~1.28–1.38 bits/sample. The causal codecs at 6.51–6.53 bits/sample are within ~0.05 bits/sample of this floor.
- The ADC has a real period-4/8/16 comb in absolute value (mod 4 residue 3 = 32.08%, mod 8 residue 7 = 17.9%, mod 16 residues 7/15 = 14.5%/14.3%), present in the full POD5 too; it is a small structure (KL 0.006–0.02 bits/sample; ideal causal gain 0.0045–0.0133 bits/sample) and is not worth exploiting due to table overhead.
- Oracle residual autocorrelation (lag1 0.15–0.22 on long dwells) is largely non-causal drift/detrending artifact; the causal predictor's lag1 0.135 is not exploitable by a simple AR(1) term (it makes H(ctx156) worse), and a causal curvature state gives no gain.
- No periodic interference, no cross-read/channel overlap, no level dictionary (987 distinct levels, smooth histogram), no bit-plane temporal correlation; the noise is near-Gaussian after per-dwell normalization (standardized kurtosis 3.30–3.60).
