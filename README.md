# ONTZ — Oxford Nanopore Genomic Compression Engine

ONTZ is a standalone, lossless compression suite for Oxford Nanopore Technologies (ONT) data,
written in [Blood](https://github.com/anomalyco/blood) v0.0.23. It compresses:

- **Raw signal** — int16 current traces at 4–5 kHz (ONTR v1 interchange, native POD5 input).
  Goal: beat POD5/VBZ by **≥ 20–40% size** at **≥ 500 MB/s decode per core** (multi-GB/s parallel).
- **Basecalled reads** — FASTQ (4-line text). Goal: beat `zstd -19` and `gzip` by **≥ 30–50% size**
  at **≥ 300–600 MB/s single-thread decode**.
- **Aligned reads** — BAM/SAM (native `BAMZ` v1 rANS fast path and `BAMZ` v2 learned quality
  model, optional reference).
- **Variants** — VCF (native `VCF1` columnar range coder).
- **Tables** — Parquet table mode (`PQT1`, schema-aware column codecs) and generic container.
- **Container (ONTZ v1)** — seekable, checksummed (CRC32C + XXH64), independent 8/16 MiB blocks,
  stdin/stdout streaming with **< 64 MB constant RAM** on arbitrarily large streams, parallel block
  encode/decode.
- **Portability** — native macOS arm64 build plus local `make linux` cross-compile to a static
  `x86_64-unknown-linux-musl` binary via `zig cc` (no cloud CI, no Docker).

> **Status (2026-12-27, Wave 3 — commit 387ca2e0).** The ONTZ v1 container, streaming/parallel pipeline,
> CLI (`enc`/`dec`/`info`/`bench`/`selftest`/`pod5-to-ontr`/`table enc|dec`), CRC32C/XXH64 with
> hardware CRC32C (`src/checksum_hw.c`, 14.1 GB/s), POD5 C reader, signal codecs (`SEDG`, `SCM1`,
> `SCM2`, `SCM3`, `SLVL`, `SFSH` rANS/Rice, `SDW1`, `SFST`, legacy `SKAL`), FASTQ codecs (`FQZ1`,
> `FQZ4` v1/v2, `FQZ3`, `FQZ5` `fastq-cons`/`fqz5`, `FQZR` `--ref`, legacy `FQZ2`), BAM codecs
> (`BAMZ` v1 `--codec bam` rANS fast path, `BAMZ` v2 `--codec bam2` learned quality model), VCF
> (`VCF1`/`VCFR`), native POD5 (`P5MD`/`P5SG`/`P5FB` with SCM3), Parquet table mode (`PQT1`), and
> static Linux cross-compile are committed (387ca2e0). Root tests: **180/180** pass;
> `selftest` **10/10**; `blood check` ok; `blood lint` **0 findings**; `pod5-to-ontr --stride 4`
> reproduces `corpora/signal_subset.ontr` byte-exactly; `build/ontzip` is **3,304,275 B** (sha256
> `a3fb584c…`); `make linux` builds a **3,661,264 B** static x86-64 ELF (sha256 `494792f8…`,
> vendored zstd 1.5.7, BLOOD_CPU=x86-64-v3). Workspace `du -sh ~/ontzip` = **3.4 GB**
> (< 4.8 GB cap). FQZ4 (cm) hardening landed (4 trap classes fixed: header/length bounds, SMix
> capacity + `total`/`n` validation, varint bounds and shift guard; 6 regression tests in
> `tests/fastq_cm_tests.blood`), and `--codec auto` validates the ONTR prefix and falls back to
> generic DELTA/STORE on malformed ONTR (explicit `--codec signal` still rejects it).
>
> **Targets vs measured reality (honest accounting).** The original goals — ≥ 20–40% below VBZ on
> signal and ≥ 30–50% below zstd -19 on FASTQ — are **not physically reachable on this corpus**
> and were **not met**. Signal's causal floor is ~6.55–6.62 bits/sample (vs VBZ 6.927); the best
> signal codec **SCM1** reaches **6.4918 bits/sample = 6.28% below VBZ** (56,071,332 B single-block;
> 56,273,581 B at 8 MiB blocks with SEDG; 56,113,986 B at 64 MiB blocks with SCM1) and is 5.38%
> below the strongest specialized signal baseline, FLAC 1.5.0 `-8` (59,259,707 B = 6.8610
> bits/sample). Wave 3 **SCM3** reaches 56,092,001 B = 6.4942 b/s at 64M (dec 185 MB/s 1T) and
> native pod5 SCM3 reaches **511,722,541 B = 6.2583 b/s** on plasmid (-7.63% vs VBZ, -7.56% vs
> FLAC -8) and **230,175,242 B = 6.5124 b/s** on chrom at 8M / **229,329,414 B = 6.4885 b/s** at
> 64M; the <55 MB / >300 MB/s 1T targets were not met. FASTQ's measured causal floor is
> **82.14 MB** (vs zstd -19 98,851,859 B = ~17% headroom); the best codec **FQZ4** (cm, integrated
> for blocks ≥ 16 MiB) reaches **81,940,062 B = 5.3289 bits/base = 17.11% below zstd -19 = 15.43%
> below zstd -22 = 26.47% below gzip -9 = 3.7% below SPRING** (3.3–4.0 MB/s, 1.29–1.44 GB RSS),
> and the best fast codec **FQZ1** reaches **87,700,166 B = 5.703 bits/base = 11.3% below zstd -19**
> at the default 8 MiB blocks (424 MB/s 1T, 26.5 MB RSS; +3.1% vs SPRING). Wave 3 **FQZ5**
> (`--codec fastq-cons`) reaches **304,824,907 B** on 16S (-1.88% vs CoLoRd) and **168,120,059 B**
> on zymo (-8.51% vs CoLoRd), and the **R3** learned quality experiment reaches **77,826,106 B**
> on gm24631 (-5.021% vs FQZ4, below 78 MB, at 0.40/0.38 MB/s, not integrated). **Phase 2
> targets** (signal < 45 MB / < 5.2 bits/sample; FASTQ < 80 MB) are **not reached**: the
> free-side-info signal noise floor is 5.11–5.17 bits/sample (44.2–44.6 MB), but paying for the
> per-dwell sigma bucket alone costs 5.4547 bits/sample = 47.11 MB, and the best causal codec is
> 6.4918 bits/sample (56.07 MB); FASTQ's best causal floor is 82.14 MB and the best codec
> 81.94 MB (1.94 MB above 80 MB), with cross-read overlap dead at 0.04x coverage. **Phase 3
> speed targets** are met by `signal-speed` (SFSH rANS): 602–704 MB/s 1T decode, 2.64–2.92 GB/s
> at 8T at 2 MiB blocks (3.46 GB/s devnull observed under lower load), streaming RSS 51.1–61.1 MB
> at 8T 2 MiB (all measured streaming configurations ≤ 64.1 MB / 61.1 MiB). Wave 3 BAMZ v2
> (`--codec bam2`) beats CRAM v3.1 by 10%+ on all three BAM corpora (**96,243,396 / 43,297,186 /
> 35,435,672 B** with `--ref`, -12.67% / -10.18% / -34.30%) at ~0.4 MB/s 1T; BAMZ v1 rANS
> (`--codec bam`) is the fast path (222 MB/s 1T / 570 MB/s 4T, 109,754,801 / 48,523,856 /
> 38,859,980 B). Verified baseline numbers (including specialized FLAC/SPRING/CoLoRd/BGZF),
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
cd ~/ontzip
blood build                      # -> build/ontzip (3,304,275 B, sha256 a3fb584c…)
./build/ontzip --help            # usage on stderr, exit 0
make check                       # blood check + blood lint (0 findings)
make test                        # blood test: 180/180
make selftest                    # ./build/ontzip selftest: 10/10
make linux                       # -> build/ontzip-linux (3,661,264 B static x86-64 ELF)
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
ontzip enc   [--codec auto|signal|signal-fast|signal-rice|signal-levels|signal-speed|signal-speed-rice|signal-edge|signal-scm|signal-scm2|signal-scm3|fastq|fastq-cons|fqz5|bam|bam2|vcf|pod5|store|delta]
             [--signal-mode max|fast|rice|levels|speed|speed-rice|edge|scm|scm2|scm3] [--ref <ref.fa>] [--block-size N] [--threads N] [in] [out]
ontzip dec   [--threads N] [--ref <ref.fa>] [in] [out]
ontzip info  <file>
ontzip bench [--codec ...] [--signal-mode ...] [--ref <ref.fa>] [--block-size N] [--threads N] [--breakdown] [file]
ontzip table enc|dec [--mode auto|columnar|fastq] [--ref <ref.fa>] [--threads N] [in] [out]
ontzip selftest
ontzip pod5-to-ontr <in.pod5> <out.ontr> [--stride N] [--limit N]
ontzip --help | -h | help
```

`in`/`out` omitted or `-` means stdin/stdout. `--codec auto` on ONTR emits SIGNAL blocks (default
mode `fast` = dwell `SDW1`); on FASTQ it emits FASTQ blocks (FQZ1 at 8 MiB, FQZ4 (cm) at ≥ 16 MiB
for template-header inputs, FQZ3 fallback); on POD5 it emits native POD5 blocks; on BAM/BGZF it
emits BAMZ; on VCF it emits VCF1; otherwise DELTA/STORE. `--codec auto` validates an ONTR
magic/version prefix as a complete ONTR stream; a generic file that merely starts with
`ONTR\x01\x00\x00\x00` falls back to generic DELTA/STORE (explicit `--codec signal` still
rejects malformed ONTR). All signal modes share container codec ID `SIGNAL=1`; the block payload
magic (`SKAL`, `SDW1`, `SFST`, `SLVL`, `SFSH`, `SEDG`, `SCM1`, `SCM2`, `SCM3`) selects the
decoder. FASTQ payload magics are `FQZ1` (columnar rANS), `FQZ4` (cm: logistic-mixed adaptive
range coder, v1/v2), `FQZ3` (hierarchical pruned order-7..10 sequence + homopolymer quality,
fallback/decode), `FQZ5` (`fastq-cons`/`fqz5` high-coverage overlap/consensus), `FQZR` (`--ref`
reference-guided), and legacy `FQZ2` (decode-only). BAM payload magic is `BAMZ` (v1 rANS fast
path `--codec bam`, v2 learned quality model `--codec bam2`, optional `--ref`); VCF payload
magics are `VCF1` + `VCFR`; native POD5 blocks are `P5MD`/`P5SG`/`P5FB`; table mode uses `PQT1`
or routes to FQZ4/BAMZ.

## Corpus

| File | Bytes | Content |
|---|---:|---|
| `corpora/chrom_acc_576.pod5` | 245,311,232 | 966 reads, 282,753,070 samples, R10.4.1 5 kHz |
| `corpora/signal_subset.ontr` | 138,208,120 | 242 reads (every 4th), 69,097,518 samples, 138,195,036 raw sample bytes |
| `corpora/gm24631_271.fastq.gz` | 111,565,984 | 3,886 reads, 123,012,560 bases, 246,637,171 raw FASTQ bytes |
| `corpora/signal_baselines.json` | 306 | exact baseline numbers |
| `corpora/wave2/zymo_gut_200k.fastq.gz` | 284,634,034 | Wave 2 Zymo gut mock: 200,000 reads, 317,695,885 bases, 711,760,223 raw FASTQ bytes |
| `corpora/wave2/bact_16s_barcode05.fastq` | 1,039,248,644 | Wave 2 16S amplicon: 334,571 reads, 512,598,331 bases |
| `corpora/wave2/demo_tumor.bam` | 207,601,904 | Wave 2 ONT chr20 aligned BAM: 14,990 records, 224,493,646 bases |
| `corpora/wave2/demo_normal.bam` | 90,012,452 | Wave 2 ONT chr20 aligned BAM: 7,642 records, 97,084,654 bases |
| `corpora/wave2/demo.bam` | 69,977,139 | Wave 2 ONT chr6/chr20/chrM aligned BAM: 6,632 records, 71,428,107 bases |
| `corpora/wave2/chr20.fna` | 65,518,244 | GRCh38 chr20 reference |
| `corpora/wave2/demo.fasta` | 238,627,688 | chr6/chr20/chrM reference for `demo.bam` |
| `corpora/wave2/plasmid_556.pod5` | 556,222,416 | Wave 2 native POD5: 208 reads, 654,130,945 samples, 1,308,261,890 raw int16 bytes |

Wave 2/3 workspace: `du -sh ~/ontzip` = 3.4 GB (< 4.8 GB cap).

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

`zstd --ultra -22`, `gzip -9`, and the columnar split numbers were measured by the maintainer and
recorded in [docs/BENCHMARKS.md](docs/BENCHMARKS.md).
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
`docs/benchmarks/specialized_baselines.md`):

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
decoded SHA-256 match. Aligned reads (BAM/CRAM): measured in Wave 2 — CRAM v3.1 level 9 is the
strongest aligned baseline (109,816,467 / 48,047,252 / 53,724,957 B on demo_tumor / demo_normal /
demo; 47.1% / 46.6% / 23.2% smaller than the distributed BAMs). ONTZ now has two native BAM
codecs: `--codec bam` (BAMZ v1 rANS fast path, 109,754,801 / 48,523,856 / 38,859,980 B with
`--ref`, dec 222 MB/s 1T / 570 MB/s 4T; old range-coded 107,038,839 / 47,425,190 / 38,859,980 B
still decode) and `--codec bam2` (BAMZ v2 learned quality model, max-compression tier:
**96,243,396 / 43,297,186 / 35,435,672 B** with `--ref`, -12.67% / -10.18% / -34.30% vs CRAM
v3.1, ~0.4 MB/s 1T). See Wave 2 and Wave 3 sections below.

### Wave 2 baselines (measured 2026-12-26 21:22Z+)

Full tables, commands and caveats: [docs/BENCHMARKS.md](docs/BENCHMARKS.md) Wave 2 section and
`docs/benchmarks/wave2_baselines.md`. All rows PASS SHA-256
round-trip except SPRING on `zymo_gut_200k.fastq.gz` (header corruption, documented below).

FASTQ — `zymo_gut_200k.fastq.gz` (711,760,223 raw B, 317,695,885 bases) and
`bact_16s_barcode05.fastq` (1,039,248,644 raw B, 512,598,331 bases):

| Codec | Threads | zymo bytes | zymo bits/base | 16S bytes | 16S bits/base | Round-trip |
|---|---:|---:|---:|---:|---:|---|
| **CoLoRd 1.2.1 `-q org -p memory`** | 4 | **183,765,606** | **4.6275** | **310,677,652** | **4.8487** | PASS (sha256) both |
| SPRING arm64 `-c -l` | 1 | 207,489,536 | 5.2248 | 348,765,696 | 5.4431 | **FAIL (zymo headers)** / PASS (16S) |
| zstd 1.6.0 `--ultra -22 -T1` | 1 | 209,193,546 | 5.2680 | 357,919,190 | 5.5860 | PASS (sha256) both |
| BGZF 1.25 `bgzip -l 9` | 1 | 282,121,447 | 7.1042 | 492,040,937 | 7.6792 | PASS (sha256) both |
| gzip 487.40.2 `-9` | 1 | 273,403,797 | 6.8847 | 503,139,806 | 7.8524 | PASS (sha256) both |

- **SPRING is not lossless on zymo**: 38,118/200,000 header lines differ (`hac@v4.2.0` →
  `hac2v4.2.0`/`hac4v4.2.0`/`hac0v4.2.0`; all zymo headers contain an internal `@`), decoded
  SHA-256 `3f8df98b…` vs raw `4fb5bda6…`, decoded 711,755,334 vs 711,760,223 B; sequence/`+`/
  quality lines are byte-identical. Root cause: SPRING ID compression with variable token counts
  across UUID hex runs. 16S headers have no internal `@` and SPRING round-trips there (PASS).
  CoLoRd is the strongest lossless baseline on both corpora.

Aligned BAM/CRAM v3.1 (samtools 1.25; all PASS SHA-256 SAM round-trip) and ONTZ native BAM codec
(`--codec bam`, BAMZ; Track C):

| Corpus | Original BAM | BGZF default | BGZF level 9 | CRAM v3.1 | CRAM v3.1 level 9 | **ONTZ BAMZ `--ref`** | ONTZ BAMZ no-ref | Ref |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| `demo_tumor.bam` | 207,601,904 | 207,540,478 | 197,811,852 | 110,211,169 | 109,816,467 | **107,038,839** | 114,758,168 | `chr20.fna` |
| `demo_normal.bam` | 90,012,452 | 90,013,463 | 85,915,615 | 48,205,626 | 48,047,252 | **47,425,190** | 51,427,738 | `chr20.fna` |
| `demo.bam` | 69,977,139 | 69,978,547 | 66,487,515 | 53,936,768 | 53,724,957 | **38,859,980** | 39,407,476 | `demo.fasta` |

CRAM v3.1 level 9 is the strongest aligned-read baseline: 47.1% / 46.6% / 23.2% smaller than the
distributed BAMs. ONTZ BAMZ `--ref` beats CRAM v3.1 level 9 on all three corpora (-2.53% /
-1.29% / -27.67%; -2.88% / -1.62% / -27.95% vs CRAM v3.1 default) and beats BGZF by 1.71–1.94x;
bits/base 3.8144 / 3.9079 / 4.3525. BGZF level 9 saves 4.7–5.0%; default `samtools view -b` is
within ±0.01%.

POD5 signal (raw int16 samples; all PASS SHA-256 round-trip):

| Corpus | VBZ sum | FLAC 1.5.0 `-8` | zstd 1.6.0 `--ultra -22 -T1` |
|---|---:|---:|---:|
| `plasmid_556.pod5` (208 reads, 654,130,945 samples, 1,308,261,890 raw B) | 553,997,927 (0.8469 B/s, 6.7754 b/s) | **553,602,435** (0.8463 B/s, 6.7705 b/s) | 608,477,607 (0.9302 B/s, 7.4417 b/s) |
| `chrom_acc_576.pod5` (966 reads, 282,753,070 samples, 565,506,140 raw B) | 244,780,185 (0.8657 B/s, 6.9256 b/s) | **242,558,776** (0.8578 B/s, 6.8628 b/s) | 288,690,528 (1.0211 B/s, 8.1680 b/s) |

FLAC -8 is 0.91% smaller than VBZ on `chrom_acc_576` and 0.07% smaller on `plasmid_556`; zstd -22
raw int16 is 19.0% larger than FLAC -8 on `chrom_acc_576`. `chrom_acc_576` VBZ sum matches the
Wave 1 number exactly. Harness: `tools/bench.sh baselines --only wave2 --timeout 7200`.

**Parquet+zstd and VCF add-on** (pyarrow 22.0.0; generic columnar container / lossy variant
summary, not domain codecs; pyarrow's default zstd level is **1**, not 3): on `gm24631_271.fastq.gz`
`name/seq/qual`, Parquet zstd default L1 is 114,635,137 B (7.4552 b/base), explicit L3
108,567,322 B (7.0606 b/base), L19 94,730,482 B (6.1607 b/base) — L19 is 13.5% larger than ONTZ
FQZ4 (81,940,062 B) and 7.4% larger than FQZ1 8M (87,700,166 B); on `demo_tumor.bam` SAM columns,
Parquet zstd L1 is 176,376,081 B (6.2853 b/base), explicit L3 156,880,220 B (5.5905 b/base; R4
tuned writer 156,851,031 B), L19 130,075,867 B (4.6354 b/base; R4 130,076,336 B) — L19 is 18.4%
larger than CRAM v3.1 L9 (109,816,467 B), 21.5% larger than ONTZ BAMZ `--ref` (107,038,839 B),
and 37.3% smaller than the original BAM. VCF from `demo_tumor.bam` + `chr20.fna` (3,491 SNPs) is
26,344 B BGZF (60.37 bits/variant) / 28,879 B gzip -9 (66.18 bits/variant) — lossy, compared only
at its own level. R4's real ONT VCF comparison: Sniffles2 SV VCF 29,193,537 B BGZF → 14,152,349 B
columnar prototype (-51.5%); happy small-variant VCF 105,660,000 B BGZF → 42,178,484 B columnar
(-60.1%). R5's native ONTZ VCF codec (`--codec vcf`, VCF1) goes further on
`giab_hg001_happy.vcf.gz`: **28,733,704 B** = 39.248 bits/variant = 3.560x BGZF (-71.9% vs BGZF,
-56.8% vs zstd -19, -56.8% vs Parquet L19), 4T enc 520.3 / dec 580.2 MB/s; Parquet table mode
(`ontzip table enc|dec`) beats Parquet L19 by 11.3% on the FASTQ table (FQZ4 84,034,202 B) and
11.8–17.7% on the SAM table (BAMZ 114,758,573 B no-ref / 107,039,243 B `--ref`). Full tables in
[BENCHMARKS.md](docs/BENCHMARKS.md) and `docs/benchmarks/wave2_baselines.md`.

### Wave 2 codec results (2026-12-27)

| Codec / mode | Corpus | Bytes | bits/unit | vs strongest baseline | Round-trip |
|---|---|---:|---:|---|---|
| **ONTZ BAMZ `--codec bam --ref`** | `demo_tumor.bam` | **107,038,839** | **3.8144 b/base** | **-2.53% vs CRAM v3.1 L9** (109,816,467); 1.9395x vs BGZF | PASS (SAM SHA-256) |
| ONTZ BAMZ `--codec bam --ref` | `demo_normal.bam` | **47,425,190** | **3.9079 b/base** | **-1.29% vs CRAM v3.1 L9** (48,047,252) | PASS (SAM SHA-256) |
| ONTZ BAMZ `--codec bam --ref` | `demo.bam` | **38,859,980** | **4.3525 b/base** | **-27.67% vs CRAM v3.1 L9** (53,724,957) | PASS (SAM SHA-256) |
| ONTZ BAMZ no-ref | tumor / normal / demo | 114,758,168 / 51,427,738 / 39,407,476 | 4.0895 / 4.2378 / 4.4138 b/base | beats BGZF 1.75–1.81x; +4.5% / +7.0% / -26.7% vs CRAM L9 | PASS (SAM SHA-256) |
| **ONTZ SCM2** `--codec signal-scm2` | `signal_subset.ontr` | **56,055,846** (integrated) / 56,092,001 (CLI 64M) | **6.490 b/s** / 6.494 b/s | **-0.028% vs SCM1** (56,071,332), -6.31% vs VBZ; dec 217.3 MB/s 1T integrated, 183.6 MB/s streaming | PASS |
| ONTZ SCM2 | `plasmid_subset.ontr` | 116,799,932 | 6.395 b/s | — | PASS |
| **ONTZ native POD5** `--codec pod5` | `plasmid_556.pod5` | **514,970,977** | **6.298 b/s** | **-7.04% vs VBZ** (553,997,927) / -6.98% vs FLAC -8 (553,602,435) | PASS (byte-identical SHA-256) |
| ONTZ native POD5 | `chrom_acc_576.pod5` | **230,234,889** | **6.514 b/s** | **-5.94% vs VBZ** (244,780,185) / -5.08% vs FLAC -8 (242,558,776) | PASS (byte-identical SHA-256) |
| **ONTZ `--ref` FASTQ** (FQZR) | demo_tumor FASTQ (480,143,295 B) | **117,395,892** | **4.2408 b/base** (seq 0.3905) | 4.090x vs raw; seq 5.1x smaller than FQZ1 | PASS (SHA-256) |
| ONTZ `--ref` FASTQ | demo_normal / demo / gm24631 | 51,050,705 / 40,190,961 / 87,195,811 | 4.3108 / 5.3093 / 5.6706 b/base | 4.020x / 3.305x / 2.829x | PASS (SHA-256) |
| **ONTZ FQZ4 v2** (static rANS) | gm24631 single-block | **84,033,924** | **5.4650 b/base** | **-1.23% vs SPRING** (85,078,528); +2.55% vs FQZ4 v1; dec 99.0 MB/s (29x v1) | PASS |
| ONTZ FQZ4 v2 | zymo single-block | **173,646,091** | **4.373 b/base** | **-5.51% vs CoLoRd** (183,765,606); dec 93.3 MB/s | PASS |
| ONTZ FQZ4 v2 CLI 32M | gm24631 / zymo | 86,705,712 / 185,447,570 | 5.639 / 4.670 b/base | dec 102.1 / 92.2 MB/s; RSS 243 / 161 MB | PASS |
| Neural signal (R2, experiment) | `signal_subset.ontr` | **55,737,508** | **6.4532 b/s** | **-0.595% vs SCM1**, -6.84% vs VBZ; causal rate ~6.4 b/s | PASS |
| Neural signal (R2) | `plasmid_556.pod5` | 520,958,279 | 6.3713 b/s | +0.468% vs SCM1 (518,532,129) | PASS |
| **ONTZ native VCF** `--codec vcf` (VCF1) | `giab_hg001_happy.vcf.gz` (102,304,634 B BGZF; 1,160,380,574 raw; 5,856,769 records) | **28,733,704** | **39.248 bits/variant** | **-71.9% vs BGZF**, -68.2% vs bgzip -l 9, -68.8% vs gzip -9, -56.8% vs zstd -19, -55.3% vs zstd -22, -71.0% vs Parquet L3, -56.8% vs Parquet L19; 4T enc 520.3 / dec 580.2 MB/s | PASS (SHA-256) |
| **ONTZ Parquet table mode** (R5) | FASTQ gm24631 table | **84,034,202** (FQZ4) / 85,824,761 (PQT1) | 5.465 / 5.582 b/base | **-11.3% / -9.4% vs Parquet L19** (95,928,032 tuned); -22.6% vs tuned L3 | table equality + hash |
| ONTZ Parquet table mode (R5) | SAM demo_tumor table | **114,758,573** (BAMZ no-ref) / **107,039,243** (`--ref`) / 114,114,912 (PQT1) | 4.090 / 3.815 / 4.067 b/base | **-11.8% / -17.7% / -12.3% vs Parquet L19** (130,076,336); `--ref` -2.5% vs CRAM v3.1 L9 | table equality + hash |
| Joint run-level archive (R1, experiment) | plasmid_556 + basecalls | 515.79 MB projection (best separate 518,321,786) | — | **rejected**: 10% target 466,489,607 B; empirical cross-layer gain ≤ 2.53 MB (0.49%); basecalls do not align to signal | — |

### Wave 3 codec results (2026-12-27)

| Codec / mode | Corpus | Bytes | bits/unit | vs strongest baseline | Round-trip |
|---|---|---:|---:|---|---|
| **ONTZ native POD5 SCM3** `--codec pod5` | `plasmid_556.pod5` | **511,722,541** | **6.2583 b/s** | **-7.63% vs VBZ** (553,997,927), -7.56% vs FLAC -8 (553,602,435), -0.63% vs SEDG 8M (514,970,977); SCM3 ONTR FIFO 8M 511,419,166 B = 6.2546 b/s | PASS (byte-identical SHA-256) |
| ONTZ native POD5 SCM3 | `chrom_acc_576.pod5` | **230,175,242** (8M) / **229,329,414** (64M) | 6.5124 / 6.4885 b/s | -5.97% / -6.31% vs VBZ (244,780,185), -5.11% / -5.45% vs FLAC -8 (242,558,776) | PASS (byte-identical SHA-256) |
| **ONTZ SCM3** `--codec signal-scm3` | `signal_subset.ontr` | **56,092,001** (64M) / 56,307,718 (8M) | **6.4942** / 6.5192 b/s | -0.32% vs SEDG 8M (56,273,581), -6.25% vs VBZ; dec 185 / 166 MB/s 1T; <55 MB and >300 MB/s 1T targets not met | PASS (SHA-256) |
| **ONTZ FQZ5** `--codec fastq-cons` (alias `fqz5`) | `bact_16s_barcode05.fastq` | **304,824,907** | **4.757 b/base** | **-1.88% vs CoLoRd** (310,677,652), -12.60% vs SPRING (348,765,696), -24.04% vs zstd -19; enc/dec 3.9/4.0 MB/s | PASS (SHA-256) |
| ONTZ FQZ5 | `zymo_gut_200k.fastq.gz` | **168,120,059** | **4.234 b/base** | **-8.51% vs CoLoRd** (183,765,606), -18.97% vs SPRING (207,489,536), -21.73% vs zstd -19; enc/dec 4.7/5.4 MB/s | PASS (SHA-256) |
| **R3 learned FASTQ** (experiment, not integrated) | `gm24631_271.fastq.gz` | **77,826,106** | **5.0613 b/base** (qual 3.3470 b/q) | **-5.021% vs FQZ4** (81,940,062), -8.5% vs SPRING (85,078,528); below 78 MB target; 0.40/0.38 MB/s 1T | PASS (SHA-256) |
| **ONTZ BAMZ v1 rANS** `--codec bam --ref` | `demo_tumor.bam` | **109,754,801** | **3.9112 b/base** | +2.54% vs old range-coded 107,038,839; dec 222 MB/s 1T / 570 MB/s 4T, enc 51.4 / 149.8 MB/s; normal 48,523,856 (+2.32%), no-ref 52,358,745 (+1.81%) | PASS (SAM SHA-256) |
| **ONTZ BAMZ v2** `--codec bam2 --ref` | `demo_tumor.bam` | **96,243,396** | **3.4297 b/base** | **-12.67% vs CRAM v3.1** (110,211,169), -10.09% vs v1 range (107,038,839), 2.157x vs BGZF; QUAL 3.0575 b/q; ~1.4 MB/s 4T | PASS (SAM SHA-256) |
| ONTZ BAMZ v2 `--codec bam2 --ref` | `demo_normal.bam` / `demo.bam` | **43,297,186** / **35,435,672** | 3.5678 / 3.9687 b/base | **-10.18% / -34.30% vs CRAM v3.1** (48,205,626 / 53,936,768), -8.70% / -8.82% vs v1 range; QUAL 3.1941 / 3.4418 b/q | PASS (SAM SHA-256) |
| SCM2 v6 kernel (W3-P1) | `signal_subset.ontr` | 56,092,001 (64M) / 56,559,437 (8M) | 6.4942 / 6.5483 b/s | bitstream unchanged; dec 1T 209/203 MB/s 64M, 4T 384 MB/s 8M | PASS (SHA-256) |
| FQZ4 v2 seq speed (W3-P1) | gm24631 / zymo 32M | 86,705,711 / 185,447,162 | 5.639 / 4.670 b/base | dec 1T 110.6/109.6 MB/s gm, 133.8/132.8 MB/s zymo; >150 MB/s target not met | PASS (SHA-256) |

- **E1 conformance/red-team final**: 97 entries / 48 experiments / 15 corpora ALL PASS, 0
  failures, 100% SHA-256; red team 1059 ok / 305 clean_fail / 69 accepted_invalid / 0 traps;
  fuzzers 21,885 mutations 0 findings; bam2 rows added on `a3fb584c…` (97 entries total).
- **SCM3 targets**: `< 55 MB` / `6.35 b/s` on signal_subset not met (56.09 MB, 1.09 MB above);
  `> 300 MB/s` 1T decode not met (185 MB/s 64M, 166 MB/s 8M). MLX 256×256 MLP val 6.4183 b/s
  (too slow, rejected); MDN K=8 diverged; parametric/Kalman/per-read predictor refinements
  rejected (see EXPERIMENTS.md §11.1).
- **FQZ5 honest gap**: 15–35% below-CoLoRd target not reached on full corpora (16S -1.88%,
  zymo -8.51%); quality is the floor (~251 MB of the 305 MB 16S output, ~3.9 bits/qual).
- **BAMZ v2**: slow max-compression tier (~0.35–0.40 MB/s 1T, ~1.0–1.4 MB/s 4T); v1 rANS stays
  the fast path. Model embedded (565 KB, 111-feature 256×2 int8 MLP). Full tables in
  [BENCHMARKS.md](docs/BENCHMARKS.md) Wave 3 section and `docs/benchmarks/wave2_baselines.md`.

## Results

Final results from [docs/BENCHMARKS.md](docs/BENCHMARKS.md) and the experiment reports in
`docs/reports/`. Rows marked *experiment* / *not integrated* are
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
- **Codecs**: `STORE` (0), `SIGNAL` (1), `FASTQ` (2), `DELTA` (3), `POD5` (4), `BAM` (5), `VCF` (6), `BAM2` (7). Signal payload magics:
  `SEDG` (edge-aware Kalman, max < 24 MiB), `SCM1` (sigma-scaled Kalman + 1080-context range
  coder, max ≥ 24 MiB), `SLVL` (540-context rANS levels), `SFSH` (fast rANS/Rice, `signal-speed`),
  `SDW1` (dwell, auto default), `SFST` (Golomb-Rice), legacy `SKAL`. FASTQ payload magics: `FQZ1`
  (columnar rANS, < 16 MiB), `FQZ4` (cm: logistic-mixed adaptive range coder, ≥ 16 MiB for
  template-header inputs), `FQZ3` (hierarchical pruned order-7..10 + homopolymer quality,
  fallback/decode), `FQZ5` (`fastq-cons` consensus), `FQZR` (`--ref` reference-guided), legacy `FQZ2`.
  POD5 payload magics: `P5MD` (skeleton + blob table), `P5SG` (SCM3 signal blocks), `P5FB`
  (fallback blobs). BAM payload magic `BAMZ` (v1 rANS fast path, v2 learned quality model). VCF
  payload magics `VCF1`/`VCFR`. Parquet table mode `PQT1` (`ontzip table enc|dec`).
- **Checksums**: CRC32C (Castagnoli) + XXH64 per block; hardware CRC32C via `src/checksum_hw.c`
  (4-way PMULL/PCLMUL, 14.1 GB/s from Blood) used by streaming decode; pure-Blood 2× unrolled
  `xxh64_u2` (~24.5 GB/s vs `std.hash` ~13.6–14.4 GB/s).
- **Streaming**: bounded in-flight blocks (codec-aware; initial_inflight 1M/2M = 8, 4M/8M = 3;
  max_inflight 1M = 10, 2M = 8, 4M/8M = 3; raw-buffer pool + channel pipeline), stdin/stdout, no
  temp files; peak RSS ≤ 64.1 MB (61.1 MiB) on the measured configurations.

## Verification

Current root status (2026-12-27 04:51 UTC, Wave 3): `blood check` ok; `blood lint` exits 0 with
**0 findings**; `blood test` **180/180** pass; `blood build` ok; `selftest` **10/10**;
`build/ontzip` **3,287,779 B** (sha256 `a3fb584c…`; A1's final binary was `79dc1abd…`);
`make linux` builds a **3,661,264 B** static x86-64 ELF (sha256 `494792f8…`). `pod5-to-ontr
--stride 4` reproduces `corpora/signal_subset.ontr` byte-exactly (242 reads, 69,097,518
samples, 138,208,120 B). Bench harness: `tools/bench.sh verify` PASS (all Wave 1 + 31 Wave 2
reference baseline bytes match); `tools/bench.sh selftest` PASS (14 checks); `du -sh
~/ontzip` = 3.4 GB (≤ 4.8 GB cap).

```sh
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
blood check && blood lint && blood test && blood build -o build/ontzip
./build/ontzip selftest
./build/ontzip pod5-to-ontr corpora/chrom_acc_576.pod5 /tmp/subset.ontr --stride 4
cmp /tmp/subset.ontr corpora/signal_subset.ontr && echo byte-exact
tools/conformance.sh --all --wave2  # 97 entries / 48 experiments / 15 corpora, all PASS
tools/bench.sh verify && tools/bench.sh selftest
```

Conformance/red-team final (E1; `docs/conformance/`):
**97 entries across 48 experiments and 15 corpora, all PASS, 0 failures, 0 crashes/leaks, 100%
SHA-256 bit-exact** (run spans builds `03a1caf3…` 45 entries, `76d9c192…` 46 entries and `a3fb584c…` 6 bam2 rows; the
leaderboard header lists the shas and per-entry `build_sha256` attributes every row). Red team
(`run_redteam.py --group all`): **1059 ok, 305 clean_fail, 69 accepted_invalid, 0 trap, 0 crash,
0 timeout, 0 silent_corruption, 0 wrong_roundtrip** (signal 224/30/8 incl. `signal-scm2`; fastq
249/14/20 incl. `fastq-cons`; pod5 52/13/3; bam 97/32/2; vcf 104/2/4; ref 97/28/3; container
16/134/22; raw 147 ok; cli 6 ok / 25 clean_fail). Fuzzers: **21,885 mutations on the final
build, 0 serious findings** (`fuzz_pod5.py --quick` 1,221 file + 1,057 payload; `fuzz_bam.py
--quick` 2,075 file + 553 payload; `fuzz_ref.py --quick` 2,147 pair + 527 payload;
`fuzz_table.py --quick` 1,664; `fuzz_codec_payloads.py` pod5 2,853, bam 1,454, fastq-cons
1,454, signal-scm2 1,453, vcf 1,500). bam2 rows added on `a3fb584c…`. Earlier
Wave 1 red-team fixes remain verified (3 signal codecs, 4 FQZ4 (cm) trap classes, `--codec auto`
ONTR fallback; case suite 627 checks 0 traps; 36 accepted_invalid documented).

## Cross-compile (static Linux binary)

`make linux` runs `tools/build_linux.sh`: `blood build --target x86_64-unknown-linux-musl --emit
ir` + `zig cc -target x86_64-linux-musl -static`, compiling the vendored zstd 1.5.7 amalgamation
(`third_party/zstd/`) for the POD5 VBZ reader. Output: `build/ontzip-linux`, **3,661,264 B**
static x86-64 ELF, stripped, no `INTERP`/`NEEDED`, sha256
`494792f83b42d84d3a7c645f08ea9887f8dd496a3d4b06fb54038181544a034c` (BLOOD_CPU=x86-64-v3 default,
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
  codec.blood         codec registry + block dispatch (store/signal/fastq/bam/bam2/vcf/pod5/table/delta)
  codec_glue.blood    generated codec glue (make sync-codecs)
  checksum.blood      CRC32C (Castagnoli) + XXH64; CrcHw service
  checksum_hw.c       hardware CRC32C (4-way PMULL/PCLMUL, scalar fallback)
  signal/             ONT raw signal codecs: edge (SEDG), scm (SCM1), scm2 (SCM2), scm3 (SCM3),
                      levels (SLVL), speed (SFSH), dwell (SDW1), rice (SFST), kalman (SKAL),
                      rans, bitio, ontr
  fastq/              FASTQ codecs: FQZ1 (seq/qual/headers), FQZ4 v1/v2 (cm_*, cm_v2_*), FQZ3
                      (ovl_*), FQZ5 (cons_*), FQZR (ref_*), legacy FQZ2 (b_*)
  bam/                BAMZ v1 (bgzf, rans, ref, stream, codec, zstd) + v2 (BAMZ v2 learned model)
  vcf/                VCF1 native VCF codec (rans, codec, stream) + VCFR zstd fallback
  table/              PQT1 Parquet table columnar codec (ontzip table enc|dec)
  pod5/               POD5 reader + native POD5 container (P5MD/P5SG/P5FB, SCM3 signal)
  ffi/                thin C11 shims (POD5 Arrow IPC reader, libzstd for VBZ baseline, bamz2)
tests/                Blood tests: unit, property, model, fuzz, container, codec edge cases
tools/                corpus extraction, analysis, benchmark harness, conformance, build_linux.sh
experiments/<name>/   isolated prototype packages (own package.blood), never loaded by root
docs/                 SPEC.md, BENCHMARKS.md, ARCHITECTURE.md, EXPERIMENTS.md, USAGE.md,
                      CROSSCOMPILE.md, benchmarks/ (leaderboards, baselines), conformance/
                      (leaderboard, results), reports/ (experiment write-ups)
third_party/zstd/     vendored zstd 1.5.7 amalgamation (for static Linux builds)
```

## Documentation

- [docs/SPEC.md](docs/SPEC.md) — mission, corpus, baselines, container format, CLI, verification
  plan, final results and corrections.
- [docs/BENCHMARKS.md](docs/BENCHMARKS.md) — authoritative benchmark table and floor analysis
  (Wave 1/2/3 results; Wave 3 added 2026-12-27).
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — container format, codec interfaces, signal and
  FASTQ codec designs, pipeline, memory matrix, error handling, status.
- [docs/EXPERIMENTS.md](docs/EXPERIMENTS.md) — exhaustive hypothesis ledger with exact bytes,
  bits/sample, MB/s, rejected ideas, and report summaries.
- [docs/USAGE.md](docs/USAGE.md) — CLI reference, examples with Linux pipelines, troubleshooting.
- [docs/CROSSCOMPILE.md](docs/CROSSCOMPILE.md) — static `x86_64-unknown-linux-musl` recipe via
  `zig cc` and vendored zstd.
- [docs/benchmarks/](docs/benchmarks/) — full leaderboard, Wave 2/3 baselines, specialized
  baselines, verification results.
- [docs/conformance/](docs/conformance/) — conformance + red-team leaderboard and results.json.
- [docs/reports/](docs/reports/) — per-track experiment reports (outcome, numbers, rejected ideas).
