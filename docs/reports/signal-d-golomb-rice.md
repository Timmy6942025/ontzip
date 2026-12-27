# Signal D: fast Golomb-Rice + rANS codec, SIMD kernels, entropy floor

## Outcome

Delivered a complete high-speed signal codec in `experiments/sig-fast/` (Blood package `sigfast`, entry `sigfast.main`), a reusable `std.simd` kernel set with scalar-vs-SIMD timings, and an entropy-floor analysis in C tools. All full-corpus round-trips are byte-exact on `corpora/signal_subset.ontr` (242 reads, 69,097,518 samples, 138,195,036 raw sample bytes, 138,208,120 B file; VBZ baseline 59,830,803 B = 0.8659 B/sample = 6.927 bits/sample).

### 1. Entropy floor analysis (`tools/floor.c`, `tools/predict*.c`, `tools/model2.c`, `tools/fastpath.c`)

Oracle segmentation (k=2.0, m=2, no merge; `tools/floor_k2_nomerge.txt`):
- 8,216,803 dwells (0.11892/sample, mean len 8.409, median 10); global robust sigma 12.1052.
- H0 constant-mean residual 5.9135; H0 linear-detrended 5.8107; H0 linear | sigma bucket (8) 5.4679; Gaussian entropy with per-dwell sigma_lin 5.5650; kurtosis 3.0424 (excess 0.0424).
- sigma_lin (L>=8) p10=7.35 p25=8.97 p50=11.13 p75=13.93 p90=17.38; sample-weighted p50=11.16 p95=30.0 mean=13.826.
- Side info: H(len)=0.4738 + H(level)=1.0484 + H(slope)=0.7136 = 2.2358 bits/sample (delta level 1.0092 -> 2.1966). Oracle linear + side info = 8.0465 bits/sample (worse than causal); oracle const-mean + side(len+level) = 7.4357.
- With merge pass (merge_mult=2; `tools/floor_k2_merge.txt`): 5,925,456 dwells (0.08575/sample, mean 11.661), H0 linear 5.9742, sigma-cond 5.7233, Gaussian 5.8021, side info 1.7580, oracle linear + side 7.7323. Still not competitive.

Causal predictor exploration (`tools/predict1.txt`, `predict2.txt`, `predict3b.txt`, `predict4b.txt`):
- delta H0 6.6967; EWMA s=2 t=40 6.6761; double soft Bayesian Kalman (ql=8, qs=.05, R=64, pstep=.05, qstep=4000, damp=.98) 6.6197; integer soft 1-state (K0=96, K1=0, damp=5, WTAB S=103.5/q=4000/p=.05) **6.6218** (best, no slope needed); 2-state integer 6.6226.
- Contexts with 1-state predictor: act_only(8) 6.6112, act_sign(24) 6.6029, act_age4(32) 6.5853, act_age(56) 6.5845, prevsign_age(120) 6.5669; Rice oracle_k 6.7627–6.8005; bit-length model 6.64–6.71.
- rANS empirical tables (`tools/model2_15.txt`, PROB_BITS=15, half=511 = 1024 syms + escape): 32 ctx H(ctx)=6.5591, rans=6.5683, +table=6.5759 bits/sample; 16 ctx H(ctx)=6.5667, rans=6.5769, +table=6.5807. PROB_BITS=12 (`model2_12.txt`): 32 ctx half=511 rans=6.7297; 16 ctx half=511 6.7465; half=255 6.6419/6.6485. PROB_BITS=14 (`model2_14.txt`): half=511 6.5836/6.5930.
- Frozen-predictor 16-sample runs (`tools/fastpath.txt`): k=5 covers 8.1% of samples total 6.7520 bits/sample; k=6 33.0% 6.8259; k=7 55.5% 7.3080; k=8 79.0% 8.1608 (ratio loss, rejected).
- **Conclusion:** causal floor is ~6.55–6.62 bits/sample (0.82–0.83 B/sample). 0.75 B/sample (6.0 bits) is not reachable with causal prediction. Noise floor alone is ~5.47–5.81 bits/sample; remaining bits = noise ~5.5 + steps ~0.9 + estimation/context ~0.2.

