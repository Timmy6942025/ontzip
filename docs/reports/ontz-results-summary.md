# ONTZ — lossless ONT compression results (2026-12-26)

ONTZ is a lossless ONT genomic compression engine written in Blood v0.0.23, built at
`~/ontzip` (commit `af43b30`). All numbers below were measured on the same
machine (Apple M4 Pro, 12 cores, 24 GB RAM, macOS arm64) on the exact same input files,
with byte-exact SHA-256 round-trip verification for every tool.

## Test corpora

| Corpus | File | Size | Contents |
|---|---|---:|---|
| Signal | `corpora/signal_subset.ontr` | 138,208,120 B (138,195,036 raw int16 bytes) | 242 reads, 69,097,518 samples; every 4th read of `corpora/chrom_acc_576.pod5` (966 reads, 282,753,070 samples, 245,311,232 B POD5) |
| FASTQ | `corpora/gm24631_271.fastq.gz` | 111,565,984 B gzip (246,637,171 raw bytes) | 3,886 reads, 123,012,560 bases, ~0.04× human coverage |

SHA-256: signal ONTR `b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d`;
FASTQ raw `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74`.

## Signal — raw int16 samples (69,097,518 samples)

| Tool (version, exact command) | Compressed B | bits/sample | Ratio | vs ONTZ best | Enc MB/s | Dec MB/s | Peak RSS |
|---|---:|---:|---:|---:|---:|---:|---:|
| **ONTZ SCM1 single-block** | **56,071,332** | **6.4918** | **2.465×** | — | 65.3 | 60.9 | 418.7 MB |
| ONTZ SEDG 8 MiB (`--codec signal` default) | 56,273,581 | 6.5152 | 2.456× | +0.36% | 86.9 | 93.8 | 35.7 MiB |
| ONTZ SDW1 dwell (`--codec auto` default) | 56,818,260 | 6.5783 | 2.432× | +1.33% | 183.1 | 514.1 | 28.1 MiB |
| ONTZ SFSH rANS (`--codec signal-speed`) | 57,364,988 | 6.6420 | 2.409× | +2.31% | 215.7 | 679.5 (1T) / 3,024.9 (8T) | 17.1 MiB |
| ONTZ SFST rice (`--codec signal-rice`) | 58,399,679 | 6.7614 | 2.366× | +4.15% | 144.6 | 271.7 | 28.0 MiB |
| **FLAC 1.5.0 `-8`** (raw int16, lossless) | **59,259,707** | **6.8610** | **2.332×** | +5.69% | 31.4 | 185.4 | 2.7 MiB |
| **POD5 VBZ** (sum of `pod5.vbz_compress_signal` per read) | **59,830,803** | **6.9271** | **2.310×** | +6.70% | 1,023 (harness) | 1,120 (harness) | 511 MiB (Python) |
| zstd 1.6.0 `--ultra -22 -T1` (raw int16) | 71,042,005 | 8.2251 | 1.945× | +26.70% | 0.2 | 445.7 | 840.6 MiB |
| zstd 1.6.0 `-19 -T1` (raw int16) | 72,118,275 | 8.3497 | 1.916× | +28.62% | 1.2 | 693.5 | 224.3 MiB |
| BGZF 1.25 `bgzip -l 9` | 84,730,503 | 9.8100 | 1.631× | +51.11% | 7.3 | 247.3 | 7.6 MiB |
| gzip 487.40.2 `-9` | 85,876,641 | 9.9427 | 1.609× | +53.16% | 6.6 | 234.4 | 1.4 MiB |

**ONTZ SCM1 beats:**
- **POD5 VBZ by 6.28%** (3,759,471 B smaller; 6.4918 vs 6.9271 bits/sample)
- **FLAC 1.5.0 -8 by 5.38%** (3,188,375 B smaller; FLAC is the strongest specialized lossless signal baseline)
- zstd --ultra -22 on raw int16 by 21.07%; zstd -19 by 22.25%; BGZF -l 9 by 33.82%; gzip -9 by 34.71%

**ONTZ SEDG 8 MiB (default `--codec signal`) beats:** VBZ by 5.95%, FLAC -8 by 5.04%,
zstd -22 by 20.79%, zstd -19 by 21.97%, BGZF by 33.59%, gzip -9 by 34.47%.

