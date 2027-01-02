# ONTZ Architecture

Current build (Wave 15D H2k final verification on `main` `c4fa0a4` = structured FASTQ header codec (FQZ10/FQZ9 header flags bit 2 typed-column, bit 3 raw-zstd UUID-header fallback) + structured BLOW5 metadata (B5Z2/B5Z3 inner version 4) (`e7b0d4c` merged onto Wave 15B H2k `9b1933f`) on Wave 15B ONTC DNA-CM2 block codec `BLOCK_DNA_CM2 = 4` (`84b3046` merged onto Wave 15A H2k `161ed44`) on Wave 15A FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28): `build/ontzip` **11,931,395 B** sha256 `36f2971395984dd69923bf89773ddffb3e762b020ce139ae5e174db5d0138237`, `build/ontzip-linux` **12,276,832 B** static x86-64 ELF sha256 `0fdccaf2ab829de85d5ffd9db3f94d6e555a625c7796a6b2666c15ede82e3271`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **328/328** (0 failures, 0 skipped, 0 timeouts, 92 s, host load 2.7–5.8; 328 tests = 322 Wave 15B + 6 Wave 15D), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `36f29713…`), Python **46/46** (3.090 s; 25 skipped without pod5 corpus), `make lib-test` 13/13 (`build/libontzip.dylib` 10,467,404 B `1f9c13fb…`, `build/libontzip.a` 15,462,400 B `8c3152e9…`), `make linux` ok. Adds FQZ9/FQZ10 header-section flags bit 2 structured typed-column (legacy tokenized bit 1 decode-only) and bit 3 raw-zstd UUID-header fallback: FQZ10 no-ref now encodes heterogeneous UUID-headered FASTQ (hg002 10,782,077 → 4,930,925 B), sizes gm 76,418,655 → **76,398,740 B** (−19,915 B), zymo 155,010,632 → **153,543,279 B** (−1,467,353 B), 16S 270,171,281 → **269,986,436 B** (−184,845 B), v2 gm 77,933,887 → **77,919,792 B** (−14,095 B); FQZ9 v3 mode 0 uses the same header section. Adds structured BLOW5 metadata (B5Z2/B5Z3 inner version 4, typed-column format 1, emitted only when strictly smaller than `zstd_best2(12,19)` of `meta_raw`, else version 2/3 byte-identically): UHR B5Z2 655,761,223 → **655,480,870 B** (−280,353 B), UHR B5Z3 644,903,446 → **644,623,093 B** (−280,353 B). 16-member archive re-created on the combined build: **1,583,113,580 B** sha256 `dd90b38b1cfef6217117cce8a44263426776c2a1c323907141c86157f0fe8995` (174,254 chunks, 211 blocks: 150 raw, 33 zstd, 0 LZMA, 28 DNA-CM2; −666,517 B (−0.0421%) vs Wave 15B H2k 1,583,780,097 B `f06553d5…`, −1,031,574 B (−0.0651%) vs baseline 1,584,145,154 B `d3d94ace…`); verify OK 16/16; plasmid_basecalls routing unchanged (`fastq-cons`); old binaries reject new payload formats cleanly (`fastq header` / `Unknown frame descriptor`), new binary decodes old 15B and baseline H2j archives byte-exactly. Full conformance matrix fresh on `36f29713…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T09:54:01Z–2027-01-02T12:21:06Z, merged 2027-01-02T12:34:47Z, host load 1.9–8.0 at window boundaries, spikes to 17–51 during concurrent archive/range checks, load-confounded): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=36f29713…`; all 135 Wave 15B entries present with identical decoded SHA-256, and only 12 container sizes reduced — the four FQZ10 no-ref entries (gm 76,418,655 → 76,398,740 B, zymo 155,010,632 → 153,543,279 B, 16S 270,171,281 → 269,986,436 B, v2 gm 77,933,887 → 77,919,792 B), the two UHR BLOW5 entries (B5Z3 644,903,446 → 644,623,093 B, B5Z2 655,761,223 → 655,480,870 B), and the six fastq-cons 1t/4t entries from the same shared structured header section (gm 81,856,090 → 81,837,569 B, 16s 304,824,907 → 304,722,400 B, zymo 168,120,059 → 166,825,140 B); all other 123 containers byte-identical, all 135 decoded SHA-256 values identical to Wave 15B H2k; see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `36f29713…` (2027-01-02T09:38:33Z–2027-01-02T09:47:46Z, 553 s, host load 1.6–2.9; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **43/43** probe results (41 Wave 15B probes + new `fqz10_structured` and `blow5_meta_v4` probes: 34 + 27 crafted mutations → 61 clean_fail / 0 accepted / 0 crash, flag bits 2/3 and v3 structured, B5Z2/B5Z3 v4 metadata, v2 fallback byte-identical 4/4, old-15B-binary rejection, old tokenized/v2/v3 archive decode), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.19). x86-64 Linux runtime verified on GitHub Actions run 53282123462 (head `de7f521d`, asset sha256 `0fdccaf2…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 63.3 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A/15B/15D changes).

Earlier build (Wave 15B H2k final verification on `main` `1fb261e` = ONTC DNA-CM2 block codec `BLOCK_DNA_CM2 = 4` (`84b3046` merged onto Wave 15A H2k `161ed44`) on Wave 15A FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28): `build/ontzip` **11,782,275 B** sha256 `ff280bc80a7b5d3647b9e5174e55ab88f2c9c853855f7f5bfa9adf92f8a571f3`, `build/ontzip-linux` **12,141,856 B** static x86-64 ELF sha256 `ea16cc2beeb3727cb610a5c8d1552a4fb8852d33c0eea9cb7bb7eeba5b5f5a59`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **322/322** (0 failures, 0 timeouts, 86 s, host load 2.5–4.9; 322 tests = 317 base + 4 Wave 15A + 1 Wave 15B), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `ff280bc8…`), Python **46/46** (3.114 s; 25 skipped without pod5 corpus), `make lib-test` 13/13 (`build/libontzip.dylib` 10,285,676 B `35453c8a…`, `build/libontzip.a` 15,133,896 B `4d89b63d…`), `make linux` ok. Adds append-only ONTC v2 block codec `BLOCK_DNA_CM2 = 4` (`src/ffi/dnacm.c`) for DNA/FASTA candidate blocks ≥1 MiB (`DNA_CM2_MIN_BLOCK = 1_048_576`), a port of the B4 `cm_dna` context-mixing model (mask-aware skipnon, 3 logistic mixers, 2 APM/SSE stages, `hbits24`, 16/24-mer verified match model) with `DNA2_MAX_INFLIGHT = 2` (pthread gate; ~1.75 GB for two 873 MB model instances); codec 3 retained for <1 MiB candidates and old archives; old readers reject codec 4 cleanly (`corpus: invalid: bad block table entry`). 28 DNA blocks 50,827,639 → **50,462,587 B** (−365,052 B, −0.7182%), 1.737034 → 1.724558 bits/ACGT, all 28 smaller; 2-member FASTA archive 50,856,226 → **50,491,347 B** (−364,879 B, −0.7175%). 16-member archive re-created on the combined build: **1,583,780,097 B** sha256 `f06553d51c8909e81eb6616a64ce6fda468a4059391ecf5c9a19a2cdeb565d1b` (16 members, 3 refs, 174,436 chunks, 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM2; `blocks_comp` 1,583,246,506 B, metadata raw 1,958,481 / comp 533,495 B; −365,057 B vs baseline 1,584,145,154 B `d3d94ace…` = −365,052 B DNA blocks + −5 B metadata comp; 184 non-DNA block payloads byte-identical, metadata prefix before block table identical; create 910.34 s real / 3,472.54 user / 11.56 sys, max RSS 4,182,261,760 B; verify OK 16/16 768.80 s / 2,557.40 user / 5.87 sys, max RSS 3,253,960,704 B; old 15A binary `55fbf510…` rejects it cleanly; new binary decodes the baseline H2j codec-3 archive byte-exactly). Block-layout trade-off measured (single-block persistence rejected: 5.55×/4.05× create wall, 7.8× range latency, ~1 GB/stream RSS); default stays 8 MiB per-block codec 4. Full conformance matrix fresh on `ff280bc8…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T06:01:24Z–2027-01-02T09:01:05Z, merged 2027-01-02T09:13:32Z, host load 2.7–59 (2.67 at start, 2.81 at end; brief 59 spike at 08:16 from concurrent host activity, typical 3–20)): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=ff280bc8…`; all 135 Wave 15A/H2j entries present with identical decoded SHA-256 and identical container sizes (Wave 15B changes only ONTC block-codec selection for DNA blocks ≥1 MiB; conformance fixtures use no large ONTC DNA blocks); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `ff280bc8…` (2027-01-02T06:50:32Z–2027-01-02T07:02:56Z, 744 s, host load 4.8–8.3; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **41/41** probe results (40 Wave 15A probes + new `ontc_dna_cm2` probe: mixed codec-4/codec-3 archive, pure codec-4, small codec-3, `--no-dna-cm`, 7 valid ranges, 43 crafted payload/metadata/truncation mutations → 38 clean_fail / 5 accepted_valid / 0 mixed / 0 silent corruption, old-15A-binary rejection, old codec-3 archive decode/creation), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.18). x86-64 Linux runtime verified on GitHub Actions run 53266818886 (head `9cb42cd`, asset sha256 `ea16cc2b…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 53.5 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A/15B changes).

