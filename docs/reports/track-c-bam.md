# Track C — native BAM/SAM block codec (`CODEC_BAM = 5`, payload magic `BAMZ`)

## Outcome

Native BAM is implemented in Blood and wired into the ONTZ CLI as `--codec bam` (with optional `--ref <fasta>`), auto-detected by `--codec auto`, and supported by `enc` / `dec` / `bench` / `info` on both raw BAM and BGZF `.bam` inputs (file or stdin/stdout).

**Final verified results (same files, final binary `build/ontzip`):**

| Corpus | Uncompressed BAM | BGZF (original) | BGZF `-9` | CRAM v3.1 | CRAM v3.1 `-9` | zstd `-19` | zstd `--ultra -22` | gzip `-9` | **ONTZ BAMZ `--ref`** | **ONTZ BAMZ no-ref** |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `demo_tumor.bam` (chr20.fna) | 382,070,490 | 207,601,904 | 197,811,852 | 110,211,169 | 109,816,467 | 138,378,693 | 135,545,861 | 209,580,210 | **107,038,839** | 114,758,168 |
| `demo_normal.bam` (chr20.fna) | 163,501,549 | 90,012,452 | 85,915,615 | 48,205,626 | 48,047,252 | 62,153,475 | 61,229,060 | 90,261,392 | **47,425,190** | 51,427,738 |
| `demo.bam` (demo.fasta) | 128,498,002 | 69,977,139 | 66,487,515 | 53,936,768 | 53,724,957 | 47,311,341 | 46,580,460 | 71,711,724 | **38,859,980** | 39,407,476 |

Ratios (positive % = ONTZ smaller than baseline; x = baseline / ONTZ):

| Corpus | Mode | bits/base | vs BGZF | vs BGZF `-9` | vs CRAM v3.1 | vs CRAM `-9` | vs zstd `-19` | vs zstd `-22` | vs gzip `-9` |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `demo_tumor.bam` | `--ref` | 3.8144 | **1.9395x** | 1.8480x | **-2.88%** | **-2.53%** | 1.2928x | 1.2663x | 1.9580x |
| `demo_tumor.bam` | no-ref | 4.0895 | 1.8090x | 1.7237x | +4.13% | +4.50% | 1.2058x | 1.1811x | 1.8263x |
| `demo_normal.bam` | `--ref` | 3.9079 | **1.8980x** | 1.8116x | **-1.62%** | **-1.29%** | 1.3106x | 1.2911x | 1.9032x |
| `demo_normal.bam` | no-ref | 4.2378 | 1.7503x | 1.6706x | +6.68% | +7.04% | 1.2086x | 1.1906x | 1.7551x |
| `demo.bam` | `--ref` | 4.3525 | **1.8008x** | 1.7110x | **-27.95%** | **-27.67%** | 1.2175x | 1.1987x | 1.8454x |
| `demo.bam` | no-ref | 4.4138 | 1.7757x | 1.6872x | -26.94% | -26.65% | 1.2006x | 1.1820x | 1.8197x |

- **Beats BGZF on all three corpora** in both modes (1.80–1.94x smaller than the distributed BGZF `.bam`; 1.71–1.85x smaller than BGZF level 9).
- **Beats CRAM v3.1 on all three corpora in `--ref` mode** (-2.88% / -1.62% / -27.95% vs CRAM v3.1; -2.53% / -1.29% / -27.67% vs CRAM v3.1 level 9). `demo.bam` is also beaten without a reference (-26.94%) because its CRAM baseline cannot use chr6/chrM (demo.fasta) and its reads are mostly secondary/supplementary.
- **Beats zstd `-19` / `--ultra -22` / gzip `-9` on the raw BAM stream** by 1.20–1.31x / 1.18–1.29x / 1.82–1.96x.
- **Byte-identical round-trip**: `shasum -a 256` of `gzip -dc <orig>.bam` equals `shasum -a 256` of the decoded raw BAM for all three corpora in both modes; `samtools view --no-PG` SHA-256 of input vs decoded BAM also matches for all three (`--ref` mode).
- **SAM round-trip**: `samtools view --no-PG` SHA-256 equal on all three (tumor `6dfe71de…`, normal `7c707cf8…`, demo `557f9e54…`).
- **Tests**: 13 new tests in `tests/bam_tests.blood`; full suite `blood test` = 170/170 passed; `./build/ontzip selftest` = 9/9.
- **Red team / fuzz**: bam group 97 ok / 32 clean_fail / 2 accepted_invalid (both `reject_or_roundtrip`, lossless round-trip) / **0 traps, 0 crashes, 0 timeouts, 0 silent_corruption, 0 wrong_roundtrip**; `fuzz_bam.py --quick` 2,075 file + 493 payload mutations → 1,950 clean_fail, 618 accepted_same, **0 traps**.

