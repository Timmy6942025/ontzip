# lit-fastq-reorder — OReO-style minimizer read reordering test

Tests whether sorting reads by canonical minimizer (k=15, w=10) before compression helps
(a) generic zstd-12 on DNA and (b) ONTZ FQZ5 (`--codec fastq-cons`) on full FASTQ.

## Files

- `reorder_test.py` — builds 16 MiB FASTQ slices of `bact_16s_barcode05.fastq` and
  `zymo_gut_200k.fastq.gz` in `/tmp/lit_reorder`, sorts reads by first 24 bases or minimizer,
  measures DNA-only zstd-12 and FQZ5 sizes, and estimates permutation cost as n·log2(n)/8 bytes.
- `results.txt` — captured output.

## Commands

```sh
cd ~/ontzip/experiments/lit-fastq-reorder
~/.local/ontzip-venv/bin/python reorder_test.py
```

## Results

See `results.md`. Headline: DNA zstd-12 improves −11.3% (16S) and −12.2% (zymo) with minimizer
sorting, but FQZ5 only improves −0.28% (16S) and −0.04% (zymo); after permutation cost the net is
−2.4 KB on 16S and +5.6 KB (worse) on zymo. Rejected for FQZ5 integration.
