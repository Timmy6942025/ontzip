# Wave 7C — ONTC cross-member CRAM recipe (CRR1) integration and independent verification

Base: `origin/main` `13f6794` (Wave 6 H2d final verification on `f4d7613` + Wave 7A ONTC
joint FASTQ+BAM recipe BFQ1), Blood 0.0.26, macOS arm64. Integrated from the Wave 7B
prototype (`experiments/ontc-crossfmt/` on the Wave 7B worktree, base `ca259e0`); all
numbers below were re-measured independently on the final integrated tree.

## Outcome

A byte-exact CRAM recipe referencing an earlier SAM-identical ONTZ BAM2 member removes
essentially all duplicate CRAM content from the representative ONTC archive:

- **ID collision resolved:** Wave 7A already uses ONTC member kind `6` (`bam-fastq`) /
  outer recipe `4` (`BFQ1`). Per the append-only policy in `docs/COMPATIBILITY.md`, the
  CRAM recipe is assigned **kind `7`** (`KIND_RECIPE_CRAM`, `kind_name` `"cram-recipe"`)
  and **outer recipe `5`** (`RECIPE_CRAM`); Wave 7A's kind 6 / recipe 4 is unchanged.
- Full 16-member ONTC archive created with the recipe on the final tree:
  **1,610,350,362 B**, SHA-256
  `0591251f3e9d0b089cab539715b674613eb9bc3eed16a6cc5cd07431c99d8292`
  vs ONTC v2 **1,724,511,114 B** (`678a5f92…`): **-114,160,752 B (-6.620%)**.
  Of that, **-110,500,616 B (-6.408% of ONTC v2)** is attributable to the CRAM recipe;
  the remaining -3,660,136 B comes from Wave 6A FQZ10 / 6B BAMZ v5 / 6C VCF4 already on
  the base (`ca259e0`). Recipe raw size is **465,311 B** (0.422% of the 110,193,369 B
  CRAM; 43,863 B compressed with zstd -19 alone, 0.0398%). The archive is 1 B smaller
  than the Wave 7B prototype's 1,610,350,363 B (`fb40cc2f…`) only because the metadata
  member kind/recipe bytes changed (`meta_comp` 5,971,513 vs 5,971,514 B); member
  content, chunk table, block bytes (`blocks_comp` 1,604,378,753 B), and all member
  SHA-256 values are identical.
- `corpus verify --threads 12`: **OK 16/16**, every member SHA-256 equals the ONTC v2
  original (including `demo_tumor.v31.cram`
  `176fc846b7b34a0101a8b75fa7811e2b2656cd8ae36fccbadeff0d1896a5e7ce`).
  Extracting the CRAM member gives the same SHA-256.
- Old binary (pre-change build from `f4d7613`, `build/ontzip-base` 11,515,400 B sha256
  `61fd8238…`) fails cleanly on the new archive: `corpus info` exit 0
  (`kind=? recipe=5`), `corpus extract` exit 1
  `corpus: unsupported: unknown outer recipe` (0-byte output, no crash), `corpus verify`
  verifies earlier members then `FAIL … unknown outer recipe` / `verify: FAIL (1 of 3
  members)` (exit 1). New binary reads old archives unchanged.
- Generalization: `demo_normal` CRAM encoded with `use_tok=0` (48,205,550 B) yields a
  130,033 B recipe and byte-exact rebuild; the same CRAM encoded with default samtools
  1.25 (48,205,532 B, includes tok3 method-8 blocks) falls back to raw at encode time;
  multi-contig `demo.cram` (53,936,597 B, from `demo.bam` + `demo.fasta`) fails rebuild
  at container 14 (`length mismatch got=3244987 want=3063925`) and falls back to raw.
  Tiny fixture round-trip/fallback/malformed tests are in `tests/corpus_tests.blood`.

Artifacts in this folder: `RESULTS.md`, `manifest.tsv`, `scripts/` (`verify_members.py`,
`make_tiny_fixture.sh`, `parse_cram.py`, `analyze_archive.py`).

## Hypothesis and mechanism

`demo_tumor.v31.cram` (110,193,369 B) and `demo_tumor.bam` (207,601,904 B) encode the
same 14,990 records (identical SAM). CRAM v3.1 is a deterministic container/block
encoding of the BAM record stream plus reference; the archive already contains the BAM2
member (92,390,658 B container, 382,070,490 B logical BAM stream), so a recipe only
needs the CRAM framing and per-block encoder choices, not the payloads.