### Speed and memory (final binary, `/usr/bin/time -l`, local device)

| Corpus / mode | Blocks | enc real / user | enc RSS | dec real / user | dec RSS |
|---|---:|---:|---:|---:|---:|
| `demo_tumor` `--ref` | 12 | 4.70 s / 13.34 s | 622 MB | 3.79 s / 11.89 s | 517 MB |
| `demo_tumor` no-ref | 12 | 15.25 s / 51.21 s | 929 MB | 2.22 s / 7.81 s | 459 MB |
| `demo_normal` `--ref` | 5 | 2.64 s / 5.84 s | 544 MB | 2.39 s / 5.52 s | 447 MB |
| `demo_normal` no-ref | 5 | 8.90 s / 22.93 s | 875 MB | 1.41 s / 3.67 s | 375 MB |
| `demo` `--ref` | 4 | 2.27 s / 5.45 s | 1,143 MB | 2.06 s / 4.75 s | 968 MB |
| `demo` no-ref | 4 | 4.01 s / 14.03 s | 784 MB | 0.71 s / 2.50 s | 323 MB |

`demo --ref` RSS includes the 238 MB `demo.fasta` loaded in memory (`chr20.fna` is 65 MB; `demo.fasta` is 238 MB).

`bench --codec bam` (in-memory round-trip, `round_trip: OK (memcmp)` for all six runs):

| Corpus / mode | single-thread enc / dec | 4-thread enc / dec | peak RSS |
|---|---:|---:|---:|
| `demo_tumor` `--ref` | 28.2 / 22.0 MB/s | 69.7 / 63.8 MB/s | 1,235.9 MB |
| `demo_tumor` no-ref | 4.6 / 25.1 MB/s | 22.4 / 129.0 MB/s | 1,337.0 MB |
| `demo_normal` `--ref` | 35.9 / 36.6 MB/s | 88.8 / 92.3 MB/s | 804.2 MB |
| `demo_normal` no-ref | 8.6 / 49.5 MB/s | 20.9 / 122.4 MB/s | 1,069.9 MB |
| `demo` `--ref` | 32.0 / 38.6 MB/s | 100.4 / 137.2 MB/s | 1,101.1 MB |
| `demo` no-ref | 10.0 / 51.5 MB/s | 33.0 / 171.9 MB/s | 967.8 MB |

### Section breakdown (`--ref` containers, compressed bytes per section, from `inspect_ontz.py`)

| Section | `demo_tumor` | `demo_normal` | `demo` |
|---|---:|---:|---:|
| META (0) | 129,914 | 66,238 | 48,771 |
| NAMES (1) | 232,230 | 125,258 | 96,665 |
| CIGAR (2) | 2,623,888 | 1,086,351 | 1,069,811 |
| QUAL (3) | **95,111,793** | **42,240,307** | **31,849,613** |
| SEQ (4) | 2,969,284 | 1,311,814 | 3,097,926 |
| AUX_MM (5) | 1,237,240 | 587,277 | 609,248 |
| AUX_MD (6) | 316,845 | 0 | 0 |
| AUX_ML (7) | 3,341,279 | 1,533,443 | 1,674,834 |
| AUX_REST (8) | 975,577 | 416,489 | 360,132 |
| AUX_STRUCT (9) | 97,528 | 43,624 | 36,967 |
| MISC (10) | 36 | 15 | 12 |
| **Payload total** | 107,035,614 | 47,410,816 | 38,843,979 |
| Container total | 107,038,839 | 47,425,190 | 38,859,980 |

