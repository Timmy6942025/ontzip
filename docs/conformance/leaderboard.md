# ONTZ codec conformance leaderboard

> **Historical output (generated 2026-12-30T04:15:27Z, measured on Blood v0.0.26, build `1378263d…`).**
> Current build (Wave 8R readiness on main `6379e87`, 2026-12-30, Blood v0.0.28):
> `build/ontzip` 11,333,923 B sha256 `8494d77e…`; `build/ontzip-linux` 11,700,128 B sha256
> `b2883590…`; `blood check` ok, `blood lint` 0 findings (1 advice), `blood test --timeout 120`
> 276/276, `selftest` 34/34, legacy conformance 49/49; x86-64 Linux runtime verified on GitHub
> Actions `ubuntu-latest` (run 52866886525, 2026-12-31: asset sha256 verified, selftest 34/34,
> corpus selftest OK, legacy conformance 49/49, 7 byte-exact round-trips); encoder outputs are
> byte-identical to the v0.0.26 build of the same tree (28/28 A/B fixture/codec cases + ONTC
> tiny archive + corpus encodes). The full conformance matrix below was not re-run for the
> compiler upgrade or Wave 8R; `tools/conformance.py` now labels the host as Blood v0.0.28 for
> future runs.

Generated: 2026-12-30T04:15:27Z  
Host: macOS arm64 (Apple M4 Pro), Blood v0.0.26  
Runner: `tools/conformance.sh` (`tools/conformance.py`) — stdio-v1 bench protocol  
Build: `build/ontzip` sha256 `1378263de00283cb…` (11,515,395 B, mtime 2026-12-30T02:23:09Z)  

## Method

- Corpora are loaded in memory (ONTR read directly; gzip FASTQ via `gzip -dc`; plain FASTQ read; POD5 read; BAM via `gzip -dc` of the BGZF file = raw uncompressed BAM stream; VCF via `gzip -dc` of the BGZF `.vcf.gz` = raw VCF text; BED plain or `gzip -dc` of `.bed.gz`; CRAM input = the BGZF `.bam` file path + `--ref`, decoded SAM compared to `samtools view -h --no-PG -T ref`; FAST5/SLOW5/BLOW5 read as whole files; table = PQT0 columnar interchange file; `--ref` FASTQ via `samtools fastq -T '*'` of the BAM) and piped to the codec's `encode` and `decode` over stdin/stdout (CRAM and signal-sf encode take a file path). No decompressed corpus is written to disk.
- `MB/s = raw input bytes / seconds` (single process). `*` = codec-only time reported by the bench binary on stderr (`ontz-bench encode_ns=<u64>` / `decode_ns=<u64>`, measured around `encode_into`/`decode_into`); unmarked = end-to-end wall time including pipe I/O. Peak RSS is the child's `ru_maxrss` from `wait4` (max of encode and decode).
- Round-trip = decoded bytes are byte-identical to the expected raw bytes and SHA-256 matches. For `bam`, raw = uncompressed BAM stream (`BAM\1` + header + records); the original BGZF `.bam` is also encoded and its decoded output checked against the same raw stream (`BGZF` column/check). For `vcf`, raw = raw VCF text (`gzip -dc` of the BGZF `.vcf.gz`); the original BGZF `.vcf.gz` is also encoded and its decoded output checked against the same raw text. For `bed`, raw = plain BED; `.bed.gz`/BGZF input is also encoded and must decode to the same plain BED. For `cram`, the input is the BGZF `.bam` file + `--ref`; decoded SAM is compared to `samtools view -h --no-PG -T ref` after stripping regenerated MD/NM tags and sorting optional tags. Ratio for `bam`/`vcf`/`cram` is vs the original BGZF file size; for other corpora ratio is vs raw bytes.
- For `ref`, the FASTQ bytes are the round-trip payload and the reference FASTA is passed via `--ref {ref}` to both encode and decode. Extra checks: decode without `--ref` and decode with a wrong reference must fail cleanly (or round-trip via raw fallback).
- Per-adapter timeout: `fastq-cons` (FQZ5) uses 7200 s per process at 1 thread and 5400 s at 4 threads (consensus encoding on high-coverage corpora is slow); `bam2` 7200 s; `fastq-nn` (FQZ9) 5400 s (7200 s for 16S); `signal-sf` 3600–21600 s (`plasmid_v3` 8t 21600 s; `plasmid`/`chrom` 5400 s); `cram` 5400 s; `blow5` 5400 s; `blow5-sf` 2400–7200 s; `fast5`/`fast5-sf`/`slow5` 1800 s; `bed` 1200 s; every other adapter uses the runner timeout (default 600 s).
- Timings were measured on a shared machine with concurrent benchmark load; compressed sizes, ratios, round-trip checks and edge cases are deterministic and unaffected, while MB/s and RSS numbers are pessimistic.
- Edge cases: signal (9), FASTQ (18: adds identical/near-identical/high-coverage reads, homopolymer, quality extremes, zero-length seq), POD5 (15: valid tiny .pod5 files incl. 100k-read skeleton + empty/truncated/corrupt), BAM (17: header-only, unmapped, aux tags, multi-record, zero-seq, truncated/corrupt, BGZF-wrapped), VCF (19: header-only, SNV/indel/symbolic records, no-header, CRLF, no-final-newline, 64 KB/100 KB INFO, 70 KB ID/sample, lowercase, 2 samples, truncated, garbage, BGZF-wrapped/truncated/corrupt), table (11: zero rows/cols, mixed string/int64/double/bool/binary columns, 1000 rows, 100 KB string, bad magic, truncated, trailing garbage), ref (16: mismatch, empty/header-only/lowercase-N/short/CRLF refs, reverse complement, long read), BED (12: BED3/6/12/18, CRLF, no final newline, header-only, malformed, binary, gzip/BGZF), CRAM (17: empty/header-only/one/multi-record, unmapped, aux tags, 100k read, zero-seq, truncated/corrupt BAM, BGZF-wrapped/truncated/corrupt), FASTQ-NN (13: FQZ9 UUID FASTQ, quality alphabet bounds, non-UUID/uppercase UUID, plus text, CRLF, gzip, truncated, garbage), FAST5 (6: valid fixture, empty/truncated/bad magic/trailing/flip), SLOW5 (6: valid fixture, empty/truncated/bad magic/trailing/flip). `allow_reject` cases pass on byte-exact round-trip or a clean rejection (no signal/trap).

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
VCF corpus `vcf_tier1`: 25,738,211 B BGZF (154,770,760 B raw VCF), 74,012 records, 102 header lines, 1 samples, sha256 raw `acb72e39b603bfdb…`  
VCF corpus `vcf_sup`: 44,040,868 B BGZF (546,000,094 B raw VCF), 35,807 records, 286 header lines, 1 samples, sha256 raw `787c06c909a44a52…`  
TABLE corpus `table`: 46,308,825 B PQT0, 200,000 rows, 11 columns, sha256 `e4960af6954da1e4…`  
BED corpus `bed_giab`: 166,794,900 B source (166,794,900 B raw BED), 5,856,769 lines, 0 header lines, max 5 columns, sha256 raw `8ec49d7aaec8f668…`  
BED corpus `bed_pileup`: 55,948,955 B source (417,539,127 B raw BED), 5,237,433 lines, 0 header lines, max 18 columns, sha256 raw `acff2922d6800980…`  
CRAM corpus `cram`: 207,601,904 B BGZF BAM input, 14,990 records, 224,492,945 bases, sha256 input `3d11695b9c7b6110…`; ref `corpora/wave2/chr20.fna` 65,518,244 B, sha256 `0ff3eab72be69fad…`; decoded SAM compared to samtools  
FAST5 corpus `fast5_paf`: 149,411,680 B, sha256 `06bc10ba394d7dbc…`  
FAST5 corpus `fast5_ssm1`: 265,252 B, sha256 `89fac39846ba9c70…`  
SLOW5 corpus `slow5_test1`: 20,281,193 B, sha256 `f41de08b7720de47…`  
SLOW5 corpus `blow5_uhr`: 719,411,836 B, sha256 `bce9ba28305cf477…`  
SLOW5 corpus `blow5_paf`: 97,491,274 B, sha256 `10e12464ac65e55a…`  
REF corpus `ref`: 480,143,295 B FASTQ, 13,525 records, 221,451,311 bases, sha256 `516dd4e999c88e63…`; ref `corpora/wave2/chr20.fna` 65,518,244 B, 64,444,167 bases, sha256 `0ff3eab72be69fad…`  
REF corpus `ref_normal`: 205,247,791 B FASTQ, 7,154 records, 94,737,381 bases, sha256 `032991fdfacb317a…`; ref `corpora/wave2/chr20.fna` 65,518,244 B, 64,444,167 bases, sha256 `0ff3eab72be69fad…`  
REF corpus `ref_demo`: 132,838,968 B FASTQ, 3,781 records, 60,558,067 bases, sha256 `20c670ea19d90485…`; ref `corpora/wave2/chr20.fna` 65,518,244 B, 64,444,167 bases, sha256 `0ff3eab72be69fad…`  
REF corpus `ref_gm`: 246,637,171 B FASTQ, 3,886 records, 123,012,560 bases, sha256 `417e1b94156214b5…`; ref `corpora/wave2/chr20.fna` 65,518,244 B, 64,444,167 bases, sha256 `0ff3eab72be69fad…`  

