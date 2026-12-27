# Bench harness: final leaderboard, streaming RSS, specialized baselines

## Outcome

Final leaderboard and handoff are updated at:

- `~/ontzip/tools/leaderboard.md`
- `docs/benchmarks/leaderboard.md`
- `~/ontzip/experiments/bench/results.json` (and handoff copy)
- `docs/benchmarks/specialized_baselines.md`

### Harness

- `tools/bench.py` / `tools/bench.sh`: pipe `run`, `stream` (file/stdin/stdout templates, compressed temp file in /tmp removed, separate SHA-256 verification pass), `native`, `baselines`, `verify`, `scan`, `leaderboard`, `selftest`.
- Added `signal_raw` corpus (raw int16 samples extracted from ONTR in memory; 138,195,036 B, SHA-256 `af9c2435…`), specialized category rendering, Threads column for specialized tables, Loadavg column for all tables, and SPRING comparison note.
- Removed stale `HAS_FASTQ=false` text; leaderboard now states FASTQ is integrated (`HAS_FASTQ=true`), FQZ1 for 8M, FQZ4 (cm) for >=16 MiB on the 02:49 build, and FQZ3 rows retained/labeled.
- `tools/bench.sh selftest` PASS; `tools/bench.sh verify` PASS (all 7 reference baselines MATCH).

### Final integrated ONTZ numbers (clean 00:29 run, build e13263c6, 00:01:49, 1,183,123 B)

Restored per maintainer directive because later reruns were under loadavg 100–500. Rows are marked `clean 00:29 run` in the leaderboard; CPU times are not preserved in the restored summary (wall MB/s and RSS are from the clean run).

Signal (`corpora/signal_subset.ontr`, 138,195,036 raw sample bytes, 69,097,518 samples; VBZ 59,830,803 B):

| Codec | Bytes | bits/sample | 1T enc/dec MB/s | MT enc/dec MB/s | Peak RSS | Round-trip |
|---|---:|---:|---|---|---:|---|
| signal max 8M | 56,273,581 | 6.5153 | 87.8 / 92.0 | 312.3 / 350.9 (4T) | 684.1 MiB | PASS (reported) |
| signal max 32M | 56,206,151 | 6.5075 | 61.0 / 59.9 | 233.0 / 223.9 (4T) | 813.2 MiB | PASS (reported) |
| signal max 64M | 56,113,986 | 6.4968 | 61.2 / 60.2 | 120.5 / 116.3 (4T) | 740.9 MiB | PASS (reported) |
| signal-speed 8M | 57,364,988 | 6.6416 | 220.0 / 584.6 | 1,370.0 / 2,634.1 (8T) | 737.3 MiB | PASS (reported) |
| auto 8M (dwell) | 56,818,260 | 6.5783 | 190.7 / 474.4 | 731.3 / 1,601.2 (4T) | 663.0 MiB | PASS (reported) |
| signal-rice 8M | 58,399,679 | 6.7614 | 146.9 / 256.9 | 564.1 / 950.6 (4T) | 695.0 MiB | PASS (reported) |

Streaming RSS (clean 00:29 run; enc/dec RSS MiB):

- signal max 8M: 1T 86.9/93.8 MB/s, 35.7/34.2 MiB; 4T 165.5/179.5, 51.3/49.0; 8T 164.4/159.1, 52.1/49.0.
- signal max 32M: 1T 60.6/57.3, 65.3/121.9; 4T 60.0/58.0, 64.4/120.0.
- signal max 64M: 1T 60.9/62.3, 139.3/198.4; 4T 61.1/64.3, 139.4/198.4.
- signal-speed 1M: 1T 212.4/694.0, 11.3/12.4; 4T 945.2/2931.4, 45.8/67.6; 8T 899.9/3276.7, 45.4/66.8.
- signal-speed 2M: 1T 215.7/679.5, 15.1/17.1; 4T 837.7/2987.8, 45.9/64.9; 8T 933.7/3024.9, 53.9/66.8.
- auto 8M: 1T 183.1/514.1, 24.1/28.1; 4T 335.6/956.6, 39.8/41.0; 8T 338.7/935.0, 39.2/41.0.
- signal-rice 8M: 1T 144.6/271.7, 23.5/28.0; 4T 265.2/434.7, 46.8/40.4; 8T 270.6/495.7, 45.9/40.4.
- FASTQ 8M FQZ1: 1T 157.4/424.1, 26.5/21.5; 4T 294.1/785.4, 50.9/38.9; 8T 290.9/773.4, 52.9/38.9.
- FASTQ 16M FQZ3 (old build): 1T 43.7/67.9, 261.4/120.4; 4T 43.5/61.7, 261.5/120.4; 8T 40.5/65.8, 263.6/120.4.

