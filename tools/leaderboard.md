# ONTZ benchmark leaderboard

Generated: 2026-12-26T05:23:27Z by `tools/bench.py`.

Host: Apple M4 Pro (12 cores, arm64), macOS-27.2.1-arm64-arm-64bit; Python 3.12.11; Blood v0.0.23; zstd CLI 1.6.0; Apple gzip 487.40.2.

## Corpus

- **Signal**: `corpora/signal_subset.ontr` — 242 reads, 69,097,518 samples, 138,195,036 raw sample bytes (ONTR file 138,208,120 B; 54 B per-read header). SHA-256 file `b647f6ca…`, samples `af9c2435…`.
- **FASTQ**: `corpora/gm24631_271.fastq.gz` — 3,886 records, 123,012,560 bases, 246,637,171 raw bytes (111,565,984 gzip bytes). SHA-256 raw `417e1b94…`.

## Methodology

- Raw corpora are read/decompressed **in memory** (FASTQ via Python `gzip` into RAM); no decompressed corpus is ever written to disk. Pipe-mode codecs receive raw bytes on stdin and emit compressed bytes on stdout; the decoder receives those bytes on stdin. Round-trip `PASS (sha256)` means the harness independently checked `SHA-256(raw) == SHA-256(decoded)` **and** byte-exact equality.
- `MB/s` = raw bytes / wall seconds / 1e6 (decimal MB). Signal uses 138,195,036 raw sample bytes; FASTQ uses 246,637,171 raw bytes. `bits/sample` and `bits/base` use 69,097,518 samples and 123,012,560 bases respectively.
- Peak RSS is the maximum of encoder and decoder child `ru_maxrss` from `wait4` (macOS bytes → MiB). For the in-process VBZ baseline it is the Python process RSS (includes numpy + pod5), not a native codec RSS.
- Wall times include process spawn and pipe I/O; CPU time (user+sys) is recorded in `experiments/bench/results.json`. The machine is shared with other crew threads, so wall times vary with load; each run records `loadavg_start`/`loadavg_end` (shown in the `Loadavg` column). Rows with loadavg > 50 are load-affected; clean 00:29-run ONTZ rows are retained and marked `clean 00:29 run`, and FQZ4 rows record their measured loadavg.
- MT = 12 threads (`-T12` for zstd; `{threads}` placeholder for codecs). zstd and gzip decode are single-threaded (zstd CLI warns `decompression does not support multi-threading`), so their MT decode cells are `—`. `PASS (reported)` means a native bench command claimed round-trip; the harness did not independently verify it.
- Native bench MB/s is codec-only as reported by the binary (in-memory); pipe-mode MB/s is end-to-end streaming including harness pipe I/O, with child CPU time recorded in `experiments/bench/results.json`. For fast codecs, pipe wall MB/s is lower than codec-only MB/s.
- FASTQ is integrated in `build/ontzip` (`HAS_FASTQ=true`): default 8M blocks use FQZ1 (87,700,166 B); blocks >=16 MiB use FQZ4 (cm) on the 02:49 build (16M 83,059,897 B, 32M 82,764,716 B, 64M 82,311,743 B measured at low loadavg ~3–10). Earlier FQZ3 rows (16M 86,521,250 B, 64M 85,036,759 B) are retained and labeled FQZ3 for comparison. Experiment binaries (`fq-overlap`, `fq-compete`, `fq-cm`) are benchmarked separately; their RSS reflects in-memory experiment binaries. Signal streaming RSS is measured on `build/ontzip enc/dec --codec signal` (see Streaming pipe RSS table).

## Headline results

