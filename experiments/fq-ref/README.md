# fq-ref — reference-guided FASTQ mode (`--ref <ref.fa>`)

## Hypothesis

For aligned ONT reads, storing a minimizer-anchored edit script against a reference
(plus reusing the existing FQZ1 header/quality coders and an order-k rANS fallback for
unmapped reads) should cut the sequence component to 0.1–0.4 bits/base and beat
reference-free FASTQ codecs on total size while staying lossless.

## Design (FQZR payload, codec ID stays CODEC_FASTQ=2)

- `src/fastq/ref_ref.blood`: FASTA loader (uppercase, N-safe, XXH64+contig-length hash),
  open-addressing minimizer index (K=15, W=16, canonical 2-bit k-mer, one slot per key),
  diagonal-bucket read mapper (1024 buckets, bounded probe), greedy edit-script builder
  (Rice(k=6) match runs, 2-bit substitution/insertion/deletion ops, wide 4..64 bp indel
  resync, bounded iterations).
- `src/fastq/ref_codec.blood`: FQZR payload: 68-byte header + ref name + zstd-9-compressed
  header section (flag bit0; raw fallback) + sequence section (flags, varint ref_id/ref_pos,
  edit bitstream, unmapped rANS/raw fallback) + quality section (FQZ1 quality coder).
  Per-read mapped threshold 1.9 bits/base; non-ACGT/lowercase reads go to raw fallback.
- `src/io.blood`: `--ref`/`--ref=` on `enc`, `dec`, `bench`; `enc --codec fastq|auto --ref`,
  `dec --ref` (missing ref → clean "reference required", wrong ref → "reference mismatch");
  `--ref` with non-FASTQ codec is a usage error (exit 2). Container format unchanged.
- `tests/fastq_ref_tests.blood`: 12 tests (synthetic mapped/reverse/clips/indels, unmapped
  and mixed fallback, multi-contig, mismatch/bad FASTA, lowercase/N reference, corrupted
  payloads, raw FASTQ fallback, zstd header corruption, auto edge cases, CLI/stream
  roundtrip + errors, container corruption, 2500 random payload mutations).

## Results (final build/ontzip, chr20.fna)

| Corpus | Raw B | Bases | Mapped | Container B | Ratio | bits/base | Seq bits/base | Enc 4T MB/s | Dec 4T MB/s | RSS MB |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| demo_tumor | 480,143,295 | 221,451,311 | 13,410/13,525 | 117,395,892 | 4.090x | 4.2408 | 0.3905 | 119.0 | 1311.2 | 2699.3 |
| demo_normal | 205,247,791 | 94,737,381 | 7,099/7,154 | 51,050,705 | 4.020x | 4.3108 | 0.3665 | 124.2 | 1294.0 | 1336.3 |
| demo (chr6/20/M) | 132,838,968 | 60,558,067 | 1,789/3,781 | 40,190,961 | 3.305x | 5.3093 | — | 124.1 | 1374.0 | 900.4 |
| gm24631 | 246,637,171 | 123,012,560 | 313/3,886 | 87,195,811 | 2.829x | 5.6706 | — | 86.9 | 1172.2 | 1426.6 |

Section breakdown (demo_tumor): hdr 10,756,606 B (0.3886 b/b), seq 10,810,264 B
(0.3905 b/b; edit 9,931,891 B = 0.3588 b/b, unmapped 797,649 B = 0.0288 b/b),
qual 95,821,165 B (3.4616 b/b). demo_normal: hdr 4,680,846 B (0.3953 b/b),
seq 4,340,690 B (0.3665 b/b), qual 42,025,696 B (3.5488 b/b).

Sequence component is 0.37–0.39 bits/base (target 0.1–0.4) and ~5.1x smaller than
FQZ1 8M's sequence component on demo_normal (22,262,068 → 4,340,690 B).

## Baselines on the exact same FASTQ files

| Codec | demo_normal B | bits/base | demo_tumor B | bits/base | Notes |
|---|---:|---:|---:|---:|---|
| FQZ1 8M | 80,173,964 | 6.770 | 184,644,291 | 6.670 | reference-free |
| FQZ3 64M fallback | 76,503,301 | 6.460 | 166,750,426 | 6.024 | non-template headers |
| zstd --ultra -22 -T1 | 58,193,346 | 4.914 | 130,571,750 | 4.717 | 195s / 383s |
| gzip -9 | 89,243,111 | 7.535 | 206,484,821 | 7.460 | 30s / 140s |
| SPRING exact | crash rc=139 | — | crash rc=139 | — | segfault on 6 KB headers |
| CoLoRd exact | crash rc=139 | — | crash rc=139 | — | segfault on long headers |
| SPRING short headers | 48,296,448 | 4.078 | 106,259,968 | 3.838 | header-shortened variant |
| CoLoRd short headers | 55,057,120 | 4.649 | 126,317,315 | 4.563 | header-shortened variant |
| **FQZR (this work)** | **51,050,705** | **4.311** | **117,395,892** | **4.241** | exact files |
| FQZR short headers | 46,508,376 | 3.927 | 106,899,216 | 3.861 | same header-shortened variant |

FQZ4 reference-free is N/A on BAM-extracted FASTQ because headers are non-template
(FQZ4 falls back to FQZ3). SPRING/CoLoRd crash on the exact files due to long
MM/ML/MD header tags; on the header-shortened variant FQZR is 3.7% smaller than
SPRING on demo_normal and 0.6% larger on demo_tumor.

## Rejected / failed attempts

- Naive LZ77 header compressor: 37.19 MB → 26.49 MB (1.40x), rejected for zstd -9
  (10.60 MB, 3.51x, 0.47 s).
- map_read anchor-only exact extension: mapped 4,415/13,525, 157.9 MB — rejected
  (extension stops at first error on noisy long reads).
- map_read diagonal tolerance 512: mapped 13,039/13,525, 118.0 MB — rejected.
- map_read anchor-derived min/max coordinates: mapped 13,326/13,525, 118.5 MB — rejected.
- FQZ4 reference-free baseline: N/A (non-template headers).
- SPRING/CoLoRd on exact files: segfault rc=139; measured on header-shortened variant.

## Bugs found and fixed during verification

- Unbounded open-addressing probe loop in map_read's 1024-slot bucket table caused the
  >60 s hang once a reference slice gained >1024 distinct (diagonal,strand) buckets.
- build_ops emitted a trailing zero-match op when the last edit consumed the final read
  base, shifting the shared bitstream by 1 bit and breaking later reads.
- Lowercase ACGT in reads was normalized to uppercase by the unmapped rANS path, causing
  ChecksumMismatch; now routed to the raw fallback.
- `looks_like_fastq` rejected no-final-newline and zero-length-seq records; fixed, and
  empty input with `--codec auto --ref` is treated as FASTQ.

## Reproduce

```bash
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
blood check && blood lint && blood test && blood build -o build/ontzip && ./build/ontzip selftest
./build/ontzip bench --codec fastq --ref corpora/wave2/chr20.fna --threads 4 /tmp/demo_tumor.fastq
experiments/fq-ref/tools/run_fuzz.sh
```

Results files: `results.json`, `results/bench_*.txt`, `results/fuzz_ref.json`.
