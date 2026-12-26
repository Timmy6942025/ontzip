# ONTZ — Oxford Nanopore Genomic Compression Engine (Blood v0.0.23)

Status: final engineering ledger (2026-12-26 14:30 UTC). Every claim here is reproducible with a
command in this repo. Final leaderboard: [BENCHMARKS.md](BENCHMARKS.md); full experiment record:
[EXPERIMENTS.md](EXPERIMENTS.md); implementation reference: [ARCHITECTURE.md](ARCHITECTURE.md);
CLI reference: [USAGE.md](USAGE.md).

## 1. Mission

Build a standalone, lossless, high-throughput genomic compression suite in **Blood v0.0.23** that
beats Oxford Nanopore's **POD5 (VBZ)** and **zstd** on both compression ratio and decompression
throughput:

- **Signal (raw ONT current, int16 @ 4–5 kHz):** beat POD5/VBZ by >= 20–40% size at >= 500 MB/s
  decode per core (multi-GB/s parallel).
- **FASTQ (basecalled reads):** beat zstd -19 and gzip by >= 30–50% size at >= 300–600 MB/s
  single-thread decode.
- **Container (ONTZ v1):** seekable, checksummed (CRC32C + XXH64), independent 8/16 MiB blocks,
  stdin/stdout streaming with < 64 MB constant RAM on arbitrarily large streams, parallel block
  encode/decode.
- **Portability:** native macOS arm64 build + local `make linux` cross-compile to a static
  `x86_64-unknown-linux-musl` binary via `zig cc` (no cloud CI, no Docker).

**Outcome (honest accounting).** The original ≥ 20–40% signal and ≥ 30–50% FASTQ size targets are
**not physically reachable on this corpus** and were **not met**. Signal's causal floor is
~6.55–6.62 bits/sample (vs VBZ 6.927); the best signal codec **SCM1** reaches **6.4918
bits/sample = 6.28% below VBZ** (56,071,332 B single-block; 56,273,581 B at 8 MiB blocks with
SEDG; 56,113,986 B at 64 MiB blocks with SCM1) and is **5.38% below FLAC 1.5.0 `-8`**
(59,259,707 B = 6.8610 bits/sample, the strongest specialized signal baseline). FASTQ's measured
causal floor is **82.14 MB** (vs zstd -19 98,851,859 B); the best codec **FQZ4** (cm, integrated
for blocks ≥ 16 MiB) reaches **81,940,062 B = 5.3289 bits/base = 17.11% below zstd -19 = 15.43%
below zstd -22 = 26.47% below gzip -9 = 3.7% below SPRING** (3.3–4.0 MB/s, 1.29–1.44 GB RSS),
and the best fast codec **FQZ1** reaches **87,700,166 B = 5.703 bits/base = 11.3% below zstd -19**
at the default 8 MiB blocks (424 MB/s 1T, 26.5 MB RSS; +3.1% vs SPRING 85,078,528 B = 5.5330
bits/base). **Phase 2 targets** (signal < 45 MB / < 5.2 bits/sample; FASTQ < 80 MB) are **not
reached**: the free-side-info signal noise floor is 5.11–5.17 bits/sample (44.2–44.6 MB), but
paying for the per-dwell sigma bucket alone costs 5.4547 bits/sample = 47.11 MB, and the best
causal codec is 6.4918 bits/sample (56.07 MB); FASTQ's best causal floor is 82.14 MB and the
best codec 81.94 MB (1.94 MB above 80 MB), with cross-read overlap dead at 0.04x coverage.
**Phase 3 speed targets** are met by `signal-speed` (SFSH rANS): 602–704 MB/s 1T decode,
2.64–2.92 GB/s at 8T at 2 MiB blocks (3.46 GB/s devnull observed under lower load), streaming
RSS 51.1–61.1 MB at 8T 2 MiB (all measured streaming configurations ≤ 64.1 MB / 61.1 MiB).
Hardware CRC32C 14.1 GB/s.

## 2. Hardware & environment

- Host: Apple M4 Pro, 12 cores, 24 GB unified RAM, macOS arm64.
- Blood: `v0.0.23` at `~/.blood/bin/blood` (`export PATH="$HOME/.blood/bin:$PATH"`).
- Zig: `0.17.1` at `~/.local/bin/zig` (for `make linux`).
- Python analysis venv: `~/.local/ontzip-venv/bin/python` (pod5 0.3.49, numpy, zstandard).
- Project root: `/Users/Timothy/ontzip` (git repo, author Timmy6942025 only).
- Final build: `build/ontzip` 1,282,819 B, sha256 `2da1d505bc006dcbe5e7669f80d769e5b6cc1302d4f3e754f3fe65c4da779e43`
  (rebuilt 2026-12-26 12:11 UTC from final tree); `build/ontzip-linux` 1,692,240 B static
  x86-64 ELF, sha256 `f71b453ca4b67ce3ec136de573d8f4ad124f827cf93963fc34c6dec8f4ff6731`
  (BLOOD_CPU=x86-64-v3).

## 3. Corpus (gitignored, hard budget < 5 GB on disk)

| File | Bytes | Content |
|---|---:|---|
| `corpora/chrom_acc_576.pod5` | 245,311,232 | SOTA POD5/VBZ baseline file: 966 reads, 282,753,070 samples (565,506,140 raw int16 bytes), R10.4.1 5 kHz |
| `corpora/signal_subset.ontr` | 138,208,120 | ONTR v1 subset: every 4th read (242 reads), 69,097,518 samples, 138,195,036 raw signal bytes |
| `corpora/gm24631_271.fastq.gz` | 111,565,984 | gzip baseline: 3,886 reads, 123,012,560 bases, 246,637,171 raw FASTQ bytes |
| `corpora/signal_baselines.json` | 306 | exact baseline numbers |

