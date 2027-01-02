# ONTZ Experiment Ledger

Current build (Wave 15D H2k final verification on `main` `c4fa0a4` = structured FASTQ header codec (FQZ10/FQZ9 header flags bit 2 typed-column, bit 3 raw-zstd UUID-header fallback) + structured BLOW5 metadata (B5Z2/B5Z3 inner version 4) (`e7b0d4c` merged onto Wave 15B H2k `9b1933f`) on Wave 15B ONTC DNA-CM2 block codec `BLOCK_DNA_CM2 = 4` (`84b3046` merged onto Wave 15A H2k `161ed44`) on Wave 15A FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28): `build/ontzip` **11,931,395 B** sha256 `36f2971395984dd69923bf89773ddffb3e762b020ce139ae5e174db5d0138237`, `build/ontzip-linux` **12,276,832 B** static x86-64 ELF sha256 `0fdccaf2ab829de85d5ffd9db3f94d6e555a625c7796a6b2666c15ede82e3271`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **328/328** (0 failures, 0 skipped, 0 timeouts, 92 s, host load 2.7–5.8; 328 tests = 322 Wave 15B + 6 Wave 15D), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `36f29713…`), Python **46/46** (3.090 s; 25 skipped without pod5 corpus), `make lib-test` 13/13 (`build/libontzip.dylib` 10,467,404 B `1f9c13fb…`, `build/libontzip.a` 15,462,400 B `8c3152e9…`), `make linux` ok. Adds FQZ9/FQZ10 header-section flags bit 2 structured typed-column (legacy tokenized bit 1 decode-only) and bit 3 raw-zstd UUID-header fallback: FQZ10 no-ref now encodes heterogeneous UUID-headered FASTQ (hg002 10,782,077 → 4,930,925 B), sizes gm 76,418,655 → **76,398,740 B** (−19,915 B), zymo 155,010,632 → **153,543,279 B** (−1,467,353 B), 16S 270,171,281 → **269,986,436 B** (−184,845 B), v2 gm 77,933,887 → **77,919,792 B** (−14,095 B); FQZ9 v3 mode 0 uses the same header section. Adds structured BLOW5 metadata (B5Z2/B5Z3 inner version 4, typed-column format 1, emitted only when strictly smaller than `zstd_best2(12,19)` of `meta_raw`, else version 2/3 byte-identically): UHR B5Z2 655,761,223 → **655,480,870 B** (−280,353 B), UHR B5Z3 644,903,446 → **644,623,093 B** (−280,353 B). 16-member archive re-created on the combined build: **1,583,113,580 B** sha256 `dd90b38b1cfef6217117cce8a44263426776c2a1c323907141c86157f0fe8995` (174,254 chunks, 211 blocks: 150 raw, 33 zstd, 0 LZMA, 28 DNA-CM2; −666,517 B (−0.0421%) vs Wave 15B H2k 1,583,780,097 B `f06553d5…`, −1,031,574 B (−0.0651%) vs baseline 1,584,145,154 B `d3d94ace…`); verify OK 16/16; plasmid_basecalls routing unchanged (`fastq-cons`); old binaries reject new payload formats cleanly (`fastq header` / `Unknown frame descriptor`), new binary decodes old 15B and baseline H2j archives byte-exactly. Full conformance matrix fresh on `36f29713…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T09:54:01Z–2027-01-02T12:21:06Z, merged 2027-01-02T12:34:47Z, host load 1.9–8.0 at window boundaries, spikes to 17–51 during concurrent archive/range checks, load-confounded): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=36f29713…`; all 135 Wave 15B entries present with identical decoded SHA-256, and only 12 container sizes reduced — the four FQZ10 no-ref entries (gm 76,418,655 → 76,398,740 B, zymo 155,010,632 → 153,543,279 B, 16S 270,171,281 → 269,986,436 B, v2 gm 77,933,887 → 77,919,792 B), the two UHR BLOW5 entries (B5Z3 644,903,446 → 644,623,093 B, B5Z2 655,761,223 → 655,480,870 B), and the six fastq-cons 1t/4t entries from the same shared structured header section (gm 81,856,090 → 81,837,569 B, 16s 304,824,907 → 304,722,400 B, zymo 168,120,059 → 166,825,140 B); all other 123 containers byte-identical, all 135 decoded SHA-256 values identical to Wave 15B H2k; see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `36f29713…` (2027-01-02T09:38:33Z–2027-01-02T09:47:46Z, 553 s, host load 1.6–2.9; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **43/43** probe results (41 Wave 15B probes + new `fqz10_structured` and `blow5_meta_v4` probes: 34 + 27 crafted mutations → 61 clean_fail / 0 accepted / 0 crash, flag bits 2/3 and v3 structured, B5Z2/B5Z3 v4 metadata, v2 fallback byte-identical 4/4, old-15B-binary rejection, old tokenized/v2/v3 archive decode), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.19). x86-64 Linux runtime verified on GitHub Actions run 53282123462 (head `de7f521d`, asset sha256 `0fdccaf2…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 63.3 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A/15B/15D changes).

Earlier build (Wave 15B H2k final verification on `main` `1fb261e` = ONTC DNA-CM2 block codec `BLOCK_DNA_CM2 = 4` (`84b3046` merged onto Wave 15A H2k `161ed44`) on Wave 15A FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28): `build/ontzip` **11,782,275 B** sha256 `ff280bc80a7b5d3647b9e5174e55ab88f2c9c853855f7f5bfa9adf92f8a571f3`, `build/ontzip-linux` **12,141,856 B** static x86-64 ELF sha256 `ea16cc2beeb3727cb610a5c8d1552a4fb8852d33c0eea9cb7bb7eeba5b5f5a59`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **322/322** (0 failures, 0 timeouts, 86 s, host load 2.5–4.9; 322 tests = 317 base + 4 Wave 15A + 1 Wave 15B), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `ff280bc8…`), Python **46/46** (3.114 s; 25 skipped without pod5 corpus), `make lib-test` 13/13 (`build/libontzip.dylib` 10,285,676 B `35453c8a…`, `build/libontzip.a` 15,133,896 B `4d89b63d…`), `make linux` ok. Adds append-only ONTC v2 block codec `BLOCK_DNA_CM2 = 4` (`src/ffi/dnacm.c`) for DNA/FASTA candidate blocks ≥1 MiB (`DNA_CM2_MIN_BLOCK = 1_048_576`), a port of the B4 `cm_dna` context-mixing model (mask-aware skipnon, 3 logistic mixers, 2 APM/SSE stages, `hbits24`, 16/24-mer verified match model) with `DNA2_MAX_INFLIGHT = 2` (pthread gate; ~1.75 GB for two 873 MB model instances); codec 3 retained for <1 MiB candidates and old archives; old readers reject codec 4 cleanly (`corpus: invalid: bad block table entry`). 28 DNA blocks 50,827,639 → **50,462,587 B** (−365,052 B, −0.7182%), 1.737034 → 1.724558 bits/ACGT, all 28 smaller; 2-member FASTA archive 50,856,226 → **50,491,347 B** (−364,879 B, −0.7175%). 16-member archive re-created on the combined build: **1,583,780,097 B** sha256 `f06553d51c8909e81eb6616a64ce6fda468a4059391ecf5c9a19a2cdeb565d1b` (16 members, 3 refs, 174,436 chunks, 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM2; `blocks_comp` 1,583,246,506 B, metadata raw 1,958,481 / comp 533,495 B; −365,057 B vs baseline 1,584,145,154 B `d3d94ace…` = −365,052 B DNA blocks + −5 B metadata comp; 184 non-DNA block payloads byte-identical, metadata prefix before block table identical; create 910.34 s real / 3,472.54 user / 11.56 sys, max RSS 4,182,261,760 B; verify OK 16/16 768.80 s / 2,557.40 user / 5.87 sys, max RSS 3,253,960,704 B; old 15A binary `55fbf510…` rejects it cleanly; new binary decodes the baseline H2j codec-3 archive byte-exactly). Block-layout trade-off measured (single-block persistence rejected: 5.55×/4.05× create wall, 7.8× range latency, ~1 GB/stream RSS); default stays 8 MiB per-block codec 4. Full conformance matrix fresh on `ff280bc8…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T06:01:24Z–2027-01-02T09:01:05Z, merged 2027-01-02T09:13:32Z, host load 2.7–59 (2.67 at start, 2.81 at end; brief 59 spike at 08:16 from concurrent host activity, typical 3–20)): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=ff280bc8…`; all 135 Wave 15A/H2j entries present with identical decoded SHA-256 and identical container sizes (Wave 15B changes only ONTC block-codec selection for DNA blocks ≥1 MiB; conformance fixtures use no large ONTC DNA blocks); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `ff280bc8…` (2027-01-02T06:50:32Z–2027-01-02T07:02:56Z, 744 s, host load 4.8–8.3; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **41/41** probe results (40 Wave 15A probes + new `ontc_dna_cm2` probe: mixed codec-4/codec-3 archive, pure codec-4, small codec-3, `--no-dna-cm`, 7 valid ranges, 43 crafted payload/metadata/truncation mutations → 38 clean_fail / 5 accepted_valid / 0 mixed / 0 silent corruption, old-15A-binary rejection, old codec-3 archive decode/creation), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.18). x86-64 Linux runtime verified on GitHub Actions run 53266818886 (head `9cb42cd`, asset sha256 `ea16cc2b…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 53.5 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A/15B changes).

Earlier build (Wave 15A H2k final verification on `main` `27519fc` = FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28): `build/ontzip` **11,765,619 B** sha256 `55fbf510e275a1bf88653fcc3a290c2bf6b5155476c9e9bb4747475ec9c0ba36`, `build/ontzip-linux` **12,128,800 B** static x86-64 ELF sha256 `5b7ac6100e0726183ff3a015a7243d6f878bd148bcb3e802ab9b35ae6c7dd628`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test` **321/321** effectively (318 passed + 3 timeouts at `--timeout 120`, 240 s for the SME test, host load 30–37; the 3 timeouts — SME at 240 s and two `platform v2 bam2 real multi-block random access` tests at 120 s — all pass standalone at higher timeouts: SME 561 s at load 31–53, bam2 63 s and 24 s; 0 assertion failures), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `55fbf510…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,285,676 B `981be663…`, `build/libontzip.a` 15,119,360 B `4d973b51…`), `make linux` ok. Full conformance matrix fresh on `55fbf510…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T02:11:28Z–2027-01-02T05:26:50Z, merged 2027-01-02T05:39:17Z, host load 2.5–113 (peak from the concurrent 8T/4T conformance decoders; the device was offline 02:38–02:49 and 03:06–03:36, pausing the run)): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=55fbf510…`; all 135 H2j entries present with identical decoded SHA-256 and identical container sizes (no default changes; FQZ9 v3 is opt-in via `--ref`/`--paf`); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `55fbf510…` (2027-01-02T01:44:58Z–2027-01-02T02:09:54Z, 1,496 s, host load 11–52; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **41/41** (40 previous + new `fqz9_v3_paf` probe with 46 checks: good round-trip/verify/info/index/get-record/get-range, bad/false/stale PAF and `*AA`/`*aa`, wrong/missing reference SHA/contig/length, container and archive mutations, flag rejections, old-binary rejection), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.17). GRCh38 no-alt real-data verification (`GCA_000001405.15_GRCh38_no_alt_analysis_set.fna.gz` 872,949,833 B sha256 `fb4243eb…` → `.fna` 3,144,230,986 B sha256 `9cce8b92…`, 195 contigs; minimap2 2.31-r1302 `-x map-ont -t 4 -c --cs=short --secondary=no`; host load 12–52): gm24631 v3 **54,253,769 B** (7 blocks, 3.5285 b/base, -29.01% vs FQZ10 76,418,655 B; enc 71.69 s / dec 68.71 s, RSS 638,140,416 / 652,017,664 B) and hg002 v3 **4,146,680 B** (1 block, 6.1847 b/base; enc 13.74 s / dec 20.18 s, RSS 210,862,080 / 181,207,040 B), decoded SHA-256 = sources (`417e1b94…` / `03a16671…`), `verify` rc 0, `info --deep --ref` `payloads_verified=true`, `index build` 3,886 records, `get-record 100` / `get-range 1000000 4096` byte-exact; missing/wrong reference rejected cleanly (`reference required`/`reference open`/`SHA-256 mismatch`/`contig table mismatch`, rc 1, no output), old binary `846289b7…` rejects v3 (`BadVersion { version: 3 }`, no output; `verify` `bad_version`; `info --deep` `payloads_verified=false`), no-ref FQZ10 gm **76,418,655 B** `829aac1a…` byte-identical on old and new binaries. x86-64 Linux runtime verified on GitHub Actions run 53255358105 (head `66aa903`, asset sha256 `5b7ac610…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 56.0 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A changes).

Earlier build (Wave 13+14 H2j final verification on `main` `b2fbcf1` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-01, Blood v0.0.28): `build/ontzip` **11,699,123 B** sha256 `846289b729788c7bd3bd551674852a62136b9c55204fed88bad6128104c350a6`, `build/ontzip-linux` **12,054,816 B** static x86-64 ELF sha256 `3b53e1e7cbbe81cee62d8e4af1e9c807d792b35d9b00bc794ae59f85c6f9ada3`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **317/317**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `846289b7…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`), `make linux` ok. Full conformance matrix fresh on `846289b7…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T12:18:57Z–14:36:14Z, merged 14:48:17Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=846289b7…`; all 135 H2i entries present with identical decoded SHA-256 and exactly the 15 expected container-size changes (12 `integrated-cli-bam2-*` entries: tumor +123,217 B, normal +89,867 B, demo +81,585 B; 3 `integrated-cli-fastq-nn-*` entries: gm +1,548 B, zymo +1,559 B, 16S +1,560 B) plus updated `expected_bytes`; see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `846289b7…` (2027-01-01T12:18:57Z–12:49:54Z, 1,857 s, host load 85–200 from sibling threads; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 40/40 (38 previous + new `fqz10_sme_batch`, `bamz6_default_block`), audit 48 probes 47 ok / 1 info / 0 defects (46 previous + new `bam2_default_block_size`, `fqz10_sme_roundtrip`; the two H2i `info` probes `help_no_dna_cm` and `corpus_range_overflow` are now `ok`; only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.16). Combined 16-member ONTC archive on the final tree **1,584,145,154 B** sha256 `d3d94ace3c9eea359dabf966dde0be81394705db385debe96ab174220523455d` (16 members, 3 refs, 174,436 chunks, 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM; create 1,983.18 s real / 3,950.88 user / 35.22 sys, max RSS 3,239,575,552 B; delta vs H2i archive 1,583,848,593 B `90715720…` = +296,561 B from the 6 MiB BAMZ and T=128 FQZ10 defaults). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **1,251.63 s real / 2,739.04 user / 23.03 sys, max RSS 2,240,888,832 B** (13:58:29Z→14:19:21Z). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 34.74 s real / 119.08 user / 1.11 sys / 1,468,661,760 B RSS at `--threads 12` and 111.04 s / 109.27 / 0.93 / 393,527,296 B at `--threads 1`; `chr20.fna` (65,518,244 B) 8.62 s / 30.64 / 0.35 / 1,466,531,840 B at 12T and 29.35 s / 28.80 / 0.26 / 393,969,664 B at 1T; SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12/12) and full extracts of all 4 routed members are byte-identical to source (0.23–1.10 s per range, 4.59–10.72 s full extracts); full extracts of the 3 BAM members stream to SHA-256 = source (`demo.bam` 180.33 s, `demo_normal.bam` 123.41 s, `demo_tumor.bam` 181.59 s at 12T). BAM partial ranges (Wave 13A path): 8/8 byte-identical vs source slices (23.27–56.74 s for non-empty ranges, 0.17 s for empty/clamp; load 7–17), bad requests fail cleanly rc=1–2. Old reader `999bfd1d…` reads the archive (`corpus info` rc=0), extracts the 6 MiB BAM2 `demo.bam` member byte-exactly (69,977,139 B `c48afe5d…` = source, 256.33 s at 12T), and rejects the new FQZ10 T=192 zymo member cleanly (rc=1 `corpus: invalid: decode failed ... fastq-nn quality decode`); Wave 13A/14A readers also read `corpus info` rc=0. Feature verification on `846289b7…`: Wave 13A `corpus range` overflow → rc=2 `corpus: range overflow: offset + length exceeds u64`; `--help` lists `--no-dna-cm`/`--no-lzma`/`--threads`; BAM2 random-access slice `demo_tumor.bam` chr20:17350000-17360000 (raw BAM 7,238,414 B `d2e8bb65…`, 173 records) encodes to 1,817,130 B `6c726949…` (block_size 6,291,456) and decode, `bam2sam`, `get-block` 0+1 concat, `get-record` 4/4 and `get-region` (158 records, 6,698,010 B, `7e2980ea…`) are byte-exact. FQZ10 (Wave 14A): gm default T=128 **76,418,655 B** `829aac1a…` (10 blocks), `ONTZIP_SME=0` 76,417,107 B `30bbdffc…`, `ONTZIP_SME_T=16` 76,417,259 B `928feab1…` byte-identical to canonical T=16, decoded `417e1b94…` = source; zymo with model 155,010,632 B `548bb553…` (19 blocks, T=128), decoded `4fb5bda6…`; 16S with model 270,171,281 B `dc859bd0…` (33 blocks, T=128), decoded `d8ea3349…`; old T=4 containers decode byte-exact on old and new readers, new T=128/T=192 containers are rejected cleanly by the old reader. BAMZ v6 (Wave 14B): tumor 91,593,234 B `dbe4c1b1…` (62 blocks), normal 41,653,647 B `ae0403d0…` (27), demo 30,208,111 B `944a257a…` (21), decoded SHA-256 = raw BAMs (`a1258890…`, `656f95f8…`, `cdb6ed56…`); explicit `--block-size 32M` reproduces tumor 91,470,017 B `edb4dbbc…` and demo 30,126,526 B `5e95373f…`; old binary `999bfd1d…` decodes new 6 MiB containers byte-exactly and the new binary decodes old 32 MiB containers byte-exactly (H2j timings are load-confounded; use the low-load Wave 14B numbers). VCF4 re-measured: GIAB **20,599,877 B** `47738bb6…`, Tier1 **9,795,367 B** `486b74d6…`, SUP **19,668,485 B** `26cb077f…`, decoded SHA-256 = sources. x86-64 Linux runtime verified on GitHub Actions run 53137245545 (head `9b0c78a`, asset sha256 `3b53e1e7…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 57.6 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2j (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B changes).

Earlier build (Wave 14B BAMZ v6 6 MiB default + SME batch worker policy on `main` `3e25cad`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,699,123 B** sha256 `846289b7…`, `build/ontzip-linux` **12,054,816 B** static x86-64 ELF sha256 `3b53e1e7…`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **317/317**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `846289b7…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`), `make linux` ok.

Earlier build (Wave 11+12 H2i final verification on `main` `8e58609`, build base `6d85ab1` = Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8` / Wave 10 H2h `3ecd996`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,666,019 B** sha256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`, `build/ontzip-linux` **12,048,096 B** static x86-64 ELF sha256 `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`), `make linux` ok. Full conformance matrix fresh on `999bfd1d…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T05:44:21Z–07:36:30Z, merged 07:36:57Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped (explicit `--experiment` selection of the 70 runnable experiments; the 31 non-runnable discovery entries H2h listed as skipped are not part of this run), **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=999bfd1d…`; all 129 H2h entries present with identical decoded SHA-256 and only the 9 VCF4 size changes (3 experiments × GIAB/SUP/Tier1) plus 6 added `integrated-cli-bam2-1t`/`integrated-cli-bam2-ref-1t` entries (3 bam corpora each; +102 edge checks, +6 extra checks); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `999bfd1d…` (2027-01-01T06:10:13Z–06:26:18Z, 965 s; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 38/38 (35 previous + new `ontc_dna_cm`, `vcf4_side_streams`, `ontc_bam_range`), audit 46 probes 43 ok / 3 info / 0 defects (2 new observations: top-level `--help` omits `--no-dna-cm`/`--no-lzma`; pre-existing `corpus range` offset+length u64 overflow trap at `src/corpus/cli.blood:220`, not fixed; see `docs/REDTEAM_WAVE4.md` §13.14). Combined 16-member ONTC archive on the final tree **1,583,848,593 B** sha256 `90715720e24c6bc036662fd60197c5bf6e7963d46b719add320da00a62ef4444` (16 members, 3 refs, 174,194 chunks, 212 blocks: 153 raw, 31 zstd, 0 LZMA, 28 DNA-CM; create 1,393.82 s real / 4,313.63 user / 17.50 sys, max RSS 4,540,497,920 B; delta vs Wave 12A archive 1,585,502,696 B `19d4e285…` = −1,654,103 B; vs Wave 11B baseline 1,588,552,216 B `41e44ef4…` = −4,703,623 B). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **2,362.71 s real / 5,452.64 s user / 14.91 s sys, max RSS 2,366,062,592 B** (06:07:41Z→06:47:04Z, load 15.62→26.92). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 41.08 s real / 132.69 user / 0.75 sys / 1,463,517,184 B RSS at `--threads 12` (load 21.79→22.59) and 113.41 s / 113.08 / 0.25 / 394,100,736 B at `--threads 1` (load 22.59→11.15); `chr20.fna` (65,518,244 B) 11.31 s / 35.36 / 0.48 / 1,466,499,072 B at 12T (load 11.15→11.70) and 29.57 s / 29.43 / 0.09 / 393,428,992 B at 1T (load 11.70→10.78); SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12 cases, load 10-24): all 12 byte-exact vs the original source file slice (4×64 KiB main ranges + 0+100 + 50,000,000+131072 + tail clamps 868 / 38,211 / 48,955 B + empty range 0 B `e3b0c442…` + 0+100); 0.17-1.43 s each, max RSS 57.5-346.8 MB. Full extracts streamed to SHA-256 for all 4 routed members match the source (`giab_hg001_happy.vcf.gz` 11.22 s / 359.6 MB RSS, `hg002_sup_wf_sv.vcf.gz` 4.53 s / 816.9 MB, `hg002_sv_tier1_v0.6.vcf.gz` 5.16 s / 305.9 MB, `chrom_acc_pba15156_pileup_A0.bed.gz` 8.96 s / 355.6 MB at `--threads 12`, load 6.75→7.58); full extracts of the 3 BAM members streamed to SHA-256 = source (`demo.bam` 271.30 s / 430.96 user / 1,257,865,216 B RSS, `demo_normal.bam` 233.47 s / 418.88 / 714,129,408 B, `demo_tumor.bam` 329.74 s / 623.29 / 918,110,208 B at `--threads 12`, load 7.58→2.39). BAM partial ranges (Wave 11B path) on the final archive: demo b3 211.76 s / 478.56 user / 770,293,760 B RSS (load 11.27→16.34); normal b0 227.71 s / 760.42 user / 476,299,264 B (load 16.34→15.54); tumor b3 412.72 s / 1,193.81 user / 690,667,520 B (load 15.54→43.91); demo boundary (blocks 0+1) 506.88 s / 752.93 user / 832,028,672 B (load 43.91→37.96); normal boundary 380.99 s / 686.42 user / 775,536,640 B (load 24.87→27.94); tumor boundary 395.94 s / 648.05 user / 1,145,143,296 B (load 27.94→11.09); demo empty 103.44 s / 103.14 user / 679,133,184 B (load 11.09→6.75); demo clamp 102.81 s / 102.56 user / 746,274,816 B (load 6.75→6.75). All 8 outputs byte-identical to the original `corpora/wave2/*.bam` slices (SHA-256 `1017f9a6…`, `941893a3…`, `f76bc4bc…`, `db391fa6…`, `ff5a79ec…`, `210a366a…`, `e3b0c442…`, `41f45e0c…`); bad requests (non-numeric offset/length, negative, missing member, 2^63 with len 0) fail cleanly rc=1-2. Note: the empty/clamp ranges take ~103 s single-thread CPU because `extract_range_ontz_bgzf` materializes the in-memory BAM reference from the ONTC ref member (`demo.fasta` 238 MB / `chr20.fna` 65 MB), which on the final tree are DNA-CM blocks (single-thread DNA-CM decode ~2.4 MB/s: 113.4 s for demo.fasta, 29.6 s for chr20.fna; LZMA in Wave 11B decoded in ~1.7 s). The range slice itself decodes only the overlapping BAM2 blocks; outputs are byte-exact. Wave 11B landing numbers were 86-330 s per range at load 4-26; H2i times are higher because of load 11-44 plus the DNA-CM ref decode. Old readers `bf2b6537…` / `86315f12…` / `4afd26f9…` / `2d1052a7…` reject the archive cleanly (`corpus: invalid: bad block table entry`). VCF4 re-measured on `999bfd1d…`: GIAB **20,599,877 B** (`de5edef1…`), Tier1 **9,795,367 B** (`acb72e39…`), SUP **19,668,485 B** (`787c06c9…`), decoded SHA-256 = source. `--no-dna-cm` chr20.fna archive 14,324,590 B `51045106…` (8 LZMA blocks, 0 DNA-CM; verify OK; extract SHA-256 = source). x86-64 Linux runtime verified on GitHub Actions run 53097702144 (head `dba7c88`, asset sha256 `cc915742…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 commands pass** (failures=0, 88.5 s; every size and SHA-256 matched the captured outputs; the `info` example now runs on `/tmp/ontz-qs/signal.ontz`; Python 46/46 tests). docs/RELEASE_NOTES_v1.0.1.md still describes the v1.0.1 candidate at `3ecd996` (tag/release pending; Wave 11+12 post-candidate changes are summarized in CHANGELOG.md and docs/RESULTS.md).

Earlier build (Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,666,019 B** sha256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`, `build/ontzip-linux` **12,048,096 B** static x86-64 ELF sha256 `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`), `make linux` ok. Adds ONTC v2 block codec `BLOCK_DNA_CM = 3` (`src/ffi/dnacm.c`) for DNA/FASTA blocks: blocks 0–27 LZMA 53,490,329 B → DNA-CM 50,827,639 B (−2,662,690 B, −4.9779%), 1.828031 → 1.737034 bits per ACGT base; full 16-member archive measured on `7c402ac` + Wave 12A **1,585,502,696 B** sha256 `19d4e2851d13ccd34d5f6c6b608aca105e5f2a21d8f1ecbe0ac9bc1dc676f009` vs Wave 11B baseline 1,588,552,216 B `41e44ef4…` = **−3,049,520 B (−0.1920%)** (vs Wave 11C 1,588,165,398 B `ad907ab8…` = −2,662,702 B; blocks 154 raw / 30 zstd / 0 LZMA / 28 DNA-CM; create 1,190.17 s real / 4,030.19 s user / 9.59 s sys, max RSS 4,605,132,800 B; verify OK 16/16 1,171.79 s real / 3,343.34 s user / 7.21 s sys, max RSS 3,760,013,312 B; `demo.fasta` extract 35.99 s / 1,470,152,704 B RSS at `--threads 12` and 100.07 s / 393,543,680 B RSS at `--threads 1`, `chr20.fna` 8.19 s / 1,466,548,224 B RSS at 12T and 25.94 s / 393,461,760 B at 1T, SHA-256 = source; old reader `86315f12…` fails cleanly `corpus: invalid: bad block table entry`). Wave 12B VCF4 side-stream and Wave 11B range decode landed concurrently; the combined final-tree archive was not re-created. Full conformance matrix, red-team refresh, and x86-64 Linux runtime verification were not re-run for Wave 12A (Wave 10 H2h / Wave 11A results remain the reference; superseded by the H2i final verification above).

Earlier build (Wave 12B VCF4 side-stream compression on Wave 11C ONTC probe fix `7c402ac`, 2027-01-01: VCF4 side-stream LZMA1 method 2 and container-wide side table method 4 (`FLAG_GLOBAL_SIDES`); on Wave 11C, Wave 11A fixes, Wave 11D Python libontzip backend, Wave 10 H2h; Blood v0.0.28): `build/ontzip` 11,616,147 B sha256 `4afd26f97acdc276ab5bab287e529902df15aa0b7493e98189b7e6ad4adf60a1`, `build/ontzip-linux` 11,988,832 B sha256 `50b2c74b4c9d3c33ad0af4c7cd65d5a0e1d054f53ff807ecb63db49c27ebafb8`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **310/310**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `4afd26f9…`), `make lib-test` ok (15 exported symbols, 13 ctypes tests; `build/libontzip.dylib` 10,202,860 B `081aeca1…`, `build/libontzip.a` 14,962,032 B `3050eb4d…`), Python **46/46**, `make linux` ok. VCF4 sizes: GIAB **20,599,877 B** (`de5edef1…`), Tier1 **9,795,367 B** (`acb72e39…`), SUP **19,668,485 B** (`787c06c9…`) = −1,645,312 B on the two SV VCFs (−5.29%) and −1,957 B on GIAB; old readers reject new containers cleanly (`CodecError.Truncated`/`Invalid`, exit 1). Full conformance matrix, red-team suites, and x86-64 Linux runtime verification were not re-run for Wave 12B (Wave 11A / Wave 10 H2h results remain the reference).

Earlier build (Wave 11C ONTC probe fix on Wave 11A/11D `8e2f4d8`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,549,683 B** sha256 `13e29b8d05d9cfca88a3e973e27a02ac361ef3cb806ba14c7b5bee5bc1360ddd`, `build/ontzip-linux` **11,921,120 B** static x86-64 ELF sha256 `7a65e53dfbcc453fd6363d3e3229103c0f614fd16be561d1798352e32bfb0e94`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **307/307**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `13e29b8d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `8f0f8df3…`, `build/libontzip.a` 14,876,048 B `4affc7da…`), `make linux` ok. ONTC writer change: always try zstd-19, LZMA only when zstd-19 is <1% smaller than raw; 28 raw blocks now store as zstd; full 16-member archive **1,588,165,398 B** sha256 `ad907ab89da3f28dcfda144346a8e964dd2f6d968fa11eb9aa7ed5610419968a` vs baseline 1,588,552,216 B `41e44ef4…` (−386,818 B; create 1,362.63 s real / 4,084.39 s user / 10.19 s sys; `verify_new16.py` OK (30/30 zstd blocks decompressed + CRC32C match; 28 raw→zstd blocks match zstd-19 sizes; all 184 other blocks unchanged; metadata raw differs only in block table: 28 codec bytes + comp_len/data_off fields; header offsets consistent); affected members 7, 8, 9, 10, 11, 13, 14 extracted streaming to SHA-256 matching `corpus info`; old binary `86315f12…` info rc=0 and member 11 extraction SHA-256 match; `corpus info` rc=0); ONTC v2 format/codecs unchanged and old readers accept new archives. Full conformance matrix, red-team refresh, and full 16-member verify were not re-run for Wave 11C (Wave 10 H2h / Wave 11A results remain the reference).

Earlier verified build (v1.0.1 candidate + Wave 11A fixes on Wave 11D `4fa2cfa` / Wave 10 H2h `3ecd996`, 2027-01-01: Wave 11A fixes four Wave 10 H2h observations — ONTC `corpus range` BGZF recipe validation, `.oidx` v3 container SHA-256 binding, VCF gzip-prefix > `--block-size` guard, `--help` `--threads N`; on Wave 10A libontzip C ABI, Wave 10B `version`/v1.0.1 bump, Wave 10C ONTC parallel block compression + streaming VCF/BED range decode + verify cache/lanes, Wave 10D BAMZ multi-block standalone decode/random access, on Wave 9 H2g `c420996`; Blood v0.0.28): `build/ontzip` 11,549,683 B sha256 `86315f1268ad8a4cce855f4ceef63480299fade1ef091decf5cf83ea9a9fe524`, `build/ontzip-linux` 11,921,184 B sha256 `3d22eaacb901bcd40ffa44335794914f64b95b7794f713b5c84c701b65231377`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` 306/306, `selftest` 34/34, legacy conformance 50/50 (16 legacy, 34 current; refreshed for `86315f12…`), `make lib` / `make lib-test` ok (15 exported symbols, 13 ctypes tests; `build/libontzip.dylib` 10,202,860 B `8f0f8df3…`, `build/libontzip.a` 14,876,048 B `4affc7da…`), Python 46/46, `make linux` ok; red-team suites fresh on `86315f12…` (serious_total=0; corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 35/35 (`ontc_stream_range` crafted=89 clean_fail=79 accepted_valid=10, `bamz_random_access` bad=12 sidecar=17 sidecar_bind=2), audit 43 probes 42 ok / 1 info / 0 defects). Full conformance matrix, 16-member ONTC archive, and x86-64 Linux runtime verification were not re-run for Wave 11A (Wave 10 H2h results on `bf2b6537…` / `2cfa8746…` remain the reference). The v1.0.1 tag and GitHub release are not created yet (candidate pending tag/release; see [RELEASE_NOTES_v1.0.1.md](RELEASE_NOTES_v1.0.1.md)).

Earlier v1.0.1 candidate build (superseded — Wave 10 H2h final verification on `5b95cba`, 2027-01-01: Wave 10A libontzip C ABI, Wave 10B `version`/v1.0.1 bump, Wave 10C ONTC parallel block compression + streaming VCF/BED range decode + verify cache/lanes, Wave 10D BAMZ multi-block standalone decode/random access, on Wave 9 H2g `c420996`; Blood v0.0.28): `build/ontzip` 11,533,043 B sha256 `bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432`, `build/ontzip-linux` 11,903,328 B sha256 `2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` 304/304, `selftest` 34/34, legacy conformance 50/50 (16 legacy, 34 current; refreshed for `bf2b6537…`), `make lib` / `make lib-test` ok (15 exported symbols, 13 ctypes tests; `build/libontzip.dylib` 10,153,244 B `e7b0b5b7…`, `build/libontzip.a` 14,870,672 B `7218adad…`), Python 29/29, `make linux` ok; full conformance matrix fresh on `bf2b6537…` (68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, 1,909/1,909 edge-case checks, 66/66 extra checks), red-team suites fresh on `bf2b6537…` (serious_total=0; corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 35/35 (33 + `ontc_stream_range` + `bamz_random_access`), audit 41 probes 40 ok / 1 info / 0 defects), 16-member ONTC archive 1,588,552,216 B sha256 `41e44ef4…` (16 members, 3 refs, 174,357 chunks, 212 blocks; create 1975.38 s real / 4561.50 s user / 15.85 s sys, max RSS 2,222,800,896 B at load 17.07→50.77; verify 1833.32 s real / 4395.22 s user / 11.52 s sys, max RSS 2,381,955,072 B, OK 16/16; 12/12 routed VCF/BED range reads byte-identical to full extracts, 0.15–1.50 s, RSS 48–120 MB under load 45–57), x86-64 Linux runtime verified on GitHub Actions run 53068715636 (asset sha256 `2cfa8746…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). The v1.0.1 tag and GitHub release are not created yet (candidate pending tag/release; see [RELEASE_NOTES_v1.0.1.md](RELEASE_NOTES_v1.0.1.md)).

Earlier intermediate post-1.0.0 build (superseded — Wave 10C on Wave 10A/10B, 2027-01-01, base `c10f8fc`; Blood v0.0.28): `build/ontzip` 11,499,891 B sha256 `9fd9603044dd8634f07cb9e35f0933a1fa6bb8f4c2470693026d0301d405a837`, `build/ontzip-linux` 11,864,160 B sha256 `ea5a8072178e49dd6cc6739d3227f13ebc2a7183251ebd54384ebbe335d19c07`; adds Wave 10C parallel ONTC block compression, streaming VCF/BED range decode, verify decode-cache/lanes, on Wave 10A libontzip C ABI + Wave 10B `version`/v1.0.1 bump. Gates: `blood check` ok; `blood lint` 0 findings (1 pre-existing advice); `blood test --timeout 120` **303/303**; `selftest` 34/34; legacy conformance **50/50** (16 legacy, 34 current; refreshed for `9fd96030…`); `make linux` ok. The intermediate v1.0.1 binaries were gates-verified only; the full conformance matrix, red-team suites, and x86-64 Linux runtime verification were not re-run on them (superseded by Wave 10 H2h, which re-verified the final build `bf2b6537…` / `2cfa8746…`).

Earlier verified build (v1.0.0 release — Wave 9 H2g on `c420996`, 2026-12-31: Wave 9A FQZ10 C SMix2 kernel + transposed 128/64 split pipeline, Wave 9B BAMZ v6 SME decode two-worker batch policy, Wave 9C competitor baselines docs, Wave 9D Python API package, Wave 9E v1.0.0 release readiness, on Wave 8 H2f `00d814e`; Blood v0.0.28):
`build/ontzip` 11,466,707 B sha256 `79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`, `build/ontzip-linux` 11,817,248 B sha256 `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **300/300**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `79bc926c…`), `make linux` ok. H2g final verification on `c420996`: full conformance matrix fresh on `79bc926c…` (2026-12-31T19:38:30Z–2026-12-31T20:58:12Z, 5 queues, merged 2026-12-31T21:01:41Z): **68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped**, every entry `build_sha256=79bc926c…` (new `sig-speed2` experiment; `sig-edge` bench rebuilt on the new tree; `integrated-cli-bam2-1t` / `integrated-cli-bam2-ref-1t` excluded as in H2e/H2f), **1,909/1,909 edge-case checks** and **66/66 extra checks** pass; all red-team suites fresh on `79bc926c…` (2026-12-31T19:40:17Z–19:54:09Z, 832.3 s): **0 serious findings** (corrupt 16 codecs / 28,616 cases: 28,566 clean_fail, 50 accepted_invalid bam2; fuzz 21 targets / 1,856 cases: 1,280 file + 576 payload; stream 22/22; cross_version 47/47 (21 legacy); platform 33/33 with `bamz6_mm6` and `ontc_cram_recipe` `oob=74` all clean fail; audit 39 probes, 38 ok / 1 info / 0 defects; details in `docs/REDTEAM_WAVE4.md` §13.11); x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` run 53027258651 (2026-12-31: asset sha256 verified, `ELF 64-bit LSB executable, x86-64, statically linked, stripped`, selftest 34/34, corpus selftest OK, legacy conformance 50/50 (16 legacy, 34 current), 9 byte-exact round-trips: signal-scm3, fastq, fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2); Python API 16/16 tests. Key sizes re-reproduced on `79bc926c…`: 16-member ONTC v2 archive **1,588,552,216 B** sha256 `41e44ef4…` (174,357 chunks, 212 blocks; BAMZ v6 members; create 2182.70 s real / 4159.46 s user / 39.27 s sys, max RSS 2,078,326,784 B); FST2 plasmid_subset 8M 116,636,621 B `d2f3fee0…`, signal_subset 56,578,012 B `d4712f0b…`, plasmid_556 516,167,464 B, chrom_acc_576 231,325,124 B; BAMZ v6 `bam2 --ref` tumor 91,470,017 B / normal 41,563,780 B / demo 30,126,526 B (decoded raw BAM `a1258890…` / `656f95f8…` / `cdb6ed56…`); FQZ10 76,417,107 B / 155,009,073 B / 270,169,721 B; VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B `8146a4c7…`.

Previous build — Wave 9B BAMZ v6 SME decode two-worker batch policy on `2266bb9` + Wave 9C + Wave 9A FQZ10 speed, 2026-12-31, base `00d814e` = v1.0.0 release + Wave 9D Python API + Wave 9E release readiness, Blood v0.0.28):
`build/ontzip` 11,466,707 B sha256 `79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`, `build/ontzip-linux` 11,817,248 B sha256 `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **300/300**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `79bc926c…`), `make linux` ok. Wave 9B is decoder-only (encoder output bytes unchanged; decoded raw BAM SHA-256 matches v5/v6): `bamz2_container_decode`'s SME batch path now uses two batch workers when a container has at most 16 blocks (each worker's batch fills up to 16 SMOPA columns per GEMM pass; four sparse workers doubled total SMOPA work), cutting 4T BAMZ v6 decode wall time on `demo_tumor.bam` from 350.61 s to **314.19 s** on the final build (**1.116x**, **1.2160 MB/s** raw BAM, decoded SHA `a1258890…`; 311.87 s / 1.2251 MB/s on the pre-rebase Wave 9B build `ea46902c…`, same `bamz2.c`), `demo_normal.bam` from 293.62 s to **212.10 s** (**1.384x**, SHA `656f95f8…`), and `demo.bam` from 241.16 s to **181.34 s** (**1.330x**, SHA `cdb6ed56…`); shared-batch row-split SME teams (team-of-4 / 2x2 / team-of-2) were byte-identical but slower on the full tumor container (421.13 / 374.83 / 365.28 s) and were not landed. Details in the Wave 9B sections of `docs/EXPERIMENTS.md`, `docs/BENCHMARKS.md`, `docs/PLATFORM.md`, and `docs/SPEC.md`.

Previous build — Wave 9A FQZ10 speed on `735bc81` + Wave 9A, 2026-12-31, base `00d814e` = v1.0.0 release + Wave 9D Python API + Wave 9E release readiness, Blood v0.0.28):
`build/ontzip` 11,466,707 B sha256 `dd5668874784ed156192cd3388d41a45a423f6f7a1584b8475b767591a283a5f`, `build/ontzip-linux` 11,817,248 B sha256 `266258c0e6ec46635fd84741af50b0ac529406d7620585af3d1e4619a85d960e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **300/300** (299 + new SMix2 C-vs-reference test), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `dd566887…`), `make linux` ok. Wave 9A FQZ10 (`--codec fastq-nn`) speed on gm24631 4T: encode **56.642 s = 4.354 MB/s**, decode **59.969 s = 4.113 MB/s** (`fqz9-speed` 3.52 -> 4.11 MB/s; host load 2.87 -> 5.88 encode / 5.88 -> 7.38 decode); containers byte-identical to baseline (gm 76,417,107 B `30bbdffc…`, zymo 155,009,073 B `547c9b03…`, 16S 270,169,721 B `e2e2e5da…`, gm200 5,033,608 B `f85b07f2…`), decoded SHA-256 matches raw (`417e1b94…`, `4fb5bda6…`, `d8ea3349…`, `e282f9d8…`); C SMix2 kernel (`src/ffi/smix2_kernel.c`) + transposed 128/64 split pipeline; full details in `docs/BENCHMARKS.md`, `docs/SPEC.md`, `docs/EXPERIMENTS.md`, `docs/PLATFORM.md` Wave 9A. The v1.0.0 release build remains `fd59bc10…` / `095e2801…` (release notes/quickstart).

Earlier verified build — Wave 8 H2f final verification on `00d814e`, 2026-12-31, build base main `caa61a3` + H2f fix `f201204` = Wave 8A2 FST2 C decode kernel + Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28):`build/ontzip` 11,416,851 B sha256 `fd59bc10c94a525dec5eeaaa291aaa54a49bce8cc8bf351cdabd0930ead345fc`, `build/ontzip-linux` 11,782,048 B sha256 `095e280108643e3a70650e719a918e4dc78c049b384b5bcc96b9d1894457dc1e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **299/299** (298 + 1 new FST2 C-vs-reference test), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `fd59bc10…`), `make linux` ok. H2f final verification on `caa61a3` (Wave 8A2 FST2 C decode kernel + Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R): full conformance matrix fresh on `fd59bc10…` (2026-12-31T03:00:07Z–2026-12-31T04:53:35Z, 5 queues, merged 2026-12-31T04:54:11Z): **67 experiments / 128 entries / 25 corpora, 0 failures, 0 probe failures, 14 skipped**, every entry `build_sha256=fd59bc10…` (3 new FST2 integrated CLI entries `integrated-cli-signal-fst2-4t`, `integrated-cli-pod5-fst2-plasmid-4t`, `integrated-cli-pod5-fst2-chrom-4t`); all red-team suites fresh on `fd59bc10…` (2026-12-31T02:42:28Z–2026-12-31T03:06:08Z): **0 serious findings** (corrupt 16 codecs / 28,616 cases: 28,566 clean_fail, 50 accepted_invalid bam2; fuzz 21 targets / 1,856 cases: 1,280 file + 576 payload; stream 22/22; cross_version 47/47 (21 legacy); platform **33/33** with the new `bamz6_mm6` probe and `ontc_cram_recipe` `oob=74` all clean fail; audit 39 probes, 38 ok / 1 info / 0 defects; details in `docs/REDTEAM_WAVE4.md` §13.10). H2f fix (`f201204`, `src/ffi/bamz2.c`): `bamz2_container_decode` loads the BAMZ v4 decode model for v4 payloads on non-SME hosts (previously only the SME batch worker path reloaded it), fixing legacy `bamz4` fixtures on x86-64 Linux and arm64 without SME (pre-H2f builds `49109b2a…` / `97b5583b…` failed `bamz4` with `CodecError.ChecksumMismatch` in GitHub Actions run 52885828860); x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` run 52886454198 (2026-12-31: asset sha256 verified, `ELF 64-bit LSB executable, x86-64, statically linked, stripped`, selftest 34/34, corpus selftest OK, legacy conformance 50/50 (16 legacy, 34 current), 9 byte-exact round-trips: signal-scm3, fastq, fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2). Key sizes re-reproduced on `fd59bc10…`: 16-member ONTC v2 archive **1,588,552,216 B** sha256 `41e44ef4…` (174,357 chunks, 212 blocks; BAMZ v6 members; create 2828.46 s real / 4330.75 s user / 24.57 s sys, max RSS 2,013,151,232 B) — 1,495,879 B smaller than the Wave 8D archive 1,590,048,095 B `6a539e66…` (created on BAMZ v5 before Wave 8C landed: unique bytes -1,553,248 B = the three bam2 member savings 920,641 + 404,663 + 227,944; blocks_comp -1,495,786 B, metadata -93 B); Wave 7A joint archive on the ONTC v2 writer **105,824,256 B** sha256 `cfb3f536…` (3 members, 83 chunks, 16 blocks, verify OK 3/3; Wave 7A v1 archive 107,161,847 B `aded78c0…`); FST2 plasmid_subset 8M 116,636,621 B `d2f3fee0…`, signal_subset 56,578,012 B `d4712f0b…`, plasmid_556 516,167,464 B, chrom_acc_576 231,325,124 B; BAMZ v6 `bam2 --ref` tumor 91,470,017 B / normal 41,563,780 B / demo 30,126,526 B (decoded raw BAM `a1258890…` / `656f95f8…` / `cdb6ed56…`); FQZ10 76,417,107 B; VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B `8146a4c7…`.

Previous build — Wave 8A2 FST2 C decode kernel, 2026-12-31, base main `75b04c9` = Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28):
`build/ontzip` 11,416,851 B sha256 `49109b2a4155f52f1822a61768068fed51ca3e305f5639ecfbedd683d95b4900`, `build/ontzip-linux` 11,781,856 B sha256 `97b5583b64df34c6279f433919cc5941994415cd4a63c9f883ca2882ce19ae39`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **299/299** (298 + 1 new FST2 C-vs-reference test), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `49109b2a…`), `make linux` ok. Wave 8A2 replaces the FST2 Blood scalar decode hot path with the C kernel `src/ffi/fst2_kernel.c` (`fst2_decode_chunk_c` / `fst2_decode_group4_c`, 4-lane interleaved chunks, packed fc/SYMINFO tables, branchless rANS renorm) wired through the existing `ontzip.signal.scm3.ScmC` extern service; the Blood reference decoder remains reachable as `decode_into_ref` and is cross-checked by the new test. FST2 containers and all existing codec outputs are byte-identical to Wave 8A/8C (plasmid_subset.ontr 8M 116,636,621 B sha256 `d2f3fee0…`, signal_subset.ontr 56,578,012 B `d4712f0b…`, plasmid_556.pod5 516,167,464 B, chrom_acc_576.pod5 231,325,124 B); old readers reject `FST2` cleanly (`CodecError.BadMagic`), `--codec auto` defaults unchanged. FST2 decode (`bench --codec signal-fst2 --block-size 8M`, shared host load 3.1–4.3): `plasmid_subset.ontr` 1T 392.1, 4T 1006.2, 8T **1291.9**, 12T **1320.7** MB/s (Wave 8A Blood port 170.8/360.5/499.9/522.1 = 2.3–2.8×; S13 prototype 194.8/661.9/1066.1/1174.1); `signal_subset.ontr` 1T 243.5, 4T 846.8, 8T **1467.7**, 12T **1459.5** MB/s (Wave 8A 88.7/269.6/462.5/452.3 = 2.7–3.2×); POD5 FST2 8T 249.9 MB/s plasmid_556, 215.8 chrom (Wave 8A 82.0/102.1). Same-window 8T comparisons (load 2.1–3.7): plasmid SCM3 910.6 / SFSH 1998.4; signal SCM3 1808.0 / SFSH 2673.1; POD5 plasmid_556 SCM3 208.6 / SFSH 335.7; chrom SCM3 247.6 / SFSH 364.9. FST2 reaches the 1 GB/s-class target on ONTR at 8T/12T (1.1–1.2× the S13 prototype's 8T/12T plasmid numbers) but remains slower than SFSH 8T on every corpus and 0.48–0.94% larger than SCM3 8M (SCM3 8T also beats FST2 on signal/chrom), so `--codec auto` is unchanged.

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

> **Historical snapshot note (Wave 5G, 2026-12-29; refreshed Wave 7C H2e, 2026-12-31; refreshed
> Wave 8D, 2026-12-31):** this ledger preserves the Wave 1–8D experiments and build notes below.
> Previous build is the Wave
> 7C H2e final verification on main `428fc7e` (Blood v0.0.28 upgrade on base main `ec03fac` =
> Wave 6A FQZ10 + Wave 6B BAMZ v5 + Wave 6C VCF4 + Wave 6E ONTC v2 + Blood v0.0.26 upgrade +
> Wave 7A ONTC joint FASTQ+BAM recipe BFQ1 + Wave 6 H2d final verification + Wave 7C ONTC
> cross-member CRAM recipe `CRR1` + Blood v0.0.28 upgrade; H2e commit rebased onto `b9e9c2f` =
> Wave 8R docs on `6379e87` code): `build/ontzip`
> 11,333,923 B sha256 `8494d77e…`, `build/ontzip-linux` 11,699,040 B sha256 `65082148…` on
> `428fc7e` (byte-identical macOS rebuild on `6379e87`; `make linux` on `6379e87` 11,700,128 B
> sha256 `b2883590…`), `blood check` ok, `blood lint` 0 findings (1 advice), `blood test
> --timeout 120` 276/276, `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current;
> refreshed for `8494d77e…`), `make linux` ok; `blood pkg update` moved the `verify` pin to
> `refs/tags/v0.0.28`; `blood rewrite --to 0.0.28 --from 0.0.26` reports 0 files would change;
> encoder outputs are byte-identical to the v0.0.26 build of the same tree (28/28 A/B
> fixture/codec cases + 11-member ONTC tiny archive 150,231 B `1a6d72ea…` + corpus encodes).
> Full conformance matrix fresh on `8494d77e…` (2026-12-30T20:55:45Z–23:00:28Z, merged
> 2026-12-31T00:04:57Z): 64 experiments / 125 entries / 25 corpora, 0 failures, 0 probe
> failures, 14 skipped, every entry `build_sha256=8494d77e…`, 34/34 key-size checks match; all
> red-team suites fresh on `8494d77e…` (2026-12-30T19:04:57Z–19:18:51Z): 0 serious findings
> (corrupt 15 codecs / 27,437 cases, 50 accepted_invalid bam2; fuzz 20 targets / 1,768 cases;
> stream 21/21; cross_version 47/47; platform 32/32 with the new ONTC kind 7 `ontc_cram_recipe`
> probe; audit 39 probes, 38 ok / 1 info / 0 defects). Key sizes re-reproduced on `8494d77e…`:
> Wave 7C 16-member ONTC archive **1,610,350,362 B** (`0591251f…`) and Wave 7A joint archive
> **107,161,847 B** (`aded78c0…`) byte-identical; ONTC v2 1,724,511,114 B (`678a5f92…`) is the
> historical `718cb91` baseline (BAMZ v4/VCF3/FQZ9) and is not byte-reproducible on current
> writers. Finding D26 (fixed in Wave 8F): crafted ONTC metadata with out-of-bounds length fields traps
> `bounds_check` in `open_archive` (pre-existing, not in the default suite; repro script in
> the H2e report handoff). Previous build (Blood v0.0.26, 2026-12-30, main `13f6794` + Wave
> 7C ONTC cross-member CRAM recipe `CRR1`; measured on Blood v0.0.26): `build/ontzip`
> 11,583,107 B sha256 `3eba740b…`, `build/ontzip-linux` 11,681,008 B sha256 `d3791f60…`,
> `blood test --timeout 120` 276/276, `selftest` 34/34, legacy conformance 49/49 (15 legacy,
> 34 current); full 16-member ONTC archive with the CRAM recipe **1,610,350,362 B**
> (`0591251f…`) vs ONTC v2 1,724,511,114 B (`678a5f92…`) = -114,160,752 B (-6.620%;
> recipe-attributable -110,500,616 B, -6.408%); `corpus verify --threads 12` OK 16/16.
> Previous build (Wave 6 H2d final verification on `f4d7613` = Wave 6A FQZ10 + Wave 6B BAMZ v5
> + Wave 6C VCF4 + Wave 6E ONTC v2 + Blood v0.0.26 upgrade + Wave 7A ONTC joint FASTQ+BAM
> recipe BFQ1; measured on Blood v0.0.26): `build/ontzip` 11,515,395 B sha256 `1378263d…`,
> `build/ontzip-linux` 11,572,696 B sha256 `019cbbab…`, `blood test --timeout 120` 274/274,
> `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current), conformance 125/125
> entries fresh on `1378263d…`, red-team 0 serious fresh on `1378263d…` (superseded by H2e
> above). Historical builds: Blood v0.0.26 upgrade on `88c67fb`
> (`build/ontzip`
> 11,482,227 B sha256 `30f2587b…`, `build/ontzip-linux` 11,528,344 B sha256 `a0bd169e…`,
> `blood test` 272/272); Wave 5 H2c on integrated Wave 5 main `718cb91`: `build/ontzip`
> 10,209,715 B sha256 `dedfa4da…`, `build/ontzip-linux` 10,284,304 B sha256 `d7f5c97c…`,
> `blood test` 268/268, `selftest` 34/34, legacy conformance 48/48, conformance 125/125 entries
> on `dedfa4da…`, red-team 0 serious. Current numbers: signal max SCM3 64M 56,092,001 B / 32M
> 56,143,543 B / 8M 56,307,718 B (SCM1 historical/decode-only); FASTQ best FQZ10 76,417,107 B
> (gm) / 155,009,073 B (zymo) / 270,169,721 B (16S), FQZ10 v2 gm 77,933,887 B (FQZ9
> 77,103,847 B / 155,630,021 B / 287,299,511 B / v2 78,225,912 B historical), FQZ4 v2 64M
> 85,626,905 B (FQZ4 v1 81,940,062 B historical/decode-only); VCF4 20,601,834 B (GIAB) /
> 10,469,194 B (Tier 1) / 20,639,970 B (SUP) (VCF3 21,033,368 B / VCF1 28,733,704 B
> historical); BAMZ v5 92,389,944 B (tumor, 32 MiB blocks; v4 93,540,363 B historical);
> Parquet table FASTQ 84,034,209 B archive / 84,033,981 B core, SAM `--ref` 109,755,205 B /
> 109,754,545 B core, no-ref 117,063,668 B / 117,063,008 B core; F5Z3 92,943,292 B, B5Z3 PAF
> 91,908,126 B, B5Z3 uhr 644,903,446 B; ONTC v2 archive 1,724,511,114 B; ONTC joint
> FASTQ+BAM archive (Wave 7A) 107,161,847 B; ONTC 16-member archive with CRAM recipe (Wave 7C)
> 1,610,350,362 B.
> **Compatibility note (Wave 4A, 2026-12-28):** current compatibility status is in
> [COMPATIBILITY.md](COMPATIBILITY.md): FQZ6, VCF1/VCF2, BEDZ v1, BAMZ v2/v3/v4/v5, SF01 v1, and SFMD
> v2 payloads now decode (decode-only); the table archive magic is `PQTZ` (older text below says
> `PQT1`).
> **Wave 6C VCF4 (2026-12-29):** GIAB VCF4 container **20,601,834 B** (-2.052% vs VCF3
> 21,033,368 B; target <= 20,612,700 B), Tier 1 10,469,194 B, SUP 20,639,970 B, GIAB 64 MiB
> 20,593,624 B; VCF3 archives decode; legacy conformance 49/49 (15 legacy, 34 current);
> `blood test` 271/271, `selftest` 34/34. Details and rejected experiments:
> `experiments/vcf4/RESULTS.md` and the Wave 6C section at the end of this file.
> **Integrated landing (Wave 6B BAMZ v5 + Wave 6C VCF4 on `a88e33e`, 2026-12-29, measured on Blood v0.0.25):** `build/ontzip` **11,547,859 B** sha256 `712ef227…`; `build/ontzip-linux` **11,660,592 B** static x86-64 ELF sha256 `0ef2c2fe…`; `blood check` ok, `blood lint` 0 findings, `blood test` 271/271, `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current; `bamz4` and `vcf3` decode-only); BAMZ v5 tumor 92,389,944 B (-1.230% vs v4) and VCF4 GIAB 20,601,834 B (-2.052% vs VCF3) both verified.
> **Blood v0.0.26 upgrade (2026-12-29, upgrade commit `ca259e0`; main `88c67fb`):** `build/ontzip` **11,482,227 B** sha256 `30f2587bb5883818…`; `build/ontzip-linux` **11,528,344 B** static x86-64 ELF sha256 `a0bd169e42d8c747…`; `blood check` ok, `blood lint` 0 findings, `blood test --timeout 120` 272/272, `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current), `make linux` ok; `blood rewrite --to 0.0.26 --from 0.0.25` reports 0 files would change (1 note, no source edits); encoder outputs byte-identical to the v0.0.25 build of the same tree on 19 A/B fixture encodes. Previous v0.0.25 build of the same tree: `build/ontzip` 11,581,427 B sha256 `7cd19a29…`, `build/ontzip-linux` 11,639,248 B sha256 `d6219ce9…`; Wave 6A isolated v0.0.25 build: 11,564,883 B sha256 `0ffd15be…` / 11,625,616 B sha256 `47a44e3a…`. Historical measurements below were measured on Blood v0.0.23 (Wave 1–3) or v0.0.25 (Wave 4–6E) and retain those labels; timings were not re-run across all corpora for the upgrade. Wave 6 H2d (2026-12-30) re-ran the full conformance matrix and red-team suites fresh on `1378263d…` (see the Wave 6 H2d section at the end of this file).
> **Wave 7A ONTC joint FASTQ+BAM recipe (2026-12-30, main `ca259e0`, Blood v0.0.26):** `build/ontzip` **11,515,395 B** sha256 `1378263d…`; `build/ontzip-linux` **11,572,696 B** static x86-64 ELF sha256 `019cbbab…`; `blood check` ok, `blood lint` 0 findings, `blood test --timeout 120` **274/274**, `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current). Joint compact ONTC archive of `demo_tumor.bam` + `samtools fastq -T '*'` FASTQ + `chr20.fna` **107,161,847 B** (`aded78c0…`, byte-identical to the S3 prototype) = **48.71%** of the strongest per-file pair 219,998,610 B (BAMZ v5 92,390,658 B + xz -9e 127,607,952 B), saving **51.29%**; FASTQ member 44 B BFQ1 recipe (kind 6 / recipe 4, zero exceptions, adds 105 B). All three members round-trip byte-exact; old readers fail cleanly (`unknown outer recipe`, exit 1). Details: `experiments/ontc-joint/RESULTS.md` and the Wave 7A section at the end of this file.
> **Wave 7C ONTC cross-member CRAM recipe (2026-12-30, main `13f6794`, Blood v0.0.26):** `build/ontzip` **11,583,107 B** sha256 `3eba740b…`; `build/ontzip-linux` **11,681,008 B** static x86-64 ELF sha256 `d3791f60…`; `blood check` ok, `blood lint` 0 findings (1 advice), `blood test --timeout 120` **276/276**, `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current). ONTC member kind **7** (`cram-recipe`) / outer recipe **5** (`CRR1` v1) referencing an earlier SAM-identical ONTZ BAM2 member; Wave 7A keeps kind 6 / recipe 4. Full 16-member ONTC archive **1,610,350,362 B** (`0591251f…`) vs ONTC v2 1,724,511,114 B (`678a5f92…`) = **-114,160,752 B (-6.620%)**, recipe-attributable **-110,500,616 B (-6.408%)**; CRAM member 15 recipe 465,311 B (0.422% of the 110,193,369 B CRAM) referencing member 5 `demo_tumor.bam`; `corpus verify --threads 12` OK 16/16. Old readers fail cleanly (`unknown outer recipe`, exit 1); new binary reads old archives. Details: `experiments/ontc-cram-recipe/RESULTS.md` and the Wave 7C section at the end of this file.
> **Blood v0.0.28 upgrade (2026-12-30, base main `ec03fac`):** `build/ontzip` **11,333,923 B** sha256 `8494d77e…`; `build/ontzip-linux` **11,699,040 B** static x86-64 ELF sha256 `65082148…`; `blood check` ok, `blood lint` 0 findings (1 advice), `blood test --timeout 120` **276/276**, `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current), `make linux` ok; `blood pkg update` moved the `verify` pin `5e39bf1d` → `c3b7430d` (`refs/tags/v0.0.28`); `blood rewrite --to 0.0.28 --from 0.0.26` reports 0 files would change (no Blood source edits needed; v0.0.27/v0.0.28 removed/changed APIs and silent changes audited). Encoder outputs are byte-identical to the v0.0.26 build of the same tree (28/28 A/B fixture/codec cases including auto, `bam2 --ref`, `fastq`, `fastq --ref`, `fastq-cons`, `fastq-nn`, `vcf`, `bed`, POD5, FAST5, SLOW5, signal/SCM3, CRAM; 11-member ONTC tiny archive 150,231 B `1a6d72ea…` verify OK 11/11; corpus encodes `signal_subset.ontr` 56,818,260 B `11f92265…`, `chrom_acc_576.pod5` 230,175,242 B `7955860b…`, `demo.bam` `bam2 --ref chr20.fna` 37,069,172 B, `gm24631_271.fastq.gz` fastq 87,700,166 B `8a86587e…`), decoded SHA-256 matching. Previous v0.0.26 build of the same tree (`ec03fac`): `build/ontzip` 11,583,107 B `3eba740b…`, `build/ontzip-linux` 11,681,008 B `d3791f60…` (-249,184 B / +18,032 B). Historical measurements below were measured on Blood v0.0.23 (Wave 1–3), v0.0.25 (Wave 4–6E), or v0.0.26 (Wave 7A/7C) and retain those labels; timings were not re-run across all corpora for the upgrade.

Status: final ledger (2026-12-26 14:30 UTC). Every hypothesis gets an ID, the exact command that
measured it, exact bytes / bits per sample (or per base) / MB/s where available, and a verdict.
Failed and rejected ideas are recorded with the same rigor as winners — a negative result that
prevents a wrong turn is a result. The final leaderboard is in [BENCHMARKS.md](BENCHMARKS.md);
this file is the full experimental record.

Conventions:

- **bits/sample** for signal, **bits/base** or **bits/qual** for FASTQ; **B/sample** = bytes per
  signal sample; **ratio** = raw bytes / compressed bytes.
- **MB/s** = raw input bytes / wall seconds (single thread unless noted).
- Entropy figures marked **bound** are order-0/conditional entropy of a residual stream, not a
  real file size; they bound what an ideal entropy coder could achieve on that residual.
- **H(ctx)** is conditional entropy given a context. A context is only valid if it is **causal**
  (known to the decoder before the symbol). Leaky contexts are called out and rejected.
- Corpus constants: signal `corpora/signal_subset.ontr` = 242 reads, 69,097,518 samples,
  138,195,036 raw bytes (ONTR file 138,208,120 B; 54 B per-read metadata); FASTQ
  `corpora/gm24631_271.fastq.gz` = 3,886 records, 123,012,560 bases, 246,637,171 raw bytes,
  111,565,984 gzip bytes.
- Host: Apple M4 Pro, 12 cores, 24 GB RAM, macOS arm64; Blood v0.0.23 (Wave 1–3), v0.0.25 (Wave 4–6E), v0.0.26 (Wave 7A/7C and the 2026-12-29/30 upgrade; current build uses v0.0.28). Load average 5–18 during
  measurements; timings vary ~10–20% run to run.

## 1. Baselines

### 1.1 Signal baselines

Historical Wave 1/2 rows (SCM1/SEDG/SLVL/SDW1/SFST/SFSH); current max-mode dispatch is SEDG
(< 24 MiB) / SCM3 (>= 24 MiB): SCM3 64M 56,092,001 B = 6.4942 b/s, 32M 56,143,543 B, 8M
56,307,718 B; SCM1 is historical/decode-only (never emitted by the CLI).

| ID | Codec / measurement | Bytes | B/sample | bits/sample | Ratio | Command |
|---|---|---:|---:|---:|---:|---|
| **S7** | **SCM3 64M (2 blocks, current max mode)** | **56,092,001** | **0.8118** | **6.4942** | **2.463x** | `./build/ontzip enc --codec signal --block-size 64M --threads 4 corpora/signal_subset.ontr` |
| S7 | SCM3 32M (4 blocks) | 56,143,543 | 0.8125 | 6.5002 | 2.459x | same, `--block-size 32M` |
| S7 | SCM3 8M (16 blocks) | 56,307,718 | 0.8149 | 6.5192 | 2.453x | same, `--block-size 8M` |
| S0 | Raw int16 | 138,195,036 | 2.0000 | 16.000 | 1.00x | `ls -l corpora/signal_subset.ontr` (raw payload) |
| S0 | POD5 VBZ (`pod5.vbz_compress_signal`, sum) | 59,830,803 | 0.8659 | 6.927 | 2.31x | `~/.local/ontzip-venv/bin/python tools/analyze_signal.py corpora/chrom_acc_576.pod5` |
| S1 | Delta + zigzag order-0 entropy | — | 0.8371 | 6.697 | 2.39x | `./tools/sig_explore corpora/signal_subset.ontr` |
| S3 | Oracle dwell-mean segmentation H0 (k=3.0, m=2) | — | 0.7714 | 6.171 | 2.59x | `./tools/sig_explore2 corpora/signal_subset.ontr` |
| — | Causal floor (Signal D analysis) | — | ~0.82–0.83 | ~6.55–6.62 | ~2.4x | `experiments/sig-fast/tools/predict4`, `model2_15` |
| — | Noise floor at σ = 12.5 (`0.5·log2(2πeσ²)`) | — | ~0.71 | ~5.7 | ~2.8x | analytic |
| — | Free-side-info noise floor (Signal G, held-out) | 44,648,224 | 0.6462 | 5.1693 | 3.10x | `experiments/sig-floor/analysis/oracle`, `structure` |
| — | Free segmentation + 8-bucket sigma side info | 47,113,278 | 0.6818 | 5.4547 | 2.93x | same |
| **S7** | **SCM1 single-block (integrated-signal conformance; historical/decode-only)** | **56,071,340** | **0.8115** | **6.4918** | **2.4649x** | `tools/conformance.sh --experiment integrated-signal` |
| S7 | SCM1 64M container (2 blocks; historical/decode-only) | 56,113,986 | 0.8121 | 6.4968 | 2.463x | `./build/ontzip bench --codec signal --block-size 64M --threads 4 corpora/signal_subset.ontr` |
| S7 | SCM1 32M container (4 blocks; historical/decode-only) | 56,206,151 | 0.8134 | 6.5075 | 2.459x | same, `--block-size 32M` |
| S7 | SEDG 8M container (16 blocks, `--codec signal` default) | 56,273,581 | 0.8144 | 6.5152 | 2.456x | same, `--block-size 8M` |
| S7 | SEDG single-block experiment | 56,221,896 | 0.8137 | 6.5093 | 2.458x | `tools/conformance.sh --experiment sig-edge` |
| S7 | SLVL levels single-block experiment | 56,229,696 | 0.8138 | 6.5102 | 2.46x | `tools/conformance.sh --experiment sig-levels` |
| S7 | SLVL levels 64M container | 56,250,698 | 0.8141 | 6.5120 | 2.457x | `./build/ontzip bench --codec signal-levels --block-size 64M --threads 4 corpora/signal_subset.ontr` |
| S7 | SLVL levels 8M container | 56,655,076 | 0.8199 | 6.5591 | 2.439x | same, `--block-size 8M` |
| S7 | SKAL kalman experiment (legacy decode) | 56,266,923 | 0.8143 | 6.514 | 2.46x | `tools/conformance.sh --experiment sig-kalman` |
| S7 | SDW1 dwell 8M container (`--codec auto` default) | 56,818,260 | 0.8223 | 6.5783 | 2.432x | `./build/ontzip bench --codec auto --block-size 8M --threads 4 corpora/signal_subset.ontr` |
| S7 | SDW1 dwell experiment | 56,732,772 | 0.8211 | 6.568 | 2.436x | `tools/conformance.sh --experiment sig-dwell` |
| S7 | SFST rice 8M container (`--codec signal-rice`) | 58,399,679 | 0.8452 | 6.7614 | 2.367x | `./build/ontzip bench --codec signal-rice --block-size 8M --threads 4 corpora/signal_subset.ontr` |
| S7 | SFSH rANS 8M container (`--codec signal-speed`) | 57,364,988 | 0.8302 | 6.6420 | 2.409x | `./build/ontzip bench --codec signal-speed --block-size 8M --threads 4 corpora/signal_subset.ontr` |
| S7 | SFSH Rice 8M container (`--codec signal-speed-rice`) | 58,911,689 | 0.8526 | 6.8207 | 2.346x | `./build/ontzip bench --codec signal-speed-rice --block-size 8M --threads 4 corpora/signal_subset.ontr` |
| S7 | Signal D rANS experiment (single block) | 56,854,889 | 0.82282 | 6.58257 | 2.431x | `experiments/sig-fast/bench/sigfast corpora/signal_subset.ontr rans` |
| S7 | Signal D Rice experiment (single block) | 58,415,428 | 0.84541 | 6.76324 | 2.366x | same, `rice` |

Full POD5 file: 245,311,232 B for 282,753,070 samples = 0.8676 B/sample; VBZ sum = 244,780,185 B
(0.8657 B/sample, 6.926 bits/sample). VBZ is already near the order-0 entropy of first differences
(6.70 bits/sample).

VBZ details (POD5 report, 2026-12-25): the VBZ variant used by POD5 v0.3 is **SVB16** — a zstd
level-1 frame (magic `28 b5 2f fd`, content size present, no checksum) wrapping a key buffer
(`ceil(n/8)` bytes, 1 bit/value LSB-first; 1 = 2-byte value) plus a data buffer (1 byte if key 0,
2 bytes LE if key 1), with zigzag delta on wrapping i16 and the first delta from 0. It is not the
2-bit/4-value StreamVByte variant described in the original brief. The C reader reproduces
`pod5.vbz_compress_signal` byte-for-byte for all 242 subset reads (0 mismatches).

VBZ speed (POD5 report, C tool, single thread, raw bytes / wall s): encode from ONTR
1,065–1,280 MB/s; decode 390–678 MB/s; `--vbz-roundtrip` from POD5 (includes POD5 VBZ decode)
~335–406 MB/s. Bench harness leaderboard (2026-12-25T21:46:43Z, in-process VBZ baseline):
59,830,803 B MATCH, enc 1,023.2 MB/s, dec 1,119.5 MB/s, 511.3 MiB RSS (Python process).

### 1.2 FASTQ baselines

Historical Wave 1/2 rows (fq-cm/FQZ4 v1/FQZ3 old build); current FQZ10 (`--codec fastq-nn`,
FQZ9 magic/version) 76,417,107 B = 4.9697 b/base (FQZ9 77,103,847 B historical), FQZ4 v2 64M
85,626,905 B, FQZ1 8M 87,700,166 B.

| ID | Codec / measurement | Bytes | Ratio vs raw | Time | Peak RSS | Source |
|---|---|---:|---:|---:|---:|---|
| F1 | **FQZ10 (current best, `--codec fastq-nn`, Wave 6A)** | **76,417,107** | **3.228x** | 1.0 enc / 0.7 dec MB/s (4T) | 1.60 GB | `./build/ontzip enc --codec fastq-nn --threads 4 ...` |
| F1 | FQZ9 (historical, `--codec fastq-nn`) | 77,103,847 | 3.199x | 0.96 enc / 1.07 dec MB/s (4T) | 0.65 / 0.78 GB | `./build/ontzip enc --codec fastq-nn --threads 4 ...` |
| F1 | **FQZ4 v2 64M (current `--codec fastq --block-size 64M`)** | **85,626,905** | **2.880x** | 11.74 / 3.50 MB/s (4T) | 270 / 197 MB | `./build/ontzip enc --codec fastq --block-size 64M --threads 4 ...` |
| F0 | gzip (original `.fastq.gz`) | 111,565,984 | 2.21x | — | — | corpus file |
| F0 | gzip -9 | 111,431,629 | 2.21x | 47.4 s (ref) / 61.96 s wall (harness) | 1.4 MiB | project notes; leaderboard MATCH |
| F0 | zstd -1 | 117,798,039 | 2.09x | 0.42 s (ref) / 0.44 s wall (harness) | 13.0 MiB | BENCHMARKS.md; leaderboard MATCH |
| F0 | zstd -3 | 113,685,781 | 2.17x | 0.91 s (ref) / 0.99 s wall (harness) | 43.1 MiB | BENCHMARKS.md; leaderboard MATCH |
| F0 | zstd -19 | 98,851,859 | 2.49x | 142.4 s | 235.3 MB | BENCHMARKS.md; leaderboard MATCH |
| F0 | zstd --ultra -22 | 96,890,094 | 2.55x | 244 s | 1.01 GB | project notes; leaderboard MATCH |
| F0 | Columnar split + zstd -19 | 94,117,881 | 2.62x | — | — | project notes: seq 28,704,894 + qual 65,304,597 + hdr 108,390 |
| F1 | **fq-cm (experiment binary; historical)** | **81,940,054** | **3.010x** | 4.0 enc / 3.3 dec MB/s | 1.29 GB | `experiments/fq-cm/fq_cm`; conformance rank 1 |
| F1 | **FQZ4 (cm) single-block (integrated-fastq; historical/decode-only)** | **81,940,062** | **3.010x** | 3.5* enc / 3.4* dec | 1.44 GB | `tools/conformance.sh --experiment integrated-fastq` |
| F1 | FQZ4 v1 64M container (4 blocks; historical/decode-only) | 82,311,743 | 2.996x | 3.31 / 2.86 MB/s | — | `./build/ontzip bench --codec fastq --block-size 64M --threads 4 -` (maintainer low-load run) |
| F1 | FQZ4 v1 32M container (8 blocks; historical/decode-only) | 82,764,716 | 2.980x | 2.6 / 2.1 MB/s | — | same, `--block-size 32M` (FASTQ D CLI: enc 96 s / dec 117 s 1T) |
| F1 | FQZ4 v1 16M container (15 blocks; historical/decode-only) | 83,059,897 | 2.969x | 1.4 / 2.4 MB/s (4T 5.1 / 4.0) | 3.03 GiB (bench) | same, `--block-size 16M` (loadavg 46.6) |
| F1 | **FQZ3 single-block (integrated-fastq, fallback)** | **84,083,787** | **2.93x** | 44.5* enc / 52.4* dec | 1.29 GB | `tools/conformance.sh --experiment integrated-fastq` (pre-FQZ4 build) |
| F1 | FQZ3 64M container (4 blocks, old build) | 85,036,759 | 2.900x | 38.9 / 54.9 MB/s | 2385.0 MB (bench) | `./build/ontzip bench --codec fastq --block-size 64M --threads 4 -` |
| F1 | FQZ3 32M container (8 blocks, old build) | 85,690,004 | 2.878x | 37.3 / 60.2 MB/s | 1950.1 MB (bench) | same, `--block-size 32M` |
| F1 | FQZ3 16M container (15 blocks, old build) | 86,521,250 | 2.851x | 34.3 / 62.0 MB/s | 1688.5 MB (bench); 274 MB streaming | same, `--block-size 16M` |
| F0 | SPRING arm64 `-c -l -g` (specialized baseline) | 85,078,528 | 2.90x | 3.3 / 4.2 MB/s | 591 MiB | `tools/bench.sh stream --corpus fastq --category specialized` |
| F1 | fq-compete FQZ2 (integrated decode-only) | 85,225,679 | 2.893x | 114–119 / 214–236 MB/s | 1.26 GB | `tools/conformance.sh --experiment fq-compete` |
| F1 | **FQZ1 8M default (30 blocks)** | **87,700,166** | **2.812x** | 158.1 / 362.0 MB/s bench; 424.1 / 785.4 clean harness | 1230.5 MB (bench); 26.5–58.9 MB streaming | `gzip -dc corpora/gm24631_271.fastq.gz \| ./build/ontzip bench --codec fastq --block-size 8M --threads 4 -` |
| F1 | fq-columnar FQZ1 single-block | 86,179,820 | 2.862x | 156–168 / 373–389 MB/s | 800 MB (in-memory) | `gzip -dc corpora/gm24631_271.fastq.gz \| experiments/fq-columnar/bench/fq-columnar bench -` |
| F1 | fq-dict prototype (not integrated) | 90,563,210 | 2.72x | 47.5* / 55.7* MB/s | 1.02 GB | `tools/conformance.sh --experiment fq-dict` |

Bench harness leaderboard (2026-12-25T21:46:43Z, `tools/leaderboard.md`) verified baseline bytes
exactly (`MATCH`): VBZ 59,830,803; zstd-1 117,798,039; zstd-3 113,685,781; gzip-9 111,431,629;
zstd-19 98,851,859; zstd-22 96,890,094; columnar-zstd-19 94,117,881. Harness single-thread speeds
(raw bytes / wall s): gzip-9 enc 4.0 / dec 286.0 MB/s; zstd-3 enc 250.0 / dec 978.9 MB/s; zstd-1
enc 556.1 / dec 1,168.3 MB/s.

### 1.3 Specialized baselines (measured 2026-12-26)

Domain-specific compressors on the same corpora, all PASS SHA-256 round-trip and independently
re-verified by the verification thread (`docs/benchmarks/specialized_baselines.md`,
`docs/benchmarks/specialized_results.json`). Wall times were measured under heavy shared
load (loadavg 30–288); CPU times and byte counts are the reliable figures.

Signal — raw int16 samples (138,195,036 B, 69,097,518 samples):

| ID | Codec / measurement | Bytes | B/sample | bits/sample | Ratio | Enc MB/s (wall) | Dec MB/s (wall) | Peak RSS | Round-trip |
|---|---|---:|---:|---:|---:|---:|---:|---:|---|
| S0 | **FLAC 1.5.0 `-8`** | **59,259,707** | **0.8576** | **6.8610** | **2.33x** | 31.4 | 185.4 | 2.7 MiB | PASS (sha256) |
| S0 | zstd 1.6.0 `-19 -T1` | 72,118,275 | 1.0437 | 8.3497 | 1.92x | 1.2 | 693.5 | 224.3 MiB | PASS (sha256) |
| S0 | zstd 1.6.0 `--ultra -22 -T1` | 71,042,005 | 1.0281 | 8.2251 | 1.95x | 0.2 | 445.7 | 840.6 MiB | PASS (sha256) |
| S0 | BGZF 1.25 `bgzip -l 9` | 84,730,503 | 1.2262 | 9.8100 | 1.63x | 7.3 | 247.3 | 7.6 MiB | PASS (sha256) |
| S0 | gzip 487.40.2 `-9` | 85,876,641 | 1.2428 | 9.9427 | 1.61x | 6.6 | 234.4 | 1.4 MiB | PASS (sha256) |
| S0 | zstd 1.6.0 `-3 -T1` (context) | 81,450,369 | 1.1788 | 9.4302 | 1.70x | 53.6 | 331.7 | 45.2 MiB | PASS (sha256) |

FASTQ — `corpora/gm24631_271.fastq.gz` (246,637,171 raw B, 123,012,560 bases):

| ID | Codec / measurement | Threads | Bytes | B/base | bits/base | Ratio | Enc MB/s (wall) | Dec MB/s (wall) | Peak RSS | Round-trip |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| F0 | **SPRING arm64 `-c -l -g`** | 1 | **85,078,528** | **0.6916** | **5.5330** | **2.90x** | 3.3 | 4.2 | 591 MiB | PASS (sha256) |
| F0 | CoLoRd 1.2.1 `-q org -p memory` | 4 | 90,024,198 | 0.7318 | 5.8546 | 2.74x | 0.6 | 3.1 | 347.6 MiB | PASS (sha256) |
| F0 | CoLoRd 1.2.1 `-q org -p memory` | 8 | 90,024,196 | 0.7318 | 5.8546 | 2.74x | 1.0 | 5.4 | 347.7 MiB | PASS (sha256) |
| F0 | BGZF 1.25 `bgzip -l 9` | 1 | 101,482,702 | 0.8250 | 6.5998 | 2.43x | 11.8 | 462.4 | 8.4 MiB | PASS (sha256) |

Commands: `tools/bench.sh run --corpus signal_raw --threads 1 --category specialized` (FLAC -8
`--force-raw-format --endian=little --sign=signed --channels=1 --bps=16 --sample-rate=5000`,
zstd -19 / `--ultra -22` / -3, `bgzip -l 9`, `gzip -9`) and `tools/bench.sh stream --corpus
fastq --category specialized` (SPRING `-c -i ... -g -l -t 1`, CoLoRd `compress-ont -q org -p
memory -t {4,8}`, `bgzip -l 9`).

- FLAC `-8` is the strongest specialized signal baseline: 59,259,707 B = 6.8610 bits/sample,
  0.95% smaller than VBZ (59,830,803 B); sample rate is STREAMINFO metadata only. ONTZ SF v3 is
  9.90% below FLAC -8 on plasmid (498,773,529 B) and 6.06% below on ONTR (55,669,815 B); SCM3
  64M 56,092,001 B is 5.35% below FLAC -8 (6.25% below VBZ); SEDG 8M 56,273,581 B is 5.04%
  below; `signal-speed` 57,364,988 B is 3.2% below; `auto` 8M 56,818,260 B is 4.1% below;
  `signal-rice` 58,399,679 B is 1.45% below. Historical SCM1: single-block 56,071,332 B was
  5.38% below FLAC -8, 64M 56,113,986 B was 5.3% below. zstd `--ultra -22` is required for level
  22 (without it zstd clamps to 19 and emits the 72,118,275 B stream); zstd -22 is 19.9% larger
  than FLAC -8; BGZF/gzip are ~43% larger.
- SPRING is the strongest specialized FASTQ baseline: 85,078,528 B = 5.5330 bits/base = 2.90x.
  ONTZ default 8M FQZ1 87,700,166 B is +3.1% vs SPRING (but 424 MB/s 1T / 26.5 MB RSS vs 4.2
  MB/s / 591 MiB); FQZ10 is -10.18% vs SPRING (76,417,107 B; FQZ9 77,103,847 B historical, -9.37%); FQZ4 v2 64M 85,626,905 B is +0.64%
  vs SPRING; FQZ4 v1 (cm) single-block 81,940,062 B is -3.7% vs SPRING (historical/decode-only;
  64M 82,311,743 B was -3.3%); FQZ3 single-block 84,083,787 B is -1.2% vs SPRING. CoLoRd default `-q 4-avg` is lossy
  (not used); independent 1T default `-p balanced` measured 90,024,178 B (18 B smaller; same
  5.8546 bits/base). SPRING RSS differs between harness (591 MiB) and verification
  (337.9/355.2 MiB); bytes, ratio, CPU and round-trip agree. gzip compressed SHA-256 is
  non-deterministic (MTIME); size and decoded SHA-256 match. Aligned reads (BAM/CRAM): measured
  in Wave 2 — CRAM v3.1 level 9 is the strongest aligned baseline (109,816,467 / 48,047,252 /
  53,724,957 B on demo_tumor / demo_normal / demo), and ONTZ BAMZ `--ref` beats it on all three
  (107,038,839 / 47,425,190 / 38,859,980 B; -2.88% / -1.62% / -27.95% vs CRAM v3.1; no-ref
  114,758,168 / 51,427,738 / 39,407,476 B). See §1.5 and §10.

### 1.4 Phase 2/3 targets and floor verdict

User's Phase 2 targets: **signal < 45 MB / < 5.2 bits/sample; FASTQ < 80 MB**. Both are **not
reached** on this corpus; the measured floors are above the targets.

**Signal.** Free-side-info noise floor 5.1693 bits/sample = 44,648,224 B (44.65 MB) held-out
(in-sample q=0.5: 5.1146 = 44,175,771 B); paying for the 8-bucket per-dwell sigma side info
(0.2854 bits/sample) gives **5.4547 bits/sample = 47,113,278 B (47.11 MB)**, already above 45 MB;
paying for dwell structure (lengths 0.4545 + steps 0.9209 bits/sample) gives explicit dwell
decomposition ~6.73–6.83 bits/sample (58.1–59.0 MB). Best causal codec **SF v3 6.09998
bits/sample on plasmid (498,773,529 B) / SF ss_128 6.4454 on ONTR (55,669,815 B)**; SCM1
6.4918 bits/sample (56,071,332 B) was the best non-neural causal codec, ~1.29 bits/sample
(~11.2 MB) above the 5.2 target and within ~0.04 bits/sample of the best causal floor measured
across Signals A/B/D/E/F. The gap is the dwell/step structure cost, not the noise.

**FASTQ.** Measured causal floor: brotli `-q 11 --large_window=30` sequence 26,052,719 B (1.6943
bits/base) + validated context-mixed quality 3.6418 bits/qual (55,998,623 B) + header floor
78,575 B + lengths 8,352 B = **82,138,269 B = 82.14 MB**, 2.14 MB above 80 MB. Static-model floor
~85.0–85.2 MB. Best codec **FQZ10 (`--codec fastq-nn`, FQZ9 magic/version) 76,417,107 B =
4.9697 bits/base = 22.70% below zstd -19 = 21.12% below zstd -22 = 31.42% below gzip -9 =
10.18% below SPRING** (FQZ9 77,103,847 B = 5.0144 bits/base historical), meeting the Phase 2
< 80 MB target; current FQZ4 v2 64M is 85,626,905 B; historical FQZ4 v1
(cm) 81,940,062 B = 5.3289 bits/base = 17.11% below zstd -19 = 3.7% below SPRING (3.3–4.0 MB/s,
RSS 1.29–1.44 GB; experiment binary 81,940,054 B) is decode-only; best fast default 8M FQZ1
87,700,166 B = 5.703 bits/base = 11.3% below zstd -19; FQZ3 single-block 84,083,787 B = 5.468
bits/base = 14.9% below zstd -19 (fallback/decode). FQZ4 v1's adaptive coder beat the held-out
estimate by 198,215 B (sequence 25,872,482 B = 1.6826 b/base; quality 55,972,279 B = 3.6401
b/qual; headers 95,263 B), so the causal floor is ~82.0–82.14 MB; FQZ9 lands 5.03 MB below it.
Reaching 80 MB with the FQZ4 v1 design would require quality ≤ 3.5028 bits/qual (best causal
3.6401; bidirectional bound 3.1415 is not causally achievable by tested schemes) or sequence ≤
1.5593 bits/base (best measured 1.6826). Cross-read overlap is dead at 0.04x coverage (exact
matches ≥ 30 bp cover 8.18% of bases; LZ best −48 KB vs order-8 and +399 KB worse than
order-10).

**Phase 3 speed.** `signal-speed` (SFSH rANS) meets ≥ 500 MB/s 1T decode (602–704 MB/s) and
≥ 2.5 GB/s parallel decode (2.64–2.92 GB/s at 8T at 2 MiB blocks; 3.46 GB/s devnull observed
under lower load; streaming RSS 51.1–61.1 MB at 8T 2 MiB, 1 MiB 56.8–64.1 MB devnull / 50.6–53.1
MB pipe; all measured streaming configurations ≤ 64.1 MB / 61.1 MiB). Hardware CRC32C 14.1 GB/s
from Blood (15.7 GB/s standalone), ~4–5% streaming decode gain; pure-Blood `xxh64_u2` ~24.5 GB/s
vs `std.hash` ~13.6–14.4 GB/s. FASTQ FQZ1 8M default 1T dec 308–375 MB/s (clean harness 424.1),
4T 578–646 MB/s (clean harness 785.4), RSS 26.5–58.9 MB; FQZ3 single-block 48–56 MB/s; FQZ4
3.3–4.0 MB/s.

### 1.5 Wave 2 baselines (measured 2026-12-26 21:22Z+)

Wave 2 corpora (see `docs/SPEC.md` §3 and `docs/benchmarks/wave2_baselines.md`): Zymo gut mock
`zymo_gut_200k.fastq.gz` (711,760,223 raw B, 317,695,885 bases, 200,000 reads), 16S amplicon
`bact_16s_barcode05.fastq` (1,039,248,644 raw B, 512,598,331 bases, 334,571 reads), aligned BAMs
`demo_tumor.bam` (207,601,904 B), `demo_normal.bam` (90,012,452 B), `demo.bam` (69,977,139 B) with
`chr20.fna` / `demo.fasta`, and native `plasmid_556.pod5` (556,222,416 B, 208 reads, 654,130,945
samples, 1,308,261,890 raw int16 B) + Wave 1 `chrom_acc_576.pod5` (966 reads, 282,753,070
samples, 565,506,140 raw int16 B). All rows PASS SHA-256 round-trip except SPRING on zymo.

FASTQ — `zymo_gut_200k.fastq.gz` (711,760,223 raw B, 317,695,885 bases):

| ID | Codec | Threads | Bytes | B/base | bits/base | Ratio | Enc MB/s (wall) | Dec MB/s (wall) | Peak RSS | Round-trip |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| W2-F0 | **CoLoRd 1.2.1 `-q org -p memory`** | 4 | **183,765,606** | **0.5784** | **4.6275** | **3.87x** | 6.8 | 20.3 | 462.4 MiB | PASS (sha256) |
| W2-F0 | SPRING arm64 `-c -l -g` | 1 | 207,489,536 | 0.6531 | 5.2248 | 3.43x | 17.0 | 10.8 | 440.0 MiB | **FAIL (header corruption)** |
| W2-F0 | zstd 1.6.0 `--ultra -22 -T1` | 1 | 209,193,546 | 0.6585 | 5.2680 | 3.40x | 0.78 | 890.9 | 1.39 GiB | PASS (sha256) |
| W2-F0 | gzip 487.40.2 `-9` | 1 | 273,403,797 | 0.8606 | 6.8847 | 2.60x | 15.1 | 736.2 | 1.4 MiB | PASS (sha256) |
| W2-F0 | BGZF 1.25 `bgzip -l 9` | 1 | 282,121,447 | 0.8880 | 7.1042 | 2.52x | 13.5 | 805.1 | 7.9 MiB | PASS (sha256) |

FASTQ — `bact_16s_barcode05.fastq` (1,039,248,644 raw B, 512,598,331 bases):

| ID | Codec | Threads | Bytes | B/base | bits/base | Ratio | Enc MB/s (wall) | Dec MB/s (wall) | Peak RSS | Round-trip |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| W2-F0 | **CoLoRd 1.2.1 `-q org -p memory`** | 4 | **310,677,652** | **0.6061** | **4.8487** | **3.35x** | 20.8 | 39.5 | 1.92 GiB (enc) / 483.2 MiB (dec) | PASS (sha256) |
| W2-F0 | SPRING arm64 `-c -l` | 1 | 348,765,696 | 0.6804 | 5.4431 | 2.98x | 17.2 | 12.9 | 720.3 MiB | PASS (sha256) |
| W2-F0 | zstd 1.6.0 `--ultra -22 -T1` | 1 | 357,919,190 | 0.6982 | 5.5860 | 2.90x | 0.70 | 836.4 | 1.51 GiB | PASS (sha256) |
| W2-F0 | BGZF 1.25 `bgzip -l 9` | 1 | 492,040,937 | 0.9599 | 7.6792 | 2.11x | 12.5 | 680.8 | 7.6 MiB | PASS (sha256) |
| W2-F0 | gzip 487.40.2 `-9` | 1 | 503,139,806 | 0.9816 | 7.8524 | 2.07x | 7.2 | 361.5 | 1.4 MiB | PASS (sha256) |

- **SPRING zymo failure (honest finding):** decode exits 0 but 38,118/200,000 header lines
  differ (`hac@v4.2.0` → `hac2v4.2.0`/`hac4v4.2.0`/`hac0v4.2.0`; all 200,000 zymo headers contain
  an internal `@`), decoded SHA-256 `3f8df98b…` vs raw `4fb5bda6…`, decoded length 711,755,334
  vs 711,760,223 B (−4,889 B); sequence/`+`/quality lines are byte-identical. Root cause is
  SPRING's ID compression (`src/id_compression/src/id_compression.cpp`) with variable token
  counts across UUID hex runs; `-l` is required (default mode rejects reads > MAX_READ_LEN; zymo
  max 4,963 bp). Recorded as FAIL; not a valid lossless baseline. 16S headers have no internal
  `@` and SPRING round-trips there (PASS). CoLoRd is the strongest lossless baseline on both
  corpora (183.8 MB zymo = 4.6275 bits/base; 310.7 MB 16S = 4.8487 bits/base).

Aligned BAM/CRAM v3.1 (samtools 1.25; all PASS SHA-256 SAM round-trip; `-@ 0` single-thread):

| ID | Corpus | Original BAM | BGZF default | BGZF level 9 | CRAM v3.1 | CRAM v3.1 level 9 | Ref |
|---|---|---:|---:|---:|---:|---:|---|
| W2-B0 | `demo_tumor.bam` | 207,601,904 | 207,540,478 | 197,811,852 | 110,211,169 | **109,816,467** | `chr20.fna` |
| W2-B0 | `demo_normal.bam` | 90,012,452 | 90,013,463 | 85,915,615 | 48,205,626 | **48,047,252** | `chr20.fna` |
| W2-B0 | `demo.bam` | 69,977,139 | 69,978,547 | 66,487,515 | 53,936,768 | **53,724,957** | `demo.fasta` |

- CRAM v3.1 level 9 is the strongest aligned-read baseline: 47.1% smaller than the distributed
  BAM on `demo_tumor.bam` (109,816,467 B; 3.913 bits/base), 46.6% on `demo_normal.bam`
  (48,047,252 B; 3.959 bits/base), 23.2% on `demo.bam` (53,724,957 B; 6.017 bits/base; 1,910
  secondary + 941 supplementary records, chr6/chrM reads). CRAM encoder RSS 262–406 MiB; BGZF
  RSS 8.5–10.6 MiB. `samtools view -l` is a library filter, not compression level.

POD5 signal (raw int16 samples; all PASS SHA-256 round-trip):

| ID | Corpus | VBZ sum | FLAC 1.5.0 `-8` | zstd 1.6.0 `--ultra -22 -T1` |
|---|---|---:|---:|---:|
| W2-P0 | `plasmid_556.pod5` (208 reads, 654,130,945 samples, 1,308,261,890 raw B) | 553,997,927 (0.8469 B/s, 6.7754 b/s) | **553,602,435** (0.8463 B/s, 6.7705 b/s) | 608,477,607 (0.9302 B/s, 7.4417 b/s) |
| W2-P0 | `chrom_acc_576.pod5` (966 reads, 282,753,070 samples, 565,506,140 raw B) | 244,780,185 (0.8657 B/s, 6.9256 b/s) | **242,558,776** (0.8578 B/s, 6.8628 b/s) | 288,690,528 (1.0211 B/s, 8.1680 b/s) |

- `chrom_acc_576.pod5` VBZ sum 244,780,185 B matches the Wave 1 number exactly. FLAC -8 is
  0.91% smaller than VBZ on `chrom_acc_576` and 0.07% smaller on `plasmid_556`. zstd -22 raw
  int16 is 19.0% larger than FLAC -8 on `chrom_acc_576` (matches Wave 1 signal_raw ordering).
  VBZ RSS is the Python process peak (2.81 GiB plasmid, 1.00 GiB chrom); FLAC RSS 2.6 MiB.
- Harness: `tools/bench.sh baselines --only wave2 --timeout 7200` (or `--only fastq_zymo`,
  `fastq_16s`, `bam`, `pod5`); `tools/bench.sh verify` checks all Wave 2 reference bytes.

#### Add-on: Parquet+zstd and VCF baselines (2026-12-27 00:20 UTC; corrected 01:45 UTC)

Parquet (pyarrow 22.0.0) is a generic columnar container (dictionary/RLE/delta + zstd), not a
domain codec; VCF is a lossy variant summary (differences from a reference only). Scripts:
`experiments/vcf-parquet/scripts/parquet_vcf.py`, `parquet_l3.py`; R4 independent comparison:
`docs/reports/track-r4-vcf-parquet.md`. **Correction: pyarrow's default zstd level is 1,
not 3** (verified: default == explicit L1 on both tables).

Parquet+zstd on `gm24631_271.fastq.gz` (3,886 records, 123,012,560 bases, 246,637,171 raw B;
columns `name`, `seq`, `qual`; round-trip reconstructed exact FASTQ bytes, SHA-256 match):

| Encoding | Bytes | bits/base | Ratio | Write s |
|---|---:|---:|---:|---:|
| Parquet zstd default (L1) | 114,635,137 | 7.4552 | 2.15x | 0.41–0.76 |
| Parquet zstd explicit L3 | 108,567,322 | 7.0606 | 2.27x | 1.10 |
| Parquet zstd L19 | 94,730,482 | 6.1607 | 2.60x | 176–181 |
| Parquet zstd L19, no dict on seq/qual | 94,844,119 | 6.1681 | 2.60x | 177–182 |
| Parquet zstd default (L1), no dict on seq/qual | 114,638,640 | 7.4554 | 2.15x | 2.1–2.6 |

- ONTZ FQZ9 77,103,847 B is 18.6% smaller than Parquet zstd L19 and 32.7% smaller than Parquet
  default L1; FQZ4 v2 64M 85,626,905 B is 9.6% / 25.3% smaller; FQZ1 8M 87,700,166 B is 7.4% /
  23.5% smaller; FQZ3 84,083,787 B is 11.2% smaller than Parquet L19; historical FQZ4 v1
  81,940,062 B was 13.5% smaller. Parquet L19 is 2.2% smaller than raw zstd -22 (96,890,094 B) and 0.65%
  larger than the Wave 1 custom columnar experiment (94,117,881 B); Parquet default L1 is 2.9%
  larger than gzip -9 (111,431,629 B). Peak RSS 851.7 MiB. R4 on the 100 MB subset (1,506 reads,
  49,856,930 bases): Parquet L3 tuned 43,949,754 B (7.052 b/base), L9 41,278,289 B, L19
  38,777,876 B (6.222 b/base, 42.05 s), L19 4 MB pages 38,564,645 B; ONTZ FQZ4 64M 34,759,096 B
  (5.577 b/base, 3.94 s) is 10.4% smaller and 10.7x faster to write; FQZ1 35,518,405 B (5.699
  b/base, 0.33 s) is 8.4% smaller and 127x faster.

Parquet+zstd on `demo_tumor.bam` (14,990 records, 224,493,646 bases, SAM 502,302,551 B, BAM
207,601,904 B; columns `qname, flag, rname, pos, mapq, cigar, rnext, pnext, tlen, seq, qual, aux`;
round-trip reconstructed exact SAM bytes, SHA-256 `6dfe71de…` match):

| Encoding | Bytes | bits/base | Ratio vs BAM | Write s |
|---|---:|---:|---:|---:|
| Parquet zstd default (L1) | 176,376,081 | 6.2853 | 1.177x | 0.77–2.29 |
| Parquet zstd explicit L3 | 156,880,220 | 5.5905 | 1.324x | 1.63 |
| Parquet zstd L19 | 130,075,867 | 4.6354 | 1.596x | 311.98 |
| Parquet zstd default (L1), no dict on long cols | 176,340,029 | 6.2840 | 1.177x | 2.98 |

- Parquet L19 is 37.3% smaller than the original BAM and 34.2% smaller than BGZF L9
  (197,811,852 B), but 18.4% larger than CRAM v3.1 L9 (109,816,467 B), 21.5% larger than ONTZ
  BAMZ `--ref` (107,038,839 B), and 13.3% larger than ONTZ BAMZ no-ref (114,758,168 B). Parquet
  default L1 is 15.0% smaller than the original BAM and 60.6% larger than CRAM v3.1 L9. Peak RSS
  982.6 MiB. R4 tuned writer: L3 156,851,031 B (5.5895 b/base, 2.42 s), L9 157,763,144 B
  (non-monotonic: larger than L3), snappy 318,240,290 B, split meta 13,069,065 B + seq+qual
  117,007,619 B = 130,076,684 B; L19 130,076,336 B (469 B from our writer). Per-column L19:
  seq 7,440,569 B (0.265 b/base, overlapping-read artifact), qual 109,554,455 B (3.904 b/base,
  84% of file), aux 10,354,930 B, cigar 2,384,067 B.

VCF from `demo_tumor.bam` + `chr20.fna` (majority-allele caller on `samtools mpileup -B -Q 13
-q 0`; 3,055,824 pileup positions, 3,491 SNPs, 0 indels; VCF 4.2 with `GT:DP:AD`):

| Metric | Value |
|---|---:|
| Raw VCF bytes | 221,489 |
| gzip -9 bytes | 28,879 (66.18 bits/variant) |
| BGZF (`bgzip -l 9`) bytes | 26,344 (60.37 bits/variant) |
| vs original BAM (207,601,904 B) | 0.0127% (7,881x smaller) |
| vs CRAM v3.1 L9 (109,816,467 B) | 0.0240% (4,169x smaller) |

- VCF is lossy (only differences from the reference; no read sequences, qualities, or raw
  signal), so it is compared only at its own level (bits/variant), not against lossless
  raw-read/signal formats. `bcftools` is not installed and samtools 1.25 `mpileup` no longer
  emits VCF; BAQ was disabled for speed (9.7 s, 53.2 MiB RSS vs >10 min with BAQ). R4's strict
  caller (`mpileup -q 20 -Q 13 -d 10000`, min DP 8/alt 3/AF 0.25) got 79 SNVs: 6,545 raw B,
  bgzip -l 9 1,651 B, gzip -9 1,775 B, zstd -19 1,511 B, Parquet L19 5,365 B, columnar v2
  3,427 B.
- R4 real ONT VCF comparison (lossy vs raw reads; compare only at VCF level): Sniffles2 SV VCF
  (18,751 records, 385,321,231 raw B): BGZF 29,193,537 B, bgzip -l 9 27,029,156 B, gzip -9
  23,740,691 B, zstd -19 16,852,949 B, Parquet L3 21,322,368 B, Parquet L19 18,428,434 B,
  columnar v2 prototype 14,152,349 B (6,038 bits/record, -51.5% vs BGZF). Happy small-variant VCF
  (6,064,664 records, 1,198,241,194 raw B): BGZF 105,660,000 B, gzip -9 95,314,213 B, zstd -19
  68,618,554 B, Parquet L3 102,066,969 B, L9 82,777,424 B, snappy 183,056,187 B, columnar v2
  prototype 42,178,484 B (55.6 bits/record, -60.1% vs BGZF).

## 2. Corpus characterization (measured)

### 2.1 Signal statistics

Commands:

```sh
~/.local/ontzip-venv/bin/python experiments/sig-dwell/analysis/load.py
~/.local/ontzip-venv/bin/python experiments/sig-cm/proto/stats.py
```

| Statistic | Value |
|---|---:|
| Reads / samples / raw bytes | 242 / 69,097,518 / 138,195,036 |
| Read length min / p10 / median / p90 / max / mean | 2,499 / 30,321 / 228,596.5 / 590,839 / 1,732,992 / 285,526.9 |
| Per-read median sample min / med / max | 628 / 816 / 901 |
| Sample min / max / mean / std | 254 / 1,357 / 794.165 / 125.785 |
| Robust noise σ min / p10 / med / p90 / max / mean | 9.44 / 11.53 / 11.53 / 13.63 / 17.82 / 12.13 |
| Delta H0 (global) | 6.6966 bits/sample |
| Per-read delta H0 | 6.6853 bits/sample |
| Second-difference H0 (global) | 7.4085 bits/sample |
| Per-read sigma (Signal G) min / p25 / p50 / p75 / p90 / max / mean | 9.44 / 11.53 / 11.53 / 12.58 / 13.63 / 17.82 / 12.13 |
| ADC mod-4 counts (Signal G) | [21.37%, 24.53%, 22.02%, 32.08%] (residue 3 favored) |
| ADC mod-8 residue 7 | 17.9% |
| ADC mod-16 H | 3.9709 bits (residues 7/15 = 14.5%/14.3%) |
| Step rate / mean abs(step) / H(step) | 0.10729/sample / 87.53 / 8.5830 bits/step = 0.9209 bits/sample |
| Dwell length H(len) / mean | 4.2362 bits/dwell = 0.4545 bits/sample / 9.320 (median 6, p90 21, p99 54) |
| Level Markov gain H(level)−H(level\|prev) | 0.5587 bits/dwell = 0.0599 bits/sample (bin 1) |
| Hazard non-geometric gain | ~0.345 bits/dwell = 0.0370 bits/sample |
| Step sign H(sign\|prev2) gain | 0.0239 bits/step = 0.0026 bits/sample |
| Standardized residual kurtosis (L≥8 / L≥16) | 3.2993 / 3.5977 |
| Overall residual kurtosis (mixture) | 8.3025 |
| Quiet-window autocorr lag1..4 (32, range≤15) | 0.0983, 0.0728, 0.0367, 0.0016 |
| Causal residual autocorr lag1 / lag2 | 0.1349 / −0.0013 |

### 2.2 FASTQ statistics

Commands: `~/.local/ontzip-venv/bin/python experiments/fq-dict/inspect_fastq.py` and the
`entropy_*.py` scripts in `experiments/fq-dict/`.

| Statistic | Value |
|---|---:|
| Records / bases / raw bytes / gzip bytes | 3,886 / 123,012,560 / 246,637,171 / 111,565,984 |
| Read length min / mean / max | 146 / 31,655.3 / 150,005 |
| Bases A / T / C / G | 29.59% / 29.59% / 20.43% / 20.39% |
| Base H0 / order-1..6 plug-in | 1.9755 / 1.932 / 1.922 / 1.917 / 1.908 / 1.894 / 1.868 bits/base |
| Base order-8 / order-10 held-out | 1.8170 / 1.7634 bits/base |
| Quality alphabet / mean / H0 | ASCII 34..123 (89 values) / 64.1 / 5.161 bits/qual |
| Quality H(q\|prev) / H(q\|prev,hp) / H(q\|prev,hp,pos) / H(q\|prev1,prev2) | 3.76 / 3.738 / 3.737 / 3.705 bits/qual |
| Quality held-out order-2 / best single ctx / CM | 3.7134 / 3.6801 / 3.6418 bits/qual |
| Bidirectional H(q\|prev1,next1) held-out | 3.1415 bits/qual (not causally achievable) |
| Homopolymer runs: mean / >1 / bases in >1 | 1.426 / 28.2% / 49.6% |
| Header template | `@<uuid> runid=<40hex> sampleid=no_sample read=<int> ch=<int> start_time=<ISO8601>` |
| Header floor (H_MM) / range | 74,937 B / 78,575 B |
| Lengths H_MM / log2 range / varint | 5,974 B / 8,352 B / 10,422 B |

## 3. Signal experiments

### 3.1 Predictor sweeps (Signal A/B/C/D/E/F/G)

Commands: `experiments/sig-fast/tools/predict*.c`, `experiments/sig-kalman/phase2.c`,
`experiments/sig-levels/proto/*.c`, `experiments/sig-edge/tools/{analyze,pred,opt,opt2}.c`,
`experiments/sig-floor/analysis/*.c`.

| Predictor / model | Residual H0 or H(ctx) | Verdict |
|---|---:|---|
| Delta + zigzag | H0 6.6966, H(ctx) 6.5998, rANS 6.6074 (57,086,065 B est) | baseline |
| Holt | 6.66–6.74 | worse than Kalman |
| 2-state Kalman local-linear-trend (ql=4, qs=0.05, R=64, k=3.5) | H0 6.640 | good causal baseline |
| Causal segment LS with step reset | 6.70–6.84 | worse |
| Plateau mean / plateau LS line / median | 6.5217 / 6.7032+ / 6.5482 | worse than Kalman |
| Kalman + AR(1) residual whitening (a=16/256) | 6.5029 (H(ctx)) | small gain, adopted in SEDG |
| 1-state sigma-scaled soft-reset Kalman (SCM1 params) | 6.4918 (historical SCM1) | best non-neural causal; SF v3 6.09998 plasmid / 6.4454 ONTR |
| 1-state soft-reset Kalman (SLVL params) | 6.5102 | second best |
| Fixed EWMA T=40 + 4 prev_abs contexts (SFSH) | 6.6369 | fast decode |
| Fixed-point Kalman hard reset + 32 ctx (SDW1) | 6.568 | fast dwell |
| LPC p=1 / 2 / 3 / 4 / 6 / 8 per-read residual H0 | 6.7218 / 6.7556 / 6.7553 / 6.7554 / 6.7553 / 6.7552 | rejected |
| AR2/AR4 LS raw T=40 | H0 6.7235/6.7229, H(ctx) 6.6192/6.6179, rANS 6.6259/6.6246 | rejected |
| Fixed (2,−1) / (1.5,−0.5) | H0 7.4085 / 7.0260 | rejected |
| Second difference / third difference / avg2 / avg3 | 7.4085 / 8.2935 / 7.0189 / 7.2213 | rejected |

### 3.2 Entropy floor analyses

**Signal D (`experiments/sig-fast/tools/floor.c`, `predict4`, `model2_15`).** Oracle segmentation
(k=2.0, m=2, no merge): 8,216,803 dwells (0.11892/sample, mean 8.409), H0 linear 5.9135,
sigma-cond 5.8107, Gaussian 5.4679, side info 5.5650, oracle linear + side 5.6447; with merge
(5,925,456 dwells, 0.08575/sample, mean 11.661): H0 linear 5.9742, sigma-cond 5.7233, Gaussian
5.8021, side info 1.7580, oracle linear + side 7.7323. Causal floor ~6.55–6.62 bits/sample
(0.82–0.83 B/sample); noise floor ~5.47–5.81; steps ~0.9; estimation/context ~0.2. 0.75 B/sample
(6.0 bits) is below the causal floor.

**Signal E (`experiments/sig-levels/proto/`).** Flat-window (range ≤ 45) sigma 7.67, kurtosis
3.17, H_noise 4.984 bits/sample; local 64-window highpass sigma median 12.41, avg Gaussian
entropy 5.684; all-samples highpass sigma 20.71, H_noise 6.116. Step detector T=45: rate 8.31%,
Hmask 0.413, Hdelta 8.195 → 1.093 bits/sample; T=60 → 0.880; T=80 → 0.687. Total floor
~6.5 bits/sample (optimistic 4.98 + 1.09 = 6.07 > 5.2).

**Signal F (`experiments/sig-edge/tools/analyze.c`).** Flat windows (L=8, range ≤ 45):
3,789,769 windows, 30,318,152 samples (43.88% of N), sigma 9.606, H_noise 5.3092 bits/sample
(Gaussian 5.3110). Local 64-window highpass: mean log2 sigma 4.2002 → avg Gaussian H 6.2473;
all-sample highpass sigma 20.707 → H 6.4192. Step detector (2-sample confirm, running mean W=16):
T=45 rate 0.0826, Hmask 0.4112, Hdelta 8.1962 → 1.0880 bits/sample; T=60 → 0.8733; T=80 →
0.6778. Total floor ~6.0–6.5 bits/sample; 5.2 is ~1.3 bits/sample below.

**Signal G (`experiments/sig-floor/analysis/`).** Oracle segmentation k=2.0, m=2, 2-pass
refinement: 7,413,594 dwells (0.10729/sample, mean 9.320, median 6, p90 21, p99 54). H0 linear
residual in-sample 5.5190 / held-out 5.5355; H(residual | per-dwell sigma bucket 8) in-sample
5.1565 / held-out 5.1693; H(residual | sigma_lin q=0.5, 82 buckets) in-sample 5.1146; Gaussian at
global sigma 11.9977 5.6318; per-dwell sigma_lin avg 5.3141; sigma_quad avg 5.2407. Bounds:
free segmentation + free sigma held-out 5.1693 (44,648,224 B); free + sigma bucket 8 side info
held-out **5.4547 (47,113,278 B)**; free + sigma + len + delta level held-out 6.8301
(58,992,870 B); minus Markov/hazard/sign gains 6.7306 (58,133,469 B); H0 linear + len + delta
level 6.9109 (59,690,755 B). Structures tested and rejected: ADC mod-4/8/16 comb (KL 0.037;
oracle residual gain 0.0198–0.0290; causal gain 0.0045–0.0133; table overhead +634,480 B over
16 blocks vs 38,867 B ideal gain), non-Gaussian shape (H(R|sigma) 5.1565 vs Gaussian 5.3141 —
already captured by empirical rANS), per-read sigma variation (mixture penalty 0.0128), level-
dependent noise (corr 0.0124), residual autocorrelation (AR(16) saves 0.0180 oracle; causal
AR(1) makes H(ctx156) worse: 6.5055 at ar=8, 6.5071 at ar=16, 6.5290 at ar=64 vs 6.5045 at ar=0),
drift/quadratic-cubic detrending (oracle gain 0.127; causal curvature no gain), step process
(step mod 8 uniform, sign gain 0.0026), level dictionary (987 distinct levels, smooth histogram,
no dictionary), bit-plane correlation (low bits nearly independent), periodic interference (no
narrow peaks; 50/60 Hz ratios 1.00), cross-read/channel (no overlapping reads on same channel),
quantization (68 missing codes all ≥ 1260; no clipping). Full POD5 50-read check: sigma min 8.47,
p50 12.11, max 17.55; mod-4 residue 3 favored — subset is representative.

### 3.3 Track results

#### S4 — Signal A: Kalman + context rANS

- Experiment conformance `sig-kalman`: **56,266,923 B** = 2.46x = 6.514 bits/sample, enc 94.5 /
  dec 108.0 MB/s, RSS 411.6 MB, 9/9 PASS. Bench 56,266,915 B.
- Integrated `src/signal/kalman.blood` (`SKAL`): earlier CLI 56,376,557 B = 6.527 bits/sample,
  1T enc 81.5 / dec 95.4, 4T 300.2/342.4, streaming RSS enc 51.4 MB (4T) / 35.2 (1T), dec 58.3
  (4T) / 27.9 (1T). Now legacy decode-only (superseded by SEDG/SCM3).
- What worked: per-read std normalization of the level context (0.035 bits/sample), last-step
  sign context, 144-symbol alphabet, compact sparse frequency tables (18-byte bitmap + u8 freq
  with 255 escape; 49% nonzero; 44,928 B → ~13.9 KB corpus-wide / ~7 KB per 8 MiB block, saving
  31,050 B single-block and ~109 KB in the 16-block container).
- Rejected: causal activity EWMA context (6.5554 vs 6.5536, table overhead); non-causal activity
  leaked the current sample (spurious 0.207 bits gain, rejected); predictor gain/T/ramp/sigscale
  grid (current optimal, Hctx 6.5443–6.5447); 1-state predictor (6.5533, same); finer
  mag/age/level buckets (table overhead exceeds gain); per-read tables (overhead 0.38
  bits/sample); explicit edge masks, multi-tap LPC, bit-plane splitting, per-read tables.

#### S5 — Signal B: dwell segmentation

- Experiment conformance `sig-dwell`: **56,732,772 B** = 2.436x = 6.568 bits/sample, enc 204.3 /
  dec 600.5 MB/s, RSS 415.8 MB, 9/9 PASS. Integrated `src/signal/dwell.blood` (`SDW1`): 56,732,772
  B, enc 194.2 / dec 581.1 MB/s, RSS 413.5 MB, 9/9 PASS; CLI `auto`/`signal-fast` 8M 56,818,260 B
  = 6.5783 bits/sample, bench 1T 154.6/363.6, 4T 382.0/1002.7, RSS 666.4 MB; conformance auto-4t
  322.0/884.6, RSS 59.6 MB.
- Design: causal fixed-point Kalman local-level predictor (hard step reset, steady-state
  K=28248/65536, threshold e²>1377, sigma EWMA shift 4) + 32 contexts (sigma bucket 4 × prev
  |residual| bucket 4 × sign 2) + 3-level tail alphabet (main 256 + tail1 256 + tail2 256 + raw
  17-bit escape) + 12-bit rANS with u8-compressed per-block tables, 8 interleaved lanes per read.
- Rejected: explicit dwell segmentation side info (7.09–7.91 bits/sample); explicit edge mask +
  jump-delta stream (6.619 vs 6.550); multi-tap LPC (no gain, ≤0.0015 bits/sample); bit-plane
  split (6.623 vs 6.550); per-read Rice (6.826) and per-read rANS tables (6.624); read-MAD
  context (no gain); u32 packed LUT (slower: 378 vs 401 MB/s due to 512 KB L2 footprint); 2/3-lane
  variants (slower than 4/8 lanes); 16-lane (slower than 8).
- Speed lesson: removing the age table (constant steady-state Kalman gain) cut ~10
  instructions/sample and lifted decode from 401 to 600 MB/s at +0.042% bytes.

#### S6 — Signal C: context mixing / bitplane / LPC → SCM1 (historical/decode-only; SCM3 is current max mode)

- **SCM1** single-block **56,071,332 B** = 0.8115 B/sample = **6.4918 bits/sample** = 2.4649x =
  **6.28% below VBZ**; experiment enc 64.5–65.3 / dec 56.0–65.7 MB/s, RSS 533.0 MB; conformance
  `integrated-signal` 56,071,340 B, enc 62.7* / dec 61.3*, RSS 418.2 MB, 9/9 PASS, rank 1.
  Historical CLI 32M 56,206,151 B = 6.5075 bits/sample; 64M 56,113,986 B = 6.4968 bits/sample,
  2.463x. Current max mode dispatches SEDG (< 24 MiB) / SCM3 (>= 24 MiB): SCM3 64M 56,092,001 B
  = 6.4942 b/s, 32M 56,143,543 B, 8M 56,307,718 B; SCM1 remains decodable but is never emitted
  by the CLI.
- Design: 1-state sigma-scaled soft-reset Kalman (`TM=352`, `RM=256`, `BETA=2`, `RST=32`,
  `PREVRST=1`, `K0M=232`, `K1M=0`), 1080 contexts (`agb9 × lvb6 × pab5 × prevsign2 × sig2`),
  144-symbol alphabet, 13-bit static range coder (`ST_TOT=8192`), adaptive binary table coding
  (~57 KB vs 94 KB raw), adaptive extra-bit coding.
- Dispatch: `SCM_MIN_BLOCK = 25,165,824` (24 MiB); SEDG below, SCM3 at/above (SCM1 was the
  historical >= 24 MiB choice). At 8 MiB SCM1 would be 56,628,619 B vs SEDG 56,273,581 B (+355
  KB); at 32 MiB SCM1 56,206,151 B beat SEDG ~56,248,896 B; at 64 MiB SCM1 56,113,986 B beat
  SEDG 56,217,043 B; SCM3 64M is 56,092,001 B.
- Rejected: bitplane codec (tree6+low4, k=6/7) 56,629,139 B = 6.556 b/s; context mixing (6
  models, lrshift 12–14) 56,631,361 B = 6.556 b/s, enc 30.7 / dec 23.2 MB/s; adaptive model
  56,816,705 B = 6.578 b/s; LPC1–4 57,331,004 / 57,525,284 / 57,514,090 / 57,512,863 B
  (6.637–6.660 b/s); delta proto 6.6074 est (57,086,065 B); larger contexts (2160–4320) exactH
  6.4775–6.4853 but table 100–276 KB → 56.15–56.31 MB; pb=12 qloss 0.0034 table 78,634 B, pb=14
  qloss 0.0005 table 121,682 B, ST_TOT=16384 → 56,137,540 B; alphabet variants 140/148/152/160
  → 56,204,270–56,220,239 B est; per-read sq scaling gain 0.0047 b/s < overhead; per-read
  predictor config selection gain 0.0030 b/s; detrending mode 1 6.5072, mode 2 6.4982 vs base
  6.4982; lvb running-mean/sq normalization 6.5048–6.5120 vs 6.4977; vol-adaptive T/ramp/gain
  6.5016–6.5182; slope K1M 6.5017–6.5021; predictor sweeps best TM=352/RM=256/BETA=2/RST=32/
  K0M=232/PREVRST=1; explicit dwell/edge split 6.73–6.83 / 6.5138–6.5170; BOCPD/AR(1)/curvature/
  comb rejected.

#### S7 — Signal D: fast Golomb-Rice + rANS + floor

- Experiment rANS **56,854,889 B** = 0.82282 B/sample = 6.58257 bits/sample = 4.97% below VBZ,
  enc 140.7 / dec 161.1 MB/s, RSS 538.6 MB, roundtrip true; Rice **58,415,428 B** = 6.76324
  bits/sample = 2.37% below VBZ, enc 155.2 / dec 279.3 MB/s, RSS 461.7 MB.
- Integrated `src/signal/rice.blood` (`SFST`): CLI `signal-rice` 8M 58,399,679 B = 6.7614
  bits/sample = 2.39% below VBZ, bench 1T 114.6/179.1, 4T 499.8/826.4, RSS 689.9 MB. Legacy
  `SFS1` rANS container (57,007,237 B = 6.6002 bits/sample, 1T 110.7/139.2, 4T 414.6/493.0) was
  the Wave 1 locked signal result, superseded by SEDG/SCM3.
- Floor: causal ~6.55–6.62 bits/sample; 0.75 B/sample (6.0 bits) below causal floor; 1 GB/s
  decode not reached by this design (serial predictor ~25–30 cycles/sample).
- Rejected: explicit dwell side info (2.24 bits/sample side info; oracle linear + side 8.05
  bits/sample; merge 7.73); Rice mean-k vs oracle-k (6.8790 vs 6.7627 at 32 ctx); PROB_BITS=12
  (6.6419/6.6485 half=255; 6.7297/6.7465 half=511) and 14 (6.5836/6.5930 half=511) vs 15
  (6.5683/6.5769 half=511); Gaussian model cross-entropy 7.09–7.14 (mixture 6.6553–6.6877);
  4-way rANS SIMD state update 5.3 GB/s vs scalar 10.8 GB/s; frozen-predictor 16-sample runs
  k=5 6.7520, k=6 6.8259, k=7 7.3080, k=8 8.1608 (rejected).
- SIMD kernels (std.simd): baseunpack 11.8x, DNA histogram 8.8x, basepack 5.5x, zigzag 2.2x;
  rANS decode SIMD 0.58x (rejected); CRC32C PMULL 95.6 GB/s vs 6.53 slicing-by-16.

#### S8 — Signal E: level dictionary + dwell-time modeling

- Experiment `sig-levels`: **56,229,696 B** = 2.46x = 6.5102 bits/sample = 6.02% below VBZ, enc
  84.2 / dec 72.6 MB/s, RSS 499.4 MB, 9/9 PASS. Integrated `src/signal/levels.blood` (`SLVL`):
  CLI 8M 56,655,076 B = 6.5591 bits/sample; 64M **56,250,698 B** = 6.5120 bits/sample, 2.457x;
  bench 1T 63.7/69.3, 4T 141.3/137.5, RSS 770.2 MB.
- Design: 1-state soft-reset Kalman (`T = ((sq*99+80)/160 * 288 + 128) >> 8`, `ramp`, `kmult`,
  `k0`), 540 contexts (`age9 × lv6 × pab5 × stepsign2`), 144-symbol alphabet, 4-lane 12-bit rANS
  (TOT=4096, RANS_L=8388608), exact compact tables (presence bitmap + 18-byte symbol bitmap + u8
  freq with 255 escape + u16 exact frequencies; 42,006 B single-block).
- Rejected: two-pass explicit dwell side info (H(L)=4.05, H(dLevel)=8.52, H(slope)=8.12 → side
  info 2.39 bits/sample + residual 5.26 = 7.66 bits/sample; oracle plateau 7.66–7.92; transmitted
  1-bit edge mask + jump delta + plateau residual best 6.6191; codec-threshold edge split
  6.5881–6.6211); level dictionary/dwell-time MI (MI(L_i;L_{i+1})=0.012, MI(L_i;|jump|)=0.010,
  MI(|jump_i|;|jump_{i+1}|)=0.000, MI(level;sigma)=0.052, MI(L_i;level)=0.023; per-dwell sigma
  autocorr ~0.12–0.14; online inverse-gamma R only ~0.009 bits); GSF (Gaussian-sum filter K=24 +
  Student-t df=7 + online R) NLL 6.60–6.63 bits/sample; multi-tap LPC float AR(1..4)
  6.5498–6.5634, integer AR(1) 6.5483 (−0.0015 bits); bit-plane split Hlo 6.4292 + Hhi 0.1376 =
  6.6227 (+0.073 worse); per-read Rice 6.8256, per-read rANS 6.6163+0.0073 table = 6.6236,
  read-MAD context 6.5488 vs 6.5469; context variants 540 (56,229,696 B) vs 156 (56,273,899 B),
  300 (56,351,801 B), 270 (56,380,209 B), 1080 (56,354,489 B); alphabet 168 symbols 56,338,365 B
  vs 144 56,321,127 B; table encoding q8+shift+RLE 56,287,928 B vs exact compact 56,282,368 B;
  predictor params TM=288, RM=320, K0M=256, BETA=4, K1M=0 best; K1M=256 worse by ~3 KB; K0M=208/240
  worse; TM=256 worse by ~15 KB; RM=240 worse by ~1.5 KB; parallel decode prototypes 2–16 lanes
  56,398,352–56,403,023 B, dec 0.76–1.43 s (not integrated).

#### S9 — Signal F: edge mask + jump delta + MAD + LPC + bitplane → SEDG

- **SEDG** experiment single-block **56,221,896 B** = 2.458x = 6.50928 bits/sample = 0.81370
  B/sample = 5.95% below VBZ; enc 92.8 / dec 100.0 MB/s, RSS 410.7 MB, 9/9 PASS. Integrated
  `src/signal/edge.blood` (`SEDG`): 8M container **56,273,581 B** = 2.456x = 6.5152 bits/sample =
  0.8144 B/sample = 5.95% below VBZ; bench 1T enc 86.0 / dec 90.1, 4T 289.7/258.4 (report
  323.3/326.5), RSS 685.2 MB; streaming 1T enc 37.5 / dec 28.2 MB, 4T enc 51.9 / dec 58.6 MB;
  64M 56,217,043 B = 2.458x.
- Design: Signal A's 2-state Q8 soft-reset Kalman with `T=(sq*110+80)/160`, `ramp=max(1,(sq*2+5)/10)`,
  AR(1) residual whitening `ri = rk - ((prev_rk*16)>>8)`, 168 contexts (6 level buckets × 4
  stepmag at age 0/1 × age 0/1/2-3/≥4 × 5 |prev rk| at age ≥4 × sign), 144-symbol alphabet,
  12-bit rANS, compact tables (XOR-delta bitmap + GR5 frequencies, ~144 KB over 16 blocks).
- Phase 2 recipe measurements (all worse than direct joint context rANS 6.5045):
  1. Dwell-state/step-edge separation: best causal T=30, W=8 running mean: rate 0.1634, Hmask
     0.6058, Hdelta 7.6958 (delta stream 1.2572), Hres 5.6714 (residual stream 4.7449), total
     **6.6079 bits/sample**; T=45 6.6717; T=60 6.7453; T=80 6.8422; T=100 6.9361; EWMA plateau
     6.7382+; lookahead-2 T=30 6.6850, T=45 6.7473. Edge split on Kalman residuals: T=30 6.5170,
     T=45 6.5150, T=60 6.5138 vs direct 6.5045.
  2. Multi-tap integer LPC with step reset: AR2 LS raw T=40 H0 6.7235, H(ctx) 6.6192, rANS
     6.6259 (57,245,401 B est); AR4 LS raw T=40 H0 6.7229, H(ctx) 6.6179, rANS 6.6246
     (57,234,173 B); AR2/AR4 on differences T=40 6.6256/6.6263; T=80 6.6268/6.6255; no reset
     6.6337/6.6327; fixed (2,−1) H0 7.4085 / Hctx 7.1665; fixed (1.5,−0.5) 7.0260/6.8427; delta
     6.6966/6.5998/rANS 6.6074 (57,086,065 B).
  3. Bit-plane splitting: zigzag H(lo)=6.4907, H(hi)=0.1440, H(lo|ctx)=6.3969, H(hi|ctx)=0.1298,
     sum **6.5267 vs joint 6.5045 (+0.0222 worse)**; H(lo|hi)=6.4726; P(hi=0)=0.9815; zero runs
     1,178,815 (0.0171/sample); signed split H(lo)=6.5269, H(hi)=1.0240, H(hi|lo)=1.4204.
  4. Per-read MAD: Rice global k=5 6.8174; per-read k 6.8167; MAD(|ri|) p10=10 p25=10 p50=10
     p75=11 p90=12 min=8 max=16; per-read rANS table (K=8 buckets) 6.6177 (table 465 B, 3b/read);
     per-read own table upper bound 6.6105 payload + 25,902 B tables = 6.6135.
- Optimization experiments: context search (156 ctx 6.5045; stepmag@0/1 228 ctx 6.4979; act EWMA
  × age4 × mag × lv × sign 1200 ctx 6.4907 but table 74.8 KB; 588 ctx 6.4925, est16 56,856,695 B
  — table overhead kills it in 16 blocks; best container-adjusted 168 ctx + tmul=110 + AR1 a=16 +
  rnum=2 → est16 56,288,634 B, actual 56,273,581 B); table compression (baseline 200,569 B;
  XOR bitmap 14,888 + GR5 147,078 = 161,966 B; delta-varint 160,236 B; bitmap dict 20,544 B;
  SEDG table_cur 178,455 → bitmap XOR 13,930 + GR5 130,102 = 144,032 B); precision prec13
  payload −13,474 B but GR5 table +29,266 B → worse; prec14 worse; alphabet refinement +778 B;
  per-read tmul oracle gain 0.0019 bits/sample, actual +1,434 B (not adopted); lifting 6.5958
  (worse); context expansion payload gains 3–30 KB but table growth 8–40 KB/block → net loss.

#### S10 — Signal G: noise-floor attack

- Verdict: **< 5.2 bits/sample (< 45 MB) is not reachable losslessly**. Free-side-info noise
  floor 5.11–5.17 bits/sample (44.2–44.6 MB); paying for the 8-bucket sigma side info gives
  **5.4547 bits/sample = 47,113,278 B (47.11 MB)** > 45 MB; paying for dwell structure gives
  ~6.73–6.83 bits/sample (58.1–59.0 MB); best causal codec SF v3 6.09998 bits/sample on plasmid / SF ss_128 6.4454 on ONTR (SCM1 6.4918 was the best non-neural causal codec).
- Structures tested: ADC mod-4/8/16 comb (mod 4 counts [21.37%, 24.53%, 22.02%, 32.08%], mod 8
  residue 7 = 17.9%, mod 16 H=3.9709; KL 0.037; oracle residual gain 0.0198–0.0290; causal gain
  0.0045–0.0133; table overhead +634,480 B over 16 blocks vs 38,867 B ideal gain → reject);
  non-Gaussian shape (H(R|sigma) 5.1565 vs Gaussian 5.3141 — already captured); per-read sigma
  variation (mixture penalty 0.0128); level-dependent noise (corr 0.0124); residual
  autocorrelation (AR(16) oracle 0.0180; causal AR(1) worse 6.5055–6.5290); drift/detrending
  (oracle quadratic gain 0.127; causal curvature no gain); step process (H(step)=8.5830 bits/step
  = 0.9209 bits/sample; step mod 8 uniform; sign gain 0.0026); level dictionary (987 distinct
  levels, smooth histogram, no dictionary); bit-plane correlation (low bits nearly independent);
  periodic interference (none); cross-read/channel (no overlapping reads on same channel);
  quantization (68 missing codes all ≥ 1260; no clipping); full POD5 50-read check (sigma min
  8.47, p50 12.11, max 17.55; mod-4 residue 3 favored — subset representative).
- No new codec prototyped: only measured structure beyond existing codecs is the comb (ideal
  causal gain 0.0045–0.0133 bits/sample = 39–115 KB), smaller than the table overhead of
  expanding the 156-context model by 4x–16x (+634,480 B over 16 blocks for 4x).

#### S11 — Signal H: fast decode architecture → SFSH

- Experiment SFSH single-block: rANS T13/512 chunk 8192 **57,324,484 B** = 6.6369 bits/sample,
  enc 243.6 / dec 753.6 MB/s; Rice **58,909,957 B** = 6.8205 bits/sample, enc 534.9 / dec 941.5
  MB/s. Streaming rANS 57,364,252 B = 6.642 bits/sample, 1T dec 779–787, 4T 2255–2776, 8T
  2962–3433, 12T 3728 MB/s; Rice 58,910,953 B, 1T 740–765, 4T 2758, 8T 3346, 12T 4521 MB/s;
  RSS enc 32.4–32.5 MB, dec 16.2–35.3 MB; conformance 9/9 PASS.
- Integrated `src/signal/speed.blood` (`SFSH`): `signal-speed` 8M container **57,364,988 B** =
  2.409x = 6.6420 bits/sample = 4.12% below VBZ; bench 1T enc 170.2 / dec 495.1 (report 602.4),
  4T enc 530.8 / dec 876.1 (report 858.4/2103.6), 8T dec 2.49–3.46 GB/s; streaming with the perf
  patch: 1T 2 MiB 704 MB/s devnull / 658 MB/s pipe, 8T 2 MiB 2.92 GB/s devnull at 52.6–61.1 MB
  RSS / 2.64 GB/s pipe at 51.1–60.9 MB (1 MiB 2.95 GB/s devnull at 56.8–64.1 MB / 2.60 GB/s
  pipe at 50.6–53.1 MB; 3.46 GB/s devnull observed under lower load); streaming RSS 1T 33.5 MB
  (8 MiB), 8T 52.6–61.1 MB (2 MiB). `signal-speed-rice` 8M container **58,911,689 B** = 2.346x
  = 6.8207 bits/sample; bench 1T enc 379.1 / dec 475.4 (report 704.0), 4T 1288.0/1641.0 (report
  1751.8/2383.9).
- Tradeoff table (rejected variants): rANS T14/640 u32 chunk 4096 57,162,600 B = 6.6183, dec 569
  MB/s (slower); T14/512 u32 57,248,533 B = 6.6282, 560 MB/s; T12/512 u32 57,797,078 B = 6.6917,
  839 MB/s; T13/512 chunk 4096 57,401,285 B = 6.6457, 740 MB/s; chunk 16384 57,286,814 B =
  6.6326, 665 MB/s; Rice chunk 4096 58,932,897 B = 6.8232, 815–948 MB/s; Rice chunk 16384
  58,905,085 B = 6.8199, 758 MB/s; T14/640 u64 57,162,600 B, 492 MB/s (512 KB table); 2-state
  predictors best H4 6.5687 vs 6.5705 (no gain); 2-way/4-way rANS interleave 658/659 MB/s vs 751
  MB/s for 3-way; streaming block 4 MiB 57,407,841 B (22.4 MB dec RSS), 8 MiB 57,364,252 B
  (30.5 MB), 16 MiB 57,338,749 B (59.1 MB, near cap); explicit SIMD not implemented (scalar fast
  path already exceeds targets).

### 3.4 Signal rejected ideas (master list)

| Idea | Measured result | Why rejected |
|---|---|---|
| Explicit dwell segmentation + side info | 7.09–7.91 bits/sample; side info 1.76–2.39 bits/sample; oracle linear + side 7.73–8.05 | Side info costs more than residual gain |
| Edge mask + jump delta | Best causal 6.6079 (T=30, W=8); edge split 6.5138–6.5170 vs direct 6.5045 | Mask redundant with residual magnitude; joint context captures tail |
| Multi-tap LPC | AR2/AR4 6.6192/6.6179; LPC1–4 57.33–57.53 MB; float AR(1..4) 6.5498–6.5634 | Linear prediction worse than soft-reset Kalman |
| Bit-plane split | 6.5267 / 56,629,139 B (vs 6.4918) | Low/high correlation lost by splitting |
| Per-read MAD / per-read tables | 6.6135–6.8167; per-read Rice 6.8256; per-read rANS 6.6236; read-MAD context 6.5488 vs 6.5469 | MAD too concentrated (p10=10, p90=12); table overhead |
| Context mixing (6 models) | 56,631,361 B = 6.556 b/s, enc 30.7 / dec 23.2 MB/s | Static 1080-ctx better and faster |
| Adaptive model | 56,816,705 B = 6.578 b/s | Static tables better |
| Larger contexts (2160–4320) | exactH 6.4775–6.4853, table 100–276 KB → 56.15–56.31 MB | Table overhead outweighs entropy gain |
| ADC mod-4/8/16 comb | KL 0.037; causal gain 0.0045–0.0133 b/s; table overhead +634 KB/16 blocks | Net negative |
| AR(1) / curvature / detrending | AR(1) 6.5055–6.5290; curvature no gain; oracle quadratic 0.127 | Not exploitable causally |
| GSF (Gaussian-sum filter) | NLL 6.60–6.63 b/s | Worse than context rANS |
| Two-pass explicit dwell (Signal E) | 7.66 b/s | Worse than causal |
| pb=12/14, per-read sq scaling, alphabet variants, slope K1M, lvb normalization, vol-adaptive | See §3.3 S6 | No net gain |
| 0.75 B/sample (6.0 bits) / 1 GB/s decode | Causal floor ~6.55–6.62 b/s; serial predictor ~25–30 cycles/sample | Not reachable with this design |
| SIMD on hot rANS/predictor loop | Predictor ~1.0x; rANS state update 0.85x; 4-way rANS SIMD 5.3 vs 10.8 GB/s | Latency-bound, not ALU-bound |

## 4. FASTQ experiments

### 4.1 Entropy floors (FASTQ C, `experiments/fq-dict/`)

**Sequence order-k** (full corpus, plug-in / held-out 80/20 by read index):

| order k | plug-in H | held-out | held-out bytes |
|---:|---:|---:|---:|
| 0 | 1.975536 | 1.975058 | 30.370 MB |
| 1 | 1.933096 | 1.933589 | 29.732 MB |
| 2 | 1.922993 | 1.923532 | 29.577 MB |
| 3 | 1.918589 | 1.919139 | 29.510 MB |
| 4 | 1.910621 | 1.911095 | 29.386 MB |
| 5 | 1.898176 | 1.898771 | 29.197 MB |
| 6 | 1.876637 | 1.877695 | 28.873 MB |
| 7 | 1.848440 | 1.850462 | 28.454 MB |
| 8 | 1.812498 | 1.816983 | 27.939 MB |
| 9 | 1.769206 | 1.783046 | 27.417 MB |
| 10 | 1.712297 | 1.763449 | 27.116 MB |

Order-10 held-out alpha=0.5 1.767233; alpha=2.0 1.759848 (27.060 MB). Real codecs: brotli
`-q 11 --large_window=30` 26,052,719 B (1.6943 bits/base, 318 s); xz -9e 26,886,924 B (1.7486);
zstd -19 no-newline 28,077,577 B (1.8260); zstd -19 with newlines 28,704,894 B (1.8668);
zstd -19 --long=27 28,010,903 B (1.8217).

**Quality** (89 symbols ASCII 34..123; held-out):

| Model | plug-in | held-out | bytes |
|---|---:|---:|---:|
| H(q\|prev1) | 3.759813 | 3.758709 | 57.796 MB |
| H(q\|prev1,prev2) | 3.710143 | 3.713393 | 57.099 MB |
| H(q\|prev1..3) | 3.668440 | 3.738317 | 57.482 MB |
| H(q\|prev1..4) | 3.483297 | 3.945194 | 60.664 MB |
| H(q\|prev1,next1) | 3.139235 | 3.141524 | 48.306 MB (bidirectional bound) |
| H(q\|prev1,prev2,base) | 3.678159 | 3.692987 | 56.785 MB |
| H(q\|prev1,prev2,base,hp8) | 3.638102 | 3.680126 | 56.588 MB |
| H(q\|prev1,prev2,base,hp8,pos64) | 3.561522 | 3.745220 | 57.589 MB (overfits) |
| Context mixing (p1,p2,p_bh,p3,p5) | — | 3.641815 | 55.999 MB |
| Test-tuned mixing | — | 3.637743 | 55.936 MB |

Bidirectional `H(q|prev1,next1)` 3.1415 is not causally achievable: parity/stride-2 pays 4.2926
for the even skeleton and totals 3.7179; coarse+residual two-pass b=1 3.7165; stride 4/8/16
3.7273/3.7284/3.7299. Homopolymer-conditioned deltas lose: `H(d|prev_delta)` 3.8744,
`H(d|prev_delta,hp8,posq)` 3.8600; second difference 4.3020/4.1713/4.3010. RLE loses: bases
H(base)=1.9879, H(runlen)=1.2481, simple 2.2636, cond prevbase 1.9264, cond prevbase+prevrunlen
1.9234 (vs order-8 1.8170); qualities H(val)=5.1312, H(runlen)=0.9766, simple 4.7185, cond
prevval 3.7443, cond prevval+prevrunlen b8 3.7326 (vs order-2 3.7134). Position quartiles lose:
`prev1,prev2,base,hp8,posq` 3.7235/3.7478; `prev1,hp8,posq` 3.7390; `bh_near_end` 3.6814;
`bh_pos_half` 3.6973; `bh_gc4` 3.7012.

**Headers/lengths.** Header template `@<uuid> runid=<40hex> sampleid=no_sample read=<int>
ch=<int> start_time=<ISO8601>`; UUID 122 random bits/record = 59,261.5 B; read H_MM 11.8177
bits/rec (5,740.4 B); ch 10.8205 (5,256.0 B); start_time 9.6328 (4,679.1 B); header total H_MM
74,937.1 B / range 78,574.9 B; zstd -19 108,390 B; xz -9e 105,164 B. Lengths H_MM 12.2985
bits = 5,974.0 B; log2 range 17.1933 bits = 8,351.6 B; varint 10,422 B.

**Total floor combinations** (header range 78,575 + lengths 8,352 = 86,927 B):

| Sequence | Quality | Total bytes | MB |
|---|---|---:|---:|
| brotli q11 lw30 (26,052,719) | mixed 3.641815 (55,998,623) | **82,138,269** | **82.14** |
| brotli q11 lw30 | base_hp8 3.680126 (56,587,715) | 82,727,361 | 82.73 |
| brotli q11 lw30 | order-2 3.713393 (57,099,247) | 83,238,893 | 83.24 |
| xz -9e (26,886,924) | mixed 3.641815 | 82,972,474 | 82.97 |
| xz -9e | order-2 | 84,073,098 | 84.07 |
| order-10 held-out (27,115,797) | mixed 3.641815 | 83,201,347 | 83.20 |
| order-10 held-out | base_hp8 | 83,790,439 | 83.79 |
| order-8 held-out (27,938,966) | order-2 | 85,125,140 | 85.13 |
| order-6 plug-in (28,856,240) | order-2 | 86,042,414 | 86.04 |
| brotli q11 lw30 | bidirectional bound 3.141524 (48,305,864) | 74,445,509 | 74.45 |

**Cross-read dictionary / overlap.** Canonical k=21 distinct 79.6%, 2D/N 1.591 bits/base; De
Bruijn unitig bounds 2.61 bits/base (k=21), 2.45 (k=31), 11.46 (k=15); LZ scans (MIN_MATCH=16):
forward unlimited 27,797,861 match bytes, ideal 1.7610 bits/base; RC unlimited 26,298,611 bytes,
1.8222 bits/base; RC 8 MB blocks 25,151,791 bytes, 1.8311; RC 16 MB 25,618,446 bytes, 1.8280;
long matches ≥ 64 bp cover ~1.0% of bases (≥ 128 ~0.37%, ≥ 256 ~0.12%, ≥ 1024 0); max match
3,382 bp; RC adds only ~0.1–0.2 MB. FASTQ E overlap scan (k=15, w=10, 8 MiB, min 32, mm≤1):
142,850 matches, 8,314,717 bases (6.76%), mismatch 3.70%, max 1,255; Δ vs order-8 −48,151 B,
Δ vs order-10 +399,479 B; k=19: 143,629 matches / 8,345,717 bases, −45,939 / +402,442; 16 MiB:
158,095 / 9,312,011 (7.57%), −86,283 / +408,072; exact-only 162,423 / 7,463,614 (6.07%), +7,075 /
+430,753; min 128: 1,786 / 468,223 (0.38%), −50,480 / −12,841. Only 19 reads have a match ≥ 512
bp; 1 read ≥ 1024 bp. FASTQ B overlap: 14,894,141 minimizers (k=19, w=32); 3,731/3,886 reads
share a minimizer; 19-mer hit rate 6.60%; exact matches ≥ 30 bp cover 8.18% of bases (20,193
matches, mean 39.3 bp, max 375); mismatch-tolerant 14.13% at ~75–80% identity (3,952 alignments,
mean 187.2 bp, max 1,791). Token cost ~1.47 bits/base on 14% of bases vs 1.83 static order-8 →
~0.5–0.8 MB max, far short of the 5.25 MB needed for 80 MB.

### 4.2 Track results

#### F1 — FASTQ A: columnar + rANS → FQZ1

- **FQZ1** single-block **86,179,820 B** = 2.862x = 5.6046 bits/base = 12.8% below zstd -19 =
  22.8% below gzip -9; breakdown hdr 90,915 + seq 28,136,167 + qual 57,952,690 + 48 B; enc
  156–168 / dec 373–389 MB/s, RSS 800 MB in-memory / 548 MB conformance, 12/12 PASS.
- Integrated `src/fastq/{seq,qual,headers,codec}.blood`: 8M default (30 blocks) **87,700,166 B**
  = 2.812x = 5.703 bits/base = 11.3% below zstd -19 = 21.3% below gzip -9; bench 1T enc 158.1 /
  dec 362.0, 4T enc 500.9 / dec 657.3, RSS 1230.5 MB; streaming 1T 26.9 MB / 4T 58.9 MB;
  conformance 1T dec 374.8, 4T 615.6, auto-4t 646.3, 12/12 PASS. Per-block overhead vs
  single-block +1.52 MB (30 blocks' tables ~1.12 MB + ~0.40 MB model estimation).
- Auto-k: `choose_k(total_bases)` k=4 (<2M), 5 (<3.3M), 6 (<14M), 7 (<44M), 8 (else); 8 MiB
  blocks pick k=6 (16 KB table) instead of k=8 (262 KB), saving ~6.4 MB over 30 blocks.
- Rejected: quality min-freq-16 clamp (+9.3 MB); seq decode k=8 vs k=6 (k=6 32 KB table fits L1,
  total dec 467 MB/s at +0.74 MB; default k=8 best size, `--seq-k 6` speed option); 16 MiB
  blocks 87,277,203 B but enc RSS 100.2 MB; 32 MiB 86,969,362 B but enc RSS 129.9 MB; 8 MiB is
  the right default for < 64 MB.
- Fixes: non-template header regression (`rcnt == 0` / `scnt == 0` allowed; 15/15 valid cases;
  `attack_fastq` 555/555 clean_fail); zero-length FASTQ no-newline; hardened decode (bounds on
  `unpack_bits`, header counts, varints, offsets); `HdrParsed` no longer `@derive(Copy)`.

#### F2 — FASTQ B: competing columnar codec → FQZ2

- **fq-compete FQZ2 85,225,679 B** = 2.893x = 5.543 bits/base = 13.8% below zstd -19 = 23.5%
  below gzip -9; breakdown hdr 99,756 + len 10,422 + seq 28,097,662 (1.8273 b/base) + qual
  57,017,811 (3.7080 b/qual); enc 114–119 / dec 214–236 MB/s; conformance 109.7 / 207.1 MB/s,
  1.26 GB, 12/12 PASS. Integrated as `src/fastq/b_*.blood` (decode-only now; FQZ3 supersedes in
  dispatch).
- Design: header tokenizer (LIT/NUM/HEX/UUID + shape dict + long-hex dict + delta varints +
  order-0 byte rANS), sequence order-8 static rANS (M=256, 4 groups), quality
  `prev1+base+hp7+prevbase` (2,692 contexts, M=4096, coarse 256-bucket table + fc, sparse table
  order-0 rANS, 3 group streams), store-mode fallback.
- Rejected: pos4 3.7030, posq4 3.7059, posq8 3.7096, hp10 3.7023 (no gain); qrun4 2.9711
  (invalid leakage); read-level mean-quality buckets rb4 3.6981 stream 56.72 MB + table 418 KB →
  57.14 MB, rb8 57.40 MB; order-2+base+hp2 3.6786 stream 56.02 MB + table 3,029 KB raw → 57.68
  MB; delta coding 3.7212; nextbase 3.6872 → 56.90 MB (~90 KB gain); nextbase+prev2base 3.6697 →
  56.92 MB; nbsame 56.751 MB + 397 KB → 56.940 MB; nbprev 56.705 MB + 397 KB → 56.894 MB;
  nbsame+nbprev 56.640 MB + 476 KB → 56.866 MB (best static alternative, ~126 KB gain, slower);
  M=8192 56.959 MB (~33 KB), M=16384 56.953 MB; order-9 static 27.42 MB + 0.98 MB table = 28.4 MB
  (worse than order-8 28.10 MB); order-9 delta 8.2 bits/value; order-8 delta from order-7 7.85
  bits/value = 193 KB + 55 KB table (no gain); hybrid order-9 top-N 4,096/16,384/65,536 → 212/385/
  563 KB gain for 16/66/262 KB table (not implemented, would land ~84.9 MB); header variants B
  (89,917 B) / C (81,340 B + ~1.5 KB) not implemented.
- Static-model floor ~85.0–85.2 MB; CM quality + order-10 seq would land ~83 MB at ~5 MB/s (fq-cm
  territory), not a win for fq-compete's speed niche.

#### F3 — FASTQ C: entropy floor + dictionary

- Analysis only (floors in §4.1); conformance prototype `experiments/fq-dict` **90,563,210 B** =
  2.72x = 5.890 bits/base, enc 47.5* / dec 55.7* MB/s, RSS 1.02 GB, 12/12 PASS, not integrated.
- Verdict: < 80 MB not reachable with measured causal models; best measured causal total
  82,138,269 B = 82.14 MB (brotli seq + mixed qual + header + lengths); realistic fast-codec
  total ~83–84 MB; current leaders 85.25–86.18 MB are ~2–3 MB above the floor; remaining gains
  are quality context mixing (~1–1.5 MB) and sequence match/LZ modeling (~1–2 MB), not cross-read
  dictionary.
- Rejected: cross-read dictionary (canonical k=21 distinct 79.6%, unitig bound 2.61 b/base,
  De Bruijn k=21 2.608, k=31 2.453, k=15 11.46; 2D uniform 1.858/1.871 above order-8 1.817);
  homopolymer-conditioned quality deltas (3.860–3.874); RLE (bases 1.9234, quals 3.7326);
  position quartiles (3.7235–3.7478); two-pass/parity (3.716–3.730); order-3/4 alpha tuning
  (3.7138–3.7143 / 3.804–3.892); bidirectional bound 3.1415 not causally achievable.

#### F4 — FASTQ D: quality context mixing + adaptive arithmetic + high-order sequence → FQZ4 (cm; historical/decode-only; current writer emits FQZ4 v2 and FQZ10 is current best)

- Experiment `experiments/fq-cm/fq_cm`: **81,940,054 B** = 5.3289 bits/base = 3.010x = **17.11%
  below zstd -19** = 15.43% below zstd -22 = 26.47% below gzip -9; enc 4.0 / dec 3.3 MB/s, RSS
  1.29 GB, 12/12 PASS, rank 1. Breakdown: headers 95,263 + sequence 25,872,482 (1.6826 b/base)
  + quality 55,972,279 (3.6401 b/qual) + 30 B framing.
- Integrated as **FQZ4** (`src/fastq/{cm_codec,cm_qmix,cm_smix}.blood`; dispatch hook in
  `src/fastq/codec.blood` for template-header inputs ≥ 16,777,216 B with ovl/columnar fallback;
  decode FQZ4): **81,940,062 B** (8 B raw_len prefix) = 5.3289 bits/base = 3.010x, conformance
  enc 3.5* / dec 3.4* MB/s, RSS 1.44 GB, 12/12 PASS, rank 2. CLI: 16M 83,059,897 B (15 blocks,
  bench 1T 1.4/2.4, 4T 5.1/4.0 MB/s, 3.03 GiB RSS at loadavg 46.6); 32M 82,764,716 B (8 blocks,
  enc 96 s / dec 117 s 1T); 64M 82,311,743 B (4 blocks, enc 74.4 s = 3.31 MB/s, dec 86.1 s =
  2.86 MB/s, SHA-256 exact). Speed 3.3–4.0 MB/s, RSS 1.29–1.44 GB.
- Design: quality 8-model logistic mixer (order-0/1/2, `(prev1,prev2,base,hp4)`,
  `(prev1,prev2,qrun4)`, `(prev1,prev2,hp4,qrun4)`, kmer3/kmer5 hashes 2^18) + KT counts
  (alpha=0.5, halving 1024) + APM (node × prev1 bucket 8 × 33 bins); sequence 9-model mixer
  (order-4/6/8/9/10, hash order-12/14/16 2^20 each) + match model (16-mer hash 2^22, 21
  contexts) + APM; LZMA-style 32-bit binary range coder; template headers with UUID raw + varint
  read/ch/time-delta/length, raw-header/plus fallback.
- What won: quality mixer 5 models 3.6713 → +o2+hp+qrun 3.6613 → +kmer3/kmer5 3.6401 (55,972,279
  B); sequence mixer 6 models 1.7215 → +order-14/16 → +match model 1.6826 (25,872,482 B; match
  model alone −599,025 B; 18.44% of bases in matches ≥ 16, accuracy 60.2% at len 16 → 98.5% at
  65+); APM prev1 w2 r6 best. Rejected: hp8 cap (+60 MB table, −16 KB), kmer hash 2^19 (+268 MB,
  −25 KB), order-5/7 extras, order-20 extra, canonical RC contexts (1.8705 vs 1.7859 at
  order-10), shared 19-mers across reads only 2.11%, match table 2^23 (−49 KB, not applied).
- < 80 MB not reached: 1,940,054 B above 80 MB; reaching 80 MB would need quality ≤ 3.5028
  bits/qual (best causal 3.6401) or sequence ≤ 1.5593 bits/base (best measured 1.6826); causal
  floor ~82.0–82.14 MB. FQZ4 is 198,215 B below FASTQ C's held-out 82.14 MB estimate.
- Hardening (Wave 1 build `2da1d505…`): 4 HIGH trap classes fixed in `src/fastq/cm_codec.blood` +
  `src/fastq/cm_smix.blood` — (a) `decode_fast` bounds-checks `hdr_len`/`seq_len`/`qual_len`
  before `read_u32_le`; (b) `SMix.new` caps capacity and `decode_fast` validates
  `total <= raw_len` and `n <= raw_len/4 + 1` before allocating; (c) `read_varint`
  bounds-checks `pos < src.len()`; (d) `read_varint` guards `shift >= 64`. Malformed input
  fails `CodecError.Invalid { reason: "fastq cm" }`; 6 regression tests in
  `tests/fastq_cm_tests.blood`; repros `fq4_trunc30`/`fq4_oom_total`/`fq4_oom_n`/
  `fq4_varint2` exit 1; FQZ4 payload fuzz 1,455/1,455 clean_fail, 0 traps; `attack_fq_cm` 7
  clean; quick container mutation fuzz 1,470 cases (1,176 clean_fail, 294 timeout at 5 s cap,
  0 traps); conformance `fq-cm` + `integrated-fastq` PASS 12/12; corpus round-trip 81,940,054 B
  (fq-cm) / 81,940,062 B (integrated) SHA-256 `417e1b94…`; 64M CLI 82,311,743 B (bytes
  unchanged by hardening). Current FQZ4 v2 64M is 85,626,905 B and FQZ10 is 76,417,107 B (FQZ9 77,103,847 B historical; current best, meets the < 80 MB target).
- Report: `docs/reports/fastq-d-quality-cm.md` (2026-12-26 03:07 UTC).

#### F5 — FASTQ E: overlap matching + homopolymer quality → FQZ3

- **FQZ3** single-block **84,083,779 B** (experiment) / **84,083,787 B** (integrated-fastq) =
  2.93x = 5.468 bits/base = 14.9% below zstd -19 = 24.5% below gzip -9 = 1.2% below SPRING;
  breakdown hdr 99,756 + len 10,422 + seq 27,363,137 (1.7795 b/base) + qual 56,610,436 (3.6816
  b/qual); conformance enc 44.5* / dec 52.4* MB/s (experiment 50.8/52.2; 48–56 MB/s), RSS 1.29
  GB, 12/12 PASS.
- Integrated `src/fastq/ovl_*.blood` (`FQZ3`, `OVL_THRESHOLD = 16_777_216`): 16M 86,521,250 B
  (bench 1T 34.3/62.0, 4T 68.4/156.2, RSS 1688.5 MB bench / 274 MB streaming); 32M 85,690,004 B;
  64M 85,036,759 B = 2.900x, bench 1T 38.9/54.9, 4T 73.5/146.7, RSS 2385.0 MB. These 16M/32M/64M
  rows are from the pre-FQZ4 build; FQZ3 is superseded for blocks ≥ 16 MiB by FQZ4 (cm) and
  remains the fallback/decode path (non-template headers, decode of existing FQZ3 containers).
- Design: sequence hierarchical pruned order-7 base + selected order-8/9/10 contexts (M=256, cost
  32 bits/ctx; selected {8: 20,938, 9: 36,663, 10: 49,258}); quality hierarchical pruned
  `B2=(prev1*5+base)*7+hp7` → `C2=B2*9+d2` → `C3=C2*5+prev_base` → `C4=C3*4+qrp4` →
  `C5=C4*5+next_base` (M=4096, cost 384 bits/ctx, greedy marginal-KL quantization, sparse table
  layout A, field-conditioned order-0 rANS table coder); 4/5 group rANS streams; header/length
  kept from fq-compete.
- Rejected: overlap/LZ matching (see §4.1; −48 KB vs order-8, +399 KB vs order-10; no long-read
  overlaps); full order-9/order-10 sequence tables (order-9 net +314 KB vs order-8; order-10 net
  +89 KB vs order-9 at 4 B/ctx); full order-2 quality model (3.64054 b/q but 2.48 MB raw table →
  net worse); posq/near_end/p2b4/qrun6; 5-value qrp4 bug fixed to 4 buckets; naive
  floor+min1+adjust-argmax quantization (ql 0.01313 vs greedy 0.01264); 16-bit counts/dense
  level-2/3 arrays (memory); order-11 M=512 cost=48 27.313 MB (~50 KB better, needs 16–32 MB
  lookup, not implemented).
- Why 16 MiB threshold: FQZ3 loses at 8 MiB (87,830,174 vs FQZ1 87,707,343 codec bytes,
  +122,831 B) and is slower (54/61 vs 154/343 MB/s) with higher RSS (77 MB vs ~64 MB target);
  wins at 16 MiB (86,510,737 vs 87,277,203), 32 MiB (85,675,767 vs 86,969,362), 48 MiB (85,256,938
  vs 86,400,964), 64 MiB (85,036,455 vs 86,091,467).

### 4.3 FASTQ rejected ideas (master list)

| Idea | Measured result | Why rejected |
|---|---|---|
| Cross-read overlap / LZ tokens | 6.76% bases matched (k=15, 8 MiB); −48,151 B vs order-8; +399,479 B vs order-10; 16 MiB −86,283 / +408,072 | 0.04x coverage, no long overlaps; token cost eats gain |
| Cross-read dictionary (canonical/De Bruijn) | canonical k=21 distinct 79.6%, 2D/N 1.591; unitig bound 2.61 b/base; De Bruijn k=21 2.608, k=31 2.453, k=15 11.46 | Worse than order-8/10/brotli |
| Homopolymer-conditioned quality deltas | 3.860–3.874 bits/qual | Worse than order-2 3.7134 |
| Quality RLE | 3.7326 bits/qual; base RLE 1.9234 bits/base | Worse than order-2 / order-8 |
| Position quartiles / near-end / p2b4 | 3.7235–3.7478 | Overfit / no gain |
| Bidirectional quality (prev1,next1) | 3.1415 bound; parity 3.7179; two-pass b=1 3.7165 | Not causally achievable |
| Full order-2 quality static | 3.64054 b/q but 2.48 MB table | Table cost wipes out gain |
| Full order-9/10 sequence static | order-9 27.42 MB + 0.98 MB table = 28.4 MB; order-10 table ~4 MB | Table cost wipes out gain |
| Order-9 delta from order-8 / order-8 delta from order-7 | 8.2 / 7.85 bits/value | No gain |
| Header variants B/C | 89,917 B / 81,340 B + ~1.5 KB | Not implemented (small gain) |
| Next-base quality features | ~90–126 KB gain | Slower decode; not adopted |
| 16 MiB blocks in FQZ1 | 87,277,203 B but enc RSS 100.2 MB | Over 64 MB streaming target |
| fq-dict adaptive range coder | 90,563,210 B | Worse than FQZ1/FQZ2/FQZ3 |
| FQZ4 (cm) as 8 MiB default (historical) | 81,940,062 B single-block at 3.3–4.0 MB/s, 1.29–1.44 GB RSS vs FQZ1 87,700,166 B at 424 MB/s 1T / 26.5 MB RSS | Integrated only for blocks ≥ 16 MiB; far outside the 300 MB/s streaming target at 8 MiB; FQZ4 v1 decode-only, current FQZ9 77,103,847 B |

## 5. Container, pipeline, performance, verification

### 5.1 Spine

- ONTZ v1 container (`src/container.blood`): 16-byte file header, 40-byte block frames, 24-byte
  index entries, `OIDX` footer + `ONTZEND1`; refinement types (`Version`, `BlockSize`, `FileCodec`,
  `BlockCodec`, `HdrLen`, `RawLen`, `CompLen`); CRC32C + XXH64 per block; header CRC32C stored in
  the trailing u32 slots (file: CRC of first 12 bytes; block: CRC of first 36 bytes);
  `decode_block_slice_hw` uses hardware CRC32C.
- Checksums (`src/checksum.blood`, `src/checksum_hw.c`): CRC32C slicing-by-8 + streaming XXH64;
  hardware CRC32C 4-way PMULL/PCLMUL, 14.1 GB/s from Blood, 15.7 GB/s standalone; ~4–5% streaming
  decode gain; `bench --breakdown` on `signal-speed`: `codec_decode` 777.0 MB/s, `comp_crc32c`
  6323.9 MB/s, `raw_crc32c` 6278.8 MB/s, `raw_xxh64` 13555.1 MB/s.
- CLI: `enc`, `dec`, `info`, `bench`, `selftest`, `pod5-to-ontr`; codecs `auto|signal|signal-fast|
  signal-rice|signal-levels|signal-speed|signal-speed-rice|signal-kalman|signal-max|signal-edge|
  signal-scm|fastq|store|delta`; `--signal-mode max|fast|rice|levels|speed|speed-rice|edge|scm`
  (aliases `kalman`, `dwell`); `--block-size` 1024..64 MiB; `--threads` 1..64; `--breakdown`.
- Fixes: same-path data loss (exit 2, sha256 unchanged; same path/symlink/hardlink/pod5-to-ontr);
  `info` footer overflow (`CodecError.Invalid { reason: "footer length mismatch" }`); `raw_len`
  DoS (`CodecError.Invalid { reason: "raw length exceeds block size" }`, 2.49 MB RSS vs 811.6 MB);
  FASTQ zero-length seq no-newline (7 B round-trip); generic BlockReader slicing; signal read_id
  `ONTR` headerless (explicit `has_header`); legacy rice escape (refill while `nbits <= 32`);
  FASTQ non-template headers (`rcnt/scnt == 0` allowed; 15/15 valid cases).
- Perf patch applied (from perf handoff): `src/io.blood` channel pipeline (`fork` +
  `for_n_unordered` + `Channel` cap 4 + in-order writer), raw-buffer pool
  (`decode_block_slice_hw_into`), `initial_inflight` 1M/2M = 8, 4M/8M = 3; `max_inflight` 1M =
  10, 2M = 8, 4M/8M = 3; `src/checksum.blood` pure-Blood 2× unrolled `xxh64_u2` (~24.5 GB/s vs
  `std.hash` ~13.6–14.4 GB/s). 8T 2 MiB streaming: 2.92 GB/s devnull at 52.6–61.1 MB RSS, 2.64
  GB/s pipe at 51.1–60.9 MB; 1T 2 MiB 704 MB/s devnull / 658 MB/s pipe.
- Red-team trap fixes: SFSH rANS freq table validation (`src/signal/speed.blood`), SLVL freq sum
  + metadata validation (`src/signal/levels.blood`), SDW1 bounds checks (`src/signal/dwell.blood`),
  `--codec signal-edge` mode 6 in `make sync-codecs` (`src/codec_glue.blood`); regression tests
  added.
- FQZ4 (cm) hardening (`src/fastq/cm_codec.blood`, `src/fastq/cm_smix.blood`): (a) `decode_fast`
  bounds-checks `hdr_len`/`seq_len`/`qual_len` before `read_u32_le`; (b) `SMix.new` caps
  capacity and `decode_fast` validates `total <= raw_len` and `n <= raw_len/4 + 1` before
  allocating; (c) `read_varint` bounds-checks `pos < src.len()`; (d) `read_varint` guards
  `shift >= 64`. Malformed input fails `CodecError.Invalid { reason: "fastq cm" }`; 6 regression
  tests in `tests/fastq_cm_tests.blood`; repros `fq4_trunc30`/`fq4_oom_total`/`fq4_oom_n`/
  `fq4_varint2` exit 1; FQZ4 payload fuzz 1,455/1,455 clean_fail, 0 traps; `attack_fq_cm` 7
  clean; quick container mutation fuzz 1,470 cases (1,176 clean_fail, 294 timeout at 5 s cap,
  0 traps); conformance `fq-cm` + `integrated-fastq` PASS 12/12; corpus round-trip 81,940,054 B
  (fq-cm) / 81,940,062 B (integrated) SHA-256 `417e1b94…`; 64M CLI 82,311,743 B.
- Auto-mode ONTR fallback (`src/io.blood` / `src/container.blood`): `--codec auto` validates
  an ONTR magic/version prefix as a complete ONTR stream; a generic file that merely starts with
  `ONTR\x01\x00\x00\x00` falls back to generic DELTA/STORE (`auto_fake_ontr.bin` 48 -> 142 B
  delta=1, byte-exact round-trip). Explicit `--codec signal` still rejects malformed ONTR;
  regression test in `tests/container_tests.blood`.
- Final gate: `blood check` ok, `blood lint` 0 findings, `blood test` 129/129, `blood build` ok,
  `selftest` 9/9; `build/ontzip` 1,282,819 B, sha256
  `2da1d505bc006dcbe5e7669f80d769e5b6cc1302d4f3e754f3fe65c4da779e43`; `make linux` →
  `build/ontzip-linux` 3,661,264 B static x86-64 ELF stripped, sha256
  `494792f83b42d84d3a7c645f08ea9887f8dd496a3d4b06fb54038181544a034c` (BLOOD_CPU=x86-64-v3),
  vendored zstd 1.5.7.

### 5.2 Perf

- Dwell in-memory decode 523–581 MB/s (56,732,764 B, 6.568 b/s); Rice fast path 642–647 MB/s
  (59,225,436 B, 6.857 b/s, +4.4% size); root default at 22:53 was kalman 81–85 MB/s bench.
- Parallel decode prototype: 1.94 GB/s at 63.7 MB RSS (2 MiB blocks, 12T, inflight 8, no stdout);
  2.09–2.14 GB/s at 80–84 MB; with stdout 1.5–1.6 GB/s at 59–67 MB; 2.5 GB/s at < 64 MB not
  reached in the prototype (root `max_inf=4` cap, per-block buffers, batch barrier).
- SIMD: hot dwell predictor/rANS loop negative (predictor ~1.0x; rANS state update 0.85x;
  latency-bound); SIMD wins on gather-free kernels: baseunpack 11.8x, DNA histogram 8.8x,
  basepack 5.5x, zigzag 2.2x, CRC32C PMULL 95.6 GB/s vs 6.53 slicing-by-16.
- Perf patch applied to root (`src/io.blood` + `src/checksum.blood`): channel pipeline + raw
  pool + inflight caps (initial 1M/2M = 8, 4M/8M = 3; max 1M = 10, 2M = 8, 4M/8M = 3) + pure-
  Blood `xxh64_u2`. Final root streaming (`signal-speed`, 8T): 2 MiB devnull 2.92 GB/s at
  52.6–61.1 MB RSS, pipe 2.64 GB/s at 51.1–60.9 MB; 1 MiB devnull 2.95 GB/s at 56.8–64.1 MB,
  pipe 2.60 GB/s at 50.6–53.1 MB; 1T 2 MiB 704 MB/s devnull / 658 MB/s pipe at 13.6–14.7 MB;
  4T 2 MiB 2.64 GB/s devnull / 2.36 GB/s pipe at 49.6–62.1 MB; 4M/8M 8T devnull 1.70/1.73 GB/s
  at 45–52/60 MB. The patch trades ~6–11% devnull throughput at 8T for 12–20 MB lower RSS and
  +9–14% pipe throughput; all measured streaming RSS values are ≤ 64.1 MB (61.1 MiB); 2 MiB is
  the recommended fast config. Bench signal-speed 8T dec 2492.5 MB/s (earlier 2651/3107), 1T
  600.7 MB/s.

### 5.3 Red team

- Findings fixed and verified on the Wave 1 build `2da1d505…`: FASTQ non-template headers (`rcnt/scnt == 0`
  allowed; 15/15 valid cases; `attack_fastq` 555/555 clean_fail); signal read_id `ONTR` magic
  (explicit `has_header`; 56 combinations pass); legacy rice escape (refill while `nbits <= 32`;
  repro decodes 207 → 74 B); `info` footer overflow (`CodecError.Invalid`); `raw_len` DoS
  (`CodecError.Invalid`, 2.49 MB RSS); zero-length FASTQ no-newline (7 → 167 → 7 B); same-path
  guard (exit 2, sha256 unchanged); lint 0 findings.
- Trap classes found by payload fuzz and fixed on the Wave 1 build `2da1d505…`:
  SFSH rANS (`--codec signal-speed`): `build_dec_from_freq` wrote past the 32,768-entry decode
  table when a corrupted freq table summed > `RANS_T` (8192); fix validates each freq ≤
  `RANS_T` and each context sum 0 or exactly `RANS_T`, else `CodecError.Invalid { reason: "bad
  rANS freq table" }`; regression test `speed rejects corrupt freq table and n_records`
  (`tests/signal_speed_tests.blood`); repro exits 1; payload fuzz signal-speed 1449/1449
  clean_fail, signal-speed-rice 1435/1435, corpus 2910/2910, 0 traps.
  SLVL (`--codec signal-levels`): `build_tables` wrote past `lut` when a corrupted freq table
  summed > `TOT` (4096); fix validates per-context sum == `TOT`, `total_n`/`raw_len`
  consistency, `fc == 0` guard, renorm loop bound, else `CodecError.Invalid { reason: "levels
  length mismatch" }` / `levels bad stream`; 3 new regression tests in `tests/levels_tests.blood`;
  repro exits 1; payload fuzz signal-levels 1222/1222 clean_fail, 0 traps.
  SDW1 (`--codec signal-fast`): `dec_fast`/`dec_fast_tail` called `load_u16_le` without checking
  `sp + 2 <= stream.len()` (91 traps in payload fuzz); fix bounds-checks the load and raw bit
  read, progressive length checks, else `CodecError.Truncated`; regression test `signal dwell
  corrupted payloads fail cleanly` in `tests/signal_tests.blood`; repro exits 1; payload fuzz
  signal-fast 1454/1454 + 1455/1455 clean_fail, 0 traps.
  `--codec signal-edge` / `--signal-mode edge` failed `CodecError.Unsupported { codec: 1 }`
  because `make sync-codecs` emitted modes 0..5 only; fix emits mode 6 (`encode_edge_into` /
  `encode_edge_into_hdr`); verified `--codec signal-edge` and `--signal-mode edge` both produce
  56,273,581 B, 16 blocks, `SEDG`, SHA-256 `b647f6ca…`.
  FQZ4 (cm) (`--codec fastq`, ≥ 16 MiB template-header inputs): 4 HIGH trap classes fixed in
  `src/fastq/cm_codec.blood` + `src/fastq/cm_smix.blood` — (a) `decode_fast` bounds-checks
  `hdr_len`/`seq_len`/`qual_len` before `read_u32_le`; (b) `SMix.new` caps capacity and
  `decode_fast` validates `total <= raw_len` and `n <= raw_len/4 + 1` before allocating;
  (c) `read_varint` bounds-checks `pos < src.len()`; (d) `read_varint` guards `shift >= 64`.
  Malformed input fails `CodecError.Invalid { reason: "fastq cm" }`; 6 regression tests in
  `tests/fastq_cm_tests.blood`; repros `fq4_trunc30`/`fq4_oom_total`/`fq4_oom_n`/
  `fq4_varint2` exit 1; FQZ4 payload fuzz 1,455/1,455 clean_fail, 0 traps; `attack_fq_cm` 7
  clean; quick container mutation fuzz 1,470 cases (1,176 clean_fail, 294 timeout at 5 s cap,
  0 traps); conformance `fq-cm` + `integrated-fastq` PASS 12/12; corpus round-trip 81,940,054 B
  (fq-cm) / 81,940,062 B (integrated) SHA-256 `417e1b94…`; 64M CLI 82,311,743 B.
  Auto ONTR fallback (`--codec auto`): a generic file starting with `ONTR\x01\x00\x00\x00`
  is validated as a complete ONTR stream and falls back to generic DELTA/STORE
  (`auto_fake_ontr.bin` 48 -> 142 B delta=1, byte-exact round-trip); explicit `--codec signal`
  still rejects malformed ONTR; regression test in `tests/container_tests.blood`.
- Fuzz counts on the Wave 1 build `2da1d505…`: case suite 627 checks (410 ok, 181 clean_fail, 36
  accepted_invalid, 0 traps, 0 wrong_roundtrip); payload fuzz all signal codecs (SEDG/edge, SCM1,
  SFSH rANS, SFSH rice, SLVL, SDW1, SFST rice, SKAL) 0 traps; FQZ1/FQZ3 0 traps; FQZ4
  1,455/1,455 clean_fail 0 traps; container fuzz quick 1,470 cases (1,176 clean_fail, 294
  timeout at 5 s cap, 0 traps); 36 accepted_invalid documented (4 signal ONTR edge, 10 FASTQ
  non-template/qual edge, 22 container info/raw_len edge). Earlier pre-fix runs: container fuzz
  18,608 mutations 0 traps; crafted FQZ1 attacks 555/555 clean_fail; FQZ1 payload fuzz
  1339/1339 clean_fail; FASTQ 3-block container fuzz 2449/2449 clean_fail; SKAL payload fuzz
  1339/1339 clean_fail; SKAL 13-block container fuzz 2447 mutations (2437 clean_fail, 10
  accepted_same, 0 traps); legacy SFST targeted attacks 147/147 clean_fail.
- Pre-integration fq-cm findings (7 traps + lossy round-trip in `tools/attack_fq_cm.py`) were
  against the separate `experiments/fq-cm/fq_cm` binary, not the integrated `src/fastq` codec;
  the integrated FQZ4 path passes conformance 12/12 and the red-team fuzz on the Wave 1
  build `2da1d505…` is complete: 0 traps on all codecs.

### 5.4 Conformance (`tools/conformance.sh`, historical leaderboard 2026-12-26T00:17Z)

- Signal: `integrated-signal` 56,071,340 B = 6.492 b/s, enc 62.7* / dec 61.3*, RSS 418.2 MB,
  9/9 PASS, rank 1; `sig-cm` 56,071,340 B; `sig-edge` 56,221,896 B; `sig-levels` 56,229,696 B;
  `sig-kalman` 56,266,923 B; `integrated-cli-signal-1t` 56,273,581 B (86.0/92.2, 37.1 MB);
  `integrated-cli-signal-4t` 56,273,581 B (153.0/235.9, 66.8 MB); `sig-dwell` 56,732,772 B;
  `integrated-cli-auto-4t` 56,818,260 B (322.0/884.6, 59.6 MB); `sig-fast` 56,854,897 B;
  `sig-speed` 57,364,252 B (220.9*/748.5*, 37.3 MB). All 9/9 PASS.
- FASTQ: `fq-cm` 81,940,054 B = 5.329 b/base, 4.0/3.3, 1.29 GB, 12/12 PASS, rank 1;
  `integrated-fastq` 81,940,062 B (FQZ4, 3.5*/3.4*, 1.44 GB, 12/12 PASS, rank 2); `fq-overlap`
  84,083,779 B (50.8/52.2, 1.35 GB); `fq-compete` 85,225,679 B (109.7/207.1, 1.26 GB);
  `fq-columnar` 86,179,820 B (171.2*/365.6*, 548.0 MB); `integrated-cli-auto-4t` 87,700,166 B
  (279.8/646.3, 58.8 MB); `integrated-cli-fastq-1t` 87,700,166 B (158.7/374.8, 26.9 MB);
  `integrated-cli-fastq-4t` 87,700,166 B (263.3/615.6, 58.9 MB); `fq-dict` 90,563,210 B
  (47.5*/55.7*, 1.02 GB). All 12/12 PASS. No failures.

### 5.5 Bench

- `tools/bench.py` + `bench.sh`; all 7 baselines verified MATCH (VBZ 59,830,803; zstd-1
  117,798,039; zstd-3 113,685,781; zstd-19 98,851,859; zstd-22 96,890,094; gzip-9 111,431,629;
  columnar-zstd-19 94,117,881); selftest 14/14. Leaderboard `tools/leaderboard.md`; final codec
  rows in `docs/BENCHMARKS.md`.
- Specialized baselines (2026-12-26, all PASS SHA-256, independently re-verified): FLAC 1.5.0
  -8 59,259,707 B (6.8610 b/s, 0.95% below VBZ); zstd 1.6.0 -19 72,118,275 B; zstd --ultra -22
  71,042,005 B; BGZF 84,730,503 B (signal) / 101,482,702 B (FASTQ); gzip -9 85,876,641 B
  (signal); SPRING arm64 85,078,528 B (5.5330 b/base, strongest FASTQ baseline); CoLoRd 1.2.1
  -q org -p memory 90,024,198 B (4T) / 90,024,196 B (8T) (5.8546 b/base). BAM/CRAM baselines
  and ONTZ BAMZ results are in §1.5 / §10 (Wave 2). Handoff:
  `docs/benchmarks/specialized_baselines.md`.

### 5.6 Verification (`verification.md`)

- `experiments/verify` 40/40; root `tests/verify_container_tests.blood` 26/26; `verify.spec`
  model proved 1511 states; root tests now 129/129 (with signal/FASTQ/levels/speed/ovl suites,
  the SFSH/SLVL/SDW1 regression tests, and `tests/fastq_cm_tests.blood` 6 FQZ4 hardening
  regression tests).

### 5.7 Cross-compile

- `tools/build_linux.sh`: `blood build --target x86_64-unknown-linux-musl --emit ir` + `zig cc
  -target x86_64-linux-musl -static`; vendored zstd 1.5.7 amalgamation in `third_party/zstd/`;
  final tree `make linux` → `build/ontzip-linux` 3,661,264 B static x86-64 ELF stripped, sha256
  `494792f83b42d84d3a7c645f08ea9887f8dd496a3d4b06fb54038181544a034c` (BLOOD_CPU=x86-64-v3),
  no `INTERP`/`NEEDED`, no undefined `ZSTD_*`. Runtime execution on x86-64 Linux unverified
  locally (no qemu/Docker).

### 5.8 POD5

- C11 POD5 reader + VBZ + ONTR writer in `src/ffi/pod5_reader.{c,h}`, `src/pod5/pod5.blood`,
  `tests/pod5_tests.blood` (7/7), `tools/pod5_reader.c`. `pod5-to-ontr --stride 4` byte-exact vs
  `corpora/signal_subset.ontr` (242 reads, 69,097,518 samples, 138,208,120 B). VBZ subset
  59,830,803 B = 0.8659 B/sample = 6.927 bits/sample; full file 244,780,185 B = 0.8657 B/sample.
  ONTR metadata 54 B (16 + 38), not 50.

## 6. Report index

Reports in `docs/reports/` (20 thread reports + verification):

| Report | Thread | Topic |
|---|---|---|
| `experiment.md` | spine | container, CLI, streaming, hardware CRC32C, final gate |
| `experiment.md` | Signal A | Kalman + context rANS (SKAL) |
| `experiment.md` | Signal B | dwell segmentation (SDW1) |
| `experiment.md` | Signal C | context mixing / bitplane / LPC → SCM1 |
| `experiment.md` | Signal D | fast Golomb-Rice + rANS + floor |
| `experiment.md` | FASTQ A | columnar + rANS (FQZ1) |
| `experiment.md` | FASTQ B | competing columnar (FQZ2) + floor |
| `experiment.md` | FASTQ C | entropy floor + dictionary |
| `experiment.md` | FASTQ D | quality context mixing + adaptive arithmetic + high-order sequence → FQZ4 (cm) |
| `experiment.md` | POD5 | C reader + VBZ + ONTR |
| `experiment.md` | cross-compile | static Linux build |
| `experiment.md` | bench | harness + leaderboard |
| `experiment.md` | Signal E | levels (SLVL) |
| `experiment.md` | docs | this document set |
| `experiment.md` | perf | profiling, SIMD, parallel decode |
| `experiment.md` | red team | corruption/fuzz, fixes |
| `experiment.md` | Signal F | edge mask / jump delta / MAD / LPC / bitplane → SEDG |
| `experiment.md` | Signal G | noise-floor attack |
| `experiment.md` | FASTQ E | overlap + homopolymer → FQZ3 |
| `experiment.md` | Signal H | fast decode architecture → SFSH |
| `verification.md` | verification | property/model tests |

FASTQ D report (`experiment.md`, 2026-12-26 03:07 UTC) documents the FQZ4
(cm) integration; the bench report (`experiment.md`, 03:53 UTC) documents
the specialized baselines and FQZ4 16M/32M/64M rows.

## 7. Reproducibility

```sh
export PATH="$HOME/.blood/bin:$PATH"
cd ~/ontzip
blood check && blood lint && blood test && blood build -o build/ontzip
./build/ontzip selftest
# signal
./build/ontzip bench --codec signal --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal --block-size 32M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal --block-size 64M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec auto --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal-speed --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip enc --codec signal --block-size 8M --threads 4 corpora/signal_subset.ontr /tmp/sig8.ontz
./build/ontzip info /tmp/sig8.ontz
./build/ontzip dec --threads 4 /tmp/sig8.ontz - | shasum -a 256
# fastq (8M FQZ1; 16M/32M/64M FQZ4 (cm) — slow, ~75 s+ per encode)
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 8M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 16M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 32M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 64M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip enc --codec fastq --block-size 8M --threads 4 - /tmp/fq8.ontz
./build/ontzip dec --threads 4 /tmp/fq8.ontz - | shasum -a 256
# specialized baselines (see docs/benchmarks/specialized_baselines.md)
tools/bench.sh run --corpus signal_raw --threads 1 --category specialized
tools/bench.sh stream --corpus fastq --category specialized
# conformance + cross-compile
tools/conformance.sh --all
make linux && shasum -a 256 build/ontzip-linux   # 3,661,264 B, 494792f8…
# experiments
experiments/sig-fast/bench/sigfast corpora/signal_subset.ontr both
experiments/sig-edge/bench/sigedge bench corpora/signal_subset.ontr
experiments/sig-cm/bench corpora/signal_subset.ontr static
experiments/sig-speed/bench/sigspd bench corpora/signal_subset.ontr both
gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-columnar/bench/fq-columnar bench -
gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-compete/fqcompete bench -
gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-overlap/bench/fq-overlap bench -
gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-cm/fq_cm encode | experiments/fq-cm/fq_cm decode | shasum -a 256
```

## 8. Final verdict

- **Signal**: SF v3 6.09998 bits/sample on plasmid (498,773,529 B, -9.97% vs VBZ, -9.90% vs
  FLAC -8) and SF ss_128 6.4454 on ONTR (55,669,815 B, -6.95% vs VBZ, -6.06% vs FLAC -8);
  current max-mode **SCM3** 64M 56,092,001 B = 6.4942 bits/sample = 6.25% below VBZ = 5.35%
  below FLAC 1.5.0 `-8` (59,259,707 B = 6.8610 bits/sample, strongest specialized signal
  baseline), 32M 56,143,543 B, 8M 56,307,718 B (SCM1 56,071,332 B = 6.4918 bits/sample was the
  pre-SCM3 value and is historical/decode-only); SEDG 8M container 56,273,581 B = 6.5152
  bits/sample = 5.95% below VBZ / 5.04% below FLAC -8; default auto/dwell 56,818,260 B = 6.5783
  bits/sample = 5.04% below VBZ / 4.1% below FLAC -8; `signal-speed` 57,364,988 B = 6.6420
  bits/sample at 602–704 MB/s 1T / 2.64–2.92 GB/s 8T at 2 MiB blocks (streaming RSS 51.1–61.1
  MB). Phase 2 target < 45 MB / < 5.2 bits/sample is below the measured causal floor
  (free-side-info noise floor 5.11–5.17; paying sigma side info 5.4547 = 47.11 MB; best causal
  SF v3 6.09998 plasmid / 6.4454 ONTR; SCM1 6.4918 best non-neural).
- **FASTQ**: FQZ10 (`--codec fastq-nn`, FQZ9 magic/version) 76,417,107 B = 4.9697 bits/base = 22.70% below zstd -19 =
  20.41% below zstd -22 = 30.81% below gzip -9 = 9.37% below SPRING, meeting the Phase 2 < 80 MB
  target; current FQZ4 v2 64M 85,626,905 B; historical FQZ4 v1 (cm) 81,940,062 B = 5.3289
  bits/base = 17.11% below zstd -19 = 3.7% below SPRING (3.3–4.0 MB/s, 1.29–1.44 GB RSS;
  decode-only); FQZ3 single-block 84,083,787 B = 5.468 bits/base = 14.9% below zstd -19
  (fallback/decode); default 8M FQZ1 87,700,166 B = 5.703 bits/base = 11.3% below zstd -19 at
  308–375 MB/s 1T (clean harness 424.1) / 578–646 MB/s 4T (clean harness 785.4), +3.1% vs
  SPRING. Phase 2 target < 80 MB is met by FQZ9 (77.10 MB); FQZ4 v1's causal floor was
  ~82.0–82.14 MB (81.94 MB, 1.94 MB above 80 MB).
- **Container / speed / portability**: ONTZ v1 with hardware CRC32C (14.1 GB/s), perf patch
  (8T 2 MiB 2.92 GB/s devnull at 52.6–61.1 MB, 2.64 GB/s pipe at 51.1–60.9 MB; 1T 704/658 MB/s),
  streaming ≤ 64.1 MB (61.1 MiB) on measured configurations, 129/129 tests (Wave 1), selftest
  9/9, 0 lint findings, conformance all PASS, static Linux binary 3,661,264 B (sha256
  `494792f8…`, Wave 3), workspace 516 MB + tools 9.2 MB = ~525 MB (Wave 1). Current Wave 5G
  build on `b2feaf3`: `build/ontzip` 10,143,027 B sha256 `2ed84946…`, `build/ontzip-linux`
  10,252,136 B sha256 `4232ddd2…`, `blood test` 263/263, `selftest` 34/34, legacy conformance
  48/48, workspace 6.0 GB (budget 24 GB / keep ≤ 23 GB).
- **Hardening / red team**: all previously reported traps fixed and verified on the Wave 1 build
  `2da1d505…` — 3 signal codecs (SFSH rANS, SLVL, SDW1), 4 FQZ4 (cm) trap classes, and the `--codec auto`
  ONTR false positive (auto fallback to generic DELTA/STORE); regression tests added; case suite
  627 checks 0 traps; payload fuzz all codecs 0 traps; container fuzz quick 1,470 cases 0 traps;
  36 accepted_invalid documented.

## 9. Wave 2 experiments (baselines, rejected ideas, add-on comparisons)

Wave 2 baseline tables are in §1.5; full raw data in `experiments/bench/results.json` and
`docs/benchmarks/wave2_baselines.md`. Summary of findings and rejected approaches:

- **Strongest lossless baselines by corpus**: FASTQ zymo — CoLoRd 183,765,606 B (4.6275 b/base,
  3.87x); FASTQ 16S — CoLoRd 310,677,652 B (4.8487 b/base, 3.35x); aligned BAM — CRAM v3.1 L9
  109,816,467 B tumor / 48,047,252 B normal / 53,724,957 B demo (47.1% / 46.6% / 23.2% smaller
  than the distributed BAMs); POD5 signal — FLAC -8 553,602,435 B plasmid / 242,558,776 B chrom
  (0.07% / 0.91% smaller than VBZ 553,997,927 / 244,780,185 B).
- **SPRING on zymo — rejected as a lossless baseline**: decode exits 0 but 38,118/200,000 headers
  differ (`hac@v4.2.0` → `hac2v4.2.0`/`hac4v4.2.0`/`hac0v4.2.0`; all zymo headers contain an
  internal `@`), decoded 711,755,334 vs 711,760,223 B, SHA-256 `3f8df98b…` vs `4fb5bda6…`;
  sequence/`+`/quality byte-identical. Root cause: SPRING ID compression with variable token
  counts across UUID hex runs. `-l` is required (default rejects reads > MAX_READ_LEN; zymo max
  4,963 bp). 16S headers have no internal `@` (0/334,571) and SPRING passes there (348,765,696 B).
- **`samtools view -l 9` — rejected**: `-l` is a library filter, not a compression level; use
  `-O bam,level=9` (197,811,852 / 85,915,615 / 66,487,515 B) and `-O cram,version=3.1,level=9`
  (109,816,467 / 48,047,252 / 53,724,957 B).
- **zstd without `--ultra` — rejected**: zstd clamps level 22 to 19 without `--ultra`; canonical
  Wave 2 bytes use `zstd --ultra -22 -T1` (16S 357,919,190 B; plasmid raw int16 608,477,607 B;
  chrom raw int16 288,690,528 B; zymo 209,193,546 B).
- **Parquet+zstd — rejected as a replacement for domain codecs**: generic columnar container
  (dictionary/RLE/delta + zstd) with no read/quality/signal model. **pyarrow's default zstd level
  is 1, not 3** (verified: default == explicit L1). On `gm24631_271.fastq.gz` `name/seq/qual`:
  zstd default L1 114,635,137 B (7.4552 b/base), explicit L3 108,567,322 B (7.0606 b/base),
  zstd L19 94,730,482 B (6.1607 b/base, 176–181 s write) — L19 is 18.6% larger than ONTZ FQZ9
  (77,103,847 B), 9.6% larger than FQZ4 v2 64M (85,626,905 B) and 7.4% larger than FQZ1 8M
  (87,700,166 B). On `demo_tumor.bam` SAM columns:
  zstd default L1 176,376,081 B (6.2853 b/base), explicit L3 156,880,220 B (5.5905 b/base; R4
  tuned 156,851,031 B), zstd L19 130,075,867 B (4.6354 b/base, 312 s write; R4 130,076,336 B) —
  L19 is 18.4% larger than CRAM v3.1 L9 (109,816,467 B), 15.6% larger than current BAMZ v1
  `--ref` (109,754,801 B), 28.1% larger than BAMZ v4 (93,540,363 B), 21.5% larger than the
  historical Wave 2 range-coded BAMZ (107,038,839 B), and 37.3% smaller than the original BAM
  (207,601,904 B). Both round-trip
  SHA-256 match. R4 also measured L9 157,763,144 B (non-monotonic: larger than L3), snappy
  318,240,290 B, split meta 13,069,065 B + seq+qual 117,007,619 B.
- **VCF — not comparable to lossless formats**: lossy variant summary (only differences from
  `chr20.fna`; no read sequences/qualities/signal). Generated from `demo_tumor.bam` with a
  majority-allele caller on `samtools mpileup -B -Q 13 -q 0` (3,055,824 pileup positions, 3,491
  SNPs, 0 indels): raw 221,489 B, gzip -9 28,879 B (66.18 bits/variant), BGZF 26,344 B (60.37
  bits/variant) — 7,881x smaller than the original BAM / 4,169x smaller than CRAM v3.1 L9 only
  because it discards all read-level data. `bcftools` is not installed and samtools 1.25
  `mpileup` no longer emits VCF; BAQ-enabled mpileup was rejected for bounded effort (>10 min on
  224M bases; `-B` took 9.7 s, 53.2 MiB RSS). R4's real ONT VCF comparison: Sniffles2 SV VCF
  29,193,537 B BGZF → 14,152,349 B columnar v2 (-51.5%); happy small-variant VCF 105,660,000 B
  BGZF → 42,178,484 B columnar v2 (-60.1%); Parquet L19 18,428,434 / 82,777,424 B.
- **Measurement caveats**: wall times/MB/s were measured under shared-machine load (loadavg
  ~6–21); use CPU times in `results.json`. VBZ RSS is the Python process peak (numpy+pod5+mmap),
  not a native codec RSS.
- **Wave 2 codec tracks**: landed 2026-12-27 00:37–01:37 UTC — see §10 (BAMZ, SCM2, native POD5,
  `--ref` FASTQ, FQZ4 v2, neural signal, R4 VCF/Parquet); FQZ5 (A1) and E1 final report were
  still pending at 01:45 UTC.

## 10. Wave 2 codec experiments (2026-12-27)

### 10.1 Track C — BAMZ native BAM codec (`--codec bam`, optional `--ref`)

- Results: `--ref` 107,038,839 / 47,425,190 / 38,859,980 B on demo_tumor / demo_normal / demo
  (3.8144 / 3.9079 / 4.3525 bits/base; -2.88% / -1.62% / -27.95% vs CRAM v3.1; -2.53% / -1.29% /
  -27.67% vs CRAM v3.1 L9; 1.80–1.94x vs BGZF); no-ref 114,758,168 / 51,427,738 / 39,407,476 B
  (4.0895 / 4.2378 / 4.4138 bits/base; beats BGZF 1.75–1.81x; beats CRAM on demo -26.94%).
  Round-trip: SAM SHA-256 equal on all three in both modes; raw BAM `gzip -dc` SHA-256 equal.
  Decoded BAM is uncompressed BAM (382,070,490 B tumor), not byte-identical BGZF.
- Speed/RSS: `demo_tumor --ref` enc 4.70 s / 622 MB, dec 3.79 s / 517 MB; no-ref enc 15.25 s /
  929 MB, dec 2.22 s / 459 MB. `bench --codec bam` 1T/4T: tumor `--ref` 28.2/22.0 → 69.7/63.8
  MB/s; normal `--ref` 35.9/36.6 → 88.8/92.3 MB/s; demo `--ref` 32.0/38.6 → 100.4/137.2 MB/s.
- Design: columnar BAMZ sections (header, qname/flag/rname/pos/mapq/cigar/rnext/pnext/tlen/seq/
  qual/aux), reference-guided sequence/quality coding with `--ref`, rANS entropy coding, zstd for
  metadata; effective 32 MiB blocks by default (explicit `--block-size` honored); streaming
  reader accepts raw BAM or BGZF `.bam` (multi-member, stdin/stdout), validates BGZF member
  CRC/ISIZE and EOF marker, rejects trailing bytes after EOF.
- Rejected experiments: quality context model `prev` only 3.42303 bits/qual (96,055,757 B, +1.20
  MB vs chosen `prev2,prev` 3.38015 = 94,852,587 B); `p2b,prev` 3.39765 (+0.49 MB); limit 1024
  3.38195 (+50 KB); limit 16384 3.38166 (+42 KB). Block-size warmup: 4.7M bases/block (≈8 MiB)
  95,646,699 B (+794,112 B vs single block); 18.7M bases/block (≈32 MiB) 95,123,057 B (+270,470
  B) — chose 32 MiB default. No-ref sequence coding via zstd -19 on 4-bit packed sequence gives
  114.8 / 51.4 / 39.4 MB (beats BGZF but +4.13% / +6.68% vs CRAM on tumor/normal; ref mode is the
  CRAM-beating path). Raw BAM zstd -19 138,378,693 / 62,153,475 / 47,311,341 B; zstd --ultra -22
  135,545,861 / 61,229,060 / 46,580,460 B (1.20–1.29x larger than BAMZ --ref).
- Bugs fixed: BGZF EOF branch `cpos > 0` + `cbuf.clear()` caused a `bounds_check` trap in
  `Bytes.consume` (fixed with `cpos = 0`); `model_prob` convention; mismatch tree base offset;
  NAMES double-write; decoded base code validation; aux/names/raw length guards; `l_ref < 0`
  rejected. Tests: 13 new `tests/bam_tests.blood`; full suite 170/170; selftest 9/9; red-team bam
  group 97 ok / 32 clean_fail / 2 accepted_invalid / 0 traps; `fuzz_bam.py --quick` 2,075 file +
  493 payload mutations, 0 traps.

### 10.2 Track D2 — SCM2 signal codec (`--codec signal-scm2` / `--signal-mode scm2`)

- Results: integrated-signal 56,055,846 B = 6.490 b/s (-0.028% vs SCM1 56,071,332 B; -6.31% vs
  VBZ 59,830,803 B), dec 217.3 MB/s 1T (3.6x SCM1 60.9 MB/s), RSS 415.0 MB; CLI 64M 56,092,001 B
  = 6.494 b/s (dec 183.6 MB/s streaming, RSS 208.3 MB); bench 64M 4T 56,092,001 B dec 373.3 MB/s
  (1T 192.5), 32M 56,171,698 B dec 530.2 MB/s, 8M 56,559,437 B dec 469.5 MB/s; plasmid_subset
  116,799,932 B = 6.395 b/s (dec 218 MB/s 1T).
- Design: 1080 contexts (agb×lvb×pab×pv×s2c), 144-symbol sign/magnitude alphabet, 13-bit rANS
  (TOT=8192), 2^20-sample chunks, 16 predictor configs selected per read, per-block delta-coded
  table (~34 KB), 4-lane SIMD predictor/context + branchless renorm; integrated for blocks ≥ 24
  MiB, `--codec signal-scm2` defaults to 64M.
- Rejected: pab as sum of 4 compares (decode failed `scm2 bad stream`, suspected codegen/regalloc
  issue); 4-byte rANS renorm load (152.3 vs 154.2 MB/s, no gain); moving end-check values (no
  gain); LUT shift-3 1024-entry clut (unrolled scan handles only 4 nxt jumps); TOT=4096 (+10.8 KB
  net); adaptive binary coding of extra bits (~8.2 KB saved but slow); 8M/32M default blocks
  (6.548 / 6.5035 b/s vs 6.494 at 64M due to per-block table).

### 10.3 Track D1 — native `.pod5` end-to-end (`--codec pod5`, auto-detected)

- Results: `plasmid_556.pod5` 556,222,416 → 514,970,977 B (6.298 b/s; -7.04% vs VBZ 553,997,927,
  -6.98% vs FLAC -8 553,602,435); `chrom_acc_576.pod5` 245,311,232 → 230,234,889 B (6.514 b/s;
  -5.94% vs VBZ 244,780,185, -5.08% vs FLAC -8 242,558,776); byte-identical SHA-256 round-trip,
  preserving POD5 skeleton, Arrow IPC tables, read UUIDs, calibration/run metadata and footer.
- Container: ONTZ file header codec = SIGNAL (1), flags = FLAG_INDEX; block 0 `P5MD` (32-byte
  header + skeleton + n_blobs × 20-byte entries `{orig_offset, orig_len, samples, kind, fallback}`),
  `P5SG` signal blocks (8-byte header + SCM1/SEDG-compressed ONTR payload; decode re-VBZ-compresses
  each row with libzstd 1.5.7 and splices blobs at original offsets), `P5FB` fallback blocks
  (24-byte header + original blob bytes, 2 MiB chunks) when level-1 VBZ recompression does not
  reproduce the original blob byte-for-byte. Large-skeleton fix raises header `block_size` to
  cover `P5MD`, any single ONTR record and 2 MiB fallback chunk (capped at 64 MiB).
- CLI: `enc --codec pod5` / `--codec auto`, `dec` auto-detects `P5MD`, stdin/stdout, `info`
  (`codec: pod5 (1)`, `pod5: yes`), `bench --codec pod5` / `auto`. Tests: 5 new
  `tests/pod5_tests.blood`; fixtures `tiny_vbz.pod5`, `tiny_uncompressed.pod5`,
  `tiny_fallback.pod5`; full suite 170/170; selftest 9/9.

### 10.4 Track A2 — reference-guided FASTQ (`--codec fastq --ref <ref.fa>`, FQZR payload)

- Results: demo_tumor 480,143,295 → 117,395,892 B (4.090x, 4.2408 b/base, seq 0.3905 b/base,
  enc 119.0 / dec 1311.2 MB/s 4T, RSS 2699.3 MB); demo_normal 205,247,791 → 51,050,705 B (4.020x,
  4.3108 b/base, seq 0.3665); demo 132,838,968 → 40,190,961 B (3.305x, 5.3093 b/base); gm24631
  246,637,171 → 87,195,811 B (2.829x, 5.6706 b/base). SHA-256 round-trip verified (demo_tumor
  `516dd4e9…`, demo_normal `032991fd…`).
- Design: FASTA loader (uppercase, strip whitespace, reject empty/no-header/bad FASTA, hash =
  XXH64(seq) mixed with contig lengths), open-addressing minimizer index (K=15, W=16, canonical
  2-bit k-mer, 2x load factor), diagonal-bucket read mapper (1024 buckets, bounded probe, ±64
  tolerance, forward/reverse extension), greedy edit-script builder (Rice(k=6) match runs, 2-bit
  sub/ins/del ops, 4..64 bp wide indel resync, bounded iterations, rejects random indels), FQZR
  payload (68-byte header + ref name + zstd-9 header section + sequence section + FQZ1 quality
  coder); per-read mapped threshold 1.9 bits/base; non-ACGT/lowercase reads raw fallback;
  malformed FASTQ falls back to FQZ1.
- Baselines on same extracted FASTQ: demo_tumor FQZ1 8M 184,644,291 B (6.670 b/b), FQZ3 64M
  166,750,426 B (6.024 b/b), zstd -22 130,571,750 B (4.717 b/b); demo_normal FQZ1 80,173,964 B
  (6.770 b/b), FQZ3 76,503,301 B (6.460 b/b), zstd -22 58,193,346 B (4.914 b/b).
- Bugs fixed: unbounded open-addressing probe loop hang (>60 s) on reads with >1024 distinct
  buckets (bounded probe loop, bounded `build_ops` iterations, reject random indels); trailing-op
  bug; `looks_like_fastq` no-final-newline/zero-length-seq; empty input with `--codec auto --ref`
  treated as FASTQ. Tests: 12/12 `tests/fastq_ref_tests.blood`; `fuzz_ref.py` 0 traps.

### 10.5 Track B — FQZ4 v2 (static two-pass rANS, same `FQZ4` magic, version byte 2; v1 decode kept)

- Results: gm24631 single-block 84,033,924 B = 5.4650 b/base (-1.23% vs SPRING 85,078,528;
  +2.55% vs FQZ4 v1 81,940,062; enc 28.2 / dec 99.0 MB/s = 29x v1; RSS 650.0 MB); zymo
  single-block 173,646,091 B = 4.373 b/base (-5.51% vs CoLoRd 183,765,606; enc 33.7 / dec 93.3
  MB/s; RSS 1.92 GB); CLI 32M 1T gm 86,705,712 B (5.639 b/b, enc 29.8 / dec 102.1 MB/s, RSS
  243.4 MB), zymo 185,447,570 B (4.670 b/b, enc 24.9 / dec 92.2 MB/s, RSS 161.0 MB).
- Design: 4-way interleaved chunks, fingerprint match model (16-mer hash, 32-bit verification,
  delayed write, ring buffer), hierarchical pruned order-7..10 sequence tables (order-10 only for
  blocks ≥ 64M bases, adaptive sampling), hierarchical quality tables (B2=(prev1,base,hp7) → d2 →
  prev_base → qrp4 → next_base, M=4096, packed cums), direct writes into output slice; v1 decode
  path kept.
- Rejected: order-11 tables (memory/time); adaptive logistic mixing (decode too slow, v1
  problem); quality M=8192 (small gain, more memory); table delta coding (tables near entropy);
  2-way ILP (qual decode 2202 vs ~1270 ms); match table bits 18–22 (slower decode; bits 17
  chosen); window 4M for zymo (loses 125 KB); order-8 (seq 27.87 vs 27.33 MB); quality threshold
  448 (+500 B) / 320 (+5.5 KB); PGO build (enc 7.28 s / dec 2.46 s on gm, not used in root build).
  Order-10 cap for blocks < 64M bases applied: gm_32m seq 4,182,114 → 3,981,127 B (-201 KB),
  zymo_32m 1,302,248 → 1,153,874 B (-148 KB), gm_8m 1,125,752 → 1,076,473 B (-49 KB); CLI 32M gm
  RSS 264.4 → 243.4 MB.

### 10.6 Track R2 — learned/neural signal model (experiment, `experiments/sig-neural/`, not integrated)

- Results: `signal_subset.ontr` 55,737,508 B = 6.4532 b/s (-0.595% vs SCM1, -6.84% vs VBZ,
  -5.94% vs FLAC -8, -21.54% vs zstd -22); `plasmid_556.pod5` trained 520,958,279 B = 6.3713 b/s
  (+0.468% vs SCM1 518,532,129 B = 6.3407 b/s), zero-shot 523,442,256 B = 6.4017 b/s (+0.947%).
  Speed 20.95/18.53 MB/s 8T; RSS 319 MiB; model 19,252 B (MLP 52→48→48→72 int8, NEON SDOT,
  LZMA-style range coder TOT=16384, 72 symbols, per-read independent encode/decode across 8
  pthreads).
- Honest finding: the 5.1693 b/s free-side-info floor is non-causal; the causal entropy rate is
  ~6.4 b/s; the learned model captures only ~0.039 b/s beyond SCM1; < 5.8 b/s target not reached.
- Rejected: GSF jump-process filter (6.83–6.85 b/s); GRU 48 hidden on 12 features (6.51 b/s);
  explicit two-pass segmentation with transmitted dwell lengths+levels (6.74–7.03 b/s);
  step-mask-only side info (6.74–6.92 b/s); adaptive AR(1)/AR(4)/per-read AR/LMS (6.486–6.957
  b/s); per-read temperature/group-bias adaptation and hybrid MLP+static-table mixing (<0.001
  b/s); MDN K=6 64×64 (val NLL 6.3991 vs categorical 6.3997); 144-symbol vs 72-symbol (similar,
  72 slightly better); 85-feature 128×128 (only 0.0023 b/s better); 48×48 vs 64×64 (0.0026 b/s
  worse); all-read training (11 GB feature file, killed on disk thrashing); plasmid reads 0-10
  model (overfit, val CE 5.0277, total 6.6166).

### 10.7 Track R4 — VCF + Parquet comparison

- Parquet is a generic columnar container (lossless over the table, no genomic model); VCF is a
  lossy variant summary (compare only at VCF level). On `demo_tumor.bam`, Parquet zstd L19 tuned
  130,076,336 B (4.6354 b/base) is 37.3% smaller than the distributed BAM, 34.2% smaller than
  BGZF L9, but 18.5% larger than CRAM v3.1 L9 (109,816,412 B) and 21.5% larger than ONTZ BAMZ
  `--ref` (107,038,839 B); Parquet L3 tuned 156,851,031 B (5.5895 b/base, 2.42 s), L9 157,763,144
  B (non-monotonic), snappy 318,240,290 B; split meta 13,069,065 B + seq+qual 117,007,619 B.
  Per-column L19: seq 7,440,569 B (0.265 b/base, overlapping-read artifact), qual 109,554,455 B
  (3.904 b/base, 84% of file), aux 10,354,930 B, cigar 2,384,067 B.
- FASTQ subset (gm24631 first 1,506 reads, 99,951,050 raw B, 49,856,930 bases): Parquet L3
  43,949,754 B (7.052 b/base), L9 41,278,289 B, L19 38,777,876 B (6.222 b/base, 42.05 s), L19
  4 MB pages 38,564,645 B, snappy 67,654,759 B; gzip -9 45,032,944 B; bgzip -l 9 41,017,822 B;
  zstd -19 40,008,721 B; zstd -22 39,455,719 B; ONTZ FQZ4 64M 34,759,096 B (5.577 b/base, 3.94
  s), FQZ1 35,518,405 B (5.699 b/base, 0.33 s).
- Real ONT VCFs: Sniffles2 SV VCF (18,751 records, 385,321,231 raw B): BGZF 29,193,537 B, bgzip
  -l 9 27,029,156 B, gzip -9 23,740,691 B, zstd -19 16,852,949 B, Parquet L3 21,322,368 B, L19
  18,428,434 B, columnar v2 prototype 14,152,349 B (6,038 bits/record, -51.5% vs BGZF); happy
  small-variant VCF (6,064,664 records, 1,198,241,194 raw B): BGZF 105,660,000 B, gzip -9
  95,314,213 B, zstd -19 68,618,554 B, Parquet L3 102,066,969 B, L9 82,777,424 B, snappy
  183,056,187 B, columnar v2 prototype 42,178,484 B (55.6 bits/record, -60.1% vs BGZF).
- Rejected: Parquet as a domain-codec replacement (loses on sequence/quality; slow at L19);
  VCF compared against lossless raw-read/signal formats (lossy summary, ~8,000x smaller only
  because it discards reads); columnar VCF prototype v1 (17,524,801 B SV / 54,445,148 B happy,
  larger and slower than v2).

### 10.8 Pending at 02:05 UTC (folded in §11)

- Track A1 FQZ5 (high-coverage overlap/consensus FASTQ codec) and Track E1 final conformance/
  red-team report had not landed in `reports/` at 02:05 UTC; both landed later and are folded
  into §11 and `docs/BENCHMARKS.md`.

### 10.9 Track R5 — native VCF codec (`--codec vcf`, VCF1/VCFR) + Parquet mode

> Superseded by VCF2 in Wave 2A (§12.1): 21,191,237 B at 32 MiB, -26.25% vs VCF1; Wave 2G1
> VCF3 is 21,033,368 B (Wave 6C VCF4 is 20,601,834 B). The VCF1 table below is historical.

- Corpus `corpora/wave2/giab_hg001_happy.vcf.gz`: 102,304,634 B BGZF; 1,160,380,574 B raw;
  5,856,769 records; 212 header lines (18,115 B); 22 chroms; 2 samples (TRUTH+QUERY); 7 FORMAT
  fields; INFO BS+Regions; raw SHA-256 `de5edef1693fb800cd87286d5a2b36cabc8eaf3e3a6319be2d01566f08a428db`.
- Native VCF codec (CODEC_VCF=6, `src/vcf/{rans,codec,stream}.blood`): VCF1 columnar adaptive
  range coder (CHROM same-bit/dict, POS delta bucket+extra bits, ID/QUAL/FILTER dicts, REF/ALT
  SNP class + pair dict + prefix/suffix + base tree with escape, INFO pattern dict + BS
  position-delta + Regions dict + generic dict, FORMAT pattern dict, per-sample GT dict
  (prev/prev2 context), BK/BD/QQ canonical cents hi/lo tree, BI/BVT/BLT derived from REF/ALT/GT
  with exception dicts, generic dict; header zstd-19; trailing-newline flag; 32-bit length
  fields; VCFR zstd fallback for irregular input).
- Results: **28,733,704 B** (35 blocks, 39.248 bits/variant, 40.388x raw, 3.560x BGZF; -71.9% vs
  BGZF 102,304,634, -68.2% vs bgzip -l 9 90,302,885, -68.8% vs gzip -9 92,187,037, -56.8% vs
  zstd -19 66,491,739, -55.3% vs zstd --ultra -22 64,257,056, -71.0% vs Parquet L3 99,167,680,
  -56.8% vs Parquet L19 66,491,104). 4T enc 2.23 s (520.3 MB/s, 222.4 MB RSS) / dec 2.00 s
  (580.2 MB/s, 153.1 MB); 1T enc 7.05 s (164.6 MB/s, 141.6 MB) / dec 5.81 s (199.7 MB/s,
  39.9 MB); bench 4T enc 472.5 / dec 483.5 MB/s, peak RSS 1,231.9 MB, round_trip OK. Decode
  SHA-256 matches raw; auto-detect on `.vcf.gz` and raw `.vcf` byte-identical containers.
- E1 conformance (01:49 build): PASS `integrated-cli-vcf-4t` 28,733,103 B (39.248 bits/record,
  264.9 MB/s enc, 268.9 MB/s dec, 234.0 MB RSS, edges 19/19 incl. long_info_100k, long_id_70k,
  long_sample_70k, BGZF-wrapped/truncated/corrupt). Long-field ≥ 65,536 B bug fixed (16-bit raw
  lengths in `StrModel`/`enc_len_tree` → 32-bit; 11 long-field cases round-trip; GIAB size
  +2,630 B, SHA-256 unchanged). Fuzz hardening: 35 repro files (32 traps + 3 timeouts) fixed
  (VCF1 header ≥ 20 payload bytes, POS bucket ≤ 64, `dec_bases` symbol ≤ 4, `RangeDec` byte
  budget = raw_len, counts bounded by raw_len/remaining output, output-overrun checks);
  `fuzz_codec_payloads.py --codec vcf` 1,269 cases → 1,269 clean_fail, 0 traps, 0 timeouts.
- Parquet mode: generic lossless container on `.parquet` = byte-identical STORE wrapper
  (+816…+1,264 B; zstd -19 on the `.parquet` file 0.02–0.34% smaller — not a generic
  compressor). Table mode (`tools/parquet_ontz.py` + `src/table/` PQTZ + `ontzip table
  enc|dec`): FASTQ-shaped tables → FQZ4 single-block (gm24631 84,034,209 B archive / 84,033,981
  B core = 5.465 b/base, -11.3% vs Parquet L19 95,928,032 tuned / 94,730,381 default rg1, -22.6%
  vs tuned L3 108,640,898; current tree FQZ4 v2 84,033,974 B; Wave 1 FQZ4 v1 81,940,062 B =
  -13.5% vs Parquet L19); PQTZ columnar 85,824,761 B (-9.4%); SAM-shaped tables → BAMZ no-ref
  117,063,668 B archive / 117,063,008 B core (4.090 b/base; -10.0% vs Parquet L19 130,076,336),
  BAMZ `--ref chr20.fna` 109,755,205 B archive / 109,754,545 B core (3.815 b/base; -15.6% vs
  Parquet L19; -0.06% vs CRAM v3.1 L9), PQTZ no-ref 114,114,912 B (4.067 b/base; -12.3% vs
  Parquet L19; best reference-free). Table equality + canonical hash match; E1 table conformance
  PASS on `happy_200k.pqt0` (46,308,825 B → 2,679,370 B, 17.28x, 107.175 bits/row, 8.5 MB/s enc,
  74.7 MB/s dec, 246.2 MB RSS, edges 11/11).

### 10.10 Track R1 — joint run-level archive (experiment, rejected)

- Data: `plasmid_556.pod5` (208 reads, 654,130,945 samples) + matched S3 `plasmid_2025.04` hac
  basecalls assembled into `corpora/wave2/plasmid_basecalls.fastq` (203 records, 15,383,355 B,
  7,672,494 bases, SHA-256 `bc957505…`; 5 pod5 UUIDs missing). Critical finding: matched
  basecalls are far shorter than the pod5 reads (median ~14 kb vs ~250 kb expected; only one
  read has a full-length ratio 12.285; others 29–394,000) because the pod5 reads are ultra-long
  chimeric reads and Dorado read-splitting gave subreads new UUIDs; basecalls do not align to
  the signal at base level (single-read held-out k-mer R² −0.0098; across-read first-4k R²
  0.1471, empirical residual entropy gain 0.0094 b/sample = 0.77 MB extrapolated; full-prefix
  R² 0.0527, empirical gain 0.0309 b/sample = 2.52 MB extrapolated; base identity/GC correlation
  with chunk means ~0 at all lags/orientations; shift search ±3,000 bases and sample-offset
  search found no alignment; wide-band EM DP alignment drifts ≤ 5 steps).
- Quality conditioned on signal features (all 7,672,494 bases): H(Q) 4.2806 b/base; H(Q|prevQ)
  2.6452; MI(Q; base) 0.0361; MI(Q; runlen) 0.0291; MI(Q; signal chunk mean q8) 0.0588;
  H(Q|prevQ, cmean) 2.6390 → gain 0.00623 b/base = 5,976 B total (negligible).
- Separate codec baselines on the exact pair: signal — native pod5 514,970,977 B (6.2981 b/s),
  VBZ 553,997,927, FLAC -8 553,602,435, zstd -22 608,477,607; SCM1 8M/64M nominal
  512,189,761 / 514,868,147 B **FAIL decode** (unverified, R1 harness bug). Basecalls
  (`plasmid_basecalls.fastq`) — FQZ4 prototype 3,350,809 B (3.4938 b/base), SPRING 3,636,224 B
  (3.7914), FQZ1 16M 3,658,610 B (3.8148), zstd -19 4,103,445 B (4.2786), gzip -9 4,542,395 B
  (4.7363); CoLoRd segfault (exit 139, 0-byte output).
- Verdict: best separate sum 518,321,786 B (native pod5 + FQZ4) vs 10% target 466,489,607 B;
  empirical cross-layer gain ≤ 2.53 MB (0.49%), joint projection 515.79 MB — still 49.3 MB above
  target. Even zero-cost basecalls would need signal ≤ 5.705 b/s (9.4% below native pod5 6.298
  b/s). Rejected: joint archive does not beat the best separate codecs on this pair.

## 11. Wave 3 experiments (2026-12-27)

### 11.1 Track W3-S1 — SCM3 + native pod5 SCM3 + GPU-trained signal model

- **SCM3** (`src/signal/scm3.blood`; `--codec signal-scm3` / `--signal-mode scm3`; magic `SCM3`):
  SCM2 predictor/config selection + 13-bit rANS + 4-lane SIMD decode with per-block selectable
  context granularity (modes 0=1080 SCM2 exact, 1=360, 2=240, 3=120, 4=540, 5=600; header byte
  33 = ctx_mode). Encoder aggregates 1080 counts into each mode, estimates stream bits + table
  bytes, picks the minimum, then collects exact counts in the chosen mode; table coder
  `chain_ref(c, mode)` is mode-aware.
- **Native pod5 SCM3**: `--codec pod5` routes P5SG blocks to SCM3; container concatenates all
  signal rows of a read into one ONTR record (164 → 86 signal blocks on plasmid), skips fallback
  rows from the signal stream (stored only in P5FB and emitted from there on decode), decodes
  with `min(threads,3)` inflight when the header block size is large.
- Results: `plasmid_556.pod5` **511,722,541 B = 6.2583 b/s** (91 blocks: 5 store + 86 signal;
  modes {1:24, 4:41, 5:14, 3:5, 0:2}; streams 508,538,591 + tables 1,891,818 + meta/desc 24,983
  + P5SG 688 + store 1,260,589 [P5MD 169,523 + 4 P5FB blobs 1,090,970] + container overhead
  ~5,872); -7.63% vs VBZ 553,997,927, -7.56% vs FLAC -8 553,602,435, -0.63% vs SEDG 8M
  514,970,977, -0.90% vs SCM2 8M 516,380,659, -0.93% vs SCM2 64M 516,513,417; enc 4T 18.86 s /
  925 MB RSS, dec 4T 4.54 s / 329 MB, dec 1T 10.80 s / 248 MB; SHA-256 `342d303b…` matches.
  SCM3 ONTR FIFO 8M (same signal, no container): 511,419,166 B = 6.2546 b/s (86 blocks; tables
  1,895,175 + streams 509,490,999); vs SCM1 512,171,048 (-0.15%), SCM2 8M 511,935,331 (-0.10%),
  SFSH 529,660,416 (-3.44%), SDW1 525,466,591 (-2.67%), SCM2 64M 514,184,105 (-0.54%).
  `chrom_acc_576.pod5`: **230,175,242 B = 6.5124 b/s** at default 8M (73 blocks, modes {2:16,
  3:48, 1:8}; enc 12.10 s 4T / 378 MB, dec 1T 4.98 s / 31 MB) and **229,329,414 B = 6.4885 b/s**
  at `--block-size 64M` (10 blocks, modes {0:9}; enc 32.13 s 1T / 526 MB, dec 1T 5.22 s / 182
  MB); vs SEDG 8M 230,234,889 (-0.03% at 8M, -0.39% at 64M), SCM2 8M 231,705,910 (-0.66%),
  SCM2 64M 229,380,292 (-0.02%); SHA-256 `98e2130d…` matches both. `signal_subset.ontr`: SCM3
  64M **56,092,001 B = 6.4942 b/s** (2 blocks, mode 0; identical size to SCM2 64M), SCM3 8M
  56,307,718 B = 6.5192 b/s (16 blocks, modes {1:6, 3:8, 2:2}); vs VBZ 59,830,803 (-6.25%),
  FLAC -8 59,259,707 (-5.35%), SCM1 56,071,332 (+0.04%), SEDG 8M 56,273,581 (-0.32% at 64M),
  SDW1 56,818,260 (-1.28%), SFSH 57,364,988 (-2.22%), zstd -22 71,042,005 (-21.0%).
- Targets: `< 55 MB` / `6.35 b/s` on signal_subset **not met** (56.09 MB, 1.09 MB above target);
  `> 300 MB/s` 1T decode **not met** by the pre-v3 kernel (185 MB/s 64M, 166 MB/s 8M; SCM3 8M
  loses ~14% vs 64M because each block has ~7.6 chunks and the 4-lane grouping leaves ~20%
  scalar tail chunks); **met by the Wave 2D1 v3 kernel** (345 MB/s 1T at 64M, 0.40 s user; see
  12.5).
- Rejected: MLX neural 256×256 MLP over 70 causal features (8 epochs, 8.78M train / 9.33M val):
  val CE 5.3425 + eb 1.0758 = **6.4183 b/s** vs SCM2 static table 6.4791 (-0.94%, -0.061 b/s) —
  far from 6.35 and ~1000x too slow for >300 MB/s decode; MDN K=8 diverged (val NLL 6.99–7.95);
  parametric residual models (Laplace 6.63269, Gaussian 6.60003, GenGauss 6.59210,
  TwoSideLaplace 6.59005 vs empirical 6.47708); Kalman predictor grid (6.48426 vs 6.48213);
  per-read predictor coordinate descent (6.48213 → 6.48113, -0.001 b/s); context refinements
  (valCE -0.004 b/s, overfit); tuned table estimates v2 (plasmid +9 KB worse, chrom -19/-55 KB
  better; reverted to v1).
- Caveats: pod5 container semantics changed without bumping `P5_VERSION` (ONTR records now
  per-read, fallback rows omitted from the signal stream; old containers with fallback rows
  fail cleanly on the new decoder, old containers without fallback rows still decode).
  `--codec signal-scm3` on ONTR defaults to 8M blocks (best for plasmid); signal_subset is
  better at 64M; chrom pod5 is better at `--block-size 64M`. `--codec auto` on pod5 uses FAST
  (525,714,496 B) rather than MAX/SCM3 (511,722,541 B).

### 11.2 Track A1 — FQZ5 high-coverage overlap/consensus FASTQ codec

- Shipped as `--codec fastq-cons` (alias `fqz5`, container `CODEC_FASTQ` + mode 200, payload
  magic `FQZ5`; `src/fastq/cons_{codec,hdr,seq,qual}.blood`), default block 64 MiB; non-conforming
  blocks fall back losslessly to FQZ1/FQZ3/FQZ4 via `encode_into_opts`.
- Header (`cons_hdr.blood`): tokenized `key=value` schema with per-column modes (UUID_EQ,
  UUID_EQ_EXC, UUID, INT, TS, DICT, RAW), packed sequence lengths, UUID bit packing (122 bits
  v4 / 126 bits variant-2; saved ~0.35 MB on 16S, ~0.05 MB on Zymo).
- Sequence (`cons_smix.blood`): raw SMix context-mixing DNA coder: 9 contexts (orders 4, 6, 8,
  9, 10, 12, 14, 16 + match), logistic mixer and APM selected by `(node, prev_base,
  match_length_bucket)`, `SM_LIMIT=4096`, `SM_WSHIFT=11`, APM rate 4 / weight 1/2; production
  path raw-only (`CONS_RAW_ONLY=true`); SMix state shared sequentially across blocks on encode
  and decode (cut full-corpus DNA by ~13 MB on 16S). Contig/diff path (`build_contigs`,
  `polish_dict`, `encode_seq_sec`) remains for tests/experiments but is disabled.
- Quality (`cons_qual.blood`): QMix adaptive bit-tree coder for K≤89 (6-bit tree K≤64, 7-bit
  otherwise), 8 context models, delta mapping `q=(qraw-p1+K)%K`, reverse-order coding (decode
  right-to-left), WM=15, AC=0, QHASH_BITS=18, QLIMIT=1024, WSHIFT=14, APM_W=2, APM_RATE=6;
  fallback to `ovl.encode_qual` for K>89. Reverse-order coding saved ~0.68 MB on 16S, ~0.5 MB
  on Zymo.
- Results (4 threads, `--block-size 64M`): 16S **304,824,907 B = 4.757 b/b, 3.409x raw**
  (-1.88% vs CoLoRd 310,677,572, -12.60% vs SPRING 348,765,696, -13.16% vs FQZ3 351,038,892,
  -24.04% vs zstd -19 401,314,967, -39.42% vs gzip -9 503,139,831; enc 268.97 s = 3.86 MB/s,
  RSS 1.43 GB; dec 262.61 s = 3.96 MB/s, RSS 1.14 GB; SHA-256 `d8ea3349…` match); Zymo
  **168,120,059 B = 4.234 b/b, 4.234x raw** (-8.51% vs CoLoRd 183,765,527, -18.97% vs SPRING
  207,489,536, -9.65% vs FQZ3 186,081,966, -21.73% vs zstd -19 214,795,549, -38.51% vs gzip -9
  273,403,797; enc 149.99 s = 4.75 MB/s, RSS 1.16 GB; dec 131.66 s = 5.41 MB/s, RSS 1.08 GB;
  SHA-256 `4fb5bda6…` match). 64 MiB slices: 16S 20,037,634 vs CoLoRd 21,609,325 (-7.3%); Zymo
  15,958,446 vs CoLoRd 17,372,882 (-8.1%).
- Honest gap: 15–35% below-CoLoRd target **not reached** on full corpora (16S -1.88%, Zymo
  -8.51%). Quality is the floor: on 16S quality is ~251 MB of the 305 MB output (~3.9
  bits/qual), DNA ~50 MB; CoLoRd's 64M breakdown is DNA 4.02 MB / qual 17.11 MB / hdr 0.47 MB;
  FQZ5 already wins the DNA and header portions, and the remaining gap is the neural/context
  quality model (R3's 3.347 b/q on gm24631 could close much of it but runs ~0.4 MB/s and was
  not integrated).
- Gates: final binary `build/ontzip` 3,287,779 B sha256 `79dc1abd…`; `blood check` ok, `blood
  lint` 0 findings, `blood test` 180/180, `blood build` ok, `selftest` 10/10. (W3-B1 rebuilt
  the current tree to 3,304,275 B sha256 `a3fb584c…`.)

### 11.3 Track R3 — learned FASTQ quality model (experiment, `experiments/r3-learned/`, not integrated)

- Corpus `corpora/gm24631_271.fastq.gz` (3,886 reads, 123,012,560 bases, 246,637,171 raw B;
  SHA-256 `417e1b94…`): **77,826,106 B** vs FQZ4 81,940,062 (-5.021%, 16,953 B below the exact
  5% threshold 77,843,059; below the 78 MB target; -8.5% vs SPRING 85,078,528). Breakdown: hdr
  95,263 B; seq 25,872,482 B (1.6826 b/b); qual 51,465,767 B (3.3470 b/q vs FQZ4 3.6401;
  -4,506,512 B / -8.05%); model 392,560 B (xz -9e of 467,440 B); container 34 B.
- Model `m_seq3_h320c`: embedding MLP over 87 causal features, hidden 320, 2 layers, 30k + 10k
  + 10k fine-tune steps (AdamW wd=0.01, cosine lr 1e-3→5e-5, 1e-4→1e-5, 5e-5→1e-5), int8
  quantized (per-table embedding scales folded into W0, per-row weight scales, activation
  scales from calibration max). Held-out (read_id % 5 == 0, 500k positions): 3.3443 b/q
  float32, 3.3452 quantized. Quality coder: 89-symbol softmax → exp table → 65536-total
  frequency range coder (QTOT=65536; 4096-total cost 0.015 b/q = 0.23 MB). Sequence: FQZ4 SMix
  ported to C, bit-exact 25,872,482 B; header: FQZ4 header coder ported to C, bit-exact
  95,263 B. C feature implementation verified against Python on the first 200 reads (7,513,040
  positions, 87/87 features, 0 mismatches).
- Speed (1T, h320c): encode 619.04 s (597.76 s user) = 0.40 MB/s; decode 651.39 s = 0.38 MB/s;
  peak RSS 693,731,328 B enc / 496,795,648 B dec (h256 ~25% faster: enc 494 s, dec 479 s).
  MLX/Metal training ~15 min. Blood package gates: check ok, lint 0, test 1/1, build ok,
  selftest round-trips `sample.fastq` (3 reads, 328,485 B raw → 498,967 B archive).
- Earlier variants: `m_seq3_big` (h256, 2 layers, 20k steps, QTOT=4096, raw model) 78,302,577 B
  (-4.44%; qual 51,935,518 B = 3.3776 b/q; enc 494.42 s, dec 479.40 s); `m_seq3_h320` (h320,
  30k steps, QTOT=65536, xz model) 77,854,286 B (-4.986%, 11,227 B above the 5% threshold;
  qual 51,494,203 B = 3.3489 b/q; enc 660.42 s, dec 695.38 s).
- What worked: learned quality model over 87 causal features (quality history q1..q12, deltas
  d1..d3, window means m2..m256, std s8/s32, running mean rm, min/max 8/16/32, volatility
  vol8/vol16, q=88 burst stats c88_16/c88_64/d88, trends tr1..tr3, sequence context
  base/sp1/sn1/sp2/sn2 + sp3..sn7/sn3..sn7, homopolymer hp/hpn/hpl/hpnl/hp_prev/hp_prev2,
  hashed k-mers k3/k5/k7/k9, GC gc4/gc8/gc16, position/end/relative/length buckets, qrun,
  channel chb/chb2, f64, ema8/32/128, rstd, adaptive k-mer means k5a/k7a/k5g/k7g); sequence
  context features were the biggest late win.

### 11.4 Track W3-P1 — performance/SIMD push (BAMZ v1 rANS, SCM2 v6, FQZ4 v2 seq)

- **BAMZ v1 rANS** (`src/bam/codec.blood`, `src/bam/rans.blood`; `METHOD_RANS = 3` for QUAL and
  SEQ; old `METHOD_RANGE` decode kept): QUAL order-1 static rANS, 128 contexts × 128 symbols,
  prec=10 (512 KB slot table), 4 interleaved chunks, flat prev chain, 42-byte header +
  32,768-byte u16 freq table + has_q bitset + 4 streams; SEQ model B context = rcode*5 + prev1
  (25 ctx × 5 sym), prec=10, 4 interleaved chunks, flat prev1 chain, 292-byte header + 4
  streams; decoder builds `rcode_arr` from ref/cigar then 4-way decode; escapes replaced in
  qbuf; `all_hq` fast path; `build_md` optimized (AUX 22 → 12 ms/block). Two bugs fixed by
  `tests/bam_tests.blood` (13/13): SEQ slot-table mask `0x1FFFF` → `0x7FFF`; encoder escape put
  order (nibble before symbol). Size trade-off: `demo_tumor --ref` **109,754,801 B** (3.9112
  b/base) vs old range 107,038,839 B (3.8144) = **+2.54%**; `demo_normal --ref` 48,523,856 vs
  47,425,190 (+2.32%); no-ref 52,358,745 vs 51,427,738 (+1.81%); SHA-256 identical on all.
  Speed (`demo_tumor.bam`, 382,070,490 B raw, 224,492,945 bases, 14,990 records, 12 blocks,
  `--ref chr20.fna`): dec 1T **1.68 s user / 1.72 s real = 227 / 222 MB/s** (codec-only profile
  26.3B insns, 6.78B cycles; old bench 22.0 MB/s ≈ 10x); dec 4T **0.67 s real = 570 MB/s**; enc
  1T 7.36 s user / 7.43 s real = 51.9 / 51.4 MB/s; enc 4T 2.55 s real = 149.8 MB/s. Peak RSS:
  enc 1T 451 MB, enc 4T 792 MB, dec 1T 313 MB, dec 4T 841 MB.
- **SCM2 v6 kernel** (`src/signal/scm2.blood`): ported v6 4-lane SIMD kernel (precomputed lvb
  thresholds `s2_thr`, `ctx_base_v` incremental context base, hoisted 8-byte extra-bit loads
  with one max check, branchless 2-byte renorm, `store_u16_le_slice` stores, guard counters in
  the slow symbol search); bitstream unchanged. Guard bug fixed: `n_reads > comp.len()/54` →
  `raw_len/54` in `decode_into`. Speed (`signal_subset.ontr`, 138,208,120 B, 69,097,518
  samples): 64M blocks (2 blocks, 56,092,001 B = 6.4942 b/s) dec 1T **0.66 s user / 0.68 s real
  = 209 / 203 MB/s** vs old kernel 0.74/0.77 s = 187/180 MB/s (+12% user); dec 4T 203 MB/s
  (2 blocks); enc 1T 5.41 s user = 25.5 MB/s; RSS enc 142 MB, dec 208 MB. 8M blocks (16 blocks,
  56,559,437 B = 6.5483 b/s) dec 1T 0.91/0.92 s = 152/150 MB/s; dec 4T 0.36 s = 384 MB/s; enc
  1T 25.0 MB/s, enc 4T 48.0 MB/s (2.88 s); RSS enc 33/77 MB, dec 41/87 MB. SHA-256 raw =
  decoded `b647f6ca…` for both block sizes. Gap: loop is ~658 instructions per 4 samples
  (register spills of st/p/bp, `fmov` lane extracts, 8-way unrolled branchy symbol search);
  300 MB/s needs a structural rewrite, not micro-tweaks (rejected: inline slow lookup, p+bp
  packing, ctx mask removal, sub-slice store, clut_fc u32/shift2/shift3, w_v clamp, lvb tree,
  --no-hoist, per-lane by).
- **FQZ4 v2 seq decode**: 1T 110.6 MB/s user / 109.6 real on gm24631 32M (86,705,711 B),
  133.8/132.8 MB/s on zymo 32M (185,447,162 B); target >150 MB/s 1T **not met**.

### 11.5 Track W3-B1 — BAMZ v2 (`--codec bam2`, codec id 7; learned quality model + aux/MM/ML specialization)

- Implemented in root (`src/bam/v2.blood`, `src/ffi/bamz2.c` + headers + embedded model) and as
  a standalone experiment package in `experiments/bam-v2/`. Beats CRAM v3.1 by 10%+ on all
  three corpora and meets every byte target: `demo_tumor.bam` (chr20.fna) **96,243,396 B**
  (3.4297 b/base; QUAL 85,798,977 B = 3.0575 b/q; -12.67% vs CRAM v3.1 110,211,169, -12.36% vs
  CRAM -9 109,816,467, -10.09% vs v1 range 107,038,839, 2.157x vs BGZF); `demo_normal.bam`
  **43,297,186 B** (3.5678 b/base; QUAL 38,761,973 B = 3.1941 b/q; -10.18% vs CRAM 48,205,626,
  -9.89% vs CRAM -9 48,047,252, -8.70% vs v1 range 47,425,190, 2.079x vs BGZF); `demo.bam`
  **35,435,672 B** (3.9687 b/base; QUAL 30,729,032 B = 3.4418 b/q; -34.30% vs CRAM 53,936,768,
  -34.05% vs CRAM -9 53,724,957, -8.82% vs v1 range 38,859,980, 1.975x vs BGZF). C CLI sizes:
  96,242,720 / 43,297,627 / 35,433,912 B (root CLI container overhead 0.7–1.8 KB; normal is
  441 B smaller than C CLI because block boundaries differ). Targets: tumor <99 MB, normal <44
  MB, demo <36 MB — all pass.
- SHA-256 round-trip (raw BAM, `gzip -dc <orig>.bam` vs decoded BAM, both C CLI and root CLI):
  tumor `a1258890…`, normal `656f95f8…`, demo `cdb6ed56…`.
- Section breakdown (C CLI v2e, compressed bytes): META 129,440 / 66,549 / 48,811; NAMES
  232,239 / 125,257 / 96,667; CIGAR 1,881,605 / 773,234 / 775,792; QUAL 85,798,977 / 38,761,973
  / 30,729,032; SEQ 3,019,838 / 1,338,324 / 1,417,125; AUX_MM 1,087,561 / 511,118 / 528,778;
  AUX_MD 268,468 / 45 / 36; AUX_ML 3,044,881 / 1,379,794 / 1,522,525; AUX_REST 722,005 /
  303,648 / 276,233; AUX_STRUCT 42,116 / 16,584 / 18,030; MISC 13,079 / 7,049 / 5,148; total
  96,242,720 / 43,297,627 / 35,433,912.
- Model `m_s1p8s2`: 111-feature MLP, hidden 256×2 (533,931 params), int8-quantized to 564,912 B
  (`model_final.bamq`, embedded as `src/ffi/bamz2_model.h`). Trained 30k steps on
  stride-1/pstride-8 features from all records (tumor 28.07M + normal 12.14M + demo 8.93M =
  49.1M positions). Held-out test bits/q (records i%5==0): tumor 3.0554, normal 3.1858, demo
  3.3625; quantized vs float loss 0.0011 b/q.
- What changed: strand-aware `flagb` feature (card 8: primary/secondary/supplementary/other ×
  forward/reverse) — the single biggest QUAL win (-0.048 to -0.057 b/q); soft-clip literal
  stream moved out of the range coder into a 4-bit-packed zstd -19 stream inside the SEQ section
  (demo SEQ 3.17 MB → 1.42 MB; 0.60 b/base vs 1.9 b/base order-2 range coder); MM/ML fixes
  (explicit `nparts` in the MM struct stream, raw MM tags count parts like the encoder
  pre-pass, `prev_mm_deltas` growable, ML split uses parts seen before ML and the 2 mode bytes
  ml1/mlx/ml2/mlraw); match-flag context extended to (prev_mm, prev2_mm, prev_indel, ref_base)
  — 32 contexts (SEQ -2.0% on normal); QUAL frequency precision 4096 → 16384 (14-bit) and
  CIGAR escape lengths coded as 5-bit bitlen tree + raw mantissa (tumor CIGAR 2.62 MB → 1.88
  MB); new model trained on all records (pstride=8).
- Speed/RSS (`/usr/bin/time -l`): C CLI enc 4T / dec 1T / root CLI enc 4T / dec 4T / RSS enc /
  dec: tumor 280.26 s (1.36 MB/s) / 1002.51 s (0.38 MB/s) / 278.58 s (1.37 MB/s) / 273.04 s
  (1.40 MB/s) / 574 / 618 MB; normal 175.27 s (0.93) / 450.10 s (0.36) / 167.94 s (0.97) /
  172.89 s (0.95) / 408 / 571 MB; demo 102.37 s (1.26) / 331.59 s (0.39) / 93.42 s (1.38) /
  92.62 s (1.39) / 1,027 / 846 MB. Decode is compute-bound on the 256×2 MLP (~117k int8
  MACs/base, NEON `vdotq_s32`): ~0.35–0.40 MB/s 1T, ~1.0–1.4 MB/s 4T; cannot meet the
  150–200 MB/s 1T fast-decode target. v1 rANS remains the fast path (222 MB/s 1T, 109.75 MB
  tumor), `bam2` is the max-compression codec (96.24 MB tumor, -12.31% vs v1 rANS). Model is
  embedded (565 KB) so `bam2` needs no external model file.
- Rejected: pstride=20 stride=1 model (3.1339/3.2302/3.4089 vs 3.1298/3.2260/3.4064); h512
  (3.1957 vs 3.2022 overall, -0.0065 b/q, not worth 4x decode cost); h128 3.2322, h192 3.2195;
  demo-only model 3.4674 vs 3.4064 (overfit); ML adaptive context model simulation 1,328,423 B
  vs zstd 1,367,871 B (-39 KB, 2.9%) not worth complexity; xz -9 vs zstd -19 on ML streams only
  4 KB better; SA-based soft-clip prediction (12% covered, 28.7% match); higher-order literal
  context (1.94→1.91 b/base); QUAL frequency quantization loss 0.0036 b/q at total 16384, float
  vs quantized 0.0011 b/q.
- Root gates: `blood check` ok; `blood lint` 0 findings; `blood test` 180/180; `blood build -o
  build/ontzip` ok; `./build/ontzip selftest` 10/10. Experiment package test 1/1, build ok,
  roundtrip ok `raw=355830 comp=99063 blocks=1`. Shared test updates: invalid-codec assertions
  changed from 7 to 8 (codec 7 is now valid).

### 11.6 Track E1 — conformance + red-team fuzzing for Wave 2 (final)

- Final full run: **97 entries across 48 experiments and 15 corpora, all PASS, 0 failures, 0
  crashes/leaks, 100% SHA-256 bit-exact**. The run started on `build/ontzip` sha256 `03a1caf3…`
  (04:26:39Z; 45 entries) and W3-B1 rebuilt `build/ontzip` to `a3fb584c…` (3,304,275 B,
  04:51:14Z) mid-run (46 entries: `fastq-cons` on zymo/16s, `pod5`, `bam`, `bam --ref`, `vcf`,
  `table`, `ref`, `auto`, `pod5_wave1`, `ref_gm`); the leaderboard header lists both shas and
  the per-entry `build_sha256` in `results.json` attributes every row.
- `tools/conformance.py` schema 2 + `tools/conformance.sh`: 15 corpora (signal, fastq,
  fastq_zymo, fastq_16s, pod5, pod5_wave1, bam, bam_normal, bam_demo, vcf, table, ref,
  ref_normal, ref_demo, ref_gm); 7 kinds with edge-case suites (signal 9, fastq 18, pod5 15
  incl. 100k-read skeleton, bam 17 incl. BGZF-wrapped/truncated/corrupt, vcf 19 incl. 64 KB/100
  KB INFO, 70 KB ID/sample, BGZF-wrapped, table 11, ref 16); adapters `integrated-<kind>`,
  `integrated-cli-*` for every CLI codec (`signal-scm`, `signal-scm2`, `signal-edge/fast/
  levels/rice/speed/speed-rice`, `fastq` 1t/4t + 32M/16M/64M blocks, `fastq-cons`/FQZ5 1t/4t,
  `pod5` 1t/4t, `bam` 1t/4t, `bam --ref` 1t/4t, `vcf` 1t/4t, `table --mode auto|columnar`,
  `ref` 1t/4t, `ref-auto`, `auto` for signal/fastq/pod5/bam/vcf), experiments via stdio-v1
  bench / `conformance.json` / `bench.json` / Blood-package harness. BAM and VCF corpora also
  encode the original BGZF file and verify decode == raw; `--ref` modes verify decode-without-
  ref and decode-with-wrong-ref fail cleanly (or round-trip via raw fallback). Build provenance:
  `results.json["build"]` (sha256/size/mtime at run start) and per-entry `build_sha256`;
  per-adapter timeout override (`fastq-cons` 3600 s 1t / 2400 s 4t; default 600 s). Baselines
  folded in from E2's Wave 2 measurements and R4's VCF/Parquet comparison. `--wave2`, `--corpus`,
  `--no-bgzf-check`, `--selftest` (15 corpora, 7 kinds, identity benches for pod5/bam/vcf/table/
  ref — SELFTEST PASSED). A binary that ignores stdin (standalone self-bench program) is
  skipped with a clear reason instead of being reported as a probe failure.
- `experiments/redteam/tools/*`: `gen_cases.py` 293 cases (signal 38, fastq 41, bam 49, ref 22,
  vcf 22, pod5 25, container 86, raw 10); `run_redteam.py` groups signal, fastq, pod5, bam, vcf,
  ref, container, raw, cli, all (signal cases also run through `--codec signal-scm2`, fastq
  cases through `--codec fastq-cons`); `ref.py` widened to container/block/index codec ids ≤ 6
  (VCF); `fuzz_codec_payloads.py` codecs store/signal/fastq/delta/pod5/bam/fastq-cons/vcf +
  signal aliases incl. `signal-scm2`; new `fuzz_pod5.py`, `fuzz_bam.py`, `fuzz_ref.py`,
  `fuzz_table.py` (file-level and payload mutations with repro files in
  `experiments/redteam/build/fuzz_repro/`).
- Red team (`run_redteam.py --group all`): **1059 ok, 305 clean_fail, 69 accepted_invalid, 0
  trap, 0 crash, 0 timeout, 0 silent_corruption, 0 wrong_roundtrip** (signal 224/30/8 incl.
  `signal-scm2`; fastq 249/14/20 incl. `fastq-cons`; pod5 52/13/3; bam 164/59/9 (bam v1
  97/32/2 + bam2 67/27/7); vcf 104/2/4; ref 97/28/3; container 16/134/22; raw 147 ok; cli 6 ok /
  25 clean_fail). All accepted_invalid are lenient lossless round-trips (empty ONTR, quality
  bytes outside 33..126, BGZF without EOF, corrupt pod5 payloads, ref fallback) or `info`
  accepting invalid containers — documented, no silent corruption.
- Fuzzers (all 0 traps/crashes/timeouts/silent corruption): `fuzz_pod5.py --quick` 1,221 file +
  1,057 payload → 602 accepted_same, 1,676 clean_fail; `fuzz_bam.py --quick` 2,075 file + 553
  payload → 618 accepted_same, 2,010 clean_fail; `fuzz_bam.py --codec bam2 --quick` 2,075 file +
  509 payload → 621 accepted_same, 1,856 clean_fail, 107 accepted_invalid, 0 crash;
  `fuzz_ref.py --quick` 2,147 pair + 527 payload → 1,937 accepted_same, 802 clean_fail;
  `fuzz_table.py --quick` 1,664 mutations → 14 accepted_same, 1,650 clean_fail;
  `fuzz_codec_payloads.py` (valid raw inputs): pod5 2,853; bam 1,454; bam2 1,343; fastq-cons
  1,454; signal-scm2 1,453; vcf 1,500 — all clean_fail. **Total 21,885 mutations on the final
  build, 0 serious findings.**
- Bugs found by E1 and fixed by owning tracks: pod5 100k-read skeleton > default 8 MB block
  size (encode_layout raises block_size to cover P5MD skeleton, cap 64 MiB); bam 0-record BAMs
  bench round-trip FAIL (split_bam_ranges emits one header block); bam negative pos accepted
  (encoder rejects ref_id/pos/nref/npos < -1); BGZF trailing bytes after EOF silently ignored
  (clean-fail `bam bgzf trailing`); BGZF EOF branch `bounds_check` trap (cpos=0); ref encode
  hang >600 s on demo_tumor (bounded probe loop); ref decode trailing zero-match op shifted
  bitstream (omit trailing zero-match op); ref lowercase ACGT reads ChecksumMismatch (raw
  unmapped fallback); ref `--codec auto --ref` rejected valid FASTQ edge cases (looks_like_fastq
  accepts them); scm2 `integer_overflow` trap on `ontr_meta_extremes.ontr` (wrapping helpers);
  vcf any field ≥ 65,536 B dec failure (32-bit raw lengths + sentinel pair-key path); vcf
  payload fuzz 32 traps + 3 timeouts (header ≥20 B check, POS bucket ≤64, base symbol ≤4,
  RangeDec byte budget, output overrun checks; 1,416 cases all clean_fail); table payload fuzz
  94 traps + 44 timeouts + 134 header-only silent corruptions (bucket caps ≤64, MAX_TABLE_RAW/
  ROWS caps, PQTZ header + per-column/meta CRC32C; 1,664 mutations 0 findings); W3-S1 pod5 SCM3
  decode guard `n_reads > comp.len()/54` rejected 100k-read skeleton (guard changed to
  `n_reads > raw_len/54`); A1 FQZ5 1t/4t encode exceeded 600 s timeout on the 02:05 build
  (final raw-SMix FQZ5: zymo 168,120,059 B at 5.5–6.0 MB/s, 16s 304,824,907 B at 4.5–4.6 MB/s;
  conformance adds per-adapter timeout 3600 s 1t / 2400 s 4t).
- Notes: `--codec auto` on pod5 uses `SIGNAL_MODE_FAST` (525,714,496 B) instead of MAX/SCM3
  (511,722,541 B); `--codec bam` on `a3fb584c` is 117,063,263 B / 4.172 b/b with 955.7 MB/s
  decode vs 114,758,168 B / 4.090 b/b with 179.4 MB/s on the 02:05 build (`bam --ref`
  109,754,801 B vs 107,038,839 B earlier); `integrated-fastq` harness on the 1.04 GB 16s corpus
  peaks at 5.24 GB RSS (in-memory harness buffers; CLI streaming path 1.04 GB); `sig-neural`
  (R2 standalone self-bench binary) is skipped with a clear reason; `experiments/fq-turbo` has
  no bench binary and is discovered via the Blood-package harness (matches `integrated-fastq`).
- bam2 rows were added on `a3fb584c…` (97 entries total; the earlier 91 rows ran on `03a1caf3…` and `a3fb584c…`).

## 12. Wave 2A experiments (2026-12-28)

### 12.1 VCF2 integration (`src/vcf/codec.blood`, `src/vcf/rans.blood`)

- Ported the verified VCF2 prototype into root `src/vcf/codec.blood` (namespace
  `ontzip.vcf.codec`, uses `ontzip.bam.zstd.ZstdC`, fails `ontzip.codec.CodecError`, keeps
  `VCF1`/`VCFR` magics, `VCF_VERSION 1`, flags, `encode_block`, `decode_block`,
  `encode_block_stats`). `src/vcf/rans.blood` updated with VCF2's `COST_TAB`, `cost: Vec<u64>`,
  `cat: u64`, and cost accumulation in `encode_bit` (identical to the experiment rANS except
  namespace).
- VCF2 changes vs VCF1: cross-sample same-bit (QQ/GT/BD/BK/generic), semantic GT classes, QQ hi
  8-bit tree context `(gt,bi,region)` + lo 6-bit tree context `hi`, POS delta bucket context
  `(prev_bucket,avg4,prev_conf)`, REGIONS/FORMAT/BS/BD/BK contexts, derived BI/BVT/BLT with
  exception dicts, trimmed indel REF/ALT with order-1 base tree + `(ref_len,alt_len)` pair dict,
  SNP ref/alt base tree conditioned on refbase, CLS/NALT; header zstd-19; `VCFR` zstd raw
  fallback for irregular input. Payload magic stays `VCF1` for container compatibility.
- Results on `corpora/wave2/giab_hg001_happy.vcf.gz` (102,304,634 B BGZF; 1,160,380,574 raw;
  5,856,769 records):

| Configuration | Bytes | bits/record | vs raw | vs BGZF | vs VCF1 | Round-trip |
|---|---:|---:|---:|---:|---:|---|
| VCF1 root 32 MiB (35 blocks; historical) | 28,733,704 | 39.248 | 40.388x | -71.9% | — | SHA-256 `de5edef1…` |
| **VCF2 root 32 MiB (35 blocks)** | **21,191,237** | **28.946** | **54.758x** | **-79.3%** | **-26.25%** | SHA-256 `de5edef1…` |
| **VCF2 root 64 MiB (18 blocks)** | **21,069,424** | **28.780** | **55.074x** | **-79.4%** | **-26.67%** | SHA-256 `de5edef1…` |
| VCF2 prototype 32 MiB payload sum | 21,191,688 | 28.947 | 54.757x | -79.3% | -26.25% | true |
| VCF2 prototype 64 MiB payload sum | 21,070,641 | 28.781 | 55.071x | -79.4% | -26.67% | true |

- VCF2 beats every baseline: -79.3% vs BGZF, -76.5% vs bgzip -l 9, -77.0% vs gzip -9, -68.1%
  vs zstd -19, -67.0% vs zstd -22, -78.6% vs Parquet L3, -68.1% vs Parquet L19. `--codec auto`
  produces the same 21,191,237 B. Streaming 4T: enc 3.46 s (335 MB/s), dec 2.79 s (416 MB/s),
  RSS 292 / 225 MB. `bench --codec vcf --threads 4`: container 21,193,976 B (35 blocks),
  round_trip OK; timings vary with host load (1T 83.8–155.4 / 77.2–191.3 MB/s, 4T 122.0–546.9 /
  86.5–595.7 MB/s, RSS 760–1468 MB).
- Root streaming block splitting cuts at the last newline in the filled buffer, so root
  containers are slightly smaller than the prototype payload sums (21,191,237 B container /
  21,188,949 B payload vs 21,191,688 B prototype; 21,069,424 B / 21,068,224 B vs 21,070,641 B).
  This is a block-boundary difference, not a codec change.
- **SV VCF caveat (honest):** VCF2 is tuned for small-variant VCFs. On SV VCFs with very long
  REF/ALT (up to ~5 MB) and INFO (up to ~120 KB) sequences it is larger than BGZF:
  `hg002_sup_wf_sv.vcf.gz` 546,000,094 raw / 44,040,868 BGZF → **148,698,125 B** (17 blocks;
  33,222.1 bits/record; 3.672x raw; +237.6% vs BGZF); `hg002_sv_tier1_v0.6.vcf.gz` 154,770,760
  raw / 25,738,211 BGZF → **26,641,900 B** (5 blocks; 2,879.7 bits/record; 5.809x raw; +3.5% vs
  BGZF). Both decode SHA-256 match raw (`787c06c9…`, `acb72e39…`). Cause: per-base order-1 and
  generic string coders cost ~2–3 bits/byte where gzip's LZ77 wins on long sequences; keep
  BGZF/gzip for SV VCFs or use a long-sequence-aware coder.
- Tests: `tests/vcf_tests.blood` extended from 7 to 10 tests: VCF2 indels/multi-sample/missing
  values + `encode_block_stats`, VCFR fallback on duplicate FORMAT keys, CLI enc/dec/bench/auto.
  E1 conformance 19/19 edges and payload fuzz 1,269/1,269 clean_fail were measured on the VCF1
  build and were not rerun for VCF2.

### 12.2 BEDZ integration (`src/bed/{codec,stream,gz}.blood`, `src/bed/gz_ffi.c`)

- Ported the verified BEDZ prototype into root `src/bed/codec.blood` (namespace
  `ontzip.bed.codec`, reuses `ontzip.vcf.rans` and `ontzip.bam.zstd`, fails
  `ontzip.codec.CodecError`, adds `encode_into`/`decode_into` wrappers; keeps prototype
  `encode_container`/`decode_container` for tests). New `src/bed/stream.blood` (namespace
  `ontzip.bed.stream`: 32 MiB default via `effective_block_size` mapping `DEFAULT_BLOCK_SIZE` to
  33,554,432, line-aligned blocks, block 0 carries leading header lines, parallel encode/decode
  via `std.tasks.par_map`, `decode_prefixed`, `decode_container_mem`, `decode_compare_mem`,
  `bench`, `looks_like_bed`, `looks_like_bed_text`, `path_is_bed`, `split_bed_ranges`),
  `src/bed/gz.blood` (`GzC` service), and `src/bed/gz_ffi.c`.
- **Deviation from prototype:** `src/bed/gz_ffi.c` was rewritten as a self-contained RFC
  1951/1952 gzip/BGZF inflater (no `<zlib.h>`/libz) because the static x86_64-musl cross-build
  has no zlib headers/libz. Same `ontzip_gz_decompress` API and behavior (concatenated members,
  CRC32/ISIZE verification, probe/fill two-pass); verified against `gzip -dc` SHA-256 on both
  BED.gz corpus files. `package.blood` adds `"ontzip_gz_decompress"` to ffi symbols and
  `"src/bed/gz_ffi.c"` to `c_sources` (keeps `libs: ["zstd", "z", "m", "pthread"]`; the Linux
  build script ignores package.blood libs).
- Results on 7 real BED/BED.gz files (32 MiB default; plain BED byte-identical, `.bed.gz`
  decoded plain BED SHA-256 matches `gzip -dc` — logical lossless, not byte-identical `.bed.gz`):

| File (type, lines) | Raw B | ONTZ BEDZ | Blocks | gzip -9 | bgzip -l 9 | zstd -19 | vs zstd -19 | vs gzip -9 | vs bgzip -l 9 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `giab_hg001_happy.bed` (BED5, 5,856,769) | 166,794,900 | **11,339,610** | 5 | 41,036,094 | 33,064,966 | 31,688,298 | **-64.2%** | **-72.4%** | **-65.7%** |
| `human_GRCh38_trf.bed` (BED3, 318,457) | 7,594,623 | **965,016** | 1 | 2,518,795 | 1,872,615 | 1,668,973 | **-42.2%** | **-61.7%** | **-48.5%** |
| `hg001_calls.bed` (BED6+track, 4,978) | 228,074 | **1,064** | 1 | 33,983 | 29,952 | 21,149 | **-95.0%** | **-96.9%** | **-96.4%** |
| `hg002_benchmark_v4.2.1.bed` (BED3, 481,622) | 11,494,021 | **1,639,215** | 1 | 3,807,991 | 2,965,906 | 2,396,140 | **-31.6%** | **-57.0%** | **-44.7%** |
| `hg002_sv_tier1_v0.6.bed` (BED3, 34,830) | 725,960 | **154,410** | 1 | 301,853 | 243,665 | 214,757 | **-28.1%** | **-48.8%** | **-36.6%** |
| `chrom_acc_pba15156_pileup_A0.bed.gz` (BED18, 5,237,433; 55,948,955 BGZF) | 417,539,127 | **10,527,968** | 13 | 53,898,405 | 46,429,258 | 38,688,528 | **-72.8%** | **-80.5%** | **-77.3%** |
| `hg002_benchmark_v4.1_draft.bed.gz` (BED3, 481,695; 3,836,289 BGZF) | 11,495,169 | **1,639,116** | 1 | 3,807,905 | 2,966,143 | 2,399,755 | **-31.7%** | **-57.0%** | **-44.7%** |

- BEDZ beats gzip -9, bgzip -l 9 and zstd -19 on all 7 files: 14.709x raw on GIAB BED, 39.660x
  raw on the BED18 pileup (5.315x vs its original BGZF, -81.2% vs BGZF), 214.4x raw on
  `hg001_calls.bed`. `--block-size 64M`: GIAB 11,337,953 B (3 blocks), pileup 10,508,312 B (7
  blocks); 32 MiB default is within 0.02% / 0.18% of 64 MiB. Prototype BEDZ containers were
  11,339,335 / 10,527,309 B (32M) and 11,337,774 / 10,507,941 B (64M); root ONTZ framing and
  block boundaries account for the small differences (root payload sums 11,339,242 / 10,527,088 B).
- SHA-256 round-trip: GIAB BED `8ec49d7a…`; human_GRCh38_trf `729cbb38…`; hg001_calls
  `85907129…`; v4.2.1 `fba9a57c…`; sv_tier1 `a9bf43a2…`; pileup raw `acff2922…`; draft raw
  `87a06d48…` — all match.
- Codec IDs: `CODEC_BED = 10`, `FORMAT_BED = 8`; `codec_from_name("bed")`, `codec_name(10) =
  "bed"`, `format_name(8) = "bed"`, `format_from_codec`, `codec_for_format`,
  `auto_preferred(FORMAT_BED) = CODEC_BED`; BED dispatch in `encode_into_mode`/
  `encode_into_mode_hdr`/`decode_into` and `encode_auto_impl`. `FileCodec`/`BlockCodec` bounds
  widened to `<= 10` (`FileCodec` also `255`), `IndexEntry.decode` codec bound `> 10`; existing
  invalid-codec tests updated from 8 to 11. `ZstdC` needs propagated through `src/codec.blood`,
  `src/container.blood`, `src/io.blood`; `src/main.blood` provides `ontzip.bed.gz.GzC`; existing
  tests updated with the required `provide`/`needs`.
- CLI: `enc --codec bed` and `--codec auto` detect plain BED, `.bed.gz` and BGZF (including
  stdin); `dec` dispatches ONTZ codec 10; `bench --codec bed`/`auto`; `info` shows `codec: bed
  (10)`, `block_size: 33554432`, `codec_blocks: ... bed=5`, footer valid; `--help` includes
  `bed` and the note "bed: gzip/BGZF BED input is stored decompressed; dec emits plain BED
  (logical lossless)". Auto-detect produced 1,064 B on `hg001_calls.bed` and 1,639,116 B on the
  draft `.bed.gz`.
- Speed/RSS (streaming 4T): GIAB BED enc 1.18 s (141 MB/s) / dec 0.90 s (185 MB/s), RSS 459 /
  148 MB; pileup enc 3.74 s (112 MB/s) / dec 0.90 s (464 MB/s), RSS 973 / 161 MB. `bench
  --codec bed` GIAB: 1T enc 38.0 / dec 45.1 MB/s, 4T 110.5 / 124.4 MB/s, RSS 314.5 MB; draft:
  1T 69.2 / 42.9, 4T 40.3 / 42.0, RSS 39.5 MB.
- Tests: `tests/bed_tests.blood` created with 12 ported BEDZ codec tests + 5 new tests
  (registry/format mapping, codec dispatch, detection/range splitting, CLI plain+gzip
  enc/dec/auto/bench/info, CLI multi-block); selftest adds "bed codec round-trip" (11/11).

### 12.3 Wave 2A gates and deviations

- Root gates (final tree): `blood check` -> `ok: check`; `blood lint` -> `ok: 0 lint findings`;
  `blood test` -> `ok listed=0 picked=200 executed=200 passed=200 failed=0 skipped=0 refused=0`;
  `blood build -o build/ontzip` -> ok, `build/ontzip` 3,437,075 B sha256
  `6492d961f3985b7a7b93f11cb10ff0fda98ca5885a9913b6b109e5a1fe9ff304`; `./build/ontzip selftest`
  -> `selftest: 11/11 passed`; `make linux` -> ok, `build/ontzip-linux` 3,799,144 B static
  x86-64 ELF sha256 `bf7fc67834882b62df69dfd6f6b314cc517b8bf049a39fc9d41af6e292a7ff1f` (runtime
  on x86-64 Linux unverified locally; no qemu/Docker).
- Deviations recorded honestly: (1) BEDZ gzip/BGZF inflater is self-contained instead of zlib
  FFI (static musl cross-build has no zlib); (2) root VCF2 containers are slightly smaller than
  prototype payload sums due to the root streaming splitter cutting at the last newline in the
  filled buffer; (3) root BEDZ containers differ slightly from prototype BEDZ containers because
  ONTZ framing replaces BEDZ outer framing and block boundaries differ; (4) VCF2 is larger than
  BGZF on SV VCFs with long REF/ALT/INFO sequences (small-variant codec); (5) conformance,
  red-team, and fuzz suites were not rerun for Wave 2A (Wave 3 results remain the last full run).
- Worktree note: Blood refuses a `corpora` symlink in the package root (`error: corpora: is a
  symbolic link, and a load reads only a package's own regular files`); gates were run with the
  symlink moved aside and a hardlink `corpora/chrom_acc_576.pod5` for `blood test`, then the
  symlink was restored. This is a tooling quirk, not a code change.

### 12.4 Wave 2C — BAMZ v3 and native CRAM v3.1

- **BAMZ v3 integrated** (`src/ffi/bamz2.c`, `src/ffi/bamz2_common.h`, `src/ffi/bamz2_feat.h`,
  `src/ffi/bamz2_model.h` regenerated from `model.bamq`, 564,912 B; `src/bam/v2.blood` API
  unchanged). Changes vs v2: supplementary/secondary SEQ+QUAL dedupe (MISC plan; 764 records /
  3,040,928 bases on tumor), 16-bit QUAL frequency precision, fixed-reference retrained model,
  faster `model_forward`/`qstate`, MM/ML duplicate-tag dedupe. Payload version bumped 2 → 3
  (format changed; v2 blocks are not decodable by v3); registry `MagicDef` BAMZ codec 7 version
  3; `CodecDef` description updated.
- Root CLI (8 MiB blocks, 4T) BAMZ v3 results: `demo_tumor.bam` **95,011,691 B** (3.3858
  b/base; -13.79% vs CRAM v3.1 110,211,169, -13.48% vs CRAM -9 109,816,467, 2.185x vs BGZF);
  `demo_normal.bam` **42,775,170 B** (3.5248 b/base; -11.27% vs CRAM 48,205,626, -10.97% vs
  CRAM -9 48,047,252, 2.104x vs BGZF); `demo.bam` **31,324,387 B** (3.5084 b/base; -41.92% vs
  CRAM 53,936,768, -41.69% vs CRAM -9 53,724,957, 2.234x vs BGZF). Decoded uncompressed BAM
  SHA-256: tumor `a1258890…`, normal `656f95f8…`, demo `cdb6ed56…` — all match raw BAM
  (`gzip -dc`).
- Root 8 MiB block containers are slightly smaller than the C CLI 32 MB block sizes:
  95,011,691 vs 95,012,063 B tumor (-372 B), 42,775,170 vs 42,775,177 B normal (-7 B),
  31,324,387 vs 31,325,536 B demo (-1,149 B). Encode/decode timings (4T, host load varied):
  tumor 286 s enc / 356 s dec, normal 191 s / 188 s, demo 100 s / 84 s; decode is compute-bound
  on the 256×2 int8 MLP (~0.87–1.53 MB/s 4T). BAMZ v1 rANS remains the fast path.
- **Native CRAM v3.1 integrated** (`src/cram/{cram.blood,stream.blood,cram_native.c,cram_codecs.c,
  cram_tok3.c,cram_md5.c,cram_gzip.c}`; `CODEC_CRAM = 11`, `FORMAT_CRAM = 9`, payload magic
  `CRAM`, payload version 3, sequential). BAM → CRAM v3.1 in C (no htslib) → ONTZ blocks storing
  raw CRAM chunks (default 8 MiB, `raw_len == comp_len`, flags 0); `dec --ref` concatenates
  chunks and decodes CRAM → SAM directly to the output path (atomic temp + rename). External
  CRAM auto-detected by `CRAM` magic; CRAM input is decode-only; encode requires a BAM file path
  and `--ref`; decode requires `--ref`. `info` shows `codec: cram (11)`, `cram=`; `verify`,
  `index build/show`, `bench --codec cram` supported.
- CRAM results (root CLI, 8 MiB blocks; CRAM stream / ONTZ container): `demo_tumor.bam`
  **113,430,267 / 113,431,211 B** (4.0422 b/base; +2.92% vs samtools CRAM v3.1 default
  110,211,169 B, +3.29% vs CRAM -9 109,816,467 B); `demo_normal.bam` **49,525,742 / 49,526,174 B**
  (4.0811 b/base; +2.74% vs 48,205,626 B, +3.08% vs 48,047,252 B); `demo.bam` **41,417,516 /
  41,417,884 B** (4.6389 b/base; -23.21% vs 53,936,768 B, -22.91% vs 53,724,957 B). SAM SHA-256
  matches `samtools view -h --no-PG -T ref` on all three (tumor `dc516cf2…`, normal
  `fb520c2a…`, demo `7261aa72…`). Encode 15.2 / 8.2 / 31.8 s and decode 5.0 / 2.2 / 13.0 s
  (root CLI, host load varied); encode is single-threaded. Container overhead 944 / 432 / 368 B
  for 14 / 6 / 5 blocks.
- **Honest CRAM deviations**: (1) integrated gzip is a self-contained RFC 1951/1952 fixed-Huffman
  deflate + inflate (`src/cram/cram_gzip.c`) on all platforms, so CRAM streams are +1.05% /
  +0.72% / +1.93% larger than the zlib-deflate prototype (112,251,282 / 49,173,780 /
  40,632,608 B); (2) bzip2/lzma decode uses system `libbz2`/`liblzma` on macOS and returns a
  clean unsupported error on Linux (static musl build has no bz2/lzma); (3) archive CRAM
  methods 4/6/7 and tok3 arith are not implemented — `sample_archive.cram` fails cleanly at
  method 6 with `unsupported block method=6` and leaves no output; (4) CRAM encode is
  single-threaded and requires a BAM file path (stdin rejected); (5) CRAM blocks are sequential
  raw chunks, so random access/record index for CRAM containers is counts-only (`dir_mode none`,
  records 0).
- **Tests/fixtures**: `tests/cram_tests.blood` (3 tests: registry/mapping, CLI encode/decode/
  info/verify/index/bench/error cases, external default/bzip2/lzma decode + archive rejection +
  samtools SHA interop) and `tests/fixtures/cram/{ref.fa,sample.bam,sample.sam,
  sample_default.cram,sample_bzip2.cram,sample_lzma.cram,sample_archive.cram}`. BAMZ v3 test
  added to `tests/bam_tests.blood` (model size 564,912, `decode_block_public`, CLI round-trip,
  payload version 3). Shared invalid-codec tests updated from 11 to 12; registry codec count
  updated 9 → 10; `CramC` added to test `provide` blocks.
- **Gates**: `blood check` ok; `blood lint` 0 findings; `blood test` 215/215; `blood build -o
  build/ontzip` ok; `./build/ontzip selftest` 26/26; `make linux` ok (static x86-64 ELF,
  4,557,192 B). `build/ontzip` 4,152,835 B sha256 `26aa1b99…`; `build/ontzip-linux` 4,557,192 B
  sha256 `0d150b59…`. Conformance/red-team/fuzz suites were not rerun for Wave 2C.

### 12.5 Wave 2D1 — POD5 legacy zstd 1.5.0 + signal speed v3 kernel

- **POD5 legacy zstd 1.5.0 (HG002 byte-identity).** `hg002_paw71238_10.pod5` (479,362,680 B,
  2,027 reads, 553,650,293 samples) was written by pod5 0.2.7 (MinKNOW 24.02.10) with zstd
  1.5.0 level 1. zstd 1.5.1 rewrote the fast compressor (`zstd_fast.c`), so the current zstd
  1.5.7/1.6.0 path reproduces only 118/6,477 rows; zstd 1.5.0 reproduces 6,477/6,477 rows
  byte-identically. Root vendors the zstd 1.5.0 compression side (`third_party/zstd-1.5.0/`,
  1.3 MB) with all symbols prefixed `zstd150_` (`src/ffi/zstd150_prefix.h`, `zstd150_lib.c`,
  `zstd150_common.c`); `src/ffi/zstd160_api.h` declares the current libzstd entry points so the
  vendored headers do not shadow the system `zstd.h`. `vbz_compress_bound` is the max of both
  bounds; `vbz_compress_into_ver` / `vbz_compress_le_into_ver` dispatch on version; new
  `vbz_compress_legacy_into` / `vbz_compress_legacy_le_into` encode with 1.5.0. The POD5 blob
  table entry `reserved` u16 stores the VBZ version (0 = current, 1 = legacy 1.5.0);
  `parse_metadata` accepts `reserved <= 1`; old containers with `reserved == 0` remain valid.
  Decode recompresses with the matching version; rows matching neither version stay verbatim
  in `P5FB` (4 plasmid rows, 1,090,970 B). Fixture `tests/fixtures/pod5/tiny_legacy.pod5`
  (3 blobs: 2 current + 1 legacy, 1,388 samples) round-trips byte-exactly and re-encodes to
  identical container bytes.
- **HG002 results (root CLI, 4T):** 8 MiB **449,754,503 B** (140 blocks, 93.82%, 6.4988 b/s;
  -6.30% vs verbatim 480,002,959, -5.93% vs VBZ 478,084,019, -5.16% vs FLAC -8 474,217,583);
  64 MiB **447,939,273 B** (18 blocks, 93.44%, 6.4725 b/s; -6.68% / -6.31% / -5.54%). Decoded
  SHA-256 `cf1ea546411b14b5cc06e7e4ad1876c615a00c7921c8bdc84b43fa89492f8db1` matches the input
  for both. Root containers are 20,280 B (8M) / 25,160 B (64M) smaller than the prototype
  (root blob entries 20 B vs 24 B). Encode 4T: 8M 29.36 s real / 63.89 s user / RSS 605 MB;
  64M 68.22 s real / 63.90 s user / RSS 720 MB. Decode 4T: 8M 2.58 s real / 4.76 s user / RSS
  81 MB; 64M 2.91 s real / 4.28 s user / RSS 347 MB. Decode 1T 64M: 9.21 s real / 6.30 s user
  / RSS 1.61 GB (16-block window) or 4.78–5.08 s user / 16.7–17.4B cycles / RSS 1.15 GB with
  the 256 MB raw batch cap.
- **Rejected: logical POD5 rewrite with pod5 0.3.49.** HG002 becomes 479,361,608 B (-1,072 B),
  content_match True, but it is 29,586,825 B (6.17%) larger than the byte-exact VBZ path and
  not byte-identical; chrom rewrites to 245,485,992 B (+174,760) and plasmid to 556,953,048 B
  (+730,632). Rejected.
- **Signal speed v3 kernel + cross-block chunk pooling.** `src/ffi/scm_kernel.c` carries the
  v3.2 mixed-mode SCM3 kernels (per-lane mode constants, per-chunk `comp_end`/`ctx_off`,
  eliminated `thr`/`agb` state, precomputed `tlo`/`thi`, shared lvb thresholds, `load32` for
  `wb`/extra bits, `pv` via `vshrq_n_u32`, `clen2 = ce - 2`; 482 instructions / 8 lanes, 51
  spills) plus the C table parser `s3_read_tables_c` (bit-exact port of the Blood parser).
  `src/signal/scm3.blood` wires the parser and v3 kernels; `src/signal/scm2.blood` switches its
  fast path to the same v3 kernels with `ctx_mode=0`. The 1T POD5 decode path
  (`src/pod5/container.blood`) pools up to 16 consecutive P5SG/SCM3 blocks (or 256 MB raw,
  whichever comes first) into one padded SCM3 buffer (2 zero bytes appended) and calls
  `scm3.decode_batch` once per batch; `pooled_comp`/`pooled_out` are reused across batches.
  `src/ffi/pod5_reader.c` adds the 16-sample NEON VBZ loop and thread-local `ZSTD_CCtx` reuse
  for the current path. A portable scalar fallback in `scm_kernel.c` implements the same
  v2/v3/v3s semantics for non-aarch64 targets, so the static x86-64 Linux build compiles and
  links the legacy zstd + v3 kernel symbols (`vbz_compress_legacy_le_into`,
  `vbz_zstd150_compress`, `scm3_decode_group8_state_v3_c`, `scm3_decode_group8_state_v3s_c`).
- **Interleaved A/B/C (3 reps, load ~8–22; user s median, instructions/cycles median, peak
  RSS):** `plasmid_556.pod5` 1T root 5.22 s / 59.99B / 18.52B / 1.02 GB vs pre-v3 6.16 s / 70.96B /
  21.43B / 248 MB vs v3 prototype 5.36 s / 60.18B / 18.72B / 1.40 GB (root vs pre-v3: 1.183× fewer insns,
  1.157× fewer cycles, 1.180× faster user; root vs v3 prototype: ≤0.3% fewer insns, ≤1.1% fewer cycles,
  1.027× faster user, 26.5% lower RSS). `plasmid_556.pod5` 4T root 5.91 s / 68.16B / 20.90B /
  316 MB vs pre-v3 6.04 s / 70.98B / 21.21B / 315 MB vs v3 prototype 5.93 s / 68.15B / 20.82B / 329 MB.
  `signal_subset.ontr` SCM3 64M 1T root 0.40 s / 4.755B / 1.549B / 208 MB vs pre-v3 0.41 s /
  5.061B / 1.574B / 208 MB vs v3 prototype 0.41 s / 4.752B / 1.564B / 208 MB; SCM3 64M 4T root 0.40 s /
  4.756B / 1.546B vs pre-v3 0.42 s / 5.061B / 1.601B; SCM2 64M 1T root 0.40 s / 4.757B / 1.576B
  vs pre-v3 0.39 s / 5.056B / 1.561B; SCM2 64M 4T root 0.43 s / 4.770B / 1.558B vs pre-v3 0.44 s /
  5.076B / 1.596B. SCM3 8M 1T root 0.54 s / 5.53B / 1.97B / RSS 41 MB (256 MB/s); 4T 0.52 s /
  5.53B / 1.97B / RSS 82 MB (266 MB/s).
- **Throughput:** `signal_subset` SCM3/SCM2 64M 1T **345 MB/s** (0.40 s; best 0.39 s = 354
  MB/s); plasmid 1T **250 MB/s** median / 260 MB/s best (5.22 / 5.03 s; prototype best 299.5
  MB/s at load ~12.6, 4.36 s user); plasmid 4T 221 MB/s (5.91 s user). `bench --codec
  signal-scm3/signal-scm2/auto --threads 4` on `signal_subset` (load-dependent): SCM3 1T
  174–295 MB/s, 4T 678–987 MB/s; SCM2 1T 211–302 MB/s, 4T 574–580 MB/s; auto 1T 264–392 MB/s,
  4T 962–989 MB/s; round_trip OK on all three.
- **RSS caveat / batch cap decision.** The 1T pooled POD5 path holds the batch's raw and
  compressed buffers plus `decode_batch` tables. Pooled buffer reuse across batches reduced
  plasmid 1T RSS from 1.40 GB (v3 prototype) to 1.02 GB. A 128 MB raw batch cap reduces plasmid 1T RSS
  to 572 MB at +1.1% instructions / +1.6% cycles (measured; not enabled by default). The 16-block
  window on 64M-block HG002 batches 16 × 61.5 MB = 984 MB raw and measured 2.23 GB RSS /
  19.7–19.8B cycles / 5.67–5.79 s user at 1T; a 256 MB raw batch cap (4 blocks) measured
  1.15 GB RSS / 16.7–17.4B cycles / 4.78–5.08 s user (~15% faster). The 256 MB cap is enabled:
  it keeps full 16-block pooling for 8M blocks (plasmid batch 229 MB) while bounding 64M-block
  batches. 4T decode RSS is 316 MB (plasmid), 347 MB (HG002 64M), 81 MB (HG002 8M).
- **Rejected/neutral:** g4-only variant (fewer instructions but more cycles, slower); mode
  specialization (no hot-loop reduction); removing the `p < 1` clamp in `s3_model_p0_c`
  (caused `scm3 bad table` on plasmid; restored); pre-sizing `pooled_comp` alone (did not
  reduce RSS; pooled buffer reuse did); parser `#pragma clang loop unroll(disable)` (SHA-identical,
  compact ~703-instruction parser); ZSTD context reuse (SHA-identical, neutral instructions).
- **Linux cross-build.** `make linux` compiles the zstd 1.5.0 unity build and `scm_kernel.c`
  for x86_64-linux-musl. Vendored zstd 1.5.0 headers were renamed `zstd150.h` /
  `zstd150_errors.h` and parent includes rewritten to plain names so Blood's native include
  scanner does not reject `../` and host `/opt/homebrew/include/zstd.h` cannot shadow them;
  `tools/build_linux.sh` drops `-I/opt/homebrew/*` from native flags; `src/ffi/zstd_ffi.c`
  includes `zstd160_api.h` instead of `<zstd.h>`. `build/ontzip-linux` is 5,248,696 B static
  x86-64 ELF (sha256 `df8cb2772a3f4f0f88f7d15b100855aea64194ad3603fd9fce87da13cdf1a2c9`);
  runtime execution on x86-64 Linux is unverified locally (no qemu/Docker).
- **Tests/gates.** New tests: `pod5 legacy zstd 1.5.0 fixture roundtrip` (3 blobs, 2 current +
  1 legacy, 1,388 samples, byte-exact round-trip + identical re-encode), `scm3 and scm2 kernel
  roundtrip small ontr`, `scm3 decode_into matches decode_into_blood`, `scm3 batch pooling
  roundtrip` (3 blocks), `scm3 and scm2 kernel roundtrip on pod5 tiny`. Final gates: `blood
  check` -> `ok: check`; `blood lint` -> `ok: 0 lint findings`; `blood test` -> `ok listed=0
  picked=220 executed=220 passed=220 failed=0 skipped=0 refused=0`; `blood build -o build/ontzip`
  -> ok, `build/ontzip` 5,513,763 B sha256
  `ec49653398b7fcbed4429c751310b2d801f863aaf3dcf3536dbebb77cd329100`; `./build/ontzip selftest`
  -> `selftest: 26/26 passed`; `make linux` -> ok, `build/ontzip-linux` 5,248,696 B static
  x86-64 ELF sha256 `df8cb2772a3f4f0f88f7d15b100855aea64194ad3603fd9fce87da13cdf1a2c9`.
  Conformance/red-team/fuzz suites were not rerun for Wave 2D1.

### 12.6 Wave 2D2 — FQZ6 neural-quality FASTQ codec integration

- **Codec.** `--codec fastq-nn` (alias `fqz6`), container `CODEC_FASTQ_NN = 12`, format
  `FORMAT_FASTQ = 2`, payload magic `FQZ6`, sequential. `src/fastq/nn_codec.blood` builds a
  whole-file archive: magic `FQZ6`, version 1, varints `raw_len`, `n_reads`, `total_bases`,
  `hdr_len`, `seq_len`, `qual_len`, `model_len`, then FQZ5 tokenized header section, FQZ5 raw
  SMix sequence section, learned quality section, and model section `[u32 raw_len LE][zstd -19
  frame]`. Quality coder (`src/ffi/fqz6_qual.c` + `model.h`/`featstate.h`/`rc.h`): int8
  embedding-MLP over causal features (hidden 320, 2 layers), 65536-total frequency range coder,
  alphabet-general K symbols; encoder splits reads into T balanced groups (T = clamped
  `--threads` 1..4, stored in the archive) with independent range-coded streams; decode uses
  the stored T. Default model `models/gm_h320c.bin` embedded in C (`src/ffi/fqz6_model.h`,
  467,533 B raw); `--model` overrides with `models/zymo_h320.bin` or `models/16s_h320.bin`.
- **Container mapping A.** ONTZ file header codec 12; blocks are `CODEC_STORE` chunks of the
  archive (chunk size = `block_size`, default 8 MiB), flags 0, `raw_len = comp_len = chunk
  len`, `raw_crc32c = comp_crc32c = CRC32C(chunk)`, `raw_xxh64 = XXH64(chunk)`, footer index;
  decode concatenates the STORE chunks into the archive and decodes the FASTQ. Chosen over a
  single block because ONTZ `MAX_RAW_LEN` (268 MB) / `MAX_DECODE_RAW` (71 MB) cannot hold the
  1.04 GB 16S raw stream. Whole-file in memory; measured peak RSS: gm 1.32 GB enc / 0.92 GB
  dec, zymo 3.93 GB / 2.30 GB, 16S 5.23 GB / 1.15 GB. Streaming/checkpointing is future work.
- **Model container deviation.** Switched from xz to zstd -19 to avoid a liblzma dependency in
  the FQZ6 path: gm 400,358 B vs xz 392,640 (+7,718), zymo 393,619 vs 386,320 (+7,299), 16s
  385,269 vs 376,412 (+8,857). Integrated containers vs prototype archives: gm 77,691,641 vs
  77,683,235 (+8,406 B), zymo 158,086,592 vs 158,078,029 (+8,563 B), 16S 290,276,587 vs
  290,265,442 (+11,145 B), from the zstd model delta plus ONTZ framing (48 + 64 × blocks bytes).
- **FFI service decision.** The FQZ6 ops (`fqz6_model_nout`, `fqz6_default_model_len`,
  `fqz6_default_model_copy`, `fqz6_qual_encode_mt`, `fqz6_qual_decode_mt`) extend the existing
  `ontzip.bam.zstd.ZstdC` service in `src/bam/zstd.blood` rather than adding a new service to
  every `needs`/`provide` list in `src/` and `tests/`; `nn_codec` needs only `ZstdC`.
- **Limits.** 4-line FASTQ with UUID header (`@<uuid36> key=value ...`), plus line exactly `+`,
  non-empty sequences, `raw_len <= 0xFFFFFFFF`, `total_bases <= 0xFFFFFFFF`, quality bytes
  inside the model alphabet (gm 34..121 plus 123; zymo/16s 34..83); gzip input rejected (pipe
  `gzip -dc`); `--ref` and `--index` rejected; sequential-only (`build_record_index` rejects
  codec 12 with `Unsupported`, `Reader.read_range` rejects with `Invalid`); `verify` verifies
  the STORE chunks then decodes the archive (`raw_bytes` = decoded FASTQ length); `info --deep`
  decodes the archive for FASTQ `records`/`bases`, reports `format.payload_magic=FQZ6`, and
  `codec_counts.fastq_nn` counts block codec 12 (mapping A blocks are STORE, so `store=N`,
  `fastq_nn=0`).
- **Results (root CLI, 4T, 8 MiB chunks).** gm24631: **77,691,641 B** (10 blocks, 5.0526 b/b,
  3.175x; -5.09% vs FQZ5 81,856,090, -8.68% vs SPRING 85,078,528, -21.41% vs zstd -19,
  -30.28% vs gzip -9); enc 207.66 s (1.188 MB/s, RSS 1,316,765,696 B), dec 183.30 s (1.346
  MB/s, RSS 915,554,304 B); SHA-256 `417e1b94…` match; `verify` 10/10, `info --deep` 3,886
  records / 123,012,560 bases. zymo: **158,086,592 B** (19 blocks, 3.9808 b/b, 4.502x; -5.97%
  vs FQZ5 168,120,059, -13.97% vs CoLoRd 183,765,606, -23.81% vs SPRING 207,489,536, -26.40%
  vs zstd -19, -42.18% vs gzip -9); enc 586.97 s (1.213 MB/s, RSS 3,927,719,936 B), dec 634.37
  s (1.122 MB/s, RSS 2,299,199,488 B); SHA-256 `4fb5bda6…` match; `verify` 19/19. 16S:
  **290,276,587 B** (35
  blocks, 4.5303 b/b, 3.580x; -4.77% vs FQZ5 304,824,907, -6.57% vs CoLoRd 310,677,652,
  -16.77% vs SPRING 348,765,696, -27.67% vs zstd -19, -42.31% vs gzip -9); enc 1521.03 s
  (0.683 MB/s, RSS 5,226,430,464 B), dec 1257.08 s (0.827 MB/s, RSS 1,154,023,424 B);
  SHA-256 `d8ea3349…` match; `verify` 35/35.
- **Tests/gates.** New `tests/fastq_nn_tests.blood` (6 tests: round-trip + container layout +
  parallel decode, model override, alphabet mismatch, malformed FASTQ, corruption/truncation,
  platform info/verify/index/range rejection, CLI option validation); registry codec count
  updated 10 → 11; invalid-codec tests updated 12 → 13; selftest 29/29. Gates: `blood check`
  ok, `blood lint` 0 findings, `blood test` 227/227, `blood build -o build/ontzip` ok,
  `./build/ontzip selftest` 29/29, `make linux` ok (static x86-64 ELF). Final binaries:
  `build/ontzip` 6,059,219 B sha256
  `e99414f396182cca67670ec522fd453493cc162b4f3cdc90129ddad74b4f7086`; `build/ontzip-linux`
  5,783,864 B sha256 `2af981764aab4236e958738d1b37c92a3b4d751d2851b9350c29e22f31f15357`.
### 12.7 Wave 2E — BAMZ v4 and SF neural signal codec integration

- **BAMZ v4 (`--codec bam2`, codec ID 7, payload `BAMZ` version 4, `B4` container).** Ported the
  handoff C codec (`src/ffi/bamz2.c`, `bamz2_common.h`, `bamz2_bam.h`, `bamz2_feat.h`,
  `bamz2_model.h` 1,134,384 B) and rewrote `src/bam/v2.blood` for the B4 container: `B4` +
  `nblocks` u32 + per block `[raw_len u32, comp_len u32, payload]`; block 0 payload embeds the
  global section after header/ref (`PFLAG_GLOBAL = 8`, `nblocks` in header reserved u16 at
  offset 6, `u32 glen` + global section); global section = `u32 5` + five AUX streams
  `[total, clen, method, bytes, lens[nblocks]]` + dedupe plan `[n_plan, raw_len, clen, method,
  bytes]` (`AUX_GLOBAL_METHOD = 5`). ONTZ outer container keeps codec 7, 40-byte block headers,
  and the `OIDX` footer. Fixed a global-section table offset bug (`hdr_end` instead of
  `st_off`). C selftest on the handoff `sample.bam` matches exactly: raw 51,475 -> comp 11,837
  B, 1 block; multi-block 4096/1024 block-size round-trips match. Root CLI (8 MiB blocks, 4T,
  host load 25–35) tumor encode: **93,540,363 B** (12 blocks, 3.3334 b/base, -15.13% vs CRAM
  v3.1, -1.55% vs BAMZ v3; 1,335 s enc, 0.286 MB/s); decode 1,023.1 s (0.3734 MB/s) ->
  382,070,490 B uncompressed BAM, SHA-256 `a1258890…` matches the handoff target and
  `samtools view` SHA-256 `6dfe71de…` matches the original BGZF input (207,601,904 B). Handoff
  32 MB-block reference sizes: 93,539,649 / 42,464,759 / 31,230,367 B on tumor / normal / demo;
  root 8 MiB tumor is **+714 B larger** (12 vs 4 blocks; per-block non-AUX streams differ
  slightly, global AUX section identical; the earlier "102 B smaller" claim was an arithmetic
  error, corrected in Wave 2E/Wave 2H2b). `decode_block_public` decodes block 0 only; blocks > 0 are
  stripped and cannot be decoded standalone (documented limitation; `bam2sam`/random access on
  multi-block BAM2 containers fail at block > 0; platform tests use single-block BAMs). BAMZ v3
  payloads are not decodable by v4. Guarded the unused handoff CLI/selftest block in
  `src/ffi/bamz2.c` behind `#if defined(BAMZ2_CLI) && !defined(BAMZ2_LIB)` (and `<zlib.h>`
  behind `#ifdef BAMZ2_CLI`) so the static Linux build no longer needs zlib headers.
- **SF neural signal codec (`--codec signal-sf`, codec ID 13).** Ported `src/ffi/sf_{common,
  s2_consts,pred,feat,codec,api}.{c,h}` from the handoff prototype and added ONTR (`SF01`) and
  POD5 (`P5MD` v1/v2 + `SFMD` v2 + `P5SG` + `P5FB`) containers with ONTZ codec 13 framing,
  header/block/footer CRC32C + raw XXH64 verification, and embedded model (decode needs no
  `--model`). Models copied to `src/signal/sf/models/`: `model_fast64.sfm` (45,904 B raw /
  37,660 B stored), `model_plasmid_qat384.sfm` (442,704 / 219,001), `model_ss_128.sfm` (78,424
  / 60,249), `model_chrom_128.sfm` (84,216 / 64,355). Blood wrappers: `src/signal/sf/sf.blood`
  (FFI calls on the existing `ScmC` service to avoid rippling `provide` lists through
  `main.blood` and tests), `src/signal/sf/codec.blood` (`decode_into` for SF01 block 0),
  `src/signal/sf/container.blood` (encode/decode with atomic temp+rename, format detection,
  `info_file`, streaming `files_equal`). CLI: `--model`, `--sf-lr`, `--sf-decay`,
  `--sf-bias-mode` on `enc`/`bench` (and accepted on `dec`/`info`); `signal-sf`/`sf` codec
  alias; `info` prints SF metadata and `--json`, `info --deep` rejected (exit 2); `bench`
  encodes 1T and NT, checks container byte-identity, decodes both, verifies round-trip.
  `FileCodec`/`BlockCodec`/`IndexEntry` bounds widened to `<= 13`; invalid-codec tests updated
  from 12 to 14.
- **SF C fixes over the prototype.** (1) POD5 decode failed on `tiny_vbz.pod5` because a
  zero-row read emitted an `ns=0` record and `process_ontr_block` consumed a blob for it; fixed
  by skipping `ns==0` records without consuming blobs. (2) `tiny_uncompressed.pod5` (`kind=1`
  raw blobs) failed because the encoder skipped `kind!=0` samples while the decoder expected
  them in the stream; fixed by including `kind=1` non-fallback blobs in the neural stream
  (decoder emits them raw). (3) `tiny_legacy.pod5` failed because the P5MD blob table
  `reserved` u16 (VBZ version) was zeroed; fixed by storing `bi.reserved` and using
  `vbz_compress_legacy_le_into` when `reserved==1`. (4) `-O2` SIGBUS on `tiny_vbz.pod5` was
  caused by `read_sigma` dividing by zero for a zero-sample read; fixed with an `n==0` guard
  (`{1,0,1}`). (5) Added `SfStats.out_bytes` / `sf_last_out_bytes` so CLI decode reports raw
  output bytes. All four POD5 fixtures (`tiny_vbz`, `tiny_fallback`, `tiny_uncompressed`,
  `tiny_legacy`) and tiny ONTR round-trip byte-exactly at `-O2` and under ASan/UBSan (only the
  fixed div-by-zero was reported before the fix).
- **SF corpus results (root CLI, 4T, host load 25–35).** `signal_subset.ontr` (ss_128, lr
  0.003, bias 0): **55,681,095 B** (3 blocks, 64 MiB, 6.4467 b/s, -6.94% vs VBZ 59,830,803,
  -6.04% vs FLAC -8 59,259,707, -0.73% vs SCM3 56,092,001); enc 29.7 s (4.7 MB/s) / dec 30.2 s
  (4.6 MB/s); SHA-256 `b647f6ca…` matches. `plasmid_556.pod5` (fast64, lr 0, bias 0):
  **502,598,132 B** (92 blocks, 6.1468 b/s, -9.28% vs VBZ 553,997,927, -9.21% vs FLAC -8
  553,602,435, -1.78% vs SCM3 511,722,541); enc 179.0 s (3.1 MB/s) / dec 192.4 s (2.9 MB/s);
  SHA-256 `342d303b…` matches. `chrom_acc_576.pod5` (chrom_128, lr 0.003, bias 0):
  **226,801,532 B** (74 blocks, 6.4169 b/s, -7.34% vs VBZ 244,780,185, -6.50% vs FLAC -8
  242,558,776, -1.47% vs SCM3 8M 230,175,242, -1.10% vs SCM3 64M 229,329,414); enc 83.3 s
  (2.9 MB/s) / dec 97.0 s (2.5 MB/s); SHA-256 `98e2130d…` matches. `plasmid_556.pod5` QAT 384×3
  (lr 0.010, bias 15): full-corpus run cancelled after ~9.5 min wall / 33 CPU min at 4T under
  load (prototype 710.8 s at 8T, 500,577,583 B; expected root ~500,577,611 B with +28 B SFMD
  params/P5MD v2 wrapper); `tiny_vbz.pod5` with QAT 384×3 lr 0.010 bias 15 round-trips
  byte-exactly (222,019 B container, model 219,001 B, lr_x 1000, bias_mode 15) and the model
  selftest passes. Exact deltas vs prototype: plasmid fast64 +28 B (SFMD
  version-2 params +12 B, P5MD v2 wrapper +16 B); chrom +23 B; signal_subset +318 B (ONTZ
  framing for 3 blocks + SF01 header/model params/ONTR header).
- **SF limitations.** Block-level `decode_into` decodes only SF01 block 0 (model + header
  present); later SF01 blocks and POD5 blocks are not standalone-decodable; `verify`/random
  access are not supported for multi-block SF containers; POD5 SF `info` `raw_bytes` is the sum
  of block raw lengths (P5MD + P5FB + SFMD + P5SG), not the original POD5 file size; SF
  encode/decode require file paths (stdin rejected); `--profile`/`--verify`/`--index`/`--ref`
  are rejected with `--codec signal-sf`.
- **Tests.** New `tests/sf_tests.blood` (4 tests: codec mapping + model selftest; ONTR CLI
  round-trip with model, block-level decode, info plain/JSON, multi-block, lr/decay/bias,
  model-missing exit 2, bad model exit 1, info --deep exit 2, corruption exit 1 + no partial
  output; POD5 CLI round-trip on all four fixtures + lr/decay/bias + info; bench/model/flag
  checks). `tests/bam_tests.blood` updated for BAMZ v4 (model 1,134,384, payload version 4,
  CLI round-trip); `tests/verify_container_tests.blood` and `tests/container_tests.blood`
  invalid-codec cases updated from 12 to 14; `src/io.blood` selftest adds "signal-sf codec
  mapping". Rebased onto Wave 2D2 (FQZ6, codec 12) with both codecs coexisting; final root
  gates: `blood check` ok; `blood lint` 0 findings; `blood test` **231/231**; `blood build -o
  build/ontzip` ok, `build/ontzip` 6,787,459 B sha256
  `de8666ffa698f80bf6f1520561e5ec126c7546d21c5e3fee5ad1027cd0dd36ae`; `./build/ontzip selftest`
  **30/30**; `make linux` ok, `build/ontzip-linux` 6,524,456 B static x86-64 ELF sha256
  `c65e4af80af62c2635bc5ffbd490fe00240794148faa6434510d6d5c12313338` (runtime on x86-64 Linux
  unverified locally). Conformance/red-team/fuzz suites were not rerun for Wave 2E.

### 12.8 Wave 2G1 — VCF3, CRAM v2, BEDZ v2 integration

> Superseded for current VCF writers by Wave 6C VCF4 (see end of this file and
> `experiments/vcf4/RESULTS.md`). VCF3 remains decode-only legacy.

- **VCF3 (`--codec vcf`, codec ID 6, payload `VCF3` version 1, `VCFR` fallback).** Replaced
  `src/vcf/codec.blood` with the VCF3 codec adapted to root namespaces (`ontzip.vcf.codec`,
  `ontzip.codec.CodecError`, `ontzip.vcf.rans`, `ontzip.bam.zstd`); removed the local `VcfError`
  enum. `src/vcf/rans.blood` now has a 48-entry cost vector with `col`/`col_cost` fields and
  per-column cost tracking. `src/vcf/stream.blood` `VcfIn.next_block` cuts at the first newline
  at or after `block_size` (matching the block splitter used for the corpus measurements);
  `last_newline` removed. VCF3 keeps the VCF2 rANS core and adds named zstd-19/raw side streams,
  long REF/ALT (>64 B), INFO strategies (derived END/SVLEN, ANN split, RNAMES 122-bit UUID
  packing, ClusterIDs/ExactMatchIDs/REFWIDENED, generic `i:<KEY>`), ID prefix/number/suffix
  coding, and 32 MiB-tuned contexts. Root CLI results: GIAB 32 MiB **21,031,080 B payload /
  21,033,368 B container** (35 blocks, 28.7272 bits/record; -79.440% vs BGZF, -0.745% vs VCF2,
  -68.367% vs zstd -19); GIAB 64 MiB **20,899,323 / 20,900,523 B** (18 blocks, 131,757 B /
  -0.626% payload vs 32 MiB); HG002 SV Tier 1 v0.6 **10,472,235 / 10,472,603 B** (5 blocks,
  1131.95 bits/record; -59.311% vs BGZF, -60.691% vs VCF2, -34.669% vs zstd -19); HG002 SUP WF
  SV **20,640,695 / 20,641,831 B** (17 blocks, 4611.54 bits/record; -53.130% vs BGZF, -86.118%
  vs VCF2, -25.416% vs zstd -19); all SHA-256 verified. Bench GIAB 32 MiB: 1T enc 163.8 / dec
  175.0 MB/s, 4T enc 443.7 / dec 559.5 MB/s, RSS 1,426.7 MB; streaming 4T GIAB enc 2.73 s
  (424.6 MB/s) / dec 4.24 s (273.8 MB/s); Tier 1 enc 7.35 s / dec 0.48 s; SUP enc 5.08 s / dec
  1.30 s. VCF1 magic is removed and VCF1 archives are not decodable. 14 tests in
  `tests/vcf_tests.blood` (VCF3 magic, cost 48, SV/structured INFO, multi-block/stats,
  corruption, helper primitives).
  - **Rejected / not done (VCF3):** larger rANS contexts (POS 8192 with region&15/prev_bucket15,
    QQ prevhi>>4 + region&7, CLS 64, indel order-6) improved single-block to 20,658,699 B but
    32 MiB blocks were 21,159,219 B (worse than the tuned 21,031,080 B) because of per-block
    model warmup; rejected for the 32 MiB metric. QQ prevhi variants (+prevhi_b4/b8/b16/b64,
    prev2hi, (gt,bi,prevhi)), extra POS contexts (prev_snp/chrom/wavg), SNP prev_refbase
    context, and QQ lo + gt/bi/region contexts were all worse or negligible; not applied.
    REF/ALT xz -9 saved ~325 KB on Tier 1 REF+ALT (4,359,796 / 1,803,640 B vs zstd-19
    4,627,066 / 1,861,639 B) but LZMA/brotli are not linked; custom greedy LZ, 2-bit DNA packing
    + zstd, and order-4/6/8 adaptive base models were worse than zstd-19 on Tier 1 REF/ALT;
    reference-aware REF/ALT delta coding needs full GRCh37/38 FASTA (not downloaded); Tier 1
    INFO numeric models not implemented; zstd-22 on REF/ALT saved only ~28 KB / ~2 KB; tandem-
    repeat transform found only 44 KB on Tier 1 REF.
- **CRAM v2 (`--codec cram`, codec ID 11, payload `CRAM` version 3).** Ported
  `cram_native.c`, `cram_codecs.c`, `cram_md5.c`, `cram_gzip.c`, and `cram_codecs.h` (signature
  adds `content_id`) into `src/cram/`. Root `src/cram/stream.blood` uses level 6; `cram.blood`
  exposes the level parameter; added a level-9 round-trip test via `encode_handle`. CRAM v2 adds
  dynamic-Huffman DEFLATE (hash3 lazy LZ77, stored/fixed/dynamic block selection, level 6 chain
  128 / level 9 chain 1024), MD/NM omission and regeneration for mapped reads with sequence
  (verbatim fallback for unmapped, `l_seq==0`, N/N, off-end, non-ACGTN, deletion beyond
  reference), `RG:Z` omission via `DS_RG`, feature-encoding fixes (single-base insertions `'i'`
  + `DS_BA`, multi-base insertions `'I'` + `DS_IN` + NUL, soft clips `'S'` + `DS_SC` + NUL,
  `l_seq==0` synthetic QS 255), rANS variant pruning keyed by content id (QS order-1 only plus
  RLE when adjacent-equal run fraction >= 50%; FP order-0 only; SC/IN order-1 with RLE/pack;
  FC/BS/DL/BA/RN/tags full search), rANS-only selection for QS/FP/FC/BS/DL/BA, and decode speed
  work (padded input buffers, branchless rANS renorm, precomputed row pointers, fast 32-way
  order-0/1 paths, cached block pointers, zero-copy span decode, direct QS copy, buffered
  reference load 1 MB chunks, unrolled MD5, slicing-by-8 CRC32, fast SAM formatting). Root CLI
  results (level 6, 8 MiB blocks): tumor **109,228,327 B stream / 109,229,271 B container** (14
  blocks, 3.8924 b/base; -0.892% vs samtools default 110,211,085 B, -3.704% vs CRAM v3
  113,430,267 B); normal **47,817,698 / 47,818,130 B** (6 blocks; -0.805% / -3.449%); demo
  **39,451,337 / 39,451,705 B** (5 blocks; -26.856% / -4.747%). Writer->htslib record SHA-256:
  tumor `6dfe71de…`, normal `7c707cf8…`, demo `557f9e54…`; `samtools quickcheck` ok all.
  htslib->reader full SAM SHA-256 matches `samtools view --no-PG -h -T ref` on all three (tumor
  `dc516cf2…`, normal `fb520c2a…`, demo `7261aa72…`). Root `bench --codec cram` on tumor
  (single-threaded): enc 38.4 MB/s, dec 464.8 MB/s, RSS 906.8 MB. Level 9 optional via native
  API (`encode_handle`/`cram_encode_handle`); codec-level tumor L9 109,136,964 B (3.8892
  b/base). 4 tests in `tests/cram_tests.blood`; `tests/fixtures/cram/sample.sam` updated to the
  v2 writer tag order (MD before NM).
  - **Rejected / not done (CRAM v2):** aggressive rANS pruning for FC/BS/DL/BA/RN saved encode
    time but increased demo by +1,937 B (FC +1,764, RN +122, BS +51); reverted. Forcing SC to
    rANS-only increased demo by +76,482 B (2 gzip-winning blocks); reverted to auto. Chunk size
    4000/40M gave tumor 109,325,489 B vs 109,228,327 B at default 2000/20M (+97 KB); default
    retained. Level 9 as default was rejected (tumor -91,363 B but encode user time 10.05 s vs
    6.31 s); kept optional. Dynamic gzip is slightly behind zlib6 on MMZ/MLB/MDZ/FP (e.g. MMZ
    1,904,506 vs 1,888,757; MLB 3,868,615 vs 3,822,937; MDZ 572,435 vs 568,682) but zlib is not
    available on the Linux static target. rANS stripe (flag 9) not added; AP block discrepancy
    (~8.5 KB on tumor) unresolved.
- **BEDZ v2 (`--codec bed`, codec ID 10, payload `BEDZ` version 2).** Replaced
  `src/bed/codec.blood` with the BEDZ v2 codec adapted to root namespaces (`ontzip.bed.codec`,
  `ontzip.codec.CodecError`, `ontzip.vcf.rans`, `ontzip.bam.zstd`); removed the local `BedError`
  enum; appended `encode_into`/`decode_into` wrappers. BEDZ v2 adds rich models (BED3 START
  context `(pb7,p2b7,plb7,changed)` 1024 ctx + extra mode 1; end-derived DNA START
  `(pb7,ema4,plb7,currl7,changed)` 16,384 ctx + extra mode 2; v1-like `(pb7,avg4,changed)` 256
  ctx below `RICH_MIN_LINES = 100,000` lines per block; DNA rich context `(prev,prev2,prev3,
  prev4,first,idx,len7)` 186,624 ctx; DNA_ALT paired alt column with alt length bucket tree 256
  ctx, SNP alt base 125 ctx `(ref_code,last_ref,last_alt)`, non-SNP prefix/suffix trees + mid
  bases; order-2 DICT when rich and `1 < dict_size <= 64`; derived `D_SUB2`/`D_SUB3`/`D_PCT`;
  gap mode selection for START). Root CLI results (32 MiB blocks; BEDZ container / root ONTZ
  container): GIAB **10,745,551 / 10,745,826 B** (5 blocks; -66.090% vs zstd -19, -73.814% vs
  gzip -9, -67.502% vs bgzip -l 9, -5.236% vs v1); pileup **7,133,924 / 7,134,583 B** (13
  blocks; -81.561% vs zstd -19, -86.764% vs gzip -9, -84.635% vs bgzip -l 9, -87.249% vs
  original BGZF, -32.234% vs v1); draft 1,213,935 / 1,214,018 B; trf 963,064 / 963,147 B; calls
  962 / 1,045 B; v4.2.1 1,214,448 / 1,214,531 B; sv_tier1 119,525 / 119,608 B. All 7 files
  SHA-256 match and beat gzip -9, bgzip -l 9, and zstd -19. Root ONTZ adds 83 B for 1 block,
  275 B for 5 blocks, 659 B for 13 blocks (83 + 48*(nblocks-1)). Root `bench --codec bed` (4T):
  GIAB enc 193.0 / dec 259.4 MB/s, RSS 412.1 MB; pileup enc 454.5 / dec 719.1 MB/s, RSS
  1,051.3 MB. BEDZ v1 archives are not decodable by v2 (`BadVersion`). 20 tests in
  `tests/bed_tests.blood` (added arithmetic derived rules, rich models/DNA alt/dict 100k-line
  test, gap mode/container version).
  - **Rejected / not done (BEDZ v2):** top-k extra tree schemes for START were ~6.214–6.231
    bits/line vs v1 6.217 (no meaningful gain). `COUNT_LIMIT` sweep on GIAB gap mode: 256 ->
    10,927,992 B; 512 -> 10,892,063; 1024 -> 10,882,221; 2048 -> 10,884,377; 4096 -> 10,892,626
    (kept 1024). Rich END context `(prev_len,prev2_len,prev_delta,changed)` 1024 ctx was slightly
    worse than v1 128-ctx END on BED3 (v4.2.1 +384 B, trf +23 B); reverted. Updating
    `prev2_bucket` for rich BED3 START was +82 B trf, +25 B v4.2.1, +9 B draft; reverted.
    prev5 ref base context saved -29.4 KB vs prev3 but only -5.8 KB vs prev4 for 2× model memory
    (12 MB vs 6 MB); prev6 was worse (-28.3 KB) with 72 MB; kept prev4. Order-2 DICT on
    near-constant pileup col17 costs 11,999 B vs ~5 KB with order-1 (~7 KB potential, not
    fixed). Rich extra model for end-derived START gave no gain (mode 1) or only -571 B (mode 2);
    kept mode 2. EMA8/mean16/mean32 START contexts were worse than EMA4+plb (-16.4 / -23.4 /
    -16.3 KB vs -28.0 KB). Gap vs delta mode on GIAB: delta slightly better (9.3522 vs 9.3563
    bits/line); on sv_tier1 gap is much better (START 77,237 -> 42,429 B).
- **Registry, tests, gates.** `src/platform/registry.blood`: VCF payload magics `["VCF3","VCFR"]`,
  format_version 3, MagicDef `VCF3` version 1 (replaces `VCF1`); BEDZ format_version 2,
  MagicDef version 2; descriptions updated. `src/io.blood` selftest checks BEDZ compat 2 and
  VCF3 magic/compat; `tests/platform_tests.blood` updated for BEDZ compat 2, VCF3 magic, and
  format_version checks. Full suite **242/242** (vcf_tests 14, bed_tests 20, cram_tests 4),
  selftest **33/33**; `blood check` ok; `blood lint` 0 findings; `blood build -o build/ontzip`
  ok; `make linux` ok. Conformance/red-team/fuzz suites were not rerun for Wave 2G1.

### 12.9 Wave 2G3 — FQZ9 fastq-nn codec integration

- **Codec swap.** Replaced root codec 12 FQZ6 with FQZ9 from the Wave 3 FQZ9 handoff:
  `src/ffi/fqz6_qual.c` -> `src/ffi/fqz9_qual.c`, `src/ffi/fqz6_model.h` ->
  `src/ffi/fqz9_model.h`, and `src/ffi/model.h`/`featstate.h`/`rc.h` updated to the FQZ9
  versions (FQ8M/FQ7M model loader with 4 layers and 192 max features, 160 causal features,
  64-bit range coder with 20-bit totals). `fqz9_qual.c` drops the experiment's xz helpers
  (`fqz9_xz_compress`/`fqz9_xz_decompress`/`fqz9_cpu_ns`) and liblzma include; the root archive
  keeps the zstd -19 model container (`[u32 raw_len LE][zstd frame]`) for the Linux static
  build. Added `fqz9_default_model_len`/`fqz9_default_model_copy` embedding
  `models/gm_fast2_dim2n_h192_all.bin` (503,093 B raw) in `src/ffi/fqz9_model.h`. Added
  `model_free` and bounds checks to `model.h` (D/H/Hpad <= 4096, nfeat <= 192, fidx < 160,
  embedding bytes <= 64 MiB, gmean lengths <= 65536, xbuf end <= Dpad) so malformed embedded
  models fail cleanly instead of over-allocating or reading out of bounds, plus scalar
  `dot4_*` fallbacks in the non-NEON branch so `make linux` (x86-64) compiles (the experiment
  header only defined them under `__ARM_NEON`).
- **Blood/CLI wiring.** `src/bam/zstd.blood` FFI declarations renamed `fqz6_*` -> `fqz9_*`
  (still extending the existing `ontzip.bam.zstd.ZstdC` service); `package.blood` c_sources and
  FFI symbols updated. `src/fastq/nn_codec.blood`: `NN_MAGIC = b"FQZ9"`, version 1, same
  section layout and mapping A container (STORE chunks of the archive, default 8 MiB, footer
  index); `qcap = total_bases * 2 + 65536 * T` for the T streams. `src/platform/registry.blood`:
  codec 12 payload magic `FQZ9`, format_version 2, MagicDef `FQZ9` version 1; `src/platform/
  info.blood` reports `format.payload_magic=FQZ9`; `src/io.blood` alias `fqz6` -> `fqz9`,
  selftest magic check `FQZ9`, help text updated; `src/corpus/archive.blood` alias updated.
  FQZ6 archives are not decodable (magic replaced by FQZ9; documented like VCF1/BEDZ v1/BAMZ
  v2-v3 version bumps). Models in `models/`: `gm_fast2_dim2n_h192_all.bin` (503,093 B),
  `zymo_fast2_dim2n_h192_all.bin` (487,298 B), `16s_fast2x2_h192_all.bin` (486,782 B); old
  `gm_h320c.bin`/`zymo_h320.bin`/`16s_h320.bin` removed.
- **Model container deviation.** Root keeps zstd -19 instead of the handoff's xz -9e: gm
  342,289 B vs xz 338,412 (+3,877), zymo 327,147 vs 324,768 (+2,379), 16s 325,421 vs 320,372
  (+5,049). Root archive sizes are 77,103,159 / 155,628,757 / 287,297,223 B vs handoff xz
  archives 77,099,282 / 155,626,378 / 287,292,174 B; ONTZ containers add 48 + 64 × blocks bytes
  (10 / 19 / 35 blocks) = 77,103,847 / 155,630,021 / 287,299,511 B.
- **Results (root CLI, 4T, 8 MiB chunks).** gm24631: **77,103,847 B** container (5.0144 b/b,
  3.199x; -5.81% vs FQZ5 81,856,090, -9.37% vs SPRING 85,078,528, -22.00% vs zstd -19,
  -30.81% vs gzip -9; enc 256.6 s (0.961 MB/s, RSS 1.29 GB (1,292,320,768 B)), dec
  230.3 s (1.071 MB/s, RSS 0.91 GB (914,046,976 B)); SHA-256 `417e1b94…` match; verify
  10/10, info --deep 3,886 records / 123,012,560 bases). zymo: **155,630,021 B** (3.9190 b/b,
  4.573x; -7.43% vs FQZ5 168,120,059, -15.31% vs CoLoRd 183,765,606, -24.99% vs SPRING
  207,489,536, -27.55% vs zstd -19, -43.08% vs gzip -9; enc 545.6 s (1.305
  MB/s, RSS 3.93 GB (3,925,458,944 B)), dec 505.8 s (1.407 MB/s, RSS
  2.34 GB (2,339,258,368 B)); SHA-256 `4fb5bda6…` match; verify 19/19). 16S: **287,299,511 B** (4.4838
  b/b, 3.617x; -5.75% vs FQZ5 304,824,907, -7.52% vs CoLoRd 310,677,652, -17.62% vs SPRING
  348,765,696, -28.41% vs zstd -19, -42.90% vs gzip -9; enc 1049.3 s (0.990
  MB/s, RSS 4.42 GB (4,420,730,880 B)), dec 934.2 s (1.112 MB/s, RSS 3.13 GB (3,130,064,896 B));
  SHA-256 `d8ea3349…` match; verify 35/35). Quality coder bits/qual unchanged from the handoff:
  gm 3.3126, zymo 3.4753, 16S 3.6370. FQZ8 fast2 model sanity: `gm_fast2_h192_all.bin`
  encodes/decodes `sample.fastq` byte-exactly under the FQZ9 coder. Mismatched model: 16S
  model on the gm sample fails cleanly with `CodecError.Invalid { reason: quality byte outside
  model alphabet }` and no output file (root CLI exit 1 per its documented codec-error
  contract; the standalone FQZ9 experiment CLI exits 3).
- **Tests/gates.** `tests/fastq_nn_tests.blood` updated for `FQZ9` magic, new model filenames,
  and `fqz9` alias; `src/io.blood` selftest magic check updated to `FQZ9`. Full suite
  **257/257**, selftest **33/33**; `blood check` ok; `blood lint` 0 findings; `blood build -o
  build/ontzip` ok; `make linux` ok. Final binaries: `build/ontzip` 8,488,147 B sha256
  `4014baef…`; `build/ontzip-linux` 8,427,592 B static x86-64 ELF sha256
  `b4ae1f3c…`. Conformance/red-team/fuzz suites were not rerun for Wave 2G3.

## Wave 2G4 — SF v3 signal codec (2026-12-28)

- **Ported v3 codec changes** (`src/ffi/sf_{feat,codec,api,api_impl,block_impl}.{c,h}` from
  `experiments/sig-frontier-v3/proto/`): NF 128 features (104..127), QAT-pf per-feature input
  scales (`Model.inv_s_in` = `1/s_in[j]` when any feature `s_in` differs from 1/16 by >1e-6,
  else 16.0f), fullW output-layer online adapter (`AdaptState.W`, `ad_lr_w_x1e9`,
  `ad_group_mode`, no basis file), static 144×8 uint16 eb table (2304 B, `sf_eb_train` /
  `sf_eb_table_set` / `sf_eb_table_clear`, range-coded eb bits when active, raw BitW/BitR
  fallback for SFB1), 16-bit h3 output layer K=2 for h3>0 models (h3==0 keeps int8 output
  layer), bias modes 17..23, and `model_plasmid_v3.sfm` (SFM3 nf=128 h=384,384,384, 452,016 B
  raw, per-feature `s_in`). Skipped SFM4/SFM5/h4, rank basis adapter, and bias variants 1–4
  (not needed for v3d; root keeps its existing embedded `m->rank` adapter and bias variant 0).
- **Vendored LZMA SDK** (`third_party/lzma-sdk/`, 14 files from 7zip `C/`; `lzma_prefix.h`
  prefixes all SDK globals to `ontzip_lzma_*`; `src/ffi/sf_lzma.{c,h}` amalgamates
  CpuArch/LzFind/LzmaDec/LzmaEnc with `Z7_ST`, LZMA_Alone format = 5-byte props + 8-byte LE
  uncompressed size + stream, fixed props level=9 dictSize=10240 lc=0 lp=0 pb=2 algo=1 fb=48
  btMode=0 numHashBytes=5 mc=0 writeEndMark=0 numThreads=1). Model pack codec 2 = LZMA_Alone
  (codec 0 raw, codec 1 zstd-19; smallest wins). Stored model sizes: fast64 35,915 B (raw
  45,904), qat384 192,661 (442,704), ss_128 57,030 (78,424), chrom_128 61,148 (84,216), v3
  270,750 (452,016). Determinism verified across clang -O0/-O2/-O3 on macOS; all symbols
  prefixed on arm64 and x86_64-linux-musl. Rosetta/x86-64 execution hangs on this device and
  Docker is unavailable, so Linux runtime is unverified locally.
- **Container format changes.** SF01 version 2 (36-byte header: flags bit0 model, bit1 header,
  bit2 eb table; `ad_lr_w_x1e9` at 28, `ad_group_mode` i8 at 32; model then 2304-byte eb table
  then 16-byte ONTR header). SFMD version 3 (32-byte header: model_len, lr_x, decay_x,
  bias_mode, `ad_lr_w_x1e9` at 24, `ad_group_mode` i8 at 28, model pack at 32) plus SFEB block
  (version 1, 12-byte header + 2304-byte table) in POD5 containers. P5SG version 2 (16-byte
  header + zstd-19 compressed SFB1 header + streams) when smaller, else version 1. Decoders
  accept SF01 v1/v2, SFMD v1/v2/v3, model codecs 0/1/2, and P5SG v1/v2. CLI adds
  `--sf-ad-lr-w F` (0..1 → ×1e9) and `--sf-ad-group-mode N` (-1..23); `--sf-bias-mode` range
  extended to 0..23; `info` prints `ad_lr_w_x1e9`/`ad_group_mode`. SFB1/F5Z3/B5Z3 reset eb and
  adapter state at entry and keep the legacy SFB1 payload format.
- **Full-corpus root CLI results** (v3 codec; post-rebase rerun on `f1439ae`, 4T for the three
  smaller runs, 8T for plasmid v3; host load 5–7; all decoded SHA-256 match the corpora and
  all sizes/container SHAs are byte-identical to the pre-rebase run):
  - `plasmid_556.pod5` + `model_plasmid_v3.sfm` (lr 0, decay 0, bias 0, ad_lr_w 1e-6,
    ad_group_mode 1): **498,773,529 B** (93 blocks, 6.09998 b/s; -9.97% vs VBZ 553,997,927,
    -9.90% vs FLAC -8 553,602,435, -2.53% vs SCM3 511,722,541, -0.74% vs v2 fast64); rc
    412,434,740, eb 84,915,757, model 270,750, x0 1,454; enc 2889.1 s (48.2 min), dec
    2873.7 s (47.9 min); container SHA-256 `8146a4c7…` identical to pre-rebase; decoded SHA-256
    `342d303b…` ✓. Target 6.10 b/s = 498,774,846 B; root is
    1,317 B below target.
  - `plasmid_556.pod5` + `model_fast64.sfm` (lr 0): **502,486,508 B** (93 blocks, 6.1454 b/s;
    -9.30% vs VBZ, -9.23% vs FLAC -8, -1.80% vs SCM3); rc 416,382,530, eb 84,915,757, model
    35,915; enc 80.3 s (6.9 MB/s) / dec 85.8 s (6.5 MB/s), RSS 3,984/2,101 MB; SHA
    `342d303b…` ✓.
  - `signal_subset.ontr` + `model_ss_128.sfm` (lr 0.003): **55,669,815 B** (3 blocks, 6.4454
    b/s; -6.95% vs VBZ 59,830,803, -6.06% vs FLAC -8 59,259,707, -0.75% vs SCM3 56,092,001);
    rc 46,255,659, eb 9,336,060, model 57,030; enc 12.7 s (10.9 MB/s) / dec 13.6 s (10.2 MB/s),
    RSS 369/214 MB; SHA `b647f6ca…` ✓.
  - `chrom_acc_576.pod5` + `model_chrom_128.sfm` (lr 0.003): **226,750,552 B** (75 blocks,
    6.4155 b/s; -7.37% vs VBZ 244,780,185, -6.52% vs FLAC -8 242,558,776, -1.49% vs SCM3 8M
    230,175,242, -1.12% vs SCM3 64M 229,329,414); rc 188,542,185, eb 38,033,461, model 61,148;
    enc 52.9 s (4.6 MB/s) / dec 53.2 s (4.6 MB/s), RSS 1,797/870 MB; SHA `98e2130d…` ✓.
- **Deviations vs v3 prototype binary** (`sig-frontier-v3` handoff): plasmid v3 +1,185 B
  (model pack +1,149 B [270,750 vs 269,601] + SFMD v3 header +20 B + P5MD v2 wrapper +16 B;
  rc/eb identical); plasmid fast64 -466 B (model pack -502 B [35,915 vs 36,417] + framing
  +36 B; rc/eb identical); chrom +556 B (model pack -745 B + framing +36 B + rc +1,274 B; eb
  identical); signal_subset +226 B (model pack -807 B + framing +344 B + rc +689 B; eb
  identical). The small rc deltas on the two lr=0.003 runs are consistent with FP
  contraction/rounding differences in the adaptive bias update between the prototype binary
  and the root build; root's `bias_update` matches the prototype source exactly and all
  round-trips verify. The prototype's xz/LZMA2 model codec 2 was replaced by vendored
  LZMA_Alone codec 2 to avoid a liblzma dependency on the static Linux target.
- **Tests and gates.** `tests/sf_tests.blood` now has 5 tests (added v3 adapter ONTR/POD5
  round-trips, adapter flag range validation, and model codecs 0/1/2 via
  `sfb_model_pack`/`sfb_model_load_packed`); updated stored model sizes (fast64 35,915, qat384
  192,661) and SF01 v2 flags 7. Final gates: `blood check` ok; `blood lint` 0 findings;
  `blood test` **258/258**; `blood build -o build/ontzip` ok, `build/ontzip` 8,538,755 B
  sha256 `390ac454a67c1d6421fa5d0738dbb9fa18c259eeda244f3745403721f34781ab`; `./build/ontzip
  selftest` **33/33**; `make linux` ok, `build/ontzip-linux` 8,504,136 B static x86-64 ELF
  sha256 `04a06ad6630751f1a566f9d1edea13199c70a74e60f991a709828def004ccdc4` (runtime on
  x86-64 Linux unverified locally). Conformance/red-team/fuzz suites were not rerun for Wave
  2G4.

## Wave 2H1 — reliability, conformance, red-team, and ONTC verification (2026-12-28)

Committed as `a488937fc10473118582a0cd0d75754154e99d84` on branch `wave2i` (based on
`48ab869`); 63 files changed (+17,403/-8,354). Author/committer Timmy6942025 only.

- **Gates:** `blood check` ok; `blood lint` 0 findings; `blood test` 257/257; `./build/ontzip
  selftest` 33/33; `make linux` ok; `build/ontzip` 8,405,591 B sha256 `caa7a77b…`;
  `build/ontzip-linux` 8,342,088 B sha256 `65f77421…`. Redteam-wave4 package: `blood check`
  ok, lint 0, test 12/12, build ok, selftest 5/5.
- **Conformance (`docs/conformance/results.json` + `leaderboard.md`):** 62 experiments / 122
  entries / 25 corpora / 0 failures, 0 probe failures; `tools/conformance.py --selftest`
  PASSED (15 corpora, 12 kinds, identity benches incl. `fastq_nn`). 25 corpora (added
  `vcf_tier1`, `vcf_sup`, `bed_giab`, `bed_pileup`, `cram`, `fast5_paf`, `fast5_ssm1`,
  `slow5_test1`, `blow5_uhr`, `blow5_paf`); 12 kinds incl. `fastq_nn`; edge suites BED 12,
  CRAM 17 (+2 extra checks), FASTQ-NN 13, FAST5 6, SLOW5 6. New adapters: bed, cram,
  signal-sf (ss/plasmid/chrom), fastq-nn (gm/zymo/16s), fast5, fast5-sf, slow5, blow5,
  blow5-sf (paf/uhr); auto covers BED; vcf covers tier1/sup; SAM comparison for CRAM against
  `samtools view -h --no-PG -T ref` after stripping MD/NM and sorting optional tags.
- **Key exact sizes:** signal-sf ss 55,681,095 B (6.447 b/sample, 9/9); signal-sf plasmid
  502,598,132 B (6.147 b/sample, 15/15); signal-sf chrom 226,801,532 B (6.417 b/sample,
  15/15); fastq-nn gm 77,691,641 B (5.053 b/base, 13/13), zymo 158,086,592 B (3.981 b/base,
  13/13), 16s 290,276,587 B (4.530 b/base, 13/13); bed_giab 10,745,826 B (14.678 b/line,
  12/12); bed_pileup 7,134,583 B (10.898 b/line, 12/12); cram 109,229,271 B (3.892 b/base,
  17/17 +2/2); fast5_paf 93,610,396 B (5.012 b/byte, 6/6); fast5_ssm1 55,685 B (1.679 b/byte,
  6/6); fast5-sf paf 92,945,118 B (4.977 b/byte, 6/6; historical pre-2G4 SF; final build
  92,943,292 B); slow5_test1 4,048,238 B (1.597 b/byte,
  6/6); blow5_uhr 655,761,223 B (7.292 b/byte, 6/6); blow5_paf 92,604,020 B (7.599 b/byte,
  6/6); blow5-sf uhr 644,904,128 B (7.171 b/byte, 6/6; historical; final build 644,903,446 B);
  blow5-sf paf 91,909,804 B (7.542
  b/byte, 6/6; historical; final build 91,908,126 B); vcf GIAB 21,033,368 B (28.730 b/rec, 19/19); vcf_tier1 10,472,603 B
  (1,131.990 b/rec, 19/19); vcf_sup 20,641,831 B (4,611.798 b/rec, 19/19); ref entries 12/12
  on build `caa7a77b` (16/16 +2/2 each). Build provenance: 14 entries on `caa7a77b` (12 ref +
  fastq-nn zymo/16s), 63 on `92c47e20`, 45 on earlier Wave 1/Wave 2 builds (`03a1caf3` 18,
  `23c5cdbe` 3, `76d9c192` 5, `a3fb584c` 6, `db0f86ea` 2, `e60ffde9` 3, `eac2a34b` 8).
  Heavy entries (`fastq-cons` 1t/4t, `bam2` 4t/ref 4t) and Wave 1 experiments were not rerun
  on the Wave 2H1 build.
- **Red-team / fuzz / audit (Wave 2H1 build `caa7a77b`, full not quick):** corrupt 14/14 codecs
  ok, 0 serious; 26,266 cases = 26,248 `clean_fail` + 18 `accepted_invalid` (bam2); per codec:
  store 3,892; signal 1,178; fastq 1,179; delta 3,901; pod5 1,179; bam 1,179; vcf 4,495;
  bam2 1,178; fast5 1,179; slow5 1,178; bed 2,191; cram 1,179; fastq-nn 1,179; signal-sf
  1,179. fuzz 19/19 targets ok, 0 serious; 1,648 cases = 1,152 file-level + 496 payload-level.
  stream 20/20 ok, 0 serious (18 codecs + large single record + large stream). cross_version
  30/30 golden fixtures (14 codecs + 4 formats + 4 stream + 8 legacy). platform 24/24 probes.
  audit 39 probes = 38 ok + 1 info, 0 defects (was 22 defects before fixes). `serious_total=0`.
- **ONTC 16-member archive:** manifest 16 members, 3 refs; SV VCFs `auto` (BGZF recipe),
  demo.bam bam2, demo_tumor bam v1, demo_normal bam2, giab vcf, pileup bed, zymo/plasmid_basecalls
  fastq-cons, plasmid_556 pod5, uhr blow5, fast5 fast5, CRAM raw. Archive **1,774,404,688 B**,
  sha256 `2e0e5fa7981ce0600fa78452fc80727391c8cda26e4cb5c4dedbcd1fe6880189`; encode 1,639.68 s
  real / 2,706.13 s user, max RSS 3,213,377,536 B (peak footprint 3,155,168,256 B); 229,049
  chunks, 307 blocks, unique 2,577,878,875 B, dup_saved 94,548,520 B, chunk_refs 243,685,
  blocks_raw 2,577,878,875 B, blocks_comp 1,768,036,089 B, meta_raw 8,919,218 B, meta_comp
  6,368,503 B. `corpus verify`: OK (16 members), SHA-256 match; 834.75 s real / 1,983.14 s
  user, max RSS 3,191,848,960 B, peak footprint 3,146,206,184 B. Member content sizes match
  PLATFORM §16 exactly. Archive is +178,754 B (+0.010%) vs PLATFORM §16's 1,774,225,934 B with
  the same members/chunks/blocks/unique bytes/dedup; difference is compressed block bytes
  (+158,253 B), compressed metadata (+20,501 B) and raw metadata (+9 B), i.e. zstd/metadata
  encoding differences between builds, not content.
- **Bugs found and fixed (14):** codec 13 platform support (`entries_contiguous`,
  `decode_payload_at`, `verify_file` whole-file SF decode); signal-sf multi-block ONTR stdin
  decode spooling; signal-sf multi-block ONTR recover (`recover_sf`); POD5 single read
  >33.5M samples block-size fix; BAM/VCF encode RSS scaling (batch capped at `min(threads,4)`);
  CRAM empty/NUL read names; CRAM all-match records with zero features; CRAM empty header;
  CRAM mate fields (`RNEXT`/`PNEXT`/`TLEN`); CRAM malformed header with NUL bytes; SLOW5
  numeric overflow trap; audit probe expectations updated; headerless VCF detection heuristic;
  long-read FASTQ stdin detection (4 MiB `FASTQ_PEEK_MAX` extension).
- **Docs updated:** `docs/REDTEAM_WAVE4.md` (§11 full Wave 2H1 results, bugs, ONTC, H2
  remaining), `docs/conformance/README.md` (25 corpora, 12 kinds, adapters, edge suites, Wave
  2H1 final results table, red-team section), `docs/conformance/results.json` + `leaderboard.md`
  regenerated. Redteam registry/spec/tools/golden manifest updated; 10 new golden `.ontz`
  fixtures, 5 fuzz repro inputs, and 3 small `.sfm` models (`model_paf_blow5_fast64.sfm`,
  `model_paf_fast5_fast64.sfm`, `model_uhr_fast64.sfm`) committed.

## Wave 4B — random access for FQZ9, FAST5, SLOW5/BLOW5 (2026-12-28)

- **FQZ9 v2 opt-in:** `--random-access`, `--chunk-bases N` (1024..1073741824), or `--index`
  (implies v2); default FQZ9 encode stays v1 for Wave 2H1b conformance compatibility. `--index`
  accepted for codecs 8/9/12; `--random-access` accepted for `fastq-nn`/`fast5`/`slow5` (no-op
  for FAST5/SLOW5) and rejected for other codecs; `--chunk-bases` only with `fastq-nn`.
  Registry marks codecs 8/9/12 `random_access="record"`, MagicDef `FQZ9` version 2, and
  `F5Z2`/`F5Z3`/`B5Z2`/`B5Z3` `record`; `info` reports `access=record` for codecs 8/9/12 and
  `magic=FQZ9 ver=2 access=record` for FQZ9 blocks; `get-region` fails cleanly with
  `region index not available` for codecs 8/9/12.
- **FQZ9 v2 archive:** magic `FQZ9`, version 2, varints `raw_len`, `n_reads`, `total_bases`,
  `n_chunks`, `model_len`, model section once, chunk table (`n_chunks` × 48 B: `first_read`,
  `n_reads`, `raw_off`, `raw_len`, `body_off`, `body_len`), independent chunk bodies with
  fresh SMix/range-coder state (default target 1,048,576 bases per chunk, at least one read
  per chunk). `encode_into` remains v1; `decode_into` dispatches v1/v2; v1 archives remain
  decodable and `index build`/`get-record`/`get-read`/`get-range` fall back to full-archive
  decode. Full gm v2: 78,225,912 B container (archive 78,225,224 B, 10 blocks, 120 chunks,
  5.0873 b/b) vs v1 77,103,847 B (+1,122,065 B, +1.455%); enc 169.1 s / 1.459 MB/s, dec
  174.8 s / 1.411 MB/s RSS 552,206,336 B, SHA-256 `417e1b94…` match, verify 10/10, sidecar
  106,084 B (3,886 records, 21 ms), get-record 0/1000/2000/3885 908/914/906/540 ms, get-read
  871 ms, get-range 954 ms, all byte-exact. Subset chunk tradeoff: 1M +0.80%, 2M +0.50%,
  4M +0.22%, 8M +0.001%.
- **FAST5/SLOW5 `.oidx`:** inner formats unchanged; `.oidx` sidecars (`dir_mode=full`, flags=3)
  store per-read directories and inner block tables. FAST5 `src/ffi/fast5_v2.h` +
  `h5scan_fast5_adapter.c` add `f5_read_info` (UUID, `signal_bytes`, `n_chunks`),
  `f5_num_reads`, `f5_read_info_at`, `f5_read_chunk_at`; `f5_build_index` reconstructs a
  sparse temp FAST5 from skeleton + verbatim chunks and runs h5scan to map reads to chunks;
  SLOW5 parses header/meta/block headers and stores meta offsets. `get-record`/`get-read`
  decode only the needed inner block(s); FAST5 returns logical raw Signal bytes (int16 LE,
  trimmed to dataset length); SLOW5/BLOW5 returns original record bytes (SLOW5 line or BLOW5
  8-byte size prefix + payload). `get-range` full-decodes the inner stream and slices the
  original file bytes. Results: FAST5 `ssm1.fast5` 55,685 B (sidecar 294 B, 3 reads,
  get-record 127,844 B ×3, byte-exact vs h5py), `single_fast5_v0.6.fast5` 11,025 B (sidecar
  237 B, get-record 21,550 B byte-exact), `multi.fast5` 4,114,215 B (sidecar 3,659 B, 100
  reads/301 chunks, get-record 0/50/99 152,920/32,908/37,650 B byte-exact), PAF 93,610,396 B
  (sidecar 123,955 B, 4,000 reads/5 inner blocks, index 648 ms, get-record 0/1/1234/3999
  345/105/324/101 ms, lengths match h5py dims×2; full decode SHA-256 matches); SLOW5
  `ssm1.slow5` 54,548 B (sidecar 281 B, 3 records, get-record 255,782 B ×3 byte-exact),
  `test1.slow5` 4,048,238 B (sidecar 3,029 B, 100 records, get-record 0/50/99
  305,937/65,912/75,397 B byte-exact), `paf_zstd_svb.blow5` 92,604,020 B (sidecar 117,729 B,
  4,000 records/5 inner blocks, index 11 ms, get-record 0/1/1234/3999 321/320/323/102 ms
  byte-exact). `uhr_rna004_20k.blow5` was not tested.
- **Tests/gates:** `tests/fastq_nn_tests.blood` adds v2 random access (80 reads, `--random-access
  --chunk-bases 1024 --block-size 1024`, archive version 2, index build, get-record 37,
  get-read UUID, get-range 1000/500, verify, v1 fallback index/get-record, `--index` implies
  v2 + sidecar) and option validation; `tests/fast5_slow5_tests.blood` updates
  access/random_access_class and adds FAST5/SLOW5 `--index`/get-record/get-read checks vs
  `chunk_raw`/first data line and a BLOW5 random-access test on
  `exp_1_lossless_zstd_svb_v0.2.0.blow5`. Full suite 260/260, selftest 33/33; `blood check`
  ok; `blood lint` 0 findings; `blood build -o build/ontzip` ok; `make linux` ok. Final
  binaries: `build/ontzip` 8,638,483 B sha256 `79c0de87…`; `build/ontzip-linux` 8,593,320 B
  static x86-64 ELF sha256 `b7562289…`. Conformance/red-team/fuzz suites were not rerun for
  Wave 4B. Caveats: FQZ9 v2 full gm +1.455% vs v1 at 1M-base chunks; SF-selected random-access
  path (F5Z3/B5Z3 with model) unverified on a real SF-selected container (`ssm1`/`multi` SF
  did not select SF, `model_len=0`; PAF SF not tested); `get-range` on FAST5/SLOW5
  full-decodes; `get-region` unavailable; measurements under concurrent host load.

## Wave 4C — bounded peak RSS for FQZ9, FAST5/SLOW5, BAMZ v4, ONTC (2026-12-28)

Rebased onto Wave 4B `954ced0`/`de938a2`; `build/ontzip` 8,705,283 B sha256 `43009e5c…`;
`build/ontzip-linux` 8,668,712 B sha256 `ffa78b76…`; `blood test` 261/261, `selftest` 33/33.
All compressed bytes and SHA-256 values unchanged from baseline `7bf9b08` (`build/ontzip`
8,488,147 B sha256 `4014baef…`); measurements are `/usr/bin/time -l` peak RSS on Apple M4 Pro,
4T, 8 MiB blocks, single runs under concurrent host load.

- **FQZ9:** gm 77,103,847 B `da5cbf01…` enc RSS 1,311,293,440 → 653,377,536 B (-50.2%), dec
  914,046,976 → 778,518,528 B (-14.8%), enc 328.4 s / dec 255.7 s; zymo 155,630,021 B
  `3631127b…` enc 3,941,236,736 → 1,722,040,320 B (-56.3%), dec 2,339,258,368 → 1,697,054,720
  B (-27.5%), enc 662.6 s / dec 671.8 s; 16S 287,299,511 B `3601d4d1…` enc 4,420,730,880 →
  2,362,998,784 B (-46.6%), dec 3,130,064,896 → 2,837,446,656 B (-9.3%), enc 1047.9 s / dec
  927.4 s. Decoded SHAs `417e1b94…` / `4fb5bda6…` / `d8ea3349…` match. Baseline 16S encode
  rerun 4,904,255,488 B under concurrent load. FQZ9 encode uses offset-based raw access
  (`fqz9_qual_encode_mt_off`), exact raw capacity, direct sequence/quality decode, `qbuf`
  retry on `-5`.
- **FAST5/SLOW5:** PAF FAST5 93,610,396 B `01f92b28…` enc 941,031,424 → 582,221,824 B
  (-38.1%), dec 553,893,888 → 223,592,448 B (-59.6%), enc 59.5 s / dec 4.98 s; PAF BLOW5
  92,604,020 B `517d0f12…` enc 899,809,280 → 446,382,080 B (-50.4%), dec 428,195,840 →
  141,361,152 B (-67.0%), enc 62.0 s / dec 5.70 s; uhr BLOW5 655,761,223 B `7c58537a…` enc
  3,046,998,016 → 1,293,090,816 B (-57.6%), dec 3,086,958,592 → 205,701,120 B (-93.3%), enc
  436.8 s / dec 54.4 s. Decoded SHAs `06bc10ba…` / `10e12464…` / `bce9ba28…` match. Streaming
  encode reads input via fd and writes ONTZ STORE blocks through `StoreWriter`; streaming
  decode uses `StoreReader` with in-memory fallback when `verbatim_len > 0`; stdin copied to a
  temp file for FAST5/SLOW5. New test `fast5 slow5 stdin stdout streaming roundtrip`.
- **BAMZ v4:** tumor 93,540,363 B `73a2eb8a…` enc RSS 1,026,555,904 → 889,356,288 B (-13.4%),
  dec RSS 838,762,496 B (new; baseline dec not remeasured), enc 1369.6 s / dec 1122.1 s;
  decoded BAM `a1258890…` matches. Encode uses C alloc-handle API
  (`bamz2_container_encode_alloc`/`bamz2_buf_*`) and `write_b4_framed`; decode writes blocks
  directly into caller `out` and applies global dedup on views.
- **ONTC create:** baseline `/tmp/w2o_base.ontc` 1,774,307,106 B `c1a6a390…` RSS 3,018,342,400
  B / 1772.3 s; new `/tmp/w2o_new2.ontc` 1,774,307,106 B `c1a6a390…` RSS 3,139,567,616 B /
  1703.6 s; byte-identical archive (16/16 members verify OK). Member-level reductions: zymo
  FQZ5 cons create 1,258,504,192 → 1,099,874,304 B; uhr SLOW5 encode 3,046,998,016 →
  1,293,090,816 B; full corpus create peak did not drop (new 3.14 GB vs baseline 3.02 GB) and
  remains dominated by another member/allocator; reported honestly as a partial result.
- **Rebased verification:** all container and decoded SHAs unchanged: FQZ9 gm 77,103,847 B
  `da5cbf01…` / raw `417e1b94…`; zymo 155,630,021 B `3631127b…` / raw `4fb5bda6…`; 16S
  287,299,511 B `3601d4d1…` / raw `d8ea3349…`; FAST5 PAF 93,610,396 B `01f92b28…` / raw
  `06bc10ba…`; SLOW5 PAF 92,604,020 B `517d0f12…` / raw `10e12464…`; SLOW5 uhr 655,761,223 B
  `7c58537a…` / raw `bce9ba28…`; BAMZ v4 tumor 93,540,363 B `73a2eb8a…` / decoded BAM
  `a1258890…`. Rebased RSS under concurrent verification load (7 heavy jobs): FQZ9 gm
  763,265,024 / 778,452,992 B; zymo 1,735,344,128 / 2,042,183,680 B; 16S 2,328,117,248 /
  2,837,364,736 B; FAST5 PAF 560,906,240 / 223,838,208 B; SLOW5 PAF 400,228,352 / 141,557,760
  B; SLOW5 uhr 1,200,652,288 / 232,292,352 B; BAMZ v4 tumor 914,391,040 / 921,255,936 B.
  Conformance/red-team/fuzz suites were not rerun for Wave 4C.

## Wave 4A — compatibility policy and legacy decode (2026-12-28)

- **Compatibility audit and policy:** `docs/COMPATIBILITY.md` records every ONTZ v1 payload
  magic/version shipped in root history (first commit, current writer vs decode-only, fixture,
  notes), the never-shipped red-team names (`SCM4`, `BAM3`, `VCF2` magic, `PQT1`, `F5Z1`,
  `SLW5`, `BLW5`, `CRM1`, `BED1`), and the long-term rules: frozen container v1 framing,
  append-only codec IDs/magics, monotonic payload versions, current-only writers, retained
  decode-only legacy paths, and a golden fixture for every shipped magic/version.
  `src/platform/registry.blood` registers codec 13 (`signal-sf`, SF v3) and legacy decode-only
  entries for `FQZ6`, `VCF1` (VCF1/VCF2 payloads), `BEDZ` v1, `BAMZ` v2/v3, `FQZ4` v1, `FQZ2`,
  `SKAL`, `SF01` v1, and `SFMD` v2; `compat()` returns `legacy` for those and `ok` for current
  formats.
- **Decode-only legacy paths:** FQZ6 (`src/ffi/fqz6_legacy/`, `src/fastq/nn_codec.blood`),
  VCF1/VCF2 (`src/vcf/legacy_v1.blood`, `src/vcf/legacy_v2.blood`, `src/vcf/codec.blood`),
  BEDZ v1 (`src/bed/legacy_v1.blood`, `src/bed/codec.blood`), and BAMZ v2/v3
  (`src/ffi/bamz2_legacy_v2/`, `src/ffi/bamz2_legacy_v3/`, `src/bam/v2.blood`) are retained
  decode-only. The current encoder never emits them and there are no legacy encode aliases.
  SF v2 payloads (`SF01` v1, `SFMD` v2) are decoded by the SF v3 decoder and marked
  `legacy-decode` in the registry; `P5SG` v1 remains a current writer fallback. FQZ6 archives
  embed their model; the old external FQZ6 model files were not restored and are not needed.
  BAMZ v2/v3 containers encoded with `--ref` require the same reference on decode.
  `src/platform/info.blood` reports archive magic/version for FQZ6/FQZ9 and legacy payload
  versions for VCF1/VCF2, BEDZ v1, and BAMZ v2/v3.
- **Golden fixtures and conformance:** `tests/fixtures/legacy/` contains 48 fixtures (13 legacy
  decode-only, 35 current) with container/raw SHA-256 values in `manifest.json`.
  `tools/legacy_conformance.py` checks container/raw hashes, byte-exact decode at 1T and 4T
  (with `--ref` where required), `info` payload magic/version (or SF metadata), `verify`, and
  registry status, and writes `docs/conformance/legacy_fixtures.json` and
  `docs/conformance/legacy_fixtures.md`. `tests/legacy_compat_tests.blood` performs the same
  checks through `ontzip.platform.api.decode_file` and `registry.compat()`. Shared
  `docs/conformance/results.json` and `leaderboard.md` were not modified (Wave 2H1b owns them).
- **Current-format round-trips unchanged:** CLI encode/decode SHA-256 matches for FQZ1, FQZ4 v2,
  FQZ5, FQZ9 v1/v2, FQZR, VCF3, BEDZ v2, BAMZ v4, native POD5, FAST5, SLOW5, SF v3 (ONTR
  SF01 v2 and POD5 P5MD v2 + SFMD v3 + SFEB v1 + P5SG v2/v1), and CRAM v3 (SAM matches
  `tests/fixtures/cram/sample.sam`); full gm FQZ9 v1 container 77,103,847 B decodes to raw
  SHA-256 `417e1b94…` (encode 105.8 s / 2.33 MB/s, decode 115.3 s / 2.14 MB/s); selftest 34/34
  and full suite 263/263 pass.
- **Gates:** `blood check` ok; `blood lint` 0 findings; `blood test` 263/263; `blood build -o
  build/ontzip` ok; `./build/ontzip selftest` 34/34; `make linux` ok; legacy conformance 48/48.
  Final binaries: `build/ontzip` 10,143,027 B sha256 `0cbad2c8…`; `build/ontzip-linux`
  10,252,136 B static x86-64 ELF sha256 `616a7034…` (runtime on x86-64 Linux unverified
  locally). Binary growth vs Wave 4C baseline (8,705,283 B) is +1,437,744 B (1,129,824 B legacy
  BAMZ v2/v3 models + ~308 KB code/data).

## Wave 2H2b — final-build benchmark re-run and docs reconciliation (2026-12-28)

Pre-5G final build `2112a80` (`build/ontzip` 10,143,027 B sha256 `0cbad2c8…`; `build/ontzip-linux`
10,252,136 B sha256 `616a7034…`; codec outputs unchanged on Wave 5G). Gates: `blood check` ok; `blood lint` 0 findings; `blood test`
263/263; `./build/ontzip selftest` 34/34; `make linux` ok; legacy conformance 48/48. The full
provenance table (container bytes/SHA-256, decoded SHA-256, timings, RSS, status) is in
`docs/BENCHMARKS.md#final-build-provenance`; the headline table is in `docs/SPEC.md` §6.

- **Signal:** SCM3 POD5 plasmid 511,722,541 B `b93dc8f4…` / decoded `342d303b…` (enc 28.54 s,
  dec 7.93 s); chrom 8M 230,175,242 B `7955860b…` / 64M 229,329,414 B `88f35c74…` (decoded
  `98e2130d…`); HG002 8M 449,754,503 B `9268e456…` / 64M 447,939,273 B `cfb61aa2…` (decoded
  `cf1ea546…`); max-mode dispatch `--codec signal`/`signal-scm`/`signal-scm3` at 64M all
  56,092,001 B `f41372f4…` with `SCM3=2` (decoded `b647f6ca…`). SF v3: ss 55,669,815 B
  `3b5c1310…` (decoded `b647f6ca…`; enc 33.85 s / dec 28.70 s); fast64 plasmid 502,486,508 B
  `82efc046…` (decoded `342d303b…`; enc 194.42 s / dec 206.36 s, RSS 3,995,811,840 /
  2,079,571,968 B); chrom_128 226,750,552 B `82308e1b…` (decoded `98e2130d…`; enc 145.71 s /
  dec 119.73 s, RSS 1,528,758,272 / 830,504,960 B); v3 384×3 plasmid 498,773,529 B
  (container SHA `8146a4c7…` from Wave 2G4, not re-hashed by the conformance harness) /
  decoded `342d303b…` verified on the same final binary `0cbad2c8…` by the Wave 2H2a
  conformance run: 15/15 edge cases pass, enc 4169.50 s wall / 23071.24 s CPU / RSS
  2,063,777,792 B, dec 4117.17 s wall / 23235.11 s CPU / RSS 1,569,275,904 B (our own 8T run
  was stopped after 68 min CPU due to shared-machine load).
- **FASTQ:** FQZ9 gm v1 77,103,847 B `da5cbf01…` / decoded `417e1b94…` (enc 301.10 s / dec
  235.26 s, RSS 748,945,408 / 636,846,080 B); FQZ9 v2 gm 78,225,912 B `78fc70eb…` + sidecar
  106,084 B (enc 182.43 s, RSS 625,541,120 B); FQZ9 zymo 155,630,021 B `3631127b…` / decoded
  `4fb5bda6…` (enc 1438.26 s wall incl. pause / 981.10 s user, RSS 1,723,285,504 B; dec
  427.50 s / 989.39 s user, RSS 1,548,009,472 B); FQZ9 16S 287,299,511 B `3601d4d1…` /
  decoded `d8ea3349…` (enc 750.04 s, RSS 2,041,036,800 B; dec 559.03 s, RSS 2,838,331,392 B);
  FQZ5 zymo 168,120,059 B `a00f37f1…` / decoded `4fb5bda6…` (enc 126.83 s, dec 137.83 s);
  FQZ5 16S 304,824,907 B `3bb13631…` / decoded `d8ea3349…` (enc 291.56 s, RSS 1,105,969,152 B;
  dec 367.35 s, RSS 1,065,844,736 B); FQZ5 gm, FQZ1 8M, FQZ4 v2 64M in the provenance table.
- **BAM/VCF/BED/CRAM:** BAMZ v4 tumor 93,540,363 B `73a2eb8a…` / decoded `a1258890…` (enc
  836.22 s, RSS 928,579,584 B; dec 1874.67 s, RSS 518,930,432 B); BAMZ v1 tumor/normal/demo
  109,754,801 / 48,523,856 / 39,582,837
  B (`7503acf8…` / `e55b99a8…` / `cc1961fa…`; decoded `a1258890…` / `656f95f8…` /
  `cdb6ed56…`); VCF3 GIAB/Tier1/SUP 21,033,368 / 10,472,603 / 20,641,831 B (`e76edfeb…` /
  `6f4504c1…` / `0e383119…`; decoded `de5edef1…` / `acb72e39…` / `787c06c9…`); CRAM v2
  tumor/normal/demo 109,229,271 / 47,818,130 / 39,451,705 B (`31349c66…` / `66fe01dc…` /
  `2b12cce0…`; SAM `dc516cf2…` / `fb520c2a…` / `7261aa72…`); BEDZ v2 GIAB/pileup/draft
  10,745,826 / 7,134,583 / 1,214,018 B (`0e892b1d…` / `7aae3b57…` / `592d2f86…`; decoded
  `8ec49d7a…` / `acff2922…` / `87a06d48…`).
- **FAST5/SLOW5/BLOW5:** FAST5 PAF F5Z2 93,610,396 B `01f92b28…` / decoded `06bc10ba…`
  (enc 86.69 s, dec 3.25 s; sidecar 123,955 B; get-record 0/1/1234/3999 460/152/438/151 ms);
  F5Z3 92,943,292 B `4b7e5d64…` / decoded `06bc10ba…` (enc 125.13 s, dec 34.64 s; -1,826 B
  vs pre-2G4 SF 92,945,118 B); BLOW5 PAF B5Z2 92,604,020 B `517d0f12…` / decoded
  `10e12464…` (enc 72.38 s, dec 3.35 s; sidecar 117,729 B; get-record 410/457/496/125 ms);
  B5Z3 91,908,126 B `8d9ee0ce…` / decoded `10e12464…` (enc 128.45 s, dec 34.41 s; -1,678 B
  vs pre-2G4 SF 91,909,804 B); SLOW5 test1 4,048,238 B `4688041d…` / decoded `f41de08b…`;
  FAST5 ssm1 55,685 B `b9b4c13e…` / decoded `89fac398…`; uhr BLOW5 B5Z2 655,761,223 B
  `7c58537a…` / decoded `bce9ba28…` (enc 301.85 s, dec 41.11 s); uhr BLOW5 B5Z3 644,903,446 B
  `9b350fc2…` / decoded `bce9ba28…` (enc 470.00 s, dec 178.24 s; -682 B vs pre-2G4 SF
  644,904,128 B). BAMZ v4 normal 42,465,081 B `3f11e1f6…` / decoded `656f95f8…` (enc 524.72 s,
  dec 480.34 s; +322 B vs 32 MB handoff 42,464,759 B); BAMZ v4 demo 31,230,633 B `b766a885…`
  / decoded `cdb6ed56…` (enc 360.46 s, dec 367.91 s; +266 B vs 32 MB handoff 31,230,367 B).
  ONTC 16-member archive 1,774,225,934 B `c9351e11…` (create 1712.45 s / 2671.97 s user, RSS
  3,109,175,296 B; verify 1700.84 s / 2437.31 s user, RSS 1,169,358,848 B, OK 16/16; 229,049
  chunks, 307 blocks, unique 2,577,878,875, dedup 94,548,520). Platform checks: see the
  provenance table and Wave 4B/4C sections.
- **Discrepancies corrected:** (1) `--codec signal-scm` / `--signal-mode scm` are aliases for
  max mode (`SEDG` < 24 MiB / `SCM3` >= 24 MiB), not explicit SCM1; SCM1 is decodable and only
  emitted by library `encode_scm_into` (tests), never by the CLI. (2) BAMZ v4 root 8 MiB tumor
  93,540,363 B is +714 B larger than the 32 MB handoff reference 93,539,649 B (the Wave 2E
  "102 B smaller" claim was an arithmetic error). (3) FQZ4 v1 (cm) 81,940,062 B is historical
  and decode-only; current CLI emits FQZ4 v2 64M 85,626,905 B; FQZ9 77,103,847 B is current
  best and meets the Phase 2 < 80 MB FASTQ target on gm24631. (4) ONTC 16-member archive sizes
  vary across builds with identical content/chunks/blocks/unique/dedup (PLATFORM §16
  1,774,225,934 B; Wave 4C 1,774,307,106 B `c1a6a390…`; Wave 2H1 1,774,404,688 B `2e0e5fa7…`;
  final build value in the provenance table). (5) Profile `max`/`archive` BAM selects codec 7
  (`bam2`) at 32 MiB, which now emits BAMZ v4 (not v3); profile `max` ONTR uses explicit SCM2
  64 MiB (same bytes as SCM3 64M, faster decode), while `--codec signal`/`--signal-mode max`
  dispatches SEDG/SCM3.
- **Docs reconciled:** `docs/BENCHMARKS.md` (Wave 2H2b provenance table + Wave 4B section +
  Wave 2E/4A/4C corrections), `docs/SPEC.md` (status/outcome/final build, §6 final-build
  headline table, §7 ledger rows, §8 final-build verification, §9 corrections 88–94),
  `docs/EXPERIMENTS.md` (Wave 2H1/4B/4C/4A/2H2b), `README.md` (strongest results reordered to
  SF v3/FQZ9, FQZ4 v1 historical, test count 263/263), `docs/USAGE.md`, `docs/PLATFORM.md`,
  `docs/COMPATIBILITY.md`, and `docs/benchmarks/*` (historical snapshot notes + JSON
  provenance).

## Wave 5G — audit reconciliation (2026-12-29)

No codec output changes vs the pre-5G build `2112a80` (`0cbad2c8…` / `616a7034…`). The only
code change is the POD5 `get-read` ONTR header read_id UUID fix (D20). Wave 5G binaries on
`b2feaf3`: `build/ontzip` **10,143,027 B** sha256
`2ed8494625a3c7559968b8ff71aba5d3a20a78e41a8f8605fb4dbae03b6e2e04`; `build/ontzip-linux`
**10,252,136 B** static x86-64 ELF sha256
`4232ddd2a1ebfd2d831707a2de3bd863e6df58983ee4849bcf55e420bf1bd561`. Gates: `blood check` ok;
`blood lint` 0 findings; `blood test` 263/263 (with `corpora/chrom_acc_576.pod5` and
`corpora/wave2/demo.bam` hardlinked; 3 POD5 tests need the gitignored
`corpora/chrom_acc_576.pod5`); `blood build -o build/ontzip` ok; `./build/ontzip selftest`
34/34; `make linux` ok; legacy conformance 48/48. Documentation fixes: current FASTQ headline
FQZ9 77,103,847 B / FQZ4 v2 64M 85,626,905 B (FQZ4 v1 81,940,062 B historical/decode-only);
current signal max SCM3 64M 56,092,001 B / 32M 56,143,543 B / 8M 56,307,718 B (SCM1 historical);
Parquet table FASTQ 84,034,209 B archive / 84,033,981 B core, SAM `--ref` 109,755,205 B /
109,754,545 B core, no-ref 117,063,668 B / 117,063,008 B core; F5Z3/B5Z3 92,943,292 /
91,908,126 / 644,903,446 B; percentages -0.74%, -1.49%, -26.3%; SPEC §3 budget 24 GB / keep
≤ 23 GB (actual 6.0 GB); historical build labels.

## Wave 5C — FQZ9 split-pipeline speedup (2026-12-29)

Goal: speed up FQZ9 (`--codec fastq-nn`) encode/decode to >= 4 MB/s on gm (2x the
2.33/2.14 MB/s quiet 4T baseline) with proportional gains on zymo/16S, byte-identical
container bytes and decoded SHA-256, and no platform regression under concurrent load.
Worktree `wave5b` (rebased onto `ab54e3c` for landing; baseline `2112a80`); baseline `build/ontzip` 10,143,027 B sha256
`0cbad2c8…`.

### Profiling and root cause

- Single-stream CPU profile (gm slice, 1T): `model_forward` ~82% (2.0-2.5 µs/base),
  `fs_compute` ~9.5% (~0.3 µs), `logits_to_freq` ~6.2% (~0.19 µs), `fs_update` ~1.6%,
  range coder ~0.9%.
- Model weights total ~164 KB (W0 110.6 KB + W1 36.9 KB + Wout 17.1 KB) > 128 KB L1D
  (Apple M4 Pro P-core), causing ~400-500 ns/base of cache thrashing. A synthetic H=64
  model that fits L1D had only a 93 ns composition gap vs ~500 ns for H=192; isolated
  kernels summed to 1133 ns vs 1632-1680 ns for the full forward.
- `vdot` throughput fluctuated 0.07-0.19 ns/vdot with host load; SMMLA had the same MAC/s
  as vdot (0.386 vs 0.193 ns/instr); SME traps SIGILL on this device; `ldnp` non-temporal
  loads gave no gain.

### Implemented

- `src/ffi/featstate_split.h`: split `FeatState` into sequence-only `SeqState` and
  quality-dependent `QualState`; every feature value is bit-identical to `FeatState`
  (verified `bad=0` on gm 268,977 bases, 16S 20,867 bases, zymo 32,255 bases).
- `src/ffi/fast_split.h`: `FastModel` splits W0 columns into `W0_seq`/`W0_qual`, permutes
  columns by feature width (d8, d4, d16, d2) so `build_x` writes 16-byte chunks, and adds
  NEON layer kernels (`l0_seq_*`, `l0_qual_*`, `l0_192`, `out_rows8_192`) with 16-byte
  stores. Non-NEON builds (`make linux`) disable the split path and use the original
  `model_forward`. Verified bit-exact logits vs `model_forward` (`bad=0` on gm 107,202
  bases, 16S 11,798 bases, zymo 16,106 bases).
- `src/ffi/fqz9_qual.c`: per-stream helper thread computes seq features + `W0_seq` layer-0
  half into a 1024-entry ring; the main thread computes qual features + `W0_qual` + layers
  1/2 + `logits_to_freq` + range coder. Short spin (256 iterations) then
  `pthread_cond_wait` (avoids spin storms when a peer is descheduled); main releases the
  ring in batches of 256 entries. Streams with < 4096 bases use the original path. T
  streams use up to 2T worker threads; the archive T field and bytes are unchanged.
- Adaptive gate (`split_should_use`): split is enabled only when
  `getloadavg(1) + 2T <= sysconf(_SC_NPROCESSORS_ONLN)`; `ONTZIP_SPLIT=1/0` forces on/off.
  Under host load the codec falls back to the original single-thread-per-stream path so
  concurrent workloads are not starved.
- `src/ffi/rc.h`: `rc_encode_freq_20`/`rc_decode_freq_20` for QTOT = 1<<20 (shift instead
  of divide; decode binary search compares `r*cum[mid] <= code` instead of `code/r`);
  verified bit-identical encode bytes and decode symbols over 200k random tables.
- `src/ffi/fqz9_qual.c` `logits_to_freq`: 3017-entry uint16 exp table (6,034 B vs 16,384 B;
  exact because exp(-d/256)*65536+0.5 rounds to 0 for d >= 3017) and merged cum pass;
  verified bit-identical over 200k random logit vectors.
- `src/io.blood`: `encode_nn_stream` reads stdin directly into `Bytes` instead of writing
  and re-reading `/tmp/ontzip-nn-<ns>.fastq`; stdin encode output is byte-identical.
- `tests/fastq_nn_tests.blood`: new test `fastq-nn split pipeline round-trip` (400 reads,
  T=2 and T=1).

### Rejected / failed experiments

- Dense fast path (rows8 kernels + dense l0): 2938.9 -> 2758.9 ns/base (1.07x) because the
  164 KB weight working set still thrashes L1D.
- 16-row kernels without `#pragma clang loop unroll(disable)`: compiler unrolled the inner
  loop and regressed full main from 1521 to 2056 ns/base; with unroll(disable) + vector
  `relu_quant8_vec` the 16-row kernels are ~equal to 8-row (l0_qual 602 vs 612 ns,
  l0_192 356 vs 338 ns) and are used for the 16-byte stores.
- `sched_yield()` in the spin loop: context-switch storm under host load (gm_slice T=4:
  115 s wall, 1,014,808 involuntary context switches, 3.91 s sys); replaced by short spin
  + condvar sleep.
- Pure spin-wait: burned CPU when the peer was descheduled; replaced by adaptive wait.
- QoS `USER_INTERACTIVE`: only 2.76 vs 3.11 s on gm20; removed.
- SME: SIGILL on this device. SMMLA: same MAC/s as vdot. `ldnp`: no gain.
- Forced split under oversubscription: faster for FQZ9 (12.32 vs 16.28 s on gm_slice) but
  slowed the concurrent background job 39.23 -> 43.03 s (aggregate 1.47 -> 1.34 MB/s);
  rejected as the default, kept behind `ONTZIP_SPLIT=1` and the adaptive gate.

### Measurements

- Full-corpus verification (split path forced/always-on, host load 28–123): containers and
  decoded SHA-256 match the baseline exactly. gm 77,103,847 B `da5cbf01…` / raw
  `417e1b94…` (enc 450.74 s wall / 518.07 s CPU / 602,259,456 B RSS; dec 456.48 s /
  472.46 s CPU / 782,155,776 B); zymo 155,630,021 B `3631127b…` / raw `4fb5bda6…` (enc
  1050.42 s / 1246.6 s CPU / 1,196,982,272 B; dec 826.31 s / 1165.0 s CPU /
  1,894,825,984 B); 16S 287,299,511 B `3601d4d1…` / raw `d8ea3349…` (enc 1704.10 s /
  1855.1 s CPU / 2,067,218,432 B; dec 673.92 s / 1782.26 s CPU / 2,841,247,744 B). Wall
  times are under heavy concurrent host load and are not comparable to the quiet 4T
  baseline (gm 105.8/115.3 s, zymo 278.8/287.7 s, 16S 532.7/544.7 s).
- Controlled back-to-back (gm_slice, 5,747,859 bases, 11,519,343 B raw, T=4, host load
  ~40): encode baseline 16.28 s wall / 20.20 s CPU / 135.9 MB vs forced split 12.32 s /
  19.70 s CPU / 138.1 MB (1.32x wall, -2.5% CPU, +1.6% RSS); decode baseline 10.81 s /
  23.04 s CPU / 127.3 MB vs forced split 8.57 s / 20.92 s CPU / 130.3 MB (1.26x wall,
  -9.2% CPU, +2.4% RSS); pipeline (`enc --index --chunk-bases 1048576 --block-size
  1048576` + `verify` + `get-record 37`) baseline 28.14 s wall / 49.57 s CPU / 136.1 MB
  peak vs forced split 21.34 s / 47.00 s CPU / 145.9 MB (1.32x wall, -5.2% CPU, +7.2%
  RSS), container/index/record bytes identical. Adaptive default under load falls back to
  the original path: encode 16.02 s / 19.48 s CPU / 136.2 MB, decode 12.29 s / 22.78 s CPU
  / 127.6 MB, pipeline 33.97 s / 49.08 s CPU / 137.1 MB (wall noise under load; CPU/RSS
  same as baseline).
- Concurrent workload (FQZ9 gm_slice T=4 alongside 4× `fqz5` encode gm_slice T=2):
  baseline FQZ9 16.28 s, background 39.23 s (aggregate 57.6 MB / 39.23 s = 1.47 MB/s);
  adaptive default FQZ9 16.02 s, background 40.44 s (1.42 MB/s); forced split FQZ9 12.32 s,
  background 43.03 s (1.34 MB/s, -9% aggregate). Forced split is faster for FQZ9 but slows
  the background job under oversubscription; the adaptive gate falls back under load and
  keeps aggregate throughput flat.
- Quiet-host verification (2026-12-29 06:20–06:38Z, host load 1.3–5.7, adaptive gate
  enabled split): gm baseline 101.26 s enc / 103.91 s dec (2.436/2.374 MB/s) vs adaptive
  66.87 s / 70.07 s (3.689/3.520 MB/s; 1.51x/1.48x; container `da5cbf01…` / decoded
  `417e1b94…` match); zymo adaptive 217.35 s enc / 137.02 s dec (3.275/5.195 MB/s; 1.28x/
  2.10x vs 278.8/287.7 s reference; `3631127b…`/`4fb5bda6…` match); 16S adaptive 261.29 s /
  259.48 s (3.978/4.005 MB/s; 2.04x/2.10x vs 532.7/544.7 s reference; `3601d4d1…`/
  `d8ea3349…` match). Quiet gm_slice T=4: encode 4.77→2.89 s (1.65x), decode 4.85→3.24 s
  (1.50x); quiet pipeline 11.09→6.83 s (1.62x, -26.7% CPU, +7.1% RSS); quiet concurrent
  FQZ9 4.86→3.00 s with background 11.55→11.47 s (aggregate 4.99→5.02 MB/s, total CPU
  -13.7%). The >= 4 MB/s gm target was not met (3.689/3.520 MB/s); 16S reached 3.978/4.005
  MB/s and zymo decode 5.195 MB/s, while zymo encode was 3.275 MB/s.
- Isolated per-thread (gm slice 100k bases, host load ~40): original `model_forward`
  2010.8 ns/base; fast unsplit 1752.4 ns/base; split main full 1589.3 ns/base; split helper
  full 705.7 ns/base; split main forward (l0_qual+l1+out) 1196.6 ns/base. Original full
  path ~2457 ns/base (forward + ~446 ns features/l2f/rc); split main is ~1.55x faster per
  thread and the helper runs in parallel.
- Gates: `blood check` ok; `blood lint` 0 findings; `blood test` 268/268; `blood build -o
  build/ontzip` ok (`build/ontzip` 10,193,027 B sha256
  `e5fe311d286656dd857e27061d9aa6dabe7b097993c1de115e203d7a77758019`); `./build/ontzip
  selftest` 34/34; `make linux` ok (`build/ontzip-linux` 10,269,600 B static x86-64 ELF
  sha256 `77c358b8143b88f015add55d856720c225a13ba54f8f63fc3fc36fa6687b95c6`).

### Wave 5D: SF v3 signal codec speed (byte-identical)

Goal: speed up SF v3 (codec 13) on plasmid v3 (`model_plasmid_v3.sfm`, 384x3,
`--sf-ad-lr-w 0.000001 --sf-ad-group-mode 1`, 8T) from 0.454 MB/s raw signal (2889.1 s
encode) to >= 0.9 MB/s while keeping container bytes and decoded SHA-256 identical; also
verify fast64, ss_128 and chrom_128. All changes are in `src/ffi/sf_pred.h`,
`src/ffi/sf_feat.h`, `src/ffi/sf_codec.c` and `src/ffi/sf_api_impl.c`; no format, model or
bitstream changes.

Optimizations (all byte-identical):
- Precomputed lookup tables (`g_log2_age[65536]`, `g_log2_since[1001]`, `g_sym_tab[4092]`,
  `g_gains_lo[64]`, `g_ag_tab[64]`, `g_pab_tab[48]`) and a single `ctx_info` pass returning
  all context components; `sym_of` table lookup; `bias_group_pre`; dead `fstate_update`
  removed; `g_decay == 0` shortcut.
- Exact int64 feature sums with broken dependency chains; NEON `max16` in `fstate_update`;
  incremental fstate sums.
- 16-row blocked int8 weights `[row/16][jb][16 rows][16 bytes]`; `dot16_blocked` with 16
  accumulators; NEON `act16_relu` / `act16_h3`; `dot8_blocked_dual` for the h3 K=2 output
  layer; removed the unused `vtemp` multiply.
- Sparse fullW adapter: transposed `W[group][k][nsym_pad]`, `hf`/`nz` list of nonzero
  `hlast` entries, vectorized adapter dot and update, 16-symbol padding; exact `lr_w * gr`.
- Softmax/prefix: 2x-unrolled exp loop preserving the exact serial `vsum` order; fused
  quantize+prefix; parallel 4-vector prefix scan with a scalar offset chain (exact integer
  prefix sums); reused the `logits` buffer for `exp` so `mlp_probs`'s stack frame stays
  below 4 KiB (no `___chkstk_darwin` stack probe per sample); replaced zero-padding loops
  with 16-byte tail stores before the writes (no `bzero` calls per sample).
- Tree decoder unrolled 7 levels + conditional 8th for `nsym == 144` with branchless
  `csel` updates; preallocated rc/ebrc output buffers; outlined `rc_grow` with a cold-path
  hint; `sf_tables_init` in `select_cfgs`.

Rejected experiments (kept out): FMA in the softmax polynomial changed container bytes;
tree path table slower (isolated 38.67 vs 33.97 ns random symbols); volatile scalar prefix
stores slower; vectorized tree division (`vdivq_f64`) slower; integer division in the tree
neutral/slightly worse; heap-allocated MLP scratch buffers slower due to pointer aliasing;
8-weight grouping only ~2% in a microbenchmark; SMMLA gives only 16 useful MACs/instr for
matrix-vector; AMX not pursued (undocumented/risky).

Slice measurements (sfprof harness, user CPU / instructions retired / cycles elapsed):
- fast64 sub4 encode: baseline 5.07 s / 98.09e9 / 16.48e9 -> 3.73 s / 57.68e9 / 12.16e9
  (1.36x user, 1.70x instructions, 1.36x cycles); container SHA 9828b1b0... identical.
- fast64 sub4 decode: baseline 5.83 s / 93.79e9 / 19.38e9 -> 4.21 s / 56.19e9 / 13.83e9
  (1.38x user, 1.67x instructions, 1.40x cycles); decoded SHA 96ae18ee... identical.
- ss_128 ss40 encode: baseline 7.00 s / 132.72e9 / 22.90e9 -> 5.66 s / 77.94e9 / 17.68e9
  (1.24x user, 1.70x instructions, 1.30x cycles); container SHA d7e3f346... identical.
- plasmid v3 sub1 encode: baseline 43.74 s / 361.30e9 / 134.36e9 -> 7.45 s / 76.16e9 /
  24.07e9 (5.87x user, 4.74x instructions, 5.58x cycles); container SHA 06a3350b... identical.

Full-corpus verification (Wave 5D binary, 2026-12-29; host load 23-96 from other agents;
user CPU and cycles are the load-independent comparison; baseline full runs were re-run on
the same machine where noted):
- plasmid v3 (8T, load 32-90): container 498,773,529 B, SHA-256
  `8146a4c7409c208513c10704179094e258b42d2ecda5cfd25096a9a924b22c09` (matches baseline
  `8146a4c7...`), rc 412,434,740, eb 84,915,757, model 270,750, x0 1,454; decoded SHA-256
  `342d303bcd05ecb794398d12e3645e1386cddf1a7d2a2610a72da28c542af533` ✓. Encode 1209.30 s
  wall / 4379.15 s user / 47.7135e12 instructions / 14.3999e12 cycles / RSS 4.01 GB (peak
  footprint 3.46 GB); raw signal 1,308,261,890 B -> 1.08 MB/s wall, 2.39 MB/s 8T-equivalent
  (user/8). Decode 1072.03 s wall / 4263.73 s user / 47.3836e12 instructions / 14.1351e12
  cycles / RSS 2.15 GB; 1.22 MB/s wall, 2.45 MB/s 8T-equivalent. Pre-Wave 5D baseline
  (load 5-7): 2889.1 s enc / 2873.7 s dec at 8T = 0.454 MB/s raw signal; wall speedup
  2.39x enc / 2.68x dec despite much higher load; 8T-equivalent speedup 5.28x / 5.39x.
- fast64 (4T, load 40-90): container 502,486,508 B, SHA-256
  `82efc046b4d947f84c0ca043760d46ff250d5ba67fa41cbc52bb7ba7e647915e` (exact baseline match),
  rc 416,382,530, eb 84,915,757, model 35,915; decoded SHA-256 `342d303b...` ✓. Encode
  435.18 s wall / 322.54 s user / 4.9654e12 instructions / 1.0567e12 cycles / RSS 3.95 GB;
  decode 194.22 s wall / 303.12 s user / 4.6468e12 instructions / 1.0124e12 cycles / RSS
  2.10 GB. Baseline full fast64 on the same machine (load 23-34): encode 181.90 s wall /
  427.36 s user / 8.4188e12 instructions / 1.4076e12 cycles / RSS 3.99 GB (container SHA
  identical); decode (load ~16) 125.70 s wall / 369.99 s user / 8.035e12 instructions /
  decoded SHA `342d303b...` ✓. Speedup: encode 1.33x user/cycles, 1.70x instructions;
  decode 1.22x user, 1.73x instructions; RSS slightly lower (3.95 vs 3.99 GB enc, 2.10 vs
  2.10 GB dec). Fast64 is dominated by per-sample non-dot work and preprocessing; it does
  not reach 2x, while plasmid v3 does.
- ss_128 (4T, load 32-96): container 55,669,815 B, SHA-256
  `3b5c1310fee67dc3663a7a48e507513290f1568563ee7beb2c3a225a7d4f6af2` (identical to baseline
  full run), rc 46,255,659, eb 9,336,060, model 57,030; decoded SHA-256 `b647f6ca...` ✓.
  Isolated baseline encode 53.75 s wall / 79.81 s user / 1.4914e12 instructions / 254.96e9
  cycles / RSS 370.1 MB; new 33.51 s wall / 60.98 s user / 865.47e9 instructions / 194.28e9
  cycles / RSS 365.8 MB (1.60x wall, 1.31x user, 1.72x instructions, 1.31x cycles, -4.3 MB
  RSS). New decode 113.51 s wall / 58.75 s user / 814.75e9 instructions / 191.63e9 cycles /
  RSS 216.0 MB.
- chrom (4T, load 23-48): container 226,750,552 B, SHA-256
  `82308e1b0a56040e578f5e2d81f67ba321960abb7849ff1504f19b2069e71afd` (identical to baseline
  full run), rc 188,542,185, eb 38,033,461, model 61,148; decoded SHA-256 `98e2130d...` ✓.
  Baseline full encode (load 22-32): 106.61 s wall / 301.87 s user / 6.1189e12 instructions
  / 996.39e9 cycles / RSS 1.79 GB; new 342.59 s wall / 244.37 s user / 3.5620e12
  instructions / 796.54e9 cycles / RSS 1.77 GB (1.24x user, 1.25x cycles, 1.72x
  instructions, -23 MB RSS). New decode 158.23 s wall / 228.38 s user / 3.3369e12
  instructions / 759.48e9 cycles / RSS 866 MB.
- Concurrent workload (ss_128 encode + decode of the 55,669,815 B container, 4T each,
  same machine, load 29-96): baseline pair total wall 45.51 s, total RSS 592.6 MB (enc
  369.4 MB + dec 223.2 MB), whole-platform throughput 276.416 MB / 45.51 s = 6.07 MB/s;
  new pair total wall 32.78 s, total RSS 582.3 MB (enc 365.9 MB + dec 216.4 MB),
  throughput 8.43 MB/s (1.39x wall; enc 1.72x fewer instructions / 1.30x fewer cycles, dec
  1.76x fewer instructions / 1.25x fewer cycles; container SHA identical `3b5c1310...`).
  The new codec is slightly more memory-efficient in both isolated and concurrent runs.
- Rebased onto main `3ee22d5` as commit `1a8fdfd700dd0f0717d9ecee21167227605ec020`; docs
  conflicts were Wave 5C/5F/5G/H2a text vs Wave 5D notes and were resolved keeping both sides.
  SF codec source is identical to the pre-rebase commit (`git diff 1ec4e1d 1a8fdfd -- src/ffi/sf_*.h
  src/ffi/sf_*.c src/signal/` empty); a follow-up docs-only commit updates build hashes/sizes.
- Rebased-build re-verification (2026-12-29, host load ~2; full corpora, all four container and
  decoded SHA-256 byte-identical to the values above):
  - plasmid v3 (8T): encode 530.94 s wall / 3511.56 s user / 47.630e12 instructions / 12.828e12
    cycles / RSS 4.00 GB -> 2.46 MB/s raw signal wall, 2.98 MB/s 8T-equivalent; decode 526.74 s
    wall / 3540.50 s user / 47.310e12 instructions / 12.821e12 cycles / RSS 2.22 GB -> 2.48 MB/s
    wall, 2.96 MB/s 8T-equivalent.
  - fast64 (4T): encode 80.41 s wall / 257.97 s user / 4.9584e12 instructions / 967.25e9 cycles /
    RSS 3.98 GB; decode 69.00 s wall / 243.28 s user / 4.6421e12 instructions / 948.23e9 cycles /
    RSS 2.10 GB.
  - ss_128 (4T): encode 12.70 s wall / 44.74 s user / 864.2e9 instructions / 170.69e9 cycles /
    RSS 366 MB; decode 14.04 s wall / 49.48 s user / 813.3e9 instructions / 177.43e9 cycles /
    RSS 217 MB.
  - chrom (4T): encode 52.86 s wall / 186.84 s user / 3.5558e12 instructions / 699.75e9 cycles /
    RSS 1.78 GB; decode 49.46 s wall / 192.29 s user / 3.3334e12 instructions / 728.86e9 cycles /
    RSS 863 MB.
  - The three 4T runs were concurrent with each other; lower host contention explains the lower
    user/cycles than the load 23-96 run above (e.g. plasmid v3 4379 -> 3512 s user, 14.40 ->
    12.83e12 cycles; fast64 322.5 -> 258.0 s user; ss_128 61.0 -> 44.7 s; chrom 244.4 -> 186.8 s),
    while instructions retired are within 0.2% and every container/decoded SHA-256 matches.
- Tests and gates (rebased tree): `blood check` ok; `blood lint` 0 findings; `blood test
  --timeout 120` **268/268**; `blood build -o build/ontzip` ok, `build/ontzip` 10,193,075 B
  sha256 `28c8f9502a2a796f9873ed1e603fe6ac71cbf051cc54bff517459e34f4e16bd9`; `./build/ontzip
  selftest` **34/34**; `make linux` ok, `build/ontzip-linux` 10,269,584 B static x86-64 ELF
  sha256 `0f5b6b063941a32c1ffe76116045c8f506a4710b41ce2bc0df7438aa38de4005` (runtime on
  x86-64 Linux unverified locally).

### Wave 5B: BAMZ v4 SME SMOPA and batched quality-model speed (byte-identical)

Full tables, baselines, rejected experiments and concurrent-workload results are in
`docs/BENCHMARKS.md` §Wave 5B. Implementation: runtime-detected SME SMOPA (`svmopa_za32_s8_m`,
16×16×4 int8→int32, repacked weights, NEON SDOT fallback), 16-position encode batching, and
cross-block decode batching (`C` = blocks per thread, up to 16; tumor 12 blocks/4T → C=3) with
direct QUAL output and in-place global AUX slices. Output bytes are identical on tumor
(93,540,363 B sha256 `73a2eb8a…`), normal (42,465,081 B `3f11e1f6…`), demo (31,230,633 B
`b766a885…`), sample, and the 11-block subset.

- Isolated tumor 4T (`/usr/bin/time -l`): encode 1,059.22 s (0.361 MB/s, load ~65) → 175.58 s
  (2.176 MB/s, load ~19), user CPU 2,878.74 → 473.09 s (6.08×), instructions 40.308 → 3.591 T
  (11.22×), cycles 9.337 → 1.445 T (6.46×), RSS 878,460,928 → 1,010,647,040 B (+15.0% max RSS;
  peak footprint 1,002,784,064 → 994,772,360 B, -0.8%). Decode 1,023.1 s (0.373 MB/s, Wave 2E
  load 25–35) → 433.63 s (0.881 MB/s, load ~19), user 1,273.34 s, instructions 6.355 T, cycles
  4.084 T, RSS 838,762,496 → 804,372,480 B (-4.1%; peak footprint 766,919,808 B).
- Concurrent (11-block 102 MB tumor subset decode 4T + signal-sf `plasmid_556.pod5` encode 4T):
  baseline makespan 189.93–352.62 s, combined 1.87–3.47 MB/s, BAMZ RSS 342.4–343.6 MB; Wave 5B
  makespan 134.46–148.32 s, combined 4.44–4.90 MB/s, BAMZ RSS 290.4–295.7 MB (-13.9% to
  -15.5%); total user CPU 1,081–1,313 → 806–811 s. Background signal-sf wall varied widely in
  both configs (122.40–231.48 s baseline vs 134.46–148.32 s new; identical 8.42 T instructions).
- Rebased onto main `6a2cf23` (includes Wave 5C FQZ9, 5D SF v3, 5F lab readiness, 5G/H2a docs)
  as commit `a213972`; no code or docs conflicts (main's `bamz2_block_primaries`/
  `bamz2_block_decode_global` and `src/bam/v2.blood` multi-block paths are additive).
- Rebased-build gates: `blood check` ok; `blood lint` 0 findings; `blood test --timeout 120`
  **268/268**; `blood build -o build/ontzip` ok, `build/ontzip` 10,209,715 B sha256
  `dedfa4dacd53799cf4240b00402d67552db7484ab0cf770be2d7a393f373f457`; `./build/ontzip selftest`
  **34/34**; `make linux` ok, `build/ontzip-linux` 10,284,304 B static x86-64 ELF sha256
  `d7f5c97c5e2e49f959a5b26ae25081ccf23014bf210789ccd850eb6febae8ccc` (runtime on x86-64 Linux
  unverified locally; legacy conformance 48/48 from Wave 5G not re-run).
- Rebased-build quiet-host re-verification (load ~2–5): tumor encode 138.34 s (2.762 MB/s),
  508.12 s user, 3.581 T instructions, 1.545 T cycles, RSS 1,018,052,608 B (peak footprint
  1,000,310,080 B), container 93,540,363 B sha256 `73a2eb8a…`; tumor decode 354.32 s
  (1.078 MB/s), 1,385.99 s user, 6.330 T instructions, 4.338 T cycles, RSS 826,687,488 B
  (peak footprint 820,528,256 B), SHA `a1258890…`; normal/demo encode 83.64 s (1.955 MB/s) /
  54.54 s (2.356 MB/s) with containers `3f11e1f6…` / `b766a885…`; normal/demo decode (concurrent)
  469.20 s / 405.18 s with SHAs `656f95f8…` / `cdb6ed56…`; sample 51,475 → 11,935 B, SHA
  `59f4e001…`.

## Wave 6B — BAMZ v5 experiments (2026-12-29)

Objective: `demo_tumor.bam` <= 92,604,959 B (-1.0% vs v4 93,540,363 B), normal/demo no
regression, byte-identical round-trip, v4 legacy decode, decode speed within 1.5x v4.
Outcome: tumor **92,389,944 B** (-1.230%, target met by 215,015 B), normal **41,968,121 B**
(-1.170%), demo **30,354,204 B** (-2.806%). Full numbers and section breakdown are in
`docs/BENCHMARKS.md` Wave 6B and `experiments/bamz5/RESULTS.md`.

Kept:
- Global AUX LZMA method 2 (`sf_lzma_alone_compress_ex`, 16 MiB dict, lc=3 lp=0 pb=2 fb=273
  btMode=1 numHashBytes=4 mc=0): tumor AUX 4,616,101 B vs 4,797,844 B (-181,743 B).
- v5 columnar META (-26,520 B), bit-packed NAMES (-19,500 B), op-first CIGAR with per-record
  skip for `l_seq > 0` (-18,608 B), v5 SEQ contexts (-101,564 B before clip changes).
- Reference-aligned soft-clip method 2: tumor clip stream saving ~456 KB, normal/demo also
  improved; decoder reconstructs the nibble buffer without an index.
- 640×2 50k-step model v5 (test bits/q 3.1002 float / 3.10091 quantized vs v4 3.1084):
  tumor QUAL -345,678 B; same 1,134,384 B BAMQ format; v4 model kept embedded for legacy.

Rejected / negative:
- 1024×2 hidden width, 30k steps: test_bits 3.1118 vs 640×2 3.1084 (worse by 0.0034 bits/q).
- 640×2 + 8 interaction features (`q1_base,q1_hpl,q1_match,q1_relb,base_hpl,q1_rmean16,
  rmean_prev,rstd_prev`), 20k: 3.1205 vs 20k baseline 3.1143 (worse by 0.0062 bits/q).
- 640×2 + 8 non-causal read-stat features (`rmean,rstd_all,rfrac_low,rfrac_high,rfrac_90,
  rmed,rmean_first,rmean_last`), 10k: 3.1378 vs baseline 3.1331 (worse; run killed).
- Global CIGAR skip gate `qsum == l_seq` for all records disabled skipping entirely because
  701 tumor / 43 normal / 1,910 demo records have `l_seq == 0` with CIGAR ops; fixed by
  applying skip only to `l_seq > 0` records (decoder derives from META l_seq).
- Aligner prototype traceback column buffer `n + 2*BAND + 16` truncated the first 222 seq
  columns on long strand-1 alignments (mis-shifted clip offsets); fixed to `2*n + 2*BAND + 32`
  with growth, after which simulator/aligner totals matched exactly at minlen 16
  (3,224,724 M columns, 89,015 mm, 24,579 ins, 47,099 del).

Timings/RSS (32 MiB blocks, 4T, experimental C driver; host load ~40–60 during full-corpus
runs): tumor encode 404.73 s / 688.46 s user / 1,556,250,624 B RSS / 4.046 T instructions /
2.282 T cycles; normal encode 178.19 s / 284.24 s / 987,824,128 B / 1.768 T / 0.911 T; demo
encode 178.08 s / 265.18 s / 2,039,234,560 B / 1.848 T / 0.845 T. Tumor decode 1,253.42 s /
2,304.92 s / 528,547,840 B / 6.366 T / 7.953 T cycles; normal decode 892.39 s / 1,969.87 s /
385,908,736 B / 4.642 T / 6.659 T; demo decode 1,031.62 s / 1,672.77 s / 617,414,656 B /
3.520 T / 5.809 T. Quiet v4 baseline tumor: encode 138.34 s / 508.12 s user / 1.018 GB RSS /
3.581 T instructions; decode 354.32 s / 1,385.99 s user / 6.330 T instructions / 4.338 T
cycles. Full-corpus loaded wall times are pessimistic (sibling load pushed processes onto
slower cores); instruction counts are the controlled speed evidence: tumor decode +0.57%,
encode +13.0% vs quiet v4.

Controlled v4-vs-v5 4 MB slices (same host state, load 17–23, C=1, 32 MiB block): decode
instructions +0.07%/+0.17%/+0.23% (tumor/normal/demo), decode wall/user 0.91–1.16x, RSS
within 0.25%; encode excluding one-time reference index build instructions 0.987x/0.976x/
0.936x and wall 1.07x/0.96x/0.52x; index build 1.08 s chr20 (661,618,688 B RSS) and 4.62 s
demo.fasta (1,695,334,400 B RSS) explains the 4 MB slice encode overhead and most of full
demo encode RSS. Container deltas on slices -1.156%/-1.267%/-4.262%. Concurrent workload
(4 MB tumor slice decode + root CLI signal-sf 8M encode on `signal_subset.ontr`, host load
~34): v4 makespan 19.55 s / combined 7.28 MB/s / total RSS 459,014,144 B; v5 makespan
19.44 s / 7.33 MB/s / 458,506,240 B; BAMZ concurrent wall/user/instructions 0.994x/1.000x/
1.0023x, RSS 1.002x; signal-sf wall 1.010x (noise). Details in `docs/BENCHMARKS.md` Wave 6B
and `experiments/bamz5/RESULTS.md`.

Gates (Wave 6B): `blood check` ok; `blood lint` 0 findings; `blood test --timeout 120`
268/268 passed; `selftest` 34/34; `make linux` ok (`build/ontzip-linux` 11,465,488 B sha256
`3e4672f4…`); `build/ontzip` 11,382,147 B sha256 `8aea0691…`; legacy conformance 48/48
(including `bamz4.ontz` decode-only byte-exact at 1T/4T); root CLI sample v5 round-trip SHA
`59f4e001…` matches.

## Wave 6C — VCF4 (2026-12-29)

Goal: GIAB container <= 20,612,700 B (-2.0% vs VCF3 21,033,368 B), Tier 1/SUP no regression,
byte-identical round-trip, VCF3 archive decode, speed <= 1.5x VCF3.

### Experiments (standalone `experiments/vcf4` package)

Range-coded stream totals on GIAB 32 MiB blocks (35 blocks, excludes side-stream bytes and
ONTZ framing; root final containers measured separately):

| Batch | Change | Streams | Total B | Delta vs VCF3 |
|---|---|---:|---:|---:|
| VCF3 baseline | per-block fresh models | 8 | 20,815,052 | — |
| VCF4 batch 1 | FMT/REGIONS 2048 ctx, length escape, INDEL prefix seed, early INFO pattern/REGIONS | 8 | 20,737,751 | -77,301 |
| VCF4 batch 2 | pair/region reorder (pair_col 32) | 8 | 20,697,852 | -117,200 |
| VCF4 batch 3 | + QQ 3-model logistic mixer | 8 | 20,633,725 | -181,327 |
| VCF4 batch 3 | same, S=4 | 4 | 20,593,541 | -221,511 |
| VCF4 batch 4 | + POS logistic mixer | 8 | 20,599,546 | -215,506 |

Targeted attribution (S=8): QQ mixer 64,709 B; POS mixer 34,179 B; pair/region reorder
~39,900 B; FMT ctx 53,519 B; REGIONS 16,063 B; INDEL base prefix seed 4,563 B; length escape
2,470 B. Feature analysis and VCF3 single/block stats are in `experiments/vcf4/results/`.
Raw feature extractor `scripts/extract_features.py` + `scripts/sim.c`; profile/indel/feature
analyses in `scripts/analyze_feat.py`, `indel_analyze.py`, `profile_giab.py`.

### Root integration and SUP sparse-block finding

- Ported VCF4 into `src/vcf/codec.blood` (`VCF4` magic, 8 persistent stream models,
  `FLAG_STREAM_MODEL=8`, `FLAG_STREAM_SPARSE=16`, `STREAM_MIN_RECORDS=8192`), moved VCF3 to
  `src/vcf/legacy_v3.blood` decode-only, added stream pools in `src/vcf/stream.blood` and
  `src/io.blood`, Reader predecessor replay + `decode_vcf_frame_mut` in
  `src/platform/index.blood`, and VCF sequential verify/index fast paths. Registry: VCF4
  current, VCF3 legacy; golden fixture `tests/fixtures/legacy/vcf4.ontz`; legacy conformance
  49/49.
- **Negative result — all-persistent stream models on SUP:** initial VCF4 SUP container
  20,660,485 B (+18,654 B vs VCF3 20,641,831 B). Blocks 0-7 (first stream use) were 50-160 B
  smaller, but blocks 8-16 (second/third stream blocks) were +65 to +4,261 B larger each
  (~+19.9 KB total): stale adaptive state from sparse SV blocks hurt more than warmup saved.
  Fix: blocks < 8,192 records encode with fresh models, set `FLAG_STREAM_SPARSE`, and reset
  stream state; dense blocks keep persistent models. Threshold 4,096 fixed SUP 32 MiB but
  SUP 64 MiB has up to 5,101 records/block, so raised to 8,192 (SUP 32 MiB max 2,940, SUP 64
  MiB max 5,101, Tier 1 min 9,562, GIAB min 98,862). SUP then 20,639,970 B (32 MiB) and
  20,531,671 B (64 MiB), both below VCF3.
- **Rejected:** S=4 streams (batch-3 range total 40,184 B smaller than S=8, but caps parallel
  decode at 4; kept S=8 with 10,866 B GIAB margin); threshold 4,096 (not robust at 64 MiB);
  all-persistent SUP blocks; VCF3-era context/transform rejects (larger POS/QQ/CLS/indel
  contexts, QQ prevhi variants, extra POS contexts, prev_refbase, QQ lo contexts, custom LZ /
  2-bit DNA packing, adaptive order-4/6/8 base models, xz/brotli not linked, zstd-22 ~28 KB /
  ~2 KB, tandem-repeat 44 KB, reference-aware REF/ALT needing GRCh37/38 FASTA). See Wave 2G1
  VCF3 subsection above for those measurements.

### Final root numbers, speed, and gates

- Containers: GIAB 32 MiB **20,601,834 B** (payload 20,599,546 B, 35 blocks, 28.1409
  bits/record; target margin 10,866 B; -2.052% vs VCF3, -79.862% vs BGZF, -69.016% vs zstd
  -19); GIAB 64 MiB **20,593,624 B** (-1.468% vs VCF3 20,900,523 B); Tier 1 32 MiB
  **10,469,194 B** (-3,409 B, -0.033% vs VCF3); SUP 32 MiB **20,639,970 B** (-1,861 B,
  -0.009% vs VCF3); SUP 64 MiB **20,531,671 B** (-1,526 B vs VCF3). Decoded SHA-256
  `de5edef1…` / `acb72e39…` / `787c06c9…` match raw; baseline VCF3 GIAB archive decodes
  byte-identically with the new binary.
- Speed ratios VCF4/VCF3 (same-run; gate <= 1.5x; host load 10-26 ambient, repeated and
  interleaved, plus controlled concurrent run at load ~130): GIAB enc 4T median 1.20x real /
  1.15x user / 1.11x insn, 1T 1.10x / 1.23x; GIAB dec 4T median 1.19x real / 1.10x user /
  1.14x insn (interleaved paired median 1.18x real / 1.15x user, range 1.01-1.30x), 1T
  1.16x / 1.15x, 8T 1.07x / 1.17x; Tier 1 enc 4T 0.94x / 0.99x, dec 4T 1.06x / 1.13x / 1.13x,
  dec 1T 1.21x / 1.15x; SUP enc 4T 0.96x / 1.00x, dec 4T 1.00x / 1.03x / 1.02x, dec 1T 0.97x
  / 0.97x. Controlled concurrent (4 CPU-bound workers): GIAB enc 1.08x real / 1.15x user, GIAB
  dec 1.25x / 1.20x, Tier 1 enc 0.95x / 1.01x, Tier 1 dec user 1.29x / insn 1.13x (real
  1.59x is 0.2 s scheduling noise), SUP enc 1.06x / 1.01x, SUP dec 0.98x / 1.00x. Peak RSS
  medians (VCF3 -> VCF4): GIAB enc 245.9 -> 254.8 MB (+3.6%), GIAB dec 163.8 -> 180.4 MB
  (+10.1%), Tier 1 dec 224.2 -> 236.8 MB (+5.6%), SUP dec 370.0 -> 373.1 MB (+0.8%);
  concurrent GIAB enc +0.3%, dec +12.8%, Tier 1 enc +1.7%, dec +5.9%, SUP enc -5.4%, dec
  +0.3%. Bench Tier 1 multi-dec 199.7 MB/s vs baseline binary 498.7 MB/s is dominated by the
  current bench harness's sequential memcmp; CLI 4T decode is 195 ms vs baseline 172 ms
  (1.13x). Full per-run table: `experiments/vcf4/RESULTS.md`.
- Gates: `blood lint` 0 findings; `blood check` ok; `blood test --timeout 120` **271/271**;
  `blood build -o build/ontzip` ok; `./build/ontzip selftest` **34/34**; `make linux` ok
  (isolated Wave 6C branch build: `build/ontzip` 10,375,427 B, `build/ontzip-linux` 10,427,408 B;
  integrated landing on Wave 6B `a88e33e` (measured on Blood v0.0.25): `build/ontzip` 11,547,859 B sha256 `712ef227…`,
  `build/ontzip-linux` 11,660,592 B sha256 `0ef2c2fe…`); `python3 tools/legacy_conformance.py
  --bin build/ontzip` **49/49** (15 legacy, 34 current). Tests: 17 in `tests/vcf_tests.blood`
  (VCF3 legacy decode, stream dependency/sparse reset, 8191/8192 boundary, multi-block
  persistent CLI 1T/4T round-trip, verify, index, get-record); mixed sparse/dense synthetic
  container (26 blocks) and GIAB 35-block random access verified.

### Wave 6A: FQZ10 FASTQ ratio frontier (SMix2 sequence coder + LZMA model section)

Full log, rejected alternatives and commands: `experiments/fqz10/RESULTS.md`; benchmark table:
`docs/BENCHMARKS.md` §Wave 6A. Branch `wave6a` (base `718cb91`).

- **Result:** gm container 77,103,847 → **76,417,107 B** (-686,740 B, -0.891%; target
  76,332,808 B missed by 84,299 B); zymo 155,630,021 → **155,009,073 B** (-0.399%); 16S
  287,299,511 → **270,169,721 B** (-5.962%). Decoded SHA-256 match (`417e1b94…`, `4fb5bda6…`,
  `d8ea3349…`). Sequence section: gm 25,718,840 → 25,036,097 B (-682,743), zymo 12,005,530 →
  11,387,122 B (-618,408), 16S 48,119,048 → 30,994,521 B (-17,124,527); quality and header
  bytes unchanged; model section zstd -19 → LZMA_Alone saves 3,997 / 2,540 / 5,135 B.
- **Implementation:** 19-context SMix2 sequence coder (exact c4,c6,c8,c9,c10,c12,c5,c7,c11,
  c3,c2,c1; hashed c14,c16,c13h; match 16-base 2^26, match2 12-base 2^24, match3 6-base 2^22;
  position-in-read; Laplace-1 prior; limit 28; mixer shift 12; APM shift 6, blend 3:1),
  selected by sequence-section flag `DICT_FLAG_SMIX2 = 4` (new sections flags 5; old FQZ9
  flags 1/2 still decode through the old 9-context SMix). Model section uses high bit of the
  raw-length u32 to select LZMA_Alone; legacy zstd sections still decode. FQZ9 archive
  magic/version stays `FQZ9` v1/v2; old binaries do not decode new archives.
- **C prototype / slice:** gm200 7,513,040 bases old SMix stream 1,594,512 B → first SMix2
  1,574,890 B (-1.23%) → final SMix2 1,571,448 B (-1.45% total); C stream bit-exact with Blood
  (`cmp`). Full gm C stream 25,035,870 B (1.62818 b/base).
- **Rejected (details in RESULTS.md):** match table 2^27 (-8,863 B full gm for +256 MB),
  match2 2^26 (-119 B for +192 MB), 25-bit hashed tables (-600 B gm200 for +~400 MB), mixer
  context expansions, APM/context-APM variants, order18/20, match length 12/14/18/20, per-read
  quality adaptation (oracle <=~10 KB gm), classical context mixing with quality model, 5-bit
  embeddings (saved 38,700 B model, cost ~52.6 KB gm quality), all-position quality retraining
  not attempted (<=~39 KB gm theoretical).
- **Resources:** concurrent 4T encodes (three jobs, host load 17–36): gm 204.99 s wall /
  424.34 s user / 1.371 GB RSS; zymo 375.24 s / 957.63 s / 2.043 GB; 16S 839.18 s / 1,739.46 s
  / 2.634 GB. Concurrent decodes (host load 36–45): gm 368.22 s / 470.12 s / 1.355 GB; zymo
  593.42 s / 1,013.04 s / 1.928 GB; 16S 817.41 s / 1,652.26 s / 2.430 GB. FQZ9 references: gm quiet
  101.26 s enc / 103.91 s dec (2.44/2.37 MB/s), RSS 0.65–0.71 GB enc / 0.78 GB dec; quiet-host
  speed verdict vs 1.5x target still needs a quiet rerun because all Wave 6A runs were under
  concurrent sibling load. RSS is higher than FQZ9 (SMix2 tables).
- **Same-condition gm200 slice (quiet host load ~4.5):** FQZ9 baseline enc 6.645 s (2.266
  MB/s, RSS 145,571,840 B) / dec 6.478 s (2.324 MB/s, RSS 137,150,464 B) vs FQZ10 enc 7.807 s
  (1.929 MB/s, 1.175x, RSS 1,007,534,080 B) / dec 7.127 s (2.113 MB/s, 1.100x, RSS
  982,188,032 B); container 5,060,682 → 5,033,608 B (-0.536%).
- **Gates (rebased onto origin/main `604a766` with Wave 6B BAMZ v5 + Wave 6C VCF4; measured on Blood v0.0.25):**
  `blood check` ok; `blood lint` 0 findings; `blood test --timeout 120` **271/271**; `blood
  build -o build/ontzip` ok (11,564,883 B sha256 `0ffd15be…`); `./build/ontzip selftest`
  **34/34**; `make linux` ok (11,625,616 B static x86-64 sha256 `47a44e3a…`); legacy fixtures
  `fqz9.ontz` (v1) and `fqz9_v2.ontz` (v2) decode. Non-Apple builds use vendored LZMA SDK
  wrappers (no liblzma in static musl link).

## Wave 6E — ONTC v2 corpus-layer compression frontier (2026-12-29)

Branch `wave6e`, base `718cb91` (Wave 5B build
`dedfa4da…`; codec outputs identical to `2112a80`). Baseline 16-member archive:
**1,774,225,934 B** (`c9351e11…`; 229,049 chunks, 307 blocks, unique 2,577,878,875 B, dedup
94,548,520 B). Target: <= **1,738,741,415 B** (-2.0%).

**Changes.** Extended the ONTC manifest spec with optional columns 6–11 (`model`, `sf_lr`
x1e5, `sf_decay` x1e5, `sf_bias_mode`, `sf_ad_lr_w` x1e9, `sf_ad_group_mode`; `-` defaults
model="" / 0/0/0/0/-1); added codec aliases `fast5-sf`, `slow5-sf`/`blow5-sf`,
`signal-sf`/`sf`; rewrote `best` routing (BAM->bam2+recipe, VCF->vcf+recipe, BED->bed+recipe,
FASTA->auto recipe, POD5->signal-sf if model else pod5, SLOW5/BLOW5->blow5-sf if model else
slow5, FAST5->fast5-sf if model else fast5, FASTQ incl. `.fastq.gz`/`.fq.gz`->fastq-nn if
model else fastq-cons, ONTR->signal-scm3, CRAM->raw, generic gzip/BGZF->auto, else raw;
explicit codec overrides the selected codec while keeping detected mode); added an
in-memory `fastq-nn` corpus path (gzip inflated in memory, no 711 MB temp file) and
`signal-sf` corpus path (SF tuning flags passed through `encode_file`); `tests/corpus_tests.blood`
adds `make_fastq_nn` and `"corpus best routing and model columns"` (10 tests). ONTC v1
format unchanged. Manifest `experiments/ontc-v2/manifest.tsv`; probe scripts
`experiments/ontc-v2/scripts/{analyze_archive,metadata_probe,vcf_delta_probe}.py`.

**Final archive.** **1,724,511,114 B** (`678a5f92d1c112c92dbf413b6c1e4b93854e781f1072e4703391f79f445951fb`),
**-49,714,820 B (-2.802%)** vs baseline, **14,230,301 B under target**; vs raw 2,600,545,666 B
-33.687%, vs tar+zstd -19 2,342,583,675 B -26.384%, vs per-file content baseline
2,005,926,535 B -14.029%, vs per-file byte-exact baseline 2,436,673,752 B -29.227%.
224,681 chunks, 302 blocks (190 raw = 1,595,397,463 B; 112 zstd = 933,683,126 -> 122,834,795 B),
unique 2,529,080,589 B, referenced 2,623,629,109 B, dedup_saved 94,548,520 B; metadata raw
8,761,857 B / comp 6,278,760 B (0.364%). Create (`--threads 12`, shared host):
2473.34 s real / 4146.23 s user / 20.91 s sys, max RSS 4,546,494,464 B (peak footprint
4,753,806,376 B); host load 71.84/93.34/86.57 -> 34.87/38.99/42.13. Verify (`--threads 12`):
2835.17 s real / 10693.68 s user / 49.29 s sys, max RSS 2,144,059,392 B (peak footprint 2,237,843,952 B); host load 62.93/47.82/44.96 -> 21.15/32.13/59.95. Member containers: refs 64,444,167 / 235,266,715 / 4,411,532; bam2
31,230,633 / 42,465,081 / 93,540,363; vcf3 21,033,368; auto BGZF content 546,000,094 /
154,770,760; bedz 7,134,583; FQZ9 155,630,021; FQZ5 3,658,610; SF fast64 502,486,508; B5Z3
644,903,446; fast5 6,459,859; CRAM raw 110,193,369. Baseline deltas: BAMZ v4 tumor
-16,214,438 B (109,754,801->93,540,363; demo/normal were already bam2 at 31,230,633 /
42,465,081); FQZ9 zymo 168,120,059->155,630,021 (-12,490,038); B5Z3 uhr
655,761,223->644,903,446 (-10,857,777); SF fast64 plasmid 511,722,541->502,486,508
(-9,236,033). Single-member zymo corpus test: container 155,630,021 B -> archive
154,933,770 B (stored blocks 154,512,949 B, meta raw 530,277 / comp 420,725 B; create 294.77 s
real / 904.23 s user / 1.69 s sys, RSS 1,514,127,360 B). Partial 7-member archive (giab,
sup/tier1 VCF3, pileup, plasmid_basecalls, fast5, cram): create 47.95 s, RSS 1,677,672,448 B;
verify OK 7/7 in 76.4 s.

**Integrity / compatibility.** Per-member `corpus extract ... - | sha256` matched the original files **16/16** (`experiments/ontc-v2/results/extract_sha256.tsv`; 4 concurrent workers, `--threads 4`, 1121.7 s wall under load ~50). `corpus ref` SHA-256 matched originals 3/3 (chr20
`0ff3eab7…`, demo `50c15bd3…`, tb `a7ac0cce…`); `corpus range` matched `dd` slices for
chr20.fna (offset 1,000,000 len 65,536 `59fc5d2b…`), demo.fasta (170,000,000 `77dd39f9…`),
sup VCF.gz (1,000,000 `24424f05…`), tier1 VCF.gz (1,000,000 `589268e2…`), CRAM (50,000,000
`78786031…`); ONTZ range rejected with `Unsupported`; extract stdout SHA matched for
plasmid_basecalls.fastq (`bc957505…`), sup VCF.gz (`ab4108ff…`), CRAM (`176fc846…`). Old
archive from the Wave 5C build in the main checkout (`e5fe311d…`,
`/tmp/w6e/old.ontc` 5,547 B, 3 members): new binary `verify: OK (3 members)` and extract
SHA matched originals 3/3 (`fabb979a…`, `644b177d…`, `a2f2e5e5…`).

**Metadata probe** (`metadata_probe.py`): current raw 8,761,857 B, zstd -19 6,278,760 B,
lzma -9e 5,959,476 B; header+members+refs 1,564,817 B, chunk table 7,189,792 B raw, block
table 7,248 B. Chunk fields raw/zstd -19: hashes 3,594,896/3,594,989; lens 898,724/466,762;
block ids 898,724/1,181; offsets 898,724/751,279; crcs 898,724/898,754. Simulated compact
12 B table (no crc/block/off): raw 5,166,961, zstd -19 3,740,470 (saves 2,538,290 B); compact
12 B + varint len: raw 3,187,876, zstd -19 3,525,559 (saves 2,753,201 B); compact + keep CRC:
zstd -19 5,373,877. Not integrated (ONTC v1 compatibility; saving ~0.16% of archive).

**Negative/rejected experiments.**
- VCF3 `ontz+recipe` on HG002 SV VCFs: sup 20,641,831 B (546,000,094 B logical, 17 blocks,
  enc 7.85 s / 19.37 s user / RSS 843,104,256 B, dec 3.28 s / 0.79 s user); tier1 10,472,603 B
  (154,770,760 B logical, 5 blocks, enc 8.40 s / 18.73 s user / RSS 639,434,752 B, dec 0.96 s
  / 0.44 s user). Smaller than `auto` archive storage (28,552,663 + 17,667,104 = 46,219,767 B;
  container difference 15,105,333 B) but rejected to preserve `corpus range` (ONTZ members
  reject range).
- Cross-member delta probe (`vcf_delta_probe.py`): sup 286 header lines / 35,807 records /
  546,000,094 B raw; tier1 102 header lines / 74,012 records / 154,770,760 B raw; shared
  `(CHROM,POS,REF,ALT)` keys 0, shared positions 0, identical lines 0.
- CRAM v2 on CRAM members: root CRAM encodes BAM->CRAM decoded to SAM; CRAM input is
  decode-only and cannot byte-exact round-trip; root CRAM v2 on demo_tumor.bam 109,229,271 B
  vs BAMZ v4 93,540,363 B; `samtools cram-size` QS stream 96,917,725 B (rANS codec 55)
  dominates. CRAM stays raw (110,193,369 B; stored est. 110,173,001 B).
- DNA refs: standalone zstd -19 chr20.fna 16,156,108 B, demo.fasta 59,184,203 B, tb 1,206,614 B
  (sum 76,546,925 B); xz -9e chr20.fna 15,418,192 B (-4.57%, 74 s); bzip2 -9 chr20.fna
  17,272,338 B. Not integrated: FASTA recipe + dedup refs stored estimate 58,003,843 B
  (14,979,348 + 40,350,392 + 2,674,103; proportional block attribution) already below the
  standalone zstd sum; xz would add liblzma and change block format for 737,916 B on chr20.
- SF v3 384x3 plasmid: container 498,773,529 B (`8146a4c7…`, decoded `342d303b…`) vs fast64
  502,486,508 B (`82efc046…`, decoded `342d303b…`): only 3,712,979 B smaller, but Wave 5D
  re-verification 8T v3 encode 530.94 s wall / 3511.56 s user / RSS 4.00 GB + decode 526.74 s
  wall / 3540.50 s user / RSS 2.22 GB vs 4T fast64 encode 80.41 s wall / 257.97 s user /
  RSS 3.98 GB + decode 69.00 s wall / 243.28 s user / RSS 2.10 GB. Final archive uses fast64
  and still beats target by 14,230,301 B; v3 size is historical/standalone only.
- ONTC v2 compact metadata: see metadata probe; not integrated.

**Previous-vs-new / routing decomposition.** Old binary at base `718cb91`
(`/tmp/w6e/ontzip_old`, 10,209,719 B sha256 `f8d3d2fe…`) and new binary were compared on
the same 16 members, `--threads 12`, default blocks/level:
- (a) old code + old manifest (`manifest_old.tsv`): **1,774,226,261 B** `0991bec8…` (+327 B
  metadata-only variance vs documented 1,774,225,934 B `c9351e11…`; compressed blocks
  identical 1,767,877,836 B, meta raw 8,919,218 vs 8,919,209). Create 822.81 s real /
  1128.06 s user / 11.35 s sys, max RSS 3,022,159,872 B (peak 3,052,440,552 B), load
  3.66->5.08. Verify OK 16/16: 1115.84 s real / 3230.14 s user / 12.33 s sys, max RSS
  1,484,488,704 B (peak 1,621,837,672 B), load 4.84->8.85.
- (b1) old code + new manifest verbatim (`manifest.tsv`): **1,841,008,597 B** `faf9442e…`
  (+66,782,336 B worse): old parser ignores cols 6–11; old `best` routes all BAMs to BAMZ v1
  (demo 39,582,837 / normal 48,523,856 / tumor 109,754,801) and `.fastq.gz` zymo to `auto`
  storing 711,760,223 B decompressed content (kind=1) vs FQZ5 168,120,059 B. Create
  1202.20 s real / 1093.21 s user / 6.89 s sys, max RSS 3,019,243,520 B (peak
  3,168,275,480 B), load 3.74->9.58.
- (b2) old code + routing-only manifest (`manifest_old_routing.tsv`; old syntax, BAMZ v4
  tumor): **1,758,065,884 B** `ff368f95…` (-16,160,377 B vs (a); routing-only gain). Create
  1194.19 s real / 2180.64 s user / 9.56 s sys, max RSS 2,832,007,168 B (peak
  2,962,574,288 B), load 3.74->9.98.
- (c) new code + new manifest: **1,724,511,114 B** `678a5f92…` (-33,554,770 B vs (b2);
  -49,715,147 B / -2.802% vs (a); -49,714,820 B vs documented baseline). Code-change gain:
  FQZ9 zymo -12,490,038 B, B5Z3 uhr -10,857,777 B, SF fast64 plasmid -9,236,033 B plus
  block/metadata differences. Create first run 2473.34 s real / 4146.23 s user / 20.91 s sys,
  RSS 4,546,494,464 B under load 71.84->34.87; lower-load repeat 1348.88 s real / 3732.28 s
  user / 18.61 s sys, RSS 4,041,867,264 B (peak 3,504,771,200 B as logged), load 3.74->6.09,
  byte-identical `678a5f92…` 1,724,511,114 B (wall 1.83x faster under lower load; user CPU
  -10%; sizes/SHA unaffected). Verify first run 2835.17 s real / 10693.68 s user / 49.29 s
  sys, RSS 2,144,059,392 B under load 62.93->21.15 (repeat in RESULTS.md). Decode user CPU
  is 3.31x old (10,693.68 vs 3230.14 s; BAMZ v4 vs BAMZ v1 + FQZ9/SF vs FQZ5/SCM3/B5Z2 +
  12T overhead); wall 2.54x in these runs (different load); max RSS 2.14 vs 1.48 GB.
  Per-member extraction 16/16 matched originals in 1121.7 s wall (4 workers x 4T, load ~50).
  Full details: `experiments/ontc-v2/RESULTS.md`.

**Tests and gates.** `tests/corpus_tests.blood` 10/10. Standalone Wave 6E build (base
`718cb91`): `blood check` ok; `blood lint` 0 findings; `blood test --timeout 120` **269/269**;
`blood build -o build/ontzip` ok (`build/ontzip` 10,226,259 B sha256
`8f0cdb1a617d1045958ec8e821df653678ce865bc2a59a518237746e440d7421`); `./build/ontzip selftest`
**34/34**; `make linux` ok (`build/ontzip-linux` 10,297,872 B static x86-64 ELF sha256
`e66515652efb1d8b261cbe8ce5bba3e74fc909e915d6baf6f8a3984fd64ef80c`; runtime on x86-64 Linux
unverified locally). Rebased onto main `2cb9563` (Wave 6A FQZ10 + Wave 6B BAMZ v5 + Wave 6C VCF4) for landing (measured on Blood v0.0.25):
gates on the rebased build: `blood check` ok, `blood lint` 0 findings, `blood test --timeout
120` **272/272**, `blood build -o build/ontzip` ok, `./build/ontzip selftest` **34/34**,
`make linux` ok; final binaries `build/ontzip` **11,581,427 B** sha256
`7cd19a29fc32be102804cde286bf01904a0dbbfaf546f29873ac4d911f0823f7` and `build/ontzip-linux`
**11,639,248 B** static x86-64 ELF sha256
`d6219ce9039ad14efcf0d1364df7ae6aef80c940585b5b34d4f72770ff7ad97f`. The 1,724,511,114 B
archive measurement above was made on base `718cb91` (BAMZ v4 / VCF3 / FQZ9 containers);
main's current BAMZ v5 / VCF4 / FQZ10 writers further reduce those containers when the
manifest is re-created on main (not re-measured in this landing).
Docs updated: `docs/USAGE.md`, `docs/PLATFORM.md` §22, `docs/SPEC.md` item 98 + summary row,
`docs/BENCHMARKS.md` Wave 6E + provenance row, `docs/EXPERIMENTS.md`, `README.md`,
`experiments/ontc-v2/RESULTS.md`.

### Wave 6D: BEDZ v3 ratio frontier (negative/partial result — no root change)

Full analysis, prototype source, C/Python floor and mixing experiments, and reproduction
commands are in `experiments/bedz3/` (`RESULTS.md`, `src/codec.blood`, `scripts/`). The
prototype was kept out of the root codec: it reaches only **1.43%** same-block-size gain on
GIAB (below the 3.0% target and below the ~1.86% theoretical ceiling for this model
direction) while decoding **1.8–1.9x slower** than BEDZ v2 (limit <= 1.5x), and it adds
3–126 B of `flags2` header overhead to the other six BED files.

- Target: GIAB `corpora/wave4/bed/giab_hg001_happy.bed` <= 10,423,451 B (-3.0% vs BEDZ v2
  root 10,745,826 B at default 32 MiB / 5 blocks). Baseline v2 64 MiB BEDZ container:
  10,736,083 B (root 64 MiB 10,736,262 B, root overhead 179 B; root 32 MiB vs experiment
  32 MiB overhead 275 B).
- Prototype v3 (format version 3, v2 decoder retained, `flags2` per column): GIAB 64 MiB
  BEDZ container **10,582,699 B** (root-equivalent estimate 10,582,878 B), **-153,384 B
  (-1.429%)** vs v2 64 MiB and **-162,948 B (-1.516%)** vs root default 32 MiB; still
  159,427 B above the 10,423,451 B target. GIAB compression ratio 15.54x → 15.76x.
- Other 6 BED files (v3 vs v2 BEDZ 64 MiB): trf 963,067 vs 963,064 (+3 B); calls 968 vs
  962 (+6 B); v4.2.1 1,214,451 vs 1,214,448 (+3 B); sv_tier1 119,528 vs 119,525 (+3 B);
  draft 1,213,938 vs 1,213,935 (+3 B); pileup 7,104,086 vs 7,103,960 (+126 B). All extra
  bytes are one `flags2` byte per column per block (18 x 7 = 126 on pileup); a port would
  emit it only for DNA columns.
- Round-trip byte-identical on all 7 BED files (v3 enc/dec, 64 MiB blocks; decoded raw
  SHA-256 matches original): GIAB `8ec49d7a…`, trf `729cbb38…`, calls `85907129…`, v4.2.1
  `fba9a57c…`, sv_tier1 `a9bf43a2…`, draft `87a06d48…`, pileup `acff2922…`. Legacy v2
  decode verified with the v3 binary: GIAB v2 64 MiB container (`/tmp/full_v2.bedz`) and a
  v2 2M subset container both decode to matching SHA-256. Experiment package `blood check`
  ok, `blood test --timeout 120` 13/13; no root codec changes, so root gates were not run.
- Theoretical floor (v2 single-block columns: chrom 2,899 B; ref len 490,090 B; ref base
  1,789,995 B; start bucket 2,243,459 B; start extra 4,595,677 B; alt len 423,347 B; alt SNP
  799,734 B; alt ps 6,161 B; alt mid 366,030 B): start total 6,839,136 B = 9.342 bits/line
  with bucket floor ~3.016 + extra ~6.273 bits/line -> ~39 KB max gain; DNA + lengths
  3,875,357 B -> ~140 KB max gain; 32 → 64 MiB block resets save 9,468 B on GIAB (~4,922 B
  per reset) and ~30 KB on pileup; 128 MiB is disallowed by `MAX_BLOCK_SIZE = 67_108_864`
  and tests. Realistic total ~200 KB (~1.86%), so 3.0% (322 KB) is unreachable without new
  information (reference genome/context prediction or cross-block reuse).
- Prototype design: reorder GIAB columns to `[chrom, ref DNA, alt DNA, start, end]`;
  5-bit start bucket tree (0..30 + escape 31 + 6 raw bits), top bit single model and lower
  4 bits 6-model logistic mixer `{11,7,12,4,0,28}` (model 28 = `p1c` context, 16,384);
  start extra `(bucket,i,ema16)`; ref SNP raw 2 bits when no single-base N, multi-base
  4-model mixer (v2 exact 186,624 + h5m64 65,536 + order-8 match 2^18 u16 conf cap 7 +
  o8h64 65,536); alt SNP ref-only context `ref_code` 0..4; alt mid 5-model mixer
  `{h5m64, match61, h6m64, h8m64, p2}`; ref/alt length 4-bit trees with escape for long
  ref alleles; fixed-point logistic `MixTree` with 4,096-entry stretch/squash tables.
- Rejected experiments (GIAB, single-block-equivalent bytes saved vs v2): start bucket
  single-context tweaks all worse (best `ema6+al15` +5,011 B at 262k contexts; `ema6`
  +1,736 B; `al7` +3,164 B); start logistic mixing 9 models +37,365 B full tables / +36,220
  half / +35,402 quarter; 8 models +36,988 B; 8 with model 28 +37,481 B; 7 +34,365 B; 6
  `{11,7,12,4,0,23}` +33,006 B; 6 with model 28 +34,086 B; 5 +30,797 B; 4 +28,040 B;
  15 models +35,314 B; per-bit skip losses -4,682 / -8,541 / -9,753 / -7,995 B. Start
  extra: static H(extra|bucket) 6.2795 vs v2 effective 6.2774 bits/line; mixing only
  ~3.8–4.0 KB; Blood `ema16` only ~60 B full. Lengths: mixing 5–7 models only 1.7–1.9 KB;
  single contexts worse (ref -26 B, alt -19 B). Ref base: match60 +13,313 B all / +13,115 B
  multi-only; +h5m64 +17,704/+17,496 B; +o8h64 +21,643/+21,445 B; +period +21,774/+21,593 B.
  Alt SNP: ref-only 5 contexts +5,492 B, count limit 1,024 best. Alt mid: single h5m64
  +77,690 B, match61 +42,785 B, h5m64+match61 +86,444 B, 3-model +90,211 B, 4-model
  +92,957 B, 5-model ~93.1–93.5 KB. ps 6,161 B and chrom 2,899 B not optimized.
- Speed/RSS (host load average 113.31 earlier from sibling Wave 6 jobs; final full-file runs
  re-run at load ~28, still contended; `/usr/bin/time -l`, no instruction/cycle counters):
  full GIAB 64 MiB encode v2 4.85 s wall / 3.40 s user / RSS 613,761,024 B vs v3r 7.20 s
  wall / 4.70 s user / RSS 621,199,360 B (1.48x wall / 1.38x user / +1.2% RSS); decode v2
  4.04 s wall / 2.33 s user / RSS 374,751,232 B vs v3r 7.29 s wall / 4.35 s user / RSS
  393,297,920 B (1.80x wall / 1.87x user / +4.9% RSS). Earlier load-113 runs gave decode
  ~2.0x user (v2 2.65/3.24 s vs v3r 5.52/5.74 s) and encode 1.41–1.92x. Concurrent pair on
  1M subset (28,703,241 B raw, load ~28): encode v2 0.73 s wall / 0.52 s user / 92,717,056 B
  RSS vs v3r 1.05 s / 0.81 s / 103,514,112 B (1.44x wall / 1.56x user); decode v2 0.52 s
  wall / 0.38 s user / 66,600,960 B vs v3r 0.97 s / 0.72 s / 82,362,368 B (1.87x wall /
  1.89x user); 1M container 1,721,141 B vs 1,746,800 B (-25,659 B, -1.469%). Decode fails
  the <= 1.5x speed constraint in isolated and concurrent runs; encode is borderline.
- Decision: no root changes. Root `src/` and codec docs untouched; prototype remains in
  `experiments/bedz3/` as evidence. Next step for 3% would need a new information source
  (reference genome/context prediction) or cross-block/whole-file model reuse, not further
  tuning of these models.
## Wave 7A — ONTC joint FASTQ+BAM recipe (BFQ1) (2026-12-30)

Branch `wave7a`, base `ca259e0` ("Upgrade to Blood
v0.0.26", 2026-12-30), Blood 0.0.26, samtools 1.25. Integration of the frontier S3 lane
(`experiments/frontier-crossformat/`, base `76a3a82`) with independent verification.

**Hypothesis / mechanism (S3).** For a BAM and a FASTQ derived from it by `samtools fastq -T
'*'`, every FASTQ record is a deterministic function of the BAM record: filter `flag & 0x900
== 0`; header = `@qname` + SAM-formatted aux tags; SEQ = BAM SEQ (reverse-complemented on
`flag & 0x10`); QUAL = BAM QUAL + 33 (reversed on `flag & 0x10`); plus line `+`. Storing the
FASTQ as an ONTC member with only a `BFQ1` recipe referencing the BAM member stores SEQ/QUAL
once (in the BAMZ v5 member) and avoids the FASTQ member's content entirely; S3 killed the
alternative BAM-references-FASTQ design (H2: stripped BAM 9,507,759 B + xz FASTQ =
137,115,711 B, worse than the joint archive) and POD5+FASTQ header/order dedup (H4: 0.066%
pair saving).

**Ported change.** `src/corpus/fastq_bam.blood` (new; BFQ1 v1 encode/parse/derive/reconstruct),
`KIND_RECIPE_BAM_FASTQ = 6` + `bam-fastq`/`fastq-from-bam` mode in `src/corpus/archive.blood`,
`RECIPE_BAM_FASTQ = 4` in `src/corpus/recipe.blood`, `extract_bam_fastq` + dispatch in
`src/corpus/extract.blood`, `push_aux_value` exported in `src/platform/interop.blood`, usage
text in `src/corpus/cli.blood`, `FmtC` needs added to corpus functions/tests,
`@derive(Copy)` on `ReconState` (lint 0 findings). S3 `root.patch` applied with two trivial
conflicts (Wave 6E usage line; test appended after the Wave 6E test). ONTC stays v1; kind 6 /
recipe 4 are append-only. Tests: kept S3 `"corpus bam-fastq joint recipe roundtrip and
exceptions"` (44 B implicit recipe + explicit order/header/SEQ/plus/QUAL exceptions + extra
record) and added `"corpus bam-fastq rejects malformed recipes and bad references"` (bad
magic, truncated recipe, wrong raw length -> Mismatch, wrong record count -> Invalid, encode
rejection of non-ONTZ reference, forward reference, missing column 3). `tests/corpus_tests.blood`
12 tests.

**Independent verification (not just S3 numbers).**
- Regenerated FASTQ: `samtools fastq -T '*' corpora/wave2/demo_tumor.bam` -> 480,143,295 B
  sha256 `516dd4e9…`, 13,525 records, 221,451,311 bases.
- Joint compact archive (`--threads 4 --min-chunk 1048576 --max-chunk 8388608 --mask-bits
  20`) **107,161,847 B** sha256 `aded78c0…` (byte-identical to S3's archive): members
  chr20.fna content 64,444,167 B; demo_tumor.bam ontz+recipe bam2 content 92,390,658 B;
  tumor.fastq kind=6 recipe=4 content=0 chunks=0 recipe=44 B; 84 chunks, 16 blocks,
  blocks_comp 107,123,562 B, meta_raw 95,853 / meta_comp 38,189 B; create 246.44 s real /
  634.24 s user / 2.00 s sys, RSS 2,225,635,328 B (host load ~5-12).
- Extracted/decoded SHAs: BAM BGZF `3d11695b…` (207,601,904 B; 1047.44 s / 2643.54 s user,
  RSS 832,929,792 B), FASTQ `516dd4e9…` (480,143,295 B; 1046.64 s / 2642.67 s user, RSS
  1,651,605,504 B), chr20 `0ff3eab7…` (65,518,244 B), decoded raw BAM `a1258890…`
  (382,070,490 B; 1044.75 s / 2629.19 s user, RSS 817,938,432 B). Timings under shared host
  load ~35-40 (≈1.8x S3's 574-613 s); sizes/SHAs load-independent.
- Per-file baselines re-measured: BAMZ v5 `--codec bam2 --ref chr20.fna --threads 4`
  **92,390,658 B** sha256 `8cdbe9d2…` (12 blocks, payload_bytes 92,389,842; 198.28 s real /
  605.23 s user, RSS 1,518,698,496 B); `xz -9e -T4` **127,607,952 B** sha256 `587ed5a4…`
  (198.68 s real / 376.88 s user, RSS 2,546,139,136 B; `xz -dc` SHA `516dd4e9…`); ontzip
  FQZ5/cons 24M 164,320,263 B (`36cdd3dc…`, 64.43 s real / 34.13 s user, RSS 356,958,208 B);
  FQZ10 `--codec fastq-nn` fails cleanly (`CodecError.Invalid { reason: fastq-nn header }`,
  tab-tag headers). Strongest pair 219,998,610 B -> joint **48.71%** (saving **51.29%**);
  FQZ5/cons pair 256,710,921 B -> **41.74%** (saving **58.26%**); 3.8713 bits/FASTQ base;
  11.55% of combined raw 927,732,029 B. FASTQ member adds 105 B (S3 bamref 107,161,742 B).
- **714 B BAMZ v5 discrepancy explained:** Wave 6B's 92,389,944 B is the C driver's B4
  container (102 B framing + 92,389,842 B payloads); CLI writes an ONTZ container (816 B
  framing + same payloads) = 92,390,658 B; 816 - 102 = 714 B.
- **Old-reader behavior** (`build/ontzip-base`, main `ca259e0`, 11,482,232 B sha256
  `41e595da…`): `corpus info` exit 0 (`kind=? recipe=4`), `corpus list` exit 0, `corpus
  extract tumor.fastq` exit 1 `corpus: unsupported: unknown outer recipe` (0-byte output
  created), `corpus range tumor.fastq` exit 1 `range extraction not supported for this
  recipe`, `corpus verify --threads 4` exit 1 (`OK chr20.fna`, `OK demo_tumor.bam`, `FAIL
  tumor.fastq: unknown outer recipe`, `verify: FAIL (1 of 3 members)`; 1050.91 s real, RSS
  844,578,816 B). No crash; existing members remain extractable.

**Rejected / negative (carried from S3).** H2 BAM-references-FASTQ (empirical 137,115,711 B
pair vs 107,161,847 B joint; lower bound 134,414,847 B), H4 POD5+FASTQ (505,786,629 B vs
506,122,732 B = 0.066% saving; kill <10%), SPRING on tab-tag headers (`No reads found`),
CoLoRd on tumor FASTQ (SIGSEGV), FQZ9/FQZ10 on tab-tag headers (`fastq-nn header`), FQZ5/cons
header expansion (FQZ3 headers 39.52 MB > 37.19 MB raw). Content-level estimate ~92,428,943 B
excludes the chr20 reference and is a projection, not a measured archive.

**Tests and gates.** Baseline `ca259e0`: `blood check` ok, `blood lint` 0 findings, `blood
test --timeout 120` 272/272, `selftest` 34/34, legacy conformance 49/49; `build/ontzip-base`
11,482,232 B sha256 `41e595da…`. Post-change: `blood check` ok, `blood lint` 0 findings,
`blood test --timeout 120` **274/274**, `blood build -o build/ontzip` ok -> **11,515,395 B**
sha256 `1378263de00283cb75114c6390e33a2e6be68d2e27f89ccf34cdaa9b61d8f251`, `./build/ontzip
selftest` **34/34**, `make linux` ok -> `build/ontzip-linux` **11,572,696 B** static x86-64
ELF sha256 `019cbbab3e05395d48b6ff1a123cd13790ae339fbf5daa3e1d5b33c9d9d5cb6a`, legacy
conformance **49/49** (15 legacy, 34 current). Full evidence: `experiments/ontc-joint/RESULTS.md`.
Docs updated: `docs/COMPATIBILITY.md`, `docs/SPEC.md`, `docs/USAGE.md`, `docs/PLATFORM.md`
§23, `docs/BENCHMARKS.md`, `docs/EXPERIMENTS.md`, `README.md`,
`experiments/ontc-joint/RESULTS.md`.

## Wave 6 H2d — final verification on integrated main `f4d7613` (Wave 6 + Wave 7A, 2026-12-30)

`origin/main` advanced from `88c67fb` to `f4d7613` (Wave 7A ONTC joint FASTQ+BAM recipe BFQ1)
while the initial Wave 6 H2d verification on `88c67fb` was in progress; the final verification
was re-run on the updated tree `f4d7613` (Wave 6A FQZ10 + Wave 6B BAMZ v5 + Wave 6C VCF4 +
Wave 6E ONTC v2 + Blood v0.0.26 upgrade `ca259e0` + Wave 7A; `main == origin/main` at
verification start). Build: `build/ontzip` 11,515,395 B sha256
`1378263de00283cb75114c6390e33a2e6be68d2e27f89ccf34cdaa9b61d8f251`; `build/ontzip-linux`
11,572,696 B static x86-64 ELF sha256
`019cbbab3e05395d48b6ff1a123cd13790ae339fbf5daa3e1d5b33c9d9d5cb6a`.

- **Gates:** `blood check` ok, `blood lint` 0 findings, `blood test --timeout 120` 274/274
  (with the `corpora` hardlink workaround), `blood build -o build/ontzip` ok (hash above),
  `./build/ontzip selftest` 34/34, `make linux` ok (hash above), legacy conformance 49/49
  (15 legacy, 34 current).
- **Conformance:** `tools/conformance.py --wave2` chunked over 5 balanced queues fresh on
  `1378263d…`: 64 experiments / 125 entries / 25 corpora, 0 failures, 0 probe failures,
  14 skipped; every entry `build_sha256=1378263d…`; tested 02:27:10Z–04:07:45Z.
  `docs/conformance/{results.json,leaderboard.md,README.md}` refreshed. `tools/conformance.py`
  FQZ9 exact-size assertions were stale after Wave 6A and updated to FQZ10 (76,417,107 /
  155,009,073 / 270,169,721 B; FQZ10 v2 gm 77,933,887 B, measured on the final binary).
- **Red team:** `experiments/redteam-wave4` gates (`blood check` ok, `blood lint` 0 findings,
  `blood test` 12/12, `blood build`, `selftest` 5/5) and all suites fresh on `1378263d…`:
  `serious_total=0`; corrupt 15 codecs / 27,437 cases (27,387 `clean_fail`, 50
  `accepted_invalid` bam2), fuzz 20 targets / 1,768 cases (1,216 file + 552 payload), stream
  21/21, cross_version 47/47 (21 legacy), platform 31/31, audit 39 probes (38 ok, 1 info,
  0 defects). `audit_probe.py` expected `auto` on VCF to emit `VCF3`; updated to `VCF4`
  (Wave 6C; byte-exact round-trip verified). Red-team run window: 02:27:04–02:44:59.
- **Machine load:** ~16–42 (concurrent Wave 7 sibling jobs); sizes, ratios, round-trips
  and edge cases are deterministic, timings are pessimistic.

## Wave 7C — ONTC cross-member CRAM recipe (CRR1) (2026-12-30)

Base `origin/main` `13f6794` (Wave 6 H2d final verification on `f4d7613` + Wave 7A ONTC joint
FASTQ+BAM recipe BFQ1), Blood 0.0.26, samtools 1.25 / htslib 1.25 / htscodecs 1.6.7 /
libdeflate 1.27. Integration of the Wave 7B prototype (`experiments/ontc-crossfmt/` on the
Wave 7B worktree, base `ca259e0`) with independent verification.

**Hypothesis / mechanism.** `demo_tumor.v31.cram` (110,193,369 B) and `demo_tumor.bam`
(207,601,904 B) encode the same 14,990 records (identical SAM). CRAM v3.1 is a deterministic
container/block encoding of the BAM record stream plus reference; the archive already contains
the BAM2 member (92,390,658 B container, 382,070,490 B logical BAM stream), so a recipe only
needs the CRAM framing and per-block encoder choices, not the payloads. `CRR1` stores the
leading u32 LE BAM member index + magic, 26-byte CRAM file definition, header container
verbatim, per-container `nrec` + compression-header/slice-header/core blocks, per-external-
block `cid` + kind (0 raw, 1 libdeflate gzip level 1, 2 libdeflate gzip level 6, 3 htscodecs
rANS Nx16 + order byte), and EOF container bytes. Payloads are re-derived from the decoded
BAM + reference via the repo's `encode_slice_records` and recompressed identically.

**ID collision and port.** Wave 7A landed on `f4d7613` with ONTC kind `6` / recipe `4`
(`KIND_RECIPE_BAM_FASTQ`, `RECIPE_BAM_FASTQ`, `BFQ1`). The Wave 7B patch was built on
`ca259e0` and also used kind 6 / recipe 4; per the append-only policy in
`docs/COMPATIBILITY.md`, the CRAM recipe is assigned **kind 7** (`KIND_RECIPE_CRAM`,
`kind_name(7) = "cram-recipe"`) / **recipe 5** (`RECIPE_CRAM`). Ported: `third_party/htscodecs/`
(vendored htscodecs 1.6.7 rANS subset, 20 files incl. `LICENSE.md`, commit
`b9fc194f772e45bb0a1f44b08cbf8697a1384bae`, BSD/Public Domain); `package.blood` (FFI symbols,
libdeflate `gzip_compress.c`/`crc32.c`/`x86/cpu_features.c`, 6 htscodecs C sources,
`third_party/htscodecs` include dir); `src/cram/cram_native.c` (`cram_recipe_extract_file`,
`cram_recipe_rebuild_file`); `src/cram/cram.blood` (wrappers); `src/corpus/archive.blood`
(`CramRecipeHit`, `try_cram_recipe`, `best`-mode CRAM hook, `kind_name`); `src/corpus/extract.blood`
(`extract_cram_recipe`, dispatch, `FmtC` need added because `materialize_ref` requires it after
Wave 7A); `src/corpus/recipe.blood` (`RECIPE_CRAM = 5`). Wave 7A BFQ1 code/tests unchanged.
Tests: `tests/corpus_tests.blood` 14 tests (2 new: `"corpus cram recipe roundtrip and
verification"`, `"corpus cram recipe fallback and malformed recipe rejection"` covering direct
C API round-trip, bad magic/truncated recipe/non-CRAM input, mutated-reference fallback,
truncated-CRAM fallback, CRAM-before-BAM fallback).

**Independent verification (not just Wave 7B numbers).**
- Full 16-member ONTC archive (`experiments/ontc-cram-recipe/manifest.tsv`, `--threads 12`):
  **1,610,350,362 B** sha256
  `0591251f3e9d0b089cab539715b674613eb9bc3eed16a6cc5cd07431c99d8292` vs ONTC v2
  1,724,511,114 B (`678a5f92…`) = **-114,160,752 B (-6.620%)**; recipe-attributable
  **-110,500,616 B (-6.408%)** = CRAM raw chunks -110,193,369 B + metadata delta -307,247 B
  (recipe +465,311 B, chunk table -342,528 B, chunk ids -42,816 B, block table -336 B,
  needed_contigs +7 B; meta comp 6,278,760 → 5,971,513 B); base-codec container gains
  -3,574,988 B (demo.bam -876,163; demo_normal -496,638; demo_tumor -1,149,705; giab VCF
  -431,534; zymo -620,948) and block residual -85,148 B. Member 15 `kind=7 recipe=5
  content=0 chunks=0 recipe_bytes=465311` referencing member 5 `demo_tumor.bam`; recipe
  465,311 B raw = 0.422% of the CRAM (43,863 B zstd -19, 0.0398%); archive 213,977 chunks /
  288 blocks / unique 2,415,312,232 B / referenced 2,509,860,752 B / dedup 94,548,520 B /
  blocks_comp 1,604,378,753 B / meta raw 8,841,495 B comp 5,971,513 B. The archive is 1 B
  smaller than the Wave 7B prototype (1,610,350,363 B `fb40cc2f…`) only because metadata
  kind/recipe bytes changed (`meta_comp` 5,971,513 vs 5,971,514 B); content/block/member SHAs
  identical.
- Create: 936.07 s real / 3,105.48 s user / 15.11 s sys, max RSS 4,151,738,368 B (peak
  footprint 3,607,531,720 B), instructions retired 38.30e12, host load ~2–9 (ONTC v2 baseline
  2473.34 s / 4146.23 s user / 20.91 s sys, RSS 4,546,494,464 B at load 72→35; repeat
  1348.88 s / 3732.28 s / 18.61 s, RSS 4,041,867,264 B at load 3.7→6.1; Wave 7B prototype
  2509.75 s / 4213.23 s / 47.06 s, RSS 3,236,446,208 B, peak footprint 4,159,197,792 B,
  38.59e12 instructions at load 38–56).
- Verify `--threads 12`: **OK 16/16**, `verify: OK (16 members)`; all 16 SHA-256 values match
  the ONTC v2 originals, CRAM `176fc846b7b34a0101a8b75fa7811e2b2656cd8ae36fccbadeff0d1896a5e7ce`;
  2392.17 s real / 18,798.10 s user / 39.99 s sys, max RSS 3,158,540,288 B (peak footprint
  3,062,483,896 B), instructions retired 57.28e12, host load ~6–19 (ONTC v2 baseline 2835.17 s
  / 10,693.68 s user / 49.29 s sys, RSS 2,144,059,392 B at load 63→21; Wave 7B prototype
  3395.53 s / 17,152.87 s user / 118.57 s sys, RSS 2,393,849,856 B, peak footprint
  2,841,332,472 B, 57.49e12 instructions at load 21→156). Extra verify cost is dominated by
  re-decoding the demo_tumor BAM2 container during CRAM extraction, plus the ~7 s C rebuild.
- Extract CRAM member: 689.82 s real / 6,978.93 s user / 24.40 s sys, max RSS 1,056,374,784 B
  (peak footprint 986,711,432 B); output 110,193,369 B SHA-256 `176fc846…` = original. Temp
  files in `/tmp` (~650 MB peak: 92 MB BAM2 container, 382 MB decoded raw BAM, 65 MB ref,
  110 MB rebuilt CRAM), removed by `defer`.
- Generalization: tiny fixture (`tests/fixtures/cram/sample_default.cram`, 1,666 B) archive
  3,150 B vs old-base 3,414 B, recipe 1,390 B, verify OK 3/3, extract byte-exact;
  `demo_normal` CRAM with `use_tok=0` (48,205,550 B `fa776e5f…`) recipe 130,033 B, archive
  57,345,971 B, verify OK 3/3, extract byte-exact; default samtools 1.25 encoding
  (48,205,532 B `7ba8e6e4…`, tok3 method 8) falls back to raw (extract -1); multi-contig
  `demo.cram` (53,936,597 B `674687c5…`) recipe extract 138,518 B, rebuild fails container 14
  (`rebuild: container 14 length mismatch got=3244987 want=3063925`) → raw fallback (archive
  139,685,115 B, verify OK 3/3, extract byte-exact).
- **Old-reader behavior** (`build/ontzip-base` from `f4d7613`, 11,515,400 B sha256
  `61fd8238…`): full new archive `corpus info` exit 0 (`member[15] … kind=? content=0 recipe=5
  raw=110193369 content_bytes=0 logical=110193369 chunks=0 sha256=176fc846… ref=chr20.fna
  needed=chr20`), `corpus list` exit 0, `corpus extract … demo_tumor.v31.cram` exit 1 `corpus:
  unsupported: unknown outer recipe` (0-byte output file created, no crash), `corpus range`
  exit 1 `range extraction not supported for this recipe`; extracting another member
  (`tb_nc000962.3.fasta`) succeeds (`a7ac0cce…`). Tiny new archive: `corpus info` `kind=?
  recipe=5`; `corpus extract` exit 1 `unknown outer recipe`; `corpus verify` OK members 0/1,
  `FAIL …: unknown outer recipe`, `verify: FAIL (1 of 3 members)` (exit 1). New binary on old
  archive (old-base stored CRAM raw kind=0): info/verify OK 3/3/extract SHA match.

**Rejected / not integrated.** Streaming/verify-caching optimizations from the Wave 7B
follow-up list were not integrated: C rebuild still writes a temp CRAM, BAM2 decode writes a
382 MB raw BAM temp, and verify re-decodes demo_tumor.bam (member 5) then demo_tumor.v31.cram
(member 15) separately; recipe streaming/caching could remove ~4–5k s user CPU of verify cost.
Recipe is encoder-version dependent and only raw/gzip(1,6)/rANS Nx16 external methods are
supported; other CRAMs fall back to raw. Multi-contig CRAMs with true cross-contig slices are
not supported by the rebuild (container 14 mismatch → raw fallback). Only `demo_tumor.bam` +
`demo_tumor.v31.cram` are SAM-identical in the 16-member archive; real-world frequency of
same-reads BAM+CRAM pairs was not statistically measured.

**Tests and gates.** `blood check` ok; `blood lint` 0 findings (1 advice:
`swappable_str_params` on `ontzip.cram.recipe_rebuild_file`; exit 0); `blood test --timeout
120` **276/276** (274 + 2 new corpus tests, with the hardlink corpora workaround); `blood
build -o build/ontzip` -> **11,583,107 B** sha256
`3eba740b858c6059a86bc1bf144b1445aade37abe5a75d6f9e900a5a4146e891`; `./build/ontzip selftest`
**34/34**; `make linux` -> `build/ontzip-linux` **11,681,008 B** static x86-64 ELF sha256
`d3791f60cca0fcb27c5a9e262930b00276ae1d2c99b89b84c618018ca4312647` (runtime on x86-64 Linux
unverified locally); legacy conformance **49/49** (15 legacy, 34 current;
`docs/conformance/legacy_fixtures.{json,md}` refreshed for `3eba740b…`). Full conformance
matrix and red-team suites were re-run fresh in H2e on `8494d77e…` (125 entries / 64
experiments / 25 corpora, 0 failures, 0 probe failures, 14 skipped, 34/34 key-size checks
match; red-team 0 serious; see the Wave 7C H2e section below). Full evidence:
`experiments/ontc-cram-recipe/RESULTS.md`. Docs updated: `docs/COMPATIBILITY.md`,
`docs/SPEC.md`, `docs/USAGE.md`, `docs/PLATFORM.md` §24, `docs/BENCHMARKS.md`,
`docs/EXPERIMENTS.md`, `docs/README.md`, `docs/ARCHITECTURE.md`, `README.md`,
`experiments/ontc-cram-recipe/RESULTS.md`.

## Wave 7C H2e — final verification on main `428fc7e` (Blood v0.0.28, 2026-12-30/31)

Verified on main `428fc7e5193386585ad813c41ca57a6498bc9d25` ("Upgrade to Blood v0.0.28" on top
of Wave 7C `ec03fac` ONTC cross-member CRAM recipe `CRR1`; includes Wave 6A FQZ10 + Wave 6B
BAMZ v5 + Wave 6C VCF4 + Wave 6E ONTC v2 + Blood v0.0.26 upgrade + Wave 7A ONTC joint
FASTQ+BAM recipe BFQ1 + Wave 7C + Blood v0.0.28 upgrade). `origin/main` advanced during
verification to `b3bccdc` (Wave 8R: Apache-2.0 LICENSE, third-party license docs, README
daily-driver matrix, `.github/workflows/linux-verify.yml`) and then `6379e87` (Wave 8R:
x86-64 scalar SCM/SF decode fixes + workflow Linux binary sha); the H2e commit is rebased
onto `6379e87`. Build on `428fc7e`: `build/ontzip` **11,333,923 B** sha256
`8494d77ee1d0b48f4771db731087ee4868e19f63c1f554e9ef229ff9d3550e96`; `build/ontzip-linux`
**11,699,040 B** static x86-64 ELF sha256
`65082148ce386926b2794580d45818597cfa35685e01b8872a1f2e32ef7054be`. On rebased `6379e87`
(arm64 code unchanged) the macOS build is byte-identical `8494d77e…` and `make linux` gives
`build/ontzip-linux` **11,700,128 B** sha256
`b28835907dab49cad607282821ee9c1e8628bfe8bdfa6e2a749161418a0e3457` (matches the workflow).

- **Root gates on `428fc7e`:** `blood check` ok; `blood lint` 0 findings (1 pre-existing
  advice `swappable_str_params` on `ontzip.cram.recipe_rebuild_file`); `blood test --timeout
  120` **276/276** (with the `corpora` hardlink workaround for `chrom_acc_576.pod5` +
  `wave2/demo.bam`); `blood build -o build/ontzip` (hash above); `./build/ontzip selftest`
  34/34; `make linux` (hash above); legacy conformance **49/49** (15 legacy, 34 current;
  `docs/conformance/legacy_fixtures.{json,md}` refreshed for `8494d77e…`, updated_at
  2026-12-31T00:03:37Z).
- **Conformance:** `tools/conformance.py --wave2` fresh on `8494d77e…` over 5 balanced
  queues (`--experiment` / `--out-dir`), 2026-12-30T20:55:45Z–23:00:28Z, merged
  2026-12-31T00:04:57Z: **64 experiments / 125 entries / 25 corpora, 0 failures, 0 probe
  failures, 14 skipped**, every entry `build_sha256=8494d77e…` (no old-build rows), 34/34
  key-size checks match. `docs/conformance/{results.json,leaderboard.md,README.md}`
  refreshed. Full fresh discovery also skips 17 non-matrix experiment directories (bam-v3,
  bamz5, fast5, fqz10, fqz6, slow5, vcf4, vcf-v2, sig-frontier, platform, lit-fastq-reorder,
  lit-sigcomp-mlp, lit-signal-models, lit-vcf-context, integrated-bed, integrated-fast5,
  integrated-slow5); `results.json` keeps the canonical 14 skipped list.
- **Red team:** `experiments/redteam-wave4` gates (`blood check` ok, `blood lint` 0 findings,
  `blood test` 12/12, `blood build -o build/redteam-wave4`, `selftest` 5/5) and all suites
  fresh on `8494d77e…` (2026-12-30T19:04:57Z–19:18:51Z): **`serious_total=0`**; corrupt 15
  codecs / 27,437 cases (27,387 `clean_fail`, 50 `accepted_invalid` bam2, 0
  trap/crash/timeout/silent_corruption); fuzz 20 targets / 1,768 cases (1,216 file: 776
  `accepted_invalid` + 440 `clean_fail`; 552 payload `clean_fail`); stream 21/21;
  cross_version 47/47 (21 legacy); **platform 32/32** (adds the new ONTC kind 7 /
  recipe 5 `ontc_cram_recipe` probe, 44 corrupt/crafted cases, 0 serious); audit 39 probes
  (38 ok, 1 info, 0 defects). `results/wave4_summary.json` records build `8494d77e…`; all
  `results/*.json`, `run.log`, `wave4_report.md`, `audit_probe.json` and `audit_probe.log`
  refreshed.
- **Test-harness fixes (test-only, no runtime/codec changes):** `experiments/sig-cm/package.lock`
  updated `refs/tags/v0.0.23` → `refs/tags/v0.0.28` (`blood pkg update`); `tools/conformance.py`
  qualifies bare capability names in generated harnesses (`needs { Scm2C }` →
  `sig_speed2.scm2.Scm2C`, fixing the `sig-speed2` harness build); `experiments/redteam-wave4/tools/platform_test.py`
  adds `probe_ontc_cram_recipe`; `experiments/sig-edge/bench/sigedge` rebuilt locally
  (gitignored).
- **Key sizes re-reproduced on `8494d77e…`:** Wave 7C 16-member ONTC archive
  **1,610,350,362 B** sha256
  `0591251f3e9d0b089cab539715b674613eb9bc3eed16a6cc5cd07431c99d8292` (byte-identical to
  Wave 7C; `corpus create --threads 12`, 2671.57 s real / 4174.22 s user / 44.80 s sys, max
  RSS 2,875,064,320 B; member 15 `kind=7 recipe=5 recipe_bytes=465311`; chunks 213,977,
  blocks 288, unique 2,415,312,232 B, dup_saved 94,548,520 B, blocks_comp 1,604,378,753 B,
  meta_raw 8,841,495 B, meta_comp 5,971,513 B). Wave 7A joint archive **107,161,847 B** sha256
  `aded78c0b1c90285cc1fedf376bf9de0198074c9a8a1bd3727ebe3daf4046247` (byte-identical to
  Wave 7A; reproduced via a 1 GB RAM disk with `samtools fastq -T '*'` and `corpus create
  --threads 4 --min-chunk 1048576 --max-chunk 8388608 --mask-bits 20`). ONTC v2
  **1,724,511,114 B** (`678a5f92…`) is the historical baseline measured on base `718cb91`
  (BAMZ v4/VCF3/FQZ9) and is not byte-reproducible on current writers (Wave 7C decomposition
  attributes -3,660,136 B to Wave 6A/6B/6C codec changes).
- **Finding D26 (crafted ONTC metadata OOB trap; fixed in Wave 8F):** crafted ONTC metadata with
  out-of-bounds length fields and recomputed header/metadata CRCs traps with
  `blood trap: bounds_check in ontzip:ontzip.corpus.archive.open_archive at
  src/corpus/archive.blood:1753: index 2534 out of bounds for len 2534` (exit 101). Repro:
  tiny kind 7 archive from `tests/fixtures/cram`, set the kind 7 member's recipe length
  (`rlen`) to 100000 or 0x7FFFFFFF, recompress metadata with zstd, update
  `meta_comp_len`/`meta_raw_len`/`meta_crc`/header CRC32C, then `corpus verify`. Pre-existing
  ONTC metadata-parser bounds gap (since ONTC v2, not Wave 7C-specific); not added to the
  default suite because a fix needs a runtime change + new binary; repro script in the H2e
  report handoff. Follow-up: bounds-check member/ref string, hash, chunk-id and recipe
  lengths against the metadata buffer in `open_archive` before indexing.
- **Machine load:** high (~20–90; concurrent Wave 8 jobs); sizes, ratios, SHA-256 round-trips
  and edge cases are deterministic, timings are pessimistic. Full evidence:
  `docs/REDTEAM_WAVE4.md` §13.8, `docs/conformance/`, and the H2e report.

## Wave 8A — FST2 fast signal tier (2026-12-30)

**Hypothesis.** A 24-context EWMA predictor with a 144-symbol grouped alphabet and static
per-block 13-bit rANS (S13 `fasttier2.c` prototype) can be ported to Blood as an append-only
signal block mode (`FST2`, codec ID 1) that is within ~1% of SCM3 8M on ratio while encoding
several times faster than SCM3 and decoding in the 1 GB/s class, without changing any existing
codec output or default.

**Prototype re-verification (S13, the S13 worktree `tools/fasttier2`).**
On the same files: `plasmid_subset.ontr` 292,207,140 -> 116,223,343 B (6.3639 b/s, 32 blocks,
193.9 MB/s enc, RSS 479.6 MB), decode 1030.2 MB/s (8T, 0.270 s, RSS 228.1 MB), decoded SHA
`1fb964ab…` matches; `fast5_all.ontr` 15,305,922 -> 5,915,489 B (6.1884 b/s, 2 blocks, 148.7
MB/s enc; dec 816.1 MB/s), decoded SHA `eb9c5714…` matches; `fast5_x8.ontr` 122,447,264 ->
47,323,828 B (6.1884 b/s, 16 blocks, 187.9 MB/s enc). All three sizes match S13's claims.

**Implementation (`src/signal/fst2.blood`, `tests/signal_fst2_tests.blood`).** Magic `FST2`
v1; 32-byte block header + 16-byte ONTR header slot + per-read 54-byte metadata + per-read
6-byte stats (`mean` i32, `stdq` u16) + 24×144 u16 freq table (6,912 B) + 22-byte chunk
descriptors + chunk streams. Predictor `level += if |ri| > 40 { ri } else { ri >> 1 }`;
residual symbolization identical to SCM3/SFSH (exact |ri| ≤ 3, power-of-two buckets to 2044,
escape 143 + 32 raw bits); 24 contexts = `prev_abs` bucket 4 × level bucket 6 normalized by
per-read mean/std (`F2_LV_TAB`); static 13-bit rANS (`TOT=8192`, `RANS_L=8388608`) with exact
largest-remainder frequency normalization (integer remainder ordering identical to the
prototype); 64K-sample independent chunks; 4-way interleaved decode (`decode_chunk4`) with
scalar tail. Tables `F2_BASE/F2_EB/F2_NEG/F2_LV_TAB` copied from SCM3 `S3_*` and verified
identical to the prototype `S2_*` (base/eb/neg/lv all True). `@derive(Copy)` was removed from
`Header` (80 B) and `Lane` (72 B) to clear Blood lint. Wiring: `SIGNAL_MODE_FST2=9` and name
`fst2` in `src/codec.blood`; `--codec signal-fst2` alias, `--signal-mode fst2`, overheads
(`block_overhead` 262,144; `encode_overhead` 1,048,576), usage text in `src/io.blood`;
`encode_fst2_into`/`encode_fst2_into_hdr` and `decode_into` dispatch in `src/signal/codec.blood`;
`Makefile` sync-codecs mode 9 and `signal_decode ... needs { ontzip.signal.scm3.ScmC,
ontzip.signal.scm2.Scm2C }` (regenerated `src/codec_glue.blood`); `FST2` registry entry in
`src/platform/registry.blood` (codec ID 1, status stable, random_access block) and
`signal-fst2` name mappings in `src/platform/api.blood`, `src/platform/profiles.blood`,
`src/corpus/archive.blood`. `dec` auto-detects `FST2`; `--codec auto` is unchanged.

**Results (independently measured on the final tree).**

| Item | Value |
|---|---|
| `plasmid_subset.ontr` (292,207,140 B; 52 reads; 146,102,158 samples) | 8M: 20 blocks, **116,636,621 B** = 6.3866 b/s (+0.943% vs SCM3 8M 115,546,883 B; -2.525% vs SFSH 8M 119,658,273 B); 1M: 52 blocks 116,011,904 B (+0.402%); 2M 40 blocks 116,143,919 (+0.517%); 4M 28 blocks 116,343,907 (+0.690%); 16M 14 blocks 116,883,116 (+1.156%); 64M 5 blocks 117,641,209 (+1.813%) |
| `signal_subset.ontr` (138,208,120 B; 242 reads; 69,097,518 samples) | 8M: 16 blocks, **56,578,012 B** = 6.5505 b/s (+0.480% vs SCM3 8M 56,307,718; +0.866% vs SCM3 64M 56,092,001; -1.372% vs SFSH 8M 57,364,988; +1.631% vs SF v3 55,669,815; -5.437% vs VBZ 59,830,803); 1M: 90 blocks 57,019,338 B, verify 90/90 OK, decoded SHA matches |
| `plasmid_556.pod5` (556,222,416 B; 208 reads; 654,130,945 samples) | 8M: 91 blocks, **516,167,464 B** = 6.3127 b/s (+0.869% vs SCM3 8M 511,722,541; -2.592% vs SFSH 8M 529,901,363; +3.487% vs SF v3 498,773,529; -6.829% vs VBZ 553,997,927; -6.762% vs FLAC -8 553,602,435), round_trip OK, peak RSS 774.1 MB |
| `chrom_acc_576.pod5` (245,311,232 B; 966 reads; 282,753,070 samples) | 8M: 73 blocks, **231,325,124 B** = 6.5449 b/s (+0.500% vs SCM3 8M 230,175,242; -1.405% vs SFSH 8M 234,621,882; +2.017% vs SF chrom 226,750,552; -5.497% vs VBZ 244,780,185) |
| `fast5_all.ontr` / `fast5_x8.ontr` (scratch, rebuilt) | 5,913,096 B (2 blocks, 6.1859 b/s) / 47,298,835 B (15 blocks, 6.1851 b/s) vs prototype 5,915,489 / 47,323,828 B |
| Speeds (final runs, load 13.6–30.7) | `plasmid_subset` FST2 8M 8T enc 123.1 / dec 499.9 MB/s (1T 123.6 / 170.8; 4T 113.9 / 360.5; 12T 116.8 / 522.1; RSS 338.1 MB) vs SCM3 8M 8T 18.7 / 698.9 (RSS 390.2) and SFSH 8M 8T 127.2 / 1264.8 (RSS 339.6); `signal_subset` FST2 8M 8T 125.0 / 462.5 (RSS 194.3) vs SCM3 22.8 / 914.8 (RSS 275.6) and SFSH 294.4 / 1283.6 (RSS 195.0); `plasmid_556.pod5` FST2 8T 43.1 / 82.0 (RSS 931.3) vs SCM3 20.4 / 206.2 (RSS 1097.8) and SFSH 76.9 / 201.7 (RSS 982.9); `chrom_acc_576.pod5` FST2 8T 61.0 / 102.1 (RSS 321.7) vs SCM3 16.0 / 130.6 (RSS 533.0) and SFSH 72.5 / 159.0 (RSS 318.6) |
| Lower-load spot check (load 1.58) | `plasmid_subset` FST2 8T enc 136.9 / dec 539.5 MB/s RSS 324.9 MB; SCM3 8T 33.0 / 738.3; SFSH 8T 209.1 / 1727.0 |
| Prototype vs integrated size | plasmid 116,223,343 (32 blocks) vs 116,636,621 (20 blocks) = +413,278 B (+0.356%), caused by block partitioning (integrated 1M 52 blocks 116,011,904 B is smaller than the prototype); fast5_all -2,393 B, fast5_x8 -24,993 B, f5_100 single-block 2,881,903 vs 2,883,127 B (-1,224 B) from block boundaries/framing, exact decomposition not performed |
| Old reader (the pre-Wave-8A `build/ontzip`, 11,333,923 B `8494d77e…`) | FST2 90-block ONTR archive: `dec` exit 1 `CodecError.BadMagic` (no output), `verify` `ok: 0 failed: 90 first_error: bad_magic`, `info` exit 0 `magic=FST2 ver=1 access=unknown`; tiny POD5 FST2 archive: `dec` exit 1 `BadMagic` (no output), `verify` `ok: 1 failed: 1 first_error: bad_magic`, `info` exit 0 `P5MD=1 P5SG=1 access=unknown`; new binary decodes tiny archive byte-exact SHA `51fed1a0…` |
| A/B existing codecs | old vs new byte-identical on `signal_subset.ontr`: signal-fast 8M 56,818,260 B `1b15aad0…`; signal-speed 8M 57,364,988 B `b91e77ce…`; signal-scm3 64M 56,092,001 B `f41372f4…`; auto 8M 56,818,260 B `11f92265…`; `tiny_vbz.pod5` pod5 default `f3384eca…`, pod5 scm3 1M `8f9edd4e…` |
| Gates | `blood check` ok; `blood lint` 0 findings (1 pre-existing advice `src/cram/cram.blood:113`); `blood test --timeout 120` **284/284**; `build/ontzip` **11,383,475 B** sha256 `8c7254d9…`; `selftest` 34/34; `make linux` **11,733,216 B** sha256 `6d23e19e…`; legacy conformance 49/49 (15 legacy, 34 current; refreshed for `8c7254d9…`) |

**Failed / rejected levers.**

- **Wave 8A: 1 GB/s-class integrated decode not reached (superseded by Wave 8A2).** The S13
  prototype `fasttier2` measured enc 193.9 / dec 1030.2 MB/s on `plasmid_subset.ontr`; the
  integrated Blood port measured enc 123.1 / dec 499.9 MB/s at load 16.7 (0.63× / 0.49×).
  Blood FST2 decode was slower than SCM3 (698.9 MB/s) and SFSH (1264.8 MB/s) on the same run,
  and slower than SCM3/SFSH on POD5 (82.0 vs 206.2/201.7 MB/s plasmid; 102.1 vs 130.6/159.0
  chrom). Wave 8A2 (C decode kernel `src/ffi/fst2_kernel.c`) reaches **1291.9 MB/s plasmid /
  1467.7 MB/s signal_subset at 8T** (12T 1320.7 / 1459.5; load 3.1–4.3), 2.3–2.8× / 2.7–3.2×
  the Wave 8A Blood port and 1.1–1.2× the prototype's 8T/12T plasmid numbers; POD5 8T is 249.9
  / 215.8 MB/s (still behind SFSH 335.7 / 364.9).
- **`--codec auto` not switched to FST2.** Wave 8A decode was slower than the existing
  defaults and ratio 0.48–0.94% larger than SCM3 8M. After Wave 8A2 decode is above 1 GB/s on
  ONTR at 8T, but FST2 is still slower than SFSH 8T on every corpus (1291.9 vs 1998.4 plasmid;
  1467.7 vs 2673.1 signal; 249.9 vs 335.7 plasmid_556; 215.8 vs 364.9 chrom), SCM3 8T also
  beats FST2 on signal (1808.0 vs 1467.7) and chrom (247.6 vs 215.8), and FST2 is larger than
  SCM3 8M (+0.48–0.94%; SFSH is -1.37 to -2.59% smaller than FST2), so auto remains
  `signal-fast`/SFSH on ONTR and `pod5`/SCM3 on POD5.
- **1M blocks not made the default.** 1M improves ratio on `plasmid_subset` (116,011,904 B,
  +0.402% vs SCM3) but increases block count (52 vs 20), per-block tables (6,912 B each) and
  overhead, and is worse on `signal_subset` (57,019,338 B at 90 blocks vs 56,578,012 B at 16
  blocks with 8M); 8M remains the default and 1M–64M are supported.
- **Prototype block partition not replicated.** The prototype's 32-block split on
  `plasmid_subset` gives a smaller container than integrated 8M (116,223,343 vs 116,636,621 B),
  but changing ONTZ record-aligned block semantics for FST2 alone was rejected; integrated
  1M blocks recover a smaller size (116,011,904 B) when wanted.
- **POD5 `enc --codec signal-fst2` rejected (exit 2, `POD5 input requires --codec pod5 (or
  auto)`)** — consistent with `signal-scm3`/`signal-speed`; the supported POD5 encode path is
  `--codec pod5 --signal-mode fst2` (`bench --codec signal-fst2` on POD5 works).
- **SF v3 / VBZ baselines not re-measured.** They are the documented same-file values
  (`docs/RESULTS.md`); SF v3 plasmid v3 is ~48 min encode/decode at 8T. FST2 does not beat SF
  v3 on ratio (3.49% larger on plasmid, 1.63% on signal_subset, 2.02% on chrom).

**Tests and gates.** `tests/signal_fst2_tests.blood` adds 8 tests (full ONTR, headerless,
ONTR-readid headerless, edge residuals, determinism, container round-trip + chunk
independence, corrupt/empty rejection, truncation); suite 284/284. Wave 8A2 adds a ninth test
(`fst2 c decode matches blood reference`, suite 299/299 on base main `75b04c9`) and keeps the
Blood reference decoder as `decode_into_ref`. Full conformance matrix and
red-team suites were not re-run for Wave 8A at the time (latest were Wave 7C H2e on `8494d77e…`). Superseded by the H2f verification on `fd59bc10…` and the Wave 9 H2g final verification on `79bc926c…` (68 experiments / 129 entries, 0 failures; red-team 0 serious; see `docs/REDTEAM_WAVE4.md` §13.11). Docs
updated: `docs/COMPATIBILITY.md`, `docs/SPEC.md`, `docs/USAGE.md`, `docs/BENCHMARKS.md`,
`docs/PLATFORM.md`, `docs/EXPERIMENTS.md`, `docs/ARCHITECTURE.md` §4.9, `docs/README.md`,
`docs/RESULTS.md`, `docs/benchmarks/leaderboard.md`, `docs/conformance/README.md`,
`docs/conformance/leaderboard.md`, `docs/conformance/legacy_fixtures.{json,md}`, `README.md`.

## Wave 8D — ONTC v3 headroom pass: block compressor choice, metadata compaction, SV-VCF4 routing (2026-12-31)

Base `origin/main` `b97b2d1` (Wave 8A FST2 on `c1a2d3e`, Blood v0.0.28), worktree `wave8d`, manifest
`experiments/ontc-v3/manifest.tsv` (same 16 members/3 refs as Wave 7C; the two HG002 SV VCFs
routed as `ontz+recipe` + codec `vcf` instead of `best`). Inputs: S8 frontier-bounds results
(`results/BOUNDS_TABLE.md`, `results/corpus_ontc_v2_analysis.txt`). Scripts/evidence:
`experiments/ontc-v3/scripts/{ontc_blocks.py, analyze_v2.py, meta_v2_sim.py, bench_blocks.py,
lzc.c, lzma_vs_zstd.py}`. ONTZ payload formats unchanged; ONTC archive version 2 written;
v1 archives remain readable; pre-Wave-8D readers fail cleanly (`corpus: invalid: bad version`,
exit 1, no output file).

**Hypotheses / mechanisms.**

1. **Per-block compressor choice.** ONTC v1 stored every compressible block as zstd-19. Some
   blocks (FASTA text, raw VCF chunks) are better compressed by LZMA/xz. Hypothesis: choosing
   the smaller of zstd-19 and LZMA per block with an append-only block codec ID (`BLOCK_LZMA =
   2`) saves ~1.8–5.8 MB at acceptable encode/decode cost; xz -9e (LZMA SDK) should match
   `xz -9e` closely. Mechanism: `flush_block` compresses each block with zstd-19 and LZMA1
   alone (lc=3 lp=0 pb=2 fb=273 bt4 mc=0, dict = next power of two of raw_len clamped to
   [4 KiB, 16 MiB], vendored `third_party/lzma-sdk/` + `src/ffi/sf_lzma.c`), keeps the smaller
   if `< raw_len`, records codec 2 in the block table, block CRC32C unchanged.
2. **Metadata compaction.** ONTC v1 metadata (8,841,495 B raw / 5,971,513 B zstd) was dominated
   by the 32 B/chunk table (6,847,264 B) and u32 chunk ids in members (914,452 B). Hypothesis:
   delta-varint chunk ids, a bare 4 B/chunk raw-length chunk table, dropping the per-chunk
   16 B hash/block id/offset/CRC32C (block CRC32C and member SHA-256 checks remain), and
   smaller-of zstd-19/LZMA metadata compression save ~5.4 MB. Mechanism: `push_member_v2`
   (zigzag delta varints), v2 chunk table (u32 LE raw_len), header byte 6 `meta_codec`
   (`META_ZSTD = 0`, `META_LZMA = 1`), `open_archive` reconstructing `chunk_block`/`chunk_off`
   by exact block tiling and validating the block table; `--no-lzma` opt-out.
3. **SV-VCF4 routing.** S8 estimated 15.11 MB from routing the two HG002 SV VCFs through the
   ONTZ VCF4 codec instead of BGZF-recipe chunks (uncompressed VCF text compressed by zstd
   blocks). Hypothesis: `ontz+recipe` + `vcf` (existing kind 3 / recipe 2) saves ~17.6 MB and
   range/verify stay correct if `corpus range` can decode the ONTZ container and rebuild the
   requested BGZF blocks. Mechanism: manifest change only + `extract_range_ontz_bgzf` (VCF/BED
   in-memory container decode; BAM/BAM2 temp-file decode).

**Results (independently measured on the final tree).**
- Full 16-member archive (`--threads 12`, host load ~30–60): **1,590,048,095 B** sha256
  `6a539e66387a4a997f2a1896f42ceba4e0b8f3083c9b267e4e72920b682fdc19` vs Wave 7C
  **1,610,350,362 B** (`0591251f…`) = **-20,302,267 B (-1.261%)**: metadata **-5,438,094 B**
  (raw 8,841,495 → 1,958,981; comp 5,971,513 → 533,419 LZMA; sections members 1,986,796 →
  1,255,226, refs 507, chunk_table 6,847,264 → 698,144, block_table 6,912 → 5,088); blocks
  **-14,864,173 B** = LZMA block choice **-1,868,681 B** (28 LZMA blocks 235,054,547 →
  53,490,329 vs zstd -19 CLI 55,359,010) + SV-VCF4 routing **-17,593,823 B** (two SV VCFs:
  sup 44,040,868 → 20,639,970 B container, 1,972 chunks, logical 546,000,094; tier1 25,738,211
  → 10,469,194 B, 993 chunks, logical 154,770,760; total 31,109,164 B stored raw vs baseline
  48,702,987 B in 80 zstd blocks, unique raw VCF chunks 670,986,773 after 29,784,081 B dedup
  between the two VCFs) + block-stream residual **+4,598,331 B** (loss of the 29.8 MB dedup,
  incompressible FASTA blocks stored raw/zstd, block boundary shifts). Archive structure: 16
  members, 3 refs, 174,536 chunks, 212 blocks (182 raw 1,523,587,701 B; 2 zstd 16,792,375 →
  12,436,550 B; 28 LZMA 235,054,547 → 53,490,329 B), unique 1,775,434,623 B, referenced
  1,840,199,062 B, dedup 64,764,439 B, chunk_refs 182,844, blocks_raw 1,775,434,623 B,
  blocks_comp 1,589,514,580 B, meta_raw 1,958,981 B, meta_comp 533,419 B (meta_codec 1).
- Create: 3,373.94 s real / 4,699.86 s user / 37.22 s sys, max RSS 4,083,040,256 B (peak
  footprint 4,301,050,584 B) at load ~30–60 (contended with sibling worktrees; not comparable
  to Wave 7C 936.07 s at load ~2–9). Verify (`--threads 12`): **OK 16/16**, 2,403.17 s real /
  18,294.81 s user / 66.11 s sys, max RSS 3,329,671,168 B (peak footprint 3,272,002,752 B).
  Per-member extract (`--threads 12`, load ~16–17): chr20.fna 2.00 s / 41,304,064 B RSS;
  demo.fasta 5.64 s / 41,369,600 B RSS; sup SV VCF 4.36 s / 625,442,816 B RSS (SHA
  `ab4108ff…` = source); tier1 SV VCF 4.92 s / 276,791,296 B RSS (SHA `1bc8e515…` = source).
- Range (64 KiB, byte-exact vs `dd`): sup SV VCF 1.11 s / 1,188,659,200 B RSS (sha `8e7b5d6a…`);
  tier1 SV VCF 0.72 s / 371,015,680 B RSS (sha `4a7ba250…`); BED 2.75 s / 845,004,800 B RSS
  (sha `0695e7eb…`); pre-route chunk path 0.02 s / 28,131,328 B RSS (measured earlier in the
  wave on a 2-member test archive). POD5/CRAM range still reject cleanly (`Unsupported`).
  Intermediate temp-file implementation: sup 0.50 s / 352,518,144 B RSS, tier1 0.40 s /
  239,534,080 B RSS, but wrote the 546 MB / 155 MB decoded member to `/tmp`; replaced by the
  in-memory VCF/BED path (higher RSS, no decompressed temp file). BAM/BAM2 ONTZ+BGZF range
  keeps the temp-file decode path (tiny fixture test passes; heavy for large BAMs: demo.bam
  range decodes 128 MB raw BAM + 238 MB reference to temp files and exceeded a 120 s tool
  timeout under load 17).

**Block-compressor benchmark (final archive 30 compressed blocks, raw 251,846,922 B, stored
65,926,879 B; 4 workers).** stored 65,926,879; brotli11 64,484,867 (-1,442,012; enc 700.88 s,
dec 2.05 s); xz9e 66,018,940 (+92,061; 217.59 s, 2.21 s); sdk_lzma 66,032,108 (+105,229;
241.53 s, 2.86 s); lzip9 66,138,890 (+212,011; 277.36 s, 5.77 s); zstd19 67,795,619
(+1,868,740; 217.62 s, 0.93 s); zstd22 67,892,121 (+1,965,242; 232.19 s, 0.98 s); ppmd16
68,440,413 (+2,513,534; 66.16 s, encode-only); ppmd32 68,862,493 (+2,935,614; 69.69 s,
encode-only); bzip2 72,176,330 (+6,249,451; 18.54 s, 6.85 s). All non-PPMd candidates
round-tripped ok=True. On the 28 LZMA blocks alone: stored 53,490,329 vs zstd19 CLI 55,359,010
= -1,868,681 B (`lzma_vs_zstd.py`); brotli11 52,034,081 (-1,456,248 vs stored) at 670.9 s vs
236.4 s for sdk_lzma (~2.84x). Baseline 7C-content benchmark (111 zstd blocks, raw
932,904,770 B; `/tmp` scratch later wiped by the OS during a device outage): LZMA smaller on
107 blocks saving 5,756,225 B (fasta 1,865,025; sv_vcf 3,891,074; zymo 126; bed 0); brotli11
won 110 blocks saving 6,988,141 B (enc 1,854.2 s); zstd22 only -51,632 B vs zstd19 (enc
1,020.9 s vs 806.9 s); bzip2 +18,110,656 (enc 435.2 s, dec 206.7 s); lzip9 +13,776,460 (enc
1,601.4 s, dec 244.4 s); sdk_lzma all-blocks +14,058,272 (enc 1,214.6 s, dec 113.1 s);
ppmd16 +25,208,816 (enc 1,476.3 s); ppmd32 +23,669,387 (enc 1,433.4 s); PPMd beat zstd on
block 115 (685,904 vs 841,406 stored; 7zz mem=64m o=16) but needs the external 7z binary;
brotli11 won 110 blocks saving 6,988,141 B at 4,569.3 s encode (baseline).

**Metadata simulation.** Baseline v1 metadata breakdown: members+recipes+ids 1,986,796; refs
507; chunk_table 6,847,264 (213,977 × 32 B); block_table 6,912; chunk fields hashes16
3,423,632 / lens 855,908 / block_ids 855,908 / offs 855,908 / crcs 855,908; ids_u32 914,452
(zstd 192,691, lzma 59,340) vs ids_delta_varint 230,189 (zstd 4,427, lzma 4,116); recipes
1,062,397 (zstd 238,296, lzma 204,772); needed_names 6,206. v2-format metadata simulated on
baseline content: raw 2,165,841, zstd19 681,546, lzma 588,690 → -5,382,823 B vs v1 compressed
metadata. Actual final metadata: raw 1,958,981 / comp 533,419 LZMA → -5,438,094 B vs Wave 7C
compressed (includes routing effects on member chunk-id lists).

**Rejected / not adopted.** brotli11 (-1.44 MB vs stored on final blocks, -6.99 MB on baseline
blocks) costs ~2.9x LZMA encode time (700.88 s vs 241.53 s on the 30 blocks) and would need a
new block codec ID + vendored brotli; left out (documented as the next headroom item).
zstd22 only -51,632 B vs zstd19 on baseline blocks and worse than stored overall on final
blocks (7,554 B win on 3 blocks) at slightly higher encode time. bzip2/lzip9/sdk_lzma-all/PPMd
are worse overall; PPMd needs external 7z and was encode-only. Temp-file decode for SV VCF
range was replaced by in-memory decode (no multi-hundred-MB decompressed temp file). BAM/BAM2
ONTC+BGZF range remains temp-file based and heavy; a streaming/partial ONTZ decoder for range
was not implemented. The CRAM-forced-raw control archive (~40 min create) was not run (time).

**Compatibility.** v1 fixture `tests/fixtures/ontc/legacy_v1.ontc` (17,750 B sha256
`efeabddf58743fbecfbc7ee9b4f2316e8b5919ac5025060c78bcd8b292131881`; produced with old binary):
`archive: ONTC v1`, verify OK 2/2, range identical to old binary. Old binary (`8494d77e…`,
pre-Wave-8D) on v2 tiny archive (`b2cd755a129ff937559d6fcdd7a3c3da061680aaa1b1defe036cf3f0588267ab`):
`corpus info/list/verify/extract/range` exit 1 `corpus: invalid: bad version`, extract creates
no output file. `corpus info` prints `archive: ONTC v1` / `archive: ONTC v2`.

**Tests and gates.** `tests/corpus_tests.blood` 17 tests (1141 lines; 13 `EncodeOpts` literals
updated with `use_lzma: true`; 3 new: `"corpus v2 archive lzma blocks and legacy v1 fixture"`,
`"corpus ontz bgzf recipe range extraction"`, `"corpus archive rejects bad version and metadata
codec"`). `blood check` ok; `blood lint` 0 findings (1 pre-existing advice
`swappable_str_params`; exit 0); `blood test --timeout 120` **287/287** (24.85 s real / 91.65 s
user / 5.18 s sys, RSS 1,777,336,320 B); `blood build -o build/ontzip` **11,400,179 B** sha256
`6da6bf75343573af564c5d65bdbbbb72a51f1f382242c29cc6f7a74e28c3203a` (19.93 s, RSS 884,506,624 B);
`./build/ontzip selftest` **34/34**; `make linux` -> `build/ontzip-linux` **11,751,072 B**
static x86-64 ELF sha256
`44de8539faf6c34371a8e8f9870443d3d08b72a6d6e7782451bc46d341f2ea07` (68.58 s real / 105.51 s
user / 13.38 s sys, RSS 948,142,080 B; runtime on x86-64 Linux unverified locally); legacy
conformance **49/49** (15 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}`
refreshed for `6da6bf75343573af…`). Full conformance matrix and red-team suites were not re-run for
Wave 8D at the time (latest were Wave 6 H2d on `1378263d…`). Superseded by the H2f verification on `fd59bc10…` and the Wave 9 H2g final verification on `79bc926c…` (68 experiments / 129 entries, 0 failures; red-team 0 serious; see `docs/REDTEAM_WAVE4.md` §13.11). Docs updated: `docs/COMPATIBILITY.md`,
`docs/SPEC.md`, `docs/USAGE.md`, `docs/PLATFORM.md` §25, `docs/BENCHMARKS.md`,
`docs/EXPERIMENTS.md`, `docs/ARCHITECTURE.md`, `README.md`.

## Wave 8C — BAMZ v6 AUX_MM predict-from-SEQ (S5 salvage) (2026-12-31)

**Hypothesis (S5, falsifiable).** ONT read MM/ML base-modification tags are largely
predictable from SEQ: the `C+h?` / `C+m?` headers plus per-CpG unmodified-run numbers can be
regenerated from the read's SEQ (and for hard-clipped / `L=0` records, from the same-name
primary record's SEQ). Storing only a token stream (predicted vs raw exception) instead of the
full MM string should shrink the AUX_MM section from ~903 KB (v5 tumor) to single-digit KB on
tumor, with small regressions possible where exceptions dominate (normal/demo).

**Prototype and measurements.** S5 prototype in
`experiments/frontier-pileup-bam/` (`tools/mm_codec.py`, `RESULTS.md`, `LEDGER.md`): full
tumor 14,990 records, 14,988 predicted, 2 "exceptions" that are canonical zero-CpG records;
MM raw 61,877 -> LZMA 169 B / zstd-19 110 B; round-trip mismatches 0; 43.09 s. A Python format
simulator (`sim_v6.py`, per-block MM6 streams with deferred cross-block primary prediction)
projected tumor raw 68,037 -> 5,296 B zstd / 4,759 B LZMA, normal 524,483 -> 83,539 / 80,081 B,
demo 2,609,742 -> 277,313 / 267,339 B, token kinds tumor `[13525,0,1465]`, normal
`[7154,373,115]`, demo `[3781,2132,719]`.

**Integration.** Ported into `src/ffi/bamz2.c` as payload version 6 (`BAMZ2_VERSION 6`,
`BAMZ2_VER_V5 5`, v4/v3/v2 unchanged): new self-contained AUX_MM `MM6` v1 section (header
table of tag prefixes, u32 n_tokens, meta token stream, exception stream; per-block streams
concatenated in the existing global AUX LZMA/zstd blob). Kind 0 predicts from the record's
SEQ; kind 1 stores the raw MM string in the exception stream; kind 2 stores a global primary
record index for hard-clipped / `L=0` / dedup records and defers reconstruction
(`MmDeferTok`/`MmDeferCtx`/`mm_apply_deferred`) until container decode finishes. Random
access (`bamz2_block_primaries` + `bamz2_block_decode_global` `prim_buf`) resolves primary
blocks, including cross-block primaries. v5 AUX_MM decode path is preserved (decode-only).
Registry: BAMZ v6 stable, v5 legacy-decode; new `tests/fixtures/legacy/bamz5.ontz` golden
fixture (1,376 B, sha256 `227cf7f9…`, source `428fc7e` v5 writer) makes legacy conformance
50/50 (16 legacy, 34 current). Tests: `tests/bam_tests.blood` v6 roundtrip + model/CLI test
updated; new `bamz v6 aux_mm predict v5 legacy corruption and determinism` test (cross-block
kind-2 fixture, exception record, 1T/4T determinism, v5 fixture decode, AUX_MM mutation and
truncation clean errors); platform/legacy/selftest compat assertions updated.

**Final measurements (same build, 32 MiB blocks, 4T, `--ref`; Blood v0.0.28).**

| Corpus | v5 container | v6 container | Delta | v6 bits/base | Decoded SHA-256 |
|---|---:|---:|---:|---:|---|
| `demo_tumor.bam` | 92,390,658 | **91,470,017** | -920,641 (-0.9965%) | 3.2596 | `a1258890…` = v5 |
| `demo_normal.bam` | 41,968,443 | **41,563,780** | -404,663 (-0.9642%) | 3.4250 | `656f95f8…` = v5 |
| `demo.bam` | 30,354,470 | **30,126,526** | -227,944 (-0.7509%) | 3.3742 | `cdb6ed56…` = v5 |

Section deltas (v6 vs v5): tumor AUX_MM 902,745 -> 5,834 (-896,911), AUX_STRUCT 36,996 ->
13,266 (-23,730), other sections unchanged; normal AUX_MM 472,663 -> 80,196 (-392,467),
AUX_STRUCT 14,549 -> 2,353 (-12,196); demo AUX_MM 267,627 (v5 demo section breakdown was not
captured), AUX_STRUCT 7,222, total -227,944. AUX_MM raw/compressed: tumor 70,960 -> 5,834 B
(LZMA), normal 524,711 -> 80,196 B, demo 2,611,180 -> 267,627 B. Token kinds from
`parse_mm6.py` on the final containers: tumor `{0:13525, 2:1465}`, 0 exceptions (all 1,119
cross-block kind-2 primaries resolved: block 0 has 272 cross-block primaries, block 11 has
735); normal `{0:7154, 1:373, 2:115}`; demo `{0:3781, 1:2132, 2:719}`; headers `C+h?`,
`C+m?`. Exception strings are stored raw (matching the S5/sim raw-exception projection; v5-style
delta coding of exceptions would have projected ~63.7 KB normal / ~217.8 KB demo LZMA but was
not implemented because the raw-exception format already meets the tumor target and keeps the
codec self-contained).

**Encode/decode timings and RSS** (`/usr/bin/time -l`, threads 4, same files; machine shared
with other crew threads, ambient load ~10–87, so wall times are inflated and variable; user CPU
is the like-for-like signal):

| Corpus | v5 enc real/user/RSS | v6 enc real/user/RSS | v5 dec real/user/RSS | v6 dec real/user/RSS |
|---|---|---|---|---|
| tumor | 141.56 s / 519.53 s / 1,543,733,248 B | 196.18 s / 596.63 s / 1,591,541,760 B | 345.30 s / 1,333.93 s / 816,742,400 B | 352.35 s / 1,359.44 s / 800,899,072 B |
| normal | 85.71 s / 253.65 s / 1,058,242,560 B | 177.88 s / 264.20 s / 1,032,175,616 B | 300.31 s / 1,149.39 s / 434,339,840 B | 307.88 s / 1,184.25 s / 424,443,904 B |
| demo | 71.03 s / 237.42 s / 2,214,264,832 B | 127.93 s / 242.82 s / 1,870,364,672 B | 445.98 s / 1,107.41 s / 835,977,216 B | 528.54 s / 1,124.21 s / 824,688,640 B |

User CPU: encode +2.3% (demo), +4.2% (normal), +14.8% (tumor); decode +1.5% (demo), +3.0%
(normal), +1.9% (tumor). RSS: encode -15.5% (demo), -2.5% (normal), +3.1% (tumor); decode
-1.4% / -2.3% / -1.9%. New binary decoding the v5 demo container produced the same SHA-256
(`cdb6ed56…`, 536.32 s real / 1,230.02 s user / 844,496,896 B RSS).

**Verification.** Decoded raw BAM SHA-256 equals the v5 decode on all three corpora (full
`dec` piped to `shasum -a 256`; no decompressed BAM written to disk). Old reader
(`ontzip-base`, v5 build sha256 `8494d77e…`) on `tumor.v6.ontz`: `verify` exit 1
`ok: 0 failed: 12 ... first_error: invalid: bam2 container decode failed`, `dec` exit 1
`codec error: CodecError.Invalid { reason: bam2 container decode failed }`; no crash. Legacy
conformance 50/50 (new `bamz5` fixture decoded at 1T/4T by the v6 reader; `bamz4`/`bamz3`/
`bamz2` fixtures unchanged). `verify`/`info --deep` 11/11 on a multi-block v6 container with
cross-block MM (`v6b_1024.ontz`); `get-block` 0..10 concatenated equals full decode (7,188 B),
`bam2sam` records match `samtools view`, and `index build`/`get-block` work with `prim_buf`.
MM6 corruption (byte mutations: bad magic/version/header count/header len/meta kind/meta len/
exception len/header id/primary out of range/truncated section, plus compressed-blob flip):
11/11 clean exit-1 errors on single-block `v6b_100000.ontz` and multi-block `v6b_1024.ontz`,
and 5/5 on the 12-block LZMA tumor container (`magic`, `meta_kind`, `prim_oob`, `trunc_sec`,
`blob_flip`), each `ontzip: codec error: CodecError.Invalid { reason: bam2 container decode
failed }`, no crash/hang. Encoder determinism: 1T and 4T encodes byte-identical
(`small_mm2.bam` block-size 1024: sha256 `d5ded3c2…`; mm fixture in Blood test). Tumor 12-block `verify`
passed 12/12 blocks (382,070,490 B, 423,676 ms); tumor `bam2sam`/`get-block` were not
completed because standalone block decode re-decodes cross-block primary blocks
single-threaded (O(container) per block; random-access mechanism verified on the 11-block
`v6b_1024.ontz`, details in `docs/SPEC.md` Wave 8C).

**Tests and gates.** `blood check` ok; `blood lint` 0 findings (1 pre-existing advice); `blood
test --timeout 120` **288/288** (287 + 1 net new test; with corpora hardlinks);
`blood build -o build/ontzip` -> **11,400,195 B** sha256
`be044e7e89d7cceb6be052928607436f4d7b729bb20057992621d2cc46f60560`; `./build/ontzip selftest`
**34/34**; `make linux` -> `build/ontzip-linux` **11,763,872 B** static x86-64 ELF sha256
`4905e9157dd3121f635bfa55e04ad9bcaf2d6016f84dbc2b328579e2daa31086`; legacy conformance
**50/50** (16 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}` refreshed for
`be044e7e89d7cceb…`). Full conformance matrix and red-team suites were not re-run for Wave 8C at the time (latest
were Wave 6 H2d on `1378263d…`). Superseded by the H2f verification on `fd59bc10…` and the Wave 9 H2g final verification on `79bc926c…` (68 experiments / 129 entries, 0 failures; red-team 0 serious; see `docs/REDTEAM_WAVE4.md` §13.11). Docs updated: `docs/COMPATIBILITY.md`, `docs/SPEC.md`,
`docs/USAGE.md`, `docs/PLATFORM.md`, `docs/BENCHMARKS.md`, `docs/EXPERIMENTS.md`,
`docs/ARCHITECTURE.md`, `README.md`.


## Wave 8F — ONTC metadata OOB bounds checks (D26 fix) (2026-12-31)

Base `origin/main` `8090544` (Wave 8C BAMZ v6 + Wave 8D ONTC v2 + Wave 8A FST2 + Wave 7C H2e + Wave 8R; Blood v0.0.28). Fixes H2e finding **D26**: crafted ONTC metadata with out-of-bounds length fields and recomputed header/metadata CRCs trapped `bounds_check` in `open_archive` (exit 101).

`src/corpus/archive.blood` now bounds-checks every ONTC v1/v2 metadata length and count field before allocation/indexing (`meta_need`, `take_u16/u32/u64/take_str/take_hash32`, hardened 5-byte/35-bit `take_varint`, header `meta_off`/`meta_comp_len`/`meta_raw_len` caps and overflow guards, version-specific chunk-id count/varint/range checks, ref member index/contig ranges, v1/v2 chunk-table and block-table lengths, block entry validation, member chunk-sum/content-size checks); `src/corpus/extract.blood`, `src/corpus/util.blood`, and `src/corpus/fastq_bam.blood` add bounds checks for recipe/range paths (gzip/BGZF/FASTA/BFQ/ONTZ+BGZF/BAM-FASTQ), incremental `read_exact_at`, and capped preallocations. Crafted OOB metadata with recomputed CRCs returns clean `CorpusError.Invalid` (CLI exit 1, e.g. `corpus: invalid: metadata truncated: recipe`) with no trap; valid archives' bytes and extraction output are unchanged (v1 fixture verify OK 2/2; 4-member v2 tiny archive 3,013 B `1bbb0bf7…` deterministic).

**Tests and gates.** `tests/corpus_tests.blood` adds 4 tests (v2 tiny archive + metadata OOB; kind 6 BFQ1 recipe OOB; kind 7 CRR1/gzip/BGZF/ONTZ+BGZF range recipe OOB; legacy v1 fixture OOB) and `ontc_cram_recipe` platform probe now crafts ONTC v1/v2 metadata OOB cases (`oob=74` all clean fail). `blood check` ok; `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice in `src/cram/cram.blood:113`); `blood test --timeout 120` **292/292** (4 new ONTC regression tests); `blood build -o build/ontzip` -> **11,400,195 B** sha256 `efd16408cebbcbd145ea090cd476869b64ad370133da761f0333be3b41137d12`; `./build/ontzip selftest` **34/34**; `python3 tools/legacy_conformance.py --bin build/ontzip` **50/50** (16 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}` refreshed for `efd16408…`); `make linux` -> **11,768,160 B** static x86-64 ELF sha256 `0cea52fc3a243cf0807c20b7242ab75ddd465603c8395d94b9a95906835e3ccd`. Red-team suites refreshed on `efd16408…` (counts in `docs/REDTEAM_WAVE4.md` §13.9): `serious_total=0`. H2e repro script `ontc_metadata_oob_repro.py` is v1-only (pre-Wave-8D layout/zstd); it reproduced exit 101 on `c1a2d3e` and exit 1 on the fix, but cannot parse v2 LZMA metadata on `8090544` — v2-aware probe and v1 fixture tests cover both layouts. The 16-member Wave 7C archive is not present on disk (not re-verified; ONTC writer bytes unchanged).

## Wave 8B — SF ordered streaming RSS + SME batch-16 SMOPA decode experiment (2026-12-31)

Base `origin/main` `c9374e2` (Wave 8E/8F on `8090544`; rebased from `428fc7e`; the only
upstream SF change in `428fc7e..c9374e2` is the x86-64 scalar softmax path in
`src/ffi/sf_codec.c`; arm64 NEON is unchanged), Blood 0.0.28. Two independent pieces:

**1. Ordered streaming SF POD5 decode/encode (integrated, own commit).**
`src/ffi/sf_api_impl.c` replaces the old whole-container/whole-corpus POD5 paths with a
pread scan of OBLK headers and footer CRC, a bounded window (`window = threads*2` signal
blocks) persistent worker pool that decodes blocks ahead while the main thread writes them
strictly in order, and streaming encode (chunked cfg selection: 3 collect + 2 select passes
over <=64 MB read chunks; chunked EB table training; ordered emission through a header/
index/footer writer; per-block raw signal reconstructed on demand). ONTR (SF01) paths remain
whole-file (signal_subset 365 MB enc / 215 MB dec). No format/model/bitstream changes;
container and decoded bytes are identical.

Full plasmid v3 8T (`model_plasmid_v3.sfm`, `--sf-ad-lr-w 1e-6 --sf-ad-group-mode 1`,
container 498,773,529 B SHA-256
`8146a4c7409c208513c10704179094e258b42d2ecda5cfd25096a9a924b22c09`, decoded SHA-256
`342d303bcd05ecb794398d12e3645e1386cddf1a7d2a2610a72da28c542af533`):
- encode: old binary 1124.08 s real / 4210.33 s user / 30.78 s sys / maxrss 2,874,621,952 B /
  peak footprint 3,396,341,672 B (load 4.08->90) vs streaming 771.49 s real / 3911.84 s
  user / 27.86 s sys / maxrss 1,215,217,664 B / peak footprint 587,859,480 B / 47.8287e12
  instructions / 13.6943e12 cycles (start load 16.73; 15-24 around the run). Container
  byte-identical (`cmp` clean, SHA `8146a4c7...`). Max RSS -58%, footprint -83%. Wave 5D
  rebased baseline was 530.94 s wall / 3511.56 s user / 47.630e12 instructions /
  12.828e12 cycles / RSS 4.00 GB under load ~2.
- decode: streaming 1133.16 s real / 4359.54 s user / 17.09 s sys / 47.3477e12 instructions /
  14.1483e12 cycles / maxrss 580,927,488 B / peak footprint 650,282,040 B (load 154.44 at
  start) vs old binary 1289.70 s real / 4471.86 s user under load 28.7-44; Wave 5D rebased
  526.74 s wall / 3540.50 s user / 47.310e12 instructions / 12.821e12 cycles / RSS 2.22 GB
  under load ~2. Max RSS -74% vs 2.22 GB; decoded SHA `342d303b...` identical.
- `signal_subset` ONTR ss_128 4T (`--sf-lr 0.003`, container 55,669,815 B SHA
  `3b5c1310fee67dc3663a7a48e507513290f1568563ee7beb2c3a225a7d4f6af2`, decoded SHA
  `b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d`): streaming encode
  14.24 s real / 49.37 s user / 365,395,968 B maxrss vs old 24.08 s / 54.87 s /
  364,167,168 B; container byte-identical; streaming decode 13.45 s real / 47.02 s user /
  215,285,760 B maxrss vs old 17.66 s / 51.90 s / 223,363,072 B (ONTR whole-file; load 16.7).
- Tiny POD5 fixtures (vbz/fallback/legacy/uncompressed/readids): streaming encode
  containers byte-identical to old encoder, decode round-trip byte-exact.
- Rebased build (`8090544` + streaming) re-verification: 5 tiny fixtures container-identical,
  ss_128 container/decode SHAs identical; full plasmid v3 decode 1030.81 s real /
  4213.59 s user / 42.48 s sys / 47.4205e12 instructions / 14.1744e12 cycles / maxrss
  592,789,504 B / peak footprint 577,651,720 B (load 49.75->9.32), decoded SHA
  `342d303b...`; full plasmid v3 encode 666.91 s real / 3955.18 s user / 23.49 s sys /
  47.8020e12 instructions / 13.7022e12 cycles / maxrss 1,186,725,888 B / peak footprint
  559,646,184 B (load 9.32->4.85), container SHA `8146a4c7...` identical. Final landing
  rebase `c9374e2` leaves the SF C sources unchanged from `8090544`; its build re-checked
  all 5 tiny fixtures (container-identical) and ss_128 decode SHA `b647f6ca...`.

**2. SME batch-16 SMOPA SF v3 decode experiment — negative, not integrated.**
Full prototype, bit-exactness, microbenchmarks and per-phase numbers are in
`experiments/sme-sf/` (`RESULTS.md`, `sf_sme.h`, `sf_codec.c`, `sf_api_impl.c`, `main.c`,
`build.sh`). Runtime SME detection via `sysctlbyname("hw.optional.arm.FEAT_SME")`
(`SF_NO_SME=1` disables packing/batching), repacked W1/W2/W3/Wout, SMOPA kernels with
`svrintn_f32_x` + `svcvt_s32_f32_x` epilogues verified bit-exact vs NEON including ties,
16-lane `DecLane` workers, `SF_SME_THRESH` (default 4,000,000 samples). Microbench:
plasmid v3 `mlp_logits` 4822.5 ns/sample single vs 846.7 ns/sample SME B=16 (5.70x, best
5.81x); ss_128 342.5 vs 150.0 ns (2.28x); `test-sme` bad_logits=0 bad_hlast=0 over 50x16
for both models; tiny 8-read ONTR, 10-read 18.6M-sample ONTR and tiny POD5 SHA
`51fed1a0...` byte-exact. Baseline SF_PROFILE 10-read plasmid v3 slice (load 1.4-2.5):
~4.5-4.6 us/sample; logits 3.8-3.9 us (85%), adfwd 0.25-0.3, rank 0.02, softmax/prefix
0.085, feat 0.03, tree 0.03, bias/adapt_update 0.15-0.25, eb/state 0.045; avg nnz ~20;
adapter fullW 1.33 MB/read (16 lanes/thread = 21 MB > 16 MB P-core L2).

- Full plasmid v3 decode 8T (`sfx dec-pod5`, decoded SHA `342d303b...` both; host load
  NEON 14.99->24.04, SME 11.83->59.05 so wall is contended): NEON `SF_NO_SME=1` 854.20 s
  real / 4577.52 s user / 46.94 s sys / 47.819e12 instructions / 14.635e12 cycles / maxrss
  2,043,101,184 B / footprint 2,226,849,952 B (pass3 849.84 s, pass4 4.17 s); SME hybrid
  threshold 4,000,000 (161/208 reads short = 249.8M/654.13M samples = 38.3%, 47 long NEON)
  1238.59 s real / 3883.53 s user / 64.89 s sys / 35.922e12 instructions / 12.833e12
  cycles / maxrss 1,703,985,152 B / footprint 2,352,056,672 B (pass3 1235.28 s, pass4
  3.09 s): 1.18x user, 1.14x cycles, 1.33x fewer instructions, 0.69x wall. Read lengths
  (208 reads): min 607,282 / median 1,709,293 / p90 7,510,791 / max 25,891,039 samples;
  LPT gives max lane 3.78M vs average 1.95M samples (52% lane utilization). Using measured
  4M short-phase cycles (~15.2k/sample vs NEON 22.37k), a threshold model peaks at ~5M with
  ~1.16x total cycles (4M 1.14x, 8M 1.10x); all-SME (threshold >=25.9M) puts the 25.89M read
  in one lane (~24 us per 16-lane iteration -> ~620 s single-lane wall alone).
- `signal_subset` ONTR ss_128 4T (decoded SHA `b647f6ca...` both): NEON 15.89 s real /
  54.06 s user / 840.746e9 instructions / 172.016e9 cycles / 218,546,176 B maxrss vs SME
  16.50 s / 55.68 s user / 422.482e9 instructions / 178.613e9 cycles / 227,606,528 B
  (0.96-0.97x; instructions 1.99x fewer). Per-block batching (3 blocks, ~80 reads on 64
  lanes) is dominated by the 1.73M-sample read; even ideal cross-block batching has an
  MLP-only Amdahl ceiling ~1.33x (<1.5x).
- Rejected: 16-lane SMOPA needs 16 independent reads per thread; plasmid has only 208 reads
  with a long tail (max 25.89M), so lane utilization is ~52% at the best threshold and long
  reads cannot be split (sequential decode state). Per-lane 1.33 MB adapter state (128 lanes
  = 170 MB) with sparse row traffic makes the batch phase memory/lockstep bound; non-MLP
  post work is sequential per lane. Root `src/ffi/sf_codec.c` was left unchanged (NEON
  path), so there is no non-SME regression; SME code remains only in `experiments/sme-sf/`.

**Tests and gates (final rebase `c9374e2`).** `blood check` ok; `blood lint` 0 findings (1
advice `swappable_str_params` on `cram.recipe_rebuild_file`, exit 0); `blood test --timeout
120` **298/298** (with hardlink corpora workaround); `blood build -o build/ontzip` ->
11,416,723 B sha256
`e81050764ddfb951168006234e53aec4f6cb437753a25259a51ff1389492effa`; `./build/ontzip
selftest` **34/34**; `python3 tools/legacy_conformance.py --bin build/ontzip` **50/50**
(16 legacy, 34 current; refreshed `docs/conformance/legacy_fixtures.{json,md}`); `make
linux` -> `build/ontzip-linux` 11,783,264 B static x86-64 ELF sha256
`500eb841fcebcfa1ac6c04a1464f88c56af9a835d5a10583461e1b1b806a5023` (runtime on x86-64
Linux unverified locally); `du -sh` workspace 6.0 GB (<=23 GB budget).

## Wave 8A2 — FST2 C decode kernel (2026-12-31)

Base main `75b04c9` (Wave 8B + Wave 8E + Wave 8F + Wave 8C BAMZ v6 + Wave 8D ONTC v3 + Wave 8A
FST2, Blood v0.0.28). Hypothesis: the Wave 8A FST2 decode path was limited by Blood scalar
interpreter overhead (branch-heavy rANS renorm, per-sample context/table lookups, no 4-lane
batching in the inner loop). Moving the chunk decoder to C with 4-lane interleaving, packed
tables and branchless renorm should close the gap to the S13 prototype's ~1 GB/s-class decode
while keeping the format, encoder and containers byte-identical.

**Implementation.** New `src/ffi/fst2_kernel.c` (245 lines): `fst2_decode_chunk_c` and
`fst2_decode_group4_c`; packed `FST2_SYMINFO` (base/eb/neg) and `fc` (`freq | (cum << 16)`)
tables built in Blood once per block; branchless rANS renorm (at-most-2-byte property); 32-bit
extra-bit refill with a fast path when `rp + 2 <= rend && ep + 4 <= eend` and a `noinline`
bounds-checked slow path (`#pragma clang loop vectorize(disable)`); exact finish checks
(`state == RANS_L`, stream/extra pointers at end, zero bit buffer); return codes 0 ok, 1
truncated, 2 bad finish, 3 output overflow, 4 stream bounds, 5 bad args. `src/signal/scm3.blood`
adds `@repr(C) Fst2Chunk` and two methods on the existing `ScmC` extern service;
`package.blood` adds the symbols and C source; `src/signal/fst2.blood` drops local `ChunkDesc`,
builds `fc`, dispatches `decode_into` to C (group4 when four consecutive descriptors share
`n > 1`, else single) and keeps the Blood reference path as `decode_into_ref`. No
`std.Unsafe` outside `src/ffi/`; no heap allocation in the kernel; no format or encoder change.

**Correctness (byte-identical containers and decode).** All FST2 containers match Wave 8A/8C
byte-for-byte: plasmid_subset.ontr 8M 116,636,621 B sha256
`d2f3fee0e56ff8f545825d0d6e68bab089e6d4b8b59f23c9b0429f629ef389a3`, signal_subset.ontr 8M
56,578,012 B sha256 `d4712f0b6efdd6c28886a6f663026c988736ab56169f67a4a9073db95b84009c`,
plasmid_556.pod5 8M 516,167,464 B, chrom_acc_576.pod5 8M 231,325,124 B; 1M/2M/4M/16M/64M
plasmid and 1M signal also identical. New binary decodes Wave 8A containers byte-exact (raw
sha256 `1fb964ab…` plasmid, `b647f6ca…` signal, `342d303b…` plasmid_556, `98e2130d…` chrom;
`verify` 20/20, 16/16, 91/91, 73/73; tiny POD5 FST2 1M byte-exact). The C kernel compiles
clean with `clang -O3 -Wall -Wextra -Werror` for arm64 and x86-64; the x86-64 Rosetta harness
matched the reference on the 8M and 1M containers. Old pre-Wave-8A reader (`build/ontzip`
11,333,923 B `8494d77e…`) still rejects FST2 cleanly (`CodecError.BadMagic`, `verify
bad_magic`, `info` `magic=FST2 ver=1 access=unknown`).

**Speed (shared host, load 3.1–4.3; `bench --codec signal-fst2 --block-size 8M`).**
`plasmid_subset.ontr`: 1T 392.1, 4T 1006.2, 8T **1291.9**, 12T **1320.7** MB/s (Wave 8A
170.8 / 360.5 / 499.9 / 522.1; S13 prototype 194.8 / 661.9 / 1066.1 / 1174.1). `signal_subset`:
1T 243.5, 4T 846.8, 8T **1467.7**, 12T **1459.5** MB/s (Wave 8A 88.7 / 269.6 / 462.5 /
452.3). POD5 (`--codec pod5 --signal-mode fst2`, file-size MB/s): plasmid_556 1T 143.9, 4T
247.5, 8T 249.9; chrom 1T 100.7, 4T 212.9, 8T 215.8 (Wave 8A 27.8 / 83.6 / 82.0 and 42.9 /
128.8 / 102.1). Single-thread dec: plasmid 389.1–394.3 MB/s, signal 245.7–247.4 MB/s. Peak RSS:
plasmid 339.0 MB 8T, signal 194.7 MB, plasmid_556 973.6 MB, chrom 317.4 MB. Earlier runs under
load 9.8–17.3 gave 832.4–1256.6 MB/s plasmid 8T and 820.0–1248.6 MB/s signal 8T (host
contention; quiet-window runs are tabulated). Same-window 8T comparisons (load 2.1–3.7):
plasmid SCM3 910.6 / SFSH 1998.4; signal SCM3 1808.0 / SFSH 2673.1; plasmid_556 SCM3 208.6 /
SFSH 335.7; chrom SCM3 247.6 / SFSH 364.9. Streaming `dec` (load 7.09): plasmid 1T 0.74 s
(394.9 MB/s), 8T 0.73 s (400.3 MB/s); signal 1T 0.53 s (260.8 MB/s), 8T 0.20 s (691.0 MB/s);
plasmid streaming 8T is capped at one inflight block by header `block_size` 35,159,266 B
(pre-existing spine behavior affecting all codecs; `bench` parallel decode exercises the
kernel).

**Rejected / not integrated levers.** Kernel microbench (harness, load ~50–90) measured 4-lane
interleaved 255–294 MB/s, 2-lane pair 230–240 MB/s (slower), 1-lane 142–149 MB/s (slower);
4-lane kept. A 64K-entry per-lane `lv` lookup table was ~10–13% faster in the harness
(1.56–1.59 s vs 1.69–1.83 s at load 75) but was not integrated: it adds per-lane workspace and
FFI complexity and needs an out-of-int16 fallback path; the simpler packed-table kernel
already reaches the 1 GB/s-class target. Explicit NEON intrinsics were not used (the scalar
kernel compiles cleanly on arm64 and x86-64 and the Linux build uses x86-64-v3); no
`src/io.blood` inflight-cap change was made (spine-owned; streaming cap documented above).
`--codec auto` stays unchanged: FST2 is now fast enough on ONTR at 8T but remains slower than
SFSH 8T on every corpus (1291.9 vs 1998.4 plasmid; 1467.7 vs 2673.1 signal; 249.9 vs 335.7
plasmid_556; 215.8 vs 364.9 chrom), SCM3 8T also beats FST2 on signal (1808.0 vs 1467.7) and
chrom (247.6 vs 215.8), and FST2 is 0.48–0.94% larger than SCM3 8M (FST2 beats SCM3 8T only
on plasmid 1291.9 vs 910.6 and plasmid_556 249.9 vs 208.6, where it is still the larger
container).

**Gates.** `blood check` ok; `blood lint` 0 findings (1 pre-existing advice); `blood test
--timeout 120` **299/299**; `build/ontzip` **11,416,851 B** sha256
`49109b2a4155f52f1822a61768068fed51ca3e305f5639ecfbedd683d95b4900`; `selftest` 34/34;
`make linux` **11,781,856 B** static x86-64 ELF sha256
`97b5583b64df34c6279f433919cc5941994415cd4a63c9f883ca2882ce19ae39`; legacy conformance
**50/50** (16 legacy, 34 current; refreshed for `49109b2a…`). Full conformance matrix and
red-team suites were not re-run for Wave 8A2 at the time (latest were Wave 7C H2e on `8494d77e…`). Superseded by the H2f verification on `fd59bc10…` and the Wave 9 H2g final verification on `79bc926c…` (68 experiments / 129 entries, 0 failures; red-team 0 serious; see `docs/REDTEAM_WAVE4.md` §13.11). Docs
updated: `README.md`, `docs/README.md`, `docs/BENCHMARKS.md`, `docs/SPEC.md`,
`docs/EXPERIMENTS.md`, `docs/RESULTS.md`, `docs/PLATFORM.md`, `docs/benchmarks/leaderboard.md`,
`docs/conformance/leaderboard.md`, `docs/conformance/README.md`, plus refreshed
`docs/conformance/legacy_fixtures.{json,md}`.

## Wave 8 H2f — final verification on main `caa61a3` + `f201204` (2026-12-31)

Final Wave 8 verification pass on `origin/main` `caa61a3` (Wave 8A2 FST2 C decode kernel on Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R; Blood v0.0.28), with two H2f commits landed on main: `7a1a101` (Linux workflow asset sha update) and `f201204` (BAMZ v4 legacy container decode model selection on non-SME hosts + workflow sha). Final binaries: `build/ontzip` **11,416,851 B** sha256 `fd59bc10c94a525dec5eeaaa291aaa54a49bce8cc8bf351cdabd0930ead345fc` (mtime 2026-12-31T02:26:38Z); `build/ontzip-linux` **11,782,048 B** static x86-64 ELF sha256 `095e280108643e3a70650e719a918e4dc78c049b384b5bcc96b9d1894457dc1e`.

- **Gates on the final build:** `blood check` ok; `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice on `ontzip.cram.recipe_rebuild_file`); `blood test --timeout 120` **299/299**; `./build/ontzip selftest` **34/34**; `python3 tools/legacy_conformance.py --bin build/ontzip` **50/50** (16 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}` refreshed for `fd59bc10…` at 2026-12-31T02:27:33Z); `make linux` ok.
- **H2f fix (`f201204`, `src/ffi/bamz2.c`):** `bamz2_container_decode` used the v5 quality model supplied by Blood for BAMZ v4 payloads; only the SME batch worker reloaded the v4 model, so non-SME hosts (x86-64 Linux, arm64 without SME) failed legacy `bamz4` fixtures with `CodecError.ChecksumMismatch` in `dec_1t`/`dec_4t`/`verify` (49/50). This failed the Linux runtime verification run 52885828860 on the pre-fix binary `97b5583b…`. The fix reloads the v4 model (`bamz2_model_v4_data`) after the block-table parse when the first payload is `BAMZ` v4; reproduced locally by forcing `bamz2_has_sme()` to 0 (49/50 before, 50/50 after). Encoder outputs and container bytes are unchanged.
- **Full conformance matrix** (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`, 2026-12-31T03:00:07Z–2026-12-31T04:53:35Z, merged 2026-12-31T04:54:11Z): **67 experiments / 128 entries / 25 corpora, 0 failures, 0 probe failures, 14 skipped**, every entry `build_sha256=fd59bc10…`; 3 new FST2 integrated CLI entries added (`integrated-cli-signal-fst2-4t` 56,578,012 B `FST2`; `integrated-cli-pod5-fst2-plasmid-4t` 516,167,464 B `P5MD`; `integrated-cli-pod5-fst2-chrom-4t` 231,325,124 B `P5MD`; exact-size + magic checks and 9/9, 15/15, 15/15 edge cases pass). `docs/conformance/{results.json,leaderboard.md,README.md}` refreshed.
- **Red-team suites fresh on `fd59bc10…`** (`run_wave4.py` + `audit_probe.py`, 2026-12-31T02:42:28Z–2026-12-31T03:06:08Z, 1,420.6 s): `serious_total=0` — corrupt 16/16 codecs, 28,616 cases (28,566 clean_fail, 50 accepted_invalid bam2; new `signal-fst2` 1,179 clean_fail); fuzz 21/21 targets, 1,856 cases (1,280 file + 576 payload; new `signal-fst2`); stream 22/22 (new `signal-fst2`); cross_version 47/47 (21 legacy); platform **33/33** with the new `bamz6_mm6` probe (BAM with MM/ML tags, BAMZ v6 payload, `info ver=6`, 1T/4T byte-exact, 42 valid-CRC crafted mutations: 41 clean_fail, 1 accepted_valid, 0 serious) and `ontc_cram_recipe` (`oob=74` all clean fail); audit 39 probes, 38 ok / 1 info / 0 defects. See `docs/REDTEAM_WAVE4.md` §13.10.
- **x86-64 Linux runtime verification:** GitHub Actions `ubuntu-latest` run [52886454198](https://github.com/Timmy6942025/ontzip/actions/runs/52886454198) (2026-12-31, on `f201204`): asset sha256 `095e2801…` OK, `ELF 64-bit LSB executable, x86-64, statically linked, stripped`, selftest 34/34, corpus selftest OK, legacy conformance 50/50 (16 legacy, 34 current), round-trip OK: signal-scm3, fastq, fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2. Pre-fix run 52885828860 failed `bamz4`; release `linux-verify-20261230` updated to the fixed asset (Revision 4 notes).
- **Key sizes re-reproduced on `fd59bc10…`:** 16-member ONTC v2 archive **1,588,552,216 B** sha256 `41e44ef4c367e4e01fd233cacf56c720fee0c07359d7a07369632b6af9d70357` (16 members, 3 refs, 174,357 chunks, 212 blocks; unique 1,773,881,375 B, dedup 64,764,439 B, blocks_comp 1,588,018,794 B, meta_raw 1,958,086 B, meta_comp 533,326 B; create `--threads 12` 2828.46 s real / 4330.75 s user / 24.57 s sys, max RSS 2,013,151,232 B, peak footprint 3,008,253,672 B, 03:00:07Z–03:47:16Z). This is 1,495,879 B smaller than the Wave 8D archive **1,590,048,095 B** sha256 `6a539e66387a4a997f2a1896f42ceba4e0b8f3083c9b267e4e72920b682fdc19` because Wave 8C BAMZ v6 landed after Wave 8D: the same manifest's three bam2 members shrink from 92,390,658 / 41,968,443 / 30,354,470 B (v5) to 91,470,017 / 41,563,780 / 30,126,526 B (v6) = -1,553,248 B unique content (exactly the documented Wave 8D unique 1,775,434,623 B minus the final-build 1,773,881,375 B), -1,495,786 B compressed blocks and -93 B compressed metadata (174,536 → 174,357 chunks); the Wave 8D archive is not byte-reproducible on the final build because BAMZ v6 is the only bam2 writer (v5 is decode-only). Wave 7A joint archive on the ONTC v2 writer **105,824,256 B** sha256 `cfb3f536ca56727eb0e752f2663415be2d42ea792dc7ecb77aaa7f5f149dd352` (3 members, 1 ref, 83 chunks, 16 blocks; metadata raw 93,244 / comp 32,444; blocks_raw 155,914,184 / blocks_comp 105,791,716; create 363.14 s real / 726.16 s user / 5.49 s sys, max RSS 1,522,237,440 B; `corpus verify --threads 4` OK 3/3, 1651.92 s real / 3909.32 s user / 15.09 s sys, max RSS 1,426,014,208 B; Wave 7A v1 archive 107,161,847 B `aded78c0…` = -1,337,591 B, -1.248%); FST2 plasmid_subset 8M 116,636,621 B `d2f3fee0…`, signal_subset 56,578,012 B `d4712f0b…`, plasmid_556 516,167,464 B, chrom_acc_576 231,325,124 B; BAMZ v6 `bam2 --ref` tumor 91,470,017 B / normal 41,563,780 B / demo 30,126,526 B (decoded raw BAM `a1258890…` / `656f95f8…` / `cdb6ed56…`); FQZ10 76,417,107 B; VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B `8146a4c7…`.
- **Docs:** all verification docs refreshed to `caa61a3` + `f201204` / `fd59bc10…` / `095e2801…` / 299/299 / legacy 50/50; discrepancy tracker updated (D1/D7/D19/D20/D26 verified on the final build).

## Wave 9A — FQZ10 speed on gm24631 (2026-12-31)

Goal: raise FQZ10 (`--codec fastq-nn`, FQZ9 magic/version) gm24631 4T throughput from the
Wave 6A concurrent-load baseline (1.20 MB/s encode / 0.67 MB/s decode, host load 17-45) to
>= 4.0 MB/s (`fqz9-speed` goal 3.52 -> 4.0), with byte-identical containers and decoded
output, preserving FQZ5/FQZ9 legacy decode and x86-64 builds. Branch `wave9a` on
`00d814e`, rebased onto Wave 9D/9E `735bc81`, Blood v0.0.28.

**Outcome: goal reached on the final build `dd566887…`.** Full gm24631 (246,637,171 raw B,
123,012,560 bases, 3,886 reads), 4T, `ONTZIP_SPLIT=1`:
- encode **56.642 s = 4.354 MB/s** (load 2.87 -> 5.88; user 311.01 s, sys 0.52 s; max RSS
  1,670,070,272 B), container **76,417,107 B** sha256
  `30bbdffca3db96a054f73c56bf391b7d99bf7c81fa74c724a9e164e90ee3838a` = byte-identical to
  baseline `ontzip-base` (`fd59bc10…`).
- decode **59.969 s = 4.113 MB/s** (load 5.88 -> 7.38; user 324.72 s, sys 0.59 s; max RSS
  1,599,045,632 B), decoded sha256
  `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74` = raw gm FASTQ.
- `fqz9-speed` recorded 3.52 -> 4.11 MB/s (decode).
- gm200 slice (15,057,575 raw B): final 3.981 s encode (3.782 MB/s, load 3.72 -> 4.30,
  user 22.82 s, RSS 1,016,250,368 B) / 4.260 s decode (3.535 MB/s, load 4.30 -> 4.92, user
  24.93 s, RSS 985,415,680 B); container `f85b07f2…` (5,033,608 B) and decoded `e282f9d8…`
  identical to baseline. Earlier baseline `ontzip-base` gm200: encode 6.67-6.89 s
  (2.19-2.26 MB/s), decode 7.24-8.01 s (1.88-2.08 MB/s). Under host load 6-10 the final
  binary measured 5.43-6.10 s encode / 6.34-6.61 s decode (contention).
- zymo (711,760,223 raw B): encode 181.766 s = 3.916 MB/s, container 155,009,073 B sha256
  `547c9b03…` = byte-identical to baseline `ontzip-base` (baseline encode 233.044 s =
  3.054 MB/s, load ~4-5; user 770.89 s, sys 1.32 s, RSS 2,608,988,160 B); decode
  225.450 s = 3.157 MB/s, decoded sha `4fb5bda6…` = raw (load 1.55 -> 14.66 / 14.66 ->
  8.39; RSS 2.605 GB enc / 2.833 GB dec).
- 16S (1,039,248,644 raw B): encode 200.963 s = 5.171 MB/s, container 270,169,721 B sha256
  `e2e2e5da…` = byte-identical to baseline `ontzip-base` (baseline encode 295.435 s =
  3.518 MB/s, load 5.5 -> 10.9; user 1,272.11 s, sys 11.51 s, RSS 3,340,156,928 B); decode
  211.816 s = 4.906 MB/s, decoded sha `d8ea3349…` = raw (load ~8-9; RSS 3.236 GB enc /
  3.605 GB dec). 20k-read slices with both non-default models were also byte-identical to
  baseline: zymo slice 71,086,411 B raw -> sha256
  `fcaf1250a87f785f472f270f5fbf93201f8c02f280b46f841f6ae241bda5f2fd`; 16S slice
  44,730,060 B raw -> sha256 `b834259852abeb93ce95266a3ee61db47ea2955c5786e421fe1744a90bd393a5`.

### Mechanism and experiments

1. **C SMix2 sequence kernel (`src/ffi/smix2_kernel.c`, `smix2_tables.h`).** The Blood
   SMix2 19-context mixer dominated sequence encode/decode. Implemented an exact scalar C
   port (count limit 28, Laplace-1 prior, mixer shift 12, APM shift 6, 3:1 blend, 32-bit
   range coder), with prefetching and quad 8-byte loads; tables generated from the Blood
   formulas and stored verbatim. Wired through existing `ZstdC` service in
   `src/fastq/nn_codec.blood`, `src/fastq/cons_smix.blood`, `src/fastq/cons_seq.blood`
   (`smix2_encode_raw_c`, `smix2_buf_len/copy/free`, `smix2_decode_raw_c`,
   `encode_seq_smix2_state_raw_c`, `decode_seq_smix2_state_raw_c`,
   `decode_seq_smix2_into`); FQZ5 and legacy FQZ9 decode keep the Blood reference
   (`*_ref`), and the new test `smix2 C kernel matches Blood reference` cross-checks encode
   bytes, decoded syms, and N exceptions. All containers remained byte-identical.
2. **Range decoder (`src/ffi/rc.h`).** Replaced `rc_decode_freq_20` with branchless 64-bit
   binary lifting (optional step 128 if n > 128, then 64..1; clamped indices; 64-bit
   multiply exact since r <= 2^44-1 and cum < 2^20). Verified bit-exact in `bench_rc.c`
   (random symbols, match=1); pure rc 25.4 -> 21.6 ns; container sha unchanged.
3. **`logits_to_freq` (`src/ffi/fqz9_qual.c`).** NEON vector max + vectorized `di`
   (`vcvtq_s32_f32`, clamp 0..EXP_TABLE_N-1), then 4-way unrolled w-sum and 4-way
   prefix-sum freq/cum with branchless kmax selection. Verified bit-exact in `bench_ltf2.c`
   (200k random cases, 0 mismatches); ~79-90 ns vs ~115 ns; container sha unchanged.
4. **Transposed packed weights and split pipeline (`src/ffi/fast_split.h`,
   `src/ffi/fqz9_qual.c`).** Added 4-row-group transposed layouts for W0_qual (dqp),
   W0_seq (dsp) and W1 (192x192) with by-element SDOT kernels `l0_qual_t_256/288/320`,
   `l0_seq_t_*`, `l0_192_t`, `l0_qual_t_main128_*` (rows 0..127, two 64-row passes),
   `l0_qual_t_tail64_*` (rows 128..191) and vectorized `relu_quant8_vecs`. SplitRing helper
   is a state machine: services tail64 requests (`req`/`done` release/acquire, 256-relax
   spin then condvar `main_waiting` wait), produces sequence entries via `seq_compute` +
   `build_x_seq` + transposed `l0_seq_t_dispatch` bounded to `head - req_seen < 2`, skips
   zero-length reads, signals `cond_data`; main runs main128, waits for `done`, copies 64
   tail outputs, then `l0_192_t` + `out_rows8_192` + `logits_to_freq` + range coder. Gate
   `split_should_use(T)` = load + 2T <= online CPUs with `ONTZIP_SPLIT=1/0` override;
   `fast_model_init` requires dsp/dqp in {256,288,320}. Old row-major kernels retained.
   Single-stream `bench_qual` (hardcoded threads=1, `ONTZIP_SPLIT=1`, load 3.65-4.98):
   pre-half enc 1084.2-1084.6 ns/base, dec 1125.7-1126.7; 96/96 half enc 978.1-1014.8,
   dec 999.9-1039.1; asymmetric 128/64 + transposed l0_seq enc 862.2-917.7, dec
   893.9-913.7 (same-window ~12-15% faster than 96/96, ~20% faster than pre-half).
5. **Phase diagnostic (`bench_full`, gm 123M bases, 4T, load 10.5 -> 23).** Seq encode
   21.307 s (173.2 ns/base), qual encode 72.609 s (590.3 ns/base), qual decode 84.270 s
   (685.1 ns/base, match=1). The scratch harness's seq decode call printed rc=4294967295
   from an argument-order bug in the harness (not the codec); full CLI decode verified.

### Rejected / negative experiments

- **SME SMOPA**: host reports FEAT_SME=1, SME2=1, SVL=64 B. Streaming-only SMOPA mapping
  verified with `__arm_streaming` + `__arm_new("za")`; 2.155 ns per 4 SMOPAs (~2.25
  cycles/SMOPA); l0_qual 690 ns vs NEON 379 ns. Non-streaming SVE traps on this M4; NEON is
  illegal in streaming mode; slower, not integrated.
- **Transposed output rows**: `out_rows8_192` transposed ~111 ns vs original; kept original.
- **Load/accumulator variants**: x2 loads and v3 8-group 2-acc gave no gain; by-element
  SDOT same ~2.5/cycle with 8 accs (needs 16 accs); `vld1q_s8_x2` no gain.
- **Helper spin tradeoff**: helper busy-polls `req` to keep per-base latency low; user CPU
  rises (gm200 4T user 14.3 -> 20.1 s; full gm encode user 311.0 s, decode 324.7 s). Under
  heavy sibling load spinning helpers contend with mains (gm200 load 6-10: 5.43-6.10 s
  encode vs 3.98 s at load 3.7-4.3). Adaptive gate disables split under load + 2T > ncpu;
  `ONTZIP_SPLIT=1` is only for forced split-path verification.
- **Zero-length FASTQ reads**: the fastq-nn parser rejects them in both baseline and new
  builds ("CodecError.Invalid { reason: fastq-nn input }"); the helper's zero-read skip is
  defensive only.

### Commands and evidence

```
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$HOME/.homebrew/bin:$PATH"
blood check; blood lint; blood test --timeout 120; blood build -o build/ontzip
./build/ontzip selftest
python3 tools/legacy_conformance.py --bin build/ontzip
make linux
ONTZIP_SPLIT=1 ./build/ontzip enc --codec fastq-nn --threads 4 gm.fastq gm_final.ontz
shasum -a 256 gm_final.ontz   # 30bbdffc… (76,417,107 B)
ONTZIP_SPLIT=1 ./build/ontzip dec --threads 4 gm_final.ontz gm_final.out
shasum -a 256 gm_final.out    # 417e1b94… = raw gm
gzip -dc corpora/wave2/zymo_gut_200k.fastq.gz | ONTZIP_SPLIT=1 ./build/ontzip enc \
  --codec fastq-nn --model models/zymo_fast2_dim2n_h192_all.bin --threads 4 - zymo.ontz
ONTZIP_SPLIT=1 ./build/ontzip enc --codec fastq-nn \
  --model models/16s_fast2x2_h192_all.bin --threads 4 \
  corpora/wave2/bact_16s_barcode05.fastq s16.ontz
```

Gates: `blood check` ok; `blood lint` 0 findings (1 pre-existing advice); `blood test
--timeout 120` **300/300** (299 + new SMix2 C-vs-reference test); `selftest` **34/34**;
legacy conformance **50/50** (16 legacy, 34 current; fixtures refreshed for `dd566887…`);
`make linux` ok. Final binaries: `build/ontzip` 11,466,707 B sha256 `dd566887…`;
`build/ontzip-linux` 11,817,248 B sha256 `266258c0e6ec46635fd84741af50b0ac529406d7620585af3d1e4619a85d960e`. Full gm run host load 2.87 -> 5.88
(encode) / 5.88 -> 7.38 (decode); zymo/16S ran under load 8-14.7. No quiet-window repeat
was possible because sibling crew threads kept the host loaded; numbers are reported with
their load and the final gm run is the authoritative goal measurement.
## Wave 9B — BAMZ v6 decode speed: SME shared-batch teams (negative) + two-worker batch policy (2026-12-31)

**Hypothesis (falsifiable).** BAMZ v6 decode at 4T on Apple M4 Pro is bound by the SME GEMM
inner loop (72.8% of sampled time). Each batch worker runs one full SME GEMM pass per step for
its own columns, and with 12 blocks over 4 workers each batch carries only C=3 of the 16 SMOPA
columns, so per step the workers issue 4 x 12,160 = 48,640 SMOPAs (81% of the SIMD width
wasted). Two predictions: (a) sharing one 12-column batch across threads (row-block split with
barriers) cuts total SMOPA work 2-4x and should reduce wall time; (b) two workers with 6-column
batches halve total SMOPA work with no barriers.

**Profile (baseline `fd59bc10...`, 4T `demo_tumor.bam`, `/usr/bin/sample`).** GEMM W0/W1 inner
loop 72.8%, W0/W1 readout 7.5%, Wout inner loop 4.5%, `logits_to_freq` 4.1%, feature gather
3.3%, `qstate_compute` 2.7%, `sme_pack_b` 2.5%. Model: nfeat=111, D=476 (Dpad=480),
H1=H2=640, nout=91; 12,160 SMOPAs per full GEMM pass (W0 4,800 + W1 6,400 + Wout 960);
`logits_to_freq` 133.6 ns/call (~534 cycles, ~2,915 instructions, `/tmp/test_ltf.c`).
Corpus: `demo_tumor.bam` 382,070,490 B raw / 224,492,945 bases / 12 blocks (utilization
91.7%); `demo_normal.bam` 163,501,549 B raw / 97,084,611 bases / 5 blocks (96.4%);
`demo.bam` 128,498,002 B raw / 71,426,197 bases / 4 blocks (89.7%).

**Hardware microbenchmarks (Apple M4 Pro, 8 P + 4 E cores, macOS arm64, FEAT_SME).**
- Pure SMOPA loop with no memory traffic (`test_sme_pure`): 1 thread 0.54-0.64 ns/SMOPA;
  2 threads 1.10-1.72 ns each when packed on one cluster, 0.53-0.68 ns each over 30M-iteration
  runs once the scheduler spreads them; 4 threads typically 3+1 across clusters (1.59-1.61 ns
  x3 + 0.57-0.65 ns x1), sometimes 2+2 (1.05-1.15 each) or 4+0 (2.08 each); 8 threads
  ~4.3 G SMOPA/s aggregate. Interpretation: one shared SME unit per 4-core P-cluster
  (~1.9-2.1 G SMOPA/s per cluster, ~2x a solo thread), and macOS packs threads onto one
  cluster unless long runs force spread. QoS (`USER_INTERACTIVE`) and `THREAD_AFFINITY_POLICY`
  tags did not control placement.
- Synthetic loop matching the kernel (`test_kern_cmp`, GEMM+pack+readout, 20k iters):
  baseline kernels 1T C=12 15.0-16.0 us/iter; baseline 2T C=6 11.9-12.5 us; baseline 4T C=3
  16.5-17.2 us; team-of-2 C=12 (half rows each + 3 barriers) 9.35-9.64 us; team-of-3 C=12
  21.09 us; 2x2 teams C=6 14.70-16.15 us; team-of-4 C=12 19.64 us.
- Container per-step fit: baseline 4T tumor 350.61 s / 20.4M steps = 17.2 us/step; baseline
  2T 314.40 s = 15.4 us/step; baseline 1T 455.45 s = 22.3 us/step.

**Prototype: shared-batch SME team decode.** Added row-block-range kernels
(`sme_gemm_relu_blocks`, `sme_gemm_out_blocks`, specialized 1-4 row-block inner loops),
`sme_pack_b_range`, `sme_gather_x`, and a single-word sense-reversing spin barrier
(release-store generation advance; visibility test nt=2,3,4,8 x 50k iters, 0 failures) in
`src/ffi/bamz2_common.h` / `src/ffi/bamz2.c`. One team of `nt` threads shares one batch of up
to 16 block columns; each thread prepares/finishes its own columns, runs a disjoint row-block
range of W0/W1/Wout, and packs its own K-block range into the next layer's shared packed-B
buffer. Kernel equivalence test (`test_team_kernels`, C=1,2,3,7 x nt=1..4) 0 mismatches;
decoded SHA-256 matched on slices (s30/s300 T=1..4, s1500_b1m T=4) and on full tumor
`a1258890...` for every team configuration. Rejected variants: scatter readout (`st1b` ->
scalar reload store-forwarding stalls), readout unrolling, condvar/hybrid barriers (28.8 s vs
3.5 s on s300_b512k at load ~20).

**Full tumor results (4T unless noted, `/usr/bin/time -l`, back-to-back; load before -> after).**

| Configuration | real s | user s | instructions | cycles | max RSS B | decoded SHA-256 | load |
|---|---:|---:|---:|---:|---:|---|---|
| baseline `fd59bc10...` 4T | 350.61 | 1343.19 | 6.344 T | 4.302 T | 797,540,352 | `a1258890...` | 7.17 -> 4.56 |
| baseline 2T | 314.40 | 614.37 | 4.961 T | 1.999 T | 790,200,320 | `a1258890...` | 3.63 -> 5.36 |
| team 2x2 (4T) | 374.83 | 1411.44 | 10.261 T | 4.191 T | 808,353,792 | `a1258890...` | 4.56 -> 9.12 |
| single team-of-2 (2T) | 365.28 | 700.99 | 4.670 T | 2.322 T | 790,593,536 | `a1258890...` | 2.97 -> 4.58 |
| team-of-4 (4T) | 421.13 | 1637.69 | 14.614 T | 4.955 T | 803,520,512 | `a1258890...` | 3.41 -> 7.10 |

All team configurations are byte-identical but slower than baseline. Mechanism: (1) barrier
lockstep makes all threads run GEMM in the same phase, losing the phase staggering that lets
independent workers overlap scalar and GEMM; (2) with per-cluster shared SME, 4 concurrent
threads add only ~2x aggregate SMOPA throughput, so the halved/quartered SMOPA count is
largely offset; (3) scheduler cluster placement varies between runs and a barrier team is
gated by its slowest member; (4) shared B0/logits layouts interleave columns across threads on
the same 128-byte lines (false sharing), and the team phase profile on a 14-block slice showed
prep 3.48 us/thread/step (0.5 us/column) and barrier 1.84 us/step. Team code was not landed.

**Landed change: two-worker SME batch cap.** `bamz2_container_decode` (SME path) now uses
`nw = min(nt, 2)` when `nblocks <= 16`; workers then take up to 16 columns in one pass each
(e.g. tumor 12 blocks -> 6 columns per worker) instead of four sparse batches. Larger
containers keep `nt` workers. This halves total SMOPA work (2 batches vs 4) with no barriers,
no shared-buffer writes and byte-identical output; the encoder is untouched. On slices the
policy matches the crossover: s300_b512k (7 blocks) 4.37 -> 3.70 s (1.18x), s300_b256k (14
blocks) 2.68 -> 2.32 s (1.16x), while s1500_b256k (141 blocks, unchanged path) 15.15 vs
14.20 s and s1500_b1m (18 blocks, unchanged path) 16.94 vs 18.01 s are noise.

**Final measurements (build `ea46902c...` on the Wave 8 base, `src/ffi/bamz2.c` identical to the
rebased final build `79bc926c...`; 32 MiB blocks; 4T; `--ref`).**

| Corpus | baseline 4T real / user / RSS | new 4T real / user / RSS | speedup | new MB/s (raw) | decoded SHA-256 |
|---|---:|---:|---:|---:|---|
| `demo_tumor.bam` | 350.61 s (349.65 quiet) / 1343.19 s / 797,540,352 B | **311.87 s** / 608.09 s / 790,249,472 B | **1.124x** | 1.2251 | `a1258890...` |
| `demo_normal.bam` | 293.62 s (296.75 quiet) / 1147.03 s / 426,442,752 B | **212.10 s** / 400.67 s / 464,027,648 B | **1.384x** | 0.7709 | `656f95f8...` |
| `demo.bam` | 241.16 s (254.69 quiet) / 876.85 s / 826,474,496 B | **181.34 s** / 353.65 s / 815,726,592 B | **1.330x** | 0.7086 | `cdb6ed56...` |

New 4T `demo_tumor.bam` retired 4.961 T instructions / 1.989 T cycles (baseline 4T 6.344 T /
4.302 T; baseline 2T 4.961 T / 1.999 T), load 3.71 -> 5.67; `demo_normal.bam` 2.949 T / 1.406 T
(baseline 4.634 T / 3.719 T), load 5.67 -> 6.10; `demo.bam` 2.320 T / 1.144 T (baseline
3.496 T / 2.771 T), load 3.74 -> 3.20. Baseline back-to-back loads: tumor 7.17 -> 4.56,
normal 4.02 -> 4.64, demo 3.20 -> 4.02. An earlier new-4T `demo.bam` run was interrupted by
host sleep/load (wall 1193.06 s invalid, SHA matched `cdb6ed56...`); the 181.34 s run above is
the clean rerun.

**Goal `bam-decode-speed`.** Value = 382,070,490 / decode_seconds / 1e6 = raw BAM MB/s on
`demo_tumor.bam` at 4T. Baseline v6 1.0927 MB/s (v4 0.3734 -> 1.078); final build `79bc926c...`
**1.2160 MB/s** (314.19 s; pre-rebase Wave 9B build `ea46902c...` 1.2251 MB/s at 311.87 s).

**Gates (final rebased build on `2266bb9`).** `blood check` ok; `blood lint` 0 findings (1
pre-existing advice); `blood test --timeout 120` **300/300**; `blood build -o build/ontzip` ->
**11,466,707 B** sha256
`79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`; `./build/ontzip selftest`
**34/34**; `python3 tools/legacy_conformance.py --bin build/ontzip` **50/50** (16 legacy, 34
current; `docs/conformance/legacy_fixtures.{json,md}` refreshed for `79bc926c...`); `make
linux` -> `build/ontzip-linux` **11,817,248 B** static x86-64 ELF sha256
`4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`. Final-build tumor
recheck: 314.19 s / 614.96 s user / 3.76 s sys / 679,936,000 B RSS / 4.961 T instructions / 1.985 T cycles / 1.2160 MB/s raw BAM (SHA `a1258890...`; load 2.45 -> 4.25; 1.116x vs back-to-back baseline 350.61 s). Encoder byte-identity:
`s300.bam` `--block-size 262144` encodes to `81ccc475734f9cdc...` with both baseline and new
binaries (equals existing container). Decoded SHA-256 at T=1 and T=4 matches on s30
`80d09838...`, s300 `0034f5bc...`, s1500 `8c855127...` and on full tumor/normal/demo. Full
conformance matrix and red-team suites were re-run fresh on the same `79bc926c...` build in
Wave 9 H2g on main `c420996` (68 experiments / 129 entries, 0 failures, 1,909/1,909 edge cases,
66/66 extra checks; red-team 0 serious; see `docs/REDTEAM_WAVE4.md` §13.11).

## Wave 9 H2g — final verification on main `c420996` (2026-12-31)

Final Wave 9 verification pass on `origin/main` `c420996` (Wave 9A FQZ10 C SMix2 kernel +
transposed 128/64 split pipeline; Wave 9B BAMZ v6 SME decode two-worker batch policy; Wave 9C
competitor baselines docs; Wave 9D Python API package; Wave 9E v1.0.0 release readiness; on
Wave 8 H2f `00d814e`; Blood v0.0.28). `build/ontzip` **11,466,707 B** sha256
`79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`; `build/ontzip-linux`
**11,817,248 B** static x86-64 ELF sha256
`4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`; `blood check` ok,
`blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **300/300**,
`selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for
`79bc926c…`), `make linux` ok; Python API 16/16 tests.

- **Full conformance matrix** fresh on `79bc926c…` (5 balanced queues, `tools/conformance.py
  --wave2 --timeout 21600`, 2026-12-31T19:38:30Z–2026-12-31T20:58:12Z, merged
  2026-12-31T21:01:41Z): **68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe
  failures, 31 skipped**, every entry `build_sha256=79bc926c…`; **1,909/1,909 edge-case
  checks** and **66/66 extra checks** pass; all 128 H2f entry sizes and decoded SHA-256 values
  byte-identical, plus the new `sig-speed2` experiment (signal 56,055,846 B, 9/9 edges;
  `sig-edge` bench rebuilt on the new tree, 56,221,896 B, 9/9). `integrated-cli-bam2-1t` /
  `integrated-cli-bam2-ref-1t` excluded as in H2e/H2f.
- **Red-team suites** fresh on `79bc926c…` (2026-12-31T19:40:17Z–19:54:09Z, 832.3 s):
  `serious_total=0` — corrupt 16 codecs / 28,616 cases (28,566 clean_fail, 50 accepted_invalid
  bam2); fuzz 21 targets / 1,856 cases (1,280 file + 576 payload); stream 22/22; cross_version
  47/47 (21 legacy); platform 33/33 (`bamz6_mm6`, `ontc_cram_recipe` `oob=74`); audit 39
  probes, 38 ok / 1 info / 0 defects; see `docs/REDTEAM_WAVE4.md` §13.11.
- **16-member ONTC v2 archive** (`experiments/ontc-v3/manifest.tsv`, `--threads 12`):
  **1,588,552,216 B** sha256
  `41e44ef4c367e4e01fd233cacf56c720fee0c07359d7a07369632b6af9d70357` (16 members, 3 refs,
  174,357 chunks, 212 blocks; create **2182.70 s real / 4159.46 s user / 39.27 s sys**, max
  RSS **2,078,326,784 B**, 2026-12-31T19:49:11Z–20:25:34Z); byte-identical to H2f. Key sizes
  unchanged: FST2 116,636,621 / 56,578,012 / 516,167,464 / 231,325,124 B; BAMZ v6 `bam2 --ref`
  91,470,017 / 41,563,780 / 30,126,526 B; FQZ10 76,417,107 / 155,009,073 / 270,169,721 B;
  VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B.
- **x86-64 Linux runtime verification:** GitHub Actions `ubuntu-latest` run
  [53027258651](https://github.com/Timmy6942025/ontzip/actions/runs/53027258651) (2026-12-31):
  asset sha256 `4d847616…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK,
  legacy conformance 50/50 (16 legacy, 34 current), 9 byte-exact round-trips (signal-scm3,
  fastq, fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2).

## Wave 10C — ONTC create/verify speed + streaming range decode RSS (2027-01-01)

Hypotheses and mechanisms:

1. **Parallel per-block compression (create):** ONTC v2 `flush_block` compresses each 8 MiB
   block sequentially (zstd-1 probe, zstd level, optional LZMA, keep smaller). Since blocks are
   independent and their compressed bytes/table entries depend only on raw block + level +
   use_lzma, compressing a bounded batch of pending blocks concurrently and writing results in
   original order should cut create wall time without changing archive bytes. Landed: pending
   batch up to `min(max(threads, 1), 8)`; `std.tasks.par_map`; sequential fallback for batch 1;
   RAW blocks reuse the pending buffer; test compares threads=1 vs threads=4 archives
   byte-identical (32 KiB synthetic FASTA, 8 blocks, `blocks_comp < blocks_raw`). Measured
   create (16-member, `--threads 12`): real 1181.19 → 1089.60 s (-7.8%), max RSS
   4,063,084,544 → 3,866,116,096 B (-4.8%), peak footprint 4,094,807,736 → 3,693,056,224 B
   (-9.8%), archive sha256 unchanged `41e44ef4…`. FASTA members 0–2: 272.15 → 51.44 s
   (-220.71 s, 5.29x); VCF/BED 6–9: 44.10 → 41.22 s; single-thread codecs slowed +131.8 s wall
   under host contention/frequency variance (instructions retired -0.04%, cycles +0.46%, user
   CPU +9.9%; host load 11–17, sibling at ~200% CPU). Rejected: unbounded pending batch / >8
   workers (more memory and oversubscription; cap 8 bounds pending raw blocks to 64 MiB and
   matches default 8-core scheduling).
2. **Streaming/partial range decode (VCF/BED ONTZ+BGZF):** baseline range assembled the full
   ONTZ container in memory, decoded the entire container to a full `Bytes` buffer, then sliced
   the requested range; peak RSS reached 2.36 GB for giab (logical 1.16 GB). Mechanism: parse
   container headers/footer in memory, mark only blocks overlapping `[lo, hi)`, replay VCF4
   stream-model predecessor chain (blocks with `FLAG_STREAM_MODEL`, stepping back by
   `VCF_STREAMS = 8` while dependent), decode only marked blocks with a per-stream model pool,
   copy only overlap slices; BED blocks are self-contained. Full container SHA-256/size +
   recipe bounds + footer/block validation retained. Measured 64 KiB ranges: sup 0.82→0.18 s
   (4.56x), RSS 1.23 GB→120 MB; tier1 0.67→0.22 s (3.05x), 379 MB→101 MB; BED 2.58→0.28 s
   (9.21x), 836 MB→74 MB; giab 8.52→1.34 s (6.36x), 2.36 GB→102 MB; all outputs byte-identical
   to baseline and original file slices. Rejected/deferred: BAM/BAM2 ONTZ+BGZF range partial
   decode (kept temp-file full decode; bamz2 has global state and is owned by sibling Wave
   10B; documented residual limit); VCF skipping predecessor chain (incorrect for
   stream-model-dependent blocks); skipping full container SHA-256 check (would weaken
   corruption detection).
3. **Verify scheduling + BAM decode cache:** baseline verify decoded members sequentially
   (BAM/BAM2/CRAM/BAM_FASTQ chain ~997 s, non-BAM ~389 s; CRAM recipe decoded tumor BAM again
   ~302 s). Landed: verify partitions members into heavy fastq-nn (logical >= 256 MiB), BAM
   lane (bam/bam2/cram ONTZ or CRAM/BAM_FASTQ chunks), light lane; heavy members verified
   sequentially first; then BAM lane (serial, shared `BamDecCache`) and light lane run
   concurrently; CRAM recipe reuses cached decoded BAM path if size + SHA-256 match; output
   printed in member index order. Measured 1355.59 s vs 1386.62 s baseline (-2.2% wall under
   load 11–28 with a sibling bam2 get-record at ~200% CPU; BAM lane members ran 1.39–1.66x
   slower than baseline), instructions retired 33.333e12 vs 38.260e12 (-12.9%), cycles +0.5%,
   max RSS 2,838,364,160 B vs 3,241,263,104 B (-12.4%), peak footprint 2,837,187,128 B vs
   3,234,712,600 B (-12.3%), OK 16/16; CRAM member 15 4.90 s vs 302.11 s (61.7x). Rejected: full-overlap
   design running heavy zymo concurrently with BAM+light lanes — measured isolated peaks zymo
   extract 2.84 GB + tumor BAM extract 0.80 GB + giab VCF extract 0.36 GB ≈ 4.0 GB projected
   peak, above baseline 3.24 GB; heavy-first sequential avoids that peak. Rejected: reusing
   decoded BAM without size+SHA validation (stale/corrupt cache risk); cache entries are
   removed by `cleanup_bam_cache` defer and CRAM member dec temp cleanup is tested.
4. **Extern service shareability / decode needs:** to run decode/extract inside Blood forks,
   `Pod5C`, `FmtC`, `FsxC` marked `shareable extern service` after audit (`pod5_reader.c` only
   `_Thread_local ZSTD_CCtx g_cctx`; `fmt.c` uses `snprintf`/`rename`/`unlink`; verify uses
   `Pod5C` only in the sequential light lane), and `std.sys.Env` removed from decode/extract
   needs by replacing signal-sf stdin `TempDir` with
   `/tmp/ontzip-sf-stdin-<pid>-<ns>.ontz` (defer unlink; portability caveat outside
   macOS/Linux noted in PLATFORM/SPEC). Also BAM header contigs read prefix 4 MiB instead of
   whole BAM in `encode_spec` (bounded memory).

Timings above were measured on the pre-rebase Wave 10C build (`2a4c93d8…`); after rebasing
onto `c10f8fc` (Wave 10A/10B) the final build `9fd96030…` passes gates 303/303, selftest
34/34, conformance 50/50 and reproduces byte-identical range outputs on all four cases.


## Wave 10D — BAMZ multi-block standalone decode / random access experiments (2027-01-01)

Hypothesis: standalone `get-block`/`get-record`/`get-region` on BAMZ v6/v5 multi-block
containers is dominated by decoding the neural QUAL stream for every block in the dependency
closure, even though most primary blocks are needed only for cross-block MM6/dedup SEQ and
most targets need QUAL from only a few blocks. Mechanism: (1) compute the QUAL-block set from
the global dedup plan, decode SEQ-only primaries without QUAL, (2) parallelize the remaining
QUAL blocks across fast cores, (3) use persistent row-split NEON teams inside one quality
block when the quality-block count is small (1-4), (4) use one container-level batched pass
when 9+ blocks need QUAL or when all blocks are needed anyway (index build, bam2sam,
multi-block region/range). Encoder and container format untouched.

Setup: `demo_tumor.bam` BAMZ v6 `--ref` 12 blocks (raw 382,070,490 B `a1258890…`, container
91,470,017 B `edb4dbbc…`, 14,990 records); dedup plan 764 entries (all QUAL, 488 rc); every
target's MM6 closure requires all 12 blocks; QUAL-block counts `[12,3,2,1,3,4,10,3,3,4,1,12]`.
Apple M4 Pro 8P+4E (12 logical); shared host load varied 2.7-25.6 (sibling jobs, Spotlight,
mediaanalysisd), recorded per run. Blood v0.0.28; baseline binary `79bc926c…` built from
`4b3cb84`; Wave 10D measured on the pre-rebase build with the same BAMZ code.

Microbenchmarks (scratch C prototypes, NEON model_forward 111 features, D=476 (Dpad 480),
H1=H2=640, nout=91): single-thread NEON 8.8-11.3 µs/base; SME batch C=1 16-53 µs (slower,
rejected), C=2 13.7-32 µs, C=4 ~14.5 µs, C=8 18.3 µs (2.3 µs/sample), C=16 ~25 µs (1.6
µs/sample); 12 independent NEON threads under load 46: wall 16.8 µs/base/block (aggregate
551 GMAC/s); row-split NEON teams: NT=1 8.66 µs, NT=2 4.75 µs, NT=4 3.24 µs, NT=8 5.35 µs,
NT=12 99 µs (rejected beyond 4).

Results:
- Tumor `get-block 3` (Q=1): pre-team 182.57 s (single-thread full target + 11 SEQ-only
  primaries; user 185.40 s proves SEQ-only primaries cost ~2.9 s total, ~0.26 s each); final
  row-split team of 4: **70.0 s** wall / 270.42 s user, SHA `1d7d59e7…` = raw block (2.61x).
- Tumor `get-block 0`/`11` (Q=12): pre-heuristic team phases 8 single + 4×2 threads = 327.3 s
  (block 11) and 498.3 s (block 0 under load 14-20); Q>=9 container fallback: **321.9 s** /
  **320.2 s**, hashes `0095d7e4…`/`6a5476a7…` match. Full `dec` reference 313.3 s.
- Tumor `get-record`: 0 **319.0 s** (`13694a91…`), 7495 **161.3 s** (`7cc03516…`, block 5 Q=4),
  14989 **412.6 s** (`2f1ef09f…`), all byte-identical to raw BAM records.
- Tumor `get-region` chr20:17164000-17570000: **431.3 s**, 2,609 records / 72,815,719 B
  `75ca7014…`; narrow chr20:17360000-17361000: **379.7 s**, 108 records / 5,484,030 B
  `8f415b1e…` (still 2 hit blocks because long reads from block 2 overlap the start).
- Tumor `bam2sam`: **313.7 s**, 14,990 records, 502,303,306 B SAM `dc516cf2…` ==
  `samtools view -h --no-PG`. `index build`: **304.2 s**, 112,881 B sidecar, 14,990 records,
  12 blocks. Peak RSS 785-888 MB.
- Baseline tumor `get-block` was not run to completion (old algorithm decodes all 12 blocks
  with full QUAL sequentially; single full block measured 182.57 s → ~2,190 s ≈ 36.5 min
  estimate for target 3).
- Small 6-block slice (5,988,139 raw B, 138 records, 1,311,142 B `66e06d32…`): baseline vs new
  back-to-back: `get-block 0` 6.06 → 2.55 s (2.38x, `af5cc9cb…`), `get-block 5` 4.65 → 1.77 s
  (2.63x, `48dea9fc…`), `get-record 60` 6.04 → 2.31 s (2.61x, `c4c73f7a…`), `get-region`
  33.40 → 7.46 s (4.48x, `9137ac08…`), `get-range` 33.46 → 7.67 s (4.36x, `0f70b9d3…`),
  `bam2sam` 33.39 → 7.46 s (4.48x, `58b4b59f…` == samtools), `index build` 33.35 → 7.47 s
  (4.46x, sidecar `e5967c85…` identical). Container bytes identical baseline vs new
  (`66e06d32…`), confirming encoder untouched. Load 8.8-9.8 (new) vs 2.7-9.8 (baseline).
- Rejected: SME C=1 batch (16-53 µs vs 8.8 NEON); row-split NT=8/12 (5.35/99 µs); applying
  container fallback to all targets (would make Q=1 target 3 ~313 s instead of 70 s);
  lowering small-payload team guard below 2 KiB (kept to avoid thread spawn on tiny fixtures).
- Bug caught during bring-up: the new `skip_qual_all` flag initially reused the existing
  `BlockDec.skip_qual` pointer field name; renamed to `skip_qual_all` before landing (tests
  and tumor hashes verified after the fix). Also verified legacy v5 multi-block fixtures
  (`legacy_v5_gdedup` 4 blocks, `legacy_v5_auxdup` 2 blocks) and v6 4-block cross-block dedup
  fixture through get-block/get-record/get-region/bam2sam/recover.
- Gates (final rebased build `bf2b6537…`): `blood check` ok; `blood lint` 0 findings (1
  pre-existing advice); `blood test --timeout 120` **304/304**; `selftest` 34/34; legacy
  conformance 50/50; `make linux` ok (`build/ontzip-linux` 11,903,328 B `2cfa8746…`).

## Wave 10 H2h — final verification on main `5b95cba` (2027-01-01)

Final Wave 10 verification pass on `origin/main` `5b95cba` (Wave 10A libontzip C ABI; Wave 10B
`version`/v1.0.1 bump; Wave 10C ONTC parallel block compression + streaming VCF/BED range
decode + verify cache/lanes; Wave 10D BAMZ multi-block standalone decode/random access; on Wave
9 H2g `c420996`; Blood v0.0.28). No product code changed in H2h (`src/`, `lib/`, `include/`,
`package.blood`, `Makefile` untouched). `build/ontzip` **11,533,043 B** sha256
`bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432`; `build/ontzip-linux`
**11,903,328 B** static x86-64 ELF sha256
`2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef`; `blood check` ok,
`blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **304/304**,
`selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for
`bf2b6537…`), `make lib` / `make lib-test` ok (`build/libontzip.dylib` 10,153,244 B
`e7b0b5b7…`, `build/libontzip.a` 14,870,672 B `7218adad…`, 15 exported symbols, C smoke
against both libraries, 13 ctypes tests), Python **29/29**, `make linux` ok.

- **Full conformance matrix** fresh on `bf2b6537…` (5 balanced queues, `tools/conformance.py
  --wave2 --timeout 21600`): 68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, 1,909/1,909 edge-case checks, 66/66 extra checks. All 129 H2g entries have byte-identical `comp_bytes`
  and decoded SHA-256; `tools/conformance.py` now preserves `unloaded` globs that match copied
  harness files so `integrated-signal`/`integrated-fastq` harness builds see `lib/capi.blood`
  and `lib/libontzip_shim.c`. `integrated-cli-bam2-1t` / `integrated-cli-bam2-ref-1t` excluded
  as in H2e/H2f.
- **Red-team suites** fresh on `bf2b6537…` (2027-01-01T01:22:59Z–01:43:35Z, 1236.3 s):
  `serious_total=0` — corrupt 16 codecs / 28,616 cases (28,566 clean_fail, 50 accepted_invalid
  bam2); fuzz 21 targets / 1,856 cases (1,280 file + 576 payload); stream 22/22; cross_version
  47/47 (21 legacy); platform 35/35 (33 + new `ontc_stream_range` + `bamz_random_access`);
  audit 41 probes, 40 ok / 1 info / 0 defects (+ new `version_command` +
  `libontzip_error_paths`); see `docs/REDTEAM_WAVE4.md` §13.12.
- **16-member ONTC v2 archive** (`experiments/ontc-v3/manifest.tsv`, `--threads 12`):
  1,588,552,216 B sha256 `41e44ef4…` (16 members, 3 refs, 174,357 chunks, 212 blocks; create 1975.38 s real / 4561.50 s user / 15.85 s sys, max RSS 2,222,800,896 B at load 17.07→50.77; verify 1833.32 s real / 4395.22 s user / 11.52 s sys, max RSS 2,381,955,072 B, OK 16/16; 12/12 routed VCF/BED range reads byte-identical to full extracts, 0.15–1.50 s, RSS 48–120 MB under load 45–57). Key sizes unchanged: FST2 116,636,621 / 56,578,012 / 516,167,464 / 231,325,124 B;
  BAMZ v6 `bam2 --ref` 91,470,017 / 41,563,780 / 30,126,526 B; FQZ10 76,417,107 / 155,009,073 /
  270,169,721 B; VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B.
- **BAMZ random-access feature check** on a 6-block `demo_tumor.bam` slice (raw 5,988,139 B,
  138 records, container 1,311,142 B `66e06d32…`, BAMZ v6 `--ref chr20.fna` 1M blocks 4T):
  sidecar 1,564 B `e5967c85…` (JSON version 2, format bam, 6 blocks, 138 records); `get-block`
  0/2/5 byte-exact (`af5cc9cb…`, `8baed741…`, `48dea9fc…`); `get-record 60` 24,455 B
  `c4c73f7a…`; `get-region chr20 17350000 17354000` 138 records 5,987,358 B `9137ac08…`;
  `get-range 0 5988139` 5,988,139 B `0f70b9d3…` equals full `dec`; `bam2sam` 7,833,170 B
  `58b4b59f…` equals `samtools view -h --no-PG`. Timings were measured under heavy concurrent
  verification load (load 50–66: 20–160 s per command), so the dedicated Wave 10D numbers
  (load 8.8–9.8) remain the reference; outputs are byte-identical.
- **x86-64 Linux runtime verification:** GitHub Actions `ubuntu-latest` run 53068715636
  (2027-01-01): asset sha256 `2cfa8746…` OK, static stripped x86-64 ELF, selftest 34/34,
  corpus selftest OK, legacy conformance 50/50 (16 legacy, 34 current), 9 byte-exact
  round-trips (signal-scm3, fastq, fastq-nn, vcf, bed, pod5, bam --ref, bam2 --ref,
  signal-fst2). `.github/workflows/linux-verify.yml` sha256 pin updated in commit `5b95cba`.
- **`docs/QUICKSTART.md` walkthrough** re-run end-to-end on `bf2b6537…`: every container size
  and SHA-256 matched the captured outputs (Python 29/29 tests).
- **Pre-existing observations** (reproduced on the v1.0.0 build `79bc926c…`, not introduced by
  Wave 10, not fixed in H2h): `corpus range` on a crafted archive with a semantically invalid
  BGZF recipe returns exit 0 with empty/wrong bytes while `verify`/`extract` reject it;
  `get-record`/`get-region --index` accepts a sidecar from a different container and returns
  wrong bytes; `enc --codec vcf --block-size <B>` on a gzip/BGZF VCF with gzip prefix > `<B>`
  can produce an invalid container (default 8 MiB blocks unaffected); `--help` omits
  `--threads N` on Wave 10D commands (flags accepted and documented in `docs/USAGE.md`).
  Details in `docs/REDTEAM_WAVE4.md` §13.12.

## Wave 11A — fix four disclosed observations (2027-01-01)

Fixes the four pre-existing observations disclosed by Wave 10 H2h (`docs/REDTEAM_WAVE4.md`
§13.12) on the v1.0.1 candidate, rebased onto Wave 11D (`4fa2cfa`). No container/codec output bytes change for valid inputs.
`build/ontzip` **11,549,683 B** sha256
`86315f1268ad8a4cce855f4ceef63480299fade1ef091decf5cf83ea9a9fe524`.

- **Baseline reproduction** (pre-fix v1.0.1 candidate `bf2b6537…`; logs in scratch
  `repro_baseline.log` / `repro_extra.log`):
  - (a) ONTC `corpus range` on a crafted archive with valid metadata CRC but invalid BGZF
    recipe: `n_blocks=0` → rc 0, 0 bytes; `comp_len` block 0 minus 8 with range in block 2 →
    rc 0, 10 wrong bytes; `corpus verify`/`extract` rejected both cleanly (`bgzf content
    length mismatch` / `bgzf recompress length mismatch`).
  - (b) `get-record`/`get-region --index` with a `.oidx` from another container → rc 0 wrong
    bytes (e.g. n1=5,n2=3 sizes 872/770: region rc=0 202 bytes, get-record rc=0 101 bytes).
  - (c) `enc --codec vcf --block-size 16384` on a 67,151 B gzip VCF (378,629 B raw) and a
    72,265 B BGZF VCF: 0.994x (stored compressed bytes), `dec` returned the gzip bytes instead
    of raw VCF; `corpus create --codec-block-size 65536` produced an archive failing `verify`
    (`bgzf recompress length mismatch` / `gzip trailer mismatch`).
  - (d) `--help` omitted `--threads N` on `index build`, `get-block`, `get-range`,
    `get-record`, `get-read`, `get-region`, `bam2sam` (flags accepted and documented).
- **Fixes.**
  - `src/corpus/extract.blood`: `validate_bgzf_recipe_meta` (recipe bounds, `comp_id` in
    `{0,1,2}`, sum `raw_len` == `logical_size`, sum `comp_len + 26` == `raw_size`) called in
    `extract_range` CODEC_CHUNKS BGZF branch and `extract_range_ontz_bgzf`; `verify_exc_payload`
    inflates `COMP_EXC` payloads against the raw block in both range loops; `bgzf_process_block`
    rejects unknown `comp_id` so `verify`/`extract` and `range` agree.
  - `src/platform/index.blood`: sidecar v3 (`INDEX_VERSION=3`, `INDEX_HEADER_LEN=128`, 32-byte
    container SHA-256 at offset 96, `RecordIndex.container_sha256`); `validate_record_index` /
    `validate_sidecar_file` check container size, block size, block count (block-indexed
    formats; FQZ9/FAST5/SLOW5 skip), and v3 SHA-256; `Reader.open_with_index` validates before
    FQZ5 checkpoints; CLI/API callers validate. v1/v2 remain readable with size/block
    size/block count validation; missing sidecar path still ignored by `--index`.
  - `src/vcf/stream.blood`: `VcfIn.next_block` calls `fill_raw(bs + 1)` when raw buffer is
    empty or mode is still 0, so gzip/BGZF prefix > block size still triggers mode detection.
  - `src/io.blood`: `print_usage` adds `[--threads N]` on the 7 Wave 10D commands.
- **After-fix reproduction** (`repro_fixed.log` / `repro_extra_fixed.log`):
  - (a) `n_blocks=0` range → rc 1 `corpus: invalid: bgzf recipe content size mismatch`;
    `comp_len` block 0 -8 → rc 1 `corpus: invalid: bgzf recipe output size mismatch`;
    verify/extract clean fail; valid range rc 0.
  - (b) cross-container `get-record`/`get-region` → rc 1 `CodecError.Invalid { reason:
    sidecar container size mismatch: sidecar=980 container=701 }` (all 4 seed pairs); own v3
    sidecar works; tampered SHA-256 with resealed CRC → rc 1 `sidecar container sha256
    mismatch`; legacy v2 sidecar accepted on own container and rejected on another.
  - (c) 67,151 B gzip VCF at `--block-size 16384` → 39,925 B (9.484x, 24 blocks), `dec` matches
    raw VCF (378,629 B) and not gzip bytes, `verify` 24/24; BGZF variant (72,265 B) `corpus
    create --codec-block-size 16384` verifies OK and `corpus range` rc 0.
  - (d) `--help` lists `--threads N` on 7/7 commands.
- **Tests/probes.** `blood test --timeout 120` **306/306** (304 + new VCF gzip-prefix test;
  extended platform/corpus tests); `selftest` 34/34; legacy conformance 50/50 (16 legacy, 34
  current; refreshed for `86315f12…`); Python 46/46; `make lib`/`make lib-test` ok (15 exported
  symbols, 13 ctypes tests). Red-team `platform_test.py`: 35/35 ok, 0 serious;
  `ontc_stream_range` `blocks=7 chunks=19 ranges=20 crafted=89 clean_fail=79 accepted_valid=10`
  (was crafted=87 clean_fail=74 accepted_valid=13; new `recipe_nblocks0` and
  `recipe_b0_complen_minus8` mutations clean fail, invalid `comp_id` now also rejected by
  verify); `bamz_random_access` `blocks=3 records=11 bad=12 sidecar=17 trunc=8 flips=14` with
  `sidecar_bind=2` (cross-container record/region cases rejected; was bad=10 sidecar=15).
  `audit_probe.py`: 43 probes, 42 ok / 1 info / 0 defects (new `help_threads_flags` 7/7 and
  `vcf_gzip_prefix_block_size` gz=67,151 B → dec match_raw=True match_gz=False).
- **Gates:** `blood check` ok; `blood lint` 0 findings (1 pre-existing `swappable_str_params`
  advice); `blood test --timeout 120` 306/306; `blood build -o build/ontzip` ok; `./build/ontzip
  selftest` 34/34; legacy conformance 50/50 (16 legacy, 34 current; refreshed for `86315f12…`);
  Python 46/46; `make lib` / `make lib-test` ok (15 exported symbols, C smoke against both
  libraries, 13 ctypes tests; `build/libontzip.dylib` 10,202,860 B `8f0f8df3…`,
  `build/libontzip.a` 14,876,048 B `4affc7da…`); `make linux` ok (`build/ontzip-linux`
  11,921,184 B static x86-64 ELF sha256
  `3d22eaacb901bcd40ffa44335794914f64b95b7794f713b5c84c701b65231377`). Red-team harness gates
  (`experiments/redteam-wave4`): `blood check` ok, `blood lint` 0 findings, `blood test` 12/12,
  `blood build -o build/redteam-wave4` ok, `selftest` 5/5 (2027-01-01T03:44:23Z). Full
  red-team refresh on `86315f12…` (`run_wave4.py --bin build/ontzip --out-dir
  experiments/redteam-wave4/results`, suites 2027-01-01T03:25:17Z–03:42:48Z, 1051.0 s; audit
  probe standalone 03:43:46Z): `serious_total=0` — corrupt 16/16 codecs / 28,616 cases (28,566
  clean_fail, 50 accepted_invalid bam2), fuzz 21 targets / 1,856 cases (1,280 file + 576
  payload), stream 22/22, cross_version 47/47 (21 legacy), platform 35/35, audit 43 probes 42
  ok / 1 info / 0 defects (the 1 info is the pre-existing `auto_tiny_fastq` note). Full
  conformance matrix, 16-member ONTC archive, and x86-64 Linux runtime verification were not
  re-run in Wave 11A.

## Wave 11C — ONTC archive ratio headroom experiments (2027-01-01)

Base `origin/main` `8e2f4d8` (Wave 11A + Wave 11D; Blood v0.0.28). Hypothesis: ONTC v2
block-codec selection has remaining ratio headroom in (a) per-block brotli q11 as a third
candidate, (b) LZMA parameter tuning, (c) zstd-22/long-window, (d) metadata layout/compression,
and (e) the raw-block probe threshold; the CRAM cross-member recipe was also isolated with a
forced-raw control archive to decompose Wave 7C's gain.

**Baselines.** `build/ontzip` `bf2b6537…` reproduced the Wave 10 H2h 16-member archive exactly:
**1,588,552,216 B** sha256 `41e44ef4c367e4e01fd233cacf56c720fee0c07359d7a07369632b6af9d70357`,
16 members, 3 refs, 174,357 chunks, 212 blocks (182 raw 1,522,037,488 B; 2 zstd 16,789,340 →
12,490,977 B; 28 LZMA 235,054,547 → 53,490,329 B; blocks_comp 1,588,018,794 B; meta_raw
1,958,086 B; meta_comp 533,326 B). Create 1,669.08 s real / 3,636.85 s user / 13.15 s sys,
max RSS 3,934,584,832 B at host load ~21–65. A 3-ref subset (`chr20.fna`, `demo.fasta`,
`tb_nc000962.3.fasta`) gave a 54,607,041 B archive `b75fb5bed807b0e9f4deca9939a5767f776583febd97c6403522b5197fb2e631`
whose 28 LZMA blocks are byte-identical to full-archive blocks 0–27; create 48.62 s real /
303.81 s user.

**1. Per-block brotli q11 (rejected).** Vendored brotli 1.2.0 as candidate `BLOCK_BROTLI=3`
(per-block min of zstd-19, LZMA, brotli q11 lgwin=22; header `VERSION` kept at 2). Built
binary `build/ontzip-brotli` 12,393,450 B sha256 `7dd0f9a7…` (+860,407 B, +7.46% vs
11,533,043 B). Small archive with the candidate: **53,252,634 B** sha256 `eddb6292…`,
blocks_comp 53,196,459 B (28 brotli blocks 230,952,696 → 52,060,060 B + block 3 LZMA
8,405,279 → 1,136,399 B); meta_comp 56,079 B; verify OK 3/3; create 268.11 s real / 870.52 s
user / 3.52 s sys, max RSS 2,287,927,296 B; extraction chr20 0.97→0.80 s, demo.fasta
5.27→2.95 s. Old binary rejects the new archive (`corpus: invalid: bad block table entry`).

Block-codec benchmark (same libzstd 1.5.7 / libbrotli 1.2.0 writers; CPU seconds summed):
- Small 29 blocks, stored 54,550,861 B: zstd19 56,415,886 (+1,865,025; 251.76 s enc, 0.36 s
  dec); zstd22 56,520,790 (+1,969,929; 258.46 s); brotli q9 w22 61,604,663 (+7,053,802;
  31.63 s); q10 w22 53,624,448 (−926,413; 399.28 s, 1.09 s dec); q11 w22 53,219,752
  (−1,331,109; 831.96 s, 1.15 s dec). Per-block min: stored+zstd22 −11,211; stored+br q10
  −969,711; stored+br q11 −1,354,402 (q11 wins 28/29; block 3 LZMA 1,136,399 beats q11
  1,159,692; block 7 q10 1,942,075 beats q11 1,945,182 by 3,107 B); q10+q11 min −1,357,509.
  Window sweep w20/w21/w23/w24 all worse than w22; q11 w22 best overall; text mode == generic
  on the tested block. Wave 8D's brotli11 52,034,081 on 28 LZMA blocks differs from our
  br_q11_w22 52,172,454 likely due to brotli version/CLI settings; our measurements are
  internally consistent and round-trip verified.
- Full-archive extra blocks: block 28 (mixed `tb` FASTA + `demo.bam`) stored zstd19 5,157,997;
  brotli q11 5,156,350 (−1,647); zstd22 5,157,979 (−18); LZMA base 5,216,354 (worse). Block
  55 (`zymo_gut_200k.fastq.gz`) stored 7,332,980; brotli q11 7,268,031 (−64,949); q10 7,271,684
  (−61,296); zstd22 7,332,962 (−18); LZMA base 7,395,787 (worse).
- Raw candidates: brotli q11 beats raw on 13 blocks (285,095 B total); zstd19 beats raw on 28
  blocks (386,938 B total); best-per-block (max of zstd19/brotli vs raw) = 428,629 B (386,938
  + 41,691 extra from brotli on the 13 blocks). LZMA never wins on raw candidates (LZMA base
  total +1,464,799 B worse on 16 tested blocks; expands 100–160 KB on incompressible blocks).
- Full-archive brotli-enabled per-block min vs baseline: DNA blocks 1,341,168 + block 28 1,647
  + block 55 64,949 + raw candidates 428,629 = **1,836,393 B** (0.1156% of the archive).
  Rejected: needs 35 vendored brotli C files (2.2 MB source), +860,407 B binary (+7.46%), a
  new block codec ID (ONTC v3 or opt-in compatibility break), ~+700 s create CPU (~2.7× LZMA
  block CPU), and 12A's DNA context-mixing block codec supersedes the 1.34 MB DNA-block win;
  remaining unique brotli headroom after 12A is ~108 KB (block 55 64,949 + block 28 1,647 +
  raw extra 41,691).

**2. LZMA parameter tuning (rejected).** 6 blocks (0, 3, 7, 14, 21, 27; base total 10,425,203
B): fixed alternatives all worse overall — lc4pb2 +326 B, lc0pb2 +301 B, lc4pb0 +5,022 B,
lc0pb0 +8,097 B, pb0 +7,102 B, fb128 +7,845 B, hash5 +12,273 B. Per-block best gains are
≤608 B (block 3 lc4pb0 −608 B, pb0 −579 B, lc0pb0 −222 B, lc0pb2 −202 B, lc4pb2 −50 B; block
0 fb128 −239 B; block 7 lc4pb2 −137 B; block 21 lc0pb2 −139 B / fb128 −76 B; block 27 lc4pb2
−10 B) with regressions up to +5,139 B (block 3 fb128). Metadata lc4pb2: small 56,009 vs
56,084 (−75 B), full 533,184 vs 533,326 (−142 B). Default `lc=3 lp=0 pb=2 fb=273 bt4
mc=auto` is optimal overall; no LZMA tuning landed.

**3. zstd-22 / long window (rejected).** Small 29 blocks: zstd22 56,520,790 B (+104,904 B
worse than zstd19 56,415,886; +1,969,929 vs stored); per-block min with stored −11,211 B only.
Full block 28 −18 B, block 55 −18 B; on the 16 raw candidates zstd22 was at most 1 B better
than zstd19 (e.g., block 38 8,443,791 vs 8,443,792). Negligible; not landed.

**4. Metadata (rejected).** Full metadata raw 1,958,086 B / comp 533,326 B LZMA (sections:
counts 16, members 1,255,047, refs 507, chunk_table 697,428, block_table 5,088). Alternatives:
lc4pb2 533,184 (−142); lc0pb2 537,051 (+3,725); pb0 537,622 (+4,296); fb128 535,129 (+1,803);
zstd19 618,703 (+85,377); zstd22 618,192 (+84,866); brotli q10 w22 548,936 (+15,610); brotli
q11 w22 540,757 (+7,431). Varint chunk-table simulation: raw 1,639,212 → LZMA 543,307
(+9,981), brotli q10 537,630 (+4,304); small varint raw 161,629→103,656 but LZMA 56,492 vs
56,084 (+408). Metadata is already LZMA-compressed; alternatives negligible/worse; no format
change.

**5. CRAM-forced-raw control.** Control manifest = `experiments/ontc-v3/manifest.tsv` with
member 15 (`demo_tumor.v31.cram`) mode `raw` instead of `best`; control archive
**1,698,664,705 B** sha256 `d1e304a8b776596430daa400a0b9462b1bfcaa8840dcfa209fb25b49f3290333`,
16 members, 3 refs, 184,675 chunks, 225 blocks (194 raw 1,628,991,016 B; 3 zstd 20,029,181 →
15,671,956 B; 28 LZMA 235,054,547 → 53,490,329 B), meta_raw 1,544,672 / meta_comp 511,308;
create 1,579.57 s real / 3,742.86 s user / 11.92 s sys, max RSS 3,809,574,912 B. Control CRAM
extraction streamed to `shasum -a 256` matches original `176fc846…` in 0.666 s; `corpus info`
shows member[15] kind=raw content_bytes=110,193,369 chunks=10,318. Baseline−control =
**−110,112,489 B** (recipe saves **6.482%** of control): blocks delta +110,134,507 B = raw CRAM
chunks +110,193,369 − 58,862 B zstd19 gain on the 3,239,841 B compressible CRAM portion
(control adds a third zstd block raw +3,239,841 → comp +3,180,979); metadata delta −22,018 B
(baseline metadata comp 533,326 vs control 511,308). Wave 7C decomposition
(1,724,511,114→1,610,350,362 = −114,160,752, −6.620%): recipe-attributable −110,500,616
(−6.408%) = CRAM raw chunks −110,193,369 + metadata delta −307,247; non-recipe −3,660,136
(−0.212%) = base-codec container gains −3,574,988 (`demo.bam` −876,163, `demo_normal` −496,638,
`demo_tumor` −1,149,705, GIAB VCF −431,534, zymo −620,948) + block residual −85,148. Wave 7C's
−6.62% is recipe-dominated; the remaining −0.21% is unrelated ONTZ container codec/writer
changes, not ONTC block-codec choice.

**6. Raw-block probe miss (landed).** `compress_block` gated both zstd-19 and LZMA behind a
zstd level-1 probe requiring `pn * 100 < raw_len * 99`. A zstd-1 scan over all 212 blocks
showed 0 of 182 raw blocks passed: 13 had zstd1 < raw (113,089 B total; best block 73 48,721
B), 168 expanded by 205 B, block 211 expanded by 64 B; all ratios 0.9942–1.000028. Testing
zstd-19 on all 182 raw blocks found 28 blocks with `zstd19 < raw`, total **386,938 B** saved
(0.0046%–0.74% each; block 54 62,210, block 73 51,289, 22 `uhr_rna004_20k.blow5` blocks
9,236–12,324 B each = 251,686 B, plus block 133 11,463 and block 210 6,469)). LZMA never won on these blocks (on 16
tested raw candidates LZMA base was +1,464,799 B worse). Fix: remove the zstd-1 probe; always
try zstd-19 (`level`); store `BLOCK_ZSTD` when `cn > 0 && cn < raw_len`; try LZMA only when
`use_lzma && raw_len >= 64 && codec == BLOCK_ZSTD && cn * 100 < raw_len * 99`. This keeps the
30 previously compressed blocks byte-identical (their zstd-19 ratios are 0.23–0.87, all
<99%) and adds 28 zstd blocks. New full 16-member archive: **1,588,165,398 B** sha256
`ad907ab89da3f28dcfda144346a8e964dd2f6d968fa11eb9aa7ed5610419968a` (1,362.63 s real / 4,084.39 s user / 10.19 s sys / max RSS 4,116,758,528 B), delta **−386,818 B**
(−0.0244%): blocks_comp −386,938 B (182→154 raw, 2→30 zstd, 28 LZMA unchanged) and metadata
comp +120 B (533,446 vs 533,326; 604 raw metadata bytes differ, all inside the 5,088 B
block table: 28 codec bytes 0→1 plus changed comp_len/data_off fields; metadata raw length
unchanged 1,958,086 B). No version/codec ID/reader change. CPU cost: full-run create user
time 4,084.39 s vs baseline 3,636.85 s (+447.54 s, +12.3%, different host load); standalone
zstd-19 microbenchmark over the 182 previously skipped raw blocks is ~106 s CPU.
Regression test "corpus zstd19 compresses blocks missed by zstd1 probe" (1.2 MB raw member,
600 KB pseudo-random repeated at 600 KB distance, beyond zstd-1's 512 KiB window but within
zstd-19's window; asserts `BLOCK_ZSTD`, `comp_len < raw_len`, byte-exact extraction, verify
OK). Verification: `verify_new16.py` OK (30/30 zstd blocks decompressed + CRC32C match; 28 raw→zstd blocks match zstd-19 sizes; all 184 other blocks unchanged; metadata raw differs only in block table: 28 codec bytes + comp_len/data_off fields; header offsets consistent); affected members 7, 8, 9, 10, 11, 13, 14 extracted streaming to SHA-256 matching `corpus info`; old binary `86315f12…` info rc=0 and member 11 extraction SHA-256 match; `corpus info` rc=0.

**7. Gates and files.** `blood check` ok; `blood lint` 0 findings (1 pre-existing
`swappable_str_params` advice at `src/cram/cram.blood:113`); `blood test --timeout 120`
**307/307**; `blood build -o build/ontzip` → 11,549,683 B sha256
`13e29b8d05d9cfca88a3e973e27a02ac361ef3cb806ba14c7b5bee5bc1360ddd`; `selftest` 34/34;
legacy conformance 50/50 (16 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}`
refreshed for `13e29b8d…`); Python 46/46; `make lib-test` 13/13 (`build/libontzip.dylib`
10,202,860 B `8f0f8df3…`, `build/libontzip.a` 14,876,048 B `4affc7da…`); `make linux` →
11,921,120 B static x86-64 ELF sha256
`7a65e53dfbcc453fd6363d3e3229103c0f614fd16be561d1798352e32bfb0e94`. Files changed:
`src/corpus/archive.blood`, `tests/corpus_tests.blood`, `docs/{SPEC,USAGE,COMPATIBILITY,ARCHITECTURE,BENCHMARKS,EXPERIMENTS,PLATFORM}.md`, `CHANGELOG.md`,
`README.md`, `docs/conformance/legacy_fixtures.{json,md}`. Full conformance matrix, red-team
refresh, and full 16-member `corpus verify` were not re-run for Wave 11C.

## Wave 12B — VCF4 side-stream compression: LZMA1 + container-wide side table (2027-01-01)

**Hypothesis / mechanism (frontier round 2 H2).** VCF4 side streams are compressed per block
with zstd-19 or stored raw; per-block zstd-19 cannot exploit cross-block redundancy and is
weaker than LZMA1 on text/INFO and DNA side streams. Swapping the side compressor to LZMA1 and
persisting side streams across blocks (a container-wide table in block 0) should recover bytes
on the two HG002 SV VCFs (GIAB is 99.9% rANS `rc`, but its raw `id_tokens` side is 5.86 MB
across blocks). DNA-CM on REF/ALT was measured by the H2 prototype as an additional lever.

**Implementation.** `VCF4` magic/version 1 unchanged; append-only side methods 0 raw, 1
zstd-19, 2 LZMA1 (vendored LZMA SDK lc3 lp0 pb2 fb273 bt4, dict next_pow2 clamped to 16 MiB
per block / 64 MiB global, tried only when raw_len >= 1024), 3 reserved DNA-CM (not emitted),
4 container-wide slice; `FLAG_GLOBAL_SIDES = 32` on block 0 inserts `u32 gside_len` + gside
blob (`u32 n_entries`; per entry name, method 0/1/2, raw_len, comp_len, bytes) after the
fixed 20-byte prefix. Each block side entry with method 4 stores raw_len = slice length and
comp_len = offset into the per-name global stream (blocks concatenate in block order).
`rnames_dict` stays raw. Global table emitted when >= 2 pending VCF4 blocks hold >= 65,536 B
(and <= 1 GiB) of raw side bytes; pending caps 512 MiB raw side bytes or 512 MiB compressed
payload, after which blocks finalize per-block and later blocks stay per-block. Decoder caps
per-side raw 512 MiB and total global raw 1 GiB. `src/ffi/vcf_side.c` wraps
`sf_lzma_alone_compress_ex` / `sf_lzma_alone_decompress`; `src/bam/zstd.blood` exposes
`vcf_lzma_compress` / `vcf_lzma_decompress` on the existing `ZstdC` service. Global streams
>= 65,536 B are compressed with LZMA directly (no zstd-19 pass); smaller streams compare
raw/zstd-19/LZMA1; global entries are compressed in parallel with `std.tasks.par_map`.
Decoder parses the block-0 table once in every path: stream `decode_prefixed` /
`decode_container_mem` / `decode_container_range_mem` / `decode_compare_mem`, `bench_bytes`,
`verify_file`, `index.blood` (`decode_vcf_frame_mut_gs`, `decode_vcf4_block`,
`build_record_index`), `bench_stream.blood`, `io.blood` `bench_decode_breakdown_ref`.
Range decode parses only the gside table (not rANS). Files: `src/ffi/vcf_side.c`,
`package.blood`, `src/bam/zstd.blood`, `src/vcf/{codec,stream}.blood`,
`src/platform/{index,api,bench_stream,registry}.blood`, `src/io.blood`,
`tests/vcf_tests.blood`.

**Results (32 MiB blocks, 4T; baseline 86315f12…, Wave 12B 4afd26f9…).** Sizes: GIAB
20,601,834 -> **20,599,877 B** (-1,957 B; sides 18,180 -> 16,143); Tier1 10,469,194 ->
**9,795,367 B** (-673,827 B, -6.436%; sides 9,269,797 -> 8,594,534); SUP 20,639,970 ->
**19,668,485 B** (-971,485 B, -4.707%; sides 19,680,369 -> 18,708,254). SV pair 31,109,164
-> 29,463,852 B (-1,645,312 B, -5.29%); combined -1,647,269 B. Decoded SHA-256 unchanged
(`de5edef1…` / `acb72e39…` / `787c06c9…`). Side tables: SUP `ann_f9` 127,209,967 -> 2,542,950,
`ann_rest` 66,256,714 -> 1,061,621, `alt` 8,061,540 -> 933,991, `ref` 5,998,769 -> 884,555,
`rnames_dict` 12,789,817 raw; Tier1 `ref` 26,517,520 -> 4,136,326, `alt` 10,695,449 ->
1,606,012, `cluster_ids` 1,896,016 -> 728,447; GIAB `id_tokens` 5,856,769 -> 910, `alt`
65,489 -> 8,625, `ref` 34,673 -> 6,608. Decomposition: per-block LZMA1 alone measured SUP
20,069,371 B (-570,599) / Tier1 10,126,639 B (-342,555) = -913,154 B; the global table adds
-732,158 B on the SV pair plus -1,957 B GIAB. Speed/RSS (back-to-back, shared host load
15-30): encode SUP 6.64 -> 52.56 s wall / 20.32 -> 61.48 s user / RSS 845 -> 1,818 MB; Tier1
8.00 -> 22.23 s / 19.81 -> 26.88 s user / RSS 660 -> 841 MB; GIAB 7.60 -> 9.21 s wall (user
12.52 -> 13.14 s) / RSS 257 -> 391 MB. Decode 4T to `/dev/null`: SUP 0.25 -> 0.41 s / RSS 378
-> 564 MB; Tier1 0.21 -> 0.48 s / RSS 229 -> 270 MB; GIAB 6.42 -> 6.10 s wall (user 11.04 ->
11.39 s) / RSS 181 -> 186 MB. Random access pays whole-table decompression (Tier1
`get-block 4` / `get-record 500` / `get-range` 0.38-0.43 s); `verify` tier1 5/5 1.36 s, SUP
17/17 1.29 s, GIAB 35/35 10.4 s; `get-block giab 10` (dependent stream model + global table)
0.43 s.

**Rejected / adjusted.**
- **DNA-CM method 3 (REF/ALT) not landed.** Against Wave 12B whole-stream LZMA the H2
  `dnacm3` prototype saves only ~57 KB across the four REF/ALT streams (Tier1 alt -61,819,
  SUP alt -3,014, SUP ref -1,808, Tier1 ref +9,390 worse) at ~2.5 MB/s CM decode (~20 s extra
  for 51 MB vs 150-780 MB/s LZMA) and ~335 MB/state; per-block CM (-232,986 B vs per-block
  LZMA in H2) is mostly subsumed by the whole-stream table. Method 3 stays reserved.
- **Sequential zstd-19+LZMA pass on global streams** took 57.2 s wall on Tier1 (zstd-19 is
  ~1.6 MB/s single-core on 26 MB) — replaced by direct LZMA for global streams >= 65,536 B
  plus `par_map` across streams (Tier1 22.2 s; SUP 52.6 s wall dominated by `ann_f9` 30.6 s
  single-core LZMA). Small streams still compare raw/zstd-19/LZMA1.
- **First global attempt skipped SUP** because `encode_item_with` summed side raw bytes from
  `Models` after sparse blocks reset them to zero; fixed by `side_raw_total(comp)` parsing the
  deferred payload's side entries (sparse SUP blocks now use the global table).
- **GIAB is not byte-identical to Wave 6C** (20,601,834 -> 20,599,877 B): its 5.86 MB raw
  `id_tokens` side is mostly zeros, so the global table compresses it to 910 B and shrinks
  `ref`/`alt`; the H2 report's 18,180 B "sides" figure counted stored bytes only.
- **Caps:** added decoder total global raw cap 1 GiB and encoder guard (per-stream <= 512 MiB,
  total <= 1 GiB, else per-block fallback) to avoid crafted-table allocations.

**Compatibility / tests / gates.** Old readers reject new containers cleanly
(`CodecError.Truncated` on block 0's gside prefix / `Invalid` side method, exit 1); legacy
conformance 50/50 (16 legacy, 34 current; refreshed for `4afd26f9…`). `tests/vcf_tests.blood`
+3 (per-block LZMA method roundtrip + corrupt stream clean fail; global table roundtrip/
isolation/corruption/truncation; multi-block CLI 1T/4T byte-identical + verify/get-block/
index/get-record). `blood test --timeout 120` **310/310**; `blood check` ok; `blood lint` 0
findings (1 pre-existing advice); `selftest` 34/34; Python **46/46**; `make lib-test` ok (15
exported symbols, 13 ctypes tests); `make linux` ok (`build/ontzip-linux` 11,988,832 B
`50b2c74b…`). Full conformance matrix, red-team suites, and x86-64 Linux runtime verification
were not re-run for Wave 12B (Wave 11A / Wave 10 H2h results remain the reference).

## Wave 11B — BAM/BAM2 partial range decode experiments (2027-01-01)

Hypothesis: ONTC `corpus range` on BAM/BAM2 ONTZ+BGZF members can avoid decoding the full
member to a temp BAM by validating the full container SHA-256/size, building the reference in
memory from FASTA-recipe chunks, and decoding only the ONTZ blocks overlapping the requested
BGZF blocks, while keeping byte-identical output. Verified on the full16 archive
(1,588,552,216 B `41e44ef4…`, byte-identical to Wave 10 H2h; create 1775.92 s real / 3910.35
user / 12.49 sys, max RSS 3,353,313,280 B at load 7.03→62.48).

Layout findings: `demo.bam` container 30,126,526 B `5e95373f…` (4 blocks, raw 128,498,002 B,
q `[2,2,2,1]`, 2,561 BGZF blocks); `demo_normal.bam` 41,563,780 B `662cc3ed…` (5 blocks, raw
163,501,549 B, q `[1,1,1,1,1]`, 3,194 BGZF blocks); `demo_tumor.bam` 91,470,017 B `edb4dbbc…`
(12 blocks, raw 382,070,490 B, q `[12,3,2,1,3,4,10,3,3,4,1,12]`, 7,603 BGZF blocks). Reference
members are FASTA-recipe content chunks (chr20 64,444,167 bases, demo.fasta 235,266,715 bases,
tb 4,411,532 bases), so all three BAM members use the in-memory ref builder.

Results: q=1 single-block ranges win strongly — normal b0 114.29 s / 396.76 user / 204.3 MiB
vs baseline 335.93 s / 575.04 user / 415.9 MiB (2.94× wall, 1.45× less user, 2.04× lower
RSS); tumor b3 86.17 s / 307.28 user / 783.2 MiB vs baseline 392.88 s / 648.02 user / 1138.7
MiB (4.56× / 2.11× less user / 1.45× lower RSS); demo b3 final-build 162.52 s / 462.75 user /
535.2 MiB at load 23.6→26.6 (1.56× / 2.09× RSS; lower-load pre-rebase run 76.36 s / 273.94
user / 555.6 MiB at load 22.4→15.3 = 3.32× / 2.01× RSS). Multi-block container fallback
saves ~1.5–2.0× RSS and avoids the decoded BAM temp file/full buffer: demo boundary 206.88 s
/ 370.28 user / 562.2 MiB; normal boundary 226.84 s / 431.74 user / 410.1 MiB; tumor boundary
327.56 s / 618.48 user / 771.7 MiB; tumor q=12 start 337.20 s / 638.32 user / 758.1 MiB vs
baseline 392.88 s / 648.02 user / 1138.7 MiB (1.17× wall / 1.50× lower RSS). Empty ranges
validate the container and skip inner decode/rebuild (demo 1.74 s, normal 0.62 s, tumor 0.94 s).

Rejected / recorded negatives:
- Naive "decode every overlapping block standalone sequentially" was slower than container
  decode for multi-block ranges: on the 6-block 1 MiB `demo_tumor` slice (3,163,340 B BGZF /
  5,988,339 raw / q=1 all) a 3 MB multi-block range took 18.96 s vs baseline 8.26 s under
  load 20–77, and q=1 `0+100` took 45 s / 91 user vs baseline 38.9 s / 36 user (spin-team
  contention); rejected and replaced by `n_hit > 1` container fallback.
- Full16 tumor boundary (blocks 3+4, q=1+3) under the old multi-block standalone policy took
  383.79 s / 1627.49 user / 804.8 MiB (load 23.5→15.2); final container fallback took 327.56 s
  / 618.48 user / 771.7 MiB (load 25.3→13.3) with byte-identical output (`210a366a…`); old
  policy rejected.
- Standalone q=2–4 blocks use multiple NEON teams (8 threads for q=2, 6 for q=3) whose spin
  barriers inflate user CPU under shared-host load: demo q=2 start 189.41 s / 1206.95 user /
  571.0 MiB and mid 230.58 s / 1561.37 user / 560.3 MiB vs baseline 253.87 s / 407.46 user /
  1118.3 MiB; wall/RSS still improve but user is 3.0–3.8× baseline; tumor b4 q=3 187.21 s /
  910.09 user vs baseline 392.88 s / 648.02 user. Not changed in this wave to preserve Wave
  10D quiet-host team scheduling; documented as a load-sensitivity caveat.
- In-memory reference builder requires FASTA-recipe content chunks whose contig lengths sum to
  `logical_size`; FASTA with embedded whitespace/CRLF sequence bytes fails the check and falls
  back to `materialize_ref` temp FASTA (correct, less RSS saving); not rejected.
- Empty-range mid-block previously decoded one ONTZ block; changed to skip inner decode/rebuild
  while still validating the container (demo empty 1.74 s, clamp EOF-only 1.72 s).

Gates on final rebased build `2d1052a7…` (11,632,691 B, on Wave 12B `0ab177c`): `blood check`
ok; `blood lint` 0 findings (1 pre-existing advice); `blood test --timeout 120` **311/311**;
`selftest` 34/34; legacy conformance **50/50** (refreshed for `2d1052a7…`); `make lib-test` ok
(13 ctypes); Python **46/46**; `make linux` ok (`build/ontzip-linux` 12,008,032 B
`0f03ce1e…`). Measurements above were taken on the pre-rebase measurement build `e45d0ac2…`
(base `8e2f4d8`; Wave 12B rebase changes VCF4 paths, not the BAM range path); normal b0 was
re-verified byte-identical on the final build (93.04 s / 369.00 user / 204.5 MiB, load
10.3→9.1). Full conformance
matrix, red-team suites, and x86-64 Linux Actions runtime were not rerun in Wave 11B. Scratch
measurement helpers (`analyze_full16.py`, `bench_ranges.py`, `ontc_extract_container.py`) and
the temporary q probe test were left out of the repository; the main checkout and other
worktrees were untouched.

## Wave 12A — ONTC DNA-CM block codec for FASTA/DNA blocks (2027-01-01)

Base `origin/main` `6066931` (Wave 11B on Wave 12B `0ab177c` on Wave 11C `7c402ac` on Wave
11A/11D `8e2f4d8`; Blood v0.0.28). Archive/verify/extract measurements below were taken on
`7c402ac` + Wave 12A before Wave 12B/11B landed; the final tree after rebase was re-gated but
the combined 16-member archive was not re-created (Wave 12B VCF4 sizes and Wave 11B BAM range
decode are separate changes). Hypothesis H1 (frontier round 2): a context-mixing DNA model
(`dnacm3`, CM_MIX=3, CM_CAP=31) on 8 MiB FASTA blocks beats the prior best ONTC block codec
(LZMA) by ≥5% on DNA blocks, because direct/hashed k-mer contexts, a verified match model, and
logistic mixing capture local sequence statistics and repeats that LZMA's literal/match model
misses; it is worth integrating as an append-only block codec (`BLOCK_DNA_CM = 3`).

- **Prototype and block-level measurement.** `dnacm3` (pure C prototype, arithmetic coder,
  RLE non-ACGT mask) was run on the 28 baseline LZMA blocks (blocks 0–27 decoded from the
  16-member archive; raw 235,054,547 B, ACGT 234,089,323 bases, 99.589%): LZMA 53,490,329 B →
  DNA-CM 50,827,639 B = **−2,662,690 B (−4.9779%)**, 1.828031 → 1.737034 bits/base (1.820525
  → 1.729901 bits/raw byte); per-block saving 0.99%–7.12%; all 28 prototype round-trips
  SHA-256 identical to the original blocks. The earlier H1 projection of −5.78% (3,091,297 B)
  was based on 2 blocks from a 16 MiB slice; the full 28-block measurement is −4.98%.
  A standalone C harness built from the integrated `src/ffi/dnacm.c` produced output
  byte-identical to the prototype on block 3 and summed 50,827,639 B over blocks 0–27.
- **Implementation.** `src/ffi/dnacm.c` is a self-contained integer port (no libm) with
  embedded stretch/squash tables generated from the prototype's `init_tables`; exports
  `corpus_dnacm_is_candidate`, `corpus_dnacm_compress`, `corpus_dnacm_decompress` through
  `package.blood` and `src/corpus/ffi.blood`. `src/corpus/archive.blood` adds
  `BLOCK_DNA_CM = 3`, `EncodeOpts.use_dna_cm`/`ChunkStore.use_dna_cm` (default true),
  `--no-dna-cm` (`src/corpus/cli.blood`), and `priv fn compress_block(raw, level, use_lzma,
  use_dna_cm)`: after Wave 11C's zstd-19/LZMA selection, a DNA candidate (64 B..256 MiB, no
  NUL bytes, ≥90% uppercase A/C/G/T) is compressed with DNA-CM and wins only if strictly
  smaller than the current best (including raw). `open_archive` accepts codec ≤
  `BLOCK_DNA_CM`. `src/corpus/extract.blood` factors block decode into
  `decode_block_payload` (same error strings for existing codecs; `block dna-cm failed`,
  `block crc mismatch`) and adds `ParChunks` parallel block prefetch for chunked raw/gzip/
  BGZF/FASTA members (`win_cap = clamp(threads, 1, 4)`), because the DNA-CM decoder is
  single-threaded and slower than zstd/LZMA. ONTZ container members and `corpus range` remain
  sequential via `load_block`.
- **Selection and skipped blocks.** Only blocks 0–27 are DNA-CM in the 16-member archive.
  Block 28 (mixed 4,303,428 B FASTA tail + 4,096,001 B BAM container, 52.0% ACGT, 16,364 NUL
  bytes, zstd 5,157,997 B) and block 55 (1.43% ACGT, 150,899 NULs, zstd 7,332,980 B) are not
  candidates and stay zstd with identical payloads. Non-DNA members and all blocks that do not
  select DNA-CM are unchanged from the Wave 11C writer. `corpus create --no-dna-cm` on
  `chr20.fna` yields 8 blocks all LZMA (`blocks_comp` 14,309,094 B; archive 14,324,590 B on the
  final build).
- **Diagnostics on a 3-member FASTA archive** (`chr20.fna`, `demo.fasta`,
  `tb_nc000962.3.fasta`; `--threads 12`, pre-rebase build): 51,878,949 B, 29 blocks all codec 3,
  `blocks_comp` 51,822,770 B (raw 239,357,975 B), create 107.41 s real / 520.84 s user / 2.73 s
  sys, max RSS 4,586,389,504 B under load ~13–27; `corpus verify --threads 12` OK 3/3 in
  53.6 s; `corpus extract ... demo.fasta` (238,627,688 B, sha256 `50c15bd3…` = source) 37.75 s
  / 129.32 s user / 0.37 s sys / max RSS 1,465,483,264 B at `--threads 12` vs 112.66 s /
  112.31 s user / 0.14 s sys / max RSS 389,038,080 B at `--threads 1` (2.12 MB/s output).
  Single-thread DNA-CM decode is the cost (~2.1 MB/s output, ~380 MB state per worker); the
  4-block prefetch window gives ~3× extraction throughput at ~1.47 GB RSS.
- **Compatibility check.** The Wave 11A binary (`86315f12…`, pre-Wave-12A) rejects archives
  containing DNA-CM blocks at open with `corpus: invalid: bad block table entry`, exit 1, no
  partial output (checked on the 3-member archive and the full 16-member archive). New readers
  read v1/v2 archives with codecs 0–3.
- **Trade-offs / negative notes.** Keeping the full 2^23-state model (~380 MB per worker) was
  required to match the verified prototype byte for byte; shrinking tables was rejected. DNA-CM
  is not applied to ONTZ containers or mixed blocks (block 28's 4.3 MB FASTA tail stays zstd
  with the BAM container), and blocks are independent (no cross-block model state), preserving
  block random access. `--no-dna-cm` is separate from `--no-lzma`. `corpus create --threads 12`
  peak RSS is higher than the LZMA-only writer because up to 8 block workers each hold a
  DNA-CM encoder state; `corpus extract` caps in-flight decoded blocks at 4.
- **Tests.** `tests/corpus_tests.blood` adds "corpus dna-cm block codec kat mask corruption and
  opt-out" (fixed-seed KATs: 4096-base seed 424242 → 1040 B sha256 `2aca0b67…`; mixed mask
  3000 B → 355 B sha256 `3171d3da…`; malformed FFI payloads; NUL/small-cap rejects; archive
  roundtrip + range + verify + payload bit-flip and header corruption clean failures +
  `use_dna_cm: false` opt-out). All 26 `EncodeOpts` literals set `use_dna_cm` (23 true; `false` for the two
  opts in the LZMA-selection test and the opt-out archive in the new test); crafted
  unknown-codec OOB tests use codec byte 4. `blood test --timeout 120` **312/312** (310 + 1 Wave 11B +
  1 new Wave 12A).

- **Full 16-member archive and verification (archive measured on `7c402ac` + Wave 12A, pre-rebase build `bd28cd7b…`; final tree gates below on `999bfd1d…`).** Final archive
  **1,585,502,696 B** sha256
  `19d4e2851d13ccd34d5f6c6b608aca105e5f2a21d8f1ecbe0ac9bc1dc676f009` (16 members, 3 refs,
  174,357 chunks, 212 blocks: 154 raw, 30 zstd, 0 LZMA, 28 DNA-CM) vs Wave 11B baseline
  **1,588,552,216 B** `41e44ef4…` = **−3,049,520 B (−0.1920%)** and vs Wave 11C
  **1,588,165,398 B** `ad907ab8…` = **−2,662,702 B (−0.1677%)**; `blocks_comp` 1,584,969,166
  (baseline −3,049,628 = DNA-CM −2,662,690 + Wave 11C probe fix −386,938), metadata raw
  1,958,086 / comp 533,434 (baseline 533,326; Wave 11C 533,446). Member records, refs, chunk
  table, and metadata raw length are identical to baseline except block-table fields; all 156
  blocks unchanged by Wave 11C are payload-identical, and the 28 raw→zstd blocks decompress to
  the baseline raw bytes. Create: **1,190.17 s real / 4,030.19 s user / 9.59 s sys, max RSS
  4,605,132,800 B** at load 14.09→13.50 (Wave 11C create 1,362.63 s / 4,084.39 s user / 10.19 s
  sys / 4,116,758,528 B at load ~31; Wave 11B baseline 1,669.08 s / 3,636.85 s user / 13.15 s
  sys / 3,934,584,832 B). Verify (`corpus verify --threads 12`): **OK 16/16** (all member SHA-256 values match), 1,171.79 s real / 3,343.34 s user /
  7.21 s sys, max RSS 3,760,013,312 B at load 3.27→2.11.
  Extract from the final archive: `demo.fasta` (238,627,688 B, sha256 `50c15bd3…`) 35.99 s
  real / 115.34 s user / 0.36 s sys / 1,470,152,704 B RSS at `--threads 12` (6.63 MB/s) vs
  100.07 s / 99.43 s user / 0.20 s sys / 393,543,680 B RSS at `--threads 1` (2.38 MB/s, 2.78×);
  `chr20.fna` (65,518,244 B, sha256 `0ff3eab7…`) 8.19 s / 29.19 s user / 0.12 s sys /
  1,466,548,224 B RSS at `--threads 12` (8.00 MB/s) vs 25.94 s / 25.74 s user / 0.07 s sys /
  393,461,760 B RSS at `--threads 1` (2.52 MB/s, 3.17×); all rc 0 and SHA-256 equal to source.
  Old reader `86315f12…` on the final archive: `corpus info` and `corpus verify --threads 12`
  exit 1 `corpus: invalid: bad block table entry`.
- **Gates (final tree `6066931` + Wave 12A, `999bfd1d…`):** `blood check` ok; `blood lint` 0
  findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`);
  `blood test --timeout 120` **312/312**; `blood build -o build/ontzip` →
  **11,666,019 B** sha256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`;
  `./build/ontzip selftest` 34/34; `python3 tools/legacy_conformance.py --bin build/ontzip`
  50/50 (16 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}` refreshed for
  `999bfd1d…`); Python **46/46**; `make lib` / `make lib-test` ok (15 exported symbols, C smoke
  against both libraries, 13 ctypes tests; `build/libontzip.dylib` 10,202,860 B `d540b3c6…`,
  `build/libontzip.a` 14,992,040 B `6c2ec5b6…`); `make linux` ok (`build/ontzip-linux`
  **12,048,096 B** static x86-64 ELF sha256
  `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`). Full conformance
  matrix, red-team refresh, and x86-64 Linux runtime verification were not re-run for Wave 12A
  (Wave 10 H2h / Wave 11A results remain the reference for those; the new archive was verified
  with `corpus verify` above).

## Wave 11+12 H2i — final verification on main `6d85ab1` (2027-01-01)

Final Wave 11+12 verification pass on `origin/main` `6d85ab1` (Wave 12A ONTC DNA-CM block
codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8` / Wave 10
H2h `3ecd996`; Blood v0.0.28). No product code changed in H2i (`src/`, `lib/`, `include/`,
`package.blood`, `Makefile` untouched); only docs, conformance/legacy fixtures, red-team
harness probes/results, and the Linux workflow pin changed. `build/ontzip` **11,666,019 B**
sha256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`;
`build/ontzip-linux` **12,048,096 B** static x86-64 ELF sha256
`cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok, `blood
lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`),
`blood test --timeout 120` **312/312**, `selftest` 34/34, legacy conformance **50/50** (16
legacy, 34 current; refreshed for `999bfd1d…`), `make lib-test` 13/13 (`build/libontzip.dylib`
10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`, 15 exported symbols,
C smoke against both libraries, 13 ctypes tests), Python **46/46**, `make linux` ok.

- **Full conformance matrix** fresh on `999bfd1d…` (5 balanced queues, `tools/conformance.py
  --wave2 --timeout 21600`): Full conformance matrix fresh on `999bfd1d…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T05:44:21Z–07:36:30Z, merged 07:36:57Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped (explicit `--experiment` selection of the 70 runnable experiments; the 31 non-runnable discovery entries H2h listed as skipped are not part of this run), **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=999bfd1d…`; all 129 H2h entries present with identical decoded SHA-256 and only the 9 VCF4 size changes (3 experiments × GIAB/SUP/Tier1) plus 6 added `integrated-cli-bam2-1t`/`integrated-cli-bam2-ref-1t` entries (3 bam corpora each; +102 edge checks, +6 extra checks); see `docs/conformance/README.md` and `docs/conformance/results.json`.
- **Red-team suites** fresh on `999bfd1d…` (2027-01-01T06:10:13Z–06:26:18Z, 965 s):
  `serious_total=0` — corrupt 16 codecs / 28,616 cases (28,566 `clean_fail`, 50
  `accepted_invalid` bam2); fuzz 21 targets / 1,856 cases (1,280 file + 576 payload); stream
  22/22; cross_version 47/47 (21 legacy); platform **38/38** (35 + new `ontc_dna_cm`,
  `vcf4_side_streams`, `ontc_bam_range`); audit **46 probes**, 43 ok / 3 info / 0 defects
  (43 + new `help_no_dna_cm`, `dna_cm_opt_out`, `corpus_range_overflow`); see
  `docs/REDTEAM_WAVE4.md` §13.14.
- **Combined 16-member ONTC archive on the final tree** (`experiments/ontc-v3/manifest.tsv`,
  `--threads 12`): **1,583,848,593 B** sha256
  `90715720e24c6bc036662fd60197c5bf6e7963d46b719add320da00a62ef4444` (16 members, 3 refs,
  174,194 chunks, 212 blocks: 153 raw, 31 zstd, 0 LZMA, 28 DNA-CM; create 1,393.82 s real /
  4,313.63 s user / 17.50 s sys, max RSS 4,540,497,920 B at load 5.52→15.62). Delta vs Wave
  12A archive 1,585,502,696 B `19d4e285…` = −1,654,103 B (−0.1043%) (VCF4 members
  −1,647,269 B; metadata −815 raw / −399 comp; block re-chunking −6,435 B). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **2,362.71 s real / 5,452.64 s user / 14.91 s sys, max RSS 2,366,062,592 B** (06:07:41Z→06:47:04Z, load 15.62→26.92).
  Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 41.08 s real / 132.69 user / 0.75 sys / 1,463,517,184 B RSS at `--threads 12` (load 21.79→22.59) and 113.41 s / 113.08 / 0.25 / 394,100,736 B at `--threads 1` (load 22.59→11.15); `chr20.fna` (65,518,244 B) 11.31 s / 35.36 / 0.48 / 1,466,499,072 B at 12T (load 11.15→11.70) and 29.57 s / 29.43 / 0.09 / 393,428,992 B at 1T (load 11.70→10.78); SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12 cases, load 10-24): all 12 byte-exact vs the original source file slice (4×64 KiB main ranges + 0+100 + 50,000,000+131072 + tail clamps 868 / 38,211 / 48,955 B + empty range 0 B `e3b0c442…` + 0+100); 0.17-1.43 s each, max RSS 57.5-346.8 MB. Full extracts streamed to SHA-256 for all 4 routed members match the source (`giab_hg001_happy.vcf.gz` 11.22 s / 359.6 MB RSS, `hg002_sup_wf_sv.vcf.gz` 4.53 s / 816.9 MB, `hg002_sv_tier1_v0.6.vcf.gz` 5.16 s / 305.9 MB, `chrom_acc_pba15156_pileup_A0.bed.gz` 8.96 s / 355.6 MB at `--threads 12`, load 6.75→7.58); full extracts of the 3 BAM members streamed to SHA-256 = source (`demo.bam` 271.30 s / 430.96 user / 1,257,865,216 B RSS, `demo_normal.bam` 233.47 s / 418.88 / 714,129,408 B, `demo_tumor.bam` 329.74 s / 623.29 / 918,110,208 B at `--threads 12`, load 7.58→2.39). BAM partial ranges (Wave 11B path) on the final archive: demo b3 211.76 s / 478.56 user / 770,293,760 B RSS (load 11.27→16.34); normal b0 227.71 s / 760.42 user / 476,299,264 B (load 16.34→15.54); tumor b3 412.72 s / 1,193.81 user / 690,667,520 B (load 15.54→43.91); demo boundary (blocks 0+1) 506.88 s / 752.93 user / 832,028,672 B (load 43.91→37.96); normal boundary 380.99 s / 686.42 user / 775,536,640 B (load 24.87→27.94); tumor boundary 395.94 s / 648.05 user / 1,145,143,296 B (load 27.94→11.09); demo empty 103.44 s / 103.14 user / 679,133,184 B (load 11.09→6.75); demo clamp 102.81 s / 102.56 user / 746,274,816 B (load 6.75→6.75). All 8 outputs byte-identical to the original `corpora/wave2/*.bam` slices (SHA-256 `1017f9a6…`, `941893a3…`, `f76bc4bc…`, `db391fa6…`, `ff5a79ec…`, `210a366a…`, `e3b0c442…`, `41f45e0c…`); bad requests (non-numeric offset/length, negative, missing member, 2^63 with len 0) fail cleanly rc=1-2. Note: the empty/clamp ranges take ~103 s single-thread CPU because `extract_range_ontz_bgzf` materializes the in-memory BAM reference from the ONTC ref member (`demo.fasta` 238 MB / `chr20.fna` 65 MB), which on the final tree are DNA-CM blocks (single-thread DNA-CM decode ~2.4 MB/s: 113.4 s for demo.fasta, 29.6 s for chr20.fna; LZMA in Wave 11B decoded in ~1.7 s). The range slice itself decodes only the overlapping BAM2 blocks; outputs are byte-exact. Wave 11B landing numbers were 86-330 s per range at load 4-26; H2i times are higher because of load 11-44 plus the DNA-CM ref decode. Old readers `bf2b6537…` / `86315f12…` / `4afd26f9…` / `2d1052a7…`
  reject the archive cleanly (`corpus: invalid: bad block table entry`).
- **VCF4 re-measured on the final build** (`enc --codec vcf --threads 4`, 32 MiB blocks):
  GIAB **20,599,877 B** `47738bb6…` (enc 5.54 s / 373.5 MB RSS; dec 3.46 s / 186.5 MB),
  SUP **19,668,485 B** `26cb077f…` (enc 79.07 s / 1,431.8 MB; dec 0.62 s / 561.7 MB), Tier1
  **9,795,367 B** `486b74d6…` (enc 30.98 s / 731.6 MB; dec 0.55 s / 269.7 MB); decoded
  SHA-256 equals source for all three (`de5edef1…`, `787c06c9…`, `acb72e39…`). Matches the
  Wave 12B landing sizes and container hashes.
- **`--no-dna-cm` opt-out** on `chr20.fna` (final build): 14,324,590 B sha256
  `51045106b8e05fdfb36ebeeb949899fbd3296afcdf9aae08aeb2aa5ae488ddf3`, 8 blocks all LZMA
  (0 DNA-CM); create 19.44 s / 1,263.4 MB RSS; verify OK 1 member; extract SHA-256 = source.
- **x86-64 Linux runtime verification:** GitHub Actions `ubuntu-latest` run **53097702144**
  (2027-01-01, head `dba7c88`): asset sha256 `cc915742…` OK, static stripped x86-64 ELF,
  selftest 34/34, corpus selftest OK, legacy conformance 50/50 (16 legacy, 34 current), 9
  byte-exact round-trips (signal-scm3, fastq, fastq-nn, vcf, bed, pod5, bam --ref, bam2
  --ref, signal-fst2). `.github/workflows/linux-verify.yml` sha256 pin updated to
  `cc915742…` in commit `dba7c88`; `linux-verify-20261230` asset replaced (12,048,096 B).
- **New red-team probes (harness only).** `ontc_dna_cm` (platform): 3 DNA-CM blocks on
  synthetic ACGT; valid roundtrip/range; `--no-dna-cm` stores 3 zstd blocks; 131 crafted
  payload/header/block-table mutations → `clean_fail=123 accepted_valid=8`, 0 serious.
  `vcf4_side_streams` (platform): per-block method 2 (`block_method2=2`, raw 64,000 / comp
  914) and global side table method 4 (`FLAG_GLOBAL_SIDES`, `gside_method2=2`, raw 89,600 /
  comp 1,202, `side_method4=12`); 312 crafted side-stream/container mutations → `clean_fail=186
  accepted_valid=126`, 0 serious. `ontc_bam_range` (platform): BAM2/BAM ONTC members with
  `ref` + `ontz+recipe`; valid ranges byte-exact; 19 bad requests clean fail; 66 crafted
  archive mutations → `clean_fail=55 accepted_valid=31`, 0 serious. Audit: `help_no_dna_cm`
  (info), `dna_cm_opt_out` (ok; on `dna_cm=1` 16,717 B vs off `zstd=1` 16,828 B),
  `corpus_range_overflow` (info; pre-existing u64 overflow trap in `src/corpus/cli.blood:220`).
- **Harness probe updates forced by Wave 12A:** `ontc_cram_recipe` OOB `block_codec` mutation
  changed from `\x03` (now valid DNA-CM) to `\x04`; `ontc_stream_range` `codec3` mutation
  changed to invalid codec `4` (`codec4`). First H2i red-team pass flagged the stale codec-3
  expectation (`oob:block_codec:info unexpected_accept`); after the update both probes pass
  (`oob_clean_fail=74/74`; `crafted=89 clean_fail=79 accepted_valid=10`, identical to Wave
  11A).
- **Observations (not fixed in H2i, verification-only pass):** pre-existing `corpus range`
  CLI offset+length u64 overflow trap (`src/corpus/cli.blood:220`; reproduced identically on
  Wave 10 H2h, Wave 11A, Wave 11B, Wave 12B); top-level `--help` omits `--no-dna-cm` and
  `--no-lzma` (both listed in `corpus` usage and documented in docs/USAGE.md +
  docs/PLATFORM.md); `docs/RELEASE_NOTES_v1.0.1.md` describes this H2i-verified v1.0.1
  candidate (`main` `8e58609`; consolidated v1.0.1 history in CHANGELOG.md).
- **`docs/QUICKSTART.md` walkthrough** re-run end-to-end on `999bfd1d…`: **67/67 commands pass** (failures=0, 88.5 s; every size and SHA-256 matched the captured outputs; the `info` example now runs on `/tmp/ontz-qs/signal.ontz`; Python 46/46 tests).

## Wave 14A — FQZ10 SME batch-16 quality MLP path (2027-01-01)

Hypothesis (frontier round 3 H1, PASS): the FQZ10 quality MLP is dominated by small int8
GEMMs that can be batched 16 positions per stream on Apple SME (`smopa`/`smad`), cutting
per-position MLP cost enough to more than pay for extra stream/range-coder overhead. H3
(seq multi-stream SMix2) was killed and seq stays single-stream.

Implementation landed in `src/ffi/fqz9_qual.c`: SME kernels/repack (`sme_repack_rows`,
`sme_lane_load`, batch-16 worker with per-worker `SmePack` scratch, row-88 fused FMA tail),
runtime CPU gate (`hw.optional.arm.FEAT_SME` macOS / `HWCAP2_SME` Linux, `__aarch64__`
guarded with x86-64 stub), model eligibility (2x192 MLP, Dpad 4..640 multiple of 4), stream
policy (T = 16 x min(12, 2 x clamp(threads,1,16)) capped to floor(n/16)x16 and 255, min 64,
SME gate >=262,144 bases / >=64 reads), deterministic LPT assignment for T>16, decode T
parser raised to 1..255 with SME batch for T>=64 or forced T, canonical NEON/scalar fallback,
and env hooks `ONTZIP_SME=0` / `ONTZIP_SME_T=N` (16..255). `NN_MAX_THREADS` 4 -> 16.

Measured results (measurement build `9fc32514...`, pre-rebase; final build `6e616b39...` after rebase onto `8a3ae9e` reproduced the containers byte-identically; detailed table in `docs/BENCHMARKS.md` §Wave 14A):
- gm24631 full: T=128 enc 43.71 s / 158.85 user / 76,418,655 B (+1,548 B) vs old 137.07 s /
  394.80 user / 76,417,107 B = 3.19x wall, 2.49x CPU; dec 44.87 s / 157.34 user vs 124.14 s /
  415.73 user = 2.77x wall, 2.64x CPU. T=192 (--threads 6): 42.00 s / 158.04 user enc, 44.51 s
  / 165.27 user dec, 76,419,465 B (+2,358 B); no consistent wall gain under host load, so
  default stays T=128.
- zymo: 155,010,632 B `548bb553...` (+1,559 B), enc 77.74 s / 346.57 user, dec 91.35 s /
  366.74 user, decoded SHA = raw. 16S: 270,171,281 B `dc859bd0...` (+1,560 B), enc 144.51 s /
  612.43 user, dec 160.27 s / 628.33 user, decoded SHA = raw.
- Byte-exactness: T<=16 SME output byte-identical to canonical (gm200 T=16 5,033,759 B
  `9e634c9f...`); old containers decode on new build; T>16 containers decode with
  `ONTZIP_SME=0` NEON fallback; old binary decodes T<=16 and rejects T>16 cleanly; v2 gm200
  byte-identical old vs new.
- Failed/rejected: H3 seq multi-stream SMix2 killed (kept seq single-stream); T=192 default
  rejected because the wall gain was not reproducible under load and it costs +810 B over
  T=128; non-SME path unchanged (no SME on x86-64, stub).

## Wave 14B — BAMZ v6 default block size + SME batch worker policy (2027-01-01)

Base `origin/main` `3e25cad` (Wave 14A FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e`
on Wave 13C `b87af1e` on H2i-verified `8e58609`; Blood v0.0.28). Hypothesis H2 (frontier round 3): the BAMZ v6 SME decode path batches up to 16
block columns per worker and each batch step runs one full 16-lane SMOPA pass regardless of how
many columns are active, so the historical 32 MiB default (12 blocks on `demo_tumor.bam`,
`nw = 2` workers × 6 columns = 37.5% lane use) spends most SMOPA lanes on padding. Smaller
blocks raise the block count so workers fill 15–16 lanes per batch (6 MiB → 62 blocks over 4
workers), cutting SMOPA work per token at a small container-size cost. Follow-up worker-policy
hypothesis: `nw = clamp(ceil(nblocks / 16), 2, nt)` keeps each worker's batch full instead of
Wave 9B's `nt` workers above 16 blocks (which multiplies SMOPA passes), saving CPU at 4T/12T
without hurting wall time.

- **Implementation.** `src/bam/v2.blood`: `DEFAULT_BAM2_BLOCK = 6_291_456` and
  `effective_block_size(requested, explicit)` (explicit `--block-size` values are honored
  verbatim; only the generic unset 8 MiB request maps to the 6 MiB default);
  `encode_prefixed` and `bench_bytes` take/resolve the explicit flag. `src/platform/api.blood`:
  `bam2_explicit = opts.block_size != 0 || opts.profile != PROFILE_NONE` (so `--profile
  max`/`archive` keep their explicit 32 MiB plan, while profile-none CLI calls default to
  6 MiB); the encode report reports the effective BAMZ v6 block size. `src/io.blood`:
  `cmd_enc` passes `opts.block_size = 0` when `--block-size` is unset (explicit `--block-size
  8M` stays 8 MiB instead of being mapped to 32 MiB); the fastq-cons 64 MiB special case is
  unchanged. `src/platform/bench_stream.blood`: BAMZ v6 bench uses `cfg.block_size_set` and
  reports the effective BAMZ v6 block size. `src/corpus/archive.blood`: ONTC BAM2 members pass
  `block_size: 0` when the manifest has no `--codec-block-size` (so they follow the 6 MiB
  default; explicit codec block sizes are unchanged). `src/ffi/bamz2.c`: SME batch worker
  count `nw = clamp(ceil(nblocks / 16), 2, nt)` (replaces `nt` workers above 16 blocks and the
  2-worker cap at ≤16 blocks; non-SME path and output bytes unchanged). `python/ontzip/_report.py`:
  lib-backend synthesized encode report uses `block_size = 6_291_456` for `bam2` (matches CLI
  report; existing Python lib parity test covers `bam2`). BAM v1 (`--codec bam`), VCF4, BEDZ
  and all other codec defaults are unchanged. No ONTZ container, payload magic/version, B4
  framing, model, codec ID, or decoder acceptance rule changes.

- **Commands.** Measurements use `/usr/bin/time -l` on the final tree's `build/ontzip`
  (rebuilt after the rebase onto `3e25cad`; final `build/ontzip` sha256 `846289b7…`,
  11,699,123 B; measurement runs used the pre-final-fix build `0698ea3b…` on `8a3ae9e`, whose
  BAMZ v6 encode/decode paths are identical; the rebased final `846289b7…` reproduces the
  measured 2-block slice container sha `8fb8629d…` and the ONTC BAM2 member content bytes
  30,208,111 / 41,653,647 / 91,593,234 B) with the corpus files under `corpora/wave2/` and
  `--ref chr20.fna` (tumor, normal) or `--ref demo.fasta` (demo):
  ```
  /usr/bin/time -l ./build/ontzip enc --codec bam2 --ref <ref> --threads <4|12> [--block-size <bs>] <bam> <out.ontz>
  /usr/bin/time -l ./build/ontzip dec --ref <ref> --threads <4|12> <out.ontz> -   # streamed into SHA-256
  ./build/ontzip info --json <out.ontz>
  ```
  Every decoded stream was hashed in memory (no decompressed file written); every config's
  decoded SHA-256 matches the raw BAM (`demo_tumor.bam` `a1258890…`, `demo_normal.bam`
  `656f95f8…`, `demo.bam` `cdb6ed56…`). Encodes are deterministic across thread counts: each
  block size's 4T and 12T encodes produced byte-identical containers (same sha256).

- **Tumor block-size sweep (new default/policy, 4T and 12T; `demo_tumor.bam`, raw
  382,070,490 B, decoded SHA-256 `a1258890…` for every row).**



| Block size | Blocks | Container bytes | Δ vs 32 MiB | 4T enc real / user (s) | 12T enc real / user (s) | 4T dec real / user (s) | 4T MB/s | 4T instr / cycles (T) | 12T dec real / user (s) | 12T MB/s | 12T instr / cycles (T) | Load (4T dec / 12T dec start) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 32M | 12 | 91,470,017 | +0 (+0.0000%) | 161.40 / 527.67 | 85.34 / 788.90 | 338.38 / 665.75 | 1.129 | 4.956 / 2.087 | 321.91 / 625.38 | 1.187 | 4.956 / 2.006 | 14.2 / 9.9 |
| 16M | 23 | 91,506,401 | +36,384 (+0.0398%) | 142.09 / 518.01 | 84.85 / 752.86 | 273.91 / 475.41 | 1.395 | 3.969 / 1.546 | — | — | — | 6.0 / — |
| 12M | 31 | 91,525,134 | +55,117 (+0.0603%) | 135.97 / 505.02 | 87.27 / 755.21 | 264.80 / 515.31 | 1.443 | 3.754 / 1.648 | — | — | — | 19.5 / — |
| 8M | 46 | 91,559,179 | +89,162 (+0.0975%) | 136.52 / 516.11 | 81.69 / 772.69 | 198.46 / 578.01 | 1.925 | 3.743 / 1.775 | — | — | — | 9.2 / — |
| 6M | 62 | 91,593,234 | +123,217 (+0.1347%) | 134.64 / 515.15 | 86.46 / 791.94 | 164.81 / 590.50 | 2.318 | 3.758 / 1.786 | 135.07 / 524.70 | 2.829 | 3.758 / 1.637 | 7.6 / 4.0 |
| 4M | 92 | 91,643,134 | +173,117 (+0.1893%) | 132.87 / 513.76 | 78.83 / 795.90 | 178.47 / 634.43 | 2.141 | 3.984 / 1.896 | 121.31 / 626.85 | 3.150 | 3.749 / 1.882 | 9.6 / 4.7 |


- **Worker-policy A/B (old binary `build/ontzip-baseline` = `999bfd1d…` on the same
  containers).**



| Corpus | Block size | Threads | New policy nw | New dec real / user (s) | Old policy nw | Old dec real / user (s) | New wall vs old | New vs old instr / cycles (T) | Old decoded SHA match |
|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| tumor | 12M | 4T | 2 | 264.80 / 515.31 | 4 | 188.54 / 713.16 | 0.71× | 3.754 / 1.648 vs 4.455 / 2.183 | True |
| tumor | 6M | 4T | 4 | 164.81 / 590.50 | 4 | 140.95 / 524.54 | 0.86× | 3.758 / 1.786 vs 3.759 / 1.608 | True |
| tumor | 6M | 12T | 4 | 135.07 / 524.70 | 12 | 172.81 / 1676.01 | 1.28× | 3.758 / 1.637 vs 5.183 / 5.507 | True |
| tumor | 4M | 12T | 6 | 121.31 / 626.85 | 12 | 140.00 / 1208.01 | 1.15× | 3.749 / 1.882 vs 4.451 / 3.910 | True |
| normal | 6M | 12T | 2 | 86.08 / 169.71 | 12 | 142.66 / 1572.94 | 1.66× | 1.672 / 0.605 vs 3.181 / 5.267 | True |
| demo | 6M | 12T | 2 | 68.32 / 131.50 | 12 | 123.06 / 1349.55 | 1.80× | 1.220 / 0.459 vs 2.509 / 4.517 | True |


Old-policy 12T 12M was worse still: 283.58 s / 3,124.38 user / 6.740 T instructions / 10.502 T cycles
(12 workers, 2–3 columns each), versus new-policy 12M 4T `nw = 2` 264.80 s / 515.31 user /
3.754 T / 1.648 T (the new policy uses `nw = 2` at both 4T and 12T for 31 blocks). The 6M 4T
row is a control (both policies use `nw = 4`): instructions match to 0.03% (3.758 vs 3.759 T);
the wall/user difference is host load (load 7.6 vs 3.7 at start). Normal and demo 6M 12T show
the same old-policy cost: normal 142.66 s / 1,572.94 user / 3.181 T instructions / 5.267 T cycles
vs new 86.08 s / 169.71 user / 1.672 T / 0.605 T (1.66× wall, 9.27× less user, 1.90× fewer
instructions, 8.71× fewer cycles); demo 123.06 s / 1,349.55 user / 2.509 T / 4.517 T vs new
68.32 s / 131.50 user / 1.220 T / 0.459 T (1.80× wall, 10.26× less user, 2.06× fewer
instructions, 9.84× fewer cycles). Host load was 3–28 during these runs; user CPU,
instructions, and cycles are the load-robust comparisons.

- **Normal and demo measurements (4T and 12T, 32 MiB baseline vs 6 MiB default).** 

| Corpus | Block size | Blocks | Container bytes | Δ vs 32 MiB | 4T enc real / user (s) | 12T enc real / user (s) | 4T dec real / user (s) | 4T MB/s | 12T dec real / user (s) | 12T MB/s | Decoded SHA-256 |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| normal | 32M | 5 | 41,563,780 | +0 (+0.0000%) | 83.07 / 214.63 | 59.94 / 238.36 | 210.15 / 397.59 | 0.778 | 211.42 / 399.86 | 0.773 | `656f95f8b735…` |
| normal | 6M | 27 | 41,653,647 | +89,867 (+0.2162%) | 59.86 / 220.49 | 36.61 / 347.89 | 85.89 / 169.41 | 1.904 | 86.08 / 169.71 | 1.899 | `656f95f8b735…` |
| demo | 32M | 4 | 30,126,526 | +0 (+0.0000%) | 55.89 / 175.38 | 55.47 / 175.99 | 188.88 / 369.56 | 0.680 | 166.41 / 324.15 | 0.772 | `cdb6ed56e3f7…` |
| demo | 6M | 21 | 30,208,111 | +81,585 (+0.2708%) | 51.71 / 184.43 | 42.90 / 275.57 | 68.39 / 131.65 | 1.879 | 68.32 / 131.50 | 1.881 | `cdb6ed56e3f7…` |


- **Default-path and no-ref checks.** 

| Corpus | Path | Blocks | Container bytes | Header block size | Container SHA-256 | Equals explicit 6M? |
|---|---|---:|---:|---:|---|---|
| tumor | default (no `--block-size`) | 62 | 91,593,234 | 6,291,456 | `dbe4c1b1128daaa4…` | True |
| normal | default (no `--block-size`) | 27 | 41,653,647 | 6,291,456 | `ae0403d006b7726a…` | True |
| demo | default (no `--block-size`) | 21 | 30,208,111 | 6,291,456 | `944a257ab6c45b5b…` | True |
| tumor | default `--no-ref` | 62 | 100,962,058 | 6,291,456 | `7bb185b36485703a…` | — |
| normal | default `--no-ref` | 27 | 46,273,359 | 6,291,456 | `806fcadee96dfc91…` | — |
| demo | default `--no-ref` | 21 | 32,795,805 | 6,291,456 | `384b21c688d0e77d…` | — |

No-ref default decode (`tumor_default_noref.ontz`, 12T): 149.02 s / 569.01 s user, decoded 382,070,490 B SHA-256 `a12588907687…` match=True.


- **Compatibility / byte-exactness.** Old binary `build/ontzip-baseline` (`999bfd1d…`) decoded every new 6 MiB container byte-exactly: tumor 12M 4T (188.54 s, decoded SHA match); tumor 6M 4T (140.95 s, decoded SHA match); tumor 6M 12T (172.81 s, decoded SHA match); tumor 4M 12T (140.00 s, decoded SHA match); normal 6M 12T (142.66 s, decoded SHA match); demo 6M 12T (123.06 s, decoded SHA match); plus the new default `sample.bam2.ontz` (`4af67696…`, 6,291,456 header) -> raw sample BAM `606ca21c…`. The new binary decoded every historical 32 MiB container byte-exactly: tumor 32M 4T (338.38 s, decoded SHA match); tumor 32M 12T (321.91 s, decoded SHA match); normal 32M 4T (210.15 s, decoded SHA match); normal 32M 12T (211.42 s, decoded SHA match); demo 32M 4T (188.88 s, decoded SHA match); demo 32M 12T (166.41 s, decoded SHA match). Explicit `--block-size 32M` on the new build reproduces the pre-Wave-14B containers byte-for-byte (tumor `edb4dbbc…` 91,470,017 B, normal `662cc3ed…` 41,563,780 B, demo `5e95373f…` 30,126,526 B; `sample.bam2.ontz` `e1cd24d3…`).

- **ONTC archive delta.** 16-member ONTC archive created on the rebased final build `846289b7…` from `experiments/ontc-v3/manifest.tsv` (sha256 `c62a6d49…`, `corpus create ... --threads 12`): **1,584,145,154 B** sha256 `d3d94ace3c9eea359dabf966dde0be81394705db385debe96ab174220523455d`, 16 members, 3 refs, 174,436 chunks (+242), 212 blocks; `unique_bytes` 1,772,531,122 B, `dedup_saved` 64,764,439 B, `blocks_raw` 1,772,531,122 B, `blocks_comp` 1,583,611,558 B, metadata raw 1,958,481 / comp 533,500 B; create **821.18 s real / 3,404.49 s user / 24.11 s sys, max RSS 4,720,197,632 B**. Delta vs H2i archive 1,583,848,593 B sha256 `90715720…` = **+296,561 B (+0.0187%)**: BAM2 member content +294,669 B (demo +81,585 / normal +89,867 / tumor +123,217), zymo FQZ10 member content +2,347 B raw (155,011,420 B at Wave 14A T=192 vs 155,009,073 B old; +1,427 B compressed, 920 B zstd savings), metadata comp +465 B (raw +1,210 B for 242 extra chunks; blocks_comp +296,096 B). `corpus info` (new build) rc=0, 16 members; old reader `999bfd1d…` `corpus info` rc=0 and `corpus extract demo.bam` rc=0, output 69,977,139 B sha256 `c48afe5d…` = source (224.93 s real / 1,447.44 user / 4.49 sys / 1,258,668,032 B RSS at `--threads 12`). Full `corpus verify` was not re-run for Wave 14B.

- **Rejected / not landed.** 4 MiB (`4M`): faster 12T tumor decode (121.31 s vs 135.07 s at nw=6) but slower 4T (178.47 s vs 164.81 s) and larger (+173,117 B / +0.1893% vs +123,217 B / +0.1347%); not defaulted. 8M/12M/16M: slower 4T decode (198.46 / 264.80 / 273.91 s) and/or larger blocks; 32M kept only as explicit `--block-size 32M`/`--profile max`/`archive` (2.05× slower 4T decode than 6M). Old SME worker policy (`nw = nt` above 16 blocks): pathological at 12T (tumor 6M 172.81 s / 1,676.01 user / 5.183 T instructions / 5.507 T cycles vs new nw=4 135.07 s / 524.70 user / 3.758 T / 1.637 T; tumor 12M 283.58 s / 3,124.38 user / 6.740 T / 10.502 T; normal 6M 142.66 s / 1,572.94 user / 3.181 T / 5.267 T vs new 86.08 s / 169.71 user / 1.672 T / 0.605 T; demo 6M 123.06 s / 1,349.55 user / 2.509 T / 4.517 T vs new 68.32 s / 131.50 user / 1.220 T / 0.459 T). At 4T the 12M row shows a wall trade-off (old nw=4 188.54 s at load 5.4 vs new nw=2 264.80 s at load 19.5) but new policy uses less user CPU (515.31 vs 713.16 s), 15.7% fewer instructions (3.754 vs 4.455 T) and 24.5% fewer cycles (1.648 vs 2.183 T); the 6M 4T control (same nw=4 both policies) matches instructions within 0.03% (3.758 vs 3.759 T) and differs in wall only with host load (164.81 vs 140.95 s at load 7.6 vs 3.7).

- **Tests and gates.** `tests/bam_tests.blood` adds "bamz v6 default block size and explicit override" (default header 6,291,456 B; 1T/4T byte-identical default container; explicit `--block-size 8M` header 8,388,608 B and bytes differ; explicit `1024` multi-block roundtrip payload v6; `--profile max` header 33,554,432 B; `effective_block_size` unit checks). `python/ontzip/_report.py` lib report `block_size` for `bam2` = 6,291,456. Gates (rebased onto `3e25cad`): `blood check` ok; `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`); `blood test --timeout 120` **317/317**; `selftest` **34/34**; legacy conformance **50/50** (16 legacy, 34 current; refreshed for `846289b7…`); Python **46/46**; `make lib-test` **13/13** (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`); `make linux` ok (`build/ontzip-linux` 12,054,816 B `3b53e1e7…`). Full conformance matrix and red-team suites were not re-run for Wave 14B; `docs/conformance/legacy_fixtures.{json,md}` refreshed for `846289b7…`.


## Wave 15A — FQZ9 v3 reference-relative fastq-nn integration (B10 port) (2027-01-02)

- **Hypothesis / mechanism.** ONT FASTQ reads are largely covered by a reference genome;
  replacing the FQZ10 SMix2 sequence section with B10's reference-relative range coder
  (`src/ffi/fqz_ref.c` + `fqz_ref_rc.h`, order-12 models, PAF `cs:Z:` short tags, unmapped
  reads coded by the reference-free OK model) while keeping FQZ10's neural quality section,
  embedded model, and FQZ5 tokenized headers should cut total FASTQ size by roughly the
  sequence-section share (~25–35% of the archive on gm24631) at the cost of requiring the
  reference FASTA (verified by SHA-256 + contig table) and an external minimap2 PAF at
  encode. Integrated as append-only FQZ9 version 3 (`enc --codec fastq-nn --ref <ref.fa>
  --paf <reads.paf>`); no-`--ref` FQZ10 v1/v2 output is untouched.
- **Reference / PAF setup.** GRCh38 no-alt analysis set: `.fna.gz` 872,949,833 B sha256
  `fb4243eb…`, decompressed `.fna` 3,144,230,986 B sha256 `9cce8b92…` (195 contigs; `.fai`
  from B10 reused and revalidated). minimap2 2.31-r1302 built with `make arm_neon=1 aarch64=1
  -j4`, run as `minimap2 -x map-ont -t 4 -c --cs=short --secondary=no GRCh38_no_alt.fna
  <reads>` (host load ~4–8 shared):
  | Corpus | PAF bytes | minimap2 real / user / sys (s) | minimap2 max RSS (B) |
  |---|---:|---|---:|
  | gm24631_271.fastq (3,886 reads, 123,012,560 bases) | 18,664,860 | 116.35 / 377.15 / 11.61 | 9,149,808,640 |
  | hg002_r1041_pass_61.fastq (246 reads, 5,363,847 bases) | 2,310,034 | 34.71 / 72.41 / 7.53 | 11,198,660,608 |
- **Integrated results (measurement build `e0f74baa…`, `--threads 4`, ONTZ container bytes; H2k-fix build `55fbf510…` reproduces valid-PAF archives byte-identically on the synthetic fixture and H2k re-ran GRCh38 real-data on `55fbf510…`: gm 54,253,769 B sha256 `e6b3c896…`, 7 blocks, decoded `417e1b94…` = source, enc 71.69 s / dec 68.71 s at load 12–52; hg002 4,146,680 B sha256 `6cca9ea7…`, 1 block, decoded `03a16671…` = source, enc 13.74 s / dec 20.18 s; verify rc 0, `info --deep --ref` `payloads_verified=true`, `index build` 3,886 records, `get-record`/`get-range` byte-exact; see `docs/RESULTS.md` Wave 15A H2k):**
  | Corpus | Raw FASTQ (B) | FQZ10 v1 (B) | FQZ9 v3 (B) | Δ vs FQZ10 | bits/base | blocks | enc real / user / sys (s) | dec real / user / sys (s) | enc / dec RSS (B) | Decoded SHA-256 |
  |---|---:|---:|---:|---:|---:|---:|---|---|---|---|
  | gm24631_271 | 246,637,171 | 76,418,655 | **54,253,769** | **-29.01%** | 3.5285 | 7 | 31.71 / 168.15 / 0.65 | 31.88 / 167.51 / 1.35 | 644,513,792 / 652,558,336 | `417e1b94…` = raw |
  | hg002_r1041_pass_61 | 10,782,077 | (v2 header fails; see notes) | **4,146,680** | — | 6.1847 | 1 | 8.49 / 12.83 / 0.22 | 8.56 / 12.78 / 0.20 | 211,386,368 / 181,141,504 | `03a16671…` = raw |
  gm v3 archive sections: v3 header 33 + FRF1 meta 5,478 + hdr 105,838 (flags=0, FQZ5
  tokenized) + seq 2,865,921 + qual 50,937,707 + model 338,296 = 54,253,273 B archive
  (7 STORE blocks + ONTZ header/footer = 496 B -> 54,253,769 B container); hg002: v3 header
  31 + meta 5,478 + hdr 7,793 (flags=1, zstd-19 raw-header fallback) + seq 343,574 + qual
  3,451,396 + model 338,296 = 4,146,568 B archive (112 B container overhead -> 4,146,680 B).
  Throughput 7.78 MB/s enc / 7.74 MB/s dec on gm (4T; sequence coder is single-threaded C,
  quality uses the FQZ10 SME path), 1.27 / 1.26 MB/s on hg002.
- **Port fidelity vs B10 prototype (`breakthrough-b10/.../results/{gm24631,hg002}.b10`):**
  | Corpus | B10 `.b10` (B) | ONTZ v3 container (B) | Δ | seq section | qual section | model section | SHA-256 meta | contigs |
  |---|---:|---:|---:|---|---|---|---|---|
  | gm24631 | 54,255,919 | 54,253,769 | -2,150 | identical (2,865,921 B) | identical (50,937,707 B) | identical (338,296 B) | match | 195 |
  | hg002 | 4,146,662 | 4,146,680 | +18 | identical (343,574 B) | identical (3,451,396 B) | identical (338,296 B) | match | 195 |
  B10 header sections differed (gm B10 108,389 B vs FQZ5 105,838 B; hg002 B10 7,790 B vs
  zstd fallback 7,793 B); B10 `aligned_reads` 3,870 / 246, `aligned_bases` 122,622,706 /
  5,335,596, `total_alns` 4,729 / 289, `hdr_raw_len` 596,507 / 53,399.
- **Compatibility / error paths.** Old binary `846289b7…`: `dec` v3 → rc 1
  `CodecError.BadVersion { version: 3 }`, no output file; `verify` → `ok: false`,
  `first_error: fastq-nn: bad_version`; `info --deep` → records 0 / bases 0,
  `payloads_verified=false`; `enc --codec fastq-nn --ref` → `--ref is not supported with
  fastq-nn`; `--paf` → unknown option. No-`--ref` gm FQZ10 container from old and new
  binaries is byte-identical: 76,418,655 B sha256
  `829aac1a54dab81513264bd25d66a70707ea9b0f9e484562aa7ebe35e12f5dd8` (old 142.64 s, new
  89.84 s under shared load). New reader rejects v3 without `--ref` (`invalid: fastq-nn
  reference required`), wrong reference SHA (`invalid: fastq-nn reference SHA-256 mismatch`),
  different contig names (`invalid: fastq-nn reference contig table mismatch`), missing
  reference (`invalid: fastq-nn reference open`), malformed PAF (`invalid: fastq-nn reference
  alignment PAF`), lowercase/N read bases (`invalid: fastq-nn reference non-ACGT base`),
  truncated/corrupted containers, and v3 works with and without `<ref>.fai`.
- **H2k verification fixes (D1/D2, commit `27519fc` on `main` on top of `ed36be50`).**
  `fqz_ref_enc_seq` now takes `ref_path`/`fai_path`, loads/hashes the reference once, writes
  the FRF1 meta blob, and verifies every PAF `cs:Z:` match run and mismatch reference base
  against the actual reference via a `pread` window. Standalone repro results on the fixed
  build: `good` rc 0 with output; `bad_no_cs`, `bad_same_AA`, `bad_same_aa`
  each rc 1, no output file, `CodecError.Invalid { reason: fastq-nn reference alignment PAF }`
  (previously `*AA`/`*aa` hung in `rc_enc_norm`). `repro_bad_paf_match.sh` (read base 10 `C`
  vs reference `T`, PAF `cs:Z::60`): encode now rc 1, no output file, same `alignment PAF`
  reason instead of rc 0 + silent decoded-base difference. A 4-read synthetic fixture
  (forward mismatch/indel, reverse match, reverse mismatch, unaligned) encodes byte-identically
  to `e0f74baa…` (338,750 B container sha256 `84be99fc5451f8867d9a59492e171a5e6bf91db72a0eb56d442d870770b559d5`)
  and round-trips. `tests/fastq_ref_nn_tests.blood` adds a 4th test (forward/reverse/final
  false match runs, wrong mismatch reference base, `*AA`/`*aa`, reference-N mismatch, valid
  mismatch/reverse round-trips); red-team platform probe `fqz9_v3_paf` added to
  `experiments/redteam-wave4/tools/platform_test.py` (good round-trip + false match/wrong ref
  base/`*AA`/`*aa` clean-fail checks, 0 serious).
- **Tests and gates (H2k independent verification on `55fbf510…`).**
  `tests/fastq_ref_nn_tests.blood`: 4 tests (round-trip both header modes + `.fai` decode;
  error/corruption paths; CLI/API/info/verify/index/get-record/get-range + option
  validation; false PAF match/mismatch validation including `*AA`/`*aa` and reference-N).
  Red-team platform probe `fqz9_v3_paf` added (46 checks). `blood check` ok; `blood lint`
  0 findings (1 pre-existing `swappable_str_params` advice); `blood test` **321/321**
  effectively — 318 passed + 3 timeouts at `--timeout 120` (240 s for the SME test) with
  `corpora` hardlinks under host load 30–37, no assertion failures; the 3 timeouts (SME at
  240 s; two `platform v2 bam2 real multi-block random access` tests at 120 s) all passed
  standalone at higher timeouts (SME 561 s at load 31–53, bam2 63 s and 24 s); `selftest`
  34/34; legacy conformance **50/50** (refreshed `docs/conformance/legacy_fixtures.{json,md}`
  for `55fbf510…`); Python 46/46 (22.270 s); `make lib-test` 13/13
  (`build/libontzip.dylib` 10,285,676 B `981be663…`, `build/libontzip.a` 15,119,360 B
  `4d973b51…`, `include/libontzip.h` 12,370 B `b4d57643…`); `make linux` ok
  (`build/ontzip-linux` 12,128,800 B static x86-64 ELF sha256 `5b7ac610…`); build
  `55fbf510e275a1bf88653fcc3a290c2bf6b5155476c9e9bb4747475ec9c0ba36` (11,765,619 B).
  Full conformance matrix (70 experiments / 135 entries / 25 corpora, 0 failures, 2,011/2,011
  edges, 72/72 extra, all 135 container sizes and decoded SHA-256 identical to H2j) and
  red-team suites (corrupt 16, fuzz 21, stream 22, cross_version 47, platform 41, audit 48
  probes 47 ok / 1 info, `serious_total=0`) were re-run on `55fbf510…`; GRCh38 real-data
  re-run and Linux Actions run verified (see `docs/RESULTS.md` Wave 15A H2k and
  `docs/REDTEAM_WAVE4.md` §13.17).
- **Limitations / landing status.** Landed on `main` `27519fc` (2027-01-02) after H2k
  verification. No built-in aligner (external minimap2 PAF required); reference must be
  available and byte-identical at decode (full-file scalar SHA-256 over 3.14 GB is part of
  prepare/decode cost; ARM crypto intrinsics not implemented); v3 is sequential-only (no
  chunked random access); reference is not bundled in the repo;
  `ontzip_encode_file`/`encode_buffer` C ABI cannot emit v3 (no PAF parameter); hg002 v3
  uses the zstd-19 header fallback (+3 B vs B10 header); B10's `zymo.b10` was not re-measured
  here (reference is GRCh38 no-alt; zymo needs a matching reference PAF).

## Wave 15B — ONTC DNA-CM2 block codec (B4 cm_dna integration + block-layout trade-off) (2027-01-02)

Base `27519fc` (Wave 15A FQZ9 v3 reference-relative fastq-nn on Wave 13+14 H2j final verification on `b2fbcf1`; Blood v0.0.28); landed on `main` `1fb261e` (`84b3046` merged onto Wave 15A H2k `161ed44`). Author measurements below were taken on the pre-rebase Wave 15B build `ae025b14…` (codec code unchanged on the combined final build `ff280bc8…`); H2k independently verified the combined final build `ff280bc8…` (gates 322/322, full conformance matrix 70/135, red-team `serious_total=0` with new `ontc_dna_cm2` probe, 16-member archive re-created 1,583,780,097 B `f06553d5…` verify OK 16/16, Linux Actions run 53266818886, QUICKSTART 67/67; see `docs/RESULTS.md` Wave 15B H2k).
Hypothesis: the B4 `cm_dna` improvements (mask-aware skipping of non-ACGT positions, two
APM/SSE stages, three logistic mixers, `hbits24` hashed states, 16/24-mer verified match
model) ported into ONTC as an append-only block codec (`BLOCK_DNA_CM2 = 4`) reduce DNA/FASTA
block bytes beyond codec 3 while preserving ONTC's per-block random access, codec-3 decode
compatibility, and clean old-reader rejection; single-block persistence is evaluated as a
block-layout option and kept off by default.

- **Prototype evidence (B4 experiment, 2027-01-01).** On full stripped streams B4
  measured `cm_dna` chr20 13,273,821 B + 7,864 B side vs ONTC codec-3 8-block archive
  13,527,201 B (−1.815%) and demo.fasta 49,425,491 B + 24,552 B side vs ONTC codec-3 28-block
  DNA blocks 50,827,639 B (−2.759%); combined headline 62,731,728 vs 64,339,326 B (−2.50%).
  Caveat: the combined comparison double-counts the chr20 contig (ONTC dedups `chr20.fna`
  against `demo.fasta`'s chr20 contig; 234,946,443 unique DNA bytes vs 299,710,882 combined),
  so the model gain is measured here directly on the actual ONTC block layout and framing.
- **Port and bit-exactness.** `src/ffi/dnacm.c` appends 558 lines reusing the codec-3
  stretch/squash tables and adding embedded `DNA2_INV[1024]` (`lrint(65536/(n+1.5))` from the
  B4 `cm_tables_init` formula). Fixed B4 best parameters: `hbits 24`, direct orders 1..8 +
  hashed orders 9,10,12,13,14,16,18,20,22,24,28,32, cap 31, three mixers (mix 0), two
  APM/SSE stages (rate 7, blend 2), 16/24-mer verified match model, mask-aware skipnon. Same
  framing as codec 3 (u64 LE raw_len, u32 LE run count, varint gap/len/byte runs, arithmetic
  stream 2 bits/ACGT). `corpus_dnacm2_compress`/`corpus_dnacm2_decompress` validate
  header/mask/varint/`val != 0` strictly and handle allocation failures; compiles clean with
  `-Wall -Wextra`. Exports wired through `package.blood` and `src/corpus/ffi.blood`. KATs are
  bit-exact vs B4 `bin/cm_dna`: 4096 ACGT seed 424242 → 1041 B sha256 `1f0d8a26…`; mixed
  3000 B → 344 B sha256 `a240947e…`; codec-3 KATs unchanged (1040 B `2aca0b67…`, 355 B
  `3171d3da…`). All 28 ONTC DNA blocks (decoded from the baseline 16-member archive) compress
  byte-identically to B4 `bin/cm_dna` (`cmp` ok=28 bad=0, 50,462,587 B).
- **Selection and threshold.** `src/corpus/archive.blood` adds `BLOCK_DNA_CM2 = 4` and
  `DNA_CM2_MIN_BLOCK = 1_048_576`; a DNA candidate ≥1 MiB uses codec 4, below 1 MiB codec 3;
  the smallest of raw/zstd-19/LZMA/DNA-CM wins; `--no-dna-cm` disables both; `open_archive`
  accepts codec ≤ 4; `src/corpus/extract.blood` decodes codec 4 (`block dna-cm2 failed`).
  Small-slice block 0 measurements (codec 3 → codec 4 bytes): 64 B 31→32, 1 KiB 270→268,
  4 KiB 1003→997, 16 KiB 3936→3917, 64 KiB 15623→15540, 256 KiB 60876→60567, 1 MiB
  241116→239932, 4 MiB 917612→911512; the 1 MiB threshold keeps tiny/small DNA blocks on the
  smaller 2^23-state codec-3 tables (and old-reader compatible). A raw (non-recipe) 2.5 MB
  FASTA archive selected LZMA (codec 2) because newline runs hurt codec 4; selection
  smallest-of handles it. Old readers (baseline `846289b7…`) reject codec-4 archives with
  `corpus: invalid: bad block table entry`, rc 1, no output; the new reader extracts old
  codec-3 archives byte-exactly (2-member and 16-member archives).
- **Memory / parallelism gate.** `DNA2_MAX_INFLIGHT = 2` (pthread mutex/cond) caps concurrent
  873 MB model instances at ~1.75 GB. Measured 12T extraction max RSS: 1.85 GB with cap 2 vs
  2.73 GB with cap 3; create max RSS 3.27 GB (2-member archive, cap 2) vs 3.51 GB (demo-only,
  cap 3); single-block extraction 1.03 GB. Cap 3 gave no speed benefit (fa2 chr20 12T 18.83 s
  cap 2 vs 30.37 s cap 3 at load 12–26; demo 12T 85.97 s vs 90.43 s), so cap 2 was kept. A
  controlled cap-2/cap-3 A/B on the same archives was prepared but not run because host load
  rose to 27–38 from sibling lanes; the cap-2 numbers are from the earlier cap-2 build (same
  codec code, only the constant differs).
- **Block-level result on the 28 DNA blocks.** Blocks 0–27 (raw 235,054,547 B; 234,089,323
  ACGT bases): codec 3 50,827,639 B → codec 4 50,462,587 B = **−365,052 B (−0.7182%)**,
  1.737034 → 1.724558 bits/base (−0.012476 bits/base); all 28 blocks smaller (0.4767%–1.4114%;
  blocks 0–7 14,113,770 → 14,017,427 B, −96,343 B; blocks 8–27 36,713,869 → 36,445,160 B,
  −268,709 B).
- **2-member FASTA archive** (`chr20.fna` + `demo.fasta`, default 8 MiB blocks, `--threads 12`;
  paths are the absolute corpus paths): new codec-4 archive **50,491,347 B** sha256
  `6f894ffce381f06f30f090a414ac057b1553c2d79b2fd2dc1a7a0f6740dfe74b`, 28 blocks, `blocks_raw`
  234,946,443, `blocks_comp` 50,436,840, meta raw 157,233 / comp 54,411; old codec-3 archive
  **50,856,226 B** sha256 `60dd1aa496f67437cbc13374fec43ad57de09cc5cc0f4e74e123dd8399a8b73a`,
  `blocks_comp` 50,801,719, meta 54,411. Delta **−364,879 B (−0.7175%)**; metadata identical.
  Create (final cap-3 build): 139.73 s real / 571.82 user / 3.25 sys, max RSS 3,271,294,976 B
  at load 3.19→8.02; old binary: 76.42 s / 503.62 / 1.57, 4,689,903,616 B. Extract
  round-trips (output streamed to SHA-256 = source `0ff3eab7…` / `50c15bd3…`):
  - new archive chr20 12T: 18.83 s / 35.38 user / 1.85 GB RSS (cap-2 build; cap-3 build
    30.37 s / 52.34 user / 2.73 GB at load 12–26); 1T: 36.60 s / 36.37 user / 0.93 GB;
  - new archive demo 12T: 85.97 s / 165.43 user / 1.85 GB RSS (cap-2 build; cap-3 build
    90.43 s / 168.03 user / 2.73 GB at load 12–26); 1T: 284.12 s / 273.49 user / 0.93 GB
    (cap-2 build, load-confounded; cap-3 build 207.75 s / 189.11 user / 0.926 GB);
  - old binary on old archive: chr20 12T 8.06 s / 28.91 user / 1.46 GB RSS; demo 12T 33.59 s
    / 114.09 / 1.46 GB; new binary on old archive matched SHAs/timings (8.24 s, 33.23 s).
- **chr20-only block-size comparison.** 8 default 8 MiB blocks: archive 13,434,532 B, meta
  41,879/15,417, payload 13,419,019 B; 1 block (`--block-size 67108864`, decimal bytes):
  archive **13,289,131 B**, meta 41,711/15,302, payload 13,273,733 B. Single-block saves
  **145,401 B (−1.0823%)** archive / 145,286 B payload; vs B4's old codec-3 chr20 archive
  13,527,201 B, the new 8-block archive is −92,669 B (−0.6851%) and the single block
  −238,070 B (−1.760%). Create: 8-block 25.34 s / 104.98 user / 3.30 GB RSS; 1-block 140.56 s
  / 137.26 user / 1.17 GB RSS (5.55× slower wall; block-level parallelism lost). Extract:
  8-block 12T 19.91 s / 42.63 user / 2.73 GB (cap-3 build, load ~6–10; cap-2 build 18.83 s / 35.38 user / 1.85 GB on the same 8 blocks via fa2.ontc), 8-block 1T 36.60 s / 36.37 user / 0.93 GB (cap-2 build, fa2.ontc chr20 member = same 8 blocks), 1-block 1T 48.08 s / 47.91 / 1.03 GB.
  Range 64 KiB at offset 50,000,000: 8-block 5.99 s / 0.90 GB; 1-block 46.99 s / 1.03 GB
  (7.8×; whole block decoded); both byte-exact vs source slice.
- **demo.fasta-only block-size comparison.** 28 default 8 MiB blocks (unique bytes 234,946,443,
  dedup 320,272): archive **50,588,560 B**, meta raw 148,720 / comp 54,252, payload 50,534,212 B,
  create 102.01 s / 378.92 user / 1.48 sys / 3.51 GB RSS (cap-3 build); 1 block
  (`--block-size 251658240`): archive **49,479,221 B**, meta raw 148,072 / comp 53,862, payload
  49,425,263 B (block_size 251,658,240), create 413.60 s / 362.11 user / 3.85 sys / 1.66 GB
  RSS. Single-block persistence saves **1,109,339 B (−2.1929%)** archive / 1,108,948 B payload
  (−2.1944%); vs B4's old codec-3 28-block DNA payload 50,827,639 B, the new 28-block demo
  payload is −293,427 B (−0.5773%) and the single block −1,402,376 B (−2.7591%). The demo-only
  extract/range runs were aborted under host load 27 (sibling lanes; the 12T extract had not
  finished after 4+ min), so decode/range cost is bounded from the chr20 single-block
  measurement (48.08 s / 47.91 user / 1.03 GB for 64.4 MB → ~175 s for demo's 235 MB block; a
  single-block range must decode the whole block, while the 8-block archive's range decodes
  one 8 MiB block, 5.99 s on chr20).
- **16-member archive.** Re-created on the combined final build in H2k: **1,583,780,097 B** sha256 `f06553d51c8909e81eb6616a64ce6fda468a4059391ecf5c9a19a2cdeb565d1b` (`corpus create experiments/ontc-v3/manifest.tsv --threads 12`, create 910.34 s real / 3,472.54 user / 11.56 sys, max RSS 4,182,261,760 B; `corpus verify --threads 12` rc 0, `verify: OK (16 members)`, 768.80 s / 2,557.40 user / 5.87 sys, max RSS 3,253,960,704 B; host load 4.4–10). Delta vs baseline H2j archive 1,584,145,154 B `d3d94ace…` = **−365,057 B** = −365,052 B DNA blocks (28 blocks codec 3 → codec 4, 50,827,639 → 50,462,587 B, per-block −17,573..−8,836 B, all smaller) + −5 B metadata comp (533,500 → 533,495 B; metadata raw 1,958,481 B unchanged); 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM2; `blocks_comp` 1,583,246,506 B. Block-table comparison: all 212 raw_len/CRC identical, 184 non-DNA payloads byte-identical, metadata prefix before block table identical. Routed range tests 12/12 VCF/BED + 8/8 BAM PASS (6 bad requests clean rc 1/2), 7/7 full extracts SHA-256 = source; new archive extracts `chr20.fna` 12T 21.49 s / 1.85 GB RSS, 1T 39.83 s / 0.93 GB, `demo.fasta` 12T 78.71 s / 1.85 GB, 1T 152.37 s / 0.93 GB (load-confounded). Old 15A binary `55fbf510…` rejects the codec-4 archive cleanly (`corpus info`/`verify`/`extract` rc 1 `corpus: invalid: bad block table entry`, no output); new binary decodes the baseline H2j codec-3 archive byte-exactly (`chr20.fna` 12T 9.52 s, `demo.fasta` 12T 35.75 s, SHA-256 = source).
- **Decision / rejected alternatives.** Landed per-block codec 4 as the default for DNA
  candidates ≥1 MiB; kept the 8 MiB archive block default and did not enable single-block
  persistence. Reasons: (1) the model gain is real and bit-exact but small at archive level
  (−365,052 B = −0.718% of DNA blocks, −0.023% of the 1.584 GB archive); (2) single-block
  persistence adds ~1.1% on chr20 DNA-only (0.15 MB) and ~?% on demo, but at the cost of
  5×+ create wall time (single-threaded block encode), lost block-level decode parallelism
  (12T extraction 2×+ slower), ~8× range latency, and ~1.0–1.2 GB RSS per stream even at 1T;
  (3) a larger global ONTC block size would mix DNA with BAM/ONTZ content in the 16-member
  archive (NUL bytes break DNA candidacy) and enlarge non-DNA blocks; (4) codec 4 keeps
  ONTC's per-block independence and random access. The 1 MiB threshold keeps small DNA
  blocks on codec 3 (old-reader compatible, smaller tables). Rejected: using codec 4 for
  <1 MiB candidates (loses at 64 B and gains little <1 MiB), single-block default, changing
  the archive block-size default.
- **Tests.** `tests/corpus_tests.blood` adds "corpus dna-cm2 block codec kat mixed archive and
  corruption" (KATs, malformed FFI payloads, NUL/small-cap rejects, 1.6 MB FASTA with
  `block_size = DNA_CM2_MIN_BLOCK` → mixed codec 4 + codec 3 archive, extract/range/verify,
  corrupt payload/header rejects); crafted unknown-codec mutations use 5 instead of 4; opt-out
  checks cover codec 3 and 4. `blood test --timeout 120` **322/322** passed on the combined final build (0 failures, 0 timeouts, 86 s at host load 2.5–4.9; 322 tests = 317 base + 4 Wave 15A + 1 Wave 15B; see Gates).
- **Gates (combined final build ff280bc80a7b5d3647b9e5174e55ab88f2c9c853855f7f5bfa9adf92f8a571f3).** `blood check` ok; `blood lint` 0 findings plus the pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`; `blood test --timeout 120` **322/322** passed, 0 failed, 0 timeouts, 86 s at host load 2.5–4.9 (322 tests = 317 base + 4 Wave 15A + 1 Wave 15B); `blood build -o build/ontzip` -> **11,782,275 B** sha256 `ff280bc8…`; `./build/ontzip selftest` 34/34; legacy conformance **50/50** (16 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}` refreshed for `ff280bc8…`); Python **46/46** (3.114 s; 25 skipped without pod5 corpus); `make lib-test` 13/13 (`build/libontzip.dylib` 10,285,676 B `35453c8a…`, `build/libontzip.a` 15,133,896 B `4d89b63d…`); `make linux` ok (`build/ontzip-linux` 12,141,856 B static x86-64 ELF sha256 `ea16cc2b…`). H2k independently re-ran the full gates, full conformance matrix (70 experiments / 135 entries, 0 failures, 0 skipped, 2,011/2,011 edges, 72/72 extra, all container sizes and decoded SHA-256 identical to Wave 15A/H2j), full red-team (`serious_total=0`, platform 41/41 probe results with the new `ontc_dna_cm2` probe, audit 47 ok / 1 info), re-created the 16-member archive, verified x86-64 Linux runtime on GitHub Actions run 53266818886, and re-ran QUICKSTART (67/67 commands, failures=0); see `docs/RESULTS.md` Wave 15B H2k and `docs/REDTEAM_WAVE4.md` §13.18.

## Wave 15D — FQZ10 no-ref header robustness + structured FASTQ headers + structured BLOW5 metadata (2027-01-02)

Base `84b3046` (Wave 15B ONTC DNA-CM2 on H2k `27519fc` on Wave 15A `ed36be50`; Blood v0.0.28). No ONTZ v1
container or codec ID changes.

- **Hypothesis / mechanism.** The B5 structured-metadata prototypes showed that typed-column
  encodings beat the generic per-key/raw-zstd encodings on homogeneous FASTQ headers and
  BLOW5 record metadata (prototype zymo header 5,286,385 → 3,814,761 B; prototype UHR BLOW5
  metadata 867,433 → 585,869 B). FQZ10 no-ref also failed on heterogeneous UUID-headered
  FASTQ (`hg002_r1041_pass_61.fastq`, 10,782,077 B, two key schemas) with
  `CodecError.Invalid { reason: fastq-nn header }` because the legacy tokenized header codec
  requires one key schema. A structured typed-column header codec plus a raw-zstd
  UUID-header fallback should (a) make FQZ10 no-ref accept any UUID-headered FASTQ and
  (b) reduce homogeneous header sections, while keeping the legacy tokenized codec for
  byte-identical fixtures. A structured BLOW5 metadata blob (format 1) should reduce the
  B5Z2/B5Z3 metadata section (UHR 867,433 B) and be emitted only when strictly smaller than
  the existing zstd-19 metadata, under a new inner version byte 4.
- **Prototype inputs.** `experiments/frontier-r4/tools/header_proto.py` and
  `blow5_meta_proto.py` (B5 report); UHR exact `meta_raw` 2,372,611 B sha256 `ee9f36f7…`,
  zstd-19 867,433 B (zstd-12 933,255 B), prototype structured 585,869 B.
- **Implementation.** New `src/fastq/cons_hdr_codec.blood` (structured typed-column codec
  `COL_CONST`..`COL_RAW`, UUID 122-bit packing with version/variant exceptions, sequence
  lengths, INT/TS/dict columns, plus raw-zstd UUID-header codec), dispatch in
  `src/fastq/cons_hdr.blood` (`encode_hdr_sec` picks the smaller of structured/tokenized,
  falls back to raw-zstd only when all headers are UUIDs, keeps `@not-a-uuid` rejection;
  `decode_hdr_sec` validates flags), needs propagation through `cons_codec.blood`,
  `fastq/codec.blood`, `container.blood`, `codec_glue.blood`, `Makefile`; FQZ9 v3 mode 0 uses
  the same header section while mode 1 retains the Wave 15A zstd raw-header fallback for
  non-UUID headers. New `src/slow5/meta.blood` (structured BLOW5 metadata format 1:
  fmt u8=1, u64 n, UUID column, double columns digitisation/range/sampling_rate/offset/
  median_before as const8/LZMA/zstd raw IEEE bytes, u32 constant read_group, int columns
  len_field/read_number/start_mux/start_time/channel_number with bitpack/column/seqdelta
  submethods, enum end_reason column; encoder validates every mode-0 record against the
  slow5 binary schema, prefix 82 with lowercase UUID rid and constant read_group, suffix
  30+ch_len with canonical decimal channel; decoder rebuilds exact `meta_raw` and returns
  `bad slow5 metadata` on corruption). Integrated into `src/slow5/codec.blood`
  (`s5_make_pieces` writes version 4 only when structured < `zstd_best2(12,19)`, otherwise
  version 2/3 byte-identically; decoder accepts 2/3/4), `src/slow5/stream.blood`,
  `src/platform/index.blood` (`S5Inner.version`, header parse accepts 4, structured meta
  decode), `src/platform/registry.blood` (B5Z2/B5Z3 v4 MagicDefs).
- **FQZ10/FQZ9 measurements (build `36f29713…`, 11,931,395 B; 4T):**

| Corpus / mode | Baseline B | Wave 15D B | Delta B | Container SHA-256 | Decoded SHA-256 | Header / flags |
|---|---:|---:|---:|---|---|---|
| hg002 no-ref (heterogeneous UUID) | failed (`fastq-nn header`) | 4,930,925 | n/a | `4a2abe82…` | `03a16671…` = source | hdr 8,299 B, flags 9 (all-plus + raw-zstd) |
| gm default (SME T=128) | 76,418,655 | 76,398,740 | −19,915 | `3388a7a9…` | `417e1b94…` = source | hdr 85,923 B, flags 5 (all-plus + structured) |
| zymo model (SME T=128) | 155,010,632 | 153,543,279 | −1,467,353 | `5b1a8619…` | `4fb5bda6…` = source | hdr 3,819,032 B, flags 5 |
| 16S model (SME T=128) | 270,171,281 | 269,986,436 | −184,845 | `d4bf00d4…` | `d8ea3349…` = source | hdr 5,628,342 B, flags 5 |
| gm v2 `--random-access` | 77,933,887 | 77,919,792 | −14,095 | `92f50c0c…` | `417e1b94…` = source | 10 blocks |

  hg002: seq 1,132,795 B, qual 3,451,396 B, model 338,296 B; gm: seq 25,036,097, qual
  50,937,707, model 338,296; zymo: seq 11,387,122, qual 138,011,217, model 324,611; 16S:
  seq 30,994,521, qual 233,041,090, model 320,290. Zymo hdr 3,819,032 B vs prototype
  3,814,761 B (+4,271 B from framing/column choices; prototype saving 1,471,624 B, actual
  1,467,353 B). Timings (host load in parentheses): hg002 enc 1.739 s at load 20–36
  pre-rebase, 14.715 s at load 106 on final build; gm enc 90.406 s real / 239.68 s user /
  1.08 s sys / 1,479,540,736 B RSS (load 20–36), dec 116.721 s (load 20–36); zymo enc
  317.905 s / 636.36 s user / 2.48 s sys / 2,569,060,352 B RSS (load 20–36), dec 182.324 s;
  16S enc 505.822 s / 956.89 s user / 7.94 s sys / 3,166,617,600 B RSS (load ~90), dec
  833.552 s real / 1,064.91 s user / 8.70 s sys / 3,106,275,328 B RSS at host load 40–57; gm v2 enc 407.438 s / 749.87 s user / 4.64 s sys / 1,387,544,576 B RSS
  (load 25–44), dec 830.851 s real / 838.98 s user / 7.63 s sys / 1,251,557,376 B RSS at host load 40–57. Canonical non-SME (`ONTZIP_SME=0`) values derived from
  the same header delta: gm 76,417,107 → 76,397,192 B; zymo 155,009,073 → 153,541,720 B;
  16S 270,169,721 → 269,984,876 B; v2 gm 77,919,792 B (v2 uses no SME split).
- **BLOW5 measurements (build `36f29713…`, 4T):**

| Container | Baseline B | Wave 15D B | Delta B | Inner / meta | Container SHA-256 | Decoded SHA-256 |
|---|---:|---:|---:|---|---|---|
| UHR B5Z2 default | 655,761,223 | 655,480,870 | −280,353 | B5Z2 v4, 79 blocks, hdr 1,969 / hdr_comp 1,017, meta_raw 2,372,611 / meta_comp 587,080 (vs 867,433 zstd) | `cd018f27…` | `bce9ba28…` = source |
| UHR B5Z3 `--codec blow5-sf --model models/model_uhr_fast64.sfm --sf-lr 0.003 --sf-bias-mode 15` | 644,903,446 | 644,623,093 | −280,353 | B5Z3 v4, 77 blocks, meta_comp 587,080 | `0100f14a…` | `bce9ba28…` = source |

  UHR B5Z2 enc 564.1 s real / 422.9 s user / 2.3 s sys / 1,165,180,928 B RSS (load 20–36),
  dec 88.3 s (load 36); baseline old-codec run 651.4 s real / 550.8 s user under load. Actual
  meta_comp 587,080 B vs prototype 585,869 B (+1,211 B from raw IEEE double columns for
  offset/median_before and framing). UHR B5Z3 enc 1,220.526 s real / 1,426.07 s user / 12.88 s sys / 1,218,379,776 B RSS at host load 18–60 (heavy shared-load contention; historical baseline 470.00 s wall / 929.81 s user); dec 309.582 s real / 746.21 s user / 3.93 s sys / 406,093,824 B RSS at host load 20–30 (historical 178.24 s). New reader decodes the old
  B5Z2 v2 baseline container (655,761,223 B, `7c58537a…`) byte-exactly to `bce9ba28…`
  (71.9 s).
- **Compatibility evidence.** Old binary `846289b7…` rejects new hg002/gm FQZ10 containers
  with rc 1 `ontzip: codec error: CodecError.Invalid { reason: fastq header }` and no output;
  on the new UHR B5Z2 v4 container `dec` fails rc 1 `Unknown frame descriptor` with no
  output, `verify` reports `ok: false inner decode failed` (79 blocks, 1 failed), `info`
  exits 0. New binary decodes old B5Z2 v2 UHR byte-exact; legacy conformance 50/50 with all
  container bytes identical (only fixture build sha/size/timestamp fields change).
- **Tests and gates.** New `tests/slow5_meta_tests.blood` (2 tests: structured metadata
  round-trip/validation/fallback/truncation/trailing/wrong-fmt/wrong-len; B5Z2 v4 container
  round-trip/corruption/non-UUID fallback/CLI file+stream+index, plus B5Z3 v4 CLI
  file/stream/info/verify). `tests/fastq_cons_tests.blood` adds structured header roundtrip
  with v5 exceptions, structured header plus line roundtrip, and raw-zstd heterogeneous
  hg002-like fallback; `tests/fastq_ref_nn_tests.blood` adds v3 heterogeneous UUID headers
  (flags `NN_V3_HDR_FQZ5`). `blood check` ok; `blood lint` 0 findings (1 pre-existing
  `swappable_str_params` advice); targeted `slow5_meta_tests` 2/2, `fastq_cons_tests` +
  `fastq_ref_nn_tests` 13/13; legacy conformance 50/50 (refreshed for `36f29713…`). H2k
  independent gates on the combined final build `36f29713…`: `blood check` ok; `blood lint` 0
  findings (1 pre-existing advice); `blood test --timeout 120` **328/328** passed, 0 failed, 0
  skipped, 0 timeouts, 92 s at host load 2.7–5.8; `selftest` 34/34; legacy conformance 50/50;
  Python 46/46; `make lib-test` 13/13; `make linux` ok (`0fdccaf2…`). Full conformance matrix
  fresh on `36f29713…`: 70 experiments / 135 entries / 25 corpora, 0 failures, 0 skipped,
  2,011/2,011 edges, 72/72 extra checks; full red-team suites `serious_total=0` (platform
  43/43 with new `fqz10_structured` and `blow5_meta_v4` probes, audit 47 ok / 1 info).
- **16-member archive (H2k re-create on `36f29713…`).** 16-member archive re-created on the combined build (`corpus create experiments/ontc-v3/manifest.tsv … --threads 12`; create 882.52 s, verify 894.06 s, max RSS 4.19 GB / 2.81 GB, host load 2.25–7.54): **1,583,113,580 B** sha256 `dd90b38b1cfef6217117ce8a44263426776c2a1c323907141c86157f0fe8995` (174,254 chunks, 211 blocks: 150 raw, 33 zstd, 0 LZMA, 28 DNA-CM2; meta_raw 1,957,547 / meta_comp 533,113), verify OK 16/16; **−666,517 B (−0.0421%)** vs Wave 15B H2k 1,583,780,097 B `f06553d5…` and **−1,031,574 B (−0.0651%)** vs baseline H2j 1,584,145,154 B `d3d94ace…`. Member content deltas vs 15B: zymo_gut_200k.fastq.gz 155,011,420 → 153,544,067 B (−1,467,353), uhr_rna004_20k.blow5 644,903,446 → 644,623,093 B (−280,353), all other 14 members unchanged in content size (plasmid_basecalls.fastq routing unchanged: recipe 0 `fastq-cons`, content 3,658,610 B, 318 chunks); total member content −1,747,706 B, but chunk-boundary shifts repack ONTC blocks (212 → 211 blocks, zstd 34 → 33; raw-block bytes +7,743,579, zstd raw bytes −9,491,285, zstd comp −8,409,714; 54/212 block payloads identical = 28 DNA-CM2 + 26 unchanged pre-zymo), offsetting the member delta by +1,081,571 B so the realized archive saving is −666,517 B (blocks −666,135, meta_comp −382, meta_raw −934). Old 15A `55fbf510…` and H2j `846289b7…` reject the archive cleanly (`corpus: invalid: bad block table entry`, rc 1, no output); old 15B `ff280bc8…` rejects zymo (`fastq header`) and UHR (`Unknown frame descriptor`) on verify/extract (rc 1, 0-byte output) but extracts unchanged chr20.fna/plasmid_basecalls.fastq byte-exactly; new binary decodes old 15B archive members and baseline H2j chr20/demo.fasta byte-exactly; new archive extracts SHA = source; routed VCF/BED ranges 12/12, BAM partial ranges 8/8, malformed requests 6/6 rejected cleanly, full extracts 7/7 SHA = source (ranges under concurrent conformance load up to 62; timings load-confounded).
- **Rejected / not done.** Scaled-integer reconstruction of f64 BLOW5 columns (would close
  the +1,211 B prototype gap on UHR but requires floating-point conversion; raw 8-byte
  IEEE-754 columns kept bit-exact); structured header for non-UUID headers (keeps
  `@not-a-uuid` rejection test and v3 mode 1 fallback); emitting structured FQZ10 headers
  when tokenized is smaller (ties/legacy fixtures stay byte-identical); canonical non-SME gm/zymo/16S values
  are derived from the header delta rather than individually re-encoded. (H2k re-ran the full
  conformance matrix and red-team suites on `36f29713…`; see `docs/RESULTS.md` Wave 15D H2k
  and `docs/REDTEAM_WAVE4.md` §13.19.)
