# ONTZ v1.0.1 release notes (released 2027-01-01 — tag `v1.0.1` on the H2i-verified `main` `8e58609` tree)

**Status:** v1.0.1 released 2027-01-01 as tag `v1.0.1` and GitHub release, fully verified by
the Wave 11+12 H2i pass on `main` `8e58609` (2027-01-01; the verification ran on build base
`6d85ab1`, and the two H2i commits after it — `dba7c88` Linux workflow pin and `8e58609`
docs/conformance/red-team/fixtures — leave the binaries byte-identical). The tag points at the
docs-only release-status commit on top of `b87af1e`/`8e58609`, so the tagged tree carries
these notes with the same H2i-verified binaries (`999bfd1d…` / `cc915742…`); the `v1.0.0` tag
remains at `4b3cb84` and its release artifacts are unchanged.
**Repository:** <https://github.com/Timmy6942025/ontzip>
**License:** Apache-2.0 (Copyright 2026 Timmy Thomas)

ONTZ is a standalone, lossless compression suite for Oxford Nanopore Technologies data,
written in [Blood](https://github.com/anomalyco/blood) v0.0.28. Version 1.0.1 is a
post-1.0.0 update that combines the Wave 10A–10D changes (native C library `libontzip`, a
`version` command, faster ONTC create/verify and streaming VCF/BED range reads, faster BAMZ
multi-block standalone decode/random access) with the Wave 11A/11B/11C/11D and Wave 12A/12B
changes (four fixes for observations disclosed by Wave 10 H2h, BAM/BAM2 partial range decode
for ONTC reads, an ONTC block-codec selection fix, the Python in-process `libontzip` backend,
the ONTC DNA-CM block codec, and VCF4 side-stream compression), verified end-to-end in the
Wave 11+12 H2i pass. See [CHANGELOG.md](../CHANGELOG.md) for the full history and
[QUICKSTART.md](QUICKSTART.md) for copy-paste commands with expected outputs.

## Release artifacts (v1.0.1, `main` `8e58609` tree)

| Artifact | Platform | Size | SHA-256 |
|---|---|---:|---|
| `build/ontzip` | macOS arm64 (native) | 11,666,019 B | `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5` |
| `build/ontzip-linux` | static x86-64 Linux (stripped ELF, `BLOOD_CPU=x86-64-v3`) | 12,048,096 B | `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e` |
| `build/libontzip.dylib` | macOS arm64 shared library (`make lib`, ABI v1) | 10,202,860 B | `d540b3c6953b14aa2069d7928fd71d16e985fdea8e88537fda8dc8fdb6e6ce9a` |
| `build/libontzip.a` | macOS arm64 static archive (`make lib`, ABI v1) | 14,992,040 B | `6c2ec5b666ef5edb96374314019624afcf0c5b8b778c03a416882568bc4ba4ef` |
| `include/libontzip.h` | public C header (ABI version 1, library version `1.0.1`) | 12,370 B | `b4d5764393372fee4de408b90af612252cc9985bdf67b330410d0a6b3f9ba2e6` |

Both CLI binaries are built from the verified tree at `main` `8e58609` (build base `6d85ab1` =
Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` /
Wave 11A/11D `8e2f4d8` / Wave 10 H2h `3ecd996`) with Blood v0.0.28; the two commits after
`6d85ab1` are the Linux workflow sha256 pin (`dba7c88`) and the H2i docs/conformance/
red-team/fixtures commit (`8e58609`). `make lib` does not change either CLI binary hash. A
Linux `.so`/`.a` library build is not verified in this release (see
[C_LIBRARY.md](C_LIBRARY.md)). The v1.0.0 release binaries remain `build/ontzip` 11,466,707 B
`79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd` and `build/ontzip-linux`
11,817,248 B `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`. The earlier
Wave 10 H2h v1.0.1 candidate (`5b95cba`, `bf2b6537…` / `2cfa8746…`) and the intermediate
Wave 11/12 builds — Wave 11A `86315f12…` / `3d22eaac…`, Wave 11C `13e29b8d…` /
`7a65e53d…`, Wave 12B `4afd26f9…` / `50b2c74b…`, Wave 11B `2d1052a7…` / `0f03ce1e…` — are
superseded by the final H2i-verified build above; the Wave 12A rebased tree already produced
`999bfd1d…` / `cc915742…`, and H2i re-verified the same binaries on `main` `8e58609`.

## What's new in 1.0.1

### Wave 10 (post-v1.0.0 changes)

- **Version reporting (Wave 10B):** `./build/ontzip version`, `--version`, and `-V` exit 0 and
  print `ontzip 1.0.1`, `container: ontz-v1 (version 1)`, `codecs: 14`. `package.blood` and
  the Python package (`python/pyproject.toml`, `ontzip.__version__`) are `1.0.1`. `--help`
  lists the command and describes the ONTC v2 writer and current `corpus range` rules.
- **Native C library `libontzip` (Wave 10A):** ABI v1 / library version `1.0.1` in
  `include/libontzip.h`, implemented in `lib/capi.blood` + `lib/libontzip_shim.c` over the
  in-process platform API (no shelling out). 15 exported symbols: version/error/free helpers,
  file encode/decode/verify, buffer encode/decode (24-byte `ontzip_buf`), and `ontzip_info_json`.
  `make lib` builds `build/libontzip.dylib` + `build/libontzip.a`; `make lib-test` runs a C
  smoke test against both libraries, checks the exported symbols, and runs 13 Python `ctypes`
  tests. The C ABI lives in `lib/` (excluded from the root package via `unloaded`) and is
  staged into `build/.libpkg`, so the CLI binaries stay byte-identical. See
  [C_LIBRARY.md](C_LIBRARY.md).
- **ONTC create/verify speed + streaming range decode (Wave 10C):** parallel ONTC block
  compression (`src/corpus/archive.blood`), streaming in-memory VCF/BED range decode
  (`src/vcf/stream.blood`, `src/bed/stream.blood`, `src/corpus/extract.blood`), and a verify
  decode cache + BAM/light lanes with member-order output. Archives and range outputs are
  byte-identical to the v1.0.0 build. On the 16-member archive, Wave 10C measured create
  1181.19 → **1089.60 s** (-7.8%), verify 1386.62 → **1355.59 s** (-2.2%, instructions -12.9%),
  and 64 KiB range reads with RSS 1.23 GB → **120 MB** (sup), 379 MB → **101 MB** (tier1),
  836 MB → **74 MB** (BED), 2.36 GB → **102 MB** (giab), 3.05–9.21x faster (pre-rebase build
  `2a4c93d8…`, same codec/container bytes; details in [BENCHMARKS.md](BENCHMARKS.md)).
- **BAMZ multi-block standalone decode / random access (Wave 10D):** decoder-only speedups in
  `src/ffi/bamz2.c`: dependency-aware standalone block decode, row-split NEON quality teams,
  container-level batched decode for high-Q targets, and additive `--threads N` on
  `get-block`, `get-range`, `get-record`, `get-read`, `get-region`, `bam2sam`, and `index build`.
  On the 6-block slice, `get-block 0` 6.06 → **2.55 s**, `get-record 60` 6.04 → **2.31 s**,
  `get-region`/`get-range`/`bam2sam`/`index build` ~33.4 → **7.5 s**; on the full 12-block
  tumor container `get-block 0` 321.9 s, `get-block 3` 70.0 s, `bam2sam` 313.7 s, `index build`
  304.2 s (host load 2.7–25.6; details in [BENCHMARKS.md](BENCHMARKS.md) and
  [PLATFORM.md](PLATFORM.md) §28). Containers and decoded bytes are identical.

### Wave 11–12 (included in v1.0.1)

- **Python in-process `libontzip` ctypes backend with CLI fallback (Wave 11D):**
  `python/ontzip` runs `encode`, `decode`, `verify`, and `info(json=True)` in-process through
  the `libontzip` C ABI (ABI v1) when the shared library is discoverable, and falls back to
  the existing CLI subprocess backend for CLI-only features. New modules `python/ontzip/_lib.py`
  (ctypes binding to the 15 exported symbols; library discovery `ONTZIP_LIB` →
  `<repo>/build/libontzip.dylib|.so` → next to the resolved `ontzip` binary; load cache keyed
  by realpath/mtime/size), `_report.py` (reconstructs the CLI `enc --json` / `verify --json`
  reports and format/codec detection), and `_errors.py` (`OntzipError`,
  `OntzipNotFoundError`, `OntzipTimeoutError`, `OntzipLibraryError`,
  `OntzipUnsupportedError`). Every module function and `Ontzip` accepts keyword-only
  `backend="auto"|"lib"|"cli"`; `find_library()` is exported. Byte-identical containers
  across 21 encode cases (`fastq`, `auto`, `signal`, `signal-scm2`, `vcf`, `bed`, `bam`,
  `bam2`, `cram`, `pod5`, `fast5`, `slow5`, `fastq-nn`, `fastq-cons`, `store`, `delta`,
  `ref-fastq`, `signal-sf`, `fast5-sf`, `slow5-sf`, gzip FASTQ), identical `EncodeResult`/
  `VerifyResult`/`info` fields and decoded bytes. `python/tests/test_lib_backend.py` adds 17
  tests; Python suite **46/46** with the library built (21 run / 25 skip without it). No
  Blood/CLI/library code changed; binaries were byte-identical before and after.
- **Four fixes for observations disclosed by Wave 10 H2h (Wave 11A):**
  - **ONTC `corpus range` BGZF recipe validation:** `validate_bgzf_recipe_meta` (bounds,
    `comp_id` in `{0,1,2}`, sum `raw_len` == `logical_size`, sum `comp_len + 26` ==
    `raw_size`), `verify_exc_payload` for `COMP_EXC`, and rejection of unknown `comp_id` in
    `bgzf_process_block`; crafted recipes (`n_blocks=0`, `comp_len` reduced by 8) now fail
    cleanly with exit 1 (`bgzf recipe content size mismatch` / `bgzf recipe output size
    mismatch` / `bad bgzf recipe block`), matching `verify`/`extract`; valid ranges unchanged.
  - **`.oidx` sidecar container binding:** sidecar format v3 (`INDEX_VERSION=3`, 128 B header,
    32-byte container SHA-256 at offset 96; `RecordIndex.container_sha256`) plus
    `validate_record_index` / `validate_sidecar_file` checking container size, block size,
    block count (block-indexed formats) and v3 container SHA-256. Cross-container sidecars and
    tampered-SHA sidecars (even with resealed CRCs) are rejected cleanly (exit 1, `sidecar
    container size mismatch` / `sidecar container sha256 mismatch`) instead of returning
    wrong record bytes; legacy v1/v2 sidecars remain readable with the same size/block-size/
    block-count validation; a missing `--index` path is still ignored.
  - **VCF gzip/BGZF prefix larger than `--block-size`:** `VcfIn.next_block` calls
    `fill_raw(bs + 1)` when the raw buffer is empty or mode is still undetected, so a
    gzip/BGZF prefix larger than the block size still triggers mode detection. On a 67,151 B
    gzip VCF (378,629 B raw, 10,000 records) with `enc --codec vcf --block-size 16384`:
    39,925 B container (9.484x, 24 blocks), `dec` byte-exact to raw VCF, `verify` 24/24; the
    BGZF variant `corpus create --codec-block-size 16384` verifies OK and `corpus range`
    returns rc 0.
  - **`--help` `--threads N`:** `print_usage` now lists `[--threads N]` on `index build`,
    `get-block`, `get-range`, `get-record`, `get-read`, `get-region`, and `bam2sam`.
- **ONTC block-codec selection fix (Wave 11C):** `compress_block` now always tries zstd-19 and
  stores `BLOCK_ZSTD` whenever `comp_len < raw_len`; LZMA is tried only when zstd-19
  compresses the block by ≥1%, instead of gating both candidates on a zstd level-1 probe. The
  old probe rejected all 182 raw blocks; 28 of them store as zstd-19, saving **386,938 B** of
  block bytes (raw 235,058,478 → zstd 234,671,540 B; largest single-block savings include block
  54 62,210 B, block 73 51,289 B, and 22 `uhr_rna004_20k.blow5` blocks 9,236–12,324 B each).
  Full 16-member archive: **1,588,165,398 B** sha256
  `ad907ab89da3f28dcfda144346a8e964dd2f6d968fa11eb9aa7ed5610419968a` vs baseline
  **1,588,552,216 B** `41e44ef4…` = **−386,818 B** (blocks −386,938 B; metadata +120 B from
  block-table codec/comp_len/data_off changes; metadata raw unchanged 1,958,086 B; 154 raw /
  30 zstd / 28 LZMA blocks, was 182/2/28). Create 1,362.63 s real / 4,084.39 s user / 10.19 s
  sys, max RSS 4,116,758,528 B at load ~31. No format, version, block-codec ID, reader, or
  metadata-layout change; old readers accept the new archive because `BLOCK_ZSTD = 1` was
  already supported in v2. Regression test: "corpus zstd19 compresses blocks missed by zstd1
  probe". Rejected experiments are recorded in [EXPERIMENTS.md](EXPERIMENTS.md) and
  [BENCHMARKS.md](BENCHMARKS.md): per-block brotli q11 (full-archive potential −1,836,393 B
  but +860,407 B binary, 35 vendored C files, new codec ID / compatibility break, ~2.7× LZMA
  block CPU, and superseded by DNA-CM), LZMA parameter tuning (fixed alternatives worse;
  per-block best ≤608 B), zstd22/long window (negligible), metadata alternatives (worse),
  and a CRAM-forced-raw control archive (1,698,664,705 B `d1e304a8…`; the CRAM recipe saves
  110,112,489 B = 6.482% of control; Wave 7C's −6.620% decomposes as −6.408% recipe/metadata
  and −0.212% unrelated container codec/writer changes).
- **BAM/BAM2 partial range decode for ONTC `range` (Wave 11B):** ONTC `corpus range` on
  BAM/BAM2 ONTZ+BGZF members now validates the full container SHA-256/size, builds the BAM
  reference in memory from FASTA-recipe content chunks when possible (fallback: materialized
  temp FASTA), decodes only the overlapping ONTZ blocks, and rebuilds only the requested BGZF
  blocks; no decoded BAM temp file or full decoded BAM buffer is created and empty ranges
  validate the container without inner decode/rebuild. Outputs are byte-identical to the
  original file slices. Measured on the full 16-member archive against the Wave 11A baseline
  (one run each on the shared host; all outputs SHA-256-matched): `demo.bam` block 3
  253.87 → **162.52 s** wall, RSS 1118.3 → **535.2 MiB** (lower-load run 76.36 s);
  `demo_normal.bam` block 0 335.93 → **114.29 s**, RSS 415.9 → **204.3 MiB** (2.94× wall,
  2.04× less RSS); `demo_tumor.bam` block 3 392.88 → **86.17 s**, RSS 1138.7 → **783.2 MiB**
  (4.56× wall, 1.45× less RSS); empty/clamp ranges 0.62–1.74 s. Multi-block and high-QUAL
  (`sum_q * 4 >= n_total * 3`) ranges keep the container batched decode (tumor boundary
  327.56 s / 771.7 MiB, start q=12 337.20 s / 758.1 MiB vs baseline 1138.7 MiB). New test
  "corpus ontz bam2 partial range decode" plus `legacy_bam2_v5` partial range checks.
- **VCF4 side-stream compression (Wave 12B):** per-block LZMA1 side streams (method 2) and a
  container-wide side table (method 4, `FLAG_GLOBAL_SIDES = 32` on block 0) inside VCF4 v1;
  payload magic `VCF4` and version 1 are unchanged and the new methods/flags are append-only.
  Sizes (32 MiB blocks, 4T): GIAB `20,601,834 → 20,599,877 B` (−1,957; sides 18,180 → 16,143);
  Tier1 `10,469,194 → 9,795,367 B` (−673,827, −6.436%; sides 9,269,797 → 8,594,534); SUP
  `20,639,970 → 19,668,485 B` (−971,485, −4.707%; sides 19,680,369 → 18,708,254); SV pair
  `31,109,164 → 29,463,852 B` (−1,645,312, −5.29%); combined **−1,647,269 B**. Decoded SHA-256
  unchanged (`de5edef1…` / `acb72e39…` / `787c06c9…`). Trade-offs measured back-to-back
  (load 15–30): encode SUP 6.64 → 52.56 s wall / 20.32 → 61.48 s user / RSS 845 → 1,818 MB;
  Tier1 8.00 → 22.23 s / 19.81 → 26.88 s user / RSS 660 → 841 MB; GIAB 7.60 → 9.21 s wall
  (user 12.52 → 13.14 s) / RSS 257 → 391 MB; decode 4T SUP 0.25 → 0.41 s / RSS 378 → 564 MB;
  Tier1 0.21 → 0.48 s / RSS 229 → 270 MB; GIAB 6.42 → 6.10 s / RSS 181 → 186 MB; random access
  pays the whole-table decompression (~0.4 s Tier1) because the global table lives in block 0.
  New `src/ffi/vcf_side.c` wraps `sf_lzma_alone_compress_ex` / `sf_lzma_alone_decompress`
  through the existing `ZstdC` service; `rnames_dict` stays raw; method 3 is reserved for
  DNA-CM and not emitted. DNA-CM for REF/ALT was evaluated and rejected for default use
  (against whole-stream LZMA it saves only ~57 KB across the four REF/ALT streams at ~20 s
  extra decode and ~335 MB/state). Tests: +3 VCF tests (310/310 at Wave 12B).
- **ONTC DNA-CM block codec (Wave 12A):** append-only ONTC v2 block codec
  `BLOCK_DNA_CM = 3` (`src/ffi/dnacm.c`): pure-integer context-mixing coder for DNA/FASTA
  blocks (direct context orders 1..8 plus hashed orders 10,12,14,16,18,20,24,32 at 2^23 states,
  count-adaptive 22-bit probability + 10-bit count state maps, 4-context logistic mixer,
  16/24-mer verified match model, RLE-framed non-ACGT mask, arithmetic coder; embedded
  stretch/squash tables; no libm). The encoder tries DNA-CM after zstd-19/LZMA on candidate
  blocks (64 B..256 MiB, no NUL bytes, ≥90% uppercase A/C/G/T) and keeps it only when strictly
  smaller; `corpus create --no-dna-cm` opts out. `open_archive` accepts codec 3; old readers
  reject archives with DNA-CM blocks cleanly at open (`corpus: invalid: bad block table entry`,
  exit 1, no partial output). On the 28 DNA blocks (0–27) of the 16-member archive: LZMA
  53,490,329 → DNA-CM **50,827,639 B** = **−2,662,690 B (−4.9779%)**, 1.828031 → **1.737034**
  bits per ACGT base (per-block saving 0.99%–7.12%; blocks 28 and 55 stay zstd). Full
  16-member archive measured on `7c402ac` + Wave 12A: **1,585,502,696 B** sha256
  `19d4e2851d13ccd34d5f6c6b608aca105e5f2a21d8f1ecbe0ac9bc1dc676f009` (154 raw, 30 zstd, 0 LZMA,
  28 DNA-CM) vs Wave 11B baseline **1,588,552,216 B** `41e44ef4…` = **−3,049,520 B
  (−0.1920%)** and vs Wave 11C **1,588,165,398 B** `ad907ab8…` = −2,662,702 B; create
  1,190.17 s real / 4,030.19 s user / 9.59 s sys, max RSS 4,605,132,800 B; verify OK 16/16
  1,171.79 s real / 3,343.34 s user / 7.21 s sys, max RSS 3,760,013,312 B. Parallel block
  prefetch for chunked member extraction (`ParChunks`, windows of `clamp(threads, 1, 4)`)
  gives `demo.fasta` extract 35.99 s / 1,470,152,704 B RSS at `--threads 12` and 100.07 s /
  393,543,680 B at `--threads 1`, `chr20.fna` 8.19 s / 1,466,548,224 B at 12T and 25.94 s /
  393,461,760 B at 1T (all SHA-256 = source). Trade-offs: create peak RSS rises to ~4.61 GB
  (+0.5 GB vs Wave 11C) because up to 8 workers hold ~380 MB encoder state each; single-thread
  DNA-CM decode is ~2.1–2.4 MB/s output; `--no-dna-cm` reproduces the Wave 11C zstd-19/LZMA
  selection (chr20.fna archive 14,324,590 B `51045106…`, 8 LZMA blocks).

### Tests

**312 Blood tests** (Wave 10 304 + Wave 11C 1 + Wave 11B 1 + Wave 12B 3 + Wave 12A 1 + Wave 11A 2),
**46 Python tests** (16 existing subprocess + 13 ctypes + 17 lib-backend/parity), `make lib-test`
C smoke + 13 ctypes tests, and new red-team probes (`ontc_stream_range`, `bamz_random_access`,
`version_command`, `libontzip_error_paths`, `ontc_dna_cm`, `vcf4_side_streams`, `ontc_bam_range`,
`help_no_dna_cm`, `dna_cm_opt_out`, `corpus_range_overflow`).

## Verification on the final build (`999bfd1d…` / `cc915742…`, main `8e58609`)

The Wave 11+12 H2i pass ran on `main` `6d85ab1` (build `999bfd1d…`) and landed its docs,
conformance, red-team and fixture refresh as `8e58609`; **no product code changed in H2i**
(`src/`, `lib/`, `include/`, `package.blood`, `Makefile` untouched).

- **Root gates:** `blood check` ok; `blood lint` 0 findings (1 pre-existing advice
  `src/cram/cram.blood:113`); `blood test --timeout 120` **312/312**; `./build/ontzip selftest`
  **34/34**; legacy conformance **50/50** (16 legacy, 34 current; `docs/conformance/
  legacy_fixtures.{json,md}` refreshed for `999bfd1d…`); `make lib-test` ok (C smoke against
  both libraries, 15 exported symbols match the header, 13 ctypes tests); `python3 -m unittest
  discover -s python/tests` **46/46** (16 subprocess + 13 ctypes + 17 lib-backend/parity);
  `make linux` ok (`build/ontzip-linux` 12,048,096 B `cc915742…`). `--version` prints
  `ontzip 1.0.1`, `container: ontz-v1 (version 1)`, `codecs: 14`.
- **Full conformance matrix fresh on `999bfd1d…`** (5 balanced queues,
  `tools/conformance.py --wave2 --timeout 21600`, explicit selection of the 70 runnable
  experiments; window 2027-01-01T05:44:21Z–07:36:30Z, merged 07:36:57Z): **70 experiments /
  135 entries / 25 corpora, 0 failures, 0 probe failures, 0 skipped**, **2,011/2,011**
  edge-case checks, **72/72** extra checks, every entry `build_sha256=999bfd1d…`. All 129
  H2h entries are present with identical decoded SHA-256 and only the 9 VCF4 `comp_bytes`
  changes (3 experiments × GIAB/SUP/Tier1), plus 6 added `integrated-cli-bam2-1t` /
  `integrated-cli-bam2-ref-1t` entries (3 bam corpora each; +102 edge checks, +6 extra checks).
  See [conformance/README.md](conformance/README.md) and `docs/conformance/results.json`.
- **Red-team suites fresh on `999bfd1d…`** (2027-01-01T06:10:13Z–06:26:18Z, 965 s):
  **`serious_total=0`** — corrupt 16/16 codecs / **28,616 cases** (28,566 `clean_fail`, 50
  `accepted_invalid` bam2, non-serious), fuzz 21/21 targets / **1,856 cases**, stream 22/22,
  cross_version 47/47 (21 legacy), platform **38/38** (35 previous + `ontc_dna_cm`,
  `vcf4_side_streams`, `ontc_bam_range`), audit **46 probes** (43 ok / 3 info / 0 defects; 43
  previous + `help_no_dna_cm`, `dna_cm_opt_out`, `corpus_range_overflow`); details in
  [REDTEAM_WAVE4.md](REDTEAM_WAVE4.md) §13.14.
- **Combined 16-member ONTC archive on the final tree:** **1,583,848,593 B** sha256
  `90715720e24c6bc036662fd60197c5bf6e7963d46b719add320da00a62ef4444` (16 members, 3 refs,
  174,194 chunks, 212 blocks: **153 raw, 31 zstd, 0 LZMA, 28 DNA-CM**; create 1,393.82 s real
  / 4,313.63 s user / 17.50 s sys, max RSS 4,540,497,920 B at load 5.52→15.62) vs Wave 12A
  archive 1,585,502,696 B `19d4e285…` = **−1,654,103 B (−0.1043%)** (VCF4 member content
  −1,647,269 B; metadata raw −815 / comp −399 B; block re-chunking −6,435 B, one block
  raw→zstd) and vs Wave 11B baseline 1,588,552,216 B `41e44ef4…` = **−4,703,623 B (−0.2961%)**.
  `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus
  info`), **2,362.71 s real / 5,452.64 s user / 14.91 s sys, max RSS 2,366,062,592 B**
  (06:07:41Z→06:47:04Z, load 15.62→26.92). Old readers `bf2b6537…` / `86315f12…` /
  `4afd26f9…` / `2d1052a7…` reject the archive cleanly (`corpus: invalid: bad block table
  entry`, exit 1).
- **Extracts and range reads on the final archive:** full extracts streamed to SHA-256 match
  the source and `corpus info` member SHA-256 — `demo.fasta` (238,627,688 B) 41.08 s /
  1,463,517,184 B RSS at 12T and 113.41 s / 394,100,736 B at 1T; `chr20.fna` (65,518,244 B)
  11.31 s / 1,466,499,072 B at 12T and 29.57 s / 393,428,992 B at 1T; the 4 routed VCF/BED
  members (`giab_hg001_happy.vcf.gz` 11.22 s / 359.6 MB RSS, `hg002_sup_wf_sv.vcf.gz` 4.53 s /
  816.9 MB, `hg002_sv_tier1_v0.6.vcf.gz` 5.16 s / 305.9 MB, `chrom_acc_pba15156_pileup_A0.bed.gz`
  8.96 s / 355.6 MB at 12T); the 3 BAM members (`demo.bam` 271.30 s / 1,257,865,216 B RSS,
  `demo_normal.bam` 233.47 s / 714,129,408 B, `demo_tumor.bam` 329.74 s / 918,110,208 B at
  12T). Routed VCF/BED range reads: **12/12 byte-exact** vs the original source file slices
  (4×64 KiB main ranges + 0+100 + 50,000,000+131072 + tail clamps 868 / 38,211 / 48,955 B +
  empty range 0 B `e3b0c442…` + 0+100), 0.17–1.43 s each, max RSS 57.5–346.8 MB. BAM partial
  ranges (Wave 11B path): **8/8 byte-identical** to the original `corpora/wave2/*.bam` slices
  (SHA-256 `1017f9a6…`, `941893a3…`, `f76bc4bc…`, `db391fa6…`, `ff5a79ec…`, `210a366a…`,
  `e3b0c442…`, `41f45e0c…`); bad requests (non-numeric offset/length, negative, missing
  member, 2^63 with len 0) fail cleanly rc=1–2.
- **VCF4 re-measured on the final build:** GIAB **20,599,877 B** (`de5edef1…`), Tier1
  **9,795,367 B** (`acb72e39…`), SUP **19,668,485 B** (`787c06c9…`); decoded SHA-256 = source
  for all three; sizes/container hashes equal the Wave 12B landing numbers.
- **`--no-dna-cm` opt-out:** `chr20.fna` archive **14,324,590 B** sha256
  `51045106b8e05fdfb36ebeeb949899fbd3296afcdf9aae08aeb2aa5ae488ddf3`, 8 LZMA blocks, 0
  DNA-CM; verify OK; extract SHA-256 = source.
- **x86-64 Linux runtime verification:** release `linux-verify-20261230` asset `ontzip-linux`
  12,048,096 B digest `sha256:cc915742…`; GitHub Actions run **53097702144** (head `dba7c88`,
  2027-01-01, success): asset sha256 verified, `ELF 64-bit LSB executable, x86-64, statically
  linked, stripped`, `selftest` 34/34, `corpus selftest` OK, legacy conformance 50/50 (16
  legacy, 34 current), 9 byte-exact round-trips (`signal-scm3`, `fastq`, `fastq-nn`, `vcf`,
  `bed`, `pod5`, `bam --ref`, `bam2 --ref`, `signal-fst2`).
  `.github/workflows/linux-verify.yml` sha256 pin updated to `cc915742…` (`dba7c88`).
- **`docs/QUICKSTART.md` walkthrough** re-run end-to-end on `999bfd1d…`: **67/67 commands,
  failures=0, 88.5 s**; every container size and SHA-256 matched the captured outputs
  (including `.oidx` v3 sidecars tumor 112,909 B `4c54aa13…` and signal 6,738 B `aa50a5de…`,
  VCF4 sizes, Python 46/46 tests).

## Compatibility

- **ONTZ v1 container and payload formats unchanged from v1.0.0:** Wave 10–12 changes are
  decoder/validation/performance work, append-only ONTC/VCF4 additions, or writer-only
  selection changes; legacy fixtures **50/50** (16 legacy, 34 current). See
  [COMPATIBILITY.md](COMPATIBILITY.md) for the full payload matrix and policy.
- **ONTC v2 block codec ID 3 (`BLOCK_DNA_CM`, append-only):** block codecs are `0` raw,
  `1` zstd, `2` LZMA, `3` DNA-CM; no ONTC version/header/metadata codec/member kind/recipe
  changes. Pre-Wave-12A readers (e.g. Wave 10 H2h `bf2b6537…`, Wave 11A `86315f12…`, Wave 11B
  `2d1052a7…`, Wave 12B `4afd26f9…`) reject archives with DNA-CM blocks cleanly at open
  (`corpus: invalid: bad block table entry`, exit 1, no partial output); new readers read
  v1/v2 including codecs 0–3. `corpus create --no-dna-cm` reproduces the Wave 11C
  zstd-19/LZMA selection. Wave 11C's zstd-19 selection change needed no reader change
  (`BLOCK_ZSTD = 1` already existed in v2).
- **VCF4 side-stream methods 2/4 (append-only):** payload magic `VCF4` and version 1 are
  unchanged; side methods are `0` raw, `1` zstd-19, `2` LZMA1, `3` reserved DNA-CM (never
  emitted), `4` container-wide slice; block 0 sets `FLAG_GLOBAL_SIDES = 32` and carries the
  container-wide side table after its fixed 20-byte prefix. Older readers reject new
  containers cleanly (`CodecError.Truncated` on block 0's gside prefix / `CodecError.Invalid`
  side method, exit 1); current readers decode all legacy VCF4/VCF3/VCF1/VCFR fixtures
  (legacy conformance 50/50).
- **`.oidx` sidecars (v3):** `INDEX_VERSION=3`, 128 B header with a 32-byte container SHA-256
  at offset 96; validated against container size, block size, block count (block-indexed
  formats) and container SHA-256. Legacy v1/v2 sidecars remain readable and are validated
  against the same size/block-size/block-count rule; a sidecar built for another container or
  with a tampered SHA-256 (even after resealing CRCs) is rejected cleanly (exit 1, `sidecar
  container size mismatch` / `sidecar container sha256 mismatch`); a missing `--index` path is
  still ignored as before.
- **Other format notes:** `corpus range` on BAM/BAM2 ONTC members validates the full container
  SHA-256/size and returns byte-identical slices; crafted BGZF recipes are rejected by
  `range` the same way as `verify`/`extract`; a gzip/BGZF VCF whose prefix exceeds
  `--block-size` now detects its mode correctly instead of storing compressed bytes as `VCFR`.

## Known limitations and observations

- **Observations left unfixed in the H2i verification-only pass** (recorded as audit `info`
  in [REDTEAM_WAVE4.md](REDTEAM_WAVE4.md) §13.14; not introduced by Wave 11/12, not fixed in
  this build):
  - `corpus range <arc> <member> 1 18446744073709551615 <out>` traps `integer_overflow` in
    `ontzip.corpus.cli.run_corpus` at `src/corpus/cli.blood:220` (exit 101); reproduced
    identically on Wave 10 H2h `bf2b6537…`, Wave 11A `86315f12…`, Wave 11B `2d1052a7…` and
    Wave 12B `4afd26f9…`; generic to the CLI wrapper, not BAM-specific (`get-range` handles
    bounds cleanly).
  - Top-level `--help` (`src/io.blood` `print_usage`) omits `--no-dna-cm` and `--no-lzma`;
    both are listed in `corpus` usage and documented in [USAGE.md](USAGE.md) and
    [PLATFORM.md](PLATFORM.md).
  - ONTC BAM/BAM2 range reads materialize the in-memory BAM reference from the ONTC FASTA ref
    member; with DNA-CM refs this decodes at ~2.4 MB/s single-thread (~103 s for `demo.fasta`
    238 MB, ~25–30 s for `chr20.fna` 65 MB; LZMA in Wave 11B decoded in ~1.7 s), raising
    empty/clamp range cost to ~103 s (verified with an empty `demo_normal.bam` range at load
    2.4: 25.33 s / 493 MB RSS, matching chr20 1T decode). Outputs are byte-exact and the range
    slice itself decodes only the overlapping BAM2 blocks.
- **Linux C library not built/verified:** `make lib` is macOS-only in this pass; `make linux`
  builds the static x86-64 CLI binary only.
- **VCF4 trade-offs:** encode wall/user and RSS increase on large VCFs (SUP 6.64 → 52.56 s
  wall, 845 → 1,818 MB RSS; Tier1 8.00 → 22.23 s, 660 → 841 MB; GIAB 7.60 → 9.21 s, 257 →
  391 MB) and random access pays the whole-table decompression (~0.4 s Tier1) because the
  global side table lives in block 0. Sizes and decoded SHA-256 values are deterministic.
- **DNA-CM trade-offs:** single-thread DNA-CM decode is ~2.1–2.4 MB/s output; `corpus create
  --threads 12` peak RSS rises to ~4.61 GB (+0.5 GB vs Wave 11C); 4-block extraction prefetch
  uses ~1.47 GB RSS at 12T vs ~394 MB at 1T. `--no-dna-cm` opts out.
- **Conformance scope:** the H2i run explicitly selected the 70 runnable experiments; the 31
  non-runnable discovery entries H2h recorded as skipped (experiment directories with no bench
  binary / no `encode_into` pair / unknown kind) are not part of this run. `bam2` corrupt
  `accepted_invalid` is 50 (non-serious/allowed).
- **Verification timings are contended:** the H2i conformance matrix, archive, extract and
  range timings were measured while several jobs shared the 12-core M4 Pro (load 4–44); byte
  sizes and SHA-256 values are deterministic, timings are not. The dedicated Wave 10C/10D/11B/
  11C/12A/12B measurements in [BENCHMARKS.md](BENCHMARKS.md) remain the reference performance
  numbers for those changes.

## Documentation

Updated for the final v1.0.1 build (H2i at `999bfd1d…` / `cc915742…`, main `8e58609`): [README](../README.md), [docs/README](README.md), [SPEC](SPEC.md),
[BENCHMARKS](BENCHMARKS.md), [RESULTS](RESULTS.md), [PLATFORM](PLATFORM.md),
[ARCHITECTURE](ARCHITECTURE.md), [COMPATIBILITY](COMPATIBILITY.md),
[EXPERIMENTS](EXPERIMENTS.md), [USAGE](USAGE.md), [QUICKSTART](QUICKSTART.md),
[PYTHON_API](PYTHON_API.md), [C_LIBRARY](C_LIBRARY.md), [REDTEAM_WAVE4](REDTEAM_WAVE4.md),
[CROSSCOMPILE](CROSSCOMPILE.md), [BLOOD](BLOOD.md), [RELEASE_NOTES_v1.0.0](RELEASE_NOTES_v1.0.0.md),
[CHANGELOG](../CHANGELOG.md), `docs/conformance/{README,results.json,leaderboard.md}`,
`docs/conformance/legacy_fixtures.{json,md}`, `docs/benchmarks/{leaderboard,specialized_baselines}.md`,
and `experiments/redteam-wave4/results/`. Earlier intermediate Wave 10/11/12 builds are labelled
as intermediate/superseded; the v1.0.0 release build `79bc926c…` / `4d847616…` is kept as the
earlier verified build.
