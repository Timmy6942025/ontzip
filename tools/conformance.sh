#!/usr/bin/env bash
# ONTZ codec conformance + leaderboard runner.
#
# Usage:
#   tools/conformance.sh --all                 # test every experiments/*/ codec
#   tools/conformance.sh --experiment sig-cm   # test one experiment
#   tools/conformance.sh --list                # show discovered adapters
#   tools/conformance.sh --selftest            # validate the runner itself
#
# Standard bench protocol (stdio-v1):
#   <bench> encode   stdin raw bytes  -> stdout compressed blob
#   <bench> decode   stdin compressed -> stdout exact raw bytes
# Or expose Blood free functions encode_into(raw, mut out) / decode_into(comp, raw_len, mut out);
# the runner generates and builds a harness automatically.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
export PATH="$HOME/.blood/bin:$PATH"

PY="$HOME/.local/ontzip-venv/bin/python"
if [[ ! -x "$PY" ]]; then
  PY="$(command -v python3)"
fi

exec "$PY" "$ROOT/tools/conformance.py" --project "$ROOT" "$@"
