# ONTZ codec conformance + leaderboard

Current build (Wave 14B BAMZ v6 6 MiB default + SME batch worker policy on `main` `3e25cad`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,699,123 B** sha256 `846289b7…`, `build/ontzip-linux` **12,054,816 B** static x86-64 ELF sha256 `3b53e1e7…`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **317/317**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `846289b7…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`), `make linux` ok.

> **Wave 14B (BAMZ v6 6 MiB default).** On the Wave 14B build (`846289b7…`) the default BAMZ v6 block size is 6 MiB (`--codec bam2`, no `--block-size`); `--profile max`/`archive` and explicit `--block-size 32M` keep 32 MiB. The H2i conformance snapshot below (`results.json`, `leaderboard.md`, `999bfd1d…`) measured the old effective 32 MiB default for the six `integrated-cli-bam2-*` entries (tumor 91,470,017 B, normal 41,563,780 B, demo 30,126,526 B; no-ref 99,533,344 / 45,720,809 / 32,298,310 B). Wave 14B default sizes on the same corpora (`--ref`, 4T/12T byte-identical containers): tumor **91,593,234 B** (62 blocks, sha256 `dbe4c1b1…`), normal **41,653,647 B** (27 blocks, `ae0403d0…`), demo **30,208,111 B** (21 blocks, `944a257a…`); default `--no-ref`: tumor 100,962,058 B (`7bb185b3…`), normal 46,273,359 B (`806fcade…`), demo 32,795,805 B (`384b21c6…`); decoded SHA-256 values unchanged. `--block-size 32M` reproduces the snapshot's container bytes exactly. Wave 14A also changed SME-host `fastq-nn` container sizes; see the Wave 14A sections in `docs/RESULTS.md`/`docs/BENCHMARKS.md`. The conformance matrix was not re-run for Wave 14B.

Earlier build (Wave 11+12 H2i final verification on `main` `8e58609`, build base `6d85ab1` = Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8` / Wave 10 H2h `3ecd996`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,666,019 B** sha256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`, `build/ontzip-linux` **12,048,096 B** static x86-64 ELF sha256 `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`), `make linux` ok. Full conformance matrix fresh on `999bfd1d…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T05:44:21Z–07:36:30Z, merged 07:36:57Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped (explicit `--experiment` selection of the 70 runnable experiments; the 31 non-runnable discovery entries H2h listed as skipped are not part of this run), **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=999bfd1d…`; all 129 H2h entries present with identical decoded SHA-256 and only the 9 VCF4 size changes (3 experiments × GIAB/SUP/Tier1) plus 6 added `integrated-cli-bam2-1t`/`integrated-cli-bam2-ref-1t` entries (3 bam corpora each; +102 edge checks, +6 extra checks); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `999bfd1d…` (2027-01-01T06:10:13Z–06:26:18Z, 965 s; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 38/38 (35 previous + new `ontc_dna_cm`, `vcf4_side_streams`, `ontc_bam_range`), audit 46 probes 43 ok / 3 info / 0 defects (2 new observations: top-level `--help` omits `--no-dna-cm`/`--no-lzma`; pre-existing `corpus range` offset+length u64 overflow trap at `src/corpus/cli.blood:220`, not fixed; see `docs/REDTEAM_WAVE4.md` §13.14). Combined 16-member ONTC archive on the final tree **1,583,848,593 B** sha256 `90715720e24c6bc036662fd60197c5bf6e7963d46b719add320da00a62ef4444` (16 members, 3 refs, 174,194 chunks, 212 blocks: 153 raw, 31 zstd, 0 LZMA, 28 DNA-CM; create 1,393.82 s real / 4,313.63 user / 17.50 sys, max RSS 4,540,497,920 B; delta vs Wave 12A archive 1,585,502,696 B `19d4e285…` = −1,654,103 B; vs Wave 11B baseline 1,588,552,216 B `41e44ef4…` = −4,703,623 B). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **2,362.71 s real / 5,452.64 s user / 14.91 s sys, max RSS 2,366,062,592 B** (06:07:41Z→06:47:04Z, load 15.62→26.92). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 41.08 s real / 132.69 user / 0.75 sys / 1,463,517,184 B RSS at `--threads 12` (load 21.79→22.59) and 113.41 s / 113.08 / 0.25 / 394,100,736 B at `--threads 1` (load 22.59→11.15); `chr20.fna` (65,518,244 B) 11.31 s / 35.36 / 0.48 / 1,466,499,072 B at 12T (load 11.15→11.70) and 29.57 s / 29.43 / 0.09 / 393,428,992 B at 1T (load 11.70→10.78); SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12 cases, load 10-24): all 12 byte-exact vs the original source file slice (4×64 KiB main ranges + 0+100 + 50,000,000+131072 + tail clamps 868 / 38,211 / 48,955 B + empty range 0 B `e3b0c442…` + 0+100); 0.17-1.43 s each, max RSS 57.5-346.8 MB. Full extracts streamed to SHA-256 for all 4 routed members match the source (`giab_hg001_happy.vcf.gz` 11.22 s / 359.6 MB RSS, `hg002_sup_wf_sv.vcf.gz` 4.53 s / 816.9 MB, `hg002_sv_tier1_v0.6.vcf.gz` 5.16 s / 305.9 MB, `chrom_acc_pba15156_pileup_A0.bed.gz` 8.96 s / 355.6 MB at `--threads 12`, load 6.75→7.58); full extracts of the 3 BAM members streamed to SHA-256 = source (`demo.bam` 271.30 s / 430.96 user / 1,257,865,216 B RSS, `demo_normal.bam` 233.47 s / 418.88 / 714,129,408 B, `demo_tumor.bam` 329.74 s / 623.29 / 918,110,208 B at `--threads 12`, load 7.58→2.39). BAM partial ranges (Wave 11B path) on the final archive: demo b3 211.76 s / 478.56 user / 770,293,760 B RSS (load 11.27→16.34); normal b0 227.71 s / 760.42 user / 476,299,264 B (load 16.34→15.54); tumor b3 412.72 s / 1,193.81 user / 690,667,520 B (load 15.54→43.91); demo boundary (blocks 0+1) 506.88 s / 752.93 user / 832,028,672 B (load 43.91→37.96); normal boundary 380.99 s / 686.42 user / 775,536,640 B (load 24.87→27.94); tumor boundary 395.94 s / 648.05 user / 1,145,143,296 B (load 27.94→11.09); demo empty 103.44 s / 103.14 user / 679,133,184 B (load 11.09→6.75); demo clamp 102.81 s / 102.56 user / 746,274,816 B (load 6.75→6.75). All 8 outputs byte-identical to the original `corpora/wave2/*.bam` slices (SHA-256 `1017f9a6…`, `941893a3…`, `f76bc4bc…`, `db391fa6…`, `ff5a79ec…`, `210a366a…`, `e3b0c442…`, `41f45e0c…`); bad requests (non-numeric offset/length, negative, missing member, 2^63 with len 0) fail cleanly rc=1-2. Note: the empty/clamp ranges take ~103 s single-thread CPU because `extract_range_ontz_bgzf` materializes the in-memory BAM reference from the ONTC ref member (`demo.fasta` 238 MB / `chr20.fna` 65 MB), which on the final tree are DNA-CM blocks (single-thread DNA-CM decode ~2.4 MB/s: 113.4 s for demo.fasta, 29.6 s for chr20.fna; LZMA in Wave 11B decoded in ~1.7 s). The range slice itself decodes only the overlapping BAM2 blocks; outputs are byte-exact. Wave 11B landing numbers were 86-330 s per range at load 4-26; H2i times are higher because of load 11-44 plus the DNA-CM ref decode. Old readers `bf2b6537…` / `86315f12…` / `4afd26f9…` / `2d1052a7…` reject the archive cleanly (`corpus: invalid: bad block table entry`). VCF4 re-measured on `999bfd1d…`: GIAB **20,599,877 B** (`de5edef1…`), Tier1 **9,795,367 B** (`acb72e39…`), SUP **19,668,485 B** (`787c06c9…`), decoded SHA-256 = source. `--no-dna-cm` chr20.fna archive 14,324,590 B `51045106…` (8 LZMA blocks, 0 DNA-CM; verify OK; extract SHA-256 = source). x86-64 Linux runtime verified on GitHub Actions run 53097702144 (head `dba7c88`, asset sha256 `cc915742…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 commands pass** (failures=0, 88.5 s; every size and SHA-256 matched the captured outputs; the `info` example now runs on `/tmp/ontz-qs/signal.ontz`; Python 46/46 tests). docs/RELEASE_NOTES_v1.0.1.md describes this H2i-verified v1.0.1 candidate (tag/release pending; the consolidated v1.0.1 history is in CHANGELOG.md).

Earlier build (Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,666,019 B** sha256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`, `build/ontzip-linux` **12,048,096 B** static x86-64 ELF sha256 `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`), `make linux` ok. Adds ONTC v2 block codec `BLOCK_DNA_CM = 3` (`src/ffi/dnacm.c`) for DNA/FASTA blocks: blocks 0–27 LZMA 53,490,329 B → DNA-CM 50,827,639 B (−2,662,690 B, −4.9779%), 1.828031 → 1.737034 bits per ACGT base; full 16-member archive measured on `7c402ac` + Wave 12A **1,585,502,696 B** sha256 `19d4e2851d13ccd34d5f6c6b608aca105e5f2a21d8f1ecbe0ac9bc1dc676f009` vs Wave 11B baseline 1,588,552,216 B `41e44ef4…` = **−3,049,520 B (−0.1920%)** (vs Wave 11C 1,588,165,398 B `ad907ab8…` = −2,662,702 B; blocks 154 raw / 30 zstd / 0 LZMA / 28 DNA-CM; create 1,190.17 s real / 4,030.19 s user / 9.59 s sys, max RSS 4,605,132,800 B; verify OK 16/16 1,171.79 s real / 3,343.34 s user / 7.21 s sys, max RSS 3,760,013,312 B; `demo.fasta` extract 35.99 s / 1,470,152,704 B RSS at `--threads 12` and 100.07 s / 393,543,680 B RSS at `--threads 1`, `chr20.fna` 8.19 s / 1,466,548,224 B RSS at 12T and 25.94 s / 393,461,760 B at 1T, SHA-256 = source; old reader `86315f12…` fails cleanly `corpus: invalid: bad block table entry`). Wave 12B VCF4 side-stream and Wave 11B range decode landed concurrently; the combined final-tree archive was not re-created. Full conformance matrix, red-team refresh, and x86-64 Linux runtime verification were not re-run for Wave 12A (Wave 10 H2h / Wave 11A results remain the reference; superseded by the H2i final verification above).

