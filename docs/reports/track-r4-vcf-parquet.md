# Track R4 — VCF + Parquet comparison

## Outcome

Measured, apples-to-apples comparison of ONTZ against Parquet and VCF on the same data
(Apple M4 Pro, 12 cores, 24 GB RAM, macOS arm64; Blood 0.0.23; samtools/htslib 1.25;
zstd CLI 1.6.0; Apple gzip 487.40.2; pyarrow 22.0.0; zstandard 0.26.0; ONTZ build
`af5e5b17…` at 00:52 UTC). Every lossless claim below was verified by SHA-256 of the
reconstructed SAM/FASTQ/VCF text against the original. Full structured data:
`docs/reports/results/results.json`.

### Verdict in one paragraph

- **Parquet is a generic columnar container, not a genomic codec.** It is lossless over
  whatever table you put in it, and it wins on metadata columns (on `demo_tumor.bam`, all
  metadata incl. CIGAR/aux is 13.07 MB = 10% of the Parquet file). But sequence and quality
  dominate: on aligned BAM, Parquet+zstd-19 tuned is **130,076,336 B (4.635 b/base)** —
  37.3% smaller than the distributed BAM (207,601,904 B) and 34.2% smaller than BGZF L9
  (197,811,801 B), but **18.5% larger than CRAM v3.1 L9** (109,816,412 B) and **21.5% larger
  than ONTZ BAM codec `--ref chr20.fna`** (107,038,839 B; Track C build 00:52), and 13.3%
  larger than ONTZ BAM no-ref (114,758,168 B). It is also slow at L19: 184.2 s write
  (2.73 MB/s over SAM) vs 11.8 s ONTZ BAM no-ref / 3.5 s with ref / 5.4 s CRAM L9.
- **On FASTQ (no reference, no alignment order), Parquet loses more clearly.** On the
  100 MB `gm24631_271` subset (1,506 reads, 49,856,930 bases, 99,951,050 raw B):
  Parquet+zstd-19 tuned = **38,777,876 B (6.222 b/base)**, 42.05 s (2.38 MB/s), 295 MB RSS;
  ONTZ FQZ4 64M = **34,759,096 B (5.577 b/base)**, 3.94 s (25.4 MB/s), 303 MB RSS;
  ONTZ FQZ1 = **35,518,405 B (5.699 b/base)**, 0.33 s (303 MB/s), 57.7 MB RSS. FQZ4 is
  **10.4% smaller and 10.7× faster to write**; FQZ1 is 8.4% smaller and 127× faster.
