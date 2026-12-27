# Track E2 — Wave 2 benchmarks (SPRING/CoLoRd/CRAM/BGZF/VBZ/FLAC) + docs

Thread: `experiment` — completed 2026-12-27 00:23 UTC; Wave 3 results folded
2026-12-27 05:55 UTC.

## Outcome

Wave 2 benchmark matrix is complete, verified, and documented; all Wave 2 baseline bytes are
locked in `tools/bench.py` `REFERENCE` and `tools/bench.sh verify` passes for Wave 1 + Wave 2.
No commits were made (changes left in the working tree for the maintainer).

### 1. Harness extension (`tools/bench.py`, `tools/bench.sh`)

- Added Wave 2 corpora to `CORPORA` / `WAVE2_CORPORA`: `fastq_zymo`, `fastq_16s`, `bam_tumor`,
  `bam_normal`, `bam_demo`, `pod5_plasmid`, `pod5_chrom`; `load_corpus` handles gz/plain FASTQ,
  ONTR raw extraction, POD5 raw int16 extraction (in memory; no decompressed corpus on disk).
- New runners: `bench_bam` (`samtools` 1.25; kinds `orig`, `bgzf`, `bgzf9`, `cram31`,
  `cram31-l9`; SAM SHA-256 streaming verification), `bench_vbz_pod5` (in-process
  `pod5.vbz_compress_signal` sum), `bench_pod5_raw` (streams raw int16 from `.pod5` to
  FLAC/zstd stdin, temp compressed file, decoder stdout hashed streaming), `run_wave2_baselines`
  (`--only wave2|fastq_zymo|fastq_16s|bam|pod5|pod5_plasmid|pod5_chrom`).
- `verify` checks Wave 2 reference bytes; `render_leaderboard` adds Wave 2 FASTQ/BAM/CRAM/POD5
  sections, a Parquet+VCF add-on section, and a Wave 2 headline comparison; `write_outputs`
  writes Wave 2 corpus checks and specialized commands.
- `tools/bench.sh verify` → `VERIFY PASS: all reference baseline bytes match` (Wave 1 + 31
  Wave 2 reference entries). `tools/bench.sh selftest` → `SELFTEST PASS` (14 checks).

### 2. Arm64 source rebuilds (binaries in `~/.local/ontzip-tools/bin/`)

- **CoLoRd 1.2.1** (commit `25b2860`, mimalloc `dd73480`): arm64 compat headers for
  `_mm_prefetch`, libdivide `operator==` fix, KMC `defs.h`/`cpu_info.cpp`/`intr_copy.h` arm64
  stubs; clang++ + libomp. Binary SHA-256 `fc67c39032122c014b6241dc13a411b4985d4cb8fb5e1258d9fc2ccb65e9f1b2`
  (identical to Wave 1).
- **SPRING** (commit `12a71c1`): CMake AppleClang accept, `cloudflare_zlib/zutil.h` `fdopen`
  macro removal, `-Dspring_optimize_for_native=OFF -Dspring_optimize_for_portability=OFF` +
  libomp rpath. Binary SHA-256 `ff5b6d2e352204d2648753aa38e632869328f976802205d05e97d456a1206289`;
  validated on Wave 1 `gm24631_271.fastq.gz` → exactly 85,078,528 B.
- Wrappers `spring-dec` / `colord-dec`: `out=/dev/null` for measurement, `out=-` streams via
  FIFO for SHA-256 verification. Build trees and scratch removed; provenance logs/patches kept
  in `~/.ontzip-work/e2/build-provenance/`.

### 3. Wave 2 baseline results (all PASS SHA-256 except SPRING on zymo)

**FASTQ** (`corpora/wave2/zymo_gut_200k.fastq.gz`: 711,760,223 raw B, 317,695,885 bases,
200,000 records; `bact_16s_barcode05.fastq`: 1,039,248,644 raw B, 512,598,331 bases, 334,571
records):

| Codec | Threads | zymo bytes | zymo b/base | 16S bytes | 16S b/base | Round-trip |
|---|---:|---:|---:|---:|---:|---|
| **CoLoRd 1.2.1 `-q org -p memory`** | 4 | **183,765,606** | **4.6275** | **310,677,652** | **4.8487** | PASS both |
| SPRING arm64 `-c -l` | 1 | 207,489,536 | 5.2248 | 348,765,696 | 5.4431 | **FAIL zymo** / PASS 16S |
| zstd 1.6.0 `--ultra -22 -T1` | 1 | 209,193,546 | 5.2680 | 357,919,190 | 5.5860 | PASS both |
| gzip 487.40.2 `-9` | 1 | 273,403,797 | 6.8847 | 503,139,806 | 7.8524 | PASS both |
| BGZF 1.25 `bgzip -l 9` | 1 | 282,121,447 | 7.1042 | 492,040,937 | 7.6792 | PASS both |