## SIGNAL — `signal` (ONTR v1 signal subset (242 reads, 69,097,518 samples))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/sample | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | POD5 VBZ (sum) | 59,830,803 | 2.31x | 6.927 | — | — | — | — | — | baseline |
| — | _baseline_ | Delta+zigzag H0 bound | — (bound) | 2.39x | 6.697 | — | — | — | — | — | baseline |
| 1 | integrated-cli-signal-sf-ss-4t | ontzip-cli signal-sf ss_128 4t | 55,669,815 | 2.48x | 6.445 | 11.7 | 12.6 | 365.2 MB | PASS | 9/9 +2/2 | PASS |
| 2 | integrated-signal | src/signal | 56,055,846 | 2.47x | 6.490 | 15.0* | 327.8* | 416.5 MB | PASS | 9/9 | PASS |
| 3 | sig-cm | blood-harness | 56,071,340 | 2.46x | 6.492 | 43.0* | 40.9* | 418.3 MB | PASS | 9/9 | PASS |
| 4 | integrated-cli-signal-scm2-4t | ontzip-cli signal-scm2 4t | 56,092,001 | 2.46x | 6.494 | 17.8 | 247.1 | 208.0 MB | PASS | 9/9 | PASS |
| 5 | sig-edge | sig-edge | 56,221,896 | 2.46x | 6.509 | 60.9* | 68.3* | 410.7 MB | PASS | 9/9 | PASS |
| 6 | sig-levels | blood-harness | 56,229,696 | 2.46x | 6.510 | 57.4* | 55.3* | 498.3 MB | PASS | 9/9 | PASS |
| 7 | sig-kalman | blood-harness | 56,266,923 | 2.46x | 6.514 | 62.8* | 74.7* | 411.6 MB | PASS | 9/9 | PASS |
| 8 | integrated-cli-signal-1t | ontzip-cli signal-scm 1t | 56,273,581 | 2.46x | 6.515 | 59.6 | 66.4 | 37.5 MB | PASS | 9/9 | PASS |
| 9 | integrated-cli-signal-4t | ontzip-cli signal-scm 4t | 56,273,581 | 2.46x | 6.515 | 61.7 | 66.0 | 38.4 MB | PASS | 9/9 | PASS |
| 10 | integrated-cli-signal-edge-4t | ontzip-cli signal-edge 4t | 56,273,581 | 2.46x | 6.515 | 60.1 | 67.2 | 38.0 MB | PASS | 9/9 | PASS |
| 11 | integrated-cli-signal-levels-4t | ontzip-cli signal-levels 4t | 56,655,076 | 2.44x | 6.559 | 53.0 | 56.1 | 44.7 MB | PASS | 9/9 | PASS |
| 12 | sig-dwell | blood-harness | 56,732,772 | 2.44x | 6.568 | 138.4* | 422.9* | 416.0 MB | PASS | 9/9 | PASS |
| 13 | integrated-cli-auto-4t | ontzip-cli auto 4t | 56,818,260 | 2.43x | 6.578 | 94.5 | 225.6 | 30.5 MB | PASS | 9/9 | PASS |
| 14 | integrated-cli-signal-fast-4t | ontzip-cli signal-fast 4t | 56,818,260 | 2.43x | 6.578 | 125.2 | 230.7 | 30.5 MB | PASS | 9/9 | PASS |
| 15 | sig-fast | blood-harness | 56,854,897 | 2.43x | 6.583 | 102.3* | 123.8* | 499.1 MB | PASS | 9/9 | PASS |
| 16 | sig-speed | blood-harness | 57,324,492 | 2.41x | 6.637 | 185.6* | 627.0* | 408.5 MB | PASS | 9/9 | PASS |
| 17 | integrated-cli-signal-speed-4t | ontzip-cli signal-speed 4t | 57,364,988 | 2.41x | 6.642 | 150.0 | 313.7 | 34.4 MB | PASS | 9/9 | PASS |
| 18 | integrated-cli-signal-rice-4t | ontzip-cli signal-rice 4t | 58,399,679 | 2.37x | 6.761 | 102.3 | 190.5 | 30.3 MB | PASS | 9/9 | PASS |
| 19 | integrated-cli-signal-speed-rice-4t | ontzip-cli signal-speed-rice 4t | 58,911,689 | 2.35x | 6.821 | 260.1 | 337.9 | 33.5 MB | PASS | 9/9 | PASS |

