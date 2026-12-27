# Verification report (thread experiment)

## Outcome

Built the isolated verification package `experiments/verify/` (own `package.blood`, `package.lock`, 6 source files, 4 test files) and added the root suite `tests/verify_container_tests.blood` against spine's landed `src/checksum.blood`, `src/container.blood`, `src/codec.blood`.

- `experiments/verify`: **40 tests, 40 passed, 0 failed** (`blood test`); `blood check` ok; `blood lint` 0 findings (exit 0).
  - `tests/primitives_tests.blood` (18): CRC32C RFC 3720 vectors + streaming equivalence + `std.hash.crc32c` oracle; XXH64 known vectors (seed 0 and 0x9E3779B185EBCA87) + streaming equivalence + `std.hash.xxh64` oracle; zigzag known values + round-trip; LEB128 varint known encodings + round-trip + truncation/overlong/overflow rejection; LSB-first bit writer/reader known layout + round-trip (widths 0..=64) + truncation rejection; order-0 rANS (12-bit scale, 32-bit state) round-trip on random distributions + single-symbol/skewed + corrupted payload fuzz.
  - `tests/ontr_tests.blood` (6): synthetic ONTR v1 round-trip (metadata bit-exact, sample bytes, byte-exact re-encode); metadata field round-trip; every prefix truncation rejected; random bytes and random payloads behind a valid header fail cleanly; real corpus parse of `corpora/signal_subset.ontr` -> **242 reads, 69,097,518 samples, 138,208,120 bytes** (16 + 242*54 + 69,097,518*2 = 138,208,120).
  - `tests/container_tests.blood` (11): reference ONTZ v1 encode/decode round-trip across STORE/RLE and block sizes 1..4096; streaming mode; header/frame/index parser agreement; every single-byte mutation rejected except block_size growth (reference has no header CRC); every prefix truncation rejected; explicit seq reorder/duplicate/oversized lengths/CRC faults; random bytes fuzz; random corruptions; RLE round-trip/fuzz; **differential refinement test** (random abstract model walks materialized to bytes vs concrete decoder).
  - `tests/model_tests.blood` (5): `verify.spec` exhaustive exploration of the ONTZ container state machine -> **Proved, 1511 states, 1510 edges, depth 7, 0 folded**; explore shell; campaign; broken-model mutant caught (`ok-with-fault`/`fault-not-caught`); invariants re-checked on every explored state.
- Root `tests/verify_container_tests.blood`: **26 tests** covering spine's actual implementation: checksum vectors/streaming/std-oracle/bit-flip; refinement-type boundaries (`Version`, `BlockSize`, `FileCodec`, `BlockCodec`, `HdrLen`, `RawLen`, `CompLen`) and `FileHeader.make`; FileHeader/BlockHeader/IndexFooter round-trip properties, every single-byte mutation, every prefix truncation, and field validation with recomputed CRCs; STORE/DELTA block round-trip + corrupted payloads + delta fuzz; container round-trip across codecs/block sizes; streaming mode; every single-byte mutation of a valid container rejected; every prefix truncation rejected; explicit seq reorder/duplicate/oversized lengths/CRC/footer faults; random bytes fuzz; random corruptions; `verify.spec` model of spine's format (exhaustive explore + campaign + differential refinement against `decode_container_bytes`).
  - Final status: **26 passed, 0 failed** (spine fixed the streaming-mode EOF bug at 21:58; both previously failing tests now pass without test changes).

### Finding reported to maintainer (spine) — FIXED

**Streaming-mode EOF bug** in `ontzip.container.decode_container_bytes` (`src/container.blood:559`) and `ontzip.io.decode_container_parallel` (`src/io.blood:918`): both loops started with `if pos + 4 > data.len() { fail .Truncated }` without first checking `pos == data.len()`. A valid streaming container (header `flags=0`, no index footer) whose last block ends at EOF was rejected as `CodecError.Truncated`; a header-only streaming container (0 blocks) was also rejected. Repro: header flags=0 + one DELTA block (357 bytes) -> `decode_container_bytes` returned `CodecError.Truncated`; header-only flags=0 -> `Truncated`. `ontzip.io.decode_stream` and `cmd_info` handled EOF correctly. Reported to maintainer; spine fixed both loops (`if pos == data.len() { break }` at `src/container.blood:559` and `src/io.blood:1032`), and the two streaming tests now pass.

