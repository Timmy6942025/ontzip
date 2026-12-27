# Signal E — level dictionary + dwell-time modeling + two-pass segmentation

Thread `experiment`. Work in `~/ontzip/experiments/sig-levels/` (package `sig_levels`) and root `src/signal/levels.blood` + `src/signal/codec.blood` + mode plumbing. No commits, no PR.

## Outcome

Shipped a lossless ONTR v1 signal codec (`SLVL` v1) that is the **new single-block compression leader** and the **new CLI container leader at 32/64 MiB block sizes**:

| Metric | Value |
|---|---|
| Experiment conformance (`sig-levels`, blood-harness) | **56,229,696 B** = 2.46x, **6.510 bits/sample**, 0.8138 B/sample |
| Experiment speed (conformance) | enc 84.2 MB/s, dec 72.6 MB/s, RSS 499.4 MB |
| Conformance edge cases | **9/9 PASS** (empty input clean reject, empty ONTR, zero-sample record, one record, one sample, max int16, all-zero, multi-record, 1M-sample read) |
| Round-trip SHA-256 raw = decoded | `b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d` |
| C prototype (`slvl_v8.c`, fixed LV_TAB) | 56,229,688 B = 0.81377 B/sample = 6.510 bits/sample; enc 1.66 s (~83 MB/s), dec 1.91 s (~72 MB/s); SHA-256 match |
| vs POD5 VBZ 59,830,803 B (6.927 bits/sample) | **6.02% smaller** (3,601,107 B) |
| vs signal D baseline 57,007,237 B (6.6002 bits/sample) | **1.36% smaller** (777,541 B) |
| vs sig-kalman 56,266,923 B (6.514 bits/sample) | **0.066% smaller** (37,227 B) |
| vs sig-dwell 56,732,772 B (6.568 bits/sample) | **0.89% smaller** (503,076 B) |
| CLI container, `--signal-mode levels --block-size 67108864` (2 blocks) | **56,250,698 B** = 2.457x; 1T enc 77.8 / dec 73.6 MB/s; 4T enc 152.5 / dec 145.7 MB/s; RSS 776.1 MB; round-trip OK |
| CLI container, `--signal-mode levels --block-size 33554432` (4 blocks) | **56,301,966 B**; round-trip OK |
| CLI container, `--signal-mode levels --block-size 8388608` (16 blocks) | 56,655,076 B (worse than kalman 56,376,557 B: per-block tables cost ~28 KB/block); round-trip OK |
| CLI container, default `--signal-mode max` (kalman, 8 MiB blocks) | 56,376,557 B (unchanged; default kept) |
| Root finish gate | `blood check` ok, `blood lint` 0 findings, `blood test` 93/93, `blood build` ok |
| Root CLI round-trip | `enc --codec signal --signal-mode max` 56,376,557 B, `dec` SHA-256 matches; `levels` at 64 MiB 56,250,698 B, SHA-256 matches |

### Algorithm

