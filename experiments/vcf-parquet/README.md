# experiments/vcf-parquet — Track R4: VCF + Parquet comparison

Python benchmark harness (pyarrow 22.0.0, zstandard 0.26.0, numpy 2.5.5; no Blood code)
measuring generic Parquet and VCF baselines against ONTZ on identical data.

## Scripts (`scripts/`)

| Script | Purpose |
|---|---|
| `bam_to_parquet.py` | BAM -> Parquet (qname, flag, rname, pos, mapq, cigar, rnext, pnext, tlen, seq, qual, aux); write/memory/read/verify; tuned (dictionary for low-card, DELTA_BINARY_PACKED for pos/pnext/tlen, plain+zstd for text) vs default encoding; `--columns` for columnar splits. |
| `fq_to_parquet.py` | Raw FASTQ -> Parquet (name, seq, qual); write/memory/read/verify. |
| `vcf_to_parquet.py` | VCF -> Parquet (chrom, pos, id, ref, alt, qual, filter, info, format, sample columns; header in schema metadata); write/memory/read/verify. |
| `vcf_columnar.py` | ONTZ-style columnar VCF prototype (lossless over VCF text): chrom dict, POS delta varint, 2-bit/rANS REF/ALT DNA, INFO key patterns + per-key typed columns, BS delta from POS, ANN REF/ALT dedup, RNAMES binary UUID, FORMAT patterns + per-(sample,subfield) typed columns (raw/dict/int/numeric+special). encode/decode/verify/stats. |
| `dna_rans.c` | Order-3 static rANS coder for pure-ACGT DNA streams (`dna_rans enc|dec in out`). |
| `vcf_analyze.py` | Per-column / per-INFO-key / per-FORMAT-subfield byte breakdown of a VCF. |
| `make_vcf_from_bam.py` | `samtools mpileup` + simple pileup SNV caller -> VCFv4.2 on the same BAM (lossy summary demo). |

Build the DNA coder: `clang -O2 -o scripts/dna_rans scripts/dna_rans.c`.

## Results

See `~/.capy/artifacts/captain-ontzip/reports/jam_01MAT8SKA1KXAWTJRG0FW6SETJ.md` and
`~/.capy/artifacts/captain-ontzip/handoffs/jam_01MAT8SKA1KXAWTJRG0FW6SETJ/` for the full
measured tables, exact commands, logs, and `results.json`.
