# Wave 6E — ONTC v2 corpus-layer compression frontier

Branch `wave6e`, base `718cb91` (Wave 5B build
`dedfa4da…`; codec outputs identical to Wave 2H2b final build `2112a80`).
Baseline representative 16-member archive: **1,774,225,934 B** (`c9351e11…`, 229,049 chunks,
307 blocks, unique 2,577,878,875 B, dedup 94,548,520 B).
Target: **<= 1,738,741,415 B** (-2.0%).

## Outcome

Final 16-member archive: **1,724,511,114 B** (`678a5f92d1c112c92dbf413b6c1e4b93854e781f1072e4703391f79f445951fb`),
**-49,714,820 B (-2.802%)** vs baseline, **14,230,301 B under the target**.
224,681 chunks, 302 blocks, unique 2,529,080,589 B, referenced 2,623,629,109 B, dedup
94,548,520 B; metadata raw 8,761,857 B / comp 6,278,760 B (0.364% of the archive).
vs raw 2,600,545,666 B: **-33.687%**; vs tar+zstd -19 2,342,583,675 B: **-26.384%**;
vs per-file ONTZ content-level baseline 2,005,926,535 B: **-14.029%**;
vs per-file byte-exact ONTZ baseline 2,436,673,752 B: **-29.227%**.

`corpus verify --threads 12`: **OK 16/16** members, SHA-256 match (numbers in the
Verification section below).

The win comes from integrating already-proven root codecs into the corpus layer through
manifest columns and `best` auto-routing, with no new codec format:

| Member | Mode / codec (model) | Container content B | Stored est. B (proportional) | Delta vs baseline |
|---|---|---:|---:|---|
| `chr20.fna` | ref / FASTA recipe | 64,444,167 | 14,979,348 | ref |
| `demo.fasta` | ref / FASTA recipe | 235,266,715 | 40,350,392 | ref (shares 64,429,191 B with chr20) |
| `tb_nc000962.3.fasta` | ref / FASTA recipe | 4,411,532 | 2,674,103 | ref |
| `demo.bam` | best / bam2 + BGZF recipe | 31,230,633 | 29,644,105 | unchanged (baseline bam2 31,230,633) |
| `demo_normal.bam` | best / bam2 + BGZF recipe | 42,465,081 | 42,465,081 | unchanged (baseline bam2 42,465,081) |
| `demo_tumor.bam` | best / bam2 + BGZF recipe | 93,540,363 | 93,540,363 | bam2 93,540,363 vs bam v1 109,754,801: -16,214,438 |
| `giab_hg001_happy.vcf.gz` | best / vcf3 + BGZF recipe | 21,033,368 | 20,500,767 | same VCF3 container as baseline |
| `hg002_sup_wf_sv.vcf.gz` | auto / BGZF recipe + zstd blocks | 546,000,094 | 28,552,663 | unchanged (range-preserving) |
| `hg002_sv_tier1_v0.6.vcf.gz` | auto / BGZF recipe + zstd blocks | 154,770,760 | 17,667,104 | unchanged (range-preserving) |
| `chrom_acc_pba15156_pileup_A0.bed.gz` | best / bedz v2 + BGZF recipe | 7,134,583 | 5,571,015 | same BEDZ v2 container |
| `zymo_gut_200k.fastq.gz` | best / fastq-nn (FQZ9, `zymo_fast2_dim2n_h192_all.bin`) | 155,630,021 | 154,605,893 | FQZ9 155,630,021 vs FQZ5 168,120,059: -12,490,038 |
| `plasmid_basecalls.fastq` | best / fastq-cons | 3,658,610 | 3,658,610 | same FQZ5 container |
| `plasmid_556.pod5` | best / signal-sf (`model_fast64.sfm`) | 502,486,508 | 502,486,508 | fast64 502,486,508 vs SCM3 511,722,541: -9,236,033 |
| `uhr_rna004_20k.blow5` | best / blow5-sf (`model_uhr_fast64.sfm`, lr 0.003, bias 15) | 644,903,446 | 644,903,446 | B5Z3 644,903,446 vs B5Z2 655,761,223: -10,857,777 |
| `fast5_pass_far58230_5533.fast5` | best / fast5 | 6,459,859 | 6,459,859 | same F5Z2 container |
| `demo_tumor.v31.cram` | best / raw (ref chr20.fna) | 110,193,369 | 110,173,001 | unchanged raw |

