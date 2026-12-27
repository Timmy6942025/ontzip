# Signal F — edge-mask + jump-delta + per-read MAD + multi-tap LPC + bit-plane

Thread `experiment`. Work in `~/ontzip/experiments/sig-edge/` (package `sigedge`) and integrated into root `src/signal/edge.blood` + `src/signal/codec.blood`. No commits, no PR.

## Outcome

**Verdict: the Phase 2 target (<45 MB / <5.2 bits/sample) is not reachable losslessly on `corpora/signal_subset.ontr`.** Measured physical floor is ~6.0–6.5 bits/sample (noise 5.31–6.42 + step cost 0.68–1.09); the best lossless codec is **6.509 bits/sample** single-block. All four Phase 2 recipe ideas (edge mask + jump delta, multi-tap LPC, bit-plane split, per-read MAD adaptation) were implemented and measured; every one loses to direct joint context rANS. A working codec (`SEDG`) was shipped, passes conformance 9/9, and is now the new integrated signal max-mode codec: **56,273,581 B** at the default 8 MiB block size (vs Signal A 56,376,557 B, Signal E levels 56,655,076 B, VBZ 59,830,803 B).

### Exact numbers

| Metric | Value |
|---|---|
| Experiment conformance (`sig-edge`, stdio bench) | **56,221,896 B** = 2.458x = **6.50928 bits/sample** = 0.81370 B/sample |
| Experiment speed (conformance, internal) | enc **92.8 MB/s**, dec **100.0 MB/s**, peak RSS **410.7 MB** |
| Experiment bench (`bench/sigedge bench`) | 56,221,896 B, enc 90–92 MB/s, dec 96–100 MB/s, RSS 583.7 MB, roundtrip true |
| Conformance edge cases | **9/9 PASS** (empty input round-trips, empty ONTR, zero-sample record, one record, one sample, max int16, all-zero, multi-record, 1M-sample read) |
| SHA-256 raw = decoded | `b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d` |
| Integrated container, 8 MiB blocks (16 blocks) | **56,273,581 B** = 2.456x = **6.5152 bits/sample** = 0.8144 B/sample |
| Integrated speed (bench, 8 MiB) | 1T enc **84.6** / dec **90.1 MB/s**; 4T enc **323.3** / dec **326.5 MB/s**; bench peak RSS 683.5 MB |
| Integrated streaming RSS (`/usr/bin/time -l`, 8 MiB) | 1T enc 37.5 MB / dec 28.2 MB; 4T enc 51.9 MB / dec 58.6 MB (all < 64 MB) |
| Integrated container, 64 MiB blocks (2 blocks) | **56,217,043 B** = 2.458x; 1T enc 84.5 / dec 90.8 MB/s |
| vs POD5 VBZ 59,830,803 B (6.927 bits/sample) | **5.95% smaller** (3,557,222 B) at 8 MiB; 6.03% at 64 MiB |
| vs signal D baseline 57,007,237 B (6.6002 bits/sample) | **1.29% smaller** (733,656 B) at 8 MiB |
| vs Signal A integrated 56,376,557 B (6.527 bits/sample) | **102,976 B smaller** (0.183%) at 8 MiB |
| vs Signal E levels single-block 56,229,696 B | **7,800 B smaller**; vs levels 8 MiB 56,655,076 B: 381,495 B smaller |
| Root finish gate | `blood check` ok, `blood lint` 0 findings, `blood test` **103/103**, `blood build` ok, `selftest` 9/9 |
| Experiment finish gate | `blood check` ok, `blood lint` 0 findings, `blood test` 4/4, `blood build` ok, `selftest ok` |