## FASTQ — `fastq` (FASTQ gzip baseline (3,886 reads, 123,012,560 bases))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | gzip (original .fastq.gz) | 111,565,984 | 2.21x | 7.256 | — | — | — | — | — | baseline |
| — | _baseline_ | gzip -9 | 111,431,629 | 2.21x | 7.247 | — | — | — | — | — | baseline |
| — | _baseline_ | zstd -1 | 117,798,039 | 2.09x | 7.661 | — | — | — | — | — | baseline |
| — | _baseline_ | zstd -3 | 113,685,781 | 2.17x | 7.393 | — | — | — | — | — | baseline |
| — | _baseline_ | zstd -19 | 98,851,859 | 2.50x | 6.429 | — | — | — | — | — | baseline |
| — | _baseline_ | zstd --ultra -22 | 96,890,094 | 2.55x | 6.301 | — | — | — | — | — | baseline |
| 1 | integrated-cli-fastq-nn-gm-4t | ontzip-cli fastq-nn gm 4t | 76,417,107 | 3.23x | 4.970 | 1.2 | 0.8 | 1.62 GB | PASS | 13/13 +2/2 | PASS |
| 2 | integrated-cli-fastq-nn-v2-gm-4t | ontzip-cli fastq-nn v2 gm 4t | 77,933,887 | 3.16x | 5.068 | 1.1 | 1.1 | 1.45 GB | PASS | 13/13 +2/2 | PASS |
| 3 | integrated-cli-fastq-cons-1t | ontzip-cli fastq-cons 1t | 81,856,090 | 3.01x | 5.323 | 0.9 | 1.9 | 1.05 GB | PASS | 18/18 | PASS |
| 4 | integrated-cli-fastq-cons-4t | ontzip-cli fastq-cons 4t | 81,856,090 | 3.01x | 5.323 | 0.9 | 1.9 | 894.8 MB | PASS | 18/18 | PASS |
| 5 | fq-cm | blood-harness | 81,940,062 | 3.01x | 5.329 | 3.7* | 3.2* | 1.44 GB | PASS | 18/18 | PASS |
| 6 | integrated-fastq | src/fastq | 84,033,923 | 2.93x | 5.465 | 18.1* | 64.2* | 652.1 MB | PASS | 18/18 | PASS |
| 7 | fq-turbo | blood-harness | 84,033,924 | 2.93x | 5.465 | 26.9* | 95.5* | 646.8 MB | PASS | 18/18 | PASS |
| 8 | fq-overlap | blood-harness | 84,083,787 | 2.93x | 5.468 | 48.9* | 52.8* | 1.29 GB | PASS | 18/18 | PASS |
| 9 | fq-compete | blood-harness | 85,225,687 | 2.89x | 5.543 | 112.0* | 205.1* | 1.13 GB | PASS | 18/18 | PASS |
| 10 | integrated-cli-fastq-4t-64m | ontzip-cli fastq 64M 4t | 85,626,905 | 2.88x | 5.569 | 22.9 | 46.1 | 323.6 MB | PASS | 18/18 | PASS |
| 11 | fq-columnar | blood-harness | 86,179,828 | 2.86x | 5.605 | 156.4* | 354.6* | 547.9 MB | PASS | 18/18 | PASS |
| 12 | integrated-cli-fastq-1t-32m | ontzip-cli fastq 32M 1t | 86,705,711 | 2.84x | 5.639 | 21.3 | 80.0 | 244.0 MB | PASS | 18/18 | PASS |
| 13 | integrated-cli-fastq-4t-32m | ontzip-cli fastq 32M 4t | 86,705,711 | 2.84x | 5.639 | 13.7 | 51.6 | 256.3 MB | PASS | 18/18 | PASS |
| 14 | integrated-cli-auto-4t | ontzip-cli auto 4t | 87,700,166 | 2.81x | 5.703 | 182.9 | 375.3 | 59.7 MB | PASS | 18/18 | PASS |
| 15 | integrated-cli-fastq-1t | ontzip-cli fastq 1t | 87,700,166 | 2.81x | 5.703 | 99.0 | 204.1 | 30.2 MB | PASS | 18/18 | PASS |
| 16 | integrated-cli-fastq-4t | ontzip-cli fastq 4t | 87,700,166 | 2.81x | 5.703 | 220.7 | 487.2 | 59.8 MB | PASS | 18/18 | PASS |
| 17 | integrated-cli-fastq-4t-16m | ontzip-cli fastq 16M 4t | 87,984,658 | 2.80x | 5.722 | 18.7 | 90.2 | 199.6 MB | PASS | 18/18 | PASS |
| 18 | fq-dict | blood-harness | 90,563,210 | 2.72x | 5.890 | 44.5* | 49.1* | 1.02 GB | PASS | 18/18 | PASS |

## FASTQ — `fastq_zymo` (Zymo gut mock community (200,000 reads, 317,695,885 bases, 8 bacteria ~20x+))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | CoLoRd 1.2.1 -q org -p memory (4t) | 183,765,606 | 3.87x | 4.627 | — | — | — | — | — | baseline |
| — | _baseline_ | SPRING arm64 -c -l -g (1t) | 207,489,536 | 3.43x | 5.225 | — | — | — | — | — | baseline |
| — | _baseline_ | zstd 1.6.0 --ultra -22 -T1 | 209,193,546 | 3.40x | 5.268 | — | — | — | — | — | baseline |
| — | _baseline_ | gzip -9 | 273,403,797 | 2.60x | 6.885 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF -l 9 | 282,121,447 | 2.52x | 7.104 | — | — | — | — | — | baseline |
| — | _baseline_ | gzip (original .fastq.gz) | 284,634,034 | 2.50x | 7.167 | — | — | — | — | — | baseline |
| 1 | integrated-cli-fastq-nn-zymo-4t | ontzip-cli fastq-nn zymo 4t | 155,009,073 | 4.59x | 3.903 | 1.3 | 1.2 | 2.44 GB | PASS | 13/13 +2/2 | PASS |
| 2 | integrated-cli-fastq-cons-1t | ontzip-cli fastq-cons 1t | 168,120,059 | 4.23x | 4.233 | 1.6 | 1.8 | 1.04 GB | PASS | 18/18 | PASS |
| 3 | integrated-cli-fastq-cons-4t | ontzip-cli fastq-cons 4t | 168,120,059 | 4.23x | 4.233 | 1.6 | 1.7 | 1.02 GB | PASS | 18/18 | PASS |
| 4 | integrated-fastq | src/fastq | 173,643,218 | 4.10x | 4.373 | 22.0* | 85.7* | 1.79 GB | PASS | 18/18 | PASS |
| 5 | integrated-cli-fastq-4t-64m | ontzip-cli fastq 64M 4t | 180,514,770 | 3.94x | 4.546 | 21.3 | 30.2 | 260.3 MB | PASS | 18/18 | PASS |
| 6 | integrated-cli-fastq-1t-32m | ontzip-cli fastq 32M 1t | 185,447,162 | 3.84x | 4.670 | 27.1 | 72.5 | 158.0 MB | PASS | 18/18 | PASS |
| 7 | integrated-cli-fastq-4t-32m | ontzip-cli fastq 32M 4t | 185,447,162 | 3.84x | 4.670 | 15.9 | 70.9 | 179.7 MB | PASS | 18/18 | PASS |
| 8 | integrated-cli-fastq-4t-16m | ontzip-cli fastq 16M 4t | 190,805,190 | 3.73x | 4.805 | 26.0 | 95.3 | 99.7 MB | PASS | 18/18 | PASS |
| 9 | integrated-cli-auto-4t | ontzip-cli auto 4t | 291,056,612 | 2.45x | 7.329 | 152.0 | 404.2 | 61.6 MB | PASS | 18/18 | PASS |
| 10 | integrated-cli-fastq-1t | ontzip-cli fastq 1t | 291,056,612 | 2.45x | 7.329 | 112.2 | 324.9 | 32.0 MB | PASS | 18/18 | PASS |
| 11 | integrated-cli-fastq-4t | ontzip-cli fastq 4t | 291,056,612 | 2.45x | 7.329 | 238.3 | 527.2 | 65.1 MB | PASS | 18/18 | PASS |

