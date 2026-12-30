# ONTZ documentation

Current final build: integrated main `f4d7613` (2026-12-30; Wave 6A FQZ10 + Wave 6B BAMZ v5 +
Wave 6C VCF4 + Wave 6E ONTC v2 + Blood v0.0.26 upgrade + Wave 7A ONTC joint FASTQ+BAM recipe
BFQ1). `build/ontzip` 11,515,395 B sha256 `1378263d…`, `build/ontzip-linux` 11,572,696 B sha256
`019cbbab…`; Wave 6 H2d re-ran the full conformance matrix (64 experiments / 125 entries / 25
corpora, 0 failures, 0 probe failures, 14 skipped, every entry on `1378263d…`) and all
red-team suites (0 serious) fresh on `1378263d…`; legacy conformance 49/49. Current VCF codec:
**VCF4** (2026-12-29; VCF3/VCF2/VCF1 are decode-only legacy). GIAB 32 MiB container
**20,601,834 B** (-2.052% vs VCF3); see SPEC.md §4/§5 and BENCHMARKS.md for the Wave 6C
results. Wave 7A adds the ONTC `bam-fastq` joint recipe (`BFQ1`): demo joint archive
**107,161,847 B** vs 219,998,610 B strongest per-file pair (48.71%); see SPEC.md §5 and
USAGE.md for `corpus create` `bam-fastq`.

Start with the [README](../README.md) for the overview, strongest results, and quick start.

| Document | What it covers |
|---|---|
| [DATASETS.md](DATASETS.md) | Corpus provenance (source URLs), licenses, SHA-256 hashes, download commands, derived corpora, and how to reproduce the benchmarks. |
| [BENCHMARKS.md](BENCHMARKS.md) | Authoritative benchmark tables, baseline comparisons, and entropy/floor analysis. |
| [RESULTS.md](RESULTS.md) | Detailed baseline tables, Wave 1/2/3 codec results, full results table, verification details, and cross-compile notes. |
| [ARCHITECTURE.md](ARCHITECTURE.md) | Container format, codec interfaces, signal/FASTQ/BAM/VCF/POD5/table codec designs, pipeline, memory matrix, error handling. |
| [SPEC.md](SPEC.md) | Mission, corpus, ONTZ v1 format specification, CLI, verification plan, final results and corrections. |
| [EXPERIMENTS.md](EXPERIMENTS.md) | Exhaustive hypothesis ledger with exact bytes, bits/sample, MB/s, rejected ideas, and report summaries. |
| [USAGE.md](USAGE.md) | CLI reference, examples with Linux pipelines, troubleshooting. |
| [CROSSCOMPILE.md](CROSSCOMPILE.md) | Static `x86_64-unknown-linux-musl` build recipe via `zig cc` and vendored zstd. |
| [benchmarks/](benchmarks/) | Generated leaderboards, Wave 2/3 baselines, specialized baselines, verification results. |
| [conformance/](conformance/) | Conformance + red-team leaderboard, `results.json`, and runner notes. |
| [reports/](reports/) | Per-track experiment reports (outcome, numbers, rejected ideas). |