Commands:
```sh
cd ~/ontzip
export PATH="$HOME/.blood/bin:$PATH"
tools/conformance.sh --experiment sig-edge
# 56,221,896 B  ratio 2.46x  6.509 bits/sample  enc 92.8 MB/s  dec 100.0 MB/s  rss 410.7 MB  edges 9/9
experiments/sig-edge/bench/sigedge bench corpora/signal_subset.ontr
# raw=138208120 comp=56221896 samples=69097518 B/sample=0.8136 bits/sample=6.509 enc=90 MB/s dec=97 MB/s rss=583680000 roundtrip=true
shasum -a 256 corpora/signal_subset.ontr
# b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d
experiments/sig-edge/bench/sigedge encode < corpora/signal_subset.ontr | experiments/sig-edge/bench/sigedge decode | shasum -a 256
# b647f6ca... (matches)
make build && ./build/ontzip bench --codec signal --block-size 8M --threads 1 corpora/signal_subset.ontr
# container_bytes 56273581, ratio 2.456x, single_thread enc 84.6 / dec 90.1 MB/s, round_trip OK
./build/ontzip bench --codec signal --block-size 8M --threads 4 corpora/signal_subset.ontr
# multi_thread (4): enc 323.3 MB/s, dec 326.5 MB/s, peak_rss 683.5 MB, round_trip OK
./build/ontzip enc --codec signal --block-size 8M corpora/signal_subset.ontr /tmp/sig_edge.ontz
./build/ontzip dec /tmp/sig_edge.ontz /tmp/sig_edge.dec && shasum -a 256 /tmp/sig_edge.dec
# b647f6ca...
./build/ontzip bench --codec signal --block-size 64M --threads 1 corpora/signal_subset.ontr
# container_bytes 56217043, 2 blocks, enc 84.5 / dec 90.8 MB/s
blood check && blood lint && blood test && blood build -o build/ontzip && ./build/ontzip selftest
```

### Algorithm (SEDG v1)

- **Predictor**: Signal A's 2-state Q8 soft-reset Kalman with `T = (sq*110+80)/160` (tmul=110), `ramp = max(1,(sq*2+5)/10)` (rnum=2), `inv_ramp = 32768/ramp`, `GAINS[age]` table; plus **AR(1) residual whitening** `ri = rk - ((prev_rk*16)>>8)` (a=16/256, prev_rk = previous Kalman residual, not reset).
- **Context (168)**: `lv` = 6 level buckets (Signal A normalization by read std); `stepmag` = 4 buckets of |rk| at last reset used at age 0/1; `age` 0,1,2-3,>=4; at age>=4 `mag` = 5 buckets of |prev rk|; sign = sign of previous Kalman residual (not reset). `ctx = base*2 + sign`.
- **Symbolization**: Signal A 144-symbol alphabet (exact |ri|<=3, widths 2..256, escape 143 + 32-bit raw), extra bits LSB-first.
- **Entropy coding**: single-state 12-bit rANS (TOT=4096, RANS_L=8388608, LUT NCTX*4096), exact largest-remainder frequency normalization.
- **Compact tables**: per-context 18-byte symbol bitmap XOR-delta vs previous context (1 byte k + k (index,xor) pairs, or 255 + 18 raw bytes), frequencies coded with Golomb-Rice k=5 (unary q + 5 bits; escape q>=32 + 13-bit raw). This cut 16-block table bytes from ~200 KB (Signal A encoding) to ~144 KB.
- **Header**: 42-byte fixed header (magic `SEDG`, version 1, flags, n_reads u32, raw_len u64, total_samples u64, nctx u16=168, nsym u16=144, prec u8=12, extra_bits_total u64) + optional 16-byte ONTR header + n_reads*54 metadata + firsts (2B) + sigq (1B) + means (2B) + stdq (2B) + table_len u32 + table bytes + state u32 + stream_len u32 + extra_len u32 + reversed rANS stream + extra bits.

### Phase 2 recipe measurements (all on `corpora/signal_subset.ontr`, 69,097,518 samples)

Baseline replicated (Signal A predictor, 156 ctx): H0(ri)=6.6166, H(ri|ctx)=6.5045, H(sym|ctx)+extra=6.5067, rANS12+extra=6.5112 bits/sample, table 13,446 B, est 56,255,749 B (actual 56,266,923 B).

1. **Dwell-state / step-edge separation** (`tools/analyze.c`): causal plateau running-mean predictor, mask = |x-p|>T, jump delta on edges, plateau residual on non-edges, entropy-coded mask (prev mask x age) + delta H0 + residual H(ctx age x prev-res-mag).
   - Best causal: T=30, W=8, running mean: rate 0.1634, **Hmask 0.6058, Hdelta 7.6958 (delta stream 1.2572), Hres 5.6714 (residual stream 4.7449), total 6.6079 bits/sample** — worse than direct 6.5045.
   - T=45: 6.6717; T=60: 6.7453; T=80: 6.8422; T=100: 6.9361. EWMA plateau worse (6.7382+). Lookahead-2 mask: T=30 6.6850, T=45 6.7473.
   - Edge split on Kalman residuals (mask = |ri|>T, same 156 ctx): T=30 6.5170, T=45 6.5150, T=60 6.5138 vs direct 6.5045 — worse; the mask is redundant with residual magnitude (chain rule) and the joint context model captures the heavy tail better.
