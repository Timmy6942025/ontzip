# Wave 2 baselines — ONTZ benchmark harness

> **Historical snapshot (2026-12-26/27, Blood v0.0.23).** Retained for provenance. Current
> final-build codec outputs (verified on `2112a80`, unchanged on Wave 5G build `2ed84946…`) and
> the provenance table are in
> [../BENCHMARKS.md#final-build-provenance](../BENCHMARKS.md#final-build-provenance). Wave 2
> baselines (CoLoRd, SPRING, zstd, gzip, BGZF, CRAM v3.1, VBZ, FLAC) are unchanged; SPRING on
> `zymo_gut_200k.fastq.gz` remains a documented FAIL (header corruption).

Generated: 2026-12-26 (UTC) by Track E2.
Machine: macOS arm64 (Apple M4 Pro), 12 cores, 24 GiB RAM, shared with concurrent benchmark runs.
Raw data: `experiments/bench/results.json` (entries with corpora `fastq_zymo`, `fastq_16s`,
`bam_tumor`, `bam_normal`, `bam_demo`, `pod5_plasmid`, `pod5_chrom`); rendered in
`docs/benchmarks/leaderboard.md`.

Status: **complete** — all Wave 2 FASTQ (zymo, 16S), aligned BAM/CRAM (tumor, normal, demo),
and POD5 (plasmid, chrom) baselines measured and verified; Parquet+zstd and VCF add-on baselines
(corrected: pyarrow default zstd = L1) and Wave 2 codec results (BAMZ, SCM2, native POD5, `--ref`
FASTQ, FQZ4 v2, neural signal, R4 VCF/Parquet, R5 native VCF + Parquet table mode, R1 joint
archive) folded in 2026-12-27 02:05 UTC below.

## Scope and methodology

- **FASTQ corpora**:
  - `corpora/wave2/zymo_gut_200k.fastq.gz` — 200,000 records, 317,695,885 bases, 711,760,223 raw
    bytes (284,634,034 gzip bytes), mean read 1,588.5 bp (min 93, max 4,963), qual 34..83 (mean 62.5),
    SHA-256 raw `4fb5bda6856852b4e374a010e70461509ef4538851c3b6bceb1c488453f8a7e2`.
  - `corpora/wave2/bact_16s_barcode05.fastq` — 334,571 records, 512,598,331 bases, 1,039,248,644 raw
    bytes, mean read 1,532.1 bp (min 1, max 66,189), qual 34..83 (mean 64.9), SHA-256 raw
    `d8ea3349fd58143fa0d6f8047847685d837f7418d6124c0d1c16841558aabffd`.
  - No decompressed FASTQ is written to disk: gzip/BGZF/zstd receive raw bytes in memory via stdin;
    SPRING/CoLoRd read the corpus file directly (`-g` for zymo gz; raw path for 16S) and write
    compressed archives to temp files; decoders stream to `/dev/null` (measurement) or a FIFO
    (SHA-256 verification).
- **Aligned BAM corpora** (samtools 1.25 / htslib 1.25):
  - `demo_tumor.bam` 207,601,904 B, 14,990 records (13,525 primary, 701 secondary, 764 supplementary),
    224,493,646 bases, SAM 502,302,551 B SHA-256 `6dfe71de…`; reference `chr20.fna` (65,518,244 B,
    md5 `b18e6c531b0bd70e949a7fc20859cb01`).
  - `demo_normal.bam` 90,012,452 B, 7,642 records (7,154 primary, 43 secondary, 445 supplementary),
    97,084,654 bases, SAM 214,747,664 B SHA-256 `7c707cf8…`; reference `chr20.fna`.
  - `demo.bam` 69,977,139 B, 6,632 records (3,781 primary, 1,910 secondary, 941 supplementary),
    71,428,107 bases, SAM 168,655,732 B SHA-256 `557f9e54…`; reads on chr6/chr20/chrM, reference
    `demo.fasta` (238,627,688 B; chr20 identical to `chr20.fna`, md5 `b18e6c53…`).
  - Round-trip verification: `samtools view` SAM output of the re-encoded BAM/CRAM is hashed
    streaming and compared to the original BAM's SAM SHA-256 and byte length (all PASS).
- **POD5 corpora**:
  - `corpora/wave2/plasmid_556.pod5` 556,222,416 B, 208 reads, 654,130,945 samples,
    1,308,261,890 raw int16 bytes, samples SHA-256 `96a8c579…`.
  - `corpora/chrom_acc_576.pod5` 245,311,232 B, 966 reads, 282,753,070 samples, 565,506,140 raw
    int16 bytes, samples SHA-256 `ddc86c29…`.
  - VBZ = sum of `pod5.vbz_compress_signal` over all reads (in-process pod5-python 0.3.49, numpy);
    FLAC -8 and zstd -22 receive the concatenated raw int16 samples streamed from the `.pod5` in
    memory (no raw file on disk); decoder output is hashed streaming and compared to the samples
    SHA-256.
- **Wall times are inflated by concurrent benchmark load** (loadavg ~8–16 during these runs); CPU time
  (user+sys) and byte counts are the reliable figures; each run records `loadavg_start`/`loadavg_end`
  in `results.json`. RSS is per-child `wait4` `ru_maxrss` (macOS bytes → MiB), max of encoder/decoder
  where shown; VBZ RSS is the Python process peak (includes numpy+pod5 and mmap of the `.pod5`).
- **Versions**: FLAC 1.5.0, zstd CLI 1.6.0, BGZF/htslib/samtools 1.25, Apple gzip 487.40.2,
  CoLoRd 1.2.1 (arm64 source build, commit `25b2860`, binary SHA-256 `fc67c390…`),
  SPRING (arm64 source build, commit `12a71c1`, binary SHA-256 `ff5b6d2e…`; validated: encodes
  `corpora/gm24631_271.fastq.gz` to exactly 85,078,528 B, matching Wave 1).

## Wave 2 FASTQ baselines

### `zymo_gut_200k.fastq.gz` (711,760,223 raw B, 317,695,885 bases, 200,000 records)

| Codec | Threads | Bytes | B/base | bits/base | Ratio | Enc MB/s (wall) | Enc CPU s | Dec MB/s (wall) | Dec CPU s | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **CoLoRd 1.2.1 `-q org -p memory`** | 4 | **183,765,606** | **0.5784** | **4.6275** | **3.87x** | 6.8 | 171.95 | 20.3 | 33.21 | 462.4 MiB | PASS (sha256) |
| SPRING arm64 `-c -l -g` | 1 | 207,489,536 | 0.6531 | 5.2248 | 3.43x | 17.0 | 39.87 | 10.8 | 58.66 | 440.0 MiB | **FAIL (header corruption)** |
| gzip 487.40.2 `-9` | 1 | 273,403,797 | 0.8606 | 6.8847 | 2.60x | 15.1 | 44.18 | 736.2 | 0.94 | 1.4 MiB | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` | 1 | 282,121,447 | 0.8880 | 7.1042 | 2.52x | 13.5 | 51.58 | 805.1 | 0.85 | 7.9 MiB | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` | 1 | 209,193,546 | 0.6585 | 5.2680 | 3.40x | 0.78 | 798.82 | 890.9 | 1.08 | 1.39 GiB | PASS (sha256) |

**SPRING is NOT lossless on `zymo_gut_200k.fastq.gz`** (honest finding, verified twice):
- Compressed archive 207,489,536 B; decode exits 0 but decoded SHA-256 is
  `3f8df98bc73e9556767e2fdb23110b48ece2c83af72d2435ff973ad7a216a197` vs raw
  `4fb5bda6856852b4e374a010e70461509ef4538851c3b6bceb1c488453f8a7e2`; decoded length
  711,755,334 B vs 711,760,223 B (−4,889 B).
- Line-by-line diff: **38,118 of 200,000 header lines differ** (all mod-4 == 0); sequence,
  `+`, and quality lines are byte-identical (0 diffs in mod 1/2/3). All 200,000 zymo headers
  contain an internal `@` in `basecall_model_version_id=dna_r10.4.1_e8.2_400bps_hac@v4.2.0`;
  SPRING's ID compression replaces that `@` with a digit from a previous header token, e.g.
  `hac@v4.2.0` → `hac2v4.2.0` / `hac4v4.2.0` / `hac0v4.2.0` (line 17 first diff at byte 370).
- Root cause is in SPRING's `src/id_compression/src/id_compression.cpp` (`compress_id` /
  `decompress_id`): token positions shift between reads because UUID hex runs tokenize into
  different alpha/digit token counts, and the single-char `@` token is mis-encoded as a match
  against a stale token. `-l` is required (default mode rejects reads > MAX_READ_LEN; zymo max
  read 4,963 bp); the bug is in ID compression, not `-l` (a 20,000-read subset with `-l` also
  fails: 3,859 header diffs; default mode fails to decode).