- **signal** `ontzip-signal-max-64m-bench` (native): 56,113,986 B = 6.4968 bits/sample (0.8121 B/sample); 6.21% below VBZ (59,830,803 B); 1T enc 61.2 / dec 60.2 MB/s; 4T enc 120.5 / dec 116.3 MB/s; peak RSS 740.9 MiB; round-trip PASS (reported).
- **signal** `ontzip-signal-max-64m-stream` (stream): 56,113,986 B = 6.4968 bits/sample (0.8121 B/sample); 6.21% below VBZ (59,830,803 B); 1T enc 60.9 / dec 62.3 MB/s; 4T enc 61.1 / dec 64.3 MB/s; peak RSS 198.4 MiB; round-trip PASS (sha256).
- **signal** `ontzip-signal-max-32m-bench` (native): 56,206,151 B = 6.5075 bits/sample (0.8134 B/sample); 6.06% below VBZ (59,830,803 B); 1T enc 61.0 / dec 59.9 MB/s; 4T enc 233.0 / dec 223.9 MB/s; peak RSS 813.2 MiB; round-trip PASS (reported).
- **signal** `ontzip-signal-max-32m-stream` (stream): 56,206,151 B = 6.5075 bits/sample (0.8134 B/sample); 6.06% below VBZ (59,830,803 B); 1T enc 60.6 / dec 57.3 MB/s; 4T enc 60.0 / dec 58.0 MB/s; peak RSS 121.9 MiB; round-trip PASS (sha256).
- **signal** `ontzip-signal-max-8m-bench` (native): 56,273,581 B = 6.5153 bits/sample (0.8144 B/sample); 5.95% below VBZ (59,830,803 B); 1T enc 87.8 / dec 92.0 MB/s; 4T enc 312.3 / dec 350.9 MB/s; peak RSS 684.1 MiB; round-trip PASS (reported).
- **signal** `ontzip-signal-max-8m-stream` (stream): 56,273,581 B = 6.5153 bits/sample (0.8144 B/sample); 5.95% below VBZ (59,830,803 B); 1T enc 86.9 / dec 93.8 MB/s; 8T enc 164.4 / dec 159.1 MB/s; peak RSS 35.7 MiB; round-trip PASS (sha256).
- **signal** `ontzip-auto-8m-bench` (native): 56,818,260 B = 6.5783 bits/sample (0.8223 B/sample); 5.04% below VBZ (59,830,803 B); 1T enc 190.7 / dec 474.4 MB/s; 4T enc 731.3 / dec 1,601.2 MB/s; peak RSS 663.0 MiB; round-trip PASS (reported).
- **signal** `ontzip-auto-8m-stream` (stream): 56,818,260 B = 6.5783 bits/sample (0.8223 B/sample); 5.04% below VBZ (59,830,803 B); 1T enc 183.1 / dec 514.1 MB/s; 8T enc 338.7 / dec 935.0 MB/s; peak RSS 28.1 MiB; round-trip PASS (sha256).
- **signal** `ontzip-signal-speed-bench` (native): 57,364,988 B = 6.6416 bits/sample (0.8302 B/sample); 4.12% below VBZ (59,830,803 B); 1T enc 220.0 / dec 584.6 MB/s; 8T enc 1,370.0 / dec 2,634.1 MB/s; peak RSS 737.3 MiB; round-trip PASS (reported).
- **signal** `ontzip-signal-speed-stream-2m` (stream): 57,484,252 B = 6.6554 bits/sample (0.8319 B/sample); 3.92% below VBZ (59,830,803 B); 1T enc 215.7 / dec 679.5 MB/s; 8T enc 933.7 / dec 3,024.9 MB/s; peak RSS 17.1 MiB; round-trip PASS (sha256).
- **signal** `ontzip-signal-speed-stream-1m` (stream): 57,607,106 B = 6.6697 bits/sample (0.8337 B/sample); 3.72% below VBZ (59,830,803 B); 1T enc 212.4 / dec 694.0 MB/s; 8T enc 899.9 / dec 3,276.7 MB/s; peak RSS 12.4 MiB; round-trip PASS (sha256).
- **signal** `ontzip-signal-rice-8m-bench` (native): 58,399,679 B = 6.7614 bits/sample (0.8452 B/sample); 2.39% below VBZ (59,830,803 B); 1T enc 146.9 / dec 256.9 MB/s; 4T enc 564.1 / dec 950.6 MB/s; peak RSS 695.0 MiB; round-trip PASS (reported).
- **signal** `ontzip-signal-rice-8m-stream` (stream): 58,399,679 B = 6.7614 bits/sample (0.8452 B/sample); 2.39% below VBZ (59,830,803 B); 1T enc 144.6 / dec 271.7 MB/s; 8T enc 270.6 / dec 495.7 MB/s; peak RSS 28.0 MiB; round-trip PASS (sha256).
- **fastq** `fq-cm` (pipe): 81,940,054 B = 5.3289 bits/base; 17.11% below zstd -19 (98,851,859 B); 26.47% below gzip -9 (111,431,629 B); 1T enc 3.5 / dec 3.3 MB/s; peak RSS 1.21 GiB; round-trip PASS (sha256).
- **fastq** `ontzip-fastq-64m-fqz4-bench` (native): 82,311,743 B = 5.3531 bits/base; 16.73% below zstd -19 (98,851,859 B); 26.13% below gzip -9 (111,431,629 B); 1T enc 3.3 / dec 2.9 MB/s; 4T enc 3.3 / dec 2.9 MB/s; peak RSS —; round-trip PASS (sha256).
- **fastq** `ontzip-fastq-32m-fqz4-bench` (native): 82,764,716 B = 5.3825 bits/base; 16.27% below zstd -19 (98,851,859 B); 25.73% below gzip -9 (111,431,629 B); 1T enc 2.6 / dec 2.1 MB/s; peak RSS —; round-trip PASS (reported).
- **fastq** `ontzip-fastq-16m-fqz4-bench` (native): 83,059,897 B = 5.4017 bits/base; 15.98% below zstd -19 (98,851,859 B); 25.46% below gzip -9 (111,431,629 B); 1T enc 1.4 / dec 2.4 MB/s; 4T enc 5.1 / dec 4.0 MB/s; peak RSS 3.03 GiB; round-trip PASS (reported).
- **fastq** `fq-overlap-stream` (pipe): 84,083,779 B = 5.4683 bits/base; 14.94% below zstd -19 (98,851,859 B); 24.54% below gzip -9 (111,431,629 B); 1T enc 48.7 / dec 52.0 MB/s; peak RSS 1.25 GiB; round-trip PASS (sha256).
- **fastq** `fq-overlap-bench` (native): 84,083,779 B = 5.4683 bits/base; 14.94% below zstd -19 (98,851,859 B); 24.54% below gzip -9 (111,431,629 B); 1T enc 49.6 / dec 54.5 MB/s; peak RSS 1.48 GiB; round-trip PASS (reported).
- **fastq** `ontzip-fastq-64m-fqz3-bench` (native): 85,036,759 B = 5.5303 bits/base; 13.98% below zstd -19 (98,851,859 B); 23.69% below gzip -9 (111,431,629 B); 1T enc 40.4 / dec 47.4 MB/s; 4T enc 120.0 / dec 189.9 MB/s; peak RSS 2.34 GiB; round-trip PASS (reported).
- **fastq** `fq-compete-stream` (pipe): 85,225,679 B = 5.5426 bits/base; 13.78% below zstd -19 (98,851,859 B); 23.52% below gzip -9 (111,431,629 B); 1T enc 109.2 / dec 189.0 MB/s; peak RSS 1.17 GiB; round-trip PASS (sha256).
- **fastq** `fq-compete-bench` (native): 85,225,679 B = 5.5426 bits/base; 13.78% below zstd -19 (98,851,859 B); 23.52% below gzip -9 (111,431,629 B); 1T enc 111.3 / dec 215.6 MB/s; peak RSS 1.40 GiB; round-trip PASS (reported).
- **fastq** `ontzip-fastq-16m-fqz3-bench` (native): 86,521,250 B = 5.6268 bits/base; 12.47% below zstd -19 (98,851,859 B); 22.35% below gzip -9 (111,431,629 B); 1T enc 44.5 / dec 67.7 MB/s; 4T enc 127.5 / dec 227.0 MB/s; peak RSS 1.70 GiB; round-trip PASS (reported).
- **fastq** `ontzip-fastq-16m-fqz3-stream` (stream): 86,521,250 B = 5.6268 bits/base; 12.47% below zstd -19 (98,851,859 B); 22.35% below gzip -9 (111,431,629 B); 1T enc 43.7 / dec 67.9 MB/s; 8T enc 40.5 / dec 65.8 MB/s; peak RSS 261.4 MiB; round-trip PASS (sha256).
- **fastq** `ontzip-fastq-8m-bench` (native): 87,700,166 B = 5.7035 bits/base; 11.28% below zstd -19 (98,851,859 B); 21.30% below gzip -9 (111,431,629 B); 1T enc 161.8 / dec 387.0 MB/s; 4T enc 586.0 / dec 1,280.8 MB/s; peak RSS 1.23 GiB; round-trip PASS (reported).
- **fastq** `ontzip-fastq-8m-stream` (stream): 87,700,166 B = 5.7035 bits/base; 11.28% below zstd -19 (98,851,859 B); 21.30% below gzip -9 (111,431,629 B); 1T enc 157.4 / dec 424.1 MB/s; 8T enc 290.9 / dec 773.4 MB/s; peak RSS 26.5 MiB; round-trip PASS (sha256).