Other observations (not failures):
- `decode_container_bytes` does not check `bh.codec == fh.codec` (likely intentional for auto mode) and does not enforce `bh.raw_len <= fh.block_size` (block_size is validated in [1024, 64 MiB] only).
- `decode_block_slice` calls `Bytes.with_capacity(raw_len)` before the STORE length check; measured peak RSS 2 MB for a crafted `raw_len=256 MiB, comp_len=1` STORE block (allocation is lazy), so no memory amplification observed.
- Spine's format puts CRC32C of the first 12 bytes in the file header's trailing u32 (spec `reserved` slot) and CRC32C of the first 36 bytes in the block header's trailing u32, with `FLAG_INDEX=1`. My `experiments/verify` reference uses `reserved=0` and `FLAG_INDEXED=1` (no header CRC) as an independent reference; the root suite tests spine's actual format.
- During the run root `package.blood` briefly lacked the `ffi` declaration for `pod5_open` (root tests refused); spine/POD5 fixed it and root `blood check` is now ok.

## PR

None (no commits; files left in the working tree as instructed).

## Needs

- Nothing blocking. The streaming-mode EOF fix landed in spine's `src/container.blood` and `src/io.blood`; root `blood test` is 68/68 green (including the 26 verification tests).

## Cost

30.9M tokens total (deepseek-v4.1-flash-1214-ads, $0.00 charged), 123 turns.

## Lesson

- Model-based differential testing paid off immediately: the abstract `verify.spec` model + `materialize` + concrete decoder comparison found the streaming EOF bug on the first random walk (header-only streaming state, draws `[1, 0]`).
- Blood test notes: `provide { std.sys.Fs }` is refused in tests; use `provide { std.sys.Host }` for file reads. `??` requires a fallback. `t.bytes(max)` draws a length in `0..=max`, so use `raw.len()` not `max`. `Bytes.with_capacity` is lazy. `blood lint` flags catch-all arms that drop failures; using the caught error (e.g. via an `error_status(e)` helper) clears `silent_catch`.

## Files