- Therefore SPRING's 207,489,536 B is recorded as **FAIL** and is not a valid lossless baseline
  on this corpus. The strongest lossless specialized baseline on zymo is **CoLoRd 183,765,606 B**
  (4.6275 bits/base, 3.87x, PASS sha256). 16S headers have no internal `@` (0 of 334,571), so
  SPRING is expected to round-trip there (verified in the 16S table below).
- zstd -22 on zymo is 209,193,546 B (5.2680 bits/base, 3.40x, PASS): 13.8% smaller than gzip -9
  (273,403,797 B), 25.9% smaller than BGZF -l 9 (282,121,447 B), 12.2% larger than CoLoRd
  (183,765,606 B), and 1.8% larger than SPRING's invalid 207,489,536 B. zstd -22 enc CPU 798.82 s
  (0.89 MB/s CPU), dec CPU 1.08 s (660 MB/s CPU), RSS 1.39 GiB.

### `bact_16s_barcode05.fastq` (1,039,248,644 raw B, 512,598,331 bases, 334,571 records)

| Codec | Threads | Bytes | B/base | bits/base | Ratio | Enc MB/s (wall) | Enc CPU s | Dec MB/s (wall) | Dec CPU s | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **CoLoRd 1.2.1 `-q org -p memory`** | 4 | **310,677,652** | **0.6061** | **4.8487** | **3.35x** | 20.8 | 175.05 | 39.5 | 32.48 | 1.92 GiB (enc) / 483.2 MiB (dec) | PASS (sha256) |
| SPRING arm64 `-c -l` | 1 | 348,765,696 | 0.6804 | 5.4431 | 2.98x | 17.2 | 60.23 | 12.9 | 80.18 | 720.3 MiB | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` | 1 | 492,040,937 | 0.9599 | 7.6792 | 2.11x | 12.5 | 79.95 | 680.8 | 1.47 | 7.6 MiB | PASS (sha256) |
| gzip 487.40.2 `-9` | 1 | 503,139,806 | 0.9816 | 7.8524 | 2.07x | 7.2 | 140.05 | 361.5 | 2.41 | 1.4 MiB | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` | 1 | 357,919,190 | 0.6982 | 5.5860 | 2.90x | 0.70 | 1364.84 | 836.4 | 1.43 | 1.51 GiB | PASS (sha256) |

- SPRING round-trips on 16S (PASS sha256; 16S headers have no internal `@`), confirming the zymo
  failure is specific to headers with internal `@`. CoLoRd is the strongest lossless baseline on
  16S: 310,677,652 B = 4.8487 bits/base = 3.35x, 10.9% smaller than SPRING (348,765,696 B) and
  36.9% smaller than BGZF (492,040,937 B). CoLoRd encoder RSS is 1.92 GiB on 16S (extreme
  coverage; decoder 483.2 MiB). BGZF -l 9 is 2.2% smaller than gzip -9 on 16S (492.0 vs 503.1 MB).

## Wave 2 aligned BAM / CRAM v3.1 baselines (samtools 1.25)

All rows PASS SHA-256 round-trip (decoded SAM SHA-256 == original SAM SHA-256, byte-exact length).
`samtools view -@ 0` = single-threaded (the harness passes `-@ (threads-1)`). CRAM files are
CRAM v3.1 (magic `CRAM\x03\x01`). `bam-orig` is the as-distributed BGZF BAM (no re-encode; verified
by hashing `samtools view <bam>`).

### `demo_tumor.bam` (chr20, 14,990 records, 224,493,646 bases, ref `chr20.fna`)

| Codec | Bytes | Ratio vs orig | bits/base | Enc MB/s | Dec MB/s | Enc CPU s | Dec CPU s | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **CRAM v3.1 level 9** | **109,816,467** | **1.89x** | **3.913** | 34.3 | 144.2 | 5.79 | 1.02 | 404.9 MiB | PASS (sha256) |
| CRAM v3.1 default | 110,211,169 | 1.88x | 3.927 | 71.3 | 174.7 | 2.79 | 0.94 | 406.4 MiB | PASS (sha256) |
| BGZF level 9 (`-O bam,level=9`) | 197,811,852 | 1.05x | 7.049 | 11.0 | 194.9 | 18.48 | 0.87 | 8.5 MiB | PASS (sha256) |
| BGZF default (`samtools view -b`) | 207,540,478 | 1.00x | 7.396 | 43.6 | 196.9 | 4.65 | 0.86 | 8.6 MiB | PASS (sha256) |
| Original BAM (as distributed) | 207,601,904 | 1.00x | 7.398 | — | — | — | — | — | PASS (sha256) |

### `demo_normal.bam` (chr20, 7,642 records, 97,084,654 bases, ref `chr20.fna`)

| Codec | Bytes | Ratio vs orig | bits/base | Enc MB/s | Dec MB/s | Enc CPU s | Dec CPU s | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **CRAM v3.1 level 9** | **48,047,252** | **1.87x** | **3.959** | 41.2 | 186.9 | 2.17 | 0.38 | 266.3 MiB | PASS (sha256) |
| CRAM v3.1 default | 48,205,626 | 1.87x | 3.972 | 80.8 | 179.7 | 1.08 | 0.40 | 262.4 MiB | PASS (sha256) |
| BGZF level 9 | 85,915,615 | 1.05x | 7.080 | 11.5 | 196.3 | 7.74 | 0.37 | 9.4 MiB | PASS (sha256) |
| BGZF default | 90,013,463 | 1.00x | 7.417 | 44.5 | 176.6 | 1.99 | 0.42 | 10.0 MiB | PASS (sha256) |
| Original BAM (as distributed) | 90,012,452 | 1.00x | 7.417 | — | — | — | — | — | PASS (sha256) |

### `demo.bam` (chr6/chr20/chrM, 6,632 records, 71,428,107 bases, ref `demo.fasta`)

