# FASTQ A: columnar decomposition + context rANS

## Outcome

Delivered a complete lossless columnar FASTQ codec in `experiments/fq-columnar/` (Blood package `fq-columnar`, entry `fq.columnar.main`, CLI `bench/fq-columnar`). All full-corpus round-trips are byte-exact on `corpora/gm24631_271.fastq.gz` (raw 246,637,171 B; 3,886 records; 123,012,560 bases; SHA-256 `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74`).

**Default mode (seq order-8 rANS, qual order-1 rANS): 86,179,820 B = 2.862x = 5.6046 bits/base = 0.7006 B/base**, 12.8% below zstd -19 (98,851,859 B), 22.8% below gzip -9 (111,431,629 B), 0.3 MB above the ~85.9–86.0 MB floor. Encode 156–168 MB/s, decode 374–389 MB/s (codec-only, full corpus), peak RSS 800 MB in-memory bench (548 MB child RSS in conformance). Conformance runner: **PASS, 12/12 edge cases, leaderboard rank 1**.

### Format FQZ1

48-byte fixed header: magic `FQZ1` (0..4), mode (4: 0 = whole-block raw fallback, 1 = columnar), raw_len u64 (8), n_records u32 (16), total bases u64 (20), hdr_len u32 (28), seq_len u32 (32), qual_len u32 (36); then header, sequence, quality sections.

- **Header section** (`src/headers.blood`): template parse `@<uuid> runid=<40hex> sampleid=<token> read=<int> ch=<int> start_time=<YYYY-MM-DDTHH:MM:SSZ>` with per-record raw fallback bitmap; plus-line `+` template with raw fallback; bit-packed columns (len/read/ch/time min + bitwidth); runid (20 B) and sampleid dictionaries; UUID 16 B raw. 90,915 B on corpus.
- **Sequence section** (`src/seq.blood`): mode 0 = order-k rANS (default k=8, 4 chunks by record ranges, 8-bit quantized 4-freq table 4^k*4 B expanded to 12-bit sum 4096, 4-way lockstep decode, branchless renorm with power-of-two padded section copy, reciprocal-multiply encode with backward revbuf); mode 1 = 2-bit packed; mode 3 = raw. 28,136,167 B on corpus (1.830 bits/base).
- **Quality section** (`src/qual.blood`): mode 0 = order-1 rANS (94-symbol alphabet q=c-33, 95 contexts incl. sentinel 94, 12-bit precision, table 95*94*2 B, decode table 128*4096 u32 = 2 MB, 4 chunks, branchless first renorm + branch for rare second renorm, reciprocal encode); mode 2 = raw. 57,952,690 B on corpus (3.769 bits/qual).
- Strict mode requires 4-line records, trailing `\n`, `@` header, `+` plus, equal seq/qual lengths, ACGT seq, qual 33..126; otherwise whole-block raw fallback (mode 0). Per-record raw fallback for non-template headers/plus lines.

### Full-corpus results (default and variants)

Command: `gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-columnar/bench/fq-columnar bench - [--seq-k K | --seq-mode M | --qual-mode M]`

| variant | comp bytes | bits/base | enc MB/s | dec MB/s | peak RSS | exact |
|---|---:|---:|---:|---:|---:|---|
| **default: seq rANS k=8, qual rANS** | **86,179,820** | **5.604** | 156.6–167.5 | 373.5–389.0 | 800 MB | 1 |
| seq rANS k=7 | 86,535,200 | 5.627 | 163.9 | 418.4 | 798 MB | 1 |
| seq rANS k=6 | 86,919,003 | 5.652 | 157.0 | 467.3 | 798 MB | 1 |
| seq rANS k=5 | 87,237,407 | 5.673 | 151.5 | 451.0 | 798 MB | 1 |
| seq rANS k=4 | 87,425,331 | 5.685 | 168.2 | 461.6 | 798 MB | 1 |
| seq pack2 (mode 1) | 88,796,798 | 5.774 | 271.9 | 536.9 | 847 MB | 1 |
| seq raw (mode 3) | 181,056,218 | 11.774 | 256.4 | 633.3 | 1,127 MB | 1 |
| qual raw (mode 2) | 151,239,695 | 9.835 | 238.2 | 570.3 | 1,042 MB | 1 |

