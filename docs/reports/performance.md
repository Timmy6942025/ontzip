# Performance report

## Outcome

**Verdict:** The velocity targets are reachable in prototype but not yet in the root spine. Single-thread signal decode is already **520–580 MB/s in-memory** with the dwell codec (56,732,764 B, 6.568 bits/sample) and **642–647 MB/s** with a Rice fast path (59,225,436 B, 6.857 bits/sample, +4.4% size); the current root default is still kalman/SKAL at **81–85 MB/s bench** (22:53 build, load 16.5). Parallel decode reaches **1.94 GB/s at 63.7 MB RSS** (2 MiB blocks, 12 threads, inflight 8, no stdout) and **2.14 GB/s at 84 MB RSS** (8 threads, inflight 12); the **2.5 GB/s at <64 MB** target was not reached in the prototype. The blockers are (a) root `io.blood` caps inflight at 4 for ≤8 MiB blocks, (b) per-block comp+raw buffers make RSS grow ~4 MB per inflight block, and (c) batch-barrier `par_map` + main-thread stdout writes cap scaling at ~35–45% of thread peak. SIMD vectorization of the hot dwell predictor/rANS loop is a **negative result**: predictor-only vectorization is ~1.0x (550–588 vs 549–581 MB/s warm best-of-3), and vectorizing the rANS state update is 0.85x (453–505 MB/s) because the loop is latency-bound on dependent rANS state and scalar L1/L2 gathers, not ALU-bound. SIMD wins big only on gather-free kernels: baseunpack 11.8x, DNA histogram 8.8x, basepack 5.5x, zigzag encode 2.2x.

### Builds profiled

| Build | mtime | size | hash | notes |
|---|---|---|---|---|
| `build/ontzip` | 22:18 | 669,891 B | `46866d9f…` | SFS1 signal default; PMU/alloc/static profile + scaling tables below |
| `build/ontzip` | 22:29 | — | — | dwell default; bench signal 176.2 enc / 395.1 dec single, 680.0 / 1413.6 multi(4), 663.4 MB RSS |
| `build/ontzip` | 22:41 | 719,539 B | `657a58fb…` | kalman default; bench signal 84.1 / 94.8 single, 318.5 / 358.5 multi(4), 685.2 MB RSS |
| `build/ontzip` | 22:45 | 819,011 B | — | kalman default; bench signal 73.8 / 71.5 single, 218.5 / 180.2 multi(4) under load 12.7 |
| `build/ontzip` | 22:53 | 818,995 B | `0671d67867134d1d` | current; HAS_FASTQ=true; selftest 9/9; bench signal 80.9 / 85.1 single, 255.7 / 270.3 multi(4), 672.4 MB RSS under load 16.5; bench fastq slice 150.3 / 304.0 single, 378.2 / 637.4 multi(4), 2.808x, 124.6 MB RSS |

`src/signal/codec.blood` (22:39) dispatches `encode_into → kalman` (SKAL), `encode_dwell_into → dwell`, `decode_into` by magic (kalman/dwell/SFS1). The maintainer's quoted 139.2 MB/s single / 493 MB/s 4-thread does not match the 22:41/22:45/22:53 builds I measured (kalman 80–95 single, 180–270 multi(4) under load 12–16); the 22:29 dwell-default build showed 176/395 single and 680/1414 multi(4). All timings below were taken on a machine with load average 8–18 from sibling crew threads; treat single runs as ±30–50% and prefer best-of-N / interleaved comparisons.

### 1. Spine profiling (22:18 SFS1 build, `blood profile`)