Earlier build (Wave 15A H2k final verification on `main` `27519fc` = FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28): `build/ontzip` **11,765,619 B** sha256 `55fbf510e275a1bf88653fcc3a290c2bf6b5155476c9e9bb4747475ec9c0ba36`, `build/ontzip-linux` **12,128,800 B** static x86-64 ELF sha256 `5b7ac6100e0726183ff3a015a7243d6f878bd148bcb3e802ab9b35ae6c7dd628`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test` **321/321** effectively (318 passed + 3 timeouts at `--timeout 120`, 240 s for the SME test, host load 30–37; the 3 timeouts — SME at 240 s and two `platform v2 bam2 real multi-block random access` tests at 120 s — all pass standalone at higher timeouts: SME 561 s at load 31–53, bam2 63 s and 24 s; 0 assertion failures), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `55fbf510…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,285,676 B `981be663…`, `build/libontzip.a` 15,119,360 B `4d973b51…`), `make linux` ok. Full conformance matrix fresh on `55fbf510…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T02:11:28Z–2027-01-02T05:26:50Z, merged 2027-01-02T05:39:17Z, host load 2.5–113 (peak from the concurrent 8T/4T conformance decoders; the device was offline 02:38–02:49 and 03:06–03:36, pausing the run)): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=55fbf510…`; all 135 H2j entries present with identical decoded SHA-256 and identical container sizes (no default changes; FQZ9 v3 is opt-in via `--ref`/`--paf`); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `55fbf510…` (2027-01-02T01:44:58Z–2027-01-02T02:09:54Z, 1,496 s, host load 11–52; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **41/41** (40 previous + new `fqz9_v3_paf` probe with 46 checks: good round-trip/verify/info/index/get-record/get-range, bad/false/stale PAF and `*AA`/`*aa`, wrong/missing reference SHA/contig/length, container and archive mutations, flag rejections, old-binary rejection), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.17). GRCh38 no-alt real-data verification (`GCA_000001405.15_GRCh38_no_alt_analysis_set.fna.gz` 872,949,833 B sha256 `fb4243eb…` → `.fna` 3,144,230,986 B sha256 `9cce8b92…`, 195 contigs; minimap2 2.31-r1302 `-x map-ont -t 4 -c --cs=short --secondary=no`; host load 12–52): gm24631 v3 **54,253,769 B** (7 blocks, 3.5285 b/base, -29.01% vs FQZ10 76,418,655 B; enc 71.69 s / dec 68.71 s, RSS 638,140,416 / 652,017,664 B) and hg002 v3 **4,146,680 B** (1 block, 6.1847 b/base; enc 13.74 s / dec 20.18 s, RSS 210,862,080 / 181,207,040 B), decoded SHA-256 = sources (`417e1b94…` / `03a16671…`), `verify` rc 0, `info --deep --ref` `payloads_verified=true`, `index build` 3,886 records, `get-record 100` / `get-range 1000000 4096` byte-exact; missing/wrong reference rejected cleanly (`reference required`/`reference open`/`SHA-256 mismatch`/`contig table mismatch`, rc 1, no output), old binary `846289b7…` rejects v3 (`BadVersion { version: 3 }`, no output; `verify` `bad_version`; `info --deep` `payloads_verified=false`), no-ref FQZ10 gm **76,418,655 B** `829aac1a…` byte-identical on old and new binaries. x86-64 Linux runtime verified on GitHub Actions run 53255358105 (head `66aa903`, asset sha256 `5b7ac610…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 56.0 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A changes).

Earlier build (Wave 13+14 H2j final verification on `main` `b2fbcf1` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-01, Blood v0.0.28): `build/ontzip` **11,699,123 B** sha256 `846289b729788c7bd3bd551674852a62136b9c55204fed88bad6128104c350a6`, `build/ontzip-linux` **12,054,816 B** static x86-64 ELF sha256 `3b53e1e7cbbe81cee62d8e4af1e9c807d792b35d9b00bc794ae59f85c6f9ada3`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **317/317**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `846289b7…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`), `make linux` ok. Full conformance matrix fresh on `846289b7…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T12:18:57Z–14:36:14Z, merged 14:48:17Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=846289b7…`; all 135 H2i entries present with identical decoded SHA-256 and exactly the 15 expected container-size changes (12 `integrated-cli-bam2-*` entries: tumor +123,217 B, normal +89,867 B, demo +81,585 B; 3 `integrated-cli-fastq-nn-*` entries: gm +1,548 B, zymo +1,559 B, 16S +1,560 B) plus updated `expected_bytes`; see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `846289b7…` (2027-01-01T12:18:57Z–12:49:54Z, 1,857 s, host load 85–200 from sibling threads; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 40/40 (38 previous + new `fqz10_sme_batch`, `bamz6_default_block`), audit 48 probes 47 ok / 1 info / 0 defects (46 previous + new `bam2_default_block_size`, `fqz10_sme_roundtrip`; the two H2i `info` probes `help_no_dna_cm` and `corpus_range_overflow` are now `ok`; only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.16). Combined 16-member ONTC archive on the final tree **1,584,145,154 B** sha256 `d3d94ace3c9eea359dabf966dde0be81394705db385debe96ab174220523455d` (16 members, 3 refs, 174,436 chunks, 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM; create 1,983.18 s real / 3,950.88 user / 35.22 sys, max RSS 3,239,575,552 B; delta vs H2i archive 1,583,848,593 B `90715720…` = +296,561 B from the 6 MiB BAMZ and T=128 FQZ10 defaults). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **1,251.63 s real / 2,739.04 user / 23.03 sys, max RSS 2,240,888,832 B** (13:58:29Z→14:19:21Z). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 34.74 s real / 119.08 user / 1.11 sys / 1,468,661,760 B RSS at `--threads 12` and 111.04 s / 109.27 / 0.93 / 393,527,296 B at `--threads 1`; `chr20.fna` (65,518,244 B) 8.62 s / 30.64 / 0.35 / 1,466,531,840 B at 12T and 29.35 s / 28.80 / 0.26 / 393,969,664 B at 1T; SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12/12) and full extracts of all 4 routed members are byte-identical to source (0.23–1.10 s per range, 4.59–10.72 s full extracts); full extracts of the 3 BAM members stream to SHA-256 = source (`demo.bam` 180.33 s, `demo_normal.bam` 123.41 s, `demo_tumor.bam` 181.59 s at 12T). BAM partial ranges (Wave 13A path): 8/8 byte-identical vs source slices (23.27–56.74 s for non-empty ranges, 0.17 s for empty/clamp; load 7–17), bad requests fail cleanly rc=1–2. Old reader `999bfd1d…` reads the archive (`corpus info` rc=0), extracts the 6 MiB BAM2 `demo.bam` member byte-exactly (69,977,139 B `c48afe5d…` = source, 256.33 s at 12T), and rejects the new FQZ10 T=192 zymo member cleanly (rc=1 `corpus: invalid: decode failed ... fastq-nn quality decode`); Wave 13A/14A readers also read `corpus info` rc=0. Feature verification on `846289b7…`: Wave 13A `corpus range` overflow → rc=2 `corpus: range overflow: offset + length exceeds u64`; `--help` lists `--no-dna-cm`/`--no-lzma`/`--threads`; BAM2 random-access slice `demo_tumor.bam` chr20:17350000-17360000 (raw BAM 7,238,414 B `d2e8bb65…`, 173 records) encodes to 1,817,130 B `6c726949…` (block_size 6,291,456) and decode, `bam2sam`, `get-block` 0+1 concat, `get-record` 4/4 and `get-region` (158 records, 6,698,010 B, `7e2980ea…`) are byte-exact. FQZ10 (Wave 14A): gm default T=128 **76,418,655 B** `829aac1a…` (10 blocks), `ONTZIP_SME=0` 76,417,107 B `30bbdffc…`, `ONTZIP_SME_T=16` 76,417,259 B `928feab1…` byte-identical to canonical T=16, decoded `417e1b94…` = source; zymo with model 155,010,632 B `548bb553…` (19 blocks, T=128), decoded `4fb5bda6…`; 16S with model 270,171,281 B `dc859bd0…` (33 blocks, T=128), decoded `d8ea3349…`; old T=4 containers decode byte-exact on old and new readers, new T=128/T=192 containers are rejected cleanly by the old reader. BAMZ v6 (Wave 14B): tumor 91,593,234 B `dbe4c1b1…` (62 blocks), normal 41,653,647 B `ae0403d0…` (27), demo 30,208,111 B `944a257a…` (21), decoded SHA-256 = raw BAMs (`a1258890…`, `656f95f8…`, `cdb6ed56…`); explicit `--block-size 32M` reproduces tumor 91,470,017 B `edb4dbbc…` and demo 30,126,526 B `5e95373f…`; old binary `999bfd1d…` decodes new 6 MiB containers byte-exactly and the new binary decodes old 32 MiB containers byte-exactly (H2j timings are load-confounded; use the low-load Wave 14B numbers). VCF4 re-measured: GIAB **20,599,877 B** `47738bb6…`, Tier1 **9,795,367 B** `486b74d6…`, SUP **19,668,485 B** `26cb077f…`, decoded SHA-256 = sources. x86-64 Linux runtime verified on GitHub Actions run 53137245545 (head `9b0c78a`, asset sha256 `3b53e1e7…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 57.6 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2j (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B changes).

Earlier build (Wave 14B BAMZ v6 6 MiB default + SME batch worker policy on `main` `3e25cad`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,699,123 B** sha256 `846289b7…`, `build/ontzip-linux` **12,054,816 B** static x86-64 ELF sha256 `3b53e1e7…`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **317/317**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `846289b7…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`), `make linux` ok.

Earlier build (Wave 14A FQZ10 SME batch-16 quality MLP path on `main` `8a3ae9e` = Wave 13A fixes on `b87af1e` = Wave 13C v1.0.1 release notes/changelog on H2i-verified `8e58609`; 2027-01-01, Blood v0.0.28): `build/ontzip` **11,699,123 B** sha256 `6e616b398ee7885fc76a3be1c245ed90b64faab9ddc513f5b4a4cac5974d9670`, `build/ontzip-linux` **12,054,688 B** static x86-64 ELF sha256 `afb330709a038a47cea6b77aad50e007891b37d641d9a2a5f283ec356efe8e54`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **316/316** (314 + 2 new Wave 14A tests; 313/316 without the pod5 corpus hardlink), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `6e616b39…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,219,436 B `84a60708…`, `build/libontzip.a` 15,013,008 B `871d82cd…`, `include/libontzip.h` 12,370 B `b4d57643…`), `make linux` ok. Wave 14A adds the runtime-detected Apple SME batch-16 quality MLP path to FQZ10 (`--codec fastq-nn`): on SME hosts with eligible models and inputs >=262,144 bases / >=64 reads, default `--threads 4` uses T=128 streams (8 workers) and `--threads 6+` T=192 (12 workers), with deterministic LPT read assignment for T>16; non-SME hosts/ineligible models/small inputs keep canonical T=clamp(threads,1,16) and byte-identical old containers. Measured on gm24631_271.fastq.gz (measurement build `9fc32514…`, fastq-nn sources identical to final `6e616b39…`, which reproduced the containers byte-identically): encode 137.07 -> 43.71 s (3.19x wall, 2.49x user CPU) and decode 124.14 -> 44.87 s (2.77x wall, 2.64x user CPU) at T=128, +1,548 B (+0.0020%) container growth (76,417,107 -> 76,418,655 B `829aac1a…`; T=192 76,419,465 B `b1000b66…`); zymo 155,010,632 B `548bb553…` (+1,559 B), 16S 270,171,281 B `dc859bd0…` (+1,560 B); decoded SHA-256 equals raw on all three; old T<=16 archives decode unchanged and old readers reject T>16 cleanly (`CodecError.Invalid`); FQZ9 v2 unchanged (gm v2 77,933,887 B `c94f1bb6…`); `tools/conformance.py` expected_bytes updated for SME-host T=128; full conformance matrix/red-team not re-run; see `docs/BENCHMARKS.md` §Wave 14A, `docs/RESULTS.md`, `docs/EXPERIMENTS.md`.

Earlier build (Wave 11+12 H2i final verification on `main` `8e58609`, build base `6d85ab1` = Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8` / Wave 10 H2h `3ecd996`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,666,019 B** sha256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`, `build/ontzip-linux` **12,048,096 B** static x86-64 ELF sha256 `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`), `make linux` ok. Full conformance matrix fresh on `999bfd1d…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T05:44:21Z–07:36:30Z, merged 07:36:57Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped (explicit `--experiment` selection of the 70 runnable experiments; the 31 non-runnable discovery entries H2h listed as skipped are not part of this run), **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=999bfd1d…`; all 129 H2h entries present with identical decoded SHA-256 and only the 9 VCF4 size changes (3 experiments × GIAB/SUP/Tier1) plus 6 added `integrated-cli-bam2-1t`/`integrated-cli-bam2-ref-1t` entries (3 bam corpora each; +102 edge checks, +6 extra checks); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `999bfd1d…` (2027-01-01T06:10:13Z–06:26:18Z, 965 s; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 38/38 (35 previous + new `ontc_dna_cm`, `vcf4_side_streams`, `ontc_bam_range`), audit 46 probes 43 ok / 3 info / 0 defects (2 new observations: top-level `--help` omits `--no-dna-cm`/`--no-lzma`; pre-existing `corpus range` offset+length u64 overflow trap at `src/corpus/cli.blood:220`, not fixed; see `docs/REDTEAM_WAVE4.md` §13.14). Combined 16-member ONTC archive on the final tree **1,583,848,593 B** sha256 `90715720e24c6bc036662fd60197c5bf6e7963d46b719add320da00a62ef4444` (16 members, 3 refs, 174,194 chunks, 212 blocks: 153 raw, 31 zstd, 0 LZMA, 28 DNA-CM; create 1,393.82 s real / 4,313.63 user / 17.50 sys, max RSS 4,540,497,920 B; delta vs Wave 12A archive 1,585,502,696 B `19d4e285…` = −1,654,103 B; vs Wave 11B baseline 1,588,552,216 B `41e44ef4…` = −4,703,623 B). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **2,362.71 s real / 5,452.64 s user / 14.91 s sys, max RSS 2,366,062,592 B** (06:07:41Z→06:47:04Z, load 15.62→26.92). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 41.08 s real / 132.69 user / 0.75 sys / 1,463,517,184 B RSS at `--threads 12` (load 21.79→22.59) and 113.41 s / 113.08 / 0.25 / 394,100,736 B at `--threads 1` (load 22.59→11.15); `chr20.fna` (65,518,244 B) 11.31 s / 35.36 / 0.48 / 1,466,499,072 B at 12T (load 11.15→11.70) and 29.57 s / 29.43 / 0.09 / 393,428,992 B at 1T (load 11.70→10.78); SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12 cases, load 10-24): all 12 byte-exact vs the original source file slice (4×64 KiB main ranges + 0+100 + 50,000,000+131072 + tail clamps 868 / 38,211 / 48,955 B + empty range 0 B `e3b0c442…` + 0+100); 0.17-1.43 s each, max RSS 57.5-346.8 MB. Full extracts streamed to SHA-256 for all 4 routed members match the source (`giab_hg001_happy.vcf.gz` 11.22 s / 359.6 MB RSS, `hg002_sup_wf_sv.vcf.gz` 4.53 s / 816.9 MB, `hg002_sv_tier1_v0.6.vcf.gz` 5.16 s / 305.9 MB, `chrom_acc_pba15156_pileup_A0.bed.gz` 8.96 s / 355.6 MB at `--threads 12`, load 6.75→7.58); full extracts of the 3 BAM members streamed to SHA-256 = source (`demo.bam` 271.30 s / 430.96 user / 1,257,865,216 B RSS, `demo_normal.bam` 233.47 s / 418.88 / 714,129,408 B, `demo_tumor.bam` 329.74 s / 623.29 / 918,110,208 B at `--threads 12`, load 7.58→2.39). BAM partial ranges (Wave 11B path) on the final archive: demo b3 211.76 s / 478.56 user / 770,293,760 B RSS (load 11.27→16.34); normal b0 227.71 s / 760.42 user / 476,299,264 B (load 16.34→15.54); tumor b3 412.72 s / 1,193.81 user / 690,667,520 B (load 15.54→43.91); demo boundary (blocks 0+1) 506.88 s / 752.93 user / 832,028,672 B (load 43.91→37.96); normal boundary 380.99 s / 686.42 user / 775,536,640 B (load 24.87→27.94); tumor boundary 395.94 s / 648.05 user / 1,145,143,296 B (load 27.94→11.09); demo empty 103.44 s / 103.14 user / 679,133,184 B (load 11.09→6.75); demo clamp 102.81 s / 102.56 user / 746,274,816 B (load 6.75→6.75). All 8 outputs byte-identical to the original `corpora/wave2/*.bam` slices (SHA-256 `1017f9a6…`, `941893a3…`, `f76bc4bc…`, `db391fa6…`, `ff5a79ec…`, `210a366a…`, `e3b0c442…`, `41f45e0c…`); bad requests (non-numeric offset/length, negative, missing member, 2^63 with len 0) fail cleanly rc=1-2. Note: the empty/clamp ranges take ~103 s single-thread CPU because `extract_range_ontz_bgzf` materializes the in-memory BAM reference from the ONTC ref member (`demo.fasta` 238 MB / `chr20.fna` 65 MB), which on the final tree are DNA-CM blocks (single-thread DNA-CM decode ~2.4 MB/s: 113.4 s for demo.fasta, 29.6 s for chr20.fna; LZMA in Wave 11B decoded in ~1.7 s). The range slice itself decodes only the overlapping BAM2 blocks; outputs are byte-exact. Wave 11B landing numbers were 86-330 s per range at load 4-26; H2i times are higher because of load 11-44 plus the DNA-CM ref decode. Old readers `bf2b6537…` / `86315f12…` / `4afd26f9…` / `2d1052a7…` reject the archive cleanly (`corpus: invalid: bad block table entry`). VCF4 re-measured on `999bfd1d…`: GIAB **20,599,877 B** (`de5edef1…`), Tier1 **9,795,367 B** (`acb72e39…`), SUP **19,668,485 B** (`787c06c9…`), decoded SHA-256 = source. `--no-dna-cm` chr20.fna archive 14,324,590 B `51045106…` (8 LZMA blocks, 0 DNA-CM; verify OK; extract SHA-256 = source). x86-64 Linux runtime verified on GitHub Actions run 53097702144 (head `dba7c88`, asset sha256 `cc915742…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 commands pass** (failures=0, 88.5 s; every size and SHA-256 matched the captured outputs; the `info` example now runs on `/tmp/ontz-qs/signal.ontz`; Python 46/46 tests). docs/RELEASE_NOTES_v1.0.1.md still describes the v1.0.1 candidate at `3ecd996` (tag/release pending; Wave 11+12 post-candidate changes are summarized in CHANGELOG.md and docs/RESULTS.md).

Earlier build (Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,666,019 B** sha256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`, `build/ontzip-linux` **12,048,096 B** static x86-64 ELF sha256 `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`), `make linux` ok. Adds ONTC v2 block codec `BLOCK_DNA_CM = 3` (`src/ffi/dnacm.c`) for DNA/FASTA blocks: blocks 0–27 LZMA 53,490,329 B → DNA-CM 50,827,639 B (−2,662,690 B, −4.9779%), 1.828031 → 1.737034 bits per ACGT base; full 16-member archive measured on `7c402ac` + Wave 12A **1,585,502,696 B** sha256 `19d4e2851d13ccd34d5f6c6b608aca105e5f2a21d8f1ecbe0ac9bc1dc676f009` vs Wave 11B baseline 1,588,552,216 B `41e44ef4…` = **−3,049,520 B (−0.1920%)** (vs Wave 11C 1,588,165,398 B `ad907ab8…` = −2,662,702 B; blocks 154 raw / 30 zstd / 0 LZMA / 28 DNA-CM; create 1,190.17 s real / 4,030.19 s user / 9.59 s sys, max RSS 4,605,132,800 B; verify OK 16/16 1,171.79 s real / 3,343.34 s user / 7.21 s sys, max RSS 3,760,013,312 B; `demo.fasta` extract 35.99 s / 1,470,152,704 B RSS at `--threads 12` and 100.07 s / 393,543,680 B RSS at `--threads 1`, `chr20.fna` 8.19 s / 1,466,548,224 B RSS at 12T and 25.94 s / 393,461,760 B at 1T, SHA-256 = source; old reader `86315f12…` fails cleanly `corpus: invalid: bad block table entry`). Wave 12B VCF4 side-stream and Wave 11B range decode landed concurrently; the combined final-tree archive was not re-created. Full conformance matrix, red-team refresh, and x86-64 Linux runtime verification were not re-run for Wave 12A (Wave 10 H2h / Wave 11A results remain the reference; superseded by the H2i final verification above).

Earlier build (Wave 12B VCF4 side-stream compression on Wave 11C ONTC probe fix `7c402ac`, 2027-01-01: VCF4 side-stream LZMA1 method 2 and container-wide side table method 4 (`FLAG_GLOBAL_SIDES`); on Wave 11C, Wave 11A fixes, Wave 11D Python libontzip backend, Wave 10 H2h; Blood v0.0.28): `build/ontzip` **11,616,147 B** sha256 `4afd26f97acdc276ab5bab287e529902df15aa0b7493e98189b7e6ad4adf60a1`, `build/ontzip-linux` **11,988,832 B** static x86-64 ELF sha256 `50b2c74b4c9d3c33ad0af4c7cd65d5a0e1d054f53ff807ecb63db49c27ebafb8`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **310/310**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `4afd26f9…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `081aeca1…`, `build/libontzip.a` 14,962,032 B `3050eb4d…`), `make linux` ok. VCF4 sizes: GIAB **20,599,877 B** (`de5edef1…`), Tier1 **9,795,367 B** (`acb72e39…`), SUP **19,668,485 B** (`787c06c9…`) = −1,645,312 B on the two SV VCFs (−5.29%) and −1,957 B on GIAB; old readers reject new containers cleanly (`CodecError.Truncated`/`Invalid`, exit 1). Full conformance matrix, red-team suites, and x86-64 Linux runtime verification were not re-run for Wave 12B (Wave 11A / Wave 10 H2h results remain the reference).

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

Previous build status (Wave 7C H2e final verification on main `428fc7e` =
Blood v0.0.28 upgrade on base main `ec03fac`: Wave 6A FQZ10 + Wave 6B BAMZ v5 + Wave 6C VCF4
+ Wave 6E ONTC v2 + Blood v0.0.26 upgrade + Wave 7A ONTC joint FASTQ+BAM recipe BFQ1 + Wave 6
H2d final verification + Wave 7C ONTC cross-member CRAM recipe `CRR1` + Blood v0.0.28
upgrade; H2e commit rebased onto `b9e9c2f` = Wave 8R docs on `6379e87` code; `build/ontzip` 11,333,923 B sha256 `8494d77e…`, `build/ontzip-linux`
11,699,040 B sha256 `65082148…` on `428fc7e` (byte-identical macOS rebuild on `6379e87`;
`make linux` on `6379e87` 11,700,128 B sha256 `b2883590…`; x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` (run 52866886525, 2026-12-31: asset sha256 verified, selftest 34/34, corpus selftest OK, legacy conformance 49/49, 7 byte-exact round-trips; first run 52817184646 failed 8/49 legacy fixtures before the x86-64 scalar-path fixes in `6379e87`); the `428fc7e` x86-64 Linux build `65082148…` was superseded after failing 8/49 legacy fixtures on x86-64); `blood check` ok,
`blood lint` 0 findings (1 advice), `blood test --timeout 120` 276/276, `selftest` 34/34,
legacy conformance 49/49 (15 legacy, 34 current); `blood pkg update` moved the `verify` pin to
`refs/tags/v0.0.28`; `blood rewrite --to 0.0.28 --from 0.0.26` reports 0 files would change;
encoder outputs byte-identical to the v0.0.26 build of the same tree on 28/28 A/B fixture/codec
cases + 11-member ONTC tiny archive 150,231 B `1a6d72ea…` verify OK 11/11 + corpus encodes
`signal_subset.ontr` 56,818,260 B `11f92265…`, `chrom_acc_576.pod5` 230,175,242 B `7955860b…`,
`demo.bam` `bam2 --ref chr20.fna` 37,069,172 B, `gm24631_271.fastq.gz` fastq 87,700,166 B
`8a86587e…`). Full conformance matrix fresh on `8494d77e…` (2026-12-30T20:55:45Z–23:00:28Z,
merged 2026-12-31T00:04:57Z): 64 experiments / 125 entries / 25 corpora, 0 failures, 0 probe
failures, 14 skipped, every entry `build_sha256=8494d77e…`, 34/34 key-size checks match. All
red-team suites fresh on `8494d77e…` (2026-12-30T19:04:57Z–19:18:51Z): 0 serious findings
(corrupt 15 codecs / 27,437 cases, 50 accepted_invalid bam2; fuzz 20 targets / 1,768 cases;
stream 21/21; cross_version 47/47; platform 32/32 with the new ONTC kind 7 `ontc_cram_recipe`
probe; audit 39 probes, 38 ok / 1 info / 0 defects). Key sizes re-reproduced on `8494d77e…`:
Wave 7C 16-member ONTC archive 1,610,350,362 B `0591251f…` and Wave 7A joint archive
107,161,847 B `aded78c0…` byte-identical; ONTC v2 1,724,511,114 B `678a5f92…` is the
historical `718cb91` baseline (BAMZ v4/VCF3/FQZ9) and is not byte-reproducible on current
writers. Finding D26 (fixed in Wave 8F): crafted ONTC metadata with out-of-bounds length fields traps
`bounds_check` in `open_archive` (pre-existing, not in the default suite; repro script in the
H2e report handoff). Previous build (Blood v0.0.26, 2026-12-30, main `13f6794` + Wave 7C ONTC
cross-member CRAM recipe `CRR1`; measured on Blood v0.0.26): `build/ontzip` 11,583,107 B
sha256 `3eba740b…`, `build/ontzip-linux` 11,681,008 B sha256 `d3791f60…`; `blood check` ok,
`blood lint` 0 findings (1 advice), `blood test --timeout 120` 276/276, `selftest` 34/34,
legacy conformance 49/49 (15 legacy, 34 current); full 16-member ONTC archive with the CRAM
recipe 1,610,350,362 B `0591251f…` = -114,160,752 B / -6.620% vs ONTC v2 1,724,511,114 B
`678a5f92…`, verify OK 16/16. Previous build (Wave 6 H2d on `f4d7613` = Wave 6 + Wave 7A, Blood
v0.0.26: `build/ontzip` 11,515,395 B sha256 `1378263d…`, `build/ontzip-linux` 11,572,696 B
sha256 `019cbbab…`) had conformance 125/125 entries and red-team 0 serious fresh on
`1378263d…`; superseded by H2e above).
Current codecs: FQZ10 (`--codec fastq-nn`, FQZ9 magic), BAMZ v6 (`--codec bam2`), VCF4
(`--codec vcf`), ONTC corpus layer (archive version 2 since Wave 8D: per-block zstd-19/LZMA
choice, compact metadata, ONTZ VCF4 routing) + Wave 7A `bam-fastq`/BFQ1 joint recipe + Wave 7C
`cram-recipe`/CRR1 cross-member recipe; FQZ9/BAMZ v4/v5/VCF3 payloads are historical/legacy
decode-only. Historical builds: Blood v0.0.28 upgrade on `ec03fac` (`build/ontzip` 11,333,923 B
sha256 `8494d77e…`, `build/ontzip-linux` 11,699,040 B sha256 `65082148…`); Blood v0.0.26 upgrade on `88c67fb` (`build/ontzip` 11,482,227 B
sha256 `30f2587b…`, `build/ontzip-linux` 11,528,344 B sha256 `a0bd169e…`, `blood test`
272/272); Wave 6B+6C integrated on `a88e33e`
(`build/ontzip` 11,547,859 B sha256 `712ef227…`, `build/ontzip-linux` 11,660,592 B sha256
`0ef2c2fe…`, `blood test` 271/271, legacy 49/49); Wave 6B isolated on `718cb91` + BAMZ v5
(`build/ontzip` 11,382,147 B sha256 `8aea0691…`, `build/ontzip-linux` 11,465,488 B sha256
`3e4672f4…`, `blood test` 268/268, legacy 48/48); Wave 5 H2c on `718cb91` (`dedfa4da…` /
`d7f5c97c…`, conformance 125/125 entries on `dedfa4da…`, red-team 0 serious, legacy 48/48).
Describes the landed ONTZ v1
container, codec registry, signal/FASTQ/BAM/CRAM/FAST5/SLOW5/VCF/BED codecs, platform v2
(`.oidx` v2, streaming paths, PQT0 routing), ONTC corpus layer, FQZ9 fastq-nn codec (codec 12,
payload magic `FQZ9` v1/v2, registry format_version 2; Wave 6A FQZ10 SMix2 sequence coder +
LZMA model section, same FQZ9 magic/version), SF v3 signal codec, decode-only legacy
paths (FQZ6, VCF1/VCF2, BEDZ v1, BAMZ v2/v3/v4/v5, SF01 v1, SFMD v2), streaming pipeline, memory behaviour, and error handling. The full
payload compatibility matrix and policy are in [COMPATIBILITY.md](COMPATIBILITY.md). Every number here was measured on the corpus in
[BENCHMARKS.md](BENCHMARKS.md); the hypothesis ledger is [EXPERIMENTS.md](EXPERIMENTS.md).

## 1. Overview

ONTZ is a block-oriented lossless compressor for Oxford Nanopore data:

- **Signal** — ONTR v1 raw int16 current traces (from POD5 via `pod5-to-ontr`), native
  FAST5 (F5Z2/F5Z3), and native SLOW5/BLOW5 (B5Z2/B5Z3).
- **FASTQ** — 4-line basecalled reads.
- **Aligned reads** — BAM (BAMZ v1 rANS fast path, BAMZ v6 AUX_MM predict-from-SEQ + quality model v5 + LZMA global
  AUX + reference-aligned soft clips + columnar v5 sections) and native CRAM v3.1 v2
  (`--codec cram`, SAM output).
- **Container (ONTZ v1)** — independent blocks, per-block CRC32C + XXH64, optional index footer,
  stdin/stdout streaming with bounded in-flight memory, parallel block encode/decode.

```
raw input (ONTR / FASTQ / bytes)
  -> BlockReader (record-aligned blocks, <= block_size)
  -> parallel encode (codec dispatch by file/block codec ID)
  -> block frames (OBLK + checksums)
  -> ONTZ v1 stream (header + blocks + OIDX footer)
  -> decode: dispatch by block codec ID + payload magic
  -> verify comp CRC32C, raw CRC32C, raw XXH64
  -> exact original bytes
```

## 2. Container format (ONTZ v1)

All integers little-endian. The implementation in `src/container.blood` is authoritative; the
corrections below supersede earlier SPEC prose.

### 2.1 File header (16 bytes)

| Offset | Size | Field | Notes |
|---:|---:|---|---|
| 0 | 4 | magic | `"ONTZ"` |
| 4 | 1 | version | `1` |
| 5 | 1 | codec | `0` STORE, `1` SIGNAL, `2` FASTQ, `3` DELTA, `4` POD5, `5` BAM, `6` VCF, `7` BAM2, `10` BED, `11` CRAM, `13` SIGNAL_SF, `255` auto |
| 6 | 2 | flags | bit 0 = `FLAG_INDEX` (index footer present); `enc` always writes `flags = 1` |
| 8 | 4 | block_size | nominal raw bytes per block, `1024..67108864` (64 MiB) |
| 12 | 4 | header_crc32c | **CRC32C of the first 12 bytes** (offsets 0..11) |

### 2.2 Block frame (40-byte header + payload)

| Offset | Size | Field | Notes |
|---:|---:|---|---|
| 0 | 4 | magic | `"OBLK"` |
| 4 | 1 | codec | `0` STORE, `1` SIGNAL, `2` FASTQ, `3` DELTA, `4` POD5, `5` BAM, `6` VCF, `7` BAM2, `10` BED, `11` CRAM, `13` SIGNAL_SF |
| 5 | 1 | flags | bit 0 = `BLOCK_FLAG_RECORD_ALIGNED` (block ends on a record boundary) |
| 6 | 2 | hdr_len | `40` |
| 8 | 4 | seq | block sequence number, starting at 0 |
| 12 | 4 | raw_len | uncompressed bytes in this block |
| 16 | 4 | comp_len | compressed payload bytes |
| 20 | 4 | raw_crc32c | CRC32C of the raw block bytes |
| 24 | 4 | comp_crc32c | CRC32C of the compressed payload |
| 28 | 8 | raw_xxh64 | XXH64 of the raw block bytes |
| 36 | 4 | header_crc32c | **CRC32C of the first 36 bytes** (offsets 0..35) |

Payload follows immediately (`comp_len` bytes). Decoder verifies `comp_crc32c` before decoding
and `raw_crc32c` + `raw_xxh64` after decoding.

**`raw_len` validation.** `decode_block_owned`/`decode_block_slice` reject `raw_len` above
`MAX_DECODE_RAW = MAX_BLOCK_SIZE + 4_194_304` before allocating. Container decode additionally
requires `raw_len <= block_size`, except that record-aligned blocks may extend by up to
`ONTR_EXTENSION_CAP = 4_194_304` bytes (`block_raw_len_ok`). A 40-byte file requesting 256 MB
fails with `CodecError.Invalid { reason: "raw length exceeds block size" }` at ~2.5 MB RSS.
For ONTR streams with a single record larger than the requested block size, the encoder raises the
file header `block_size` to cover the largest record (capped at `MAX_BLOCK_SIZE = 64 MiB`) and
stops accumulating before a block would exceed `block_size + 4 MiB`; streaming stdin/FIFO input
uses `MAX_BLOCK_SIZE` as the header `block_size` when the largest record is unknown.

### 2.3 Index footer (file mode, `FLAG_INDEX = 1`)

```
magic "OIDX" (4) | n_blocks u64
entries[n_blocks]: offset u64 | comp_len u32 | raw_len u32 | raw_crc32c u32 | codec u8 | flags u8 | reserved u16
footer_crc32c u32 | total_len u64 | magic "ONTZEND1" (8)
```

Entry size 24 bytes. `info` validates the file header CRC, block header CRCs/sequence/offsets,
and footer CRC/entries (including `flen == file_size - footer_offset` before any addition), but
does not read block payloads. A stream-mode file (`flags = 0`, no footer) is scanned sequentially
and reports `footer: absent`; the current `enc` always writes the footer, even to stdout.

### 2.4 Limits

- `block_size`: 1024 .. 67,108,864 (64 MiB). Default 8,388,608 (8 MiB); BED defaults to
  33,554,432 (32 MiB) via `effective_block_size`.
- `--threads`: 1..64 (default 4).
- ONTR/FASTQ blocks extend to the next record boundary and set `BLOCK_FLAG_RECORD_ALIGNED`;
  BED blocks split at line boundaries (block 0 carries leading header lines). CRAM blocks split
  the CRAM stream into raw chunks of `block_size` bytes (default 8 MiB; `raw_len == comp_len`,
  flags 0) and are sequential.
- Blocks are independent: predictor state, probability tables, and checksums never cross blocks,
  with one explicit exception: VCF4 persistent stream models share adaptive model state across
  blocks on the same stream (`seq % 8`, `FLAG_STREAM_MODEL`). Sparse VCF4 blocks (< 8,192
  records) use fresh models, set `FLAG_STREAM_SPARSE`, and reset stream state; random access to a
  dependent VCF4 block replays its same-stream predecessors. Block 0 of a SIGNAL/FASTQ stream
  carries the file-level header (ONTR 16-byte header or FASTQ record structure); later blocks are
  headerless slices.

## 3. Codec interface and registry

Each codec module exposes:

```
pub fn encode_into(raw: [u8], mut out: Bytes) fails { CodecError }
pub fn decode_into(comp: [u8], raw_len: u64, mut out: Bytes) fails { CodecError }
```

`src/codec.blood` holds the registry and block dispatch; `src/codec_glue.blood` is generated by
`make sync-codecs` and wires signal modes 0–9 and header-aware variants (the generator also emits
the `signal_decode` capability needs for the SCM3/SCM2 C kernels). `src/signal/codec.blood`
and `src/fastq/codec.blood` dispatch on payload magic so `dec` needs no codec flag.

### 3.1 Codec IDs

| ID | Codec | Payload magics | Notes |
|---:|---|---|---|
| 0 | STORE | none | raw bytes |
| 1 | SIGNAL | `SEDG`, `SCM1`, `SCM2`, `SCM3`, `SLVL`, `SFSH`, `SDW1`, `SFST`, `FST2`, `SKAL` | ONTR v1 input; magic selects decoder; `SKAL` decode-only |
| 2 | FASTQ | `FQZ1`, `FQZ4`, `FQZ3`, `FQZ5`, `FQZR`, `FQZ2` | 4-line FASTQ input; `FQZ4` v1 and `FQZ2` decode-only |
| 3 | DELTA | none | generic byte/word delta fallback |
| 4 | POD5 | `P5MD`, `P5SG`, `P5FB` | native `.pod5` container; file header uses container codec 1 |
| 5 | BAM | `BAMZ` | native BAM/SAM codec (v1 rANS fast path) |
| 6 | VCF | `VCF4`, `VCF3`, `VCFR`, `VCF1` | VCF4 current (8 persistent stream models, sparse-block reset) + `VCFR` fallback; `VCF3` v1 and `VCF1` magic (legacy VCF1/VCF2) are decode-only |
| 7 | BAM2 | `BAMZ` | BAMZ v6 current (payload version 6); v2/v3/v4/v5 legacy decode-only |
| 8 | FAST5 | `F5Z2`, `F5Z3` | native FAST5 whole-file codec; format ID `FORMAT_FAST5 = 10`; blocks are STORE chunks of the inner F5Z2/F5Z3 stream (mapping A); sequential |
| 9 | SLOW5 | `B5Z2`, `B5Z3` | native SLOW5/BLOW5 whole-file codec; format ID `FORMAT_SLOW5 = 11`; blocks are STORE chunks of the inner B5Z2/B5Z3 stream (mapping A); sequential |
| 10 | BED | `BEDZ` | BEDZ v2 current (rich models, derived rules); v1 legacy decode-only; format ID `FORMAT_BED = 8` |
| 11 | CRAM | `CRAM` | native CRAM v3.1 v2 stream (BAM -> CRAM, SAM output); format ID `FORMAT_CRAM = 9` |
| 12 | FASTQ_NN | `FQZ9`, `FQZ6` | FQZ9/FQZ10 current neural-quality FASTQ archive (SMix2 sequence flag + LZMA model section; archive magic FQZ9 v1/v2; old SMix/zstd sections decode); FQZ6 legacy decode-only; format ID `FORMAT_FASTQ = 2`; blocks are STORE chunks of the archive (mapping A); sequential |
| 13 | SIGNAL_SF | `SF01`, `P5MD`, `SFMD`, `P5SG`, `P5FB` | SF neural signal codec (ONTR + POD5); format ID `FORMAT_GENERIC = 0` |

`FileCodec = u8 where self <= 13 || self == 255`, `BlockCodec = u8 where self <= 13`, and
`IndexEntry.decode` accepts codec `<= 13`; existing invalid-codec tests use 14.

### 3.2 Signal modes and CLI aliases

| Mode | CLI `--codec` / `--signal-mode` | Payload magic | Dispatch |
|---:|---|---|---|
| 0 | `signal` / `max` (default for `--codec signal`), `signal-kalman`/`signal-max` | `SEDG` (< 24 MiB), `SCM3` (≥ 24 MiB) | `SCM_MIN_BLOCK = 25,165,824` |
| 1 | `auto` default, `signal-fast` / `fast` | `SDW1` | dwell |
| 2 | `signal-rice` / `rice` | `SFST` | Golomb-Rice |
| 3 | `signal-levels` / `levels` | `SLVL` | 540-context rANS |
| 4 | `signal-speed` / `speed` | `SFSH` (rANS compact) | fast decode |
| 5 | `signal-speed-rice` / `speed-rice` | `SFSH` (Rice) | fastest decode |
| 6 | `signal-edge` / `edge` | `SEDG` | explicit edge-aware Kalman |
| 0 | `signal-scm` / `scm` | `SCM3` (alias for max mode; `SCM1` decodable only) | `SEDG` < 24 MiB / `SCM3` ≥ 24 MiB |
| 9 | `signal-fst2` / `fst2` | `FST2` | fast high-ratio tier (EWMA + 24 contexts + 144-symbol rANS; 8 MiB default blocks) |

`--codec auto` on ONTR selects mode 1 (`SDW1` dwell). All signal aliases write container codec ID
`SIGNAL = 1`; the block payload magic selects the decoder. `SKAL` containers still decode but the
current CLI encoder no longer emits `SKAL`. Last flag wins (`--codec signal --signal-mode fast` =
dwell).

### 3.3 FASTQ dispatch

| Block size | Codec | Payload magic |
|---|---|---|
| < 16 MiB (default 8 MiB) | FQZ1 (FASTQ A columnar rANS) | `FQZ1` |
| ≥ 16 MiB (`OVL_THRESHOLD = 16_777_216`), template-header inputs | FQZ4 v2 (static rANS; v1 cm decode-only) | `FQZ4` |
| ≥ 16 MiB, non-template/non-conforming fallback | FQZ3 (FASTQ E hierarchical pruned) | `FQZ3` |
| legacy decode | FQZ2 (fq-compete) | `FQZ2` |

FQZ4 v1 (cm) won at 16 MiB (83,059,897 B), 32 MiB (82,764,716 B), and 64 MiB (82,311,743 B) vs
FQZ1 (87,277,203 / 86,969,362 / 86,091,467 B) and FQZ3 (86,521,250 / 85,690,004 / 85,036,759 B),
but runs at 3.3–4.0 MB/s with 1.29–1.44 GB RSS; it is historical/decode-only. Current
`--codec fastq --block-size 64M` emits FQZ4 v2 (85,626,905 B), and FQZ10 (`--codec fastq-nn`,
FQZ9 magic) is the current best FASTQ codec (76,417,107 B = 4.9697 b/base; FQZ9 77,103,847 B =
5.0144 b/base historical). The default 8 MiB streaming path
keeps FQZ1 (87,700,166 B, 424 MB/s 1T / 26.5 MB RSS). FQZ3 loses 122,831 B vs FQZ1 at 8 MiB and
is slower (54/61 vs 154/343 MB/s) with higher RSS; it remains the fallback/decode path for blocks
≥ 16 MiB when FQZ4 cannot be used.

### 3.4 BED dispatch

`--codec bed` writes container/block codec ID `BED = 10` and payload magic `BEDZ` version 2;
`--codec auto` detects plain BED, `.bed.gz` and BGZF via `peek_is_bed` and selects `CODEC_BED`
(format ID `FORMAT_BED = 8`, `auto_preferred(FORMAT_BED) = CODEC_BED`). `--codec bed` defaults
to 32 MiB blocks (`effective_block_size` maps the 8 MiB default to 33,554,432); blocks split at
line boundaries and block 0 carries leading header lines. BEDZ v2 adds rich models (BED3 START
context, end-derived DNA START, 186,624-context DNA, DNA_ALT paired alt column, order-2 DICT,
derived `D_SUB2`/`D_SUB3`/`D_PCT`, gap mode selection, `RICH_MIN_LINES = 100,000` per block).
gzip/BGZF input is decompressed in-process by the self-contained RFC 1951/1952 inflater in
`src/bed/gz_ffi.c` (no zlib headers/libz) and stored decompressed; `dec` emits plain BED
(logical lossless, not byte-identical `.bed.gz`). Legacy BEDZ v1 archives decode
(decode-only); BEDZ v2 is current.

### 3.5 BAMZ v4/v5/v6 dispatch

`--codec bam2` writes container/block codec ID `BAM2 = 7` and payload magic `BAMZ` version 6
(`src/ffi/bamz2.c`, `src/ffi/bamz2_common.h`, `src/ffi/bamz2_bam.h`, `src/ffi/bamz2_feat.h`,
`src/ffi/bamz2_model_v5.h` 1,134,384 B; `src/ffi/bamz2_model.h` 1,134,384 B remains v4 for
legacy decode; `src/bam/v2.blood`). BAMZ v4 adds a 640×2 int8 MLP quality
model (111 v2fix features) and the `B4` container: `B4` + `nblocks` u32 + per block `[raw_len
u32, comp_len u32, payload]`; block 0 payload embeds the global section after header/ref
(`PFLAG_GLOBAL = 8`, `nblocks` in header reserved u16 at offset 6, `u32 glen` + global
section); global section = `u32 5` + five AUX streams `[total, clen, method, bytes,
lens[nblocks]]` + dedupe plan `[n_plan, raw_len, clen, method, bytes]` (`AUX_GLOBAL_METHOD =
5`). Global AUX streams (MM/MD/ML/REST/STRUCT) and the cross-block SEQ/QUAL dedupe plan are
compressed once across all blocks; the decoder post-pass reconstructs SEQ/QUAL across blocks.
Payload version bumped 3 -> 4; legacy v2/v3 blocks decode (decode-only) alongside v4/v5.
BAMZ v5 (Wave 6B) keeps the B4 container and 640×2 model shape, embeds a 50k-step retrained
model (`bamz2_model_v5.h`), adds global AUX method 2 LZMA (`sf_lzma_alone_compress_ex`),
v5 columnar META, bit-packed NAMES, op-first CIGAR with per-record skip of the last
query-consuming op length for `l_seq > 0`, v5 SEQ contexts, and reference-aligned soft-clip
method 2 (shared k=13 count-sort index built once per container encode, banded alignment band
24, Kadane segment selection >=70% identity/min 16 bp recursion/min 64 bp emission, range-coded
M/I/D + match/mismatch + mismatch/literal bases, zstd-19 metadata and packed literal nibbles;
decoder rebuilds the clip nibble buffer without an index). Payload version 4 blocks load the
embedded v4 model in block/global/container decode (including batched SME decode).
BAMZ v6 (Wave 8C) keeps the B4 container, model v5, and v5 sections, and replaces the
AUX_MM section with an `MM6` v1 predict-from-SEQ codec: header table of MM tag prefixes
(`C+h?`, `C+m?`), `n_tokens` u32, per-record meta tokens (kind 0 predicted from the record's
SEQ, kind 1 raw exception, kind 2 predicted from a same-name primary record's SEQ including
hard-clipped/`L=0` and cross-block primaries stored as a global record index), exception
stream, and per-block streams concatenated in the global AUX. Prediction computes CpG deltas
from SEQ (revcomp when flag 16, dropping a trailing CpG when the read ends `CG`); the decoder
recomputes MM strings from SEQ, defers kind-2 tokens until container decode
(`mm_apply_deferred`), and random access resolves primary blocks via
`bamz2_block_primaries` + `prim_buf`. v5 MM payloads stay decode-only.
`decode_block_public` decodes block 0 only; multi-block containers decode via
`decode_block_with_global`/`decode_container_raw` (block 0 global AUX + cross-block dedup; blocks
> 0 decode standalone by reading block 0 plus any primary blocks they reference). BAMZ v6
(`--codec bam2`) default block size is 6 MiB since Wave 14B (`DEFAULT_BAM2_BLOCK = 6_291_456` in
`src/bam/v2.blood`; `effective_block_size(requested, explicit)` honors an explicit `--block-size`
verbatim and maps only the generic unset 8 MiB request to the 6 MiB default; `--profile
max`/`archive` explicitly select 32 MiB). BAMZ v1 (`--codec bam`) keeps the 32 MiB default
(`DEFAULT_BAM_BLOCK = 33_554_432`, mapped from the generic 8 MiB default by
`bam.stream.effective_block_size`). ONTC BAM2 members follow the 6 MiB default unless
`--codec-block-size` is given. The SME batch decoder uses
`nw = clamp(ceil(nblocks / 16), 2, nt)` batch workers so every worker's 16-lane SMOPA pass is
full (at least two workers). The historical 32 MiB containers remain readable and
`--block-size 32M` reproduces their bytes. Historical Root CLI (32 MiB blocks, 4T): v6 tumor **91,470,017 B** (12 blocks, 3.2596 b/base, -0.9965% vs same-build v5 92,390,658 B; normal 41,563,780 B, demo 30,126,526 B); v5 historical **92,389,944 B** (12 blocks, 3.2924 b/base, -16.17% vs CRAM v3.1,
-1.23% vs v4 93,540,363 B, -2.76% vs BAMZ v3; normal 41,968,121 B, demo 30,354,204 B); v4 historical
numbers: tumor 93,540,363 B (12 blocks, 3.3334 b/base, -15.13% vs CRAM v3.1, -1.55% vs
BAMZ v3; Wave 2E enc 1,335 s / dec 1,023 s under load 25–35; Wave 5B enc 175.6 s / 2.176 MB/s
(190.4 s / 2.007 MB/s under load 46–65), dec 433.6 s / 0.881 MB/s under load ~19; quiet rebase
build `6a2cf23` load ~2–5: enc 138.3 s / 2.762 MB/s, dec 354.3 s / 1.078 MB/s; decoded
uncompressed BAM SHA-256 `a1258890…` matches
handoff target, `samtools view` matches original BGZF input). Handoff 32 MiB-block reference
sizes: 93,539,649 / 42,464,759 / 31,230,367 B (tumor / normal / demo; root containers +714 /
+322 / +266 B). Wave 5B adds runtime-detected SME SMOPA quality-model GEMMs (16×16×4
int8→int32, repacked weights, NEON SDOT fallback on non-SME), 16-position encode batching, and
cross-block decode batching (C = blocks per thread, up to 16; tumor 12 blocks/4T → C=3) writing
directly into the caller output with in-place global AUX slices; output bytes are unchanged.

### 3.6 FQZ9 dispatch

`--codec fastq-nn` (alias `fqz9`) writes container codec ID `FASTQ_NN = 12`, format ID
`FORMAT_FASTQ = 2`, payload magic `FQZ9`, sequential. `src/fastq/nn_codec.blood` builds a
whole-file archive (magic `FQZ9`, version 1, varints, FQZ5 tokenized header + raw SMix sequence
+ learned int8 embedding-MLP quality coder over 160 causal features with dim2n embeddings and
6-bit per-table embedding quantization, 64-bit range coder with 20-bit frequency totals + zstd
-19 model section) and wraps it in ONTZ mapping A: blocks are `CODEC_STORE` chunks of the
archive (chunk size = `block_size`, default 8 MiB), flags 0, `raw_len = comp_len = chunk len`,
`raw_crc32c = comp_crc32c = CRC32C(chunk)`, `raw_xxh64 = XXH64(chunk)`, footer index. Decode
concatenates the STORE chunks and decodes the archive. Default model
`models/gm_fast2_dim2n_h192_all.bin` is embedded in C (`src/ffi/fqz9_model.h`, 503,093 B raw);
`--model` selects `models/zymo_fast2_dim2n_h192_all.bin` or
`models/16s_fast2x2_h192_all.bin`; FQZ8 fast2 models (same FQ8M format) remain loadable.
Quality coder: `src/ffi/fqz9_qual.c` with `model.h`/`featstate.h`/`featstate_split.h`/
`fast_split.h`/`rc.h`; T (1..255) is stored in the archive and used by decode. Wave 14A adds an
Apple SME batch-16 MLP path (`svmad`/`smopa`-based kernels, per-worker pack scratch, 16-position
batching, row-88 fused FMA tail) for eligible models (2x192 MLP, `Dpad` 4..640 multiple of 4)
and inputs >=262,144 bases / >=64 reads: T = 16 x min(12, 2 x clamp(threads,1,16)) capped to
`floor(n_reads/16)x16` and 255 (minimum 64; default `--threads 4` -> T=128, `--threads 6+` ->
T=192), with deterministic LPT read assignment for T>16; T<=16 keeps the canonical contiguous
split. Non-SME hosts/ineligible models/small inputs keep T=clamp(threads,1,16) (default 4 ->
T=4, byte-identical old archives). Decode uses the SME batch path when T>=64 on an SME host
with an eligible model (or `ONTZIP_SME_T` forces a stream count), else NEON/scalar fallback;
`ONTZIP_SME=0` disables the SME path on encode and decode. On NEON hosts, streams with at least 4096 bases run a two-thread pipeline per stream
when the host has idle cores (`getloadavg(1) + 2T <= online CPUs`; `ONTZIP_SPLIT=1/0` forces
on/off): a helper computes sequence-only features (`SeqState`) and the `W0_seq` half of layer
0 into a 1024-entry ring (main releases in batches of 256), while the main thread computes
quality features (`QualState`), the `W0_qual` half, layers 1/2, `logits_to_freq` and the
range coder; T streams therefore use up to 2T worker threads when enabled, while the archive
format and bytes are unchanged. Under host load the gate falls back to the original
single-thread-per-stream path so concurrent workloads are not starved. Non-NEON builds
(`make linux`) always use the original path (`FAST_SPLIT_AVAILABLE=0`). Whole-file in memory;
`--ref`/`--index` rejected; gzip input rejected (pipe `gzip -dc`); `build_record_index` rejects
codec 12 (`Unsupported`); `Reader.read_range` rejects codec 12 (`Invalid`); `verify` verifies
STORE chunks then decodes the archive (`raw_bytes` = decoded FASTQ length); `info --deep`
decodes the archive for FASTQ `records`/`bases` and reports `format.payload_magic=FQZ9`,
`codec_counts.fastq_nn` (mapping A blocks are STORE, so `store=N`, `fastq_nn=0`). Legacy
FQZ6 archives decode (decode-only; embedded model, no external model file needed). Current FQZ10
results (Wave 6A): gm 76,417,107 B (4.9697 b/b), zymo 155,009,073 B (3.9033 b/b), 16S
270,169,721 B (4.2164 b/b); historical FQZ9: gm 77,103,847 B (5.0144 b/b), zymo 155,630,021 B
(3.9190 b/b), 16S 287,299,511 B (4.4838 b/b).

### 3.7 SF neural signal dispatch

`--codec signal-sf` (alias `sf`) writes container/block codec ID `SIGNAL_SF = 13` and format ID
`FORMAT_GENERIC = 0` (`src/signal/sf/{sf,codec,container}.blood`, C codec in
`src/ffi/sf_{common,s2_consts,pred,feat,codec,api,api_impl,block_impl,lzma}.{c,h}`, vendored
LZMA SDK in `third_party/lzma-sdk/`, models in `src/signal/sf/models/`). ONTR containers use
`SF01` blocks (version 2: 36-byte header with flags, model_len, lr_x, decay_x, bias_mode,
ad_lr_w_x1e9, ad_group_mode + optional model pack + optional 2304-byte eb table + optional
16-byte ONTR header + 54-byte meta × n + 8-byte params × n + rc/eb/x0 length tables +
streams); block 0 carries the model, eb table, and ONTR header, later blocks carry none;
default block size 64 MiB. POD5 containers use `P5MD` block 0 (v1 raw or v2 zstd wrapper),
`SFMD` model block (version 3: 32-byte header with model_len, lr_x, decay_x, bias_mode,
ad_lr_w_x1e9, ad_group_mode, model pack), `SFEB` eb-table block (version 1, 2304 bytes),
`P5SG` signal blocks (version 2: 16-byte header + zstd-19 compressed SFB1 header + streams,
falling back to version 1 when compression does not help), and `P5FB` fallback blocks; the
P5MD blob table `reserved` u16 stores the VBZ version (0 current, 1 legacy 1.5.0); default
block size 8 MiB (raised to the P5MD metadata length when larger). Model packs use codec 0
(raw), 1 (zstd-19), or 2 (vendored LZMA_Alone, 5-byte props + 8-byte LE size + stream; picked
when smallest). The model is embedded in the bitstream (`dec` needs no `--model`); `enc`/`bench`
require `--model` and accept `--sf-lr`, `--sf-decay`, `--sf-ad-lr-w` (0..1, stored ×100000 or
×1e9), `--sf-bias-mode` (0..23), and `--sf-ad-group-mode` (-1..23). Decoders accept SF01
version 1/2, SFMD version 1/2/3, model codecs 0/1/2, and P5SG version 1/2.
`info` prints SF metadata and `--json`; `info --deep` is rejected (exit 2). `bench --codec
signal-sf` encodes 1T and NT, checks container byte-identity, decodes both, verifies round-trip.
SF encode/decode require file paths (stdin rejected) and write atomically. Block-level
`decode_into` decodes only SF01 block 0; later SF01 blocks and POD5 blocks are not
standalone-decodable; `verify`/random access are not supported for multi-block SF containers.
Results (v3 codec; Wave 5D 2026-12-29, 4T for the three smaller runs, 8T for plasmid v3;
host load 23–96; all SHA-256 verified; pre-Wave 5D baseline in parentheses):
`signal_subset.ontr` ss_128 **55,669,815 B** (6.4454 b/s, -6.95% vs VBZ, -0.75% vs SCM3;
container SHA `3b5c1310…` identical to baseline; 33.5 s enc / 113.5 s dec wall, 61.0 / 58.8 s
user; baseline 12.7 / 13.6 s at load 5–7); `plasmid_556.pod5` fast64 **502,486,508 B**
(6.1454 b/s, -9.30% vs VBZ, -1.80% vs SCM3; container SHA `82efc046…` identical; 435 s /
194 s wall, 322.5 / 303.1 s user; baseline 80.3 / 85.8 s at load 5–7); `chrom_acc_576.pod5`
chrom_128 **226,750,552 B** (6.4155 b/s, -7.37% vs VBZ, -1.12% vs SCM3 64M; container SHA
`82308e1b…` identical; 343 s / 158 s wall, 244.4 / 228.4 s user; baseline 52.9 / 53.2 s at
load 5–7); `plasmid_556.pod5` v3 384×3 (`model_plasmid_v3.sfm`, ad_lr_w 1e-6, ad_group_mode 1)
**498,773,529 B** (6.09998 b/s, -9.97% vs VBZ, -2.53% vs SCM3, -0.74% vs v2 fast64; 93 blocks;
container SHA `8146a4c7…` identical; 1209 s enc / 1072 s dec wall under load 32–90,
4379 / 4264 s user = 2.39 / 2.45 MB/s raw signal at 8T-equivalent; baseline 2889.1 / 2873.7 s
= 0.454 MB/s at load 5–7). QAT 384×3 full-corpus plasmid not rerun (tiny fixture round-trip +
model selftest pass; prototype 500,577,583 B).

### 3.8 CRAM dispatch

`--codec cram` writes container/block codec ID `CRAM = 11`, format ID `FORMAT_CRAM = 9`, payload
magic `CRAM` version 3, sequential. `src/cram/{cram.blood,stream.blood,cram_native.c,
cram_codecs.c,cram_codecs.h,cram_tok3.c,cram_md5.c,cram_gzip.c}` implement BAM -> CRAM v3.1 in C
(no htslib) and CRAM -> SAM. Blocks store raw CRAM chunks (default 8 MiB, `raw_len == comp_len`,
flags 0); `dec --ref` concatenates chunks and decodes CRAM -> SAM directly to the output path
(atomic temp + rename). External CRAM is auto-detected by `CRAM` magic; CRAM input is
decode-only; encode requires a BAM file path and `--ref`; decode requires `--ref`. `info` shows
`codec: cram (11)` and `cram=` in `codec_blocks`; `verify`, `index build/show`, `bench --codec
cram` work. CRAM decode supports block methods 0/1/2/3/5/8 (bzip2/lzma on macOS only); archive
methods 4/6/7 and tok3 arith fail cleanly with `unsupported block method=N` and leave no output.
CRAM v2 (Wave 2G1) adds dynamic-Huffman DEFLATE (`src/cram/cram_gzip.c`; hash3 lazy LZ77,
stored/fixed/dynamic block selection, level 6 chain 128 / level 9 chain 1024), MD/NM omission
and regeneration for mapped reads with sequence, `RG:Z` omission via `DS_RG`, feature-encoding
fixes, rANS variant pruning keyed by content id (`cram_codecs.h` adds `content_id`), rANS-only
selection for QS/FP/FC/BS/DL/BA, and decode speed work (padded input buffers, branchless rANS
renorm, precomputed row pointers, fast 32-way order-0/1 paths, cached block pointers, zero-copy
span decode, direct QS copy, buffered reference load, unrolled MD5, slicing-by-8 CRC32, fast SAM
formatting). Level 6 is the CLI default; level 9 is available through the native API
(`encode_handle`/`cram_encode_handle`) and covered by a fixture round-trip test. CRAM encode is
single-threaded. Results (8 MiB blocks, level 6; stream / container): tumor 109,228,327 /
109,229,271 B (14 blocks, 3.8924 b/base; -0.892% vs samtools CRAM v3.1 default 110,211,085 B,
-3.704% vs CRAM v3 113,430,267 B), normal 47,817,698 / 47,818,130 B (6 blocks; -0.805% /
-3.449%), demo 39,451,337 / 39,451,705 B (5 blocks; -26.856% / -4.747%). Writer -> htslib record
SHA-256: tumor `6dfe71de…`, normal `7c707cf8…`, demo `557f9e54…`; `samtools quickcheck` ok all.
htslib -> reader full SAM SHA-256 matches `samtools view --no-PG -h -T ref` on all three (tumor
`dc516cf2…`, normal `fb520c2a…`, demo `7261aa72…`). Root `bench --codec cram` on tumor
(single-threaded): enc 38.4 MB/s, dec 464.8 MB/s, RSS 906.8 MB. Codec-level level-9 tumor
measurement: 109,136,964 B (3.8892 b/base).

### 3.9 FAST5 and SLOW5/BLOW5 dispatch

`--codec fast5`/`fast5-sf` write container/block codec ID `FAST5 = 8`, format ID
`FORMAT_FAST5 = 10`, payload magic `F5Z2` (default) or `F5Z3` (SF model embedded);
`--codec slow5`/`slow5-sf`/`blow5`/`blow5-sf` write container/block codec ID `SLOW5 = 9`,
format ID `FORMAT_SLOW5 = 11`, payload magic `B5Z2` (default) or `B5Z3` (SF model embedded).
`src/fast5/{fast5_v2,block,codec,stream}.blood` and `src/slow5/{slow5_v2,codec,stream}.blood`
wrap C sources `src/ffi/{fast5_v2.c,slow5_v2.c,h5scan.c,h5scan_fast5_adapter.c,sf_block_impl.c,
vbz_wrap145.c,vbz_wrap148.c,zstd145_lib.c,zstd148_lib.c}` plus vendored zstd 1.4.5/1.4.8
(symbol-prefixed `zstd145_`/`zstd148_`) and zlib 1.2.12 (`Z_PREFIX`). Both codecs use
mapping A: ONTZ blocks are `CODEC_STORE` chunks of the inner F5Z2/F5Z3 or B5Z2/B5Z3 byte stream
(default 8 MiB chunks), flags 0, `raw_len == comp_len`, CRC32C + XXH64 per chunk, footer
index. Decode concatenates the STORE chunks and runs the inner decoder. `--index` and `--ref`
are rejected; `--signal-mode` is not supported; `--verify` verifies the STORE chunks then
decodes the inner stream; `info` reports `codec: fast5 (8)`/`slow5 (9)`, `payload_magics`,
`format: fast5`/`slow5`, and `access=sequential`; `bench --codec fast5|slow5|blow5` checks
single-thread/multi-thread container byte-identity and round-trip. SF variants require
`--model <model.sfm>` for encode/bench and embed the model in the bitstream (decode needs no
`--model`). Results: `PAF27096_pass_d9de0dac_0.fast5` 149,411,680 -> F5Z2 93,610,396 B (inner
93,609,580 B, 12 blocks) / F5Z3 92,943,292 B on build `2112a80` (unchanged on Wave 5G;
92,945,118 B pre-2G4 SF, inner 92,944,302 B); `uhr_rna004_20k.blow5`
719,411,836 -> B5Z2 655,761,223 B (inner 655,756,119 B, 79 blocks) / B5Z3 644,903,446 B on build
`2112a80` (unchanged on Wave 5G; 644,904,128 B pre-2G4 SF, inner 644,899,152 B, 77 blocks);
ONTZ framing adds 112 B for a 1-block file.

## 4. Signal codecs

All signal codecs parse ONTR v1 (16-byte header + 54-byte per-read metadata + int16 samples),
support headerless record-aligned blocks after block 0, and reconstruct the exact ONTR bytes.
Per-read metadata is 54 B: 16 B read_id + 34 B fields + 4 B `n_samples`.

### 4.1 SEDG — edge-aware Kalman (max mode, blocks < 24 MiB)

`src/signal/edge.blood`, magic `SEDG`, version 1. Experiment: `experiments/sig-edge/`.

- **Predictor**: Signal A's 2-state Q8 soft-reset Kalman with `T = (sq*110+80)/160` (tmul=110),
  `ramp = max(1,(sq*2+5)/10)` (rnum=2), `inv_ramp = 32768/ramp`, `GAINS[age]` table; plus AR(1)
  residual whitening `ri = rk - ((prev_rk*16)>>8)` (a=16/256, previous Kalman residual, not reset).
- **Context (168)**: 6 level buckets (normalized by read std), 4 step-magnitude buckets of |rk|
  at last reset (age 0/1), age 0/1/2-3/≥4, 5 |prev rk| buckets at age ≥ 4, sign of previous
  Kalman residual; `ctx = base*2 + sign`.
- **Symbolization**: 144-symbol alphabet (exact |ri| ≤ 3, widths 2..256, escape 143 + 32-bit raw),
  extra bits LSB-first.
- **Entropy coding**: single-state 12-bit rANS (TOT=4096, RANS_L=8388608, LUT 168×4096), exact
  largest-remainder frequency normalization.
- **Tables**: per-context 18-byte symbol bitmap XOR-delta vs previous context + Golomb-Rice k=5
  frequencies (~144 KB over 16 blocks vs ~200 KB naive).
- **Header**: 42-byte fixed header (`SEDG`, version, flags, n_reads, raw_len, total_samples,
  nctx=168, nsym=144, prec=12, extra_bits_total) + optional 16-byte ONTR header + n_reads×54
  metadata + firsts/sigq/means/stdq + table + rANS stream + extra bits.

Results: experiment single-block 56,221,896 B = 6.50928 bits/sample = 5.95% below VBZ, enc 92.8 /
dec 100.0 MB/s, RSS 410.7 MB, 9/9 PASS. Integrated 8 MiB container (16 blocks): **56,273,581 B**
= 2.456x = 6.5152 bits/sample = 5.95% below VBZ; bench 1T enc 86.0 / dec 90.1 MB/s, 4T enc 289.7 /
dec 258.4 MB/s (report 323.3/326.5), peak RSS 685.2 MB; streaming 1T enc 37.5 / dec 28.2 MB, 4T
enc 51.9 / dec 58.6 MB. 64 MiB blocks: 56,217,043 B (2.458x).

### 4.2 SCM1 — sigma-scaled Kalman + 1080-context range coder (historical/decode-only; SCM3 is current max mode)

`src/signal/scm.blood`, magic `SCM1`. Experiment: `experiments/sig-cm/`.

- **Predictor**: 1-state sigma-scaled soft-reset Kalman: `TM=352`, `RM=256`, `BETA=2`, `RST=32`,
  `PREVRST=1` (keep `prev=ri` on reset), `K0M=232`, `K1M=0`; per-read sigma from `st_read_sigma`
  (sq u8, mean i16, stdq u16); 64-entry Q-gain table; level bucket from `ST_LV_TAB`.
- **Context (1080)**: `agb9 × lvb6 × pab5 × prevsign2 × sig2(sq<54)`.
- **Symbolization (144)**: exact |ri| ≤ 3; widths 2,4,8,16,32,64,128,256 with 12/8/8/8/8/8/8/8
  buckets per sign; escape 143 + 32 raw bits.
- **Entropy coding**: 13-bit frequency precision (`ST_TOT=8192`) static range coder (LZMA-style
  carryless), per-context tables; adaptive binary range-coded table (presence + 13-bit freq tree
  by 32 symbol groups, ~57 KB vs 94 KB raw); adaptive binary extra-bit coding conditioned on
  sym/bitpos/lvb; escape raw 32 bits.
- **Layout**: 48 B header + optional 16 B ONTR header + metas + params + `tbl_len` + table +
  `rc_len/eb_len/raw_len` + rc + eb + raw streams. Supports headerless blocks via
  `encode_into_hdr(raw, has_header, out)`.

Results: single-block **56,071,332 B** = 0.8115 B/sample = **6.4918 bits/sample** = 2.4649x =
**6.28% below VBZ**; experiment enc 64.5–65.3 / dec 56.0–65.7 MB/s, RSS 533.0 MB; conformance
`integrated-signal` 56,071,340 B (8 B prefix), enc 62.7* / dec 61.3*, RSS 418.2 MB, 9/9 PASS,
rank 1. Historical CLI: 32 MiB (4 blocks) **56,206,151 B** = 6.5075 bits/sample; 64 MiB (2
blocks) **56,113,986 B** = 6.4968 bits/sample, 2.463x; bench 1T enc 60.6 / dec 51.1, 4T
108.9/111.6, peak RSS 737.7 MB. Dispatch rationale: SCM1 tables cost ~57 KB/block vs SEDG ~9
KB/block; at 8 MiB (16 blocks) SCM1 would be 56,628,619 B vs SEDG 56,273,581 B (+355 KB), so
SCM1 was used only for blocks ≥ 24 MiB. Current max mode (`--codec signal` / `--signal-mode
max` / `signal-scm` / `scm`) dispatches SEDG (< 24 MiB) / SCM3 (>= 24 MiB): SCM3 64M 56,092,001 B
= 6.4942 b/s, 32M 56,143,543 B, 8M 56,307,718 B; SCM1 remains decodable but is never emitted by
the CLI.

### 4.3 SLVL — 540-context rANS levels (`--codec signal-levels`)

`src/signal/levels.blood`, magic `SLVL`. Experiment: `experiments/sig-levels/`.

- 1-state soft-reset Kalman (`T = ((sq*99+80)/160 * 288 + 128) >> 8`, `ramp`, `kmult`, `k0`),
  540 contexts (`age9 × lv6 × pab5 × stepsign2`), 144-symbol alphabet, 4-lane 12-bit rANS
  (TOT=4096, RANS_L=8388608), exact compact tables (presence bitmap + 18-byte symbol bitmap +
  u8 freq with 255 escape + u16 exact frequencies; 42,006 B single-block).
- Results: single-block experiment **56,229,696 B** = 6.5102 bits/sample = 6.02% below VBZ, enc
  84.2 / dec 72.6 MB/s, RSS 499.4 MB, 9/9 PASS. CLI 8 MiB: 56,655,076 B = 6.5591 bits/sample;
  64 MiB: **56,250,698 B** = 6.5120 bits/sample, 2.457x; bench 1T 63.7/69.3, 4T 141.3/137.5,
  RSS 770.2 MB. Per-block tables (~28–42 KB) make it lose to SEDG at 8 MiB but win at 32/64 MiB.

### 4.4 SFSH — fast decode architecture (`--codec signal-speed`, `signal-speed-rice`)

`src/signal/speed.blood`, magic `SFSH`, version 1, 36-byte block header, chunk 8192 samples.
Experiment: `experiments/sig-speed/`.

- Fixed integer EWMA predictor with hard reset `T=40` (`level += if |ri|>40 { ri } else { ri >> 1 }`),
  4 contexts from `prev_abs` (`<8, <16, <32, ≥32`), zigzag residuals. No adaptive Kalman state,
  no divisions in the hot loop.
- Independent 8192-sample chunks (`CHUNK_LOG2=13`), each storing `x0` + predictor reset, so chunks
  decode in any order; `decode_block_parallel` uses `std.tasks.par_map` over chunk ranges.
- Two modes: **rANS** (compact, default; 4 contexts × 512 symbols, ESC=511, TBITS=13, T=8192,
  L=8388608, 128 KB decode table, 3-way interleaved) and **Rice** (fast, `MODE_RICE=0`).
- Results: `signal-speed` container **57,364,988 B** = 2.409x = 6.6420 bits/sample = 4.12% below
  VBZ; bench 1T enc 170.2 / dec 495.1 MB/s (report 602.4), 4T enc 530.8 / dec 876.1 (report
  858.4/2103.6), 8T dec 2.49–3.46 GB/s; streaming with the perf patch: 1T 2 MiB 704 MB/s devnull
  / 658 MB/s pipe, 8T 2 MiB 2.92 GB/s devnull at 52.6–61.1 MB RSS / 2.64 GB/s pipe at 51.1–60.9
  MB (1 MiB 2.95 GB/s devnull at 56.8–64.1 MB / 2.60 GB/s pipe at 50.6–53.1 MB; 3.46 GB/s
  devnull observed under lower load); streaming RSS 1T 33.5 MB (8 MiB), 8T 52.6–61.1 MB (2 MiB).
  `signal-speed-rice` container **58,911,689 B** = 2.346x = 6.8207 bits/sample; bench 1T enc
  379.1 / dec 475.4 (report 704.0), 4T 1288.0/1641.0 (report 1751.8/2383.9). Experiment SFSH
  single-block rANS 57,324,484 B = 6.6369 bits/sample, enc 243.6 / dec 753.6 MB/s; Rice 58,909,957 B
  = 6.8205 bits/sample, enc 534.9 / dec 941.5 MB/s; streaming rANS 57,364,252 B, 1T dec 779–787,
  4T 2255–2776, 8T 2962–3433, 12T 3728 MB/s; Rice 1T 740–765, 4T 2758, 8T 3346, 12T 4521 MB/s;
  RSS enc 32.4–32.5 MB, dec 16.2–35.3 MB; conformance 9/9 PASS.

### 4.5 SDW1 — dwell (`--codec auto` default, `--codec signal-fast`)

`src/signal/dwell.blood`, magic `SDW1`. Experiment: `experiments/sig-dwell/`.

- Causal fixed-point Kalman local-level predictor (hard step reset, steady-state K=28248/65536,
  threshold e²>1377, sigma EWMA shift 4) + 32 contexts (sigma bucket 4 × prev |residual| bucket 4
  × sign 2) + 3-level tail alphabet (main 256 + tail1 256 + tail2 256 + raw 17-bit escape) +
  12-bit rANS with u8-compressed per-block tables, 8 interleaved lanes per read.
- Results: experiment **56,732,772 B** = 2.436x = 6.568 bits/sample, enc 204.3 / dec 600.5 MB/s,
  RSS 415.8 MB, 9/9 PASS. Integrated CLI (`auto`/`signal-fast`, 8 MiB, 16 blocks): **56,818,260 B**
  = 2.432x = 6.5783 bits/sample = 5.04% below VBZ; bench 1T enc 154.6 / dec 363.6, 4T enc 382.0 /
  dec 1002.7, peak RSS 666.4 MB; conformance auto-4t enc 322.0 / dec 884.6 MB/s, RSS 59.6 MB,
  9/9 PASS. Fastest high-ratio mode; default for `--codec auto`.

### 4.6 SFST — Golomb-Rice (`--codec signal-rice`)

`src/signal/rice.blood`, magic `SFST`. Experiment: `experiments/sig-fast/`.

- Fixed delta predictor, 8 chunks/read, per-chunk optimal k, 12-bit peek table, BitW encoder.
- Results: experiment Rice 58,415,428 B = 6.7632 bits/sample = 2.37% below VBZ, enc 155.2 / dec
  279.3 MB/s, RSS 461.7 MB. Integrated CLI `signal-rice` 8 MiB: **58,399,679 B** = 2.367x =
  6.7614 bits/sample = 2.39% below VBZ; bench 1T enc 114.6 / dec 179.1, 4T enc 499.8 / dec 826.4,
  peak RSS 689.9 MB. Legacy rice escape decode fixed (refill while `nbits <= 32`).

### 4.7 SKAL — legacy Kalman (decode-only)

`src/signal/kalman.blood`, magic `SKAL`. Experiment: `experiments/sig-kalman/`.

- 2-state Q8 soft-reset local-linear-trend Kalman + 156-context adaptive rANS (12-bit, 144-symbol
  alphabet, compact sparse tables) + per-read sigma/std metadata.
- Results: experiment 56,266,923 B = 6.514 bits/sample, enc 94.5 / dec 108.0 MB/s, RSS 411.6 MB,
  9/9 PASS. Earlier integrated CLI 56,376,557 B = 6.527 bits/sample (1T enc 81.5 / dec 95.4, 4T
  300.2/342.4). `SKAL` containers still decode; the current encoder emits `SEDG`/`SCM3`.

### 4.8 Signal results summary

Historical Wave 1/2/2G4 rows (SCM1/SEDG/SLVL/SDW1/SFST/SFSH/SF v3); current max-mode dispatch
is SEDG (< 24 MiB) / SCM3 (>= 24 MiB): SCM3 64M 56,092,001 B = 6.4942 b/s, 32M 56,143,543 B,
8M 56,307,718 B; SCM1 is historical/decode-only (never emitted by the CLI).

| Codec | Bytes | bits/sample | vs VBZ | Enc MB/s | Dec MB/s | Peak RSS |
|---|---:|---:|---:|---:|---:|---:|
| **SCM3 64M (2 blocks, current max mode)** | **56,092,001** | **6.4942** | **−6.25%** | — | 185 (pre-v3) / 345 MB/s 1T v3 | — |
| SCM3 32M (4 blocks) | 56,143,543 | 6.5002 | −6.16% | — | — | — |
| SCM3 8M (16 blocks) | 56,307,718 | 6.5192 | −5.89% | — | 166 (pre-v3) / 256 MB/s 1T v3 | — |
| SCM1 single-block (historical/decode-only) | 56,071,332 | 6.4918 | −6.28% | 64.5–65.3 | 56.0–65.7 | 418–533 MB |
| SCM1 64M (2 blocks; historical/decode-only) | 56,113,986 | 6.4968 | −6.21% | 60.6 / 108.9 | 51.1 / 111.6 | 737.7 MB |
| SCM1 32M (4 blocks; historical/decode-only) | 56,206,151 | 6.5075 | −6.06% | 60.4 / 175.3 | 51.8 / 199.0 | 810.4 MB |
| SEDG 8M (16 blocks) | 56,273,581 | 6.5152 | −5.95% | 86.0 / 289.7 | 90.1 / 258.4 | 685.2 MB |
| SEDG single-block | 56,221,896 | 6.5093 | −5.95% | 92.8 | 100.0 | 410.7 MB |
| SLVL single-block | 56,229,696 | 6.5102 | −6.02% | 84.2 | 72.6 | 499.4 MB |
| SLVL 64M | 56,250,698 | 6.5120 | −5.98% | 63.7 / 141.3 | 69.3 / 137.5 | 770.2 MB |
| SLVL 8M | 56,655,076 | 6.5591 | −5.31% | 61.5 / 252.3 | 70.9 / 198.0 | 707.2 MB |
| SKAL experiment | 56,266,923 | 6.514 | −5.96% | 94.5 | 108.0 | 411.6 MB |
| SDW1 dwell 8M | 56,818,260 | 6.5783 | −5.04% | 154.6 / 382.0 | 363.6 / 1002.7 | 666.4 MB |
| SFST rice 8M | 58,399,679 | 6.7614 | −2.39% | 114.6 / 499.8 | 179.1 / 826.4 | 689.9 MB |
| SFSH rANS 8M | 57,364,988 | 6.6420 | −4.12% | 170.2 / 530.8 | 495.1 / 876.1 bench; 704 MB/s 1T / 2.64–2.92 GB/s 8T streaming (2 MiB) | 674.4 MB |
| SFSH Rice 8M | 58,911,689 | 6.8207 | −1.54% | 379.1 / 1288.0 | 475.4 / 1641.0 | 676.2 MB |
| Signal D rANS experiment | 56,854,889 | 6.5826 | −4.97% | 140.7 | 161.1 | 538.6 MB |
| Signal D Rice experiment | 58,415,428 | 6.7632 | −2.37% | 155.2 | 279.3 | 461.7 MB |
| FLAC 1.5.0 `-8` (specialized baseline) | 59,259,707 | 6.8610 | −0.95% | 31.4 | 185.4 | 2.7 MiB |
| VBZ baseline | 59,830,803 | 6.927 | — | 1,023.2 | 1,119.5 | 511.3 MiB |
| SF neural ss_128 (v3, 64M) | 55,669,815 | 6.4454 | −6.95% | 10.9 (4T) | 10.2 (4T) | — |
| SF neural fast64 plasmid (v3, 8M) | 502,486,508 | 6.1454 | −9.30% vs VBZ | 6.9 (4T) | 6.5 (4T) | — |
| SF neural chrom_128 chrom POD5 (v3, 8M) | 226,750,552 | 6.4155 | −7.37% vs VBZ | 4.6 (4T) | 4.6 (4T) | — |
| SF neural v3 384×3 plasmid (v3, 8M) | 498,773,529 | 6.09998 | −9.97% vs VBZ | 0.2 (8T) | 0.2 (8T) | — |


Wave 5D (2026-12-29) SF rows above are pre-Wave 5D (load 5–7). Wave 5D keeps the same
container bytes and decoded SHA-256 while raising plasmid v3 to 2.39 MB/s raw signal
encode / 2.45 MB/s decode at 8T-equivalent (1.08 / 1.22 MB/s wall under host load 32–90;
baseline 0.454 MB/s), and reducing fast64/ss_128/chrom instructions by 1.7x. The rebased
build (`1a8fdfd`, load ~2) re-verified byte-identical and ran plasmid v3 at 530.9 s / 526.7 s
wall (2.46 / 2.48 MB/s wall, 2.98 / 2.96 MB/s 8T-equivalent); see `docs/EXPERIMENTS.md`
§Wave 5D.

### 4.9 Signal floor analysis and Phase 2/3 verdict

- **Free-side-info noise floor**: 5.1693 bits/sample (44,648,224 B = 44.65 MB) held-out with
  oracle dwell segmentation, levels, slopes, and per-dwell sigma given for free; in-sample q=0.5
  gives 5.1146 bits/sample (44.18 MB). This is just below the 45 MB target, but the oracle side
  info is not free.
- **Paying for sigma only**: 8-bucket per-dwell sigma side info costs 0.2854 bits/sample, raising
  the bound to **5.4547 bits/sample = 47,113,278 B (47.11 MB)** — already above 45 MB.
- **Paying for dwell structure**: lengths 0.4545 bits/sample + steps 0.9209 bits/sample gives
  explicit dwell decomposition ~6.73–6.83 bits/sample (58.1–59.0 MB).
- **Best causal codec**: SF v3 6.09998 bits/sample on plasmid (498,773,529 B) and SF ss_128
  6.4454 on ONTR (55,669,815 B); SCM1 6.4918 bits/sample (56,071,332 B) was the best non-neural
  causal codec, ~1.29 bits/sample (~11.2 MB) above the 5.2 target and within ~0.04 bits/sample
  of the best causal floor measured across Signals A/B/D/E/F. The gap is the dwell/step
  structure cost, not the noise.
- **Phase 3 speed**: `signal-speed` (SFSH rANS) meets ≥ 500 MB/s 1T decode (602–704 MB/s) and
  ≥ 2.5 GB/s parallel decode (2.64–2.92 GB/s at 8T at 2 MiB blocks; 3.46 GB/s devnull observed
  under lower load; streaming RSS 51.1–61.1 MB at 8T 2 MiB, 1 MiB 56.8–64.1 MB devnull /
  50.6–53.1 MB pipe; all measured streaming configurations ≤ 64.1 MB / 61.1 MiB). Hardware
  CRC32C 14.1 GB/s from Blood (15.7 GB/s standalone), ~4–5% streaming decode gain; pure-Blood
  `xxh64_u2` ~24.5 GB/s vs `std.hash` ~13.6–14.4 GB/s; `bench --breakdown` on `signal-speed`:
  `codec_decode` 777.0 MB/s, `comp_crc32c` 6323.9 MB/s, `raw_crc32c` 6278.8 MB/s, `raw_xxh64`
  13555.1 MB/s.
- **Rejected ideas** (full numbers in [EXPERIMENTS.md](EXPERIMENTS.md)): edge mask + jump delta
  (best causal 6.6079; edge split 6.5138–6.5170), multi-tap LPC (AR2/AR4 6.6192/6.6179; LPC1–4
  57.33–57.53 MB), bit-plane split (6.5267 / 56,629,139 B), per-read MAD (6.6135–6.8167;
  per-read Rice 6.8256, per-read rANS 6.6236), ADC mod-4/8/16 comb (KL 0.037; causal gain
  0.0045–0.0133 bits/sample; table overhead +634 KB over 16 blocks), AR(1) (6.5055–6.5290),
  detrending (no gain), context mixing (56,631,361 B), adaptive (56,816,705 B), larger contexts
  (56.15–56.31 MB), pb=12/14, GSF (6.60–6.63), two-pass explicit dwell (7.66 bits/sample).

## 5. FASTQ codecs

All FASTQ codecs parse 4-line records (header, sequence, plus line, quality), support CRLF,
missing trailing newline, plus-line IDs, lowercase/IUPAC bases, and zero-length sequences, and
reconstruct the exact input bytes. Blocks are record-aligned.

### 5.1 FQZ1 — columnar rANS (default < 16 MiB)

`src/fastq/{seq,qual,headers,codec}.blood`, magic `FQZ1`. Experiment: `experiments/fq-columnar/`.

- Columnar split: headers (template tokenizer: UUID, runid, sampleid, read, ch, start_time),
  sequences (order-8 static rANS, 4 groups, M=256 8-bit freqs, non-ACGT exceptions), qualities
  (order-1 rANS, 4 groups, 89-symbol alphabet), 48-byte header.
- Auto-k per block: `choose_k(total_bases)` picks k=4 (<2M bases), 5 (<3.3M), 6 (<14M), 7 (<44M),
  8 (else); 8 MiB blocks pick k=6 (16 KB table) instead of k=8 (262 KB), saving ~6.4 MB over 30
  blocks; the single-block full-corpus bench picks k=8.
- Results: single-block experiment **86,179,820 B** = 2.862x = 5.6046 bits/base = 12.8% below
  zstd -19 = 22.8% below gzip -9; breakdown hdr 90,915 + seq 28,136,167 + qual 57,952,690 + 48 B;
  enc 156–168 / dec 373–389 MB/s, RSS 800 MB in-memory / 548 MB conformance, 12/12 PASS.
  Integrated 8 MiB container (30 blocks): **87,700,166 B** = 2.812x = 5.703 bits/base = 11.3%
  below zstd -19 = 21.3% below gzip -9; bench 1T enc 158.1 / dec 362.0, 4T enc 500.9 / dec 657.3,
  peak RSS 1230.5 MB; streaming 1T 26.9 MB / 4T 58.9 MB; conformance 1T dec 374.8, 4T 615.6,
  auto-4t 646.3, 12/12 PASS. Per-block overhead vs single-block: +1.52 MB (30 blocks' tables
  ~1.12 MB + ~0.40 MB model estimation).

### 5.2 FQZ4 — cm: logistic-mixed adaptive range coder (historical/decode-only; current writer emits FQZ4 v2)

`src/fastq/{cm_codec,cm_qmix,cm_smix}.blood`, magic `FQZ4`. Experiment: `experiments/fq-cm/`.
Dispatch hook in `src/fastq/codec.blood`: FQZ4 for template-header inputs ≥ 16,777,216 B with
ovl/columnar fallback for non-template/non-conforming inputs; decode FQZ4.

- **Quality** (89-symbol alphabet ASCII 34..123 minus absent 122; 7-bit binary tree): 8-model
  logistic mixer over order-0, order-1, order-2, `(prev1,prev2,base,hp4)`,
  `(prev1,prev2,qrun4)`, `(prev1,prev2,hp4,qrun4)`, `hash(prev1,prev2,kmer3)` 2^18,
  `hash(prev1,prev2,kmer5)` 2^18; KT counts (alpha=0.5) with halving at 1024; APM stage (node ×
  prev1 bucket 8 × 33 bins, blend 2/4, rate 6); weights per (node, prev base), lr shift 14.
- **Sequence** (4-symbol 2-bit tree): 9-model logistic mixer over order-4, 6, 8, 9, 10,
  `hash(order-12/14/16)` (2^20 each), plus a match model (16-mer hash table 2^22, 21 contexts =
  5 length buckets × 4 predicted bases + no-match); KT counts halving at 16384; APM (node × prev
  base × 33 bins, blend 3/4, rate 5).
- **Headers**: template parse `@<uuid> runid=<40hex> sampleid=<token> read=<int> ch=<int>
  start_time=<ISO8601>`, UUID 16 B raw, varint read/ch/time-delta/length, raw-header/plus
  fallback; integrated version falls back to ovl/columnar for non-template/non-conforming inputs.
- **Range coder**: LZMA-style 32-bit binary range coder (12-bit probabilities, 5-byte flush).
- **Hardening (Wave 1 build `2da1d505…`)**: `decode_fast` bounds-checks `hdr_len`/`seq_len`/`qual_len`
  before `read_u32_le`; `SMix.new` caps capacity and `decode_fast` validates `total <= raw_len`
  and `n <= raw_len/4 + 1` before allocating; `read_varint` bounds-checks `pos < src.len()`
  and guards `shift >= 64`; malformed input fails `CodecError.Invalid { reason: "fastq cm" }`.
  6 regression tests in `tests/fastq_cm_tests.blood`; 4 repros `fq4_trunc30`/`fq4_oom_total`/
  `fq4_oom_n`/`fq4_varint2` exit 1; FQZ4 payload fuzz 1,455/1,455 clean_fail, 0 traps;
  `attack_fq_cm` 7 clean; quick container mutation fuzz 1,470 cases (1,176 clean_fail, 294
  timeout at 5 s cap, 0 traps); conformance `fq-cm` + `integrated-fastq` PASS 12/12; corpus
  round-trip 81,940,054 B (fq-cm) / 81,940,062 B (integrated) SHA-256 `417e1b94…`; 64M CLI
  82,311,743 B.
- Results (FQZ4 v1 historical/decode-only; current FQZ4 v2 64M is 85,626,905 B and FQZ10 is
  76,417,107 B, with FQZ9 77,103,847 B historical): single-block **81,940,062 B** (experiment binary 81,940,054 B) = 3.010x = 5.3289
  bits/base = 17.11% below zstd -19 = 15.43% below zstd -22 = 26.47% below gzip -9 = 3.7% below
  SPRING; breakdown headers 95,263 + sequence 25,872,482 (1.6826 b/base) + quality 55,972,279
  (3.6401 b/qual) + 30 B framing; conformance enc 3.5* / dec 3.4* MB/s (experiment 4.0/3.3),
  RSS 1.44 GB (experiment 1.29 GB), 12/12 PASS, rank 2 (fq-cm rank 1). Historical CLI: 16 MiB
  (15 blocks) **83,059,897 B** = 5.402 bits/base, bench 1T 1.4/2.4, 4T 5.1/4.0 MB/s, RSS 3.03
  GiB (loadavg 46.6); 32 MiB (8 blocks) **82,764,716 B** = 5.383 bits/base, enc 96 s / dec 117 s
  1T; 64 MiB (4 blocks) **82,311,743 B** = 5.3531 bits/base, 2.996x, enc 74.4 s = 3.31 MB/s,
  dec 86.1 s = 2.86 MB/s, SHA-256 exact. Speed 3.3–4.0 MB/s, RSS 1.29–1.44 GB.
- Table/adaptation cost: quality 55,972,279 B (3.6401 bpq) is 26,344 B below FASTQ C's held-out
  mixed estimate (3.6418); sequence 25,872,482 B (1.6826 bpb) beats order-10 held-out (27.116
  MB) and brotli (26.053 MB) by 1.24 MB / 0.18 MB; headers 95,263 B is 8,336 B above the
  86,927 B floor. Memory: QMix counts 475 MB (8 models); SMix counts 75.5 MB + history 123 MB +
  match table 16 MB. < 80 MB is not reached (best 81.94 MB; causal floor ~82.0–82.14 MB).

### 5.3 FQZ3 — hierarchical pruned order-7..10 + homopolymer quality (fallback/decode)

`src/fastq/ovl_*.blood`, magic `FQZ3`. Experiment: `experiments/fq-overlap/`.

- **Sequence**: hierarchical pruned order-7 base (all 16,384 tables) + selected order-8/9/10
  contexts (gain > cost), M=256 (8-bit freqs, 3 B/table), cost 32 bits/context; 4 group rANS
  streams (reads r%4); bitmap+table bytes compressed with order-0 rANS; exceptions preserved.
- **Quality**: hierarchical pruned `B2=(prev1*5+base)*7+hp7` (3,150 contexts) → `C2=B2*9+d2`
  (28,350) → `C3=C2*5+prev_base` (141,750) → `C4=C3*4+qrp4` (567,000) → `C5=C4*5+next_base`
  (2,835,000); M=4096, cost 384 bits/context, greedy marginal-KL quantization, sparse table
  layout A (varint npres, per present sym 1 B delta + varint freq), field-conditioned order-0
  rANS table coder; 5 group rANS streams (reads r%5).
- **Header/length**: kept from fq-compete (99,756 B / 10,422 B).
- Results: single-block **84,083,787 B** (experiment 84,083,779 B) = 2.93x = 5.468 bits/base =
  14.9% below zstd -19 = 24.5% below gzip -9 = 1.2% below SPRING; breakdown hdr 99,756 + len
  10,422 + seq 27,363,137 (1.7795 b/base) + qual 56,610,436 (3.6816 b/qual); conformance enc
  44.5* / dec 52.4* MB/s (experiment 50.8/52.2; 48–56 MB/s), RSS 1.29 GB, 12/12 PASS. Integrated
  CLI (pre-FQZ4 build, retained as fallback reference): 16 MiB (15 blocks) **86,521,250 B** =
  5.627 bits/base, bench 1T 34.3/62.0, 4T 68.4/156.2, RSS 1688.5 MB bench / 274 MB streaming;
  32 MiB (8 blocks) **85,690,004 B** = 5.573 bits/base; 64 MiB (4 blocks) **85,036,759 B** =
  5.530 bits/base, 2.900x, bench 1T 38.9/54.9, 4T 73.5/146.7, RSS 2385.0 MB. Superseded for
  blocks ≥ 16 MiB by FQZ4; remains the fallback/decode path.

### 5.4 FQZ2 — fq-compete (legacy decode-only)

`src/fastq/b_*.blood`, magic `FQZ2`. Experiment: `experiments/fq-compete/`.

- Header tokenizer (LIT/NUM/HEX/UUID + shape dict + long-hex dict + delta varints + order-0 byte
  rANS), sequence order-8 static rANS (M=256), quality `prev1+base+hp7+prevbase` (2,692 contexts,
  M=4096, coarse 256-bucket table + fc, sparse table order-0 rANS, 3 group streams), store-mode
  fallback.
- Results: **85,225,679 B** = 2.893x = 5.543 bits/base = 13.8% below zstd -19 = 23.5% below
  gzip -9; breakdown hdr 99,756 + len 10,422 + seq 28,097,662 (1.8273 b/base) + qual 57,017,811
  (3.7080 b/qual); enc 114–119 / dec 214–236 MB/s; conformance 109.7 / 207.1 MB/s, 1.26 GB,
  12/12 PASS. Superseded in dispatch by FQZ3; decode path retained.

### 5.5 FASTQ results summary

Historical Wave 1/2 rows (fq-cm/FQZ4 v1/FQZ3 old build); current FQZ10 (`--codec fastq-nn`)
76,417,107 B = 4.9697 b/base, FQZ9 77,103,847 B historical, FQZ4 v2 64M 85,626,905 B, FQZ1 8M
87,700,166 B.

| Codec | Bytes | bits/base | vs zstd -19 | vs gzip -9 | Enc MB/s | Dec MB/s | Peak RSS |
|---|---:|---:|---:|---:|---:|---:|---:|
| **FQZ10 (current best, `--codec fastq-nn`, Wave 6A)** | **76,417,107** | **4.9697** | **−22.70%** | **−31.42%** | 1.0 (4T) | 0.7 (4T) | 1.60 GB |
| FQZ9 (historical, `--codec fastq-nn`) | 77,103,847 | 5.0144 | −22.00% | −30.81% | 0.96 (4T) | 1.07 (4T) | 0.65 / 0.78 GB |
| FQZ4 v2 64M (current `--codec fastq --block-size 64M`) | 85,626,905 | 5.5687 | −13.38% | −23.16% | 11.74 (4T) | 3.50 (4T) | 270 / 197 MB |
| fq-cm (experiment binary, historical) | 81,940,054 | 5.3289 | −17.11% | −26.47% | 4.0 | 3.3 | 1.29 GB |
| FQZ4 (cm) single-block | 81,940,062 | 5.3289 | −17.11% | −26.47% | 3.5* (3.3–4.0) | 3.4* (3.3) | 1.44 GB |
| FQZ4 v1 64M (historical/decode-only) | 82,311,743 | 5.3531 | −16.73% | −26.13% | 3.31 | 2.86 | — |
| FQZ4 v1 32M (historical/decode-only) | 82,764,716 | 5.383 | −16.27% | −25.73% | 2.6 | 2.1 | — |
| FQZ4 v1 16M (historical/decode-only) | 83,059,897 | 5.402 | −15.98% | −25.46% | 1.4 / 5.1 (4T) | 2.4 / 4.0 (4T) | 3.03 GiB (bench) |
| FQZ3 single-block (fallback) | 84,083,787 | 5.468 | −14.9% | −24.5% | 44.5* (48–56) | 52.4* | 1.29 GB |
| FQZ3 64M (old build) | 85,036,759 | 5.530 | −14.0% | −23.7% | 38.9 / 73.5 | 54.9 / 146.7 | 2385.0 MB |
| FQZ3 32M (old build) | 85,690,004 | 5.573 | −13.3% | −23.1% | 37.3 / 73.0 | 60.2 / 144.3 | 1950.1 MB |
| FQZ3 16M (old build) | 86,521,250 | 5.627 | −12.5% | −22.4% | 34.3 / 68.4 | 62.0 / 156.2 | 1688.5 MB |
| SPRING arm64 (specialized baseline) | 85,078,528 | 5.5330 | −13.93% | −23.65% | 3.3 | 4.2 | 591 MiB |
| FQZ2 (fq-compete) | 85,225,679 | 5.543 | −13.8% | −23.5% | 114–119 | 214–236 | 1.26 GB |
| FQZ1 8M default | 87,700,166 | 5.703 | −11.3% | −21.3% | 158.1 / 500.9 | 362.0 / 657.3 bench; 424.1 / 785.4 clean harness | 1230.5 MB |
| FQZ1 single-block | 86,179,820 | 5.605 | −12.8% | −22.7% | 156–168 | 373–389 | 800 MB |
| fq-dict prototype | 90,563,210 | 5.890 | −8.4% | −18.7% | 47.5* | 55.7* | 1.02 GB |
| zstd -19 | 98,851,859 | 6.428 | — | −11.3% | — | — | 235.3 MB |
| gzip -9 | 111,431,629 | 7.247 | +12.7% | — | 4.0 | 286.0 | 1.4 MiB |

### 5.6 FASTQ floor analysis and Phase 2 verdict

- **Measured causal floor**: brotli `-q 11 --large_window=30` sequence 26,052,719 B (1.6943
  bits/base) + validated context-mixed quality 3.6418 bits/qual (55,998,623 B) + header floor
  78,575 B + lengths 8,352 B = **82,138,269 B = 82.14 MB**, 2.14 MB above the 80 MB target.
  Static-model floor ~85.0–85.2 MB.
- **Best codec**: FQZ10 (`--codec fastq-nn`) **76,417,107 B = 4.9697 bits/base** = 22.70% below
  zstd -19 = 10.18% below SPRING, meeting the Phase 2 < 80 MB target on gm24631 (historical FQZ9
  77,103,847 B = 5.0144 b/base). FQZ4 v1 (cm)
  81,940,062 B = 5.3289 bits/base (17.11% below zstd -19, 3.7% below SPRING, 3.3–4.0 MB/s, RSS
  1.29–1.44 GB) is historical/decode-only; current FQZ4 v2 64M is 85,626,905 B. FQZ1 remains
  the fast default (87,700,166 B at 8 MiB, 424 MB/s 1T, 26.5 MB RSS).
- **Why < 80 MB is not reached**: reaching 80 MB with the brotli sequence would require quality
  ≤ 3.5028 bits/qual (best causal 3.6401; bidirectional bound 3.1415 is not causally achievable
  by tested schemes); with the mixed quality it would require sequence ≤ 1.5593 bits/base (best
  measured 1.6826). FQZ4's adaptive coder beats the held-out estimate by 198,215 B (sequence
  25,872,482 B = 1.6826 b/base; quality 55,972,279 B = 3.6401 b/qual; headers 95,263 B), so the
  causal floor is ~82.0–82.14 MB; best 81.94 MB is 1.94 MB above 80 MB.
- **Overlap is dead at 0.04x coverage**: exact matches ≥ 30 bp cover 8.18% of bases;
  mismatch-tolerant 14.13% at ~75–80% identity; FASTQ E measured LZ best −48,151 B vs order-8
  (8 MiB) / −86,283 B (16 MiB) and +399,479 B worse than order-10; canonical k=21 distinct 79.6%,
  De Bruijn unitig bound 2.61 bits/base; RC adds only ~0.1–0.2 MB.
- **Quality**: order-2 held-out 3.7134 bits/qual; best single context `prev1,prev2,base,hp8`
  3.6801; context mixing (p1,p2,p_bh,p3,p5) 3.6418; homopolymer-conditioned deltas 3.860–3.874
  lose; RLE loses (bases 1.9234, quals 3.7326); position quartiles lose.
- **Sequence**: order-8 held-out 1.8170; order-10 held-out 1.7634 (27.116 MB); brotli 1.6943;
  xz -9e 1.7486; zstd -19 1.8260 (no newlines).

## 6. Pipeline and streaming

`src/io.blood` implements `enc`, `dec`, `info`, `bench`, `selftest`, `pod5-to-ontr`:

- **BlockReader**: reads stdin/file, slices record-aligned blocks for ONTR/FASTQ (generic branch
  slices `min(block_size, buf.len())` and consumes the remainder), handles zero-length FASTQ
  sequence without trailing newline (`ended_nl`, `seq_len`, `lines == 3`, `p >= len`), and
  supports headerless blocks after block 0.
- **Parallel pipeline** (perf patch applied): bounded in-flight blocks (`INFLIGHT_BUDGET =
  54_525_952`, `PEEK_BYTES = 65_536`, `DEFAULT_BLOCK_SIZE = 8_388_608`); channel pipeline
  (`fork` + `for_n_unordered` + `Channel` cap 4 + in-order writer) with a raw-buffer pool
  (`decode_block_slice_hw_into` reuses caller-owned raw buffers); `initial_inflight` 1M/2M = 8,
  4M/8M = 3; `max_inflight` 1M = 10, 2M = 8, 4M/8M = 3; first error wins; `read_seq` tracks
  header sequence independently of write `seq`. 16 MiB blocks use in-flight = 1 (threads do not
  speed them up).
- **Hardware CRC32C**: `src/checksum_hw.c` (4-way PMULL/PCLMUL folding, scalar fallback, runtime
  feature checks) exposed as `shareable extern service CrcHw` (`ontzip_crc32c_hw`); measured
  14.1 GB/s from Blood and 15.7 GB/s standalone vs 6.3 GB/s `std.hash`; streaming `dec` uses it
  (`decode_block_slice_hw`), `bench`/in-memory decode uses `std.hash`. ~4–5% end-to-end streaming
  decode gain. Pure-Blood 2× unrolled `xxh64_u2` in `src/checksum.blood` (~24.5 GB/s vs
  `std.hash` ~13.6–14.4 GB/s) routes one-shot `xxh64`; the streaming `Xxh64` struct still
  delegates to `std.hash.Xxh64`.
- **Same-path guard**: `open_pair` compares file identity (stat dev+ino) before opening the sink;
  `enc`/`dec`/`pod5-to-ontr` with input path == output path (or symlink/hardlink) exit 2 and
  leave the input unchanged.
- **Auto-mode ONTR fallback**: `--codec auto` validates an ONTR magic/version prefix as a
  complete ONTR stream; a generic file that merely starts with `ONTR\x01\x00\x00\x00` falls
  back to generic DELTA/STORE (`auto_fake_ontr.bin` 48 -> 142 B delta=1, byte-exact round-trip).
  Explicit `--codec signal` still rejects malformed ONTR. Regression test in
  `tests/container_tests.blood`.
- **Streaming decode (`dec --threads 8` on `signal-speed` containers, perf patch)**: 2 MiB
  devnull 2.92 GB/s at 52.6–61.1 MB RSS, pipe 2.64 GB/s at 51.1–60.9 MB; 1 MiB devnull 2.95
  GB/s at 56.8–64.1 MB, pipe 2.60 GB/s at 50.6–53.1 MB; 1T 2 MiB 704 MB/s devnull / 658 MB/s
  pipe at 13.6–14.7 MB; 4T 2 MiB 2.64 GB/s devnull / 2.36 GB/s pipe at 49.6–62.1 MB; 4M/8M 8T
  devnull 1.70/1.73 GB/s at 45–52/60 MB. The patch trades ~6–11% devnull throughput at 8T for
  12–20 MB lower RSS and +9–14% pipe throughput; all measured streaming RSS values are ≤ 64.1 MB
  (61.1 MiB), and 2 MiB is the recommended fast config.
- **`bench --breakdown`** prints per-stage decode timings (`parse`, `codec_decode`, `comp_crc32c`,
  `raw_crc32c`, `raw_xxh64`) in ns and MB/s.

## 7. Memory matrix

Measured streaming peak RSS (`/usr/bin/time -l`, 8 MiB blocks unless noted, build `2112a80`, unchanged on Wave 5G):

| Configuration | Threads | Peak RSS | Notes |
|---|---:|---:|---|
| SIGNAL SEDG enc | 1 | 37.5 MB | 8 MiB |
| SIGNAL SEDG dec | 1 | 28.2 MB | 8 MiB |
| SIGNAL SEDG enc | 4 | 51.9 MB | 8 MiB |
| SIGNAL SEDG dec | 4 | 58.6 MB | 8 MiB |
| SIGNAL `signal-speed` dec | 1 | 33.5 MB | 8 MiB; 2 MiB 13.6–14.7 MB (704 MB/s devnull / 658 MB/s pipe) |
| SIGNAL `signal-speed` dec | 8 | 52.6–61.1 MB | 2 MiB devnull, 2.92 GB/s |
| SIGNAL `signal-speed` dec | 8 | 51.1–60.9 MB | 2 MiB pipe, 2.64 GB/s |
| SIGNAL `signal-speed` dec | 8 | 56.8–64.1 MB | 1 MiB devnull, 2.95 GB/s |
| SIGNAL `signal-speed` dec | 8 | 50.6–53.1 MB | 1 MiB pipe, 2.60 GB/s |
| SIGNAL `signal-speed` dec | 4 | 49.6–62.1 MB | 2 MiB, 2.64 GB/s devnull / 2.36 GB/s pipe |
| SIGNAL `signal-speed` enc | 4 | 45.8 MB | 8 MiB |
| FASTQ FQZ1 enc | 1 | 26.5 MB | 8 MiB (clean harness) |
| FASTQ FQZ1 dec | 1 | 26.5 MB | 8 MiB (clean harness) |
| FASTQ FQZ1 dec | 4 | 50.9 MB | 8 MiB (clean harness; 58.9 MB spine run) |
| FASTQ FQZ3 enc | 4 | 274 MB | 16 MiB (in-flight = 1) |
| FASTQ FQZ4 enc | 4 | 3.03 GiB (bench) | 16 MiB (in-flight = 1); 1.29–1.44 GB conformance |
| DELTA enc/dec | 4 | 51.8 / 55.5 MiB | 8 MiB |
| FASTQ enc+gzip pipeline | 4 | 51.3 MiB | 8 MiB |
| `bench` in-memory (SIGNAL SEDG) | 4 | 685.2 MB | holds raw + container + decoded |
| `bench` in-memory (FASTQ FQZ1) | 4 | 1230.5 MB | holds raw + container + decoded |
| `bench` in-memory (FASTQ FQZ3 64M) | 4 | 2385.0 MB | holds raw + container + decoded |
| VCF2 enc / dec (Wave 2A) | 4 | 292 / 225 MB | 32 MiB, 35 blocks (streaming) |
| BEDZ v1 enc / dec (GIAB BED, Wave 2A) | 4 | 459 / 148 MB | 32 MiB, 5 blocks (streaming) |
| BEDZ v1 enc / dec (pileup BED.gz, Wave 2A) | 4 | 973 / 161 MB | 32 MiB, 13 blocks, gzip input (streaming) |
| `bench` in-memory (VCF2, Wave 2A) | 4 | 760–1468 MB | holds raw + container + decoded; host load varies |
| `bench` in-memory (BEDZ v1 GIAB, Wave 2A) | 4 | 314.5 MB | holds raw + container + decoded |
| `bench` in-memory (VCF3, Wave 2G1) | 4 | 1,426.7 MB | 32 MiB, 35 blocks; holds raw + container + decoded |
| `bench` in-memory (BEDZ v2 GIAB, Wave 2G1) | 4 | 412.1 MB | 32 MiB, 5 blocks; holds raw + container + decoded |
| `bench` in-memory (BEDZ v2 pileup, Wave 2G1) | 4 | 1,051.3 MB | 32 MiB, 13 blocks, gzip input; holds raw + container + decoded |

History: the 21:55 build exceeded 64 MB at 4T/8 MiB (88.7 MiB enc) and 2+T/16 MiB (73–87 MiB);
the 52 MiB in-flight budget fixed DELTA, and codec-aware in-flight (2 slots for heavy
signal/fastq) fixed SIGNAL (was 66.5 MB enc / 71.4 MB dec at 4T). The perf patch (channel
pipeline + raw-buffer pool + initial_inflight 1M/2M = 8, 4M/8M = 3; max_inflight 1M = 10,
2M = 8, 4M/8M = 3) brought 8T 2 MiB streaming to 2.92 GB/s devnull at 52.6–61.1 MB and 2.64
GB/s pipe at 51.1–60.9 MB; 1 MiB devnull touches 64.1 MB (61.1 MiB) in one run, so 2 MiB is
the recommended fast config. 16 MiB blocks serialize (in-flight = 1), so 2–4 threads do not
speed them up.

## 8. Error handling and exit codes

| Exit | Meaning | Examples |
|---:|---|---|
| 0 | success | `enc`/`dec`/`info`/`bench`/`selftest`/`pod5-to-ontr` |
| 1 | runtime/codec error | `CodecError.BadMagic`, `Truncated`, `ChecksumMismatch`, `BadHeader`, `Invalid { reason }`, `Unsupported`, `TooLarge`, I/O error |
| 2 | usage error | unknown command/flag/codec/mode, missing operand, block size out of range, threads out of range, same input/output path |

- `info` validates header/footer CRCs and block header CRCs/sequence/offsets; it does not read
  payloads (a corrupted payload reports metadata with exit 0; `dec` rejects it with
  `CodecError.ChecksumMismatch`, exit 1).
- `info` footer overflow: `flen == file_size - footer_offset` is checked before addition;
  `ctr_info_footer_overflow.ontz` exits 1 with `CodecError.Invalid { reason: "footer length
  mismatch" }`.
- `raw_len` DoS: `raw_len > block_size` (or > block_size + 4 MiB for record-aligned blocks) is
  rejected before allocation with `CodecError.Invalid { reason: "raw length exceeds block size" }`
  at ~2.5 MB RSS. Ultra-long ONTR records raise the header `block_size` to cover the largest record
  (capped at 64 MiB) and cap block accumulation at `block_size + 4 MiB`.
- FASTQ non-template headers: `rcnt == 0` / `scnt == 0` are valid (all-raw-header blocks); the
  decoder allows them and validates template indices only for template records. 15/15 valid
  red-team FASTQ cases round-trip; malformed cases fail cleanly.
- Signal headerless blocks: explicit `has_header` is threaded through encode; magic sniffing is
  only a fallback when the ONTR header + record layout validates, so a headerless block whose
  first read_id starts with `ONTR\x01\x00\x00\x00` round-trips.
- Legacy rice escape: `decode_rice_read` refills while `nbits <= 32` before shifting; repro
  decodes 207 → 74 B cleanly.
- Zero-length FASTQ sequence without trailing newline: 7 B → 167 B → 7 B round-trip; malformed
  `@r1\n\n+` still rejected.
- Same-path guard: exit 2, input sha256 unchanged (same path, symlink, hardlink, `pod5-to-ontr`).
- Red-team status (Wave 1 build `2da1d505…`): all previously reported traps fixed and verified — 3 signal
  codecs (SFSH rANS frequency table validation in `src/signal/speed.blood`, each freq ≤
  `RANS_T` and each context sum 0 or exactly `RANS_T`, else `CodecError.Invalid { reason: "bad
  rANS freq table" }`; SLVL frequency sum + metadata validation in `src/signal/levels.blood`,
  per-context sum == `TOT`, `total_n`/`raw_len` consistency, `fc == 0` guard, renorm loop
  bound, else `CodecError.Invalid { reason: "levels length mismatch" }` / `levels bad stream`;
  SDW1 bounds checks in `src/signal/dwell.blood`, `sp + 2 <= stream.len()` before
  `load_u16_le`, raw bit read bounds, progressive length checks, else `CodecError.Truncated`),
  4 FQZ4 (cm) trap classes (see §5.2), and the `--codec auto` ONTR false positive (see §6).
  `--codec signal-edge` / `--signal-mode edge` fixed by emitting mode 6 in `make sync-codecs`
  (`src/codec_glue.blood`). Regression tests added (`tests/signal_speed_tests.blood`,
  `tests/levels_tests.blood`, `tests/signal_tests.blood`, `tests/fastq_cm_tests.blood` 6
  tests, `tests/container_tests.blood`); root tests 129/129. Case suite 627 checks: 410 ok, 181
  clean_fail, 36 accepted_invalid, 0 traps, 0 wrong_roundtrip; payload fuzz on that build: all
  signal codecs (SEDG/edge, SCM1, SFSH rANS, SFSH rice, SLVL, SDW1, SFST rice, SKAL) 0 traps;
  FQZ1/FQZ3 0 traps; FQZ4 1,455/1,455 clean_fail 0 traps; container fuzz quick 1,470 cases
  (1,176 clean_fail, 294 timeout at 5 s cap, 0 traps); 36 accepted_invalid documented (4 signal
  ONTR edge, 10 FASTQ non-template/qual edge, 22 container info/raw_len edge).

- Wave 2B platform error handling:
  - `enc`/`dec`/`table` write file outputs to a sibling temp file (`<out>.tmp.<ns>`) and rename
    on success (`src/platform/fmt.c` `ontzip_rename`/`ontzip_unlink`); a failed run leaves no
    partial output and preserves any existing output file.
  - `table` rejects `--threads`, `--ref`, and unknown `--mode` values (including `sam`) with
    `UsageError` (exit 2) instead of silently ignoring them.
  - gzip FASTQ/ONTR inputs are stream-decompressed by `enc`/`bench`; gzip + `--ref`, gzip +
    `fastq-cons`, and gzip + `fastq-nn` are rejected with `UsageError` (exit 2).
  - Oversized BAM/VCF/BED/FASTQ records fail `enc` with `CodecError.TooLarge` (exit 1) when a
    block would exceed `block_size + ONTR_EXTENSION_CAP` (4 MiB), leaving no output.
  - `verify` decodes every block and checks comp CRC32C, raw CRC32C, raw XXH64; a corrupted
    container exits 1 with `blocks_failed: 1` / `checksum_mismatch`.
  - `info --json/--deep/--ref/--index` on stdin (`info -`) is rejected with `UsageError` (exit
    2); stdin `info -` keeps the sequential text path.
  - `bam2sam` on an ONTZ BAM/BAM2 container requires `--ref` (reference-compressed records);
    missing/incompatible `--ref` fails cleanly.
  - `--ref` is validated: only FASTQ and BAM/BAM2/CRAM inputs accept it, and incompatible
    explicit `--codec` values are rejected with exit 2.
  - Wave 2C CRAM errors: CRAM input passed to `enc` fails with `UsageError` (`CRAM input is
    decode-only`); `--codec cram` without `--ref` fails with `UsageError`; CRAM encode from
    stdin fails with `UsageError` (`CRAM encode requires a BAM file path (stdin not supported)`);
    archive CRAM blocks fail with `CodecError.Unsupported`/`Invalid` and leave no output.

## 9. Implementation status and open items

Historical Wave 1 status snapshot (2026-12-27 05:50 UTC). Wave 5G build on
`b2feaf3`: `build/ontzip` 10,143,027 B sha256 `2ed84946…`, `build/ontzip-linux` 10,252,136 B
sha256 `4232ddd2…`, `blood test` 263/263, `selftest` 34/34; codec outputs identical to pre-5G
build `2112a80` (`0cbad2c8…` / `616a7034…`) except the POD5 `get-read` UUID fix.

| Area | Owner | Status (2026-12-27 05:50 UTC) |
|---|---|---|
| ONTZ v1 container, CLI, streaming pipeline | spine | **landed**: `src/{main,container,io,codec,codec_glue,checksum}.blood`, `src/checksum_hw.c`; STORE/DELTA/SIGNAL/FASTQ work; `pod5-to-ontr` wired; same-path guard; streaming EOF + split_ranges seq + BlockReader cut bugs fixed; hardware CRC32C; perf patch (channel pipeline + raw-buffer pool + xxh64_u2); auto ONTR fallback (validates ONTR prefix, generic DELTA/STORE on malformed ONTR); 129/129 tests; selftest 9/9; `build/ontzip` 1,282,819 B sha256 `2da1d505…` |
| Signal codecs | signal threads | **landed**: SEDG (`edge.blood`), SCM1 (`scm.blood`), SLVL (`levels.blood`), SFSH (`speed.blood`), SDW1 (`dwell.blood`), SFST (`rice.blood`), legacy SKAL (`kalman.blood`); max mode dispatches SEDG < 24 MiB / SCM1 ≥ 24 MiB; auto = dwell; best 56,071,332 B (6.4918 b/s, 6.28% below VBZ, 5.38% below FLAC -8); `signal-speed` 602–704 MB/s 1T, 2.64–2.92 GB/s 8T at 2 MiB; SFSH rANS / SLVL / SDW1 trap fixes with regression tests |
| FASTQ codecs | fastq threads | **landed**: FQZ1 (`seq/qual/headers`), FQZ4 (`cm_*`, ≥ 16 MiB template-header inputs; hardened: 4 trap classes fixed, 6 regression tests in `tests/fastq_cm_tests.blood`), FQZ3 (`ovl_*`, fallback/decode), legacy FQZ2 (`b_*`, decode-only); default 8M 87,700,166 B (5.703 b/base, 11.3% below zstd -19); FQZ4 single-block 81,940,062 B (5.3289 b/base, 17.11% below zstd -19, 3.7% below SPRING); 64M 82,311,743 B; FQZ3 single-block 84,083,787 B (5.468 b/base, 14.9% below zstd -19) |
| POD5 reader + ONTR export + VBZ baseline | pod5 thread | **landed + wired**: `src/ffi/pod5_reader.{c,h}`, `src/pod5/pod5.blood`, `tests/pod5_tests.blood`, CLI `pod5-to-ontr` |
| Cross-compile (`make linux`, static musl) | cross-compile thread | **landed**: `tools/build_linux.sh`, `third_party/zstd/` (zstd 1.5.7 amalgamation), `docs/CROSSCOMPILE.md`; `make linux` → `build/ontzip-linux` 3,661,264 B static x86-64 ELF stripped, sha256 `494792f8…` (BLOOD_CPU=x86-64-v3); runtime on x86-64 Linux unverified locally |
| Bench harness / leaderboard | bench thread | **landed**: `tools/bench.py`, `bench.sh`, `leaderboard.md`; all 7 baselines verified MATCH; specialized FLAC/zstd/BGZF/gzip/SPRING/CoLoRd baselines verified; final codec rows in `docs/BENCHMARKS.md` |
| Property/model tests + fuzz harness | verification thread | **landed**: `experiments/verify/` 40/40, root `tests/verify_container_tests.blood` 26/26, verify.spec model proved 1511 states |
| Red-team corruption cases | red-team thread | **landed**: report `experiment.md`; same-path, FASTQ non-template headers, signal read_id `ONTR`, rice escape, `info` overflow, `raw_len` DoS, zero-length FASTQ no-newline all fixed and verified; 3 signal codecs (SFSH rANS / SLVL / SDW1) + 4 FQZ4 (cm) trap classes + auto ONTR fallback fixed with regression tests; signal-edge mode 6 fixed; case suite 627 checks 0 traps, payload fuzz all codecs 0 traps, container fuzz quick 1,470 cases 0 traps; 36 accepted_invalid documented |
| Conformance runner | conformance thread | **landed**: `tools/conformance.py`, `conformance.sh`; signal 9/9 edges, FASTQ 12/12 edges, all PASS; leaderboard 2026-12-26T00:17Z; FASTQ rank 2 `integrated-fastq` 81,940,062 B (FQZ4) |
| Perf / velocity | perf thread | **landed**: report `experiment.md`; hardware CRC32C, perf patch applied (8T 2 MiB 2.92 GB/s devnull at 52.6–61.1 MB, 2.64 GB/s pipe at 51.1–60.9 MB; 1T 704/658 MB/s), SIMD negative on hot loops, SIMD wins on gather-free kernels (baseunpack 11.8x, DNA histogram 8.8x, basepack 5.5x, zigzag 2.2x) |
| Docs (README, ARCHITECTURE, EXPERIMENTS, USAGE, BENCHMARKS, SPEC) | docs thread | this document set; final results locked in `docs/BENCHMARKS.md` (2026-12-26 14:30 UTC); Wave 2 baselines + codec results folded in 2026-12-27 01:45 UTC (§10); Wave 3 results folded 2026-12-27 05:55 UTC (§10.3, BENCHMARKS Wave 3, EXPERIMENTS §11); Wave 2A VCF2/BEDZ folded 2026-12-28 (§10.4, BENCHMARKS Wave 2A, EXPERIMENTS §12) |
| Wave 2 codecs (BAMZ, SCM2, native POD5, `--ref` FASTQ, FQZ4 v2, neural signal) | Wave 2 tracks | **landed** (2026-12-27 00:37–01:37 UTC): BAMZ `--ref` 107,038,839 / 47,425,190 / 38,859,980 B (-2.53% / -1.29% / -27.67% vs CRAM v3.1 L9); SCM2 56,055,846 B = 6.490 b/s; native POD5 514,970,977 / 230,234,889 B (byte-identical); `--ref` FASTQ 117,395,892 / 51,050,705 / 40,190,961 / 87,195,811 B; FQZ4 v2 84,033,924 B gm (-1.23% vs SPRING, dec 99.0 MB/s), 173,646,091 B zymo (-5.51% vs CoLoRd); neural 55,737,508 B = 6.4532 b/s (experiment); full suite 170/170, selftest 9/9 |
| Wave 3 codecs (SCM3 + pod5 SCM3, FQZ5, BAMZ v2, W3-P1 rANS/SCM2 v6/FQZ4 v2, R3 experiment, E1 final) | Wave 3 tracks | **landed** (2026-12-27 03:16–05:49 UTC): plasmid pod5 SCM3 511,722,541 B = 6.2583 b/s (-7.63% vs VBZ); chrom pod5 SCM3 230,175,242 B 8M / 229,329,414 B 64M; signal_subset SCM3 64M 56,092,001 B = 6.4942 b/s (dec 185 MB/s 1T); FQZ5 16S 304,824,907 B (-1.88% vs CoLoRd) / zymo 168,120,059 B (-8.51% vs CoLoRd); R3 learned FASTQ 77,826,106 B (-5.021% vs FQZ4, experiment); BAMZ v1 rANS 109,754,801 / 48,523,856 / 38,859,980 B (dec 222 MB/s 1T / 570 MB/s 4T); BAMZ v2 96,243,396 / 43,297,186 / 35,435,672 B (-12.67% / -10.18% / -34.30% vs CRAM v3.1, ~0.4 MB/s 1T); E1 97 entries / 48 experiments / 15 corpora all PASS, red team 1059 ok / 305 clean_fail / 69 accepted_invalid / 0 traps, fuzzers 21,885 mutations 0 findings; full suite 180/180, selftest 10/10, `build/ontzip` 3,304,275 B sha256 `a3fb584c…` |
| Wave 2A codecs (VCF2, BEDZ) | Wave 2A | **landed** (2026-12-28): VCF2 giab 21,191,237 B (32M, 35 blocks, 28.946 bits/record, -79.3% vs BGZF, -26.25% vs VCF1) / 21,069,424 B (64M, 18 blocks, -26.67% vs VCF1), streaming 4T 335/416 MB/s; SV VCFs 148,698,125 / 26,641,900 B (larger than BGZF; small-variant caveat); BEDZ 7/7 files beat gzip -9/bgzip -l 9/zstd -19: GIAB BED 11,339,610 B (5 blocks, -64.2% vs zstd -19), pileup 10,527,968 B (13 blocks, -72.8% vs zstd -19, -81.2% vs BGZF); 64M 11,337,953 / 10,508,312 B; self-contained gzip/BGZF inflater (no zlib); full suite 200/200, selftest 11/11, `build/ontzip` 3,437,075 B sha256 `6492d961…`, `build/ontzip-linux` 3,799,144 B sha256 `bf7fc678…` |
| Wave 2B platform layer (profiles, registry, info JSON, index/random access, recovery, verify, interop, atomic output, streaming gzip, bench stdin/breakdown, table flags) | Wave 2B | **landed** (2026-12-28): `src/platform/{profiles,registry,index,info,recovery,api,interop,cli}.blood` + `src/platform/fmt.c`; root `src/io.blood` dispatch + `FmtC`/`FsxC`/`Env`, `src/main.blood` provides, `src/bam/v2.blood` `decode_block_public`; `src/table/stream.blood` rejects `--threads`/`--ref`/unknown `--mode` and writes atomically; `GzBlockReader` streaming gzip; `bench` stdin + breakdown for all codecs; oversized records `CodecError.TooLarge`; 11 new tests in `tests/platform_tests.blood`; full suite 211/211, selftest 24/24, `build/ontzip` 4,001,635 B sha256 `77423ab3…`, `build/ontzip-linux` 4,336,456 B sha256 `6d6aaa31…` |
| Wave 2C codecs (BAMZ v3, native CRAM v3.1) | Wave 2C | **landed** (2026-12-28): `src/ffi/bamz2*` regenerated model 564,912 B, payload version 3; `src/cram/*` native CRAM v3.1 (`CODEC_CRAM = 11`, `FORMAT_CRAM = 9`, payload `CRAM` v3, sequential); BAMZ v3 tumor 95,011,691 B (-13.79% vs CRAM v3.1) / normal 42,775,170 B (-11.27%) / demo 31,324,387 B (-41.92%); CRAM tumor 113,431,211 B (+2.92% vs samtools) / normal 49,526,174 B (+2.74%) / demo 41,417,884 B (-23.21%), SAM SHA matches samtools; `tests/cram_tests.blood` 3 tests + fixtures; full suite 215/215, selftest 26/26, `build/ontzip` 4,152,835 B sha256 `26aa1b99…`, `build/ontzip-linux` 4,557,192 B sha256 `0d150b59…` |
| Wave 2F codecs (FAST5, SLOW5/BLOW5) | Wave 2F | **landed** (2026-12-28): `src/fast5/` + `src/slow5/` + C sources `fast5_v2.c`, `slow5_v2.c`, `h5scan.c`, `h5scan_fast5_adapter.c`, `sf_block_impl.c`, `vbz_wrap145/148.c`, `zstd145/148_lib.c`, vendored zstd 1.4.5/1.4.8 + zlib 1.2.12; `CODEC_FAST5 = 8`, `CODEC_SLOW5 = 9`, `FORMAT_FAST5 = 10`, `FORMAT_SLOW5 = 11`, payload magics `F5Z2`/`F5Z3`/`B5Z2`/`B5Z3`; mapping A STORE chunks; `PAF27096_pass_d9de0dac_0.fast5` 149,411,680 -> F5Z2 93,610,396 B / F5Z3 92,945,118 B; `uhr_rna004_20k.blow5` 719,411,836 -> B5Z2 655,761,223 B / B5Z3 644,904,128 B; `tests/fast5_slow5_tests.blood` 3 tests + fixtures; full suite 234/234, selftest 33/33 |

Open items / notes:

1. **Runtime on x86-64 Linux verified via GitHub Actions (Wave 13+14 H2j)**: `build/ontzip-linux` is
   a valid static ELF x86-64 binary (final H2j build 12,054,816 B, sha256
   `3b53e1e7…`, BLOOD_CPU=x86-64-v3); run 53137245545 (2027-01-01) on `ubuntu-latest` passed
   asset sha256 verification, `selftest` 34/34, `corpus selftest` OK, legacy conformance 50/50
   (16 legacy, 34 current), and 9 byte-exact round-trips. (v1.0.1 release build 12,048,096 B
   `cc915742…` run 53097702144; Wave 10 H2h candidate 11,903,328 B `2cfa8746…` run
   53068715636; Wave 9 H2g build 11,817,248 B `4d847616…` run 53027258651.) (Earlier Wave 8 H2f build 11,782,048 B
   `095e2801…` passed the same checks in run 52886454198; Wave 8R build on `6379e87` was
   11,700,128 B `b2883590…`, verified in run 52866886525 with 49/49 and 7 round-trips; local
   `qemu-x86_64`/Docker are unavailable on the macOS host; the earlier Wave 3 build
   3,661,264 B `494792f8…` was never executed locally.)
2. **FQZ4 for blocks ≥ 16 MiB, FQZ1 default at 8 MiB**: FQZ4 v1 (cm) won at 16/32/64 MiB
   (83,059,897 / 82,764,716 / 82,311,743 B) but runs at 3.3–4.0 MB/s with 1.29–1.44 GB RSS and
   is historical/decode-only; current FQZ4 v2 64M is 85,626,905 B and FQZ10 is 76,418,655 B
   on SME hosts at `--threads 4` (canonical `ONTZIP_SME=0`/non-SME T=4 76,417,107 B; current
   best; FQZ9 77,103,847 B historical). FQZ1 at 8 MiB is 87,700,166 B at 424 MB/s 1T / 26.5 MB RSS. FQZ3 remains the
   fallback/decode path for blocks ≥ 16 MiB when FQZ4 cannot be used (non-template headers).
3. **FQZ4 speed/RSS tradeoff**: FQZ4 v1 81,940,062 B single-block = 5.3289 bits/base = 17.11%
   below zstd -19 = 3.7% below SPRING (historical/decode-only), but far outside the 300 MB/s
   decode target; current FQZ10 is 76,417,107 B at 1.0/0.7 MB/s 4T in Wave 6 H2d conformance
   (historical FQZ9 77,103,847 B at 0.96/1.07 MB/s 4T). Use 8 MiB FQZ1 for
   streaming, 32–64 MiB blocks (or 4 threads) when ratio matters.
4. **`enc` to stdout always writes footer flags=1** (index included); stream-mode containers
   (`flags=0`) are decoded/scanned but not emitted by the current CLI.
5. **`raw_len` limit**: `raw_len <= block_size` is enforced for non-record-aligned blocks;
   record-aligned blocks may extend by up to 4 MiB (`ONTR_EXTENSION_CAP`).
6. **Phase 2 targets not reached**: signal < 45 MB / < 5.2 bits/sample and FASTQ < 80 MB are below
   the measured floors on this corpus; see §4.9 and §5.6.
7. **Red-team status: all previously reported traps fixed and verified on the Wave 1 build `2da1d505…`** —
   3 signal codecs (SFSH rANS, SLVL, SDW1), 4 FQZ4 (cm) trap classes, and the `--codec auto`
   ONTR false positive; regression tests added (129/129). Case suite 627 checks 0 traps;
   payload fuzz all codecs 0 traps; container fuzz quick 1,470 cases 0 traps (294 timeout at
   5 s cap).
8. **VCF4 covers small and SV VCFs**: VCF4 beats BGZF on GIAB (20,599,877 B container vs
   102,304,634 B BGZF), HG002 SV Tier 1 (9,795,367 B vs 25,738,211 B) and HG002 SUP WF SV
   (19,668,485 B vs 44,040,868 B) on the Wave 12B build. Legacy VCF3/VCF1/VCF2 payloads decode
   (decode-only); VCF4 uses no reference FASTA (long REF/ALT are raw/zstd-19/LZMA1 side streams;
   Wave 12B adds an append-only container-wide side table in block 0).
9. **BEDZ v2 gzip/BGZF input is stored decompressed**: `dec` emits plain BED (logical lossless,
   not byte-identical `.bed.gz`); plain BED round-trips byte-identically. The gzip/BGZF inflater
   is self-contained (`src/bed/gz_ffi.c`, no zlib dependency). Legacy BEDZ v1 archives decode
   (decode-only).
10. **Platform layer open items**: BAM/VCF/CRAM `.oidx` is counts-only (no per-record offsets);
    POD5 P5SG read_ids are zeroed (no read-id lookup); FQZ5 random access is sequential replay;
    `recover`/`bench-recovery` read the whole container in memory; `bam2sam` streams file
    inputs but buffers stdin; VCF→BCF is deferred until `bcftools` is available; root `enc`
    stores PQT0/Parquet as generic bytes (use `table enc`); POD5 `max`/`archive` (64 MiB SCM3)
    is larger than `balanced` (8 MiB SCM3) on plasmid; FASTQ streaming `max` (85.63 MB) is
    +0.64% vs SPRING.

## 10. Wave 2 additions (2026-12-26 21:22Z+)

### 10.1 Wave 2 corpora and benchmark harness

`tools/bench.py` / `tools/bench.sh` gained Wave 2 corpora and baseline runners:

- **Corpora** (`CORPORA`): `fastq_zymo` (`corpora/wave2/zymo_gut_200k.fastq.gz`, 711,760,223 raw
  B, 317,695,885 bases, 200,000 records), `fastq_16s` (`corpora/wave2/bact_16s_barcode05.fastq`,
  1,039,248,644 raw B, 512,598,331 bases, 334,571 records), `bam_tumor` / `bam_normal` /
  `bam_demo` (`demo_tumor.bam` 207,601,904 B, `demo_normal.bam` 90,012,452 B, `demo.bam`
  69,977,139 B; references `chr20.fna` / `demo.fasta`), `pod5_plasmid`
  (`corpora/wave2/plasmid_556.pod5`, 556,222,416 B, 208 reads, 654,130,945 samples,
  1,308,261,890 raw int16 B) and `pod5_chrom` (`corpora/chrom_acc_576.pod5`, 245,311,232 B,
  966 reads, 282,753,070 samples, 565,506,140 raw int16 B). `load_corpus` handles gz/plain
  FASTQ, ONTR raw extraction, and POD5 raw int16 extraction (in memory; no decompressed corpus
  on disk).
- **`bench_bam`** (`samtools` 1.25): `orig` (as-distributed BGZF BAM, verified by hashing
  `samtools view`), `bgzf` (`samtools view -b -@ (t-1)`), `bgzf9` (`-O bam,level=9`), `cram31`
  (`-C -T ref -O cram,version=3.1`), `cram31-l9` (`-O cram,version=3.1,level=9`). Decoded SAM
  is hashed streaming (`run_process_hash_stdout`) and compared to the original SAM SHA-256 and
  byte length.
- **`bench_vbz_pod5`**: sum of `pod5.vbz_compress_signal` over all reads of a native `.pod5`
  (in-process pod5-python; RSS is the Python process peak including numpy+pod5 and mmap).
- **`bench_pod5_raw`**: streams concatenated raw int16 samples from a `.pod5` into an encoder
  stdin (FLAC -8 / zstd -22), writes the compressed archive to a temp file, decodes it with
  stdout hashed streaming, and compares to the samples SHA-256. No raw corpus on disk.
- **`run_wave2_baselines`** / `baselines --only wave2|fastq_zymo|fastq_16s|bam|pod5|
  pod5_plasmid|pod5_chrom`: runs the Wave 2 baseline matrix. `verify` checks Wave 2 reference
  bytes alongside Wave 1; the leaderboard renders Wave 2 FASTQ, BAM/CRAM, POD5 and
  ONTZ/experiment sections plus a Wave 2 headline comparison.
- **Specialized tools** (rebuilt from source on arm64; binaries in
  `~/.local/ontzip-tools/bin/`): SPRING commit `12a71c1` (SHA-256 `ff5b6d2e…`, validated
  85,078,528 B on `gm24631_271.fastq.gz`), CoLoRd 1.2.1 commit `25b2860` (SHA-256
  `fc67c390…`), wrappers `spring-dec` / `colord-dec` (out=`/dev/null` for measurement, out=`-`
  streams via FIFO for SHA-256 verification). Arm64 patches: SPRING CMake AppleClang + zutil
  `fdopen` macro removal; CoLoRd `mmintrin`/`xmmintrin` prefetch stubs, libdivide `operator==`
  fix, KMC `defs.h`/`cpu_info.cpp`/`intr_copy.h` arm64 stubs.
- **Wave 2 baseline results** (full tables in `docs/BENCHMARKS.md` and
  `docs/benchmarks/wave2_baselines.md`): CoLoRd is the strongest lossless FASTQ baseline on both
  Wave 2 corpora (183,765,606 B zymo = 4.6275 bits/base; 310,677,652 B 16S = 4.8487 bits/base);
  SPRING fails round-trip on zymo (38,118/200,000 headers corrupted at internal `@`) but passes
  on 16S (348,765,696 B); CRAM v3.1 level 9 is the strongest aligned baseline (109,816,467 B
  tumor, 48,047,252 B normal, 53,724,957 B demo); FLAC -8 is the strongest POD5 signal baseline
  (553,602,435 B plasmid, 242,558,776 B chrom; VBZ 553,997,927 / 244,780,185 B; zstd -22 raw
  int16 288,690,528 B chrom).
- **Parquet+zstd and VCF add-on** (`experiments/vcf-parquet/scripts/parquet_vcf.py`, pyarrow 22.0.0): Parquet
  zstd L19 on `gm24631_271.fastq.gz` `name/seq/qual` is 94,730,482 B (6.1607 b/base; 18.6% larger
  than FQZ9 77,103,847 B, 9.6% larger than FQZ4 v2 64M 85,626,905 B, 7.4% larger than FQZ1 8M
  87,700,166 B); on `demo_tumor.bam` SAM columns it is 130,075,867 B (4.6354 b/base; 18.4% larger
  than CRAM v3.1 L9 109,816,467 B, 37.3% smaller than the original BAM); default zstd L3 is
  114,635,137 B / 176,376,081 B. Both round-trip
  SHA-256 match. VCF from `demo_tumor.bam` + `chr20.fna` (3,491 SNPs on 3,055,824 pileup
  positions) is 26,344 B BGZF (60.37 bits/variant) / 28,879 B gzip -9 (66.18 bits/variant) — a
  lossy variant summary, compared only at its own level. Track C's native BAM codec was still in
  progress at 00:20 UTC (`build/ontzip` trapped in `Bytes.consume` on `demo_tumor.bam`).

### 10.2 Wave 2 codec additions

- **BAMZ native BAM codec** (`src/bam/{codec,stream,bgzf,ref,rans,zstd}.blood`; codec ID 5,
  payload magic `BAMZ`; Track C): columnar BAM sections (header, qname/flag/rname/pos/mapq/cigar/
  rnext/pnext/tlen/seq/qual/aux), reference-guided sequence/quality coding with `--ref`, rANS
  entropy coding, zstd metadata; streaming reader accepts raw BAM or BGZF `.bam` (multi-member,
  stdin/stdout), validates BGZF member CRC/ISIZE and EOF marker, rejects trailing bytes after
  EOF; effective 32 MiB blocks by default; auto-detected by `--codec auto`; `enc`/`dec`/`bench`/
  `info` supported. Decoded output is uncompressed BAM (not byte-identical BGZF); SAM SHA-256 and
  raw BAM SHA-256 match. Results: `--ref` 107,038,839 / 47,425,190 / 38,859,980 B (-2.53% /
  -1.29% / -27.67% vs CRAM v3.1 L9), no-ref 114,758,168 / 51,427,738 / 39,407,476 B. 13 new
  `tests/bam_tests.blood`; full suite 170/170; red-team bam group 0 traps.
- **SCM2 signal codec** (`src/signal/scm2.blood`; magic `SCM2`, `--codec signal-scm2` /
  `--signal-mode scm2`; Track D2): 1080 read-clustered contexts, 144-symbol sign/magnitude rANS
  (TOT=8192), 2^20-sample chunks, 16 predictor configs selected per read, per-block delta-coded
  table (~34 KB), 4-lane SIMD predictor/context + branchless renorm. Integrated for blocks
  ≥ 24 MiB; `--codec signal-scm2` defaults to 64M blocks. Results: 56,055,846 B = 6.490 b/s
  integrated (-0.028% vs SCM1, -6.31% vs VBZ), dec 217.3 MB/s 1T integrated / 183.6 MB/s
  streaming; CLI 64M 56,092,001 B = 6.494 b/s; plasmid_subset 116,799,932 B = 6.395 b/s.
- **Native `.pod5` container** (`src/pod5/container.blood`, `src/ffi/pod5_reader.{c,h}`; codec ID
  4; Track D1): block 0 `P5MD` (32-byte header + skeleton + n_blobs × 20-byte entries), `P5SG`
  signal blocks (8-byte header + SCM1/SEDG-compressed ONTR payload; decode re-VBZ-compresses each
  row with libzstd 1.5.7 and splices blobs at original offsets), `P5FB` fallback blocks (24-byte
  header + original blob bytes, 2 MiB chunks) when level-1 VBZ recompression differs. Large-
  skeleton fix raises header `block_size` to cover `P5MD`, any single ONTR record and 2 MiB
  fallback chunk (capped at 64 MiB). `--codec pod5` / `--codec auto`, `dec` auto-detects `P5MD`,
  `info` (`codec: pod5 (1)`, `pod5: yes`), `bench --codec pod5`. Results: plasmid_556 514,970,977
  B (6.298 b/s, -7.04% vs VBZ), chrom_acc_576 230,234,889 B (6.514 b/s, -5.94% vs VBZ),
  byte-identical SHA-256. 5 new `tests/pod5_tests.blood`; fixtures `tiny_vbz.pod5`,
  `tiny_uncompressed.pod5`, `tiny_fallback.pod5`.
- **Reference-guided FASTQ** (`src/fastq/ref_ref.blood`, `src/fastq/ref_codec.blood`; FQZR
  payload, codec ID stays 2; Track A2): FASTA loader (XXH64(seq) mixed with contig lengths),
  open-addressing minimizer index (K=15, W=16, canonical 2-bit k-mer), diagonal-bucket mapper
  (1024 buckets, bounded probe, ±64 tolerance), greedy Rice(k=6) edit-script builder (2-bit
  sub/ins/del ops, 4..64 bp wide indel resync), FQZR payload (68-byte header + ref name + zstd-9
  header section + sequence section + FQZ1 quality coder); per-read mapped threshold 1.9
  bits/base; non-ACGT/lowercase reads raw fallback; malformed FASTQ falls back to FQZ1.
  `--ref` on `enc`/`dec`/`bench`; missing/wrong ref exits 1 cleanly. Results: demo_tumor
  117,395,892 B (4.2408 b/b, seq 0.3905 b/b), demo_normal 51,050,705 B (4.3108 b/b), demo
  40,190,961 B (5.3093 b/b), gm24631 87,195,811 B (5.6706 b/b). 12/12
  `tests/fastq_ref_tests.blood`.
- **FQZ4 v2** (`src/fastq/cm_v2_{rans,seq,qual,codec}.blood`; same `FQZ4` magic, version byte 2;
  v1 decode kept; Track B): static two-pass rANS, 4-way interleaved chunks, fingerprint match
  model (16-mer hash, 32-bit verification, delayed write, ring buffer), hierarchical pruned
  order-7..10 sequence tables (order-10 only for blocks ≥ 64M bases, adaptive sampling),
  hierarchical quality tables (B2=(prev1,base,hp7) → d2 → prev_base → qrp4 → next_base, M=4096,
  packed cums). Results: gm24631 single-block 84,033,924 B = 5.4650 b/b (-1.23% vs SPRING,
  +2.55% vs v1, dec 99.0 MB/s = 29x v1, RSS 650 MB); zymo single-block 173,646,091 B = 4.373
  b/b (-5.51% vs CoLoRd, dec 93.3 MB/s); CLI 32M 86,705,712 / 185,447,570 B (dec 102.1 / 92.2
  MB/s, RSS 243 / 161 MB). Blocks < 16 MiB still dispatch to OVL/FQZ3.
- **Learned/neural signal model** (`experiments/sig-neural/`, experiment only; Track R2): MLP
  52→48→48→72 int8 + NEON SDOT + LZMA-style range coder (TOT=16384, 72 symbols, per-read
  independent encode/decode across 8 pthreads). Results: signal_subset 55,737,508 B = 6.4532
  b/s (-0.595% vs SCM1, -6.84% vs VBZ); plasmid trained 520,958,279 B = 6.3713 b/s (+0.468% vs
  SCM1). 5.1693 b/s floor is non-causal; causal rate ~6.4 b/s.
- **VCF + Parquet comparison** (`experiments/vcf-parquet/`, Track R4): Parquet zstd L19 tuned
  130,076,336 B on demo_tumor.bam (18.5% larger than CRAM v3.1 L9, 21.5% larger than BAMZ
  `--ref`); columnar VCF prototype v2 14,152,349 B on Sniffles2 SV VCF (-51.5% vs BGZF) and
  42,178,484 B on happy small-variant VCF (-60.1% vs BGZF). VCF is lossy vs raw reads; compare
  only at VCF level.
- **Native VCF codec** (historical VCF1/VCF2 section; current VCF4 in §10.14; `src/vcf/{rans,codec,stream}.blood`; codec ID 6, payload magics `VCF1` +
  `VCFR` zstd fallback; Track R5): VCF1 columnar adaptive range coder (CHROM same-bit/dict, POS
  delta bucket+extra bits, ID/QUAL/FILTER dicts, REF/ALT SNP class + pair dict + prefix/suffix +
  base tree with escape, INFO pattern dict + BS position-delta + Regions dict + generic dict,
  FORMAT pattern dict, per-sample GT dict (prev/prev2 context), BK/BD/QQ canonical cents hi/lo
  tree, BI/BVT/BLT derived from REF/ALT/GT with exception dicts, generic dict; header zstd-19;
  trailing-newline flag; 32-bit length fields for long fields; VCFR fallback for irregular
  input). Accepts raw `.vcf`, plain-gzip and BGZF `.vcf.gz`, auto-detected by `--codec auto`;
  `enc`/`dec`/`bench`/`info` supported. Results on `giab_hg001_happy.vcf.gz` (102,304,634 B
  BGZF; 1,160,380,574 raw; 5,856,769 records): **28,733,704 B** (35 blocks, 39.248
  bits/variant, 3.560x BGZF; -71.9% vs BGZF, -68.2% vs bgzip -l 9, -68.8% vs gzip -9, -56.8% vs
  zstd -19, -55.3% vs zstd -22, -71.0% vs Parquet L3, -56.8% vs Parquet L19); 4T enc 520.3 /
  dec 580.2 MB/s; decode SHA-256 matches raw; E1 conformance 19/19 PASS, payload fuzz
  1,269/1,269 clean_fail; 7 tests in `tests/vcf_tests.blood`. **Superseded by VCF2 in §10.4.**
- **Parquet table mode** (`tools/parquet_ontz.py` + `src/table/` PQTZ + `ontzip table enc|dec`;
  Track R5): generic lossless container on `.parquet` is a byte-identical STORE wrapper
  (+816…+1,264 B); table mode routes FASTQ-shaped tables to FQZ4 (gm24631 84,034,209 B archive /
  84,033,981 B core, -11.3% vs Parquet L19), SAM-shaped tables to BAMZ (demo_tumor 117,063,668 B
  archive / 117,063,008 B core no-ref; 109,755,205 B archive / 109,754,545 B core `--ref
  chr20.fna`; -10.0% / -15.6% vs Parquet L19, -0.06% vs CRAM v3.1 L9) or PQTZ columnar
  (85,824,761 B FASTQ, 114,114,912 B SAM no-ref); table equality + canonical hash match; E1
  table conformance 11/11 PASS on `happy_200k.pqt0`.
- **Joint run-level archive** (`experiments/joint-archive/`, experiment, rejected; Track R1):
  plasmid_556.pod5 + matched basecalls `plasmid_basecalls.fastq` (203 records, 15,383,355 B,
  7,672,494 bases; 5 UUIDs missing; basecalls do not align to signal at base level). Best
  separate sum 518,321,786 B (native pod5 514,970,977 + FQZ4 3,350,809) vs 10% target
  466,489,607 B; empirical cross-layer gain ≤ 2.53 MB (0.49%), joint projection 515.79 MB
  (49.3 MB above target). Basecall baselines: FQZ4 3,350,809 B, SPRING 3,636,224 B, FQZ1
  3,658,610 B, zstd -19 4,103,445 B, gzip -9 4,542,395 B; CoLoRd segfault.
- **Wave 3 additions** (SCM3 + native pod5 SCM3, FQZ5, BAMZ v2, W3-P1 rANS/SCM2 v6/FQZ4 v2,
  R3 learned FASTQ experiment, E1 final conformance/red-team): see §10.3 below.

### 10.3 Wave 3 codec additions

- **SCM3** (`src/signal/scm3.blood`; magic `SCM3`; `--codec signal-scm3` / `--signal-mode
  scm3`; W3-S1): SCM2 predictor/config selection + 13-bit rANS + 4-lane SIMD decode with
  per-block selectable context granularity (modes 0=1080 SCM2 exact, 1=360, 2=240, 3=120,
  4=540, 5=600; header byte 33 = ctx_mode). Encoder aggregates 1080 counts into each mode,
  estimates stream bits + table bytes, picks the minimum, then collects exact counts in the
  chosen mode; table coder `chain_ref(c, mode)` is mode-aware. `--codec signal-scm3` on ONTR
  defaults to 8M blocks. Results: signal_subset SCM3 64M 56,092,001 B = 6.4942 b/s (dec 185
  MB/s 1T), 8M 56,307,718 B = 6.5192 b/s (dec 166 MB/s 1T); plasmid ONTR FIFO 8M 511,419,166 B
  = 6.2546 b/s. <55 MB / >300 MB/s 1T targets not met.
- **Native pod5 SCM3** (`src/pod5/container.blood`; W3-S1): `--codec pod5` routes P5SG blocks
  to SCM3; container concatenates all signal rows of a read into one ONTR record (164 → 86
  signal blocks on plasmid), skips fallback rows from the signal stream (stored only in P5FB
  and emitted from there on decode), decodes with `min(threads,3)` inflight when the header
  block size is large. Results: plasmid_556 511,722,541 B = 6.2583 b/s (91 blocks; -7.63% vs
  VBZ, -7.56% vs FLAC -8, -0.63% vs SEDG 8M 514,970,977; enc 4T 18.86 s / 925 MB, dec 4T 4.54 s
  / 329 MB, dec 1T 10.80 s / 248 MB); chrom_acc_576 230,175,242 B = 6.5124 b/s 8M (73 blocks;
  enc 12.10 s 4T / 378 MB, dec 1T 4.98 s / 31 MB) and 229,329,414 B = 6.4885 b/s 64M (10
  blocks; enc 32.13 s 1T / 526 MB, dec 1T 5.22 s / 182 MB); byte-identical SHA-256. Pod5
  container semantics changed without bumping `P5_VERSION` (ONTR records now per-read, fallback
  rows omitted from the signal stream; old containers with fallback rows fail cleanly, old
  containers without fallback rows still decode). `--codec auto` on pod5 uses FAST
  (525,714,496 B) rather than MAX/SCM3 (511,722,541 B).
- **FQZ5** (`src/fastq/cons_{codec,hdr,seq,qual}.blood`; container `CODEC_FASTQ` + mode 200,
  payload magic `FQZ5`; `--codec fastq-cons`, alias `fqz5`; A1): tokenized `key=value` header
  schema with per-column modes (UUID_EQ, UUID_EQ_EXC, UUID, INT, TS, DICT, RAW), packed sequence
  lengths, UUID bit packing (122 bits v4 / 126 bits variant-2); raw SMix context-mixing DNA
  coder (9 contexts: orders 4, 6, 8, 9, 10, 12, 14, 16 + match; logistic mixer + APM selected
  by `(node, prev_base, match_length_bucket)`; `SM_LIMIT=4096`, `SM_WSHIFT=11`, APM rate 4 /
  weight 1/2; SMix state shared sequentially across blocks; contig/diff path disabled); QMix
  adaptive bit-tree quality coder for K≤89 (6-bit tree K≤64, 7-bit otherwise, 8 context
  models, delta mapping `q=(qraw-p1+K)%K`, reverse-order coding, WM=15, AC=0, QHASH_BITS=18,
  QLIMIT=1024, WSHIFT=14, APM_W=2, APM_RATE=6; fallback to `ovl.encode_qual` for K>89).
  Non-conforming blocks fall back losslessly to FQZ1/FQZ3/FQZ4; default block 64 MiB. Results:
  16S 304,824,907 B = 4.757 b/b (-1.88% vs CoLoRd 310,677,572, -12.60% vs SPRING 348,765,696,
  -24.04% vs zstd -19); zymo 168,120,059 B = 4.234 b/b (-8.51% vs CoLoRd 183,765,527, -18.97%
  vs SPRING 207,489,536, -21.73% vs zstd -19); 64M slices 16S 20,037,634 vs CoLoRd 21,609,325
  (-7.3%), zymo 15,958,446 vs 17,372,882 (-8.1%); enc/dec 3.9–5.4 MB/s; 15–35% target not
  reached (quality is the floor).
- **BAMZ v1 rANS** (`src/bam/codec.blood`, `src/bam/rans.blood`; `METHOD_RANS = 3` for QUAL and
  SEQ; old `METHOD_RANGE` decode kept; W3-P1): QUAL order-1 static rANS, 128 contexts × 128
  symbols, prec=10 (512 KB slot table), 4 interleaved chunks, flat prev chain, 42-byte header +
  32,768-byte u16 freq table + has_q bitset + 4 streams; SEQ model B context = rcode*5 + prev1
  (25 ctx × 5 sym), prec=10, 4 interleaved chunks, flat prev1 chain, 292-byte header + 4
  streams; decoder builds `rcode_arr` from ref/cigar then 4-way decode; escapes replaced in
  qbuf; `all_hq` fast path; `build_md` optimized (AUX 22 → 12 ms/block). Results: demo_tumor
  `--ref` 109,754,801 B (+2.54% vs old range-coded 107,038,839), normal 48,523,856 (+2.32%),
  no-ref 52,358,745 (+1.81%); dec 1T 222 MB/s real / 227 user, 4T 570 MB/s; enc 1T 51.4 / 4T
  149.8 MB/s; SHA-256 identical on all.
- **BAMZ v2** (`src/bam/v2.blood`, `src/ffi/bamz2.c` + headers + embedded model; codec id 7,
  `--codec bam2`; W3-B1): learned 111-feature 256×2 int8 MLP quality model (564,912 B embedded
  as `src/ffi/bamz2_model.h`), strand-aware `flagb` feature, 4-bit-packed zstd -19 soft-clip
  stream inside SEQ, MM/ML fixes (explicit `nparts`, raw MM part counting, growable
  `prev_mm_deltas`, ML split modes ml1/mlx/ml2/mlraw), 32-context match flags, 14-bit QUAL
  frequencies, bitlen-tree CIGAR escapes. Results: demo_tumor `--ref` 96,243,396 B (3.4297
  b/b, -12.67% vs CRAM v3.1 110,211,169, -10.09% vs v1 range 107,038,839, 2.157x vs BGZF);
  normal 43,297,186 B (3.5678 b/b, -10.18% vs CRAM, -8.70% vs v1); demo 35,435,672 B (3.9687
  b/b, -34.30% vs CRAM, -8.82% vs v1); QUAL 3.0575 / 3.1941 / 3.4418 b/q; slow max-compression
  tier (~0.35–0.40 MB/s 1T, ~1.0–1.4 MB/s 4T); v1 rANS stays fast path. Raw BAM `gzip -dc`
  SHA-256 matches on all three corpora.
- **SCM2 v6 kernel** (`src/signal/scm2.blood`; W3-P1): ported v6 4-lane SIMD kernel (precomputed
  lvb thresholds `s2_thr`, `ctx_base_v` incremental context base, hoisted 8-byte extra-bit
  loads with one max check, branchless 2-byte renorm, `store_u16_le_slice` stores, guard
  counters in slow symbol search); bitstream unchanged; guard fix `n_reads > raw_len/54`.
  Results: 64M dec 1T 209/203 MB/s (vs old 187/180), 4T 203 MB/s; 8M dec 1T 152/150 MB/s, 4T
  384 MB/s; 64M 56,092,001 B, 8M 56,559,437 B.
- **FQZ4 v2 seq decode** (W3-P1): 1T 110.6/109.6 MB/s gm32 (86,705,711 B), 133.8/132.8 MB/s
  zymo32 (185,447,162 B); target >150 MB/s 1T not met.
- **R3 learned FASTQ quality model** (`experiments/r3-learned/`, experiment only, not
  integrated): embedding MLP over 87 causal features, hidden 320, 2 layers, int8 quantized;
  89-symbol softmax → exp table → 65536-total frequency range coder; FQZ4 SMix sequence and
  header coders ported bit-exact. Results on gm24631: 77,826,106 B vs FQZ4 81,940,062 (-5.021%;
  qual 51,465,767 B = 3.3470 b/q vs 3.6401; seq 25,872,482 B = 1.6826 b/b; model 392,560 B;
  hdr 95,263 B); 0.40/0.38 MB/s 1T; MLX/Metal training ~15 min.
- **E1 conformance/red-team final**: 97 entries / 48 experiments / 15 corpora all PASS, 0
  failures, 100% SHA-256; red team 1059 ok / 305 clean_fail / 69 accepted_invalid / 0 traps;
  fuzzers 21,885 mutations 0 findings; run spans builds `03a1caf3…` (45 entries), `76d9c192…` (46 entries) and `a3fb584c…` (6 bam2 rows).

### 10.4 Wave 2A codec additions (2026-12-28)

Superseded for current builds by Wave 2G1 (§10.8) and Wave 6C (§10.14): VCF4 replaces VCF3, BEDZ v2 replaces BEDZ v1.

- **VCF2** (`src/vcf/codec.blood`, `src/vcf/rans.blood`; codec ID 6, `VCF1` magic + `VCFR`
  fallback; Wave 2A): VCF2 keeps the VCF1 container contract and adds cross-sample same-bit
  (QQ/GT/BD/BK/generic), semantic GT classes, QQ hi 8-bit tree context `(gt,bi,region)` + lo
  6-bit tree context `hi`, POS delta bucket context `(prev_bucket,avg4,prev_conf)`,
  REGIONS/FORMAT/BS/BD/BK contexts, derived BI/BVT/BLT with exception dicts, trimmed indel
  REF/ALT with order-1 base tree + `(ref_len,alt_len)` pair dict, SNP ref/alt base tree
  conditioned on refbase, CLS/NALT. Results on `giab_hg001_happy.vcf.gz` (102,304,634 BGZF;
  1,160,380,574 raw; 5,856,769 records): **21,191,237 B** at 32 MiB (35 blocks, 28.946
  bits/record, 54.758x raw, 4.828x BGZF; -79.3% vs BGZF, -76.5% vs bgzip -l 9, -77.0% vs gzip
  -9, -68.1% vs zstd -19, -67.0% vs zstd -22, -78.6% vs Parquet L3, -68.1% vs Parquet L19;
  -26.25% vs VCF1 28,733,704 B); 64 MiB **21,069,424 B** (18 blocks, 28.780 bits/record,
  -26.67% vs VCF1); streaming 4T enc 3.46 s (335 MB/s) / dec 2.79 s (416 MB/s), RSS 292 / 225
  MB; decode SHA-256 matches raw `de5edef1…`; `--codec auto` same 21,191,237 B. Root streaming
  block splitting cuts at the last newline in the filled buffer, so containers are slightly
  smaller than prototype payload sums (21,191,688 / 21,070,641 B); root payload sums 21,188,949
  / 21,068,224 B. SV VCFs with long REF/ALT/INFO are larger than BGZF: `hg002_sup_wf_sv.vcf.gz`
  546,000,094 raw / 44,040,868 BGZF → 148,698,125 B (17 blocks, 33,222.1 bits/record, +237.6%
  vs BGZF); `hg002_sv_tier1_v0.6.vcf.gz` 154,770,760 raw / 25,738,211 BGZF → 26,641,900 B (5
  blocks, 2,879.7 bits/record, +3.5% vs BGZF); both SHA-256 match raw. VCF2 is a small-variant
  codec; keep BGZF/gzip for SV VCFs. Tests: 10 in `tests/vcf_tests.blood` (7 existing + 3 new:
  VCF2 indels/multi-sample/missing values + `encode_block_stats`, VCFR fallback on duplicate
  FORMAT keys, CLI enc/dec/bench/auto). E1 conformance/red-team/fuzz were not rerun for VCF2.
- **BEDZ** (`src/bed/{codec,stream,gz}.blood`, `src/bed/gz_ffi.c`; codec ID 10, format ID
  `FORMAT_BED = 8`, payload magic `BEDZ`; Wave 2A): columnar rANS BED codec reusing
  `ontzip.vcf.rans` and `ontzip.bam.zstd`; `encode_into`/`decode_into` wrappers plus prototype
  `encode_container`/`decode_container`. `src/bed/stream.blood` splits at line boundaries
  (block 0 carries leading header lines), defaults to 32 MiB via `effective_block_size` (maps
  the 8 MiB default to 33,554,432), parallelizes encode/decode with `std.tasks.par_map`, and
  provides `decode_prefixed`, `decode_container_mem`, `decode_compare_mem`, `bench`,
  `looks_like_bed`, `looks_like_bed_text`, `path_is_bed`, `split_bed_ranges`. `src/bed/gz.blood`
  provides `GzC`; `src/bed/gz_ffi.c` is a self-contained RFC 1951/1952 gzip/BGZF inflater (no
  zlib headers/libz; concatenated members, CRC32/ISIZE verification, probe/fill two-pass),
  verified against `gzip -dc` SHA-256 on both BED.gz files. gzip/BGZF BED input is stored
  decompressed; `dec` emits plain BED (logical lossless, not byte-identical `.bed.gz`); plain
  BED round-trips byte-identically. Results on 7 real files (32 MiB default): GIAB BED
  166,794,900 → **11,339,610 B** (5 blocks, 14.709x raw, -64.2% vs zstd -19, -72.4% vs gzip -9,
  -65.7% vs bgzip -l 9); BED18 pileup 417,539,127 raw / 55,948,955 BGZF → **10,527,968 B** (13
  blocks, 39.660x raw, -72.8% vs zstd -19, -80.5% vs gzip -9, -77.3% vs bgzip -l 9, -81.2% vs
  original BGZF); 64M 11,337,953 / 10,508,312 B. All 7 files beat gzip -9, bgzip -l 9 and zstd
  -19. Streaming 4T GIAB enc 1.18 s (141 MB/s) / dec 0.90 s (185 MB/s), RSS 459 / 148 MB;
  pileup enc 3.74 s (112 MB/s) / dec 0.90 s (464 MB/s), RSS 973 / 161 MB. Codec bounds widened:
  `FileCodec` <= 10 || 255, `BlockCodec` <= 10, `IndexEntry.decode` codec <= 10; existing
  invalid-codec tests updated 8 -> 11; `ZstdC` needs propagated through `src/codec.blood`,
  `src/container.blood`, `src/io.blood`; `src/main.blood` provides `ontzip.bed.gz.GzC`. CLI:
  `enc --codec bed`/`auto` detect plain BED, `.bed.gz`, BGZF (including stdin); `dec` dispatches
  codec 10; `bench --codec bed`/`auto`; `info` shows `codec: bed (10)`, `block_size: 33554432`,
  `codec_blocks: ... bed=5`, footer valid; `--help` includes `bed` and the gzip/BGZF BED note.
  Tests: 17 in `tests/bed_tests.blood` (12 ported + 5 new: registry/format mapping, codec
  dispatch, detection/range splitting, CLI plain+gzip enc/dec/auto/bench/info, CLI multi-block);
  selftest adds "bed codec round-trip" (11/11).
- **Wave 2A gates**: `blood check` ok; `blood lint` 0 findings; `blood test` 200/200; `blood
  build -o build/ontzip` ok; `./build/ontzip selftest` 11/11; `build/ontzip` 3,437,075 B sha256
  `6492d961f3985b7a7b93f11cb10ff0fda98ca5885a9913b6b109e5a1fe9ff304`; `make linux` ok;
  `build/ontzip-linux` 3,799,144 B static x86-64 ELF sha256
  `bf7fc67834882b62df69dfd6f6b314cc517b8bf049a39fc9d41af6e292a7ff1f` (runtime on x86-64 Linux
  unverified locally). Conformance/red-team/fuzz suites were not rerun for Wave 2A.

### 10.5 Wave 2B platform layer additions (2026-12-28)

- **Modules**: `src/platform/profiles.blood` (4 profiles × 6 formats = 24-row matrix; `resolve`
  also handles BED; `archive` = `max` + verify + index), `registry.blood` (`ontzip.registry.v1`
  codec IDs 0–7, 10, 11, and 12, payload magics, versions, status, random-access class,
  compatibility policy), `index.blood` (footer block index, `.oidx` sidecar record index,
  `Reader` with `pread` block/range/record/read access, FQZ5 sequential replay,
  POD5/BAM/BAM2/VCF dispatch, FQZ9 sequential-only rejection),
  `info.blood` (`ontzip.info.v1` JSON + text renderer, shallow/deep inspection, integrity,
  sidecar auto-detection), `recovery.blood` (`ontzip.recovery.v1`, resync on `OBLK`, optional
  rebuild), `api.blood` (encode/decode/verify file/bytes, gzip FASTQ auto-decompression,
  `write_file_atomic`, plan validation), `interop.blood` (`bam2sam`, `pod5-to-ontr`),
  `cli.blood` (verify/profiles/codecs/index/get-*/recover/bam2sam/bench-random/bench-recovery),
  `fmt.c` (25-line atomic rename/unlink FFI).
