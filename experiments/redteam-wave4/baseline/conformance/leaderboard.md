# ONTZ codec conformance leaderboard

Generated: 2026-12-27T23:09:02Z  
Host: macOS arm64 (Apple M4 Pro), Blood v0.0.25  
Runner: `tools/conformance.sh` (`tools/conformance.py`) — stdio-v1 bench protocol  
Build: `build/ontzip` sha256 `e61bf6089e748ae6…` (3,271,315 B, mtime 2026-12-27T20:24:18Z)  

## Method

- Corpora are loaded in memory (ONTR read directly; gzip FASTQ via `gzip -dc`; plain FASTQ read; POD5 read; BAM via `gzip -dc` of the BGZF file = raw uncompressed BAM stream; VCF via `gzip -dc` of the BGZF `.vcf.gz` = raw VCF text; table = PQT0 columnar interchange file; `--ref` FASTQ via `samtools fastq -T '*'` of the BAM) and piped to the codec's `encode` and `decode` over stdin/stdout. No decompressed corpus is written to disk.
- `MB/s = raw input bytes / seconds` (single process). `*` = codec-only time reported by the bench binary on stderr (`ontz-bench encode_ns=<u64>` / `decode_ns=<u64>`, measured around `encode_into`/`decode_into`); unmarked = end-to-end wall time including pipe I/O. Peak RSS is the child's `ru_maxrss` from `wait4` (max of encode and decode).
- Round-trip = decoded bytes are byte-identical to the expected raw bytes and SHA-256 matches. For `bam`, raw = uncompressed BAM stream (`BAM\1` + header + records); the original BGZF `.bam` is also encoded and its decoded output checked against the same raw stream (`BGZF` column/check). For `vcf`, raw = raw VCF text (`gzip -dc` of the BGZF `.vcf.gz`); the original BGZF `.vcf.gz` is also encoded and its decoded output checked against the same raw text. Ratio for `bam`/`vcf` is vs the original BGZF file size; for other corpora ratio is vs raw bytes.
- For `ref`, the FASTQ bytes are the round-trip payload and the reference FASTA is passed via `--ref {ref}` to both encode and decode. Extra checks: decode without `--ref` and decode with a wrong reference must fail cleanly (or round-trip via raw fallback).
- Per-adapter timeout: `fastq-cons` (FQZ5) uses 3600 s per process at 1 thread and 2400 s at 4 threads (consensus encoding on high-coverage corpora is slow); every other adapter uses the runner timeout (default 600 s).
- Edge cases: signal (9), FASTQ (18: adds identical/near-identical/high-coverage reads, homopolymer, quality extremes, zero-length seq), POD5 (15: valid tiny .pod5 files incl. 100k-read skeleton + empty/truncated/corrupt), BAM (17: header-only, unmapped, aux tags, multi-record, zero-seq, truncated/corrupt, BGZF-wrapped), VCF (19: header-only, SNV/indel/symbolic records, no-header, CRLF, no-final-newline, 64 KB/100 KB INFO, 70 KB ID/sample, lowercase, 2 samples, truncated, garbage, BGZF-wrapped/truncated/corrupt), table (11: zero rows/cols, mixed string/int64/double/bool/binary columns, 1000 rows, 100 KB string, bad magic, truncated, trailing garbage), ref (16: mismatch, empty/header-only/lowercase-N/short/CRLF refs, reverse complement, long read). `allow_reject` cases pass on byte-exact round-trip or a clean rejection (no signal/trap).

Signal corpus `signal`: 138,208,120 B, 242 reads, 69,097,518 samples, sha256 `b647f6ca126712cd…`  
FASTQ corpus `fastq`: 246,637,171 B raw (111,565,984 B source), 3,886 records, 123,012,560 bases, sha256 `417e1b94156214b5…`  
FASTQ corpus `fastq_zymo`: 711,760,223 B raw (284,634,034 B source), 200,000 records, 317,695,885 bases, sha256 `4fb5bda6856852b4…`  
FASTQ corpus `fastq_16s`: 1,039,248,644 B raw (1,039,248,644 B source), 334,571 records, 512,598,331 bases, sha256 `d8ea3349fd58143f…`  
POD5 corpus `pod5`: 556,222,416 B, 208 reads, 654,130,945 samples, sha256 `342d303bcd05ecb7…`  
POD5 corpus `pod5_wave1`: 245,311,232 B, 966 reads, 282,753,070 samples, sha256 `98e2130ddf9476f6…`  
BAM corpus `bam`: 207,601,904 B BGZF (382,070,490 B raw BAM), 14,990 records, 224,492,945 bases, 14,990 mapped / 0 unmapped, sha256 raw `a125889076873e9a…`  
BAM corpus `bam_normal`: 90,012,452 B BGZF (163,501,549 B raw BAM), 7,642 records, 97,084,611 bases, 7,642 mapped / 0 unmapped, sha256 raw `656f95f8b735be02…`  
BAM corpus `bam_demo`: 69,977,139 B BGZF (128,498,002 B raw BAM), 6,632 records, 71,426,197 bases, 6,632 mapped / 0 unmapped, sha256 raw `cdb6ed56e3f7e98b…`  
VCF corpus `vcf`: 102,304,634 B BGZF (1,160,380,574 B raw VCF), 5,856,769 records, 212 header lines, 2 samples, sha256 raw `de5edef1693fb800…`  
TABLE corpus `table`: 46,308,825 B PQT0, 200,000 rows, 11 columns, sha256 `e4960af6954da1e4…`  
REF corpus `ref`: 480,143,295 B FASTQ, 13,525 records, 221,451,311 bases, sha256 `516dd4e999c88e63…`; ref `corpora/wave2/chr20.fna` 65,518,244 B, 64,444,167 bases, sha256 `0ff3eab72be69fad…`  
REF corpus `ref_normal`: 205,247,791 B FASTQ, 7,154 records, 94,737,381 bases, sha256 `032991fdfacb317a…`; ref `corpora/wave2/chr20.fna` 65,518,244 B, 64,444,167 bases, sha256 `0ff3eab72be69fad…`  
REF corpus `ref_demo`: 132,838,968 B FASTQ, 3,781 records, 60,558,067 bases, sha256 `20c670ea19d90485…`; ref `corpora/wave2/chr20.fna` 65,518,244 B, 64,444,167 bases, sha256 `0ff3eab72be69fad…`  
REF corpus `ref_gm`: 246,637,171 B FASTQ, 3,886 records, 123,012,560 bases, sha256 `417e1b94156214b5…`; ref `corpora/wave2/chr20.fna` 65,518,244 B, 64,444,167 bases, sha256 `0ff3eab72be69fad…`  

