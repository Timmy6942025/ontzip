# Track A2: reference-guided FASTQ mode (`--ref <ref.fa>`)

## Outcome

Shipped optional reference-guided FASTQ mode (FQZR payload, codec ID stays `CODEC_FASTQ=2`) in `~/ontzip` (working tree, no commits). Final gates on the shared tree: `blood check` ok, `blood test` **170/170**, `blood build -o build/ontzip` ok, `./build/ontzip selftest` **9/9**, `blood test tests/fastq_ref_tests.blood` **12/12**. `blood lint` has **0 findings in files touched by this track**; 12 pre-existing findings remain in `src/signal/scm2.blood` (other thread).

### What shipped

- **`src/fastq/ref_ref.blood`** (new): FASTA loader (`parse_fasta`/`load_fasta`, uppercases, strips whitespace, rejects empty/no-header/bad FASTA, hash = XXH64(seq) mixed with contig lengths), open-addressing minimizer index (K=15, W=16, canonical 2-bit k-mer, one slot per key, 2x load factor), diagonal-bucket read mapper (1024 buckets, bounded probe, ±64 tolerance, forward/reverse extension), greedy edit-script builder (Rice(k=6) match runs, 2-bit sub/ins/del ops, 4..64 bp wide indel resync, bounded iterations, rejects random indels).
- **`src/fastq/ref_codec.blood`** (new): FQZR payload: 68-byte header + ref name + zstd-9-compressed header section (flag bit0 in payload byte 5; raw fallback) + sequence section (flags, varint ref_id/ref_pos, edit bitstream, unmapped order-k rANS/raw fallback) + quality section (FQZ1 quality coder). Per-read mapped threshold 1.9 bits/base; non-ACGT/lowercase reads go to raw fallback; malformed FASTQ falls back to FQZ1. Decoder validates magic/version/flags/lengths/ref hash+total_len+n_contigs, varints, bounds, bitstream trailing, counts, and zstd header length.
- **`src/io.blood`** (additive): `--ref`/`--ref=` on `enc`, `dec`, `bench`; `enc --codec fastq|auto --ref <ref.fa>` (also `--codec auto` on FASTQ), `dec --ref <ref.fa>`, `bench --codec fastq --ref <ref.fa> <file>`; missing ref → clean exit 1 `reference required`; wrong ref → clean exit 1 `reference mismatch`; `--ref` with non-FASTQ/non-fastq codec → usage error exit 2. `looks_like_fastq` now accepts no-final-newline and zero-length-seq records; `--codec auto --ref` on empty input treats it as FASTQ. Container format unchanged.
- **`src/fastq/codec.blood`** (tiny): `decode_into` fails cleanly with `reference required` on FQZR magic when no ref is supplied.
- **`tests/fastq_ref_tests.blood`** (new, 12 tests): synthetic mapped/reverse/clips/indels, unmapped+mixed+N/lowercase fallback, multi-contig, mismatch/bad FASTA, lowercase/N reference, corrupted payloads, raw FASTQ fallback, zstd header roundtrip+corruption, auto edge cases, CLI/stream roundtrip+errors, container corruption, 2500 random payload mutations.
- **`tests/container_tests.blood`** (minimal): added `ontzip.bam.zstd.ZstdC` to `parallel_decode_status` needs and one `provide` block because `decode_container_parallel` now carries the capability.
- **`experiments/fq-ref/`** (new): `package.blood`, `src/main.blood`, `README.md` (experiment record incl. rejected attempts), `results.json`, `results/bench_*.txt`, `results/fuzz_ref.json`, `tools/bench_ref.sh`, `tools/run_fuzz.sh`.

### Reference-guided results (final `build/ontzip`, `corpora/wave2/chr20.fna`)

