#!/usr/bin/env bash
# Wave 4 red-team harness: Blood oracle gates + all Wave 4 suites.
#
# Usage:
#   tools/run_all.sh                 # full suites
#   tools/run_all.sh --quick         # fast smoke run
#   tools/run_all.sh --with-legacy   # also run experiments/redteam/tools/run_redteam.py
#   tools/run_all.sh --codecs store,signal-fast,fastq
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$HOME/.homebrew/bin:$PATH"
PY="$HOME/.local/ontzip-venv/bin/python"
if [[ ! -x "$PY" ]]; then
  PY="$(command -v python3)"
fi
PKG="$ROOT/experiments/redteam-wave4"

echo "== Blood oracle gates =="
(cd "$PKG" && blood check && blood lint && blood test && blood build -o build/redteam-wave4 && ./build/redteam-wave4 selftest)

echo "== Wave 4 suites =="
exec "$PY" "$PKG/tools/run_wave4.py" --bin "$ROOT/build/ontzip" "$@"