- **Parser**: ONTR v1 with header or headerless record-aligned blocks; also handles a container first block that carries the 16-byte ONTR header plus only a subset of records (parses records until `raw_len`, like kalman).
- **Per-read metadata**: mean (i16), sigma from median |d2| histogram (`sq = round(med*2.421)`, clamp 1..255), **std_q = isqrt(sum2/n - mean^2)** (u16), first sample (i16), 54-byte ONTR metadata.
- **Predictor**: 1-state soft-reset Kalman (integer Q8): `T = ((sq*99+80)/160 * 288 + 128) >> 8`, `ramp = max(1, ((sq*3+5)/10 * 320 + 128) >> 8)`, `inv_ramp = 32768/ramp`, `kmult = clamp(256 + 4*(sq-48), 128, 512)`, `k0 = (low32(GAINS[age]) * kmult) >> 8`; `lvl_u = level + ((ri*k0)>>8)`, `level = lvl_u + ((w*((x<<8)-lvl_u))>>8)`; reset (`age=0, prev=0, stepsign=sign(ri)`) when `w > 128`, else `age+=1, prev=ri`.
- **Context (540)**: `lv` = 6 buckets of `dn = ((level>>8)-read_mean)*16*inv_std >> 20` (`inv_std = 1048576/std_q`, thresholds -16,-6,0,6,16); `age` 9 buckets (0,1,2,3,4-7,8-15,16-31,32-63,64+); `pab` 5 buckets of |prev| (<6,<12,<24,<48,>=48); `stepsign` 2 (sign of last reset jump, persists across non-reset samples). `ctx = ((agb*6+lv)*5+pab)*2 + (stepsign<0)`.
- **Symbolization (144)**: exact |ri|<=3 (7 symbols), then widths 2,4,8,16,32,64,128,256 with 12/8/8/8/8/8/8/8 buckets per sign (136 range symbols), escape 143 + 32-bit raw. Extra bits LSB-first.
- **Entropy coding**: 4-lane rANS (12-bit precision, TOT=4096, RANS_L=8388608, lanes by global residual index & 3), exact 12-bit normalized frequencies, packed `fstab` (`freq | start<<16`), full u8 LUT (540×4096 = 2.2 MB).
- **Tables**: presence bitmap (540 bits = 68 B) + per-present-context 18-byte symbol bitmap + u8 freq with 255 escape + u16 (exact frequencies, no quantization). 42,006 B single-block (vs 37,870 B for the earlier q8+RLE quantized tables; exact tables save 9,696 B payload and cost 4,136 B tables, net 5,560 B).
- **Header**: 42-byte fixed header (magic `SLVL`, version 1, flags, n_reads u32, raw_len u64, total_samples u64, nctx u16=540, nsym u16=144, prob_bits u8=12, extra_bits_total u64) + optional 16-byte ONTR header + n_reads*54 metadata + firsts (n_reads*2) + sigq (n_reads) + means (n_reads*2) + stdq (n_reads*2) + tables + 4 states + 4 lane lengths + 4 reversed lane streams + extra_len + extra bits.

### Integration

