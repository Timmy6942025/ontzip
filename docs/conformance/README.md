# ONTZ codec conformance + leaderboard

Runner: `tools/conformance.sh` (wrapper) + `tools/conformance.py` (stdlib-only Python).
Reference codec / bench template: `experiments/conformance/` (`src/codec.blood`, `src/bench.blood`).

## Final status (Wave 5 H2c final build — see `leaderboard.md` for the generated timestamp and build sha256)

## Legacy payload compatibility suite (Wave 4A)

`tools/legacy_conformance.py` verifies the golden ONTZ v1 payload fixtures in
`tests/fixtures/legacy/` (49 fixtures: 15 legacy decode-only, 34 current) against
`tests/fixtures/legacy/manifest.json`: container/raw SHA-256, byte-exact decode at 1T and 4T
(with `--ref` where required), `info` payload magic/version (or SF metadata), `verify`, and
registry status. It writes `legacy_fixtures.json` and `legacy_fixtures.md` in this directory.
The Blood test `tests/legacy_compat_tests.blood` runs the same checks through
`ontzip.platform.api.decode_file` and `registry.compat()`. The shared `results.json` and
`leaderboard.md` are owned by the Wave 2H2a conformance track and are not modified by this
suite. See [../COMPATIBILITY.md](../COMPATIBILITY.md) for the payload matrix and policy.

`results.json` (schema 2) holds every tested codec on every corpus, with the exact build
provenance (`build.sha256`, `build.mtime` at run start, plus per-entry `build_sha256` so a
row measured on a different binary is visible), per-corpus bytes/ratio/bits-per-unit, wall
and CPU times, peak RSS, SHA-256 round-trip and per-edge-case status. `leaderboard.md`
renders the ranked tables per corpus with baselines, the edge-case matrix and repro
commands; if any entry was measured on a different build than the header build, the header
lists those entries and their sha256.

### Final results (Wave 5 H2c, build `dedfa4da…` on `718cb91`, 2026-12-29T13:35:53Z; 125 entries / 64 experiments / 25 corpora, 0 failures)

Selected rows (full ranked tables, baselines and edge-case matrix in `leaderboard.md`):