2. **Multi-tap integer LPC with step reset** (`tools/analyze.c`): per-read Levinson-Durbin LS AR(p) quantized Q12, reset when |ri|>T.
   - AR2 LS raw T=40: H0 6.7235, H(ctx) 6.6192, rANS12+extra 6.6259, est 57,245,401 B.
   - AR4 LS raw T=40: H0 6.7229, H(ctx) 6.6179, rANS 6.6246, est 57,234,173 B.
   - AR2/AR4 LS on differences T=40: 6.6256 / 6.6263; T=80: 6.6268 / 6.6255; no reset: 6.6337 / 6.6327.
   - Fixed (2,-1): H0 7.4085 / Hctx 7.1665; fixed (1.5,-0.5): 7.0260 / 6.8427; delta: 6.6966 / 6.5998 / rANS 6.6074 (est 57,086,065 B).
   - All worse than Kalman 6.5045/6.5112. Alternative predictors (`tools/pred.c`): plateau mean best 6.5217, plateau LS line 6.7032+, median 6.5482, Holt best 6.5186, Kalman+AR1 6.5029 (small gain, adopted as AR1 a=16).
3. **Bit-plane splitting** (`tools/analyze.c`): residuals from Kalman predictor.
   - Zigzag split: H(lo)=6.4907, H(hi)=0.1440, H(lo|ctx)=6.3969, H(hi|ctx)=0.1298, **sum 6.5267 vs joint H(ri|ctx)=6.5045 (+0.0222 bits/sample worse)**; H(lo|hi)=6.4726; P(hi=0)=0.9815; zero runs 1,178,815 (0.0171/sample).
   - Signed split: H(lo)=6.5269, H(hi)=1.0240, H(hi|lo)=1.4204, P(hi=0)=0.4948.
4. **Per-read MAD noise adaptation** (`tools/analyze.c`):
   - Rice: global k=5 6.8174 bits/sample; per-read k 6.8167 (+4b/read), k hist k4:6 k5:236.
   - Per-read MAD(|ri|): p10=10 p25=10 p50=10 p75=11 p90=12 min=8 max=16 (very concentrated).
   - Per-read rANS table (K=8 MAD buckets, 144 sym): 6.6177 bits/sample (table 465 B, 3b/read); per-read own table upper bound: 6.6105 payload + 25,902 B tables = 6.6135. All worse than 6.51.
5. **Physical floor** (`tools/analyze.c`):
   - Flat windows (L=8, range<=45): 3,789,769 windows, 30,318,152 samples (43.88% of N), sigma 9.606, **H_noise 5.3092 bits/sample** (Gaussian 5.3110).
   - Local 64-window highpass: mean log2 sigma 4.2002 → avg Gaussian H **6.2473**; all-sample highpass sigma 20.707 → H **6.4192**.
   - Step detector (2-sample confirm, running mean W=16): T=45 rate 0.0826 Hmask 0.4112 Hdelta 8.1962 → **1.0880 bits/sample**; T=60 → 0.8733; T=80 → 0.6778.
   - Total floor ~6.0–6.5 bits/sample; 5.2 bits/sample is ~1.3 bits/sample below the measured floor.

### Optimization experiments that led to SEDG (`tools/opt.c`, `opt2.c`, `blocks.c`)

