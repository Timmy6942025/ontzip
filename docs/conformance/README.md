# ONTZ codec conformance + leaderboard

Runner: `tools/conformance.sh` (wrapper) + `tools/conformance.py` (stdlib-only Python).
Reference codec / bench template: `experiments/conformance/` (`src/codec.blood`, `src/bench.blood`).

## Final status (Wave 1 + Wave 2 — see `leaderboard.md` for the generated timestamp and build sha256)

`results.json` (schema 2) holds every tested codec on every corpus, with the exact build
provenance (`build.sha256`, `build.mtime` at run start, plus per-entry `build_sha256` so a
row measured on a different binary is visible), per-corpus bytes/ratio/bits-per-unit, wall
and CPU times, peak RSS, SHA-256 round-trip and per-edge-case status. `leaderboard.md`
renders the ranked tables per corpus with baselines, the edge-case matrix and repro
commands; if any entry was measured on a different build than the header build, the header
lists those entries and their sha256.

### Final results (build `a3fb584c…`, 2026-12-27T07:27:49Z; 97 entries / 48 experiments / 15 corpora, 0 failures)

| Codec / mode | Corpus | Compressed B | Ratio | bits/unit | Enc MB/s | Dec MB/s | Peak RSS | Edges |
|---|---|---:|---:|---:|---:|---:|---:|---|
| `--codec pod5` 4t | pod5 (plasmid_556) | 511,722,541 | 1.09x vs .pod5 | 6.258 b/s | 30.3 | 123.8 | 1.91 GB | 15/15 |
| `--codec pod5` 4t | pod5_wave1 (chrom_acc_576) | 230,175,242 | 1.07x | 6.512 b/s | 29.8 | 146.9 | 631.6 MB | 15/15 |
| `--codec bam` 4t | bam (demo_tumor) | 117,063,263 | 1.77x vs BGZF | 4.172 b/b | 40.6 | 955.7 | 1.12 GB | 17/17 |
| `--codec bam` 4t | bam_normal | 52,358,745 | 1.72x | 4.314 b/b | 29.6 | 680.3 | 983.2 MB | 17/17 |
| `--codec bam` 4t | bam_demo | 39,967,311 | 1.75x | 4.476 b/b | 39.8 | 820.7 | 921.4 MB | 17/17 |
| `--codec bam --ref` 4t | bam (demo_tumor) | 109,754,801 | 1.89x | 3.911 b/b | 181.5 | 472.9 | 806.8 MB | 17/17 +2/2 |
| `--codec bam --ref` 4t | bam_normal | 48,523,856 | 1.86x | 3.998 b/b | 123.0 | 282.4 | 711.8 MB | 17/17 +2/2 |
| `--codec bam --ref` 4t | bam_demo | 39,582,837 | 1.77x | 4.433 b/b | 83.3 | 111.1 | 1.26 GB | 17/17 +2/2 |
| `--codec bam2` 4t | bam (demo_tumor) | 103,968,744 | 2.00x vs BGZF | 3.705 b/b | 1.4 | 1.4 | 787.8 MB | 17/17 |
| `--codec bam2` 4t | bam_normal | 47,270,872 | 1.90x | 3.895 b/b | 1.0 | 1.0 | 601.5 MB | 17/17 |
| `--codec bam2` 4t | bam_demo | 37,072,262 | 1.89x | 4.152 b/b | 1.3 | 1.4 | 595.5 MB | 17/17 |
| `--codec bam2 --ref` 4t | bam (demo_tumor) | 96,243,396 | 2.16x | 3.430 b/b | 1.4 | 1.4 | 588.8 MB | 17/17 +2/2 |
| `--codec bam2 --ref` 4t | bam_normal | 43,297,186 | 2.08x | 3.568 b/b | 1.0 | 1.0 | 569.0 MB | 17/17 +2/2 |
| `--codec bam2 --ref` 4t | bam_demo | 35,435,672 | 1.97x | 3.969 b/b | 1.4 | 1.4 | 1.03 GB | 17/17 +2/2 |
| `--codec fastq-cons` (FQZ5) 4t | fastq | 81,856,090 | 3.01x | 5.323 b/b | 3.9 | 3.6 | 1.32 GB | 18/18 |
| `--codec fastq-cons` (FQZ5) 4t | fastq_zymo | 168,120,059 | 4.23x | 4.233 b/b | 6.0 | 5.3 | 1.21 GB | 18/18 |
| `--codec fastq-cons` (FQZ5) 4t | fastq_16s | 304,824,907 | 3.41x | 4.757 b/b | 4.6 | 4.2 | 1.33 GB | 18/18 |
| `--codec fastq` (FQZ4 v2, 64M) 4t | fastq_zymo | 180,514,770 | 3.94x | 4.546 b/b | 34.6 | 125.5 | 264.7 MB | 18/18 |
| `--codec fastq` (FQZ4 v2, 64M) 4t | fastq_16s | 351,038,892 | 2.96x | 5.479 b/b | 47.4 | 59.4 | 1.04 GB | 18/18 |
| `integrated-fastq` (FQZ4 v2 harness) | fastq_zymo | 173,643,218 | 4.10x | 4.373 b/b | 30.7* | 120.6* | 1.92 GB | 18/18 |
| `integrated-fastq` (FQZ4 v2 harness) | fastq_16s | 337,237,778 | 3.08x | 5.263 b/b | 50.1* | 49.4* | 5.24 GB | 18/18 |
| `--codec fastq` (FQZ3, 8M default) 4t | fastq_16s | 399,797,120 | 2.60x | 6.240 b/b | 251.9 | 519.9 | 74.5 MB | 18/18 |
| `--codec signal-scm2` 4t | signal | 56,092,001 | 2.46x | 6.494 b/s | 24.9 | 169.8 | 208.3 MB | 9/9 |
| `--codec vcf` 4t | vcf (giab_hg001_happy) | 28,733,103 | 3.56x vs BGZF | 39.248 b/rec | 643.6 | 649.0 | 252.6 MB | 19/19 |
| `table --mode auto` 4t | table (happy_200k.pqt0) | 2,679,418 | 17.28x vs PQT0 | 107.177 b/row | 10.7 | 85.6 | 243.1 MB | 11/11 |
| `--codec fastq --ref` 4t | ref (demo_tumor FASTQ) | 117,395,892 | 4.09x vs raw | 4.241 b/b | 63.5 | 538.8 | 426.8 MB | 16/16 +2/2 |
| `--codec fastq --ref` 4t | ref_normal | 51,050,705 | 4.02x | 4.311 b/b | 54.5 | 436.4 | 428.3 MB | 16/16 +2/2 |
| `--codec fastq --ref` 4t | ref_demo | 40,190,961 | 3.31x | 5.309 b/b | 44.0 | 371.7 | 423.2 MB | 16/16 +2/2 |
| `--codec fastq --ref` 4t | ref_gm | 87,195,811 | 2.83x | 5.671 b/b | 41.5 | 470.4 | 406.0 MB | 16/16 +2/2 |
| `--codec auto` 4t | signal / fastq / zymo / 16s | 56,818,260 / 87,700,166 / 291,056,612 / 399,797,120 | 2.43x / 2.81x / 2.45x / 2.60x | 6.578 / 5.703 / 7.329 / 6.240 | 182 / 298 / 315 / 295 | 428 / 664 / 764 / 722 | 30–69 MB | 9/9, 18/18 |
| `--codec auto` 4t | pod5 / bam / bam_normal / bam_demo / vcf | 525,714,496 / 117,063,263 / 52,358,745 / 39,967,311 / 28,733,103 | 1.06x / 1.77x / 1.72x / 1.75x / 3.56x | 6.429 b/s / 4.172 / 4.314 / 4.476 / 39.248 | 96 / 40 / 29 / 39 / 631 | 242 / 928 / 640 / 774 / 627 | 0.25–2.0 GB | 15/15, 17/17, 19/19 |