| Codec / mode | Corpus | Compressed B | Ratio | bits/unit | Enc MB/s | Dec MB/s | Peak RSS | Edges |
|---|---|---:|---:|---:|---:|---:|---:|---|
| `--codec signal-sf` ss_128 4t | signal | 55,669,815 | 2.48x | 6.445 b/s | 2.9 | 3.2 | 365.3 MB | 9/9 +2/2 |
| `--codec signal-sf` plasmid_v3 8t | pod5 (plasmid_556) | 498,773,529 | 1.12x | 6.100 b/s | 0.5 | 0.6 | 2.26 GB | 15/15 +2/2 |
| `--codec signal-sf` fast64 4t | pod5 (plasmid_556) | 502,486,508 | 1.11x | 6.145 b/s | 1.8 | 2.7 | 2.63 GB | 15/15 +2/2 |
| `--codec signal-sf` chrom_128 4t | pod5_wave1 (chrom_acc_576) | 226,750,552 | 1.08x | 6.416 b/s | 0.9 | 2.0 | 1.16 GB | 15/15 +2/2 |
| `--codec fastq-nn` (FQZ9) 4t | fastq | 77,103,847 | 3.20x | 5.014 b/b | 0.9 | 0.9 | 681.3 MB | 13/13 +2/2 |
| `--codec fastq-nn` (FQZ9) 4t | fastq_zymo | 155,630,021 | 4.57x | 3.919 b/b | 1.3 | 1.0 | 2.04 GB | 13/13 +2/2 |
| `--codec fastq-nn` (FQZ9) 4t | fastq_16s | 287,299,511 | 3.62x | 4.484 b/b | 0.6 | 1.0 | 2.06 GB | 13/13 +2/2 |
| `--codec fastq-nn --random-access` (FQZ9 v2) 4t | fastq | 78,225,912 | 3.15x | 5.087 b/b | 1.1 | 1.9 | 606.8 MB | 13/13 +2/2 |
| `--codec fastq-cons` (FQZ5) 4t | fastq | 81,856,090 | 3.01x | 5.323 b/b | 1.4 | 0.8 | 1.20 GB | 18/18 |
| `--codec fastq-cons` (FQZ5) 4t | fastq_zymo | 168,120,059 | 4.23x | 4.233 b/b | 1.6 | 1.1 | 1.03 GB | 18/18 |
| `--codec fastq-cons` (FQZ5) 4t | fastq_16s | 304,824,907 | 3.41x | 4.757 b/b | 1.0 | 1.1 | 998.6 MB | 18/18 |
| `--codec pod5` 4t | pod5 (plasmid_556) | 511,722,541 | 1.09x | 6.258 b/s | 23.9 | 130.7 | 1.91 GB | 15/15 |
| `--codec pod5` 4t | pod5_wave1 (chrom_acc_576) | 230,175,242 | 1.07x | 6.512 b/s | 21.7 | 144.7 | 623.8 MB | 15/15 |
| `--codec bam2 --ref` 4t | bam (demo_tumor) | 93,540,363 | 2.22x | 3.333 b/b | 1.7 | 0.5 | 943.7 MB | 17/17 +2/2 |
| `--codec bam2` 4t | bam (demo_tumor) | 101,054,659 | 2.05x | 3.601 b/b | 1.4 | 0.5 | 908.8 MB | 17/17 |
| `--codec bam --ref` 4t | bam (demo_tumor) | 109,754,801 | 1.89x | 3.911 b/b | 164.1 | 529.2 | 797.8 MB | 17/17 +2/2 |
| `--codec bam` 4t | bam (demo_tumor) | 117,063,263 | 1.77x | 4.172 b/b | 17.1 | 576.2 | 925.6 MB | 17/17 |
| `--codec vcf` 4t | vcf (giab_hg001_happy) | 21,033,368 | 4.86x | 28.730 b/rec | 159.9 | 173.5 | 237.9 MB | 19/19 |
| `--codec vcf` 4t | vcf_tier1 | 10,472,603 | 2.46x | 1131.990 b/rec | 6.9 | 345.5 | 622.1 MB | 19/19 |
| `--codec vcf` 4t | vcf_sup | 20,641,831 | 2.13x | 4611.798 b/rec | 35.8 | 444.4 | 801.7 MB | 19/19 |
| `table --mode auto` 4t | table (happy_200k.pqt0) | 2,679,418 | 17.28x | 107.177 b/row | 3.9 | 45.0 | 196.8 MB | 11/11 |
| `--codec bed` 4t | bed_giab | 10,745,826 | 15.52x | 14.678 b/line | 39.2 | 59.5 | 477.2 MB | 12/12 |
| `--codec bed` 4t | bed_pileup | 7,134,583 | 58.52x | 10.898 b/line | 69.2 | 119.2 | 972.0 MB | 12/12 |
| `--codec cram` 4t | cram | 109,229,271 | 1.90x | 3.892 b/b | 12.0 | 45.6 | 588.4 MB | 17/17 +2/2 |
| `--codec fast5-sf` 4t | fast5_paf | 92,943,292 | 1.61x | 4.976 b/byte | 0.6 | 3.9 | 417.8 MB | 6/6 |
| `--codec fast5` 4t | fast5_paf | 93,610,396 | 1.60x | 5.012 b/byte | 0.8 | 29.1 | 502.7 MB | 6/6 |
| `--codec fast5` 4t | fast5_ssm1 | 55,685 | 4.76x | 1.679 b/byte | 3.0 | 4.6 | 13.7 MB | 6/6 |
| `--codec slow5` 4t | slow5_test1 | 4,048,238 | 5.01x | 1.597 b/byte | 6.0 | 40.3 | 116.4 MB | 6/6 |
| `--codec blow5-sf` 4t | blow5_uhr | 644,903,446 | 1.12x | 7.171 b/byte | 0.8 | 2.4 | 916.9 MB | 6/6 |
| `--codec blow5` 4t | blow5_uhr | 655,761,223 | 1.10x | 7.292 b/byte | 2.2 | 24.3 | 1.03 GB | 6/6 |
| `--codec blow5-sf` 4t | blow5_paf | 91,908,126 | 1.06x | 7.542 b/byte | 0.9 | 2.9 | 456.3 MB | 6/6 |
| `--codec blow5` 4t | blow5_paf | 92,604,020 | 1.05x | 7.599 b/byte | 2.0 | 53.1 | 446.9 MB | 6/6 |
| `--codec fastq --ref` 4t | ref (demo_tumor FASTQ) | 117,395,892 | 4.09x | 4.241 b/b | 37.8 | 353.1 | 361.0 MB | 16/16 +2/2 |
| `--codec fastq --ref` 4t | ref_normal | 51,050,705 | 4.02x | 4.311 b/b | 38.8 | 281.2 | 431.7 MB | 16/16 +2/2 |
| `--codec fastq --ref` 4t | ref_demo | 40,190,961 | 3.31x | 5.309 b/b | 30.1 | 252.5 | 422.0 MB | 16/16 +2/2 |
| `--codec fastq --ref` 4t | ref_gm | 87,195,811 | 2.83x | 5.671 b/b | 26.7 | 253.1 | 333.8 MB | 16/16 +2/2 |
| `--codec auto` 4t | pod5_wave1 | 232,393,550 | 1.06x | 6.575 b/s | 60.3 | 143.3 | 599.2 MB | 15/15 |

