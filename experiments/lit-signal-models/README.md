# lit-signal-models — corpus-level shared tables, online adaptation, SSE/APM, read clustering

Literature prototype for the ONTZ signal codec (SCM2 model). Tests whether table overhead and
stream bits at 8 MiB blocks can be improved by:

1. one global table shared across all blocks (corpus-level model sharing),
2. a global prior + online adaptation per block,
3. PAQ-style SSE/APM calibration of the static symbol probabilities,
4. read-clustered tables (sq / mean / stdq / cfg),
5. cross-block table delta coding.

## Files

- `sig_models.c` — exact SCM2 predictor/context/symbolization (1080 contexts, 144 symbols,
  per-read cfg selection, 13-bit rANS cost Q8, extra bits) with per-block static, global static,
  global+adapt (P = 0, 8192, 32768, 131072, 524288), and APM (32/64 bins, rates 1/32, 1/64).
- `sig_clusters.c` — same model with read clusterings (sq_q4/q8, sqmean_q8/q16, cfg, stdq_q8)
  and cross-block table-delta statistics.
- `common.h`, `s2_consts.h` — copied from `experiments/sig-scm3/analysis/` (ONTR loader, SCM2
  constants) so this experiment is self-contained.

## Build and run

```sh
cd ~/ontzip/experiments/lit-signal-models
clang -O3 -march=native -o sig_models sig_models.c -lm
clang -O3 -march=native -o sig_clusters sig_clusters.c -lm
./sig_models   ~/ontzip/corpora/signal_subset.ontr 4194304
./sig_models   ~/ontzip/corpora/wave2/plasmid_subset.ontr 4194304
./sig_clusters ~/ontzip/corpora/signal_subset.ontr 4194304
./sig_clusters ~/ontzip/corpora/wave2/plasmid_subset.ontr 4194304
```

## Results

See `results.md` (exact outputs) and `docs/RESEARCH.md` §H1. Headline:

- `signal_subset` (16 blocks): per-block static 6.47061 b/s (447,101,331 B stream, 16 tables);
  global static 6.48343 b/s (447,987,334 B, 1 table); global+adapt 6.48485–6.49426; APM
  6.50895–6.55304; clusters 6.46990–6.48144. Global saves ~120 KB net (−0.21%) on homogeneous
  chrom, still worse than SCM3 64M (56,092,001 B) and SCM1 (56,071,332 B).
- `plasmid_subset` (20 blocks): per-block static 6.29534 b/s (919,763,015 B, 20 tables); global
  static 6.39292 b/s (+14.26 MB stream, saves ~0.42 MB tables → net +13.8 MB worse); global+adapt
  6.36769–6.37257; APM 6.35924–6.41819; clusters 6.31714–6.37390. Per-block tables win decisively.
- Table delta: nonzero delta entries (38.8%/39.6%) exceed nonzero full entries (28.4%/21.5%);
  projected delta table is larger than the full table (51.2 vs 44.6 KB/block on signal_subset;
  58.8 vs 34.6 KB/block on plasmid_subset).

**Verdict:** rejected for general integration; per-block static tables (current SCM2/SCM3) are
near-optimal. Optional shared-table mode only for homogeneous single-run signal (low priority).
