# Track R5 — native VCF codec + Parquet mode

Date: 2026-12-27 (final build 01:57 UTC). Repo: `~/ontzip` (working tree, no commits).
Machine: Apple M4 Pro, 12 cores, 24 GB RAM, macOS arm64; Blood 0.0.23; pyarrow 22.0.0;
samtools/htslib 1.25; zstd CLI 1.6.0; bgzip 1.25.

## Outcome

**Both deliverables shipped in root and verified.** Native VCF codec (`--codec vcf`, auto-detect
`.vcf`/`.vcf.gz`) is integrated into the ONTZ CLI/container and beats every baseline on the real
GIAB VCF by 55–72%. Parquet mode ships as (a) generic byte-identical container round-trip and
(b) a Parquet-aware table mode (`tools/parquet_ontz.py` + `src/table/` PQT1 + `ontzip table
enc|dec`) that beats Parquet+zstd L19 on both real tables (FASTQ −11.3%, SAM −12.3% reference-free
and −17.7% with `--ref chr20.fna`, the latter 2.5% smaller than CRAM v3.1 L9). All lossless claims
were verified by SHA-256 / pyarrow `table.equals` + canonical hash.

### VCF codec (native, in root)

- **Files:** `src/vcf/rans.blood` (LZMA-style range coder + adaptive BitModel/TreeModel),
  `src/vcf/codec.blood` (~2,000 lines; VCF1 columnar block codec + VCFR zstd raw fallback),
  `src/vcf/stream.blood` (raw/BGZF/plain-gzip streaming reader, container encode/decode/bench,
  parallel blocks), `tests/vcf_tests.blood` (7 tests incl. long fields).
- **Shared edits (additive):** `src/codec.blood` (`CODEC_VCF=6`, `FORMAT_VCF=5`, name/format
  dispatch), `src/container.blood` (`FileCodec`/`BlockCodec <= 6`, index entry codec > 6 check),
  `src/io.blood` (`enc/dec/bench --codec vcf`, auto-detect via `looks_like_vcf || path_is_vcf`,
  usage, selftest), `tests/verify_container_tests.blood` and `tests/container_tests.blood`
  (invalid-codec boundary 6→7 for the new codec ID).
- **Design:** VCF1 columnar adaptive range coder: CHROM same-bit/dict, POS delta bucket+extra
  bits, ID/QUAL/FILTER dicts, REF/ALT SNP class + pair dict + prefix/suffix + base tree with
  escape, INFO pattern dict + BS position-delta + Regions dict + generic dict, FORMAT pattern
  dict, per-sample GT dict (prev/prev2 context), BK/BD/QQ canonical cents hi/lo tree, BI/BVT/BLT
  derived from REF/ALT/GT with exception dicts, generic dict; header zstd-19; trailing-newline
  flag; 32-bit length fields for long fields; VCFR zstd fallback for irregular input.
- **Corpus:** `corpora/wave2/giab_hg001_happy.vcf.gz` — 102,304,634 B BGZF; decompressed
  1,160,380,574 B; 5,856,769 records; 212 header lines (18,115 B); 22 chroms; 2 samples
  (TRUTH+QUERY); 7 FORMAT fields (GT/QQ/BD/BK/BI/BVT/BLT); INFO BS+Regions; decompressed SHA-256
  `de5edef1693fb800cd87286d5a2b36cabc8eaf3e3a6319be2d01566f08a428db`.

