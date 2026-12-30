# Wave 7A — ONTC joint FASTQ+BAM recipe (BFQ1)

Branch `wave7a` (worktree `ontzip-wt/wave7a`), base `ca259e0`
("Upgrade to Blood v0.0.26", 2026-12-30; main after Wave 6E `d3f4a6f`).
Toolchain: Blood 0.0.26 (`blood 0.0.26 (#26b18274, store vintage #33f2e756)`), samtools 1.25
(`~/.homebrew/bin/samtools`), macOS arm64 (Apple M4 Pro, 12 cores, 24 GB RAM).

This is the integration of the frontier S3 lane (`experiments/frontier-crossformat/`
in the read-only `frontier-s3` worktree, base `76a3a82`)
onto current main, with independent verification of every number below. The S3 design is kept
intact: an ONTC FASTQ member can reference an earlier ONTZ BAM member and store only a `BFQ1`
recipe (SEQ/QUAL/header/plus lines reconstructed from the decoded BAM).

## Outcome

| Item | Value |
|---|---|
| Joint archive (`demo_tumor.bam` + `tumor.fastq` + `chr20.fna`, compact chunking) | **107,161,847 B** sha256 `aded78c0b1c90285cc1fedf376bf9de0198074c9a8a1bd3727ebe3daf4046247` |
| Strongest per-file pair on the same files (BAMZ v5 + xz -9e -T4) | **219,998,610 B** (92,390,658 + 127,607,952) |
| Joint / pair | **48.71%** (saving **51.29%**) |
| Pair with ontzip FQZ5/cons 24M instead of xz | 256,710,921 B -> **41.74%** (saving **58.26%**) |
| FASTQ member cost | kind 6 (`bam-fastq`), recipe 4 (`RECIPE_BAM_FASTQ`), `BFQ1` recipe **44 B**, `content_bytes=0`, `chunks=0`; adds **105 B** to the 2-member BAM+ref archive (S3 measured 107,161,742 B -> 107,161,847 B; joint metadata comp +105 B: 38,189 vs 38,084) |
| Joint archive bytes/base (FASTQ bases 221,451,311) | 3.8713 bits/base |
| Joint archive vs combined raw (BAM decoded 382,070,490 + FASTQ 480,143,295 + ref 65,518,244 = 927,732,029 B) | 11.55% |
| Round-trip verification | BAM BGZF `3d11695b…`, decoded raw BAM `a1258890…`, FASTQ `516dd4e9…`, chr20 `0ff3eab7…` all match originals (independent extraction below) |

The archive bytes are **byte-identical** to the S3 prototype archive (same SHA-256
`aded78c0…`), built from an independently regenerated FASTQ and an independent manifest on
main `ca259e0` with Blood 0.0.26.

## Inputs (independently regenerated/verified)

| File | Size (B) | SHA-256 |
|---|---:|---|
| `corpora/wave2/demo_tumor.bam` (BGZF) | 207,601,904 | `3d11695b9c7b6110fafeec787c983dc30e62bc02eabfebc86b8280167c3cc485` |
| `demo_tumor.bam` decoded raw BAM | 382,070,490 | `a125889076873e9a212d0188724067cdbbc0581a9ea3b191a9a7712e0445981c` |
| `corpora/wave2/chr20.fna` | 65,518,244 | `0ff3eab72be69fad01973c2261b965e1e4bd6bc49b77bb858d603ffbe11456d7` |
| `/tmp/wave7a/tumor.fastq` (`samtools fastq -T '*'`) | 480,143,295 | `516dd4e999c88e63d1cd92e13d7738f7dd6e257df73aa7bec0b50bf290d48977` |

FASTQ regeneration command and checks:

```bash
~/.homebrew/bin/samtools fastq -T '*' corpora/wave2/demo_tumor.bam > /tmp/wave7a/tumor.fastq
# 480,143,295 B; sha256 516dd4e999c88e63d1cd92e13d7738f7dd6e257df73aa7bec0b50bf290d48977
# 13,525 records, 221,451,311 bases (awk over 4-line records); samtools processed 13,525 reads
```