## FASTQ — `fastq_16s` (16S amplicon barcode05 (334,571 reads, 512,598,331 bases, extreme coverage))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | CoLoRd 1.2.1 -q org -p memory (4t) | 310,677,652 | 3.35x | 4.849 | — | — | — | — | — | baseline |
| — | _baseline_ | SPRING arm64 -c -l (1t) | 348,765,696 | 2.98x | 5.443 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF -l 9 | 492,040,937 | 2.11x | 7.679 | — | — | — | — | — | baseline |
| — | _baseline_ | gzip -9 | 503,139,806 | 2.07x | 7.852 | — | — | — | — | — | baseline |
| — | _baseline_ | raw FASTQ (uncompressed) | 1,039,248,644 | 1.00x | 16.219 | — | — | — | — | — | baseline |
| 1 | integrated-cli-fastq-nn-16s-4t | ontzip-cli fastq-nn 16s 4t | 270,169,721 | 3.85x | 4.216 | 0.8 | 0.8 | 2.97 GB | PASS | 13/13 +2/2 | PASS |
| 2 | integrated-cli-fastq-cons-1t | ontzip-cli fastq-cons 1t | 304,824,907 | 3.41x | 4.757 | 1.1 | 2.6 | 1.03 GB | PASS | 18/18 | PASS |
| 3 | integrated-cli-fastq-cons-4t | ontzip-cli fastq-cons 4t | 304,824,907 | 3.41x | 4.757 | 1.1 | 2.7 | 1.05 GB | PASS | 18/18 | PASS |
| 4 | integrated-fastq | src/fastq | 337,237,778 | 3.08x | 5.263 | 32.8* | 30.9* | 3.22 GB | PASS | 18/18 | PASS |
| 5 | integrated-cli-fastq-4t-64m | ontzip-cli fastq 64M 4t | 351,038,892 | 2.96x | 5.479 | 12.4 | 26.3 | 960.5 MB | PASS | 18/18 | PASS |
| 6 | integrated-cli-fastq-1t-32m | ontzip-cli fastq 32M 1t | 356,840,248 | 2.91x | 5.569 | 21.3 | 32.9 | 379.0 MB | PASS | 18/18 | PASS |
| 7 | integrated-cli-fastq-4t-32m | ontzip-cli fastq 32M 4t | 356,840,248 | 2.91x | 5.569 | 20.8 | 28.2 | 383.2 MB | PASS | 18/18 | PASS |
| 8 | integrated-cli-fastq-4t-16m | ontzip-cli fastq 16M 4t | 364,438,371 | 2.85x | 5.688 | 34.0 | 52.6 | 198.0 MB | PASS | 18/18 | PASS |
| 9 | integrated-cli-auto-4t | ontzip-cli auto 4t | 399,797,120 | 2.60x | 6.240 | 132.7 | 391.1 | 71.6 MB | PASS | 18/18 | PASS |
| 10 | integrated-cli-fastq-1t | ontzip-cli fastq 1t | 399,797,120 | 2.60x | 6.240 | 120.4 | 310.4 | 37.7 MB | PASS | 18/18 | PASS |
| 11 | integrated-cli-fastq-4t | ontzip-cli fastq 4t | 399,797,120 | 2.60x | 6.240 | 222.0 | 530.1 | 71.5 MB | PASS | 18/18 | PASS |

## POD5 — `pod5` (Native POD5 (208 reads, 654,130,945 samples, 556,222,416 B))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/sample | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | FLAC 1.5.0 -8 | 553,602,435 | 1.00x | 6.771 | — | — | — | — | — | baseline |
| — | _baseline_ | POD5 VBZ (sum) | 553,997,927 | 1.00x | 6.775 | — | — | — | — | — | baseline |
| — | _baseline_ | POD5 VBZ (original .pod5) | 556,222,416 | 1.00x | 6.803 | — | — | — | — | — | baseline |
| 1 | integrated-cli-signal-sf-plasmid-v3-8t | ontzip-cli signal-sf plasmid_v3 8t | 498,773,529 | 1.12x | 6.100 | 0.7 | 0.8 | 3.88 GB | PASS | 15/15 +2/2 | PASS |
| 2 | integrated-cli-signal-sf-plasmid-4t | ontzip-cli signal-sf fast64 4t | 502,486,508 | 1.11x | 6.145 | 3.8 | 3.5 | 2.64 GB | PASS | 15/15 +2/2 | PASS |
| 3 | integrated-cli-pod5-1t | ontzip-cli pod5 1t | 511,722,541 | 1.09x | 6.258 | 13.8 | 128.6 | 1.71 GB | PASS | 15/15 | PASS |
| 4 | integrated-cli-pod5-4t | ontzip-cli pod5 4t | 511,722,541 | 1.09x | 6.258 | 31.3 | 203.4 | 1.92 GB | PASS | 15/15 | PASS |
| 5 | integrated-cli-auto-4t | ontzip-cli auto 4t | 525,714,496 | 1.06x | 6.429 | 48.0 | 106.0 | 1.29 GB | PASS | 15/15 | PASS |

## POD5 — `pod5_wave1` (POD5/VBZ baseline file (966 reads, 282,753,070 samples, 245,311,232 B))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/sample | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | FLAC 1.5.0 -8 | 242,558,776 | 1.01x | 6.863 | — | — | — | — | — | baseline |
| — | _baseline_ | POD5 VBZ (sum) | 244,780,185 | 1.00x | 6.926 | — | — | — | — | — | baseline |
| — | _baseline_ | POD5 VBZ (original .pod5) | 245,311,232 | 1.00x | 6.941 | — | — | — | — | — | baseline |
| — | _baseline_ | zstd 1.6.0 --ultra -22 -T1 | 288,690,528 | 0.85x | 8.168 | — | — | — | — | — | baseline |
| 1 | integrated-cli-signal-sf-chrom-4t | ontzip-cli signal-sf chrom_128 4t | 226,750,552 | 1.08x | 6.416 | 1.9 | 2.6 | 1.77 GB | PASS | 15/15 +2/2 | PASS |
| 2 | integrated-cli-pod5-1t | ontzip-cli pod5 1t | 230,175,242 | 1.07x | 6.512 | 9.6 | 129.3 | 545.8 MB | PASS | 15/15 | PASS |
| 3 | integrated-cli-pod5-4t | ontzip-cli pod5 4t | 230,175,242 | 1.07x | 6.512 | 30.3 | 238.5 | 634.2 MB | PASS | 15/15 | PASS |
| 4 | integrated-cli-auto-4t | ontzip-cli auto 4t | 232,393,550 | 1.06x | 6.575 | 58.9 | 123.1 | 601.0 MB | PASS | 15/15 | PASS |