**ONTZ SFSH rANS (`signal-speed`) beats:** VBZ by 4.12%, FLAC -8 by 3.20%, zstd -22 by 19.25%,
zstd -19 by 20.46%, BGZF by 32.30%, gzip -9 by 33.20% — at 658 MB/s single-thread decode and
2.64 GB/s 8-thread pipe decode at 51–61 MB RSS.

Full POD5 file (282,753,070 samples): POD5 245,311,232 B; VBZ sum 244,780,185 B
(0.8657 B/sample = 6.926 bits/sample).

## FASTQ — reads (123,012,560 bases)

| Tool (version, exact command) | Compressed B | bits/base | Ratio | vs ONTZ best | Enc MB/s | Dec MB/s | Peak RSS |
|---|---:|---:|---:|---:|---:|---:|---:|
| **ONTZ FQZ4 (cm) single-block** | **81,940,062** | **5.3289** | **3.010×** | — | 3.5 | 3.4 | 1.44 GB |
| ONTZ FQZ4 64 MiB blocks (4 blocks) | 82,311,743 | 5.3531 | 2.996× | +0.45% | 3.31 | 2.86 | — |
| ONTZ FQZ4 32 MiB blocks (8 blocks) | 82,764,716 | 5.3825 | 2.980× | +1.01% | 2.6 | 2.1 | 730 MB |
| ONTZ FQZ4 16 MiB blocks | 83,059,897 | 5.4017 | 2.969× | +1.37% | 3.1 | 2.7 | 659 MB |
| ONTZ FQZ3 (ovl) single-block | 84,083,787 | 5.4683 | 2.933× | +2.62% | 50.2 | 55.1 | 1.29 GB |
| **SPRING arm64 `-c -l -g`** (lossless long-read) | **85,078,528** | **5.5330** | **2.899×** | +3.83% | 3.3 | 4.2 | 591 MiB |
| ONTZ fq-compete | 85,225,679 | 5.5426 | 2.894× | +4.01% | 105.5 | 207.0 | 1.17 GB |
| ONTZ fq-columnar | 86,179,820 | 5.6046 | 2.862× | +5.17% | 156.6 | 358.7 | 800 MB |
| **ONTZ FQZ1 8 MiB (`--codec fastq` default)** | **87,700,166** | **5.7035** | **2.812×** | +7.03% | 157.4 | 424.1 (1T) / 785.4 (4T) | 26.5 MiB |
| **CoLoRd 1.2.1 `-q org -p memory`** (lossless) | **90,024,198** | **5.8546** | **2.740×** | +9.87% | 0.6 | 3.1 | 347.6 MiB |
| zstd 1.6.0 `--ultra -22 -T1` | 96,890,094 | 6.3012 | 2.546× | +18.25% | 0.9 | 679.5 | 944.8 MiB |
| zstd 1.6.0 `-19 -T1` | 98,851,859 | 6.4287 | 2.495× | +20.64% | 0.9 | 420.7 | 220.3 MiB |
| BGZF 1.25 `bgzip -l 9` | 101,482,702 | 6.5998 | 2.430× | +23.85% | 11.8 | 462.4 | 8.4 MiB |
| gzip 487.40.2 `-9` | 111,431,629 | 7.2468 | 2.213× | +36.00% | 4.0 | 286.0 | 1.4 MiB |
| gzip original `.fastq.gz` | 111,565,984 | 7.2556 | 2.211× | +36.16% | — | — | — |

**ONTZ FQZ4 (best compression) beats:**
- **SPRING by 3.69%** (3,138,466 B smaller; SPRING is the strongest specialized FASTQ baseline)
- **CoLoRd by 8.98%** (8,084,136 B smaller)
- **BGZF -l 9 by 19.26%**, **zstd --ultra -22 by 15.43%**, **zstd -19 by 17.11%**, **gzip -9 by 26.47%**

**ONTZ FQZ3 (ovl) beats:** SPRING by 1.17%, CoLoRd by 6.60%, BGZF by 17.14%, zstd -22 by 13.22%,
zstd -19 by 14.94%, gzip -9 by 24.54% — at 50/55 MB/s.

