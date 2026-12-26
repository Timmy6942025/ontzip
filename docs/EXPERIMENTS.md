# ONTZ Experiment Ledger

Status: final ledger (2026-12-26 14:30 UTC). Every hypothesis gets an ID, the exact command that
measured it, exact bytes / bits per sample (or per base) / MB/s where available, and a verdict.
Failed and rejected ideas are recorded with the same rigor as winners — a negative result that
prevents a wrong turn is a result. The final leaderboard is in [BENCHMARKS.md](BENCHMARKS.md);
this file is the full experimental record.

Conventions:

- **bits/sample** for signal, **bits/base** or **bits/qual** for FASTQ; **B/sample** = bytes per
  signal sample; **ratio** = raw bytes / compressed bytes.
- **MB/s** = raw input bytes / wall seconds (single thread unless noted).
- Entropy figures marked **bound** are order-0/conditional entropy of a residual stream, not a
  real file size; they bound what an ideal entropy coder could achieve on that residual.
- **H(ctx)** is conditional entropy given a context. A context is only valid if it is **causal**
  (known to the decoder before the symbol). Leaky contexts are called out and rejected.
- Corpus constants: signal `corpora/signal_subset.ontr` = 242 reads, 69,097,518 samples,
  138,195,036 raw bytes (ONTR file 138,208,120 B; 54 B per-read metadata); FASTQ
  `corpora/gm24631_271.fastq.gz` = 3,886 records, 123,012,560 bases, 246,637,171 raw bytes,
  111,565,984 gzip bytes.
- Host: Apple M4 Pro, 12 cores, 24 GB RAM, macOS arm64; Blood v0.0.23. Load average 5–18 during
  measurements; timings vary ~10–20% run to run.

## 1. Baselines

### 1.1 Signal baselines

| ID | Codec / measurement | Bytes | B/sample | bits/sample | Ratio | Command |
|---|---|---:|---:|---:|---:|---|
| S0 | Raw int16 | 138,195,036 | 2.0000 | 16.000 | 1.00x | `ls -l corpora/signal_subset.ontr` (raw payload) |
| S0 | POD5 VBZ (`pod5.vbz_compress_signal`, sum) | 59,830,803 | 0.8659 | 6.927 | 2.31x | `~/.local/ontzip-venv/bin/python tools/analyze_signal.py corpora/chrom_acc_576.pod5` |
| S1 | Delta + zigzag order-0 entropy | — | 0.8371 | 6.697 | 2.39x | `./tools/sig_explore corpora/signal_subset.ontr` |
| S3 | Oracle dwell-mean segmentation H0 (k=3.0, m=2) | — | 0.7714 | 6.171 | 2.59x | `./tools/sig_explore2 corpora/signal_subset.ontr` |
| — | Causal floor (Signal D analysis) | — | ~0.82–0.83 | ~6.55–6.62 | ~2.4x | `experiments/sig-fast/tools/predict4`, `model2_15` |
| — | Noise floor at σ = 12.5 (`0.5·log2(2πeσ²)`) | — | ~0.71 | ~5.7 | ~2.8x | analytic |
| — | Free-side-info noise floor (Signal G, held-out) | 44,648,224 | 0.6462 | 5.1693 | 3.10x | `experiments/sig-floor/analysis/oracle`, `structure` |
| — | Free segmentation + 8-bucket sigma side info | 47,113,278 | 0.6818 | 5.4547 | 2.93x | same |
| **S7** | **SCM1 single-block (integrated-signal conformance)** | **56,071,340** | **0.8115** | **6.4918** | **2.4649x** | `tools/conformance.sh --experiment integrated-signal` |
| S7 | SCM1 64M container (2 blocks) | 56,113,986 | 0.8121 | 6.4968 | 2.463x | `./build/ontzip bench --codec signal --block-size 64M --threads 4 corpora/signal_subset.ontr` |
| S7 | SCM1 32M container (4 blocks) | 56,206,151 | 0.8134 | 6.5075 | 2.459x | same, `--block-size 32M` |
| S7 | SEDG 8M container (16 blocks, `--codec signal` default) | 56,273,581 | 0.8144 | 6.5152 | 2.456x | same, `--block-size 8M` |
| S7 | SEDG single-block experiment | 56,221,896 | 0.8137 | 6.5093 | 2.458x | `tools/conformance.sh --experiment sig-edge` |
| S7 | SLVL levels single-block experiment | 56,229,696 | 0.8138 | 6.5102 | 2.46x | `tools/conformance.sh --experiment sig-levels` |
| S7 | SLVL levels 64M container | 56,250,698 | 0.8141 | 6.5120 | 2.457x | `./build/ontzip bench --codec signal-levels --block-size 64M --threads 4 corpora/signal_subset.ontr` |
| S7 | SLVL levels 8M container | 56,655,076 | 0.8199 | 6.5591 | 2.439x | same, `--block-size 8M` |
| S7 | SKAL kalman experiment (legacy decode) | 56,266,923 | 0.8143 | 6.514 | 2.46x | `tools/conformance.sh --experiment sig-kalman` |
| S7 | SDW1 dwell 8M container (`--codec auto` default) | 56,818,260 | 0.8223 | 6.5783 | 2.432x | `./build/ontzip bench --codec auto --block-size 8M --threads 4 corpora/signal_subset.ontr` |
| S7 | SDW1 dwell experiment | 56,732,772 | 0.8211 | 6.568 | 2.436x | `tools/conformance.sh --experiment sig-dwell` |
| S7 | SFST rice 8M container (`--codec signal-rice`) | 58,399,679 | 0.8452 | 6.7614 | 2.367x | `./build/ontzip bench --codec signal-rice --block-size 8M --threads 4 corpora/signal_subset.ontr` |
| S7 | SFSH rANS 8M container (`--codec signal-speed`) | 57,364,988 | 0.8302 | 6.6420 | 2.409x | `./build/ontzip bench --codec signal-speed --block-size 8M --threads 4 corpora/signal_subset.ontr` |
| S7 | SFSH Rice 8M container (`--codec signal-speed-rice`) | 58,911,689 | 0.8526 | 6.8207 | 2.346x | `./build/ontzip bench --codec signal-speed-rice --block-size 8M --threads 4 corpora/signal_subset.ontr` |
| S7 | Signal D rANS experiment (single block) | 56,854,889 | 0.82282 | 6.58257 | 2.431x | `experiments/sig-fast/bench/sigfast corpora/signal_subset.ontr rans` |
| S7 | Signal D Rice experiment (single block) | 58,415,428 | 0.84541 | 6.76324 | 2.366x | same, `rice` |

Full POD5 file: 245,311,232 B for 282,753,070 samples = 0.8676 B/sample; VBZ sum = 244,780,185 B
(0.8657 B/sample, 6.926 bits/sample). VBZ is already near the order-0 entropy of first differences
(6.70 bits/sample).

VBZ details (POD5 report, 2026-12-25): the VBZ variant used by POD5 v0.3 is **SVB16** — a zstd
level-1 frame (magic `28 b5 2f fd`, content size present, no checksum) wrapping a key buffer
(`ceil(n/8)` bytes, 1 bit/value LSB-first; 1 = 2-byte value) plus a data buffer (1 byte if key 0,
2 bytes LE if key 1), with zigzag delta on wrapping i16 and the first delta from 0. It is not the
2-bit/4-value StreamVByte variant described in the original brief. The C reader reproduces
`pod5.vbz_compress_signal` byte-for-byte for all 242 subset reads (0 mismatches).

VBZ speed (POD5 report, C tool, single thread, raw bytes / wall s): encode from ONTR
1,065–1,280 MB/s; decode 390–678 MB/s; `--vbz-roundtrip` from POD5 (includes POD5 VBZ decode)
~335–406 MB/s. Bench harness leaderboard (2026-12-25T21:46:43Z, in-process VBZ baseline):
59,830,803 B MATCH, enc 1,023.2 MB/s, dec 1,119.5 MB/s, 511.3 MiB RSS (Python process).

### 1.2 FASTQ baselines

| ID | Codec / measurement | Bytes | Ratio vs raw | Time | Peak RSS | Source |
|---|---|---:|---:|---:|---:|---|
| F0 | gzip (original `.fastq.gz`) | 111,565,984 | 2.21x | — | — | corpus file |
| F0 | gzip -9 | 111,431,629 | 2.21x | 47.4 s (ref) / 61.96 s wall (harness) | 1.4 MiB | Captain NOTES.md; leaderboard MATCH |
| F0 | zstd -1 | 117,798,039 | 2.09x | 0.42 s (ref) / 0.44 s wall (harness) | 13.0 MiB | BENCHMARKS.md; leaderboard MATCH |
| F0 | zstd -3 | 113,685,781 | 2.17x | 0.91 s (ref) / 0.99 s wall (harness) | 43.1 MiB | BENCHMARKS.md; leaderboard MATCH |
| F0 | zstd -19 | 98,851,859 | 2.49x | 142.4 s | 235.3 MB | BENCHMARKS.md; leaderboard MATCH |
| F0 | zstd --ultra -22 | 96,890,094 | 2.55x | 244 s | 1.01 GB | Captain NOTES.md; leaderboard MATCH |
| F0 | Columnar split + zstd -19 | 94,117,881 | 2.62x | — | — | Captain NOTES.md: seq 28,704,894 + qual 65,304,597 + hdr 108,390 |
| F1 | **fq-cm (experiment binary)** | **81,940,054** | **3.010x** | 4.0 enc / 3.3 dec MB/s | 1.29 GB | `experiments/fq-cm/fq_cm`; conformance rank 1 |
| F1 | **FQZ4 (cm) single-block (integrated-fastq)** | **81,940,062** | **3.010x** | 3.5* enc / 3.4* dec | 1.44 GB | `tools/conformance.sh --experiment integrated-fastq` |
| F1 | FQZ4 64M container (4 blocks) | 82,311,743 | 2.996x | 3.31 / 2.86 MB/s | — | `./build/ontzip bench --codec fastq --block-size 64M --threads 4 -` (Captain low-load run) |
| F1 | FQZ4 32M container (8 blocks) | 82,764,716 | 2.980x | 2.6 / 2.1 MB/s | — | same, `--block-size 32M` (FASTQ D CLI: enc 96 s / dec 117 s 1T) |
| F1 | FQZ4 16M container (15 blocks) | 83,059,897 | 2.969x | 1.4 / 2.4 MB/s (4T 5.1 / 4.0) | 3.03 GiB (bench) | same, `--block-size 16M` (loadavg 46.6) |
| F1 | **FQZ3 single-block (integrated-fastq, fallback)** | **84,083,787** | **2.93x** | 44.5* enc / 52.4* dec | 1.29 GB | `tools/conformance.sh --experiment integrated-fastq` (pre-FQZ4 build) |
| F1 | FQZ3 64M container (4 blocks, old build) | 85,036,759 | 2.900x | 38.9 / 54.9 MB/s | 2385.0 MB (bench) | `./build/ontzip bench --codec fastq --block-size 64M --threads 4 -` |
| F1 | FQZ3 32M container (8 blocks, old build) | 85,690,004 | 2.878x | 37.3 / 60.2 MB/s | 1950.1 MB (bench) | same, `--block-size 32M` |
| F1 | FQZ3 16M container (15 blocks, old build) | 86,521,250 | 2.851x | 34.3 / 62.0 MB/s | 1688.5 MB (bench); 274 MB streaming | same, `--block-size 16M` |
| F0 | SPRING arm64 `-c -l -g` (specialized baseline) | 85,078,528 | 2.90x | 3.3 / 4.2 MB/s | 591 MiB | `tools/bench.sh stream --corpus fastq --category specialized` |
| F1 | fq-compete FQZ2 (integrated decode-only) | 85,225,679 | 2.893x | 114–119 / 214–236 MB/s | 1.26 GB | `tools/conformance.sh --experiment fq-compete` |
| F1 | **FQZ1 8M default (30 blocks)** | **87,700,166** | **2.812x** | 158.1 / 362.0 MB/s bench; 424.1 / 785.4 clean harness | 1230.5 MB (bench); 26.5–58.9 MB streaming | `gzip -dc corpora/gm24631_271.fastq.gz \| ./build/ontzip bench --codec fastq --block-size 8M --threads 4 -` |
| F1 | fq-columnar FQZ1 single-block | 86,179,820 | 2.862x | 156–168 / 373–389 MB/s | 800 MB (in-memory) | `gzip -dc corpora/gm24631_271.fastq.gz \| experiments/fq-columnar/bench/fq-columnar bench -` |
| F1 | fq-dict prototype (not integrated) | 90,563,210 | 2.72x | 47.5* / 55.7* MB/s | 1.02 GB | `tools/conformance.sh --experiment fq-dict` |

Bench harness leaderboard (2026-12-25T21:46:43Z, `tools/leaderboard.md`) verified baseline bytes
exactly (`MATCH`): VBZ 59,830,803; zstd-1 117,798,039; zstd-3 113,685,781; gzip-9 111,431,629;
zstd-19 98,851,859; zstd-22 96,890,094; columnar-zstd-19 94,117,881. Harness single-thread speeds
(raw bytes / wall s): gzip-9 enc 4.0 / dec 286.0 MB/s; zstd-3 enc 250.0 / dec 978.9 MB/s; zstd-1
enc 556.1 / dec 1,168.3 MB/s.

### 1.3 Specialized baselines (measured 2026-12-26)

Domain-specific compressors on the same corpora, all PASS SHA-256 round-trip and independently
re-verified by the verification thread (`handoffs/bench/specialized_baselines.md`,
`handoffs/verification/specialized_results.json`). Wall times were measured under heavy shared
load (loadavg 30–288); CPU times and byte counts are the reliable figures.

Signal — raw int16 samples (138,195,036 B, 69,097,518 samples):

