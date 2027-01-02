# ONTZ — detailed results, baselines, and verification

Current build (Wave 15D H2k final verification on `main` `c4fa0a4` = structured FASTQ header codec (FQZ10/FQZ9 header flags bit 2 typed-column, bit 3 raw-zstd UUID-header fallback) + structured BLOW5 metadata (B5Z2/B5Z3 inner version 4) (`e7b0d4c` merged onto Wave 15B H2k `9b1933f`) on Wave 15B ONTC DNA-CM2 block codec `BLOCK_DNA_CM2 = 4` (`84b3046` merged onto Wave 15A H2k `161ed44`) on Wave 15A FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28): `build/ontzip` **11,931,395 B** sha256 `36f2971395984dd69923bf89773ddffb3e762b020ce139ae5e174db5d0138237`, `build/ontzip-linux` **12,276,832 B** static x86-64 ELF sha256 `0fdccaf2ab829de85d5ffd9db3f94d6e555a625c7796a6b2666c15ede82e3271`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **328/328** (0 failures, 0 skipped, 0 timeouts, 92 s, host load 2.7–5.8; 328 tests = 322 Wave 15B + 6 Wave 15D), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `36f29713…`), Python **46/46** (3.090 s; 25 skipped without pod5 corpus), `make lib-test` 13/13 (`build/libontzip.dylib` 10,467,404 B `1f9c13fb…`, `build/libontzip.a` 15,462,400 B `8c3152e9…`), `make linux` ok. Adds FQZ9/FQZ10 header-section flags bit 2 structured typed-column (legacy tokenized bit 1 decode-only) and bit 3 raw-zstd UUID-header fallback: FQZ10 no-ref now encodes heterogeneous UUID-headered FASTQ (hg002 10,782,077 → 4,930,925 B), sizes gm 76,418,655 → **76,398,740 B** (−19,915 B), zymo 155,010,632 → **153,543,279 B** (−1,467,353 B), 16S 270,171,281 → **269,986,436 B** (−184,845 B), v2 gm 77,933,887 → **77,919,792 B** (−14,095 B); FQZ9 v3 mode 0 uses the same header section. Adds structured BLOW5 metadata (B5Z2/B5Z3 inner version 4, typed-column format 1, emitted only when strictly smaller than `zstd_best2(12,19)` of `meta_raw`, else version 2/3 byte-identically): UHR B5Z2 655,761,223 → **655,480,870 B** (−280,353 B), UHR B5Z3 644,903,446 → **644,623,093 B** (−280,353 B). 16-member archive re-created on the combined build: **1,583,113,580 B** sha256 `dd90b38b1cfef6217117cce8a44263426776c2a1c323907141c86157f0fe8995` (174,254 chunks, 211 blocks: 150 raw, 33 zstd, 0 LZMA, 28 DNA-CM2; −666,517 B (−0.0421%) vs Wave 15B H2k 1,583,780,097 B `f06553d5…`, −1,031,574 B (−0.0651%) vs baseline 1,584,145,154 B `d3d94ace…`); verify OK 16/16; plasmid_basecalls routing unchanged (`fastq-cons`); old binaries reject new payload formats cleanly (`fastq header` / `Unknown frame descriptor`), new binary decodes old 15B and baseline H2j archives byte-exactly. Full conformance matrix fresh on `36f29713…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T09:54:01Z–2027-01-02T12:21:06Z, merged 2027-01-02T12:34:47Z, host load 1.9–8.0 at window boundaries, spikes to 17–51 during concurrent archive/range checks, load-confounded): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=36f29713…`; all 135 Wave 15B entries present with identical decoded SHA-256, and only 12 container sizes reduced — the four FQZ10 no-ref entries (gm 76,418,655 → 76,398,740 B, zymo 155,010,632 → 153,543,279 B, 16S 270,171,281 → 269,986,436 B, v2 gm 77,933,887 → 77,919,792 B), the two UHR BLOW5 entries (B5Z3 644,903,446 → 644,623,093 B, B5Z2 655,761,223 → 655,480,870 B), and the six fastq-cons 1t/4t entries from the same shared structured header section (gm 81,856,090 → 81,837,569 B, 16s 304,824,907 → 304,722,400 B, zymo 168,120,059 → 166,825,140 B); all other 123 containers byte-identical, all 135 decoded SHA-256 values identical to Wave 15B H2k; see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `36f29713…` (2027-01-02T09:38:33Z–2027-01-02T09:47:46Z, 553 s, host load 1.6–2.9; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **43/43** probe results (41 Wave 15B probes + new `fqz10_structured` and `blow5_meta_v4` probes: 34 + 27 crafted mutations → 61 clean_fail / 0 accepted / 0 crash, flag bits 2/3 and v3 structured, B5Z2/B5Z3 v4 metadata, v2 fallback byte-identical 4/4, old-15B-binary rejection, old tokenized/v2/v3 archive decode), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.19). x86-64 Linux runtime verified on GitHub Actions run 53282123462 (head `de7f521d`, asset sha256 `0fdccaf2…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 63.3 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A/15B/15D changes).

Earlier build (Wave 15B H2k final verification on `main` `1fb261e` = ONTC DNA-CM2 block codec `BLOCK_DNA_CM2 = 4` (`84b3046` merged onto Wave 15A H2k `161ed44`) on Wave 15A FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28): `build/ontzip` **11,782,275 B** sha256 `ff280bc80a7b5d3647b9e5174e55ab88f2c9c853855f7f5bfa9adf92f8a571f3`, `build/ontzip-linux` **12,141,856 B** static x86-64 ELF sha256 `ea16cc2beeb3727cb610a5c8d1552a4fb8852d33c0eea9cb7bb7eeba5b5f5a59`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **322/322** (0 failures, 0 timeouts, 86 s, host load 2.5–4.9; 322 tests = 317 base + 4 Wave 15A + 1 Wave 15B), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `ff280bc8…`), Python **46/46** (3.114 s; 25 skipped without pod5 corpus), `make lib-test` 13/13 (`build/libontzip.dylib` 10,285,676 B `35453c8a…`, `build/libontzip.a` 15,133,896 B `4d89b63d…`), `make linux` ok. Adds append-only ONTC v2 block codec `BLOCK_DNA_CM2 = 4` (`src/ffi/dnacm.c`) for DNA/FASTA candidate blocks ≥1 MiB (`DNA_CM2_MIN_BLOCK = 1_048_576`), a port of the B4 `cm_dna` context-mixing model (mask-aware skipnon, 3 logistic mixers, 2 APM/SSE stages, `hbits24`, 16/24-mer verified match model) with `DNA2_MAX_INFLIGHT = 2` (pthread gate; ~1.75 GB for two 873 MB model instances); codec 3 retained for <1 MiB candidates and old archives; old readers reject codec 4 cleanly (`corpus: invalid: bad block table entry`). 28 DNA blocks 50,827,639 → **50,462,587 B** (−365,052 B, −0.7182%), 1.737034 → 1.724558 bits/ACGT, all 28 smaller; 2-member FASTA archive 50,856,226 → **50,491,347 B** (−364,879 B, −0.7175%). 16-member archive re-created on the combined build: **1,583,780,097 B** sha256 `f06553d51c8909e81eb6616a64ce6fda468a4059391ecf5c9a19a2cdeb565d1b` (16 members, 3 refs, 174,436 chunks, 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM2; `blocks_comp` 1,583,246,506 B, metadata raw 1,958,481 / comp 533,495 B; −365,057 B vs baseline 1,584,145,154 B `d3d94ace…` = −365,052 B DNA blocks + −5 B metadata comp; 184 non-DNA block payloads byte-identical, metadata prefix before block table identical; create 910.34 s real / 3,472.54 user / 11.56 sys, max RSS 4,182,261,760 B; verify OK 16/16 768.80 s / 2,557.40 user / 5.87 sys, max RSS 3,253,960,704 B; old 15A binary `55fbf510…` rejects it cleanly; new binary decodes the baseline H2j codec-3 archive byte-exactly). Block-layout trade-off measured (single-block persistence rejected: 5.55×/4.05× create wall, 7.8× range latency, ~1 GB/stream RSS); default stays 8 MiB per-block codec 4. Full conformance matrix fresh on `ff280bc8…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T06:01:24Z–2027-01-02T09:01:05Z, merged 2027-01-02T09:13:32Z, host load 2.7–59 (2.67 at start, 2.81 at end; brief 59 spike at 08:16 from concurrent host activity, typical 3–20)): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=ff280bc8…`; all 135 Wave 15A/H2j entries present with identical decoded SHA-256 and identical container sizes (Wave 15B changes only ONTC block-codec selection for DNA blocks ≥1 MiB; conformance fixtures use no large ONTC DNA blocks); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `ff280bc8…` (2027-01-02T06:50:32Z–2027-01-02T07:02:56Z, 744 s, host load 4.8–8.3; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **41/41** probe results (40 Wave 15A probes + new `ontc_dna_cm2` probe: mixed codec-4/codec-3 archive, pure codec-4, small codec-3, `--no-dna-cm`, 7 valid ranges, 43 crafted payload/metadata/truncation mutations → 38 clean_fail / 5 accepted_valid / 0 mixed / 0 silent corruption, old-15A-binary rejection, old codec-3 archive decode/creation), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.18). x86-64 Linux runtime verified on GitHub Actions run 53266818886 (head `9cb42cd`, asset sha256 `ea16cc2b…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 53.5 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A/15B changes).

Earlier build (Wave 15A H2k final verification on `main` `27519fc` = FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28): `build/ontzip` **11,765,619 B** sha256 `55fbf510e275a1bf88653fcc3a290c2bf6b5155476c9e9bb4747475ec9c0ba36`, `build/ontzip-linux` **12,128,800 B** static x86-64 ELF sha256 `5b7ac6100e0726183ff3a015a7243d6f878bd148bcb3e802ab9b35ae6c7dd628`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test` **321/321** effectively (318 passed + 3 timeouts at `--timeout 120`, 240 s for the SME test, host load 30–37; the 3 timeouts — SME at 240 s and two `platform v2 bam2 real multi-block random access` tests at 120 s — all pass standalone at higher timeouts: SME 561 s at load 31–53, bam2 63 s and 24 s; 0 assertion failures), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `55fbf510…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,285,676 B `981be663…`, `build/libontzip.a` 15,119,360 B `4d973b51…`), `make linux` ok. Full conformance matrix fresh on `55fbf510…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T02:11:28Z–2027-01-02T05:26:50Z, merged 2027-01-02T05:39:17Z, host load 2.5–113 (peak from the concurrent 8T/4T conformance decoders; the device was offline 02:38–02:49 and 03:06–03:36, pausing the run)): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=55fbf510…`; all 135 H2j entries present with identical decoded SHA-256 and identical container sizes (no default changes; FQZ9 v3 is opt-in via `--ref`/`--paf`); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `55fbf510…` (2027-01-02T01:44:58Z–2027-01-02T02:09:54Z, 1,496 s, host load 11–52; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **41/41** (40 previous + new `fqz9_v3_paf` probe with 46 checks: good round-trip/verify/info/index/get-record/get-range, bad/false/stale PAF and `*AA`/`*aa`, wrong/missing reference SHA/contig/length, container and archive mutations, flag rejections, old-binary rejection), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.17). GRCh38 no-alt real-data verification (`GCA_000001405.15_GRCh38_no_alt_analysis_set.fna.gz` 872,949,833 B sha256 `fb4243eb…` → `.fna` 3,144,230,986 B sha256 `9cce8b92…`, 195 contigs; minimap2 2.31-r1302 `-x map-ont -t 4 -c --cs=short --secondary=no`; host load 12–52): gm24631 v3 **54,253,769 B** (7 blocks, 3.5285 b/base, -29.01% vs FQZ10 76,418,655 B; enc 71.69 s / dec 68.71 s, RSS 638,140,416 / 652,017,664 B) and hg002 v3 **4,146,680 B** (1 block, 6.1847 b/base; enc 13.74 s / dec 20.18 s, RSS 210,862,080 / 181,207,040 B), decoded SHA-256 = sources (`417e1b94…` / `03a16671…`), `verify` rc 0, `info --deep --ref` `payloads_verified=true`, `index build` 3,886 records, `get-record 100` / `get-range 1000000 4096` byte-exact; missing/wrong reference rejected cleanly (`reference required`/`reference open`/`SHA-256 mismatch`/`contig table mismatch`, rc 1, no output), old binary `846289b7…` rejects v3 (`BadVersion { version: 3 }`, no output; `verify` `bad_version`; `info --deep` `payloads_verified=false`), no-ref FQZ10 gm **76,418,655 B** `829aac1a…` byte-identical on old and new binaries. x86-64 Linux runtime verified on GitHub Actions run 53255358105 (head `66aa903`, asset sha256 `5b7ac610…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 56.0 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A changes).

Earlier build (Wave 13+14 H2j final verification on `main` `b2fbcf1` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-01, Blood v0.0.28): `build/ontzip` **11,699,123 B** sha256 `846289b729788c7bd3bd551674852a62136b9c55204fed88bad6128104c350a6`, `build/ontzip-linux` **12,054,816 B** static x86-64 ELF sha256 `3b53e1e7cbbe81cee62d8e4af1e9c807d792b35d9b00bc794ae59f85c6f9ada3`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **317/317**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `846289b7…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`), `make linux` ok. Full conformance matrix fresh on `846289b7…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T12:18:57Z–14:36:14Z, merged 14:48:17Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=846289b7…`; all 135 H2i entries present with identical decoded SHA-256 and exactly the 15 expected container-size changes (12 `integrated-cli-bam2-*` entries: tumor +123,217 B, normal +89,867 B, demo +81,585 B; 3 `integrated-cli-fastq-nn-*` entries: gm +1,548 B, zymo +1,559 B, 16S +1,560 B) plus updated `expected_bytes`; see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `846289b7…` (2027-01-01T12:18:57Z–12:49:54Z, 1,857 s, host load 85–200 from sibling threads; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 40/40 (38 previous + new `fqz10_sme_batch`, `bamz6_default_block`), audit 48 probes 47 ok / 1 info / 0 defects (46 previous + new `bam2_default_block_size`, `fqz10_sme_roundtrip`; the two H2i `info` probes `help_no_dna_cm` and `corpus_range_overflow` are now `ok`; only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.16). Combined 16-member ONTC archive on the final tree **1,584,145,154 B** sha256 `d3d94ace3c9eea359dabf966dde0be81394705db385debe96ab174220523455d` (16 members, 3 refs, 174,436 chunks, 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM; create 1,983.18 s real / 3,950.88 user / 35.22 sys, max RSS 3,239,575,552 B; delta vs H2i archive 1,583,848,593 B `90715720…` = +296,561 B from the 6 MiB BAMZ and T=128 FQZ10 defaults). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **1,251.63 s real / 2,739.04 user / 23.03 sys, max RSS 2,240,888,832 B** (13:58:29Z→14:19:21Z). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 34.74 s real / 119.08 user / 1.11 sys / 1,468,661,760 B RSS at `--threads 12` and 111.04 s / 109.27 / 0.93 / 393,527,296 B at `--threads 1`; `chr20.fna` (65,518,244 B) 8.62 s / 30.64 / 0.35 / 1,466,531,840 B at 12T and 29.35 s / 28.80 / 0.26 / 393,969,664 B at 1T; SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12/12) and full extracts of all 4 routed members are byte-identical to source (0.23–1.10 s per range, 4.59–10.72 s full extracts); full extracts of the 3 BAM members stream to SHA-256 = source (`demo.bam` 180.33 s, `demo_normal.bam` 123.41 s, `demo_tumor.bam` 181.59 s at 12T). BAM partial ranges (Wave 13A path): 8/8 byte-identical vs source slices (23.27–56.74 s for non-empty ranges, 0.17 s for empty/clamp; load 7–17), bad requests fail cleanly rc=1–2. Old reader `999bfd1d…` reads the archive (`corpus info` rc=0), extracts the 6 MiB BAM2 `demo.bam` member byte-exactly (69,977,139 B `c48afe5d…` = source, 256.33 s at 12T), and rejects the new FQZ10 T=192 zymo member cleanly (rc=1 `corpus: invalid: decode failed ... fastq-nn quality decode`); Wave 13A/14A readers also read `corpus info` rc=0. Feature verification on `846289b7…`: Wave 13A `corpus range` overflow → rc=2 `corpus: range overflow: offset + length exceeds u64`; `--help` lists `--no-dna-cm`/`--no-lzma`/`--threads`; BAM2 random-access slice `demo_tumor.bam` chr20:17350000-17360000 (raw BAM 7,238,414 B `d2e8bb65…`, 173 records) encodes to 1,817,130 B `6c726949…` (block_size 6,291,456) and decode, `bam2sam`, `get-block` 0+1 concat, `get-record` 4/4 and `get-region` (158 records, 6,698,010 B, `7e2980ea…`) are byte-exact. FQZ10 (Wave 14A): gm default T=128 **76,418,655 B** `829aac1a…` (10 blocks), `ONTZIP_SME=0` 76,417,107 B `30bbdffc…`, `ONTZIP_SME_T=16` 76,417,259 B `928feab1…` byte-identical to canonical T=16, decoded `417e1b94…` = source; zymo with model 155,010,632 B `548bb553…` (19 blocks, T=128), decoded `4fb5bda6…`; 16S with model 270,171,281 B `dc859bd0…` (33 blocks, T=128), decoded `d8ea3349…`; old T=4 containers decode byte-exact on old and new readers, new T=128/T=192 containers are rejected cleanly by the old reader. BAMZ v6 (Wave 14B): tumor 91,593,234 B `dbe4c1b1…` (62 blocks), normal 41,653,647 B `ae0403d0…` (27), demo 30,208,111 B `944a257a…` (21), decoded SHA-256 = raw BAMs (`a1258890…`, `656f95f8…`, `cdb6ed56…`); explicit `--block-size 32M` reproduces tumor 91,470,017 B `edb4dbbc…` and demo 30,126,526 B `5e95373f…`; old binary `999bfd1d…` decodes new 6 MiB containers byte-exactly and the new binary decodes old 32 MiB containers byte-exactly (H2j timings are load-confounded; use the low-load Wave 14B numbers). VCF4 re-measured: GIAB **20,599,877 B** `47738bb6…`, Tier1 **9,795,367 B** `486b74d6…`, SUP **19,668,485 B** `26cb077f…`, decoded SHA-256 = sources. x86-64 Linux runtime verified on GitHub Actions run 53137245545 (head `9b0c78a`, asset sha256 `3b53e1e7…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 57.6 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2j (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B changes).

Earlier build (Wave 14B BAMZ v6 6 MiB default + SME batch worker policy on `main` `3e25cad`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,699,123 B** sha256 `846289b7…`, `build/ontzip-linux` **12,054,816 B** static x86-64 ELF sha256 `3b53e1e7…`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **317/317**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `846289b7…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`), `make linux` ok.

Earlier build (Wave 11+12 H2i final verification on `main` `8e58609`, build base `6d85ab1` = Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8` / Wave 10 H2h `3ecd996`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,666,019 B** sha256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`, `build/ontzip-linux` **12,048,096 B** static x86-64 ELF sha256 `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`), `make linux` ok. Full conformance matrix fresh on `999bfd1d…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T05:44:21Z–07:36:30Z, merged 07:36:57Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped (explicit `--experiment` selection of the 70 runnable experiments; the 31 non-runnable discovery entries H2h listed as skipped are not part of this run), **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=999bfd1d…`; all 129 H2h entries present with identical decoded SHA-256 and only the 9 VCF4 size changes (3 experiments × GIAB/SUP/Tier1) plus 6 added `integrated-cli-bam2-1t`/`integrated-cli-bam2-ref-1t` entries (3 bam corpora each; +102 edge checks, +6 extra checks); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `999bfd1d…` (2027-01-01T06:10:13Z–06:26:18Z, 965 s; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 38/38 (35 previous + new `ontc_dna_cm`, `vcf4_side_streams`, `ontc_bam_range`), audit 46 probes 43 ok / 3 info / 0 defects (2 new observations: top-level `--help` omits `--no-dna-cm`/`--no-lzma`; pre-existing `corpus range` offset+length u64 overflow trap at `src/corpus/cli.blood:220`, not fixed; see `docs/REDTEAM_WAVE4.md` §13.14). Combined 16-member ONTC archive on the final tree **1,583,848,593 B** sha256 `90715720e24c6bc036662fd60197c5bf6e7963d46b719add320da00a62ef4444` (16 members, 3 refs, 174,194 chunks, 212 blocks: 153 raw, 31 zstd, 0 LZMA, 28 DNA-CM; create 1,393.82 s real / 4,313.63 user / 17.50 sys, max RSS 4,540,497,920 B; delta vs Wave 12A archive 1,585,502,696 B `19d4e285…` = −1,654,103 B; vs Wave 11B baseline 1,588,552,216 B `41e44ef4…` = −4,703,623 B). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **2,362.71 s real / 5,452.64 s user / 14.91 s sys, max RSS 2,366,062,592 B** (06:07:41Z→06:47:04Z, load 15.62→26.92). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 41.08 s real / 132.69 user / 0.75 sys / 1,463,517,184 B RSS at `--threads 12` (load 21.79→22.59) and 113.41 s / 113.08 / 0.25 / 394,100,736 B at `--threads 1` (load 22.59→11.15); `chr20.fna` (65,518,244 B) 11.31 s / 35.36 / 0.48 / 1,466,499,072 B at 12T (load 11.15→11.70) and 29.57 s / 29.43 / 0.09 / 393,428,992 B at 1T (load 11.70→10.78); SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12 cases, load 10-24): all 12 byte-exact vs the original source file slice (4×64 KiB main ranges + 0+100 + 50,000,000+131072 + tail clamps 868 / 38,211 / 48,955 B + empty range 0 B `e3b0c442…` + 0+100); 0.17-1.43 s each, max RSS 57.5-346.8 MB. Full extracts streamed to SHA-256 for all 4 routed members match the source (`giab_hg001_happy.vcf.gz` 11.22 s / 359.6 MB RSS, `hg002_sup_wf_sv.vcf.gz` 4.53 s / 816.9 MB, `hg002_sv_tier1_v0.6.vcf.gz` 5.16 s / 305.9 MB, `chrom_acc_pba15156_pileup_A0.bed.gz` 8.96 s / 355.6 MB at `--threads 12`, load 6.75→7.58); full extracts of the 3 BAM members streamed to SHA-256 = source (`demo.bam` 271.30 s / 430.96 user / 1,257,865,216 B RSS, `demo_normal.bam` 233.47 s / 418.88 / 714,129,408 B, `demo_tumor.bam` 329.74 s / 623.29 / 918,110,208 B at `--threads 12`, load 7.58→2.39). BAM partial ranges (Wave 11B path) on the final archive: demo b3 211.76 s / 478.56 user / 770,293,760 B RSS (load 11.27→16.34); normal b0 227.71 s / 760.42 user / 476,299,264 B (load 16.34→15.54); tumor b3 412.72 s / 1,193.81 user / 690,667,520 B (load 15.54→43.91); demo boundary (blocks 0+1) 506.88 s / 752.93 user / 832,028,672 B (load 43.91→37.96); normal boundary 380.99 s / 686.42 user / 775,536,640 B (load 24.87→27.94); tumor boundary 395.94 s / 648.05 user / 1,145,143,296 B (load 27.94→11.09); demo empty 103.44 s / 103.14 user / 679,133,184 B (load 11.09→6.75); demo clamp 102.81 s / 102.56 user / 746,274,816 B (load 6.75→6.75). All 8 outputs byte-identical to the original `corpora/wave2/*.bam` slices (SHA-256 `1017f9a6…`, `941893a3…`, `f76bc4bc…`, `db391fa6…`, `ff5a79ec…`, `210a366a…`, `e3b0c442…`, `41f45e0c…`); bad requests (non-numeric offset/length, negative, missing member, 2^63 with len 0) fail cleanly rc=1-2. Note: the empty/clamp ranges take ~103 s single-thread CPU because `extract_range_ontz_bgzf` materializes the in-memory BAM reference from the ONTC ref member (`demo.fasta` 238 MB / `chr20.fna` 65 MB), which on the final tree are DNA-CM blocks (single-thread DNA-CM decode ~2.4 MB/s: 113.4 s for demo.fasta, 29.6 s for chr20.fna; LZMA in Wave 11B decoded in ~1.7 s). The range slice itself decodes only the overlapping BAM2 blocks; outputs are byte-exact. Wave 11B landing numbers were 86-330 s per range at load 4-26; H2i times are higher because of load 11-44 plus the DNA-CM ref decode. Old readers `bf2b6537…` / `86315f12…` / `4afd26f9…` / `2d1052a7…` reject the archive cleanly (`corpus: invalid: bad block table entry`). VCF4 re-measured on `999bfd1d…`: GIAB **20,599,877 B** (`de5edef1…`), Tier1 **9,795,367 B** (`acb72e39…`), SUP **19,668,485 B** (`787c06c9…`), decoded SHA-256 = source. `--no-dna-cm` chr20.fna archive 14,324,590 B `51045106…` (8 LZMA blocks, 0 DNA-CM; verify OK; extract SHA-256 = source). x86-64 Linux runtime verified on GitHub Actions run 53097702144 (head `dba7c88`, asset sha256 `cc915742…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 commands pass** (failures=0, 88.5 s; every size and SHA-256 matched the captured outputs; the `info` example now runs on `/tmp/ontz-qs/signal.ontz`; Python 46/46 tests). docs/RELEASE_NOTES_v1.0.1.md still describes the v1.0.1 candidate at `3ecd996` (tag/release pending; Wave 11+12 post-candidate changes are summarized in CHANGELOG.md and docs/RESULTS.md).

Earlier build (Wave 10 H2h v1.0.1 candidate — final verification on `5b95cba`, 2027-01-01: Wave 10A libontzip C ABI, Wave 10B `version`/v1.0.1 bump, Wave 10C ONTC parallel block compression + streaming VCF/BED range decode + verify cache/lanes, Wave 10D BAMZ multi-block standalone decode/random access, on Wave 9 H2g `c420996`; Blood v0.0.28): `build/ontzip` 11,533,043 B sha256 `bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432`, `build/ontzip-linux` 11,903,328 B sha256 `2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` 304/304, `selftest` 34/34, legacy conformance 50/50 (16 legacy, 34 current; refreshed for `bf2b6537…`), `make lib` / `make lib-test` ok (15 exported symbols, 13 ctypes tests; `build/libontzip.dylib` 10,153,244 B `e7b0b5b7…`, `build/libontzip.a` 14,870,672 B `7218adad…`), Python 29/29, `make linux` ok; full conformance matrix fresh on `bf2b6537…` (68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, 1,909/1,909 edge-case checks, 66/66 extra checks), red-team suites fresh on `bf2b6537…` (serious_total=0; corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 35/35 (33 + `ontc_stream_range` + `bamz_random_access`), audit 41 probes 40 ok / 1 info / 0 defects), 16-member ONTC archive 1,588,552,216 B sha256 `41e44ef4…` (16 members, 3 refs, 174,357 chunks, 212 blocks; create 1975.38 s real / 4561.50 s user / 15.85 s sys, max RSS 2,222,800,896 B at load 17.07→50.77; verify 1833.32 s real / 4395.22 s user / 11.52 s sys, max RSS 2,381,955,072 B, OK 16/16; 12/12 routed VCF/BED range reads byte-identical to full extracts, 0.15–1.50 s, RSS 48–120 MB under load 45–57), x86-64 Linux runtime verified on GitHub Actions run 53068715636 (asset sha256 `2cfa8746…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). Superseded by the Wave 11+12 H2i final build above; see [RELEASE_NOTES_v1.0.1.md](RELEASE_NOTES_v1.0.1.md) for the final v1.0.1 candidate notes.

Earlier verified build (v1.0.0 release — Wave 9 H2g on `c420996`, 2026-12-31: Wave 9A FQZ10 C SMix2 kernel + transposed 128/64 split pipeline, Wave 9B BAMZ v6 SME decode two-worker batch policy, Wave 9C competitor baselines docs, Wave 9D Python API package, Wave 9E v1.0.0 release readiness, on Wave 8 H2f `00d814e`; Blood v0.0.28):
`build/ontzip` 11,466,707 B sha256 `79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`, `build/ontzip-linux` 11,817,248 B sha256 `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **300/300**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `79bc926c…`), `make linux` ok. H2g final verification on `c420996`: full conformance matrix fresh on `79bc926c…` (2026-12-31T19:38:30Z–2026-12-31T20:58:12Z, 5 queues, merged 2026-12-31T21:01:41Z): **68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped**, every entry `build_sha256=79bc926c…` (new `sig-speed2` experiment; `sig-edge` bench rebuilt on the new tree; `integrated-cli-bam2-1t` / `integrated-cli-bam2-ref-1t` excluded as in H2e/H2f), **1,909/1,909 edge-case checks** and **66/66 extra checks** pass; all red-team suites fresh on `79bc926c…` (2026-12-31T19:40:17Z–19:54:09Z, 832.3 s): **0 serious findings** (corrupt 16 codecs / 28,616 cases: 28,566 clean_fail, 50 accepted_invalid bam2; fuzz 21 targets / 1,856 cases: 1,280 file + 576 payload; stream 22/22; cross_version 47/47 (21 legacy); platform 33/33 with `bamz6_mm6` and `ontc_cram_recipe` `oob=74` all clean fail; audit 39 probes, 38 ok / 1 info / 0 defects; details in `docs/REDTEAM_WAVE4.md` §13.11); x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` run 53027258651 (2026-12-31: asset sha256 verified, `ELF 64-bit LSB executable, x86-64, statically linked, stripped`, selftest 34/34, corpus selftest OK, legacy conformance 50/50 (16 legacy, 34 current), 9 byte-exact round-trips: signal-scm3, fastq, fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2); Python API 16/16 tests. Key sizes re-reproduced on `79bc926c…`: 16-member ONTC v2 archive **1,588,552,216 B** sha256 `41e44ef4…` (174,357 chunks, 212 blocks; BAMZ v6 members; create 2182.70 s real / 4159.46 s user / 39.27 s sys, max RSS 2,078,326,784 B); FST2 plasmid_subset 8M 116,636,621 B `d2f3fee0…`, signal_subset 56,578,012 B `d4712f0b…`, plasmid_556 516,167,464 B, chrom_acc_576 231,325,124 B; BAMZ v6 `bam2 --ref` tumor 91,470,017 B / normal 41,563,780 B / demo 30,126,526 B (decoded raw BAM `a1258890…` / `656f95f8…` / `cdb6ed56…`); FQZ10 76,417,107 B / 155,009,073 B / 270,169,721 B; VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B `8146a4c7…`.

Previous build — Wave 9B BAMZ v6 SME decode two-worker batch policy on `2266bb9` + Wave 9C + Wave 9A FQZ10 speed, 2026-12-31, base `00d814e` = v1.0.0 release + Wave 9D Python API + Wave 9E release readiness, Blood v0.0.28):
`build/ontzip` 11,466,707 B sha256 `79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`, `build/ontzip-linux` 11,817,248 B sha256 `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **300/300**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `79bc926c…`), `make linux` ok. Wave 9B is decoder-only (encoder output bytes unchanged; decoded raw BAM SHA-256 matches v5/v6): `bamz2_container_decode`'s SME batch path now uses two batch workers when a container has at most 16 blocks (each worker's batch fills up to 16 SMOPA columns per GEMM pass; four sparse workers doubled total SMOPA work), cutting 4T BAMZ v6 decode wall time on `demo_tumor.bam` from 350.61 s to **314.19 s** on the final build (**1.116x**, **1.2160 MB/s** raw BAM, decoded SHA `a1258890…`; 311.87 s / 1.2251 MB/s on the pre-rebase Wave 9B build `ea46902c…`, same `bamz2.c`), `demo_normal.bam` from 293.62 s to **212.10 s** (**1.384x**, SHA `656f95f8…`), and `demo.bam` from 241.16 s to **181.34 s** (**1.330x**, SHA `cdb6ed56…`); shared-batch row-split SME teams (team-of-4 / 2x2 / team-of-2) were byte-identical but slower on the full tumor container (421.13 / 374.83 / 365.28 s) and were not landed. Details in the Wave 9B sections of `docs/EXPERIMENTS.md`, `docs/BENCHMARKS.md`, `docs/PLATFORM.md`, and `docs/SPEC.md`.

Previous build — Wave 9A FQZ10 speed on `735bc81` + Wave 9A, 2026-12-31, base `00d814e` = v1.0.0 release + Wave 9D Python API + Wave 9E release readiness, Blood v0.0.28):
`build/ontzip` 11,466,707 B sha256 `dd5668874784ed156192cd3388d41a45a423f6f7a1584b8475b767591a283a5f`, `build/ontzip-linux` 11,817,248 B sha256 `266258c0e6ec46635fd84741af50b0ac529406d7620585af3d1e4619a85d960e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **300/300** (299 + new SMix2 C-vs-reference test), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `dd566887…`), `make linux` ok. Wave 9A FQZ10 (`--codec fastq-nn`) speed on gm24631 4T: encode **56.642 s = 4.354 MB/s**, decode **59.969 s = 4.113 MB/s** (`fqz9-speed` 3.52 -> 4.11 MB/s; host load 2.87 -> 5.88 encode / 5.88 -> 7.38 decode); containers byte-identical to baseline (gm 76,417,107 B `30bbdffc…`, zymo 155,009,073 B `547c9b03…`, 16S 270,169,721 B `e2e2e5da…`, gm200 5,033,608 B `f85b07f2…`), decoded SHA-256 matches raw (`417e1b94…`, `4fb5bda6…`, `d8ea3349…`, `e282f9d8…`); C SMix2 kernel (`src/ffi/smix2_kernel.c`) + transposed 128/64 split pipeline; full details in `docs/BENCHMARKS.md`, `docs/SPEC.md`, `docs/EXPERIMENTS.md`, `docs/PLATFORM.md` Wave 9A. Earlier verified build (superseded by Wave 9B `79bc926c…` and the H2g final verification; the v1.0.0 release build is `79bc926c…` / `4d847616…`).