| Metric | Value |
|---|---:|
| ONTZ container (`enc --codec vcf --threads 4`) | **28,733,704 B** (35 blocks, 5,856,769 records, gzip_input=true) |
| bits / variant | **39.248** |
| ratio vs raw VCF / vs BGZF | **40.388×** / **3.560×** |
| vs BGZF original (102,304,634 B) | **−71.9%** |
| vs bgzip -l 9 (90,302,885 B) | **−68.2%** |
| vs gzip -9 (92,187,037 B, 28.74 s) | **−68.8%** |
| vs zstd -19 (66,491,739 B, 495.11 s, 205.8 MB RSS) | **−56.8%** |
| vs zstd --ultra -22 (64,257,056 B, 1252.09 s, 2.24 GiB RSS) | **−55.3%** |
| vs Parquet zstd L3 tuned (99,167,680 B, 9.97 s) | **−71.0%** |
| vs Parquet zstd L19 tuned (66,491,104 B, 243.3 s) | **−56.8%** |
| enc 4T | 2.23 s wall (6.75 s user), 520.3 MB/s wall, 222.4 MB RSS |
| dec 4T | 2.00 s wall (6.53 s user), 580.2 MB/s wall, 153.1 MB RSS |
| enc 1T / dec 1T | 7.05 s (164.6 MB/s, 141.6 MB RSS) / 5.81 s (199.7 MB/s, 39.9 MB RSS) |
| `bench --codec vcf --threads 4` | container 28,733,284 B (34 blocks); 1T enc 176.2 / dec 186.6 MB/s; 4T enc 472.5 / dec 483.5 MB/s; peak RSS 1,231.9 MB; round_trip OK (memcmp) |

Decode to stdout SHA-256 matches `de5edef1…` exactly. Auto-detect on `.vcf.gz` and raw `.vcf`
produces byte-identical containers (verified earlier on GIAB and a 1,000-record subset).

**Long-field bug (found by E1, fixed):** any VCF field ≥ 65,536 B encoded but failed decode
(16-bit raw lengths in `StrModel`/`enc_len_tree`). Fixed with 32-bit lengths for
StrModel/len_tree/n_alts/nparts/nvals and a sentinel pair-key path for single-ALT alleles
≥ 65,535 (normal alleles keep the compact path). Verified 11 long-field cases (INFO value/key,
FILTER, ID, CHROM, sample value, REF, ALT, REF+ALT at 65,536/70,000 B) all round-trip; GIAB size
28,733,704 B (+2,630 B vs pre-fix) and SHA-256 unchanged; added `vcf codec roundtrip long fields`
test.

**Fuzz hardening (found by E1 payload fuzzer, fixed):** 35 repro files had 32 traps + 3 timeouts
(truncated payload reads, POS bucket shift > 64, invalid base symbol indexing `indel_base`,
huge decoded counts). Fixes: VCF1 header requires ≥20 payload bytes; POS bucket ≤64; `dec_bases`
validates symbol ≤4; `RangeDec` carries a byte budget set to `raw_len` (StrModel/dec_bases/dec_bs
check and decrement); n_alts/ref_len/alt_len/nvals/n_cols/n_records bounded by `raw_len`/remaining
output; output-overrun checks inside `dec_record`. All 35 repro files now exit 0/1 cleanly (<2 s);
`fuzz_codec_payloads.py --codec vcf` 1,269 cases → 1,269 clean_fail, 0 traps, 0 timeouts.

**E1 conformance (01:49 build):** PASS — `integrated-cli-vcf-4t` 28,733,103 B (39.248 bits/record,
264.9 MB/s enc, 268.9 MB/s dec, 234.0 MB RSS, edges 19/19 PASS incl. long_info_100k, long_id_70k,
long_sample_70k, BGZF-wrapped/truncated/corrupt); `integrated-cli-table-auto-4t` on
`happy_200k.pqt0` (46,308,825 B, 200,000 rows, 11 cols) → 2,679,370 B (17.28×, 107.175 bits/row,
8.5 MB/s enc, 74.7 MB/s dec, 246.2 MB RSS, edges 11/11 PASS); `--mode columnar` adapter added.

### Parquet mode

**Generic lossless (`ontzip enc --codec auto file.parquet` / `ontzip dec`)** — byte-identical
round-trip (SHA-256 match) on all four Parquet files. ONTZ uses STORE blocks (no generic entropy
codec in the container), so this is a lossless container wrapper, not a generic compressor:
overhead +816…+1,264 B; `zstd -19` on the `.parquet` file is 0.02–0.34% smaller.