QUAL is 88.9% / 89.1% / 82.0% of the payload; header/ref-map/index/footer overhead is 3,225 / 14,374 / 16,001 bytes. Header block 0: `demo_tumor` header raw 781 → 408 B (zstd), ref hash `10568181622989766160`, ref map mapped=1/1; `demo_normal` header raw 173,677 → 11,227 B, mapped=1/195; `demo` header raw 266,896 → 13,472 B, ref hash `16266888201617611509`, mapped=3/195. `demo_tumor` ref_len 64,444,167 (1 contig); `demo_normal` ref_len 64,444,167 (1 contig); `demo` ref_len 235,266,715 (3 contigs).

### Format summary (`BAMZ` v1)

- **Container**: ONTZ v1 file codec `CODEC_BAM = 5`, block codec 5, block flag `RECORD_ALIGNED` (1), index flag on. Effective block size 32 MiB when `--block-size` is left at the 8 MiB default (explicit `--block-size` honored). Streaming reader (`BamIn`) accepts raw BAM or BGZF `.bam` (multi-member, stdin/stdout), splits at record boundaries, and validates BGZF member CRC/ISIZE and the EOF marker (trailing bytes after the 28-byte EOF marker are rejected).
- **Block payload**: `BAMZ` magic + version 1 + flags (`HAS_HEADER=1`, `HAS_REF=2`, `SEQ_ZSTD=4`) + `raw_len u32` + `payload_raw_len u32` + `n_sections u16` + optional header section (raw/comp/method) + optional ref map (`ref_hash u64`, `nmap u32`, `u16` contig ids) + section table (`id u8, method u8, raw_len u32, comp_len u32, reserved u16`) + section data. Methods: 0 raw, 1 zstd level 19, 2 range coder.
- **Sections**: META(0) per-record fields (ref_id/pos deltas, mapq, flag, l_seq, n_cigar, nref/npos/tlen, name_idx, bin, aux_len); NAMES(1) UUID-deduped read names; CIGAR(2) 4-bit op tree + 8-bit length tree with 32-bit escape; QUAL(3) 7-bit binary tree range coder, context `prev2*128+prev`, adaptive counts limit 4096, escapes for q ≥ 128; SEQ(4) ref mode: range-coded base with literal/mismatch/ins/soft contexts; no-ref: zstd -19 on 4-bit packed sequence; AUX_MM(5) MM tag zstd -19; AUX_MD(6) MD reconstructed from reference + CIGAR with an exception stream; AUX_ML(7) ML tag zstd -19; AUX_REST(8) other aux tags zstd -19; AUX_STRUCT(9) aux token structure; MISC(10).
- **Reference mode** (`--ref <fasta>`): external reference like CRAM `-T`; BAM header contigs are mapped to FASTA contigs by name (`ref_map`), records with unmapped ref_id use literal coding. If no BAM contig matches the FASTA, the encoder falls back to no-ref mode. MD is reconstructed from the reference when it matches the CIGAR/mismatch pattern; exceptions are stored otherwise (e.g. `demo_tumor` has 316,845 B of MD exceptions; `demo_normal`/`demo` have 0).
- **Validation** (clean `CodecError`, no traps): magic/version, section bounds and lengths, zstd exact output length, range decoder overrun flag, decoded base code ≤ 4, aux tag/type/length bounds, header refs (`l_ref >= 0`, `l_name >= 1`), `ref_id >= -1`, `pos >= -1`, `nref/npos >= -1`, NUL-terminated read name, CIGAR/SEQ/QUAL/AUX within record size, BGZF CRC/ISIZE/trailing bytes, truncated payloads.

### Files added / changed (working tree, no commits)