- `experiments/verify/package.blood`, `experiments/verify/package.lock`
- `experiments/verify/src/{errors,checksums,primitives,ontr,container,model}.blood`
- `experiments/verify/tests/{primitives_tests,ontr_tests,container_tests,model_tests}.blood`
- `tests/verify_container_tests.blood` (root, new file; spine's `tests/checksum_tests.blood` untouched)

## Commands

```
cd ~/ontzip/experiments/verify && export PATH="$HOME/.blood/bin:$PATH"
blood check && blood lint && blood test
# -> ok: check; ok: 0 lint findings; ok listed=0 picked=40 executed=40 passed=40 failed=0

cd ~/ontzip && export PATH="$HOME/.blood/bin:$PATH"
blood check
# -> ok: check
blood test -k verify
# -> picked=26 executed=26 passed=26 failed=0
blood test
# -> picked=68 executed=68 passed=68 failed=0 (full root suite)
blood lint
# -> 0 findings for tests/verify_container_tests.blood
```

## Addendum: independent verification of specialized baselines (2026-12-26T02:00Z)

Re-ran the specialized domain baselines from the maintainer's benchmark-rigor addendum on the exact corpora, independently of the bench thread's harness (`~/.ontzip-work/verify-specialized/{measure.py,colord_measure.py,spring_measure.py}`; raw results in `docs/verification/specialized_results.json`). No decompressed corpus was written to disk: signal raw int16 was extracted from the ONTR payload in memory and piped; FASTQ was read from `corpora/gm24631_271.fastq.gz` in memory (bgzip/gzip/zstd) or directly by CoLoRd/SPRING (`-g`); CoLoRd decompression was streamed to a FIFO; SPRING decompression wrote a gzipped FASTQ to a temp file that was hashed and deleted.

Host load was extreme during these runs (loadavg 25–394 from concurrent crew threads), so **wall times are inflated; CPU time (user+sys) and byte counts are the reliable figures**. Peak RSS is per-child `wait4` `ru_maxrss`.

### Signal — raw int16 from `corpora/signal_subset.ontr` (138,195,036 B, 69,097,518 samples, SHA-256 `af9c243542625103cd5b18e42ed7dceef671927d3b948b16b3525f00e2483589`)

| Codec | Bytes | bits/sample | B/sample | Enc CPU s (wall s) | Enc CPU MB/s | Dec CPU s (wall s) | Dec CPU MB/s | Enc RSS | Dec RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| FLAC 1.5.0 `-8` | 59,259,707 | 6.8610 | 0.8576 | 1.111 (1.121) | 124.4 | 0.247 (0.252) | 559.5 | 2.67 MiB | 2.39 MiB | PASS SHA-256 |
| zstd 1.6.0 `-19 -T1` | 72,118,275 | 8.3497 | 1.0437 | 78.287 (79.307) | 1.77 | 0.232 (0.208) | 595.7 | 245.02 MiB | 12.45 MiB | PASS SHA-256 |
| zstd 1.6.0 `--ultra -22 -T1` | 71,042,005 | 8.2251 | 1.0281 | 113.213 (113.424) | 1.22 | 0.220 (0.201) | 628.2 | 907.25 MiB | 132.27 MiB | PASS SHA-256 |

Commands:
```
flac -8 --force-raw-format --endian=little --sign=signed --channels=1 --bps=16 --sample-rate=5000 --silent -c -
flac -d --force-raw-format --endian=little --sign=signed --silent -c -
zstd -19 -T1 -q -c -            / zstd -d -q -c -
zstd --ultra -22 -T1 -q -c -    / zstd -d -q -c -
```
Compressed SHA-256: FLAC `d1cc8421d4d1b651c1e8788f44407c0bacdee790d6dde806e93d15053cc29b81`; zstd-19 `c069c3d9e78f07bb5985a659cb14cb3b8b9997aaabe70cfcdd29bec903351aea`; zstd-22 `b963f8847b7bec3a7d2e7147c2af9b6f67b443f0b28927fc4bf3227ada94a586`.

### FASTQ — `corpora/gm24631_271.fastq.gz` (246,637,171 raw B, 3,886 records, 123,012,560 bases, SHA-256 `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74`)

| Codec | Bytes | bits/base | B/base | Enc CPU s (wall s) | Enc CPU MB/s | Dec CPU s (wall s) | Dec CPU MB/s | Enc RSS | Dec RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| bgzip 1.25 default (`-l -1` = 6) | 103,552,228 | 6.7344 | 0.8418 | 8.712 (24.431) | 28.31 | 0.404 (1.174) | 610.5 | 7.61 MiB | 6.00 MiB | PASS SHA-256 |
| bgzip 1.25 `-l 9` | 101,482,702 | 6.5998 | 0.8250 | 25.734 (83.545) | 9.58 | 0.402 (0.801) | 613.5 | 8.41 MiB | 5.98 MiB | PASS SHA-256 |
| gzip 487.40.2 `-9` | 111,431,629 | 7.2468 | 0.9059 | 58.690 (206.591) | 4.20 | 0.474 (1.185) | 520.3 | 1.41 MiB | 1.22 MiB | PASS SHA-256 |
| zstd 1.6.0 `--ultra -22 -T1` | 96,890,094 | 6.3012 | 0.7876 | 273.821 (401.271) | 0.90 | 0.372 (0.336) | 663.0 | 938.77 MiB | 132.73 MiB | PASS SHA-256 |
| CoLoRd 1.2.1 lossless 1T (`-q org -i org`, default `-p balanced`) | 90,024,178 | 5.8546 | 0.7318 | 109.584 (63.760) | 2.25 | 13.668 (32.245) | 18.05 | 849.81 MiB | 383.95 MiB | PASS SHA-256 |
| SPRING arm64 `-c -l -g -t 1` | 85,078,528 | 5.5330 | 0.6916 | 24.867 (214.222) | 9.92 | 35.875 (340.595) | 6.87 | 337.88 MiB | 355.16 MiB | PASS SHA-256 |

Commands:
```
bgzip -c                                   / bgzip -d -c
bgzip -l 9 -c                              / bgzip -d -c
/usr/bin/gzip -9 -c                        / /usr/bin/gzip -d -c
zstd --ultra -22 -T1 -q -c -               / zstd -d -q -c -
colord compress-ont -t 1 -q org -i org corpora/gm24631_271.fastq.gz archive.colord
colord decompress archive.colord <fifo>    (streamed to SHA-256)
spring -c -l -g -i corpora/gm24631_271.fastq.gz -o archive.spring -t 1 -w tmpdir
spring -d -i archive.spring -o out.fastq.gz -g -t 1 -w tmpdir   (gzip -dc | SHA-256)
```
Compressed SHA-256: bgzip default `872e540623a0d3408c8bc4862df4d621143a67bd1f6a296b7e8739eeb71b5938`; bgzip -9 `89bec1f91a675cbd96ae1580a2477a69c2b646ad75fc7fac0300fa0c9c7f1048`; gzip-9 `0ed3e57110731464b2be7fb9c66fe8777968b684090c852ec3f78aaae7c4aa26`; zstd-22 `a968f56974f55fddb9269b319304ca0e953db231c19d60f0207c6e11e6fbf204`; CoLoRd `534ea8c57161ce8bf23850ca3148c2fee38bd6f509bc7df539b2008520c26869`; SPRING `869dec63dfaf74d6580cc23000217016b31df4ed7547a8d1af3391f00a056d9f`.

CoLoRd breakdown (1T, `-q org -i org`): DNA 27,660,951 + Quality 62,281,700 + Header 81,221 + Meta 53 + Info 243 = 90,024,168 (+10 archive framing = 90,024,178 B). CoLoRd's default `-q 4-avg` is **lossy** quality binning; `-q org` is required for a lossless comparison (bench used `-q org`, correct). CoLoRd uses multiple threads internally even with `-t 1` (enc CPU 109.6 s > wall 63.8 s).

### Comparison with bench thread's handoff (`docs/benchmarks/leaderboard.md` + `results.json`, as of 01:53Z)

| Baseline | Bench bytes | My independent bytes | Verdict |
|---|---:|---:|---|
| FLAC -8 (signal raw int16) | 59,259,707 | 59,259,707 | MATCH |
| zstd -19 (signal raw int16) | 72,118,275 | 72,118,275 | MATCH (compressed SHA-256 identical `c069c3d9…`) |
| zstd --ultra -22 (signal raw int16) | 71,042,005 | 71,042,005 | MATCH (compressed SHA-256 identical `b963f884…`) |
| bgzip -l 9 (FASTQ) | 101,482,702 | 101,482,702 | MATCH (compressed SHA-256 identical `89bec1f9…`) |
| gzip -9 (FASTQ) | 111,431,629 | 111,431,629 | MATCH (size; compressed SHA differs only by gzip MTIME header, see below) |
| zstd --ultra -22 (FASTQ) | 96,890,094 | 96,890,094 | MATCH (compressed SHA-256 identical `a968f569…`) |
| CoLoRd lossless (FASTQ) | 90,024,198 (T=4) / 90,024,196 (T=8), `-p memory` | 90,024,178 (T=1, default `-p balanced`) | MATCH within metadata: bench Info 261 B vs mine 243 B (+18 B, `-p memory`), DNA 27,660,953 (T=4) vs 27,660,951 (+2 B, thread-dependent); Quality/Header/Meta identical; ratio identical 5.8546 bits/base |
| SPRING long (FASTQ) | not yet recorded at 02:00Z | 85,078,528 (T=1) | Bench built arm64 binary and tested an 8 MB slice (2,811,904 B); full-corpus entry pending. My independent full-corpus number is 85,078,528 B. |

Findings / discrepancies:
1. **zstd-22 raw int16 bug (found and already fixed by bench).** Bench's 00:55Z leaderboard listed `zstd-22` = 72,118,275 B, identical to `zstd-19`, because the command was `zstd -22 -T1 -c -` without `--ultra`. zstd prints `Warning : compression level higher than max, reduced to 19. Specify --ultra to raise the limit to 22…` and emits the level-19 stream (compressed SHA-256 `c069c3d9…` identical to zstd-19). My independent `zstd --ultra -22 -T1 -q -c -` run gives **71,042,005 B** (8.2251 bits/sample, compressed SHA-256 `b963f884…`). Bench corrected its entry at 01:32Z to 71,042,005 B with `zstd --ultra -22 -T1 -c -`, which now matches my run exactly. No remaining discrepancy.
2. **FLAC sample-rate flag.** Bench's command used `--sample-rate=4000`; the maintainer directive specified `--sample-rate=5000`. Sample rate is stored only in STREAMINFO and does not affect frame coding: both produce **59,259,707 B**. Compressed SHA-256 differs (`6a4cfaa0…` vs my `d1cc8421…`) solely because of the STREAMINFO sample-rate field. Size/ratio unaffected; bench should use 5000 to match the directive.
3. **gzip compressed SHA-256 is non-deterministic.** Apple gzip 487.40.2 writes the current time into the gzip header MTIME when stdin is a pipe (verified: two piped runs 2 s apart give different SHA-256, same size and same decompressed SHA-256). Bench `0c160fe5…` vs mine `0ed3e571…` is expected; size 111,431,629 B and round-trip SHA-256 match.
4. **SPRING not yet in bench handoff.** Bench built `/tmp/ontzip-tools/src/Spring/build/spring` (arm64, sha256 `cf01e2cb…`) and measured an 8 MB slice (2,811,904 B, 1T), but as of 02:00Z `leaderboard.md`/`results.json` had no full-corpus SPRING entry (bench thread was waiting on its CoLoRd run under loadavg ~300). My independent full-corpus 1T measurement is **85,078,528 B** (5.5330 bits/base, 0.6916 B/base, 2.90x vs raw), round-trip SHA-256 PASS, enc CPU 24.87 s, dec CPU 35.88 s, RSS 337.9/355.2 MiB. This is the strongest specialized FASTQ baseline measured (vs CoLoRd 90,024,178 B, zstd -22 96,890,094 B, bgzip -9 101,482,702 B, gzip -9 111,431,629 B).
5. **Disk budget exceeded by build trees.** `/tmp/ontzip-tools` is **473 MB** (Spring source 435 MB including downloaded Boost, Spring build 59 MB, CoLoRd source 32 MB) plus workspace 517 MB = ~990 MB, over the <600 MB budget. Installed binaries are only ~4.4 MB (`colord` 1.56 MB + `spring` 2.78 MB). Bench thread must delete `/tmp/ontzip-tools/src` and build trees (keeping `bin/` and `include/`) to bring total back under budget. My scratch holds only scripts + JSON (~40 KB).
6. **Aligned reads (.bam):** N/A — no BAM corpus and ONTZ has no BAM support; CRAM v3.1/BAM baselines deferred until BAM support lands.
7. **CoLoRd/SPRING availability:** both run on this arm64 host as source builds (CoLoRd 1.2.1 arm64, SPRING arm64); the x86_64 CoLoRd binary in `/tmp/ontzip-tools/bin/colord` remains stuck in state `U` (no Rosetta) and was not used. CoLoRd/SPRING binaries were built by the bench thread; I verified `file` = Mach-O arm64, ran `--help`, and independently ran both on the full corpus with SHA-256 round-trip.
