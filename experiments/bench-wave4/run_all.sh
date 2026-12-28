#!/usr/bin/env bash
# Reproducible Wave 4 benchmark runner.
# Usage: experiments/bench-wave4/run_all.sh [suite ...]
# Suites: signal pod5 fast5-slow5 random-access vcf-bed bam fastq
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
PY="${ONTZIP_PYTHON:-$HOME/.local/ontzip-venv/bin/python}"
B="$ROOT/experiments/bench-wave4/bench_wave4.py"
mkdir -p "$ROOT/experiments/bench-wave4/results"
LOG="$ROOT/experiments/bench-wave4/results/run.log"
cd "$ROOT"
suites=("$@")
if [ ${#suites[@]} -eq 0 ]; then
  suites=(signal pod5 fast5-slow5 random-access vcf-bed bam fastq)
fi
for s in "${suites[@]}"; do
  echo "=== $(date -u +%FT%TZ) suite $s ===" | tee -a "$LOG"
  if [ "$s" = "random-access" ]; then
    "$PY" "$B" random-access 2>&1 | tee -a "$LOG" | tail -5
  else
    "$PY" "$B" run --suite "$s" 2>&1 | tee -a "$LOG"
  fi
done
echo "=== $(date -u +%FT%TZ) done ===" | tee -a "$LOG"
