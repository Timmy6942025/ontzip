# Track R2 report — learned/neural signal entropy model

Date: 2026-12-27. Repo: `~/ontzip`, experiment package `experiments/sig-neural/` (Blood package `sig_neural`). No root integration, no commits, no PR.

## Outcome

**Verdict: the learned model beats SCM1 on `signal_subset.ontr` by 0.595% (55,737,508 B = 6.4532 b/s vs 56,071,332 B = 6.4918 b/s) and beats VBZ by 6.84%, FLAC -8 by 5.94%, zstd -22 by 21.54%. The <5.8 b/s target (and 5.2-5.5 b/s) was NOT reached; the 5.1693 b/s free-side-info floor is non-causal.** The causal entropy rate is ~6.4 b/s; the learned model captures only ~0.039 b/s beyond SCM1, not 0.7-1.3 b/s. On `plasmid_556.pod5`, SCM1 remains best (6.3407 b/s); the neural model gets 6.3713 b/s (+0.468% vs SCM1) after plasmid training, 6.4017 b/s (+0.947%) zero-shot.

### Final codec

- **Features:** 44 causal features + 8-dim SCM1-context embedding (52 inputs): SCM1 predictor state (`level`, `age`, `sq`, `T`, `ramp`, `kmult`, `mean`, `stdq`), last 8 residuals `r1..r8`, last 8 samples `x1..x8` relative to prediction, EMA, volatility/run-length/sign features, 1080-context id embedding.
- **Model:** MLP 52 → 48 (ReLU) → 48 (ReLU) → 72 softmax logits; int8 per-row quantized weights, int8 activations, NEON SDOT; `NSM2` model file 19,252 B.
- **Symbolization (72 symbols):** 0, ±1..3 exact; 8 octaves × 4 buckets/sign (widths 2,4,8,16,32,64,128,256; `lo=4*(2^(k+1)-1)`, `base=7+8k`); escape 71 for `|r|>=2044` (16 raw bits). Extra bits in a separate uniform bitstream.
- **Entropy coder:** LZMA-style range coder (TOT=16384) over the 72-symbol softmax, per read; per-read 7-byte params (first sample, sq, mean, stdq); ONTR metadata copied verbatim; `NSC8` stream format. Per-read independent encode/decode across 8 pthreads.

### `corpora/signal_subset.ontr` (138,208,120 B; 242 reads; 69,097,518 samples; raw 138,195,036 B)

| codec | bytes | bits/sample | vs SCM1 | notes |
|---|---:|---:|---:|---|
| **Neural 0-100-read model (final)** | **55,737,508** | **6.4532** | **−0.595%** | rc 42,313,670 + eb 13,387,808 + meta 13,084 + params 1,694 + model 19,252 + per-read tables 1,936 + 64 |
| Neural 0-40-read model | 55,759,048 | 6.4557 | −0.557% | rc 42,335,210 + eb 13,387,808 |
| ONTZ SCM1 | 56,071,332 | 6.4918 | — | in-memory entropy check 6.4832 b/s = 56,070,794 B |
| ONTZ SEDG 8 MiB | 56,273,581 | 6.5152 | +0.36% | Wave 1 default |
| ONTZ SDW1 dwell | 56,818,260 | 6.5783 | +1.33% | |
| ONTZ SFSH rANS | 57,364,988 | 6.6420 | +2.31% | |
| ONTZ SFST rice | 58,399,679 | 6.7614 | +4.15% | |
| FLAC 1.5.0 `-8` | 59,259,707 | 6.8610 | +5.69% | |
| POD5 VBZ | 59,830,803 | 6.9271 | +6.70% | |
| zstd 1.6.0 `--ultra -22 -T1` | 71,042,005 | 8.2251 | +26.70% | |