## Ported change

`root.patch` from S3 applied onto `ca259e0` with two trivial conflicts resolved and one lint
fix:

- `src/corpus/fastq_bam.blood` (new; BFQ1 recipe encode/decode/reconstruct) copied to
  `src/corpus/`.
- `src/corpus/archive.blood`: `KIND_RECIPE_BAM_FASTQ = 6`, `bam-fastq` / `fastq-from-bam`
  manifest mode, `kind_name(6) = "bam-fastq"`, `ontzip.platform.interop.FmtC` need added to
  `encode_spec`/`encode`.
- `src/corpus/recipe.blood`: `RECIPE_BAM_FASTQ = 4`.
- `src/corpus/extract.blood`: `extract_bam_fastq` (decode referenced ONTZ BAM with
  materialized ref, verify decoded raw BAM SHA-256/size, reconstruct FASTQ, verify SHA-256/size,
  emit), dispatch on `RECIPE_BAM_FASTQ`, `FmtC` need added.
- `src/corpus/cli.blood`: usage line lists `bam-fastq (column 3 = referenced BAM member)`
  (adapted to the Wave 6E manifest-columns usage line), `FmtC` need added.
- `src/platform/interop.blood`: `push_aux_value` made `pub` for SAM aux-tag formatting.
- `tests/corpus_tests.blood`: added `FmtC` to `provide` lists; kept S3 test
  `"corpus bam-fastq joint recipe roundtrip and exceptions"` (fast implicit path 44 B recipe +
  explicit order/header/SEQ/plus/QUAL exceptions + extra record); added
  `"corpus bam-fastq rejects malformed recipes and bad references"` (bad magic, truncated
  recipe, wrong `fastq_raw_len` -> Mismatch, wrong record count -> Invalid, encode rejection of
  non-ONTZ reference, forward reference, missing column 3).
- `@derive(Copy)` added to `ReconState` in `src/corpus/fastq_bam.blood` for `blood lint`
  (0 findings; the S3 prototype was only `blood check`ed).

ONTC format stays v1; kind 6 / recipe 4 are append-only allocations. No ONTZ payload magic
changed, so legacy conformance remains 49/49.

## Joint archive creation (independent)

Manifest (`experiments/ontc-joint/manifest.tsv`, run with absolute paths in `/tmp/wave7a/manifest_joint.tsv`):

```tsv
corpora/wave2/chr20.fna	ref	chr20.fna		chr20.fna
corpora/wave2/demo_tumor.bam	ontz+recipe	chr20.fna	bam2	demo_tumor.bam
tumor.fastq	bam-fastq	demo_tumor.bam		tumor.fastq
```

```bash
./build/ontzip corpus create /tmp/wave7a/manifest_joint.tsv \
  /tmp/wave7a/joint_tumor_compact.ontc --threads 4 \
  --min-chunk 1048576 --max-chunk 8388608 --mask-bits 20
```

Result (`results/joint_create.log`, `results/joint_info.txt`):

- size **107,161,847 B**, sha256 `aded78c0b1c90285cc1fedf376bf9de0198074c9a8a1bd3727ebe3daf4046247`
- members: `chr20.fna` kind=ref recipe=3 raw=65,518,244 content=64,444,167 chunks=37
  recipe_bytes=27; `demo_tumor.bam` kind=ontz recipe=2 codec=bam2 raw=207,601,904
  content=92,390,658 chunks=47 recipe_bytes=91,753; `tumor.fastq` kind=6 recipe=4
  raw=480,143,295 content=0 chunks=0 recipe_bytes=44.
- 84 chunks, 16 blocks, unique 156,834,825 B, dup_saved 0, blocks_raw 156,834,825 B,
  blocks_comp 107,123,562 B, meta_raw 95,853 B, meta_comp 38,189 B (archive = 96 B header +
  107,123,562 blocks + 38,189 metadata = 107,161,847 B).