## SIGNAL — `signal` (ONTR v1 signal subset (242 reads, 69,097,518 samples))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/sample | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | POD5 VBZ (sum) | 59,830,803 | 2.31x | 6.927 | — | — | — | — | — | baseline |
| — | _baseline_ | Delta+zigzag H0 bound | — (bound) | 2.39x | 6.697 | — | — | — | — | — | baseline |
| 1 | integrated-signal | src/signal | 56,055,846 | 2.47x | 6.490 | 12.9* | 138.9* | 409.6 MB | PASS | 9/9 | PASS |
| 2 | sig-cm | blood-harness | 56,071,340 | 2.46x | 6.492 | 36.0* | 32.9* | 417.7 MB | PASS | 9/9 | PASS |
| 3 | integrated-cli-signal-scm2-4t | ontzip-cli signal-scm2 4t | 56,092,001 | 2.46x | 6.494 | 21.5 | 155.5 | 208.2 MB | PASS | 9/9 | PASS |
| 4 | sig-edge | sig-edge | 56,221,896 | 2.46x | 6.509 | 52.8* | 55.5* | 410.8 MB | PASS | 9/9 | PASS |
| 5 | sig-levels | blood-harness | 56,229,696 | 2.46x | 6.510 | 59.4* | 51.9* | 499.4 MB | PASS | 9/9 | PASS |
| 6 | sig-kalman | blood-harness | 56,266,923 | 2.46x | 6.514 | 54.3* | 56.8* | 410.6 MB | PASS | 9/9 | PASS |
| 7 | integrated-cli-signal-1t | ontzip-cli signal-scm 1t | 56,273,581 | 2.46x | 6.515 | 28.8 | 61.3 | 35.9 MB | PASS | 9/9 | PASS |
| 8 | integrated-cli-signal-4t | ontzip-cli signal-scm 4t | 56,273,581 | 2.46x | 6.515 | 71.7 | 65.5 | 36.4 MB | PASS | 9/9 | PASS |
| 9 | integrated-cli-signal-edge-4t | ontzip-cli signal-edge 4t | 56,273,581 | 2.46x | 6.515 | 74.1 | 73.0 | 36.7 MB | PASS | 9/9 | PASS |
| 10 | integrated-cli-signal-levels-4t | ontzip-cli signal-levels 4t | 56,655,076 | 2.44x | 6.559 | 53.4 | 45.1 | 42.9 MB | PASS | 9/9 | PASS |
| 11 | sig-dwell | blood-harness | 56,732,772 | 2.44x | 6.568 | 124.4* | 485.9* | 416.1 MB | PASS | 9/9 | PASS |
| 12 | integrated-cli-auto-4t | ontzip-cli auto 4t | 56,818,260 | 2.43x | 6.578 | 76.0 | 189.5 | 30.2 MB | PASS | 9/9 | PASS |
| 13 | integrated-cli-signal-fast-4t | ontzip-cli signal-fast 4t | 56,818,260 | 2.43x | 6.578 | 140.9 | 277.4 | 30.2 MB | PASS | 9/9 | PASS |
| 14 | sig-fast | blood-harness | 56,854,897 | 2.43x | 6.583 | 85.1* | 99.8* | 496.4 MB | PASS | 9/9 | PASS |
| 15 | sig-speed | sigspd | 57,364,252 | 2.41x | 6.642 | 141.8* | 364.7* | 32.0 MB | PASS | 9/9 | PASS |
| 16 | integrated-cli-signal-speed-4t | ontzip-cli signal-speed 4t | 57,364,988 | 2.41x | 6.642 | 157.2 | 367.2 | 34.4 MB | PASS | 9/9 | PASS |
| 17 | integrated-cli-signal-rice-4t | ontzip-cli signal-rice 4t | 58,399,679 | 2.37x | 6.761 | 97.4 | 160.6 | 30.0 MB | PASS | 9/9 | PASS |
| 18 | integrated-cli-signal-speed-rice-4t | ontzip-cli signal-speed-rice 4t | 58,911,689 | 2.35x | 6.821 | 292.2 | 394.3 | 32.6 MB | PASS | 9/9 | PASS |