| Codec | Bytes | Ratio vs orig | bits/base | Enc MB/s | Dec MB/s | Enc CPU s | Dec CPU s | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **CRAM v3.1 level 9** | **53,724,957** | **1.30x** | **6.017** | 30.8 | 144.7 | 2.25 | 0.42 | 389.9 MiB | PASS (sha256) |
| CRAM v3.1 default | 53,936,768 | 1.30x | 6.041 | 57.8 | 141.4 | 1.17 | 0.42 | 381.2 MiB | PASS (sha256) |
| BGZF level 9 | 66,487,515 | 1.05x | 7.447 | 10.9 | 139.7 | 6.31 | 0.38 | 10.4 MiB | PASS (sha256) |
| BGZF default | 69,978,547 | 1.00x | 7.838 | 46.6 | 185.9 | 1.48 | 0.31 | 10.6 MiB | PASS (sha256) |
| Original BAM (as distributed) | 69,977,139 | 1.00x | 7.837 | — | — | — | — | — | PASS (sha256) |

Exact commands (harness `tools/bench.sh baselines --only bam`):

```bash
# BGZF default (level 6)
samtools view -b -@ 0 -o out.bam in.bam
samtools view out.bam | sha256sum
# BGZF level 9
samtools view -b -O bam,level=9 -@ 0 -o out.bam in.bam
# CRAM v3.1 default
samtools view -C -T chr20.fna -O cram,version=3.1 -@ 0 -o out.cram demo_tumor.bam
samtools view -T chr20.fna out.cram | sha256sum
# CRAM v3.1 level 9
samtools view -C -T chr20.fna -O cram,version=3.1,level=9 -@ 0 -o out.cram demo_tumor.bam
# demo.bam uses -T demo.fasta (chr6/chr20/chrM)
```

Notes:
- CRAM v3.1 is the strongest aligned-read baseline: 46.9% smaller than the distributed BAM on
  `demo_tumor.bam` (110,211,169 vs 207,601,904 B; level 9 109,816,467 B = 47.1% smaller), 46.4% on
  `demo_normal.bam` (48,205,626 vs 90,012,452 B; level 9 48,047,252 B = 46.6% smaller), and 22.9% on
  `demo.bam` (53,936,768 vs 69,977,139 B; level 9 53,724,957 B = 23.2% smaller). `demo.bam` has
  1,910 secondary + 941 supplementary records and chr6/chrM reads, so its CRAM ratio is lower.
- BGZF level 9 saves only 4.7–5.0% vs the distributed BAM; default `samtools view -b` is within
  ±0.01% of the distributed size (it re-encodes at level 6; `demo_normal.bam` is 1,011 B larger).
- `samtools view -l 9` is a library filter, not compression level; use `-O bam,level=9` /
  `-O cram,version=3.1,level=9`.
- CRAM encoder RSS is ~262–406 MiB (reference + slice buffers); decoder RSS is small (not shown
  separately; peak column is max of enc/dec). BGZF RSS ~8.5–10.6 MiB.

## Wave 2 POD5 signal baselines

All rows PASS SHA-256 round-trip (decoded raw int16 samples SHA-256 == samples SHA-256, byte-exact
length). VBZ = sum over reads of `pod5.vbz_compress_signal`; FLAC/zstd receive concatenated raw
int16 samples streamed from the `.pod5` (no raw file on disk).

### `plasmid_556.pod5` (208 reads, 654,130,945 samples, 1,308,261,890 raw int16 bytes)

| Codec | Bytes | B/sample | bits/sample | Ratio vs raw | Enc MB/s (wall) | Dec MB/s (wall) | Enc CPU s | Dec CPU s | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **FLAC 1.5.0 `-8`** | **553,602,435** | **0.8463** | **6.7705** | **2.36x** | 90.4 | 272.1 | 12.14 | 4.38 | 2.66 MiB | PASS (sha256) |
| POD5 VBZ (sum) | 553,997,927 | 0.8469 | 6.7754 | 2.36x | 549.3 | 547.4 | 2.34 | 2.36 | 2.81 GiB (Python) | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` | 608,477,607 | 0.9302 | 7.4417 | 2.15x | 0.94 | 484.2 | 1275.34 | 2.01 | 2.00 GiB | PASS (sha256) |

### `chrom_acc_576.pod5` (966 reads, 282,753,070 samples, 565,506,140 raw int16 bytes)

| Codec | Bytes | B/sample | bits/sample | Ratio vs raw | Enc MB/s (wall) | Dec MB/s (wall) | Enc CPU s | Dec CPU s | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **FLAC 1.5.0 `-8`** | **242,558,776** | **0.8578** | **6.8628** | **2.33x** | 77.3 | 272.8 | 6.28 | 1.62 | 2.61 MiB | PASS (sha256) |
| POD5 VBZ (sum) | 244,780,185 | 0.8657 | 6.9256 | 2.31x | 492.2 | 521.1 | 1.13 | 1.07 | 1.00 GiB (Python) | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` | 288,690,528 | 1.0211 | 8.1680 | 1.96x | 0.68 | 617.4 | 716.59 | 1.17 | 1.30 GiB | PASS (sha256) |

Exact commands (harness `tools/bench.sh baselines --only pod5`):

```bash
# VBZ: pod5.vbz_compress_signal per read, sum (in-process pod5-python)
# FLAC -8 on raw int16 streamed from .pod5
flac -8 --force-raw-format --endian=little --sign=signed --channels=1 --bps=16 --sample-rate=5000 -c -
flac -d --force-raw-format --endian=little --sign=signed -c -
# zstd -22 on raw int16 streamed from .pod5
zstd --ultra -22 -T1 -c -
zstd -d -c -
```

Notes:
- `chrom_acc_576.pod5` VBZ sum 244,780,185 B matches the Wave 1 SPEC number exactly (0.8657 B/sample,
  6.9256 bits/sample); the POD5 file itself is 245,311,232 B (0.8676 B/sample).
- FLAC -8 is 0.91% smaller than VBZ on `chrom_acc_576` (242,558,776 vs 244,780,185 B) and 0.07%
  smaller on `plasmid_556` (553,602,435 vs 553,997,927 B). `plasmid_556.pod5` is 556,222,416 B on
  disk (VBZ sum is 0.40% smaller than the file).
- VBZ RSS is the Python process peak (includes numpy+pod5 and mmap of the `.pod5`): 2.81 GiB for
  `plasmid_556.pod5`, 1.00 GiB for `chrom_acc_576.pod5` (each measured in its own harness
  invocation); FLAC/zstd RSS is the native child process (2.6 MiB for FLAC).
- zstd -22 on `chrom_acc_576` raw int16 is 288,690,528 B (1.0211 B/sample, 8.1680 bits/sample,
  1.96x, PASS): 19.0% larger than FLAC -8 (242,558,776 B) and 17.9% larger than VBZ
  (244,780,185 B); enc CPU 716.59 s (0.79 MB/s CPU), dec CPU 1.17 s (483 MB/s CPU), RSS 1.30 GiB.
  This matches the Wave 1 signal_raw ordering (zstd -22 71,042,005 B vs FLAC 59,259,707 B).

## Parquet and VCF add-on baselines (maintainer add-on, 2026-12-27 00:20 UTC; corrected 01:45 UTC)

Requested after the core matrix: how ONTZ compares against Parquet+zstd and VCF. Scripts:
`experiments/vcf-parquet/scripts/parquet_vcf.py`, `parquet_l3.py` (pyarrow 22.0.0 in `~/.local/ontzip-venv`;
samtools 1.25). R4 independent comparison: `docs/reports/track-r4-vcf-parquet.md`.
**Correction: pyarrow's default zstd level is 1, not 3** (verified: default == explicit level 1
on both tables; explicit L3 is smaller).

### Parquet+zstd (pyarrow 22.0.0) — generic columnar container, not a domain codec

Parquet stores columns with dictionary/RLE/delta encodings + zstd; it has no read/quality/signal
model. Round-trip verified by reconstructing the exact FASTQ/SAM bytes from the Parquet table and
comparing SHA-256 (`match: true` for both default variants).

