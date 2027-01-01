# ONTZ v1.0.1 release notes (candidate — pending tag/release)

**Status:** v1.0.1 candidate, fully verified on `main` `5b95cba` (2027-01-01). The `v1.0.1` tag
and GitHub release have **not** been created yet; the Captain creates them after this
verification pass. The v1.0.0 tag remains at `4b3cb84` and its release artifacts are unchanged.
**Repository:** <https://github.com/Timmy6942025/ontzip>
**License:** Apache-2.0 (Copyright 2026 Timmy Thomas)

ONTZ is a standalone, lossless compression suite for Oxford Nanopore Technologies data,
written in [Blood](https://github.com/anomalyco/blood) v0.0.28. Version 1.0.1 is a
post-1.0.0 update (Wave 10A–10D): it adds a native C library (`libontzip`), a `version`
command, faster ONTC archive create/verify and streaming VCF/BED range reads, and faster BAMZ
multi-block standalone decode/random access. No codec or container format changed: all 128
H2g conformance entries are byte-identical on the v1.0.1 build, and existing containers decode
unchanged. See [CHANGELOG.md](../CHANGELOG.md) for the full history and
[QUICKSTART.md](QUICKSTART.md) for copy-paste commands with expected outputs.

## Release artifacts (v1.0.1 candidate)

| Artifact | Platform | Size | SHA-256 |
|---|---|---:|---|
| `build/ontzip` | macOS arm64 (native) | 11,533,043 B | `bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432` |
| `build/ontzip-linux` | static x86-64 Linux (stripped ELF, `BLOOD_CPU=x86-64-v3`) | 11,903,328 B | `2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef` |
| `build/libontzip.dylib` | macOS arm64 shared library (`make lib`, ABI v1) | 10,153,244 B | `e7b0b5b72fd4f870355b18eb5b62d853d79ba3b4f336ce16c597c97fee936fb5` |
| `build/libontzip.a` | macOS arm64 static archive (`make lib`, ABI v1) | 14,870,672 B | `7218adadcde2937d75be2ab978ffb052975193c2b3da8b6fdb9648de4eef89e4` |
| `include/libontzip.h` | public C header (ABI version 1, library version `1.0.1`) | 12,370 B | `b4d5764393372fee4de408b90af612252cc9985bdf67b330410d0a6b3f9ba2e6` |

Both CLI binaries are built from the verified tree at `5b95cba` (Wave 10A–10D on Wave 9 H2g
`c420996`) with Blood v0.0.28; the commits after `a369aaf` are the Linux workflow sha256 pin
(`5b95cba`) and the H2h verification docs commit. `make lib` does not change either CLI
binary hash. A Linux `.so`/`.a` library build is not verified in this release (see
[C_LIBRARY.md](C_LIBRARY.md)). The v1.0.0 release binaries remain `build/ontzip` 11,466,707 B
`79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd` and `build/ontzip-linux`
11,817,248 B `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`; intermediate
Wave 10B/10C builds (`f8f79678…`/`7bc7bd37…`, pre-rebase `9fd96030…`/`ea5a8072…`) were
gates-verified only and are superseded by the final H2h build above.

## What's new in 1.0.1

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
- **Tests:** 304 Blood tests (300 + 3 Wave 10C corpus tests + Wave 10B version test), 13 new
  Python `ctypes` tests (29 total with the 16 API tests), new red-team probes
  (`ontc_stream_range`, `bamz_random_access`, `version_command`, `libontzip_error_paths`).

## Verification on the final build (`bf2b6537…` / `2cfa8746…`)

- **Root gates:** `blood check` ok; `blood lint` 0 findings (1 pre-existing advice
  `src/cram/cram.blood:113`); `blood test --timeout 120` **304/304**; `./build/ontzip selftest`
  **34/34**; legacy conformance **50/50** (16 legacy, 34 current; `docs/conformance/
  legacy_fixtures.{json,md}` refreshed for `bf2b6537…`); `make lib` / `make lib-test` ok (C
  smoke passes against both shared dylib and static archive; 15 exported symbols match the
  header; 13 ctypes tests pass); `python3 -m unittest discover -s python/tests` **29/29**
  (16 API + 13 ctypes); `make linux` ok.
- **Full conformance matrix** (fresh on `bf2b6537…`, 5 balanced queues): 68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, 1,909/1,909 edge-case checks, 66/66 extra checks.
- **Red-team suites** (fresh on `bf2b6537…`, 2027-01-01T01:22:59Z–01:43:35Z, 1236.3 s):
  **`serious_total=0`**; corrupt 16/16 codecs / **28,616 cases** (28,566 clean_fail, 50
  accepted_invalid bam2), fuzz 21/21 targets / **1,856 cases**, stream 22/22, cross_version
  47/47 (21 legacy), platform **35/35** (33 + new `ontc_stream_range` + `bamz_random_access`),
  audit **41 probes** (40 ok / 1 info / 0 defects; + `version_command` + `libontzip_error_paths`);
  details in [REDTEAM_WAVE4.md](REDTEAM_WAVE4.md) §13.12.
- **16-member ONTC archive + ranges:** 1,588,552,216 B sha256 `41e44ef4…` (16 members, 3 refs, 174,357 chunks, 212 blocks; create 1975.38 s real / 4561.50 s user / 15.85 s sys, max RSS 2,222,800,896 B at load 17.07→50.77; verify 1833.32 s real / 4395.22 s user / 11.52 s sys, max RSS 2,381,955,072 B, OK 16/16; 12/12 routed VCF/BED range reads byte-identical to full extracts, 0.15–1.50 s, RSS 48–120 MB under load 45–57).
- **BAMZ random-access feature check** on a 6-block slice of `demo_tumor.bam` (raw 5,988,139 B,
  138 records, container 1,311,142 B `66e06d32…`): index build sidecar 1,564 B `e5967c85…`
  (JSON version 2, format bam, 6 blocks, 138 records); `get-block` 0/2/5 byte-exact against raw
  slices (`af5cc9cb…`, `8baed741…`, `48dea9fc…`); `get-record 60` 24,455 B `c4c73f7a…`;
  `get-region chr20 17350000 17354000` 138 records 5,987,358 B `9137ac08…`; `get-range`
  0..5988139 equals full `dec` (`0f70b9d3…`); `bam2sam` 7,833,170 B `58b4b59f…` equals
  `samtools view -h --no-PG`. Timings under heavy concurrent verification load (load 50–66)
  were 20–160 s per command, so the dedicated Wave 10D numbers above (load 8.8–9.8) remain the
  reference performance measurements; hashes and bytes are identical. Ref-guided bam2
  commands (`index build`, `get-block`, `get-record`, `get-region`, `get-range`, `bam2sam`,
  `dec`) require `--ref corpora/wave2/chr20.fna`.
- **x86-64 Linux runtime verification:** release `linux-verify-20261230` asset `ontzip-linux`
  11,903,328 B digest `sha256:2cfa8746…`; GitHub Actions run **53068715636** (2027-01-01,
  success): asset sha256 verified, `ELF 64-bit LSB executable, x86-64, statically linked,
  stripped`, `selftest` 34/34, `corpus selftest` OK, legacy conformance 50/50 (16 legacy, 34
  current), 9 byte-exact round-trips (`signal-scm3`, `fastq`, `fastq-nn`, `vcf`, `bed`, `pod5`,
  `bam --ref`, `bam2 --ref`, `signal-fst2`). `.github/workflows/linux-verify.yml` sha256 pin
  updated to `2cfa8746…` (commit `5b95cba`).
- **`docs/QUICKSTART.md` walkthrough** re-run end-to-end on `bf2b6537…`: every container size
  and SHA-256 matched the captured outputs (signal 56,092,001 B `f41372f4…`, chrom 230,175,242 B
  `7955860b…`, reads 87,700,166 B `8a86587e…`, regions 1,214,531 B `5b4d6429…`, tumor
  109,754,801 B `7503acf8…`, sample.bam2 1,261 B `e1cd24d3…`, happy 20,601,834 B `14c8d14b…`,
  happy.pqtz 2,679,418 B `da11898d…`, demo.ontc 1,874,174 B `363a129e…`, sidecars 112,877 B
  `d16d0632…` / 6,706 B `51d0ab86…`, bam2sam `7261aa72…` / `dc516cf2…`, pod5-to-ontr 242 reads
  `b647f6ca…`, Python 29/29 tests).

## Compatibility and known limitations

- **No format change:** all codec/container payloads and ONTC archives are unchanged from
  v1.0.0; all 129 H2g conformance entries are byte-identical on `bf2b6537…`. Legacy fixtures
  50/50. ONTC v1 archives remain readable; decode-only legacy payloads are unchanged (see
  [COMPATIBILITY.md](COMPATIBILITY.md)).
- **Pre-existing observations** found while building Wave 10 probes and reproduced on the
  v1.0.0 build `79bc926c…` (not introduced by Wave 10; not fixed in this docs/tests-only
  verification pass; see [REDTEAM_WAVE4.md](REDTEAM_WAVE4.md) §13.12): `corpus range` on a
  crafted archive with a semantically invalid BGZF recipe returns exit 0 with empty/wrong bytes
  while `verify`/`extract` reject it; `get-record`/`get-region --index` accepts a sidecar from
  a different container and returns wrong bytes; `enc --codec vcf --block-size <B>` on a
  gzip/BGZF VCF with gzip prefix > `<B>` can produce an invalid container (default 8 MiB blocks
  and real corpora unaffected); `--help` omits `--threads N` on Wave 10D commands (flags work
  and are documented in [USAGE.md](USAGE.md)).
- **Linux C library not built/verified:** `make lib` is macOS-only in this pass; `make linux`
  builds the static x86-64 CLI binary only.
- **Verification timings are contended:** the H2h conformance matrix and ONTC archive timings
  were measured while several jobs shared the 12-core M4 Pro (load 25–70); byte sizes and
  SHA-256 values are deterministic, timings are not. The dedicated Wave 10C/10D measurements
  in [BENCHMARKS.md](BENCHMARKS.md) remain the reference performance numbers.

## Documentation

Updated for the final v1.0.1 candidate build: [README](../README.md), [docs/README](README.md),
[SPEC](SPEC.md), [BENCHMARKS](BENCHMARKS.md), [RESULTS](RESULTS.md), [PLATFORM](PLATFORM.md),
[ARCHITECTURE](ARCHITECTURE.md), [COMPATIBILITY](COMPATIBILITY.md),
[EXPERIMENTS](EXPERIMENTS.md), [USAGE](USAGE.md), [QUICKSTART](QUICKSTART.md),
[PYTHON_API](PYTHON_API.md), [C_LIBRARY](C_LIBRARY.md), [REDTEAM_WAVE4](REDTEAM_WAVE4.md),
[CROSSCOMPILE](CROSSCOMPILE.md), [BLOOD](BLOOD.md), [RELEASE_NOTES_v1.0.0](RELEASE_NOTES_v1.0.0.md),
`docs/conformance/{README,results.json,leaderboard.md}`, `docs/conformance/legacy_fixtures.{json,md}`,
`docs/benchmarks/{leaderboard,specialized_baselines}.md`, and `experiments/redteam-wave4/results/`.
Earlier intermediate Wave 10 builds are labelled as intermediate/superseded; the v1.0.0
release build `79bc926c…` / `4d847616…` is kept as the earlier verified build.