## FASTQ — `fastq` (FASTQ gzip baseline (3,886 reads, 123,012,560 bases))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | gzip (original .fastq.gz) | 111,565,984 | 2.21x | 7.256 | — | — | — | — | — | baseline |
| — | _baseline_ | gzip -9 | 111,431,629 | 2.21x | 7.247 | — | — | — | — | — | baseline |
| — | _baseline_ | zstd -1 | 117,798,039 | 2.09x | 7.661 | — | — | — | — | — | baseline |
| — | _baseline_ | zstd -3 | 113,685,781 | 2.17x | 7.393 | — | — | — | — | — | baseline |
| — | _baseline_ | zstd -19 | 98,851,859 | 2.50x | 6.429 | — | — | — | — | — | baseline |
| — | _baseline_ | zstd --ultra -22 | 96,890,094 | 2.55x | 6.301 | — | — | — | — | — | baseline |
| 1 | integrated-cli-fastq-cons-1t | ontzip-cli fastq-cons 1t | 81,856,090 | 3.01x | 5.323 | 0.9 | 1.2 | 1.09 GB | PASS | 18/18 | PASS |
| 2 | integrated-cli-fastq-cons-4t | ontzip-cli fastq-cons 4t | 81,856,090 | 3.01x | 5.323 | 0.9 | 1.2 | 1.05 GB | PASS | 18/18 | PASS |
| 3 | fq-cm | fq_cm | 81,940,054 | 3.01x | 5.329 | 1.6 | 1.8 | 1.30 GB | PASS | 18/18 | PASS |
| 4 | integrated-fastq | src/fastq | 84,033,923 | 2.93x | 5.465 | 11.9* | 53.4* | 631.4 MB | PASS | 18/18 | PASS |
| 5 | fq-turbo | blood-harness | 84,033,924 | 2.93x | 5.465 | 20.4* | 76.8* | 650.1 MB | PASS | 18/18 | PASS |
| 6 | fq-overlap | fq-overlap | 84,083,779 | 2.93x | 5.468 | 34.6 | 41.6 | 1.34 GB | PASS | 18/18 | PASS |
| 7 | fq-compete | fqcompete | 85,225,679 | 2.89x | 5.543 | 76.0 | 127.1 | 1.26 GB | PASS | 18/18 | PASS |
| 8 | integrated-cli-fastq-4t-64m | ontzip-cli fastq 64M 4t | 85,626,905 | 2.88x | 5.569 | 21.8 | 69.8 | 280.8 MB | PASS | 18/18 | PASS |
| 9 | fq-columnar | fq-columnar | 86,179,820 | 2.86x | 5.605 | 124.8* | 316.1* | 548.2 MB | PASS | 18/18 | PASS |
| 10 | integrated-cli-fastq-1t-32m | ontzip-cli fastq 32M 1t | 86,705,711 | 2.84x | 5.639 | 20.1 | 96.0 | 217.6 MB | PASS | 18/18 | PASS |
| 11 | integrated-cli-fastq-4t-32m | ontzip-cli fastq 32M 4t | 86,705,711 | 2.84x | 5.639 | 20.6 | 92.3 | 222.9 MB | PASS | 18/18 | PASS |
| 12 | integrated-cli-auto-4t | ontzip-cli auto 4t | 87,700,166 | 2.81x | 5.703 | 116.8 | 436.1 | 59.9 MB | PASS | 18/18 | PASS |
| 13 | integrated-cli-fastq-1t | ontzip-cli fastq 1t | 87,700,166 | 2.81x | 5.703 | 53.6 | 329.8 | 29.4 MB | PASS | 18/18 | PASS |
| 14 | integrated-cli-fastq-4t | ontzip-cli fastq 4t | 87,700,166 | 2.81x | 5.703 | 44.8 | 565.6 | 59.3 MB | PASS | 18/18 | PASS |
| 15 | integrated-cli-fastq-4t-16m | ontzip-cli fastq 16M 4t | 87,984,658 | 2.80x | 5.722 | 20.3 | 97.6 | 164.6 MB | PASS | 18/18 | PASS |
| 16 | fq-dict | blood-harness | 90,563,210 | 2.72x | 5.890 | 39.6* | 45.7* | 1.02 GB | PASS | 18/18 | PASS |