### 2. Codec (`src/codec.blood`, `src/rans.blood`, `src/predict.blood`, `src/bitio.blood`, `src/ontr.blood`)

Format: 32-byte header magic `SFST`, version 1, mode (0 Rice / 1 rANS), nctx, n_reads u32, raw_len u64, total_samples u64; then the 16-byte ONTR header verbatim, all n_reads*54 metadata, all n_reads*2 x0 samples. Rice: ktab[32] + LSB-first bitstream (8 zero pad bytes). rANS: 16*1024 u16 freq tables, lane_len[4], state[4], 4 lane word buffers, esc_len + escape bitstream.

- Predictor: 1-state integer soft-Kalman (level Q8, 64-entry WTAB two-component Gaussian innovation model S=103.5, qstep=4000, pstep=0.05, g=96+(w*160>>8), act EWMA, age since step).
- Rice mode: 32 contexts (act_age4), block-static k per context chosen by exact cost from u>>3 histogram, escape at q>=32 with 17-bit raw u, 32-bit refill bit writer.
- rANS mode: 16 contexts (act_age2), 1024 symbols (r in [-511,511] + escape 1023), PROB_BITS=15, static per-stream freq tables, 4 lanes, reciprocal-based encode, LUT decode.
- `encode_into` defaults to rANS; `encode_rice_into` is the fast mode; `decode_into` auto-detects mode. Interface matches `docs/SPEC.md` (`encode_into(raw, mut out)`, `decode_into(comp, raw_len, mut out)`).

Full-corpus results (best-of-3, `tools/final_run_1..3.txt`; load average 9.2–9.5 on 12 cores):

| mode | bytes | B/sample | bits/sample | vs VBZ | vs raw | enc MB/s | dec MB/s | peak RSS | roundtrip |
|---|---|---|---|---|---|---|---|---|---|
| Rice | 58,415,428 | 0.8454056 | 6.763245 | -2.37% | 2.366x | 155.2 | 279.3 | 461.7 MB | true |
| rANS | 56,854,889 | 0.8228210 | 6.582568 | -4.97% | 2.431x | 140.7 | 161.1 | 538.6 MB | true |

- rANS is 1,560,539 B (2.67%) smaller than Rice; Rice decodes 1.73x faster and encodes 1.10x faster.
- rANS 6.5826 bits/sample is 0.039 bits below H0 6.6218 (context modeling) and 0.0067 bits above the 32-ctx model +table (6.5759); our 16-ctx model +table is 6.5807, so the codec is within 0.002 bits/sample of its model.
- Rice 6.7632 is within 0.0005 bits/sample of the oracle-k model (6.7627).
- **1 GB/s decode target NOT met.** Bottleneck is the serial predictor+context dependency chain (~60–80 instructions/sample, ~25–30 cycles/sample), not bounds checks (hot loops are bounds-check-free after `requires` + fixed arrays + direct stores). 4-way rANS interleave does not help because the predictor is serial.

### 2b. Production integration (`src/signal/`, namespace `ontzip.signal.*`)

Integrated into the root package per maintainer request. Files: `src/signal/ontr.blood` (LE helpers + block parser), `src/signal/predict.blood` (1-state soft predictor), `src/signal/bitio.blood` (BitWriter/BitReader), `src/signal/rice.blood` (Rice payload), `src/signal/rans.blood` (4-lane rANS payload), `src/signal/codec.blood` (header + `encode_into`/`decode_into`/`encode_rice_into`). `make sync-codecs` regenerated `src/codec_glue.blood` with `HAS_SIGNAL=true`; `ontzip.signal.codec.encode_into(raw, mut out)` and `decode_into(comp, raw_len, mut out)` fail with `ontzip.codec.CodecError`.

