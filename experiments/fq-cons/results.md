# FQZ5 results (2026-12-27)

All sizes in bytes. Baselines measured on the exact same corpora.

## Full corpora

| Corpus | Raw | gzip -9 | zstd -19 | zstd -22 | SPRING | CoLoRd | FQZ3 | **FQZ5** |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| bact_16s_barcode05.fastq | 1,039,248,644 | 503,139,831 | 401,314,967 | 357,919,194 | 348,765,696 | 310,677,572 | 351,038,892 | **304,824,907** |
| zymo_gut_200k.fastq.gz | 711,760,223 | 273,403,797 | 214,795,549 | 209,193,546 | 207,489,536 (FAIL header) | 183,765,527 | 186,081,966 | **168,120,059** |

FQZ5 16S: 304,824,907 B = 4.757 bits/base, 3.409x raw, 1.88% below CoLoRd,
12.60% below SPRING, 13.16% below FQZ3, 24.04% below zstd -19, 39.42% below gzip -9.
Encode 268.97 s (4T, 3.86 MB/s raw, RSS 1.43 GB); decode 262.61 s (3.96 MB/s, RSS 1.14 GB);
SHA-256 d8ea3349fd58143fa0d6f8047847685d837f7418d6124c0d1c16841558aabffd match.

FQZ5 Zymo: 168,120,059 B = 4.234 bits/base, 4.234x raw, 8.51% below CoLoRd,
18.97% below SPRING, 9.65% below FQZ3, 21.73% below zstd -19, 38.51% below gzip -9.
Encode 149.99 s (4T, 4.75 MB/s raw, RSS 1.16 GB); decode 131.66 s (5.41 MB/s, RSS 1.08 GB);
SHA-256 4fb5bda6856852b4e374a010e70461509ef4538851c3b6bceb1c488453f8a7e2 match.

## 64 MiB slices (single block, local state)

| Slice | FQZ5 | CoLoRd | Delta vs CoLoRd |
|---|---:|---:|---:|
| 16S 64M (`16s_64m.fq`) | 20,037,634 | 21,609,325 | -7.3% |
| Zymo 64M (`zymo_64m.fq`) | 15,958,446 | 17,372,882 | -8.1% |

CoLoRd 64M breakdown: 16S DNA 4,022,766 / qual 17,114,610 / hdr 471,698;
Zymo DNA 1,448,273 / qual 15,261,484 / hdr 662,872.

## Rejected / negative experiments

- Contig + diff coding (`build_contigs` + `polish_dict` + event stream): on 64M
  slices 20.57 MB (16S) / 16.93 MB (Zymo) with support>=2, worse than raw SMix
  (20.14 MB / 16.03 MB) and much slower. Support filtering to >=80 collapsed to one
  contig and raw SMix won; `CONS_RAW_ONLY=true` keeps raw SMix.
- Global dict sampling stride 4 / stride 2 on 256M 16S: 81.80 MB / 81.28 MB vs
  local raw 4x20.14 = 80.55 MB; sampling diluted coverage and increased raw.
- Priming SMix with dict contigs (support 2 / 10): 16S 20.45 MB / 20.36 MB vs
  20.14 MB raw; Zymo 16.90 MB / 16.66 MB vs 16.03 MB raw. Priming hurt.
- Reverse-complement normalization of reads before SMix: 16S 20.18 MB vs 20.16 MB,
  Zymo 16.13 MB vs 16.07 MB; worse.
- Extra SMix contexts order 5/7: 16S 20.15 MB vs 20.14 MB; worse.
- Read sorting by first 24 bases: 16S 20.10 MB vs 20.14 MB (-38 KB) but permutation
  cost ~56 KB/block; not worth it.
- Quality model: extra contexts/order3/APM2/two-layer mixer gave only 0.002-0.003
  bits/qual; frequency-rank mapping hurt (3.9452 vs 3.9108); skip conditioning on
  k/prev_op hurt; dedicated same-quality flag hurt (3.9228 vs 3.9108).
- Reverse-order quality coding helped: 16S 3.9108 -> 3.9003 bits/qual,
  Zymo 3.8205 -> 3.8081 bits/qual (kept).
- SMix tuning: SM_LIMIT 4096 (vs 16384), match-bucket mixer/APM context,
  WSHIFT 11 (vs 14), APM rate 4 / weight 1/2 all helped slightly (kept).
