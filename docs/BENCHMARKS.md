# ONTZ Benchmarks

All numbers measured on Apple M4 Pro (12 cores, 24 GB RAM, macOS arm64), Blood v0.0.23.
Every row names the command that produced it. Decompression verification is in-memory (no temp
files). Wave 1 leaderboard locked 2026-12-25 22:25 UTC; **final results locked 2026-12-26
14:30 UTC** (`build/ontzip` 1,282,819 B, sha256 `2da1d505…`; `make linux` 1,692,240 B, sha256
`f71b453c…`).

## Corpus

- Signal: `corpora/signal_subset.ontr` — 242 reads, 69,097,518 samples, 138,195,036 raw sample
  bytes (ONTR file 138,208,120 B; 54 B per-read metadata: 16 B read_id + 34 B metadata + 4 B
  `n_samples`). Every 4th read of `corpora/chrom_acc_576.pod5` (966 reads / 282,753,070 samples /
  245,311,232 B POD5).
- FASTQ: `corpora/gm24631_271.fastq.gz` — 3,886 reads, 123,012,560 bases, 246,637,171 raw bytes,
  111,565,984 gzip bytes. Coverage ~0.04x, no read overlap.

## Signal baselines

| Codec | Bytes | B/sample | bits/sample | Ratio | Enc MB/s | Dec MB/s | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| Raw int16 | 138,195,036 | 2.0000 | 16.000 | 1.00x | — | — | — | — |
| POD5 VBZ (sum of `pod5.vbz_compress_signal`) | 59,830,803 | 0.8659 | 6.927 | 2.31x | 1,023.2 (harness) | 1,119.5 (harness) | 511.3 MiB (Python) | PASS (sha256) |
| Delta+zigzag order-0 entropy (bound) | — | 0.8371 | 6.697 | 2.39x | — | — | — | — |
| Oracle dwell-mean segmentation H0 (bound, k=3.0) | — | 0.7714 | 6.171 | 2.59x | — | — | — | — |
| Causal floor (Signal D analysis) | — | ~0.82–0.83 | ~6.55–6.62 | ~2.4x | — | — | — | — |
| Noise floor at σ = 12.5 (`0.5·log2(2πeσ²)`) | — | ~0.71 | ~5.7 | ~2.8x | — | — | — | — |

Commands: `~/.local/ontzip-venv/bin/python tools/analyze_signal.py corpora/chrom_acc_576.pod5`
(full file); `./tools/sig_explore corpora/signal_subset.ontr` (delta bound);
`./tools/sig_explore2 corpora/signal_subset.ontr` (oracle dwell-mean);
`experiments/sig-fast/tools/predict4` and `model2_15` (causal floor);
`tools/bench.sh baselines --skip-slow` (VBZ harness row).

Full POD5 file: 245,311,232 B for 282,753,070 samples = 0.8676 B/sample; VBZ sum = 244,780,185 B
(0.8657 B/sample, 6.926 bits/sample). VBZ is already near the order-0 entropy of first differences
(6.70 bits/sample).

## FASTQ baselines

| Codec | Bytes | Ratio vs raw | bits/base | Enc time | Dec time | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---|
| gzip (original .fastq.gz) | 111,565,984 | 2.21x | 7.247 | — | — | — | — |
| gzip -9 | 111,431,629 | 2.21x | 7.247 | 47.4 s (ref) / 61.96 s wall | 0.86 s | 1.4 MiB | PASS (sha256) |
| zstd -1 | 117,798,039 | 2.09x | 7.661 | 0.42 s (ref) / 0.44 s wall | 0.21 s | 13.0 MiB | PASS (sha256) |
| zstd -3 | 113,685,781 | 2.17x | 7.393 | 0.91 s (ref) / 0.99 s wall | 0.25 s | 43.1 MiB | PASS (sha256) |
| zstd -19 | 98,851,859 | 2.49x | 6.428 | 142.4 s | — | 235.3 MB | — |
| zstd --ultra -22 | 96,890,094 | 2.55x | 6.301 | 244 s | — | 1.01 GB | — |
| Columnar split + zstd -19 | 94,117,881 | 2.62x | 6.120 | — | — | — | — |
| FASTQ entropy floor (bound) | ~85.9–86.0 MB | ~2.87x | ~5.59 | — | — | — | — |

Commands:
```
gzip -dc corpora/gm24631_271.fastq.gz | /usr/bin/time -l zstd -19 -T1 -c | wc -c
gzip -dc corpora/gm24631_271.fastq.gz | /usr/bin/time -l zstd --ultra -22 -T1 -c | wc -c
gzip -dc corpora/gm24631_271.fastq.gz | /usr/bin/time -l gzip -9 -c | wc -c
tools/bench.sh baselines --verify        # harness: gzip-9, zstd-1, zstd-3, VBZ MATCH
```
Columnar split = seq 28,704,894 + qual 65,304,597 + hdr 108,390 B. Harness single-thread speeds
(raw bytes / wall s): gzip-9 enc 4.0 / dec 286.0 MB/s; zstd-3 enc 250.0 / dec 978.9 MB/s; zstd-1
enc 556.1 / dec 1,168.3 MB/s. zstd-19, zstd-22, and columnar-zstd-19 were NOT RUN in the harness
(slow); their byte counts are from the reference runs above.

