# Track W3-P1 — performance/SIMD push (SCM2, FQZ4 v2, BAMZ)

Thread: `experiment` — completed 2026-12-27 04:00Z. No commits; all changes are in the working tree of `~/ontzip`. `build/ontzip` rebuilt at 03:52Z from the current tree.

## Outcome

**BAMZ decode target met; SCM2 and FQZ4 v2 targets not met (honest gaps below).** All three changes are integrated in root, round-trip SHA-verified on the four corpora, and all root gates pass.

| Target | Result | Status |
|---|---|---|
| BAMZ decode >200 MB/s 1T | **227 MB/s user / 222 MB/s real** (1.68/1.72 s), 4T **570 MB/s** (0.67 s) | **MET** |
| SCM2 decode >300 MB/s 1T (>500 4T) | **209 MB/s user / 203 MB/s real** 64M blocks (0.66/0.68 s); 152/150 MB/s 8M blocks; 4T 384 MB/s (8M, 16 blocks) | **NOT met** |
| FQZ4 v2 decode >150 MB/s 1T | **110.6 MB/s user / 109.6 real** gm24631 32M; **133.8/132.8 MB/s** zymo 32M | **NOT met** |

### 1. BAMZ v1 rANS — shipped, target met (`src/bam/codec.blood`, `src/bam/rans.blood`)

- New `METHOD_RANS = 3` for QUAL and SEQ; old `METHOD_RANGE` decode kept (old `tumor.ontz` 107,038,839 B and `normal_noref.ontz` still decode with matching SHA).
- QUAL: order-1 static rANS, 128 contexts × 128 symbols, prec=10 (512 KB slot table), 4 interleaved chunks, flat prev chain, 42-byte header + 32,768-byte u16 freq table + has_q bitset + 4 streams. SEQ: model B context = rcode*5 + prev1 (25 ctx × 5 sym), prec=10, 4 interleaved chunks, flat prev1 chain, 292-byte header + 4 streams; decoder builds `rcode_arr` from ref/cigar then 4-way decode; escapes replaced in qbuf; `all_hq` fast path. `build_md` optimized (AUX 22 → 12 ms/block).
- Two bugs found by `tests/bam_tests.blood` and fixed: SEQ slot-table mask `0x1FFFF` → `0x7FFF` (SEQ table is 32×1024); encoder escape put order — nibble must be put before the symbol so the decoder decodes the symbol first and then the uniform nibble (previously only zero-N-base files round-tripped). `blood test tests/bam_tests.blood` → **13/13 passed**.
- **Size trade-off**: `demo_tumor.bam --ref` **109,754,801 B** (3.9112 b/base) vs old range 107,038,839 B (3.8144) = **+2.54%**; `demo_normal.bam --ref` 48,523,856 vs 47,425,190 (+2.32%); no-ref 52,358,745 vs 51,427,738 (+1.81%). SHA-256 identical on all.
- **Speed** (`demo_tumor.bam`, 382,070,490 B raw, 224,492,945 bases, 14,990 records, 12 blocks, `--ref chr20.fna`): dec 1T **1.68 s user / 1.72 s real = 227 / 222 MB/s** (codec-only profile 26.3B insns, 6.78B cycles; old bench 22.0 MB/s ≈ 10x); dec 4T **0.67 s real = 570 MB/s**; enc 1T 7.36 s user / 7.43 s real = 51.9 / 51.4 MB/s; enc 4T 2.55 s real = 149.8 MB/s. Peak RSS: enc 1T 451 MB, enc 4T 792 MB, dec 1T 313 MB, dec 4T 841 MB.

### 2. SCM2 v6 kernel — shipped, target not met (`src/signal/scm2.blood`)