Default breakdown: hdr 90,915 + seq 28,136,167 + qual 57,952,690 + 48 B header = 86,179,820 B. Decode phase breakdown (`parts`): hdr 13.2 ms, seq 317.6 ms (776.5 MB/s raw-equiv), qual 311.7 ms (791.3 MB/s raw-equiv).

### Conformance (`tools/conformance.sh --experiment fq-columnar`)

- 86,179,820 B, ratio 2.86x, 5.605 bits/base, enc 166.6 MB/s (internal; 155.5 wall), dec 377.4 MB/s (internal; 329.3 wall), peak RSS 548.0 MB, SHA-256 raw == decoded, edges 12/12 PASS.
- Edge cases passed: empty_input, one_record, one_base, n_bases, lowercase_bases, crlf, missing_trailing_newline, plus_line_with_id, qual_starts_with_at_plus, header_with_description, multi_record, very_long_read_1m.
- Fixed during conformance: header min/max underflow when no record matches the template (`src/headers.blood`: reset read/ch/time min/max to 0 when no parsed record), and `std.Malformed` removed from `main` fails row.

### Commands

```sh
cd ~/ontzip/experiments/fq-columnar
export PATH="$HOME/.blood/bin:$PATH"
blood check && blood lint && blood test && blood build fq.columnar.main -o bench/fq-columnar
cd ~/ontzip
# full-corpus bench (in-memory, streams gz via stdin)
gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-columnar/bench/fq-columnar bench -
# variants
gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-columnar/bench/fq-columnar bench - --seq-k 6
# phase breakdown
gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-columnar/bench/fq-columnar parts -
# SHA-256 pipe round-trip
gzip -dc corpora/gm24631_271.fastq.gz | shasum -a 256
gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-columnar/bench/fq-columnar enc - 2>/dev/null | experiments/fq-columnar/bench/fq-columnar dec - 2>/dev/null | shasum -a 256
# conformance
tools/conformance.sh --experiment fq-columnar
```

### Files

- `experiments/fq-columnar/package.blood` — package `fq-columnar`, entry `fq.columnar.main`.
- `experiments/fq-columnar/src/util.blood` — constants, LE read/write, varint, bit packing, hex/dec/ISO helpers.
- `experiments/fq-columnar/src/headers.blood` — header template parse/encode/decode, bit-packed columns, dictionaries.
- `experiments/fq-columnar/src/seq.blood` — order-k rANS encode/decode, pack2, raw, table quantization/expansion.
- `experiments/fq-columnar/src/qual.blood` — order-1 rANS encode/decode, raw, 12-bit quantizer.
- `experiments/fq-columnar/src/codec.blood` — `encode_into_opts`, `encode_into`, `decode_into`, section dispatch, raw fallback.
- `experiments/fq-columnar/src/main.blood` — CLI `bench|enc|dec|info|parts`; `enc`/`dec` emit `ontz-bench encode_ns=` / `decode_ns=` on stderr.
- `experiments/fq-columnar/tests/codec_tests.blood` (12 tests: round-trip small/modes k=4..8/pack2/raw/raw-header/plus fallback/non-ACGT fallback/no-trailing-newline/empty/corrupt fails cleanly), `tests/probe_tests.blood` (header parse, ISO, varint).
- `experiments/fq-columnar/bench/fq-columnar` — built binary.
- `experiments/fq-columnar/blood-lint.json` — allows `unwired_export`, `unused_fails`, `large_copy_struct` (public API contract + test helpers).
- `experiments/fq-columnar/tools/` — `analyze.py`, `analyze2.py`, `analyze_qual.py`, `analyze_bidir.py`, `seq_explore.c`, `seq_static.c` and outputs `seq_out.txt`, `bidir_out.txt`.

### Integration signatures (namespace `fq.columnar`)