## Phase 1 lock-in (2026-12-25, build 22:19; superseded by current signal build)

| Result | Bytes | bits/unit | vs baseline | 1T enc/dec MB/s | 4T enc/dec MB/s | RSS | Round-trip |
|---|---:|---|---|---|---|---|---|
| Signal streaming (build 22:19) | 57,007,237 | 6.6002 bits/sample | 4.72% below VBZ | 110.7 / 139.2 | 414.6 / 493.0 | pipe enc 42.4 MB | PASS |
| FASTQ A (`fq-columnar`) | 86,179,820 | 5.6046 bits/base | 12.8% below zstd -19 | enc 156.6–167.5 / dec 373.5–389.0 | — | 800 MB in-memory bench | PASS |

## Baseline verification (reference vs measured)

| Corpus | Codec | Reference bytes | Measured bytes | Delta | Status | Ref enc s | Measured enc wall s | Measured enc CPU s | Ref RSS | Measured RSS | Load avg (start → end) |
|---|---|---:|---:|---:|---|---:|---:|---:|---:|---:|---|
| signal | vbz | 59,830,803 | 59,830,803 | +0 | MATCH | — | 0.14 | 0.13 | — | 511.3 MiB | 10.4 → 10.4 |
| fastq | zstd-1 | 117,798,039 | 117,798,039 | +0 | MATCH | 0.4 | 0.44 | 0.49 | — | 13.0 MiB | 10.4 → 10.4 |
| fastq | zstd-3 | 113,685,781 | 113,685,781 | +0 | MATCH | 0.9 | 0.99 | 1.01 | — | 43.1 MiB | 10.4 → 10.3 |
| fastq | zstd-19 | 98,851,859 | 98,851,859 | +0 | MATCH | 142.4 | 261.67 | 214.45 | 235.3 MiB | 220.3 MiB | 30.1 → 21.0 |
| fastq | zstd-22 | 96,890,094 | 96,890,094 | +0 | MATCH | 244.0 | 289.97 | 274.80 | 1.01 GB | 944.8 MiB | 24.5 → 9.1 |
| fastq | gzip-9 | 111,431,629 | 111,431,629 | +0 | MATCH | 47.4 | 61.96 | 53.72 | 1.5 MiB | 1.4 MiB | 10.3 → 14.7 |
| fastq | columnar-zstd-19 | 94,117,881 | 94,117,881 | +0 | MATCH | — | 191.49 | 187.92 | — | 235.0 MiB | 12.9 → 9.6 |

Columnar zstd -19 breakdown (headers/sequences/qualities concatenated with newlines):

| Column | Reference bytes | Measured bytes | Delta |
|---|---:|---:|---:|
| seq | 28,704,894 | 28,704,894 | +0 |
| qual | 65,304,597 | 65,304,597 | +0 |
| hdr | 108,390 | 108,390 | +0 |

## Signal baselines

| Codec | Bytes | B/sample | bits/sample | Ratio | Enc MB/s 1T | Dec MB/s 1T | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| vbz | 59,830,803 | 0.8659 | 6.927 | 2.31x | 1,023.2 | 1,119.5 | — | — | 511.3 MiB | 10.4 → 10.4 | PASS (sha256) | 0.14 / 0.12 |

## FASTQ baselines