Rules: additional corpora may be downloaded within the 5 GB budget; never write decompressed multi-hundred-MB files to disk; verify
decompression in memory (24 GB RAM is plentiful). Workspace 516 MB + tools 9.2 MB = ~525 MB
(< 600 MB; corpus budget 5 GB).

### ONTR v1 (raw reads interchange, little-endian)

```
magic "ONTR" (4) | version u32 = 1 | n_reads u64
per read:
  read_id 16B | channel u16 | well u8 | pore_type u8 | end_reason u8 | forced u8
  read_number i32 | start_sample i64 | offset f32 | scale f32 | median_before f32 | reserved f32
  n_samples u32 | samples n_samples * i16 LE
```

Header = 16 bytes; **per-read metadata = 54 bytes** (16 B read_id + 34 B fields + 4 B
`n_samples`) before samples. Confirmed by corpus size: 138,208,120 − 16 − 138,195,036 = 242 × 54.
(Earlier SPEC prose said 50 bytes (16 + 34) before samples; that excluded the 4-byte `n_samples`
field. Corrected.)

## 4. Baselines (measured 2026-12-25)

### Signal (subset: 242 reads, 69,097,518 samples, 138,195,036 raw bytes)

| Codec | Bytes | Bytes/sample | Bits/sample | Ratio vs raw |
|---|---:|---:|---:|---:|
| Raw int16 | 138,195,036 | 2.0000 | 16.000 | 1.00x |
| POD5 VBZ (`pod5.vbz_compress_signal`, sum) | 59,830,803 | 0.8659 | 6.927 | 2.31x |
| Delta + zigzag order-0 entropy (bound) | — | 0.8371 | 6.697 | 2.39x |
| Oracle dwell-mean segmentation H0 (bound, k=3.0) | — | 0.7714 | 6.171 | 2.59x |
| Causal floor (Signal D analysis) | — | ~0.82–0.83 | ~6.55–6.62 | ~2.4x |
| Free-side-info noise floor (Signal G, held-out) | 44,648,224 | 0.6462 | 5.1693 | 3.10x |
| Free segmentation + 8-bucket sigma side info | 47,113,278 | 0.6818 | 5.4547 | 2.93x |

Full POD5 file: 245,311,232 bytes for 282,753,070 samples = 0.8676 B/sample; VBZ sum = 244,780,185 B
(0.8657 B/sample). VBZ is already near the order-0 entropy of first differences (6.70 bits/sample).

### FASTQ (raw 246,637,171 bytes; gz 111,565,984 bytes)

| Codec | Bytes | Ratio vs raw | Time (s) | Peak RSS |
|---|---:|---:|---:|---:|
| gzip (original .fastq.gz) | 111,565,984 | 2.21x | — | — |
| gzip -9 | 111,431,629 | 2.21x | 47.4 | 1.4 MiB |
| zstd -1 | 117,798,039 | 2.09x | 0.42 | 13.6 MB |
| zstd -3 | 113,685,781 | 2.17x | 0.91 | 42.9 MB |
| zstd -19 | 98,851,859 | 2.49x | 142.4 | 235.3 MB |
| zstd --ultra -22 | 96,890,094 | 2.55x | 244 | 1.01 GB |
| Columnar split + zstd -19 | 94,117,881 | 2.62x | — | — |

Columnar split = seq 28,704,894 + qual 65,304,597 + hdr 108,390 B.

### Specialized baselines (measured 2026-12-26)

Signal — raw int16 samples (138,195,036 B, 69,097,518 samples):

| Codec | Bytes | B/sample | bits/sample | Ratio | Enc MB/s | Dec MB/s | Peak RSS |
|---|---:|---:|---:|---:|---:|---:|---:|
| **FLAC 1.5.0 `-8`** | **59,259,707** | **0.8576** | **6.8610** | **2.33x** | 31.4 | 185.4 | 2.7 MiB |
| zstd 1.6.0 `-19 -T1` | 72,118,275 | 1.0437 | 8.3497 | 1.92x | 1.2 | 693.5 | 224.3 MiB |
| zstd 1.6.0 `--ultra -22 -T1` | 71,042,005 | 1.0281 | 8.2251 | 1.95x | 0.2 | 445.7 | 840.6 MiB |
| BGZF 1.25 `bgzip -l 9` | 84,730,503 | 1.2262 | 9.8100 | 1.63x | 7.3 | 247.3 | 7.6 MiB |
| gzip 487.40.2 `-9` | 85,876,641 | 1.2428 | 9.9427 | 1.61x | 6.6 | 234.4 | 1.4 MiB |
| zstd 1.6.0 `-3 -T1` (context) | 81,450,369 | 1.1788 | 9.4302 | 1.70x | 53.6 | 331.7 | 45.2 MiB |

FASTQ — `corpora/gm24631_271.fastq.gz` (246,637,171 raw B, 123,012,560 bases):

| Codec | Threads | Bytes | B/base | bits/base | Ratio | Enc MB/s | Dec MB/s | Peak RSS |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **SPRING arm64 `-c -l -g`** | 1 | **85,078,528** | **0.6916** | **5.5330** | **2.90x** | 3.3 | 4.2 | 591 MiB |
| CoLoRd 1.2.1 `-q org -p memory` | 4 | 90,024,198 | 0.7318 | 5.8546 | 2.74x | 0.6 | 3.1 | 347.6 MiB |
| CoLoRd 1.2.1 `-q org -p memory` | 8 | 90,024,196 | 0.7318 | 5.8546 | 2.74x | 1.0 | 5.4 | 347.7 MiB |
| BGZF 1.25 `bgzip -l 9` | 1 | 101,482,702 | 0.8250 | 6.5998 | 2.43x | 11.8 | 462.4 | 8.4 MiB |