- **SPRING is NOT lossless on zymo** (honest finding, verified twice): decode exits 0 but
  38,118/200,000 header lines differ (`hac@v4.2.0` → `hac2v4.2.0`/`hac4v4.2.0`/`hac0v4.2.0`; all
  200,000 zymo headers contain an internal `@`), decoded 711,755,334 vs 711,760,223 B (−4,889 B),
  SHA-256 `3f8df98bc73e9556767e2fdb23110b48ece2c83af72d2435ff973ad7a216a197` vs raw
  `4fb5bda6856852b4e374a010e70461509ef4538851c3b6bceb1c488453f8a7e2`; sequence/`+`/quality lines
  byte-identical. Root cause: SPRING ID compression (`src/id_compression/src/id_compression.cpp`)
  with variable token counts across UUID hex runs. `-l` is required (default rejects reads >
  MAX_READ_LEN; zymo max 4,963 bp). Recorded as FAIL, not a valid lossless baseline. 16S headers
  have no internal `@` (0/334,571) and SPRING passes there (348,765,696 B).
- zstd -22: zymo enc CPU 798.82 s / dec CPU 1.08 s / RSS 1.39 GiB; 16S enc CPU 1364.84 s / dec
  CPU 1.43 s / RSS 1.51 GiB. CoLoRd 16S enc RSS 1.92 GiB (extreme coverage), dec 483.2 MiB.

**Aligned BAM / CRAM v3.1** (`samtools` 1.25, single-thread `-@ 0`; all PASS SAM SHA-256):

| Corpus | Original BAM | BGZF default | BGZF level 9 | CRAM v3.1 | CRAM v3.1 level 9 | Ref |
|---|---:|---:|---:|---:|---:|---|
| `demo_tumor.bam` (14,990 rec, 224,493,646 bases) | 207,601,904 | 207,540,478 | 197,811,852 | 110,211,169 | **109,816,467** | `chr20.fna` |
| `demo_normal.bam` (7,642 rec, 97,084,654 bases) | 90,012,452 | 90,013,463 | 85,915,615 | 48,205,626 | **48,047,252** | `chr20.fna` |
| `demo.bam` (6,632 rec, 71,428,107 bases) | 69,977,139 | 69,978,547 | 66,487,515 | 53,936,768 | **53,724,957** | `demo.fasta` |

- CRAM v3.1 level 9 is strongest: 47.1% / 46.6% / 23.2% smaller than the distributed BAMs
  (3.913 / 3.959 / 6.017 bits/base); CRAM enc RSS 262–406 MiB, BGZF RSS 8.5–10.6 MiB.
- `samtools view -l 9` is a library filter, not compression level; used `-O bam,level=9` and
  `-O cram,version=3.1,level=9`.

**POD5 signal** (raw int16 samples; all PASS samples SHA-256):

| Corpus | VBZ sum | FLAC 1.5.0 `-8` | zstd 1.6.0 `--ultra -22 -T1` |
|---|---:|---:|---:|
| `plasmid_556.pod5` (208 reads, 654,130,945 samples, 1,308,261,890 raw B) | 553,997,927 (0.8469 B/s, 6.7754 b/s) | **553,602,435** (0.8463 B/s, 6.7705 b/s) | 608,477,607 (0.9302 B/s, 7.4417 b/s) |
| `chrom_acc_576.pod5` (966 reads, 282,753,070 samples, 565,506,140 raw B) | 244,780,185 (0.8657 B/s, 6.9256 b/s) | **242,558,776** (0.8578 B/s, 6.8628 b/s) | 288,690,528 (1.0211 B/s, 8.1680 b/s) |

- FLAC -8 is 0.91% smaller than VBZ on chrom and 0.07% smaller on plasmid; zstd -22 raw int16 is
  19.0% larger than FLAC -8 on chrom and 9.9% larger on plasmid. VBZ RSS is the Python process
  peak (2.81 GiB plasmid, 1.00 GiB chrom); FLAC RSS 2.6 MiB.

### 4. maintainer add-on: Parquet+zstd and VCF baselines (corrected 01:45 UTC)

Scripts `experiments/vcf-parquet/scripts/parquet_vcf.py`, `parquet_l3.py` (pyarrow 22.0.0 in
`~/.local/ontzip-venv`; samtools 1.25). Entries added to `experiments/bench/results.json`
(`source: "addon"`) and rendered in `tools/leaderboard.md` / `handoffs/bench/leaderboard.md`
§"Wave 2 — Parquet+zstd and VCF add-on baselines". **Correction: pyarrow's default zstd level is
1, not 3** (verified: default == explicit L1 on both tables; R4 independently confirmed on 2,048
BAM records).