## FASTQ — `fastq_zymo` (Zymo gut mock community (200,000 reads, 317,695,885 bases, 8 bacteria ~20x+))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | CoLoRd 1.2.1 -q org -p memory (4t) | 183,765,606 | 3.87x | 4.627 | — | — | — | — | — | baseline |
| — | _baseline_ | SPRING arm64 -c -l -g (1t) | 207,489,536 | 3.43x | 5.225 | — | — | — | — | — | baseline |
| — | _baseline_ | zstd 1.6.0 --ultra -22 -T1 | 209,193,546 | 3.40x | 5.268 | — | — | — | — | — | baseline |
| — | _baseline_ | gzip -9 | 273,403,797 | 2.60x | 6.885 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF -l 9 | 282,121,447 | 2.52x | 7.104 | — | — | — | — | — | baseline |
| — | _baseline_ | gzip (original .fastq.gz) | 284,634,034 | 2.50x | 7.167 | — | — | — | — | — | baseline |
| 1 | integrated-cli-fastq-cons-1t | ontzip-cli fastq-cons 1t | 168,120,059 | 4.23x | 4.233 | 2.2 | 1.9 | 1.16 GB | PASS | 18/18 | PASS |
| 2 | integrated-cli-fastq-cons-4t | ontzip-cli fastq-cons 4t | 168,120,059 | 4.23x | 4.233 | 2.2 | 1.9 | 1.16 GB | PASS | 18/18 | PASS |
| 3 | integrated-fastq | src/fastq | 173,643,218 | 4.10x | 4.373 | 18.6* | 69.6* | 1.78 GB | PASS | 18/18 | PASS |
| 4 | integrated-cli-fastq-4t-64m | ontzip-cli fastq 64M 4t | 180,514,770 | 3.94x | 4.546 | 24.1 | 104.0 | 263.7 MB | PASS | 18/18 | PASS |
| 5 | integrated-cli-fastq-1t-32m | ontzip-cli fastq 32M 1t | 185,447,162 | 3.84x | 4.670 | 18.7 | 114.5 | 167.1 MB | PASS | 18/18 | PASS |
| 6 | integrated-cli-fastq-4t-32m | ontzip-cli fastq 32M 4t | 185,447,162 | 3.84x | 4.670 | 22.2 | 100.0 | 149.4 MB | PASS | 18/18 | PASS |
| 7 | integrated-cli-fastq-4t-16m | ontzip-cli fastq 16M 4t | 190,805,190 | 3.73x | 4.805 | 28.9 | 111.1 | 100.8 MB | PASS | 18/18 | PASS |
| 8 | integrated-cli-auto-4t | ontzip-cli auto 4t | 291,056,612 | 2.45x | 7.329 | 111.1 | 455.9 | 64.6 MB | PASS | 18/18 | PASS |
| 9 | integrated-cli-fastq-1t | ontzip-cli fastq 1t | 291,056,612 | 2.45x | 7.329 | 59.9 | 385.9 | 28.8 MB | PASS | 18/18 | PASS |
| 10 | integrated-cli-fastq-4t | ontzip-cli fastq 4t | 291,056,612 | 2.45x | 7.329 | 233.6 | 681.4 | 61.8 MB | PASS | 18/18 | PASS |

## FASTQ — `fastq_16s` (16S amplicon barcode05 (334,571 reads, 512,598,331 bases, extreme coverage))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | CoLoRd 1.2.1 -q org -p memory (4t) | 310,677,652 | 3.35x | 4.849 | — | — | — | — | — | baseline |
| — | _baseline_ | SPRING arm64 -c -l (1t) | 348,765,696 | 2.98x | 5.443 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF -l 9 | 492,040,937 | 2.11x | 7.679 | — | — | — | — | — | baseline |
| — | _baseline_ | gzip -9 | 503,139,806 | 2.07x | 7.852 | — | — | — | — | — | baseline |
| — | _baseline_ | raw FASTQ (uncompressed) | 1,039,248,644 | 1.00x | 16.219 | — | — | — | — | — | baseline |
| 1 | integrated-cli-fastq-cons-1t | ontzip-cli fastq-cons 1t | 304,824,907 | 3.41x | 4.757 | 1.4 | 2.2 | 1.22 GB | PASS | 18/18 | PASS |
| 2 | integrated-cli-fastq-cons-4t | ontzip-cli fastq-cons 4t | 304,824,907 | 3.41x | 4.757 | 1.4 | 2.2 | 1.20 GB | PASS | 18/18 | PASS |
| 3 | integrated-fastq | src/fastq | 337,237,778 | 3.08x | 5.263 | 7.5* | 25.8* | 2.73 GB | PASS | 18/18 | PASS |
| 4 | integrated-cli-fastq-4t-64m | ontzip-cli fastq 64M 4t | 351,038,892 | 2.96x | 5.479 | 31.1 | 44.9 | 714.3 MB | PASS | 18/18 | PASS |
| 5 | integrated-cli-fastq-1t-32m | ontzip-cli fastq 32M 1t | 356,840,248 | 2.91x | 5.569 | 22.3 | 38.2 | 308.6 MB | PASS | 18/18 | PASS |
| 6 | integrated-cli-fastq-4t-32m | ontzip-cli fastq 32M 4t | 356,840,248 | 2.91x | 5.569 | 23.8 | 29.8 | 282.3 MB | PASS | 18/18 | PASS |
| 7 | integrated-cli-fastq-4t-16m | ontzip-cli fastq 16M 4t | 364,438,371 | 2.85x | 5.688 | 33.3 | 54.4 | 199.7 MB | PASS | 18/18 | PASS |
| 8 | integrated-cli-auto-4t | ontzip-cli auto 4t | 399,797,120 | 2.60x | 6.240 | 118.9 | 446.8 | 73.5 MB | PASS | 18/18 | PASS |
| 9 | integrated-cli-fastq-1t | ontzip-cli fastq 1t | 399,797,120 | 2.60x | 6.240 | 54.2 | 337.8 | 36.2 MB | PASS | 18/18 | PASS |
| 10 | integrated-cli-fastq-4t | ontzip-cli fastq 4t | 399,797,120 | 2.60x | 6.240 | 251.1 | 555.0 | 72.2 MB | PASS | 18/18 | PASS |

## POD5 — `pod5` (Native POD5 (208 reads, 654,130,945 samples, 556,222,416 B))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/sample | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | FLAC 1.5.0 -8 | 553,602,435 | 1.00x | 6.771 | — | — | — | — | — | baseline |
| — | _baseline_ | POD5 VBZ (sum) | 553,997,927 | 1.00x | 6.775 | — | — | — | — | — | baseline |
| — | _baseline_ | POD5 VBZ (original .pod5) | 556,222,416 | 1.00x | 6.803 | — | — | — | — | — | baseline |
| 1 | integrated-cli-pod5-1t | ontzip-cli pod5 1t | 511,722,541 | 1.09x | 6.258 | 7.1 | 27.2 | 1.45 GB | PASS | 15/15 | PASS |
| 2 | integrated-cli-pod5-4t | ontzip-cli pod5 4t | 511,722,541 | 1.09x | 6.258 | 12.9 | 51.4 | 1.48 GB | PASS | 15/15 | PASS |
| 3 | integrated-cli-auto-4t | ontzip-cli auto 4t | 525,714,496 | 1.06x | 6.429 | 44.9 | 112.5 | 1.99 GB | PASS | 15/15 | PASS |

