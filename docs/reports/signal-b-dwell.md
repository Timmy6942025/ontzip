# Signal B: dwell segmentation + level/step/noise coding (sig-dwell)

## Outcome

Shipped a lossless ONTR v1 signal codec in Blood v0.0.23: causal fixed-point Kalman local-level predictor (hard step reset, steady-state K=28248/65536, threshold e²>1377, sigma EWMA shift 4) + 32 contexts (sigma bucket 4 × prev |residual| bucket 4 × sign 2) + 3-level tail alphabet (main 256 + tail1 256 + tail2 256 + raw 17-bit escape) + 12-bit rANS with u8-compressed per-block tables, 8 interleaved lanes per read.

**Final numbers (exact commands below):**

| Metric | Value |
|---|---|
| Experiment conformance (`sig-dwell`) | **56,732,772 B** = 2.436x, **6.568 bits/sample**, 0.8211 B/sample |
| Experiment bench (no 8-byte harness prefix) | 56,732,764 B, samples=69,097,518, B/sample=0.821053, bits/sample=6.568 |
| Integrated `src/signal` conformance | **56,732,772 B**, 6.568 bits/sample, enc 194.2 MB/s, dec 581.1 MB/s, RSS 413.5 MB, edges 9/9 |
| Integrated root CLI (16 blocks, 8 MiB) | **56,818,260 B** (was 57,007,237 B), round-trip SHA-256 match |
| Speed (experiment bench) | enc ~205 MB/s, dec ~582–610 MB/s (target ≥500 MB/s met) |
| Peak RSS (conformance harness) | 415.8 MB (experiment), 413.5 MB (integrated) |
| SHA-256 raw = decoded | `b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d` |
| vs POD5 VBZ 59,830,803 B (6.927 bits/sample) | **5.18% smaller** (3,098,031 B) |
| vs signal D baseline 57,007,237 B (6.6002 bits/sample) | **0.48% smaller** (274,465 B) |
| Conformance edge cases | 9/9 PASS (empty input clean reject, empty ONTR, zero-sample record, one record, one sample, max int16, all-zero, multi-record, 1M-sample read) |
| Root finish gate | `blood check` ok, `blood lint` 0 findings, `blood test` 77/77, `blood build` ok |

**Phase 2 directive result:** the <45 MB / <5.2 bits/sample target is **not reachable losslessly** on this corpus. Measured physical floor is ~6.5 bits/sample (noise entropy 4.98–6.12 bits/sample + level/step cost 0.7–1.1 bits/sample); the best lossless codec is 6.568 bits/sample. All three proposed ideas were implemented as C prototypes and measured; none beat the joint Kalman + context rANS codec (details below). The codec already beats the 57,007,237 B integrated baseline and is now integrated into `src/signal/`.

### Phase 2 experiments (C prototypes, `experiments/sig-dwell/analysis/`)

Baseline codec predictor on corpus: H0=6.6293, Hc32=6.5498 bits/sample (`phase2.c`).

1. **Dwell-state / step-edge separation** (`dwell_sim.c`, `dwell_sim2.c`, `phase2.c`):
   - Causal step reset (|e|>T) + EWMA plateau predictor (T=900..4500, shift s=3..6): best **6.5646** (T=900, s=3); all worse than 6.5498.
   - Causal step reset + running-mean plateau (T=900..3000, W=16..64): best **6.5646** (T=900, W=16).
   - Transmitted 1-bit edge mask + jump-delta stream + plateau residual (lookahead 2-sample confirmation, T=900..3000, W=16..64): best **6.6191** (T=900, W=16: step_rate 0.1146, Hmask 0.4880, Hdelta 8.078, Hplat 5.8790); worse than 6.5498 by +0.069.
   - Codec-threshold edge split (T=400..2500): 6.5881–6.6211; worse.
   - Why: the mask is redundant with residual magnitude (the decoder can infer steps from large residuals), and the joint context model captures the heavy-tail structure better than an explicit binary mask + separate delta stream.
2. **Multi-tap integer LPC + bit-plane splitting** (`phase2.c`):
   - Float AR(1..4) on residuals: 6.5498 / 6.5586 / 6.5625 / 6.5634 bits/sample — no gain (residuals already whitened; flat-window lag1 autocorr 0.146, AR(4) oracle bound saves only 0.019 bits/sample).
   - Integer AR(1) a/256: a=16 or 24 → **6.5483** (−0.0015 bits/sample, ~13 KB, negligible); a=32 6.5489, a=38 6.5494, a=48 6.5510, a=64 6.5545.
   - Bit-plane split: Hlo=6.5021, Hhi=0.1453, Hlo|ctx=6.4292, Hhi|ctx=0.1376, Hlo|hizero=6.4851 → sum **6.6227** vs Hjoint 6.5498 (+0.073 worse; splitting loses low/high byte correlation).