**Parquet+zstd on `gm24631_271.fastq.gz`** (3,886 records, 123,012,560 bases, 246,637,171 raw
B; columns `name`, `seq`, `qual`; round-trip reconstructed exact FASTQ bytes, SHA-256 match):

| Encoding | Bytes | bits/base | Ratio | Write s |
|---|---:|---:|---:|---:|
| Parquet zstd default (L1) | 114,635,137 | 7.4552 | 2.15x | 0.41–0.76 |
| Parquet zstd explicit L3 | 108,567,322 | 7.0606 | 2.27x | 1.10 |
| Parquet zstd L19 | 94,730,482 | 6.1607 | 2.60x | 176–181 |
| Parquet zstd L19, no dict on seq/qual | 94,844,119 | 6.1681 | 2.60x | 177–182 |
| Parquet zstd default (L1), no dict on seq/qual | 114,638,640 | 7.4554 | 2.15x | 2.1–2.6 |

- ONTZ FQZ4 single-block 81,940,062 B (5.3289 b/base) is **13.5% smaller** than Parquet zstd L19
  and **28.5% smaller** than Parquet default L1; ONTZ FQZ1 8M 87,700,166 B is 7.4% / 23.5%
  smaller; ONTZ FQZ3 84,083,787 B is 11.2% smaller than Parquet L19. Parquet L19 is 2.2% smaller
  than raw zstd -22 (96,890,094 B) and 0.65% larger than the Wave 1 custom columnar experiment
  (94,117,881 B); Parquet default L1 is 2.9% larger than gzip -9 (111,431,629 B). Peak RSS
  851.7 MiB. R4 on the 100 MB subset (1,506 reads, 49,856,930 bases): Parquet L3 tuned
  43,949,754 B (7.052 b/base), L9 41,278,289 B, L19 38,777,876 B (6.222 b/base, 42.05 s), L19
  4 MB pages 38,564,645 B; ONTZ FQZ4 64M 34,759,096 B (5.577 b/base, 3.94 s) is 10.4% smaller
  and 10.7x faster to write; ONTZ FQZ1 35,518,405 B (5.699 b/base, 0.33 s) is 8.4% smaller and
  127x faster.

**Parquet+zstd on `demo_tumor.bam`** (14,990 records, 224,493,646 bases, SAM 502,302,551 B, BAM
207,601,904 B; columns `qname, flag, rname, pos, mapq, cigar, rnext, pnext, tlen, seq, qual,
aux`; round-trip reconstructed exact SAM bytes, SHA-256 `6dfe71de…` match):

| Encoding | Bytes | bits/base | Ratio vs BAM | Write s |
|---|---:|---:|---:|---:|
| Parquet zstd default (L1) | 176,376,081 | 6.2853 | 1.177x | 0.77–2.29 |
| Parquet zstd explicit L3 | 156,880,220 | 5.5905 | 1.324x | 1.63 |
| Parquet zstd L19 | 130,075,867 | 4.6354 | 1.596x | 311.98 |
| Parquet zstd default (L1), no dict on long cols | 176,340,029 | 6.2840 | 1.177x | 2.98 |

- Parquet L19 is 37.3% smaller than the original BAM and 34.2% smaller than BGZF L9
  (197,811,852 B), but **18.4% larger than CRAM v3.1 L9** (109,816,467 B), **21.5% larger than
  ONTZ BAMZ `--ref`** (107,038,839 B), and 13.3% larger than ONTZ BAMZ no-ref (114,758,168 B).
  Parquet default L1 is 15.0% smaller than the original BAM and 60.6% larger than CRAM v3.1 L9.
  Peak RSS 982.6 MiB. R4 tuned writer: L3 156,851,031 B (5.5895 b/base, 2.42 s), L9 157,763,144 B
  (non-monotonic: larger than L3), snappy 318,240,290 B, split meta 13,069,065 B + seq+qual
  117,007,619 B = 130,076,684 B; L19 130,076,336 B (469 B from our writer). Per-column L19:
  seq 7,440,569 B (0.265 b/base, overlapping-read artifact), qual 109,554,455 B (3.904 b/base,
  84% of file), aux 10,354,930 B, cigar 2,384,067 B.

**VCF from `demo_tumor.bam` + `chr20.fna`** (majority-allele caller on `samtools mpileup -B -Q
13 -q 0`; 3,055,824 pileup positions, 3,491 SNPs, 0 indels; VCF 4.2 with `GT:DP:AD`):