```blood
pub fn encode_into(raw: [u8], mut out: std.bytes.Bytes) fails { CodecError }
pub fn decode_into(comp: [u8], raw_len: u64, mut out: std.bytes.Bytes) fails { CodecError }
pub fn encode_into_opts(raw: [u8], opts: EncodeOptions, mut out: std.bytes.Bytes) fails { CodecError }
pub fn default_options() -> EncodeOptions   // EncodeOptions { seq_mode: 0, seq_k: 8, qual_mode: 0 }
```

`EncodeOptions`: `seq_mode` 0 = rANS, 1 = pack2, 3 = raw; `seq_k` 4..8 (default 8); `qual_mode` 0 = rANS, 2 = raw. `decode_into` auto-detects modes from the section headers. `CodecError { kind: u8 }` kinds: 1 truncated, 2 magic, 3 mode, 4 bad table, 5 bad stream, 6 bad header, 7 bad len.

### Analysis and rejected experiments

- Sequence adaptive KT code lengths: k=6 28.86 MB, k=7 28.45, k=8 27.98, k=9 27.56, k=10 27.36; static order-8 8-bit table total 28,136,114 B (data 27,873,970 + table 262,144) best static. Match model k=12 + ctx8 KT 27.14 MB (coverage 8.5%, acc 82.7%) — smaller but slower/complex, not implemented.
- Quality adaptive KT: order-1 57,818,764 B (3.76019 bits/qual), order-2 57,181,285 B (3.71873), order-2 bucket8 57,533,782, order-2 bucket16 57,379,948, prev1+hp4 57,523,586, prev1+prev2+hp4 56,994,066 (table 5.6 MB), prev1+next1 48,419,523 (not achievable as total rate; chain rule; 2-phase parity E|prevE 33.30 MB + O|el,er 24.26 MB = 57.56 MB, worse than order-2). Static order-1 12-bit quality data 57,934,957 + table 17,860 = 57,952,817 B. Chose static order-1 for speed; order-2 adaptive only ~0.3–0.6 MB better and much slower.
- Homopolymer RLE entropy ~1.928 bits/base (worse than order-8); max run 309 — RLE mode not implemented.
- Quality min-freq-16 clamp (to allow single renorm): +9.3 MB (67.25 MB vs 57.93 MB) — rejected; kept 2 renorm checks with branch for the rare second one.
- Seq decode with extra `fd` (freq+cum per ctx,sym) table: slower (383 ms vs 311 ms) due to dependent load — reverted.
- Seq decode k=8 vs k=6: k=8 table 512 KB misses L1 (seq 318 ms); k=6 table 32 KB fits L1 (seq ~207 ms, total dec 467 MB/s) at +0.74 MB size. Default stays k=8 (best size); `--seq-k 6` is the speed option.
- Quality decode table 95 contexts (1.56 MB) vs 128 contexts (2 MB): 95-context version added a bounds check (`c < 95`) and was slower (380–390 ms vs 354 ms) — reverted to 128 contexts with `c & 127` (no check).
- 8-way chunk interleave not attempted (register pressure: 4-way already spills; 5 live values per chain).

## Production integration (src/fastq/, namespace ontzip.fastq.*)

Copied the codec into the production tree as `src/fastq/{util,headers,seq,qual,codec}.blood` (namespaces `ontzip.fastq.util`, `.headers`, `.seq`, `.qual`, `.codec`); `src/fastq/codec.blood` exposes `pub fn encode_into(raw: [u8], mut out: std.bytes.Bytes) fails { ontzip.codec.CodecError }` and `pub fn decode_into(comp: [u8], raw_len: u64, mut out: std.bytes.Bytes) fails { ontzip.codec.CodecError }`. `make sync-codecs` sets `HAS_FASTQ=true` in `src/codec_glue.blood`. `experiments/fq-columnar/` is kept intact as the ledger.

