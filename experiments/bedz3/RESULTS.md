# Wave 6D — BEDZ v3 BED ratio frontier (negative / partial result, no root change)

**Decision: do not land BEDZ v3 in the root codec.** The measured prototype reaches a
1.43% same-block-size gain on GIAB (1.52% vs the default 32 MiB root baseline because it
also moves blocks to 64 MiB), below the 3.0% target, while decoding is 1.8–1.9x slower than
BEDZ v2 (constraint: <= 1.5x), and it adds 3–126 B of header overhead to the other six BED
files. A theoretical-floor analysis puts the realistic maximum gain from this direction at
about 200 KB (1.86%), so the 3.0% target (322 KB) is not reachable without new information
such as a reference genome or a stronger sequence model.

The working prototype and all experiment tools remain under `experiments/bedz3/` as
evidence; root `src/` is untouched. This file records the objective, baselines, floor
analysis, prototype design, rejected experiments, measurements (including speed/RSS and
concurrent workload), legacy-decode checks, and next steps.

## Objective and acceptance criteria

- Target: `corpora/wave4/bed/giab_hg001_happy.bed` BEDZ v3 container <= **10,423,451 B**
  (-3.0% vs BEDZ v2 root container 10,745,826 B at default 32 MiB blocks / 5 blocks).
- Other 6 BED files: no size regression.
- Byte-identical round-trip on all 7 BED files.
- BEDZ v2 archives must still decode.
- Speed: <= 1.5x BEDZ v2 encode/decode.
- If gain is below target / below 1.5%: write `experiments/bedz3/RESULTS.md` and a
  negative-results entry in `docs/EXPERIMENTS.md`, and report without root changes.

## Baseline

Root BEDZ v2 (`build/ontzip`, default 32 MiB blocks, GIAB 5 blocks):

| File | Raw bytes | Root v2 default 32 MiB | BEDZ v2 64 MiB | BEDZ v3r 64 MiB | v3 vs v2 64 MiB |
|---|---:|---:|---:|---:|---:|
| `giab_hg001_happy.bed` | 166,794,900 | 10,745,826 | 10,736,083 | 10,582,699 | -153,384 (-1.429%) |
| `human_GRCh38_trf.bed` | 7,594,623 | 963,147 | 963,064 | 963,067 | +3 |
| `hg001_calls.bed` | 228,074 | 1,045 | 962 | 968 | +6 |
| `hg002_benchmark_v4.2.1.bed` | 11,494,021 | 1,214,531 | 1,214,448 | 1,214,451 | +3 |
| `hg002_sv_tier1_v0.6.bed` | 725,960 | 119,608 | 119,525 | 119,528 | +3 |
| `hg002_benchmark_v4.1_draft.bed.gz` (raw) | 11,495,169 | 1,214,018 | 1,213,935 | 1,213,938 | +3 |
| `chrom_acc_pba15156_pileup_A0.bed.gz` (raw) | 417,539,127 | 7,134,583 | 7,103,960 | 7,104,086 | +126 |

The root container has 179 B more overhead than the experiment BEDZ container on GIAB at
3 blocks (64 MiB), and 275 B at 5 blocks (32 MiB). Therefore the root-equivalent v3 GIAB
size is estimated at `10,582,699 + 179 = 10,582,878 B`:

- vs root v2 default 32 MiB (10,745,826 B): **-162,948 B = -1.516%**.
- vs root v2 64 MiB (10,736,262 B): **-153,384 B = -1.429%**.
- vs 3.0% target (10,423,451 B): **159,427 B above target** (prototype gain is 1.52%,
  target gain is 3.0%).

The +3..+126 B on the other six files is exactly one `flags2` header byte per column per
block (18 columns x 7 blocks = 126 B on pileup). A production port would emit `flags2` only
for DNA columns and eliminate most of this overhead, but that does not change the ratio or
speed verdict.

## Theoretical floor analysis (why 3% is out of reach)

v2 single-block GIAB column costs (C simulation, 10,717,392 B total; actual single-block
v2 output 10,725,862 B, ~8.5 KB framing/header overhead):

