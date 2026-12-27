# lit-crossformat-dedup results

```
EXACT MATCH chr20 == chr20 (64444167 bases)
chunks 12397 total_bytes 235266715 unique_bytes 170822548 dedup_saved 64444167 shared_demo_chr20 64444167
```

`chr20.fna` contig chr20 = 64,444,167 bases; `demo.fasta` contigs chr6 170,805,979 + chr20
64,444,167 + chrM 16,569 (file 238,627,688 B). CDC over both files: 12,397 chunks, 235,266,715 B
total, 170,822,548 B unique, 64,444,167 B dedup saved (27.0% of demo.fasta's file size; 27.4% of
the two files' sequence bytes). Adopt as a corpus-level shared-reference/dedup feature.
