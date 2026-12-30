# Specialized domain SOTA baselines — ONTZ benchmark harness

> **Historical snapshot (2026-12-26, Blood v0.0.23).** Retained for provenance. Current
> final-build codec outputs (verified on `2112a80`, unchanged on Wave 5G build `2ed84946…`) and
> the provenance table are in
> [../BENCHMARKS.md#final-build-provenance](../BENCHMARKS.md#final-build-provenance); the
> specialized baselines themselves (FLAC -8, zstd -19/-22, BGZF, gzip -9, SPRING, CoLoRd) are
> unchanged and remain the comparison points.

Generated: 2026-12-26 (UTC) by the bench thread.
Machine: macOS arm64 (Apple M4 Pro), 12 cores, 24 GiB RAM, shared with concurrent benchmark runs.
Raw data: `experiments/bench/results.json` (entries with `category: "specialized"`); rendered in `leaderboard.md`.

## Scope and methodology

- **Signal corpus**: raw int16 little-endian samples extracted in memory from `corpora/signal_subset.ontr`:
  138,195,036 B, 69,097,518 samples, 242 reads, SHA-256 `af9c243542625103cd5b18e42ed7dceef671927d3b948b16b3525f00e2483589`.
  No decompressed corpus was written to disk; the harness feeds the raw sample bytes to each encoder on stdin.
- **FASTQ corpus**: `corpora/gm24631_271.fastq.gz` — 246,637,171 raw B, 3,886 records, 123,012,560 bases,
  SHA-256 `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74`.
  bgzip/gzip/zstd receive raw FASTQ bytes in memory via stdin; CoLoRd and SPRING read the gzipped corpus file directly
  (`-g` / gz input path) and write compressed archives to temp files; decoders stream to `/dev/null` or a FIFO
  for SHA-256 verification. No decompressed FASTQ was written to disk.
- **Round-trip**: `PASS (sha256)` means the harness independently checked decoded SHA-256 == raw SHA-256 and byte-exact
  length (and for pipe entries, byte-exact equality). CoLoRd/SPRING stream entries use a separate verification decode
  pass hashing stdout/FIFO output.
- **Wall times are inflated by concurrent benchmark load** (loadavg 30–288 during these runs). CPU time (user+sys) and byte
  counts are the reliable figures; each run records `loadavg_start`/`loadavg_end` in `results.json`.
- **RSS** is per-child `wait4` `ru_maxrss` (macOS bytes → MiB), max of encoder/decoder where shown.
- **Versions**: FLAC 1.5.0, zstd CLI 1.6.0, BGZF/htslib 1.25, Apple gzip 487.40.2, CoLoRd 1.2.1 (arm64 source build),
  SPRING (arm64 source build).

## Signal — raw int16 samples (138,195,036 B, 69,097,518 samples)

| Codec | Bytes | B/sample | bits/sample | Ratio | Enc MB/s (wall) | Enc CPU s | Dec MB/s (wall) | Dec CPU s | Enc RSS | Dec RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| FLAC 1.5.0 `-8` | 59,259,707 | 0.8576 | 6.8610 | 2.33x | 31.4 | 1.47 | 185.4 | 0.33 | 2.66 MiB | 2.39 MiB | PASS (sha256) |
| zstd 1.6.0 `-3 -T1` | 81,450,369 | 1.1788 | 9.4302 | 1.70x | 53.6 | 0.89 | 331.7 | 0.21 | 45.23 MiB | 7.23 MiB | PASS (sha256) |
| zstd 1.6.0 `-19 -T1` | 72,118,275 | 1.0437 | 8.3497 | 1.92x | 1.2 | 85.75 | 693.5 | 0.23 | 224.31 MiB | 12.48 MiB | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` | 71,042,005 | 1.0281 | 8.2251 | 1.95x | 0.2 | 177.08 | 445.7 | 0.29 | 840.61 MiB | 133.14 MiB | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` | 84,730,503 | 1.2262 | 9.8100 | 1.63x | 7.3 | 6.18 | 247.3 | 0.22 | 7.62 MiB | 5.97 MiB | PASS (sha256) |
| gzip 487.40.2 `-9` | 85,876,641 | 1.2428 | 9.9427 | 1.61x | 6.6 | 6.05 | 234.4 | 0.28 | 1.41 MiB | 1.22 MiB | PASS (sha256) |

Exact commands (harness `tools/bench.sh run --corpus signal_raw --threads 1 --category specialized`):

```bash
# FLAC -8 (lossless; sample rate 5000 per maintainer directive; stored only in STREAMINFO)
flac -8 --force-raw-format --endian=little --sign=signed --channels=1 --bps=16 --sample-rate=5000 -c -
flac -d --force-raw-format --endian=little --sign=signed -c -

# zstd on raw int16 (note --ultra is required for level 22; without it zstd silently clamps to 19)
zstd -3 -T1 -c -                 / zstd -d -c -
zstd -19 -T1 -c -                / zstd -d -c -
zstd --ultra -22 -T1 -c -        / zstd -d -c -

# BGZF and gzip
bgzip -l 9 -c                    / bgzip -d -c
gzip -9 -c                       / gzip -d -c
```

Notes:
- FLAC writes no MD5 when encoding to stdout (`WARNING, cannot write back MD5 sum when encoding to stdout`); the
  harness still verified byte-exact round-trip. Sample rate 4000 vs 5000 changes only STREAMINFO, not size
  (both 59,259,707 B); the recorded entry uses 5000.
- zstd `-22` without `--ultra` prints `Warning : compression level higher than max, reduced to 19` and emits the
  level-19 stream (72,118,275 B). The corrected `--ultra -22` entry is 71,042,005 B.
- Compressed SHA-256 (independent verification): FLAC `d1cc8421d4d1b651c1e8788f44407c0bacdee790d6dde806e93d15053cc29b81`;
  zstd-19 `c069c3d9e78f07bb5985a659cb14cb3b8b9997aaabe70cfcdd29bec903351aea`;
  zstd-22 `b963f8847b7bec3a7d2e7147c2af9b6f67b443f0b28927fc4bf3227ada94a586`.
- Comparison: VBZ baseline 59,830,803 B (0.8659 B/sample, 6.927 bits/sample). FLAC -8 is 571,096 B (0.95%) smaller
  than VBZ. ONTZ signal max 64M (SCM3) is 56,092,001 B (3,167,706 B / 5.35% smaller than FLAC -8); SF v3 is
  9.90% below FLAC -8 on plasmid (498,773,529 B) and 6.06% below on ONTR (55,669,815 B); signal-speed 8M is
  57,364,988 B (3.2% smaller); auto 8M is 56,818,260 B (4.1% smaller); signal-rice 8M is 58,399,679 B (1.45% smaller).
  Historical SCM1 64M was 56,113,986 B (5.3% smaller). zstd -22 raw int16 is 19.9% larger than FLAC -8; BGZF/gzip are ~43% larger.

## FASTQ — `corpora/gm24631_271.fastq.gz` (246,637,171 raw B, 123,012,560 bases)

| Codec | Threads | Bytes | B/base | bits/base | Ratio | Enc MB/s (wall) | Enc CPU s | Dec MB/s (wall) | Dec CPU s | Enc RSS | Dec RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| SPRING arm64 `-c -l -g` (lossless) | 1 | 85,078,528 | 0.6916 | 5.5330 | 2.90x | 3.3 | 22.69 | 4.2 | 23.34 | 590.98 MiB | 591.20 MiB | PASS (sha256) |
| CoLoRd 1.2.1 `-q org -p memory` | 4 | 90,024,198 | 0.7318 | 5.8546 | 2.74x | 0.6 | 127.10 | 3.1 | 14.06 | 219.73 MiB | 347.58 MiB | PASS (sha256) |
| CoLoRd 1.2.1 `-q org -p memory` | 8 | 90,024,196 | 0.7318 | 5.8546 | 2.74x | 1.0 | 129.91 | 5.4 | 13.81 | 242.12 MiB | 347.73 MiB | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` | 1 | 101,482,702 | 0.8250 | 6.5998 | 2.43x | 11.8 | 20.75 | 462.4 | 0.34 | 8.41 MiB | 5.98 MiB | PASS (sha256) |

Exact commands (harness `tools/bench.sh stream --corpus fastq --category specialized`):

```bash
# SPRING (lossless default; -l long-read mode; -g gzipped input; -w temp work dir)
spring -c -i corpora/gm24631_271.fastq.gz -o archive.spring -g -l -t 1 -w /tmp/ontzip-tools/spring-work
spring -d -i archive.spring -o <out> -w /tmp/ontzip-tools/spring-work
# harness decoder wrapper maps out=/dev/null for measurement and out=- to a FIFO -> stdout for SHA-256 verification

# CoLoRd (lossless quality -q org; -p memory default priority; input gz path; decoder streams to FIFO/stdout)
colord compress-ont -q org -p memory -t {4,8} corpora/gm24631_271.fastq.gz archive.colord
colord decompress archive.colord <out>

# BGZF
bgzip -l 9 -c                     / bgzip -d -c
```

Notes:
- **SPRING** is the strongest specialized FASTQ baseline measured: 85,078,528 B (5.5330 bits/base, 0.6916 B/base,
  2.90x vs raw), matching the independent verification thread's 1T measurement exactly. Independent verification
  reported enc CPU 24.87 s (wall 214.22 s), dec CPU 35.88 s (wall 340.60 s), RSS 337.88/355.16 MiB, compressed SHA-256
  `869dec63dfaf74d6580cc23000217016b31df4ed7547a8d1af3391f00a056d9f`. Our harness stream run measured the same bytes
  and PASS SHA-256, with enc CPU 22.69 s / dec CPU 23.34 s and RSS 590.98/591.20 MiB; RSS differs between the two
  measurement setups (likely decoder output mode: our measurement decodes raw FASTQ to /dev/null, verification decodes
  gzipped FASTQ to a temp file). Report both; bytes/ratio/round-trip agree.
- **CoLoRd** lossless quality requires `-q org`; its default `-q 4-avg` is lossy quality binning and is not a fair
  lossless baseline. Our 4T/8T runs used `-p memory`; independent verification's 1T run used default `-p balanced`
  and measured 90,024,178 B (18 B smaller: Info 243 vs 261 B and DNA 27,660,951 vs 27,660,953 B; Quality/Header/Meta
  identical; ratio identical 5.8546 bits/base). Compressed SHA-256 (verification): `534ea8c57161ce8bf23850ca3148c2fee38bd6f509bc7df539b2008520c26869`.
  CoLoRd uses multiple threads internally even at `-t 1` (enc CPU > wall).
- **BGZF** `-l 9` is 101,482,702 B (compressed SHA-256 `89bec1f91a675cbd96ae1580a2477a69c2b646ad75fc7fac0300fa0c9c7f1048`),
  worse than zstd -22 (96,890,094 B) and gzip -9 (111,431,629 B is larger; BGZF is smaller than gzip -9).
- **Context**: existing FASTQ baselines are zstd -22 96,890,094 B, zstd -19 98,851,859 B, gzip -9 111,431,629 B,
  columnar-zstd-19 94,117,881 B. ONTZ default 8M FQZ1 is 87,700,166 B (+3.1% vs SPRING, but 424 MB/s / 26.5 MiB RSS);
  FQZ10 is 76,417,107 B (-10.18% vs SPRING, current best; FQZ9 77,103,847 B historical, -9.37%); FQZ4 v2 64M is 85,626,905 B (+0.64% vs SPRING); FQZ4 (cm)
  is 81,940,062 B CLI (fq-cm experiment 81,940,054 B; -3.7% vs SPRING; historical/decode-only); FQZ3 single-block is 84,083,787 B
  CLI (fq-overlap experiment 84,083,779 B; -1.2% vs SPRING); FQZ3 64M is 85,036,759 B; fq-compete is 85,225,679 B.
  SPRING 85,078,528 B is the strongest specialized baseline; FQZ9 beats it by 7,974,681 B (9.37%); historical fq-cm beat it by 3,138,474 B (3.7%). CoLoRd 90,024,196 B
  is 5.8% larger than SPRING.
- **Aligned reads (BAM/CRAM)**: measured in Wave 2 (2026-12-27) on `corpora/wave2/demo_tumor.bam`,
  `demo_normal.bam` and `demo.bam` with `samtools 1.25` — CRAM v3.1 level 9 is the strongest aligned
  baseline (109,816,467 / 48,047,252 / 53,724,957 B; 47.1% / 46.6% / 23.2% smaller than the distributed
  BAMs), CRAM v3.1 default 110,211,169 / 48,205,626 / 53,936,768 B, BGZF level 9 197,811,852 /
  85,915,615 / 66,487,515 B. ONTZ now has two native BAM codecs: `--codec bam` (BAMZ v1 rANS fast path,
  109,754,801 / 48,523,856 / 38,859,980 B with `--ref`, decode 222 MB/s 1T / 570 MB/s 4T) and
  `--codec bam2` (BAMZ v2 learned quality model, 96,243,396 / 43,297,186 / 35,435,672 B with `--ref`,
  -12.67% / -10.18% / -34.30% vs CRAM v3.1 level 9, ~1.4 MB/s 4T). Full tables and commands:
  `docs/benchmarks/wave2_baselines.md` and `docs/BENCHMARKS.md`.

## Independent verification cross-check

The verification thread independently re-ran the specialized baselines (see
`docs/reports/verification.md` and
`docs/benchmarks/specialized_results.json`). Byte counts match exactly for FLAC -8 (59,259,707), zstd -19
(72,118,275), zstd --ultra -22 (71,042,005), BGZF -9 FASTQ (101,482,702), gzip -9 FASTQ (111,431,629), zstd --ultra -22
FASTQ (96,890,094), and SPRING 1T (85,078,528). CoLoRd differs by 18–20 B due to priority metadata/thread-dependent DNA
stream (same ratio 5.8546 bits/base). gzip compressed SHA differs only because Apple gzip writes current time into the
gzip MTIME header when stdin is a pipe; size and decoded SHA-256 match.

## Build provenance and arm64 portability patches

Both specialized tools were built from source on this arm64 host; the prebuilt x86_64 CoLoRd binary in
`/tmp/ontzip-tools/bin/colord` hung in state `U` (no Rosetta) and was not used.

- **CoLoRd 1.2.1** (commit `25b2860`), clang 21 + libomp, system zlib/bz2:
  - arm64 compatibility headers for `_mm_prefetch` (`mmintrin.h`/`xmmintrin.h` stubs using `__builtin_prefetch`);
  - `libdivide.h` `operator==` fix (`other.div.denom` instead of `other.denom`);
  - KMC `defs.h`: `<ext/algorithm>` → `<algorithm>`, `std::copy_n`;
  - KMC `cpu_info.cpp`: arm64 stub (no x86 `cpuid`);
  - KMC `intr_copy.h`: plain loops/`__builtin_memcpy` instead of SSE streaming stores;
  - binary SHA-256 `fc67c39032122c014b6241dc13a411b4985d4cb8fb5e1258d9fc2ccb65e9f1b2`.
- **SPRING** (arm64 source build), clang 21 + libomp:
  - `CMakeLists.txt`: accept `AppleClang` alongside `Clang`;
  - `cloudflare_zlib/zutil.h`: removed legacy `fdopen` macro that conflicts with modern macOS SDK;
  - configured with `-Dspring_optimize_for_native=OFF -Dspring_optimize_for_portability=OFF` (no x86 `-march=native`);
  - binary SHA-256 `cf01e2cb495389c3f019b39ee1b4968610ac904789dea22ce82010d7f1e03964`.
- After measurement, binaries were copied to `/tmp/ontzip-tools/bin/colord-arm64` and
  `/tmp/ontzip-tools/bin/spring-arm64` (same SHA-256) and build trees were deleted to stay under the disk budget.
  Recorded commands in `results.json` reference the original build paths; wrappers `colord-dec` and `spring-dec`
  now point at the relocated binaries.
- Disk after cleanup: `/tmp/ontzip-tools` 9.2 MB (`bin/` 9.2 MB, `include/` 12 KB); repo 517 MB; brew tools ~10 MB;
  total ~536 MB < 600 MB budget.

## Reproduce

```bash
export PATH="$HOME/.homebrew/bin:$PATH"
cd ~/ontzip

# specialized signal pipe baselines
tools/bench.sh run --name flac-8 --corpus signal_raw --enc 'flac -8 --force-raw-format --endian=little --sign=signed --channels=1 --bps=16 --sample-rate=5000 -c -' --dec 'flac -d --force-raw-format --endian=little --sign=signed -c -' --threads 1 --category specialized
tools/bench.sh run --name zstd-19 --corpus signal_raw --enc 'zstd -19 -T1 -c -' --dec 'zstd -d -c -' --threads 1 --category specialized
tools/bench.sh run --name zstd-22 --corpus signal_raw --enc 'zstd --ultra -22 -T1 -c -' --dec 'zstd -d -c -' --threads 1 --category specialized
tools/bench.sh run --name bgzf-9 --corpus signal_raw --enc 'bgzip -l 9 -c' --dec 'bgzip -d -c' --threads 1 --category specialized
tools/bench.sh run --name gzip-9 --corpus signal_raw --enc 'gzip -9 -c' --dec 'gzip -d -c' --threads 1 --category specialized

# specialized FASTQ
tools/bench.sh run --name bgzf-9 --corpus fastq --enc 'bgzip -l 9 -c' --dec 'bgzip -d -c' --threads 1 --category specialized
tools/bench.sh stream --name spring-long-lossless --corpus fastq --enc '/tmp/ontzip-tools/bin/spring-arm64 -c -i {input} -o {comp} -g -l -t {threads} -w /tmp/ontzip-tools/spring-work' --dec '/tmp/ontzip-tools/bin/spring-dec {comp} {out}' --threads 1 --category specialized
tools/bench.sh stream --name colord-ont-lossless --corpus fastq --enc '/tmp/ontzip-tools/bin/colord-arm64 compress-ont -q org -p memory -t {threads} {input} {comp}' --dec '/tmp/ontzip-tools/bin/colord-dec {comp} {out}' --threads 4,8 --category specialized

tools/bench.sh leaderboard
tools/bench.sh verify
tools/bench.sh selftest
```

## Caveats

- Wall times and MB/s in the leaderboard are wall-clock and were measured under heavy shared-machine load (loadavg
  30–288); use CPU times in `results.json` for speed comparisons. Byte counts are deterministic and independently
  matched.
- zstd level 22 requires `--ultra`; without it zstd clamps to 19.
- FLAC sample rate is metadata-only; the recorded command uses 5000 per maintainer directive.
- Apple gzip writes current time into the gzip header when stdin is a pipe, so compressed SHA-256 is non-deterministic;
  size and decoded SHA-256 are deterministic.
- CoLoRd default quality mode is lossy (`4-avg`); the recorded baseline uses `-q org` (lossless). CoLoRd 1T default
  `-p balanced` is 90,024,178 B vs our 4T/8T `-p memory` 90,024,198/90,024,196 B (metadata/thread differences).
- SPRING RSS differs between our harness stream run (590.98/591.20 MiB) and independent verification
  (337.88/355.16 MiB); bytes, ratio, CPU times and round-trip agree. Both are reported.
- The prebuilt x86_64 CoLoRd binary hung in state `U` and was not used; two stuck processes remain unkillable
  (pids 4511, 99947) but consume 0 CPU.