- **PMU, `enc signal` t=1:** wall 1405.65 ms, 16.076B insns, 4.980B cycles, IPC 3.23 (232.7 insns/sample, 72.1 cycles/sample), 336 allocs, 370.7 MiB allocated.
- **PMU, `dec signal` t=1:** wall 991.41 ms, 7.316B insns, 3.822B cycles, IPC 1.91 (105.9 insns/sample, 55.3 cycles/sample), 125 allocs, 223.0 MiB allocated.
- **Delta codec PMU:** enc 6.282B insns / 1.294B cycles (90.9 insns, 18.7 cycles/sample, IPC 4.85); dec 3.819B / 765.03M (55.3 insns, 11.1 cycles/sample, IPC 4.99).
- **Static hot functions:** `encode_body` 9600 B, spills=260, traps=50 (42 `arena_out_of_memory` from `Vec.push` in the hot loop); `decode_body` 3904 B, spills=86, traps=28; `encode_stream` 10256 B, spills=419, traps=35; `decode_stream` 11160 B, spills=472, traps=21; `build_tables` 17 traps.
- **Alloc profile, enc signal:** 349.0 MiB in 101× `Bytes.with_capacity`; 15.6 MiB in 16× res Vec (i16, 1 MiB/block); 4.0 MiB in 16× recip (256 KB/block); 1.0 MiB in 16× counts (64 KB); 512 KiB ×2 freq/cum; 64 KiB esc_vals; 16 KiB overflow; 2.1 KiB states. **Decode:** 206 MiB in 34× `Bytes.with_capacity`; 16 MiB in 16× lut (1 MiB/block); 512 KiB ×2 freq/cum.
- **Predictor microbenchmark** (`experiments/perf-predict`, `perfpred`): `pred_pass` (predictor+ctx+counts) 380.9 ms for 138.2 MB = **5.51 ns/sample**; `pred_decode` (predictor+ctx+pred_round+update+store) 182.5 ms = **2.64 ns/sample**.
- **Sampling profiler unavailable:** `blood profile --lines` fails with `sample_failed: failed to run sample: Operation timed out`; `--sampler=xctrace` fails because only CommandLineTools is installed (`xctrace requires Xcode`). PMU/alloc/static/`--fn --asm` work.
- **fq-columnar profile on slice** (21,600,021 B, 300 records): wall 253.6 ms, 2.955B insns, 841.68M cycles, IPC 3.51, 189 allocs, COMPUTE_BOUND. Static hot: `decode_header_section` 15168 B spills=519 traps=69, `decode_seq_section` 6720 B spills=374 traps=36, `decode_qual_section` 5824 B spills=286 traps=36, `main` 20544 B, `encode_header_section` 15424 B spills=390 traps=31. LoopTrap: decode_header_section 69 bounds, decode_qual_section 36, decode_seq_section 36, encode_header_section 31, encode_qual_rans 25, encode_seq_rans 17.
- **fq-columnar full corpus:** raw 246,637,171 → 86,179,820 B (2.861x, 5.604 bits/base; hdr 90,915, seq 28,136,167, qual 57,952,690), enc 159.2 MB/s, dec 331.6 MB/s, peak RSS 800 MB, exact=1. `parts` decode: hdr 12.97 ms, seq 323.18 ms (763.1 MB/s), qual 329.94 ms (747.5 MB/s). Slice: bench enc 130.0 ms (166 MB/s), dec 58.7 ms (368 MB/s); parts hdr 1.02 ms, seq 27.86 ms, qual 29.83 ms; raw modes (seq-mode 2, qual-mode 1) enc 19.53 ms (parse_structure+header ~15%), dec 1.76 ms; pack2 seq + rans qual enc 68.33 ms, dec 33.17 ms; rans seq + raw qual enc 71.81 ms, dec 27.94 ms → encode split parse+header ~19.5 ms (15%), seq rANS ~51 ms (39%), qual rANS ~59 ms (45%); decode split hdr 2%, seq 47%, qual 51%.
- **fq-compete:** comp 85,247,162 B (2.89x), enc 99.3 MB/s, dec 194.7 MB/s, peak RSS 1.5 GB; slice parts encode_ms=179, lens_ms=0, hdr_ms=0, seq_ms=25, seqmap_ms=9, qual_ms=53, recon_ms=3, total_dec_ms=92.

### 2. Multi-core scaling and <64 MB constant-RAM streaming

Root `src/io.blood` constants: `INFLIGHT_BUDGET=54_525_952`, `PEEK_BYTES=65_536`, `DEFAULT_BLOCK_SIZE=8_388_608`; `initial_inflight = min(threads, 3 if block_size<=8MiB else 1)`; after the first batch `inflight = min(threads, min(max_inf, budget/per_block))` with **`max_inf=4` for ≤8 MiB blocks** (1 for larger). That cap of 4 is the main scaling blocker: 8 and 12 threads plateau at ~3x. RSS with 8 MiB blocks at t≥4 is 54–97 MB (over 64 MB); 2 MiB blocks give 39–60 MB; 1 MiB blocks 15–51 MB.

**1× signal corpus (138,208,120 B), 8 MiB blocks:**

| codec / op | t=1 | t=2 | t=4 | t=8 | t=12 |
|---|---|---|---|---|---|
| signal enc (22:18) | 1.59 s (87 MB/s), RSS 37.1 MB | 0.65 s, 47.6 MB | 0.64 s, 46.8 MB | 0.64 s, 53.3 MB | 0.65 s, 53.3 MB |
| signal dec (22:18 SFS1) | 1.25 s, 27.6 MB | 0.57 s, 45.2 MB | 0.48 s, 55.6 MB | 1.68 s outlier | 0.69 s |
| delta enc | 0.31 s, 15.4 MB | 0.17 s | 0.11 s, 54.4 MB | 0.10 s | 0.11 s |
| delta dec | 0.19 s, 15.3 MB | 0.10 s | 0.06 s, 58.3 MB | 0.06 s | 0.06 s |

**4× ONTR concatenated stream via pipe** (552,832,432 raw bytes, 63 blocks at 8 MiB; producer `/tmp/gen_ontr4.py` writes the 16-byte header once then `memoryview(d)[16:]` ×3):

| block size | t=1 | t=2 | t=4 | t=8 | t=12 |
|---|---|---|---|---|---|
| enc 8 MiB | 5.03 s (110 MB/s), 34.0 MB | 2.67 s, 61.1 MB | 2.67 s (earlier 1.77 s), 60.3 MB | 2.67 s, 61.9 MB | 2.65 s, 58.8 MB |
| enc 2 MiB | 5.06 s, 17.9 MB | — | 2.00 s, 42.9 MB | 2.01 s, 41.4 MB | 2.00 s, 44.6 MB |
| enc 1 MiB | 5.10 s, 17.7 MB | — | 1.78 s, 51.3 MB | 1.78 s, 48.2 MB | 1.76 s, 47.3 MB |
| enc 4 MiB | 5.06 s, 24.4 MB | — | 1.51 s, 70.4 MB | 1.52 s, 71.5 MB | 1.49 s, 73.6 MB |
| dec 8 MiB | 3.94 s (140 MB/s), 31.8 MB | 2.04 s, 44.2 MB | 2.01 s, 57.9 MB | 2.01 s, 57.0 MB | 2.01 s, 58.1 MB |
| dec 2 MiB | 3.87 s, 20.3 MB | — | 1.43 s, 40.2 MB | 1.42 s, 39.0 MB | 1.44 s, 38.7 MB |

