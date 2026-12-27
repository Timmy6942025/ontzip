# Track E1 — conformance + red-team fuzzing for Wave 2 (pod5, bam, FQZ5, --ref, vcf, table)

## Outcome

Extended the conformance runner and the red-team suite to cover every Wave 2 codec and
corpus, ran them on each codec as it landed, and found/fixed a series of real bugs with
the owning tracks (all verified fixed). Final state: **97 entries across 48 experiments
and 15 corpora, all PASS, 0 failures, 0 crashes/leaks, 100% SHA-256 bit-exact**.
The main run started on `build/ontzip` sha256 `03a1caf3…` (04:26:39Z; 45 entries: `fq-*`,
`sig-*`, `integrated-*`, `integrated-cli-signal-*`, `integrated-cli-fastq-*`,
`fastq-cons-1t/fastq`) and W3-B1 rebuilt `build/ontzip` to `76d9c192…` (3,287,779 B,
04:51:14Z) mid-run (46 entries: `fastq-cons` on zymo/16s, `pod5`, `bam`, `bam --ref`,
`vcf`, `table`, `ref`, `auto`, `pod5_wave1`, `ref_gm`). The 6 `bam2` rows (BAMZ v2, codec
id 7, `--codec bam2` and `--codec bam2 --ref` on all three BAM corpora) were measured on
the final build `a3fb584c…` (3,304,275 B, 06:07:02Z) after W3-B1 fixed the two bam2
defects E1 found. `results.json["build"]` is `a3fb584c…`; every entry carries its own
`build_sha256` and the leaderboard header lists the rows measured on the earlier builds.

### What shipped

1. **`tools/conformance.py` (schema 2) + `tools/conformance.sh`**
   - 15 corpora: `signal`, `fastq`, `fastq_zymo`, `fastq_16s`, `pod5`, `pod5_wave1`,
     `bam`, `bam_normal`, `bam_demo`, `vcf`, `table`, `ref`, `ref_normal`, `ref_demo`,
     `ref_gm`. Loaders: ONTR, gzip/plain FASTQ, POD5 (pod5 lib), BAM (`gzip -dc` = raw
     uncompressed BAM), VCF (`gzip -dc` = raw VCF text), PQT0 table, `--ref` FASTQ via
     `samtools fastq -T '*'`. No decompressed corpus is written to disk.
   - 7 kinds with edge-case suites: signal 9, fastq 18, pod5 15 (incl. 100k-read skeleton),
     bam 17 (incl. BGZF-wrapped/truncated/corrupt), vcf 19 (incl. 64 KB/100 KB INFO,
     70 KB ID/sample, BGZF-wrapped), table 11, ref 16.
   - Adapters: `integrated-<kind>` Blood harness (supports failing and non-failing
     `encode_into`/`decode_into`), `integrated-cli-*` for every CLI codec (`signal-scm`,
     `signal-scm2`, `signal-edge/fast/levels/rice/speed/speed-rice`, `fastq` 1t/4t +
     32M/16M/64M blocks, `fastq-cons`/FQZ5 1t/4t, `pod5` 1t/4t, `bam` 1t/4t, `bam --ref`
     1t/4t, `vcf` 1t/4t, `table --mode auto|columnar`, `ref` 1t/4t, `ref-auto`, `auto` for
     signal/fastq/pod5/bam/vcf), experiments via stdio-v1 bench / `conformance.json` /
     `bench.json` / Blood-package harness.
   - BAM and VCF corpora also encode the original BGZF file and verify decode == raw;
     `--ref` modes verify decode-without-ref and decode-with-wrong-ref fail cleanly (or
     round-trip via raw fallback).
   - Build provenance: `results.json["build"]` (sha256/size/mtime at run start) and
     per-entry `build_sha256`; the leaderboard header lists rows measured on another
     build. Per-adapter timeout override (`fastq-cons` 3600 s 1t / 2400 s 4t; default
     600 s). Baselines folded in from E2's Wave 2 measurements and R4's VCF/Parquet
     comparison. `--wave2`, `--corpus`, `--no-bgzf-check`, `--selftest` (15 corpora,
     7 kinds, identity benches for pod5/bam/vcf/table/ref — SELFTEST PASSED).
   - A binary that ignores stdin (standalone self-bench program) is skipped with a clear
     reason instead of being reported as a probe failure.

