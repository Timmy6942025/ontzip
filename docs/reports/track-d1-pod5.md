# Track D1 — native `.pod5` end-to-end in `ontzip enc`/`dec`

## Outcome

Native `.pod5` read/write is wired into the ONTZ CLI:

- `ontzip enc --codec pod5 <in.pod5> <out.ontz>` (default signal mode max: SEDG at 8 MiB blocks, SCM1 at >=24 MiB blocks)
- `ontzip enc --codec auto <in.pod5> <out.ontz>` (POD5 detected by magic; uses configured signal mode, default fast/SDW1)
- `ontzip dec <in.ontz> <out.pod5>` (auto-detects the POD5 container by its `P5MD` metadata block)
- stdin/stdout (`-`), `info` (`codec: pod5 (1)`, `pod5: yes`), and `bench --codec pod5` / `bench --codec auto` on POD5.

Every tested `.pod5` round-trips **byte-identically (SHA-256 equal)**, preserving the original POD5 skeleton (all Arrow IPC tables, read UUIDs, calibration/run metadata, footer) and every signal blob.

### Container format

- ONTZ v1 file header: codec = `CODEC_SIGNAL` (1), flags = `FLAG_INDEX`; POD5 containers are identified by block 0 payload magic `P5MD` (avoids changing `src/container.blood` and existing tests that assert codec 4 is invalid).
- Block 0 `P5MD`: 32-byte header (`P5MD`, version 1, reserved, `skeleton_len u64`, `n_blobs u64`, `total_samples u64`) + skeleton bytes (original file minus VBZ/raw signal blobs) + `n_blobs` × 20-byte entries `{orig_offset u64, orig_len u32, samples u32, kind u8, fallback u8, reserved u16}`.
- `P5FB` fallback blocks: 24-byte header (`P5FB`, version, reserved, row_index u32, total_len u32, chunk_off u32, chunk_len u32) + original blob bytes, chunked at 2 MiB. Used when libzstd 1.5.7 level-1 VBZ recompression does not reproduce the original blob byte-for-byte.
- `P5SG` signal blocks: 8-byte header (`P5SG`, version, reserved) + SCM1/SEDG-compressed ONTR payload (54-byte ONTR record header per signal row + int16 LE samples). Decode re-VBZ-compresses each row with libzstd 1.5.7 and splices blobs into the skeleton at exact original offsets; fallback rows use the stored original blob.
- Large-skeleton fix (from E1's conformance finding): `encode_layout` raises the container header `block_size` to cover the `P5MD` metadata block, any single ONTR record (`16 + 54 + 2*samples`), and the 2 MiB fallback chunk when the requested block size is smaller, capped at `MAX_BLOCK_SIZE` (64 MiB). This fixes valid POD5 files with many reads whose skeleton exceeds the default 8 MiB block size.

### Files changed / added (working tree, no commits)

- `src/ffi/pod5_reader.c`, `src/ffi/pod5_reader.h`: layout API (`pod5_layout_open_path/open_mem/close/file_size/skeleton_len/num_blobs/total_samples/skeleton/blob_info/blob_bytes/blob_samples_bytes`), `vbz_compress_le_into`, `pod5_blob_info`; VBZ large_binary + raw int16 large_list/list parsing; fallback detection by VBZ decode + recompress compare; `open_mem` borrows caller bytes (documented; caller keeps alive until close).
- `src/pod5/pod5.blood`: `BlobInfo`, `Layout`, new `Pod5C` externs/wrappers.
- `src/pod5/container.blood` (new): POD5 container encode/decode/bench (`encode_layout`, `encode_bytes`, `encode_stream`, `decode_pod5_block`, `decode_stream`, `decode_prefixed`, `decode_source`, `bench`).
- `src/codec.blood`: `CODEC_POD5 = 4`, `FORMAT_POD5 = 3`, `codec_from_name("pod5")`, `codec_name(4) = "pod5"`, `format_name(3) = "pod5"`.
- `src/io.blood`: `Source.path`; `parse_codec_spec("pod5") -> (CODEC_POD5, Some(SIGNAL_MODE_MAX))`; `detect_format` POD5 magic; `encode_stream_mode_prefixed` / `decode_stream_prefixed`; `is_pod5_container_prefix`; `print_info` pod5 flag (made `priv`); `cmd_info`; `cmd_bench` POD5 routing; dispatch enc/dec; usage; `FrameReader.read_payload` now drains buffered prefix bytes before reading from the source (fixes prefixed generic decode).
- `package.blood`: 12 new FFI symbols.
- `tests/pod5_tests.blood`: 5 new tests (layout API + `vbz_compress_le_into`, tiny fixture CLI round-trips/auto/info/bench, in-memory `encode_bytes`/`decode_source`/`decode_prefixed`, malformed POD5 rejection, malformed container block rejection).
- `tests/fixtures/pod5/`: `tiny_vbz.pod5` (15,008 B, 4 reads/3 rows/138 samples, calibration offset=1.5 scale=0.25), `tiny_uncompressed.pod5` (15,136 B, `large_list<int16>`), `tiny_fallback.pod5` (14,672 B, VBZ blob at zstd level 19 so level-1 recompression differs -> P5FB fallback).
- `experiments/pod5-native/`: standalone Blood experiment (`package.blood`, `main.blood`, `pod5_native.blood`, own `pod5_reader.c/h`), `baselines.py`, `run_baselines.sh`, `README.md`, `results.json`.

### Verification (final build)

```
blood check                  -> ok: check
blood test                   -> ok listed=0 picked=170 executed=170 passed=170 failed=0 skipped=0 refused=0
blood build -o build/ontzip  -> ok: built ontzip.main -> build/ontzip
./build/ontzip selftest      -> selftest: 9/9 passed
```

`blood lint` exits 1 with 21 findings, all in other tracks' files (`src/bam/*`, `src/fastq/cons_*`, `src/fastq/ref_*`, `src/signal/scm2.blood`, `tests/fastq_ref_tests.blood`); no findings in `src/pod5/*`, `src/io.blood` POD5 code, `tests/pod5_tests.blood`, or `experiments/pod5-native/*`.

CLI round-trips (SHA-256 equal):

| Input | Bytes | Container | Blocks | Decoded SHA-256 |
|---|---:|---:|---:|---|
| `tests/fixtures/pod5/tiny_vbz.pod5` | 15,008 | 15,722 | 2 (store=1 signal=1) | `51fed1a07e6999d9b88dca01810ef1e25ba91e2cec0a565c6694cfef28aba1f3` |
| `tests/fixtures/pod5/tiny_uncompressed.pod5` | 15,136 | 15,628 | 2 | `da1b1ebf8c62401c2a35d2f5459d1c185f58522623a6f035f4d3f0877b9e3706` |
| `tests/fixtures/pod5/tiny_fallback.pod5` | 14,672 | 15,463 | 3 (store=2 signal=1) | `afa6b3b3a2f9cecdc57e60a71ed421f02cc87632e823432f4fcc42edbf5ac7b6` |
| `corpora/chrom_acc_576.pod5` | 245,311,232 | 230,234,889 | 70 (store=1 signal=69) | `98e2130ddf9476f6c7971c3d2d65126388ed2badfa30f4742dbd4da739a8992d` |
| `corpora/wave2/plasmid_556.pod5` | 556,222,416 | 514,970,977 | 169 (store=5 signal=164) | `342d303bcd05ecb794398d12e3645e1386cddf1a7d2a2610a72da28c542af533` |

Additional checks:
- `enc --codec auto` on `chrom_acc_576.pod5` -> 232,686,072 B, decode SHA `98e213...` matches.
- `enc --codec auto --signal-mode max` on tiny VBZ is byte-identical to `enc --codec pod5` (15,722 B).
- stdin/stdout pipe: `cat tiny_vbz.pod5 | ontzip enc --codec pod5 - - | ontzip dec - - | shasum -a 256` -> `51fed1...`.
- E1 large-skeleton repros: 100k reads × 1 sample (16,151,168 B) -> header `block_size` raised to 16,951,200, decode SHA `30aa329e...` matches; 60k reads × 1 sample -> `block_size` 10,178,240, SHA `e1fe938f...` matches.
- `bench --codec pod5` tiny: `round_trip: OK (memcmp + container hash)`; `bench --codec auto` tiny: OK.
- `info` on POD5 container prints `codec: pod5 (1)` and `pod5: yes`.

Conformance (`tools/conformance.sh`, 15/15 POD5 edge cases including `many_reads_100k` and `long_read_100k`):

- `--experiment integrated-cli-pod5-4t --corpus pod5,pod5_wave1`: both PASS byte-exact; plasmid 514,970,977 B / 6.298 b/s / enc 43.8 MB/s / dec 68.9 MB/s / enc RSS 1.73 GB / dec RSS 61.8 MB; chrom 230,234,889 B / 6.514 b/s / enc 55.8 / dec 66.9 MB/s / enc RSS 595.1 MB / dec RSS 65.0 MB. (Conformance feeds stdin/stdout pipes; clean file-path CLI is faster and lower enc RSS.)
- `--experiment integrated-cli-pod5-1t --experiment integrated-cli-auto-4t --corpus pod5,pod5_wave1`: all PASS; 1T plasmid enc 29.8 / dec 38.4 MB/s, chrom enc 31.7 / dec 37.8 MB/s; auto 4T plasmid 527,712,878 B (6.454 b/s, enc 107.5 / dec 263.8 MB/s), chrom 232,686,072 B (6.583 b/s, enc 107.8 / dec 269.1 MB/s).

Red team / fuzz:

- `run_redteam.py --bin build/ontzip --group pod5`: `{"accepted_invalid": 3, "clean_fail": 13, "ok": 52}`; the 3 accepted_invalid cases all round-tripped losslessly; **0 traps, 0 crashes, 0 silent corruption**.
- `fuzz_pod5.py --bin build/ontzip --quick`: 1,221 file mutations + 1,010 container payload mutations; 602 accepted_same, 1,629 clean_fail; **0 traps, 0 crashes, 0 silent corruption**.

### Baselines (same files, exact commands in `experiments/pod5-native/run_baselines.sh`)

`corpora/chrom_acc_576.pod5` — 245,311,232 B, 282,753,070 samples, raw int16 565,506,140 B:

| Tool | Compressed B | bits/sample | vs original | Enc MB/s | Dec MB/s | Peak RSS |
|---|---:|---:|---:|---:|---:|---:|
| POD5 VBZ original file | 245,311,232 | 6.9406 | 100.00% | — | — | — |
| POD5 VBZ blobs (original) | 245,111,592 | 6.9350 | 99.92% | — | — | — |
| POD5 VBZ Python API (`vbz_compress_signal` / `vbz_decompress_signal`) | 245,111,592 | 6.9350 | 99.92% | 913.3 | 1,051.7 | 1,234.7 MB |
| FLAC 1.5.0 `-8` raw int16 | 242,558,776 | 6.8628 | 98.88% | 73.8 | 174.0 | 2.7 MB |
| zstd 1.6.0 `--ultra -22 -T4` raw int16 | 288,690,528 | 8.1680 | 117.68% | 1.13 | 218.3 | 2,013.6 MB |
| **ontzip `--codec pod5 --threads 4`** | **230,234,889** | **6.5141** | **93.85%** | **65.9** | **77.4** | **347.2 / 65.4 MB** |

`corpora/wave2/plasmid_556.pod5` — 556,222,416 B, 654,130,945 samples, raw int16 1,308,261,890 B:

| Tool | Compressed B | bits/sample | vs original | Enc MB/s | Dec MB/s | Peak RSS |
|---|---:|---:|---:|---:|---:|---:|
| POD5 VBZ original file | 556,222,416 | 6.8026 | 100.00% | — | — | — |
| POD5 VBZ blobs (original) | 556,098,725 | 6.8011 | 99.98% | — | — | — |
| POD5 VBZ Python API | 556,098,922 | 6.8011 | 99.98% | 984.2 | 1,047.4 | 2,794.8 MB |
| FLAC 1.5.0 `-8` raw int16 | 553,602,435 | 6.7705 | 99.53% | 106.7 | 287.5 | 2.7 MB |
| zstd 1.6.0 `--ultra -22 -T4` raw int16 | 608,477,607 | 7.4417 | 109.39% | 1.78 | 446.5 | 2,605.2 MB |
| **ontzip `--codec pod5 --threads 4`** | **514,970,977** | **6.2981** | **92.58%** | **63.0** | **87.6** | **671.3 / 61.3 MB** |

- ontzip is **6.15% smaller** than original POD5 / **5.08% smaller** than FLAC -8 / **20.25% smaller** than zstd -22 on chrom; **7.42% smaller** than original POD5 / **6.98% smaller** than FLAC -8 / **15.37% smaller** than zstd -22 on plasmid.
- Clean CLI `/usr/bin/time -l` wall times: chrom enc 3.72 s / dec 3.17 s; plasmid enc 8.83 s / dec 6.35 s. Raw ONTR throughput: chrom enc 152.0 / dec 178.4 MB/s; plasmid enc 148.2 / dec 206.0 MB/s.
- `ontzip bench --codec pod5` (in-memory MemFs): chrom 1T enc 12.7 / dec 12.2 MB/s, 4T enc 35.9 / dec 36.2 MB/s; plasmid 1T enc 21.1 / dec 26.5 MB/s, 4T enc 59.3 / dec 70.6 MB/s; round-trip OK.
- Every baseline decode SHA-256 matched the raw sample SHA-256 (`ddc86c29...` chrom, `96a8c579...` plasmid).
- zstd `-22` without `--ultra` silently reduced to level 19; the reported zstd numbers use `--ultra -22 -T4`.

### Experiment (`experiments/pod5-native/`)

Standalone Blood experiment (`blood check` ok, builds independently, root unloads `experiments/**`) scans the layout through the C FFI and reconstructs the original file by splicing skeleton + VBZ blobs, verifying byte-exact equality:

| Corpus | Layout open ms | Reconstruct ms | Reconstruct MB/s | Fallback rows | Verify |
|---|---:|---:|---:|---:|---|
| `chrom_acc_576.pod5` | 1,046 | 1,183 | 207 | 0 | OK |
| `plasmid_556.pod5` | 2,736 | 2,181 | 254 | 4 | OK |

`baselines.py` provides `stats`, `vbz`, `extract`, `sha`; `run_baselines.sh` reproduces the FLAC/zstd/ontzip runs; `README.md` and `results.json` hold the full numbers.

### Handoff

`docs/pod5-native/` contains `tiny_vbz.pod5`, `tiny_uncompressed.pod5`, `tiny_fallback.pod5`, and `README.md` (sizes, SHA-256, contents, fallback behavior, large-skeleton fix). E1 was notified of the fix and handoff.

## PR

No PR opened and no commits made (maintainer commits). All changes are in the working tree at `~/ontzip`; shared root files (`src/io.blood`, `src/codec.blood`, `package.blood`) also contain other tracks' concurrent edits and were only touched additively for POD5.

## Needs

Nothing blocking from Track D1. Before merging, note that `blood lint` currently exits 1 due to 21 findings in other tracks' files (`src/bam/*`, `src/fastq/cons_*`, `src/fastq/ref_*`, `src/signal/scm2.blood`, `tests/fastq_ref_tests.blood`); Track D1's files have zero lint findings.

## Cost

Local device only; no cloud spend. Baseline runs were CPU-heavy on the local machine: zstd `--ultra -22 -T4` took 501.8 s (chrom) and 736.5 s (plasmid); FLAC -8 took 7.7 s / 12.3 s; VBZ Python API ~2 s / 4 s. Workspace `du -sh ~/ontzip` = 3.3 GB (<= 4.8 GB budget); large `/tmp/ontzip-d1` intermediates were cleaned (31 MB remaining).

## Lesson

- POD5 VBZ blobs are only reproducible byte-for-byte if the recompressor matches the original libzstd version/level; plasmid_556 has 4 rows (1,090,970 B) that differ under libzstd 1.5.7 level 1 and must be stored as fallback blobs. Detect fallback by decode+recompress compare at layout scan time.
- A POD5 container's metadata block can exceed the requested block size for valid files with many reads; raise the header `block_size` to cover metadata/single records/fallback chunks (capped at 64 MiB) rather than emitting a container the decoder rejects.
- Prefixed decode must drain the peeked prefix buffer in `FrameReader.read_payload`; otherwise block payloads read from the wrong source offset.
- `layout_open_mem` borrowing caller bytes requires an explicit keepalive in `encode_bytes` (`let _keep = data.len()` after `encode_layout`); without it, Blood's last-use drop can free the buffer before the C layout finishes reading.
- MemFs bench cannot use the C path-based layout open; use `encode_bytes` for in-memory encode and `decode_source` for MemFs decode.
- Throughput caveat: the current SEDG/SCM1 signal codec is the bottleneck (clean CLI 63–66 MB/s enc, 77–88 MB/s dec on POD5 file bytes; VBZ/FLAC are faster); Track D2 owns SIMD signal speed. File-path enc RSS includes mmap'd input pages (347/671 MB); decode RSS is 61–65 MB; stdin-path conformance enc RSS is 1.73 GB (plasmid) / 595 MB (chrom) due to buffering the whole input.