| Column | v2 bytes | Notes |
|---|---:|---|
| chrom | 2,899 | 22 chroms; not optimized |
| ref len | 490,090 | near entropy floor; mixing gains only ~1.7–1.9 KB |
| ref base | 1,789,995 | 7,845,011 ref bases; 4,873,884 SNP, 527,252 del, 449,472 ins, 6,161 cpx |
| start bucket | 2,243,459 | max bucket 26; bucket >= 16 only 3,274 lines |
| start extra | 4,595,677 | static H(extra|bucket) = 6.2795 bits/line; v2 extra effective 6.2774 bits/line |
| alt len | 423,347 | near floor; mixing gains only ~1.7–1.9 KB |
| alt SNP | 799,734 | ref-only context gains ~5.5 KB |
| alt ps | 6,161 | not optimized |
| alt mid | 366,030 | 1.62M mid bases; big relative gain but small absolute bytes |

Key bounds:

- **Start** = 6,839,136 B = 9.342 bits/line. Best mixing floor: bucket ~3.016 bits/line +
  extra ~6.273 bits/line = ~9.289 bits/line, about 6,800 KB total, so at most ~39 KB gain.
- **DNA + lengths** = 3,875,357 B (ref len 490,090 + ref base 1,789,995 + alt len 423,347 +
  alt SNP 799,734 + alt ps 6,161 + alt mid 366,030). Realistic model floor ~3.73 MB, at
  most ~140 KB gain.
- **Block resets**: 32 -> 64 MiB saves 9,468 B on GIAB (5 -> 3 blocks, ~4,922 B/reset) and
  ~30 KB on pileup (7 blocks). 128 MiB is not allowed: `ontzip.container.MAX_BLOCK_SIZE =
  67_108_864`, `parse_block_size` rejects > 64 MiB, and tests assert the 64 MiB limit.
- **Total realistic maximum**: ~200 KB (~1.86%) from this model direction, below the 322 KB
  (3.0%) target. The prototype's 153 KB at equal block size is already ~77% of that bound.

GIAB facts used: 5,856,769 lines, 5 columns (chrom, start, end, ref, alt), 22 chroms, raw
166,794,900 B; `end == start + len(ref)` always; max ref len 3,452, max alt len 3,731;
ref has 32 alleles containing N (none single-base); alt has no N; max start bucket 26.

## Prototype design (`src/codec.blood` in this package)

Standalone experiment package (`namespace bed_codec.codec`), format version 3, with the v2
decoder retained:

- Container version accepts 2 and 3; `decode_block` dispatches on `comp[4]` (2 -> v2,
  3 -> v3); `decode_block_v2` and `decode_container` v2 path kept. Legacy v1 is not in this
  standalone package; a root port must also keep the root `legacy_v1` branch.
- Dependency order for GIAB-like blocks becomes `[chrom, ref DNA, alt DNA, start, end]` so
  start and alt/ref models can use the newly decoded DNA context.
- **Start bucket**: 5-bit tree (values 0..30 + escape 31 + 6 raw bits for bucket >= 31);
  top bit single model 0, lower 4 bits 6-model fixed-point logistic mixer with contexts
  `{11, 7, 12, 4, 0, 28}` (model 28 = `((p1c*16+em)*8+plb)*4+typ`, 16,384 contexts).
  Start extra context `(bucket, i, ema16)`; start state carries `hist4..hist7`, `hist_n8`
  and history shifts.
- **Ref base**: rich blocks use raw 2 bits for SNP (`n == 1`) when no single-base N exists
  in the column (flags2 bit 1); otherwise v2 single model. Multi-base alleles use a 4-model
  mixer: v2 exact context (186,624), `h5m64` (65,536), order-8 match model (2^18 u16 table,
  confidence cap 7, 192), `o8h64` (65,536). Match table updates per base; match confidence
  resets per allele; SNP alleles skip the match/mixer evaluation.