| ID | Codec / measurement | Bytes | B/sample | bits/sample | Ratio | Enc MB/s (wall) | Dec MB/s (wall) | Peak RSS | Round-trip |
|---|---|---:|---:|---:|---:|---:|---:|---:|---|
| S0 | **FLAC 1.5.0 `-8`** | **59,259,707** | **0.8576** | **6.8610** | **2.33x** | 31.4 | 185.4 | 2.7 MiB | PASS (sha256) |
| S0 | zstd 1.6.0 `-19 -T1` | 72,118,275 | 1.0437 | 8.3497 | 1.92x | 1.2 | 693.5 | 224.3 MiB | PASS (sha256) |
| S0 | zstd 1.6.0 `--ultra -22 -T1` | 71,042,005 | 1.0281 | 8.2251 | 1.95x | 0.2 | 445.7 | 840.6 MiB | PASS (sha256) |
| S0 | BGZF 1.25 `bgzip -l 9` | 84,730,503 | 1.2262 | 9.8100 | 1.63x | 7.3 | 247.3 | 7.6 MiB | PASS (sha256) |
| S0 | gzip 487.40.2 `-9` | 85,876,641 | 1.2428 | 9.9427 | 1.61x | 6.6 | 234.4 | 1.4 MiB | PASS (sha256) |
| S0 | zstd 1.6.0 `-3 -T1` (context) | 81,450,369 | 1.1788 | 9.4302 | 1.70x | 53.6 | 331.7 | 45.2 MiB | PASS (sha256) |

FASTQ — `corpora/gm24631_271.fastq.gz` (246,637,171 raw B, 123,012,560 bases):

| ID | Codec / measurement | Threads | Bytes | B/base | bits/base | Ratio | Enc MB/s (wall) | Dec MB/s (wall) | Peak RSS | Round-trip |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| F0 | **SPRING arm64 `-c -l -g`** | 1 | **85,078,528** | **0.6916** | **5.5330** | **2.90x** | 3.3 | 4.2 | 591 MiB | PASS (sha256) |
| F0 | CoLoRd 1.2.1 `-q org -p memory` | 4 | 90,024,198 | 0.7318 | 5.8546 | 2.74x | 0.6 | 3.1 | 347.6 MiB | PASS (sha256) |
| F0 | CoLoRd 1.2.1 `-q org -p memory` | 8 | 90,024,196 | 0.7318 | 5.8546 | 2.74x | 1.0 | 5.4 | 347.7 MiB | PASS (sha256) |
| F0 | BGZF 1.25 `bgzip -l 9` | 1 | 101,482,702 | 0.8250 | 6.5998 | 2.43x | 11.8 | 462.4 | 8.4 MiB | PASS (sha256) |

Commands: `tools/bench.sh run --corpus signal_raw --threads 1 --category specialized` (FLAC -8
`--force-raw-format --endian=little --sign=signed --channels=1 --bps=16 --sample-rate=5000`,
zstd -19 / `--ultra -22` / -3, `bgzip -l 9`, `gzip -9`) and `tools/bench.sh stream --corpus
fastq --category specialized` (SPRING `-c -i ... -g -l -t 1`, CoLoRd `compress-ont -q org -p
memory -t {4,8}`, `bgzip -l 9`).

- FLAC `-8` is the strongest specialized signal baseline: 59,259,707 B = 6.8610 bits/sample,
  0.95% smaller than VBZ (59,830,803 B); sample rate is STREAMINFO metadata only. ONTZ SCM1
  56,071,332 B is 5.38% below FLAC -8; SEDG 8M 56,273,581 B is 5.04% below; `signal-speed`
  57,364,988 B is 3.2% below; `auto` 8M 56,818,260 B is 4.1% below; `signal-rice` 58,399,679 B
  is 1.45% below; SCM1 64M 56,113,986 B is 5.3% below. zstd `--ultra -22` is required for level
  22 (without it zstd clamps to 19 and emits the 72,118,275 B stream); zstd -22 is 19.9% larger
  than FLAC -8; BGZF/gzip are ~43% larger.
- SPRING is the strongest specialized FASTQ baseline: 85,078,528 B = 5.5330 bits/base = 2.90x.
  ONTZ default 8M FQZ1 87,700,166 B is +3.1% vs SPRING (but 424 MB/s 1T / 26.5 MB RSS vs 4.2
  MB/s / 591 MiB); FQZ4 (cm) single-block 81,940,062 B is -3.7% vs SPRING (64M 82,311,743 B is
  -3.3%); FQZ3 single-block 84,083,787 B is -1.2% vs SPRING. CoLoRd default `-q 4-avg` is lossy
  (not used); independent 1T default `-p balanced` measured 90,024,178 B (18 B smaller; same
  5.8546 bits/base). SPRING RSS differs between harness (591 MiB) and verification
  (337.9/355.2 MiB); bytes, ratio, CPU and round-trip agree. gzip compressed SHA-256 is
  non-deterministic (MTIME); size and decoded SHA-256 match. Aligned reads (BAM/CRAM): **N/A** —
  no BAM corpus and ONTZ has no BAM support; CRAM v3.1/BAM baselines are deferred (BGZF measured
  above).

### 1.4 Phase 2/3 targets and floor verdict

User's Phase 2 targets: **signal < 45 MB / < 5.2 bits/sample; FASTQ < 80 MB**. Both are **not
reached** on this corpus; the measured floors are above the targets.

**Signal.** Free-side-info noise floor 5.1693 bits/sample = 44,648,224 B (44.65 MB) held-out
(in-sample q=0.5: 5.1146 = 44,175,771 B); paying for the 8-bucket per-dwell sigma side info
(0.2854 bits/sample) gives **5.4547 bits/sample = 47,113,278 B (47.11 MB)**, already above 45 MB;
paying for dwell structure (lengths 0.4545 + steps 0.9209 bits/sample) gives explicit dwell
decomposition ~6.73–6.83 bits/sample (58.1–59.0 MB). Best causal codec **SCM1 6.4918 bits/sample
= 56,071,332 B**, ~1.29 bits/sample (~11.2 MB) above the 5.2 target and within ~0.04 bits/sample
of the best causal floor measured across Signals A/B/D/E/F. The gap is the dwell/step structure
cost, not the noise.

**FASTQ.** Measured causal floor: brotli `-q 11 --large_window=30` sequence 26,052,719 B (1.6943
bits/base) + validated context-mixed quality 3.6418 bits/qual (55,998,623 B) + header floor
78,575 B + lengths 8,352 B = **82,138,269 B = 82.14 MB**, 2.14 MB above 80 MB. Static-model floor
~85.0–85.2 MB. Best codec **FQZ4 (cm) 81,940,062 B = 5.3289 bits/base = 17.11% below zstd -19 =
15.43% below zstd -22 = 26.47% below gzip -9 = 3.7% below SPRING** (3.3–4.0 MB/s, RSS 1.29–1.44
GB; experiment binary 81,940,054 B); best fast default 8M FQZ1 87,700,166 B = 5.703 bits/base =
11.3% below zstd -19; FQZ3 single-block 84,083,787 B = 5.468 bits/base = 14.9% below zstd -19
(fallback/decode). FQZ4's adaptive coder beats the held-out estimate by 198,215 B (sequence
25,872,482 B = 1.6826 b/base; quality 55,972,279 B = 3.6401 b/qual; headers 95,263 B), so the
causal floor is ~82.0–82.14 MB. Reaching 80 MB would require quality ≤ 3.5028 bits/qual (best
causal 3.6401; bidirectional bound 3.1415 is not causally achievable by tested schemes) or
sequence ≤ 1.5593 bits/base (best measured 1.6826); best 81.94 MB is 1.94 MB above 80 MB.
Cross-read overlap is dead at 0.04x coverage (exact matches ≥ 30 bp cover 8.18% of bases; LZ
best −48 KB vs order-8 and +399 KB worse than order-10).

**Phase 3 speed.** `signal-speed` (SFSH rANS) meets ≥ 500 MB/s 1T decode (602–704 MB/s) and
≥ 2.5 GB/s parallel decode (2.64–2.92 GB/s at 8T at 2 MiB blocks; 3.46 GB/s devnull observed
under lower load; streaming RSS 51.1–61.1 MB at 8T 2 MiB, 1 MiB 56.8–64.1 MB devnull / 50.6–53.1
MB pipe; all measured streaming configurations ≤ 64.1 MB / 61.1 MiB). Hardware CRC32C 14.1 GB/s
from Blood (15.7 GB/s standalone), ~4–5% streaming decode gain; pure-Blood `xxh64_u2` ~24.5 GB/s
vs `std.hash` ~13.6–14.4 GB/s. FASTQ FQZ1 8M default 1T dec 308–375 MB/s (clean harness 424.1),
4T 578–646 MB/s (clean harness 785.4), RSS 26.5–58.9 MB; FQZ3 single-block 48–56 MB/s; FQZ4
3.3–4.0 MB/s.

## 2. Corpus characterization (measured)

### 2.1 Signal statistics

Commands:

```sh
~/.local/ontzip-venv/bin/python experiments/sig-dwell/analysis/load.py
~/.local/ontzip-venv/bin/python experiments/sig-cm/proto/stats.py
```

| Statistic | Value |
|---|---:|
| Reads / samples / raw bytes | 242 / 69,097,518 / 138,195,036 |
| Read length min / p10 / median / p90 / max / mean | 2,499 / 30,321 / 228,596.5 / 590,839 / 1,732,992 / 285,526.9 |
| Per-read median sample min / med / max | 628 / 816 / 901 |
| Sample min / max / mean / std | 254 / 1,357 / 794.165 / 125.785 |
| Robust noise σ min / p10 / med / p90 / max / mean | 9.44 / 11.53 / 11.53 / 13.63 / 17.82 / 12.13 |
| Delta H0 (global) | 6.6966 bits/sample |
| Per-read delta H0 | 6.6853 bits/sample |
| Second-difference H0 (global) | 7.4085 bits/sample |
| Per-read sigma (Signal G) min / p25 / p50 / p75 / p90 / max / mean | 9.44 / 11.53 / 11.53 / 12.58 / 13.63 / 17.82 / 12.13 |
| ADC mod-4 counts (Signal G) | [21.37%, 24.53%, 22.02%, 32.08%] (residue 3 favored) |
| ADC mod-8 residue 7 | 17.9% |
| ADC mod-16 H | 3.9709 bits (residues 7/15 = 14.5%/14.3%) |
| Step rate / mean abs(step) / H(step) | 0.10729/sample / 87.53 / 8.5830 bits/step = 0.9209 bits/sample |
| Dwell length H(len) / mean | 4.2362 bits/dwell = 0.4545 bits/sample / 9.320 (median 6, p90 21, p99 54) |
| Level Markov gain H(level)−H(level\|prev) | 0.5587 bits/dwell = 0.0599 bits/sample (bin 1) |
| Hazard non-geometric gain | ~0.345 bits/dwell = 0.0370 bits/sample |
| Step sign H(sign\|prev2) gain | 0.0239 bits/step = 0.0026 bits/sample |
| Standardized residual kurtosis (L≥8 / L≥16) | 3.2993 / 3.5977 |
| Overall residual kurtosis (mixture) | 8.3025 |
| Quiet-window autocorr lag1..4 (32, range≤15) | 0.0983, 0.0728, 0.0367, 0.0016 |
| Causal residual autocorr lag1 / lag2 | 0.1349 / −0.0013 |

### 2.2 FASTQ statistics

Commands: `~/.local/ontzip-venv/bin/python experiments/fq-dict/inspect_fastq.py` and the
`entropy_*.py` scripts in `experiments/fq-dict/`.

| Statistic | Value |
|---|---:|
| Records / bases / raw bytes / gzip bytes | 3,886 / 123,012,560 / 246,637,171 / 111,565,984 |
| Read length min / mean / max | 146 / 31,655.3 / 150,005 |
| Bases A / T / C / G | 29.59% / 29.59% / 20.43% / 20.39% |
| Base H0 / order-1..6 plug-in | 1.9755 / 1.932 / 1.922 / 1.917 / 1.908 / 1.894 / 1.868 bits/base |
| Base order-8 / order-10 held-out | 1.8170 / 1.7634 bits/base |
| Quality alphabet / mean / H0 | ASCII 34..123 (89 values) / 64.1 / 5.161 bits/qual |
| Quality H(q\|prev) / H(q\|prev,hp) / H(q\|prev,hp,pos) / H(q\|prev1,prev2) | 3.76 / 3.738 / 3.737 / 3.705 bits/qual |
| Quality held-out order-2 / best single ctx / CM | 3.7134 / 3.6801 / 3.6418 bits/qual |
| Bidirectional H(q\|prev1,next1) held-out | 3.1415 bits/qual (not causally achievable) |
| Homopolymer runs: mean / >1 / bases in >1 | 1.426 / 28.2% / 49.6% |
| Header template | `@<uuid> runid=<40hex> sampleid=no_sample read=<int> ch=<int> start_time=<ISO8601>` |
| Header floor (H_MM) / range | 74,937 B / 78,575 B |
| Lengths H_MM / log2 range / varint | 5,974 B / 8,352 B / 10,422 B |

## 3. Signal experiments

### 3.1 Predictor sweeps (Signal A/B/C/D/E/F/G)

Commands: `experiments/sig-fast/tools/predict*.c`, `experiments/sig-kalman/phase2.c`,
`experiments/sig-levels/proto/*.c`, `experiments/sig-edge/tools/{analyze,pred,opt,opt2}.c`,
`experiments/sig-floor/analysis/*.c`.