2. **`experiments/redteam/tools/*`**
   - `gen_cases.py`: 293 cases — signal 38, fastq 41, bam 49, ref 22, vcf 22, pod5 25,
     container 86, raw 10.
   - `run_redteam.py`: groups `signal`, `fastq`, `pod5`, `bam`, `vcf`, `ref`, `container`,
     `raw`, `cli`, `all`; signal cases also run through `--codec signal-scm2`, fastq cases
     through `--codec fastq-cons` (FQZ5); `expect_path` support for BGZF-wrapped inputs.
   - `ref.py` widened to container/block/index codec ids ≤ 6 (VCF).
   - `fuzz_codec_payloads.py`: codecs store/signal/fastq/delta/pod5/bam/fastq-cons/vcf +
     signal aliases incl. `signal-scm2`.
   - `fuzz_pod5.py`, `fuzz_bam.py`, `fuzz_ref.py`, `fuzz_table.py` (new): file-level and
     payload mutations with repro files in `experiments/redteam/build/fuzz_repro/`.

3. **Handoff** `docs/conformance/`:
   `results.json` (schema 2, 91 entries, 15 corpora, 0 failures), `leaderboard.md`
   (ranked tables per corpus + baselines + edge-case matrix + repro commands), `README.md`
   (updated for Wave 2 with the final results table).

4. **New corpus** `corpora/wave2/happy_200k.pqt0` (46,308,825 B PQT0, 200,000 rows,
   11 columns) built from the happy VCF first 200k records via R4's
   `vcf_to_parquet.py` + R5's `parquet_ontz.build_pqt` for the `table` kind.

### Final results (build `76d9c192…` / `03a1caf3…`, 4 threads unless noted)

