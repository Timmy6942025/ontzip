# ONTZ Usage

Current build (Wave 15D H2k final verification on `main` `c4fa0a4` = structured FASTQ header codec (FQZ10/FQZ9 header flags bit 2 typed-column, bit 3 raw-zstd UUID-header fallback) + structured BLOW5 metadata (B5Z2/B5Z3 inner version 4) (`e7b0d4c` merged onto Wave 15B H2k `9b1933f`) on Wave 15B ONTC DNA-CM2 block codec `BLOCK_DNA_CM2 = 4` (`84b3046` merged onto Wave 15A H2k `161ed44`) on Wave 15A FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28): `build/ontzip` **11,931,395 B** sha256 `36f2971395984dd69923bf89773ddffb3e762b020ce139ae5e174db5d0138237`, `build/ontzip-linux` **12,276,832 B** static x86-64 ELF sha256 `0fdccaf2ab829de85d5ffd9db3f94d6e555a625c7796a6b2666c15ede82e3271`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **328/328** (0 failures, 0 skipped, 0 timeouts, 92 s, host load 2.7–5.8; 328 tests = 322 Wave 15B + 6 Wave 15D), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `36f29713…`), Python **46/46** (3.090 s; 25 skipped without pod5 corpus), `make lib-test` 13/13 (`build/libontzip.dylib` 10,467,404 B `1f9c13fb…`, `build/libontzip.a` 15,462,400 B `8c3152e9…`), `make linux` ok. Adds FQZ9/FQZ10 header-section flags bit 2 structured typed-column (legacy tokenized bit 1 decode-only) and bit 3 raw-zstd UUID-header fallback: FQZ10 no-ref now encodes heterogeneous UUID-headered FASTQ (hg002 10,782,077 → 4,930,925 B), sizes gm 76,418,655 → **76,398,740 B** (−19,915 B), zymo 155,010,632 → **153,543,279 B** (−1,467,353 B), 16S 270,171,281 → **269,986,436 B** (−184,845 B), v2 gm 77,933,887 → **77,919,792 B** (−14,095 B); FQZ9 v3 mode 0 uses the same header section. Adds structured BLOW5 metadata (B5Z2/B5Z3 inner version 4, typed-column format 1, emitted only when strictly smaller than `zstd_best2(12,19)` of `meta_raw`, else version 2/3 byte-identically): UHR B5Z2 655,761,223 → **655,480,870 B** (−280,353 B), UHR B5Z3 644,903,446 → **644,623,093 B** (−280,353 B). 16-member archive re-created on the combined build: **1,583,113,580 B** sha256 `dd90b38b1cfef6217117cce8a44263426776c2a1c323907141c86157f0fe8995` (174,254 chunks, 211 blocks: 150 raw, 33 zstd, 0 LZMA, 28 DNA-CM2; −666,517 B (−0.0421%) vs Wave 15B H2k 1,583,780,097 B `f06553d5…`, −1,031,574 B (−0.0651%) vs baseline 1,584,145,154 B `d3d94ace…`); verify OK 16/16; plasmid_basecalls routing unchanged (`fastq-cons`); old binaries reject new payload formats cleanly (`fastq header` / `Unknown frame descriptor`), new binary decodes old 15B and baseline H2j archives byte-exactly. Full conformance matrix fresh on `36f29713…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T09:54:01Z–2027-01-02T12:21:06Z, merged 2027-01-02T12:34:47Z, host load 1.9–8.0 at window boundaries, spikes to 17–51 during concurrent archive/range checks, load-confounded): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=36f29713…`; all 135 Wave 15B entries present with identical decoded SHA-256, and only 12 container sizes reduced — the four FQZ10 no-ref entries (gm 76,418,655 → 76,398,740 B, zymo 155,010,632 → 153,543,279 B, 16S 270,171,281 → 269,986,436 B, v2 gm 77,933,887 → 77,919,792 B), the two UHR BLOW5 entries (B5Z3 644,903,446 → 644,623,093 B, B5Z2 655,761,223 → 655,480,870 B), and the six fastq-cons 1t/4t entries from the same shared structured header section (gm 81,856,090 → 81,837,569 B, 16s 304,824,907 → 304,722,400 B, zymo 168,120,059 → 166,825,140 B); all other 123 containers byte-identical, all 135 decoded SHA-256 values identical to Wave 15B H2k; see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `36f29713…` (2027-01-02T09:38:33Z–2027-01-02T09:47:46Z, 553 s, host load 1.6–2.9; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **43/43** probe results (41 Wave 15B probes + new `fqz10_structured` and `blow5_meta_v4` probes: 34 + 27 crafted mutations → 61 clean_fail / 0 accepted / 0 crash, flag bits 2/3 and v3 structured, B5Z2/B5Z3 v4 metadata, v2 fallback byte-identical 4/4, old-15B-binary rejection, old tokenized/v2/v3 archive decode), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.19). x86-64 Linux runtime verified on GitHub Actions run 53282123462 (head `de7f521d`, asset sha256 `0fdccaf2…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 63.3 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A/15B/15D changes).

Earlier build (Wave 15B H2k final verification on `main` `1fb261e` = ONTC DNA-CM2 block codec `BLOCK_DNA_CM2 = 4` (`84b3046` merged onto Wave 15A H2k `161ed44`) on Wave 15A FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28): `build/ontzip` **11,782,275 B** sha256 `ff280bc80a7b5d3647b9e5174e55ab88f2c9c853855f7f5bfa9adf92f8a571f3`, `build/ontzip-linux` **12,141,856 B** static x86-64 ELF sha256 `ea16cc2beeb3727cb610a5c8d1552a4fb8852d33c0eea9cb7bb7eeba5b5f5a59`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **322/322** (0 failures, 0 timeouts, 86 s, host load 2.5–4.9; 322 tests = 317 base + 4 Wave 15A + 1 Wave 15B), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `ff280bc8…`), Python **46/46** (3.114 s; 25 skipped without pod5 corpus), `make lib-test` 13/13 (`build/libontzip.dylib` 10,285,676 B `35453c8a…`, `build/libontzip.a` 15,133,896 B `4d89b63d…`), `make linux` ok. Adds append-only ONTC v2 block codec `BLOCK_DNA_CM2 = 4` (`src/ffi/dnacm.c`) for DNA/FASTA candidate blocks ≥1 MiB (`DNA_CM2_MIN_BLOCK = 1_048_576`), a port of the B4 `cm_dna` context-mixing model (mask-aware skipnon, 3 logistic mixers, 2 APM/SSE stages, `hbits24`, 16/24-mer verified match model) with `DNA2_MAX_INFLIGHT = 2` (pthread gate; ~1.75 GB for two 873 MB model instances); codec 3 retained for <1 MiB candidates and old archives; old readers reject codec 4 cleanly (`corpus: invalid: bad block table entry`). 28 DNA blocks 50,827,639 → **50,462,587 B** (−365,052 B, −0.7182%), 1.737034 → 1.724558 bits/ACGT, all 28 smaller; 2-member FASTA archive 50,856,226 → **50,491,347 B** (−364,879 B, −0.7175%). 16-member archive re-created on the combined build: **1,583,780,097 B** sha256 `f06553d51c8909e81eb6616a64ce6fda468a4059391ecf5c9a19a2cdeb565d1b` (16 members, 3 refs, 174,436 chunks, 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM2; `blocks_comp` 1,583,246,506 B, metadata raw 1,958,481 / comp 533,495 B; −365,057 B vs baseline 1,584,145,154 B `d3d94ace…` = −365,052 B DNA blocks + −5 B metadata comp; 184 non-DNA block payloads byte-identical, metadata prefix before block table identical; create 910.34 s real / 3,472.54 user / 11.56 sys, max RSS 4,182,261,760 B; verify OK 16/16 768.80 s / 2,557.40 user / 5.87 sys, max RSS 3,253,960,704 B; old 15A binary `55fbf510…` rejects it cleanly; new binary decodes the baseline H2j codec-3 archive byte-exactly). Block-layout trade-off measured (single-block persistence rejected: 5.55×/4.05× create wall, 7.8× range latency, ~1 GB/stream RSS); default stays 8 MiB per-block codec 4. Full conformance matrix fresh on `ff280bc8…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T06:01:24Z–2027-01-02T09:01:05Z, merged 2027-01-02T09:13:32Z, host load 2.7–59 (2.67 at start, 2.81 at end; brief 59 spike at 08:16 from concurrent host activity, typical 3–20)): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=ff280bc8…`; all 135 Wave 15A/H2j entries present with identical decoded SHA-256 and identical container sizes (Wave 15B changes only ONTC block-codec selection for DNA blocks ≥1 MiB; conformance fixtures use no large ONTC DNA blocks); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `ff280bc8…` (2027-01-02T06:50:32Z–2027-01-02T07:02:56Z, 744 s, host load 4.8–8.3; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **41/41** probe results (40 Wave 15A probes + new `ontc_dna_cm2` probe: mixed codec-4/codec-3 archive, pure codec-4, small codec-3, `--no-dna-cm`, 7 valid ranges, 43 crafted payload/metadata/truncation mutations → 38 clean_fail / 5 accepted_valid / 0 mixed / 0 silent corruption, old-15A-binary rejection, old codec-3 archive decode/creation), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.18). x86-64 Linux runtime verified on GitHub Actions run 53266818886 (head `9cb42cd`, asset sha256 `ea16cc2b…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 53.5 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A/15B changes).