| Predictor / model | Residual H0 or H(ctx) | Verdict |
|---|---:|---|
| Delta + zigzag | H0 6.6966, H(ctx) 6.5998, rANS 6.6074 (57,086,065 B est) | baseline |
| Holt | 6.66–6.74 | worse than Kalman |
| 2-state Kalman local-linear-trend (ql=4, qs=0.05, R=64, k=3.5) | H0 6.640 | good causal baseline |
| Causal segment LS with step reset | 6.70–6.84 | worse |
| Plateau mean / plateau LS line / median | 6.5217 / 6.7032+ / 6.5482 | worse than Kalman |
| Kalman + AR(1) residual whitening (a=16/256) | 6.5029 (H(ctx)) | small gain, adopted in SEDG |
| 1-state sigma-scaled soft-reset Kalman (SCM1 params) | 6.4918 (final) | best causal |
| 1-state soft-reset Kalman (SLVL params) | 6.5102 | second best |
| Fixed EWMA T=40 + 4 prev_abs contexts (SFSH) | 6.6369 | fast decode |
| Fixed-point Kalman hard reset + 32 ctx (SDW1) | 6.568 | fast dwell |
| LPC p=1 / 2 / 3 / 4 / 6 / 8 per-read residual H0 | 6.7218 / 6.7556 / 6.7553 / 6.7554 / 6.7553 / 6.7552 | rejected |
| AR2/AR4 LS raw T=40 | H0 6.7235/6.7229, H(ctx) 6.6192/6.6179, rANS 6.6259/6.6246 | rejected |
| Fixed (2,−1) / (1.5,−0.5) | H0 7.4085 / 7.0260 | rejected |
| Second difference / third difference / avg2 / avg3 | 7.4085 / 8.2935 / 7.0189 / 7.2213 | rejected |

### 3.2 Entropy floor analyses

**Signal D (`experiments/sig-fast/tools/floor.c`, `predict4`, `model2_15`).** Oracle segmentation
(k=2.0, m=2, no merge): 8,216,803 dwells (0.11892/sample, mean 8.409), H0 linear 5.9135,
sigma-cond 5.8107, Gaussian 5.4679, side info 5.5650, oracle linear + side 5.6447; with merge
(5,925,456 dwells, 0.08575/sample, mean 11.661): H0 linear 5.9742, sigma-cond 5.7233, Gaussian
5.8021, side info 1.7580, oracle linear + side 7.7323. Causal floor ~6.55–6.62 bits/sample
(0.82–0.83 B/sample); noise floor ~5.47–5.81; steps ~0.9; estimation/context ~0.2. 0.75 B/sample
(6.0 bits) is below the causal floor.

**Signal E (`experiments/sig-levels/proto/`).** Flat-window (range ≤ 45) sigma 7.67, kurtosis
3.17, H_noise 4.984 bits/sample; local 64-window highpass sigma median 12.41, avg Gaussian
entropy 5.684; all-samples highpass sigma 20.71, H_noise 6.116. Step detector T=45: rate 8.31%,
Hmask 0.413, Hdelta 8.195 → 1.093 bits/sample; T=60 → 0.880; T=80 → 0.687. Total floor
~6.5 bits/sample (optimistic 4.98 + 1.09 = 6.07 > 5.2).

**Signal F (`experiments/sig-edge/tools/analyze.c`).** Flat windows (L=8, range ≤ 45):
3,789,769 windows, 30,318,152 samples (43.88% of N), sigma 9.606, H_noise 5.3092 bits/sample
(Gaussian 5.3110). Local 64-window highpass: mean log2 sigma 4.2002 → avg Gaussian H 6.2473;
all-sample highpass sigma 20.707 → H 6.4192. Step detector (2-sample confirm, running mean W=16):
T=45 rate 0.0826, Hmask 0.4112, Hdelta 8.1962 → 1.0880 bits/sample; T=60 → 0.8733; T=80 →
0.6778. Total floor ~6.0–6.5 bits/sample; 5.2 is ~1.3 bits/sample below.

**Signal G (`experiments/sig-floor/analysis/`).** Oracle segmentation k=2.0, m=2, 2-pass
refinement: 7,413,594 dwells (0.10729/sample, mean 9.320, median 6, p90 21, p99 54). H0 linear
residual in-sample 5.5190 / held-out 5.5355; H(residual | per-dwell sigma bucket 8) in-sample
5.1565 / held-out 5.1693; H(residual | sigma_lin q=0.5, 82 buckets) in-sample 5.1146; Gaussian at
global sigma 11.9977 5.6318; per-dwell sigma_lin avg 5.3141; sigma_quad avg 5.2407. Bounds:
free segmentation + free sigma held-out 5.1693 (44,648,224 B); free + sigma bucket 8 side info
held-out **5.4547 (47,113,278 B)**; free + sigma + len + delta level held-out 6.8301
(58,992,870 B); minus Markov/hazard/sign gains 6.7306 (58,133,469 B); H0 linear + len + delta
level 6.9109 (59,690,755 B). Structures tested and rejected: ADC mod-4/8/16 comb (KL 0.037;
oracle residual gain 0.0198–0.0290; causal gain 0.0045–0.0133; table overhead +634,480 B over
16 blocks vs 38,867 B ideal gain), non-Gaussian shape (H(R|sigma) 5.1565 vs Gaussian 5.3141 —
already captured by empirical rANS), per-read sigma variation (mixture penalty 0.0128), level-
dependent noise (corr 0.0124), residual autocorrelation (AR(16) saves 0.0180 oracle; causal
AR(1) makes H(ctx156) worse: 6.5055 at ar=8, 6.5071 at ar=16, 6.5290 at ar=64 vs 6.5045 at ar=0),
drift/quadratic-cubic detrending (oracle gain 0.127; causal curvature no gain), step process
(step mod 8 uniform, sign gain 0.0026), level dictionary (987 distinct levels, smooth histogram,
no dictionary), bit-plane correlation (low bits nearly independent), periodic interference (no
narrow peaks; 50/60 Hz ratios 1.00), cross-read/channel (no overlapping reads on same channel),
quantization (68 missing codes all ≥ 1260; no clipping). Full POD5 50-read check: sigma min 8.47,
p50 12.11, max 17.55; mod-4 residue 3 favored — subset is representative.

### 3.3 Track results

#### S4 — Signal A: Kalman + context rANS (`jam_01MAQHQ7SV2R5G58RFFDN7BE07`)

- Experiment conformance `sig-kalman`: **56,266,923 B** = 2.46x = 6.514 bits/sample, enc 94.5 /
  dec 108.0 MB/s, RSS 411.6 MB, 9/9 PASS. Bench 56,266,915 B.
- Integrated `src/signal/kalman.blood` (`SKAL`): earlier CLI 56,376,557 B = 6.527 bits/sample,
  1T enc 81.5 / dec 95.4, 4T 300.2/342.4, streaming RSS enc 51.4 MB (4T) / 35.2 (1T), dec 58.3
  (4T) / 27.9 (1T). Now legacy decode-only (superseded by SEDG/SCM1).
- What worked: per-read std normalization of the level context (0.035 bits/sample), last-step
  sign context, 144-symbol alphabet, compact sparse frequency tables (18-byte bitmap + u8 freq
  with 255 escape; 49% nonzero; 44,928 B → ~13.9 KB corpus-wide / ~7 KB per 8 MiB block, saving
  31,050 B single-block and ~109 KB in the 16-block container).
- Rejected: causal activity EWMA context (6.5554 vs 6.5536, table overhead); non-causal activity
  leaked the current sample (spurious 0.207 bits gain, rejected); predictor gain/T/ramp/sigscale
  grid (current optimal, Hctx 6.5443–6.5447); 1-state predictor (6.5533, same); finer
  mag/age/level buckets (table overhead exceeds gain); per-read tables (overhead 0.38
  bits/sample); explicit edge masks, multi-tap LPC, bit-plane splitting, per-read tables.

#### S5 — Signal B: dwell segmentation (`jam_01MAQHQ80GPZ5R0CDGDKQHAWA3`)

- Experiment conformance `sig-dwell`: **56,732,772 B** = 2.436x = 6.568 bits/sample, enc 204.3 /
  dec 600.5 MB/s, RSS 415.8 MB, 9/9 PASS. Integrated `src/signal/dwell.blood` (`SDW1`): 56,732,772
  B, enc 194.2 / dec 581.1 MB/s, RSS 413.5 MB, 9/9 PASS; CLI `auto`/`signal-fast` 8M 56,818,260 B
  = 6.5783 bits/sample, bench 1T 154.6/363.6, 4T 382.0/1002.7, RSS 666.4 MB; conformance auto-4t
  322.0/884.6, RSS 59.6 MB.
- Design: causal fixed-point Kalman local-level predictor (hard step reset, steady-state
  K=28248/65536, threshold e²>1377, sigma EWMA shift 4) + 32 contexts (sigma bucket 4 × prev
  |residual| bucket 4 × sign 2) + 3-level tail alphabet (main 256 + tail1 256 + tail2 256 + raw
  17-bit escape) + 12-bit rANS with u8-compressed per-block tables, 8 interleaved lanes per read.
- Rejected: explicit dwell segmentation side info (7.09–7.91 bits/sample); explicit edge mask +
  jump-delta stream (6.619 vs 6.550); multi-tap LPC (no gain, ≤0.0015 bits/sample); bit-plane
  split (6.623 vs 6.550); per-read Rice (6.826) and per-read rANS tables (6.624); read-MAD
  context (no gain); u32 packed LUT (slower: 378 vs 401 MB/s due to 512 KB L2 footprint); 2/3-lane
  variants (slower than 4/8 lanes); 16-lane (slower than 8).
- Speed lesson: removing the age table (constant steady-state Kalman gain) cut ~10
  instructions/sample and lifted decode from 401 to 600 MB/s at +0.042% bytes.

#### S6 — Signal C: context mixing / bitplane / LPC → SCM1 (`jam_01MAQHQ875RKGW92ASRY9RMEV2`)

- **SCM1** single-block **56,071,332 B** = 0.8115 B/sample = **6.4918 bits/sample** = 2.4649x =
  **6.28% below VBZ**; experiment enc 64.5–65.3 / dec 56.0–65.7 MB/s, RSS 533.0 MB; conformance
  `integrated-signal` 56,071,340 B, enc 62.7* / dec 61.3*, RSS 418.2 MB, 9/9 PASS, rank 1.
  CLI 32M 56,206,151 B = 6.5075 bits/sample; 64M 56,113,986 B = 6.4968 bits/sample, 2.463x.
- Design: 1-state sigma-scaled soft-reset Kalman (`TM=352`, `RM=256`, `BETA=2`, `RST=32`,
  `PREVRST=1`, `K0M=232`, `K1M=0`), 1080 contexts (`agb9 × lvb6 × pab5 × prevsign2 × sig2`),
  144-symbol alphabet, 13-bit static range coder (`ST_TOT=8192`), adaptive binary table coding
  (~57 KB vs 94 KB raw), adaptive extra-bit coding.
- Dispatch: `SCM_MIN_BLOCK = 25,165,824` (24 MiB); SEDG below, SCM1 at/above. At 8 MiB SCM1 would
  be 56,628,619 B vs SEDG 56,273,581 B (+355 KB); at 32 MiB SCM1 56,206,151 B beats SEDG
  ~56,248,896 B; at 64 MiB SCM1 56,113,986 B beats SEDG 56,217,043 B.
- Rejected: bitplane codec (tree6+low4, k=6/7) 56,629,139 B = 6.556 b/s; context mixing (6
  models, lrshift 12–14) 56,631,361 B = 6.556 b/s, enc 30.7 / dec 23.2 MB/s; adaptive model
  56,816,705 B = 6.578 b/s; LPC1–4 57,331,004 / 57,525,284 / 57,514,090 / 57,512,863 B
  (6.637–6.660 b/s); delta proto 6.6074 est (57,086,065 B); larger contexts (2160–4320) exactH
  6.4775–6.4853 but table 100–276 KB → 56.15–56.31 MB; pb=12 qloss 0.0034 table 78,634 B, pb=14
  qloss 0.0005 table 121,682 B, ST_TOT=16384 → 56,137,540 B; alphabet variants 140/148/152/160
  → 56,204,270–56,220,239 B est; per-read sq scaling gain 0.0047 b/s < overhead; per-read
  predictor config selection gain 0.0030 b/s; detrending mode 1 6.5072, mode 2 6.4982 vs base
  6.4982; lvb running-mean/sq normalization 6.5048–6.5120 vs 6.4977; vol-adaptive T/ramp/gain
  6.5016–6.5182; slope K1M 6.5017–6.5021; predictor sweeps best TM=352/RM=256/BETA=2/RST=32/
  K0M=232/PREVRST=1; explicit dwell/edge split 6.73–6.83 / 6.5138–6.5170; BOCPD/AR(1)/curvature/
  comb rejected.

#### S7 — Signal D: fast Golomb-Rice + rANS + floor (`jam_01MAQHQ8E57420XPAFE73GRNTT`)

- Experiment rANS **56,854,889 B** = 0.82282 B/sample = 6.58257 bits/sample = 4.97% below VBZ,
  enc 140.7 / dec 161.1 MB/s, RSS 538.6 MB, roundtrip true; Rice **58,415,428 B** = 6.76324
  bits/sample = 2.37% below VBZ, enc 155.2 / dec 279.3 MB/s, RSS 461.7 MB.
- Integrated `src/signal/rice.blood` (`SFST`): CLI `signal-rice` 8M 58,399,679 B = 6.7614
  bits/sample = 2.39% below VBZ, bench 1T 114.6/179.1, 4T 499.8/826.4, RSS 689.9 MB. Legacy
  `SFS1` rANS container (57,007,237 B = 6.6002 bits/sample, 1T 110.7/139.2, 4T 414.6/493.0) was
  the Wave 1 locked signal result, superseded by SEDG/SCM1.