Containers: `/tmp/sig4_signal.ontz` 228,018,570 B (63 blocks), `/tmp/sig4_signal_1m.ontz` 232,677,856 B (360 blocks), `/tmp/sig4_signal_2m.ontz` 230,361,144 B (216 blocks).

**4× FASTQ delta via pipe** (986,548,684 raw bytes, producer `/tmp/gen_fq4.py`): 8 MiB blocks enc t=1 3.54 s (279 MB/s) RSS 18.5 MB, t=2 2.06 s, t=4 2.04 s RSS 50.8 MB, t=8 2.05 s, t=12 2.04 s; 2 MiB t=1 3.58 s RSS 7.6 MB, t=4 1.40 s RSS 20.7 MB, t=8 1.49 s, t=12 1.75 s; 1 MiB t=1 3.76 s RSS 8.8 MB, t=4 1.29 s RSS 28.3 MB, t=8 1.32 s RSS 29.5 MB, t=12 1.31 s RSS 32.5 MB. **1× FASTQ delta dec** (8 MiB container `/tmp/fq_delta.ontz` 221,202,753 B): t=1 0.47 s (525 MB/s) RSS 22.3 MB, t=2 0.25 s, t=4 0.17 s RSS 56.2 MB, t=8 0.18 s, t=12 0.17 s; 1 MiB container `/tmp/fq_delta_1m.ontz` (221,216,403 B, 236 blocks): t=1 0.52 s RSS 6.6 MB, t=4 0.13 s RSS 21.2 MB, t=8 0.13 s RSS 18.2 MB, t=12 0.13 s RSS 22.2 MB.

**Bug found:** plain `cat f f f f | ontzip enc --codec signal` fails. `BlockReader.next_block` for `FORMAT_ONTR` assumes a single 16-byte header; it parses the second ONTR header as record metadata, grows the buffer to ~449 MB RSS, writes a truncated container (54,343,249 B), and `info` returns `CodecError.Truncated`. The 4× pipe measurements above use the single-header producer workaround.

**Auto codec:** signal corpus → signal (57,007,237 B at 22:18); FASTQ via pipe → delta fallback (221,202,753 B, 1.115x) because `HAS_FASTQ=false` at 22:18. The 22:53 build has `HAS_FASTQ=true`; integrated fastq on the 21.6 MB slice gives 7,691,075 B (2.808x), 150.3 enc / 304.0 dec single, 378.2 / 637.4 multi(4), 124.6 MB RSS.

### 3. SIMD kernels (`experiments/perf`, `./perf`, best-of-15, 16 MiB buffers except 8 MiB zigzag/residual, 1M symbols rANS)

| kernel | scalar | SIMD / best variant | speedup |
|---|---|---|---|
| zigzag encode | 293,042 ns (28.6 GB/s) | 133,792 ns (62.7 GB/s) | **2.19x** |
| zigzag decode | 132,958 ns | 132,458 ns | 1.00x (both auto-vectorized/memory-bound) |
| residual | 122,708 ns (68.4 GB/s) | 334,583 ns | 0.37x (LLVM auto-vectorizes scalar with `ext.16b` single loads; explicit SIMD loads twice, no i16 shuffle/alignr) |
| residual2 | 165,459 ns | 356,084 ns | 0.46x |
| hist256 | 4,247,459 ns (3.95 GB/s) | unrolled4 3,285,834 ns (5.11 GB/s); unrolled8 3,241,375 ns (5.18 GB/s) | 1.31x |
| hist_dna branchy | 81,010,292 ns (0.21 GB/s) | — | — |
| hist_dna LUT scalar | 15,758,917 ns (1.06 GB/s) | unrolled4 5,456,333 ns (3.07 GB/s) | 2.89x |
| hist_dna SIMD | — | 617,209 ns (27.2 GB/s) u8x32 compare + select_u8(1,0) + wrapping_add, 128 B chunks | **8.8x vs LUT scalar, 131x vs branchy** |
| hist_dna SIMD mask | — | 1,426,625 ns (11.8 GB/s) bitmask+popcount | 0.43x vs select_u8 |
| hist_qual | 5,010,625 ns (3.35 GB/s) | unrolled4 3,400,083 ns (4.93 GB/s) | 1.47x |
| qual_map | 237,833 ns (70.5 GB/s) | 270,292 ns (62.1 GB/s) | 0.88x (scalar auto-vectorized) |
| qual_bucket | 253,041 ns | 292,250 ns | 0.87x |
| basepack | 2,893,083 ns (5.80 GB/s) | 527,417 ns (31.8 GB/s) u8x16 swizzle low-nibble LUT + udot weights [1,4,16,64] + 4 byte stores | **5.49x** |
| baseunpack | 3,197,666 ns (5.25 GB/s) | 271,417 ns (61.8 GB/s) u8x16 swizzle + variable shift + ascii swizzle, 64 bases/iter | **11.78x** |
| crc32c byte scalar | 31,045,833 ns (0.54 GB/s) | slicing-by-16 table 2,569,791 ns (6.53 GB/s) | 12.1x |
| crc32 IEEE (PMULL CLMUL) | — | 175,458 ns (95.6 GB/s) | — |
| xxh64 | — | 1,203,542 ns (13.9 GB/s) | — |
| wyhash | — | 2,084,125 ns (8.05 GB/s) | — |
| rANS encode | 2,397,333 ns (0.87 GB/s) | 3,766,167 ns (0.56 GB/s) | 0.64x |
| rANS decode | 3,873,292 ns (0.54 GB/s = 541 MB/s for 2 MB symbols) | 6,732,667 ns (0.31 GB/s) | 0.58x |