Notes: the run started on build `03a1caf3…` (45 entries: `fq-*`, `sig-*`, `integrated-*`,
`integrated-cli-signal-*`, `integrated-cli-fastq-*`, `fastq-cons-1t/fastq`), W3-B1 rebuilt
`build/ontzip` to `76d9c192…` at 04:51:14 mid-run (46 entries: `fastq-cons` on zymo/16s,
`pod5`, `bam`, `bam --ref`, `vcf`, `table`, `ref`, `auto`, `pod5_wave1`, `ref_gm`), and the
`bam2` rows (BAMZ v2, codec id 7) were measured on the final build `a3fb584c…` (06:07:02Z,
3,304,275 B; 6 entries, 4t, `--ref` and no-ref on all three BAM corpora) — 97 entries total;
the leaderboard header lists all three shas. On `76d9c192` the `--codec bam` rows are
W3-B1's BAMZ v2 in-progress build (117,063,263 B / 4.172 b/b, decode 955.7 MB/s vs
114,758,168 B / 4.090 b/b, decode 179.4 MB/s on the 02:05 build). `--codec auto` on pod5
uses `SIGNAL_MODE_FAST` (525,714,496 B) rather than MAX/SCM3 (511,722,541 B).

### Red team + fuzzers (final build `a3fb584c…`)

