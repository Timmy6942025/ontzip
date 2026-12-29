# bench-wave4 — Wave 4 benchmark harness & competitor analysis

Owner: BENCH-COMPETE thread, Wave 1.
Everything lives under `experiments/bench-wave4/`; root `tools/` and shared root files are untouched.

## What this measures

For each codec/tool on the exact same corpus files:

- **compressed size**, **ratio** (raw bytes / compressed bytes), **bits per unit** (sample/base/record)
- **encode / decode wall time**, **CPU time** (user+sys via `wait4`), **CPU utilization** (CPU/wall)
- **peak RSS** (`wait4` `ru_maxrss`; macOS bytes)
- **multithread scaling** (threads 1/2/4/8 where supported)
- **random-access latency** (CRAM/BAM region queries, BLOW5 `index`+`get`, BED.gz/VCF.gz `tabix`, FAST5 `fast5_subset`)
- **integrity / reconstruction correctness** (SHA-256 of decoded bytes vs raw; SAM SHA-256 + `samtools quickcheck` for CRAM/BGZF; per-read signal SHA-256 for FAST5/SLOW5; `slow5tools quickcheck`; Blood-native BLAKE3/XXH64/CRC32C via `bench4`)

Every entry records the exact `argv`, host load average before/after, and timestamp in
`results/wave4_results.json`. Wall times are measured on a shared machine (loadavg is recorded);
CPU times and byte counts are the reliable figures.

## Files

| Path | Purpose |
|---|---|
| `bench_wave4.py` | measurement engine + suites (`signal`, `pod5`, `fastq`, `bam`, `vcf-bed`, `fast5-slow5`, `wave4`, `random-access`) + table renderer |
| `verify_claims.py` | independent verification harness: re-runs claim manifests (`claims/*.json`) and compares bytes/round-trip |
| `claims/baselines.json` | 29 claims from `docs/BENCHMARKS.md`, `docs/benchmarks/specialized_baselines.md`, `docs/DATASETS.md` |
| `claims/competitors.json` | 154 competitor claims: 137 reuse cross-checks + 17 independent re-runs (slow5tools, FAST5, CRAM variants, BED, BLOW5, ONTZ) |
| `claims/wave4_siblings.json` | 62 claims extracted from sibling Wave 4 reports (CORPUS, AUDIT, FAST5-SLOW5, SIG-RESEARCH, FQZ6, VCF-BED, BAM-CRAM, PLATFORM, CORPUS-DEDUP) |
| `run_all.sh` | reproducible runner (`run_all.sh signal pod5 fast5-slow5 random-access vcf-bed bam fastq wave4`) |
| `scripts/fast5_signal_hash.py` | hash raw int16 signal bytes + read ids from a FAST5 (h5py; VBZ plugin via `HDF5_PLUGIN_PATH`) |
| `scripts/fast5_equiv.py` | layout-aware per-read signal equivalence between two FAST5 files/dirs (`--allow-subset`) |
| `scripts/slow5_signal_hash.py` | independent BLOW5 signal hash via `pyslow5` (slow5lib Python binding); adds order-independent `set_sha256` |
| `scripts/vbz_bench.py` | POD5 VBZ baseline (pod5-python, in-process) |
| `scripts/make_fast5.py` | derive FAST5 (VBZ/gzip6/raw) from POD5; patch `Raw/end_reason` to H5T_ENUM for slow5tools |
| `scripts/build_tools.sh` | build/install slow5tools 1.5.0, HDF5 1.14.6 + 2.3.1 bottle, h5repack, bedtools, ont_fast5_api, pyslow5 |
| `src/main.blood`, `tests/bench4_tests.blood` | Blood v0.0.25 package `bench4`: streaming BLAKE3 + XXH64 + CRC32C hasher and byte-exact comparator (`build/bench4`) |
| `results/wave4_results.json` | all measured entries (182 entries across 7 suites) + `random_access` (14 records) |
| `results/run.log` | benchmark run console log |
| `results/verification.json` | claim verification results (245 claims: 242 PASS, 3 documented FAIL findings) |
| `results/verify.log` | verification console log (full run + incremental re-verification) |
| `results/uhr_blow5_hash.json` | UHR BLOW5 signal hash (`signal_sha256` + order-independent `set_sha256`) |
| `tables/wave4_tables.md` | rendered markdown tables (results + random access) |
| `docs/benchmarks/wave4_competitors.md` | full report: methodology, corpora, results, findings, failed experiments, verification, caveats |