rANS kernel matches the sig-fast variant: 16 contexts × 1024 symbols, 15-bit probability, 32-bit state, 16-bit renorm, reciprocal division; quotient check verified error ≤1 over 32768 frequencies × 34 states. SIMD rANS is slower due to array round-trips, f32 quotient conversion + over/under correction, and spills; branch counts are similar (64 vs 63, 48 vs 48). All verifications pass (`FAILS 0`). Saved summary `/tmp/perf_kernels_best.json`; logs `/tmp/perf_run_{1,2,3}.txt`, `/tmp/perf_kernels_run1.txt`, `run2.txt`.

### 4. Velocity prototypes (`experiments/perf-velocity`, binary `perfvel`)

**Dwell baseline** (copy of sig-dwell: 12-bit rANS, 32 contexts × 256 symbols, 8 chunks/read with independent reset points, packed `fc` u32, `lut_main` [u16;131072] 256 KB, branchless u16 renorm, fixed-point Kalman predictor): bytes=56,732,764, 6.568 bits/sample, enc 183–203 MB/s, dec 523–581 MB/s in-memory, roundtrip=true.

**Rice fast path** (`src/rice.blood`: fixed delta predictor, 8 chunks/read, per-chunk optimal k, 12-bit peek table 12×4096 u32 = 192 KB, BitW encoder): bytes=59,225,436 (6.857 bits/sample, **+4.4% vs dwell**), enc 467–480 MB/s, dec **642–647 MB/s** in-memory, roundtrip=true. Python check: delta Rice per-64K-chunk optimal k = 6.8521 bits/sample (59,182,862 B), H0=6.6853; d2 7.5164, d3 8.2935, avg2 7.0189, avg3 7.2213; 12-bit peek escape 2.43%, 13-bit 1.83%, 14-bit 1.39% (13/14-bit tables not built in Blood; 13-bit doubles table to 384 KB, exceeding 128 KB L1D).

**SIMD predictor/rANS vectorization** (`src/simd_dec.blood`, `src/simd_dec2.blood`; `./perfvel simd`):
- `decode_into_simd`: 8-lane predictor state as 2× i32x4 (`lv`, `sg`, `pr`), scalar rANS `dec_lane` gathers. Roundtrip ok. Best-of-3 warm rounds: scalar 549–581 MB/s vs simd 550–588 MB/s (**~1.0x**; best observed 602 MB/s). Earlier single-shot runs showed 1.05–1.2x, but that was cold-cache ordering bias (scalar ran first).
- `decode_into_simd2`: also vectorizes the rANS state update with u32x4 (`f*(x>>12)+slot-c`, `need`, select renorm, inc). Roundtrip ok. 453–505 MB/s (**0.85x** vs scalar) — vector↔scalar round-trips (`from_array`/`to_array`) around the scalar `lut_main`/`fc_main`/stream gathers cost more than the saved arithmetic.
- Conclusion: the 8-lane dwell loop is latency-bound on the serial rANS state chain and L1/L2 gathers; ALU vectorization does not move it. A real gain would need a different entropy coder with wider state (e.g., 16-lane interleave to hide gather latency) or a table-free/SIMD-friendly code (Rice already gives 647 MB/s).

**Parallel decode prototype** (`src/par.blood`: VEL1 container, per-block CRC32C+XXH64, `read_at` + `par_map` batches, configurable threads/inflight; `./perfvel pack|pdec|pdecq|pdecq_rice`):

- Pack 2 MiB: 54 blocks, 57,080,742 B, enc 164 MB/s. 1 MiB: 90 blocks. Rice 2 MiB: 59,229,084 B, 54 blocks, enc 324 MB/s.
- `pdec` writes raw to stdout; `pdecq` skips stdout write.

| config (2 MiB blocks, dwell) | throughput | RSS |
|---|---|---|
| pdec t=1 inflight=1 | 447 MB/s | 25.2 MB |
| pdec t=1 inflight=4 | 434 MB/s | 44.9 MB |
| pdec t=2 inflight=2 | 724 MB/s | 32.1 MB |
| pdec t=4 inflight=4 | 651 MB/s | 48.7 MB |
| pdec t=8 inflight=4 | 759 MB/s | 52.2 MB |
| pdec t=8 inflight=8 | 1254 MB/s | 70.2 MB |
| pdec t=12 inflight=8 | 1164 MB/s | 66.5 MB |
| pdec t=12 inflight=12 | 1559 MB/s | 92.4 MB |
| pdecq t=1 inflight=1 | 466 MB/s | 26.9 MB |
| pdecq t=4 inflight=4 | 1258 MB/s | 47.0 MB |
| pdecq t=8 inflight=8 | 1614 MB/s | 71.5 MB |
| pdecq t=12 inflight=12 | 1943 MB/s | 85.4 MB |
| pdecq t=8 inflight=10 (later sweep, load ~14) | 2088 MB/s | 80.0 MB |
| pdecq t=8 inflight=12 | 2135 MB/s | 84.2 MB |
| pdecq t=12 inflight=8 | 1936 MB/s | **63.7 MB** |
| pdecq t=8 inflight=6 | 1681 MB/s | 58.2 MB |
| pdecq t=4 inflight=6 | 1592 MB/s | 57.6 MB |
| pdec (stdout /dev/null) t=8 inflight=6 | 1515 MB/s | 59.3 MB |
| pdec (stdout /dev/null) t=8 inflight=8 | 1599 MB/s | 67.4 MB |
| pdec (stdout /dev/null) t=12 inflight=6 | 1518 MB/s | 62.0 MB |
| pdec (stdout /dev/null) t=12 inflight=8 | 1422 MB/s | 70.7 MB |