- `run_redteam.py --group all` (with bam2 cases added): **1059 ok, 305 clean_fail, 69
  accepted_invalid, 0 trap, 0 crash, 0 timeout, 0 silent_corruption, 0 wrong_roundtrip**.
  Per group: signal 224/30/8 (incl. `signal-scm2`); fastq 249/14/20 (incl. `fastq-cons`);
  pod5 52/13/3; bam 164/59/9 (bam v1 97/32/2 + bam2 67/27/7); vcf 104/2/4; ref 97/28/3;
  container 16/134/22; raw 147 ok; cli 6 ok / 25 clean_fail.
- Fuzzers: **21,885 mutations, 0 serious findings** — `fuzz_pod5.py --quick` 1,221 file +
  1,057 payload; `fuzz_bam.py --quick` 2,075 file + 553 payload; `fuzz_bam.py --codec bam2
  --quick` 2,075 file + 509 payload; `fuzz_ref.py --quick` 2,147 pair + 527 payload;
  `fuzz_table.py --quick` 1,664; `fuzz_codec_payloads.py` pod5 2,853, bam 1,454, bam2 1,343,
  fastq-cons 1,454, signal-scm2 1,453, vcf 1,500.

### Corpora (15)

| Key | Kind | Source | Raw payload | Notes |
|---|---|---|---|---|
| `signal` | signal | `corpora/signal_subset.ontr` | 138,208,120 B, 242 reads, 69,097,518 samples | Wave 1 ONTR v1 |
| `fastq` | fastq | `corpora/gm24631_271.fastq.gz` | 246,637,171 B, 3,886 reads, 123,012,560 bases | Wave 1 gzip FASTQ |
| `fastq_zymo` | fastq | `corpora/wave2/zymo_gut_200k.fastq.gz` | 711,760,223 B, 200,000 reads, 317,695,885 bases | Wave 2 Zymo gut mock |
| `fastq_16s` | fastq | `corpora/wave2/bact_16s_barcode05.fastq` | 1,039,248,644 B, 334,571 reads, 512,598,331 bases | Wave 2 16S amplicon |
| `pod5` | pod5 | `corpora/wave2/plasmid_556.pod5` | 556,222,416 B, 208 reads, 654,130,945 samples | Wave 2 native .pod5 |
| `pod5_wave1` | pod5 | `corpora/chrom_acc_576.pod5` | 245,311,232 B, 966 reads, 282,753,070 samples | Wave 1 .pod5 |
| `bam` | bam | `corpora/wave2/demo_tumor.bam` | 382,070,490 B raw BAM (207,601,904 B BGZF), 14,990 records, 224,492,945 bases | Wave 2 aligned BAM, ref `chr20.fna` |
| `bam_normal` | bam | `corpora/wave2/demo_normal.bam` | 163,501,549 B raw (90,012,452 B BGZF), 7,642 records, 97,084,611 bases | ref `chr20.fna` |
| `bam_demo` | bam | `corpora/wave2/demo.bam` | 128,498,002 B raw (69,977,139 B BGZF), 6,632 records, 71,426,197 bases | ref `demo.fasta` |
| `vcf` | vcf | `corpora/wave2/giab_hg001_happy.vcf.gz` | 1,160,380,574 B raw VCF (102,304,634 B BGZF), 5,856,769 records, 212 header lines, 2 samples | Wave 2 GIAB happy VCF |
| `table` | table | `corpora/wave2/happy_200k.pqt0` | 46,308,825 B PQT0, 200,000 rows, 11 columns | Parquet-shaped table (happy VCF first 200k records) |
| `ref` | ref | `samtools fastq -T '*' demo_tumor.bam` + `chr20.fna` | 480,143,295 B FASTQ, 13,525 reads, 221,451,311 bases | `--ref` mode |
| `ref_normal` | ref | `samtools fastq -T '*' demo_normal.bam` + `chr20.fna` | 205,247,791 B FASTQ, 7,154 reads, 94,737,381 bases | `--ref` mode |
| `ref_demo` | ref | `samtools fastq -T '*' demo.bam` + `chr20.fna` | 132,838,968 B FASTQ, 3,781 reads, 60,558,067 bases | `--ref` mode |
| `ref_gm` | ref | `gzip -dc gm24631_271.fastq.gz` + `chr20.fna` | 246,637,171 B FASTQ, 3,886 reads, 123,012,560 bases | `--ref` fallback (mostly unmapped) |