## Blood package (`bench4`)

`experiments/bench-wave4/package.blood` is an independent Blood v0.0.25 package:

```sh
cd experiments/bench-wave4
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
blood test && blood check && blood lint && blood build -o build/bench4
./build/bench4 selftest
./build/bench4 hash <file>          # {"bytes":N,"blake3":"…","xxh64":"…","crc32c":"…"}
./build/bench4 compare <a> <b>      # {"equal":true,"bytes":N,"first_diff":null}
```

`bench4 hash` is used by `verify_claims.py` (`kind: "hash"`) as a Blood-native integrity check
independent of Python `hashlib`. Known vectors: BLAKE3("") = `af1349b9…`, BLAKE3("abc") =
`6437b3ac…`, XXH64("abc", seed 0) = `44bc2cf5ad770999`, CRC32C("123456789") = `e3069283`.

## Competitor tools (all outside the repo, `~/.local/ontzip-tools`)

| Tool | Version | Build notes |
|---|---|---|
| slow5tools | 1.5.0 (commit `8341d93`) | built from source with HDF5 1.14.6 + zstd 1.6.0; reads VBZ FAST5 via ONT plugin (`HDF5_PLUGIN_PATH=/tmp/ontzip-tools/vbzplug`) |
| HDF5 / h5repack | 2.3.1 (bottle, relocated) + 1.14.6 (source) | 2.3.1 `h5repack` for generic HDF5 recompression; 1.14.6 libs for slow5tools + VBZ plugin ABI |
| bedtools | 2.31.1 (brew bottle) | `sort`, `merge` on BED |
| ont_fast5_api | 4.1.3 (venv-fast5) | `multi_to_single_fast5`, `single_to_multi_fast5`, `fast5_subset` |
| pyslow5 | slow5lib Python binding (venv-fast5) | independent BLOW5 signal hash |
| samtools / htslib | 1.25 | CRAM v3.0/v3.1, BGZF, region queries |
| FLAC / zstd / gzip / bgzip / tabix | 1.5.0 / 1.6.0 / Apple 487.40.2 / htslib 1.25 | generic baselines |
| SPRING / CoLoRd | arm64 source builds (existing) | `~/.local/ontzip-tools/bin/{spring,colord}-arm64` |
| POD5 VBZ | pod5-python 0.3.49 | in-process `vbz_compress_signal` / `vbz_decompress_signal` |

## Corpora

Existing Wave 1–2 corpora (`corpora/`, `corpora/wave2/`) plus Wave 4 additions:

| Corpus | Bytes | Source / provenance |
|---|---:|---|
| `corpora/wave4/fast5/PAF27096_pass_d9de0dac_0.fast5` | 149,411,680 | real ONT multi-read FAST5 v2.2 (4000 reads, 145,092,094 samples, VBZ filter 32020), from ONT Open Data / slow5tools test data (corpus-wave4 handoff) |
| `corpora/wave4/corpus/uhr_rna004_20k.blow5` | 719,411,836 | real BLOW5 v0.2.0 (zlib+svb-zd), 20,000 reads, 772,479,808 samples (corpus-wave4 handoff) |
| `corpora/wave4/corpus/demo_haplotagged_v30.cram` | 37,771,468 | genuine ONT CRAM v3.0, 5,318 records, ref `demo.fasta` (corpus-wave4 handoff) |
| `corpora/wave4/corpus/demo_tumor.v31.cram` | 110,193,369 | derived CRAM v3.1 from `demo_tumor.bam` + `chr20.fna` (corpus-wave4 handoff) |
| `corpora/wave4/corpus/tb_sample_1.bam` | 116,939,029 | ONT M. tuberculosis aligned BAM, 119,861 records, ref `tb_nc000962.3.fasta` (corpus-wave4 handoff) |
| `corpora/wave4/corpus/hg002_paw71238_10.pod5` | 479,362,680 | HG002 R10.4.1 SUP POD5, 2,027 reads, 553,650,293 samples (corpus-wave4 handoff) |
| `corpora/wave4/corpus/chrom_acc_pba15156_pileup_A0.bed.gz` | 55,948,955 | real ONT pileup BED.gz (PBA15156), 5,237,433 lines, 18 cols, raw 417,539,127 B (corpus-wave4 handoff) |
| `corpora/wave4/corpus/hg002_benchmark_v4.2.1.bed` | 11,494,021 | GIAB HG002 v4.2.1 benchmark regions BED3, 481,622 lines (corpus-wave4 handoff) |
| `corpora/wave4/bed/giab_hg001_happy.bed` | 166,794,900 | derived BED5 (chrom, start, end, ref, alt) from `giab_hg001_happy.vcf.gz`, 5,856,769 records, sha256 `8ec49d7a…` |
| `corpora/wave4/bed/human_GRCh38_trf.bed` | 7,594,623 | GRCh38 tandem-repeat BED3 from ONT Open Data wf-human-variation demo, 318,457 intervals, sha256 `729cbb38…` |
| `/tmp/ontzip-tools/fast5-chrom/chrom_vbz.fast5` | 264,721,243 | derived from `chrom_acc_576.pod5` via `pod5 convert to_fast5` + `Raw/end_reason` enum patch (`scripts/make_fast5.py`); 966 reads, 565,506,140 raw signal bytes |
| `/tmp/ontzip-tools/fast5-chrom/chrom_gzip6.fast5`, `chrom_raw.fast5` | 386,967,435 / 577,474,292 | h5py gzip-6 / uncompressed HDF5 copies of the above (for h5repack / generic baselines) |

Derived FAST5/BLOW5 temp files live under `/tmp/ontzip-tools/` and are deleted after each entry;
no decompressed corpus is written to disk.

## Reproduce

```sh
cd <repo>
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$HOME/.homebrew/bin:$HOME/.local/ontzip-tools/bin:$PATH"
# 1. build the Blood bench4 tool
(cd experiments/bench-wave4 && blood test && blood check && blood lint && blood build -o build/bench4 && ./build/bench4 selftest)
# 2. derive FAST5 files from chrom_acc_576.pod5 (once)
HDF5_PLUGIN_PATH=/tmp/ontzip-tools/vbzplug ~/.local/ontzip-venv/bin/python experiments/bench-wave4/scripts/make_fast5.py \
  corpora/chrom_acc_576.pod5 /tmp/ontzip-tools/fast5-chrom --variant all
# 3. run suites (results merge into results/wave4_results.json)
experiments/bench-wave4/run_all.sh signal pod5 fast5-slow5 random-access vcf-bed bam fastq wave4
# 4. render tables
~/.local/ontzip-venv/bin/python experiments/bench-wave4/bench_wave4.py render
# 5. verify claims independently
~/.local/ontzip-venv/bin/python experiments/bench-wave4/verify_claims.py
```

## Verification summary

`verify_claims.py` re-runs every claim from scratch (outside the benchmark harness) and compares
bytes + round-trip integrity. Final state (`results/verification.json`, 2026-12-28T00:35Z):

- **245 claims, 242 PASS, 3 FAIL** — 29 baselines (27 PASS), 62 sibling claims (61 PASS),
  154 competitor claims (154 PASS).
