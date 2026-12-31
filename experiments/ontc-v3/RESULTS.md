# Wave 8D — ONTC v3 headroom pass: block compressor choice, metadata compaction, SV-VCF4 routing

Base `origin/main` `428fc7e` (Blood v0.0.28), 2026-12-31. Manifest `manifest.tsv` (same 16
members/3 refs as Wave 7C; the two HG002 SV VCFs routed as `ontz+recipe` + codec `vcf`).
Scripts: `scripts/ontc_blocks.py`, `analyze_v2.py`, `meta_v2_sim.py`, `bench_blocks.py`,
`lzc.c`, `lzma_vs_zstd.py`. ONTZ payload formats unchanged; ONTC archive version 2 written;
v1 archives remain readable; pre-Wave-8D readers fail cleanly (`corpus: invalid: bad version`,
exit 1, no output file).

## Final archive

`build/ontzip corpus create experiments/ontc-v3/manifest.tsv v3.ontc --threads 12`

- **1,590,048,095 B** sha256 `6a539e66387a4a997f2a1896f42ceba4e0b8f3083c9b267e4e72920b682fdc19`
  vs Wave 7C **1,610,350,362 B** (`0591251f…`) = **-20,302,267 B (-1.261%)**.
- 16 members, 3 refs, 174,536 chunks, 212 blocks: raw 182 (1,523,587,701 B), zstd 2
  (16,792,375 → 12,436,550 B), LZMA 28 (235,054,547 → 53,490,329 B); unique 1,775,434,623 B;
  referenced 1,840,199,062 B; dedup 64,764,439 B; chunk_refs 182,844; blocks_raw 1,775,434,623
  B; blocks_comp 1,589,514,580 B; meta_raw 1,958,981 B; meta_comp 533,419 B (meta_codec 1
  LZMA).
- Decomposition: metadata **-5,438,094 B**; blocks **-14,864,173 B** = LZMA block choice
  **-1,868,681 B** + SV-VCF4 routing **-17,593,823 B** + block-stream residual **+4,598,331 B**
  (loss of 29,784,081 B chunk dedup between the two SV VCFs, incompressible FASTA blocks
  stored raw/zstd, boundary shifts).
- Create (`--threads 12`, host load ~30–60, contended): 3,373.94 s real / 4,699.86 s user /
  37.22 s sys, max RSS 4,083,040,256 B (peak footprint 4,301,050,584 B).
- Verify (`--threads 12`): **OK 16/16**, 2,403.17 s real / 18,294.81 s user / 66.11 s sys,
  max RSS 3,329,671,168 B (peak footprint 3,272,002,752 B).
- Extract (`--threads 12`, load ~16–17): chr20.fna 2.00 s / 41,304,064 B RSS; demo.fasta
  5.64 s / 41,369,600 B RSS; sup SV VCF 4.36 s / 625,442,816 B RSS (SHA `ab4108ff…` = source);
  tier1 SV VCF 4.92 s / 276,791,296 B RSS (SHA `1bc8e515…` = source).

## Item 1 — per-block compressor choice

`BLOCK_LZMA = 2` (append-only), per-block smaller of zstd-19 / LZMA1 alone (lc=3 lp=0 pb=2
fb=273 bt4 mc=0, dict = next power of two of raw_len clamped to [4 KiB, 16 MiB], vendored
`third_party/lzma-sdk/` + `src/ffi/sf_lzma.c`); `--no-lzma` opts out. On the 28 LZMA blocks:
stored 53,490,329 B vs zstd -19 CLI 55,359,010 B = **-1,868,681 B** (`lzma_vs_zstd.py`).

Benchmark on the final archive's 30 compressed blocks (raw 251,846,922 B, stored 65,926,879 B;
4 workers; all candidates except PPMd round-tripped ok=True; PPMd encode-only via 7zz):

| Codec | Total (B) | vs stored | Encode (s) | Decode (s) |
|---|---:|---:|---:|---:|
| stored (min zstd-19/LZMA) | 65,926,879 | 0 | — | — |
| brotli11 | 64,484,867 | -1,442,012 | 700.88 | 2.05 |
| xz9e | 66,018,940 | +92,061 | 217.59 | 2.21 |
| sdk_lzma | 66,032,108 | +105,229 | 241.53 | 2.86 |
| lzip9 | 66,138,890 | +212,011 | 277.36 | 5.77 |
| zstd19 | 67,795,619 | +1,868,740 | 217.62 | 0.93 |
| zstd22 | 67,892,121 | +1,965,242 | 232.19 | 0.98 |
| ppmd16 | 68,440,413 | +2,513,534 | 66.16 | n/a |
| ppmd32 | 68,862,493 | +2,935,614 | 69.69 | n/a |
| bzip2 | 72,176,330 | +6,249,451 | 18.54 | 6.85 |

brotli11 is 1,456,248 B smaller than LZMA on the 28 LZMA blocks at ~2.84x encode time
(670.9 s vs 236.4 s) — rejected (would need a new codec ID + vendored brotli for 0.09% of the
archive). Baseline 7C content (111 zstd blocks, raw 932,904,770 B; `/tmp` scratch later wiped
by the OS): LZMA won 107 blocks saving 5,756,225 B; brotli11 won 110 blocks saving 6,988,141 B
(enc 1,854.2 s); zstd22 only -51,632 B vs zstd19; bzip2 +18,110,656; lzip9 +13,776,460;
sdk_lzma all-blocks +14,058,272; ppmd16 +25,208,816; ppmd32 +23,669,387; PPMd beat zstd on
block 115 (685,904 vs 841,406 stored) but needs external 7z.