All PASS SHA-256 round-trip and were independently re-verified
(`handoffs/bench/specialized_baselines.md`, `handoffs/verification/specialized_results.json`).
FLAC `-8` is 0.95% smaller than VBZ; ONTZ SCM1 is 5.38% below FLAC `-8`, SEDG 8M 5.04% below,
`signal-speed` 3.2% below, `auto` 8M 4.1% below, `signal-rice` 1.45% below, SCM1 64M 5.3% below.
SPRING is the strongest specialized FASTQ baseline: ONTZ default 8M FQZ1 is +3.1% vs SPRING
(but 424 MB/s 1T / 26.5 MB RSS vs 4.2 MB/s / 591 MiB); FQZ4 single-block 81,940,062 B is -3.7%
vs SPRING (64M 82,311,743 B is -3.3%); FQZ3 single-block 84,083,787 B is -1.2% vs SPRING.
CoLoRd default `-q 4-avg` is lossy (not used); 1T default `-p balanced` measured 90,024,178 B.
SPRING RSS differs between harness (591 MiB) and verification (337.9/355.2 MiB); bytes, ratio,
CPU and round-trip agree. gzip compressed SHA-256 is non-deterministic (MTIME); size and decoded
SHA-256 match. Aligned reads (BAM/CRAM): **N/A** — no BAM corpus and ONTZ has no BAM support;
CRAM v3.1/BAM baselines are deferred (BGZF measured above).

### FASTQ entropy analysis (measured on the full corpus)

- 3,886 records; mean read length 31,655 bp; bases A 29.59%, T 29.59%, C 20.43%, G 20.39%
  (H0 = 1.9755 bits/base).
- Homopolymer runs: 28.2% of runs > 1; 49.6% of bases lie in runs > 1; mean run 1.426.
- Base conditional entropy: order1 1.932, order2 1.922, order3 1.917, order4 1.908, order5 1.894,
  order6 1.868 bits/base; held-out order-8 1.8170, order-10 1.7634; brotli q11 lw30 1.6943;
  xz -9e 1.7486; zstd -19 1.8260 (no newlines).
- Quality: ASCII 34..123 (89 distinct values), mean 64.1; H0 = 5.161 bits/qual.
- Quality conditional entropy: H(q|prev) 3.76; H(q|prev,hp) 3.738; H(q|prev,hp,pos) 3.737;
  H(q|prev1,prev2) 3.705 bits/qual; held-out order-2 3.7134; best single context
  `prev1,prev2,base,hp8` 3.6801; context mixing 3.6418; bidirectional H(q|prev1,next1) 3.1415
  (not causally achievable).
- Header template: `@<uuid> runid=<40hex> sampleid=no_sample read=<int> ch=<int> start_time=<ISO8601>`;
  header floor H_MM 74,937 B / range 78,575 B; lengths H_MM 5,974 B / log2 range 8,352 B.
- Quality run-length: mean run 1.29, 20.2% runs > 1; H(runlen)=0.981 bits/run, H(val)=5.158
  bits/run (RLE loses vs order-2).

### Signal physics (measured on subset)

- Noise σ per read (robust median |d2| estimate): ~9.44–17.82 ADC counts (median 11.53); quiet
  16-sample windows reach std ~7.7–9.2 (p5–p10), median window std 33.2 (steps/drift dominate).
- Dwells ~10–50 samples; steps 30–200 counts; slow drift within long dwells; noise nearly white
  (diff autocorr lag1 ~ ±0.1).
- Simple causal predictors (EWMA/Kalman with step reset) give residual H0 ≈ 6.64–6.70 bits/sample;
  oracle dwell-mean segmentation H0 ≈ 6.17 bits/sample (k=3.0). The gap to the noise floor
  (0.5·log2(2πeσ²) ≈ 5.7 bits at σ=12.5) is the target for better segmentation/context modeling.
- ADC has a real period-4/8/16 comb in absolute value (mod 4 residue 3 = 32.08%, mod 8 residue 7
  = 17.9%, mod 16 H=3.9709); causal gain only 0.0045–0.0133 bits/sample, smaller than table
  overhead (+634 KB over 16 blocks) — rejected.

## 5. Architecture

```
src/
  main.blood          CLI: enc / dec / info / bench / selftest / pod5-to-ontr
  container.blood     ONTZ v1 header, block frames, index footer, CRC32C, XXH64
  io.blood            streaming stdin/stdout/file I/O, bounded parallel pipeline, CLI parsing
  codec.blood         codec registry + block dispatch (store/signal/fastq/delta)
  codec_glue.blood    generated codec glue (make sync-codecs)
  checksum.blood      CRC32C (Castagnoli) + XXH64; CrcHw service
  checksum_hw.c       hardware CRC32C (4-way PMULL/PCLMUL, scalar fallback)
  signal/             edge (SEDG), scm (SCM1), levels (SLVL), speed (SFSH), dwell (SDW1),
                      rice (SFST), kalman (SKAL), rans, bitio, ontr
  fastq/              seq/qual/headers (FQZ1), cm_* (FQZ4), ovl_* (FQZ3), legacy b_* (FQZ2)
  pod5/               POD5 reader (C shim + Blood wrapper)
  ffi/                thin C11 shims (POD5 Arrow IPC reader, libzstd for VBZ baseline)
tests/                Blood tests: unit, property (std.Tape/verify.property), model (verify.spec), fuzz
tools/                corpus extraction, analysis, benchmark harness, conformance, build_linux.sh
experiments/<name>/   isolated prototype packages (own package.blood), never loaded by root
docs/                 SPEC.md, BENCHMARKS.md, ARCHITECTURE.md, EXPERIMENTS.md, USAGE.md,
                      CROSSCOMPILE.md
third_party/zstd/     vendored zstd 1.5.7 amalgamation (for static Linux builds)
```