- **Alt SNP**: rich blocks use ref-only context `ref_code` (0..4) with base tree 2 bits when
  no N in column else 3 bits; v2 model otherwise.
- **Alt mid**: 5-model mixer `{h5m64, match61, h6m64, h8m64, p2}` with table sizes
  65,536 / 2,304 / 65,536 / 65,536 / 432; code bits 2 if no N else 3. p/s trees unchanged.
- **Lengths**: ref len 4-bit tree + escape 15 + 6 raw bits for long alleles; alt len 4-bit
  tree; non-rich columns keep v2 6-bit trees.
- **MixTree**: fixed-point logistic mixing with 4,096-entry `ln`/`exp` stretch/squash
  tables; per-node i32 weights initialized to `65536/nm`, update
  `inc = ((err * st) * lrnum) >> 14`, clamp +/-524,288; start mixer `lrnum = 3`.
- `flags2` byte per column in the v3 block header (currently written for all columns;
  production would restrict it to DNA columns).

## Results: round-trip and legacy decode

All 7 BED files round-trip byte-identically through the v3 prototype encoder/decoder
(64 MiB blocks; gz inputs decompressed and compared on raw BED bytes):

| File | v3 bytes | Raw SHA-256 (decoded == original) | Match |
|---|---:|---|---|
| `giab_hg001_happy.bed` | 10,582,699 | `8ec49d7aaec8f668ad3a9e36fe2cb5ccbdded93ad207b6b7c7f3912cdc23a227` | yes |
| `human_GRCh38_trf.bed` | 963,067 | `729cbb38bff84534070033db1ae004b6368f6856eef12dd7ce93e8ee55f37407` | yes |
| `hg001_calls.bed` | 968 | `85907129b4936a3bf8252f7e08ebe628a61ff840604800b821b55d9636751371` | yes |
| `hg002_benchmark_v4.2.1.bed` | 1,214,451 | `fba9a57c36ec88e5d14ea3e259c8866c7935f4998d3ec0fa2d6c3962da5b5575` | yes |
| `hg002_sv_tier1_v0.6.bed` | 119,528 | `a9bf43a242e74d403cf78f158dbf5b657b5aa5b4961fbba7218bbfe54072d82c` | yes |
| `hg002_benchmark_v4.1_draft.bed.gz` (raw) | 1,213,938 | `87a06d48b492966be08da126a3f5a6fcaf1de73c56c5bdd52c20d5cf1349a4f6` | yes |
| `chrom_acc_pba15156_pileup_A0.bed.gz` (raw) | 7,104,086 | `acff2922d6800980a51d68353fdd941042df7af10d75cb776f39b64e6c3fec1b` | yes |

Legacy v2 decode verified with the v3 binary:

- `/tmp/full_v2.bedz` (GIAB, v2 64 MiB 3-block container, 10,736,083 B) -> decoded
  SHA-256 `8ec49d7a...` matches original.
- `/tmp/2m_v2.bedz` (v2 2M subset) -> decoded SHA-256 `7bf207ee...` matches original.

Experiment package checks: `blood check` -> `ok: check`; `blood test --timeout 120` ->
`ok listed=0 picked=13 executed=13 passed=13 failed=0 skipped=0 refused=0` (4.1 s).
Root gates were not run because there are no root codec changes.

## Previous-vs-new comparison: compression, speed, RSS, concurrent workload

Host-load caveat: sibling Wave 6 jobs drove load average to **113.31** earlier in the run
(observed processes at 440%, 242%, 156%, 82%, 80% CPU). Timings under that load are noisy
and absolute wall times are inflated. The final full-file numbers below were re-run at
12:24–12:25 when load average was **27.91** (1 min) / 80.99 (5 min) / 91.92 (15 min), still
with sibling jobs running. `/usr/bin/time -l` gives wall/user/sys and max RSS; instruction
and cycle counters were not captured. Relative ratios and RSS are the useful comparisons;
decode is consistently ~1.8–2.0x slower, so the <= 1.5x constraint fails regardless of load.

### Compression ratio (GIAB)