FASTQ (`corpora/gm24631_271.fastq.gz`, 246,637,171 raw B, 123,012,560 bases):

| Codec | Bytes | bits/base | 1T enc/dec MB/s | MT enc/dec MB/s | Peak RSS | Round-trip |
|---|---:|---:|---|---|---:|---|
| FQZ1 8M | 87,700,166 | 5.7035 | 161.8 / 387.0 | 586.0 / 1,280.8 (4T) | 1262.2 MiB | PASS (reported) |
| FQZ3 16M (old build) | 86,521,250 | 5.6268 | 44.5 / 67.7 | 127.5 / 227.0 (4T) | 1741.3 MiB | PASS (reported) |
| FQZ3 64M (old build) | 85,036,759 | 5.5303 | 40.4 / 47.4 | 120.0 / 189.9 (4T) | 2395.0 MiB | PASS (reported) |
| FQZ4 16M (current build 02:49, 90d3c210) | 83,059,897 | 5.402 | 1.4 / 2.4 | 5.1 / 4.0 (4T) | 3.03 GiB | PASS (reported) |
| FQZ4 32M (current build, FASTQ D CLI) | 82,764,716 | 5.383 | 2.6 / 2.1 | — | — | PASS (reported) |
| FQZ4 64M (current build, low-load maintainer run) | 82,311,743 | 5.3531 | 3.31 / 2.86 | 3.31 / 2.86 (4T) | — | PASS (sha256) |