| Codec / mode | Corpus | Compressed B | Ratio | bits/unit | Enc MB/s | Dec MB/s | Peak RSS | Edges | vs strongest baseline |
|---|---|---:|---:|---:|---:|---:|---:|---|---|
| `--codec pod5` | pod5 (plasmid_556) | 511,722,541 | 1.09x vs .pod5 | 6.258 b/s | 30.3 | 123.8 | 1.91 GB | 15/15 | **-7.6%** vs FLAC -8 553,602,435 / VBZ 553,997,927 |
| `--codec pod5` | pod5_wave1 (chrom_acc_576) | 230,175,242 | 1.07x | 6.512 b/s | 29.8 | 146.9 | 631.6 MB | 15/15 | **-5.1%** vs FLAC -8 242,558,776 / VBZ 244,780,185 |
| `--codec bam` | bam (demo_tumor) | 117,063,263 | 1.77x vs BGZF | 4.172 b/b | 40.6 | 955.7 | 1.12 GB | 17/17 | +6.6% vs CRAM v3.1 L9 109,816,467; -43.6% vs BGZF |
| `--codec bam` | bam_normal | 52,358,745 | 1.72x | 4.314 b/b | 29.6 | 680.3 | 983.2 MB | 17/17 | +9.0% vs CRAM L9 48,047,252 |
| `--codec bam` | bam_demo | 39,967,311 | 1.75x | 4.476 b/b | 39.8 | 820.7 | 921.4 MB | 17/17 | **-25.6%** vs CRAM L9 53,724,957 |
| `--codec bam --ref` | bam (demo_tumor) | 109,754,801 | 1.89x | 3.911 b/b | 181.5 | 472.9 | 806.8 MB | 17/17 +2/2 | **-0.06%** vs CRAM v3.1 L9 109,816,467 |
| `--codec bam --ref` | bam_normal | 48,523,856 | 1.86x | 3.998 b/b | 123.0 | 282.4 | 711.8 MB | 17/17 +2/2 | +1.0% vs CRAM L9 48,047,252 |
| `--codec bam --ref` | bam_demo | 39,582,837 | 1.77x | 4.433 b/b | 83.3 | 111.1 | 1.26 GB | 17/17 +2/2 | **-26.3%** vs CRAM L9 53,724,957 |
| `--codec bam2` (BAMZ v2) | bam (demo_tumor) | 103,968,744 | 2.00x vs BGZF | 3.705 b/b | 1.4 | 1.4 | 804.2 MB | 17/17 | **-5.3%** vs CRAM v3.1 L9 109,816,467; -11.2% vs bam v1 |
| `--codec bam2` (BAMZ v2) | bam_normal | 47,270,872 | 1.90x | 3.895 b/b | 1.0 | 1.0 | 601.5 MB | 17/17 | +1.6% vs CRAM L9 48,047,252; -9.7% vs bam v1 |
| `--codec bam2` (BAMZ v2) | bam_demo | 37,072,262 | 1.89x | 4.152 b/b | 1.3 | 1.4 | 595.5 MB | 17/17 | **-31.0%** vs CRAM L9 53,724,957; -7.2% vs bam v1 |
| `--codec bam2 --ref` | bam (demo_tumor) | 96,243,396 | 2.16x | 3.430 b/b | 1.4 | 1.4 | 588.8 MB | 17/17 +2/2 | **-12.4%** vs CRAM v3.1 L9 109,816,467; -12.3% vs bam --ref |
| `--codec bam2 --ref` | bam_normal | 43,297,186 | 2.08x | 3.568 b/b | 1.0 | 1.0 | 569.0 MB | 17/17 +2/2 | **-9.9%** vs CRAM L9 48,047,252; -10.8% vs bam --ref |
| `--codec bam2 --ref` | bam_demo | 35,435,672 | 1.97x | 3.969 b/b | 1.4 | 1.4 | 1.03 GB | 17/17 +2/2 | **-34.0%** vs CRAM L9 53,724,957; -10.5% vs bam --ref |
| `--codec fastq-cons` (FQZ5) 1t/4t | fastq | 81,856,090 | 3.01x | 5.323 b/b | 3.5 / 3.9 | 3.4 / 3.6 | 1.32 GB | 18/18 | -1.2% vs FQZ4 v2 harness 84,033,923; -26.6% vs SPRING 85,078,528 |
| `--codec fastq-cons` (FQZ5) 1t/4t | fastq_zymo | 168,120,059 | 4.23x | 4.233 b/b | 5.5 / 6.0 | 5.1 / 5.3 | 1.21 GB | 18/18 | **-8.5%** vs CoLoRd 183,765,606; -19.0% vs SPRING 207,489,536 |
| `--codec fastq-cons` (FQZ5) 1t/4t | fastq_16s | 304,824,907 | 3.41x | 4.757 b/b | 4.5 / 4.6 | 4.2 / 4.2 | 1.33 GB | 18/18 | **-1.9%** vs CoLoRd 310,677,652; -12.6% vs SPRING 348,765,696 |
| `--codec fastq` (FQZ4 v2, 64M) | fastq_zymo | 180,514,770 | 3.94x | 4.546 b/b | 34.6 | 125.5 | 264.7 MB | 18/18 | **-1.8%** vs CoLoRd 183,765,606 |
| `--codec fastq` (FQZ4 v2, 64M) | fastq_16s | 351,038,892 | 2.96x | 5.479 b/b | 47.4 | 59.4 | 1.04 GB | 18/18 | +13.0% vs CoLoRd 310,677,652 |
| `integrated-fastq` (FQZ4 v2 harness) | fastq_zymo | 173,643,218 | 4.10x | 4.373 b/b | 30.7* | 120.6* | 1.92 GB | 18/18 | **-5.5%** vs CoLoRd |
| `integrated-fastq` (FQZ4 v2 harness) | fastq_16s | 337,237,778 | 3.08x | 5.263 b/b | 50.1* | 49.4* | 5.24 GB | 18/18 | +8.5% vs CoLoRd |
| `--codec fastq` (FQZ3, 8M default) | fastq_16s | 399,797,120 | 2.60x | 6.240 b/b | 251.9 | 519.9 | 74.5 MB | 18/18 | +28.7% vs CoLoRd; 252 MB/s enc |
| `--codec signal-scm2` | signal | 56,092,001 | 2.46x | 6.494 b/s | 24.9 | 169.8 | 208.3 MB | 9/9 | +0.06% vs SCM1 56,055,846; -6.3% vs VBZ 59,830,803 |
| `--codec vcf` | vcf (giab_hg001_happy) | 28,733,103 | 3.56x vs BGZF | 39.248 b/rec | 643.6 | 649.0 | 252.6 MB | 19/19 | **-67.5%** vs zstd -9 88,352,255; -71.9% vs BGZF |
| `table --mode auto` | table (happy_200k.pqt0) | 2,679,418 | 17.28x vs PQT0 | 107.177 b/row | 10.7 | 85.6 | 243.1 MB | 11/11 | **-29.3%** vs Parquet zstd L3 3,789,747 |
| `--codec fastq --ref` | ref (demo_tumor FASTQ) | 117,395,892 | 4.09x vs raw | 4.241 b/b | 63.5 | 538.8 | 426.8 MB | 16/16 +2/2 | **-43.1%** vs gzip -9 206,484,804 |
| `--codec fastq --ref` | ref_normal | 51,050,705 | 4.02x | 4.311 b/b | 54.5 | 436.4 | 428.3 MB | 16/16 +2/2 | **-42.8%** vs gzip -9 89,243,093 |
| `--codec fastq --ref` | ref_demo | 40,190,961 | 3.31x | 5.309 b/b | 44.0 | 371.7 | 423.2 MB | 16/16 +2/2 | **-32.0%** vs gzip -9 59,081,048 |
| `--codec fastq --ref` | ref_gm | 87,195,811 | 2.83x | 5.671 b/b | 41.5 | 470.4 | 406.0 MB | 16/16 +2/2 | **-21.8%** vs gzip -9 111,431,629 |
| `--codec auto` | signal / fastq / zymo / 16s | 56,818,260 / 87,700,166 / 291,056,612 / 399,797,120 | 2.43x / 2.81x / 2.45x / 2.60x | 6.578 / 5.703 / 7.329 / 6.240 | 182 / 298 / 315 / 295 | 428 / 664 / 764 / 722 | 30–69 MB | 9/9, 18/18 | auto picks signal-fast / FQZ3 |
| `--codec auto` | pod5 / bam / bam_normal / bam_demo / vcf | 525,714,496 / 117,063,263 / 52,358,745 / 39,967,311 / 28,733,103 | 1.06x / 1.77x / 1.72x / 1.75x / 3.56x | 6.429 b/s / 4.172 / 4.314 / 4.476 / 39.248 | 96 / 40 / 29 / 39 / 631 | 242 / 928 / 640 / 774 / 627 | 0.25–2.0 GB | 15/15, 17/17, 19/19 | auto pod5 uses FAST (525.7 MB) not SCM3 (511.7 MB) |