| Codec | Bytes | Ratio | bits/base | Enc MB/s 1T | Dec MB/s 1T | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| columnar-zstd-19 | 94,117,881 | 2.62x | 6.121 | 1.3 | 769.4 | 4.1 | 786.1 | 235.0 MiB | 12.9 → 9.6 | PASS (sha256) | 191.49 / 0.32 |
| zstd-22 | 96,890,094 | 2.55x | 6.301 | 0.9 | 679.5 | 0.8 | — | 944.8 MiB | 24.5 → 9.1 | PASS (sha256) | 289.97 / 0.36 |
| zstd-19 | 98,851,859 | 2.50x | 6.429 | 0.9 | 420.7 | 4.1 | — | 220.3 MiB | 30.1 → 21.0 | PASS (sha256) | 261.67 / 0.59 |
| gzip-9 | 111,431,629 | 2.21x | 7.247 | 4.0 | 286.0 | — | — | 1.4 MiB | 10.3 → 14.7 | PASS (sha256) | 61.96 / 0.86 |
| zstd-3 | 113,685,781 | 2.17x | 7.393 | 250.0 | 978.9 | 731.2 | — | 43.1 MiB | 10.4 → 10.3 | PASS (sha256) | 0.99 / 0.25 |
| zstd-1 | 117,798,039 | 2.09x | 7.661 | 556.1 | 1,168.3 | 1,099.8 | — | 13.0 MiB | 10.4 → 10.4 | PASS (sha256) | 0.44 / 0.21 |

## Specialized baselines — signal (raw int16 samples)

| Codec | Threads | Bytes | B/sample | bits/sample | Ratio | Enc MB/s ST | Dec MB/s ST | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| flac-8 | 1T | 59,259,707 | 0.8576 | 6.861 | 2.33x | 31.4 | 185.4 | — | — | 2.7 MiB | 44.4 → 45.1 | PASS (sha256) | 4.40 / 0.75 |
| zstd-22 | 1T | 71,042,005 | 1.0281 | 8.225 | 1.95x | 0.2 | 445.7 | — | — | 840.6 MiB | 141.9 → 57.5 | PASS (sha256) | 739.57 / 0.31 |
| zstd-19 | 1T | 72,118,275 | 1.0437 | 8.350 | 1.92x | 1.2 | 693.5 | — | — | 224.3 MiB | 31.1 → 29.2 | PASS (sha256) | 115.07 / 0.20 |
| zstd-3 | 1T | 81,450,369 | 1.1788 | 9.430 | 1.70x | 53.6 | 331.7 | — | — | 45.2 MiB | 39.5 → 38.7 | PASS (sha256) | 2.58 / 0.42 |
| bgzf-9 | 1T | 84,730,503 | 1.2262 | 9.810 | 1.63x | 7.3 | 247.3 | — | — | 7.6 MiB | 45.1 → 41.7 | PASS (sha256) | 18.87 / 0.56 |
| gzip-9 | 1T | 85,876,641 | 1.2428 | 9.943 | 1.61x | 6.6 | 234.4 | — | — | 1.4 MiB | 41.7 → 39.5 | PASS (sha256) | 20.89 / 0.59 |

## Specialized baselines — FASTQ

| Codec | Threads | Bytes | Ratio | bits/base | Enc MB/s ST | Dec MB/s ST | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| spring-long-lossless | 1T | 85,078,528 | 2.90x | 5.533 | 3.3 | 4.2 | — | — | 591.2 MiB | 138.1 → 70.3 | PASS (sha256) | 74.24 / 59.09 |
| colord-ont-lossless | 4T / 8T | 90,024,198 | 2.74x | 5.855 | 0.6 | 3.1 | 1.0 | 5.4 | 347.6 MiB | 130.8 → 287.6 | PASS (sha256) | 419.95 / 78.75 |
| bgzf-9 | 1T | 101,482,702 | 2.43x | 6.600 | 11.8 | 462.4 | — | — | 8.4 MiB | 41.9 → 31.1 | PASS (sha256) | 20.98 / 0.53 |

- **Strongest specialized FASTQ baseline:** SPRING 85,078,528 B (5.5330 bits/base, 2.90x). ONTZ default 8M FQZ1 87,700,166 B is +3.1% vs SPRING (but 424 MB/s / 26.5 MiB RSS); FQZ4 (cm) 81,940,062 B CLI (fq-cm experiment 81,940,054 B) is -3.7% vs SPRING; FQZ3 single-block 84,083,787 B CLI (fq-overlap experiment 84,083,779 B) is -1.2% vs SPRING.

## ONTZ / experiment results — signal