## BAM — `bam` (Real ONT chr20 aligned BAM (14,990 records, 224,492,945 bases, 207,601,904 B BGZF))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | CRAM v3.1 level 9 (samtools 1.25) | 109,816,467 | 1.89x | 3.913 | — | — | — | — | — | baseline |
| — | _baseline_ | CRAM v3.1 default | 110,211,169 | 1.88x | 3.927 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF level 9 (samtools view -b -O bam,level=9) | 197,811,852 | 1.05x | 7.049 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF default (samtools view -b) | 207,540,478 | 1.00x | 7.396 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF (original .bam) | 207,601,904 | 1.00x | 7.398 | — | — | — | — | — | baseline |
| 1 | integrated-cli-bam2-ref-4t | ontzip-cli bam2 --ref 4t | 92,390,658 | 2.25x | 3.292 | 1.9 | 0.7 | 1.34 GB | PASS | 17/17 +2/2 | PASS |
| 2 | integrated-cli-bam2-4t | ontzip-cli bam2 4t | 100,452,877 | 2.07x | 3.580 | 1.9 | 0.6 | 1.22 GB | PASS | 17/17 | PASS |
| 3 | integrated-cli-bam-ref-1t | ontzip-cli bam --ref 1t | 109,754,801 | 1.89x | 3.911 | 34.5 | 134.6 | 452.5 MB | PASS | 17/17 +2/2 | PASS |
| 4 | integrated-cli-bam-ref-4t | ontzip-cli bam --ref 4t | 109,754,801 | 1.89x | 3.911 | 108.3 | 370.2 | 822.0 MB | PASS | 17/17 +2/2 | PASS |
| 5 | integrated-cli-auto-4t | ontzip-cli auto 4t | 117,063,263 | 1.77x | 4.172 | 26.2 | 714.5 | 1.16 GB | PASS | 17/17 | PASS |
| 6 | integrated-cli-bam-1t | ontzip-cli bam 1t | 117,063,263 | 1.77x | 4.172 | 8.6 | 333.0 | 410.4 MB | PASS | 17/17 | PASS |
| 7 | integrated-cli-bam-4t | ontzip-cli bam 4t | 117,063,263 | 1.77x | 4.172 | 21.5 | 529.2 | 1.14 GB | PASS | 17/17 | PASS |

## BAM — `bam_normal` (Real ONT aligned BAM (7,642 records, 97,084,611 bases, 90,012,452 B BGZF))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | CRAM v3.1 level 9 (samtools 1.25) | 48,047,252 | 1.87x | 3.959 | — | — | — | — | — | baseline |
| — | _baseline_ | CRAM v3.1 default | 48,205,626 | 1.87x | 3.972 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF level 9 | 85,915,615 | 1.05x | 7.080 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF default | 90,013,463 | 1.00x | 7.417 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF (original .bam) | 90,012,452 | 1.00x | 7.417 | — | — | — | — | — | baseline |
| 1 | integrated-cli-bam2-ref-4t | ontzip-cli bam2 --ref 4t | 41,968,443 | 2.14x | 3.458 | 1.6 | 0.5 | 1.06 GB | PASS | 17/17 +2/2 | PASS |
| 2 | integrated-cli-bam2-4t | ontzip-cli bam2 4t | 46,125,331 | 1.95x | 3.801 | 2.0 | 0.5 | 756.9 MB | PASS | 17/17 | PASS |
| 3 | integrated-cli-bam-ref-1t | ontzip-cli bam --ref 1t | 48,523,856 | 1.86x | 3.998 | 33.5 | 134.2 | 338.6 MB | PASS | 17/17 +2/2 | PASS |
| 4 | integrated-cli-bam-ref-4t | ontzip-cli bam --ref 4t | 48,523,856 | 1.86x | 3.998 | 74.2 | 249.4 | 718.9 MB | PASS | 17/17 +2/2 | PASS |
| 5 | integrated-cli-auto-4t | ontzip-cli auto 4t | 52,358,745 | 1.72x | 4.314 | 21.4 | 540.8 | 981.3 MB | PASS | 17/17 | PASS |
| 6 | integrated-cli-bam-1t | ontzip-cli bam 1t | 52,358,745 | 1.72x | 4.314 | 7.4 | 224.0 | 353.6 MB | PASS | 17/17 | PASS |
| 7 | integrated-cli-bam-4t | ontzip-cli bam 4t | 52,358,745 | 1.72x | 4.314 | 16.1 | 427.9 | 979.6 MB | PASS | 17/17 | PASS |

## BAM — `bam_demo` (Real ONT aligned BAM (6,632 records, 71,426,197 bases, 69,977,139 B BGZF))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | CRAM v3.1 level 9 (samtools 1.25) | 53,724,957 | 1.30x | 6.017 | — | — | — | — | — | baseline |
| — | _baseline_ | CRAM v3.1 default | 53,936,768 | 1.30x | 6.041 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF level 9 | 66,487,515 | 1.05x | 7.447 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF default | 69,978,547 | 1.00x | 7.838 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF (original .bam) | 69,977,139 | 1.00x | 7.838 | — | — | — | — | — | baseline |
| 1 | integrated-cli-bam2-ref-4t | ontzip-cli bam2 --ref 4t | 30,354,470 | 2.31x | 3.400 | 1.2 | 0.3 | 1.84 GB | PASS | 17/17 +2/2 | PASS |
| 2 | integrated-cli-bam2-4t | ontzip-cli bam2 4t | 32,525,323 | 2.15x | 3.643 | 2.6 | 0.5 | 703.2 MB | PASS | 17/17 | PASS |
| 3 | integrated-cli-bam-ref-1t | ontzip-cli bam --ref 1t | 39,582,837 | 1.77x | 4.433 | 25.1 | 85.9 | 945.8 MB | PASS | 17/17 +2/2 | PASS |
| 4 | integrated-cli-bam-ref-4t | ontzip-cli bam --ref 4t | 39,582,837 | 1.77x | 4.433 | 55.4 | 131.8 | 1.28 GB | PASS | 17/17 +2/2 | PASS |
| 5 | integrated-cli-auto-4t | ontzip-cli auto 4t | 39,967,311 | 1.75x | 4.476 | 32.4 | 666.7 | 911.9 MB | PASS | 17/17 | PASS |
| 6 | integrated-cli-bam-1t | ontzip-cli bam 1t | 39,967,311 | 1.75x | 4.476 | 8.1 | 249.9 | 359.1 MB | PASS | 17/17 | PASS |
| 7 | integrated-cli-bam-4t | ontzip-cli bam 4t | 39,967,311 | 1.75x | 4.476 | 22.3 | 515.1 | 916.1 MB | PASS | 17/17 | PASS |

## VCF — `vcf` (Real ONT happy small-variant VCF (HG002 HAC, 5,856,769 records, 1.16 GB raw, 102.3 MB BGZF))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/record | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | zstd -9 -T1 | 88,352,255 | 1.16x | 120.684 | — | — | — | — | — | baseline |
| — | _baseline_ | gzip -9 | 92,187,037 | 1.11x | 125.922 | — | — | — | — | — | baseline |
| — | _baseline_ | BGZF (original .vcf.gz) | 102,304,634 | 1.00x | 139.742 | — | — | — | — | — | baseline |
| — | _baseline_ | zstd -3 -T1 | 106,025,109 | 0.96x | 144.824 | — | — | — | — | — | baseline |
| 1 | integrated-cli-auto-4t | ontzip-cli auto 4t | 20,601,834 | 4.97x | 28.141 | 286.8 | 407.7 | 249.6 MB | PASS | 19/19 | PASS |
| 2 | integrated-cli-vcf-1t | ontzip-cli vcf 1t | 20,601,834 | 4.97x | 28.141 | 86.8 | 89.6 | 143.4 MB | PASS | 19/19 | PASS |
| 3 | integrated-cli-vcf-4t | ontzip-cli vcf 4t | 20,601,834 | 4.97x | 28.141 | 186.8 | 220.1 | 257.3 MB | PASS | 19/19 | PASS |