**FASTQ `corpora/gm24631_271.fastq.gz`** (3,886 records, 123,012,560 bases, 246,637,171 raw B;
columns `name`, `seq`, `qual`; one row group, default page size):

| Encoding | Bytes | bits/base | Ratio vs raw | Write s | Notes |
|---|---:|---:|---:|---:|---|
| Parquet zstd default (level 1) | 114,635,137 | 7.4552 | 2.15x | 0.41–0.76 | dictionary on (default) |
| Parquet zstd explicit level 3 | 108,567,322 | 7.0606 | 2.27x | 1.10 | dictionary on |
| Parquet zstd level 19 | 94,730,482 | 6.1607 | 2.60x | 176–181 | dictionary on |
| Parquet zstd level 19, no dict on seq/qual | 94,844,119 | 6.1681 | 2.60x | 177–182 | dictionary on `name` only |
| Parquet zstd default (L1), no dict on seq/qual | 114,638,640 | 7.4554 | 2.15x | 2.1–2.6 | dictionary on `name` only |

Comparison on the exact same rows (ONTZ Wave 1 numbers from `experiments/bench/results.json`):

| Codec | Bytes | bits/base | vs Parquet zstd L19 | vs Parquet zstd default L1 |
|---|---:|---:|---:|---:|
| **ONTZ FQZ4 (cm) single-block** | **81,940,062** | **5.3289** | **−13.5%** | **−28.5%** |
| ONTZ FQZ3 single-block | 84,083,787 | 5.468 | −11.2% | −26.7% |
| ONTZ FQZ1 default 8M | 87,700,166 | 5.703 | −7.4% | −23.5% |
| Parquet zstd level 19 | 94,730,482 | 6.1607 | — | −17.4% |
| custom columnar-zstd-19 (Wave 1 experiment) | 94,117,881 | 6.122 | −0.65% | −17.9% |
| raw zstd -22 | 96,890,094 | 6.301 | +2.3% | −15.5% |
| Parquet zstd explicit L3 | 108,567,322 | 7.0606 | +14.6% | −5.3% |
| gzip -9 | 111,431,629 | 7.247 | +17.6% | −2.8% |
| Parquet zstd default (L1) | 114,635,137 | 7.4552 | +21.0% | — |

Peak RSS 851.7 MiB (Python + pyarrow + in-memory table). Parquet zstd L19 is 2.2% smaller than
raw zstd -22 but 0.65% larger than the Wave 1 custom columnar experiment, and 13.5% larger than
ONTZ FQZ4; Parquet default L1 is 2.9% larger than gzip -9. R4 on the 100 MB subset (1,506 reads,
49,856,930 bases): Parquet L3 tuned 43,949,754 B (7.052 b/base), L9 41,278,289 B, L19 38,777,876
B (6.222 b/base, 42.05 s), L19 4 MB pages 38,564,645 B, snappy 67,654,759 B; gzip -9 45,032,944
B; bgzip -l 9 41,017,822 B; zstd -19 40,008,721 B; zstd -22 39,455,719 B; ONTZ FQZ4 64M
34,759,096 B (5.577 b/base, 3.94 s) is 10.4% smaller and 10.7x faster to write; ONTZ FQZ1
35,518,405 B (5.699 b/base, 0.33 s) is 8.4% smaller and 127x faster.

**Aligned BAM `corpora/wave2/demo_tumor.bam`** (14,990 records, 224,493,646 bases, SAM
502,302,551 B, BAM 207,601,904 B; columns `qname, flag, rname, pos, mapq, cigar, rnext, pnext,
tlen, seq, qual, aux`; one row group):

| Encoding | Bytes | bits/base | Ratio vs BAM | Write s | Notes |
|---|---:|---:|---:|---:|---|
| Parquet zstd default (level 1) | 176,376,081 | 6.2853 | 1.177x | 0.77–2.29 | dictionary on (default) |
| Parquet zstd explicit level 3 | 156,880,220 | 5.5905 | 1.324x | 1.63 | dictionary on |
| Parquet zstd level 19 | 130,075,867 | 4.6354 | 1.596x | 311.98 | dictionary on |
| Parquet zstd default (L1), no dict on long cols | 176,340,029 | 6.2840 | 1.177x | 2.98 | dictionary on qname/rname/cigar/rnext/aux |

Comparison on the exact same rows:

| Codec | Bytes | bits/base | vs Parquet zstd L19 | vs Parquet zstd default L1 |
|---|---:|---:|---:|---:|
| **ONTZ BAMZ `--ref chr20.fna`** | **107,038,839** | **3.8144** | **−17.7%** | **−39.3%** |
| CRAM v3.1 level 9 (`chr20.fna`) | 109,816,467 | 3.913 | −15.6% | −37.7% |
| CRAM v3.1 (`chr20.fna`) | 110,211,169 | 3.927 | −15.3% | −37.5% |
| ONTZ BAMZ no-ref | 114,758,168 | 4.0895 | −11.8% | −34.9% |
| Parquet zstd level 19 | 130,075,867 | 4.6354 | — | −26.2% |
| Parquet zstd explicit L3 | 156,880,220 | 5.5905 | +20.6% | −11.0% |
| BGZF level 9 (`samtools view -O bam,level=9`) | 197,811,852 | 7.049 | +52.1% | +12.2% |
| original BAM | 207,601,904 | 7.398 | +59.6% | +17.7% |
| Parquet zstd default (L1) | 176,376,081 | 6.2853 | +35.6% | — |

Peak RSS 982.6 MiB. Parquet zstd L19 is 37.3% smaller than the original BAM and 34.2% smaller
than BGZF level 9, but 18.4% larger than CRAM v3.1 level 9 and 21.5% larger than ONTZ BAMZ
`--ref` (107,038,839 B; 13.3% larger than BAMZ no-ref 114,758,168 B). R4 tuned writer: L3
156,851,031 B (5.5895 b/base, 2.42 s), L9 157,763,144 B (non-monotonic: larger than L3), snappy
318,240,290 B, split meta 13,069,065 B + seq+qual 117,007,619 B = 130,076,684 B; L19 130,076,336
B (469 B from our writer). Per-column L19: seq 7,440,569 B (0.265 b/base, overlapping-read
artifact), qual 109,554,455 B (3.904 b/base, 84% of file), aux 10,354,930 B, cigar 2,384,067 B.

### VCF — lossy variant summary, not a lossless raw-read/signal format

No VCF corpus was available locally and `bcftools` is not installed; samtools 1.25 `mpileup` no
longer emits VCF (removed upstream). Generated a real VCF 4.2 from `demo_tumor.bam` +
`chr20.fna` with a small majority-allele caller on `samtools mpileup -B -f chr20.fna -Q 13 -q 0
demo_tumor.bam` (BAQ disabled: with BAQ the 224M-base pileup exceeded 10 min; `-B` took 9.7 s,
53.2 MiB RSS). Caller: depth ≥ 3, alt count ≥ 2, alt fraction ≥ 0.5, alt != ref; records carry
`GT:DP:AD`. This is a lossy variant summary (only positions differing from the reference; no
read sequences, qualities, or raw signal), so it is compared only at its own level:

| Metric | Value |
|---|---:|
| Pileup positions | 3,055,824 |
| Variants called (SNPs) | 3,491 |
| Raw VCF bytes | 221,489 |
| gzip -9 bytes | 28,879 (66.18 bits/variant) |
| BGZF (`bgzip -l 9`) bytes | 26,344 (60.37 bits/variant) |
| Ratio vs original BAM (207,601,904 B) | 0.0127% (7,881x smaller) |
| Ratio vs CRAM v3.1 level 9 (109,816,467 B) | 0.0240% (4,169x smaller) |

