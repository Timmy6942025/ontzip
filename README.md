# ONTZ — Oxford Nanopore Genomic Compression Engine

ONTZ is a standalone, lossless compression suite for Oxford Nanopore Technologies (ONT) data,
written in [Blood](https://github.com/anomalyco/blood) v0.0.23. It targets two data types and one
container:

- **Raw signal** — int16 current traces at 4–5 kHz (ONTR v1 interchange, POD5 input). Goal: beat
  POD5/VBZ by **≥ 20–40% size** at **≥ 500 MB/s decode per core** (multi-GB/s parallel).
- **Basecalled reads** — FASTQ (4-line text). Goal: beat `zstd -19` and `gzip` by **≥ 30–50% size**
  at **≥ 300–600 MB/s single-thread decode**.
- **Container (ONTZ v1)** — seekable, checksummed (CRC32C + XXH64), independent 8/16 MiB blocks,
  stdin/stdout streaming with **< 64 MB constant RAM** on arbitrarily large streams, parallel block
  encode/decode.
- **Portability** — native macOS arm64 build plus local `make linux` cross-compile to a static
  `x86_64-unknown-linux-musl` binary via `zig cc` (no cloud CI, no Docker).

> **Status (2026-12-26 14:30 UTC, final).** The ONTZ v1 container, streaming/parallel pipeline,
> CLI (`enc`/`dec`/`info`/`bench`/`selftest`/`pod5-to-ontr`), CRC32C/XXH64 with hardware CRC32C
> (`src/checksum_hw.c`, 14.1 GB/s), POD5 C reader, signal codecs (`SEDG`, `SCM1`, `SLVL`, `SFSH`
> rANS/Rice, `SDW1`, `SFST`, legacy `SKAL`), FASTQ codecs (`FQZ1`, `FQZ4` (cm), `FQZ3`, legacy
> `FQZ2`), and static Linux cross-compile have landed in the working tree. Root tests: **129/129**
> pass; `selftest` **9/9**; `blood check` ok; `blood lint` **0 findings**; `pod5-to-ontr --stride 4`
> reproduces `corpora/signal_subset.ontr` byte-exactly; `build/ontzip` is **1,282,819 B** (sha256
> `2da1d505…`); `make linux` builds a **1,692,240 B** static x86-64 ELF (sha256 `f71b453c…`,
> vendored zstd 1.5.7, BLOOD_CPU=x86-64-v3). Workspace 516 MB + tools 9.2 MB = ~525 MB
> (< 600 MB). FQZ4 (cm) hardening landed (4 trap classes fixed: header/length bounds, SMix
> capacity + `total`/`n` validation, varint bounds and shift guard; 6 regression tests in
> `tests/fastq_cm_tests.blood`), and `--codec auto` now validates the ONTR prefix and falls
> back to generic DELTA/STORE on malformed ONTR (explicit `--codec signal` still rejects it).
>
> **Targets vs measured reality (honest accounting).** The original goals — ≥ 20–40% below VBZ on
> signal and ≥ 30–50% below zstd -19 on FASTQ — are **not physically reachable on this corpus**
> and were **not met**. Signal's causal floor is ~6.55–6.62 bits/sample (vs VBZ 6.927); the best
> signal codec **SCM1** reaches **6.4918 bits/sample = 6.28% below VBZ** (56,071,332 B single-block;
> 56,273,581 B at 8 MiB blocks with SEDG; 56,113,986 B at 64 MiB blocks with SCM1) and is 5.38%
> below the strongest specialized signal baseline, FLAC 1.5.0 `-8` (59,259,707 B = 6.8610
> bits/sample). FASTQ's measured causal floor is **82.14 MB** (vs zstd -19 98,851,859 B = ~17%
> headroom); the best codec **FQZ4** (cm, integrated for blocks ≥ 16 MiB) reaches **81,940,062 B =
> 5.3289 bits/base = 17.11% below zstd -19 = 15.43% below zstd -22 = 26.47% below gzip -9 = 3.7%
> below SPRING** (3.3–4.0 MB/s, 1.29–1.44 GB RSS), and the best fast codec **FQZ1** reaches
> **87,700,166 B = 5.703 bits/base = 11.3% below zstd -19** at the default 8 MiB blocks (424 MB/s
> 1T, 26.5 MB RSS; +3.1% vs SPRING). **Phase 2 targets** (signal < 45 MB / < 5.2 bits/sample;
> FASTQ < 80 MB) are **not reached**: the free-side-info signal noise floor is 5.11–5.17
> bits/sample (44.2–44.6 MB), but paying for the per-dwell sigma bucket alone costs 5.4547
> bits/sample = 47.11 MB, and the best causal codec is 6.4918 bits/sample (56.07 MB); FASTQ's
> best causal floor is 82.14 MB and the best codec 81.94 MB (1.94 MB above 80 MB), with cross-read
> overlap dead at 0.04x coverage. **Phase 3 speed targets** are met by `signal-speed` (SFSH rANS):
> 602–704 MB/s 1T decode, 2.64–2.92 GB/s at 8T at 2 MiB blocks (3.46 GB/s devnull observed under
> lower load), streaming RSS 51.1–61.1 MB at 8T 2 MiB (all measured streaming configurations
> ≤ 64.1 MB / 61.1 MiB). Verified baseline numbers (including specialized FLAC/SPRING/CoLoRd/BGZF),
> the full leaderboard, and floor analysis are in [docs/BENCHMARKS.md](docs/BENCHMARKS.md); the
> hypothesis ledger with rejected ideas is [docs/EXPERIMENTS.md](docs/EXPERIMENTS.md). Every
> number in this README names the command that produced it.