Earlier verified build — Wave 8 H2f final verification on `00d814e`, 2026-12-31, build base main `caa61a3` + H2f fix `f201204` = Wave 8A2 FST2 C decode kernel + Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28):
`build/ontzip` 11,416,851 B sha256 `fd59bc10c94a525dec5eeaaa291aaa54a49bce8cc8bf351cdabd0930ead345fc`, `build/ontzip-linux` 11,782,048 B sha256 `095e280108643e3a70650e719a918e4dc78c049b384b5bcc96b9d1894457dc1e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **299/299** (298 + 1 new FST2 C-vs-reference test), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `fd59bc10…`), `make linux` ok. H2f final verification on `caa61a3` (Wave 8A2 FST2 C decode kernel + Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R): full conformance matrix fresh on `fd59bc10…` (2026-12-31T03:00:07Z–2026-12-31T04:53:35Z, 5 queues, merged 2026-12-31T04:54:11Z): **67 experiments / 128 entries / 25 corpora, 0 failures, 0 probe failures, 14 skipped**, every entry `build_sha256=fd59bc10…` (3 new FST2 integrated CLI entries `integrated-cli-signal-fst2-4t`, `integrated-cli-pod5-fst2-plasmid-4t`, `integrated-cli-pod5-fst2-chrom-4t`); all red-team suites fresh on `fd59bc10…` (2026-12-31T02:42:28Z–2026-12-31T03:06:08Z): **0 serious findings** (corrupt 16 codecs / 28,616 cases: 28,566 clean_fail, 50 accepted_invalid bam2; fuzz 21 targets / 1,856 cases: 1,280 file + 576 payload; stream 22/22; cross_version 47/47 (21 legacy); platform **33/33** with the new `bamz6_mm6` probe and `ontc_cram_recipe` `oob=74` all clean fail; audit 39 probes, 38 ok / 1 info / 0 defects; details in `docs/REDTEAM_WAVE4.md` §13.10). H2f fix (`f201204`, `src/ffi/bamz2.c`): `bamz2_container_decode` loads the BAMZ v4 decode model for v4 payloads on non-SME hosts (previously only the SME batch worker path reloaded it), fixing legacy `bamz4` fixtures on x86-64 Linux and arm64 without SME (pre-H2f builds `49109b2a…` / `97b5583b…` failed `bamz4` with `CodecError.ChecksumMismatch` in GitHub Actions run 52885828860); x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` run 52886454198 (2026-12-31: asset sha256 verified, `ELF 64-bit LSB executable, x86-64, statically linked, stripped`, selftest 34/34, corpus selftest OK, legacy conformance 50/50 (16 legacy, 34 current), 9 byte-exact round-trips: signal-scm3, fastq, fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2). Key sizes re-reproduced on `fd59bc10…`: 16-member ONTC v2 archive **1,588,552,216 B** sha256 `41e44ef4…` (174,357 chunks, 212 blocks; BAMZ v6 members; create 2828.46 s real / 4330.75 s user / 24.57 s sys, max RSS 2,013,151,232 B) — 1,495,879 B smaller than the Wave 8D archive 1,590,048,095 B `6a539e66…` (created on BAMZ v5 before Wave 8C landed: unique bytes -1,553,248 B = the three bam2 member savings 920,641 + 404,663 + 227,944; blocks_comp -1,495,786 B, metadata -93 B); Wave 7A joint archive on the ONTC v2 writer **105,824,256 B** sha256 `cfb3f536…` (3 members, 83 chunks, 16 blocks, verify OK 3/3; Wave 7A v1 archive 107,161,847 B `aded78c0…`); FST2 plasmid_subset 8M 116,636,621 B `d2f3fee0…`, signal_subset 56,578,012 B `d4712f0b…`, plasmid_556 516,167,464 B, chrom_acc_576 231,325,124 B; BAMZ v6 `bam2 --ref` tumor 91,470,017 B / normal 41,563,780 B / demo 30,126,526 B (decoded raw BAM `a1258890…` / `656f95f8…` / `cdb6ed56…`); FQZ10 76,417,107 B; VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B `8146a4c7…`.

**Wave 9C competitor baselines refresh (2026-12-31, docs only, build `fd59bc10…`, codec code unchanged):** same-file competitor baselines re-measured on the exact corpus files; full dated tables and commands are in [docs/benchmarks/specialized_baselines.md](benchmarks/specialized_baselines.md) and the Wave 9C section of [docs/BENCHMARKS.md](BENCHMARKS.md). Competitor rows in the baseline tables below are updated where Wave 9C changed a value (CoLoRd gm 90,024,164 B, zymo 183,765,563 B, 16S 310,677,608 B; fresh BGZF/CRAM rows; bzip2 -9 POD5); historical ONTZ rows are retained.

Previous build — Wave 8A2 FST2 C decode kernel, 2026-12-31, base main `75b04c9` = Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28):
`build/ontzip` 11,416,851 B sha256 `49109b2a4155f52f1822a61768068fed51ca3e305f5639ecfbedd683d95b4900`, `build/ontzip-linux` 11,781,856 B sha256 `97b5583b64df34c6279f433919cc5941994415cd4a63c9f883ca2882ce19ae39`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **299/299** (298 + 1 new FST2 C-vs-reference test), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `49109b2a…`), `make linux` ok. Wave 8A2 replaces the FST2 Blood scalar decode hot path with the C kernel `src/ffi/fst2_kernel.c` (`fst2_decode_chunk_c` / `fst2_decode_group4_c`, 4-lane interleaved chunks, packed fc/SYMINFO tables, branchless rANS renorm) wired through the existing `ontzip.signal.scm3.ScmC` extern service; the Blood reference decoder remains reachable as `decode_into_ref` and is cross-checked by the new test. FST2 containers and all existing codec outputs are byte-identical to Wave 8A/8C (plasmid_subset.ontr 8M 116,636,621 B sha256 `d2f3fee0…`, signal_subset.ontr 56,578,012 B `d4712f0b…`, plasmid_556.pod5 516,167,464 B, chrom_acc_576.pod5 231,325,124 B); old readers reject `FST2` cleanly (`CodecError.BadMagic`), `--codec auto` defaults unchanged. FST2 decode (`bench --codec signal-fst2 --block-size 8M`, shared host load 3.1–4.3): `plasmid_subset.ontr` 1T 392.1, 4T 1006.2, 8T **1291.9**, 12T **1320.7** MB/s (Wave 8A Blood port 170.8/360.5/499.9/522.1 = 2.3–2.8×; S13 prototype 194.8/661.9/1066.1/1174.1); `signal_subset.ontr` 1T 243.5, 4T 846.8, 8T **1467.7**, 12T **1459.5** MB/s (Wave 8A 88.7/269.6/462.5/452.3 = 2.7–3.2×); POD5 FST2 8T 249.9 MB/s plasmid_556, 215.8 chrom (Wave 8A 82.0/102.1). Same-window 8T comparisons (load 2.1–3.7): plasmid SCM3 910.6 / SFSH 1998.4; signal SCM3 1808.0 / SFSH 2673.1; POD5 plasmid_556 SCM3 208.6 / SFSH 335.7; chrom SCM3 247.6 / SFSH 364.9. FST2 reaches the 1 GB/s-class target on ONTR at 8T/12T (1.1–1.2× the S13 prototype's 8T/12T plasmid numbers) but remains slower than SFSH 8T on every corpus and 0.48–0.94% larger than SCM3 8M (SCM3 8T also beats FST2 on signal/chrom), so `--codec auto` is unchanged.

Previous build — Wave 8F ONTC metadata OOB bounds checks for D26, 2026-12-31, base main `8090544` = Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28): `build/ontzip` **11,400,195 B** sha256 `efd16408cebbcbd145ea090cd476869b64ad370133da761f0333be3b41137d12`, `build/ontzip-linux` **11,768,160 B** sha256 `0cea52fc3a243cf0807c20b7242ab75ddd465603c8395d94b9a95906835e3ccd`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **292/292**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `efd16408…`), `make linux` ok. D26 fix: `open_archive` now bounds-checks every ONTC v1/v2 metadata length field before indexing — member path/codec/ref/needed-contig strings, member/ref/chunk/block counts, chunk-id list and varint ids (5-byte/35-bit cap), chunk-table and block-table counts, recipe length (kind 6/7), header meta_off/comp_len/raw_len, ref member index/contig ranges, and chunk/block table entries — so crafted out-of-bounds metadata with recomputed CRCs returns clean `CorpusError.Invalid` (CLI exit 1, e.g. `corpus: invalid: metadata truncated: recipe`) with no `bounds_check` trap; valid archive bytes are unchanged. Regression tests: 4 new ONTC tests in `tests/corpus_tests.blood` (v2 tiny archive + metadata OOB, kind 6 BFQ1 recipe OOB, kind 7 CRR1/gzip/BGZF/ONTZ+BGZF range recipe OOB, legacy v1 fixture OOB); `ontc_cram_recipe` platform probe now crafts ONTC v1/v2 metadata OOB cases (`oob=74` all clean fail). Red-team suites refreshed on `efd16408…` (counts in `docs/REDTEAM_WAVE4.md` §13.9).