Added:
- `src/ffi/zstd_ffi.c` (21 lines): `ontzip_zstd_bound`, `ontzip_zstd_compress`, `ontzip_zstd_decompress` (libzstd).
- `src/bam/zstd.blood` (53): shareable extern service `ZstdC` + `bound`/`compress_into`/`decompress_into`/`compress_bytes`/`decompress_bytes`.
- `src/bam/bgzf.blood` (128): `u16le`/`u32le`, `is_gzip`, `is_raw_bam`, `member_size`, `inflate_member`, `looks_like_bam`, `decompress_all`.
- `src/bam/ref.blood` (185): `BamRef`, `empty`, `upper_base`, `parse_fasta`, `load_fasta`, `find_contig`, `build_map`.
- `src/bam/rans.blood` (207): LZMA-style 32-bit binary range coder (`RangeEnc`/`RangeDec`), adaptive count model (limit 4096), `recip_table`, `model_prob` (returns P(0) = 4096 − p1), `model_update`, `enc_tree`/`dec_tree`.
- `src/bam/codec.blood` (1,926): `BAMZ` v1 `encode_block`/`decode_block`/`decode_payload`, header/ref parsing, MD reconstruction, bin recompute, UUID name dedupe, all 11 sections.
- `src/bam/stream.blood` (729): `BamIn` streaming raw/BGZF reader, `effective_block_size`, `encode_stream`/`encode_prefixed`, `decode_prefixed`, `split_bam_ranges`, `decode_compare`, `bench`.
- `tests/bam_tests.blood` (736): 13 tests — rans basic/tree/raw bits, BGZF member round-trip (incl. corrupt CRC, truncated, bad magic), ref FASTA parse+map, codec round-trip ref+noref, pad nibble preserved, header-only, no refs/unmapped-only, ref mismatch/missing ref, corrupt payload clean failures (byte-flip fuzz loop + truncated payloads), CLI round-trip ref/noref/auto/BGZF/raw/info/bench, CLI rejects truncated/garbage.
- `experiments/redteam/tools/fuzz_bam.py` (319): BAM/BGZF/container fuzzer (file + payload mutations).