No decompressed corpus is ever written to disk: everything is loaded in memory and piped
over stdin/stdout.

### Edge cases (in memory, byte-exact round-trip required unless `allow_reject`)

- signal (9): empty, empty ONTR, zero-sample record, one record, one sample, int16 min/max,
  all-zero signal, multi-record, 1M-sample read.
- fastq (18): empty, one record, one base, N bases, lowercase, CRLF, missing trailing
  newline, plus line with id, qual starting with @/+, header with description, multi-record,
  identical reads, near-identical reads, high-coverage shared prefix, homopolymer, quality
  extremes, zero-length seq, 1M-base read.
- pod5 (15): tiny valid .pod5 files (1/8/16 reads, max int16, uncompressed, 100k-read
  skeleton) + empty/truncated/corrupt/concatenated.
- bam (17): empty, minimal/empty header, header-only, one record, unmapped, aux tags
  (NM/AS/XS/MD/RG/SA/B:C/H/f/A), multi-record, 100k-base read, zero-seq, truncated, bad
  magic, truncated record, huge block size, BGZF-wrapped/header-only/truncated/corrupt.
- vcf (19): empty, header-only, one record, multi-record (SNV/indel/symbolic `<DEL>`),
  no-header, CRLF, no final newline, 65,535-byte INFO, 100,000-byte INFO, 70,000-byte ID,
  70,002-byte sample value, lowercase bases, symbolic ALT, 2 samples, truncated record,
  binary garbage, BGZF-wrapped/truncated/corrupt.
- table (11): empty, zero rows, one row, mixed string/int64/double(NaN,-0.0,1e300)/bool
  columns, binary column, 1000 rows, 100,000-byte string, zero columns, bad magic,
  truncated, trailing garbage.
- ref (16): mismatch, empty/header-only/lowercase-N/short/CRLF refs, reverse complement,
  long 256k read, IUPAC reads, NUL ref, binary ref, truncated/bad FASTQ, qual mismatch.

### Adapters

- `integrated-<kind>` — generated Blood harness calling `ontzip.<kind>.codec.encode_into/decode_into`
  (built from a scratch copy of the root package in `~/.ontzip-work/conformance/integrated/`).
  The harness supports both failing and non-failing `encode_into`/`decode_into` signatures.
- `integrated-cli-*` — `build/ontzip` CLI adapters: `signal-scm` 1t/4t, `signal-scm2` 4t,
  `signal-edge/fast/levels/rice/speed/speed-rice` 4t, `fastq` 1t/4t + block sizes
  32M/16M/64M, `fastq-cons` (FQZ5) 1t/4t, `pod5` 1t/4t, `bam` 1t/4t, `bam --ref` 1t/4t,
  `vcf` 1t/4t, `table --mode auto|columnar` 4t, `ref` (`--codec fastq --ref`) 1t/4t,
  `ref-auto` 4t, `bam2` 4t and `bam2 --ref` 4t (BAMZ v2, codec id 7), and `auto` 4t for
  signal/fastq/pod5/bam/vcf. `fastq-cons` (FQZ5) uses a longer per-adapter timeout
  (3600 s per process at 1 thread, 2400 s at 4 threads) because consensus encoding on
  high-coverage corpora is slow; `bam2` uses 2400 s (1t) / 1200 s (4t) because the
  max-compression tier runs at ~1.0–1.4 MB/s; every other adapter uses the runner
  `--timeout` (default 600 s).