Previous build — Wave 8C BAMZ v6 AUX_MM predict-from-SEQ, 2026-12-31, base main `eb79ec7` = Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28):
`build/ontzip` 11,400,195 B sha256 `be044e7e89d7cceb6be052928607436f4d7b729bb20057992621d2cc46f60560`, `build/ontzip-linux` 11,763,872 B sha256 `4905e9157dd3121f635bfa55e04ad9bcaf2d6016f84dbc2b328579e2daa31086`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` 288/288 (287 + 1 net new test), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; new `bamz5` fixture), `make linux` ok. BAMZ v6 (`--codec bam2`, payload `BAMZ` version 6; v5 decode-only): `demo_tumor.bam` 92,390,658 -> **91,470,017 B** (-920,641 B, -0.9965%), `demo_normal.bam` 41,968,443 -> **41,563,780 B** (-404,663 B, -0.9642%), `demo.bam` 30,354,470 -> **30,126,526 B** (-227,944 B, -0.7509%); decoded raw BAM SHA-256 `a1258890…` / `656f95f8…` / `cdb6ed56…` matches v5. Details in the Wave 8C sections of `docs/SPEC.md`, `docs/BENCHMARKS.md`, and `docs/EXPERIMENTS.md`.

Previous build — Wave 8D ONTC v3 headroom pass, 2026-12-31, base main `b97b2d1`:
`build/ontzip` 11,400,179 B sha256 `6da6bf75343573af…`, `build/ontzip-linux` 11,751,072 B
sha256 `44de8539faf6c343…`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice),
`blood test --timeout 120` **287/287** (284 + 3 new corpus tests), `selftest` 34/34, legacy
conformance 49/49 (15 legacy, 34 current; refreshed for `6da6bf75343573af…`), `make linux` ok. ONTC
archive **version 2** (header version byte 2; v1 archives remain readable, old readers fail
cleanly with `corpus: invalid: bad version`): per-block zstd-19/LZMA choice (`BLOCK_LZMA = 2`,
append-only; `--no-lzma` opt-out), compact metadata (zigzag-delta varint chunk ids, 4 B/chunk
raw-length table, LZMA/zstd metadata compression), and ONTZ VCF4 routing for the two HG002 SV
VCFs. Full 16-member archive **1,590,048,095 B** sha256 `6a539e66387a4a99…` vs Wave 7C
**1,610,350,362 B** (`0591251f…`) = **-20,302,267 B (-1.261%)** (metadata -5,438,094 B; blocks
-14,864,173 B); `corpus verify --threads 12` OK 16/16.

Previous build — Wave 8A FST2 fast signal tier on main `c1a2d3e`, 2026-12-31, Blood v0.0.28:
`build/ontzip` 11,383,475 B sha256 `8c7254d9639581c5…`; `build/ontzip-linux` 11,733,216 B
sha256 `6d23e19ee916171b…`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice),
`blood test --timeout 120` **284/284** (276 + 8 FST2 tests), `selftest` 34/34, legacy
conformance 49/49 (15 legacy, 34 current; refreshed for `8c7254d9…`), `make linux` ok. Wave 8A
adds the append-only `FST2` v1 payload magic (codec ID 1, `--codec signal-fst2` /
`--signal-mode fst2`; ONTR input, POD5 via `--codec pod5 --signal-mode fst2`); existing codec
outputs are byte-identical to the previous build, old readers reject `FST2` cleanly
(`CodecError.BadMagic`), `--codec auto` defaults are unchanged. FST2 sizes: `plasmid_subset.ontr`
116,636,621 B (6.3866 b/s, +0.94% vs SCM3 8M), `signal_subset.ontr` 56,578,012 B (6.5505 b/s,
+0.48% vs SCM3 8M), `plasmid_556.pod5` 516,167,464 B (6.3127 b/s, +0.87% vs SCM3 8M),
`chrom_acc_576.pod5` 231,325,124 B (6.5449 b/s, +0.50% vs SCM3 8M). Previous build (Wave 7C
H2e + Wave 8R on main `c1a2d3e`): `build/ontzip` 11,333,923 B sha256 `8494d77e…`;
`build/ontzip-linux` 11,700,128 B sha256 `b2883590…`; 276/276 tests; conformance 125/125
entries and red-team 0 serious fresh on `8494d77e…`.

> **Historical snapshot note (Wave 5G, 2026-12-29; refreshed Wave 6 H2d, 2026-12-30; refreshed
> for Wave 7C H2e, 2026-12-31; refreshed for Wave 8 H2f, 2026-12-31; refreshed for Wave 9 H2g,
> 2026-12-31; refreshed for Wave 10 H2h, 2027-01-01):** this page preserves the
> Wave 1–3 results and build/commit notes below (Wave 3 build `a3fb584c…`, 3,304,275 B).
> **Current build (Wave 11+12 H2i final verification on main `8e58609`, build base `6d85ab1`, 2027-01-01: Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8` / Wave 10 H2h `3ecd996`; Blood v0.0.28):**
> `build/ontzip` **11,666,019 B** sha256 `999bfd1d…`, `build/ontzip-linux` **12,048,096 B** sha256 `cc915742…`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy conformance 50/50 (refreshed for `999bfd1d…`), Python 46/46, `make lib-test` 13/13, `make linux` ok; full conformance matrix and red-team suites fresh on `999bfd1d…` (`serious_total=0`; platform 38/38, audit 46 probes 43 ok / 3 info / 0 defects); combined 16-member ONTC archive **1,583,848,593 B** sha256 `90715720…` (153 raw, 31 zstd, 0 LZMA, 28 DNA-CM; `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **2,362.71 s real / 5,452.64 s user / 14.91 s sys, max RSS 2,366,062,592 B** (06:07:41Z→06:47:04Z, load 15.62→26.92). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 41.08 s real / 132.69 user / 0.75 sys / 1,463,517,184 B RSS at `--threads 12` (load 21.79→22.59) and 113.41 s / 113.08 / 0.25 / 394,100,736 B at `--threads 1` (load 22.59→11.15); `chr20.fna` (65,518,244 B) 11.31 s / 35.36 / 0.48 / 1,466,499,072 B at 12T (load 11.15→11.70) and 29.57 s / 29.43 / 0.09 / 393,428,992 B at 1T (load 11.70→10.78); SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12 cases, load 10-24): all 12 byte-exact vs the original source file slice (4×64 KiB main ranges + 0+100 + 50,000,000+131072 + tail clamps 868 / 38,211 / 48,955 B + empty range 0 B `e3b0c442…` + 0+100); 0.17-1.43 s each, max RSS 57.5-346.8 MB. Full extracts streamed to SHA-256 for all 4 routed members match the source (`giab_hg001_happy.vcf.gz` 11.22 s / 359.6 MB RSS, `hg002_sup_wf_sv.vcf.gz` 4.53 s / 816.9 MB, `hg002_sv_tier1_v0.6.vcf.gz` 5.16 s / 305.9 MB, `chrom_acc_pba15156_pileup_A0.bed.gz` 8.96 s / 355.6 MB at `--threads 12`, load 6.75→7.58); full extracts of the 3 BAM members streamed to SHA-256 = source (`demo.bam` 271.30 s / 430.96 user / 1,257,865,216 B RSS, `demo_normal.bam` 233.47 s / 418.88 / 714,129,408 B, `demo_tumor.bam` 329.74 s / 623.29 / 918,110,208 B at `--threads 12`, load 7.58→2.39). BAM partial ranges (Wave 11B path) on the final archive: demo b3 211.76 s / 478.56 user / 770,293,760 B RSS (load 11.27→16.34); normal b0 227.71 s / 760.42 user / 476,299,264 B (load 16.34→15.54); tumor b3 412.72 s / 1,193.81 user / 690,667,520 B (load 15.54→43.91); demo boundary (blocks 0+1) 506.88 s / 752.93 user / 832,028,672 B (load 43.91→37.96); normal boundary 380.99 s / 686.42 user / 775,536,640 B (load 24.87→27.94); tumor boundary 395.94 s / 648.05 user / 1,145,143,296 B (load 27.94→11.09); demo empty 103.44 s / 103.14 user / 679,133,184 B (load 11.09→6.75); demo clamp 102.81 s / 102.56 user / 746,274,816 B (load 6.75→6.75). All 8 outputs byte-identical to the original `corpora/wave2/*.bam` slices (SHA-256 `1017f9a6…`, `941893a3…`, `f76bc4bc…`, `db391fa6…`, `ff5a79ec…`, `210a366a…`, `e3b0c442…`, `41f45e0c…`); bad requests (non-numeric offset/length, negative, missing member, 2^63 with len 0) fail cleanly rc=1-2. Note: the empty/clamp ranges take ~103 s single-thread CPU because `extract_range_ontz_bgzf` materializes the in-memory BAM reference from the ONTC ref member (`demo.fasta` 238 MB / `chr20.fna` 65 MB), which on the final tree are DNA-CM blocks (single-thread DNA-CM decode ~2.4 MB/s: 113.4 s for demo.fasta, 29.6 s for chr20.fna; LZMA in Wave 11B decoded in ~1.7 s). The range slice itself decodes only the overlapping BAM2 blocks; outputs are byte-exact. Wave 11B landing numbers were 86-330 s per range at load 4-26; H2i times are higher because of load 11-44 plus the DNA-CM ref decode.); VCF4 GIAB 20,599,877 B / Tier1 9,795,367 B / SUP 19,668,485 B; x86-64 Linux runtime verified on GitHub Actions run 53097702144; see the H2i section at the end of this page and `docs/REDTEAM_WAVE4.md` §13.14. `docs/RELEASE_NOTES_v1.0.1.md` describes this H2i-verified v1.0.1 candidate (`main` `8e58609`); the v1.0.1 tag and GitHub release are created by the Captain after the owner's go-ahead.
> Earlier build (Wave 10 H2h v1.0.1 candidate on main `5b95cba`: Wave 10A libontzip C ABI,
> Wave 10B `version`/v1.0.1 bump, Wave 10C ONTC parallel block compression + streaming VCF/BED
> range decode + verify cache/lanes, Wave 10D BAMZ multi-block standalone decode/random access,
> on Wave 9 H2g `c420996`; Blood v0.0.28): `build/ontzip` **11,533,043 B** sha256
> `bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432`, `build/ontzip-linux`
> **11,903,328 B** sha256
> `2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef`; full conformance matrix
> fresh on `bf2b6537…` (68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, 1,909/1,909 edge-case checks, 66/66 extra checks), all 129 H2g entries byte-identical; red-team suites fresh on
> `bf2b6537…` (`serious_total=0`; corrupt 16/28,616, fuzz 21/1,856, stream 22/22, cross_version
> 47/47, platform 35/35, audit 41 probes 40 ok / 1 info / 0 defects); 16-member ONTC archive
> 1,588,552,216 B `41e44ef4…` verify OK 16/16; x86-64 Linux runtime verified on GitHub Actions
> run 53068715636; Python 29/29; `make lib`/`make lib-test` ok. Superseded by the Wave 11+12 H2i
> final build above.
> The v1.0.0 release build was the Wave 9 H2g final verification on main `c420996` (Wave 9A FQZ10
> C SMix2 kernel + transposed 128/64 split pipeline, Wave 9B BAMZ v6 SME decode two-worker
> batch policy, Wave 9C competitor baselines, Wave 9D Python API, Wave 9E release readiness; on
> Wave 8 H2f `00d814e`; Blood v0.0.28): `build/ontzip` 11,466,707 B
> sha256 `79bc926c…`, `build/ontzip-linux` 11,817,248 B sha256 `4d847616…`; full conformance
> matrix fresh on `79bc926c…` (2026-12-31T19:38:30Z–2026-12-31T20:58:12Z, merged 2026-12-31T21:01:41Z): 68 experiments /
> 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, every entry
> `build_sha256=79bc926c…`, 1,909/1,909 edge-case checks and 66/66 extra checks pass; all
> red-team suites fresh on `79bc926c…` (0 serious; corrupt 16
> codecs / 28,616 cases, 50 accepted_invalid bam2; fuzz 21 targets / 1,856 cases; stream
> 22/22; cross_version 47/47; platform 33/33 with `bamz6_mm6` and `ontc_cram_recipe` `oob=74`; audit 39 probes,
> 38 ok / 1 info / 0 defects); key sizes re-reproduced on `79bc926c…`: 16-member ONTC v2
> archive 1,588,552,216 B `41e44ef4…` (174,357 chunks, 212 blocks; BAMZ v6 members; create
> 2182.70 s real / 4159.46 s user / 39.27 s sys, max RSS 2,078,326,784 B), Wave 7A joint archive on the ONTC v2 writer
> 105,824,256 B `cfb3f536…` (v1 107,161,847 B `aded78c0…`); x86-64 Linux runtime verified on
> GitHub Actions run 53027258651 (asset sha256 verified, selftest 34/34, corpus selftest OK,
> legacy conformance 50/50, 9 byte-exact round-trips). Earlier verified build — Wave 8 H2f
> final verification on main `00d814e` (build base `caa61a3` + H2f fix `f201204`): `build/ontzip`
> 11,416,851 B sha256 `fd59bc10…`, `build/ontzip-linux` 11,782,048 B sha256 `095e2801…`
> (Linux run 52886454198; pre-fix `97b5583b…` failed `bamz4` in run 52885828860, fixed in
> `f201204`). Previous build is the Wave 7C H2e
> final verification on main `428fc7e` (Blood v0.0.28 upgrade on base main `ec03fac` = Wave 6A
> FQZ10 + Wave 6B BAMZ v5 + Wave 6C VCF4 + Wave 6E ONTC v2 + Blood v0.0.26 upgrade + Wave 7A
> ONTC joint FASTQ+BAM recipe BFQ1 + Wave 6 H2d final verification + Wave 7C ONTC cross-member
> CRAM recipe `CRR1` + Blood v0.0.28 upgrade; H2e commit rebased onto `b9e9c2f` = Wave 8R
> docs on `6379e87` code: LICENSE/third-party docs, README daily-driver matrix, x86-64 Linux
> runtime verification, x86-64 scalar SCM/SF decode fixes): `build/ontzip` 11,333,923 B
> sha256 `8494d77e…`, `build/ontzip-linux` 11,699,040 B sha256 `65082148…` on `428fc7e`
> (superseded on x86-64 after it failed 8/49 legacy fixtures; fixed in `6379e87`;
> byte-identical macOS rebuild on `6379e87`: `8494d77e…`; `make linux` on `6379e87`:
> 11,700,128 B sha256 `b2883590…`, x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` (run 52866886525, 2026-12-31: asset sha256 verified, selftest 34/34, corpus selftest OK, legacy conformance 49/49, 7 byte-exact round-trips; first run 52817184646 failed 8/49 legacy fixtures before the x86-64 scalar-path fixes in `6379e87`)), `blood check` ok, `blood lint` 0 findings (1 advice),
> `blood test --timeout 120` 276/276, `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34
> current; refreshed for `8494d77e…`), `make linux` ok; `blood pkg update` moved the `verify`
> pin to `refs/tags/v0.0.28`; `blood rewrite --to 0.0.28 --from 0.0.26` reports 0 files would
> change; encoder outputs byte-identical to the v0.0.26 build of the same tree (28/28 A/B
> fixture/codec cases + 11-member ONTC tiny archive 150,231 B `1a6d72ea…` + corpus encodes).
> Full conformance matrix fresh on `8494d77e…` (64 experiments / 125 entries / 25 corpora, 0
> failures, 0 probe failures, 14 skipped, every entry `build_sha256=8494d77e…`, 34/34 key-size
> checks match; 2026-12-30T20:55:45Z–23:00:28Z, merged 2026-12-31T00:04:57Z); all red-team
> suites fresh on `8494d77e…` (0 serious findings; corrupt 15 codecs / 27,437 cases, 50
> accepted_invalid bam2; fuzz 20 targets / 1,768 cases; stream 21/21; cross_version 47/47;
> platform 32/32 with the new ONTC kind 7 `ontc_cram_recipe` probe; audit 39 probes, 38 ok / 1
> info / 0 defects; 2026-12-30T19:04:57Z–19:18:51Z). Key sizes re-reproduced on `8494d77e…`:
> Wave 7C 16-member ONTC archive 1,610,350,362 B (`0591251f…`) and Wave 7A joint archive
> 107,161,847 B (`aded78c0…`) byte-identical; ONTC v2 1,724,511,114 B (`678a5f92…`) is the
> historical `718cb91` baseline (BAMZ v4/VCF3/FQZ9) and is not byte-reproducible on current
> writers. Finding D26 (fixed in Wave 8F): crafted ONTC metadata with out-of-bounds length fields traps
> `bounds_check` in `open_archive` (pre-existing, not in the default suite; repro script in
> the H2e report handoff). Previous build (Blood v0.0.26, 2026-12-30, Wave 7C on `13f6794`;
> measured on Blood v0.0.26): `build/ontzip` 11,583,107 B sha256 `3eba740b…`,
> `build/ontzip-linux` 11,681,008 B sha256 `d3791f60…`, `blood test --timeout 120` 276/276,
> `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current); full 16-member ONTC
> archive with the CRAM recipe 1,610,350,362 B (`0591251f…`) = -114,160,752 B (-6.620%) vs
> ONTC v2 1,724,511,114 B (`678a5f92…`), verify OK 16/16. Previous build (Wave 6 H2d final
> verification on `f4d7613` = Wave 6 + Wave 7A, Blood v0.0.26): `build/ontzip` 11,515,395 B
> sha256 `1378263d…`, `build/ontzip-linux` 11,572,696 B sha256 `019cbbab…`, `blood test
> --timeout 120` 274/274, `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current),
> conformance 125/125 entries fresh on `1378263d…`, red-team 0 serious fresh on `1378263d…`;
> superseded by H2e above. Historical builds: Blood v0.0.26 upgrade on `88c67fb`
> (`build/ontzip` 11,482,227 B sha256 `30f2587b…`, `build/ontzip-linux` 11,528,344 B sha256
> `a0bd169e…`, `blood test` 272/272); Wave 5 H2c on integrated Wave 5 main `718cb91`:
> `build/ontzip` 10,209,715 B sha256 `dedfa4da…`, `build/ontzip-linux` 10,284,304 B sha256
> `d7f5c97c…`, `blood test` 268/268, `selftest` 34/34, legacy conformance 48/48, conformance
> 125/125 entries on `dedfa4da…`, red-team 0 serious.
> Current numbers: signal max SCM3 64M 56,092,001 B / 32M 56,143,543 B / 8M 56,307,718 B (SCM1
> historical/decode-only); FASTQ best FQZ10 76,417,107 B (gm) / 155,009,073 B (zymo) /
> 270,169,721 B (16S), FQZ10 v2 gm 77,933,887 B (FQZ9 77,103,847 B / 155,630,021 B /
> 287,299,511 B / v2 78,225,912 B historical), FQZ4 v2 64M 85,626,905 B (FQZ4 v1 81,940,062 B
> historical/decode-only); VCF4 20,601,834 B (GIAB) / 10,469,194 B (Tier 1) / 20,639,970 B
> (SUP) (VCF3 21,033,368 B / VCF1 28,733,704 B historical); BAMZ v5 92,389,944 B (tumor, 32 MiB
> blocks; v4 93,540,363 B historical); Parquet table FASTQ 84,034,209 B archive / 84,033,981 B
> core, SAM `--ref` 109,755,205 B / 109,754,545 B core, no-ref 117,063,668 B / 117,063,008 B
> core; F5Z3 92,943,292 B, B5Z3 PAF 91,908,126 B, B5Z3 uhr 644,903,446 B; ONTC v2 archive
> 1,724,511,114 B; ONTC joint FASTQ+BAM archive (Wave 7A) 107,161,847 B.
> **Compatibility note (Wave 4A, 2026-12-28):** current compatibility status is in
> [COMPATIBILITY.md](COMPATIBILITY.md): FQZ6, VCF1/VCF2, BEDZ v1, BAMZ v2/v3, SF01 v1, and SFMD
> v2 payloads now decode (decode-only); the table archive magic is `PQTZ` (older text below says
> `PQT1`).
> **Historical body note:** the detailed tables and Wave 1–5 codec notes below were measured on
> earlier builds (FQZ9/VCF3/BAMZ v4/Wave 5) and are retained as historical records; Wave 6
> current values (FQZ10, BAMZ v5, VCF4, ONTC v2) and the Wave 7C H2e final verification are
> summarized above and in [BENCHMARKS.md](BENCHMARKS.md), [SPEC.md](SPEC.md), and
> [conformance/](conformance/README.md).


This page holds the detailed benchmark tables, baseline comparisons, verification
details, and cross-compile notes that were previously on the README front page.
The front page is now a concise overview; everything here is preserved verbatim
(updated to the final Wave 3 build `a3fb584c…` where noted).

Authoritative sources: [BENCHMARKS.md](BENCHMARKS.md) (full tables and floor
analysis), [benchmarks/](benchmarks/) (leaderboards and specialized baselines),
[conformance/](conformance/) (conformance + red-team results), [EXPERIMENTS.md](EXPERIMENTS.md)
(hypothesis ledger), and [DATASETS.md](DATASETS.md) (corpus provenance and hashes).

## Status and targets (honest accounting)

**Status (2026-12-27, Wave 3 — commit 387ca2e0).** The ONTZ v1 container, streaming/parallel pipeline,
CLI (`enc`/`dec`/`info`/`bench`/`selftest`/`pod5-to-ontr`/`table enc|dec`), CRC32C/XXH64 with
hardware CRC32C (`src/checksum_hw.c`, 14.1 GB/s), POD5 C reader, signal codecs (`SEDG`, `SCM1`,
`SCM2`, `SCM3`, `SLVL`, `SFSH` rANS/Rice, `SDW1`, `SFST`, legacy `SKAL`), FASTQ codecs (`FQZ1`,
`FQZ4` v1/v2, `FQZ3`, `FQZ5` `fastq-cons`/`fqz5`, `FQZR` `--ref`, legacy `FQZ2`), BAM codecs
(`BAMZ` v1 `--codec bam` rANS fast path, `BAMZ` v2 `--codec bam2` learned quality model), VCF
(`VCF1`/`VCFR`), native POD5 (`P5MD`/`P5SG`/`P5FB` with SCM3), Parquet table mode (`PQT1`), and
static Linux cross-compile are committed (387ca2e0). Root tests: **180/180** pass;
`selftest` **10/10**; `blood check` ok; `blood lint` **0 findings**; `pod5-to-ontr --stride 4`
reproduces `corpora/signal_subset.ontr` byte-exactly; `build/ontzip` is **3,304,275 B** (sha256
`a3fb584c…`); `make linux` builds a **3,661,264 B** static x86-64 ELF (sha256 `494792f8…`,
vendored zstd 1.5.7, BLOOD_CPU=x86-64-v3). Workspace `du -sh ~/ontzip` = **3.4 GB**
(< 4.8 GB cap). FQZ4 (cm) hardening landed (4 trap classes fixed: header/length bounds, SMix
capacity + `total`/`n` validation, varint bounds and shift guard; 6 regression tests in
`tests/fastq_cm_tests.blood`), and `--codec auto` validates the ONTR prefix and falls back to
generic DELTA/STORE on malformed ONTR (explicit `--codec signal` still rejects it).

**Targets vs measured reality (honest accounting).** The original goals — ≥ 20–40% below VBZ on
signal and ≥ 30–50% below zstd -19 on FASTQ — are **not physically reachable on this corpus**
and were **not met**. Signal's causal floor is ~6.55–6.62 bits/sample (vs VBZ 6.927); the best
signal codec **SF v3** reaches **6.09998 bits/sample on plasmid (498,773,529 B, -9.97% vs VBZ,
-9.90% vs FLAC -8)** and **SF ss_128 6.4454 bits/sample on ONTR (55,669,815 B, -6.95% vs VBZ,
-6.06% vs FLAC -8)**; the best non-neural causal codec **SCM3** reaches **56,092,001 B = 6.4942
b/s at 64M** (-6.25% vs VBZ, -5.35% vs FLAC -8; SCM1 56,071,332 B = 6.4918 b/s was the pre-SCM3
value and is historical/decode-only), and native pod5 SCM3 reaches **511,722,541 B = 6.2583 b/s**
on plasmid (-7.63% vs VBZ, -7.56% vs FLAC -8) and **230,175,242 B = 6.5124 b/s** on chrom at 8M /
**229,329,414 B = 6.4885 b/s** at 64M; the <55 MB / >300 MB/s 1T targets were not met. FASTQ's
measured causal floor is **82.14 MB** (vs zstd -19 98,851,859 B = ~17% headroom); the best codec
**FQZ9** (`--codec fastq-nn`) reaches **77,103,847 B = 5.0144 bits/base = 22.00% below zstd -19
= 9.37% below SPRING** (meeting the Phase 2 < 80 MB target), current **FQZ4 v2** 64M is
85,626,905 B (FQZ4 v1 81,940,062 B = 5.3289 bits/base, 17.11% below zstd -19, 3.7% below SPRING,
3.3–4.0 MB/s, 1.29–1.44 GB RSS is historical/decode-only), and the best fast codec **FQZ1**
reaches **87,700,166 B = 5.703 bits/base = 11.3% below zstd -19** at the default 8 MiB blocks
(424 MB/s 1T, 26.5 MB RSS; +3.1% vs SPRING). Wave 3 **FQZ5** (`--codec fastq-cons`) reaches
**304,824,907 B** on 16S (-1.88% vs CoLoRd) and **168,120,059 B** on zymo (-8.51% vs CoLoRd),
and the **R3** learned quality experiment reaches **77,826,106 B** on gm24631 (-5.021% vs FQZ4,
below 78 MB, at 0.40/0.38 MB/s, not integrated). **Phase 2 targets** (signal < 45 MB / < 5.2
bits/sample; FASTQ < 80 MB): FASTQ < 80 MB is met by FQZ9 (77.10 MB); signal is **not reached**:
the free-side-info signal noise floor is 5.11–5.17 bits/sample (44.2–44.6 MB), but paying for
the per-dwell sigma bucket alone costs 5.4547 bits/sample = 47.11 MB, and the best causal codec
is SF v3 6.09998 bits/sample on plasmid / SF ss_128 6.4454 on ONTR (SCM1 6.4918 was the best
non-neural causal codec); FASTQ's best causal floor is 82.14 MB and FQZ9 77.10 MB is below it,
with cross-read overlap dead at 0.04x coverage. **Phase 3
speed targets** are met by `signal-speed` (SFSH rANS): 602–704 MB/s 1T decode, 2.64–2.92 GB/s
at 8T at 2 MiB blocks (3.46 GB/s devnull observed under lower load), streaming RSS 51.1–61.1 MB
at 8T 2 MiB (all measured streaming configurations ≤ 64.1 MB / 61.1 MiB). Wave 3 BAMZ v2
(`--codec bam2`) beats CRAM v3.1 by 10%+ on all three BAM corpora (**96,243,396 / 43,297,186 /
35,435,672 B** with `--ref`, -12.67% / -10.18% / -34.30%) at ~0.4 MB/s 1T; BAMZ v1 rANS
(`--codec bam`) is the fast path (222 MB/s 1T / 570 MB/s 4T, 109,754,801 / 48,523,856 /
38,859,980 B). Verified baseline numbers (including specialized FLAC/SPRING/CoLoRd/BGZF),
the full leaderboard, and floor analysis are in [docs/BENCHMARKS.md](BENCHMARKS.md); the
hypothesis ledger with rejected ideas is [docs/EXPERIMENTS.md](EXPERIMENTS.md). Every
number in this document names the command that produced it.

## Corpus

| File | Bytes | Content |
|---|---:|---|
| `corpora/chrom_acc_576.pod5` | 245,311,232 | 966 reads, 282,753,070 samples, R10.4.1 5 kHz |
| `corpora/signal_subset.ontr` | 138,208,120 | 242 reads (every 4th), 69,097,518 samples, 138,195,036 raw sample bytes |
| `corpora/gm24631_271.fastq.gz` | 111,565,984 | 3,886 reads, 123,012,560 bases, 246,637,171 raw FASTQ bytes |
| `corpora/signal_baselines.json` | 306 | exact baseline numbers |
| `corpora/wave2/zymo_gut_200k.fastq.gz` | 284,634,034 | Wave 2 Zymo gut mock: 200,000 reads, 317,695,885 bases, 711,760,223 raw FASTQ bytes |
| `corpora/wave2/bact_16s_barcode05.fastq` | 1,039,248,644 | Wave 2 16S amplicon: 334,571 reads, 512,598,331 bases |
| `corpora/wave2/demo_tumor.bam` | 207,601,904 | Wave 2 ONT chr20 aligned BAM: 14,990 records, 224,493,646 bases |
| `corpora/wave2/demo_normal.bam` | 90,012,452 | Wave 2 ONT chr20 aligned BAM: 7,642 records, 97,084,654 bases |
| `corpora/wave2/demo.bam` | 69,977,139 | Wave 2 ONT chr6/chr20/chrM aligned BAM: 6,632 records, 71,428,107 bases |
| `corpora/wave2/chr20.fna` | 65,518,244 | GRCh38 chr20 reference |
| `corpora/wave2/demo.fasta` | 238,627,688 | chr6/chr20/chrM reference for `demo.bam` |
| `corpora/wave2/plasmid_556.pod5` | 556,222,416 | Wave 2 native POD5: 208 reads, 654,130,945 samples, 1,308,261,890 raw int16 bytes |

Wave 2/3 workspace: `du -sh ~/ontzip` = 3.4 GB (< 4.8 GB cap).

ONTR v1: 16-byte file header (`"ONTR"`, version u32 = 1, n_reads u64), then per read: 16 B
read_id, channel u16, well u8, pore_type u8, end_reason u8, forced u8, read_number i32,
start_sample i64, offset/scale/median_before/reserved f32 × 4, n_samples u32 — **54 B per-read
metadata** (16 + 34 + 4) — followed by `n_samples` int16 LE samples. The corpus size confirms
54 B: 138,208,120 − 16 − 138,195,036 = 242 × 54. (SPEC prose previously said "50 bytes
(16 + 34)" before samples; that excluded the 4-byte `n_samples` field. Corrected in
[docs/SPEC.md](SPEC.md) and [docs/ARCHITECTURE.md](ARCHITECTURE.md).)

## Baselines

Measured 2026-12-25 on the corpus above. Full tables and commands live in
[docs/BENCHMARKS.md](BENCHMARKS.md).

### Signal — 242 reads, 69,097,518 samples, 138,195,036 raw bytes

| Codec | Bytes | B/sample | bits/sample | Ratio vs raw |
|---|---:|---:|---:|---:|
| Raw int16 | 138,195,036 | 2.0000 | 16.000 | 1.00x |
| POD5 VBZ (`pod5.vbz_compress_signal`, sum) | 59,830,803 | 0.8659 | 6.927 | 2.31x |
| Delta + zigzag order-0 entropy (bound) | — | 0.8371 | 6.697 | 2.39x |
| Oracle dwell-mean segmentation (bound, k=3.0) | — | 0.7714 | 6.171 | 2.59x |
| Noise floor at σ = 12.5 (`0.5·log2(2πeσ²)`) | — | ~0.71 | ~5.7 | ~2.8x |

Full POD5 file: 245,311,232 B for 282,753,070 samples = 0.8676 B/sample; VBZ sum = 244,780,185 B
(0.8657 B/sample). VBZ is already near the order-0 entropy of first differences (6.70 bits/sample);
the headroom is in dwell/step structure and context modeling.

### FASTQ — 3,886 reads, 123,012,560 bases, 246,637,171 raw bytes

| Codec | Bytes | Ratio vs raw | Enc time | Peak RSS |
|---|---:|---:|---:|---:|
| gzip (original `.fastq.gz`) | 111,565,984 | 2.21x | — | — |
| gzip -9 | 111,431,629 | 2.21x | 47.4 s | — |
| zstd -1 | 117,798,039 | 2.09x | 0.42 s | 13.6 MB |
| zstd -3 | 113,685,781 | 2.17x | 0.91 s | 42.9 MB |
| zstd -19 | 98,851,859 | 2.49x | 142.4 s | 235.3 MB |
| zstd --ultra -22 | 96,890,094 | 2.55x | 244 s | 1.01 GB |
| Columnar split + zstd -19 (seq + qual + hdr) | 94,117,881 | 2.62x | — | — |

`zstd --ultra -22`, `gzip -9`, and the columnar split numbers were measured by the maintainer and
recorded in [docs/BENCHMARKS.md](BENCHMARKS.md).
Columnar split = seq 28,704,894 + qual 65,304,597 + hdr 108,390 B.

Entropy facts (full corpus): bases A/T 29.59% each, C 20.43%, G 20.39% (H0 = 1.9755 bits/base;
order-1..6 conditional 1.932 / 1.922 / 1.917 / 1.908 / 1.894 / 1.868 bits/base; held-out order-8
1.8170, order-10 1.7634). Qualities ASCII 34..123 (89 observed values), mean 64.1, H0 = 5.161
bits/qual; H(q|prev) = 3.76, H(q|prev,hp) = 3.738, H(q|prev,hp,pos) = 3.737, H(q|prev1,prev2) =
3.705 bits/qual; held-out order-2 3.7134, best single context `prev1,prev2,base,hp8` 3.6801,
context mixing 3.6418. Homopolymer runs: mean 1.426, 28.2% of runs > 1, 49.6% of bases in runs > 1.

### Specialized baselines (measured 2026-12-26)

Domain-specific compressors on the same corpora (all PASS SHA-256 round-trip; independently
re-verified by the verification thread; full commands in
`docs/benchmarks/specialized_baselines.md`). **Wave 9C update (2026-12-31):** the same files were
re-measured on build `fd59bc10…`; competitor byte counts below are updated where they changed
(CoLoRd 4T gm 90,024,164 B; CoLoRd zymo 183,765,563 B and 16S 310,677,608 B; fresh BGZF/CRAM
rows; bzip2 -9 POD5), and full current tables with fresh timings are in
`docs/benchmarks/specialized_baselines.md` and the Wave 9C section of `docs/BENCHMARKS.md`.

Signal — raw int16 samples (138,195,036 B, 69,097,518 samples):

| Codec | Bytes | B/sample | bits/sample | Ratio | Enc MB/s | Dec MB/s | Peak RSS |
|---|---:|---:|---:|---:|---:|---:|---:|
| **FLAC 1.5.0 `-8`** | **59,259,707** | **0.8576** | **6.8610** | **2.33x** | 31.4 | 185.4 | 2.7 MiB |
| zstd 1.6.0 `-19 -T1` | 72,118,275 | 1.0437 | 8.3497 | 1.92x | 1.2 | 693.5 | 224.3 MiB |
| zstd 1.6.0 `--ultra -22 -T1` | 71,042,005 | 1.0281 | 8.2251 | 1.95x | 0.2 | 445.7 | 840.6 MiB |
| BGZF 1.25 `bgzip -l 9` | 84,730,503 | 1.2262 | 9.8100 | 1.63x | 7.3 | 247.3 | 7.6 MiB |
| gzip 487.40.2 `-9` | 85,876,641 | 1.2428 | 9.9427 | 1.61x | 6.6 | 234.4 | 1.4 MiB |
| zstd 1.6.0 `-3 -T1` (context) | 81,450,369 | 1.1788 | 9.4302 | 1.70x | 53.6 | 331.7 | 45.2 MiB |

FLAC `-8` is the strongest specialized signal baseline: 59,259,707 B = 6.8610 bits/sample,
0.95% smaller than VBZ (59,830,803 B). ONTZ beats it: SF v3 is **9.90% below FLAC -8** on
plasmid (498,773,529 B) and **6.06% below** on ONTR (55,669,815 B); SCM3 64M 56,092,001 B is
**5.35% below FLAC -8** (6.25% below VBZ); SEDG 8M 56,273,581 B is 5.04% below; `signal-speed`
57,364,988 B is 3.2% below; `auto` 8M 56,818,260 B is 4.1% below; `signal-rice` 58,399,679 B is
1.45% below. Historical SCM1: single-block 56,071,332 B was 5.38% below FLAC -8 (6.28% below
VBZ), 64M 56,113,986 B was 5.3% below. zstd `--ultra -22` is 19.9% larger than FLAC `-8`;
`bgzip -l 9` is 43.0% larger and gzip -9 44.9% larger; bzip2 -9 is 62,796,885 B (+6.0% vs
FLAC -8) and xz -9e 65,690,368 B (+10.9%) (Wave 9C fresh, same sizes as 2026-12-26).

FASTQ — `corpora/gm24631_271.fastq.gz` (246,637,171 raw B, 123,012,560 bases):

| Codec | Threads | Bytes | B/base | bits/base | Ratio | Enc MB/s | Dec MB/s | Peak RSS |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **SPRING arm64 `-c -l -g`** | 1 | **85,078,528** | **0.6916** | **5.5330** | **2.90x** | 3.3 | 4.2 | 591 MiB |
| CoLoRd 1.2.1 `-q org -p memory` | 4 | 90,024,164 | 0.7318 | 5.8546 | 2.74x | 0.6 | 3.1 | 347.6 MiB |
| CoLoRd 1.2.1 `-q org -p memory` | 8 | 90,024,196 | 0.7318 | 5.8546 | 2.74x | 1.0 | 5.4 | 347.7 MiB |
| BGZF 1.25 `bgzip -l 9` | 1 | 101,482,702 | 0.8250 | 6.5998 | 2.43x | 11.8 | 462.4 | 8.4 MiB |

SPRING is the strongest specialized FASTQ baseline (85,078,528 B = 5.5330 bits/base). Honest
comparison: ONTZ default 8 MiB FQZ1 (87,700,166 B) is **+3.1% vs SPRING** (but 424 MB/s 1T /
26.5 MB RSS vs SPRING 4.2 MB/s / 591 MiB); FQZ10 is **-10.18% vs SPRING** (76,417,107 B; FQZ9 77,103,847 B historical, -9.37%); FQZ4 v2
64M 85,626,905 B is +0.64% vs SPRING; FQZ4 v1 (cm) single-block 81,940,062 B is **-3.7% vs
SPRING** (historical/decode-only; 64 MiB container 82,311,743 B was -3.3%); FQZ3 single-block
84,083,787 B is -1.2% vs SPRING. CoLoRd 1T default `-p balanced` measured 90,024,178 B (18 B smaller; same 5.8546
bits/base); CoLoRd's default `-q 4-avg` is lossy and was not used. SPRING RSS differs between
harness (591 MiB) and independent verification (337.9/355.2 MiB); bytes, ratio, CPU and
round-trip agree. gzip compressed SHA-256 is non-deterministic (MTIME in header); size and
decoded SHA-256 match. Aligned reads (BAM/CRAM): Wave 9C re-measured on the same files
(2026-12-31) — CRAM v3.1 level 9 is the strongest aligned competitor (109,816,454 / 48,047,386 /
53,724,892 B on demo_tumor / demo_normal / demo, 8T tumor 109,797,818 B; 47.1% / 46.6% / 23.2%
smaller than the distributed BAMs), CRAM v3.1 default 110,211,163 / 48,205,856 / 53,936,826 B,
BGZF level 9 197,811,734 / 85,914,903 / 66,486,188 B. ONTZ current sizes: BAMZ v6
`--codec bam2 --ref` **91,470,017 / 41,563,780 / 30,126,526 B** (-16.69% / -13.49% / -43.92% vs
CRAM v3.1 L9; conf timings), BAMZ v1 `--codec bam --ref` 109,754,801 / 48,523,856 / 39,582,837 B
(old Wave 2 range-coded 107,038,839 / 47,425,190 / 38,859,980 B still decode), native CRAM v3.1
`--codec cram --ref` 109,229,271 B on tumor (-0.53% vs CRAM L9 from BAM; SAM output). See Wave 2
and Wave 3 sections below and the Wave 9C section of `docs/BENCHMARKS.md`.

### Wave 2 baselines (measured 2026-12-26 21:22Z+)

Full tables, commands and caveats: [docs/BENCHMARKS.md](BENCHMARKS.md) Wave 2 section and
`docs/benchmarks/wave2_baselines.md`. All rows PASS SHA-256
round-trip except SPRING on `zymo_gut_200k.fastq.gz` (header corruption, documented below).

FASTQ — `zymo_gut_200k.fastq.gz` (711,760,223 raw B, 317,695,885 bases) and
`bact_16s_barcode05.fastq` (1,039,248,644 raw B, 512,598,331 bases):

| Codec | Threads | zymo bytes | zymo bits/base | 16S bytes | 16S bits/base | Round-trip |
|---|---:|---:|---:|---:|---:|---|
| **CoLoRd 1.2.1 `-q org -p memory`** | 4 | **183,765,563** | **4.6275** | **310,677,608** | **4.8487** | PASS (sha256) both |
| SPRING arm64 `-c -l` | 1 | 207,489,536 | 5.2248 | 348,765,696 | 5.4431 | **FAIL (zymo headers)** / PASS (16S) |
| zstd 1.6.0 `--ultra -22 -T1` | 1 | 209,193,546 | 5.2680 | 357,919,190 | 5.5860 | PASS (sha256) both |
| zstd 1.6.0 `-19 -T1` (Wave 9C) | 1 | 214,795,549 | 5.4088 | 401,314,963 | 6.2632 | PASS (sha256) both |
| xz 5.8.5 `-9e -T1` (Wave 9C) | 1 | 205,155,160 | 5.1661 | 360,344,952 | 5.6238 | PASS (sha256) both |
| BGZF 1.25 `bgzip -l 9` | 1 | 282,121,447 | 7.1042 | 492,040,937 | 7.6792 | PASS (sha256) both |
| gzip 487.40.2 `-9` | 1 | 273,403,797 | 6.8847 | 503,139,806 | 7.8524 | PASS (sha256) both |

- **SPRING is not lossless on zymo**: 38,118/200,000 header lines differ (`hac@v4.2.0` →
  `hac2v4.2.0`/`hac4v4.2.0`/`hac0v4.2.0`; all zymo headers contain an internal `@`), decoded
  SHA-256 `3f8df98b…` vs raw `4fb5bda6…`, decoded 711,755,334 vs 711,760,223 B; sequence/`+`/
  quality lines are byte-identical. Root cause: SPRING ID compression with variable token counts
  across UUID hex runs. 16S headers have no internal `@` and SPRING round-trips there (PASS).
  CoLoRd is the strongest lossless baseline on both corpora.

Aligned BAM/CRAM v3.1 (samtools 1.25; all PASS SHA-256 SAM round-trip) and ONTZ native BAM codec
(`--codec bam`, BAMZ; Track C):

| Corpus | Original BAM | BGZF default | BGZF level 9 | CRAM v3.1 | CRAM v3.1 level 9 | **ONTZ BAMZ `--ref`** | ONTZ BAMZ no-ref | Ref |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| `demo_tumor.bam` | 207,601,904 | 207,540,374 | 197,811,734 | 110,211,163 | 109,816,454 | **107,038,839** | 114,758,168 | `chr20.fna` |
| `demo_normal.bam` | 90,012,452 | 90,012,472 | 85,914,903 | 48,205,856 | 48,047,386 | **47,425,190** | 51,427,738 | `chr20.fna` |
| `demo.bam` | 69,977,139 | 69,977,147 | 66,486,188 | 53,936,826 | 53,724,892 | **38,859,980** | 39,407,476 | `demo.fasta` |

CRAM v3.1 level 9 is the strongest aligned-read baseline: 47.1% / 46.6% / 23.2% smaller than the
distributed BAMs. ONTZ BAMZ `--ref` beats CRAM v3.1 level 9 on all three corpora (-2.53% /
-1.29% / -27.67%; -2.88% / -1.62% / -27.95% vs CRAM v3.1 default) and beats BGZF by 1.71–1.94x;
bits/base 3.8144 / 3.9079 / 4.3525. BGZF level 9 saves 4.7–5.0%; default `samtools view -b` is
within ±0.01%. **Wave 9C (2026-12-31):** BGZF and CRAM columns above are updated to fresh same-file
htslib 1.25 measurements (BGZF default 207,540,374 / 90,012,472 / 69,977,147 B; BGZF L9
197,811,734 / 85,914,903 / 66,486,188 B; CRAM default 110,211,163 / 48,205,856 / 53,936,826 B;
CRAM L9 109,816,454 / 48,047,386 / 53,724,892 B; 8T tumor 109,797,818 B). ONTZ BAMZ columns retain
the Wave 2 range-coded values; current BAMZ v6 `bam2 --ref` sizes are **91,470,017 / 41,563,780 /
30,126,526 B** (-16.69% / -13.49% / -43.92% vs CRAM v3.1 L9; conf timings) and BAMZ v1 `--ref`
109,754,801 / 48,523,856 / 39,582,837 B; native CRAM `--codec cram --ref` 109,229,271 B on tumor.
Full fresh rows and timings are in the Wave 9C section of `docs/BENCHMARKS.md`.

POD5 signal (raw int16 samples; all PASS SHA-256 round-trip):

| Corpus | VBZ sum | FLAC 1.5.0 `-8` | bzip2 1.0.8 `-9` (Wave 9C) | zstd 1.6.0 `--ultra -22 -T1` |
|---|---:|---:|---:|---:|
| `plasmid_556.pod5` (208 reads, 654,130,945 samples, 1,308,261,890 raw B) | 553,997,927 (0.8469 B/s, 6.7754 b/s) | 553,602,435 (0.8463 B/s, 6.7705 b/s) | **552,311,787** (0.8443 B/s, 6.7548 b/s) | 608,477,607 (0.9302 B/s, 7.4417 b/s) |
| `chrom_acc_576.pod5` (966 reads, 282,753,070 samples, 565,506,140 raw B) | 244,780,185 (0.8657 B/s, 6.9256 b/s) | **242,558,776** (0.8578 B/s, 6.8628 b/s) | 256,618,289 (0.9076 B/s, 7.2606 b/s) | 288,690,528 (1.0211 B/s, 8.1680 b/s) |

FLAC -8 is 0.91% smaller than VBZ on `chrom_acc_576` and 0.07% smaller on `plasmid_556`; zstd -22
raw int16 is 19.0% larger than FLAC -8 on `chrom_acc_576`. `chrom_acc_576` VBZ sum matches the
Wave 1 number exactly. **Wave 9C (2026-12-31):** bzip2 -9 is the smallest raw-stream competitor on
`plasmid_556` at **552,311,787 B** (0.8443 B/s, 6.7548 b/s), 0.23% smaller than FLAC -8 and 0.30%
smaller than VBZ (fresh 101.1 s enc / 38.3 s dec, 7.4 MiB RSS); FLAC -8 remains smallest on
`chrom_acc_576` (bzip2 -9 256,618,289 B is 5.8% larger). Harness:
`tools/bench.sh baselines --only wave2 --timeout 7200`.

**Parquet+zstd and VCF add-on** (pyarrow 22.0.0; generic columnar container / lossy variant
summary, not domain codecs; pyarrow's default zstd level is **1**, not 3): on `gm24631_271.fastq.gz`
`name/seq/qual`, Parquet zstd default L1 is 114,635,137 B (7.4552 b/base), explicit L3
108,567,322 B (7.0606 b/base), L19 94,730,482 B (6.1607 b/base) — L19 is 18.6% larger than ONTZ
FQZ9 (77,103,847 B), 9.6% larger than FQZ4 v2 64M (85,626,905 B) and 7.4% larger than FQZ1 8M
(87,700,166 B); on `demo_tumor.bam` SAM columns, Parquet zstd L1 is 176,376,081 B (6.2853
b/base), explicit L3 156,880,220 B (5.5905 b/base; R4 tuned writer 156,851,031 B), L19
130,075,867 B (4.6354 b/base; R4 130,076,336 B) — L19 is 18.4% larger than CRAM v3.1 L9
(109,816,467 B), 15.6% larger than current BAMZ v1 `--ref` (109,754,801 B), 28.1% larger than
BAMZ v4 (93,540,363 B), 21.5% larger than the historical Wave 2 range-coded BAMZ (107,038,839 B),
and 37.3% smaller than the original BAM. VCF from `demo_tumor.bam` + `chr20.fna` (3,491 SNPs) is
26,344 B BGZF (60.37 bits/variant) / 28,879 B gzip -9 (66.18 bits/variant) — lossy, compared only
at its own level. R4's real ONT VCF comparison: Sniffles2 SV VCF 29,193,537 B BGZF → 14,152,349 B
columnar prototype (-51.5%); happy small-variant VCF 105,660,000 B BGZF → 42,178,484 B columnar
(-60.1%). R5's native ONTZ VCF codec (`--codec vcf`, VCF1 historical) reached **28,733,704 B** =
39.248 bits/variant = 3.560x BGZF (-71.9% vs BGZF, -56.8% vs zstd -19, -56.8% vs Parquet L19),
4T enc 520.3 / dec 580.2 MB/s; current VCF3 is **21,033,368 B** (28.7272 bits/variant, -79.44%
vs BGZF, -68.37% vs zstd -19). Parquet table mode (`ontzip table enc|dec`) beats Parquet L19 by
11.3% on the FASTQ table (FQZ4 84,034,209 B archive / 84,033,981 B core) and 10.0–15.6% on the
SAM table (BAMZ 117,063,668 B archive / 117,063,008 B core no-ref; 109,755,205 B archive /
109,754,545 B core `--ref`, -0.06% vs CRAM v3.1 L9). Full tables in
[BENCHMARKS.md](BENCHMARKS.md) and `docs/benchmarks/wave2_baselines.md`.

### Wave 2 codec results (2026-12-27)

Historical Wave 2 table; VCF1 is superseded by VCF3 21,033,368 B, and the Parquet table rows
carry the final-build re-measurements (Wave 5A audit: FASTQ 84,034,209 B archive / 84,033,981 B
core; SAM 117,063,668 B / 109,755,205 B archive).

| Codec / mode | Corpus | Bytes | bits/unit | vs strongest baseline | Round-trip |
|---|---|---:|---:|---|---|
| **ONTZ BAMZ `--codec bam --ref`** | `demo_tumor.bam` | **107,038,839** | **3.8144 b/base** | **-2.53% vs CRAM v3.1 L9** (109,816,467); 1.9395x vs BGZF | PASS (SAM SHA-256) |
| ONTZ BAMZ `--codec bam --ref` | `demo_normal.bam` | **47,425,190** | **3.9079 b/base** | **-1.29% vs CRAM v3.1 L9** (48,047,252) | PASS (SAM SHA-256) |
| ONTZ BAMZ `--codec bam --ref` | `demo.bam` | **38,859,980** | **4.3525 b/base** | **-27.67% vs CRAM v3.1 L9** (53,724,957) | PASS (SAM SHA-256) |
| ONTZ BAMZ no-ref | tumor / normal / demo | 114,758,168 / 51,427,738 / 39,407,476 | 4.0895 / 4.2378 / 4.4138 b/base | beats BGZF 1.75–1.81x; +4.5% / +7.0% / -26.7% vs CRAM L9 | PASS (SAM SHA-256) |
| **ONTZ SCM2** `--codec signal-scm2` | `signal_subset.ontr` | **56,055,846** (integrated) / 56,092,001 (CLI 64M) | **6.490 b/s** / 6.494 b/s | **-0.028% vs SCM1** (56,071,332), -6.31% vs VBZ; dec 217.3 MB/s 1T integrated, 183.6 MB/s streaming | PASS |
| ONTZ SCM2 | `plasmid_subset.ontr` | 116,799,932 | 6.395 b/s | — | PASS |
| **ONTZ native POD5** `--codec pod5` | `plasmid_556.pod5` | **514,970,977** | **6.298 b/s** | **-7.04% vs VBZ** (553,997,927) / -6.98% vs FLAC -8 (553,602,435) | PASS (byte-identical SHA-256) |
| ONTZ native POD5 | `chrom_acc_576.pod5` | **230,234,889** | **6.514 b/s** | **-5.94% vs VBZ** (244,780,185) / -5.08% vs FLAC -8 (242,558,776) | PASS (byte-identical SHA-256) |
| **ONTZ `--ref` FASTQ** (FQZR) | demo_tumor FASTQ (480,143,295 B) | **117,395,892** | **4.2408 b/base** (seq 0.3905) | 4.090x vs raw; seq 5.1x smaller than FQZ1 | PASS (SHA-256) |
| ONTZ `--ref` FASTQ | demo_normal / demo / gm24631 | 51,050,705 / 40,190,961 / 87,195,811 | 4.3108 / 5.3093 / 5.6706 b/base | 4.020x / 3.305x / 2.829x | PASS (SHA-256) |
| **ONTZ FQZ4 v2** (static rANS) | gm24631 single-block | **84,033,924** | **5.4650 b/base** | **-1.23% vs SPRING** (85,078,528); +2.55% vs FQZ4 v1; dec 99.0 MB/s (29x v1) | PASS |
| ONTZ FQZ4 v2 | zymo single-block | **173,646,091** | **4.373 b/base** | **-5.51% vs CoLoRd** (183,765,606); dec 93.3 MB/s | PASS |
| ONTZ FQZ4 v2 CLI 32M | gm24631 / zymo | 86,705,712 / 185,447,570 | 5.639 / 4.670 b/base | dec 102.1 / 92.2 MB/s; RSS 243 / 161 MB | PASS |
| Neural signal (R2, experiment) | `signal_subset.ontr` | **55,737,508** | **6.4532 b/s** | **-0.595% vs SCM1**, -6.84% vs VBZ; causal rate ~6.4 b/s | PASS |
| Neural signal (R2) | `plasmid_556.pod5` | 520,958,279 | 6.3713 b/s | +0.468% vs SCM1 (518,532,129) | PASS |
| **ONTZ native VCF** `--codec vcf` (VCF1, historical/superseded) | `giab_hg001_happy.vcf.gz` (102,304,634 B BGZF; 1,160,380,574 raw; 5,856,769 records) | **28,733,704** | **39.248 bits/variant** | **-71.9% vs BGZF**, -68.2% vs bgzip -l 9, -68.8% vs gzip -9, -56.8% vs zstd -19, -55.3% vs zstd -22, -71.0% vs Parquet L3, -56.8% vs Parquet L19; 4T enc 520.3 / dec 580.2 MB/s | PASS (SHA-256) |
| **ONTZ Parquet table mode** (R5) | FASTQ gm24631 table | **84,034,209** archive / **84,033,981** core (FQZ4) / 85,824,761 (PQTZ) | 5.465 / 5.582 b/base | **-11.3% / -9.4% vs Parquet L19** (95,928,032 tuned); -22.6% vs tuned L3 | table equality + hash |
| ONTZ Parquet table mode (R5) | SAM demo_tumor table | **117,063,668** archive / **117,063,008** core (BAMZ no-ref) / **109,755,205** archive / **109,754,545** core (`--ref`) / 114,114,912 (PQTZ) | 4.090 / 3.815 / 4.067 b/base | **-10.0% / -15.6% / -12.3% vs Parquet L19** (130,076,336); `--ref` -0.06% vs CRAM v3.1 L9 | table equality + hash |
| Joint run-level archive (R1, experiment) | plasmid_556 + basecalls | 515.79 MB projection (best separate 518,321,786) | — | **rejected**: 10% target 466,489,607 B; empirical cross-layer gain ≤ 2.53 MB (0.49%); basecalls do not align to signal | — |

### Wave 3 codec results (2026-12-27)

| Codec / mode | Corpus | Bytes | bits/unit | vs strongest baseline | Round-trip |
|---|---|---:|---:|---|---|
| **ONTZ native POD5 SCM3** `--codec pod5` | `plasmid_556.pod5` | **511,722,541** | **6.2583 b/s** | **-7.63% vs VBZ** (553,997,927), -7.56% vs FLAC -8 (553,602,435), -0.63% vs SEDG 8M (514,970,977); SCM3 ONTR FIFO 8M 511,419,166 B = 6.2546 b/s | PASS (byte-identical SHA-256) |
| ONTZ native POD5 SCM3 | `chrom_acc_576.pod5` | **230,175,242** (8M) / **229,329,414** (64M) | 6.5124 / 6.4885 b/s | -5.97% / -6.31% vs VBZ (244,780,185), -5.11% / -5.45% vs FLAC -8 (242,558,776) | PASS (byte-identical SHA-256) |
| **ONTZ SCM3** `--codec signal-scm3` | `signal_subset.ontr` | **56,092,001** (64M) / 56,307,718 (8M) | **6.4942** / 6.5192 b/s | -0.32% vs SEDG 8M (56,273,581), -6.25% vs VBZ; dec 185 / 166 MB/s 1T; <55 MB and >300 MB/s 1T targets not met | PASS (SHA-256) |
| **ONTZ FQZ5** `--codec fastq-cons` (alias `fqz5`) | `bact_16s_barcode05.fastq` | **304,824,907** | **4.757 b/base** | **-1.88% vs CoLoRd** (310,677,652), -12.60% vs SPRING (348,765,696), -24.04% vs zstd -19; enc/dec 3.9/4.0 MB/s | PASS (SHA-256) |
| ONTZ FQZ5 | `zymo_gut_200k.fastq.gz` | **168,120,059** | **4.234 b/base** | **-8.51% vs CoLoRd** (183,765,606), -18.97% vs SPRING (207,489,536), -21.73% vs zstd -19; enc/dec 4.7/5.4 MB/s | PASS (SHA-256) |
| **R3 learned FASTQ** (experiment, not integrated) | `gm24631_271.fastq.gz` | **77,826,106** | **5.0613 b/base** (qual 3.3470 b/q) | **-5.021% vs FQZ4** (81,940,062), -8.5% vs SPRING (85,078,528); below 78 MB target; 0.40/0.38 MB/s 1T | PASS (SHA-256) |
| **ONTZ BAMZ v1 rANS** `--codec bam --ref` | `demo_tumor.bam` | **109,754,801** | **3.9112 b/base** | +2.54% vs old range-coded 107,038,839; dec 222 MB/s 1T / 570 MB/s 4T, enc 51.4 / 149.8 MB/s; normal 48,523,856 (+2.32%), no-ref 52,358,745 (+1.81%) | PASS (SAM SHA-256) |
| **ONTZ BAMZ v2** `--codec bam2 --ref` | `demo_tumor.bam` | **96,243,396** | **3.4297 b/base** | **-12.67% vs CRAM v3.1** (110,211,169), -10.09% vs v1 range (107,038,839), 2.157x vs BGZF; QUAL 3.0575 b/q; ~1.4 MB/s 4T | PASS (SAM SHA-256) |
| ONTZ BAMZ v2 `--codec bam2 --ref` | `demo_normal.bam` / `demo.bam` | **43,297,186** / **35,435,672** | 3.5678 / 3.9687 b/base | **-10.18% / -34.30% vs CRAM v3.1** (48,205,626 / 53,936,768), -8.70% / -8.82% vs v1 range; QUAL 3.1941 / 3.4418 b/q | PASS (SAM SHA-256) |
| SCM2 v6 kernel (W3-P1) | `signal_subset.ontr` | 56,092,001 (64M) / 56,559,437 (8M) | 6.4942 / 6.5483 b/s | bitstream unchanged; dec 1T 209/203 MB/s 64M, 4T 384 MB/s 8M | PASS (SHA-256) |
| FQZ4 v2 seq speed (W3-P1) | gm24631 / zymo 32M | 86,705,711 / 185,447,162 | 5.639 / 4.670 b/base | dec 1T 110.6/109.6 MB/s gm, 133.8/132.8 MB/s zymo; >150 MB/s target not met | PASS (SHA-256) |

- **E1 conformance/red-team final**: 97 entries / 48 experiments / 15 corpora ALL PASS, 0
  failures, 100% SHA-256; red team 1059 ok / 305 clean_fail / 69 accepted_invalid / 0 traps;
  fuzzers 21,885 mutations 0 findings; bam2 rows added on `a3fb584c…` (97 entries total).
- **SCM3 targets**: `< 55 MB` / `6.35 b/s` on signal_subset not met (56.09 MB, 1.09 MB above);
  `> 300 MB/s` 1T decode not met (185 MB/s 64M, 166 MB/s 8M). MLX 256×256 MLP val 6.4183 b/s
  (too slow, rejected); MDN K=8 diverged; parametric/Kalman/per-read predictor refinements
  rejected (see EXPERIMENTS.md §11.1).
- **FQZ5 honest gap**: 15–35% below-CoLoRd target not reached on full corpora (16S -1.88%,
  zymo -8.51%); quality is the floor (~251 MB of the 305 MB 16S output, ~3.9 bits/qual).
- **BAMZ v2**: slow max-compression tier (~0.35–0.40 MB/s 1T, ~1.0–1.4 MB/s 4T); v1 rANS stays
  the fast path. Model embedded (565 KB, 111-feature 256×2 int8 MLP). Full tables in
  [BENCHMARKS.md](BENCHMARKS.md) Wave 3 section and `docs/benchmarks/wave2_baselines.md`.

## Results

Final results from [docs/BENCHMARKS.md](BENCHMARKS.md) and the experiment reports in
`docs/reports/`. Rows marked *experiment* / *not integrated* are
standalone prototypes; FQZ4 v1 is the historical integrated form of the fq-cm experiment
(decode-only; current writer emits FQZ4 v2 and FQZ10 is the current best FASTQ codec), and FQZ3
remains the fallback/decode path. Historical Wave 1/2 rows (SCM1/FQZ4 v1/FQZ3 old build) are
labeled; current SCM3/FQZ10/FQZ4 v2 rows are at the top.

| Codec | Corpus | Bytes | B/sample or bits/base | Ratio | Enc MB/s | Dec MB/s | Peak RSS | Round-trip |
|---|---|---:|---:|---:|---:|---:|---:|---|
| **SCM3 64M** (current max mode, 2 blocks) | signal_subset.ontr | **56,092,001** | **6.4942 bits/sample** | **2.463x** | — | 185 (pre-v3) / 345 MB/s 1T v3 | — | PASS (SHA-256) |
| SCM3 32M (4 blocks) | signal_subset.ontr | 56,143,543 | 6.5002 bits/sample | 2.459x | — | — | — | PASS (SHA-256) |
| SCM3 8M (16 blocks) | signal_subset.ontr | 56,307,718 | 6.5192 bits/sample | 2.453x | — | 166 (pre-v3) / 256 MB/s 1T v3 | — | PASS (SHA-256) |
| **FST2** (Wave 8A2, `--codec signal-fst2`, C decode kernel) | signal_subset.ontr | **56,578,012** | 6.5505 bits/sample | 2.443x | 120.2 (1T) / 238.1–238.8 (4T–12T) | 243.5 (1T) / 846.8 (4T) / **1467.7 (8T)** / **1459.5 (12T)** bench | 119.8–194.8 MB | OK (CRC32C + XXH64 + memcmp) |
| **FQZ10** (current best, `--codec fastq-nn`, FQZ9 magic/version; Wave 6A) | gm24631_271.fastq | **76,417,107** | **4.9697 bits/base** | **3.228x** | 1.0 (4T) | 0.7 (4T) | 1.60 GB | PASS (SHA-256) |
| FQZ9 (historical, `--codec fastq-nn`) | gm24631_271.fastq | 77,103,847 | 5.0144 bits/base | 3.199x | 0.96 (4T) | 1.07 (4T) | 0.65 / 0.78 GB | PASS (SHA-256) |
| **FQZ4 v2 64M** (current `--codec fastq --block-size 64M`) | gm24631_271.fastq | **85,626,905** | **5.5687 bits/base** | **2.880x** | 11.74 (4T) | 3.50 (4T) | 270 / 197 MB | PASS (SHA-256) |
| **SCM1 single-block** (historical/decode-only) | signal_subset.ontr | **56,071,340** | **6.4918 bits/sample** | **2.4649x** | 64.5–65.3 | 56.0–65.7 | 418–533 MB | PASS 9/9, rank 1 |
| **ONTZ SIGNAL** `--codec signal` 64M (SCM1, 2 blocks; historical) | signal_subset.ontr | **56,113,986** | **6.4968 bits/sample** | **2.463x** | 60.6 (1T) / 108.9 (4T) | 51.1 (1T) / 111.6 (4T) | 737.7 MB (bench) | OK (CRC32C + XXH64 + memcmp) |
| **ONTZ SIGNAL** `--codec signal` 8M (SEDG, 16 blocks) | signal_subset.ontr | **56,273,581** | **6.5152 bits/sample** | **2.456x** | 86.0 (1T) / 289.7 (4T) | 90.1 (1T) / 258.4 (4T) | 685.2 MB (bench); 51.9/58.6 MB streaming 4T | OK; SHA-256 matches |
| SEDG single-block (experiment) | signal_subset.ontr | 56,221,896 | 6.5093 bits/sample | 2.458x | 92.8 | 100.0 | 410.7 MB | PASS 9/9 |
| SLVL levels single-block (experiment) | signal_subset.ontr | 56,229,696 | 6.5102 bits/sample | 2.46x | 84.2 | 72.6 | 499.4 MB | PASS 9/9 |
| ONTZ SIGNAL `--codec signal-levels` 64M | signal_subset.ontr | 56,250,698 | 6.5120 bits/sample | 2.457x | 63.7 / 141.3 | 69.3 / 137.5 | 770.2 MB (bench) | OK |
| ONTZ SIGNAL `--codec signal-levels` 8M | signal_subset.ontr | 56,655,076 | 6.5591 bits/sample | 2.439x | 61.5 / 252.3 | 70.9 / 198.0 | 707.2 MB (bench) | OK |
| ONTZ SIGNAL `--codec auto` / `signal-fast` 8M (SDW1 dwell) | signal_subset.ontr | 56,818,260 | 6.5783 bits/sample | 2.432x | 154.6 / 382.0 | 363.6 / 1002.7 bench; ~642 MB/s 1T locked streaming | 666.4 MB (bench); 59.6 MB conformance | OK; SHA-256 matches |
| ONTZ SIGNAL `--codec signal-rice` 8M (SFST) | signal_subset.ontr | 58,399,679 | 6.7614 bits/sample | 2.367x | 114.6 / 499.8 | 179.1 / 826.4 | 689.9 MB (bench) | OK |
| ONTZ SIGNAL `--codec signal-speed` 8M (SFSH rANS) | signal_subset.ontr | 57,364,988 | 6.6420 bits/sample | 2.409x | 170.2 / 530.8 | 495.1 / 876.1 bench; 602.4 (1T) / 2103.6 (4T) report; 704 MB/s 1T / 2.64–2.92 GB/s 8T streaming (2 MiB) | 674.4 MB (bench); 33.5 MB 1T / 52.6–61.1 MB 8T streaming | OK; SHA-256 matches |
| ONTZ SIGNAL `--codec signal-speed-rice` 8M (SFSH Rice) | signal_subset.ontr | 58,911,689 | 6.8207 bits/sample | 2.346x | 379.1 / 1288.0 | 475.4 / 1641.0 bench; 704.0 (1T) / 2383.9 (4T) report | 676.2 MB (bench) | OK |
| Signal D rANS (experiment, single block) | signal_subset.ontr | 56,854,889 | 6.5826 bits/sample | 2.431x | 140.7 | 161.1 | 538.6 MB | true |
| Signal D Rice (experiment, single block) | signal_subset.ontr | 58,415,428 | 6.7632 bits/sample | 2.366x | 155.2 | 279.3 | 461.7 MB | true |
| **fq-cm** (experiment binary) | gm24631_271.fastq | **81,940,054** | **5.3289 bits/base** | **3.010x** | 4.0 | 3.3 | 1.29 GB | PASS 12/12, rank 1 |
| **FQZ4 (cm) single-block** (integrated-fastq; historical/decode-only) | gm24631_271.fastq | **81,940,062** | **5.3289 bits/base** | **3.010x** | 3.5* (3.3–4.0) | 3.4* (3.3) | 1.44 GB | PASS 12/12, rank 2 |
| ONTZ FASTQ `--codec fastq` 64M (FQZ4 v1, 4 blocks; historical/decode-only) | gm24631_271.fastq | 82,311,743 | 5.3531 bits/base | 2.996x | 3.31 | 2.86 | — | OK; SHA-256 matches |
| ONTZ FASTQ `--codec fastq` 32M (FQZ4 v1, 8 blocks; historical/decode-only) | gm24631_271.fastq | 82,764,716 | 5.383 bits/base | 2.980x | 2.6 | 2.1 | — | OK; SHA-256 matches |
| ONTZ FASTQ `--codec fastq` 16M (FQZ4 v1, 15 blocks; historical/decode-only) | gm24631_271.fastq | 83,059,897 | 5.402 bits/base | 2.969x | 1.4 / 5.1 (4T) | 2.4 / 4.0 (4T) | 3.03 GiB (bench) | OK; SHA-256 matches |
| **FQZ3 single-block** (integrated-fastq, fallback) | gm24631_271.fastq | **84,083,787** | **5.468 bits/base** | **2.93x** | 44.5* (48–56) | 52.4* | 1.29 GB | PASS 12/12 |
| ONTZ FASTQ `--codec fastq` 64M (FQZ3, 4 blocks, old build) | gm24631_271.fastq | 85,036,759 | 5.530 bits/base | 2.900x | 38.9 / 73.5 | 54.9 / 146.7 | 2385.0 MB (bench) | OK |
| ONTZ FASTQ `--codec fastq` 32M (FQZ3, 8 blocks, old build) | gm24631_271.fastq | 85,690,004 | 5.573 bits/base | 2.878x | 37.3 / 73.0 | 60.2 / 144.3 | 1950.1 MB (bench) | OK |
| ONTZ FASTQ `--codec fastq` 16M (FQZ3, 15 blocks, old build) | gm24631_271.fastq | 86,521,250 | 5.627 bits/base | 2.851x | 34.3 / 68.4 | 62.0 / 156.2 | 1688.5 MB (bench); 274 MB streaming | OK |
| fq-compete FQZ2 (integrated decode-only) | gm24631_271.fastq | 85,225,679 | 5.543 bits/base | 2.893x | 114–119 | 214–236 | 1.26 GB | PASS 12/12 |
| **ONTZ FASTQ** `--codec fastq`/`auto` 8M (FQZ1, 30 blocks) | gm24631_271.fastq | **87,700,166** | **5.703 bits/base** | **2.812x** | 158.1 (1T) / 500.9 (4T) | 362.0 (1T) / 657.3 (4T) bench; 424.1 (1T) / 785.4 (4T) clean harness; 308 (1T) / 578 (4T) locked streaming; 374.8 / 615.6 conformance | 1230.5 MB (bench); 26.5–58.9 MB streaming | OK; SHA-256 matches |
| fq-columnar FQZ1 single-block (experiment) | gm24631_271.fastq | 86,179,820 | 5.6046 bits/base | 2.862x | 156–168 | 373–389 | 800 MB (in-memory) | PASS 12/12 |
| fq-dict prototype (not integrated) | gm24631_271.fastq | 90,563,210 | 5.890 bits/base | 2.72x | 47.5* | 55.7* | 1.02 GB | PASS 12/12 |
| ONTZ DELTA (fallback) | signal_subset.ontr | 73,281,262 | 8.484 bits/sample | 1.886x | 136.3 (1T) / 672.7 (4T) | 299.4 (1T) / 632.7 (4T) | 585.3 MB (bench) | OK |
| ONTZ DELTA (fallback) | gm24631_271.fastq | 221,202,753 | 14.385 bits/base | 1.115x | 160.0 (1T) / 584.6 (4T) | 289.9 (1T) / 679.5 (4T) | 1400.9 MB (bench) | OK |
| ONTZ STORE | both | raw + framing | — | ~1.00x | — | — | — | verified in selftest |

Commands (2026-12-26 14:30 UTC, `build/ontzip` 1,282,819 B, sha256 `2da1d505…`):

```sh
./build/ontzip bench --codec signal --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal --block-size 32M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal --block-size 64M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec auto --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal-speed --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip enc --codec signal --block-size 8M --threads 4 corpora/signal_subset.ontr /tmp/sig8.ontz
./build/ontzip info /tmp/sig8.ontz
./build/ontzip dec --threads 4 /tmp/sig8.ontz - | shasum -a 256   # b647f6ca… matches corpus
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 8M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 16M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 32M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 64M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-cm/fq_cm encode | experiments/fq-cm/fq_cm decode | shasum -a 256
tools/conformance.sh --all
```

Signal vs baselines: the best signal codec **SF v3** is 6.09998 bits/sample on plasmid
(498,773,529 B, **-9.97% vs VBZ**, **-9.90% vs FLAC -8**) and SF ss_128 6.4454 bits/sample on
ONTR (55,669,815 B, **-6.95% vs VBZ**, **-6.06% vs FLAC -8**); the best non-neural causal codec
**SCM3** is 56,092,001 B = 6.4942 bits/sample = **6.25% below VBZ** (59,830,803 B), **5.35%
below FLAC 1.5.0 `-8`** (59,259,707 B = 6.8610 bits/sample, the strongest specialized signal
baseline) and 2.463x vs raw; the default 8 MiB `--codec signal` (SEDG) is 56,273,581 B = 6.5152
bits/sample = 5.95% below VBZ / 5.04% below FLAC `-8`; `--codec auto` (dwell) is 56,818,260 B =
6.5783 bits/sample = 5.04% below VBZ / 4.1% below FLAC `-8`; `signal-speed` 57,364,988 B is 3.2%
below FLAC `-8`; `signal-rice` 58,399,679 B is 1.45% below FLAC `-8`; historical SCM1 64M
56,113,986 B was 5.3% below FLAC `-8`. The causal floor is
~6.55–6.62 bits/sample (Signal D) and the free-side-info noise floor is 5.11–5.17 bits/sample
(Signal G); the Phase 2 target < 45 MB / < 5.2 bits/sample is below the measured causal floor on
this corpus (paying for the sigma side info alone gives 5.4547 bits/sample = 47.11 MB). Decode
speed: `signal-speed` reaches 602–704 MB/s 1T and 2.64–2.92 GB/s at 8T at 2 MiB blocks (3.46
GB/s devnull observed under lower load; Phase 3 targets met); high-compression modes are slower
(SCM1 56–66 MB/s historical, SEDG 90–100 MB/s, dwell 364–485 MB/s bench, ~642 MB/s 1T streaming).

FASTQ vs baselines: **FQZ9** (`--codec fastq-nn`) is 77,103,847 B = 5.0144 bits/base =
**22.00% below zstd -19** (98,851,859 B), 20.41% below zstd --ultra -22 (96,890,094 B), 30.81%
below gzip -9 (111,431,629 B), and **9.37% below SPRING** (85,078,528 B = 5.5330 bits/base, the
strongest specialized FASTQ baseline), meeting the Phase 2 < 80 MB target. Current **FQZ4 v2**
64M is 85,626,905 B (5.5687 bits/base, +0.64% vs SPRING) at 11.74/3.50 MB/s 4T; historical
**FQZ4 v1** (cm, decode-only) is 81,940,062 B = 5.3289 bits/base = 17.11% below zstd -19, 3.7%
below SPRING at 3.3–4.0 MB/s and 1.29–1.44 GB RSS (64 MiB container 82,311,743 B was 3.3% below
SPRING). The fast default 8 MiB **FQZ1** container is 87,700,166 B = 5.703 bits/base = 11.3%
below zstd -19 and 21.3% below gzip -9 at 424 MB/s 1T / 785 MB/s 4T clean harness streaming
(308/578 locked streaming; 374.8/615.6 conformance) and 26.5–58.9 MB streaming RSS — **+3.1% vs
SPRING** but ~100x faster. FQZ3 single-block 84,083,787 B = 5.468 bits/base = 14.9% below zstd
-19 and 1.2% below SPRING remains the fallback/decode path. The measured causal floor is
82.14 MB (brotli sequence + context-mixed quality + header + lengths); FQZ9 lands 5.03 MB below
that held-out estimate and meets the Phase 2 target, while FQZ4 v1's adaptive coder landed
198,215 B below it (81.94 MB, 1.94 MB above 80 MB; ~0.04x coverage, no read overlap; overlap
matching loses ~400 KB vs order-10).

Streaming peak RSS (`/usr/bin/time -l`, 8 MiB blocks, threads=4, build `2112a80`, unchanged on Wave 5G): ONTZ SIGNAL
(SEDG) 1T enc 37.5 MB / dec 28.2 MB, 4T enc 51.9 MB / dec 58.6 MB; `signal-speed` 1T dec 33.5 MB
(8 MiB), 8T 2 MiB devnull 2.92 GB/s at 52.6–61.1 MB / pipe 2.64 GB/s at 51.1–60.9 MB (1 MiB
devnull 2.95 GB/s at 56.8–64.1 MB / pipe 2.60 GB/s at 50.6–53.1 MB; 1T 2 MiB 704 MB/s devnull /
658 MB/s pipe; 4T 2 MiB 2.64 GB/s devnull / 2.36 GB/s pipe); FASTQ FQZ1 1T 26.5 MB / 4T 50.9 MB;
DELTA enc/dec 51.8 / 55.5 MiB; FASTQ enc+gzip 51.3 MiB. All measured streaming configurations
are ≤ 64.1 MB (61.1 MiB); see [docs/ARCHITECTURE.md](ARCHITECTURE.md) §7 for the full
matrix.

The authoritative benchmark table is [docs/BENCHMARKS.md](BENCHMARKS.md); the hypothesis
ledger with rejected ideas and exact commands is [docs/EXPERIMENTS.md](EXPERIMENTS.md).

## Architecture overview

ONTZ is a block-oriented container around pluggable codecs. Blocks are independent, so encode and
decode parallelize trivially and a corrupted block never poisons its neighbours.

```mermaid
flowchart LR
    IN[raw input: ONTR / FASTQ / bytes] --> BR[BlockReader<br/>record-aligned blocks]
    BR --> Q[parallel pipeline<br/>bounded in-flight]
    Q --> ENC[codec encode<br/>STORE / DELTA / SIGNAL / FASTQ]
    ENC --> FR[block frame<br/>OBLK + CRC32C + XXH64]
    FR --> OUT[ONTZ v1 stream<br/>header + blocks + OIDX footer]
    OUT --> DEC[decoder<br/>codec dispatch by magic]
    DEC --> VER[verify comp CRC32C, raw CRC32C, raw XXH64]
    VER --> RAW[exact original bytes]
```

- **Container**: 16-byte file header (`ONTZ`, version 1, codec, flags, block_size, CRC32C of the
  first 12 bytes), 40-byte block frames (`OBLK`, codec, flags, hdr_len, seq, raw_len, comp_len,
  raw CRC32C, comp CRC32C, raw XXH64, CRC32C of the first 36 bytes), optional `OIDX` index footer
  (`FLAG_INDEX = 1`), block flags bit 0 = record-aligned. See
  [docs/ARCHITECTURE.md](ARCHITECTURE.md) for the exact layout and limits.
- **Codecs**: `STORE` (0), `SIGNAL` (1), `FASTQ` (2), `DELTA` (3), `POD5` (4), `BAM` (5), `VCF` (6), `BAM2` (7). Signal payload magics:
  `SEDG` (edge-aware Kalman, max < 24 MiB), `SCM3` (current max ≥ 24 MiB; `SCM1` historical/
  decode-only), `SLVL` (540-context rANS levels), `SFSH` (fast rANS/Rice, `signal-speed`),
  `SDW1` (dwell, auto default), `SFST` (Golomb-Rice), legacy `SKAL`. FASTQ payload magics: `FQZ1`
  (columnar rANS, < 16 MiB), `FQZ4` (v2 static rANS current; v1 cm decode-only, ≥ 16 MiB for
  template-header inputs), `FQZ3` (hierarchical pruned order-7..10 + homopolymer quality,
  fallback/decode), `FQZ5` (`fastq-cons` consensus), `FQZ9` (`fastq-nn` neural quality, current
  best), `FQZR` (`--ref` reference-guided), legacy `FQZ2`. POD5 payload magics: `P5MD` (skeleton +
  blob table), `P5SG` (SCM3 signal blocks), `P5FB` (fallback blobs). BAM payload magic `BAMZ`
  (v1 rANS fast path, v4 learned quality model). VCF payload magics `VCF3`/`VCFR` (legacy
  `VCF1`/`VCF2` decode-only). Parquet table mode `PQTZ` (`ontzip table enc|dec`).
- **Checksums**: CRC32C (Castagnoli) + XXH64 per block; hardware CRC32C via `src/checksum_hw.c`
  (4-way PMULL/PCLMUL, 14.1 GB/s from Blood) used by streaming decode; pure-Blood 2× unrolled
  `xxh64_u2` (~24.5 GB/s vs `std.hash` ~13.6–14.4 GB/s).
- **Streaming**: bounded in-flight blocks (codec-aware; initial_inflight 1M/2M = 8, 4M/8M = 3;
  max_inflight 1M = 10, 2M = 8, 4M/8M = 3; raw-buffer pool + channel pipeline), stdin/stdout, no
  temp files; peak RSS ≤ 64.1 MB (61.1 MiB) on the measured configurations.

## Verification

Wave 8A2 build (2026-12-31, base main `75b04c9` = Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A, Blood v0.0.28):
`blood check` ok; `blood lint` 0 findings (1 pre-existing advice); `blood test --timeout 120`
**299/299**; `blood build -o build/ontzip` **11,416,851 B** sha256
`49109b2a4155f52f1822a61768068fed51ca3e305f5639ecfbedd683d95b4900`; `selftest` 34/34;
`make linux` **11,781,856 B** static x86-64 ELF sha256
`97b5583b64df34c6279f433919cc5941994415cd4a63c9f883ca2882ce19ae39`; legacy conformance
**50/50** (16 legacy, 34 current; refreshed for `49109b2a…`). FST2 containers are byte-identical
to Wave 8A/8C and decode byte-exact with the C kernel; `bench --codec signal-fst2 --block-size
8M` 8T dec is **1291.9 MB/s** on `plasmid_subset.ontr` and **1467.7 MB/s** on
`signal_subset.ontr` (12T 1320.7 / 1459.5; load 3.1–4.3), above the 1 GB/s-class target;
POD5 FST2 8T dec is 249.9 / 215.8 MB/s (plasmid_556 / chrom). `--codec auto` is unchanged
(FST2 still slower than SFSH 8T on every corpus and +0.48–0.94% vs SCM3 8M; SCM3 8T also
beats FST2 on signal/chrom). Full conformance matrix and red-team suites were not re-run for
Wave 8A2 at the time (latest were Wave 7C H2e on `8494d77e…`). Superseded by the H2f verification on `fd59bc10…` and the Wave 9 H2g final verification on `79bc926c…` (68 experiments / 129 entries, 0 failures; red-team 0 serious; see `docs/REDTEAM_WAVE4.md` §13.11). Details: `docs/BENCHMARKS.md` Wave 8A2,
`docs/SPEC.md` Wave 8A2, `docs/EXPERIMENTS.md` Wave 8A2.

Historical Wave 3 status (2026-12-27, build `a3fb584c…`): `blood check` ok; `blood lint` exits 0
with **0 findings**; `blood test` **180/180** pass; `blood build` ok; `selftest` **10/10**;
`build/ontzip` **3,304,275 B** (sha256 `a3fb584c0a5e37fc8bb905a7e2943a4945bd525b10589be2842a47e826cd19ac`);
`make linux` builds a **3,661,264 B** static x86-64 ELF (sha256 `494792f8…`). `pod5-to-ontr
--stride 4` reproduces `corpora/signal_subset.ontr` byte-exactly (242 reads, 69,097,518
samples, 138,208,120 B). Bench harness: `tools/bench.sh verify` PASS (all Wave 1 + 31 Wave 2
reference baseline bytes match); `tools/bench.sh selftest` PASS (14 checks); `du -sh
~/ontzip` = 3.4 GB at that time.

Wave 5G build on `b2feaf3` (2026-12-29): `blood check` ok; `blood lint` 0
findings; `blood test` **263/263** (with `corpora/chrom_acc_576.pod5` and
`corpora/wave2/demo.bam` hardlinked; 3 POD5 tests need the gitignored
`corpora/chrom_acc_576.pod5`); `blood build -o build/ontzip` ok; `./build/ontzip selftest`
**34/34**; `make linux` ok; legacy conformance 48/48. Binaries: `build/ontzip` **10,143,027 B**
sha256 `2ed8494625a3c7559968b8ff71aba5d3a20a78e41a8f8605fb4dbae03b6e2e04`;
`build/ontzip-linux` **10,252,136 B** static x86-64 ELF sha256
`4232ddd2a1ebfd2d831707a2de3bd863e6df58983ee4849bcf55e420bf1bd561`. Codec outputs are identical
to the pre-5G build `2112a80` (`0cbad2c8…` / `616a7034…`) except the POD5 `get-read` ONTR header
read_id UUID fix (D20). Workspace `du -sh ~/ontzip` = 6.0 GB (budget 24 GB / keep
≤ 23 GB).

```sh
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
blood check && blood lint && blood test && blood build -o build/ontzip
./build/ontzip selftest
./build/ontzip pod5-to-ontr corpora/chrom_acc_576.pod5 /tmp/subset.ontr --stride 4
cmp /tmp/subset.ontr corpora/signal_subset.ontr && echo byte-exact
tools/conformance.sh --all --wave2  # 97 entries / 48 experiments / 15 corpora, all PASS
tools/bench.sh verify && tools/bench.sh selftest
```

Conformance/red-team final (E1; `docs/conformance/`):
**97 entries across 48 experiments and 15 corpora, all PASS, 0 failures, 0 crashes/leaks, 100%
SHA-256 bit-exact** (run spans builds `03a1caf3…` 45 entries, `76d9c192…` 46 entries and `a3fb584c…` 6 bam2 rows; the
leaderboard header lists the shas and per-entry `build_sha256` attributes every row). Red team
(`run_redteam.py --group all`): **1059 ok, 305 clean_fail, 69 accepted_invalid, 0 trap, 0 crash,
0 timeout, 0 silent_corruption, 0 wrong_roundtrip** (signal 224/30/8 incl. `signal-scm2`; fastq
249/14/20 incl. `fastq-cons`; pod5 52/13/3; bam 164/59/9 (bam v1 97/32/2 + bam2 67/27/7);
vcf 104/2/4; ref 97/28/3; container 16/134/22; raw 147 ok; cli 6 ok / 25 clean_fail). Fuzzers:
**21,885 mutations on the Wave 3 build `a3fb584c…`, 0 serious findings** (`fuzz_pod5.py --quick` 1,221 file +
1,057 payload; `fuzz_bam.py --quick` 2,075 file + 553 payload; `fuzz_bam.py --codec bam2
--quick` 2,075 file + 509 payload; `fuzz_ref.py --quick` 2,147 pair + 527 payload;
`fuzz_table.py --quick` 1,664; `fuzz_codec_payloads.py` pod5 2,853, bam 1,454, bam2 1,343,
fastq-cons 1,454, signal-scm2 1,453, vcf 1,500). bam2 rows added on `a3fb584c…`. Earlier
Wave 1 red-team fixes remain verified (3 signal codecs, 4 FQZ4 (cm) trap classes, `--codec auto`
ONTR fallback; case suite 627 checks 0 traps; 36 accepted_invalid documented).

## Wave 9 H2g final verification on main `c420996` (2026-12-31)

Final Wave 9 verification pass on `origin/main` `c420996` (Wave 9A FQZ10 C SMix2 kernel +
transposed 128/64 split pipeline; Wave 9B BAMZ v6 SME decode two-worker batch policy; Wave 9C
competitor baselines docs; Wave 9D Python API package; Wave 9E v1.0.0 release readiness; on
Wave 8 H2f `00d814e`; Blood v0.0.28). Final binaries: `build/ontzip` **11,466,707 B** sha256
`79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`; `build/ontzip-linux`
**11,817,248 B** static x86-64 ELF sha256
`4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`.

- **Gates:** `blood check` ok; `blood lint` 0 findings (1 pre-existing advice); `blood test
  --timeout 120` **300/300**; `selftest` 34/34; legacy conformance **50/50** (16 legacy, 34
  current; refreshed for `79bc926c…`); Python API 16/16 tests; `make linux` ok.
- **Conformance matrix** fresh on `79bc926c…` (5 balanced queues, 2026-12-31T19:38:30Z–20:58:12Z,
  merged 2026-12-31T21:01:41Z): **68 experiments / 129 entries / 25 corpora, 0 failures, 0
  probe failures, 31 skipped**, every entry `build_sha256=79bc926c…`, **1,909/1,909 edge-case
  checks** and **66/66 extra checks** pass; all 128 H2f entry sizes and decoded SHA-256 values
  byte-identical, plus new `sig-speed2` (56,055,846 B). See `docs/conformance/`.
- **Red-team** fresh on `79bc926c…` (2026-12-31T19:40:17Z–19:54:09Z, 832.3 s): **0 serious
  findings** — corrupt 16 codecs / 28,616 cases (28,566 clean_fail, 50 accepted_invalid bam2);
  fuzz 21 targets / 1,856 cases (1,280 file + 576 payload); stream 22/22; cross_version 47/47
  (21 legacy); platform 33/33 (`bamz6_mm6`, `ontc_cram_recipe` `oob=74`); audit 39 probes, 38
  ok / 1 info / 0 defects; see `docs/REDTEAM_WAVE4.md` §13.11.
- **16-member ONTC v2 archive:** **1,588,552,216 B** sha256
  `41e44ef4c367e4e01fd233cacf56c720fee0c07359d7a07369632b6af9d70357` (174,357 chunks, 212
  blocks; create 2182.70 s real / 4159.46 s user / 39.27 s sys, max RSS 2,078,326,784 B);
  key sizes unchanged (FST2 116,636,621 / 56,578,012 / 516,167,464 / 231,325,124 B; BAMZ v6
  `bam2 --ref` 91,470,017 / 41,563,780 / 30,126,526 B; FQZ10 76,417,107 / 155,009,073 /
  270,169,721 B; VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B).
- **x86-64 Linux runtime:** GitHub Actions `ubuntu-latest` run
  [53027258651](https://github.com/Timmy6942025/ontzip/actions/runs/53027258651) (2026-12-31):
  asset sha256 verified, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK,
  legacy conformance 50/50 (16 legacy, 34 current), 9 byte-exact round-trips.

## Cross-compile (static Linux binary)

`make linux` runs `tools/build_linux.sh`: `blood build --target x86_64-unknown-linux-musl --emit
ir` + `zig cc -target x86_64-linux-musl -static`, compiling the vendored zstd 1.5.7 amalgamation
(`third_party/zstd/`) for the POD5 VBZ reader. Historical Wave 3 output: `build/ontzip-linux`,
**3,661,264 B** static x86-64 ELF, stripped, no `INTERP`/`NEEDED`, sha256
`494792f83b42d84d3a7c645f08ea9887f8dd496a3d4b06fb54038181544a034c` (BLOOD_CPU=x86-64-v3 default,
`BLOOD_CPU=generic` for baseline x86-64). Historical Wave 5G output: `build/ontzip-linux`
**10,252,136 B** static x86-64 ELF, sha256
`4232ddd2a1ebfd2d831707a2de3bd863e6df58983ee4849bcf55e420bf1bd561` (pre-5G build `2112a80`:
`616a7034…`). Current Wave 9 H2g output (final build on `c420996`): `build/ontzip-linux` **11,817,248 B**
static x86-64 ELF, sha256
`4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`. Runtime execution on
x86-64 Linux is verified on GitHub Actions `ubuntu-latest` (run 53027258651, 2026-12-31 on
the final build): asset sha256 verified, `selftest` 34/34, `corpus selftest` OK, legacy
conformance 50/50 (16 legacy, 34 current), and 9 byte-exact round-trips (signal-scm3, fastq,
fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2). Earlier verified build (Wave 8 H2f):
`build/ontzip-linux` 11,782,048 B `095e2801…` (run 52886454198). The Wave 8R build on main `6379e87` was
11,700,128 B `b2883590…` (run 52866886525: 49/49 and 7 round-trips); the first run
(52817184646) failed 8/49 legacy fixtures before the x86-64 scalar-path fixes in commit
`6379e87`. Full recipe and troubleshooting:
[docs/CROSSCOMPILE.md](CROSSCOMPILE.md).

```sh
export PATH="$HOME/.blood/bin:$PATH"
make linux
file build/ontzip-linux
shasum -a 256 build/ontzip-linux
```

## Wave 10 H2h final verification on main `5b95cba` (2027-01-01)

Final Wave 10 verification pass on `origin/main` `5b95cba` (Wave 10A libontzip C ABI, Wave 10B
`version`/v1.0.1 bump, Wave 10C ONTC parallel block compression + streaming VCF/BED range decode
+ verify cache/lanes, Wave 10D BAMZ multi-block standalone decode/random access; on Wave 9 H2g
`c420996`; Blood v0.0.28). `build/ontzip` **11,533,043 B** sha256
`bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432`; `build/ontzip-linux`
**11,903,328 B** static x86-64 ELF sha256
`2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef`; `blood check` ok,
`blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **304/304**,
`selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for
`bf2b6537…`), `make lib` / `make lib-test` ok (`build/libontzip.dylib` 10,153,244 B
`e7b0b5b7…`, `build/libontzip.a` 14,870,672 B `7218adad…`, 15 exported symbols, 13 ctypes
tests), Python **29/29**, `make linux` ok.

- **Full conformance matrix** fresh on `bf2b6537…`: 68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, 1,909/1,909 edge-case checks, 66/66 extra checks. All 129 H2g entries have
  byte-identical `comp_bytes` and decoded SHA-256.
- **Red-team suites** fresh on `bf2b6537…` (2027-01-01T01:22:59Z–01:43:35Z, 1236.3 s):
  `serious_total=0` — corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream
  22/22, cross_version 47/47 (21 legacy), platform 35/35 (33 + new `ontc_stream_range` +
  `bamz_random_access`), audit 41 probes 40 ok / 1 info / 0 defects (+ new `version_command` +
  `libontzip_error_paths`); see `docs/REDTEAM_WAVE4.md` §13.12.
- **16-member ONTC archive** 1,588,552,216 B sha256 `41e44ef4…` (16 members, 3 refs, 174,357 chunks, 212 blocks; create 1975.38 s real / 4561.50 s user / 15.85 s sys, max RSS 2,222,800,896 B at load 17.07→50.77; verify 1833.32 s real / 4395.22 s user / 11.52 s sys, max RSS 2,381,955,072 B, OK 16/16; 12/12 routed VCF/BED range reads byte-identical to full extracts, 0.15–1.50 s, RSS 48–120 MB under load 45–57); range reads on routed VCF/BED members byte-identical to
  full extracts and expected SHA-256 values (4×64 KiB main ranges + 8 boundary ranges,
  including empty and short tail ranges).
- **BAMZ random-access feature check** on a 6-block `demo_tumor.bam` slice (raw 5,988,139 B,
  138 records, container 1,311,142 B `66e06d32…`): sidecar 1,564 B `e5967c85…`; `get-block`
  0/2/5 byte-exact (`af5cc9cb…`, `8baed741…`, `48dea9fc…`); `get-record 60` `c4c73f7a…`;
  `get-region chr20 17350000 17354000` 138 records `9137ac08…`; `get-range` equals full `dec`
  (`0f70b9d3…`); `bam2sam` equals `samtools view -h --no-PG` (`58b4b59f…`). Timings under
  load 50–66 were 20–160 s per command; dedicated Wave 10D timings at load 8.8–9.8 are the
  reference.
- **x86-64 Linux runtime verified** on GitHub Actions run 53068715636 (2027-01-01): asset
  sha256 `2cfa8746…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK,
  legacy conformance 50/50, 9 byte-exact round-trips. `.github/workflows/linux-verify.yml`
  sha256 pin updated in commit `5b95cba`.
- **`docs/QUICKSTART.md` walkthrough** re-run end-to-end on `bf2b6537…`: every size and
  SHA-256 matched the captured outputs; Python 29/29.
- **Pre-existing observations** (reproduced on the v1.0.0 build `79bc926c…`, not introduced by
  Wave 10, not fixed in H2h): see `docs/REDTEAM_WAVE4.md` §13.12.

## Wave 11+12 H2i final verification on main `6d85ab1` (2027-01-01)

Final Wave 11+12 verification pass on `origin/main` `6d85ab1` (Wave 12A ONTC DNA-CM block
codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8` / Wave 10
H2h `3ecd996`; Blood v0.0.28). `build/ontzip` **11,666,019 B** sha256
`999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`; `build/ontzip-linux`
**12,048,096 B** static x86-64 ELF sha256
`cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok,
`blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at
`src/cram/cram.blood:113`), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy
conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), `make lib-test`
13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B
`6c2ec5b6…`, 15 exported symbols, C smoke against both libraries, 13 ctypes tests), Python
**46/46**, `make linux` ok. No product code changed in H2i.

- **Full conformance matrix** fresh on `999bfd1d…`: Full conformance matrix fresh on `999bfd1d…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T05:44:21Z–07:36:30Z, merged 07:36:57Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped (explicit `--experiment` selection of the 70 runnable experiments; the 31 non-runnable discovery entries H2h listed as skipped are not part of this run), **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=999bfd1d…`; all 129 H2h entries present with identical decoded SHA-256 and only the 9 VCF4 size changes (3 experiments × GIAB/SUP/Tier1) plus 6 added `integrated-cli-bam2-1t`/`integrated-cli-bam2-ref-1t` entries (3 bam corpora each; +102 edge checks, +6 extra checks); see `docs/conformance/README.md` and `docs/conformance/results.json`.
- **Red-team suites** fresh on `999bfd1d…` (2027-01-01T06:10:13Z–06:26:18Z, 965 s):
  `serious_total=0` — corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream
  22/22, cross_version 47/47 (21 legacy), platform 38/38 (35 + new `ontc_dna_cm`,
  `vcf4_side_streams`, `ontc_bam_range`), audit 46 probes 43 ok / 3 info / 0 defects (43 +
  new `help_no_dna_cm`, `dna_cm_opt_out`, `corpus_range_overflow`); see
  `docs/REDTEAM_WAVE4.md` §13.14.
- **Combined 16-member ONTC archive on the final tree** **1,583,848,593 B** sha256
  `90715720e24c6bc036662fd60197c5bf6e7963d46b719add320da00a62ef4444` (16 members, 3 refs,
  174,194 chunks, 212 blocks: 153 raw, 31 zstd, 0 LZMA, 28 DNA-CM; create 1,393.82 s real /
  4,313.63 s user / 17.50 s sys, max RSS 4,540,497,920 B at load 5.52→15.62; delta vs Wave
  12A archive 1,585,502,696 B `19d4e285…` = −1,654,103 B (−0.1043%), vs Wave 11B baseline
  1,588,552,216 B `41e44ef4…` = −4,703,623 B (−0.2961%)). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **2,362.71 s real / 5,452.64 s user / 14.91 s sys, max RSS 2,366,062,592 B** (06:07:41Z→06:47:04Z, load 15.62→26.92). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 41.08 s real / 132.69 user / 0.75 sys / 1,463,517,184 B RSS at `--threads 12` (load 21.79→22.59) and 113.41 s / 113.08 / 0.25 / 394,100,736 B at `--threads 1` (load 22.59→11.15); `chr20.fna` (65,518,244 B) 11.31 s / 35.36 / 0.48 / 1,466,499,072 B at 12T (load 11.15→11.70) and 29.57 s / 29.43 / 0.09 / 393,428,992 B at 1T (load 11.70→10.78); SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12 cases, load 10-24): all 12 byte-exact vs the original source file slice (4×64 KiB main ranges + 0+100 + 50,000,000+131072 + tail clamps 868 / 38,211 / 48,955 B + empty range 0 B `e3b0c442…` + 0+100); 0.17-1.43 s each, max RSS 57.5-346.8 MB. Full extracts streamed to SHA-256 for all 4 routed members match the source (`giab_hg001_happy.vcf.gz` 11.22 s / 359.6 MB RSS, `hg002_sup_wf_sv.vcf.gz` 4.53 s / 816.9 MB, `hg002_sv_tier1_v0.6.vcf.gz` 5.16 s / 305.9 MB, `chrom_acc_pba15156_pileup_A0.bed.gz` 8.96 s / 355.6 MB at `--threads 12`, load 6.75→7.58); full extracts of the 3 BAM members streamed to SHA-256 = source (`demo.bam` 271.30 s / 430.96 user / 1,257,865,216 B RSS, `demo_normal.bam` 233.47 s / 418.88 / 714,129,408 B, `demo_tumor.bam` 329.74 s / 623.29 / 918,110,208 B at `--threads 12`, load 7.58→2.39). BAM partial ranges (Wave 11B path) on the final archive: demo b3 211.76 s / 478.56 user / 770,293,760 B RSS (load 11.27→16.34); normal b0 227.71 s / 760.42 user / 476,299,264 B (load 16.34→15.54); tumor b3 412.72 s / 1,193.81 user / 690,667,520 B (load 15.54→43.91); demo boundary (blocks 0+1) 506.88 s / 752.93 user / 832,028,672 B (load 43.91→37.96); normal boundary 380.99 s / 686.42 user / 775,536,640 B (load 24.87→27.94); tumor boundary 395.94 s / 648.05 user / 1,145,143,296 B (load 27.94→11.09); demo empty 103.44 s / 103.14 user / 679,133,184 B (load 11.09→6.75); demo clamp 102.81 s / 102.56 user / 746,274,816 B (load 6.75→6.75). All 8 outputs byte-identical to the original `corpora/wave2/*.bam` slices (SHA-256 `1017f9a6…`, `941893a3…`, `f76bc4bc…`, `db391fa6…`, `ff5a79ec…`, `210a366a…`, `e3b0c442…`, `41f45e0c…`); bad requests (non-numeric offset/length, negative, missing member, 2^63 with len 0) fail cleanly rc=1-2. Note: the empty/clamp ranges take ~103 s single-thread CPU because `extract_range_ontz_bgzf` materializes the in-memory BAM reference from the ONTC ref member (`demo.fasta` 238 MB / `chr20.fna` 65 MB), which on the final tree are DNA-CM blocks (single-thread DNA-CM decode ~2.4 MB/s: 113.4 s for demo.fasta, 29.6 s for chr20.fna; LZMA in Wave 11B decoded in ~1.7 s). The range slice itself decodes only the overlapping BAM2 blocks; outputs are byte-exact. Wave 11B landing numbers were 86-330 s per range at load 4-26; H2i times are higher because of load 11-44 plus the DNA-CM ref decode.
  Old readers `bf2b6537…` / `86315f12…` / `4afd26f9…` / `2d1052a7…` reject the archive
  cleanly (`corpus: invalid: bad block table entry`).
- **VCF4 on the final build:** GIAB **20,599,877 B** (`de5edef1…`), Tier1 **9,795,367 B**
  (`acb72e39…`), SUP **19,668,485 B** (`787c06c9…`); decoded SHA-256 = source; container
  sha256 `47738bb6…` / `486b74d6…` / `26cb077f…`; timings under load 24-32 in
  `docs/BENCHMARKS.md`.
- **`--no-dna-cm` opt-out on `chr20.fna`:** 14,324,590 B sha256
  `51045106b8e05fdfb36ebeeb949899fbd3296afcdf9aae08aeb2aa5ae488ddf3`, 8 blocks all LZMA
  (0 DNA-CM); verify OK 1 member; extract SHA-256 = source.
- **x86-64 Linux runtime verified** on GitHub Actions run **53097702144** (2027-01-01, head
  `dba7c88`): asset sha256 `cc915742…` OK, static stripped x86-64 ELF, selftest 34/34, corpus
  selftest OK, legacy conformance 50/50, 9 byte-exact round-trips. `.github/workflows/linux-verify.yml`
  sha256 pin updated in commit `dba7c88`.
- **`docs/QUICKSTART.md` walkthrough** re-run end-to-end on `999bfd1d…`: **67/67 commands pass** (failures=0, 88.5 s; every size and SHA-256 matched the captured outputs; the `info` example now runs on `/tmp/ontz-qs/signal.ontz`; Python 46/46 tests).
- **Pre-existing observations** (not introduced by Waves 11-12, not fixed in this
  verification-only pass): pre-existing `corpus range` CLI offset+length u64 overflow trap
  (`src/corpus/cli.blood:220`; reproduced on Wave 10 H2h, Wave 11A, Wave 11B, Wave 12B);
  top-level `--help` omits `--no-dna-cm` and `--no-lzma` (both in `corpus` usage and docs);
  see `docs/REDTEAM_WAVE4.md` §13.14. `docs/RELEASE_NOTES_v1.0.1.md` describes this
  H2i-verified v1.0.1 candidate (`main` `8e58609`); the v1.0.1 tag and GitHub release are
  created by the Captain after the owner's go-ahead.

## Wave 14A — FQZ10 SME batch-16 quality MLP path (2027-01-01)

Lands frontier round 3 H1 (PASS) in the production FQZ10 quality coder. Final build
(rebased onto `origin/main` `8a3ae9e` = Wave 13A) `build/ontzip` **11,699,123 B** sha256
`6e616b398ee7885fc76a3be1c245ed90b64faab9ddc513f5b4a4cac5974d9670`, `build/ontzip-linux`
**12,054,688 B** static x86-64 ELF sha256
`afb330709a038a47cea6b77aad50e007891b37d641d9a2a5f283ec356efe8e54` (Blood v0.0.28; source
changes `src/ffi/fqz9_qual.c`, `src/fastq/nn_codec.blood`, `tests/fastq_nn_tests.blood`).
Timings below were measured on build `9fc32514...` (11,682,595 B, pre-rebase base `b87af1e` +
Wave 14A; fastq-nn sources identical to final `6e616b39...`, which re-produced the gm200 and
full gm containers byte-identically).

- **Policy:** Apple SME host + eligible model (2x192 MLP, Dpad 4..640 multiple of 4) +
  input >=262,144 bases and >=64 reads -> SME batch-16 MLP path with
  T = 16 x min(12, 2 x clamp(threads,1,16)) streams capped to `floor(n_reads/16)x16` and 255
  (min 64), deterministic LPT read assignment for T>16. Default `--threads 4` -> T=128
  (8 workers); `--threads 6+` -> T=192 (12 workers); `--threads 2` -> T=64; `--threads 1` ->
  canonical T=1. Non-SME hosts, ineligible models and small inputs keep T=clamp(threads,1,16)
  (default 4 -> T=4) and byte-identical old containers. Decode parses T=1..255, derives
  workers from stored T, uses SME batch for T>=64 on SME+eligible model, else canonical
  NEON/scalar fallback (T<=16 split pipeline; T>16 LPT dynamic jobs). `ONTZIP_SME=0`
  disables SME encode/decode; `ONTZIP_SME_T=N` (16..255) forces T for experiments/tests.
- **gm24631_271.fastq.gz (246,637,171 raw B, 123,012,560 bases; raw SHA `417e1b94...`):**
  old h2i baseline (`999bfd1d...`, T=4) enc 137.07 s real / 394.80 user / 1.442 GB RSS,
  76,417,107 B `30bbdffc...`; dec 124.14 s / 415.73 user / 1.596 GB RSS. Final build
  (`9fc32514...`) T=128 enc 43.71 s / 158.85 user / 1.501 GB RSS, **76,418,655 B**
  `829aac1a...` (+1,548 B, +0.0020%); T=192 enc 42.00 s / 158.04 user / 1.521 GB RSS,
  **76,419,465 B** `b1000b66...` (+2,358 B, +0.0031%). T=128 dec 44.87 s / 157.34 user /
  1.619 GB RSS; T=192 dec 44.51 s / 165.27 user / 1.631 GB RSS; old T=4 container dec
  122.77 s / 409.85 user; all decoded SHA-256 = `417e1b94...`. Speedups: enc T=128 3.19x wall
  / 2.49x user; dec T=128 2.77x wall / 2.64x user. T=192 vs T=128 is within load noise
  (user CPU ~equal, +810 B), so default stays T=128. `ONTZIP_SME=0` fallback dec of T=128
  (pre-fix build) 60.89 s / 432.21 user at load 8.8->60.1, SHA match.
- **Zymo / 16S (final build, default T=128):** zymo 155,010,632 B `548bb553...` (+1,559 B vs
  155,009,073 B `547c9b03...`), enc 77.74 s / 346.57 user / 2.567 GB RSS, dec 91.35 s /
  366.74 user / 2.841 GB RSS, decoded SHA `4fb5bda6...` = raw; 16S 270,171,281 B
  `dc859bd0...` (+1,560 B vs 270,169,721 B `e2e2e5da...`), enc 144.51 s / 612.43 user /
  3.164 GB RSS, dec 160.27 s / 628.33 user / 3.615 GB RSS, decoded SHA `d8ea3349...` = raw.
  Old container sizes/sha unchanged on non-SME hosts.
- **gm200 fixture:** containers T=1 5,033,570 `62b5b78b...`; T=4 5,033,608 `f85b07f2...`;
  T=16 5,033,759 `9e634c9f...`; T=64 5,034,360 `c66f2ff9...`; T=128 5,035,156 `6a8e35f0...`;
  T=192 5,035,956 `0d1eab35...`; T=16 SME vs canonical byte-identical; old binary decodes
  T=16 and rejects T=128 cleanly (`CodecError.Invalid`); v2 gm200 old vs new byte-identical
  (5,079,798 B `aa836fe4...`).
- **Compatibility / gates:** FQZ9 v2 unchanged (gm v2 77,933,887 B `c94f1bb6...`, enc 120.28 s
  / 384.80 user / 1.381 GB RSS; gm200 v2 old vs new byte-identical); new decoder accepts
  T=1..255 (T=0 rejected -2; T=17/T=255 parser test); final build `6e616b39...`:
  `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120`
  **316/316** (313/316 without the pod5 corpus hardlink), `selftest` 34/34, legacy conformance
  **50/50** (refreshed for `6e616b39...`), Python **46/46**, `make lib-test` 13/13
  (`build/libontzip.dylib` 10,219,436 B `84a60708...`, `build/libontzip.a` 15,013,008 B
  `871d82cd...`), `make linux` ok. `tools/conformance.py` expected_bytes updated for
  SME-host T=128 (gm 76,418,655, zymo 155,010,632, 16S 270,171,281; v2 gm 77,933,887
  unchanged). Full conformance matrix and red-team suites were not re-run for Wave 14A (superseded by the Wave 13+14 H2j final verification below).

## Wave 14B — BAMZ v6 6 MiB default block size + SME batch worker policy (2027-01-01)

Base `origin/main` `3e25cad` (Wave 14A FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e`
on Wave 13C `b87af1e` on H2i-verified `8e58609`; Blood v0.0.28). BAMZ v6 (`--codec bam2`) now defaults to **6 MiB** blocks
(`DEFAULT_BAM2_BLOCK = 6_291_456`) instead of the historical 32 MiB effective default, and
the SME batch decode path uses `nw = clamp(ceil(nblocks / 16), 2, nt)` workers so each
worker's 16-lane SMOPA batch is full. Explicit `--block-size` values are honored verbatim
(`--block-size 32M` reproduces the historical container bytes); `--profile max`/`archive`
keep 32 MiB; BAM v1/VCF/BED defaults are unchanged; ONTC BAM2 members follow the 6 MiB
default. No ONTZ container, payload version, B4 framing, model, or decoder acceptance rule
changed.

**Final build (Wave 14B on `3e25cad`):** `build/ontzip` **11,699,123 B** sha256 `846289b7…`, `build/ontzip-linux` **12,054,816 B** static x86-64 ELF sha256 `3b53e1e7…`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **317/317**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `846289b7…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`), `make linux` ok.

**Why 6 MiB.** 6 MiB maximizes 4T decode throughput across the sweep (164.81 s vs 178.47 s for 4M, 198.46 s for 8M, 264.80 s for 12M, 273.91 s for 16M, 338.38 s for 32M) at the smallest container-size penalty among the fast options (+123,217 B / +0.1347% vs 4M +173,117 B / +0.1893%). It cuts tumor 4T decode wall 2.05×, user CPU 1.13×, instructions 24.2% and cycles 1.17× vs 32 MiB; 12T wall 2.38×, user 1.19×, instructions 24.2%, cycles 1.23×. Normal/demo gain more: 2.45–2.76× wall, 43–47% fewer instructions. 4M is 11% faster wall than 6M at 12T on tumor (121.31 vs 135.07 s) but 8.3% slower at 4T and costs 0.055 percentage points more bytes, so 6 MiB is the balanced default.

**Tumor block-size sweep (4T/12T, decoded SHA-256 `a1258890…` for every config):** 

| Block size | Blocks | Container bytes | Δ vs 32 MiB | 4T enc real / user (s) | 12T enc real / user (s) | 4T dec real / user (s) | 4T MB/s | 4T instr / cycles (T) | 12T dec real / user (s) | 12T MB/s | 12T instr / cycles (T) | Load (4T dec / 12T dec start) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 32M | 12 | 91,470,017 | +0 (+0.0000%) | 161.40 / 527.67 | 85.34 / 788.90 | 338.38 / 665.75 | 1.129 | 4.956 / 2.087 | 321.91 / 625.38 | 1.187 | 4.956 / 2.006 | 14.2 / 9.9 |
| 16M | 23 | 91,506,401 | +36,384 (+0.0398%) | 142.09 / 518.01 | 84.85 / 752.86 | 273.91 / 475.41 | 1.395 | 3.969 / 1.546 | — | — | — | 6.0 / — |
| 12M | 31 | 91,525,134 | +55,117 (+0.0603%) | 135.97 / 505.02 | 87.27 / 755.21 | 264.80 / 515.31 | 1.443 | 3.754 / 1.648 | — | — | — | 19.5 / — |
| 8M | 46 | 91,559,179 | +89,162 (+0.0975%) | 136.52 / 516.11 | 81.69 / 772.69 | 198.46 / 578.01 | 1.925 | 3.743 / 1.775 | — | — | — | 9.2 / — |
| 6M | 62 | 91,593,234 | +123,217 (+0.1347%) | 134.64 / 515.15 | 86.46 / 791.94 | 164.81 / 590.50 | 2.318 | 3.758 / 1.786 | 135.07 / 524.70 | 2.829 | 3.758 / 1.637 | 7.6 / 4.0 |
| 4M | 92 | 91,643,134 | +173,117 (+0.1893%) | 132.87 / 513.76 | 78.83 / 795.90 | 178.47 / 634.43 | 2.141 | 3.984 / 1.896 | 121.31 / 626.85 | 3.150 | 3.749 / 1.882 | 9.6 / 4.7 |


**Normal and demo (32 MiB baseline vs 6 MiB default, 4T/12T):** 

| Corpus | Block size | Blocks | Container bytes | Δ vs 32 MiB | 4T enc real / user (s) | 12T enc real / user (s) | 4T dec real / user (s) | 4T MB/s | 12T dec real / user (s) | 12T MB/s | Decoded SHA-256 |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| normal | 32M | 5 | 41,563,780 | +0 (+0.0000%) | 83.07 / 214.63 | 59.94 / 238.36 | 210.15 / 397.59 | 0.778 | 211.42 / 399.86 | 0.773 | `656f95f8b735…` |
| normal | 6M | 27 | 41,653,647 | +89,867 (+0.2162%) | 59.86 / 220.49 | 36.61 / 347.89 | 85.89 / 169.41 | 1.904 | 86.08 / 169.71 | 1.899 | `656f95f8b735…` |
| demo | 32M | 4 | 30,126,526 | +0 (+0.0000%) | 55.89 / 175.38 | 55.47 / 175.99 | 188.88 / 369.56 | 0.680 | 166.41 / 324.15 | 0.772 | `cdb6ed56e3f7…` |
| demo | 6M | 21 | 30,208,111 | +81,585 (+0.2708%) | 51.71 / 184.43 | 42.90 / 275.57 | 68.39 / 131.65 | 1.879 | 68.32 / 131.50 | 1.881 | `cdb6ed56e3f7…` |


**Worker-policy A/B (old binary `999bfd1d…` on the same containers):** 

| Corpus | Block size | Threads | New policy nw | New dec real / user (s) | Old policy nw | Old dec real / user (s) | New wall vs old | New vs old instr / cycles (T) | Old decoded SHA match |
|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| tumor | 12M | 4T | 2 | 264.80 / 515.31 | 4 | 188.54 / 713.16 | 0.71× | 3.754 / 1.648 vs 4.455 / 2.183 | True |
| tumor | 6M | 4T | 4 | 164.81 / 590.50 | 4 | 140.95 / 524.54 | 0.86× | 3.758 / 1.786 vs 3.759 / 1.608 | True |
| tumor | 6M | 12T | 4 | 135.07 / 524.70 | 12 | 172.81 / 1676.01 | 1.28× | 3.758 / 1.637 vs 5.183 / 5.507 | True |
| tumor | 4M | 12T | 6 | 121.31 / 626.85 | 12 | 140.00 / 1208.01 | 1.15× | 3.749 / 1.882 vs 4.451 / 3.910 | True |
| normal | 6M | 12T | 2 | 86.08 / 169.71 | 12 | 142.66 / 1572.94 | 1.66× | 1.672 / 0.605 vs 3.181 / 5.267 | True |
| demo | 6M | 12T | 2 | 68.32 / 131.50 | 12 | 123.06 / 1349.55 | 1.80× | 1.220 / 0.459 vs 2.509 / 4.517 | True |


**Byte-exactness and compatibility.** Old binary `build/ontzip-baseline` (`999bfd1d…`) decoded every new 6 MiB container byte-exactly: tumor 12M 4T (188.54 s, decoded SHA match); tumor 6M 4T (140.95 s, decoded SHA match); tumor 6M 12T (172.81 s, decoded SHA match); tumor 4M 12T (140.00 s, decoded SHA match); normal 6M 12T (142.66 s, decoded SHA match); demo 6M 12T (123.06 s, decoded SHA match); plus the new default `sample.bam2.ontz` (`4af67696…`, 6,291,456 header) -> raw sample BAM `606ca21c…`. The new binary decoded every historical 32 MiB container byte-exactly: tumor 32M 4T (338.38 s, decoded SHA match); tumor 32M 12T (321.91 s, decoded SHA match); normal 32M 4T (210.15 s, decoded SHA match); normal 32M 12T (211.42 s, decoded SHA match); demo 32M 4T (188.88 s, decoded SHA match); demo 32M 12T (166.41 s, decoded SHA match). Explicit `--block-size 32M` on the new build reproduces the pre-Wave-14B containers byte-for-byte (tumor `edb4dbbc…` 91,470,017 B, normal `662cc3ed…` 41,563,780 B, demo `5e95373f…` 30,126,526 B; `sample.bam2.ontz` `e1cd24d3…`).

**ONTC 16-member archive delta.** 16-member ONTC archive created on the rebased final build `846289b7…` from `experiments/ontc-v3/manifest.tsv` (sha256 `c62a6d49…`, `corpus create ... --threads 12`): **1,584,145,154 B** sha256 `d3d94ace3c9eea359dabf966dde0be81394705db385debe96ab174220523455d`, 16 members, 3 refs, 174,436 chunks (+242), 212 blocks; `unique_bytes` 1,772,531,122 B, `dedup_saved` 64,764,439 B, `blocks_raw` 1,772,531,122 B, `blocks_comp` 1,583,611,558 B, metadata raw 1,958,481 / comp 533,500 B; create **821.18 s real / 3,404.49 s user / 24.11 s sys, max RSS 4,720,197,632 B**. Delta vs H2i archive 1,583,848,593 B sha256 `90715720…` = **+296,561 B (+0.0187%)**: BAM2 member content +294,669 B (demo +81,585 / normal +89,867 / tumor +123,217), zymo FQZ10 member content +2,347 B raw (155,011,420 B at Wave 14A T=192 vs 155,009,073 B old; +1,427 B compressed, 920 B zstd savings), metadata comp +465 B (raw +1,210 B for 242 extra chunks; blocks_comp +296,096 B). `corpus info` (new build) rc=0, 16 members; old reader `999bfd1d…` `corpus info` rc=0 and `corpus extract demo.bam` rc=0, output 69,977,139 B sha256 `c48afe5d…` = source (224.93 s real / 1,447.44 user / 4.49 sys / 1,258,668,032 B RSS at `--threads 12`). Full `corpus verify` was not re-run for Wave 14B (H2j re-verified the archive OK 16/16; see below).

**Tests and gates.** `tests/bam_tests.blood` adds "bamz v6 default block size and explicit override" (default header 6,291,456 B; 1T/4T byte-identical default container; explicit `--block-size 8M` header 8,388,608 B and bytes differ; explicit `1024` multi-block roundtrip payload v6; `--profile max` header 33,554,432 B; `effective_block_size` unit checks). `python/ontzip/_report.py` lib report `block_size` for `bam2` = 6,291,456. Gates (rebased onto `3e25cad`): `blood check` ok; `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`); `blood test --timeout 120` **317/317**; `selftest` **34/34**; legacy conformance **50/50** (16 legacy, 34 current; refreshed for `846289b7…`); Python **46/46**; `make lib-test` **13/13** (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`); `make linux` ok (`build/ontzip-linux` 12,054,816 B `3b53e1e7…`). Full conformance matrix, red-team suites, combined 16-member archive verify and Linux runtime were re-run in the Wave 13+14 H2j final verification below; `docs/conformance/legacy_fixtures.{json,md}` refreshed for `846289b7…`.


## Wave 15A H2k final verification on main `27519fc` (2027-01-02)

Independent verification and landing pass on Wave 15A (`ed36be50` + H2k-fix `27519fc` =
FQZ9 v3 reference-relative `fastq-nn`, `--ref`/`--paf`, append-only archive version 3; on
`7395555` = Wave 13+14 H2j-verified Wave 14B BAMZ v6 6 MiB default + SME batch worker
policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e`
fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; Blood v0.0.28).
H2k changed documentation, conformance/red-team results and the Linux-verification workflow
pin only in the final commits — no product code, tags or GitHub releases.
`docs/RELEASE_NOTES_v1.0.1.md` was not edited (v1.0.1 is released at tag `v1.0.1` =
`e85df74`, 2027-01-01, binaries `999bfd1d…` / `cc915742…`; `main` is ahead with
post-v1.0.1 Wave 13A/14A/14B/15A changes).

**Defects found on `ed36be50` and fixed on `27519fc`.** H2k's first verification pass on
`ed36be50` (`e0f74baa…`) found two defects in the new v3 C encoder (`src/ffi/fqz_ref.c`):
D1 (high) stale/false PAF `cs:Z:` match runs were trusted, so decoding silently replaced
read bases with reference bases (read base 10 `C` vs reference `T` with PAF `cs:Z::60`
encoded rc 0 and decoded `T`); D2 (medium) `*xy` mismatches with identical bases
(`*AA`/`*aa`) selected a zero-frequency `mm_model` symbol and spun forever in
`rc_enc_norm`. `27519fc` passes `ref_path`/`fai_path` into `fqz_ref_enc_seq`, loads/hashes
the reference once, verifies every PAF match run and mismatch reference base against the
actual reference via a `pread` window, rejects identical-base mismatches, validates `cs`
reference letters and bounds, guards `fm_enc`/`rc_enc_freq`, and adds a 4th Blood test plus
the red-team platform probe `fqz9_v3_paf`. H2k re-ran the standalone repros on the fixed
build: `good` rc 0; `bad_no_cs`, `bad_same_AA`, `bad_same_aa`, `bad_false_match`,
`bad_wrong_ref_base` each rc 1, no output file,
`CodecError.Invalid { reason: fastq-nn reference alignment PAF }`.

**Builds.** `build/ontzip` **11,765,619 B** sha256 `55fbf510e275a1bf88653fcc3a290c2bf6b5155476c9e9bb4747475ec9c0ba36`;
`build/ontzip-linux` **12,128,800 B** static stripped x86-64 ELF sha256
`5b7ac6100e0726183ff3a015a7243d6f878bd148bcb3e802ab9b35ae6c7dd628`;
`build/libontzip.dylib` 10,285,676 B `981be66302c73e4cbdbc1eeb729ebdb2b7796a4d14ec4b3392e1af3fdd538493`;
`build/libontzip.a` 15,119,360 B `4d973b517b6af420f400fb0890bdc4fc78190063aa1ba686e5f125e40961c1d3`;
`include/libontzip.h` 12,370 B `b4d5764393372fee4de408b90af612252cc9985bdf67b330410d0a6b3f9ba2e6`;
`ontzip --version` prints `ontzip 1.0.1` (14 codecs). All hashes equal the Wave 15A
claims.

**Gates.** `blood check` ok; `blood lint` 0 findings plus the pre-existing
`swappable_str_params` advice at `src/cram/cram.blood:113`; `selftest` **34/34**;
legacy conformance **50/50** (16 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}`
refreshed for `55fbf510…`); Python **46/46** (22.270 s); `make lib-test` **13/13**
(40-check C smoke against dylib and static archive, 15 exported symbols, 13 ctypes tests);
`make linux` ok (12,128,800 B, `BLOOD_CPU=x86-64-v3`, static x86-64-musl ELF). `blood test`
runs **321** tests: at `--timeout 120` (240 s for the SME test) with `corpora` hardlinks
(`chrom_acc_576.pod5`, `wave2/demo.bam`) under host load 30–37, **318 passed** and 3 timed
out with no assertion failures — `ontzip.fastq_nn_tests.fastq-nn SME batch stream path
round-trip and cross-decode` at 240 s, and `ontzip.platform_v2_tests.platform v2 bam2 real
multi-block random access` / `... ref` at 120 s. All 3 passed standalone at higher timeouts:
SME **561 s** at load 31–53 (passed, 1/1), bam2 random access **63 s** and **24 s** (1/1
each) — effectively **321/321** (the SME test is a pre-existing Wave 14A T=128 stress test
sensitive to shared host load).

**Conformance matrix.** Fresh full run on `55fbf510…` (2 balanced queues,
`tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T02:11:28Z–2027-01-02T05:26:50Z,
merged 2027-01-02T05:39:17Z, host load 2.5–113 (peak from the concurrent 8T/4T conformance decoders; the device was offline 02:38–02:49 and 03:06–03:36, pausing the run)): **70 experiments / 135 entries / 25
corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks,
**72/72** extra checks, every entry `build_sha256=55fbf510…`. Compared with H2j
(`846289b7…`, 70/135/25): all 135 entries present, all decoded SHA-256 identical, and all
135 container sizes identical (Wave 15A adds opt-in FQZ9 v3 via `--ref`/`--paf` and changes
no existing codec default). `docs/conformance/results.json`, `leaderboard.md` and `README.md`
refreshed; H2k timings are load-confounded.

**GRCh38 real-data verification.** Reference: `GCA_000001405.15_GRCh38_no_alt_analysis_set.fna.gz`
872,949,833 B sha256 `fb4243eb…`; decompressed `.fna` 3,144,230,986 B sha256
`9cce8b92…`, 195 contigs, `samtools faidx` ok. minimap2 2.31-r1302 built with
`make arm_neon=1 aarch64=1 -j4`; `-x map-ont -t 4 -c --cs=short --secondary=no` under host
load 12–52: gm24631_271.fastq (246,637,171 B sha256 `417e1b94…`) → PAF 18,664,860 B
sha256 `b4512c51…` in 284.21 s real / 501.25 user / 25.99 sys, max RSS 11,118,313,472 B;
hg002_r1041_pass_61.fastq (10,782,077 B sha256 `03a16671…`) → PAF 2,310,034 B sha256
`dcd6216e…` in 86.06 s / 129.52 / 12.98, max RSS 8,740,421,632 B. On `55fbf510…`
(`--threads 4`): gm v3 **54,253,769 B** sha256 `e6b3c896…`, 7 STORE blocks, 3.5285 b/base,
-29.01% vs FQZ10 76,418,655 B; enc 71.69 s real / 234.43 user / 2.54 sys, max RSS
638,140,416 B; dec 68.71 s / 232.67 / 2.04, max RSS 652,017,664 B; decoded 246,637,171 B
sha256 `417e1b94…` = source. hg002 v3 **4,146,680 B** sha256 `6cca9ea7…`, 1 block,
6.1847 b/base; enc 13.74 s / 19.39 / 0.26, max RSS 210,862,080 B; dec 20.18 s / 26.13 /
0.40, max RSS 181,207,040 B; decoded 10,782,077 B sha256 `03a16671…` = source. `info
--deep --ref` reports `payloads_verified=true blocks_ok=7 blocks_failed=0 records=3886`
(gm) and `blocks_ok=1 records=246` (hg002); `verify --ref` rc 0 (7/7 and 1/1 blocks);
`index build --ref` rc 0 (3,886 records, 3,886 read ids); `get-record 100` byte-equal to
FASTQ record 100 (740 B), `get-range 1000000 4096` byte-equal to the source slice. Error
paths: `dec` without `--ref` → rc 1 `fastq-nn reference required`; nonexistent ref → rc 1
`fastq-nn reference open`; reference with one flipped base → `dec` rc 1 `fastq-nn reference
SHA-256 mismatch` (no output) and `verify` rc 1 `first_error: fastq-nn: invalid: fastq-nn
reference SHA-256 mismatch`; renamed first contig → `dec` rc 1 `fastq-nn reference contig
table mismatch` (no output). Old binary `846289b7…`: `dec` rc 1 `CodecError.BadVersion {
version: 3 }` (no output), `verify` rc 1 `first_error: fastq-nn: bad_version`, `info --deep`
rc 0 with `payloads_verified=false blocks_failed=1 records=0`, `enc --codec fastq-nn --ref`
/ `--paf` rc 2 `unknown option: --paf`. No-`--ref` FQZ10 gm on old and new binaries:
76,418,655 B sha256 `829aac1a54dab81513264bd25d66a70707ea9b0f9e484562aa7ebe35e12f5dd8` on
both, `cmp` byte-identical (new enc 109.73 s real / 251.02 user, max RSS 1,671,479,296 B;
old enc 69.41 s / 255.67, max RSS 1,677,312,000 B; load-confounded). The `/tmp` scratch
reference, alignments and containers were removed after the run. H2k timings are
load-confounded (host load 12–52 from sibling threads); the Wave 15A low-load numbers in
`docs/EXPERIMENTS.md` (gm enc 31.71 s / dec 31.88 s; hg002 8.49 s / 8.56 s) are the
quieter-host measurements and produce the same sizes and decoded SHA-256.

**Red-team.** Fresh suites on `55fbf510…` (`run_wave4.py` + `audit_probe.py`;
2027-01-02T01:44:58Z–2027-01-02T02:09:54Z, 1,496 s, host load 11–52; `serious_total=0`): corrupt
16/16 codecs, 28,616 cases (28,566 `clean_fail`, 50 `accepted_invalid` bam2, non-serious);
fuzz 21/21 targets, 1,856 cases (1,280 file + 576 payload); stream 22/22; cross_version
47/47 (21 legacy); platform **41/41** (40 previous + new `fqz9_v3_paf` probe: 46 checks —
good encode/decode/verify/info/index/get-record/get-range and `.fai` decode ok; bad/false/
stale PAF, `*AA`/`*aa`, wrong reference SHA/contig/length, missing ref, container and
archive mutations, flag rejections, and old-binary `dec`/`verify`/`enc` rejection all
clean-fail); audit **48 probes**, 47 ok / 1 info / 0 defects (only pre-existing
`auto_tiny_fastq` remains info). `corrupt.json`, `fuzz.json`, `cross_version.json` and
`stream.json` counts are identical to H2j; see `docs/REDTEAM_WAVE4.md` §13.17.

**Linux runtime.** x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` run
53255358105 (2027-01-02, head `66aa903`: release asset `ontzip-linux` sha256
`5b7ac610…` verified, static stripped x86-64 ELF, `selftest` 34/34, `corpus selftest` OK,
legacy conformance 50/50, 9 byte-exact round-trips: signal-scm3, fastq, fastq-nn, vcf,
bed, pod5, bam, bam2, signal-fst2).

**QUICKSTART.** 67/67 QUICKSTART commands pass (failures=0, 56.0 s;
every size and SHA-256 matched; Python 46/46 tests).

## Wave 13+14 H2j final verification on main `b2fbcf1` (2027-01-01)

Final verification pass on `origin/main` `b2fbcf1` (Wave 14B BAMZ v6 6 MiB default block size
+ SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on
Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified
`8e58609`; Blood v0.0.28). H2j changed documentation, conformance/red-team results and the
Linux-verification workflow pin only — no product code, tags or GitHub releases.
`docs/RELEASE_NOTES_v1.0.1.md` was not edited (v1.0.1 is released at tag `v1.0.1` = `e85df74`,
2027-01-01, binaries `999bfd1d…` / `cc915742…`; `main` is ahead with post-v1.0.1 changes).

**Builds.** `build/ontzip` **11,699,123 B** sha256 `846289b729788c7bd3bd551674852a62136b9c55204fed88bad6128104c350a6`;
`build/ontzip-linux` **12,054,816 B** static stripped x86-64 ELF sha256
`3b53e1e7cbbe81cee62d8e4af1e9c807d792b35d9b00bc794ae59f85c6f9ada3`;
`build/libontzip.dylib` 10,219,436 B `aa1a5024efe4b2de7091ab8194037373230879e70bb8c2f83ea10271dbe5ed3c`;
`build/libontzip.a` 15,013,376 B `375aafd7107ed39b56bf72cc9fa9e454e582e3e6d790f9630b2c9331de4ebe7c`;
`include/libontzip.h` 12,370 B `b4d5764393372fee4de408b90af612252cc9985bdf67b330410d0a6b3f9ba2e6`;
`ontzip --version` prints `ontzip 1.0.1` (14 codecs).

**Gates.** `blood check` ok; `blood lint` 0 findings plus the pre-existing
`swappable_str_params` advice at `src/cram/cram.blood:113`; `blood test --timeout 120`
**317/317**; `blood build -o build/ontzip` ok; `selftest` **34/34**; legacy conformance
**50/50** (16 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}` refreshed for
`846289b7…`); Python **46/46** (6.429 s); `make lib-test` **13/13**; `make linux` ok.

**Conformance matrix.** Fresh full run on `846289b7…` (5 balanced queues,
`tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T12:18:57Z–14:36:14Z,
merged 14:48:17Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe
failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry
`build_sha256=846289b7…`. Compared with H2i (`999bfd1d…`, 70/135/25): all 135 entries present,
all decoded SHA-256 identical, and exactly 15 container-size changes from the Wave 14A/14B
defaults — 12 `integrated-cli-bam2-*` entries (tumor 91,470,017 → 91,593,234 B; normal
41,563,780 → 41,653,647 B; demo 30,126,526 → 30,208,111 B; no-ref 99,533,344 → 100,962,058 B;
normal no-ref 45,720,809 → 46,273,359 B; demo no-ref 32,298,310 → 32,795,805 B) and 3
`integrated-cli-fastq-nn-*` entries (gm 76,417,107 → 76,418,655 B; zymo 155,009,073 →
155,010,632 B; 16S 270,169,721 → 270,171,281 B) — plus updated `expected_bytes`.
`docs/conformance/results.json`, `leaderboard.md` and `README.md` refreshed; H2j timings are
load-confounded (host load 8–391 from sibling threads).

**Red-team.** Fresh suites on `846289b7…` (`run_wave4.py` + `audit_probe.py`;
2027-01-01T12:18:57Z–12:49:54Z, 1,857 s, host load 85–200; `serious_total=0`): corrupt 16/16
codecs, 28,616 cases (28,566 `clean_fail`, 50 `accepted_invalid` bam2, non-serious); fuzz
21/21 targets, 1,856 cases (1,280 file + 576 payload); stream 22/22; cross_version 47/47
(21 legacy); platform **40/40** (38 previous + new `fqz10_sme_batch`, `bamz6_default_block`);
audit **48 probes**, 47 ok / 1 info / 0 defects (46 previous + new `bam2_default_block_size`,
`fqz10_sme_roundtrip`; `help_no_dna_cm` and `corpus_range_overflow` are now `ok`; only
pre-existing `auto_tiny_fastq` remains info). `corrupt.json` and `fuzz.json` are byte-identical
to H2i; see `docs/REDTEAM_WAVE4.md` §13.16.

**Combined 16-member ONTC archive.** Archive on the final tree: **1,584,145,154 B** sha256
`d3d94ace3c9eea359dabf966dde0be81394705db385debe96ab174220523455d`, 16 members, 3 refs,
174,436 chunks, 212 blocks (150 raw, 34 zstd, 0 LZMA, 28 DNA-CM), unique 1,772,531,122 B,
dedup_saved 64,764,439 B. Create **1,983.18 s real / 3,950.88 user / 35.22 sys, max RSS
3,239,575,552 B** (13:25:13Z→13:58:29Z, load 21.69→116.70); delta vs H2i archive
1,583,848,593 B `90715720…` = **+296,561 B (+0.0187%)** from the 6 MiB BAMZ and T=128/192
FQZ10 defaults. `corpus verify --threads 12`: **OK 16/16**, **1,251.63 s real / 2,739.04
user / 23.03 sys, max RSS 2,240,888,832 B** (13:58:29Z→14:19:21Z, load 116.70→48.82),
`verify_rc=0`. Archive checks (33/33 PASS lines plus the old-reader info/extract/reject checks): `corpus info` rc=0 on the
new build and old readers `999bfd1d…`, `e426ce81…`, `6e616b39…`; old `999bfd1d…` extracts the
6 MiB BAM2 `demo.bam` member byte-exactly (69,977,139 B `c48afe5d…` = source, 256.33 s /
1,229.02 user / 1,278,377,984 B RSS at 12T) and rejects the new FQZ10 T=192 zymo member
cleanly (rc=1 `corpus: invalid: decode failed for corpora/wave2/zymo_gut_200k.fastq.gz:
fastq-nn quality decode`). Extracts streamed to SHA-256 equal source: `demo.fasta` 34.74 s /
119.08 user / 1.11 sys / 1,468,661,760 B RSS at 12T and 111.04 s / 109.27 / 0.93 /
393,527,296 B at 1T; `chr20.fna` 8.62 s / 30.64 / 0.35 / 1,466,531,840 B at 12T and 29.35 s /
28.80 / 0.26 / 393,969,664 B at 1T; routed VCF/BED ranges 12/12 byte-exact (0.23–1.10 s) and
full extracts of all 4 routed members byte-exact (`giab_hg001_happy.vcf.gz` 10.72 s,
`hg002_sup_wf_sv.vcf.gz` 4.59 s, `hg002_sv_tier1_v0.6.vcf.gz` 5.14 s,
`chrom_acc_pba15156_pileup_A0.bed.gz` 8.44 s at 12T); full extracts of the 3 BAM members
byte-exact (`demo.bam` 180.33 s / 1,338,507,264 B RSS, `demo_normal.bam` 123.41 s /
720,175,104 B, `demo_tumor.bam` 181.59 s / 954,417,152 B at 12T, load 5–13); BAM partial
ranges 8/8 byte-exact vs source slices (demo b3 56.74 s / 1,951,547,392 B RSS; normal b0
23.27 s / 1,552,744,448 B; tumor b3 24.72 s / 1,554,350,080 B; demo boundary 55.64 s /
1,938,833,408 B; normal boundary 24.31 s / 1,552,973,824 B; tumor boundary 32.57 s /
1,558,872,064 B; demo empty 0.17 s / 58,228,736 B; demo clamp 0.17 s / 59,899,904 B; load
7–17) and 6/6 bad requests fail cleanly rc=1–2.

**Feature verification on `846289b7…`.** Wave 13A: `corpus range` overflow → rc=2
`corpus: range overflow: offset + length exceeds u64`; top-level `--help` lists
`--no-dna-cm`, `--no-lzma`, `--threads`; empty/clamp BAM ONTC ranges take 0.17 s (vs ~103 s
single-thread on H2i) and non-empty ranges parallelize reference decode; the BAM2 subset-header
ref path is covered by `tests/corpus_tests.blood` "corpus ontz bam2 multi-contig ref subset
header and range threads" (in the 317/317 suite) and the RA slice checks below. BAM2
random-access slice of `demo_tumor.bam` chr20:17350000-17360000 (raw BAM 7,238,414 B
`d2e8bb653877a4df…`, 173 records) encodes to **1,817,130 B** `6c726949d85c5f12…` with
`block_size 6,291,456`; decode, `bam2sam` (cmp against `samtools view -h` output),
`get-block` 0+1 concat (cmp raw slice), `get-record` 4/4 (ord 0/42/100/172), and `get-region`
chr20 (158 records, 6,698,010 B, `7e2980ea…`) are byte-exact. The first verify_a comparison
printed `ra_dec_match=NO` / `ra_getblock_concat_match=NO` because the harness compared raw
BAM decode/get-block output against the BGZF-compressed slice; comparing against the
decompressed slice confirmed byte-exactness (`ra_fix.log` plus `cmp slice_raw.bam concat.bam`).
FQZ10 (Wave 14A): gm default T=128 **76,418,655 B** `829aac1a54da…` (10 blocks), `ONTZIP_SME=0`
76,417,107 B `30bbdffc…`, `ONTZIP_SME_T=16` 76,417,259 B `928feab1…` byte-identical to
canonical T=16, decoded SHA-256 `417e1b94…` = source; zymo with
`models/zymo_fast2_dim2n_h192_all.bin` **155,010,632 B** `548bb553e962…` (19 blocks, T=128),
decoded `4fb5bda6…` = source; 16S with `models/16s_fast2x2_h192_all.bin` **270,171,281 B**
`dc859bd06169…` (33 blocks, T=128), decoded `d8ea3349…` = source; old T=4 containers decode
byte-exact on old and new readers, new T=128/T=192 containers decode on the new reader and
are rejected cleanly by the old reader. BAMZ v6 (Wave 14B): tumor **91,593,234 B** `dbe4c1b1…`
(62 blocks), normal **41,653,647 B** `ae0403d0…` (27), demo **30,208,111 B** `944a257a…` (21),
decoded SHA-256 equal the raw BAMs (`a1258890…`, `656f95f8…`, `cdb6ed56…`); explicit
`--block-size 32M` reproduces tumor 91,470,017 B `edb4dbbc…` and demo 30,126,526 B
`5e95373f…`; old binary `999bfd1d…` decodes the new 6 MiB demo container and RA slice
byte-exactly, the new binary decodes the old 32 MiB container byte-exactly (H2j 4T/12T decode
timings are load-confounded at load 107–266; use the low-load Wave 14B numbers above). VCF4:
GIAB **20,599,877 B** `47738bb6…`, Tier1 **9,795,367 B** `486b74d6…`, SUP **19,668,485 B**
`26cb077f…`, decoded SHA-256 = sources (`de5edef1…`, `acb72e39…`, `787c06c9…`).

**Linux runtime.** GitHub Actions run **53137245545** on head `9b0c78a` (2027-01-01):
`linux-verify-20261230` asset `ontzip-linux` replaced with 12,054,816 B sha256
`3b53e1e7…`, sha256 verified in CI, `ELF 64-bit LSB executable, x86-64, version 1 (SYSV),
statically linked, stripped`, `selftest` 34/34, `corpus selftest: OK`, legacy conformance
50/50 (16 legacy, 34 current), 9 byte-exact round-trips (signal-scm3, fastq, fastq-nn, vcf,
bed, pod5, bam, bam2, signal-fst2). The workflow pin commit is in `origin/main` `9b0c78a`.

**QUICKSTART.** 67/67 `docs/QUICKSTART.md` commands pass on `846289b7…` (failures=0, 57.6 s;
every size and SHA-256 matched; refreshed for BAMZ v6 6 MiB, FQZ10 T=128 and the H2j archive).

## Wave 15B H2k final verification on main `1fb261e` (2027-01-02)

Independent verification and landing pass on Wave 15B (`84b3046` = ONTC DNA-CM2 block codec
`BLOCK_DNA_CM2 = 4`, merged onto Wave 15A H2k `161ed44` as `1fb261e`; on `7395555` =
Wave 13+14 H2j-verified Wave 14B BAMZ v6 6 MiB default + SME batch worker policy on Wave 14A
`3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C
`b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; Blood v0.0.28). H2k changed
documentation, conformance/red-team results, the red-team probes and the Linux-verification
workflow pin only — no product code, tags or GitHub releases. `docs/RELEASE_NOTES_v1.0.1.md`
was not edited (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…` /
`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A/15B changes).

**Author measurements (kept from Wave 15B `84b3046`; pre-rebase build `ae025b14…`, codec code
unchanged on `ff280bc8…`).** 28 DNA blocks (raw 235,054,547 B, ACGT 234,089,323): codec 3
50,827,639 B → codec 4 **50,462,587 B** = **−365,052 B (−0.7182%)**, 1.737034 → 1.724558
bits/ACGT; all 28 blocks smaller (0.4767%–1.4114%; per-block 8,836–17,573 B); byte-identical
to B4 `bin/cm_dna` on all 28 blocks and both KATs (1041 B `1f0d8a26…`, 344 B `a240947e…`).
2-member FASTA archive (`chr20.fna` + `demo.fasta`, default 8 MiB blocks): 50,856,226 B
(`60dd1aa4…`, codec 3) → **50,491,347 B** (`6f894ffc…`, codec 4) = −364,879 B (−0.7175%),
metadata 54,411 B identical; extracts SHA-256 = source. Block-layout trade-off: single-block
persistence on chr20 saves 145,401 B (−1.0823%) but costs 5.55× create wall (140.56 vs 25.34 s),
7.8× range latency (46.99 vs 5.99 s) and block decode parallelism; demo.fasta single block
saves 1,109,339 B (−2.1929%) vs 28 blocks but costs 413.60 vs 102.01 s create; default stays
8 MiB per-block codec 4.

**Builds.** `build/ontzip` **11,782,275 B** sha256 `ff280bc80a7b5d3647b9e5174e55ab88f2c9c853855f7f5bfa9adf92f8a571f3`;
`build/ontzip-linux` **12,141,856 B** static stripped x86-64 ELF sha256
`ea16cc2beeb3727cb610a5c8d1552a4fb8852d33c0eea9cb7bb7eeba5b5f5a59`;
`build/libontzip.dylib` 10,285,676 B `35453c8a79f3d2eb62ce051dbdcb90aefa6d6d4a6cf3404cef79156bfaeffa2e`;
`build/libontzip.a` 15,133,896 B `4d89b63d9588ea59e9a3cd81506e883b49d786a9bcfb7eaf2be18a0f06dc990b`;
`include/libontzip.h` 12,370 B `b4d5764393372fee4de408b90af612252cc9985bdf67b330410d0a6b3f9ba2e6`
unchanged; `ontzip --version` prints `ontzip 1.0.1` (14 codecs). All hashes equal the Wave 15B
claims; the merged landing tree rebuilds to the same `ff280bc8…`.

**Gates.** `blood check` ok; `blood lint` 0 findings plus the pre-existing
`swappable_str_params` advice at `src/cram/cram.blood:113`; `blood test --timeout 120`
**322/322 passed, 0 failed, 0 skipped, 0 timeouts** in 86 s (host load 2.5–4.9; 322 tests =
317 base + 4 Wave 15A + 1 Wave 15B, including the SME batch stream test within 240 s);
`selftest` **34/34**; legacy conformance **50/50** (16 legacy, 34 current;
`docs/conformance/legacy_fixtures.{json,md}` refreshed for `ff280bc8…`); Python **46/46**
(3.114 s; 25 skipped without pod5 corpus); `make lib-test` **13/13** (40-check C smoke against
dylib and static archive, 15 exported symbols, 13 ctypes tests); `make linux` ok (12,141,856 B,
`BLOOD_CPU=x86-64-v3`, static x86-64-musl ELF).

**Conformance matrix.** Fresh full run on `ff280bc8…` (2 balanced queues,
`tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T06:01:24Z–2027-01-02T09:01:05Z, merged
2027-01-02T09:13:32Z, host load 2.7–59 (2.67 at start, 2.81 at end; brief 59 spike at 08:16 from concurrent host activity, typical 3–20)): **70 experiments / 135 entries / 25 corpora**,
0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra
checks, every entry `build_sha256=ff280bc8…`. Compared with Wave 15A H2k (`55fbf510…`,
70/135/25): all 135 entries present, all decoded SHA-256 identical, and all 135 container sizes
identical (Wave 15B changes only ONTC block-codec selection for DNA blocks ≥1 MiB; conformance
fixtures use no large ONTC DNA blocks). `docs/conformance/results.json`, `leaderboard.md` and
`README.md` refreshed; H2k timings are load-confounded.

**16-member archive re-created on the combined build.** `corpus create
experiments/ontc-v3/manifest.tsv` (`--threads 12`, host load 4.4–10): **1,583,780,097 B**
sha256 `f06553d51c8909e81eb6616a64ce6fda468a4059391ecf5c9a19a2cdeb565d1b` (create 910.34 s
real / 3,472.54 user / 11.56 sys, max RSS 4,182,261,760 B; `corpus verify --threads 12` rc 0,
`verify: OK (16 members)`, 768.80 s / 2,557.40 user / 5.87 sys, max RSS 3,253,960,704 B;
16/16 member SHA-256 = source). Delta vs baseline H2j archive 1,584,145,154 B sha256
`d3d94ace3c9eea359dabf966dde0be81394705db385debe96ab174220523455d` = **−365,057 B (−0.0230%)**:
blocks_comp 1,583,611,558 → 1,583,246,506 B (−365,052 B: 28 DNA blocks codec 3 → codec 4,
50,827,639 → 50,462,587 B, per-block −17,573..−8,836 B, all 28 smaller) + metadata comp
533,500 → 533,495 B (−5 B; metadata raw 1,958,481 B unchanged); 212 blocks (150 raw, 34 zstd,
0 LZMA, 28 DNA-CM2), 16 members, 3 refs, 174,436 chunks. Block-table comparison: all 212
block raw_len/CRC identical to baseline, 184 non-DNA block payloads byte-identical, metadata
prefix before the block table identical (members, refs, chunk table unchanged); only the 28
DNA block payloads/offsets/lengths and the block-table codec byte changed. Extraction checks
on the new archive: `chr20.fna` 12T 21.49 s / 40.47 user / 1.85 GB RSS, 1T 39.83 s / 39.52 /
0.93 GB; `demo.fasta` 12T 78.71 s / 152.10 / 1.85 GB, 1T 152.37 s / 151.88 / 0.93 GB (all
SHA-256 = source); routed range tests 12/12 VCF/BED + 8/8 BAM cases PASS (all source-slice
byte-exact, 6 bad requests clean rc 1/2), full extracts of 7 routed members SHA-256 = source
(`giab_hg001_happy.vcf.gz` 13.14 s, `hg002_sup_wf_sv.vcf.gz` 5.75 s,
`hg002_sv_tier1_v0.6.vcf.gz` 6.63 s, `chrom_acc_pba15156_pileup_A0.bed.gz` 10.54 s,
`demo.bam` 254.81 s, `demo_normal.bam` 173.31 s, `demo_tumor.bam` 206.08 s; load-confounded).
Compatibility: old 15A binary `55fbf510…` rejects the codec-4 archive cleanly (`corpus
info`/`verify`/`extract` rc 1 `corpus: invalid: bad block table entry`, no output); the new
binary decodes the baseline H2j codec-3 archive byte-exactly (`chr20.fna` 12T 9.52 s,
`demo.fasta` 12T 35.75 s, SHA-256 = source) and the 2-member codec-4 archive extracts to
source SHA-256. H2k decode timings are load-confounded; codec-4 decode is slower than codec 3
on the same host (`chr20.fna` 12T 21.49 s vs 9.52 s, 1T 39.83 s vs 36.60 s author).

**Red-team.** Fresh suites on `ff280bc8…` (`run_wave4.py` + `audit_probe.py`;
2027-01-02T06:50:32Z–2027-01-02T07:02:56Z, 744 s, host load 4.8–8.3; `serious_total=0`): corrupt
16/16 codecs, 28,616 cases; fuzz 21/21 targets, 1,856 cases; stream 22/22; cross_version
47/47 (21 legacy); platform **41/41** probe results (40 Wave 15A probes + new `ontc_dna_cm2`
probe: mixed codec-4/codec-3 archive, pure codec-4, small codec-3, `--no-dna-cm`, 7 valid
ranges, 43 crafted payload/metadata/truncation mutations → 38 clean_fail / 5 accepted_valid /
0 mixed / 0 silent corruption, old-15A-binary rejection (`info`/`extract` rc 1 `bad block
table entry`), old codec-3 archive decode/creation); audit 48 probes 47 ok / 1 info / 0
defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md`
§13.18). Probe updates for 15B: `probe_ontc_cram_recipe` OOB block codec mutation uses 5
(4 is now valid); `probe_wave15_fqz9_v3_paf` uses `ONTZIP_OLD_BIN_PRE15A` (H2j `846289b7…`)
for old-binary rejection and fixes tuple unpacking of `common.classify`;
`probe_wave15_ontc_dna_cm2` added (`ONTZIP_OLD_BIN_PRE15B`/`ONTZIP_OLD_BIN` = 15A
`55fbf510…`).

**x86-64 Linux runtime.** GitHub Actions run 53266818886 (head `9cb42cd`, asset
`ontzip-linux` 12,141,856 B sha256 `ea16cc2b…` OK, static stripped x86-64 ELF, selftest
34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips).

**QUICKSTART.** 67/67 commands pass (failures=0, 53.5 s; every size
and SHA-256 matched; Python 46/46 tests; build hash lines and the 16-member archive row
updated for `ff280bc8…` / `f06553d5…`).

## Wave 15D H2k final verification on main `c4fa0a4` (2027-01-02)

Independent verification and landing pass on Wave 15D (`e7b0d4c` = FQZ10 no-ref header
robustness + structured FASTQ headers + structured BLOW5 metadata, merged onto Wave 15B H2k
`9b1933f` / `1fb261e` as `c4fa0a4`; on ONTC DNA-CM2 `84b3046` on Wave 15A FQZ9 v3
reference-relative `fastq-nn` `27519fc` on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ
v6 6 MiB default + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality
MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on
H2i-verified `8e58609`; Blood v0.0.28). H2k changed documentation, conformance/red-team
results, the red-team probes and the Linux-verification workflow pin only — no product code,
tags or GitHub releases. `docs/RELEASE_NOTES_v1.0.1.md` was not edited (v1.0.1 is released at
tag `e85df74`, 2027-01-01, binaries `999bfd1d…` / `cc915742…`; `main` is ahead with
post-v1.0.1 Wave 13A/14A/14B/15A/15B/15D changes).

**Author measurements (kept from Wave 15D `e7b0d4c`; final build `36f29713…`).** FQZ10/FQZ9
header-section flags gain bit 2 (structured typed-column) and bit 3 (raw-zstd UUID-header
fallback); legacy tokenized bit 1 is decode-only; the encoder keeps the smaller of
structured/tokenized (ties keep tokenized, legacy fixtures byte-identical), falls back to
raw-zstd for UUID-headered heterogeneous headers, and rejects non-UUID headers (`fastq-nn
header`). FQZ10 no-ref now encodes heterogeneous UUID-headered hg002 (10,782,077 → **4,930,925
B**, flags 9, decoded `03a16671…` = source; previously `fastq-nn header`); FQZ10 no-ref
container sizes: gm 76,418,655 → **76,398,740 B** (−19,915 B, container `3388a7a9…`, flags 5),
zymo 155,010,632 → **153,543,279 B** (−1,467,353 B, container `5b1a8619…`), 16S 270,171,281 →
**269,986,436 B** (−184,845 B, container `d4bf00d4…`), v2 gm 77,933,887 → **77,919,792 B**
(−14,095 B, container `92f50c0c…`); decoded SHA-256 = sources (`417e1b94…`, `4fb5bda6…`,
`d8ea3349…`). FQZ9 v3 mode 0 uses the same header section; mode 1 legacy zstd fallback
retained. Structured BLOW5 metadata (B5Z2/B5Z3 inner version 4, typed-column format 1 for
mode-0 slow5 binary records; emitted only when strictly smaller than `zstd_best2(12,19)` of
`meta_raw`, else version 2/3 byte-identically; readers accept 2/3/4 and rebuild `meta_raw`
byte-exactly): UHR B5Z2 655,761,223 → **655,480,870 B** (−280,353 B; container `cd018f27…`,
79 blocks, meta_raw 2,372,611 / meta_comp 587,080 vs 867,433 zstd), UHR B5Z3 644,903,446 →
**644,623,093 B** (−280,353 B; container `0100f14a…`, 77 blocks); decoded `bce9ba28…` =
source. Canonical non-SME (`ONTZIP_SME=0`) gm/zymo/16S values (76,397,192 / 153,541,720 /
269,984,876 B) are derived from the same header delta; v2 gm 77,919,792 B is unchanged.

**Builds.** `build/ontzip` **11,931,395 B** sha256
`36f2971395984dd69923bf89773ddffb3e762b020ce139ae5e174db5d0138237`; `build/ontzip-linux`
**12,276,832 B** static stripped x86-64 ELF sha256
`0fdccaf2ab829de85d5ffd9db3f94d6e555a625c7796a6b2666c15ede82e3271`; `build/libontzip.dylib`
10,467,404 B `1f9c13fb2f3915c199e161e08ea0e2a63abae10b0f57afce7877d0fedbc28f46`;
`build/libontzip.a` 15,462,400 B `8c3152e99aa60cf88e1e87064b8903bd67b89e318050288580f6fe780dd8e1b4`;
`include/libontzip.h` 12,370 B `b4d5764393372fee4de408b90af612252cc9985bdf67b330410d0a6b3f9ba2e6`
unchanged; `ontzip --version` prints `ontzip 1.0.1` (14 codecs). All hashes equal the Wave 15D
claims; the merged landing tree (`c4fa0a4` = `e7b0d4c` + `9b1933f`) rebuilds to the same
`36f29713…` / `0fdccaf2…`.

**Gates.** `blood check` ok; `blood lint` 0 findings plus the pre-existing
`swappable_str_params` advice at `src/cram/cram.blood:113`; `blood test --timeout 120`
**328/328 passed, 0 failed, 0 skipped, 0 timeouts** in 92 s (host load 2.7–5.8; 328 tests =
322 Wave 15B + 6 Wave 15D: `slow5_meta_tests` 2, `fastq_cons_tests` +3, `fastq_ref_nn_tests`
+1; the SME batch stream test passed within the 120 s timeout); `selftest` **34/34**; legacy
conformance **50/50** (16 legacy, 34 current; all container bytes unchanged, fixtures
refreshed for `36f29713…`); Python **46/46** (3.090 s; 25 skipped without pod5 corpus);
`make lib-test` **13/13** (40-check C smoke, 15 exported symbols, 13 ctypes tests); `make
linux` ok (12,276,832 B, `BLOOD_CPU=x86-64-v3`, static x86-64-musl ELF).

**Conformance matrix.** Fresh full run on `36f29713…` (2 balanced queues,
`tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T09:54:01Z–2027-01-02T12:21:06Z, merged
2027-01-02T12:34:47Z, host load 1.9–8.0 at window boundaries, spikes to 17–51 during concurrent archive/range checks, load-confounded): **70 experiments / 135 entries / 25 corpora**,
0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra
checks, every entry `build_sha256=36f29713…`. Compared with Wave 15B H2k (`ff280bc8…`,
70/135/25): all 135 entries present, all decoded SHA-256 identical, and only 12 container sizes reduced — the four FQZ10 no-ref entries (gm 76,418,655 → 76,398,740 B, zymo 155,010,632 → 153,543,279 B, 16S 270,171,281 → 269,986,436 B, v2 gm 77,933,887 → 77,919,792 B), the two UHR BLOW5 entries (B5Z3 644,903,446 → 644,623,093 B, B5Z2 655,761,223 → 655,480,870 B), and the six fastq-cons 1t/4t entries from the same shared structured header section (gm 81,856,090 → 81,837,569 B, 16s 304,824,907 → 304,722,400 B, zymo 168,120,059 → 166,825,140 B); all other 123 containers byte-identical, all 135 decoded SHA-256 values identical to Wave 15B H2k.
One queue slot (`sig-edge`) was skipped because the gitignored bench binary was absent in the
fresh worktree; it was built from `experiments/sig-edge` (`blood build -o bench/sigedge`,
235,524 B sha256 `6ac4ce9c362946a3d46f474b9b1963bf302568b527947dc78c761c95621df024`, identical
to the Wave 15B build) and run separately at 2027-01-02T12:32:47Z (56,221,896 B, 9/9 edges,
decoded `b647f6ca…`, identical to Wave 15B) and merged. H2k conformance also exposed that the
shared structured header section shrinks `fastq-cons` (FQZ5) containers: gm 81,856,090 →
81,837,569 B (−18,521 B), 16s 304,824,907 → 304,722,400 B (−102,507 B), zymo 168,120,059 →
166,825,140 B (−1,294,919 B) at 1t and 4t, decoded SHA-256 unchanged (author docs listed only
the FQZ10/BLOW5 changes). Synthetic POD5 edge-case inputs generated by `pod5.Writer` differ
bytewise between runs, so a few pod5/signal-sf edge `comp_bytes` values vary by bytes while
every edge status passes; main-corpus `comp_bytes` and decoded SHA-256 are unchanged except
the 12 expected entries. `docs/conformance/results.json`, `leaderboard.md` and `README.md`
refreshed; H2k timings are load-confounded.

**16-member archive re-created on the combined build.** Command: `./build/ontzip corpus create experiments/ontc-v3/manifest.tsv <out>.ontc --threads 12` then `./build/ontzip corpus verify <out>.ontc --threads 12` on `36f29713…` (landing tree `c4fa0a4`). Create 2027-01-02T10:05:57Z–10:20:43Z (882.52 s real, 3,503.81 s user, 8.30 s sys, max RSS 4,193,107,968 B, host load 2.25–7.54) and verify 10:20:43Z–10:35:37Z (894.06 s real, 2,814.68 s user, 6.97 s sys, max RSS 2,811,969,536 B, host load 7.54–4.94): **16/16 verify OK**, **1,583,113,580 B** sha256 `dd90b38b1cfef6217117cce8a44263426776c2a1c323907141c86157f0fe8995`, 16 members, 3 refs, 174,254 chunks (182,562 chunk refs), 211 blocks (150 raw, 33 zstd, 0 LZMA, 28 DNA-CM2), blocks raw 1,770,783,416 / comp 1,582,580,371, meta raw 1,957,547 / comp 533,113, unique bytes 1,770,783,416, dedup saved 64,764,439 B. Member content deltas vs Wave 15B H2k (`ff280bc8…`, 1,583,780,097 B `f06553d5…`): zymo_gut_200k.fastq.gz 155,011,420 → **153,544,067 B** (−1,467,353 B; chunks 14,735 → 14,592; decoded `4dd14919…` = source), uhr_rna004_20k.blow5 644,903,446 → **644,623,093 B** (−280,353 B; chunks 60,343 → 60,304; decoded `bce9ba28…` = source); all other 14 members byte-identical in content size, including plasmid_basecalls.fastq (recipe 0, codec `fastq-cons`, content 3,658,610 B, 318 chunks; routing unchanged). Total member content −1,747,706 B. ONTC block repacking after the chunk-boundary shifts (174,436 → 174,254 chunks, 212 → 211 blocks; zstd blocks 34 → 33; raw-block raw total 1,252,024,969 → 1,259,768,548 B (+7,743,579), zstd raw total 285,451,606 → 275,960,321 B (−9,491,285), zstd comp total 280,758,950 → 272,349,236 B (−8,409,714), DNA-CM2 unchanged 235,054,547 raw / 50,462,587 comp; 54/212 block payloads identical by SHA = 28 DNA-CM2 + 26 unchanged pre-zymo blocks) offsets the member delta by +1,081,571 B, so the realized archive delta is **−666,517 B (−0.0421%)** vs Wave 15B H2k (blocks −666,135 B, meta_comp −382 B; meta_raw −934 B), not the full member-content delta. vs baseline H2j (`846289b7…`, 1,584,145,154 B `d3d94ace…`): **−1,031,574 B (−0.0651%)** (member content −1,747,706 B, DNA-CM2 codec 3 → 4 blocks −365,052 B, meta_comp −387 B, block repacking +1,081,571 B). Old binaries: 15A `55fbf510…` and H2j `846289b7…` reject the archive cleanly (`corpus: invalid: bad block table entry`, rc 1, no output); 15B `ff280bc8…` `corpus info` rc 0 but `verify` rc 1 (`FAIL … fastq header` for zymo, `FAIL … Unknown frame descriptor` for UHR), extract of those two members rc 1 with 0-byte output, while extracting unchanged chr20.fna and plasmid_basecalls.fastq byte-exactly (SHA = source). Backward compatibility: new binary decodes old 15B archive members zymo (`4dd14919…`), UHR (`bce9ba28…`), plasmid_basecalls (`bc957505…`), chr20 (`0ff3eab7…`), demo.fasta (`50c15bd3…`) and baseline H2j chr20/demo.fasta byte-exactly; new archive extracts demo.fasta (12T 79.75 s, 1T 147.87 s), chr20 (12T 21.61 s, 1T 38.67 s), zymo (12T 121.51 s), UHR (12T 85.29 s), plasmid_basecalls (0.24 s) with SHA = source; routed VCF/BED range reads 12/12, BAM partial ranges 8/8, malformed requests 6/6 rejected cleanly (rc 1/2, no trap) and 7/7 full member extracts SHA = source (ranges run 11:09:30–11:35:19Z under concurrent conformance load, peaks 23–62, so timings are load-confounded; see `docs/EXPERIMENTS.md` and `docs/RESULTS.md`).

**Red-team.** Fresh suites on `36f29713…` (`run_wave4.py` + `audit_probe.py`;
2027-01-02T09:38:33Z–2027-01-02T09:47:46Z, 553 s, host load 1.6–2.9; `serious_total=0`): corrupt
16/16 codecs, 28,616 cases; fuzz 21/21 targets, 1,856 cases; stream 22/22; cross_version
47/47 (21 legacy); platform **43/43** probe results (41 Wave 15B probes + new
`fqz10_structured` probe: structured flags 5, raw-zstd flags 9, v3 mode 0 flags 5, 34 crafted
mutations → 34 clean_fail, non-UUID rejection, old-15B rejection and old tokenized/v3
decode; new `blow5_meta_v4` probe: B5Z2 v4 fmt 1 and B5Z3 v4 fmt 1, 4/4 v2 fallbacks
byte-identical to old 15B, 27 crafted mutations → 27 clean_fail, container corrupt/truncated
cases clean_fail, old-15B rejection and old v2 decode); audit 48 probes 47 ok / 1 info / 0
defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md`
§13.19). Probe additions: `probe_wave15_fqz10_structured` and `probe_wave15_blow5_meta_v4`
in `experiments/redteam-wave4/tools/platform_test.py` (on top of the 15B probe fixes; old
binary via `ONTZIP_OLD_BIN` = 15B `ff280bc8…`).

**x86-64 Linux runtime.** GitHub Actions run 53282123462 (head `de7f521d`, asset
`ontzip-linux` 12,276,832 B sha256 `0fdccaf2…` OK, static stripped x86-64 ELF, selftest
34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips).

**QUICKSTART.** 67/67 commands pass (failures=0, 63.3 s; every size
and SHA-256 matched; Python 46/46 tests; build hash lines, FQZ10 sizes and the 16-member
archive row updated for `36f29713…` / `dd90b38b…`; the demo ONTC archive is unchanged at
1,874,174 B `363a129e…`).