**ONTZ FQZ1 (default 8 MiB streaming) beats:** CoLoRd by 2.58%, BGZF by 13.58%, zstd -22 by
9.48%, zstd -19 by 11.28%, gzip -9 by 21.30% — at 424 MB/s single-thread decode, 785 MB/s
4-thread, 26.5 MB RSS. It is 3.08% larger than SPRING (85,078,528 B), but ~100× faster and
~22× less RAM than SPRING.

## Container, streaming, and speed

- ONTZ v1 container: seekable blocks, CRC32C + XXH64 per block, index, footer; streaming
  round-trips verified byte-exact on both corpora.
- Signal streaming RSS on final build: default 8 MiB 4T enc 62.9 MB / dec 67.0 MB (63.9 MiB);
  auto 8 MiB 4T 52.0 / 60.1 MB; signal-speed 2 MiB 8T 59.3 / 62.5 MB.
- FASTQ default 8 MiB 4T: enc 58.4 MB / dec 59.0 MB (56.3 MiB).
- Signal-speed 8T 2 MiB decode: 2.92 GB/s devnull at 52.6–61.1 MB RSS, 2.64 GB/s pipe at
  51.1–60.9 MB; 1T 658 MB/s pipe.
- Hardware CRC32C (PMULL/PCLMUL) 14.1 GB/s; pure-Blood XXH64 2× unroll ~24.5 GB/s.

## Verification

- `blood check` ok, `blood lint` 0 findings, `blood test` **129/129**, `selftest` 9/9.
- Conformance runner: **30/30 codec entries PASS** byte-exact SHA-256 corpus round-trip and
  all edge cases (9/9 signal, 12/12 FASTQ); signal rank 1 `integrated-signal` 56,071,340 B;
  FASTQ rank 1 `fq-cm` 81,940,054 B, rank 2 `integrated-fastq` 81,940,062 B.
- Red team: all traps fixed (3 signal codecs + 4 FQZ4 + auto-mode fallback); final build
  FQZ4 payload fuzz 1,245/1,245 clean, attack_fastq 555/555 clean, container fuzz 500/500
  clean, case suite 627 checks 0 traps / 0 wrong round-trip.
- `make linux`: 1,692,240 B static x86-64-musl ELF, sha256
  `f71b453ca4b67ce3ec136de573d8f4ad124f827cf93963fc34c6dec8f4ff6731` (vendored zstd 1.5.7,
  zig 0.17.1). Runtime on x86-64 Linux is unverified locally (no qemu/Docker).

## Honest caveats

- Signal <45 MB / <5.2 bits/sample was **not** reachable losslessly: free-side-info noise floor
  5.1693 bits/sample = 44.65 MB; paying sigma side info 5.4547 bits/sample = 47.11 MB; best
  causal codec 6.4918 bits/sample.
- FASTQ <80 MB was **not** reached: best 81.94 MB; measured causal floor ~82.0 MB; read
  overlap is dead at 0.04× coverage.
- FQZ4 is a max-compression mode (3–4 MB/s, 1.3–1.4 GB RSS); the default 8 MiB path (FQZ1)
  stays fast and under 64 MB.
- BAM/CRAM: N/A — no BAM corpus and no BAM support.
- Corpora are small subsets (242 signal reads, 3,886 FASTQ reads); results on full datasets
  may differ.

## Reproduce

```sh
cd ~/ontzip
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
blood check && blood lint && blood test && blood build -o build/ontzip && ./build/ontzip selftest
# signal
./build/ontzip enc --codec signal --block-size 8M --threads 4 corpora/signal_subset.ontr /tmp/sig.ontz
./build/ontzip dec --threads 4 /tmp/sig.ontz - | shasum -a 256   # b647f6ca…
./build/ontzip bench --codec signal --block-size 64M --threads 4 corpora/signal_subset.ontr
# fastq
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip enc --codec fastq --threads 4 - /tmp/fq.ontz
./build/ontzip dec --threads 4 /tmp/fq.ontz - | shasum -a 256   # 417e1b94…
# baselines + leaderboard
tools/bench.sh baselines --verify
tools/bench.sh leaderboard
tools/conformance.sh --all
make linux
```