- Floor: causal ~6.55–6.62 bits/sample; 0.75 B/sample (6.0 bits) below causal floor; 1 GB/s
  decode not reached by this design (serial predictor ~25–30 cycles/sample).
- Rejected: explicit dwell side info (2.24 bits/sample side info; oracle linear + side 8.05
  bits/sample; merge 7.73); Rice mean-k vs oracle-k (6.8790 vs 6.7627 at 32 ctx); PROB_BITS=12
  (6.6419/6.6485 half=255; 6.7297/6.7465 half=511) and 14 (6.5836/6.5930 half=511) vs 15
  (6.5683/6.5769 half=511); Gaussian model cross-entropy 7.09–7.14 (mixture 6.6553–6.6877);
  4-way rANS SIMD state update 5.3 GB/s vs scalar 10.8 GB/s; frozen-predictor 16-sample runs
  k=5 6.7520, k=6 6.8259, k=7 7.3080, k=8 8.1608 (rejected).
- SIMD kernels (std.simd): baseunpack 11.8x, DNA histogram 8.8x, basepack 5.5x, zigzag 2.2x;
  rANS decode SIMD 0.58x (rejected); CRC32C PMULL 95.6 GB/s vs 6.53 slicing-by-16.

#### S8 — Signal E: level dictionary + dwell-time modeling (`jam_01MAQHRA6M3S613E2GFW9S6D7C`)

- Experiment `sig-levels`: **56,229,696 B** = 2.46x = 6.5102 bits/sample = 6.02% below VBZ, enc
  84.2 / dec 72.6 MB/s, RSS 499.4 MB, 9/9 PASS. Integrated `src/signal/levels.blood` (`SLVL`):
  CLI 8M 56,655,076 B = 6.5591 bits/sample; 64M **56,250,698 B** = 6.5120 bits/sample, 2.457x;
  bench 1T 63.7/69.3, 4T 141.3/137.5, RSS 770.2 MB.
- Design: 1-state soft-reset Kalman (`T = ((sq*99+80)/160 * 288 + 128) >> 8`, `ramp`, `kmult`,
  `k0`), 540 contexts (`age9 × lv6 × pab5 × stepsign2`), 144-symbol alphabet, 4-lane 12-bit rANS
  (TOT=4096, RANS_L=8388608), exact compact tables (presence bitmap + 18-byte symbol bitmap + u8
  freq with 255 escape + u16 exact frequencies; 42,006 B single-block).
- Rejected: two-pass explicit dwell side info (H(L)=4.05, H(dLevel)=8.52, H(slope)=8.12 → side
  info 2.39 bits/sample + residual 5.26 = 7.66 bits/sample; oracle plateau 7.66–7.92; transmitted
  1-bit edge mask + jump delta + plateau residual best 6.6191; codec-threshold edge split
  6.5881–6.6211); level dictionary/dwell-time MI (MI(L_i;L_{i+1})=0.012, MI(L_i;|jump|)=0.010,
  MI(|jump_i|;|jump_{i+1}|)=0.000, MI(level;sigma)=0.052, MI(L_i;level)=0.023; per-dwell sigma
  autocorr ~0.12–0.14; online inverse-gamma R only ~0.009 bits); GSF (Gaussian-sum filter K=24 +
  Student-t df=7 + online R) NLL 6.60–6.63 bits/sample; multi-tap LPC float AR(1..4)
  6.5498–6.5634, integer AR(1) 6.5483 (−0.0015 bits); bit-plane split Hlo 6.4292 + Hhi 0.1376 =
  6.6227 (+0.073 worse); per-read Rice 6.8256, per-read rANS 6.6163+0.0073 table = 6.6236,
  read-MAD context 6.5488 vs 6.5469; context variants 540 (56,229,696 B) vs 156 (56,273,899 B),
  300 (56,351,801 B), 270 (56,380,209 B), 1080 (56,354,489 B); alphabet 168 symbols 56,338,365 B
  vs 144 56,321,127 B; table encoding q8+shift+RLE 56,287,928 B vs exact compact 56,282,368 B;
  predictor params TM=288, RM=320, K0M=256, BETA=4, K1M=0 best; K1M=256 worse by ~3 KB; K0M=208/240
  worse; TM=256 worse by ~15 KB; RM=240 worse by ~1.5 KB; parallel decode prototypes 2–16 lanes
  56,398,352–56,403,023 B, dec 0.76–1.43 s (not integrated).

#### S9 — Signal F: edge mask + jump delta + MAD + LPC + bitplane → SEDG (`jam_01MAQMXYEXRD10H7XTXFMC7D2Y`)

- **SEDG** experiment single-block **56,221,896 B** = 2.458x = 6.50928 bits/sample = 0.81370
  B/sample = 5.95% below VBZ; enc 92.8 / dec 100.0 MB/s, RSS 410.7 MB, 9/9 PASS. Integrated
  `src/signal/edge.blood` (`SEDG`): 8M container **56,273,581 B** = 2.456x = 6.5152 bits/sample =
  0.8144 B/sample = 5.95% below VBZ; bench 1T enc 86.0 / dec 90.1, 4T 289.7/258.4 (report
  323.3/326.5), RSS 685.2 MB; streaming 1T enc 37.5 / dec 28.2 MB, 4T enc 51.9 / dec 58.6 MB;
  64M 56,217,043 B = 2.458x.
- Design: Signal A's 2-state Q8 soft-reset Kalman with `T=(sq*110+80)/160`, `ramp=max(1,(sq*2+5)/10)`,
  AR(1) residual whitening `ri = rk - ((prev_rk*16)>>8)`, 168 contexts (6 level buckets × 4
  stepmag at age 0/1 × age 0/1/2-3/≥4 × 5 |prev rk| at age ≥4 × sign), 144-symbol alphabet,
  12-bit rANS, compact tables (XOR-delta bitmap + GR5 frequencies, ~144 KB over 16 blocks).
- Phase 2 recipe measurements (all worse than direct joint context rANS 6.5045):
  1. Dwell-state/step-edge separation: best causal T=30, W=8 running mean: rate 0.1634, Hmask
     0.6058, Hdelta 7.6958 (delta stream 1.2572), Hres 5.6714 (residual stream 4.7449), total
     **6.6079 bits/sample**; T=45 6.6717; T=60 6.7453; T=80 6.8422; T=100 6.9361; EWMA plateau
     6.7382+; lookahead-2 T=30 6.6850, T=45 6.7473. Edge split on Kalman residuals: T=30 6.5170,
     T=45 6.5150, T=60 6.5138 vs direct 6.5045.
  2. Multi-tap integer LPC with step reset: AR2 LS raw T=40 H0 6.7235, H(ctx) 6.6192, rANS
     6.6259 (57,245,401 B est); AR4 LS raw T=40 H0 6.7229, H(ctx) 6.6179, rANS 6.6246
     (57,234,173 B); AR2/AR4 on differences T=40 6.6256/6.6263; T=80 6.6268/6.6255; no reset
     6.6337/6.6327; fixed (2,−1) H0 7.4085 / Hctx 7.1665; fixed (1.5,−0.5) 7.0260/6.8427; delta
     6.6966/6.5998/rANS 6.6074 (57,086,065 B).
  3. Bit-plane splitting: zigzag H(lo)=6.4907, H(hi)=0.1440, H(lo|ctx)=6.3969, H(hi|ctx)=0.1298,
     sum **6.5267 vs joint 6.5045 (+0.0222 worse)**; H(lo|hi)=6.4726; P(hi=0)=0.9815; zero runs
     1,178,815 (0.0171/sample); signed split H(lo)=6.5269, H(hi)=1.0240, H(hi|lo)=1.4204.
  4. Per-read MAD: Rice global k=5 6.8174; per-read k 6.8167; MAD(|ri|) p10=10 p25=10 p50=10
     p75=11 p90=12 min=8 max=16; per-read rANS table (K=8 buckets) 6.6177 (table 465 B, 3b/read);
     per-read own table upper bound 6.6105 payload + 25,902 B tables = 6.6135.
- Optimization experiments: context search (156 ctx 6.5045; stepmag@0/1 228 ctx 6.4979; act EWMA
  × age4 × mag × lv × sign 1200 ctx 6.4907 but table 74.8 KB; 588 ctx 6.4925, est16 56,856,695 B
  — table overhead kills it in 16 blocks; best container-adjusted 168 ctx + tmul=110 + AR1 a=16 +
  rnum=2 → est16 56,288,634 B, actual 56,273,581 B); table compression (baseline 200,569 B;
  XOR bitmap 14,888 + GR5 147,078 = 161,966 B; delta-varint 160,236 B; bitmap dict 20,544 B;
  SEDG table_cur 178,455 → bitmap XOR 13,930 + GR5 130,102 = 144,032 B); precision prec13
  payload −13,474 B but GR5 table +29,266 B → worse; prec14 worse; alphabet refinement +778 B;
  per-read tmul oracle gain 0.0019 bits/sample, actual +1,434 B (not adopted); lifting 6.5958
  (worse); context expansion payload gains 3–30 KB but table growth 8–40 KB/block → net loss.

#### S10 — Signal G: noise-floor attack (`jam_01MAQMXYSM360EME8C5SH03B86`)

- Verdict: **< 5.2 bits/sample (< 45 MB) is not reachable losslessly**. Free-side-info noise
  floor 5.11–5.17 bits/sample (44.2–44.6 MB); paying for the 8-bucket sigma side info gives
  **5.4547 bits/sample = 47,113,278 B (47.11 MB)** > 45 MB; paying for dwell structure gives
  ~6.73–6.83 bits/sample (58.1–59.0 MB); best causal codec 6.4918 bits/sample (SCM1).
- Structures tested: ADC mod-4/8/16 comb (mod 4 counts [21.37%, 24.53%, 22.02%, 32.08%], mod 8
  residue 7 = 17.9%, mod 16 H=3.9709; KL 0.037; oracle residual gain 0.0198–0.0290; causal gain
  0.0045–0.0133; table overhead +634,480 B over 16 blocks vs 38,867 B ideal gain → reject);
  non-Gaussian shape (H(R|sigma) 5.1565 vs Gaussian 5.3141 — already captured); per-read sigma
  variation (mixture penalty 0.0128); level-dependent noise (corr 0.0124); residual
  autocorrelation (AR(16) oracle 0.0180; causal AR(1) worse 6.5055–6.5290); drift/detrending
  (oracle quadratic gain 0.127; causal curvature no gain); step process (H(step)=8.5830 bits/step
  = 0.9209 bits/sample; step mod 8 uniform; sign gain 0.0026); level dictionary (987 distinct
  levels, smooth histogram, no dictionary); bit-plane correlation (low bits nearly independent);
  periodic interference (none); cross-read/channel (no overlapping reads on same channel);
  quantization (68 missing codes all ≥ 1260; no clipping); full POD5 50-read check (sigma min
  8.47, p50 12.11, max 17.55; mod-4 residue 3 favored — subset representative).
- No new codec prototyped: only measured structure beyond existing codecs is the comb (ideal
  causal gain 0.0045–0.0133 bits/sample = 39–115 KB), smaller than the table overhead of
  expanding the 156-context model by 4x–16x (+634,480 B over 16 blocks for 4x).

#### S11 — Signal H: fast decode architecture → SFSH (`jam_01MAQMXZH2JGETX0KS9TB5X7WS`)

- Experiment SFSH single-block: rANS T13/512 chunk 8192 **57,324,484 B** = 6.6369 bits/sample,
  enc 243.6 / dec 753.6 MB/s; Rice **58,909,957 B** = 6.8205 bits/sample, enc 534.9 / dec 941.5
  MB/s. Streaming rANS 57,364,252 B = 6.642 bits/sample, 1T dec 779–787, 4T 2255–2776, 8T
  2962–3433, 12T 3728 MB/s; Rice 58,910,953 B, 1T 740–765, 4T 2758, 8T 3346, 12T 4521 MB/s;
  RSS enc 32.4–32.5 MB, dec 16.2–35.3 MB; conformance 9/9 PASS.
- Integrated `src/signal/speed.blood` (`SFSH`): `signal-speed` 8M container **57,364,988 B** =
  2.409x = 6.6420 bits/sample = 4.12% below VBZ; bench 1T enc 170.2 / dec 495.1 (report 602.4),
  4T enc 530.8 / dec 876.1 (report 858.4/2103.6), 8T dec 2.49–3.46 GB/s; streaming with the perf
  patch: 1T 2 MiB 704 MB/s devnull / 658 MB/s pipe, 8T 2 MiB 2.92 GB/s devnull at 52.6–61.1 MB
  RSS / 2.64 GB/s pipe at 51.1–60.9 MB (1 MiB 2.95 GB/s devnull at 56.8–64.1 MB / 2.60 GB/s
  pipe at 50.6–53.1 MB; 3.46 GB/s devnull observed under lower load); streaming RSS 1T 33.5 MB
  (8 MiB), 8T 52.6–61.1 MB (2 MiB). `signal-speed-rice` 8M container **58,911,689 B** = 2.346x
  = 6.8207 bits/sample; bench 1T enc 379.1 / dec 475.4 (report 704.0), 4T 1288.0/1641.0 (report
  1751.8/2383.9).