- Context search (single-block H): baseline 156 ctx H=6.5045; stepmag bucket at age 0/1 (228 ctx) H=6.4979; act EWMA x age4 x mag x lv x sign (1200 ctx) H=6.4907 but table 74.8 KB; stepmag@0/1 + act@age>=4 (588 ctx) H=6.4925, est1 56,184,785 B but est16 56,856,695 B (table overhead kills it in the 16-block container). Best container-adjusted: stepmag4 + prevsign_nr (168 ctx) + tmul=110 + AR1 a=16 + rnum=2 → est16 56,288,634 B (actual container 56,273,581 B).
- Table compression: baseline 16-block table bytes: current encoding 200,569 B; XOR bitmap 14,888 B + GR5 freqs 147,078 B = 161,966 B (saves 38.6 KB); delta-varint freqs 160,236 B (worse than GR5); bitmap dictionary 20,544 B (worse than XOR). For SEDG: table_cur 178,455 B → bitmap XOR 13,930 B + GR5 130,102 B = 144,032 B.
- Precision: prec13 payload -13,474 B but GR5 table +29,266 B → worse with GR5; prec14 worse. Alphabet refinement alpha1/alpha2: +778 B payload, no gain. Per-read tmul oracle: proxy gain 0.0019 bits/sample, actual +1,434 B only (not adopted). Lifting (even/odd): 6.5958 bits/sample (worse). Context expansion (act2, prev2, sigma, finer age/level/mag): payload gains 3–30 KB but table growth 8–40 KB/block → net loss in 16-block container.

### Integration

- `src/signal/edge.blood` (new, namespace `ontzip.signal.edge`): `encode_into` / `decode_into` with `ontzip.codec.CodecError`, magic `SEDG`.
- `src/signal/codec.blood`: `encode_into` now calls `ontzip.signal.edge.encode_into`; added `encode_kalman_into` (SKAL kept for callers/tests); `decode_into` dispatches `SEDG` → edge alongside `SKAL`, `SDW1`, `SLVL`, legacy `SFS1`.
- `tests/container_tests.blood`: updated max/auto-max magic expectations `SKAL` → `SEDG` (the only test change; all other tests unchanged).
- Root `blood check` ok, `blood lint` 0, `blood test` 103/103, `blood build` ok, `selftest` 9/9; CLI `enc --codec signal` (max) 56,273,581 B, `dec` SHA-256 matches.

### Files

- `experiments/sig-edge/package.blood`, `conformance.json`
- `experiments/sig-edge/src/codec.blood`, `src/main.blood` (stdio-v1 `encode`/`decode`, `bench`, `selftest`)
- `experiments/sig-edge/tests/codec_tests.blood` (4 tests)
- `experiments/sig-edge/bench/sigedge` (built binary)
- `experiments/sig-edge/tools/{common.h,analyze.c,opt.c,opt2.c,pred.c,blocks.c,dbg.c,*.txt}` (C analysis prototypes + outputs; binaries pruned)
- `src/signal/edge.blood`, `src/signal/codec.blood`, `tests/container_tests.blood`
- Conformance results: `docs/conformance/results.json` and `leaderboard.md` (sig-edge row: 56,221,896 B, 6.509 bits/sample, enc 92.8 / dec 100.0 MB/s, RSS 410.7 MB, PASS 9/9).

## PR

None. No commits or PRs per brief; changes left in the working tree.

## Needs

None blocking. Note for the maintainer: `SEDG` is now the best codec at both 8 MiB (56,273,581 B) and 64 MiB (56,217,043 B) block sizes, beating Signal E's `levels` at 64 MiB (56,250,698 B) by 33,655 B; `--signal-mode levels` remains available. The CLI `enc` default mode is still whatever `io.blood` sets (max for `--codec signal` now resolves to SEDG; `--signal-mode fast/rice/levels` unchanged).

## Cost

$0.00 (no-charge route), 25,944,691 tokens (uncached input 367,241; cache read 25,363,072; output 214,378; reasoning 121,008), 99 turns, model `deepseek/deepseek-v4.1-flash-1214-ads`.

## Lesson

The Phase 2 recipe (explicit edge mask + jump delta, multi-tap LPC, bit-plane split, per-read MAD tables) is consistently 0.02–0.10 bits/sample worse than a joint context rANS over a soft-reset Kalman residual: the mask is redundant with residual magnitude, residuals are already whitened, low/high byte correlation is lost by splitting, and per-read MAD is too concentrated (p10=10, p90=12) to adapt. Real gains came from compact table encoding (XOR-delta bitmap + Golomb-Rice k=5 frequencies, ~38 KB in the 16-block container) and small predictor/context refinements (step magnitude at age 0/1, previous-residual sign, AR(1) residual whitening, tmul=110, ramp multiplier 2). At 8 MiB blocks, per-block table bytes dominate container overhead: expanding contexts improves single-block H but loses in the container.
