# Track B: turbocharge FQZ4 (cm) — FQZ4 v2 static/adaptive rANS codec

## Outcome

Shipped **FQZ4 version 2** (same `FQZ4` magic, version byte 2, same outer framing as v1) in `~/ontzip` (working tree, no commits). It replaces the serial context-mixing FQZ4 encoder/decoder with a static two-pass rANS design (4-way interleaved chunks, fingerprint match model, hierarchical pruned order-7..10 sequence tables, hierarchical quality tables with packed cums, direct writes into the output slice). The decoder keeps the v1 path so existing FQZ4 v1 blobs still decode.

**Headline (gm24631_271.fastq.gz, 246,637,171 B raw, 123,012,560 bases, single block, conformance `integrated-fastq`):**

| Metric | FQZ4 v1 | FQZ4 v2 | Change |
|---|---:|---:|---:|
| Compressed | 81,940,062 B (5.3289 b/base) | **84,033,924 B (5.4650 b/base)** | +2.55% size |
| vs SPRING 85,078,528 B | -3.69% | **-1.23%** | still smaller than SPRING |
| Decode | 3.4 MB/s | **99.0 MB/s** (codec bench 101.5) | **29x faster** |
| Encode | — | **28.2 MB/s** (codec bench 29.1) | — |
| RSS | 1.44 GB | **650.0 MB** single block; **243.4 MB** streaming 32M blocks | 2.2x / 5.9x lower |

**zymo_gut_200k.fastq.gz (711,760,223 B raw, 317,695,885 bases, single block):** 173,646,091 B = 4.373 b/base (4.10x vs raw; **-5.51% vs CoLoRd 183,765,606 B**), enc 33.7 MB/s, dec 93.3 MB/s, RSS 1.92 GB single block; streaming 32M blocks: 185,447,570 B (4.670 b/base), enc 24.9 MB/s, dec 92.2 MB/s, RSS 161.0 MB.

**Streaming 32M blocks (CLI `--codec fastq --block-size 32M --threads 1`, conformance `integrated-cli-fastq-1t-32m`):**

| Corpus | Container B | bits/base | Enc MB/s | Dec MB/s | RSS MB | Edges |
|---|---:|---:|---:|---:|---:|---:|
| gm24631 | 86,705,712 | 5.639 | 29.8 | 102.1 | 243.4 | 18/18 |
| zymo_gut_200k | 185,447,570 | 4.670 | 24.9 | 92.2 | 161.0 | 18/18 |

(4t-32m run earlier: gm dec 100.8 MB/s / RSS 264.5 MB, zymo dec 98.6 MB/s / RSS 170.9 MB; machine load avg was 15-23 from other threads, so wall timings vary ±15%.)

**Honest gaps vs the brief:**
- Ratio is 2.55% larger than FQZ4 v1 (84.03 MB vs 81.94 MB) and -1.23% vs SPRING instead of -3.69%; 32M streaming blocks are 86.71 MB (+1.9% vs SPRING) and zymo 32M is 185.45 MB (+0.9% vs CoLoRd). The static table + fixed-weight match model cannot match v1's logistic context mixing at equal size; closing that gap needs adaptive mixing/SSE, which was measured too slow (see rejected ideas).
- Single-block RSS (650 MB gm / 1.92 GB zymo) exceeds 256 MB because the conformance harness holds raw input + output + compressed payload in memory (577 MB floor for gm, 1.60 GB for zymo); the codec itself adds ~75-100 MB. Streaming 32M blocks meet the 128-256 MB target (243 MB gm, 161 MB zymo); 8M blocks are ~71 MB codec-only but the CLI dispatches blocks < 16 MiB to OVL/FQZ3 per the E1 agreement (`OVL_THRESHOLD = 16_777_216` unchanged).
- Decode is ~100 MB/s single-thread (low end of the 100-250 MB/s target); 4t CLI did not scale in the loaded environment (100.8 MB/s wall).

### Design (FQZ4 v2)

