#!/usr/bin/env bash
# Reproduce reference-guided FASTQ (FQZR) benchmarks and baselines.
set -euo pipefail
export PATH="$HOME/.homebrew/bin:$PATH"
cd "$(dirname "$0")/../../.."
BIN="${BIN:-./build/ontzip}"
REF="corpora/wave2/chr20.fna"
for f in /tmp/demo_normal.fastq /tmp/demo_tumor.fastq /tmp/demo.fastq /tmp/gm.fastq; do
  [ -f "$f" ] || continue
  echo "=== $f ==="
  "$BIN" bench --codec fastq --ref "$REF" --threads 4 "$f"
done
# Reference-free baselines on the same extracted FASTQ files:
#   "$BIN" bench --codec fastq --threads 4 /tmp/demo_normal.fastq
#   "$BIN" bench --codec fastq --block-size 67108864 --threads 4 /tmp/demo_normal.fastq
#   zstd --ultra -22 -T1 -c /tmp/demo_normal.fastq > /tmp/demo_normal.zst
#   gzip -9 -c /tmp/demo_normal.fastq > /tmp/demo_normal.gz
#   ~/.local/ontzip-tools/bin/spring-arm64 -c -i /tmp/demo_normal.fastq -o /tmp/dn.spring -l -t 4 -w /tmp/spring-work
#   ~/.local/ontzip-tools/bin/colord-arm64 compress-ont -q org -p memory -t 4 /tmp/demo_normal.fastq /tmp/dn.colord