Notes: 125 entries across 64 experiments and 25 corpora, 0 failures; every entry
was measured fresh on the final build `dedfa4da…` (10,209,715 B, commit `718cb91`),
so the leaderboard header lists no other-build rows. Wave 2H2a entries retained:
`integrated-cli-signal-sf-plasmid-v3-8t` (SF v3 384×3, 498,773,529 B, 6.100 b/s,
15/15 +2/2), `integrated-cli-fastq-nn-v2-gm-4t` (FQZ9 v2 `--random-access`,
78,225,912 B, 13/13 +2/2), and the `integrated-cli-auto-4t` `pod5_wave1` entry
(232,393,550 B). SF v3 adapters assert payload magic `SF01`/`P5MD` and exact
container sizes (ss 55,669,815 B; plasmid fast64 502,486,508 B; chrom
226,750,552 B; plasmid v3 498,773,529 B); FQZ9 adapters assert magic `FQZ9` and
exact sizes (77,103,847 / 155,630,021 / 287,299,511 / 78,225,912 B). `bam2` is
BAMZ v4 on this build: 101,054,659 B (no ref) / 93,540,363 B (`--ref`, matches
the documented 8 MiB-block BAMZ v4 result); `bam2` 4t/ref 4t and `fastq-cons`
1t/4t were rerun on the final build. `--codec auto` on pod5 uses
`SIGNAL_MODE_FAST` (525,714,496 B) rather than MAX/SCM3 (511,722,541 B).
Historical decode-only experiments remain in the matrix for compatibility
evidence: `fq-cm`/`integrated-fastq` (FQZ4 v1 81,940,062 B) and
`sig-cm`/`integrated-signal` (SCM1 56,071,340 B); current CLI encoders emit
FQZ9/FQZ4 v2 and SCM3. Timings were measured on a shared machine with concurrent
Wave 6 jobs (load averages ~5–180), so MB/s and RSS are pessimistic; sizes,
ratios, round-trips and edge cases are deterministic. The 14 skipped experiments
are listed in `leaderboard.md` (no bench binary / no `encode_into` pair /
unknown kind).

Final main build note: `main` is `718cb91` (Wave 5F/5G/H2a/5C/5D/5B
integrated); `build/ontzip` 10,209,715 B sha256 `dedfa4da…` (`build/ontzip-linux`
10,284,304 B sha256 `d7f5c97c…`). All 125 entries above were re-run fresh on this
binary (every entry `build_sha256=dedfa4da…`; no old-build rows). The red-team
suites (0 serious) and legacy conformance (48/48) were also refreshed on
`dedfa4da…`.

### Red team + fuzzers (Wave 5 H2c, final build `dedfa4da…`)

`experiments/redteam-wave4/tools/run_all.sh` on the final build: **0 serious
findings** across all six suites.

| Suite | total | serious | counts |
|---|---:|---:|---|
| corrupt | 15 codecs | 0 | 27,445 cases: 27,411 `clean_fail`, 34 `accepted_invalid` (bam2), 0 trap/crash/timeout/silent_corruption |
| fuzz | 20 targets | 0 | 1,768 cases (1,216 file + 552 payload), 0 serious |
| stream | 21 | 0 | 21 ok (19 codecs + large single record + large stream) |
| cross_version | 47 | 0 | 47/47 golden fixtures (21 legacy) |
| platform | 31 | 0 | 31/31 probes |
| audit | 39 | 0 | 38 ok, 1 info, 0 defects |