## Item 2 — metadata compaction

v2 metadata: zigzag-delta varint member chunk ids, bare u32 LE raw-length chunk table
(4 B/chunk vs 32 B/chunk), block table unchanged, metadata compressed with smaller-of zstd-19
/ LZMA (header byte 6), `chunk_block`/`chunk_off` reconstructed at open by exact block tiling;
per-chunk CRC32C and 16 B chunk hash dropped from disk (block CRC32C and member SHA-256 checks
remain).

| Section | Wave 7C v1 (B) | Wave 8D v2 (B) | Delta (B) |
|---|---:|---:|---:|
| counts | 16 | 16 | 0 |
| members + recipes + ids | 1,986,796 | 1,255,226 | -731,570 |
| refs | 507 | 507 | 0 |
| chunk table | 6,847,264 (213,977 × 32 B) | 698,144 (174,536 × 4 B) | -6,149,120 |
| block table | 6,912 (288 × 24 B) | 5,088 (212 × 24 B) | -1,824 |
| raw metadata | 8,841,495 | 1,958,981 | -6,882,514 |
| compressed metadata | 5,971,513 (zstd-19) | 533,419 (LZMA) | **-5,438,094** |

Simulation on baseline content: ids_u32 914,452 → ids_delta_varint 230,189 B; recipes
1,062,397 B; v2-format metadata raw 2,165,841 / zstd19 681,546 / LZMA 588,690 → -5,382,823 B
vs v1 compressed metadata.

## Item 3 — SV-VCF4 routing

Two HG002 SV VCFs routed as `ontz+recipe` + `vcf` (existing kind 3 / recipe 2; no new IDs):

| Member | Raw (B) | Wave 8D container (B) | Chunks / logical (B) |
|---|---:|---:|---|
| `corpora/wave4/corpus/hg002_sup_wf_sv.vcf.gz` | 44,040,868 | 20,639,970 | 1,972 / 546,000,094 |
| `corpora/wave4/corpus/hg002_sv_tier1_v0.6.vcf.gz` | 25,738,211 | 10,469,194 | 993 / 154,770,760 |
| total | 69,779,079 | **31,109,164** | 2,965 |

Baseline stored 48,702,987 B (80 zstd blocks; unique raw VCF chunks 670,986,773 B after
29,784,081 B dedup between the two VCFs) → **-17,593,823 B**.

| Operation | Result | Time / max RSS |
|---|---|---|
| Verify (16 members) | OK 16/16; sup `ab4108ff…`, tier1 `1bc8e515…` = source | 2,403.17 s real / 18,294.81 s user / 66.11 s sys, RSS 3,329,671,168 B |
| Extract sup SV VCF | SHA = source | 4.36 s real / 4.86 s user, RSS 625,442,816 B |
| Extract tier1 SV VCF | SHA = source | 4.92 s real / 5.15 s user, RSS 276,791,296 B |
| Range sup SV VCF (64 KiB @ 12,345,678) | byte-exact vs `dd` (`8e7b5d6a…`) | 1.11 s real / 0.78 s user, RSS 1,188,659,200 B |
| Range tier1 SV VCF (64 KiB @ 4,567,890) | byte-exact vs `dd` (`4a7ba250…`) | 0.72 s real / 0.67 s user, RSS 371,015,680 B |
| Range BED member (64 KiB @ 1,000,000) | byte-exact vs `dd` (`0695e7eb…`) | 2.75 s real / 2.59 s user, RSS 845,004,800 B |
| Pre-route chunk-path range (2-member test archive, earlier in wave) | byte-exact | 0.02 s real, RSS 28,131,328 B |
| Range POD5 / CRAM | clean `Unsupported` exit 1 | — |

Intermediate temp-file decode for range (sup 0.50 s / 352,518,144 B RSS, tier1 0.40 s /
239,534,080 B RSS) wrote the 546 MB / 155 MB decoded member to `/tmp`; replaced by the
in-memory VCF/BED path (no decompressed temp file, higher RSS). BAM/BAM2 ONTZ+BGZF range
keeps the temp-file decode path (tiny fixture test passes; heavy for large BAMs: demo.bam
range decodes 128 MB raw BAM + 238 MB reference to temp files and exceeded a 120 s tool
timeout under load 17). Decision: routing kept; range/verify stay byte-correct; cost documented.

## Compatibility and gates

- v1 fixture `tests/fixtures/ontc/legacy_v1.ontc` (17,750 B sha256
  `efeabddf58743fbecfbc7ee9b4f2316e8b5919ac5025060c78bcd8b292131881`): `archive: ONTC v1`,
  verify OK 2/2, range identical to old binary.
- Old binary (`8494d77e…`, pre-Wave-8D) on v2 tiny archive (`b2cd755a…`): `corpus
  info/list/verify/extract/range` exit 1 `corpus: invalid: bad version`; extract creates no
  output file.
- `blood check` ok; `blood lint` 0 findings (1 pre-existing advice `swappable_str_params`);
  `blood test --timeout 120` **287/287**; `blood build` **11,400,179 B** sha256
  `6da6bf75343573af564c5d65bdbbbb72a51f1f382242c29cc6f7a74e28c3203a`; `selftest` **34/34**;
  `make linux` **11,751,072 B** static x86-64 ELF sha256
  `44de8539faf6c34371a8e8f9870443d3d08b72a6d6e7782451bc46d341f2ea07`; legacy conformance
  **49/49** (15 legacy, 34 current). Full conformance matrix and red-team suites were not
  re-run for Wave 8D (latest remain Wave 6 H2d on `1378263d…`).
- Not run: CRAM-forced-raw control archive (~40 min create).