## POD5 — `pod5_wave1` (POD5/VBZ baseline file (966 reads, 282,753,070 samples, 245,311,232 B))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/sample | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | FLAC 1.5.0 -8 | 242,558,776 | 1.01x | 6.863 | — | — | — | — | — | baseline |
| — | _baseline_ | POD5 VBZ (sum) | 244,780,185 | 1.00x | 6.926 | — | — | — | — | — | baseline |
| — | _baseline_ | POD5 VBZ (original .pod5) | 245,311,232 | 1.00x | 6.941 | — | — | — | — | — | baseline |
| — | _baseline_ | zstd 1.6.0 --ultra -22 -T1 | 288,690,528 | 0.85x | 8.168 | — | — | — | — | — | baseline |
| 1 | integrated-cli-pod5-1t | ontzip-cli pod5 1t | 230,175,242 | 1.07x | 6.512 | 3.8 | 31.6 | 545.9 MB | PASS | 15/15 | PASS |
| 2 | integrated-cli-pod5-4t | ontzip-cli pod5 4t | 230,175,242 | 1.07x | 6.512 | 12.8 | 42.3 | 549.8 MB | PASS | 15/15 | PASS |

## BAM — `bam` (Real ONT chr20 aligned BAM (14,990 records, 224,492,945 bases, 207,601,904 B BGZF))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | CRAM v3.1 level 9 (samtools 1.25) | 109,816,467 | 1.89x | 3.913 | — | — | — | — | — | baseline |
| — | _baseline_ | CRAM v3.1 default | 110,211,169 | 1.88x | 3.927 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF level 9 (samtools view -b -O bam,level=9) | 197,811,852 | 1.05x | 7.049 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF default (samtools view -b) | 207,540,478 | 1.00x | 7.396 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF (original .bam) | 207,601,904 | 1.00x | 7.398 | — | — | — | — | — | baseline |
| 1 | integrated-cli-bam2-ref-4t | ontzip-cli bam2 --ref 4t | 96,243,396 | 2.16x | 3.430 | 0.5 | 0.5 | 589.3 MB | PASS | 17/17 +2/2 | PASS |
| 2 | integrated-cli-bam2-4t | ontzip-cli bam2 4t | 103,968,744 | 2.00x | 3.705 | 0.5 | 0.5 | 760.1 MB | PASS | 17/17 | PASS |
| 3 | integrated-cli-bam-ref-1t | ontzip-cli bam --ref 1t | 109,754,801 | 1.89x | 3.911 | 29.3 | 114.3 | 447.6 MB | PASS | 17/17 +2/2 | PASS |
| 4 | integrated-cli-bam-ref-4t | ontzip-cli bam --ref 4t | 109,754,801 | 1.89x | 3.911 | 100.3 | 357.7 | 805.9 MB | PASS | 17/17 +2/2 | PASS |
| 5 | integrated-cli-auto-4t | ontzip-cli auto 4t | 117,063,263 | 1.77x | 4.172 | 12.8 | 473.8 | 1.09 GB | PASS | 17/17 | PASS |
| 6 | integrated-cli-bam-1t | ontzip-cli bam 1t | 117,063,263 | 1.77x | 4.172 | 5.1 | 140.7 | 496.1 MB | PASS | 17/17 | PASS |
| 7 | integrated-cli-bam-4t | ontzip-cli bam 4t | 117,063,263 | 1.77x | 4.172 | 13.0 | 468.8 | 1.04 GB | PASS | 17/17 | PASS |

## BAM — `bam_normal` (Real ONT aligned BAM (7,642 records, 97,084,611 bases, 90,012,452 B BGZF))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | CRAM v3.1 level 9 (samtools 1.25) | 48,047,252 | 1.87x | 3.959 | — | — | — | — | — | baseline |
| — | _baseline_ | CRAM v3.1 default | 48,205,626 | 1.87x | 3.972 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF level 9 | 85,915,615 | 1.05x | 7.080 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF default | 90,013,463 | 1.00x | 7.417 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF (original .bam) | 90,012,452 | 1.00x | 7.417 | — | — | — | — | — | baseline |
| 1 | integrated-cli-bam2-ref-4t | ontzip-cli bam2 --ref 4t | 43,297,186 | 2.08x | 3.568 | 0.8 | 0.7 | 575.6 MB | PASS | 17/17 +2/2 | PASS |
| 2 | integrated-cli-bam2-4t | ontzip-cli bam2 4t | 47,270,872 | 1.90x | 3.895 | 0.8 | 0.7 | 599.9 MB | PASS | 17/17 | PASS |
| 3 | integrated-cli-bam-ref-1t | ontzip-cli bam --ref 1t | 48,523,856 | 1.86x | 3.998 | 25.7 | 105.8 | 336.3 MB | PASS | 17/17 +2/2 | PASS |
| 4 | integrated-cli-bam-ref-4t | ontzip-cli bam --ref 4t | 48,523,856 | 1.86x | 3.998 | 55.0 | 155.4 | 701.7 MB | PASS | 17/17 +2/2 | PASS |
| 5 | integrated-cli-auto-4t | ontzip-cli auto 4t | 52,358,745 | 1.72x | 4.314 | 7.3 | 345.3 | 982.1 MB | PASS | 17/17 | PASS |
| 6 | integrated-cli-bam-1t | ontzip-cli bam 1t | 52,358,745 | 1.72x | 4.314 | 6.0 | 258.4 | 348.2 MB | PASS | 17/17 | PASS |
| 7 | integrated-cli-bam-4t | ontzip-cli bam 4t | 52,358,745 | 1.72x | 4.314 | 9.3 | 451.6 | 830.5 MB | PASS | 17/17 | PASS |

