# ONTZ format compatibility policy and payload audit

Current build (Wave 15D H2k final verification on `main` `c4fa0a4` = structured FASTQ header codec (FQZ10/FQZ9 header flags bit 2 typed-column, bit 3 raw-zstd UUID-header fallback) + structured BLOW5 metadata (B5Z2/B5Z3 inner version 4) (`e7b0d4c` merged onto Wave 15B H2k `9b1933f`) on Wave 15B ONTC DNA-CM2 block codec `BLOCK_DNA_CM2 = 4` (`84b3046` merged onto Wave 15A H2k `161ed44`) on Wave 15A FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28): `build/ontzip` **11,931,395 B** sha256 `36f2971395984dd69923bf89773ddffb3e762b020ce139ae5e174db5d0138237`, `build/ontzip-linux` **12,276,832 B** static x86-64 ELF sha256 `0fdccaf2ab829de85d5ffd9db3f94d6e555a625c7796a6b2666c15ede82e3271`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **328/328** (0 failures, 0 skipped, 0 timeouts, 92 s, host load 2.7–5.8; 328 tests = 322 Wave 15B + 6 Wave 15D), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `36f29713…`), Python **46/46** (3.090 s; 25 skipped without pod5 corpus), `make lib-test` 13/13 (`build/libontzip.dylib` 10,467,404 B `1f9c13fb…`, `build/libontzip.a` 15,462,400 B `8c3152e9…`), `make linux` ok. Adds FQZ9/FQZ10 header-section flags bit 2 structured typed-column (legacy tokenized bit 1 decode-only) and bit 3 raw-zstd UUID-header fallback: FQZ10 no-ref now encodes heterogeneous UUID-headered FASTQ (hg002 10,782,077 → 4,930,925 B), sizes gm 76,418,655 → **76,398,740 B** (−19,915 B), zymo 155,010,632 → **153,543,279 B** (−1,467,353 B), 16S 270,171,281 → **269,986,436 B** (−184,845 B), v2 gm 77,933,887 → **77,919,792 B** (−14,095 B); FQZ9 v3 mode 0 uses the same header section. Adds structured BLOW5 metadata (B5Z2/B5Z3 inner version 4, typed-column format 1, emitted only when strictly smaller than `zstd_best2(12,19)` of `meta_raw`, else version 2/3 byte-identically): UHR B5Z2 655,761,223 → **655,480,870 B** (−280,353 B), UHR B5Z3 644,903,446 → **644,623,093 B** (−280,353 B). 16-member archive re-created on the combined build: **1,583,113,580 B** sha256 `dd90b38b1cfef6217117cce8a44263426776c2a1c323907141c86157f0fe8995` (174,254 chunks, 211 blocks: 150 raw, 33 zstd, 0 LZMA, 28 DNA-CM2; −666,517 B (−0.0421%) vs Wave 15B H2k 1,583,780,097 B `f06553d5…`, −1,031,574 B (−0.0651%) vs baseline 1,584,145,154 B `d3d94ace…`); verify OK 16/16; plasmid_basecalls routing unchanged (`fastq-cons`); old binaries reject new payload formats cleanly (`fastq header` / `Unknown frame descriptor`), new binary decodes old 15B and baseline H2j archives byte-exactly. Full conformance matrix fresh on `36f29713…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T09:54:01Z–2027-01-02T12:21:06Z, merged 2027-01-02T12:34:47Z, host load 1.9–8.0 at window boundaries, spikes to 17–51 during concurrent archive/range checks, load-confounded): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=36f29713…`; all 135 Wave 15B entries present with identical decoded SHA-256, and only 12 container sizes reduced — the four FQZ10 no-ref entries (gm 76,418,655 → 76,398,740 B, zymo 155,010,632 → 153,543,279 B, 16S 270,171,281 → 269,986,436 B, v2 gm 77,933,887 → 77,919,792 B), the two UHR BLOW5 entries (B5Z3 644,903,446 → 644,623,093 B, B5Z2 655,761,223 → 655,480,870 B), and the six fastq-cons 1t/4t entries from the same shared structured header section (gm 81,856,090 → 81,837,569 B, 16s 304,824,907 → 304,722,400 B, zymo 168,120,059 → 166,825,140 B); all other 123 containers byte-identical, all 135 decoded SHA-256 values identical to Wave 15B H2k; see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `36f29713…` (2027-01-02T09:38:33Z–2027-01-02T09:47:46Z, 553 s, host load 1.6–2.9; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **43/43** probe results (41 Wave 15B probes + new `fqz10_structured` and `blow5_meta_v4` probes: 34 + 27 crafted mutations → 61 clean_fail / 0 accepted / 0 crash, flag bits 2/3 and v3 structured, B5Z2/B5Z3 v4 metadata, v2 fallback byte-identical 4/4, old-15B-binary rejection, old tokenized/v2/v3 archive decode), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.19). x86-64 Linux runtime verified on GitHub Actions run 53282123462 (head `de7f521d`, asset sha256 `0fdccaf2…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 63.3 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A/15B/15D changes).

Earlier build (Wave 15B H2k final verification on `main` `1fb261e` = ONTC DNA-CM2 block codec `BLOCK_DNA_CM2 = 4` (`84b3046` merged onto Wave 15A H2k `161ed44`) on Wave 15A FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28): `build/ontzip` **11,782,275 B** sha256 `ff280bc80a7b5d3647b9e5174e55ab88f2c9c853855f7f5bfa9adf92f8a571f3`, `build/ontzip-linux` **12,141,856 B** static x86-64 ELF sha256 `ea16cc2beeb3727cb610a5c8d1552a4fb8852d33c0eea9cb7bb7eeba5b5f5a59`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **322/322** (0 failures, 0 timeouts, 86 s, host load 2.5–4.9; 322 tests = 317 base + 4 Wave 15A + 1 Wave 15B), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `ff280bc8…`), Python **46/46** (3.114 s; 25 skipped without pod5 corpus), `make lib-test` 13/13 (`build/libontzip.dylib` 10,285,676 B `35453c8a…`, `build/libontzip.a` 15,133,896 B `4d89b63d…`), `make linux` ok. Adds append-only ONTC v2 block codec `BLOCK_DNA_CM2 = 4` (`src/ffi/dnacm.c`) for DNA/FASTA candidate blocks ≥1 MiB (`DNA_CM2_MIN_BLOCK = 1_048_576`), a port of the B4 `cm_dna` context-mixing model (mask-aware skipnon, 3 logistic mixers, 2 APM/SSE stages, `hbits24`, 16/24-mer verified match model) with `DNA2_MAX_INFLIGHT = 2` (pthread gate; ~1.75 GB for two 873 MB model instances); codec 3 retained for <1 MiB candidates and old archives; old readers reject codec 4 cleanly (`corpus: invalid: bad block table entry`). 28 DNA blocks 50,827,639 → **50,462,587 B** (−365,052 B, −0.7182%), 1.737034 → 1.724558 bits/ACGT, all 28 smaller; 2-member FASTA archive 50,856,226 → **50,491,347 B** (−364,879 B, −0.7175%). 16-member archive re-created on the combined build: **1,583,780,097 B** sha256 `f06553d51c8909e81eb6616a64ce6fda468a4059391ecf5c9a19a2cdeb565d1b` (16 members, 3 refs, 174,436 chunks, 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM2; `blocks_comp` 1,583,246,506 B, metadata raw 1,958,481 / comp 533,495 B; −365,057 B vs baseline 1,584,145,154 B `d3d94ace…` = −365,052 B DNA blocks + −5 B metadata comp; 184 non-DNA block payloads byte-identical, metadata prefix before block table identical; create 910.34 s real / 3,472.54 user / 11.56 sys, max RSS 4,182,261,760 B; verify OK 16/16 768.80 s / 2,557.40 user / 5.87 sys, max RSS 3,253,960,704 B; old 15A binary `55fbf510…` rejects it cleanly; new binary decodes the baseline H2j codec-3 archive byte-exactly). Block-layout trade-off measured (single-block persistence rejected: 5.55×/4.05× create wall, 7.8× range latency, ~1 GB/stream RSS); default stays 8 MiB per-block codec 4. Full conformance matrix fresh on `ff280bc8…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T06:01:24Z–2027-01-02T09:01:05Z, merged 2027-01-02T09:13:32Z, host load 2.7–59 (2.67 at start, 2.81 at end; brief 59 spike at 08:16 from concurrent host activity, typical 3–20)): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=ff280bc8…`; all 135 Wave 15A/H2j entries present with identical decoded SHA-256 and identical container sizes (Wave 15B changes only ONTC block-codec selection for DNA blocks ≥1 MiB; conformance fixtures use no large ONTC DNA blocks); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `ff280bc8…` (2027-01-02T06:50:32Z–2027-01-02T07:02:56Z, 744 s, host load 4.8–8.3; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **41/41** probe results (40 Wave 15A probes + new `ontc_dna_cm2` probe: mixed codec-4/codec-3 archive, pure codec-4, small codec-3, `--no-dna-cm`, 7 valid ranges, 43 crafted payload/metadata/truncation mutations → 38 clean_fail / 5 accepted_valid / 0 mixed / 0 silent corruption, old-15A-binary rejection, old codec-3 archive decode/creation), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.18). x86-64 Linux runtime verified on GitHub Actions run 53266818886 (head `9cb42cd`, asset sha256 `ea16cc2b…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 53.5 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A/15B changes).