Recipe `CRR1` (stored in `Member.recipe`, with a leading u32 LE BAM member index):

1. 4-byte LE BAM member index + magic `CRR1`.
2. 26-byte CRAM file definition (`CRAM`, version, 20-byte file ID) and container 0
   (SAM header container) copied verbatim (preserves the original `@PG` CL/path and file
   ID bytes even if rebuilt elsewhere).
3. For each of the 57 data containers: `nrec`, raw compression-header block bytes
   (409,761 B total), slice-header block bytes (12,190 B), core block bytes (23,152 B),
   and for each external series block: `cid` + 1-byte kind (+ 1-byte order byte for
   rANS).
4. EOF container bytes (38 B).

Per external series block, the payload is re-derived from the decoded BAM records +
reference by the repo's own `encode_slice_records`, then compressed exactly as the
original block:

- kind 0: raw (method 0), 1038 external blocks (+171 container blocks + 1 header block
  = 1210 raw blocks total).
- kind 1: libdeflate gzip level 1 (method 1), 552 blocks; kind 2: libdeflate gzip
  level 6, 371 blocks (+1 header gzip block = 924 gzip blocks total).
- kind 3: htscodecs rANS Nx16 (method 5), 1102 blocks; the 1-byte order byte from the
  original compressed payload selects the encoder flags. Total external blocks 3063;
  total CRAM blocks 3236.

The original `demo_tumor.v31.cram` was produced by htslib 1.25 / htscodecs 1.6.7 /
libdeflate 1.27; all 3236 blocks reproduce byte-exactly with the vendored htscodecs
rANS subset and the repo's libdeflate 1.27. Encode-time verification rebuilds the CRAM
from the candidate BAM member and compares SHA-256/size; any mismatch (different
encoder/version, different records, unsupported block method, multi-contig slices)
falls back to storing the CRAM raw (the previous behavior).

## Ported change

- `third_party/htscodecs/` — vendored htscodecs 1.6.7 rANS encoder subset (20 files
  including `LICENSE.md`; commit `b9fc194f772e45bb0a1f44b08cbf8697a1384bae`, the htslib
  1.25 submodule; BSD/Public Domain).
- `package.blood` — FFI symbols `cram_recipe_extract_file`, `cram_recipe_rebuild_file`;
  `c_sources` adds libdeflate `gzip_compress.c`, `crc32.c`, `x86/cpu_features.c` and 6
  htscodecs files (`rANS_static4x16pr.c`, `rANS_static32x16pr.c`,
  `rANS_static32x16pr_neon.c`, `pack.c`, `rle.c`, `utils.c`); `include_dirs` adds
  `third_party/htscodecs`.
- `src/cram/cram_native.c` — `cram_recipe_extract_file` (parse CRAM containers/blocks,
  copy filedef/header container, per-container copy compression/slice/core blocks,
  encode external blocks as raw/gzip1/gzip6/rANS+order byte, fail on unsupported block
  methods or gzip mismatch) and `cram_recipe_rebuild_file` (read recipe, open BAM
  BGZF/raw stream, reconstruct containers with `encode_slice_records`, re-compress
  external blocks, validate container byte lengths).
- `src/cram/cram.blood` — extern declarations and `recipe_extract_file` /
  `recipe_rebuild_file` wrappers.
- `src/corpus/recipe.blood` — `RECIPE_CRAM = 5`.
- `src/corpus/archive.blood` — `KIND_RECIPE_CRAM = 7`, `kind_name(7) = "cram-recipe"`,
  `CramRecipeHit` + `try_cram_recipe` (probes earlier ONTZ `bam2`/`bam` BGZF-recipe
  members, extracts recipe, rebuilds from the BAM + reference, compares SHA-256/size,
  copies `needed_contigs`); `best`-mode CRAM hook in `encode_spec` (CRAM input resolves
  to `raw`; on match sets kind 7, outer recipe 5, recipe, SHA/logical SHA, sizes,
  `content_size=0`, empty chunk ids; otherwise falls through to raw storage).
- `src/corpus/extract.blood` — `extract_cram_recipe` validates the referenced earlier
  BAM2 member, writes its container to a temp file, materializes the reference once
  when BAM/CRAM share ref name + needed contigs (else separately), decodes the BAM2
  container, writes the recipe temp, calls the C rebuild, streams the rebuilt CRAM
  while hashing, verifies SHA-256/logical SHA-256 and sizes; `extract_member` dispatches
  `RECIPE_CRAM` in the `CODEC_CHUNKS` branch; `extract_range` rejects it with the
  existing `Unsupported` recipe error. `FmtC` was added to the `needs` clause (required
  by `materialize_ref` after Wave 7A).