## BAM — `bam_demo` (Real ONT aligned BAM (6,632 records, 71,426,197 bases, 69,977,139 B BGZF))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | CRAM v3.1 level 9 (samtools 1.25) | 53,724,957 | 1.30x | 6.017 | — | — | — | — | — | baseline |
| — | _baseline_ | CRAM v3.1 default | 53,936,768 | 1.30x | 6.041 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF level 9 | 66,487,515 | 1.05x | 7.447 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF default | 69,978,547 | 1.00x | 7.838 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF (original .bam) | 69,977,139 | 1.00x | 7.838 | — | — | — | — | — | baseline |
| 1 | integrated-cli-bam2-ref-4t | ontzip-cli bam2 --ref 4t | 35,435,672 | 1.97x | 3.969 | 0.8 | 1.0 | 1.03 GB | PASS | 17/17 +2/2 | PASS |
| 2 | integrated-cli-bam2-4t | ontzip-cli bam2 4t | 37,072,262 | 1.89x | 4.152 | 0.7 | 1.0 | 591.2 MB | PASS | 17/17 | PASS |
| 3 | integrated-cli-bam-ref-1t | ontzip-cli bam --ref 1t | 39,582,837 | 1.77x | 4.433 | 22.6 | 58.9 | 943.4 MB | PASS | 17/17 +2/2 | PASS |
| 4 | integrated-cli-bam-ref-4t | ontzip-cli bam --ref 4t | 39,582,837 | 1.77x | 4.433 | 33.2 | 50.4 | 1.26 GB | PASS | 17/17 +2/2 | PASS |
| 5 | integrated-cli-auto-4t | ontzip-cli auto 4t | 39,967,311 | 1.75x | 4.476 | 12.4 | 514.5 | 906.1 MB | PASS | 17/17 | PASS |
| 6 | integrated-cli-bam-1t | ontzip-cli bam 1t | 39,967,311 | 1.75x | 4.476 | 5.1 | 198.7 | 345.7 MB | PASS | 17/17 | PASS |
| 7 | integrated-cli-bam-4t | ontzip-cli bam 4t | 39,967,311 | 1.75x | 4.476 | 15.4 | 519.9 | 734.8 MB | PASS | 17/17 | PASS |

## VCF — `vcf` (Real ONT happy small-variant VCF (HG002 HAC, 5,856,769 records, 1.16 GB raw, 102.3 MB BGZF))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/record | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | zstd -9 -T1 | 88,352,255 | 1.16x | 120.684 | — | — | — | — | — | baseline |
| — | _baseline_ | gzip -9 | 92,187,037 | 1.11x | 125.922 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF (original .vcf.gz) | 102,304,634 | 1.00x | 139.742 | — | — | — | — | — | baseline |
| — | _baseline_ | zstd -3 -T1 | 106,025,109 | 0.96x | 144.824 | — | — | — | — | — | baseline |
| 1 | integrated-cli-auto-4t | ontzip-cli auto 4t | 28,733,103 | 3.56x | 39.248 | 207.9 | 203.7 | 252.8 MB | PASS | 19/19 | PASS |
| 2 | integrated-cli-vcf-1t | ontzip-cli vcf 1t | 28,733,103 | 3.56x | 39.248 | 88.9 | 91.7 | 142.2 MB | PASS | 19/19 | PASS |
| 3 | integrated-cli-vcf-4t | ontzip-cli vcf 4t | 28,733,103 | 3.56x | 39.248 | 314.9 | 288.8 | 252.7 MB | PASS | 19/19 | PASS |

## TABLE — `table` (Parquet-shaped table: happy VCF first 200,000 records (11 columns, 46.3 MB PQT0))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/row | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | Parquet zstd L3 tuned (same 200k rows) | 3,789,747 | 12.22x | 151.590 | — | — | — | — | — | baseline |
| — | _baseline_ | raw PQT0 (uncompressed) | 46,308,825 | 1.00x | 1852.353 | — | — | — | — | — | baseline |
| 1 | integrated-cli-table-auto-4t | ontzip-cli table auto 4t | 2,679,418 | 17.28x | 107.177 | 5.5 | 68.1 | 211.2 MB | PASS | 11/11 | PASS |
| 2 | integrated-cli-table-columnar-4t | ontzip-cli table columnar 4t | 2,679,418 | 17.28x | 107.177 | 6.2 | 62.3 | 246.7 MB | PASS | 11/11 | PASS |

## REF — `ref` (Reference-guided FASTQ: demo_tumor primary reads (13,525 reads, 221,451,311 bases) + chr20.fna)