## VCF — `vcf_tier1` (GIAB HG002 SV Tier1 v0.6 VCF (74,012 records, 154.8 MB raw, 25.7 MB BGZF))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/record | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| 1 | integrated-cli-auto-4t | ontzip-cli auto 4t | 10,469,194 | 2.46x | 1131.621 | 21.5 | 519.1 | 657.5 MB | PASS | 19/19 | PASS |
| 2 | integrated-cli-vcf-1t | ontzip-cli vcf 1t | 10,469,194 | 2.46x | 1131.621 | 4.7 | 135.1 | 337.3 MB | PASS | 19/19 | PASS |
| 3 | integrated-cli-vcf-4t | ontzip-cli vcf 4t | 10,469,194 | 2.46x | 1131.621 | 17.9 | 497.2 | 618.8 MB | PASS | 19/19 | PASS |

## VCF — `vcf_sup` (GIAB HG002 SUP WF SV VCF (35,807 records, 546.0 MB raw, 44.0 MB BGZF))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/record | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| 1 | integrated-cli-auto-4t | ontzip-cli auto 4t | 20,639,970 | 2.13x | 4611.382 | 88.2 | 954.1 | 855.3 MB | PASS | 19/19 | PASS |
| 2 | integrated-cli-vcf-1t | ontzip-cli vcf 1t | 20,639,970 | 2.13x | 4611.382 | 15.5 | 301.9 | 376.5 MB | PASS | 19/19 | PASS |
| 3 | integrated-cli-vcf-4t | ontzip-cli vcf 4t | 20,639,970 | 2.13x | 4611.382 | 91.1 | 1039.9 | 856.5 MB | PASS | 19/19 | PASS |

## TABLE — `table` (Parquet-shaped table: happy VCF first 200,000 records (11 columns, 46.3 MB PQT0))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/row | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | Parquet zstd L3 tuned (same 200k rows) | 3,789,747 | 12.22x | 151.590 | — | — | — | — | — | baseline |
| — | _baseline_ | raw PQT0 (uncompressed) | 46,308,825 | 1.00x | 1852.353 | — | — | — | — | — | baseline |
| 1 | integrated-cli-table-auto-4t | ontzip-cli table auto 4t | 2,679,418 | 17.28x | 107.177 | 6.9 | 59.2 | 191.2 MB | PASS | 11/11 | PASS |
| 2 | integrated-cli-table-columnar-4t | ontzip-cli table columnar 4t | 2,679,418 | 17.28x | 107.177 | 7.1 | 60.3 | 192.0 MB | PASS | 11/11 | PASS |

## BED — `bed_giab` (GIAB HG001 happy BED5 (5,856,769 lines, 166.8 MB))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/line | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| 1 | integrated-cli-auto-4t | ontzip-cli auto 4t | 10,745,826 | 15.52x | 14.678 | 132.6 | 176.3 | 483.0 MB | PASS | 12/12 | PASS |
| 2 | integrated-cli-bed-4t | ontzip-cli bed 4t | 10,745,826 | 15.52x | 14.678 | 135.9 | 183.6 | 478.0 MB | PASS | 12/12 | PASS |

## BED — `bed_pileup` (Pileup BED18 gzip (5,237,433 lines, 417.5 MB raw, 55.9 MB BGZF))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/line | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| 1 | integrated-cli-auto-4t | ontzip-cli auto 4t | 7,134,583 | 58.52x | 10.898 | 260.7 | 401.6 | 985.2 MB | PASS | 12/12 | PASS |
| 2 | integrated-cli-bed-4t | ontzip-cli bed 4t | 7,134,583 | 58.52x | 10.898 | 310.4 | 479.8 | 989.7 MB | PASS | 12/12 | PASS |

## CRAM — `cram` (CRAM v3.1 v2: demo_tumor BAM (207.6 MB BGZF, 382.1 MB raw BAM) + chr20.fna; decoded SAM compared to samtools)

| Rank | Experiment | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| 1 | integrated-cli-cram-4t | ontzip-cli cram 4t | 109,229,271 | 1.90x | 3.892 | 30.5 | 138.0 | 709.3 MB | PASS | 17/17 +2/2 | PASS |

## FAST5 — `fast5_paf` (Native FAST5 PAF27096 (149.4 MB))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/byte | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| 1 | integrated-cli-fast5-sf-4t | ontzip-cli fast5-sf 4t | 92,943,292 | 1.61x | 4.976 | 0.5 | 2.5 | 747.2 MB | PASS | 6/6 | PASS |
| 2 | integrated-cli-fast5-4t | ontzip-cli fast5 4t | 93,610,396 | 1.60x | 5.012 | 1.3 | 37.2 | 514.1 MB | PASS | 6/6 | PASS |

## FAST5 — `fast5_ssm1` (Native FAST5 ssm1 fixture (265,252 B))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/byte | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| 1 | integrated-cli-fast5-4t | ontzip-cli fast5 4t | 55,685 | 4.76x | 1.679 | 4.7 | 11.0 | 14.5 MB | PASS | 6/6 | PASS |

## SLOW5 — `slow5_test1` (SLOW5 ASCII test1 (20.3 MB))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/byte | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| 1 | integrated-cli-slow5-4t | ontzip-cli slow5 4t | 4,048,238 | 5.01x | 1.597 | 9.6 | 44.2 | 117.0 MB | PASS | 6/6 | PASS |

## SLOW5 — `blow5_uhr` (BLOW5 UHR RNA004 20k (719.4 MB))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/byte | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| 1 | integrated-cli-blow5-sf-uhr-4t | ontzip-cli blow5-sf uhr 4t | 644,903,446 | 1.12x | 7.171 | 0.8 | 2.8 | 929.0 MB | PASS | 6/6 | PASS |
| 2 | integrated-cli-blow5-4t | ontzip-cli blow5 4t | 655,761,223 | 1.10x | 7.292 | 1.0 | 17.1 | 1.08 GB | PASS | 6/6 | PASS |

## SLOW5 — `blow5_paf` (BLOW5 PAF zstd svb (97.5 MB))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/byte | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| 1 | integrated-cli-blow5-sf-paf-4t | ontzip-cli blow5-sf paf 4t | 91,908,126 | 1.06x | 7.542 | 1.0 | 3.8 | 474.6 MB | PASS | 6/6 | PASS |
| 2 | integrated-cli-blow5-4t | ontzip-cli blow5 4t | 92,604,020 | 1.05x | 7.599 | 1.5 | 37.3 | 424.5 MB | PASS | 6/6 | PASS |

## REF — `ref` (Reference-guided FASTQ: demo_tumor primary reads (13,525 reads, 221,451,311 bases) + chr20.fna)

