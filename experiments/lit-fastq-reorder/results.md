# lit-fastq-reorder results

16 MiB FASTQ slices; permutation cost estimated as n·log2(n)/8 bytes.

| Corpus | Reads | Bases | Raw B | Perm est | DNA zstd-12 orig | DNA first24 | DNA minimizer | FQZ5 orig | FQZ5 first24 | FQZ5 minimizer |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 16S | 7,526 | 8,231,189 | 16,778,470 | 12,114 | 1,453,150 | 1,381,415 (−71,735) | 1,288,468 (−164,682, −11.3%) | 5,150,476 | 5,146,038 (−4,438) | 5,135,930 (−14,546, −0.28%) |
| Zymo | 4,704 | 7,490,793 | 16,777,917 | 7,173 | 576,023 | 566,812 (−9,211) | 505,656 (−70,367, −12.2%) | 4,046,102 | 4,052,845 (+6,743) | 4,044,484 (−1,618, −0.04%) |

Net after permutation cost: 16S FQZ5 minimizer −2,432 B (−0.05%); zymo FQZ5 minimizer +5,555 B
(worse). FQZ5's SMix match model + context mixing already captures the redundancy that reordering
exposes to zstd. Rejected for FQZ5 integration.