| Rank | Experiment | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | gzip -9 (of samtools fastq -T '*' stream) | 206,484,804 | 2.33x | 7.459 | — | — | — | — | — | baseline |
| — | _baseline_ | raw FASTQ (uncompressed) | 480,143,295 | 1.00x | 17.345 | — | — | — | — | — | baseline |
| 1 | integrated-cli-ref-auto-4t | ontzip-cli auto --ref 4t | 117,395,892 | 4.09x | 4.241 | 39.3 | 380.2 | 426.2 MB | PASS | 16/16 +2/2 | PASS |
| 2 | integrated-cli-ref-fastq-1t | ontzip-cli fastq --ref 1t | 117,395,892 | 4.09x | 4.241 | 26.5 | 217.1 | 370.1 MB | PASS | 16/16 +2/2 | PASS |
| 3 | integrated-cli-ref-fastq-4t | ontzip-cli fastq --ref 4t | 117,395,892 | 4.09x | 4.241 | 37.4 | 325.2 | 419.5 MB | PASS | 16/16 +2/2 | PASS |

## REF — `ref_normal` (Reference-guided FASTQ: demo_normal primary reads (7,154 reads, 94,737,381 bases) + chr20.fna)

| Rank | Experiment | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | gzip -9 (of samtools fastq -T '*' stream) | 89,243,093 | 2.30x | 7.536 | — | — | — | — | — | baseline |
| — | _baseline_ | raw FASTQ (uncompressed) | 205,247,791 | 1.00x | 17.332 | — | — | — | — | — | baseline |
| 1 | integrated-cli-ref-auto-4t | ontzip-cli auto --ref 4t | 51,050,705 | 4.02x | 4.311 | 22.9 | 287.0 | 429.7 MB | PASS | 16/16 +2/2 | PASS |
| 2 | integrated-cli-ref-fastq-1t | ontzip-cli fastq --ref 1t | 51,050,705 | 4.02x | 4.311 | 24.4 | 184.9 | 374.3 MB | PASS | 16/16 +2/2 | PASS |
| 3 | integrated-cli-ref-fastq-4t | ontzip-cli fastq --ref 4t | 51,050,705 | 4.02x | 4.311 | 26.1 | 334.0 | 427.1 MB | PASS | 16/16 +2/2 | PASS |

## REF — `ref_demo` (Reference-guided FASTQ: demo primary reads (3,781 reads, 60,558,067 bases; ~58% unmapped vs chr20) + chr20.fna)

| Rank | Experiment | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | gzip -9 (of samtools fastq -T '*' stream) | 59,081,048 | 2.25x | 7.805 | — | — | — | — | — | baseline |
| — | _baseline_ | raw FASTQ (uncompressed) | 132,838,968 | 1.00x | 17.549 | — | — | — | — | — | baseline |
| 1 | integrated-cli-ref-auto-4t | ontzip-cli auto --ref 4t | 40,190,961 | 3.31x | 5.309 | 18.6 | 263.0 | 411.4 MB | PASS | 16/16 +2/2 | PASS |
| 2 | integrated-cli-ref-fastq-1t | ontzip-cli fastq --ref 1t | 40,190,961 | 3.31x | 5.309 | 16.9 | 163.8 | 381.5 MB | PASS | 16/16 +2/2 | PASS |
| 3 | integrated-cli-ref-fastq-4t | ontzip-cli fastq --ref 4t | 40,190,961 | 3.31x | 5.309 | 27.0 | 275.9 | 423.2 MB | PASS | 16/16 +2/2 | PASS |

## REF — `ref_gm` (Reference-guided FASTQ fallback: gm24631_271 (3,886 reads, 123,012,560 bases; mostly unmapped) + chr20.fna)

| Rank | Experiment | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | gzip -9 | 111,431,629 | 2.21x | 7.247 | — | — | — | — | — | baseline |
| — | _baseline_ | gzip (original .fastq.gz) | 111,565,984 | 2.21x | 7.256 | — | — | — | — | — | baseline |
| 1 | integrated-cli-ref-auto-4t | ontzip-cli auto --ref 4t | 87,195,811 | 2.83x | 5.671 | 12.4 | 256.2 | 333.1 MB | PASS | 16/16 +2/2 | PASS |
| 2 | integrated-cli-ref-fastq-1t | ontzip-cli fastq --ref 1t | 87,195,811 | 2.83x | 5.671 | 7.0 | 88.3 | 353.2 MB | PASS | 16/16 +2/2 | PASS |
| 3 | integrated-cli-ref-fastq-4t | ontzip-cli fastq --ref 4t | 87,195,811 | 2.83x | 5.671 | 13.1 | 257.7 | 333.0 MB | PASS | 16/16 +2/2 | PASS |

## Edge-case matrix

### SIGNAL edge cases

| Experiment | Corpus | empty_input | empty_ontr | zero_sample_record | one_record | one_sample | max_int16 | all_zero_signal | multi_record | very_long_read_1m |
|---|---|---|---|---|---|---|---|---|---|---|
| integrated-cli-auto-4t | signal | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-signal-1t | signal | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-signal-4t | signal | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-signal-edge-4t | signal | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-signal-fast-4t | signal | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-signal-levels-4t | signal | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-signal-rice-4t | signal | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-signal-scm2-4t | signal | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-signal-speed-4t | signal | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-signal-speed-rice-4t | signal | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-signal | signal | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| sig-cm | signal | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| sig-dwell | signal | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| sig-edge | signal | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| sig-fast | signal | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| sig-kalman | signal | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| sig-levels | signal | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| sig-speed | signal | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |

### FASTQ edge cases