| Metric | Value |
|---|---:|
| Raw VCF bytes | 221,489 |
| gzip -9 bytes | 28,879 (66.18 bits/variant) |
| BGZF (`bgzip -l 9`) bytes | 26,344 (60.37 bits/variant) |
| vs original BAM (207,601,904 B) | 0.0127% (7,881x smaller) |
| vs CRAM v3.1 L9 (109,816,467 B) | 0.0240% (4,169x smaller) |

- VCF is a **lossy variant summary** (only differences from the reference; no read sequences,
  qualities, or raw signal), so it is compared only at its own level (60.37 bits/variant BGZF,
  66.18 bits/variant gzip -9), not against lossless raw-read/signal formats. `bcftools` is not
  installed and samtools 1.25 `mpileup` no longer emits VCF; BAQ was disabled for bounded effort
  (9.7 s, 53.2 MiB RSS vs >10 min with BAQ). R4's strict caller got 79 SNVs (6,545 raw B, bgzip
  1,651 B, gzip 1,775 B, zstd -19 1,511 B, Parquet L19 5,365 B, columnar 3,427 B).
- R4 real ONT VCF comparison: Sniffles2 SV VCF (18,751 records, 385,321,231 raw B) BGZF
  29,193,537 B → columnar v2 14,152,349 B (-51.5%, 6,038 bits/record); happy small-variant VCF
  (6,064,664 records, 1,198,241,194 raw B) BGZF 105,660,000 B → columnar v2 42,178,484 B
  (-60.1%, 55.6 bits/record); Parquet L19 18,428,434 / 82,777,424 B.

### 4b. Wave 2 codec results folded in (01:45 UTC)

All Wave 2 codec reports landed after the core matrix; docs/leaderboards updated additively:

- **BAMZ (`--codec bam`, optional `--ref`; Track C)**: `--ref` 107,038,839 / 47,425,190 /
  38,859,980 B on demo_tumor / demo_normal / demo (3.8144 / 3.9079 / 4.3525 b/base; -2.88% /
  -1.62% / -27.95% vs CRAM v3.1; -2.53% / -1.29% / -27.67% vs CRAM v3.1 L9; 1.80–1.94x vs BGZF);
  no-ref 114,758,168 / 51,427,738 / 39,407,476 B (beats BGZF 1.75–1.81x; beats CRAM on demo
  -26.94%). SAM SHA-256 and raw BAM `gzip -dc` SHA-256 match; decoded BAM is uncompressed BAM
  (382,070,490 B tumor), not byte-identical BGZF. Tests 170/170, selftest 9/9, red-team bam group
  0 traps.
- **SCM2 (`--codec signal-scm2`; Track D2)**: 56,055,846 B = 6.490 b/s integrated (-0.028% vs
  SCM1, -6.31% vs VBZ), dec 217.3 MB/s 1T; CLI 64M 56,092,001 B = 6.494 b/s (dec 183.6 MB/s
  streaming); plasmid_subset 116,799,932 B = 6.395 b/s.
- **Native `.pod5` (`--codec pod5`; Track D1)**: plasmid_556 556,222,416 → 514,970,977 B
  (6.298 b/s; -7.04% vs VBZ, -6.98% vs FLAC -8); chrom_acc_576 245,311,232 → 230,234,889 B
  (6.514 b/s; -5.94% vs VBZ, -5.08% vs FLAC -8); byte-identical SHA-256.
- **`--ref` FASTQ (FQZR; Track A2)**: demo_tumor 480,143,295 → 117,395,892 B (4.2408 b/b; seq
  0.3905 b/b), demo_normal 205,247,791 → 51,050,705 B (4.3108 b/b), demo 132,838,968 →
  40,190,961 B (5.3093 b/b), gm24631 246,637,171 → 87,195,811 B (5.6706 b/b).
- **FQZ4 v2 (static rANS; Track B)**: gm24631 single-block 84,033,924 B = 5.4650 b/b (-1.23% vs
  SPRING, +2.55% vs v1, dec 99.0 MB/s = 29x v1, RSS 650 MB); zymo single-block 173,646,091 B =
  4.373 b/b (-5.51% vs CoLoRd, dec 93.3 MB/s); CLI 32M 86,705,712 / 185,447,570 B (dec 102.1 /
  92.2 MB/s, RSS 243 / 161 MB).
- **Neural signal (experiment; Track R2)**: signal_subset 55,737,508 B = 6.4532 b/s (-0.595% vs
  SCM1, -6.84% vs VBZ); plasmid 520,958,279 B = 6.3713 b/s (+0.468% vs SCM1). 5.1693 b/s floor
  is non-causal; causal rate ~6.4 b/s.