Earlier build (Wave 12B VCF4 side-stream compression on Wave 11C ONTC probe fix `7c402ac`, 2027-01-01: VCF4 side-stream LZMA1 method 2 and container-wide side table method 4 (`FLAG_GLOBAL_SIDES`); on Wave 11C, Wave 11A fixes, Wave 11D Python libontzip backend, Wave 10 H2h; Blood v0.0.28): `build/ontzip` **11,616,147 B** sha256 `4afd26f97acdc276ab5bab287e529902df15aa0b7493e98189b7e6ad4adf60a1`, `build/ontzip-linux` **11,988,832 B** static x86-64 ELF sha256 `50b2c74b4c9d3c33ad0af4c7cd65d5a0e1d054f53ff807ecb63db49c27ebafb8`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **310/310**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `4afd26f9…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `081aeca1…`, `build/libontzip.a` 14,962,032 B `3050eb4d…`), `make linux` ok. VCF4 sizes: GIAB **20,599,877 B** (`de5edef1…`), Tier1 **9,795,367 B** (`acb72e39…`), SUP **19,668,485 B** (`787c06c9…`) = −1,645,312 B on the two SV VCFs (−5.29%) and −1,957 B on GIAB; old readers reject new containers cleanly (`CodecError.Truncated`/`Invalid`, exit 1). Full conformance matrix, red-team suites, and x86-64 Linux runtime verification were not re-run for Wave 12B (Wave 11A / Wave 10 H2h results remain the reference).

Earlier build (Wave 11C ONTC probe fix on Wave 11A/11D `8e2f4d8`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,549,683 B** sha256 `13e29b8d05d9cfca88a3e973e27a02ac361ef3cb806ba14c7b5bee5bc1360ddd`, `build/ontzip-linux` **11,921,120 B** static x86-64 ELF sha256 `7a65e53dfbcc453fd6363d3e3229103c0f614fd16be561d1798352e32bfb0e94`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **307/307**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `13e29b8d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,169,756 B `8f0f8df3…`, `build/libontzip.a` 14,876,048 B `4affc7da…`), `make linux` ok. ONTC writer change: always try zstd-19, LZMA only when zstd-19 is <1% smaller than raw; 28 raw blocks now store as zstd; full 16-member archive **1,588,165,398 B** sha256 `ad907ab89da3f28dcfda144346a8e964dd2f6d968fa11eb9aa7ed5610419968a` vs baseline 1,588,552,216 B `41e44ef4…` (−386,818 B; create 1,362.63 s real / 4,084.39 s user / 10.19 s sys; `verify_new16.py` OK (30/30 zstd blocks decompressed + CRC32C match; 28 raw→zstd blocks match zstd-19 sizes; all 184 other blocks unchanged; metadata raw differs only in block table: 28 codec bytes + comp_len/data_off fields; header offsets consistent); affected members 7, 8, 9, 10, 11, 13, 14 extracted streaming to SHA-256 matching `corpus info`; old binary `86315f12…` info rc=0 and member 11 extraction SHA-256 match; `corpus info` rc=0); ONTC v2 format/codecs unchanged and old readers accept new archives. Full conformance matrix, red-team refresh, and full 16-member verify were not re-run for Wave 11C (Wave 10 H2h / Wave 11A results remain the reference).