- Ported v6 4-lane SIMD kernel from `experiments/perf-w3/src/scm2.blood`: precomputed lvb thresholds (`s2_thr`), `ctx_base_v` incremental context base, hoisted 8-byte extra-bit loads with one max check, branchless 2-byte renorm, `store_u16_le_slice` stores, guard counters in the slow symbol search. Bitstream unchanged.
- **Guard bug fixed**: `n_reads > comp.len()/54` → `raw_len/54` in `decode_into` (same bug W3-S1 fixed in SCM3).
- **Speed** (`signal_subset.ontr`, 138,208,120 B, 69,097,518 samples):
  - 64M blocks (2 blocks, 56,092,001 B = 6.4942 b/sample): dec 1T **0.66 s user / 0.68 s real = 209 / 203 MB/s** vs old kernel 0.74/0.77 s = 187/180 MB/s (+12% user); dec 4T 203 MB/s (only 2 blocks → no scaling); enc 1T 5.41 s user = 25.5 MB/s; enc 4T same (2 blocks); RSS enc 142 MB, dec 208 MB.
  - 8M blocks (16 blocks, 56,559,437 B = 6.5483 b/sample): dec 1T **0.91/0.92 s = 152/150 MB/s**; dec 4T **0.36 s = 384 MB/s**; enc 1T 25.0 MB/s, enc 4T 48.0 MB/s (2.88 s); RSS enc 33/77 MB, dec 41/87 MB.
  - SHA-256 raw = decoded `b647f6ca…` for both block sizes.
- Gap: loop is ~658 instructions per 4 samples (register spills of st/p/bp, `fmov` lane extracts, 8-way unrolled branchy symbol search). 300 MB/s needs a structural rewrite, not micro-tweaks (rejected: inline slow lookup, p+bp packing, ctx mask removal, sub-slice store, clut_fc u32/shift2/shift3, w_v clamp, lvb tree, --no-hoist, per-lane by).

### 3. FQZ4 v2 seq optimization — shipped, target not met (`src/fastq/cm_v2_seq.blood`)

- Ported experiment match-model bookkeeping: removed `prev_hl`/`prev_fp`/`has_prev`, store `(hl << 34) | (sym << 32) | hctx_old` at `prev_h & (tlen-1)`, `v2_MBUCKET` table, hoisted `hlen`/`tlen` masks. **Bitstream changed slightly** (not compatible with pre-change v2 streams; v1 decode path untouched): gm24631 32M 86,705,711 vs 86,705,712 B (-1 B); zymo 32M 185,447,162 vs 185,447,570 (-408 B). Round-trip SHA matches.
- In-memory gm32.fastq bench (`experiments/perf-w3`, 4 blocks): dec 356 → 316 ms (94.4 → 106.3 MB/s), seq 191–233 → 166–178 ms, same compressed size.
- **CLI 32M blocks** (8 blocks gm, 22 blocks zymo; default 8M blocks route to OVL/FQZ3 due to `OVL_THRESHOLD = 16 MiB`, so 32M is the FQZ4 v2 streaming path):
  - `gm24631_271.fastq.gz` (raw 246,637,171 B, 123,012,560 bases): 86,705,711 B = 5.6388 b/base; dec 1T **2.23 s user / 2.25 s real = 110.6 / 109.6 MB/s**; dec 4T 111 MB/s (inflight=1 for >8M blocks → no scaling); enc 1T 8.63/9.07 s = 28.6/27.2 MB/s; enc 4T same; RSS enc 243 MB, dec 155 MB.
  - `zymo_gut_200k.fastq.gz` (raw 711,760,223 B, 317,695,885 bases): 185,447,162 B = 4.6698 b/base; dec 1T **5.32 s user / 5.36 s real = 133.8 / 132.8 MB/s**; dec 4T 132 MB/s; enc 1T 21.99/23.81 s = 32.4/29.9 MB/s; enc 4T 31.5 MB/s; RSS enc 161 MB, dec 98 MB.
- Gap: qual decode (157 ms of 316 ms on gm32) not optimized — 3-deep dependent table loads (`idx4`→`coarse`→`packed`) + branchy scan; needs a separate design.

### Gates (04:00Z, current tree)