- create: 246.44 s real / 634.24 s user / 2.00 s sys, max RSS 2,225,635,328 B (peak footprint
  2,212,104,520 B), host load ~5-12 (S3 prototype: 197.60 s real / 592.50 s user / 3.23 s sys,
  RSS 2,607,284,224 B).

## Independent round-trip verification

```bash
./build/ontzip corpus extract /tmp/wave7a/joint_tumor_compact.ontc demo_tumor.bam /tmp/wave7a/joint_extract.bam --threads 4
./build/ontzip corpus extract /tmp/wave7a/joint_tumor_compact.ontc tumor.fastq /tmp/wave7a/joint_extract.fastq --threads 4
./build/ontzip corpus extract /tmp/wave7a/joint_tumor_compact.ontc chr20.fna /tmp/wave7a/joint_extract_chr20.fna --threads 4
./build/ontzip dec --ref corpora/wave2/chr20.fna --threads 4 /tmp/wave7a/tumor_bam5.ontz /tmp/wave7a/tumor_bam5_dec.bam
```

| Extracted / decoded artifact | Size (B) | SHA-256 | Match | Time / max RSS (shared host, load ~35-40) |
|---|---:|---|---|---|
| BAM member `demo_tumor.bam` (BGZF) | 207,601,904 | `3d11695b9c7b6110fafeec787c983dc30e62bc02eabfebc86b8280167c3cc485` | YES | 1047.44 s real / 2643.54 s user / 8.81 s sys; RSS 832,929,792 B (peak 829,359,208 B) |
| FASTQ member `tumor.fastq` (reconstructed from BAM via BFQ1) | 480,143,295 | `516dd4e999c88e63d1cd92e13d7738f7dd6e257df73aa7bec0b50bf290d48977` | YES | 1046.64 s real / 2642.67 s user / 8.87 s sys; RSS 1,651,605,504 B (peak 1,637,418,736 B) |
| `chr20.fna` reference member | 65,518,244 | `0ff3eab72be69fad01973c2261b965e1e4bd6bc49b77bb858d603ffbe11456d7` | YES | 2.6 s total for range/ref checks |
| BAMZ v5 baseline container -> decoded raw BAM | 382,070,490 | `a125889076873e9a212d0188724067cdbbc0581a9ea3b191a9a7712e0445981c` | YES | 1044.75 s real / 2629.19 s user / 8.68 s sys; RSS 817,938,432 B (peak 808,584,320 B) |

`corpus ref ... chr20.fna` reproduces `0ff3eab7…`; `corpus range ... chr20.fna 1000000 65536`
reproduces `59fc5d2bed8d5c984e62420c821fbe94553ba68fcd8cd158db6ac06247b439eb` (matches S3).
`corpus range` rejects the bam-fastq member with `corpus: unsupported: range extraction not
supported for this recipe` (exit 1) and ONTZ members with `range extraction not supported for
ONTZ members` (exit 1). Extraction timings are ~1.8x S3's (574-613 s) because the host was
under concurrent crew load (load average ~35-40); sizes and SHAs are load-independent.

## Per-file baselines (same exact files, re-measured independently)

### BAM (`demo_tumor.bam`, `--ref chr20.fna`)

```bash
./build/ontzip enc --codec bam2 --ref corpora/wave2/chr20.fna --threads 4 \
  corpora/wave2/demo_tumor.bam /tmp/wave7a/tumor_bam5.ontz
./build/ontzip dec --ref corpora/wave2/chr20.fna --threads 4 \
  /tmp/wave7a/tumor_bam5.ontz /tmp/wave7a/tumor_bam5_dec.bam
```