| Rank | Experiment | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | gzip -9 (of samtools fastq -T '*' stream) | 206,484,804 | 2.33x | 7.459 | — | — | — | — | — | baseline |
| — | _baseline_ | raw FASTQ (uncompressed) | 480,143,295 | 1.00x | 17.345 | — | — | — | — | — | baseline |
| 1 | integrated-cli-ref-auto-4t | ontzip-cli auto --ref 4t | 117,395,892 | 4.09x | 4.241 | 57.2 | 498.0 | 426.0 MB | PASS | 16/16 +2/2 | PASS |
| 2 | integrated-cli-ref-fastq-1t | ontzip-cli fastq --ref 1t | 117,395,892 | 4.09x | 4.241 | 35.4 | 308.1 | 367.3 MB | PASS | 16/16 +2/2 | PASS |
| 3 | integrated-cli-ref-fastq-4t | ontzip-cli fastq --ref 4t | 117,395,892 | 4.09x | 4.241 | 57.8 | 494.7 | 426.9 MB | PASS | 16/16 +2/2 | PASS |

## REF — `ref_normal` (Reference-guided FASTQ: demo_normal primary reads (7,154 reads, 94,737,381 bases) + chr20.fna)

| Rank | Experiment | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | gzip -9 (of samtools fastq -T '*' stream) | 89,243,093 | 2.30x | 7.536 | — | — | — | — | — | baseline |
| — | _baseline_ | raw FASTQ (uncompressed) | 205,247,791 | 1.00x | 17.332 | — | — | — | — | — | baseline |
| 1 | integrated-cli-ref-auto-4t | ontzip-cli auto --ref 4t | 51,050,705 | 4.02x | 4.311 | 48.5 | 385.3 | 427.2 MB | PASS | 16/16 +2/2 | PASS |
| 2 | integrated-cli-ref-fastq-1t | ontzip-cli fastq --ref 1t | 51,050,705 | 4.02x | 4.311 | 33.1 | 270.9 | 372.9 MB | PASS | 16/16 +2/2 | PASS |
| 3 | integrated-cli-ref-fastq-4t | ontzip-cli fastq --ref 4t | 51,050,705 | 4.02x | 4.311 | 44.6 | 404.7 | 429.4 MB | PASS | 16/16 +2/2 | PASS |

## REF — `ref_demo` (Reference-guided FASTQ: demo primary reads (3,781 reads, 60,558,067 bases; ~58% unmapped vs chr20) + chr20.fna)

| Rank | Experiment | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | gzip -9 (of samtools fastq -T '*' stream) | 59,081,048 | 2.25x | 7.805 | — | — | — | — | — | baseline |
| — | _baseline_ | raw FASTQ (uncompressed) | 132,838,968 | 1.00x | 17.549 | — | — | — | — | — | baseline |
| 1 | integrated-cli-ref-auto-4t | ontzip-cli auto --ref 4t | 40,190,961 | 3.31x | 5.309 | 39.2 | 331.3 | 423.8 MB | PASS | 16/16 +2/2 | PASS |
| 2 | integrated-cli-ref-fastq-1t | ontzip-cli fastq --ref 1t | 40,190,961 | 3.31x | 5.309 | 29.2 | 241.7 | 378.2 MB | PASS | 16/16 +2/2 | PASS |
| 3 | integrated-cli-ref-fastq-4t | ontzip-cli fastq --ref 4t | 40,190,961 | 3.31x | 5.309 | 39.8 | 331.1 | 420.2 MB | PASS | 16/16 +2/2 | PASS |

## REF — `ref_gm` (Reference-guided FASTQ fallback: gm24631_271 (3,886 reads, 123,012,560 bases; mostly unmapped) + chr20.fna)

| Rank | Experiment | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | gzip -9 | 111,431,629 | 2.21x | 7.247 | — | — | — | — | — | baseline |
| — | _baseline_ | gzip (original .fastq.gz) | 111,565,984 | 2.21x | 7.256 | — | — | — | — | — | baseline |
| 1 | integrated-cli-ref-auto-4t | ontzip-cli auto --ref 4t | 87,195,811 | 2.83x | 5.671 | 36.6 | 391.1 | 402.7 MB | PASS | 16/16 +2/2 | PASS |
| 2 | integrated-cli-ref-fastq-1t | ontzip-cli fastq --ref 1t | 87,195,811 | 2.83x | 5.671 | 23.2 | 260.6 | 357.0 MB | PASS | 16/16 +2/2 | PASS |
| 3 | integrated-cli-ref-fastq-4t | ontzip-cli fastq --ref 4t | 87,195,811 | 2.83x | 5.671 | 36.6 | 391.2 | 403.8 MB | PASS | 16/16 +2/2 | PASS |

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
| integrated-cli-signal-sf-ss-4t | signal | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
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
| integrated-cli-fastq-cons-1t | fastq | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-cons-4t | fastq | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-fastq | fastq | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-auto-4t | fastq_16s | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-1t | fastq_16s | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-1t-32m | fastq_16s | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-4t | fastq_16s | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-4t-16m | fastq_16s | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-4t-32m | fastq_16s | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-4t-64m | fastq_16s | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-cons-1t | fastq_16s | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-cons-4t | fastq_16s | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-fastq | fastq_16s | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-auto-4t | fastq_zymo | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-1t | fastq_zymo | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-1t-32m | fastq_zymo | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-4t | fastq_zymo | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-4t-16m | fastq_zymo | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-4t-32m | fastq_zymo | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-4t-64m | fastq_zymo | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-cons-1t | fastq_zymo | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-fastq-cons-4t | fastq_zymo | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-fastq | fastq_zymo | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |

### FASTQ_NN edge cases

| Experiment | Corpus | empty_input | one_read | multi_read | qual_low | qual_high | non_uuid_header | uppercase_uuid | plus_text | qual_outside_alphabet | crlf | gzip_input | truncated | binary_garbage |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| integrated-cli-fastq-nn-gm-4t | fastq | PASS(reject) | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) |
| integrated-cli-fastq-nn-v2-gm-4t | fastq | PASS(reject) | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) |
| integrated-cli-fastq-nn-16s-4t | fastq_16s | PASS(reject) | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) |
| integrated-cli-fastq-nn-zymo-4t | fastq_zymo | PASS(reject) | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) |

### POD5 edge cases

| Experiment | Corpus | empty_input | one_read_8 | one_read_1 | two_reads | multi_read_16 | long_read_100k | many_reads_100k | max_int16 | all_zero_signal | truncated_header | truncated_half | truncated_footer | bad_magic | corrupt_footer | corrupt_middle |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| integrated-cli-auto-4t | pod5 | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS(reject) | PASS |
| integrated-cli-pod5-1t | pod5 | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS |
| integrated-cli-pod5-4t | pod5 | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS |
| integrated-cli-signal-sf-plasmid-4t | pod5 | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS |
| integrated-cli-signal-sf-plasmid-v3-8t | pod5 | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS |
| integrated-cli-auto-4t | pod5_wave1 | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS(reject) | PASS |
| integrated-cli-pod5-1t | pod5_wave1 | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS |
| integrated-cli-pod5-4t | pod5_wave1 | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS |
| integrated-cli-signal-sf-chrom-4t | pod5_wave1 | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS |

### BAM edge cases