Outer framing identical to v1: `FQZ4`, ver=2, flags u8, n u32, total u64, hdr_len u32, hdr, seq_len u32, seq, qual_len u32, qual. Flags: bit0 gm template, bit1 plus_const, bit2 raw fallback, bit3 zymo template, bit4 alias==barcode, bit5 parent==uuid.

- **Sequence** (`src/fastq/cm_v2_seq.blood`): hierarchical pruned order-7..9 static tables (order-10 only when block total >= 64M bases, chosen adaptively by sampling the first 4M bases and comparing eff9 vs eff10 bits + table cost; header stores `max_order`), M=256, 4 symbols, threshold `SEQ_COST_Q16 = 48*65536`, min count 32. 4 contiguous read chunks (cumulative-base bounds), each with its own match-model state and rANS stream, decoded 4-way interleaved for ILP. Match model: 16-mer hash, fingerprint table u64 `(p<<34)|(pred<<32)|fp32` with full 32-bit context verification, delayed write of previous base, ring-buffer history; `match_bits` 17 for >=8M bases else 16; window bits 24/22/21/19 by total bases. Fixed weights `[4,8,10,14,16]` for match buckets 0..4 (`cm = 1 + bucket(mlen)*4 + pred`; bucket <=16/<=20/<=32/<=64/else). 35-byte seq header: nsel8, nsel9, nsel10 u32, bounds[5] u32, mbits u8, wbits u8, max_order u8. For blocks < 64M bases the order-10 counts/eff/bm/sel allocations and sample eval are skipped entirely (saves ~20 MB and encode time; sizes identical to forced order-9).
- **Quality** (`src/fastq/cm_v2_qual.blood`): hierarchical pruned tables B2=(prev1,base,hp7) -> d2 -> prev_base -> qrp4 -> next_base, M=4096, K=alphabet size (89 gm, 50 zymo), threshold `QUAL_COST_Q16 = 384*65536`, min count 32, max_rows 32768, same 4 chunk bounds, 4-way interleaved decode. Coarse u8 table (256 buckets x 16 slots), packed u32 table `(cum<<16)|freq` with unrolled scan, dynamic SparseCounts rows (start 1024, double to max_rows), base_lut[256] ASCII->0..3, sentinel '\n'->4 for next-base, b_next carried.
- **Headers** (`src/fastq/cm_v2_codec.blood`): gm template (v1-compatible), new zymo template (`parse_hdr_zymo`: runid/read/ch/start_time with `.ffffff+01:00`/flow_cell_id/protocol_group_id/sample_id/barcode/barcode_alias/parent_read_id/basecall_model_version_id; model literal offset fixed to p+=27; lens+plus at end; decoder advances pos += exc_pos*16 after parent exceptions), raw fallback.
- **Decode/encode memory**: decode writes directly into the output slice (`out.resize(base+total_out, 0)`, headers/pluses/newlines upfront, seq/qual decoded into `dst` at seq_off/qual_off); encode appends directly into `out` and patches lengths via `slice_mut`.

### Files

- New: `src/fastq/cm_v2_rans.blood` (rANS 8/12-bit, byte rANS, quantization, varint, table helpers), `src/fastq/cm_v2_seq.blood`, `src/fastq/cm_v2_qual.blood`, `src/fastq/cm_v2_codec.blood` (FASTQ parse, gm+zymo header templates, encode/decode orchestration, raw fallback). All symbols prefixed `v2_`, namespace `ontzip.fastq.cm`.
- Modified: `src/fastq/cm_codec.blood` — `template_ok` accepts gm or zymo template; `encode_into` calls `v2_encode_fast_into` (fails `.Invalid` on v2 errors); `decode_into` dispatches ver 2 -> `v2_decode_into`, ver 1 -> existing v1 `decode_fast`, other -> `.BadVersion`. v1 files `cm_qmix.blood`/`cm_smix.blood` untouched.
- Modified: `tests/fastq_cm_tests.blood` — 6 existing tests + 5 new: v1 decode compatibility (embedded 375-byte v1 blob + `make_v1_block`), zymo template roundtrip, zymo `template_ok`, v2 multi-read raw headers roundtrip, rejects unknown version. `blood test 'ontzip.fastq_cm_tests.*'` -> **11/11 passed**.
- Experiment: `experiments/fq-turbo/` (`package.blood`, `src/{rans,seq,qual,codec,main,tests}.blood`; CLI `enc|dec|bench|seq|qual|prof|dbg`). Binaries moved to `/tmp/fq_turbo_bins/` so conformance discovery does not probe them (E1 warning).

