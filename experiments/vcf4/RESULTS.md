# Wave 6C — VCF4 experiment and integration record (2026-12-29)

Goal: reduce the GIAB `giab_hg001_happy.vcf.gz` ONTZ VCF container to <= 20,612,700 B
(-2.0% vs VCF3 21,033,368 B) without regressing Tier 1 (10,472,603 B) or SUP
(20,641,831 B), while keeping byte-identical round-trips, VCF3 archive decode, and speed
within 1.5x VCF3.

## Final root measurements

Apple M4 Pro (12 cores, 24 GB RAM, macOS arm64), Blood 0.0.25, zig 0.17.1, shared host
(load average 30-70 during the runs; timings are single-run, same-run baseline/VCF4 pairs).
All decoded SHA-256 values match the raw inputs.

| Corpus / block size | VCF3 container B | VCF4 container B | Delta | VCF4 bits/record | Decoded SHA-256 |
|---|---:|---:|---:|---:|---|
| GIAB HG001 happy, 32 MiB (35 blocks) | 21,033,368 | **20,601,834** | **-431,534 (-2.052%)** | 28.1409 | `de5edef1693fb800cd87286d5a2b36cabc8eaf3e3a6319be2d01566f08a428db` |
| GIAB HG001 happy, 64 MiB (18 blocks) | 20,900,523 | **20,593,624** | **-306,899 (-1.468%)** | 28.1297 | `de5edef1693fb800cd87286d5a2b36cabc8eaf3e3a6319be2d01566f08a428db` |
| HG002 SV Tier 1 v0.6, 32 MiB (5 blocks) | 10,472,603 | **10,469,194** | **-3,409 (-0.033%)** | 1131.62 | `acb72e39b603bfdb70cf0263a47edc25a339c8855c4b056fa7b0a30716a54184` |
| HG002 SUP WF SV, 32 MiB (17 blocks) | 20,641,831 | **20,639,970** | **-1,861 (-0.009%)** | 4611.38 | `787c06c909a44a52b01441bb8fa5783a7a439413f2f14fb93f52d2eff307d37b` |
| HG002 SUP WF SV, 64 MiB (9 blocks) | 20,533,197 | **20,531,671** | **-1,526 (-0.007%)** | 4587.19 | `787c06c909a44a52b01441bb8fa5783a7a439413f2f14fb93f52d2eff307d37b` |

GIAB target: <= 20,612,700 B; measured **20,601,834 B**, margin **10,866 B**. GIAB VCF4
payload sum is 20,599,546 B (35 blocks) plus 2,288 B ONTZ framing. Tier 1 payload sum is
10,468,826 B (5 blocks) plus 368 B framing; SUP 32 MiB payload is 20,638,834 B (17 blocks)
plus 1,136 B framing; GIAB 64 MiB payload is 20,592,424 B (18 blocks) plus 1,200 B framing;
SUP 64 MiB payload is 20,531,047 B (9 blocks) plus 624 B framing. VCF3 archives still
decode: the baseline VCF3 GIAB container decoded to the same raw SHA-256 `de5edef1…` with
the new binary.

Competitor anchors on the same GIAB file: BGZF 102,304,634 B; `zstd -19` 66,491,739 B;
VCF3 21,033,368 B. VCF4 is -79.862% vs BGZF and -69.016% vs zstd -19.

## Experiment batches (range-coded stream bytes)

The standalone `experiments/vcf4` package (`vcf_v4` Blood binary, run with `streamstats 8`
on the 35 32 MiB GIAB blocks) measured the following range-coded stream totals. These
exclude named side-stream bytes and ONTZ framing; the root container measurements above
include everything.