| Parquet file | Input B | ONTZ container B | Δ | zstd -19 on .parquet B | SHA-256 |
|---|---:|---:|---:|---:|---|
| fq_zstd3.parquet | 108,640,898 | 108,641,778 | +880 | 108,268,732 | match |
| fq_zstd19_rg1.parquet | 94,730,381 | 94,731,197 | +816 | 94,645,276 | match |
| bam_zstd3.parquet | 156,851,031 | 156,852,295 | +1,264 | 156,492,672 | match |
| bam_zstd19_rg1.parquet | 130,075,837 | 130,076,909 | +1,072 | 130,048,006 | match |

**Table mode (`tools/parquet_ontz.py table-enc|dec|verify` + `ontzip table enc|dec`)** — pyarrow
reads schema/columns; schema-aware routing:
- **FASTQ-shaped tables** (name, seq, qual) → ONTZ FQZ4 single-block (reconstructed FASTQ text
  matches original SHA-256 `417e1b94…`).
- **SAM-shaped tables** (12 SAM columns) → ONTZ native BAM codec (BAMZ) via SAM→BAM pipe
  (`samtools view -b`; optional `--ref`), or `--mode columnar` for PQT1.
- **Arbitrary tables** → PQT1 columnar codec in Blood: per-column method selection among RAW,
  ZSTD-19, STR_DICT (dictionary + adaptive tree), STR_ORDER1 (order-1 byte model), INT_DELTA
  (zigzag delta + bucket/extra bits range coder), INT_DICT, QUAL (order-2 adaptive tree range
  coder, escape ≥127), SEQ (4-bit DNA pack + zstd-19), BOOL (bitpack + zstd-19). PQTZ archive
  stores schema + header CRC32C + per-column method/raw_len/comp_len/CRC32C + meta CRC32C
  (header/meta CRCs added after E1 table fuzz found header-only silent corruptions); Python
  wrapper adds pyarrow schema IPC for exact schema restoration.
- **Verification:** every table run checked `schema.equals`, `table.equals`, and canonical SHA-256
  over schema IPC + Arrow buffers; all matched.
- **Table fuzz hardening (found by E1, fixed):** E1's `fuzz_table.py` on the 01:55 build found
  94 traps (`shift_out_of_bounds` in `dec_len`), 44 timeouts, 134 silent corruptions (header-only
  byte flips decoded rc=0 with changed schema metadata), 1372 clean_fail, 14 accepted_same.
  Fixes in `src/table/codec.blood`: `MAX_TABLE_RAW` 1 GiB / `MAX_TABLE_ROWS` 100M caps; `dec_len`
  and `dec_int_delta` bucket ≤64; output-budget and type/length validation in `dec_str_dict`,
  `dec_str_order1`, `dec_qual`, `dec_seq`, `dec_int_dict`, `dec_bool`, `decode_column` (method/type
  compatibility); PQTZ header CRC32C and per-column/mode-1 meta CRC32C. Re-run on rebuilt binary:
  `fuzz_table.py` 2,324 mutations → 2,302 clean_fail, 22 accepted_same, **0 traps, 0 timeouts,
  0 silent corruption**; all 272 old-format repro files rc=1 clean_fail; 359 mutations of a real
  FASTQ-mode archive all clean_fail; `blood check` ok, `blood test` 177/177, selftest 10/10,
  lint 0 findings in my files.

**FASTQ table — `corpora/gm24631_271.fastq.gz`** (3,886 rows, 123,012,560 bases, raw FASTQ
246,637,171 B, SHA-256 `417e1b94…`):

| Encoding | Bytes | bits/base | vs Parquet L19 | Encode | Decode | Notes |
|---|---:|---:|---:|---:|---:|---|
| Parquet zstd L1 (E2 default) | 114,635,137 | 7.4552 | +21.0% | 0.41–0.47 s | — | pyarrow default level is 1 |
| Parquet zstd L3 tuned (rg256) | 108,640,898 | 7.064 | +14.7% | 1.68 s | — | R4 script |
| Parquet zstd L19 tuned (rg256) | 95,928,032 | 6.238 | +1.3% | 150.3 s | — | R4 script |
| Parquet zstd L19 default (rg1) | 94,730,381 | 6.1607 | — | 200.5 s | — | strongest Parquet baseline |
| **ONTZ table auto (FQZ4 single-block)** | **84,034,202** | **5.465** | **−11.3%** | 27.5 s | 9.0 s | core 84,033,974 B; canonical hash match |
| ONTZ table columnar (PQT1) | 85,824,761 | 5.581 | −9.4% | 67.4 s | 7.8 s | name ZSTD 110,411 + seq SEQ 28,544,821 + qual QUAL 57,169,200 |