Run on `dedfa4da…` (`718cb91`, 2026-12-29): `bam2` corrupt `accepted_invalid` is 34 (vs 18 on the pre-Wave-5B builds; BAMZ v4 changes, still non-serious/allowed); fuzz file counts are 776 `accepted_invalid` / 440 `clean_fail` (1,216 total) + 552 payload `clean_fail`; `results/wave4_summary.json` records `dedfa4da…`; see `docs/REDTEAM_WAVE4.md` §13.6.

New in Wave 2H2a (retained): `fastq-nn-v2` variant (corrupt 1,179 `clean_fail`; fuzz 13/51
file + 56 payload; stream determinism/info/1M block ok, enc RSS 109.9 MB / dec
RSS 99.6 MB), SF v3 golden fixtures (`golden_signal_sf3` 38,572 B SF01 v2,
`golden_signal_sf3_pod5` 45,776 B P5MD v2 + SFMD v3 + SFEB v1 + P5SG v2,
`golden_fastq_nn_v2` 367,483 B FQZ9 v2 2 chunks; `golden_signal_sf` kept as SF
v2 legacy), 14 Wave 4A legacy fixtures (manifest 47 fixtures, 21 legacy), and
platform probes `fqz9_v2_random_access`, `fast5_random_access`,
`slow5_random_access`, `blow5_random_access`, `signal_sf_v3_ontr`,
`signal_sf_v3_pod5`, `legacy_decode_paths` (16 legacy fixtures). See
[../REDTEAM_WAVE4.md](../REDTEAM_WAVE4.md) §13.

Wave 1 legacy red-team baseline (not rerun in Wave 2H2a): `run_redteam.py --group all`
1,059 ok, 305 clean_fail, 69 accepted_invalid, 0 trap/crash/timeout/silent_corruption/
wrong_roundtrip; legacy fuzzers 21,885 mutations, 0 serious.

### Corpora (25)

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
| `vcf_tier1` | vcf | `corpora/wave4/corpus/hg002_sv_tier1_v0.6.vcf.gz` | 154,770,760 B raw VCF (25,738,211 B BGZF), 74,012 records, 1 sample | Wave 4 SV tier1 VCF |
| `vcf_sup` | vcf | `corpora/wave4/corpus/hg002_sup_wf_sv.vcf.gz` | 546,000,094 B raw VCF (44,040,868 B BGZF), 35,807 records, 1 sample | Wave 4 SV SUP VCF |
| `bed_giab` | bed | `corpora/wave4/bed/giab_hg001_happy.bed` | 166,794,900 B, 5,856,769 lines | GIAB HG001 happy BED5 |
| `bed_pileup` | bed | `corpora/wave4/corpus/chrom_acc_pba15156_pileup_A0.bed.gz` | 417,539,127 B raw (55,948,955 B BGZF), 5,237,433 lines | Pileup BED18 gzip |
| `cram` | cram | `corpora/wave2/demo_tumor.bam` + `chr20.fna` | 207,601,904 B BGZF BAM, 14,990 records, 224,492,945 bases | CRAM v3.1 v2 encode; decoded SAM compared to samtools |
| `fast5_paf` | fast5 | `corpora/wave4/fast5/PAF27096_pass_d9de0dac_0.fast5` | 149,411,680 B | Native FAST5 PAF27096 |
| `fast5_ssm1` | fast5 | `corpora/wave4/fast5/ssm1.fast5` | 265,252 B | Native FAST5 ssm1 fixture |
| `slow5_test1` | slow5 | `corpora/wave4/slow5/test1.slow5` | 20,281,193 B | SLOW5 ASCII test1 |
| `blow5_uhr` | slow5 | `corpora/wave4/corpus/uhr_rna004_20k.blow5` | 719,411,836 B | BLOW5 UHR RNA004 20k |
| `blow5_paf` | slow5 | `corpora/wave4/slow5/paf_zstd_svb.blow5` | 97,491,274 B | BLOW5 PAF zstd svb |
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
- bed (12): empty, header-only, BED3/6/12/18, CRLF, no final newline, malformed
  fields, binary garbage, gzip/BGZF-wrapped.