Earlier build (Wave 15A H2k final verification on `main` `27519fc` = FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28): `build/ontzip` **11,765,619 B** sha256 `55fbf510e275a1bf88653fcc3a290c2bf6b5155476c9e9bb4747475ec9c0ba36`, `build/ontzip-linux` **12,128,800 B** static x86-64 ELF sha256 `5b7ac6100e0726183ff3a015a7243d6f878bd148bcb3e802ab9b35ae6c7dd628`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test` **321/321** effectively (318 passed + 3 timeouts at `--timeout 120`, 240 s for the SME test, host load 30–37; the 3 timeouts — SME at 240 s and two `platform v2 bam2 real multi-block random access` tests at 120 s — all pass standalone at higher timeouts: SME 561 s at load 31–53, bam2 63 s and 24 s; 0 assertion failures), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `55fbf510…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,285,676 B `981be663…`, `build/libontzip.a` 15,119,360 B `4d973b51…`), `make linux` ok. Full conformance matrix fresh on `55fbf510…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T02:11:28Z–2027-01-02T05:26:50Z, merged 2027-01-02T05:39:17Z, host load 2.5–113 (peak from the concurrent 8T/4T conformance decoders; the device was offline 02:38–02:49 and 03:06–03:36, pausing the run)): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=55fbf510…`; all 135 H2j entries present with identical decoded SHA-256 and identical container sizes (no default changes; FQZ9 v3 is opt-in via `--ref`/`--paf`); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `55fbf510…` (2027-01-02T01:44:58Z–2027-01-02T02:09:54Z, 1,496 s, host load 11–52; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **41/41** (40 previous + new `fqz9_v3_paf` probe with 46 checks: good round-trip/verify/info/index/get-record/get-range, bad/false/stale PAF and `*AA`/`*aa`, wrong/missing reference SHA/contig/length, container and archive mutations, flag rejections, old-binary rejection), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.17). GRCh38 no-alt real-data verification (`GCA_000001405.15_GRCh38_no_alt_analysis_set.fna.gz` 872,949,833 B sha256 `fb4243eb…` → `.fna` 3,144,230,986 B sha256 `9cce8b92…`, 195 contigs; minimap2 2.31-r1302 `-x map-ont -t 4 -c --cs=short --secondary=no`; host load 12–52): gm24631 v3 **54,253,769 B** (7 blocks, 3.5285 b/base, -29.01% vs FQZ10 76,418,655 B; enc 71.69 s / dec 68.71 s, RSS 638,140,416 / 652,017,664 B) and hg002 v3 **4,146,680 B** (1 block, 6.1847 b/base; enc 13.74 s / dec 20.18 s, RSS 210,862,080 / 181,207,040 B), decoded SHA-256 = sources (`417e1b94…` / `03a16671…`), `verify` rc 0, `info --deep --ref` `payloads_verified=true`, `index build` 3,886 records, `get-record 100` / `get-range 1000000 4096` byte-exact; missing/wrong reference rejected cleanly (`reference required`/`reference open`/`SHA-256 mismatch`/`contig table mismatch`, rc 1, no output), old binary `846289b7…` rejects v3 (`BadVersion { version: 3 }`, no output; `verify` `bad_version`; `info --deep` `payloads_verified=false`), no-ref FQZ10 gm **76,418,655 B** `829aac1a…` byte-identical on old and new binaries. x86-64 Linux runtime verified on GitHub Actions run 53255358105 (head `66aa903`, asset sha256 `5b7ac610…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 56.0 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A changes).

Earlier build (Wave 13+14 H2j final verification on `main` `b2fbcf1` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-01, Blood v0.0.28): `build/ontzip` **11,699,123 B** sha256 `846289b729788c7bd3bd551674852a62136b9c55204fed88bad6128104c350a6`, `build/ontzip-linux` **12,054,816 B** static x86-64 ELF sha256 `3b53e1e7cbbe81cee62d8e4af1e9c807d792b35d9b00bc794ae59f85c6f9ada3`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **317/317**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `846289b7…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`), `make linux` ok. Full conformance matrix fresh on `846289b7…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T12:18:57Z–14:36:14Z, merged 14:48:17Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=846289b7…`; all 135 H2i entries present with identical decoded SHA-256 and exactly the 15 expected container-size changes (12 `integrated-cli-bam2-*` entries: tumor +123,217 B, normal +89,867 B, demo +81,585 B; 3 `integrated-cli-fastq-nn-*` entries: gm +1,548 B, zymo +1,559 B, 16S +1,560 B) plus updated `expected_bytes`; see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `846289b7…` (2027-01-01T12:18:57Z–12:49:54Z, 1,857 s, host load 85–200 from sibling threads; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 40/40 (38 previous + new `fqz10_sme_batch`, `bamz6_default_block`), audit 48 probes 47 ok / 1 info / 0 defects (46 previous + new `bam2_default_block_size`, `fqz10_sme_roundtrip`; the two H2i `info` probes `help_no_dna_cm` and `corpus_range_overflow` are now `ok`; only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.16). Combined 16-member ONTC archive on the final tree **1,584,145,154 B** sha256 `d3d94ace3c9eea359dabf966dde0be81394705db385debe96ab174220523455d` (16 members, 3 refs, 174,436 chunks, 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM; create 1,983.18 s real / 3,950.88 user / 35.22 sys, max RSS 3,239,575,552 B; delta vs H2i archive 1,583,848,593 B `90715720…` = +296,561 B from the 6 MiB BAMZ and T=128 FQZ10 defaults). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **1,251.63 s real / 2,739.04 user / 23.03 sys, max RSS 2,240,888,832 B** (13:58:29Z→14:19:21Z). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 34.74 s real / 119.08 user / 1.11 sys / 1,468,661,760 B RSS at `--threads 12` and 111.04 s / 109.27 / 0.93 / 393,527,296 B at `--threads 1`; `chr20.fna` (65,518,244 B) 8.62 s / 30.64 / 0.35 / 1,466,531,840 B at 12T and 29.35 s / 28.80 / 0.26 / 393,969,664 B at 1T; SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12/12) and full extracts of all 4 routed members are byte-identical to source (0.23–1.10 s per range, 4.59–10.72 s full extracts); full extracts of the 3 BAM members stream to SHA-256 = source (`demo.bam` 180.33 s, `demo_normal.bam` 123.41 s, `demo_tumor.bam` 181.59 s at 12T). BAM partial ranges (Wave 13A path): 8/8 byte-identical vs source slices (23.27–56.74 s for non-empty ranges, 0.17 s for empty/clamp; load 7–17), bad requests fail cleanly rc=1–2. Old reader `999bfd1d…` reads the archive (`corpus info` rc=0), extracts the 6 MiB BAM2 `demo.bam` member byte-exactly (69,977,139 B `c48afe5d…` = source, 256.33 s at 12T), and rejects the new FQZ10 T=192 zymo member cleanly (rc=1 `corpus: invalid: decode failed ... fastq-nn quality decode`); Wave 13A/14A readers also read `corpus info` rc=0. Feature verification on `846289b7…`: Wave 13A `corpus range` overflow → rc=2 `corpus: range overflow: offset + length exceeds u64`; `--help` lists `--no-dna-cm`/`--no-lzma`/`--threads`; BAM2 random-access slice `demo_tumor.bam` chr20:17350000-17360000 (raw BAM 7,238,414 B `d2e8bb65…`, 173 records) encodes to 1,817,130 B `6c726949…` (block_size 6,291,456) and decode, `bam2sam`, `get-block` 0+1 concat, `get-record` 4/4 and `get-region` (158 records, 6,698,010 B, `7e2980ea…`) are byte-exact. FQZ10 (Wave 14A): gm default T=128 **76,418,655 B** `829aac1a…` (10 blocks), `ONTZIP_SME=0` 76,417,107 B `30bbdffc…`, `ONTZIP_SME_T=16` 76,417,259 B `928feab1…` byte-identical to canonical T=16, decoded `417e1b94…` = source; zymo with model 155,010,632 B `548bb553…` (19 blocks, T=128), decoded `4fb5bda6…`; 16S with model 270,171,281 B `dc859bd0…` (33 blocks, T=128), decoded `d8ea3349…`; old T=4 containers decode byte-exact on old and new readers, new T=128/T=192 containers are rejected cleanly by the old reader. BAMZ v6 (Wave 14B): tumor 91,593,234 B `dbe4c1b1…` (62 blocks), normal 41,653,647 B `ae0403d0…` (27), demo 30,208,111 B `944a257a…` (21), decoded SHA-256 = raw BAMs (`a1258890…`, `656f95f8…`, `cdb6ed56…`); explicit `--block-size 32M` reproduces tumor 91,470,017 B `edb4dbbc…` and demo 30,126,526 B `5e95373f…`; old binary `999bfd1d…` decodes new 6 MiB containers byte-exactly and the new binary decodes old 32 MiB containers byte-exactly (H2j timings are load-confounded; use the low-load Wave 14B numbers). VCF4 re-measured: GIAB **20,599,877 B** `47738bb6…`, Tier1 **9,795,367 B** `486b74d6…`, SUP **19,668,485 B** `26cb077f…`, decoded SHA-256 = sources. x86-64 Linux runtime verified on GitHub Actions run 53137245545 (head `9b0c78a`, asset sha256 `3b53e1e7…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 57.6 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2j (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B changes).

Earlier build (Wave 14B BAMZ v6 6 MiB default + SME batch worker policy on `main` `3e25cad`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,699,123 B** sha256 `846289b7…`, `build/ontzip-linux` **12,054,816 B** static x86-64 ELF sha256 `3b53e1e7…`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **317/317**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `846289b7…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`), `make linux` ok.

Earlier build (Wave 14A FQZ10 SME batch-16 quality MLP path on `main` `8a3ae9e` = Wave 13A fixes on `b87af1e` = Wave 13C v1.0.1 release notes/changelog on H2i-verified `8e58609`; 2027-01-01, Blood v0.0.28): `build/ontzip` **11,699,123 B** sha256 `6e616b398ee7885fc76a3be1c245ed90b64faab9ddc513f5b4a4cac5974d9670`, `build/ontzip-linux` **12,054,688 B** static x86-64 ELF sha256 `afb330709a038a47cea6b77aad50e007891b37d641d9a2a5f283ec356efe8e54`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **316/316** (314 + 2 new Wave 14A tests; 313/316 without the pod5 corpus hardlink), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `6e616b39…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,219,436 B `84a60708…`, `build/libontzip.a` 15,013,008 B `871d82cd…`, `include/libontzip.h` 12,370 B `b4d57643…`), `make linux` ok. Wave 14A adds the runtime-detected Apple SME batch-16 quality MLP path to FQZ10 (`--codec fastq-nn`): on SME hosts with eligible models and inputs >=262,144 bases / >=64 reads, default `--threads 4` uses T=128 streams (8 workers) and `--threads 6+` T=192 (12 workers), with deterministic LPT read assignment for T>16; non-SME hosts/ineligible models/small inputs keep canonical T=clamp(threads,1,16) and byte-identical old containers. Measured on gm24631_271.fastq.gz (measurement build `9fc32514…`, fastq-nn sources identical to final `6e616b39…`, which reproduced the containers byte-identically): encode 137.07 -> 43.71 s (3.19x wall, 2.49x user CPU) and decode 124.14 -> 44.87 s (2.77x wall, 2.64x user CPU) at T=128, +1,548 B (+0.0020%) container growth (76,417,107 -> 76,418,655 B `829aac1a…`; T=192 76,419,465 B `b1000b66…`); zymo 155,010,632 B `548bb553…` (+1,559 B), 16S 270,171,281 B `dc859bd0…` (+1,560 B); decoded SHA-256 equals raw on all three; old T<=16 archives decode unchanged and old readers reject T>16 cleanly (`CodecError.Invalid`); FQZ9 v2 unchanged (gm v2 77,933,887 B `c94f1bb6…`); `tools/conformance.py` expected_bytes updated for SME-host T=128; full conformance matrix/red-team not re-run; see `docs/BENCHMARKS.md` §Wave 14A, `docs/RESULTS.md`, `docs/EXPERIMENTS.md`.

Earlier build (Wave 11+12 H2i final verification on `main` `8e58609`, build base `6d85ab1` = Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8` / Wave 10 H2h `3ecd996`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,666,019 B** sha256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`, `build/ontzip-linux` **12,048,096 B** static x86-64 ELF sha256 `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`), `make linux` ok. Full conformance matrix fresh on `999bfd1d…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T05:44:21Z–07:36:30Z, merged 07:36:57Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped (explicit `--experiment` selection of the 70 runnable experiments; the 31 non-runnable discovery entries H2h listed as skipped are not part of this run), **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=999bfd1d…`; all 129 H2h entries present with identical decoded SHA-256 and only the 9 VCF4 size changes (3 experiments × GIAB/SUP/Tier1) plus 6 added `integrated-cli-bam2-1t`/`integrated-cli-bam2-ref-1t` entries (3 bam corpora each; +102 edge checks, +6 extra checks); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `999bfd1d…` (2027-01-01T06:10:13Z–06:26:18Z, 965 s; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 38/38 (35 previous + new `ontc_dna_cm`, `vcf4_side_streams`, `ontc_bam_range`), audit 46 probes 43 ok / 3 info / 0 defects (2 new observations: top-level `--help` omits `--no-dna-cm`/`--no-lzma`; pre-existing `corpus range` offset+length u64 overflow trap at `src/corpus/cli.blood:220`, not fixed; see `docs/REDTEAM_WAVE4.md` §13.14). Combined 16-member ONTC archive on the final tree **1,583,848,593 B** sha256 `90715720e24c6bc036662fd60197c5bf6e7963d46b719add320da00a62ef4444` (16 members, 3 refs, 174,194 chunks, 212 blocks: 153 raw, 31 zstd, 0 LZMA, 28 DNA-CM; create 1,393.82 s real / 4,313.63 user / 17.50 sys, max RSS 4,540,497,920 B; delta vs Wave 12A archive 1,585,502,696 B `19d4e285…` = −1,654,103 B; vs Wave 11B baseline 1,588,552,216 B `41e44ef4…` = −4,703,623 B). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **2,362.71 s real / 5,452.64 s user / 14.91 s sys, max RSS 2,366,062,592 B** (06:07:41Z→06:47:04Z, load 15.62→26.92). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 41.08 s real / 132.69 user / 0.75 sys / 1,463,517,184 B RSS at `--threads 12` (load 21.79→22.59) and 113.41 s / 113.08 / 0.25 / 394,100,736 B at `--threads 1` (load 22.59→11.15); `chr20.fna` (65,518,244 B) 11.31 s / 35.36 / 0.48 / 1,466,499,072 B at 12T (load 11.15→11.70) and 29.57 s / 29.43 / 0.09 / 393,428,992 B at 1T (load 11.70→10.78); SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12 cases, load 10-24): all 12 byte-exact vs the original source file slice (4×64 KiB main ranges + 0+100 + 50,000,000+131072 + tail clamps 868 / 38,211 / 48,955 B + empty range 0 B `e3b0c442…` + 0+100); 0.17-1.43 s each, max RSS 57.5-346.8 MB. Full extracts streamed to SHA-256 for all 4 routed members match the source (`giab_hg001_happy.vcf.gz` 11.22 s / 359.6 MB RSS, `hg002_sup_wf_sv.vcf.gz` 4.53 s / 816.9 MB, `hg002_sv_tier1_v0.6.vcf.gz` 5.16 s / 305.9 MB, `chrom_acc_pba15156_pileup_A0.bed.gz` 8.96 s / 355.6 MB at `--threads 12`, load 6.75→7.58); full extracts of the 3 BAM members streamed to SHA-256 = source (`demo.bam` 271.30 s / 430.96 user / 1,257,865,216 B RSS, `demo_normal.bam` 233.47 s / 418.88 / 714,129,408 B, `demo_tumor.bam` 329.74 s / 623.29 / 918,110,208 B at `--threads 12`, load 7.58→2.39). BAM partial ranges (Wave 11B path) on the final archive: demo b3 211.76 s / 478.56 user / 770,293,760 B RSS (load 11.27→16.34); normal b0 227.71 s / 760.42 user / 476,299,264 B (load 16.34→15.54); tumor b3 412.72 s / 1,193.81 user / 690,667,520 B (load 15.54→43.91); demo boundary (blocks 0+1) 506.88 s / 752.93 user / 832,028,672 B (load 43.91→37.96); normal boundary 380.99 s / 686.42 user / 775,536,640 B (load 24.87→27.94); tumor boundary 395.94 s / 648.05 user / 1,145,143,296 B (load 27.94→11.09); demo empty 103.44 s / 103.14 user / 679,133,184 B (load 11.09→6.75); demo clamp 102.81 s / 102.56 user / 746,274,816 B (load 6.75→6.75). All 8 outputs byte-identical to the original `corpora/wave2/*.bam` slices (SHA-256 `1017f9a6…`, `941893a3…`, `f76bc4bc…`, `db391fa6…`, `ff5a79ec…`, `210a366a…`, `e3b0c442…`, `41f45e0c…`); bad requests (non-numeric offset/length, negative, missing member, 2^63 with len 0) fail cleanly rc=1-2. Note: the empty/clamp ranges take ~103 s single-thread CPU because `extract_range_ontz_bgzf` materializes the in-memory BAM reference from the ONTC ref member (`demo.fasta` 238 MB / `chr20.fna` 65 MB), which on the final tree are DNA-CM blocks (single-thread DNA-CM decode ~2.4 MB/s: 113.4 s for demo.fasta, 29.6 s for chr20.fna; LZMA in Wave 11B decoded in ~1.7 s). The range slice itself decodes only the overlapping BAM2 blocks; outputs are byte-exact. Wave 11B landing numbers were 86-330 s per range at load 4-26; H2i times are higher because of load 11-44 plus the DNA-CM ref decode. Old readers `bf2b6537…` / `86315f12…` / `4afd26f9…` / `2d1052a7…` reject the archive cleanly (`corpus: invalid: bad block table entry`). VCF4 re-measured on `999bfd1d…`: GIAB **20,599,877 B** (`de5edef1…`), Tier1 **9,795,367 B** (`acb72e39…`), SUP **19,668,485 B** (`787c06c9…`), decoded SHA-256 = source. `--no-dna-cm` chr20.fna archive 14,324,590 B `51045106…` (8 LZMA blocks, 0 DNA-CM; verify OK; extract SHA-256 = source). x86-64 Linux runtime verified on GitHub Actions run 53097702144 (head `dba7c88`, asset sha256 `cc915742…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 commands pass** (failures=0, 88.5 s; every size and SHA-256 matched the captured outputs; the `info` example now runs on `/tmp/ontz-qs/signal.ontz`; Python 46/46 tests). docs/RELEASE_NOTES_v1.0.1.md still describes the v1.0.1 candidate at `3ecd996` (tag/release pending; Wave 11+12 post-candidate changes are summarized in CHANGELOG.md and docs/RESULTS.md).

Earlier build (Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,666,019 B** sha256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`, `build/ontzip-linux` **12,048,096 B** static x86-64 ELF sha256 `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`), `make linux` ok. Adds ONTC v2 block codec `BLOCK_DNA_CM = 3` (`src/ffi/dnacm.c`) for DNA/FASTA blocks: blocks 0–27 LZMA 53,490,329 B → DNA-CM 50,827,639 B (−2,662,690 B, −4.9779%), 1.828031 → 1.737034 bits per ACGT base; full 16-member archive measured on `7c402ac` + Wave 12A **1,585,502,696 B** sha256 `19d4e2851d13ccd34d5f6c6b608aca105e5f2a21d8f1ecbe0ac9bc1dc676f009` vs Wave 11B baseline 1,588,552,216 B `41e44ef4…` = **−3,049,520 B (−0.1920%)** (vs Wave 11C 1,588,165,398 B `ad907ab8…` = −2,662,702 B; blocks 154 raw / 30 zstd / 0 LZMA / 28 DNA-CM; create 1,190.17 s real / 4,030.19 s user / 9.59 s sys, max RSS 4,605,132,800 B; verify OK 16/16 1,171.79 s real / 3,343.34 s user / 7.21 s sys, max RSS 3,760,013,312 B; `demo.fasta` extract 35.99 s / 1,470,152,704 B RSS at `--threads 12` and 100.07 s / 393,543,680 B RSS at `--threads 1`, `chr20.fna` 8.19 s / 1,466,548,224 B RSS at 12T and 25.94 s / 393,461,760 B at 1T, SHA-256 = source; old reader `86315f12…` fails cleanly `corpus: invalid: bad block table entry`). Wave 12B VCF4 side-stream and Wave 11B range decode landed concurrently; the combined final-tree archive was not re-created. Full conformance matrix, red-team refresh, and x86-64 Linux runtime verification were not re-run for Wave 12A (Wave 10 H2h / Wave 11A results remain the reference; superseded by the H2i final verification above).

Earlier build (Wave 12B VCF4 side-stream compression on Wave 11C ONTC probe fix `7c402ac`, 2027-01-01: VCF4 side-stream LZMA1 method 2 and container-wide side table method 4 (`FLAG_GLOBAL_SIDES`); on Wave 11C, Wave 11A fixes, Wave 11D Python libontzip backend, Wave 10 H2h; Blood v0.0.28): `build/ontzip` 11,616,147 B sha256 `4afd26f97acdc276ab5bab287e529902df15aa0b7493e98189b7e6ad4adf60a1`, `build/ontzip-linux` 11,988,832 B sha256 `50b2c74b4c9d3c33ad0af4c7cd65d5a0e1d054f53ff807ecb63db49c27ebafb8`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **310/310**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `4afd26f9…`), `make lib-test` ok (15 exported symbols, 13 ctypes tests; `build/libontzip.dylib` 10,202,860 B `081aeca1…`, `build/libontzip.a` 14,962,032 B `3050eb4d…`), Python **46/46**, `make linux` ok. VCF4 sizes: GIAB **20,599,877 B** (`de5edef1…`), Tier1 **9,795,367 B** (`acb72e39…`), SUP **19,668,485 B** (`787c06c9…`) = −1,645,312 B on the two SV VCFs (−5.29%) and −1,957 B on GIAB; old readers reject new containers cleanly (`CodecError.Truncated`/`Invalid`, exit 1). Full conformance matrix, red-team suites, and x86-64 Linux runtime verification were not re-run for Wave 12B (Wave 11A / Wave 10 H2h results remain the reference).

Earlier build (Wave 11C ONTC probe fix on Wave 11A/11D `8e2f4d8`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,549,683 B** sha256 `13e29b8d05d9cfca88a3e973e27a02ac361ef3cb806ba14c7b5bee5bc1360ddd`, `build/ontzip-linux` **11,921,120 B** static x86-64 ELF sha256 `7a65e53dfbcc453fd6363d3e3229103c0f614fd16be561d1798352e32bfb0e94`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **307/307**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `13e29b8d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `8f0f8df3…`, `build/libontzip.a` 14,876,048 B `4affc7da…`), `make linux` ok. ONTC writer change: always try zstd-19, LZMA only when zstd-19 is <1% smaller than raw; 28 raw blocks now store as zstd; full 16-member archive **1,588,165,398 B** sha256 `ad907ab89da3f28dcfda144346a8e964dd2f6d968fa11eb9aa7ed5610419968a` vs baseline 1,588,552,216 B `41e44ef4…` (−386,818 B; create 1,362.63 s real / 4,084.39 s user / 10.19 s sys; `verify_new16.py` OK (30/30 zstd blocks decompressed + CRC32C match; 28 raw→zstd blocks match zstd-19 sizes; all 184 other blocks unchanged; metadata raw differs only in block table: 28 codec bytes + comp_len/data_off fields; header offsets consistent); affected members 7, 8, 9, 10, 11, 13, 14 extracted streaming to SHA-256 matching `corpus info`; old binary `86315f12…` info rc=0 and member 11 extraction SHA-256 match; `corpus info` rc=0); ONTC v2 format/codecs unchanged and old readers accept new archives. Full conformance matrix, red-team refresh, and full 16-member verify were not re-run for Wave 11C (Wave 10 H2h / Wave 11A results remain the reference).

Earlier verified build (v1.0.1 candidate — Wave 10 H2h final verification on `5b95cba`, 2027-01-01: Wave 10A libontzip C ABI, Wave 10B `version`/v1.0.1 bump, Wave 10C ONTC parallel block compression + streaming VCF/BED range decode + verify cache/lanes, Wave 10D BAMZ multi-block standalone decode/random access, on Wave 9 H2g `c420996`; Blood v0.0.28): `build/ontzip` 11,533,043 B sha256 `bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432`, `build/ontzip-linux` 11,903,328 B sha256 `2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` 304/304, `selftest` 34/34, legacy conformance 50/50 (16 legacy, 34 current; refreshed for `bf2b6537…`), `make lib` / `make lib-test` ok (15 exported symbols, 13 ctypes tests; `build/libontzip.dylib` 10,153,244 B `e7b0b5b7…`, `build/libontzip.a` 14,870,672 B `7218adad…`), Python 29/29, `make linux` ok; full conformance matrix fresh on `bf2b6537…` (68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, 1,909/1,909 edge-case checks, 66/66 extra checks), red-team suites fresh on `bf2b6537…` (serious_total=0; corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 35/35 (33 + `ontc_stream_range` + `bamz_random_access`), audit 41 probes 40 ok / 1 info / 0 defects), 16-member ONTC archive 1,588,552,216 B sha256 `41e44ef4…` (16 members, 3 refs, 174,357 chunks, 212 blocks; create 1975.38 s real / 4561.50 s user / 15.85 s sys, max RSS 2,222,800,896 B at load 17.07→50.77; verify 1833.32 s real / 4395.22 s user / 11.52 s sys, max RSS 2,381,955,072 B, OK 16/16; 12/12 routed VCF/BED range reads byte-identical to full extracts, 0.15–1.50 s, RSS 48–120 MB under load 45–57), x86-64 Linux runtime verified on GitHub Actions run 53068715636 (asset sha256 `2cfa8746…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). The v1.0.1 tag and GitHub release are not created yet (candidate pending tag/release; see [RELEASE_NOTES_v1.0.1.md](RELEASE_NOTES_v1.0.1.md)).

Earlier verified build (v1.0.0 release — Wave 9 H2g on `c420996`, 2026-12-31: Wave 9A FQZ10 C SMix2 kernel + transposed 128/64 split pipeline, Wave 9B BAMZ v6 SME decode two-worker batch policy, Wave 9C competitor baselines docs, Wave 9D Python API package, Wave 9E v1.0.0 release readiness, on Wave 8 H2f `00d814e`; Blood v0.0.28):
`build/ontzip` 11,466,707 B sha256 `79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`, `build/ontzip-linux` 11,817,248 B sha256 `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **300/300**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `79bc926c…`), `make linux` ok. H2g final verification on `c420996`: full conformance matrix fresh on `79bc926c…` (2026-12-31T19:38:30Z–2026-12-31T20:58:12Z, 5 queues, merged 2026-12-31T21:01:41Z): **68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped**, every entry `build_sha256=79bc926c…` (new `sig-speed2` experiment; `sig-edge` bench rebuilt on the new tree; `integrated-cli-bam2-1t` / `integrated-cli-bam2-ref-1t` excluded as in H2e/H2f), **1,909/1,909 edge-case checks** and **66/66 extra checks** pass; all red-team suites fresh on `79bc926c…` (2026-12-31T19:40:17Z–19:54:09Z, 832.3 s): **0 serious findings** (corrupt 16 codecs / 28,616 cases: 28,566 clean_fail, 50 accepted_invalid bam2; fuzz 21 targets / 1,856 cases: 1,280 file + 576 payload; stream 22/22; cross_version 47/47 (21 legacy); platform 33/33 with `bamz6_mm6` and `ontc_cram_recipe` `oob=74` all clean fail; audit 39 probes, 38 ok / 1 info / 0 defects; details in `docs/REDTEAM_WAVE4.md` §13.11); x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` run 53027258651 (2026-12-31: asset sha256 verified, `ELF 64-bit LSB executable, x86-64, statically linked, stripped`, selftest 34/34, corpus selftest OK, legacy conformance 50/50 (16 legacy, 34 current), 9 byte-exact round-trips: signal-scm3, fastq, fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2); Python API 16/16 tests. Key sizes re-reproduced on `79bc926c…`: 16-member ONTC v2 archive **1,588,552,216 B** sha256 `41e44ef4…` (174,357 chunks, 212 blocks; BAMZ v6 members; create 2182.70 s real / 4159.46 s user / 39.27 s sys, max RSS 2,078,326,784 B); FST2 plasmid_subset 8M 116,636,621 B `d2f3fee0…`, signal_subset 56,578,012 B `d4712f0b…`, plasmid_556 516,167,464 B, chrom_acc_576 231,325,124 B; BAMZ v6 `bam2 --ref` tumor 91,470,017 B / normal 41,563,780 B / demo 30,126,526 B (decoded raw BAM `a1258890…` / `656f95f8…` / `cdb6ed56…`); FQZ10 76,417,107 B / 155,009,073 B / 270,169,721 B; VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B `8146a4c7…`.

Previous build — Wave 9B BAMZ v6 SME decode two-worker batch policy on `2266bb9` + Wave 9C + Wave 9A FQZ10 speed, 2026-12-31, base `00d814e` = v1.0.0 release + Wave 9D Python API + Wave 9E release readiness, Blood v0.0.28):
`build/ontzip` 11,466,707 B sha256 `79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`, `build/ontzip-linux` 11,817,248 B sha256 `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **300/300**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `79bc926c…`), `make linux` ok. Wave 9B is decoder-only (encoder output bytes unchanged; decoded raw BAM SHA-256 matches v5/v6): `bamz2_container_decode`'s SME batch path now uses two batch workers when a container has at most 16 blocks (each worker's batch fills up to 16 SMOPA columns per GEMM pass; four sparse workers doubled total SMOPA work), cutting 4T BAMZ v6 decode wall time on `demo_tumor.bam` from 350.61 s to **314.19 s** on the final build (**1.116x**, **1.2160 MB/s** raw BAM, decoded SHA `a1258890…`; 311.87 s / 1.2251 MB/s on the pre-rebase Wave 9B build `ea46902c…`, same `bamz2.c`), `demo_normal.bam` from 293.62 s to **212.10 s** (**1.384x**, SHA `656f95f8…`), and `demo.bam` from 241.16 s to **181.34 s** (**1.330x**, SHA `cdb6ed56…`); shared-batch row-split SME teams (team-of-4 / 2x2 / team-of-2) were byte-identical but slower on the full tumor container (421.13 / 374.83 / 365.28 s) and were not landed. Details in the Wave 9B sections of `docs/EXPERIMENTS.md`, `docs/BENCHMARKS.md`, `docs/PLATFORM.md`, and `docs/SPEC.md`.

Previous build — Wave 9A FQZ10 speed on `735bc81` + Wave 9A, 2026-12-31, base `00d814e` = v1.0.0 release + Wave 9D Python API + Wave 9E release readiness, Blood v0.0.28):
`build/ontzip` 11,466,707 B sha256 `dd5668874784ed156192cd3388d41a45a423f6f7a1584b8475b767591a283a5f`, `build/ontzip-linux` 11,817,248 B sha256 `266258c0e6ec46635fd84741af50b0ac529406d7620585af3d1e4619a85d960e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **300/300** (299 + new SMix2 C-vs-reference test), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `dd566887…`), `make linux` ok. Wave 9A FQZ10 (`--codec fastq-nn`) speed on gm24631 4T: encode **56.642 s = 4.354 MB/s**, decode **59.969 s = 4.113 MB/s** (`fqz9-speed` 3.52 -> 4.11 MB/s; host load 2.87 -> 5.88 encode / 5.88 -> 7.38 decode); containers byte-identical to baseline (gm 76,417,107 B `30bbdffc…`, zymo 155,009,073 B `547c9b03…`, 16S 270,169,721 B `e2e2e5da…`, gm200 5,033,608 B `f85b07f2…`), decoded SHA-256 matches raw (`417e1b94…`, `4fb5bda6…`, `d8ea3349…`, `e282f9d8…`); C SMix2 kernel (`src/ffi/smix2_kernel.c`) + transposed 128/64 split pipeline; full details in `docs/BENCHMARKS.md`, `docs/SPEC.md`, `docs/EXPERIMENTS.md`, `docs/PLATFORM.md` Wave 9A. Earlier verified build (superseded by Wave 9B `79bc926c…` and the H2g final verification; the v1.0.0 release build is `79bc926c…` / `4d847616…`).

Earlier verified build — Wave 8 H2f final verification on `00d814e`, 2026-12-31, build base main `caa61a3` + H2f fix `f201204` = Wave 8A2 FST2 C decode kernel + Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28):
`build/ontzip` 11,416,851 B sha256 `fd59bc10c94a525dec5eeaaa291aaa54a49bce8cc8bf351cdabd0930ead345fc`, `build/ontzip-linux` 11,782,048 B sha256 `095e280108643e3a70650e719a918e4dc78c049b384b5bcc96b9d1894457dc1e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **299/299** (298 + 1 new FST2 C-vs-reference test), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `fd59bc10…`), `make linux` ok. H2f final verification on `caa61a3` (Wave 8A2 FST2 C decode kernel + Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R): full conformance matrix fresh on `fd59bc10…` (2026-12-31T03:00:07Z–2026-12-31T04:53:35Z, 5 queues, merged 2026-12-31T04:54:11Z): **67 experiments / 128 entries / 25 corpora, 0 failures, 0 probe failures, 14 skipped**, every entry `build_sha256=fd59bc10…` (3 new FST2 integrated CLI entries `integrated-cli-signal-fst2-4t`, `integrated-cli-pod5-fst2-plasmid-4t`, `integrated-cli-pod5-fst2-chrom-4t`); all red-team suites fresh on `fd59bc10…` (2026-12-31T02:42:28Z–2026-12-31T03:06:08Z): **0 serious findings** (corrupt 16 codecs / 28,616 cases: 28,566 clean_fail, 50 accepted_invalid bam2; fuzz 21 targets / 1,856 cases: 1,280 file + 576 payload; stream 22/22; cross_version 47/47 (21 legacy); platform **33/33** with the new `bamz6_mm6` probe and `ontc_cram_recipe` `oob=74` all clean fail; audit 39 probes, 38 ok / 1 info / 0 defects; details in `docs/REDTEAM_WAVE4.md` §13.10). H2f fix (`f201204`, `src/ffi/bamz2.c`): `bamz2_container_decode` loads the BAMZ v4 decode model for v4 payloads on non-SME hosts (previously only the SME batch worker path reloaded it), fixing legacy `bamz4` fixtures on x86-64 Linux and arm64 without SME (pre-H2f builds `49109b2a…` / `97b5583b…` failed `bamz4` with `CodecError.ChecksumMismatch` in GitHub Actions run 52885828860); x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` run 52886454198 (2026-12-31: asset sha256 verified, `ELF 64-bit LSB executable, x86-64, statically linked, stripped`, selftest 34/34, corpus selftest OK, legacy conformance 50/50 (16 legacy, 34 current), 9 byte-exact round-trips: signal-scm3, fastq, fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2). Key sizes re-reproduced on `fd59bc10…`: 16-member ONTC v2 archive **1,588,552,216 B** sha256 `41e44ef4…` (174,357 chunks, 212 blocks; BAMZ v6 members; create 2828.46 s real / 4330.75 s user / 24.57 s sys, max RSS 2,013,151,232 B) — 1,495,879 B smaller than the Wave 8D archive 1,590,048,095 B `6a539e66…` (created on BAMZ v5 before Wave 8C landed: unique bytes -1,553,248 B = the three bam2 member savings 920,641 + 404,663 + 227,944; blocks_comp -1,495,786 B, metadata -93 B); Wave 7A joint archive on the ONTC v2 writer **105,824,256 B** sha256 `cfb3f536…` (3 members, 83 chunks, 16 blocks, verify OK 3/3; Wave 7A v1 archive 107,161,847 B `aded78c0…`); FST2 plasmid_subset 8M 116,636,621 B `d2f3fee0…`, signal_subset 56,578,012 B `d4712f0b…`, plasmid_556 516,167,464 B, chrom_acc_576 231,325,124 B; BAMZ v6 `bam2 --ref` tumor 91,470,017 B / normal 41,563,780 B / demo 30,126,526 B (decoded raw BAM `a1258890…` / `656f95f8…` / `cdb6ed56…`); FQZ10 76,417,107 B; VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B `8146a4c7…`.

Previous build — Wave 8A2 FST2 C decode kernel, 2026-12-31, base main `75b04c9` = Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28): `build/ontzip` 11,416,851 B sha256 `49109b2a4155f52f…`, `build/ontzip-linux` 11,781,856 B sha256 `97b5583b64df34c6…`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` 299/299, `selftest` 34/34, legacy conformance 50/50 (16 legacy, 34 current), `make linux` ok. Pre-H2f builds: failed legacy `bamz4` on x86-64 Linux (run 52885828860), fixed in `f201204`; full conformance matrix and red-team suites were not re-run for Wave 8A2 at the time (superseded by the H2f final verification above).

Previous build — Wave 8E BAM2 multi-block random-access fix + SF clean errors, 2026-12-31, base main `5d81d69` = Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28): `build/ontzip` **11,400,195 B** sha256 `03aa3705426a8d2cdaed9deaea3fd185d94fa5df9d8185a20fc6bc4324d6bc31`, `build/ontzip-linux` **11,767,904 B** sha256 `b987c0286a6f7bde936ff0d1deb30cd78eb32cd1116213eafd60b6edecdd1feb`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **298/298** (288 + 4 Wave 8F ONTC + 6 Wave 8E tests; with corpora hardlinks; 41.11 s real / 141.16 s user / 5.93 s sys), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `03aa3705…`), `make linux` ok. Wave 8E is decoder-only (encoder output bytes unchanged): fixes BAM2 v5 multi-block random access (AUX delta self-append use-after-free; primary-block decode now applies the container cross-block dedup plan), BAMZ v6 MM6 cross-block primary dependency resolution in `bamz2_block_primaries` (transitive `MM6` kind-2 primary blocks), adds legacy v5 multi-block fixtures (`tests/fixtures/bam2/legacy_v5_{gdedup,auxdup}.ontz`, produced by the v5-era writer), and makes signal-sf record access/`get-block` seq>0/`get-range` fail with clean exit-1 errors (SF remains whole-file sequential; FST2 is the block-based fast signal tier for per-block random access). Details in the Wave 8E sections of `docs/SPEC.md`, `docs/PLATFORM.md`, `docs/BENCHMARKS.md`, and `docs/COMPATIBILITY.md`.

Previous build — Wave 8F ONTC metadata OOB bounds checks for D26, 2026-12-31, base main `8090544` = Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28): `build/ontzip` **11,400,195 B** sha256 `efd16408cebbcbd145ea090cd476869b64ad370133da761f0333be3b41137d12`, `build/ontzip-linux` **11,768,160 B** sha256 `0cea52fc3a243cf0807c20b7242ab75ddd465603c8395d94b9a95906835e3ccd`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **292/292**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `efd16408…`), `make linux` ok. D26 fix: `open_archive` now bounds-checks every ONTC v1/v2 metadata length field before indexing — member path/codec/ref/needed-contig strings, member/ref/chunk/block counts, chunk-id list and varint ids (5-byte/35-bit cap), chunk-table and block-table counts, recipe length (kind 6/7), header meta_off/comp_len/raw_len, ref member index/contig ranges, and chunk/block table entries — so crafted out-of-bounds metadata with recomputed CRCs returns clean `CorpusError.Invalid` (CLI exit 1, e.g. `corpus: invalid: metadata truncated: recipe`) with no `bounds_check` trap; valid archive bytes are unchanged. Regression tests: 4 new ONTC tests in `tests/corpus_tests.blood` (v2 tiny archive + metadata OOB, kind 6 BFQ1 recipe OOB, kind 7 CRR1/gzip/BGZF/ONTZ+BGZF range recipe OOB, legacy v1 fixture OOB); `ontc_cram_recipe` platform probe now crafts ONTC v1/v2 metadata OOB cases (`oob=74` all clean fail). Red-team suites refreshed on `efd16408…` (counts in `docs/REDTEAM_WAVE4.md` §13.9).

Previous build — Wave 8C BAMZ v6 AUX_MM predict-from-SEQ, 2026-12-31, base main `eb79ec7` = Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28):
`build/ontzip` 11,400,195 B sha256 `be044e7e89d7cceb6be052928607436f4d7b729bb20057992621d2cc46f60560`, `build/ontzip-linux` 11,763,872 B sha256 `4905e9157dd3121f635bfa55e04ad9bcaf2d6016f84dbc2b328579e2daa31086`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` 288/288, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; new `bamz5` fixture), `make linux` ok. BAMZ v6 (`--codec bam2`, payload `BAMZ` version 6; v5 decode-only): `demo_tumor.bam` 92,390,658 -> **91,470,017 B** (-920,641 B, -0.9965%), `demo_normal.bam` 41,968,443 -> **41,563,780 B** (-404,663 B, -0.9642%), `demo.bam` 30,354,470 -> **30,126,526 B** (-227,944 B, -0.7509%); decoded raw BAM SHA-256 `a1258890…` / `656f95f8…` / `cdb6ed56…` matches v5. Details in the Wave 8C sections of `docs/SPEC.md`, `docs/BENCHMARKS.md`, and `docs/EXPERIMENTS.md`.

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

Status: Wave 8E (2026-12-31), ONTZ container v1, ONTC archive versions 1 and 2, Blood v0.0.28 (Wave 4A measurements were on Blood v0.0.25; Wave 7C was measured on Blood v0.0.26; H2e verified on main `428fc7e`, rebased onto `b9e9c2f` = Wave 8R docs on `6379e87` code).

Previous build (Wave 7C H2e final verification on main `428fc7e` = Blood v0.0.28 upgrade on base main `ec03fac`; H2e commit rebased onto `b9e9c2f` = Wave 8R docs on `6379e87` code):
`build/ontzip` 11,333,923 B sha256
`8494d77ee1d0b48f4771db731087ee4868e19f63c1f554e9ef229ff9d3550e96`; `build/ontzip-linux`
11,700,128 B sha256
`b28835907dab49cad607282821ee9c1e8628bfe8bdfa6e2a749161418a0e3457`; `blood check` ok,
`blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` 276/276, `selftest`
34/34, `make linux` ok, legacy conformance 49/49 (15 legacy, 34 current; refreshed for
`8494d77e…`). `blood pkg update` moved the `verify` pin to `refs/tags/v0.0.28`; `blood rewrite
--to 0.0.28 --from 0.0.26` reports 0 files would change; the compiler upgrade required no
Blood source edits and produced byte-identical encoder outputs on 28/28 A/B fixture/codec
cases, an 11-member ONTC tiny archive (150,231 B `1a6d72ea…`, verify OK 11/11), and corpus
encodes (`signal_subset.ontr` 56,818,260 B `11f92265…`, `chrom_acc_576.pod5` 230,175,242 B
`7955860b…`, `demo.bam` `bam2 --ref chr20.fna` 37,069,172 B, `gm24631_271.fastq.gz` fastq
87,700,166 B `8a86587e…`), with decoded SHA-256 matching. ONTZ payload formats are unchanged.
On rebased `6379e87` the macOS build is byte-identical (`8494d77e…`) and `make linux` gives
`build/ontzip-linux` 11,700,128 B sha256
`b28835907dab49cad607282821ee9c1e8628bfe8bdfa6e2a749161418a0e3457` (matching the Linux
verification workflow); x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` (run 52866886525, 2026-12-31: asset sha256 verified, selftest 34/34, corpus selftest OK, legacy conformance 49/49, 7 byte-exact round-trips; first run 52817184646 failed 8/49 legacy fixtures before the x86-64 scalar-path fixes in `6379e87`). The `428fc7e` x86-64 Linux build `65082148…` was
superseded after failing 8/49 legacy fixtures on x86-64 (fixed in `6379e87`). Full
conformance matrix fresh on `8494d77e…` (2026-12-30T20:55:45Z–
23:00:28Z, merged 2026-12-31T00:04:57Z): 64 experiments / 125 entries / 25 corpora, 0 failures,
0 probe failures, 14 skipped, every entry `build_sha256=8494d77e…`, 34/34 key-size checks
match. All red-team suites fresh on `8494d77e…` (2026-12-30T19:04:57Z–19:18:51Z): 0 serious
findings (corrupt 15 codecs / 27,437 cases, 50 accepted_invalid bam2; fuzz 20 targets / 1,768
cases; stream 21/21; cross_version 47/47; platform 32/32 with the new ONTC kind 7
`ontc_cram_recipe` probe; audit 39 probes, 38 ok / 1 info / 0 defects). Key sizes
re-reproduced on `8494d77e…`: Wave 7C 16-member ONTC archive 1,610,350,362 B `0591251f…` and
Wave 7A joint archive 107,161,847 B `aded78c0…` byte-identical; ONTC v2 1,724,511,114 B
`678a5f92…` is the historical `718cb91` baseline (BAMZ v4/VCF3/FQZ9) and is not
byte-reproducible on current writers. Finding D26 (fixed in Wave 8F): crafted ONTC metadata with
out-of-bounds length fields traps `bounds_check` in `open_archive` (pre-existing, not in the
default suite; repro script in the H2e report handoff). Previous build (Blood v0.0.26,
2026-12-30, main `13f6794` + Wave 7C ONTC cross-member CRAM
recipe `CRR1`; measured on Blood v0.0.26): `build/ontzip` 11,583,107 B sha256
`3eba740b858c6059a86bc1bf144b1445aade37abe5a75d6f9e900a5a4146e891`; `build/ontzip-linux`
11,681,008 B sha256
`d3791f60cca0fcb27c5a9e262930b00276ae1d2c99b89b84c618018ca4312647`; `blood check` ok,
`blood lint` 0 findings (1 advice), `blood test --timeout 120` 276/276, `selftest` 34/34,
`make linux` ok, legacy conformance 49/49 (15 legacy, 34 current). Wave 7C adds the ONTC
archive member kind 7 / outer recipe 5 (`cram-recipe`, `CRR1` v1) and vendored htscodecs 1.6.7
(`third_party/htscodecs/`); ONTZ payload formats are unchanged. Previous build (Wave 6 H2d
final verification on `f4d7613` = Wave 6 + Wave 7A, Blood v0.0.26): `build/ontzip` 11,515,395 B
sha256 `1378263de00283cb75114c6390e33a2e6be68d2e27f89ccf34cdaa9b61d8f251`; `build/ontzip-linux`
11,572,696 B sha256
`019cbbab3e05395d48b6ff1a123cd13790ae339fbf5daa3e1d5b33c9d9d5cb6a`; `blood test --timeout 120`
274/274, `selftest` 34/34, legacy conformance 49/49, conformance 125/125 entries fresh on
`1378263d…` (Wave 6 H2d; superseded by the H2e run above).
Wave 6A FQZ10, Wave 6B BAMZ v5, Wave 6C VCF4, Wave 7A ONTC joint FASTQ+BAM recipe BFQ1 and
Wave 7C ONTC CRAM recipe changed current outputs (legacy payloads decode unchanged); the Blood
v0.0.26 upgrade itself required no Blood source edits and produced byte-identical encoder
outputs on 19 A/B fixture encodes. Previous build (Blood v0.0.26 upgrade on `88c67fb`):
`build/ontzip` 11,482,227 B sha256
`30f2587bb588381899e5b71e7022d9819136ace7e00dd89e02da018e79e72cbd`; `build/ontzip-linux`
11,528,344 B sha256
`a0bd169e42d8c747addd07a9c58e325a24bb2cdb0df39cf3471ee14d90ba3340`; `blood test --timeout 120`
272/272. Previous v0.0.25 build of the same tree: `build/ontzip` 11,581,427 B sha256
`7cd19a29…`, `build/ontzip-linux` 11,639,248 B sha256 `d6219ce9…`. ONTZ payload formats are
unchanged; the Wave 7A ONTC archive member kind 6 / outer recipe 4 (`bam-fastq`, `BFQ1` v1) and
Wave 7C member kind 7 / outer recipe 5 (`cram-recipe`, `CRR1` v1) are append-only archive
metadata, documented below.

This document is the long-term compatibility contract for ONTZ v1 payloads. It records every
payload magic/version that has ever shipped in the root tree, which ones the current encoder
writes, which ones are decode-only legacy paths, and how compatibility is verified. The
machine-readable registry in `src/platform/registry.blood` (`./build/ontzip codecs --json`) is
the runtime source of truth; this document and the golden fixtures are the durable contract.

## Policy

1. **ONTZ v1 container framing is frozen.** The 16-byte file header (`ONTZ`, version 1), 40-byte
   `OBLK` block frames, and optional `OIDX` index footer do not change within container version 1.
   Unknown container versions fail `BadVersion`. Codec IDs are append-only; unknown IDs fail
   `Unsupported`.
2. **Payload magics are append-only within a codec ID.** Decoders dispatch on the four-byte
   payload magic and reject unknown magics with `BadMagic`. A magic/version pair is never reused
   for different bytes. The one historical exception is documented below: VCF1 and VCF2 payloads
   both used magic `VCF1` version 1 with incompatible layouts; the current decoder tries VCF2
   then VCF1. New incompatible payload changes must use a new magic or a new version byte, never
   an in-place layout change under an existing magic/version.
3. **Writers emit current formats only.** The current encoder never emits a legacy payload and
   there are no legacy encode aliases (`fqz6`, `vcf1`, `bedz1`, `bamz2`, `bamz3`). Legacy paths
   are decode-only.
4. **Shipped decoders are retained.** Every payload magic/version that shipped in the root tree
   keeps a decode path. Removing a decoder requires a container major-version bump, an explicit
   deprecation window, and a migration note in this file. Current decode-only legacy formats:
   `FQZ2`, `FQZ4` v1, `FQZ6`, `VCF1` (VCF1 and VCF2 payloads), `BEDZ` v1, `BAMZ` v2, `BAMZ` v3,
   `BAMZ` v4, `BAMZ` v5, `SKAL`, `SF01` v1, and `SFMD` v2.
5. **Payload versions are monotonic per magic.** A compatible payload change increments the
   version byte and keeps all older versions decodable. An incompatible change uses a new magic
   or a new version with an explicit legacy decoder. `compat(container_version, codec_id, magic,
   version)` returns `ok` for current formats, `legacy` for decode-only formats, and
   `unsupported` otherwise.
6. **Every shipped payload magic/version has a golden fixture.** `tests/fixtures/legacy/`
   contains one or more fixtures per payload magic/version, with container and expected raw
   SHA-256 values in `manifest.json`. `tools/legacy_conformance.py` and
   `tests/legacy_compat_tests.blood` verify container/raw hashes, byte-exact decode at 1 and 4
   threads, `info` magic/version, `verify`, and registry status. A new payload format or version
   is not complete until its fixture, manifest entry, test coverage, and conformance entry land.
7. **Embedded models and external references are part of the contract.** FQZ6, FQZ9, SF, and
   FAST5/SLOW5 SF payloads embed their models; decode needs no external model file. BAMZ v2/v3/v4/v5
   containers encoded with `--ref` require the same reference on decode. CRAM requires `--ref`
   and decodes to SAM (not byte-identical CRAM/BAM). These requirements are recorded per fixture
   (`ref_required`, `ref_file`, `decode_output`).
8. **Registry lifecycle status is explicit.** `stable` formats are current; `legacy-decode`
   formats are decode-only; `experimental` formats are current but may still change with a new
   magic/version. `info` reports payload magic/version and random-access class from the registry.

## Payload matrix

`First shipped` is the first root commit that emitted the payload. `Writer` is what the current
encoder emits; `Decoder` is what the current build accepts. Fixture names are in
`tests/fixtures/legacy/`; `—` means no dedicated fixture (generic framing or current format
covered by its codec test suite).

| Codec (ID) | Payload magic | Ver | First shipped | Writer | Decoder | Fixture | Notes |
|---|---|---:|---|---|---|---|---|
| STORE (0) | — | — | `af43b30` 2026-12-26 | current | current | — | raw bytes, no payload header |
| DELTA (3) | — | — | `af43b30` 2026-12-26 | current | current | — | generic delta with raw fallback |
| SIGNAL (1) | `SEDG` | 1 | `af43b30` 2026-12-26 | current | current | `sedg` | edge-aware Kalman |
| SIGNAL (1) | `SDW1` | 1 | `af43b30` 2026-12-26 | current | current | `sdw1` | dwell codec; auto default on ONTR |
| SIGNAL (1) | `SFSH` | 1 | `af43b30` 2026-12-26 | current | current | `sfsh`, `sfsh_rice` | fast rANS/Rice; byte 4 is mode, version is 1 |
| SIGNAL (1) | `SLVL` | 1 | `af43b30` 2026-12-26 | current | current | `slvl` | 540-context rANS levels |
| SIGNAL (1) | `SFST` | 1 | `af43b30` 2026-12-26 | current | current | `sfst` | Golomb-Rice / rANS prefix; byte 4 is mode, version is 1 |
| SIGNAL (1) | `FST2` | 1 | Wave 8A 2026-12-30 | current | current | — (covered by `tests/signal_fst2_tests.blood`) | fast high-ratio tier: EWMA + 24 contexts + 144-symbol grouped alphabet + 13-bit rANS, 64K chunks (`--signal-mode fst2` / `--codec signal-fst2`) |
| SIGNAL (1) | `SCM1` | 1 | `af43b30` 2026-12-26 | current (library only) | current | `scm1` | sigma-scaled Kalman + 1080-context range coder; decodable and emitted by library `encode_scm_into` (tests), but the current CLI never emits it — max mode emits `SCM3` (>= 24 MiB) / `SEDG` (< 24 MiB) |
| SIGNAL (1) | `SCM2` | 1 | `387ca2e` 2026-12-27 | current | current | `scm2` | read-clustered 1080-context rANS |
| SIGNAL (1) | `SCM3` | 1 | `387ca2e` 2026-12-27 | current | current | `scm3` | SCM2 predictor + context granularity |
| SIGNAL (1) | `SKAL` | 1 | `af43b30` 2026-12-26 | **legacy decode-only** | current | `skal` | legacy Kalman; never emitted by current encoder |
| FASTQ (2) | `FQZ1` | 1 | `af43b30` 2026-12-26 | current | current | `fqz1` | columnar rANS FASTQ (< 16 MiB blocks) |
| FASTQ (2) | `FQZ2` | 1 | `af43b30` 2026-12-26 | **legacy decode-only** | current | `fqz2` | legacy fq-compete |
| FASTQ (2) | `FQZ3` | 1 | `af43b30` 2026-12-26 | current | current | `fqz3` | hierarchical pruned order-7..10 fallback |
| FASTQ (2) | `FQZ4` | 1 | `af43b30` 2026-12-26 | **legacy decode-only** | current | `fqz4v1` | cm v1 |
| FASTQ (2) | `FQZ4` | 2 | `387ca2e` 2026-12-27 | current | current | `fqz4v2` | static rANS v2 (emitted >= 16 MiB) |
| FASTQ (2) | `FQZ5` | 1 | `387ca2e` 2026-12-27 | current | current | `fqz5` | high-coverage overlap/consensus; sequential |
| FASTQ (2) | `FQZR` | 1 | `387ca2e` 2026-12-27 | current | current | `fqzr` | reference-guided FASTQ; requires `--ref` |
| FASTQ_NN (12) | `FQZ6` | 1 | `f6dad5d` 2026-12-28 | **legacy decode-only** | current | `fqz6` | 87-feature R3MQ archive; embedded model; STORE chunks |
| FASTQ_NN (12) | `FQZ9` | 1 | `6823e28` 2026-12-28 | current | current | `fqz9` | 160-feature dim2n archive; embedded zstd model; STORE chunks; default writer |
| FASTQ_NN (12) | `FQZ9` | 2 | `954ced0` 2026-12-28 | current | current | `fqz9_v2` | chunked archive (`--random-access`/`--chunk-bases`/`--index`); record/range access; opt-in writer |
| FASTQ_NN (12) | `FQZ9` | 3 | Wave 15A 2027-01-02 | current | current | `fqz9_ref` | reference-relative archive (`--ref`/`--paf`; FRF1 reference SHA-256 + contig table; B10 sequence coder); decode requires `--ref`; sequential-only; opt-in writer |
| POD5 (4; container 1) | `P5MD` | 1 | `387ca2e` 2026-12-27 | current | current | `pod5_scm2`, `pod5_scm3`, `pod5_fb` | metadata block; native file header uses container codec 1 |
| POD5 (4; container 1) | `P5SG` | 1 | `387ca2e` 2026-12-27 | current | current | `pod5_scm2`, `pod5_scm3` | signal block (SCM2/SCM3) |
| POD5 (4; container 1) | `P5FB` | 1 | `387ca2e` 2026-12-27 | current | current | `pod5_fb` | fallback blob block |
| BAM (5) | `BAMZ` | 1 | `387ca2e` 2026-12-27 | current | current | `bam1` | BAMZ v1 rANS |
| BAM2 (7) | `BAMZ` | 2 | `387ca2e` 2026-12-27 | **legacy decode-only** | current | `bamz2`, `bamz2_ref` | BAMZ v2 learned quality model; `--ref` variant requires `--ref` |
| BAM2 (7) | `BAMZ` | 3 | `a50160a` 2026-12-28 | **legacy decode-only** | current | `bamz3`, `bamz3_ref` | BAMZ v3 learned quality model + MISC dedup; `--ref` variant requires `--ref` |
| BAM2 (7) | `BAMZ` | 4 | `30b814a` 2026-12-28 | **legacy decode-only** | current | `bamz4` | BAMZ v4 learned quality model + B4 global AUX/dedupe |
| BAM2 (7) | `BAMZ` | 5 | Wave 6B 2026-12-29 | **legacy decode-only** | current | `bamz5` | BAMZ v5 quality model v5 + LZMA global AUX + reference-aligned soft clips + v5 columnar META/NAMES/CIGAR/SEQ |
| BAM2 (7) | `BAMZ` | 6 | Wave 8C 2026-12-31 | current | current | `bamz v6 model size and cli roundtrip` | BAMZ v6 AUX_MM predict-from-SEQ (`MM6` section, cross-block primary prediction) + v5 quality model/AUX/columns |
| VCF (6) | `VCF1` | 1 | `387ca2e` 2026-12-27 | **legacy decode-only** | current | `vcf1` | VCF1 columnar adaptive range coder payload |
| VCF (6) | `VCF1` | 1 | `69cc5cf` 2026-12-28 | **legacy decode-only** | current | `vcf2` | VCF2 payload; same magic/version as VCF1, incompatible layout; decoder tries VCF2 then VCF1 |
| VCF (6) | `VCFR` | 1 | `387ca2e` 2026-12-27 | current | current | `vcfr` | zstd raw fallback |
| VCF (6) | `VCF3` | 1 | `4c1dd42` 2026-12-28 | **legacy decode-only** | current | `vcf3` | columnar adaptive range coder + named zstd/raw side streams (Wave 6C decode-only) |
| VCF (6) | `VCF4` | 1 | `3c459e0` 2026-12-29 | current | current | `vcf4` | columnar adaptive range coder, 8 persistent stream models, sparse-block reset, logistic QQ/POS mixers, raw/zstd-19/LZMA1 side streams, optional container-wide side table (Wave 12B append-only) |
| BED (10) | `BEDZ` | 1 | `69cc5cf` 2026-12-28 | **legacy decode-only** | current | `bedz1`, `bedz1_18` | BEDZ v1 columnar interval codec (BED6/BED18 fixtures) |
| BED (10) | `BEDZ` | 2 | `4c1dd42` 2026-12-28 | current | current | `bedz2` | BEDZ v2 rich models + derived rules |
| CRAM (11) | `CRAM` | 3 | `a50160a` 2026-12-28 | current | current | `cram3` | CRAM v3.1 stream; requires `--ref`; decodes to SAM; no CRAM v1/v2 payload ever shipped |
| FAST5 (8) | `F5Z2` | 2 | `bdf6bf3` 2026-12-28 | current | current | `fast5` | whole-file archive; STORE chunks of inner stream |
| FAST5 (8) | `F5Z3` | 3 | `bdf6bf3` 2026-12-28 | current | current | `fast5_sf` | SF variant with embedded model section; STORE chunks |
| SLOW5 (9) | `B5Z2` | 2 | `bdf6bf3` 2026-12-28 | current | current | `slow5` | whole-file archive; STORE chunks of inner stream; zstd-19 metadata section |
| SLOW5 (9) | `B5Z3` | 3 | `bdf6bf3` 2026-12-28 | current | current | `slow5_sf` | SF variant with embedded model section; STORE chunks; zstd-19 metadata section |
| SLOW5 (9) | `B5Z2` | 4 | Wave 15D 2027-01-02 | current | current | — (covered by `tests/slow5_meta_tests.blood`) | structured BLOW5 metadata codec (typed columns, format 1); emitted when smaller than zstd-19 metadata and all records are mode 0 with the slow5 binary schema; otherwise version 2 |
| SLOW5 (9) | `B5Z3` | 4 | Wave 15D 2027-01-02 | current | current | — (covered by `tests/slow5_meta_tests.blood`) | SF variant with embedded model section + structured BLOW5 metadata codec; otherwise version 3 |
| SIGNAL_SF (13) | `SF01` | 1 | `30b814a` 2026-12-28 | **legacy decode-only** | current | `sf2` | SF v2 ONTR block (28-byte header); model embedded |
| SIGNAL_SF (13) | `SF01` | 2 | `895401c` 2026-12-28 | current | current | `sf3` | SF v3 ONTR block (36-byte header with adapter fields); model embedded |
| SIGNAL_SF (13) | `SFMD` | 2 | `30b814a` 2026-12-28 | **legacy decode-only** | current | `sf2_pod5`, `sf2_pod5_fb` | SF v2 POD5 model block (24-byte header); contained in SF v2 POD5 fixtures |
| SIGNAL_SF (13) | `SFMD` | 3 | `895401c` 2026-12-28 | current | current | `sf3_pod5`, `sf3_pod5_fb` | SF v3 POD5 model block (32-byte header with adapter fields) |
| SIGNAL_SF (13) | `SFEB` | 1 | `895401c` 2026-12-28 | current | current | `sf3_pod5`, `sf3_pod5_fb` | SF v3 POD5 eb-table block (2304 B) |
| SIGNAL_SF (13) | `P5MD` | 1 | `30b814a` 2026-12-28 | current | current | `sf2_pod5_v1` | SF POD5 metadata block (raw; encoder fallback when zstd wrapper is not smaller) |
| SIGNAL_SF (13) | `P5MD` | 2 | `30b814a` 2026-12-28 | current | current | `sf2_pod5`, `sf2_pod5_fb`, `sf3_pod5`, `sf3_pod5_fb` | SF POD5 metadata block (zstd wrapper) |
| SIGNAL_SF (13) | `P5SG` | 1 | `30b814a` 2026-12-28 | current | current | `sf2_pod5`, `sf3_pod5_fb` | SF POD5 signal block v1; current fallback when v2 compression does not help |
| SIGNAL_SF (13) | `P5SG` | 2 | `895401c` 2026-12-28 | current | current | `sf3_pod5` | SF POD5 signal block v2 (zstd-19 compressed SFB1 header + streams) |
| SIGNAL_SF (13) | `P5FB` | 1 | `30b814a` 2026-12-28 | current | current | `sf2_pod5_fb`, `sf3_pod5_fb` | SF POD5 fallback blob block |

### Notes on specific formats

- **FQZ6/FQZ9 (codec 12)** are whole-file archives wrapped as `CODEC_STORE` chunks of the ONTZ
  container (mapping A). The archive magic is `FQZ6` (version 1) or `FQZ9` (version 1, 2, or 3).
  All embed their model; decode needs no external model file. FQZ6 is decode-only; the old
  external FQZ6 model files (`models/gm_h320c.bin`, `models/zymo_h320.bin`,
  `models/16s_h320.bin`) were removed in Wave 2G3 and are not needed to decode FQZ6 archives.
  FQZ9 v1 is the default current writer; FQZ9 v2 is the opt-in chunked/random-access writer;
  FQZ9 v3 is the opt-in reference-relative writer (`--ref <ref.fa> --paf <reads.paf>`; B10
  sequence coder + FRF1 reference SHA-256/contig metadata). v3 decode/verify/info --deep/
  index/get-* require the same reference FASTA (`--ref`, `.fai` auto-used if present) and
  v3 is sequential-only. Old readers reject v3 cleanly (`CodecError.BadVersion { version: 3 }`,
  `verify` `fastq-nn: bad_version`); v1/v2 archives and all no-`--ref` encoder outputs were
  unchanged through H2k-fix `55fbf510` (gm FQZ10 `76,418,655 B` sha256 `829aac1a…` identical
  between `846289b7…`, `e0f74baa…` and `55fbf510…`). Wave 15D extends the FQZ10/FQZ9 v1/v2/v3
  header section flags with a structured typed-column codec (flag bit 2) and a raw-zstd
  UUID-header fallback (flag bit 3), keeping the legacy tokenized codec (bit 1) decode-only;
  old readers reject the new flags cleanly (`CodecError.Invalid { reason: fastq header }`).
  FQZ10 no-ref container sizes therefore change from Wave 15D onward (gm `76,398,740 B`, zymo
  `153,543,279 B`, 16S see Wave 15D section); legacy tokenized fixtures remain byte-identical.
  The quality section stores its stream count T as a byte in the header (Wave 14A decoder accepts
  T=1..255; old readers accept T=1..16 only and reject T>16 cleanly with `CodecError.Invalid`).
  T<=16 uses the canonical contiguous read split and is byte-identical to pre-Wave-14A archives;
  T>16 uses a deterministic LPT split and is written only on Apple SME hosts with an eligible
  model and inputs >=262,144 bases / >=64 reads (default `--threads 4` -> T=128; `--threads 6+`
  -> T=192). Non-SME hosts, ineligible models and small inputs keep T=clamp(threads,1,16)
  (default 4 -> T=4), so old containers and legacy fixtures decode unchanged.
- **VCF1/VCF2 (codec 6)** share magic `VCF1` version 1 but have incompatible payload layouts.
  The current decoder tries the VCF2 decoder first and falls back to the VCF1 decoder. Both are
  decode-only; VCF4 (`VCF4` v1) is the current writer, VCF3 (`VCF3` v1) is decode-only legacy
  (Wave 6C), and `VCFR` v1 is the fallback.
- **VCF4 side-stream extension (Wave 12B)** is append-only inside `VCF4` version 1: side entry
  methods are 0 raw, 1 zstd-19, 2 LZMA1, 3 reserved (DNA-CM, never emitted), 4 container-wide
  slice; block flag `FLAG_GLOBAL_SIDES = 32` on block 0 inserts a `u32 gside_len` + gside table
  before the header. No payload version bump and no new magic. Current readers decode old and
  new VCF4 (legacy conformance 50/50: 16 legacy, 34 current, including `vcf4.ontz`); pre-Wave-12B
  readers reject new containers cleanly (`CodecError.Truncated` on block 0's gside prefix /
  `CodecError.Invalid` side method, exit 1). Current VCF4 sizes: GIAB 20,599,877 B, Tier1
  9,795,367 B, SUP 19,668,485 B (32 MiB blocks, 4T; decoded SHA-256 `de5edef1…` /
  `acb72e39…` / `787c06c9…`). Decoder caps: per-side raw <= 512 MiB, total global raw <= 1 GiB.
- **BEDZ v1/v2 (codec 10)** share magic `BEDZ` and distinguish by version byte 1/2. BEDZ v1 is
  decode-only; BEDZ v2 is current.
- **BAMZ v2/v3/v4/v5/v6 (codec 7)** share magic `BAMZ` and distinguish by version byte
  2/3/4/5/6. BAMZ v2/v3/v4/v5 are decode-only; BAMZ v6 is current. BAMZ v2/v3 blocks are
  self-contained; containers encoded with `--ref` require the same reference on decode.
  `B4` is internal BAMZ v4/v5/v6 framing, not an ONTZ payload magic. BAMZ v4/v5/v6
  multi-block containers decode standalone per block (Wave 5F + Wave 8E): block 0 carries
  the global AUX + cross-block dedup plan, and blocks > 0 resolve primary blocks via the
  dedup plan plus, for v6, transitive `MM6` kind-2 cross-block primary dependencies. Wave 8E
  fixed the v5 AUX delta self-append use-after-free and the missing dedup plan in the
  primary-block decode loop; the fix is decoder-only (encoder bytes unchanged). v5
  multi-block fixtures `tests/fixtures/bam2/legacy_v5_{gdedup,auxdup}.ontz` are covered by
  `tests/platform_v2_tests.blood`. Wave 14B changes only the BAMZ v6 writer default block size
  (6 MiB, `DEFAULT_BAM2_BLOCK = 6_291_456`; explicit `--block-size` is honored verbatim and
  `--profile max`/`archive` select 32 MiB) and the SME batch decode worker count; no payload
  version, B4 framing, model, or decoder acceptance rule changes. Old readers decode new 6 MiB
  containers and new readers decode old 32 MiB containers byte-exactly (see the Wave 14B
  section below).
- **POD5 native** files use container codec ID 1 (`SIGNAL`) with `P5MD`/`P5SG`/`P5FB` payloads;
  codec ID 4 is the logical POD5 codec/CLI alias and is registered in the registry, but the
  current writer emits container codec 1. `info` reports `format.name=pod5`,
  `format.container_codec_id=1`, and the payload magic/version explicitly.
- **CRAM (codec 11)** has only ever shipped payload magic `CRAM` version 3 (CRAM v3.1). The
  Wave 2G1 "CRAM v2" codec is a codec implementation version, not a payload version; there was
  never a CRAM v1 or v2 payload. Decode requires `--ref` and emits SAM.
- **FST2 (codec 1, `FST2` v1)** is a new append-only signal block payload added in Wave 8A
  (2026-12-30) for `--signal-mode fst2` / `--codec signal-fst2` (ONTR) and
  `--codec pod5 --signal-mode fst2` (POD5 P5SG inner blocks). It is independent of all existing
  signal magics: `SCM3`/`SFSH`/`SF`/`SDW1`/`SEDG`/`SLVL`/`SFST`/`SCM1`/`SCM2`/`SKAL` bytes and
  decoders are unchanged. Old readers reject FST2 blocks cleanly (`dec` exits 1 with
  `CodecError.BadMagic` and leaves no output; `verify` reports `bad_magic`; `info` lists the
  block as `magic=FST2 ver=1 access=unknown` without crashing).
- **SF (codec 13)** v3 payloads are `SF01` v2 (ONTR), `SFMD` v3 + `SFEB` v1 + `P5MD` v1/v2 +
  `P5SG` v2/v1 + `P5FB` v1 (POD5). The model is embedded in the bitstream. SF v2 payloads
  (`SF01` v1, `SFMD` v2) are decode-only; `P5SG` v1 remains a current writer fallback. The
  decoder also accepts the prototype SFMD v1 header, which never shipped in the root tree and
  has no fixture. Any future SF version must keep the v2/v3 decode paths and fixtures.
  SF containers are whole-file sequential: `verify`, `dec`, `recover`, and block-0
  `decode_into` work, while Wave 8E makes record/partial-block access fail cleanly (exit 1):
  `get-record`/`get-read`/`get-region` report `record access is not supported for signal-sf
  containers ...`, `get-block` `seq > 0` reports `signal-sf blocks > 0 are not
  standalone-decodable ...`, and `get-range` reports a range error rather than
  `CodecError.BadMagic`. FST2 (codec 1, `--codec signal-fst2` / `--signal-mode fst2`) is the
  block-based fast signal tier for workflows needing per-block random access.
- **FAST5/SLOW5 (codecs 8/9)** are whole-file archives wrapped as `CODEC_STORE` chunks. `F5Z2`/
  `B5Z2` are the default current formats; `F5Z3`/`B5Z3` are the SF variants with an embedded
  model section. `F5Z1`, `SLW5`, and `BLW5` never shipped in the root tree.

## Never-shipped / reserved magics

The following strings appear only in `experiments/redteam-wave4/` (red-team spec/registry and
reference helpers) as planned or reserved names; no root ONTZ payload ever emitted them and no
decoder accepts them: `SCM4`, `BAM3`, `VCF2` (as a magic; VCF2 payload uses magic `VCF1`),
`PQT1`, `F5Z1`, `SLW5`, `BLW5`, `CRM1`, `BED1`. `FQZ8` is an FQZ9 model file format (`FQ8M`),
not an ONTZ payload magic. `FQZ7` was an internal feature-set name in the FQZ9 coder, never a
payload magic.

## Adjacent formats (not ONTZ payloads)

- **ONTR v1** is the raw-read interchange input format (`ONTR` magic, version 1); it is not an
  ONTZ payload magic.
- **ONTC v1 / v2** is the corpus archive layer (`ONTC` magic, header version 1 added in
  `48ab869`; version 2 added in Wave 8D, 2026-12-31); it is an archive format, not an ONTZ
  payload. Its member `kind` bytes and outer `recipe` IDs are append-only archive metadata;
  Wave 7A (2026-12-30) adds member kind `6` (`bam-fastq`, `KIND_RECIPE_BAM_FASTQ`) and outer
  recipe `4` (`RECIPE_BAM_FASTQ`, `BFQ1` v1 recipe); Wave 7C (2026-12-30) adds member kind `7`
  (`cram-recipe`, `KIND_RECIPE_CRAM`) and outer recipe `5` (`RECIPE_CRAM`, `CRR1` v1 recipe);
  Wave 8D adds no member kind/recipe IDs (it adds block codec `2` `BLOCK_LZMA`, metadata codec
  `1` `META_LZMA` in header byte 6, and ONTC v2 compact metadata); Wave 12A (2027-01-01) adds
  block codec `3` `BLOCK_DNA_CM` (no new member kind/recipe/metadata codec IDs). See "ONTC
  archive member kinds and outer recipes" and "ONTC archive version 2" below.
- **PQT0 / PQTZ** are the Parquet-aware table interchange/archive formats (`PQT0` input, `PQTZ`
  version 1 standalone table archive). `enc --codec auto` routes `PQT0` to the table codec
  directly; `PQTZ` is not an ONTZ block payload magic.
- **OBLK / OIDX / B4** are container framing/index/internal BAMZ v4/v5/v6 framing, not payload magics.

### ONTC archive member kinds and outer recipes (append-only)

ONTC v1 archives follow the same append-only compatibility discipline as ONTZ payloads.
Member `kind` bytes and outer `recipe` IDs are allocated from the end; existing values and
their layouts are frozen, and readers must reject unknown kinds/recipes as unsupported (never
corrupt or crash).

| Field | Values | Notes |
|---|---|---|
| Member `kind` | `0` raw, `1` gzip recipe, `2` BGZF recipe, `3` ONTZ container, `4` ref (FASTA recipe), `5` FASTA recipe, `6` bam-fastq (Wave 7A, 2026-12-30), `7` cram-recipe (Wave 7C, 2026-12-30) | `kind_name(6)` = `bam-fastq`, `kind_name(7)` = `cram-recipe`; old readers print `kind=?` |
| Outer `recipe` | `0` none, `1` gzip, `2` BGZF, `3` FASTA, `4` bam-fastq (Wave 7A, 2026-12-30), `5` cram-recipe (Wave 7C, 2026-12-30) | `RECIPE_BAM_FASTQ = 4`, `RECIPE_CRAM = 5`; old readers print `recipe=4` / `recipe=5` |

- **bam-fastq (kind 6 / recipe 4)** stores a `BFQ1` v1 recipe (magic `BFQ1`, version 1) in
  member metadata and no content chunks (`content_codec=0`, `content_bytes=0`, `chunks=0`).
  Manifest column 3 (`ref_name`) names an earlier `ontz` BAM member whose decoded raw BAM is
  the source for SEQ/QUAL/header/plus lines. The recipe holds flags (bit 0 = implicit
  BAM-derived order), filter mask (default `0x900`), referenced member index, record count,
  reconstructed FASTQ length, optional explicit order array, per-field exception lists
  (header, SEQ, plus, QUAL), and extra records. The `demo_tumor.bam` + `samtools fastq -T '*'`
  pair uses the implicit form with zero exceptions (44 B). Extraction decodes the referenced
  BAM member (materializing its reference), verifies the decoded raw BAM SHA-256/size against
  the referenced member's `logical_sha256`/`logical_size`, reconstructs the FASTQ (matching
  `samtools fastq -T '*'`: skip `flag & 0x900`, `@qname` + SAM-formatted aux tags,
  reverse-complement/reverse on `flag & 0x10`, `+` plus line, htslib `=`→`!` and
  `qual[0] == 0xFF`→`'B'` edges), verifies the reconstructed FASTQ SHA-256/size against the
  member's `sha256`/`raw_size`, and writes it. `corpus range` rejects it with `Unsupported`
  (`range extraction not supported for this recipe`).
- **cram-recipe (kind 7 / recipe 5)** stores a `CRR1` v1 recipe in member metadata and no
  content chunks (`content_codec=0`, `content_bytes=0`, `chunks=0`). The recipe begins with a
  u32 LE BAM member index + magic `CRR1`, followed by the 26-byte CRAM file definition, the
  header container (container 0) verbatim, a container count, per data container `nrec` +
  compression-header/slice-header/core block bytes + per-external-block `cid` + 1-byte kind
  (0 raw, 1 libdeflate gzip level 1, 2 libdeflate gzip level 6, 3 htscodecs rANS Nx16 with the
  original 1-byte order byte), and the EOF container bytes. In `best` mode a CRAM input
  (magic `CRAM`) probes earlier `ontz` `bam2`/`bam` BGZF-recipe members: for each candidate the
  encoder extracts the recipe, rebuilds the CRAM from the BAM member + reference via
  `encode_slice_records`, and accepts the recipe only if the rebuilt bytes match the original
  SHA-256 and size; otherwise the CRAM is stored raw (kind 0) exactly as before. Extraction
  validates the referenced earlier BAM2 member, decodes its ONTZ container (materializing the
  reference once when BAM and CRAM share ref name + needed contigs), writes the recipe temp,
  rebuilds the CRAM in C, streams it to the output while hashing, and verifies SHA-256/logical
  SHA-256 and sizes against the member metadata; `corpus range` rejects it with `Unsupported`
  (`range extraction not supported for this recipe`). The rebuild assumes the original CRAM was
  encoded by htslib 1.25 with htscodecs 1.6.7 (rANS, vendored in `third_party/htscodecs/` under
  BSD/Public Domain with `LICENSE.md`) and libdeflate 1.27 (gzip levels 1/6); only raw/gzip/rANS
  Nx16 external block methods are supported, and other methods (bzip2/lzma/rANS 4x8/tok3/
  arithmetic), other encoder versions/settings, non-SAM-identical BAMs, or multi-contig CRAMs
  with cross-contig slices cause encode-time verification to fall back to raw (a few seconds of
  probe cost). Recipe size is ~0.4% of CRAM at scale (`demo_tumor` 465,311 B for a 110,193,369 B
  CRAM; 43,863 B zstd -19).
- **Old-reader behavior (pre-Wave-7A builds, e.g. main `ca259e0` build `41e595da…`):** an old
  reader parses the archive header and other members normally; `corpus info` prints the new
  member as `kind=? recipe=4` (exit 0), `corpus list` lists it (exit 0), `corpus extract` fails
  cleanly with exit 1 and `corpus: unsupported: unknown outer recipe` (a 0-byte output file is
  created), `corpus range` fails with `corpus: unsupported: range extraction not supported for
  this recipe` (exit 1), and `corpus verify` verifies earlier members and reports
  `FAIL tumor.fastq: unknown outer recipe` / `verify: FAIL (1 of 3 members)` (exit 1). No
  crash, no memory error, and the other members remain extractable. New readers keep decoding
  all existing kinds/recipes; `tests/corpus_tests.blood` (14 tests) covers BFQ1 round-trip,
  explicit order + field exceptions + extra records, malformed-recipe/bad-reference rejection,
  and CRAM recipe round-trip/fallback/malformed paths.
- **Old-reader behavior (pre-Wave-7C builds, e.g. Wave 7A build `1378263d…` or `f4d7613` build
  `61fd8238…`):** `corpus info` exit 0 printing `kind=? recipe=5`, `corpus list` exit 0,
  `corpus extract` exit 1 with `corpus: unsupported: unknown outer recipe` (0-byte output file
  created), `corpus range` exit 1 with `range extraction not supported for this recipe`, and
  `corpus verify` verifies earlier members then reports `FAIL <member>: unknown outer recipe` /
  `verify: FAIL (1 of 3 members)` (exit 1). No crash, no memory error; other members remain
  extractable, and new readers keep decoding old archives with CRAM stored raw.

### ONTC archive version 2 (Wave 8D, 2026-12-31)

- **Header (96 B):** magic `ONTC`; byte 4 = version (`1` or `2`); byte 5 = has_refs; byte 6 =
  metadata codec in v2 (`0` zstd, `1` LZMA; v1 has no metadata codec byte and always uses
  zstd); bytes 8..32 = min_chunk, max_chunk, block_size, n_members, n_refs, n_chunks,
  n_blocks; 40 meta_off, 48 meta_comp_len, 56 meta_raw_len, 64 data_off; 80 header CRC32C
  over bytes 0..80; 84 metadata CRC32C over the raw metadata. Unknown versions fail
  `corpus: invalid: bad version`; unknown metadata codecs fail `corpus: invalid: unknown
  metadata codec`.
- **Block table (unchanged, 24 B/entry):** u64 data offset, u32 comp_len, u32 raw_len, u8
  codec, 3 pad bytes, u32 raw CRC32C. Block codec IDs are append-only: `0` raw, `1` zstd, `2`
  LZMA (`BLOCK_LZMA`, Wave 8D), `3` DNA-CM (`BLOCK_DNA_CM`, Wave 12A), `4` DNA-CM2
  (`BLOCK_DNA_CM2`, Wave 15B). v2 `open_archive`
  validates raw_len 1..268,435,456, comp_len ≤ raw_len, block range inside `[96, meta_off)`,
  and codec ∈ {0,1,2,3,4}. The encoder always tries zstd-19 and stores it as `BLOCK_ZSTD` when
  smaller than raw; unless `--no-lzma`, it also tries LZMA when zstd-19 is <1% smaller than
  raw (`cn * 100 < raw_len * 99`) and keeps the smaller of the two (LZMA1 alone format,
  lc=3 lp=0 pb=2 fb=273 bt4 mc=0, dict = next power of two of raw_len clamped to [4 KiB,
  16 MiB], via vendored `third_party/lzma-sdk/` + `src/ffi/sf_lzma.c`); Wave 12A also tries
  DNA-CM unless `--no-dna-cm` when the block is a DNA candidate (no NUL bytes, ≥90% uppercase
  A/C/G/T, 64 B..256 MiB; `src/ffi/dnacm.c`; format: u64 LE raw_len + u32 LE non-ACGT run
  count + varint gap/len/byte mask runs + arithmetic-coded 2-bit-per-base context-mixing
  stream with embedded tables) and keeps it when strictly smaller than the current best; Wave
  15B uses codec `4` (same payload framing, B4 `cm_dna` model) for DNA candidates ≥1 MiB and
  keeps codec `3` for smaller candidates and for decoding old archives.
  `corpus create --no-lzma` restores zstd-19-only blocks; `corpus create --no-dna-cm` disables
  DNA-CM candidates (zstd-19/LZMA only). Wave 11C removed the earlier level-1 probe gate (it
  skipped zstd-19 on blocks whose zstd-1 ratio was ≥99%, leaving 28 slightly compressible raw
  blocks); no format, version, codec ID, or reader change from Wave 11C. Block CRC32C is
  checked for every codec on decode; malformed DNA-CM payloads or a decoded length mismatch
  fail `block dna-cm failed` (codec 3) or `block dna-cm2 failed` (codec 4), and a CRC mismatch
  fails `block crc mismatch`.
- **Metadata:** raw metadata = counts (n_members, n_refs, n_chunks, n_blocks), member records
  (path, kind, content_codec, outer_recipe, flags, raw/content/logical sizes, sha256,
  chunk_sha256, logical_sha256, chunk ids, recipe, codec_name, ref_name, needed contigs), ref
  records (unchanged), chunk table, block table. v2 changes: member chunk ids are zigzag-delta
  varints (delta from previous id, starting at 0; ids must be in `[0, n_chunks)`); the chunk
  table is a bare `n_chunks × u32 LE` raw-length array (v1: 32 B/entry = 16 B SHA-256 prefix,
  u32 raw_len, u32 block_id, u32 offset, u32 CRC32C); `chunk_block`/`chunk_off` are rebuilt at
  open by walking blocks in order and requiring chunk lengths to tile each block exactly (and
  n_chunks/n_blocks consistent); metadata is compressed with the smaller of zstd-19 and LZMA
  (choice in header byte 6); `meta_crc` is CRC32C of the raw metadata. Encode-time dedup still
  uses the 16-byte SHA-256 prefix in memory. v2 does not store or check per-chunk CRC32C;
  block CRC32C and the full member SHA-256/logical SHA-256 and sizes are still verified.
- **New append-only IDs:** block codec `2` (`BLOCK_LZMA`), metadata codec `1` (`META_LZMA`),
  header byte 6. No new member kind or outer recipe IDs (the SV-VCF4 routing uses existing
  kind 3 ONTZ container + outer recipe 2 BGZF + codec `vcf`).
- **Old-reader behavior:** pre-Wave-8D builds (e.g. `8494d77e…`) on a v2 archive `corpus
  info`, `list`, `verify`, `extract`, and `range` all exit 1 with `corpus: invalid: bad
  version`; `extract` creates no output file; no crash and no partial write. Pre-Wave-12A
  builds (e.g. `86315f12…`, Wave 11A) read v1 archives and v2 archives whose blocks use codecs
  `0..2` as before, but reject any archive containing a DNA-CM block (codec `3`) at open:
  `corpus info`, `list`, `verify`, `extract`, and `range` exit 1 with `corpus: invalid: bad
  block table entry`; no crash, no partial output (checked with the Wave 11A binary on a
  3-member DNA-CM archive). Pre-Wave-15B builds (e.g. `846289b7…`, H2j baseline) read codecs
  `0..3` as before but reject any archive containing a DNA-CM2 block (codec `4`) at open:
  `corpus info`, `list`, `verify`, `extract`, and `range` exit 1 with `corpus: invalid: bad
  block table entry`; no crash, no partial output. New readers read v1 archives (fixture
  `tests/fixtures/ontc/legacy_v1.ontc`, 17,750 B sha256
  `efeabddf58743fbecfbc7ee9b4f2316e8b5919ac5025060c78bcd8b292131881`: `archive: ONTC v1`,
  verify OK 2/2, range byte-identical to the old binary), v2 archives without DNA-CM blocks,
  and v2 archives with DNA-CM (codec 3) and DNA-CM2 (codec 4) blocks; `corpus info` prints
  `archive: ONTC v1` or `archive: ONTC v2`.
- **Range:** `corpus range` on ONTZ+BGZF members decodes the container and rebuilds only the
  requested BGZF blocks. VCF/BED decode in memory (container SHA-256 + size checked, codec
  in-memory decoder, decoded logical size checked); BAM/BAM2 use the temp-file decode path
  (container + reference materialization, whole-member decode; heavy for large BAMs). Other
  ONTZ members reject range (`corpus: unsupported: range extraction not supported for ONTZ
  members`); gzip, bam-fastq, and cram-recipe members reject range (`range extraction not
  supported for this recipe`).
- **Verification (Wave 8D):** new binary reads the v1 fixture and the old v1 archive; old
  binary `8494d77e…` on the v2 tiny archive (`b2cd755a…`) fails cleanly on all five commands;
  `tests/corpus_tests.blood` 17 tests (3 new: v2 LZMA blocks + v1 fixture, ONTZ+BGZF range,
  v2 bad-version/metadata-codec rejection); root suite 287/287.

## Verification

Run the legacy conformance suite after building `build/ontzip`:

```sh
python3 tools/legacy_conformance.py
blood test tests/legacy_compat_tests.blood
```

The manifest currently lists 50 fixtures (16 legacy decode-only, 34 current; `bamz5`, `bamz4` and `vcf3` are legacy decode-only on the Wave 8E build). The
conformance runner reads `tests/fixtures/legacy/manifest.json`, checks every fixture's
container and raw SHA-256, decodes at 1 and 4 threads (passing `--ref` when required), checks
`info` payload magic/version (or SF metadata), runs `verify`, and checks the registry
`codecs --json` status. It writes `docs/conformance/legacy_fixtures.json` and
`docs/conformance/legacy_fixtures.md`. The Blood test performs the same checks through the
platform API (`ontzip.platform.api.decode_file`) and registry `compat()`.

Final-build verification (2026-12-29, final integrated Wave 5 main `718cb91`, `build/ontzip`
10,209,715 B sha256 `dedfa4da…`; re-run in Wave 5 H2c; also verified on pre-5G build `2112a80`
`0cbad2c8…` and Wave 5G build `2ed84946…`): `python3 tools/legacy_conformance.py` passes
**48/48** (13 legacy, 35 current); `blood test tests/legacy_compat_tests.blood` passes 2/2.
Wave 6C (2026-12-29) moves VCF3 to legacy decode-only and adds `VCF4` current with golden
fixture `vcf4.ontz`; on the integrated Wave 6 build `python3 tools/legacy_conformance.py --bin
build/ontzip` passes **49/49** (15 legacy, 34 current; `bamz4` and `vcf3` legacy decode-only)
and `tests/legacy_compat_tests.blood` passes 2/2. Integrated Wave 6B + Wave 6C landing on
`a88e33e` (2026-12-29, measured on Blood v0.0.25): `build/ontzip` 11,547,859 B sha256 `712ef227…`,
`build/ontzip-linux` 11,660,592 B sha256 `0ef2c2fe…`, `blood test` 271/271, `selftest` 34/34,
legacy conformance 49/49. Earlier verified build (v1.0.0 release — Wave 9 H2g on `c420996`, 2026-12-31: Wave 9A FQZ10 C SMix2 kernel + transposed 128/64 split pipeline, Wave 9B BAMZ v6 SME decode two-worker batch policy, Wave 9C competitor baselines docs, Wave 9D Python API package, Wave 9E v1.0.0 release readiness, on Wave 8 H2f `00d814e`; Blood v0.0.28):
Current build (Wave 11+12 H2i on `main` `8e58609`, build base `6d85ab1`, 2027-01-01): `python3 tools/legacy_conformance.py --bin build/ontzip` passes **50/50** (16 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}` refreshed for `999bfd1d…`) on `build/ontzip` 11,666,019 B sha256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5` (`build/ontzip-linux` 12,048,096 B `cc915742…`; `blood test --timeout 120` 312/312; Linux run 53097702144; full conformance and red-team fresh on `999bfd1d…`, see `docs/REDTEAM_WAVE4.md` §13.14). The v1.0.1 tag and GitHub release are created by the Captain after the owner's go-ahead.
Earlier verified build (v1.0.1 candidate — Wave 10 H2h on `5b95cba`, 2027-01-01): `python3 tools/legacy_conformance.py --bin build/ontzip` passes **50/50** (16 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}` refreshed for `bf2b6537…`) on `build/ontzip` 11,533,043 B sha256 `bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432` (`build/ontzip-linux` 11,903,328 B `2cfa8746…`; `blood test --timeout 120` 304/304; Linux run 53068715636).
Earlier verified build (v1.0.0 release — Wave 9 H2g on `c420996`, 2026-12-31): `python3 tools/legacy_conformance.py --bin build/ontzip` passes **50/50** (16 legacy, 34 current; refreshed for `79bc926c…`) on `build/ontzip` 11,466,707 B sha256 `79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`; `build/ontzip-linux` 11,817,248 B sha256 `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`; `blood check` ok, `blood lint` 0 findings (1 advice), `blood test --timeout 120` **300/300**, `selftest` 34/34, `make linux` ok; docs/conformance refreshed for `79bc926c…` (68 experiments / 129 entries / 25 corpora, 0 failures, 31 skipped; red-team 0 serious). Previous build (Wave 8 H2f final verification on `00d814e`, 2026-12-31, build base main `caa61a3` + H2f fix `f201204` = Wave 8A2 FST2 C decode kernel + Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28):
`python3 tools/legacy_conformance.py --bin build/ontzip` passes **50/50** (16 legacy, 34 current; refreshed for `fd59bc10…`) on `build/ontzip` 11,416,851 B sha256 `fd59bc10c94a525dec5eeaaa291aaa54a49bce8cc8bf351cdabd0930ead345fc`; `build/ontzip-linux` 11,782,048 B sha256 `095e280108643e3a70650e719a918e4dc78c049b384b5bcc96b9d1894457dc1e`; `blood check` ok, `blood lint` 0 findings (1 advice), `blood test --timeout 120` **299/299**, `selftest` 34/34, `make linux` ok; docs/conformance refreshed for `fd59bc10…`. Previous build Wave 8E BAM2 multi-block random-access fix + SF clean errors, 2026-12-31, base main `5d81d69` = Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28):
`python3 tools/legacy_conformance.py --bin build/ontzip` passes **50/50** (16 legacy, 34 current) on `build/ontzip` 11,400,195 B sha256 `03aa3705426a8d2cdaed9deaea3fd185d94fa5df9d8185a20fc6bc4324d6bc31`; `build/ontzip-linux` 11,767,904 B sha256 `b987c0286a6f7bde936ff0d1deb30cd78eb32cd1116213eafd60b6edecdd1feb`; `blood check` ok, `blood lint` 0 findings (1 advice), `blood test --timeout 120` **298/298** (288 + 4 Wave 8F ONTC + 6 Wave 8E; 41.11 s real / 141.16 s user / 5.93 s sys), `selftest` 34/34, `make linux` ok; docs/conformance refreshed for `03aa3705…`. Previous build (Wave 8F ONTC metadata OOB bounds checks for D26, 2026-12-31, base main `8090544` = Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28): `python3 tools/legacy_conformance.py --bin build/ontzip` passes **50/50** (16 legacy, 34 current; refreshed for `efd16408…`) on `build/ontzip` 11,400,195 B sha256 `efd16408cebbcbd145ea090cd476869b64ad370133da761f0333be3b41137d12`; `build/ontzip-linux` 11,768,160 B sha256 `0cea52fc3a243cf0807c20b7242ab75ddd465603c8395d94b9a95906835e3ccd`; `blood check` ok, `blood lint` 0 findings (1 advice), `blood test --timeout 120` 292/292, `selftest` 34/34, `make linux` ok. Previous build (Wave 8C BAMZ v6, 2026-12-31, base main `eb79ec7` = Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28):
`python3 tools/legacy_conformance.py --bin build/ontzip` passes **50/50** (16 legacy, 34 current; new `bamz5` fixture) on `build/ontzip` 11,400,195 B sha256 `be044e7e89d7cceb`; `build/ontzip-linux` 11,763,872 B sha256 `4905e9157dd3121f`; `blood check` ok, `blood lint` 0 findings (1 advice), `blood test --timeout 120` 288/288, `selftest` 34/34. Previous build (Wave 8D ONTC v3 headroom pass, 2026-12-31, base main `b97b2d1` +
Wave 8D): `python3 tools/legacy_conformance.py --bin build/ontzip` passes 49/49 (15 legacy,
34 current) on `build/ontzip` 11,400,179 B sha256 `6da6bf75343573af…`; `build/ontzip-linux`
11,751,072 B sha256 `44de8539faf6c343…`; `blood check` ok, `blood lint` 0 findings (1 advice),
`blood test --timeout 120` 287/287, `selftest` 34/34, `make linux` ok; ONTC v2
archives added (see "ONTC archive version 2"); new binary reads the v1 fixture and old v1
archives; old binary `8494d77e…` fails cleanly (`corpus: invalid: bad version`, exit 1) on v2
archives.
Previous build (Wave 7C H2e final verification on main `428fc7e` =
Blood v0.0.28 upgrade on base main `ec03fac`; H2e commit rebased onto `b9e9c2f` = Wave 8R docs on `6379e87` code):
`python3 tools/legacy_conformance.py --bin build/ontzip` passes **49/49** (15 legacy, 34
current; ONTC kind/recipe IDs are archive metadata, not ONTZ payload magics, so no new legacy
fixture) on `build/ontzip` 11,333,923 B sha256 `8494d77e…`; `build/ontzip-linux` 11,699,040 B
sha256 `65082148…` on `428fc7e` (on rebased `6379e87` the macOS build is byte-identical
`8494d77e…` and `build/ontzip-linux` is 11,700,128 B sha256 `b2883590…`);
`docs/conformance/legacy_fixtures.{json,md}` refreshed for `8494d77e…` (updated_at
2026-12-31T00:03:37Z); `blood check` ok, `blood lint` 0 findings (1 advice), `blood test
--timeout 120` 276/276, `selftest` 34/34; `blood rewrite --to 0.0.28 --from 0.0.26` reports 0
files would change; encoder outputs are byte-identical to the v0.0.26 build of the same tree
(28/28 A/B fixture/codec cases + ONTC tiny archive + corpus encodes). Full conformance matrix
fresh on `8494d77e…`: 64 experiments / 125 entries / 25 corpora, 0 failures, 0 probe failures,
14 skipped, every entry `build_sha256=8494d77e…`, 34/34 key-size checks match; all red-team
suites fresh on `8494d77e…`: 0 serious findings (corrupt 15 codecs / 27,437 cases; fuzz 20
targets / 1,768 cases; stream 21/21; cross_version 47/47; platform 32/32 with the new ONTC
kind 7 `ontc_cram_recipe` probe; audit 39 probes, 38 ok / 1 info / 0 defects). Wave 7C
(2026-12-30, main `13f6794` + ONTC cross-member CRAM recipe, measured on Blood v0.0.26):
`python3 tools/legacy_conformance.py --bin build/ontzip` passes 49/49 (15 legacy, 34 current)
on `build/ontzip` 11,583,107 B sha256 `3eba740b…`; `build/ontzip-linux` 11,681,008 B sha256
`d3791f60…`; `blood test --timeout 120` 276/276, `selftest` 34/34; superseded by H2e above.
Wave 6 H2d build (Blood v0.0.26, 2026-12-30, main `f4d7613` = Wave 6 + Wave 7A):
`python3 tools/legacy_conformance.py --bin build/ontzip` passes 49/49 (15 legacy, 34 current)
on `build/ontzip` 11,515,395 B sha256 `1378263d…`; `build/ontzip-linux` 11,572,696 B sha256
`019cbbab…`; `blood test --timeout 120` 274/274, `selftest` 34/34; conformance 125/125 entries
and red-team 0 serious fresh on `1378263d…` (Wave 6 H2d). Previous build (Blood v0.0.26
upgrade on `88c67fb`): `build/ontzip` 11,482,227 B sha256 `30f2587b…`, `build/ontzip-linux`
11,528,344 B sha256 `a0bd169e…`, `blood test` 272/272. The final-build benchmark provenance
table is in [BENCHMARKS.md](BENCHMARKS.md#final-build-provenance).

## Adding a new payload format or version

1. Allocate a new codec ID (append-only) or a new payload magic/version under an existing codec
   ID; never reuse an existing magic/version for different bytes.
2. Add the `CodecDef`/`MagicDef` entry to `src/platform/registry.blood` with lifecycle status,
   random-access class, and notes.
3. Keep decode paths for all older versions; add a legacy decoder module if the layout is
   incompatible.
4. Add a golden fixture under `tests/fixtures/legacy/` with container and raw SHA-256 values,
   source commit, `legacy`/`decode_only` flags, and `expected_compat`; update
   `tests/legacy_compat_tests.blood` and run `tools/legacy_conformance.py`.
5. Update this matrix and the pointers in `README.md`, `docs/SPEC.md`, `docs/USAGE.md`,
   `docs/PLATFORM.md`, `docs/ARCHITECTURE.md`, and `docs/BENCHMARKS.md`.
6. Worked example (Wave 8A, 2026-12-30): `FST2` v1 was appended under existing codec ID 1
   (`SIGNAL`) with a new magic only; no existing magic/version/ID changed, no legacy fixture was
   added because the payload is current (not legacy), and old-reader rejection is covered by
   `tests/signal_fst2_tests.blood` plus an explicit old-binary check in the Wave 8A report.
7. ONTC archive member `kind` and outer `recipe` IDs follow the same append-only rule: allocate
   new IDs from the end, keep decode paths for existing values, reject unknown kinds/recipes
   with `Unsupported` (clean failure, no crash), add corpus tests, and document old-reader
   behavior here. The Wave 7A `bam-fastq` kind 6 / recipe 4 (`BFQ1` v1) and Wave 7C
   `cram-recipe` kind 7 / recipe 5 (`CRR1` v1) are the worked examples.


## Wave 8F — ONTC metadata OOB bounds checks (D26 fix) (2026-12-31)

Base `origin/main` `8090544` (Wave 8C BAMZ v6 + Wave 8D ONTC v2 + Wave 8A FST2 + Wave 7C H2e + Wave 8R; Blood v0.0.28). Fixes H2e finding **D26**: crafted ONTC metadata with out-of-bounds length fields and recomputed header/metadata CRCs trapped `bounds_check` in `open_archive` (exit 101).

`src/corpus/archive.blood` now bounds-checks every ONTC v1/v2 metadata length and count field before allocation/indexing (`meta_need`, `take_u16/u32/u64/take_str/take_hash32`, hardened 5-byte/35-bit `take_varint`, header `meta_off`/`meta_comp_len`/`meta_raw_len` caps and overflow guards, version-specific chunk-id count/varint/range checks, ref member index/contig ranges, v1/v2 chunk-table and block-table lengths, block entry validation, member chunk-sum/content-size checks); `src/corpus/extract.blood`, `src/corpus/util.blood`, and `src/corpus/fastq_bam.blood` add bounds checks for recipe/range paths (gzip/BGZF/FASTA/BFQ/ONTZ+BGZF/BAM-FASTQ), incremental `read_exact_at`, and capped preallocations. Crafted OOB metadata with recomputed CRCs returns clean `CorpusError.Invalid` (CLI exit 1, e.g. `corpus: invalid: metadata truncated: recipe`) with no trap; valid archives' bytes and extraction output are unchanged (v1 fixture verify OK 2/2; 4-member v2 tiny archive 3,013 B `1bbb0bf7…` deterministic).

**Tests and gates.** `tests/corpus_tests.blood` adds 4 tests (v2 tiny archive + metadata OOB; kind 6 BFQ1 recipe OOB; kind 7 CRR1/gzip/BGZF/ONTZ+BGZF range recipe OOB; legacy v1 fixture OOB) and `ontc_cram_recipe` platform probe now crafts ONTC v1/v2 metadata OOB cases (`oob=74` all clean fail). `blood check` ok; `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice in `src/cram/cram.blood:113`); `blood test --timeout 120` **292/292** (4 new ONTC regression tests); `blood build -o build/ontzip` -> **11,400,195 B** sha256 `efd16408cebbcbd145ea090cd476869b64ad370133da761f0333be3b41137d12`; `./build/ontzip selftest` **34/34**; `python3 tools/legacy_conformance.py --bin build/ontzip` **50/50** (16 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}` refreshed for `efd16408…`); `make linux` -> **11,768,160 B** static x86-64 ELF sha256 `0cea52fc3a243cf0807c20b7242ab75ddd465603c8395d94b9a95906835e3ccd`. Red-team suites refreshed on `efd16408…` (counts in `docs/REDTEAM_WAVE4.md` §13.9): `serious_total=0`. H2e repro script `ontc_metadata_oob_repro.py` is v1-only (pre-Wave-8D layout/zstd); it reproduced exit 101 on `c1a2d3e` and exit 1 on the fix, but cannot parse v2 LZMA metadata on `8090544` — v2-aware probe and v1 fixture tests cover both layouts. The 16-member Wave 7C archive is not present on disk (not re-verified; ONTC writer bytes unchanged).

## Wave 11C — ONTC block-codec probe fix (2027-01-01)

Base `origin/main` `8e2f4d8` (Wave 11A + Wave 11D; Blood v0.0.28). `src/corpus/archive.blood`
`compress_block` now always tries zstd-19 and stores `BLOCK_ZSTD` when smaller than raw;
LZMA is tried only when zstd-19 is <1% smaller than raw (`cn * 100 < raw_len * 99`). The old
zstd-1 probe gate skipped zstd-19/LZMA on all 182 raw blocks; 28 blocks where zstd-19 saves
386,938 B now store as zstd. Full 16-member archive: **1,588,165,398 B** sha256
`ad907ab89da3f28dcfda144346a8e964dd2f6d968fa11eb9aa7ed5610419968a` vs baseline **1,588,552,216 B** `41e44ef4…` = **−386,818 B** (blocks
−386,938 B; metadata +120 B from block-table codec/comp_len/data_off changes). **No format or compatibility
change:** ONTC v2 header, block table, metadata layout, codec IDs (`0` raw, `1` zstd, `2`
LZMA), and member kinds/recipes are unchanged; `BLOCK_ZSTD = 1` was already supported by
pre-Wave-11C v2 readers, so old binaries read new archives and new binaries read old archives
(legacy v1 fixture verify OK 2/2; legacy conformance 50/50). Gates: `blood check` ok; `blood
lint` 0 findings (1 pre-existing advice); `blood test --timeout 120` **307/307** (306 + new
probe regression test); `selftest` 34/34; Python 46/46; `make lib-test` 13/13; `make linux`
ok (`build/ontzip-linux` 11,921,120 B `7a65e53d…`). Verification of the new archive:
`verify_new16.py` OK (30/30 zstd blocks decompressed + CRC32C match; 28 raw→zstd blocks match zstd-19 sizes; all 184 other blocks unchanged; metadata raw differs only in block table: 28 codec bytes + comp_len/data_off fields; header offsets consistent); affected members 7, 8, 9, 10, 11, 13, 14 extracted streaming to SHA-256 matching `corpus info`; old binary `86315f12…` info rc=0 and member 11 extraction SHA-256 match; `corpus info` rc=0. Brotli/LZMA tuning/zstd22/metadata/control experiments are recorded in
`docs/EXPERIMENTS.md` and `docs/BENCHMARKS.md` Wave 11C; full conformance matrix, red-team
refresh, and full 16-member `corpus verify` were not re-run for Wave 11C.

## Wave 12A — ONTC DNA-CM block codec (`BLOCK_DNA_CM = 3`) (2027-01-01)

Base `origin/main` `6066931` (Wave 11B on Wave 12B `0ab177c` on Wave 11C `7c402ac` on Wave
11A/11D `8e2f4d8`; Blood v0.0.28). Adds ONTC v2 block codec `3` (`BLOCK_DNA_CM`,
`src/ffi/dnacm.c`) for DNA/FASTA blocks, a port of the verified `dnacm3` context-mixing
prototype. Block codec IDs are append-only: `0` raw, `1` zstd, `2` LZMA, `3` DNA-CM; no new
ONTC version, header field, metadata codec, member kind, outer recipe, or ONTZ payload
magic/version was added. `open_archive` accepts codec `3`; older readers reject archives with
DNA-CM blocks at open with `corpus: invalid: bad block table entry` (exit 1, no partial
output; checked with the Wave 11A binary `86315f12…` on a 3-member DNA-CM archive and on the
full 16-member DNA-CM archive). Archives without DNA-CM blocks keep the Wave 11C zstd-19/LZMA
selection, and `corpus create --no-dna-cm` reproduces it. Encoder selection is smallest-of
zstd-19/LZMA/DNA-CM on candidate blocks (no NUL bytes, ≥90% uppercase A/C/G/T, 64 B..256 MiB);
decoder validates the DNA-CM payload header/mask runs strictly before the CRC32C check
(`block dna-cm failed` / `block crc mismatch`). Full format description in `docs/SPEC.md`
"ONTC DNA-CM block codec (Wave 12A)"; measurements in `docs/BENCHMARKS.md` and
`docs/EXPERIMENTS.md` Wave 12A.

## Wave 15B — ONTC DNA-CM2 block codec (`BLOCK_DNA_CM2 = 4`) (2027-01-02)

Base `27519fc` (Wave 15A FQZ9 v3 reference-relative fastq-nn on Wave 13+14 H2j final verification on `b2fbcf1`; Blood v0.0.28); landed on `main` `1fb261e` (`84b3046` merged onto Wave 15A H2k `161ed44`). Author measurements in `docs/BENCHMARKS.md`/`docs/EXPERIMENTS.md` were taken on the pre-rebase Wave 15B build `ae025b14…` (codec code unchanged); H2k independently verified the combined final build `ff280bc8…` (gates 322/322, full conformance matrix 70/135 with all container sizes identical to Wave 15A/H2j, red-team `serious_total=0`, 16-member archive re-created 1,583,780,097 B `f06553d5…` verify OK 16/16, old 15A binary `55fbf510…` clean rejection, new binary decodes baseline H2j codec-3 archive byte-exactly, Linux Actions run 53266818886, QUICKSTART 67/67; see `docs/RESULTS.md` Wave 15B H2k).
Adds ONTC v2 block codec `4` (`BLOCK_DNA_CM2`, `src/ffi/dnacm.c`) for DNA/FASTA candidate
blocks ≥1 MiB (`DNA_CM2_MIN_BLOCK = 1_048_576`), a port of the B4 `cm_dna` context-mixing
model (mask-aware skipnon, three logistic mixers, two APM/SSE stages, `hbits24` hashed states,
16/24-mer verified match model). Block codec IDs are append-only: `0` raw, `1` zstd, `2`
LZMA, `3` DNA-CM, `4` DNA-CM2; no new ONTC version, header field, metadata codec, member
kind, outer recipe, or ONTZ payload magic/version was added. `open_archive` accepts codec ≤ 4;
codec 3 remains decoded for old archives and is still selected for DNA candidates <1 MiB.
Encoder selection remains smallest-of raw/zstd-19/LZMA/DNA-CM on candidate blocks (no NUL
bytes, ≥90% uppercase A/C/G/T, 64 B..256 MiB); `--no-dna-cm` disables both codecs. Decoder
validates codec-4 payload header/mask runs strictly before the CRC32C check (`block dna-cm2
failed` / `block crc mismatch`). Old readers (H2j baseline `846289b7…`, codec ≤3) reject
codec-4 archives at open with `corpus: invalid: bad block table entry` (exit 1, no partial
output; checked on 2-member, single-block and 16-member archives, and on the 15A binary
`55fbf510…`); new readers read codecs
0–4 and decode old codec-3 archives byte-exactly (2-member and 16-member archives). Format
description in `docs/SPEC.md` "ONTC DNA-CM2 block codec (Wave 15B)"; measurements in
`docs/BENCHMARKS.md` and `docs/EXPERIMENTS.md` Wave 15B.

## Wave 14B — BAMZ v6 default block size (2027-01-01)

Wave 14B changes only the BAMZ v6 writer default block size and the SME batch decode worker
count; no ONTZ container framing, payload magic/version, B4 framing, model, codec ID, or
decoder acceptance rule changes. The ONTZ v1 file header's `block_size` field is per-container
and accepts 1024..67,108,864; `BlockSize.check` and the `block_size + 4 MiB` raw-length bound
for record-aligned blocks are unchanged.

- **Writer default:** `DEFAULT_BAM2_BLOCK = 6_291_456` (6 MiB) replaces the historical 32 MiB
  effective default for `--codec bam2` when `--block-size` is omitted and no profile is
  selected. Explicit `--block-size` values are honored verbatim (`--block-size 32M` reproduces
  pre-Wave-14B containers byte-for-byte; `--block-size 8M` stays 8 MiB); `--profile
  max`/`archive` explicitly select 32 MiB. BAMZ v1 (`--codec bam`), VCF4, and BEDZ defaults are
  unchanged. ONTC BAM2 members follow the 6 MiB default unless `--codec-block-size` is given.
- **Old readers:** `999bfd1d…` (and the pre-Wave-14B product tree) decode the new 6 MiB BAMZ v6
  containers byte-exactly (tumor 12M 4T (188.54 s, decoded SHA match); tumor 6M 4T (140.95 s, decoded SHA match); tumor 6M 12T (172.81 s, decoded SHA match); tumor 4M 12T (140.00 s, decoded SHA match); normal 6M 12T (142.66 s, decoded SHA match); demo 6M 12T (123.06 s, decoded SHA match); plus the new default `sample.bam2.ontz` (`4af67696…`, 6,291,456 header) -> raw sample BAM `606ca21c…`.); the ONTZ container block-size validation and
  BAM2 decoder are unchanged. ONTC archives written with 6 MiB BAM2 members remain readable by
  old readers that support DNA-CM blocks (old reader `999bfd1d…` `corpus info` rc=0 on the new 16-member archive and `corpus extract demo.bam --threads 12` output 69,977,139 B sha256 `c48afe5d…` = source in 224.93 s real / 1,447.44 user / 4.49 sys / 1,258,668,032 B RSS).
- **New readers:** decode historical 32 MiB BAMZ v6 containers byte-exactly
  (tumor 32M 4T 338.38 s / 12T 321.91 s; normal 32M 4T 210.15 s / 12T 211.42 s; demo 32M 4T 188.88 s / 12T 166.41 s — all decoded SHA-256 values match the raw BAMs; plus new binary decodes old `sample32.bam2.ontz` (`e1cd24d3…`) and legacy BAMZ v2–v5 fixtures (legacy conformance 50/50).), including legacy BAMZ v2–v5 fixtures (legacy conformance 50/50).
- **Determinism / verification:** encodes are byte-identical for any `--threads` value; all
  decoded streams match the raw BAM SHA-256 (`a1258890…` / `656f95f8…` / `cdb6ed56…`);
  multi-block default containers pass `verify`, `index build`, `get-block`, `get-record`,
  `get-region`, and `bam2sam` checks (raw slice 7,238,564 B SHA-256 `8cbf89a4…` (173 records, header 931 B); default no-flag encode -> 1,599,247 B `8fb8629d…`, header block_size 6,291,456, 2 blocks; `dec` byte-exact (True); `verify` rc=0 blocks 2 ok 2 failed 0; `bam2sam` byte-identical to `samtools view -h --no-PG` (`7ede26dc…`); index 173 records / 2 blocks; `get-block` concat 7,238,564 B match=True; `get-record` 4/4 byte-exact match=True; `get-region` chr20:17350000-17358000 -> 6,698,010 B (6,698,010 expected), byte-exact overlap selection match=True.).


## Wave 15A (FQZ9 v3 reference-relative fastq-nn)

- **New payload version:** `FQZ9` v3 (codec 12, append-only; v1/v2 unchanged) is emitted only
  by `enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>` (minimap2 ONT PAF with `cs:Z:`
  short tags, `-x map-ont -c --cs=short --secondary=no`). v3 stores the reference FASTA
  SHA-256 and contig table (FRF1) and uses the B10 range-coded reference-relative sequence
  section plus the FQZ10 quality section/model; decode requires the reference FASTA and
  verifies the contig table then full-file SHA-256. Sequential-only (`--random-access`/
  `--chunk-bases` rejected with `--ref`); `--index` builds a full-decode `.oidx`.
- **Encode verification (H2k D1/D2 fix):** `fqz_ref_enc_seq` takes `ref_path`/`fai_path`,
  loads/hashes the reference once (FRF1 + sequence in one call), and verifies every PAF
  `cs:Z:` match run and mismatch reference base against the actual reference; stale/false
  match runs, wrong `*<ref>` bases, and identical-base mismatches (`*AA`/`*aa`) fail cleanly
  with `invalid: fastq-nn reference alignment PAF`, exit 1, no output file, and no
  range-coder hang. Valid-PAF archives are byte-identical to `e0f74baa…` on the synthetic
  fixture corpus.
- **Compatibility:** old binaries `846289b7…` reject v3 cleanly (`CodecError.BadVersion {
  version: 3 }`, no output file; `verify` reports `fastq-nn: bad_version`; `info --deep`
  reports `payloads_verified=false` with 0 records/bases). Old binaries reject `--ref` with
  fastq-nn and do not know `--paf`. No-`--ref` FQZ10 containers are byte-identical to the
  previous build (gm `76,418,655 B` sha256 `829aac1a…`). `dec`, `verify`, `info --deep`,
  `index build`, `get-record`, `get-read`, and `get-range` on v3 without `--ref` fail cleanly
  (`invalid: fastq-nn reference required` or a non-zero exit with no output file).
- **Measured (GRCh38 no-alt `.fna` 3,144,230,986 B sha256 `9cce8b92…`, 195 contigs):**
  gm24631 **54,253,769 B** (7 blocks, 3.5285 b/base, -29.01% vs FQZ10 `76,418,655 B`,
  decoded SHA-256 `417e1b94…` = source; encode 31.71 s / decode 31.88 s at 4T, RSS
  644,513,792 / 652,558,336 B); hg002 **4,146,680 B** (1 block, 6.1847 b/base, decoded
  SHA-256 `03a16671…` = source; encode 8.49 s / decode 8.56 s, RSS 211,386,368 /
  181,141,504 B). Sequence, quality, and model sections are byte-identical to B10's
  `gm24631.b10` / `hg002.b10`; FQZ5 header mode (gm, flags=0) and zstd-19 raw-header fallback
  (hg002, flags=1) are both exercised.
- **Tests:** `tests/fastq_ref_nn_tests.blood` (4 tests: round-trip both header modes + `.fai`
  decode; error/corruption paths; CLI/API/info/verify/index/get-record/get-range + option
  validation; false PAF match/mismatch validation including `*AA`/`*aa` and reference-N).
  Red-team platform probe `fqz9_v3_paf` added to `experiments/redteam-wave4/tools/platform_test.py`.
  H2k independent verification on the fixed build `55fbf510…`: `blood check` ok,
  `blood lint` 0 findings (1 pre-existing advice), `blood test` **321/321** effectively (318
  passed + 3 timeouts at `--timeout 120`, 240 s for the SME test, host load 30–37; the 3
  timeouts — pre-existing Wave 14A SME batch test at 240 s and two `platform v2 bam2 real
  multi-block random access` tests at 120 s — all pass standalone at higher timeouts: SME
  561 s at load 31–53, bam2 63 s and 24 s; 0 assertion failures), `selftest` 34/34, legacy
  conformance **50/50** (refreshed for `55fbf510…`), Python 46/46, `make lib-test` 13/13
  (`build/libontzip.dylib` 10,285,676 B `981be663…`, `build/libontzip.a` 15,119,360 B
  `4d973b51…`, `include/libontzip.h` 12,370 B `b4d57643…` unchanged), `make linux` ok
  (`build/ontzip-linux` 12,128,800 B `5b7ac610…`). Full conformance matrix and red-team
  suites were re-run on `55fbf510…` in H2k (see `docs/RESULTS.md` Wave 15A H2k and
  `docs/REDTEAM_WAVE4.md` §13.17).

## Wave 15D (structured FASTQ header codec + structured BLOW5 metadata)

- **New header-section flags (FQZ10/FQZ9 v1/v2/v3):** bit 0 all-plus, bit 1 legacy tokenized
  (decode-only), bit 2 structured typed-column, bit 3 raw-zstd UUID-header fallback; exactly
  one of bits 1/2/3 is set. Old readers reject unknown flag bits cleanly (`CodecError.Invalid
  { reason: fastq header }` for no-ref FQZ10; `fastq-nn header` on v3); new readers decode all
  four layouts. Encoders keep the smaller of structured/tokenized (ties keep tokenized,
  preserving legacy fixtures byte-identically), fall back to raw-zstd only for UUID-headered
  lines, and reject non-UUID headers (`fastq-nn header`). FQZ9 v3 mode 0 uses the same header
  section; v3 mode 1 (legacy zstd raw header) remains for non-UUID headers.
- **New BLOW5 inner version:** B5Z2/B5Z3 version 4 (same magics, 80-byte header layout) carries
  structured typed-column metadata (format 1) in the meta section instead of a zstd frame;
  `meta_raw_len` still equals the uncompressed mode-framed metadata length. Emitted only when
  every record is mode 0 and matches the slow5 binary schema (lowercase 36-char UUID rid,
  constant read_group, canonical decimal channel, prefix 82/suffix 30+ch_len) and the
  structured blob is strictly smaller than `zstd_best2(12,19)` of `meta_raw`; otherwise
  version 2 (B5Z2) / 3 (B5Z3) is written byte-identically. Readers accept versions 2/3/4 for
  both magics; decoder rebuilds `meta_raw` byte-exactly and rejects corruption cleanly.
  Registry adds `B5Z2` v4 and `B5Z3` v4 MagicDefs.
- **Compatibility evidence:** old binary `846289b7…` rejects new hg002/gm FQZ10 containers
  (`dec` rc 1 `ontzip: codec error: CodecError.Invalid { reason: fastq header }`, no output)
  and the new UHR B5Z2 v4 container (`dec` rc 1 `ontzip: codec error: CodecError.Invalid {
  reason: Unknown frame descriptor }` no output; `verify` `ok: false inner decode failed`,
  79 blocks 79 ok 1 failed; `info` rc 0). New binary decodes old B5Z2 v2 UHR baseline
  (655,761,223 B `7c58537a…`) byte-exactly to `bce9ba28…` (71.9 s). Legacy conformance
  **50/50** (16 legacy, 34 current; all container bytes identical, only fixture build
  sha/size/timestamp fields refreshed for `36f29713…`).
- **Measured (build `36f29713…`, 11,931,395 B; 4T):** FQZ10 no-ref hg002 10,782,077 →
  **4,930,925 B** (container `4a2abe82…`, decoded `03a16671…` = source; header 8,299 B flags 9
  raw-zstd); gm default (SME T=128) 76,418,655 → **76,398,740 B** (−19,915 B, container
  `3388a7a9…`, header 85,923 B flags 5 structured, decoded `417e1b94…` = source); zymo
  155,010,632 → **153,543,279 B** (−1,467,353 B, container `5b1a8619…`, header 3,819,032 B
  flags 5, decoded `4fb5bda6…` = source); 16S 270,171,281 → **269,986,436 B** (−184,845 B,
  container `d4bf00d4…`, header 5,628,342 B flags 5, decoded `d8ea3349…` = source); v2 gm
  77,933,887 → **77,919,792 B** (−14,095 B, container `92f50c0c…`, decoded `417e1b94…` =
  source). Canonical non-SME (`ONTZIP_SME=0`) derived values: gm 76,397,192 B, zymo
  153,541,720 B, 16S 269,984,876 B, v2 gm 77,919,792 B. UHR BLOW5 B5Z2 655,761,223 →
  **655,480,870 B** (−280,353 B; container `cd018f27…`; inner version 4, 79 blocks, hdr 1,969
  / hdr_comp 1,017, meta_raw 2,372,611 / meta_comp 587,080 vs 867,433 zstd; decoded
  `bce9ba28…` = source; enc 564.1 s, dec 88.3 s); UHR B5Z3 644,903,446 → **644,623,093 B**
  (−280,353 B; container `0100f14a…`; decoded `bce9ba28…` = source; enc 1,220.526 s real / 1,426.07 s user / 12.88 s sys / 1,218,379,776 B RSS at host load 18–60).
- **Tests/gates:** `tests/slow5_meta_tests.blood` 2/2 (structured meta validation/fallback,
  B5Z2 v4 container/stream/index, B5Z3 v4 CLI file/stream/info/verify); `fastq_cons_tests` +
  `fastq_ref_nn_tests` 13/13 (structured header roundtrip v5 exceptions, plus line, raw-zstd
  heterogeneous fallback, v3 heterogeneous UUID headers); `blood check` ok; `blood lint` 0
  findings (1 pre-existing `swappable_str_params` advice); `blood test --timeout 120`
  **328/328** passed on the combined final build (0 failures, 0 skipped, 0 timeouts, 92 s at
  host load 2.7–5.8; the SME batch test passed within 120 s); `selftest` 34/34; legacy
  conformance **50/50** (refreshed for `36f29713…`); Python 46/46; `make lib-test` 13/13;
  `make linux` ok. H2k independently verified the combined final build: full conformance
  matrix 70 experiments / 135 entries / 25 corpora, 0 failures, 0 skipped, 2,011/2,011
  edge-case checks, 72/72 extra checks, every entry `build_sha256=36f29713…`, all 135 Wave
  15B entries present with identical decoded SHA-256 and only 12 container sizes reduced — 4 FQZ10 no-ref, 2 UHR BLOW5, 6 fastq-cons 1t/4t from the shared structured header section; other 123 containers byte-identical; full
  red-team suites `serious_total=0` (platform 43/43 probe results with new
  `fqz10_structured` and `blow5_meta_v4` probes, audit 47 ok / 1 info); H2k full conformance
  also showed the shared structured header section shrinks `fastq-cons` (FQZ5) containers (gm
  81,856,090 → 81,837,569 B, 16s 304,824,907 → 304,722,400 B, zymo 168,120,059 → 166,825,140 B;
  decoded SHA-256 unchanged; only 12 containers changed across the matrix); 16-member archive
  re-created (−666,517 B vs the Wave 15B archive `f06553d5…`, −1,031,574 B vs the H2j archive `d3d94ace…`; verify OK 16/16; plasmid_basecalls routing unchanged `fastq-cons`); Linux Actions run 53282123462; see
  `docs/RESULTS.md` Wave 15D H2k and `docs/REDTEAM_WAVE4.md` §13.19.