| Codec | Bytes | B/sample | bits/sample | Ratio | Enc MB/s 1T | Dec MB/s 1T | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| ontzip-signal-max-64m-bench | 56,113,986 | 0.8121 | 6.497 | 2.46x | 61.2 | 60.2 | 120.5 | 116.3 | 740.9 MiB | clean 00:29 run | PASS (reported) | 2.26 / 2.30 |
| ontzip-signal-max-64m-stream | 56,113,986 | 0.8121 | 6.497 | 2.46x | 60.9 | 62.3 | 61.1 | 64.3 | 198.4 MiB | clean 00:29 run | PASS (sha256) | 2.27 / 2.22 |
| ontzip-signal-max-32m-bench | 56,206,151 | 0.8134 | 6.507 | 2.46x | 61.0 | 59.9 | 233.0 | 223.9 | 813.2 MiB | clean 00:29 run | PASS (reported) | 2.27 / 2.31 |
| ontzip-signal-max-32m-stream | 56,206,151 | 0.8134 | 6.507 | 2.46x | 60.6 | 57.3 | 60.0 | 58.0 | 121.9 MiB | clean 00:29 run | PASS (sha256) | 2.28 / 2.41 |
| ontzip-signal-max-8m-bench | 56,273,581 | 0.8144 | 6.515 | 2.46x | 87.8 | 92.0 | 312.3 | 350.9 | 684.1 MiB | clean 00:29 run | PASS (reported) | 1.57 / 1.50 |
| ontzip-signal-max-8m-stream | 56,273,581 | 0.8144 | 6.515 | 2.46x | 86.9 | 93.8 | 164.4 | 159.1 | 35.7 MiB | clean 00:29 run | PASS (sha256) | 1.59 / 1.47 |
| ontzip-auto-8m-bench | 56,818,260 | 0.8223 | 6.578 | 2.43x | 190.7 | 474.4 | 731.3 | 1,601.2 | 663.0 MiB | clean 00:29 run | PASS (reported) | 0.72 / 0.29 |
| ontzip-auto-8m-stream | 56,818,260 | 0.8223 | 6.578 | 2.43x | 183.1 | 514.1 | 338.7 | 935.0 | 28.1 MiB | clean 00:29 run | PASS (sha256) | 0.75 / 0.27 |
| ontzip-signal-speed-bench | 57,364,988 | 0.8302 | 6.642 | 2.41x | 220.0 | 584.6 | 1,370.0 | 2,634.1 | 737.3 MiB | clean 00:29 run | PASS (reported) | 0.63 / 0.24 |
| ontzip-signal-speed-stream-2m | 57,484,252 | 0.8319 | 6.655 | 2.40x | 215.7 | 679.5 | 933.7 | 3,024.9 | 17.1 MiB | clean 00:29 run | PASS (sha256) | 0.64 / 0.20 |
| ontzip-signal-speed-stream-1m | 57,607,106 | 0.8337 | 6.670 | 2.40x | 212.4 | 694.0 | 899.9 | 3,276.7 | 12.4 MiB | clean 00:29 run | PASS (sha256) | 0.65 / 0.20 |
| ontzip-signal-rice-8m-bench | 58,399,679 | 0.8452 | 6.761 | 2.37x | 146.9 | 256.9 | 564.1 | 950.6 | 695.0 MiB | clean 00:29 run | PASS (reported) | 0.94 / 0.54 |
| ontzip-signal-rice-8m-stream | 58,399,679 | 0.8452 | 6.761 | 2.37x | 144.6 | 271.7 | 270.6 | 495.7 | 28.0 MiB | clean 00:29 run | PASS (sha256) | 0.96 / 0.51 |

## ONTZ / experiment results — FASTQ

| Codec | Bytes | Ratio | bits/base | Enc MB/s 1T | Dec MB/s 1T | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| fq-cm | 81,940,054 | 3.01x | 5.329 | 3.5 | 3.3 | — | — | 1.21 GiB | 7.8 → 6.0 | PASS (sha256) | 69.88 / 74.26 |
| ontzip-fastq-64m-fqz4-bench | 82,311,743 | 3.00x | 5.353 | 3.3 | 2.9 | 3.3 | 2.9 | — | loadavg ~3–10 (Captain low-load run) | PASS (sha256) | 74.42 / 86.12 |
| ontzip-fastq-32m-fqz4-bench | 82,764,716 | 2.98x | 5.383 | 2.6 | 2.1 | — | — | — | Captain CLI / FASTQ D report | PASS (reported) | 96.00 / 117.00 |
| ontzip-fastq-16m-fqz4-bench | 83,059,897 | 2.97x | 5.402 | 1.4 | 2.4 | 5.1 | 4.0 | 3.03 GiB | 46.6 → 46.6 | PASS (reported) | 176.17 / 102.77 |
| fq-overlap-bench | 84,083,779 | 2.93x | 5.468 | 49.6 | 54.5 | — | — | 1.48 GiB | 9.2 → 9.2 | PASS (reported) | 4.97 / 4.52 |
| fq-overlap-stream | 84,083,779 | 2.93x | 5.468 | 48.7 | 52.0 | — | — | 1.25 GiB | 9.2 → 8.5 | PASS (sha256) | 5.07 / 4.74 |
| ontzip-fastq-64m-fqz3-bench | 85,036,759 | 2.90x | 5.530 | 40.4 | 47.4 | 120.0 | 189.9 | 2.34 GiB | 8.9 → 8.9 | PASS (reported) | 6.10 / 5.20 |
| fq-compete-bench | 85,225,679 | 2.89x | 5.543 | 111.3 | 215.6 | — | — | 1.40 GiB | 8.1 → 8.1 | PASS (reported) | 2.21 / 1.14 |
| fq-compete-stream | 85,225,679 | 2.89x | 5.543 | 109.2 | 189.0 | — | — | 1.17 GiB | 8.1 → 8.0 | PASS (sha256) | 2.26 / 1.30 |
| ontzip-fastq-16m-fqz3-bench | 86,521,250 | 2.85x | 5.627 | 44.5 | 67.7 | 127.5 | 227.0 | 1.70 GiB | clean 00:29 run | PASS (reported) | 5.54 / 3.64 |
| ontzip-fastq-16m-fqz3-stream | 86,521,250 | 2.85x | 5.627 | 43.7 | 67.9 | 40.5 | 65.8 | 261.4 MiB | 4.2 → 4.8 | PASS (sha256) | 5.64 / 3.63 |
| ontzip-fastq-8m-bench | 87,700,166 | 2.81x | 5.703 | 161.8 | 387.0 | 586.0 | 1,280.8 | 1.23 GiB | clean 00:29 run | PASS (reported) | 1.52 / 0.64 |
| ontzip-fastq-8m-stream | 87,700,166 | 2.81x | 5.703 | 157.4 | 424.1 | 290.9 | 773.4 | 26.5 MiB | clean 00:29 run | PASS (sha256) | 1.57 / 0.58 |

## Streaming pipe RSS (enc / dec)