Earlier build (Wave 15A H2k final verification on `main` `27519fc` = FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28): `build/ontzip` **11,765,619 B** sha256 `55fbf510e275a1bf88653fcc3a290c2bf6b5155476c9e9bb4747475ec9c0ba36`, `build/ontzip-linux` **12,128,800 B** static x86-64 ELF sha256 `5b7ac6100e0726183ff3a015a7243d6f878bd148bcb3e802ab9b35ae6c7dd628`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test` **321/321** effectively (318 passed + 3 timeouts at `--timeout 120`, 240 s for the SME test, host load 30–37; the 3 timeouts — SME at 240 s and two `platform v2 bam2 real multi-block random access` tests at 120 s — all pass standalone at higher timeouts: SME 561 s at load 31–53, bam2 63 s and 24 s; 0 assertion failures), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `55fbf510…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,285,676 B `981be663…`, `build/libontzip.a` 15,119,360 B `4d973b51…`), `make linux` ok. Full conformance matrix fresh on `55fbf510…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T02:11:28Z–2027-01-02T05:26:50Z, merged 2027-01-02T05:39:17Z, host load 2.5–113 (peak from the concurrent 8T/4T conformance decoders; the device was offline 02:38–02:49 and 03:06–03:36, pausing the run)): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=55fbf510…`; all 135 H2j entries present with identical decoded SHA-256 and identical container sizes (no default changes; FQZ9 v3 is opt-in via `--ref`/`--paf`); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `55fbf510…` (2027-01-02T01:44:58Z–2027-01-02T02:09:54Z, 1,496 s, host load 11–52; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **41/41** (40 previous + new `fqz9_v3_paf` probe with 46 checks: good round-trip/verify/info/index/get-record/get-range, bad/false/stale PAF and `*AA`/`*aa`, wrong/missing reference SHA/contig/length, container and archive mutations, flag rejections, old-binary rejection), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.17). GRCh38 no-alt real-data verification (`GCA_000001405.15_GRCh38_no_alt_analysis_set.fna.gz` 872,949,833 B sha256 `fb4243eb…` → `.fna` 3,144,230,986 B sha256 `9cce8b92…`, 195 contigs; minimap2 2.31-r1302 `-x map-ont -t 4 -c --cs=short --secondary=no`; host load 12–52): gm24631 v3 **54,253,769 B** (7 blocks, 3.5285 b/base, -29.01% vs FQZ10 76,418,655 B; enc 71.69 s / dec 68.71 s, RSS 638,140,416 / 652,017,664 B) and hg002 v3 **4,146,680 B** (1 block, 6.1847 b/base; enc 13.74 s / dec 20.18 s, RSS 210,862,080 / 181,207,040 B), decoded SHA-256 = sources (`417e1b94…` / `03a16671…`), `verify` rc 0, `info --deep --ref` `payloads_verified=true`, `index build` 3,886 records, `get-record 100` / `get-range 1000000 4096` byte-exact; missing/wrong reference rejected cleanly (`reference required`/`reference open`/`SHA-256 mismatch`/`contig table mismatch`, rc 1, no output), old binary `846289b7…` rejects v3 (`BadVersion { version: 3 }`, no output; `verify` `bad_version`; `info --deep` `payloads_verified=false`), no-ref FQZ10 gm **76,418,655 B** `829aac1a…` byte-identical on old and new binaries. x86-64 Linux runtime verified on GitHub Actions run 53255358105 (head `66aa903`, asset sha256 `5b7ac610…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 56.0 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A changes).

Earlier build (Wave 13+14 H2j final verification on `main` `b2fbcf1` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-01, Blood v0.0.28): `build/ontzip` **11,699,123 B** sha256 `846289b729788c7bd3bd551674852a62136b9c55204fed88bad6128104c350a6`, `build/ontzip-linux` **12,054,816 B** static x86-64 ELF sha256 `3b53e1e7cbbe81cee62d8e4af1e9c807d792b35d9b00bc794ae59f85c6f9ada3`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **317/317**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `846289b7…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`), `make linux` ok. Full conformance matrix fresh on `846289b7…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T12:18:57Z–14:36:14Z, merged 14:48:17Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=846289b7…`; all 135 H2i entries present with identical decoded SHA-256 and exactly the 15 expected container-size changes (12 `integrated-cli-bam2-*` entries: tumor +123,217 B, normal +89,867 B, demo +81,585 B; 3 `integrated-cli-fastq-nn-*` entries: gm +1,548 B, zymo +1,559 B, 16S +1,560 B) plus updated `expected_bytes`; see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `846289b7…` (2027-01-01T12:18:57Z–12:49:54Z, 1,857 s, host load 85–200 from sibling threads; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 40/40 (38 previous + new `fqz10_sme_batch`, `bamz6_default_block`), audit 48 probes 47 ok / 1 info / 0 defects (46 previous + new `bam2_default_block_size`, `fqz10_sme_roundtrip`; the two H2i `info` probes `help_no_dna_cm` and `corpus_range_overflow` are now `ok`; only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.16). Combined 16-member ONTC archive on the final tree **1,584,145,154 B** sha256 `d3d94ace3c9eea359dabf966dde0be81394705db385debe96ab174220523455d` (16 members, 3 refs, 174,436 chunks, 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM; create 1,983.18 s real / 3,950.88 user / 35.22 sys, max RSS 3,239,575,552 B; delta vs H2i archive 1,583,848,593 B `90715720…` = +296,561 B from the 6 MiB BAMZ and T=128 FQZ10 defaults). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **1,251.63 s real / 2,739.04 user / 23.03 sys, max RSS 2,240,888,832 B** (13:58:29Z→14:19:21Z). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 34.74 s real / 119.08 user / 1.11 sys / 1,468,661,760 B RSS at `--threads 12` and 111.04 s / 109.27 / 0.93 / 393,527,296 B at `--threads 1`; `chr20.fna` (65,518,244 B) 8.62 s / 30.64 / 0.35 / 1,466,531,840 B at 12T and 29.35 s / 28.80 / 0.26 / 393,969,664 B at 1T; SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12/12) and full extracts of all 4 routed members are byte-identical to source (0.23–1.10 s per range, 4.59–10.72 s full extracts); full extracts of the 3 BAM members stream to SHA-256 = source (`demo.bam` 180.33 s, `demo_normal.bam` 123.41 s, `demo_tumor.bam` 181.59 s at 12T). BAM partial ranges (Wave 13A path): 8/8 byte-identical vs source slices (23.27–56.74 s for non-empty ranges, 0.17 s for empty/clamp; load 7–17), bad requests fail cleanly rc=1–2. Old reader `999bfd1d…` reads the archive (`corpus info` rc=0), extracts the 6 MiB BAM2 `demo.bam` member byte-exactly (69,977,139 B `c48afe5d…` = source, 256.33 s at 12T), and rejects the new FQZ10 T=192 zymo member cleanly (rc=1 `corpus: invalid: decode failed ... fastq-nn quality decode`); Wave 13A/14A readers also read `corpus info` rc=0. Feature verification on `846289b7…`: Wave 13A `corpus range` overflow → rc=2 `corpus: range overflow: offset + length exceeds u64`; `--help` lists `--no-dna-cm`/`--no-lzma`/`--threads`; BAM2 random-access slice `demo_tumor.bam` chr20:17350000-17360000 (raw BAM 7,238,414 B `d2e8bb65…`, 173 records) encodes to 1,817,130 B `6c726949…` (block_size 6,291,456) and decode, `bam2sam`, `get-block` 0+1 concat, `get-record` 4/4 and `get-region` (158 records, 6,698,010 B, `7e2980ea…`) are byte-exact. FQZ10 (Wave 14A): gm default T=128 **76,418,655 B** `829aac1a…` (10 blocks), `ONTZIP_SME=0` 76,417,107 B `30bbdffc…`, `ONTZIP_SME_T=16` 76,417,259 B `928feab1…` byte-identical to canonical T=16, decoded `417e1b94…` = source; zymo with model 155,010,632 B `548bb553…` (19 blocks, T=128), decoded `4fb5bda6…`; 16S with model 270,171,281 B `dc859bd0…` (33 blocks, T=128), decoded `d8ea3349…`; old T=4 containers decode byte-exact on old and new readers, new T=128/T=192 containers are rejected cleanly by the old reader. BAMZ v6 (Wave 14B): tumor 91,593,234 B `dbe4c1b1…` (62 blocks), normal 41,653,647 B `ae0403d0…` (27), demo 30,208,111 B `944a257a…` (21), decoded SHA-256 = raw BAMs (`a1258890…`, `656f95f8…`, `cdb6ed56…`); explicit `--block-size 32M` reproduces tumor 91,470,017 B `edb4dbbc…` and demo 30,126,526 B `5e95373f…`; old binary `999bfd1d…` decodes new 6 MiB containers byte-exactly and the new binary decodes old 32 MiB containers byte-exactly (H2j timings are load-confounded; use the low-load Wave 14B numbers). VCF4 re-measured: GIAB **20,599,877 B** `47738bb6…`, Tier1 **9,795,367 B** `486b74d6…`, SUP **19,668,485 B** `26cb077f…`, decoded SHA-256 = sources. x86-64 Linux runtime verified on GitHub Actions run 53137245545 (head `9b0c78a`, asset sha256 `3b53e1e7…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 57.6 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2j (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B changes).

Earlier build (Wave 14B BAMZ v6 6 MiB default + SME batch worker policy on `main` `3e25cad`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,699,123 B** sha256 `846289b7…`, `build/ontzip-linux` **12,054,816 B** static x86-64 ELF sha256 `3b53e1e7…`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **317/317**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `846289b7…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`), `make linux` ok.

Earlier build (Wave 14A FQZ10 SME batch-16 quality MLP path on `main` `8a3ae9e` = Wave 13A fixes on `b87af1e` = Wave 13C v1.0.1 release notes/changelog on H2i-verified `8e58609`; 2027-01-01, Blood v0.0.28): `build/ontzip` **11,699,123 B** sha256 `6e616b398ee7885fc76a3be1c245ed90b64faab9ddc513f5b4a4cac5974d9670`, `build/ontzip-linux` **12,054,688 B** static x86-64 ELF sha256 `afb330709a038a47cea6b77aad50e007891b37d641d9a2a5f283ec356efe8e54`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **316/316** (314 + 2 new Wave 14A tests; 313/316 without the pod5 corpus hardlink), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `6e616b39…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,219,436 B `84a60708…`, `build/libontzip.a` 15,013,008 B `871d82cd…`, `include/libontzip.h` 12,370 B `b4d57643…`), `make linux` ok. Wave 14A adds the runtime-detected Apple SME batch-16 quality MLP path to FQZ10 (`--codec fastq-nn`): on SME hosts with eligible models and inputs >=262,144 bases / >=64 reads, default `--threads 4` uses T=128 streams (8 workers) and `--threads 6+` T=192 (12 workers), with deterministic LPT read assignment for T>16; non-SME hosts/ineligible models/small inputs keep canonical T=clamp(threads,1,16) and byte-identical old containers. Measured on gm24631_271.fastq.gz (measurement build `9fc32514…`, fastq-nn sources identical to final `6e616b39…`, which reproduced the containers byte-identically): encode 137.07 -> 43.71 s (3.19x wall, 2.49x user CPU) and decode 124.14 -> 44.87 s (2.77x wall, 2.64x user CPU) at T=128, +1,548 B (+0.0020%) container growth (76,417,107 -> 76,418,655 B `829aac1a…`; T=192 76,419,465 B `b1000b66…`); zymo 155,010,632 B `548bb553…` (+1,559 B), 16S 270,171,281 B `dc859bd0…` (+1,560 B); decoded SHA-256 equals raw on all three; old T<=16 archives decode unchanged and old readers reject T>16 cleanly (`CodecError.Invalid`); FQZ9 v2 unchanged (gm v2 77,933,887 B `c94f1bb6…`); `tools/conformance.py` expected_bytes updated for SME-host T=128; full conformance matrix/red-team not re-run; see `docs/BENCHMARKS.md` §Wave 14A, `docs/RESULTS.md`, `docs/EXPERIMENTS.md`.

Earlier build (Wave 13A fixes for the Wave 11+12 H2i observations on `main` `b87af1e` = Wave 13C v1.0.1 release notes/changelog on H2i-verified `8e58609`; product tree same as `8e58609`, 2027-01-01, Blood v0.0.28: `corpus range` offset+length u64 overflow clean usage error; top-level `--help` lists `--no-lzma`/`--no-dna-cm`; BAM/BAM2 ONTC range skips the reference build for empty/zero-raw ranges and parallelizes in-memory reference block decode in 4-block windows with `corpus range --threads N`): `build/ontzip` **11,666,019 B** sha256 `e426ce814cfb318d52eb2e99bc10bbd2cd9a728a9b589c718da71a709dc97782`, `build/ontzip-linux` **12,051,488 B** static x86-64 ELF sha256 `ddc42d69f30072822ba1d44fe69a5e875a2df92928ba33aed8bf470985cdc036`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **314/314**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `e426ce81…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`, `include/libontzip.h` 12,370 B `b4d57643…`), `make linux` ok. Red-team suites fresh on `e426ce81…` (2027-01-01T08:30:57Z–08:39:06Z, 489.4 s; `serious_total=0`): corrupt 16/16 codecs / **28,616 cases** (28,566 `clean_fail`, 50 `accepted_invalid` bam2), fuzz 21/21 targets / **1,856 cases** (1,280 file: 808 `accepted_invalid` / 472 `clean_fail`; 576 payload `clean_fail`), stream 22/22, cross_version 47/47 (21 legacy), platform 38/38 (`ontc_bam_range` `archives=2 crafted=66 clean_fail=55 accepted_valid=49 bad_requests=20 bad_clean_fail=20`), audit 46 probes 45 ok / 1 info / 0 defects (only `auto_tiny_fastq` info; `help_no_dna_cm` ok; `corpus_range_overflow` ok clean_fail rc=2); see `docs/REDTEAM_WAVE4.md` §13.15. BAM/BAM2 ONTC range on the 4-member `small.ontc` archive (122,688,585 B `8fc6ec03…`; baseline `999bfd1d…` → Wave 13A `e426ce81…` default 4T): demo empty 105.62 s → **0.21 s** (RSS 804.9 MB → 37.0 MB), demo clamp 103.79 s → **0.21 s** (RSS 804.9 MB → 37.1 MB), demo b3 194.30 s → **76.10 s** (RSS 804.9 MB → 1,934.8 MB), normal b0 144.10 s → **112.38 s** (RSS 517.8 MB → 1,565.7 MB), all outputs byte-exact vs source slices; see `docs/PLATFORM.md` §35.

Earlier build (Wave 11+12 H2i final verification on `main` `8e58609`, build base `6d85ab1` = Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8` / Wave 10 H2h `3ecd996`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,666,019 B** sha256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`, `build/ontzip-linux` **12,048,096 B** static x86-64 ELF sha256 `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`), `make linux` ok. Full conformance matrix fresh on `999bfd1d…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T05:44:21Z–07:36:30Z, merged 07:36:57Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped (explicit `--experiment` selection of the 70 runnable experiments; the 31 non-runnable discovery entries H2h listed as skipped are not part of this run), **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=999bfd1d…`; all 129 H2h entries present with identical decoded SHA-256 and only the 9 VCF4 size changes (3 experiments × GIAB/SUP/Tier1) plus 6 added `integrated-cli-bam2-1t`/`integrated-cli-bam2-ref-1t` entries (3 bam corpora each; +102 edge checks, +6 extra checks); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `999bfd1d…` (2027-01-01T06:10:13Z–06:26:18Z, 965 s; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 38/38 (35 previous + new `ontc_dna_cm`, `vcf4_side_streams`, `ontc_bam_range`), audit 46 probes 43 ok / 3 info / 0 defects (2 new observations: top-level `--help` omits `--no-dna-cm`/`--no-lzma`; pre-existing `corpus range` offset+length u64 overflow trap at `src/corpus/cli.blood:220`, not fixed; see `docs/REDTEAM_WAVE4.md` §13.14). Combined 16-member ONTC archive on the final tree **1,583,848,593 B** sha256 `90715720e24c6bc036662fd60197c5bf6e7963d46b719add320da00a62ef4444` (16 members, 3 refs, 174,194 chunks, 212 blocks: 153 raw, 31 zstd, 0 LZMA, 28 DNA-CM; create 1,393.82 s real / 4,313.63 user / 17.50 sys, max RSS 4,540,497,920 B; delta vs Wave 12A archive 1,585,502,696 B `19d4e285…` = −1,654,103 B; vs Wave 11B baseline 1,588,552,216 B `41e44ef4…` = −4,703,623 B). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **2,362.71 s real / 5,452.64 s user / 14.91 s sys, max RSS 2,366,062,592 B** (06:07:41Z→06:47:04Z, load 15.62→26.92). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 41.08 s real / 132.69 user / 0.75 sys / 1,463,517,184 B RSS at `--threads 12` (load 21.79→22.59) and 113.41 s / 113.08 / 0.25 / 394,100,736 B at `--threads 1` (load 22.59→11.15); `chr20.fna` (65,518,244 B) 11.31 s / 35.36 / 0.48 / 1,466,499,072 B at 12T (load 11.15→11.70) and 29.57 s / 29.43 / 0.09 / 393,428,992 B at 1T (load 11.70→10.78); SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12 cases, load 10-24): all 12 byte-exact vs the original source file slice (4×64 KiB main ranges + 0+100 + 50,000,000+131072 + tail clamps 868 / 38,211 / 48,955 B + empty range 0 B `e3b0c442…` + 0+100); 0.17-1.43 s each, max RSS 57.5-346.8 MB. Full extracts streamed to SHA-256 for all 4 routed members match the source (`giab_hg001_happy.vcf.gz` 11.22 s / 359.6 MB RSS, `hg002_sup_wf_sv.vcf.gz` 4.53 s / 816.9 MB, `hg002_sv_tier1_v0.6.vcf.gz` 5.16 s / 305.9 MB, `chrom_acc_pba15156_pileup_A0.bed.gz` 8.96 s / 355.6 MB at `--threads 12`, load 6.75→7.58); full extracts of the 3 BAM members streamed to SHA-256 = source (`demo.bam` 271.30 s / 430.96 user / 1,257,865,216 B RSS, `demo_normal.bam` 233.47 s / 418.88 / 714,129,408 B, `demo_tumor.bam` 329.74 s / 623.29 / 918,110,208 B at `--threads 12`, load 7.58→2.39). BAM partial ranges (Wave 11B path) on the final archive: demo b3 211.76 s / 478.56 user / 770,293,760 B RSS (load 11.27→16.34); normal b0 227.71 s / 760.42 user / 476,299,264 B (load 16.34→15.54); tumor b3 412.72 s / 1,193.81 user / 690,667,520 B (load 15.54→43.91); demo boundary (blocks 0+1) 506.88 s / 752.93 user / 832,028,672 B (load 43.91→37.96); normal boundary 380.99 s / 686.42 user / 775,536,640 B (load 24.87→27.94); tumor boundary 395.94 s / 648.05 user / 1,145,143,296 B (load 27.94→11.09); demo empty 103.44 s / 103.14 user / 679,133,184 B (load 11.09→6.75); demo clamp 102.81 s / 102.56 user / 746,274,816 B (load 6.75→6.75). All 8 outputs byte-identical to the original `corpora/wave2/*.bam` slices (SHA-256 `1017f9a6…`, `941893a3…`, `f76bc4bc…`, `db391fa6…`, `ff5a79ec…`, `210a366a…`, `e3b0c442…`, `41f45e0c…`); bad requests (non-numeric offset/length, negative, missing member, 2^63 with len 0) fail cleanly rc=1-2. Note: the empty/clamp ranges take ~103 s single-thread CPU because `extract_range_ontz_bgzf` materializes the in-memory BAM reference from the ONTC ref member (`demo.fasta` 238 MB / `chr20.fna` 65 MB), which on the final tree are DNA-CM blocks (single-thread DNA-CM decode ~2.4 MB/s: 113.4 s for demo.fasta, 29.6 s for chr20.fna; LZMA in Wave 11B decoded in ~1.7 s). The range slice itself decodes only the overlapping BAM2 blocks; outputs are byte-exact. Wave 11B landing numbers were 86-330 s per range at load 4-26; H2i times are higher because of load 11-44 plus the DNA-CM ref decode. Old readers `bf2b6537…` / `86315f12…` / `4afd26f9…` / `2d1052a7…` reject the archive cleanly (`corpus: invalid: bad block table entry`). VCF4 re-measured on `999bfd1d…`: GIAB **20,599,877 B** (`de5edef1…`), Tier1 **9,795,367 B** (`acb72e39…`), SUP **19,668,485 B** (`787c06c9…`), decoded SHA-256 = source. `--no-dna-cm` chr20.fna archive 14,324,590 B `51045106…` (8 LZMA blocks, 0 DNA-CM; verify OK; extract SHA-256 = source). x86-64 Linux runtime verified on GitHub Actions run 53097702144 (head `dba7c88`, asset sha256 `cc915742…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 commands pass** (failures=0, 88.5 s; every size and SHA-256 matched the captured outputs; the `info` example now runs on `/tmp/ontz-qs/signal.ontz`; Python 46/46 tests). docs/RELEASE_NOTES_v1.0.1.md still describes the v1.0.1 candidate at `3ecd996` (tag/release pending; Wave 11+12 post-candidate changes are summarized in CHANGELOG.md and docs/RESULTS.md).

Earlier build (Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,666,019 B** sha256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`, `build/ontzip-linux` **12,048,096 B** static x86-64 ELF sha256 `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`), `make linux` ok. Adds ONTC v2 block codec `BLOCK_DNA_CM = 3` (`src/ffi/dnacm.c`) for DNA/FASTA blocks: blocks 0–27 LZMA 53,490,329 B → DNA-CM 50,827,639 B (−2,662,690 B, −4.9779%), 1.828031 → 1.737034 bits per ACGT base; full 16-member archive measured on `7c402ac` + Wave 12A **1,585,502,696 B** sha256 `19d4e2851d13ccd34d5f6c6b608aca105e5f2a21d8f1ecbe0ac9bc1dc676f009` vs Wave 11B baseline 1,588,552,216 B `41e44ef4…` = **−3,049,520 B (−0.1920%)** (vs Wave 11C 1,588,165,398 B `ad907ab8…` = −2,662,702 B; blocks 154 raw / 30 zstd / 0 LZMA / 28 DNA-CM; create 1,190.17 s real / 4,030.19 s user / 9.59 s sys, max RSS 4,605,132,800 B; verify OK 16/16 1,171.79 s real / 3,343.34 s user / 7.21 s sys, max RSS 3,760,013,312 B; `demo.fasta` extract 35.99 s / 1,470,152,704 B RSS at `--threads 12` and 100.07 s / 393,543,680 B RSS at `--threads 1`, `chr20.fna` 8.19 s / 1,466,548,224 B RSS at 12T and 25.94 s / 393,461,760 B at 1T, SHA-256 = source; old reader `86315f12…` fails cleanly `corpus: invalid: bad block table entry`). Wave 12B VCF4 side-stream and Wave 11B range decode landed concurrently; the combined final-tree archive was not re-created. Full conformance matrix, red-team refresh, and x86-64 Linux runtime verification were not re-run for Wave 12A (Wave 10 H2h / Wave 11A results remain the reference; superseded by the H2i final verification above).

Earlier build (Wave 11C ONTC probe fix on Wave 11A/11D `8e2f4d8`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,549,683 B** sha256 `13e29b8d05d9cfca88a3e973e27a02ac361ef3cb806ba14c7b5bee5bc1360ddd`, `build/ontzip-linux` **11,921,120 B** static x86-64 ELF sha256 `7a65e53dfbcc453fd6363d3e3229103c0f614fd16be561d1798352e32bfb0e94`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **307/307**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `13e29b8d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `8f0f8df3…`, `build/libontzip.a` 14,876,048 B `4affc7da…`), `make linux` ok. ONTC writer change: always try zstd-19, LZMA only when zstd-19 is <1% smaller than raw; 28 raw blocks now store as zstd; full 16-member archive **1,588,165,398 B** sha256 `ad907ab89da3f28dcfda144346a8e964dd2f6d968fa11eb9aa7ed5610419968a` vs baseline 1,588,552,216 B `41e44ef4…` (−386,818 B; create 1,362.63 s real / 4,084.39 s user / 10.19 s sys; `verify_new16.py` OK (30/30 zstd blocks decompressed + CRC32C match; 28 raw→zstd blocks match zstd-19 sizes; all 184 other blocks unchanged; metadata raw differs only in block table: 28 codec bytes + comp_len/data_off fields; header offsets consistent); affected members 7, 8, 9, 10, 11, 13, 14 extracted streaming to SHA-256 matching `corpus info`; old binary `86315f12…` info rc=0 and member 11 extraction SHA-256 match; `corpus info` rc=0); ONTC v2 format/codecs unchanged and old readers accept new archives. Full conformance matrix, red-team refresh, and full 16-member verify were not re-run for Wave 11C (Wave 10 H2h / Wave 11A results remain the reference).

Earlier verified build (v1.0.1 candidate + Wave 11A fixes on Wave 11D `4fa2cfa` / Wave 10 H2h `3ecd996`, 2027-01-01: Wave 11A fixes four Wave 10 H2h observations — ONTC `corpus range` BGZF recipe validation, `.oidx` v3 container SHA-256 binding, VCF gzip-prefix > `--block-size` guard, `--help` `--threads N`; on Wave 10A libontzip C ABI, Wave 10B `version`/v1.0.1 bump, Wave 10C ONTC parallel block compression + streaming VCF/BED range decode + verify cache/lanes, Wave 10D BAMZ multi-block standalone decode/random access, on Wave 9 H2g `c420996`; Blood v0.0.28): `build/ontzip` 11,549,683 B sha256 `86315f1268ad8a4cce855f4ceef63480299fade1ef091decf5cf83ea9a9fe524`, `build/ontzip-linux` 11,921,184 B sha256 `3d22eaacb901bcd40ffa44335794914f64b95b7794f713b5c84c701b65231377`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` 306/306, `selftest` 34/34, legacy conformance 50/50 (16 legacy, 34 current; refreshed for `86315f12…`), `make lib` / `make lib-test` ok (15 exported symbols, 13 ctypes tests; `build/libontzip.dylib` 10,202,860 B `8f0f8df3…`, `build/libontzip.a` 14,876,048 B `4affc7da…`), Python 46/46, `make linux` ok; red-team suites fresh on `86315f12…` (serious_total=0; corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 35/35 (`ontc_stream_range` crafted=89 clean_fail=79 accepted_valid=10, `bamz_random_access` bad=12 sidecar=17 sidecar_bind=2), audit 43 probes 42 ok / 1 info / 0 defects). Full conformance matrix, 16-member ONTC archive, and x86-64 Linux runtime verification were not re-run for Wave 11A (Wave 10 H2h results on `bf2b6537…` / `2cfa8746…` remain the reference). The v1.0.1 tag and GitHub release are not created yet (candidate pending tag/release; see [RELEASE_NOTES_v1.0.1.md](RELEASE_NOTES_v1.0.1.md)).

Earlier v1.0.1 candidate build (superseded — Wave 10 H2h final verification on `5b95cba`, 2027-01-01: Wave 10A libontzip C ABI, Wave 10B `version`/v1.0.1 bump, Wave 10C ONTC parallel block compression + streaming VCF/BED range decode + verify cache/lanes, Wave 10D BAMZ multi-block standalone decode/random access, on Wave 9 H2g `c420996`; Blood v0.0.28): `build/ontzip` 11,533,043 B sha256 `bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432`, `build/ontzip-linux` 11,903,328 B sha256 `2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` 304/304, `selftest` 34/34, legacy conformance 50/50 (16 legacy, 34 current; refreshed for `bf2b6537…`), `make lib` / `make lib-test` ok (15 exported symbols, 13 ctypes tests; `build/libontzip.dylib` 10,153,244 B `e7b0b5b7…`, `build/libontzip.a` 14,870,672 B `7218adad…`), Python 29/29, `make linux` ok; full conformance matrix fresh on `bf2b6537…` (68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, 1,909/1,909 edge-case checks, 66/66 extra checks), red-team suites fresh on `bf2b6537…` (serious_total=0; corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 35/35 (33 + `ontc_stream_range` + `bamz_random_access`), audit 41 probes 40 ok / 1 info / 0 defects), 16-member ONTC archive 1,588,552,216 B sha256 `41e44ef4…` (16 members, 3 refs, 174,357 chunks, 212 blocks; create 1975.38 s real / 4561.50 s user / 15.85 s sys, max RSS 2,222,800,896 B at load 17.07→50.77; verify 1833.32 s real / 4395.22 s user / 11.52 s sys, max RSS 2,381,955,072 B, OK 16/16; 12/12 routed VCF/BED range reads byte-identical to full extracts, 0.15–1.50 s, RSS 48–120 MB under load 45–57), x86-64 Linux runtime verified on GitHub Actions run 53068715636 (asset sha256 `2cfa8746…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). The v1.0.1 tag and GitHub release are not created yet (candidate pending tag/release; see [RELEASE_NOTES_v1.0.1.md](RELEASE_NOTES_v1.0.1.md)).

Earlier intermediate post-1.0.0 build (superseded — Wave 10B, 2026-12-31, on v1.0.0 `4b3cb84`; Blood v0.0.28): `build/ontzip` 11,466,707 B sha256 `f8f79678e46d5e24fc2bcb70fb17e107a88445e0b825a67ab14af32f55c6f335`, `build/ontzip-linux` 11,819,744 B sha256 `7bc7bd37e8f5751593f89429ae5d446aef4898408e54fbd006de50cc7e44c307`; adds `version`/`--version`/`-V` (`ontzip 1.0.1`, `ontz-v1` container version 1, 14 codecs), bumps `package.blood` and the Python package to `1.0.1`, and refreshes the `--help` ONTC footer (ONTC v2, range rules). Gates: `blood check` ok; `blood lint` 0 findings (1 pre-existing advice); `blood test --timeout 120` **301/301**; `selftest` 34/34; legacy conformance **50/50** (16 legacy, 34 current; refreshed for `f8f79678…`); Python API 16/16; `make linux` ok. The intermediate v1.0.1 binaries were gates-verified only; the full conformance matrix, red-team suites, and x86-64 Linux runtime verification were not re-run on them (superseded by Wave 10 H2h, which re-verified the final build `bf2b6537…` / `2cfa8746…`).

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

Status: CLI reference for the Wave 8E BAM2 multi-block random-access fix + SF clean errors (2026-12-31) on the Wave 6C VCF4 + Wave 5G+5F+5C ONTZ v1 implementation (2026-12-29; includes Wave
2D2 FQZ6 superseded by Wave 2G3 FQZ9, Wave 2F FAST5/SLOW5, Wave 2G1 VCF3/CRAM v2/BEDZ v2,
Wave 2G2 platform v2 + ONTC corpus layer, Wave 4B random access for FQZ9/FAST5/SLOW5, Wave 4C
bounded peak RSS, Wave 4A compatibility policy + legacy decode paths, Wave 5G audit
reconciliation, Wave 5F lab-readiness fixes (BAM2 multi-block support, linear FQZ5
`info --deep`, FQZ9 stdin without temp files, clear SF errors, recovery temp cleanup, clear
missing-sidecar errors), Wave 5C FQZ9 split-pipeline speedup (byte-identical FQZ9 output;
adaptive gate), Wave 5D SF v3 speed (byte-identical; plasmid v3 2.39 / 2.45 MB/s raw
signal at 8T-equivalent), and Wave 5B BAMZ v4 SME/batch speed (byte-identical; tumor 4T
2.18 MB/s enc / 0.88 MB/s dec at load ~19, 2.76 / 1.08 MB/s on the quiet rebased build),
Wave 6A FQZ10 (SMix2 sequence + LZMA model section, same FQZ9 v1/v2 magic; gm 76,417,107 B,
zymo 155,009,073 B, 16S 270,169,721 B; see `experiments/fqz10/RESULTS.md`);
previous final build (Wave 7C H2e final verification on main `428fc7e` = Blood v0.0.28 upgrade
on base main `ec03fac`; H2e commit rebased onto `b9e9c2f` = Wave 8R docs on `6379e87` code): `build/ontzip` 11,333,923 B, sha256 `8494d77e…`;
`make linux` 11,699,040 B, sha256 `65082148…` on `428fc7e` (byte-identical macOS rebuild on
`6379e87`: `8494d77e…`; `make linux` on `6379e87`: 11,700,128 B sha256 `b2883590…`; x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` (run 52866886525, 2026-12-31: asset sha256 verified, selftest 34/34, corpus selftest OK, legacy conformance 49/49, 7 byte-exact round-trips; first run 52817184646 failed 8/49 legacy fixtures before the x86-64 scalar-path fixes in `6379e87`));
`blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120`
276/276, `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current; refreshed for
`8494d77e…`); `blood pkg update` moved the `verify` pin to `refs/tags/v0.0.28`; `blood rewrite
--to 0.0.28 --from 0.0.26` reports 0 files would change; encoder outputs byte-identical to the
v0.0.26 build of the same tree (28/28 A/B fixture/codec cases + 11-member ONTC tiny archive
150,231 B `1a6d72ea…` + corpus encodes). Full conformance matrix fresh on `8494d77e…`
(2026-12-30T20:55:45Z–23:00:28Z, merged 2026-12-31T00:04:57Z): 64 experiments / 125 entries /
25 corpora, 0 failures, 0 probe failures, 14 skipped, every entry `build_sha256=8494d77e…`,
34/34 key-size checks match; red-team suites fresh on `8494d77e…` (0 serious; corrupt 15
codecs / 27,437 cases, fuzz 20 targets / 1,768 cases, stream 21/21, cross_version 47/47,
platform 32/32 with the new ONTC kind 7 `ontc_cram_recipe` probe, audit 39 probes 38 ok / 1
info / 0 defects). Previous build (Blood v0.0.26, 2026-12-30, main `13f6794` + Wave 7C ONTC
cross-member CRAM recipe `CRR1`; measured on Blood v0.0.26): `build/ontzip` 11,583,107 B,
sha256 `3eba740b…`; `make linux` 11,681,008 B, sha256 `d3791f60…`; `blood test --timeout 120`
276/276, `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current); full 16-member
ONTC archive with the CRAM recipe **1,610,350,362 B** (`0591251f…`) vs ONTC v2 1,724,511,114 B
(`678a5f92…`) = **-114,160,752 B (-6.620%; recipe-attributable -110,500,616 B, -6.408%)**.
Previous build (Wave 6 H2d on `f4d7613` = Wave 6 + Wave 7A, Blood v0.0.26): `build/ontzip`
11,515,395 B, sha256 `1378263d…`; `make linux` 11,572,696 B, sha256 `019cbbab…`; `blood
test` 274/274; superseded by H2e above.
Historical Wave 5 H2c on integrated Wave 5 main
`718cb91` (2026-12-29): `build/ontzip` 10,209,715 B sha256 `dedfa4da…`, `build/ontzip-linux`
10,284,304 B sha256 `d7f5c97c…`, conformance 125/125 entries on `dedfa4da…`, red-team 0
serious, legacy 48/48. Integrated Wave 6B BAMZ v5 + Wave 6C VCF4 landing on `a88e33e`
(2026-12-29): `build/ontzip` 11,547,859 B sha256 `712ef227…`, `build/ontzip-linux` 11,660,592 B
sha256 `0ef2c2fe…`, `blood test` 271/271, `selftest` 34/34, legacy conformance 49/49 (15
legacy, 34 current). Previous build (Blood v0.0.26 upgrade on `88c67fb`): `build/ontzip`
11,482,227 B sha256 `30f2587b…`, `build/ontzip-linux` 11,528,344 B sha256 `a0bd169e…`,
`blood test` 272/272. `enc`, `dec`,
`info`, `verify`, `profiles`, `codecs`, `version`/`--version`/`-V`, `index build|show`, `get-block`, `get-range`,
`get-record`, `get-read`, `get-region`, `recover`, `bam2sam`, `bench`, `bench-random`,
`bench-recovery`, `corpus create|info|list|extract|range|ref|verify|selftest`, `selftest`,
`pod5-to-ontr`, `table enc|dec`, and `--help` work; STORE, DELTA, SIGNAL (SEDG,
SCM1, SCM2, SCM3, FST2, SLVL, SFSH, SDW1, SFST, legacy SKAL), FASTQ (FQZ1, FQZ4 v1/v2, FQZ3, FQZ5
`fastq-cons`/`fqz5`, FQZ9 `fastq-nn`/`fqz9`, FQZR `--ref`, legacy FQZ2/FQZ6 decode-only), BAM (BAMZ v1 `bam`, BAMZ v6 `bam2`; legacy v2/v3/v4/v5 decode-only), native
CRAM v3.1 v2 (`cram`), VCF (VCF4, `VCF4` magic + `VCFR` fallback; legacy VCF3/VCF2/VCF1 decode-only), BED (BEDZ v2, plain or
gzip/BGZF input; legacy v1 decode-only), native POD5 (P5MD/P5SG/P5FB), FAST5 (F5Z2/F5Z3), SLOW5/BLOW5 (B5Z2/B5Z3), and Parquet
table (PQTZ) codecs work end-to-end. Final-build benchmark provenance (codec outputs verified
on `2112a80`, unchanged on Wave 5G) and the re-run table are in
[BENCHMARKS.md#final-build-provenance](BENCHMARKS.md#final-build-provenance).
`--codec auto` on ONTR emits SIGNAL blocks (default signal mode `fast` = dwell `SDW1`;
`--codec signal` = max compression: `SEDG` for blocks < 24 MiB, `SCM3` for blocks >= 24 MiB),
and `--codec auto` on FASTQ emits FASTQ blocks (`FQZ1` for blocks < 16 MiB, `FQZ4` v2 (static
rANS) for blocks >= 16 MiB on template-header inputs, `FQZ3` fallback). `--codec signal-sf` (codec ID
13) is the SF neural signal codec for ONTR/POD5 inputs (`SF01` / `P5MD`+`SFMD`+`SFEB`+`P5SG`+`P5FB`
payloads; model embedded in the bitstream; `enc`/`bench` require `--model <model.sfm>`).
All signal modes share container
codec ID `SIGNAL=1`; the block payload magic (`SKAL`, `SDW1`, `SFST`, `SLVL`, `SFSH`, `SEDG`,
`SCM1`, `SCM2`, `SCM3`, `FST2`) selects the decoder. FASTQ payload magics are `FQZ1`, `FQZ4`, `FQZ3`,
`FQZ5`, `FQZ9`, `FQZR`, and legacy `FQZ2`/`FQZ6` (decode-only). `SKAL` containers still decode; the current
CLI encoder emits `SEDG`/`SCM3` for the max mode (`SCM1` remains decodable; the current CLI never emits it). FQZ4 v1 (cm) is hardened and decode-only (current writer emits FQZ4 v2): malformed payloads
fail cleanly with `CodecError.Invalid { reason: "fastq cm" }` (4 trap classes fixed, 6
regression tests in `tests/fastq_cm_tests.blood`); `--codec auto` validates an ONTR prefix and
falls back to generic DELTA/STORE on a malformed ONTR header (`auto_fake_ontr.bin` 48 -> 142 B
delta=1, byte-exact round-trip). Root tests 271/271, selftest 34/34; legacy payload
conformance 49/49 fixtures (15 legacy decode-only, 34 current; see [COMPATIBILITY.md](COMPATIBILITY.md)). Streaming `dec` uses
hardware CRC32C (`src/checksum_hw.c`, 14.1 GB/s) when available and the perf-patched channel
pipeline + raw-buffer pool + pure-Blood `xxh64_u2`. The Wave 2B platform layer adds profiles,
the codec registry, `ontzip.info.v1` JSON inspection, footer/record indexes with random access,
`verify`, resynchronizing `recover`, `bam2sam`/`pod5-to-ontr` interop, atomic file output,
streaming gzip FASTQ/ONTR input, `bench` stdin + per-stage breakdown, and `table` flag
validation (see [PLATFORM.md](PLATFORM.md)).

## Synopsis

```
ontzip enc   [--profile fast|balanced|max|archive] [--codec auto|signal|signal-fast|signal-rice|signal-levels|signal-speed|signal-speed-rice|signal-edge|signal-scm|signal-scm2|signal-scm3|signal-fst2|signal-sf|fastq|fastq-cons|fqz5|fastq-nn|fqz9|bam|bam2|cram|vcf|bed|pod5|fast5|fast5-sf|slow5|slow5-sf|blow5|blow5-sf|store|delta]
             [--signal-mode max|fast|rice|levels|speed|speed-rice|edge|scm|scm2|scm3|fst2] [--ref <ref.fa>] [--model <model>] [--sf-lr F] [--sf-decay F] [--sf-bias-mode N] [--sf-ad-lr-w F] [--sf-ad-group-mode N] [--block-size N] [--threads N] [--verify] [--index] [--random-access] [--chunk-bases N] [--json] [in] [out]
ontzip dec   [--threads N] [--ref <ref.fa>] [--model <model>] [--json] [in] [out]
ontzip info  [--json] [--deep] [--ref <ref.fa>] [--index <sidecar>] <file>
ontzip verify [--json] [--ref <ref.fa>] <file>
ontzip profiles [--json]
ontzip codecs [--json]
ontzip version | --version | -V
ontzip index build <container> [sidecar] [--ref <ref.fa>] [--threads N] [--json]
ontzip index show <sidecar> [--json]
ontzip get-block <container> <seq> [out] [--ref <ref.fa>] [--threads N]
ontzip get-range <container> <offset> <length> [out] [--ref <ref.fa>] [--threads N]
ontzip get-record <container> <ordinal> [out] [--index <sidecar>] [--ref <ref.fa>] [--threads N]
ontzip get-read <container> <uuid> [out] [--index <sidecar>] [--ref <ref.fa>] [--threads N]
ontzip get-region <container> <chrom> <start> <end> [out] [--index <sidecar>] [--ref <ref.fa>] [--threads N]
ontzip recover <container> [out] [--rebuild] [--ref <ref.fa>] [--report path] [--json]
ontzip bam2sam [in] [out] [--ref <ref.fa>] [--threads N]
ontzip bench [--codec ...] [--signal-mode ...] [--ref <ref.fa>] [--model <model>] [--sf-lr F] [--sf-decay F] [--sf-bias-mode N] [--sf-ad-lr-w F] [--sf-ad-group-mode N] [--block-size N] [--threads N] [--breakdown] [file]
ontzip bench-random <container> [--samples N] [--seed N] [--range-len N] [--ref <ref.fa>] [--json]
ontzip bench-recovery <container> [--ref <ref.fa>] [--json]
ontzip table enc|dec [--mode auto|columnar|fastq] [in] [out]
ontzip selftest
ontzip pod5-to-ontr <in.pod5> <out.ontr> [--stride N] [--limit N]
ontzip --help | -h | help
```

- `in` and `out` are file paths. Omitted or `-` means stdin / stdout.
- `enc` reads raw input (ONTR v1 for `signal`, 4-line FASTQ for `fastq`, BAM for `bam`/`bam2`/
  `cram`, VCF/VCF.gz for `vcf`, BED/BED.gz/BGZF for `bed`, FAST5 for `fast5`/`fast5-sf`,
  SLOW5/BLOW5 for `slow5`/`slow5-sf`/`blow5`/`blow5-sf`, arbitrary bytes for `store`/`delta`)
  and writes an ONTZ v1 stream. `--codec cram` requires a BAM file path and `--ref <ref.fa>`.
  It prints a one-line stats summary to stderr (or a JSON report with `--json`): `enc: <raw> ->
  <comp> bytes, <blocks> blocks (store=… signal=… fastq=… delta=…)` (BED prints `(bed
  gzip_input=true|false)`). `--profile fast|balanced|max|archive` selects a codec/block-size
  plan per detected format (see [PLATFORM.md](PLATFORM.md)); without `--profile` the legacy
  defaults apply (codec `auto`, signal mode `fast`, 8 MiB blocks). `--verify` runs post-encode
  verification; `--index` builds the sidecar record index; `--json` prints a machine-readable
  report (stdout for file output, stderr when binary output is stdout). File outputs are
  written to a sibling temp file and renamed on success; failed runs leave no partial output
  and preserve any existing output file.
- `dec` reads an ONTZ v1 stream and writes the exact original bytes; stderr summary:
  `dec: <comp> -> <raw> bytes, <blocks> blocks`. `--json` prints a JSON report. File output is
  atomic (temp sibling + rename). CRAM containers and external CRAM files (`CRAM` magic
  auto-detected) require `--ref <ref.fa>` and write SAM directly to the output path.
- `info` prints container metadata and the block table (stdout). It validates the file header
  CRC, block header CRCs/sequence/offsets, and (when present) the footer CRC/entries; it does
  **not** read block payloads unless `--deep` is passed, so a container with a corrupted
  payload still reports metadata (exit 0) while `dec` rejects it with
  `CodecError.ChecksumMismatch` (exit 1). `--json` emits the `ontzip.info.v1` schema; `--deep`
  decodes every block, verifies payload checksums, and computes format stats; `--ref` supplies
  a reference for BAM/FQZR deep decode (CRAM deep decode verifies chunk checksums without
  computing records); `--index` selects a sidecar record index (otherwise
  `<file>.oidx` is auto-detected). `info -` keeps the sequential stdin text path;
  `--json`/`--deep`/`--ref`/`--index` on stdin are rejected with exit 2.
- `verify` decodes every block and verifies comp CRC32C, raw CRC32C, and raw XXH64; prints
  `verify: <file>`, `blocks: N ok: N failed: 0 raw_bytes: N`, `ok: true elapsed_ms: N` (or
  `--json`), and exits 1 on any failure (e.g. `checksum_mismatch`, `blocks_failed: 1`).
- `profiles [--json]` prints the 24-row profile matrix (4 profiles × 6 formats); `codecs
  [--json]` prints the versioned codec registry (`ontzip.registry.v1`).
- `version` (also `--version` and `-V`) prints `ontzip 1.0.1`, `container: ontz-v1 (version 1)`,
  and `codecs: 14`, and exits 0. The v1.0.0 binary rejected all three with exit 2.
- `index build <container> [sidecar] [--ref] [--threads N] [--json]` builds a sidecar `.oidx`
  record index (default `<container>.oidx`); `index show <sidecar> [--json]` prints its
  header/block table. Multi-block BAMZ v4+ containers decode all blocks once at container
  level and verify every block CRC32C/XXH64 while indexing.
- `get-block <container> <seq> [out] [--ref] [--threads N]` decodes one block; `get-range
  <container> <offset> <length> [out] [--ref] [--threads N]` decodes a byte range;
  `get-record <container> <ordinal> [out] [--index] [--ref] [--threads N]` extracts one record (ONTR read, FASTQ record, POD5 blob, BED line,
  FAST5 raw Signal bytes, SLOW5/BLOW5 original record bytes); `get-read <container> <uuid>
  [out] [--index] [--ref]` extracts a read by UUID (ONTR/FAST5/SLOW5/BLOW5). For POD5-backed
  ONTZ containers, `get-read` patches the requested 16-byte read_id UUID into the returned
  ONTR record header (the stored ONTR payload carries a zero UUID; `get-record` returns the
  stored record unchanged). Output defaults to stdout.
- `recover <container> [out] [--rebuild] [--ref] [--report path] [--json]` resynchronizes on
  block headers, recovers intact blocks, reports corrupt/truncated blocks, and optionally
  rebuilds a new container (`--rebuild`). `--report` writes the JSON report to a file.
  Recovery streams the input in 8 MiB chunks. For whole-file/mapping-A codecs (FAST5, SLOW5,
  FQZ9, POD5, CRAM, BAM/BAM2) `recover` without `--rebuild` writes the recovered inner stream
  (or raw BAM), not the original container file; `--rebuild` re-frames recovered blocks with
  new sequence numbers, so for sequential/whole-file codecs a rebuilt container with missing
  blocks may not decode (BAM2 rebuilt containers with dropped blocks fail `verify`; SF
  `--rebuild` is rejected with a clear error). `recover` removes its `.ontzip-tmp` file on
  failure and rename errors.
- `bam2sam [in] [out] [--ref <ref.fa>] [--threads N]` converts raw/BGZF BAM or an ONTZ
  BAM/BAM2 container to SAM (header included); output matches `samtools view -h --no-PG`.
  File inputs stream block-by-block; multi-block BAMZ v4+ containers decode all blocks in one
  container-level pass; stdin is buffered in memory. ONTZ BAM containers need `--ref`.
- BAMZ v4/v5/v6 multi-block standalone decode (`get-block`, `get-record`, `get-read`,
  `get-region`, `get-range`): `--threads N` (0/default auto) caps the worker budget. Standalone
  block decode skips the neural QUAL stream for primary blocks needed only for cross-block
  MM6/dedup SEQ, runs the remaining QUAL blocks in parallel, and uses row-split NEON teams
  (4 threads for 1-2 quality blocks, 2 threads for 3-4, one thread each for 5-8, phased for
  9+) on fast cores. Targets needing QUAL from 9+ blocks fall back to one container-level
  batched decode (SME when available) and slice the target. Multi-block `get-region` and
  `get-range` prefetch the container once; single-block requests use the standalone path.
- `bench` runs encode + decode in memory (single-thread and multi-thread), verifies the
  round-trip, and prints size, ratio, MB/s, peak RSS, and round-trip status. It writes no output
  files. Input may be a file or `-` (stdin) for ONTR, FASTQ, BAM/BAM2, VCF, POD5, BED, FAST5,
  SLOW5/BLOW5, and gzip FASTQ/ONTR; `bench --codec cram` requires a BAM file path and `--ref`;
  `bench --codec fast5|fast5-sf|slow5|slow5-sf|blow5|blow5-sf` checks single-thread and
  multi-thread container byte-identity and round-trip. `--breakdown`
  adds per-stage decode timings (`parse`, `codec_decode`,
  `comp_crc32c`, `raw_crc32c`, `raw_xxh64`) in ns and MB/s for all codecs; the in-memory bench
  uses `std.hash` CRC32C, while streaming `dec` uses the hardware CRC32C (`CrcHw`) when
  available.
- `bench-random <container> [--samples N] [--seed N] [--range-len N] [--ref] [--json]` measures
  index load, block decode, range, and record access medians; `bench-recovery <container>
  [--ref] [--json]` runs the 10 recovery variants (intact, truncate_50/90/footer/mid_block,
  corrupt_payload/block_header/file_header, empty, append_garbage) and verifies recovered bytes.
- `table enc|dec [--mode auto|columnar|fastq] [in] [out]` wraps the PQT0/PQTZ table codec with
  validation and atomic output. `table` rejects `--threads`, `--ref`, and unknown `--mode`
  values (including `--mode sam`) with exit 2.
- `selftest` runs 34 built-in checks (CRC32C/XXH64 vectors, STORE/DELTA round-trip, empty block
  rejection, container round-trip, corruption/truncation detection, empty container round-trip,
  BED codec round-trip, platform profiles/registry, info JSON, index/random access, recovery,
  verify, gzip streaming, table flags, bench stdin/breakdown, bam2sam, interop, oversized
  records, CRAM codec mapping, signal-sf codec mapping, fast5/slow5 codec mappings, slow5
  round-trip) and exits non-zero on any failure.
- `pod5-to-ontr` converts a POD5 file to ONTR v1 (lossless raw-read interchange) so it can be
  encoded with `--codec signal`. `--stride N` keeps every Nth read (e.g. `--stride 4` reproduces
  `corpora/signal_subset.ontr` byte-exactly from `chrom_acc_576.pod5`); `--limit N` caps the
  number of reads. Prints `pod5-to-ontr: <n> reads` to stderr; missing/invalid args exit 1 with
  usage.

## Options

| Option | Values | Default | Meaning |
|---|---|---|---|
| `--profile` | `fast`, `balanced`, `max`, `archive` | none (legacy defaults) | Selects a codec/mode/block-size plan per detected input format (4×6 matrix; BED handled by `resolve`). `archive` = `max` + post-encode verification + sidecar record index. Without `--profile`, `enc` keeps legacy defaults: codec `auto`, signal mode `fast`, 8 MiB blocks. CRAM is explicit-only (`--codec cram --ref`); profiles never select it. See [PLATFORM.md](PLATFORM.md). |
| `--codec` | `auto`, `signal`, `signal-fast`, `signal-rice`, `signal-levels`, `signal-speed`, `signal-speed-rice`, `signal-edge`, `signal-scm`, `signal-scm2`, `signal-scm3`, `signal-fst2`, `signal-sf`/`sf`, `signal-kalman`/`signal-max`, `fastq`, `fastq-cons`/`fqz5`, `fastq-nn`/`fqz9`, `bam`, `bam2`, `cram`, `vcf`, `bed`, `pod5`, `fast5`, `fast5-sf`, `slow5`, `slow5-sf`, `blow5`, `blow5-sf`, `store`, `delta` | `auto` | Codec selection. `auto` detects `"ONTR"` magic → SIGNAL (default mode `fast` = dwell), 4-line FASTQ → FASTQ, POD5 → native pod5, BAM/BGZF → BAMZ, CRAM → decode-only error, VCF → VCF4, BED/BED.gz/BGZF → BEDZ v2, FAST5 → FAST5, SLOW5/BLOW5 → SLOW5, then DELTA, then STORE, picking the smaller result per block. `signal` = max compression (`SEDG` for blocks < 24 MiB; `SCM3` for blocks >= 24 MiB), `signal-fast` = dwell (fast decode, `SDW1`), `signal-rice` = Golomb-Rice (`SFST`), `signal-levels` = 540-context rANS (`SLVL`), `signal-speed` = SFSH rANS compact (fast decode, `SFSH` mode 4), `signal-speed-rice` = SFSH Rice (fastest encode/decode, `SFSH` mode 5), `signal-edge` = explicit `SEDG`, `signal-scm` = alias for max mode (`SEDG` < 24 MiB / `SCM3` >= 24 MiB; `SCM1` remains decodable but is not emitted by the CLI), `signal-scm2` = `SCM2`, `signal-scm3` = `SCM3` (per-block context granularity), `signal-fst2` = FST2 fast high-ratio signal tier (codec ID 1, payload magic `FST2`; ONTR file input, `--signal-mode fst2` is equivalent; for POD5 use `--codec pod5 --signal-mode fst2`; 24-context EWMA predictor + 144-symbol rANS; default `auto` remains `signal-fast`/SFSH), `signal-sf` = SF neural signal codec (codec ID 13; ONTR or POD5 file input; requires `--model` for encode/bench; model embedded in the bitstream so decode needs no `--model`). `signal-kalman`/`signal-max` are accepted aliases for the same max mode. `fastq-cons`/`fqz5` = FQZ5 high-coverage overlap/consensus codec. `fastq-nn`/`fqz9` = FQZ10 neural-quality FASTQ codec (FQZ9 container codec ID 12, format ID 2, payload magic `FQZ9`; whole-file archive wrapped in STORE chunks; v1 archives decode sequentially; v2 chunked archives via `--random-access`/`--chunk-bases`/`--index` support record/range access; default built-in gm model or `--model <model.bin>`; `--threads` 1..16 (SME batch path on Apple SME hosts with eligible models and inputs ≥262,144 bases / ≥64 reads: default `--threads 4` → T=128, `--threads 6+` → T=192; non-SME/small inputs keep canonical T=clamp(threads,1,16)); decode needs no model file; new archives use SMix2 sequence flag 4 and LZMA model section, while old FQZ9 v1/v2 archives (old SMix/zstd model) still decode; FQZ6 archives decode (decode-only; embedded model). `bam` = BAMZ v1 (rANS fast path, optional `--ref`), `bam2` = BAMZ v6 (AUX_MM predict-from-SEQ `MM6` section with cross-block primary prediction + 640×2 learned quality model v5 + LZMA global AUX + reference-aligned soft clips + v5 columnar META/NAMES/CIGAR/SEQ, B4 container, max compression, optional `--ref`; payload version 6 current, legacy v5/v4/v3/v2 blocks decode (decode-only)), `cram` = native CRAM v3.1 v2 stream (BAM file path + `--ref` required; codec ID 11, format ID 9; blocks store raw CRAM chunks; sequential; level 6 default, level 9 optional via native API; dynamic-Huffman gzip; MD/NM regenerated on decode), `vcf` = VCF4 (`VCF4` magic, 8 persistent stream models with sparse-block reset + `VCFR` fallback; legacy VCF3/VCF2/VCF1 payloads decode (decode-only)), `bed` = BEDZ v2 (BED3–BED18; plain or gzip/BGZF input; codec ID 10, format ID 8; legacy BEDZ v1 decodes (decode-only)), `pod5` = native POD5 container (SCM3 signal), `fast5`/`fast5-sf` = native FAST5 whole-file codec (codec ID 8, format ID 10; F5Z2 default, F5Z3 with `--model`; blocks are STORE chunks of the inner stream; `.oidx` read index enables `get-record`/`get-read` returning raw Signal bytes), `slow5`/`slow5-sf`/`blow5`/`blow5-sf` = native SLOW5/BLOW5 whole-file codec (codec ID 9, format ID 11; B5Z2 default, B5Z3 with `--model`; blocks are STORE chunks of the inner stream; `.oidx` read index enables `get-record`/`get-read` returning original record bytes). All signal aliases write container/block codec ID `SIGNAL=1`; `dec` auto-detects the payload mode. |

| `--model` | path (`enc`, `bench`, `dec`, `info`) | built-in gm model for `fastq-nn`; none for `signal-sf`/`fast5-sf`/`slow5-sf` | For `--codec fastq-nn`: FQZ9 int8 model file (`models/gm_fast2_dim2n_h192_all.bin`, `models/zymo_fast2_dim2n_h192_all.bin`, `models/16s_fast2x2_h192_all.bin`; FQZ8 fast2 FQ8M models also load); rejected with exit 2 for other codecs except `signal-sf`, `fast5-sf`, and `slow5-sf`/`blow5-sf`. For `--codec signal-sf`: SF neural model file (`.sfm`) required for encode/bench, ignored by decode (the model is embedded in the bitstream) and accepted for symmetry on `dec`/`info`; bundled models `src/signal/sf/models/{model_fast64,model_plasmid_qat384,model_plasmid_v3,model_ss_128,model_chrom_128}.sfm`. For `--codec fast5-sf`/`slow5-sf`/`blow5-sf`: SF model file required for encode/bench and embedded in the F5Z3/B5Z3 stream; decode reads the embedded model and needs no `--model`. |
| `--ref` | path (`enc`, `dec`, `info`, `verify`, `index`, `get-*`, `recover`, `bench*`) | none | Reference FASTA. With `--codec fastq-nn`, requires `--paf` and emits an FQZ9 v3 reference-relative archive; decoding/verifying/deep-info/indexing/get-* an FQZ9 v3 archive requires the same reference (contig table and full-file SHA-256 verified; `<ref>.fai` is auto-used if present, otherwise the FASTA is scanned). Also used by `fastq` (`--ref`, FQZR), `bam`/`bam2`/`cram` encode, and CRAM decode. Incompatible `--codec`/`--ref` combinations are rejected with exit 2. |
| `--paf` | path (`enc`) | none | External PAF alignment for `--codec fastq-nn --ref <ref.fa>` (FQZ9 v3): `minimap2 -x map-ont -t 4 -c --cs=short --secondary=no <ref.fa> <reads.fastq>`. ontzip does not run minimap2; PAF lines map by the first FASTQ header token, `tp:A:S` secondary and `tp:A:I`/`i` lines are dropped, unmapped reads need no line. Rejected without `--ref`, without `--codec fastq-nn`, or with `--random-access`/`--chunk-bases`. Encode loads/hashes the reference once, verifies every `cs:Z:` match run and mismatch reference base against the reference, and rejects stale/false PAFs (including identical-base `*AA`/`*aa` mismatches) as `fastq-nn reference alignment PAF` with no output file. |
| `--sf-lr` | float 0..1 (`enc`, `bench`) | `0` | SF adaptive bias learning rate, stored in the bitstream as `lr_x100000` (e.g. `0.01` → 1000). |
| `--sf-decay` | float 0..1 (`enc`, `bench`) | `0` | SF adaptive bias learning-rate decay, stored as `decay_x100000`. |
| `--sf-bias-mode` | integer 0..23 (`enc`, `bench`) | `0` | SF adaptive bias grouping mode (0 = single global bias; 15 = 48 groups used with the QAT 384×3 model; 17..23 = v3 grouping modes). |
| `--sf-ad-lr-w` | float 0..1 (`enc`, `bench`) | `0` | SF fullW output-layer online adapter learning rate, stored in the bitstream as `ad_lr_w_x1e9` (e.g. `0.000001` → 1000). |
| `--sf-ad-group-mode` | integer -1..23 (`enc`, `bench`) | `-1` | SF fullW adapter grouping mode (`-1` = follow `--sf-bias-mode`; `1` = 6 groups used with `model_plasmid_v3.sfm`). |
| `--signal-mode` | `max`, `fast`, `rice`, `levels`, `speed`, `speed-rice`, `edge`, `scm`, `scm2`, `scm3` (aliases `kalman`, `dwell`) | `fast` for `auto`; `max` for `--codec signal` | Overrides the signal encoder mode. `max` = `SEDG` (< 24 MiB) / `SCM3` (>= 24 MiB): 56,273,581 B at 8 MiB blocks (6.5152 bits/sample, 5.95% below VBZ; ~90–100 MB/s 1T / ~326–357 MB/s 4T bench decode), 56,143,543 B at 32 MiB, 56,092,001 B at 64 MiB (6.4942 bits/sample); `fast` = dwell (56,818,260 B, 6.5783 bits/sample, ~364–485 MB/s 1T / ~1003–1682 MB/s 4T bench decode, ~642 MB/s 1T streaming), `rice` = Golomb-Rice (58,399,679 B, 6.7614 bits/sample, ~179–262 MB/s 1T / ~826–963 MB/s 4T), `levels` = 540-context rANS (`SLVL`, 56,655,076 B at 8 MiB / 56,250,698 B at 64 MiB, ~69–73 MB/s 1T / ~138–287 MB/s 4T), `speed` = SFSH rANS compact (57,364,988 B, 6.6420 bits/sample, 2.409x, 602–704 MB/s 1T / 2.64–2.92 GB/s 8T at 2 MiB blocks; 3.46 GB/s devnull observed under lower load), `speed-rice` = SFSH Rice (58,911,689 B, 6.8207 bits/sample, 2.346x, ~704 MB/s 1T / ~2384 MB/s 4T), `edge` = `SEDG`, `scm` = alias for `max` (`SEDG`/`SCM3`; `SCM1` decodable only), `scm2` = `SCM2` (56,092,001 B at 64M; v3 kernel dec 345 MB/s 1T / 0.40 s user, 4T 0.43 s user; bench 1T 211–302 MB/s, 4T 574–580 MB/s, load-dependent), `scm3` = `SCM3` (56,092,001 B at 64M / 56,307,718 B at 8M; v3 kernel dec 345 MB/s 1T at 64M / 0.40 s user, 256 MB/s at 8M / 0.54 s user; 4T 0.40 s / 0.52 s user; bench 1T 174–295 MB/s, 4T 678–987 MB/s, load-dependent). Last flag wins (`--codec signal --signal-mode fast` = dwell; `--signal-mode max --codec signal-fast` = dwell). |
| `--block-size` | bytes, or integer with `K`/`M`/`G` suffix (e.g. `8M`, `16777216`) | `8388608` (8 MiB); BAMZ v6 (`bam2`) defaults to `6291456` (6 MiB); BED defaults to `33554432` (32 MiB); SF defaults to 64 MiB for ONTR and 8 MiB for POD5 | Nominal raw bytes per independent block. Validated `1024..67108864`. ONTR/FASTQ blocks extend to the next record boundary and are marked `BLOCK_FLAG_RECORD_ALIGNED`; BED blocks split at line boundaries (block 0 carries leading header lines). `--codec bed` and `--codec vcf` map the 8 MiB default to 32 MiB via `effective_block_size`; BAMZ v1 (`bam`) maps a request of 8,388,608 (the unset 8 MiB default and an explicit `--block-size 8M`) to 32 MiB (`DEFAULT_BAM_BLOCK`). BAMZ v6 (`bam2`) defaults to 6 MiB (`DEFAULT_BAM2_BLOCK = 6291456`); an explicit `--block-size` is honored verbatim (e.g. `--block-size 32M` reproduces the pre-Wave-14B 32 MiB containers; `--block-size 8M` stays 8 MiB), and `--profile max`/`archive` explicitly select 32 MiB. ONTC BAM2 members follow the 6 MiB default unless `--codec-block-size` is given; `--block-size 64M` is allowed. CRAM blocks split the CRAM stream into raw chunks of `block_size` bytes (default 8 MiB). `fastq-nn` uses `block_size` as the STORE chunk size of the FQZ9 archive (default 8 MiB). `fast5`/`slow5`/`blow5` use `block_size` as the STORE chunk size of the inner F5Z2/F5Z3 or B5Z2/B5Z3 stream (default 8 MiB). `--codec signal-sf` passes 0 when `--block-size` is omitted so the C encoder uses its per-format default (64 MiB ONTR, 8 MiB POD5). Gzip/BGZF VCF inputs are mode-detected even when the gzip prefix exceeds the block size (Wave 11A). |
| `--threads` | integer 1..64 | `4` | Worker threads for parallel block encode/decode. Output bytes are identical for any value except `fastq-nn` (`bench` verifies single-thread and multi-thread containers are byte-identical for the block codecs). CRAM encode is single-threaded (the flag is accepted); `table` rejects `--threads` (exit 2). `fastq-nn` clamps the quality encoder to 1..16 threads and stores the stream count T in the archive (decode uses the stored T). On Apple SME hosts with an eligible model (2×192 MLP, `Dpad` 4..640 multiple of 4) and inputs of at least 262,144 bases and 64 reads, T = 16 × min(12, 2 × threads) capped to `floor(n_reads/16)×16` and 255 (minimum 64): default `--threads 4` → T=128 (8 workers), `--threads 6` and above → T=192 (12 workers), `--threads 2` → T=64; `--threads 1` falls back to canonical T=1. On non-SME hosts, ineligible models, and smaller inputs, T = clamp(threads, 1, 16) capped to the read count with the canonical contiguous split, so default `--threads 4` writes the same T=4 archive bytes as before. `ONTZIP_SME=0` disables the SME encode/decode path (canonical NEON/scalar fallback; T>16 archives still decode via the deterministic LPT split); `ONTZIP_SME_T=N` (16..255) forces a stream count for the SME path (experiments/tests only). Different T values produce different (equally decodable) archives. |
| `--verify` | flag (`enc`) | off | Run post-encode verification (decode every block and verify checksums) before reporting success. |
| `--index` | flag (`enc`) or `<sidecar>` (`info`, `get-record`, `get-read`) | off / auto-detect `<file>.oidx` | `enc --index` builds the sidecar record index (supported for all indexed formats, including `fastq-nn`, `fast5`, `slow5`/`blow5`; for `fastq-nn` without `--ref` it implies a v2 chunked archive; with `--ref`/`--paf` v3 it builds a full-decode `.oidx` requiring `--ref`); on `info`/`get-*` selects an explicit sidecar path. |
| `--random-access` | flag (`enc`) | off | For `--codec fastq-nn` (without `--ref`): emit an FQZ9 v2 chunked archive (independent read chunks) so `index build`/`get-record`/`get-read`/`get-range` decode only overlapping chunks. Accepted as a no-op for `fast5`/`slow5` (already random-access capable with a sidecar). Rejected for other codecs and for FQZ9 v3 (`--ref`/`--paf`), which is sequential-only. |
| `--chunk-bases` | integer 1024..1073741824 (`enc`) | `1048576` for FQZ9 v2 | Target bases per FQZ9 v2 chunk (at least one read per chunk). Implies `--random-access`; smaller chunks improve random-access latency at a small compression cost (SMix/range-coder state resets per chunk). Only valid with `--codec fastq-nn`. |
| `--json` | flag (`enc`, `dec`, `info`, `verify`, `profiles`, `codecs`, `index`, `recover`, `bench-random`, `bench-recovery`) | off | Machine-readable JSON output. For `enc`/`dec` it goes to stdout when the binary output is a file, and to stderr when the binary output is stdout. |
| `--deep` | flag (`info`) | off | Decode every block, verify payload checksums, and compute format stats (records/bases/samples/reads). |
| `--report` | path (`recover`) | none | Write the `ontzip.recovery.v1` JSON report to a file. |
| `--samples` | integer (`bench-random`) | `50` | Number of random block/range/record samples. |
| `--seed` | integer (`bench-random`) | `1` | PRNG seed for sampling. |
| `--range-len` | bytes (`bench-random`) | `4096` | Byte length of each random range read. |
| `--mode` | `auto`, `columnar`, `fastq` (`table`) | `auto` | Table codec routing. Unknown values (including `sam`) are rejected with exit 2. |

Notes:

- `--codec` and `--block-size` affect the encoded container; `dec` needs no codec flag because
  each block frame carries its codec ID.
- `--threads 1` gives single-thread throughput numbers; `--threads N` scales across blocks.
- Changing `--block-size` changes block boundaries and therefore compressed bytes, but never the
  decoded stream.
- The current encoder always writes the `OIDX` index footer (`flags=1`, `FLAG_INDEX`), including
  when output is stdout/`-`. The format and decoder support footer-less stream containers
  (`flags=0`); `info` reports `footer: absent` for them. (Whether `enc` to stdout should omit the
  footer is an open spine decision.)
- Both `--flag value` and `--flag=value` forms are accepted for `--codec`, `--signal-mode`,
  `--block-size`, and `--threads`.
- `--codec auto` on ONTR defaults to `signal-fast` (dwell) so the default CLI meets the
  single-thread decode speed target; use `--codec signal` or `--signal-mode max` for max
  compression (56.27 MB vs 56.82 MB at 8 MiB blocks, ~0.96% smaller, ~5x slower decode; 56.11 MB
  at 64 MiB blocks with `SCM3`).
- `--codec auto` validates an ONTR magic/version prefix as a complete ONTR stream; a generic
  file that merely starts with `ONTR\x01\x00\x00\x00` falls back to generic (DELTA/STORE)
  instead of failing. Explicit `--codec signal` still rejects malformed ONTR.
- `--codec bed`: plain BED round-trips byte-identically; gzip/BGZF BED input is stored
  decompressed and `dec` emits plain BED (logical lossless, not byte-identical `.bed.gz`).
  `--codec auto` detects plain BED, `.bed.gz` and BGZF (including stdin). BEDZ v2's gzip/BGZF
  inflater is self-contained (no zlib dependency); legacy BEDZ v1 archives decode
  (decode-only). VCF4 is lossless for arbitrary VCF text (per-field and per-block `VCFR`
  fallback), beats BGZF on both small and SV VCFs, uses 8 persistent stream models with a
  sparse-block reset (< 8,192 records) and same-stream predecessor replay for random access
  to dependent blocks, and uses no reference FASTA; legacy VCF3/VCF2/VCF1 payloads decode
  (decode-only). See [COMPATIBILITY.md](COMPATIBILITY.md) for the full payload matrix and
  policy.
- `--codec auto` on FASTQ uses `FQZ1` for blocks < 16 MiB (default 8 MiB streaming path:
  87,700,166 B; 1T dec 424 MB/s clean harness / 308 MB/s locked streaming, 4T 785 MB/s clean
  harness / 578 MB/s locked streaming, RSS 26.5–58.9 MB) and `FQZ4` v2 (static rANS) for blocks
  >= 16 MiB on template-header inputs (64 MiB: 85,626,905 B; 3.3–4.0 MB/s, RSS 1.29–1.44 GB for
  the v1 cm path). FQZ4 v1 (cm) sizes (16 MiB: 83,059,897 B; 32 MiB: 82,764,716 B; 64 MiB:
  82,311,743 B) are historical/decode-only. FQZ10 (`--codec fastq-nn`, same FQZ9 magic) is the current best FASTQ
  codec (gm24631 76,398,740 B on an SME host at default `--threads 4` / T=128; 76,397,192 B on non-SME hosts or `ONTZIP_SME=0` at T=4; FQZ9 baseline 77,103,847 B; Wave 15D structured headers: zymo 153,543,279 B, 16S 269,986,436 B, v2 gm 77,919,792 B; heterogeneous UUID headers such as `hg002_r1041_pass_61.fastq` encode via the raw-zstd UUID fallback, 4,930,925 B). FQZ3 remains the fallback/decode path (single-block
  84,083,787 B; 16M/32M/64M 86,521,250 / 85,690,004 / 85,036,759 B from the pre-FQZ4 build).
  FQZ4 is far slower and higher RSS than FQZ1; keep 8 MiB for streaming and use 32–64 MiB blocks
  when ratio matters.
- `info` validates header/footer CRCs and block header CRCs/sequence/offsets only; block payload
  CRCs (comp CRC32C, raw CRC32C, raw XXH64) are verified by `dec`, `verify`, and `info --deep`.
- Streaming `dec` uses hardware CRC32C (`CrcHw`, 14.1 GB/s) when available; `bench`/in-memory
  decode uses `std.hash` CRC32C.
- `enc`/`dec`/`table` write file outputs to a sibling temp file (`<out>.tmp.<ns>`) and rename on
  success; failed validation/encode/decode/table leaves no partial output and preserves any
  existing output file.
- gzip FASTQ/ONTR inputs are auto-decompressed as a stream (single or multi-member gzip) by
  `enc` and `bench`; gzip + `--ref`, gzip + `fastq-cons`, and gzip + `fastq-nn` are rejected
  with exit 2 (pipe `gzip -dc` for those).
- `fastq-nn` (FQZ9) requires 4-line FASTQ with a plus line exactly `+`, non-empty sequences,
  and quality bytes inside the model alphabet (gm: 34..121 plus 123; zymo/16s: 34..83).
  v1/v2 archives require UUID headers (`@<uuid36> key=value ...`) and use the FQZ5 tokenized
  header section; v3 (`--ref <ref.fa> --paf <reads.paf>`) uses FQZ5 tokenized headers when
  possible and falls back to a zstd-19 raw header section for heterogeneous headers (e.g.
  hg002), requires strict uppercase ACGT reads, and verifies the reference FASTA's contig
  table and full-file SHA-256 at decode (`<ref>.fai` is auto-used if present). v3 is
  sequential-only (no `--random-access`/`--chunk-bases`), `--index` builds a full-decode
  `.oidx`, and `dec`/`verify`/`info --deep`/`index`/`get-*` require `--ref`. It encodes the
  whole file in memory (final-build peak RSS, Wave 4C: gm 653,377,536 B enc / 778,518,528 B
  dec, zymo 1,722,040,320 B / 1,697,054,720 B, 16S 2,362,998,784 B / 2,837,446,656 B;
  pre-4C baseline gm 1.29 GB / 0.91 GB, zymo 3.93 GB / 2.34 GB, 16S 4.42 GB / 3.13 GB;
  v3 gm 644,513,792 B enc / 652,558,336 B dec, hg002 211,386,368 / 181,141,504 B) and
  supports random access on v2 chunked archives (`--random-access`, `--chunk-bases`, or
  `--index` at encode without `--ref`): `index build` parses chunk headers only,
  `get-record`/`get-read`/`get-range` decode only overlapping chunks. v1 archives remain
  decodable; `index build`/`get-record`/`get-range` on
  v1 fall back to full-archive decode. Legacy FQZ6 archives decode (decode-only; embedded
  model, no external model file needed). On Apple SME hosts (macOS `hw.optional.arm.FEAT_SME`,
  Linux `HWCAP2_SME`) with an eligible model (2×192 MLP, `Dpad` 4..640 multiple of 4) and
  inputs of at least 262,144 bases / 64 reads, the quality coder uses the SME batch-16 MLP
  path with T = 16 × min(12, 2 × threads) streams (default `--threads 4` → T=128, 8 workers;
  `--threads 6+` → T=192, 12 workers; `--threads 2` → T=64) and a deterministic LPT read
  assignment; T≤16 keeps the canonical contiguous split. Decode derives its workers from the
  stored T and falls back to NEON/scalar for T>16 when SME is unavailable (`ONTZIP_SME=0`).
  Archives with T≤16 (including all old T=1..4 archives and all non-SME-host archives) are
  byte-identical to the canonical path; SME archives with T>16 are rejected cleanly by old
  binaries (`CodecError.Invalid`).
- `--ref` is validated: only FASTQ and BAM/BAM2/CRAM inputs accept it, and incompatible
  explicit `--codec` values are rejected with exit 2. CRAM encode requires a BAM file path and
  `--ref`; CRAM decode requires `--ref`; CRAM input is decode-only; external CRAM is
  auto-detected by its `CRAM` magic. CRAM decode supports block methods 0/1/2/3/5/8 (bzip2/lzma
  on macOS only); archive methods 4/6/7 and tok3 arith fail cleanly with
  `unsupported block method=N` and leave no output. CRAM containers are sequential (raw CRAM
  chunks; no record-level random access).
- `--codec fast5`/`fast5-sf`/`slow5`/`slow5-sf`/`blow5`/`blow5-sf`: whole-file codecs
  (inner F5Z2/F5Z3 or B5Z2/B5Z3 stream encoded/decoded in memory). `fast5`/`slow5`/`blow5`
  emit F5Z2/B5Z2; `fast5-sf`/`slow5-sf`/`blow5-sf` require `--model <model.sfm>` for
  encode/bench and emit F5Z3/B5Z3 with the embedded model (decode needs no `--model`).
  `--ref` and `--signal-mode` are rejected with these codecs (exit 2); `--index` is supported
  and builds a `.oidx` read index. `index build` parses the inner header/meta/block table
  (FAST5 reconstructs a sparse temp file from the skeleton + verbatim chunks and runs h5scan
  to map reads to chunks); `get-record`/`get-read` decode only the needed inner block(s).
  FAST5 returns the logical raw Signal dataset bytes (int16 LE); SLOW5/BLOW5 returns the
  original record bytes (SLOW5 line or BLOW5 8-byte size prefix + payload). `get-range`
  currently full-decodes the inner stream and slices the original file bytes; `get-region`
  fails cleanly (no region index). `info` reports `codec: fast5 (8)`/`slow5 (9)`,
  `payload_magics`, `format: fast5`/`slow5`, and `access=record`; `raw_bytes` is the inner
  stream size, not the original file size. `--verify` verifies the STORE chunks then decodes
  the inner stream.
- `--codec signal-sf`: encode/bench require `--model <model.sfm>` and an ONTR or POD5 file
  input (stdin is rejected with exit 2); decode reads the embedded model and needs no
  `--model`. `--sf-lr`/`--sf-decay`/`--sf-ad-lr-w` are in 0..1, `--sf-bias-mode` is 0..23, and
  `--sf-ad-group-mode` is -1..23 (out-of-range values exit 2). `--profile`, `--verify`,
  `--index`, and `--ref` are rejected with `--codec signal-sf` (exit 2). `info` on an SF
  container prints format/codec/blocks/bytes/model/params (and `--json`); `info --deep` is
  rejected for SF containers (exit 2). `verify` works on SF containers (decodes each block and
  checks CRCs); `index build` fails with `record index is not supported for signal-sf
  containers`, `bench-recovery` fails with `bench-recovery is not supported for signal-sf
  containers; use verify or recover`, and `recover --rebuild` fails with `recover --rebuild is
  not supported for signal-sf containers; use recover without --rebuild` (all exit 1).
  `recover` without `--rebuild` extracts the SF inner stream. SF containers are ONTZ codec 13
  with `SF01` (ONTR) or `P5MD`/`SFMD`/`SFEB`/`P5SG`/`P5FB` (POD5) payloads; block-level
  `decode_into` decodes only SF01 block 0 (model + header present). Whole-file sequential SF
  containers do not support record or partial-block random access: `get-record`, `get-read`,
  and `get-region` fail exit 1 with `record access is not supported for signal-sf containers
  (whole-file sequential codec; use verify, dec, or recover)`; `get-block` fails exit 1 for
  `seq > 0` with `signal-sf blocks > 0 are not standalone-decodable (whole-file sequential
  codec)`; non-SF01 SF payloads fail with `signal-sf block is not standalone-decodable
  (whole-file sequential codec)` and `get-range` reports a clean range error instead of
  `CodecError.BadMagic`. For signal workflows that need per-block random access, use the
  block-based FST2 tier (`--codec signal-fst2` / `--signal-mode fst2`, codec ID 1; ONTR or
  POD5 `--codec pod5 --signal-mode fst2`), which stores independent `FST2` blocks.
- `PAR1` (Parquet) and `PQT0` inputs are detected and reported as `format: parquet` / `format:
  pqt0`; generic `enc` stores their bytes as-is. Use `table enc` for PQT0 columnar compression.
- Oversized BAM/VCF/BED/FASTQ records fail `enc` cleanly with `CodecError.TooLarge` (exit 1)
  when a block would exceed `block_size + ONTR_EXTENSION_CAP` (4 MiB), leaving no output.
- `table` rejects `--threads`, `--ref`, and unknown `--mode` values (including `sam`) with exit 2.
- `info`, `index`, `get-*`, and `bench-*` need a seekable file; `enc`/`dec`/`table` accept
  stdin/stdout. Reports go to stderr when the binary output is stdout, else stdout.

## Exit codes

Verified against `build/ontzip` (current Wave 8E BAM2 multi-block random-access fix + SF clean errors build on base main `5d81d69` = Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R: 11,400,195 B, sha256 `03aa3705426a8d2cdaed9deaea3fd185d94fa5df9d8185a20fc6bc4324d6bc31`, 298/298 tests, selftest 34/34, legacy conformance 50/50; previous Wave 8F build on base main `8090544`: 11,400,195 B, sha256 `efd16408cebbcbd145ea090cd476869b64ad370133da761f0333be3b41137d12`, 292/292 tests, selftest 34/34, legacy conformance 50/50; previous Wave 8C BAMZ v6 build on base main `eb79ec7`: 11,400,195 B, sha256 `be044e7e89d7cceb`, 288/288 tests, selftest 34/34, legacy conformance 50/50; previous Wave 8D build on main `b97b2d1`: 11,400,179 B, sha256 `6da6bf75…`, 287/287 tests, selftest 34/34, legacy conformance 49/49; previous Blood v0.0.28 upgrade build on base main `ec03fac`: 11,333,923 B, sha256 `8494d77e…`, 276/276 tests, selftest 34/34, legacy conformance 49/49; full conformance 125/125 entries and red-team 0 serious fresh on `8494d77e…`; previous Blood v0.0.26 Wave 7C build on `13f6794`: 11,583,107 B, sha256 `3eba740b…`; historical Wave 6 H2d final build on integrated main `f4d7613` = Wave 6 + Wave 7A: 11,515,395 B, sha256 `1378263d…`; Wave 6A FQZ10 / Wave 6B BAMZ v5 / Wave 6C VCF4 / Wave 6E ONTC v2 / Wave 7A ONTC joint FASTQ+BAM recipe BFQ1 integrated; historical Blood v0.0.26 upgrade build on `88c67fb`: 11,482,227 B, sha256 `30f2587b…`; Wave 6B build on `718cb91` + BAMZ v5: 11,382,147 B, sha256 `8aea0691…`; Wave 5 H2c on integrated Wave 5 main `718cb91`: 10,209,715 B, sha256 `dedfa4da…`):

| Code | Meaning | Examples |
|---:|---|---|
| 0 | Success | Encode/decode/bench/info/verify/profiles/codecs/index/get-*/recover/bam2sam/bench-random/bench-recovery/selftest/help completed; checksums verified |
| 1 | Runtime, I/O, container, or codec error | Missing file (`ontzip: I/O error`), bad magic (`CodecError.BadMagic`), truncated container (`CodecError.Truncated`), checksum mismatch, malformed payload, `--codec signal` on non-ONTR input (`CodecError.Invalid { reason: bad ONTR magic }`), `--codec signal-sf` with a missing/invalid model file or corrupt SF container (`CodecError.Invalid { reason: signal-sf encode/decode failed }`), signal-sf record access (`get-record`/`get-read`/`get-region`), `get-block` on SF `seq > 0`, and SF `get-range` clean errors (`record access is not supported for signal-sf containers ...`, `signal-sf blocks > 0 are not standalone-decodable ...`), `info` on a footer-overflow container (`CodecError.Invalid { reason: footer length mismatch }`), `raw_len` DoS (`CodecError.Invalid { reason: raw length exceeds block size }`), corrupted SFSH rANS table (`CodecError.Invalid { reason: bad rANS freq table }`), corrupted SLVL table/metadata (`CodecError.Invalid { reason: levels length mismatch }`), corrupted SDW1 payload (`CodecError.Truncated`), corrupted FQZ4 (cm) payload (`CodecError.Invalid { reason: fastq cm }`), oversized BAM/VCF/BED/FASTQ record (`CodecError.TooLarge`), `verify` on a corrupted container (exit 1, `blocks_failed: 1`, `checksum_mismatch`) |
| 2 | Usage error | No args, unknown command (`ontzip: unknown command: frobnicate`), unknown codec (`ontzip: unknown codec: nope`), unknown signal mode (`ontzip: unknown signal mode: bogus (expected max\|fast\|rice\|levels\|speed\|speed-rice\|edge\|scm\|scm2\|scm3\|fst2)`), bad block size (`ontzip: block size out of range (1024..67108864): 100`), missing operand, unknown option, same input/output file (`ontzip: input and output are the same file: <path>`; input preserved), `table --threads`/`--ref`/`--mode sam`, gzip + `--ref`/`fastq-cons`/`fastq-nn`, `info --json/--deep/--ref/--index -`, `--ref` with incompatible codec, `--ref` with `fastq-nn`, `--model` without `fastq-nn`/`signal-sf`/`fast5-sf`/`slow5-sf`, `fast5`/`slow5` `--ref`/`--signal-mode`, `--chunk-bases` with non-fastq-nn codecs, `--random-access` with other codecs, `fast5-sf`/`slow5-sf` without `--model`, CRAM input passed to `enc` (`CRAM input is decode-only`), `--codec cram` without `--ref`, CRAM encode from stdin (`CRAM encode requires a BAM file path (stdin not supported)`), `--codec signal-sf` without `--model` (`--codec signal-sf requires --model <path>`), `info --deep` on an SF container, `--profile`/`--verify`/`--index`/`--ref` with `--codec signal-sf`, SF `--sf-lr`/`--sf-decay`/`--sf-ad-lr-w` out of 0..1, `--sf-bias-mode` out of 0..23, or `--sf-ad-group-mode` out of -1..23 |
| 101 | Internal trap (bug) | Bounds/overflow/assertion failure in Blood; must never occur on malformed input (fuzz-tested) |

On any non-zero exit, a diagnostic is written to stderr and no unverified decoded bytes are
emitted. A checksum failure aborts with `CodecError.ChecksumMismatch`.

## Container info

`ontzip info <file>` prints the file header, block table, footer summary, format, record-index
status, and integrity summary. Verified output on a 6-byte STORE container (`enc --codec store
--block-size 1024`, 2026-12-28):

```
file: /tmp/ontzip-w2b/doc_small.ontz
size: 118 bytes
schema: ontzip.info.v1 (v1)
format: ONTZ v1
codec: store (0)
flags: 1 (index: yes)
block_size: 1024
blocks: 1
raw_bytes: 6
payload_bytes: 6
ratio: 0.051x (raw/container)
codec_blocks: store=1 signal=0 fastq=0 delta=0 pod5=0 bam=0 vcf=0 bam2=0 bed=0 cram=0 fastq_nn=0
format: generic
footer: valid
record_index: absent
integrity: header_ok=true footer_ok=true block_headers_ok=true payloads_verified=false blocks_ok=0 blocks_failed=0
blocks:
  seq=0 offset=16 codec=store flags=0 raw=6 comp=6 crc=353dd8be magic= ver=0 access=block
```

`info --json` emits the same data as `ontzip.info.v1` (see [PLATFORM.md](PLATFORM.md) for the
full schema). `info --deep` decodes every block, verifies payload checksums, and adds format
stats (`records`, `bases`, `samples`, `reads`); `--ref` supplies a reference for BAM/FQZR deep
decode; `--index` selects a sidecar record index (otherwise `<file>.oidx` is auto-detected).
`info` validates the file header CRC, block header CRCs/sequence/offsets, and footer
CRC/entries. Without `--deep` it does not read block payloads: a container with a corrupted
payload reports metadata (exit 0), while `dec` and `verify` verify each block's comp CRC32C,
raw CRC32C, and raw XXH64 and fail with `CodecError.ChecksumMismatch` (exit 1).

Fields:

- `schema`: `ontzip.info.v1 (v1)`.
- `codec`: file header codec (`auto (255)`, `store (0)`, `signal (1)`, `fastq (2)`, `delta (3)`,
  `pod5 (4)`, `bam (5)`, `vcf (6)`, `bam2 (7)`, `fast5 (8)`, `slow5 (9)`, `bed (10)`,
  `cram (11)`, `fastq-nn (12)`, `signal-sf (13)`).
- `flags`: file header flags; `index: yes` when `FLAG_INDEX` (bit 0) is set.
- `raw_bytes` / `payload_bytes`: sum of block `raw_len` / `comp_len`.
- `ratio`: `raw_bytes / file size` (includes headers/footer).
- `codec_blocks`: count of blocks per codec ID (`store`, `signal`, `fastq`, `delta`, `pod5`,
  `bam`, `vcf`, `bam2`, `bed`, `cram`, `fastq_nn`). For `fastq-nn` containers the blocks are
  STORE chunks of the FQZ9 archive (`store=N`, `fastq_nn=0`); `format.payload_magic` is `FQZ9`
  and `--deep` decodes the archive to report FASTQ `records`/`bases`.
- `format`: detected payload format (`generic`, `ontr`, `fastq`, `pod5`, `bam`, `cram`, `vcf`,
  `bed`, `parquet`, `pqt0`); POD5 reports `payload_magic=P5MD`, `container_codec_id=1`,
  `container_codec=signal`.
- `footer`: `valid` (index present and CRC/entries checked) or `absent` (stream mode).
- `record_index`: `present`/`absent` (plus `path`, `format`, `dir_mode`, `records`, `read_ids`
  when present).
- `integrity`: `header_ok`, `footer_ok`, `block_headers_ok`, `payloads_verified`, `blocks_ok`,
  `blocks_failed` (`payloads_verified=true` only with `--deep`).
- Per-block line: `seq`, file `offset` of the 40-byte frame header, `codec`, `flags`, `raw`,
  `comp`, `crc` (raw CRC32C hex), `magic` (payload magic), `ver` (payload version), `access`
  (random-access class: `block`, `sequential`, etc.).

For a stream-mode file (`flags=0`, no footer), `info` scans block frames sequentially and reports
`footer: absent`. `info -` reads the container from stdin (text path; `--json`/`--deep`/`--ref`/
`--index` on stdin are rejected with exit 2).

## Examples

### Verified today (STORE / DELTA)

```sh
# Generic file round-trip
./build/ontzip enc --codec delta --block-size 8M --threads 4 in.bin out.ontz
./build/ontzip info out.ontz
./build/ontzip dec --threads 4 out.ontz out.dec
cmp in.bin out.dec && echo "bit-exact"

# Pipe round-trip with SHA-256 verification (no temp files)
./build/ontzip enc --codec delta --block-size 8M corpora/signal_subset.ontr - \
  | ./build/ontzip dec - - \
  | sha256sum
sha256sum corpora/signal_subset.ontr

# Benchmark in memory (single-thread + multi-thread, round-trip verified)
./build/ontzip bench --codec delta --block-size 8M --threads 4 corpora/signal_subset.ontr
gzip -dc corpora/gm24631_271.fastq.gz \
  | ./build/ontzip bench --codec delta --block-size 8M --threads 4 -

# Self-test
./build/ontzip selftest
```

Example `bench` output (signal corpus, DELTA fallback, 2026-12-25 21:55 UTC):

```
bench: corpora/signal_subset.ontr
codec: delta (requested)
block_size: 8388608
blocks: 17
raw_bytes: 138208120
container_bytes: 73281262
ratio: 1.886x
codec_blocks: store=0 signal=0 fastq=0 delta=17
single_thread: enc 136.3 MB/s, dec 299.4 MB/s
multi_thread (4): enc 672.7 MB/s, dec 632.7 MB/s
peak_rss: 585.3 MB
round_trip: OK (CRC32C + XXH64 + memcmp)
```

### Signal (ONTR v1)

```sh
# Default auto mode on ONTR = signal-fast (dwell, SDW1)
./build/ontzip enc --codec auto corpora/signal_subset.ontr signal.ontz
./build/ontzip info signal.ontz
./build/ontzip dec signal.ontz signal.dec.ontr
cmp corpora/signal_subset.ontr signal.dec.ontr && echo "bit-exact"

# Explicit modes: signal = max (SEDG < 24 MiB; SCM3 >= 24 MiB), signal-fast = dwell (SDW1),
# signal-rice = rice (SFST), signal-levels = 540-context rANS (SLVL), signal-speed = SFSH rANS compact,
# signal-speed-rice = SFSH Rice, signal-edge = SEDG, signal-scm = alias for max (SEDG/SCM3)
./build/ontzip enc --codec signal corpora/signal_subset.ontr signal_max.ontz
./build/ontzip enc --codec signal --block-size 64M corpora/signal_subset.ontr signal_max64.ontz
./build/ontzip enc --codec signal-fast corpora/signal_subset.ontr signal_fast.ontz
./build/ontzip enc --codec signal-rice corpora/signal_subset.ontr signal_rice.ontz
./build/ontzip enc --codec signal-levels corpora/signal_subset.ontr signal_levels.ontz
./build/ontzip enc --codec signal-speed corpora/signal_subset.ontr signal_speed.ontz
./build/ontzip enc --codec signal-speed-rice corpora/signal_subset.ontr signal_speed_rice.ontz
./build/ontzip enc --codec signal --signal-mode fast corpora/signal_subset.ontr signal_fast2.ontz

# Pipe round-trip with SHA-256 verification (no temp files)
./build/ontzip enc --codec signal corpora/signal_subset.ontr - \
  | ./build/ontzip dec - - \
  | sha256sum
sha256sum corpora/signal_subset.ontr

# Parallel encode/decode with 16 MiB blocks
./build/ontzip enc --codec signal --block-size 16M --threads 8 corpora/signal_subset.ontr signal.ontz
./build/ontzip dec --threads 8 signal.ontz - | wc -c

# Benchmark in memory (prints signal_mode; --breakdown adds per-stage decode timings)
./build/ontzip bench --codec signal corpora/signal_subset.ontr
./build/ontzip bench --codec signal --block-size 64M corpora/signal_subset.ontr
./build/ontzip bench --codec signal-speed --threads 8 --breakdown corpora/signal_subset.ontr
./build/ontzip bench --codec signal-fast corpora/signal_subset.ontr
./build/ontzip bench --codec signal-rice corpora/signal_subset.ontr
./build/ontzip bench --codec signal-levels corpora/signal_subset.ontr
./build/ontzip bench --codec signal-speed corpora/signal_subset.ontr
./build/ontzip bench --codec signal-speed-rice corpora/signal_subset.ontr

# Fast streaming decode: signal-speed (SFSH rANS), 8T, 1-2 MiB blocks
./build/ontzip enc --codec signal-speed --block-size 2M --threads 4 corpora/signal_subset.ontr /tmp/spd2.ontz
./build/ontzip dec --threads 8 /tmp/spd2.ontz - | shasum -a 256

# FST2 fast high-ratio tier (Wave 8A; magic FST2, codec ID 1; --signal-mode fst2)
./build/ontzip enc --codec signal-fst2 --block-size 8M --threads 8 corpora/wave2/plasmid_subset.ontr plasmid_fst2.ontz
./build/ontzip dec --threads 8 plasmid_fst2.ontz plasmid_fst2.dec.ontr
cmp corpora/wave2/plasmid_subset.ontr plasmid_fst2.dec.ontr && echo "bit-exact"
./build/ontzip enc --codec signal --signal-mode fst2 --block-size 1M corpora/signal_subset.ontr sig_fst2.ontz
./build/ontzip verify sig_fst2.ontz
# POD5 input: FST2 inside the native POD5 container (P5SG blocks carry FST2 payloads)
./build/ontzip enc --codec pod5 --signal-mode fst2 --block-size 8M --threads 8 corpora/wave2/plasmid_556.pod5 plasmid_fst2.pod5.ontz
./build/ontzip dec --threads 8 plasmid_fst2.pod5.ontz plasmid_fst2.dec.pod5
shasum -a 256 corpora/wave2/plasmid_556.pod5 plasmid_fst2.dec.pod5
./build/ontzip bench --codec signal-fst2 --block-size 8M --threads 8 corpora/wave2/plasmid_subset.ontr
./build/ontzip bench --codec pod5 --signal-mode fst2 --block-size 8M --threads 8 corpora/wave2/plasmid_556.pod5
```

### FASTQ

```sh
# Stream from gzip into ONTZ (never write the decompressed FASTQ to disk)
gzip -dc corpora/gm24631_271.fastq.gz \
  | ./build/ontzip enc --codec fastq --threads 4 - reads.ontz
# --codec auto on FASTQ also emits FASTQ blocks (87,700,166 B from 246,637,171 B, 2.81x at 8 MiB)
# Larger blocks use FQZ4 v2 (static rANS): 64M -> 85,626,905 B (FQZ4 v1 (cm) historical: 16M 83,059,897 B; 32M 82,764,716 B; 64M 82,311,743 B)
# (FQZ3 fallback: 16M 86,521,250 B; 32M 85,690,004 B; 64M 85,036,759 B)
gzip -dc corpora/gm24631_271.fastq.gz \
  | ./build/ontzip enc --codec fastq --block-size 64M --threads 4 - reads64.ontz

# Decode to a gzip stream and verify the decompressed bytes
./build/ontzip dec --threads 4 reads.ontz - \
  | gzip -c \
  | gzip -dc \
  | sha256sum
gzip -dc corpora/gm24631_271.fastq.gz | sha256sum

# Benchmark in memory (stdin input)
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 16M --threads 4 -
```

### POD5 → ONTR → ONTZ

```sh
# Convert POD5 to ONTR v1 (verified: --stride 4 reproduces signal_subset.ontr byte-exactly)
./build/ontzip pod5-to-ontr corpora/chrom_acc_576.pod5 /tmp/subset.ontr --stride 4
cmp /tmp/subset.ontr corpora/signal_subset.ontr && echo "byte-exact"
rm -f /tmp/subset.ontr

# Full file, then compress the signal
./build/ontzip pod5-to-ontr corpora/chrom_acc_576.pod5 chrom_acc_576.ontr
./build/ontzip enc --codec signal --threads 8 chrom_acc_576.ontr chrom_acc_576.ontz
./build/ontzip dec --threads 8 chrom_acc_576.ontz - | wc -c
```

(`chrom_acc_576.ontr` is ~565 MB raw; keep it out of the repo and delete it after use.
`tools/pod5_reader.c` also provides a standalone C converter with `--info`, `--vbz-bench`, and
`--vbz-roundtrip`; see the POD5 report.)

### Wave 2 corpora and baselines

```sh
# Wave 2 corpora (corpora/wave2/, gitignored; workspace 3.2 GB < 4.8 GB cap)
#   zymo_gut_200k.fastq.gz (711,760,223 raw B, 200,000 reads, 317,695,885 bases)
#   bact_16s_barcode05.fastq (1,039,248,644 raw B, 334,571 reads, 512,598,331 bases)
#   demo_tumor.bam / demo_normal.bam / demo.bam + chr20.fna / demo.fasta
#   plasmid_556.pod5 (556,222,416 B, 208 reads, 654,130,945 samples)

# Run Wave 2 baselines via the harness (writes experiments/bench/results.json + leaderboard)
export PATH="$HOME/.homebrew/bin:$PATH"
tools/bench.sh baselines --only wave2 --timeout 7200
tools/bench.sh baselines --only fastq_zymo   # zstd -22, gzip -9, BGZF, SPRING, CoLoRd
tools/bench.sh baselines --only fastq_16s
tools/bench.sh baselines --only bam          # BGZF + CRAM v3.1 (samtools 1.25)
tools/bench.sh baselines --only pod5         # VBZ, FLAC -8, zstd -22 raw int16
tools/bench.sh verify                        # Wave 1 + Wave 2 reference bytes
tools/bench.sh leaderboard

# Raw baseline commands (same as the harness templates)
samtools view -b -@ 0 -o out.bam corpora/wave2/demo_tumor.bam
samtools view -b -O bam,level=9 -@ 0 -o out9.bam corpora/wave2/demo_tumor.bam
samtools view -C -T corpora/wave2/chr20.fna -O cram,version=3.1 -@ 0 -o out.cram corpora/wave2/demo_tumor.bam
samtools view -C -T corpora/wave2/chr20.fna -O cram,version=3.1,level=9 -@ 0 -o out9.cram corpora/wave2/demo_tumor.bam
samtools view -T corpora/wave2/chr20.fna out.cram | sha256sum   # == samtools view demo_tumor.bam | sha256sum
# demo.bam uses -T corpora/wave2/demo.fasta (chr6/chr20/chrM)

# POD5 signal baselines: VBZ sum via pod5-python; FLAC -8 / zstd -22 on raw int16 streamed from .pod5
flac -8 --force-raw-format --endian=little --sign=signed --channels=1 --bps=16 --sample-rate=5000 -c -
zstd --ultra -22 -T1 -c -

# Specialized FASTQ baselines (arm64 source builds in ~/.local/ontzip-tools/bin/)
~/.local/ontzip-tools/bin/spring-arm64 -c -i corpora/wave2/zymo_gut_200k.fastq.gz -o zymo.spring -g -l -t 1 -w ~/.local/ontzip-tools/spring-work
~/.local/ontzip-tools/bin/spring-dec zymo.spring - | sha256sum   # FAIL on zymo: 38,118 headers corrupted at '@'
~/.local/ontzip-tools/bin/colord-arm64 compress-ont -q org -p memory -t 4 corpora/wave2/zymo_gut_200k.fastq.gz zymo.colord
~/.local/ontzip-tools/bin/colord-dec zymo.colord - | sha256sum   # PASS (183,765,606 B)
```

Wave 2 baseline results (CoLoRd 183,765,606 B zymo / 310,677,652 B 16S; SPRING FAIL on zymo,
348,765,696 B 16S; CRAM v3.1 level 9 109,816,467 / 48,047,252 / 53,724,957 B; FLAC -8
553,602,435 / 242,558,776 B; VBZ 553,997,927 / 244,780,185 B; zstd -22 raw int16 288,690,528 B
chrom) are in [BENCHMARKS.md](BENCHMARKS.md) and
`docs/benchmarks/wave2_baselines.md`.

### Wave 2 codecs

```sh
# Native BAM codec (BAMZ): --ref optional; decoded BAM is uncompressed BAM (SAM SHA-256 match)
./build/ontzip enc --codec bam --ref corpora/wave2/chr20.fna corpora/wave2/demo_tumor.bam tumor.bam.ontz
./build/ontzip dec --ref corpora/wave2/chr20.fna tumor.bam.ontz tumor.dec.bam
samtools view tumor.dec.bam | shasum -a 256   # == samtools view demo_tumor.bam | shasum -a 256
./build/ontzip enc --codec bam corpora/wave2/demo_normal.bam normal.bam.ontz   # no-ref
# demo.bam uses --ref corpora/wave2/demo.fasta (chr6/chr20/chrM)
# Results: --ref 107,038,839 / 47,425,190 / 38,859,980 B; no-ref 114,758,168 / 51,427,738 / 39,407,476 B

# SCM2 signal codec (read-clustered contexts + 4-lane SIMD; default 64M blocks)
./build/ontzip enc --codec signal-scm2 corpora/signal_subset.ontr sig_scm2.ontz
./build/ontzip bench --codec signal-scm2 --block-size 64M --threads 4 corpora/signal_subset.ontr
# Results: 56,055,846 B = 6.490 b/s integrated; CLI 64M 56,092,001 B; dec 217.3 MB/s 1T integrated
# (Wave 2D1 v3 kernel: 64M 1T 0.40 s user = 345 MB/s, 4.757B instructions; 4T 0.43 s user)

# Native .pod5 end-to-end (byte-identical SHA-256 round-trip; auto-detected by --codec auto)
./build/ontzip enc --codec pod5 corpora/wave2/plasmid_556.pod5 plasmid.ontz
./build/ontzip info plasmid.ontz
./build/ontzip dec plasmid.ontz plasmid.dec.pod5
shasum -a 256 corpora/wave2/plasmid_556.pod5 plasmid.dec.pod5
# Results (SCM3): plasmid 511,722,541 B (6.2583 b/s, -7.63% vs VBZ); chrom 230,175,242 B (6.5124 b/s) at 8M /
# 229,329,414 B (6.4885 b/s) at 64M; historical SEDG 8M: plasmid 514,970,977 B, chrom 230,234,889 B

# Reference-guided FASTQ (--ref <ref.fa>, FQZR payload; extracted FASTQ from BAMs or FASTQ files)
./build/ontzip enc --codec fastq --ref corpora/wave2/chr20.fna demo_tumor.fastq tumor.fq.ontz
./build/ontzip dec --ref corpora/wave2/chr20.fna tumor.fq.ontz tumor.fq.dec
# Results: demo_tumor 117,395,892 B (4.2408 b/b, seq 0.3905); demo_normal 51,050,705 B;
# demo 40,190,961 B; gm24631 87,195,811 B (5.6706 b/b)

# FQZ4 v2 (static rANS, same FQZ4 magic version 2; v1 blobs still decode)
./build/ontzip enc --codec fastq --block-size 32M --threads 1 corpora/wave2/zymo_gut_200k.fastq.gz zymo.ontz
# Results: gm24631 single-block 84,033,924 B (5.4650 b/b, dec 99.0 MB/s); zymo single-block
# 173,646,091 B (4.373 b/b, -5.51% vs CoLoRd); CLI 32M 86,705,712 / 185,447,570 B

# Learned/neural signal experiment (not integrated; experiments/sig-neural/)
cd experiments/sig-neural && blood build -o sig_neural && ./sig_neural
# Results: signal_subset 55,737,508 B = 6.4532 b/s (-0.595% vs SCM1, -6.84% vs VBZ)

# Native VCF codec (VCF4; auto-detects .vcf/.vcf.gz; lossless for arbitrary VCF text)
./build/ontzip enc --codec vcf --threads 4 corpora/wave2/giab_hg001_happy.vcf.gz happy.ontz
./build/ontzip dec --threads 4 happy.ontz - | shasum -a 256   # de5edef1… matches raw
./build/ontzip enc --codec vcf --block-size 64M --threads 4 corpora/wave2/giab_hg001_happy.vcf.gz happy64.ontz
# Results: 20,599,546 B payload / 20,601,834 B container at 32M (35 blocks, 28.1409 bits/record,
# 56.324x raw, -79.862% vs BGZF, -69.016% vs zstd -19, -2.052% vs VCF3); 64M 20,592,424 B payload /
# 20,593,624 B container (18 blocks); streaming 4T GIAB enc 5.19 s / dec 3.96 s under load; --codec auto same.
# SV VCFs: Tier 1 10,468,826 B payload / 10,469,194 B container (-59.324% vs BGZF, -0.033% vs VCF3); SUP
# 20,638,834 B payload / 20,639,970 B container (-53.135% vs BGZF, -0.009% vs VCF3). Legacy
# VCF3/VCF2/VCF1 payloads decode (decode-only); VCF3 archives remain byte-identical.

# Native BED codec (BEDZ v2; plain BED or gzip/BGZF input; codec ID 10, format ID 8)
./build/ontzip enc --codec bed --threads 4 corpora/wave4/bed/giab_hg001_happy.bed happy.bed.ontz
./build/ontzip dec --threads 4 happy.bed.ontz - | shasum -a 256   # 8ec49d7a… matches raw
./build/ontzip enc --codec bed --threads 4 corpora/wave4/corpus/chrom_acc_pba15156_pileup_A0.bed.gz pileup.ontz
./build/ontzip dec --threads 4 pileup.ontz - | shasum -a 256      # acff2922… matches gzip -dc
./build/ontzip enc --codec auto corpora/wave4/corpus/hg001_calls.bed calls.ontz   # auto-detected BED
./build/ontzip bench --codec bed --threads 4 corpora/wave4/bed/giab_hg001_happy.bed
# Results: GIAB BED 166,794,900 -> 10,745,551 B BEDZ / 10,745,826 B root ONTZ (5 blocks, 15.522x raw,
# -66.090% vs zstd -19, -73.814% vs gzip -9, -5.236% vs BEDZ v1); BED18 pileup 417,539,127 raw /
# 55,948,955 BGZF -> 7,133,924 B BEDZ / 7,134,583 B root ONTZ (13 blocks, 58.529x raw, -81.561% vs
# zstd -19, -86.764% vs gzip -9, -87.249% vs original BGZF, -32.234% vs BEDZ v1).
# gzip/BGZF BED input is stored decompressed; dec emits plain BED (logical lossless); legacy
# BEDZ v1 archives decode (decode-only).

# Parquet table mode (tools/parquet_ontz.py + ontzip table enc|dec; PQTZ/FQZ4/BAMZ routing)
~/.local/ontzip-venv/bin/python tools/parquet_ontz.py table-enc --in gm.parquet --out gm.pqt.ontz
./build/ontzip table enc --mode auto happy_200k.pqt0 happy.pqtz
./build/ontzip table dec happy.pqtz happy.dec.pqt0
# Results: happy_200k.pqt0 46,308,825 -> 2,679,418 B (PQTZ, SHA-256 e4960af6… matches);
# FASTQ table FQZ4 84,034,209 B archive / 84,033,981 B core (-11.3% vs Parquet L19), PQTZ 85,824,761 B;
# SAM table BAMZ no-ref 117,063,668 B archive / 117,063,008 B core (-10.0% vs Parquet L19),
# --ref 109,755,205 B archive / 109,754,545 B core (-15.6% vs Parquet L19; -0.06% vs CRAM v3.1 L9)
# table rejects --threads, --ref, and unknown --mode values (including sam) with exit 2.
```

### Wave 3 codecs

```sh
# SCM3 signal codec (per-block context granularity modes 0=1080..3=120; default 8M on ONTR)
./build/ontzip enc --codec signal-scm3 --block-size 64M --threads 4 corpora/signal_subset.ontr sig_scm3.ontz
./build/ontzip dec --threads 4 sig_scm3.ontz - | shasum -a 256   # b647f6ca… matches corpus
./build/ontzip bench --codec signal-scm3 --block-size 64M --threads 4 corpora/signal_subset.ontr
# Results: SCM3 64M 56,092,001 B = 6.4942 b/s (v3 kernel dec 345 MB/s 1T / 0.40 s user, 4T 0.40 s user);
# 8M 56,307,718 B = 6.5192 b/s (v3 kernel dec 256 MB/s 1T / 0.54 s user, 4T 0.52 s user)

# Native .pod5 with SCM3 (--codec pod5 routes P5SG to SCM3; byte-identical SHA-256 round-trip)
./build/ontzip enc --codec pod5 --threads 4 corpora/wave2/plasmid_556.pod5 plasmid.ontz
./build/ontzip dec --threads 4 plasmid.ontz plasmid.dec.pod5
shasum -a 256 corpora/wave2/plasmid_556.pod5 plasmid.dec.pod5
./build/ontzip enc --codec pod5 --block-size 64M --threads 1 corpora/chrom_acc_576.pod5 chrom64.ontz
# Results: plasmid 511,722,541 B = 6.2583 b/s (-7.63% vs VBZ, -7.56% vs FLAC -8);
# chrom 230,175,242 B = 6.5124 b/s at 8M / 229,329,414 B = 6.4885 b/s at 64M

# Legacy zstd 1.5.0 POD5 (HG002 written by pod5 0.2.7; byte-exact round-trip)
./build/ontzip enc --codec pod5 --block-size 64M --threads 4 corpora/wave4/corpus/hg002_paw71238_10.pod5 hg002.ontz
./build/ontzip dec --threads 4 hg002.ontz - | shasum -a 256   # cf1ea546… matches input
# Results: 447,939,273 B at 64M (6.4725 b/s, -6.31% vs VBZ, -5.54% vs FLAC -8);
# 8M 449,754,503 B (6.4988 b/s, -5.93% vs VBZ, -5.16% vs FLAC -8)

# FQZ5 high-coverage overlap/consensus FASTQ codec (--codec fastq-cons, alias fqz5; 64M blocks)
./build/ontzip enc --codec fastq-cons --block-size 64M --threads 4 corpora/wave2/zymo_gut_200k.fastq.gz zymo.fqz5.ontz
./build/ontzip dec --threads 4 zymo.fqz5.ontz - | shasum -a 256   # 4fb5bda6… matches corpus
./build/ontzip enc --codec fqz5 --block-size 64M --threads 4 corpora/wave2/bact_16s_barcode05.fastq 16s.fqz5.ontz
# Results: zymo 168,120,059 B (4.234 b/b, -8.51% vs CoLoRd, -18.97% vs SPRING);
# 16S 304,824,907 B (4.757 b/b, -1.88% vs CoLoRd, -12.60% vs SPRING); enc/dec 3.9–5.4 MB/s

# FQZ9 neural-quality FASTQ codec (--codec fastq-nn, alias fqz9; whole-file archive)
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip enc --codec fastq-nn --threads 4 - gm.fqz9.ontz
./build/ontzip dec --threads 4 gm.fqz9.ontz - | shasum -a 256   # 417e1b94… matches corpus
gzip -dc corpora/wave2/zymo_gut_200k.fastq.gz | ./build/ontzip enc --codec fastq-nn --model models/zymo_fast2_dim2n_h192_all.bin --threads 4 - zymo.fqz9.ontz
./build/ontzip enc --codec fastq-nn --model models/16s_fast2x2_h192_all.bin --threads 4 corpora/wave2/bact_16s_barcode05.fastq 16s.fqz9.ontz
./build/ontzip verify gm.fqz9.ontz
./build/ontzip info --deep gm.fqz9.ontz
# Random access (FQZ9 v2 chunked archive + sidecar index):
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip enc --codec fastq-nn --random-access --index --threads 4 - gm.ra.ontz
./build/ontzip get-record gm.ra.ontz 100 rec.fastq
./build/ontzip get-read gm.ra.ontz <uuid> read.fastq
./build/ontzip get-range gm.ra.ontz 1000000 4096 slice.fastq
# Reference-relative FQZ9 v3 (--ref + external minimap2 ONT PAF with cs:Z: short tags):
minimap2 -x map-ont -t 4 -c --cs=short --secondary=no GRCh38_no_alt.fna gm24631.fastq > gm.paf
./build/ontzip enc --codec fastq-nn --ref GRCh38_no_alt.fna --paf gm.paf --threads 4 gm24631.fastq gm.v3.ontz
./build/ontzip dec --ref GRCh38_no_alt.fna --threads 4 gm.v3.ontz - | shasum -a 256
./build/ontzip verify --ref GRCh38_no_alt.fna gm.v3.ontz
./build/ontzip info --deep --ref GRCh38_no_alt.fna gm.v3.ontz
./build/ontzip index build gm.v3.ontz gm.v3.oidx --ref GRCh38_no_alt.fna
./build/ontzip get-record gm.v3.ontz 100 rec.fastq --index gm.v3.oidx --ref GRCh38_no_alt.fna
# Results (GRCh38 no-alt .fna): gm 54,253,769 B (3.5285 b/b, -29.01% vs FQZ10);
# hg002 4,146,680 B (6.1847 b/b); seq/qual/model sections byte-identical to B10;
# decode/verify/info --deep/index/get-* require the same reference FASTA
# Results: gm 77,103,847 B (5.0144 b/b, -5.81% vs FQZ5, -9.37% vs SPRING);
# zymo 155,630,021 B (3.9190 b/b, -15.31% vs CoLoRd, -7.43% vs FQZ5);
# 16S 287,299,511 B (4.4838 b/b, -7.52% vs CoLoRd, -5.75% vs FQZ5);
# enc/dec 0.961/1.071 MB/s 4T (gm), 1.305/1.407 (zymo),
# 0.990/1.112 (16S); whole-file memory
# v2 random access (gm, --random-access --index --threads 4): 78,225,912 B container
# (archive 78,225,224 B, 10 blocks, 120 chunks, 5.0873 b/b, +1.455% vs v1), enc 169.1 s /
# 1.459 MB/s, dec 174.8 s / 1.411 MB/s, sidecar 106,084 B (3,886 records), get-record 0.9 s,
# get-read 0.87 s, get-range 0.95 s, all byte-exact; SHA-256 417e1b94… match

# BAMZ v1 rANS fast path (--codec bam; dec 222 MB/s 1T / 570 MB/s 4T)
./build/ontzip enc --codec bam --ref corpora/wave2/chr20.fna --threads 4 corpora/wave2/demo_tumor.bam tumor.bam.ontz
./build/ontzip dec --ref corpora/wave2/chr20.fna --threads 4 tumor.bam.ontz tumor.dec.bam
# Results: --ref 109,754,801 / 48,523,856 / 38,859,980 B (+2.54% / +2.32% / 0% vs old range-coded
# 107,038,839 / 47,425,190 / 38,859,980 B, which still decode); no-ref normal 52,358,745 B

# BAMZ v5 max-compression codec (--codec bam2, codec id 7; quality model v5 + LZMA global
# AUX + reference-aligned soft clips + v5 columnar sections, B4 container, slow)
./build/ontzip enc --codec bam2 --ref corpora/wave2/chr20.fna --threads 4 --block-size 32M corpora/wave2/demo_tumor.bam tumor.b2.ontz
./build/ontzip dec --ref corpora/wave2/chr20.fna --threads 4 tumor.b2.ontz tumor.b2.dec.bam
samtools view tumor.b2.dec.bam | shasum -a 256   # == samtools view demo_tumor.bam | shasum -a 256
# Results (32 MiB blocks, 4T, Wave 6B): tumor 92,389,944 B (12 blocks, 3.2924 b/base,
# -16.17% vs CRAM v3.1, -1.23% vs BAMZ v4, -2.76% vs BAMZ v3; target <= 92,604,959 B met by
# 215,015 B); normal 41,968,121 B (-1.17% vs v4 42,465,081 B); demo 30,354,204 B (-2.81% vs v4 31,230,633 B); decoded raw BAM
# SHA-256 tumor a1258890… / normal 656f95f8… / demo cdb6ed56… match. Encode/decode timings under
# concurrent host load and v4 historical numbers are in docs/BENCHMARKS.md.
# Payload version 6 current; legacy v2/v3/v4/v5 blocks decode (decode-only). Multi-block BAM2
# containers are supported end-to-end: block 0 carries the global AUX + cross-block dedup
# plan, and blocks > 0 decode standalone by reading block 0 plus any primary blocks they
# reference (verify, info --deep, index build, get-block/get-record/get-region, bam2sam,
# dec, recover, and bench-recovery all work on multi-block containers). Wave 8E fixed the
# v5 multi-block decode path (AUX delta self-append use-after-free; primary blocks now apply
# the container dedup plan) and the BAMZ v6 MM6 cross-block primary dependency resolution
# (bamz2_block_primaries collects transitive MM6 kind-2 primary blocks), decoder-only.
# `recover --rebuild` on a BAM2 container with dropped blocks writes a container whose block-0
# global block count no longer matches the recovered block count, so `verify` reports it as
# invalid (bench-recovery marks `rebuilt_ok: false` for those variants).

# SF neural signal codec (--codec signal-sf, codec id 13; model embedded in bitstream)
./build/ontzip enc --codec signal-sf --model src/signal/sf/models/model_ss_128.sfm --sf-lr 0.003 --threads 4 corpora/signal_subset.ontr sig_sf.ontz
./build/ontzip dec --threads 4 sig_sf.ontz - | shasum -a 256   # b647f6ca… matches corpus
./build/ontzip enc --codec signal-sf --model src/signal/sf/models/model_fast64.sfm --threads 4 corpora/wave2/plasmid_556.pod5 plasmid_sf.ontz
./build/ontzip dec --threads 4 plasmid_sf.ontz plasmid_sf.pod5
shasum -a 256 corpora/wave2/plasmid_556.pod5 plasmid_sf.pod5   # 342d303b… matches
./build/ontzip info plasmid_sf.ontz
./build/ontzip enc --codec signal-sf --model src/signal/sf/models/model_plasmid_v3.sfm --sf-ad-lr-w 0.000001 --sf-ad-group-mode 1 --threads 8 corpora/wave2/plasmid_556.pod5 plasmid_v3.ontz
./build/ontzip dec --threads 8 plasmid_v3.ontz plasmid_v3.pod5
./build/ontzip bench --codec signal-sf --model src/signal/sf/models/model_fast64.sfm --threads 4 tests/fixtures/pod5/tiny_vbz.pod5
# Results (v3 codec; Wave 5D 2026-12-29, 4T for the three smaller runs, 8T for plasmid v3;
# host load 23-96; pre-Wave 5D baseline in parentheses): signal_subset 55,669,815 B =
# 6.4454 b/s (-6.95% vs VBZ, -0.75% vs SCM3; ss_128, lr 0.003; container SHA 3b5c1310…
# identical; 33.5 s enc / 113.5 s dec wall, 61.0 / 58.8 s user; baseline 12.7 / 13.6 s);
# plasmid fast64 502,486,508 B = 6.1454 b/s (-9.30% vs VBZ, -1.80% vs SCM3; 93 blocks;
# container SHA 82efc046… identical; 435 s / 194 s wall, 322.5 / 303.1 s user; baseline
# 80.3 / 85.8 s); chrom chrom_128 226,750,552 B = 6.4155 b/s (-7.37% vs VBZ, -1.12% vs
# SCM3 64M; 75 blocks; container SHA 82308e1b… identical; 343 s / 158 s wall, 244.4 / 228.4 s
# user; baseline 52.9 / 53.2 s); plasmid v3 384x3 (ad_lr_w 1e-6, ad_group_mode 1, 8T)
# 498,773,529 B = 6.09998 b/s (-9.97% vs VBZ, -2.53% vs SCM3, -0.74% vs v2 fast64; 93 blocks;
# container SHA 8146a4c7… identical; 1209 s enc / 1072 s dec wall under load 32-90,
# 4379 / 4264 s user = 2.39 / 2.45 MB/s raw signal at 8T-equivalent; baseline 2889.1 / 2873.7 s
# = 0.454 MB/s at load 5-7; decoded SHA 342d303b… matches). Rebased build (load ~2)
# re-verified all four container/decoded SHAs identical; plasmid v3 531 s enc / 527 s dec
# wall = 2.46 / 2.48 MB/s (2.98 / 2.96 MB/s 8T-equiv). Model is embedded in the
# bitstream: dec needs no --model; info --deep is rejected for SF containers (exit 2).
# Wave 8B streaming (2026-12-31): POD5 containers stream in block order (window = 2*threads
# blocks); full plasmid v3 8T max RSS 4.00 GB -> 1.22 GB encode / 2.22 GB -> 0.58 GB decode
# (peak footprint 0.59 / 0.65 GB), container 8146a4c7... and decoded 342d303b... unchanged;
# ONTR remains whole-file (signal_subset 365 MB enc / 215 MB dec; container 3b5c1310... and
# decoded b647f6ca... unchanged). SME batch-16 SMOPA SF decode was tested and rejected
# (experiments/sme-sf/: plasmid v3 hybrid 1.18x user / 1.14x cycles; ss_128 0.97x).

# FAST5 (F5Z2/F5Z3) and SLOW5/BLOW5 (B5Z2/B5Z3) whole-file codecs
./build/ontzip enc --codec fast5 --threads 4 tests/fixtures/fast5/ssm1.fast5 ssm1.ontz
./build/ontzip dec ssm1.ontz ssm1.dec.fast5
shasum -a 256 tests/fixtures/fast5/ssm1.fast5 ssm1.dec.fast5   # byte-exact
./build/ontzip enc --codec fast5-sf --model src/signal/sf/models/model_fast64.sfm --threads 4 tests/fixtures/fast5/ssm1.fast5 ssm1.sf.ontz
./build/ontzip info ssm1.sf.ontz   # payload_magics: F5Z3=1, access=record
./build/ontzip enc --codec slow5 --threads 4 tests/fixtures/slow5/exp_1_lossless.slow5 exp.ontz
./build/ontzip enc --codec blow5 --threads 4 tests/fixtures/slow5/exp_1_lossless_zstd_svb_v0.2.0.blow5 exp.b5.ontz
./build/ontzip dec exp.b5.ontz exp.b5.dec.blow5
shasum -a 256 tests/fixtures/slow5/exp_1_lossless_zstd_svb_v0.2.0.blow5 exp.b5.dec.blow5
./build/ontzip bench --codec fast5 tests/fixtures/fast5/ssm1.fast5
# Random access (sidecar read index):
./build/ontzip enc --codec fast5 --index tests/fixtures/fast5/ssm1.fast5 ssm1.idx.ontz
./build/ontzip get-record ssm1.idx.ontz 0 signal0.bin      # raw Signal int16 LE bytes
./build/ontzip get-read ssm1.idx.ontz bc5615d7-dc94-4315-9cf1-5112555c19d1 signal0b.bin
./build/ontzip enc --codec slow5 --index tests/fixtures/slow5/exp_1_lossless.slow5 exp.idx.ontz
./build/ontzip get-record exp.idx.ontz 0 rec0.slow5
./build/ontzip get-read exp.idx.ontz a649a4ae-c43d-492a-b6a1-a5b8b8076be4 rec0b.slow5
# Results: PAF27096_pass_d9de0dac_0.fast5 149,411,680 -> F5Z2 93,610,396 B (inner 93,609,580 B,
# 12 blocks) / F5Z3 92,943,292 B on build 2112a80 (unchanged on Wave 5G; 92,945,118 B pre-2G4 SF);
# uhr_rna004_20k.blow5 719,411,836 -> B5Z2 655,480,870 B (inner version 4 structured metadata, 79 blocks;
# baseline 655,761,223 B, inner 655,756,119 B) /
# B5Z3 644,623,093 B on build 36f29713… (version 4 structured metadata; baseline 644,903,446 B on build 2112a80
# unchanged on Wave 5G, inner 644,899,152 B, 77 blocks); ONTZ framing adds 112 B for a 1-block file.
# Random access (Wave 4B): PAF FAST5 sidecar 123,955 B (4,000 reads/5 inner blocks, index
# 648 ms, get-record 0/1/1234/3999 345/105/324/101 ms); PAF BLOW5 sidecar 117,729 B (4,000
# records/5 inner blocks, index 11 ms, get-record 0/1/1234/3999 321/320/323/102 ms); ssm1
# FAST5/SLOW5 get-record 127,844 B / 255,782 B byte-exact; get-range full-decodes and slices;
# get-region fails cleanly (no region index).

# Native CRAM v3.1 v2 (--codec cram, codec id 11, format id 9; BAM file path + --ref required)
./build/ontzip enc --codec cram --ref corpora/wave2/chr20.fna --threads 4 corpora/wave2/demo_tumor.bam tumor.cram.ontz
./build/ontzip info tumor.cram.ontz
./build/ontzip dec --ref corpora/wave2/chr20.fna tumor.cram.ontz tumor.sam
samtools view -h --no-PG -T corpora/wave2/chr20.fna corpora/wave2/demo_tumor.bam | shasum -a 256
shasum -a 256 tumor.sam   # matches samtools view -h --no-PG -T ref
./build/ontzip dec --ref tests/fixtures/cram/ref.fa tests/fixtures/cram/sample_default.cram sample.sam
./build/ontzip bench --codec cram --ref corpora/wave2/demo.fasta corpora/wave2/demo.bam
# Results (8 MiB blocks, level 6 default; stream / ONTZ container): tumor 109,228,327 / 109,229,271 B
# (-0.892% vs samtools CRAM v3.1 110,211,085 B, -3.704% vs CRAM v3 113,430,267 B); normal
# 47,817,698 / 47,818,130 B (-0.805% / -3.449%); demo 39,451,337 / 39,451,705 B (-26.856% /
# -4.747%). SAM SHA-256 matches samtools on all three; writer->htslib record SHA-256 matches
# `samtools view` on the input BAM; quickcheck ok all. Encode/decode single-threaded (root bench
# tumor enc 38.4 / dec 464.8 MB/s, RSS 906.8 MB). Level 9 is optional via the native API.
# External CRAM default/bzip2/lzma decode matches samtools; archive CRAM fails cleanly with
# `unsupported block method=6` and leaves no output.

# R3 learned FASTQ quality model (experiment only, not integrated; experiments/r3-learned/)
cd experiments/r3-learned
clang -O3 -march=native -I/opt/homebrew/include -o r3codec src/r3codec.c -L/opt/homebrew/lib -llzma -lm
./r3codec enc <fastq> model_q_seq3_h320c.bin out.r3q && ./r3codec dec out.r3q out.fastq
blood check && blood lint && blood build -o /tmp/r3_learned && /tmp/r3_learned   # selftest sample.fastq
# Results: gm24631 77,826,106 B vs FQZ4 81,940,062 (-5.021%); 0.40/0.38 MB/s 1T
```

Parquet+zstd and VCF add-on baselines (pyarrow 22.0.0 in `~/.local/ontzip-venv`; **pyarrow's
default zstd level is 1, not 3**):

```sh
# Parquet+zstd on FASTQ name/seq/qual (gm24631_271) and BAM SAM columns (demo_tumor.bam)
~/.local/ontzip-venv/bin/python experiments/vcf-parquet/scripts/parquet_vcf.py fastq_parquet
~/.local/ontzip-venv/bin/python experiments/vcf-parquet/scripts/parquet_vcf.py bam_parquet
~/.local/ontzip-venv/bin/python experiments/vcf-parquet/scripts/parquet_l3.py   # explicit L1/L3 comparison
# VCF from demo_tumor.bam + chr20.fna (samtools mpileup -B + majority-allele caller)
~/.local/ontzip-venv/bin/python experiments/vcf-parquet/scripts/parquet_vcf.py vcf
# Results: Parquet default L1 114,635,137 B (FASTQ) / 176,376,081 B (BAM); explicit L3
# 108,567,322 / 156,880,220 B; L19 94,730,482 / 130,075,867 B.
# VCF 3,491 SNPs, BGZF 26,344 B (60.37 bits/variant), gzip -9 28,879 B (66.18 bits/variant).
# R4 real ONT VCF comparison: experiments/vcf-parquet/ (Sniffles2 SV 14,152,349 B columnar vs
# 29,193,537 B BGZF; happy 42,178,484 B vs 105,660,000 B BGZF).
```

### Platform layer (Wave 2B)

```sh
# Profiles and codec registry
./build/ontzip profiles --json
./build/ontzip codecs --json

# Profile encode/decode with JSON reports (fast/balanced/max/archive)
./build/ontzip enc --profile balanced --threads 4 --json corpora/signal_subset.ontr /tmp/sig_bal.ontz
./build/ontzip dec --threads 4 --json /tmp/sig_bal.ontz /dev/null
# Wave 2B verified (historical Wave 2B build): signal fast 57,484,252 B (54 blocks) /
# balanced 56,307,718 B (16 blocks) / max 56,092,001 B (2 blocks); FASTQ gzip streaming fast
# 87,700,166 B (30 blocks) / archive 85,626,905 B (4 blocks, verified=true, index 3,886
# records/15,704 B); BAM demo --ref fast 39,582,837 B (4 blocks); VCF fast 21,191,237 B
# (35 blocks, VCF2; VCF4 20,601,834 B); POD5 chrom fast 232,393,550 B (73 blocks,
# SEDG; final build SCM3 230,175,242 B); table happy_200k.pqt0 2,679,418 B.

# JSON inspection, deep stats, verification
./build/ontzip info --json --deep /tmp/sig_bal.ontz
./build/ontzip verify /tmp/sig_bal.ontz
./build/ontzip verify --json /tmp/sig_bal.ontz
# POD5 deep: format.name=pod5, payload_magic=P5MD, container_codec_id=1,
# container_codec=signal, records=966, reads=966, samples=282,753,070 on chrom_acc_576.pod5.

# Sidecar record index and random access
./build/ontzip index build /tmp/sig_bal.ontz /tmp/sig_bal.oidx --json
./build/ontzip index show /tmp/sig_bal.oidx --json
./build/ontzip get-block /tmp/sig_bal.ontz 0 /tmp/block0.bin
./build/ontzip get-range /tmp/sig_bal.ontz 4096 4096 /tmp/range.bin
./build/ontzip get-record /tmp/sig_bal.ontz 1 /tmp/rec1.ontr --index /tmp/sig_bal.oidx
./build/ontzip get-read /tmp/sig_bal.ontz <uuid> /tmp/read.ontr --index /tmp/sig_bal.oidx

# Recovery and benchmarks
./build/ontzip recover /tmp/broken.ontz /tmp/recovered.ontr --rebuild --json
./build/ontzip bench-random /tmp/sig_bal.ontz --samples 50 --range-len 4096 --json
./build/ontzip bench-recovery /tmp/sig_bal.ontz --json

# Interop: BAM -> SAM (matches samtools view -h --no-PG) and POD5 -> ONTR
./build/ontzip bam2sam --ref corpora/wave2/demo.fasta corpora/wave2/demo.bam - | shasum -a 256
./build/ontzip pod5-to-ontr corpora/chrom_acc_576.pod5 /tmp/chrom_stride4.ontr --stride 4
shasum -a 256 /tmp/chrom_stride4.ontr corpora/signal_subset.ontr   # b647f6ca… both

# Streaming gzip FASTQ (no decompressed temp file) and bench stdin/breakdown
./build/ontzip enc --profile fast --json corpora/gm24631_271.fastq.gz /tmp/gm_fast.ontz
cat corpora/wave2/demo.bam | ./build/ontzip bench --codec auto --breakdown -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --breakdown -
```

## Corpus archives (ONTC v1/v2)

`ontzip corpus` builds a single archive for many files across formats. It uses content-defined
chunking (gear CDC, 2 KiB min / 64 KiB max / 8 KiB average by default), per-block smaller-of
zstd-19/LZMA/DNA-CM blocks in ONTC v2 (zstd-19 is always tried and stored when smaller than
raw; LZMA is tried when zstd-19 is <1% smaller than raw; DNA-CM is tried for DNA/FASTA
candidate blocks with no NUL bytes and ≥90% uppercase A/C/G/T and kept if smaller than
zstd/LZMA; `BLOCK_LZMA = 2`, `BLOCK_DNA_CM = 3`; `--no-lzma` restores zstd-19-only blocks,
`--no-dna-cm` disables DNA-CM), byte-exact gzip/BGZF/FASTA
recipes, the Wave 7A `bam-fastq` joint FASTQ-from-BAM recipe (`BFQ1`), the Wave 7C cross-member
CRAM recipe (`CRR1`, kind 7 / recipe 5), a reference store, and in-process ONTZ codecs for
BAM/BAM2, VCF, BED, FASTQ (FQZ5/FQZ9), POD5, signal-sf, FAST5, and SLOW5/BLOW5 (including SF
variants). No external encoder/decoder commands are invoked. Archives are written as ONTC
version 2 (header version byte 2; v1 archives remain readable; pre-Wave-8D readers fail with
`corpus: invalid: bad version`).

```sh
# Create from files (auto codec selection per file)
ontzip corpus create in1.fastq.gz in2.pod5 out.ontc --threads 4

# Create from a manifest (tab-separated: path, mode, ref_name, codec, member_name
# [, model, sf_lr, sf_decay, sf_bias_mode, sf_ad_lr_w, sf_ad_group_mode])
ontzip corpus create manifest.tsv out.ontc --threads 4

# Inspect, list, verify, extract
ontzip corpus info out.ontc
ontzip corpus list out.ontc
ontzip corpus verify out.ontc --threads 4
ontzip corpus extract out.ontc path/to/member out.bin --threads 4
ontzip corpus extract out.ontc path/to/member - | sha256sum

# Byte range extraction (raw, BGZF/FASTA recipe, and ONTZ+BGZF VCF/BED/BAM members)
# --threads N (default 4) parallelizes BAM/BAM2 reference block decode in windows of up to 4
ontzip corpus range out.ontc path/to/member 1000000 1000000 out.part [--threads N]

# v2 archive with zstd-19-only blocks (no LZMA block candidates)
ontzip corpus create manifest.tsv out.ontc --threads 12 --no-lzma

# v2 archive without DNA-CM block candidates (zstd-19/LZMA blocks only)
ontzip corpus create manifest.tsv out.ontc --threads 12 --no-dna-cm

# Materialize a stored reference
ontzip corpus ref out.ontc chr20.fna ref.fa

# Joint FASTQ+BAM archive: FASTQ member references an earlier ONTZ BAM member (column 3)
samtools fastq -T '*' corpora/wave2/demo_tumor.bam > /tmp/tumor.fastq
printf '%s\tref\tchr20.fna\t\tchr20.fna\n%s\tontz+recipe\tchr20.fna\tbam2\tdemo_tumor.bam\n%s\tbam-fastq\tdemo_tumor.bam\t\ttumor.fastq\n' \
  corpora/wave2/chr20.fna corpora/wave2/demo_tumor.bam /tmp/tumor.fastq > /tmp/joint.tsv
ontzip corpus create /tmp/joint.tsv /tmp/joint.ontc --threads 4 --min-chunk 1048576 --max-chunk 8388608 --mask-bits 20
ontzip corpus extract /tmp/joint.ontc tumor.fastq - --threads 4 | sha256sum

# Cross-member CRAM recipe: CRAM member references an earlier SAM-identical ONTZ BAM2 member
printf '%s\tref\tchr20.fna\t\tchr20.fna\n%s\tbest\tchr20.fna\t\t-\n%s\tbest\tchr20.fna\t\t-\n' \
  corpora/wave2/chr20.fna corpora/wave2/demo_tumor.bam corpora/wave4/corpus/demo_tumor.v31.cram > /tmp/cram.tsv
ontzip corpus create /tmp/cram.tsv /tmp/cram.ontc --threads 12
# member 15: demo_tumor.v31.cram kind=7 recipe=5 content=0 chunks=0 recipe_bytes=465311
ontzip corpus extract /tmp/cram.ontc corpora/wave4/corpus/demo_tumor.v31.cram - --threads 12 | sha256sum
# 176fc846b7b34a0101a8b75fa7811e2b2656cd8ae36fccbadeff0d1896a5e7ce

# Self-test (SHA-256, zlib raw deflate/inflate, zstd round-trip)
ontzip corpus selftest
```

Manifest columns: `path`, `mode`, `ref_name`, `codec`, `member_name`, and optional
`model`, `sf_lr`, `sf_decay`, `sf_bias_mode`, `sf_ad_lr_w`, `sf_ad_group_mode` (trailing
columns may be omitted; `-` or empty means default). For `bam-fastq`, `ref_name` (column 3)
names the referenced BAM member in the archive (must appear earlier in the manifest and be an
`ontz` member). For CRAM files, `best` mode automatically applies the cross-member CRAM recipe
when an earlier `ontz` `bam2`/`bam` BGZF-recipe member with the same SAM records exists (no
extra column needed; encode-time rebuild verifies SHA-256/size and falls back to raw on any
mismatch). `model` is the FQZ9 model for
`fastq-nn` or the `.sfm` model for `signal-sf`/`fast5-sf`/`slow5-sf`/`blow5-sf`; the SF tuning
columns map to the CLI flags of the same names (`sf_lr`/`sf_decay` use x1e5 fixed point,
`sf_ad_lr_w` uses x1e9; e.g. `0.003`, `0.000001`). Modes:

| Mode | Behavior |
|---|---|
| `best` | Auto-select codec/mode from content: BAM -> `bam2` (+BGZF recipe), VCF -> `vcf` (+recipe), BED -> `bed` (+recipe), FASTA -> `auto` (FASTA recipe), POD5 -> `signal-sf` if a model column is set else `pod5`, SLOW5/BLOW5 -> `blow5-sf` if a model is set else `slow5`, FAST5 -> `fast5-sf` if a model is set else `fast5`, FASTQ (including `.fastq.gz`/`.fq.gz`) -> `fastq-nn` if a model is set else `fastq-cons`, ONTR -> `signal-scm3`, CRAM -> `raw` (or `cram-recipe` kind 7 / recipe 5 when an earlier SAM-identical `ontz` `bam2`/`bam` BGZF-recipe member exists; encode-time rebuild must match SHA-256/size or it falls back to raw), generic gzip/BGZF -> `auto`, else `raw` (used by `corpus create <files...>`; an explicit `codec` column overrides the selected codec while keeping the detected mode) |
| `auto` | Detect BGZF/gzip/FASTA recipe and store logical content as chunks; else raw chunks |
| `raw` | Raw chunks (FASTA files use the FASTA recipe) |
| `ref` | Reference member (FASTA recipe + contig table); `ref_name` required |
| `recipe` | Require a reproducible gzip/BGZF/FASTA recipe; fail otherwise |
| `ontz` | In-process ONTZ codec; decoded bytes must equal the original file |
| `ontz+recipe` | In-process ONTZ codec + required gzip/BGZF outer recipe |
| `ontz+auto` | In-process ONTZ codec + outer recipe if detected, else none |
| `bam-fastq` (alias `fastq-from-bam`) | Joint FASTQ-from-BAM recipe (Wave 7A): column 3 (`ref_name`) names an earlier `ontz` BAM member; stores a `BFQ1` v1 recipe and no FASTQ content chunks (`kind=6`, `recipe=4`). Reconstructs the FASTQ from the decoded BAM with `samtools fastq -T '*'` semantics (skip `flag & 0x900`; header = `@qname` + SAM-formatted aux tags; SEQ = BAM SEQ reverse-complemented on `flag & 0x10`; QUAL = BAM QUAL + 33 reversed on `flag & 0x10`; `+` plus line; htslib `=`→`!` and `qual[0] == 0xFF`→`'B'` edge cases). Byte-equal input yields the implicit 44 B recipe with zero exceptions; otherwise an explicit order array, header/SEQ/plus/QUAL exception lists, and extra records are stored. Extraction verifies the decoded raw BAM SHA-256/size against the referenced member and the reconstructed FASTQ SHA-256/size against the member metadata. `corpus range` rejects it (`Unsupported`). |

Codec names for ONTZ modes: `bam`, `bam2`, `vcf`, `bed`, `fastq`, `fastq-cons`, `fastq-nn`/`fqz9`,
`pod5`, `signal-sf`/`sf` (needs `model`), `fast5`, `fast5-sf`, `slow5`/`blow5`, `slow5-sf`/`blow5-sf`
(need `model`), `signal-scm3`, `signal-scm2`, `store`, `delta`, etc. `fastq-nn` accepts plain or
gzip FASTQ in corpus mode (gzip is inflated in memory; the outer gzip recipe reconstructs the
original `.gz`). `corpus create` options:
`--block-size N` (chunk-store block, default 8 MiB), `--level N` (zstd level, default 19),
`--min-chunk N`, `--max-chunk N`, `--mask-bits N`, `--codec-block-size N` (inner ONTZ block
size; default 8 MiB, 64 MiB for `fastq-cons`), `--threads N`, `--no-lzma` (v2: do not try
LZMA for blocks or metadata; zstd-19 only), `--no-dna-cm` (v2: do not try the DNA-CM block
codec for DNA/FASTA blocks; zstd-19/LZMA only).

Extraction verifies SHA-256 of the original file and the logical content, and checks sizes.
For chunked members (raw, gzip/BGZF/FASTA recipes), `corpus extract --threads N` decodes blocks
in parallel windows of up to 4 blocks (`ParChunks`, Wave 12A), which matters for DNA-CM blocks
because their context-mixing decoder is single-threaded and slower than zstd/LZMA (about
2.1 MB/s of extracted output per worker on Apple M4 Pro); `--threads 1` keeps the sequential
low-memory path. ONTZ container members still decode sequentially.
For BAM/BAM2 members with a reference, all reference contigs are materialized in reference
order (the BAM2 `ref_hash` binds the full reference sequence and contig lengths, so a
header-contig subset is not valid); BAM header contigs absent from the reference are skipped.
`corpus range` on BAM/BAM2 builds the reference in memory when the reference member stores
FASTA-recipe chunks whose contig lengths sum to the member logical size, otherwise materializes
all reference contigs to a temporary FASTA; empty ranges and ranges whose overlapping BGZF
block has zero raw bytes (tail clamps at EOF) skip the reference build and return the rebuilt
BGZF slice directly. `corpus range --threads N` (default 4) decodes the reference member's
blocks in parallel windows of up to 4 (`--threads 1` keeps the sequential low-memory path); the
BAM2 container decode itself uses its existing 4-thread default. `bam-fastq` members additionally verify the decoded raw BAM
SHA-256/size against the referenced member before reconstructing the FASTQ and verifying its
SHA-256/size. `cram-recipe` members (kind 7 / recipe 5, `CRR1` v1: leading u32 BAM member index
+ magic, 26-byte CRAM filedef, header container verbatim, per-container `nrec` +
compression-header/slice-header/core blocks, per-external-block `cid` + kind (raw / gzip1 /
gzip6 / rANS Nx16 + order byte), EOF container) decode the referenced earlier BAM2 member
(reusing the materialized reference when BAM and CRAM share ref name + needed contigs), rebuild
the CRAM in C from the recipe, stream it while hashing, and verify SHA-256/logical SHA-256 and
sizes. ONTZ members without a BGZF recipe (POD5/FAST5/SLOW5/FASTQ/plasmid) reject `corpus
range` with `Unsupported` (decode the member or use block-level access on the inner
container); gzip-recipe, bam-fastq, and cram-recipe members also reject range extraction.
Range extraction works for raw, BGZF-recipe, and FASTA-recipe members (loads only the chunks
covering the requested range) and, since Wave 8D, for ONTZ+BGZF members: VCF/BED assemble the
ONTZ container in memory, check its SHA-256/size, decode it with the codec's in-memory
decoder, and rebuild only the requested BGZF blocks (byte-exact; e.g. sup SV VCF 64 KiB range
1.11 s / 1.19 GB RSS, tier1 0.72 s / 371 MB RSS vs 0.02 s / 28 MB on the pre-route chunk
path); BAM/BAM2 (Wave 11B) write the container to a temp file and verify its full SHA-256/size,
build the reference in memory from the reference member's FASTA-recipe content chunks when
possible (otherwise materialize all reference contigs to a temp FASTA), decode only the ONTZ
blocks overlapping the requested BGZF blocks (BAM2 v4+ single-block ranges decode standalone
with cross-block dependency closure; multi-block ranges and single blocks whose QUAL-block
count reaches 3/4 of the container's block count use the container-level batched decode once
and copy the overlapping slices), and rebuild only the requested BGZF blocks; empty ranges and
zero-raw tail clamps (Wave 13A) validate the container and rebuild the BGZF slice without
building the reference, and `--threads N` (default 4, Wave 13A) parallelizes the in-memory
reference block decode in windows of up to 4. No decoded BAM temp file or full decoded BAM buffer is
created; output is byte-identical to full extraction. Blocks that fall back to container-level
decode still decode the whole container (e.g. tumor q=12 blocks), so range on a large BAM can
still cost a full container decode; partial decode pays off most on q=1–4 blocks and small
ranges. Since Wave 11A, BGZF recipe metadata is validated before range rebuild: recipe bounds,
`comp_id` in `{0,1,2}`, sum `raw_len` == logical size, sum `comp_len + 26` == raw size, and
`COMP_EXC` payloads are inflated and checked against the raw block, so crafted recipes (e.g.
`n_blocks=0` or a reduced `comp_len`) fail cleanly with exit 1 (`bgzf recipe content size
mismatch` / `bgzf recipe output size mismatch` / `bad bgzf recipe block`) instead of returning
empty or wrong bytes; valid archives still range byte-exact. A BGZF
`.vcf.gz` member can be stored as `auto` (BGZF recipe + zstd blocks, fast chunk-level range) or
`ontz+recipe` with `codec=vcf` (VCF4 container, smaller; Wave 8D's `experiments/ontc-v3`
manifest routes the two HG002 SV VCFs this way: 31,109,164 B stored vs 48,702,987 B in
baseline zstd blocks = -17,593,823 B).

Honest limits: DNA-CM blocks use a 2^23-state context-mixing model with ~380 MB of encoder /
decoder state per worker and decode at ~2.1 MB/s output per thread, so archives with many
DNA-CM blocks cost more memory during `corpus create --threads N` (workers run in parallel)
and need `corpus extract --threads N` for fast extraction; `--no-dna-cm` opts out and restores
zstd-19/LZMA blocks. Pre-Wave-12A readers reject archives containing DNA-CM blocks at open
with `corpus: invalid: bad block table entry`. BGZF recipes use vendored libdeflate 1.27 (levels 6/7) + zlib (6/9); blocks
matching neither are stored as exceptions (with zlib only, demo.bam's recipe was 69,941,305 B,
nearly all blocks exceptions, so libdeflate is vendored); per-file ONTZ containers are stored as opaque chunked
content (the corpus layer dedups identical container chunks, e.g. shared models, but does not
re-encode inside a container); ONTC v1 metadata is zstd-compressed and can be large for
millions of chunks, while ONTC v2 metadata is compact (zigzag-delta varint member chunk ids,
4 B/chunk raw-length chunk table, smaller-of zstd-19/LZMA compression; per-chunk CRC32C and
16 B chunk hash are not stored, block CRC32C and full member SHA-256 checks remain; `corpus
info` prints `archive: ONTC v1` or `archive: ONTC v2`); `corpus create` reads each original
file into memory for recipe detection
(peak RSS scales with the largest member). The CRAM recipe is encoder-version dependent: it
reproduces CRAMs encoded by htslib 1.25 / htscodecs 1.6.7 (vendored rANS subset in
`third_party/htscodecs/`, BSD/Public Domain) / libdeflate 1.27 (gzip levels 1/6), supporting
only raw/gzip/rANS Nx16 external block methods; other encoder versions/settings, tok3/arith/
bzip2/lzma blocks, non-SAM-identical BAMs, or multi-contig CRAMs with cross-contig slices fall
back to raw storage after encode-time verification. CRAM extraction writes temp files in `/tmp`
(~650 MB peak for demo_tumor: 92 MB BAM2 container, 382 MB decoded raw BAM, 65 MB reference,
110 MB rebuilt CRAM), and verify is heavier because the CRAM member re-decodes the BAM2
member (demo_tumor verify 2392 s real / 18,798 s user / RSS 3.16 GB on the final tree vs ONTC
v2 baseline 2835 s / 10,694 s user / 2.14 GB; archive 1,610,350,362 B = -114,160,752 B vs ONTC
v2 1,724,511,114 B).

## Platform v2 options

```sh
# .oidx v3: per-record offsets + region summaries + container SHA-256 binding; default auto = full BAM, coarse VCF
ontzip index build container.ontz --index full|coarse|none --json
ontzip index build container.ontz --checkpoints 10 --json   # FQZ5 SMix snapshots (opt-in)
ontzip index show container.ontz.oidx --json
ontzip get-record container.ontz 0 out.bin
ontzip get-read container.ontz <uuid> out.bin
ontzip get-region container.ontz chr1 100000 110000 out.bin
ontzip get-block container.ontz 10 out.bin --index container.ontz.oidx
ontzip bench-random container.ontz --index container.ontz.oidx --samples 20 --json

# BAMZ multi-block standalone/random access with thread budget
ontzip get-block container.ontz 3 out.bin --ref ref.fa --threads 12
ontzip get-record container.ontz 7495 out.bin --index container.ontz.oidx --ref ref.fa --threads 12
ontzip get-region container.ontz chr20 17164000 17570000 out.bin --index container.ontz.oidx --ref ref.fa --threads 12
ontzip bam2sam container.ontz out.sam --ref ref.fa --threads 12
ontzip index build container.ontz out.oidx --ref ref.fa --threads 12

# PQT0 routing in root enc/dec (auto -> streaming table PQTZ)
ontzip enc --codec auto happy_200k.pqt0 out.pqtz --json
ontzip dec out.pqtz out.pqt0 --json
ontzip enc --codec delta happy_200k.pqt0 out.ontz   # explicit generic escape hatch

# Streaming recovery and bench
ontzip recover container.ontz out.bin --json
ontzip bench-recovery container.ontz --json
ontzip bam2sam - - < in.bam
ontzip bench --codec auto --threads 4 in.bam
```

`.oidx` flags: `READ_IDS=1`, `DIR_ZSTD=2`, `REGION=4`, `REGION_ZSTD=8`, `CKPTS=16`,
`REGION_COARSE=32`. The current writer emits v3: 128 B header (v2's 96 B header plus the
32-byte container SHA-256 at offset 96), 32 B block entries, chrom table, block region
summaries, delta-varint directory (zstd optional), region section, 24 B read-id entries,
checkpoint table + zstd SMix snapshots, 20 B footer. `get-record`/`get-read`/`get-region`,
`get-block --index`, `bench-random --index`, and `index build` validate an existing sidecar
against the opened container: container size, block size, and block count (block-indexed
formats; FQZ9/FAST5/SLOW5 skip block count), plus the container SHA-256 for v3. A sidecar
built for another container fails cleanly (exit 1, `sidecar container size mismatch` or
`sidecar container sha256 mismatch`) instead of returning wrong record bytes; legacy v1/v2
sidecars remain readable and are validated by size/block size/block count. VCF full region
indexes are expensive (13.05 MB sidecar for a 21.19 MB container, 61.6%), so the default is
coarse; BAM full sidecars are small (46 KB for a 39.6 MB container). FQZ5 checkpoints are
opt-in because the sidecar is 9.5x the container (48.6 MB for 5.09 MB) for ~6-7x late-block
speedup. PQT0 table routing is 17.3x smaller than generic delta (2.68 MB vs 46.3 MB) but ~80x
slower to encode and uses more RSS (184.6 MB vs 54.6 MB). Parquet has no Blood reader and
stays generic. Streaming `bench` cuts RSS 4.1x on signal and 6.8x on FASTQ with ~9-11%
wall-time cost; BAM bench RSS remains ~1.12 GB due to the reference and decode buffers.

Wave 11A also fixes `enc --codec vcf --block-size <B>` on gzip/BGZF VCF input whose gzip
prefix is larger than `<B>`: `VcfIn.next_block` now triggers raw fill/mode detection when the
raw buffer is empty or the mode is still undetected, so compressed bytes are not stored as
`VCFR` (a 67,151 B gzip VCF at `--block-size 16384` encodes to 39,925 B, 9.484x, 24 blocks,
and `dec` matches the raw VCF; `corpus create --codec-block-size 16384` on the BGZF variant
verifies and ranges). `--help` now lists `[--threads N]` on `index build`, `get-block`,
`get-range`, `get-record`, `get-read`, `get-region`, and `bam2sam` (flags were already
accepted).

## Linux pipelines

ONTZ is a normal Unix filter: it reads stdin and writes stdout when paths are omitted or `-`.
Pipe decoded FASTQ into standard ONT tools; pipe their output into `ontzip enc` to archive.

### Dorado basecalling → ONTZ

```sh
# Basecall a POD5 directory and stream FASTQ straight into ONTZ
dorado basecaller dna_r10.4.1_e8.2_400bps_sup@v4.3.0 pod5_dir --emit-fastq \
  | ontzip enc --codec fastq --threads 8 - run.ontz

# Or write FASTQ.gz, then compress
dorado basecaller dna_r10.4.1_e8.2_400bps_sup@v4.3.0 pod5_dir --emit-fastq \
  | gzip > run.fastq.gz
gzip -dc run.fastq.gz | ontzip enc --codec fastq --threads 8 - run.ontz
```

### ONTZ → minimap2 → samtools

```sh
# Decode and align in one pipeline; sort to BAM
ontzip dec --threads 8 run.ontz - \
  | minimap2 -ax map-ont -t 8 ref.fa - \
  | samtools sort -@ 4 -o aligned.bam -

# Index and summarize
samtools index aligned.bam
samtools flagstat aligned.bam
```

### ONTZ → samtools / gzip

```sh
# Re-compress decoded FASTQ with gzip
ontzip dec run.ontz - | gzip > run.fastq.gz

# Convert to BAM via samtools
ontzip dec run.ontz - | samtools view -b -o reads.bam -

# Count reads without writing anything
ontzip dec run.ontz - | awk 'NR % 4 == 1 { n++ } END { print n }'
```

### Signal pipelines

```sh
# POD5 -> ONTR -> ONTZ -> ONTR (bit-exact)
ontzip pod5-to-ontr reads.pod5 reads.ontr
ontzip enc --codec signal --threads 8 reads.ontr reads.ontz
ontzip dec --threads 8 reads.ontz - | cmp - reads.ontr && echo "bit-exact"

# Verify a compressed archive without keeping the decoded file
ontzip dec reads.ontz - | sha256sum
```

### Static Linux binary

After `tools/build_linux.sh` (see [CROSSCOMPILE.md](CROSSCOMPILE.md)), copy
`build/ontzip-linux` to an `x86_64` Linux host and use it exactly like the macOS binary:

```sh
chmod +x ontzip-linux
gzip -dc run.fastq.gz | ./ontzip-linux enc --codec fastq --threads 8 - run.ontz
./ontzip-linux dec --threads 8 run.ontz - | minimap2 -ax map-ont ref.fa - | samtools sort -o aligned.bam -
```

Cross-compile commands:

```sh
export PATH="$HOME/.blood/bin:$PATH"
tools/build_linux.sh                      # x86-64-v3 (AVX2, Blood's x86-64 default)
BLOOD_CPU=generic tools/build_linux.sh    # baseline x86-64 (portable, no AVX2)
file build/ontzip-linux                   # ELF 64-bit LSB executable, x86-64, statically linked
```

`make linux` succeeds with the vendored zstd 1.5.7 amalgamation (`third_party/zstd/`) and the
vendored zstd 1.5.0/1.4.5/1.4.8 compression sides (`third_party/zstd-1.5.0/`,
`third_party/zstd-1.4.5/`, `third_party/zstd-1.4.8/`, symbol-prefixed `zstd150_`/`zstd145_`/
`zstd148_`) for POD5 legacy VBZ, plus vendored zlib 1.2.12 and libdeflate: `build/ontzip-linux`
is **11,699,040 B**, static x86-64 ELF stripped, sha256
`65082148ce386926b2794580d45818597cfa35685e01b8872a1f2e32ef7054be` on `428fc7e` (Blood
v0.0.28, base main `ec03fac` + Blood v0.0.28 upgrade, 2026-12-30; 177 LLVM IR shards + 52
native C sources). On rebased `6379e87` (Wave 8R x86-64 scalar SCM/SF decode fixes) `make
linux` gives **11,700,128 B** static x86-64 ELF stripped, sha256
`b28835907dab49cad607282821ee9c1e8628bfe8bdfa6e2a749161418a0e3457` (matches the Linux
verification workflow; macOS build byte-identical `8494d77e…`); the previous Blood v0.0.26
Wave 7C build on `13f6794` was 11,681,008 B `d3791f60…`; the Wave 6 H2d build on `f4d7613`
was 11,572,696 B `019cbbab…`; the previous Blood v0.0.26 upgrade build on `88c67fb` was
11,528,344 B `a0bd169e…`. Historical Wave
5 builds: 10,284,304 B `d7f5c97c5e2e49f959a5b26ae25081ccf23014bf210789ccd850eb6febae8ccc`
(final integrated Wave 5 main `718cb91`, same binary as Wave 5B build `6a2cf23`; Wave 5D was
10,269,584 B `0f5b6b063941a32c1ffe76116045c8f506a4710b41ce2bc0df7438aa38de4005`;
Wave 5C was 10,269,600 B `77c358b8143b88f015add55d856720c225a13ba54f8f63fc3fc36fa6687b95c6`;
Wave 5F was 10,268,128 B `7d2f4fec6d71a7d2e6b13e2ff8afce86c38381ee822dc29710bf60cdd67d0f41`;
Wave 5G build `6c56212` was `4232ddd2a1ebfd2d831707a2de3bd863e6df58983ee4849bcf55e420bf1bd561`;
pre-5G build `2112a80` was `616a7034b334130934943ccc740132dd01884974cc3a532c79e44c092baaaa7d`;
BLOOD_CPU=x86-64-v3 default; `BLOOD_CPU=generic` for baseline x86-64). The current build
compiles 177 LLVM IR shards, 52 native C sources, and the vendored zstd amalgamation. `tools/build_linux.sh`
drops host `-I/opt/homebrew/*` from native flags so the vendored headers win; the zstd 1.5.0
headers are renamed `zstd150.h` / `zstd150_errors.h` and `src/ffi/zstd_ffi.c` includes
`zstd160_api.h` instead of `<zstd.h>`. The unstripped Linux binary contains
`vbz_compress_legacy_le_into`, `vbz_zstd150_compress`, `scm3_decode_group8_state_v3_c`, and
`scm3_decode_group8_state_v3s_c`; the portable scalar fallback in `scm_kernel.c` covers
non-aarch64 targets. See [CROSSCOMPILE.md](CROSSCOMPILE.md) for the recipe. Runtime execution
on x86-64 Linux is verified on GitHub Actions `ubuntu-latest` via
`.github/workflows/linux-verify.yml` (run 53068715636, 2027-01-01 on the final v1.0.1
candidate build `2cfa8746…`: asset sha256 verified, selftest 34/34, corpus selftest OK, legacy
conformance 50/50 (16 legacy, 34 current), 9 byte-exact round-trips); local
`qemu-x86_64`/Docker are unavailable on the macOS host. Current Wave 10 H2h Linux binary:
`build/ontzip-linux` 11,903,328 B static x86-64 ELF sha256
`2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef` (previous Wave 9 H2g build
was 11,817,248 B sha256 `4d847616…`, verified in run 53027258651; earlier Wave 8 H2f build on
`00d814e` was 11,782,048 B sha256 `095e2801…`; Wave 8R build on main `6379e87` was 11,700,128 B
sha256 `b2883590…`).

## Troubleshooting

| Symptom | Cause / fix |
|---|---|
| `usage: ontzip <command> ...` and exit 2 | No args, unknown command/flag, or missing operand; check `ontzip --help` |
| `ontzip: unknown codec: X` (exit 2) | `--codec` must be `auto`, `signal`, `signal-fast`, `signal-rice`, `signal-levels`, `signal-speed`, `signal-speed-rice`, `signal-edge`, `signal-scm`, `signal-scm2`, `signal-scm3`, `signal-fst2`, `signal-sf`/`sf`, `signal-kalman`/`signal-max`, `fastq`, `fastq-cons`/`fqz5`, `fastq-nn`/`fqz9`, `bam`, `bam2`, `cram`, `vcf`, `bed`, `pod5`, `fast5`, `fast5-sf`, `slow5`, `slow5-sf`, `blow5`, `blow5-sf`, `store`, or `delta` |
| `ontzip: unknown signal mode: X (expected max\|fast\|rice\|levels\|speed\|speed-rice\|edge\|scm\|scm2\|scm3\|fst2)` (exit 2) | `--signal-mode` must be `max`, `fast`, `rice`, `levels`, `speed`, `speed-rice`, `edge`, `scm`, `scm2`, `scm3`, or `fst2` (aliases `kalman`, `dwell`) |
| `ontzip: block size out of range (1024..67108864): X` (exit 2) | Use bytes or `K`/`M`/`G` suffix within 1024..67,108,864 |
| `ontzip: threads out of range (1..64): X` (exit 2) | `--threads` must be 1..64 |
| `ontzip: I/O error` (exit 1) | Missing/unreadable input or unwritable output path |
| `ontzip: codec error: CodecError.BadMagic` | Input is not an ONTZ v1 file (or not ONTR/FASTQ where expected) |
| `ontzip: codec error: CodecError.Truncated` | Input file or pipe was cut short; re-transfer the archive |
| `ontzip: codec error: CodecError.ChecksumMismatch` | Data corruption in the archive; the block cannot be decoded losslessly |
| `ontzip: codec error: CodecError.Invalid { reason: bad ONTR magic }` | `--codec signal`/`signal-fast`/`signal-rice`/`signal-levels`/`signal-speed`/`signal-speed-rice`/`signal-edge`/`signal-scm` need ONTR v1 input (starts with `"ONTR"`) |
| `ontzip: codec error: CodecError.Invalid { reason: truncated FASTQ record }` | `--codec fastq` needs complete 4-line FASTQ records |
| `ontzip: codec error: CodecError.Invalid { reason: raw length exceeds block size }` | Corrupted block header requests more raw bytes than the file's `block_size` (+4 MiB for record-aligned blocks); rejected before allocation (~2.5 MB RSS). For ultra-long ONTR reads the encoder raises the file header `block_size` to cover the largest single record (capped at 64 MiB) and stops accumulating before a block would exceed `block_size + 4 MiB`, so valid archives stay within the same decoder bound |
| `ontzip: codec error: CodecError.BadHeader { reason: fastq header }` | Corrupted FASTQ header section (bad counts/indices/lengths); valid non-template headers are supported (raw-header fallback, `rcnt/scnt == 0` allowed) |
| `ontzip: codec error: CodecError.Unsupported { codec: 1 }` | Signal codec glue disabled (`HAS_SIGNAL=false`); run `make sync-codecs` |
| `ontzip: codec error: CodecError.Unsupported { codec: 2 }` | FASTQ codec glue disabled (`HAS_FASTQ=false`); run `make sync-codecs` |
| `ontzip: codec error: CodecError.Invalid { reason: footer length mismatch }` (from `info`, exit 1) | Footer block count/length is inconsistent with the file size (e.g. overflow attempt); rejected cleanly before allocation |
| High RSS with large `--block-size` or many threads | Peak RSS scales with in-flight block buffers; the channel pipeline caps in-flight blocks by block size and codec overhead and recycles raw buffers through a pool. Measured on `signal_subset.ontr` (138,208,120 B) with the Wave 3 build: streaming `dec --threads 8` to a file uses 1 MiB 52.0 MB RSS, 2 MiB 51.4 MB, 4 MiB 43.6 MB, 8 MiB 59.9 MB; to stdout (`-`, devnull) 1 MiB 60.9 MB, 2 MiB 61.7 MB, 4 MiB 53.5 MB, 8 MiB 59.8 MB; `dec --threads 1` 2 MiB 15.5 MB (0.23 s, ~601 MB/s file). Perf measurements (load 4–18): 8T 2 MiB devnull 2.92 GB/s at 52.6–61.1 MB, pipe 2.64 GB/s at 51.1–60.9 MB; 1 MiB devnull 2.95 GB/s at 56.8–64.1 MB, pipe 2.60 GB/s at 50.6–53.1 MB; 1T 2 MiB devnull 704 MB/s, pipe 658 MB/s; 4T 2 MiB 2.64 GB/s devnull / 2.36 GB/s pipe. Under heavy sibling load (22–35) the same final build measured 2.15–2.29 GB/s devnull and 1.72–1.81 GB/s file, so absolute throughput is load-sensitive; all measured streaming RSS values are ≤ 64.1 MB (61.1 MiB). 16 MiB blocks use in-flight = 1, so threads do not speed them up |
| `ontzip: codec error: CodecError.Invalid { reason: bad rANS freq table }` | Corrupted SFSH rANS frequency table (a context sum != 8192 or a freq > 8192); rejected cleanly before building the decode table (red-team trap fix) |
| `ontzip: codec error: CodecError.Invalid { reason: levels length mismatch }` | Corrupted SLVL metadata/sample counts or frequency table; rejected cleanly (red-team trap fix) |
| `ontzip: codec error: CodecError.Truncated` on a `signal-fast` (SDW1) container | Corrupted SDW1 payload reaches the stream end; bounds-checked and rejected cleanly (red-team trap fix) |
| `ontzip: codec error: CodecError.Invalid { reason: fastq cm }` | Corrupted FQZ4 (cm) payload (bad header/sequence/quality lengths, impossible `total`/`n`, or truncated/oversized varint); bounds-checked before allocation and rejected cleanly (red-team trap fix, 6 regression tests in `tests/fastq_cm_tests.blood`) |
| `ontzip: codec error: CodecError.Invalid { reason: bad ONTR magic }` from `--codec auto` on a file starting with `ONTR\x01\x00\x00\x00` | Not expected: `--codec auto` validates the ONTR prefix and falls back to generic DELTA/STORE (byte-exact round-trip); only explicit `--codec signal`/`signal-*` rejects it |
| `info` says `footer: absent` | Archive is a footer-less stream container (`flags=0`); sequential decode works, random access does not. The current `enc` always writes the footer, so this only appears for containers produced by other tools/tests |
| `ontzip: table: --threads is not supported` / `--ref is not supported` / `unknown --mode` (exit 2) | `table` rejects `--threads`, `--ref`, and unknown `--mode` values (including `sam`) instead of silently ignoring them; remove the flag or use `enc --ref` for BAM/FASTQ |
| `ontzip: gzip input is not supported with --ref` / `fastq-cons` / `gzip input with fastq-nn is not supported; use: gzip -dc input.fastq.gz \| ontzip enc --codec fastq-nn - out` (exit 2) | Auto-decompression streams gzip FASTQ/ONTR for `fastq`/`auto`/`signal`; pipe `gzip -dc` for `--ref`, `fastq-cons`, or `fastq-nn` |
| `ontzip: codec error: CodecError.Invalid { reason: quality byte outside model alphabet }` | `fastq-nn` quality byte is outside the selected model alphabet (gm: 34..121 plus 123; zymo/16s: 34..83); pick a matching `--model` or check the FASTQ encoding (root CLI exits 1 for codec errors; the standalone FQZ9 experiment CLI exits 3) |
| `ontzip: codec error: CodecError.Invalid { reason: fastq-nn input }` / `fastq-nn header` | `fastq-nn` requires 4-line FASTQ with UUID headers (`@<uuid36> key=value ...`), a plus line exactly `+`, non-empty sequences, and a trailing newline |
| `--ref with fastq-nn requires --paf <reads.paf>` / `--paf requires --ref <ref.fa>` / `--paf requires --codec fastq-nn` / `--ref with fastq-nn does not support --random-access or --chunk-bases` / `--model requires --codec fastq-nn, signal-sf, fast5-sf, or slow5-sf` (CLI) / `--model is only valid with --codec fastq-nn, fast5-sf, or slow5-sf` (API) (exit 2) | `fastq-nn` accepts `--ref` only with `--paf` (emits FQZ9 v3); `--paf` requires `--codec fastq-nn` and `--ref`; v3 is sequential-only; `--model` only with `--codec fastq-nn`, `signal-sf`, `fast5-sf`, or `slow5-sf`/`blow5-sf`. `--index` without `--ref` implies FQZ9 v2; with `--ref` it builds a full-decode `.oidx` |
| `ontzip: codec error: CodecError.Invalid { reason: fastq-nn reference required }` / `fastq-nn reference SHA-256 mismatch` / `fastq-nn reference contig table mismatch` / `fastq-nn reference open` / `fastq-nn reference alignment PAF` / `fastq-nn reference non-ACGT base` / `fastq-nn reference FASTA invalid` / `fastq-nn reference FAI invalid` (exit 1) | FQZ9 v3 decode/verify/info --deep/index/get-* need `--ref <ref.fa>` matching the reference used at encode (same contigs and full-file SHA-256; `.fai` optional/auto-used); encode PAF must be minimap2 `-c --cs=short` style with `cs:Z:` tags, reads uppercase ACGT, plus lines exactly `+`. Encode verifies every `cs:Z:` match run and mismatch reference base against the actual reference and rejects stale/false PAFs (`:60` claiming a match over a differing read base, wrong `*<ref>` base, or `*AA`/`*aa` identical-base mismatches) as `fastq-nn reference alignment PAF` with exit 1 and no output file |
| `--chunk-bases is only valid with --codec fastq-nn` / `--chunk-bases out of range (1024..1073741824)` / `--random-access is only valid with --codec fastq-nn, fast5, or slow5` (exit 2) | `--chunk-bases` tunes FQZ9 v2 chunk size (1024..1 GiB); `--random-access` enables FQZ9 v2 (no-op for fast5/slow5) |
| `ontzip: codec error: CodecError.Invalid { reason: fast5 signal chunk is verbatim }` | A FAST5 Signal chunk was stored verbatim (unsupported filter); `get-record`/`get-read` cannot decode raw Signal bytes for it; use `dec` |
| `ontzip: codec error: CodecError.Invalid { reason: region index not available }` from `get-region` | FAST5/SLOW5/FQZ9 sidecars have no region index; use `get-record`/`get-read`/`get-range` |
| `ontzip: codec error: CodecError.TooLarge` (exit 1) | A BAM/VCF/BED/FASTQ record exceeds `block_size + ONTR_EXTENSION_CAP` (4 MiB); raise `--block-size` (up to 64 MiB) or split the input. No output is left behind |
| `verify` exits 1 with `blocks_failed: 1` / `checksum_mismatch` | Container payload is corrupted; `verify` decodes every block and checks comp CRC32C, raw CRC32C, and raw XXH64. Use `recover` to salvage intact blocks |
| `info --json/--deep/--ref/--index -` exits 2 | Deep/JSON inspection needs a seekable file; `info -` keeps the sequential stdin text path |
| `ontzip: codec error: CodecError.Invalid { reason: record index not found: <path> (build it with: ontzip index build <container>) }` | `get-record`/`get-read`/`get-region`/`index show` need a sidecar; build it first with `index build <container> [sidecar]`. They auto-detect `<container>.oidx` or accept `--index <sidecar>` |
| `bam2sam` on an ONTZ BAM container fails without `--ref` | BAM/BAM2 containers store reference-compressed records; pass `--ref <ref.fa>` (same reference used at encode time) |
| `corpus: invalid: metadata truncated: recipe` (or `metadata truncated: ...` / `metadata varint ...`) from `corpus info|list|verify|extract|range` | Crafted or corrupted ONTC v1/v2 metadata has an out-of-bounds length/count field (e.g. recipe length 100000 or 0x7FFFFFFF with recomputed CRCs). `open_archive` bounds-checks every metadata length before indexing and rejects cleanly with exit 1, no trap (Wave 8F D26 fix) |
| `corpus: invalid: bgzf recipe content size mismatch` / `bgzf recipe output size mismatch` / `bad bgzf recipe block` from `corpus range` | Crafted or corrupted BGZF recipe metadata (e.g. `n_blocks=0`, reduced `comp_len`, invalid `comp_id`, wrong raw/output totals). Wave 11A validates the recipe before rebuilding blocks and rejects cleanly with exit 1 (matching `verify`/`extract`) |
| `sidecar container size mismatch` / `sidecar container sha256 mismatch` / `sidecar block size mismatch` / `sidecar block count mismatch` from `get-record`/`get-read`/`get-region`/`get-block --index`/`bench-random`/`index build` | The `.oidx` sidecar belongs to a different container or was tampered with. v3 sidecars carry the container SHA-256; v1/v2 sidecars are checked by container size, block size, and block count. Rebuild with `ontzip index build <container>` (Wave 11A) |
| `pod5-to-ontr` prints usage and exits 1 | Missing `<in.pod5>` or `<out.ontr>`; usage: `pod5-to-ontr <in.pod5> <out.ontr> [--stride N] [--limit N]` |