| Batch | Changes vs previous | Streams | Range-coded total B | Delta vs VCF3 |
|---|---|---:|---:|---:|
| VCF3 baseline | VCF3 codec, per-block fresh models | 8 | 20,815,052 | — |
| VCF4 batch 1 | FMT context 2048, REGIONS context 2048, length escape model, INDEL prefix seeding, INFO pattern + REGIONS moved before REF/ALT | 8 | 20,737,751 | -77,301 |
| VCF4 batch 2 | Pair/region reorder (pair_col 32 contexts) | 8 | 20,697,852 | -117,200 |
| VCF4 batch 3 | + logistic QQ 3-model mixer (hi/hi2/hi3, 32 per-bit weights, shift 10) | 8 | 20,633,725 | -181,327 |
| VCF4 batch 3 | same, 4 streams | 4 | 20,593,541 | -221,511 |
| VCF4 batch 4 | + logistic POS mixer (pos_bucket/pos_bucket2, 21 weights, shift 10) | 8 | 20,599,546 | -215,506 |

Attribution measured in isolation/targeted runs (S=8 unless noted): QQ mixer 64,709 B;
POS mixer 34,179 B; pair/region reorder ~39,900 B; FMT context 53,519 B; REGIONS context
16,063 B; INDEL base prefix seeding 4,563 B; length escape 2,470 B. Contexts interact, so
these are directional attributions rather than additive guarantees. S=4 batch 3 was
40,184 B smaller than S=8 batch 3, but caps cross-block decode streams at 4; kept S=8 for
up to 8-way decode parallelism and did not ship S=4.

Experiment tooling and raw outputs: `src/codec.blood`, `src/main.blood`, `src/rans.blood`,
`src/zstd.blood`, `src/zstd_ffi.c`, `scripts/{analyze_feat,export_bin,extract_features,indel_analyze,profile_giab}.py`,
`scripts/sim.c`; feature/profile outputs in `results/`. Build artifacts are not committed.

## Root VCF4 format and integration

- `src/vcf/codec.blood`: payload magic `VCF4` version 1, 8 persistent stream models
  (`VCF_STREAMS = 8`, block `seq % 8`), flags `FLAG_HAS_HEADER=1`, `FLAG_HEADER_ZSTD=2`,
  `FLAG_TRAILING_NL=4`, `FLAG_STREAM_MODEL=8` (depends on predecessor stream model),
  `FLAG_STREAM_SPARSE=16` (independent block; fresh models; resets stream state).
- VCF4 codec changes over VCF3: REGIONS context 2048; FMT context 2048; length escape tree +
  extra bits; INDEL base model seeded from common prefix; INFO pattern and REGIONS encoded
  before REF/ALT into an early buffer; `pair_col` 32 contexts; QQ logistic mixer; POS
  logistic mixer; `Models.blocks_done` for stream dependency; `encode_block_with` /
  `decode_block_with` / `encode_block_stats_with` for shared models.
- `src/vcf/legacy_v3.blood`: VCF3 encoder/decoder moved to `ontzip.vcf.legacy_v3` so VCF3
  archives remain decode-only legacy; `codec.decode_block` dispatches VCFR/VCF1/VCF3/VCF4.
- `src/vcf/stream.blood`: 8 per-stream `Shared<Mutex<Models>>` pools for parallel encode/decode
  and in-memory paths; `src/io.blood` breakdown/bench pools updated.
- `src/platform/index.blood`: `decode_block` replays same-stream predecessors for dependent
  VCF4 blocks (and decodes independent blocks directly); `decode_vcf_frame_mut` shared by
  verify, index build, and random access; verify/index build decode VCF sequentially with a
  per-stream model pool instead of replaying per block (GIAB verify 49.2 s -> 21.7 s, index
  build 66.6 s -> 18.4 s under load).
- Registry: `VCF4` v1 stable/current; `VCF3` v1 legacy decode-only; `VCF1` v1 covers legacy
  VCF1/VCF2 decode; `VCFR` fallback unchanged. Golden fixture `tests/fixtures/legacy/vcf4.ontz`
  added; legacy conformance **49/49** (15 legacy, 34 current; `bamz4` and `vcf3` legacy decode-only after Wave 6B + Wave 6C).

## SUP sparse-block finding and fix