### ONTZ v1 container (implemented in `src/container.blood`)

File header (16 bytes, LE): `magic "ONTZ" | version u8=1 | codec u8 | flags u16 | block_size u32 |
header_crc32c u32`, where `header_crc32c` = **CRC32C of the first 12 bytes** (offsets 0..11).
`FLAG_INDEX = 1` (bit 0 of flags) marks the index footer; `enc` always writes `flags = 1`.

Block frame header (40 bytes, LE): `magic "OBLK" | codec u8 | flags u8 | hdr_len u16=40 | seq u32 |
raw_len u32 | comp_len u32 | raw_crc32c u32 | comp_crc32c u32 | raw_xxh64 u64 | header_crc32c u32`,
where `header_crc32c` = **CRC32C of the first 36 bytes** (offsets 0..35). Block flags bit 0 =
`BLOCK_FLAG_RECORD_ALIGNED` (block ends on a record boundary).

Index footer (file mode, `FLAG_INDEX = 1`): `magic "OIDX" | n_blocks u64 | entries {offset u64,
comp_len u32, raw_len u32, raw_crc32c u32, codec u8, flags u8, reserved u16} | footer_crc32c u32 |
total_len u64 | magic "ONTZEND1"`.

Codec IDs: 0 = STORE, 1 = SIGNAL (ONT raw reads), 2 = FASTQ (4-line text), 3 = DELTA (generic
fallback), 255 = auto.

Signal payload magics: `SEDG` (edge-aware Kalman, max < 24 MiB), `SCM1` (sigma-scaled Kalman +
1080-context range coder, max ≥ 24 MiB), `SLVL` (540-context rANS levels), `SFSH` (fast rANS/Rice,
`signal-speed`/`signal-speed-rice`), `SDW1` (dwell, auto default), `SFST` (Golomb-Rice), legacy
`SKAL` (decode-only). FASTQ payload magics: `FQZ1` (columnar rANS, < 16 MiB), `FQZ4` (cm:
logistic-mixed adaptive range coder, ≥ 16 MiB for template-header inputs), `FQZ3` (hierarchical
pruned order-7..10 + homopolymer quality, fallback/decode), legacy `FQZ2` (decode-only). FQZ4
decode is hardened: `decode_fast` bounds-checks `hdr_len`/`seq_len`/`qual_len` before
`read_u32_le`; `SMix.new` caps capacity and `decode_fast` validates `total <= raw_len` and
`n <= raw_len/4 + 1` before allocating; `read_varint` bounds-checks `pos < src.len()` and
guards `shift >= 64`; malformed input fails `CodecError.Invalid { reason: "fastq cm" }`.
`--codec auto` validates an ONTR magic/version prefix as a complete ONTR stream; a generic file
that merely starts with `ONTR\x01\x00\x00\x00` falls back to generic DELTA/STORE (explicit
`--codec signal` still rejects malformed ONTR).

Codec interface (each codec module):

```
pub fn encode_into(raw: [u8], mut out: Bytes) fails { CodecError }
pub fn decode_into(comp: [u8], raw_len: u64, mut out: Bytes) fails { CodecError }
```

Blocks are independent; a block boundary must fall on a record boundary for SIGNAL/FASTQ (encoder
extends to the next boundary and sets block flags bit 0). Decoder verifies comp CRC32C before
decode and raw CRC32C + XXH64 after decode. `raw_len` is validated before allocation: `raw_len <=
block_size`, or `block_size + 4 MiB` for record-aligned blocks (`ONTR_EXTENSION_CAP`), global cap
`MAX_DECODE_RAW = MAX_BLOCK_SIZE + 4 MiB`.

### CLI

```
ontzip enc   [--codec auto|signal|signal-fast|signal-rice|signal-levels|signal-speed|signal-speed-rice|signal-edge|signal-scm|fastq|store|delta]
             [--signal-mode max|fast|rice|levels|speed|speed-rice|edge|scm] [--block-size N] [--threads N] [in] [out]
ontzip dec   [--threads N] [in] [out]
ontzip info  <file>
ontzip bench [--codec auto|signal|signal-fast|signal-rice|signal-levels|signal-speed|signal-speed-rice|signal-edge|signal-scm|fastq|store|delta]
             [--signal-mode max|fast|rice|levels|speed|speed-rice|edge|scm] [--block-size N] [--threads N] [--breakdown] [file]
ontzip selftest
ontzip pod5-to-ontr <in.pod5> <out.ontr> [--stride N] [--limit N]
ontzip --help | -h | help
```

`in`/`out` omitted or `-` means stdin/stdout. `bench` runs in memory and prints bytes, ratio,
encode/decode MB/s, peak RSS, SHA-256/CRC round-trip status; `--breakdown` adds per-stage decode
timings. (Earlier SPEC had the typo `ontzib info`; corrected to `ontzip info`.)

## 6. Final results

### Signal (corpora/signal_subset.ontr)