### Gates (current shared tree, 01:25-01:35Z)

- `blood check`: **ok** (whole tree; `blood check` on my 6 files -> ok).
- `blood lint`: **0 findings in my files**; 17 findings remain in other threads' files (`src/fastq/cons_seq.blood`, `cons_hdr.blood`, `ref_codec.blood`, `src/signal/scm2.blood`).
- `blood test`: **170/176 passed, 6 failed** — all 6 in `tests/container_tests.blood` / `tests/verify_container_tests.blood` (container/verify tests owned by other threads); my `ontzip.fastq_cm_tests.*` 11/11 pass.
- `blood build -o build/ontzip`: **ok**; `./build/ontzip selftest`: **10/10 passed**.
- Workspace `du -sh ~/ontzip`: 3.3 GB (<= 4.8 GB).

### Conformance (E1 harness, final build)

`tools/conformance.sh --experiment integrated-fastq --corpus fastq,fastq_zymo`:
- gm24631: 84,033,924 B, ratio 2.93x, 5.465 bits/base, enc 28.2 MB/s, dec 99.0 MB/s, rss 650.0 MB, edges 18/18.
- zymo: 173,646,091 B, ratio 4.10x, 4.373 bits/base, enc 33.7 MB/s, dec 93.3 MB/s, rss 1.92 GB, edges 18/18.

`tools/conformance.sh --experiment integrated-cli-fastq-1t-32m --corpus fastq,fastq_zymo`:
- gm: 86,705,712 B, ratio 2.84x, 5.639 bits/base, enc 29.8 MB/s, dec 102.1 MB/s, rss 243.4 MB, edges 18/18.
- zymo: 185,447,570 B, ratio 3.84x, 4.670 bits/base, enc 24.9 MB/s, dec 92.2 MB/s, rss 161.0 MB, edges 18/18.

Results at `docs/conformance/{results.json,leaderboard.md}`.

### Codec-only measurements (experiment binary, holds input+out+comp)

| Input | bits/base | Enc MB/s | Dec MB/s | Peak RSS |
|---|---:|---:|---:|---:|
| gm full (246.6 MB) | 5.4650 | 29.1 | 101.5 | 959 MB |
| zymo full (711.8 MB) | 4.3726 | 35.4 | 97.2 | 2.96 GB |
| gm_32m (33.6 MB) | 5.6304 | 27.9 | 108.3 | 180 MB |
| zymo_32m (33.6 MB) | 4.6455 | 34.3 | 108.2 | 152 MB |
| gm_8m (8.5 MB) | 5.8394 | 23.4 | 104.1 | 72 MB |

Profile (gm full): enc ~9.7 s (seq ~3.0 s, qual ~5.5 s); dec seq ~1.28 s, dec qual ~1.26 s, init_seq 7 ms, init_qual 21 ms, layout 74 ms.

### Fuzz / red-team (final build)