| Corpus | Raw B | Bases | Mapped | Container B | Ratio | bits/base | Seq bits/base | Enc 4T MB/s | Dec 4T MB/s | RSS MB |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| demo_tumor | 480,143,295 | 221,451,311 | 13,410/13,525 | 117,395,892 | 4.090x | 4.2408 | 0.3905 | 119.0 | 1311.2 | 2699.3 |
| demo_normal | 205,247,791 | 94,737,381 | 7,099/7,154 | 51,050,705 | 4.020x | 4.3108 | 0.3665 | 124.2 | 1294.0 | 1336.3 |
| demo (chr6/20/M) | 132,838,968 | 60,558,067 | 1,789/3,781 | 40,190,961 | 3.305x | 5.3093 | — | 124.1 | 1374.0 | 900.4 |
| gm24631 | 246,637,171 | 123,012,560 | 313/3,886 | 87,195,811 | 2.829x | 5.6706 | — | 86.9 | 1172.2 | 1426.6 |

Section breakdown (demo_tumor): hdr 10,756,606 B (0.3886 b/b), seq 10,810,264 B (0.3905 b/b; edit 9,931,891 B = 0.3588 b/b, unmapped 797,649 B = 0.0288 b/b), qual 95,821,165 B (3.4616 b/b). demo_normal: hdr 4,680,846 B (0.3953 b/b), seq 4,340,690 B (0.3665 b/b), qual 42,025,696 B (3.5488 b/b).

Sequence component is **0.37–0.39 bits/base** (target 0.1–0.4) and ~5.1x smaller than FQZ1 8M's sequence component on demo_normal (22,262,068 → 4,340,690 B). SHA-256 round-trip verified: demo_tumor `516dd4e999c88e63d1cd92e13d7738f7dd6e257df73aa7bec0b50bf290d48977`, demo_normal `032991fdfacb317a3c8d71d1dc14cbcf33e5f450c319327047dc3ad01d957443`.

### Baselines on the exact same extracted FASTQ files

| Codec | demo_normal B | bits/base | demo_tumor B | bits/base | Notes |
|---|---:|---:|---:|---:|---|
| FQZ1 8M | 80,173,964 | 6.770 | 184,644,291 | 6.670 | reference-free |
| FQZ3 64M fallback | 76,503,301 | 6.460 | 166,750,426 | 6.024 | non-template headers |
| zstd --ultra -22 -T1 | 58,193,346 | 4.914 | 130,571,750 | 4.717 | 195.4 s / 382.9 s; RSS 1.0/1.36 GB; SHA OK |
| gzip -9 | 89,243,111 | 7.535 | 206,484,821 | 7.460 | 30.3 s / 140.5 s; RSS 1.5 MB; SHA OK |
| SPRING exact | crash rc=139 | — | crash rc=139 | — | segfault on 6,078-byte BAM header tags |
| CoLoRd exact | crash rc=139 | — | crash rc=139 | — | segfault on long headers |
| SPRING short headers | 48,296,448 | 4.078 | 106,259,968 | 3.838 | header-shortened variant (189.8/443.5 MB raw) |
| CoLoRd short headers | 55,057,120 | 4.649 | 126,317,315 | 4.563 | header-shortened variant |
| **FQZR (this work)** | **51,050,705** | **4.311** | **117,395,892** | **4.241** | exact files |
| FQZR short headers | 46,508,376 | 3.927 | 106,899,216 | 3.861 | same header-shortened variant |

FQZ4 reference-free is N/A on BAM-extracted FASTQ because headers are non-template (FQZ4 falls back to FQZ3); FQZ1 8M and FQZ3 64M fallback are reported instead. SPRING/CoLoRd crash on the exact files due to long MM/ML/MD header tags; on the header-shortened variant FQZR is 3.7% smaller than SPRING on demo_normal and 0.6% larger on demo_tumor.

### Bugs found and fixed during verification