- **Native VCF codec (Track R5, `--codec vcf`, VCF1/VCFR, CODEC_VCF=6)**: on
  `corpora/wave2/giab_hg001_happy.vcf.gz` (102,304,634 B BGZF; 1,160,380,574 raw; 5,856,769
  records) **28,733,704 B** = 39.248 bits/variant = 3.560x BGZF (-71.9% vs BGZF, -68.2% vs
  bgzip -l 9 90,302,885, -68.8% vs gzip -9 92,187,037, -56.8% vs zstd -19 66,491,739, -55.3% vs
  zstd --ultra -22 64,257,056, -71.0% vs Parquet L3 99,167,680, -56.8% vs Parquet L19
  66,491,104); 4T enc 520.3 / dec 580.2 MB/s (2.23 / 2.00 s, RSS 222.4 / 153.1 MB), 1T 164.6 /
  199.7 MB/s; decode SHA-256 matches raw; E1 conformance PASS 19/19 edges (28,733,103 B),
  payload fuzz 1,269/1,269 clean_fail; long-field ≥ 65,536 B bug fixed.
- **Parquet table mode (Track R5, `ontzip table enc|dec`, PQT1)**: generic `.parquet` container
  = byte-identical STORE wrapper (+816…+1,264 B); table mode FASTQ gm24631 → FQZ4 84,034,202 B
  (-11.3% vs Parquet L19 95,928,032 tuned / 94,730,381 default rg1; -22.6% vs tuned L3
  108,640,898), PQT1 85,824,761 B (-9.4%); SAM demo_tumor → BAMZ no-ref 114,758,573 B (-11.8%
  vs Parquet L19 130,076,336; +4.5% vs CRAM v3.1 L9), BAMZ `--ref chr20.fna` 107,039,243 B
  (-17.7% vs Parquet L19; -2.5% vs CRAM v3.1 L9), PQT1 no-ref 114,114,912 B (-12.3% vs Parquet
  L19; best reference-free); table equality + canonical hash match; E1 table conformance 11/11
  PASS on `happy_200k.pqt0` (46,308,825 B → 2,679,370 B, 17.28x).
- **Joint run-level archive (Track R1, experiment, rejected)**: plasmid_556.pod5 + matched
  basecalls `plasmid_basecalls.fastq` (203 records, 15,383,355 B, 7,672,494 bases; 5 UUIDs
  missing; basecalls do not align to signal at base level). Best separate sum 518,321,786 B
  (native pod5 514,970,977 + FQZ4 3,350,809) vs 10% target 466,489,607 B; empirical cross-layer
  gain ≤ 2.53 MB (0.49%), joint projection 515.79 MB (49.3 MB above target). Basecall baselines:
  FQZ4 3,350,809 B, SPRING 3,636,224 B, FQZ1 3,658,610 B, zstd -19 4,103,445 B, gzip -9
  4,542,395 B; CoLoRd segfault.
- **Pending at 02:05 UTC**: Track A1 FQZ5 and Track E1 final report — both landed later and are
  folded in §4c below.

### 4c. Wave 3 results folded in (05:55 UTC)

All Wave 3 reports landed 03:16–05:49 UTC; docs, leaderboards, results.json and handoff updated
additively (no root code changes, no commits):

- **W3-S1 SCM3 + native pod5 SCM3** (`src/signal/scm3.blood`; `--codec signal-scm3` /
  `--signal-mode scm3`; pod5 P5SG routes to SCM3): plasmid_556 **511,722,541 B = 6.2583 b/s**
  (91 blocks; -7.63% vs VBZ 553,997,927, -7.56% vs FLAC -8 553,602,435, -0.63% vs SEDG 8M
  514,970,977; enc 4T 18.86 s / 925 MB, dec 4T 4.54 s / 329 MB, dec 1T 10.80 s / 248 MB); SCM3
  ONTR FIFO 8M plasmid 511,419,166 B = 6.2546 b/s; chrom_acc_576 **230,175,242 B = 6.5124 b/s**
  8M / **229,329,414 B = 6.4885 b/s** 64M; signal_subset SCM3 64M **56,092,001 B = 6.4942 b/s**
  (dec 185 MB/s 1T), 8M 56,307,718 B = 6.5192 b/s (dec 166 MB/s 1T); `<55 MB` and `>300 MB/s`
  1T targets not met; MLX 256×256 MLP val 6.4183 b/s (too slow, rejected); MDN K=8 diverged;
  parametric/Kalman/per-read predictor refinements rejected; byte-identical SHA-256.