- **D17 update (Wave 5G, 2026-12-29):** `ontz-vcf-t4` expected bytes changed from the historical
  VCF1 value 28,733,704 ±2000 to the current VCF3 value **21,033,368 ±2000** (source note
  updated). The recorded PASS (28,733,103 B) was produced with the stale main `build/ontzip`
  (VCF1), not the final build; on the final build `enc --codec vcf` emits VCF3 21,033,368 B.
- The 3 FAILs are documented findings, not codec regressions:
  - `ontz-bam-ref-demo`: `docs/BENCHMARKS.md` claims 38,859,980 B; reproducible size is
    39,582,837 B (round-trip ok; AUDIT report's corrected value passes).
  - `ontz-fqz4-64m-gm`: `docs/BENCHMARKS.md` claims 82,311,743 B; reproducible size is
    85,626,905 B (round-trip ok; AUDIT report's corrected value passes).
  - `fqz6-zymo-64m`: sibling FQZ6 report table says 15,344,484 B; reproducible archive is
    15,344,513 B (+29 B; round-trip ok, decoded SHA-256 matches).
- Discrepancies resolved: `zstd -22` without `--ultra` clamps to level 19 (98,152,265 B; true
  `--ultra -22` is 98,168,944 B); VCF2 single-block GIAB is 20,911,952 B framed (8-byte prefix +
  20,911,944 payload); CRAM prototype demo L6 is 40,632,608 B at default block limits
  (`max_records=2000`, `max_bases=20000000`); `ind-bed-zstd19-pileup` first run was a transient
  truncated stream (32,387,072 B) and two re-runs reproduce 38,688,528 B byte-exactly; slow5tools
  f2s round-trip is verified via `slow5tools s2f` → FAST5 → h5py signal hash because pyslow5 in
  `venv-fast5` lacks zstd support.
- Incremental re-verification: `verify_claims.py --only REGEX --merge --out results/verification.json`
  replaces matching claim ids in an existing results file.
- CORPUS-DEDUP report (landed 00:36, still finalizing): 6 input file hashes + 3 per-file ONTZ reuse
  cross-checks PASS; the 1,844,389,485 B `corpus_best.ontc` archive was not retained on disk, so its
  size is not independently verified.

## Key findings (details in `docs/benchmarks/wave4_competitors.md`)

- **Signal**: ONTZ SCM3 64M 56,092,001 B beats FLAC -8 59,259,707 B (-5.3%) on raw int16 samples.
- **POD5**: ONTZ 64M beats VBZ and FLAC on chrom (229,329,414 vs 244,780,185 / 242,558,776 B) and
  plasmid (511,722,541 vs 553,997,927 / 553,602,435 B). On HG002 POD5 the earlier verbatim
  fallback (480,002,959 B) is superseded by legacy zstd 1.5.0 VBZ recompression: ONTZ SCM3
  449,754,503 B at 8M / 447,939,273 B at 64M (byte-exact; FLAC 474,217,583 B < VBZ 478,084,019 B).
- **FASTQ**: gm FQZ9 77,103,847 < SPRING 85,078,528 < FQZ4 v2 64M 85,626,905 < FQZ1 87,700,166 <
  CoLoRd 90,024,180 B (historical FQZ4 v1 81,940,062 B is decode-only);
  zymo FQZ5 168,120,059 < CoLoRd 183,765,579 < SPRING 207,489,536 B (SPRING FAIL: header `@`
  corruption, genuine lossless violation); 16S FQZ5 304,824,907 < CoLoRd 310,677,624 < SPRING
  348,765,696 B.
- **BAM/CRAM**: demo ONTZ bam 39,582,837 < CRAM L9 1T 53,724,912 B; tumor CRAM v3.0 L9
  109,343,579 < CRAM L9 8T 109,754,475 < ONTZ bam 109,754,801 < CRAM L9 1T 109,816,431 B;
  normal CRAM v3.0 47,831,714 < CRAM L9 1T 48,047,054 < ONTZ bam 48,523,856 B; TB CRAM L9
  68,738,570 < ONTZ bam 72,148,027 B. CRAM L9 scales 3.9x enc / 7.8x dec at 8T on tumor.
- **VCF/BED**: VCF3 ONTZ 21,033,368 B (VCF1 historical 28,733,103/28,733,704 B) vs zstd-19
  66,491,739 vs bgzip 90,302,885 B; BED giab zstd-19
  31,688,298 B; trf zstd-22 1,668,686 B; pileup zstd-19 38,688,528 B; hg002 zstd-19 2,396,140 B.
- **FAST5/SLOW5/BLOW5**: PAF slow5tools f2s zstd+svb-zd 97,463,774 < svb-zd 97,491,274 <
  zlib+svb-zd 103,360,059 B; chrom f2s ex-zd 239,598,232 < svb-zd 245,909,207 < zlib 248,059,279 <
  h5repack SHUF+GZIP=9 306,769,640 < GZIP=9 366,691,996 B; uhr BLOW5 recompress ex-zd 697,617,910 <
  svb-zd 714,740,307 < input 719,411,836 B; ont_fast5_api multi_to_single 161,980,214 B (4000/4000
  match), single_to_multi 132,392,014 B (4000/4000 match), fast5_subset 248,838 B (6 reads).
- **Random access**: CRAM region queries 13.4–21.8 ms vs BAM 9.2–27.9 ms; CRAM `view -c` full scan
  24–36 ms (fast record-count path) vs BAM 226–751 ms; BLOW5 index+get 12.2 ms indexed vs 8.2 ms
  no-index vs 16,648 ms full view (1361x); BED tabix giab 22.8–23.8 ms vs 153 ms full (6.4–6.7x),
  trf 17–21 ms vs 13 ms (0.6–0.8x); VCF tabix 24.9–25.3 ms vs 400 ms (15.8–16.0x).
- **Multithread scaling**: ONTZ bam 2.4–3.0x on 4T; ONTZ pod5 8M 4.0x on chrom, 1.9x on plasmid;
  ONTZ FQZ1 ~2x on 4T; ONTZ VCF1 3.3x enc / 4.3x dec; ONTZ signal on ONTR via stdin does not scale
  (86.2→86.9 MB/s), file input 4T 2.0x; slow5tools `view` gets slower with threads (54.4→24.1→20.2
  MB/s), `f2s` 3.2x on 4p.

## Methodology notes / caveats

- **Pipe tools** receive raw bytes on stdin and write compressed bytes to a temp file under
  `/tmp/ontzip-tools/bench-tmp` (deleted after each entry). Decode timing streams to `/dev/null`;
  round-trip verification decodes a second time to a SHA-256 hasher (no temp output file).
- **File-based tools** (SPRING, CoLoRd, slow5tools, samtools, h5repack, ont_fast5_api) write
  compressed output to a temp file; decoders stream to `/dev/null` (timing) or stdout/FIFO
  (verification) or produce a compressed FAST5 that is hashed in memory.
- **CRAM/BGZF sizes** include header metadata (reference path / command line), so byte counts can
  differ by tens of bytes from runs using different temp paths; verification allows ±500 B and
  checks SAM SHA-256 + `samtools quickcheck`.
- **SPRING on `zymo_gut_200k.fastq.gz`** is not lossless (header `@` corruption, documented in
  `docs/benchmarks/wave2_baselines.md`); the harness records it as FAIL.
- **CoLoRd** is run with `-q org` (lossless); its default `-q 4-avg` is lossy.
- **slow5tools `view`** decodes BLOW5 to SLOW5 ASCII (formatting-bound); `s2f` decodes to FAST5.
  Both are reported; `s2f` is the faster decode path.
- **Shared machine**: sibling threads run benchmarks concurrently; `loadavg` is recorded per
  entry. CPU times and byte counts are the reliable figures; wall MB/s varies with load.