Shared root files (minimal/additive; also contain other tracks' concurrent edits):
- `package.blood`: 3 FFI symbols + `c_sources` entry `src/ffi/zstd_ffi.c`.
- `src/main.blood`: `provide { …, ontzip.bam.zstd.ZstdC }`.
- `src/codec.blood`: `CODEC_BAM = 5`, `FORMAT_BAM = 4`, `codec_from_name("bam")`, `codec_name(5) = "bam"`, `format_name(4) = "bam"`.
- `src/container.blood`: `FileCodec`/`BlockCodec` accept ≤ 5 (or 255), `IndexEntry.decode` codec > 5 rejected.
- `src/io.blood`: BAM routing in `enc`/`dec`/`bench` (incl. `--codec auto` detection via 131,072-byte peek + `looks_like_bam`), `--ref` allowed for `bam`, `peek_is_bam`, usage text; `ZstdC` added to `needs` of shared stream/decode/bench functions (also required by the concurrent FASTQ `--ref` track).
- `tests/container_tests.blood`, `tests/pod5_tests.blood`: `ZstdC` added to provide lists; invalid-codec test value 4 → 6 (4 = POD5, 5 = BAM are now valid).
- `tests/verify_container_tests.blood`: invalid-codec boundary assertions 4 → 6 (lines 217, 220, 256, 327, 408, 536).

### Verification (final build, after last edits)

```
blood check                  -> ok: check
blood lint                   -> 17 findings, all in other tracks' files
                                (src/fastq/cons_*, src/fastq/cm, src/fastq/refcodec, src/signal/scm2.blood);
                                0 in src/bam/*, src/ffi/zstd_ffi.c, tests/bam_tests.blood,
                                experiments/redteam/tools/fuzz_bam.py, or BAM additions to src/io.blood
blood test                   -> ok listed=0 picked=170 executed=170 passed=170 failed=0 skipped=0 refused=0
blood build -o build/ontzip  -> ok: built ontzip.main -> build/ontzip
./build/ontzip selftest      -> selftest: 9/9 passed
```

Final-binary re-verification (after adding `l_ref >= 0` validation and `@derive(Copy)` on 4 structs):

```
demo_tumor  ref size=107038839 want=107038839 match=YES sha_match=YES
demo_normal ref size=47425190  want=47425190  match=YES sha_match=YES
demo        ref size=38859980  want=38859980  match=YES sha_match=YES
demo_tumor  noref size=114758168 want=114758168 match=YES sha_match=YES
demo_normal noref size=51427738  want=51427738  match=YES sha_match=YES
demo        noref size=39407476  want=39407476  match=YES sha_match=YES
```

Red team (`python3 experiments/redteam/tools/run_redteam.py --bin build/ontzip --group bam --out /tmp/ontzip-tools/bam/redteam_bam_results.json`):

```
summary: {"accepted_invalid": 2, "clean_fail": 32, "ok": 97}
[accepted_invalid] bam_bgzf_no_eof.bam :: enc+dec :: accepted and round-tripped losslessly
[accepted_invalid] bam_refid_out_of_range.bam :: enc+dec :: accepted and round-tripped losslessly
```

Both remaining `accepted_invalid` cases are `reject_or_roundtrip` kind and round-trip losslessly (BGZF BAM without EOF marker is accepted by htslib; a record with `ref_id=5` and `n_ref=1` is preserved bit-exactly and `contig_of` bounds-checks). Earlier E1 reported 17/17 BAM edge cases pass for both `--codec bam` and `--codec bam --ref`; after my BGZF trailing-bytes fix I re-ran the red-team bam group myself (above) and `fuzz_bam.py --quick`:

```
total 2075 file + 493 payload mutations, counts={"accepted_same": 618, "clean_fail": 1950}
```

(0 traps / crashes / timeouts / silent corruption / wrong round-trip). E1 was asked to re-run their bam group after the fix; no reply received yet. I did not run E1's `tools/conformance.py` myself (`--list` hung >120 s on my run), so the conformance numbers in this report are the red-team/fuzz results above plus E1's earlier 17/17 edge-case report.

### Failed / rejected experiments

- **Quality context model** (`qblock.c` simulation on `demo_tumor.bam`, 224,492,945 quals, single block): `prev2,prev` limit 4096 = 3.38015 bits/qual (94,852,587 B) — chosen. Rejected: `prev` only 3.42303 (96,055,757 B, +1.20 MB); `p2b,prev` 3.39765 (95,343,630 B, +0.49 MB); `prev2,prev` limit 1024 3.38195 (94,902,937 B, +50 KB); limit 16384 3.38166 (94,894,943 B, +42 KB).
- **Block size vs quality-model warmup**: resetting the adaptive model per block costs bits. `qblock` at 4.7M bases/block (≈8 MiB raw BAM blocks) = 95,646,699 B (+794,112 B vs single block); at 18.7M bases/block (≈32 MiB raw blocks) = 95,123,057 B (+270,470 B). Chose effective 32 MiB default for BAM; explicit `--block-size` still honored.
- **No-ref sequence coding**: zstd -19 on 4-bit packed sequence (2 bits/base) instead of range coding. Gives 114.8 / 51.4 / 39.4 MB — still beats BGZF 1.75–1.81x and zstd -19 raw BAM 1.20–1.21x, but +4.13% / +6.68% vs CRAM on tumor/normal. Ref mode is the CRAM-beating path.
- **zstd -19 on raw BAM stream** (baseline): 138,378,693 / 62,153,475 / 47,311,341 B (246.9 / 117.9 / 96.0 s real, RSS 235 / 234 / 225 MB) — 1.29x / 1.31x / 1.22x larger than our ref mode.
- **zstd `--ultra -22` on raw BAM stream** (verified separately because `zstd -22` without `--ultra` clamps to 19): 135,545,861 / 61,229,060 / 46,580,460 B (358.8 / 173.0 / 106.7 s real, RSS 1.20 / 0.91 / 0.87 GB) — 1.27x / 1.29x / 1.20x larger than our ref mode.
- **Bugs found and fixed during development**: `model_prob` probability convention (returned P(1) instead of P(0)); mismatch tree base offset (`50 + rcode*8` out of the 40-entry array → `rcode*8`); NAMES section double-written `name_idx`; pad nibble preservation test record size; 3-char aux tag `"XC2"` → `"XD"` in test fixture; decoded base code validation (`bcode <= 4`) to prevent `lit_counts` out-of-bounds trap; `ref_map` contig validation; aux/names/raw length guards; encoder rejects `ref_id < -1`, `pos < -1`, `nref < -1`, `npos < -1`; `split_bam_ranges` header-only BAM emits one header block (bench fix); BGZF trailing bytes after EOF marker rejected (an earlier fix with `cpos > 0` + `cbuf.clear()` caused a `bounds_check` trap in `Bytes.consume`; fixed with `cpos = 0` in the EOF branch and verified round-trip + append rejection); `l_ref < 0` rejected in `bam_header_len` (removes red-team `bam_ref_l_ref_neg` accepted_invalid).

## PR

No PR opened and no commits made (maintainer commits). All changes are in the working tree at `~/ontzip`. Shared root files (`package.blood`, `src/main.blood`, `src/codec.blood`, `src/container.blood`, `src/io.blood`, `tests/container_tests.blood`, `tests/pod5_tests.blood`, `tests/verify_container_tests.blood`) also contain other tracks' concurrent edits; my edits there were minimal/additive (codec ids 5/4, `ZstdC` provide/needs, BAM routing, invalid-codec boundary tests 4 → 6 because 4 = POD5 and 5 = BAM are now valid).

## Needs

- **Docs are stale**: `README.md` line 231 and `docs/BENCHMARKS.md` line 124 still say "ONTZ has no BAM support"; `docs/SPEC.md` has no `BAMZ` section. Docs are shared and not in my brief, so left for maintainer/E2. The numbers in this report are the ones to fold in.
- **E1 conformance adapter**: E1's `bam` kind runs `enc --codec bam` without `--ref` (no-ref sizes 114.8 / 51.4 / 39.4 MB); ref-mode numbers need `--ref` passed. E1 was told; no reply yet. My own red-team bam group run after the BGZF fix shows 0 traps.
- Two `accepted_invalid` red-team cases remain (both `reject_or_roundtrip`, lossless round-trip): BGZF BAM without EOF marker; record `ref_id=5` with `n_ref=1`. Neither is a trap.
- Nothing blocking.

## Cost

Local device only; no cloud spend. Baseline runs on local CPU: zstd `--ultra -22` raw BAM verification 358.8 s (tumor), 173.0 s (normal), 106.7 s (demo), RSS 1.20 / 0.91 / 0.87 GB; zstd `-19` raw BAM 246.9 / 117.9 / 96.0 s; BGZF re-encode 3.98 / 2.47 / 1.80 s; gzip -9 23.4 / 8.4 / 5.2 s. Final ONTZ enc/dec times and RSS are in the table above (tumor ref 4.70 s / 3.79 s, 622 / 517 MB; normal ref 2.64 s / 2.39 s, 544 / 447 MB; demo ref 2.27 s / 2.06 s, 1,143 / 968 MB). Workspace `du -sh ~/ontzip` = 3.3 GB (≤ 4.8 GB budget). Analysis tools and baselines are outside the repo in `/tmp/ontzip-tools/bam/` (`final_results.txt`, `final_bench.sh`, `inspect_ontz.py`, `baselines.txt`, `zstd22_verify.txt`, `redteam_bam_results.json`, `qblock.c`, `streams_*/`, CRAM baseline files); `/tmp/final_*.ontz` containers (~398 MB total) remain in `/tmp` for inspection and can be deleted. No decompressed multi-hundred-MB files were written to disk.

## Lesson

- The range coder with count-based adaptive binary models (`prev2*128+prev`, limit 4096) on qualities is the single biggest win: QUAL is 82–89% of the payload at 3.38–3.39 bits/qual vs ~7.4 bits/base for BGZF, and the 32 MiB block size keeps model warmup to +0.27 MB on tumor vs +0.79 MB at 8 MiB.
- Reference mode (range-coded sequence with literal/mismatch/ins/soft contexts + MD reconstruction with exceptions) is what beats CRAM v3.1 on all three corpora; without a reference the codec still beats BGZF by 1.75–1.81x and zstd -19 by 1.20–1.21x, but is +4.1% / +6.7% vs CRAM on tumor/normal.
- `model_prob` convention (P(0) vs P(1)) and tree base offsets are easy to get wrong; unit tests for rans tree/raw bits caught them early.
- BGZF EOF handling: trailing bytes after the 28-byte EOF marker must be rejected; clearing the buffer while `cpos > 0` caused a `bounds_check` trap — keep `cpos = 0` in the EOF branch.
- Red-team `accepted_invalid` for `reject_or_roundtrip` kind is acceptable when round-trip is lossless; tightening header validation (`l_ref >= 0`) is cheap and removes one case.