## Specialized baselines (measured 2026-12-26)

Domain-specific compressors on the same corpora, all PASS SHA-256 round-trip and independently
re-verified by the verification thread (`handoffs/bench/specialized_baselines.md`,
`handoffs/verification/specialized_results.json`). Wall times were measured under heavy shared
load (loadavg 30–288); CPU times and byte counts are the reliable figures.

### Signal — raw int16 samples (138,195,036 B, 69,097,518 samples)

| Codec | Bytes | B/sample | bits/sample | Ratio | Enc MB/s (wall) | Dec MB/s (wall) | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| **FLAC 1.5.0 `-8`** | **59,259,707** | **0.8576** | **6.8610** | **2.33x** | 31.4 | 185.4 | 2.7 MiB | PASS (sha256) |
| zstd 1.6.0 `-19 -T1` | 72,118,275 | 1.0437 | 8.3497 | 1.92x | 1.2 | 693.5 | 224.3 MiB | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` | 71,042,005 | 1.0281 | 8.2251 | 1.95x | 0.2 | 445.7 | 840.6 MiB | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` | 84,730,503 | 1.2262 | 9.8100 | 1.63x | 7.3 | 247.3 | 7.6 MiB | PASS (sha256) |
| gzip 487.40.2 `-9` | 85,876,641 | 1.2428 | 9.9427 | 1.61x | 6.6 | 234.4 | 1.4 MiB | PASS (sha256) |
| zstd 1.6.0 `-3 -T1` (context) | 81,450,369 | 1.1788 | 9.4302 | 1.70x | 53.6 | 331.7 | 45.2 MiB | PASS (sha256) |

Commands: `tools/bench.sh run --corpus signal_raw --threads 1 --category specialized` with
`flac -8 --force-raw-format --endian=little --sign=signed --channels=1 --bps=16 --sample-rate=5000 -c -`,
`zstd -19 -T1 -c -`, `zstd --ultra -22 -T1 -c -`, `bgzip -l 9 -c`, `gzip -9 -c` (raw int16
extracted in memory from `signal_subset.ontr`; no decompressed file written to disk).

- FLAC `-8` is the strongest specialized signal baseline: 59,259,707 B = 6.8610 bits/sample =
  2.33x, 0.95% smaller than VBZ (59,830,803 B). FLAC sample rate is STREAMINFO metadata only
  (4000 vs 5000 gives identical size).
- ONTZ comparisons: SCM1 56,071,332 B is **5.38% below FLAC -8** (6.28% below VBZ); SEDG 8M
  56,273,581 B is 5.04% below; `signal-speed` 57,364,988 B is 3.2% below; `auto` 8M 56,818,260 B
  is 4.1% below; `signal-rice` 58,399,679 B is 1.45% below; SCM1 64M 56,113,986 B is 5.3% below.
- zstd `--ultra -22` is required for level 22 (without `--ultra` zstd silently clamps to 19 and
  emits the 72,118,275 B stream); zstd -22 is 19.9% larger than FLAC -8; BGZF/gzip are ~43%
  larger.

### FASTQ — `corpora/gm24631_271.fastq.gz` (246,637,171 raw B, 123,012,560 bases)