Production changes vs the experiment codec:
- **Auto-k per block**: `default_options()` uses `seq_k = 0` (auto); `choose_k(total_bases)` picks k=4 (<2M bases), 5 (<3.3M), 6 (<14M), 7 (<44M), 8 (else). 8 MiB blocks (~4.2M bases) pick k=6 (16 KB table) instead of k=8 (262 KB table), saving ~6.4 MB over 30 blocks; the single-block full-corpus bench still picks k=8 (86,179,820 B).
- **Direct-to-out section streams**: `encode_seq_rans`/`encode_qual_rans` append chunk streams directly into `out` and patch `clens` in place (no `streams` buffer, no section copies); `encode_into_opts` writes the 48-byte header + sections into `out` directly. Cuts enc peak RSS from 69 MB to 54 MB at 2–4 threads.
- **Hardened decode** (red-team traps fixed): `unpack_bits` rejects `bw > 64` and bounds `n`/`at` before shifting/indexing; `decode_header_section` validates `n` (0 < n <= sec.len()/16 and n <= raw_len/4), `rcnt > 0`, `scnt > 0`, varint lengths (`l <= 0xFFFFFFFF` and `l <= sec.len() - at`), `len_min <= raw_len`, `len_vals[r] <= raw_len - len_min`, `sid_idx[r] < sid_len.len()`, checked `read_min + read_vals[r]` / `ch_min + ch_vals[r]`, `time_min + time_vals[r] <= 253_402_300_799` (year 9999, keeps `put_iso` in range), and checked total accumulation (`hl/sl/pl < raw_len - total`) so all offsets stay within `raw_len`. `encode_into_opts` fails `.TooLarge` for `raw.len() > 0xFFFFFFFF`. `HdrParsed` is no longer `@derive(Copy)` (72 B > 64 B lint limit).
- **Tests**: added `tests/fastq_tests.blood` (10 tests: template round-trip, raw fallback incl. N/lowercase/CRLF/no-newline/empty, non-template headers with ACGT seq (rcnt=0/scnt=0 columnar path), single-base and 200k-base read, truncations at every length, corrupted header fields, corrupted section headers, sampled single-byte flips, container integration). Root `blood test`: 115/115 pass.
- **Regression fix (raw-fallback headers)**: `decode_header_section` allows `rcnt == 0` and `scnt == 0` (all-raw-header blocks write empty dictionaries); template records still require `sid_idx[r] < sid_len.len()` and `runid_idx[r] < rcnt`, so corrupted template flags fail cleanly. All 15 valid FASTQ cases in `experiments/redteam/build/cases/fastq/` round-trip byte-exact (fq_empty, fq_1record, fq_no_final_newline, fq_crlf, fq_lowercase, fq_iupac, fq_qual_range, fq_plus_desc, fq_zero_len_seq, fq_at_plus_in_qual, fq_long_header, fq_long_seq, fq_1m_seq, fq_many_records, fq_utf8_header); the 8 malformed cases are rejected by the container BlockReader (`src/io.blood:625` "truncated FASTQ record") before the codec. `attack_fastq.py` -> 555/555 clean_fail.

### Integrated results (production `build/ontzip`, 8 MiB record-aligned blocks, 30 blocks)