| Codec / mode | Bytes | bits/sample | vs VBZ | Enc MB/s | Dec MB/s | Peak RSS |
|---|---:|---:|---:|---:|---:|---:|
| **SCM1 single-block** (conformance) | **56,071,340** | **6.4918** | **−6.28%** | 64.5–65.3 | 56.0–65.7 | 418–533 MB |
| SCM1 64M (2 blocks) | 56,113,986 | 6.4968 | −6.21% | 60.6 / 108.9 | 51.1 / 111.6 | 737.7 MB |
| SCM1 32M (4 blocks) | 56,206,151 | 6.5075 | −6.06% | 60.4 / 175.3 | 51.8 / 199.0 | 810.4 MB |
| **SEDG 8M** (`--codec signal` default) | **56,273,581** | **6.5152** | **−5.95%** | 86.0 / 289.7 | 90.1 / 258.4 | 685.2 MB |
| SEDG single-block experiment | 56,221,896 | 6.5093 | −5.95% | 92.8 | 100.0 | 410.7 MB |
| SLVL levels single-block experiment | 56,229,696 | 6.5102 | −6.02% | 84.2 | 72.6 | 499.4 MB |
| SLVL levels 64M | 56,250,698 | 6.5120 | −5.98% | 63.7 / 141.3 | 69.3 / 137.5 | 770.2 MB |
| SLVL levels 8M | 56,655,076 | 6.5591 | −5.31% | 61.5 / 252.3 | 70.9 / 198.0 | 707.2 MB |
| SKAL kalman experiment (legacy decode) | 56,266,923 | 6.514 | −5.96% | 94.5 | 108.0 | 411.6 MB |
| **SDW1 dwell** (`--codec auto` default) | **56,818,260** | **6.5783** | **−5.04%** | 154.6 / 382.0 | 363.6 / 1002.7 bench; ~642 MB/s 1T locked streaming | 666.4 MB |
| SFST rice (`--codec signal-rice`) | 58,399,679 | 6.7614 | −2.39% | 114.6 / 499.8 | 179.1 / 826.4 | 689.9 MB |
| SFSH rANS (`--codec signal-speed`) | 57,364,988 | 6.6420 | −4.12% | 170.2 / 530.8 | 495.1 / 876.1 bench; 602.4 / 2103.6 report; 704 MB/s 1T / 2.64–2.92 GB/s 8T streaming (2 MiB) | 674.4 MB |
| SFSH Rice (`--codec signal-speed-rice`) | 58,911,689 | 6.8207 | −1.54% | 379.1 / 1288.0 | 475.4 / 1641.0 bench; 704.0 / 2383.9 report | 676.2 MB |
| Signal D rANS experiment | 56,854,889 | 6.5826 | −4.97% | 140.7 | 161.1 | 538.6 MB |
| Signal D Rice experiment | 58,415,428 | 6.7632 | −2.37% | 155.2 | 279.3 | 461.7 MB |
| FLAC 1.5.0 `-8` (specialized baseline) | 59,259,707 | 6.8610 | −0.95% | 31.4 | 185.4 | 2.7 MiB |
| POD5 VBZ baseline | 59,830,803 | 6.927 | — | 1,023.2 | 1,119.5 | 511.3 MiB |

`--codec signal` / `--signal-mode max` dispatches to SEDG for blocks < 24 MiB and SCM1 for blocks
≥ 24 MiB (`SCM_MIN_BLOCK = 25,165,824`). `--codec auto` on ONTR = dwell (`SDW1`). `signal-speed`
meets Phase 3: 602–704 MB/s 1T decode, 2.64–2.92 GB/s at 8T at 2 MiB blocks (3.46 GB/s devnull
observed under lower load), streaming RSS 51.1–61.1 MB at 8T 2 MiB (1 MiB 56.8–64.1 MB devnull /
50.6–53.1 MB pipe; 1T 2 MiB 704 MB/s devnull / 658 MB/s pipe; 4T 2 MiB 2.64 GB/s devnull / 2.36
GB/s pipe; all measured streaming configurations ≤ 64.1 MB / 61.1 MiB). Hardware CRC32C 14.1
GB/s from Blood (15.7 GB/s standalone); pure-Blood `xxh64_u2` ~24.5 GB/s vs `std.hash`
~13.6–14.4 GB/s.

### FASTQ (corpora/gm24631_271.fastq.gz)

| Codec / mode | Bytes | bits/base | vs zstd -19 | vs gzip -9 | Enc MB/s | Dec MB/s | Peak RSS |
|---|---:|---:|---:|---:|---:|---:|---:|
| **fq-cm** (experiment binary) | **81,940,054** | **5.3289** | **−17.11%** | **−26.47%** | 4.0 | 3.3 | 1.29 GB |
| **FQZ4 (cm) single-block** (integrated-fastq) | **81,940,062** | **5.3289** | **−17.11%** | **−26.47%** | 3.5* (3.3–4.0) | 3.4* (3.3) | 1.44 GB |
| FQZ4 64M (4 blocks) | 82,311,743 | 5.3531 | −16.73% | −26.13% | 3.31 | 2.86 | — |
| FQZ4 32M (8 blocks) | 82,764,716 | 5.383 | −16.27% | −25.73% | 2.6 | 2.1 | — |
| FQZ4 16M (15 blocks) | 83,059,897 | 5.402 | −15.98% | −25.46% | 1.4 / 5.1 (4T) | 2.4 / 4.0 (4T) | 3.03 GiB (bench) |
| **FQZ3 single-block** (integrated-fastq, fallback) | **84,083,787** | **5.468** | **−14.9%** | **−24.5%** | 44.5* (48–56) | 52.4* | 1.29 GB |
| FQZ3 64M (4 blocks, old build) | 85,036,759 | 5.530 | −14.0% | −23.7% | 38.9 / 73.5 | 54.9 / 146.7 | 2385.0 MB |
| FQZ3 32M (8 blocks, old build) | 85,690,004 | 5.573 | −13.3% | −23.1% | 37.3 / 73.0 | 60.2 / 144.3 | 1950.1 MB |
| FQZ3 16M (15 blocks, old build) | 86,521,250 | 5.627 | −12.5% | −22.4% | 34.3 / 68.4 | 62.0 / 156.2 | 1688.5 MB |
| SPRING arm64 (specialized baseline) | 85,078,528 | 5.5330 | −13.93% | −23.65% | 3.3 | 4.2 | 591 MiB |
| fq-compete FQZ2 (decode-only) | 85,225,679 | 5.543 | −13.8% | −23.5% | 114–119 | 214–236 | 1.26 GB |
| **FQZ1 8M default** (30 blocks) | **87,700,166** | **5.703** | **−11.3%** | **−21.3%** | 158.1 / 500.9 | 362.0 / 657.3 bench; 424.1 / 785.4 clean harness; 308 / 578 locked streaming; 374.8 / 615.6 conformance | 1230.5 MB (bench); 26.5–58.9 MB streaming |
| fq-columnar FQZ1 single-block | 86,179,820 | 5.605 | −12.8% | −22.7% | 156–168 | 373–389 | 800 MB |
| fq-dict prototype (not integrated) | 90,563,210 | 5.890 | −8.4% | −18.7% | 47.5* | 55.7* | 1.02 GB |
| zstd --ultra -22 | 96,890,094 | 6.301 | −2.0% | −13.1% | — | — | 1.01 GB |
| zstd -19 | 98,851,859 | 6.428 | — | −11.3% | — | — | 235.3 MB |
| gzip -9 | 111,431,629 | 7.247 | +12.7% | — | 4.0 | 286.0 | 1.4 MiB |