Notes:
- The `bam2` rows (BAMZ v2, codec id 7) are on the final build `a3fb584c…` (06:07:02Z):
  slow max-compression tier (~1.0–1.4 MB/s 4t, ~0.4 MB/s 1t), 17/17 edge cases and
  decode-without-ref / decode-with-wrong-ref clean-fail checks pass; `--ref` beats CRAM
  v3.1 L9 on all three corpora (-12.4% / -9.9% / -34.0%).
- The `bam` rows are on `76d9c192…` (W3-B1's BAMZ v2 in-progress build): 117,063,263 B /
  4.172 b/b, decode 955.7 MB/s vs 114,758,168 B / 4.090 b/b, decode 179.4 MB/s on the
  02:05 build (`23e02b78…`); `bam --ref` 109,754,801 B vs 107,038,839 B. The new build
  trades ~2% ratio for ~5x decode speed.
- `--codec auto` on pod5 uses `SIGNAL_MODE_FAST` (525,714,496 B) instead of MAX/SCM3
  (511,722,541 B) — reported to W3-S1.
- `integrated-fastq` (in-memory Blood harness) on the 1.04 GB 16s corpus peaks at 5.24 GB
  RSS (raw + compressed + decoded buffers in memory); the CLI streaming path uses 1.04 GB.
- Timings are wall-clock on the shared M4 Pro while other tracks were benchmarking; the
  same codec's numbers vary by ~10–20% run to run.

### Bugs found by E1 and fixed by the owning tracks (all verified on the final build)

| Track | Bug (repro) | Fix |
|---|---|---|
| D1 pod5 | 100k-read × 1-sample skeleton (16.9 MB) > default 8 MB block size → dec `raw length exceeds block size` (`pod5_many_reads_100k.pod5`) | encode_layout raises container block_size to cover P5MD skeleton (cap 64 MiB); 15/15 edges |
| C bam | `bench --codec bam` on 0-record BAMs: `round_trip: FAIL (memcmp)`, rc=1 (bam_header_only/empty_header/bgzf_header_only) | split_bam_ranges emits one header block when no records |
| C bam | `bam_pos_neg2` enc accepted, dec rejected (`bam pos`) | encoder rejects ref_id/pos/nref/npos < -1 |
| C bam | BGZF trailing bytes after EOF silently ignored (fuzzer flagged as mismatch vs gzip semantics) | clean-fail `bam bgzf trailing`; BGZF without EOF still accepted |
| C bam | BGZF EOF branch cleared cbuf then consumed cpos → `bounds_check` trap on every BGZF input (regression at 00:07) | cpos=0 in EOF branch; redteam bam 97 ok / 32 clean_fail / 2 accepted_invalid / 0 traps |
| A2 ref | encode hang >600 s on demo_tumor (unbounded open-addressing probe loop in map_read's 1024-slot diagonal table) | bounded probe loop; full demo_tumor encodes in 8.7 s |
| A2 ref | decode `fastq ref ins`/`fastq ref trailing` on read #2296 of demo_tumor (36,665 bp, trailing zero-match op shifted the shared bitstream by 1 bit) | omit trailing zero-match op; read2296 + full demo_tumor round-trip |
| A2 ref | lowercase ACGT reads → ChecksumMismatch (found by fuzz_ref) | raw unmapped fallback |
| A2 ref | `--codec auto --ref` rejected valid FASTQ edge cases (no final newline, zero-length seq, empty) | looks_like_fastq accepts them; auto treats empty as FASTQ |
| D2 scm2 | `integer_overflow` trap in s2_write_meta on `ontr_meta_extremes.ontr` (i64::MIN/MAX delta) | wrapping helpers s2_zz_delta/s2_unzz_add; signal group 0 traps |
| R5 vcf | any field ≥ 65,536 B (INFO value/key, FILTER, ID, CHROM, sample) enc ok but dec `vcf dict id`/`vcf allele prefix`/`vcf range overrun`/`vcf decoded length mismatch` | 32-bit raw lengths in StrModel/len_tree/n_alts/nparts/nvals + sentinel pair-key path for long single-ALT alleles |
| R5 vcf | payload fuzz: 32 traps + 3 timeouts on corrupted containers (`read_u32_le` on short payload, `shift_out_of_bounds` in dec_record, `model_prob` index out of bounds, huge-loop timeouts) | header ≥20 B check, POS bucket ≤64, base symbol ≤4, RangeDec byte budget, output overrun checks; 1416 cases all clean_fail |
| R5 table | payload fuzz: 94 traps (`shift_out_of_bounds` in dec_len), 44 timeouts, 134 header-only silent corruptions (PQTZ header/schema not checksummed) | bucket caps ≤64, MAX_TABLE_RAW/ROWS caps, PQTZ header + per-column/meta CRC32C; 1664 mutations 0 findings |
| W3-S1 pod5 | SCM3 decode guard `n_reads > comp.len()/54` rejected 100k-read skeleton (16.9 MB) → `CodecError.Truncated` on build 41f613e2 (03:11) | guard changed to `n_reads > raw_len/54`; build c93c4957 (03:13) 15/15 edges |
| W3-B1 bam2 | `--codec bam2` failed to round-trip records with `i`-type (int32) aux tags of small value (valid BAM; e.g. `NM:i:1` → dec `bam2 decode failed`, `NM:i:100000` → `ChecksumMismatch`; 5 redteam cases) — encoder dropped the original type byte and the decoder re-derived `C`/`S`/`I` | encoder preserves the original type byte when the value-derived type differs (mode bit 2, per-value type byte); build a3fb584c: bam2 redteam 67 ok / 27 clean_fail / 7 accepted_invalid / 0 wrong_roundtrip |
| W3-B1 bam2 | decoder crashes on corrupted container payloads: 8 crashes in `fuzz_bam.py --codec bam2` (6× SIGABRT, 2× SIGSEGV) + 5 in `fuzz_codec_payloads.py --codec bam2` (4× SIGABRT, 1× SIGSEGV) — uninitialized cleanup pointers in `aux_decode_block`'s `done:` path (UB, `nstreams` uninitialized) | all cleanup vars initialized, `nstreams` set after AUXS_MAX check, overflow-safe `cur_take`/K_ARR/K_ML/MM bounds, NULL checks; build a3fb584c: 0 crashes in both fuzzers (13 repro files clean errors) |
| A1 FQZ5 | 1t/4t encode of zymo (711 MB raw) and 16s (1.04 GB raw) exceeded the 600 s per-process timeout on the 02:05 build (<1.2 MB/s) | A1's final raw-SMix FQZ5: zymo 168,120,059 B at 5.5–6.0 MB/s, 16s 304,824,907 B at 4.5–4.6 MB/s; conformance adds a per-adapter timeout (3600 s 1t / 2400 s 4t) |

### Red team + fuzzers on the final build (`a3fb584c…`)

- `run_redteam.py --group all` (with bam2 cases added): **1059 ok, 305 clean_fail,
  69 accepted_invalid, 0 trap, 0 crash, 0 timeout, 0 silent_corruption, 0 wrong_roundtrip**.
  Per group: signal 224 ok / 30 clean_fail / 8 accepted_invalid (incl. `signal-scm2`);
  fastq 249/14/20 (incl. `fastq-cons`); pod5 52/13/3; bam 164/59/9 (bam v1 97/32/2 +
  bam2 67/27/7); vcf 104/2/4; ref 97/28/3; container 16/134/22; raw 147 ok;
  cli 6 ok / 25 clean_fail. bam2 cases: 101 → 67 ok, 27 clean_fail, 7 accepted_invalid,
  0 wrong_roundtrip (was 47/27/7/5 before the `i`-type aux fix).
  All accepted_invalid are lenient lossless round-trips (empty ONTR, quality bytes
  outside 33..126, BGZF without EOF, corrupt pod5 payloads, ref fallback, malformed aux)
  or `info` accepting invalid containers — documented, no silent corruption.
- Fuzzers (all 0 traps/crashes/timeouts/silent corruption):
  - `fuzz_pod5.py --quick`: 1,221 file + 1,057 payload mutations → 602 accepted_same,
    1,676 clean_fail.
  - `fuzz_bam.py --quick` (bam v1): 2,075 file + 553 payload → 618 accepted_same,
    2,010 clean_fail.
  - `fuzz_bam.py --codec bam2 --quick`: 2,075 file + 509 payload → 621 accepted_same,
    1,856 clean_fail, 107 accepted_invalid, **0 crash** (was 8 crashes before the fix).
  - `fuzz_ref.py --quick`: 2,147 pair + 527 payload → 1,937 accepted_same, 802 clean_fail.
  - `fuzz_table.py --quick`: 1,664 mutations → 14 accepted_same, 1,650 clean_fail.
  - `fuzz_codec_payloads.py` (valid raw inputs): pod5 2,853; bam 1,454; bam2 1,343
    (0 crash, was 5); fastq-cons 1,454; signal-scm2 1,453; vcf 1,500 — all clean_fail.
  - Total 21,885 mutations on the final build, 0 serious findings.

### Files left

- `docs/conformance/results.json` (schema 2, 97
  entries, 48 experiments, 15 corpora, 0 failures, build `a3fb584c…`, per-entry build sha)
- `docs/conformance/leaderboard.md`
- `docs/conformance/README.md`
- `docs/reports/track-e1-conformance-redteam.md` (this file)
- Working tree (uncommitted, maintainer commits): `tools/conformance.py`, `tools/conformance.sh`,
  `experiments/redteam/tools/{bam_build.py,gen_pod5_cases.py,gen_cases.py,run_redteam.py,ref.py,fuzz_codec_payloads.py,fuzz_pod5.py,fuzz_bam.py,fuzz_ref.py,fuzz_table.py}`,
  `corpora/wave2/happy_200k.pqt0` (new corpus, gitignored).
- Redteam/fuzz outputs: `experiments/redteam/build/{redteam_results.json,fuzz_pod5.json,fuzz_bam.json,fuzz_ref.json,fuzz_table.json,fuzz_payload_*.json}`.

## PR

None — no commits were made (maintainer commits). All changes are in the working tree.

## Needs

Nothing blocking. Notes for the maintainer:
- The tree moved repeatedly during the session (A1's FQZ5 rebuilds at 03:06, 03:26, 03:46,
  03:52, 04:06, 04:26; W3-S1's pod5/SCM3 at 03:11/03:13; W3-B1's bam at 04:51 and bam2 at
  06:07). `results.json["build"]` is the final build `a3fb584c…` (06:07:02Z); the 6 bam2
  rows are on `a3fb584c…`, 46 rows on `76d9c192…`, 45 rows on `03a1caf3…` — the
  leaderboard header lists the rows on earlier builds. If `build/ontzip` changes again,
  re-run `tools/conformance.sh --all --wave2` (~50 min) and the fuzzers (~5 min).
- `--codec auto` on pod5 uses `SIGNAL_MODE_FAST` (525,714,496 B) instead of MAX/SCM3
  (511,722,541 B) — auto does not pick the best pod5 mode; suggested to W3-S1.
- `--codec bam` on `76d9c192` is 117,063,263 B / 4.172 b/b with 955.7 MB/s decode vs
  114,758,168 B / 4.090 b/b with 179.4 MB/s on the 02:05 build; `bam --ref` is
  109,754,801 B vs 107,038,839 B earlier. `--codec bam2` (BAMZ v2, final build a3fb584c)
  is 103,968,744 B (2.00x, 3.705 b/b) and 96,243,396 B with `--ref` (2.16x, 3.430 b/b,
  -12.4% vs CRAM v3.1 L9) on demo_tumor, at ~1.4 MB/s 4t (max-compression tier).
- `integrated-fastq` harness on the 1.04 GB 16s corpus peaks at 5.24 GB RSS (in-memory
  harness buffers); the CLI streaming path uses 1.04 GB.
- `sig-neural` (R2's standalone self-bench binary, not a stdio-v1 bench) is skipped with a
  clear reason instead of a probe failure.
- `experiments/fq-turbo` has no bench binary (B moved binaries to `/tmp/fq_turbo_bins/`);
  it is discovered via the Blood-package harness and matches `integrated-fastq` (FQZ4 v2).

## Cost

- No external spend: $0.00 (no-charge route), 874 turns, 195,055,102 tokens (1,234,030
  uncached input, 193,246,848 cache read, 574,224 output, 294,809 reasoning).
- Wall time: ~9.5 h on the device (22:00Z–07:35Z), including waiting on sibling fixes and
  several full-suite runs (two cancelled when the build moved mid-run, one killed by the
  30-min background timeout) plus the bam2 conformance rows (~2.5 h at ~1.0–1.4 MB/s).
- Disk: workspace 3.4 GB / 4.8 GB cap (added 46 MB `happy_200k.pqt0`); scratch in
  `~/.ontzip-work/conformance` (~32 MB) and `/tmp`.

## Lesson

- **Fuzz the decoders, not just the encoders.** Every Wave 2 codec passed its corpus
  round-trip and edge cases, yet container-payload fuzzing found 32 traps + 3 timeouts in
  the VCF decoder and 94 traps + 44 timeouts + 134 header-only silent corruptions in the
  PQTZ table decoder — all on corrupted inputs that a clean encoder never produces.
- **Checksums must cover metadata, not just payloads.** PQTZ verified per-column crc32c
  but not the header/schema, so a flipped column name decoded "successfully" to a
  different table; adding a header CRC closed it.
- **16-bit length fields are a recurring cliff.** VCF's StrModel/len_tree truncated at
  65,536 bytes; the fix was 32-bit lengths plus a sentinel path for long single-ALT alleles.
- **BGZF semantics need a reference oracle.** gzip/samtools ignore trailing garbage after
  the EOF marker; the fuzzer's expectation had to match (decompress valid prefix) and the
  codec now rejects trailing bytes cleanly.
- **Build provenance matters when the tree moves.** Other tracks rebuilt `build/ontzip`
  mid-run repeatedly; recording `build.sha256`/`mtime` at run start and per-entry
  `build_sha256` keeps every number attributable, and re-running affected rows with
  `--experiment NAME` merges them into the same `results.json`.
- **Runner robustness:** non-failing `encode_into` signatures (B's codec) needed a harness
  template branch; standalone self-bench binaries (R2's sig-neural) must be detected as
  "ignores stdin" and skipped, not reported as probe failures; slow codecs need a
  per-adapter timeout override rather than a global one.