- Tests: `tests/corpus_tests.blood` 14 tests (12 + 2): `"corpus cram recipe roundtrip
  and verification"` (sample_default.cram fixture → kind 7 / recipe 5, CRR1 header,
  member index 1, chunks=0, content=0, byte-exact extract, range rejection) and
  `"corpus cram recipe fallback and malformed recipe rejection"` (direct C API
  round-trip; bad magic / truncated recipe / non-CRAM input return non-zero; mutated
  reference → raw fallback; truncated CRAM → raw fallback; CRAM before BAM → raw
  fallback; each extracted byte-exact).

## Measured full archive (final tree)

Create command (run from the main checkout so `corpora/` and `models/` resolve):

```
/usr/bin/time -l build/ontzip corpus create \
  experiments/ontc-cram-recipe/manifest.tsv /tmp/wave7c/full.ontc --threads 12
```

- Archive: **1,610,350,362 B**, SHA-256
  `0591251f3e9d0b089cab539715b674613eb9bc3eed16a6cc5cd07431c99d8292`.
- `corpus info`: `ONTC v1 size=1610350362 members=16 refs=3 chunks=213977 blocks=288`;
  metadata raw 8,841,495 / comp 5,971,513 (3.71 permille of file); unique 2,415,312,232,
  referenced 2,509,860,752, dedup 94,548,520; blocks raw 1,482,407,462 B + zstd
  932,904,770 -> 121,971,291 B.
- Member 15 log line: `member 15: corpora/wave4/corpus/demo_tumor.v31.cram kind=7
  recipe=5 codec= raw=110193369 content=0 chunks=0 recipe_bytes=465311`.
  Encode-time probes against earlier BAMs failed fast and fell through:
  `rebuild: ref chr6 not found c0` (demo.bam) and `rebuild: no series for c0
  cid=5131587` (demo_normal.bam), then `cram-recipe: … matches member 5
  (corpora/wave2/demo_tumor.bam) recipe_bytes=465311`.
- Create: **936.07 s real / 3,105.48 s user / 15.11 s sys**, max RSS
  **4,151,738,368 B** (peak footprint 3,607,531,720 B), instructions retired
  38.30e12, host load ~2–9. ONTC v2 baseline: 2473.34 s / 4146.23 s user / 20.91 s
  sys, RSS 4,546,494,464 B at load 71.84→34.87 (repeat 1348.88 s / 3732.28 s / 18.61 s
  sys, RSS 4,041,867,264 B at load 3.74→6.09). The Wave 7B prototype measured 2509.75 s
  / 4213.23 s user / 47.06 s sys, RSS 3,236,446,208 B (peak footprint
  4,159,197,792 B), 38.59e12 instructions at load 38–56. Work performed is identical
  (instructions retired differ by 0.7%); wall/user/RSS differences reflect host load
  and memory pressure.

Size decomposition vs ONTC v2 (1,724,511,114 → 1,610,350,362 = -114,160,752 B):

| Component | Bytes | Evidence |
|---|---:|---|
| CRAM raw chunks removed | -110,193,369 | member 15 raw/logical size (10,318 chunks) |
| Recipe + chunk-table/ids/metadata delta | -307,247 | metadata comp 6,278,760 → 5,971,513; raw 8,761,857 → 8,841,495 (+465,311 recipe, -342,528 chunk table, -42,816 member chunk ids, -336 block table, +7 needed_contigs) |
| **Recipe-attributable subtotal** | **-110,500,616 (-6.408%)** | sum of the two rows |
| Base-codec container gains already on base | -3,574,988 | demo.bam -876,163; demo_normal.bam -496,638; demo_tumor.bam -1,149,705; giab VCF -431,534; zymo -620,948 (create log vs ONTC v2 member table) |
| Block-compression residual from changed container bytes | -85,148 | block stored delta -113,853,505 = -110,193,369 - 3,574,988 - 85,148 (blocks comp 1,718,232,258 → 1,604,378,753) |
| **Total measured vs ONTC v2** | **-114,160,752 (-6.620%)** | archive sizes |

The base-codec gains and residual are a decomposition of the measured archive delta
using per-member content sizes and block totals (no separate control create with the
CRAM forced raw was run; the residual is bounded at 85 KB). The recipe-attributable
subtotal is measured directly.

### Verification