- **92,390,658 B** sha256 `8cdbe9d29cb0a225d32da85183658c71c9cc52ed43184b36d8bb46de01d0edb8`
  (12 blocks, 32 MiB blocks, `info`: payload_bytes 92,389,842, codec bam2 (7), block_size
  33,554,432, raw_bytes 382,070,490). Encode: 198.28 s real / 605.23 s user / 1.93 s sys, max
  RSS 1,518,698,496 B (peak footprint 1,528,071,872 B), host load ~5-12. Decoded raw BAM SHA
  `a1258890…` verified below.
- Container bytes and SHA are identical to S3's measurement (`8cdbe9d2…`, 92,390,658 B).

### 714 B discrepancy vs Wave 6B report (explained)

Wave 6B (`experiments/bamz5/RESULTS.md`) reported `92,389,944 B` for tumor, measured with the
experimental C driver from `src/ffi/bamz2.c` as a **B4 container**; the CLI produces a
**92,390,658 B ONTZ container** (+714 B). Exact accounting from the formats:

- B4 container (`bamz2_container_encode_buf`): `"B4"` + u32 nblocks (6 B) + 12 x (u32 raw_len +
  u32 comp_len = 8 B) + sum(block payloads) = **102 B** framing + 92,389,842 B payloads =
  **92,389,944 B** (Wave 6B number).
- CLI ONTZ container (`frame_b4`): 16 B ONTZ file header + 12 x 40 B OBLK block headers + 12 x
  block payloads + footer (32 B + 12 x 24 B index entries = 320 B) = **816 B** framing +
  92,389,842 B payloads = **92,390,658 B**.
- 816 - 102 = **714 B**. `info` confirms `payload_bytes: 92389842` and the same 12 block sizes
  as S3 (`results/tumor_bam5_info.txt`); the BAMZ v5 block payloads are identical, only the
  outer framing differs. Ratios are unaffected (< 0.001%).

### FASTQ (`tumor.fastq`, 480,143,295 B, 221,451,311 bases)

| Codec | Size (B) | SHA-256 | Time / RSS | Notes |
|---|---:|---|---|---|
| **xz -9e -T4** | **127,607,952** | `587ed5a497429ee0107ababd30545288ab349edae87e80b8ef3db25279b3dde2` | 198.68 s real / 376.88 s user / 1.96 s sys, RSS 2,546,139,136 B (peak 2,704,181,648 B) | strongest per-file baseline; `xz -dc | sha256` = `516dd4e9…` verified |
| ontzip FQZ5/cons 24M (`--codec fastq-cons --block-size 24M`) | 164,320,263 | `36cdd3dc42aa15528d89d3d78a6fbd22e81e81b32d2b786e680df4d33f90fc2b` | 64.43 s real / 34.13 s user / 0.49 s sys, RSS 356,958,208 B | 20 blocks (19 FQZ3 + 1 FQZ1), payload_bytes 164,318,935 |
| FQZ10 (`--codec fastq-nn`) | FAIL | — | 0.08 s real | `ontzip: codec error: CodecError.Invalid { reason: fastq-nn header }` (exit 1): tab-tag headers are not FQZ9/FQZ10 UUID headers |

SPRING (`No reads found`), CoLoRd (SIGSEGV) and zstd -22 (130,571,750 B) were measured in S3 on
the identical FASTQ; xz -9e remains the strongest per-file FASTQ baseline.

## Pair ratios (recomputed from independently measured sizes)

| Pair | Pair sum (B) | Joint (B) | Joint % | Saving |
|---|---:|---:|---:|---:|
| BAMZ v5 + xz -9e -T4 (strongest) | 219,998,610 | 107,161,847 | **48.71%** | **51.29%** |
| BAMZ v5 + ontzip FQZ5/cons 24M | 256,710,921 | 107,161,847 | **41.74%** | **58.26%** |

Note the joint archive is self-contained (includes the 65.5 MB chr20 reference member);
per-file BAMZ v5 `--ref` and xz baselines do not include the reference separately. A
content-level estimate excluding the reference was given by S3 as ~92,428,943 B (not a
measured archive; not re-measured here).

## Old-reader behavior on the new archive

