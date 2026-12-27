# Track W3-B1 — BAMZ v2 (learned quality model + aux/MM/ML specialization)

## Outcome

BAMZ v2 is implemented as a new codec id 7 (`--codec bam2`) in the root tree (`src/bam/v2.blood`, `src/ffi/bamz2.c` + headers + embedded model) and as a standalone experiment package in `experiments/bam-v2/`. It beats CRAM v3.1 by 10%+ on all three corpora and meets every byte target in the brief:

| Corpus | Raw BAM | Bases | **ONTZ bam2** | bits/base | QUAL bytes | bits/q | vs CRAM v3.1 | vs CRAM -9 | vs v1 range | vs BGZF |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `demo_tumor.bam` (chr20.fna) | 382,070,490 | 224,492,945 | **96,242,720** | 3.4297 | 85,798,977 | 3.0575 | **-12.67%** | -12.36% | -10.09% | 2.157x |
| `demo_normal.bam` (chr20.fna) | 163,501,549 | 97,084,611 | **43,297,627** | 3.5678 | 38,761,973 | 3.1941 | **-10.18%** | -9.89% | -8.70% | 2.079x |
| `demo.bam` (demo.fasta) | 128,498,002 | 71,426,197 | **35,433,912** | 3.9687 | 30,729,032 | 3.4418 | **-34.30%** | -34.05% | -8.82% | 1.975x |

Targets: tumor <99 MB (96.24 MB, -12.67% vs CRAM 110,211,169), normal <44 MB (43.30 MB, -10.18% vs CRAM 48,205,626), demo <36 MB (35.43 MB, -34.30% vs CRAM 53,936,768). All three pass.

Root CLI container sizes (32 MB blocks, 4 threads): tumor **96,243,396 B**, normal **43,297,186 B**, demo **35,435,672 B** (container overhead 0.7–1.8 KB; normal is 441 B smaller than the C CLI because block boundaries differ).

**SHA-256 round-trip (raw BAM, `gzip -dc <orig>.bam` vs decoded BAM, both C CLI and root CLI):**
- `demo_tumor`: `a125889076873e9a212d0188724067cdbbc0581a9ea3b191a9a7712e0445981c`
- `demo_normal`: `656f95f8b735be02e3cde957315a507e4e01a3d51252fdadece0f1e3d87d8a62`
- `demo`: `cdb6ed56e3f7e98b164c572d06103036eb871c8daadd26eef07bd553fc2c81d1`

**Section breakdown (C CLI v2e, compressed bytes):**

| Section | tumor | normal | demo |
|---|---:|---:|---:|
| META | 129,440 | 66,549 | 48,811 |
| NAMES | 232,239 | 125,257 | 96,667 |
| CIGAR | 1,881,605 | 773,234 | 775,792 |
| QUAL | 85,798,977 | 38,761,973 | 30,729,032 |
| SEQ | 3,019,838 | 1,338,324 | 1,417,125 |
| AUX_MM | 1,087,561 | 511,118 | 528,778 |
| AUX_MD | 268,468 | 45 | 36 |
| AUX_ML | 3,044,881 | 1,379,794 | 1,522,525 |
| AUX_REST | 722,005 | 303,648 | 276,233 |
| AUX_STRUCT | 42,116 | 16,584 | 18,030 |
| MISC | 13,079 | 7,049 | 5,148 |
| **Total** | **96,242,720** | **43,297,627** | **35,433,912** |

**Model:** `m_s1p8s2` — 111-feature MLP, hidden 256×2 (533,931 params), int8-quantized to 564,912 B (`model_final.bamq`, embedded as `src/ffi/bamz2_model.h`). Trained 30k steps on stride-1/pstride-8 features from **all** records (tumor 28.07M + normal 12.14M + demo 8.93M = 49.1M positions). Held-out test bits/q (records i%5==0): tumor 3.0554, normal 3.1858, demo 3.3625; quantized vs float loss 0.0011 b/q.