Note: current working-tree FQZ4 (Track B v2) gives 84,033,974 B single-block; Wave 1 FQZ4 v1 was
81,940,062 B (−13.5% vs Parquet L19). Table mode picks up whatever FQZ4 version is in the tree.

**SAM table — `corpora/wave2/demo_tumor.bam`** (14,990 rows, 224,493,646 bases, SAM 502,302,551 B,
BAM 207,601,904 B):

| Encoding | Bytes | bits/base | vs Parquet L19 | Encode | Decode | Notes |
|---|---:|---:|---:|---:|---:|---|
| Parquet zstd L1 (E2 default) | 176,376,081 | 6.2853 | +35.6% | 2.29 s | — | pyarrow default level is 1 |
| Parquet zstd L3 tuned (rg2048) | 156,851,031 | 5.5895 | +20.6% | 3.89 s | — | R4 script |
| Parquet zstd L19 tuned (rg2048) | 130,076,336 | 4.6354 | +0.0% | 184.2 s | — | R4 script |
| Parquet zstd L19 default (rg1) | 130,075,837 | 4.6354 | — | 298.4 s | — | strongest Parquet baseline |
| CRAM v3.1 L9 (`chr20.fna`) | 109,816,467 | 3.913 | −15.6% | — | — | reference-assisted |
| **ONTZ table auto (BAM codec, no ref)** | **114,758,573** | **4.090** | **−11.8%** | 47.4 s | 8.9 s | core 114,757,913 B; canonical hash match |
| **ONTZ table auto (BAM codec, `--ref chr20.fna`)** | **107,039,243** | **3.815** | **−17.7%** | 9.0 s | 5.9 s | **−2.5% vs CRAM v3.1 L9**; canonical hash match |
| **ONTZ table columnar (PQT1, no ref)** | **114,114,912** | **4.067** | **−12.3%** | 112.9 s | 18.6 s | best reference-free; canonical hash match |
| original BAM | 207,601,904 | 7.398 | +59.6% | — | — | — |

PQT1 SAM per-column breakdown (core 114,114,252 B): qual QUAL 94,924,512 B (3.382 b/base),
aux ZSTD 9,749,451 B, seq ZSTD 7,199,940 B (0.257 b/base; zstd-19 on raw text exploits
coordinate-sorted overlap), cigar QUAL 1,957,132 B, qname ZSTD 261,322 B, pos INT_DELTA 17,762 B,
flag INT_DICT 2,817 B, mapq INT_DELTA 856 B, rname STR_DICT 39 B, rnext ZSTD 25 B, pnext/tlen
INT_DELTA 20 B each. Quality is 83% of the archive.

### Format comparison (same data)

