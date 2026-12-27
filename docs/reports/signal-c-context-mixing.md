# Signal C — context-mixing / bitplane / LPC codec

Thread `experiment`. Work in `~/ontzip/experiments/sig-cm/` (package `sig_cm`) and integrated into root `src/signal/scm.blood` + `src/signal/codec.blood` + signal-mode wiring. No commits, no PR.

## Outcome

**Verdict: the Phase 2 target <5.2 bits/sample (<45 MB, 44,913,386 B) is not reachable losslessly on `corpora/signal_subset.ontr`.** Signal G's floor analysis (`docs/reports/signal-g-noise-floor.md`) measured the free-side-info noise floor at **5.11–5.17 bits/sample (44.2–44.6 MB)** with oracle dwell segmentation, dwell levels, slopes, and per-dwell sigma given to the decoder for free. Paying only for the per-dwell sigma bucket (8 buckets) raises the cost to **5.4547 bits/sample = 47,113,278 B (47.11 MB)**, already above the 45 MB target; paying for the dwell structure (lengths + level changes) gives **~6.73–6.83 bits/sample (58.1–59.0 MB)**. The best causal lossless codec is **SCM1 at 56,071,332 B = 6.4918 bits/sample = 0.8115 B/sample (2.4649x)**, **1.292 bits/sample (11.16 MB) above the 5.2 target**. The gap is the dwell/step structure cost, not the noise.

**New best codec shipped and integrated: SCM1** — 1-state sigma-scaled soft-reset predictor + 1080-context static range coder (144-symbol alphabet, adaptive table coding, adaptive extra-bit coding). It beats:

| Baseline | Bytes | bits/sample | SCM1 delta |
|---|---:|---:|---:|
| POD5 VBZ (sum) | 59,830,803 | 6.9271 | **−3,759,471 B (−6.28%)** |
| Signal D baseline | 57,007,237 | 6.6002 | **−935,905 B (−1.64%)** |
| Signal E levels (single-block) | 56,229,696 | 6.5102 | **−158,364 B** |
| Signal F edge SEDG (single-block) | 56,221,896 | 6.5093 | **−150,564 B** |
| Prior integrated max mode (8 MiB CLI) | 56,273,581 | 6.5153 | **−202,249 B** (single-block) |

### Exact numbers

| Metric | Value |
|---|---|
| Experiment bench (`bench <ontr> static`, SCM1 payload) | **56,071,332 B** = 0.8115 B/sample = **6.4918 bits/sample** = 2.4649x; enc **64.5–65.3 MB/s**, dec **56.0–65.7 MB/s**, peak RSS **533.0 MB**, roundtrip=true |
| Experiment conformance (`sig-cm`, stdio harness; +8 B raw_len prefix) | **56,071,340 B** = 2.46x = **6.492 bits/sample**; enc **61.7 MB/s**, dec **59.7 MB/s**, peak RSS **419.2 MB**, edges **9/9 PASS** |
| Root integrated conformance (`integrated-signal`, `src/signal/codec.blood` encode_into on full corpus) | **56,071,340 B** = 2.46x = **6.492 bits/sample**; enc **65.3 MB/s**, dec **67.8 MB/s**, peak RSS **418.1 MB**, edges **9/9 PASS** |
| Root CLI `bench --codec signal --block-size 8M --threads 1` (16 blocks, SEDG) | **56,273,581 B** = 2.4560x = **6.5153 bits/sample**; enc **88.5 MB/s**, dec **97.4 MB/s**, round_trip OK |
| Root CLI `bench --codec signal --block-size 32M --threads 1` (4 blocks, SCM1) | **56,206,151 B** = 2.4590x = **6.5075 bits/sample**; enc **63.3 MB/s**, dec **70.6 MB/s**, round_trip OK |
| Root CLI `bench --codec signal --block-size 64M --threads 1` (2 blocks, SCM1) | **56,113,986 B** = 2.4630x = **6.4968 bits/sample**; enc **63.7 MB/s**, dec **68.5 MB/s**, round_trip OK |
| Root CLI conformance `integrated-cli-signal-1t` (default 8 MiB blocks) | **56,273,581 B** = 2.46x = **6.515 bits/sample**; enc **86.9 MB/s**, dec **99.8 MB/s**, RSS **37.6 MB**, edges **9/9 PASS** |
| Root CLI conformance `integrated-cli-signal-4t` | **56,273,581 B** = 2.46x = **6.515 bits/sample**; enc **166.8 MB/s**, dec **241.8 MB/s**, RSS **59.6 MB**, edges **9/9 PASS** |
| Root CLI conformance `integrated-cli-auto-4t` | **56,818,260 B** = 2.43x = **6.578 bits/sample**; enc **347.3 MB/s**, dec **990.2 MB/s**, RSS **52.2 MB**, edges **9/9 PASS** |
| SHA-256 raw = decoded | `b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d` (pipe round-trip verified at 64M SCM and 8M edge) |
| Root finish gate | `blood check` ok; `blood lint` 0 findings in Signal C files (2 pre-existing warnings + 1 advice in spine-owned `src/io.blood`); `blood test` **117/117**; `blood build` ok; `./build/ontzip selftest` **9/9** |
| Experiment finish gate | `blood check` ok; `blood lint` **0 findings**; `blood test` **9/9**; `blood build` ok; bench roundtrip=true |