The first VCF4 integration always persisted stream models across blocks. On GIAB (35 blocks,
98,862-190,392 records/block) this was a large win, but on SUP (17 blocks, 685-2,940
records/block) it regressed the container from VCF3 20,641,831 B to **20,660,485 B
(+18,654 B)**. Per-block comparison showed blocks 0-7 (first use of each stream) were
50-160 B smaller, while blocks 8-16 (second/third blocks of streams) were +65 to +4,261 B
larger each (~+19.9 KB total): stale adaptive model state from a sparse SV block hurts the
next sparse block more than warmup saves.

Fix: `STREAM_MIN_RECORDS = 8192`. A block with fewer than 8192 records is encoded with fresh
models, sets `FLAG_STREAM_SPARSE`, and resets its stream's models to fresh state for the next
block; dense blocks keep persistent stream sharing. Decoder mirrors this: sparse blocks decode
with fresh models and reset stream state; dependent blocks require predecessor replay.
Threshold choice: SUP 32 MiB max 2,940 records and SUP 64 MiB max 5,101 records stay sparse;
Tier 1 32 MiB min 9,562 records and GIAB 32 MiB min 98,862 records stay dense. (An earlier
4,096 threshold fixed SUP 32 MiB but would let some 64 MiB SUP blocks persist; raised to
8,192 and re-verified SUP 64 MiB.)

Result after fix: GIAB 20,601,834 B, Tier 1 10,469,194 B, SUP 20,639,970 B, SUP 64 MiB
20,531,671 B — all <= VCF3 baseline.

## Speed and memory (same-run baseline/VCF3 vs VCF4)

The host was shared with sibling Wave 6 jobs throughout (load average 10-26 ambient,
occasionally 30-70; a controlled concurrent run reached ~130). No truly isolated host was
available, so critical measurements were repeated and interleaved, and user CPU, retired
instructions, and peak RSS are reported alongside wall time. `dec` VCF3 numbers use the
baseline binary on the VCF3 archive and the current binary for VCF4; ratios are VCF4/VCF3
(gate <= 1.5x). `maxrss` is `/usr/bin/time -l` maximum resident set size.

### First paired run (ambient load ~24, single pair)

| Corpus / mode | VCF3 real / user / maxrss | VCF4 real / user / maxrss | Ratio real / user |
|---|---|---|---:|
| GIAB enc 4T | 4.68 s / 9.88 s / 235.4 MB | 5.12 s / 11.20 s / 249.7 MB | 1.09x / 1.13x |
| GIAB dec 4T | 3.37 s / 8.19 s / 165.9 MB | 4.08 s / 9.67 s / 180.5 MB | 1.21x / 1.18x |
| Tier 1 enc 4T | 13.98 s / 25.09 s / 632.0 MB | 16.78 s / 27.75 s / 624.4 MB | 1.20x / 1.11x |
| Tier 1 dec 4T | 0.20 s / 0.50 s / 233.4 MB | 0.22 s / 0.57 s / 229.8 MB | 1.10x / 1.14x |
| SUP enc 4T | 10.61 s / 24.08 s / 846.6 MB | 9.68 s / 23.22 s / 859.8 MB | 0.91x / 0.96x |
| SUP dec 4T | 0.31 s / 0.88 s / 370.0 MB | 0.32 s / 0.93 s / 374.2 MB | 1.03x / 1.06x |

### Repeated ambient runs (load 10-16; GIAB enc 6 runs, dec 8 runs, Tier 1/SUP dec 5 runs)

| Corpus / mode | VCF3 median | VCF4 median | Ratio real / user / insn |
|---|---|---|---:|
| GIAB enc 4T | 3.10 s / 8.45 s user / 245.9 MB | 3.71 s / 9.72 s user / 254.8 MB | 1.20x / 1.15x / 1.11x |
| GIAB dec 4T | 1.83 s / 6.72 s user / 163.8 MB | 2.18 s / 7.35 s user / 180.4 MB | 1.19x / 1.10x / 1.14x |
| Tier 1 dec 4T | 0.18 s / 0.47 s user / 224.2 MB | 0.19 s / 0.53 s user / 236.8 MB | 1.06x / 1.13x / 1.13x |
| SUP dec 4T | 0.24 s / 0.75 s user / 370.0 MB | 0.24 s / 0.77 s user / 373.1 MB | 1.00x / 1.03x / 1.02x |