Earlier build (Wave 10 H2h v1.0.1 candidate — final verification on `5b95cba`, 2027-01-01: Wave 10A libontzip C ABI, Wave 10B `version`/v1.0.1 bump, Wave 10C ONTC parallel block compression + streaming VCF/BED range decode + verify cache/lanes, Wave 10D BAMZ multi-block standalone decode/random access, on Wave 9 H2g `c420996`; Blood v0.0.28): `build/ontzip` 11,533,043 B sha256 `bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432`, `build/ontzip-linux` 11,903,328 B sha256 `2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` 304/304, `selftest` 34/34, legacy conformance 50/50 (16 legacy, 34 current; refreshed for `bf2b6537…`), `make lib` / `make lib-test` ok (15 exported symbols, 13 ctypes tests; `build/libontzip.dylib` 10,153,244 B `e7b0b5b7…`, `build/libontzip.a` 14,870,672 B `7218adad…`), Python 29/29, `make linux` ok; full conformance matrix fresh on `bf2b6537…` (68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, 1,909/1,909 edge-case checks, 66/66 extra checks), red-team suites fresh on `bf2b6537…` (serious_total=0; corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 35/35 (33 + `ontc_stream_range` + `bamz_random_access`), audit 41 probes 40 ok / 1 info / 0 defects), 16-member ONTC archive 1,588,552,216 B sha256 `41e44ef4…` (16 members, 3 refs, 174,357 chunks, 212 blocks; create 1975.38 s real / 4561.50 s user / 15.85 s sys, max RSS 2,222,800,896 B at load 17.07→50.77; verify 1833.32 s real / 4395.22 s user / 11.52 s sys, max RSS 2,381,955,072 B, OK 16/16; 12/12 routed VCF/BED range reads byte-identical to full extracts, 0.15–1.50 s, RSS 48–120 MB under load 45–57), x86-64 Linux runtime verified on GitHub Actions run 53068715636 (asset sha256 `2cfa8746…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). Superseded by the Wave 11+12 H2i final build above; see [RELEASE_NOTES_v1.0.1.md](../RELEASE_NOTES_v1.0.1.md) for the final v1.0.1 candidate notes.

Earlier verified build (v1.0.0 release — Wave 9 H2g on `c420996`, 2026-12-31: Wave 9A FQZ10 C SMix2 kernel + transposed 128/64 split pipeline, Wave 9B BAMZ v6 SME decode two-worker batch policy, Wave 9C competitor baselines docs, Wave 9D Python API package, Wave 9E v1.0.0 release readiness, on Wave 8 H2f `00d814e`; Blood v0.0.28):
`build/ontzip` 11,466,707 B sha256 `79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`, `build/ontzip-linux` 11,817,248 B sha256 `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **300/300**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `79bc926c…`), `make linux` ok. H2g final verification on `c420996`: full conformance matrix fresh on `79bc926c…` (2026-12-31T19:38:30Z–2026-12-31T20:58:12Z, 5 queues, merged 2026-12-31T21:01:41Z): **68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped**, every entry `build_sha256=79bc926c…` (new `sig-speed2` experiment; `sig-edge` bench rebuilt on the new tree; `integrated-cli-bam2-1t` / `integrated-cli-bam2-ref-1t` excluded as in H2e/H2f), **1,909/1,909 edge-case checks** and **66/66 extra checks** pass; all red-team suites fresh on `79bc926c…` (2026-12-31T19:40:17Z–19:54:09Z, 832.3 s): **0 serious findings** (corrupt 16 codecs / 28,616 cases: 28,566 clean_fail, 50 accepted_invalid bam2; fuzz 21 targets / 1,856 cases: 1,280 file + 576 payload; stream 22/22; cross_version 47/47 (21 legacy); platform 33/33 with `bamz6_mm6` and `ontc_cram_recipe` `oob=74` all clean fail; audit 39 probes, 38 ok / 1 info / 0 defects; details in `docs/REDTEAM_WAVE4.md` §13.11); x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` run 53027258651 (2026-12-31: asset sha256 verified, `ELF 64-bit LSB executable, x86-64, statically linked, stripped`, selftest 34/34, corpus selftest OK, legacy conformance 50/50 (16 legacy, 34 current), 9 byte-exact round-trips: signal-scm3, fastq, fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2); Python API 16/16 tests. Key sizes re-reproduced on `79bc926c…`: 16-member ONTC v2 archive **1,588,552,216 B** sha256 `41e44ef4…` (174,357 chunks, 212 blocks; BAMZ v6 members; create 2182.70 s real / 4159.46 s user / 39.27 s sys, max RSS 2,078,326,784 B); FST2 plasmid_subset 8M 116,636,621 B `d2f3fee0…`, signal_subset 56,578,012 B `d4712f0b…`, plasmid_556 516,167,464 B, chrom_acc_576 231,325,124 B; BAMZ v6 `bam2 --ref` tumor 91,470,017 B / normal 41,563,780 B / demo 30,126,526 B (decoded raw BAM `a1258890…` / `656f95f8…` / `cdb6ed56…`); FQZ10 76,417,107 B / 155,009,073 B / 270,169,721 B; VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B `8146a4c7…`.

Previous build — Wave 9B BAMZ v6 SME decode two-worker batch policy on `2266bb9` + Wave 9C + Wave 9A FQZ10 speed, 2026-12-31, base `00d814e` = v1.0.0 release + Wave 9D Python API + Wave 9E release readiness, Blood v0.0.28):
`build/ontzip` 11,466,707 B sha256 `79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`, `build/ontzip-linux` 11,817,248 B sha256 `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **300/300**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `79bc926c…`), `make linux` ok. Wave 9B is decoder-only (encoder output bytes unchanged; decoded raw BAM SHA-256 matches v5/v6): `bamz2_container_decode`'s SME batch path now uses two batch workers when a container has at most 16 blocks (each worker's batch fills up to 16 SMOPA columns per GEMM pass; four sparse workers doubled total SMOPA work), cutting 4T BAMZ v6 decode wall time on `demo_tumor.bam` from 350.61 s to **314.19 s** on the final build (**1.116x**, **1.2160 MB/s** raw BAM, decoded SHA `a1258890…`; 311.87 s / 1.2251 MB/s on the pre-rebase Wave 9B build `ea46902c…`, same `bamz2.c`), `demo_normal.bam` from 293.62 s to **212.10 s** (**1.384x**, SHA `656f95f8…`), and `demo.bam` from 241.16 s to **181.34 s** (**1.330x**, SHA `cdb6ed56…`); shared-batch row-split SME teams (team-of-4 / 2x2 / team-of-2) were byte-identical but slower on the full tumor container (421.13 / 374.83 / 365.28 s) and were not landed. Details in the Wave 9B sections of `docs/EXPERIMENTS.md`, `docs/BENCHMARKS.md`, `docs/PLATFORM.md`, and `docs/SPEC.md`.