Notes:
- Member `stored est.` comes from `experiments/ontc-v2/scripts/analyze_archive.py` (block
  compressed bytes attributed to member chunks, plus recipe bytes); the sum over all 16
  members is 1,718,232,258 B, matching the stored block bytes
  (raw blocks 1,595,397,463 B + zstd blocks 933,683,126 -> 122,834,795 B), plus metadata
  6,278,760 B and headers/footers = 1,724,511,114 B. Per-member stored values are
  proportional block attributions (blocks can mix adjacent members' chunks); the
  authoritative per-member sizes are the container content bytes.
- Baseline used BAMZ v4 (`bam2`) for `demo.bam` and `demo_normal.bam` and BAMZ v1 (`bam`) for
  `demo_tumor.bam`; `best` routing selects `bam2` for all three, saving 16,214,438 B on
  `demo_tumor` (demo/normal containers unchanged).
- `zymo_gut_200k.fastq.gz` is read into memory and gzip-inflated in memory; the outer gzip
  recipe reconstructs the original 284,634,034 B `.gz` file without writing a 711 MB
  decompressed temp file. ONTC zstd block compression of the FQZ9 container saves an
  additional ~1.02 MB in the archive (single-member test: container 155,630,021 B ->
  stored blocks 154,512,949 B, archive 154,933,770 B).
- `uhr_rna004_20k.blow5` uses B5Z3 SF with `models/model_uhr_fast64.sfm --sf-lr 0.003
  --sf-bias-mode 15`; `plasmid_556.pod5` uses SF fast64 `src/signal/sf/models/model_fast64.sfm`.

## Code changes (root corpus layer)

- `src/corpus/archive.blood`: `SpecEntry` gains optional columns 6–11 `model`, `sf_lr`
  (x1e5 fixed point), `sf_decay` (x1e5), `sf_bias_mode` (int), `sf_ad_lr_w` (x1e9),
  `sf_ad_group_mode` (int); `-`/empty defaults (`model=""`, 0/0/0/0/-1). Existing 5-column
  manifests parse unchanged. New helpers `spec_col`, `parse_sf_rate_col`,
  `parse_sf_ad_lr_col`, `parse_sf_int_col`; `parse_spec` reads the optional columns.
- `resolve_codec`: adds `fast5-sf`, `slow5-sf`/`blow5-sf`, `signal-sf`/`sf` codec names.
- `detect_best_mode(path, model)` for `best`:
  POD5 -> `signal-sf` if model else `pod5`; FAST5 -> `fast5-sf` if model else `fast5`;
  SLOW5/BLOW5 -> `blow5-sf` if model else `slow5`; BAM -> `ontz` + `bam2` + BGZF recipe;
  VCF -> `ontz` + `vcf` + recipe; BED -> `ontz` + `bed` + recipe; FASTQ (including
  `.fastq.gz`/`.fq.gz`) -> `fastq-nn` if model else `fastq-cons`; ONTR -> `signal-scm3`;
  CRAM -> `raw`; FASTA `>` -> `auto` (FASTA recipe); generic gzip/BGZF -> `auto`; else `raw`.
  An explicit non-`-` codec column overrides the selected codec while keeping the detected
  mode.
- `encode_ontz_container`: in-memory `fastq-nn` path (inflate gzip in memory, load FQZ9
  model, `encode_into`, `build_container(bs=8 MiB)`) and `signal-sf` path
  (`ontzip.signal.sf.encode_file(input, model, cont, threads, lr, decay, bias, bs=0 unless
  override, ad_lr_w, group_mode)`); generic `encode_file` receives `opts.model` and SF
  parameters.
- `src/corpus/cli.blood`: usage line lists optional columns; manifest spec defaults.
- `tests/corpus_tests.blood`: `make_fastq_nn` fixture + `"corpus best routing and model
  columns"` test covering `detect_best_mode` assertions, manifest column parsing,
  best+FQZ9 gzip/plain round-trips, and best+signal-sf tiny POD5 round-trip. Corpus tests
  10/10.
- `docs/USAGE.md`: manifest columns 6–11, `best` routing table, codec aliases, fastq-nn
  gzip behavior, VCF3 ontz+recipe vs `auto` range tradeoff.

ONTC format is unchanged (ONTC v1). Old archives remain readable: a 3-member archive
`/tmp/w6e/old.ontc` (5,547 B) created by the old Wave 5C binary
(main-checkout Wave 5C build, sha256 `e5fe311d…`) was verified by the new binary:
`verify: OK (3 members)` and `corpus extract` SHA-256 matched the originals for
`tests/fixtures/legacy/raw/ref.fa` (`fabb979a…`), `/tmp/w6e/small.vcf.gz` (`644b177d…`),
and `tests/fixtures/pod5/tiny_readids.pod5` (`a2f2e5e5…`).

## Create and verification

Final create command (12 threads, shared host with concurrent h2c work):

```
/usr/bin/time -l ./build/ontzip corpus create experiments/ontc-v2/manifest.tsv \
  /tmp/w6e/ontc_v2.ontc --threads 12
```

- Create: **2473.34 s real / 4146.23 s user / 20.91 s sys**, max RSS **4,546,494,464 B**
  (peak memory footprint 4,753,806,376 B); host load 71.84/93.34/86.57 at start,
  34.87/38.99/42.13 at end (other crew jobs ~6–8 cores).
- Archive: 1,724,511,114 B, sha256 `678a5f92d1c112c92dbf413b6c1e4b93854e781f1072e4703391f79f445951fb`;
  `corpus info` header: `archive: ONTC v1 size=1724511114 members=16 refs=3 chunks=224681
  blocks=302`; chunking min=2048 max=65536 block_size=8388608.
- Blocks: 190 raw codec = 1,595,397,463 B; 112 zstd codec = 933,683,126 B raw ->
  122,834,795 B stored.
- Member container lines (from create log): refs 64,444,167 / 235,266,715 / 4,411,532;
  bam2 31,230,633 / 42,465,081 / 93,540,363; vcf3 21,033,368; auto BGZF content
  546,000,094 / 154,770,760; bedz 7,134,583; FQZ9 155,630,021; FQZ5 3,658,610; SF fast64
  502,486,508; B5Z3 644,903,446; fast5 6,459,859; CRAM raw 110,193,369. All match the
  standalone codec provenance values.

Verification command:

```
/usr/bin/time -l ./build/ontzip corpus verify /tmp/w6e/ontc_v2.ontc --threads 12
```

`corpus verify /tmp/w6e/ontc_v2.ontc --threads 12`: **OK 16/16** members, SHA-256 match
(1,724,511,114 B archive; all 16 member lines `OK`). Timing: **2835.17 s real / 10693.68 s
user / 49.29 s sys**, max RSS **2,144,059,392 B** (peak memory footprint 2,237,843,952 B);
host load 62.93/47.82/44.96 at start -> 21.15/32.13/59.95 at end (12 threads; concurrent
crew jobs; wall time is load-affected, user CPU includes 12-thread overhead and the new
BAMZ v4/FQZ9/SF decodes). Verified member SHA-256 lines:
chr20 `0ff3eab7…`; demo.fasta `50c15bd3…`; tb `a7ac0cce…`; demo.bam `c48afe5d…`; demo_normal
`c3d7f3c5…`; demo_tumor `3d11695b…`; giab `78a37b2b…`; sup `ab4108ff…`; tier1 `1bc8e515…`;
pileup `632dcd63…`; zymo `4dd14919…`; plasmid_basecalls `bc957505…`; plasmid_556 `342d303b…`;
uhr `bce9ba28…`; fast5 `ff0d2a74…`; CRAM `176fc846…`.

## Per-member extraction SHA-256 vs originals

`experiments/ontc-v2/scripts/verify_members.py ./build/ontzip /tmp/w6e/ontc_v2.ontc
experiments/ontc-v2/manifest.tsv experiments/ontc-v2/results/extract_sha256.tsv 4 4`:
**members=16 ok=16 failed=0** (4 concurrent workers, `--threads 4`, 1121.7 s wall under host
load ~50). Each member was extracted to stdout and hashed; every archive SHA-256 equals the
original file SHA-256 (`extract_sha256.tsv`). This is independent of `corpus verify` (which
compares decoded bytes to archive metadata) and checks the full extract path including
gzip/BGZF/FASTA recipe reconstruction and BAM reference materialization.

## Routing vs code-change decomposition

Three measurements separate the gain from selecting already-proven codecs (routing) from the
new corpus-layer code (manifest model/SF columns, `best` routing, in-memory FQZ9 gzip path).
All archives use the same 16-member member set/order, `--threads 12`, default 8 MiB blocks,
zstd level 19. The old binary is base `718cb91` built as `/tmp/w6e/ontzip_old`
(10,209,719 B sha256 `f8d3d2fe…`).

| Config | Manifest | Archive B | SHA-256 | Delta |
|---|---|---:|---|---|
| (a) old code + old manifest | `manifest_old.tsv` (baseline modes/codecs) | **1,774,226,261** | `0991bec8…` | reference (historical documented baseline 1,774,225,934 `c9351e11…`, +327 B metadata variance; blocks identical 1,767,877,836 B) |
| (b1) old code + new manifest verbatim | `manifest.tsv` (old parser ignores cols 6–11; old `best` routes BAM->bam v1, POD5/SLOW5/FAST5/FASTQ to old codecs) | **1,841,008,597** | `faf9442e…` | +66,782,336 B (+3.764%) vs (a): old `best` routes all BAMs to BAMZ v1 (demo 39,582,837 / normal 48,523,856 / tumor 109,754,801) and `.fastq.gz` zymo to `auto` storing 711,760,223 B decompressed content (kind=1) instead of FQZ5 168,120,059 B |
| (b2) old code + routing-only manifest | `manifest_old_routing.tsv` (old syntax; BAMZ v4 for all 3 BAMs; no model/SF columns) | **1,758,065,884** | `ff368f95…` | -16,160,377 B (-0.911%) vs (a): BAMZ v4 tumor 93,540,363 vs BAMZ v1 109,754,801 (routing-only gain; old code cannot pass FQZ9/SF models) |
| (c) new code + new manifest | `manifest.tsv` (Wave 6E) | **1,724,511,114** | `678a5f92…` | **-49,715,147 B (-2.802%) vs (a)** |

Decomposition: routing-only gain (a)->(b2) is **-16,160,377 B** (BAMZ v4 tumor;
demo/normal already bam2 in the baseline manifest). Code-change gain (b2)->(c) is
**-33,554,770 B**: FQZ9 zymo -12,490,038 B, B5Z3 uhr -10,857,777 B, SF fast64 plasmid
-9,236,033 B, plus block/metadata differences (-970,922 B net; new best routing also
selects bam2 for all BAMs, FQZ9 zymo with in-memory gzip inflation, SF/B5Z3 models, and
`auto` FASTA refs). Literal new manifest on old code (b1) is 66,782,336 B **larger** than
baseline: old `best` does not route BAM to bam2 or `.fastq.gz` to fastq-nn, and ignores
model columns 6–11, so code changes are required for the new manifest to realize the gain.
Total (a)->(c) = -49,715,147 B (-2.802%) vs measured (a), or -49,714,820 B (-2.802%) vs
the documented 1,774,225,934 B baseline (327 B metadata-only build variance in (a);
compressed blocks identical 1,767,877,836 B).

Timings (all `/usr/bin/time -l`, 12 threads unless noted):
- (a) old code + old manifest create: 822.81 s real / 1128.06 s user / 11.35 s sys, max RSS
  3,022,159,872 B (peak footprint 3,052,440,552 B), host load 3.66->5.08; concurrent with
  no other corpus job (some sibling h2c load ~1-2 cores at start).
- (b1) old code + new manifest create: 1202.20 s real / 1093.21 s user / 6.89 s sys, max
  RSS 3,019,243,520 B (peak 3,168,275,480 B), load 3.74->9.58 (concurrent with b2/c creates).
- (b2) old code + routing-only manifest create: 1194.19 s real / 2180.64 s user / 9.56 s
  sys, max RSS 2,832,007,168 B (peak 2,962,574,288 B), load 3.74->9.98.
- (c) new code + new manifest create: first run 2473.34 s real / 4146.23 s user / 20.91 s
  sys, max RSS 4,546,494,464 B (peak 4,753,806,376 B) under host load 71.84/93.34/86.57 ->
  34.87/38.99/42.13 (concurrent h2c ~6-8 cores); repeat on lower-load host 1348.88 s real /
  3732.28 s user / 18.61 s sys, max RSS 4,041,867,264 B (peak 3,504,771,200 B as logged),
  host load 3.74->6.09 (concurrent with b1/b2/old verify), archive byte-identical
  `678a5f92…` 1,724,511,114 B. High load inflated wall ~1.83x (user CPU -10% on repeat);
  sizes/SHA unaffected.
- (a) old code + old manifest verify: OK 16/16, 1115.84 s real / 3230.14 s user / 12.33 s
  sys, max RSS 1,484,488,704 B (peak 1,621,837,672 B), host load 4.84->8.85 (concurrent
  with b1/b2/c creates).
- (c) new archive verify: first run 2835.17 s real / 10693.68 s user / 49.29 s sys, max RSS
  2,144,059,392 B (peak 2,237,843,952 B), host load 62.93/47.82/44.96 -> 21.15/32.13/59.95
  (concurrent sibling jobs); repeat on lower-load host: interrupted by a device session drop at `demo_normal` after `demo.bam` OK (quiet repeat `demo.bam` ~4 min vs ~22 min first run under load; no full repeat timing).
- Decode speed trade-off (honest): new archive is 2.802% smaller but verification is
  heavier: user CPU 10,693.68 s vs old 3,230.14 s (3.31x; BAMZ v4 decode is compute-heavy
  vs BAMZ v1, plus FQZ9/SF vs FQZ5/SCM3/B5Z2 and 12-thread overhead), wall 2835.17 s vs
  1115.84 s in these runs (2.54x, different host load; repeat timing above), max RSS
  2.14 GB vs 1.48 GB. Create user CPU 4,146.23 s (first) / 3,732.28 s (repeat) vs 1,128.06 s
  old (3.3-3.7x; BAMZ v4 encode and FQZ9/SF vs BAMZ v1/FQZ5/SCM3) and RSS 4.55 GB (first) /
  4.04 GB (repeat) vs 3.02 GB old (SF fast64 model + BAM2 buffers). The size win is paid
  for in encode/decode CPU and RSS; fast paths (BAMZ v1/FQZ5/SCM3/B5Z2) remain available
  by choosing the old manifest codecs.
- Concurrent workload behavior: create/verify ran with concurrent sibling h2c jobs (host
  load 63-93) and with our own parallel creates/extractions (load ~10-50). Wall times
  inflated under contention (new create 2473.34 s at load 72->35 vs 1348.88 s at load
  3.7->6.1; verify 2835.17 s at load 63->21; per-member extraction 1121.7 s at load ~50
  with 4 workers x 4T), while archive bytes/SHA and user CPU are reproducible (repeat
  create byte-identical `678a5f92…`).

## Integrity checks on the final archive

- `corpus ref`: `chr20.fna` -> `0ff3eab72be69fad01973c2261b965e1e4bd6bc49b77bb858d603ffbe11456d7`
  (OK); `demo.fasta` -> `50c15bd3c4bf5a3ee288db8f48bed59801c5d522bac6ab4188a6c452fc331995`
  (OK); `tb_nc000962.3.fasta` -> `a7ac0ccec9a03ceaca06f6b2ee06126f02e991e703800134f20811418c765809`
  (OK).
- `corpus range` (original-file byte offsets; matches `dd` slices with `cmp`):
  - `corpora/wave2/chr20.fna` offset 1,000,000 len 65,536 -> sha
    `59fc5d2bed8d5c984e62420c821fbe94553ba68fcd8cd158db6ac06247b439eb` OK
  - `corpora/wave2/demo.fasta` offset 170,000,000 len 65,536 -> sha
    `77dd39f90abf2a9649174b624bdfa4436fdc5385192e39dc325f6469bbc1d426` OK
  - `corpora/wave4/corpus/hg002_sup_wf_sv.vcf.gz` offset 1,000,000 len 65,536 -> sha
    `24424f058b218c3b8013449c489fbf1036e7d089e232db57b39cfff016f494d1` OK (BGZF recipe)
  - `corpora/wave4/corpus/hg002_sv_tier1_v0.6.vcf.gz` offset 1,000,000 len 65,536 -> sha
    `589268e2933e679104f9f8791b29cadd15beeed484416ae67789c3b91a0c93b9` OK (BGZF recipe)
  - `corpora/wave4/corpus/demo_tumor.v31.cram` offset 50,000,000 len 65,536 -> sha
    `787860310ea622abcb40074b6df4e2d8202c067d169f48df702417aa08dd32be` OK
  - ONTZ member `corpora/wave2/plasmid_basecalls.fastq`: rejected with
    `corpus: unsupported: range extraction not supported for ONTZ members` (unchanged).
  - Range offsets are bounded by the original file size (`raw_size`); e.g. the SV VCF
    compressed files are 44,040,868 / 25,738,211 B, so offsets past those are rejected as
    `bad range` (existing ONTC v1 behavior).
- `corpus extract ... - | shasum -a 256`:
  - `corpora/wave2/plasmid_basecalls.fastq` -> `bc95750529491dad0d55ff81e83704d37ae8a801695df429776702d26d69499b` OK
  - `corpora/wave4/corpus/hg002_sup_wf_sv.vcf.gz` -> `ab4108ff572d378c5bbd01b11f1c74b3fce96cb09369385cabc9b36cace7cb02` OK
  - `corpora/wave4/corpus/demo_tumor.v31.cram` -> `176fc846b7b34a0101a8b75fa7811e2b2656cd8ae36fccbadeff0d1896a5e7ce` OK
- Old archive: `corpus verify /tmp/w6e/old.ontc` -> `verify: OK (3 members)`; extract
  SHA-256 matches originals 3/3 (see above).

## Metadata probe

`experiments/ontc-v2/scripts/metadata_probe.py /tmp/w6e/ontc_v2.ontc`:

- Current metadata: raw **8,761,857 B**, zstd -19 **6,278,760 B**, lzma -9e **5,959,476 B**;
  header+members+refs 1,564,817 B, chunk table 7,189,792 B raw, block table 7,248 B.
  Chunk-table field raw/zstd -19 sizes: hashes 3,594,896 / 3,594,989; lengths
  898,724 / 466,762; block ids 898,724 / 1,181; offsets 898,724 / 751,279; crcs
  898,724 / 898,754.
- Simulated ONTC v2 compact chunk table (12 B/entry: hash + len, no crc, no block/offset):
  raw 5,166,961 B, zstd -19 **3,740,470 B** (saves 2,538,290 B vs current zstd -19);
  with varint length: raw 3,187,876 B, zstd -19 **3,525,559 B** (saves 2,753,201 B).
  Keeping CRC in the compact table gives zstd -19 5,373,877 B (saves 904,883 B).
- Not integrated in Wave 6E: would require an ONTC v2 format/metadata version bump and
  compatibility work; saving is ~2.5–2.8 MB (0.16% of the archive) versus ONTC v1
  compatibility. `metadata` is only 0.364% of the archive.

## Rejected / evaluated levers (negative results)

- **VCF3 (`ontz+recipe`, `codec=vcf`) on HG002 SV VCFs**: standalone containers
  `hg002_sup_wf_sv.vcf.gz` **20,641,831 B** (546,000,094 B logical raw; 17 blocks; encode
  7.85 s / 19.37 s user / RSS 843,104,256 B; decode 3.28 s / 0.79 s user) and
  `hg002_sv_tier1_v0.6.vcf.gz` **10,472,603 B** (154,770,760 B logical; 5 blocks; encode
  8.40 s / 18.73 s user / RSS 639,434,752 B; decode 0.96 s / 0.44 s user). Both are smaller
  than the current `auto` archive storage (28,552,663 + 17,667,104 = 46,219,767 B; container
  difference 15,105,333 B). Rejected for the representative manifest because VCF3 members
  are ONTZ members and would make `corpus range` fail on these two VCFs, violating
  "range/extract/ref unchanged"; the manifest keeps them `auto` (range-capable). A
  range-aware ONTZ access path is future work.
- **Cross-member delta VCF probe**: `experiments/ontc-v2/scripts/vcf_delta_probe.py` parsed
  both HG002 SV VCFs: sup 286 header lines / 35,807 records / 546,000,094 B raw; tier1
  102 header lines / 74,012 records / 154,770,760 B raw; shared `(CHROM,POS,REF,ALT)` keys
  **0**, shared positions **0**, identical lines **0**. No cross-member delta win between
  these two files.
- **CRAM v2 on CRAM members**: root `--codec cram` encodes a BAM input into a CRAM stream
  decoded to SAM; CRAM input is decode-only and cannot be byte-exact round-tripped. Root
  CRAM v2 on `demo_tumor.bam` is 109,229,271 B vs BAMZ v4 93,540,363 B; `samtools cram-size`
  shows the QS stream (rANS, codec 55) at 96,917,725 B dominates. The CRAM member stays raw
  (110,193,369 B, stored 110,173,001 B after zstd blocks).
- **DNA reference codecs**: standalone `zstd -19` chr20.fna 16,156,108 B, demo.fasta
  59,184,203 B, tb_nc000962.3.fasta 1,206,614 B (sum 76,546,925 B); `xz -9e` chr20.fna
  15,418,192 B (-4.57%, 74 s); `bzip2 -9` chr20.fna 17,272,338 B. Not integrated: the
  FASTA recipe stores sequence-only content and deduplicates the shared 64,429,191 B
  chr20 sequence between chr20.fna and demo.fasta; the three ref members' combined stored
  estimate is 58,003,843 B (14,979,348 + 40,350,392 + 2,674,103 B; proportional block
  attribution), already below the standalone zstd sum. Adding LZMA would add a liblzma
  dependency and change the block format for a small chr20-only gain (xz -9e vs zstd -19
  is 737,916 B on the standalone 65 MB file).
- **SF v3 384x3 (`model_plasmid_v3.sfm`) for `plasmid_556.pod5`**: container
  **498,773,529 B** (`8146a4c7…`, decoded `342d303b…`) vs fast64 **502,486,508 B**
  (`82efc046…`, decoded `342d303b…`): only 3,712,979 B smaller, while Wave 5D
  re-verification measured 530.94 s wall / 3511.56 s user encode + 526.74 s wall /
  3540.50 s user decode / RSS 4.00 GB / 2.22 GB for v3 8T vs fast64 4T 80.41 s wall /
  257.97 s user encode + 69.00 s wall / 243.28 s user decode / RSS 3.98 GB / 2.10 GB
  (~10x user CPU). The representative archive uses fast64 and still beats the target by
  14,230,301 B; the v3 size remains a measured historical/standalone result, not the final
  archive.
- **Metadata compact chunk table**: simulated saving 2.5–2.8 MB; not integrated (see above).
- **Range on BGZF-recipe members**: operates on original-file compressed byte offsets and
  is bounded by `raw_size`; existing behavior preserved.

## Gates

`blood check` ok; `blood lint` 0 findings; `blood test --timeout 120` **269/269**;
`blood build -o build/ontzip` ok (`build/ontzip` 10,226,259 B sha256
`8f0cdb1a617d1045958ec8e821df653678ce865bc2a59a518237746e440d7421`); `./build/ontzip
selftest` **34/34**; `make linux` ok (`build/ontzip-linux` 10,297,872 B static x86-64 ELF
sha256 `e66515652efb1d8b261cbe8ce5bba3e74fc909e915d6baf6f8a3984fd64ef80c`; runtime on
x86-64 Linux unverified locally). `corpus selftest` OK; `corpus list` lists 16 members;
`corpus info` header/summary as above. The final `build/ontzip` rebuild at 12:52 is
byte-identical to the 09:48 build (`8f0cdb1a…`).

## Files

- `src/corpus/archive.blood`, `src/corpus/cli.blood`, `tests/corpus_tests.blood`,
  `docs/USAGE.md` (root changes)
- `experiments/ontc-v2/manifest.tsv`
- `experiments/ontc-v2/scripts/{analyze_archive,metadata_probe,vcf_delta_probe}.py`
- `experiments/ontc-v2/results/{info.txt,analysis.txt,analysis.json,metadata_probe.txt}`
- `docs/PLATFORM.md`, `docs/SPEC.md`, `docs/BENCHMARKS.md`, `docs/EXPERIMENTS.md`,
  `README.md`, `experiments/ontc-v2/RESULTS.md` (documentation)

**Landing rebase note:** ONTC v2 was rebased onto main `2cb9563` (Wave 6A FQZ10 + Wave 6B
BAMZ v5 + Wave 6C VCF4) and gated there: `blood check` ok, `blood lint` 0 findings, `blood
test --timeout 120` **272/272**, corpus tests 10/10, `selftest` 34/34, `make linux` ok;
rebased binaries `build/ontzip` 11,581,427 B sha256
`7cd19a29fc32be102804cde286bf01904a0dbbfaf546f29873ac4d911f0823f7`, `build/ontzip-linux`
11,639,248 B static x86-64 ELF sha256
`d6219ce9039ad14efcf0d1364df7ae6aef80c940585b5b34d4f72770ff7ad97f`. The archive
measurement above (1,724,511,114 B `678a5f92…`) was made on base `718cb91` (BAMZ v4 / VCF3 /
FQZ9 containers); main's BAMZ v5 / VCF4 / FQZ10 writers will produce a smaller archive when
the manifest is re-created on main (not re-measured in this landing).

Final archive evidence lived at `/tmp/w6e/ontc_v2.ontc` (sha256 `678a5f92…`); temp archives
and scratch were cleaned after verification. The `corpora` symlink is not committed.