1 MiB blocks: pdec t=1 426 MB/s RSS 24.6 MB; t=4 inflight=4 873 MB/s RSS 36.3 MB; t=8 inflight=8 1193 MB/s RSS 55.9 MB; t=12 inflight=8 1029 MB/s RSS 48.1 MB; t=12 inflight=12 1356 MB/s RSS 66.5 MB. pdecq 1 MiB: t=8 inflight=8 1555 MB/s RSS 48.2 MB; t=8 inflight=10 1825 MB/s RSS 63.9 MB; t=12 inflight=8 1809 MB/s RSS 47.9 MB; t=12 inflight=12 1711 MB/s RSS 63.1 MB.

Rice parallel (interleaved with dwell, load ~14.7): pdecq_rice t=8 inflight=8 1405–1613 MB/s RSS 64.5–69.7 MB; t=12 inflight=8 1316–1574 MB/s RSS 63.8–71.8 MB; dwell same runs 967–1251 MB/s. Rice is ~20–30% faster in parallel at +4.4% size, but RSS sits at the 64 MB edge.

**Tradeoff vs size (signal corpus, 138,208,120 B):**

| codec | container bytes | bits/sample | enc MB/s | dec MB/s (in-memory) | notes |
|---|---|---|---|---|---|
| kalman/SKAL (root default 22:53) | 56,376,557 | 6.528 | 81–152 | 85–127 | 2.452x; slowest decode |
| dwell (sig-dwell / perf-velocity) | 56,732,764 | 6.568 | 183–203 | 523–581 | +0.63% vs kalman, 4–6x faster decode |
| Rice fast path | 59,225,436 | 6.857 | 467–480 | 642–647 | +4.4% vs dwell, +15–20% decode, 3–4x faster encode |
| VBZ baseline | 59,830,803 | 6.928 | — | — | 0.8659 B/sample |

### 5. Bottlenecks and recommendations

1. **Make dwell (or Rice) the signal default.** Current root default kalman is 56,376,557 B but 81–127 MB/s decode; dwell is 56,732,764 B (+0.63%) at 523–581 MB/s in-memory (395–523 MB/s bench), and Rice is 59,225,436 B (+4.4% vs dwell) at 642–647 MB/s decode and 467–480 MB/s encode. The 22:29 dwell-default build already showed 176/395 single and 680/1414 multi(4) in bench. This single switch is the largest velocity win available.
2. **Raise the inflight cap in `src/io.blood`.** `max_inf=4` for ≤8 MiB blocks caps 8/12-thread scaling at ~3x. With 2 MiB blocks, inflight 8 gives 1.94 GB/s at 63.7 MB RSS (pdecq) and inflight 10–12 gives 2.09–2.14 GB/s at 80–84 MB; the 54.5 MB budget allows ~26 2 MiB blocks. Set `max_inf` to 8–12 for blocks ≤2 MiB and keep 4 for 8 MiB, or scale `max_inf` from `INFLIGHT_BUDGET / per_block`.
3. **Cut per-block memory to stay under 64 MB at inflight 8–12.** Each inflight block holds comp (~1.7–2 MB) + raw (2 MB) until the batch barrier; RSS ≈ 15 MB base + 4 MB × inflight. Reuse a pool of `inflight` comp/raw buffers across batches (avoid `Bytes.with_capacity` per block), and write each block's raw output as soon as it is decoded instead of holding all inflight raw buffers until batch end. This should bring inflight 10–12 at 2 MiB under 64 MB and unlock ~2.1–2.5 GB/s.
4. **Remove the batch barrier / main-thread stdout bottleneck.** `par_map` per batch waits for the slowest block, and `pdec` (stdout write) is ~20–25% slower than `pdecq` (1254 vs 1614 MB/s at t=8 inflight=8). A persistent worker pool with a work queue and ordered output writer (or double-buffered batches) would recover the ~40–50% efficiency loss.
5. **FASTQ:** integrated fastq (22:53) on the slice is 150.3/304.0 single, 378.2/637.4 multi(4), 2.808x, 124.6 MB RSS; fq-columnar experiment is 166/368 single on the slice and 2.861x full corpus (86,179,820 B), fq-compete 2.89x at 99/195 MB/s. The integrated codec is close to fq-columnar on ratio; the remaining decode gap is the header section (69 bounds traps, 519 spills) and qual rANS (~51% of decode). The maintainer's quoted 373–389 MB/s single-thread FASTQ decode was not reproduced on the 22:53 build (304 MB/s on slice under load 16.5).
6. **Fix the 4× ONTR concat bug** in `BlockReader.next_block` (FORMAT_ONTR must not re-parse the 16-byte header on subsequent blocks) so `cat f f f f | ontzip enc` works without the Python producer.
7. **Do not spend more time on SIMD for the dwell 8-lane loop.** Predictor vectorization ~1.0x, rANS vectorization 0.85x. If more single-thread decode is needed, either widen interleave (16 lanes to hide gather latency) or use Rice (647 MB/s) / a SIMD-friendly code. SIMD is worth it for basepack/baseunpack/DNA histogram/zigzag encode, and CRC32C via PMULL (95.6 GB/s) vs slicing-by-16 (6.53 GB/s).