| Format | What it stores | Lossless? | Size on same data | Notes |
|---|---|---|---:|---|
| VCF BGZF (GIAB happy) | variant sites only (text, BGZF blocks) | lossy vs raw reads; lossless over VCF text | 102,304,634 B | original corpus |
| VCF gzip -9 / bgzip -l 9 | same | same | 92,187,037 / 90,302,885 B | generic compressors |
| VCF zstd -19 / -22 | same | same | 66,491,739 / 64,257,056 B | 495 s / 1252 s |
| VCF Parquet zstd L3 / L19 | same as columns | same | 99,167,680 / 66,491,104 B | pyarrow tuned |
| **ONTZ VCF (`--codec vcf`)** | same VCF text, columnar adaptive range coder | **lossless over VCF text** | **28,733,704 B** | 39.248 bits/variant; 2.23 s enc / 2.00 s dec 4T |
| Parquet zstd L1/L3/L19 (FASTQ table) | name, seq, qual columns | yes over table | 114.64 / 108.64 / 94.73 MB | generic columnar |
| **ONTZ table FASTQ (FQZ4)** | name/seq/qual via FQZ4 | yes over table | **84.03 MB** | −11.3% vs Parquet L19 (v1: 81.94 MB, −13.5%) |
| ONTZ table FASTQ (PQT1) | per-column codecs | yes over table | 85.82 MB | −9.4% vs Parquet L19 |
| Parquet zstd L1/L3/L19 (SAM table) | 12 SAM columns | yes over table | 176.38 / 156.85 / 130.08 MB | generic columnar |
| CRAM v3.1 L9 | reference-relative alignments | yes (SAM-level) | 109.82 MB | needs chr20.fna |
| **ONTZ table SAM (PQT1, no ref)** | 12 SAM columns, per-column codecs | yes over table | **114.11 MB** | −12.3% vs Parquet L19 |
| **ONTZ table SAM (BAM codec, no ref)** | SAM→BAM→BAMZ | yes over table | 114.76 MB | −11.8% vs Parquet L19 |
| **ONTZ table SAM (BAM codec, `--ref`)** | SAM→BAM→BAMZ + chr20.fna | yes over table | **107.04 MB** | −17.7% vs Parquet L19; −2.5% vs CRAM |
| ONTZ generic container on .parquet | raw Parquet bytes (STORE) | yes byte-identical | +816…+1,264 B vs input | zstd -19 on .parquet is 0.02–0.34% smaller |

### Gates and files

