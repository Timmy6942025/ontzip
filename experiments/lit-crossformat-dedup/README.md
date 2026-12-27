# lit-crossformat-dedup — chr20.fna vs demo.fasta dedup

Measures exact shared content between `corpora/wave2/chr20.fna` and `corpora/wave2/demo.fasta`
using contig comparison and Gear-hash content-defined chunking (avg 8 KiB, min 2 KiB).

## Files

- `dedup_check.py` — analysis script.
- `results.txt` — captured output.

## Command

```sh
cd ~/ontzip/experiments/lit-crossformat-dedup
~/.local/ontzip-venv/bin/python dedup_check.py
```

## Results

See `results.md`. Headline: chr20 contig (64,444,167 bases) is byte-identical in both files;
CDC dedup saves 64,444,167 B (27.0% of demo.fasta's 238,627,688 B). Adopt as a corpus-level
shared-reference/dedup feature.
