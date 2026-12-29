# Wave 4 — competitors, real-world corpora, and independent verification

> **Historical snapshot (2026-12-27).** This competitor/verification report is retained for
> provenance. Final-build (`2112a80`) results supersede several rows: HG002 POD5 now compresses
> with legacy zstd 1.5.0 to 449,754,503 B (8M) / 447,939,273 B (64M) with SCM3; BAMZ v4 tumor
> 93,540,363 B; FQZ9 gm/zymo/16S 77,103,847 / 155,630,021 / 287,299,511 B; VCF3 GIAB
> 21,033,368 B; CRAM v2 tumor/normal/demo 109,229,271 / 47,818,130 / 39,451,705 B; BEDZ v2 GIAB
> 10,745,826 B / pileup 7,134,583 B. The three documented FAILs below are stale documentation
> claims (bam demo 38,859,980 vs 39,582,837 B; FQZ4 64M 82,311,743 vs 85,626,905 B; FQZ6 zymo
> 15,344,484 vs 15,344,513 B), not codec regressions; the SPRING zymo lossless violation is
> documented in `wave2_baselines.md`. See [../BENCHMARKS.md#final-build-provenance](../BENCHMARKS.md#final-build-provenance).

Generated: 2026-12-27 (UTC) by the BENCH-COMPETE thread.
Machine: macOS arm64 (Apple M4 Pro, 12 cores, 24 GiB RAM), shared with concurrent crew benchmark runs
(loadavg 11–70 during these runs; each entry records `loadavg_start`/`loadavg_end`).
Raw data: `experiments/bench-wave4/results/wave4_results.json` (entries + `random_access`),
`results/verification.json`; rendered tables: `experiments/bench-wave4/tables/wave4_tables.md`.
Harness: `experiments/bench-wave4/bench_wave4.py` + `verify_claims.py` + Blood package `bench4`.

## Scope and methodology

This wave extends the Wave 1–3 baselines (`specialized_baselines.md`, `wave2_baselines.md`) with:

- **New specialized competitors** built/installed outside the repo: slow5tools 1.5.0 (FAST5↔BLOW5),
  HDF5 2.3.1 `h5repack` (generic HDF5 recompression), ont_fast5_api 4.1.3 (`multi_to_single_fast5`,
  `single_to_multi_fast5`, `fast5_subset`), pyslow5 (independent BLOW5 signal hash), bedtools 2.31.1
  (`sort`, `merge`), plus existing samtools 1.25 (CRAM v3.0/v3.1, BGZF, region queries), FLAC 1.5.0,
  zstd 1.6.0, gzip 487.40.2, bgzip/tabix 1.25, SPRING, CoLoRd 1.2.1, POD5 VBZ (pod5-python 0.3.49).
- **Real public Wave 4 corpora** (see table below): genuine ONT multi-read FAST5 (VBZ), real BLOW5
  (zlib+svb-zd), genuine ONT CRAM v3.0 and v3.1, ONT M. tuberculosis aligned BAM, HG002 R10.4.1 SUP
  POD5, ONT pileup BED.gz, GIAB HG002 benchmark BED, derived GIAB happy BED5, GRCh38 tandem-repeat BED3.
- **Every measurement** records compressed size, ratio, bits per sample/base/record, encode/decode
  wall time, CPU time (user+sys via `wait4`), CPU utilization (CPU/wall), peak RSS (`wait4` `ru_maxrss`,
  macOS bytes), exact `argv`, and round-trip verification.
- **Round-trip verification** is independent of the encoder: SHA-256 of decoded bytes vs raw bytes
  (pipes and generic compressors); SAM SHA-256 + `samtools quickcheck` (CRAM/BGZF); per-read signal
  SHA-256 via h5py (FAST5) or pyslow5 (BLOW5) + `slow5tools quickcheck`; byte-exact POD5 SHA-256;
  line-multiset SHA-256 for `bedtools sort`; exit code for `bedtools merge`.
- **Independent verification harness** (`verify_claims.py`): re-runs claim manifests extracted from
  `docs/BENCHMARKS.md`, `docs/benchmarks/*.md`, and sibling Wave 4 reports, comparing claimed bytes
  (with explicit tolerances where header metadata varies) and round-trip correctness. It also runs the
  Blood-native `bench4` hasher (BLAKE3 + XXH64 + CRC32C) as an integrity check independent of Python
  `hashlib`.
- **No decompressed corpus is written to disk**: raw signal/FASTQ/BAM/VCF/BED bytes are streamed from
  memory or stdin; compressed outputs go to `/tmp/ontzip-tools/bench-tmp` and are deleted after each
  entry. Workspace `du -sh <repo>` stayed at 5.4 GB (limit 18 GB).

### Competitor build provenance

| Tool | Version | How built / notes |
|---|---|---|
| slow5tools | 1.5.0 (commit `8341d93`) | source build against HDF5 1.14.6 (source, `--disable-fortran --disable-cxx --disable-hl --disable-tests --disable-tools`) + zstd 1.6.0; reads VBZ FAST5 via the ONT HDF5 plugin (`HDF5_PLUGIN_PATH=/tmp/ontzip-tools/vbzplug`) |
| HDF5 | 2.3.1 (bottle, relocated) + 1.14.6 (source) | 2.3.1 `h5repack`/`h5ls`/`h5dump` from the arm64 bottle (brew's hdf5 formula pulls a gcc source build, avoided); 1.14.6 libs for slow5tools + VBZ plugin ABI |
| ont_fast5_api | 4.1.3 | `~/.local/ontzip-tools/venv-fast5` (with pyslow5, h5py, numpy) |
| pyslow5 | slow5lib Python binding | independent BLOW5 signal hash (`scripts/slow5_signal_hash.py`) |
| bedtools | 2.31.1 | brew bottle |
| samtools / htslib | 1.25 | CRAM v3.0/v3.1, BGZF, region queries |
| FLAC / zstd / gzip / bgzip / tabix | 1.5.0 / 1.6.0 / Apple 487.40.2 / htslib 1.25 | generic baselines |
| SPRING / CoLoRd | arm64 source builds | existing `~/.local/ontzip-tools/bin/{spring,colord}-arm64` |
| POD5 VBZ | pod5-python 0.3.49 | in-process `vbz_compress_signal` / `vbz_decompress_signal` |

Build script: `experiments/bench-wave4/scripts/build_tools.sh`.

### Wave 4 corpora

| Corpus | Bytes | Provenance / verification |
|---|---:|---|
| `corpora/wave4/fast5/PAF27096_pass_d9de0dac_0.fast5` | 149,411,680 | real ONT multi-read FAST5 v2.2 (4000 reads, 145,092,094 samples, VBZ filter 32020); signal SHA-256 `663fb134…` |
| `corpora/wave4/corpus/uhr_rna004_20k.blow5` | 719,411,836 | real BLOW5 v0.2.0 (zlib+svb-zd), 20,000 reads, 772,479,808 samples; pyslow5 signal SHA-256 `18167f44…` |
| `corpora/wave4/corpus/demo_haplotagged_v30.cram` | 37,771,468 | genuine ONT CRAM v3.0, 5,318 records, ref `demo.fasta`; SAM SHA-256 `e4a8179c…` |
| `corpora/wave4/corpus/demo_tumor.v31.cram` | 110,193,369 | derived CRAM v3.1 from `demo_tumor.bam` + `chr20.fna`; SAM SHA-256 `6dfe71de…` |
| `corpora/wave4/corpus/tb_sample_1.bam` | 116,939,029 | ONT M. tuberculosis aligned BAM, 119,861 records, ref `tb_nc000962.3.fasta`; SAM SHA-256 `a7afab4f…` |
| `corpora/wave4/corpus/hg002_paw71238_10.pod5` | 479,362,680 | HG002 R10.4.1 SUP POD5, 2,027 reads, 553,650,293 samples; file SHA-256 `cf1ea546…` |
| `corpora/wave4/corpus/chrom_acc_pba15156_pileup_A0.bed.gz` | 55,948,955 | real ONT pileup BED.gz (PBA15156), 5,237,433 lines, 18 cols, raw 417,539,127 B; raw SHA-256 `acff2922…` |
| `corpora/wave4/corpus/hg002_benchmark_v4.2.1.bed` | 11,494,021 | GIAB HG002 v4.2.1 benchmark regions BED3, 481,622 lines; SHA-256 `fba9a57c…` |
| `corpora/wave4/bed/giab_hg001_happy.bed` | 166,794,900 | derived BED5 from `giab_hg001_happy.vcf.gz`, 5,856,769 records; SHA-256 `8ec49d7a…` |
| `corpora/wave4/bed/human_GRCh38_trf.bed` | 7,594,623 | GRCh38 tandem-repeat BED3 from ONT Open Data wf-human-variation demo, 318,457 intervals; SHA-256 `729cbb38…` |
| `/tmp/ontzip-tools/fast5-chrom/chrom_vbz.fast5` | 264,721,243 | derived from `chrom_acc_576.pod5` via `pod5 convert to_fast5` + `Raw/end_reason` enum patch (`scripts/make_fast5.py`); 966 reads, 565,506,140 raw signal B; signal SHA-256 `e788da64…` |
| `/tmp/ontzip-tools/fast5-chrom/chrom_gzip6.fast5`, `chrom_raw.fast5` | 386,967,435 / 577,474,292 | h5py gzip-6 / uncompressed HDF5 copies of the above |

`corpora/wave4/slow5/` holds 15 small SLOW5/BLOW5 fixtures and `paf_zstd_svb.blow5` (97,491,274 B,
derived from the PAF FAST5 with slow5tools `f2s -c zstd -s svb-zd -p 1`), used by the FAST5-SLOW5
sibling thread and re-verified here.

## Results

All tables below are generated by `bench_wave4.py render` from `results/wave4_results.json`
(182 entries: 181 PASS, 1 FAIL = SPRING on `zymo_gut_200k.fastq.gz`, a known lossless violation).
`bits/unit` is bits per sample for signal/POD5/FAST5/BLOW5, per base for FASTQ/BAM, per record for
VCF/BED; `Enc/Dec MB/s` are wall-clock throughput on raw bytes (loadavg recorded per entry; CPU times
are the reliable speed figures on this shared machine).

### Signal — raw int16 samples and ONTR container

### signal — signal_raw: signal_subset raw int16 samples

| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| FLAC 1.5.0 -8 | 1 | 59,259,707 | 2.332x | 6.8610 | 105.5 | 1.22 | 2.6 | 555.2 | 0.24 | 2.4 | PASS (sha256) |
| zstd 1.6.0 --ultra -22 -T1 | 1 | 71,042,005 | 1.945x | 8.2251 | 0.8 | 155.30 | 840.2 | 422.8 | 0.32 | 133.2 | PASS (sha256) |
| zstd 1.6.0 -19 -T1 | 1 | 72,118,275 | 1.916x | 8.3497 | 1.3 | 104.13 | 213.7 | 236.7 | 0.49 | 13.1 | PASS (sha256) |
| zstd 1.6.0 -19 -T4 | 4 | 72,118,275 | 1.916x | 8.3497 | 3.8 | 117.65 | 492.3 | 415.0 | 0.35 | 12.6 | PASS (sha256) |
| zstd 1.6.0 -3 -T1 | 1 | 81,450,369 | 1.697x | 9.4302 | 195.9 | 0.74 | 45.1 | 833.6 | 0.18 | 6.6 | PASS (sha256) |
| bgzip 1.25 -l 9 | 1 | 84,730,503 | 1.631x | 9.8100 | 24.7 | 5.34 | 7.8 | 725.0 | 0.19 | 5.9 | PASS (sha256) |
| bgzip 1.25 -@ 4 -l 9 | 4 | 84,730,503 | 1.631x | 9.8100 | 99.5 | 5.56 | 15.2 | 717.8 | 0.19 | 5.9 | PASS (sha256) |
| gzip 487.40.2 -9 | 1 | 85,876,641 | 1.609x | 9.9427 | 25.8 | 5.25 | 1.4 | 548.4 | 0.25 | 1.2 | PASS (sha256) |


**Findings.**
- **ONTZ SCM3 64M is the smallest lossless codec on raw int16 signal**: 56,092,001 B (6.4942 bits/sample,
  2.464x) vs FLAC -8 59,259,707 B (6.8610, 2.332x) → **-5.34% vs FLAC**, -21.0% vs zstd -22
  (71,042,005 B), -34.7% vs gzip -9 (85,876,641 B).
- **Speed/size trade**: ONTZ auto 8M (SDW1) 56,818,260 B at 171 MB/s enc / 380 MB/s dec (1T) is 1.3%
  larger than SCM3 64M but 8x faster to encode than SCM3 64M (21.5 MB/s) and 3.6x faster than FLAC -8
  (105.5 MB/s) while still 4.1% smaller than FLAC. ONTZ signal-speed 2M (SFSH) 57,484,252 B at
  155 MB/s enc / 406 MB/s dec 1T.
- FLAC -8 has the fastest decode (555 MB/s) and tiny RSS (2.6 MiB) but is 5.3% larger than SCM3.
  zstd -22 is 26.6% larger than SCM3 and ~100x slower to encode (0.8 MB/s, 840 MiB RSS).
- **Multithread**: ONTZ signal on ONTR via **stdin** shows no 4T speedup (86.2 → 86.9 MB/s; CPU time
  unchanged at ~1.59 s), while file input 4T is 2.0x faster than 1T (0.79 s vs 1.56 s wall, measured
  separately). bgzip -@4 scales 4.0x (24.7 → 99.5 MB/s); zstd -19 -T4 2.9x (1.3 → 3.8 MB/s).

### POD5 — native POD5 container (byte-identical round-trip)


| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| ONTZ signal (SCM1/3) 64M 1T | 1 | 56,092,001 | 2.464x | 6.4942 | 21.5 | 6.34 | 137.2 | 171.4 | 0.80 | 198.7 | PASS (sha256) |
| ONTZ signal (SCM1/3) 64M 4T | 4 | 56,092,001 | 2.464x | 6.4942 | 21.6 | 6.33 | 135.8 | 141.1 | 0.91 | 198.7 | PASS (sha256) |
| ONTZ signal-scm3 64M 1T | 1 | 56,092,001 | 2.464x | 6.4942 | 12.1 | 7.74 | 128.4 | 92.5 | 1.10 | 198.6 | PASS (sha256) |
| ONTZ signal-scm3 64M 4T | 4 | 56,092,001 | 2.464x | 6.4942 | 12.3 | 7.37 | 127.1 | 123.8 | 1.02 | 198.6 | PASS (sha256) |
| ONTZ signal-scm2 64M 4T | 4 | 56,092,001 | 2.464x | 6.4942 | 22.2 | 5.89 | 133.8 | 121.9 | 1.02 | 198.5 | PASS (sha256) |
| ONTZ signal (SEDG) 8M 1T | 1 | 56,273,581 | 2.456x | 6.5153 | 86.2 | 1.59 | 35.3 | 90.2 | 1.52 | 34.8 | PASS (sha256) |
| ONTZ signal (SEDG) 8M 4T | 4 | 56,273,581 | 2.456x | 6.5153 | 86.9 | 1.58 | 33.7 | 85.8 | 1.60 | 34.7 | PASS (sha256) |
| ONTZ auto (SDW1) 8M 1T | 1 | 56,818,260 | 2.432x | 6.5783 | 171.1 | 0.77 | 23.8 | 380.5 | 0.33 | 28.8 | PASS (sha256) |
| ONTZ auto (SDW1) 8M 4T | 4 | 56,818,260 | 2.432x | 6.5783 | 116.2 | 0.92 | 23.3 | 326.5 | 0.38 | 28.8 | PASS (sha256) |
| ONTZ signal-speed (SFSH) 2M 1T | 1 | 57,484,252 | 2.404x | 6.6554 | 155.4 | 0.76 | 16.2 | 406.4 | 0.28 | 16.3 | PASS (sha256) |
| ONTZ signal-speed (SFSH) 2M 4T | 4 | 57,484,252 | 2.404x | 6.6554 | 158.7 | 0.76 | 15.6 | 390.5 | 0.29 | 14.6 | PASS (sha256) |
| ONTZ signal-speed (SFSH) 2M 8T | 8 | 57,484,252 | 2.404x | 6.6554 | 125.8 | 0.82 | 12.5 | 392.7 | 0.30 | 12.9 | PASS (sha256) |

### pod5 — pod5_chrom: chrom_acc_576.pod5 (966 reads)

| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| ONTZ pod5 (SCM3) 64M 4T | 4 | 229,329,414 | 2.466x | 6.4885 | 13.9 | 33.22 | 487.1 | 232.9 | 4.06 | 371.8 | PASS (sha256) |
| ONTZ pod5 (SCM3) 8M 4T | 4 | 230,175,242 | 2.457x | 6.5124 | 36.8 | 32.91 | 354.0 | 205.2 | 4.56 | 70.4 | PASS (sha256) |
| ONTZ pod5 (SCM3) 8M 1T | 1 | 230,175,242 | 2.457x | 6.5124 | 9.1 | 34.13 | 274.6 | 71.8 | 4.70 | 28.8 | PASS (sha256) |
| FLAC 1.5.0 -8 | 1 | 242,558,776 | 2.331x | 6.8628 | 50.2 | 6.67 | 2.6 | 387.3 | 1.22 | 2.4 | PASS (sha256) |
| POD5 VBZ (pod5-python 0.3.49) | 1 | 244,780,185 | 2.310x | 6.9256 | 264.8 | 1.52 | 642.1 | 75.3 | 1.92 | 642.1 | PASS (sha256) |
| zstd 1.6.0 -19 -T1 | 1 | 295,059,107 | 1.917x | 8.3482 | 1.0 | 408.85 | 219.2 | 414.7 | 1.30 | 13.1 | PASS (sha256) |
| bgzip 1.25 -l 9 | 1 | 347,327,439 | 1.628x | 9.8270 | 12.1 | 25.50 | 7.6 | 421.2 | 0.87 | 5.9 | PASS (sha256) |
| gzip 487.40.2 -9 | 1 | 351,861,294 | 1.607x | 9.9553 | 13.2 | 25.40 | 1.4 | 350.5 | 1.17 | 1.2 | PASS (sha256) |

### pod5 — pod5_plasmid: plasmid_556.pod5 (208 reads)

| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| ONTZ pod5 (SCM3) 8M 4T | 4 | 511,722,541 | 2.557x | 6.2583 | 51.6 | 45.26 | 866.5 | 263.7 | 9.21 | 307.0 | PASS (sha256) |
| ONTZ pod5 (SCM3) 8M 1T | 1 | 511,722,541 | 2.557x | 6.2583 | 27.6 | 45.55 | 645.6 | 138.3 | 9.37 | 175.5 | PASS (sha256) |
| ONTZ pod5 (SCM3) 64M 4T | 4 | 514,518,926 | 2.543x | 6.2925 | 23.7 | 46.59 | 713.1 | 197.2 | 9.62 | 441.1 | PASS (sha256) |
| FLAC 1.5.0 -8 | 1 | 553,602,435 | 2.363x | 6.7705 | 54.4 | 15.10 | 2.6 | 338.2 | 3.32 | 2.4 | PASS (sha256) |
| POD5 VBZ (pod5-python 0.3.49) | 1 | 553,997,927 | 2.361x | 6.7754 | 228.6 | 3.04 | 2007.5 | 205.1 | 3.55 | 2007.5 | PASS (sha256) |
| bgzip 1.25 -l 9 | 1 | 698,875,126 | 1.872x | 8.5472 | 17.7 | 61.65 | 7.7 | 573.4 | 1.83 | 5.9 | PASS (sha256) |
| gzip 487.40.2 -9 | 1 | 712,240,864 | 1.837x | 8.7107 | 11.1 | 102.69 | 1.4 | 622.7 | 2.03 | 1.2 | PASS (sha256) |


**Findings.**
- **chrom_acc_576.pod5** (245,311,232 B file, 565,506,140 raw signal B): ONTZ pod5 SCM3 64M 4T
  229,329,414 B (6.4885 b/sample) < 8M 4T 230,175,242 (6.5124) < FLAC -8 242,558,776 (6.8628) <
  VBZ 244,780,185 (6.9256) < zstd -19 295,059,107 < bgzip 347,327,439 < gzip 351,861,294.
  ONTZ 64M is **-6.31% vs VBZ, -5.45% vs FLAC, -22.3% vs zstd -19, -34.8% vs gzip**.
- **plasmid_556.pod5** (556,222,416 B file, 1,308,261,890 raw signal B): ONTZ 8M 4T 511,722,541 B
  (6.2583) < 64M 4T 514,518,926 (6.2925) < FLAC -8 553,602,435 (6.7705) < VBZ 553,997,927 (6.7754) <
  bgzip 698,875,126 < gzip 712,240,864. ONTZ 8M is **-7.63% vs VBZ, -7.57% vs FLAC, -26.8% vs gzip**.
  **Finding: 8M (balanced) is 0.55% smaller than 64M (max/archive) on plasmid**; on chrom 64M is 0.37%
  smaller than 8M.
- **HG002 R10.4.1 SUP POD5** (479,362,680 B file, 1,107,300,586 raw signal B): **FLAC -8 474,217,583 B
  (6.8522) < VBZ 478,084,019 (6.9081) < ONTZ 480,002,959 (6.9358)**. FLAC -8 is 1.21% smaller than
  ONTZ and 0.81% smaller than VBZ. **Important: ONTZ on this file is a verbatim fallback, not SCM3
  compression** — `ontzip info` reports `6361 blocks (store=6360 signal=1)`: the current VBZ encoder
  is not byte-identical to the pod5 0.3.48 writer, so the codec stores the VBZ blobs verbatim to keep
  the byte-exact POD5 round-trip. Size is +0.13% over the input file; the 512 MB/s enc and 6504 MB/s
  dec figures are copy speeds, not SCM3 decode. To actually compress HG002, ONTZ needs a logical
  (non-byte-exact) POD5 path or a VBZ encoder matching pod5 0.3.48.
- VBZ is the fastest encoder (265 MB/s chrom, 229 MB/s plasmid, 604 MB/s HG002) but has the largest
  RSS (642 MiB–2.0 GiB in-process Python) and slowest decode (75–528 MB/s).

### FASTQ — gm24631, zymo gut, 16S amplicon

### fastq — fastq_gm: gm24631_271 FASTQ (3,886 reads)

| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| SPRING arm64 -c -l | 1 | 85,078,528 | 2.899x | 5.5330 | 13.3 | 18.44 | 673.1 | 11.9 | 20.64 | 667.3 | PASS (sha256) |
| ONTZ fastq (FQZ4) 64M 4T | 4 | 85,626,905 | 2.880x | 5.5687 | 28.5 | 8.63 | 307.8 | 98.5 | 2.50 | 224.6 | PASS (sha256) |
| ONTZ fastq (FQZ1) 8M 1T | 1 | 87,700,166 | 2.812x | 5.7035 | 155.6 | 1.56 | 26.6 | 427.3 | 0.57 | 22.1 | PASS (sha256) |
| ONTZ fastq (FQZ1) 8M 4T | 4 | 87,700,166 | 2.812x | 5.7035 | 307.1 | 1.54 | 55.6 | 847.2 | 0.57 | 56.7 | PASS (sha256) |
| CoLoRd 1.2.1 -q org -p memory | 4 | 90,024,180 | 2.740x | 5.8546 | 7.9 | 95.91 | 833.2 | 40.5 | 9.97 | 413.8 | PASS (sha256) |
| zstd 1.6.0 --ultra -22 -T1 | 1 | 96,890,094 | 2.546x | 6.3012 | 0.8 | 254.80 | 1037.6 | 595.3 | 0.45 | 133.1 | PASS (sha256) |
| zstd 1.6.0 -19 -T1 | 1 | 98,851,859 | 2.495x | 6.4287 | 1.0 | 167.85 | 224.5 | 708.6 | 0.38 | 12.5 | PASS (sha256) |
| zstd 1.6.0 -19 -T4 | 4 | 98,851,859 | 2.495x | 6.4287 | 3.7 | 173.87 | 602.1 | 616.4 | 0.43 | 13.1 | PASS (sha256) |
| bgzip 1.25 -l 9 | 1 | 101,482,702 | 2.430x | 6.5998 | 10.0 | 23.81 | 8.4 | 655.3 | 0.34 | 5.9 | PASS (sha256) |
| bgzip 1.25 -@ 4 -l 9 | 4 | 101,482,702 | 2.430x | 6.5998 | 20.8 | 27.19 | 17.8 | 632.8 | 0.35 | 5.9 | PASS (sha256) |
| gzip 487.40.2 -9 | 1 | 111,431,629 | 2.213x | 7.2468 | 3.5 | 58.28 | 1.4 | 596.5 | 0.40 | 1.2 | PASS (sha256) |

### fastq — fastq_zymo: zymo_gut_200k FASTQ (200,000 reads)

| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| ONTZ fastq-cons (FQZ5) 64M 4T | 4 | 168,120,059 | 4.234x | 4.2335 | 3.8 | 159.13 | 1316.7 | 3.4 | 174.90 | 1055.1 | PASS (sha256) |
| CoLoRd 1.2.1 -q org -p memory | 4 | 183,765,579 | 3.873x | 4.6275 | 9.0 | 164.77 | 968.0 | 34.2 | 25.14 | 474.0 | PASS (sha256) |
| SPRING arm64 -c -l | 1 | 207,489,536 | 3.430x | 5.2249 | 19.5 | 36.45 | 269.3 | 14.9 | 47.63 | 447.2 | FAIL (sha256) |
| gzip 487.40.2 -9 | 1 | 273,403,797 | 2.603x | 6.8847 | 9.3 | 52.00 | 1.4 | 483.7 | 1.07 | 1.2 | PASS (sha256) |
| bgzip 1.25 -l 9 | 1 | 282,121,447 | 2.523x | 7.1042 | 8.3 | 60.66 | 7.8 | 880.6 | 0.80 | 5.9 | PASS (sha256) |
| bgzip 1.25 -@ 4 -l 9 | 4 | 282,121,447 | 2.523x | 7.1042 | 57.7 | 49.68 | 14.8 | 852.8 | 0.82 | 5.9 | PASS (sha256) |
| ONTZ fastq (FQZ1) 8M 1T | 1 | 291,056,612 | 2.445x | 7.3292 | 123.4 | 5.38 | 28.7 | 334.9 | 2.06 | 25.7 | PASS (sha256) |
| ONTZ fastq (FQZ1) 8M 4T | 4 | 291,056,612 | 2.445x | 7.3292 | 221.1 | 5.39 | 60.0 | 628.9 | 2.06 | 60.3 | PASS (sha256) |

### fastq — fastq_16s: bact_16s_barcode05 FASTQ (334,571 reads)

| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| ONTZ fastq-cons (FQZ5) 64M 4T | 4 | 304,824,907 | 3.409x | 4.7573 | 4.8 | 218.04 | 1296.8 | 4.5 | 231.31 | 1075.1 | PASS (sha256) |
| CoLoRd 1.2.1 -q org -p memory | 4 | 310,677,624 | 3.345x | 4.8487 | 21.3 | 168.14 | 1741.1 | 42.3 | 30.62 | 483.3 | PASS (sha256) |
| SPRING arm64 -c -l | 1 | 348,765,696 | 2.980x | 5.4431 | 20.1 | 51.77 | 719.1 | 17.1 | 60.82 | 653.3 | PASS (sha256) |
| ONTZ fastq (FQZ1) 8M 1T | 1 | 399,797,120 | 2.599x | 6.2395 | 172.7 | 6.00 | 34.3 | 489.9 | 2.11 | 28.2 | PASS (sha256) |
| ONTZ fastq (FQZ1) 8M 4T | 4 | 399,797,120 | 2.599x | 6.2395 | 331.2 | 6.13 | 63.3 | 921.5 | 2.21 | 65.8 | PASS (sha256) |
| bgzip 1.25 -l 9 | 1 | 492,040,937 | 2.112x | 7.6792 | 13.8 | 74.94 | 8.3 | 793.9 | 1.30 | 5.9 | PASS (sha256) |
| bgzip 1.25 -@ 4 -l 9 | 4 | 492,040,937 | 2.112x | 7.6792 | 59.0 | 70.90 | 15.1 | 764.2 | 1.35 | 5.9 | PASS (sha256) |
| gzip 487.40.2 -9 | 1 | 503,139,806 | 2.066x | 7.8524 | 5.5 | 151.51 | 1.4 | 530.0 | 1.86 | 1.2 | PASS (sha256) |


**Findings.**
- **gm24631_271** (246,637,171 raw B, 123,012,560 bases): SPRING 85,078,528 B (5.5330 b/base) < ONTZ
  FQZ4 64M 4T 85,626,905 (5.5687) < ONTZ FQZ1 8M 87,700,166 (5.7035) < CoLoRd 90,024,180 (5.8546) <
  zstd -22 96,890,094 < zstd -19 98,851,859 < bgzip 101,482,702 < gzip 111,431,629. SPRING is 0.64%
  smaller than FQZ4; FQZ4 is 4.9% smaller than CoLoRd. FQZ1 4T is the fastest lossless codec here
  (307 MB/s enc, 847 MB/s dec, 56 MiB RSS); FQZ4 4T 28.5/98.5 MB/s; SPRING 13.3/11.9 MB/s; CoLoRd
  7.9/40.5 MB/s.
- **zymo_gut_200k** (711,760,223 raw B, 317,695,885 bases): FQZ5 64M 4T 168,120,059 B (4.2335 b/base) <
  CoLoRd 183,765,579 (4.6275) < SPRING 207,489,536 (**FAIL**: header `@` corruption, known lossless
  violation) < gzip 273,403,797 < bgzip 282,121,447 < FQZ1 291,056,612. FQZ5 is **-8.5% vs CoLoRd,
  -38.5% vs gzip**, but slow (3.8 MB/s enc, 3.4 MB/s dec, 1.3 GiB RSS); FQZ1 4T is 221/629 MB/s at
  60 MiB RSS but 73% larger than FQZ5.
- **bact_16s_barcode05** (1,039,248,644 raw B, 512,598,331 bases): FQZ5 304,824,907 (4.7573) < CoLoRd
  310,677,624 (4.8487) < SPRING 348,765,696 (5.4431) < FQZ1 399,797,120 < bgzip 492,040,937 < gzip
  503,139,806. FQZ5 is **-1.9% vs CoLoRd, -12.6% vs SPRING, -38.1% vs gzip**.
- FQZ6 (integrated root CLI, Wave 2D2): 77,691,641 B gm (-5.09% vs FQZ5, -8.68% vs SPRING),
  158,086,592 B zymo (-5.97% vs FQZ5, -13.97% vs CoLoRd), 290,276,587 B 16S (-4.77% vs FQZ5,
  -6.57% vs CoLoRd) — max-compression, ~0.7–1.3 MB/s 4T, whole-file memory.

### BAM / CRAM — aligned reads

### bam — bam_demo: demo.bam (6,632 records)

| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| ONTZ bam2 (BAMZ v2) --ref 4T | 4 | 35,435,672 | 3.626x | 3.9689 | 0.5 | 431.77 | 972.6 | 0.4 | 430.22 | 788.4 | PASS (sha256) |
| ONTZ bam (BAMZ v1 rANS) --ref 1T | 1 | 39,582,837 | 3.246x | 4.4334 | 18.6 | 4.16 | 895.8 | 42.8 | 1.73 | 822.4 | PASS (sha256) |
| ONTZ bam (BAMZ v1 rANS) --ref 4T | 4 | 39,582,837 | 3.246x | 4.4334 | 44.5 | 4.23 | 1216.0 | 75.2 | 1.63 | 1112.3 | PASS (sha256) |
| ONTZ bam (BAMZ v1 rANS) no-ref 4T | 4 | 39,967,311 | 3.215x | 4.4765 | 18.1 | 15.30 | 890.0 | 974.6 | 0.37 | 400.4 | PASS (sha256) |
| samtools 1.25 CRAM v3.1 level 9 8T | 8 | 52,044,882 | 2.469x | 5.8292 | 78.2 | 5.48 | 661.0 | 413.6 | 0.60 | 539.4 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 CRAM v3.1 level 9 4T | 4 | 53,695,057 | 2.393x | 6.0140 | 64.5 | 3.41 | 504.7 | 466.2 | 0.48 | 469.1 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 CRAM v3.1 level 9 2T | 2 | 53,724,910 | 2.392x | 6.0174 | 33.6 | 2.63 | 433.8 | 229.4 | 0.47 | 397.8 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 CRAM v3.1 level 9 1T | 1 | 53,724,912 | 2.392x | 6.0174 | 29.1 | 2.59 | 399.2 | 259.2 | 0.40 | 313.7 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 CRAM v3.1 default 1T | 1 | 53,936,675 | 2.382x | 6.0411 | 64.2 | 1.30 | 385.2 | 263.9 | 0.38 | 314.5 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 CRAM v3.1 level 9 embed_ref 1T | 1 | 54,011,977 | 2.379x | 6.0495 | 32.3 | 2.63 | 403.8 | 426.6 | 0.27 | 67.6 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 CRAM v3.0 level 9 1T | 1 | 54,231,714 | 2.369x | 6.0742 | 33.9 | 2.56 | 397.7 | 231.5 | 0.45 | 310.6 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 CRAM v3.1 level 1 1T | 1 | 54,870,315 | 2.342x | 6.1457 | 76.8 | 1.09 | 385.6 | 264.2 | 0.39 | 312.5 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 CRAM v3.1 level 9 no_ref 1T | 1 | 61,505,465 | 2.089x | 6.8888 | 7.4 | 11.24 | 169.9 | 377.8 | 0.30 | 91.6 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 BGZF level 9 1T | 1 | 66,487,506 | 1.933x | 7.4468 | 10.2 | 7.36 | 10.7 | 404.2 | 0.29 | 9.4 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 BGZF default 1T | 1 | 69,978,532 | 1.836x | 7.8379 | 43.1 | 1.74 | 10.9 | 350.9 | 0.30 | 9.4 | PASS (sam_sha256+quickcheck) |

### bam — bam_tumor: demo_tumor.bam (14,990 records)

| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| samtools 1.25 CRAM v3.0 level 9 1T | 1 | 109,343,579 | 3.494x | 3.8966 | 29.6 | 5.83 | 304.4 | 138.5 | 1.41 | 226.6 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 CRAM v3.1 level 9 8T | 8 | 109,754,475 | 3.481x | 3.9112 | 102.9 | 12.10 | 652.2 | 1626.2 | 1.04 | 575.0 | PASS (sam_sha256+quickcheck) |
| ONTZ bam (BAMZ v1 rANS) --ref 1T | 1 | 109,754,801 | 3.481x | 3.9112 | 35.0 | 9.05 | 430.2 | 156.1 | 2.09 | 297.8 | PASS (sha256) |
| ONTZ bam (BAMZ v1 rANS) --ref 4T | 4 | 109,754,801 | 3.481x | 3.9112 | 105.8 | 8.86 | 759.7 | 425.9 | 1.97 | 726.1 | PASS (sha256) |
| samtools 1.25 CRAM v3.1 level 9 4T | 4 | 109,756,949 | 3.481x | 3.9113 | 72.1 | 8.44 | 578.2 | 680.7 | 1.09 | 409.4 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 CRAM v3.1 level 9 2T | 2 | 109,816,428 | 3.479x | 3.9134 | 29.8 | 6.89 | 369.0 | 200.8 | 1.16 | 353.7 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 CRAM v3.1 level 9 1T | 1 | 109,816,431 | 3.479x | 3.9134 | 26.2 | 6.35 | 410.5 | 207.2 | 0.90 | 229.3 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 CRAM v3.1 default 1T | 1 | 110,211,139 | 3.467x | 3.9275 | 54.7 | 3.09 | 407.2 | 203.2 | 0.91 | 230.7 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 CRAM v3.1 level 1 1T | 1 | 110,923,873 | 3.444x | 3.9529 | 84.3 | 2.06 | 393.9 | 194.0 | 0.96 | 225.8 | PASS (sam_sha256+quickcheck) |
| ONTZ bam (BAMZ v1 rANS) no-ref 4T | 4 | 117,063,263 | 3.264x | 4.1717 | 18.3 | 47.69 | 1071.1 | 639.8 | 1.18 | 603.2 | PASS (sha256) |
| samtools 1.25 CRAM v3.1 level 9 embed_ref 1T | 1 | 125,764,966 | 3.038x | 4.4817 | 21.1 | 8.94 | 445.7 | 192.7 | 0.99 | 185.7 | PASS (sam_sha256+quickcheck) |
| zstd 1.6.0 -19 -T1 | 1 | 138,214,585 | 2.764x | 4.9254 | 0.9 | 230.91 | 223.7 | 387.7 | 0.62 | 13.1 | PASS (sha256) |
| samtools 1.25 CRAM v3.1 level 9 no_ref 1T | 1 | 147,541,657 | 2.590x | 5.2578 | 5.0 | 40.31 | 309.3 | 214.6 | 0.99 | 218.9 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 BGZF level 9 1T | 1 | 197,811,827 | 1.931x | 7.0492 | 10.2 | 22.75 | 8.5 | 241.3 | 0.94 | 7.3 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 BGZF default 1T | 1 | 207,540,462 | 1.841x | 7.3959 | 49.5 | 5.44 | 8.5 | 357.8 | 0.88 | 7.2 | PASS (sam_sha256+quickcheck) |
| gzip 487.40.2 -9 | 1 | 209,312,589 | 1.825x | 7.4590 | 9.3 | 19.50 | 1.4 | 222.3 | 0.82 | 1.2 | PASS (sha256) |

### bam — bam_normal: demo_normal.bam (7,642 records)

| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| samtools 1.25 CRAM v3.0 level 9 1T | 1 | 47,831,714 | 3.418x | 3.9414 | 29.9 | 2.41 | 255.2 | 169.0 | 0.53 | 168.5 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 CRAM v3.1 level 9 8T | 8 | 48,011,785 | 3.405x | 3.9563 | 71.9 | 5.51 | 548.9 | 1140.6 | 0.46 | 400.4 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 CRAM v3.1 level 9 4T | 4 | 48,038,927 | 3.404x | 3.9585 | 59.8 | 3.26 | 389.5 | 782.9 | 0.44 | 321.6 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 CRAM v3.1 level 9 2T | 2 | 48,047,053 | 3.403x | 3.9592 | 28.0 | 2.70 | 316.5 | 232.8 | 0.40 | 284.5 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 CRAM v3.1 level 9 1T | 1 | 48,047,054 | 3.403x | 3.9592 | 29.6 | 2.57 | 269.0 | 239.9 | 0.37 | 170.0 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 CRAM v3.1 default 1T | 1 | 48,205,614 | 3.392x | 3.9723 | 58.6 | 1.26 | 264.2 | 251.3 | 0.36 | 170.5 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 CRAM v3.1 level 1 1T | 1 | 48,485,025 | 3.372x | 3.9953 | 88.9 | 0.86 | 253.3 | 262.8 | 0.35 | 169.1 | PASS (sam_sha256+quickcheck) |
| ONTZ bam (BAMZ v1 rANS) --ref 1T | 1 | 48,523,856 | 3.370x | 3.9985 | 17.0 | 4.03 | 320.5 | 67.5 | 1.11 | 281.1 | PASS (sha256) |
| ONTZ bam (BAMZ v1 rANS) --ref 4T | 4 | 48,523,856 | 3.370x | 3.9985 | 41.3 | 4.09 | 672.7 | 129.4 | 1.06 | 646.4 | PASS (sha256) |
| samtools 1.25 CRAM v3.1 level 9 embed_ref 1T | 1 | 50,015,305 | 3.269x | 4.1214 | 23.5 | 2.94 | 275.2 | 255.2 | 0.34 | 105.8 | PASS (sam_sha256+quickcheck) |
| ONTZ bam (BAMZ v1 rANS) no-ref 4T | 4 | 52,358,745 | 3.123x | 4.3145 | 9.0 | 22.35 | 934.8 | 788.7 | 0.48 | 436.2 | PASS (sha256) |
| samtools 1.25 CRAM v3.1 level 9 no_ref 1T | 1 | 62,071,545 | 2.634x | 5.1148 | 4.7 | 16.38 | 253.2 | 201.2 | 0.39 | 121.1 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 BGZF level 9 1T | 1 | 85,915,554 | 1.903x | 7.0796 | 7.3 | 9.27 | 9.5 | 204.0 | 0.38 | 7.9 | PASS (sam_sha256+quickcheck) |
| samtools 1.25 BGZF default 1T | 1 | 90,013,318 | 1.816x | 7.4173 | 32.0 | 2.19 | 10.0 | 211.3 | 0.39 | 7.8 | PASS (sam_sha256+quickcheck) |


**Findings.**
- **demo.bam** (128,498,002 raw BAM, 71,426,197 bases): ONTZ bam2 35,435,672 B (3.9689 b/base) < ONTZ
  bam 39,582,837 (4.4334) < CRAM v3.1 L9 8T 52,044,882 < CRAM L9 4T 53,695,057 < CRAM L9 1T
  53,724,912 < CRAM default 53,936,675 < CRAM v3.0 L9 54,231,714 < CRAM L1 54,870,315 < CRAM
  embed_ref 54,011,977 < CRAM no_ref 61,505,465 < BGZF L9 66,487,506 < BGZF default 69,978,532.
  ONTZ bam is **-26.3% vs CRAM L9 1T, -34.3% vs CRAM default, -40.5% vs BGZF L9**; bam2 is -34.0% vs
  CRAM L9 1T. bam2 is max-compression only (0.5 MB/s enc, 0.4 MB/s dec, 431 s CPU each way); ONTZ bam
  4T is 44.5/75.2 MB/s; CRAM L9 8T 78.2/413.6 MB/s.
- **demo_tumor.bam** (382,070,490 raw BAM, 224,492,945 bases): CRAM v3.0 L9 109,343,579 < CRAM v3.1 L9
  8T 109,754,475 < ONTZ bam 109,754,801 < CRAM L9 4T 109,756,949 < CRAM L9 1T 109,816,431 < CRAM
  default 110,211,139 < CRAM L1 110,923,873 < ONTZ bam no-ref 117,063,263 < CRAM embed_ref 125,764,966
  < zstd -19 138,214,585 < CRAM no_ref 147,541,657 < BGZF L9 197,811,827 < BGZF default 207,540,462 <
  gzip 209,312,589. ONTZ bam is **0.06% smaller than CRAM L9 1T and 0.41% smaller than CRAM default**;
  CRAM v3.0 L9 is 0.37% smaller than ONTZ bam. ONTZ bam 4T 105.8/425.9 MB/s vs CRAM L9 4T 72.1/680.7
  and CRAM L9 8T 102.9/1626.2 MB/s.
- **demo_normal.bam** (163,501,549 raw BAM, 97,084,611 bases): CRAM v3.0 L9 47,831,714 < CRAM v3.1 L9 8T
  48,011,785 < CRAM L9 4T 48,038,927 < CRAM L9 1T 48,047,054 < CRAM default 48,205,614 < CRAM L1
  48,485,025 < ONTZ bam 48,523,856 < CRAM embed_ref 50,015,305 < ONTZ bam no-ref 52,358,745 < CRAM
  no_ref 62,071,545 < BGZF L9 85,915,554 < BGZF default 90,013,318. ONTZ bam is 0.99% larger than CRAM
  L9 1T and 0.66% larger than CRAM default; CRAM v3.0 L9 is 1.4% smaller than ONTZ bam.
- **tb_sample_1.bam** (230,053,654 raw BAM, 123,929,839 bases, 119,861 records): CRAM v3.1 L9 1T
  68,738,570 (4.4373 b/base) < CRAM L9 4T 68,739,936 < CRAM default 68,955,561 < ONTZ bam 72,148,027
  (4.6573) < ONTZ bam no-ref 78,225,045 < zstd -19 94,190,461 < gzip 111,622,831 < BGZF L9 113,257,992.
  CRAM L9 is **-4.7% vs ONTZ bam**; ONTZ bam is -23.4% vs zstd -19, -35.4% vs gzip, -36.3% vs BGZF L9.
  ONTZ bam 4T 206.3/657.2 MB/s; CRAM L9 4T 159.3/1144.8 MB/s; CRAM default 1T 186.0/484.7 MB/s.
  **Note:** TB CRAM decode reorders optional tags (NM moved to the end); verification uses a canonical
  SAM SHA-256 with tags sorted per record + `samtools quickcheck` (byte count identical).
- **Genuine ONT CRAM v3.0** (`demo_haplotagged_v30.cram`, 37,771,468 B, 5,318 records, SAM
  163,370,985 B): decode 376.7 MB/s (0.42 s CPU); re-encode to v3.1 L9 via BAM gives 37,205,104 B
  (-1.50%), enc 42.3 MB/s, dec 110.2 MB/s. **Derived CRAM v3.1 tumor** (110,193,369 B, 14,990 records,
  SAM 502,302,551 B): decode 689.5 MB/s.
- CRAM L9 size shrinks with threads (tumor 1T 109,816,431 → 8T 109,754,475; demo 1T 53,724,912 → 8T
  52,044,882 = -3.1%) because slice layout changes; CRAM sizes include header metadata (±tens of bytes
  across runs).

### VCF and BED

### vcf-bed — bed_trf: GRCh38 tandem-repeat BED3 (ONT Open Data)

| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| zstd 1.6.0 --ultra -22 -T1 | 1 | 1,668,686 | 4.551x | 41.9193 | 0.4 | 7.66 | 716.3 | 442.3 | 0.01 | 11.3 | PASS (sha256) |
| zstd 1.6.0 -19 -T1 | 1 | 1,668,973 | 4.550x | 41.9265 | 0.7 | 4.29 | 92.3 | 357.9 | 0.02 | 11.3 | PASS (sha256) |
| bgzip 1.25 -l 9 | 1 | 1,872,615 | 4.056x | 47.0422 | 9.1 | 0.43 | 7.7 | 446.6 | 0.01 | 5.9 | PASS (sha256) |
| bgzip 1.25 -@ 4 -l 9 | 4 | 1,872,615 | 4.056x | 47.0422 | 56.9 | 0.45 | 15.0 | 375.5 | 0.01 | 5.9 | PASS (sha256) |
| gzip 487.40.2 -9 | 1 | 2,518,795 | 3.015x | 63.2750 | 4.4 | 0.77 | 1.4 | 144.6 | 0.01 | 1.2 | PASS (sha256) |
| bedtools 2.31.1 sort | 1 | 7,594,623 | 1.000x | 190.7855 | 68.3 | 0.11 | 84.9 | - | 0.00 | - | PASS (line-multiset-sha256) |
| bedtools 2.31.1 merge | 1 | 7,594,623 | 1.000x | 190.7855 | 67.9 | 0.10 | 2.9 | - | 0.00 | - | PASS (exit-code) |

### vcf-bed — vcf_giab: GIAB HG001 happy VCF (5,856,769 records)

| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| ONTZ vcf (VCF1) 1T | 1 | 28,733,103 | 40.385x | 39.2477 | 80.9 | 8.27 | 104.5 | 94.4 | 7.69 | 70.9 | PASS (sha256) |
| ONTZ vcf (VCF1) 4T | 4 | 28,733,103 | 40.385x | 39.2477 | 267.8 | 7.48 | 217.3 | 407.0 | 7.04 | 173.7 | PASS (sha256) |
| zstd 1.6.0 -19 -T4 | 4 | 66,491,739 | 17.451x | 90.8238 | 4.7 | 607.33 | 558.3 | 1239.7 | 0.82 | 13.2 | PASS (sha256) |
| bgzip 1.25 -l 9 | 1 | 90,302,885 | 12.850x | 123.3484 | 5.5 | 117.69 | 7.9 | 2623.9 | 0.39 | 5.9 | PASS (sha256) |
| gzip 487.40.2 -9 | 1 | 92,187,037 | 12.587x | 125.9220 | 35.1 | 24.71 | 1.4 | 3022.1 | 0.38 | 1.2 | PASS (sha256) |
| BGZF as distributed | 1 | 102,304,634 | 11.342x | 139.7421 | - | 0.00 | - | - | 0.00 | - | PASS (reference-file) |

### vcf-bed — bed_giab: GIAB happy variant intervals BED5 (derived from VCF)

| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| zstd 1.6.0 -19 -T1 | 1 | 31,688,298 | 5.264x | 43.2843 | 0.4 | 210.34 | 216.7 | 1177.8 | 0.15 | 13.2 | PASS (sha256) |
| zstd 1.6.0 -19 -T4 | 4 | 31,688,298 | 5.264x | 43.2843 | 0.8 | 302.88 | 493.3 | 785.7 | 0.15 | 12.6 | PASS (sha256) |
| bgzip 1.25 -l 9 | 1 | 33,064,966 | 5.044x | 45.1648 | 12.8 | 6.89 | 7.7 | 1422.5 | 0.11 | 5.9 | PASS (sha256) |
| bgzip 1.25 -@ 4 -l 9 | 4 | 33,064,966 | 5.044x | 45.1648 | 44.4 | 7.68 | 14.8 | 1336.2 | 0.12 | 5.9 | PASS (sha256) |
| gzip 487.40.2 -9 | 1 | 41,036,094 | 4.065x | 56.0529 | 5.5 | 21.36 | 1.4 | 792.3 | 0.18 | 1.2 | PASS (sha256) |
| bedtools 2.31.1 merge | 1 | 134,178,561 | 1.243x | 183.2800 | 27.9 | 2.40 | 3.2 | - | 0.00 | - | PASS (exit-code) |
| bedtools 2.31.1 sort | 1 | 166,794,900 | 1.000x | 227.8320 | 69.9 | 2.38 | 1753.4 | - | 0.00 | - | PASS (line-multiset-sha256) |


**Findings.**
- **GIAB HG001 happy VCF** (1,160,380,574 raw B, 5,856,769 records): ONTZ VCF1 28,733,103 B (39.25
  bits/record) < zstd -19 -T4 66,491,739 < bgzip 90,302,885 < gzip 92,187,037 < distributed BGZF
  102,304,634. ONTZ VCF1 is **-56.8% vs zstd -19, -68.2% vs bgzip, -71.9% vs distributed BGZF**; enc
  267.8 MB/s 4T (80.9 1T), dec 407.0 MB/s 4T (94.4 1T). Sibling VCF2 (verified): 20,911,944 B
  single-block (-27.2% vs VCF1), 21,191,688 B at 32 MiB blocks (-26.25%).
- **GIAB happy BED5** (166,794,900 raw B, 5,856,769 records): zstd -19 31,688,298 (43.28 bits/record) <
  bgzip 33,064,966 < gzip 41,036,094; bedtools merge 134,178,561; bedtools sort 166,794,900 (transform,
  same lines reordered). Sibling BEDZ (verified): 11,339,335 B (**-64.2% vs zstd -19, -72.4% vs gzip**).
- **GRCh38 tandem-repeat BED3** (7,594,623 raw B, 318,457 intervals): zstd -22 1,668,686 < zstd -19
  1,668,973 < bgzip 1,872,615 < gzip 2,518,795. Sibling BEDZ: 964,933 B (-42.2% vs zstd -19).
- **ONT pileup BED.gz** (417,539,127 raw B, 5,237,433 lines, 18 cols; 55,948,955 B BGZF): zstd -19
  38,688,528 (59.10 bits/record) < bgzip 46,429,258 < gzip 53,898,405 < bedtools merge 62,829,257 <
  bedtools sort 417,539,127. Sibling BEDZ: 10,527,309 B (**-72.8% vs zstd -19, -81.2% vs distributed
  BGZF**).
- **HG002 v4.2.1 benchmark BED3** (11,494,021 raw B, 481,622 regions): zstd -19 2,396,140 < bgzip
  2,965,906 < gzip 3,807,991. Sibling BEDZ: 1,639,132 B (-31.6% vs zstd -19).
- `bedtools sort`/`merge` are transform baselines, not compressors: `sort` output is the same lines
  reordered (verified by line-multiset SHA-256), `merge` output is merged intervals.

### FAST5 / SLOW5 / BLOW5

### fast5-slow5 — fast5_real: PAF27096 multi-read FAST5 v2.2 (4000 reads, VBZ)

| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| slow5tools 1.5.0 f2s zstd+ex-zd 4p | 4 | 97,463,774 | 2.977x | 5.3739 | 119.0 | 1.22 | 44.1 | 25.3 | 34.50 | 633.1 | PASS (s2f+signal-sha256+quickcheck) |
| slow5tools 1.5.0 f2s zstd+svb-zd 4p | 4 | 97,491,274 | 2.977x | 5.3754 | 307.0 | 0.93 | 44.6 | 23.3 | 42.08 | 355.3 | PASS (s2f+signal-sha256+quickcheck) |
| slow5tools 1.5.0 f2s zstd+svb-zd 1p | 1 | 97,491,274 | 2.977x | 5.3754 | 96.1 | 1.17 | 43.8 | 57.5 | 5.03 | 737.3 | PASS (s2f+signal-sha256+quickcheck) |
| slow5tools 1.5.0 view zstd+svb-zd 1T | 1 | 97,491,274 | 2.977x | 5.3754 | - | 0.00 | - | 54.4 | 5.16 | 467.2 | PASS (see slow5-f2s row) |
| slow5tools 1.5.0 view zstd+svb-zd 4T | 4 | 97,491,274 | 2.977x | 5.3754 | - | 0.00 | - | 24.1 | 42.29 | 729.5 | PASS (see slow5-f2s row) |
| slow5tools 1.5.0 view zstd+svb-zd 8T | 8 | 97,491,274 | 2.977x | 5.3754 | - | 0.00 | - | 20.2 | 78.72 | 438.1 | PASS (see slow5-f2s row) |
| slow5tools 1.5.0 f2s zlib+svb-zd 4p | 4 | 103,360,059 | 2.808x | 5.6990 | 45.9 | 4.32 | 44.3 | 24.9 | 36.92 | 541.0 | PASS (s2f+signal-sha256+quickcheck) |
| h5py 3.16.0 (HDF5 VBZ plugin) | 1 | 149,411,680 | 1.942x | 8.2382 | - | 0.00 | - | 155.3 | 1.00 | 205.3 | PASS (signal-sha256) |

### fast5-slow5 — fast5_chrom: chrom_acc_576 derived multi-read FAST5 (966 reads, VBZ)

| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| slow5tools 1.5.0 f2s zstd+ex-zd 4p | 4 | 239,598,232 | 2.360x | 6.7790 | 295.2 | 1.52 | 94.3 | 26.7 | 36.84 | 1414.7 | PASS (s2f+signal-sha256+quickcheck) |
| slow5tools 1.5.0 f2s zstd+svb-zd 4p | 4 | 245,909,207 | 2.300x | 6.9576 | 214.5 | 1.95 | 118.8 | 25.2 | 42.83 | 1035.8 | PASS (s2f+signal-sha256+quickcheck) |
| slow5tools 1.5.0 f2s zstd+svb-zd 1p | 1 | 245,909,207 | 2.300x | 6.9576 | 215.7 | 1.76 | 119.1 | 27.5 | 12.36 | 1502.7 | PASS (s2f+signal-sha256+quickcheck) |
| slow5tools 1.5.0 view zstd+svb-zd 1T | 1 | 245,909,207 | 2.300x | 6.9576 | - | 0.00 | - | 30.3 | 12.34 | 1305.8 | PASS (see slow5-f2s row) |
| slow5tools 1.5.0 view zstd+svb-zd 4T | 4 | 245,909,207 | 2.300x | 6.9576 | - | 0.00 | - | 29.4 | 47.48 | 1558.7 | PASS (see slow5-f2s row) |
| slow5tools 1.5.0 view zstd+svb-zd 8T | 8 | 245,909,207 | 2.300x | 6.9576 | - | 0.00 | - | 27.1 | 67.18 | 1625.7 | PASS (see slow5-f2s row) |
| slow5tools 1.5.0 f2s zlib+svb-zd 4p | 4 | 248,059,279 | 2.280x | 7.0184 | 26.1 | 11.95 | 118.9 | 28.4 | 41.09 | 1523.3 | PASS (s2f+signal-sha256+quickcheck) |
| h5py 3.16.0 (HDF5 VBZ plugin) | 1 | 264,721,243 | 2.136x | 7.4898 | - | 0.00 | - | 332.4 | 1.24 | 112.8 | PASS (signal-sha256) |
| h5repack 2.3.1 SHUF+GZIP=9 | 1 | 306,769,640 | 1.843x | 8.6795 | 4.1 | 83.47 | 186.7 | 149.6 | 2.49 | 110.6 | PASS (signal-sha256) |
| h5repack 2.3.1 GZIP=9 | 1 | 366,691,996 | 1.542x | 10.3749 | 21.7 | 22.63 | 188.1 | 188.0 | 2.63 | 110.7 | PASS (signal-sha256) |

### wave4 — pod5_hg002: HG002 R10.4.1 SUP POD5 (2,027 reads)

| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| FLAC 1.5.0 -8 | 1 | 474,217,583 | 2.335x | 6.8522 | 131.6 | 8.36 | 2.6 | 704.3 | 1.56 | 2.4 | PASS (sha256) |
| POD5 VBZ (pod5-python 0.3.49) | 1 | 478,084,019 | 2.316x | 6.9081 | 604.2 | 1.83 | 1751.8 | 527.8 | 2.09 | 1751.8 | PASS (sha256) |
| ONTZ pod5 (SCM3) 8M 4T | 4 | 480,002,959 | 2.307x | 6.9358 | 512.1 | 2.15 | 471.9 | 6503.9 | 0.27 | 532.2 | PASS (sha256) |
| ONTZ pod5 (SCM3) 64M 4T | 4 | 480,002,959 | 2.307x | 6.9358 | 513.5 | 2.14 | 472.2 | 6486.6 | 0.27 | 532.0 | PASS (sha256) |

### wave4 — bam_tb: ONT M. tuberculosis aligned BAM (119,861 records)

| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| samtools 1.25 CRAM v3.1 level 9 1T | 1 | 68,738,570 | 3.347x | 4.4373 | 64.2 | 3.58 | 193.1 | 487.4 | 0.47 | 73.3 | PASS (sam_canonical_sha256(tags sorted)+quickcheck) |
| samtools 1.25 CRAM v3.1 level 9 4T | 4 | 68,739,936 | 3.347x | 4.4373 | 159.3 | 4.31 | 445.0 | 1144.8 | 0.57 | 255.6 | PASS (sam_canonical_sha256(tags sorted)+quickcheck) |
| samtools 1.25 CRAM v3.1 default 1T | 1 | 68,955,561 | 3.336x | 4.4513 | 186.0 | 1.23 | 173.4 | 484.7 | 0.47 | 73.3 | PASS (sam_canonical_sha256(tags sorted)+quickcheck) |
| ONTZ bam (BAMZ v1 rANS) --ref 1T | 1 | 72,148,027 | 3.189x | 4.6573 | 73.1 | 3.11 | 190.5 | 225.0 | 1.01 | 175.3 | PASS (sha256) |
| ONTZ bam (BAMZ v1 rANS) --ref 4T | 4 | 72,148,027 | 3.189x | 4.6573 | 206.3 | 3.35 | 537.5 | 657.2 | 1.08 | 603.1 | PASS (sha256) |
| ONTZ bam (BAMZ v1 rANS) no-ref 4T | 4 | 78,225,045 | 2.941x | 5.0496 | 35.7 | 21.43 | 1000.4 | 1001.7 | 0.71 | 470.9 | PASS (sha256) |
| zstd 1.6.0 -19 -T1 | 1 | 94,190,461 | 2.442x | 6.0802 | 2.7 | 84.70 | 236.0 | 862.5 | 0.27 | 12.3 | PASS (sha256) |
| gzip 487.40.2 -9 | 1 | 111,622,831 | 2.061x | 7.2055 | 33.4 | 6.87 | 1.4 | 635.4 | 0.35 | 1.2 | PASS (sha256) |
| samtools 1.25 BGZF level 9 1T | 1 | 113,257,992 | 2.031x | 7.3111 | 20.3 | 11.28 | 8.1 | 569.8 | 0.39 | 6.5 | PASS (sam_sha256+quickcheck) |

### wave4 — cram_v30: genuine ONT CRAM v3.0 demo_haplotagged (5,318 records)

| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| CRAM v3.0 -> BAM -> CRAM v3.1 L9 1T | 1 | 37,205,104 | 4.391x | 55968.5656 | 42.3 | 3.85 | 409.9 | 110.2 | 1.47 | 339.4 | PASS (sam_sha256) |
| CRAM as-distributed (v30) decode 1T | 1 | 37,771,468 | 4.325x | 56820.5611 | - | 0.00 | - | 376.7 | 0.42 | 339.8 | PASS (sam_sha256+quickcheck) |

### wave4 — cram_v31_tumor: derived CRAM v3.1 demo_tumor (14,990 records)

| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| CRAM as-distributed (v31tumor) decode 1T | 1 | 110,193,369 | 4.558x | 58809.0028 | - | 0.00 | - | 689.5 | 0.70 | 223.0 | PASS (sam_sha256+quickcheck) |

### wave4 — bed_pileup: ONT pileup BED.gz PBA15156 (5,237,433 lines, 18 cols)

| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| zstd 1.6.0 -19 -T1 | 1 | 38,688,528 | 10.792x | 59.0954 | 2.8 | 149.67 | 214.5 | 1727.4 | 0.24 | 12.3 | PASS (sha256) |
| bgzip 1.25 -l 9 | 1 | 46,429,258 | 8.993x | 70.9191 | 18.7 | 22.27 | 8.0 | 2672.6 | 0.14 | 5.9 | PASS (sha256) |
| bgzip 1.25 -@ 4 -l 9 | 4 | 46,429,258 | 8.993x | 70.9191 | 70.9 | 23.64 | 15.5 | 2524.4 | 0.15 | 5.9 | PASS (sha256) |
| gzip 487.40.2 -9 | 1 | 53,898,405 | 7.747x | 82.3280 | 14.2 | 29.45 | 1.4 | 2336.6 | 0.16 | 1.2 | PASS (sha256) |
| bedtools 2.31.1 merge | 1 | 62,829,257 | 6.646x | 95.9695 | 163.9 | 2.53 | 3.0 | - | 0.00 | - | PASS (exit-code) |
| bedtools 2.31.1 sort | 1 | 417,539,127 | 1.000x | 637.7768 | 67.0 | 6.22 | 3444.7 | - | 0.00 | - | PASS (line-multiset-sha256) |

### wave4 — bed_hg002: GIAB HG002 v4.2.1 benchmark BED3 (481,622 regions)

| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| zstd 1.6.0 -19 -T1 | 1 | 2,396,140 | 4.797x | 39.8012 | 2.8 | 4.03 | 96.7 | 460.9 | 0.01 | 12.3 | PASS (sha256) |
| bgzip 1.25 -l 9 | 1 | 2,965,906 | 3.875x | 49.2653 | 23.0 | 0.48 | 7.7 | 449.6 | 0.01 | 5.9 | PASS (sha256) |
| bgzip 1.25 -@ 4 -l 9 | 4 | 2,965,906 | 3.875x | 49.2653 | 77.6 | 0.51 | 15.0 | 356.4 | 0.01 | 6.0 | PASS (sha256) |
| gzip 487.40.2 -9 | 1 | 3,807,991 | 3.018x | 63.2528 | 10.2 | 1.11 | 1.4 | 395.2 | 0.01 | 1.2 | PASS (sha256) |
| bedtools 2.31.1 sort | 1 | 11,494,021 | 1.000x | 190.9219 | 52.9 | 0.20 | 126.6 | - | 0.00 | - | PASS (line-multiset-sha256) |
| bedtools 2.31.1 merge | 1 | 11,494,021 | 1.000x | 190.9219 | 72.2 | 0.14 | 2.9 | - | 0.00 | - | PASS (exit-code) |

### wave4 — blow5_uhr: UHR RNA004 BLOW5 v0.2.0 (20,000 reads, zlib+svb-zd)

| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| slow5tools 1.5.0 view BLOW5->BLOW5 zstd+ex-zd 4T | 4 | 697,617,910 | 2.215x | 7.2247 | 1288.6 | 3.90 | 321.2 | 26.1 | 236.47 | 1332.8 | PASS (s2f+per-read-signal-sha256-set+quickcheck) |
| slow5tools 1.5.0 view BLOW5->BLOW5 zstd+svb-zd 4T | 4 | 714,740,307 | 2.162x | 7.4020 | 1375.5 | 3.72 | 372.9 | 25.9 | 238.36 | 1325.9 | PASS (s2f+per-read-signal-sha256-set+quickcheck) |
| slow5tools 1.5.0 view zlib+svb-zd 1T | 1 | 719,411,836 | 2.148x | 7.4504 | - | 0.00 | - | 57.1 | 26.99 | 1874.0 | PASS (see slow5-uhr-s2f) |
| slow5tools 1.5.0 view zlib+svb-zd 4T | 4 | 719,411,836 | 2.148x | 7.4504 | - | 0.00 | - | 26.1 | 235.61 | 1338.7 | PASS (see slow5-uhr-s2f) |
| slow5tools 1.5.0 view zlib+svb-zd 8T | 8 | 719,411,836 | 2.148x | 7.4504 | - | 0.00 | - | 20.0 | 610.75 | 1234.8 | PASS (see slow5-uhr-s2f) |
| slow5tools 1.5.0 s2f BLOW5->FAST5 1T | 1 | 719,411,836 | 2.148x | 7.4504 | - | 0.00 | - | 84.2 | 18.10 | 120.7 | PASS (s2f+per-read-signal-sha256-set(pyslow5 ref)+quickcheck) |

### wave4 — fast5_real: PAF27096 multi-read FAST5 v2.2 (4000 reads, VBZ)

| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| ont_fast5_api 4.1.3 fast5_subset 4T (6 reads) | 4 | 248,838 | 1166.157x | 0.0137 | 2029.7 | 0.14 | 56.7 | - | 0.00 | - | PASS (per-read-signal-sha256-subset) |
| ont_fast5_api 4.1.3 single_to_multi_fast5 4T | 4 | 132,392,014 | 2.192x | 7.2998 | 112.9 | 3.06 | 81.3 | - | 0.00 | - | PASS (per-read-signal-sha256) |
| ont_fast5_api 4.1.3 multi_to_single_fast5 4T | 4 | 161,980,214 | 1.791x | 8.9312 | 180.8 | 2.07 | 365.1 | - | 0.00 | - | PASS (per-read-signal-sha256) |


**Findings.**
- **Real multi-read FAST5 PAF27096** (149,411,680 B file, 4000 reads, 290,184,188 raw signal B,
  145,092,094 samples): slow5tools f2s zstd+ex-zd 97,463,774 B (5.3739 b/sample) < zstd+svb-zd
  97,491,274 (5.3754) < zlib+svb-zd 103,360,059 (5.6990). f2s enc 307 MB/s (4p zstd+svb-zd), 119 MB/s
  (ex-zd), 45.9 MB/s (zlib); decode via s2f 57.5 MB/s 1T. `slow5tools view` (BLOW5→SLOW5 ASCII) is
  formatting-bound: 54.4 MB/s 1T, 24.1 MB/s 4T, 20.2 MB/s 8T (more threads is slower).
- **Derived chrom FAST5** (264,721,243 B file, 966 reads, 565,506,140 raw signal B): slow5tools f2s
  zstd+ex-zd 239,598,232 (6.7790) < zstd+svb-zd 245,909,207 (6.9576) < zlib+svb-zd 248,059,279 <
  h5repack SHUF+GZIP=9 306,769,640 < h5repack GZIP=9 366,691,996. **slow5tools ex-zd is -2.57% vs
  svb-zd and -16.0% vs h5repack SHUF+GZIP=9**; h5repack GZIP=9 is +49% vs svb-zd. f2s enc 295 MB/s
  (ex-zd), 214.5 MB/s (svb-zd), 26.1 MB/s (zlib); s2f dec 25–28 MB/s.
- **Real BLOW5 uhr_rna004_20k** (719,411,836 B file, 20,000 reads, 772,479,808 samples, 1,544,959,616
  raw signal B): slow5tools view recompress zstd+ex-zd 697,617,910 (7.2247 b/sample) < zstd+svb-zd
  714,740,307 (7.4020) < input zlib+svb-zd 719,411,836 (7.4504). Recompress enc 1288–1375 MB/s (fast
  path: record compression zlib→zstd, signal blocks copied/recompressed); view decode 26 MB/s 4T
  (57.1 1T, 20.0 8T — ASCII-bound); s2f 84.2 MB/s 1T → 1,141,239,462 B FAST5. `pyslow5` in
  `venv-fast5` is built without zstd support, so recompressed BLOW5 verification uses slow5tools s2f →
  FAST5 per-read signal SHA-256 set + quickcheck.
- **ont_fast5_api 4.1.3 on PAF FAST5**: `multi_to_single_fast5` 4T → 4000 files, 161,980,214 B
  (8.9312 b/sample, +8.4% vs original FAST5), enc 180.8 MB/s, 4000/4000 reads match;
  `single_to_multi_fast5` 4T → 132,392,014 B (7.2998 b/sample, -11.4% vs original), enc 112.9 MB/s,
  4000/4000 reads match; `fast5_subset` 4T (6 reads) → 248,838 B at 2029.7 MB/s (ratio vs full corpus
  is not meaningful).
- Sibling F5Z1/B5Z1 prototypes (verified): F5Z1 byte-exact FAST5 98,409,089 B on PAF (+0.94% vs
  slow5tools BLOW5), 2,160,948 B on `fast5_pass_pag25415_549.fast5`, 6,856,184 B on
  `fast5_pass_far58230_5533.fast5`; B5Z1 92,614,014 B on derived PAF BLOW5 (-5.00% vs slow5tools
  zstd+svb-zd), 657,642 B on `example3.blow5`. slow5tools refuses 3/15 small FAST5 fixtures
  (`R7_1.fast5`, `compress_fast5.fast5`, `pore_set.fast5`) — verified by `cmd_rc` claims.

### Random access

| Kind | Corpus | Region / query | Tool | Wall ms | CPU ms | RSS MiB | Output bytes | Speedup vs full |
|---|---|---|---|---:|---:|---:|---:|---:|
| cram-vs-bam | bam_tumor | chr20:1000000-2000000 | cram (109,820,201 B) | 21.4 | 14.5 | 15.1 | 3 | 1.7x |
| cram-vs-bam | bam_tumor | chr20:1000000-2000000 | bam (207,601,904 B) | 12.2 | 9.7 | 6.6 | 3 | 61.8x |
| cram-vs-bam | bam_tumor | chr20:10000000-11000000 | cram (109,820,201 B) | 18.3 | 13.2 | 15.2 | 3 | 2.0x |
| cram-vs-bam | bam_tumor | chr20:10000000-11000000 | bam (207,601,904 B) | 13.2 | 9.3 | 6.6 | 3 | 56.8x |
| cram-vs-bam | bam_tumor | chr20:30000000-31000000 | cram (109,820,201 B) | 21.8 | 18.7 | 15.0 | 3 | 1.6x |
| cram-vs-bam | bam_tumor | chr20:30000000-31000000 | bam (207,601,904 B) | 9.2 | 5.7 | 6.6 | 3 | 81.5x |
| cram-vs-bam | bam_normal | chr20:1000000-2000000 | cram (48,047,006 B) | 13.4 | 9.0 | 10.2 | 2 | 1.9x |
| cram-vs-bam | bam_normal | chr20:1000000-2000000 | bam (90,012,452 B) | 21.3 | 10.2 | 6.3 | 0 | 13.7x |
| cram-vs-bam | bam_normal | chr20:10000000-11000000 | cram (48,047,006 B) | 15.5 | 11.8 | 10.2 | 2 | 1.7x |
| cram-vs-bam | bam_normal | chr20:10000000-11000000 | bam (90,012,452 B) | 12.7 | 8.3 | 6.3 | 0 | 22.9x |
| cram-vs-bam | bam_demo | chr20:1000000-2000000 | cram (53,694,961 B) | 20.0 | 15.6 | 17.3 | 2 | 1.2x |
| cram-vs-bam | bam_demo | chr20:1000000-2000000 | bam (69,977,139 B) | 27.9 | 21.3 | 7.4 | 2 | 8.1x |
| cram-vs-bam | bam_demo | chr6:1000000-2000000 | cram (53,694,961 B) | 21.1 | 15.8 | 18.4 | 2 | 1.1x |
| cram-vs-bam | bam_demo | chr6:1000000-2000000 | bam (69,977,139 B) | 27.4 | 23.5 | 7.4 | 2 | 8.3x |
| blow5-index-get | fast5_chrom | 6 read ids | get (indexed) | 12.2 | 9.0 | 2.2 | 0 | 1361.3x |
| blow5-index-get | fast5_chrom | 6 read ids | get (no index) | 8.2 | 5.7 | 2.2 | 0 | 1361.3x |
| blow5-index-get | fast5_chrom | 6 read ids | view full | 16648.0 | 11893.1 | 982.9 | None | 1361.3x |
| bed-tabix | bed_giab | chr20:1000000-2000000 | tabix (33,064,966 B gz, 1,471,670 B tbi) | 22.8 | 16.4 | 17.6 | 65987 | 6.7x |
| bed-tabix | bed_giab | chr1:1000000-2000000 | tabix (33,064,966 B gz, 1,471,670 B tbi) | 23.8 | 20.1 | 17.6 | 54043 | 6.4x |
| bed-tabix | bed_trf | chr1:1000000-2000000 | tabix (1,872,615 B gz, 816,599 B tbi) | 17.2 | 13.8 | 14.7 | 7623 | 0.8x |
| bed-tabix | bed_trf | chr20:1000000-2000000 | tabix (1,872,615 B gz, 816,599 B tbi) | 21.5 | 18.3 | 15.1 | 1606 | 0.6x |
| vcf-tabix | vcf_giab | chr20:1000000-2000000 | tabix (102,304,634 B gz, 1,570,881 B tbi) | 25.3 | 21.8 | 18.3 | 510648 | 15.8x |
| vcf-tabix | vcf_giab | chr1:1000000-2000000 | tabix (102,304,634 B gz, 1,570,881 B tbi) | 24.9 | 19.1 | 17.9 | 396543 | 16.0x |

**Findings.**
- **CRAM vs BAM region queries** (1–10 Mb regions): absolute latencies are comparable — CRAM 13.4–21.8 ms
  vs BAM 9.2–27.9 ms. The `speedup vs full` column is not comparable across formats: `samtools view -c`
  on CRAM completes a full scan in 24–36 ms (fast record-count path) vs 226–751 ms for BAM, so CRAM's
  query/full ratio is only 1.1–2.0x while BAM's is 8–82x. CRAM region queries pay reference decode
  overhead; BAM queries are pure BGZF seeks.
- **BLOW5 index + get** (6 read ids from the 966-read chrom BLOW5): 12.2 ms with index (52,236 B index)
  vs 8.2 ms without index vs 16,648 ms full `view` → **1361x faster than full decode**; on a 966-read
  file the index is not needed for 6 reads (no-index scan is slightly faster), but it bounds random
  access on large files.
- **BED.gz + tabix**: GIAB BED5 22.8–23.8 ms vs 153 ms full scan (6.4–6.7x); TRF BED3 17.2–21.5 ms vs
  13 ms full scan (0.6–0.8x — small file, tabix startup dominates). **VCF.gz + tabix**: 24.9–25.3 ms vs
  400 ms full scan (15.8–16.0x).

### Multithread scaling

| Codec / corpus | 1T enc | 2T enc | 4T enc | 8T enc | 1T dec | 4T dec | 8T dec |
|---|---:|---:|---:|---:|---:|---:|---:|
| ONTZ bam tumor (MB/s) | 35.0 | — | 105.8 (3.0x) | — | 156.1 | 425.9 (2.7x) | — |
| ONTZ bam normal (MB/s) | 17.0 | — | 41.3 (2.4x) | — | 67.5 | 129.4 (1.9x) | — |
| ONTZ bam demo (MB/s) | 18.6 | — | 44.5 (2.4x) | — | 42.8 | 75.2 (1.8x) | — |
| ONTZ bam TB (MB/s) | 73.1 | — | 206.3 (2.8x) | — | 225.0 | 657.2 (2.9x) | — |
| ONTZ pod5 chrom 8M (MB/s) | 9.1 | — | 36.8 (4.0x) | — | 71.8 | 205.2 (2.9x) | — |
| ONTZ pod5 plasmid 8M (MB/s) | 27.6 | — | 51.6 (1.9x) | — | 138.3 | 263.7 (1.9x) | — |
| ONTZ signal ONTR stdin (MB/s) | 86.2 | — | 86.9 (1.0x) | — | 90.2 | 85.8 (1.0x) | — |
| ONTZ FQZ1 gm (MB/s) | 155.6 | — | 307.1 (2.0x) | — | 427.3 | 847.2 (2.0x) | — |
| ONTZ FQZ1 zymo (MB/s) | 123.4 | — | 221.1 (1.8x) | — | 334.9 | 628.9 (1.9x) | — |
| ONTZ FQZ1 16S (MB/s) | 172.7 | — | 331.2 (1.9x) | — | 489.9 | 921.5 (1.9x) | — |
| ONTZ VCF1 GIAB (MB/s) | 80.9 | — | 267.8 (3.3x) | — | 94.4 | 407.0 (4.3x) | — |
| CRAM L9 tumor (MB/s) | 26.2 | 29.8 | 72.1 | 102.9 (3.9x) | 207.2 | 680.7 | 1626.2 (7.8x) |
| CRAM L9 demo (MB/s) | 29.1 | 33.6 | 64.5 | 78.2 (2.7x) | 259.2 | 466.2 | 413.6 (1.6x) |
| bgzip -l 9 signal (MB/s) | 24.7 | — | 99.5 (4.0x) | — | 725.0 | 717.8 | — |
| bgzip -l 9 gm (MB/s) | 10.0 | — | 20.8 (2.1x) | — | 655.3 | 632.8 | — |
| bgzip -l 9 zymo (MB/s) | 8.3 | — | 57.7 (7.0x) | — | 880.6 | 852.8 | — |
| bgzip -l 9 16S (MB/s) | 13.8 | — | 59.0 (4.3x) | — | 793.9 | 764.2 | — |
| bgzip -l 9 BED giab (MB/s) | 12.8 | — | 44.4 (3.5x) | — | 1422.5 | 1336.2 | — |
| bgzip -l 9 pileup (MB/s) | 18.7 | — | 70.9 (3.8x) | — | 2672.6 | 2524.4 | — |
| zstd -19 signal (MB/s) | 1.3 | — | 3.8 (2.9x) | — | 236.7 | 415.0 | — |
| zstd -19 gm (MB/s) | 1.0 | — | 3.7 (3.7x) | — | 708.6 | 616.4 | — |
| slow5tools view real FAST5 (MB/s) | 54.4 | — | 24.1 | 20.2 | — | — | — |
| slow5tools view uhr BLOW5 (MB/s) | 57.1 | — | 26.1 | 20.0 | — | — | — |
| slow5tools f2s real FAST5 (MB/s) | 96.1 | — | 307.0 (3.2x) | — | — | — | — |

**Findings.** ONTZ bam scales 2.4–3.0x on 4T; ONTZ pod5 8M scales 4.0x on chrom but only 1.9x on
plasmid (larger reads, fewer blocks); ONTZ FQZ1 scales ~2x on 4T; ONTZ VCF1 scales 3.3x enc / 4.3x dec.
ONTZ signal on ONTR via stdin does not scale (see signal findings; file input 4T is 2.0x). CRAM L9
scales 3.9x enc / 7.8x dec at 8T on tumor and shrinks 0.06–3.1% with more threads. `slow5tools view`
gets *slower* with more threads (ASCII output serialization); `slow5tools f2s` scales 3.2x on 4p.

## Independent verification

`experiments/bench-wave4/verify_claims.py` re-derives every headline number from scratch, outside the
benchmark harness, and compares it with the claim's expected bytes/SHA-256. Claims live in three
manifests under `experiments/bench-wave4/claims/`:

| manifest | claims | what it checks | PASS | FAIL |
|---|---:|---|---:|---:|
| `baselines.json` | 29 | Wave 1–3 baseline numbers from `docs/BENCHMARKS.md`, `docs/benchmarks/specialized_baselines.md`, `docs/DATASETS.md` | 27 | 2 |
| `wave4_siblings.json` | 62 | sibling Wave 4 reports (CORPUS, AUDIT, FAST5-SLOW5, SIG-RESEARCH, FQZ6, VCF-BED, BAM-CRAM, PLATFORM, CORPUS-DEDUP) | 61 | 1 |
| `competitors.json` | 154 | 137 reuse cross-checks against `results/wave4_results.json` + 17 independent re-runs | 154 | 0 |
| **total** | **245** | | **242** | **3** |

Verification kinds: `reuse` (153), `file` (26), `pipe` (20), `cmd_roundtrip` (11), `file_roundtrip` (8),
`stream` (7), `vbz` (3), `ontz_pod5` (3), `fast5_out_signal` (3), `cmd_rc` (3), `slow5_out_signal` (2),
`slow5_signal` (2), `fast5_signal` (2), `hash` (1), `cmd_size` (1). Full per-claim output (expected,
actual, delta, elapsed, argv) is in `results/verification.json`; the console log is `results/verify.log`.

### What passed

- **Corpus integrity** — all 26 `file` claims: SHA-256 and byte counts for the Wave 1–4 inputs
  (e.g. `uhr_rna004_20k.blow5` 719,411,836 B, `hg002_paw71238_10.pod5` 479,362,680 B,
  `PAF27096_pass_d9de0dac_0.fast5` 149,411,680 B, `demo_tumor.bam` 207,601,904 B,
  `giab_hg001_happy.vcf.gz` 102,304,634 B, `chrom_acc_576.pod5` 245,311,232 B).
- **Signal / POD5 / FASTQ / BAM / VCF baselines** — FLAC -8 59,259,707 B, zstd -19 72,118,275 B,
  zstd -22 71,042,005 B, gzip -9 85,876,641 B, bgzip -l 9 84,730,503 B; VBZ chrom 244,780,185 B,
  plasmid 553,997,927 B; SPRING gm 85,078,528 B; CoLoRd gm 90,024,187 B (±11 B tolerance);
  ONTZ SCM3 64M signal 56,092,001 B; ONTZ POD5 8M chrom 230,175,242 B, plasmid 511,722,541 B;
  ONTZ bam tumor 109,754,801 B, normal 48,523,856 B; ONTZ VCF 28,733,103 B; CRAM v3.1 L9
  tumor/normal/demo 109,816,434 / 48,047,063 / 53,724,918 B (±500 B header tolerance).
- **Sibling claims** — F5Z1 PAF 98,409,089 B, B5Z1 PAF 92,614,014 B, F5Z1 pag25415 2,160,948 B,
  F5Z1 far58230 6,856,184 B, B5Z1 example3 657,642 B (all byte-exact round-trip); gzip -9 PAF
  99,742,985 B; zstd -19 PAF 98,152,265 B; slow5tools f2s PAF zstd+svb-zd 97,491,274 B and
  zlib+svb-zd 103,360,059 B; slow5tools refuses R7_1 / compress_fast5 / pore_set (rc 1);
  FQZ6 containers 77,691,641 / 158,086,592 / 290,276,587 B and 16S 64M 19,412,133 B; BEDZ giab
  11,339,335 B, pileup 10,527,309 B, hg002 1,639,132 B, trf 964,933 B; VCF2 single-block GIAB
  20,911,952 B; CRAM prototype demo L6 40,632,608 B; samtools CRAM v3.1 L9/default tumor, normal,
  demo within ±500 B; platform signal balanced 56,307,718 B and VCF max 28,695,221 B.
- **CORPUS-DEDUP report** (landed 00:36, still finalizing with placeholders): 6 input file hashes
  (chr20.fna 65,518,244 B, demo.fasta 238,627,688 B, plasmid_basecalls.fastq 15,383,355 B,
  tb_nc000962.3.fasta 4,474,618 B, hg002_sup_wf_sv.vcf.gz 44,040,868 B,
  hg002_sv_tier1_v0.6.vcf.gz 25,738,211 B) and 3 per-file ONTZ reuse cross-checks (demo.bam BAMZ v2
  35,435,672 B; zymo FQZ5 168,120,059 B; plasmid POD5 511,722,541 B) PASS. The 1,844,389,485 B
  `corpus_best.ontc` archive was not retained on disk, so its size is not independently verified.
- **Independent re-runs** — 17 claims in `competitors.json` re-execute the competitor command
  (zstd, gzip, bgzip, FLAC, samtools CRAM, slow5tools f2s, ONTZ pod5/bam/vcf) and check bytes +
  round-trip SHA-256; all pass, including `ind-slow5-f2s-real-zstd-svbzd` (97,491,274 B, 4000 reads,
  signal SHA-256 `663fb134…`) and `ind-slow5-f2s-chrom-zstd-svbzd` (245,909,207 B, 966 reads,
  `e788da64…`) verified by `slow5tools s2f` → FAST5 → h5py signal hash, and
  `ind-zstd-ultra22-paf-fast5` (98,168,944 B, true level 22).

### The three FAILs (documented findings)

| claim | expected | actual | delta | round-trip | explanation |
|---|---:|---:|---:|---|---|
| `ontz-bam-ref-demo` | 38,859,980 | 39,582,837 | +722,857 | ok | `docs/BENCHMARKS.md` stale number for ONTZ bam on `demo.bam`; the AUDIT report's 39,582,837 B is the reproducible value. |
| `ontz-fqz4-64m-gm` | 82,311,743 | 85,626,905 | +3,315,162 | ok | `docs/BENCHMARKS.md` stale number for ONTZ FQZ4 64M on `gm24631_271.fastq.gz`; the AUDIT report's 85,626,905 B is reproducible. |
| `fqz6-zymo-64m` | 15,344,484 | 15,344,513 | +29 | ok | Sibling FQZ6 report table value is 29 B below the reproducible archive; decoded SHA-256 matches (`f2bd59fa…`), raw 67,112,150 B. |

The first two are stale documentation claims, not codec regressions: both round-trip byte-exactly and
match the AUDIT report's corrected values (`audit-bam-demo-actual`, `audit-fqz4-v2-64m-gm` PASS).
The third is a 0.0002% table typo in the sibling FQZ6 report.

### Discrepancies resolved during verification

- **`zstd -22` on PAF FAST5** — the FAST5-SLOW5 report lists 98,152,265 B for both `zstd -19` and
  `zstd -22`. That is correct for `zstd -22` as written: without `--ultra`, zstd clamps level 22 to
  19. True level 22 (`zstd --ultra -22 -T1`) gives 98,168,944 B (+16,679 B, +0.017%).
- **VCF2 single-block GIAB** — the report states 20,911,944 B payload and 20,911,952 B framed; the
  CLI emits the framed stream (8-byte prefix + payload), so the claim expects 20,911,952 B.
- **CRAM prototype demo L6** — the report's 40,632,608 B uses the CLI defaults
  (`max_records=2000`, `max_bases=20000000`). Larger block limits change slice boundaries:
  40,682,414 B at 100k records / 20M bases and 40,721,206 B at 100k records / 1e9 bases.
- **`ind-bed-zstd19-pileup`** — the first full verification run produced a truncated stream
  (32,387,072 B, decode SHA mismatch) after 317.6 s; two subsequent runs (suite 149.6 s, re-verify
  417.7 s) both produced 38,688,528 B with byte-exact round-trip. The first result was a transient
  pipeline failure, not a codec difference; the claim now passes.
- **slow5tools f2s round-trip** — pyslow5 in `venv-fast5` is built without zstd, so the first run
  could not read the zstd BLOW5 back. The verifier now decodes with `slow5tools s2f` → FAST5 and
  hashes the signal with h5py; both f2s claims pass with matching signal SHA-256 and read counts.
- **Re-verification** — the fixed claims, the new `ind-zstd-ultra22-paf-fast5` claim, and the
  CORPUS-DEDUP claims were re-run with `verify_claims.py --only '…' --merge --out
  results/verification.json`; the merged file has 245 claims, 242 PASS, 3 FAIL (the documented
  findings above).


## Failed / rejected experiments (recorded)

- **slow5tools 1.5.0 refuses 3/15 small FAST5 fixtures** (`R7_1.fast5` old format,
  `compress_fast5.fast5` corrupt `Raw/end_reason` datatype, `pore_set.fast5` unexpected `pore_type`)
  and needs `HDF5_PLUGIN_PATH` for VBZ FAST5. Verified by `verify_claims.py` (`cmd_rc` claims).
- **slow5tools built against HDF5 2.3.1 cannot load the ONT VBZ plugin** (ABI mismatch); rebuilt
  against HDF5 1.14.6. Recorded in `scripts/build_tools.sh`.
- **brew `hdf5` formula pulls a gcc source build**; avoided by fetching the arm64 bottle directly and
  relocating it with `install_name_tool`.
- **SPRING on `zymo_gut_200k.fastq.gz`** is not lossless (header `@` corruption, documented in
  `wave2_baselines.md`); the harness records it as FAIL.
- **CoLoRd default `-q 4-avg` is lossy**; run with `-q org` (lossless).
- **ONTZ `bam2` on `demo.bam`** exceeded the 300 s harness timeout under shared-machine load; the
  suite records the timeout and keeps `bam` (BAMZ v1 rANS) results.
- **slow5tools `view` decode throughput is ASCII-formatting-bound**; `s2f` (BLOW5→FAST5) is the
  faster decode path and is reported alongside `view`.
- **Stale docs claims found by verification** (see verification section): `docs/BENCHMARKS.md`
  BAM demo size 38,859,980 B vs actual 39,582,837 B; FQZ4 64M gm 82,311,743 B vs actual ~85,626,905 B.
  The AUDIT sibling report independently confirms the actual values.

## Reproduce

```sh
cd <repo>
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$HOME/.homebrew/bin:$HOME/.local/ontzip-tools/bin:$PATH"
# 1. Blood bench4 tool
(cd experiments/bench-wave4 && blood test && blood check && blood lint && blood build -o build/bench4 && ./build/bench4 selftest)
# 2. derive FAST5 files from chrom_acc_576.pod5 (once)
HDF5_PLUGIN_PATH=/tmp/ontzip-tools/vbzplug ~/.local/ontzip-venv/bin/python experiments/bench-wave4/scripts/make_fast5.py \
  corpora/chrom_acc_576.pod5 /tmp/ontzip-tools/fast5-chrom --variant all
# 3. run suites
experiments/bench-wave4/run_all.sh signal pod5 fast5-slow5 random-access vcf-bed bam fastq
~/.local/ontzip-venv/bin/python experiments/bench-wave4/bench_wave4.py run --suite wave4
# 4. render tables
~/.local/ontzip-venv/bin/python experiments/bench-wave4/bench_wave4.py render
# 5. verify claims independently
~/.local/ontzip-venv/bin/python experiments/bench-wave4/verify_claims.py
```

## Caveats

- **Wall times are inflated and noisy** by concurrent crew benchmark load (loadavg 11–70); CPU times
  and byte counts are the reliable figures. Each entry records loadavg before/after.
- **CRAM/BGZF sizes** include header metadata (reference path / command line), so byte counts can
  differ by tens of bytes between runs using different temp paths; verification allows ±500 B and
  checks SAM SHA-256 + `samtools quickcheck`.
- **RSS** is per-child `wait4` `ru_maxrss` (macOS bytes → MiB). In-process Python baselines (VBZ)
  include the interpreter + numpy + pod5 + mmap footprint.
- **`fast5-h5py-read`** entries are decode-only baselines: `comp_bytes` = FAST5 file size and
  `raw_bytes` = raw signal bytes, so ratio/bits-per-sample describe the container, not a codec.
- **slow5tools `view`** decodes BLOW5 to SLOW5 ASCII (formatting-bound); `s2f` decodes to FAST5.
- **`bedtools sort`/`merge`** are transform baselines, not compressors: `sort` output is the same
  lines reordered (verified by line-multiset SHA-256), `merge` output is merged intervals.
