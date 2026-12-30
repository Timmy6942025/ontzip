#!/usr/bin/env bash
# Rebuild the tiny synthetic reference/BAM/CRAM fixture used for fast round-trip
# and old-reader tests (samtools 1.25 + htslib 1.25).
set -euo pipefail
export PATH="$HOME/.homebrew/bin:$PATH"
OUT="${1:-/tmp/ontc-cram-recipe-tiny}"
mkdir -p "$OUT"
cd "$OUT"
python3 - <<'PY'
import random
random.seed(7)
seq = ''.join(random.choice('ACGT') for _ in range(5000))
with open('tiny.fa', 'w') as f:
    f.write('>tiny\n')
    for i in range(0, len(seq), 60):
        f.write(seq[i:i+60] + '\n')
with open('tiny.sam', 'w') as f:
    f.write('@HD\tVN:1.6\tSO:coordinate\n@SQ\tSN:tiny\tLN:5000\n')
    for i in range(20):
        pos = 100 + i * 150
        s = seq[pos-1:pos-1+80]
        q = ''.join(chr(33 + ((j * 7 + i) % 40)) for j in range(80))
        f.write(f'r{i}\t0\ttiny\t{pos}\t60\t80M\t*\t0\t0\t{s}\t{q}\tNM:i:0\n')
PY
samtools view -b -o tiny.bam tiny.sam
samtools view -C -T tiny.fa --output-fmt-option version=3.1 -@ 1 -o tiny.cram tiny.bam
printf '%s/tiny.fa\tref\ttiny.fa\t-\t-\n%s/tiny.bam\tbest\ttiny.fa\t-\t-\n%s/tiny.cram\tbest\ttiny.fa\t-\t-\n' "$OUT" "$OUT" "$OUT" > manifest.tsv
sha256sum tiny.fa tiny.bam tiny.cram