- `gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip enc --codec fastq --threads 4 | wc -c` -> **87,700,166 B** = 2.812x = 5.703 bits/base (single-block 86,179,820 B + 1.52 MB: 30 blocks' tables ~1.12 MB [seq 0.49 + qual 0.54 + hdr 0.09] + ~0.40 MB per-block model estimation).
- `gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip enc --codec fastq --threads 4 | ./build/ontzip dec --threads 4 | shasum -a 256` -> `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74` == raw SHA-256.
- `./build/ontzip bench --codec fastq --threads 4` (streamed stdin): container_bytes 87,700,166, ratio 2.812x, single_thread enc 150.1 MB/s / dec 332.7 MB/s, multi_thread (4) enc 523.3 MB/s / dec 1078.8 MB/s, round_trip OK (CRC32C + XXH64 + memcmp).
- Streaming RSS (`/usr/bin/time -l`, isolated process): enc 1T 27.6 MB / 2T 55.3 MB / 4T 54.9 MB; dec 1T 22.6 MB / 2T 40.9 MB / 4T 58.7 MB; full `gzip -dc | enc 4T | dec 4T` pipeline 58.7 MB — all < 64 MB. Wall times: enc 1T 1.99 s (124 MB/s), 2T 1.20 s (206 MB/s), 4T 1.21 s (204 MB/s); dec 1T 0.72 s (342 MB/s), 2T 0.39 s (632 MB/s), 4T 0.36 s (685 MB/s).
- Block-size tradeoff (8 MiB default vs larger): 16 MiB -> 87,277,203 B (-423 KB) but enc RSS 100.2 MB (over 64 MB; container sets inflight=1 above 8 MiB); 32 MiB -> 86,969,362 B (-731 KB) but enc RSS 129.9 MB, dec RSS 63.0 MB. 8 MiB is the right default for the <64 MB target; further table reduction needs shared tables across blocks (container-level, two-pass) or larger blocks.
- Hardening verification: reconstructed the 5 red-team repro cases (172/180/46021/46021/46021 B) -> all exit 1 with `CodecError.BadHeader { reason: fastq header }`, no trap; `experiments/redteam/tools/attack_fastq.py --bin ./build/ontzip` -> 555/555 cases `clean_fail` (0 traps/crashes/timeouts).
- Finish gate: `make sync-codecs`; `blood check` ok; `blood lint` 0 findings; `blood test` 85/85; `blood build -o build/ontzip` ok.

## PR

None. No commits made (per crew rules); all changes are in the working tree under `experiments/fq-columnar/`.

## Needs

1. **maintainer/spine: integrated baseline is live** at `src/fastq/` (87,700,166 B, 30 blocks, SHA-256 match, 85/85 tests, lint 0, RSS < 64 MB at 1/2/4 threads). If FASTQ B/C/D beats it, swap `src/fastq/codec.blood` and rerun `make sync-codecs`.
2. **Auto-detect caveat (spine-owned `src/io.blood`)**: `enc` without `--codec fastq` falls back to DELTA (221,202,753 B) because `looks_like_fastq` needs 4 newlines within `PEEK_BYTES = 65,536`, and the corpus's first record is 83.8 KB (41,805-base read). Fix: raise `PEEK_BYTES` or relax `looks_like_fastq` to accept a first line starting with `@` when the record exceeds the peek window. `--codec fastq` and `--codec auto` on smaller-record FASTQ work.
3. **Size vs RSS tradeoff**: 8 MiB blocks = 87,700,166 B / RSS 59 MB; 16 MiB = 87,277,203 B / enc RSS 100 MB; 32 MiB = 86,969,362 B / enc RSS 130 MB. Shared per-file tables would need container changes (two-pass or fixed tables).
4. Optional: order-2 adaptive quality (~0.3–0.6 MB gain) or match-model sequence (~0.8 MB gain) if size matters more than speed; not implemented.

## Cost

$0.00 (no-charge route), ~55M tokens, ~300 turns at report time.

## Lesson

- Static rANS with 4-way chunk interleave is the right speed/size point here: seq order-8 static 8-bit table is within ~0.15 MB of adaptive KT k=8; qual order-1 static is within ~0.13 MB of adaptive order-1.
- Decode speed is dominated by table cache footprint and register pressure in the 4-way lockstep loop: k=6 (32 KB table, L1-resident) decodes seq ~1.5x faster than k=8 (512 KB table); the 2 MB qual decode table is L2-resident and latency-bound. Branching the rare second renorm saved ~12% qual decode time.
- Blood bounds checks are not eliminated for `dst[o + k]` or `ss[p & pmask]` in the hot loops; per-record mutable sub-slices from `Bytes.slice_mut` cannot be held simultaneously (multiple mutable borrows rejected), so the checks remain.
- Conformance runner edge cases caught a real bug: min/max underflow in header columns when no record matches the template (all raw-fallback headers). Fixed by resetting read/ch/time min/max when no parsed record exists.
- Machine timings vary ~10% run to run (load average high); report medians/best-of-3.