| Codec | Corpus | Mode | Threads | Bytes | Enc RSS | Dec RSS | Peak RSS | Enc MB/s | Dec MB/s | Round-trip |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|---|
| bgzf-9 | fastq | pipe | 1 | 101,482,702 | 8.4 MiB | 6.0 MiB | 8.4 MiB | 11.8 | 462.4 | PASS (sha256) |
| colord-ont-lossless | fastq | stream | 4 | 90,024,198 | 219.7 MiB | 347.6 MiB | 347.6 MiB | 0.6 | 3.1 | PASS (sha256) |
| colord-ont-lossless | fastq | stream | 8 | 90,024,196 | 242.1 MiB | 347.7 MiB | 347.7 MiB | 1.0 | 5.4 | PASS (sha256) |
| fq-cm | fastq | pipe | 1 | 81,940,054 | 988.0 MiB | 1.21 GiB | 1.21 GiB | 3.5 | 3.3 | PASS (sha256) |
| fq-compete-stream | fastq | pipe | 1 | 85,225,679 | 1.17 GiB | 798.9 MiB | 1.17 GiB | 109.2 | 189.0 | PASS (sha256) |
| fq-overlap-stream | fastq | pipe | 1 | 84,083,779 | 1.25 GiB | 800.2 MiB | 1.25 GiB | 48.7 | 52.0 | PASS (sha256) |
| gzip-9 | fastq | pipe | 1 | 111,431,629 | 1.4 MiB | 1.2 MiB | 1.4 MiB | 4.0 | 286.0 | PASS (sha256) |
| ontzip-fastq-16m-fqz3-stream | fastq | stream | 1 | 86,521,250 | 261.4 MiB | 120.4 MiB | 261.4 MiB | 43.7 | 67.9 | PASS (sha256) |
| ontzip-fastq-16m-fqz3-stream | fastq | stream | 4 | 86,521,250 | 261.5 MiB | 120.4 MiB | 261.5 MiB | 43.5 | 61.7 | PASS (sha256) |
| ontzip-fastq-16m-fqz3-stream | fastq | stream | 8 | 86,521,250 | 263.6 MiB | 120.4 MiB | 263.6 MiB | 40.5 | 65.8 | PASS (sha256) |
| ontzip-fastq-8m-stream | fastq | stream | 1 | 87,700,166 | 26.5 MiB | 21.5 MiB | 26.5 MiB | 157.4 | 424.1 | PASS (sha256) |
| ontzip-fastq-8m-stream | fastq | stream | 4 | 87,700,166 | 50.9 MiB | 38.9 MiB | 50.9 MiB | 294.1 | 785.4 | PASS (sha256) |
| ontzip-fastq-8m-stream | fastq | stream | 8 | 87,700,166 | 52.9 MiB | 38.9 MiB | 52.9 MiB | 290.9 | 773.4 | PASS (sha256) |
| spring-long-lossless | fastq | stream | 1 | 85,078,528 | 591.0 MiB | 591.2 MiB | 591.2 MiB | 3.3 | 4.2 | PASS (sha256) |
| zstd-1 | fastq | pipe | 1 | 117,798,039 | 13.0 MiB | 5.7 MiB | 13.0 MiB | 556.1 | 1,168.3 | PASS (sha256) |
| zstd-1 | fastq | pipe | 12 | 117,798,039 | 42.9 MiB | — | 42.9 MiB | 1,099.8 | — | not reported |
| zstd-19 | fastq | pipe | 1 | 98,851,859 | 220.3 MiB | 13.1 MiB | 220.3 MiB | 0.9 | 420.7 | PASS (sha256) |
| zstd-19 | fastq | pipe | 12 | 98,851,859 | 912.0 MiB | — | 912.0 MiB | 4.1 | — | not reported |
| zstd-22 | fastq | pipe | 1 | 96,890,094 | 944.8 MiB | 133.1 MiB | 944.8 MiB | 0.9 | 679.5 | PASS (sha256) |
| zstd-22 | fastq | pipe | 12 | 96,890,094 | 928.9 MiB | — | 928.9 MiB | 0.8 | — | not reported |
| zstd-3 | fastq | pipe | 1 | 113,685,781 | 43.1 MiB | 6.5 MiB | 43.1 MiB | 250.0 | 978.9 | PASS (sha256) |
| zstd-3 | fastq | pipe | 12 | 113,685,781 | 165.9 MiB | — | 165.9 MiB | 731.2 | — | not reported |
| ontzip-auto-8m-stream | signal | stream | 1 | 56,818,260 | 24.1 MiB | 28.1 MiB | 28.1 MiB | 183.1 | 514.1 | PASS (sha256) |
| ontzip-auto-8m-stream | signal | stream | 4 | 56,818,260 | 39.8 MiB | 41.0 MiB | 41.0 MiB | 335.6 | 956.6 | PASS (sha256) |
| ontzip-auto-8m-stream | signal | stream | 8 | 56,818,260 | 39.2 MiB | 41.0 MiB | 41.0 MiB | 338.7 | 935.0 | PASS (sha256) |
| ontzip-signal-max-32m-stream | signal | stream | 1 | 56,206,151 | 65.3 MiB | 121.9 MiB | 121.9 MiB | 60.6 | 57.3 | PASS (sha256) |
| ontzip-signal-max-32m-stream | signal | stream | 4 | 56,206,151 | 64.4 MiB | 120.0 MiB | 120.0 MiB | 60.0 | 58.0 | PASS (sha256) |
| ontzip-signal-max-64m-stream | signal | stream | 1 | 56,113,986 | 139.3 MiB | 198.4 MiB | 198.4 MiB | 60.9 | 62.3 | PASS (sha256) |
| ontzip-signal-max-64m-stream | signal | stream | 4 | 56,113,986 | 139.4 MiB | 198.4 MiB | 198.4 MiB | 61.1 | 64.3 | PASS (sha256) |
| ontzip-signal-max-8m-stream | signal | stream | 1 | 56,273,581 | 35.7 MiB | 34.2 MiB | 35.7 MiB | 86.9 | 93.8 | PASS (sha256) |
| ontzip-signal-max-8m-stream | signal | stream | 4 | 56,273,581 | 51.3 MiB | 49.0 MiB | 51.3 MiB | 165.5 | 179.5 | PASS (sha256) |
| ontzip-signal-max-8m-stream | signal | stream | 8 | 56,273,581 | 52.1 MiB | 49.0 MiB | 52.1 MiB | 164.4 | 159.1 | PASS (sha256) |
| ontzip-signal-rice-8m-stream | signal | stream | 1 | 58,399,679 | 23.5 MiB | 28.0 MiB | 28.0 MiB | 144.6 | 271.7 | PASS (sha256) |
| ontzip-signal-rice-8m-stream | signal | stream | 4 | 58,399,679 | 46.8 MiB | 40.4 MiB | 46.8 MiB | 265.2 | 434.7 | PASS (sha256) |
| ontzip-signal-rice-8m-stream | signal | stream | 8 | 58,399,679 | 45.9 MiB | 40.4 MiB | 45.9 MiB | 270.6 | 495.7 | PASS (sha256) |
| ontzip-signal-speed-stream-1m | signal | stream | 1 | 57,607,106 | 11.3 MiB | 12.4 MiB | 12.4 MiB | 212.4 | 694.0 | PASS (sha256) |
| ontzip-signal-speed-stream-1m | signal | stream | 4 | 57,607,106 | 45.8 MiB | 67.6 MiB | 67.6 MiB | 945.2 | 2,931.4 | PASS (sha256) |
| ontzip-signal-speed-stream-1m | signal | stream | 8 | 57,607,106 | 45.4 MiB | 66.8 MiB | 66.8 MiB | 899.9 | 3,276.7 | PASS (sha256) |
| ontzip-signal-speed-stream-2m | signal | stream | 1 | 57,484,252 | 15.1 MiB | 17.1 MiB | 17.1 MiB | 215.7 | 679.5 | PASS (sha256) |
| ontzip-signal-speed-stream-2m | signal | stream | 4 | 57,484,252 | 45.9 MiB | 64.9 MiB | 64.9 MiB | 837.7 | 2,987.8 | PASS (sha256) |
| ontzip-signal-speed-stream-2m | signal | stream | 8 | 57,484,252 | 53.9 MiB | 66.8 MiB | 66.8 MiB | 933.7 | 3,024.9 | PASS (sha256) |
| bgzf-9 | signal_raw | pipe | 1 | 84,730,503 | 7.6 MiB | 6.0 MiB | 7.6 MiB | 7.3 | 247.3 | PASS (sha256) |
| flac-8 | signal_raw | pipe | 1 | 59,259,707 | 2.7 MiB | 2.4 MiB | 2.7 MiB | 31.4 | 185.4 | PASS (sha256) |
| gzip-9 | signal_raw | pipe | 1 | 85,876,641 | 1.4 MiB | 1.2 MiB | 1.4 MiB | 6.6 | 234.4 | PASS (sha256) |
| zstd-19 | signal_raw | pipe | 1 | 72,118,275 | 224.3 MiB | 12.5 MiB | 224.3 MiB | 1.2 | 693.5 | PASS (sha256) |
| zstd-22 | signal_raw | pipe | 1 | 71,042,005 | 840.6 MiB | 133.1 MiB | 840.6 MiB | 0.2 | 445.7 | PASS (sha256) |
| zstd-3 | signal_raw | pipe | 1 | 81,450,369 | 45.2 MiB | 7.2 MiB | 45.2 MiB | 53.6 | 331.7 | PASS (sha256) |