```
/usr/bin/time -l build/ontzip corpus verify /tmp/wave7c/full.ontc --threads 12
/usr/bin/time -l build/ontzip corpus extract \
  /tmp/wave7c/full.ontc corpora/wave4/corpus/demo_tumor.v31.cram /tmp/wave7c/extracted.cram --threads 12
```

- **OK 16/16**, `verify: OK (16 members)`; all 16 SHA-256 values match the ONTC v2
  originals. CRAM member: `OK corpora/wave4/corpus/demo_tumor.v31.cram
  sha256=176fc846b7b34a0101a8b75fa7811e2b2656cd8ae36fccbadeff0d1896a5e7ce`.
- Verify: **2392.17 s real / 18,798.10 s user / 39.99 s sys**, max RSS
  **3,158,540,288 B** (peak footprint 3,062,483,896 B), instructions retired 57.28e12,
  host load ~6–19. ONTC v2 baseline: 2835.17 s / 10,693.68 s user / 49.29 s sys, RSS
  2,144,059,392 B at load 63→21. Wave 7B prototype: 3395.53 s / 17,152.87 s user /
  118.57 s sys, RSS 2,393,849,856 B (peak footprint 2,841,332,472 B), 57.49e12
  instructions at load 21→156. Extra cost is dominated by re-decoding the demo_tumor
  BAM2 container (92,390,658 B container → 382,070,490 B raw BAM stream) during CRAM
  extraction, plus the 7 s C rebuild.
- Extract CRAM member: **689.82 s real / 6,978.93 s user / 24.40 s sys**, max RSS
  **1,056,374,784 B** (peak footprint 986,711,432 B), output 110,193,369 B SHA-256
  `176fc846b7b34a0101a8b75fa7811e2b2656cd8ae36fccbadeff0d1896a5e7ce` = original.
  Extraction writes temp files in `/tmp` (removed by `defer`): BAM2 container
  (~92 MB), decoded raw BAM stream (382 MB), reference (65 MB), rebuilt CRAM temp
  (110 MB) before streaming to the output; peak temp ~650 MB.

## Generalization and failure modes (measured on the final binary)

- **Tiny fixture** (`tests/fixtures/cram/{ref.fa,sample.bam,sample_default.cram}`):
  archive 3,150 B vs old-base archive 3,414 B (sample_default.cram 1,666 B stored as a
  1,390 B recipe; for tiny CRAMs the recipe is nearly as large as the CRAM; the recipe
  wins at scale because it is ~0.4% of the CRAM). Verify OK 3/3; extract byte-exact.
  Covered by `tests/corpus_tests.blood`.
- **demo_normal CRAM**: encoded with `samtools view -C -T corpora/wave2/chr20.fna
  --output-fmt-option version=3.1 --output-fmt-option use_tok=0` -> 48,205,550 B;
  recipe 130,033 B (0.270% of CRAM); archive 57,345,971 B (`kind=7 recipe=5`,
  member SHA `fa776e5f…`); verify OK 3/3; extract byte-exact
  (`fa776e5f…`). With default samtools 1.25 encoding (no `use_tok=0`), the CRAM
  contains tok3 name-tokenizer blocks (method 8), which the recipe does not support:
  `recipe_extract_file` returns -1 and encode falls back to raw (`kind=0`), verified
  with a 48,205,532 B CRAM.
- **Multi-contig `demo.cram`** (`samtools view -C -T corpora/wave2/demo.fasta
  --output-fmt-option version=3.1`, 53,936,597 B, from `demo.bam` + `demo.fasta`):
  recipe extract succeeds (138,518 B) but rebuild fails at container 14:
  `rebuild: container 14 length mismatch got=3244987 want=3063925` (multi-ref slices
  whose records span different contigs; core blocks are stored raw in the recipe, so
  single-ref slices are fine). Encode-time verification detects the mismatch and
  stores the CRAM raw (`kind=0`; archive 139,685,115 B; verify OK 3/3; extract
  byte-exact, SHA-256 `674687c51206b7055a2646b7e9ac66f715cc8233661a54bdfa60f2c2f98c827d`).
- **Encoder dependency**: the recipe assumes the original CRAM was produced by an
  encoder whose block compression matches vendored htscodecs 1.6.7 (rANS) and
  libdeflate 1.27 (gzip level 1/6). Other htslib/htscodecs/libdeflate versions or
  settings make extract fail or rebuild mismatch, and encode-time verification stores
  raw instead. Only raw/gzip/rANS Nx16 external methods are supported; other methods
  (bzip2/lzma/rANS 4x8/tok3/arith) cause extract to return -1 and fall back.