| Codec | Threads | Bytes | B/base | bits/base | Ratio | Enc MB/s (wall) | Dec MB/s (wall) | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **SPRING arm64 `-c -l -g`** | 1 | **85,078,528** | **0.6916** | **5.5330** | **2.90x** | 3.3 | 4.2 | 591 MiB | PASS (sha256) |
| CoLoRd 1.2.1 `-q org -p memory` | 4 | 90,024,198 | 0.7318 | 5.8546 | 2.74x | 0.6 | 3.1 | 347.6 MiB | PASS (sha256) |
| CoLoRd 1.2.1 `-q org -p memory` | 8 | 90,024,196 | 0.7318 | 5.8546 | 2.74x | 1.0 | 5.4 | 347.7 MiB | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` | 1 | 101,482,702 | 0.8250 | 6.5998 | 2.43x | 11.8 | 462.4 | 8.4 MiB | PASS (sha256) |

Commands: `tools/bench.sh stream --corpus fastq --category specialized` with
`spring-arm64 -c -i corpora/gm24631_271.fastq.gz -o archive.spring -g -l -t 1 -w ...`,
`colord-arm64 compress-ont -q org -p memory -t {4,8} corpora/gm24631_271.fastq.gz archive.colord`,
`bgzip -l 9 -c` (gzip/zstd FASTQ baselines are in the table above).

- SPRING is the strongest specialized FASTQ baseline: 85,078,528 B = 5.5330 bits/base = 2.90x,
  matching the independent verification thread's 1T measurement exactly.
- Honest ONTZ comparison: default 8 MiB FQZ1 87,700,166 B is **+3.1% vs SPRING** (but 424 MB/s
  1T / 26.5 MB RSS vs SPRING 4.2 MB/s / 591 MiB); FQZ4 (cm) single-block 81,940,062 B is
  **-3.7% vs SPRING** (64 MiB container 82,311,743 B is -3.3%); FQZ3 single-block 84,083,787 B
  is -1.2% vs SPRING.
- CoLoRd lossless quality requires `-q org` (default `-q 4-avg` is lossy and was not used);
  independent 1T default `-p balanced` measured 90,024,178 B (18 B smaller; same 5.8546
  bits/base). CoLoRd uses multiple threads internally even at `-t 1`.
- SPRING RSS differs between the harness stream run (591.0/591.2 MiB) and independent
  verification (337.9/355.2 MiB); bytes, ratio, CPU times and round-trip agree. gzip compressed
  SHA-256 is non-deterministic (Apple gzip writes MTIME when stdin is a pipe); size and decoded
  SHA-256 match.
- Aligned reads (BAM/CRAM): **N/A** — no aligned BAM corpus exists in the repo and ONTZ has no
  BAM support; CRAM v3.1/BAM baselines are deferred. BGZF (the BAM container compression layer)
  is measured above.

## Final signal leaderboard (locked 2026-12-26 14:30 UTC)

| Rank | Codec / mode | Bytes | B/sample | bits/sample | vs VBZ | Ratio | Enc MB/s | Dec MB/s | Peak RSS | Round-trip |
|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 1 | **SCM1 single-block** (integrated-signal, conformance) | **56,071,340** | **0.8115** | **6.4918** | **−6.28%** | **2.4649x** | 64.5–65.3 | 56.0–65.7 | 418–533 MB | PASS 9/9, rank 1 |
| 2 | SCM1 64M (2 blocks, `--codec signal`) | 56,113,986 | 0.8121 | 6.4968 | −6.21% | 2.463x | 60.6 (1T) / 108.9 (4T) | 51.1 (1T) / 111.6 (4T) | 737.7 MB (bench) | OK |
| 3 | SCM1 32M (4 blocks, `--codec signal`) | 56,206,151 | 0.8134 | 6.5075 | −6.06% | 2.459x | 60.4 / 175.3 | 51.8 / 199.0 | 810.4 MB (bench) | OK |
| 4 | **SEDG 8M** (16 blocks, `--codec signal` default) | **56,273,581** | **0.8144** | **6.5152** | **−5.95%** | **2.456x** | 86.0 (1T) / 289.7 (4T) | 90.1 (1T) / 258.4 (4T) | 685.2 MB (bench); 51.9/58.6 MB streaming 4T | OK, SHA-256 matches |
| 5 | SEDG single-block experiment (`sig-edge`) | 56,221,896 | 0.8137 | 6.5093 | −5.95% | 2.458x | 92.8 | 100.0 | 410.7 MB | PASS 9/9 |
| 6 | SLVL levels single-block experiment (`sig-levels`) | 56,229,696 | 0.8138 | 6.5102 | −6.02% | 2.46x | 84.2 | 72.6 | 499.4 MB | PASS 9/9 |
| 7 | SLVL levels 64M (2 blocks, `--codec signal-levels`) | 56,250,698 | 0.8141 | 6.5120 | −5.98% | 2.457x | 63.7 / 141.3 | 69.3 / 137.5 | 770.2 MB (bench) | OK |
| 8 | SLVL levels 8M (16 blocks, `--codec signal-levels`) | 56,655,076 | 0.8199 | 6.5591 | −5.31% | 2.439x | 61.5 / 252.3 | 70.9 / 198.0 | 707.2 MB (bench) | OK |
| 9 | SKAL kalman experiment (`sig-kalman`, legacy decode) | 56,266,923 | 0.8143 | 6.514 | −5.96% | 2.46x | 94.5 | 108.0 | 411.6 MB | PASS 9/9 |
| 10 | **SDW1 dwell** (`--codec auto` default / `signal-fast`) | **56,818,260** | **0.8223** | **6.5783** | **−5.04%** | **2.432x** | 154.6 (1T) / 382.0 (4T) | 363.6 (1T) / 1002.7 (4T) bench; 485.4 / 1681.5 spine; ~642 MB/s 1T locked streaming | 666.4 MB (bench); 59.6 MB conformance | OK, SHA-256 matches |
| 11 | SFST rice (`--codec signal-rice`) | 58,399,679 | 0.8452 | 6.7614 | −2.39% | 2.367x | 114.6 / 499.8 | 179.1 / 826.4 | 689.9 MB (bench) | OK |
| 12 | SFSH rANS compact (`--codec signal-speed`) | 57,364,988 | 0.8302 | 6.6420 | −4.12% | 2.409x | 170.2 / 530.8 | 495.1 / 876.1 (bench); 602.4 (1T) / 2103.6 (4T) report; 704 MB/s 1T / 2.64–2.92 GB/s 8T streaming (2 MiB) | 674.4 MB (bench); 33.5 MB 1T / 52.6–61.1 MB 8T streaming | OK, SHA-256 matches |
| 13 | SFSH Rice (`--codec signal-speed-rice`) | 58,911,689 | 0.8526 | 6.8207 | −1.54% | 2.346x | 379.1 / 1288.0 | 475.4 / 1641.0 (bench); 704.0 (1T) / 2383.9 (4T) report | 676.2 MB (bench) | OK |
| 14 | Signal D rANS experiment (`sig-fast`) | 56,854,889 | 0.8228 | 6.5826 | −4.97% | 2.431x | 140.7 | 161.1 | 538.6 MB | true |
| 15 | Signal D Rice experiment (`sig-fast`) | 58,415,428 | 0.8454 | 6.7632 | −2.37% | 2.366x | 155.2 | 279.3 | 461.7 MB | true |
| 16 | ONTZ DELTA fallback | 73,281,262 | 1.0608 | 8.484 | +22.5% | 1.886x | 136.3 / 672.7 | 299.4 / 632.7 | 585.3 MB (bench) | OK |
| 17 | ONTZ STORE | 138,209,256 | 2.0002 | 16.002 | +131% | 1.000x | 753.9 / 528.4 | 500.8 / 578.3 | 565.2 MB (bench) | OK |

Commands:
```sh
./build/ontzip bench --codec signal --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal --block-size 32M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal --block-size 64M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec auto --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal-fast --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal-rice --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal-levels --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal-levels --block-size 64M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal-speed --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal-speed-rice --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip enc --codec signal --block-size 8M --threads 4 corpora/signal_subset.ontr /tmp/sig8.ontz
./build/ontzip info /tmp/sig8.ontz
./build/ontzip dec --threads 4 /tmp/sig8.ontz - | sha256sum   # b647f6ca… matches corpus
tools/conformance.sh --experiment integrated-signal           # 56,071,340 B, 6.492 b/s, rank 1
tools/conformance.sh --experiment sig-edge
tools/conformance.sh --experiment sig-levels
tools/conformance.sh --experiment sig-kalman
tools/conformance.sh --experiment sig-dwell
tools/conformance.sh --experiment sig-speed
```
- `--codec signal` / `--signal-mode max` dispatches to **SEDG** for blocks < 24 MiB and **SCM1**
  for blocks ≥ 24 MiB (`SCM_MIN_BLOCK = 25165824`). Payload magic verified: 8M container starts
  `SEDG`, 64M container starts `SCM1`. `--codec signal-edge` / `--signal-mode edge` selects SEDG;
  `--codec signal-scm` / `--signal-mode scm` selects SCM1.
- `--codec auto` on ONTR = `signal-fast` (dwell `SDW1`): 56,818,260 B = 6.5783 bits/sample =
  5.04% below VBZ; conformance `integrated-cli-auto-4t` 56,818,260 B, enc 322.0 / dec 884.6 MB/s,
  RSS 59.6 MB, 9/9 PASS; 1T decode ~642 MB/s (locked; bench 485.4, streaming 553 measured here).
- SCM1 single-block payload 56,071,332 B (experiment bench) / 56,071,340 B (conformance adds
  8 B length prefix) = 0.8115 B/sample = 6.4918 bits/sample = 2.4649x = 6.28% below VBZ.
- SEDG 8M: 16 blocks, 56,273,581 B, payload 56,272,509 B, ratio 2.456x; first block seq=0
  offset=16 raw=8,870,376 comp=3,629,421 crc=505f1555; footer valid. 64M: 2 blocks, 56,113,986 B,
  payload 56,113,810 B, ratio 2.463x.
- SFSH speed modes: `signal-speed` 57,364,988 B (6.642 bits/sample, 2.409x) at 1T dec 602.4 MB/s
  bench / 658–704 MB/s streaming (perf patch: 2 MiB blocks 704 MB/s devnull, 658 MB/s pipe), 4T
  2103.6 MB/s bench / 2.64 GB/s devnull streaming, 8T 2.64–2.92 GB/s at 2 MiB blocks (3.46 GB/s
  devnull observed under lower load); `signal-speed-rice` 58,911,689 B (6.821 bits/sample,
  2.346x) at 1T dec 704.0 MB/s, 4T 2383.9 MB/s. Streaming RSS 1T 33.5 MB (8 MiB), 8T 2 MiB
  52.6–61.1 MB devnull / 51.1–60.9 MB pipe (1 MiB 56.8–64.1 MB devnull / 50.6–53.1 MB pipe).
- Hardware CRC32C (`src/checksum_hw.c`, 4-way PMULL/PCLMUL): 14.1 GB/s from Blood (15.7 GB/s
  standalone) vs 6.3 GB/s `std.hash`; ~4–5% end-to-end streaming decode gain. `bench --breakdown`
  on `signal-speed`: `codec_decode` 777.0 MB/s, `comp_crc32c` 6323.9 MB/s, `raw_crc32c`
  6278.8 MB/s, `raw_xxh64` 13555.1 MB/s.
- Streaming decode (`dec --threads 8` on `signal-speed` containers, perf patch applied to
  `src/io.blood` + `src/checksum.blood`): 2 MiB devnull 2.92 GB/s at 52.6–61.1 MB RSS, pipe
  2.64 GB/s at 51.1–60.9 MB; 1 MiB devnull 2.95 GB/s at 56.8–64.1 MB, pipe 2.60 GB/s at
  50.6–53.1 MB; 1T 2 MiB 704 MB/s devnull / 658 MB/s pipe at 13.6–14.7 MB; 4T 2 MiB 2.64 GB/s
  devnull / 2.36 GB/s pipe at 49.6–62.1 MB; 4M/8M 8T devnull 1.70/1.73 GB/s at 45–52/60 MB.
  The patch trades ~6–11% devnull throughput at 8T for 12–20 MB lower RSS and +9–14% pipe
  throughput (channel pipeline + raw-buffer pool + initial_inflight 1M/2M = 8, 4M/8M = 3;
  max_inflight 1M = 10, 2M = 8, 4M/8M = 3; pure-Blood `xxh64_u2` ~24.5 GB/s vs `std.hash`
  ~13.6–14.4 GB/s). All measured streaming RSS values are ≤ 64.1 MB (61.1 MiB); 2 MiB is the
  recommended fast config.
- Signal D experiment single-block rANS 56,854,889 B = 0.8228 B/sample = 6.5826 bits/sample =
  4.97% below VBZ; Rice 58,415,428 B = 6.7632 bits/sample = 2.37% below VBZ.

## Final FASTQ leaderboard (locked 2026-12-26 14:30 UTC)

| Rank | Codec / mode | Bytes | Ratio vs raw | bits/base | vs zstd -19 | vs gzip -9 | Enc MB/s | Dec MB/s | Peak RSS | Round-trip |
|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 1 | **fq-cm** (experiment binary) | **81,940,054** | **3.010x** | **5.3289** | **−17.11%** | **−26.47%** | 4.0 | 3.3 | 1.29 GB | PASS 12/12, rank 1 |
| 2 | **FQZ4 (cm) single-block** (integrated-fastq) | **81,940,062** | **3.010x** | **5.3289** | **−17.11%** | **−26.47%** | 3.5* (3.3–4.0) | 3.4* (3.3) | 1.44 GB | PASS 12/12, rank 2 |
| 3 | FQZ4 64M (4 blocks, `--codec fastq`) | 82,311,743 | 2.996x | 5.3531 | −16.73% | −26.13% | 3.31 | 2.86 | — | OK, SHA-256 matches |
| 4 | FQZ4 32M (8 blocks, `--codec fastq`) | 82,764,716 | 2.980x | 5.383 | −16.27% | −25.73% | 2.6 | 2.1 | — | OK, SHA-256 matches |
| 5 | FQZ4 16M (15 blocks, `--codec fastq`) | 83,059,897 | 2.969x | 5.402 | −15.98% | −25.46% | 1.4 / 5.1 (4T) | 2.4 / 4.0 (4T) | 3.03 GiB (bench) | OK, SHA-256 matches |
| 6 | **FQZ3 single-block** (integrated-fastq, fallback) | **84,083,787** | **2.93x** | **5.468** | **−14.9%** | **−24.5%** | 44.5* (48–56) | 52.4* | 1.29 GB | PASS 12/12 |
| 7 | FQZ3 64M (4 blocks, old build) | 85,036,759 | 2.900x | 5.530 | −14.0% | −23.7% | 38.9 / 73.5 | 54.9 / 146.7 | 2385.0 MB (bench) | OK |
| 8 | FQZ3 32M (8 blocks, old build) | 85,690,004 | 2.878x | 5.573 | −13.3% | −23.1% | 37.3 / 73.0 | 60.2 / 144.3 | 1950.1 MB (bench) | OK |
| 9 | FQZ3 16M (15 blocks, old build) | 86,521,250 | 2.851x | 5.627 | −12.5% | −22.4% | 34.3 / 68.4 | 62.0 / 156.2 | 1688.5 MB (bench); 274 MB streaming | OK |
| 10 | fq-compete FQZ2 (integrated decode-only) | 85,225,679 | 2.893x | 5.543 | −13.8% | −23.5% | 114–119 | 214–236 | 1.26 GB | PASS 12/12 |
| 11 | **FQZ1 8M default** (30 blocks, `--codec fastq`/`auto`) | **87,700,166** | **2.812x** | **5.703** | **−11.3%** | **−21.3%** | 158.1 (1T) / 500.9 (4T) | 362.0 (1T) / 657.3 (4T) bench; 424.1 (1T) / 785.4 (4T) clean harness; 308 (1T) / 578 (4T) locked streaming; 374.8 / 615.6 conformance | 1230.5 MB (bench); 26.5–58.9 MB streaming | OK, SHA-256 matches |
| 12 | fq-columnar FQZ1 single-block experiment | 86,179,820 | 2.862x | 5.605 | −12.8% | −22.7% | 156–168 | 373–389 | 800 MB (in-memory) / 548 MB (conformance) | PASS 12/12 |
| 13 | fq-dict prototype (not integrated) | 90,563,210 | 2.72x | 5.890 | −8.4% | −18.7% | 47.5* | 55.7* | 1.02 GB | PASS 12/12 |
| 14 | zstd --ultra -22 | 96,890,094 | 2.55x | 6.301 | −2.0% | −13.1% | — | — | 1.01 GB | — |
| 15 | zstd -19 | 98,851,859 | 2.49x | 6.428 | — | −11.3% | — | — | 235.3 MB | — |
| 16 | gzip -9 | 111,431,629 | 2.21x | 7.247 | +12.7% | — | 4.0 | 286.0 | 1.4 MiB | PASS (sha256) |
| 17 | ONTZ DELTA fallback | 221,202,753 | 1.115x | 14.385 | +123.8% | +98.5% | 160.0 / 584.6 | 289.9 / 679.5 | 1400.9 MB (bench) | OK |

Commands:
```sh
gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-cm/fq_cm encode | experiments/fq-cm/fq_cm decode | shasum -a 256
tools/conformance.sh --experiment fq-cm
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 8M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 16M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 32M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 64M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip enc --codec fastq --block-size 8M --threads 4 - /tmp/fq8.ontz
./build/ontzip info /tmp/fq8.ontz
./build/ontzip dec --threads 4 /tmp/fq8.ontz - | shasum -a 256   # 417e1b94… matches corpus
tools/conformance.sh --experiment fq-overlap
tools/conformance.sh --experiment fq-compete
tools/conformance.sh --experiment fq-columnar
```
- Dispatch: `--codec fastq` / `auto` uses **FQZ1** for blocks < 16 MiB (default 8 MiB streaming
  path) and **FQZ4** (cm) for blocks ≥ 16 MiB (`OVL_THRESHOLD = 16_777_216`) on template-header
  inputs, with FQZ3/columnar fallback for non-template/non-conforming inputs. Payload magic
  verified: 8M container starts `FQZ1`, 16M container starts `FQZ4`; FQZ3 remains decodable and
  is the fallback path. FQZ2 (`fq-compete`) remains decodable but is no longer emitted.
- FQZ4 (cm) single-block breakdown: headers 95,263 + sequence 25,872,482 (1.6826 b/base) +
  quality 55,972,279 (3.6401 b/qual) + 30 B framing = 81,940,054 B (experiment binary);
  integrated-fastq 81,940,062 B includes the 8 B raw_len prefix. 16M 83,059,897 B (15 blocks,
  bench 1T 1.4/2.4, 4T 5.1/4.0 MB/s, 3.03 GiB RSS at loadavg 46.6); 32M 82,764,716 B (8 blocks,
  enc 96 s / dec 117 s 1T); 64M 82,311,743 B (4 blocks, enc 74.4 s = 3.31 MB/s, dec 86.1 s =
  2.86 MB/s, SHA-256 exact). Speed 3.3–4.0 MB/s, RSS 1.29–1.44 GB.
- FQZ3 single-block breakdown (fallback/decode): hdr 99,756 + len 10,422 + seq 27,363,137
  (1.7795 b/base) + qual 56,610,436 (3.6816 b/qual) + 48 B header = 84,083,787 B (experiment
  84,083,779 B). FQZ3 at 8 MiB loses 122,831 B vs FQZ1 (87,830,174 vs 87,707,343 codec bytes)
  and is slower (54/61 vs 154/343 MB/s) with higher RSS; FQZ3 16M/32M/64M rows (86,521,250 /
  85,690,004 / 85,036,759 B) are from the pre-FQZ4 build and remain as fallback reference.
- FQZ1 8M: 30 blocks, 87,700,166 B, payload 87,698,198 B, ratio 2.812x; first block seq=0
  offset=16 raw=8,507,689 comp=3,026,492 crc=d3b7c375; footer valid. Single-block experiment
  86,179,820 B = 5.6046 bits/base = 12.8% below zstd -19 = 22.8% below gzip -9; breakdown
  hdr 90,915 + seq 28,136,167 + qual 57,952,690 + 48 B. Streaming 1T dec 308 MB/s, 4T 578 MB/s
  (locked; clean harness 424.1 / 785.4 MB/s), RSS 26.5–58.9 MB; conformance 1T 374.8 / 4T
  615.6 MB/s, 26.9 / 58.9 MB.
- fq-cm / FQZ4: experiment binary 81,940,054 B = 5.3289 bits/base = 17.11% below zstd -19,
  15.43% below zstd -22, 26.47% below gzip -9, 3.7% below SPRING; enc 4.0 / dec 3.3 MB/s, RSS
  1.29 GB, 12/12 PASS, rank 1. Integrated as FQZ4 (`src/fastq/cm_*.blood`): 81,940,062 B
  (8 B prefix), enc 3.5* / dec 3.4* MB/s, RSS 1.44 GB, 12/12 PASS, rank 2. < 80 MB not reached
  (best 81.94 MB; causal floor ~82.0–82.14 MB). FQZ4 hardening (4 trap classes fixed in
  `cm_codec.blood` + `cm_smix.blood`; malformed input fails `CodecError.Invalid { reason:
  "fastq cm" }`; 6 regression tests in `tests/fastq_cm_tests.blood`) leaves bytes unchanged:
  81,940,062 B integrated / 81,940,054 B experiment; 64M CLI 82,311,743 B; conformance `fq-cm`
  + `integrated-fastq` PASS 12/12; FQZ4 payload fuzz 1,455/1,455 clean_fail, 0 traps.
- fq-compete: 85,225,679 B = 5.543 bits/base = 13.8% below zstd -19; breakdown hdr 99,756 +
  len 10,422 + seq 28,097,662 (1.8273 b/base) + qual 57,017,811 (3.7080 b/qual); conformance
  109.7 / 207.1 MB/s, 1.26 GB, 12/12 PASS.

## Phase 2/3 targets and floor analysis (honest accounting)

User's Phase 2 targets: **signal < 45 MB / < 5.2 bits/sample; FASTQ < 80 MB**. Both are **not
reached**; the measured floors on this corpus are above the targets.

### Signal

| Bound / result | bits/sample | Bytes | MB |
|---|---:|---:|---:|
| Target | 5.2000 | 44,913,386 | 44.91 |
| Free segmentation + free sigma (held-out) | 5.1693 | 44,648,224 | 44.65 |
| Free segmentation + free sigma q=0.5 (in-sample) | 5.1146 | 44,175,771 | 44.18 |
| Free segmentation + 8-bucket sigma side info (held-out) | **5.4547** | **47,113,278** | **47.11** |
| Free segmentation + sigma + len + delta level (held-out) | 6.8301 | 58,992,870 | 58.99 |
| Explicit dwell decomposition (range) | 6.73–6.83 | 58.1–59.0 MB | — |
| **Best causal codec: SCM1** | **6.4918** | **56,071,332** | **56.07** |
| SEDG 8M container | 6.5152 | 56,273,581 | 56.27 |
| POD5 VBZ baseline | 6.9271 | 59,830,803 | 59.83 |

- The free-side-info noise floor is 5.11–5.17 bits/sample (44.2–44.6 MB), just below 45 MB, but
  it gives the decoder oracle dwell segmentation, levels, slopes, and per-dwell sigma for free.
  Paying only for the per-dwell sigma bucket (8 buckets, 0.2854 bits/sample) raises the cost to
  **5.4547 bits/sample = 47.11 MB**, already above the 45 MB target. Paying for the dwell
  structure (lengths 0.4545 bits/sample, steps 0.9209 bits/sample) gives ~6.73–6.83 bits/sample
  (58.1–59.0 MB).
- Best causal codec SCM1 is 6.4918 bits/sample (56,071,332 B), ~1.29 bits/sample (~11.2 MB) above
  the 5.2 target and within ~0.04 bits/sample of the best causal floor measured across Signals
  A/B/D/E/F. The gap is the dwell/step structure cost, not the noise.
- Rejected ideas with numbers: edge mask + jump delta best causal 6.6079 (T=30, W=8); edge split
  on Kalman residuals 6.5138–6.5170 vs direct 6.5045; multi-tap LPC AR2/AR4 6.6192/6.6179
  (LPC1–4 57.33–57.53 MB); bit-plane split 6.5267 / 56,629,139 B; per-read MAD 6.6135–6.8167
  (per-read Rice 6.8256, per-read rANS 6.6236, read-MAD context 6.5488 vs 6.5469); ADC mod-4/8/16
  comb KL 0.037, causal gain 0.0045–0.0133 bits/sample, table overhead +634 KB over 16 blocks;
  AR(1) 6.5055–6.5290; detrending no gain; context mixing 56,631,361 B; adaptive 56,816,705 B;
  larger contexts 56.15–56.31 MB; pb=12/14 worse net; GSF 6.60–6.63; two-pass explicit dwell
  7.66 bits/sample.

### FASTQ

| Bound / result | bits/base | Bytes | MB |
|---|---:|---:|---:|
| Target | 5.2027 | 80,000,000 | 80.00 |
| Measured causal floor (brotli seq + mixed qual + hdr + len) | 5.3417 | 82,138,269 | 82.14 |
| **Best codec: FQZ4 (cm) single-block** | **5.3289** | **81,940,062** | **81.94** |
| fq-cm experiment binary | 5.3289 | 81,940,054 | 81.94 |
| FQZ4 64M container | 5.3531 | 82,311,743 | 82.31 |
| FQZ3 single-block (fallback) | 5.468 | 84,083,787 | 84.08 |
| SPRING arm64 (specialized baseline) | 5.5330 | 85,078,528 | 85.08 |
| fq-compete FQZ2 | 5.543 | 85,225,679 | 85.23 |
| FQZ1 single-block | 5.605 | 86,179,820 | 86.18 |
| FQZ1 8M container (default) | 5.703 | 87,700,166 | 87.70 |
| zstd -19 | 6.428 | 98,851,859 | 98.85 |
| gzip -9 | 7.247 | 111,431,629 | 111.43 |

- Measured causal floor: brotli `-q 11 --large_window=30` sequence 26,052,719 B (1.6943 bits/base)
  + validated context-mixed quality 3.6418 bits/qual (55,998,623 B) + header floor 78,575 B +
  lengths 8,352 B = **82,138,269 B = 82.14 MB**, 2.14 MB above 80 MB. Static-model floor is
  ~85.0–85.2 MB. FQZ4's adaptive coder beats the held-out estimate: sequence 25,872,482 B
  (1.6826 b/base, 180,237 B below brotli) + quality 55,972,279 B (3.6401 b/qual, 26,344 B below
  the held-out estimate) + headers 95,263 B + 30 B framing = 81,940,054 B, 198,215 B below the
  82.14 MB estimate; the causal floor is therefore ~82.0–82.14 MB.
- Reaching 80 MB with the brotli sequence would require quality ≤ 3.5028 bits/qual (best causal
  3.6401; bidirectional bound 3.1415 is not causally achievable by tested schemes); with the
  mixed quality it would require sequence ≤ 1.5593 bits/base (best measured 1.6826). < 80 MB is
  not reached: best 81.94 MB, 1.94 MB above 80 MB.
- Overlap is dead at 0.04x coverage: exact matches ≥ 30 bp cover 8.18% of bases; mismatch-tolerant
  14.13% at ~75–80% identity; FASTQ E measured LZ best −48,151 B vs order-8 (8 MiB) / −86,283 B
  (16 MiB) and +399,479 B worse than order-10; canonical k=21 distinct 79.6%, De Bruijn unitig
  bound 2.61 bits/base; RC adds only ~0.1–0.2 MB.
- Quality: order-2 held-out 3.7134 bits/qual; best single context `prev1,prev2,base,hp8` 3.6801;
  context mixing (p1,p2,p_bh,p3,p5) 3.6418; homopolymer-conditioned deltas 3.860–3.874 lose; RLE
  loses (bases 1.9234, quals 3.7326); position quartiles lose.
- Sequence: order-8 held-out 1.8170; order-10 held-out 1.7634 (27.116 MB); brotli 1.6943; xz -9e
  1.7486; zstd -19 1.8260 (no newlines).

### Phase 3 speed targets

- Signal ≥ 500 MB/s single-thread decode: **met** by `signal-speed` (SFSH rANS): 602.4 MB/s bench
  1T, 658–704 MB/s streaming 1T (2 MiB blocks: 704 MB/s devnull, 658 MB/s pipe), 612–704 MB/s
  range; `signal-speed-rice` 704.0 MB/s 1T. High-compression modes are slower: SCM1 56–66 MB/s,
  SEDG 90–100 MB/s, dwell 364–485 MB/s.
- Signal ≥ 2.5 GB/s parallel decode: **met** by `signal-speed` at 8T: bench 2.49–3.46 GB/s
  (2492.5 MB/s measured, earlier 2651/3107); streaming with the perf patch at 2 MiB blocks:
  2.92 GB/s devnull at 52.6–61.1 MB RSS and 2.64 GB/s pipe at 51.1–60.9 MB (1 MiB: 2.95 GB/s
  devnull at 56.8–64.1 MB, 2.60 GB/s pipe at 50.6–53.1 MB; 3.46 GB/s devnull observed under
  lower load); 4T 2 MiB 2.64 GB/s devnull / 2.36 GB/s pipe; 4M/8M 8T devnull 1.70/1.73 GB/s.
  All measured streaming RSS values are ≤ 64.1 MB (61.1 MiB).
- FASTQ ≥ 300–600 MB/s single-thread decode: FQZ1 8M default 1T dec 308–375 MB/s (bench 362.0,
  clean harness 424.1, conformance 374.8), 4T 578–646 MB/s (clean harness 785.4); FQZ3
  single-block 48–56 MB/s; FQZ4 3.3–4.0 MB/s.
- Hardware CRC32C 14.1 GB/s from Blood (15.7 GB/s standalone); ~4–5% streaming decode gain;
  pure-Blood `xxh64_u2` ~24.5 GB/s vs `std.hash` ~13.6–14.4 GB/s.

## Notes

- MB/s = raw input bytes / wall seconds (decimal MB); single thread unless noted (1T/4T/8T).
- Peak RSS from `/usr/bin/time -l` (macOS) or `std.perf` / `ru_maxrss`; `bench` peak RSS is
  in-memory (holds raw + encoded + decoded), streaming RSS is from `enc`/`dec` pipes.
- Round-trip = SHA-256(raw) == SHA-256(decoded) and byte-exact comparison.
- Machine load was high during measurements (load average 5–18 on 12 cores); timings are
  best-of-3/5 or single-run and vary ~10–20% run to run.
- Conformance leaderboard (`~/.capy/artifacts/captain-ontzip/handoffs/conformance/leaderboard.md`,
  2026-12-26T00:17Z): signal rank 1 `integrated-signal` 56,071,340 B (6.492 b/s, 9/9 PASS);
  FASTQ rank 1 `fq-cm` 81,940,054 B (5.329 b/base, 12/12 PASS), rank 2 `integrated-fastq`
  81,940,062 B (FQZ4, 5.329 b/base, 12/12 PASS), rank 3 `fq-overlap` 84,083,779 B.
- Specialized baselines (FLAC -8, zstd -19/-22 raw int16, BGZF, gzip -9, SPRING, CoLoRd) are in
  the section above and in `handoffs/bench/specialized_baselines.md`; all PASS SHA-256 and were
  independently re-verified (`handoffs/verification/specialized_results.json`).
- Red-team status (final build): all previously reported traps fixed and verified — 3 signal
  codecs (SFSH rANS freq table, SLVL freq sum + metadata, SDW1 bounds), 4 FQZ4 (cm) trap
  classes (header/length bounds, SMix capacity + `total`/`n` validation, varint bounds and
  shift >= 64 guard; 6 regression tests in `tests/fastq_cm_tests.blood`), and the
  `--codec auto` ONTR false positive (validates ONTR prefix, falls back to generic
  DELTA/STORE; `auto_fake_ontr.bin` 48 -> 142 B delta=1, byte-exact round-trip; regression
  test in `tests/container_tests.blood`). Root tests 129/129, selftest 9/9. Case suite 627
  checks: 410 ok, 181 clean_fail, 36 accepted_invalid, 0 traps, 0 wrong_roundtrip; payload fuzz
  on final build: all signal codecs (SEDG/edge, SCM1, SFSH rANS, SFSH rice, SLVL, SDW1, SFST
  rice, SKAL) 0 traps, FQZ1/FQZ3 0 traps, FQZ4 1,455/1,455 clean_fail 0 traps; container fuzz
  quick 1,470 cases (1,176 clean_fail, 294 timeout at 5 s cap, 0 traps); 36 accepted_invalid
  documented (4 signal ONTR edge, 10 FASTQ non-template/qual edge, 22 container info/raw_len
  edge).