- FQZ4 16M bench was measured at loadavg 46.6 (speed/RSS load-affected; bytes deterministic). FQZ4 32M is from the FASTQ D CLI report (8 blocks, enc 96 s / dec 117 s single-thread); no harness RSS.
- FQZ4 64M was measured by maintainer at low load (loadavg ~3–10) on build 90d3c210: 82,311,743 B, 4 blocks, enc 74.42 s = 3.31 MB/s, dec 86.12 s = 2.86 MB/s, SHA-256 round-trip exact. Computed 5.3531 bits/base, 16.73% below zstd -19, 26.13% below gzip -9 (maintainer's note quoted 5.3517 / 16.76% / 26.17%; leaderboard uses computed values). No harness RSS.
- Experiment binaries: fq-cm 81,940,054 B (3.01x, 5.329 bits/base, enc 3.5/dec 3.3 MB/s, 1.21 GiB, PASS sha256); fq-overlap 84,083,779 B (5.468 bits/base, 1.48 GiB bench / 1.25 GiB stream, PASS); fq-compete 85,225,679 B (5.543 bits/base, 1.40 GiB bench / 1.17 GiB stream, PASS).

### Specialized domain baselines (all PASS sha256; see specialized_baselines.md)

Signal raw int16 (138,195,036 B):

| Codec | Bytes | bits/sample | Enc MB/s (wall) | Dec MB/s (wall) | Peak RSS |
|---|---:|---:|---:|---:|---:|
| FLAC 1.5.0 -8 (sample-rate 5000) | 59,259,707 | 6.8610 | 31.4 | 185.4 | 2.66 MiB |
| zstd 1.6.0 -19 -T1 | 72,118,275 | 8.3497 | 1.2 | 693.5 | 224.3 MiB |
| zstd 1.6.0 --ultra -22 -T1 | 71,042,005 | 8.2251 | 0.2 | 445.7 | 840.6 MiB |
| BGZF 1.25 bgzip -l 9 | 84,730,503 | 9.8100 | 7.3 | 247.3 | 7.6 MiB |
| gzip 487.40.2 -9 | 85,876,641 | 9.9427 | 6.6 | 234.4 | 1.4 MiB |
| zstd -3 -T1 (context) | 81,450,369 | 9.4302 | 53.6 | 331.7 | 45.2 MiB |

FASTQ (246,637,171 raw B):

| Codec | Threads | Bytes | bits/base | Enc MB/s (wall) | Dec MB/s (wall) | Peak RSS |
|---|---:|---:|---:|---:|---:|---:|
| SPRING arm64 -c -l -g (lossless) | 1 | 85,078,528 | 5.5330 | 3.3 | 4.2 | 591.2 MiB |
| CoLoRd 1.2.1 -q org -p memory | 4 | 90,024,198 | 5.8546 | 0.6 | 3.1 | 347.6 MiB |
| CoLoRd 1.2.1 -q org -p memory | 8 | 90,024,196 | 5.8546 | 1.0 | 5.4 | 347.7 MiB |
| BGZF 1.25 bgzip -l 9 | 1 | 101,482,702 | 6.5998 | 11.8 | 462.4 | 8.4 MiB |

- SPRING 85,078,528 B is the strongest specialized FASTQ baseline. ONTZ default 8M FQZ1 87,700,166 B is +3.1% vs SPRING (but 424 MB/s / 26.5 MiB RSS); FQZ4 81,940,062 B CLI (fq-cm experiment 81,940,054 B) is -3.7% vs SPRING; FQZ3 single-block 84,083,787 B CLI (fq-overlap experiment 84,083,779 B) is -1.2% vs SPRING.
- FLAC -8 is 571,096 B (0.95%) smaller than VBZ 59,830,803 B; ONTZ signal max 64M 56,113,986 B is 5.3% smaller than FLAC -8.
- zstd -22 without `--ultra` silently clamps to 19; corrected entry is 71,042,005 B.
- CoLoRd 1T default `-p balanced` measured independently at 90,024,178 B (18 B smaller than our 4T/8T `-p memory` due to Info/DNA metadata/thread differences; same ratio 5.8546 bits/base).
- SPRING RSS differs between our harness stream run (591.0/591.2 MiB) and independent verification (337.9/355.2 MiB); bytes, ratio, CPU and round-trip agree.
- Aligned reads (BAM/CRAM): N/A — no BAM corpus and ONTZ has no BAM support; BGZF is measured as the BAM container layer.

### Builds / disk

- Clean 00:29 ONTZ rows: `build/ontzip` e13263c6b9a34521157db5d0f97701d33667832f723b61f2efeff666701ca1dd, mtime 2026-12-26T00:01:49Z, 1,183,123 B.
- Current build 02:49: `build/ontzip` 90d3c210ad3eacc3712196db4c14fcb5d2266a4fc9835351a8564254abb95d48, mtime 2026-12-26T02:49:11Z, 1,282,803 B (FQZ4 for FASTQ >=16 MiB).
- Specialized binaries: `/tmp/ontzip-tools/bin/colord-arm64` (sha256 fc67c390…), `/tmp/ontzip-tools/bin/spring-arm64` (sha256 cf01e2cb…); build trees deleted. `/tmp/ontzip-tools` 9.2 MB; repo 517 MB; brew tools ~10 MB; total ~536 MB < 600 MB budget.
- Two stuck x86_64 CoLoRd processes (pids 4511, 99947) remain in state U, 0 CPU; unkillable.

## PR

None. Changes are left in the working tree (tools/bench.py, tools/bench.sh, tools/leaderboard.md, experiments/bench/results.json) and handoff files under `docs/benchmarks/`.

## Needs

- No blocking needs. FQZ4 64M is now recorded from maintainer's low-load run (82,311,743 B, 4 blocks, PASS sha256); 16M/32M/64M FQZ4 rows are consistent.
- If a newer `build/ontzip` replaces 90d3c210, re-run FQZ4 16M/32M/64M rows; signal/FQZ1/FQZ3 clean rows are from e13263c6 and labeled as such.

## Cost

No paid services; local machine only. Specialized tool installs: flac 1.5.0, samtools/bgzip 1.25 via Homebrew; CoLoRd and SPRING built from source under /tmp/ontzip-tools and build trees removed.

## Lesson

- Shared-machine loadavg 100–500 makes wall MB/s meaningless; keep clean measurements and never overwrite them with load-affected runs. The harness now shows Loadavg per row and marks restored clean rows.
- `build/ontzip` changed three times during final measurement (e13263c6 → 90d3c210 → 9b61ad2e → 90d3c210); record the binary SHA-256 per row and label FQZ3 vs FQZ4 explicitly.
- zstd level 22 requires `--ultra`; without it zstd silently emits level 19.
- FLAC sample rate is STREAMINFO metadata only; 4000 vs 5000 produces identical size.
- CoLoRd default `-q 4-avg` is lossy; use `-q org` for lossless comparison. SPRING `-l` is required for long reads.