`--codec fastq`/`auto` uses FQZ1 for blocks < 16 MiB (default 8 MiB streaming path) and FQZ4 (cm)
for blocks ≥ 16 MiB (`OVL_THRESHOLD = 16_777_216`) on template-header inputs, with FQZ3/columnar
fallback for non-template/non-conforming inputs. FQZ2 remains decodable. FQZ4 is the size leader
(81,940,062 B single-block; 3.3–4.0 MB/s, 1.29–1.44 GB RSS); FQZ1 remains the fast default.
FQZ4 hardening (4 trap classes fixed in `src/fastq/cm_codec.blood` + `cm_smix.blood`; 6
regression tests in `tests/fastq_cm_tests.blood`) leaves bytes unchanged: 81,940,062 B
integrated / 81,940,054 B experiment; 64M CLI 82,311,743 B; conformance `fq-cm` +
`integrated-fastq` PASS 12/12.

### Phase 2/3 verdict

- **Signal < 45 MB / < 5.2 bits/sample: NOT reachable.** Free-side-info noise floor 5.1693
  bits/sample = 44,648,224 B (44.65 MB) held-out; paying for the 8-bucket sigma side info gives
  **5.4547 bits/sample = 47,113,278 B (47.11 MB)** > 45 MB; explicit dwell decomposition 6.73–6.83
  bits/sample (58.1–59.0 MB); best causal SCM1 6.4918 bits/sample (56,071,332 B), ~1.29
  bits/sample (~11.2 MB) above the target. The gap is the dwell/step structure cost (steps 0.9209
  + lengths 0.4545 bits/sample), not the noise.
- **FASTQ < 80 MB: NOT reached.** Best FQZ4 (cm) 81,940,062 B (5.3289 bits/base), 1.94 MB above
  80 MB; measured causal floor 82,138,269 B = 82.14 MB (brotli seq 26,052,719 + mixed qual
  55,998,623 + hdr 78,575 + len 8,352); FQZ4's adaptive coder beats the held-out estimate by
  198,215 B (sequence 25,872,482 B = 1.6826 b/base; quality 55,972,279 B = 3.6401 b/qual;
  headers 95,263 B), so the causal floor is ~82.0–82.14 MB; static-model floor ~85.0–85.2 MB.
  Overlap dead at 0.04x coverage (exact matches ≥ 30 bp cover 8.18% of bases; LZ best −48 KB vs
  order-8, +399 KB vs order-10). Reaching 80 MB would need quality ≤ 3.5028 bits/qual (best
  causal 3.6401) or sequence ≤ 1.5593 bits/base (best measured 1.6826).
- **Phase 3 speed: met** by `signal-speed` (602–704 MB/s 1T, 2.64–2.92 GB/s 8T at 2 MiB blocks,
  3.46 GB/s devnull observed under lower load; streaming RSS 51.1–61.1 MB at 8T 2 MiB, 1 MiB
  56.8–64.1 MB devnull / 50.6–53.1 MB pipe; all measured streaming configurations ≤ 64.1 MB /
  61.1 MiB). Hardware CRC32C 14.1 GB/s.

## 7. Experiment ledger (final statuses)