Previous build — Wave 9A FQZ10 speed on `735bc81` + Wave 9A, 2026-12-31, base `00d814e` = v1.0.0 release + Wave 9D Python API + Wave 9E release readiness, Blood v0.0.28):
`build/ontzip` 11,466,707 B sha256 `dd5668874784ed156192cd3388d41a45a423f6f7a1584b8475b767591a283a5f`, `build/ontzip-linux` 11,817,248 B sha256 `266258c0e6ec46635fd84741af50b0ac529406d7620585af3d1e4619a85d960e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **300/300** (299 + new SMix2 C-vs-reference test), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `dd566887…`), `make linux` ok. Wave 9A FQZ10 (`--codec fastq-nn`) speed on gm24631 4T: encode **56.642 s = 4.354 MB/s**, decode **59.969 s = 4.113 MB/s** (`fqz9-speed` 3.52 -> 4.11 MB/s; host load 2.87 -> 5.88 encode / 5.88 -> 7.38 decode); containers byte-identical to baseline (gm 76,417,107 B `30bbdffc…`, zymo 155,009,073 B `547c9b03…`, 16S 270,169,721 B `e2e2e5da…`, gm200 5,033,608 B `f85b07f2…`), decoded SHA-256 matches raw (`417e1b94…`, `4fb5bda6…`, `d8ea3349…`, `e282f9d8…`); C SMix2 kernel (`src/ffi/smix2_kernel.c`) + transposed 128/64 split pipeline; full details in `docs/BENCHMARKS.md`, `docs/SPEC.md`, `docs/EXPERIMENTS.md`, `docs/PLATFORM.md` Wave 9A. Earlier verified build (superseded by Wave 9B `79bc926c…` and the H2g final verification; the v1.0.0 release build is `79bc926c…` / `4d847616…`).

Earlier verified build — Wave 8 H2f final verification on `00d814e`, 2026-12-31, build base main `caa61a3` + H2f fix `f201204` = Wave 8A2 FST2 C decode kernel + Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28):
`build/ontzip` 11,416,851 B sha256 `fd59bc10c94a525dec5eeaaa291aaa54a49bce8cc8bf351cdabd0930ead345fc`, `build/ontzip-linux` 11,782,048 B sha256 `095e280108643e3a70650e719a918e4dc78c049b384b5bcc96b9d1894457dc1e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **299/299** (298 + 1 new FST2 C-vs-reference test), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `fd59bc10…`), `make linux` ok. H2f final verification on `caa61a3` (Wave 8A2 FST2 C decode kernel + Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R): full conformance matrix fresh on `fd59bc10…` (2026-12-31T03:00:07Z–2026-12-31T04:53:35Z, 5 queues, merged 2026-12-31T04:54:11Z): **67 experiments / 128 entries / 25 corpora, 0 failures, 0 probe failures, 14 skipped**, every entry `build_sha256=fd59bc10…` (3 new FST2 integrated CLI entries `integrated-cli-signal-fst2-4t`, `integrated-cli-pod5-fst2-plasmid-4t`, `integrated-cli-pod5-fst2-chrom-4t`); all red-team suites fresh on `fd59bc10…` (2026-12-31T02:42:28Z–2026-12-31T03:06:08Z): **0 serious findings** (corrupt 16 codecs / 28,616 cases: 28,566 clean_fail, 50 accepted_invalid bam2; fuzz 21 targets / 1,856 cases: 1,280 file + 576 payload; stream 22/22; cross_version 47/47 (21 legacy); platform **33/33** with the new `bamz6_mm6` probe and `ontc_cram_recipe` `oob=74` all clean fail; audit 39 probes, 38 ok / 1 info / 0 defects; details in `docs/REDTEAM_WAVE4.md` §13.10). H2f fix (`f201204`, `src/ffi/bamz2.c`): `bamz2_container_decode` loads the BAMZ v4 decode model for v4 payloads on non-SME hosts (previously only the SME batch worker path reloaded it), fixing legacy `bamz4` fixtures on x86-64 Linux and arm64 without SME (pre-H2f builds `49109b2a…` / `97b5583b…` failed `bamz4` with `CodecError.ChecksumMismatch` in GitHub Actions run 52885828860); x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` run 52886454198 (2026-12-31: asset sha256 verified, `ELF 64-bit LSB executable, x86-64, statically linked, stripped`, selftest 34/34, corpus selftest OK, legacy conformance 50/50 (16 legacy, 34 current), 9 byte-exact round-trips: signal-scm3, fastq, fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2). Key sizes re-reproduced on `fd59bc10…`: 16-member ONTC v2 archive **1,588,552,216 B** sha256 `41e44ef4…` (174,357 chunks, 212 blocks; BAMZ v6 members; create 2828.46 s real / 4330.75 s user / 24.57 s sys, max RSS 2,013,151,232 B) — 1,495,879 B smaller than the Wave 8D archive 1,590,048,095 B `6a539e66…` (created on BAMZ v5 before Wave 8C landed: unique bytes -1,553,248 B = the three bam2 member savings 920,641 + 404,663 + 227,944; blocks_comp -1,495,786 B, metadata -93 B); Wave 7A joint archive on the ONTC v2 writer **105,824,256 B** sha256 `cfb3f536…` (3 members, 83 chunks, 16 blocks, verify OK 3/3; Wave 7A v1 archive 107,161,847 B `aded78c0…`); FST2 plasmid_subset 8M 116,636,621 B `d2f3fee0…`, signal_subset 56,578,012 B `d4712f0b…`, plasmid_556 516,167,464 B, chrom_acc_576 231,325,124 B; BAMZ v6 `bam2 --ref` tumor 91,470,017 B / normal 41,563,780 B / demo 30,126,526 B (decoded raw BAM `a1258890…` / `656f95f8…` / `cdb6ed56…`); FQZ10 76,417,107 B; VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B `8146a4c7…`.

Previous build — Wave 8A2 FST2 C decode kernel, 2026-12-31, base main `75b04c9` = Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28):
`build/ontzip` 11,416,851 B sha256 `49109b2a4155f52f1822a61768068fed51ca3e305f5639ecfbedd683d95b4900`, `build/ontzip-linux` 11,781,856 B sha256 `97b5583b64df34c6279f433919cc5941994415cd4a63c9f883ca2882ce19ae39`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **299/299** (298 + 1 new FST2 C-vs-reference test), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `49109b2a…`), `make linux` ok. Wave 8A2 replaces the FST2 Blood scalar decode hot path with the C kernel `src/ffi/fst2_kernel.c` (`fst2_decode_chunk_c` / `fst2_decode_group4_c`, 4-lane interleaved chunks, packed fc/SYMINFO tables, branchless rANS renorm) wired through the existing `ontzip.signal.scm3.ScmC` extern service; the Blood reference decoder remains reachable as `decode_into_ref` and is cross-checked by the new test. FST2 containers and all existing codec outputs are byte-identical to Wave 8A/8C (plasmid_subset.ontr 8M 116,636,621 B sha256 `d2f3fee0…`, signal_subset.ontr 56,578,012 B `d4712f0b…`, plasmid_556.pod5 516,167,464 B, chrom_acc_576.pod5 231,325,124 B); old readers reject `FST2` cleanly (`CodecError.BadMagic`), `--codec auto` defaults unchanged. FST2 decode (`bench --codec signal-fst2 --block-size 8M`, shared host load 3.1–4.3): `plasmid_subset.ontr` 1T 392.1, 4T 1006.2, 8T **1291.9**, 12T **1320.7** MB/s (Wave 8A Blood port 170.8/360.5/499.9/522.1 = 2.3–2.8×; S13 prototype 194.8/661.9/1066.1/1174.1); `signal_subset.ontr` 1T 243.5, 4T 846.8, 8T **1467.7**, 12T **1459.5** MB/s (Wave 8A 88.7/269.6/462.5/452.3 = 2.7–3.2×); POD5 FST2 8T 249.9 MB/s plasmid_556, 215.8 chrom (Wave 8A 82.0/102.1). Same-window 8T comparisons (load 2.1–3.7): plasmid SCM3 910.6 / SFSH 1998.4; signal SCM3 1808.0 / SFSH 2673.1; POD5 plasmid_556 SCM3 208.6 / SFSH 335.7; chrom SCM3 247.6 / SFSH 364.9. FST2 reaches the 1 GB/s-class target on ONTR at 8T/12T (1.1–1.2× the S13 prototype's 8T/12T plasmid numbers) but remains slower than SFSH 8T on every corpus and 0.48–0.94% larger than SCM3 8M (SCM3 8T also beats FST2 on signal/chrom), so `--codec auto` is unchanged.

Previous build — Wave 8F ONTC metadata OOB bounds checks for D26, 2026-12-31, base main `8090544` = Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28): `build/ontzip` 11,400,195 B sha256 `efd16408cebbcbd145ea090cd476869b64ad370133da761f0333be3b41137d12`, `build/ontzip-linux` 11,768,160 B sha256 `0cea52fc3a243cf0807c20b7242ab75ddd465603c8395d94b9a95906835e3ccd`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **292/292**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `efd16408…`), `make linux` ok. D26 ONTC metadata OOB bounds fix landed; red-team suites refreshed on `efd16408…` (`serious_total=0`, platform 32/32, `ontc_cram_recipe` `oob=74` all clean fail; details in `docs/REDTEAM_WAVE4.md` §13.9). The full conformance matrix below remains the Wave 7C H2e run on `8494d77e…` (125 entries / 64 experiments / 25 corpora); Wave 8C/8D/8F did not re-run the full matrix. Previous build — Wave 8C BAMZ v6 (base main `eb79ec7`): `build/ontzip` 11,400,195 B sha256 `be044e7e89d7cceb…`, `build/ontzip-linux` 11,763,872 B sha256 `4905e9157dd3121f…`, 288/288 tests, legacy conformance 50/50. Previous build — Wave 8A FST2 (base main `c1a2d3e`): `build/ontzip` 11,383,475 B sha256 `8c7254d9…`, `build/ontzip-linux` 11,733,216 B sha256 `6d23e19e…`, 284/284 tests.

Runner: `tools/conformance.sh` (wrapper) + `tools/conformance.py` (stdlib-only Python).
Reference codec / bench template: `experiments/conformance/` (`src/codec.blood`, `src/bench.blood`).

## Final status (Wave 11+12 H2i final build `999bfd1d…` on main `8e58609` — verification ran on build base `6d85ab1`; see `leaderboard.md` for the generated timestamp and build sha256)

Verified on main `8e58609` (verification ran on build base `6d85ab1`; Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` /
Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8` / Wave 10 H2h `3ecd996`; Blood v0.0.28):
`build/ontzip` 11,666,019 B sha256
`999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`; `build/ontzip-linux`
12,048,096 B sha256 `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`;
`blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at
`src/cram/cram.blood:113`), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy
conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), `make lib-test`
13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B
`6c2ec5b6…`), Python 46/46, `make linux` ok. x86-64 Linux runtime verified on GitHub Actions
`ubuntu-latest` run 53097702144 (2027-01-01: asset sha256 `cc915742…` verified, static stripped
x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact
round-trips: signal-scm3, fastq, fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2). Full
conformance matrix and all red-team suites were re-run fresh on `999bfd1d…` in H2i (see
below; supersedes the Wave 10 H2h run on `bf2b6537…`, the Wave 9 H2g run on `79bc926c…`, the
Wave 8 H2f run on `fd59bc10…`, the Wave 7C H2e run on `8494d77e…` and the Wave 6 H2d run on
`1378263d…`).