- cram (17): empty, minimal empty header, header-only, one record, unmapped read,
  aux tags, multi-record, 100k-base read, zero-seq read, truncated BAM, bad magic,
  truncated record, huge block size, BGZF one-record/header-only/truncated/corrupt;
  decoded SAM compared to `samtools view -h --no-PG -T ref` after stripping
  regenerated MD/NM tags and sorting optional tags.
- fastq_nn (13, FQZ9): empty, one/multi read, low/high quality, non-UUID header,
  uppercase UUID, plus text, quality outside alphabet, CRLF, gzip input, truncated,
  binary garbage.
- fast5 (6): base FAST5, empty, truncated half, bad magic, trailing garbage, first
  byte flipped.
- slow5 (6): base SLOW5, empty, truncated half, bad magic, trailing garbage, first
  byte flipped.

### Adapters

- `integrated-<kind>` — generated Blood harness calling `ontzip.<kind>.codec.encode_into/decode_into`
  (built from a scratch copy of the root package in `~/.ontzip/work/conformance/integrated/`,
  including `third_party/`; `needs { ... }` signatures are wrapped in `provide { ... } { ... }`).
  The harness supports both failing and non-failing `encode_into`/`decode_into` signatures.
- `integrated-cli-*` — `build/ontzip` CLI adapters: `signal-scm` 1t/4t, `signal-scm2` 4t,
  `signal-edge/fast/levels/rice/speed/speed-rice` 4t, `fastq` 1t/4t + block sizes
  32M/16M/64M, `fastq-cons` (FQZ5) 1t/4t, `pod5` 1t/4t, `bam` 1t/4t, `bam --ref` 1t/4t,
  `vcf` 1t/4t, `table --mode auto|columnar` 4t, `ref` (`--codec fastq --ref`) 1t/4t,
  `ref-auto` 4t, `bam2` 4t and `bam2 --ref` 4t (BAMZ v4, codec id 7), `bed` 4t,
  `cram` 4t (BAM + `--ref`, SAM compared to samtools), `signal-sf` 4t (ss/plasmid/chrom
  models) and `signal-sf` plasmid_v3 8t (`model_plasmid_v3.sfm`,
  `--sf-ad-lr-w 0.000001 --sf-ad-group-mode 1`), `fastq-nn` 4t (FQZ9: built-in gm
  `gm_fast2_dim2n_h192_all`, `models/zymo_fast2_dim2n_h192_all.bin`,
  `models/16s_fast2x2_h192_all.bin`) and `fastq-nn --random-access` 4t (FQZ9 v2 gm;
  payload magic `FQZ9` + expected-size checks), `fast5`/`fast5-sf` 4t, `slow5` 4t,
  `blow5`/`blow5-sf` 4t (paf/uhr models), and `auto` 4t for
  signal/fastq/pod5/bam/vcf/bed. Per-adapter timeouts (raised for shared-machine
  contention): `fastq-cons` 7200 s (1t) / 5400 s (4t); `bam2` 7200 s; `fastq-nn`
  5400 s (7200 s for 16S); `signal-sf` 3600–21600 s (plasmid_v3 8t 21600 s;
  plasmid/chrom 5400 s); `cram` 5400 s; `blow5` 5400 s; `blow5-sf` 2400–7200 s;
  `fast5`/`fast5-sf`/`slow5` 1800 s; `bed` 1200 s; every other adapter uses the
  runner `--timeout` (default 600 s).
- `experiments/*` — bench binaries (stdio-v1), `bench.json`/`conformance.json` manifests,
  or Blood-package harness fallback (`encode_into`/`decode_into`). A binary that ignores
  stdin (e.g. a standalone self-bench program) is skipped with a clear reason instead of
  being reported as a probe failure.

## Run

```sh
tools/conformance.sh --all                 # Wave 1 experiments + integrated
tools/conformance.sh --all --wave2         # + Wave 2/4 corpora (fastq_zymo, fastq_16s, pod5, pod5_wave1, bam*, vcf*, bed*, cram, fast5*, slow5*, blow5*, table, ref*)
tools/conformance.sh --experiment NAME [--corpus KEY[,KEY]] [--timeout N]
tools/conformance.sh --experiment NAME --no-corpus     # edge cases only
tools/conformance.sh --list                # show discovered adapters and skip reasons
tools/conformance.sh --selftest            # validate the runner itself (15 corpora, 12 kinds, identity benches)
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
the runner copies the package to `~/.ontzip/work/conformance/harness/<exp>/`, adds a generated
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