| ID | Track | Hypothesis | Result | Status |
|---|---|---|---|---|
| S0 | signal | VBZ baseline (pod5.vbz_compress_signal) | 0.8659 B/sample (6.927 bits) | baseline |
| S1 | signal | delta+zigzag order-0 entropy | 6.697 bits/sample | bound |
| S2 | signal | EWMA/Kalman causal predictor + step reset | H0 6.64–6.70 bits | explored |
| S3 | signal | oracle dwell-mean segmentation | H0 6.17 bits (k=3.0) | bound |
| S4 | signal | Kalman + context rANS (Signal A) | 56,266,923 B = 6.514 b/s (SKAL, legacy decode) | complete |
| S5 | signal | dwell segmentation + level/step/noise coding (Signal B) | 56,732,772 B = 6.568 b/s (SDW1, auto default) | complete |
| S6 | signal | context-mixing / bitplane / LPC (Signal C) | **SCM1 56,071,332 B = 6.4918 b/s = 6.28% below VBZ** | complete, integrated |
| S7 | signal | fast Golomb-Rice + SIMD + floor (Signal D) | rANS 56,854,889 B (6.5826 b/s), Rice 58,415,428 B (6.7632 b/s); floor ~6.55–6.62 | complete |
| S8 | signal | level dictionary + dwell-time modeling (Signal E) | SLVL 56,229,696 B = 6.5102 b/s; 64M 56,250,698 B | complete, integrated |
| S9 | signal | edge mask + jump delta + MAD + LPC + bitplane (Signal F) | SEDG 56,221,896 B = 6.5093 b/s; 8M 56,273,581 B = 6.5152 b/s | complete, integrated |
| S10 | signal | noise-floor attack (Signal G) | free-side-info floor 5.1693 b/s; paying sigma 5.4547 b/s = 47.11 MB; < 5.2 not reachable | complete |
| S11 | signal | fast decode architecture (Signal H) | SFSH rANS 57,364,988 B = 6.6420 b/s; 602–704 MB/s 1T, 2.64–2.92 GB/s 8T at 2 MiB | complete, integrated |
| F0 | fastq | zstd -19 / gzip -9 / zstd -22 baselines | 98,851,859 / 111,431,629 / 96,890,094 B; specialized SPRING 85,078,528 B, CoLoRd 90,024,198 B, BGZF 101,482,702 B | baseline |
| F1 | fastq | columnar + context rANS (FASTQ A) | FQZ1 86,179,820 B single-block; 8M 87,700,166 B = 5.703 b/base | complete, integrated |
| F2 | fastq | competing columnar codec (FASTQ B) | FQZ2 85,225,679 B = 5.543 b/base | complete, decode-only |
| F3 | fastq | entropy floor + dictionary (FASTQ C) | floor 82.14 MB; fq-dict 90,563,210 B | complete |
| F4 | fastq | quality context mixing + adaptive arithmetic + high-order sequence (FASTQ D) | FQZ4 (cm) 81,940,062 B = 5.3289 b/base = 17.11% below zstd -19, 3.7% below SPRING (3.3–4.0 MB/s, 1.29–1.44 GB RSS); 64M 82,311,743 B; hardened (4 trap classes fixed, 6 regression tests) | complete, integrated ≥ 16 MiB |
| F5 | fastq | overlap + homopolymer quality (FASTQ E) | FQZ3 84,083,787 B single-block = 5.468 b/base; 64M 85,036,759 B | complete, fallback/decode |
| C0 | container | ONTZ v1 + streaming + parallel (spine) | landed; 129/129 tests; hardware CRC32C 14.1 GB/s; perf patch (channel pipeline + raw pool + xxh64_u2); auto ONTR fallback; make linux 1,692,240 B | complete |
| P0 | pod5 | C Arrow IPC reader + ONTR export | landed; `pod5-to-ontr --stride 4` byte-exact | complete |
| X0 | build | zig cc static x86_64-linux-musl | landed; 1,692,240 B static ELF, sha256 `f71b453c…` (BLOOD_CPU=x86-64-v3) | complete |
| R0 | red team | adversarial inputs, corruption fuzzing | all previously reported traps fixed and verified on final build: 3 signal codecs (SFSH rANS freq table, SLVL freq sum + metadata, SDW1 bounds) + 4 FQZ4 (cm) trap classes + auto ONTR fallback; 6 new FQZ4 regression tests; case suite 627 checks 0 traps, payload fuzz all codecs 0 traps, container fuzz quick 1,470 cases 0 traps; 36 accepted_invalid documented | complete |
| B0 | bench | reproducible size/speed/RSS leaderboard | 7 baselines MATCH; specialized FLAC/zstd/BGZF/gzip/SPRING/CoLoRd baselines verified; final rows in BENCHMARKS.md | complete |
| K0 | conformance | conformance + leaderboard runner | signal 9/9, FASTQ 12/12, all PASS; FASTQ rank 2 integrated-fastq 81,940,062 B (FQZ4) | complete |
| Q0 | perf | profiling, SIMD, multi-core scaling, <64 MB streaming | perf patch applied: 8T 2 MiB 2.92 GB/s devnull at 52.6–61.1 MB, 2.64 GB/s pipe at 51.1–60.9 MB; 1T 704/658 MB/s; SIMD negative on hot loops | complete |
| D0 | docs | README, ARCHITECTURE, EXPERIMENTS, USAGE, BENCHMARKS, SPEC | final 2026-12-26 14:30 UTC | complete |

## 8. Verification plan (final gates)

- `blood check` ok; `blood lint` 0 findings; `blood test` **129/129**; `blood build` ok;
  `./build/ontzip selftest` **9/9**; `build/ontzip` 1,282,819 B, sha256 `2da1d505…`.
- Property tests (`std.Tape` / `verify.property`) for entropy coder, predictors, varint, checksums,
  container; model checking (`verify.spec`) for the streaming container state machine (proved 1511
  states); fuzz corrupted frame headers, truncated blocks, bad CRCs, oversized lengths (0 traps on
  final build; `raw_len` DoS rejected at ~2.5 MB RSS).
- Bit-exact round-trip on both corpora (SHA-256 of raw vs decoded) with zero temp files:
  signal `b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d`, FASTQ
  `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74`.
- Conformance: signal 9/9 edge cases, FASTQ 12/12 edge cases, all PASS (leaderboard
  2026-12-26T00:17Z; signal rank 1 `integrated-signal` 56,071,340 B; FASTQ rank 1 `fq-cm`
  81,940,054 B, rank 2 `integrated-fastq` 81,940,062 B (FQZ4), rank 3 `fq-overlap` 84,083,779 B).