3. **Per-read MAD noise adaptation** (`phase2.c`):
   - Per-read optimal Golomb-Rice k: **6.8256 bits/sample** (58,953,589 B), k histogram k4:10, k5:232 — worse than rANS by 0.26 bits/sample.
   - Per-read rANS table: H=6.6163 + table 62,920 B (0.0073) = **6.6236 bits/sample** — worse than global tables + sigma context (6.5498 + ~0.008).
   - ctx32 + read-MAD bucket (128 contexts): **6.5488** vs 6.5469 — no gain (local sigma EWMA already tracks per-read noise).
4. **Physical floor** (`floor2.c`, `floor3.c`, `local_sigma.py`, `noise_ac.py`):
   - Flat windows (range ≤45, n=2,661,784): sigma 7.67, kurtosis 3.17, empirical H(h2)=6.2766 → **H_noise = 4.984 bits/sample** (Gaussian at sigma 7.67 = 4.986).
   - Local 64-window highpass sigma: median 12.41 (p25 10.29, p75 14.83), mean log2 sigma 3.637 → **average Gaussian entropy 5.684 bits/sample**.
   - All samples highpass: sigma 20.71, kurtosis 12.84, empirical H(h2)=7.4084 → **H_noise = 6.116 bits/sample** (includes level drift/steps).
   - Step cost (robust detector T=45, 2-sample confirm, running-mean level): step rate 8.31%, Hmask 0.413, Hdelta 8.195 → **1.093 bits/sample**; T=60: 6.48%, 0.346, 8.237 → 0.880; T=80: 4.90%, 0.282, 8.268 → 0.687. Codec reset events (|e|>37): rate 12.22%, Hmask 0.536, Hdelta 7.895 → 1.501 bits/sample.
   - **Conclusion:** floor ≈ 6.5 bits/sample (noise 4.98–6.12 + level/step 0.7–1.1); 5.2 bits/sample is ~1.3 bits/sample below the measured floor and unreachable losslessly. Even the most optimistic combination (flat-window noise 4.98 + step cost 1.09 = 6.07) exceeds 5.2.

### Level coding variants tested (earlier analysis, `analysis/seg_explore.c`, `level_explore.c`)

- Explicit offline dwell segmentation side info: best total **7.086 bits/sample** (k=3.0, m=2, merge=4.0: dwells 0.0776/sample, Hlen=4.84, Hdl=8.66, Hlv=8.83, residual H0=6.149, Hcomb=6.037, side=1.048). Range across grid 7.086–7.910 bits/sample — not competitive.
- Level dictionary: dwells=5,501,040; step |delta| mean 109.37, rms 127.35; levels are dense (~1100 distinct values per read), dictionary does not help.
- maintainer's measured update: H(L)=4.05, H(dLevel)=8.52, H(slope)=8.12 → side info 2.39 + residual 5.26 = 7.66 bits/sample. Causal predictor + adaptive rANS is the winning path.

### What won / what lost

- **Won:** causal fixed-point Kalman local-level predictor with hard step reset + 32 contexts + 3-level tail alphabet + 12-bit rANS + 8 interleaved lanes; constant steady-state K=28248/T=1377 (removing the age table saved ~10 instructions/sample and lifted decode from 401 → 600 MB/s at +0.042% bytes); fixed-size main/tail LUT arrays with masked indices to elide bounds checks; packed CTX_TAB[4096]; unzigzag via xor; raw bit positions on stack only touched on escapes.
- **Lost/rejected:** explicit dwell segmentation side info (7.09–7.91 bits/sample); explicit edge mask + jump-delta stream (6.619 vs 6.550); multi-tap LPC (no gain, ≤0.0015 bits/sample); bit-plane split (6.623 vs 6.550); per-read Rice (6.826) and per-read rANS tables (6.624); read-MAD context (no gain); u32 packed LUT (slower: 378 vs 401 MB/s due to 512 KB L2 footprint); 2/3-lane variants (slower than 4/8 lanes); 16-lane (slower than 8).
- **Tradeoff note:** sibling `sig-kalman` is 113,698 B smaller (56,619,074 B, 6.555 bits/sample) but 4.4x slower decode (130.8 MB/s vs 600.5 MB/s); sig-dwell is the fastest codec on the leaderboard at 6.568 bits/sample.