- Tradeoff table (rejected variants): rANS T14/640 u32 chunk 4096 57,162,600 B = 6.6183, dec 569
  MB/s (slower); T14/512 u32 57,248,533 B = 6.6282, 560 MB/s; T12/512 u32 57,797,078 B = 6.6917,
  839 MB/s; T13/512 chunk 4096 57,401,285 B = 6.6457, 740 MB/s; chunk 16384 57,286,814 B =
  6.6326, 665 MB/s; Rice chunk 4096 58,932,897 B = 6.8232, 815–948 MB/s; Rice chunk 16384
  58,905,085 B = 6.8199, 758 MB/s; T14/640 u64 57,162,600 B, 492 MB/s (512 KB table); 2-state
  predictors best H4 6.5687 vs 6.5705 (no gain); 2-way/4-way rANS interleave 658/659 MB/s vs 751
  MB/s for 3-way; streaming block 4 MiB 57,407,841 B (22.4 MB dec RSS), 8 MiB 57,364,252 B
  (30.5 MB), 16 MiB 57,338,749 B (59.1 MB, near cap); explicit SIMD not implemented (scalar fast
  path already exceeds targets).

### 3.4 Signal rejected ideas (master list)

| Idea | Measured result | Why rejected |
|---|---|---|
| Explicit dwell segmentation + side info | 7.09–7.91 bits/sample; side info 1.76–2.39 bits/sample; oracle linear + side 7.73–8.05 | Side info costs more than residual gain |
| Edge mask + jump delta | Best causal 6.6079 (T=30, W=8); edge split 6.5138–6.5170 vs direct 6.5045 | Mask redundant with residual magnitude; joint context captures tail |
| Multi-tap LPC | AR2/AR4 6.6192/6.6179; LPC1–4 57.33–57.53 MB; float AR(1..4) 6.5498–6.5634 | Linear prediction worse than soft-reset Kalman |
| Bit-plane split | 6.5267 / 56,629,139 B (vs 6.4918) | Low/high correlation lost by splitting |
| Per-read MAD / per-read tables | 6.6135–6.8167; per-read Rice 6.8256; per-read rANS 6.6236; read-MAD context 6.5488 vs 6.5469 | MAD too concentrated (p10=10, p90=12); table overhead |
| Context mixing (6 models) | 56,631,361 B = 6.556 b/s, enc 30.7 / dec 23.2 MB/s | Static 1080-ctx better and faster |
| Adaptive model | 56,816,705 B = 6.578 b/s | Static tables better |
| Larger contexts (2160–4320) | exactH 6.4775–6.4853, table 100–276 KB → 56.15–56.31 MB | Table overhead outweighs entropy gain |
| ADC mod-4/8/16 comb | KL 0.037; causal gain 0.0045–0.0133 b/s; table overhead +634 KB/16 blocks | Net negative |
| AR(1) / curvature / detrending | AR(1) 6.5055–6.5290; curvature no gain; oracle quadratic 0.127 | Not exploitable causally |
| GSF (Gaussian-sum filter) | NLL 6.60–6.63 b/s | Worse than context rANS |
| Two-pass explicit dwell (Signal E) | 7.66 b/s | Worse than causal |
| pb=12/14, per-read sq scaling, alphabet variants, slope K1M, lvb normalization, vol-adaptive | See §3.3 S6 | No net gain |
| 0.75 B/sample (6.0 bits) / 1 GB/s decode | Causal floor ~6.55–6.62 b/s; serial predictor ~25–30 cycles/sample | Not reachable with this design |
| SIMD on hot rANS/predictor loop | Predictor ~1.0x; rANS state update 0.85x; 4-way rANS SIMD 5.3 vs 10.8 GB/s | Latency-bound, not ALU-bound |

## 4. FASTQ experiments

### 4.1 Entropy floors (FASTQ C, `experiments/fq-dict/`)

**Sequence order-k** (full corpus, plug-in / held-out 80/20 by read index):

| order k | plug-in H | held-out | held-out bytes |
|---:|---:|---:|---:|
| 0 | 1.975536 | 1.975058 | 30.370 MB |
| 1 | 1.933096 | 1.933589 | 29.732 MB |
| 2 | 1.922993 | 1.923532 | 29.577 MB |
| 3 | 1.918589 | 1.919139 | 29.510 MB |
| 4 | 1.910621 | 1.911095 | 29.386 MB |
| 5 | 1.898176 | 1.898771 | 29.197 MB |
| 6 | 1.876637 | 1.877695 | 28.873 MB |
| 7 | 1.848440 | 1.850462 | 28.454 MB |
| 8 | 1.812498 | 1.816983 | 27.939 MB |
| 9 | 1.769206 | 1.783046 | 27.417 MB |
| 10 | 1.712297 | 1.763449 | 27.116 MB |

Order-10 held-out alpha=0.5 1.767233; alpha=2.0 1.759848 (27.060 MB). Real codecs: brotli
`-q 11 --large_window=30` 26,052,719 B (1.6943 bits/base, 318 s); xz -9e 26,886,924 B (1.7486);
zstd -19 no-newline 28,077,577 B (1.8260); zstd -19 with newlines 28,704,894 B (1.8668);
zstd -19 --long=27 28,010,903 B (1.8217).

**Quality** (89 symbols ASCII 34..123; held-out):

| Model | plug-in | held-out | bytes |
|---|---:|---:|---:|
| H(q\|prev1) | 3.759813 | 3.758709 | 57.796 MB |
| H(q\|prev1,prev2) | 3.710143 | 3.713393 | 57.099 MB |
| H(q\|prev1..3) | 3.668440 | 3.738317 | 57.482 MB |
| H(q\|prev1..4) | 3.483297 | 3.945194 | 60.664 MB |
| H(q\|prev1,next1) | 3.139235 | 3.141524 | 48.306 MB (bidirectional bound) |
| H(q\|prev1,prev2,base) | 3.678159 | 3.692987 | 56.785 MB |
| H(q\|prev1,prev2,base,hp8) | 3.638102 | 3.680126 | 56.588 MB |
| H(q\|prev1,prev2,base,hp8,pos64) | 3.561522 | 3.745220 | 57.589 MB (overfits) |
| Context mixing (p1,p2,p_bh,p3,p5) | — | 3.641815 | 55.999 MB |
| Test-tuned mixing | — | 3.637743 | 55.936 MB |

Bidirectional `H(q|prev1,next1)` 3.1415 is not causally achievable: parity/stride-2 pays 4.2926
for the even skeleton and totals 3.7179; coarse+residual two-pass b=1 3.7165; stride 4/8/16
3.7273/3.7284/3.7299. Homopolymer-conditioned deltas lose: `H(d|prev_delta)` 3.8744,
`H(d|prev_delta,hp8,posq)` 3.8600; second difference 4.3020/4.1713/4.3010. RLE loses: bases
H(base)=1.9879, H(runlen)=1.2481, simple 2.2636, cond prevbase 1.9264, cond prevbase+prevrunlen
1.9234 (vs order-8 1.8170); qualities H(val)=5.1312, H(runlen)=0.9766, simple 4.7185, cond
prevval 3.7443, cond prevval+prevrunlen b8 3.7326 (vs order-2 3.7134). Position quartiles lose:
`prev1,prev2,base,hp8,posq` 3.7235/3.7478; `prev1,hp8,posq` 3.7390; `bh_near_end` 3.6814;
`bh_pos_half` 3.6973; `bh_gc4` 3.7012.

**Headers/lengths.** Header template `@<uuid> runid=<40hex> sampleid=no_sample read=<int>
ch=<int> start_time=<ISO8601>`; UUID 122 random bits/record = 59,261.5 B; read H_MM 11.8177
bits/rec (5,740.4 B); ch 10.8205 (5,256.0 B); start_time 9.6328 (4,679.1 B); header total H_MM
74,937.1 B / range 78,574.9 B; zstd -19 108,390 B; xz -9e 105,164 B. Lengths H_MM 12.2985
bits = 5,974.0 B; log2 range 17.1933 bits = 8,351.6 B; varint 10,422 B.

**Total floor combinations** (header range 78,575 + lengths 8,352 = 86,927 B):

| Sequence | Quality | Total bytes | MB |
|---|---|---:|---:|
| brotli q11 lw30 (26,052,719) | mixed 3.641815 (55,998,623) | **82,138,269** | **82.14** |
| brotli q11 lw30 | base_hp8 3.680126 (56,587,715) | 82,727,361 | 82.73 |
| brotli q11 lw30 | order-2 3.713393 (57,099,247) | 83,238,893 | 83.24 |
| xz -9e (26,886,924) | mixed 3.641815 | 82,972,474 | 82.97 |
| xz -9e | order-2 | 84,073,098 | 84.07 |
| order-10 held-out (27,115,797) | mixed 3.641815 | 83,201,347 | 83.20 |
| order-10 held-out | base_hp8 | 83,790,439 | 83.79 |
| order-8 held-out (27,938,966) | order-2 | 85,125,140 | 85.13 |
| order-6 plug-in (28,856,240) | order-2 | 86,042,414 | 86.04 |
| brotli q11 lw30 | bidirectional bound 3.141524 (48,305,864) | 74,445,509 | 74.45 |

**Cross-read dictionary / overlap.** Canonical k=21 distinct 79.6%, 2D/N 1.591 bits/base; De
Bruijn unitig bounds 2.61 bits/base (k=21), 2.45 (k=31), 11.46 (k=15); LZ scans (MIN_MATCH=16):
forward unlimited 27,797,861 match bytes, ideal 1.7610 bits/base; RC unlimited 26,298,611 bytes,
1.8222 bits/base; RC 8 MB blocks 25,151,791 bytes, 1.8311; RC 16 MB 25,618,446 bytes, 1.8280;
long matches ≥ 64 bp cover ~1.0% of bases (≥ 128 ~0.37%, ≥ 256 ~0.12%, ≥ 1024 0); max match
3,382 bp; RC adds only ~0.1–0.2 MB. FASTQ E overlap scan (k=15, w=10, 8 MiB, min 32, mm≤1):
142,850 matches, 8,314,717 bases (6.76%), mismatch 3.70%, max 1,255; Δ vs order-8 −48,151 B,
Δ vs order-10 +399,479 B; k=19: 143,629 matches / 8,345,717 bases, −45,939 / +402,442; 16 MiB:
158,095 / 9,312,011 (7.57%), −86,283 / +408,072; exact-only 162,423 / 7,463,614 (6.07%), +7,075 /
+430,753; min 128: 1,786 / 468,223 (0.38%), −50,480 / −12,841. Only 19 reads have a match ≥ 512
bp; 1 read ≥ 1024 bp. FASTQ B overlap: 14,894,141 minimizers (k=19, w=32); 3,731/3,886 reads
share a minimizer; 19-mer hit rate 6.60%; exact matches ≥ 30 bp cover 8.18% of bases (20,193
matches, mean 39.3 bp, max 375); mismatch-tolerant 14.13% at ~75–80% identity (3,952 alignments,
mean 187.2 bp, max 1,791). Token cost ~1.47 bits/base on 14% of bases vs 1.83 static order-8 →
~0.5–0.8 MB max, far short of the 5.25 MB needed for 80 MB.

### 4.2 Track results

#### F1 — FASTQ A: columnar + rANS → FQZ1 (`jam_01MAQHQ8MGHYHREEHRHNC3MMEZ`)

- **FQZ1** single-block **86,179,820 B** = 2.862x = 5.6046 bits/base = 12.8% below zstd -19 =
  22.8% below gzip -9; breakdown hdr 90,915 + seq 28,136,167 + qual 57,952,690 + 48 B; enc
  156–168 / dec 373–389 MB/s, RSS 800 MB in-memory / 548 MB conformance, 12/12 PASS.