1. **Hang (>60 s)**: unbounded open-addressing probe loop in `map_read`'s 1024-slot diagonal-bucket table; a read with >1024 distinct (diagonal,strand) buckets spun forever (the 7.38 MB chr20 cliff was where the slice gained enough repeat hits to exceed 1024 buckets). Bounded probe loop; also bounded `build_ops` iterations and rejected random indels.
2. **demo_tumor decode failure**: `build_ops` emitted a trailing zero-match op when the last edit consumed the final read base, shifting the shared bitstream by 1 bit and breaking later reads (`fastq ref trailing`/`fastq ref ins`). Fixed; read2296.fq and full demo_tumor round-trip OK.
3. **Lowercase ACGT**: unmapped rANS path normalized lowercase to uppercase, causing `ChecksumMismatch`; now strict uppercase ACGT check routes lowercase to raw fallback.
4. **Auto edge cases**: `looks_like_fastq` rejected no-final-newline and zero-length-seq records; fixed, and empty input with `--codec auto --ref` is treated as FASTQ.

### Fuzz / red-team

`python3 experiments/redteam/tools/fuzz_ref.py --bin build/ontzip --out /tmp/fuzz_ref_full.json`: 2147 pair mutations + 527 payload mutations, counts `{accepted_same: 1937, clean_fail: 802}`, **0 traps, 0 crashes, 0 timeouts, 0 silent corruption, 0 accepted_invalid**. In-repo test `ref payload random fuzz no traps` adds 2500 random payload mutations/truncations.

### Conformance (E1)

E1's run on the 00:07 build passed 16/16 edge cases and `ref_normal` (62,253,211 B), `ref_demo` (48,842,967 B), `ref_gm` (87,195,811 B); `ref` (demo_tumor) failed on the trailing-op bug now fixed. E1 was pinged at 00:34 with the final build and asked to re-run the full ref conformance + redteam group + fuzzer; reply was still pending at report time. Our own final-build checks: CLI roundtrip SHA-256 OK, missing/wrong ref exit 1 with exact messages, `--ref` with non-fastq codec exit 2, `fuzz_ref.py` 0 traps.

### Commands

```bash
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
cd ~/ontzip
blood check && blood lint && blood test && blood build -o build/ontzip && ./build/ontzip selftest
blood test tests/fastq_ref_tests.blood
./build/ontzip bench --codec fastq --ref corpora/wave2/chr20.fna --threads 4 /tmp/demo_tumor.fastq
./build/ontzip enc --codec fastq --ref corpora/wave2/chr20.fna --threads 4 /tmp/demo_tumor.fastq /tmp/final_tumor.ontz
./build/ontzip dec --ref corpora/wave2/chr20.fna --threads 4 /tmp/final_tumor.ontz /tmp/final_tumor.out
python3 experiments/redteam/tools/fuzz_ref.py --bin build/ontzip --out /tmp/fuzz_ref_full.json
```

## PR

None. No commits made (working tree changes only, per crew rules). Files left in the working tree: `src/fastq/ref_ref.blood`, `src/fastq/ref_codec.blood`, `tests/fastq_ref_tests.blood`, `experiments/fq-ref/`; shared edits in `src/io.blood`, `src/fastq/codec.blood`, `tests/container_tests.blood`.

## Needs

- E1's final-build conformance/red-team rerun (requested; earlier run passed 16/16 edges and 3/4 ref corpora, with the 4th fixed since).
- Root `blood lint` still reports 12 pre-existing findings in `src/signal/scm2.blood` (not this track); our files are lint-clean.
- No commits/PR requested for this track; maintainer to commit when ready.

## Cost

$0.00 (no-charge route), 55,402,645 tokens, 285 turns. No external spend; baselines used local binaries (`~/.local/ontzip-tools/bin/spring-arm64`, `colord-arm64`) and system zstd/gzip.

## Lesson

- A single unbounded probe loop in a fixed-size bucket table can look like a content-specific hang; always bound open-addressing probes and greedy alignment loops.
- Shared bitstreams across reads amplify a one-bit encoder/decoder mismatch into a later-read failure; per-read trailing-op invariants must be exact.
- BAM-extracted FASTQ headers (MM/ML/MD tags, 6 KB+) break SPRING and CoLoRd with segfaults; zstd-9 header compression inside FQZR cut demo_tumor headers from 37.45 MB to 10.76 MB and made FQZR smaller than zstd -22 on both exact corpora.
- Strict uppercase ACGT checks are required before rANS paths; lowercase must go to raw fallback to stay lossless.