- `src/signal/levels.blood` (new, namespace `ontzip.signal.levels`): `pub fn encode_into(raw, mut out)` / `pub fn decode_into(comp, raw_len, mut out)` using `ontzip.codec.CodecError`; magic `SLVL`.
- `src/signal/codec.blood`: added `pub fn encode_levels_into(raw, mut out)`; `decode_into` dispatches `SLVL` → `ontzip.signal.levels.decode_into` (alongside `SKAL`, `SDW1`, legacy `SFS1`). Default `encode_into` remains kalman (best at the default 8 MiB block size).
- `src/codec.blood` / `src/codec_glue.blood` / `src/io.blood`: added `SIGNAL_MODE_LEVELS = 3`, name `"levels"`, wired `signal_encode_mode(3)` → `encode_levels_into`; CLI `--signal-mode levels` works. (Signal H's max/fast/rice modes preserved.)
- `tests/levels_tests.blood` (new): 4 tests — full ONTR round-trip, headerless block round-trip, edge cases (empty ONTR, zero-sample record, one sample, max int16, all-zero), corrupt/truncated rejects. Root `blood test` 93/93.

### Physical floor: <5.2 bits/sample / <45 MB is unreachable losslessly

Measured on `corpora/signal_subset.ontr` (69,097,518 samples; 138,208,120 B):

- **Noise entropy**: flat-window (range <= 45) sigma 7.67, kurtosis 3.17, H_noise **4.984 bits/sample**; local 64-window highpass sigma median 12.41, average Gaussian entropy **5.684 bits/sample**; all-samples highpass sigma 20.71, H_noise **6.116 bits/sample** (includes level drift/steps). My own dwell analysis: E[log2 sigma_dwell] = 3.507 for L>=8 → 0.5*log2(2*pi*e) + 3.507 = **5.554 bits/sample**; oracle linear-detrended residual H0 5.457 (maintainer) / 5.81 (Signal D).
- **Step/level cost**: robust detector T=45 (2-sample confirm, running-mean level) step rate 8.31%, Hmask 0.413, Hdelta 8.195 → **1.093 bits/sample**; T=60 → 0.880; T=80 → 0.687. Codec reset events (|e|>37): rate 12.22%, Hmask 0.536, Hdelta 7.895 → 1.501 bits/sample. My step-cost estimate: rate ~0.11/sample, H(flag) ~0.5 bits/sample, jump entropy ~8.1–8.5 bits → ~0.9–1.4 bits/sample.
- **Total floor**: noise 4.98–6.12 + level/step 0.7–1.1 = **~6.5 bits/sample** (optimistic combination 4.98+1.09 = 6.07 > 5.2). The shipped codec at **6.510 bits/sample** is essentially at the causal floor. <5.2 bits/sample / <45 MB is ~1.3 bits/sample below the measured floor and is **not reachable losslessly** on this corpus.

### Negative / rejected experiments (measured)

- **Two-pass explicit dwell side info**: H(L)=4.05, H(dLevel)=8.52, H(slope)=8.12 → side info 2.39 bits/sample + residual 5.26 = **7.66 bits/sample**; oracle plateau segmentation 7.66–7.92; transmitted 1-bit edge mask + jump delta + plateau residual best **6.6191** (T=900, W=16: step_rate 0.1146, Hmask 0.4880, Hdelta 8.078, Hplat 5.8790); codec-threshold edge split 6.5881–6.6211. All worse than direct residual coding: the mask is redundant with residual magnitude.
- **Level dictionary / dwell-time MI**: MI(L_i;L_{i+1})=0.012, MI(L_i;|jump|)=0.010, MI(|jump_i|;|jump_{i+1}|)=0.000, MI(level;sigma)=0.052, MI(L_i;level)=0.023; per-dwell sigma autocorr ~0.12–0.14; per-dwell sigma vs read sigma E[log2] diff 0.115 bits but non-causal; oracle per-dwell R in GSF saved 0.057 bits, online inverse-gamma R only ~0.009 bits.
- **GSF (Gaussian-sum filter K=24 + Student-t df=7 + online R)**: NLL ~6.60–6.63 bits/sample, worse than context rANS (6.545 H(ctx40)).
- **Multi-tap LPC / bit-plane / per-read MAD** (Signal B + my checks): float AR(1..4) 6.5498–6.5634 (no gain); integer AR(1) 6.5483 (−0.0015 bits); bit-plane split Hlo 6.4292 + Hhi 0.1376 = 6.6227 (+0.073 worse); per-read Rice 6.8256, per-read rANS 6.6163+0.0073 table = 6.6236, read-MAD context 6.5488 vs 6.5469 (no gain).
- **Context variants** (on my predictor, exact tables, 144 symbols, new params): 540 (age9×lv6×pab5×stepsign2) **56,229,696 B**; 156 (Signal A-style) 56,273,899 B; 300 56,351,801 B; 270 56,380,209 B; 1080 (540×lastjump) 56,354,489 B. 540 is the sweet spot.
- **Symbol alphabet**: 168 symbols 56,338,365 B vs 144 symbols 56,321,127 B at the same stage (144 wins by 17,238 B).
- **Table encoding**: q8+shift+RLE 56,287,928 B vs exact compact 56,282,368 B at the same stage (exact wins by 5,560 B); presence bitmap saves another 1,048 B.
- **Predictor params**: TM=288, RM=320, K0M=256, BETA=4, K1M=0 best (56,229,688 B C). K1M=256 (slope) was worse by ~3 KB; K0M=208/240 worse; TM=256 worse by ~15 KB; RM=240 worse by ~1.5 KB.
- **Parallel decode experiments** (C): 8 chunks/lane 56,400,500 B dec 0.881 s; 16 lanes 56,403,023 B dec 0.945 s; 4 lanes 56,399,234 B dec 0.827 s; 3 lanes 56,398,881 B dec 0.76 s; 2 lanes 56,398,633 B dec 0.92 s; single-stream 56,398,352 B dec 1.43 s. Full LUT 0.881 s vs coarse LUT+scan 1.000 s; packed u32 LUT 2.90 s (cache misses); per-lane extra streams 0.897 s (no gain); branchless renorm + 64-bit bit reader + table-driven unsym gave the main speedup (1.43 s → 0.88 s). The Blood codec uses the simpler single-stream 4-lane design (dec ~73 MB/s); the C parallel prototypes did not beat the size and are not integrated.
- **C prototype LV_TAB bug**: the first C version had a 62-entry LV_TAB (missing two 5s), which made dn=30,31 map to 0 instead of 5 and cost 26,791 B; fixed to 64 entries, C matches Blood (56,229,688 vs 56,229,696 B, 8-byte header/harness difference).

### Files

Experiment (`~/ontzip/experiments/sig-levels/`):
- `package.blood` (name `sig_levels`, entry `sig_levels.main`)
- `src/codec.blood` (full codec, 540 contexts, 144 symbols, exact compact tables, stdq, stepsign)
- `src/main.blood` (selftest + bench)
- `tests/codec_tests.blood` (10 tests)
- `proto/slvl.c`, `slvl_opt.c`, `slvl_v2.c` … `slvl_v8.c`, `slvl_par*.c`, `slvl_ctx80.c`, `slvl_pack.c`, `gsf*.c`, `oracle_causal.c`, `analyze.c`, `dwell_stats.c`, `sigma_ac.c`, `kalman_*.c`, `ctx_search*.c`, `alphabet_test.c`, `param_ctx.c`, `dump_tables.c` (analysis/prototypes; `slvl_v8.c` is the final C prototype)

Root (`~/ontzip/`):
- `src/signal/levels.blood` (new: namespace `ontzip.signal.levels`, `encode_into`/`decode_into`, magic `SLVL`)
- `src/signal/codec.blood` (added `encode_levels_into`; `decode_into` dispatches `SLVL`)
- `src/codec.blood`, `src/codec_glue.blood`, `src/io.blood` (added `SIGNAL_MODE_LEVELS=3`, name `"levels"`, `signal_encode_mode(3)`, CLI `--signal-mode levels`)
- `tests/levels_tests.blood` (new: 4 tests)

### Commands

```sh
cd ~/ontzip
export PATH="$HOME/.blood/bin:$PATH"
# experiment
cd experiments/sig-levels && blood check && blood lint && blood test && blood build
cd ~/ontzip && tools/conformance.sh --experiment sig-levels
# 56,229,696 B  ratio 2.46x  6.510 bits/sample  enc 84.2 MB/s  dec 72.6 MB/s  rss 499.4 MB  edges 9/9
# root
blood check && blood lint && blood test && blood build
./build/ontzip enc --codec signal --signal-mode max corpora/signal_subset.ontr /tmp/sig_max.ontz
# enc: 138208120 -> 56376557 bytes, 16 blocks
./build/ontzip dec /tmp/sig_max.ontz /tmp/sig_max.dec && shasum -a 256 /tmp/sig_max.dec
# b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d
./build/ontzip enc --codec signal --signal-mode levels --block-size 67108864 corpora/signal_subset.ontr /tmp/sig_lv.ontz
# enc: 138208120 -> 56250698 bytes, 2 blocks
./build/ontzip dec /tmp/sig_lv.ontz /tmp/sig_lv.dec && shasum -a 256 /tmp/sig_lv.dec
# b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d
./build/ontzip bench --codec signal --signal-mode levels --block-size 67108864 corpora/signal_subset.ontr
# container_bytes 56250698, 1T enc 77.8 / dec 73.6 MB/s, 4T enc 152.5 / dec 145.7 MB/s, peak_rss 776.1 MB, round_trip OK
```

## PR

None. No commits made; changes are in the working tree (`experiments/sig-levels/`, `src/signal/levels.blood`, `src/signal/codec.blood`, `src/codec.blood`, `src/codec_glue.blood`, `src/io.blood`, `tests/levels_tests.blood`).

## Needs

Nothing blocking. Tradeoffs for the maintainer:
- `levels` is the single-block leader (56,229,696 B, 6.510 bits/sample) and the CLI container leader at 32/64 MiB blocks (56,301,966 / 56,250,698 B), but at the default 8 MiB block size its per-block tables (~28 KB/block) make it 56,655,076 B vs kalman 56,376,557 B. The default `--signal-mode max` (kalman) and 8 MiB block size are unchanged; `--signal-mode levels --block-size 67108864` gets the best container size.
- Decode speed is ~73–75 MB/s single-thread (vs kalman ~95–107 MB/s, dwell ~561 MB/s); 4-thread levels is ~146 MB/s. The 500 MB/s single-thread target is not met by any high-compression codec; dwell remains the fast mode.
- If the maintainer prefers levels as the default at a larger block size, changing `DEFAULT_BLOCK_SIZE` or the default signal mode is a one-line change; I left the default as kalman/8 MiB to avoid regressing the existing container.

## Cost

No external spend. Work done in-session: C prototype sweeps (~40 runs over 69M samples), Blood codec rewrite, root integration, conformance + root finish gate.

## Lesson

The causal floor for this corpus is ~6.5 bits/sample: noise entropy alone is 4.98–6.12 bits/sample and level/step cost is 0.7–1.1 bits/sample, so <5.2 bits/sample is not reachable losslessly. Explicit dwell/edge side info, multi-tap LPC, bit-plane splitting, per-read MAD, and GSF all lose to a joint Kalman + context rANS model. What paid off: per-read std normalization of the level context, `stepsign` (sign of last reset jump) instead of prev-residual sign, 144-symbol alphabet, exact compact frequency tables, and tuned predictor params (TM=288, RM=320, K0M=256, BETA=4, K1M=0). Watch table overhead: 540 contexts cost ~42 KB per block, which wins single-block and 32/64 MiB blocks but loses at 8 MiB blocks; block-size-aware context counts are the next lever if levels should become the 8 MiB default.

## Red-team fix (2026-12-26)

**Trap:** `experiments/redteam/build/repros/slvl_freq_sum_trap.ontz` → `bounds_check in ontzip.signal.levels.build_tables at src/signal/levels.blood:301: index 2211840 out of bounds for len 2211840`. Root cause: `decode_into` parsed the freq table and called `build_tables` without validating each context's sum == TOT (4096); a corrupted freq made `cum + k` exceed TOT and write past `lut`. Payload fuzz also found a flip@8 trap (corrupted `n_reads` shifted metadata offsets and produced huge sample counts).

**Fix in `src/signal/levels.blood` (and mirrored in `experiments/sig-levels/src/codec.blood`):**
- Validate each present context's frequencies: every `fv <= TOT`, and the per-context sum must equal `TOT` (4096); otherwise fail `CodecError.Invalid { reason: "levels bad table" }` before `build_tables`.
- Validate metadata sample counts before decoding: sum `n` over all reads; if `total_n > raw_len/2` or `(has_header?16:0) + n_reads*54 + total_n*2 != raw_len`, fail `CodecError.Invalid { reason: "levels length mismatch" }`. This bounds the decode loop to `raw_len/2` samples and rejects corrupted `n_reads`/metadata.
- Guard `fc == 0` (absent/unused context referenced by a corrupted stream) → fail `CodecError.Invalid { reason: "levels bad stream" }`.
- Bound the rANS renorm loop to 4 iterations (valid data needs at most 2) → fail `CodecError.Invalid { reason: "levels bad stream" }` instead of an infinite loop on zero states/bytes.

**Regression tests (`tests/levels_tests.blood`, 3 new, total 7 levels tests):**
- `levels freq sum corruption rejected` — corrupts the first present context's freq to 4097 (> TOT) and asserts a clean `Invalid`/`Truncated` rejection.
- `levels n_reads flip rejected` — flips byte 8 (`n_reads`) and asserts a clean rejection.
- `levels metadata length mismatch rejected` — sets a metadata `n` to `0xFFFFFFFF` and asserts a clean rejection.

**Verification (final `build/ontzip` 02:49:11, 1,282,803 B):**
- Repro: `./build/ontzip dec experiments/redteam/build/repros/slvl_freq_sum_trap.ontz /tmp/o` → exit 1, `ontzip: codec error: CodecError.Invalid { reason: levels length mismatch }` (no trap).
- flip@8 on a valid 249,978-byte SLVL payload → exit 1, `CodecError.Invalid { reason: levels length mismatch }`; flips at 0/4/5/12/28/30/32/42/150 all exit 1 with `BadMagic`/`BadVersion`/`Invalid`/`ChecksumMismatch`.
- Payload fuzz (`fuzz_codec_payloads.py --codec signal-levels --raw ontr_noise.ontr --random 0`): **1,222 cases, all clean_fail, 0 traps/crashes/timeouts**.
- `blood check` ok; `blood lint` 0 findings; `blood build` ok; `blood test` **122/122 passed** (with `BLOOD_TEST_TIMEOUT_MS=240000` under load average ~280; levels tests 7/7 pass; one FASTQ flip test timed out at 120s under load but passes alone with a 240s timeout in 141s); `./build/ontzip selftest` **9/9 passed**.
- Conformance `sig-levels`: **56,229,696 B, 6.510 bits/sample, edges 9/9 PASS** (size unchanged; speed numbers in that run were load-affected).
- Corpus round-trip unchanged: `enc --codec signal --signal-mode levels --block-size 67108864 corpora/signal_subset.ontr` → **56,250,698 B**, `dec` SHA-256 `b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d` matches.