### 6. Failed / rejected experiments

- **SIMD residual / residual2** (0.37x / 0.46x): LLVM auto-vectorizes the scalar loop with `ext.16b` single loads; explicit std.simd loads twice and there is no i16 shuffle/alignr.
- **SIMD qual_map / qual_bucket** (0.88x / 0.87x): scalar auto-vectorized.
- **SIMD rANS encode/decode kernels** (0.64x / 0.58x): array round-trips, f32 quotient conversion + over/under correction, spills; branch counts similar.
- **SIMD dwell predictor update** (~1.0x) and **SIMD rANS state update** (0.85x): latency-bound on dependent rANS state and scalar gathers; vector↔scalar round-trips dominate.
- **Rice 13/14-bit peek tables**: only Python escape-rate check (1.83% / 1.39% vs 2.43%); not built in Blood because the 13-bit table is 384 KB (exceeds 128 KB L1D) and escapes are only 2.4%.
- **fq-compete**: 2.89x but 99/195 MB/s and 1.5 GB RSS; rejected vs fq-columnar (2.861x, 159/332 MB/s, 800 MB RSS).
- **4× plain ONTR concat via pipe**: fails (see bug above); workaround producer script used.
- **`blood profile --lines` / `--sampler=xctrace`**: unavailable in this environment (sample timeout / no Xcode).

### 7. Commands and files

```bash
export PATH="$HOME/.blood/bin:$PATH"
# SIMD kernels
cd ~/ontzip/experiments/perf && blood build && ./perf
# Predictor microbench
cd ~/ontzip/experiments/perf-predict && blood build --release -o perfpred && ./perfpred
# Velocity prototypes
cd ~/ontzip/experiments/perf-velocity && blood build --release -o perfvel
./perfvel dwell|rice|both|simd [ontr]
./perfvel pack|packrice <ontr> <out> [block_size]
./perfvel pdec|pdecq|pdec_rice|pdecq_rice <container> [threads] [inflight]
./perfvel sdec <container>
# Root spine
cd ~/ontzip
./build/ontzip bench --codec signal --block-size 8388608 --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec fastq --block-size 8388608 --threads 4 /tmp/fq_slice.fastq
./build/ontzip selftest
# 4x streaming via pipe (single-header producer)
python3 /tmp/gen_ontr4.py | ./build/ontzip enc --codec signal --block-size 2097152 --threads 8 /dev/stdin /tmp/out.ontz
```

Files: `experiments/perf/{package.blood,src/kernels.blood,perf}`, `experiments/perf-predict/{package.blood,src/main.blood,perfpred}`, `experiments/perf-velocity/{package.blood,src/{codec,rans,predictor,tables,rice,par,main,codec_tests,probe,simd_dec,simd_dec2}.blood,perfvel}`. Containers in `/tmp`: `vel2m.ontz` (57,080,742 B, 54 blocks), `vel1m.ontz` (90 blocks), `velrice2m.ontz` (59,229,084 B, 54 blocks), `sig4_signal*.ontz`, `fq_delta*.ontz`, `sig_cur.ontz`, `rice.bin`. No root files were modified.

### 8. Phase 3 follow-up: root signal-speed decode, checksums, pipeline, patch

Root build at 00:00: `build/ontzip` 1,183,123 B (sha256 prefix `db2c3fa32c0dd7d4`); signal-speed SFSH rANS container 57,364,988 B (2.409x) at 8M blocks; 1M 57,607,106 B (90 blocks), 2M 57,484,252 B (54 blocks), 4M 57,409,149 B (29 blocks). All numbers below on `corpora/signal_subset.ontr` (138,208,120 raw bytes, sha256 `b647f6ca…`), instrumented copy in `/tmp/ontzip-p3`, clean patched copy in `/tmp/ontzip-clean`.

**Root decode overhead breakdown (signal-speed, 2M blocks):**

| path | read | codec decode | comp CRC32C | raw CRC32C | XXH64 | write | total | throughput |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 1T devnull | 3–5 ms | 165–174 ms (87%) | 4 ms (2%) | 9–10 ms (5%) | 9–10 ms (5%) | 0 | 193–199 ms | 691–704 MB/s |
| 1T pipe | 3–5 ms | 165–174 ms | 4 ms | 9–10 ms | 9–10 ms | 17–18 ms | 211–215 ms | 644–658 MB/s |
| 8T devnull | 3–4 ms | 175–214 ms (sum) | 4–6 ms | 9–10 ms | 9–10 ms | 0 | 41–48 ms wall | 2.9–3.4 GB/s |
| 8T pipe (root) | 3–4 ms | 175–214 ms (sum) | 4–6 ms | 9–10 ms | 9–10 ms | 18 ms seq | 58–63 ms wall | 2.2–2.4 GB/s |