Commands:
```sh
cd ~/ontzip
export PATH="$HOME/.blood/bin:$PATH"
# experiment
cd experiments/sig-cm && blood check && blood lint && blood test && blood build -o bench
./bench ~/ontzip/corpora/signal_subset.ontr static
# codec=static comp=56071332 B/sample=0.8114 bits/sample=6.491 enc=64.5 MB/s dec=56.0 MB/s rss=533004288 roundtrip=true
cd ~/ontzip
tools/conformance.sh --experiment sig-cm
# 56,071,340 B  ratio 2.46x  6.492 bits/sample  enc 61.7 MB/s  dec 59.7 MB/s  rss 419.2 MB  edges 9/9
tools/conformance.sh --experiment integrated-signal
# 56,071,340 B  ratio 2.46x  6.492 bits/sample  enc 65.3 MB/s  dec 67.8 MB/s  rss 418.1 MB  edges 9/9
tools/conformance.sh --experiment integrated-cli-signal-1t
tools/conformance.sh --experiment integrated-cli-signal-4t
tools/conformance.sh --experiment integrated-cli-auto-4t
# root CLI block-size sweep
./build/ontzip bench --codec signal --block-size 8M --threads 1 corpora/signal_subset.ontr
# container_bytes 56273581, 16 blocks (SEDG), enc 88.5 / dec 97.4 MB/s, round_trip OK
./build/ontzip bench --codec signal --block-size 32M --threads 1 corpora/signal_subset.ontr
# container_bytes 56206151, 4 blocks (SCM1), enc 63.3 / dec 70.6 MB/s, round_trip OK
./build/ontzip bench --codec signal --block-size 64M --threads 1 corpora/signal_subset.ontr
# container_bytes 56113986, 2 blocks (SCM1), enc 63.7 / dec 68.5 MB/s, round_trip OK
./build/ontzip enc --codec signal --block-size 64M --threads 1 corpora/signal_subset.ontr | ./build/ontzip dec --threads 1 | shasum -a 256
# b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d
./build/ontzip enc --codec signal --block-size 8M --threads 1 corpora/signal_subset.ontr | ./build/ontzip dec --threads 1 | shasum -a 256
# b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d
blood check && blood lint && blood test && blood build -o build/ontzip && ./build/ontzip selftest
```

### Algorithm (SCM1)

- **Predictor**: 1-state sigma-scaled soft-reset Kalman: `TM=352`, `RM=256`, `BETA=2`, `RST=32`, `PREVRST=1` (keep `prev=ri` on reset), `K0M=232`, `K1M=0`. Per-read sigma from `st_read_sigma` (sq u8, mean i16, stdq u16); 64-entry Q-gain table; level bucket from `ST_LV_TAB`.
- **Context (1080)**: `agb9 × lvb6 × pab5 × prevsign2 × sig2(sq<54)`.
- **Symbolization (144)**: exact `|ri|<=3`; widths 2,4,8,16,32,64,128,256 with 12/8/8/8/8/8/8/8 buckets per sign; escape 143 + 32 raw bits.
- **Entropy coding**: 13-bit frequency precision (`ST_TOT=8192`) static range coder (LZMA-style carryless), per-context tables; adaptive binary range-coded table (presence + 13-bit freq tree by 32 symbol groups, ~57 KB vs 94 KB raw); adaptive binary extra-bit coding conditioned on sym, bitpos, lvb (`ST_EB_ADAPT=8`); escape raw 32 bits.
- **Layout**: header 48 B + optional 16 B ONTR header + metas + params (first u16, sq u8, mean i16, stdq u16 per read) + `tbl_len u64` + table + `rc_len/eb_len/raw_len u64` + rc + eb + raw streams. Supports headerless blocks via `encode_into_hdr(raw, has_header, out)` and ONTR-header sniff fallback.

### Root integration