Interleaved paired runs (alternating order to cancel host drift) gave GIAB dec 4T median
real 1.18x / user 1.15x (5 pairs; real range 1.01-1.30x) and GIAB enc 4T median real 1.30x /
user 1.18x (3 pairs; one VCF4 run hit a sibling load spike, real range 1.10-2.22x; instructions
1.11x). Peak RSS medians: GIAB enc 245.9 -> 254.8 MB (+3.6%; run range VCF4 252.5-258.3 MB),
GIAB dec 163.8 -> 180.4 MB (+10.1%; VCF4 178.6-184.4 MB), Tier 1 dec 224.2 -> 236.8 MB
(+5.6%), SUP dec 370.0 -> 373.1 MB (+0.8%); first-pair Tier 1 enc -1.2%, SUP enc +1.6%.
The RSS variation across runs is allocator/load dependent; all values are well below the
container's 1.43 GB in-memory bench footprint.

### Controlled concurrent workload (4 CPU-bound workers + ambient load ~130)

| Corpus / mode | VCF3 real / user / maxrss | VCF4 real / user / maxrss | Ratio real / user / insn |
|---|---|---|---:|
| GIAB enc 4T | 9.46 s / 10.41 s / 235.8 MB | 10.20 s / 12.00 s / 236.5 MB | 1.08x / 1.15x / 1.11x |
| GIAB dec 4T | 6.09 s / 8.68 s / 162.2 MB | 7.63 s / 10.38 s / 183.0 MB | 1.25x / 1.20x / 1.14x |
| Tier 1 enc 4T | 26.83 s / 24.77 s / 611.9 MB | 25.41 s / 24.95 s / 622.3 MB | 0.95x / 1.01x / 1.01x |
| Tier 1 dec 4T | 0.34 s / 0.49 s / 217.8 MB | 0.54 s / 0.63 s / 230.6 MB | 1.59x* / 1.29x / 1.13x |
| SUP enc 4T | 16.83 s / 22.53 s / 823.4 MB | 17.91 s / 22.75 s / 779.0 MB | 1.06x / 1.01x / 1.00x |
| SUP dec 4T | 0.51 s / 0.83 s / 374.5 MB | 0.50 s / 0.83 s / 375.7 MB | 0.98x / 1.00x / 1.02x |

*Tier 1 dec is a 0.2 s wall job; the 0.20 s difference is scheduling noise under load. Its
user ratio is 1.29x and retired instructions 1.13x, within the 1.5x gate; wall time for
sub-second jobs is not reliable under load ~130.

### Earlier single-pair measurements at other thread counts

| Corpus / mode | VCF3 time | VCF4 time | Ratio (real / user) |
|---|---|---:|---:|
| GIAB enc 1T baseline vs VCF4 | 23.92 s / 11.62 s user | 26.31 s / 14.24 s user | 1.10x / 1.23x |
| GIAB dec 1T current VCF3 vs VCF4 | 13.20 s / 9.74 s user | 15.33 s / 11.24 s user | 1.16x / 1.15x |
| GIAB dec 8T current VCF3 vs VCF4 | 4.03 s / 8.53 s user | 4.34 s / 9.95 s user | 1.07x / 1.17x |
| Tier 1 enc 4T baseline vs VCF4 | 11.97 s / 22.42 s user | 11.28 s / 22.18 s user | 0.94x / 0.99x |
| Tier 1 dec 1T baseline vs VCF4 | 0.535 s / 0.485 s user | 0.647 s / 0.559 s user | 1.21x / 1.15x |
| SUP dec 1T baseline vs VCF4 | 0.990 s / 0.826 s user | 0.963 s / 0.803 s user | 0.97x / 0.97x |

