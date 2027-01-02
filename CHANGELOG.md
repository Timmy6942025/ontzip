# Changelog

All notable changes to ONTZ are recorded here. The project follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and
[Semantic Versioning](https://semver.org/). Version 1.0.0 is the first public release; the
sections below summarize the Wave 1–9 development program (2026-12-25 → 2026-12-31) that
produced it, followed by the v1.0.0 release-readiness changes (Wave 9E), the final Wave 9
H2g verification, and the post-1.0.0 v1.0.1 update (Wave 10A–10D, Wave 11A–11D, Wave 12A–12B),
fully verified by the Wave 11+12 H2i pass on `main` `8e58609`, followed by the post-v1.0.1
Wave 13A/14A/14B changes verified by the Wave 13+14 H2j pass on `main` `b2fbcf1`,
followed by the Wave 15A FQZ9 v3 reference-relative fastq-nn change verified by the Wave 15A H2k
pass on `main` `27519fc`, the Wave 15B ONTC DNA-CM2 block codec change verified by the Wave 15B
H2k pass on `main` `1fb261e`, and the Wave 15D structured FASTQ header codec + structured BLOW5
metadata change verified by the Wave 15D H2k pass on `main` `c4fa0a4`.

## [Unreleased] — Wave 15D structured FASTQ headers + structured BLOW5 metadata (2027-01-02)

Base `84b3046` (Wave 15B ONTC DNA-CM2 on Wave 15A H2k `161ed44` on Wave 15A `ed36be50`; Blood
v0.0.28); landed as `main` `c4fa0a4` (`e7b0d4c` merged onto Wave 15B H2k `9b1933f`). No ONTZ
v1 container or codec ID changes.

### Added

- **Structured FASTQ header codec + raw-zstd UUID-header fallback** (`src/fastq/cons_hdr_codec.blood`,
  `src/fastq/cons_hdr.blood`, `src/fastq/cons_codec.blood`, `src/fastq/codec.blood`,
  `src/fastq/nn_codec.blood`): FQZ10/FQZ9 v1/v2/v3 header section flags gain bit 2
  (structured typed-column) and bit 3 (raw-zstd UUID headers); legacy tokenized stays
  decode-only (bit 1). The encoder keeps the smaller of structured/tokenized (ties keep
  tokenized, preserving legacy fixtures byte-identically), falls back to raw-zstd for
  UUID-headered heterogeneous/malformed-schema headers, and rejects non-UUID headers
  (`fastq-nn header`). Fixes FQZ10 no-ref on heterogeneous UUID-headered FASTQ
  (`hg002_r1041_pass_61.fastq` 10,782,077 B → 4,930,925 B, container SHA-256 `4a2abe82…`,
  decoded SHA-256 `03a16671…` = source; previously `CodecError.Invalid { reason: fastq-nn
  header }`). FQZ9 v3 mode 0 uses the same header section; mode 1 zstd fallback retained.
- **Structured BLOW5 metadata codec (B5Z2/B5Z3 version 4)** (`src/slow5/meta.blood`,
  `src/slow5/codec.blood`, `src/slow5/stream.blood`, `src/platform/index.blood`,
  `src/platform/registry.blood`): typed-column metadata format 1 for mode-0 slow5 binary
  records (UUID pack/exceptions/raw, raw IEEE-754 double columns const8/LZMA/zstd, constant
  read_group, bitpack/column/seqdelta int columns, enum end_reason). Emitted only when
  structured is strictly smaller than `zstd_best2(12,19)` of `meta_raw` and every record
  matches the schema; otherwise version 2 (B5Z2)/3 (B5Z3) byte-identically. Readers accept
  versions 2/3/4 for both magics; the decoder rebuilds `meta_raw` byte-exactly and rejects
  corruption cleanly. Registry adds B5Z2/B5Z3 v4 MagicDefs.

### Changed

- FQZ10 no-ref container sizes: gm 76,418,655 → **76,398,740 B** (−19,915 B); zymo
  155,010,632 → **153,543,279 B** (−1,467,353 B); 16S 270,171,281 → **269,986,436 B**
  (−184,845 B); v2 gm 77,933,887 → **77,919,792 B** (−14,095 B). Canonical non-SME
  (`ONTZIP_SME=0`) values (derived from the header delta): gm 76,397,192 B, zymo 153,541,720 B,
  16S 269,984,876 B, v2 gm 77,919,792 B. UHR BLOW5 B5Z2 655,761,223 → **655,480,870 B**
  (−280,353 B); UHR B5Z3 644,903,446 → **644,623,093 B** (−280,353 B). Decoded SHA-256 equals
  sources (`417e1b94…`, `4fb5bda6…`, `d8ea3349…`, `03a16671…`, `bce9ba28…`).
- `fastq-cons` (FQZ5) containers also shrink via the shared structured header section
  (discovered in H2k conformance): gm 81,856,090 → **81,837,569 B** (−18,521 B), 16s 304,824,907
  → **304,722,400 B** (−102,507 B), zymo 168,120,059 → **166,825,140 B** (−1,294,919 B) at 1t
  and 4t; decoded SHA-256 unchanged; no other conformance container changed.
- `tools/conformance.py` `expected_bytes` updated for the four FQZ10 entries; legacy
  conformance fixtures refreshed for build `36f29713…` (50/50, all container bytes unchanged).

### Compatibility

- Old binary `846289b7…` rejects structured FQZ10 headers cleanly (`CodecError.Invalid {
  reason: fastq header }`, no output) and B5Z v4 containers cleanly (`dec` `Unknown frame
  descriptor` no output; `verify` `ok: false inner decode failed`); `info` rc 0. Old 15B
  binary `ff280bc8…` behaves the same. New reader decodes old tokenized FQZ10 and B5Z2/B5Z3
  v2/v3 containers byte-exactly (legacy conformance 50/50; old UHR B5Z2 v2 `7c58537a…` →
  `bce9ba28…`; old 15B archive members and baseline H2j archive extracts SHA-256 = source).
- Final builds: `build/ontzip` **11,931,395 B** sha256
  `36f2971395984dd69923bf89773ddffb3e762b020ce139ae5e174db5d0138237`; `build/ontzip-linux`
  **12,276,832 B** static x86-64 ELF sha256
  `0fdccaf2ab829de85d5ffd9db3f94d6e555a625c7796a6b2666c15ede82e3271`.

### Verification (Wave 15D H2k on main `c4fa0a4`, 2027-01-02)

`blood check` ok; `blood lint` 0 findings plus the pre-existing `swappable_str_params` advice
at `src/cram/cram.blood:113`; `blood test --timeout 120` **328/328** passed, 0 failed, 0
skipped, 0 timeouts, 92 s at host load 2.7–5.8 (328 = 322 Wave 15B + 6 Wave 15D: new
`slow5_meta_tests` 2, `fastq_cons_tests` +3, `fastq_ref_nn_tests` +1); `selftest` 34/34;
legacy conformance **50/50** (16 legacy, 34 current; refreshed for `36f29713…`); Python
**46/46** (3.090 s; 25 skipped without pod5 corpus); `make lib-test` 13/13
(`build/libontzip.dylib` 10,467,404 B `1f9c13fb…`, `build/libontzip.a` 15,462,400 B
`8c3152e9…`, `include/libontzip.h` 12,370 B `b4d57643…` unchanged); `make linux` ok.
Full conformance matrix fresh on `36f29713…` (2 balanced queues, `tools/conformance.py
--wave2 --timeout 21600`; window 2027-01-02T09:54:01Z–2027-01-02T12:21:06Z, merged 2027-01-02T12:34:47Z, host
load 1.9–8.0 at window boundaries, spikes to 17–51 during concurrent archive/range checks, load-confounded): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe
failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry
`build_sha256=36f29713…`; all 135 Wave 15B entries present with identical decoded SHA-256,
and only 12 container sizes reduced — the four FQZ10 no-ref entries (gm 76,418,655 → 76,398,740 B, zymo 155,010,632 → 153,543,279 B, 16S 270,171,281 → 269,986,436 B, v2 gm 77,933,887 → 77,919,792 B), the two UHR BLOW5 entries (B5Z3 644,903,446 → 644,623,093 B, B5Z2 655,761,223 → 655,480,870 B), and the six fastq-cons 1t/4t entries from the same shared structured header section (gm 81,856,090 → 81,837,569 B, 16s 304,824,907 → 304,722,400 B, zymo 168,120,059 → 166,825,140 B); all other 123 containers byte-identical, all 135 decoded SHA-256 values identical to Wave 15B H2k. `sig-edge` was skipped by the queue (gitignored bench binary absent
in the fresh worktree), then built (`6ac4ce9c…`, identical to Wave 15B) and run separately at
12:32:47Z (56,221,896 B, 9/9 edges) and merged; synthetic POD5 edge-case inputs vary bytewise
between runs, so a few pod5/signal-sf edge `comp_bytes` values differ by bytes while all edge
statuses pass. Red-team suites fresh on `36f29713…` (2027-01-02T09:38:33Z–2027-01-02T09:47:46Z,
553 s, host load 1.6–2.9; `serious_total=0`): corrupt 16 codecs / 28,616 cases,
fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform
**43/43** probe results (41 Wave 15B probes + new `fqz10_structured` and `blow5_meta_v4`
probes: 34 + 27 crafted mutations → 61 clean_fail / 0 accepted / 0 crash, flag bits 2/3 and
v3 structured, B5Z2/B5Z3 v4 metadata, 4/4 v2 fallbacks byte-identical to old 15B, old-15B
rejection, old tokenized/v2/v3 archive decode), audit 48 probes 47 ok / 1 info / 0 defects
(only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.19).
16-member archive re-created on the combined build: **1,583,113,580 B** sha256
`dd90b38b1cfef6217117cce8a44263426776c2a1c323907141c86157f0fe8995` (174,254 chunks, 211 blocks: 150 raw, 33 zstd, 0 LZMA, 28 DNA-CM2; −666,517 B (−0.0421%) vs Wave 15B H2k 1,583,780,097 B
`f06553d5…`, −1,031,574 B (−0.0651%) vs baseline 1,584,145,154 B `d3d94ace…`; verify OK 16/16;
plasmid_basecalls routing unchanged (`fastq-cons`)). x86-64 Linux
runtime verified on GitHub Actions run 53282123462 (head `de7f521d`, asset sha256
`0fdccaf2…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy
conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands
pass** (failures=0, 63.3 s; every size and SHA-256 matched; Python 46/46 tests). See
`docs/RESULTS.md` Wave 15D H2k.

## [Unreleased] — Wave 15B ONTC DNA-CM2 block codec (2027-01-02)

Adds append-only ONTC v2 block codec `BLOCK_DNA_CM2 = 4` (`src/ffi/dnacm.c`), a port of the
B4 `cm_dna` context-mixing model (mask-aware skipping of non-ACGT positions, three logistic
mixers, two APM/SSE stages, `hbits24` hashed states, 16/24-mer verified match model),
selected for DNA/FASTA candidate blocks ≥1 MiB (`DNA_CM2_MIN_BLOCK = 1_048_576`); codec 3
remains for <1 MiB DNA candidates and decode-only for old archives. Wave 15B (`84b3046`) is
merged onto Wave 15A H2k `161ed44` as `main` `1fb261e`; author codec measurements
below were taken on the pre-rebase Wave 15B build `ae025b14…` (codec code unchanged on the
combined final build `ff280bc8…`), and H2k independently verified the combined final build
`ff280bc8…`. Final builds: `build/ontzip` **11,782,275 B** sha256
`ff280bc80a7b5d3647b9e5174e55ab88f2c9c853855f7f5bfa9adf92f8a571f3`; `build/ontzip-linux`
**12,141,856 B** static x86-64 ELF sha256
`ea16cc2beeb3727cb610a5c8d1552a4fb8852d33c0eea9cb7bb7eeba5b5f5a59`. H2k gates: `blood check`
ok; `blood lint` 0 findings plus the pre-existing `swappable_str_params` advice at
`src/cram/cram.blood:113`; `blood test --timeout 120` **322/322** passed, 0 failed, 0
timeouts, 86 s at host load 2.5–4.9 (322 tests = 317 base + 4 Wave 15A + 1 Wave 15B);
`selftest` 34/34; legacy conformance **50/50** (16 legacy, 34 current; refreshed for
`ff280bc8…`); Python **46/46** (3.114 s; 25 skipped without pod5 corpus); `make lib-test`
13/13 (`build/libontzip.dylib` 10,285,676 B `35453c8a…`, `build/libontzip.a` 15,133,896 B
`4d89b63d…`); `make linux` ok (`build/ontzip-linux` 12,141,856 B `ea16cc2b…`).

### Added

- **ONTC DNA-CM2 block codec (`BLOCK_DNA_CM2 = 4`, `src/ffi/dnacm.c`, `src/corpus/{ffi,archive,extract}.blood`, `package.blood`):** pure-integer context-mixing coder for DNA/FASTA blocks (direct orders 1..8 + hashed orders 9,10,12,13,14,16,18,20,22,24,28,32 at `hbits 24`, count-adaptive 22-bit probability + 10-bit count state maps cap 31, three logistic mixers, two APM/SSE stages rate 7 / blend 2, 16/24-mer verified match model, mask-aware skipnon, embedded stretch/squash and `DNA2_INV` tables, no libm; same RLE mask + arithmetic stream framing as codec 3). Encoder selects codec 4 for DNA candidates ≥ `DNA_CM2_MIN_BLOCK = 1_048_576` bytes and codec 3 below that; smallest of raw/zstd-19/LZMA/DNA-CM wins; `corpus create --no-dna-cm` disables both. `open_archive` accepts codec ≤ 4; malformed codec-4 payloads fail `block dna-cm2 failed` before the CRC32C check (`block crc mismatch`); old readers reject codec-4 archives cleanly at open (`corpus: invalid: bad block table entry`, exit 1, no partial output). Payload format and validation documented in `docs/SPEC.md` "ONTC DNA-CM2 block codec (Wave 15B)".
- **Concurrency/memory gate (`DNA2_MAX_INFLIGHT = 2`):** pthread mutex/cond gate caps concurrent 873 MB codec-4 model instances, bounding writer/extractor peak RSS (measured 12T extraction max RSS 1.85 GB at 12T (cap 2; cap 3 measured 2.73 GB); create 3.27 GB on the 2-member archive (cap 2; cap 3 demo-only 3.51 GB; 16-member create measured separately); single-block extraction 1.03 GB).
- **Tests:** `tests/corpus_tests.blood` adds "corpus dna-cm2 block codec kat mixed archive and corruption" (B4 bit-exact KATs 1041 B `1f0d8a26…` / 344 B `a240947e…`; malformed FFI payloads; NUL/small-cap rejects; 1.6 MB FASTA archive with `block_size = DNA_CM2_MIN_BLOCK` containing both codec-4 and codec-3 blocks; extract/range/verify and corrupted payload rejection); crafted unknown-codec OOB tests use codec byte 5; opt-out checks cover codecs 3 and 4.

### Changed

- ONTC v2 archives now select codec 4 for DNA/FASTA blocks ≥1 MiB when smaller; blocks that do not select DNA-CM keep the Wave 11C/14B zstd-19/LZMA selection and payloads. Measured on the 28 DNA blocks (blocks 0–27) of the 16-member archive: codec 3 50,827,639 B → codec 4 **50,462,587 B** = **−365,052 B (−0.7182%)**, 1.737034 → 1.724558 bits/ACGT base; all 28 blocks smaller (0.4767%–1.4114%). Codec-4 output is byte-identical to B4 `bin/cm_dna` on all 28 blocks and both KATs.
- **2-member FASTA archive** (`chr20.fna` + `demo.fasta`, default 8 MiB blocks): 50,856,226 B (`60dd1aa4…`, codec 3) → **50,491,347 B** (`6f894ffc…`, codec 4) = **−364,879 B (−0.7175%)**; metadata 54,411 B identical; create 139.73 s / 571.82 user / 3.25 sys / 3.27 GB RSS (old 76.42 s / 503.62 / 1.57 / 4.69 GB); extracts SHA-256 = source (`chr20.fna` 12T 18.83 s / 35.38 user / 1.85 GB RSS (cap-2 build; cap-3 build 30.37 s / 52.34 user / 2.73 GB at load 12–26), 1T 36.60 s / 36.37 user / 0.93 GB RSS (cap-2 build); `demo.fasta` 12T 85.97 s / 165.43 user / 1.85 GB RSS (cap-2 build; cap-3 build 90.43 s / 168.03 user / 2.73 GB at load 12–26), 1T 207.75 s / 189.11 / 0.926 GB).
- **Block-layout trade-off:** single-block persistence on `chr20.fna` (1 × 64 MiB 13,289,131 B vs 8 × 8 MiB 13,434,532 B, −145,401 B / −1.0823%) costs 5.55× create wall time (140.56 s vs 25.34 s), 7.8× range latency (46.99 s vs 5.99 s), and block-level decode parallelism; `demo.fasta` 1 × 240 MiB 49,479,221 B vs 28 × 8 MiB 50,588,560 B (−1,109,339 B / −2.1929%), create 413.60 s vs 102.01 s (demo-only extract/range not measured; aborted under host load 27; decode scales with block bytes). Default stays 8 MiB with per-block codec 4; single-block persistence rejected as default (loses parallelism, multiplies range latency, ~1 GB RSS per stream, mixes DNA with BAM/ONTZ content in the 16-member archive).
- **Full 16-member archive:** re-created on the combined final build in H2k: **1,583,780,097 B** sha256 `f06553d51c8909e81eb6616a64ce6fda468a4059391ecf5c9a19a2cdeb565d1b` (16 members, 3 refs, 174,436 chunks, 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM2; `blocks_comp` 1,583,246,506 B, metadata raw 1,958,481 / comp 533,495 B; create 910.34 s real / 3,472.54 user / 11.56 sys, max RSS 4,182,261,760 B; verify OK 16/16, 768.80 s / 2,557.40 user / 5.87 sys, max RSS 3,253,960,704 B). Delta vs baseline H2j archive 1,584,145,154 B `d3d94ace…` = **−365,057 B (−0.0230%)** = −365,052 B DNA blocks (28 blocks codec 3 → codec 4, 50,827,639 → 50,462,587 B, per-block −17,573..−8,836 B, all smaller) + −5 B metadata comp (533,500 → 533,495 B). All 212 block raw_len/CRC identical, 184 non-DNA block payloads byte-identical, metadata prefix before block table identical; routed range tests 12/12 VCF/BED + 8/8 BAM PASS, 7/7 full extracts SHA-256 = source; new archive extracts SHA-256 = source. Old 15A binary `55fbf510…` rejects the codec-4 archive cleanly (`corpus info`/`verify`/`extract` rc 1 `corpus: invalid: bad block table entry`, no output); new binary decodes the baseline H2j codec-3 archive byte-exactly (`chr20.fna` 12T 9.52 s, `demo.fasta` 12T 35.75 s, SHA-256 = source).

### Compatibility

- Append-only block codec ID `4` (`0` raw, `1` zstd, `2` LZMA, `3` DNA-CM, `4` DNA-CM2); no ONTC version/header/metadata codec/member kind/recipe changes; codec 3 remains decoded for old archives and selected for <1 MiB DNA candidates; pre-Wave-15B readers (e.g. H2j baseline `846289b7…`) fail cleanly with `corpus: invalid: bad block table entry` (exit 1, no partial output); new readers read codecs 0–4 and extract old codec-3 archives byte-exactly. `corpus create --no-dna-cm` disables both codecs. See `docs/COMPATIBILITY.md` Wave 15B.

### Verification (Wave 15B H2k on main `1fb261e`, 2027-01-02)

`blood check` ok; `blood lint` 0 findings plus the pre-existing `swappable_str_params` advice at
`src/cram/cram.blood:113`; `blood test --timeout 120` **322/322** passed, 0 failed, 0 timeouts,
86 s at host load 2.5–4.9 (322 tests = 317 base + 4 Wave 15A + 1 Wave 15B); `blood build -o
build/ontzip` -> **11,782,275 B** sha256 `ff280bc8…`; `./build/ontzip selftest` 34/34; legacy
conformance **50/50** (16 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}`
refreshed for `ff280bc8…`); Python **46/46** (3.114 s; 25 skipped without pod5 corpus); `make
lib-test` 13/13 (`build/libontzip.dylib` 10,285,676 B `35453c8a…`, `build/libontzip.a`
15,133,896 B `4d89b63d…`); `make linux` ok (`build/ontzip-linux` 12,141,856 B static x86-64 ELF
sha256 `ea16cc2b…`). H2k independently re-ran the full conformance matrix on `ff280bc8…` (2
balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T06:01:24Z–2027-01-02T09:01:05Z,
merged 2027-01-02T09:13:32Z, host load 2.7–59 (2.67 at start, 2.81 at end; brief 59 spike at 08:16 from concurrent host activity, typical 3–20)): **70 experiments / 135 entries / 25 corpora**,
0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra
checks, every entry `build_sha256=ff280bc8…`; all 135 Wave 15A/H2j entries present with
identical decoded SHA-256 and identical container sizes (Wave 15B changes only ONTC block-codec
selection for DNA blocks ≥1 MiB; conformance fixtures use no large ONTC DNA blocks). Red-team
suites fresh on `ff280bc8…` (2027-01-02T06:50:32Z–2027-01-02T07:02:56Z, 744 s, host load 4.8–8.3;
`serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream
22/22, cross_version 47/47 (21 legacy), platform **41/41** probe results (40 Wave 15A probes +
new `ontc_dna_cm2` probe: mixed codec-4/codec-3 archive, pure codec-4, small codec-3,
`--no-dna-cm`, 7 valid ranges, 43 crafted mutations → 38 clean_fail / 5 accepted_valid / 0 mixed
/ 0 silent corruption, old-15A-binary rejection, old codec-3 archive decode/creation), audit 48
probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see
`docs/REDTEAM_WAVE4.md` §13.18). 16-member archive re-created on the combined build:
**1,583,780,097 B** sha256 `f06553d5…`, verify OK 16/16, −365,057 B vs baseline 1,584,145,154 B
`d3d94ace…` (−365,052 B DNA blocks + −5 B metadata comp; 184 non-DNA payloads byte-identical).
x86-64 Linux runtime verified on GitHub Actions run 53266818886 (head `9cb42cd`, asset
sha256 `ea16cc2b…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy
conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands
pass** (failures=0, 53.5 s; every size and SHA-256 matched; Python 46/46 tests). See
`docs/RESULTS.md` Wave 15B H2k.

## Wave 15A FQZ9 v3 reference-relative fastq-nn (2027-01-02)

### Added

- **FQZ9 v3 reference-relative `fastq-nn`** (`enc --codec fastq-nn --ref <ref.fa> --paf
  <reads.paf>`, landed on `main` `27519fc`, 2027-01-02, after H2k independent verification): append-only archive version 3 adds
  FRF1 metadata (reference FASTA SHA-256 + contig table) and the B10 range-coded
  reference-relative sequence section (`src/ffi/fqz_ref.c` + `fqz_ref_rc.h`, order 12,
  PAF `cs:Z:` short tags) while keeping the FQZ10 neural quality section/model and FQZ5
  tokenized headers with a zstd-19 raw-header fallback for heterogeneous headers (hg002).
  `--paf` requires `--codec fastq-nn` and `--ref`; `--ref --paf` rejects
  `--random-access`/`--chunk-bases`; decode/verify/info --deep/index/get-record/get-read/
  get-range require `--ref` (contig table + full-file SHA-256 verified; `<ref>.fai`
  auto-used if present). C ABI `ontzip_decode_file`/`verify_file`/`info_json`/
  `decode_buffer` accept `ref_path` for v3; `encode_file`/`encode_buffer` cannot emit v3
  (no PAF parameter). `platform/registry.blood` codec 12 format_version 3 + `MagicDef`
  `FQZ9` v3 (sequential); `info` reports `ver=3 access=sequential`.
- **Measured (GRCh38 no-alt `.fna` 3,144,230,986 B sha256 `9cce8b92…`, 195 contigs;
  minimap2 2.31-r1302 `-x map-ont -t 4 -c --cs=short --secondary=no`; 4T):** gm24631
  **54,253,769 B** (7 blocks, 3.5285 b/base, -29.01% vs FQZ10 76,418,655 B; enc 31.71 s /
  dec 31.88 s; RSS 644,513,792 / 652,558,336 B; decoded SHA-256 `417e1b94…` = source);
  hg002 **4,146,680 B** (1 block, 6.1847 b/base; enc 8.49 s / dec 8.56 s; RSS 211,386,368 /
  181,141,504 B; decoded SHA-256 `03a16671…` = source). Sequence, quality, and model
  sections are byte-identical to B10's `gm24631.b10` / `hg002.b10`; gm uses FQZ5 headers
  (flags=0) and hg002 the zstd-19 fallback (flags=1).
- **Compatibility:** old binary `846289b7…` rejects v3 cleanly (`CodecError.BadVersion {
  version: 3 }`, no output file; `verify` `fastq-nn: bad_version`; `info --deep`
  `payloads_verified=false`); no-`--ref` FQZ10 output is byte-identical to the previous
  build (gm 76,418,655 B `829aac1a…`).
- **Tests/gates (H2k independent verification on `55fbf510…`):**
  `tests/fastq_ref_nn_tests.blood` has 4 tests (3 added by Wave 15A plus the H2k-fix PAF
  validation test); `blood check` ok, `blood lint` 0 findings (1 pre-existing
  `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test` **321/321**
  effectively — 318 passed + 3 timeouts at `--timeout 120` (240 s for the SME test) with
  `corpora` hardlinks under host load 30–37, no assertion failures; the 3 timeouts (SME at
  240 s; two `platform v2 bam2 real multi-block random access` tests at 120 s) all passed
  standalone at higher timeouts (SME 561 s at load 31–53, bam2 63 s and 24 s); `selftest`
  34/34; legacy conformance **50/50** (refreshed for `55fbf510…`); Python 46/46 (22.270 s);
  `make lib-test` 13/13 (`build/libontzip.dylib` 10,285,676 B `981be663…`,
  `build/libontzip.a` 15,119,360 B `4d973b51…`, `include/libontzip.h` 12,370 B `b4d57643…`
  unchanged); `make linux` ok (`build/ontzip-linux` 12,128,800 B `5b7ac610…`); build
  `55fbf510e275a1bf88653fcc3a290c2bf6b5155476c9e9bb4747475ec9c0ba36` (11,765,619 B).
- **Full conformance matrix (H2k on `55fbf510…`):** fresh run (2 balanced queues,
  `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T02:11:28Z–2027-01-02T05:26:50Z, merged
  2027-01-02T05:39:17Z, host load 2.5–113 (peak from the concurrent 8T/4T conformance decoders; the device was offline 02:38–02:49 and 03:06–03:36, pausing the run)): **70 experiments / 135 entries / 25 corpora**,
  0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra
  checks, every entry `build_sha256=55fbf510…`; all 135 H2j entries present with identical
  decoded SHA-256 and identical container sizes (no default changes; FQZ9 v3 is opt-in via
  `--ref`/`--paf`).
- **Red-team (H2k on `55fbf510…`):** fresh `run_wave4.py` + `audit_probe.py`
  (2027-01-02T01:44:58Z–2027-01-02T02:09:54Z, 1,496 s, host load 11–52; `serious_total=0`): corrupt 16
  codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47
  (21 legacy), platform **41/41** (40 previous + new `fqz9_v3_paf` probe: 46 checks incl.
  bad/false/stale PAF, `*AA`/`*aa`, wrong/missing ref, container/archive mutations, flag
  rejections, old-binary rejection), audit 48 probes 47 ok / 1 info / 0 defects (only
  pre-existing `auto_tiny_fastq` remains info); see `docs/REDTEAM_WAVE4.md` §13.17.
- **GRCh38 real-data (H2k on `55fbf510…`):** ref `.fna` 3,144,230,986 B sha256
  `9cce8b92…`, 195 contigs; minimap2 2.31-r1302; gm24631 v3 54,253,769 B (7 blocks, decoded
  `417e1b94…` = source; enc 71.69 s / dec 68.71 s at host load 12–52), hg002 v3 4,146,680 B
  (1 block, decoded `03a16671…` = source; enc 13.74 s / dec 20.18 s); `verify --ref` rc 0,
  `info --deep --ref` `payloads_verified=true`, `index build` 3,886 records,
  `get-record`/`get-range` byte-exact; missing/wrong reference rejected cleanly; old binary
  `846289b7…` rejects v3 cleanly; no-`--ref` FQZ10 gm 76,418,655 B `829aac1a…` byte-identical
  on old and new binaries.
- **Linux runtime (H2k):** x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest`
  run 53255358105 (head `66aa903`: asset sha256 `5b7ac610…` verified, static
  stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9
  byte-exact round-trips). 67/67 QUICKSTART commands pass (failures=0,
  56.0 s).

### Fixed

- **H2k verification fixes (commit `27519fc` on `main`, on top of `ed36be50`):**
  `fqz_ref_enc_seq` now takes `ref_path`/`fai_path` and loads/hashes the reference once
  (FRF1 metadata + sequence section in one call), verifying every PAF `cs:Z:` match run and
  mismatch reference base against the actual reference FASTA via a `pread` window. Stale or
  false match runs (`:60` claiming a match over a differing read base), `cs` mismatch
  reference bases that disagree with the reference, and identical-base mismatches (`*AA`/
  `*aa`, which have no valid `mm_model[rb]` symbol) now fail cleanly as
  `invalid: fastq-nn reference alignment PAF` (exit 1, no output file) instead of silently
  corrupting decoded bases (D1) or spinning forever in `rc_enc_norm` on a zero range (D2).
  `fm_enc` and `rc_enc_freq` also guard out-of-range/zero-frequency symbols defensively.
  Valid-PAF output is byte-identical to `e0f74baa…` on the synthetic fixture corpus;
  `tests/fastq_ref_nn_tests.blood` adds a 4th test (forward/reverse/final false match runs, wrong
  mismatch reference base, `*AA`/`*aa`, reference-N mismatch, valid mismatch/reverse
  round-trips), and red-team platform probe `fqz9_v3_paf` exercises the CLI repros.

## Wave 13+14 H2j final verification (2027-01-01)

Documentation/results-only verification pass on `main` `b2fbcf1` (no product-code changes,
tags or GitHub releases; `docs/RELEASE_NOTES_v1.0.1.md` not edited; v1.0.1 is released at tag
`v1.0.1` = `e85df74`, 2027-01-01, binaries `999bfd1d…` / `cc915742…`). Final builds:
`build/ontzip` **11,699,123 B** sha256
`846289b729788c7bd3bd551674852a62136b9c55204fed88bad6128104c350a6`; `build/ontzip-linux`
**12,054,816 B** static x86-64 ELF sha256
`3b53e1e7cbbe81cee62d8e4af1e9c807d792b35d9b00bc794ae59f85c6f9ada3`. Gates: `blood check` ok;
`blood lint` 0 findings plus the pre-existing `swappable_str_params` advice at
`src/cram/cram.blood:113`; `blood test --timeout 120` **317/317**; `selftest` 34/34; legacy
conformance **50/50** (16 legacy, 34 current); Python **46/46**; `make lib-test` 13/13
(`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B
`375aafd7…`); `make linux` ok.

- **Full conformance matrix fresh on `846289b7…`** (5 balanced queues; window
  2027-01-01T12:18:57Z–14:36:14Z, merged 14:48:17Z): **70 experiments / 135 entries / 25
  corpora**, 0 failures, 0 probe failures, 0 skipped, 2,011/2,011 edge-case checks, 72/72
  extra checks, every entry `build_sha256=846289b7…`; all 135 H2i entries present with
  identical decoded SHA-256 and exactly the 15 expected size changes from the Wave 14A/14B
  defaults (12 `integrated-cli-bam2-*` entries: tumor 91,470,017 → 91,593,234 B, normal
  41,563,780 → 41,653,647 B, demo 30,126,526 → 30,208,111 B, no-ref 99,533,344 → 100,962,058
  B / 45,720,809 → 46,273,359 B / 32,298,310 → 32,795,805 B; 3 `integrated-cli-fastq-nn-*`
  entries: gm 76,417,107 → 76,418,655 B, zymo 155,009,073 → 155,010,632 B, 16S 270,169,721 →
  270,171,281 B) plus updated `expected_bytes`; `docs/conformance/{results.json,leaderboard.md,README.md,legacy_fixtures.*}`
  refreshed.
- **Red-team suites fresh on `846289b7…`** (`serious_total=0`; 12:18:57Z–12:49:54Z, 1,857 s,
  host load 85–200): corrupt 16/16 codecs (28,616 cases: 28,566 clean_fail, 50
  accepted_invalid bam2), fuzz 21/21 targets (1,856 cases), stream 22/22, cross_version 47/47
  (21 legacy), platform 40/40 (new `fqz10_sme_batch`, `bamz6_default_block`), audit 48 probes
  47 ok / 1 info / 0 defects (new `bam2_default_block_size`, `fqz10_sme_roundtrip`;
  `help_no_dna_cm` and `corpus_range_overflow` now ok); `corrupt.json`/`fuzz.json`
  byte-identical to H2i; see `docs/REDTEAM_WAVE4.md` §13.16.
- **Combined 16-member ONTC archive** **1,584,145,154 B** sha256
  `d3d94ace3c9eea359dabf966dde0be81394705db385debe96ab174220523455d` (16 members, 3 refs,
  174,436 chunks, 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM; create 1,983.18 s real /
  3,950.88 user / 35.22 sys, max RSS 3,239,575,552 B; delta vs H2i 1,583,848,593 B
  `90715720…` = +296,561 B from the 6 MiB BAMZ and T=128/192 FQZ10 defaults).
  `corpus verify --threads 12` **OK 16/16** (1,251.63 s real / 2,739.04 user / 23.03 sys, max
  RSS 2,240,888,832 B); extracts, routed VCF/BED ranges (12/12), BAM partial ranges (8/8;
  empty/clamp 0.17 s), old-reader reads and clean FQZ10 T>16 rejection all byte-exact.
- **Feature checks:** Wave 13A `corpus range` overflow exit 2 and `--help` flags; BAM2 RA
  slice 1,817,130 B `6c726949…` (block_size 6,291,456) with byte-exact decode, `bam2sam`,
  `get-block` 0+1 concat, `get-record` 4/4 and `get-region` (158 records, 6,698,010 B);
  FQZ10 gm 76,418,655 B `829aac1a…` (T=128), `ONTZIP_SME=0` 76,417,107 B `30bbdffc…`,
  `ONTZIP_SME_T=16` byte-identical to canonical T=16, zymo 155,010,632 B `548bb553…`, 16S
  270,171,281 B `dc859bd0…`; BAMZ v6 tumor 91,593,234 B `dbe4c1b1…`, normal 41,653,647 B
  `ae0403d0…`, demo 30,208,111 B `944a257a…`, `--block-size 32M` reproduces 91,470,017 B
  `edb4dbbc…`; old/new binary cross-decode byte-exact; VCF4 GIAB 20,599,877 B / Tier1
  9,795,367 B / SUP 19,668,485 B decoded SHA-256 = source.
- **Linux runtime:** GitHub Actions run **53137245545** (head `9b0c78a`, 2027-01-01) verified
  the `linux-verify-20261230` asset `ontzip-linux` 12,054,816 B sha256 `3b53e1e7…`
  (static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50,
  9 byte-exact round-trips).
- **Docs refreshed** to `846289b7…` / `3b53e1e7…` (README, docs/README, QUICKSTART, SPEC,
  ARCHITECTURE, BENCHMARKS, RESULTS, PLATFORM, COMPATIBILITY, EXPERIMENTS, USAGE, PYTHON_API,
  C_LIBRARY, CROSSCOMPILE, REDTEAM_WAVE4, conformance results/leaderboard/README/legacy
  fixtures, BLOOD); `docs/QUICKSTART.md` **67/67 commands pass** (failures=0, 57.6 s).

## [Unreleased] — Wave 14B BAMZ v6 default block size + SME batch worker policy (2027-01-01)

Base `origin/main` `3e25cad` (Wave 14A FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e`
on Wave 13C `b87af1e` on H2i-verified `8e58609`; Blood v0.0.28). `build/ontzip` **11,699,123 B** sha256 `846289b729788c7bd3bd551674852a62136b9c55204fed88bad6128104c350a6`; `build/ontzip-linux`
**12,054,816 B** static x86-64 ELF sha256 `3b53e1e7cbbe81cee62d8e4af1e9c807d792b35d9b00bc794ae59f85c6f9ada3`.

- **BAMZ v6 default block size is now 6 MiB** (`DEFAULT_BAM2_BLOCK = 6_291_456` in
  `src/bam/v2.blood`) instead of the historical 32 MiB effective default. Explicit
  `--block-size` is honored verbatim (`--block-size 32M` reproduces the old container bytes;
  `--block-size 8M` stays 8 MiB); `--profile max`/`archive` explicitly select 32 MiB; BAMZ v1
  (`--codec bam`), VCF4, BEDZ and all other codec defaults are unchanged. `src/io.blood`
  `cmd_enc` passes 0 when `--block-size` is unset; `src/platform/api.blood`
  `bam2_explicit = opts.block_size != 0 || opts.profile != PROFILE_NONE`; `bench_bytes`,
  `bench_stream`, and the encode report use the effective BAMZ v6 block size. ONTC BAM2
  members follow the 6 MiB default unless the manifest sets `--codec-block-size`.
- **SME batch decode worker policy** (`src/ffi/bamz2.c`): `nw = clamp(ceil(nblocks / 16), 2,
  nt)` replaces `nt` workers above 16 blocks / 2 workers at ≤16 blocks, keeping each worker's
  16-lane SMOPA batch full. Decoded bytes are unchanged; non-SME path unchanged.
- **Compatibility:** no ONTZ container, payload magic/version, B4 framing, model, codec ID, or
  decoder acceptance rule changes. Old readers (`999bfd1d…`) decode the new 6 MiB containers
  byte-exactly; new readers decode old 32 MiB containers byte-exactly; `--block-size 32M`
  reproduces the historical bytes. 16-member ONTC archive on the rebased final build **1,584,145,154 B** `d3d94ace…` vs H2i 1,583,848,593 B `90715720…` = **+296,561 B (+0.0187%)** (BAM2 member content +294,669 B: demo +81,585 / normal +89,867 / tumor +123,217; zymo FQZ10 +1,427 B compressed; metadata +465 B; create 821.18 s real / 3,404.49 user / 24.11 sys / 4,720,197,632 B RSS); old reader `999bfd1d…` reads archive metadata (rc=0) and extracts `demo.bam` byte-exactly (`c48afe5d…`, 224.93 s at 12T).
- **Measurements:** 6 MiB default on `demo_tumor.bam` is 91,593,234 B (+123,217 B / +0.1347% vs 32 MiB) with 4T decode 164.81 s vs 338.38 s (2.05× wall; instructions 3.758 T vs 4.956 T, cycles 1.786 T vs 2.087 T) and 12T decode 135.07 s vs 321.91 s (2.38× wall); normal 41,653,647 B (+89,867 B / +0.2162%), 4T/12T decode 85.89/86.08 s vs 210.15/211.42 s (2.45× wall, instructions 1.672 T vs 2.947 T); demo 30,208,111 B (+81,585 B / +0.2708%), 4T/12T decode 68.39/68.32 s vs 188.88/166.41 s (2.44–2.76× wall, instructions 1.220 T vs 2.319 T). Worker-policy A/B on the same containers: 12T 6M tumor 135.07 s / 524.70 user vs old 172.81 s / 1,676.01 user (1.28× wall, 3.19× less user, 1.38× fewer instructions, 3.36× fewer cycles); normal 86.08 s / 169.71 user vs 142.66 s / 1,572.94 user; demo 68.32 s / 131.50 user vs 123.06 s / 1,349.55 user; tumor 12M 12T old 283.58 s / 3,124.38 user avoided. Old binary decodes all new 6 MiB containers byte-exactly; new binary decodes old 32 MiB containers byte-exactly. Full tables in `docs/BENCHMARKS.md`,
  `docs/EXPERIMENTS.md` Wave 14B, `docs/RESULTS.md`, `docs/PLATFORM.md` §36.
- **Tests:** `tests/bam_tests.blood` adds "bamz v6 default block size and explicit override";
  `python/ontzip/_report.py` lib report block size for `bam2` = 6,291,456. Gates: `blood check`
  ok; `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at
  `src/cram/cram.blood:113`); `blood test --timeout 120` **317/317**; `selftest` 34/34;
  legacy conformance **50/50** (16 legacy, 34 current; refreshed for `846289b7…`);
  Python **46/46**; `make lib-test` 13/13 (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`,
  `build/libontzip.a` 15,013,376 B `375aafd7…`); `make linux` ok. Full conformance matrix,
  red-team suites, combined archive verify and Linux runtime were re-run in the Wave 13+14 H2j
  final verification above; `docs/conformance/legacy_fixtures.{json,md}` refreshed for
  `846289b7…`.

## [Unreleased] — Wave 14A: FQZ10 SME batch-16 quality MLP path (2027-01-01)

Lands the frontier round 3 H1 (PASS) SME batch-16 quality MLP path in the production FQZ10
(`--codec fastq-nn`) codec on base `main` `8a3ae9e` (Wave 13A fixes on Wave 13C v1.0.1
release notes/changelog `b87af1e` on H2i-verified `8e58609`; Blood v0.0.28). `build/ontzip`
**11,699,123 B** sha256 `6e616b398ee7885fc76a3be1c245ed90b64faab9ddc513f5b4a4cac5974d9670`;
`build/ontzip-linux` **12,054,688 B** static x86-64 ELF sha256
`afb330709a038a47cea6b77aad50e007891b37d641d9a2a5f283ec356efe8e54`.

### Added

- **SME batch-16 quality MLP path (`src/ffi/fqz9_qual.c`).** Runtime CPU gate
  (`hw.optional.arm.FEAT_SME` on macOS, `HWCAP2_SME` on Linux; `__aarch64__`-guarded with an
  x86-64 stub), model eligibility (2-layer H=192/Hpad=192, nout 1..96, Dpad 4..640 multiple
  of 4), and input gate (>=262,144 bases and >=64 reads). On an SME host with an eligible
  model, encode uses SME batch-16 kernels (16-position batching per stream, per-worker packed
  weight scratch, row-88 fused FMA tail) and T = 16 × min(12, 2 × clamp(threads,1,16)) streams
  capped to `floor(n_reads/16)×16` and 255 (minimum 64): default `--threads 4` → T=128 (8
  workers), `--threads 6+` → T=192 (12 workers), `--threads 2` → T=64, `--threads 1` →
  canonical T=1. T>16 uses a deterministic LPT read assignment; T≤16 keeps the canonical
  contiguous split.
- **Decoder T=1..255 support.** `fqz9_qual_decode_common` parses T up to 255, derives workers
  from the stored T, uses the SME batch path when T≥64 (or `ONTZIP_SME_T` forces a stream
  count) on an SME host with an eligible model, else the canonical NEON/scalar fallback
  (T≤16 split pipeline; T>16 LPT + unsplit dynamic jobs). `ONTZIP_SME=0` disables the SME
  encode/decode path; `ONTZIP_SME_T=N` (16..255) forces T for experiments/tests.
- **`src/fastq/nn_codec.blood`:** `NN_MAX_THREADS` 4 → 16.
- **Tests (`tests/fastq_nn_tests.blood`):** `fastq-nn SME batch stream path round-trip and
  cross-decode` (192 reads × 2,048 bases; `--threads 4` gives T=128 on SME / T=4 non-SME;
  cross-decodes T=1; asserts T=4 or 128) and `fastq-nn quality section T parser cap 255`
  (T=0 → -2; T=17 and T=255 accepted → -6 on zero-length streams).

### Changed / trade-off

- **On Apple SME hosts default `--threads 4` now writes T=128 containers** (non-SME hosts,
  ineligible models, small inputs, and `ONTZIP_SME=0` keep byte-identical old T≤16
  containers): gm24631_271 **76,418,655 B** `829aac1a...` (+1,548 B / +0.0020% vs 76,417,107 B
  `30bbdffc...`), zymo_gut_200k **155,010,632 B** `548bb553...` (+1,559 B), 16S
  **270,171,281 B** `dc859bd0...` (+1,560 B); `--threads 6` (T=192) gm 76,419,465 B
  `b1000b66...` (+2,358 B). Decoded SHA-256 equals raw on all three. T=192 is not
  consistently faster than T=128 under host load (user CPU ~equal, +810 B), so the default
  stays T=128.
- **Measured speedups (gm24631_271.fastq.gz, measurement build `9fc32514...`, fastq-nn
  sources identical to final `6e616b39...` which reproduced the containers byte-identically):**
  encode 137.07 s / 394.80 user (old h2i `999bfd1d...`) → **43.71 s / 158.85 user** at T=128
  (**3.19x wall, 2.49x user CPU**); decode 124.14 s / 415.73 user → **44.87 s / 157.34 user**
  (**2.77x wall, 2.64x user CPU**). Old T=4 container decode unchanged (122.77 s / 409.85
  user). Peak RSS +59 MB enc / +23 MB dec at T=128.
- **Compatibility:** old T≤16 archives (including all old T=1..4 containers) decode unchanged;
  T>16 archives decode via NEON/scalar fallback with `ONTZIP_SME=0`; old pre-Wave-14A readers
  decode T≤16 and reject T>16 cleanly (`CodecError.Invalid`, exit 1). FQZ9 v2 unchanged (gm v2
  77,933,887 B `c94f1bb6...`; gm200 v2 old vs new byte-identical).
- **`tools/conformance.py`:** expected_bytes updated for SME-host T=128 (gm 76,418,655, zymo
  155,010,632, 16S 270,171,281; v2 gm 77,933,887 unchanged; non-SME sizes noted in comment).
- **Docs:** Wave 14A sections/notes in `docs/SPEC.md`, `docs/USAGE.md`, `docs/BENCHMARKS.md`,
  `docs/RESULTS.md`, `docs/EXPERIMENTS.md`, `docs/COMPATIBILITY.md`, `docs/ARCHITECTURE.md`;
  `docs/conformance/legacy_fixtures.{json,md}` refreshed for `6e616b39...`.

### Verification (Wave 14A, 2027-01-01)

- Final build `6e616b39...`: `blood check` ok; `blood lint` 0 findings (1 pre-existing
  `swappable_str_params` advice at `src/cram/cram.blood:113`); `blood test --timeout 120`
  **316/316** (313/316 without the pod5 corpus hardlink; the 3 corpus-dependent pod5 tests
  fail only when `corpora/chrom_acc_576.pod5` is absent); `selftest` 34/34; legacy conformance
  **50/50** (16 legacy, 34 current); Python **46/46**; `make lib-test` 13/13
  (`build/libontzip.dylib` 10,219,436 B `84a60708...`, `build/libontzip.a` 15,013,008 B
  `871d82cd...`, `include/libontzip.h` 12,370 B `b4d57643...`); `make linux` ok.
- Byte-exactness: gm200 T=1/4/16/64/128/192 container sizes/hashes verified; T=16 SME vs
  canonical byte-identical (`9e634c9f...`); old containers decode on new build; `ONTZIP_SME=0`
  decodes T=128 with raw SHA match; old binary rejects T=128 cleanly; full gm T=128/T=192
  containers reproduced byte-identically on the rebased final build.
- **Not re-run in Wave 14A:** full conformance matrix, red-team suites, and GitHub Actions
  x86-64 Linux runtime verification (`make linux` built the static binary locally; x86-64
  SME path is a compile-time stub).

## [Unreleased] — Wave 13A fixes for H2i observations (2027-01-01)

Fixes the three observations from Wave 11+12 H2i on base `main` `b87af1e` (Wave 13C v1.0.1
release notes/changelog on H2i-verified `8e58609`; product tree same as `8e58609` = Wave
12A ONTC DNA-CM block codec on Wave 11B / Wave 12B `6066931` / Wave 11C `7c402ac` / Wave
11A/11D `8e2f4d8` / Wave 10 H2h `3ecd996`; Blood v0.0.28). `build/ontzip` **11,666,019 B** sha256
`e426ce814cfb318d52eb2e99bc10bbd2cd9a728a9b589c718da71a709dc97782`; `build/ontzip-linux`
**12,051,488 B** static x86-64 ELF sha256
`ddc42d69f30072822ba1d44fe69a5e875a2df92928ba33aed8bf470985cdc036`.

### Fixed

- **`corpus range` CLI offset+length u64 overflow (`src/corpus/cli.blood`).** The range
  branch now parses positional arguments plus optional `--threads N` (default 4; unknown
  options fail `UsageError`), rejects `len > std.u64.MAX - start` with
  `ontzip.io.UsageError { msg: "range overflow: offset + length exceeds u64" }` before
  computing `end = start + len`, and calls `extract_range_t(..., threads)`.
  `corpus range <arc> <member> 1 18446744073709551615 -` exits 2 with
  `corpus: range overflow: offset + length exceeds u64` (no trap, no output); offset `0`
  with length `18446744073709551615` still succeeds (clamped at `raw_size`, returns the
  member).
- **Top-level `--help` (`src/io.blood`).** `print_usage` corpus create line now ends
  `[--threads N] [--no-lzma] [--no-dna-cm]`; corpus range line now ends `[--threads N]`
  (the `corpus` subcommand usage already listed both flags).
- **BAM/BAM2 ONTC range reference efficiency (`src/corpus/extract.blood`).**
  - Empty ranges and zero-raw EOF-block clamps (`raw_hi == raw_lo`) now validate the ONTZ
    container (codec/entries/`total_raw`) and rebuild the BGZF slice without building the
    in-memory reference; crafted container errors still fail cleanly.
  - In-memory reference block decode (`append_ref_bases`) is parallelized in windows of up
    to 4 blocks (`clamp(threads, 1, 4)`, `std.tasks.par_map(decode_block_payload)`) with
    per-span bounds and v1 chunk CRC32C validation; `corpus range --threads N` (default 4)
    controls it, `--threads 1` keeps the sequential low-memory path. `extract_range_t`
    accepts `threads` (wrapper `extract_range` keeps default 4).
  - BAM/BAM2 reference materialization (`build_bam_ref_memory` and `materialize_ref`) now
    builds all reference contigs in reference order instead of the BAM-header subset
    (`needed_contigs` matching remains for CRAM/other codecs). This fixes a latent BAM2
    `ref_hash` mismatch when a BAM header names only a subset of reference contigs
    (`tests/fixtures/cram/sample_chr2.bam`, @SQ chr2 only, against two-contig `ref.fa`);
    full extract and range now match byte-exact.
  - Per-contig FASTA block selection was evaluated and not landed: BAM2 block headers store
    `ref_hash` over the full concatenated reference mixed with each contig length
    (`src/bam/ref.blood` `ref_hash`; `src/ffi/bamz2.c` rejects `ref->hash != ref_hash`) and
    `ref_map` indexes full reference contig order, so partial references would require
    forging/remapping the hash binding and would break container-level decode for records
    on other contigs; estimated gain was modest (~12% on demo b3).

### Added

- **Tests:** `tests/corpus_tests.blood` adds `corpus range cli rejects offset plus length
  overflow` and `corpus ontz bam2 multi-contig ref subset header and range threads`;
  `tests/platform_tests.blood` asserts the full `--help` corpus create/range lines and both
  flags; new fixture `tests/fixtures/cram/sample_chr2.bam` (462 B sha256
  `29dbcc6e…`, @SQ chr2 only).
- **Red-team probes:** audit `help_no_dna_cm` now checks both flags in top-level `--help`,
  `corpus` usage and USAGE/PLATFORM docs (status `ok` iff all; no longer `info`);
  `corpus_range_overflow` status `ok` iff `clean_fail` (rc 2, no longer `info`); platform
  `ontc_bam_range` adds the subset-header BAM2 archive (full extract + 18 valid ranges
  across `--threads 1/2/4`) and an unknown-option bad request:
  `archives=2 crafted=66 clean_fail=55 accepted_valid=49 bad_requests=20 bad_clean_fail=20`
  (was `accepted_valid=31 bad_requests=19 bad_clean_fail=19`), 0 serious.
- **Docs:** Wave 13A sections in `docs/REDTEAM_WAVE4.md` §13.15 and `docs/PLATFORM.md` §35;
  `docs/USAGE.md` range/ref-materialization notes; `docs/conformance/legacy_fixtures.{json,md}`
  refreshed for `e426ce81…`; Wave 13A does not edit `docs/RELEASE_NOTES_v1.0.1.md` (Wave 13C
  `b87af1e` updated it for the H2i-verified build).

### Changed / Verification (Wave 13A, 2027-01-01)

- **BAM/BAM2 ONTC range measurements** on the 4-member `small.ontc` archive (122,688,585 B
  sha256 `8fc6ec0375b1a7055b08013048dbd2628dbe03378bc0efb0fcf1a204473b0fab`, created on
  baseline `999bfd1d…` with `--threads 12`; 4 members, 2 refs, 36,292 chunks, 37 blocks,
  `blocks_comp` 122,595,504 B), `/usr/bin/time -l`, all outputs byte-exact vs original
  `corpora/wave2/*.bam` slices: baseline `999bfd1d…` → Wave 13A `e426ce81…` default 4T:
  demo empty 105.62 s / 804,896,768 B → **0.21 s** / 37,044,224 B; demo clamp 103.79 s /
  804,896,768 B → **0.21 s** / 37,076,992 B; demo b3 194.30 s / 804,913,152 B → **76.10 s** /
  1,934,835,712 B; normal b0 144.10 s / 517,750,784 B → **112.38 s** / 1,565,720,576 B.
  `--threads 1` final build: empty 0.20 s / 37,060,608 B, clamp 0.20 s / 37,109,760 B, b3
  202.72 s / 822,886,400 B (load 10.09→19.18), normal b0 93.11 s / 503,889,920 B (load
  19.18→7.69); dev-build `--threads 1` at load 10.97→8.36: 168.57 s / 764,248,064 B (b3) and
  148.16 s / 457,605,120 B (normal b0). Empty/clamp skip the reference build (~500x wall,
  ~22x RSS); non-empty wall times remain dominated by the 4-thread BAM2 container decode and
  varied with host load. Full table in `docs/PLATFORM.md` §35.
- **Gates:** `blood check` ok; `blood lint` 0 findings (1 pre-existing advice at
  `src/cram/cram.blood:113`); `blood test --timeout 120` **314/314**; `selftest` 34/34;
  legacy conformance **50/50** (16 legacy, 34 current; refreshed for `e426ce81…`); Python
  **46/46**; `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`,
  `build/libontzip.a` 14,992,040 B `6c2ec5b6…`, `include/libontzip.h` 12,370 B `b4d57643…`);
  `make linux` ok.
- **Red-team suites fresh on `e426ce81…`** (2027-01-01T08:30:57Z–08:39:06Z, 489.4 s;
  `serious_total=0`): corrupt 16/16 codecs / **28,616 cases** (28,566 `clean_fail`, 50
  `accepted_invalid` bam2), fuzz 21/21 targets / **1,856 cases** (1,280 file: 808
  `accepted_invalid` / 472 `clean_fail`; 576 payload `clean_fail`), stream 22/22,
  cross_version 47/47 (21 legacy), platform **38/38**, audit **46 probes** 45 ok / 1 info /
  0 defects (only `auto_tiny_fastq` info; `help_no_dna_cm` ok; `corpus_range_overflow` ok
  clean_fail rc=2); results refreshed under `experiments/redteam-wave4/results/`; see
  `docs/REDTEAM_WAVE4.md` §13.15.
- **Not re-run in Wave 13A:** full conformance matrix, the 16-member combined ONTC archive
  create/verify/extract/range checks, and GitHub Actions x86-64 Linux runtime verification
  (`make linux` built the static binary locally).

## [1.0.1] - 2027-01-01

Post-1.0.0 update on top of the v1.0.0 tag (`4b3cb84`; the v1.0.0 tag and its release artifacts
are unchanged), fully verified by the Wave 11+12 H2i pass on `main` `8e58609` (verification run
on build base `6d85ab1`; `dba7c88` and `8e58609` are the Linux workflow pin and the H2i
docs/conformance/red-team/fixtures refresh and leave the binaries byte-identical; Blood
v0.0.28). It combines the Wave 10A–10D candidate changes, Wave 11A/11B/11C/11D, Wave 12A/12B,
and the Wave 11+12 H2i final verification. The `v1.0.1` tag and GitHub release are created by
the Captain after the owner's go-ahead. Final artifacts: `build/ontzip` **11,666,019 B** sha256
`999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`; `build/ontzip-linux`
**12,048,096 B** static x86-64 ELF sha256
`cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `build/libontzip.dylib`
10,202,860 B `d540b3c6…`; `build/libontzip.a` 14,992,040 B `6c2ec5b6…`; `include/libontzip.h`
12,370 B `b4d57643…`. See `docs/RELEASE_NOTES_v1.0.1.md` for the release notes and
`docs/RESULTS.md` for detailed results.

### Final verification — Wave 11+12 H2i (2027-01-01)

Final verification pass on `main` `6d85ab1` (Wave 12A ONTC DNA-CM block codec on Wave 11B /
Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8` / Wave 10 H2h `3ecd996`;
Blood v0.0.28). **No product code changed** (`src/`, `lib/`, `include/`, `package.blood`,
`Makefile` untouched); only docs, conformance/legacy fixtures, red-team harness probes/results,
and the Linux workflow pin changed. `build/ontzip` **11,666,019 B** sha256
`999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`; `build/ontzip-linux`
**12,048,096 B** static x86-64 ELF sha256
`cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`.

#### Added

- **Red-team probes (test harness only, `experiments/redteam-wave4/tools`):** `ontc_dna_cm`
  (platform; DNA-CM roundtrip/range, `--no-dna-cm` opt-out, 131 crafted payload/header/
  block-table mutations: `clean_fail=123 accepted_valid=8`, 0 serious); `vcf4_side_streams`
  (platform; per-block method 2 and container-wide side table method 4 `FLAG_GLOBAL_SIDES`,
  312 crafted side-stream/container mutations: `clean_fail=186 accepted_valid=126`, 0
  serious); `ontc_bam_range` (platform; BAM2/BAM ONTC members via `ref` + `ontz+recipe`, valid
  ranges byte-exact, 19 bad requests clean fail, 66 crafted archive mutations: `clean_fail=55
  accepted_valid=31`, 0 serious); `help_no_dna_cm`, `dna_cm_opt_out`, `corpus_range_overflow`
  (audit). Harness probe updates forced by Wave 12A codec ID 3: `ontc_cram_recipe` OOB
  `block_codec` mutation `\x03` → `\x04`; `ontc_stream_range` `codec3` → `codec4` (invalid
  codec 4). Details in `docs/REDTEAM_WAVE4.md` §13.14.
- **Docs:** Wave 11+12 H2i final verification sections in `docs/PLATFORM.md` §34,
  `docs/BENCHMARKS.md`, `docs/EXPERIMENTS.md`, `docs/RESULTS.md`, `docs/REDTEAM_WAVE4.md`
  §13.14; `docs/conformance/{results.json,leaderboard.md}` refreshed on `999bfd1d…`;
  `docs/QUICKSTART.md` updated to the final build outputs.

#### Changed

- **Combined 16-member ONTC archive on the final tree:** **1,583,848,593 B** sha256
  `90715720e24c6bc036662fd60197c5bf6e7963d46b719add320da00a62ef4444` (16 members, 3 refs,
  174,194 chunks, 212 blocks: 153 raw, 31 zstd, 0 LZMA, 28 DNA-CM; create 1,393.82 s real /
  4,313.63 s user / 17.50 s sys, max RSS 4,540,497,920 B) vs Wave 12A archive 1,585,502,696 B
  `19d4e285…` = −1,654,103 B (−0.1043%) and vs Wave 11B baseline 1,588,552,216 B `41e44ef4…`
  = −4,703,623 B (−0.2961%); VCF4 member content −1,647,269 B (GIAB −1,957, SUP −971,485,
  Tier1 −673,827). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **2,362.71 s real / 5,452.64 s user / 14.91 s sys, max RSS 2,366,062,592 B** (06:07:41Z→06:47:04Z, load 15.62→26.92).
- **VCF4 re-measured on the final build:** GIAB **20,599,877 B** (`de5edef1…`), Tier1
  **9,795,367 B** (`acb72e39…`), SUP **19,668,485 B** (`787c06c9…`); decoded SHA-256 = source
  for all three.
- **`--no-dna-cm` opt-out:** `chr20.fna` archive 14,324,590 B sha256
  `51045106b8e05fdfb36ebeeb949899fbd3296afcdf9aae08aeb2aa5ae488ddf3`, 8 LZMA blocks, 0
  DNA-CM; verify OK; extract SHA-256 = source.
- **Linux runtime pin:** `.github/workflows/linux-verify.yml` sha256 pin updated to
  `cc915742…` (commit `dba7c88`) and the `linux-verify-20261230` release asset replaced;
  GitHub Actions run **53097702144** passed (asset sha256 OK, static stripped x86-64 ELF,
  selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips).
- **`docs/RELEASE_NOTES_v1.0.1.md` left at the Wave 10 H2h candidate (`3ecd996`) during
  H2i** (tag/release pending at that time); post-candidate main changes were recorded in this CHANGELOG
  and `docs/RESULTS.md` (the release notes were later rewritten for the H2i-verified build in
  Wave 13C; see the consolidated `[1.0.1] - 2027-01-01` entry above).

#### Verification (H2i, 2027-01-01)

- Gates: `blood check` ok; `blood lint` 0 findings (1 pre-existing `swappable_str_params`
  advice at `src/cram/cram.blood:113`); `blood test --timeout 120` **312/312**; `selftest`
  34/34; legacy conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`);
  Python **46/46**; `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`,
  `build/libontzip.a` 14,992,040 B `6c2ec5b6…`); `make linux` ok.
- Full conformance matrix fresh on `999bfd1d…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T05:44:21Z–07:36:30Z, merged 07:36:57Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped (explicit `--experiment` selection of the 70 runnable experiments; the 31 non-runnable discovery entries H2h listed as skipped are not part of this run), **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=999bfd1d…`; all 129 H2h entries present with identical decoded SHA-256 and only the 9 VCF4 size changes (3 experiments × GIAB/SUP/Tier1) plus 6 added `integrated-cli-bam2-1t`/`integrated-cli-bam2-ref-1t` entries (3 bam corpora each; +102 edge checks, +6 extra checks); see `docs/conformance/README.md` and `docs/conformance/results.json`.
- Red-team suites fresh on `999bfd1d…` (2027-01-01T06:10:13Z–06:26:18Z, 965 s):
  `serious_total=0` — corrupt 16/28,616, fuzz 21/1,856, stream 22/22, cross_version 47/47,
  platform 38/38 (35 + 3 new), audit 46 probes 43 ok / 3 info / 0 defects (43 + 3 new).
- Observations (not fixed in this verification-only pass): pre-existing `corpus range` CLI
  offset+length u64 overflow trap (`src/corpus/cli.blood:220`; reproduced on Wave 10 H2h,
  Wave 11A, Wave 11B, Wave 12B; recorded as audit `info`); top-level `--help` omits
  `--no-dna-cm` and `--no-lzma` (both listed in `corpus` usage and documented in
  docs/USAGE.md + docs/PLATFORM.md; recorded as audit `info`). See `docs/REDTEAM_WAVE4.md`
  §13.14.

### Wave 12A — ONTC DNA-CM block codec for FASTA/DNA blocks (2027-01-01)

Changes on top of Wave 11C (`7c402ac`, on Wave 11A/11D `8e2f4d8`), rebased onto Wave 12B
(`0ab177c`) / Wave 11B (`6066931`): ONTC v2 block codec `BLOCK_DNA_CM = 3` for DNA/FASTA
blocks, integrated from the verified `dnacm3` context-mixing prototype. Archive, verify, and
extract numbers below were measured on `7c402ac` + Wave 12A before Wave 12B/11B landed; build
hashes and gates below are the final rebased tree (`6066931` + Wave 12A). `build/ontzip` **11,666,019 B** sha256
`999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`; `build/ontzip-linux`
**12,048,096 B** static x86-64 ELF sha256
`cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`.

#### Added

- **ONTC DNA-CM block codec (`BLOCK_DNA_CM = 3`, `src/ffi/dnacm.c`, `src/corpus/{ffi,archive,extract,cli}.blood`, `package.blood`):** pure-integer context-mixing coder for DNA/FASTA blocks (direct context orders 1..8 plus hashed orders 10,12,14,16,18,20,24,32 at 2^23 states, count-adaptive 22-bit probability + 10-bit count state maps, 4-context logistic mixer, 16/24-mer verified match model, RLE-framed non-ACGT mask, arithmetic coder; embedded stretch/squash tables; no libm). Encoder tries DNA-CM after zstd-19/LZMA on candidate blocks (64 B..256 MiB, no NUL bytes, ≥90% uppercase A/C/G/T) and keeps it only when strictly smaller; `corpus create --no-dna-cm` opts out. `open_archive` accepts codec `3`; old readers reject archives with DNA-CM blocks cleanly at open (`corpus: invalid: bad block table entry`, exit 1, no partial output). Payload format, decoder validation, and error strings (`block dna-cm failed`, `block crc mismatch`) are documented in `docs/SPEC.md`.
- **Parallel block prefetch for chunked member extraction (`ParChunks` in `src/corpus/extract.blood`):** raw/gzip/BGZF/FASTA-recipe members decode blocks in windows of up to `clamp(threads, 1, 4)` when `corpus extract --threads N` > 1, bounding decode RSS while using multiple cores for the single-threaded DNA-CM decoder; ONTZ containers and `corpus range` stay sequential.
- **Tests:** `tests/corpus_tests.blood` adds "corpus dna-cm block codec kat mask corruption and opt-out" (KATs, malformed payloads, NUL/small-cap rejects, archive roundtrip/range/verify/bit-flip/header corruption/opt-out), adds `use_dna_cm` to every `EncodeOpts` literal, and updates the crafted unknown-codec OOB tests from codec byte 3 to 4.

#### Changed

- ONTC v2 archives now select DNA-CM for DNA/FASTA blocks when smaller; blocks that do not select DNA-CM keep Wave 11C's zstd-19/LZMA selection and payloads. Measured on the 28 DNA blocks (blocks 0–27) of the 16-member archive: LZMA 53,490,329 B → DNA-CM 50,827,639 B = **−2,662,690 B (−4.9779%)**, 1.828031 → 1.737034 bits per ACGT base; blocks 28 and 55 (mixed/ACGT-poor) stay zstd.
- **Full 16-member archive:** **1,585,502,696 B** sha256
  `19d4e2851d13ccd34d5f6c6b608aca105e5f2a21d8f1ecbe0ac9bc1dc676f009` (16 members, 3 refs, 174,357 chunks, 212 blocks: 154 raw, 30 zstd, 0 LZMA, 28 DNA-CM) vs Wave 11B baseline **1,588,552,216 B** `41e44ef4…` = **−3,049,520 B (−0.1920%)** and vs Wave 11C **1,588,165,398 B** `ad907ab8…` = **−2,662,702 B (−0.1677%)**; `blocks_comp` 1,584,969,166 (DNA-CM −2,662,690 B + Wave 11C probe fix −386,938 B), metadata raw 1,958,086 / comp 533,434; create 1,190.17 s real / 4,030.19 s user / 9.59 s sys, max RSS 4,605,132,800 B at load 14.09→13.50; verify OK 16/16 (1,171.79 s real / 3,343.34 s user / 7.21 s sys, max RSS 3,760,013,312 B at load 3.27→2.11); `demo.fasta` extract 35.99 s / 1,470,152,704 B RSS at `--threads 12` and 100.07 s / 393,543,680 B RSS at `--threads 1`, `chr20.fna` extract 8.19 s / 1,466,548,224 B RSS at `--threads 12` and 25.94 s / 393,461,760 B RSS at `--threads 1` (all SHA-256 = source). Old reader `86315f12…` fails cleanly at open with `corpus: invalid: bad block table entry` (exit 1).

#### Compatibility

- Append-only block codec ID `3` (`0` raw, `1` zstd, `2` LZMA, `3` DNA-CM); no ONTC version/header/metadata codec/member kind/recipe changes; pre-Wave-12A readers (e.g. Wave 11A `86315f12…`) fail cleanly with `corpus: invalid: bad block table entry` (exit 1, no partial output); new readers read v1/v2 including codecs 0–3. `corpus create --no-dna-cm` reproduces the Wave 11C zstd-19/LZMA selection. See `docs/COMPATIBILITY.md` Wave 12A.

#### Verification (Wave 12A, 2027-01-01)

`blood check` ok; `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at
`src/cram/cram.blood:113`); `blood test --timeout 120` **312/312**; `blood
build -o build/ontzip` ok (`build/ontzip` 11,666,019 B sha256
`999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`); `./build/ontzip
selftest` 34/34; legacy conformance **50/50** (16 legacy, 34 current; refreshed for
`999bfd1d…`); Python **46/46**; `make lib-test` 13/13 (15 exported symbols; `build/libontzip.dylib`
10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`); `make linux` ok
(`build/ontzip-linux` 12,048,096 B static x86-64 ELF sha256
`cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`). Full conformance matrix,
red-team refresh, and x86-64 Linux runtime verification were not re-run for Wave 12A.

### Wave 12B — VCF4 side-stream LZMA1 + container-wide side table (2027-01-01)

Wave 12B implements the frontier round-2 H2 VCF4 side-stream compression findings on top of
Wave 11C (`7c402ac`, Wave 11A/11D base `8e2f4d8`): per-block LZMA1 side streams and a
container-wide (whole-stream) side table. Payload magic `VCF4` and version 1 are unchanged;
new side methods and the block-0 global-side flag are append-only. DNA-CM for REF/ALT was
evaluated and rejected for default use (see trade-offs). `build/ontzip` **11,616,147 B** sha256
`4afd26f97acdc276ab5bab287e529902df15aa0b7493e98189b7e6ad4adf60a1`; `build/ontzip-linux`
**11,988,832 B** sha256 `50b2c74b4c9d3c33ad0af4c7cd65d5a0e1d054f53ff807ecb63db49c27ebafb8`;
`blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120`
**310/310** (+3), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current;
refreshed for `4afd26f9…`), `make lib-test` ok (15 exported symbols, 13 ctypes tests;
`build/libontzip.dylib` 10,202,860 B `081aeca1…`, `build/libontzip.a` 14,962,032 B
`3050eb4d…`), Python **46/46**, `make linux` ok.

#### Added

- **VCF4 side-stream LZMA1 (method 2) and container-wide side table (method 4).**
  `src/vcf/codec.blood` / `src/vcf/stream.blood` now choose the smallest of raw (0), zstd-19
  (1) and LZMA1 (2, vendored LZMA SDK lc3 lp0 pb2 fb273 bt4, dict next_pow2 clamped to 16 MiB
  per block / 64 MiB global, only for `raw_len >= 1024`) per side stream. When >= 2 VCF4
  blocks hold >= 65,536 B (and <= 1 GiB) of raw side bytes, block 0 sets
  `FLAG_GLOBAL_SIDES = 32` and carries a container-wide side table (`u32 gside_len` + blob:
  `u32 n_entries`, per entry name, method 0/1/2, raw_len, comp_len, bytes) after its fixed
  20-byte prefix; each block side entry stores method 4 with `raw_len` = slice length and
  `comp_len` = offset into the per-name global stream (blocks concatenate in block order).
  `rnames_dict` stays raw; method 3 is reserved for DNA-CM and not emitted. Encoder buffers
  pending blocks up to 512 MiB raw side bytes or 512 MiB compressed payload, then falls back
  to per-block finalization for later blocks. Decoder caps per-side raw at 512 MiB and total
  global raw at 1 GiB. New `src/ffi/vcf_side.c` wraps `sf_lzma_alone_compress_ex` /
  `sf_lzma_alone_decompress` through the existing `ZstdC` service (`vcf_lzma_compress`,
  `vcf_lzma_decompress`). All decode paths (stream, verify, index, random access, bench,
  breakdown, ONTC routed VCF) extract the block-0 table once and pass it read-only to block
  decoders; range decode parses only the table (not rANS).
- **Tests:** `tests/vcf_tests.blood` +3: per-block LZMA method roundtrip + corrupt-stream
  clean fail; global table roundtrip/isolation/corruption/truncation; multi-block CLI 1T/4T
  byte-identical + verify/get-block/index/get-record. Suite 310/310.
- **Docs/registry:** `docs/SPEC.md` VCF4 format/results, `docs/PLATFORM.md` §31,
  `docs/BENCHMARKS.md`, `docs/EXPERIMENTS.md` Wave 12B, `docs/COMPATIBILITY.md`,
  `docs/ARCHITECTURE.md`, `src/platform/registry.blood` VCF4 notes,
  `docs/conformance/legacy_fixtures.{json,md}` refreshed.

#### Changed

- **VCF4 container sizes (32 MiB blocks, 4T):** GIAB `20,601,834 -> 20,599,877 B`
  (-1,957 B; sides 18,180 -> 16,143); Tier1 `10,469,194 -> 9,795,367 B` (-673,827 B, -6.436%;
  sides 9,269,797 -> 8,594,534); SUP `20,639,970 -> 19,668,485 B` (-971,485 B, -4.707%; sides
  19,680,369 -> 18,708,254). SV pair `31,109,164 -> 29,463,852 B` (-1,645,312 B, -5.29%);
  combined -1,647,269 B. Decoded SHA-256 unchanged (`de5edef1…` / `acb72e39…` / `787c06c9…`).
- **Trade-offs (measured back-to-back, load 15-30):** encode SUP 6.64 -> 52.56 s wall / 20.32
  -> 61.48 s user / RSS 845 -> 1,818 MB; Tier1 8.00 -> 22.23 s / 19.81 -> 26.88 s user / RSS
  660 -> 841 MB; GIAB 7.60 -> 9.21 s wall (user 12.52 -> 13.14 s) / RSS 257 -> 391 MB. Decode
  to `/dev/null` 4T: SUP 0.25 -> 0.41 s / RSS 378 -> 564 MB; Tier1 0.21 -> 0.48 s / RSS 229 ->
  270 MB; GIAB 6.42 -> 6.10 s wall (user 11.04 -> 11.39 s) / RSS 181 -> 186 MB. Random access
  pays the whole-table decompression (~0.4 s Tier1) because the global table lives in block 0.
- **Compatibility:** old readers reject new containers cleanly (`CodecError.Truncated` on
  block 0's gside prefix / `Invalid` side method, exit 1); current readers decode all legacy
  VCF4/VCF3/VCF1/VCFR fixtures (legacy conformance 50/50).
- **DNA-CM (method 3) rejected for default:** against these whole-stream LZMA sizes the H2
  `dnacm3` prototype saves only ~57 KB across the four REF/ALT streams (Tier1 alt -61,819 B,
  SUP alt -3,014 B, SUP ref -1,808 B, Tier1 ref +9,390 B worse) while adding ~20 s decode
  (~2.5 MB/s CM vs 150-780 MB/s LZMA) and ~335 MB/state; per-block CM (-232,986 B vs
  per-block LZMA in H2) is mostly subsumed by the whole-stream table. Method 3 remains
  reserved.

### Wave 11B — BAM/BAM2 partial range decode for ONTC range reads (2027-01-01)

ONTC `corpus range` on BAM/BAM2 ONTZ+BGZF members now validates the full container
SHA-256/size, builds the BAM reference in memory from FASTA-recipe content chunks when
possible (fallback: materialized temp FASTA), decodes only the overlapping ONTZ blocks, and
rebuilds only the requested BGZF blocks; no decoded BAM temp file or full decoded BAM buffer
is created and empty ranges validate the container without inner decode/rebuild. Outputs are
byte-identical to the original file slices. Landed as `e5e49e4`, rebased onto Wave 12B as
`6066931`.

#### Added

- **Implementation (`src/corpus/extract.blood`, `src/platform/index.blood`, `src/bam/ref.blood`):**
  `Reader.open_refs(path, refs)` + shared private `reader_from_fd`; `bam.ref.ref_hash` shared
  with `parse_fasta`; the `extract_range_ontz_bgzf` BAM/BAM2 branch scans the BGZF recipe for
  the overlapping blocks/raw span, writes the container to a temp file for the full
  SHA-256/size check, builds `BamRef` in memory when `content_codec == CODEC_CHUNKS &&
  outer_recipe == RECIPE_FASTA` and the sum of contig lengths equals `logical_size` (else
  `materialize_ref` + `load_refs`), opens `Reader.open_refs` validating codec (`bam`/`bam2`),
  non-empty entries and `total_raw() == m.logical_size`, decodes the overlapping raw span with
  `Reader.read_raw_range_partial`, and rebuilds only the overlapping BGZF blocks with
  `bam_raw_lo` as decoded base.
- **`Reader.read_raw_range_partial`:** BAM2 v4+ single-block ranges decode standalone via
  `decode_block` (`decode_bam2_block` dependency closure) unless the block's `bam2_qual_blocks`
  count reaches 3/4 of the container's block count (`sum_q * 4 >= n_total * 3`, matching
  Wave 10D); multi-block ranges (`n_hit > 1`, including full coverage) and that high-QUAL case
  call `decode_bam2_all_raw` once (4 threads) and copy overlapping slices. BAM v1/legacy paths
  unchanged.
- **Tests:** `tests/corpus_tests.blood` "corpus ontz bam2 partial range decode" (ref-required +
  no-ref bam2, 2 blocks, start/mid/end/empty/clamp/full, corrupted payload clean fail, temp
  cleanup) and `tests/platform_v2_tests.blood` `legacy_bam2_v5` partial range checks. Suite
  **311/311** on the rebased Wave 11B tree.

#### Changed

- **Measured `corpus range` on the full 16-member archive** (baseline Wave 11A `86315f12…`; one
  run each on the shared host; all outputs SHA-256-matched): `demo.bam` block 3 253.87 →
  **162.52 s** wall, max RSS 1118.3 → **535.2 MiB** (lower-load pre-rebase run 76.36 s /
  555.6 MiB); `demo_normal.bam` block 0 335.93 → **114.29 s**, RSS 415.9 → **204.3 MiB**
  (2.94× wall, 2.04× less RSS); `demo_tumor.bam` block 3 392.88 → **86.17 s**, RSS 1138.7 →
  **783.2 MiB** (4.56× wall, 1.45× less RSS); empty/clamp ranges 0.62–1.74 s. Multi-block and
  high-QUAL ranges keep the container batched decode (`demo_tumor.bam` boundary 327.56 s /
  771.7 MiB, start q=12 337.20 s / 758.1 MiB vs baseline 1138.7 MiB). Reference members are
  FASTA-recipe content chunks for all three BAMs.
- **Rejected / negative:** naive sequential standalone multi-block decode was slower than
  container decode on the 6-block 1 MiB tumor slice (3 MB range 18.96 s vs 8.26 s baseline);
  full16 tumor boundary standalone 383.79 s / 1627.49 s user vs final container fallback
  327.56 s / 618.48 s user; standalone q=2–4 blocks spin on NEON team barriers under
  shared-host load and inflate user CPU (wall/RSS still better; not changed to preserve
  Wave 10D quiet-host scheduling).

#### Verification (Wave 11B, 2027-01-01)

Rebased build `2d1052a7…` (11,632,691 B): `blood check` ok; `blood lint` 0 findings (1
pre-existing advice); `blood test --timeout 120` **311/311**; `selftest` 34/34; legacy
conformance **50/50** (16 legacy, 34 current; refreshed for `2d1052a7…`); `make lib-test` ok
(13 ctypes tests); Python **46/46**; `make linux` ok (`build/ontzip-linux` 12,008,032 B
`0f03ce1e…`). Full conformance matrix, red-team suites, and x86-64 Linux runtime verification
were not re-run for Wave 11B (later re-run on the final build in H2i). Honest limits: q>=9
blocks and multi-block ranges still decode the full container; BAM v1 covered by
tests/fixtures only; timings measured under varying shared-host load (4–51).

### Wave 11C — ONTC block-codec selection probe fix (2027-01-01)

Changes on top of Wave 11A/11D (`8e2f4d8`): ONTC block-codec probe fix (writer output
change for 28 raw blocks; v2 format and codec IDs unchanged) plus the Wave 11C experiment
record. `build/ontzip` **11,549,683 B** sha256
`13e29b8d05d9cfca88a3e973e27a02ac361ef3cb806ba14c7b5bee5bc1360ddd`;
`build/ontzip-linux` **11,921,120 B** static x86-64 ELF sha256
`7a65e53dfbcc453fd6363d3e3229103c0f614fd16be561d1798352e32bfb0e94`.

#### Changed

- **ONTC block codec selection (`src/corpus/archive.blood`, Wave 11C).** `compress_block` now
  always tries zstd-19 (`level`; default 19) and stores `BLOCK_ZSTD` whenever `comp_len <
  raw_len`; LZMA is tried only when zstd-19 compresses the block by ≥1%
  (`cn * 100 < raw_len * 99`), instead of gating both candidates on a zstd level-1 probe.
  The old probe rejected all 182 raw blocks (zstd-1 ratios 0.9942–1.000028), including 28
  blocks where zstd-19 saves 386,938 B total (22 `uhr_rna004_20k.blow5` blocks
  9,236–12,324 B each (251,686 B total) and block 54 62,210 B / block 73 51,289 B); those 28 blocks now store as zstd. Full
  16-member archive: **1,588,165,398 B** sha256 `ad907ab89da3f28dcfda144346a8e964dd2f6d968fa11eb9aa7ed5610419968a` vs baseline
  **1,588,552,216 B** `41e44ef4…` = **−386,818 B** (blocks −386,938 B; metadata +120 B from
  block-table codec/comp_len/data_off changes; metadata raw unchanged 1,958,086 B). No format, version, block-codec ID, reader, or metadata
  layout change; old readers accept the new archive because `BLOCK_ZSTD = 1` is already
  supported in v2. Create 1,362.63 s real / 4,084.39 s user / 10.19 s sys, max RSS
  4,116,758,528 B at load ~31 (baseline 1,669.08 s / 3,636.85 s / 13.15 s at load ~21–65;
  full-run user +447.54 s including zstd-19 on the 182 raw blocks; standalone zstd-19
  microbenchmark ~+106 s CPU).
- **Regression test:** `tests/corpus_tests.blood` "corpus zstd19 compresses blocks missed by
  zstd1 probe" builds a 1.2 MB raw member (600 KB pseudo-random repeated at distance 600 KB,
  beyond zstd-1's 512 KiB window, within zstd-19's window) and asserts one `BLOCK_ZSTD` block
  with `comp_len < raw_len`, byte-exact extraction, and `verify_all == 0`.

#### Rejected / negative (details in `docs/EXPERIMENTS.md` Wave 11C and `docs/BENCHMARKS.md`)

- Per-block brotli q11 (vendored brotli 1.2.0, new `BLOCK_BROTLI=3` candidate): small
  archive 54,607,041→53,252,634 B (−1,354,402 B per-block min; q10+q11 −1,357,509 B), full
  archive potential −1,836,393 B (0.1156%) including raw candidates, but +860,407 B binary
  (+7.46%), 35 vendored C files, new codec ID / v3 or opt-in compatibility break, ~2.7×
  LZMA block CPU, and 12A DNA context-mixing codec supersedes 1.34 MB DNA-block win
  (remaining headroom ~108 KB). Not landed.
- LZMA tuning: default `lc=3 lp=0 pb=2 fb=273 bt4 mc=auto` optimal overall; fixed alternatives
  worse (lc4pb2 +326 B, lc0pb2 +301 B, pb0 +7,102 B, fb128 +7,845 B, hash5 +12,273 B across
  6 blocks); per-block best ≤608 B; metadata lc4pb2 only −142 B. Not landed.
- zstd22/long window: small +11,211 B per-block min; full block 28/55 −18 B each; negligible.
- Metadata: already LZMA; alternatives worse/negligible (lc4pb2 −142 B; brotli q10 +15,610 B,
  q11 +7,431 B; zstd19 +85,377 B; varint chunk table +9,981 B compressed). No change.
- CRAM-forced-raw control: control archive 1,698,664,705 B `d1e304a8…` vs baseline
  1,588,552,216 B `41e44ef4…`; CRAM recipe saves 110,112,489 B (6.482% of control).
  Wave 7C −6.620% decomposition: −6.408% recipe/metadata, −0.212% unrelated container
  codec/writer changes.

#### Gates (Wave 11C)

`blood check` ok; `blood lint` 0 findings (1 pre-existing advice); `blood test --timeout 120`
**307/307**; `blood build -o build/ontzip` ok; `selftest` 34/34; legacy conformance 50/50
(16 legacy, 34 current; refreshed for `13e29b8d…`); Python **46/46**; `make lib-test` 13/13
(`build/libontzip.dylib` 10,202,860 B `8f0f8df3…`, `build/libontzip.a` 14,876,048 B
`4affc7da…`); `make linux` ok (`build/ontzip-linux` 11,921,120 B `7a65e53d…`). New full
16-member archive **1,588,165,398 B** sha256 `ad907ab89da3f28dcfda144346a8e964dd2f6d968fa11eb9aa7ed5610419968a` (`1,362.63 s real / 4,084.39 s user / 10.19 s sys`, max RSS `4,116,758,528 B`); `verify_new16.py` OK (30/30 zstd blocks decompressed + CRC32C match; 28 raw→zstd blocks match zstd-19 sizes; all 184 other blocks unchanged; metadata raw differs only in block table: 28 codec bytes + comp_len/data_off fields; header offsets consistent); affected members 7, 8, 9, 10, 11, 13, 14 extracted streaming to SHA-256 matching `corpus info`; old binary `86315f12…` info rc=0 and member 11 extraction SHA-256 match; `corpus info` rc=0. Full conformance matrix, red-team refresh,
and full 16-member `corpus verify` were not re-run for Wave 11C.

### Wave 11D — Python libontzip ctypes backend with CLI fallback (2027-01-01)

Changes on top of the v1.0.1 candidate tree (`3ecd996`). No Blood source, CLI, or library
code changed: `build/ontzip` (`bf2b6537…`) and `build/libontzip.dylib` (`e7b0b5b7…`) are
byte-identical before and after.

#### Added

- **Python in-process `libontzip` ctypes backend with CLI fallback (Wave 11D):**
  `python/ontzip` now runs `encode`, `decode`, `verify`, and `info(json=True)` in-process
  through the `libontzip` C ABI (ABI v1) when the shared library is discoverable, and falls
  back to the existing CLI subprocess backend for CLI-only features. New modules:
  `python/ontzip/_lib.py` (ctypes binding to the 15 exported symbols; library discovery
  order `ONTZIP_LIB` -> `<repo>/build/libontzip.dylib|.so` -> next to the resolved `ontzip`
  binary; load cache keyed by realpath/mtime/size; ABI status + last_error mapped to the
  CLI's stderr wording), `python/ontzip/_report.py` (reconstructs the CLI `enc --json` /
  `verify --json` reports and input format/codec detection from the container, input
  header, and measured elapsed time; signal-sf `rc_bytes`/`eb_bytes`/`x0_bytes` breakdown
  for SF01 and P5SG v1/v2, the latter via stdlib `compression.zstd`), and
  `python/ontzip/_errors.py` (`OntzipError` plus `OntzipNotFoundError`,
  `OntzipTimeoutError`, `OntzipLibraryError`, `OntzipUnsupportedError`).
- **Backend selection without API breakage:** every module function and `Ontzip` accept a
  keyword-only `backend="auto"|"lib"|"cli"` (default `"auto"`); `Ontzip(bin_path=None, *,
  timeout=None, backend="auto")` exposes `bin_path` (`str | None`), `lib_path`
  (`str | None`), `backend`, `timeout`; `find_library()` is exported. Under `"auto"` the
  library serves `encode` (known codec, file paths, UTF-8, no `timeout`/`block_size`/
  `extra_args`, `threads` 1..64 or default, not PQT0+auto, not signal-sf on POD5 without
  zstd), `decode` to a file for all formats, `decode` to bytes for buffer-API-supported
  containers (not BAM/BAM2/CRAM/POD5, not P5MD/P5FB/P5SG/SFMD payloads, not PQTZ table
  containers or raw CRAM input), `verify`, and `info(json=True)`; everything else
  (`index_build`,
  `get_record`, `get_region`, `get_block`, `run`, `info(json=False)`, stdin/stdout `"-"`,
  timeouts, `block_size`, `extra_args`, non-UTF-8 paths, unknown codecs) falls back to the
  CLI. With `backend="lib"` those raise `OntzipUnsupportedError`, a missing library raises
  `OntzipLibraryError`, and unknown codec / out-of-range threads raise `OntzipError` with
  `returncode=2` and CLI stderr wording.
- **CLI-identical results:** byte-identical containers across 21 encode cases (`fastq`,
  `auto`, `signal`, `signal-scm2`, `vcf`, `bed`, `bam`, `bam2`, `cram`, `pod5`, `fast5`,
  `slow5`, `fastq-nn`, `fastq-cons`, `store`, `delta`, `ref-fastq`, `signal-sf`,
  `fast5-sf`, `slow5-sf`, gzip FASTQ), identical `EncodeResult` fields and report dicts
  (minus `encode_ms`/`encode_mbps`), identical `VerifyResult` fields and verify JSON (minus
  `elapsed_ms`), identical `info` dicts, and identical decoded bytes. Documented
  differences: lib `verify` on a partial multi-block failure reports `raw_bytes=0` (auto
  re-runs the CLI verify when a binary is available to match exactly), lib `stderr` has no
  trailing newline and lib errors carry a `libontzip <fn> failed ...` message with
  `command=(library_path, "ontzip_<fn>")`, and `timeout` is CLI-only.
- **Tests:** `python/tests/test_lib_backend.py` (17 tests: 5 backend/discovery unit tests
  that always run, 7 lib-backend tests, 5 lib-vs-CLI parity tests; lib/parity tests skip
  cleanly when the library or binary is absent). Python suite: **46/46** with the library
  built (16 existing subprocess + 13 ctypes + 17 new); without the library 21 run and 25
  skip. The existing 29 tests are unchanged.
- **Docs:** `docs/PYTHON_API.md` (backends, library discovery, dispatch rules, report
  reconstruction, limitations, tests), `docs/C_LIBRARY.md` (package now uses the ABI,
  Wave 11D verification note, follow-ups), `python/README.md`.

#### Verification (Wave 11D, 2027-01-01)

- **Tree:** worktree on `3ecd996` (Wave 10 H2h, v1.0.1 candidate) + Wave 11D Python
  changes only; Blood v0.0.28, macOS arm64 (Apple M4 Pro). Binaries unchanged before and
  after: `build/ontzip` 11,533,043 B sha256
  `bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432`;
  `build/libontzip.dylib` 10,153,244 B
  `e7b0b5b72fd4f870355b18eb5b62d853d79ba3b4f336ce16c597c97fee936fb5`;
  `build/libontzip.a` 14,870,672 B
  `7218adadcde2937d75be2ab978ffb052975193c2b3da8b6fdb9648de4eef89e4`; `make linux`
  reproduces `build/ontzip-linux` 11,903,328 B
  `2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef`.
- **Gates:** `blood check` ok; `blood lint` 0 findings (1 pre-existing advice
  `src/cram/cram.blood:113`); `blood test --timeout 120` **304/304** (116.9 s, with
  `corpora/chrom_acc_576.pod5` and `corpora/wave2/demo.bam` hardlinked); `./build/ontzip
  selftest` 34/34; `python3 tools/legacy_conformance.py --bin build/ontzip` **50/50** (16
  legacy, 34 current); `make lib-test` ok (C smoke against the dylib and the static
  archive, 15 exported symbols, 13 ctypes tests OK in 3.2 s); `make linux` ok.
- **Python suite:** `python3 -m unittest discover -s python/tests` -> **46/46** in 8.6 s
  with the library built (16 subprocess + 13 ctypes + 17 new lib/parity); with
  `build/libontzip.dylib` moved aside -> 46 tests, **21 run, 25 skipped**, OK (1.1 s).
- **Parity evidence:** `python/tests/test_lib_backend.py` compares lib and CLI output for
  21 encode cases (container SHA-256 equality, `EncodeResult` fields, report dicts minus
  `encode_ms`/`encode_mbps`, `VerifyResult` fields and verify JSON minus `elapsed_ms`,
  `info` dicts, decoded file and bytes), corrupt/missing/garbage verify, partial
  multi-block POD5 verify failure, auto fallbacks (`block_size`, `extra_args`, `timeout`,
  `info(json=False)`, invalid threads), and module-level `backend=` keywords. Manual
  probe of a 46 MB PQT0 -> PQTZ table container (corpora, not committed): auto encode
  fell back to the CLI (codec `table`, 11 blocks), `lib.decode(out)` raised
  `OntzipUnsupportedError`, `auto.decode(out)` matched `lib.decode(out, path)` byte for
  byte, and `verify`/`info` raised the same `OntzipError` (`returncode=1`,
  `ontzip: codec error: CodecError.BadMagic`) on all three backends.
- **Disk:** workspace `du -sh` 6.0 GB (limit 23 GB); scratch corpora hardlinks removed.

### Wave 11A — fixes for Wave 10 H2h observations (2027-01-01)

Wave 11A fixes the four pre-existing observations disclosed by Wave 10 H2h
(`docs/REDTEAM_WAVE4.md` §13.12) on top of the v1.0.1 candidate. Container and codec output
bytes are unchanged for valid inputs; the fixes reject malformed inputs earlier and bind
sidecars to their container. Rebased onto Wave 11D (`4fa2cfa`); Python suite 46/46. `build/ontzip` **11,549,683 B** sha256
`86315f1268ad8a4cce855f4ceef63480299fade1ef091decf5cf83ea9a9fe524`.

#### Fixed

- **ONTC `corpus range` BGZF recipe validation:** `src/corpus/extract.blood` adds
  `validate_bgzf_recipe_meta` (recipe bounds, `comp_id` in `{0,1,2}`, sum `raw_len` ==
  `logical_size`, sum `comp_len + 26` == `raw_size`) and calls it from both the ONTZ+BGZF
  range path (`extract_range`) and the recipe reconstructor (`extract_range_ontz_bgzf`), and
  adds `verify_exc_payload` to inflate `COMP_EXC` payloads and verify them against the raw
  block in both range loops; `bgzf_process_block` also rejects unknown `comp_id` values so
  `corpus verify`/`extract` and `corpus range` agree. Crafted recipes that previously made
  `corpus range` exit 0 with empty/wrong bytes (e.g. `n_blocks=0` or `comp_len` reduced by 8)
  now fail cleanly with exit 1 (`bgzf recipe content size mismatch` / `bgzf recipe output size
  mismatch` / `bad bgzf recipe block`), matching `verify`/`extract`. Valid archives are
  unchanged (`corpus range` still rc 0 byte-exact).
- **`.oidx` sidecar container binding:** `src/platform/index.blood` bumps the sidecar format
  to v3 (`INDEX_VERSION=3`, 128 B header, 32-byte container SHA-256 at offset 96;
  `RecordIndex.container_sha256`) and adds `validate_record_index` /
  `validate_sidecar_file`: container size and block size must match (plus block count for
  block-indexed formats), and v3 sidecars additionally verify the container SHA-256.
  `Reader.open_with_index` validates an existing sidecar before attaching FQZ5 checkpoints;
  `get-record`/`get-read`/`get-region`, `bench-random`, and `index build` callers validate
  the loaded sidecar. Legacy v1/v2 sidecars remain readable and are validated against the
  same container size/block size/block count rule. A sidecar built for another container
  (or with a tampered SHA-256 even after resealing CRCs) is rejected cleanly (exit 1,
  `sidecar container size mismatch` / `sidecar container sha256 mismatch`) instead of
  returning wrong record bytes; a missing sidecar path is still ignored by `--index` as
  before.
- **VCF gzip/BGZF prefix larger than `--block-size`:** `src/vcf/stream.blood` `VcfIn.next_block`
  now calls `fill_raw(bs + 1)` whenever the raw buffer is empty or mode is still undetected
  (`mode == 0`), so a gzip/BGZF prefix larger than the block size still triggers mode
  detection instead of storing compressed bytes as `VCFR`. On a 67,151 B gzip VCF (378,629 B
  raw, 10,000 records) with `enc --codec vcf --block-size 16384`: 39,925 B container (9.484x,
  24 blocks), `dec` byte-exact to raw VCF, `verify` 24/24; `corpus create
  --codec-block-size 16384` on the BGZF variant now verifies OK and `corpus range` returns
  rc 0.
- **`--help` `--threads N` on Wave 10D commands:** `src/io.blood` `print_usage` now lists
  `[--threads N]` on `index build`, `get-block`, `get-range`, `get-record`, `get-read`,
  `get-region`, and `bam2sam` (flags were already accepted and documented in `docs/USAGE.md`).

#### Added

- **Tests:** `tests/platform_tests.blood` "cli version command and flags" asserts `--threads N`
  on all 7 help lines; `tests/vcf_tests.blood` adds "vcf gzip prefix larger than block size
  roundtrip" (gzip VCF > 16 KiB, `enc --codec vcf --block-size 16384`, `dec` == raw, `verify`,
  `corpus create` ontz+recipe, `corpus verify`, `corpus extract` == gz);
  `tests/platform_v2_tests.blood` adds "platform v2 sidecar container binding" (cross-container
  `get-record`/`get-region` rejected, own sidecar works, tampered SHA resealed CRC rejected,
  legacy v2 sidecar accepted on its own container and rejected on another) and updates sidecar
  version expectations from 2 to 3; `tests/corpus_tests.blood` extends the ONTC BGZF range test
  with `n_blocks=0` and reduced `comp_len` crafted recipes (range/extract clean fail).
- **Red-team probes:** `experiments/redteam-wave4/tools/platform_test.py` adds
  `recipe_nblocks0` / `recipe_b0_complen_minus8` mutations to `ontc_stream_range` and
  cross-container sidecar cases (`sidecar_other_record`, `sidecar_other_region`,
  `sidecar_bind=2`) plus `side_sha_flip_resealed` / `side_legacy_v2` to `bamz_random_access`;
  `experiments/redteam-wave4/tools/audit_probe.py` adds `help_threads_flags` (7/7 commands)
  and `vcf_gzip_prefix_block_size` (67,151 B gz -> 39,925 B, `dec` matches raw).
- **Docs:** `docs/REDTEAM_WAVE4.md` §13.13, `docs/PLATFORM.md` (v3 sidecar format/binding and
  Wave 11A notes), `docs/USAGE.md`, `docs/SPEC.md`, `docs/EXPERIMENTS.md` (Wave 11A entry), and
  `experiments/redteam-wave4/spec/registry.json` sidecar notes. `docs/RELEASE_NOTES_v1.0.1.md`
  is intentionally unchanged.

### Wave 10A–10D — v1.0.1 candidate changes (2027-01-01)

Wave 10 post-1.0.0 changes on top of the v1.0.0 tag (`4b3cb84`); the v1.0.0 tag and its
release artifacts are unchanged. At the time of Wave 10 the v1.0.1 tag was pending; the
consolidated `[1.0.1] - 2027-01-01` entry above covers the final H2i-verified build (see
`docs/RELEASE_NOTES_v1.0.1.md`).

#### Added

- **Version reporting (Wave 10B):** the CLI now accepts `version`, `--version`, and `-V`
  (exit 0) and prints:
  `ontzip 1.0.1`, `container: ontz-v1 (version 1)`, `codecs: 14`. Implemented by
  `ontzip.platform.registry.ONTZIP_VERSION` / `version_text()` (`src/platform/registry.blood`)
  and dispatched in `src/io.blood`. `--help` lists the command and its footer now describes the
  ONTC v2 writer (CDC chunk dedup, per-block zstd-19/LZMA, gzip/BGZF/FASTA/BFQ1/CRR1 recipes)
  and current `corpus range` support (raw/gzip/BGZF/FASTA recipes and ONTZ+BGZF VCF/BED/BAM
  members; POD5/FAST5/SLOW5/FASTQ/plasmid and bam-fastq/cram-recipe reject range).
- **Native C library `libontzip` (Wave 10A):** ABI version 1 / library version `1.0.1`
  in `include/libontzip.h`, implemented by `@export` wrappers in `lib/capi.blood` (plus the
  C support shim `lib/libontzip_shim.c`) over the in-process platform API — no shelling out.
  Exports `ontzip_version`, `ontzip_last_error`, `ontzip_clear_error`, `ontzip_free`,
  file API `ontzip_encode_file` / `ontzip_decode_file` / `ontzip_verify_file`, buffer API
  `ontzip_encode_buffer` / `ontzip_decode_buffer` (24-byte `ontzip_buf`, caller-freed with
  `ontzip_free`), and `ontzip_info_json` (allocated NUL-terminated `ontzip.info.v1` JSON;
  signal-sf info for SF containers). Status codes `0 ok / 1 error / 2 usage`; thread-local
  last error; `--rt-prefix ontzip` runtime helpers (`ontzip_thread_enter/leave`,
  `ontzip_last_trap_code/msg`, `ontzip_cdylib_last_trap`). Build/test targets: `make lib`
  (`tools/build_lib.sh` -> `build/libontzip.dylib` + `build/libontzip.a` + generated headers)
  and `make lib-test` (C smoke `tools/libontzip_smoke.{c,sh}` linked against both libraries,
  plus `python/tests/test_libontzip_ctypes.py`, 13 ctypes tests). The C ABI lives in `lib/`
  (excluded from the root package via `unloaded: ["experiments/**", "lib/**"]`) and is staged
  into `build/.libpkg`, so `build/ontzip` / `build/ontzip-linux` stay byte-identical to the
  CLI-only build. Docs: `docs/C_LIBRARY.md`, README C library section, ARCHITECTURE Wave 10A,
  PYTHON_API ctypes note, BLOOD Wave 10A `@export` findings.
- **Test:** `tests/platform_tests.blood` "cli version command and flags" asserts `version`,
  `--version`, and `-V` exit 0 with the exact three-line report, `--help` contains the version
  line and ONTC v2 footer (and no ONTC v1 text), and an unknown command still exits 2.
- **ONTC create/verify speed + streaming range decode (Wave 10C):** `src/corpus/archive.blood`
  parallel block compression (`BlockComp`, `ChunkStore.pending`/`batch_cap`,
  `compress_block`/`drain_pending`/`flush_block`), `src/vcf/stream.blood` and
  `src/bed/stream.blood` `decode_container_range_mem`, `src/corpus/extract.blood` range decode
  integration with `BamDecCache`/`extract_member_cached` and `verify_all` heavy-first +
  BAM/light lanes with member-order output, shared extern services in
  `src/platform/api.blood`/`interop.blood`/`src/pod5/pod5.blood`. Archives and range outputs
  are byte-identical (16-member archive `41e44ef4…`). Measured on the pre-rebase build:
  create 1181.19 → 1089.60 s (-7.8%), verify 1386.62 → 1355.59 s (-2.2%, instructions -12.9%,
  CRAM member 15 302.11 → 4.90 s), range 64 KiB RSS 1.23 GB → 120 MB (sup), 379 MB → 101 MB
  (tier1), 836 MB → 74 MB (BED), 2.36 GB → 102 MB (giab), 3.05–9.21x faster. Tests: +2 corpus
  tests (303/303 at Wave 10C; 304/304 on the final tree).
- **BAMZ multi-block standalone decode / random access (Wave 10D):** decoder-only changes in
  `src/ffi/bamz2.c` (+ `src/platform/api.blood`/`reader.blood`/`cli.blood`/`src/io.blood`):
  `bamz2_block_decode_global` decodes the target + primary dependency closure in parallel
  (SEQ-only primaries skip QUAL), row-split NEON quality teams (2/4 persistent threads, same
  dot-product order), new `bamz2_block_qual_blocks` FFI symbol and container-level batched
  decode for targets needing QUAL from 9+ blocks, additive `--threads N` on `get-block`,
  `get-range`, `get-record`, `get-read`, `get-region`, `bam2sam`, and `index build`. New test
  "platform v2 bam2 multi-block threads options". Measured: 6-block slice `get-block 0`
  6.06 → 2.55 s, `get-record 60` 6.04 → 2.31 s, `get-region`/`get-range`/`bam2sam`/`index
  build` ~33.4 → 7.5 s; 12-block tumor `get-block 0` 321.9 s, `get-block 3` 70.0 s (was
  ~2,190 s estimate), `bam2sam` 313.7 s, `index build` 304.2 s (host load 2.7–25.6).
  Containers and decoded bytes are identical.

#### Changed

- **Version bump:** `package.blood` `version "1.0.1"`; Python package
  `python/pyproject.toml` `1.0.1` and `python/ontzip/__init__.py` `__version__ = "1.0.1"`
  (was `0.1.0`). The v1.0.0 tag stays at `4b3cb84`; this lands after it.
- **Docs:** added post-1.0.0 build notes to `README.md`, `docs/README.md`, `docs/SPEC.md`,
  `docs/ARCHITECTURE.md`, `docs/BENCHMARKS.md`, `docs/USAGE.md`, `docs/RESULTS.md`,
  `docs/PLATFORM.md`, `docs/COMPATIBILITY.md`, `docs/EXPERIMENTS.md`, `docs/QUICKSTART.md`,
  `docs/PYTHON_API.md`, `docs/C_LIBRARY.md`, and `docs/RELEASE_NOTES_v1.0.0.md`; added
  `docs/RELEASE_NOTES_v1.0.1.md`; refreshed the current-build headers and verification docs to
  the final Wave 10 H2h build `bf2b6537…` / `2cfa8746…`;
  `docs/conformance/legacy_fixtures.{json,md}` refreshed for `bf2b6537…`.

#### Security

- Final-build red-team verification on `bf2b6537…` (Wave 10 H2h, 2027-01-01T01:22:59Z–01:43:35Z,
  1236.3 s): **0 serious findings**. Corrupt 16 codecs / 28,616 cases (28,566 clean_fail, 50
  accepted_invalid bam2); fuzz 21 targets / 1,856 cases (1,280 file + 576 payload); stream
  22/22; cross_version 47/47 (21 legacy); platform 35/35 (33 + `ontc_stream_range` +
  `bamz_random_access`); audit 41 probes (40 ok / 1 info / 0 defects; + `version_command` +
  `libontzip_error_paths`). Details in `docs/REDTEAM_WAVE4.md` §13.12. Pre-existing
  observations from probe building (reproduced on `79bc926c…`, not introduced by Wave 10) are
  listed in §13.12.

#### Intermediate verification (Wave 10A/10B/10C intermediate builds)

- **Wave 10B (on `12df349`, intermediate build):** `build/ontzip` 11,466,707 B sha256
  `f8f79678e46d5e24fc2bcb70fb17e107a88445e0b825a67ab14af32f55c6f335`; `build/ontzip-linux`
  11,819,744 B sha256
  `7bc7bd37e8f5751593f89429ae5d446aef4898408e54fbd006de50cc7e44c307`. Gates: `blood check` ok;
  `blood lint` 0 findings (1 pre-existing advice); `blood test --timeout 120` **301/301**;
  `selftest` 34/34; legacy conformance **50/50** (16 legacy, 34 current); Python API 16/16;
  `make linux` ok. Not full-matrix verified.
- **Wave 10A libontzip (on `12df349`):** `make lib` produced `build/libontzip.dylib`
  10,186,444 B sha256 `54901038…` and `build/libontzip.a` 14,949,920 B sha256 `e6353fd3…`;
  `make lib-test` passed (C smoke 40 checks against each of dylib and static archive; 15
  exported symbols match the header; Python ctypes 13/13, including byte-identical containers
  vs the CLI for fastq/signal/vcf/auto/ref/fastq-nn/signal-sf); Python suite 29/29; CLI
  binaries unchanged. Linux library build/runtime not verified.
- **Wave 10C pre-rebase (on `c10f8fc`, intermediate build):** `build/ontzip` 11,499,891 B
  sha256 `9fd9603044dd8634f07cb9e35f0933a1fa6bb8f4c2470693026d0301d405a837`;
  `build/ontzip-linux` 11,864,160 B sha256 `ea5a8072178e49dd6cc6739d3227f13ebc2a7183251ebd54384ebbe335d19c07`.
  Gates: `blood check` ok; `blood lint` 0 findings (1 pre-existing advice); `blood test
  --timeout 120` **303/303**; `selftest` 34/34; legacy conformance **50/50**; `make linux` ok.
  Rebased onto `c10f8fc` as `76e40d8`; not full-matrix verified.
- Full conformance matrix, red-team suites, and x86-64 Linux runtime verification were **not**
  re-run on these intermediate binaries; they were re-run on the final H2h build below.

#### Final verification (Wave 10 H2h, 2027-01-01)

- **Final v1.0.1 candidate build on main `5b95cba`** (Wave 10A libontzip C ABI, Wave 10B
  `version`/v1.0.1 bump, Wave 10C ONTC parallel block compression + streaming VCF/BED range
  decode + verify cache/lanes, Wave 10D BAMZ multi-block standalone decode/random access, on
  Wave 9 H2g `c420996`; Blood v0.0.28): `build/ontzip` **11,533,043 B** sha256
  `bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432`; `build/ontzip-linux`
  **11,903,328 B** sha256
  `2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef` (static stripped x86-64
  ELF, `BLOOD_CPU=x86-64-v3`). Gates: `blood check` ok; `blood lint` 0 findings (1
  pre-existing advice); `blood test --timeout 120` **304/304**; `selftest` 34/34; legacy
  conformance **50/50** (16 legacy, 34 current; refreshed for `bf2b6537…`); `make lib` /
  `make lib-test` ok (`build/libontzip.dylib` 10,153,244 B `e7b0b5b7…`, `build/libontzip.a`
  14,870,672 B `7218adad…`, 15 exported symbols, C smoke against both libraries, 13 ctypes
  tests); Python **29/29**; `make linux` ok.
- **Full conformance matrix fresh on `bf2b6537…`** (5 balanced queues, restarted after an
  orchestrator timeout; window 2027-01-01T01:41:51Z–2027-01-01T03:00:53Z, merged 2027-01-01T03:01:02Z): **68 experiments /
  129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped**, every entry
  `build_sha256=bf2b6537…`, **1,909/1,909 edge-case checks** and **66/66 extra checks** pass;
  all 129 H2g entries have byte-identical `comp_bytes` and decoded SHA-256.
  `docs/conformance/{results.json,leaderboard.md,README.md}` and
  `docs/conformance/legacy_fixtures.{json,md}` refreshed.
- **Red-team fresh on `bf2b6537…`** (2027-01-01T01:22:59Z–01:43:35Z, 1236.3 s):
  `serious_total=0`; corrupt 16 codecs / 28,616 cases (28,566 clean_fail, 50 accepted_invalid
  bam2), fuzz 21 targets / 1,856 cases (1,280 file + 576 payload), stream 22/22,
  cross_version 47/47 (21 legacy), platform **35/35** (33 + new `ontc_stream_range` +
  `bamz_random_access`), audit **41 probes** (40 ok / 1 info / 0 defects; + new
  `version_command` + `libontzip_error_paths`); `docs/REDTEAM_WAVE4.md` §13.12 and
  `experiments/redteam-wave4/results/` refreshed (corrupt.json/fuzz.json byte-identical to
  H2g; new probe code in `platform_test.py`/`audit_probe.py`).
- **16-member ONTC archive + range reads on `bf2b6537…`:** 1,588,552,216 B sha256 `41e44ef4…` (16 members, 3 refs, 174,357 chunks, 212 blocks; create 1975.38 s real / 4561.50 s user / 15.85 s sys, max RSS 2,222,800,896 B at load 17.07→50.77; verify 1833.32 s real / 4395.22 s user / 11.52 s sys, max RSS 2,381,955,072 B, OK 16/16; 12/12 routed VCF/BED range reads byte-identical to full extracts, 0.15–1.50 s, RSS 48–120 MB under load 45–57).
- **BAMZ random-access feature verification** on a 6-block `demo_tumor.bam` slice (raw
  5,988,139 B, 138 records, container 1,311,142 B `66e06d32…`): sidecar 1,564 B `e5967c85…`
  (JSON version 2, bam, 6 blocks, 138 records); `get-block` 0/2/5 byte-exact (`af5cc9cb…`,
  `8baed741…`, `48dea9fc…`); `get-record 60` 24,455 B `c4c73f7a…`; `get-region chr20
  17350000 17354000` 138 records 5,987,358 B `9137ac08…`; `get-range` 0..5988139 equals full
  `dec` (`0f70b9d3…`); `bam2sam` 7,833,170 B `58b4b59f…` equals `samtools view -h --no-PG`.
  Timings were measured under heavy concurrent verification load (load 50–66: 20–160 s per
  command), so the dedicated Wave 10D numbers (load 8.8–9.8) remain the reference; outputs
  match byte-for-byte.
- **x86-64 Linux runtime verified** on GitHub Actions `ubuntu-latest` run **53068715636**
  (2027-01-01, on `2cfa8746…`): asset sha256 verified, static stripped x86-64 ELF, `selftest`
  34/34, `corpus selftest` OK, legacy conformance 50/50 (16 legacy, 34 current), 9 byte-exact
  round-trips (`signal-scm3`, `fastq`, `fastq-nn`, `vcf`, `bed`, `pod5`, `bam --ref`,
  `bam2 --ref`, `signal-fst2`). `.github/workflows/linux-verify.yml` sha256 pin and release
  `linux-verify-20261230` asset/notes updated (commit `5b95cba`).
- **`docs/QUICKSTART.md` walkthrough** re-run end-to-end on `bf2b6537…`: every container size
  and SHA-256 matched the captured outputs; header/hashes/test count refreshed (Python 29
  tests).
- **Docs refreshed to the final build** (`5b95cba` / `bf2b6537…` / `2cfa8746…`, Linux run
  53068715636): `README.md`, `docs/README.md`, `docs/SPEC.md`, `docs/RESULTS.md`,
  `docs/BENCHMARKS.md`, `docs/PLATFORM.md`, `docs/ARCHITECTURE.md`, `docs/COMPATIBILITY.md`,
  `docs/USAGE.md`, `docs/EXPERIMENTS.md`, `docs/CROSSCOMPILE.md`, `docs/BLOOD.md`,
  `docs/PYTHON_API.md`, `docs/C_LIBRARY.md`, `docs/QUICKSTART.md`,
  `docs/RELEASE_NOTES_v1.0.1.md` (new), `docs/RELEASE_NOTES_v1.0.0.md`,
  `docs/benchmarks/leaderboard.md`, `docs/benchmarks/specialized_baselines.md`,
  `docs/conformance/*`, `docs/REDTEAM_WAVE4.md`, and this file. Earlier intermediate Wave 10
  blocks are labelled as intermediate/superseded; the v1.0.0 release build `79bc926c…` /
  `4d847616…` is kept as the earlier verified build.
- **No product code changes in H2h:** `src/`, `lib/`, `include/`, `package.blood`, and
  `Makefile` are untouched; the binary hashes above are unchanged from `a369aaf` plus the
  docs/workflow commits. Tests/tools changed: `tools/conformance.py` (preserve `unloaded`
  globs that match copied harness files so `integrated-signal`/`integrated-fastq` harness
  builds see `lib/capi.blood` and `lib/libontzip_shim.c`), and new red-team probes in
  `experiments/redteam-wave4/tools/{platform_test,audit_probe}.py`.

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
- **Verification tooling**: `selftest` (34 checks), `tests/` (300 tests), legacy conformance
  fixtures (50 fixtures: 16 legacy, 34 current) with `tools/legacy_conformance.py`,
  conformance harness (`tools/conformance.sh`, 68 experiments / 129 entries / 25 corpora on
  the final build `79bc926c…`), and red-team suites (corrupt, fuzz, stream, cross-version,
  platform, audit).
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
- **Compiler and performance (Wave 4C, 5C, 5D, 5B, 8A2, 8B, 8C, 9A, 9B, Blood v0.0.26/0.0.28)**: bounded
  peak RSS on FQZ9/FAST5/SLOW5/BAMZ v4 (Wave 4C); Blood v0.0.26 upgrade (build 11,482,227 B
  `30f2587b…`, 272/272 tests, 19/19 A/B byte-identical) and Blood v0.0.28 upgrade (build
  11,333,923 B `8494d77e…`, 276/276 tests, 28/28 A/B byte-identical). Wave 9A FQZ10 speed
  (`--codec fastq-nn`, C SMix2 kernel `src/ffi/smix2_kernel.c` + transposed 128/64 split
  pipeline): gm24631 4T encode **56.642 s = 4.354 MB/s**, decode **59.969 s = 4.113 MB/s**
  (`fqz9-speed` 3.52 → 4.11 MB/s), containers byte-identical to baseline (gm 76,417,107 B
  `30bbdffc…`, zymo 155,009,073 B `547c9b03…`, 16S 270,169,721 B `e2e2e5da…`). Wave 9B BAMZ
  v6 SME decode two-worker batch policy (`src/ffi/bamz2.c`, decoder-only, encoder bytes
  unchanged): 4T BAMZ v6 decode on `demo_tumor.bam` 350.61 s → **314.19 s** (**1.116x**,
  **1.2160 MB/s** raw BAM), `demo_normal.bam` 293.62 s → **212.10 s** (**1.384x**),
  `demo.bam` 241.16 s → **181.34 s** (**1.330x**), decoded raw BAM SHA-256 unchanged.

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

- Final-build red-team verification on `79bc926c…` (v1.0.0 release — Wave 9 H2g,
  2026-12-31T19:40:17Z–19:54:09Z, 832.3 s): **0 serious findings**. Corrupt 16 codecs / 28,616
  cases (28,566 clean_fail, 50 accepted_invalid bam2); fuzz 21 targets / 1,856 cases (1,280
  file + 576 payload); stream 22/22; cross_version 47/47 (21 legacy); platform 33/33
  (`bamz6_mm6`; `ontc_cram_recipe` oob=74 all clean fail); audit 39 probes (38 ok / 1 info / 0
  defects). Details in `docs/REDTEAM_WAVE4.md` §13.11.
- Earlier red-team verification on `fd59bc10…` (Wave 8 H2f, 2026-12-31T02:42:28Z–03:06:08Z):
  **0 serious findings** with the same suite counts (details in `docs/REDTEAM_WAVE4.md`
  §13.10).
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

- **No `--version`/`version` command** (resolved in the v1.0.1 candidate above): the v1.0.0 CLI
  does not recognize `--version`, `version`, or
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
- **CLI help footer** (fixed in the v1.0.1 candidate above): the v1.0.0 built-in `--help`
  footer still describes `corpus create` as ONTC v1; the current writer emits ONTC v2 (see
  `docs/PLATFORM.md` §22–24 and `docs/USAGE.md`).
- **Python API scope** (native library added in Wave 10A above): the `python/ontzip`
  package (version 0.1.0 at v1.0.0) is a pure-stdlib subprocess wrapper around the CLI; at
  v1.0.0 there was no shared library or C ABI yet (`libontzip` feasibility and the path to a
  C ABI are in `docs/ARCHITECTURE.md` Wave 9D; the C ABI now exists in `docs/C_LIBRARY.md`,
  but the Python package still uses the subprocess backend).

### Release preparation (Wave 9E, 2026-12-31)

- Added `CHANGELOG.md`, `docs/RELEASE_NOTES_v1.0.0.md`, and `docs/QUICKSTART.md`; added the
  v1.0.0 release banner and documentation pointers to `README.md`; filled missing entries in
  the `docs/README.md` index (`QUICKSTART`, `RELEASE_NOTES_v1.0.0`, `CHANGELOG`, `PLATFORM`,
  `COMPATIBILITY`, `REDTEAM_WAVE4`, `BLOOD`, `RESEARCH`).
- Refreshed current-build headers at Wave 9E time to `00d814e` (build base `caa61a3` + H2f
  fix `f201204`, build `fd59bc10…`) and updated stale Linux runtime references to GitHub
  Actions run 52886454198 on the Wave 8 H2f build `095e2801…` (50/50 legacy, 9 byte-exact
  round-trips) in `README.md`, `docs/SPEC.md`, `docs/RESULTS.md`, `docs/PLATFORM.md`,
  `docs/USAGE.md`, `docs/ARCHITECTURE.md`, and `docs/CROSSCOMPILE.md` (later superseded by
  Wave 9A/9B builds; the final v1.0.0 build verified in H2g is `79bc926c…` / `4d847616…`,
  Linux run 53027258651).
- Corrected stale current-build claims about BAMZ v5 (current encoder is BAMZ v6) and
  refreshed the README daily-driver/cold-archive rows for BAM2 and ONTC to the final-build
  numbers.
- Rebased onto `7972e86` (Wave 9D: Python API package + docs; docs/Python only, no Blood/C
  changes) and documented the Python API alongside the release notes, quickstart, and index;
  `python3 -m unittest discover -s python/tests -v` passes 16/16.
- No source, build, format, or binary changes at Wave 9E time: `build/ontzip` remained
  11,416,851 B sha256 `fd59bc10c94a525dec5eeaaa291aaa54a49bce8cc8bf351cdabd0930ead345fc` and
  `build/ontzip-linux` remained 11,782,048 B sha256
  `095e280108643e3a70650e719a918e4dc78c049b384b5bcc96b9d1894457dc1e` (superseded by the
  Wave 9A/9B builds; final v1.0.0 build: `79bc926c…` / `4d847616…`).
- Version reporting documented rather than changed (see Known limitations); recommended
  follow-up: add `version`/`--version` printing `ontzip 1.0.0` plus build info, bump
  `package.blood`, re-run full conformance/red-team/Linux verification, and re-tag.

### Final verification (Wave 9 H2g, 2026-12-31)

- **Final v1.0.0 build on main `c420996`** (Wave 9A FQZ10 speed, Wave 9B BAMZ v6 SME decode
  two-worker batch policy, Wave 9C competitor baselines docs, Wave 9D Python API package,
  Wave 9E release readiness, on Wave 8 H2f `00d814e`; Blood v0.0.28): `build/ontzip`
  **11,466,707 B** sha256
  `79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`; `build/ontzip-linux`
  **11,817,248 B** sha256
  `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52` (static stripped x86-64
  ELF, `BLOOD_CPU=x86-64-v3`). Gates: `blood check` ok; `blood lint` 0 findings (1
  pre-existing advice); `blood test --timeout 120` **300/300**; `selftest` 34/34; legacy
  conformance **50/50** (16 legacy, 34 current; refreshed for `79bc926c…`); Python API 16/16;
  `make linux` ok.
- **Full conformance matrix fresh on `79bc926c…`** (2026-12-31T19:38:30Z–20:58:12Z, 5
  balanced queues, merged 21:01:41Z): **68 experiments / 129 entries / 25 corpora, 0
  failures, 0 probe failures, 31 skipped**, every entry `build_sha256=79bc926c…`,
  **1,909/1,909 edge-case checks** and **66/66 extra checks** pass; all 128 H2f entries have
  byte-identical `comp_bytes` and decoded SHA-256; one new entry `sig-speed2` (signal
  56,055,846 B, 9/9 edges). `docs/conformance/{results.json,leaderboard.md,README.md}` and
  `docs/conformance/legacy_fixtures.{json,md}` refreshed.
- **Red-team fresh on `79bc926c…`** (2026-12-31T19:40:17Z–19:54:09Z, 832.3 s):
  `serious_total=0`; corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream
  22/22, cross_version 47/47 (21 legacy), platform 33/33, audit 39 probes (38 ok / 1 info / 0
  defects); `docs/REDTEAM_WAVE4.md` §13.11 and `experiments/redteam-wave4/results/`
  refreshed.
- **x86-64 Linux runtime verified** on GitHub Actions `ubuntu-latest` run 53027258651
  (2026-12-31, on `4d847616…`): asset sha256 verified, static stripped x86-64 ELF, `selftest`
  34/34, `corpus selftest` OK, legacy conformance 50/50, 9 byte-exact round-trips
  (`signal-scm3`, `fastq`, `fastq-nn`, `vcf`, `bed`, `pod5`, `bam --ref`, `bam2 --ref`,
  `signal-fst2`). `.github/workflows/linux-verify.yml` sha256 pin and release
  `linux-verify-20261230` asset/notes updated (commit `aaa4b8f`).
- **Key sizes re-reproduced on `79bc926c…`:** 16-member ONTC v2 archive **1,588,552,216 B**
  sha256 `41e44ef4…` (174,357 chunks, 212 blocks; create 2182.70 s real / 4159.46 s user /
  39.27 s sys, max RSS 2,078,326,784 B); FST2 plasmid_subset 8M 116,636,621 B, signal_subset
  56,578,012 B, plasmid_556 516,167,464 B, chrom_acc_576 231,325,124 B; BAMZ v6 `bam2 --ref`
  tumor 91,470,017 B / normal 41,563,780 B / demo 30,126,526 B; FQZ10 76,417,107 B /
  155,009,073 B / 270,169,721 B; VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B.
- **Docs refreshed to the final v1.0.0 build** (`c420996` / `79bc926c…` / `4d847616…`, Linux
  run 53027258651): `README.md`, `docs/README.md`, `docs/SPEC.md`, `docs/RESULTS.md`,
  `docs/BENCHMARKS.md`, `docs/PLATFORM.md`, `docs/ARCHITECTURE.md`, `docs/COMPATIBILITY.md`,
  `docs/USAGE.md`, `docs/EXPERIMENTS.md`, `docs/CROSSCOMPILE.md`, `docs/BLOOD.md`,
  `docs/PYTHON_API.md`, `docs/QUICKSTART.md` (walkthrough re-run end-to-end on `79bc926c…`,
  every size/SHA-256 identical), `docs/benchmarks/leaderboard.md`,
  `docs/benchmarks/specialized_baselines.md`, `docs/conformance/*`, `docs/REDTEAM_WAVE4.md`,
  `docs/RELEASE_NOTES_v1.0.0.md`, and this file. Earlier H2f/9A/9B blocks are labelled as
  earlier verified builds.
