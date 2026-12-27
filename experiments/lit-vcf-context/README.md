# lit-vcf-context — held-out context analysis for VCF QQ and POS delta

Streams the first 500,000 records of `corpora/wave2/giab_hg001_happy.vcf.gz` (no decompressed
file written), splits 250k train / 250k test, and evaluates held-out cross-entropy of VCF1's
current contexts vs richer contexts for QQ (hi/lo) and POS delta.

## Files

- `vcf_context.py` — analysis script.
- `results.txt` — captured output.

## Command

```sh
cd ~/ontzip/experiments/lit-vcf-context
~/.local/ontzip-venv/bin/python vcf_context.py
```

## Results

See `results.md`. Headline: QQ hi 5.3982 → 5.1549 bits with `qctx+prevhi_b8+BI` (−0.243);
POS delta 6.8775 → 6.5616 bits with `(prevb,region)` (−0.316). Combined ≈ −0.60 bits/variant =
−1.5% of VCF1's 39.248 bits/variant ≈ −0.44 MB on the full 28.73 MB VCF. Promising, small;
Wave 2 candidate.