- `src/signal/scm.blood` (new, 1079 lines): namespace `ontzip.signal.scm`, magic `SCM1`, self-contained range coder / binary coder / bit I/O / model helpers.
- `src/signal/codec.blood`: `SCM_MIN_BLOCK = 25165824` (24 MiB); `encode_into`/`encode_into_hdr` dispatch: `raw.len() >= SCM_MIN_BLOCK` → SCM1, else → SEDG; added `encode_scm_into`/`encode_scm_into_hdr`/`encode_edge_into`/`encode_edge_into_hdr`; `decode_into` dispatches by magic `SCM1` → scm, `SEDG` → edge, etc.
- `src/codec.blood`: `SIGNAL_MODE_EDGE = 6`; `signal_mode_from_name` accepts `"edge"` → EDGE, `"scm"`/`"static"` → MAX; `signal_mode_name(EDGE) = "edge"`.
- `src/codec_glue.blood`: mode 6 → `encode_edge_into`/`encode_edge_into_hdr`.
- `src/io.blood`: `parse_codec_spec` adds `"signal-edge"` → EDGE, `"signal-scm"` → MAX; usage/error strings updated.
- `tests/signal_tests.blood`: added `scm_roundtrip` helper + `scm codec edge cases roundtrip` test (empty ONTR, zero-sample, one sample, max int16, all-zero 4096, multi-record, 1M-sample read, headerless block via `encode_scm_into_hdr(..., false)`).
- `tests/container_tests.blood`: unchanged from original (expects SEDG for `--codec signal` at 8 KiB blocks and auto max → SEDG; passes with threshold dispatch).

**Dispatch rationale.** SCM1's per-block tables cost ~57 KB/block vs SEDG ~9 KB/block. At 8 MiB blocks (16 blocks) SCM1 would be 56,628,619 B vs SEDG 56,273,581 B (+355 KB); at 32 MiB (4 blocks) SCM1 56,206,151 B beats SEDG ~56,248,896 B; at 64 MiB (2 blocks) SCM1 56,113,986 B beats SEDG 56,217,043 B. The 24 MiB threshold keeps the default 8 MiB CLI on SEDG (no regression, existing container tests unchanged) and uses SCM1 for ≥24 MiB blocks (single-block conformance 56,071,340 B, 64 MiB CLI 56,113,986 B, 32 MiB CLI 56,206,151 B). SCM1 remains explicitly selectable via `--codec signal-scm` / `--signal-mode scm`.

### Failed / rejected experiments (all on `corpora/signal_subset.ontr`, 69,097,518 samples)

| Experiment | Result | Why rejected |
|---|---|---|
| Bitplane codec (tree6+low4, k=6/7) | 56,629,139 B = 6.556 b/s (est 6.4898–6.5865) | Worse than joint 144-symbol static 6.4918; low/high correlation lost by splitting |
| Context mixing (6 models, lrshift 12–14, per-node/per-ctx weights) | 56,631,361 B = 6.556 b/s (sim 6.5555–6.6732) | Worse than static 1080-ctx; slower (enc 30.7 / dec 23.2 MB/s) |
| Adaptive model | 56,816,705 B = 6.578 b/s | Worse than static tables |
| LPC1 / LPC2 / LPC3 / LPC4 | 57,331,004 / 57,525,284 / 57,514,090 / 57,512,863 B (6.637–6.660 b/s) | Worse than Kalman predictor |
| Delta (proto only) | 6.6074 b/s est (57,086,065 B) | Worse than Kalman |
| Larger contexts (2160–4320) | exactH 6.4775–6.4853 but table 100–276 KB → 56.15–56.31 MB | Table overhead outweighs entropy gain |
| 12-bit / 14-bit precision | pb=12 qloss 0.0034 table 78,634 B; pb=14 qloss 0.0005 table 121,682 B; ST_TOT=16384 → 56,137,540 B | pb=13 (ST_TOT=8192) best net |
| Symbol alphabet variants (140/148/152/160) | 56,204,270–56,220,239 B est | 144-symbol best |
| Per-read sq scaling | best symcost 6.6038 vs base 6.6086 (gain 0.0047 b/s) | Gain smaller than header/table overhead |
| Per-read predictor config selection (30 reads) | gain 0.0030 b/s | Gain smaller than config side info |
| Detrending (linear/quadratic) | mode 1 6.5072, mode 2 6.4982 vs base 6.4982 | No gain |
| lvb running-mean/sq normalization | modes 1–5 6.5048–6.5120 vs mode 0 6.4977 | Worse |
| Vol-adaptive T/ramp/gain (KV/KR/VT/VR) | 6.5016–6.5182 vs base 6.5016 | No gain |
| Slope K1M (32–256, K1KM=1) | 6.5017–6.5021 vs base 6.5016 | No gain |
| Predictor sweeps (TM 288–416, RM 192–320, BETA 0–4, RST 32–128, K0M 240–288, GAMMA ±16/32, WR/PR/KR) | best TM=352/RM=256/BETA=2/RST=32/K0M=232/PREVRST=1 | Other variants worse |
| Explicit dwell / edge split (Signal F/G) | explicit dwell ~6.73–6.83 b/s; edge split on Kalman residuals 6.5138–6.5170 vs 6.5045 | Mask redundant with residual magnitude; joint context captures tail better |
| BOCPD / AR(1) / curvature / comb (Signal G) | AR(1) worse (6.5055–6.5290 vs 6.5045); comb gain 0.0045–0.0133 b/s < table overhead (+634 KB over 16 blocks) | Rejected |