`bench --codec vcf --threads 4` on Tier 1 reported VCF4 single enc 6.0 / dec 171.4 MB/s and
multi enc 12.7 / dec 199.7 MB/s vs baseline binary VCF3 single enc 5.6 / dec 230.7 MB/s and
multi enc 13.1 / dec 498.7 MB/s (peak RSS 646.9 MB vs 621.8 MB). The multi-dec gap is
dominated by the current bench harness's sequential `std.bytes.eq` memcmp over 155 MB raw
(baseline binary's older bench used XXH64 + length), not by the streaming decoder: CLI 4T
decode is 195 ms vs baseline 172 ms (1.13x). This harness difference is recorded honestly
rather than claiming bench multi-dec parity.

## Rejected / negative results

- Persistent stream models for every block: rejected by the SUP regression above
  (+18,654 B on SUP 32 MiB); fixed with the sparse-block threshold.
- S=4 persistent streams: smaller GIAB batch-3 range total (20,593,541 vs 20,633,725 B)
  but caps parallel decode streams at 4; kept S=8 (GIAB margin still 10,866 B).
- Threshold 4,096: fixed SUP 32 MiB but not robust for SUP 64 MiB blocks (up to 5,101
  records); raised to 8,192.
- VCF3-era rejects remain rejected: larger POS/QQ/CLS/indel contexts, QQ prevhi variants,
  extra POS contexts, SNP prev_refbase context, QQ lo + gt/bi/region contexts, custom LZ /
  2-bit DNA packing, order-4/6/8 adaptive base models, xz/brotli (not linked), zstd-22
  (~28 KB / ~2 KB only), tandem-repeat transform (44 KB on Tier 1 REF), and reference-aware
  REF/ALT delta (needs full GRCh37/38 FASTA, not downloaded). See `docs/EXPERIMENTS.md`
  Wave 2G1 section for those measurements.
- Earlier sparse SUP regression was not accepted as a tradeoff; the container had to stay
  <= VCF3 baseline on Tier 1 and SUP as well as hit the GIAB target.

## Verification and gates

- `blood lint`: 0 findings; `blood check`: ok; `blood test --timeout 120`: **271/271**;
  `blood build -o build/ontzip`: ok; `./build/ontzip selftest`: **34/34**;
  `make linux`: ok (`build/ontzip-linux` 10,427,408 B static x86-64 ELF).
- `python3 tools/legacy_conformance.py --bin build/ontzip`: **49/49** (15 legacy, 34 current).
- GIAB/Tier1/SUP 32 MiB and GIAB/SUP 64 MiB VCF4 round-trips SHA-256 verified; baseline
  VCF3 GIAB archive decodes byte-identically with the new binary; mixed sparse/dense
  synthetic container (26 blocks) 1T/4T round-trip, verify, index build, get-record,
  get-region verified; GIAB 35-block random access (get-record, get-region chr21 91,002
  records) verified.
- Integrated landing on Wave 6B `a88e33e` (2026-12-29): `build/ontzip` 11,547,859 B sha256
  `712ef227ea625824089718c93f244a44752da324b9fc550a8a7806b7c1946afe`, `build/ontzip-linux`
  11,660,592 B sha256 `0ef2c2fefa0718ef6f07e2a03a3b930215eca0387eb3c3dfd45f632501cd44c5`;
  `blood check` ok, `blood lint` 0 findings, `blood test --timeout 120` 271/271, `selftest`
  34/34, `make linux` ok, legacy conformance 49/49 (15 legacy, 34 current; `bamz4` and `vcf3`
  decode-only); conformance outputs regenerated in `docs/conformance/legacy_fixtures.{json,md}`.
- `tests/vcf_tests.blood`: 17 tests, including VCF3 legacy decode, stream dependency and
  sparse reset, 8191/8192 boundary, multi-block persistent CLI 1T/4T round-trip, verify,
  index, get-record; `tests/legacy_compat_tests.blood`: 2 tests; full suite 271/271.
