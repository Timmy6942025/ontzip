#!/usr/bin/env bash
# ONTZ reproducible benchmark harness wrapper.
#
# Usage:
#   tools/bench.sh baselines --verify
#   tools/bench.sh run --name my-codec --corpus signal \
#       --enc 'build/mycodec enc -t {threads}' --dec 'build/mycodec dec -t {threads}'
#   tools/bench.sh native --name ontzip-signal --corpus signal \
#       --cmd 'build/ontzip bench --codec signal --threads {threads} {input}'
#   tools/bench.sh scan --run
#   tools/bench.sh leaderboard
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
