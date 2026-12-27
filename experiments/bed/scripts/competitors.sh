#!/bin/bash
# Competitor sizes on the exact BED corpora (streaming, no intermediate files).
export PATH="$HOME/.homebrew/bin:$PATH"
OUT=experiments/bed/results/competitors.txt
: > "$OUT"
for f in \
  corpora/wave4/bed/giab_hg001_happy.bed \
  corpora/wave4/bed/human_GRCh38_trf.bed \
  corpora/wave4/corpus/hg001_calls.bed \
  corpora/wave4/corpus/hg002_benchmark_v4.2.1.bed \
  corpora/wave4/corpus/hg002_sv_tier1_v0.6.bed \
  corpora/wave4/corpus/chrom_acc_pba15156_pileup_A0.bed.gz \
  corpora/wave4/corpus/hg002_benchmark_v4.1_draft.bed.gz; do
  case "$f" in
    *.gz) raw_cmd="gzip -dc" ;;
    *) raw_cmd="cat" ;;
  esac
  raw=$($raw_cmd "$f" | wc -c | tr -d ' ')
  orig=$(stat -f %z "$f")
  gz=$($raw_cmd "$f" | gzip -9 -c | wc -c | tr -d ' ')
  bgz=$($raw_cmd "$f" | bgzip -l 9 -c | wc -c | tr -d ' ')
  z19=$($raw_cmd "$f" | zstd -19 -q -c | wc -c | tr -d ' ')
  echo "$f raw=$raw orig=$orig gzip9=$gz bgzip9=$bgz zstd19=$z19" >> "$OUT"
  echo "$f raw=$raw orig=$orig gzip9=$gz bgzip9=$bgz zstd19=$z19"
done