Production hardening added on top of the experiment codec:
- **Headerless blocks:** container blocks 1..N start at a record boundary without the 16-byte ONTR header; `ontr.parse_block` detects the header by magic and the codec stores a `has_header` flag + 16-byte header slot (zeros when absent). Block 0's header `n_reads` is the file total, so records are parsed to the end of the block instead of trusting it.
- **Zero-sample records / empty ONTR:** records with `n_samples=0` store a 0 placeholder in the x0 array and are skipped in encode/decode; `coded_samples = sum(max(n-1,0))`; a 16-byte header-only ONTR round-trips. Fixes the conformance `zero_sample_record` trap.
- **Compact rANS tables:** freq tables are LEB128 varints (~19 KB/block instead of 32 KB) and the escape bitstream is omitted when empty.
- **Bounded encode memory:** residuals are packed into i16 `(ri << 4) | ctx` (sentinel -32768 + overflow list for |ri| > 2047; corpus max |ri| = 723, zero overflows) in a reusable 512K-sample (1 MB) buffer; reads longer than 512K samples use chunked encoding with predictor-state snapshots (35.8% of corpus samples, ~12% encode slowdown) instead of a per-read i32 buffer. Lane buffers pre-reserved at `coded/4`.
- **Decode bounds checks:** every refill/word/escape read is bounds-checked; corrupt/truncated input fails cleanly with `CodecError`.

End-to-end verification (exact commands):
```sh
cd ~/ontzip
export PATH="$HOME/.blood/bin:$PATH"
make sync-codecs && blood check && blood lint && blood test && blood build -o build/ontzip
./build/ontzip enc --codec signal --threads 4 < corpora/signal_subset.ontr | ./build/ontzip dec --threads 4 | shasum -a 256
# b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d  -   (matches corpora/signal_subset.ontr)
./build/ontzip bench --codec signal --threads 4 corpora/signal_subset.ontr
```
- **Streaming container:** 138,208,120 -> **57,007,237 B** (16 blocks, all signal) = **0.8250258 B/sample = 6.600207 bits/sample**, 2.424x vs raw, **4.72% below VBZ**; +152,348 B (+0.27%) over the single-block experiment result (per-block tables/headers). Round-trip SHA-256 matches `b647f6ca…`; pipe wall time 0.947 s for enc+dec+shasum.
- **Bench (in-memory, 16 blocks):** container 57,007,237 B, ratio 2.424x, single-thread enc 110.7 MB/s / dec 139.2 MB/s, multi-thread (4) enc 414.6 MB/s / dec 493.0 MB/s, round_trip OK (CRC32C + XXH64 + memcmp), peak_rss 693.3 MB (bench holds raw 138 MB + container 57 MB + decoded 138 MB + parallel copies in memory).
- **Streaming peak RSS (`/usr/bin/time -l`):** enc threads=1 30.3 MB, threads=2 47.6 MB, threads=4 68–72 MB; dec threads=1 27.6 MB, threads=2 42.9 MB, threads=4 ~70.6 MB. Codec own footprint is ~5.7 MB per concurrent encode (lanes 4.3 + residual buffer 1 + tables 0.4) and ~1.1 MB per concurrent decode (LUT 1 MB + tables); the rest is the pipeline's 3-block inflight budget (54.5 MB) + task-pool stacks. **<64 MB is met at threads=1–2; at threads=4 it is ~68–71 MB** — lowering `initial_inflight` cap from 3 to 2 or `INFLIGHT_BUDGET` to ~44 MB in `src/io.blood` (spine-owned) would bring threads=4 under 64 MB.
- **Conformance:** `tools/conformance.sh --experiment sig-fast` -> 56,854,897 B, 2.43x, 6.583 bits/sample, enc 140.2 MB/s, dec 153.4 MB/s, edges **9/9 PASS** (after fixing zero-sample records in the experiment package too). Production codec independently tested on the same 9 edge cases: 9/9 PASS, plus headerless multi-block (`--block-size 1024`, 7 blocks) PASS.
- **Root finish gate:** `blood check` ok; `blood lint` -> `ok: 0 lint findings` (after adding `@derive(Copy)` to `ontzip.signal.bitio.BitReader` and `ontzip.signal.ontr.BlockInfo`); `blood test` 77/77 pass; `blood build -o build/ontzip` ok. No commits.

