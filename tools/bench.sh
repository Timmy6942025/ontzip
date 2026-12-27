#!/usr/bin/env bash
# ONTZ reproducible benchmark harness wrapper.
#
# Usage:
#   tools/bench.sh baselines --verify
#   tools/bench.sh baselines --only wave2 --timeout 7200   # Wave 2: FASTQ/BAM/CRAM/POD5
#   tools/bench.sh baselines --only fastq_zymo|fastq_16s|bam|pod5
#   tools/bench.sh run --name my-codec --corpus signal \
#       --enc 'build/mycodec enc -t {threads}' --dec 'build/mycodec dec -t {threads}'
#   tools/bench.sh run --name my-codec --corpus fastq_zymo \
#       --enc 'build/mycodec enc -t {threads}' --dec 'build/mycodec dec -t {threads}'
#   tools/bench.sh native --name ontzip-signal --corpus signal \
#       --cmd 'build/ontzip bench --codec signal --threads {threads} {input}'
#   tools/bench.sh scan --run
#   tools/bench.sh leaderboard
#
# Wave 2 corpora: fastq_zymo, fastq_16s, bam_tumor, bam_normal, bam_demo,
# pod5_plasmid, pod5_chrom (see CORPORA in tools/bench.py).
#
# Uses the project venv Python (pod5, numpy, zstandard) when available, else
# python3.  Override with ONTZIP_PYTHON=/path/to/python.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PY="${ONTZIP_PYTHON:-$HOME/.local/ontzip-venv/bin/python}"
if [ ! -x "$PY" ]; then
  PY="$(command -v python3)"
fi

exec "$PY" "$ROOT/tools/bench.py" --root "$ROOT" "$@"