Neural 0-100 vs VBZ: −4,093,295 B (−6.84%); vs FLAC -8: −3,522,199 B (−5.94%); vs zstd -22: −15,304,497 B (−21.54%); vs SEDG 8M: −536,073 B (−0.953%); vs SDW1: −1,080,752 B (−1.902%); vs SFSH: −1,627,480 B (−2.837%); vs SFST: −2,662,171 B (−4.559%).

- **Round-trip:** decoded `/tmp/sig_neural/dec_full.ontr` SHA-256 `b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d` = original `corpora/signal_subset.ontr`.
- **Speed (8 threads):** enc 20.95 MB/s, dec 18.53 MB/s (`nscm8mt_tr100.log`); 0-40 model enc 27.63 / dec 29.01 MB/s; `./sig_neural` warm run enc 4.505 s / dec 4.224 s (≈30.7 / 32.7 MB/s). Single-thread int8 (`nscm8` earlier prototype): enc 5.98 MB/s, dec 5.69 MB/s, 55,736,326 B (`logs/nscm8_1t.log`; slightly different stream overhead/MLP copy than final `nscm8mt`; both round-trip OK).
- **Peak RSS:** 326,560 KB ≈ 319 MiB (334 MB) for signal_subset (loads whole corpus + decoded buffer; prototype, not streaming). Tool prints `ru_maxrss/1024` (KB) with an "MB" label.
- **Held-out val (reads 100-140):** 0-40 model CE 4.8970; 0-100 model CE 4.8912 (avg eb 1.5460); 0-40 model on reads 40-60 val CE 4.8805 (avg eb 1.5218).
- **Model file:** `experiments/sig-neural/model72_i8.bin`, 19,252 B, SHA-256 `87926d089d26d2dc886240a462eb21e4e38a228c61201d6950c4f526257fcf86`.

### `corpora/wave2/plasmid_556.pod5` (556,222,416 B POD5; 208 reads; 654,130,945 samples; raw 1,308,261,890 B)

| codec | bytes | bits/sample | vs SCM1 | notes |
|---|---:|---:|---:|---|
| ONTZ SCM1 (in-memory entropy) | 518,532,129 | 6.3407 | — | H(sym\|ctx1080)=5.2982 + extra 1.0425; incl ~60 KB tables+meta |
| **Neural plasmid-trained (9 stratified reads)** | **520,958,279** | **6.3713** | **+0.468%** | rc 399,505,613 + eb 121,418,982 + meta 11,248 + params 1,456 + model 19,252 + per-read tables 1,664 + 64 |
| Neural zero-shot (signal_subset 0-40 model) | 523,442,256 | 6.4017 | +0.947% | rc 401,989,590 + eb 121,418,982 |

- Plasmid-trained model: trained on reads 0..180 step 20 (9 reads, 19,174,143 samples), val reads 10..190 step 20 (34,117,367 samples). Best epoch 0: train CE 4.7741, val CE 4.8945, avg eb 1.4684, total 6.3629; overfits after epoch 0 (val CE 4.9953 by epoch 9). Full-corpus 6.3713 is slightly worse than val estimate because the full corpus includes huge reads 180/200 (15.1M/17.6M samples) not in train or val.
- Model file: `models/model72_plasmid_i8.bin`, 19,252 B, SHA-256 `242dfc0b08dad2fd45b37393c97b28f5f800a2dbf19dd58d683ef8595e617770`.
- **Round-trip:** in-memory byte-exact samples + metadata OK (`roundtrip samples: OK`); no 1.3 GB temp ONTR written.
- **Speed (8 threads):** enc 19.36 MB/s, dec 17.34 MB/s; peak RSS 2,602,624 KB ≈ 2.48 GiB (2.66 GB).
- **Verdict:** SCM1 remains best on plasmid_556; the neural model improves over zero-shot by 0.475% but is 0.468% larger than SCM1. The plasmid corpus has very diverse reads (lengths 0.6M-25.9M, means 275-575, stds 52-147); training on 9 reads (3% of samples) overfits, while SCM1's 1080-context static table is fit to the full corpus. A full-corpus-trained neural model or a neural+static-table hybrid might beat SCM1 on plasmid, but was not completed.