### 2c. Rice escape decode fix (red-team repro)

Bug: `decode_rice_read` refilled with `if nbits <= 32 { refill }` (once). When an escape symbol (unary 32 zeros + 1 bit, then 17 raw bits) started with `nbits == 0`, the single refill loaded exactly 32 bits, so the terminator bit at position 32 was not loaded; `trailing_zeros(acc)` returned 64 on `acc == 0`, the escape branch shifted 33 bits and underflowed `nbits` to `0xFFFFFFFF`, desyncing the bit reader (repro: `CodecError.ChecksumMismatch`). Fix: `while nbits <= 32 { refill }` in `src/signal/rice.blood` (`decode_rice_read`) and `src/signal/bitio.blood` (`BitReader.read_unary`); same fix applied to the `experiments/sig-fast/` ledger copy. Escape value reconstruction (`unzigzag(17-bit u)`) was already correct.

Regression test: `tests/signal_tests.blood` -> `signal rice escape roundtrip` covers (a) 100 zeros + 32767 (encoder picks k<=11 and escapes the final residual) and (b) a hand-built valid Rice block for samples [0, 32767] with k=0 where the escape is the very first symbol (`nbits == 0`). Verified the test fails without the fix and passes with it.

Verification:
- `./build/ontzip dec experiments/redteam/build/repro_rice_escape.ontz /tmp/out_rice` -> rc 0, `dec: 207 -> 74 bytes, 1 blocks`; decoded samples `[0, 32767]`, container CRC32C + XXH64 verified.
- `./build/ontzip enc --codec signal-rice --threads 4 < corpora/signal_subset.ontr | ./build/ontzip dec --threads 4 | shasum -a 256` -> `b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d  -` (matches corpus); 138,208,120 -> **58,399,679 B** (16 blocks) = 0.8451777 B/sample = 6.761421 bits/sample (2.39% below VBZ).
- Root gate: `blood check` ok; `blood lint` exit 0 with 1 advice in spine-owned `ontzip.codec.encode_auto_impl` (0 findings in `src/signal/`); `blood test` 114/114 pass; `blood build -o build/ontzip` ok. No commits.

### 2d. SDW1 (`--codec signal-fast`) decode bounds-check fix (red-team repro)

Bug: `dec_fast` / `dec_fast_tail` in `src/signal/dwell.blood` called `std.bytes.load_u16_le(stream, sp)` unconditionally without checking `sp + 2 <= stream.len()`. A corrupted payload (or a stream shorter than the renormalizations consumed) made `sp` reach the stream end and trapped (`bounds_check in std.bytes.load_u16_le`). The red-team payload fuzz found 91 traps, all this load. `dec_tail` also read `raw[bpp >> 3]` without checking `bpp >> 3 < raw.len()`.

Fix in `src/signal/dwell.blood`:
- `dec_fast` / `dec_fast_tail`: `fails { ontzip.codec.CodecError }`, check `if sp + 2 > stream.len() { fail .Truncated }` before the load (valid streams always have 2 zero pad bytes, so `sp <= stream.len() - 2` holds at every symbol).
- `dec_tail`: `fails`, propagate `?` from `dec_fast_tail`, check `(bpp >> 3) >= raw.len()` before each raw bit read.
- `dec_lane` / `dec_chunk_scalar`: `fails`, propagate `?`.
- `decode_into`: `?` on all `dec_lane`/`dec_chunk_scalar` calls; check `outpos + READ_META + ns * 2 <= raw_len` before copying metadata/samples; replaced the wrapping lane-offset sum chain with progressive `rlens[c] > comp.len() - cur` / `rawlens[c] > comp.len() - cur` checks so corrupt lengths fail `.Truncated` instead of slicing out of bounds.