| Experiment | Corpus | empty_input | minimal_empty_header | header_only | one_record | unmapped_read | aux_tags | multi_record | long_read_100k | zero_seq_read | truncated_bam | bad_magic | truncated_record | huge_block_size | bgzf_one_record | bgzf_header_only | bgzf_truncated | bgzf_corrupt |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| integrated-cli-auto-4t | bam | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-1t | bam | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-4t | bam | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-ref-1t | bam | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-ref-4t | bam | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam2-4t | bam | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam2-ref-4t | bam | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-auto-4t | bam_demo | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-1t | bam_demo | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-4t | bam_demo | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-ref-1t | bam_demo | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-ref-4t | bam_demo | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam2-4t | bam_demo | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam2-ref-4t | bam_demo | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-auto-4t | bam_normal | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-1t | bam_normal | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-4t | bam_normal | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-ref-1t | bam_normal | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam-ref-4t | bam_normal | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam2-4t | bam_normal | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-bam2-ref-4t | bam_normal | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |

### VCF edge cases

| Experiment | Corpus | empty_input | header_only | one_record | multi_record | no_header | crlf | no_final_newline | long_info_64k | long_info_100k | long_id_70k | long_sample_70k | lowercase_bases | symbolic_alt | two_samples | truncated_record | binary_garbage | bgzf_one_record | bgzf_truncated | bgzf_corrupt |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| integrated-cli-auto-4t | vcf | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-vcf-1t | vcf | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-vcf-4t | vcf | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-auto-4t | vcf_sup | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-vcf-1t | vcf_sup | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-vcf-4t | vcf_sup | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-auto-4t | vcf_tier1 | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-vcf-1t | vcf_tier1 | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS | PASS(reject) | PASS(reject) |
| integrated-cli-vcf-4t | vcf_tier1 | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS | PASS(reject) | PASS(reject) |

### TABLE edge cases

| Experiment | Corpus | empty_input | zero_rows | one_row | mixed_types | binary_col | many_rows | long_string_100k | zero_cols | bad_magic | truncated | trailing_garbage |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| integrated-cli-table-auto-4t | table | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) |
| integrated-cli-table-columnar-4t | table | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) |

### REF edge cases

| Experiment | Corpus | empty_input | one_record_match | one_base | ref_mismatch | empty_ref | ref_header_only | ref_lowercase_n | ref_shorter_than_read | ref_crlf | ref_with_description | reverse_complement | reads_with_n_lowercase | multi_record | crlf_fastq | missing_trailing_newline | long_read_256k |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| integrated-cli-ref-auto-4t | ref | PASS(reject) | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-fastq-1t | ref | PASS(reject) | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-fastq-4t | ref | PASS(reject) | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-auto-4t | ref_demo | PASS(reject) | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-fastq-1t | ref_demo | PASS(reject) | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-fastq-4t | ref_demo | PASS(reject) | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-auto-4t | ref_gm | PASS(reject) | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-fastq-1t | ref_gm | PASS(reject) | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-fastq-4t | ref_gm | PASS(reject) | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-auto-4t | ref_normal | PASS(reject) | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-fastq-1t | ref_normal | PASS(reject) | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-fastq-4t | ref_normal | PASS(reject) | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |

### BED edge cases

| Experiment | Corpus | empty_input | header_only | bed3 | bed6 | bed12 | bed18 | crlf | no_final_newline | malformed_fields | binary_garbage | gzip_bed | bgzf_bed |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| integrated-cli-auto-4t | bed_giab | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-bed-4t | bed_giab | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-auto-4t | bed_pileup | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-bed-4t | bed_pileup | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |

### CRAM edge cases

| Experiment | Corpus | empty_input | minimal_empty_header | header_only | one_record | unmapped_read | aux_tags | multi_record | long_read_100k | zero_seq_read | truncated_bam | bad_magic | truncated_record | huge_block_size | bgzf_one_record | bgzf_header_only | bgzf_truncated | bgzf_corrupt |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| integrated-cli-cram-4t | cram | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS | PASS(reject) | PASS(reject) |

### FAST5 edge cases

| Experiment | Corpus | base_fast5 | empty_input | truncated_half | bad_magic | trailing_garbage | flip_first_byte |
|---|---|---|---|---|---|---|---|
| integrated-cli-fast5-4t | fast5_paf | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS(reject) |
| integrated-cli-fast5-sf-4t | fast5_paf | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS(reject) |
| integrated-cli-fast5-4t | fast5_ssm1 | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS | PASS(reject) |

### SLOW5 edge cases

| Experiment | Corpus | base_slow5 | empty_input | truncated_half | bad_magic | trailing_garbage | flip_first_byte |
|---|---|---|---|---|---|---|---|
| integrated-cli-blow5-4t | blow5_paf | PASS | PASS(reject) | PASS | PASS(reject) | PASS | PASS(reject) |
| integrated-cli-blow5-sf-paf-4t | blow5_paf | PASS | PASS(reject) | PASS | PASS(reject) | PASS | PASS(reject) |
| integrated-cli-blow5-4t | blow5_uhr | PASS | PASS(reject) | PASS | PASS(reject) | PASS | PASS(reject) |
| integrated-cli-blow5-sf-uhr-4t | blow5_uhr | PASS | PASS(reject) | PASS | PASS(reject) | PASS | PASS(reject) |
| integrated-cli-slow5-4t | slow5_test1 | PASS | PASS(reject) | PASS | PASS(reject) | PASS | PASS(reject) |

## Failures and repro commands

_No failures._

## Skipped experiments

| Experiment | Reason |
|---|---|
| bam-v2 | no bench binary and no Blood encode_into/decode_into |
| fq-cons | no bench binary and no Blood encode_into/decode_into |
| fq-ref | no bench binary and no Blood encode_into/decode_into |
| integrated-bam | src/bam/codec.blood has no encode_into/decode_into pair |
| integrated-table | src/table/codec.blood has no encode_into/decode_into pair |
| integrated-vcf | src/vcf/codec.blood has no encode_into/decode_into pair |
| perf-velocity | unknown kind (name has no sig/fq/pod5/bam/ref hint; add conformance.json or --kind) |
| perf-w3 | unknown kind (name has no sig/fq/pod5/bam/ref hint; add conformance.json or --kind) |
| pod5 | no bench binary and no Blood encode_into/decode_into |
| pod5-native | no bench binary and no Blood encode_into/decode_into |
| sig-floor | no bench binary and no Blood encode_into/decode_into |
| sig-neural | no bench binary and no Blood encode_into/decode_into |
| sig-scm3 | no bench binary and no Blood encode_into/decode_into |
| vcf-parquet | no bench binary and no Blood encode_into/decode_into |

## Notes

- `*` MB/s values are codec-only times reported by the bench binary (`ontz-bench encode_ns=<u64>` / `decode_ns=<u64>` on stderr, measured around `encode_into`/`decode_into`). Unmarked values are end-to-end wall time including pipe I/O. `results.json` also records wall and child-CPU times for every run.
- `bits/sample = compressed_bytes * 8 / samples`; `bits/base = compressed_bytes * 8 / bases` (per-corpus unit counts are in the corpus summary lines above and in `results.json`).
- Baseline numbers are from `docs/BENCHMARKS.md` and E2's Wave 2 baseline measurements (same host).
- Full structured results: `results.json` in this directory.