| Experiment | Corpus | empty_input | one_record | one_base | n_bases | lowercase_bases | crlf | missing_trailing_newline | plus_line_with_id | qual_starts_with_at_plus | header_with_description | multi_record | identical_reads | near_identical_reads | high_coverage_shared_prefix | homopolymer_long | qual_extremes | zero_length_seq | very_long_read_1m |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| fq-cm | fastq | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| fq-columnar | fastq | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| fq-compete | fastq | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| fq-dict | fastq | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| fq-overlap | fastq | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| fq-turbo | fastq | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-auto-4t | fastq | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-1t | fastq | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-1t-32m | fastq | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-4t | fastq | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-4t-16m | fastq | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-4t-32m | fastq | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-4t-64m | fastq | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-cons-1t | fastq | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-cons-4t | fastq | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-fastq | fastq | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-auto-4t | fastq_16s | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-1t | fastq_16s | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-1t-32m | fastq_16s | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-4t | fastq_16s | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-4t-16m | fastq_16s | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-4t-32m | fastq_16s | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-4t-64m | fastq_16s | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-cons-1t | fastq_16s | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-cons-4t | fastq_16s | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-fastq | fastq_16s | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-auto-4t | fastq_zymo | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-1t | fastq_zymo | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-1t-32m | fastq_zymo | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-4t | fastq_zymo | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-4t-16m | fastq_zymo | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-4t-32m | fastq_zymo | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-4t-64m | fastq_zymo | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-cons-1t | fastq_zymo | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-cons-4t | fastq_zymo | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-fastq | fastq_zymo | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |

### POD5 edge cases

| Experiment | Corpus | empty_input | one_read_8 | one_read_1 | two_reads | multi_read_16 | long_read_100k | many_reads_100k | max_int16 | all_zero_signal | truncated_header | truncated_half | truncated_footer | bad_magic | corrupt_footer | corrupt_middle |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| integrated-cli-auto-4t | pod5 | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS(reject) | PASS |
| integrated-cli-pod5-1t | pod5 | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS |
| integrated-cli-pod5-4t | pod5 | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS |
| integrated-cli-pod5-1t | pod5_wave1 | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS |
| integrated-cli-pod5-4t | pod5_wave1 | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS |

### BAM edge cases

| Experiment | Corpus | empty_input | minimal_empty_header | header_only | one_record | unmapped_read | aux_tags | multi_record | long_read_100k | zero_seq_read | truncated_bam | bad_magic | truncated_record | huge_block_size | bgzf_one_record | bgzf_header_only | bgzf_truncated | bgzf_corrupt |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| integrated-cli-auto-4t | bam | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-1t | bam | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-4t | bam | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-ref-1t | bam | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-ref-4t | bam | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam2-4t | bam | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam2-ref-4t | bam | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-auto-4t | bam_demo | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-1t | bam_demo | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-4t | bam_demo | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-ref-1t | bam_demo | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-ref-4t | bam_demo | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam2-4t | bam_demo | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam2-ref-4t | bam_demo | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-auto-4t | bam_normal | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-1t | bam_normal | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-4t | bam_normal | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-ref-1t | bam_normal | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-ref-4t | bam_normal | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam2-4t | bam_normal | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam2-ref-4t | bam_normal | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |

### VCF edge cases

| Experiment | Corpus | empty_input | header_only | one_record | multi_record | no_header | crlf | no_final_newline | long_info_64k | long_info_100k | long_id_70k | long_sample_70k | lowercase_bases | symbolic_alt | two_samples | truncated_record | binary_garbage | bgzf_one_record | bgzf_truncated | bgzf_corrupt |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| integrated-cli-auto-4t | vcf | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-vcf-1t | vcf | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-vcf-4t | vcf | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) |

### TABLE edge cases

| Experiment | Corpus | empty_input | zero_rows | one_row | mixed_types | binary_col | many_rows | long_string_100k | zero_cols | bad_magic | truncated | trailing_garbage |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| integrated-cli-table-auto-4t | table | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) |
| integrated-cli-table-columnar-4t | table | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) |

### REF edge cases

| Experiment | Corpus | empty_input | one_record_match | one_base | ref_mismatch | empty_ref | ref_header_only | ref_lowercase_n | ref_shorter_than_read | ref_crlf | ref_with_description | reverse_complement | reads_with_n_lowercase | multi_record | crlf_fastq | missing_trailing_newline | long_read_256k |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| integrated-cli-ref-auto-4t | ref | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-fastq-1t | ref | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-fastq-4t | ref | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-auto-4t | ref_demo | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-fastq-1t | ref_demo | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-fastq-4t | ref_demo | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-auto-4t | ref_gm | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-fastq-1t | ref_gm | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-fastq-4t | ref_gm | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-auto-4t | ref_normal | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-fastq-1t | ref_normal | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-fastq-4t | ref_normal | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |

## Failures and repro commands

_No failures._

## Notes

- `*` MB/s values are codec-only times reported by the bench binary (`ontz-bench encode_ns=<u64>` / `decode_ns=<u64>` on stderr, measured around `encode_into`/`decode_into`). Unmarked values are end-to-end wall time including pipe I/O. `results.json` also records wall and child-CPU times for every run.
- `bits/sample = compressed_bytes * 8 / samples`; `bits/base = compressed_bytes * 8 / bases` (per-corpus unit counts are in the corpus summary lines above and in `results.json`).
- Baseline numbers are from `docs/BENCHMARKS.md` and E2's Wave 2 baseline measurements (same host).
- Full structured results: `results.json` in this directory.