Regression test: `tests/signal_tests.blood` -> `signal dwell corrupted payloads fail cleanly` encodes a 2-read block with `ontzip.signal.dwell.encode_into`, verifies round-trip, then runs sampled truncations and single-byte flips across the payload through `decode_into` in `try/catch` (any trap aborts the test). Confirmed the test traps with the old code (`bounds_check in std.bytes.load_u16_le ... index 6 out of bounds for len 6`) and passes with the fix.

Verification:
- Repro: `./build/ontzip dec experiments/redteam/build/repros/sdw1_stream_end_trap.ontz /tmp/o` -> exit 1, `ontzip: codec error: CodecError.Truncated` (no trap).
- Payload fuzz (`experiments/redteam/tools/fuzz_codec_payloads.py --codec signal-fast --raw .../ontr_noise.ontr`, the red team's 169,089 B base): 1454 cases, `{"clean_fail": 1454}`, **0 traps** (was 91 traps / 1337 cases). Also 1455 cases on `ontr_randomwalk.ontr`: 0 traps.
- SDW1 encode size unchanged: `ontr_noise.ontr` 131,142 -> 169,089 B (matches red-team base); corpus `--codec signal-fast` 138,208,120 -> 56,818,260 B, SHA-256 `b647f6ca…` matches.
- My codec unchanged: `--codec signal-rice` 138,208,120 -> 58,399,679 B, SHA-256 `b647f6ca…` matches; default `--codec signal` (SEDG) 56,273,581 B, SHA-256 matches.
- Root gate: `blood check` ok; `blood lint` -> `ok: 0 lint findings`; `blood test` -> 122/122 pass; `blood build -o build/ontzip` ok; `./build/ontzip selftest` -> 9/9 passed. No commits.

### 3. SIMD kernels (`src/simd.blood`, run with `./bench/sigfast ../../corpora/signal_subset.ontr simd`)

4M samples (8 MB buffers), reps=5, best-of-3 (`tools/simd_bench_1..3.txt`; load average 8.5–9.5). All outputs verified equal (`ok=true`):

| kernel | scalar MB/s | SIMD MB/s | speedup |
|---|---|---|---|
| zigzag (i16x16) | 32,443 | 35,853 | 1.11x |
| abs (i16x16) | 59,248 | 59,336 | 1.00x (memory-bound) |
| delta (i16x16) | 47,897 | 54,710 | 1.14x |
| residual vs splat | 59,642 | 59,828 | 1.00x (memory-bound) |
| hist_buckets (8 thresholds, bitmask+popcount) | 1,602 | 9,845 | **6.13x** |
| stats (sum abs, sum sq via madd/reduce_add) | 15,449 | 25,320 | 1.64x |
| run_check (<32, bitmask==0xffff) | 69,717 | 72,300 | 1.04x |
| unpack6_add (12 B -> 16 i16) | 3,364 | 3,375 | 1.00x |
| unpack8_add (u8x16 widen + zigzag + add) | 10,479 | 31,468 | **3.00x** |
| rans4_state (4-lane u32x4) | 10,798 | 5,291 | 0.49x (scalar wins) |
| crc32c_scalar (table-driven) | 512 | — | — |
| xxh64_scalar | 24,006 | — | — |

Findings: SIMD wins where scalar cannot auto-vectorize — histogram 6.1x, 8-bit unpack+zigzag+add 3.0x, stats 1.6x, delta 1.1–1.7x. Elementwise kernels are memory-bandwidth-bound (~55–60 GB/s) so SIMD adds ~0–15%. rANS state update is latency-bound; scalar 4-way interleave is 2x faster than the vector version. End-to-end codec speed is unchanged because the serial predictor dominates.

### Commands

```sh
cd ~/ontzip/experiments/sig-fast
export PATH="$HOME/.blood/bin:$PATH"
# C floor/model tools (clang -O3 -o tools/<name> tools/<name>.c -lm; model2 variants with -DPROB_BITS=12/14/15)
./tools/floor ../../corpora/signal_subset.ontr
./tools/predict4 ../../corpora/signal_subset.ontr
./tools/model2_15 ../../corpora/signal_subset.ontr
./tools/fastpath ../../corpora/signal_subset.ontr
# Blood finish gate
blood check && blood lint && blood test
BLOOD_CPU=native blood build sigfast.main -o bench/sigfast --opt 3
./bench/sigfast ../../corpora/signal_subset.ontr both
./bench/sigfast ../../corpora/signal_subset.ontr simd
```

### Files (working tree, no commits)

- `experiments/sig-fast/package.blood` — package `sigfast`, entry `sigfast.main`.
- `experiments/sig-fast/src/types.blood` — `CodecError`.
- `experiments/sig-fast/src/ontr.blood` — ONTR v1 reader/writer LE helpers, `ontr_info`.
- `experiments/sig-fast/src/predict.blood` — 1-state soft predictor, WTAB/ACTB/AGEB, ctx16/ctx32, zigzag/unzigzag.
- `experiments/sig-fast/src/bitio.blood` — BitWriter/BitReader (LSB-first, 32-bit refills, escape unary=32 + 17 raw bits).
- `experiments/sig-fast/src/codec.blood` — Rice encode/decode, header, `encode_into`/`decode_into`.
- `experiments/sig-fast/src/rans.blood` — 4-lane rANS encode/decode, static tables, LUT.
- `experiments/sig-fast/src/simd.blood` — SIMD kernels + `run_simd_bench`.
- `experiments/sig-fast/src/main.blood` — CLI `sigfast <ontr> [rice|rans|both|simd]`.
- `experiments/sig-fast/tests/codec_tests.blood` — 3 tests (bitio roundtrip, zigzag roundtrip, predictor deterministic); all pass.
- `experiments/sig-fast/tools/` — `ontr.h`, `floor.c`, `predict.c`, `predict2.c`, `predict3.c`, `predict4.c`, `model2.c`, `fastpath.c`, binaries, and outputs `floor_k2_nomerge.txt`, `floor_k2_merge.txt`, `predict1.txt`, `predict2.txt`, `predict3b.txt`, `predict4b.txt`, `model2_12.txt`, `model2_14.txt`, `model2_15.txt`, `fastpath.txt`, `simd_bench_1..3.txt`, `final_run_1..3.txt`.

### Rejected experiments

- Explicit dwell side info: 2.24 bits/sample side info; oracle linear + side 8.05 bits/sample (worse than causal 6.58). Merge pass still 7.73.
- Rice mean-k vs oracle-k: 6.8790 vs 6.7627 at 32 ctx; chose exact-cost k selection from u>>3 histogram (hits oracle within 0.0005 bits).
- PROB_BITS=12 (6.6419/6.6485 half=255; 6.7297/6.7465 half=511) and 14 (6.5836/6.5930 half=511) vs 15 (6.5683/6.5769 half=511); 16 impossible with u16 freq (65536 > 65535).
- Gaussian model cross-entropy 7.09–7.14 bits/sample (mixture model 6.6553–6.6877) — rejected.
- k=7/8 run modes ratio loss (7.3080/8.1608 bits/sample); k=5 6.7520 covers only 8.1% of samples.
- 6-bit run packing: unpack6_add 3.4 GB/s with no SIMD gain vs 8-bit fast path 31.5 GB/s (3.0x) — prefer 8-bit.
- 4-way rANS SIMD state update: 5.3 GB/s vs scalar 10.8 GB/s — rejected.
- 2-state/double predictor (6.6197/6.6226) vs 1-state (6.6218): no gain worth extra state.
- 1 GB/s decode not reached; 0.75 B/sample is below the causal floor.

## PR

None. No commits made (per crew rules); all changes are in the working tree under `experiments/sig-fast/`.

## Needs

1. **Peak RSS at threads=4 is ~68–71 MB, above the <64 MB target** (threads=1: 30.3 MB enc / 27.6 MB dec; threads=2: 47.6 / 42.9 MB). The codec's own footprint is ~5.7 MB per concurrent encode and ~1.1 MB per concurrent decode; the rest is the pipeline's 3-block inflight budget (54.5 MB) plus task-pool stacks. If <64 MB at threads=4 is required, the spine can lower `initial_inflight` cap from 3 to 2 or `INFLIGHT_BUDGET` to ~44 MB in `src/io.blood` (spine-owned; I did not edit it).
2. **Target reality check:** 0.75 B/sample and 1 GB/s decode are not reachable with this design. 0.75 B/sample is below the causal floor (~6.55–6.62 bits/sample); 1 GB/s would need a different architecture (block-parallel decode with independent predictors per block, or a SIMD-friendly fixed predictor with periodic resets). Flag for a decision if 1 GB/s is a hard requirement.
3. Optional next steps: adaptive/per-block rANS tables to close the 0.0067 bits gap to the 32-ctx model; 32-ctx rANS (32 KB extra tables = 0.0037 bits/sample, net gain ~0.004 bits — marginal); block-parallel decode for speed; raw fallback inside the signal codec for tiny blocks (currently explicit `--codec signal` on a <1 KB block emits ~16 KB of tables; auto mode falls back to delta).

## Cost

$0.00 (no-charge route), ~58.3M tokens, 283 turns at report time.

## Lesson

- Causal floor is ~6.55–6.62 bits/sample; 0.75 B/sample is below it. Noise floor ~5.47–5.81; steps ~0.9; estimation/context ~0.2.
- PROB_BITS=15 is the sweet spot for u16 rANS freq tables: 12 loses 0.07–0.17 bits, 14 loses 0.015–0.025, 16 overflows u16.
- 16 ctx vs 32 ctx: 32 ctx saves ~0.008 bits/sample entropy but costs 32 KB extra tables (0.0037 bits/sample at 69M samples) — net ~0.004 bits; 16 ctx chosen for speed/table size.
- SIMD: histogram via bitmask+popcount is the big win (6.1x); widening unpack+zigzag+add 3.0x; memory-bound elementwise kernels are bandwidth-limited; rANS state update is latency-bound, scalar 4-way wins.
- 6-bit run packing is slower than the 8-bit fast path because scalar bit unpack dominates; prefer 8-bit.
- Rice exact-cost k selection from u>>3 histogram hits oracle-k within 0.0005 bits/sample.
- Machine load was 8.5–16 on 12 cores; timings are best-of-3 and noisy.
- Production container blocks after block 0 are headerless record-aligned slices, and block 0's ONTR header `n_reads` is the file total, not the block count; parse records to the end of the block.
- Zero-sample records need explicit handling (placeholder x0, `coded = sum(max(n-1,0))`); they trapped the first conformance run.
- Varint freq tables cut rANS table overhead from 32 KB to ~19 KB per 8 MiB block; per-block tables cost +0.27% vs the single-block experiment result.
- Chunked rANS encoding with packed i16 `(ri<<4)|ctx` residuals (512K-sample buffer, sentinel + overflow list) cut encode RSS from 60 MB to 30 MB single-thread at ~12% encode slowdown; corpus max |ri| = 723 so the overflow path never fires.
- Streaming RSS at threads=4 is dominated by the pipeline's 3-block inflight (54.5 MB budget) + task-pool stacks, not the codec (~5.7 MB/encode, ~1.1 MB/decode).