- Integrated `src/fastq/{seq,qual,headers,codec}.blood`: 8M default (30 blocks) **87,700,166 B**
  = 2.812x = 5.703 bits/base = 11.3% below zstd -19 = 21.3% below gzip -9; bench 1T enc 158.1 /
  dec 362.0, 4T enc 500.9 / dec 657.3, RSS 1230.5 MB; streaming 1T 26.9 MB / 4T 58.9 MB;
  conformance 1T dec 374.8, 4T 615.6, auto-4t 646.3, 12/12 PASS. Per-block overhead vs
  single-block +1.52 MB (30 blocks' tables ~1.12 MB + ~0.40 MB model estimation).
- Auto-k: `choose_k(total_bases)` k=4 (<2M), 5 (<3.3M), 6 (<14M), 7 (<44M), 8 (else); 8 MiB
  blocks pick k=6 (16 KB table) instead of k=8 (262 KB), saving ~6.4 MB over 30 blocks.
- Rejected: quality min-freq-16 clamp (+9.3 MB); seq decode k=8 vs k=6 (k=6 32 KB table fits L1,
  total dec 467 MB/s at +0.74 MB; default k=8 best size, `--seq-k 6` speed option); 16 MiB
  blocks 87,277,203 B but enc RSS 100.2 MB; 32 MiB 86,969,362 B but enc RSS 129.9 MB; 8 MiB is
  the right default for < 64 MB.
- Fixes: non-template header regression (`rcnt == 0` / `scnt == 0` allowed; 15/15 valid cases;
  `attack_fastq` 555/555 clean_fail); zero-length FASTQ no-newline; hardened decode (bounds on
  `unpack_bits`, header counts, varints, offsets); `HdrParsed` no longer `@derive(Copy)`.

#### F2 — FASTQ B: competing columnar codec → FQZ2 (`jam_01MAQHQ8VHYR4A7DPDSD7J9279`)

- **fq-compete FQZ2 85,225,679 B** = 2.893x = 5.543 bits/base = 13.8% below zstd -19 = 23.5%
  below gzip -9; breakdown hdr 99,756 + len 10,422 + seq 28,097,662 (1.8273 b/base) + qual
  57,017,811 (3.7080 b/qual); enc 114–119 / dec 214–236 MB/s; conformance 109.7 / 207.1 MB/s,
  1.26 GB, 12/12 PASS. Integrated as `src/fastq/b_*.blood` (decode-only now; FQZ3 supersedes in
  dispatch).
- Design: header tokenizer (LIT/NUM/HEX/UUID + shape dict + long-hex dict + delta varints +
  order-0 byte rANS), sequence order-8 static rANS (M=256, 4 groups), quality
  `prev1+base+hp7+prevbase` (2,692 contexts, M=4096, coarse 256-bucket table + fc, sparse table
  order-0 rANS, 3 group streams), store-mode fallback.
- Rejected: pos4 3.7030, posq4 3.7059, posq8 3.7096, hp10 3.7023 (no gain); qrun4 2.9711
  (invalid leakage); read-level mean-quality buckets rb4 3.6981 stream 56.72 MB + table 418 KB →
  57.14 MB, rb8 57.40 MB; order-2+base+hp2 3.6786 stream 56.02 MB + table 3,029 KB raw → 57.68
  MB; delta coding 3.7212; nextbase 3.6872 → 56.90 MB (~90 KB gain); nextbase+prev2base 3.6697 →
  56.92 MB; nbsame 56.751 MB + 397 KB → 56.940 MB; nbprev 56.705 MB + 397 KB → 56.894 MB;
  nbsame+nbprev 56.640 MB + 476 KB → 56.866 MB (best static alternative, ~126 KB gain, slower);
  M=8192 56.959 MB (~33 KB), M=16384 56.953 MB; order-9 static 27.42 MB + 0.98 MB table = 28.4 MB
  (worse than order-8 28.10 MB); order-9 delta 8.2 bits/value; order-8 delta from order-7 7.85
  bits/value = 193 KB + 55 KB table (no gain); hybrid order-9 top-N 4,096/16,384/65,536 → 212/385/
  563 KB gain for 16/66/262 KB table (not implemented, would land ~84.9 MB); header variants B
  (89,917 B) / C (81,340 B + ~1.5 KB) not implemented.
- Static-model floor ~85.0–85.2 MB; CM quality + order-10 seq would land ~83 MB at ~5 MB/s (fq-cm
  territory), not a win for fq-compete's speed niche.

#### F3 — FASTQ C: entropy floor + dictionary (`jam_01MAQHQ923GPK39BX24SBE7QWQ`)

- Analysis only (floors in §4.1); conformance prototype `experiments/fq-dict` **90,563,210 B** =
  2.72x = 5.890 bits/base, enc 47.5* / dec 55.7* MB/s, RSS 1.02 GB, 12/12 PASS, not integrated.
- Verdict: < 80 MB not reachable with measured causal models; best measured causal total
  82,138,269 B = 82.14 MB (brotli seq + mixed qual + header + lengths); realistic fast-codec
  total ~83–84 MB; current leaders 85.25–86.18 MB are ~2–3 MB above the floor; remaining gains
  are quality context mixing (~1–1.5 MB) and sequence match/LZ modeling (~1–2 MB), not cross-read
  dictionary.
- Rejected: cross-read dictionary (canonical k=21 distinct 79.6%, unitig bound 2.61 b/base,
  De Bruijn k=21 2.608, k=31 2.453, k=15 11.46; 2D uniform 1.858/1.871 above order-8 1.817);
  homopolymer-conditioned quality deltas (3.860–3.874); RLE (bases 1.9234, quals 3.7326);
  position quartiles (3.7235–3.7478); two-pass/parity (3.716–3.730); order-3/4 alpha tuning
  (3.7138–3.7143 / 3.804–3.892); bidirectional bound 3.1415 not causally achievable.

#### F4 — FASTQ D: quality context mixing + adaptive arithmetic + high-order sequence → FQZ4 (cm) (`jam_01MAQHRAHYF9X52BFDY15H9NDS`)

- Experiment `experiments/fq-cm/fq_cm`: **81,940,054 B** = 5.3289 bits/base = 3.010x = **17.11%
  below zstd -19** = 15.43% below zstd -22 = 26.47% below gzip -9; enc 4.0 / dec 3.3 MB/s, RSS
  1.29 GB, 12/12 PASS, rank 1. Breakdown: headers 95,263 + sequence 25,872,482 (1.6826 b/base)
  + quality 55,972,279 (3.6401 b/qual) + 30 B framing.
- Integrated as **FQZ4** (`src/fastq/{cm_codec,cm_qmix,cm_smix}.blood`; dispatch hook in
  `src/fastq/codec.blood` for template-header inputs ≥ 16,777,216 B with ovl/columnar fallback;
  decode FQZ4): **81,940,062 B** (8 B raw_len prefix) = 5.3289 bits/base = 3.010x, conformance
  enc 3.5* / dec 3.4* MB/s, RSS 1.44 GB, 12/12 PASS, rank 2. CLI: 16M 83,059,897 B (15 blocks,
  bench 1T 1.4/2.4, 4T 5.1/4.0 MB/s, 3.03 GiB RSS at loadavg 46.6); 32M 82,764,716 B (8 blocks,
  enc 96 s / dec 117 s 1T); 64M 82,311,743 B (4 blocks, enc 74.4 s = 3.31 MB/s, dec 86.1 s =
  2.86 MB/s, SHA-256 exact). Speed 3.3–4.0 MB/s, RSS 1.29–1.44 GB.
- Design: quality 8-model logistic mixer (order-0/1/2, `(prev1,prev2,base,hp4)`,
  `(prev1,prev2,qrun4)`, `(prev1,prev2,hp4,qrun4)`, kmer3/kmer5 hashes 2^18) + KT counts
  (alpha=0.5, halving 1024) + APM (node × prev1 bucket 8 × 33 bins); sequence 9-model mixer
  (order-4/6/8/9/10, hash order-12/14/16 2^20 each) + match model (16-mer hash 2^22, 21
  contexts) + APM; LZMA-style 32-bit binary range coder; template headers with UUID raw + varint
  read/ch/time-delta/length, raw-header/plus fallback.
- What won: quality mixer 5 models 3.6713 → +o2+hp+qrun 3.6613 → +kmer3/kmer5 3.6401 (55,972,279
  B); sequence mixer 6 models 1.7215 → +order-14/16 → +match model 1.6826 (25,872,482 B; match
  model alone −599,025 B; 18.44% of bases in matches ≥ 16, accuracy 60.2% at len 16 → 98.5% at
  65+); APM prev1 w2 r6 best. Rejected: hp8 cap (+60 MB table, −16 KB), kmer hash 2^19 (+268 MB,
  −25 KB), order-5/7 extras, order-20 extra, canonical RC contexts (1.8705 vs 1.7859 at
  order-10), shared 19-mers across reads only 2.11%, match table 2^23 (−49 KB, not applied).
- < 80 MB not reached: 1,940,054 B above 80 MB; reaching 80 MB would need quality ≤ 3.5028
  bits/qual (best causal 3.6401) or sequence ≤ 1.5593 bits/base (best measured 1.6826); causal
  floor ~82.0–82.14 MB. FQZ4 is 198,215 B below FASTQ C's held-out 82.14 MB estimate.
- Hardening (final build): 4 HIGH trap classes fixed in `src/fastq/cm_codec.blood` +
  `src/fastq/cm_smix.blood` — (a) `decode_fast` bounds-checks `hdr_len`/`seq_len`/`qual_len`
  before `read_u32_le`; (b) `SMix.new` caps capacity and `decode_fast` validates
  `total <= raw_len` and `n <= raw_len/4 + 1` before allocating; (c) `read_varint`
  bounds-checks `pos < src.len()`; (d) `read_varint` guards `shift >= 64`. Malformed input
  fails `CodecError.Invalid { reason: "fastq cm" }`; 6 regression tests in
  `tests/fastq_cm_tests.blood`; repros `fq4_trunc30`/`fq4_oom_total`/`fq4_oom_n`/
  `fq4_varint2` exit 1; FQZ4 payload fuzz 1,455/1,455 clean_fail, 0 traps; `attack_fq_cm` 7
  clean; quick container mutation fuzz 1,470 cases (1,176 clean_fail, 294 timeout at 5 s cap,
  0 traps); conformance `fq-cm` + `integrated-fastq` PASS 12/12; corpus round-trip 81,940,054 B
  (fq-cm) / 81,940,062 B (integrated) SHA-256 `417e1b94…`; 64M CLI 82,311,743 B (bytes
  unchanged by hardening).
- Report: `reports/jam_01MAQHRAHYF9X52BFDY15H9NDS.md` (2026-12-26 03:07 UTC).

#### F5 — FASTQ E: overlap matching + homopolymer quality → FQZ3 (`jam_01MAQMXZ7A3VKV3AWJFFS0HKNR`)

- **FQZ3** single-block **84,083,779 B** (experiment) / **84,083,787 B** (integrated-fastq) =
  2.93x = 5.468 bits/base = 14.9% below zstd -19 = 24.5% below gzip -9 = 1.2% below SPRING;
  breakdown hdr 99,756 + len 10,422 + seq 27,363,137 (1.7795 b/base) + qual 56,610,436 (3.6816
  b/qual); conformance enc 44.5* / dec 52.4* MB/s (experiment 50.8/52.2; 48–56 MB/s), RSS 1.29
  GB, 12/12 PASS.
- Integrated `src/fastq/ovl_*.blood` (`FQZ3`, `OVL_THRESHOLD = 16_777_216`): 16M 86,521,250 B
  (bench 1T 34.3/62.0, 4T 68.4/156.2, RSS 1688.5 MB bench / 274 MB streaming); 32M 85,690,004 B;
  64M 85,036,759 B = 2.900x, bench 1T 38.9/54.9, 4T 73.5/146.7, RSS 2385.0 MB. These 16M/32M/64M
  rows are from the pre-FQZ4 build; FQZ3 is superseded for blocks ≥ 16 MiB by FQZ4 (cm) and
  remains the fallback/decode path (non-template headers, decode of existing FQZ3 containers).
- Design: sequence hierarchical pruned order-7 base + selected order-8/9/10 contexts (M=256, cost
  32 bits/ctx; selected {8: 20,938, 9: 36,663, 10: 49,258}); quality hierarchical pruned
  `B2=(prev1*5+base)*7+hp7` → `C2=B2*9+d2` → `C3=C2*5+prev_base` → `C4=C3*4+qrp4` →
  `C5=C4*5+next_base` (M=4096, cost 384 bits/ctx, greedy marginal-KL quantization, sparse table
  layout A, field-conditioned order-0 rANS table coder); 4/5 group rANS streams; header/length
  kept from fq-compete.
- Rejected: overlap/LZ matching (see §4.1; −48 KB vs order-8, +399 KB vs order-10; no long-read
  overlaps); full order-9/order-10 sequence tables (order-9 net +314 KB vs order-8; order-10 net
  +89 KB vs order-9 at 4 B/ctx); full order-2 quality model (3.64054 b/q but 2.48 MB raw table →
  net worse); posq/near_end/p2b4/qrun6; 5-value qrp4 bug fixed to 4 buckets; naive
  floor+min1+adjust-argmax quantization (ql 0.01313 vs greedy 0.01264); 16-bit counts/dense
  level-2/3 arrays (memory); order-11 M=512 cost=48 27.313 MB (~50 KB better, needs 16–32 MB
  lookup, not implemented).
- Why 16 MiB threshold: FQZ3 loses at 8 MiB (87,830,174 vs FQZ1 87,707,343 codec bytes,
  +122,831 B) and is slower (54/61 vs 154/343 MB/s) with higher RSS (77 MB vs ~64 MB target);
  wins at 16 MiB (86,510,737 vs 87,277,203), 32 MiB (85,675,767 vs 86,969,362), 48 MiB (85,256,938
  vs 86,400,964), 64 MiB (85,036,455 vs 86,091,467).

### 4.3 FASTQ rejected ideas (master list)

| Idea | Measured result | Why rejected |
|---|---|---|
| Cross-read overlap / LZ tokens | 6.76% bases matched (k=15, 8 MiB); −48,151 B vs order-8; +399,479 B vs order-10; 16 MiB −86,283 / +408,072 | 0.04x coverage, no long overlaps; token cost eats gain |
| Cross-read dictionary (canonical/De Bruijn) | canonical k=21 distinct 79.6%, 2D/N 1.591; unitig bound 2.61 b/base; De Bruijn k=21 2.608, k=31 2.453, k=15 11.46 | Worse than order-8/10/brotli |
| Homopolymer-conditioned quality deltas | 3.860–3.874 bits/qual | Worse than order-2 3.7134 |
| Quality RLE | 3.7326 bits/qual; base RLE 1.9234 bits/base | Worse than order-2 / order-8 |
| Position quartiles / near-end / p2b4 | 3.7235–3.7478 | Overfit / no gain |
| Bidirectional quality (prev1,next1) | 3.1415 bound; parity 3.7179; two-pass b=1 3.7165 | Not causally achievable |
| Full order-2 quality static | 3.64054 b/q but 2.48 MB table | Table cost wipes out gain |
| Full order-9/10 sequence static | order-9 27.42 MB + 0.98 MB table = 28.4 MB; order-10 table ~4 MB | Table cost wipes out gain |
| Order-9 delta from order-8 / order-8 delta from order-7 | 8.2 / 7.85 bits/value | No gain |
| Header variants B/C | 89,917 B / 81,340 B + ~1.5 KB | Not implemented (small gain) |
| Next-base quality features | ~90–126 KB gain | Slower decode; not adopted |
| 16 MiB blocks in FQZ1 | 87,277,203 B but enc RSS 100.2 MB | Over 64 MB streaming target |
| fq-dict adaptive range coder | 90,563,210 B | Worse than FQZ1/FQZ2/FQZ3 |
| FQZ4 (cm) as 8 MiB default | 81,940,062 B single-block at 3.3–4.0 MB/s, 1.29–1.44 GB RSS vs FQZ1 87,700,166 B at 424 MB/s 1T / 26.5 MB RSS | Integrated only for blocks ≥ 16 MiB; far outside the 300 MB/s streaming target at 8 MiB |

## 5. Container, pipeline, performance, verification

### 5.1 Spine (`jam_01MAQHQ7HF35C1KZKRTPTYSAFY`)

- ONTZ v1 container (`src/container.blood`): 16-byte file header, 40-byte block frames, 24-byte
  index entries, `OIDX` footer + `ONTZEND1`; refinement types (`Version`, `BlockSize`, `FileCodec`,
  `BlockCodec`, `HdrLen`, `RawLen`, `CompLen`); CRC32C + XXH64 per block; header CRC32C stored in
  the trailing u32 slots (file: CRC of first 12 bytes; block: CRC of first 36 bytes);
  `decode_block_slice_hw` uses hardware CRC32C.
- Checksums (`src/checksum.blood`, `src/checksum_hw.c`): CRC32C slicing-by-8 + streaming XXH64;
  hardware CRC32C 4-way PMULL/PCLMUL, 14.1 GB/s from Blood, 15.7 GB/s standalone; ~4–5% streaming
  decode gain; `bench --breakdown` on `signal-speed`: `codec_decode` 777.0 MB/s, `comp_crc32c`
  6323.9 MB/s, `raw_crc32c` 6278.8 MB/s, `raw_xxh64` 13555.1 MB/s.
- CLI: `enc`, `dec`, `info`, `bench`, `selftest`, `pod5-to-ontr`; codecs `auto|signal|signal-fast|
  signal-rice|signal-levels|signal-speed|signal-speed-rice|signal-kalman|signal-max|signal-edge|
  signal-scm|fastq|store|delta`; `--signal-mode max|fast|rice|levels|speed|speed-rice|edge|scm`
  (aliases `kalman`, `dwell`); `--block-size` 1024..64 MiB; `--threads` 1..64; `--breakdown`.
- Fixes: same-path data loss (exit 2, sha256 unchanged; same path/symlink/hardlink/pod5-to-ontr);
  `info` footer overflow (`CodecError.Invalid { reason: "footer length mismatch" }`); `raw_len`
  DoS (`CodecError.Invalid { reason: "raw length exceeds block size" }`, 2.49 MB RSS vs 811.6 MB);
  FASTQ zero-length seq no-newline (7 B round-trip); generic BlockReader slicing; signal read_id
  `ONTR` headerless (explicit `has_header`); legacy rice escape (refill while `nbits <= 32`);
  FASTQ non-template headers (`rcnt/scnt == 0` allowed; 15/15 valid cases).
- Perf patch applied (from perf handoff): `src/io.blood` channel pipeline (`fork` +
  `for_n_unordered` + `Channel` cap 4 + in-order writer), raw-buffer pool
  (`decode_block_slice_hw_into`), `initial_inflight` 1M/2M = 8, 4M/8M = 3; `max_inflight` 1M =
  10, 2M = 8, 4M/8M = 3; `src/checksum.blood` pure-Blood 2× unrolled `xxh64_u2` (~24.5 GB/s vs
  `std.hash` ~13.6–14.4 GB/s). 8T 2 MiB streaming: 2.92 GB/s devnull at 52.6–61.1 MB RSS, 2.64
  GB/s pipe at 51.1–60.9 MB; 1T 2 MiB 704 MB/s devnull / 658 MB/s pipe.
- Red-team trap fixes: SFSH rANS freq table validation (`src/signal/speed.blood`), SLVL freq sum
  + metadata validation (`src/signal/levels.blood`), SDW1 bounds checks (`src/signal/dwell.blood`),
  `--codec signal-edge` mode 6 in `make sync-codecs` (`src/codec_glue.blood`); regression tests
  added.
- FQZ4 (cm) hardening (`src/fastq/cm_codec.blood`, `src/fastq/cm_smix.blood`): (a) `decode_fast`
  bounds-checks `hdr_len`/`seq_len`/`qual_len` before `read_u32_le`; (b) `SMix.new` caps
  capacity and `decode_fast` validates `total <= raw_len` and `n <= raw_len/4 + 1` before
  allocating; (c) `read_varint` bounds-checks `pos < src.len()`; (d) `read_varint` guards
  `shift >= 64`. Malformed input fails `CodecError.Invalid { reason: "fastq cm" }`; 6 regression
  tests in `tests/fastq_cm_tests.blood`; repros `fq4_trunc30`/`fq4_oom_total`/`fq4_oom_n`/
  `fq4_varint2` exit 1; FQZ4 payload fuzz 1,455/1,455 clean_fail, 0 traps; `attack_fq_cm` 7
  clean; quick container mutation fuzz 1,470 cases (1,176 clean_fail, 294 timeout at 5 s cap,
  0 traps); conformance `fq-cm` + `integrated-fastq` PASS 12/12; corpus round-trip 81,940,054 B
  (fq-cm) / 81,940,062 B (integrated) SHA-256 `417e1b94…`; 64M CLI 82,311,743 B.
- Auto-mode ONTR fallback (`src/io.blood` / `src/container.blood`): `--codec auto` validates
  an ONTR magic/version prefix as a complete ONTR stream; a generic file that merely starts with
  `ONTR\x01\x00\x00\x00` falls back to generic DELTA/STORE (`auto_fake_ontr.bin` 48 -> 142 B
  delta=1, byte-exact round-trip). Explicit `--codec signal` still rejects malformed ONTR;
  regression test in `tests/container_tests.blood`.
- Final gate: `blood check` ok, `blood lint` 0 findings, `blood test` 129/129, `blood build` ok,
  `selftest` 9/9; `build/ontzip` 1,282,819 B, sha256
  `2da1d505bc006dcbe5e7669f80d769e5b6cc1302d4f3e754f3fe65c4da779e43`; `make linux` →
  `build/ontzip-linux` 1,692,240 B static x86-64 ELF stripped, sha256
  `f71b453ca4b67ce3ec136de573d8f4ad124f827cf93963fc34c6dec8f4ff6731` (BLOOD_CPU=x86-64-v3),
  vendored zstd 1.5.7.

### 5.2 Perf (`jam_01MAQHRB76939AAATZPJFC1J73`)

- Dwell in-memory decode 523–581 MB/s (56,732,764 B, 6.568 b/s); Rice fast path 642–647 MB/s
  (59,225,436 B, 6.857 b/s, +4.4% size); root default at 22:53 was kalman 81–85 MB/s bench.
- Parallel decode prototype: 1.94 GB/s at 63.7 MB RSS (2 MiB blocks, 12T, inflight 8, no stdout);
  2.09–2.14 GB/s at 80–84 MB; with stdout 1.5–1.6 GB/s at 59–67 MB; 2.5 GB/s at < 64 MB not
  reached in the prototype (root `max_inf=4` cap, per-block buffers, batch barrier).
- SIMD: hot dwell predictor/rANS loop negative (predictor ~1.0x; rANS state update 0.85x;
  latency-bound); SIMD wins on gather-free kernels: baseunpack 11.8x, DNA histogram 8.8x,
  basepack 5.5x, zigzag 2.2x, CRC32C PMULL 95.6 GB/s vs 6.53 slicing-by-16.
- Perf patch applied to root (`src/io.blood` + `src/checksum.blood`): channel pipeline + raw
  pool + inflight caps (initial 1M/2M = 8, 4M/8M = 3; max 1M = 10, 2M = 8, 4M/8M = 3) + pure-
  Blood `xxh64_u2`. Final root streaming (`signal-speed`, 8T): 2 MiB devnull 2.92 GB/s at
  52.6–61.1 MB RSS, pipe 2.64 GB/s at 51.1–60.9 MB; 1 MiB devnull 2.95 GB/s at 56.8–64.1 MB,
  pipe 2.60 GB/s at 50.6–53.1 MB; 1T 2 MiB 704 MB/s devnull / 658 MB/s pipe at 13.6–14.7 MB;
  4T 2 MiB 2.64 GB/s devnull / 2.36 GB/s pipe at 49.6–62.1 MB; 4M/8M 8T devnull 1.70/1.73 GB/s
  at 45–52/60 MB. The patch trades ~6–11% devnull throughput at 8T for 12–20 MB lower RSS and
  +9–14% pipe throughput; all measured streaming RSS values are ≤ 64.1 MB (61.1 MiB); 2 MiB is
  the recommended fast config. Bench signal-speed 8T dec 2492.5 MB/s (earlier 2651/3107), 1T
  600.7 MB/s.

### 5.3 Red team (`jam_01MAQHRBGSA71G4MX4FBAQWX5R`)

- Findings fixed and verified on the final build: FASTQ non-template headers (`rcnt/scnt == 0`
  allowed; 15/15 valid cases; `attack_fastq` 555/555 clean_fail); signal read_id `ONTR` magic
  (explicit `has_header`; 56 combinations pass); legacy rice escape (refill while `nbits <= 32`;
  repro decodes 207 → 74 B); `info` footer overflow (`CodecError.Invalid`); `raw_len` DoS
  (`CodecError.Invalid`, 2.49 MB RSS); zero-length FASTQ no-newline (7 → 167 → 7 B); same-path
  guard (exit 2, sha256 unchanged); lint 0 findings.
- Trap classes found by payload fuzz and fixed on the final build:
  SFSH rANS (`--codec signal-speed`): `build_dec_from_freq` wrote past the 32,768-entry decode
  table when a corrupted freq table summed > `RANS_T` (8192); fix validates each freq ≤
  `RANS_T` and each context sum 0 or exactly `RANS_T`, else `CodecError.Invalid { reason: "bad
  rANS freq table" }`; regression test `speed rejects corrupt freq table and n_records`
  (`tests/signal_speed_tests.blood`); repro exits 1; payload fuzz signal-speed 1449/1449
  clean_fail, signal-speed-rice 1435/1435, corpus 2910/2910, 0 traps.
  SLVL (`--codec signal-levels`): `build_tables` wrote past `lut` when a corrupted freq table
  summed > `TOT` (4096); fix validates per-context sum == `TOT`, `total_n`/`raw_len`
  consistency, `fc == 0` guard, renorm loop bound, else `CodecError.Invalid { reason: "levels
  length mismatch" }` / `levels bad stream`; 3 new regression tests in `tests/levels_tests.blood`;
  repro exits 1; payload fuzz signal-levels 1222/1222 clean_fail, 0 traps.
  SDW1 (`--codec signal-fast`): `dec_fast`/`dec_fast_tail` called `load_u16_le` without checking
  `sp + 2 <= stream.len()` (91 traps in payload fuzz); fix bounds-checks the load and raw bit
  read, progressive length checks, else `CodecError.Truncated`; regression test `signal dwell
  corrupted payloads fail cleanly` in `tests/signal_tests.blood`; repro exits 1; payload fuzz
  signal-fast 1454/1454 + 1455/1455 clean_fail, 0 traps.
  `--codec signal-edge` / `--signal-mode edge` failed `CodecError.Unsupported { codec: 1 }`
  because `make sync-codecs` emitted modes 0..5 only; fix emits mode 6 (`encode_edge_into` /
  `encode_edge_into_hdr`); verified `--codec signal-edge` and `--signal-mode edge` both produce
  56,273,581 B, 16 blocks, `SEDG`, SHA-256 `b647f6ca…`.
  FQZ4 (cm) (`--codec fastq`, ≥ 16 MiB template-header inputs): 4 HIGH trap classes fixed in
  `src/fastq/cm_codec.blood` + `src/fastq/cm_smix.blood` — (a) `decode_fast` bounds-checks
  `hdr_len`/`seq_len`/`qual_len` before `read_u32_le`; (b) `SMix.new` caps capacity and
  `decode_fast` validates `total <= raw_len` and `n <= raw_len/4 + 1` before allocating;
  (c) `read_varint` bounds-checks `pos < src.len()`; (d) `read_varint` guards `shift >= 64`.
  Malformed input fails `CodecError.Invalid { reason: "fastq cm" }`; 6 regression tests in
  `tests/fastq_cm_tests.blood`; repros `fq4_trunc30`/`fq4_oom_total`/`fq4_oom_n`/
  `fq4_varint2` exit 1; FQZ4 payload fuzz 1,455/1,455 clean_fail, 0 traps; `attack_fq_cm` 7
  clean; quick container mutation fuzz 1,470 cases (1,176 clean_fail, 294 timeout at 5 s cap,
  0 traps); conformance `fq-cm` + `integrated-fastq` PASS 12/12; corpus round-trip 81,940,054 B
  (fq-cm) / 81,940,062 B (integrated) SHA-256 `417e1b94…`; 64M CLI 82,311,743 B.
  Auto ONTR fallback (`--codec auto`): a generic file starting with `ONTR\x01\x00\x00\x00`
  is validated as a complete ONTR stream and falls back to generic DELTA/STORE
  (`auto_fake_ontr.bin` 48 -> 142 B delta=1, byte-exact round-trip); explicit `--codec signal`
  still rejects malformed ONTR; regression test in `tests/container_tests.blood`.
- Fuzz counts on the final build: case suite 627 checks (410 ok, 181 clean_fail, 36
  accepted_invalid, 0 traps, 0 wrong_roundtrip); payload fuzz all signal codecs (SEDG/edge, SCM1,
  SFSH rANS, SFSH rice, SLVL, SDW1, SFST rice, SKAL) 0 traps; FQZ1/FQZ3 0 traps; FQZ4
  1,455/1,455 clean_fail 0 traps; container fuzz quick 1,470 cases (1,176 clean_fail, 294
  timeout at 5 s cap, 0 traps); 36 accepted_invalid documented (4 signal ONTR edge, 10 FASTQ
  non-template/qual edge, 22 container info/raw_len edge). Earlier pre-fix runs: container fuzz
  18,608 mutations 0 traps; crafted FQZ1 attacks 555/555 clean_fail; FQZ1 payload fuzz
  1339/1339 clean_fail; FASTQ 3-block container fuzz 2449/2449 clean_fail; SKAL payload fuzz
  1339/1339 clean_fail; SKAL 13-block container fuzz 2447 mutations (2437 clean_fail, 10
  accepted_same, 0 traps); legacy SFST targeted attacks 147/147 clean_fail.
- Pre-integration fq-cm findings (7 traps + lossy round-trip in `tools/attack_fq_cm.py`) were
  against the separate `experiments/fq-cm/fq_cm` binary, not the integrated `src/fastq` codec;
  the integrated FQZ4 path passes conformance 12/12 and the final red-team fuzz on the final
  build is complete: 0 traps on all codecs.

### 5.4 Conformance (`tools/conformance.sh`, leaderboard 2026-12-26T00:17Z)

- Signal: `integrated-signal` 56,071,340 B = 6.492 b/s, enc 62.7* / dec 61.3*, RSS 418.2 MB,
  9/9 PASS, rank 1; `sig-cm` 56,071,340 B; `sig-edge` 56,221,896 B; `sig-levels` 56,229,696 B;
  `sig-kalman` 56,266,923 B; `integrated-cli-signal-1t` 56,273,581 B (86.0/92.2, 37.1 MB);
  `integrated-cli-signal-4t` 56,273,581 B (153.0/235.9, 66.8 MB); `sig-dwell` 56,732,772 B;
  `integrated-cli-auto-4t` 56,818,260 B (322.0/884.6, 59.6 MB); `sig-fast` 56,854,897 B;
  `sig-speed` 57,364,252 B (220.9*/748.5*, 37.3 MB). All 9/9 PASS.
- FASTQ: `fq-cm` 81,940,054 B = 5.329 b/base, 4.0/3.3, 1.29 GB, 12/12 PASS, rank 1;
  `integrated-fastq` 81,940,062 B (FQZ4, 3.5*/3.4*, 1.44 GB, 12/12 PASS, rank 2); `fq-overlap`
  84,083,779 B (50.8/52.2, 1.35 GB); `fq-compete` 85,225,679 B (109.7/207.1, 1.26 GB);
  `fq-columnar` 86,179,820 B (171.2*/365.6*, 548.0 MB); `integrated-cli-auto-4t` 87,700,166 B
  (279.8/646.3, 58.8 MB); `integrated-cli-fastq-1t` 87,700,166 B (158.7/374.8, 26.9 MB);
  `integrated-cli-fastq-4t` 87,700,166 B (263.3/615.6, 58.9 MB); `fq-dict` 90,563,210 B
  (47.5*/55.7*, 1.02 GB). All 12/12 PASS. No failures.

### 5.5 Bench (`jam_01MAQHR9HEAFG11X4K0YY0Q5HW`)

- `tools/bench.py` + `bench.sh`; all 7 baselines verified MATCH (VBZ 59,830,803; zstd-1
  117,798,039; zstd-3 113,685,781; zstd-19 98,851,859; zstd-22 96,890,094; gzip-9 111,431,629;
  columnar-zstd-19 94,117,881); selftest 14/14. Leaderboard `tools/leaderboard.md`; final codec
  rows in `docs/BENCHMARKS.md`.
- Specialized baselines (2026-12-26, all PASS SHA-256, independently re-verified): FLAC 1.5.0
  -8 59,259,707 B (6.8610 b/s, 0.95% below VBZ); zstd 1.6.0 -19 72,118,275 B; zstd --ultra -22
  71,042,005 B; BGZF 84,730,503 B (signal) / 101,482,702 B (FASTQ); gzip -9 85,876,641 B
  (signal); SPRING arm64 85,078,528 B (5.5330 b/base, strongest FASTQ baseline); CoLoRd 1.2.1
  -q org -p memory 90,024,198 B (4T) / 90,024,196 B (8T) (5.8546 b/base). BAM/CRAM N/A (no
  corpus, no BAM support). Handoff: `handoffs/bench/specialized_baselines.md`.

### 5.6 Verification (`verification.md`)

- `experiments/verify` 40/40; root `tests/verify_container_tests.blood` 26/26; `verify.spec`
  model proved 1511 states; root tests now 129/129 (with signal/FASTQ/levels/speed/ovl suites,
  the SFSH/SLVL/SDW1 regression tests, and `tests/fastq_cm_tests.blood` 6 FQZ4 hardening
  regression tests).

### 5.7 Cross-compile (`jam_01MAQHQ9NTSX34XZC91WD1781E`)

- `tools/build_linux.sh`: `blood build --target x86_64-unknown-linux-musl --emit ir` + `zig cc
  -target x86_64-linux-musl -static`; vendored zstd 1.5.7 amalgamation in `third_party/zstd/`;
  final tree `make linux` → `build/ontzip-linux` 1,692,240 B static x86-64 ELF stripped, sha256
  `f71b453ca4b67ce3ec136de573d8f4ad124f827cf93963fc34c6dec8f4ff6731` (BLOOD_CPU=x86-64-v3),
  no `INTERP`/`NEEDED`, no undefined `ZSTD_*`. Runtime execution on x86-64 Linux unverified
  locally (no qemu/Docker).

### 5.8 POD5 (`jam_01MAQHQ9C19ASV0XMMXKCS046T`)

- C11 POD5 reader + VBZ + ONTR writer in `src/ffi/pod5_reader.{c,h}`, `src/pod5/pod5.blood`,
  `tests/pod5_tests.blood` (7/7), `tools/pod5_reader.c`. `pod5-to-ontr --stride 4` byte-exact vs
  `corpora/signal_subset.ontr` (242 reads, 69,097,518 samples, 138,208,120 B). VBZ subset
  59,830,803 B = 0.8659 B/sample = 6.927 bits/sample; full file 244,780,185 B = 0.8657 B/sample.
  ONTR metadata 54 B (16 + 38), not 50.

## 6. Report index

Reports in `~/.capy/artifacts/captain-ontzip/reports/` (20 thread reports + verification):

| Report | Thread | Topic |
|---|---|---|
| `jam_01MAQHQ7HF35C1KZKRTPTYSAFY.md` | spine | container, CLI, streaming, hardware CRC32C, final gate |
| `jam_01MAQHQ7SV2R5G58RFFDN7BE07.md` | Signal A | Kalman + context rANS (SKAL) |
| `jam_01MAQHQ80GPZ5R0CDGDKQHAWA3.md` | Signal B | dwell segmentation (SDW1) |
| `jam_01MAQHQ875RKGW92ASRY9RMEV2.md` | Signal C | context mixing / bitplane / LPC → SCM1 |
| `jam_01MAQHQ8E57420XPAFE73GRNTT.md` | Signal D | fast Golomb-Rice + rANS + floor |
| `jam_01MAQHQ8MGHYHREEHRHNC3MMEZ.md` | FASTQ A | columnar + rANS (FQZ1) |
| `jam_01MAQHQ8VHYR4A7DPDSD7J9279.md` | FASTQ B | competing columnar (FQZ2) + floor |
| `jam_01MAQHQ923GPK39BX24SBE7QWQ.md` | FASTQ C | entropy floor + dictionary |
| `jam_01MAQHRAHYF9X52BFDY15H9NDS.md` | FASTQ D | quality context mixing + adaptive arithmetic + high-order sequence → FQZ4 (cm) |
| `jam_01MAQHQ9C19ASV0XMMXKCS046T.md` | POD5 | C reader + VBZ + ONTR |
| `jam_01MAQHQ9NTSX34XZC91WD1781E.md` | cross-compile | static Linux build |
| `jam_01MAQHR9HEAFG11X4K0YY0Q5HW.md` | bench | harness + leaderboard |
| `jam_01MAQHRA6M3S613E2GFW9S6D7C.md` | Signal E | levels (SLVL) |
| `jam_01MAQHRASMEJBRPBZW2MVMKX40.md` | docs | this document set |
| `jam_01MAQHRB76939AAATZPJFC1J73.md` | perf | profiling, SIMD, parallel decode |
| `jam_01MAQHRBGSA71G4MX4FBAQWX5R.md` | red team | corruption/fuzz, fixes |
| `jam_01MAQMXYEXRD10H7XTXFMC7D2Y.md` | Signal F | edge mask / jump delta / MAD / LPC / bitplane → SEDG |
| `jam_01MAQMXYSM360EME8C5SH03B86.md` | Signal G | noise-floor attack |
| `jam_01MAQMXZ7A3VKV3AWJFFS0HKNR.md` | FASTQ E | overlap + homopolymer → FQZ3 |
| `jam_01MAQMXZH2JGETX0KS9TB5X7WS.md` | Signal H | fast decode architecture → SFSH |
| `verification.md` | verification | property/model tests |

FASTQ D report (`jam_01MAQHRAHYF9X52BFDY15H9NDS.md`, 2026-12-26 03:07 UTC) documents the FQZ4
(cm) integration; the bench report (`jam_01MAQHR9HEAFG11X4K0YY0Q5HW.md`, 03:53 UTC) documents
the specialized baselines and FQZ4 16M/32M/64M rows.

## 7. Reproducibility

```sh
export PATH="$HOME/.blood/bin:$PATH"
cd /Users/Timothy/ontzip
blood check && blood lint && blood test && blood build -o build/ontzip
./build/ontzip selftest
# signal
./build/ontzip bench --codec signal --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal --block-size 32M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal --block-size 64M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec auto --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal-speed --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip enc --codec signal --block-size 8M --threads 4 corpora/signal_subset.ontr /tmp/sig8.ontz
./build/ontzip info /tmp/sig8.ontz
./build/ontzip dec --threads 4 /tmp/sig8.ontz - | shasum -a 256
# fastq (8M FQZ1; 16M/32M/64M FQZ4 (cm) — slow, ~75 s+ per encode)
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 8M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 16M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 32M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 64M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip enc --codec fastq --block-size 8M --threads 4 - /tmp/fq8.ontz
./build/ontzip dec --threads 4 /tmp/fq8.ontz - | shasum -a 256
# specialized baselines (see handoffs/bench/specialized_baselines.md)
tools/bench.sh run --corpus signal_raw --threads 1 --category specialized
tools/bench.sh stream --corpus fastq --category specialized
# conformance + cross-compile
tools/conformance.sh --all
make linux && shasum -a 256 build/ontzip-linux   # 1,692,240 B, f71b453c…
# experiments
experiments/sig-fast/bench/sigfast corpora/signal_subset.ontr both
experiments/sig-edge/bench/sigedge bench corpora/signal_subset.ontr
experiments/sig-cm/bench corpora/signal_subset.ontr static
experiments/sig-speed/bench/sigspd bench corpora/signal_subset.ontr both
gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-columnar/bench/fq-columnar bench -
gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-compete/fqcompete bench -
gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-overlap/bench/fq-overlap bench -
gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-cm/fq_cm encode | experiments/fq-cm/fq_cm decode | shasum -a 256
```

## 8. Final verdict

- **Signal**: SCM1 56,071,332 B = 6.4918 bits/sample = 6.28% below VBZ = 5.38% below FLAC 1.5.0
  `-8` (59,259,707 B = 6.8610 bits/sample, strongest specialized signal baseline) (single-block);
  SEDG 8M container 56,273,581 B = 6.5152 bits/sample = 5.95% below VBZ / 5.04% below FLAC -8;
  default auto/dwell 56,818,260 B = 6.5783 bits/sample = 5.04% below VBZ / 4.1% below FLAC -8;
  `signal-speed` 57,364,988 B = 6.6420 bits/sample at 602–704 MB/s 1T / 2.64–2.92 GB/s 8T at
  2 MiB blocks (streaming RSS 51.1–61.1 MB). Phase 2 target < 45 MB / < 5.2 bits/sample is below
  the measured causal floor (free-side-info noise floor 5.11–5.17; paying sigma side info 5.4547
  = 47.11 MB; best causal 6.4918).
- **FASTQ**: FQZ4 (cm) 81,940,062 B = 5.3289 bits/base = 17.11% below zstd -19 = 15.43% below
  zstd -22 = 26.47% below gzip -9 = 3.7% below SPRING (integrated for blocks ≥ 16 MiB; 64M
  82,311,743 B; 3.3–4.0 MB/s, 1.29–1.44 GB RSS); FQZ3 single-block 84,083,787 B = 5.468
  bits/base = 14.9% below zstd -19 (fallback/decode); default 8M FQZ1 87,700,166 B = 5.703
  bits/base = 11.3% below zstd -19 at 308–375 MB/s 1T (clean harness 424.1) / 578–646 MB/s 4T
  (clean harness 785.4), +3.1% vs SPRING. Phase 2 target < 80 MB is not reached: best 81.94 MB,
  1.94 MB above 80 MB; causal floor ~82.0–82.14 MB.
- **Container / speed / portability**: ONTZ v1 with hardware CRC32C (14.1 GB/s), perf patch
  (8T 2 MiB 2.92 GB/s devnull at 52.6–61.1 MB, 2.64 GB/s pipe at 51.1–60.9 MB; 1T 704/658 MB/s),
  streaming ≤ 64.1 MB (61.1 MiB) on measured configurations, 129/129 tests, selftest 9/9, 0 lint
  findings, conformance all PASS, static Linux binary 1,692,240 B (sha256 `f71b453c…`), workspace
  516 MB + tools 9.2 MB = ~525 MB.
- **Hardening / red team**: all previously reported traps fixed and verified on the final build
  — 3 signal codecs (SFSH rANS, SLVL, SDW1), 4 FQZ4 (cm) trap classes, and the `--codec auto`
  ONTR false positive (auto fallback to generic DELTA/STORE); regression tests added; case suite
  627 checks 0 traps; payload fuzz all codecs 0 traps; container fuzz quick 1,470 cases 0 traps;
  36 accepted_invalid documented.