- **Root wiring**: `src/bam/v2.blood` exposes `decode_block_public`; `src/io.blood` dispatches
  all platform commands and provides `FmtC`/`FsxC`/`Env`; `src/main.blood` provides them;
  `package.blood` adds FFI symbols `ontzip_fmt_g`, `ontzip_fmt_g_f32`, `ontzip_rename`,
  `ontzip_unlink` and `c_source src/platform/fmt.c`.
- **Profiles measured (Wave 2B root build)**: signal fast 57,484,252 B (54 blocks SFSH) /
  balanced 56,307,718 B (16 blocks SCM3) / max 56,092,001 B (2 blocks SCM2); FASTQ gzip
  streaming fast 87,700,166 B (30 blocks FQZ1, 3,886 records, 123,012,560 bases) / archive
  85,626,905 B (4 blocks FQZ4, verified=true, index 3,886 records/15,704 B); BAM `demo.bam
  --ref demo.fasta` fast 39,582,837 B (4 blocks); VCF fast 21,191,237 B (35 blocks, 2.70 s /
  429.8 MB/s encode, RSS 289.4 MB); POD5 `chrom_acc_576.pod5` fast 232,393,550 B (73 blocks);
  BED tiny fast 211 B (format bed, BEDZ, records 3); table `happy_200k.pqt0` 2,679,418 B
  (SHA-256 `e4960af6…`). Wave 1 prototype profile numbers for the remaining rows are in
  `docs/PLATFORM.md` (VCF rows superseded by Wave 6C VCF4 numbers).