- `blood check` ok; `blood test` **177/177**; `blood build -o build/ontzip` ok;
  `./build/ontzip selftest` **10/10**; `blood lint` **0 findings in my files** (12 pre-existing
  findings in `src/fastq/cons_*`, another thread's files).
- New: `src/vcf/rans.blood`, `src/vcf/codec.blood`, `src/vcf/stream.blood`,
  `tests/vcf_tests.blood`, `src/table/codec.blood`, `src/table/stream.blood`,
  `tools/parquet_ontz.py`.
- Modified shared: `src/codec.blood`, `src/container.blood`, `src/io.blood`,
  `tests/verify_container_tests.blood`, `tests/container_tests.blood`.
- Handoff: `docs/reports/`
  (`results.json`, `tools/parquet_ontz.py`, `README.md`).

### Key commands

```bash
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
blood check && blood test && blood build -o build/ontzip && ./build/ontzip selftest

# VCF
./build/ontzip enc --codec vcf --threads 4 corpora/wave2/giab_hg001_happy.vcf.gz out.ontz
./build/ontzip dec --threads 4 out.ontz - | shasum -a 256
./build/ontzip bench --codec vcf --threads 4 corpora/wave2/giab_hg001_happy.vcf.gz

# Parquet generic lossless
./build/ontzip enc --codec auto file.parquet file.parquet.ontz
./build/ontzip dec file.parquet.ontz file.parquet.back

# Parquet table mode
~/.local/ontzip-venv/bin/python tools/parquet_ontz.py table-enc in.parquet out.pqtz --mode auto
~/.local/ontzip-venv/bin/python tools/parquet_ontz.py table-dec out.pqtz out.parquet
~/.local/ontzip-venv/bin/python tools/parquet_ontz.py verify in.parquet out.parquet
# SAM with reference:
~/.local/ontzip-venv/bin/python tools/parquet_ontz.py table-enc in.parquet out.pqtz --ref corpora/wave2/chr20.fna
~/.local/ontzip-venv/bin/python tools/parquet_ontz.py table-dec out.pqtz out.parquet --ref corpora/wave2/chr20.fna
```

## PR

None. Per the brief, changes are left uncommitted in `~/ontzip` working tree; no
commit, push, or PR was created.

## Needs

Nothing blocking. Optional follow-ups for the maintainer:
- **Track B FQZ4 v2 vs v1:** current working-tree FQZ4 v2 gives 84,033,974 B on `gm24631_271`
  vs Wave 1 FQZ4 v1 81,940,062 B. If v1 is restored/selectable, FASTQ table mode becomes
  81.94 MB (−13.5% vs Parquet L19) instead of 84.03 MB (−11.3%). Coordinate with Track B before
  freezing FQZ4.
- **E1 re-run:** VCF payload fuzz + conformance on the 01:57 build (fixes verified locally:
  35/35 repro files clean, 1,269/1,269 payload fuzz clean_fail; GIAB 28,733,704 B, SHA-256 match).
  Table fuzz + table conformance on the post-hardening build (PQTZ now has header/meta CRCs;
  local re-run: 2,324 mutations → 2,302 clean_fail, 22 accepted_same, 0 traps/timeouts/silent
  corruption; 272 old repro files clean_fail; 359 real FASTQ-mode mutations clean_fail).
- **Root lint:** 12 pre-existing findings remain in `src/fastq/cons_*` (other thread); my files
  have 0.
- **SAM table default:** `auto` currently routes SAM tables through samtools→BAM codec (114.76 MB
  no-ref, 107.04 MB with ref, 47 s/9 s encode). PQT1 columnar is pure ONTZ+pyarrow and slightly
  smaller reference-free (114.11 MB) but slower (113 s encode); switch `auto` to columnar if a
  samtools-free default is preferred.
- **Parallelism:** PQT1 columnar encode is single-threaded (112 s SAM, 67 s FASTQ); per-column
  parallelism is an easy future speedup.

## Cost

Wall-clock ~2 h on the shared device; scratch `~/.ontzip-work/r5` ~4.0 GB (outside repo; repo
`du -sh` 3.4 GB, under the 4.8 GB cap). Dominant costs: zstd --ultra -22 baseline 1,252 s;
Parquet zstd L19 writes 200 s (FASTQ rg1), 298 s (BAM rg1), 243 s (GIAB VCF); PQT1 columnar
encodes 113 s (SAM) / 67 s (FASTQ); VCF codec itself 2.23 s enc / 2.00 s dec 4T. Token usage is
not exposed to this thread.

## Lesson

- **VCF columnar + adaptive range coding is the right level for variant text:** 28.73 MB =
  39.25 bits/variant, −71.9% vs BGZF, −56.8% vs zstd -19, −55.3% vs zstd -22, while encoding in
  2.23 s (vs 495 s / 1,252 s for zstd). Derived sample fields (BI/BVT/BLT from REF/ALT/GT, BS
  delta from POS, QQ canonical cents, GT/BK/BD context dicts) are where the bytes disappear.
- **Parquet is a container, not a genomic codec:** generic ONTZ container on `.parquet` is just a
  byte-identical STORE wrapper (zstd -19 on the `.parquet` is 0.02–0.34% smaller). The win comes
  from table-aware column codecs: FQZ4 for FASTQ (−11.3% vs Parquet L19 current v2; −13.5% with
  v1), PQT1 columnar for SAM (−12.3% no ref), BAM codec with reference (−17.7%, −2.5% vs CRAM).
- **Quality dominates genomic tables:** qual is 94.92 MB of the 114.11 MB SAM PQT1 archive (83%)
  and 57.17 MB of the 85.82 MB FASTQ PQT1 archive (67%); seq is 0.257 b/base on coordinate-sorted
  BAM (zstd-19 on raw text exploits overlap) vs 1.856 b/base on unaligned FASTQ (4-bit pack +
  zstd-19). Any future win must come from quality modeling.
- **pyarrow's default zstd level is 1, not 3** (confirmed: tuned L3 108.64/156.85 MB vs E2 default
  L1 114.64/176.38 MB); always pass explicit levels in baselines.
- **Length fields and fuzz bounds matter:** 16-bit raw length fields silently broke any VCF field
  ≥ 65,536 B; adding 32-bit lengths + sentinel long-allele path fixed it. Corrupted payloads need
  explicit bounds on decoded counts/lengths and a byte budget in the range decoder — 35 repro
  files went from 32 traps + 3 timeouts to 0.
- **Canonical table verification:** pyarrow `table.equals` alone is not enough for schema/type
  fidelity; storing the original schema IPC and hashing schema + Arrow buffers caught type
  restoration issues and proved exact equality on all six table runs.