## Reproduce

```sh
export PATH="$HOME/.blood/bin:$PATH"
tools/bench.sh baselines --verify            # all baselines (slow: zstd -19/-22 + columnar)
tools/bench.sh baselines --skip-slow         # quick: VBZ, zstd -1/-3, gzip -9
tools/bench.sh run --name my-codec --corpus signal \
    --enc 'build/mycodec enc -t {threads}' --dec 'build/mycodec dec -t {threads}'
tools/bench.sh stream --name my-codec-stream --corpus signal \
    --enc 'build/mycodec enc --threads {threads} - -' --dec 'build/mycodec dec --threads {threads} - -' --threads 1,4,8
tools/bench.sh native --name ontzip-signal --corpus signal \
    --cmd 'build/ontzip bench --codec signal --threads {threads} {input}'
tools/bench.sh scan --run                    # discover experiments/*/ bench commands
tools/bench.sh leaderboard                   # re-render this file
```

### Exposing a bench command from an experiment

Preferred: add `experiments/<name>/bench.json` with exact commands, e.g.
```json
{"codecs": [
  {"name": "sig-kalman", "corpus": "signal", "mode": "native",
   "cmd": "build/sig_kalman bench --threads {threads} {input}"},
  {"name": "fq-columnar", "corpus": "fastq", "mode": "pipe",
   "enc": "build/fq_columnar enc -t {threads}", "dec": "build/fq_columnar dec -t {threads}"},
  {"name": "fq-compete", "corpus": "fastq", "mode": "native", "stdin": true,
   "cmd": "experiments/fq-compete/fqcompete"}
]}
```
Native bench commands should print JSON or `key=value` lines with keys such as `bytes`/`comp_bytes`, `enc_mb_s`/`enc_mbps`, `dec_mb_s`/`dec_mbps`, `peak_rss_mib`/`peak_rss_bytes`, `roundtrip=true` (or `sha256_ok=true`/`exact=1`). `ontzip bench` output (`container_bytes`, `single_thread`, `multi_thread (N)`, `peak_rss`, `round_trip`) is parsed too. Set `"stdin": true` for a native bench command that reads the raw corpus from stdin. Without a manifest, `scan` probes executables under `experiments/<name>/build/`, `bin/`, `target/`, or the experiment root for a `bench` subcommand, and scripts named `bench.sh`/`bench.py`.