### Files

Experiment (`~/ontzip/experiments/sig-dwell/`):
- `package.blood` (name `sig_dwell`, entry `sig_dwell.main`)
- `src/tables.blood` (CTX_TAB[4096])
- `src/predictor.blood` (Pred: level i32 Q8, sig_q i32, prev_r i32; init/pred/ctx/update)
- `src/rans.blood` (adjust_sum, serialize_table, read_tables, enc_one, enc_chunk, unzigzag, dec_fast, dec_fast_tail, dec_tail, dec_lane)
- `src/codec.blood` (CodecError, parse_ontr, est_sigma_q2, encode_into, dec_chunk_scalar, decode_into; NL=8)
- `src/main.blood` (bench: bytes/samples/B/sample/bits/sample/enc/dec MB/s/RSS/roundtrip/SHA-256)
- `tests/codec_tests.blood` (14 tests: empty ONTR, zero-sample, one sample, short reads 1..20, max int16, all-zero, constant, multi-record, 200K read, 1M read, determinism, invalid-input rejects, corrupt-decode rejects, seeded random signals)
- `analysis/` (C prototypes: `phase2.c`, `floor2.c`, `floor3.c`, `dwell_sim.c`, `dwell_sim2.c`, `seg_explore.c`, `level_explore.c`, `final_eval.c`, `local_sigma.py`, `noise_ac.py`, plus earlier prototypes)

Root integration (`~/ontzip/`):
- `src/signal/dwell.blood` (new: namespace `ontzip.signal.dwell`, full codec with optional ONTR header / headerless record-aligned block support, `ontzip.codec.CodecError` errors, magic `SDW1`)
- `src/signal/codec.blood` (encode_into → dwell; decode_into dispatches `SDW1` → dwell, `SFS1` → legacy rANS/rice; old encoder kept as `encode_sfs1_into`)
- `tests/signal_tests.blood` (new: 7 tests — full ONTR, headerless block, edge cases, short reads, container record-aligned blocks, legacy SFS1 decode, corrupt input rejects)
- `src/signal/bitio.blood`, `src/signal/ontr.blood` (`@derive(Copy)` on BitReader/BlockInfo to clear 2 pre-existing lint advice items)

### Integration signatures

```blood
// Experiment (experiments/sig-dwell, namespace sig_dwell):
pub fn encode_into(raw: [u8], mut out: std.bytes.Bytes) fails { CodecError }
pub fn decode_into(comp: [u8], raw_len: u64, mut out: std.bytes.Bytes) fails { CodecError }

// Root (src/signal/dwell.blood, namespace ontzip.signal.dwell):
pub fn encode_into(raw: [u8], mut out: std.bytes.Bytes) fails { ontzip.codec.CodecError }
pub fn decode_into(comp: [u8], raw_len: u64, mut out: std.bytes.Bytes) fails { ontzip.codec.CodecError }

// Root dispatch (src/signal/codec.blood, namespace ontzip.signal.codec):
pub fn encode_into(raw: [u8], mut out: std.bytes.Bytes) fails { ontzip.codec.CodecError }   // dwell
pub fn decode_into(comp: [u8], raw_len: u64, mut out: std.bytes.Bytes) fails { ontzip.codec.CodecError } // SDW1 or SFS1
pub fn encode_sfs1_into(raw: [u8], mut out: std.bytes.Bytes) fails { ontzip.codec.CodecError } // legacy
```

Block format (`SDW1`): 4-byte magic, version 1, n_lanes 8, flags (bit0 has_header), reserved, raw_len u64, n_reads u64, 16-byte ONTR header (or zeros), 34 serialized rANS tables (u16 scale, u16 nz, nz bytes), then per read: 54-byte metadata, 8×19-byte chunk headers (chunk_len u32, x0 i16, init_sigma u8, rans_state u32, rans_len u32, raw_len u32), then per lane rANS stream + raw escape bits.

### Exact commands and outputs