- `run_redteam.py --bin build/ontzip --group fastq`: 249 ok, 14 clean_fail, 20 accepted_invalid (pre-existing lossless roundtrip of invalid-ish FASTQ), **0 traps, 0 crashes, 0 silent corruption, 0 timeouts**.
- `fuzz_codec_payloads.py --codec fastq --raw /tmp/gm_32m.fastq --block-size 33554432 --random 30`: 1257 cases, all clean_fail, **0 traps/crashes/timeouts/silent corruption**.
- Targeted FQZ4 v2 header/field mutation fuzz (`/tmp/fuzz_v2_targeted.py`, 441 cases: version, all 256 flags, n, total, hdr_len, seq_len, qual_len, nsel8/9/10, bounds, mbits, wbits, max_order, K, alphabet, qual tbl_len/tbl_clen, tfreqs, bit flips, truncations): all clean_fail, **0 traps/crashes/timeouts/silent corruption**.
- v2 raw fallback (`flags & 4`) crafted container roundtrip OK; wrong raw_len clean fail. v1 blob (`/tmp/v1blob.bin`, 9,594,442 B -> 20,841,080 B raw) decodes via CLI with exact match.

### Rejected / measured alternatives

- Order-11 tables: memory/time too high.
- Adaptive logistic mixing: decode too slow (the v1 problem).
- Quality M=8192: small gain, more memory.
- Table delta coding: tables already near entropy.
- 2-way ILP: slower (qual decode 2202 ms vs ~1270 ms for 4-way).
- Match table bits 18-22: slower decode; bits 17 chosen.
- Window 4M for zymo: loses 125 KB.
- Order-8: worse (seq 27.87 MB vs 27.33 MB).
- Quality threshold other than 384: 448 -> +500 B, 320 -> +5.5 KB.
- PGO build: enc 7.28 s / dec 2.46 s on gm, but not used in root build (plain build).
- Order-10 cap for blocks < 64M bases: **applied** — gm_32m seq 4,182,114 -> 3,981,127 B (-201 KB), zymo_32m 1,302,248 -> 1,153,874 B (-148 KB), gm_8m 1,125,752 -> 1,076,473 B (-49 KB); also skips ~20 MB of order-10 allocations for small blocks (seq-only RSS 90.1 -> 74.4 MB; CLI 32M gm RSS 264.4 -> 243.4 MB).

## PR

None. No commits made (working tree changes only, per crew rules). Files left in the working tree: `src/fastq/cm_v2_rans.blood`, `src/fastq/cm_v2_seq.blood`, `src/fastq/cm_v2_qual.blood`, `src/fastq/cm_v2_codec.blood` (new); `src/fastq/cm_codec.blood`, `tests/fastq_cm_tests.blood` (modified); `experiments/fq-turbo/` (new experiment sources; binaries moved out to `/tmp/fq_turbo_bins/`).

## Needs

- E1 pinged to re-run conformance/red-team on the final `build/ontzip` (FQZ4 v2 active for template-header blocks >= 16 MiB; 8M default blocks still OVL/FQZ3 per agreement).
- Root `blood test` has 6 failures in `tests/container_tests.blood` / `tests/verify_container_tests.blood` and `blood lint` has 17 findings in `cons_*`/`refcodec`/`scm2` — all other threads' files; my files are check-ok, lint-clean, 11/11 tests.
- No commits/PR requested for this track; maintainer to commit when ready.

## Cost

$0.00 (no-charge route), 92,922,209 tokens, 421 turns. No external spend; all measurements local (conformance harness, experiment binary, red-team tools).

## Lesson

- Static pruned order-9/10 tables + a fingerprint match model with fixed weights gets ~100 MB/s decode and ~5.47 b/base on gm, but logistic context mixing buys ~2.5% ratio that static tables cannot recover without adaptive mixing (which costs the speed).
- The single-block RSS target is dominated by the harness holding raw+out+comp; streaming 32M blocks is the right comparison (243 MB gm / 161 MB zymo), and skipping order-10 allocations for blocks < 64M bases both improves small-block ratio and drops CLI RSS under 256 MB.
- Fingerprint match tables need full-context verification (32-bit fp) and delayed writes; ring-buffer history with adaptive window bits keeps memory bounded without losing match coverage.
- FQZ4 v2 header/field fuzzing (441 targeted mutations + 1257 generic payload mutations) found no traps or silent corruption; the decoder's length/bounds checks and `pos == comp.len()` invariant hold.