VCF.gz is ~4,000–8,000x smaller than the lossless BAM/CRAM containers only because it discards
all read-level information and keeps 3,491 variant sites; it is not a substitute for lossless
raw-read or signal compression. At its own level: 60.37 bits/variant (BGZF) / 66.18 bits/variant
(gzip -9). R4's strict caller (`mpileup -q 20 -Q 13 -d 10000`, min DP 8/alt 3/AF 0.25) got 79
SNVs: 6,545 raw B, bgzip -l 9 1,651 B, gzip -9 1,775 B, zstd -19 1,511 B, Parquet L19 5,365 B,
columnar v2 3,427 B.

R4 real ONT VCF comparison (lossy vs raw reads; compare only at VCF level):

| VCF | Records | Raw B | BGZF | gzip -9 | zstd -19 | Parquet L3 | Parquet L19 | Columnar v2 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Sniffles2 SV (HG002 SUP) | 18,751 | 385,321,231 | 29,193,537 | 23,740,691 | 16,852,949 | 21,322,368 | 18,428,434 | **14,152,349** (6,038 bits/rec, -51.5% vs BGZF) |
| Happy small-variant (HG002 HAC) | 6,064,664 | 1,198,241,194 | 105,660,000 | 95,314,213 | 68,618,554 | 102,066,969 | 82,777,424 | **42,178,484** (55.6 bits/rec, -60.1% vs BGZF) |

## Wave 2 codec results (2026-12-27 00:37–01:37 UTC)

Full reports: `docs/reports/track-c-bam.md` (BAMZ), `experiment.md`
(SCM2), `experiment.md` (native POD5), `experiment.md`
(`--ref` FASTQ), `experiment.md` (FQZ4 v2), `experiment.md`
(neural signal), `experiment.md` (VCF/Parquet).

- **BAMZ (`--codec bam`, optional `--ref`; Track C)**: `--ref` 107,038,839 / 47,425,190 /
  38,859,980 B on demo_tumor / demo_normal / demo (3.8144 / 3.9079 / 4.3525 b/base; -2.88% /
  -1.62% / -27.95% vs CRAM v3.1; -2.53% / -1.29% / -27.67% vs CRAM v3.1 L9; 1.80–1.94x vs BGZF);
  no-ref 114,758,168 / 51,427,738 / 39,407,476 B (4.0895 / 4.2378 / 4.4138 b/base; beats BGZF
  1.75–1.81x; beats CRAM on demo -26.94%). SAM SHA-256 and raw BAM `gzip -dc` SHA-256 match;
  decoded BAM is uncompressed BAM (382,070,490 B tumor), not byte-identical BGZF. Speed/RSS:
  tumor `--ref` enc 4.70 s / 622 MB, dec 3.79 s / 517 MB; no-ref enc 15.25 s / 929 MB, dec 2.22 s
  / 459 MB. Tests 170/170, selftest 9/9, red-team bam group 0 traps.
- **SCM2 (`--codec signal-scm2` / `--signal-mode scm2`; Track D2)**: integrated-signal
  56,055,846 B = 6.490 b/s (-0.028% vs SCM1, -6.31% vs VBZ), dec 217.3 MB/s 1T (3.6x SCM1),
  RSS 415.0 MB; CLI 64M 56,092,001 B = 6.494 b/s (dec 183.6 MB/s streaming, RSS 208.3 MB); bench
  64M 4T 56,092,001 B dec 373.3 MB/s (1T 192.5), 32M 56,171,698 B dec 530.2 MB/s, 8M 56,559,437 B
  dec 469.5 MB/s; plasmid_subset 116,799,932 B = 6.395 b/s.
- **Native `.pod5` (`--codec pod5`, auto-detected; Track D1)**: plasmid_556 556,222,416 →
  514,970,977 B (6.298 b/s; -7.04% vs VBZ 553,997,927, -6.98% vs FLAC -8 553,602,435);
  chrom_acc_576 245,311,232 → 230,234,889 B (6.514 b/s; -5.94% vs VBZ 244,780,185, -5.08% vs
  FLAC -8 242,558,776); byte-identical SHA-256 round-trip; blocks `P5MD`/`P5SG`/`P5FB`.
- **`--ref` FASTQ (FQZR; Track A2)**: demo_tumor 480,143,295 → 117,395,892 B (4.090x, 4.2408
  b/base, seq 0.3905 b/base, enc 119.0 / dec 1311.2 MB/s 4T, RSS 2699.3 MB); demo_normal
  205,247,791 → 51,050,705 B (4.020x, 4.3108 b/base, seq 0.3665); demo 132,838,968 → 40,190,961
  B (3.305x, 5.3093 b/base); gm24631 246,637,171 → 87,195,811 B (2.829x, 5.6706 b/base).
  SHA-256 round-trip verified; 12/12 `tests/fastq_ref_tests.blood`.
- **FQZ4 v2 (static rANS, version byte 2; Track B)**: gm24631 single-block 84,033,924 B = 5.4650
  b/base (-1.23% vs SPRING 85,078,528; +2.55% vs v1 81,940,062; enc 28.2 / dec 99.0 MB/s = 29x
  v1; RSS 650.0 MB); zymo single-block 173,646,091 B = 4.373 b/base (-5.51% vs CoLoRd
  183,765,606; enc 33.7 / dec 93.3 MB/s; RSS 1.92 GB); CLI 32M 1T gm 86,705,712 B (5.639 b/b,
  dec 102.1 MB/s, RSS 243.4 MB), zymo 185,447,570 B (4.670 b/b, dec 92.2 MB/s, RSS 161.0 MB).
- **Neural signal (experiment, `experiments/sig-neural/`; Track R2)**: signal_subset 55,737,508
  B = 6.4532 b/s (-0.595% vs SCM1, -6.84% vs VBZ, -5.94% vs FLAC -8); plasmid trained 520,958,279
  B = 6.3713 b/s (+0.468% vs SCM1 518,532,129 B = 6.3407 b/s). 5.1693 b/s floor is non-causal;
  causal rate ~6.4 b/s; < 5.8 b/s not reached.
- **Track R5 native VCF codec (`--codec vcf`, VCF1/VCFR, CODEC_VCF=6; historical, superseded by VCF2 21,191,237 B and VCF3 21,033,368 B)**: on
  `corpora/wave2/giab_hg001_happy.vcf.gz` (102,304,634 B BGZF; 1,160,380,574 raw; 5,856,769
  records; raw SHA-256 `de5edef1…`): **28,733,704 B** (35 blocks, 39.248 bits/variant, 40.388x
  raw, 3.560x BGZF; -71.9% vs BGZF, -68.2% vs bgzip -l 9 90,302,885, -68.8% vs gzip -9
  92,187,037, -56.8% vs zstd -19 66,491,739, -55.3% vs zstd --ultra -22 64,257,056, -71.0% vs
  Parquet L3 99,167,680, -56.8% vs Parquet L19 66,491,104); 4T enc 2.23 s (520.3 MB/s, 222.4 MB
  RSS) / dec 2.00 s (580.2 MB/s, 153.1 MB); 1T enc 7.05 s (164.6 MB/s) / dec 5.81 s (199.7
  MB/s); bench 4T enc 472.5 / dec 483.5 MB/s, RSS 1,231.9 MB; decode SHA-256 matches raw; E1
  conformance PASS 19/19 edges (28,733,103 B), payload fuzz 1,269/1,269 clean_fail.