- **A1 FQZ5** (`--codec fastq-cons`, alias `fqz5`, magic FQZ5, CODEC_FASTQ + mode 200): 16S
  **304,824,907 B** (4.757 b/b, -1.88% vs CoLoRd 310,677,572, -12.60% vs SPRING 348,765,696,
  -24.04% vs zstd -19); zymo **168,120,059 B** (4.234 b/b, -8.51% vs CoLoRd 183,765,527, -18.97%
  vs SPRING 207,489,536, -21.73% vs zstd -19); 64M slices 16S 20,037,634 vs CoLoRd 21,609,325
  (-7.3%), zymo 15,958,446 vs 17,372,882 (-8.1%); enc/dec 3.9–5.4 MB/s; 15–35% target not
  reached (quality is the floor); final binary sha256 `79dc1abd…` (3,287,779 B), blood test
  180/180, selftest 10/10.
- **R3 learned FASTQ quality model** (experiment `experiments/r3-learned`, not integrated):
  gm24631 **77,826,106 B** vs FQZ4 81,940,062 (-5.021%; below 78 MB target; -8.5% vs SPRING
  85,078,528); qual 51,465,767 B (3.3470 b/q vs 3.6401), seq 25,872,482 B (1.6826 b/b), model
  392,560 B, hdr 95,263 B; 0.40/0.38 MB/s 1T; MLX/Metal training ~15 min; SHA-256 match.
- **W3-P1 perf/SIMD**: BAMZ v1 rANS (`--codec bam`) dec 1T 222 MB/s real / 227 user, 4T 570
  MB/s; enc 52/150 MB/s; demo_tumor `--ref` 109,754,801 B (+2.54% vs old range-coded
  107,038,839), normal 48,523,856 (+2.32%), no-ref 52,358,745 (+1.81%); SCM2 v6 dec 1T 209/203
  MB/s 64M, 4T 384 MB/s 8M, bitstream unchanged 56,092,001 B; FQZ4 v2 seq dec 1T 110.6/109.6
  MB/s gm32 (86,705,711 B), 133.8/132.8 MB/s zymo32 (185,447,162 B); BAMZ target met, SCM2/FQZ4
  targets not met.
- **W3-B1 BAMZ v2** (`--codec bam2`, codec id 7; `src/bam/v2.blood`, `src/ffi/bamz2.c` + embedded
  565 KB model): demo_tumor `--ref` **96,243,396 B** (3.4297 b/b, -12.67% vs CRAM v3.1
  110,211,169, -10.09% vs v1 range 107,038,839, 2.157x vs BGZF); normal **43,297,186 B** (3.5678
  b/b, -10.18% vs CRAM, -8.70% vs v1); demo **35,435,672 B** (3.9687 b/b, -34.30% vs CRAM,
  -8.82% vs v1); QUAL 3.0575/3.1941/3.4418 b/q; slow max-compression tier (~1.4 MB/s 4T, ~0.4
  MB/s 1T); v1 rANS stays fast path; blood test 180/180, selftest 10/10.
- **E1 conformance/red-team final**: 91 entries / 46 experiments / 15 corpora ALL PASS, 0
  failures, 100% SHA-256; red team 992 ok / 278 clean_fail / 62 accepted_invalid / 0 traps;
  fuzzers 17,958 mutations 0 findings; E1 re-running with bam2 added.
- **Leaderboard/results**: `~/.ontzip-work/e2/add_wave3.py` added 18 `wave3-codec` entries to
  `experiments/bench/results.json` (SCM3 64M/8M, pod5 SCM3 plasmid/chrom/64M, FQZ5 zymo/16S,
  r3-learned, FQZ4 v2 seq 32M gm/zymo, SCM2 v6 64M/8M, BAMZ rANS ref/noref, BAMZ v2
  tumor/normal/demo) and regenerated `tools/leaderboard.md` + `handoffs/bench/{leaderboard.md,
  results.json,baseline_verification.txt}`. Headline now: fastq_zymo FQZ5 168,120,059 (+8.51% vs CoLoRd),
  fastq_16s FQZ5 304,824,907 (+1.88%), bam_tumor/normal/demo BAMZ v2 96,243,396 / 43,297,186 /
  35,435,672 (+12.36% / +9.89% / +34.04% vs CRAM L9), pod5_plasmid SCM3 511,722,541 (+7.56% vs
  FLAC -8), pod5_chrom SCM3 64M 229,329,414 (+5.45%).
- **Docs**: `docs/BENCHMARKS.md` Wave 3 section + header/status + BAM paragraph mentioning
  bam/bam2; `docs/SPEC.md` §4 Wave 3 results, §5 BAMZ v1/v2 + CLI + architecture tree, §7
  W3-S1/W3-A1/W3-R3/W3-P1/W3-B1/W3-E1 ledger rows, §8 Wave 3 gates, §9 corrections 32–37, item 11
  marked superseded; `docs/EXPERIMENTS.md` §10.8 folded + §11 Wave 3 experiments (11.1–11.6);
  `docs/ARCHITECTURE.md` §10.3 Wave 3 additions; `docs/USAGE.md` Wave 3 codecs commands + top
  status/synopsis/options/troubleshooting updated; `README.md` Wave 3 status, CLI/codecs, Wave 3
  results table, verification, repository layout; `handoffs/bench/wave2_baselines.md` Wave 3
  section + pending folded.