| Metric | BEDZ v2 | BEDZ v3r | Delta |
|---|---:|---:|---:|
| 64 MiB BEDZ container | 10,736,083 B | 10,582,699 B | -153,384 B (-1.429%) |
| Root-equivalent container | 10,736,262 B | 10,582,878 B (est.) | -153,384 B (-1.429%) |
| vs root default 32 MiB (10,745,826 B) | — | 10,582,878 B (est.) | -162,948 B (-1.516%) |
| Compression ratio raw/v3 (166,794,900 B raw) | 15.54x | 15.76x | +0.22x |
| Target 10,423,451 B | — | — | 159,427 B above target |

### Isolated full-GIAB encode/decode (64 MiB blocks, load ~28)

| Operation | v2 wall / user / max RSS | v3r wall / user / max RSS | Ratio (wall / user / RSS) |
|---|---|---|---|
| Encode | 4.85 s / 3.40 s / 613,761,024 B | 7.20 s / 4.70 s / 621,199,360 B | 1.48x / 1.38x / +1.2% |
| Decode | 4.04 s / 2.33 s / 374,751,232 B | 7.29 s / 4.35 s / 393,297,920 B | 1.80x / 1.87x / +4.9% |

Earlier full-run bench under load 113 gave consistent or worse ratios: v2 bench user
5.35–6.91 s vs v3r/v3q 10.3–12.4 s (~1.5–2.0x); alternating encode-only v2 user 4.32/3.52 s
vs v3r 4.96/6.77 s (1.41–1.92x); alternating decode-only v2 user 2.65/3.24 s vs v3r
5.52/5.74 s (~2.0x). Peak RSS in that run was v2 786,644,992 B and v3q 705,298,432 B
(different measurement path/load); the controlled full-file `enc`/`dec` runs above are the
apples-to-apples RSS comparison.

### Concurrent workload (two simultaneous processes on 1M-line GIAB subset, 28,703,241 B raw, load ~28)

| Pair | v2 wall / user / max RSS | v3r wall / user / max RSS | Ratio (wall / user / RSS) |
|---|---|---|---|
| Two concurrent encodes | 0.73 s / 0.52 s / 92,717,056 B | 1.05 s / 0.81 s / 103,514,112 B | 1.44x / 1.56x / +11.6% |
| Two concurrent decodes | 0.52 s / 0.38 s / 66,600,960 B | 0.97 s / 0.72 s / 82,362,368 B | 1.87x / 1.89x / +23.7% |

On the same 1M subset the v3 container is 1,721,141 B vs v2 1,746,800 B (-25,659 B,
-1.469%), and both decode byte-identically to the subset.

## Rejected experiments (C/Python simulations on GIAB)

All gains are bytes saved vs BEDZ v2 on a single-block-equivalent basis unless noted.

### Start bucket (v2 2,243,459 B)

- Single rich context tweaks: all worse than v2. Grid search best `ema6+al15` +5,011 B
  (262k contexts, memory-heavy); `ema6` +1,736 B; `al7` +3,164 B.
- Logistic mixing (per-node fixed-point): 9 models `{11,7,12,4,14,15,0,1,23}` full tables
  +37,365 B; half tables +36,220 B; quarter tables +35,402 B; 8 models
  `{11,7,12,4,14,15,0,23}` +36,988 B; 8 with model 28 +37,481 B; 7
  `{11,7,12,4,14,0,23}` +34,365 B; 6 `{11,7,12,4,0,23}` +33,006 B; 6 with model 28
  `{11,7,12,4,0,28}` +34,086 B; 5 `{11,7,12,0,23}` +30,797 B; 4 `{11,7,0,23}` +28,040 B;
  15-model +35,314 B; `lr 0.004` slightly better (+100–300 B). Model 28
  (`p1c` instead of `p1s`) beats model 23 by ~1,080 B.
- Per-bit skipping losses: skip bit 0 -4,682 B, bit 1 -8,541 B, bit 2 -9,753 B, bit 3
  -7,995 B; not worth the speed trade.