- **Track R5 Parquet mode**: generic `.parquet` container = byte-identical STORE wrapper
  (+816…+1,264 B; zstd -19 on the `.parquet` file 0.02–0.34% smaller). Table mode (`ontzip
  table enc|dec`, `tools/parquet_ontz.py`, PQTZ): FASTQ gm24631 table → FQZ4 single-block
  84,034,209 B archive / 84,033,981 B core (5.465 b/base; -11.3% vs Parquet L19 95,928,032
  tuned / 94,730,381 default rg1; -22.6% vs tuned L3 108,640,898), PQTZ 85,824,761 B (-9.4%);
  SAM demo_tumor table → BAMZ no-ref 117,063,668 B archive / 117,063,008 B core (4.090 b/base;
  -10.0% vs Parquet L19 130,076,336), BAMZ `--ref chr20.fna` 109,755,205 B archive /
  109,754,545 B core (3.815 b/base; -15.6% vs Parquet L19; -0.06% vs CRAM v3.1 L9), PQTZ
  no-ref 114,114,912 B (4.067 b/base; -12.3% vs Parquet L19; best reference-free); table
  equality + canonical hash match; E1 table conformance PASS on `happy_200k.pqt0` (46,308,825 B
  → 2,679,370 B, 17.28x, edges 11/11).
- **Track R1 joint run-level archive (experiment, rejected)**: plasmid_556.pod5 + matched
  basecalls `plasmid_basecalls.fastq` (203 records, 15,383,355 B, 7,672,494 bases; 5 UUIDs
  missing; basecalls far shorter than pod5 reads and do not align at base level). Best separate
  sum 518,321,786 B (native pod5 514,970,977 + FQZ4 3,350,809) vs 10% target 466,489,607 B;
  empirical cross-layer gain ≤ 2.53 MB (0.49%; quality conditioned on signal 0.00623 b/base =
  5,976 B total; signal conditioned on bases 0.0094–0.0309 b/sample), joint projection 515.79 MB
  (49.3 MB above target). Basecall baselines on `plasmid_basecalls.fastq`: FQZ4 prototype
  3,350,809 B (3.4938 b/base), SPRING 3,636,224 B (3.7914), FQZ1 16M 3,658,610 B (3.8148), zstd
  -19 4,103,445 B, gzip -9 4,542,395 B; CoLoRd segfault (exit 139, 0-byte output).
- **Folded**: Track A1 FQZ5 and Track E1 final report landed later and are recorded in the Wave 3
  section below and in `experiments/bench/results.json` / `leaderboard.md`.

## Build provenance and arm64 portability patches

Both specialized tools were rebuilt from source on this arm64 host after `/tmp` was cleared on
reboot (2026-12-26 20:51Z). Binaries live in `~/.local/ontzip-tools/bin/` (persistent across
reboots); build trees in `/tmp/ontzip-tools/src/` are removed after measurement.

- **CoLoRd 1.2.1** (commit `25b2860`, `https://github.com/refresh-bio/CoLoRd`), clang 21 + libomp,
  system zlib/bz2, mimalloc submodule `dd73480`:
  - arm64 compatibility headers for `_mm_prefetch` (`mmintrin.h`/`xmmintrin.h` stubs using
    `__builtin_prefetch`, plus `emmintrin.h`/`immintrin.h` wrappers);
  - `libdivide.h` `operator==` fix (`other.div.denom` instead of `other.denom`);
  - KMC `defs.h`: `<ext/algorithm>` → `<algorithm>`, `std::copy_n`;
  - KMC `cpu_info.cpp`: arm64 stub (no x86 `cpuid`);
  - KMC `intr_copy.h`: plain loops/`memcpy` instead of SSE streaming stores;
  - binary SHA-256 `fc67c39032122c014b6241dc13a411b4985d4cb8fb5e1258d9fc2ccb65e9f1b2`
    (identical to the Wave 1 build).
- **SPRING** (commit `12a71c1`, `https://github.com/shubhamchandak94/Spring`), clang 21 + libomp:
  - `CMakeLists.txt`: accept `AppleClang` alongside `Clang`;
  - `cloudflare_zlib/zutil.h`: removed legacy `fdopen` macro that conflicts with modern macOS SDK;
  - configured with `-Dspring_optimize_for_native=OFF -Dspring_optimize_for_portability=OFF` and
    `-DCMAKE_EXE_LINKER_FLAGS="-L$HOME/.homebrew/opt/libomp/lib -lomp -Wl,-rpath,$HOME/.homebrew/opt/libomp/lib"`;
  - binary SHA-256 `ff5b6d2e352204d2648753aa38e632869328f976802205d05e97d456a1206289`;
    validated on Wave 1 `corpora/gm24631_271.fastq.gz`: 85,078,528 B (exact match to Wave 1).
- Wrappers `~/.local/ontzip-tools/bin/spring-dec` and `colord-dec` map `out=/dev/null` for
  measurement and `out=-` to a FIFO → stdout for SHA-256 verification.

## Reproduce

```bash
export PATH="$HOME/.homebrew/bin:$PATH"
cd ~/ontzip
tools/bench.sh baselines --only bam
tools/bench.sh baselines --only pod5 --timeout 7200
tools/bench.sh baselines --only fastq_zymo --timeout 7200
tools/bench.sh baselines --only fastq_16s --timeout 7200
tools/bench.sh leaderboard
tools/bench.sh verify
tools/bench.sh selftest
```

## Caveats

- Wall times and MB/s are wall-clock and were measured under shared-machine load (loadavg ~8–16);
  use CPU times in `results.json` for speed comparisons. Byte counts are deterministic.
- VBZ is computed in-process with pod5-python; its RSS includes Python+numpy+pod5 and the mmap of
  the `.pod5` file (2.81 GiB process peak), not a native codec RSS.
- `demo.bam` needs `demo.fasta` (chr6/chr20/chrM), not `chr20.fna`; `demo_tumor.bam` and
  `demo_normal.bam` are chr20-only and use `chr20.fna`.
- `samtools view -l` is a library filter; compression level is `-O bam,level=9` / `-O cram,level=9`.
- zstd level 22 requires `--ultra`; without it zstd silently clamps to 19.

## Wave 3 results (2026-12-27)

Folded from the Wave 3 track reports (`docs/reports/`); entries are
in `experiments/bench/results.json` (`source: wave3-codec`) and rendered in `leaderboard.md`.
All rows PASS SHA-256 round-trip unless noted.

### SCM3 + native pod5 SCM3 (W3-S1)

| Corpus / mode | Bytes | bits/sample | vs strongest baseline | Enc / Dec | Round-trip |
|---|---:|---:|---|---|---|
| `plasmid_556.pod5` native pod5 SCM3 | **511,722,541** | **6.2583** | -7.63% vs VBZ 553,997,927, -7.56% vs FLAC -8 553,602,435, -0.63% vs SEDG 8M 514,970,977 | 4T 18.86 s / 4T 4.54 s (1T 10.80 s); RSS 925 / 329 / 248 MB | PASS (byte-identical SHA-256) |
| `plasmid_556` SCM3 ONTR FIFO 8M (same signal, no container) | 511,419,166 | 6.2546 | -0.15% vs SCM1 512,171,048, -0.10% vs SCM2 8M 511,935,331, -3.44% vs SFSH 529,660,416, -2.67% vs SDW1 525,466,591, -0.54% vs SCM2 64M 514,184,105 | — | PASS |
| `chrom_acc_576.pod5` native pod5 SCM3 8M (default) | **230,175,242** | **6.5124** | -5.97% vs VBZ 244,780,185, -5.11% vs FLAC -8 242,558,776, -0.03% vs SEDG 8M 230,234,889, -0.66% vs SCM2 8M 231,705,910 | 4T 12.10 s / 1T 4.98 s; RSS 378 / 31 MB | PASS (byte-identical SHA-256) |
| `chrom_acc_576.pod5` native pod5 SCM3 64M | 229,329,414 | 6.4885 | -6.31% vs VBZ, -5.45% vs FLAC -8, -0.39% vs SEDG 8M, -0.02% vs SCM2 64M 229,380,292 | 1T 32.13 s / 1T 5.22 s; RSS 526 / 182 MB | PASS (byte-identical SHA-256) |
| `signal_subset.ontr` SCM3 64M (2 blocks, mode 0) | 56,092,001 | 6.4942 | -0.32% vs SEDG 8M 56,273,581, -6.25% vs VBZ 59,830,803, -5.35% vs FLAC -8 59,259,707; identical size to SCM2 64M | dec 1T 185 MB/s | PASS (SHA-256) |
| `signal_subset.ontr` SCM3 8M (16 blocks) | 56,307,718 | 6.5192 | — | dec 1T 166 MB/s | PASS (SHA-256) |