### Key finding: the 5.1693 b/s floor is non-causal

The 5.1693 b/s "free-side-info floor" (44.65 MB on signal_subset) assumes oracle dwell segmentation + per-dwell linear fit + per-dwell sigma given free. It is not a causal coding bound. The causal entropy rate is ~6.4 b/s; the learned model captures only ~0.039 b/s beyond SCM1 on signal_subset (0.595%), not 0.7-1.3 b/s. **The <5.8 b/s target (and 5.2-5.5 b/s) is not reachable causally without side information** (e.g., basecalls/reference, R1's joint run-level track).

### Failed / rejected experiments (all measured)

- GSF jump-process filter: 6.83-6.85 b/s (worse than SCM1).
- GRU 48 hidden on 12 features: 6.51 b/s.
- Explicit two-pass segmentation with transmitted dwell lengths+levels: 6.74-7.03 b/s (mask 0.26-0.45 + delta 0.31-0.92 + residual 5.65-6.70).
- Step-mask-only side info: 6.74-6.92 b/s.
- Adaptive AR(1)/AR(4)/per-read AR/LMS on residuals: 6.486-6.957 b/s (no gain).
- Per-read temperature/group-bias adaptation and hybrid MLP+static-table mixing: negligible (<0.001 b/s).
- MDN K=6 64×64: val NLL 6.3991 vs categorical 6.3997 (same; not used).
- 144-symbol vs 72-symbol: similar (72 slightly better on 64×64 comparison: 6.4006 vs 6.4011 val; 144-symbol 128×128 was 4× slower).
- 85-feature 128×128 model: only 0.0023 b/s better than 44-feature (not used for speed).
- 48×48 vs 64×64: only 0.0026 b/s worse (48×48 used for speed).
- All-read training (11 GB feature file): killed due to disk thrashing/random-access I/O.
- Plasmid reads 0-10 model: overfit (val reads 10-20 CE 5.0277, total 6.6166) — rejected.
- Plasmid stratified model: 6.3713 full corpus, still +0.468% vs SCM1.

### Verification commands and outputs

```
cd ~/ontzip/experiments/sig-neural
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
blood check && blood lint && blood test && blood build -o sig_neural && ./sig_neural
```
```
ok: check
ok: 0 lint findings
ok listed=0 picked=2 executed=2 passed=2 failed=0 skipped=0 refused=0
ok: built sig_neural.main -> sig_neural
sig-neural selftest: 0
signal_subset: bytes=55737508 samples=69097518 bits_x10000=64531 rc=42313670 eb=13387808 model=19252 enc_ms=4505 dec_ms=4224
```

```
cd proto
./nscm8mt ~/ontzip/corpora/signal_subset.ontr ../model72_i8.bin 8 /tmp/sig_neural/dec_full.ontr
```
```
corpus reads=242 samples=69097518 raw=138195036 model=19252 B threads=8
encoded: meta=13084 params=1694 model=19252 rc=42313670 eb=13387808 total=55737508 B = 6.4532 bits/sample (0.8066 B/sample) enc=20.95 MB/s
decoded: 138208120 B in 7.458s = 18.53 MB/s
roundtrip samples: OK
peak RSS: 326560 MB
b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d  /tmp/sig_neural/dec_full.ontr
```

```
env -u POD5_LIMIT ./nscm8pod ~/ontzip/corpora/wave2/plasmid_556.pod5 /tmp/sig_neural/model72_plasmid_i8.bin 8
```
```
corpus reads=208 samples=654130945 raw=1308261890 model=19252 B threads=8
encoded: meta=11248 params=1456 model=19252 rc=399505613 eb=121418982 total=520958279 B = 6.3713 bits/sample (0.7964 B/sample) enc=19.36 MB/s
decoded: 1308273138 B in 75.452s = 17.34 MB/s
roundtrip samples: OK
peak RSS: 2602624 MB
```

```
./scm1_entropy_pod ~/ontzip/corpora/wave2/plasmid_556.pod5
corpus reads=208 samples=654130945 raw=1308261890 B
SCM1: H(sym|ctx1080)=5.2982 extra=1.0425 total=6.3407 bits/sample = 518532129 B (incl ~60KB tables+meta)
```

### Files left

- Report: `docs/reports/track-r2-neural-signal.md` (this file).
- Handoff: `docs/reports/` — `README.md`, `models/` (model72_i8.bin, model72_plasmid_i8.bin, mlp72_tr100_best.npz, mlp72_plasmid_best.npz, mlp72_48_best.npz, mlp72_64_best.npz, mdn_best.npz, gru_best.npz), `proto/` (nscm8mt.c, nscm8pod.c, nscm_api.c, nscm_core.h, nscm8.c, nscm.c, pod5_reader.c, pod5_reader.h), `analysis/` (all .c/.h/.py experiment sources), `logs/` (15 result/training logs).
- Repo experiment package: `experiments/sig-neural/` — `package.blood`, `neural.blood`, `main.blood`, `neural_tests.blood`, `blood-lint.json`, `model72_i8.bin`, `proto/`, `analysis/`, built `sig_neural`. Root repo files untouched.
- Scratch `/tmp/sig_neural` large feature files cleaned; small models/logs kept for reference.

## PR

None. Per brief, no commits, no PR, no root integration; changes left in the working tree under `experiments/sig-neural/` only. Root shared files (`src/io.blood`, `src/codec.blood`, `src/codec_glue.blood`, `src/container.blood`, `Makefile`) untouched.

## Needs

- Nothing blocking. Optional next steps if the program continues:
  1. **R1 joint track:** condition the signal model on basecalls/reference (the only path to <5.8 b/s; the causal signal-only floor is ~6.4 b/s).
  2. **Plasmid:** train on more reads (e.g., 30-40 stratified reads) or a neural+static-table hybrid to try to beat SCM1's 6.3407 b/s on plasmid_556; current 9-read model overfits.
  3. **Integration:** only if a streaming version is built (current prototype loads whole corpus; 334 MB / 2.66 GB RSS) and speed is acceptable (20-30 MB/s 8T vs SCM1/SEDG/SFSH).

## Cost

Local compute only; no cloud spend, no downloads. Wall-clock ~3 h (feature generation, numpy training, C codec runs). Largest runs: plasmid_556 codec 144.7 s (enc 19.36 MB/s, dec 17.34 MB/s, 8T); signal_subset codec 7.9 s (enc 20.95, dec 18.53 MB/s, 8T); plasmid stratified training 473 s (10 epochs, best epoch 0). Scratch `/tmp/sig_neural` peaked at ~25 GB (feature files), cleaned down to small models/logs; workspace `~/ontzip` 3.3 GB (< 4.8 GB cap).

## Lesson

The 5.1693 b/s "free-side-info floor" is an oracle bound (oracle dwell segmentation + per-dwell linear fit + per-dwell sigma given free), not a causal coding limit; the causal entropy rate is ~6.4 b/s. A learned MLP over SCM1 features + context embedding captures only ~0.04 b/s beyond SCM1 on signal_subset (0.595% smaller, 55,737,508 B vs 56,071,332 B), and the 72-symbol alphabet's coarser buckets cost ~0.43 b/s in extra bits on plasmid (offsetting the symbol-entropy gain), so SCM1 remains best on plasmid_556 (6.3407 vs 6.3713 b/s). The big remaining headroom is cross-layer side information (basecalls/reference, R1's joint run-level archive), not a better signal-only entropy model. Keep the 48×48 int8 MLP + range coder prototype as the reference learned-signal codec; do not integrate into root without streaming and a clear win over SCM1.