## Quick start

### Prerequisites

| Tool | Version / path | Used for |
|---|---|---|
| Blood | v0.0.23 at `~/.blood/bin/blood` | building and testing ONTZ |
| Zig | 0.17.1 at `~/.local/bin/zig` | `make linux` static cross-compile |
| Python | `~/.local/ontzip-venv/bin/python` (pod5 0.3.49, numpy 2.5.5, zstandard 0.26.0) | corpus extraction and analysis |
| Clang | 16+ (Blood's `$BLOOD_CC`) | Blood native builds |

Host used for all measurements: Apple M4 Pro, 12 cores, 24 GB unified RAM, macOS arm64.

### Build

```sh
export PATH="$HOME/.blood/bin:$PATH"
cd /Users/Timothy/ontzip
blood build                      # -> build/ontzip (1,282,819 B, sha256 2da1d505…)
./build/ontzip --help            # usage on stderr, exit 0
make check                       # blood check + blood lint (0 findings)
make test                        # blood test: 129/129
make selftest                    # ./build/ontzip selftest: 9/9
make linux                       # -> build/ontzip-linux (1,692,240 B static x86-64 ELF)
```

### Compress and verify

```sh
# Signal: default auto = dwell (SDW1); --codec signal = max (SEDG at 8M, SCM1 at >=24M)
./build/ontzip enc --codec signal --block-size 8M --threads 4 corpora/signal_subset.ontr /tmp/sig.ontz
./build/ontzip info /tmp/sig.ontz
./build/ontzip dec --threads 4 /tmp/sig.ontz - | shasum -a 256
# b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d  -  (matches corpus)

# FASTQ: stream from gzip, never write the decompressed file to disk
gzip -dc corpora/gm24631_271.fastq.gz \
  | ./build/ontzip enc --codec fastq --block-size 8M --threads 4 - /tmp/reads.ontz
./build/ontzip dec --threads 4 /tmp/reads.ontz - | shasum -a 256
# 417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74  -  (matches corpus)
```

The CLI (see [docs/USAGE.md](docs/USAGE.md) for the full reference). Verified working today:

```
ontzip enc   [--codec auto|signal|signal-fast|signal-rice|signal-levels|signal-speed|signal-speed-rice|signal-edge|signal-scm|fastq|store|delta]
             [--signal-mode max|fast|rice|levels|speed|speed-rice|edge|scm] [--block-size N] [--threads N] [in] [out]
ontzip dec   [--threads N] [in] [out]
ontzip info  <file>
ontzip bench [--codec ...] [--signal-mode ...] [--block-size N] [--threads N] [--breakdown] [file]
ontzip selftest
ontzip pod5-to-ontr <in.pod5> <out.ontr> [--stride N] [--limit N]
ontzip --help | -h | help
```

`in`/`out` omitted or `-` means stdin/stdout. `--codec auto` on ONTR emits SIGNAL blocks (default
mode `fast` = dwell `SDW1`); on FASTQ it emits FASTQ blocks (FQZ1 at 8 MiB, FQZ4 (cm) at ≥ 16 MiB
for template-header inputs, FQZ3 fallback); otherwise DELTA/STORE. `--codec auto` validates an
ONTR magic/version prefix as a complete ONTR stream; a generic file that merely starts with
`ONTR\x01\x00\x00\x00` falls back to generic DELTA/STORE (explicit `--codec signal` still
rejects malformed ONTR). All signal modes share
container codec ID `SIGNAL=1`; the block payload magic (`SKAL`, `SDW1`, `SFST`, `SLVL`, `SFSH`,
`SEDG`, `SCM1`) selects the decoder. FASTQ payload magics are `FQZ1` (columnar rANS), `FQZ4`
(cm: logistic-mixed adaptive range coder), `FQZ3` (hierarchical pruned order-7..10 sequence +
homopolymer quality, fallback/decode), and legacy `FQZ2` (decode-only).

## Corpus

| File | Bytes | Content |
|---|---:|---|
| `corpora/chrom_acc_576.pod5` | 245,311,232 | 966 reads, 282,753,070 samples, R10.4.1 5 kHz |
| `corpora/signal_subset.ontr` | 138,208,120 | 242 reads (every 4th), 69,097,518 samples, 138,195,036 raw sample bytes |
| `corpora/gm24631_271.fastq.gz` | 111,565,984 | 3,886 reads, 123,012,560 bases, 246,637,171 raw FASTQ bytes |
| `corpora/signal_baselines.json` | 306 | exact baseline numbers |

ONTR v1: 16-byte file header (`"ONTR"`, version u32 = 1, n_reads u64), then per read: 16 B
read_id, channel u16, well u8, pore_type u8, end_reason u8, forced u8, read_number i32,
start_sample i64, offset/scale/median_before/reserved f32 × 4, n_samples u32 — **54 B per-read
metadata** (16 + 34 + 4) — followed by `n_samples` int16 LE samples. The corpus size confirms
54 B: 138,208,120 − 16 − 138,195,036 = 242 × 54. (SPEC prose previously said "50 bytes
(16 + 34)" before samples; that excluded the 4-byte `n_samples` field. Corrected in
[docs/SPEC.md](docs/SPEC.md) and [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).)

## Baselines

Measured 2026-12-25 on the corpus above. Full tables and commands live in
[docs/BENCHMARKS.md](docs/BENCHMARKS.md).

### Signal — 242 reads, 69,097,518 samples, 138,195,036 raw bytes

| Codec | Bytes | B/sample | bits/sample | Ratio vs raw |
|---|---:|---:|---:|---:|
| Raw int16 | 138,195,036 | 2.0000 | 16.000 | 1.00x |
| POD5 VBZ (`pod5.vbz_compress_signal`, sum) | 59,830,803 | 0.8659 | 6.927 | 2.31x |
| Delta + zigzag order-0 entropy (bound) | — | 0.8371 | 6.697 | 2.39x |
| Oracle dwell-mean segmentation (bound, k=3.0) | — | 0.7714 | 6.171 | 2.59x |
| Noise floor at σ = 12.5 (`0.5·log2(2πeσ²)`) | — | ~0.71 | ~5.7 | ~2.8x |

Full POD5 file: 245,311,232 B for 282,753,070 samples = 0.8676 B/sample; VBZ sum = 244,780,185 B
(0.8657 B/sample). VBZ is already near the order-0 entropy of first differences (6.70 bits/sample);
the headroom is in dwell/step structure and context modeling.

### FASTQ — 3,886 reads, 123,012,560 bases, 246,637,171 raw bytes

| Codec | Bytes | Ratio vs raw | Enc time | Peak RSS |
|---|---:|---:|---:|---:|
| gzip (original `.fastq.gz`) | 111,565,984 | 2.21x | — | — |
| gzip -9 | 111,431,629 | 2.21x | 47.4 s | — |
| zstd -1 | 117,798,039 | 2.09x | 0.42 s | 13.6 MB |
| zstd -3 | 113,685,781 | 2.17x | 0.91 s | 42.9 MB |
| zstd -19 | 98,851,859 | 2.49x | 142.4 s | 235.3 MB |
| zstd --ultra -22 | 96,890,094 | 2.55x | 244 s | 1.01 GB |
| Columnar split + zstd -19 (seq + qual + hdr) | 94,117,881 | 2.62x | — | — |

`zstd --ultra -22`, `gzip -9`, and the columnar split numbers were measured by the Captain and
recorded in `~/.capy/artifacts/captain-ontzip/NOTES.md` and [docs/BENCHMARKS.md](docs/BENCHMARKS.md).
Columnar split = seq 28,704,894 + qual 65,304,597 + hdr 108,390 B.

Entropy facts (full corpus): bases A/T 29.59% each, C 20.43%, G 20.39% (H0 = 1.9755 bits/base;
order-1..6 conditional 1.932 / 1.922 / 1.917 / 1.908 / 1.894 / 1.868 bits/base; held-out order-8
1.8170, order-10 1.7634). Qualities ASCII 34..123 (89 observed values), mean 64.1, H0 = 5.161
bits/qual; H(q|prev) = 3.76, H(q|prev,hp) = 3.738, H(q|prev,hp,pos) = 3.737, H(q|prev1,prev2) =
3.705 bits/qual; held-out order-2 3.7134, best single context `prev1,prev2,base,hp8` 3.6801,
context mixing 3.6418. Homopolymer runs: mean 1.426, 28.2% of runs > 1, 49.6% of bases in runs > 1.

### Specialized baselines (measured 2026-12-26)

Domain-specific compressors on the same corpora (all PASS SHA-256 round-trip; independently
re-verified by the verification thread; full commands in
`~/.capy/artifacts/captain-ontzip/handoffs/bench/specialized_baselines.md`):

Signal — raw int16 samples (138,195,036 B, 69,097,518 samples):

| Codec | Bytes | B/sample | bits/sample | Ratio | Enc MB/s | Dec MB/s | Peak RSS |
|---|---:|---:|---:|---:|---:|---:|---:|
| **FLAC 1.5.0 `-8`** | **59,259,707** | **0.8576** | **6.8610** | **2.33x** | 31.4 | 185.4 | 2.7 MiB |
| zstd 1.6.0 `-19 -T1` | 72,118,275 | 1.0437 | 8.3497 | 1.92x | 1.2 | 693.5 | 224.3 MiB |
| zstd 1.6.0 `--ultra -22 -T1` | 71,042,005 | 1.0281 | 8.2251 | 1.95x | 0.2 | 445.7 | 840.6 MiB |
| BGZF 1.25 `bgzip -l 9` | 84,730,503 | 1.2262 | 9.8100 | 1.63x | 7.3 | 247.3 | 7.6 MiB |
| gzip 487.40.2 `-9` | 85,876,641 | 1.2428 | 9.9427 | 1.61x | 6.6 | 234.4 | 1.4 MiB |
| zstd 1.6.0 `-3 -T1` (context) | 81,450,369 | 1.1788 | 9.4302 | 1.70x | 53.6 | 331.7 | 45.2 MiB |

FLAC `-8` is the strongest specialized signal baseline: 59,259,707 B = 6.8610 bits/sample,
0.95% smaller than VBZ (59,830,803 B). ONTZ beats it: SCM1 56,071,332 B is **5.38% below FLAC
-8** (and 6.28% below VBZ); SEDG 8M 56,273,581 B is 5.04% below; `signal-speed` 57,364,988 B is
3.2% below; `auto` 8M 56,818,260 B is 4.1% below; `signal-rice` 58,399,679 B is 1.45% below;
SCM1 64M 56,113,986 B is 5.3% below. zstd `--ultra -22` is 19.9% larger than FLAC `-8`; BGZF and
gzip are ~43% larger.

FASTQ — `corpora/gm24631_271.fastq.gz` (246,637,171 raw B, 123,012,560 bases):

| Codec | Threads | Bytes | B/base | bits/base | Ratio | Enc MB/s | Dec MB/s | Peak RSS |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **SPRING arm64 `-c -l -g`** | 1 | **85,078,528** | **0.6916** | **5.5330** | **2.90x** | 3.3 | 4.2 | 591 MiB |
| CoLoRd 1.2.1 `-q org -p memory` | 4 | 90,024,198 | 0.7318 | 5.8546 | 2.74x | 0.6 | 3.1 | 347.6 MiB |
| CoLoRd 1.2.1 `-q org -p memory` | 8 | 90,024,196 | 0.7318 | 5.8546 | 2.74x | 1.0 | 5.4 | 347.7 MiB |
| BGZF 1.25 `bgzip -l 9` | 1 | 101,482,702 | 0.8250 | 6.5998 | 2.43x | 11.8 | 462.4 | 8.4 MiB |

SPRING is the strongest specialized FASTQ baseline (85,078,528 B = 5.5330 bits/base). Honest
comparison: ONTZ default 8 MiB FQZ1 (87,700,166 B) is **+3.1% vs SPRING** (but 424 MB/s 1T /
26.5 MB RSS vs SPRING 4.2 MB/s / 591 MiB); FQZ4 (cm) single-block 81,940,062 B is **-3.7% vs
SPRING** (64 MiB container 82,311,743 B is -3.3%); FQZ3 single-block 84,083,787 B is -1.2% vs
SPRING. CoLoRd 1T default `-p balanced` measured 90,024,178 B (18 B smaller; same 5.8546
bits/base); CoLoRd's default `-q 4-avg` is lossy and was not used. SPRING RSS differs between
harness (591 MiB) and independent verification (337.9/355.2 MiB); bytes, ratio, CPU and
round-trip agree. gzip compressed SHA-256 is non-deterministic (MTIME in header); size and
decoded SHA-256 match. Aligned reads (BAM/CRAM): **N/A** — no BAM corpus exists and ONTZ has no
BAM support; CRAM v3.1/BAM baselines are deferred (BGZF, the BAM container layer, is measured
above).

## Results

Final results from [docs/BENCHMARKS.md](docs/BENCHMARKS.md) and the experiment reports in
`~/.capy/artifacts/captain-ontzip/reports/`. Rows marked *experiment* / *not integrated* are
standalone prototypes; FQZ4 is the integrated form of the fq-cm experiment, and FQZ3 remains the
fallback/decode path.

| Codec | Corpus | Bytes | B/sample or bits/base | Ratio | Enc MB/s | Dec MB/s | Peak RSS | Round-trip |
|---|---|---:|---:|---:|---:|---:|---:|---|
| **SCM1 single-block** (experiment/conformance) | signal_subset.ontr | **56,071,340** | **6.4918 bits/sample** | **2.4649x** | 64.5–65.3 | 56.0–65.7 | 418–533 MB | PASS 9/9, rank 1 |
| **ONTZ SIGNAL** `--codec signal` 64M (SCM1, 2 blocks) | signal_subset.ontr | **56,113,986** | **6.4968 bits/sample** | **2.463x** | 60.6 (1T) / 108.9 (4T) | 51.1 (1T) / 111.6 (4T) | 737.7 MB (bench) | OK (CRC32C + XXH64 + memcmp) |
| **ONTZ SIGNAL** `--codec signal` 8M (SEDG, 16 blocks) | signal_subset.ontr | **56,273,581** | **6.5152 bits/sample** | **2.456x** | 86.0 (1T) / 289.7 (4T) | 90.1 (1T) / 258.4 (4T) | 685.2 MB (bench); 51.9/58.6 MB streaming 4T | OK; SHA-256 matches |
| SEDG single-block (experiment) | signal_subset.ontr | 56,221,896 | 6.5093 bits/sample | 2.458x | 92.8 | 100.0 | 410.7 MB | PASS 9/9 |
| SLVL levels single-block (experiment) | signal_subset.ontr | 56,229,696 | 6.5102 bits/sample | 2.46x | 84.2 | 72.6 | 499.4 MB | PASS 9/9 |
| ONTZ SIGNAL `--codec signal-levels` 64M | signal_subset.ontr | 56,250,698 | 6.5120 bits/sample | 2.457x | 63.7 / 141.3 | 69.3 / 137.5 | 770.2 MB (bench) | OK |
| ONTZ SIGNAL `--codec signal-levels` 8M | signal_subset.ontr | 56,655,076 | 6.5591 bits/sample | 2.439x | 61.5 / 252.3 | 70.9 / 198.0 | 707.2 MB (bench) | OK |
| ONTZ SIGNAL `--codec auto` / `signal-fast` 8M (SDW1 dwell) | signal_subset.ontr | 56,818,260 | 6.5783 bits/sample | 2.432x | 154.6 / 382.0 | 363.6 / 1002.7 bench; ~642 MB/s 1T locked streaming | 666.4 MB (bench); 59.6 MB conformance | OK; SHA-256 matches |
| ONTZ SIGNAL `--codec signal-rice` 8M (SFST) | signal_subset.ontr | 58,399,679 | 6.7614 bits/sample | 2.367x | 114.6 / 499.8 | 179.1 / 826.4 | 689.9 MB (bench) | OK |
| ONTZ SIGNAL `--codec signal-speed` 8M (SFSH rANS) | signal_subset.ontr | 57,364,988 | 6.6420 bits/sample | 2.409x | 170.2 / 530.8 | 495.1 / 876.1 bench; 602.4 (1T) / 2103.6 (4T) report; 704 MB/s 1T / 2.64–2.92 GB/s 8T streaming (2 MiB) | 674.4 MB (bench); 33.5 MB 1T / 52.6–61.1 MB 8T streaming | OK; SHA-256 matches |
| ONTZ SIGNAL `--codec signal-speed-rice` 8M (SFSH Rice) | signal_subset.ontr | 58,911,689 | 6.8207 bits/sample | 2.346x | 379.1 / 1288.0 | 475.4 / 1641.0 bench; 704.0 (1T) / 2383.9 (4T) report | 676.2 MB (bench) | OK |
| Signal D rANS (experiment, single block) | signal_subset.ontr | 56,854,889 | 6.5826 bits/sample | 2.431x | 140.7 | 161.1 | 538.6 MB | true |
| Signal D Rice (experiment, single block) | signal_subset.ontr | 58,415,428 | 6.7632 bits/sample | 2.366x | 155.2 | 279.3 | 461.7 MB | true |
| **fq-cm** (experiment binary) | gm24631_271.fastq | **81,940,054** | **5.3289 bits/base** | **3.010x** | 4.0 | 3.3 | 1.29 GB | PASS 12/12, rank 1 |
| **FQZ4 (cm) single-block** (integrated-fastq) | gm24631_271.fastq | **81,940,062** | **5.3289 bits/base** | **3.010x** | 3.5* (3.3–4.0) | 3.4* (3.3) | 1.44 GB | PASS 12/12, rank 2 |
| ONTZ FASTQ `--codec fastq` 64M (FQZ4, 4 blocks) | gm24631_271.fastq | 82,311,743 | 5.3531 bits/base | 2.996x | 3.31 | 2.86 | — | OK; SHA-256 matches |
| ONTZ FASTQ `--codec fastq` 32M (FQZ4, 8 blocks) | gm24631_271.fastq | 82,764,716 | 5.383 bits/base | 2.980x | 2.6 | 2.1 | — | OK; SHA-256 matches |
| ONTZ FASTQ `--codec fastq` 16M (FQZ4, 15 blocks) | gm24631_271.fastq | 83,059,897 | 5.402 bits/base | 2.969x | 1.4 / 5.1 (4T) | 2.4 / 4.0 (4T) | 3.03 GiB (bench) | OK; SHA-256 matches |
| **FQZ3 single-block** (integrated-fastq, fallback) | gm24631_271.fastq | **84,083,787** | **5.468 bits/base** | **2.93x** | 44.5* (48–56) | 52.4* | 1.29 GB | PASS 12/12 |
| ONTZ FASTQ `--codec fastq` 64M (FQZ3, 4 blocks, old build) | gm24631_271.fastq | 85,036,759 | 5.530 bits/base | 2.900x | 38.9 / 73.5 | 54.9 / 146.7 | 2385.0 MB (bench) | OK |
| ONTZ FASTQ `--codec fastq` 32M (FQZ3, 8 blocks, old build) | gm24631_271.fastq | 85,690,004 | 5.573 bits/base | 2.878x | 37.3 / 73.0 | 60.2 / 144.3 | 1950.1 MB (bench) | OK |
| ONTZ FASTQ `--codec fastq` 16M (FQZ3, 15 blocks, old build) | gm24631_271.fastq | 86,521,250 | 5.627 bits/base | 2.851x | 34.3 / 68.4 | 62.0 / 156.2 | 1688.5 MB (bench); 274 MB streaming | OK |
| fq-compete FQZ2 (integrated decode-only) | gm24631_271.fastq | 85,225,679 | 5.543 bits/base | 2.893x | 114–119 | 214–236 | 1.26 GB | PASS 12/12 |
| **ONTZ FASTQ** `--codec fastq`/`auto` 8M (FQZ1, 30 blocks) | gm24631_271.fastq | **87,700,166** | **5.703 bits/base** | **2.812x** | 158.1 (1T) / 500.9 (4T) | 362.0 (1T) / 657.3 (4T) bench; 424.1 (1T) / 785.4 (4T) clean harness; 308 (1T) / 578 (4T) locked streaming; 374.8 / 615.6 conformance | 1230.5 MB (bench); 26.5–58.9 MB streaming | OK; SHA-256 matches |
| fq-columnar FQZ1 single-block (experiment) | gm24631_271.fastq | 86,179,820 | 5.6046 bits/base | 2.862x | 156–168 | 373–389 | 800 MB (in-memory) | PASS 12/12 |
| fq-dict prototype (not integrated) | gm24631_271.fastq | 90,563,210 | 5.890 bits/base | 2.72x | 47.5* | 55.7* | 1.02 GB | PASS 12/12 |
| ONTZ DELTA (fallback) | signal_subset.ontr | 73,281,262 | 8.484 bits/sample | 1.886x | 136.3 (1T) / 672.7 (4T) | 299.4 (1T) / 632.7 (4T) | 585.3 MB (bench) | OK |
| ONTZ DELTA (fallback) | gm24631_271.fastq | 221,202,753 | 14.385 bits/base | 1.115x | 160.0 (1T) / 584.6 (4T) | 289.9 (1T) / 679.5 (4T) | 1400.9 MB (bench) | OK |
| ONTZ STORE | both | raw + framing | — | ~1.00x | — | — | — | verified in selftest |

Commands (2026-12-26 14:30 UTC, `build/ontzip` 1,282,819 B, sha256 `2da1d505…`):

```sh
./build/ontzip bench --codec signal --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal --block-size 32M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal --block-size 64M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec auto --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal-speed --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip enc --codec signal --block-size 8M --threads 4 corpora/signal_subset.ontr /tmp/sig8.ontz
./build/ontzip info /tmp/sig8.ontz
./build/ontzip dec --threads 4 /tmp/sig8.ontz - | shasum -a 256   # b647f6ca… matches corpus
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 8M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 16M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 32M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 64M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-cm/fq_cm encode | experiments/fq-cm/fq_cm decode | shasum -a 256
tools/conformance.sh --all
```

Signal vs baselines: the best signal codec **SCM1** is 56,071,332 B = 6.4918 bits/sample =
**6.28% below VBZ** (59,830,803 B), **5.38% below FLAC 1.5.0 `-8`** (59,259,707 B = 6.8610
bits/sample, the strongest specialized signal baseline) and 2.4649x vs raw; the default 8 MiB
`--codec signal` (SEDG) is 56,273,581 B = 6.5152 bits/sample = 5.95% below VBZ / 5.04% below
FLAC `-8`; `--codec auto` (dwell) is 56,818,260 B = 6.5783 bits/sample = 5.04% below VBZ / 4.1%
below FLAC `-8`; `signal-speed` 57,364,988 B is 3.2% below FLAC `-8`; `signal-rice` 58,399,679 B
is 1.45% below FLAC `-8`; SCM1 64M 56,113,986 B is 5.3% below FLAC `-8`. The causal floor is
~6.55–6.62 bits/sample (Signal D) and the free-side-info noise floor is 5.11–5.17 bits/sample
(Signal G); the Phase 2 target < 45 MB / < 5.2 bits/sample is below the measured causal floor on
this corpus (paying for the sigma side info alone gives 5.4547 bits/sample = 47.11 MB). Decode
speed: `signal-speed` reaches 602–704 MB/s 1T and 2.64–2.92 GB/s at 8T at 2 MiB blocks (3.46
GB/s devnull observed under lower load; Phase 3 targets met); high-compression modes are slower
(SCM1 56–66 MB/s, SEDG 90–100 MB/s, dwell 364–485 MB/s bench, ~642 MB/s 1T streaming).

FASTQ vs baselines: **FQZ4** (cm, integrated for blocks ≥ 16 MiB) is 81,940,062 B = 5.3289
bits/base = **17.11% below zstd -19** (98,851,859 B), 15.43% below zstd --ultra -22 (96,890,094
B), 26.47% below gzip -9 (111,431,629 B), and **3.7% below SPRING** (85,078,528 B = 5.5330
bits/base, the strongest specialized FASTQ baseline) at 3.3–4.0 MB/s and 1.29–1.44 GB RSS; the
64 MiB container is 82,311,743 B (5.3531 bits/base, 3.3% below SPRING) at 3.31/2.86 MB/s. The
fast default 8 MiB **FQZ1** container is 87,700,166 B = 5.703 bits/base = 11.3% below zstd -19
and 21.3% below gzip -9 at 424 MB/s 1T / 785 MB/s 4T clean harness streaming (308/578 locked
streaming; 374.8/615.6 conformance) and 26.5–58.9 MB streaming RSS — **+3.1% vs SPRING** but
~100x faster. FQZ3 single-block 84,083,787 B = 5.468 bits/base = 14.9% below zstd -19 and 1.2%
below SPRING remains the fallback/decode path. The measured causal floor is 82.14 MB (brotli
sequence + context-mixed quality + header + lengths); FQZ4's adaptive coder lands 198,215 B
below that held-out estimate, and the Phase 2 target < 80 MB is not reached (best 81.94 MB,
1.94 MB above 80 MB; ~0.04x coverage, no read overlap; overlap matching loses ~400 KB vs
order-10).

Streaming peak RSS (`/usr/bin/time -l`, 8 MiB blocks, threads=4, final build): ONTZ SIGNAL
(SEDG) 1T enc 37.5 MB / dec 28.2 MB, 4T enc 51.9 MB / dec 58.6 MB; `signal-speed` 1T dec 33.5 MB
(8 MiB), 8T 2 MiB devnull 2.92 GB/s at 52.6–61.1 MB / pipe 2.64 GB/s at 51.1–60.9 MB (1 MiB
devnull 2.95 GB/s at 56.8–64.1 MB / pipe 2.60 GB/s at 50.6–53.1 MB; 1T 2 MiB 704 MB/s devnull /
658 MB/s pipe; 4T 2 MiB 2.64 GB/s devnull / 2.36 GB/s pipe); FASTQ FQZ1 1T 26.5 MB / 4T 50.9 MB;
DELTA enc/dec 51.8 / 55.5 MiB; FASTQ enc+gzip 51.3 MiB. All measured streaming configurations
are ≤ 64.1 MB (61.1 MiB); see [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) §7 for the full
matrix.

The authoritative benchmark table is [docs/BENCHMARKS.md](docs/BENCHMARKS.md); the hypothesis
ledger with rejected ideas and exact commands is [docs/EXPERIMENTS.md](docs/EXPERIMENTS.md).

## Architecture overview

ONTZ is a block-oriented container around pluggable codecs. Blocks are independent, so encode and
decode parallelize trivially and a corrupted block never poisons its neighbours.

```mermaid
flowchart LR
    IN[raw input: ONTR / FASTQ / bytes] --> BR[BlockReader<br/>record-aligned blocks]
    BR --> Q[parallel pipeline<br/>bounded in-flight]
    Q --> ENC[codec encode<br/>STORE / DELTA / SIGNAL / FASTQ]
    ENC --> FR[block frame<br/>OBLK + CRC32C + XXH64]
    FR --> OUT[ONTZ v1 stream<br/>header + blocks + OIDX footer]
    OUT --> DEC[decoder<br/>codec dispatch by magic]
    DEC --> VER[verify comp CRC32C, raw CRC32C, raw XXH64]
    VER --> RAW[exact original bytes]
```

- **Container**: 16-byte file header (`ONTZ`, version 1, codec, flags, block_size, CRC32C of the
  first 12 bytes), 40-byte block frames (`OBLK`, codec, flags, hdr_len, seq, raw_len, comp_len,
  raw CRC32C, comp CRC32C, raw XXH64, CRC32C of the first 36 bytes), optional `OIDX` index footer
  (`FLAG_INDEX = 1`), block flags bit 0 = record-aligned. See
  [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for the exact layout and limits.
- **Codecs**: `STORE` (0), `SIGNAL` (1), `FASTQ` (2), `DELTA` (3). Signal payload magics:
  `SEDG` (edge-aware Kalman, max < 24 MiB), `SCM1` (sigma-scaled Kalman + 1080-context range
  coder, max ≥ 24 MiB), `SLVL` (540-context rANS levels), `SFSH` (fast rANS/Rice, `signal-speed`),
  `SDW1` (dwell, auto default), `SFST` (Golomb-Rice), legacy `SKAL`. FASTQ payload magics: `FQZ1`
  (columnar rANS, < 16 MiB), `FQZ4` (cm: logistic-mixed adaptive range coder, ≥ 16 MiB for
  template-header inputs), `FQZ3` (hierarchical pruned order-7..10 + homopolymer quality,
  fallback/decode), legacy `FQZ2`.
- **Checksums**: CRC32C (Castagnoli) + XXH64 per block; hardware CRC32C via `src/checksum_hw.c`
  (4-way PMULL/PCLMUL, 14.1 GB/s from Blood) used by streaming decode; pure-Blood 2× unrolled
  `xxh64_u2` (~24.5 GB/s vs `std.hash` ~13.6–14.4 GB/s).
- **Streaming**: bounded in-flight blocks (codec-aware; initial_inflight 1M/2M = 8, 4M/8M = 3;
  max_inflight 1M = 10, 2M = 8, 4M/8M = 3; raw-buffer pool + channel pipeline), stdin/stdout, no
  temp files; peak RSS ≤ 64.1 MB (61.1 MiB) on the measured configurations.

## Verification

Current root status (2026-12-26 14:30 UTC): `blood check` ok; `blood lint` exits 0 with **0
findings**; `blood test` **129/129** pass; `blood build` ok; `selftest` **9/9**; `build/ontzip`
**1,282,819 B** (sha256 `2da1d505…`); `make linux` builds a **1,692,240 B** static x86-64 ELF
(sha256 `f71b453c…`). `pod5-to-ontr --stride 4` reproduces `corpora/signal_subset.ontr`
byte-exactly (242 reads, 69,097,518 samples, 138,208,120 B).

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood check && blood lint && blood test && blood build -o build/ontzip
./build/ontzip selftest
./build/ontzip pod5-to-ontr corpora/chrom_acc_576.pod5 /tmp/subset.ontr --stride 4
cmp /tmp/subset.ontr corpora/signal_subset.ontr && echo byte-exact
tools/conformance.sh --all          # signal 9/9 edges, FASTQ 12/12 edges, all PASS
```

Conformance leaderboard (`~/.capy/artifacts/captain-ontzip/handoffs/conformance/leaderboard.md`,
2026-12-26T00:17Z): signal rank 1 `integrated-signal` 56,071,340 B (6.492 bits/sample, 9/9 PASS);
FASTQ rank 1 `fq-cm` 81,940,054 B (5.329 bits/base, 12/12 PASS), rank 2 `integrated-fastq`
81,940,062 B (FQZ4, 5.329 bits/base, 12/12 PASS), rank 3 `fq-overlap` 84,083,779 B. Red-team
status: all previously reported traps fixed and verified on the final build — 3 signal codecs
(SFSH rANS freq table `CodecError.Invalid { reason: "bad rANS freq table" }`, SLVL freq sum +
metadata `CodecError.Invalid { reason: "levels length mismatch" }`, SDW1 bounds
`CodecError.Truncated`), 4 FQZ4 (cm) trap classes (`decode_fast` header/length bounds,
`SMix.new` capacity + `total`/`n` validation, `read_varint` bounds and shift >= 64 guard; 6
regression tests in `tests/fastq_cm_tests.blood`; repros `fq4_trunc30`/`fq4_oom_total`/
`fq4_oom_n`/`fq4_varint2` exit 1 with `CodecError.Invalid { reason: "fastq cm" }`), and the
`--codec auto` ONTR false positive (validates ONTR prefix, falls back to generic DELTA/STORE;
`auto_fake_ontr.bin` 48 -> 142 B delta=1, byte-exact round-trip; regression test in
`tests/container_tests.blood`). Earlier fixes remain verified: FASTQ
non-template headers (`rcnt/scnt == 0` allowed; 15/15 valid cases), signal read_id `ONTR`
magic (explicit `has_header`), legacy rice escape, `info` footer overflow, `raw_len` DoS
(2.49 MB RSS, clean `CodecError.Invalid`), zero-length FASTQ no-newline (7 B round-trip),
same-path guard (exit 2, input unchanged), `--codec signal-edge` fixed (mode 6 in `make
sync-codecs`). Case suite 627 checks: 410 ok, 181 clean_fail, 36 accepted_invalid, 0 traps, 0
wrong_roundtrip; payload fuzz on final build: all signal codecs (SEDG/edge, SCM1, SFSH rANS,
SFSH rice, SLVL, SDW1, SFST rice, SKAL) 0 traps, FQZ1/FQZ3 0 traps, FQZ4 1,455/1,455 clean_fail
0 traps; container fuzz quick 1,470 cases (1,176 clean_fail, 294 timeout at 5 s cap, 0 traps);
36 accepted_invalid documented (4 signal ONTR edge, 10 FASTQ non-template/qual edge, 22
container info/raw_len edge).

## Cross-compile (static Linux binary)

`make linux` runs `tools/build_linux.sh`: `blood build --target x86_64-unknown-linux-musl --emit
ir` + `zig cc -target x86_64-linux-musl -static`, compiling the vendored zstd 1.5.7 amalgamation
(`third_party/zstd/`) for the POD5 VBZ reader. Output: `build/ontzip-linux`, **1,692,240 B**
static x86-64 ELF, stripped, no `INTERP`/`NEEDED`, sha256
`f71b453ca4b67ce3ec136de573d8f4ad124f827cf93963fc34c6dec8f4ff6731` (BLOOD_CPU=x86-64-v3 default,
`BLOOD_CPU=generic` for baseline x86-64). Runtime execution on x86-64 Linux is still
unverified locally (no `qemu-x86_64`/Docker). Full recipe and troubleshooting:
[docs/CROSSCOMPILE.md](docs/CROSSCOMPILE.md).

```sh
export PATH="$HOME/.blood/bin:$PATH"
make linux
file build/ontzip-linux
shasum -a 256 build/ontzip-linux
```

## Repository layout

```
src/
  main.blood          CLI entry
  container.blood     ONTZ v1 header, block frames, index footer, CRC32C, XXH64
  io.blood            streaming stdin/stdout/file I/O, bounded parallel pipeline, CLI parsing
  codec.blood         codec registry + block dispatch (store/signal/fastq/delta)
  codec_glue.blood    generated codec glue (make sync-codecs)
  checksum.blood      CRC32C (Castagnoli) + XXH64; CrcHw service
  checksum_hw.c       hardware CRC32C (4-way PMULL/PCLMUL, scalar fallback)
  signal/             ONT raw signal codecs: edge (SEDG), scm (SCM1), levels (SLVL),
                      speed (SFSH), dwell (SDW1), rice (SFST), kalman (SKAL), rans, bitio, ontr
  fastq/              FASTQ codecs: FQZ1 (seq/qual/headers), FQZ4 (cm_*), FQZ3 (ovl_*), legacy FQZ2 (b_*)
  pod5/               POD5 reader (C shim + Blood wrapper)
  ffi/                thin C11 shims (POD5 Arrow IPC reader, libzstd for VBZ baseline)
tests/                Blood tests: unit, property, model, fuzz, container, codec edge cases
tools/                corpus extraction, analysis, benchmark harness, conformance, build_linux.sh
experiments/<name>/   isolated prototype packages (own package.blood), never loaded by root
docs/                 SPEC.md, BENCHMARKS.md, ARCHITECTURE.md, EXPERIMENTS.md, USAGE.md,
                      CROSSCOMPILE.md
third_party/zstd/     vendored zstd 1.5.7 amalgamation (for static Linux builds)
```

## Documentation

- [docs/SPEC.md](docs/SPEC.md) — mission, corpus, baselines, container format, CLI, verification
  plan, final results and corrections.
- [docs/BENCHMARKS.md](docs/BENCHMARKS.md) — authoritative benchmark table and floor analysis
  (final results locked 2026-12-26 14:30 UTC).
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — container format, codec interfaces, signal and
  FASTQ codec designs, pipeline, memory matrix, error handling, status.
- [docs/EXPERIMENTS.md](docs/EXPERIMENTS.md) — exhaustive hypothesis ledger with exact bytes,
  bits/sample, MB/s, rejected ideas, and report summaries.
- [docs/USAGE.md](docs/USAGE.md) — CLI reference, examples with Linux pipelines, troubleshooting.
- [docs/CROSSCOMPILE.md](docs/CROSSCOMPILE.md) — static `x86_64-unknown-linux-musl` recipe via
  `zig cc` and vendored zstd.