- **VCF is a lossy variant summary, not a raw-read/signal competitor.** A VCF derived from
  `demo_tumor.bam` is 6,545 B raw (79 strict SNVs, my caller) or 221,489 B raw / 26,344 B
  BGZF (3,491 SNPs, E2's majority-allele caller) vs 207.6 MB BAM — ~8,000× smaller because
  it discards reads, qualities, alignments and signal. Compare VCF only at its own level:
  on a real ONT Sniffles2 SV VCF (18,751 records, 385.32 MB raw, 29.19 MB BGZF), our
  columnar VCF prototype reaches **14,152,349 B** (51.5% smaller than BGZF, 16.0% smaller
  than zstd -19, 33.6% smaller than Parquet zstd L3); on a real ONT happy small-variant VCF
  (6,064,664 records, 1.198 GB raw, 105.66 MB BGZF), **42,178,484 B** (60.1% smaller than
  BGZF, 55.7% smaller than gzip -9, 38.5% smaller than zstd -19, 58.7% smaller than
  Parquet zstd L3). Both round-trip SHA-256 exact.
- **Correction for E2's add-on table:** pyarrow's default zstd level is **1**, not 3
  (verified: default == level 1 = 23,447,091 B vs explicit L3 = 20,820,403 B on 2,048 BAM
  records). E2's "Parquet zstd default (L3)" 176,376,081 B on `demo_tumor.bam` is L1;
  explicit L3 tuned is **156,851,031 B** (11.1% smaller). At L19 both agree (130,076,336 vs
  130,075,867 B, 469 B difference from row-group/encoding settings).

### What each format actually stores

| Format | What it stores | Lossless over raw reads? | Depends on reference? |
|---|---|---|---|
| **VCF / VCF.gz (BGZF)** | Only *variant sites*: CHROM, POS, ID, REF, ALT, QUAL, FILTER, INFO (annotations, supporting read names, allele frequencies, gene/transcript effects), FORMAT (GT, GQ, DP, AD, …) and per-sample genotype fields. Text, usually BGZF-compressed (gzip-compatible 64 KB blocks) + tabix index. | **No.** It is a lossy summary of variant calls relative to a reference: no read sequences, qualities, alignments, methylation or raw signal; the BAM/FASTQ/POD5 cannot be reconstructed. | Yes: REF alleles are slices of the reference; symbolic alleles (`<DEL>`, `<INS>`) are coordinates only. |
| **Parquet** | A generic columnar table file: columns stored separately with per-column encodings (dictionary/RLE, delta/bit-packing, plain), per-page compression (snappy/zstd/gzip/…), row groups, statistics and a footer schema. DNA is just a string column; quality is a string column; CIGAR/aux are strings. | **Yes, over whatever table you put in it** (verified by reconstructing exact SAM/FASTQ/VCF text and matching SHA-256). It is not a genomic codec: no reference, alignment model, quality model or read-overlap model beyond the generic compressor window. | No (unless you put reference-derived columns in the table yourself). |
| **ONTZ** | Lossless ONT-native codecs: signal (POD5/ONTR int16), FASTQ (FQZ1/FQZ3/FQZ4), BAM (Track C), in a CRC32C/XXH64 container; specialized context-mixing/rANS/reference/overlap models for sequence, quality and signal. | **Yes** (byte-exact for FASTQ/signal; SAM-level exact for BAM codec, decoded BAM is uncompressed BAM). | Optional (`--ref` for BAM/FASTQ reference modes). |
| **CRAM v3.1 / BGZF BAM** | CRAM: reference-based lossless alignment container (reference-relative sequence, quality, tags); BGZF BAM: BGZF-compressed binary alignment records. | **Yes** (SAM-level; BGZF L9 re-encode is SAM-exact). | CRAM yes (`-T chr20.fna`); BGZF no. |

**Apples-to-apples rules used here:** (1) VCF is compared only against VCF-level codecs
(BGZF, gzip, zstd, Parquet-on-VCF, columnar VCF prototype) and explicitly labelled lossy vs
raw reads; (2) Parquet is compared against ONTZ/CRAM/BGZF on the *exact same rows* with
round-trip SHA-256; (3) Parquet's BAM sequence column benefits from coordinate-sorted
overlapping reads (zstd's window matches earlier reads, effectively using them as a
reference: 0.265 b/base); on unaligned FASTQ the same column is 1.921 b/base. Shuffling BAM
reads would erase that advantage.

### Table 1 — Aligned BAM: `demo_tumor.bam` (14,990 records, 224,493,646 bases, SAM 502,302,551 B)

Enc/Dec MB/s are over SAM bytes (502,302,551 B) for BAM-level tools; Parquet write wall
includes `samtools view` parsing (write-only time in Notes); Parquet read is Arrow table
materialization (0.237 s = 2,120 MB/s) and end-to-end SAM reconstruction + SHA-256
(0.79 s = 636 MB/s). Peak RSS is `/usr/bin/time -l` maximum resident set size.

| Format | What it stores | Lossless over raw reads? | Size (B) | bits/base | Enc MB/s | Dec MB/s | Peak RSS (enc/dec) | Notes |
|---|---|---|---:|---:|---:|---:|---:|---|
| Original BAM (BGZF L6) | BAM records | Yes (baseline) | 207,601,904 | 7.3981 | — | — | — | as distributed |
| BGZF L9 (`samtools view -b -O bam,level=9`) | BAM records | Yes (SAM SHA-256 match) | 197,811,801 | 7.0492 | 27.95 | 369.3 | 8.9 / 7.6 MB | 17.97 s enc, 1.36 s dec |
| CRAM v3.1 default (`-T chr20.fna`) | reference-relative alignments | Yes (SAM SHA-256 match) | 110,211,111 | 3.9275 | 195.4 | 332.7 | 420.0 / 238.3 MB | 2.57 s enc, 1.51 s dec |
| CRAM v3.1 L9 (`-T chr20.fna`) | reference-relative alignments | Yes (SAM SHA-256 match) | 109,816,412 | 3.9134 | 92.8 | 324.1 | 428.4 / 240.3 MB | 5.41 s enc, 1.55 s dec |
| **ONTZ BAM codec (Track C, build 00:52, no ref)** | BAMZ columnar sections | Yes (SAM SHA-256 match) | 114,758,168 | 4.0895 | 42.5 | 240.3 | 919.3 / 466.4 MB | 11.82 s enc, 2.09 s dec; decoded BAM is uncompressed BAM 382,070,490 B, not byte-identical BGZF; build 01:34 (sha `7dbbc0f4…`) gives identical size |
| **ONTZ BAM codec `--ref chr20.fna`** | BAMZ + reference | Yes (SAM SHA-256 match) | **107,038,839** | **3.8144** | 142.7 | 167.4 | 621.4 / 516.4 MB | 3.52 s enc, 3.00 s dec; 2.5% smaller than CRAM L9; build 01:34 gives identical size |
| Parquet zstd L3 tuned | table columns | Yes (SAM SHA-256 match) | 156,851,031 | 5.5895 | 207.6 | — | 468.8 MB | 2.42 s wall (write 1.36 s); read 0.237 s; verify 0.79 s |
| Parquet zstd L9 tuned | table columns | Yes (same writer) | 157,763,144 | 5.6220 | 55.4 | — | 480.7 MB | 9.07 s wall (write 7.03 s); **non-monotonic: larger than L3** |
| **Parquet zstd L19 tuned** | table columns | Yes (SAM SHA-256 match) | **130,076,336** | **4.6354** | 2.73 | — | 583.7 MB | 184.23 s wall (write 183.1 s); read 0.237 s; verify 0.79 s, 1,001.6 MB RSS |
| Parquet snappy tuned | table columns | Yes (same writer) | 318,240,290 | 11.3407 | 258.9 | — | 472.2 MB | 1.94 s wall (write 0.93 s); worse than original BAM |
| Parquet default encoding zstd L3 | table columns | Yes (same writer) | 156,952,256 | 5.5931 | 110.6 | — | 449.7 MB | 4.54 s wall; tuning saves only 0.06% |
| Parquet split: meta (10 cols) zstd L19 | metadata columns | Yes (columns) | 13,069,065 | 0.4657 | 34.2 | — | 446.8 MB | 14.67 s; qname, flag, rname, pos, mapq, cigar, rnext, pnext, tlen, aux |
| Parquet split: seq+qual zstd L19 | sequence + quality | Yes (columns) | 117,007,619 | 4.1697 | — | — | 495.7 MB | 258.9 s under concurrent load; sum 130,076,684 B (+348 B vs single file) |

Parquet zstd L19 per-column breakdown (from Parquet metadata, exact):
`seq` 7,440,569 B = **0.265 b/base** (overlapping-read matches); `qual` 109,554,455 B =
**3.904 b/base** (84% of the file); `aux` 10,354,930 B = 0.369 b/base; `cigar` 2,384,067 B =
0.085 b/base; `qname` 270,143 B; `pos` 20,318 B; `flag` 4,568 B; `mapq` 1,707 B; `rname` 720 B;
`rnext` 624 B; `pnext` 615 B; `tlen` 615 B; sum columns 130,033,331 + 42,993 metadata =
130,076,336 B.

### Table 2 — FASTQ subset: `gm24631_271.fastq.gz` first 1,506 whole reads

Input: 99,951,050 raw FASTQ B, 49,856,930 bases, 1,506 reads, SHA-256
`268eea390f56349bf32480414f6af73b14d858b5fd35d944f5e7f284c2541640`. Enc/Dec MB/s over raw
FASTQ bytes (99,951,050 B).

| Format | What it stores | Lossless over raw reads? | Size (B) | bits/base | Enc MB/s | Dec MB/s | Peak RSS (enc/dec) | Notes |
|---|---|---|---:|---:|---:|---:|---:|---|
| **ONTZ FQZ4 64M (max block)** | FASTQ reads (CM) | Yes (SHA-256 match) | **34,759,096** | **5.5774** | 25.37 | 99.95 | 303.4 / 166.5 MB | 3.94 s enc, 1.00 s dec |
| **ONTZ FQZ1 default 8M** | FASTQ reads (rANS) | Yes (SHA-256 match) | **35,518,405** | **5.6993** | 302.9 | 833.3 | 57.7 / 58.7 MB | 0.33 s enc, 0.12 s dec |
| Parquet zstd L3 tuned | name, seq, qual | Yes (SHA-256 match) | 43,949,754 | 7.0521 | 204.0 | — | 209.8 MB | 0.49 s wall (write 0.35 s); read 0.078 s; verify 0.107 s |
| Parquet zstd L9 tuned | name, seq, qual | Yes (same writer) | 41,278,289 | 6.6235 | 58.8 | — | 218.4 MB | 1.70 s wall (write 1.56 s) |
| **Parquet zstd L19 tuned** | name, seq, qual | Yes (same writer) | **38,777,876** | **6.2223** | 2.38 | — | 295.0 MB | 42.05 s wall (write 41.9 s); read 0.078 s |
| Parquet zstd L19, 4 MB pages | name, seq, qual | Yes (same writer) | 38,564,645 | 6.1880 | 1.88 | — | 363.4 MB | 53.06 s wall; -0.55% size for +26% time |
| Parquet snappy tuned | name, seq, qual | Yes (same writer) | 67,654,759 | 10.8558 | 333.2 | — | 208.2 MB | 0.30 s wall (write 0.16 s) |
| Parquet default encoding zstd L3 | name, seq, qual | Yes (same writer) | 43,953,714 | 7.0527 | 178.5 | — | 186.1 MB | 0.56 s wall; tuning saves 0.009% |
| gzip -9 | FASTQ text | Yes | 45,032,944 | 7.2259 | 5.21 | 587.9 | 2.4 / 2.4 MB | 19.19 s enc, 0.17 s dec |
| bgzip -l 9 | FASTQ text | Yes | 41,017,822 | 6.5817 | 12.06 | 666.3 | 8.7 / 6.2 MB | 8.29 s enc, 0.15 s dec |
| zstd -19 -T1 | FASTQ text | Yes | 40,008,721 | 6.4198 | 1.81 | 624.7 | 214.2 / 13.6 MB | 55.15 s enc, 0.16 s dec |
| zstd --ultra -22 -T1 | FASTQ text | Yes | 39,455,719 | 6.3310 | 1.13 | 713.9 | 882.3 / 104.3 MB | 88.63 s enc, 0.14 s dec |

Parquet zstd L19 per-column: `name` 46,696 B (0.007 b/base), `seq` 11,970,369 B
(**1.921 b/base**), `qual` 26,747,686 B (**4.292 b/base**), total 38,777,876 B.

### Table 3 — VCF (lossy variant summary; compare only at VCF level)

#### 3a. Real ONT Sniffles2 SV VCF — HG002 SUP (`tp-comp.vcf.gz`)

18,751 records, 1 sample, 548 chr20 records, 385,321,231 raw B, 29,193,537 B BGZF as
distributed, REF 3,667,107 bases, ALT 5,889,145 bases, SHA-256
`47f832783499ba51f6f63c350aee2a70de4e7cb1c60bceec8c12e2ceaca27cf6`. Raw bytes are 97% INFO
(ANN 346.7 MB = 90% of raw because it embeds REF/ALT sequences and transcript annotations;
RNAMES 21.9 MB = 5.7%).

| Format | What it stores | Lossless over VCF text? | Size (B) | bits/record | Enc MB/s | Dec MB/s | Peak RSS (enc) | Notes |
|---|---|---|---:|---:|---:|---:|---:|---|
| BGZF as distributed | VCF text | Yes (baseline) | 29,193,537 | 12,455 | — | — | — | 1,557 B/record |
| bgzip -l 9 | VCF text | Yes | 27,029,156 | 11,532 | 16.64 | 3,853 | 8.7 MB | 23.15 s enc, 0.10 s dec |
| gzip -9 | VCF text | Yes | 23,740,691 | 10,129 | 59.19 | 3,853 | 6.2 MB | 6.51 s enc, 0.10 s dec |
| zstd -19 -T1 | VCF text | Yes | 16,852,949 | 7,190 | 11.89 | 4,281 | 223.4 MB | 32.41 s enc, 0.09 s dec |
| Parquet zstd L3 tuned | VCF columns | Yes (SHA-256 match) | 21,322,368 | 9,097 | 481.7 | — | 646.4 MB | 0.80 s wall (write 0.37 s); read 0.106 s; verify 0.446 s |
| Parquet zstd L19 tuned | VCF columns | Yes (SHA-256 match) | 18,428,434 | 7,862 | 12.39 | — | 767.7 MB | 31.10 s wall (write 30.5 s); verify 0.592 s |
| **ONTZ columnar VCF prototype v2 zstd L19 (rANS DNA)** | typed columns | Yes (SHA-256 match) | **14,152,349** | **6,038** | 16.74 | 211.7 | 710.3 MB | 23.02 s wall (parse 2.69, compress 19.60); decode 1.82 s |
| ONTZ columnar VCF prototype v2 zstd L9 (rANS DNA) | typed columns | Yes (SHA-256 match) | 15,158,724 | 6,467 | 100.6 | 134.3 | 632.3 MB | 3.83 s wall (compress 0.56 s); decode 2.87 s |
| ONTZ columnar VCF prototype v1 zstd L19 (rejected) | typed columns | Yes (SHA-256 match) | 17,524,801 | 7,477 | 5.47 | 215.3 | 1,376.0 MB | 70.49 s under load; before BS/ANN/RNAMES transforms |

Columnar v2 top streams: `info_RNAMES_uuid` 8,174,049 B (raw 9,435,136 B binary UUIDs),
`info_ANN` 3,185,867 B (raw 133,316,148 B after REF/ALT dedup; was 346.7 MB raw / 4.85 MB
zstd before dedup), `alt_dna` 1,352,909 B (5,881,583 bases = 1.840 b/base, order-3 rANS),
`ref_dna` 876,200 B (3,655,918 bases = 1.918 b/base), `info_PHASE` 62,887 B,
`info_COVERAGE` 56,746 B, `pos_delta` 48,484 B.

#### 3b. Real ONT happy small-variant VCF — HG002 HAC (`happy_GIABv4.2.1.vcf.gz`)

6,064,664 records, 2 samples (TRUTH, QUERY), 170,823 chr20 records, 1,198,241,194 raw B,
105,660,000 B BGZF as distributed, REF 8,243,880 bases, ALT 8,259,799 bases, SHA-256
`ee4ebc089cb1134d8ec7f1d333bfa3919566a064ae55678df787267e3e15698f`. Raw bytes: INFO 47%
(Regions 490 MB, BS 74 MB), sample columns 28%, FORMAT 12%, POS 4.7%, CHROM 2.8%, REF+ALT
2.4%.

| Format | What it stores | Lossless over VCF text? | Size (B) | bits/record | Enc MB/s | Dec MB/s | Peak RSS (enc) | Notes |
|---|---|---|---:|---:|---:|---:|---:|---|
| BGZF as distributed | VCF text | Yes (baseline) | 105,660,000 | 139.4 | — | — | — | 17.42 B/record |
| gzip -9 | VCF text | Yes | 95,314,213 | 125.7 | 61.77 | 2,599 | 6.2 MB | 19.40 s enc, 0.461 s dec |
| zstd -3 -T1 | VCF text | Yes | 108,996,221 | 143.8 | 1,015 | — | 38.0 MB | 1.18 s enc |
| zstd -9 -T1 | VCF text | Yes | 90,974,584 | 120.0 | 203.4 | 3,162 | 81.8 MB | 5.89 s enc, 0.379 s dec |
| zstd -19 -T1 | VCF text | Yes | 68,618,554 | 90.5 | 2.44 | — | 223.4 MB | 491.27 s enc |
| Parquet zstd L3 tuned | VCF columns | Yes (SHA-256 match) | 102,066,969 | 134.6 | 130.8 | — | 216.1 MB | 9.16 s wall (write 6.47 s); read 0.344 s; verify 19.55 s, 299.3 MB RSS |
| Parquet zstd L9 tuned | VCF columns | Yes (SHA-256 match) | 82,777,424 | 109.2 | 73.9 | — | 237.0 MB | 16.21 s wall (write 12.83 s); verify 32.63 s |
| Parquet snappy tuned | VCF columns | Yes (SHA-256 match) | 183,056,187 | 241.5 | 137.3 | — | 220.4 MB | 8.73 s wall (write 6.07 s); verify 20.94 s |
| Parquet zstd L19 tuned (first 200k records) | VCF columns | Yes (SHA-256 match) | 2,558,272 | 102.3 | 5.31 | — | 252.1 MB | 7.63 s wall; 40,504,446 raw B |
| **ONTZ columnar VCF prototype v2 zstd L19 (rANS DNA)** | typed columns | Yes (SHA-256 match) | **42,178,484** | **55.6** | 6.78 | 29.55 | 5,974.6 MB | 176.68 s wall (parse 47.28, compress 62.27); decode 40.55 s, 1,715.0 MB RSS |
| ONTZ columnar VCF prototype v2 zstd L19 (first 200k records) | typed columns | Yes (SHA-256 match) | 1,630,765 | 65.2 | 8.73 | 19.7 | 321.0 MB | 4.64 s wall (parse 1.12, compress 1.86); decode 2.06 s |
| ONTZ columnar VCF prototype v1 zstd L19 (rejected) | typed columns | Yes (SHA-256 match) | 54,445,148 | 71.8 | 8.60 | 28.6 | 6,804.6 MB | 139.36 s wall; decode 41.83 s, 1,921.2 MB RSS |

Columnar v2 top streams (full file): `fmt_1_QQ` 10,693,040 B (raw 18,033,600 B, typed
numeric), `pos_delta` 8,001,428 B (raw 9,935,222 B), `fmt_0_QQ` 7,081,878 B (raw
15,903,618 B), `ref_dna` 2,013,310 B (8,243,493 bases = 1.954 b/base, rANS), `alt_dna`
2,004,154 B (8,187,399 bases = 1.958 b/base, rANS), `fmt_1_BI` 1,490,328 B, `fmt_0_BI`
1,263,568 B, `info_Regions` 1,058,500 B (raw 6,072,441 B, dictionary), `info_BS_delta`
802,586 B (raw 12,130,041 B; was 12,014,902 B as absolute BS — **saves 11.2 MB**).
Columnar v2 vs Parquet zstd L19 on the same 200k subset: 1,630,765 vs 2,558,272 B
(**-36.3%**).

#### 3c. VCF derived from `demo_tumor.bam` (same data as Table 1)

My strict pileup caller (`samtools mpileup -f chr20.fna -q 20 -Q 13 -d 10000` + simple SNV
caller, min DP 8, min alt 3, min AF 0.25): **79 SNVs**, 6,545 raw B, SHA-256
`da589eddaccbefd0435763a5557d214e035f700931c98e3b2caff7dc4d37a50d`. mpileup with BAQ took
760.4 s and 17,994,989,568 B peak RSS (18.0 GB) on this BAM; earlier run of the full
pipeline took 175.9 s wall under lighter load. Sizes: raw 6,545 B; bgzip -l 9 1,651 B;
gzip -9 1,775 B; zstd -19 1,511 B; Parquet zstd L19 5,365 B; columnar v2 zstd L19 3,427 B
(all round-trip SHA-256 match for Parquet/columnar). For comparison, E2's majority-allele
caller (`mpileup -B -Q 13 -q 0`) got 3,491 SNPs: 221,489 raw B, 26,344 B bgzip -l 9,
28,879 B gzip -9 (E2 report `experiment.md`). Either way the VCF is
~0.01% of the 207.6 MB BAM — because it is lossy, not because it compresses reads better.

### Where Parquet wins / loses (summary)

- **Wins:** metadata columns. On `demo_tumor.bam`, qname+flag+rname+pos+mapq+cigar+rnext+
  pnext+tlen+aux = 13.07 MB (10% of the Parquet file; pos 20 KB, rname 720 B). On VCF,
  dictionary/delta encoding of CHROM/FILTER/ID/QUAL/POS and splitting INFO/FORMAT columns
  help (Parquet zstd L3 102.07 MB vs BGZF 105.66 MB on happy VCF; 21.32 MB vs 29.19 MB on
  Sniffles VCF).
- **Loses:** sequence and quality. On FASTQ, seq 1.921 b/base + qual 4.292 b/base = 6.222
  b/base (zstd L19) vs FQZ4 5.577 b/base. On aligned BAM, qual alone is 109.55 MB (3.904
  b/base, 84% of the file); CRAM/ONTZ use reference + quality models to reach 3.913 / 3.814
  b/base total. Parquet's seq advantage on BAM (0.265 b/base) is an artifact of
  coordinate-sorted overlapping reads and disappears on FASTQ.
- **Speed:** Parquet zstd L19 is slow to write (2.4–2.7 MB/s on FASTQ/BAM; 2.4 MB/s on happy
  VCF), comparable to FQZ4 (25.4 MB/s is 10× faster) and far slower than FQZ1 (303 MB/s),
  ONTZ BAM (42.5 MB/s no-ref, 142.7 MB/s with ref) and CRAM L9 (92.8 MB/s). Parquet read
  (Arrow) is fast (2.1–3.9 GB/s), but reconstructing SAM/FASTQ/VCF text in Python is
  61–934 MB/s.

### SHA-256 round-trip verification

| Input | SHA-256 | Verified by |
|---|---|---|
| `demo_tumor.bam` SAM (`samtools view`) | `6dfe71de4d8c7c15c70e22bbfe58ede9fed0b8a2a08c7b410902da2196e6ad94` | BGZF L9, CRAM v3.1 default/L9, ONTZ BAM no-ref/`--ref`, Parquet zstd L3/L19 (reconstructed SAM) |
| `gm_subset.fastq` (99,951,050 B) | `268eea390f56349bf32480414f6af73b14d858b5fd35d944f5e7f284c2541640` | ONTZ FQZ4 64M, ONTZ FQZ1, Parquet zstd L3 (reconstructed FASTQ) |
| Sniffles2 SV VCF raw (385,321,231 B) | `47f832783499ba51f6f63c350aee2a70de4e7cb1c60bceec8c12e2ceaca27cf6` | Parquet zstd L3/L19, columnar v2 zstd L19/L9, columnar v1 |
| Happy small-variant VCF raw (1,198,241,194 B) | `ee4ebc089cb1134d8ec7f1d333bfa3919566a064ae55678df787267e3e15698f` | Parquet zstd L3/L9/snappy, columnar v2 full, columnar v1 |
| Happy VCF first 200k records (40,504,446 B) | `12bfd7c4e14eca35eaafa7c2b3cbcb74737449d3bfd0c4dd96d7de9b0eebddc7` | Parquet zstd L19, columnar v2 |
| `demo_tumor_snvs.vcf` (6,545 B) | `da589eddaccbefd0435763a5557d214e035f700931c98e3b2caff7dc4d37a50d` | Parquet zstd L19, columnar v2 |

### Exact commands

Environment: `export PATH="$HOME/.blood/bin:$HOME/.local/bin:$HOME/.homebrew/bin:$PATH"`;
`PY=~/.local/ontzip-venv/bin/python`; repo `~/ontzip`; scratch `/tmp/r4`.
Scripts in `experiments/vcf-parquet/scripts/` (copied to handoff `scripts/`); build DNA
coder with `clang -O2 -o scripts/dna_rans scripts/dna_rans.c`.

```sh
# --- BAM -> Parquet (demo_tumor.bam) ---
$PY experiments/vcf-parquet/scripts/bam_to_parquet.py write corpora/wave2/demo_tumor.bam /tmp/r4/tumor_zstd3.parquet \
  --compression zstd --level 3 --encoding tuned --row-group-size 2048
$PY experiments/vcf-parquet/scripts/bam_to_parquet.py write corpora/wave2/demo_tumor.bam /tmp/r4/tumor_zstd19.parquet \
  --compression zstd --level 19 --encoding tuned --row-group-size 2048
$PY experiments/vcf-parquet/scripts/bam_to_parquet.py write corpora/wave2/demo_tumor.bam /tmp/r4/tumor_snappy.parquet \
  --compression snappy --encoding tuned --row-group-size 2048
$PY experiments/vcf-parquet/scripts/bam_to_parquet.py write corpora/wave2/demo_tumor.bam /tmp/r4/tumor_meta_zstd19.parquet \
  --compression zstd --level 19 --encoding tuned --row-group-size 2048 \
  --columns qname,flag,rname,pos,mapq,cigar,rnext,pnext,tlen,aux
$PY experiments/vcf-parquet/scripts/bam_to_parquet.py write corpora/wave2/demo_tumor.bam /tmp/r4/tumor_seqqual_zstd19.parquet \
  --compression zstd --level 19 --encoding tuned --row-group-size 2048 --columns seq,qual
$PY experiments/vcf-parquet/scripts/bam_to_parquet.py verify /tmp/r4/tumor_zstd19.parquet corpora/wave2/demo_tumor.bam
$PY experiments/vcf-parquet/scripts/bam_to_parquet.py read /tmp/r4/tumor_zstd19.parquet

# --- BAM baselines ---
/usr/bin/time -l samtools view -b -O bam,level=9 -@ 0 -o /tmp/r4/tumor_bgzf9.bam corpora/wave2/demo_tumor.bam
/usr/bin/time -l sh -c 'samtools view /tmp/r4/tumor_bgzf9.bam | shasum -a 256'
/usr/bin/time -l samtools view -C -T corpora/wave2/chr20.fna -O cram,version=3.1 -@ 0 -o /tmp/r4/tumor_cram31.cram corpora/wave2/demo_tumor.bam
/usr/bin/time -l samtools view -C -T corpora/wave2/chr20.fna -O cram,version=3.1,level=9 -@ 0 -o /tmp/r4/tumor_cram31_l9.cram corpora/wave2/demo_tumor.bam
/usr/bin/time -l sh -c 'samtools view -T corpora/wave2/chr20.fna /tmp/r4/tumor_cram31_l9.cram | shasum -a 256'
# ONTZ BAM codec (Track C build 00:52, sha256 af5e5b17...)
/usr/bin/time -l ./build/ontzip enc --codec bam corpora/wave2/demo_tumor.bam /tmp/r4/tumor2.bamz
/usr/bin/time -l ./build/ontzip dec /tmp/r4/tumor2.bamz /tmp/r4/tumor2_rt.bam
/usr/bin/time -l ./build/ontzip enc --codec bam --ref corpora/wave2/chr20.fna corpora/wave2/demo_tumor.bam /tmp/r4/tumor2_ref.bamz
/usr/bin/time -l ./build/ontzip dec --ref corpora/wave2/chr20.fna /tmp/r4/tumor2_ref.bamz /tmp/r4/tumor2_ref_rt.bam
samtools view /tmp/r4/tumor2_rt.bam | shasum -a 256

# --- FASTQ subset + Parquet + ONTZ + baselines ---
# subset: first 1,506 whole reads of corpora/gm24631_271.fastq.gz -> /tmp/r4/gm_subset.fastq (99,951,050 B)
/usr/bin/time -l ./build/ontzip enc --codec fastq --block-size 64M /tmp/r4/gm_subset.fastq /tmp/r4/gm_fqz4_64m.ontz
/usr/bin/time -l ./build/ontzip dec /tmp/r4/gm_fqz4_64m.ontz /tmp/r4/gm_fqz4_64m.dec
/usr/bin/time -l ./build/ontzip enc --codec fastq /tmp/r4/gm_subset.fastq /tmp/r4/gm_fqz1.ontz
/usr/bin/time -l ./build/ontzip dec /tmp/r4/gm_fqz1.ontz /tmp/r4/gm_fqz1.dec
$PY experiments/vcf-parquet/scripts/fq_to_parquet.py write /tmp/r4/gm_subset.fastq /tmp/r4/gm_zstd19.parquet \
  --compression zstd --level 19 --encoding tuned --row-group-size 256
$PY experiments/vcf-parquet/scripts/fq_to_parquet.py verify /tmp/r4/gm_zstd3.parquet /tmp/r4/gm_subset.fastq
/usr/bin/time -l sh -c '/usr/bin/gzip -9 -c /tmp/r4/gm_subset.fastq > /tmp/r4/gm_gzip9.fastq.gz'
/usr/bin/time -l sh -c 'bgzip -l 9 -c /tmp/r4/gm_subset.fastq > /tmp/r4/gm_bgzf9.fastq.gz'
/usr/bin/time -l sh -c 'zstd -19 -T1 -q -c /tmp/r4/gm_subset.fastq > /tmp/r4/gm_zstd19.fastq.zst'
/usr/bin/time -l sh -c 'zstd --ultra -22 -T1 -q -c /tmp/r4/gm_subset.fastq > /tmp/r4/gm_zstd22.fastq.zst'

# --- VCF real files (downloaded to /tmp/r4, not in repo) ---
curl -sS -o /tmp/r4/hg002_sup_tp.vcf.gz 'https://ont-open-data.s3.amazonaws.com/giab_2025.01/analysis/truvari-benchmark/hg002/SUP_PAW70337/tp-comp.vcf.gz'
curl -sS -o /tmp/r4/hg002_hac_happy.vcf.gz 'https://ont-open-data.s3.amazonaws.com/giab_2025.01/analysis/happy-benchmark/hac/HG002_PAW70337/happy_GIABv4.2.1.vcf.gz'
$PY experiments/vcf-parquet/scripts/vcf_analyze.py /tmp/r4/hg002_sup_tp.vcf.gz
$PY experiments/vcf-parquet/scripts/vcf_analyze.py /tmp/r4/hg002_hac_happy.vcf.gz
# VCF baselines (Sniffles): bgzip -l 9, gzip -9, zstd -19, Parquet, columnar
/usr/bin/time -l sh -c 'bgzip -dc /tmp/r4/hg002_sup_tp.vcf.gz | bgzip -l 9 -c > /tmp/r4/sniffles_bgzf9.vcf.gz'
/usr/bin/time -l sh -c 'bgzip -dc /tmp/r4/hg002_sup_tp.vcf.gz | /usr/bin/gzip -9 -c > /tmp/r4/sniffles_gzip9.vcf.gz'
/usr/bin/time -l sh -c 'bgzip -dc /tmp/r4/hg002_sup_tp.vcf.gz | zstd -19 -T1 -q -c > /tmp/r4/sniffles_zstd19.vcf.zst'
$PY experiments/vcf-parquet/scripts/vcf_to_parquet.py write /tmp/r4/hg002_sup_tp.vcf.gz /tmp/r4/sniffles_zstd19.parquet \
  --compression zstd --level 19 --encoding tuned --batch-size 4096
$PY experiments/vcf-parquet/scripts/vcf_columnar.py encode /tmp/r4/hg002_sup_tp.vcf.gz /tmp/r4/sniffles_rans_v2.vcz \
  --zstd-level 19 --dna-mode rans
$PY experiments/vcf-parquet/scripts/vcf_columnar.py verify /tmp/r4/sniffles_rans_v2.vcz /tmp/r4/hg002_sup_tp.vcf.gz
# VCF baselines (happy): gzip -9, zstd -3/-9/-19, Parquet, columnar (full + 200k subset)
/usr/bin/time -l sh -c 'bgzip -dc /tmp/r4/hg002_hac_happy.vcf.gz | /usr/bin/gzip -9 > /tmp/r4/happy_gzip9.vcf.gz'
/usr/bin/time -l sh -c 'bgzip -dc /tmp/r4/hg002_hac_happy.vcf.gz | zstd -9 -T1 -q -c > /tmp/r4/happy_zstd9.vcf.zst'
/usr/bin/time -l sh -c 'bgzip -dc /tmp/r4/hg002_hac_happy.vcf.gz | zstd -19 -T1 -q -c > /tmp/r4/happy_zstd19.vcf.zst'
$PY experiments/vcf-parquet/scripts/vcf_to_parquet.py write /tmp/r4/hg002_hac_happy.vcf.gz /tmp/r4/happy_zstd3.parquet \
  --compression zstd --level 3 --encoding tuned --batch-size 65536
$PY experiments/vcf-parquet/scripts/vcf_to_parquet.py write /tmp/r4/hg002_hac_happy.vcf.gz /tmp/r4/happy_zstd9.parquet \
  --compression zstd --level 9 --encoding tuned --batch-size 65536
$PY experiments/vcf-parquet/scripts/vcf_columnar.py encode /tmp/r4/hg002_hac_happy.vcf.gz /tmp/r4/happy_full_rans_v2.vcz \
  --zstd-level 19 --dna-mode rans
$PY experiments/vcf-parquet/scripts/vcf_columnar.py verify /tmp/r4/happy_full_rans_v2.vcz /tmp/r4/hg002_hac_happy.vcf.gz
# VCF from demo_tumor.bam (same data)
/usr/bin/time -l $PY experiments/vcf-parquet/scripts/make_vcf_from_bam.py corpora/wave2/demo_tumor.bam corpora/wave2/chr20.fna /tmp/r4/demo_tumor_snvs.vcf
/usr/bin/time -l sh -c 'samtools mpileup -f corpora/wave2/chr20.fna -q 20 -Q 13 -d 10000 corpora/wave2/demo_tumor.bam > /dev/null'

# --- root gates (no root edits by R4) ---
blood check; blood lint; blood test; blood build -o /tmp/r4/ontzip_r4; /tmp/r4/ontzip_r4 selftest
```

### What failed / rejected (recorded honestly)

- **Parquet zstd L9 non-monotonic:** on BAM, L9 = 157,763,144 B is *larger* than L3 =
  156,851,031 B (seq column 27,575,152 vs 16,401,497 B; reproduced on seq-only 2,048
  records: L3 2,292,450 B, L9 3,813,140 B, L19 1,066,409 B). Use L3 or L19, not L9, for
  this layout.
- **Parquet snappy:** 318,240,290 B BAM (11.34 b/base, worse than original BAM), 67,654,759 B
  FASTQ subset (10.86 b/base), 183,056,187 B happy VCF — rejected for size; only useful if
  write speed is the sole constraint (1.9 s BAM, 0.30 s FASTQ).
- **Parquet default encoding (dictionary all) vs tuned:** BAM 156,952,256 vs 156,851,031 B
  (0.06%); FASTQ 43,953,714 vs 43,949,754 B (0.009%). Tuning is minor; explicit zstd level
  matters much more.
- **Parquet 4 MB pages:** FASTQ 38,564,645 vs 38,777,876 B (-0.55%) but 53.06 s vs 42.05 s
  (+26%) — rejected as default.
- **Parquet columnar split:** meta 13,069,065 + seq+qual 117,007,619 = 130,076,684 B vs
  130,076,336 B single file (+348 B). No size win; useful only to swap codecs per column.
- **Columnar VCF prototype v1** (before BS delta, typed QQ, ANN dedup, binary UUID):
  17,524,801 B Sniffles / 54,445,148 B happy — rejected in favor of v2 (14,152,349 B /
  42,178,484 B).
- **RNAMES token dictionary:** 9,730,420 B dict + 1,118,772 B IDs = 10,849,192 B vs
  9,873,104 B raw zstd — rejected; binary 16-byte UUID encoding gives 8,174,049 B.
- **Rice coding POS deltas:** k=6 gives 13.83 bits/record vs varint+zstd 10.55 bits/record
  (entropy 9.7 bits/record) — rejected; arithmetic/rANS on deltas is a future ~0.65 MB win.
- **pyarrow default zstd level is 1, not 3:** verified on 2,048 BAM records (default ==
  level1 23,447,091 B; explicit L3 20,820,403 B; L19 17,338,442 B). E2's "Parquet zstd
  default (L3)" 176,376,081 B is L1; explicit L3 tuned is 156,851,031 B.
- **ONTZ CLI block size max 64 MiB:** `--block-size 128M` / `100M` exit 2 with
  `block size out of range (1024..67108864)`; FQZ4 64M is the max-block config.
- **ONTZ BAM codec decoded output is uncompressed BAM (382,070,490 B), not byte-identical
  BGZF**; SAM-level SHA-256 matches. Track C is still in progress (build 00:52 sha
  `af5e5b17…`; build 01:34 sha `7dbbc0f4…` gives identical sizes 114,758,168 B no-ref /
  107,038,839 B `--ref`); E2 observed a BGZF EOF trap on the 00:18 build; the 00:52 and
  01:34 builds work on `demo_tumor.bam` with and without `--ref`.
- **mpileup with BAQ is heavy:** 760.4 s, 17.99 GB peak RSS on `demo_tumor.bam`; E2 used
  `-B` (9.7 s, 53 MB RSS). My strict caller yields only 79 SNVs at 3.4× mean coverage.
- **Columnar prototype is Python:** 5.97 GB RSS / 176.7 s encode / 40.5 s decode on the
  1.2 GB happy VCF; not production. A C/Blood implementation (R5 is working on native VCF
  codec + Parquet mode) should cut RSS and time by orders of magnitude.
- **Root `blood lint` currently exits 1** with 19 findings in sibling threads' untracked
  files (`src/fastq/cons_*.blood`, `src/signal/scm2.blood`, `src/table/codec.blood`); 0
  findings from `experiments/vcf-parquet/` (no Blood code). `blood check` ok, `blood test`
  176/176, build ok, selftest 10/10, `du -sh ~/ontzip` = 3.3 GB.

### Next steps

1. **Track C:** re-measure final BAM codec (with/without `--ref`) once it lands; current
   provisional numbers are 114,758,168 B (no ref) / 107,038,839 B (`--ref chr20.fna`).
2. **E2:** relabel Parquet "default (L3)" as L1 and add explicit L3 tuned numbers
   (156,851,031 B BAM; 43,949,754 B FASTQ subset; 102,066,969 B happy VCF; 21,322,368 B
   Sniffles VCF); optionally add the columnar VCF prototype results to docs.
3. **VCF prototype → Blood (R5):** port the transforms (BS delta, typed QQ, ANN dedup,
   binary UUID, order-3 rANS DNA) to a native codec; add arithmetic coding of POS deltas
   (entropy 9.7 vs 10.55 bits/record), ALT conditioned on REF base (SNP 1.585 vs 1.958
   b/base), and QQ context modeling conditioned on GT/BVT/BLT.
4. **Reference-based VCF:** with a whole-genome reference, elide REF (and REF/ALT sequences
   embedded in ANN) like CRAM; on chr20-only data `chr20.fna` is available, on the full
   happy VCF it would save ~2–3 MB more.
5. **Parquet hybrid:** if Parquet must be used for BAM/FASTQ, pre-pack DNA 2-bit and store
   quality separately with a specialized codec; generic Parquet+zstd cannot match FQZ4/CRAM
   on quality/sequence.

## PR

None. No root code changes and no commit (per brief). Added untracked
`experiments/vcf-parquet/` (`README.md`, `package.blood`, `scripts/` with 7 Python/C files
and compiled `dna_rans`, `results/results.json`). Track R5
will add `experiments/vcf-parquet/src/` and an entry to `package.blood`; I agreed not to
edit those. Handoff data:
`docs/reports/`
(`scripts/`, `results/results.json`, `results/stats_*.json`, `results/analyze_*.json`,
`logs/chain.log`, `logs/blood_lint.txt`).

## Needs

Nothing blocking. Optional decisions for the maintainer: (a) whether to fold the columnar VCF
prototype transforms into R5's native VCF codec; (b) whether E2 should update the Parquet
"default (L3)" label to L1 and add explicit L3 numbers; (c) whether to re-run the BAM table
after Track C finalizes.

## Cost

$0.00 (no-charge route), 21,934,863 tokens, 125 turns at report time. Wall-clock dominated
by Parquet zstd L19 writes (BAM 184 s, FASTQ subset 42 s, happy VCF zstd -19 491 s), the
full happy VCF columnar encode (177 s), and `samtools mpileup` with BAQ (760 s, 18 GB RSS).

## Lesson

- **pyarrow's default zstd level is 1, not 3** — always pass `compression_level` explicitly
  when reporting "zstd L3/L19"; E2's default row was mislabelled L3.
- **Parquet's BAM sequence column looks great (0.265 b/base) only because coordinate-sorted
  overlapping reads let zstd match earlier reads**; on unaligned FASTQ the same column is
  1.921 b/base. Quality is the real bottleneck (3.904 b/base on BAM, 4.292 on FASTQ), and
  generic zstd cannot match CRAM/ONTZ quality models.
- **VCF annotations are where the bytes are:** Sniffles ANN is 90% of raw VCF bytes and
  embeds REF/ALT sequences (dedup cut 346.7 MB → 133.3 MB raw, 4.85 → 3.19 MB compressed);
  RNAMES are UUIDs (~16 B entropy each, 588k tokens = 8.17 MB floor). Happy VCF is dominated
  by Regions/BS INFO and QQ/BI/BLT sample fields; BS = POS + small delta (12.0 → 0.80 MB).
- **Columnar + genomic-aware transforms beat generic compressors on VCF:** 42.18 MB vs
  105.66 MB BGZF (-60.1%) and 68.62 MB zstd -19 (-38.5%) on happy; 14.15 MB vs 29.19 MB
  BGZF (-51.5%) on Sniffles — while remaining lossless over VCF text.
- **VCF is not a competitor to raw-read/signal codecs:** a VCF from `demo_tumor.bam` is
  ~0.01% of the BAM because it throws away reads, qualities, alignments and signal.