- Targets: `< 55 MB` / `6.35 b/s` on signal_subset **not met** (56.09 MB, 1.09 MB above);
  `> 300 MB/s` 1T decode **not met** (185 MB/s 64M, 166 MB/s 8M). MLX 256×256 MLP val 6.4183 b/s
  vs SCM2 static table 6.4791 (-0.94%, -0.061 b/s) — far from 6.35 and ~1000x too slow; not
  integrated. MDN K=8 diverged (val NLL 6.99–7.95). Rejected: parametric residual models
  (Laplace 6.63269, Gaussian 6.60003, GenGauss 6.59210, TwoSideLaplace 6.59005 vs empirical
  6.47708), Kalman predictor grid (6.48426 vs 6.48213), per-read predictor coordinate descent
  (6.48213 → 6.48113, -0.001 b/s), context refinements (valCE -0.004 b/s, overfit), tuned table
  estimates v2 (plasmid +9 KB worse, chrom -19/-55 KB better; reverted to v1).
- Caveats: pod5 container semantics changed without bumping `P5_VERSION` (ONTR records now
  per-read, fallback rows omitted from the signal stream; old containers with fallback rows fail
  cleanly, old containers without fallback rows still decode). `--codec signal-scm3` on ONTR
  defaults to 8M blocks; signal_subset is better at 64M; chrom pod5 is better at 64M.
  `--codec auto` on pod5 uses FAST (525,714,496 B) rather than MAX/SCM3 (511,722,541 B).

### FQZ5 (A1)

| Corpus | Raw | gzip -9 | zstd -19 | zstd -22 | SPRING | CoLoRd | FQZ3 | **FQZ5** |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `bact_16s_barcode05.fastq` | 1,039,248,644 | 503,139,831 | 401,314,967 | 357,919,194 | 348,765,696 | 310,677,572 | 351,038,892 | **304,824,907** (4.757 b/b, 3.409x) |
| `zymo_gut_200k.fastq.gz` | 711,760,223 | 273,403,797 | 214,795,549 | 209,193,546 | 207,489,536 (FAIL header) | 183,765,527 | 186,081,966 | **168,120,059** (4.234 b/b, 4.234x) |

- 16S: -1.88% vs CoLoRd, -12.60% vs SPRING, -13.16% vs FQZ3, -24.04% vs zstd -19, -39.42% vs
  gzip -9; enc 268.97 s (3.86 MB/s raw, RSS 1.43 GB), dec 262.61 s (3.96 MB/s, RSS 1.14 GB);
  SHA-256 match. Zymo: -8.51% vs CoLoRd, -18.97% vs SPRING, -9.65% vs FQZ3, -21.73% vs zstd -19,
  -38.51% vs gzip -9; enc 149.99 s (4.75 MB/s raw, RSS 1.16 GB), dec 131.66 s (5.41 MB/s, RSS
  1.08 GB); SHA-256 match. 64 MiB slices: 16S 20,037,634 vs CoLoRd 21,609,325 (-7.3%); Zymo
  15,958,446 vs CoLoRd 17,372,882 (-8.1%).
- Honest gap: 15–35% below-CoLoRd target **not reached** on full corpora; quality is the floor
  (~251 MB of the 305 MB 16S output, ~3.9 bits/qual; DNA ~50 MB; CoLoRd 64M breakdown DNA 4.02
  MB / qual 17.11 MB / hdr 0.47 MB). A1 final binary 3,287,779 B sha256 `79dc1abd…`; blood test
  180/180, selftest 10/10 (current tree rebuilt by W3-B1 to 3,287,779 B sha256 `76d9c192…`).

### R3 learned FASTQ quality model (experiment, not integrated)

- `gm24631_271.fastq.gz` (3,886 reads, 123,012,560 bases, 246,637,171 raw B; SHA-256
  `417e1b94…`): **77,826,106 B** vs FQZ4 81,940,062 (-5.021%, 16,953 B below the exact 5%
  threshold 77,843,059; below 78 MB target; -8.5% vs SPRING 85,078,528). hdr 95,263 B; seq
  25,872,482 B (1.6826 b/b); qual 51,465,767 B (3.3470 b/q vs 3.6401; -4,506,512 B / -8.05%);
  model 392,560 B (xz -9e of 467,440 B); container 34 B.
- Model `m_seq3_h320c`: embedding MLP over 87 causal features, hidden 320, 2 layers, 30k + 10k
  + 10k fine-tune steps, int8 quantized; held-out (read_id % 5 == 0, 500k positions) 3.3443 b/q
  float32, 3.3452 quantized. Quality coder: 89-symbol softmax → exp table → 65536-total
  frequency range coder (QTOT=65536). Sequence FQZ4 SMix port bit-exact 25,872,482 B; header
  FQZ4 header coder port bit-exact 95,263 B. Speed 1T: encode 619.04 s (597.76 s user) = 0.40
  MB/s, decode 651.39 s = 0.38 MB/s; peak RSS 693,731,328 B enc / 496,795,648 B dec (h256 ~25%
  faster: enc 494 s, dec 479 s). MLX/Metal training ~15 min. Earlier variants: `m_seq3_big`
  (h256, 20k steps, QTOT=4096) 78,302,577 B (-4.44%); `m_seq3_h320` (30k steps) 77,854,286 B
  (-4.986%, 11,227 B above the 5% threshold).

### W3-P1 performance/SIMD push

- **BAMZ v1 rANS** (`--codec bam`; `METHOD_RANS = 3` for QUAL/SEQ; old range decode kept):
  `demo_tumor --ref` **109,754,801 B** (3.9112 b/base) vs old range 107,038,839 B (3.8144) =
  +2.54%; `demo_normal --ref` 48,523,856 vs 47,425,190 (+2.32%); no-ref 52,358,745 vs 51,427,738
  (+1.81%); SHA-256 identical on all. Speed (demo_tumor, 382,070,490 B raw, 224,492,945 bases,
  14,990 records, 12 blocks, `--ref chr20.fna`): dec 1T 1.68 s user / 1.72 s real = 227 / 222
  MB/s (old bench 22.0 MB/s ≈ 10x); dec 4T 0.67 s real = 570 MB/s; enc 1T 7.36 s user / 7.43 s
  real = 51.9 / 51.4 MB/s; enc 4T 2.55 s real = 149.8 MB/s. Peak RSS enc 1T 451 MB, enc 4T 792
  MB, dec 1T 313 MB, dec 4T 841 MB.