### Floor analysis (from Signal G report)

- Free oracle segmentation + free sigma (held-out): **5.1693 bits/sample = 44,648,224 B**; in-sample q=0.5: **5.1146 bits/sample = 44,175,771 B**.
- Free segmentation + 8-bucket sigma side info (held-out): **5.4547 bits/sample = 47,113,278 B** — already above the 45 MB target.
- Explicit dwell decomposition: **~6.73–6.83 bits/sample (58.1–59.0 MB)**.
- Best causal codec: **SCM1 6.4918 bits/sample (56,071,332 B)** — within ~0.04 bits/sample of the best causal floor measured across Signals A/B/D/E/F.
- Gap to 5.2 bits/sample: **~1.29 bits/sample (~11.2 MB)**, dominated by the dwell/step structure cost (~1.3 bits/sample), not the noise.

## PR

None. No commits or PRs per brief; changes left in the working tree.

## Needs

None blocking. Notes for the maintainer:

- **Dispatch choice**: SCM1 is the max-mode codec for blocks ≥ 24 MiB (`SCM_MIN_BLOCK`), SEDG below. This keeps the default 8 MiB CLI at 56,273,581 B (no regression vs SEDG) and existing `tests/container_tests.blood` expectations unchanged, while single-block conformance (56,071,340 B), 64 MiB CLI (56,113,986 B), and 32 MiB CLI (56,206,151 B) use SCM1. If you prefer SCM1 unconditionally for max mode, change `SCM_MIN_BLOCK` to 0 and update the two SEDG expectations in `tests/container_tests.blood`; the 8 MiB CLI would then be 56,628,619 B (+355 KB vs SEDG).
- **Concurrent edit observed**: during my final gate another thread was mid-edit on spine-owned `src/checksum.blood` (service wiring `CrcHw`), causing transient `blood check` failures; it settled and the final gate is green (check ok, test 117/117, build ok, selftest 9/9). I did not touch `src/checksum.blood`.
- `blood lint` still reports 2 pre-existing warnings + 1 advice in spine-owned `src/io.blood` (unused locals `fh`, `saw_heavy`; `indexed_for_mut` in `decode_stream`); 0 findings in Signal C files.

## Cost

$0.00 (no-charge route), 71,201,984 tokens (uncached input 846,142; cache read 69,833,472; output 522,370; reasoning 256,662), 314 turns, model `deepseek/deepseek-v4.1-flash-1214-ads`.

## Lesson

The Phase 2 recipe (context mixing, bit-plane split, multi-tap LPC, per-read adaptation) is consistently 0.06–0.17 bits/sample worse than a single static 1080-context range coder over a 1-state sigma-scaled soft-reset Kalman residual: splitting loses low/high correlation, CM's online adaptation cannot beat per-context static tables on 69M samples, and LPC's linear prediction is worse than the soft-reset Kalman on this step/dwell signal. The real gains came from (1) the predictor/context design (TM=352/RM=256/BETA=2/RST=32/PREVRST=1/K0M=232, 1080 contexts = agb9 × lvb6 × pab5 × prevsign2 × sig2), (2) 144-symbol alphabet with 13-bit precision, (3) adaptive binary table coding (~57 KB vs 94 KB raw, saving ~37 KB/block), and (4) adaptive extra-bit coding (~8.3 KB). At 8 MiB blocks, per-block table bytes dominate container overhead: SCM1's ~57 KB/block table makes it lose to SEDG at 16 blocks but win at ≤4 blocks, hence the 24 MiB size-threshold dispatch. The 5.2 bits/sample target is unreachable losslessly: the oracle noise floor is 5.11–5.17 bits/sample, and paying for the dwell structure alone costs ~1.3 bits/sample.