- `blood check` → `ok: check`.
- `blood lint` → **0 findings in my files**; 13 remaining in `src/fastq/cons_*.blood` (A1's files).
- `blood test` → **180/180 passed, 0 failed** (the 6 `verify_container_tests.blood` codec-7 failures from W3-B1's `CODEC_BAM2=7` were fixed by W3-B1 after a heads-up).
- `blood build -o build/ontzip` → ok; `./build/ontzip selftest` → **10/10 passed**.
- `blood test tests/bam_tests.blood tests/fastq_cm_tests.blood tests/fastq_tests.blood tests/signal_tests.blood tests/signal_speed_tests.blood` → 48/48 + 22/22 passed.
- Workspace `du -sh ~/ontzip` → 3.4 GB (<= 4.8 GB).

### Files

- Modified/added in root (all untracked, no commits): `src/bam/codec.blood`, `src/bam/rans.blood`, `src/signal/scm2.blood`, `src/fastq/cm_v2_seq.blood`, `experiments/perf-w3/` (experiment package), rebuilt `build/ontzip` (3,287,779 B).
- Handoff: `docs/reports/` (`README.md`, `analysis/experiments.md`, `logs/final_bench.txt`, `logs/final_bench2.txt`, `logs/lint_final.txt`).

### Exact commands (final measurements)

```
cd ~/ontzip
./build/ontzip enc --threads 1 --codec signal-scm2 --block-size 67108864 corpora/signal_subset.ontr /tmp/w3/f_sig64.ontz
./build/ontzip dec --threads 1 /tmp/w3/f_sig64.ontz /dev/null
./build/ontzip enc --threads 1 --codec signal-scm2 --block-size 8388608 corpora/signal_subset.ontr /tmp/w3/f_sig8.ontz
./build/ontzip dec --threads 4 /tmp/w3/f_sig8.ontz /dev/null
bgzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip enc --threads 1 --codec fastq --block-size 32M - /tmp/w3/f_gm_32M.ontz
./build/ontzip dec --threads 1 /tmp/w3/f_gm_32M.ontz /dev/null
bgzip -dc corpora/wave2/zymo_gut_200k.fastq.gz | ./build/ontzip enc --threads 1 --codec fastq --block-size 32M - /tmp/w3/f_zymo_32M.ontz
./build/ontzip dec --threads 1 /tmp/w3/f_zymo_32M.ontz /dev/null
./build/ontzip enc --threads 1 --codec bam --ref corpora/wave2/chr20.fna corpora/wave2/demo_tumor.bam /tmp/w3/f_tumor.ontz
./build/ontzip dec --threads 1 --ref corpora/wave2/chr20.fna /tmp/w3/f_tumor.ontz /dev/null
```
Round-trip SHA-256 verified equal for all four corpora (raw SHAs: signal `b647f6ca…`, gm `417e1b94…`, zymo `4fb5bda6…`, tumor `a1258890…`).

## PR

None. No commits, no pull requests (per brief and CREW.md).

## Needs

Nothing blocking. Optional maintainer decisions:
- SCM2 >300 MB/s 1T: a C/NEON FFI kernel would likely reach it but conflicts with "ONTZ in Blood" — needs a call. Pure-Blood rewrite (2-lane kernel / fewer live state regs) is the alternative.
- FQZ4 v2 >150 MB/s 1T: needs a qual-decode rewrite (flatten dependent loads / SIMD across 4 chunks).
- Decode inflight is 1 for blocks >8 MiB, so 4T does not scale for 32M-block FQZ4 v2 or 64M-block SCM2; raising it would trade RSS for 4T speed.

## Cost

~1.5 h of this thread's remaining budget (02:30–04:00Z) on BAMZ rANS debugging/tests, SCM2 v6 port, FQZ4 seq port, final benchmarks and gates. No cloud spend.

## Lesson

- rANS escape symbols need the encoder to put the side-channel (nibble) **before** the symbol so the decoder can decode the symbol first and then the side channel; a zero-N corpus hides the bug completely — test with N bases and past-ref-end reads.
- Slot-table masks must match the padded context count (QUAL 128×1024 = 0x1FFFF, SEQ 32×1024 = 0x7FFF); a too-large mask is harmless for valid data but traps on corrupt payloads.
- SCM2's 4-lane kernel is register-pressure bound (~658 insns/4 samples, state spilled to stack); micro-tweaks gave +12%, but >300 MB/s needs fewer live state registers or a native kernel.
- FQZ4 v2's seq match-model bookkeeping change is a strict win (faster and slightly smaller) but changes the v2 bitstream at read boundaries — fine for the new uncommitted v2 codec, not compatible with pre-change v2 streams.
- FQZ4 v2 32M-block decode runs with inflight=1, so 4T equals 1T by design; 8M blocks route to OVL/FQZ3 (`OVL_THRESHOLD = 16 MiB`), so 32M is the real FQZ4 v2 streaming path.