- Codec decode is 87% of 1T time; checksums are ~12% (comp CRC 2%, raw CRC 5%, XXH64 5%). At 8T, sequential stdout write (18 ms) is ~30% of wall time in the root non-pipelined path.
- Bench path (`decode_container_bytes` / `decode_container_parallel` → `decode_block_slice`) uses `ontzip.checksum.crc32c` (std.hash, 6.1–6.6 GB/s), not PMULL; bench breakdown: comp_crc 6.5 GB/s, raw_crc 6.4 GB/s, xxh 13.8–14.1 GB/s. Streaming path (`decode_block_slice_hw`) uses `CrcHw.crc32c_hw` (PMULL, 13.9–15.6 GB/s). Switching bench single-thread decode to PMULL raised bench dec 623 → 665–673 MB/s (+7–8%) in A/B; multi-thread bench noisy (2M 8T root 2662 vs hw 2139 best-of-5; 8M 8T root 2509 vs hw 3038). Making `decode_block_slice`/`decode_block`/`decode_container_bytes` require `CrcHw` breaks 26 tests in `tests/verify_container_tests.blood` (no `CrcHw` provided); use `_hw` variants for bench instead.

**Checksum implementations (`experiments/perf-checksum`, 16 MiB buffer, 8 iters, 1T):**

| impl | MB/s | notes |
|---|---:|---|
| `std.hash.crc32c` | 6,102–6,627 | pure Blood 4-way slicing-by-8 + slicing-by-16; `otool` grep for `crc32c[bdhwx]` found none (only string literals) — no ARMv8 `crc32cx` |
| old slicing-by-8 (`experiments/spine/checksum.blood`) | 2,402–2,597 | 2.4–2.6× slower than std.hash |
| PMULL folding (`src/checksum_hw.c`, `vmull_p64`) | 13,851–15,598 | 2.1–2.6× std.hash, 5.4–6.0× slicing-by-8; already used by `decode_block_slice_hw`; correctness verified vs std.hash on 16 MiB random data |
| `std.hash.xxh64` | 13,585–14,372 | |
| C XXH64 2× unroll | 24,456–25,832 | |
| C XXH64 4× unroll | 24,606–27,052 | |
| pure-Blood XXH64 2× unroll | 24,455–25,166 | 1.75–1.85× std.hash; verified lengths 0,1,7,31,33,2,100,003,16MiB; shipped in patch |

- 8T aggregate: std.hash.crc32c 26.9–44.5 GB/s; PMULL 76.7–87.8 GB/s. Hardware `crc32cx` single-stream measured by spine at 6.46 GB/s (latency-bound, no better than std.hash).
- XXH64 u2 end-to-end A/B: 1T 2M devnull 681→702 MB/s (+3.1%), pipe 639→654 (+2.3%); 8T 2M devnull 2871→2911 (+1.4%), pipe 2590→2612 (+0.8%); `xxh_ms` 9–10 → 5 ms.

**Pipeline tuning (8T streaming decode, 138,208,120 raw bytes):**

- Root baseline (00:00): 1M devnull 3.10–3.32 GB/s at 72.9–73.4 MB RSS; 1M pipe 2.34–2.38 GB/s at 62.5–72.5 MB; 2M devnull 2.89–3.12 GB/s at 71.6–73.4 MB; 2M pipe 2.21–2.31 GB/s at 62.0–66.7 MB. Root's `threads >= 4` branch ignores `threads` and uses `min(max_inf, budget/per_block)`; max_inf 1M=14/2M=10 ran inflight 10–13 → 72–75 MB RSS.
- Inflight sweep (non-pipelined pooled): 1M inf 7/8/9/10/11 → 2.55/2.76/2.73/2.79/2.81 GB/s best at RSS 45/48/55/58/65 MB; 2M inf 6/7/8/9 → 2.83/2.83/2.67/2.78 GB/s at 53/59/63/64 MB.
- Buffer pooling alone (non-pipelined, `decode_block_slice_hw_into` + raw pool): 8T 2M devnull 3.33 GB/s at 58–63 MB, pipe 2.37 GB/s at 52 MB; 1M devnull 3.08 at 56–61 MB, pipe 2.23 at 50–55 MB.
- Pipelined-batch variant (fork `par_map_dynamic` + main writes previous batch): pipe 2.71–2.84 GB/s but RSS 73–77 MB (two batches of raw buffers live) — rejected for RSS.
- Channel pipeline (fork decoder + `for_n_unordered(batch_len, inflight)` + `Channel` cap 4 + in-order writer + raw pool + `decode_block_slice_hw_into` + first-error preservation + `read_seq`): 1T 702–704 MB/s devnull / 654–658 pipe at 10.7–14.7 MB; 4T 2.64–3.03 GB/s devnull / 2.36–2.74 pipe at 48–62 MB; 8T 1M 2.95 GB/s devnull at 56.8–64.1 MB / 2.60 GB/s pipe at 50.6–53.1 MB; 8T 2M 2.92 GB/s devnull at 52.6–61.1 MB / 2.64 GB/s pipe at 51.1–60.9 MB; 4M/8M 8T devnull 1.70/1.73 GB/s at 45–52/60 MB.
- Best config: 2M blocks, inflight 8, channel cap 4, raw pool → 8T pipe 2.64 GB/s at 51–61 MB and devnull 2.92 GB/s at 53–61 MB, meeting ≥2.5 GB/s at <64 MB. 1M inf=10 gives 2.60 GB/s pipe at 50.6–53.1 MB and 2.95 GB/s devnull at 56.8–64.1 MB (RSS touches 64.1 MB in one run; 2M is safer).