### Start extra (v2 4,595,677 B)

- Static `H(extra|bucket)` = 6.2795 bits/line vs v2 effective 6.2774 bits/line; raw extra
  bits 7.3173 bits/line. Mixing gains only ~3.8–4.0 KB at high evaluation cost.
- Single context `id1 = (bucket,i,ema16)` +1,122 B; `id7` mean8 +994 B. A Blood
  implementation of `ema16` measured only ~10 B on 1M subset (~60 B full) vs v2 extra mode
  2, so effectively negligible.

### Lengths (ref len 490,090 B, alt len 423,347 B)

- Mixing 5–7 models gains only 1.7–1.9 KB at large evaluation cost; single-context tweaks
  worse (ref `id1` -26 B, alt `id1` -19 B). Both near floor; prototype only added escape
  coding for long alleles.

### Ref base (v2 1,789,995 B)

- v2 + match60: +13,313 B (all alleles) / +13,115 B (multi-base only).
- v2 + h5m64 + match60: +17,704 / +17,496 B.
- + o8h64(44): +21,643 / +21,445 B; + period(7): +21,774 / +21,593 B.
- Match model: hash last 8 bases, table 2^18 u16, predicted base + confidence cap 7;
  order 8 best. Restricting mixing to multi-base alleles loses only ~200–300 B and saves
  SNP evaluations (adopted in prototype).

### Alt SNP (v2 799,734 B)

- Ref-only context (5 contexts) = 794,243 B -> +5,492 B; count limit 1,024 best; captures
  local drift.

### Alt mid (v2 366,030 B)

- Single `h5m64` +77,690 B; `match61` alone +42,785 B; `h5m64+match61` +86,444 B;
  3-model `h5m64+match61o8(256k,c7)+h6m64` +90,211 B; 4-model +h8m64 +92,957 B; 7/8-model
  +93,553/+93,565 B; 5-model `{h5m,match61,h6m,h8m,p2}` ~93.1–93.5 KB (adopted).

### Not optimized

- `ps` trees 6,161 B and chrom 2,899 B; block-size 128 MiB disallowed by root limit/tests.

## Why not land, and next steps

1. **Target miss**: 1.43% at equal block size (1.52% vs default baseline) is half the 3.0%
   target and below the ~1.86% theoretical ceiling for this approach.
2. **Speed regression**: decode is 1.80–1.87x slower isolated and 1.87–1.89x slower
   concurrent, violating <= 1.5x; encode is 1.38–1.56x depending on mode. The 6-model start
   mixer plus DNA mixers/match tables add per-bit work that cannot be recovered without
   dropping most of the gain.
3. **Other files**: prototype adds 3–126 B header overhead (`flags2` on all columns). Fixing
   that would be required for "no regression", but does not change the ratio/speed verdict.
4. To approach 3%, a different source of information is needed: reference-genome/context
   prediction of ref/alt bases, cross-block or whole-file model reuse to cut reset cost,
   and/or a cheaper way to mix start extra bits; none were in scope for this time-boxed
   experiment.

Reproduce:

```bash
cd experiments/bedz3
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$HOME/.homebrew/bin:$PATH"
blood check
blood test --timeout 120
blood build -o /tmp/bed3_v3r_encdec
# encode/decode (stdin/stdout; arg 0 = enc|dec|bench, arg 1 = block size)
/tmp/bed3_v3r_encdec enc 67108864 < ../../corpora/wave4/bed/giab_hg001_happy.bed > /tmp/giab.bedz
/tmp/bed3_v3r_encdec dec < /tmp/giab.bedz | shasum -a 256
```

C/Python floor and mixing scripts are in `scripts/` (`sim_giab.c`, `start_sim.c`,
`mix_bucket*.c`, `mix_extra.c`, `mix_base*.c`, `mix_match*.c`, `mix_len.c`, `sim_dna.c`,
`cost_tab.h`, and the `*.py` entropy/feature scripts). Temporary containers/binaries were
removed after measurement.