- FQZ4 hardening: 4 repros `fq4_trunc30`/`fq4_oom_total`/`fq4_oom_n`/`fq4_varint2` exit 1
  with `CodecError.Invalid { reason: "fastq cm" }`; FQZ4 payload fuzz 1,455/1,455 clean_fail,
  0 traps; `attack_fq_cm` 7 clean; quick container mutation fuzz 1,470 cases (1,176 clean_fail,
  294 timeout at 5 s cap, 0 traps); conformance `fq-cm` + `integrated-fastq` PASS 12/12;
  corpus round-trip 81,940,054 B (fq-cm) / 81,940,062 B (integrated) SHA-256 `417e1b94…`;
  64M CLI 82,311,743 B. Auto fallback: `auto_fake_ontr.bin` 48 -> 142 B delta=1, byte-exact
  round-trip; explicit `--codec signal` still rejects malformed ONTR.
- Red-team final status: all previously reported traps fixed and verified on the final build —
  3 signal codecs + 4 FQZ4 + auto fallback. Case suite 627 checks: 410 ok, 181 clean_fail, 36
  accepted_invalid, 0 traps, 0 wrong_roundtrip; payload fuzz on final build: all signal codecs
  (SEDG/edge, SCM1, SFSH rANS, SFSH rice, SLVL, SDW1, SFST rice, SKAL) 0 traps; FQZ1/FQZ3 0
  traps; FQZ4 1,455/1,455 clean_fail 0 traps; container fuzz quick 1,470 cases (1,176
  clean_fail, 294 timeout at 5 s cap, 0 traps); 36 accepted_invalid documented (4 signal ONTR
  edge, 10 FASTQ non-template/qual edge, 22 container info/raw_len edge).
- Refinement types (`where`) for header invariants/bit widths; typed effects (`needs`/`provide`)
  for I/O; hardware CRC32C via C FFI (`CrcHw`).
- `make linux` → `build/ontzip-linux` 1,692,240 B static x86-64 ELF stripped, sha256
  `f71b453ca4b67ce3ec136de573d8f4ad124f827cf93963fc34c6dec8f4ff6731` (BLOOD_CPU=x86-64-v3);
  runtime execution on x86-64 Linux unverified locally (no qemu/Docker).

## 9. Corrections applied to this SPEC

1. ONTR per-read metadata is **54 B** (16 B read_id + 34 B fields + 4 B `n_samples`), not 50 B.
2. ONTZ file header trailing u32 is **CRC32C of the first 12 bytes** (not reserved).
3. Block header trailing u32 is **CRC32C of the first 36 bytes** (not reserved).
4. `FLAG_INDEX = 1` (bit 0 of file flags); block flags bit 0 = record-aligned.
5. CLI typo `ontzib info` → `ontzip info`.
6. zstd --ultra -22 (96,890,094 B) and gzip -9 (111,431,629 B) baselines filled in.
7. Phase 2 targets (< 45 MB / < 5.2 bits/sample signal; < 80 MB FASTQ) are below the measured
   floors on this corpus; final results and floor analysis added.
8. `raw_len <= block_size` is enforced (with a 4 MiB record-alignment extension); `raw_len` DoS
   rejected before allocation.
9. FASTQ non-template headers are supported (`rcnt/scnt == 0` allowed); zero-length FASTQ
   no-newline round-trips; `make linux` succeeds with vendored zstd; red-team findings fixed.
10. FQZ4 (cm) is integrated for FASTQ blocks ≥ 16 MiB on template-header inputs (81,940,062 B
    single-block; 64M 82,311,743 B); FQZ3 remains the fallback/decode path (84,083,787 B
    single-block; 16M/32M/64M 86,521,250 / 85,690,004 / 85,036,759 B from the pre-FQZ4 build).
11. Specialized baselines added (FLAC -8 59,259,707 B; zstd -19/-22 raw int16 72,118,275 /
    71,042,005 B; BGZF 84,730,503 B signal / 101,482,702 B FASTQ; gzip -9 85,876,641 B signal;
    SPRING 85,078,528 B; CoLoRd 90,024,198 B); BAM/CRAM N/A (no corpus, no BAM support).
12. Perf patch applied to `src/io.blood` + `src/checksum.blood` (channel pipeline, raw-buffer
    pool, inflight caps 1M/2M = 8 initial / 1M = 10, 2M = 8 max, 4M/8M = 3, pure-Blood
    `xxh64_u2`); 8T 2 MiB 2.92 GB/s devnull at 52.6–61.1 MB, 2.64 GB/s pipe at 51.1–60.9 MB.
13. Red-team trap fixes: SFSH rANS freq table validation, SLVL freq sum + metadata validation,
    SDW1 bounds checks, `--codec signal-edge` mode 6; regression tests added (129/129).
14. Final build hashes: `build/ontzip` 1,282,819 B sha256 `2da1d505…` (rebuilt 12:11 UTC);
    `build/ontzip-linux` 1,692,240 B sha256 `f71b453c…`.
15. FQZ4 (cm) hardening: 4 HIGH trap classes fixed in `src/fastq/cm_codec.blood` +
    `cm_smix.blood` (header/length bounds before `read_u32_le`; `SMix.new` capacity cap +
    `total <= raw_len` and `n <= raw_len/4 + 1` validation; `read_varint` bounds + shift >= 64
    guard); 6 regression tests in `tests/fastq_cm_tests.blood`; malformed input fails
    `CodecError.Invalid { reason: "fastq cm" }`. `--codec auto` ONTR false positive fixed
    (validates ONTR prefix, falls back to generic DELTA/STORE; regression test in
    `tests/container_tests.blood`).