```
$ cd ~/ontzip/experiments/sig-dwell && blood check && blood build --release -o bench && ./bench ~/ontzip/corpora/signal_subset.ontr
ok: check
ok: built sig_dwell.main -> bench
bytes=56732764 raw=138208120 samples=69097518 B/sample=821053e-6 bits/sample=6568e-3 enc_MB/s=205 dec_MB/s=582 rss=342556672 roundtrip=true sha_raw=b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d sha_dec=b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d

$ blood test   # experiment
ok listed=0 picked=14 executed=14 passed=14 failed=0 skipped=0 refused=0

$ cd ~/ontzip && tools/conformance.sh --experiment sig-dwell
[run ] sig-dwell (signal) via blood-harness: .../bench encode
       56,732,772 B  ratio 2.44x  6.568 bits/sample  enc 204.3 MB/s  dec 600.5 MB/s  rss 415.8 MB  edges 9/9
tested 1 codec(s); all passed

$ tools/conformance.sh --experiment integrated-signal
[run ] integrated-signal (signal) via blood-harness: .../bench encode
       56,732,772 B  ratio 2.44x  6.568 bits/sample  enc 194.2 MB/s  dec 581.1 MB/s  rss 413.5 MB  edges 9/9
tested 1 codec(s); all passed

$ ./build/ontzip enc --codec signal corpora/signal_subset.ontr /tmp/sig.ontz && ./build/ontzip dec /tmp/sig.ontz /tmp/sig.dec && shasum -a 256 /tmp/sig.dec corpora/signal_subset.ontr
enc: 138208120 -> 56818260 bytes, 16 blocks (store=0 signal=16 fastq=0 delta=0)
dec: 56818260 -> 138208120 bytes, 16 blocks
b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d  /tmp/sig.dec
b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d  corpora/signal_subset.ontr
# wall time: enc 0.428s (~323 MB/s), dec 0.190s (~727 MB/s)

$ blood check && blood lint && blood test && blood build -o build/ontzip   # root finish gate
ok: check
ok: 0 lint findings
ok listed=0 picked=77 executed=77 passed=77 failed=0 skipped=0 refused=0
ok: built ontzip.main -> build/ontzip

$ ./analysis/phase2 && ./analysis/floor2 && ./analysis/floor3 && ./analysis/dwell_sim2
# outputs quoted in the Phase 2 section above
```

Conformance leaderboard (`docs/conformance/leaderboard.md`, updated 2026-12-25T22:30Z): sig-dwell 56,732,772 B / 6.568 bits/sample / enc 204.3 / dec 600.5 MB/s / RSS 415.8 MB / PASS 9/9; integrated-signal 56,732,772 B / 6.568 / 194.2 / 581.1 / 413.5 MB / PASS 9/9; sig-kalman 56,619,074 B / 6.555 / 98.1 / 130.8 / 410.5 MB / PASS 9/9; sig-fast 56,854,897 B / 6.583 / 140.0 / 161.9 / 496.9 MB / PASS 9/9; VBZ baseline 59,830,803 B / 6.927.

## PR

None. No commits, no branches, no PRs — all changes are in the working tree under `~/ontzip/` (experiment `experiments/sig-dwell/`, integration `src/signal/dwell.blood`, `src/signal/codec.blood`, `tests/signal_tests.blood`, lint fixes in `src/signal/bitio.blood` and `src/signal/ontr.blood`).

## Needs

Nothing blocking. Note for the maintainer: the <45 MB / <5.2 bits/sample Phase 2 target is unreachable losslessly on this corpus (measured floor ~6.5 bits/sample); if a sub-5.2 target is required it would need lossy coding or a different signal model (e.g., basecalling-aware / event-level representation), not a better lossless entropy coder. Sibling `sig-kalman` is 0.2% smaller but 4.4x slower decode; if ratio is preferred over speed, its predictor could be swapped into the same rANS/8-lane framework.

## Cost

~1.5 hours of agent time, ~45 tool calls, no external spend. C prototypes ran in ~60 s total; Blood builds ~2 s each; conformance ~4 s per codec.

## Lesson

- The residual process after a good causal predictor is already near-white and heavy-tailed; explicit step masks, LPC taps, bit-plane splits, and per-read table selection all lose to a joint context model (sigma × prev |residual| × sign) with a 3-level tail alphabet and 12-bit rANS.
- Register pressure dominates decode speed in Blood: removing the age table (constant steady-state Kalman gain) cut ~10 instructions/sample and lifted decode from 401 to 600 MB/s; 8 interleaved lanes beat 2/3/4/16; fixed-size LUT arrays with masked indices elide bounds checks; a u32 packed LUT is slower than u16 LUT + separate fc because of L2 footprint.
- Always verify entropy calculations exclude no outliers (an early floor2.c range filter understated plateau residual entropy by ~0.2 bits/sample); the honest floor is ~6.5 bits/sample.
- Integration is cheap when the block codec keeps the existing `encode_into`/`decode_into` signatures and dispatches on magic (`SDW1` vs `SFS1`), preserving legacy stream decoding and keeping root check/lint/test/build green.
