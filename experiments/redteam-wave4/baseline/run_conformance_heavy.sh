#!/bin/sh
# Run the four heavy conformance experiments one corpus at a time so each
# results.json write persists completed entries. Waits for chunk A first.
PY="$HOME/.local/ontzip-venv/bin/python"
cd "$(dirname "$0")/../../.." || exit 1
OUT=experiments/redteam-wave4/baseline/conformance
WORK="${WORK:-/tmp/redteam-wave4/conformance-work}"
LOG=experiments/redteam-wave4/baseline/conformance_chunkB.log
while pgrep -f "conformance.py.*--experiment fq-cm" >/dev/null 2>&1; do sleep 10; done
echo "=== start $(date -u +%Y-%m-%dT%H:%M:%SZ) ===" >> "$LOG"
for spec in \
  "integrated-cli-fastq-cons-1t fastq" \
  "integrated-cli-fastq-cons-1t fastq_zymo" \
  "integrated-cli-fastq-cons-1t fastq_16s" \
  "integrated-cli-fastq-cons-4t fastq" \
  "integrated-cli-fastq-cons-4t fastq_zymo" \
  "integrated-cli-fastq-cons-4t fastq_16s" \
  "integrated-cli-bam2-4t bam" \
  "integrated-cli-bam2-4t bam_normal" \
  "integrated-cli-bam2-4t bam_demo" \
  "integrated-cli-bam2-ref-4t bam" \
  "integrated-cli-bam2-ref-4t bam_normal" \
  "integrated-cli-bam2-ref-4t bam_demo" ; do
  set -- $spec
  echo "=== $(date -u +%Y-%m-%dT%H:%M:%SZ) run $1 $2 ===" >> "$LOG"
  "$PY" -u tools/conformance.py --project "$PWD" \
    --experiment "$1" --corpus "$2" --wave2 --timeout 1800 \
    --out-dir "$OUT" --work-dir "$WORK" >> "$LOG" 2>&1
  echo "=== $(date -u +%Y-%m-%dT%H:%M:%SZ) rc=$? $1 $2 ===" >> "$LOG"
done
echo "=== ALL DONE $(date -u +%Y-%m-%dT%H:%M:%SZ) ===" >> "$LOG"
