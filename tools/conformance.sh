#!/usr/bin/env bash
# ONTZ codec conformance + leaderboard runner (Wave 1 + Wave 2).
#
# Usage:
#   tools/conformance.sh --all                 # test every experiments/*/ codec + integrated
#   tools/conformance.sh --experiment sig-cm   # test one experiment
#   tools/conformance.sh --list                # show discovered adapters
#   tools/conformance.sh --selftest            # validate the runner itself
#   tools/conformance.sh --all --wave2         # also run integrated codecs on Wave 2 corpora
#   tools/conformance.sh --experiment integrated-cli-bam-4t --corpus bam,bam_normal,bam_demo
#   tools/conformance.sh --experiment integrated-cli-pod5-4t --corpus pod5,pod5_wave1
#   tools/conformance.sh --experiment integrated-cli-ref-fastq-4t --corpus ref,ref_gm
#
# Corpora (--corpus KEY, repeatable or comma-separated):
#   signal, fastq, fastq_zymo, fastq_16s, pod5, pod5_wave1,
#   bam, bam_normal, bam_demo, ref, ref_normal, ref_demo, ref_gm
#
# Standard bench protocol (stdio-v1):
#   <bench> encode   stdin raw bytes  -> stdout compressed blob
#   <bench> decode   stdin compressed -> stdout exact raw bytes
# Or expose Blood free functions encode_into(raw, mut out) / decode_into(comp, raw_len, mut out);
# the runner generates and builds a harness automatically.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
export PATH="$HOME/.blood/bin:$HOME/.homebrew/bin:$PATH"

PY="$HOME/.local/ontzip-venv/bin/python"
if [[ ! -x "$PY" ]]; then
  PY="$(command -v python3)"
fi

exec "$PY" "$ROOT/tools/conformance.py" --project "$ROOT" "$@"