- **Cross-platform**: vendored htscodecs `config.h` is empty, so x86-64 builds use
  scalar 32x16 rANS and arm64 uses NEON; the Wave 7B prototype verified both produce
  identical bytes on all 1102 demo_tumor rANS blocks. This verification was run on
  arm64; `make linux` produces the static x86-64 ELF (runtime on x86-64 Linux not
  verified locally).

## Old-reader behavior and backward compatibility

Pre-change binary `build/ontzip-base` built from `f4d7613` (11,515,400 B sha256
`61fd8238ed73bb9b5e3cfa989f4ce7376d7a434c0cc659ba16a8a6f8db967008`):

- Full new archive: `corpus info` exit 0, member 15 printed as
  `kind=? content=0 recipe=5 raw=110193369 content_bytes=0 logical=110193369 chunks=0
  sha256=176fc846… ref=chr20.fna needed=chr20`; `corpus list` exit 0; `corpus extract
  … demo_tumor.v31.cram` exit 1 `corpus: unsupported: unknown outer recipe` (0-byte
  output file created, no crash); `corpus range` exit 1 `range extraction not
  supported for this recipe`; extracting another member (e.g.
  `tb_nc000962.3.fasta`) succeeds (`a7ac0cce…`).
- Tiny new archive: `corpus info` prints `kind=? recipe=5`; `corpus extract` exit 1
  `unknown outer recipe`; `corpus verify` prints OK for members 0 and 1, then
  `FAIL …: unknown outer recipe`, `verify: FAIL (1 of 3 members)` (exit 1), no crash.
- New binary on old archive (old-base created 3-member archive with CRAM stored raw
  `kind=0`): `corpus info`, `corpus verify` (OK 3/3) and `corpus extract` (SHA matches
  original) all succeed. ONTC format version is unchanged; only new kind 7 / outer
  recipe 5 semantics are added.

## Tests and gates

`blood check` ok; `blood lint` 0 findings (1 advice: `swappable_str_params` on
`ontzip.cram.recipe_rebuild_file`; exit 0); `blood test --timeout 120` **276/276**
(274 + 2 new corpus tests, with the hardlink corpora workaround:
`corpora/chrom_acc_576.pod5` and `corpora/wave2/demo.bam` hardlinked because Blood
0.0.26 rejects a corpora symlink); `blood build -o build/ontzip` -> **11,583,107 B**
sha256 `3eba740b858c6059a86bc1bf144b1445aade37abe5a75d6f9e900a5a4146e891`;
`./build/ontzip selftest` **34/34**; `make linux` -> `build/ontzip-linux`
**11,681,008 B** static x86-64 ELF sha256
`d3791f60cca0fcb27c5a9e262930b00276ae1d2c99b89b84c618018ca4312647` (runtime on
x86-64 Linux unverified locally);
`python3 tools/legacy_conformance.py --bin build/ontzip` **49/49** (15 legacy, 34
current; ONTC kind/recipe IDs are archive metadata, not ONTZ payload magics, so no new
legacy fixture). The full conformance matrix and red-team suites were not re-run for
Wave 7C; their latest results remain the Wave 6 H2d run on the `f4d7613` build
`1378263d…` (see `docs/BENCHMARKS.md`, `docs/EXPERIMENTS.md`).

## Honest limits

- Only `demo_tumor.bam` + `demo_tumor.v31.cram` are SAM-identical in the 16-member
  archive; `corpora/wave4/corpus/demo_haplotagged_v30.cram` (CRAM v3.0) is not in the
  manifest and is not SAM-identical to `demo.bam`. Real-world frequency of same-reads
  BAM+CRAM pairs was not statistically measured; such pairs occur in ONT demo bundles
  and conversion workflows where users retain both formats.
- The recipe is encoder-version dependent; encode-time verification guarantees
  correctness (raw fallback), not that every CRAM compresses. Multi-contig CRAMs with
  true cross-contig slices fall back to raw.
- Verify is heavier (+75.8% user CPU vs the ONTC v2 baseline, +9.6% vs the Wave 7B
  prototype run; wall time was 15.6% lower than the loaded baseline run and 29.5%
  lower than the Wave 7B run at lower host load). Extraction temp disk is ~650 MB for
  demo_tumor. Recipe streaming/caching optimizations from the Wave 7B follow-up list
  were not integrated.
- The archive is 1 B smaller than the Wave 7B prototype due to the kind/recipe ID
  change; all content/block/member SHA values are identical.