- **SCM2 v6 kernel**: bitstream unchanged; 64M (2 blocks, 56,092,001 B = 6.4942 b/s) dec 1T
  0.66 s user / 0.68 s real = 209 / 203 MB/s vs old 0.74/0.77 s = 187/180 MB/s (+12% user); dec
  4T 203 MB/s; enc 1T 5.41 s user = 25.5 MB/s; RSS enc 142 MB, dec 208 MB. 8M (16 blocks,
  56,559,437 B = 6.5483 b/s) dec 1T 0.91/0.92 s = 152/150 MB/s; dec 4T 0.36 s = 384 MB/s; enc
  1T 25.0 MB/s, enc 4T 48.0 MB/s (2.88 s); RSS enc 33/77 MB, dec 41/87 MB. SHA-256 raw =
  decoded `b647f6ca…` for both block sizes. Gap: ~658 instructions per 4 samples; 300 MB/s
  needs a structural rewrite (rejected micro-tweaks listed in EXPERIMENTS.md §11.4).
- **FQZ4 v2 seq decode**: 1T 110.6 MB/s user / 109.6 real on gm24631 32M (86,705,711 B),
  133.8/132.8 MB/s on zymo 32M (185,447,162 B); target >150 MB/s 1T **not met**.

### BAMZ v2 (`--codec bam2`, codec id 7; W3-B1)

| Corpus | Raw BAM | Bases | **ONTZ bam2** (root CLI container) | bits/base | QUAL bytes | bits/q | vs CRAM v3.1 | vs CRAM -9 | vs v1 range | vs BGZF |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `demo_tumor.bam` (chr20.fna) | 382,070,490 | 224,492,945 | **96,243,396** (C CLI 96,242,720) | 3.4297 | 85,798,977 | 3.0575 | **-12.67%** | -12.36% | -10.09% | 2.157x |
| `demo_normal.bam` (chr20.fna) | 163,501,549 | 97,084,611 | **43,297,186** (C CLI 43,297,627) | 3.5678 | 38,761,973 | 3.1941 | **-10.18%** | -9.89% | -8.70% | 2.079x |
| `demo.bam` (demo.fasta) | 128,498,002 | 71,426,197 | **35,435,672** (C CLI 35,433,912) | 3.9687 | 30,729,032 | 3.4418 | **-34.30%** | -34.05% | -8.82% | 1.975x |

- Targets: tumor <99 MB, normal <44 MB, demo <36 MB — all pass. SHA-256 round-trip (raw BAM,
  `gzip -dc` vs decoded, both C CLI and root CLI): tumor `a1258890…`, normal `656f95f8…`, demo
  `cdb6ed56…`.
- Model `m_s1p8s2`: 111-feature MLP, hidden 256×2 (533,931 params), int8-quantized to 564,912 B
  (`model_final.bamq`, embedded as `src/ffi/bamz2_model.h`). Trained 30k steps on
  stride-1/pstride-8 features from all records (tumor 28.07M + normal 12.14M + demo 8.93M =
  49.1M positions). Held-out test bits/q (records i%5==0): tumor 3.0554, normal 3.1858, demo
  3.3625; quantized vs float loss 0.0011 b/q.
- What changed: strand-aware `flagb` feature (biggest QUAL win, -0.048 to -0.057 b/q); soft-clip
  literal stream moved to 4-bit-packed zstd -19 inside SEQ (demo SEQ 3.17 MB → 1.42 MB); MM/ML
  fixes (explicit `nparts`, raw MM part counting, growable `prev_mm_deltas`, ML split modes
  ml1/mlx/ml2/mlraw); 32-context match flags (SEQ -2.0% on normal); 14-bit QUAL frequencies;
  bitlen-tree CIGAR escapes (tumor CIGAR 2.62 MB → 1.88 MB); model trained on all records.
- Speed/RSS (`/usr/bin/time -l`): C CLI enc 4T / dec 1T / root CLI enc 4T / dec 4T / RSS enc /
  dec: tumor 280.26 s (1.36 MB/s) / 1002.51 s (0.38 MB/s) / 278.58 s (1.37 MB/s) / 273.04 s
  (1.40 MB/s) / 574 / 618 MB; normal 175.27 s (0.93) / 450.10 s (0.36) / 167.94 s (0.97) /
  172.89 s (0.95) / 408 / 571 MB; demo 102.37 s (1.26) / 331.59 s (0.39) / 93.42 s (1.38) /
  92.62 s (1.39) / 1,027 / 846 MB. Decode is compute-bound on the 256×2 MLP (~117k int8
  MACs/base, NEON `vdotq_s32`): ~0.35–0.40 MB/s 1T, ~1.0–1.4 MB/s 4T; cannot meet 150–200 MB/s
  1T fast-decode target. v1 rANS remains fast path (222 MB/s 1T, 109.75 MB tumor); `bam2` is
  max-compression (96.24 MB tumor, -12.31% vs v1 rANS). Model embedded (565 KB).
- Rejected: pstride=20 stride=1 model (3.1339/3.2302/3.4089 vs 3.1298/3.2260/3.4064); h512
  (3.1957 vs 3.2022 overall, -0.0065 b/q, not worth 4x decode cost); h128 3.2322, h192 3.2195;
  demo-only model 3.4674 vs 3.4064 (overfit); ML adaptive context model simulation 1,328,423 B
  vs zstd 1,367,871 B (-39 KB, 2.9%) not worth complexity; xz -9 vs zstd -19 on ML streams only
  4 KB better; SA-based soft-clip prediction (12% covered, 28.7% match); higher-order literal
  context (1.94→1.91 b/base); QUAL frequency quantization loss 0.0036 b/q at total 16384, float
  vs quantized 0.0011 b/q.
- Root gates: blood check ok; blood lint 0 findings; blood test 180/180; blood build ok; selftest
  10/10. Experiment package test 1/1, build ok, roundtrip ok `raw=355830 comp=99063 blocks=1`.
  Shared test updates: invalid-codec assertions changed from 7 to 8 (codec 7 now valid).

### E1 conformance/red-team final

- **97 entries across 48 experiments and 15 corpora, all PASS, 0 failures, 0 crashes/leaks, 100%
  SHA-256 bit-exact** (final run 2026-12-27T07:27:49Z, `build/ontzip` sha256 `a3fb584c…`; the run
  spans builds `03a1caf3…` 45 entries, `76d9c192…` 46 entries and `a3fb584c…` 6 bam2 rows; the
  leaderboard header lists the shas and per-entry `build_sha256` attributes every row).
- Red team (`run_redteam.py --group all`, with bam2 cases added): **1059 ok, 305 clean_fail, 69
  accepted_invalid, 0 trap, 0 crash, 0 timeout, 0 silent_corruption, 0 wrong_roundtrip** (signal
  224/30/8 incl. `signal-scm2`; fastq 249/14/20 incl. `fastq-cons`; pod5 52/13/3; bam 164/59/9
  (bam v1 97/32/2 + bam2 67/27/7); vcf 104/2/4; ref 97/28/3; container 16/134/22; raw 147 ok;
  cli 6 ok / 25 clean_fail).
- Fuzzers: **21,885 mutations on the final build, 0 serious findings** (`fuzz_pod5.py --quick`
  1,221 file + 1,057 payload; `fuzz_bam.py --quick` 2,075 file + 553 payload; `fuzz_bam.py
  --codec bam2 --quick` 2,075 file + 509 payload; `fuzz_ref.py --quick` 2,147 pair + 527
  payload; `fuzz_table.py --quick` 1,664; `fuzz_codec_payloads.py` pod5 2,853, bam 1,454,
  bam2 1,343, fastq-cons 1,454, signal-scm2 1,453, vcf 1,500).
