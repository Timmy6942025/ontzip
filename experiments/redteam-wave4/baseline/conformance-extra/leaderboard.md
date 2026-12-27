# ONTZ codec conformance leaderboard

Generated: 2026-12-27T22:02:07Z  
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

POD5 corpus `pod5_wave1`: 245,311,232 B, 966 reads, 282,753,070 samples, sha256 `98e2130ddf9476f6…`  
REF corpus `ref_gm`: 246,637,171 B FASTQ, 3,886 records, 123,012,560 bases, sha256 `417e1b94156214b5…`; ref `corpora/wave2/chr20.fna` 65,518,244 B, 64,444,167 bases, sha256 `0ff3eab72be69fad…`  

## POD5 — `pod5_wave1` (POD5/VBZ baseline file (966 reads, 282,753,070 samples, 245,311,232 B))

| Rank | Experiment | Codec | Compressed B | Ratio | bits/sample | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | FLAC 1.5.0 -8 | 242,558,776 | 1.01x | 6.863 | — | — | — | — | — | baseline |
| — | _baseline_ | POD5 VBZ (sum) | 244,780,185 | 1.00x | 6.926 | — | — | — | — | — | baseline |
| — | _baseline_ | POD5 VBZ (original .pod5) | 245,311,232 | 1.00x | 6.941 | — | — | — | — | — | baseline |
| — | _baseline_ | zstd 1.6.0 --ultra -22 -T1 | 288,690,528 | 0.85x | 8.168 | — | — | — | — | — | baseline |
| 1 | integrated-cli-pod5-1t | ontzip-cli pod5 1t | 230,175,242 | 1.07x | 6.512 | 3.8 | 31.6 | 545.9 MB | PASS | 15/15 | PASS |
| 2 | integrated-cli-pod5-4t | ontzip-cli pod5 4t | 230,175,242 | 1.07x | 6.512 | 12.8 | 42.3 | 549.8 MB | PASS | 15/15 | PASS |

## REF — `ref_gm` (Reference-guided FASTQ fallback: gm24631_271 (3,886 reads, 123,012,560 bases; mostly unmapped) + chr20.fna)

| Rank | Experiment | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| — | _baseline_ | gzip -9 | 111,431,629 | 2.21x | 7.247 | — | — | — | — | — | baseline |
| — | _baseline_ | gzip (original .fastq.gz) | 111,565,984 | 2.21x | 7.256 | — | — | — | — | — | baseline |
| 1 | integrated-cli-ref-auto-4t | ontzip-cli auto --ref 4t | 87,195,811 | 2.83x | 5.671 | 12.4 | 256.2 | 333.1 MB | PASS | 16/16 +2/2 | PASS |
| 2 | integrated-cli-ref-fastq-1t | ontzip-cli fastq --ref 1t | 87,195,811 | 2.83x | 5.671 | 7.0 | 88.3 | 353.2 MB | PASS | 16/16 +2/2 | PASS |
| 3 | integrated-cli-ref-fastq-4t | ontzip-cli fastq --ref 4t | 87,195,811 | 2.83x | 5.671 | 13.1 | 257.7 | 333.0 MB | PASS | 16/16 +2/2 | PASS |

## Edge-case matrix

### POD5 edge cases

| Experiment | Corpus | empty_input | one_read_8 | one_read_1 | two_reads | multi_read_16 | long_read_100k | many_reads_100k | max_int16 | all_zero_signal | truncated_header | truncated_half | truncated_footer | bad_magic | corrupt_footer | corrupt_middle |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| integrated-cli-pod5-1t | pod5_wave1 | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS |
| integrated-cli-pod5-4t | pod5_wave1 | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS(reject) | PASS |

### REF edge cases

| Experiment | Corpus | empty_input | one_record_match | one_base | ref_mismatch | empty_ref | ref_header_only | ref_lowercase_n | ref_shorter_than_read | ref_crlf | ref_with_description | reverse_complement | reads_with_n_lowercase | multi_record | crlf_fastq | missing_trailing_newline | long_read_256k |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| integrated-cli-ref-auto-4t | ref_gm | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-fastq-1t | ref_gm | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| integrated-cli-ref-fastq-4t | ref_gm | PASS | PASS | PASS | PASS | PASS(reject) | PASS(reject) | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |

## Failures and repro commands

_No failures._

## Notes

- `*` MB/s values are codec-only times reported by the bench binary (`ontz-bench encode_ns=<u64>` / `decode_ns=<u64>` on stderr, measured around `encode_into`/`decode_into`). Unmarked values are end-to-end wall time including pipe I/O. `results.json` also records wall and child-CPU times for every run.
- `bits/sample = compressed_bytes * 8 / samples`; `bits/base = compressed_bytes * 8 / bases` (per-corpus unit counts are in the corpus summary lines above and in `results.json`).
- Baseline numbers are from `docs/BENCHMARKS.md` and E2's Wave 2 baseline measurements (same host).
- Full structured results: `results.json` in this directory.
