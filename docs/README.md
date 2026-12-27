# ONTZ documentation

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
