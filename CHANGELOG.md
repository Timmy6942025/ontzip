# Changelog

All notable changes to ONTZ are recorded here. The project follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and
[Semantic Versioning](https://semver.org/). Version 1.0.0 is the first public release; the
sections below summarize the Wave 1–8 development program (2026-12-25 → 2026-12-31) that
produced it, followed by the v1.0.0 release-readiness changes.

## [1.0.0] - 2026-12-31

### Added

- **ONTZ v1 container** (`src/container.blood`, `src/io.blood`): seekable, checksummed
  (CRC32C + XXH64) streaming container with independent blocks (1 KiB–64 MiB), footer block
  index, stdin/stdout streaming with bounded RAM on the streaming paths, parallel block
  encode/decode, atomic output files, and `store`/`delta` fallbacks for arbitrary bytes.
- **Raw-signal codecs** (`src/signal/`, `src/ffi/`): SEDG, SCM1, SCM2, SCM3, SFSH, SDW1,
  SFST, SLVL, SKAL (decode-only), the SF v3 neural codec (SF01 for ONTR; P5MD/P5SG/P5FB/SFMD/
  SFEB for POD5; model embedded in the bitstream), and the FST2 fast tier (magic `FST2`,
  codec ID 1, 24-context EWMA + 144-symbol rANS, 64 KiB chunks, 4-way decode, C kernel
  `src/ffi/fst2_kernel.c`).
- **Native POD5 container**: P5MD/P5SG/P5FB payloads, SCM3 and SF signal modes, legacy
  zstd 1.5.0 handling for byte-identical VBZ compatibility, and `pod5-to-ontr` conversion
  with `--stride`/`--limit`.
- **FASTQ codecs** (`src/fastq/`): FQZ1, FQZ3, FQZ4 v1/v2, FQZ5 overlap/consensus, FQZ6
  (legacy decode-only), FQZ9/FQZ10 neural quality (FQZ10 = FQZ9 container + SMix2 + LZMA
  model; `--codec fastq-nn`), FQZR reference mode (`--ref`), FQZ2 (decode-only), and
  streaming gzip FASTQ input.
- **Aligned-read codecs** (`src/bam/`, `src/cram/`): BAMZ v1 rANS fast path (`--codec bam`),
  BAMZ v2/v3/v4/v5/v6 (`--codec bam2`; current encoder writes v6 with quality model v5,
  LZMA AUX, MM6 `AUX_MM` predict-from-SEQ, reference-aligned soft clips and columnar
  sections), native CRAM v3.1 stream (`--codec cram`, sequential, `--ref` required for
  decode), and `bam2sam` interop.
- **Variant and interval codecs**: VCF4 columnar range coder with 8 persistent stream models
  and sparse reset (`--codec vcf`; VCFR fallback; VCF1/VCF2/VCF3 decode-only); BEDZ v2
  columnar rANS (`--codec bed`, BED3–BED18, plain or gzip/BGZF input, self-contained
  gzip/BGZF inflater; BEDZ v1 decode-only).
- **FAST5 and SLOW5/BLOW5 codecs** (`src/fast5/`, `src/slow5/`): F5Z2/F5Z3 and B5Z2/B5Z3
  whole-file codecs with embedded SF models for the `-sf` variants, mapping A `STORE`
  chunks, and vendored zstd 1.4.5/1.4.8 and zlib 1.2.12.
- **Parquet-shaped table codec** (`ontzip table enc|dec`, `--codec auto` routing for PQT0):
  PQTZ columnar/FASTQ modes and FQZ4/BAMZ routing.
- **Platform layer** (`src/platform/`): profiles (`fast`/`balanced`/`max`/`archive`),
  versioned codec registry, `ontzip.info.v1` JSON inspection (`info`, `info --json --deep`),
  footer block index, `.oidx` v2 sidecar record/region/read index, `get-block`, `get-range`,
  `get-record`, `get-read`, `get-region`, `verify`, resynchronizing `recover` (`--rebuild`),
  `bench`, `bench-random`, `bench-recovery`, `profiles`, `codecs`, atomic file output, and
  streaming gzip input.
- **ONTC corpus archive** (`src/corpus/`, `corpus create|info|list|verify|extract|range|ref|selftest`):
  content-defined chunking, dedup, zstd-19/LZMA block compression, reference store, compact
  metadata, in-process ONTZ member codecs, and append-only member kinds/recipes: gzip, BGZF,
  FASTA, ONTZ+BGZF, joint FASTQ+BAM recipe `BFQ1` (kind 6 / recipe 4), and cross-member CRAM
  recipe `CRR1` (kind 7 / recipe 5, htscodecs 1.6.7 vendored). Archive version 2 adds
  per-block smaller-of zstd-19/LZMA (`BLOCK_LZMA = 2`, `--no-lzma` opt-out), compact v2
  metadata, and SV-VCF4 routing; v1 archives remain readable.
- **Python API (Wave 9D, `7972e86`)**: pure-standard-library package under `python/ontzip`
  (`__version__ = "0.1.0"`, pyproject version `0.1.0`) wrapping the CLI: typed `encode`,
  `decode`, `verify`, `info`, `index_build`, `get_record`, `get_region`, `get_block`,
  `run(*args)`, `Ontzip(bin_path)`, `OntzipError` mapping exit codes 0/1/2, binary discovery
  (`ONTZIP_BIN`, then `PATH`, then `build/ontzip`), 16 unittest tests, `docs/PYTHON_API.md`,
  and shared-library (`libontzip`) feasibility notes in `docs/ARCHITECTURE.md`.
- **Verification tooling**: `selftest` (34 checks), `tests/` (299 tests), legacy conformance
  fixtures (50 fixtures: 16 legacy, 34 current) with `tools/legacy_conformance.py`,
  conformance harness (`tools/conformance.sh`, 67 experiments / 128 entries / 25 corpora on
  the final build), and red-team suites (corrupt, fuzz, stream, cross-version, platform,
  audit).
- **Build, portability, licensing, and documentation**: `Makefile` targets (`check`, `test`,
  `selftest`, `linux`), `tools/build_linux.sh` static `x86_64-unknown-linux-musl` build via
  `zig cc` with vendored zstd 1.5.7, GitHub Actions Linux runtime verification workflow
  `.github/workflows/linux-verify.yml` (runs the prebuilt binary only), Apache-2.0 `LICENSE`,
  `docs/THIRD_PARTY_LICENSES.md`, `docs/DATASETS.md`, `docs/SPEC.md`, `docs/BENCHMARKS.md`,
  `docs/RESULTS.md`, `docs/EXPERIMENTS.md`, `docs/ARCHITECTURE.md`, `docs/USAGE.md`,
  `docs/PLATFORM.md`, `docs/COMPATIBILITY.md`, `docs/CROSSCOMPILE.md`, `docs/REDTEAM_WAVE4.md`,
  `docs/BLOOD.md`, `docs/RESEARCH.md`, and per-track reports.

### Changed

- **Signal compression (Wave 1–3, 7C, 8A–8A2, 8B)**:
  - Wave 1: SEDG 8M `signal_subset.ontr` 56,273,581 B (-5.95% vs VBZ); SCM1 56,071,340 B.
  - Wave 3: SCM3 native POD5 `plasmid_556.pod5` 511,722,541 B = 6.2583 b/s (-7.63% vs VBZ);
    `chrom_acc_576.pod5` 230,175,242 B (8M) / 229,329,414 B (64M); ONTR `signal_subset.ontr`
    56,092,001 B = 6.4942 b/s (64M).
  - Wave 2E: SF v3 neural `plasmid_556.pod5` 498,773,529 B = 6.09998 b/s (-9.97% vs VBZ,
    -9.90% vs FLAC `-8`, -2.53% vs SCM3); `chrom_acc_576.pod5` 226,750,552 B = 6.4155 b/s;
    `signal_subset.ontr` 55,669,815 B = 6.4454 b/s. Wave 5D sped SF v3 up 5.3× (byte-identical
    output); Wave 8B bounded streaming RSS (plasmid v3 8T encode max RSS 4.00 GB → 1.22 GB,
    decode 2.22 GB → 0.58 GB; container/decoded SHAs unchanged).
  - Wave 8A: FST2 fast tier `plasmid_subset.ontr` 116,636,621 B (6.3866 b/s, +0.94% vs SCM3
    8M, -2.53% vs SFSH 8M), `signal_subset.ontr` 56,578,012 B (6.5505 b/s, +0.48% vs SCM3
    8M), `plasmid_556.pod5` 516,167,464 B, `chrom_acc_576.pod5` 231,325,124 B. Wave 8A2 C
    kernel raised decode to 1291.9 MB/s plasmid / 1467.7 MB/s signal_subset at 8T. FST2 stays
    slower than SFSH 8T and 0.48–0.94% larger than SCM3 8M, so `--codec auto` is unchanged.
- **FASTQ (Wave 1–2, 5C, 6A, 7A)**: FQZ1 8M 87,700,166 B; FQZ4 v2 64M 85,626,905 B; FQZ5
  zymo 168,120,059 B / 16S 304,824,907 B; FQZ10 (Wave 6A, SMix2 + LZMA model)
  `gm24631_271.fastq.gz` 76,417,107 B = 4.9697 b/b (-6.64% vs FQZ5, -10.18% vs SPRING,
  -22.70% vs zstd `-19`), zymo 155,009,073 B (-15.65% vs CoLoRd), 16S 270,169,721 B (-13.04%
  vs CoLoRd); FQZ10 split pipeline in Wave 5C is byte-identical and faster.
- **BAM/CRAM (Wave 2–3, 2C, 2G1, 5B, 6B, 8C)**: BAMZ v1 rANS `bam --ref` tumor 109,754,801 B
  (-0.06% vs CRAM v3.1 L9); BAMZ v2 96,243,396 B; v3 95,011,691 B; v4 93,540,363 B; v5
  92,390,658 B; v6 91,470,017 B (-17.01% vs CRAM v3.1, -0.9965% vs v5; normal 41,563,780 B,
  demo 30,126,526 B). Native CRAM v2 tumor 109,229,271 B (-0.89% vs samtools), normal
  47,818,130 B (-0.80%), demo 39,451,705 B (-26.86%). Wave 5B SME SMOPA + batched quality
  model speedups are byte-identical.
- **VCF/BED (Wave 2A, 2G1, 6C)**: VCF4 GIAB happy 20,601,834 B (-79.86% vs BGZF, -69.02% vs
  zstd `-19`, -2.052% vs VCF3); Tier 1 10,469,194 B (-59.32% vs BGZF); SUP 20,639,970 B
  (-53.13% vs BGZF). BEDZ v2 GIAB BED 10,745,826 B (-66.09% vs zstd `-19`, -73.81% vs
  gzip `-9`, -5.24% vs v1); BED18 pileup 7,134,583 B (-81.56% vs zstd `-19`, -87.25% vs
  BGZF, -32.23% vs v1).
- **FAST5/SLOW5 (Wave 2F)**: FAST5 PAF 93,610,396 B F5Z2 / 92,943,292 B F5Z3; SLOW5/BLOW5
  uhr 655,761,223 B B5Z2 / 644,903,446 B B5Z3; PAF BLOW5 92,604,020 / 91,908,126 B; test1
  4,048,238 B.
- **ONTC archive (Wave 6E, 7A, 7C, 8D)**: 16-member representative corpus archive
  1,724,511,114 B (ONTC v2) → 1,610,350,362 B (Wave 7C CRR1 recipe) → 1,590,048,095 B
  (Wave 8D ONTC v2 metadata/LZMA/SV-VCF4) → **1,588,552,216 B** (`41e44ef4…`, final build,
  BAMZ v6 members; 174,357 chunks, 212 blocks; -1.354% vs Wave 7C, -38.91% vs raw
  2,600,545,666 B, -32.19% vs tar+zstd 2,342,583,675 B). Wave 7A joint FASTQ+BAM archive
  105,824,256 B (`cfb3f536…`, ONTC v2 writer; 48.10% of the strongest per-file pair
  219,077,969 B; -1.248% vs v1 107,161,847 B).
- **Compiler and performance (Wave 4C, 5C, 5D, 5B, 8A2, 8B, 8C, Blood v0.0.26/0.0.28)**: bounded
  peak RSS on FQZ9/FAST5/SLOW5/BAMZ v4 (Wave 4C); Blood v0.0.26 upgrade (build 11,482,227 B
  `30f2587b…`, 272/272 tests, 19/19 A/B byte-identical) and Blood v0.0.28 upgrade (build
  11,333,923 B `8494d77e…`, 276/276 tests, 28/28 A/B byte-identical).

### Fixed

- **Legacy compatibility (Wave 4A)**: added decode-only legacy paths and 50 golden fixtures
  for FQZ2, FQZ4 v1, FQZ6, VCF1/VCF2/VCF3, BEDZ v1, BAMZ v2/v3/v4/v5, SKAL, SF01 v1, and
  SFMD v2; legacy conformance 50/50 (16 legacy, 34 current) on the final build.
- **x86-64 scalar decode (Wave 8R, `6379e87`)**: fixed duplicate-lane handling in
  `scm3_scalar_group_n`/`scm3_scalar_state_group` (`src/ffi/scm_kernel.c`) and the missing
  `r = 0` reset plus NEON-order summation in scalar `mlp_probs` (`src/ffi/sf_codec.c`) after
  Linux run 52817184646 failed 8/49 legacy fixtures.
- **BAMZ v4 decode model on non-SME hosts (Wave 8 H2f, `f201204`)**: `bamz2_container_decode`
  loads the v4 quality model for v4 payloads instead of the v5 model, fixing legacy `bamz4`
  fixtures on x86-64 Linux and arm64 without SME (pre-H2f builds `49109b2a…`/`97b5583b…`
  failed with `CodecError.ChecksumMismatch`; Linux run 52885828860 exposed it).
- **BAM2 multi-block random access (Wave 8E)**: fixed v5 `AUX` delta self-append
  use-after-free, restored dedup-plan primaries on primary-block decode, resolved transitive
  MM6 kind-2 primaries across blocks, and made SF random-access errors clean.
- **ONTC metadata OOB bounds checks (Wave 8F, D26)**: `open_archive` now bounds-checks every
  ONTC v1/v2 metadata length/count field before indexing; crafted metadata with recomputed
  CRCs returns clean `CorpusError.Invalid` (exit 1) instead of a `bounds_check` trap.
- **Platform fixes (Wave 4B, 5F, 5G)**: POD5 `get-read` UUID lookup, BAM2 multi-block support,
  linear FQZ5 `info --deep`, FQZ9 stdin without temp files, clear SF errors, recovery temp
  cleanup, clear missing-sidecar errors (`record index not found: <path>.oidx (build it with:
  ontzip index build <container>)`), and 2 GiB streaming round-trips for FASTQ/BAM/VCF/signal.
- **Wave 2H1 red-team fixes**: 14 bugs fixed during the first full conformance/red-team pass
  (26,266 corrupt cases, 18 accepted_invalid bam2, 0 serious findings).

### Security

- Final-build red-team verification on `fd59bc10…` (2026-12-31): **0 serious findings**.
  Corrupt 16 codecs / 28,616 cases (28,566 clean_fail, 50 accepted_invalid bam2); fuzz 21
  targets / 1,856 cases (1,280 file + 576 payload); stream 22/22; cross_version 47/47 (21
  legacy); platform 33/33 (new `bamz6_mm6` probe; `ontc_cram_recipe` oob=74 all clean fail);
  audit 39 probes (38 ok / 1 info / 0 defects). Details in `docs/REDTEAM_WAVE4.md` §13.10.
- **ONTC metadata OOB (D26)** fixed in Wave 8F; regression tests added in
  `tests/corpus_tests.blood` and the platform probe.
- Apache-2.0 license and full third-party license inventory added in Wave 8R
  (`LICENSE`, `docs/THIRD_PARTY_LICENSES.md`).

### Deprecated / decode-only

- The current encoder writes current formats only. Decode-only legacy payloads: `FQZ2`,
  `FQZ4` v1, `FQZ6`, `VCF1`, `VCF2`, `VCF3`, `BEDZ` v1, `BAMZ` v2/v3/v4/v5, `SKAL`, `SF01`
  v1, `SFMD` v2. ONTC v1 archives remain readable alongside ONTC v2; old readers fail cleanly
  on newer formats (`CodecError.BadMagic`, `corpus: unsupported: unknown outer recipe`,
  `corpus: invalid: bad version`) with no silent misdecode. See `docs/COMPATIBILITY.md`.

### Known limitations (v1.0.0)

- **No `--version`/`version` command**: the CLI does not recognize `--version`, `version`, or
  `-V` (exit 2, `ontzip: unknown command: ...`). `package.blood` declares version `0.1.0`, and
  the Python package reports `ontzip.__version__ == "0.1.0"` (pyproject `0.1.0`). Identify a
  build by its SHA-256 and by `ontzip codecs` / `ontzip info` / `ontzip selftest`; see the
  version-reporting note in `docs/RELEASE_NOTES_v1.0.0.md`. A `version` command and
  `package.blood` bump are planned for a post-1.0.0 release because bumping the package
  version changes the binary bytes and invalidates the verified build hashes.
- **Original compression targets not met**: the ≥ 20–40% signal and ≥ 30–50% FASTQ size
  targets are not met on signal (causal floor ~6.55–6.62 b/s; best SF v3 6.09998 b/s on
  plasmid POD5) and only partly met on FASTQ (FQZ10 76,417,107 B).
- **Speed/ratio trade-offs**: SF v3 is whole-file/sequential (block decode of SF01 block 0
  only; verify/random access unsupported); FQZ9/FQZ10 are whole-file and slow (~1–2 MB/s),
  requiring UUID-headered 4-line FASTQ and rejecting gzip input directly (pipe `gzip -dc`);
  BAMZ v5/v6 are slow max-compression paths; CRAM is sequential with no record random access
  and supports methods 0/1/2/3/5/8 (bzip2/lzma decode macOS only; methods 4/6/7 and tok3
  arith rejected); FST2 is slower than SFSH 8T and 0.48–0.94% larger than SCM3 8M.
- **ONTC/format details**: the CRAM recipe encoder is version-dependent (htslib 1.25 /
  htscodecs 1.6.7 / libdeflate 1.27; raw/gzip/rANS Nx16 methods only; falls back to raw on
  mismatch); `corpus range` on BAM/BAM2 uses a temp-file decode path and POD5/CRAM reject
  range; BEDZ gzip/BGZF input is logically lossless (decode emits plain BED); `enc --codec
  auto` on PQT0 emits PQTZ directly (use `table dec`; `info`/`verify` do not apply).
- **CLI help footer**: the built-in `--help` footer still describes `corpus create` as ONTC
  v1; the current writer emits ONTC v2 (see `docs/PLATFORM.md` §22–24 and
  `docs/USAGE.md`).
- **Python API scope**: the `python/ontzip` package (version 0.1.0) is a pure-stdlib
  subprocess wrapper around the CLI; there is no shared library or C ABI yet (`libontzip`
  feasibility and the path to a C ABI are in `docs/ARCHITECTURE.md` Wave 9D).

### Release preparation (Wave 9E, 2026-12-31)

- Added `CHANGELOG.md`, `docs/RELEASE_NOTES_v1.0.0.md`, and `docs/QUICKSTART.md`; added the
  v1.0.0 release banner and documentation pointers to `README.md`; filled missing entries in
  the `docs/README.md` index (`QUICKSTART`, `RELEASE_NOTES_v1.0.0`, `CHANGELOG`, `PLATFORM`,
  `COMPATIBILITY`, `REDTEAM_WAVE4`, `BLOOD`, `RESEARCH`).
- Refreshed current-build headers to `00d814e` (build base `caa61a3` + H2f fix
  `f201204`, build `fd59bc10…`) and updated stale Linux runtime references to GitHub Actions
  run 52886454198 on the final build `095e2801…` (50/50 legacy, 9 byte-exact round-trips) in
  `README.md`, `docs/SPEC.md`, `docs/RESULTS.md`, `docs/PLATFORM.md`, `docs/USAGE.md`,
  `docs/ARCHITECTURE.md`, and `docs/CROSSCOMPILE.md`.
- Corrected stale current-build claims about BAMZ v5 (current encoder is BAMZ v6) and
  refreshed the README daily-driver/cold-archive rows for BAM2 and ONTC to the final-build
  numbers.
- Rebased onto `7972e86` (Wave 9D: Python API package + docs; docs/Python only, no Blood/C
  changes) and documented the Python API alongside the release notes, quickstart, and index;
  `python3 -m unittest discover -s python/tests -v` passes 16/16.
- No source, build, format, or binary changes: `build/ontzip` remains 11,416,851 B sha256
  `fd59bc10c94a525dec5eeaaa291aaa54a49bce8cc8bf351cdabd0930ead345fc` and
  `build/ontzip-linux` remains 11,782,048 B sha256
  `095e280108643e3a70650e719a918e4dc78c049b384b5bcc96b9d1894457dc1e`.
- Version reporting documented rather than changed (see Known limitations); recommended
  follow-up: add `version`/`--version` printing `ontzip 1.0.0` plus build info, bump
  `package.blood`, re-run full conformance/red-team/Linux verification, and re-tag.