## Legacy payload compatibility suite (Wave 4A)

`tools/legacy_conformance.py` verifies the golden ONTZ v1 payload fixtures in
`tests/fixtures/legacy/` (50 fixtures: 16 legacy decode-only, 34 current) against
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

### Final results (Wave 11+12 H2i, build `999bfd1d…` on `6d85ab1`, conformance window 2027-01-01T05:44:21Z–2027-01-01T07:36:30Z, merged 2027-01-01T07:36:57Z; 135 entries / 70 experiments / 25 corpora, 0 failures)

Selected rows (full ranked tables, baselines and edge-case matrix in `leaderboard.md`; sizes,
ratios and edge counts are deterministic and were verified on `999bfd1d…`, while the MB/s and
peak RSS columns are fresh H2i measurements under concurrent verification load — host load
was 4–44 during the run — and are not comparable to the quieter Wave 9/10 numbers):

| Codec / mode | Corpus | Compressed B | Ratio | bits/unit | Enc MB/s | Dec MB/s | Peak RSS | Edges |
|---|---|---:|---:|---:|---:|---:|---:|---|
| ontzip-cli signal-sf ss_128 4t | signal | 55,669,815 | 2.48x | 6.445 b/s | 6.2 | 6.0 | 366.4 MB | 9/9 +2/2 |
| ontzip-cli signal-sf plasmid_v3 8t | pod5 (plasmid_556) | 498,773,529 | 1.12x | 6.100 b/s | 0.6 | 0.7 | 1.1 GB | 15/15 +2/2 |
| ontzip-cli signal-sf fast64 4t | pod5 (plasmid_556) | 502,486,508 | 1.11x | 6.145 b/s | 4.2 | 4.4 | 951.8 MB | 15/15 +2/2 |
| ontzip-cli signal-sf chrom_128 4t | pod5_wave1 (chrom_acc_576) | 226,750,552 | 1.08x | 6.416 b/s | 2.5 | 2.6 | 570.4 MB | 15/15 +2/2 |
| ontzip-cli signal-fst2 8M 4t | signal | 56,578,012 | 2.44x | 6.551 b/s | 139.4 | 348.4 | 61.0 MB | 9/9 +2/2 |
| ontzip-cli pod5 fst2 8M 4t | pod5 (plasmid_556) | 516,167,464 | 1.08x | 6.313 b/s | 54.3 | 126.0 | 949.1 MB | 15/15 +2/2 |
| ontzip-cli pod5 fst2 8M 4t | pod5_wave1 (chrom_acc_576) | 231,325,124 | 1.06x | 6.545 b/s | 71.9 | 138.4 | 336.2 MB | 15/15 +2/2 |
| ontzip-cli fastq-nn gm 4t | fastq | 76,417,107 | 3.23x | 4.970 b/b | 1.5 | 1.9 | 1.6 GB | 13/13 +2/2 |
| ontzip-cli fastq-nn zymo 4t | fastq_zymo | 155,009,073 | 4.59x | 3.903 b/b | 2.9 | 3.2 | 2.8 GB | 13/13 +2/2 |
| ontzip-cli fastq-nn 16s 4t | fastq_16s | 270,169,721 | 3.85x | 4.216 b/b | 1.4 | 1.8 | 3.1 GB | 13/13 +2/2 |
| ontzip-cli fastq-nn v2 gm 4t | fastq | 77,933,887 | 3.16x | 5.068 b/b | 1.7 | 1.8 | 1.4 GB | 13/13 +2/2 |
| ontzip-cli fastq-cons 4t | fastq | 81,856,090 | 3.01x | 5.323 b/b | 1.8 | 1.8 | 809.8 MB | 18/18 |
| ontzip-cli fastq-cons 4t | fastq_zymo | 168,120,059 | 4.23x | 4.233 b/b | 3.7 | 3.5 | 872.2 MB | 18/18 |
| ontzip-cli fastq-cons 4t | fastq_16s | 304,824,907 | 3.41x | 4.757 b/b | 3.2 | 2.4 | 977.8 MB | 18/18 |
| ontzip-cli pod5 4t | pod5 (plasmid_556) | 511,722,541 | 1.09x | 6.258 b/s | 19.3 | 103.2 | 1.6 GB | 15/15 |
| ontzip-cli pod5 4t | pod5_wave1 (chrom_acc_576) | 230,175,242 | 1.07x | 6.512 b/s | 17.8 | 111.5 | 518.6 MB | 15/15 |
| ontzip-cli bam2 --ref 4t | bam (demo_tumor) | 91,470,017 | 2.27x | 3.260 b/b | 2.1 | 0.8 | 1.3 GB | 17/17 +2/2 |
| ontzip-cli bam2 4t | bam (demo_tumor) | 99,533,344 | 2.09x | 3.547 b/b | 1.7 | 0.6 | 1.1 GB | 17/17 |
| ontzip-cli bam --ref 4t | bam (demo_tumor) | 109,754,801 | 1.89x | 3.911 b/b | 148.6 | 478.7 | 805.0 MB | 17/17 +2/2 |
| ontzip-cli bam 4t | bam (demo_tumor) | 117,063,263 | 1.77x | 4.172 b/b | 28.8 | 746.4 | 1.0 GB | 17/17 |
| ontzip-cli bam2 1t | bam (demo_tumor) | 99,533,344 | 2.09x | 3.547 b/b | 0.6 | 0.5 | 937.4 MB | 17/17 |
| ontzip-cli bam2 1t | bam_normal | 45,720,809 | 1.97x | 3.768 b/b | 0.5 | 0.3 | 459.7 MB | 17/17 |
| ontzip-cli bam2 1t | bam_demo | 32,298,310 | 2.17x | 3.618 b/b | 0.6 | 0.3 | 417.7 MB | 17/17 |
| ontzip-cli bam2 --ref 1t | bam (demo_tumor) | 91,470,017 | 2.27x | 3.260 b/b | 0.6 | 0.5 | 1.3 GB | 17/17 +2/2 |
| ontzip-cli bam2 --ref 1t | bam_normal | 41,563,780 | 2.17x | 3.425 b/b | 0.5 | 0.3 | 1.1 GB | 17/17 +2/2 |
| ontzip-cli bam2 --ref 1t | bam_demo | 30,126,526 | 2.32x | 3.374 b/b | 0.5 | 0.4 | 2.1 GB | 17/17 +2/2 |
| ontzip-cli vcf 4t | vcf (giab_hg001_happy) | 20,599,877 | 4.97x | 28.138 b/rec | 153.0 | 188.9 | 350.9 MB | 19/19 |
| ontzip-cli vcf 4t | vcf_tier1 | 9,795,367 | 2.63x | 1058.787 b/rec | 4.3 | 252.0 | 739.6 MB | 19/19 |
| ontzip-cli vcf 4t | vcf_sup | 19,668,485 | 2.24x | 4394.333 b/rec | 7.9 | 831.0 | 1.6 GB | 19/19 |
| ontzip-cli table auto 4t | table (happy_200k.pqt0) | 2,679,418 | 17.28x | 107.177 b/row | 6.5 | 51.4 | 193.5 MB | 11/11 |
| ontzip-cli bed 4t | bed_giab | 10,745,826 | 15.52x | 14.678 b/line | 107.3 | 144.1 | 482.0 MB | 12/12 |
| ontzip-cli bed 4t | bed_pileup | 7,134,583 | 58.52x | 10.898 b/line | 203.9 | 347.2 | 985.5 MB | 12/12 |
| ontzip-cli cram 4t | cram | 109,229,271 | 1.90x | 3.892 b/b | 22.7 | 106.0 | 692.1 MB | 17/17 +2/2 |
| ontzip-cli fast5-sf 4t | fast5_paf | 92,943,292 | 1.61x | 4.976 b/byte | 1.2 | 5.4 | 681.2 MB | 6/6 |
| ontzip-cli fast5 4t | fast5_paf | 93,610,396 | 1.60x | 5.012 b/byte | 2.8 | 60.1 | 582.1 MB | 6/6 |
| ontzip-cli fast5 4t | fast5_ssm1 | 55,685 | 4.76x | 1.679 b/byte | 5.0 | 13.1 | 13.3 MB | 6/6 |
| ontzip-cli slow5 4t | slow5_test1 | 4,048,238 | 5.01x | 1.597 b/byte | 10.3 | 49.9 | 116.4 MB | 6/6 |
| ontzip-cli blow5-sf uhr 4t | blow5_uhr | 644,903,446 | 1.12x | 7.171 b/byte | 1.6 | 4.5 | 1.1 GB | 6/6 |
| ontzip-cli blow5 4t | blow5_uhr | 655,761,223 | 1.10x | 7.292 b/byte | 2.6 | 27.2 | 1.2 GB | 6/6 |
| ontzip-cli blow5 4t | blow5_paf | 92,604,020 | 1.05x | 7.599 b/byte | 2.2 | 54.1 | 444.1 MB | 6/6 |
| ontzip-cli blow5-sf paf 4t | blow5_paf | 91,908,126 | 1.06x | 7.542 b/byte | 1.5 | 5.5 | 605.7 MB | 6/6 |
| ontzip-cli fastq --ref 4t | ref (demo_tumor FASTQ) | 117,395,892 | 4.09x | 4.241 b/b | 44.9 | 348.6 | 426.9 MB | 16/16 +2/2 |
| ontzip-cli fastq --ref 4t | ref_normal | 51,050,705 | 4.02x | 4.311 b/b | 37.6 | 302.9 | 430.8 MB | 16/16 +2/2 |
| ontzip-cli fastq --ref 4t | ref_demo | 40,190,961 | 3.31x | 5.309 b/b | 33.5 | 263.9 | 425.4 MB | 16/16 +2/2 |
| ontzip-cli fastq --ref 4t | ref_gm | 87,195,811 | 2.83x | 5.671 b/b | 29.7 | 289.3 | 398.6 MB | 16/16 +2/2 |
| ontzip-cli auto 4t | pod5_wave1 (chrom_acc_576) | 232,393,550 | 1.06x | 6.575 b/s | 70.7 | 137.0 | 418.8 MB | 15/15 |