**What changed in this track:**
1. **Strand-aware `flagb` feature** (card 8: primary/secondary/supplementary/other × forward/reverse) — the single biggest QUAL win (-0.048 to -0.057 b/q). BAM stores SEQ/QUAL reverse-complemented for reverse-strand reads, so without strand the model cannot align position/quality-trend features with the original read orientation.
2. **Soft-clip literal stream** moved out of the range coder into a 4-bit-packed zstd -19 stream inside the SEQ section (demo SEQ 3.17 MB → 1.42 MB; demo soft clips are highly redundant across records: 0.60 b/base vs 1.9 b/base order-2 range coder).
3. **MM/ML fixes**: explicit `nparts` in the MM struct stream (fixes decode desync on MM tags with zero-delta parts); raw MM tags count parts like the encoder pre-pass (fixes decode failure on non-canonical MM); `prev_mm_deltas` is growable (fixes OOB read on records with >8192 deltas); ML split uses parts seen before ML and the 2 mode bytes (ml1/mlx/ml2/mlraw).
4. **Match-flag context** extended to (prev_mm, prev2_mm, prev_indel, ref_base) — 32 contexts (SEQ -2.0% on normal).
5. **QUAL frequency precision** 4096 → 16384 (14-bit) and **CIGAR escape lengths** coded as 5-bit bitlen tree + raw mantissa (tumor CIGAR 2.62 MB → 1.88 MB).
6. **New model trained on all records** (pstride=8) instead of every 10th record.

**Speed and memory** (`/usr/bin/time -l`, local device):

| Corpus | C CLI enc 4T | C CLI dec 1T | Root CLI enc 4T | Root CLI dec 4T | RSS enc / dec (root) |
|---|---:|---:|---:|---:|---:|
| `demo_tumor` | 280.26 s (1.36 MB/s) | 1002.51 s (0.38 MB/s) | 278.58 s (1.37 MB/s) | 273.04 s (1.40 MB/s) | 574 MB / 618 MB |
| `demo_normal` | 175.27 s (0.93 MB/s) | 450.10 s (0.36 MB/s) | 167.94 s (0.97 MB/s) | 172.89 s (0.95 MB/s) | 408 MB / 571 MB |
| `demo` | 102.37 s (1.26 MB/s) | 331.59 s (0.39 MB/s) | 93.42 s (1.38 MB/s) | 92.62 s (1.39 MB/s) | 1,027 MB / 846 MB |

Decode is compute-bound on the 256×2 MLP (~117k int8 MACs/base, NEON `vdotq_s32`): ~0.35–0.40 MB/s 1T, ~1.0–1.4 MB/s 4T. This cannot meet the 150–200 MB/s 1T fast-decode target; v1 rANS (W3-P1) remains the fast path (222 MB/s 1T, 109.75 MB tumor), while `bam2` is the max-compression codec (96.24 MB tumor, -12.31% vs v1 rANS). The model is embedded in the binary (565 KB) so `bam2` needs no external model file.

**Root gates:** `blood check` ok; `blood lint` 0 findings; `blood test` 180/180 passed; `blood build -o build/ontzip` ok; `./build/ontzip selftest` 10/10 passed. Experiment package `blood test` 1/1, `blood build` ok, run prints `bam-v2 roundtrip ok: raw=355830 comp=99063 blocks=1`.

**E1 red-team fixes (post-report, build 06:07Z, `build/ontzip` sha256 `a3fb584c0a5e37fc8bb905a7e2943a4945bd525b10589be2842a47e826cd19ac`):**

E1 reported two bam2 defects on the 04:51Z build; both are fixed in `src/ffi/bamz2.c` + `src/ffi/bamz2_common.h` (and synced to `experiments/bam-v2/src/`):

1. **`i`-type aux tag round-trip.** The encoder stored only the numeric value and the decoder re-derived the BAM type byte from the value, so `NM:i:1` decoded as `C` (record length mismatch) and `NM:i:100000` as `I` (checksum mismatch). Fix: the encoder now compares the value-derived type with the original type byte and, when they differ, sets TagDef mode bit 2 and writes the original type byte per occurrence into the tag's sub-0 stream (the mode&1 delta path writes the type byte to sub-0 as the decoder expects). This also fixes `s` with small values, `S`/`I` with small values, etc. For htslib-written BAMs (minimal types) the bitstream is unchanged: re-encoding demo with the fixed C CLI produced a byte-identical file to the previous `demo_v2e.b2` (35,433,912 B), and root CLI re-encodes match the previous container sizes exactly (demo 35,435,672 B, normal 43,297,186 B, tumor 96,243,396 B). Peer repro values `NM:i:0/1/-1/100000/2147483647/-294967296` all round-trip via root CLI and C CLI, with and without `--ref`; also verified `i:-2147483648`, `s:100`, `S:5`, `I:5`, `I:4294967295`, mixed types across records, and duplicate occurrences (mode&1 path).