- **Verification**: `tools/bench.sh verify` → `VERIFY PASS: all reference baseline bytes match`;
  `tools/bench.sh selftest` → `SELFTEST PASS` (14 checks); `du -sh ~/ontzip` =
  **3.4 GB** (≤ 4.8 GB cap). No `_pending_` markers remain in README/docs/handoff/leaderboard;
  stale "no BAM support" text only remains in historical SPEC correction item 11 (marked
  superseded by items 17/22/36).

### 5. Docs updated (additive, uncommitted)

- `docs/BENCHMARKS.md`: Wave 2 corpora + FASTQ/BAM/CRAM/POD5 tables, Parquet/VCF add-on section
  (corrected L1/L3/L19 + R4 numbers), Wave 2 codec results (BAMZ, SCM2, native POD5, `--ref`
  FASTQ, FQZ4 v2, neural signal, R5 native VCF + Parquet table mode, R1 joint archive); stale
  "no BAM support" fixed.
- `docs/SPEC.md`: status line (02:05 UTC), §3 corpus table (incl. giab_hg001_happy.vcf.gz,
  happy_200k.pqt0, plasmid_basecalls.fastq, plasmid_subset.ontr) + 3.4 GB disk usage, §4 Wave 2
  baselines + codec results (incl. Parquet/VCF correction, R5 VCF/table, R1), §5 BAMZ + VCF1
  sections + updated codec IDs/magics/CLI, §7 W2-F0/W2-B0/W2-P0/W2-PQ0/W2-V0/W2-C0/W2-R4/W2-VCF/
  W2-PQ1/W2-R1 ledger rows, §8 Wave 2 verification, §9 corrections 16–31; stale "no BAM
  support" fixed.
- `docs/EXPERIMENTS.md`: §1.5 Wave 2 baselines + corrected add-on tables; §9 Wave 2
  experiments/rejected ideas; §10 Wave 2 codec experiments (BAMZ, SCM2, native POD5, `--ref`
  FASTQ, FQZ4 v2, neural, R4 VCF/Parquet, R5 native VCF + Parquet mode, R1 joint archive,
  rejected ideas); stale "no BAM support" fixed.
- `docs/ARCHITECTURE.md`: §10 Wave 2 additions (§10.1 corpora/harness/baselines/tools/add-on;
  §10.2 codec additions: BAMZ, SCM2, native POD5, `--ref` FASTQ, FQZ4 v2, neural, R4, R5 VCF +
  Parquet table mode, R1); §9 status row added.
- `docs/USAGE.md`: Wave 2 corpora/baselines/Parquet/VCF commands + Wave 2 codec CLI examples
  (incl. `--codec vcf`, `ontzip table enc|dec`).
- `README.md`: Wave 2 corpus table, Wave 2 baselines tables (incl. BAMZ), Parquet/VCF summary
  (corrected), Wave 2 codec results table (incl. VCF codec, table mode, R1); stale "no BAM
  support" fixed.
- `tools/leaderboard.md` + `handoffs/bench/leaderboard.md` + `handoffs/bench/results.json` +
  `handoffs/bench/baseline_verification.txt` regenerated with add-on + Wave 2 codec + R5/R1 entries;
  `handoffs/bench/wave2_baselines.md` updated (status complete, pending rows filled, corrected
  Parquet/VCF section, Wave 2 codec results, R5/R1, build provenance).
- **Wave 3 fold (05:55 UTC)**: `docs/BENCHMARKS.md` Wave 3 section (SCM3/pod5 SCM3, FQZ5, R3,
  W3-P1, BAMZ v2, E1) + header/status + BAM paragraph mentioning `bam`/`bam2`; `docs/SPEC.md` §4
  Wave 3 results, §5 BAMZ v1/v2 + CLI + architecture tree, §7 W3-* ledger rows, §8 Wave 3 gates,
  §9 corrections 32–37; `docs/EXPERIMENTS.md` §10.8 folded + §11 Wave 3 experiments; 
  `docs/ARCHITECTURE.md` §10.3 Wave 3 additions; `docs/USAGE.md` Wave 3 codec commands + top
  status/synopsis/options/troubleshooting; `README.md` Wave 3 status, CLI/codecs, Wave 3 results
  table, verification, repository layout; `handoffs/bench/wave2_baselines.md` Wave 3 section;
  `tools/leaderboard.md` + handoff leaderboard/results/verification regenerated with 18
  `wave3-codec` entries via `~/.ontzip-work/e2/add_wave3.py`.