Notes: 135 entries across 70 experiments and 25 corpora, 0 failures, 0 probe failures, 0
skipped (explicit `--experiment` selection of the 70 runnable experiments; the 31 non-runnable
discovery entries that H2h recorded as skipped — experiment directories with no bench binary /
no `encode_into` pair / unknown kind — are not part of this run); every entry was measured
fresh on the final build `999bfd1d…` (11,666,019 B, main `6d85ab1` = Wave 12A ONTC DNA-CM
block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8` /
Wave 10 H2h `3ecd996`, Blood v0.0.28), so the leaderboard header lists no other-build rows.
All 129 H2h entries are present: decoded SHA-256 and edge/extra counts are identical, and
`comp_bytes` differs only on the 9 VCF4 entries (3 experiments × 3 VCF corpora) changed by
Wave 12B side-stream compression — GIAB 20,601,834 → **20,599,877** B, SUP 20,639,970 →
**19,668,485** B, Tier1 10,469,194 → **9,795,367** B — plus 6 added entries from
`integrated-cli-bam2-1t` and `integrated-cli-bam2-ref-1t` (bam, bam_normal, bam_demo; 3 bam
corpora each) that H2h's queue split omitted (their sizes equal the existing `bam2` 4t
entries: 99,533,344 / 45,720,809 / 32,298,310 B without ref, 91,470,017 / 41,563,780 /
30,126,526 B with `--ref`). **2,011/2,011** edge-case checks pass and **72/72** extra checks
(payload magic + exact expected size) pass; the 102 extra edge checks and 6 extra checks over
H2h's 1,909/1,909 and 66/66 are exactly the 6 added entries (17/17 edges each, +2/2 extra on
the `--ref` variant). The integrated codecs are reflected in the sizes: FST2 (`--codec
signal-fst2 --block-size 8M`, magic `FST2`) 56,578,012 B (signal_subset.ontr) and POD5 FST2
(`--codec pod5 --signal-mode fst2`) 516,167,464 B (plasmid_556) / 231,325,124 B
(chrom_acc_576); FQZ10 (`--codec fastq-nn`, FQZ9 magic/version) 76,417,107 B (gm) /
155,009,073 B (zymo) / 270,169,721 B (16S) and FQZ10 v2 `--random-access` 77,933,887 B (gm);
BAMZ v6 (`bam2`, 8 MiB default blocks) 91,470,017 B `--ref` (demo_tumor) / 99,533,344 B
no-ref; VCF4 20,599,877 B (GIAB) / 9,795,367 B (Tier 1) / 19,668,485 B (SUP). Wave 7A (ONTC
`bam-fastq` BFQ1 joint recipe, 107,161,847 B demo archive on the v1 writer; 105,824,256 B
`cfb3f536…` on the ONTC v2 writer, verify OK 3/3) leaves the ONTZ codec/CLI sizes above
unchanged and its corpus layer is exercised by the red-team platform `corpus_ontc` probe; the
16-member ONTC v2 archive on the final build is **1,583,848,593 B** `90715720…` (16 members,
3 refs, 174,194 chunks, 212 blocks: 153 raw, 31 zstd, 0 LZMA, 28 DNA-CM; create 1,393.82 s
real / 4,313.63 s user / 17.50 s sys, max RSS 4,540,497,920 B; verify OK 16/16 2,362.71 s
real / 5,452.64 s user / 14.91 s sys, max RSS 2,366,062,592 B; routed range reads and extracts
byte-exact; details in `docs/PLATFORM.md` §34 and `docs/BENCHMARKS.md`); Wave 7C adds the
`ontc_cram_recipe` probe, Wave 8C adds the `bamz6_mm6` platform probe, and Wave 8A/8A2 FST2 is
covered by the 3 new integrated CLI entries and the `signal-fst2` red-team variant. SF v3 (ss 55,669,815 B;
plasmid v3 498,773,529 B; fast64 502,486,508 B; chrom 226,750,552 B; all extra checks 9/9 +2/2
or 15/15 +2/2), FQZ5 (81,856,090 / 168,120,059 / 304,824,907 B, 18/18), BAMZ v1 `bam`
(109,754,801 B `--ref` / 117,063,263 B no-ref, 17/17), CRAM 109,229,271 B (17/17 +2/2), BEDZ
v2 (10,745,826 / 7,134,583 B, 12/12), table auto 2,679,418 B (11/11), ref FASTQ (117,395,892
/ 51,050,705 / 40,190,961 / 87,195,811 B, 16/16 +2/2), fast5/fast5-sf/slow5/blow5/blow5-sf,
and auto pod5_wave1 232,393,550 B (15/15) are unchanged; all 128 H2f entry sizes and decoded
SHA-256 values were byte-identical on `79bc926c…`, plus the new `sig-speed2` experiment
(signal 56,055,846 B, 9/9 edges; `sig-edge` bench rebuilt on the new tree, 56,221,896 B, 9/9);
H2i on `999bfd1d…` confirmed all 129 H2h entries byte-identical except the 9 VCF4 sizes above
and added the 6 `bam2` 1t/ref-1t entries (the harness `unloaded`-glob fix in
`tools/conformance.py` lets `integrated-signal` and `integrated-fastq` build against
`lib/capi.blood` + `lib/libontzip_shim.c`). Historical decode-only experiments remain in the
matrix for compatibility evidence: `fq-cm`/`integrated-fastq` (FQZ4 v1 81,940,062 B) and
`sig-cm`/`integrated-signal` (SCM1 56,071,340 B); current CLI encoders emit FQZ10/FQZ4 v2 and
SCM3. Timings were measured on a shared machine with concurrent H2i jobs (5 queues + ONTC
archive create/verify; host load 4–44), so MB/s and RSS are pessimistic; sizes, ratios,
round-trips and edge cases are deterministic.

Historical Wave 5 H2c run (build `dedfa4da…` on `718cb91`, 2026-12-29): same 64
experiments / 125 entries / 25 corpora matrix, 0 failures, 0 probe failures, 14
skipped, all entries on `dedfa4da…`; superseded by the Wave 6 H2d and Wave 7C H2e runs
above (FQZ9 77,103,847 / 155,630,021 / 287,299,511 / 78,225,912 B, BAMZ v4 bam2
101,054,659 / 93,540,363 B, VCF3 21,033,368 / 10,472,603 / 20,641,831 B).

Wave 6 H2d main build note (historical; measured on Blood v0.0.26): `main` was `f4d7613`
(integrated Wave 6A FQZ10 + Wave 6B BAMZ v5 + Wave 6C VCF4 + Wave 6E ONTC v2 + Blood v0.0.26
upgrade + Wave 7A ONTC joint FASTQ+BAM recipe BFQ1); `build/ontzip` 11,515,395 B sha256
`1378263d…` (`build/ontzip-linux` 11,572,696 B sha256 `019cbbab…`). All 125 entries were
re-run fresh on that binary (every entry `build_sha256=1378263d…`; no old-build rows).
The red-team suites (0 serious) and legacy conformance (49/49) were also refreshed on
`1378263d…`. Superseded by the Wave 7C H2e run above.

### Red team + fuzzers (Wave 11+12 H2i, final build `999bfd1d…`)

`experiments/redteam-wave4/tools/run_wave4.py --bin build/ontzip --out-dir
experiments/redteam-wave4/results` + `audit_probe.py` on the final build: **0 serious
findings** across all six suites (`serious_total=0`).

| Suite | total | serious | counts |
|---|---:|---:|---|
| corrupt | 16 codecs | 0 | 28,616 cases: 28,566 `clean_fail`, 50 `accepted_invalid` (bam2), 0 trap/crash/timeout/silent_corruption |
| fuzz | 21 targets | 0 | 1,856 cases (1,280 file + 576 payload), 0 serious |
| stream | 22 | 0 | 22 ok (20 codecs + large single record + large stream) |
| cross_version | 47 | 0 | 47/47 golden fixtures (21 legacy) |
| platform | 38 | 0 | 38/38 probes (35 + new `ontc_dna_cm`, `vcf4_side_streams`, `ontc_bam_range`) |
| audit | 46 | 0 | 43 ok, 3 info, 0 defects (43 + new `help_no_dna_cm`, `dna_cm_opt_out`, `corpus_range_overflow`) |

Run on `999bfd1d…` (main `6d85ab1`, 2027-01-01T06:10:13Z–06:26:18Z, 965 s; gates
06:10:13Z, `wave4_summary.json` `generated_at` 06:25:17Z, audit probe 06:26:18Z):
`ontc_dna_cm` (synthetic 196,608 B ACGT raw → 3 DNA-CM blocks, valid verify/extract/range,
`--no-dna-cm` stores 3 zstd blocks, 131 crafted payload/header/block-table mutations: 123
`clean_fail`, 8 `accepted_valid`, 0 serious); `vcf4_side_streams` (per-block method 2 with
`block_method2=2` raw 64,000 / comp 914 B; global side table method 4 `FLAG_GLOBAL_SIDES`
`gside_method2=2` raw 89,600 / comp 1,202 B, `side_method4=12`; 312 crafted side-stream /
container mutations: 186 `clean_fail`, 126 `accepted_valid`, 0 serious); `ontc_bam_range`
(BAM2/BAM ONTC members via `ref` + `ontz+recipe`; valid ranges byte-exact, 19 bad requests
clean fail, 66 crafted archive mutations: 55 `clean_fail`, 31 `accepted_valid`, 0 serious);
`help_no_dna_cm` (info), `dna_cm_opt_out` (ok), `corpus_range_overflow` (info; pre-existing
`corpus range` CLI u64 overflow trap at `src/corpus/cli.blood:220`) added to audit; counts for
the unchanged suites are identical to the Wave 11A run on `86315f12…` — `ontc_stream_range`
(20 range slices byte-exact, 89 crafted mutations: 79 `clean_fail`, 10 `accepted_valid`, 0
serious), `ontc_cram_recipe` (`archive=2980B recipe=1390B corrupt=44 clean_fail=40
accepted_valid=4 crafted=17 oob=74` all clean fail), `bamz6_mm6` (42 crafted mutations: 41
`clean_fail`, 1 `accepted_valid`), `bamz_random_access` (bad=12, sidecar=17, sidecar_bind=2,
trunc=8, flips=14); `bam2` corrupt `accepted_invalid` is 50 (non-serious/allowed); fuzz file
counts are 808 `accepted_invalid` / 472 `clean_fail` (1,280 total) + 576 payload `clean_fail`;
`results/wave4_summary.json` records `999bfd1d…`; see `docs/REDTEAM_WAVE4.md` §13.14. Two
probe mutations that used block codec value 3 as their "invalid codec" case were updated to
invalid codec 4 (`ontc_cram_recipe` `block_codec`, `ontc_stream_range` `codec3` → `codec4`)
because Wave 12A made codec 3 valid (`BLOCK_DNA_CM`); the first H2i pass flagged the stale
expectation, and after the update both probes pass. Pre-existing observations found while
building the new probes (`--help` omits `--no-dna-cm`/`--no-lzma`; `corpus range` u64 overflow
trap) are documented in §13.14.
Historical Wave 9 H2g run on `79bc926c…` (main `c420996`,
2026-12-31T19:40:17Z–2026-12-31T19:54:09Z, 832.3 s): same counts as H2f (platform 33/33,
audit 39 probes 38 ok / 1 info / 0 defects).
Historical Wave 8 H2f run on `fd59bc10…` (main `caa61a3` + `f201204`,
2026-12-31T02:42:28Z–2026-12-31T03:06:08Z, 1,420.6 s): same counts. Historical Wave 7C H2e run
on `8494d77e…` (`428fc7e`, 2026-12-30T19:04:57Z–19:18:51Z): 0
serious findings (corrupt 15 codecs / 27,437 cases, 50 accepted_invalid bam2; fuzz 20 targets /
1,768 cases; stream 21/21; cross_version 47/47; platform 32/32 with the new ONTC kind 7
`ontc_cram_recipe` probe; audit 39 probes, 38 ok / 1 info / 0 defects). Historical Wave 6 H2d
run on `1378263d…` (`f4d7613` = Wave 6 + Wave 7A, 2026-12-30T02:27:04Z–02:44:59Z): same
corrupt/fuzz/stream/cross_version/audit counts, platform 31/31. Historical Wave 5 H2c run on
`dedfa4da…`: corrupt 27,445 cases (34 accepted_invalid bam2), same fuzz/stream/cross-version/
audit counts.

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
  `ref-auto` 4t, `bam2` 4t and `bam2 --ref` 4t (BAMZ v6, codec id 7; v5/v4
  decode-only), `bed` 4t,
  `cram` 4t (BAM + `--ref`, SAM compared to samtools), `signal-sf` 4t (ss/plasmid/chrom
  models) and `signal-sf` plasmid_v3 8t (`model_plasmid_v3.sfm`,
  `--sf-ad-lr-w 0.000001 --sf-ad-group-mode 1`), `signal-fst2` 4t (FST2,
  `--codec signal-fst2 --block-size 8M`, magic `FST2` + expected-size check) and `pod5 --signal-mode
  fst2` 4t (FST2 blocks in POD5, `--block-size 8M`, plasmid_556 and chrom_acc_576; `P5MD` magic
  + expected-size checks), `fastq-nn` 4t (FQZ9: built-in gm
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
