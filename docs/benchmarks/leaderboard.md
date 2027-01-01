# ONTZ benchmark leaderboard

Current build (Wave 11+12 H2i final verification on `main` `8e58609`, build base `6d85ab1` = Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8` / Wave 10 H2h `3ecd996`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,666,019 B** sha256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`, `build/ontzip-linux` **12,048,096 B** static x86-64 ELF sha256 `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`), `make linux` ok. Full conformance matrix fresh on `999bfd1d…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T05:44:21Z–07:36:30Z, merged 07:36:57Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped (explicit `--experiment` selection of the 70 runnable experiments; the 31 non-runnable discovery entries H2h listed as skipped are not part of this run), **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=999bfd1d…`; all 129 H2h entries present with identical decoded SHA-256 and only the 9 VCF4 size changes (3 experiments × GIAB/SUP/Tier1) plus 6 added `integrated-cli-bam2-1t`/`integrated-cli-bam2-ref-1t` entries (3 bam corpora each; +102 edge checks, +6 extra checks); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `999bfd1d…` (2027-01-01T06:10:13Z–06:26:18Z, 965 s; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 38/38 (35 previous + new `ontc_dna_cm`, `vcf4_side_streams`, `ontc_bam_range`), audit 46 probes 43 ok / 3 info / 0 defects (2 new observations: top-level `--help` omits `--no-dna-cm`/`--no-lzma`; pre-existing `corpus range` offset+length u64 overflow trap at `src/corpus/cli.blood:220`, not fixed; see `docs/REDTEAM_WAVE4.md` §13.14). Combined 16-member ONTC archive on the final tree **1,583,848,593 B** sha256 `90715720e24c6bc036662fd60197c5bf6e7963d46b719add320da00a62ef4444` (16 members, 3 refs, 174,194 chunks, 212 blocks: 153 raw, 31 zstd, 0 LZMA, 28 DNA-CM; create 1,393.82 s real / 4,313.63 user / 17.50 sys, max RSS 4,540,497,920 B; delta vs Wave 12A archive 1,585,502,696 B `19d4e285…` = −1,654,103 B; vs Wave 11B baseline 1,588,552,216 B `41e44ef4…` = −4,703,623 B). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **2,362.71 s real / 5,452.64 s user / 14.91 s sys, max RSS 2,366,062,592 B** (06:07:41Z→06:47:04Z, load 15.62→26.92). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 41.08 s real / 132.69 user / 0.75 sys / 1,463,517,184 B RSS at `--threads 12` (load 21.79→22.59) and 113.41 s / 113.08 / 0.25 / 394,100,736 B at `--threads 1` (load 22.59→11.15); `chr20.fna` (65,518,244 B) 11.31 s / 35.36 / 0.48 / 1,466,499,072 B at 12T (load 11.15→11.70) and 29.57 s / 29.43 / 0.09 / 393,428,992 B at 1T (load 11.70→10.78); SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12 cases, load 10-24): all 12 byte-exact vs the original source file slice (4×64 KiB main ranges + 0+100 + 50,000,000+131072 + tail clamps 868 / 38,211 / 48,955 B + empty range 0 B `e3b0c442…` + 0+100); 0.17-1.43 s each, max RSS 57.5-346.8 MB. Full extracts streamed to SHA-256 for all 4 routed members match the source (`giab_hg001_happy.vcf.gz` 11.22 s / 359.6 MB RSS, `hg002_sup_wf_sv.vcf.gz` 4.53 s / 816.9 MB, `hg002_sv_tier1_v0.6.vcf.gz` 5.16 s / 305.9 MB, `chrom_acc_pba15156_pileup_A0.bed.gz` 8.96 s / 355.6 MB at `--threads 12`, load 6.75→7.58); full extracts of the 3 BAM members streamed to SHA-256 = source (`demo.bam` 271.30 s / 430.96 user / 1,257,865,216 B RSS, `demo_normal.bam` 233.47 s / 418.88 / 714,129,408 B, `demo_tumor.bam` 329.74 s / 623.29 / 918,110,208 B at `--threads 12`, load 7.58→2.39). BAM partial ranges (Wave 11B path) on the final archive: demo b3 211.76 s / 478.56 user / 770,293,760 B RSS (load 11.27→16.34); normal b0 227.71 s / 760.42 user / 476,299,264 B (load 16.34→15.54); tumor b3 412.72 s / 1,193.81 user / 690,667,520 B (load 15.54→43.91); demo boundary (blocks 0+1) 506.88 s / 752.93 user / 832,028,672 B (load 43.91→37.96); normal boundary 380.99 s / 686.42 user / 775,536,640 B (load 24.87→27.94); tumor boundary 395.94 s / 648.05 user / 1,145,143,296 B (load 27.94→11.09); demo empty 103.44 s / 103.14 user / 679,133,184 B (load 11.09→6.75); demo clamp 102.81 s / 102.56 user / 746,274,816 B (load 6.75→6.75). All 8 outputs byte-identical to the original `corpora/wave2/*.bam` slices (SHA-256 `1017f9a6…`, `941893a3…`, `f76bc4bc…`, `db391fa6…`, `ff5a79ec…`, `210a366a…`, `e3b0c442…`, `41f45e0c…`); bad requests (non-numeric offset/length, negative, missing member, 2^63 with len 0) fail cleanly rc=1-2. Note: the empty/clamp ranges take ~103 s single-thread CPU because `extract_range_ontz_bgzf` materializes the in-memory BAM reference from the ONTC ref member (`demo.fasta` 238 MB / `chr20.fna` 65 MB), which on the final tree are DNA-CM blocks (single-thread DNA-CM decode ~2.4 MB/s: 113.4 s for demo.fasta, 29.6 s for chr20.fna; LZMA in Wave 11B decoded in ~1.7 s). The range slice itself decodes only the overlapping BAM2 blocks; outputs are byte-exact. Wave 11B landing numbers were 86-330 s per range at load 4-26; H2i times are higher because of load 11-44 plus the DNA-CM ref decode. Old readers `bf2b6537…` / `86315f12…` / `4afd26f9…` / `2d1052a7…` reject the archive cleanly (`corpus: invalid: bad block table entry`). VCF4 re-measured on `999bfd1d…`: GIAB **20,599,877 B** (`de5edef1…`), Tier1 **9,795,367 B** (`acb72e39…`), SUP **19,668,485 B** (`787c06c9…`), decoded SHA-256 = source. `--no-dna-cm` chr20.fna archive 14,324,590 B `51045106…` (8 LZMA blocks, 0 DNA-CM; verify OK; extract SHA-256 = source). x86-64 Linux runtime verified on GitHub Actions run 53097702144 (head `dba7c88`, asset sha256 `cc915742…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 commands pass** (failures=0, 88.5 s; every size and SHA-256 matched the captured outputs; the `info` example now runs on `/tmp/ontz-qs/signal.ontz`; Python 46/46 tests). docs/RELEASE_NOTES_v1.0.1.md still describes the v1.0.1 candidate at `3ecd996` (tag/release pending; Wave 11+12 post-candidate changes are summarized in CHANGELOG.md and docs/RESULTS.md).

Earlier verified build (v1.0.1 candidate — Wave 10 H2h final verification on `5b95cba`, 2027-01-01: Wave 10A libontzip C ABI, Wave 10B `version`/v1.0.1 bump, Wave 10C ONTC parallel block compression + streaming VCF/BED range decode + verify cache/lanes, Wave 10D BAMZ multi-block standalone decode/random access, on Wave 9 H2g `c420996`; Blood v0.0.28): `build/ontzip` 11,533,043 B sha256 `bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432`, `build/ontzip-linux` 11,903,328 B sha256 `2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` 304/304, `selftest` 34/34, legacy conformance 50/50 (16 legacy, 34 current; refreshed for `bf2b6537…`), `make lib` / `make lib-test` ok (15 exported symbols, 13 ctypes tests; `build/libontzip.dylib` 10,153,244 B `e7b0b5b7…`, `build/libontzip.a` 14,870,672 B `7218adad…`), Python 29/29, `make linux` ok; full conformance matrix fresh on `bf2b6537…` (68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, 1,909/1,909 edge-case checks, 66/66 extra checks), red-team suites fresh on `bf2b6537…` (serious_total=0; corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 35/35 (33 + `ontc_stream_range` + `bamz_random_access`), audit 41 probes 40 ok / 1 info / 0 defects), 16-member ONTC archive 1,588,552,216 B sha256 `41e44ef4…` (16 members, 3 refs, 174,357 chunks, 212 blocks; create 1975.38 s real / 4561.50 s user / 15.85 s sys, max RSS 2,222,800,896 B at load 17.07→50.77; verify 1833.32 s real / 4395.22 s user / 11.52 s sys, max RSS 2,381,955,072 B, OK 16/16; 12/12 routed VCF/BED range reads byte-identical to full extracts, 0.15–1.50 s, RSS 48–120 MB under load 45–57), x86-64 Linux runtime verified on GitHub Actions run 53068715636 (asset sha256 `2cfa8746…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). The v1.0.1 tag and GitHub release are not created yet (candidate pending tag/release; see [RELEASE_NOTES_v1.0.1.md](../RELEASE_NOTES_v1.0.1.md)).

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