### 6. Disk / cleanup

- `du -sh ~/ontzip` = **3.4 GB** (≤ 4.8 GB cap; includes other threads' new
  experiments). Removed `/tmp/e2test` (1.9 GB), `/tmp/ontzip-tools/{src,include,bin,logs,patches}`
  (1.4 GB), `~/.local/ontzip-tools/{src,include,spring-work}` (479 MB); left
  `/tmp/ontzip-tools/bam` untouched (another thread's scratch). Binaries/wrappers remain in
  `~/.local/ontzip-tools/bin/` (4.1 MB). Results JSONs and build provenance copied to
  `~/.ontzip-work/e2/{results,build-provenance}/`; Wave 3 fold script in `~/.ontzip-work/e2/add_wave3.py`.

## PR

None — no commits, no PRs (per brief; changes left uncommitted in `~/ontzip`).
Modified files: `tools/bench.py`, `tools/bench.sh`, `tools/leaderboard.md`,
`experiments/bench/results.json`, `docs/{BENCHMARKS,SPEC,EXPERIMENTS,ARCHITECTURE,USAGE}.md`,
`README.md`; Wave 3 fold also updated `docs/benchmarks/
{wave2_baselines.md,leaderboard.md,results.json,baseline_verification.txt}` and added
`~/.ontzip-work/e2/add_wave3.py`. No other threads' files touched.

## Needs

Nothing blocking. Follow-ups for the maintainer / later threads:
1. **Track A1 FQZ5 and Track E1 final report** landed and are folded into `docs/BENCHMARKS.md`,
   `docs/SPEC.md`, `docs/EXPERIMENTS.md` §11, `docs/ARCHITECTURE.md` §10.3, `docs/USAGE.md`,
   `README.md`, leaderboard and handoff. E1 is re-running conformance with `bam2` added; refresh
   the E1 handoff/leaderboard when that run lands.
2. **BAMZ bytes in `REFERENCE`**: BAMZ results are in `results.json` as experiment entries
   (`ontz-bamz-ref` / `ontz-bamz-noref`, plus `ontz-bamz-rans-*` and `ontz-bamz2-ref`), not in
   `tools/bench.py` `REFERENCE` (which verifies baseline bytes only); add if the maintainer wants
   `verify` to lock them.
3. **Parquet correction propagated**: pyarrow default zstd level is 1 (not 3); all docs,
   leaderboard, handoff and report now say L1 and include explicit L3 (my 108,567,322 /
   156,880,220 B; R4 tuned 156,851,031 B) and R4's L19 (130,076,336 B).
4. **Wave 3 leaderboard entries**: 18 `wave3-codec` entries added; `--codec bam` current-tree
   rANS sizes (109,754,801 / 48,523,856 / 38,859,980 B) are recorded alongside the historical
   range-coded 107,038,839 / 47,425,190 / 38,859,980 B entries (old containers still decode).

## Cost

$0.00 (no-charge route), 72,542,446 tokens, 355 turns at 00:23 UTC (plus ~1.5 h of follow-up
docs/leaderboard folding after the 01:37 UTC reports, and ~10 min Wave 3 folding at 05:50 UTC).
Wall-clock dominated by two single-thread `zstd --ultra -22 -T1` runs (~23 min each: 16S 1493 s,
plasmid 1399 s) and Parquet zstd L19 writes (FASTQ 176–181 s, BAM 312 s); all other baselines
minutes or seconds.

## Lesson

- SPRING's `-l` long-read mode is not lossless on headers containing an internal `@` (all zymo
  headers have `basecall_model_version_id=...hac@v4.2.0`): it silently corrupts 38,118/200,000
  headers while exiting 0. Always verify specialized baselines by SHA-256, not exit code.
- `samtools mpileup` with BAQ on 224M long-read bases is >10 min; `-B` makes it 9.7 s. `samtools
  1.25 mpileup` no longer emits VCF; a small majority-allele caller on pileup text is enough for
  a bounded VCF baseline.
- Parquet+zstd is a generic columnar container: its L19 size lands between gzip and domain
  codecs (13.5% larger than FQZ4 on FASTQ, 18.4% larger than CRAM v3.1 L9 and 21.5% larger than
  ONTZ BAMZ `--ref` on BAM) and is slow to write (176–312 s), so it is a useful reference point,
  not a competitor. pyarrow's default zstd level is 1, not 3 — always pass `compression_level`
  explicitly when comparing.
- `samtools view -l` is a library filter, not compression level; zstd level 22 requires
  `--ultra`; macOS `mktemp -u` templates must end in `XXXXXX`.