- `experiments/*` — bench binaries (stdio-v1), `bench.json`/`conformance.json` manifests,
  or Blood-package harness fallback (`encode_into`/`decode_into`). A binary that ignores
  stdin (e.g. a standalone self-bench program) is skipped with a clear reason instead of
  being reported as a probe failure.

## Run

```sh
tools/conformance.sh --all                 # Wave 1 experiments + integrated
tools/conformance.sh --all --wave2         # + Wave 2 corpora (fastq_zymo, fastq_16s, pod5, pod5_wave1, bam*, vcf, table, ref*)
tools/conformance.sh --experiment NAME [--corpus KEY[,KEY]] [--timeout N]
tools/conformance.sh --experiment NAME --no-corpus     # edge cases only
tools/conformance.sh --list                # show discovered adapters and skip reasons
tools/conformance.sh --selftest            # validate the runner itself (15 corpora, 7 kinds, identity benches)
tools/conformance.sh --all --no-integrated # experiments only
tools/conformance.sh --all --no-bgzf-check # skip the BGZF-source re-encode check for bam/vcf
```

Outputs (in `docs/conformance/`):
- `leaderboard.md` — ranked tables per corpus (signal by bits/sample, FASTQ by bits/base,
  BAM/VCF/ref by bits/base, table by bits/row), baselines, edge-case matrix, failures with
  repro commands.
- `results.json` — full structured results (schema 2; build provenance, bytes, ratio,
  bits/unit, enc/dec wall+internal+CPU times, peak RSS, SHA-256, per-edge-case status).

Exit code: 0 if every tested codec passes, 1 if any codec fails, 2 on usage/setup error.

## Standard bench protocol (stdio-v1)

A bench binary in `experiments/<name>/bench/` (or `bench`, `build/*bench*`, top-level
`*bench*`) must support:

```sh
<bench> encode    # stdin: raw bytes  -> stdout: self-describing compressed blob
<bench> decode    # stdin: compressed -> stdout: exact raw bytes
```

- Exit 0 on success; nonzero with a message on stderr on failure.
- The compressed blob must be self-describing (the decoder gets no separate raw-length
  argument on the wire; the bench binary may prepend `u64 LE raw_len` itself, as the
  reference does).
- The binary reads all of stdin into memory, encodes/decodes in memory, writes stdout. No
  temp files.
- Optional stderr timing line (recommended; used for codec-only MB/s):
  `ontz-bench encode_ns=<u64>` and `ontz-bench decode_ns=<u64>`.
  Without it the runner reports end-to-end wall MB/s (which includes pipe I/O).

Minimal Blood bench: see `experiments/conformance/src/bench.blood`.

### Arg aliases

If `encode`/`decode` are not the binary's subcommands, the runner probes `enc`/`dec`,
`e`/`d`, `--encode`/`--decode`, `-e`/`-d`, and `encode --stdin --stdout` /
`decode --stdin --stdout`. For anything else, add a `conformance.json` in the experiment
directory:

```json
{
  "kind": "signal",
  "bench": "bench/bench",
  "encode_args": ["enc", "--stdio"],
  "decode_args": ["dec", "--stdio"],
  "label": "my-codec"
}
```

`kind` may be `signal`, `fastq`, `pod5`, `bam`, `vcf`, `table`, `ref`, or `both` (default
inferred from the directory name). The runner also understands the bench-harness `bench.json`
schema (`tools/bench.py`).

## Blood package fallback (no bench binary)

If the experiment has a `package.blood` and any `.blood` file declares free functions
`pub fn encode_into(raw: [u8], mut out: Bytes)` and
`pub fn decode_into(comp: [u8], raw_len: u64, mut out: Bytes)` (the SPEC codec interface),
the runner copies the package to `~/.ontzip-work/conformance/harness/<exp>/`, adds a generated
`conf_harness.bench.main` that speaks stdio-v1 (with timing lines), builds it with
`blood build --release -o bench`, and runs it. The original experiment directory is not
modified. `encode_into`/`decode_into` may or may not have a `fails` clause.