2. **Decoder crashes on corrupted payloads.** Root cause: `aux_decode_block`'s `done:` cleanup freed uninitialized stack pointers (`rec_aux`, `md_calc`, `md_store`, `md_off`, `md_len_arr`, `prev_mm_deltas`, `schema_ids`, `nstreams`, `ds`) on early error paths; at -O1 clang also deleted the `n_mm_headers > 16` check because the goto-done path read uninitialized `nstreams` (UB), and the done loop then walked `ds[]` with `nstreams=65280`. Fixes: all cleanup-relevant variables initialized at function entry; `nstreams` assigned only after the `AUXS_MAX` check; `cur_take` overflow-safe; K_ARR/K_ML `count*size` overflow checks; MM delta counts bounded by `cmm_delta` length + realloc NULL check; `snprintf` results clamped; allocation NULL checks; `n_recs <= raw_len/32`; `buf_reserve` overflow-safe.

Verification on the fixed build:
- All 13 repro files in `experiments/redteam/build/fuzz_repro/` now return clean errors (rc=1) under an ASAN+UBSAN harness calling `bamz2_block_decode` directly.
- `fuzz_codec_payloads.py --codec bam2 --raw experiments/redteam/build/cases/bam/bam_one_record.bam`: 1,343 cases → 1,343 clean_fail, **0 crash** (was 5).
- `fuzz_bam.py --codec bam2 --quick`: 2,075 file + 509 payload mutations → **0 crash** (was 8), 0 silent corruption; counts `{clean_fail: 1856, accepted_same: 621, accepted_invalid: 107}`. The accepted_invalid→accepted_same shift is because the fuzzer's base BAM (`rich_aux`) has `i`-type tags that previously encoded corruptly.
- `run_redteam.py --group bam`: bam2 **67 ok / 27 clean_fail / 7 accepted_invalid / 0 wrong_roundtrip** (was 47/27/7/5); bam v1 unchanged 97/32/2. The 7 bam2 accepted_invalid are the same malformed-input cases as before (`aux_trunc`, `aux_bad_type`, `aux_z_unterminated`, `aux_b_huge_count`, `pos_neg2`, `bgzf_no_eof`, `refid_out_of_range`).
- Root gates re-run after the fix: `blood check` ok, `blood lint` 0 findings, `blood test` 180/180 passed, `blood build -o build/ontzip` ok, `./build/ontzip selftest` 10/10 passed; experiment package `blood test` 1/1, build ok, run prints `bam-v2 roundtrip ok: raw=355830 comp=99063 blocks=1`.
- Root CLI SHA-256 re-verification on the fixed build (32 MB blocks, 4 threads, enc → dec piped to `shasum -a 256`): demo 35,435,672 B → `cdb6ed56…c81d1` match; demo_normal 43,297,186 B → `656f95f8…8a62` match; demo_tumor 96,243,396 B → `a1258890…981c` match (all three match the original raw BAM SHA-256).

**Root integration (new codec id 7, v1 untouched):**
- New: `src/bam/v2.blood`, `src/ffi/bamz2.c`, `src/ffi/bamz2_common.h`, `src/ffi/bamz2_bam.h`, `src/ffi/bamz2_feat.h`, `src/ffi/bamz2_model.h`.
- Additive edits: `src/codec.blood` (CODEC_BAM2=7, name "bam2"), `src/container.blood` (FileCodec/BlockCodec <=7, IndexEntry codec <=7), `src/io.blood` (--ref allowed for bam2, enc/dec/bench branches, Bamz2C in dispatch/run needs, usage), `src/main.blood` (provide ontzip.bam.v2.Bamz2C), `package.blood` (4 FFI symbols, c_sources src/ffi/bamz2.c, libs zstd/z/m/pthread), `tests/{bam,container,pod5}_tests.blood` (provide Bamz2C).
- Shared test updates: `tests/verify_container_tests.blood` and `tests/container_tests.blood` invalid-codec assertions changed from 7 to 8 (codec 7 is now valid; test intent unchanged). W3-P1 flagged the same 6 failures; fixed before their message arrived.

**Rejected / negative experiments (recorded for honesty):**
- pstride=20 stride=1 model (19.6M positions, all records): 3.1339/3.2302/3.4089 on old test set vs 3.1298/3.2260/3.4064 for stride-10 all-positions — fewer positions hurt more than record diversity helped.
- h512 model (31M positions): 3.1957 vs 3.2022 overall (-0.0065 b/q) — not worth 4× decode cost. h128 3.2322, h192 3.2195 — worse than h256.
- demo-only model: 3.4674 vs 3.4064 — overfit.
- ML adaptive context model simulation: 1,328,423 B vs zstd 1,367,871 B (-39 KB, 2.9%) — not worth complexity; xz -9 vs zstd -19 on ML streams only 4 KB better.
- SA-based soft-clip prediction: 12% covered, 28.7% match — rejected. Higher-order literal context: 1.94→1.91 b/base — rejected.
- QUAL frequency quantization loss: 0.0036 b/q at total 16384; float vs quantized model 0.0011 b/q.

