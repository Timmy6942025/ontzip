# ONTZ v1.0.0 release notes

**Release date:** 2026-12-31
**Repository:** <https://github.com/Timmy6942025/ontzip>
**License:** Apache-2.0 (Copyright 2026 Timmy Thomas)

ONTZ is a standalone, lossless compression suite for Oxford Nanopore Technologies data,
written in [Blood](https://github.com/anomalyco/blood) v0.0.28. It compresses raw signal
(POD5/ONTR/FAST5/SLOW5/BLOW5), basecalled reads (FASTQ), aligned reads (BAM/SAM/CRAM),
variants (VCF), BED intervals (BED/BED.gz), and Parquet-shaped tables into a seekable,
checksummed ONTZ v1 container, and bundles many files into ONTC corpus archives with
dedup, recipes, and cross-member compression.

Version 1.0.0 is the first public release. It consolidates the Wave 1–9 development program
(2026-12-25 → 2026-12-31): a complete codec suite, platform layer, corpus archive, legacy
decode support, conformance/red-team verification, Wave 9 speed and API work (FQZ10 speed,
BAMZ v6 decode speed, refreshed competitor baselines, Python API), and a static x86-64 Linux
build verified at runtime. See [CHANGELOG.md](../CHANGELOG.md) for the full history and
[docs/QUICKSTART.md](QUICKSTART.md) for copy-paste commands with expected outputs.

## Post-release update: v1.0.1 candidate (Wave 10, 2027-01-01)

This section is a post-v1.0.0 addition; the v1.0.0 tag remains at `4b3cb84` and the v1.0.0
artifacts below are unchanged. The v1.0.1 candidate adds the Wave 10A–10D changes (later
extended by Wave 11A–11D and Wave 12A–12B and fully verified by the Wave 11+12 H2i pass on
`main` `8e58609`); see [RELEASE_NOTES_v1.0.1.md](RELEASE_NOTES_v1.0.1.md) for the complete
v1.0.1 candidate notes.

- **Version reporting added:** `./build/ontzip version`, `--version`, and `-V` exit 0 and print
  `ontzip 1.0.1`, `container: ontz-v1 (version 1)`, `codecs: 14`. `--help` lists the command
  and its ONTC footer describes the ONTC v2 writer and current range rules.
- **Version bumped:** `package.blood` `version "1.0.1"`, `python/pyproject.toml` `1.0.1`,
  `python/ontzip/__init__.py` `__version__ = "1.0.1"`; `CHANGELOG.md` has the v1.0.1 candidate
  entry.
- **Other Wave 10 changes:** native C library `libontzip` (Wave 10A, [C_LIBRARY.md](C_LIBRARY.md)),
  parallel ONTC block compression + streaming VCF/BED range decode + verify cache/lanes
  (Wave 10C), and BAMZ multi-block standalone decode/random access with `--threads`
  (Wave 10D). No codec or container format changed: all 129 H2g conformance entries are
  byte-identical on the v1.0.1 build.
- **Final v1.0.1 candidate build (fully verified, Wave 10 H2h):** `build/ontzip` **11,533,043 B**
  sha256 `bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432`; `build/ontzip-linux`
  **11,903,328 B** sha256
  `2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef` (static stripped x86-64
  ELF, runtime verified on GitHub Actions run 53068715636). Gates: `blood check` ok; `blood
  lint` 0 findings (1 pre-existing advice); `blood test --timeout 120` **304/304**; `selftest`
  34/34; legacy conformance **50/50** (16 legacy, 34 current; refreshed for `bf2b6537…`);
  `make lib` / `make lib-test` ok; Python **29/29**; `make linux` ok. Full conformance matrix
  (68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped,
  1,909/1,909 edge checks, 66/66 extra checks; all 129 H2g entries byte-identical), red-team
  suites (`serious_total=0`; corrupt 16/28,616 cases, fuzz 21/1,856, stream 22/22,
  cross_version 47/47, platform 35/35, audit 41 probes 40 ok / 1 info / 0 defects), and the
  16-member ONTC archive (1,588,552,216 B `41e44ef4…`, verify OK 16/16, ranges byte-identical)
  were re-run fresh on `bf2b6537…`; details in [RELEASE_NOTES_v1.0.1.md](RELEASE_NOTES_v1.0.1.md).
  The v1.0.1 tag and GitHub release are created by the Captain after the owner's go-ahead.
- **Earlier intermediate builds (superseded, gates-verified only):** Wave 10B `f8f79678…` /
  `7bc7bd37…` and pre-rebase Wave 10C `9fd96030…` / `ea5a8072…`; full conformance/red-team/Linux
  verification was not run on those intermediate binaries. The v1.0.0 build `79bc926c…` /
  `4d847616…` documented below remains the v1.0.0 release build.

## Release artifacts

| Artifact | Platform | Size | SHA-256 |
|---|---|---:|---|
| `build/ontzip` | macOS arm64 (native) | 11,466,707 B | `79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd` |
| `build/ontzip-linux` | static x86-64 Linux (stripped ELF, `BLOOD_CPU=x86-64-v3`) | 11,817,248 B | `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52` |

Both binaries are built from the verified code tree at `c420996` (Wave 9 H2g final
verification: Wave 9A FQZ10 speed, Wave 9B BAMZ v6 SME decode two-worker batch policy, Wave 9C
competitor baselines docs, Wave 9D Python API package, Wave 9E v1.0.0 release readiness, on
Wave 8 H2f `00d814e`; build base `caa61a3` + H2f fix `f201204`) with Blood v0.0.28 and clang.
Commits after `c420996` are docs-only (the Linux workflow sha256 pin `aaa4b8f` and the H2g
verification documentation); rebuilding on the release tree reproduces both hashes. Earlier
verified builds: Wave 8 H2f `build/ontzip` 11,416,851 B `fd59bc10…` / `build/ontzip-linux`
11,782,048 B `095e2801…` on `00d814e`; Wave 9A `dd566887…` / `266258c0…`; Wave 9B
`79bc926c…` / `4d847616…` on `2266bb9`.

Verify a downloaded binary before use:

```sh
shasum -a 256 build/ontzip build/ontzip-linux
./build/ontzip selftest          # selftest: 34/34 passed
```

`make linux` rebuilds the static x86-64 binary from source (`zig 0.17.1` + `zig cc`, no
Docker); see [docs/CROSSCOMPILE.md](CROSSCOMPILE.md).

## Highlights

- **Lossless by construction**: every codec is round-trip verified; ONTZ v1 blocks carry
  CRC32C + XXH64 checksums and the container has a footer block index.
- **Signal**: SF v3 neural compression reaches **498,773,529 B = 6.09998 bits/sample** on
  `plasmid_556.pod5` (**-9.97% vs POD5 VBZ**, **-9.90% vs FLAC -8**, **-2.53% vs SCM3**);
  SCM3 native POD5 is 511,722,541 B (6.2583 b/s, -7.63% vs VBZ); the FST2 fast tier decodes
  at **1291.9 MB/s** (plasmid) / **1467.7 MB/s** (signal_subset) with 8 threads.
- **FASTQ**: FQZ10 neural quality reaches **76,417,107 B = 4.9697 bits/base** on
  `gm24631_271.fastq.gz` (-6.64% vs FQZ5, -10.18% vs SPRING, -22.70% vs zstd `-19`);
  FQZ10 also wins on high-coverage zymo (155,009,073 B, -15.65% vs CoLoRd) and 16S
  (270,169,721 B, -13.04% vs CoLoRd). FQZ1 remains the fast default (87,700,166 B at
  424 MB/s 1T decode).
- **BAM/CRAM**: BAMZ v6 (`--codec bam2 --ref`) reaches **91,470,017 B = 3.2596 bits/base**
  on `demo_tumor.bam` (-17.01% vs CRAM v3.1, -0.9965% vs BAMZ v5); the fast BAMZ v1 path
  (`--codec bam --ref`) is 109,754,801 B at 222 MB/s 1T / 570 MB/s 4T decode; native CRAM v2
  produces a real CRAM v3.1 stream (tumor 109,229,271 B, -0.89% vs samtools).
- **VCF/BED**: VCF4 compresses GIAB happy to **20,601,834 B** (-79.86% vs BGZF, -69.02% vs
  zstd `-19`, -2.052% vs VCF3); BEDZ v2 compresses GIAB BED to 10,745,826 B (-66.09% vs
  zstd `-19`) and BED18 pileup to 7,134,583 B (-81.56% vs zstd `-19`).
- **FAST5/SLOW5**: F5Z2/F5Z3 and B5Z2/B5Z3 whole-file codecs with embedded SF models
  (PAF FAST5 93,610,396 B / 92,943,292 B; uhr BLOW5 655,761,223 B / 644,903,446 B).
- **ONTC corpus archive**: ONTC v2 combines CDC dedup, per-block smaller-of zstd-19/LZMA,
  compact metadata, recipes (gzip/BGZF/FASTA/ONTZ+BGZF, `BFQ1` joint FASTQ+BAM, `CRR1`
  cross-member CRAM), and SV-VCF4 routing. The 16-member representative corpus archive is
  **1,588,552,216 B** (`41e44ef4…`, -38.91% vs raw, -32.19% vs tar+zstd, -1.354% vs Wave 7C);
  the joint FASTQ+BAM archive is **105,824,256 B** (`cfb3f536…`, 48.10% of the strongest
  per-file pair).
- **Platform layer**: profiles, codec registry, `info` JSON, footer and `.oidx` v2 indexes,
  block/range/record/read/region random access, `verify`, resynchronizing `recover`,
  `bam2sam`, `pod5-to-ontr`, streaming benchmarks, and atomic output.
- **Python API (Wave 9D)**: a pure-standard-library package under `python/` (`ontzip`,
  version 0.1.0) wrapping the CLI with typed `encode`, `decode`, `verify`, `info`,
  `index_build`, `get_record`, `get_region`, `get_block`, `run(*args)`, an `Ontzip(bin_path)`
  class, and `OntzipError` (exit codes 0/1/2); see [docs/PYTHON_API.md](PYTHON_API.md).
- **Speed (Wave 9A/9B, containers byte-identical)**: FQZ10 `--codec fastq-nn` on
  `gm24631_271` 4T encode **56.642 s = 4.354 MB/s**, decode **59.969 s = 4.113 MB/s**
  (`fqz9-speed` 3.52 → 4.11 MB/s); BAMZ v6 4T decode on `demo_tumor.bam` 350.61 s →
  **314.19 s** (**1.116x**, **1.2160 MB/s** raw BAM), `demo_normal.bam` 293.62 s → **212.10 s**
  (**1.384x**), `demo.bam` 241.16 s → **181.34 s** (**1.330x**), decoded raw BAM SHA-256
  unchanged.

## Measured results on the final build

All results below are lossless (SHA-256 verified) and measured on public ONT Open Data
corpora on the benchmark host (Apple M4 Pro, 12 cores, 24 GB RAM, macOS arm64) unless noted.
Commands, baselines, and rejected experiments are in
[docs/BENCHMARKS.md](BENCHMARKS.md), [docs/RESULTS.md](RESULTS.md), and
[docs/EXPERIMENTS.md](EXPERIMENTS.md).

| Data | Corpus | ONTZ result | Strongest baseline comparison |
|---|---|---|---|
| Raw signal (SF v3 neural) | `plasmid_556.pod5` (556,222,416 B) | **498,773,529 B** = 6.09998 b/s | VBZ 553,997,927 B (-9.97%), FLAC `-8` 553,602,435 B (-9.90%), SCM3 511,722,541 B (-2.53%) |
| Raw signal (SF v3 neural) | `chrom_acc_576.pod5` (245,311,232 B) | **226,750,552 B** = 6.4155 b/s | VBZ 244,780,185 B (-7.37%), FLAC `-8` 242,558,776 B (-6.52%), SCM3 230,175,242 B (-1.49%) |
| Raw signal (SF v3 neural) | `signal_subset.ontr` (138,208,120 B) | **55,669,815 B** = 6.4454 b/s | VBZ 59,830,803 B (-6.95%), FLAC `-8` 59,259,707 B (-6.06%), SCM3 56,092,001 B (-0.75%) |
| Raw signal (SCM3 native POD5) | `plasmid_556.pod5` | **511,722,541 B** = 6.2583 b/s (8M/64M) | VBZ 553,997,927 B (-7.63%), FLAC `-8` 553,602,435 B (-7.56%) |
| Raw signal (SCM3 native POD5) | `chrom_acc_576.pod5` | **230,175,242 B** (8M) / **229,329,414 B** (64M) = 6.5124 / 6.4885 b/s | VBZ 244,780,185 B (-5.97% / -6.31%) |
| Raw signal (SCM3, legacy zstd 1.5.0 POD5) | `hg002_paw71238_10.pod5` (479,362,680 B) | **449,754,503 B** (8M) / **447,939,273 B** (64M) = 6.4988 / 6.4725 b/s | VBZ 478,084,019 B (-5.93% / -6.31%), FLAC `-8` 474,217,583 B (-5.16% / -5.54%) |
| Raw signal (SCM3, ONTR 64M) | `signal_subset.ontr` | **56,092,001 B** = 6.4942 b/s | VBZ 59,830,803 B (-6.25%) |
| Raw signal (auto default, ONTR) | `signal_subset.ontr` | **56,818,260 B** = 6.5783 b/s (SDW1) | fast dwell path; 1T bench dec 474 MB/s, 4T 1,601 MB/s |
| Raw signal (FST2 fast tier) | `plasmid_subset.ontr` (292,207,140 B) | **116,636,621 B** = 6.3866 b/s | +0.94% vs SCM3 8M 115,546,883 B; -2.53% vs SFSH 8M 119,658,273 B |
| Raw signal (FST2 fast tier) | `signal_subset.ontr` | **56,578,012 B** = 6.5505 b/s | +0.48% vs SCM3 8M; -1.37% vs SFSH 8M; +1.63% vs SF v3; -5.44% vs VBZ |
| Raw signal (FST2 fast tier) | `plasmid_556.pod5` / `chrom_acc_576.pod5` | **516,167,464 B** (6.3127 b/s) / **231,325,124 B** (6.5449 b/s) | +0.87% / +0.50% vs SCM3 8M; -6.83% / -5.50% vs VBZ |
| FASTQ (FQZ10 neural quality) | `gm24631_271.fastq.gz` | **76,417,107 B** = 4.9697 b/b | FQZ5 81,856,090 B (-6.64%), SPRING 85,078,528 B (-10.18%), zstd `-19` 98,851,859 B (-22.70%) |
| FASTQ (FQZ10, high-coverage) | `zymo_gut_200k.fastq.gz` (711,760,223 B raw) | **155,009,073 B** = 3.9033 b/b | CoLoRd 183,765,606 B (-15.65%), SPRING 207,489,536 B (-25.29%), FQZ5 168,120,059 B (-7.80%) |
| FASTQ (FQZ10, 16S amplicon) | `bact_16s_barcode05.fastq` (1,039,248,644 B raw) | **270,169,721 B** = 4.2164 b/b | CoLoRd 310,677,652 B (-13.04%), SPRING 348,765,696 B (-22.53%), FQZ5 304,824,907 B (-11.37%) |
| FASTQ (FQZ1 8M default) | `gm24631_271.fastq.gz` | **87,700,166 B** = 5.703 b/b | +3.1% vs SPRING 85,078,528 B; -11.3% vs zstd `-19` |
| FASTQ (FQZ4 v2 64M) | `gm24631_271.fastq.gz` | **85,626,905 B** = 5.5687 b/b | +0.64% vs SPRING 85,078,528 B; -13.38% vs zstd `-19` |
| FASTQ (`--ref` FQZR) | `demo_tumor` FASTQ (480,143,295 B) | **117,395,892 B** = 4.2408 b/b | -43.1% vs gzip `-9` 206,484,804 B |
| BAM (BAMZ v6 `bam2 --ref`) | `demo_tumor.bam` (207,601,904 B BGZF) | **91,470,017 B** = 3.2596 b/base (normal 41,563,780 B, demo 30,126,526 B) | CRAM v3.1 110,211,169 B (-17.01%), CRAM v3.1 L9 109,816,467 B, BAMZ v5 92,390,658 B (-0.9965%) |
| BAM (BAMZ v1 `bam --ref`) | `demo_tumor.bam` | **109,754,801 B** = 3.9112 b/base | CRAM v3.1 L9 109,816,467 B (-0.06%); decode 222 MB/s 1T / 570 MB/s 4T |
| CRAM (native v2) | `demo.bam` (69,977,139 B BGZF) | **39,451,705 B** = 4.4187 b/base (container) | samtools CRAM v3.1 53,936,592 B (-26.86%); tumor 109,229,271 B (-0.89%), normal 47,818,130 B (-0.80%) |
| VCF (VCF4) | `giab_hg001_happy.vcf.gz` (102,304,634 B BGZF) | **20,601,834 B** = 28.1409 b/record | BGZF (-79.86%), zstd `-19` 66,491,739 B (-69.02%), VCF3 21,033,368 B (-2.052%) |
| VCF (VCF4, SV Tier 1 / SUP) | `hg002_sv_tier1_v0.6.vcf.gz` / `hg002_sup_wf_sv.vcf.gz` | **10,469,194 B** / **20,639,970 B** | BGZF 25,738,211 B (-59.32%) / 44,040,868 B (-53.13%) |
| BED (BEDZ v2) | `giab_hg001_happy.bed` (166,794,900 B) | **10,745,826 B** root ONTZ | zstd `-19` 31,688,298 B (-66.09%), gzip `-9` 41,036,094 B (-73.81%), BEDZ v1 11,339,335 B (-5.24%) |
| BED (BEDZ v2, BED18 pileup) | `chrom_acc_pba15156_pileup_A0.bed.gz` | **7,134,583 B** root ONTZ | zstd `-19` 38,688,528 B (-81.56%), BGZF 55,948,955 B (-87.25%), BEDZ v1 10,527,309 B (-32.23%) |
| FAST5 (F5Z2 / F5Z3) | `PAF27096_pass_d9de0dac_0.fast5` (149,411,680 B) | **93,610,396 B** / **92,943,292 B** | byte-exact SHA-256 |
| SLOW5/BLOW5 (B5Z2 / B5Z3) | `uhr_rna004_20k.blow5` (719,411,836 B) | **655,761,223 B** / **644,903,446 B** | byte-exact SHA-256 |
| Parquet table (PQTZ) | FASTQ `gm24631` table | **84,034,209 B** | Parquet zstd L19 94,730,381 B (-11.3%) |
| Parquet table (PQTZ, `--ref`) | SAM `demo_tumor` table | **109,755,205 B** | Parquet zstd L19 130,076,336 B (-15.6%) |
| ONTC 16-member archive | representative corpus (2,600,545,666 B raw) | **1,588,552,216 B** (`41e44ef4…`; 174,357 chunks, 212 blocks) | Wave 7C 1,610,350,362 B (-1.354%), raw (-38.91%), tar+zstd `-19` 2,342,583,675 B (-32.19%) |
| ONTC joint FASTQ+BAM archive | `demo_tumor.bam` + `tumor.fastq` + `chr20.fna` | **105,824,256 B** (`cfb3f536…`) | 48.10% of strongest per-file pair (BAMZ v6 91,470,017 B + xz `-9e` 127,607,952 B = 219,077,969 B); Wave 7A v1 107,161,847 B (-1.248%) |

**FST2 decode throughput (C kernel, 8T, quiet window load 3.1–4.3):** `plasmid_subset.ontr`
1291.9 MB/s, `signal_subset.ontr` 1467.7 MB/s (12T 1320.7 / 1459.5; 1T 392.1 / 243.5);
POD5 FST2 8T 249.9 MB/s (plasmid_556) / 215.8 MB/s (chrom). FST2 is still slower than SFSH
8T and 0.48–0.94% larger than SCM3 8M, so `--codec auto` is unchanged.

**ONTC composition (final 16-member archive):** 1,588,552,216 B = -21,798,146 B (-1.354%) vs
Wave 7C 1,610,350,362 B; -1,495,879 B vs Wave 8D's BAMZ v5 archive 1,590,048,095 B
(unique bytes -1,553,248 B = BAMZ v6 savings 920,641 + 404,663 + 227,944; blocks_comp
-1,495,786 B; metadata -93 B). The CRAM member stores a 465,311 B `CRR1` recipe (0.422% of
the 110,193,369 B CRAM; recipe-attributable -110,500,616 B / -6.408% vs ONTC v2 in Wave 7C).
Archive creation on the final build took 2,182.70 s real / 4,159.46 s user / 39.27 s sys,
max RSS 2,078,326,784 B at 12 threads (Wave 8 H2f reproduction on `fd59bc10…`: 2,828.46 s
real / 4,330.75 s user / 24.57 s sys, max RSS 2,013,151,232 B; identical 1,588,552,216 B
sha256 `41e44ef4…`).

**BAMZ v6 decode on the final build (Wave 9B two-worker batch policy, 4T):** `demo_tumor.bam`
314.19 s (1.2160 MB/s raw BAM, 1.116x vs 350.61 s before; decoded SHA `a1258890…`),
`demo_normal.bam` 212.10 s (1.384x vs 293.62 s; `656f95f8…`), `demo.bam` 181.34 s (1.330x vs
241.16 s; `cdb6ed56…`). Decoder-only change; encoder bytes unchanged.

## Verification evidence (final build `79bc926c…`)

- **Local gates:** `blood check` ok; `blood lint` 0 findings (1 pre-existing advice
  `src/cram/cram.blood:113`); `blood test --timeout 120` **300/300**; `./build/ontzip selftest`
  **34/34**; legacy conformance **50/50** (16 legacy, 34 current; refreshed for
  `79bc926c…`); Python API **16/16**; `make linux` ok (11,817,248 B `4d847616…`).
- **Conformance matrix (fresh on `79bc926c…`, 2026-12-31T19:38:30Z–20:58:12Z, 5 balanced
  queues, merged 21:01:41Z):** **68 experiments / 129 entries / 25 corpora, 0 failures, 0
  probe failures, 31 skipped**; every entry `build_sha256=79bc926c…`; **1,909/1,909 edge-case
  checks**; **66/66 extra checks**; all 128 H2f entries byte-identical (`comp_bytes` and
  decoded SHA-256); one new entry `sig-speed2` (signal 56,055,846 B, 9/9 edges); `sig-edge`
  bench rebuilt on the new tree (56,221,896 B); `integrated-cli-bam2-1t` /
  `integrated-cli-bam2-ref-1t` excluded as in H2e/H2f. See
  [docs/conformance/README.md](conformance/README.md).
- **Red-team (fresh on `79bc926c…`, 2026-12-31T19:40:17Z–19:54:09Z, 832.3 s):**
  **0 serious findings** — corrupt 16 codecs / 28,616 cases (28,566 clean_fail, 50
  accepted_invalid bam2); fuzz 21 targets / 1,856 cases (1,280 file + 576 payload); stream
  22/22; cross_version 47/47 (21 legacy); platform 33/33 (`bamz6_mm6`; `ontc_cram_recipe`
  oob=74 all clean fail); audit 39 probes (38 ok / 1 info / 0 defects). See
  [docs/REDTEAM_WAVE4.md](REDTEAM_WAVE4.md) §13.11.
- **x86-64 Linux runtime (GitHub Actions `ubuntu-latest` run 53027258651, 2026-12-31, on
  the final binary `4d847616…`):** asset SHA-256 verified; static stripped x86-64 ELF;
  `selftest` 34/34; `corpus selftest` OK; legacy conformance 50/50 (16 legacy, 34 current);
  9 byte-exact `enc`/`verify`/`dec` round-trips: `signal-scm3`, `fastq`, `fastq-nn`, `vcf`,
  `bed`, `pod5`, `bam --ref`, `bam2 --ref`, `signal-fst2`. The workflow runs the prebuilt
  binary only; it does not install Blood/Zig or compile in CI.
- **Key sizes re-reproduced on `79bc926c…`:** 16-member ONTC v2 archive **1,588,552,216 B**
  sha256 `41e44ef4…` (174,357 chunks, 212 blocks); FST2 plasmid_subset 8M 116,636,621 B,
  signal_subset 56,578,012 B, plasmid_556 516,167,464 B, chrom_acc_576 231,325,124 B; BAMZ v6
  `bam2 --ref` tumor 91,470,017 B / normal 41,563,780 B / demo 30,126,526 B; FQZ10 76,417,107
  B / 155,009,073 B / 270,169,721 B; VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B.
- **Python API tests:** `python3 -m unittest discover -s python/tests -v` — 16 tests pass
  (tiny fixtures, error mapping, stdin/stdout, timeout, binary discovery; skip cleanly when
  no binary is available).
- **Earlier Wave 8 H2f verification (on `fd59bc10…` / `095e2801…`, 2026-12-31T03:00:07Z–
  04:53:35Z):** 67 experiments / 128 entries / 25 corpora, 0 failures, 14 skipped, 1,900/1,900
  edge cases; red-team 0 serious (§13.10); Linux run 52886454198. H2f fix (`f201204`,
  `src/ffi/bamz2.c`): `bamz2_container_decode` loads the BAMZ v4 decode model for v4 payloads
  on non-SME hosts; pre-H2f builds `49109b2a…` / `97b5583b…` failed legacy `bamz4` fixtures
  with `CodecError.ChecksumMismatch` on x86-64 Linux (run 52885828860), fixed and verified in
  run 52886454198.

## Compatibility and format stability

- **ONTZ v1 container** format is unchanged since Wave 1. Payload magics, payload versions,
  codec IDs, and ONTC member kinds/recipes are append-only; new writers do not rewrite old
  formats. See [docs/COMPATIBILITY.md](COMPATIBILITY.md).
- **Current writers:** SCM3/SFSH/SDW1/FST2/SF v3 for signal; native POD5; FQZ1/FQZ4 v2/FQZ5/
  FQZ9/FQZ10/FQZR for FASTQ; BAMZ v1/v6 and native CRAM v2 for aligned reads; VCF4; BEDZ v2;
  F5Z2/F5Z3 and B5Z2/B5Z3; PQTZ; ONTC v2 archives.
- **Legacy decode-only support:** FQZ2, FQZ4 v1, FQZ6, VCF1, VCF2, VCF3, BEDZ v1, BAMZ
  v2/v3/v4/v5, SKAL, SF01 v1, SFMD v2; ONTC v1 archives remain readable.
- **Old-reader behavior:** readers reject newer payloads cleanly rather than misdecoding:
  `CodecError.BadMagic` for unknown payload magics (e.g. FST2 on pre-8A readers),
  `corpus: unsupported: unknown outer recipe` for unknown ONTC recipes, and
  `corpus: invalid: bad version` for ONTC v2 archives on pre-8D readers (exit 1, no output
  file).
- **Golden fixtures:** 50 fixtures in `tests/fixtures/legacy/` (16 legacy, 34 current), SHA-256
  manifest, checked by `tools/legacy_conformance.py` and `tests/legacy_compat_tests.blood`.

## Version reporting

**Historical v1.0.0 behavior; superseded by the v1.0.1 candidate above.** The v1.0.0 binary
does **not** implement a `version`/`--version`/`-V` command:

```text
$ ./build/ontzip --version
ontzip: unknown command: --version      (exit 2)
$ ./build/ontzip version
ontzip: unknown command: version        (exit 2)
$ ./build/ontzip -V
ontzip: unknown command: -V             (exit 2)
```

`--help`, `-h`, and `help` exit 0 and print usage. `./build/ontzip codecs` prints the
container version (`container: ontz-v1 (version 1)`) and per-codec format versions, statuses,
and payload magics; `./build/ontzip info <file>` reports the container/format/codec of a
file; `./build/ontzip selftest` runs the 34 self-tests. `package.blood` declares
`version "0.1.0"`; the Python package reports `ontzip.__version__ == "0.1.0"` (pyproject
`version = "0.1.0"`).

For v1.0.0, identify a binary by its SHA-256 (`79bc926c…` macOS arm64, `4d847616…` static
x86-64 Linux; earlier Wave 8 H2f build `fd59bc10…` / `095e2801…`) and confirm behavior with
`selftest` and `codecs`. A `version`/`--version` command that prints `ontzip 1.0.0` plus
build information, together with a `package.blood` bump, is the recommended post-1.0.0
follow-up: changing `package.blood` changes the compiled binary (on the Wave 8 H2f tree,
bumping it to `1.0.0` produced an 11,416,860 B binary with SHA-256 `582fbb4b…`), so it was
deliberately kept out of this release to preserve the verified binaries and Linux runtime
evidence. That follow-up requires re-running the full gates, conformance matrix,
red-team suites, and Linux runtime verification.

## Python API

A pure-standard-library Python package lives under [`python/`](../python/) (version 0.1.0,
Python 3.9+, no third-party dependencies). It is a subprocess wrapper over the CLI: it does
not load a shared library or reimplement any codec.

```sh
pip install ./python                 # or: PYTHONPATH=python
python3 -m unittest discover -s python/tests -v   # 16 tests
```

```python
import ontzip

result = ontzip.encode("reads.fastq", "reads.fastq.ontz", codec="fastq", threads=4)
assert ontzip.verify("reads.fastq.ontz").ok
raw = ontzip.decode("reads.fastq.ontz")      # bytes; or pass an output path
meta = ontzip.info("reads.fastq.ontz")       # ontzip.info.v1 dict
```

It provides `encode`, `decode`, `verify`, `info`, `index_build`, `get_record`, `get_region`,
`get_block`, `run(*args)`, the `Ontzip(bin_path)` class, and `OntzipError` mapping CLI exit
codes 0/1/2. Binary discovery checks `ONTZIP_BIN`, then `ontzip` on `PATH`, then
`build/ontzip`. See [docs/PYTHON_API.md](PYTHON_API.md) for the full API reference, exit
codes, streaming/memory behavior, and limitations; the shared-library (`libontzip`)
feasibility study and path to a C ABI are in [docs/ARCHITECTURE.md](ARCHITECTURE.md)
(Wave 9D).

## Known limitations

- **Compression targets:** the original ≥ 20–40% signal and ≥ 30–50% FASTQ size targets are
  not met on signal (causal floor ~6.55–6.62 bits/sample; best SF v3 6.09998 b/s on plasmid
  POD5) and only partly met on FASTQ (FQZ10 76,417,107 B).
- **Speed vs ratio:** SF v3 is whole-file/sequential (only SF01 block 0 can be block-decoded;
  verify and random access are unsupported); FQZ9/FQZ10 are whole-file, slow (Wave 9A: 4.354
  MB/s encode / 4.113 MB/s decode on gm24631 4T), require UUID-headered 4-line FASTQ, and
  reject gzip input directly (pipe `gzip -dc`); BAMZ v5/v6 are slow max-compression paths
  (Wave 8C tumor encode 196.18 s real / 596.63 s user; Wave 9B 4T decode 314.19 s real =
  1.2160 MB/s on the final build); FST2 is slower than SFSH 8T and 0.48–0.94% larger than
  SCM3 8M; FQZ4 v2 decodes at ~99 MB/s 1T isolated.
- **BAM/CRAM:** BAMZ v6 standalone block decode is O(container) for cross-block MM6
  primaries (multi-block decode and random access resolve primaries; FST2 is the fast signal
  tier, not a BAM tier). CRAM is sequential (no record random access), single-threaded on
  encode, and supports methods 0/1/2/3/5/8 (bzip2/lzma decode macOS only; methods 4/6/7 and
  tok3 arith rejected).
- **ONTC:** the CRAM recipe encoder is version-dependent (htslib 1.25 / htscodecs 1.6.7 /
  libdeflate 1.27; only raw/gzip/rANS Nx16 methods; falls back to raw on mismatch); `corpus
  range` on BAM/BAM2 uses a temp-file decode path and POD5/CRAM reject range; routed SV-VCF4
  ONTZ members decode in memory for range (higher RSS than pre-route chunk access); BEDZ
  gzip/BGZF input is logically lossless (decode emits plain BED).
- **CLI/UX:** `enc --codec auto` on PQT0 emits PQTZ directly (`format=pqt0`, `codec=table`),
  so `info`/`verify` do not apply; use `table dec`. The built-in `--help` footer still says
  `corpus create` builds an ONTC v1 archive; the current writer emits ONTC v2 (see
  [docs/PLATFORM.md](PLATFORM.md) §22–24 and [docs/USAGE.md](USAGE.md)).
- **Python API scope**: `python/ontzip` (version 0.1.0) is a pure-stdlib CLI wrapper; there
  is no shared library or C ABI in v1.0.0. Costs are process startup (measured `codecs --json`
  median 3.3 ms over 20 runs; `selftest` median 121.0 ms on macOS arm64) and full-output
  buffering when decoding to Python `bytes`; the `libontzip` path is documented in
  `docs/ARCHITECTURE.md` Wave 9D.
- **Benchmark scope:** results are from one Apple M4 Pro host with public ONT Open Data
  corpora; wall times vary with host load, threads, and block size. Instruction counts and
  controlled A/B runs are the load-independent evidence where available.

## Licensing

ONTZ's own source code is licensed under the **Apache License, Version 2.0**
([`LICENSE`](../LICENSE), Copyright 2026 Timmy Thomas). Vendored third-party components under
`third_party/` (htscodecs BSD-3-Clause, libdeflate MIT, LZMA SDK public domain, zlib Zlib,
zstd 1.4.5/1.4.8/1.5.0/1.5.7 BSD-3-Clause, MurmurHash3 public domain) keep their own
licenses; the full inventory is in [docs/THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).
Benchmark datasets have their own licenses (ONT Open Data: CC BY-NC 4.0; GIAB: no
restrictions) — see [docs/DATASETS.md](DATASETS.md).

## Documentation and getting started

- [docs/QUICKSTART.md](QUICKSTART.md) — verified copy-paste commands with expected sizes and
  SHA-256 hashes, plus daily-driver vs cold-archive guidance.
- [README.md](../README.md) — overview, strongest results, codec matrix, quick start.
- [docs/USAGE.md](USAGE.md) — full CLI reference and troubleshooting.
- [docs/PYTHON_API.md](PYTHON_API.md) — Python package (`ontzip`): install, API reference,
  exit codes, streaming/memory behaviour, limitations, shared-library feasibility.
- [docs/PLATFORM.md](PLATFORM.md) — profiles, registry, info JSON, indexes, random access,
  recovery, interop, ONTC recipes.
- [docs/SPEC.md](SPEC.md) — format specification and verification plan.
- [docs/ARCHITECTURE.md](ARCHITECTURE.md) — container, codec designs, pipeline, memory.
- [docs/BENCHMARKS.md](BENCHMARKS.md), [docs/RESULTS.md](RESULTS.md),
  [docs/EXPERIMENTS.md](EXPERIMENTS.md) — all measured results and rejected experiments.
- [docs/COMPATIBILITY.md](COMPATIBILITY.md), [docs/CROSSCOMPILE.md](CROSSCOMPILE.md),
  [docs/REDTEAM_WAVE4.md](REDTEAM_WAVE4.md), [docs/BLOOD.md](BLOOD.md),
  [docs/RESEARCH.md](RESEARCH.md), [CHANGELOG.md](../CHANGELOG.md).

## Follow-ups after 1.0.0

- ~~Add `version`/`--version` printing `ontzip 1.0.0` plus build information, bump
  `package.blood` (and the Python package version), refresh the `--help` footer for ONTC
  v2/range behavior~~ — done in the v1.0.1 candidate (Wave 10B, `ontzip 1.0.1`, see
  Post-release update above). Remaining: re-run full conformance, red-team, and x86-64 Linux
  runtime verification on the v1.0.1 build, then tag.
- Wave 9 work already landed in v1.0.0: FQZ10 speed (9A), BAMZ v6 decode speed (9B),
  refreshed competitor baselines (9C), Python API and `libontzip` feasibility (9D). Remaining:
  implement the `libontzip` shared-library/C ABI path.
- Optional headroom already measured but not adopted: brotli-11 ONTC blocks would save
  ~1.44 MB on the 16-member archive at ~2.9× LZMA encode time; SME batch-16 SMOPA for SF v3
  was slower in wall time (0.69×) and rejected.