## Builds measured

| Binary | SHA-256 | mtime (UTC) | Used by |
|---|---|---|---|
| `/Users/Timothy/.homebrew/bin/bgzip` | `439cf1d482a11fdec110ffb09a505c25721041e66e750921bf0c35fbfb7796fc` | 2026-12-26T00:17:26Z | bgzf-9 |
| `/Users/Timothy/.homebrew/bin/flac` | `b811dc6bd06dc2d6bace37fc16f5ac96034b0fae14f13c53d5db8879bb832537` | 2026-12-26T00:17:25Z | flac-8 |
| `/Users/Timothy/.homebrew/bin/zstd` | `4828222fa1464ef6b7fa53e2cdcbfdcf1355e1758b462b8beb47db06c5f588ae` | 2026-12-23T19:17:00Z | zstd-19, zstd-22, zstd-3 |
| `/Users/Timothy/ontzip/build/ontzip` | `e13263c6b9a34521157db5d0f97701d33667832f723b61f2efeff666701ca1dd` | 2026-12-26T00:01:49Z | ontzip-fastq-16m-fqz3-stream, ontzip-fastq-64m-fqz3-bench |
| `/Users/Timothy/ontzip/build/ontzip` | `90d3c210ad3eacc3712196db4c14fcb5d2266a4fc9835351a8564254abb95d48` | 2026-12-26T02:49:11Z | ontzip-fastq-16m-fqz4-bench |
| `/Users/Timothy/ontzip/experiments/fq-cm/fq_cm` | `232e79e1e4a5f5266c332dddeae2d976dfb964cdb313f18edc3a1e51c5ef29d6` | 2026-12-25T23:44:28Z | fq-cm |
| `/Users/Timothy/ontzip/experiments/fq-compete/fqcompete` | `41038e7930d47d0040a2823cecf5b3cd08005d4f7ec369d16322beca58f1e6b7` | 2026-12-25T23:03:58Z | fq-compete-bench, fq-compete-stream |
| `/Users/Timothy/ontzip/experiments/fq-overlap/bench/fq-overlap` | `6174c80dd390dbe9e1fb00be48e35ee4e17ce01de828243c5b6ea55fdbca3bd6` | 2026-12-25T23:15:32Z | fq-overlap-bench, fq-overlap-stream |
| `/tmp/ontzip-tools/src/CoLoRd/bin/colord` | `fc67c39032122c014b6241dc13a411b4985d4cb8fb5e1258d9fc2ccb65e9f1b2` | 2026-12-26T00:51:03Z | colord-ont-lossless |
| `/tmp/ontzip-tools/src/Spring/build/spring` | `cf01e2cb495389c3f019b39ee1b4968610ac904789dea22ce82010d7f1e03964` | 2026-12-26T01:24:00Z | spring-long-lossless |
| `/usr/bin/gzip` | `80c36b28a931410775eb7428b82b8116303b5f178efcc6a89d59454630295794` | 2026-11-06T05:22:11Z | gzip-9 |
| `build/ontzip` | `e13263c6b9a34521157db5d0f97701d33667832f723b61f2efeff666701ca1dd` | 2026-12-26T00:01:49Z | ontzip-auto-8m-bench, ontzip-auto-8m-stream, ontzip-fastq-16m-fqz3-bench, ontzip-fastq-8m-bench, ontzip-fastq-8m-stream, ontzip-signal-max-32m-bench, ontzip-signal-max-32m-stream, ontzip-signal-max-64m-bench, ontzip-signal-max-64m-stream, ontzip-signal-max-8m-bench, ontzip-signal-max-8m-stream, ontzip-signal-rice-8m-bench, ontzip-signal-rice-8m-stream, ontzip-signal-speed-bench, ontzip-signal-speed-stream-1m, ontzip-signal-speed-stream-2m |
| `build/ontzip` | `90d3c210ad3eacc3712196db4c14fcb5d2266a4fc9835351a8564254abb95d48` | 2026-12-26T02:49:11Z | ontzip-fastq-32m-fqz4-bench, ontzip-fastq-64m-fqz4-bench |

## Notes

- Reference baseline numbers are from the brief / `docs/BENCHMARKS.md` (measured 2026-12-25). `MATCH` means measured compressed bytes equal the reference exactly; timing/RSS differences are expected under concurrent load and are shown alongside load averages.
- Signal VBZ baseline is computed per ONTR read via `pod5.vbz_compress_signal`; the ONTR per-read header is 54 bytes (16 B read_id + 34 B metadata + 4 B n_samples), not 50 bytes as written in SPEC §3 (16 + 242×54 + 138,195,036 = 138,208,120 B).
- Signal build history: build 22:19 measured 57,007,237 B = 6.6002 bits/sample (4.72% below VBZ; 1T 110.7/139.2, 4T 414.6/493.0 MB/s; pipe enc RSS 42.4 MB per spine); the current build (22:29:32, sha256 `003d84f4…`) measures 56,818,260 B = 6.5783 bits/sample (5.04% below VBZ; 1T ~166-176/381-397, 4T ~668-683/1402-1415 MB/s; pipe RSS ST ~23.6/24.0 MiB, 4T ~39.4-41.3/49.6 MiB enc/dec). The leaderboard rows above reflect the current build.