Pre-change binary `build/ontzip-base` (main `ca259e0`, 11,482,232 B sha256
`41e595da15a2c8f6d022bdb4926bb81d2432d78b4b8afe28ed95c6c21e69df0b`; same tree as the
committed `build/ontzip` 11,482,227 B `30f2587b…`, +5 B build-path string) on
`joint_tumor_compact.ontc` (`results/base_reader.txt`, `results/base_verify.log`):

- `corpus info`: exit 0; parses header and all members; prints the new member as
  `member[2] tumor.fastq kind=? content=0 recipe=4 ...` (kind name unknown, no crash).
- `corpus list`: exit 0; lists `chr20.fna`, `demo_tumor.bam`, `tumor.fastq`.
- `corpus extract ... tumor.fastq ...`: exit 1, stderr
  `corpus: unsupported: unknown outer recipe`; a 0-byte output file is created before the
  failure. No crash, no signal.
- `corpus range ... tumor.fastq ...`: exit 1,
  `corpus: unsupported: range extraction not supported for this recipe` (same as the new
  reader).
- `corpus verify --threads 4`: exit 1; stdout `OK chr20.fna sha256=0ff3eab7…`, `OK demo_tumor.bam
  sha256=3d11695b…`, `FAIL tumor.fastq: unknown outer recipe`, summary
  `verify: FAIL (1 of 3 members)` (1050.91 s real / 2639.55 s user / 8.79 s sys, max RSS
  844,578,816 B under load ~35-40). Existing members remain extractable by the old reader;
  only the new bam-fastq member fails, cleanly.

## Tests and gates

- Baseline on unmodified `ca259e0` (pre-change): `blood check` ok; `blood lint` 0 findings;
  `blood test --timeout 120` **272/272**; `blood build -o build/ontzip-base` (11,482,232 B
  sha256 `41e595da…`); `./build/ontzip-base selftest` 34/34; legacy conformance 49/49 (15
  legacy, 34 current). Corpora workaround: real `corpora/` directory in the worktree with
  hardlinks to `chrom_acc_576.pod5` and `wave2/demo.bam` (gitignored).
- Post-change: `blood check` ok; `blood lint` **0 findings**; `blood test --timeout 120`
  **274/274** (272 + 2 new corpus tests); `blood build -o build/ontzip` **11,515,395 B** sha256
  `1378263de00283cb75114c6390e33a2e6be68d2e27f89ccf34cdaa9b61d8f251`; `./build/ontzip selftest`
  **34/34**; `make linux` ok -> `build/ontzip-linux` **11,572,696 B** static x86-64 ELF sha256
  `019cbbab3e05395d48b6ff1a123cd13790ae339fbf5daa3e1d5b33c9d9d5cb6a` (runtime on x86-64 Linux
  unverified locally); `python3 tools/legacy_conformance.py --bin build/ontzip` **49/49**
  (15 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}` refreshed for the new
  build).

## Provenance and caveats

- S3 lane evidence: `frontier-s3/experiments/frontier-crossformat/RESULTS.md` (base `76a3a82`,
  prototype binary `40b78412…`); its archive SHA `aded78c0…` and per-file BAMZ v5 container SHA
  `8cdbe9d2…` match this independent build byte-for-byte.
- Extraction/verification timings were measured under shared host load (load average 20-40
  from concurrent crew jobs); sizes and SHA-256 values are load-independent.
- The joint archive contains the chr20 reference member; ratio comparisons against a
  reference-excluding pair are conservative (S3's content-level estimate ~92,428,943 B is a
  projection, not a measured archive).
- `tests/corpus_tests.blood` runs 12 tests including the two new bam-fastq tests; no legacy
  ONTZ payload fixture was added because ONTC member kinds/recipes are archive metadata, not
  ONTZ payload magics.
- Reproduce: `experiments/ontc-joint/manifest.tsv` + the commands in this file; raw logs and
  info dumps are in `experiments/ontc-joint/results/`.