## What is measured

- **Round-trip**: decoded bytes must equal the expected raw bytes and SHA-256 must match.
  For `bam`, raw = uncompressed BAM stream (`BAM\1` + header + records); the original BGZF
  `.bam` is also encoded and its decoded output checked against the same raw stream.
  For `vcf`, raw = raw VCF text (`gzip -dc` of the BGZF `.vcf.gz`); the original BGZF
  `.vcf.gz` is also encoded and checked against the same raw text. For `table`, raw = PQT0
  columnar interchange bytes.
- **MB/s**: raw input bytes / seconds. With the optional `ontz-bench` stderr line, the
  codec-only time around `encode_into`/`decode_into` is used (marked `*` in the leaderboard);
  otherwise end-to-end wall time including pipe I/O is used. `results.json` records wall,
  internal, and child-CPU times separately.
- **Peak RSS**: child `ru_maxrss` from `wait4` (max of encode and decode).
- **Ratio**: vs raw bytes, except `bam`/`vcf` where it is vs the original BGZF file size
  (`ratio_vs_raw` is also recorded).
- **bits/unit**: bits/sample (signal, pod5), bits/base (fastq, bam, ref), bits/record (vcf),
  bits/row (table).
- **Build provenance**: `results.json["build"]` records `build/ontzip` sha256/size/mtime at
  run start; every entry also records `build_sha256` of `build/ontzip` at the moment it was
  tested. When the tree is rebuilt mid-run (other tracks landing codecs), re-run the
  affected rows with `--experiment NAME` (merges by corpus key into the existing
  `results.json`) and the leaderboard header lists any rows measured on another build.

## Baselines (same host; E2 Wave 2 baselines + R4 VCF/Parquet)

- Signal: POD5 VBZ sum 59,830,803 B = 6.927 bits/sample; delta+zigzag H0 bound 6.697.
- FASTQ: gzip 111,565,984 B (7.256 bits/base); zstd -19 98,851,859; zstd --ultra -22
  96,890,094; CoLoRd 90,024,198; SPRING 85,078,528.
- fastq_zymo: CoLoRd 183,765,606 B (4.6275 bits/base); SPRING 207,489,536 B (FAIL round-trip,
  header `@` corruption); zstd -22 209,193,546; gzip -9 273,403,797; BGZF -l 9 282,121,447.
- fastq_16s: CoLoRd 310,677,652 B (4.8487 bits/base); SPRING 348,765,696; BGZF -l 9
  492,040,937; gzip -9 503,139,806.
- pod5 (plasmid_556): FLAC -8 553,602,435 B (6.7705 bits/sample); VBZ sum 553,997,927;
  original .pod5 556,222,416.
- pod5_wave1 (chrom_acc_576): FLAC -8 242,558,776 B (6.8628 bits/sample); VBZ sum
  244,780,185; original .pod5 245,311,232; zstd -22 288,690,528.
- bam (demo_tumor): CRAM v3.1 L9 109,816,467 B (3.913 bits/base); CRAM default 110,211,169;
  BGZF L9 197,811,852; BGZF default 207,540,478; original 207,601,904.
- bam_normal: CRAM v3.1 L9 48,047,252; CRAM default 48,205,626; BGZF L9 85,915,615;
  BGZF default 90,013,463; original 90,012,452.
- bam_demo: CRAM v3.1 L9 53,724,957; CRAM default 53,936,768; BGZF L9 66,487,515;
  BGZF default 69,978,547; original 69,977,139.
- vcf (giab_hg001_happy): zstd -9 88,352,255 B (120.7 bits/record); gzip -9 92,187,037;
  BGZF original 102,304,634; zstd -3 106,025,109.
- table (happy_200k.pqt0): Parquet zstd L3 tuned 3,789,747 B (151.6 bits/row); raw PQT0
  46,308,825.
- ref: gzip -9 of the `samtools fastq -T '*'` stream — 206,484,804 (ref), 89,243,093
  (ref_normal), 59,081,048 (ref_demo), 111,431,629 (ref_gm).
