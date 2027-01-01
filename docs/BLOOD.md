# Blood v0.0.28 — capabilities, measurements, and recommendations

Status: updated 2027-01-01 for the Wave 11+12 H2i final verification on main `6d85ab1`
(Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` /
Wave 11A/11D `8e2f4d8` / Wave 10 H2h `3ecd996`; Blood v0.0.28). The v0.0.28 upgrade
measurements below were taken on the upgrade commit on top of base main `ec03fac` (Wave 7C:
ONTC cross-member CRAM recipe `CRR1`; H2e verified on `428fc7e`, rebased onto `b9e9c2f`).
Toolchain: `blood 0.0.28 (#43475fb3, store vintage #b6a0044a)`, `zig 0.17.1`, macOS arm64
(Apple M4 Pro, 12 cores, 24 GB RAM). `blood toolchain default 0.0.28` pins the global default
(Blood's stable auto-update had already flipped `~/.blood/default` to v0.0.28 once during Wave
7C, which breaks gates on a v0.0.26-pinned repo until `blood pkg update`). Every v0.0.28 number
below comes from a command run on 2026-12-30 in a clean worktree at `ec03fac`; the v0.0.26 deep dive
(2026-12-29, including its v0.0.25 Wave 1 measurements) is retained below as a labelled
historical appendix.

Current build note (Wave 13+14 H2j final verification on `main` `b2fbcf1` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-01, Blood v0.0.28): `build/ontzip` **11,699,123 B** sha256 `846289b729788c7bd3bd551674852a62136b9c55204fed88bad6128104c350a6`, `build/ontzip-linux` **12,054,816 B** static x86-64 ELF sha256 `3b53e1e7cbbe81cee62d8e4af1e9c807d792b35d9b00bc794ae59f85c6f9ada3`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **317/317**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `846289b7…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`), `make linux` ok. Full conformance matrix fresh on `846289b7…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T12:18:57Z–14:36:14Z, merged 14:48:17Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=846289b7…`; all 135 H2i entries present with identical decoded SHA-256 and exactly the 15 expected container-size changes (12 `integrated-cli-bam2-*` entries: tumor +123,217 B, normal +89,867 B, demo +81,585 B; 3 `integrated-cli-fastq-nn-*` entries: gm +1,548 B, zymo +1,559 B, 16S +1,560 B) plus updated `expected_bytes`; see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `846289b7…` (2027-01-01T12:18:57Z–12:49:54Z, 1,857 s, host load 85–200 from sibling threads; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 40/40 (38 previous + new `fqz10_sme_batch`, `bamz6_default_block`), audit 48 probes 47 ok / 1 info / 0 defects (46 previous + new `bam2_default_block_size`, `fqz10_sme_roundtrip`; the two H2i `info` probes `help_no_dna_cm` and `corpus_range_overflow` are now `ok`; only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.16). Combined 16-member ONTC archive on the final tree **1,584,145,154 B** sha256 `d3d94ace3c9eea359dabf966dde0be81394705db385debe96ab174220523455d` (16 members, 3 refs, 174,436 chunks, 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM; create 1,983.18 s real / 3,950.88 user / 35.22 sys, max RSS 3,239,575,552 B; delta vs H2i archive 1,583,848,593 B `90715720…` = +296,561 B from the 6 MiB BAMZ and T=128 FQZ10 defaults). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **1,251.63 s real / 2,739.04 user / 23.03 sys, max RSS 2,240,888,832 B** (13:58:29Z→14:19:21Z). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 34.74 s real / 119.08 user / 1.11 sys / 1,468,661,760 B RSS at `--threads 12` and 111.04 s / 109.27 / 0.93 / 393,527,296 B at `--threads 1`; `chr20.fna` (65,518,244 B) 8.62 s / 30.64 / 0.35 / 1,466,531,840 B at 12T and 29.35 s / 28.80 / 0.26 / 393,969,664 B at 1T; SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12/12) and full extracts of all 4 routed members are byte-identical to source (0.23–1.10 s per range, 4.59–10.72 s full extracts); full extracts of the 3 BAM members stream to SHA-256 = source (`demo.bam` 180.33 s, `demo_normal.bam` 123.41 s, `demo_tumor.bam` 181.59 s at 12T). BAM partial ranges (Wave 13A path): 8/8 byte-identical vs source slices (23.27–56.74 s for non-empty ranges, 0.17 s for empty/clamp; load 7–17), bad requests fail cleanly rc=1–2. Old reader `999bfd1d…` reads the archive (`corpus info` rc=0), extracts the 6 MiB BAM2 `demo.bam` member byte-exactly (69,977,139 B `c48afe5d…` = source, 256.33 s at 12T), and rejects the new FQZ10 T=192 zymo member cleanly (rc=1 `corpus: invalid: decode failed ... fastq-nn quality decode`); Wave 13A/14A readers also read `corpus info` rc=0. Feature verification on `846289b7…`: Wave 13A `corpus range` overflow → rc=2 `corpus: range overflow: offset + length exceeds u64`; `--help` lists `--no-dna-cm`/`--no-lzma`/`--threads`; BAM2 random-access slice `demo_tumor.bam` chr20:17350000-17360000 (raw BAM 7,238,414 B `d2e8bb65…`, 173 records) encodes to 1,817,130 B `6c726949…` (block_size 6,291,456) and decode, `bam2sam`, `get-block` 0+1 concat, `get-record` 4/4 and `get-region` (158 records, 6,698,010 B, `7e2980ea…`) are byte-exact. FQZ10 (Wave 14A): gm default T=128 **76,418,655 B** `829aac1a…` (10 blocks), `ONTZIP_SME=0` 76,417,107 B `30bbdffc…`, `ONTZIP_SME_T=16` 76,417,259 B `928feab1…` byte-identical to canonical T=16, decoded `417e1b94…` = source; zymo with model 155,010,632 B `548bb553…` (19 blocks, T=128), decoded `4fb5bda6…`; 16S with model 270,171,281 B `dc859bd0…` (33 blocks, T=128), decoded `d8ea3349…`; old T=4 containers decode byte-exact on old and new readers, new T=128/T=192 containers are rejected cleanly by the old reader. BAMZ v6 (Wave 14B): tumor 91,593,234 B `dbe4c1b1…` (62 blocks), normal 41,653,647 B `ae0403d0…` (27), demo 30,208,111 B `944a257a…` (21), decoded SHA-256 = raw BAMs (`a1258890…`, `656f95f8…`, `cdb6ed56…`); explicit `--block-size 32M` reproduces tumor 91,470,017 B `edb4dbbc…` and demo 30,126,526 B `5e95373f…`; old binary `999bfd1d…` decodes new 6 MiB containers byte-exactly and the new binary decodes old 32 MiB containers byte-exactly (H2j timings are load-confounded; use the low-load Wave 14B numbers). VCF4 re-measured: GIAB **20,599,877 B** `47738bb6…`, Tier1 **9,795,367 B** `486b74d6…`, SUP **19,668,485 B** `26cb077f…`, decoded SHA-256 = sources. x86-64 Linux runtime verified on GitHub Actions run 53137245545 (head `9b0c78a`, asset sha256 `3b53e1e7…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 57.6 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2j (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B changes).

Earlier build note (Wave 11+12 H2i final verification on main `8e58609`, build base `6d85ab1` = Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8` / Wave 10 H2h `3ecd996`, 2027-01-01): `build/ontzip` **11,666,019 B** sha256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`, `build/ontzip-linux` **12,048,096 B** static x86-64 ELF sha256 `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`), `make linux` ok. Full conformance matrix fresh on `999bfd1d…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T05:44:21Z–07:36:30Z, merged 07:36:57Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped (explicit `--experiment` selection of the 70 runnable experiments; the 31 non-runnable discovery entries H2h listed as skipped are not part of this run), **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=999bfd1d…`; all 129 H2h entries present with identical decoded SHA-256 and only the 9 VCF4 size changes (3 experiments × GIAB/SUP/Tier1) plus 6 added `integrated-cli-bam2-1t`/`integrated-cli-bam2-ref-1t` entries (3 bam corpora each; +102 edge checks, +6 extra checks); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `999bfd1d…` (2027-01-01T06:10:13Z–06:26:18Z, 965 s; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 38/38 (35 previous + new `ontc_dna_cm`, `vcf4_side_streams`, `ontc_bam_range`), audit 46 probes 43 ok / 3 info / 0 defects (2 new observations: top-level `--help` omits `--no-dna-cm`/`--no-lzma`; pre-existing `corpus range` offset+length u64 overflow trap at `src/corpus/cli.blood:220`, not fixed; see `docs/REDTEAM_WAVE4.md` §13.14). Combined 16-member ONTC archive on the final tree **1,583,848,593 B** sha256 `90715720e24c6bc036662fd60197c5bf6e7963d46b719add320da00a62ef4444` (16 members, 3 refs, 174,194 chunks, 212 blocks: 153 raw, 31 zstd, 0 LZMA, 28 DNA-CM; create 1,393.82 s real / 4,313.63 user / 17.50 sys, max RSS 4,540,497,920 B; delta vs Wave 12A archive 1,585,502,696 B `19d4e285…` = −1,654,103 B; vs Wave 11B baseline 1,588,552,216 B `41e44ef4…` = −4,703,623 B). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **2,362.71 s real / 5,452.64 s user / 14.91 s sys, max RSS 2,366,062,592 B** (06:07:41Z→06:47:04Z, load 15.62→26.92). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 41.08 s real / 132.69 user / 0.75 sys / 1,463,517,184 B RSS at `--threads 12` (load 21.79→22.59) and 113.41 s / 113.08 / 0.25 / 394,100,736 B at `--threads 1` (load 22.59→11.15); `chr20.fna` (65,518,244 B) 11.31 s / 35.36 / 0.48 / 1,466,499,072 B at 12T (load 11.15→11.70) and 29.57 s / 29.43 / 0.09 / 393,428,992 B at 1T (load 11.70→10.78); SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12 cases, load 10-24): all 12 byte-exact vs the original source file slice (4×64 KiB main ranges + 0+100 + 50,000,000+131072 + tail clamps 868 / 38,211 / 48,955 B + empty range 0 B `e3b0c442…` + 0+100); 0.17-1.43 s each, max RSS 57.5-346.8 MB. Full extracts streamed to SHA-256 for all 4 routed members match the source (`giab_hg001_happy.vcf.gz` 11.22 s / 359.6 MB RSS, `hg002_sup_wf_sv.vcf.gz` 4.53 s / 816.9 MB, `hg002_sv_tier1_v0.6.vcf.gz` 5.16 s / 305.9 MB, `chrom_acc_pba15156_pileup_A0.bed.gz` 8.96 s / 355.6 MB at `--threads 12`, load 6.75→7.58); full extracts of the 3 BAM members streamed to SHA-256 = source (`demo.bam` 271.30 s / 430.96 user / 1,257,865,216 B RSS, `demo_normal.bam` 233.47 s / 418.88 / 714,129,408 B, `demo_tumor.bam` 329.74 s / 623.29 / 918,110,208 B at `--threads 12`, load 7.58→2.39). BAM partial ranges (Wave 11B path) on the final archive: demo b3 211.76 s / 478.56 user / 770,293,760 B RSS (load 11.27→16.34); normal b0 227.71 s / 760.42 user / 476,299,264 B (load 16.34→15.54); tumor b3 412.72 s / 1,193.81 user / 690,667,520 B (load 15.54→43.91); demo boundary (blocks 0+1) 506.88 s / 752.93 user / 832,028,672 B (load 43.91→37.96); normal boundary 380.99 s / 686.42 user / 775,536,640 B (load 24.87→27.94); tumor boundary 395.94 s / 648.05 user / 1,145,143,296 B (load 27.94→11.09); demo empty 103.44 s / 103.14 user / 679,133,184 B (load 11.09→6.75); demo clamp 102.81 s / 102.56 user / 746,274,816 B (load 6.75→6.75). All 8 outputs byte-identical to the original `corpora/wave2/*.bam` slices (SHA-256 `1017f9a6…`, `941893a3…`, `f76bc4bc…`, `db391fa6…`, `ff5a79ec…`, `210a366a…`, `e3b0c442…`, `41f45e0c…`); bad requests (non-numeric offset/length, negative, missing member, 2^63 with len 0) fail cleanly rc=1-2. Note: the empty/clamp ranges take ~103 s single-thread CPU because `extract_range_ontz_bgzf` materializes the in-memory BAM reference from the ONTC ref member (`demo.fasta` 238 MB / `chr20.fna` 65 MB), which on the final tree are DNA-CM blocks (single-thread DNA-CM decode ~2.4 MB/s: 113.4 s for demo.fasta, 29.6 s for chr20.fna; LZMA in Wave 11B decoded in ~1.7 s). The range slice itself decodes only the overlapping BAM2 blocks; outputs are byte-exact. Wave 11B landing numbers were 86-330 s per range at load 4-26; H2i times are higher because of load 11-44 plus the DNA-CM ref decode. Old readers `bf2b6537…` / `86315f12…` / `4afd26f9…` / `2d1052a7…` reject the archive cleanly (`corpus: invalid: bad block table entry`). VCF4 re-measured on `999bfd1d…`: GIAB **20,599,877 B** (`de5edef1…`), Tier1 **9,795,367 B** (`acb72e39…`), SUP **19,668,485 B** (`787c06c9…`), decoded SHA-256 = source. `--no-dna-cm` chr20.fna archive 14,324,590 B `51045106…` (8 LZMA blocks, 0 DNA-CM; verify OK; extract SHA-256 = source). x86-64 Linux runtime verified on GitHub Actions run 53097702144 (head `dba7c88`, asset sha256 `cc915742…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 commands pass** (failures=0, 88.5 s; every size and SHA-256 matched the captured outputs; the `info` example now runs on `/tmp/ontz-qs/signal.ontz`; Python 46/46 tests). docs/RELEASE_NOTES_v1.0.1.md still describes the v1.0.1 candidate at `3ecd996` (tag/release pending; Wave 11+12 post-candidate changes are summarized in CHANGELOG.md and docs/RESULTS.md).

## 1. Verdict

- **The v0.0.28 upgrade is clean for ONTZ: no Blood source changes were needed.** `blood pkg
  update` updated the `verify` pin `5e39bf1df33b` → `c3b7430d145e` (`refs/tags/v0.0.28`);
  `blood rewrite --to 0.0.28 --from 0.0.26` (and `--to 0.0.27 --from 0.0.26`) report **0 files
  would change** with no notes. Root gates on v0.0.28: `blood check` ok, `blood lint` 0
  findings (1 pre-existing advice), `blood test --timeout 120` **276/276**, `blood build -o
  build/ontzip` ok, `./build/ontzip selftest` **34/34**, `make linux` ok, `python3
  tools/legacy_conformance.py --bin build/ontzip` **49/49** (34 current, 15 legacy, 0 failed).
- **Codec output bytes are unchanged.** Two binaries built from the same tree — one with the
  v0.0.26 toolchain (reproducing `build/ontzip` 11,583,107 B sha256 `3eba740b858c6059…`
  exactly), one with v0.0.28 — produced byte-identical containers on **28/28** fixture/codec
  A/B cases (auto on FASTQ/ONTR/VCF/BED/BAM/POD5/FAST5/SLOW5; `bam2 --ref`; `bam --ref`;
  `fastq`; `fastq --ref`; `fastq-cons`; `fastq-nn`; FQZ6; `vcf` + fallback; `bed` + BED18;
  POD5 VBZ/fallback/readids; FAST5; SLOW5; `signal` + `signal-scm3`; `cram` on two fixture
  pairs). Both binaries decoded every container to identical bytes (cross-read both ways),
  and decoded SHA-256 matched the input raw bytes where the codec is byte-preserving. An
  ONTC tiny archive (11 members, 150,231 B sha256 `1a6d72ea0eda447a…`) was byte-identical,
  `corpus verify` OK 11/11, and deterministic across two runs; larger corpus encodes were also
  byte-identical: `signal_subset.ontr` auto 56,818,260 B sha256 `11f9226572fbc7a0…` (decode
  `b647f6ca126712cd…`), `chrom_acc_576.pod5` pod5 230,175,242 B sha256
  `7955860bad48d8db…` (decode `98e2130ddf9476f6…`), `demo.bam` `bam2 --ref chr20.fna`
  37,069,172 B (decode raw BAM 128,498,002 B), `gm24631_271.fastq.gz` fastq 87,700,166 B
  (decode raw FASTQ `417e1b94…`). Legacy conformance 49/49 re-verifies every fixture's
  container/raw SHA-256 and byte-exact 1T/4T decode.
- **Binary sizes move in opposite directions.** Same tree: `build/ontzip` **11,333,923 B** sha256
  `8494d77ee1d0b48f4771db731087ee4868e19f63c1f554e9ef229ff9d3550e96` vs v0.0.26
  11,583,107 B sha256 `3eba740b858c6059…` (**-249,184 B, -2.15%**); `build/ontzip-linux`
  **11,699,040 B** sha256
  `65082148ce386926b2794580d45818597cfa35685e01b8872a1f2e32ef7054be` vs v0.0.26
  11,681,008 B sha256 `d3791f60cca0fcb2…` (**+18,032 B, +0.15%**). The native build shrinks
  notably; the Linux static build grows slightly. Both were rebuilt with canonical output
  paths (`build/ontzip`, `build/ontzip-linux`).
- **The upgrade is a lockfile + docs change only.** No `.blood` file changed; `package.lock`
  pins `refs/tags/v0.0.28` (commit `c3b7430d145ebedb7248e0b92a86780d14c8c211`, hash
  `blake3:11a28cbf2cb3c2915410378eaa02fb52e521b58189988a679ef5468294e0ca1f`). `package.blood`
  has no `toolchain:` field or root `Grant` entries and the repo has no `.blood-version`, so no
  manifest edits were needed. `tools/bench.py` and `tools/conformance.py` host strings and
  `docs/conformance/legacy_fixtures.{json,md}` were refreshed to v0.0.28 / the new build.
- **v0.0.28 remains production-ready for ONTZ's hot kernels.** The upgrade did not change the
  compiled codec semantics or outputs; the v0.0.26 kernel measurements (§4 of the historical
  appendix) remain the current evidence for Blood-vs-C kernel choices, and the v0.0.28 gates
  exercise the full 276-test suite, 34 selftests and 49 legacy fixtures unchanged.
- **H2i final verification on main `6d85ab1` (2027-01-01, Wave 11+12 post-candidate tree):**
  `build/ontzip` 11,666,019 B sha256
  `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`, `build/ontzip-linux`
  12,048,096 B sha256
  `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok,
  `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **312/312**,
  `selftest` 34/34, legacy conformance 50/50 (16 legacy, 34 current; refreshed for
  `999bfd1d…`), Python 46/46, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B
  `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`), `make linux` ok. Full
  conformance matrix, red-team suites (`serious_total=0`; platform 38/38, audit 46 probes 43
  ok / 3 info / 0 defects), combined 16-member ONTC archive **1,583,848,593 B** sha256
  `90715720e24c6bc036662fd60197c5bf6e7963d46b719add320da00a62ef4444` (153 raw, 31 zstd, 0
  LZMA, 28 DNA-CM; create 1,393.82 s real / 4,313.63 s user / 17.50 s sys, max RSS
  4,540,497,920 B), VCF4 GIAB 20,599,877 B / Tier1 9,795,367 B / SUP 19,668,485 B, and
  x86-64 Linux runtime on GitHub Actions run 53097702144 were all run fresh on `999bfd1d…`;
  see `docs/REDTEAM_WAVE4.md` §13.14 and `docs/PLATFORM.md` §34.
- **H2h final verification on main `5b95cba` (2027-01-01, v1.0.1 candidate):** `build/ontzip`
  11,533,043 B sha256 `bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432`,
  `build/ontzip-linux` 11,903,328 B sha256
  `2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef`; `blood check` ok,
  `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **304/304**,
  `selftest` 34/34, legacy conformance 50/50 (16 legacy, 34 current; refreshed for
  `bf2b6537…`), `make lib`/`make lib-test` ok, Python 29/29, `make linux` ok. Full conformance
  matrix fresh on `bf2b6537…` (68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, 1,909/1,909 edge-case checks, 66/66 extra checks). Red-team suites fresh on `bf2b6537…`
  (2027-01-01T01:22:59Z–01:43:35Z, 1236.3 s): 0 serious findings (corrupt 16/28,616, fuzz
  21/1,856, stream 22/22, cross_version 47/47, platform 35/35 with new `ontc_stream_range` +
  `bamz_random_access`, audit 41 probes 40 ok / 1 info / 0 defects with new `version_command` +
  `libontzip_error_paths`; see `docs/REDTEAM_WAVE4.md` §13.12). x86-64 Linux runtime verified
  on GitHub Actions run 53068715636 (asset sha256 verified, static stripped x86-64 ELF, selftest
  34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). 16-member
  ONTC archive 1,588,552,216 B sha256 `41e44ef4…`, verify OK 16/16 (create 1975.38 s real / 4561.50 s user / 15.85 s sys, max RSS 2,222,800,896 B; verify 1833.32 s real / 4395.22 s user / 11.52 s sys, max RSS 2,381,955,072 B).
- **H2g final verification on main `c420996` (2026-12-31, v1.0.0 release build):** `build/ontzip`
  11,466,707 B sha256 `79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`,
  `build/ontzip-linux` 11,817,248 B sha256
  `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`; `blood check` ok,
  `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` 300/300,
  `selftest` 34/34, `make linux` ok, legacy conformance 50/50 (16 legacy, 34 current;
  refreshed for `79bc926c…`), Python API 16/16. Full conformance matrix fresh on `79bc926c…`
  (2026-12-31T19:38:30Z–20:58:12Z, 5 queues, merged 2026-12-31T21:01:41Z): 68 experiments /
  129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, 1,909/1,909 edge-case
  checks and 66/66 extra checks, every entry `build_sha256=79bc926c…`. All red-team suites
  fresh on `79bc926c…` (2026-12-31T19:40:17Z–19:54:09Z, 832.3 s): 0 serious findings (corrupt 16
  codecs / 28,616 cases, 50 accepted_invalid bam2; fuzz 21 targets / 1,856 cases; stream 22/22;
  cross_version 47/47; platform 33/33; audit 39 probes, 38 ok / 1 info / 0 defects; details in
  `docs/REDTEAM_WAVE4.md` §13.11). x86-64 Linux runtime verified on GitHub Actions
  `ubuntu-latest` run 53027258651 (asset sha256 verified, static stripped x86-64 ELF, selftest
  34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips incl.
  `bam2 --ref` and `signal-fst2`). 16-member ONTC v2 archive reproduced on `79bc926c…`:
  1,588,552,216 B sha256 `41e44ef4…` (create 2182.70 s real / 4159.46 s user / 39.27 s sys,
  max RSS 2,078,326,784 B).
- **H2f final verification on main `caa61a3` + H2f fix `f201204` (2026-12-31):** `build/ontzip`
  11,416,851 B sha256 `fd59bc10c94a525dec5eeaaa291aaa54a49bce8cc8bf351cdabd0930ead345fc`,
  `build/ontzip-linux` 11,782,048 B sha256
  `095e280108643e3a70650e719a918e4dc78c049b384b5bcc96b9d1894457dc1e`; `blood check` ok,
  `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` 299/299,
  `selftest` 34/34, `make linux` ok, legacy conformance 50/50 (16 legacy, 34 current;
  refreshed for `fd59bc10…`). Full conformance matrix fresh on `fd59bc10…` (2026-12-31T03:00:07Z–2026-12-31T04:53:35Z, 5
  queues, merged 2026-12-31T04:54:11Z): 67 experiments / 128 entries / 25 corpora, 0 failures, 0 probe
  failures, 14 skipped, every entry `build_sha256=fd59bc10…`. All red-team suites fresh on
  `fd59bc10…` (2026-12-31T02:42:28Z–03:06:08Z): 0 serious findings (corrupt 16 codecs /
  28,616 cases, 50 accepted_invalid bam2; fuzz 21 targets / 1,856 cases; stream 22/22;
  cross_version 47/47; platform 33/33 with the new `bamz6_mm6` probe; audit 39 probes, 38 ok /
  1 info / 0 defects). H2f fix `f201204` (`src/ffi/bamz2.c`) reloads the BAMZ v4 decode model
  for v4 payloads on non-SME hosts (the pre-H2f binary `97b5583b…` failed legacy `bamz4` on
  x86-64 Linux, run 52885828860); x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest`
  run 52886454198 (asset sha256 verified, static stripped x86-64 ELF, selftest 34/34, corpus
  selftest OK, legacy conformance 50/50, 9 byte-exact round-trips incl. `bam2 --ref` and
  `signal-fst2`).
- **H2e final verification on main `428fc7e` (2026-12-30/31):** `build/ontzip` 11,333,923 B
  sha256 `8494d77ee1d0b48f…`, `build/ontzip-linux` 11,699,040 B sha256 `65082148…`; `blood
  check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120`
  276/276, `selftest` 34/34, `make linux` ok, legacy conformance 49/49 (15 legacy, 34 current;
  refreshed for `8494d77e…`). Full conformance matrix fresh on `8494d77e…`
  (2026-12-30T20:55:45Z–23:00:28Z, merged 2026-12-31T00:04:57Z): 64 experiments / 125 entries /
  25 corpora, 0 failures, 0 probe failures, 14 skipped, every entry `build_sha256=8494d77e…`,
  34/34 key-size checks match. All red-team suites fresh on `8494d77e…`
  (2026-12-30T19:04:57Z–19:18:51Z): 0 serious findings (corrupt 15 codecs / 27,437 cases, 50
  accepted_invalid bam2; fuzz 20 targets / 1,768 cases; stream 21/21; cross_version 47/47;
  platform 32/32 with the new ONTC kind 7 `ontc_cram_recipe` probe; audit 39 probes, 38 ok / 1
  info / 0 defects). On rebased `6379e87` (Wave 8R x86-64 scalar SCM/SF decode fixes) the
  macOS build is byte-identical `8494d77e…` and `make linux` gives 11,700,128 B sha256
  `b2883590…` (matching the Linux verification workflow).

## 2. Toolchain and release notes

- `blood --version` → `blood 0.0.28 (#43475fb3, store vintage #b6a0044a)`; `zig version` →
  `0.17.1`.
- `blood toolchain list` → `0.0.20, 0.0.21, 0.0.22, 0.0.23, 0.0.25, 0.0.26, 0.0.27, * 0.0.28
  (default)`. `blood toolchain default 0.0.28` set the global default; `~/.blood/default ->
  toolchains/v0.0.28`.
- `blood update --check` → `blood 0.0.28 is up to date` (exit 0); `~/.blood/update-stable.etag`
  is `0.0.28 https://anoma.ly/release "57947891301bae1c30448561a5895e76"`.
- `blood rewrite --list` → `namespace-semicolon, explicit-visibility, bare-match-variant,
  leading-dot, callable-type, attribute-syntax, drop-batches` (same seven passes as v0.0.26).
- `blood pkg update` → `pkg: updated lockfile (1 change(s)) ~ verify (5e39bf1df33b ->
  c3b7430d145e)`. Root `package.lock` now pins `refs/tags/v0.0.28`, commit
  `c3b7430d145ebedb7248e0b92a86780d14c8c211`, hash
  `blake3:11a28cbf2cb3c2915410378eaa02fb52e521b58189988a679ef5468294e0ca1f` (was
  `refs/tags/v0.0.26`, commit `5e39bf1df33b6f948a10ad29dc8060682bf0233d`, hash
  `blake3:d25cf4bb535f147a3b9029e4cf117ea87a2aa94edfaf9d0b1d82c877823243f1`).
- `blood rewrite --to 0.0.28 --from 0.0.26` → `0 files would change.` (no notes);
  `blood rewrite --to 0.0.27 --from 0.0.26` also → `0 files would change.` The direct
  0.0.26→0.0.28 run covers both release migration sets and no ONTZ file matched a migration.
- Release notes: <https://github.com/anomalyco/blood/releases/tag/v0.0.27> and
  <https://github.com/anomalyco/blood/releases/tag/v0.0.28>. `UPGRADE.md` / `api-diff.txt`
  sha256: v0.0.27 `01ef624f7ccfc81e1c314393ff19d3edb1515035e8edef6d2547d8ff53d79174` /
  `e677efe10427e11ab2acb676cd35d6918479ec673b2afccf4aa3de1c26630aff` (41 removed, 297
  changed, 757 added); v0.0.28
  `34c3cd5235948ec4c146a093ac40543cc0b104efbae07a57be6a61ce447ed544` /
  `83c93220651f27afe7ab42e2012e9b829a580230c8c4d9bac142797534abb964` (api-diff header:
  4 removed, 3 changed, 47 added).
- Fresh-store check (`blood --db /tmp/bk/db028 check`): 1.51 s real / 6.38 s user / 0.47 s sys
  (single run); warm 0.01 s. (v0.0.26 record: 1.27 s real / 5.56 s user / 0.47 s sys, warm
  0.013 s; v0.0.25 record: 2.26 s / 7.39 s.)
- `blood lint` on the root: exit 0, **0 findings**, 1 pre-existing advice
  `src/cram/cram.blood:113:1: advice lint[swappable_str_params] (ontzip.cram.recipe_rebuild_file)`
  (introduced by Wave 7C on v0.0.26; unchanged by the upgrade). `blood-lint.json` is
  `{"allow": ["unwired_export"]}`.

## 3. What changed in v0.0.27 and v0.0.28 that matters to ONTZ

**v0.0.27 (2026-12-30; 41 removed / 297 changed / 757 added signatures).** Release highlights
are explicit `tls.Tls`/`crypto.Crypto` capabilities across the networking stack, an expanded
MCP package suite, gRPC compression/status details, `pkg/text/font`, a Parquet writer,
linear values in `std.Box`, default service-op parameters, pinned `Ffi.archives`, stricter
ownership/capability/manifest checks, and a separate `UPGRADE.md`. Audited against ONTZ:

- **No ONTZ code uses any removed or changed v0.0.27 API.** Removed symbols are in
  `bsqlite`, `grpc`, `http`/`http.h2`, `std.sys.win_join_wide_path`, `tls`/`tls.io`, and
  `ui.doc`; `rg` over `src/`, `tests/` and `package.blood` finds no `tls.`, `crypto.`,
  `http.`, `mcp.`, `yaml.`, `bsqlite`, `regex.`, `otel.`, or `ui.` references. `blood check`
  and the full test suite pass with zero source edits.
- **Language/ownership/capability tightening does not touch ONTZ:** root `Grant` entries now
  require `source:` (ONTZ `package.blood` has no `Grant`, only `test_deps` `verify`); `@deriver`
  helper-cone ceilings, `fork`/inner-`provide` restrictions, and non-entry raw `extern service`
  `needs` rules leave ONTZ's stateless FFI `provide { ... }` blocks and `shareable extern
  service` declarations compiling unchanged; mutated literal/constant owning locals settle as
  owned and implicit acquires/copies of owned interior-mutable values are rejected — no ONTZ
  site needed a change.
- **`Vec.filled` / `NonEmptyVec.filled` / `Arena.filled` / `buf.filled` / `slice.new` now
  require `T: std.Clone`:** ONTZ's `Vec.filled` calls are `u8`, `i16`, or `u32` (all `Clone`)
  and compile unchanged.
- **Format/ABI bumps:** `blood_core.CACHE_FORMAT` 43→47, `SIG_HASH_DOMAIN` `b2.sig.v16`→`v17`,
  BIR `WIRE_VERSION` 32→33 (`FORM_VERSION`/`SLOT_FORM_VERSION` stay 5), hot-reload
  `std.hot.HOT_LEASE_UNWIND_ABI` 1→2, `blood.hot_state_abi` v13→v14, `blood.hot_box_tag`
  v1→v2. ONTZ does not use hot reload; the old v0.0.26 lock pin fails immediately on v0.0.27+
  until `blood pkg update` (we updated the lock). Local compiler caches are invalidated and
  rebuilt automatically.
- **`blood lint` changes:** naming rules no longer run implicitly on `std/` and `pkg/` unless
  `{"lexicon": true}` is set in `blood-lint.json`; `unwired_export` now checks `pkg/` by
  default (ONTZ's root `blood-lint.json` allows `unwired_export`). Root lint result is
  unchanged: 0 findings, 1 pre-existing advice.
- **Silent behavior changes audited:** `http` static-file dotfile defaults / redirect header
  stripping, `otel` SDK resource defaults, `proto.gen` `Merger`/gRPC `needs`, `terminal` legacy
  LF → `Ctrl-J`, `yaml` plain-integer `as_f64`, `vt` 1-based pixel mouse reports,
  `std.os.UnixPeer.pid` on macOS, `bsqlite.Val.JsonText`, `grpc` encoding headers, and MCP
  2026-07-28 conformance changes are all outside ONTZ's code. ONTZ's `verify.property` /
  `verify.spec` tests (the `verify` test dependency moved to the v0.0.28 tag) pass 276/276;
  `verify.WitnessOrigin.Trial.campaign_seed` becoming `Option<u64>` is not referenced directly
  in ONTZ.
- **Other v0.0.27 additions noted but unused:** `std.Box.into_inner`, default service-op
  parameters, `Ffi.archives`, source `fork { ... }` → typed `BirOp.Fork`, `blood build
  --wasm-stack-size`, `blood-dev ci select-tests`, `drop-batches` pass, `--to` note scoping.

**v0.0.28 (2026-12-30; api-diff 4 removed / 3 changed / 47 added signatures).** Release
highlights are AWS-LC + Argon2 static backends replacing OpenSSL (`crypto.awslc`/`tls.awslc`),
smooth discrete wheel scrolling in `pkg/motion`/`pkg/ui`, default OTLP `User-Agent`, MCP
conformance helpers, and compiler/LSP/audio fixes. Audited against ONTZ:

- **Removed (4):** `crypto.openssl.Live`, `crypto.openssl.Sys`, `tls.openssl.Live`,
  `tls.openssl.Sys` — not used by ONTZ (no `crypto`/`tls` deps or references). **Changed
  (3):** `ui.Input.Wheel` adds defaulted `notch`/`page`; `ui.engine.Ephemera` adds defaulted
  `wheel_kind`; `ui.engine.ScrollAt` adds defaulted `wheel`/`wheel_last_ns`/`wheel_most` — not
  used by ONTZ. `blood rewrite --to 0.0.28 --from 0.0.26` reports 0 files would change.
- **Store/cache/wire/hot ABI unchanged from v0.0.27** (`CACHE_FORMAT` 47, BIR `WIRE_VERSION`
  33, `FORM_VERSION` 5, `SLOT_FORM_VERSION` 5, `HOT_LEASE_UNWIND_ABI` 2); no second cache
  invalidation between 0.0.27 and 0.0.28.
- **Type checker:** `std.Unsafe` may now be listed beside sibling providers in the same
  `provide { ... }` block (#12323); typed C pointer checks in FFI signatures now require the
  actual `std.ffi.{Ptr, MutPtr, CFn}` origin (#12333). ONTZ keeps `std.Unsafe` inside
  `src/ffi/` only, uses `std.ffi.CStr` plus slice/`@ptr` FFI declarations, and passes
  `blood check` unchanged.
- **`blood lint`:** extended `banned_knob_name` under `{"lexicon": true}` (flags `Ctx`, `Ctrl`,
  `Err` suffixes, `service`/`trait` declarations, non-public type/service/trait names). ONTZ
  does not enable `lexicon`, and root lint stays 0 findings (1 advice).
- **`std.cli.report` (#12488):** returns exit code 1 on stdout write errors other than
  `BrokenPipe` when printing help/version/completion. ONTZ does not use `std.cli`; CLI exit
  codes are unchanged (`selftest`, legacy conformance 49/49, and the A/B suite exercise them).
- **`verify` VM scheduler (#12483):** the VM fiber scheduler is seeded per `simulate` trial;
  ONTZ's `verify.spec` refinement test in `tests/verify_container_tests.blood` passes in
  276/276. `std.f32.pow` fast path, `bsqlite` FTS5/tombstone changes, compiler store compaction
  and LSP fixes are not on ONTZ paths.
- **`Ffi.archives` / `--read-only-store` (#12067):** `blood --read-only-store test|build` may
  fetch pinned `Ffi.archives` on demand, while `--frozen`/`--offline`/`BLOOD_OFFLINE=1` stay
  offline. ONTZ uses plain `common.c_sources` (no `Ffi.archives`), so no download or archive
  pin is involved.
- **Behavior changes outside ONTZ scope:** default OTLP `User-Agent` (`otel.USER_AGENT`),
  `std.cli.report` exit codes, UI wheel easing, `audio` bandlimiting, MCP conformance helpers.

## 4. Verified measurements on v0.0.28 (2026-12-30, base main `ec03fac`)

| Check | Result |
|---|---|
| `blood check` | `ok: check` (1.17 s real / 5.42 s user first run; 0.01 s warm; fresh-store 1.51 s / 6.38 s user / 0.47 s sys) |
| `blood lint` | exit 0, **0 findings**, 1 pre-existing advice (`src/cram/cram.blood:113`, `swappable_str_params`); 0.28 s real |
| `blood test --timeout 120` | `ok listed=0 picked=276 executed=276 passed=276 failed=0 skipped=0 refused=0` (18.39 s real / 99.13 s user / 9.43 s sys; corpora hardlinked into the worktree's gitignored `corpora/`: `corpora/chrom_acc_576.pod5` and `corpora/wave2/demo.bam`) |
| `blood build -o build/ontzip` | ok; **11,333,923 B** sha256 `8494d77ee1d0b48f4771db731087ee4868e19f63c1f554e9ef229ff9d3550e96` (19.96 s real / 87.49 s user / 6.30 s sys first v0.0.28 build) |
| `./build/ontzip selftest` | `selftest: 34/34 passed` |
| `make linux` | ok; **11,699,040 B** static x86-64 ELF stripped sha256 `65082148ce386926b2794580d45818597cfa35685e01b8872a1f2e32ef7054be`; 177 LLVM IR shards, 52 native C sources, vendored zstd 1.5.7; 58.42 s real / 102.60 s user / 15.25 s sys |
| `python3 tools/legacy_conformance.py --bin build/ontzip` | **49/49** (34 current, 15 legacy, 0 failed); refreshed `docs/conformance/legacy_fixtures.{json,md}` for `8494d77e…` (11,333,923 B) |
| Base binary rebuild (v0.0.26 toolchain, same tree) | reproduces `build/ontzip` **11,583,107 B** sha256 `3eba740b858c6059a86bc1bf144b1445aade37abe5a75d6f9e900a5a4146e891` exactly |
| A/B fixture/codec encodes | **28/28** containers byte-identical (size + SHA-256) between v0.0.26 and v0.0.28 binaries; decoded bytes identical for all 28 both directions; raw SHA-256 matches input where byte-preserving |
| A/B ONTC tiny archive | 11 members, **150,231 B** sha256 `1a6d72ea0eda447a…`, byte-identical; `corpus verify` OK 11/11; deterministic across two runs |
| A/B corpus encodes | `signal_subset.ontr` auto **56,818,260 B** `11f9226572fbc7a0…` (decode `b647f6ca126712cd…`), `chrom_acc_576.pod5` pod5 **230,175,242 B** `7955860bad48d8db…` (decode `98e2130ddf9476f6…`), `demo.bam` `bam2 --ref chr20.fna` **37,069,172 B** `7f4cf56a93edf386…` (decode raw BAM 128,498,002 B `cdb6ed56…`), `gm24631_271.fastq.gz` fastq **87,700,166 B** `8a86587e5aea353c…` (decode raw FASTQ `417e1b94…`): containers byte-identical between v0.0.26 and v0.0.28, decoded bytes identical |

**Build sizes and hashes (old vs new):**

| Build | Blood v0.0.26 (`ec03fac` + Wave 7C) | Blood v0.0.28 | Delta |
|---|---|---|---|
| `build/ontzip` | 11,583,107 B `3eba740b858c6059a86bc1bf144b1445aade37abe5a75d6f9e900a5a4146e891` | **11,333,923 B `8494d77ee1d0b48f4771db731087ee4868e19f63c1f554e9ef229ff9d3550e96`** | **-249,184 B (-2.15%)** |
| `build/ontzip-linux` | 11,681,008 B `d3791f60cca0fcb27c5a9e262930b00276ae1d2c99b89b84c618018ca4312647` | **11,699,040 B `65082148ce386926b2794580d45818597cfa35685e01b8872a1f2e32ef7054be`** | **+18,032 B (+0.15%)** |

The output path is embedded in Blood binaries (building the same tree to another path changes
the hash); the table uses the canonical `build/ontzip` and `build/ontzip-linux` paths. The
base binary was rebuilt with `~/.blood/toolchains/v0.0.26/blood` in the same worktree (with the
`package.lock` temporarily at the v0.0.26 pin) and matched the recorded `3eba740b…` hash.

## 5. Recommendations (v0.0.28)

- **Stay on Blood v0.0.28 and keep `package.lock` pinned to `refs/tags/v0.0.28`.** The stable
  auto-updater can flip `~/.blood/default`; a repo left on an older lock pin fails immediately
  with `package.lock: \`verify\` exceeds its package.blood edge: the ref pin (expected
  refs/tags/v0.0.28 for toolchain 0.0.28; run blood pkg update)`. Run `blood pkg update` after
  any toolchain change.
- **No ONTZ source changes are needed for v0.0.27/v0.0.28.** Future code should respect the new
  rules: `std.Vec.filled`/`slice.new`/`buf.filled` require `T: std.Clone`; root `Grant` entries
  (if ever added) require `source: .Blood`/`.Git { ... }`; typed C pointers in FFI signatures
  must use `std.ffi.{Ptr, MutPtr, CFn}`; `std.Unsafe` stays confined to `src/ffi/`.
- **Keep C FFI where the v0.0.26 kernel measurements showed C ahead** (PMULL CRC32C, libzstd
  level 19 ratio, BAMZ range coder, FQZ4 CM qmix); pure Blood remains equal/better for XXH64,
  rANS, SCM3 predictor, and zstd L3-class metadata. The v0.0.28 upgrade did not change the
  codec implementation or outputs; the historical appendix §4 has the full Blood-vs-C table.
- **Do not add `crypto`/`tls`/`ui` deps without migrating to `awslc`** (v0.0.28 removed
  `crypto.openssl`/`tls.openssl`; `crypto.awslc`/`tls.awslc` use pinned `Ffi.archives` and
  first-use downloads unless prefetched with `blood pkg fetch`). ONTZ currently needs neither.
- **Prefer canonical build paths when recording hashes** (`build/ontzip`, `build/ontzip-linux`)
  and expect different sizes/hashes for scratch output paths.

## 6. Migration notes (v0.0.26 → v0.0.28)

- Run `export PATH="$HOME/.blood/bin:$HOME/.local/bin:$HOME/.homebrew/bin:$PATH"`, set the
  default (`blood toolchain default 0.0.28`), then `blood pkg update` and `blood rewrite --to
  0.0.28 --from 0.0.26` (preview; apply with `--apply` if files change). In ONTZ:
  - `blood pkg update` updated `package.lock`: `verify` ref `refs/tags/v0.0.26` →
    `refs/tags/v0.0.28`, commit `5e39bf1df33b6f948a10ad29dc8060682bf0233d` →
    `c3b7430d145ebedb7248e0b92a86780d14c8c211`, hash
    `blake3:d25cf4bb535f147a3b9029e4cf117ea87a2aa94edfaf9d0b1d82c877823243f1` →
    `blake3:11a28cbf2cb3c2915410378eaa02fb52e521b58189988a679ef5468294e0ca1f`.
  - `blood rewrite --to 0.0.28 --from 0.0.26` reported **0 files would change** (and the
    intermediate `--to 0.0.27 --from 0.0.26` preview also reported 0 files). No `deps`/`caps`/
    `Grant`/enum/pattern edits were needed.
  - Gates on v0.0.28: `blood check` ok; `blood lint` 0 findings (1 pre-existing advice);
    `blood test --timeout 120` 276/276; `blood build -o build/ontzip` ok; `./build/ontzip
    selftest` 34/34; `make linux` ok; legacy conformance 49/49.
  - Binary sizes/hashes: v0.0.26 11,583,107 B `3eba740b…` / 11,681,008 B `d3791f60…` →
    v0.0.28 11,333,923 B `8494d77e…` / 11,699,040 B `65082148…` (-249,184 B / +18,032 B).
  - Output compatibility: 28/28 A/B fixture/codec encodes byte-identical between the v0.0.26
    and v0.0.28 builds of the same tree; ONTC tiny archive and corpus encodes byte-identical;
    decoded SHA-256 values match.
- Historical v0.0.25 → v0.0.26 migration is retained in the appendix (§9 there): verify pin
  `427981f4 → 5e39bf1d`, `blood rewrite --to 0.0.26 --from 0.0.25` 0 files / 1 note
  (`std.Tape`), and the v0.0.26 behavior changes (`std.bytes.Writer` removed, `{ CONST }`
  pattern binding, `RawWalk.next()` → `next_raw()`, etc.).
- `blood rewrite --apply` updates `toolchain:` in `package.blood`/`workspace.blood` when
  present; ONTZ has no such field and no `.blood-version` file.

## 7. Reproducing

```sh
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$HOME/.homebrew/bin:$PATH"
cd <repo>

# Toolchain and lockfile
blood toolchain default 0.0.28
blood --version                     # blood 0.0.28 (#43475fb3, store vintage #b6a0044a)
blood update --check
blood pkg update                    # verify pin -> refs/tags/v0.0.28
blood rewrite --to 0.0.28 --from 0.0.26

# Root gates (hardlink the gitignored corpora files if corpora/ is absent)
blood check && blood lint
blood test --timeout 120
blood build -o build/ontzip && ./build/ontzip selftest
make linux
python3 tools/legacy_conformance.py --bin build/ontzip

# A/B output check: build the same tree with the v0.0.26 toolchain
# (~/.blood/toolchains/v0.0.26/blood) with package.lock temporarily at the v0.0.26 pin,
# then compare `enc` containers and `dec` outputs across fixtures/corpora and `corpus create`.
```

## 8. Files left

- `package.lock` — `verify` pinned to `refs/tags/v0.0.28` (commit `c3b7430d…`).
- `docs/BLOOD.md` — this document (updated for v0.0.28; v0.0.26 deep dive retained below as a
  labelled historical appendix, including its v0.0.25 measurements).
- `docs/conformance/legacy_fixtures.{json,md}` — refreshed by the 49/49 run (build sha256
  `8494d77e…`, 11,333,923 B).
- Other docs/tools updated to v0.0.28: `docs/SPEC.md`, `docs/CROSSCOMPILE.md`, `README.md`,
  `docs/BENCHMARKS.md`, `docs/EXPERIMENTS.md`, `docs/PLATFORM.md`, `docs/COMPATIBILITY.md`,
  `docs/REDTEAM_WAVE4.md`, `docs/USAGE.md`, `docs/ARCHITECTURE.md`, `docs/RESULTS.md`,
  `docs/README.md`, `docs/conformance/README.md`, `docs/conformance/leaderboard.md`,
  `docs/benchmarks/leaderboard.md`, `tools/bench.py`, `tools/conformance.py`.

---

# Historical appendix: Blood v0.0.26 deep dive (retained)

The sections below were written for the 2026-12-29/30 v0.0.26 upgrade and are retained
unchanged as historical measurements (section numbers refer to the v0.0.26 document). They
include the v0.0.25 Wave 1 deep dive and v0.0.26 measurements on `88c67fb` and `f4d7613`.

### 1. Verdict

- **The v0.0.26 upgrade is clean for ONTZ: no Blood source changes were needed.** `blood pkg
  update` updated the `verify` pin `427981f4d5a5` → `5e39bf1df33b` (`refs/tags/v0.0.26`);
  `blood rewrite --to 0.0.26 --from 0.0.25` reports **0 files would change, 1 note**
  (`std.Tape` non-prop trial semantics in `tests/verify_container_tests.blood:1687`; the repo
  has no `reject()`/`assume(false)` calls). Root gates on v0.0.26: `blood check` ok, `blood
  lint` 0 findings, `blood test --timeout 120` **272/272**, `blood build -o build/ontzip` ok,
  `./build/ontzip selftest` **34/34**, `make linux` ok, `python3 tools/legacy_conformance.py
  --bin build/ontzip` **49/49** (34 current, 15 legacy, 0 failed).
- **Codec output bytes are unchanged.** Two binaries built from the same tree — one with the
  v0.0.25 toolchain, one with v0.0.26 — produced byte-identical containers on **19/19** A/B
  fixture encodes (auto, `bam2 --ref`, `fastq`, `fastq-cons`, `fastq --ref`, `bed`, POD5,
  FAST5, SLOW5, FQZ6/FQZ9 fixtures), and decoded SHA-256 values match the manifest raw
  hashes (`small.fastq` `688b2d9a…`, `small.ontr` `7ceff3e1…`, `small.bed` `3d852497…`,
  `small.vcf` `a5ca0f86…`, `small_ref.fastq` `97b4ba99…`, `bam2_ref` `606ca21c…`). Legacy
  conformance 49/49 re-verifies every fixture's container/raw SHA-256 and byte-exact 1T/4T
  decode.
- **v0.0.26 binaries are slightly smaller.** Same tree: `build/ontzip` **11,482,227 B** sha256
  `30f2587bb588381899e5b71e7022d9819136ace7e00dd89e02da018e79e72cbd` vs v0.0.25
  11,581,427 B sha256 `7cd19a29…` (**-99,200 B, -0.86%**); `build/ontzip-linux`
  **11,528,344 B** sha256 `a0bd169e42d8c747addd07a9c58e325a24bb2cdb0df39cf3471ee14d90ba3340`
  vs v0.0.25 11,639,248 B sha256 `d6219ce9…` (**-110,904 B, -0.95%**).
- **v0.0.26 remains production-ready for ONTZ's hot kernels.** Fresh 0.0.26 kernel runs show
  pure Blood matching or beating C for XXH64 (27.2 vs 27.2 GB/s), rANS (251 vs 271 MB/s encode,
  135 vs 132 MB/s decode), the SCM3 predictor (216 vs 235 MB/s, bit-identical), and zstd
  L3-class compression (371 vs 356 MB/s encode; 1,783 vs 1,326 MB/s decode; +0.68% size vs
  libzstd L3). C stays materially better for PMULL CRC32C (15.7 vs 7.3 GB/s, 2.16x), libzstd
  level 19 ratio (2,188,133 B vs 2,657,702 B, 17.7% smaller), the BAMZ range coder (C 69 vs
  Blood 27 MB/s encode, 21 vs 19 MB/s decode), and FQZ4 CM qmix (C 6 vs Blood 5 MB/s encode,
  Blood 4 vs C 5 MB/s decode); CM smix is C 11 vs Blood 9 MB/s encode and equal at 9 MB/s
  decode.
- **Build and tooling are fast and useful.** On 0.0.26: warm root build 4.24 s (one run; 6.32 s
  earlier on the shared host), cold (`BLOOD_OBJ_CACHE=0 BLOOD_NO_VERDICT_CACHE=1`) 16.20 s
  real / 71.88 s user for the 11.48 MB root; fresh-store `blood check` 1.27 s real / 5.56 s
  user (warm 0.013 s), improved from v0.0.25's 2.26 s real / 7.39 s user (warm 0.01 s);
  Linux cross-compile 54.3 s real / 97.6 s user (176 LLVM IR shards, 43 native C sources,
  vendored zstd 1.5.7). `blood bench`, `blood profile` PMU/static/`--prove`/`--alloc` all work
  on 0.0.26.

### 2. Toolchain and release notes

- `blood --version` → `blood 0.0.26 (#26b18274, store vintage #33f2e756)`; `zig version` →
  `0.17.1`.
- `blood toolchain list` → `0.0.20, 0.0.21, 0.0.22, 0.0.23, 0.0.25, * 0.0.26 (default)`.
- `blood rewrite --list` → `namespace-semicolon, explicit-visibility, bare-match-variant,
  leading-dot, callable-type, attribute-syntax, drop-batches` (v0.0.25 had the first six;
  `drop-batches` is new in v0.0.26).
- `blood pkg update` → `pkg: updated lockfile (1 change(s)) ~ verify (427981f4d5a5 ->
  5e39bf1df33b)`. Root `package.lock` now pins `refs/tags/v0.0.26`, commit
  `5e39bf1df33b6f948a10ad29dc8060682bf0233d`, hash
  `blake3:d25cf4bb535f147a3b9029e4cf117ea87a2aa94edfaf9d0b1d82c877823243f1`.
- `blood rewrite --to 0.0.26 --from 0.0.25` →
  `notes (not edited automatically): tests/verify_container_tests.blood:1687:30: std.Tape: in
  blood test, non-prop trials now skip on reject() or assume(false) only when returning
  cleanly; a later trap, failed assert, or returned error fails the trial on the VM too
  (matching native and prop); return early after reject()/assume(false)`
  and `0 files would change, 1 note.` `--apply --allow-dirty` reports `0 files changed,
  1 note.` and leaves the tree untouched.
- `blood update --check` → `blood 0.0.26 is up to date` (exit 0).
- Fresh-store check (`blood --db /tmp/bk/db026 check`): v0.0.26 1.27 s real / 5.56 s user /
  0.47 s sys; warm 0.013 s. (v0.0.25 Wave 1 record: 2.26 s real / 7.39 s user; warm 0.01 s.)
- Release notes: <https://github.com/anomalyco/blood/releases/tag/v0.0.26>; `UPGRADE.md`
  sha256 `0b8aa0b5bac3c93c7c3550a361444dba860bc60936816bb17f07aaf27b014502`, `api-diff.txt`
  sha256 `18cadcf90bf281d384d3d525e2fe5a5cbe29308ec6c487a2bd3aa9a9fef6b2ae`.

**What changed in v0.0.26 that matters to ONTZ (audited against this tree):**

- **Silent pattern change (#7118):** `{ CONST }` in struct/variant patterns (`match`, `is`,
  `let`, `catch`, `quote`) always binds a local `CONST`, never a `const` or unit variant.
  Audited `src/**` and `tests/**`: no single-identifier `{ CONST }` struct/variant patterns
  that matched a const/unit variant exist. Matches use field bindings
  (`CodecError.Invalid { reason }`, `verify.Proof.Proved { stats }`, `MAct.Truncate { kind }`)
  and the only `{ UPPER }` braces are if-expressions, `fails { ErrorType }` signatures, and
  `else { X }` blocks. No source change needed; write `{ CONST: CONST }` in future code.
- **`std.bytes.Writer` dropped (#8654):** not used; ONTZ uses `std.bytes.Bytes` and `Vec<u8>`
  (`Bytes.with_vec` is new in v0.0.26 if a writer-style API is ever needed).
- **`MmapAdvice`/`FileAdvice` → `AccessAdvice`, `gzip.Bits` → `deflate.Bits`,
  `Compression.None` → `Identity`:** none used in `src/` or `tests/`.
- **`RawWalk.next()` → `next_raw()` (#9385):** no `std.walk.Raw*` usage; the `next_raw` /
  `next_raw_stream` functions in `src/fast5/` and `src/slow5/` are ONTZ's own and unchanged.
- **Minimum pin 0.0.26; `CACHE_FORMAT` 43, `WIRE_VERSION` 32, `FORM_VERSION` 5,
  `hot_state_abi` v13:** old v0.0.25 lock pin fails immediately on 0.0.26 with
  `error: package.lock: \`verify\` exceeds its package.blood edge: the ref pin (expected
  refs/tags/v0.0.26 for toolchain 0.0.26; run blood pkg update)`; `blood pkg update` fixes it.
- **New rejections in language/deps:** undeclared pkg refs (#8925), outside `internal/` deps
  (#8533), unconstrained `impl` params, non-C `extern` returns, bare primitive/param `fails`,
  `for` binder viewness, bad `@std.Name`, phantom-generic derives, `abi.C` `_blood_abi_*`,
  dep `entry` is not a root (#8271). `blood check` on the root package passes clean, so none
  are present. `pkg add <path>` now uses `Package.name`.
- **CLI/store:** `blood daemon`/`BLOOD_DAEMON*` dropped (#9314), `blood-dev changelog` dropped;
  foreign `--db` exits 2; non-dir root `not_a_dir`; `map` exits 1 if missing; `guide` reads
  `share/guide/`; `test --list` plan-only; `bench --compare` exits 1 on 0 hits;
  `show --expanded --json` and `profile` tightened. Root commands used by ONTZ (`check`,
  `lint`, `test`, `build`, `rewrite`, `pkg`, `bench`, `profile`, `--db`) were exercised on
  0.0.26.
- **`std.Tape` non-prop trials:** skip on `reject()`/`assume(false)` only when returning
  cleanly; later trap/failed assert/error fails the trial on the VM too. `blood rewrite`
  flags `tests/verify_container_tests.blood:1687` (the `m_random_walk` helper uses
  `std.Tape`); tests pass 272/272 on native and VM, and no `reject()`/`assume(false)` calls
  exist in the repo.
- **Highlights not needed today but noted:** `tls.Tls`, `crypto.Crypto`, `tls.openssl`,
  redacted `std.crypto` JSON/`Show`, Brotli, OTLP/gRPC, `Image16`/TGA/TIFF, `f64` math,
  `NonEmptyVec`, `Option.cloned`, `Bytes.with_vec`, `pkg search`, auto-fetch deps,
  `--pass drop-batches`.

### 3. Language and std capabilities verified (v0.0.26)

`experiments/blood-caps/` is a standalone Blood package (`package.blood` with FFI symbols
`probe_sum_ptr`/`probe_scale_ptr` from `src/c_probe.c`) whose `src/tests.blood` exercises each
feature. On v0.0.26: `blood test` **13/13**, `blood lint` **0 findings**, `blood build` ok,
`blood_caps all` (run from the repo root) completes cleanly. The v0.0.25 Wave 1 capability
matrix (same tests) is unchanged; the v0.0.25 numbers are shown in parentheses where they
differ.

| Capability | Tested in `tests.blood` | Result on v0.0.26 (v0.0.25 in parentheses) |
|---|---|---|
| `@derive(Copy, Eq, Ord, Hash, Show, Default)` | `Point` struct | compiles, equality/ordering/hash/show/default work |
| `@derive(Copy, std.SoA)` | `SoAPoint` | compiles and field access works |
| Linear types | `linear struct Token`, `Vec.new_linear/push_linear/pop_linear/drain_with` | linear ownership enforced; drain consumes |
| `@budget(max_heap_allocs: 0)` | hot loop over fixed buffer | `heap_allocs_delta=0`, `buffer_copies_delta=0` (acc=127,493,856) |
| `@overflow(wrap)` | wrapping arithmetic function | wraps as declared |
| `requires` / `ensures` | guarded function | checked in tests |
| SIMD `u8x32` / `u8x16` `udot` | DNA 2-bit histogram | 23,431 / 23,223 MB/s best/med vs 751 / 736 MB/s scalar LUT (31.2x best; v0.0.25 19,902 / 19,410 vs 599 / 159) |
| `scope` / `fork` / `all` / `race` | structured concurrency | compiles and runs; arms need typed literals (`2u64`) |
| `par_map` / `par_map_dynamic` | CRC32C over 8 threads | 1T 7,314 / 7,039 MB/s → 8T 31,602 / 30,821 MB/s best/med (4.3x best; v0.0.25 6,015 / 2,757 → 18,619 / 15,398) |
| `Channel` / `Sink` / `Shared` / `Mutex` | 1M u64 messages, cap 1024 | 8.92 ms = 112 M msg/s (v0.0.25 16.96 ms = 58.9 M msg/s); sum exact 499,999,500,000 |
| Atomics | 8 threads × 2M `fetch_add` | 54.42 ms = 36 M ops/s (v0.0.25 51.44 ms = 38.9 M ops/s); total exact 2,000,000 |
| FFI `@ptr` read + mut | `probe_sum_ptr`, `probe_scale_ptr` | works with Blood slice ABI `(ptr, len)` |
| C ABI export | `@derive(abi.C)` + `blood pkg add abi` | staticlib 532,648 B + `--emit-header`; cdylib 118,377 B (verified in Wave 1 on v0.0.25; not re-run on v0.0.26) |
| `std.compress` deflate/gzip/zstd | 1 MiB FASTQ text roundtrip | deflate enc 221 / dec 1,766 MB/s; gzip dec 1,945 MB/s; zstd dec 1,935 MB/s; sizes deflate 282,101 B, gzip 282,119 B, zstd 313,498 B (v0.0.25: 177/1,170, 1,256, 1,467 MB/s; same sizes) |
| `std.hash` crc32c/xxh64/blake3/fnv1a/WyHash | roundtrip/known vectors | all compile and agree with C where compared; CRC32C 1T 7,314 / 7,039 MB/s (v0.0.25 5,766 / 3,271) |

`experiments/blood-caps/results/caps_run1.log` and `blood_test.log` hold the v0.0.25 logs;
the v0.0.26 run was invoked with `/tmp/bk/blood_caps all` from the repo root (output shown
above). `blood_test` summary on v0.0.26:
`ok listed=0 picked=13 executed=13 passed=13 failed=0 skipped=0 refused=0`.

### 4. Kernel benchmarks: Blood vs C FFI

`experiments/blood-kernels/` builds one binary (`blood_kernels`) that runs each kernel in Blood
and in C on the same buffers in the same process, verifies identical results, and prints
best/median timings. C sources: `src/c_kernels.c` (XXH64, range coder, rANS, SCM3 predictor,
FQZ4 CM, zstd wrapper) and `src/checksum_hw.c` (PMULL CRC32C). Blood sources:
`src/xxh_blood.blood`, `src/rans_blood.blood`, `src/scm_blood.blood`,
`src/cm_blood.blood`, plus `std.hash.crc32c` and `std.compress.zstd` in `src/main.blood`.

Command: `/tmp/bk/blood_kernels all` from the repo root (built with Blood v0.0.26). Single run
on 2026-12-29; timings below are best / median and MB/s is derived from the input size.

| Kernel (input) | Blood best / med | C best / med | Ratio (best) | Verify |
|---|---|---|---|---|
| CRC32C (16 MiB) | 2.31 ms / 2.35 ms → 7,272 / 7,138 MB/s | 1.07 ms / 1.07 ms → 15,707 / 15,629 MB/s | C 2.16x | equal, `4152848138` |
| XXH64 std (16 MiB) | 0.62 ms / 0.62 ms → 27,167 / 26,847 MB/s | — | — | equal |
| XXH64 Blood u2 (16 MiB) | 0.62 ms / 0.63 ms → 27,154 / 26,611 MB/s | 0.62 ms / 0.62 ms → 27,167 / 27,021 MB/s | equal (C +0.05% best) | equal, `6286766540796929594` |
| XXH64 C u4 (16 MiB) | — | 0.62 ms / 0.62 ms → 27,239 / 27,111 MB/s | — | equal |
| Range coder enc (2 MiB symbols, 16 ctx × 256 sym, 8-bit tree, limit 4096) | 77.33 ms / 77.78 ms → 27 / 26 MB/s | 30.31 ms / 30.69 ms → 69 / 68 MB/s | C 2.55x | ok, clen 1,836,624 |
| Range coder dec | 107.52 ms / 109.14 ms → 19 / 19 MB/s | 97.42 ms / 97.60 ms → 21 / 21 MB/s | C 1.10x | ok |
| rANS enc (2 MiB symbols, 128 ctx × 128 sym, prec 10, 4 chunks, slot table) | 8.35 ms / 8.48 ms → 251 / 247 MB/s | 7.72 ms / 7.73 ms → 271 / 271 MB/s | C 1.08x | both true |
| rANS dec | 15.53 ms / 15.57 ms → 135 / 134 MB/s | 15.85 ms / 15.92 ms → 132 / 131 MB/s | Blood 1.02x | both true |
| SCM3 predictor pass (`corpora/signal_subset.ontr`, 138,208,120 B, 69,097,518 samples, cfg 0, ctx mode 0) | 637.83 ms / 639.56 ms → 216 / 216 MB/s | 587.28 ms / 588.21 ms → 235 / 234 MB/s | C 1.09x | samples/hash/counts identical, hash `4383360887764` |
| FQZ4 CM smix enc (first 1,000,000 bases of `corpora/wave2/plasmid_basecalls.fastq`) | 106.36 ms / 106.55 ms → 9 / 9 MB/s | 90.59 ms / 90.63 ms → 11 / 11 MB/s | C 1.17x | both roundtrip, len 111,446 B |
| FQZ4 CM smix dec | 110.42 ms / 110.80 ms → 9 / 9 MB/s | 108.25 ms / 109.18 ms → 9 / 9 MB/s | equal | both roundtrip |
| FQZ4 CM qmix enc | 197.56 ms / 201.60 ms → 5 / 4 MB/s | 144.45 ms / 146.32 ms → 6 / 6 MB/s | C 1.37x | both roundtrip, len 299,472 B |
| FQZ4 CM qmix dec | 201.50 ms / 201.72 ms → 4 / 4 MB/s | 184.17 ms / 195.03 ms → 5 / 5 MB/s | C 1.09x | both roundtrip |
| zstd enc (8 MiB FASTQ text) | 22.60 ms / 22.87 ms → 371 / 366 MB/s | L3 23.54 ms / 23.60 ms → 356 / 355 MB/s; L19 1,798.61 ms / 1,820.65 ms → 4 / 4 MB/s | Blood +4.1% vs L3 | all true |
| zstd dec | 4.70 ms / 4.71 ms → 1,783 / 1,780 MB/s | L3 6.32 ms / 7.04 ms → 1,326 / 1,191 MB/s; L19 6.07 ms / 6.30 ms → 1,381 / 1,332 MB/s | Blood 1.34x faster than L3 | all true |
| zstd size | 2,657,702 B | L3 2,639,820 B; L19 2,188,133 B | Blood +0.68% vs L3; L19 −17.7% vs L3 | — |

Per-kernel notes:

- **CRC32C.** `std.hash.crc32c` is slicing/table based; the 2.16x gap to C is the hardware
  PMULL path in `src/checksum_hw.c` (aarch64). Keep C for CRC32C unless a Blood SIMD PMULL
  kernel is written.
- **XXH64.** Pure-Blood unrolled-by-2 and C are equal within noise (27,154 vs 27,167 MB/s
  best, 27,021 vs 26,611 med); `std.hash.xxh64` is 27,167 / 26,847 MB/s.
- **Range coder.** C is 2.55x faster encoding and 1.10x faster decoding. The Blood version
  uses bounds-checked slice indexing in the hot loop; `blood profile --static` reports
  LoopTrap findings in the CM/range kernels (see §6), so bounds traps and spills are the
  likely cost. Keep C for BAMZ's range coder unless the Blood loop is restructured.
- **rANS.** Blood encoding is within 8% of C and decoding is equal (Blood 1.02x best).
  `src/bam/rans.blood` is already pure Blood; no reason to move it to C.
- **SCM3 predictor.** Blood is within 9% best (medians 640 vs 588 ms); outputs are
  bit-identical (same sample count, hash, and counts). Analysis kernels can be pure Blood;
  the production SCM3 path is already Blood.
- **FQZ4 CM.** Compressed lengths are identical (smix 111,446 B; qmix 299,472 B) and both
  implementations roundtrip. The FNV hashes of the full streams still differ (smix Blood
  `18262017419370149825` vs C `12209277835316154551`; qmix Blood `10865988639278160072` vs C
  `4668475854801516927`), as in v0.0.25; the divergence is an unresolved rare coder/model
  edge case and does not affect the speed conclusion. C is faster on encode for both; decode
  is equal (smix) or C 1.09x (qmix).
- **zstd.** Blood `std.compress.zstd` is L3-class in ratio (+0.68% vs libzstd L3), encodes
  +4.1% faster than libzstd L3 in this run, and decodes 1.34x faster. libzstd L19 remains
  17.7% smaller at ~4 MB/s encode, which is why BAMZ (`ZSTD_LEVEL 19`) should stay on C
  libzstd.

#### v0.0.25 historical three-run measurements (kept for provenance)

These are the Wave 1 v0.0.25 results (best and median-of-medians across
`experiments/blood-kernels/results/kernels_run{1,2,3}.log`, shared host under load) and are
retained unchanged:

| Kernel (input) | Blood best / med | C best / med | Ratio (best) | Verify |
|---|---|---|---|---|
| CRC32C (16 MiB) | 2.91 ms / 5.13 ms → 5,766 / 3,271 MB/s | 1.29 ms / 1.38 ms → 13,017 / 12,157 MB/s | C 2.26x | equal, `4152848138` |
| XXH64 std (16 MiB) | 0.82 ms / 1.01 ms → 20,460 / 16,611 MB/s | — | — | equal |
| XXH64 Blood u2 (16 MiB) | 0.79 ms / 0.97 ms → 21,238 / 17,297 MB/s | 0.76 ms / 0.97 ms → 22,075 / 17,297 MB/s | C 1.04x (noise) | equal, `6286766540796929594` |
| XXH64 C u4 (16 MiB) | — | 0.78 ms / 0.94 ms → 21,509 / 17,848 MB/s | — | equal |
| Range coder enc | 110.89 ms / 145.34 ms → 18.9 / 14.4 MB/s | 39.89 ms / 54.49 ms → 52.6 / 38.5 MB/s | C 2.78x | ok, clen 1,836,624 |
| Range coder dec | 155.47 ms / 184.17 ms → 13.5 / 11.4 MB/s | 142.09 ms / 170.26 ms → 14.8 / 12.3 MB/s | C 1.09x | ok |
| rANS enc | 11.68 ms / 14.75 ms → 179.6 / 142.2 MB/s | 10.58 ms / 12.06 ms → 198.2 / 173.9 MB/s | C 1.10x | both true |
| rANS dec | 21.54 ms / 25.74 ms → 97.4 / 81.5 MB/s | 21.85 ms / 27.53 ms → 96.0 / 76.2 MB/s | equal | both true |
| SCM3 predictor pass | 1,031.16 ms / 1,506.50 ms → 134.0 / 91.7 MB/s | 888.11 ms / 1,271.13 ms → 155.6 / 108.7 MB/s | C 1.16x | identical, hash `4383360887764` |
| FQZ4 CM smix enc | 193.52 ms / 294.57 ms → 5.2 / 3.4 MB/s | 169.27 ms / 234.75 ms → 5.9 / 4.3 MB/s | C 1.14x | both roundtrip, len 111,446 B |
| FQZ4 CM smix dec | 195.61 ms / 256.57 ms → 5.1 / 3.9 MB/s | 196.35 ms / 331.37 ms → 5.1 / 3.0 MB/s | equal | both roundtrip |
| FQZ4 CM qmix enc | 339.41 ms / 527.40 ms → 2.9 / 1.9 MB/s | 237.64 ms / 309.89 ms → 4.2 / 3.2 MB/s | C 1.43x | both roundtrip, len 299,472 B |
| FQZ4 CM qmix dec | 406.74 ms / 499.33 ms → 2.5 / 2.0 MB/s | 300.13 ms / 504.53 ms → 3.3 / 2.0 MB/s | C 1.36x | both roundtrip |
| zstd enc (8 MiB FASTQ text) | 33.87 ms / 49.02 ms → 247.7 / 171.1 MB/s | L3 40.26 ms / 71.29 ms → 208.4 / 117.7 MB/s; L19 4,855.52 ms / 5,472.36 ms → 1.73 / 1.53 MB/s | Blood ≈ L3 | all true |
| zstd dec | 6.52 ms / 10.49 ms → 1,286.6 / 799.7 MB/s | L3 10.08 ms / 15.93 ms → 832.2 / 526.6 MB/s; L19 12.19 ms / 29.33 ms → 688.2 / 286.0 MB/s | Blood 1.55x faster than L3 | all true |
| zstd size | 2,657,702 B | L3 2,639,820 B; L19 2,188,133 B | Blood +0.68% vs L3; L19 −17.7% vs L3 | — |

### 5. Build times, flags, binary sizes, LTO/PGO, cross-compile

#### v0.0.26 (2026-12-29, main `d3f4a6f` + upgrade)

| Build | Wall | Size | Notes |
|---|---|---|---|
| root `blood build -o build/ontzip` (warm, canonical path) | 4.24 s real / 4.31 s user / 0.48 s sys (one run; 6.32 s earlier) | **11,482,227 B** | sha256 `30f2587bb5883818…`; matches `build/ontzip` |
| root `BLOOD_OBJ_CACHE=0 BLOOD_NO_VERDICT_CACHE=1 blood --db /tmp/bk/coldstore build -o /tmp/bk/ontzip26cold` | 16.20 s real / 71.88 s user / 3.83 s sys | 11,482,233 B | cold first build; output path differs, so size/hash are not the canonical ones (`ecbf91eb…`) |
| root `make linux` (`tools/build_linux.sh`) | 54.34 s real / 97.59 s user / 13.37 s sys | **11,528,344 B** | sha256 `a0bd169e42d8c747…`; static x86-64 ELF stripped; 176 LLVM IR shards, 43 native C sources, vendored zstd 1.5.7 |
| `blood-caps` build | 1.52 s real / 5.45 s user | 884,279 B | `/tmp/bk/blood_caps`, sha256 `47c21857…` |
| `blood-kernels` build | — | 518,826 B | `/tmp/bk/blood_kernels`; default build of the experiment package |

- The output path is embedded in the binary: builds of the same source to `build/ontzip`,
  `/tmp/bk/ontzip26`, `/tmp/bk/ontzip26b`, and `/tmp/bk/ontzip26cold` produce different sizes
  and hashes (11,482,227 B `30f2587b…`; 11,482,229 B `75bde133…`; `f82e9dfd…`;
  11,482,233 B `ecbf91eb…`). Always record hashes for the canonical `build/ontzip` and
  `build/ontzip-linux` paths; `make linux` is deterministic at `build/ontzip-linux`.
- `--dev`, `--opt 3`, `--lto thin|full`, `--pgo generate|use`, `--emit ir`, `--target`, and
  `make linux` flags remain available on 0.0.26; LTO/PGO size/time measurements were not
  re-run for this upgrade (the v0.0.25 table below is retained as history).

#### v0.0.25 historical tooling measurements (Wave 1, 2026-12-27; kept for provenance)

Log: `experiments/blood-tooling/results/tooling_measurements.log`. Outputs were written to `/tmp`
so the root `build/` artifacts were not overwritten. Quiet-machine numbers were measured first;
the saved re-capture ran under load average 52–64 from concurrent crew threads, so both are
shown where they differ.

| Build | Wall | Size | Notes |
|---|---|---|---|
| root default (warm) | 0.48 s quiet / 1.19 s loaded | 3,271,315 B | matches v0.0.25 `build/ontzip` 3,271,315 B |
| root default (cold: `BLOOD_OBJ_CACHE=0 BLOOD_NO_VERDICT_CACHE=1`) | 4.62 s real / 20.61 s user first cold build; 0.87 s repeat on warm store | 3,271,315 B | first build after cache clear |
| root `--dev` | 1.30 s quiet / 1.20 s loaded | 11,339,554 B | debug info, larger binary |
| root `--opt 3` | 0.41 s quiet / 1.34 s loaded | 3,271,315 B | default release is already -O3 |
| root `--lto thin` | 9.05 s first run / 1.66 s warm | 3,230,051 B (−1.3%) | selftest 10/10; trap strings=3; `__blood_loc`/`__blood_blame` sections present; source-loc strings 4,729 vs 4,842 default |
| root `--lto full` | 21.20 s quiet / 48.48 s loaded | 3,130,595 B (−4.3%) | |
| root `--pgo generate=/tmp/bk/pgo` | 11.48 s quiet / 16.77 s loaded | 5,203,221 B (instrumented) | selftest produced `default_*.profraw` 712,488 B; `llvm-profdata merge` → `merged.profdata` 743,632 B |
| root `--pgo use=/tmp/bk/pgo/merged.profdata` | 9.45 s quiet / 13.81 s loaded | 2,807,525 B (−14.2%) | PGO gives the largest size win |
| `blood-kernels` default | 0.27 s | 518,784 B | |
| `blood-kernels` `--dev` | 1.14 s | 6,877,824 B | |
| `blood-kernels` `--opt 3` | 0.18 s | 518,784 B | |
| `blood-kernels` `--lto thin` | 2.09 s | 483,872 B (−6.7%) | |
| `blood-kernels` `--lto full` | 3.78 s | 434,240 B (−16.3%) | |
| Linux cross-compile (`ONTZIP_LINUX_OUT=/tmp/bk/ontzip-linux tools/build_linux.sh`) | 16.01 s real / 40.62 s user quiet; 21.94 s real / 42.19 s user loaded | 3,638,608 B | static x86-64 ELF; warning: `native/p0000/src/checksum_hw.c:95:23: warning: unsupported 'crypto' in the 'target' attribute string; 'target' attribute ignored` |

- `blood build --emit ir` on `blood-kernels`: 43 shards, ~18 MB of `.ll`, plus `MANIFEST.txt`,
  `bootstrap.sh`, and `native/`.
- ThinLTO preserves trap/source-location metadata in the root binary (trap strings=3,
  `__blood_loc`/`__blood_blame` present), so diagnostics survive LTO.
- PGO requires a merged `.profdata` file: `--pgo use=DIR` fails with `store_error: Is a directory`.

### 6. Tooling

#### v0.0.26 (2026-12-29)

- **`blood bench`** on `experiments/blood-kernels` (`blood bench --save /tmp/bk/bench026.json`,
  from the experiment directory): `bench_crc32c_std` 159,710 ns/iter median (p95 161,810,
  RSS 2.9 MiB, 3,551,402 instr/iter, 678,850 cyc/iter); `bench_xxh64_blood_u2` 39,400 ns
  median (p95 39,736, 524,386 instr, 170,572 cyc); `bench_xxh64_std` 40,115 ns median
  (p95 44,783, 589,914 instr, 170,682 cyc). `bench --save`/`--compare` and `--pass
  drop-batches` are available; `--compare` exits 1 on 0 hits.
- **`blood profile`** on `blood-kernels` (runtime modes take `--bin /tmp/bk/blood_kernels -- crc`;
  static modes take the entry name `blood_kernels.main` and cannot be combined with `--bin`):
  - PMU run (`--bin /tmp/bk/blood_kernels -- crc`): wall 49.52 ms, rss 18.0 MiB, text
    355.3 KiB, stripped 504.1 KiB, load 2.48/12, insns 756.03M, cycles 211.29M, ipc 3.58,
    allocs 15, buf-copies 0, regime `COMPUTE_BOUND`, FINDINGS 0.
  - Static census (`blood_kernels.main --static`): 43 objects, 885 functions, top fns vs
    L1I: `cm_bench` 20.9 KiB (16.3% of L1I, 5,344 insns, traps=56), `main` 11.4 KiB
    (8.9%, 2,928 insns, traps=18), `range_bench` 7.3 KiB (5.7%, 1,856 insns, traps=8),
    then `std.compress.zstd` functions. FINDINGS 15 total; first two LoopTrap entries:
    `cm_bench` count=23, `std.merge_idx_bidir` count=19.
  - `--prove` (`blood_kernels.main --prove`): 1 proved (`BufGet src/main.blood:731:36`),
    0 checked (0.0% loop-proved).
  - `--alloc` (`--bin /tmp/bk/blood_kernels --alloc -- crc`): 15 allocs, 16.0 MiB total
    (1,118,554.7 B/alloc), buf-copies 0, runtime-sites=6, static-relocs=0; sites: 16.0 MiB 1x
    `crc_bench` (`src/main.blood:44`), 448 B 6x `report` (`src/main.blood:38`), 272 B 3x
    `<std.rt>`, 144 B 2x `med_n` (`src/main.blood:29`), 128 B 2x `std.push_u64_large`
    (`std/text/fmt.blood:145`), 104 B 1x `std.os.args` (`std/os.blood:517`).
  - `--fn crc_bench --asm` remains available (not re-captured here; v0.0.25 disassembly is in
    `experiments/blood-tooling/results/tooling_measurements.log`).
- **`blood lint` / `blood check` / `blood test` / `blood rewrite` / `blood update`** all work as
  documented; `blood lint` on `blood-caps` reports 0 findings; `blood test` on `blood-caps`
  runs 13/13; root `blood test --timeout 120` runs 272/272.
- `blood profile --static` reports LoopTrap findings inside std code too (e.g.
  `std.compress.zstd`, `std.sort`), so findings in std are not actionable for ONTZ code.

#### v0.0.25 historical tooling measurements (kept for provenance)

- `blood bench` (saved log `experiments/blood-tooling/results/blood_bench.log`): on
  `blood-kernels`, `bench_crc32c_std` 192,561 ns/iter median, 3,552,312 instr/iter, 749,845
  cyc/iter (≈3.4 instr/byte); `bench_xxh64_blood_u2` 49,050 ns/iter, 526,857 instr/iter,
  190,119 cyc/iter (≈0.5 instr/byte); `bench_xxh64_std` 47,218 ns/iter, 593,843 instr/iter,
  210,484 cyc/iter.
- `blood profile` on `blood-kernels` (v0.0.25): PMU run wall 64.76 ms, insns 758.32M, cycles
  215.35M, ipc 3.52, allocs 15, buf-copies 0, regime `COMPUTE_BOUND`, rss 18.0 MiB, text
  355.0 KiB; static census 43/43 objects, 906 functions, 370.4 KiB text, 100,059 insns,
  5,307 calls, 13,049 branches, trap-calls 832/5307 = 15.7%; LoopTrap findings 15 total
  (`cm_bench` 56 traps, `std.merge_idx` 28, plus std functions); `--prove` 1 proved
  (`BufGet src/main.blood:731:36`), 0 checked; `--alloc` 15 allocs, 16.0 MiB total
  (1,118,554.7 B/alloc), buf-copies 0, runtime-sites=6, static-relocs=0; `--fn crc_bench
  --asm` source-annotated aarch64 disassembly of `crc_bench` (2,240 B).

### 7. Compiler and tooling limitations / traps hit

1. `blood map` / `blood show` outside a project fails with
   `error: cache directory "$HOME/.cache/blood/objs" is inside checkout "~"`.
   Run inside the project directory.
2. `let mut` is rejected (`old_syntax`); use `mut x`.
3. `Vec.items.slice_mut(start, end)` takes an exclusive end, not `(start, len)`; using length caused
   bounds traps.
4. `??` works on `Result` with a simple error (tested with `std.NotFound`) but fails on generic
   error types (`try_unwrap_mutex`/`try_unwrap_atomic` → `type_mismatch: ?? needs an Option-shaped
   enum`). Generic error types also cannot be caught in `try`/`catch`; use `match`.
5. `try { expr } catch` requires `?` on the failing call inside `try`.
6. `Task` is not in the prelude; use `std.tasks.Task.join_ok`.
7. `Sink`/`Channel` linear capture: a sink must be created inside the `fork` (`let sink = ch.sink()`
   inside the fork works); moving an outer sink into a fork fails with `worker_violation`.
8. `par_for_chunks_mut` requires `mut slots` at the call site.
9. `all`/`race`/`fork` arms need typed literals (`2u64`, not `2`).
10. `@derive(abi.C)` requires `blood pkg add abi` before it compiles.
11. `blood build --pgo use=DIR` fails (`store_error: Is a directory`); pass the merged `.profdata`
    file.
12. A fresh `BLOOD_CACHE_DIR` fails with `official dependency verify is not cached; run blood pkg
    fetch`; run `blood pkg fetch` (or `blood pkg update`) first.
13. String interpolation `$ch0` is parsed as an identifier; use `${ch[0]}` for indexed expressions.
14. `blood bench` `bench_*` functions cannot declare `needs`/`fails`, so C FFI comparisons need a
    custom harness (as in `blood-kernels`).
15. Negative `i32` converted with `.to_u64()` sign-extends to a huge `u64` and traps on `+=`; use
    `i64` accumulation for signed sums.
16. C `target("crypto")` in `src/checksum_hw.c:95` warns on x86-64 Linux cross-compile
    (`unsupported 'crypto' in the 'target' attribute string; 'target' attribute ignored`); the
    PMULL path is aarch64-only, so the warning is a portability note for the C shim.
17. `blood build --lto thin` works on macOS (no issue observed).
18. `blood profile --bin` cannot be combined with `--static`/`--asm`/`--prove`/`--profdata`
    (`profile: --bin runs a prebuilt binary and cannot be combined with ...`); static modes need
    an entry name (`blood_kernels.main`, not `main` — `no definition named main`), and `--prove`
    rejects program arguments after `--` (`--prove checks BIR only and cannot take program
    arguments after --`).
19. **v0.0.26:** the `verify` lock pin must match the active toolchain tag. On 0.0.26 with the
    old v0.0.25 pin, `blood check` fails immediately with `error: package.lock: \`verify\`
    exceeds its package.blood edge: the ref pin (expected refs/tags/v0.0.26 for toolchain
    0.0.26; run blood pkg update)`; `blood pkg update` updates the lock and restores check.
20. **v0.0.26:** `blood rewrite --apply` refuses a dirty tree (`rewrite: working tree has
    uncommitted changes; commit them or pass --allow-dirty`); `--allow-dirty` works and changed
    0 files here.
21. **v0.0.26:** the output path is embedded in the built binary, so `blood build -o <path>`
    produces different sizes/hashes for different paths; record hashes for canonical
    `build/ontzip` and `build/ontzip-linux`.
22. **v0.0.26:** `blood rewrite` emits a non-edited note for `std.Tape` non-prop trials
    (`tests/verify_container_tests.blood:1687`); return early after `reject()`/`assume(false)`
    if such calls are ever added (none in the repo today).

### 8. Recommendations

**Where Blood can replace C**

- **XXH64**: pure-Blood unrolled-by-2 equals C (27,154 vs 27,167 MB/s best; medians within
  1.5%). Keep `std.hash.xxh64` or use the unrolled Blood version; no C needed.
- **rANS**: Blood encode within 8% of C, decode equal/slightly faster; `src/bam/rans.blood`
  stays pure Blood.
- **SCM3 predictor**: Blood within 9% of C and bit-identical; analysis kernels can be pure
  Blood.
- **zstd L3-class metadata**: `std.compress.zstd` matches libzstd L3 speed (+4.1% encode,
  1.34x decode), costs +0.68% size. It can replace `src/ffi/zstd_ffi.c` for L3-class uses
  (verify streaming and level control in the caller first).
- **CRC32C**: keep C PMULL (`src/checksum_hw.c`) — 2.16x faster. A Blood SIMD PMULL kernel was
  not attempted; `std.hash.crc32c` is slicing-based.

**Where C stays better**

- **CRC32C PMULL** (`src/checksum_hw.c`): 2.16x faster than `std.hash.crc32c`.
- **libzstd level 19** (`src/ffi/zstd_ffi.c`, used by BAMZ `ZSTD_LEVEL 19`): 17.7% smaller
  than Blood std zstd at ~4 MB/s encode; Blood std zstd has no L19-class level.
- **BAMZ range coder** (`src/ffi/bamz2.c`): C is 2.55x faster encoding and 1.10x faster
  decoding than the Blood range coder in these tests; keep C unless the Blood loop is
  restructured to avoid bounds traps.
- **FQZ4 CM qmix**: C is 1.37x faster encoding and 1.09x decoding; smix C is 1.17x faster
  encoding and equal decoding. Keep C for now.
- **`src/ffi/pod5_reader.c`** (Arrow IPC + VBZ) and **`src/ffi/bamz2.c`** (+ `bamz2_model.h`):
  large, working C code with no measured Blood advantage; leave as C.

**v0.0.26 adoption notes**

- Use `std.bytes.Bytes` / `Vec<u8>` (`Bytes.with_vec` if needed) — `std.bytes.Writer` is gone.
- In struct/variant patterns write `{ CONST: CONST }` to match a const/unit variant; `{ CONST }`
  now binds a local.
- Replace `MmapAdvice`/`FileAdvice` with `AccessAdvice`, `gzip.Bits` with `deflate.Bits`,
  `Compression.None` with `Compression.Identity`, and `RawWalk.next()` with `next_raw()` if
  those APIs are ever adopted.

### 9. Migration notes (v0.0.25 → v0.0.26)

- Run `export BLOOD_TOOLCHAIN=local; blood pkg update; blood rewrite --to 0.0.26 --from 0.0.25;
  blood rewrite --to 0.0.26 --from 0.0.25 --apply` (release procedure). In ONTZ:
  - `blood pkg update` updated `package.lock`: `verify` ref `refs/tags/v0.0.25` →
    `refs/tags/v0.0.26`, commit `427981f4d5a53da52eaa1f70b75170bd23c2de46` →
    `5e39bf1df33b6f948a10ad29dc8060682bf0233d`, hash
    `blake3:aba798d9b2015ce8b0b00bd7c4b261c4eb4dce4e5ebe5681493b44d6226e4b0a` →
    `blake3:d25cf4bb535f147a3b9029e4cf117ea87a2aa94edfaf9d0b1d82c877823243f1`.
  - `blood rewrite --to 0.0.26 --from 0.0.25` reported **0 files would change, 1 note**;
    `--apply --allow-dirty` reported **0 files changed, 1 note**. No `deps`/`caps`/enum
    variant edits were needed (ONTZ uses no removed/changed std APIs or enums).
  - Gates: `blood check` ok; `blood lint` 0 findings; `blood test --timeout 120` 272/272;
    `blood build -o build/ontzip` ok; `./build/ontzip selftest` 34/34; `make linux` ok;
    legacy conformance 49/49.
  - Binary sizes/hashes: v0.0.25 11,581,427 B `7cd19a29…` / 11,639,248 B `d6219ce9…` →
    v0.0.26 11,482,227 B `30f2587b…` / 11,528,344 B `a0bd169e…` (-99,200 B / -110,904 B).
  - Output compatibility: 19/19 A/B fixture encodes byte-identical between v0.0.25 and
    v0.0.26 builds of the same tree; decoded SHA-256 values match the manifest.
- Historical v0.0.23 → v0.0.25 migration (from the Wave 1 deep dive): verify pin
  `f3fc22cb → 427981f4` (commit `86ae430`); `blood rewrite --to 0.0.24 --from 0.0.23`
  reported 0 files would change; v0.0.24 regressions (#8147, #8148, #8143, #8352, #8367,
  #8331) were fixed in v0.0.25.
- Build flags available: `--dev`, `--release`, `--opt 0..3|s|z`, `--lto off|thin|full`,
  `--pgo off|generate[=DIR]|use=PATH`, `--emit exe|dylib|cdylib|staticlib|ir`,
  `--emit-header PATH`, `--target TRIPLE`, `--symbols`, `--asan/--tsan/--ubsan`.
- `--lto thin` was the best size/time tradeoff on v0.0.25 (9 s, −1.3%); `--pgo use` gave
  −14.2% size but needs a profile run; `--lto full` was 21 s for −4.3% (re-measure on the
  current 11.48 MB root if size matters).

### 10. Reproducing

```sh
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
cd <repo>

# Root gates (hardlink the gitignored corpora files if corpora/ is absent)
blood pkg update
blood check && blood lint
blood test --timeout 120
blood build -o build/ontzip && ./build/ontzip selftest
make linux
python3 tools/legacy_conformance.py --bin build/ontzip

# A/B output check: build the same tree with the v0.0.25 toolchain in a scratch copy
# (set package.lock verify pin to v0.0.25) and compare enc outputs on tests/fixtures/legacy/raw/*.

# Capability tests and microbenchmarks
(cd experiments/blood-caps && blood test && blood lint && blood build -o /tmp/bk/blood_caps)
/tmp/bk/blood_caps all

# Kernel benchmarks (Blood vs C FFI)
(cd experiments/blood-kernels && blood build -o /tmp/bk/blood_kernels)
/tmp/bk/blood_kernels all

# Tooling
(cd experiments/blood-kernels && blood bench --save /tmp/bk/bench026.json)
(cd experiments/blood-kernels && blood profile --bin /tmp/bk/blood_kernels -- crc)
(cd experiments/blood-kernels && blood profile blood_kernels.main --static)
(cd experiments/blood-kernels && blood profile blood_kernels.main --prove)
(cd experiments/blood-kernels && blood profile --bin /tmp/bk/blood_kernels --alloc -- crc)
```

### 11. Files left

- `experiments/blood-kernels/` — `package.blood`, `src/{main,bench,xxh_blood,rans_blood,scm_blood,cm_blood}.blood`,
  `src/{c_kernels.c,checksum_hw.c}`, `results/kernels_run{1,2,3}.log` (v0.0.25 logs).
- `experiments/blood-caps/` — `package.blood`, `src/{main,tests}.blood`, `src/c_probe.c`,
  `results/{caps_run1.log,blood_test.log}` (v0.0.25 logs).
- `experiments/blood-tooling/results/` — `tooling_measurements.log`, `blood_bench.log`
  (v0.0.25 logs).
- `docs/BLOOD.md` — this document (updated for v0.0.26; v0.0.25 measurements retained and
  labelled).

## Wave 10A — libontzip C ABI (`@export`) findings (2026-12-31)

Context: building `libontzip` (ABI v1, `include/libontzip.h`, `lib/capi.blood`,
`lib/libontzip_shim.c`) on Blood v0.0.28, on the Wave 10B v1.0.1 candidate
(`12df349`). Measured in a scratch worktree on macOS arm64 (Apple M4 Pro, Blood v0.0.28).

### What `@export` allowed

- **Exports can use host services via explicit layers.** An `@export` is a
  needs-free root; `needs { std.sys.Fs }` on an export is refused, and
  `provide { std.sys.Host }` is refused ("`std.sys.Host` is the whole machine,
  and only a program root grants it: provide it in the body of `main` or a
  `test`"). `provide { std.sys.SystemFs }` (and `SystemStdio`, `SystemEnv`,
  `std.tasks.PoolTasks`, and the package's `extern service`s) works in an
  export, so wrappers can call the same in-process `ontzip.platform.api.*`
  functions as the CLI. `std.mem.Arena` can be provided inside helpers for
  `CStr.from_str`.
- **C ABI types.** `std.ffi.CStr` and `Option<std.ffi.CStr>` cross as
  `const char *` (NULL allowed for `Option`); `[u8]` / `mut [u8]` cross as
  `(ptr, size_t)`; `mut` scalar out-params work for ints/bools/enums but
  `mut out_len: std.ffi.CSize` is refused ("C may only read this type"); a
  `@repr(C)` struct with `i32`, `MutPtr<u8>`, `CSize` fields returns by value
  (24 bytes, static-asserted by the generated header) and works as the
  `ontzip_buf` result. `Option<MutPtr<u8>>` gives a nullable pointer for
  `ontzip_free(NULL)`. Returning `std.ffi.CStr` from an export and from an
  `extern service` (for `ontzip_last_error`) works.
- **Symbols must be declared.** The package's `ffi.symbols` must list the
  `@export` names as well as C shim symbols ("ffi.symbols does not admit C
  symbol …" otherwise). The C shim (`ontzip_shim_copy/free/set_error/
  get_error/clear_error`) is linked from `Ffi.common.c_sources`.
- **Builds.** `blood build --emit cdylib --rt-prefix ontzip --emit-header …
  -o build/libontzip.dylib` and `--emit staticlib` both work. `--rt-prefix
  ontzip` renames the five runtime helpers to `ontzip_thread_enter/leave`,
  `ontzip_last_trap_code/msg`, `ontzip_cdylib_last_trap`; the default prefix
  is `blood_`.
- **Runtime.** Foreign pthreads called libontzip both with and without
  `ontzip_thread_enter()`/`leave()` in the smoke test; the header documents
  the enter/leave pattern as recommended. `last_error` is a `_Thread_local`
  buffer in the shim, so concurrent threads see independent errors (tested in
  C and Python). Traps (e.g. NULL with `in_len > 0`) return a zero sentinel
  and set `ontzip_last_trap_code()`; required path pointers are `Option<CStr>`
  so NULL is rejected as `ONTZIP_USAGE` instead of trapping.

### Compiler/build limitations hit

- **`--emit staticlib` refuses package `libs`/`ld_flags`.** With the root
  manifest (`libs: ["zstd","z","bz2","lzma","m","pthread"]`, `ld_flags:
  ["-L/opt/homebrew/lib"]`) the build fails: "static archive cannot embed a
  package's -l/-L/-framework/ld flags; the app linking … must link them". The
  staging script drops those two fields for the staticlib build; callers link
  `-L/opt/homebrew/lib -lzstd -lz -lbz2 -llzma -lm -lpthread` (macOS).
- **Cross-target staticlib needs a musl sysroot.** `blood build --emit
  staticlib --target x86_64-unknown-linux-musl` on macOS fails with "missing
  musl C headers for x86_64-unknown-linux-musl: install musl-dev … or set
  BLOOD_MUSL_SYSROOT". Linux library builds are therefore native-host only
  here (documented in `docs/C_LIBRARY.md`); `make linux` still uses the IR +
  `zig cc` pipeline for the CLI.
- **Every `.blood` file under `src/` changes the CLI binary.** Adding the C
  ABI directly under `src/` (even without the shim) changed `build/ontzip`
  from 11,466,707 B `79bc926c…` to 11,466,627 B `246988ee…` (the C ABI
  symbols were not present in the binary; the extra module changed the
  compiled layout). Adding an unreferenced stub `src/zz_unused.blood` also
  changed the hash (11,466,719 B `8960e395…`). Keeping the C ABI in `lib/`
  with root `package.blood` `unloaded: ["experiments/**", "lib/**"]` and
  staging via `tools/build_lib.sh` keeps the CLI byte-identical (verified:
  `build/ontzip` stays `999bfd1d…` and `make linux` stays `cc915742…` on the
  final Wave 11+12 H2i tree; the v1.0.1 candidate was `bf2b6537…` /
  `2cfa8746…`; intermediate Wave 10B builds were `f8f79678…` / `7bc7bd37…`). The root `unloaded` glob is required: without `lib/**`,
  `blood check`/`blood build` scan `lib/capi.blood` and reject the missing
  `ffi.symbols` entries.