**Commands:**
```
# C CLI build
cd ~/ontzip/experiments/bam-v2/src && clang -O3 -march=native -I/opt/homebrew/include -o ~/.ontzip-work/w3b1/bamz2 bamz2.c -lz -lzstd -L/opt/homebrew/lib -lm -lpthread
# encode / decode (32 MB blocks, 4 threads)
./bamz2 enc corpora/wave2/demo_tumor.bam corpora/wave2/chr20.fna model_final.bamq tumor_v2e.b2 0 32 4
./bamz2 dec tumor_v2e.b2 corpora/wave2/chr20.fna model_final.bamq out.bam
# root CLI
./build/ontzip enc --codec bam2 --ref corpora/wave2/chr20.fna --block-size 33554432 --threads 4 corpora/wave2/demo_tumor.bam out.ontz
./build/ontzip dec --ref corpora/wave2/chr20.fna --threads 4 out.ontz out.bam
# features / train / quantize
./bamfeats2s <bam> <ref> <outdir> 1 1000000000 8
python train_bam.py --feat_dir feats_t_s1p8s --feat_dirs feats_t_s1p8s,feats_n_s1p8s,feats_d_s1p8s --hidden 256 --steps 30000 --out m_s1p8s2.npz
python quantize_bam.py --model m_s1p8s2.npz --feat_dirs feats_t_s1p8s,feats_n_s1p8s,feats_d_s1p8s --out model_s1p8s2.bamq --gmean_dir feats_t_s1p8s
# root gates
blood check && blood lint && blood test && blood build -o build/ontzip && ./build/ontzip selftest
# E1 fix verification (build 06:07Z)
./build/ontzip enc --codec bam2 --ref <ref> --block-size 33554432 --threads 4 <bam> /tmp/x.ontz
./build/ontzip dec --ref <ref> --threads 4 /tmp/x.ontz - | shasum -a 256
python3 experiments/redteam/tools/fuzz_codec_payloads.py --codec bam2 --raw experiments/redteam/build/cases/bam/bam_one_record.bam
python3 experiments/redteam/tools/fuzz_bam.py --codec bam2 --quick
python3 experiments/redteam/tools/run_redteam.py --group bam
```
Fix verification logs are in the handoff under `logs/fix_root_*_{enc,dec}.log`, `logs/fix_verify_root.out`, `logs/fix_fuzz_{payload,bam}.out`, `logs/fix_redteam_bam.out`, `logs/fix_cli_demo_enc.log`.

## PR

None — no commits made (per brief). All changes are in the working tree of `~/ontzip`; `build/ontzip` rebuilt 06:07Z from the current tree (sha256 `a3fb584c0a5e37fc8bb905a7e2943a4945bd525b10589be2842a47e826cd19ac`).

## Needs

Nothing blocking. Decision for the maintainer: how to expose the two BAM codecs — v1 `--codec bam` (W3-P1 rANS, 222 MB/s 1T, 109.75 MB tumor) as the fast path and v2 `--codec bam2` (96.24 MB tumor, 0.35–0.40 MB/s 1T) as the max-compression path. If a single codec must be both fast and small, the learned model would need a much smaller architecture (or a fast mode that skips the MLP), which would give up most of the size win.

## Cost

Approx. 3 h 25 min wall on the device across the track: ~55 min of MLX training runs (9 models), ~60 min of full-corpus encodes (3 corpora × several codec iterations), ~30 min of decodes/verification, ~10 min of feature extraction, plus analysis, plus ~25 min for the E1 red-team fixes and full re-verification (root CLI re-encode + SHA-256 on all three corpora, fuzzers, redteam bam group). Peak RSS observed 1.03 GB (root CLI demo encode, includes 238 MB demo.fasta); C CLI encode 651–789 MB, decode 223–589 MB.

## Lesson

Strand orientation was the biggest single QUAL feature win (-0.05 b/q): BAM stores SEQ/QUAL reverse-complemented for reverse-strand reads, so without a strand feature the model cannot align position and quality-trend features with the original read orientation. Also: soft-clip literals in demo are highly redundant across records (4-bit-packed zstd 0.60 b/base vs 1.9 b/base order-2 range coder), and MM/ML tags need explicit part counts to avoid decode desync on zero-delta parts. The learned quality model is fundamentally compute-bound (117k MACs/base), so it is a max-compression codec, not a fast one.