> **Historical snapshot (2026-12-27, Blood v0.0.23).** This leaderboard was generated by
> `tools/bench.py` on an earlier build and is retained for provenance. Wave 5G-era
> final-build results (on `b2feaf3`; codec outputs identical to the pre-5G build `2112a80`,
> Blood v0.0.25) and the provenance table are in
> [../BENCHMARKS.md#final-build-provenance](../BENCHMARKS.md#final-build-provenance); current
> conformance results are in [../conformance/leaderboard.md](../conformance/leaderboard.md).
> **Previous build (Wave 7C H2e final verification on main `428fc7e` = Blood v0.0.28 upgrade on
> base main `ec03fac`; H2e commit rebased onto `b9e9c2f` = Wave 8R docs on `6379e87` code):**
> `build/ontzip` 11,333,923 B sha256 `8494d77e…`; `build/ontzip-linux` 11,699,040 B sha256
> `65082148…` on `428fc7e` (superseded on x86-64 after it failed 8/49 legacy fixtures; fixed
> in `6379e87`; byte-identical macOS rebuild on `6379e87`; `make linux` on `6379e87`
> 11,700,128 B sha256 `b2883590…`; x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` (run 52866886525, 2026-12-31: asset sha256 verified, selftest 34/34, corpus selftest OK, legacy conformance 49/49, 7 byte-exact round-trips; first run 52817184646 failed 8/49 legacy fixtures before the x86-64 scalar-path fixes in `6379e87`)); `blood
> check` ok, `blood lint` 0 findings (1 advice), `blood test --timeout 120` 276/276, `selftest`
> 34/34, legacy conformance 49/49 (15 legacy, 34 current; refreshed for `8494d77e…`), `make
> linux` ok; `blood pkg update` moved the `verify` pin to `refs/tags/v0.0.28` (commit
> `c3b7430d…`); `blood rewrite --to 0.0.28 --from 0.0.26` reports 0 files would change;
> encoder outputs are byte-identical to the v0.0.26 build of the same tree on 28/28 A/B
> fixture/codec cases, an 11-member ONTC tiny archive (150,231 B `1a6d72ea…`, verify OK 11/11),
> and corpus encodes (`signal_subset.ontr` auto 56,818,260 B `11f92265…`, `chrom_acc_576.pod5`
> pod5 230,175,242 B `7955860b…`, `demo.bam` `bam2 --ref chr20.fna` 37,069,172 B,
> `gm24631_271.fastq.gz` fastq 87,700,166 B `8a86587e…`), with decoded SHA-256 matching. Full
> conformance matrix fresh on `8494d77e…` (2026-12-30T20:55:45Z–23:00:28Z, merged
> 2026-12-31T00:04:57Z): 64 experiments / 125 entries / 25 corpora, 0 failures, 0 probe
> failures, 14 skipped, every entry `build_sha256=8494d77e…`, 34/34 key-size checks match; all
> red-team suites fresh on `8494d77e…` (0 serious findings; corrupt 15 codecs / 27,437 cases,
> fuzz 20 targets / 1,768 cases, stream 21/21, cross_version 47/47, platform 32/32, audit 39
> probes 38 ok / 1 info / 0 defects). Previous build (Blood v0.0.26, Wave 7C on `13f6794` =
> Wave 6 + Wave 7A + Wave 7C): `build/ontzip` 11,583,107 B sha256 `3eba740b…`;
> `build/ontzip-linux` 11,681,008 B sha256 `d3791f60…`; `blood test --timeout 120` 276/276,
> `selftest` 34/34, legacy conformance 49/49; superseded by H2e above; see
> [../conformance/leaderboard.md](../conformance/leaderboard.md). The numbers below were
> measured on Blood v0.0.23 and are kept as history.
> Numbers below (e.g. SCM1 56,113,986/56,206,151 B, SCM2/SF v2/FQZ4 v1 82,311,743 B, VCF1
> 28,733,704 B, BAMZ v3 38,859,980 B, SAM table 107,039,243/114,758,573 B) are superseded by
> SF v3, SCM3 64M 56,092,001 B / 32M 56,143,543 B, FQZ10 76,417,107 B (FQZ9 77,103,847 B
> historical), FQZ4 v2 64M 85,626,905 B, BAMZ v5 92,389,944/92,390,658 B (v4 93,540,363 B
> historical), VCF4 20,601,834 B (VCF3 21,033,368 B historical), CRAM v2, BEDZ v2, Parquet
> table 109,755,205 B (`--ref`) / 117,063,668 B (no-ref), FAST5/SLOW5/BLOW5 (F5Z3 92,943,292 B,
> B5Z3 91,908,126/644,903,446 B), and the ONTC joint FASTQ+BAM recipe (Wave 7A, 107,161,847 B).

Generated: 2026-12-27T05:53:15Z by `tools/bench.py`.

Host: Apple M4 Pro (12 cores, arm64), macOS-27.2.1-arm64-arm-64bit-Mach-O; Python 3.14.4; Blood v0.0.23; zstd CLI 1.6.0; Apple gzip 487.40.2.

## Corpus

- **Signal**: `corpora/signal_subset.ontr` — 242 reads, 69,097,518 samples, 138,195,036 raw sample bytes (ONTR file 138,208,120 B; 54 B per-read header). SHA-256 file `b647f6ca…`, samples `af9c2435…`.
- **FASTQ**: `corpora/gm24631_271.fastq.gz` — 3,886 records, 123,012,560 bases, 246,637,171 raw bytes (111,565,984 gzip bytes). SHA-256 raw `417e1b94…`.
- **Wave 2 FASTQ (Zymo gut mock)**: `corpora/wave2/zymo_gut_200k.fastq.gz` — 200,000 records, 317,695,885 bases, 711,760,223 raw bytes (284,634,034 gzip bytes), mean read 1,588.5 bp. SHA-256 raw `4fb5bda6…`.
- **Wave 2 FASTQ (16S amplicon)**: `corpora/wave2/bact_16s_barcode05.fastq` — 334,571 records, 512,598,331 bases, 1,039,248,644 raw bytes, mean read 1,532.1 bp. SHA-256 raw `d8ea3349…`.
- **Wave 2 aligned BAM (chr20)**: `demo_tumor.bam` 207,601,904 B (14,990 records, 224,493,646 bases, SAM 502,302,551 B); `demo_normal.bam` 90,012,452 B (7,642 records, 97,084,654 bases, SAM 214,747,664 B); `demo.bam` 69,977,139 B (6,632 records, 71,428,107 bases, SAM 168,655,732 B; chr6/chr20/chrM). References: `chr20.fna` 65,518,244 B (md5 `b18e6c53…`), `demo.fasta` 238,627,688 B.
- **Wave 2 POD5**: `plasmid_556.pod5` 556,222,416 B (208 reads, 654,130,945 samples, 1,308,261,890 raw int16 bytes); `chrom_acc_576.pod5` 245,311,232 B (966 reads, 282,753,070 samples, 565,506,140 raw int16 bytes).

## Methodology

- Raw corpora are read/decompressed **in memory** (FASTQ via Python `gzip` into RAM); no decompressed corpus is ever written to disk. Pipe-mode codecs receive raw bytes on stdin and emit compressed bytes on stdout; the decoder receives those bytes on stdin. Round-trip `PASS (sha256)` means the harness independently checked `SHA-256(raw) == SHA-256(decoded)` **and** byte-exact equality.
- `MB/s` = raw bytes / wall seconds / 1e6 (decimal MB). Signal uses 138,195,036 raw sample bytes; FASTQ uses 246,637,171 raw bytes. `bits/sample` and `bits/base` use 69,097,518 samples and 123,012,560 bases respectively.
- Peak RSS is the maximum of encoder and decoder child `ru_maxrss` from `wait4` (macOS bytes → MiB). For the in-process VBZ baseline it is the Python process RSS (includes numpy + pod5), not a native codec RSS.
- Wall times include process spawn and pipe I/O; CPU time (user+sys) is recorded in `experiments/bench/results.json`. The machine is shared with concurrent benchmark runs, so wall times vary with load; each run records `loadavg_start`/`loadavg_end` (shown in the `Loadavg` column). Rows with loadavg > 50 are load-affected; clean 00:29-run ONTZ rows are retained and marked `clean 00:29 run`, and FQZ4 rows record their measured loadavg.
- MT = 12 threads (`-T12` for zstd; `{threads}` placeholder for codecs). zstd and gzip decode are single-threaded (zstd CLI warns `decompression does not support multi-threading`), so their MT decode cells are `—`. `PASS (reported)` means a native bench command claimed round-trip; the harness did not independently verify it.
- Native bench MB/s is codec-only as reported by the binary (in-memory); pipe-mode MB/s is end-to-end streaming including harness pipe I/O, with child CPU time recorded in `experiments/bench/results.json`. For fast codecs, pipe wall MB/s is lower than codec-only MB/s.
- FASTQ is integrated in `build/ontzip` (`HAS_FASTQ=true`): default 8M blocks use FQZ1 (87,700,166 B); blocks >=16 MiB use FQZ4 (cm) on the 02:49 build (16M 83,059,897 B, 32M 82,764,716 B, 64M 82,311,743 B measured at low loadavg ~3–10). Earlier FQZ3 rows (16M 86,521,250 B, 64M 85,036,759 B) are retained and labeled FQZ3 for comparison. Experiment binaries (`fq-overlap`, `fq-compete`, `fq-cm`) are benchmarked separately; their RSS reflects in-memory experiment binaries. Signal streaming RSS is measured on `build/ontzip enc/dec --codec signal` (see Streaming pipe RSS table).

## Headline results

- **signal** `sig-neural` (in-memory): 55,737,508 B = 6.4532 bits/sample (0.8066 B/sample); 6.84% below VBZ (59,830,803 B); 1T enc 20.9 / dec 18.5 MB/s; 8T enc 20.9 / dec 18.5 MB/s; peak RSS 319.0 MiB; round-trip PASS (sha256).
- **signal** `ontz-signal-scm2` (in-memory): 56,055,846 B = 6.4901 bits/sample (0.8113 B/sample); 6.31% below VBZ (59,830,803 B); 1T enc 26.7 / dec 217.3 MB/s; peak RSS 415.0 MiB; round-trip PASS (sha256).
- **signal** `ontz-signal-scm2-64m` (in-memory): 56,092,001 B = 6.4942 bits/sample (0.8118 B/sample); 6.25% below VBZ (59,830,803 B); 1T enc 25.9 / dec 183.6 MB/s; 4T enc 25.9 / dec 183.6 MB/s; peak RSS 208.3 MiB; round-trip PASS (sha256).
- **signal** `ontz-signal-scm2-v6-64m` (in-memory): 56,092,001 B = 6.4942 bits/sample (0.8118 B/sample); 6.25% below VBZ (59,830,803 B); 1T enc — / dec 203.0 MB/s; peak RSS —; round-trip PASS (sha256).
- **signal** `ontz-signal-scm3-64m` (in-memory): 56,092,001 B = 6.4942 bits/sample (0.8118 B/sample); 6.25% below VBZ (59,830,803 B); 1T enc — / dec 185.0 MB/s; peak RSS —; round-trip PASS (sha256).
- **signal** `ontzip-signal-max-64m-bench` (native): 56,113,986 B = 6.4968 bits/sample (0.8121 B/sample); 6.21% below VBZ (59,830,803 B); 1T enc 61.2 / dec 60.2 MB/s; 4T enc 120.5 / dec 116.3 MB/s; peak RSS 740.9 MiB; round-trip PASS (reported).
- **signal** `ontzip-signal-max-64m-stream` (stream): 56,113,986 B = 6.4968 bits/sample (0.8121 B/sample); 6.21% below VBZ (59,830,803 B); 1T enc 60.9 / dec 62.3 MB/s; 4T enc 61.1 / dec 64.3 MB/s; peak RSS 198.4 MiB; round-trip PASS (sha256).
- **signal** `ontzip-signal-max-32m-bench` (native): 56,206,151 B = 6.5075 bits/sample (0.8134 B/sample); 6.06% below VBZ (59,830,803 B); 1T enc 61.0 / dec 59.9 MB/s; 4T enc 233.0 / dec 223.9 MB/s; peak RSS 813.2 MiB; round-trip PASS (reported).
- **signal** `ontzip-signal-max-32m-stream` (stream): 56,206,151 B = 6.5075 bits/sample (0.8134 B/sample); 6.06% below VBZ (59,830,803 B); 1T enc 60.6 / dec 57.3 MB/s; 4T enc 60.0 / dec 58.0 MB/s; peak RSS 121.9 MiB; round-trip PASS (sha256).
- **signal** `ontzip-signal-max-8m-bench` (native): 56,273,581 B = 6.5153 bits/sample (0.8144 B/sample); 5.95% below VBZ (59,830,803 B); 1T enc 87.8 / dec 92.0 MB/s; 4T enc 312.3 / dec 350.9 MB/s; peak RSS 684.1 MiB; round-trip PASS (reported).
- **signal** `ontzip-signal-max-8m-stream` (stream): 56,273,581 B = 6.5153 bits/sample (0.8144 B/sample); 5.95% below VBZ (59,830,803 B); 1T enc 86.9 / dec 93.8 MB/s; 8T enc 164.4 / dec 159.1 MB/s; peak RSS 35.7 MiB; round-trip PASS (sha256).
- **signal** `ontz-signal-scm3-8m` (in-memory): 56,307,718 B = 6.5192 bits/sample (0.8149 B/sample); 5.89% below VBZ (59,830,803 B); 1T enc — / dec 166.0 MB/s; peak RSS —; round-trip PASS (sha256).
- **signal** `ontz-signal-scm2-v6-8m` (in-memory): 56,559,437 B = 6.5484 bits/sample (0.8185 B/sample); 5.47% below VBZ (59,830,803 B); 1T enc — / dec 150.0 MB/s; 4T enc — / dec 150.0 MB/s; peak RSS —; round-trip PASS (sha256).
- **signal** `ontzip-auto-8m-bench` (native): 56,818,260 B = 6.5783 bits/sample (0.8223 B/sample); 5.04% below VBZ (59,830,803 B); 1T enc 190.7 / dec 474.4 MB/s; 4T enc 731.3 / dec 1,601.2 MB/s; peak RSS 663.0 MiB; round-trip PASS (reported).
- **signal** `ontzip-auto-8m-stream` (stream): 56,818,260 B = 6.5783 bits/sample (0.8223 B/sample); 5.04% below VBZ (59,830,803 B); 1T enc 183.1 / dec 514.1 MB/s; 8T enc 338.7 / dec 935.0 MB/s; peak RSS 28.1 MiB; round-trip PASS (sha256).
- **signal** `ontzip-signal-speed-bench` (native): 57,364,988 B = 6.6416 bits/sample (0.8302 B/sample); 4.12% below VBZ (59,830,803 B); 1T enc 220.0 / dec 584.6 MB/s; 8T enc 1,370.0 / dec 2,634.1 MB/s; peak RSS 737.3 MiB; round-trip PASS (reported).
- **signal** `ontzip-signal-speed-stream-2m` (stream): 57,484,252 B = 6.6554 bits/sample (0.8319 B/sample); 3.92% below VBZ (59,830,803 B); 1T enc 215.7 / dec 679.5 MB/s; 8T enc 933.7 / dec 3,024.9 MB/s; peak RSS 17.1 MiB; round-trip PASS (sha256).
- **signal** `ontzip-signal-speed-stream-1m` (stream): 57,607,106 B = 6.6697 bits/sample (0.8337 B/sample); 3.72% below VBZ (59,830,803 B); 1T enc 212.4 / dec 694.0 MB/s; 8T enc 899.9 / dec 3,276.7 MB/s; peak RSS 12.4 MiB; round-trip PASS (sha256).
- **signal** `ontzip-signal-rice-8m-bench` (native): 58,399,679 B = 6.7614 bits/sample (0.8452 B/sample); 2.39% below VBZ (59,830,803 B); 1T enc 146.9 / dec 256.9 MB/s; 4T enc 564.1 / dec 950.6 MB/s; peak RSS 695.0 MiB; round-trip PASS (reported).
- **signal** `ontzip-signal-rice-8m-stream` (stream): 58,399,679 B = 6.7614 bits/sample (0.8452 B/sample); 2.39% below VBZ (59,830,803 B); 1T enc 144.6 / dec 271.7 MB/s; 8T enc 270.6 / dec 495.7 MB/s; peak RSS 28.0 MiB; round-trip PASS (sha256).
- **fastq** `r3-learned` (in-memory): 77,826,106 B = 5.0613 bits/base; 21.27% below zstd -19 (98,851,859 B); 30.16% below gzip -9 (111,431,629 B); 1T enc 0.4 / dec 0.4 MB/s; peak RSS 661.6 MiB; round-trip PASS (sha256).
- **fastq** `fq-cm` (pipe): 81,940,054 B = 5.3289 bits/base; 17.11% below zstd -19 (98,851,859 B); 26.47% below gzip -9 (111,431,629 B); 1T enc 3.5 / dec 3.3 MB/s; peak RSS 1.21 GiB; round-trip PASS (sha256).
- **fastq** `ontzip-fastq-64m-fqz4-bench` (native): 82,311,743 B = 5.3531 bits/base; 16.73% below zstd -19 (98,851,859 B); 26.13% below gzip -9 (111,431,629 B); 1T enc 3.3 / dec 2.9 MB/s; 4T enc 3.3 / dec 2.9 MB/s; peak RSS —; round-trip PASS (sha256).
- **fastq** `ontzip-fastq-32m-fqz4-bench` (native): 82,764,716 B = 5.3825 bits/base; 16.27% below zstd -19 (98,851,859 B); 25.73% below gzip -9 (111,431,629 B); 1T enc 2.6 / dec 2.1 MB/s; peak RSS —; round-trip PASS (reported).
- **fastq** `ontzip-fastq-16m-fqz4-bench` (native): 83,059,897 B = 5.4017 bits/base; 15.98% below zstd -19 (98,851,859 B); 25.46% below gzip -9 (111,431,629 B); 1T enc 1.4 / dec 2.4 MB/s; 4T enc 5.1 / dec 4.0 MB/s; peak RSS 3.03 GiB; round-trip PASS (reported).
- **fastq** `ontz-fqz4v2-single` (in-memory): 84,033,924 B = 5.4651 bits/base; 14.99% below zstd -19 (98,851,859 B); 24.59% below gzip -9 (111,431,629 B); 1T enc 28.2 / dec 99.0 MB/s; peak RSS 650.0 MiB; round-trip PASS (sha256).
- **fastq** `ontz-table-fqz4` (in-memory): 84,034,202 B = 5.4651 bits/base; 14.99% below zstd -19 (98,851,859 B); 24.59% below gzip -9 (111,431,629 B); 1T enc — / dec — MB/s; peak RSS —; round-trip PASS (sha256).
- **fastq** `fq-overlap-stream` (pipe): 84,083,779 B = 5.4683 bits/base; 14.94% below zstd -19 (98,851,859 B); 24.54% below gzip -9 (111,431,629 B); 1T enc 48.7 / dec 52.0 MB/s; peak RSS 1.25 GiB; round-trip PASS (sha256).
- **fastq** `fq-overlap-bench` (native): 84,083,779 B = 5.4683 bits/base; 14.94% below zstd -19 (98,851,859 B); 24.54% below gzip -9 (111,431,629 B); 1T enc 49.6 / dec 54.5 MB/s; peak RSS 1.48 GiB; round-trip PASS (reported).
- **fastq** `ontzip-fastq-64m-fqz3-bench` (native): 85,036,759 B = 5.5303 bits/base; 13.98% below zstd -19 (98,851,859 B); 23.69% below gzip -9 (111,431,629 B); 1T enc 40.4 / dec 47.4 MB/s; 4T enc 120.0 / dec 189.9 MB/s; peak RSS 2.34 GiB; round-trip PASS (reported).
- **fastq** `fq-compete-stream` (pipe): 85,225,679 B = 5.5426 bits/base; 13.78% below zstd -19 (98,851,859 B); 23.52% below gzip -9 (111,431,629 B); 1T enc 109.2 / dec 189.0 MB/s; peak RSS 1.17 GiB; round-trip PASS (sha256).
- **fastq** `fq-compete-bench` (native): 85,225,679 B = 5.5426 bits/base; 13.78% below zstd -19 (98,851,859 B); 23.52% below gzip -9 (111,431,629 B); 1T enc 111.3 / dec 215.6 MB/s; peak RSS 1.40 GiB; round-trip PASS (reported).
- **fastq** `ontz-table-pqt1` (in-memory): 85,824,761 B = 5.5815 bits/base; 13.18% below zstd -19 (98,851,859 B); 22.98% below gzip -9 (111,431,629 B); 1T enc — / dec — MB/s; peak RSS —; round-trip PASS (sha256).
- **fastq** `ontzip-fastq-16m-fqz3-bench` (native): 86,521,250 B = 5.6268 bits/base; 12.47% below zstd -19 (98,851,859 B); 22.35% below gzip -9 (111,431,629 B); 1T enc 44.5 / dec 67.7 MB/s; 4T enc 127.5 / dec 227.0 MB/s; peak RSS 1.70 GiB; round-trip PASS (reported).
- **fastq** `ontzip-fastq-16m-fqz3-stream` (stream): 86,521,250 B = 5.6268 bits/base; 12.47% below zstd -19 (98,851,859 B); 22.35% below gzip -9 (111,431,629 B); 1T enc 43.7 / dec 67.9 MB/s; 8T enc 40.5 / dec 65.8 MB/s; peak RSS 261.4 MiB; round-trip PASS (sha256).
- **fastq** `ontz-fqz4v2-seq-32m` (in-memory): 86,705,711 B = 5.6388 bits/base; 12.29% below zstd -19 (98,851,859 B); 22.19% below gzip -9 (111,431,629 B); 1T enc — / dec 109.6 MB/s; peak RSS —; round-trip PASS (sha256).
- **fastq** `ontz-fqz4v2-32m` (in-memory): 86,705,712 B = 5.6388 bits/base; 12.29% below zstd -19 (98,851,859 B); 22.19% below gzip -9 (111,431,629 B); 1T enc 29.8 / dec 102.1 MB/s; peak RSS 243.4 MiB; round-trip PASS (sha256).
- **fastq** `ontz-fastq-ref` (in-memory): 87,195,811 B = 5.6707 bits/base; 11.79% below zstd -19 (98,851,859 B); 21.75% below gzip -9 (111,431,629 B); 1T enc 86.9 / dec 1,172.2 MB/s; 4T enc 86.9 / dec 1,172.2 MB/s; peak RSS 1.39 GiB; round-trip PASS (sha256).
- **fastq** `ontzip-fastq-8m-bench` (native): 87,700,166 B = 5.7035 bits/base; 11.28% below zstd -19 (98,851,859 B); 21.30% below gzip -9 (111,431,629 B); 1T enc 161.8 / dec 387.0 MB/s; 4T enc 586.0 / dec 1,280.8 MB/s; peak RSS 1.23 GiB; round-trip PASS (reported).
- **fastq** `ontzip-fastq-8m-stream` (stream): 87,700,166 B = 5.7035 bits/base; 11.28% below zstd -19 (98,851,859 B); 21.30% below gzip -9 (111,431,629 B); 1T enc 157.4 / dec 424.1 MB/s; 8T enc 290.9 / dec 773.4 MB/s; peak RSS 26.5 MiB; round-trip PASS (sha256).

## Phase 1 lock-in (2026-12-25, build 22:19; superseded by current signal build)

| Result | Bytes | bits/unit | vs baseline | 1T enc/dec MB/s | 4T enc/dec MB/s | RSS | Round-trip |
|---|---:|---|---|---|---|---|---|
| Signal streaming (build 22:19) | 57,007,237 | 6.6002 bits/sample | 4.72% below VBZ | 110.7 / 139.2 | 414.6 / 493.0 | pipe enc 42.4 MB | PASS |
| FASTQ A (`fq-columnar`) | 86,179,820 | 5.6046 bits/base | 12.8% below zstd -19 | enc 156.6–167.5 / dec 373.5–389.0 | — | 800 MB in-memory bench | PASS |

## Baseline verification (reference vs measured)

| Corpus | Codec | Reference bytes | Measured bytes | Delta | Status | Ref enc s | Measured enc wall s | Measured enc CPU s | Ref RSS | Measured RSS | Load avg (start → end) |
|---|---|---:|---:|---:|---|---:|---:|---:|---:|---:|---|
| signal | vbz | 59,830,803 | 59,830,803 | +0 | MATCH | — | 0.14 | 0.13 | — | 511.3 MiB | 10.4 → 10.4 |
| fastq | zstd-1 | 117,798,039 | 117,798,039 | +0 | MATCH | 0.4 | 0.44 | 0.49 | — | 13.0 MiB | 10.4 → 10.4 |
| fastq | zstd-3 | 113,685,781 | 113,685,781 | +0 | MATCH | 0.9 | 0.99 | 1.01 | — | 43.1 MiB | 10.4 → 10.3 |
| fastq | zstd-19 | 98,851,859 | 98,851,859 | +0 | MATCH | 142.4 | 261.67 | 214.45 | 235.3 MiB | 220.3 MiB | 30.1 → 21.0 |
| fastq | zstd-22 | 96,890,094 | 96,890,094 | +0 | MATCH | 244.0 | 289.97 | 274.80 | 1.01 GB | 944.8 MiB | 24.5 → 9.1 |
| fastq | gzip-9 | 111,431,629 | 111,431,629 | +0 | MATCH | 47.4 | 61.96 | 53.72 | 1.5 MiB | 1.4 MiB | 10.3 → 14.7 |
| fastq | columnar-zstd-19 | 94,117,881 | 94,117,881 | +0 | MATCH | — | 191.49 | 187.92 | — | 235.0 MiB | 12.9 → 9.6 |
| fastq_zymo | colord-ont-lossless | 183,765,606 | 183,765,606 | +0 | MATCH | — | 104.62 | 171.95 | — | 462.4 MiB | 20.9 → 19.1 |
| fastq_zymo | spring-long-lossless | 207,489,536 | 207,489,536 | +0 | MATCH | — | 41.95 | 39.87 | — | 440.0 MiB | 10.8 → 20.9 |
| fastq_zymo | zstd-22 | 209,193,546 | 209,193,546 | +0 | MATCH | — | 916.57 | 798.82 | — | 1.39 GiB | 11.6 → 10.2 |
| fastq_zymo | gzip-9 | 273,403,797 | 273,403,797 | +0 | MATCH | — | 47.07 | 44.18 | — | 1.4 MiB | 14.8 → 12.4 |
| fastq_zymo | bgzf-9 | 282,121,447 | 282,121,447 | +0 | MATCH | — | 52.82 | 51.58 | — | 7.9 MiB | 12.4 → 10.8 |
| fastq_16s | colord-ont-lossless | 310,677,652 | 310,677,652 | +0 | MATCH | — | 49.98 | 175.05 | — | 1.92 GiB | 6.7 → 6.6 |
| fastq_16s | spring-long-lossless | 348,765,696 | 348,765,696 | +0 | MATCH | — | 60.57 | 60.23 | — | 720.3 MiB | 12.4 → 6.7 |
| fastq_16s | zstd-22 | 357,919,190 | 357,919,190 | +0 | MATCH | — | 1,493.41 | 1,364.84 | — | 1.51 GiB | 11.6 → 6.3 |
| fastq_16s | bgzf-9 | 492,040,937 | 492,040,937 | +0 | MATCH | — | 83.34 | 79.95 | — | 7.6 MiB | 14.6 → 12.4 |
| fastq_16s | gzip-9 | 503,139,806 | 503,139,806 | +0 | MATCH | — | 144.60 | 140.05 | — | 1.4 MiB | 9.8 → 14.6 |
| bam_tumor | bam-orig | 207,601,904 | 207,601,904 | +0 | MATCH | — | — | — | — | — | 8.8 → 8.8 |
| bam_tumor | bam-bgzf | 207,540,478 | 207,540,478 | +0 | MATCH | — | 4.77 | 4.65 | — | 8.6 MiB | 8.8 → 8.7 |
| bam_tumor | bam-bgzf9 | 197,811,852 | 197,811,852 | +0 | MATCH | — | 18.82 | 18.48 | — | 8.5 MiB | 8.7 → 8.9 |
| bam_tumor | bam-cram31 | 110,211,169 | 110,211,169 | +0 | MATCH | — | 2.91 | 2.79 | — | 406.4 MiB | 8.9 → 9.2 |
| bam_tumor | bam-cram31-l9 | 109,816,467 | 109,816,467 | +0 | MATCH | — | 6.06 | 5.79 | — | 404.9 MiB | 9.2 → 9.3 |
| bam_normal | bam-orig | 90,012,452 | 90,012,452 | +0 | MATCH | — | — | — | — | — | 9.3 → 9.3 |
| bam_normal | bam-bgzf | 90,013,463 | 90,013,463 | +0 | MATCH | — | 2.02 | 1.99 | — | 10.0 MiB | 9.3 → 9.8 |
| bam_normal | bam-bgzf9 | 85,915,615 | 85,915,615 | +0 | MATCH | — | 7.85 | 7.74 | — | 9.4 MiB | 9.8 → 9.5 |
| bam_normal | bam-cram31 | 48,205,626 | 48,205,626 | +0 | MATCH | — | 1.11 | 1.08 | — | 262.4 MiB | 9.5 → 9.5 |
| bam_normal | bam-cram31-l9 | 48,047,252 | 48,047,252 | +0 | MATCH | — | 2.19 | 2.17 | — | 266.3 MiB | 9.5 → 9.5 |
| bam_demo | bam-orig | 69,977,139 | 69,977,139 | +0 | MATCH | — | — | — | — | — | 9.5 → 9.5 |
| bam_demo | bam-bgzf | 69,978,547 | 69,978,547 | +0 | MATCH | — | 1.50 | 1.48 | — | 10.6 MiB | 9.5 → 9.4 |
| bam_demo | bam-bgzf9 | 66,487,515 | 66,487,515 | +0 | MATCH | — | 6.41 | 6.31 | — | 10.4 MiB | 9.4 → 9.6 |
| bam_demo | bam-cram31 | 53,936,768 | 53,936,768 | +0 | MATCH | — | 1.21 | 1.17 | — | 381.2 MiB | 9.6 → 9.7 |
| bam_demo | bam-cram31-l9 | 53,724,957 | 53,724,957 | +0 | MATCH | — | 2.27 | 2.25 | — | 389.9 MiB | 9.7 → 9.7 |
| pod5_plasmid | vbz | 553,997,927 | 553,997,927 | +0 | MATCH | — | 2.38 | 2.34 | — | 2.81 GiB | 10.1 → 10.1 |
| pod5_plasmid | flac-8 | 553,602,435 | 553,602,435 | +0 | MATCH | — | 14.46 | 12.14 | — | 2.7 MiB | 10.1 → 10.2 |
| pod5_plasmid | zstd-22 | 608,477,607 | 608,477,607 | +0 | MATCH | — | 1,398.90 | 1,275.34 | — | 2.00 GiB | 11.6 → 10.1 |
| pod5_chrom | vbz | 244,780,185 | 244,780,185 | +0 | MATCH | — | 1.15 | 1.13 | — | 1.00 GiB | 10.2 → 10.2 |
| pod5_chrom | flac-8 | 242,558,776 | 242,558,776 | +0 | MATCH | — | 7.32 | 6.28 | — | 2.6 MiB | 10.2 → 10.3 |
| pod5_chrom | zstd-22 | 288,690,528 | 288,690,528 | +0 | MATCH | — | 834.78 | 716.59 | — | 1.30 GiB | 11.6 → 12.1 |

Columnar zstd -19 breakdown (headers/sequences/qualities concatenated with newlines):

| Column | Reference bytes | Measured bytes | Delta |
|---|---:|---:|---:|
| seq | 28,704,894 | 28,704,894 | +0 |
| qual | 65,304,597 | 65,304,597 | +0 |
| hdr | 108,390 | 108,390 | +0 |

## Signal baselines

| Codec | Bytes | B/sample | bits/sample | Ratio | Enc MB/s 1T | Dec MB/s 1T | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| vbz | 59,830,803 | 0.8659 | 6.927 | 2.31x | 1,023.2 | 1,119.5 | — | — | 511.3 MiB | 10.4 → 10.4 | PASS (sha256) | 0.14 / 0.12 |

## FASTQ baselines

| Codec | Bytes | Ratio | bits/base | Enc MB/s 1T | Dec MB/s 1T | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| columnar-zstd-19 | 94,117,881 | 2.62x | 6.121 | 1.3 | 769.4 | 4.1 | 786.1 | 235.0 MiB | 12.9 → 9.6 | PASS (sha256) | 191.49 / 0.32 |
| zstd-22 | 96,890,094 | 2.55x | 6.301 | 0.9 | 679.5 | 0.8 | — | 944.8 MiB | 24.5 → 9.1 | PASS (sha256) | 289.97 / 0.36 |
| zstd-19 | 98,851,859 | 2.50x | 6.429 | 0.9 | 420.7 | 4.1 | — | 220.3 MiB | 30.1 → 21.0 | PASS (sha256) | 261.67 / 0.59 |
| gzip-9 | 111,431,629 | 2.21x | 7.247 | 4.0 | 286.0 | — | — | 1.4 MiB | 10.3 → 14.7 | PASS (sha256) | 61.96 / 0.86 |
| zstd-3 | 113,685,781 | 2.17x | 7.393 | 250.0 | 978.9 | 731.2 | — | 43.1 MiB | 10.4 → 10.3 | PASS (sha256) | 0.99 / 0.25 |
| zstd-1 | 117,798,039 | 2.09x | 7.661 | 556.1 | 1,168.3 | 1,099.8 | — | 13.0 MiB | 10.4 → 10.4 | PASS (sha256) | 0.44 / 0.21 |

## Specialized baselines — signal (raw int16 samples)

| Codec | Threads | Bytes | B/sample | bits/sample | Ratio | Enc MB/s ST | Dec MB/s ST | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| flac-8 | 1T | 59,259,707 | 0.8576 | 6.861 | 2.33x | 31.4 | 185.4 | — | — | 2.7 MiB | 44.4 → 45.1 | PASS (sha256) | 4.40 / 0.75 |
| zstd-22 | 1T | 71,042,005 | 1.0281 | 8.225 | 1.95x | 0.2 | 445.7 | — | — | 840.6 MiB | 141.9 → 57.5 | PASS (sha256) | 739.57 / 0.31 |
| zstd-19 | 1T | 72,118,275 | 1.0437 | 8.350 | 1.92x | 1.2 | 693.5 | — | — | 224.3 MiB | 31.1 → 29.2 | PASS (sha256) | 115.07 / 0.20 |
| zstd-3 | 1T | 81,450,369 | 1.1788 | 9.430 | 1.70x | 53.6 | 331.7 | — | — | 45.2 MiB | 39.5 → 38.7 | PASS (sha256) | 2.58 / 0.42 |
| bgzf-9 | 1T | 84,730,503 | 1.2262 | 9.810 | 1.63x | 7.3 | 247.3 | — | — | 7.6 MiB | 45.1 → 41.7 | PASS (sha256) | 18.87 / 0.56 |
| gzip-9 | 1T | 85,876,641 | 1.2428 | 9.943 | 1.61x | 6.6 | 234.4 | — | — | 1.4 MiB | 41.7 → 39.5 | PASS (sha256) | 20.89 / 0.59 |

## Specialized baselines — FASTQ

| Codec | Threads | Bytes | Ratio | bits/base | Enc MB/s ST | Dec MB/s ST | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| spring-long-lossless | 1T | 85,078,528 | 2.90x | 5.533 | 3.3 | 4.2 | — | — | 591.2 MiB | 138.1 → 70.3 | PASS (sha256) | 74.24 / 59.09 |
| colord-ont-lossless | 4T / 8T | 90,024,198 | 2.74x | 5.855 | 0.6 | 3.1 | 1.0 | 5.4 | 347.6 MiB | 130.8 → 287.6 | PASS (sha256) | 419.95 / 78.75 |
| bgzf-9 | 1T | 101,482,702 | 2.43x | 6.600 | 11.8 | 462.4 | — | — | 8.4 MiB | 41.9 → 31.1 | PASS (sha256) | 20.98 / 0.53 |

- **Strongest specialized FASTQ baseline:** SPRING 85,078,528 B (5.5330 bits/base, 2.90x). ONTZ default 8M FQZ1 87,700,166 B is +3.1% vs SPRING (but 424 MB/s / 26.5 MiB RSS); FQZ4 (cm) 81,940,062 B CLI (fq-cm experiment 81,940,054 B) is -3.7% vs SPRING; FQZ3 single-block 84,083,787 B CLI (fq-overlap experiment 84,083,779 B) is -1.2% vs SPRING.

## Wave 2 — FASTQ baselines (Zymo gut 200k, 16S amplicon)

### Zymo gut mock (`corpora/wave2/zymo_gut_200k.fastq.gz`)

| Codec | Threads | Bytes | Ratio | bits/base | Enc MB/s ST | Dec MB/s ST | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| colord-ont-lossless | 4T / 4T | 183,765,606 | 3.87x | 4.627 | 6.8 | 20.3 | 6.8 | 20.3 | 462.4 MiB | 20.9 → 19.1 | PASS (sha256) | 104.62 / 35.10 |
| spring-long-lossless | 1T | 207,489,536 | 3.43x | 5.225 | 17.0 | 10.8 | — | — | 440.0 MiB | 10.8 → 20.9 | FAIL | 41.95 / 65.95 |
| zstd-22 | 1T | 209,193,546 | 3.40x | 5.268 | 0.8 | 890.9 | — | — | 1.39 GiB | 11.6 → 10.2 | PASS (sha256) | 916.57 / 0.80 |
| gzip-9 | 1T | 273,403,797 | 2.60x | 6.885 | 15.1 | 736.2 | — | — | 1.4 MiB | 14.8 → 12.4 | PASS (sha256) | 47.07 / 0.97 |
| bgzf-9 | 1T | 282,121,447 | 2.52x | 7.104 | 13.5 | 805.1 | — | — | 7.9 MiB | 12.4 → 10.8 | PASS (sha256) | 52.82 / 0.88 |

### 16S amplicon (`corpora/wave2/bact_16s_barcode05.fastq`)

| Codec | Threads | Bytes | Ratio | bits/base | Enc MB/s ST | Dec MB/s ST | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| colord-ont-lossless | 4T / 4T | 310,677,652 | 3.35x | 4.849 | 20.8 | 39.5 | 20.8 | 39.5 | 1.92 GiB | 6.7 → 6.6 | PASS (sha256) | 49.98 / 26.28 |
| spring-long-lossless | 1T | 348,765,696 | 2.98x | 5.443 | 17.2 | 12.9 | — | — | 720.3 MiB | 12.4 → 6.7 | PASS (sha256) | 60.57 / 80.30 |
| zstd-22 | 1T | 357,919,190 | 2.90x | 5.586 | 0.7 | 836.4 | — | — | 1.51 GiB | 11.6 → 6.3 | PASS (sha256) | 1493.41 / 1.24 |
| bgzf-9 | 1T | 492,040,937 | 2.11x | 7.679 | 12.5 | 680.8 | — | — | 7.6 MiB | 14.6 → 12.4 | PASS (sha256) | 83.34 / 1.53 |
| gzip-9 | 1T | 503,139,806 | 2.07x | 7.852 | 7.2 | 361.5 | — | — | 1.4 MiB | 9.8 → 14.6 | PASS (sha256) | 144.60 / 2.87 |

## Wave 2 — aligned BAM / CRAM v3.1 baselines (samtools 1.25)

### demo_tumor.bam (chr20, 14,990 records, 224,493,646 bases)

| Codec | Threads | Bytes | Ratio | bits/base | Enc MB/s ST | Dec MB/s ST | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| bam-cram31-l9 | 1T | 109,816,467 | 1.89x | 3.913 | 34.3 | 144.2 | — | — | 404.9 MiB | 9.2 → 9.3 | PASS (sha256) | 6.06 / 1.44 |
| bam-cram31 | 1T | 110,211,169 | 1.88x | 3.927 | 71.3 | 174.7 | — | — | 406.4 MiB | 8.9 → 9.2 | PASS (sha256) | 2.91 / 1.19 |
| bam-bgzf9 | 1T | 197,811,852 | 1.05x | 7.049 | 11.0 | 194.9 | — | — | 8.5 MiB | 8.7 → 8.9 | PASS (sha256) | 18.82 / 1.07 |
| bam-bgzf | 1T | 207,540,478 | 1.00x | 7.396 | 43.6 | 196.9 | — | — | 8.6 MiB | 8.8 → 8.7 | PASS (sha256) | 4.77 / 1.05 |
| bam-orig | 1T | 207,601,904 | 1.00x | 7.398 | — | — | — | — | — | 8.8 → 8.8 | PASS (sha256) | — |

### demo_normal.bam (chr20, 7,642 records, 97,084,654 bases)

| Codec | Threads | Bytes | Ratio | bits/base | Enc MB/s ST | Dec MB/s ST | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| bam-cram31-l9 | 1T | 48,047,252 | 1.87x | 3.959 | 41.2 | 186.9 | — | — | 266.3 MiB | 9.5 → 9.5 | PASS (sha256) | 2.19 / 0.48 |
| bam-cram31 | 1T | 48,205,626 | 1.87x | 3.972 | 80.8 | 179.7 | — | — | 262.4 MiB | 9.5 → 9.5 | PASS (sha256) | 1.11 / 0.50 |
| bam-bgzf9 | 1T | 85,915,615 | 1.05x | 7.080 | 11.5 | 196.3 | — | — | 9.4 MiB | 9.8 → 9.5 | PASS (sha256) | 7.85 / 0.46 |
| bam-orig | 1T | 90,012,452 | 1.00x | 7.417 | — | — | — | — | — | 9.3 → 9.3 | PASS (sha256) | — |
| bam-bgzf | 1T | 90,013,463 | 1.00x | 7.417 | 44.5 | 176.6 | — | — | 10.0 MiB | 9.3 → 9.8 | PASS (sha256) | 2.02 / 0.51 |

### demo.bam (chr6/chr20/chrM, 6,632 records, 71,428,107 bases)

| Codec | Threads | Bytes | Ratio | bits/base | Enc MB/s ST | Dec MB/s ST | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| bam-cram31-l9 | 1T | 53,724,957 | 1.30x | 6.017 | 30.8 | 144.7 | — | — | 389.9 MiB | 9.7 → 9.7 | PASS (sha256) | 2.27 / 0.48 |
| bam-cram31 | 1T | 53,936,768 | 1.30x | 6.041 | 57.8 | 141.4 | — | — | 381.2 MiB | 9.6 → 9.7 | PASS (sha256) | 1.21 / 0.49 |
| bam-bgzf9 | 1T | 66,487,515 | 1.05x | 7.447 | 10.9 | 139.7 | — | — | 10.4 MiB | 9.4 → 9.6 | PASS (sha256) | 6.41 / 0.50 |
| bam-orig | 1T | 69,977,139 | 1.00x | 7.837 | — | — | — | — | — | 9.5 → 9.5 | PASS (sha256) | — |
| bam-bgzf | 1T | 69,978,547 | 1.00x | 7.838 | 46.6 | 185.9 | — | — | 10.6 MiB | 9.5 → 9.4 | PASS (sha256) | 1.50 / 0.38 |

## Wave 2 — POD5 signal baselines (VBZ, FLAC -8, zstd -22 raw int16)

### plasmid_556.pod5 (208 reads, 654,130,945 samples, 1,308,261,890 raw int16 bytes)

| Codec | Threads | Bytes | B/sample | bits/sample | Ratio | Enc MB/s ST | Dec MB/s ST | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| flac-8 | 1T | 553,602,435 | 0.8463 | 6.771 | 2.36x | 90.4 | 272.1 | — | — | 2.7 MiB | 10.1 → 10.2 | PASS (sha256) | 14.46 / 4.81 |
| vbz | 1T | 553,997,927 | 0.8469 | 6.775 | 2.36x | 549.3 | 547.4 | — | — | 2.81 GiB | 10.1 → 10.1 | PASS (sha256) | 2.38 / 2.39 |
| zstd-22 | 1T | 608,477,607 | 0.9302 | 7.442 | 2.15x | 0.9 | 484.2 | — | — | 2.00 GiB | 11.6 → 10.1 | PASS (sha256) | 1398.90 / 2.70 |

### chrom_acc_576.pod5 (966 reads, 282,753,070 samples, 565,506,140 raw int16 bytes)

| Codec | Threads | Bytes | B/sample | bits/sample | Ratio | Enc MB/s ST | Dec MB/s ST | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| flac-8 | 1T | 242,558,776 | 0.8578 | 6.863 | 2.33x | 77.3 | 272.8 | — | — | 2.6 MiB | 10.2 → 10.3 | PASS (sha256) | 7.32 / 2.07 |
| vbz | 1T | 244,780,185 | 0.8657 | 6.926 | 2.31x | 492.2 | 521.1 | — | — | 1.00 GiB | 10.2 → 10.2 | PASS (sha256) | 1.15 / 1.09 |
| zstd-22 | 1T | 288,690,528 | 1.0210 | 8.168 | 1.96x | 0.7 | 617.4 | — | — | 1.30 GiB | 11.6 → 12.1 | PASS (sha256) | 834.78 / 0.92 |

## Wave 2 — Parquet+zstd and VCF add-on baselines

| Corpus | Codec | Bytes | bits/unit | Ratio | Write s | Peak RSS | Round-trip | Note |
|---|---|---:|---:|---:|---:|---:|---|---|
| bam_tumor | parquet-snappy-r4 | 318,240,290 | 11.341 | 0.65x | 1.94 | 472.2 MiB | PASS (sha256) | R4 tuned writer Parquet snappy (worse than original BAM) |
| bam_tumor | parquet-zstd-default | 176,376,081 | 6.285 | 1.18x | 2.29 | 982.6 MiB | PASS (sha256) | pyarrow 22.0.0 Parquet SAM columns (qname..aux), zstd default (level 1), dict on; round-trip SHA-256 match |
| bam_tumor | parquet-zstd-default-nodict | 176,340,029 | 6.284 | 1.18x | 2.98 | 982.6 MiB | PASS (sha256) | pyarrow 22.0.0 Parquet SAM columns, zstd default (L1), dict on qname/rname/cigar/rnext/aux only |
| bam_tumor | parquet-zstd-l19 | 130,075,867 | 4.635 | 1.60x | 311.98 | 982.6 MiB | PASS (sha256) | pyarrow 22.0.0 Parquet SAM columns (qname..aux), zstd L19, dict on; round-trip SHA-256 match |
| bam_tumor | parquet-zstd-l3 | 156,880,220 | 5.591 | 1.32x | 1.63 | 982.6 MiB | PASS (sha256) | pyarrow 22.0.0 Parquet SAM columns, explicit zstd L3, dict on; round-trip SHA-256 match |
| bam_tumor | parquet-zstd-l3-r4 | 156,851,031 | 5.590 | 1.32x | 2.42 | 468.8 MiB | PASS (sha256) | R4 tuned writer Parquet zstd L3 (2.42 s, 469 MB RSS); round-trip SHA-256 match |
| bam_tumor | parquet-zstd-l9-r4 | 157,763,144 | 5.622 | 1.32x | 9.07 | 480.7 MiB | PASS (sha256) | R4 tuned writer Parquet zstd L9 (non-monotonic: larger than L3; 9.07 s) |
| bam_tumor | vcf-bgzf9 | 26,344 | 60.370 | 7880.42x | 0.02 | 53.2 MiB | not reported | lossy variant summary: 3,491 SNPs from demo_tumor.bam+chr20.fna; bgzip -l 9; not a lossless format |
| bam_tumor | vcf-gzip9 | 28,879 | 66.179 | 7188.68x | 0.02 | 53.2 MiB | not reported | lossy variant summary: 3,491 SNPs from demo_tumor.bam+chr20.fna; gzip -9; not a lossless format |
| fastq | parquet-zstd-default | 114,635,137 | 7.455 | 2.15x | 0.41 | 851.7 MiB | PASS (sha256) | pyarrow 22.0.0 Parquet name/seq/qual, zstd default (level 1), dict on; round-trip SHA-256 match |
| fastq | parquet-zstd-default-nodict | 114,638,640 | 7.455 | 2.15x | 2.10 | 851.7 MiB | PASS (sha256) | pyarrow 22.0.0 Parquet name/seq/qual, zstd default (L1), dict on name only |
| fastq | parquet-zstd-l19 | 94,730,482 | 6.161 | 2.60x | 176.40 | 851.7 MiB | PASS (sha256) | pyarrow 22.0.0 Parquet name/seq/qual, zstd L19, dict on; round-trip SHA-256 match |
| fastq | parquet-zstd-l19-nodict | 94,844,119 | 6.168 | 2.60x | 177.00 | 851.7 MiB | PASS (sha256) | pyarrow 22.0.0 Parquet name/seq/qual, zstd L19, dict on name only |
| fastq | parquet-zstd-l3 | 108,567,322 | 7.061 | 2.27x | 1.10 | 851.7 MiB | PASS (sha256) | pyarrow 22.0.0 Parquet name/seq/qual, explicit zstd L3, dict on; round-trip SHA-256 match |
| vcf_giab_happy | bgzf-orig | 102,304,634 | 139.742 | 11.34x | — | — | not reported | BGZF as distributed (102,304,634 B); 5,856,769 records, 1,160,380,574 raw B; lossy vs raw reads |
| vcf_giab_happy | bgzip-l9 | 90,302,885 | 123.348 | 12.85x | — | — | not reported | bgzip -l 9 baseline; lossy vs raw reads |
| vcf_giab_happy | gzip-9 | 92,187,037 | 125.922 | 12.59x | 28.74 | — | not reported | gzip -9 baseline (28.74 s); lossy vs raw reads |
| vcf_giab_happy | ontz-vcf-codec | 28,733,704 | 39.249 | 3.56x | 2.23 | 222.4 MiB | PASS (sha256) | R5 native --codec vcf (VCF1 columnar range coder) on giab_hg001_happy.vcf.gz; 39.248 bits/variant; -71.9% vs BGZF; 4T enc 520.3 / dec 580.2 MB/s; E1 conformance 19/19 PASS |
| vcf_giab_happy | parquet-zstd-l19 | 66,491,104 | 90.823 | 17.45x | 243.30 | — | PASS (sha256) | R5 Parquet zstd L19 tuned on VCF columns (243.3 s); lossy vs raw reads |
| vcf_giab_happy | parquet-zstd-l3 | 99,167,680 | 135.457 | 11.70x | 9.97 | — | PASS (sha256) | R5 Parquet zstd L3 tuned on VCF columns (9.97 s); lossy vs raw reads |
| vcf_giab_happy | zstd-19 | 66,491,739 | 90.824 | 17.45x | 495.11 | 205.8 MiB | not reported | zstd -19 baseline (495.11 s, 205.8 MB RSS); lossy vs raw reads |
| vcf_giab_happy | zstd-22 | 64,257,056 | 87.771 | 18.06x | 1,252.09 | 2.24 GiB | not reported | zstd --ultra -22 baseline (1252.09 s, 2.24 GiB RSS); lossy vs raw reads |
| vcf_happy_r4 | happy-bgzf | 105,660,000 | 139.378 | 11.34x | — | — | not reported | R4 real ONT happy small-variant VCF (6,064,664 records, 1,198,241,194 raw B); BGZF as distributed; lossy vs raw reads |
| vcf_happy_r4 | happy-columnar-v2 | 42,178,484 | 55.638 | 2.51x | 176.68 | 5.83 GiB | PASS (sha256) | R4 columnar VCF prototype v2 zstd L19 rANS DNA; -60.1% vs BGZF; lossy vs raw reads |
| vcf_sv | sniffles2-sv-bgzf | 29,193,537 | 12455.245 | 13.20x | — | — | not reported | R4 real ONT Sniffles2 SV VCF (18,751 records, 385,321,231 raw B); BGZF as distributed; lossy vs raw reads |
| vcf_sv | sniffles2-sv-columnar-v2 | 14,152,349 | 6038.014 | 2.06x | 23.02 | 710.3 MiB | PASS (sha256) | R4 columnar VCF prototype v2 zstd L19 rANS DNA; -51.5% vs BGZF; lossy vs raw reads |

## Wave 2 — ONTZ / experiment results

### fastq_zymo

| Codec | Threads | Bytes | Ratio | bits/base | Enc MB/s ST | Dec MB/s ST | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| ontz-fqz5 | 4T / 4T | 168,120,059 | 4.23x | 4.233 | 4.7 | 5.4 | 4.7 | 5.4 | 1.13 GiB | — | PASS (sha256) | 149.99 / 131.66 |
| ontz-fqz4v2-single | 1T | 173,646,091 | 4.10x | 4.373 | 33.7 | 93.3 | — | — | 1.92 GiB | — | PASS (sha256) | 21.12 / 7.63 |
| ontz-fqz4v2-seq-32m | 1T | 185,447,162 | 3.84x | 4.670 | — | 132.8 | — | — | — | — | PASS (sha256) | — / 5.36 |
| ontz-fqz4v2-32m | 1T | 185,447,570 | 3.84x | 4.670 | 24.9 | 92.2 | — | — | 161.0 MiB | — | PASS (sha256) | 28.59 / 7.72 |

### fastq_16s

| Codec | Threads | Bytes | Ratio | bits/base | Enc MB/s ST | Dec MB/s ST | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| ontz-fqz5 | 4T / 4T | 304,824,907 | 3.41x | 4.757 | 3.9 | 4.0 | 3.9 | 4.0 | 1.40 GiB | — | PASS (sha256) | 268.97 / 262.61 |

### bam_tumor

| Codec | Threads | Bytes | Ratio | bits/base | Enc MB/s ST | Dec MB/s ST | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| ontz-bamz2-ref | 4T / 4T | 96,243,396 | 2.16x | 3.430 | 0.7 | 0.8 | 0.7 | 0.8 | 574.0 MiB | — | PASS (sha256) | 278.58 / 273.04 |
| ontz-bamz-ref | 4T / 4T | 107,038,839 | 1.94x | 3.814 | 44.2 | 54.8 | 44.2 | 54.8 | 622.0 MiB | — | PASS (sha256) | 4.70 / 3.79 |
| ontz-table-bamz-ref | 1T | 107,039,243 | 1.94x | 3.814 | — | — | — | — | — | — | PASS (sha256) | — |
| ontz-bamz-rans-ref | 4T / 4T | 109,754,801 | 1.89x | 3.911 | 81.4 | 309.9 | 81.4 | 309.9 | 792.0 MiB | — | PASS (sha256) | 2.55 / 0.67 |
| ontz-table-pqt1 | 1T | 114,114,912 | 1.82x | 4.067 | — | — | — | — | — | — | PASS (sha256) | — |
| ontz-bamz-noref | 4T / 4T | 114,758,168 | 1.81x | 4.089 | 13.6 | 93.5 | 13.6 | 93.5 | 929.0 MiB | — | PASS (sha256) | 15.25 / 2.22 |
| ontz-table-bamz-noref | 1T | 114,758,573 | 1.81x | 4.090 | — | — | — | — | — | — | PASS (sha256) | — |
| ontz-fastq-ref | 4T / 4T | 117,395,892 | 4.09x | 4.241 | 119.0 | 1,311.2 | 119.0 | 1,311.2 | 2.64 GiB | — | PASS (sha256) | 4.04 / 0.37 |

### bam_normal

| Codec | Threads | Bytes | Ratio | bits/base | Enc MB/s ST | Dec MB/s ST | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| ontz-bamz2-ref | 4T / 4T | 43,297,186 | 2.08x | 3.568 | 0.5 | 0.5 | 0.5 | 0.5 | 408.0 MiB | — | PASS (sha256) | 167.94 / 172.89 |
| ontz-bamz-ref | 4T / 4T | 47,425,190 | 1.90x | 3.908 | 34.1 | 37.7 | 34.1 | 37.7 | 544.0 MiB | — | PASS (sha256) | 2.64 / 2.39 |
| ontz-bamz-rans-ref | 4T / 4T | 48,523,856 | 1.86x | 3.998 | — | — | — | — | — | — | PASS (sha256) | — |
| ontz-fastq-ref | 4T / 4T | 51,050,705 | 4.02x | 4.311 | 124.2 | 1,294.0 | 124.2 | 1,294.0 | 1.30 GiB | — | PASS (sha256) | 1.65 / 0.16 |
| ontz-bamz-noref | 4T / 4T | 51,427,738 | 1.75x | 4.238 | 10.1 | 63.8 | 10.1 | 63.8 | 875.0 MiB | — | PASS (sha256) | 8.90 / 1.41 |
| ontz-bamz-rans-noref | 4T / 4T | 52,358,745 | 1.72x | 4.314 | — | — | — | — | — | — | PASS (sha256) | — |

### bam_demo

| Codec | Threads | Bytes | Ratio | bits/base | Enc MB/s ST | Dec MB/s ST | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| ontz-bamz2-ref | 4T / 4T | 35,435,672 | 1.97x | 3.969 | 0.7 | 0.8 | 0.7 | 0.8 | 1.00 GiB | — | PASS (sha256) | 93.42 / 92.62 |
| ontz-bamz-ref | 4T / 4T | 38,859,980 | 1.80x | 4.352 | 30.8 | 34.0 | 30.8 | 34.0 | 1.12 GiB | — | PASS (sha256) | 2.27 / 2.06 |
| ontz-bamz-noref | 4T / 4T | 39,407,476 | 1.78x | 4.414 | 17.5 | 98.6 | 17.5 | 98.6 | 784.0 MiB | — | PASS (sha256) | 4.01 / 0.71 |
| ontz-fastq-ref | 4T / 4T | 40,190,961 | 3.31x | 5.309 | 124.1 | 1,374.0 | 124.1 | 1,374.0 | 900.4 MiB | — | PASS (sha256) | 1.07 / 0.10 |

### pod5_plasmid

| Codec | Threads | Bytes | B/sample | bits/sample | Ratio | Enc MB/s ST | Dec MB/s ST | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| ontz-pod5-scm3 | 4T / 4T | 511,722,541 | 0.7823 | 6.258 | 2.56x | 69.4 | 288.2 | 69.4 | 288.2 | 925.0 MiB | — | PASS (sha256) | 18.86 / 4.54 |
| ontz-pod5-native | 4T / 4T | 514,970,977 | 0.7873 | 6.298 | 2.54x | 43.8 | 68.9 | 43.8 | 68.9 | 1.73 GiB | — | PASS (sha256) | 29.87 / 18.99 |

### pod5_chrom

| Codec | Threads | Bytes | B/sample | bits/sample | Ratio | Enc MB/s ST | Dec MB/s ST | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| ontz-pod5-scm3-64m | 1T | 229,329,414 | 0.8111 | 6.488 | 2.47x | 17.6 | 108.3 | — | — | 526.0 MiB | — | PASS (sha256) | 32.13 / 5.22 |
| ontz-pod5-scm3 | 4T / 4T | 230,175,242 | 0.8141 | 6.512 | 2.46x | 46.7 | 113.6 | 46.7 | 113.6 | 378.0 MiB | — | PASS (sha256) | 12.10 / 4.98 |
| ontz-pod5-native | 4T / 4T | 230,234,889 | 0.8143 | 6.514 | 2.46x | 55.8 | 66.9 | 55.8 | 66.9 | 595.1 MiB | — | PASS (sha256) | 10.13 / 8.45 |

### Wave 2 headline comparison

- **fastq_zymo**: strongest baseline `colord-ont-lossless` 183,765,606 B; best ONTZ/experiment `ontz-fqz5` 168,120,059 B; +8.51% vs baseline.
- **fastq_16s**: strongest baseline `colord-ont-lossless` 310,677,652 B; best ONTZ/experiment `ontz-fqz5` 304,824,907 B; +1.88% vs baseline.
- **bam_tumor**: strongest baseline `bam-cram31-l9` 109,816,467 B; best ONTZ/experiment `ontz-bamz2-ref` 96,243,396 B; +12.36% vs baseline.
- **bam_normal**: strongest baseline `bam-cram31-l9` 48,047,252 B; best ONTZ/experiment `ontz-bamz2-ref` 43,297,186 B; +9.89% vs baseline.
- **bam_demo**: strongest baseline `bam-cram31-l9` 53,724,957 B; best ONTZ/experiment `ontz-bamz2-ref` 35,435,672 B; +34.04% vs baseline.
- **pod5_plasmid**: strongest baseline `flac-8` 553,602,435 B; best ONTZ/experiment `ontz-pod5-scm3` 511,722,541 B; +7.56% vs baseline.
- **pod5_chrom**: strongest baseline `flac-8` 242,558,776 B; best ONTZ/experiment `ontz-pod5-scm3-64m` 229,329,414 B; +5.45% vs baseline.

## ONTZ / experiment results — signal

| Codec | Bytes | B/sample | bits/sample | Ratio | Enc MB/s 1T | Dec MB/s 1T | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| sig-neural | 55,737,508 | 0.8066 | 6.453 | 2.48x | 20.9 | 18.5 | 20.9 | 18.5 | 319.0 MiB | — | PASS (sha256) | 6.60 / 7.46 |
| ontz-signal-scm2 | 56,055,846 | 0.8113 | 6.490 | 2.47x | 26.7 | 217.3 | — | — | 415.0 MiB | — | PASS (sha256) | 5.18 / 0.64 |
| ontz-signal-scm2-64m | 56,092,001 | 0.8118 | 6.494 | 2.46x | 25.9 | 183.6 | 25.9 | 183.6 | 208.3 MiB | — | PASS (sha256) | 5.34 / 0.75 |
| ontz-signal-scm2-v6-64m | 56,092,001 | 0.8118 | 6.494 | 2.46x | — | 203.0 | — | — | — | — | PASS (sha256) | — / 0.68 |
| ontz-signal-scm3-64m | 56,092,001 | 0.8118 | 6.494 | 2.46x | — | 185.0 | — | — | — | — | PASS (sha256) | — / 0.75 |
| ontzip-signal-max-64m-bench | 56,113,986 | 0.8121 | 6.497 | 2.46x | 61.2 | 60.2 | 120.5 | 116.3 | 740.9 MiB | clean 00:29 run | PASS (reported) | 2.26 / 2.30 |
| ontzip-signal-max-64m-stream | 56,113,986 | 0.8121 | 6.497 | 2.46x | 60.9 | 62.3 | 61.1 | 64.3 | 198.4 MiB | clean 00:29 run | PASS (sha256) | 2.27 / 2.22 |
| ontzip-signal-max-32m-bench | 56,206,151 | 0.8134 | 6.507 | 2.46x | 61.0 | 59.9 | 233.0 | 223.9 | 813.2 MiB | clean 00:29 run | PASS (reported) | 2.27 / 2.31 |
| ontzip-signal-max-32m-stream | 56,206,151 | 0.8134 | 6.507 | 2.46x | 60.6 | 57.3 | 60.0 | 58.0 | 121.9 MiB | clean 00:29 run | PASS (sha256) | 2.28 / 2.41 |
| ontzip-signal-max-8m-bench | 56,273,581 | 0.8144 | 6.515 | 2.46x | 87.8 | 92.0 | 312.3 | 350.9 | 684.1 MiB | clean 00:29 run | PASS (reported) | 1.57 / 1.50 |
| ontzip-signal-max-8m-stream | 56,273,581 | 0.8144 | 6.515 | 2.46x | 86.9 | 93.8 | 164.4 | 159.1 | 35.7 MiB | clean 00:29 run | PASS (sha256) | 1.59 / 1.47 |
| ontz-signal-scm3-8m | 56,307,718 | 0.8149 | 6.519 | 2.45x | — | 166.0 | — | — | — | — | PASS (sha256) | — / 0.83 |
| ontz-signal-scm2-v6-8m | 56,559,437 | 0.8185 | 6.548 | 2.44x | — | 150.0 | — | 150.0 | — | — | PASS (sha256) | — / 0.92 |
| ontzip-auto-8m-bench | 56,818,260 | 0.8223 | 6.578 | 2.43x | 190.7 | 474.4 | 731.3 | 1,601.2 | 663.0 MiB | clean 00:29 run | PASS (reported) | 0.72 / 0.29 |
| ontzip-auto-8m-stream | 56,818,260 | 0.8223 | 6.578 | 2.43x | 183.1 | 514.1 | 338.7 | 935.0 | 28.1 MiB | clean 00:29 run | PASS (sha256) | 0.75 / 0.27 |
| ontzip-signal-speed-bench | 57,364,988 | 0.8302 | 6.642 | 2.41x | 220.0 | 584.6 | 1,370.0 | 2,634.1 | 737.3 MiB | clean 00:29 run | PASS (reported) | 0.63 / 0.24 |
| ontzip-signal-speed-stream-2m | 57,484,252 | 0.8319 | 6.655 | 2.40x | 215.7 | 679.5 | 933.7 | 3,024.9 | 17.1 MiB | clean 00:29 run | PASS (sha256) | 0.64 / 0.20 |
| ontzip-signal-speed-stream-1m | 57,607,106 | 0.8337 | 6.670 | 2.40x | 212.4 | 694.0 | 899.9 | 3,276.7 | 12.4 MiB | clean 00:29 run | PASS (sha256) | 0.65 / 0.20 |
| ontzip-signal-rice-8m-bench | 58,399,679 | 0.8452 | 6.761 | 2.37x | 146.9 | 256.9 | 564.1 | 950.6 | 695.0 MiB | clean 00:29 run | PASS (reported) | 0.94 / 0.54 |
| ontzip-signal-rice-8m-stream | 58,399,679 | 0.8452 | 6.761 | 2.37x | 144.6 | 271.7 | 270.6 | 495.7 | 28.0 MiB | clean 00:29 run | PASS (sha256) | 0.96 / 0.51 |

## ONTZ / experiment results — FASTQ

| Codec | Bytes | Ratio | bits/base | Enc MB/s 1T | Dec MB/s 1T | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| r3-learned | 77,826,106 | 3.17x | 5.061 | 0.4 | 0.4 | — | — | 661.6 MiB | — | PASS (sha256) | 619.04 / 651.39 |
| fq-cm | 81,940,054 | 3.01x | 5.329 | 3.5 | 3.3 | — | — | 1.21 GiB | 7.8 → 6.0 | PASS (sha256) | 69.88 / 74.26 |
| ontzip-fastq-64m-fqz4-bench | 82,311,743 | 3.00x | 5.353 | 3.3 | 2.9 | 3.3 | 2.9 | — | loadavg ~3–10 (maintainer low-load run) | PASS (sha256) | 74.42 / 86.12 |
| ontzip-fastq-32m-fqz4-bench | 82,764,716 | 2.98x | 5.383 | 2.6 | 2.1 | — | — | — | maintainer CLI / FASTQ D report | PASS (reported) | 96.00 / 117.00 |
| ontzip-fastq-16m-fqz4-bench | 83,059,897 | 2.97x | 5.402 | 1.4 | 2.4 | 5.1 | 4.0 | 3.03 GiB | 46.6 → 46.6 | PASS (reported) | 176.17 / 102.77 |
| ontz-fqz4v2-single | 84,033,924 | 2.93x | 5.465 | 28.2 | 99.0 | — | — | 650.0 MiB | — | PASS (sha256) | 8.75 / 2.49 |
| ontz-table-fqz4 | 84,034,202 | 2.93x | 5.465 | — | — | — | — | — | — | PASS (sha256) | — |
| fq-overlap-bench | 84,083,779 | 2.93x | 5.468 | 49.6 | 54.5 | — | — | 1.48 GiB | 9.2 → 9.2 | PASS (reported) | 4.97 / 4.52 |
| fq-overlap-stream | 84,083,779 | 2.93x | 5.468 | 48.7 | 52.0 | — | — | 1.25 GiB | 9.2 → 8.5 | PASS (sha256) | 5.07 / 4.74 |
| ontzip-fastq-64m-fqz3-bench | 85,036,759 | 2.90x | 5.530 | 40.4 | 47.4 | 120.0 | 189.9 | 2.34 GiB | 8.9 → 8.9 | PASS (reported) | 6.10 / 5.20 |
| fq-compete-bench | 85,225,679 | 2.89x | 5.543 | 111.3 | 215.6 | — | — | 1.40 GiB | 8.1 → 8.1 | PASS (reported) | 2.21 / 1.14 |
| fq-compete-stream | 85,225,679 | 2.89x | 5.543 | 109.2 | 189.0 | — | — | 1.17 GiB | 8.1 → 8.0 | PASS (sha256) | 2.26 / 1.30 |
| ontz-table-pqt1 | 85,824,761 | 2.87x | 5.582 | — | — | — | — | — | — | PASS (sha256) | — |
| ontzip-fastq-16m-fqz3-bench | 86,521,250 | 2.85x | 5.627 | 44.5 | 67.7 | 127.5 | 227.0 | 1.70 GiB | clean 00:29 run | PASS (reported) | 5.54 / 3.64 |
| ontzip-fastq-16m-fqz3-stream | 86,521,250 | 2.85x | 5.627 | 43.7 | 67.9 | 40.5 | 65.8 | 261.4 MiB | 4.2 → 4.8 | PASS (sha256) | 5.64 / 3.63 |
| ontz-fqz4v2-seq-32m | 86,705,711 | 2.84x | 5.639 | — | 109.6 | — | — | — | — | PASS (sha256) | — / 2.25 |
| ontz-fqz4v2-32m | 86,705,712 | 2.84x | 5.639 | 29.8 | 102.1 | — | — | 243.4 MiB | — | PASS (sha256) | 8.28 / 2.42 |
| ontz-fastq-ref | 87,195,811 | 2.83x | 5.671 | 86.9 | 1,172.2 | 86.9 | 1,172.2 | 1.39 GiB | — | PASS (sha256) | 2.84 / 0.21 |
| ontzip-fastq-8m-bench | 87,700,166 | 2.81x | 5.703 | 161.8 | 387.0 | 586.0 | 1,280.8 | 1.23 GiB | clean 00:29 run | PASS (reported) | 1.52 / 0.64 |
| ontzip-fastq-8m-stream | 87,700,166 | 2.81x | 5.703 | 157.4 | 424.1 | 290.9 | 773.4 | 26.5 MiB | clean 00:29 run | PASS (sha256) | 1.57 / 0.58 |

## Streaming pipe RSS (enc / dec)

| Codec | Corpus | Mode | Threads | Bytes | Enc RSS | Dec RSS | Peak RSS | Enc MB/s | Dec MB/s | Round-trip |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|---|
| bgzf-9 | fastq | pipe | 1 | 101,482,702 | 8.4 MiB | 6.0 MiB | 8.4 MiB | 11.8 | 462.4 | PASS (sha256) |
| colord-ont-lossless | fastq | stream | 4 | 90,024,198 | 219.7 MiB | 347.6 MiB | 347.6 MiB | 0.6 | 3.1 | PASS (sha256) |
| colord-ont-lossless | fastq | stream | 8 | 90,024,196 | 242.1 MiB | 347.7 MiB | 347.7 MiB | 1.0 | 5.4 | PASS (sha256) |
| fq-cm | fastq | pipe | 1 | 81,940,054 | 988.0 MiB | 1.21 GiB | 1.21 GiB | 3.5 | 3.3 | PASS (sha256) |
| fq-compete-stream | fastq | pipe | 1 | 85,225,679 | 1.17 GiB | 798.9 MiB | 1.17 GiB | 109.2 | 189.0 | PASS (sha256) |
| fq-overlap-stream | fastq | pipe | 1 | 84,083,779 | 1.25 GiB | 800.2 MiB | 1.25 GiB | 48.7 | 52.0 | PASS (sha256) |
| gzip-9 | fastq | pipe | 1 | 111,431,629 | 1.4 MiB | 1.2 MiB | 1.4 MiB | 4.0 | 286.0 | PASS (sha256) |
| ontzip-fastq-16m-fqz3-stream | fastq | stream | 1 | 86,521,250 | 261.4 MiB | 120.4 MiB | 261.4 MiB | 43.7 | 67.9 | PASS (sha256) |
| ontzip-fastq-16m-fqz3-stream | fastq | stream | 4 | 86,521,250 | 261.5 MiB | 120.4 MiB | 261.5 MiB | 43.5 | 61.7 | PASS (sha256) |
| ontzip-fastq-16m-fqz3-stream | fastq | stream | 8 | 86,521,250 | 263.6 MiB | 120.4 MiB | 263.6 MiB | 40.5 | 65.8 | PASS (sha256) |
| ontzip-fastq-8m-stream | fastq | stream | 1 | 87,700,166 | 26.5 MiB | 21.5 MiB | 26.5 MiB | 157.4 | 424.1 | PASS (sha256) |
| ontzip-fastq-8m-stream | fastq | stream | 4 | 87,700,166 | 50.9 MiB | 38.9 MiB | 50.9 MiB | 294.1 | 785.4 | PASS (sha256) |
| ontzip-fastq-8m-stream | fastq | stream | 8 | 87,700,166 | 52.9 MiB | 38.9 MiB | 52.9 MiB | 290.9 | 773.4 | PASS (sha256) |
| spring-long-lossless | fastq | stream | 1 | 85,078,528 | 591.0 MiB | 591.2 MiB | 591.2 MiB | 3.3 | 4.2 | PASS (sha256) |
| zstd-1 | fastq | pipe | 1 | 117,798,039 | 13.0 MiB | 5.7 MiB | 13.0 MiB | 556.1 | 1,168.3 | PASS (sha256) |
| zstd-1 | fastq | pipe | 12 | 117,798,039 | 42.9 MiB | — | 42.9 MiB | 1,099.8 | — | not reported |
| zstd-19 | fastq | pipe | 1 | 98,851,859 | 220.3 MiB | 13.1 MiB | 220.3 MiB | 0.9 | 420.7 | PASS (sha256) |
| zstd-19 | fastq | pipe | 12 | 98,851,859 | 912.0 MiB | — | 912.0 MiB | 4.1 | — | not reported |
| zstd-22 | fastq | pipe | 1 | 96,890,094 | 944.8 MiB | 133.1 MiB | 944.8 MiB | 0.9 | 679.5 | PASS (sha256) |
| zstd-22 | fastq | pipe | 12 | 96,890,094 | 928.9 MiB | — | 928.9 MiB | 0.8 | — | not reported |
| zstd-3 | fastq | pipe | 1 | 113,685,781 | 43.1 MiB | 6.5 MiB | 43.1 MiB | 250.0 | 978.9 | PASS (sha256) |
| zstd-3 | fastq | pipe | 12 | 113,685,781 | 165.9 MiB | — | 165.9 MiB | 731.2 | — | not reported |
| bgzf-9 | fastq_16s | pipe | 1 | 492,040,937 | 7.6 MiB | 6.0 MiB | 7.6 MiB | 12.5 | 680.8 | PASS (sha256) |
| colord-ont-lossless | fastq_16s | stream | 4 | 310,677,652 | 1.92 GiB | 483.2 MiB | 1.92 GiB | 20.8 | 39.5 | PASS (sha256) |
| gzip-9 | fastq_16s | pipe | 1 | 503,139,806 | 1.4 MiB | 1.2 MiB | 1.4 MiB | 7.2 | 361.5 | PASS (sha256) |
| spring-long-lossless | fastq_16s | stream | 1 | 348,765,696 | 720.3 MiB | 659.8 MiB | 720.3 MiB | 17.2 | 12.9 | PASS (sha256) |
| zstd-22 | fastq_16s | pipe | 1 | 357,919,190 | 1.51 GiB | 133.2 MiB | 1.51 GiB | 0.7 | 836.4 | PASS (sha256) |
| bgzf-9 | fastq_zymo | pipe | 1 | 282,121,447 | 7.9 MiB | 6.0 MiB | 7.9 MiB | 13.5 | 805.1 | PASS (sha256) |
| colord-ont-lossless | fastq_zymo | stream | 4 | 183,765,606 | 462.4 MiB | 454.4 MiB | 462.4 MiB | 6.8 | 20.3 | PASS (sha256) |
| gzip-9 | fastq_zymo | pipe | 1 | 273,403,797 | 1.4 MiB | 1.2 MiB | 1.4 MiB | 15.1 | 736.2 | PASS (sha256) |
| spring-long-lossless | fastq_zymo | stream | 1 | 207,489,536 | 329.1 MiB | 440.0 MiB | 440.0 MiB | 17.0 | 10.8 | FAIL |
| zstd-22 | fastq_zymo | pipe | 1 | 209,193,546 | 1.39 GiB | 133.2 MiB | 1.39 GiB | 0.8 | 890.9 | PASS (sha256) |
| flac-8 | pod5_chrom | stream | 1 | 242,558,776 | 2.6 MiB | 2.3 MiB | 2.6 MiB | 77.3 | 272.8 | PASS (sha256) |
| zstd-22 | pod5_chrom | stream | 1 | 288,690,528 | 1.30 GiB | 133.2 MiB | 1.30 GiB | 0.7 | 617.4 | PASS (sha256) |
| flac-8 | pod5_plasmid | stream | 1 | 553,602,435 | 2.7 MiB | 2.3 MiB | 2.7 MiB | 90.4 | 272.1 | PASS (sha256) |
| zstd-22 | pod5_plasmid | stream | 1 | 608,477,607 | 2.00 GiB | 133.3 MiB | 2.00 GiB | 0.9 | 484.2 | PASS (sha256) |
| ontzip-auto-8m-stream | signal | stream | 1 | 56,818,260 | 24.1 MiB | 28.1 MiB | 28.1 MiB | 183.1 | 514.1 | PASS (sha256) |
| ontzip-auto-8m-stream | signal | stream | 4 | 56,818,260 | 39.8 MiB | 41.0 MiB | 41.0 MiB | 335.6 | 956.6 | PASS (sha256) |
| ontzip-auto-8m-stream | signal | stream | 8 | 56,818,260 | 39.2 MiB | 41.0 MiB | 41.0 MiB | 338.7 | 935.0 | PASS (sha256) |
| ontzip-signal-max-32m-stream | signal | stream | 1 | 56,206,151 | 65.3 MiB | 121.9 MiB | 121.9 MiB | 60.6 | 57.3 | PASS (sha256) |
| ontzip-signal-max-32m-stream | signal | stream | 4 | 56,206,151 | 64.4 MiB | 120.0 MiB | 120.0 MiB | 60.0 | 58.0 | PASS (sha256) |
| ontzip-signal-max-64m-stream | signal | stream | 1 | 56,113,986 | 139.3 MiB | 198.4 MiB | 198.4 MiB | 60.9 | 62.3 | PASS (sha256) |
| ontzip-signal-max-64m-stream | signal | stream | 4 | 56,113,986 | 139.4 MiB | 198.4 MiB | 198.4 MiB | 61.1 | 64.3 | PASS (sha256) |
| ontzip-signal-max-8m-stream | signal | stream | 1 | 56,273,581 | 35.7 MiB | 34.2 MiB | 35.7 MiB | 86.9 | 93.8 | PASS (sha256) |
| ontzip-signal-max-8m-stream | signal | stream | 4 | 56,273,581 | 51.3 MiB | 49.0 MiB | 51.3 MiB | 165.5 | 179.5 | PASS (sha256) |
| ontzip-signal-max-8m-stream | signal | stream | 8 | 56,273,581 | 52.1 MiB | 49.0 MiB | 52.1 MiB | 164.4 | 159.1 | PASS (sha256) |
| ontzip-signal-rice-8m-stream | signal | stream | 1 | 58,399,679 | 23.5 MiB | 28.0 MiB | 28.0 MiB | 144.6 | 271.7 | PASS (sha256) |
| ontzip-signal-rice-8m-stream | signal | stream | 4 | 58,399,679 | 46.8 MiB | 40.4 MiB | 46.8 MiB | 265.2 | 434.7 | PASS (sha256) |
| ontzip-signal-rice-8m-stream | signal | stream | 8 | 58,399,679 | 45.9 MiB | 40.4 MiB | 45.9 MiB | 270.6 | 495.7 | PASS (sha256) |
| ontzip-signal-speed-stream-1m | signal | stream | 1 | 57,607,106 | 11.3 MiB | 12.4 MiB | 12.4 MiB | 212.4 | 694.0 | PASS (sha256) |
| ontzip-signal-speed-stream-1m | signal | stream | 4 | 57,607,106 | 45.8 MiB | 67.6 MiB | 67.6 MiB | 945.2 | 2,931.4 | PASS (sha256) |
| ontzip-signal-speed-stream-1m | signal | stream | 8 | 57,607,106 | 45.4 MiB | 66.8 MiB | 66.8 MiB | 899.9 | 3,276.7 | PASS (sha256) |
| ontzip-signal-speed-stream-2m | signal | stream | 1 | 57,484,252 | 15.1 MiB | 17.1 MiB | 17.1 MiB | 215.7 | 679.5 | PASS (sha256) |
| ontzip-signal-speed-stream-2m | signal | stream | 4 | 57,484,252 | 45.9 MiB | 64.9 MiB | 64.9 MiB | 837.7 | 2,987.8 | PASS (sha256) |
| ontzip-signal-speed-stream-2m | signal | stream | 8 | 57,484,252 | 53.9 MiB | 66.8 MiB | 66.8 MiB | 933.7 | 3,024.9 | PASS (sha256) |
| bgzf-9 | signal_raw | pipe | 1 | 84,730,503 | 7.6 MiB | 6.0 MiB | 7.6 MiB | 7.3 | 247.3 | PASS (sha256) |
| flac-8 | signal_raw | pipe | 1 | 59,259,707 | 2.7 MiB | 2.4 MiB | 2.7 MiB | 31.4 | 185.4 | PASS (sha256) |
| gzip-9 | signal_raw | pipe | 1 | 85,876,641 | 1.4 MiB | 1.2 MiB | 1.4 MiB | 6.6 | 234.4 | PASS (sha256) |
| zstd-19 | signal_raw | pipe | 1 | 72,118,275 | 224.3 MiB | 12.5 MiB | 224.3 MiB | 1.2 | 693.5 | PASS (sha256) |
| zstd-22 | signal_raw | pipe | 1 | 71,042,005 | 840.6 MiB | 133.1 MiB | 840.6 MiB | 0.2 | 445.7 | PASS (sha256) |
| zstd-3 | signal_raw | pipe | 1 | 81,450,369 | 45.2 MiB | 7.2 MiB | 45.2 MiB | 53.6 | 331.7 | PASS (sha256) |

## Reproduce

```sh
export PATH="$HOME/.blood/bin:$PATH"
tools/bench.sh baselines --verify            # all Wave 1 baselines (slow: zstd -19/-22 + columnar)
tools/bench.sh baselines --skip-slow         # quick: VBZ, zstd -1/-3, gzip -9
tools/bench.sh baselines --only wave2 --timeout 7200   # Wave 2 baselines (FASTQ/BAM/CRAM/POD5)
tools/bench.sh baselines --only fastq_zymo   # zymo_gut_200k: zstd -22, gzip -9, BGZF, SPRING, CoLoRd
tools/bench.sh baselines --only fastq_16s    # bact_16s_barcode05: zstd -22, gzip -9, BGZF, SPRING, CoLoRd
tools/bench.sh baselines --only bam          # demo_tumor/demo_normal/demo: BGZF + CRAM v3.1 (samtools)
tools/bench.sh baselines --only pod5         # plasmid_556/chrom_acc_576: VBZ, FLAC -8, zstd -22 raw int16
tools/bench.sh run --name my-codec --corpus signal \
    --enc 'build/mycodec enc -t {threads}' --dec 'build/mycodec dec -t {threads}'
tools/bench.sh stream --name my-codec-stream --corpus signal \
    --enc 'build/mycodec enc --threads {threads} - -' --dec 'build/mycodec dec --threads {threads} - -' --threads 1,4,8
tools/bench.sh native --name ontzip-signal --corpus signal \
    --cmd 'build/ontzip bench --codec signal --threads {threads} {input}'
tools/bench.sh scan --run                    # discover experiments/*/ bench commands
tools/bench.sh leaderboard                   # re-render this file
```

### Exposing a bench command from an experiment

Preferred: add `experiments/<name>/bench.json` with exact commands, e.g.
```json
{"codecs": [
  {"name": "sig-kalman", "corpus": "signal", "mode": "native",
   "cmd": "build/sig_kalman bench --threads {threads} {input}"},
  {"name": "fq-columnar", "corpus": "fastq", "mode": "pipe",
   "enc": "build/fq_columnar enc -t {threads}", "dec": "build/fq_columnar dec -t {threads}"},
  {"name": "fq-compete", "corpus": "fastq", "mode": "native", "stdin": true,
   "cmd": "experiments/fq-compete/fqcompete"}
]}
```
Native bench commands should print JSON or `key=value` lines with keys such as `bytes`/`comp_bytes`, `enc_mb_s`/`enc_mbps`, `dec_mb_s`/`dec_mbps`, `peak_rss_mib`/`peak_rss_bytes`, `roundtrip=true` (or `sha256_ok=true`/`exact=1`). `ontzip bench` output (`container_bytes`, `single_thread`, `multi_thread (N)`, `peak_rss`, `round_trip`) is parsed too. Set `"stdin": true` for a native bench command that reads the raw corpus from stdin. Without a manifest, `scan` probes executables under `experiments/<name>/build/`, `bin/`, `target/`, or the experiment root for a `bench` subcommand, and scripts named `bench.sh`/`bench.py`.

## Builds measured

| Binary | SHA-256 | mtime (UTC) | Used by |
|---|---|---|---|
| `~/.homebrew/bin/bgzip` | `439cf1d482a11fdec110ffb09a505c25721041e66e750921bf0c35fbfb7796fc` | 2026-12-26T00:17:26Z | bgzf-9 |
| `~/.homebrew/bin/flac` | `b811dc6bd06dc2d6bace37fc16f5ac96034b0fae14f13c53d5db8879bb832537` | 2026-12-26T00:17:25Z | flac-8 |
| `~/.homebrew/bin/samtools` | `a07103a36a24d1fd974b7c5928b71bb5d85888516239397859cd9a22adf77e75` | 2026-12-26T00:17:27Z | bam-bgzf, bam-bgzf9, bam-cram31, bam-cram31-l9 |
| `~/.homebrew/bin/zstd` | `4828222fa1464ef6b7fa53e2cdcbfdcf1355e1758b462b8beb47db06c5f588ae` | 2026-12-23T19:17:00Z | zstd-19, zstd-22, zstd-3 |
| `~/.local/ontzip-tools/bin/colord-arm64` | `fc67c39032122c014b6241dc13a411b4985d4cb8fb5e1258d9fc2ccb65e9f1b2` | 2026-12-26T21:42:09Z | colord-ont-lossless |
| `~/.local/ontzip-tools/bin/spring-arm64` | `f66bc7e90f90a605561d10f74de26e9ad2219a77d58e5ea7e7d7ee1cdc7cb520` | 2026-12-26T21:43:17Z | spring-long-lossless |
| `~/ontzip/build/ontzip` | `e13263c6b9a34521157db5d0f97701d33667832f723b61f2efeff666701ca1dd` | 2026-12-26T00:01:49Z | ontzip-fastq-16m-fqz3-stream, ontzip-fastq-64m-fqz3-bench |
| `~/ontzip/build/ontzip` | `90d3c210ad3eacc3712196db4c14fcb5d2266a4fc9835351a8564254abb95d48` | 2026-12-26T02:49:11Z | ontzip-fastq-16m-fqz4-bench |
| `~/ontzip/experiments/fq-cm/fq_cm` | `232e79e1e4a5f5266c332dddeae2d976dfb964cdb313f18edc3a1e51c5ef29d6` | 2026-12-25T23:44:28Z | fq-cm |
| `~/ontzip/experiments/fq-compete/fqcompete` | `41038e7930d47d0040a2823cecf5b3cd08005d4f7ec369d16322beca58f1e6b7` | 2026-12-25T23:03:58Z | fq-compete-bench, fq-compete-stream |
| `~/ontzip/experiments/fq-overlap/bench/fq-overlap` | `6174c80dd390dbe9e1fb00be48e35ee4e17ce01de828243c5b6ea55fdbca3bd6` | 2026-12-25T23:15:32Z | fq-overlap-bench, fq-overlap-stream |
| `/tmp/ontzip-tools/src/CoLoRd/bin/colord` | `fc67c39032122c014b6241dc13a411b4985d4cb8fb5e1258d9fc2ccb65e9f1b2` | 2026-12-26T00:51:03Z | colord-ont-lossless |
| `/tmp/ontzip-tools/src/Spring/build/spring` | `cf01e2cb495389c3f019b39ee1b4968610ac904789dea22ce82010d7f1e03964` | 2026-12-26T01:24:00Z | spring-long-lossless |
| `/usr/bin/gzip` | `80c36b28a931410775eb7428b82b8116303b5f178efcc6a89d59454630295794` | 2026-11-06T05:22:11Z | gzip-9 |
| `build/ontzip` | `e13263c6b9a34521157db5d0f97701d33667832f723b61f2efeff666701ca1dd` | 2026-12-26T00:01:49Z | ontzip-auto-8m-bench, ontzip-auto-8m-stream, ontzip-fastq-16m-fqz3-bench, ontzip-fastq-8m-bench, ontzip-fastq-8m-stream, ontzip-signal-max-32m-bench, ontzip-signal-max-32m-stream, ontzip-signal-max-64m-bench, ontzip-signal-max-64m-stream, ontzip-signal-max-8m-bench, ontzip-signal-max-8m-stream, ontzip-signal-rice-8m-bench, ontzip-signal-rice-8m-stream, ontzip-signal-speed-bench, ontzip-signal-speed-stream-1m, ontzip-signal-speed-stream-2m |
| `build/ontzip` | `90d3c210ad3eacc3712196db4c14fcb5d2266a4fc9835351a8564254abb95d48` | 2026-12-26T02:49:11Z | ontzip-fastq-32m-fqz4-bench, ontzip-fastq-64m-fqz4-bench |

## Notes

- Reference baseline numbers are from the brief / `docs/BENCHMARKS.md` (measured 2026-12-25). `MATCH` means measured compressed bytes equal the reference exactly; timing/RSS differences are expected under concurrent load and are shown alongside load averages.
- Signal VBZ baseline is computed per ONTR read via `pod5.vbz_compress_signal`; the ONTR per-read header is 54 bytes (16 B read_id + 34 B metadata + 4 B n_samples), not 50 bytes as written in SPEC §3 (16 + 242×54 + 138,195,036 = 138,208,120 B).
- Signal build history: build 22:19 measured 57,007,237 B = 6.6002 bits/sample (4.72% below VBZ; 1T 110.7/139.2, 4T 414.6/493.0 MB/s; pipe enc RSS 42.4 MB per spine); the current build (22:29:32, sha256 `003d84f4…`) measures 56,818,260 B = 6.5783 bits/sample (5.04% below VBZ; 1T ~166-176/381-397, 4T ~668-683/1402-1415 MB/s; pipe RSS ST ~23.6/24.0 MiB, 4T ~39.4-41.3/49.6 MiB enc/dec). The leaderboard rows above reflect the current build.