- **Info JSON**: `ontzip.info.v1` adds `schema`, `format` (`name`, `payload_magic`,
  `container_codec_id`, `container_codec`, deep `records`/`bases`/`samples`/`reads`),
  `record_index`, `integrity`, and per-block `payload_magic`/`payload_version`/`random_access`.
  AUTO header format detection uses block 0 payload magic. POD5 disambiguation reports
  `format.name=pod5`, `payload_magic=P5MD`, `container_codec_id=1`, `container_codec=signal`;
  POD5 deep `records` = `reads` (P5SG ONTR records), `samples` from P5MD; BAM deep `bases`
  sums `l_seq` at record offset +20 (fixed from the prototype's wrong offset). Text output
  includes `schema`, `format`, `record_index`, `integrity`, and block `magic`/`ver`/`access`.
- **Index/random access**: `index build/show`, `get-block`, `get-range`, `get-record`,
  `get-read` verified on ONTR (UUID from record 1), FASTQ (record 2), POD5 (record 0 with
  `--index`). `bench-random signal_fast.ontz --samples 20 --range-len 4096` → index_load 387
  µs, block median 5,328 µs (502.1 MB/s), range median 4,658 µs, record median 4,308 µs, 0
  errors.
- **Recovery/verify**: truncate-footer recovery reproduces `signal_subset.ontr` raw bytes;
  corrupt payload + `--rebuild` passes `verify` with 53/54 blocks; `bench-recovery` all 10
  variants `verified=true`, `truncate_footer`/`corrupt_payload` `rebuilt_ok=true`; corrupt
  container `verify` exits 1 with `blocks_failed: 1`, `checksum_mismatch`.
- **Interop**: `bam2sam` streams file inputs block-by-block (stdin buffered), matches
  `samtools view -h --no-PG` SHA-256 `7261aa72…` on raw `demo.bam` and ONTZ BAM container with
  `--ref demo.fasta`; BAM2 container `small.bam` matches samtools; `pod5-to-ontr --stride 4` on
  `chrom_acc_576.pod5` matches `signal_subset.ontr` SHA-256 `b647f6ca…`.
- **Validation/atomic output**: failed enc/dec/table preserve existing sentinel output and
  leave no output/tmp; `table --threads`/`--ref`/`--mode sam` exit 2; gzip + `--ref`/
  `fastq-cons` exit 2; oversized BAM (4.5 MB record) and VCF (4.5 MB line) enc fail exit 1
  `CodecError.TooLarge` with no output; Parquet/PQT0 generic enc reports format
  parquet/pqt0 honestly; `enc`/`dec --json` works (stdout for file output, stderr when binary
  output is stdout); `enc --verify --index` works.
- **Tests/gates**: 11 new tests in `tests/platform_tests.blood`; `blood check` ok; `blood lint`
  0 findings; `blood test` 211/211; `blood build -o build/ontzip` ok; `./build/ontzip selftest`
  24/24; `make linux` ok; `build/ontzip` 4,001,635 B sha256
  `77423ab37808e6973b5dca8d75d61c38487198fde3456f9bf3bd7711a819dec4`; `build/ontzip-linux`
  4,336,456 B static x86-64 ELF sha256
  `6d6aaa31036b79833bd0fba6b7256fa096cd196a7c1d7448410127b637a0bba6` (runtime on x86-64 Linux
  unverified locally). Conformance/red-team/fuzz suites were not rerun for Wave 2B.

### 10.6 Wave 2C codec additions (2026-12-28)

CRAM numbers in this section are superseded by CRAM v2 in Wave 2G1 (§10.8); BAMZ v3 remains
historical (BAMZ v4 was current in Wave 2C; Wave 6B makes BAMZ v5 current).

- **BAMZ v3**: `src/ffi/bamz2.c`, `src/ffi/bamz2_common.h`, `src/ffi/bamz2_feat.h`,
  `src/ffi/bamz2_model.h` regenerated from `model.bamq` (564,912 B); `src/bam/v2.blood` API
  unchanged. MISC dedupe plan for supplementary/secondary SEQ+QUAL (764 records / 3,040,928
  bases on tumor), 16-bit QUAL frequency precision, fixed-reference retrained model, faster
  `model_forward`/`qstate`, MM/ML duplicate-tag dedupe. Payload version 2 -> 3; v2 blocks are
  legacy decode-only in the current build. Registry `MagicDef` BAMZ codec 7 version 3;
  `CodecDef` description updated.
- **BAMZ v3 root results** (8 MiB blocks, 4T): tumor 95,011,691 B (3.3858 b/base; -13.79% vs
  CRAM v3.1 110,211,169, -13.48% vs CRAM -9 109,816,467, 2.185x vs BGZF); normal 42,775,170 B
  (3.5248 b/b; -11.27% vs 48,205,626, -10.97% vs 48,047,252, 2.104x vs BGZF); demo 31,324,387 B
  (3.5084 b/b; -41.92% vs 53,936,768, -41.69% vs 53,724,957, 2.234x vs BGZF). Decoded BAM
  SHA-256: tumor `a1258890…`, normal `656f95f8…`, demo `cdb6ed56…` — all match raw BAM. Root
  8 MiB containers are slightly smaller than C CLI 32 MB sizes (95,012,063 / 42,775,177 /
  31,325,536 B). Encode 286 / 191 / 100 s, decode 356 / 188 / 84 s (host load varied).
- **Native CRAM v3.1**: `src/cram/{cram.blood,stream.blood,cram_native.c,cram_codecs.c,
  cram_tok3.c,cram_md5.c,cram_gzip.c,cram_gzip.h,cram_common.h,cram_codecs.h,cram_native.h}`;
  `CODEC_CRAM = 11`, `FORMAT_CRAM = 9`, payload magic `CRAM` version 3, sequential. BAM -> CRAM
  v3.1 in C (no htslib) -> ONTZ blocks storing raw CRAM chunks (default 8 MiB, `raw_len ==
  comp_len`, flags 0); `dec --ref` concatenates chunks and decodes CRAM -> SAM directly to the
  output path (atomic temp + rename). External CRAM auto-detected by `CRAM` magic; CRAM input
  decode-only; encode requires BAM file path + `--ref`; decode requires `--ref`. `info` shows
  `codec: cram (11)` and `cram=`; `verify`, `index build/show`, `bench --codec cram` work.
- **CRAM root results** (8 MiB blocks): tumor stream 113,430,267 B / container 113,431,211 B
  (14 blocks, 4.0422 b/base; +2.92% vs samtools CRAM v3.1 default 110,211,169, +3.29% vs CRAM
  -9 109,816,467); normal 49,525,742 / 49,526,174 B (6 blocks, 4.0811 b/b; +2.74% vs
  48,205,626, +3.08% vs 48,047,252); demo 41,417,516 / 41,417,884 B (5 blocks, 4.6389 b/b;
  -23.21% vs 53,936,768, -22.91% vs 53,724,957). SAM SHA-256 matches `samtools view -h --no-PG
  -T ref` on all three (tumor `dc516cf2…`, normal `fb520c2a…`, demo `7261aa72…`). Encode 15.2
  / 8.2 / 31.8 s, decode 5.0 / 2.2 / 13.0 s (single-threaded encode; host load varied).
  Container overhead 944 / 432 / 368 B. External fixtures default/bzip2/lzma decode matches
  samtools SHA `2e7ddd49…`; archive CRAM fails cleanly at method 6 with `unsupported block
  method=6` and leaves no output.
- **Deviations**: self-contained fixed-Huffman gzip on all platforms (+1.05% / +0.72% / +1.93%
  vs zlib prototype 112,251,282 / 49,173,780 / 40,632,608 B); bzip2/lzma decode uses system
  `libbz2`/`liblzma` on macOS and returns unsupported on Linux (static musl build has no
  bz2/lzma); archive methods 4/6/7 and tok3 arith are not implemented; CRAM encode is
  single-threaded and requires a BAM file path; CRAM containers are sequential (counts-only
  index, records 0).
- **Tests/gates**: `tests/cram_tests.blood` (3 tests) + `tests/fixtures/cram/{ref.fa,sample.bam,
  sample.sam,sample_default.cram,sample_bzip2.cram,sample_lzma.cram,sample_archive.cram}`;
  BAMZ v3 test added to `tests/bam_tests.blood`; invalid-codec tests updated 11 -> 12; registry
  codecs 10; `CramC` added to test `provide` blocks. `blood check` ok; `blood lint` 0 findings;
  `blood test` 215/215; `blood build -o build/ontzip` ok; `./build/ontzip selftest` 26/26;
  `make linux` ok; `build/ontzip` 4,152,835 B sha256
  `26aa1b99d542a01d61d5e0cde4d144e43d66138b441bd0f1b2ebf3a8e91b5fac`; `build/ontzip-linux`
  4,557,192 B static x86-64 ELF sha256
  `0d150b5917b9caa174eeeaa038409e4a7abd4cdf896ff39eec3406bb6efb826a` (runtime on x86-64 Linux
  unverified locally). Conformance/red-team/fuzz suites were not rerun for Wave 2C.

### 10.7 Wave 2F codec additions (2026-12-28)

- **FAST5**: `src/fast5/{fast5_v2,block,codec,stream}.blood` + `src/ffi/{fast5_v2.c,
  h5scan.c,h5scan_fast5_adapter.c,sf_block_impl.c,vbz_wrap145.c,vbz_wrap148.c,zstd145_lib.c,
  zstd148_lib.c}`; `CODEC_FAST5 = 8`, `FORMAT_FAST5 = 10`, payload magics `F5Z2` (v2) /
  `F5Z3` (v3, SF). Whole-file inner stream wrapped in ONTZ STORE chunks (mapping A, default
  8 MiB); `--codec fast5` emits F5Z2, `--codec fast5-sf --model <model.sfm>` emits F5Z3 with
  the embedded model; decode reads the embedded model and needs no `--model`. `--index`,
  `--ref`, and `--signal-mode` are rejected; `--verify` verifies STORE chunks then decodes
  the inner stream. Results: `ssm1.fast5` 265,252 -> 55,685 B (inner 55,573 B);
  `single_fast5_v0.6.fast5` 31,379 -> 11,025 B; `PAF27096_pass_d9de0dac_0.fast5` 149,411,680
  -> F5Z2 93,610,396 B (inner 93,609,580 B, 12 blocks) / F5Z3 92,943,292 B on build `2112a80`
  (unchanged on Wave 5G; 92,945,118 B pre-2G4 SF, inner 92,944,302 B, 12 blocks). ONTZ framing
  adds 112 B for 1 block, 816 B for 12 blocks.
- **SLOW5/BLOW5**: `src/slow5/{slow5_v2,codec,stream}.blood` + `src/ffi/{slow5_v2.c,
  sf_block_impl.c,vbz_wrap145.c,vbz_wrap148.c,zstd145_lib.c,zstd148_lib.c}` + vendored zlib
  1.2.12 (`Z_PREFIX`); `CODEC_SLOW5 = 9`, `FORMAT_SLOW5 = 11`, payload magics `B5Z2` (v2) /
  `B5Z3` (v3, SF). `--codec slow5`/`blow5` emit B5Z2; `--codec slow5-sf`/`blow5-sf
  --model <model.sfm>` emit B5Z3. Results: `test1.slow5` 20,281,193 -> 4,048,238 B (inner
  4,048,126 B); `test1.blow5` 6,202,664 -> 4,048,872 B (inner 4,048,760 B); `example3.blow5`
  706,116 -> 657,742 B (inner 657,630 B); `paf_zstd_svb.blow5` 97,491,274 -> B5Z2 92,604,020 B
  (inner 92,603,204 B, 12 blocks) / B5Z3 91,908,126 B on build `2112a80` (unchanged on Wave 5G;
  91,909,804 B pre-2G4 SF, inner 91,909,052 B, 11 blocks);
  `uhr_rna004_20k.blow5` 719,411,836 -> B5Z2 655,761,223 B (inner 655,756,119 B, 79 blocks) /
  B5Z3 644,903,446 B on build `2112a80` (unchanged on Wave 5G; 644,904,128 B pre-2G4 SF, inner
  644,899,152 B, 77 blocks). ONTZ framing adds 112 B for 1 block,
  752 B for 11 blocks, 5,104 B for 79 blocks, 4,976 B for 77 blocks.
- **Tests/gates**: `tests/fast5_slow5_tests.blood` (3 tests) + `tests/fixtures/fast5/` and
  `tests/fixtures/slow5/`; registry codec count updated 11 -> 13 in
  `tests/platform_tests.blood` and `tests/cram_tests.blood`; selftest adds FAST5/SLOW5
  mappings and a SLOW5 round-trip (33/33). `blood check` ok; `blood lint` 0 findings;
  `blood test` 234/234; `blood build -o build/ontzip` ok; `./build/ontzip selftest` 33/33;
  `make linux` ok; `build/ontzip` 7,807,443 B sha256
  `61b68d5efff4f4efe022debe30c84375cc6da25db7ef2e9905be986e0e6185a0`; `build/ontzip-linux`
  7,712,376 B static x86-64 ELF sha256
  `3da33594dee2524d4fb1cb1db98afa943b5dfe9a1a0cb9c71494974b68f435ff` (runtime on x86-64 Linux
  unverified locally). Conformance/red-team/fuzz suites were not rerun for Wave 2F.

### 10.8 Wave 2G1 codec additions (2026-12-28)

- **VCF3**: `src/vcf/codec.blood` replaced with the VCF3 codec adapted to root namespaces
  (`ontzip.vcf.codec`, `ontzip.codec.CodecError`, `ontzip.vcf.rans`, `ontzip.bam.zstd`); local
  `VcfError` removed. `src/vcf/rans.blood` cost vector 48 with `col`/`col_cost` fields and
  per-column cost tracking; `src/vcf/stream.blood` `VcfIn.next_block` cuts at the first newline
  at or after `block_size` (`last_newline` removed). Payload magic `VCF3` version 1, `VCFR`
  fallback; registry format_version 3, MagicDef `VCF3` v1 current and `VCF1` v1 legacy-decode.
  VCF3 keeps the VCF2
  rANS core and adds named zstd-19/raw side streams, long REF/ALT (>64 B), INFO strategies
  (derived END/SVLEN, ANN split, RNAMES 122-bit UUID packing, ClusterIDs/ExactMatchIDs/
  REFWIDENED, generic `i:<KEY>`), ID prefix/number/suffix coding, and 32 MiB-tuned contexts.
  Results: GIAB 32M 21,031,080 B payload / 21,033,368 B container (35 blocks, 28.7272
  bits/record; -79.440% vs BGZF, -0.745% vs VCF2, -68.367% vs zstd -19); GIAB 64M 20,899,323 /
  20,900,523 B (18 blocks); Tier1 10,472,235 / 10,472,603 B (5 blocks; -59.311% vs BGZF,
  -60.691% vs VCF2); SUP 20,640,695 / 20,641,831 B (17 blocks; -53.130% vs BGZF, -86.118% vs
  VCF2); all SHA-256 match. Bench GIAB 32M: 1T enc 163.8 / dec 175.0 MB/s, 4T enc 443.7 / dec
  559.5 MB/s, RSS 1,426.7 MB; streaming 4T GIAB enc 2.73 s / dec 4.24 s, Tier1 enc 7.35 s / dec
  0.48 s, SUP enc 5.08 s / dec 1.30 s. Legacy VCF1/VCF2 payloads decode (decode-only). 14 tests in
  `tests/vcf_tests.blood`.
- **CRAM v2**: ported `cram_native.c`, `cram_codecs.c`, `cram_md5.c`, `cram_gzip.c`, and
  `cram_codecs.h` (adds `content_id`) into `src/cram/`; `src/cram/stream.blood` uses level 6,
  `cram.blood` exposes the level parameter; level-9 fixture round-trip test added. Results
  (level 6, 8 MiB blocks): tumor 109,228,327 B stream / 109,229,271 B container (14 blocks,
  3.8924 b/base; -0.892% vs samtools default 110,211,085 B, -3.704% vs CRAM v3 113,430,267 B);
  normal 47,817,698 / 47,818,130 B (6 blocks; -0.805% / -3.449%); demo 39,451,337 / 39,451,705
  B (5 blocks; -26.856% / -4.747%). Writer->htslib SHAs `6dfe71de…` / `7c707cf8…` / `557f9e54…`;
  htslib->reader SAM SHAs `dc516cf2…` / `fb520c2a…` / `7261aa72…`; quickcheck ok all. Root
  `bench --codec cram` tumor: enc 38.4 / dec 464.8 MB/s, RSS 906.8 MB. Level 9 optional via
  native API; codec-level tumor L9 109,136,964 B (3.8892 b/base). 4 tests in
  `tests/cram_tests.blood`; `tests/fixtures/cram/sample.sam` updated to v2 writer tag order (MD
  before NM).
- **BEDZ v2**: `src/bed/codec.blood` replaced with BEDZ v2 adapted to root namespaces
  (`ontzip.bed.codec`, `ontzip.codec.CodecError`, `ontzip.vcf.rans`, `ontzip.bam.zstd`); local
  `BedError` removed; `encode_into`/`decode_into` wrappers appended. Payload `BEDZ` version 2;
  registry format_version 2, MagicDef version 2. Adds rich models (BED3 START context,
  end-derived DNA START, 186,624-context DNA, DNA_ALT paired alt column, order-2 DICT, derived
  `D_SUB2`/`D_SUB3`/`D_PCT`, gap mode selection, `RICH_MIN_LINES = 100,000` per block). Results
  (32 MiB blocks; BEDZ container / root ONTZ container): GIAB 10,745,551 / 10,745,826 B (5
  blocks; -66.090% vs zstd -19, -73.814% vs gzip -9, -5.236% vs v1); pileup 7,133,924 /
  7,134,583 B (13 blocks; -81.561% vs zstd -19, -86.764% vs gzip -9, -32.234% vs v1); draft
  1,213,935 / 1,214,018 B; trf 963,064 / 963,147 B; calls 962 / 1,045 B; v4.2.1 1,214,448 /
  1,214,531 B; sv_tier1 119,525 / 119,608 B. All 7 files SHA-256 match and beat gzip -9, bgzip
  -l 9, and zstd -19. Root ONTZ adds 83 B for 1 block, 275 B for 5 blocks, 659 B for 13 blocks
  (83 + 48*(nblocks-1)). Root `bench --codec bed` (4T): GIAB enc 193.0 / dec 259.4 MB/s, RSS
  412.1 MB; pileup enc 454.5 / dec 719.1 MB/s, RSS 1,051.3 MB. Legacy BEDZ v1 archives decode
  (decode-only). 20 tests in `tests/bed_tests.blood`.
- **Registry/tests/gates**: `src/platform/registry.blood` VCF magics `["VCF3","VCFR"]`,
  format_version 3, MagicDef `VCF3` v1 current and `VCF1` v1 legacy-decode; BEDZ
  format_version 2, MagicDef version 2 current and version 1 legacy-decode. `src/io.blood` selftest checks BEDZ compat 2 and VCF3 magic/compat;
  `tests/platform_tests.blood` updated for BEDZ compat 2, VCF3 magic, format_version checks.
  Full suite 242/242 (vcf_tests 14, bed_tests 20, cram_tests 4), selftest 33/33; `blood check`
  ok; `blood lint` 0 findings; `blood build -o build/ontzip` ok; `make linux` ok. Conformance/
  red-team/fuzz suites were not rerun for Wave 2G1.

### 10.9 Wave 2G2 platform v2 and ONTC corpus layer (2026-12-28)

- **`.oidx` v2** (`src/platform/index.blood`): 96 B header (`ONTZI`, version 2, format,
  directory mode, flags, container size, block/record counts, block size, checkpoint/chrom
  counts, directory/region raw+compressed lengths, checkpoint table offset), 32 B block entries
  (`raw_len`, `n_records`, `first_record`, `dir_offset`, `region_offset`), chromosome table,
  block region summaries (`min_ref`, `max_ref`, `min_pos`, `max_pos`, `max_end`), delta-varint
  record offsets (zstd optional), region section (varint ref code + zigzag pos delta; BAM also
  end), 24 B read-id entries, checkpoint table + zstd SMix snapshots, and 20 B footer. Flags:
  `READ_IDS=1`, `DIR_ZSTD=2`, `REGION=4`, `REGION_ZSTD=8`, `CKPTS=16`, `REGION_COARSE=32`.
  `build_record_index_opts2(container, sidecar, ref, ckpt_every, region_mode)` defaults to
  `REGION_AUTO` = full for BAM, coarse for VCF; `Reader.open_with_index` restores the nearest
  FQZ5 checkpoint and replays. `SMix.snapshot`/`restore` (SMX1) in `src/fastq/cons_smix.blood`.
  POD5 read-id table comes from `pod5_metadata_read_ids` parsing the P5MD skeleton Arrow reads
  table `read_id` column; mapping is applied only when `n_reads == n_records`.
- **Streaming platform paths**: `src/platform/recovery.blood` streams `recover` and
  `bench-recovery` in 8 MiB chunks (`VariantSpec`, `VerifyTable`, `VariantSource`, `scan_recover`,
  `rebuild_stream`, `run_variant`); `src/platform/interop.blood` streams `bam2sam` stdin via
  `Source.open("-")`, `FrameReader`, `decode_payload_at`, `BamIn`; `src/platform/bench_stream.blood`
  implements streaming `bench` (`cmd_bench_stream`, `BenchRefs`, `encode_container`,
  `decode_ontz_hash`, `decode_container_hash`, `stream_breakdown`); `src/pod5/container.blood`
  adds `decode_stream_hash`; `src/checksum.blood` adds `HashAcc`. `src/platform/api.blood`
  routes `FORMAT_PQT0` + `CODEC_AUTO` to `ontzip.table.stream.encode_source` (PQTZ) and
  `dispatch_decode` detects PQTZ; `src/table/stream.blood` streams columnar PQT0/PQTZ
  (`TableStreamStats`, `PqtCol`, `parse_pqt0_fd`, `pqtz_header`, `spool_source`,
  `encode_file`/`decode_file`/`decode_file_hash`/`encode_source`/`decode_source`).
- **ONTC v1 archive** (`src/corpus/{ffi,util,recipe,archive,extract,cli}.blood`,
  `src/ffi/corpus_ffi.c`): little-endian container with a 96 B header (`ONTC`, version 1, flags
  bit 0 = has refs, min/max chunk, block size, member/ref/chunk/block counts, metadata offset/
  compressed/raw lengths, data offset, header CRC32C, metadata CRC32C). Data region
  `[96, meta_off)` is concatenated blocks; block table entries are 24 B (`data_off u64`,
  `comp_len u32`, `raw_len u32`, `codec u8` 0 raw / 1 zstd, `flags u8`, `reserved u16`,
  `crc32c(raw) u32`). Blocks are 8 MiB of concatenated unique chunks by default; a level-1 zstd
  probe decides raw vs zstd-19. Metadata is zstd-compressed at `meta_off` and contains member
  records (path, kind, content codec, outer recipe, flags, raw/content/logical sizes, SHA-256 of
  original/content/logical bytes, chunk ids, recipe bytes, codec name, ref name, needed contig
  names), reference records (name, SHA-256, size, member index, per-contig name/length/hash/
  offset/byte-length), the 32 B chunk table (`16 B hash`, `raw_len`, `block_id`,
  `offset_in_block`, `crc32c`), and the 24 B block table.
- **Chunking and recipes**: gear CDC with a 256-entry splitmix64 table, rolling
  `h = (h << 1) + gear[b]`, cut at `min_chunk` with mask or `max_chunk` (defaults 2048/65536/
  mask 13). Dedup map is open addressing keyed by the first 16 bytes of SHA-256. FASTA recipe
  (`outer_recipe=3`) stores per-contig header/width/seq_len and trailing bytes; content is
  sequence-only bytes chunked per contig, so identical contigs dedup across different line
  widths. Gzip recipe (`outer_recipe=1`) stores level, original header, trailer, and verifies
  zlib raw deflate at level 6/9/1 reproduces the original deflate payload exactly. BGZF recipe
  (`outer_recipe=2`) stores a 16 B template, per-block raw/payload lengths, compressor id/level,
  and exception payloads; root vendors libdeflate 1.27 (`third_party/libdeflate`, `deflate_compress.c` + `utils.c`)
  and tries libdeflate 6/7 + zlib 6/9; unmatched blocks are stored as exceptions (with zlib
  only, demo.bam's recipe was 69,941,305 B, nearly all blocks exceptions). FASTA recipe is used for content-chunk members; ONTZ members use
  gzip/BGZF recipes only.
- **Member kinds and extraction**: `content_codec=0` (chunks) covers raw, gzip recipe, BGZF
  recipe, FASTA recipe; `content_codec=1` (ONTZ) stores the inner ONTZ container bytes in the
  chunk store. Extraction writes the container to a `/tmp/ontc_<pid>_<idx>_cont` temp file,
  materializes the reference (only `needed_contigs` for BAM/BAM2/CRAM when present, skipping
  header contigs absent from the reference; otherwise the full ref member) to a temp FASTA, calls `ontzip.platform.api.decode_file` in-process, then
  streams the decoded logical content through the outer gzip/BGZF recipe or directly to output.
  SHA-256 and sizes are verified for both logical content and original bytes; temp files are
  removed. `corpus range` supports raw, BGZF-recipe, and FASTA-recipe members (chunk-level
  random access; FASTA range accounts for per-contig sequence offsets) and rejects ONTZ and
  gzip-recipe members with `Unsupported`. `corpus ref` extracts a full reference member.
- **CLI**: `src/io.blood` dispatches `corpus` to `ontzip.corpus.cli.cmd_corpus`; `src/main.blood`
  provides `ontzip.corpus.ffi.CorpusC`; `package.blood` adds the `corpus_*` FFI symbols and
  `src/ffi/corpus_ffi.c` (SHA-256, zlib raw deflate/inflate, streaming gzip inflate, streaming
  raw deflate, gzip recompress-match, CRC32, popen/system/pid). `corpus create` accepts a
  manifest (`.tsv`/`.manifest`/`.list` or `--manifest`) or a list of files with `best` auto
  selection; `corpus info|list|verify|extract|range|ref|selftest` are available. Tests:
  `tests/corpus_tests.blood` (12 tests after Wave 7A) and `tests/platform_v2_tests.blood`
  (5 tests).

### 10.10 Wave 2G3 FQZ9 fastq-nn codec (2026-12-28)

- **Codec 12 swap**: `src/fastq/nn_codec.blood` now emits/reads the FQZ9 archive (magic `FQZ9`,
  version 1, `NN_MAGIC = b"FQZ9"`), replacing FQZ6. Registry: codec 12 payload magic `FQZ9`,
  `format_version = 2`, description updated; `MagicDef` `FQZ9` codec_id 12 version 1;
  `src/platform/info.blood` reports `payload_magic = "FQZ9"`; `src/io.blood` alias `fqz6` ->
  `fqz9`; `src/corpus/archive.blood` alias `fqz9`. Legacy FQZ6 archives decode (decode-only;
  embedded model).
- **Archive layout**: magic `FQZ9`, version 1, varints `raw_len`, `n_reads`, `total_bases`,
  `hdr_len`, `seq_len`, `qual_len`, `model_len`; FQZ5 tokenized header section; FQZ5 raw SMix
  sequence section; learned int8 embedding-MLP quality section (160 causal features, dim2n
  embeddings D=560 fast2 / D=578 fast2x2, 6-bit per-table embedding quantization, 64-bit range
  coder with 20-bit frequency totals, alphabet-general K symbols, T balanced read groups with
  independent streams, T = clamped `--threads` 1..4 stored in the archive); model section
  `[u32 raw_len LE][zstd -19 frame]`. `nn_codec.blood` sizes the quality buffer as
  `qcap = total_bases * 2 + 65536 * T`.
- **C port** (`src/ffi/fqz9_qual.c`, `model.h`, `featstate.h`, `rc.h`, generated
  `fqz9_model.h` 1,574,095 B from `models/gm_fast2_dim2n_h192_all.bin` 503,093 B): experiment
  xz helpers and liblzma removed; `fqz9_default_model_len`/`fqz9_default_model_copy` added;
  `model.h` adds `model_free` and bounds checks (D/H/Hpad <= 4096, nfeat <= 192, fidx < 160,
  embedding bytes <= 64 MiB, gmean lengths <= 65536, xbuf end <= Dpad) plus scalar `dot4_*`
  fallbacks in the non-NEON branch so `make linux` (x86-64) compiles. FFI symbols renamed
  `fqz6_*` -> `fqz9_*` in `package.blood` and `src/bam/zstd.blood` (still extending
  `ontzip.bam.zstd.ZstdC`); `c_sources` `fqz6_qual.c` -> `fqz9_qual.c`; `fqz6_qual.c` and
  `fqz6_model.h` deleted.
- **Models**: `models/gm_fast2_dim2n_h192_all.bin` (503,093 B, default embedded),
  `models/zymo_fast2_dim2n_h192_all.bin` (487,298 B), `models/16s_fast2x2_h192_all.bin`
  (486,782 B); old `gm_h320c.bin`/`zymo_h320.bin`/`16s_h320.bin` removed. FQZ8 fast2 models
  (same FQ8M format) load and round-trip. Mismatched model (16S model on gm sample) fails
  cleanly with `CodecError.Invalid { reason: quality byte outside model alphabet }` and no
  output file (root CLI exit 1; standalone experiment CLI exit 3).
- **Container mapping A unchanged**: ONTZ header codec 12; blocks are `CODEC_STORE` chunks of
  the archive (chunk size = `block_size`, default 8 MiB), flags 0, `raw_len = comp_len = chunk
  len`, `raw_crc32c = comp_crc32c = CRC32C(chunk)`, `raw_xxh64 = XXH64(chunk)`, footer index;
  decode concatenates chunks and decodes the FASTQ. Whole-file in memory; sequential-only
  (`build_record_index` rejects codec 12 with `Unsupported`, `Reader.read_range` rejects with
  `Invalid`); `verify` verifies STORE chunks then decodes the archive; `info --deep` decodes
  the archive for FASTQ `records`/`bases`, reports `payload_magic=FQZ9`, and
  `codec_counts.fastq_nn` counts block codec 12 (mapping A blocks are STORE, so `store=N`,
  `fastq_nn=0`).
- **Results** (root CLI, 4T, 8 MiB chunks, host load 34–38): gm **77,103,847 B** container
  (archive 77,103,159 B, 10 blocks, 5.0144 b/b, -5.81% vs FQZ5, -9.37% vs SPRING, -22.00% vs
  zstd -19, -587,794 B vs FQZ6 container; enc 256.6 s / 0.961 MB/s, dec
  230.3 s / 1.071 MB/s; RSS 1.29 GB (1,292,320,768 B) / 0.91 GB (914,046,976 B); SHA-256
  `417e1b94…` match; verify 10/10); zymo **155,630,021 B** (archive 155,628,757 B, 19 blocks,
  3.9190 b/b, -7.43% vs FQZ5, -15.31% vs CoLoRd, -2,456,571 B vs FQZ6; enc 545.6 s /
  1.305 MB/s, dec 505.8 s / 1.407 MB/s; RSS 3.93 GB (3,925,458,944 B) /
  2.34 GB (2,339,258,368 B); SHA-256 `4fb5bda6…` match; verify 19/19); 16S **287,299,511 B** (archive
  287,297,223 B, 35 blocks, 4.4838 b/b, -5.75% vs FQZ5, -7.52% vs CoLoRd, -2,977,076 B vs
  FQZ6; enc 1049.3 s / 0.990 MB/s, dec 934.2 s / 1.112
  MB/s; RSS 4.42 GB (4,420,730,880 B) / 3.13 GB (3,130,064,896 B); SHA-256 `d8ea3349…` match; verify 35/35).
  Model container zstd -19 (no liblzma): gm 342,289 B vs xz 338,412 (+3,877), zymo 327,147 vs
  324,768 (+2,379), 16s 325,421 vs 320,372 (+5,049); handoff xz archives were 77,099,282 /
  155,626,378 / 287,292,174 B. Quality coder bits/qual: gm 3.3126, zymo 3.4753, 16S 3.6370.
- **Tests/gates**: `tests/fastq_nn_tests.blood` updated (FQZ9 magic, new model paths,
  `parse_codec_spec("fqz9")`); `src/io.blood` selftest magic check `FQZ9`. `blood check` ok;
  `blood lint` 0 findings; `blood test` 257/257; `blood build -o build/ontzip` ok; `./build/ontzip
  selftest` 33/33; `make linux` ok. Final binaries: `build/ontzip` 8,488,147 B sha256
  `4014baef…`; `build/ontzip-linux` 8,427,592 B static x86-64 ELF sha256
  `b4ae1f3c…`. Conformance/red-team/fuzz suites were not rerun for Wave 2G3.

### 10.11 Wave 4C bounded peak RSS (2026-12-28)

- **FQZ9**: `src/ffi/fqz9_qual.c` adds offset-based raw access (`use_off`, `raw`, `seq_off`,
  `qual_off`) and alloc-return per-thread streams; `fqz9_qual_encode_mt_off` /
  `fqz9_qual_decode_mt_off` FFI wrappers in `src/bam/zstd.blood` and `package.blood`.
  `src/fastq/nn_codec.blood` removes `seqs`/`quals` copies, sizes `out` to exact archive
  capacity, retries `qbuf` on `-5`, decodes quality directly into `out`, and decodes sequence
  directly into `out` via `decode_seq_sec_state_into`. `src/fastq/cons_smix.blood` raises the
  history cap to 1 GiB and adds `encode_seq_smix_state_raw`; `src/fastq/cons_seq.blood` adds
  direct-dst decode and a raw SMix encode fast path for `dict.n == 0`, removes the `raw_ascii`
  copy, and sizes `raw_syms` to `total_bases/4` for the dict path. `src/io.blood`
  `encode_nn_stream` sizes raw capacity from file stat (stdin is copied to a temp file and read
  exactly), concatenates archive chunks into exact capacity, and `archive_raw_len` sizes decode
  output exactly; `src/platform/api.blood` `encode_bytes` archive starts empty.
- **FAST5/SLOW5**: `src/fast5/block.blood` `encode_block` returns `(Bytes,bool)`;
  `src/fast5/codec.blood` adds `F5Pieces`/`concat_f5`/`F5Src`/`encode_fast5_stream`;
  `src/slow5/codec.blood` adds `S5Pieces`/`concat_s5`/`S5Src`/`encode_slow5_stream`;
  `src/fast5/stream.blood` adds `StoreWriter`/`StoreReader`/`OutStream`/streaming decode/
  `encode_file_to_sink`; `src/slow5/stream.blood` adds `S5Out`/streaming decode/
  `encode_file_to_sink`. `src/platform/api.blood` FAST5/SLOW5 encode streams through
  `encode_file_to_sink`; stdin is copied to a temp file via `copy_source_to_file`.
  `OutStream`/`S5Out` derive `Copy`; `StoreWriter.new` has no fails row.
- **BAMZ v4**: `src/ffi/bamz2.c` adds `Bamz2Buf`, `bamz2_container_encode_buf` and alloc API
  (`bamz2_container_encode_alloc`/`bamz2_buf_len`/`bamz2_buf_copy`/`bamz2_buf_free`); decode
  writes blocks directly into caller `out` via per-thread local buffers and global dedup on
  views. `src/bam/v2.blood` adds FFI declarations, `write_b4_framed` streams the framed
  container to the sink, and `encode_prefixed` uses the alloc API with exact raw capacity from
  file stat.
- **FQZ5 cons memory**: `src/fastq/cons_qual.blood` adds `encode_qual_cons_off` (per-read `bh`
  buffer, raw seq/qual offsets + `qmap`); `src/fastq/cons_codec.blood`
  `encode_into_cons_state` uses the offset path for `K <= QMAXK` (no `seqs`/`quals`/`bh`/
  `qsyms` copies) and retains the array path for `K > QMAXK`; `src/fastq/cons_seq.blood`
  sizes `raw_syms` to `total_bases/4`.
- **Tests/gates**: `tests/fast5_slow5_tests.blood` adds `fast5 slow5 stdin stdout streaming
  roundtrip`; `blood check` ok; `blood lint` 0 findings; `blood test` 261/261; `blood build -o
  build/ontzip` ok; `./build/ontzip selftest` 33/33; `make linux` ok. Final binaries:
  `build/ontzip` 8,705,283 B sha256 `43009e5c…`; `build/ontzip-linux` 8,668,712 B static
  x86-64 ELF sha256 `ffa78b76…`.
- **Results** (bytes/SHA unchanged from baseline `7bf9b08`): FQZ9 enc/dec RSS gm
  1,311,293,440 → 653,377,536 / 914,046,976 → 778,518,528 B; zymo 3,941,236,736 →
  1,722,040,320 / 2,339,258,368 → 1,697,054,720 B; 16S 4,420,730,880 → 2,362,998,784 /
  3,130,064,896 → 2,837,446,656 B. FAST5 PAF 941,031,424 → 582,221,824 / 553,893,888 →
  223,592,448 B; SLOW5 PAF 899,809,280 → 446,382,080 / 428,195,840 → 141,361,152 B; SLOW5
  uhr 3,046,998,016 → 1,293,090,816 / 3,086,958,592 → 205,701,120 B. BAMZ v4 tumor enc
  1,026,555,904 → 889,356,288 B, dec 838,762,496 B. ONTC create archive 1,774,307,106 B SHA
  `c1a6a390…` identical; create RSS 3,139,567,616 B vs baseline 3,018,342,400 B (no corpus-level
  reduction; zymo FQZ5 cons member 1,258,504,192 → 1,099,874,304 B; uhr SLOW5 member
  3,046,998,016 → 1,293,090,816 B); 16/16 members verify OK. Rebased onto Wave 4B
  (`954ced0`/`de938a2`) and re-verified: container/decoded SHAs unchanged; concurrent-load
  RSS FQZ9 gm 763,265,024 / 778,452,992 B, zymo 1,735,344,128 / 2,042,183,680 B, 16S
  2,328,117,248 / 2,837,364,736 B, FAST5 PAF 560,906,240 / 223,838,208 B, SLOW5 PAF
  400,228,352 / 141,557,760 B, SLOW5 uhr 1,200,652,288 / 232,292,352 B, BAMZ v4 tumor
  914,391,040 / 921,255,936 B.

### 10.12 Wave 4A compatibility policy and legacy decode (2026-12-28)

- **Audit and policy**: `docs/COMPATIBILITY.md` records every ONTZ v1 payload magic/version
  shipped in root history (first commit, writer/decoder status, fixture, notes), the
  never-shipped red-team names, and the long-term rules: frozen container v1 framing,
  append-only codec IDs/magics, monotonic payload versions, current-only writers, retained
  decode-only legacy paths, and a golden fixture for every shipped magic/version.
- **FQZ6 decode**: `src/ffi/fqz6_legacy/{fqz6_qual.c,model.h,featstate.h,rc.h}` is a decode-only
  trim of the Wave 2D2 C coder (87 features, R3MQ model); `src/fastq/nn_codec.blood` dispatches
  `FQZ6` vs `FQZ9` on the archive magic and uses the legacy quality decoder for FQZ6. The model
  is embedded in each FQZ6 archive; the old external FQZ6 model files were not restored.
- **VCF1/VCF2 decode**: `src/vcf/legacy_v1.blood` and `src/vcf/legacy_v2.blood` are decode-only
  ports of the VCF1 and VCF2 payload codecs; `src/vcf/codec.blood` dispatches magic `VCF1` to
  VCF2 first, then VCF1. Wave 6C moved VCF3 to `src/vcf/legacy_v3.blood` (decode-only); VCF4 and
  VCFR are current.
- **BEDZ v1 decode**: `src/bed/legacy_v1.blood` is the decode-only BEDZ v1 port;
  `src/bed/codec.blood` dispatches `BEDZ` version 1 to it and version 2 to the current codec.
- **BAMZ v2/v3 decode**: `src/ffi/bamz2_legacy_v2/` and `src/ffi/bamz2_legacy_v3/` contain the
  old `bamz2.c` + headers with exported symbols renamed `bamz2_v2_*`/`bamz2_v3_*` and static
  model data (564,912 B each); `src/bam/v2.blood` loads the v2/v3 model and decodes legacy
  blocks per block, including `--ref` containers. BAMZ v6 is current (v4/v5 decode-only).
- **Registry/info**: `src/platform/registry.blood` adds codec 13 (`signal-sf`, SF v3) and legacy
  decode-only `MagicDef` entries for `FQZ6`, `VCF1`, `BEDZ` v1, `BAMZ` v2/v3, `FQZ4` v1, `FQZ2`,
  `SKAL`, `SF01` v1, and `SFMD` v2; `compat()` returns `legacy` for those. `src/platform/info.blood`
  reports archive magic/version for FQZ6/FQZ9 and legacy payload versions for VCF1/VCF2, BEDZ
  v1, BAMZ v2/v3.
- **Fixtures/conformance**: `tests/fixtures/legacy/` has 48 golden fixtures (13 legacy
  decode-only, 35 current) with container/raw SHA-256 values in `manifest.json`;
  `tools/legacy_conformance.py` verifies 1T/4T byte-exact decode, `info`, `verify`, and registry
  status and writes `docs/conformance/legacy_fixtures.{json,md}`; `tests/legacy_compat_tests.blood`
  runs the same checks through the platform API. Shared `docs/conformance/results.json` and
  `leaderboard.md` were not modified (Wave 2H1b owns them).
- **Gates (Wave 4A, pre-5G build `2112a80`)**: `blood check` ok; `blood lint` 0 findings;
  `blood test` 263/263; `blood build -o build/ontzip` ok (`build/ontzip` 10,143,027 B sha256
  `0cbad2c8451dec32a0b24aaf1b1baa7daa7b72c86b462f60bb5174495915ceab`); `./build/ontzip selftest`
  34/34; `make linux` ok (`build/ontzip-linux` 10,252,136 B static x86-64 ELF sha256
  `616a7034b334130934943ccc740132dd01884974cc3a532c79e44c092baaaa7d`); legacy conformance
  48/48. Binary growth vs Wave 4C (8,705,283 B) is +1,437,744 B (1,129,824 B legacy BAMZ
  v2/v3 models + ~308 KB code/data). Wave 5G on `b2feaf3`: `build/ontzip` 10,143,027 B sha256
  `2ed8494625a3c7559968b8ff71aba5d3a20a78e41a8f8605fb4dbae03b6e2e04`; `build/ontzip-linux`
  10,252,136 B sha256 `4232ddd2a1ebfd2d831707a2de3bd863e6df58983ee4849bcf55e420bf1bd561`;
  `blood test` 263/263, `selftest` 34/34, legacy conformance 48/48.


### 10.13 Wave 5C FQZ9 split-pipeline speedup (2026-12-29)

- **Root cause**: FQZ9 `model_forward` was ~82% of single-stream encode CPU; the model
  weights total ~164 KB (W0 110.6 KB + W1 36.9 KB + Wout 17.1 KB), exceeding the 128 KB
  L1D and causing ~400-500 ns/base of cache thrashing. A synthetic H=64 model that fits
  L1D had only a 93 ns composition gap vs ~500 ns for H=192.
- **Split feature state** (`src/ffi/featstate_split.h`): `FeatState` is split into
  sequence-only `SeqState` (`seq_init`/`seq_compute`/`seq_update`) and quality-dependent
  `QualState` (`qual_init`/`qual_compute`/`qual_update`); every feature value is
  bit-identical to `FeatState` (verified `bad=0` on gm 268,977 bases, 16S 20,867 bases,
  zymo 32,255 bases).
- **Split model** (`src/ffi/fast_split.h`): `FastModel` splits W0 columns into `W0_seq` and
  `W0_qual`, permutes columns by feature width (d8, d4, d16, d2) so `build_x` writes
  16-byte chunks, and adds NEON kernels (`l0_seq_*`, `l0_qual_*`, `l0_192`,
  `out_rows8_192`) with 16-byte stores. Non-NEON builds (`make linux`) disable the split
  path (`FAST_SPLIT_AVAILABLE=0`) and use the original `model_forward`. Logits are
  bit-identical to `model_forward` (`bad=0` on gm 107,202 bases, 16S 11,798 bases, zymo
  16,106 bases).
- **Pipeline** (`src/ffi/fqz9_qual.c`): for streams with >= 4096 bases on NEON hosts, a
  helper thread computes seq features + `W0_seq` layer-0 into a 1024-entry ring; the main
  thread computes qual features + `W0_qual` + layers 1/2 + `logits_to_freq` + range coder.
  Synchronization is a short spin (256 iterations) followed by `pthread_cond_wait` (avoids
  spin storms when a peer is descheduled); main releases the ring in batches of 256 entries.
  T streams use up to 2T worker threads; the archive T field and container bytes are
  unchanged. Streams with < 4096 bases use the original `FeatState`/`model_forward` path.
- **Adaptive gate** (`split_should_use`): the split path is enabled only when
  `getloadavg(1) + 2T <= sysconf(_SC_NPROCESSORS_ONLN)`; `ONTZIP_SPLIT=1` forces on and
  `ONTZIP_SPLIT=0` forces off. Under host load the codec falls back to the original
  single-thread-per-stream path so concurrent jobs are not starved; on a quiet 12-core host
  T=4 uses 8 workers (4 main + 4 helper).
- **Range coder** (`src/ffi/rc.h`): `rc_encode_freq_20`/`rc_decode_freq_20` specialize
  QTOT = 1<<20 (shift instead of divide; decode binary search compares `r*cum[mid] <= code`
  instead of `code/r`); verified bit-identical encode bytes and decode symbols over 200k
  random tables.
- **logits_to_freq** (`src/ffi/fqz9_qual.c`): 3017-entry uint16 exp table (6,034 B vs
  16,384 B; exact because exp(-d/256)*65536+0.5 rounds to 0 for d >= 3017) and merged cum
  pass; verified bit-identical over 200k random logit vectors.
- **stdin** (`src/io.blood`): `encode_nn_stream` reads stdin directly into `Bytes` instead
  of writing and re-reading `/tmp/ontzip-nn-<ns>.fastq`; stdin encode output is
  byte-identical.
- **Full-corpus verification (split path forced/always-on, host load 28–123)**: containers
  and decoded SHA-256 match the baseline exactly: gm 77,103,847 B `da5cbf01…` / raw
  `417e1b94…` (enc 450.74 s wall / 518.07 s CPU / 602,259,456 B RSS; dec 456.48 s /
  472.46 s CPU / 782,155,776 B); zymo 155,630,021 B `3631127b…` / raw `4fb5bda6…` (enc
  1050.42 s / 1246.6 s CPU / 1,196,982,272 B; dec 826.31 s / 1165.0 s CPU /
  1,894,825,984 B); 16S 287,299,511 B `3601d4d1…` / raw `d8ea3349…` (enc 1704.10 s /
  1855.1 s CPU / 2,067,218,432 B; dec 673.92 s / 1782.26 s CPU / 2,841,247,744 B). Wall
  times are under heavy concurrent host load and are not comparable to the quiet 4T
  baseline (gm 105.8/115.3 s, zymo 278.8/287.7 s, 16S 532.7/544.7 s).
- **Controlled back-to-back comparisons (gm_slice, 5,747,859 bases, 11,519,343 B raw, T=4,
  host load ~40)**: encode baseline 16.28 s wall / 20.20 s CPU / 135.9 MB vs forced split
  12.32 s / 19.70 s CPU / 138.1 MB (1.32x wall, -2.5% CPU, +1.6% RSS); decode baseline
  10.81 s / 23.04 s CPU / 127.3 MB vs forced split 8.57 s / 20.92 s CPU / 130.3 MB (1.26x
  wall, -9.2% CPU, +2.4% RSS); pipeline (`enc --index --chunk-bases 1048576 --block-size
  1048576` + `verify` + `get-record 37`) baseline 28.14 s wall / 49.57 s CPU / 136.1 MB
  peak vs forced split 21.34 s / 47.00 s CPU / 145.9 MB (1.32x wall, -5.2% CPU, +7.2%
  RSS), container/index/record bytes identical. Adaptive default under load falls back to
  the original path: encode 16.02 s / 19.48 s CPU / 136.2 MB, decode 12.29 s / 22.78 s CPU
  / 127.6 MB, pipeline 33.97 s / 49.08 s CPU / 137.1 MB (wall noise under load; CPU/RSS
  same as baseline).
- **Concurrent workload** (FQZ9 gm_slice T=4 alongside 4× `fqz5` encode gm_slice T=2):
  baseline FQZ9 16.28 s, background 39.23 s (aggregate 57.6 MB / 39.23 s = 1.47 MB/s);
  adaptive default FQZ9 16.02 s, background 40.44 s (1.42 MB/s); forced split FQZ9 12.32 s,
  background 43.03 s (1.34 MB/s, -9% aggregate). Forced split is faster for FQZ9 but slows
  the background job under oversubscription; the adaptive gate falls back under load and
  keeps aggregate throughput flat.
- **Quiet-host verification** (2026-12-29 06:20–06:38Z, host load 1.3–5.7, adaptive gate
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
- **Isolated per-thread measurements** (gm slice 100k bases, host load ~40): original
  `model_forward` 2010.8 ns/base; fast unsplit 1752.4 ns/base; split main full 1589.3
  ns/base; split helper full 705.7 ns/base; split main forward (l0_qual+l1+out) 1196.6
  ns/base. Original full path ~2457 ns/base (forward + ~446 ns features/l2f/rc); split main
  is ~1.55x faster per thread and the helper runs in parallel.
- **Gates (Wave 5C)**: `blood check` ok; `blood lint` 0 findings; `blood test` 268/268;
  `blood build -o build/ontzip` ok (`build/ontzip` 10,193,027 B sha256
  `e5fe311d286656dd857e27061d9aa6dabe7b097993c1de115e203d7a77758019`); `./build/ontzip
  selftest` 34/34; `make linux` ok (`build/ontzip-linux` 10,269,600 B static x86-64 ELF
  sha256 `77c358b8143b88f015add55d856720c225a13ba54f8f63fc3fc36fa6687b95c6`).

## Wave 6B — BAMZ v5 (2026-12-29)

BAMZ v5 targets the BAM ratio frontier: payload version 5, `B4` container unchanged, v4
legacy decode preserved. Final 32 MiB 4T containers: tumor **92,389,944 B** (baseline v4
93,540,363 B, -1,150,419 B / -1.230%; target <= 92,604,959 B met by 215,015 B; 3.2924 b/base);
normal **41,968,121 B** (baseline 42,465,081 B, -496,960 B / -1.170%; 3.4583 b/base); demo **30,354,204 B** (baseline 31,230,633 B, -876,429 B / -2.806%; 3.3998 b/base).
Decoded raw BAM SHA-256: tumor `a1258890…`, normal `656f95f8…`, demo `cdb6ed56…` verified byte-exact; sample `59f4e001…` matches; legacy v4 fixture `bamz4.ontz` decodes byte-exact.

Tumor section breakdown (v5 vs baseline v4): META 102,920 (-26,520); NAMES 212,739 (-19,500);
CIGAR 1,862,997 (-18,608); QUAL 83,212,472 (-345,678); SEQ 2,362,899 (-557,656); AUX_MM
902,745 (-82,149); AUX_MD 175,216 (-6,670); AUX_ML 2,871,409 (-17,109); AUX_REST 629,735
(-72,810); AUX_STRUCT 36,996 (-3,005); AUX total 4,616,101 (-181,743); MISC 12,138.

Model v5 is the same 111-feature 640×2 BAMQ architecture (1,134,384 B) retrained 50k steps:
test bits/q 3.1002 float / 3.10091 quantized vs v4 3.1084. Rejected experiments: 1024×2
width (3.1118), 8 interaction features (3.1205 vs 3.1143 at 20k), 8 non-causal read-stat
features (3.1378 vs 3.1331 at 10k).

Reference-aligned soft clips (method 2) align tumor 3,249,303 of 5,567,880 clip bases (58.4%;
3,135,709 matches, 89,015 mismatches, 24,579 insertions, 47,099 deletions, 18,444 segments,
2,135 runs aligned) with a shared k=13 count-sort index built once per container encode
(peak RSS 1.56 GB encode, including the 268 MiB bucket array + 256 MiB chr20 position array;
normal encode peak 988 MB; demo encode peak 2,039,234,560 B) and no decoder index. Per-block container
clip payloads at minlen 64 total 2,867 segments globally; literal nibble zstd streams dominate.
Legacy v4 fixture `tests/fixtures/legacy/bamz4.ontz` moved to legacy/decode-only in the
manifest and decodes byte-exact at 1T/4T; v5 model length remains 1,134,384 B.

### 10.14 Wave 6C VCF4 integration (2026-12-29)

- **Codec**: `src/vcf/codec.blood` now emits `VCF4` v1 (codec 6) with 8 persistent stream models
  (`VCF_STREAMS = 8`, block `seq % 8`), `FLAG_STREAM_MODEL = 8`, `FLAG_STREAM_SPARSE = 16`, and
  `STREAM_MIN_RECORDS = 8192`. VCF4 adds 2048-context REGIONS/FMT models, length escape, INDEL
  base prefix seeding, INFO pattern/REGIONS encoded before REF/ALT, 32-context pair models,
  logistic QQ and POS mixers, and `Models.blocks_done` stream dependency tracking.
  `encode_block_with` / `decode_block_with` / `encode_block_stats_with` take a shared `Models`.
- **Sparse-block reset**: blocks with < 8,192 records use fresh models, set `FLAG_STREAM_SPARSE`,
  and reset their stream's state. This fixed the initial all-persistent SUP regression
  (20,660,485 B, +18,654 B vs VCF3) to 20,639,970 B; dense GIAB/Tier 1 blocks keep persistent
  sharing. VCF3 archives decode through `src/vcf/legacy_v3.blood` (`ontzip.vcf.legacy_v3`);
  `codec.decode_block` dispatches VCFR/VCF1/VCF3/VCF4.
- **Streaming/platform**: `src/vcf/stream.blood` and `src/io.blood` use per-stream
  `Shared<Mutex<Models>>` pools (4 parallel encode batches, 8 parallel decode batches).
  `src/platform/index.blood` adds `decode_vcf_frame_mut`; `Reader.decode_block` replays
  same-stream predecessors only for dependent VCF4 blocks (`is_vcf4_dependent`), and decodes
  independent blocks directly. `verify` and `index build` decode VCF sequentially with a
  per-stream model pool (GIAB verify 49.2 s -> 21.7 s, index build 66.6 s -> 18.4 s under load).
- **Results**: GIAB 32 MiB **20,601,834 B** container (payload 20,599,546 B, 35 blocks,
  28.1409 bits/record; -2.052% vs VCF3 21,033,368 B; target <= 20,612,700 B, margin 10,866 B);
  GIAB 64 MiB 20,593,624 B; Tier 1 10,469,194 B (-0.033% vs VCF3); SUP 20,639,970 B (-0.009%);
  SUP 64 MiB 20,531,671 B; decoded SHA-256 `de5edef1…` / `acb72e39…` / `787c06c9…` match raw.
  Speed VCF4/VCF3 (gate <= 1.5x; ambient load 10-26, repeated/interleaved, plus controlled
  concurrent load ~130): GIAB enc 4T median 1.20x real / 1.15x user / 1.11x insn, dec 4T
  1.19x / 1.10x / 1.14x (interleaved 1.18x real / 1.15x user); controlled concurrent GIAB enc
  1.08x real / 1.15x user, dec 1.25x / 1.20x; other corpora 0.94-1.06x ambient (Tier 1 dec
  user 1.29x / insn 1.13x concurrent on a 0.2 s wall job). Peak RSS medians: GIAB enc 245.9
  -> 254.8 MB (+3.6%), dec 163.8 -> 180.4 MB (+10.1%); Tier 1 dec +5.6%, SUP dec +0.8%;
  concurrent GIAB dec +12.8%. Full table: `experiments/vcf4/RESULTS.md`.
- **Registry/tests/docs**: registry VCF4 stable/current, VCF3 legacy-decode; golden fixture
  `tests/fixtures/legacy/vcf4.ontz` (legacy conformance 49/49: 15 legacy, 34 current);
  `tests/vcf_tests.blood` 17 tests (VCF3 legacy decode, stream dependency/sparse reset,
  8191/8192 boundary, multi-block persistent CLI 1T/4T round-trip, verify, index, get-record);
  full suite 271/271; selftest 34/34; `make linux` ok (isolated Wave 6C branch: `build/ontzip`
  10,375,427 B, `build/ontzip-linux` 10,427,408 B; integrated landing on Wave 6B `a88e33e`:
  `build/ontzip` 11,547,859 B sha256 `712ef227…`, `build/ontzip-linux` 11,660,592 B sha256
  `0ef2c2fe…`).
  Experiment record: `experiments/vcf4/RESULTS.md`; docs updated: SPEC, BENCHMARKS,
  EXPERIMENTS, ARCHITECTURE, USAGE, COMPATIBILITY, README.
- **Wave 12B side-stream extension (2027-01-01)**: VCF4 v1 side methods 2 (LZMA1, vendored
  LZMA SDK lc3 lp0 pb2 fb273 bt4, dict next_pow2 clamped to 16 MiB per block / 64 MiB global,
  raw_len >= 1024) and 4 (container-wide slice) plus `FLAG_GLOBAL_SIDES = 32` on block 0
  (`u32 gside_len` + gside blob before the header; global table holds per-name concatenated
  raw side bytes, compressed with raw/zstd-19/LZMA1; `rnames_dict` raw; blocks >= 1 may mix
  per-block methods; method 3 reserved for DNA-CM, not emitted). Encoder buffers pending VCF4
  blocks (512 MiB raw-side / 512 MiB compressed-payload caps) and emits a global table when
  >= 2 blocks and >= 65,536 raw side bytes (<= 1 GiB); decoder caps per-side raw 512 MiB and
  total global raw 1 GiB, parses the block-0 table once in every decode path (stream, verify,
  index, random access, bench, ONTC routed VCF), and range decode parses only the table.
  Sizes: GIAB 20,601,834 -> 20,599,877 B (-1,957 B), Tier1 10,469,194 -> 9,795,367 B
  (-673,827 B, -6.436%), SUP 20,639,970 -> 19,668,485 B (-971,485 B, -4.707%); decoded
  SHA-256 unchanged. Encode cost rises (SUP 6.64 -> 52.56 s wall / 20.32 -> 61.48 s user, RSS
  845 -> 1,818 MB; Tier1 8.00 -> 22.23 s / 19.81 -> 26.88 s user, RSS 660 -> 841 MB; GIAB
  7.60 -> 9.21 s wall, RSS 257 -> 391 MB); decode 4T SUP 0.25 -> 0.41 s (RSS 378 -> 564 MB),
  Tier1 0.21 -> 0.48 s (RSS 229 -> 270 MB), GIAB rANS-dominated unchanged; random access pays
  whole-table decompression. DNA-CM rejected for default (~57 KB over whole-stream LZMA on
  the four REF/ALT streams vs ~20 s extra decode and ~335 MB/state). Old readers fail cleanly
  (`Truncated`/`Invalid`, exit 1); tests `tests/vcf_tests.blood` +3 (suite 310/310), legacy
  conformance 50/50. Files: `src/ffi/vcf_side.c`, `package.blood`, `src/bam/zstd.blood`,
  `src/vcf/{codec,stream}.blood`, `src/platform/{index,api,bench_stream,registry}.blood`,
  `src/io.blood`, `tests/vcf_tests.blood`.

### 10.15 Wave 6E ONTC v2 + Wave 7A joint FASTQ+BAM recipe (BFQ1) (2026-12-30)

- **Wave 6E ONTC v2**: manifest columns 6-11 (`model`, `sf_lr`, `sf_decay`, `sf_bias_mode`,
  `sf_ad_lr_w`, `sf_ad_group_mode`) and `best` routing (BAM->bam2+recipe, VCF->vcf+recipe,
  BED->bed+recipe, FASTA->auto recipe, POD5/SLOW5/FAST5/FASTQ->SF/FQZ9 when a model is set,
  CRAM->raw, generic gzip/BGZF->auto); ONTC stays v1 and old archives remain readable. The
  representative 16-member archive is 1,724,511,114 B (`678a5f92...`, Wave 6E manifest, BAMZ v4
  + FQZ9 + SF fast64 + B5Z3 + recipes/dedup), -2.802% vs the 1,774,225,934 B baseline.
- **Wave 7A joint FASTQ+BAM recipe**: `src/corpus/fastq_bam.blood` implements BFQ1 v1
  encode/parse/derive/reconstruct; ONTC member kind 6 (`KIND_RECIPE_BAM_FASTQ`) / outer
  recipe 4 (`RECIPE_BAM_FASTQ`), manifest mode `bam-fastq` (alias `fastq-from-bam`) whose
  column 3 names an earlier ONTZ BAM member. The FASTQ member stores a 44 B BFQ1 recipe and
  no SEQ/QUAL content chunks; extraction decodes the referenced BAM in-process, verifies its
  raw SHA-256/size, reconstructs the FASTQ with `samtools fastq -T '*'` semantics (skip
  `flag & 0x900`; header `@qname` + SAM aux tags; reverse-complement/reverse on `flag & 0x10`;
  `+` line), and verifies the reconstructed FASTQ SHA-256/size. `corpus range` rejects
  bam-fastq members (`Unsupported`). Joint archive of `demo_tumor.bam` + `tumor.fastq` +
  `chr20.fna` is 107,161,847 B (`aded78c0...`) = 48.71% of the strongest per-file pair
  219,998,610 B (BAMZ v5 92,390,658 B + xz -9e 127,607,952 B); pre-Wave-7A readers fail
  cleanly (`unknown outer recipe`, exit 1). `tests/corpus_tests.blood` now 12 tests; full
  suite 274/274.
- **Wave 7C cross-member CRAM recipe (`CRR1`)**: ONTC member kind 7 (`KIND_RECIPE_CRAM`,
  `kind_name(7) = "cram-recipe"`) / outer recipe 5 (`RECIPE_CRAM`), resolving the Wave 7A
  kind 6 / recipe 4 collision. `src/cram/cram_native.c` adds `cram_recipe_extract_file` and
  `cram_recipe_rebuild_file` (C rebuild via `encode_slice_records` + vendored htscodecs 1.6.7
  rANS in `third_party/htscodecs/` + libdeflate 1.27 gzip levels 1/6); `src/corpus/archive.blood`
  adds `try_cram_recipe` and a `best`-mode CRAM hook (probe earlier ONTZ `bam2`/`bam`
  BGZF-recipe members, rebuild, compare SHA-256/size, else raw fallback);
  `src/corpus/extract.blood` adds `extract_cram_recipe` + dispatch (decode referenced BAM2
  member, reuse ref when shared, rebuild CRAM, stream while hashing, verify SHA-256/sizes;
  `corpus range` rejects it). Full 16-member archive 1,610,350,362 B (`0591251f...`) vs ONTC v2
  1,724,511,114 B (`678a5f92...`) = -114,160,752 B (-6.620%; recipe-attributable -110,500,616 B,
  -6.408%); recipe 465,311 B (0.422% of the 110,193,369 B CRAM); verify OK 16/16; old readers
  fail cleanly (`unknown outer recipe`, exit 1); `tests/corpus_tests.blood` now 14 tests; full
  suite 276/276.


### 4.9 FST2 — fast high-ratio signal tier (`--codec signal-fst2` / `--signal-mode fst2`)

`src/signal/fst2.blood`, magic `FST2`, version 1, 32-byte block header + 16-byte ONTR header
slot + per-read 54-byte ONTR metadata + per-read 6-byte stats (mean i32, stdq u16) + 24×144 u16
frequency table (6,912 B) + 22-byte chunk descriptors + chunk streams. Wave 8A integration of
the S13 `frontier-hardware` prototype `fasttier2.c`; experiment record: `docs/EXPERIMENTS.md`
Wave 8A and `experiments/frontier-hardware/` (S13 worktree).

- **Predictor**: integer EWMA with hard step reset `T=40` (`level += if |ri|>40 { ri } else { ri >> 1 }`),
  same residual symbolization as SCM3/SFSH (144-symbol grouped alphabet: exact |ri| ≤ 3,
  power-of-two buckets up to 2044, escape 143 + 32 raw bits), raw extra bits LSB-first.
- **Context (24)**: `prev_abs` bucket 4 (`<8, <16, <32, ≥32`) × level bucket 6 relative to the
  read mean normalized by read std (`S2_LV_TAB`, `dn = (level-mean)*16*inv_std >> 20`, clamped
  to ±32/31); per-read `mean`/`stdq` computed from the full read.
- **Entropy coding**: static per-block 13-bit rANS (`TOT=8192`, `RANS_L=8388608`, TBITS=13)
  with exact largest-remainder frequency normalization (min 1 per nonzero symbol, integer
  remainder ordering identical to the prototype), 64K-sample independent chunks (each chunk
  stores `x0` and resets predictor/bit reader; `n=1` chunks store only `x0`), chunk streams
  carry rANS bytes + packed extra bits, 4-way interleaved decode for equal-length chunk runs
  (`decode_chunk4`), scalar fallback for the tail/partial chunks. Per-block tables are
  rebuilt at decode from the serialized freq table (196,608-byte `dec` table + 2×6,912-byte
  freq/cum tables).
- **Block format**: `FST2` u8 version=1 u8 flags(bit0 has_header) u8 chunk_log2=16 u8 reserved;
  u32 raw_len, u32 n_reads, u64 total_samples, u32 n_chunks, u32 reserved; 16-byte ONTR header
  slot (copied when has_header, zero otherwise); n_reads×54 metadata; n_reads×6 stats; 24×144
  u16 freq table; n_chunks×22 descriptors (`x0 u16, n u32, state u32, rlen u32, elen u32,
  reserved u32`); streams in chunk order. Decode validates magic/version/flags/chunk_log2, raw length, record layout,
  total samples, chunk count/lengths, freq sums (each context = 8192), descriptor state/reserved,
  stream bounds, exact stream consumption, and final rANS state `RANS_L` / zero padding bits.
- **CLI**: `--codec signal-fst2` or `--codec signal --signal-mode fst2` on ONTR; POD5 input via
  `--codec pod5 --signal-mode fst2` (P5SG inner blocks); decode auto-detects `FST2`. Default
  block size is the standard 8 MiB; `--block-size 1M/2M/4M` is supported and improves ratio on
  multi-read ONTR files (per-block tables specialize to fewer reads) at the cost of more table
  bytes and blocks.
- **Results**: see [BENCHMARKS.md](BENCHMARKS.md#wave-8a--fst2-fast-signal-tier-2026-12-30) and
  the Wave 8A report; exact integrated numbers on `plasmid_subset.ontr`, `fast5_all.ontr`,
  `fast5_x8.ontr`, `signal_subset.ontr`, `plasmid_556.pod5`, and `plasmid_10reads.ontr`.

### 10.16 Wave 8D ONTC archive version 2: block compressor choice, metadata compaction, SV-VCF4 routing (2026-12-31)

- **Format (`src/corpus/archive.blood`, `src/corpus/ffi.blood`, `src/ffi/corpus_ffi.c`,
  `package.blood`):** ONTC archive version 2 (header byte 4 = 2; header byte 6 = metadata
  codec: 0 zstd, 1 LZMA; v1 = 1 has no metadata codec byte). Append-only block codec
  `BLOCK_LZMA = 2` (`BLOCK_RAW = 0`, `BLOCK_ZSTD = 1`), `META_ZSTD = 0`, `META_LZMA = 1`,
  `MAX_BLOCK_RAW = 268,435,456`; `EncodeOpts.use_lzma` default true (`corpus create
  --no-lzma` opts out). `flush_block` keeps the smaller of zstd-19 and LZMA1 alone (lc=3 lp=0
  pb=2 fb=273 bt4 mc=0, dict = next power of two of raw_len clamped to [4 KiB, 16 MiB])
  through vendored `third_party/lzma-sdk/` + `src/ffi/sf_lzma.c`
  (`corpus_lzma_block_compress`/`corpus_lzma_block_decompress`). v2 metadata: member chunk ids
  are zigzag-delta varints; chunk table is a bare `n_chunks × u32 LE` raw-length array (32 B
  entry in v1 with 16 B SHA-256 prefix, raw_len, block_id, offset, CRC32C); block table
  unchanged (24 B/entry); metadata compressed with the smaller of zstd-19 and LZMA; `meta_crc`
  = CRC32C of raw metadata. `open_archive` accepts v1 and v2, validates the block table
  (raw_len 1..MAX_BLOCK_RAW, comp_len ≤ raw_len, offsets inside `[96, meta_off)`, codec ∈
  {0,1,2}), and for v2 reconstructs `chunk_block`/`chunk_off` by walking blocks and requiring
  exact tiling; `chunk_raw_len`/`chunk_loc`/`chunk_crc` helpers; `corpus info` prints
  `archive: ONTC v1` or `ONTC v2`. v2 drops per-chunk CRC32C/16 B hash from disk (encode-time
  dedup still uses the in-memory 16 B hash; block CRC32C and member SHA-256/logical SHA-256/
  size checks remain). No new member kind or outer recipe IDs.
- **Extraction (`src/corpus/extract.blood`):** `load_block` decodes `BLOCK_LZMA` (block CRC32C
  checked for all codecs) and rejects unknown codecs; `load_chunk` skips per-chunk CRC for v2
  (checked for v1); `extract_range_ontz_bgzf` makes `corpus range` work for ONTZ+BGZF members:
  VCF/BED assemble the container in memory (SHA-256 + size check), decode with
  `vcf.stream.decode_container_mem` / `bed.stream.decode_container_mem`, check decoded
  logical size, and rebuild only the requested BGZF blocks; BAM/BAM2 (Wave 11B) scan the BGZF
  recipe for the overlapping blocks and raw span, write the container to a temp file
  (`write_container_to_file` checks the full container SHA-256/size), build the BAM reference
  in memory from the reference member's FASTA-recipe content chunks when
  `content_codec == CODEC_CHUNKS && outer_recipe == RECIPE_FASTA` and the contig lengths sum to
  the member logical size (else `materialize_ref` writes the needed contigs to a temp FASTA
  and `load_refs` parses it), open `Reader.open_refs` on the temp container (validating codec
  matches `bam`/`bam2`, non-empty entries, `total_raw == logical_size`), decode only the
  overlapping ONTZ blocks with `Reader.read_raw_range_partial`, and rebuild only the requested
  BGZF blocks (`bam_raw_lo` as the decoded base). `read_raw_range_partial` decodes BAM2 v4+
  multi-block containers block-by-block standalone for single-block ranges (cross-block
  dedup/QUAL dependency closure via `decode_bam2_block`), except when the overlapping block's
  `bam2_qual_blocks` count reaches 3/4 of the container's block count
  (`sum_q * 4 >= n_total * 3`, which is q >= 9 for the 12-block tumor container); multi-block
  ranges (`n_hit > 1`, including full coverage) and that high-QUAL case call
  `decode_bam2_all_raw` once and copy the overlapping slices. Empty BAM ranges still validate
  the container but skip inner decode/rebuild. No decoded BAM temp file or full decoded BAM
  buffer is created. Other ONTZ members reject range (`range extraction not
  supported for ONTZ members`); gzip/bam-fastq/cram recipes reject range (`range extraction
  not supported for this recipe`).
- **Manifest (`experiments/ontc-v3/manifest.tsv`):** same 16 members/3 refs as Wave 7C; the
  two HG002 SV VCFs are routed as `ontz+recipe` + codec `vcf` (existing kind 3 / recipe 2)
  instead of `best`.
- **Measured results:** full 16-member archive **1,590,048,095 B** sha256
  `6a539e66387a4a997f2a1896f42ceba4e0b8f3083c9b267e4e72920b682fdc19` vs Wave 7C
  **1,610,350,362 B** (`0591251f…`) = **-20,302,267 B (-1.261%)**: metadata **-5,438,094 B**
  (raw 8,841,495 → 1,958,981; comp 5,971,513 → 533,419 LZMA; sections members 1,986,796 →
  1,255,226, refs 507, chunk_table 6,847,264 → 698,144, block_table 6,912 → 5,088), blocks
  **-14,864,173 B** = LZMA block choice -1,868,681 B (28 LZMA blocks 235,054,547 → 53,490,329
  vs zstd -19 CLI 55,359,010) + SV-VCF4 routing -17,593,823 B (sup 20,639,970 B + tier1
  10,469,194 B = 31,109,164 B raw stored vs 48,702,987 B in baseline zstd blocks) +
  block-stream residual +4,598,331 B (loss of 29,784,081 B chunk dedup between the two SV
  VCFs, incompressible FASTA blocks stored raw/zstd, boundary shifts). Archive structure: 16
  members, 3 refs, 174,536 chunks, 212 blocks (182 raw 1,523,587,701 B; 2 zstd 16,792,375 →
  12,436,550 B; 28 LZMA 235,054,547 → 53,490,329 B), unique 1,775,434,623 B, referenced
  1,840,199,062 B, dedup 64,764,439 B, blocks_comp 1,589,514,580 B, meta_raw 1,958,981 B,
  meta_comp 533,419 B. Create (`--threads 12`, load ~30–60): 3,373.94 s real / 4,699.86 s user
  / 37.22 s sys, RSS 4,083,040,256 B. Verify (`--threads 12`): **OK 16/16**, 2,403.17 s real /
  18,294.81 s user / 66.11 s sys, RSS 3,329,671,168 B. Extract (`--threads 12`, load ~16–17):
  chr20.fna 2.00 s / 41,304,064 B RSS; demo.fasta 5.64 s / 41,369,600 B RSS; sup SV VCF 4.36 s
  / 625,442,816 B RSS; tier1 SV VCF 4.92 s / 276,791,296 B RSS. Range (64 KiB, byte-exact):
  sup SV VCF 1.11 s / 1,188,659,200 B RSS; tier1 SV VCF 0.72 s / 371,015,680 B RSS; BED 2.75 s
  / 845,004,800 B RSS; pre-route chunk path 0.02 s / 28,131,328 B RSS.
- **Block benchmark (30 compressed blocks of the final archive, raw 251,846,922 B, stored
  65,926,879 B):** brotli11 64,484,867 (-1,442,012; enc 700.88 s, dec 2.05 s; not adopted);
  xz9e 66,018,940 (+92,061); sdk_lzma 66,032,108 (+105,229); lzip9 66,138,890 (+212,011);
  zstd19 67,795,619 (+1,868,740); zstd22 67,892,121 (+1,965,242); ppmd16 68,440,413
  (+2,513,534, encode-only); ppmd32 68,862,493 (+2,935,614, encode-only); bzip2 72,176,330
  (+6,249,451). Baseline 7C content (111 zstd blocks): LZMA won 107 blocks saving 5,756,225 B;
  brotli11 won 110 blocks saving 6,988,141 B at 1,854.2 s.
- **Compatibility and gates:** v1 fixture `tests/fixtures/ontc/legacy_v1.ontc` (17,750 B sha256
  `efeabddf…`) reads as `ONTC v1`, verify OK 2/2, range identical to old binary; old binary
  (`8494d77e…`) on v2 tiny archive (`b2cd755a…`) fails cleanly with `corpus: invalid: bad
  version` (exit 1, no output file). `tests/corpus_tests.blood` 17 tests (3 new); `blood check`
  ok; `blood lint` 0 findings (1 pre-existing advice); `blood test --timeout 120` **287/287**;
  `build/ontzip` **11,400,179 B** sha256 `6da6bf75343573af…`; `build/ontzip-linux` **11,751,072 B**
  static x86-64 ELF sha256 `44de8539faf6c343…`; `selftest` 34/34; legacy conformance 49/49 (15
  legacy, 34 current). Full conformance matrix and red-team suites were not re-run for Wave 8D
  at the time (latest were Wave 6 H2d on `1378263d…`). Superseded by the H2f verification on `fd59bc10…` and the Wave 9 H2g final verification on `79bc926c…` (68 experiments / 129 entries, 0 failures; red-team 0 serious; see `docs/REDTEAM_WAVE4.md` §13.11).


## Wave 8F — ONTC metadata OOB bounds checks (D26 fix) (2026-12-31)

Base `origin/main` `8090544` (Wave 8C BAMZ v6 + Wave 8D ONTC v2 + Wave 8A FST2 + Wave 7C H2e + Wave 8R; Blood v0.0.28). Fixes H2e finding **D26**: crafted ONTC metadata with out-of-bounds length fields and recomputed header/metadata CRCs trapped `bounds_check` in `open_archive` (exit 101).

`src/corpus/archive.blood` now bounds-checks every ONTC v1/v2 metadata length and count field before allocation/indexing (`meta_need`, `take_u16/u32/u64/take_str/take_hash32`, hardened 5-byte/35-bit `take_varint`, header `meta_off`/`meta_comp_len`/`meta_raw_len` caps and overflow guards, version-specific chunk-id count/varint/range checks, ref member index/contig ranges, v1/v2 chunk-table and block-table lengths, block entry validation, member chunk-sum/content-size checks); `src/corpus/extract.blood`, `src/corpus/util.blood`, and `src/corpus/fastq_bam.blood` add bounds checks for recipe/range paths (gzip/BGZF/FASTA/BFQ/ONTZ+BGZF/BAM-FASTQ), incremental `read_exact_at`, and capped preallocations. Crafted OOB metadata with recomputed CRCs returns clean `CorpusError.Invalid` (CLI exit 1, e.g. `corpus: invalid: metadata truncated: recipe`) with no trap; valid archives' bytes and extraction output are unchanged (v1 fixture verify OK 2/2; 4-member v2 tiny archive 3,013 B `1bbb0bf7…` deterministic).

**Tests and gates.** `tests/corpus_tests.blood` adds 4 tests (v2 tiny archive + metadata OOB; kind 6 BFQ1 recipe OOB; kind 7 CRR1/gzip/BGZF/ONTZ+BGZF range recipe OOB; legacy v1 fixture OOB) and `ontc_cram_recipe` platform probe now crafts ONTC v1/v2 metadata OOB cases (`oob=74` all clean fail). `blood check` ok; `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice in `src/cram/cram.blood:113`); `blood test --timeout 120` **292/292** (4 new ONTC regression tests); `blood build -o build/ontzip` -> **11,400,195 B** sha256 `efd16408cebbcbd145ea090cd476869b64ad370133da761f0333be3b41137d12`; `./build/ontzip selftest` **34/34**; `python3 tools/legacy_conformance.py --bin build/ontzip` **50/50** (16 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}` refreshed for `efd16408…`); `make linux` -> **11,768,160 B** static x86-64 ELF sha256 `0cea52fc3a243cf0807c20b7242ab75ddd465603c8395d94b9a95906835e3ccd`. Red-team suites refreshed on `efd16408…` (counts in `docs/REDTEAM_WAVE4.md` §13.9): `serious_total=0`. H2e repro script `ontc_metadata_oob_repro.py` is v1-only (pre-Wave-8D layout/zstd); it reproduced exit 101 on `c1a2d3e` and exit 1 on the fix, but cannot parse v2 LZMA metadata on `8090544` — v2-aware probe and v1 fixture tests cover both layouts. The 16-member Wave 7C archive is not present on disk (not re-verified; ONTC writer bytes unchanged).

## Wave 9D — Python API and shared-library feasibility (2026-12-31)

Base `origin/main` `00d814e` (Wave 8 H2f final verification; Blood v0.0.28). Adds the pure-stdlib Python package under `python/` (subprocess wrapper over the CLI) and documents the shared-library option.

### Shared-library feasibility (Blood v0.0.28)

**Finding:** Blood v0.0.28 can emit shared/static libraries (`blood build --emit cdylib|staticlib`, `--emit-header PATH`), but this repository does not yet define any exported C ABI, so the CLI (`ontzip.main` -> `ontzip.io.run`) is the only interface today.

Evidence:
- `blood build --help` lists `--emit exe|dylib|cdylib|staticlib|ir`, `--emit-header PATH`, and `--rt-prefix NAME`.
- `blood guide ffi` documents `PKG --emit cdylib --emit-header out.h -o lib.so` (shared lib, hidden runtime) and `PKG --emit staticlib ... -o lib.a` (Apple arm64 slice, Linux x86-64/arm64 glibc/musl, no Android), plus `@export("f") pub fn ...` and the runtime helpers emitted in the header (`blood_thread_enter`/`leave`, `blood_last_trap_code`/`msg`, `blood_cdylib_last_trap`).
- On this repo `blood build --emit cdylib -o /tmp/w9d-libtest/libontzip.dylib` and `--emit staticlib -o /tmp/w9d-libtest/libontzip.a` both exit 1 in ~0.15 s with `error: no @export functions found in 'ontzip.main' for --cdylib/--staticlib`; `rg '@export|@c_fn' src/ package.blood` finds nothing. `package.blood` declares only `entry: "ontzip.main"`; `src/main.blood` calls `ontzip.io.run(args)` with `pub fn run(args: [str]) -> u8`.
- Toolchain check on a minimal package (one `@export` add and one slice-sum function, `ffi: Ffi { symbols: [...] }`): `blood build --emit cdylib --emit-header w9d.h -o libw9d.dylib` produced a 118,377 B dylib and `--emit staticlib` a 538,680 B archive; the generated header declared both functions and the five runtime helpers; a C caller linked against both the dylib and the static archive and printed `5 6`.

### What a C ABI (`libontzip`) would need

- A new entry module (for example `src/lib.blood`) with `@export("ontzip_...")` wrappers: non-generic, no `fails` (return error codes; out-params for sizes/errors), `needs` limited to non-`@indirect` extern services, plus `ffi: Ffi { symbols: [...] }` in `package.blood`.
- Buffer ABI: slices cross as `(ptr, len)`; Blood `@export` has no slice returns, so outputs need caller-provided buffers or an exported allocator/free pair (`Ptr<u8>` + `mut u32` length, or a handle + `ontzip_free`). Repo rules forbid `std.Unsafe` outside `src/ffi/`, so raw pointer plumbing belongs in a thin C shim or `src/ffi/`.
- Threading/state: no mutable globals; each call either takes caller state (`mut s: S`, flat `@repr(C)`) or a `std.hot` box behind an opaque `u64` handle; foreign threads call `blood_thread_enter`/`leave`; traps return 0 on native staticlib/cdylib (except `signal_safe`) and are reported via `blood_last_trap_code()`/`blood_last_trap_msg()` on the same thread.
- Build/packaging: a `make lib` target running `blood build --emit cdylib --emit-header include/ontzip.h -o libontzip.dylib` (and staticlib / Linux target), plus a Python binding layer (`ctypes`/CFFI or a C extension) and ownership tests. The CLI's `ontzip.io.run(args: [str]) -> u8` is argv/string based and returns only an exit code, so the library entry would wrap lower-level in-process functions (container/stream encode/decode, info, verify, index) rather than reuse `run`.
- Cross-platform: staticlib targets cover Apple arm64 and Linux x86-64/arm64 (glibc/musl); Windows is not listed in the Blood v0.0.28 staticlib matrix.

### Why the CLI wrapper is the first step

- Zero Blood changes and no new ABI: uses the already-gated binary (`build/ontzip` `fd59bc10…` / `build/ontzip-linux` `095e2801…` at Wave 9D time; the final v1.0.0 build verified in H2g is `79bc926c…` / `4d847616…`), its documented exit codes (0/1/2/101), JSON reports (`enc --json`, `info --json`, `verify --json`, `index build --json`), and stdin/stdout streaming.
- Works identically with the prebuilt static Linux binary; no per-platform shared-library packaging or loader-path issues yet.
- Keeps the CLI's streaming behaviour (bounded in-flight blocks for file-to-file encode/decode); costs are process startup (measured `codecs --json` median 3.3 ms over 20 runs; `selftest` median 121.0 ms on macOS arm64) and full-output buffering when decoding to Python `bytes`.
- Provides a stable, tested Python API (`python/ontzip`: `encode`, `decode`, `verify`, `info`, `index_build`, `get_record`, `get_region`, `get_block`, `run`, `Ontzip`, `OntzipError`; 16 unittest tests, ~0.6 s) that can be re-backed by `libontzip` later without changing call sites.

### Path to `libontzip`

1. Extract the CLI-independent encode/decode/info/verify/index calls already present in `ontzip.container` / `ontzip.platform` into needs-free functions.
2. Add `src/lib.blood` `@export` wrappers + buffer alloc/free + error-code enum; declare `ffi.symbols`; build cdylib/staticlib + header in `make lib`.
3. Add a C/ctypes binding and A/B tests against the CLI (byte-identical containers, identical verify results, trap/error mapping).
4. Swap the Python package's internals to load `libontzip` when present, keeping the current subprocess backend as fallback.

## Wave 10A — libontzip C ABI (2026-12-31)

**Final Wave 10 H2h state (2027-01-01, `5b95cba`):** `make lib` on the final tree produces
`build/libontzip.dylib` 10,153,244 B `e7b0b5b7…` and `build/libontzip.a` 14,870,672 B
`7218adad…`; `make lib-test` passes both C smoke runs, the 15 exported symbols check and the
13 Python ctypes tests; `python3 -m unittest discover -s python/tests` runs **29/29**; root
gates are 304/304 tests, selftest 34/34, legacy conformance 50/50; `build/ontzip` stays
`bf2b6537…` and `build/ontzip-linux` stays `2cfa8746…` before and after `make lib`. See
`docs/C_LIBRARY.md`. The Wave 10A notes below record the original integration on the
intermediate Wave 10B tree (`12df349`).

Base `origin/main` `12df349` (Wave 10B v1.0.1 candidate; Blood v0.0.28). Adds the native C ABI (`include/libontzip.h`, `lib/capi.blood`, `lib/libontzip_shim.c`, `tools/build_lib.sh`, `make lib`/`make lib-test`) and the C + Python `ctypes` smoke tests (`tools/libontzip_smoke.{c,sh}`, `python/tests/test_libontzip_ctypes.py`). CLI binaries are unchanged: `build/ontzip` 11,466,707 B sha256 `f8f79678e46d5e24fc2bcb70fb17e107a88445e0b825a67ab14af32f55c6f335` (reproduced before/after; the Wave 10B hash) and `build/ontzip-linux` 11,819,744 B sha256 `7bc7bd37e8f5751593f89429ae5d446aef4898408e54fbd006de50cc7e44c307`.

### What shipped

- **ABI v1 / library version 1.0.1**: `ontzip_version`, `ontzip_last_error`, `ontzip_clear_error`, `ontzip_free`; file API `ontzip_encode_file`, `ontzip_decode_file`, `ontzip_verify_file`; buffer API `ontzip_encode_buffer`, `ontzip_decode_buffer` returning the 24-byte `ontzip_buf { int32_t status; uint8_t *data; size_t len; }` (free with `ontzip_free`); `ontzip_info_json` (allocated NUL-terminated `ontzip.info.v1` JSON, or signal-sf info JSON); status codes `0 ok / 1 error / 2 usage`; thread-local last error.
- **In-process wrappers**: `lib/capi.blood` `@export`s call `ontzip.platform.api.encode_file`/`decode_file`/`verify_file`/`encode_bytes`/`decode_bytes`, `ontzip.platform.info.info_json`, and `ontzip.signal.sf` (signal-sf encode/decode/info). Each export is needs-free and `provide`s the host + extern layers (`std.sys.SystemFs/Stdio/Env`, `std.tasks.PoolTasks`, `Pod5C`, `CrcHw`, `ZstdC`, `Bamz2C`, `GzC`, `CramC`, `FsxC`, `ScmC`, `Scm2C`, `ShimC`). No shelling out, no CLI argv parsing.
- **C shim** (`lib/libontzip_shim.c`): `_Thread_local` 1 KiB error buffer + `malloc`/`memcpy`/`free` output copy, declared as `extern service ShimC` (repo rule: no `std.Unsafe` outside `src/ffi/`).
- **Build gating**: Blood compiles every `.blood` under `src/` into the root package (even an unreferenced stub changes `build/ontzip` bytes; verified). The C ABI lives in `lib/` (root `package.blood` `unloaded: ["experiments/**", "lib/**"]`); `tools/build_lib.sh` stages `build/.libpkg` (copies `src`/`third_party`, adds `capi.blood` + shim, patches `ffi.symbols`/`c_sources`, drops `unloaded`), builds `--emit cdylib --rt-prefix ontzip`, then drops `libs`/`ld_flags` and builds `--emit staticlib`. Static callers link `-L/opt/homebrew/lib -lzstd -lz -lbz2 -llzma -lm -lpthread` on macOS. The dylib links Homebrew zstd/xz plus system zlib/bzip2.
- **Blood v0.0.28 findings**: `@export` needs-free roots can `provide` concrete host layers (`std.sys.Host` is main/test-only); `CStr`/`Option<CStr>` cross as `const char *`; `@repr(C)` struct returns with `MutPtr<u8>` + `CSize` work; `--emit staticlib` refuses package `libs`/`ld_flags`; `--emit staticlib --target x86_64-unknown-linux-musl` on macOS needs a musl sysroot; exported names must be listed in `ffi.symbols`; `--rt-prefix ontzip` renames the five runtime helpers.

### Verification

- `make lib` -> `build/libontzip.dylib` 10,186,444 B sha256 `549010387364cde9bb5dbec109b5e896469ae86fbf22e148c67d742ac1142775`, `build/libontzip.a` 14,949,920 B sha256 `e6353fd376ef2b29d2066e855cd108c47345148380c480bdfc68a26ad4691372`, generated headers 3,177/3,198 B.
- `make lib-test`: C smoke PASS against both dylib and static archive (40 checks each: FASTQ/ONTR/VCF encode/verify/info/decode byte-exact, corrupt verify fails, buffer round-trips incl. generic auto, auto defaults, error paths, pthreads + thread-local errors); 15 exported symbols match `include/libontzip.h`; Python ctypes 13/13 pass, including byte-identical containers vs the CLI for fastq/signal/vcf/auto/ref/fastq-nn/signal-sf.
- Gates: `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` 301/301, `./build/ontzip selftest` 34/34, `python3 tools/legacy_conformance.py --bin build/ontzip` 50/50, `make linux` ok (`7bc7bd37…`), Python suite 29/29 (16 existing + 13 ctypes).
- Linux library: not cross-built or runtime-verified (documented in `docs/C_LIBRARY.md`); `make lib` on Linux selects `libontzip.so` and host libs.

### Not covered

Streaming stdin/stdout, random access/index/get-*, ONTC corpus archives, table/Parquet, bench/recover/bam2sam, deep info, post-encode verify/index flags, block-size/signal-sf tuning, and an opaque context handle. Buffer encode supports generic/ONTR/FASTQ/fastq-nn/BED; buffer decode supports generic/ONTR/FASTQ/VCF/fastq-nn/FAST5/SLOW5 (BAM/BAM2/POD5/CRAM need the file API). Next: re-back `python/ontzip` on libontzip via ctypes with the subprocess fallback; add a Linux library build/verification path.

## Wave 11C — ONTC block-codec probe fix (2027-01-01)

- **Code (`src/corpus/archive.blood` `compress_block`):** always try zstd-19 (`level`; default
  19), store `BLOCK_ZSTD` when `cn > 0 && cn < raw_len`; try LZMA only when `use_lzma &&
  raw_len >= 64 && codec == BLOCK_ZSTD && cn * 100 < raw_len * 99`. The old zstd level-1
  probe (`pn * 100 < raw_len * 99`) gated both candidates and rejected all 182 raw blocks
  (zstd-1 ratios 0.9942–1.000028), leaving 28 blocks where zstd-19 saves 386,938 B total as
  raw. The 30 previously compressed blocks have zstd-19 ratios 0.23–0.87 and are unchanged.
- **Format/compatibility:** no version, codec ID, metadata, or reader change; `BLOCK_ZSTD = 1`
  already exists in ONTC v2. Old readers accept new archives; new readers accept old ones.
- **Results:** full 16-member archive **1,588,165,398 B** sha256 `ad907ab89da3f28dcfda144346a8e964dd2f6d968fa11eb9aa7ed5610419968a` vs baseline
  **1,588,552,216 B** `41e44ef4…` = **−386,818 B** (blocks_comp 1,588,018,794 →
  1,587,631,856 B; meta_comp 533,326 → 533,446 B; 154 raw / 30 zstd / 28 LZMA blocks); create
  1,362.63 s real / 4,084.39 s user / 10.19 s sys / max RSS 4,116,758,528 B. Verification: `verify_new16.py` OK (30/30 zstd blocks decompressed + CRC32C match; 28 raw→zstd blocks match zstd-19 sizes; all 184 other blocks unchanged; metadata raw differs only in block table: 28 codec bytes + comp_len/data_off fields; header offsets consistent); affected members 7, 8, 9, 10, 11, 13, 14 extracted streaming to SHA-256 matching `corpus info`; old binary `86315f12…` info rc=0 and member 11 extraction SHA-256 match; `corpus info` rc=0.
- **Tests/gates:** `tests/corpus_tests.blood` adds the 1.2 MB repeat regression test; `blood
  test --timeout 120` **307/307**; `selftest` 34/34; legacy conformance 50/50 (refreshed for
  `13e29b8d…`); Python 46/46; `make lib-test` 13/13; `make linux` ok (`build/ontzip-linux`
  11,921,120 B `7a65e53d…`). Brotli/LZMA tuning/zstd22/metadata/control experiments are
  recorded in `docs/EXPERIMENTS.md` and `docs/BENCHMARKS.md` Wave 11C.

## Wave 12A — ONTC DNA-CM block codec (2027-01-01)

Base `origin/main` `6066931` (Wave 11B on Wave 12B `0ab177c` on Wave 11C `7c402ac` on Wave
11A/11D `8e2f4d8`; Blood v0.0.28); archive/verify/extract measurements in `docs/BENCHMARKS.md`
and `docs/EXPERIMENTS.md` were taken on `7c402ac` + Wave 12A before Wave 12B/11B landed. Adds
ONTC v2 block codec `BLOCK_DNA_CM = 3` for DNA/FASTA blocks, integrated from
the verified `dnacm3` context-mixing prototype (CM_MIX=3, CM_CAP=31, APM disabled).

- **Codec (`src/ffi/dnacm.c`, `src/corpus/ffi.blood`, `package.blood`):** self-contained C port
  with embedded stretch/squash tables generated from the prototype's `init_tables` (pure
  integer model, no libm, bit-identical encoder/decoder across platforms). Exports
  `corpus_dnacm_is_candidate`, `corpus_dnacm_compress`, `corpus_dnacm_decompress`.
  Candidate = 64 B..256 MiB, no NUL bytes, ≥90% uppercase A/C/G/T. Format: u64 LE raw_len +
  u32 LE non-ACGT run count + varint gap/len/byte mask runs (maximal non-ACGT runs) +
  arithmetic-coded 2-bit-per-base stream (ACGT bases coded by the CM model, non-ACGT positions
  coded as `A` and restored from the mask). Model: direct context orders 1..8 plus hashed
  orders 10,12,14,16,18,20,24,32 at 2^23 states, count-adaptive 22-bit probability + 10-bit
  count state maps, 4-context logistic mixer (bit position × match state), 16/24-mer verified
  match model. Decoder validates header, run count ≤ raw_len, strict varints, runs inside
  raw_len, and non-zero mask bytes; malformed payloads fail `block dna-cm failed`, then the
  block CRC32C is checked (`block crc mismatch`). Encoder rejects NUL input and returns -1 on
  cap overflow; mask writes reuse the destination buffer in place.
- **Archive writer (`src/corpus/archive.blood`, `src/corpus/cli.blood`):** `BLOCK_DNA_CM = 3`,
  `EncodeOpts.use_dna_cm` / `ChunkStore.use_dna_cm` default true, `--no-dna-cm` CLI opt-out.
  `priv fn compress_block(raw, level, use_lzma, use_dna_cm)` always tries zstd-19 and stores
  `BLOCK_ZSTD` when smaller than raw, tries LZMA (unless `--no-lzma`) when zstd-19 is <1%
  smaller than raw, then tries DNA-CM when enabled and the block is a candidate, keeping the
  smallest output (including raw).
  `open_archive` accepts codec ≤ `BLOCK_DNA_CM` (unknown codecs fail `bad block table entry`);
  `drain_pending` passes `use_dna_cm` into parallel block workers. Archive bytes for blocks
  that do not select DNA-CM match the Wave 11C writer.
- **Extraction (`src/corpus/extract.blood`):** block payload decoding is factored into
  `decode_block_payload` → `DecodedBlock {ok, raw, reason}` (all existing error strings
  preserved: `block zstd failed`, `block lzma failed`, `block dna-cm failed`, `raw block length
  mismatch`, `block crc mismatch`, `unknown block codec`, `short block`); `load_block` uses it.
  `ParChunks` adds parallel block prefetch for chunked members (raw, gzip, BGZF, FASTA
  recipes): `ParChunks.new` merges contiguous member chunk runs by block id into `ParSeg`s,
  `par_load_window` pre-reads up to `win_cap = clamp(threads, 1, 4)` compressed blocks then
  decodes their payloads with `std.tasks.par_map`, and `extract_raw_full` /
  `extract_member_cached` consume chunks from the decoded window. ONTZ container members and
  `corpus range` remain sequential via `load_block`.
- **Memory and performance:** DNA-CM keeps ~380 MB of state per worker (2^23-state match table
  plus context maps), so `corpus create --threads 12` runs up to 8 block workers in parallel
  and peaks higher than the LZMA-only writer; `corpus extract --threads N` caps decoded blocks
  in flight at 4 (bounded decode RSS) while single-thread DNA-CM decode runs ~2.1 MB/s output.
  Block-level result on the 28 DNA blocks (blocks 0–27) of the 16-member archive: LZMA
  53,490,329 B → DNA-CM 50,827,639 B, saving 2,662,690 B (−4.9779%). Full-archive, verify and
  extract measurements are in `docs/BENCHMARKS.md` and `docs/EXPERIMENTS.md` Wave 12A.
- **Tests (`tests/corpus_tests.blood`):** new test "corpus dna-cm block codec kat mask
  corruption and opt-out" covers fixed-seed KATs (4096-base 1040 B sha256 `2aca0b67…`; mixed
  mask 3000 B → 355 B sha256 `3171d3da…`), malformed FFI payloads, NUL/small-cap rejects,
  archive roundtrip + `corpus range` + `verify` + payload bit-flip and header corruption clean
  failures + `use_dna_cm: false` opt-out; all `EncodeOpts` literals set `use_dna_cm`, the
  LZMA-selection test opts out, and the crafted unknown-codec OOB tests use codec byte 4.

## Wave 15B — ONTC DNA-CM2 block codec (2027-01-02)

Base `27519fc` (Wave 15A FQZ9 v3 reference-relative fastq-nn on Wave 13+14 H2j final verification on `b2fbcf1`; Blood v0.0.28); landed on `main` `1fb261e` (`84b3046` merged onto Wave 15A H2k `161ed44`). Author measurements below were taken on the pre-rebase Wave 15B build `ae025b14…` (codec code unchanged on the combined final build `ff280bc8…`); H2k independently verified the combined final build `ff280bc8…` (gates, full conformance matrix, red-team, 16-member archive re-create, Linux Actions run, QUICKSTART; see `docs/RESULTS.md` Wave 15B H2k).
Adds append-only ONTC v2 block codec `BLOCK_DNA_CM2 = 4` (`src/ffi/dnacm.c`), a port of the
B4 `cm_dna` context-mixing model, for DNA/FASTA candidate blocks ≥1 MiB
(`DNA_CM2_MIN_BLOCK = 1_048_576`); codec 3 remains for <1 MiB candidates and decode-only for
old archives.

- **Archive writer (`src/corpus/archive.blood`, `src/corpus/ffi.blood`, `package.blood`):**
  `BLOCK_DNA_CM2 = 4`, `DNA_CM2_MIN_BLOCK = 1_048_576`; `compress_block` uses codec 4 when a
  DNA candidate (no NUL bytes, ≥90% uppercase ACGT, 64 B..256 MiB) has raw_len ≥ 1 MiB and
  codec 3 below that; smallest of raw/zstd-19/LZMA/DNA-CM wins; `--no-dna-cm` disables both.
  `open_archive` accepts codec ≤ `BLOCK_DNA_CM2` (unknown codecs fail `bad block table entry`).
  Payload framing is identical to codec 3 (u64 LE raw_len, u32 LE run count, varint
  gap/len/byte runs, arithmetic-coded 2-bit-per-ACGT stream) with the B4 `cm_dna` model:
  direct orders 1..8 + hashed orders 9,10,12,13,14,16,18,20,22,24,28,32 at `hbits 24`, cap 31,
  three logistic mixers, two APM/SSE stages (rate 7, blend 2), 16/24-mer verified match model,
  mask-aware skipnon, embedded stretch/squash + `DNA2_INV` tables (no libm).
- **Extraction (`src/corpus/extract.blood`):** `decode_block_payload` decodes codec 4
  (`block dna-cm2 failed`, then CRC32C `block crc mismatch`); `ParChunks` parallel prefetch is
  unchanged. `DNA2_MAX_INFLIGHT = 2` (pthread mutex/cond) caps concurrent 873 MB model
  instances at ~1.75 GB (measured 1.85 GB 12T extraction, 3.27 GB create, 1.03 GB single-block
  extraction).
- **Measurements:** 28 DNA blocks 50,827,639 → 50,462,587 B (−365,052 B, −0.7182%; 1.737034 →
  1.724558 bits/ACGT; all 28 smaller; byte-identical to B4 `bin/cm_dna` on all 28 blocks and
  KATs); 2-member FASTA archive 50,856,226 → 50,491,347 B (−364,879 B, −0.7175%); 16-member
  archive re-created on the combined final build in H2k: **1,583,780,097 B** sha256 `f06553d5…`
  (baseline 1,584,145,154 B `d3d94ace…` − 365,057 B = −365,052 B DNA blocks + −5 B metadata
  comp; 212 blocks: 150 raw, 34 zstd, 28 DNA-CM2; verify OK 16/16; old 15A binary rejects it
  cleanly; new binary decodes the baseline codec-3 archive byte-exactly). Block-layout trade-off: single-block persistence on chr20 saves
  145,401 B (−1.0823%) but costs 5.55× create wall and 7.8× range latency; demo single block
  saves 1,109,339 B (−2.1929%) vs 28 blocks (413.60 vs 102.01 s create); default stays 8 MiB
  per-block codec 4.
- **Tests (`tests/corpus_tests.blood`):** new test "corpus dna-cm2 block codec kat mixed
  archive and corruption" (KATs 1041 B `1f0d8a26…` / 344 B `a240947e…`, malformed FFI
  payloads, NUL/small-cap rejects, 1.6 MB FASTA with `block_size = DNA_CM2_MIN_BLOCK` →
  mixed codec-4 + codec-3 archive, extract/range/verify, corrupted payload rejection);
  crafted unknown-codec OOB tests use codec byte 5; opt-out checks cover codecs 3 and 4.
