#!/usr/bin/env bash
# Red-team fuzz FQZR containers, payloads, FASTQ and reference mutations.
set -euo pipefail
cd "$(dirname "$0")/../../.."
python3 experiments/redteam/tools/fuzz_ref.py --bin build/ontzip --out experiments/fq-ref/results/fuzz_ref.json "$@"