**Patch handed to spine (`docs/perf-phase3/`):**

- `io.blood.patch` (222 lines): adds `decode_block_slice_hw_into` (in `io.blood`, no `container.blood` change), raw buffer pool `Shared<Mutex<Vec<Bytes>>>`, channel pipeline in `decode_stream`, caps initial 1M/2M=8, 4M/8M=3; max 1M=10, 2M=8, 4M=3, 8M=3.
- `checksum.blood.patch` (114 lines): pure-Blood 2× unrolled `xxh64_u2` with full tail/short-length handling; routes one-shot `xxh64` to it (`Xxh64` streaming struct still delegates to std.hash).
- `README.md`: before/after table, checksum table, commands, optional bench `_hw` variant note.
- Verified in `/tmp/ontzip-clean`: `blood check` ok, `blood lint` 0 findings, `selftest` 9/9, `blood test` 114/117 (3 failures are `tests/pod5_tests.blood` needing `corpora/chrom_acc_576.pod5`, absent from the /tmp copy), sha256 matches `b647f6ca…` for 1M/2M signal-speed containers, delta/fastq/store round-trips verified, corrupted payload → `ChecksumMismatch`, corrupted header → `Invalid`.

## PR

None. No commits, no pull requests; all work is in `experiments/perf/`, `experiments/perf-predict/`, `experiments/perf-velocity/`, and `experiments/perf-checksum/` in the working tree, plus the Phase 3 handoff patches in `docs/perf-phase3/`.

## Needs

Nothing blocking. For the maintainer to decide:
- Whether to apply the Phase 3 handoff patches (`handoffs/perf-phase3/io.blood.patch`, `checksum.blood.patch`) to root `src/io.blood` and `src/checksum.blood`; both are spine-owned edits I did not make. The patches are verified in `/tmp/ontzip-clean` (check, lint, selftest 9/9, sha256 match, error paths) and give 8T 2M pipe 2.64 GB/s at 51–61 MB RSS (root 2.31 GB/s at 66.7 MB) and devnull 2.92 GB/s at 53–61 MB (root 3.12 GB/s at 71.6 MB).
- Whether to switch the root signal default from kalman to dwell (or Rice); root-owned edit I did not make.
- Whether the 4× ONTR concat bug and the `heavy_hint` offset bug from the red-team report should be routed to the spine owner (they affect streaming and RSS measurements).
- Note: all timings were taken while sibling crew threads kept load average at 4–18; re-measure on a quiet machine before treating the 2.5 GB/s target as missed or met. The patch trades ~6–11% devnull throughput at 8T for 12–20 MB lower RSS and +9–14% pipe throughput.

## Cost

Single agent session on the local M4 Pro device; no cloud machines, no paid API spend, no downloads. CPU time was dominated by repeated release builds and benchmark sweeps under load 4–18 from sibling threads. No root files were touched; all edits are in `experiments/perf*` and `/tmp` copies, with patches in the maintainer's artifacts handoff folder.

## Lesson

- SIMD pays off on gather-free, branch-free kernels (baseunpack 11.8x, DNA histogram 8.8x, basepack 5.5x, zigzag encode 2.2x) and on CRC32C via PMULL (13.9–15.6 GB/s 1T, 76.7–87.8 GB/s 8T vs 6.1–6.6 GB/s std.hash slicing-by-16). It does not pay off on gather/latency-bound entropy decode: the dwell 8-lane loop is bound by the dependent rANS state chain and L1/L2 table gathers, so predictor vectorization is ~1.0x and rANS vectorization 0.85x. Measure with best-of-N warm rounds; single-shot A/B runs are biased by cache/ordering.
- LLVM auto-vectorizes simple scalar loops (residual, qual_map, zigzag decode), so check the asm before hand-writing SIMD; explicit std.simd can be slower when it doubles loads or lacks shuffle/alignr.
- The biggest velocity lever is codec choice, not micro-optimization: dwell is +0.63% size vs kalman for 4–6x decode speed, and Rice is +4.4% vs dwell for another ~15–20% decode and 3–4x encode.
- Root signal-speed decode is 87% codec decode at 1T; checksums are ~12% (comp CRC 2%, raw CRC 5%, XXH64 5%). At 8T the sequential stdout write (18 ms) is ~30% of wall time, so overlapping write with decode via a channel pipeline is the main 8T lever, and cutting inflight from 10–13 to 8 is the main RSS lever.
- `std.hash.crc32c` is pure-Blood slicing-by-16 with no ARMv8 `crc32cx`; PMULL folding in `src/checksum_hw.c` is 2.1–2.6× faster and already used by the streaming path, but the bench path still calls std.hash. `std.hash.xxh64` is 13.6–14.4 GB/s; a pure-Blood 2× unrolled XXH64 reaches 24.5–25.2 GB/s (+1.4–3.1% end-to-end).
- Parallel decode scaling is limited by inflight caps, per-block comp+raw RSS (~4 MB per inflight block), batch barriers, and main-thread stdout writes — not by single-thread decode alone. Channel pipeline + raw pool + caps 1M=10/2M=8/4M=3/8M=3 reaches 2.64 GB/s pipe at 51–61 MB RSS with 2M blocks (2.92 GB/s devnull at 53–61 MB).
- Streaming 4× ONTR via plain `cat` is broken by header re-parsing in `BlockReader.next_block`; use the single-header producer until fixed.
