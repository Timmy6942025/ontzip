# ONTZ Benchmarks

Current build (Wave 15D H2k final verification on `main` `c4fa0a4` = structured FASTQ header codec (FQZ10/FQZ9 header flags bit 2 typed-column, bit 3 raw-zstd UUID-header fallback) + structured BLOW5 metadata (B5Z2/B5Z3 inner version 4) (`e7b0d4c` merged onto Wave 15B H2k `9b1933f`) on Wave 15B ONTC DNA-CM2 block codec `BLOCK_DNA_CM2 = 4` (`84b3046` merged onto Wave 15A H2k `161ed44`) on Wave 15A FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28): `build/ontzip` **11,931,395 B** sha256 `36f2971395984dd69923bf89773ddffb3e762b020ce139ae5e174db5d0138237`, `build/ontzip-linux` **12,276,832 B** static x86-64 ELF sha256 `0fdccaf2ab829de85d5ffd9db3f94d6e555a625c7796a6b2666c15ede82e3271`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **328/328** (0 failures, 0 skipped, 0 timeouts, 92 s, host load 2.7–5.8; 328 tests = 322 Wave 15B + 6 Wave 15D), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `36f29713…`), Python **46/46** (3.090 s; 25 skipped without pod5 corpus), `make lib-test` 13/13 (`build/libontzip.dylib` 10,467,404 B `1f9c13fb…`, `build/libontzip.a` 15,462,400 B `8c3152e9…`), `make linux` ok. Adds FQZ9/FQZ10 header-section flags bit 2 structured typed-column (legacy tokenized bit 1 decode-only) and bit 3 raw-zstd UUID-header fallback: FQZ10 no-ref now encodes heterogeneous UUID-headered FASTQ (hg002 10,782,077 → 4,930,925 B), sizes gm 76,418,655 → **76,398,740 B** (−19,915 B), zymo 155,010,632 → **153,543,279 B** (−1,467,353 B), 16S 270,171,281 → **269,986,436 B** (−184,845 B), v2 gm 77,933,887 → **77,919,792 B** (−14,095 B); FQZ9 v3 mode 0 uses the same header section. Adds structured BLOW5 metadata (B5Z2/B5Z3 inner version 4, typed-column format 1, emitted only when strictly smaller than `zstd_best2(12,19)` of `meta_raw`, else version 2/3 byte-identically): UHR B5Z2 655,761,223 → **655,480,870 B** (−280,353 B), UHR B5Z3 644,903,446 → **644,623,093 B** (−280,353 B). 16-member archive re-created on the combined build: **1,583,113,580 B** sha256 `dd90b38b1cfef6217117cce8a44263426776c2a1c323907141c86157f0fe8995` (174,254 chunks, 211 blocks: 150 raw, 33 zstd, 0 LZMA, 28 DNA-CM2; −666,517 B (−0.0421%) vs Wave 15B H2k 1,583,780,097 B `f06553d5…`, −1,031,574 B (−0.0651%) vs baseline 1,584,145,154 B `d3d94ace…`); verify OK 16/16; plasmid_basecalls routing unchanged (`fastq-cons`); old binaries reject new payload formats cleanly (`fastq header` / `Unknown frame descriptor`), new binary decodes old 15B and baseline H2j archives byte-exactly. Full conformance matrix fresh on `36f29713…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T09:54:01Z–2027-01-02T12:21:06Z, merged 2027-01-02T12:34:47Z, host load 1.9–8.0 at window boundaries, spikes to 17–51 during concurrent archive/range checks, load-confounded): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=36f29713…`; all 135 Wave 15B entries present with identical decoded SHA-256, and only 12 container sizes reduced — the four FQZ10 no-ref entries (gm 76,418,655 → 76,398,740 B, zymo 155,010,632 → 153,543,279 B, 16S 270,171,281 → 269,986,436 B, v2 gm 77,933,887 → 77,919,792 B), the two UHR BLOW5 entries (B5Z3 644,903,446 → 644,623,093 B, B5Z2 655,761,223 → 655,480,870 B), and the six fastq-cons 1t/4t entries from the same shared structured header section (gm 81,856,090 → 81,837,569 B, 16s 304,824,907 → 304,722,400 B, zymo 168,120,059 → 166,825,140 B); all other 123 containers byte-identical, all 135 decoded SHA-256 values identical to Wave 15B H2k; see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `36f29713…` (2027-01-02T09:38:33Z–2027-01-02T09:47:46Z, 553 s, host load 1.6–2.9; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **43/43** probe results (41 Wave 15B probes + new `fqz10_structured` and `blow5_meta_v4` probes: 34 + 27 crafted mutations → 61 clean_fail / 0 accepted / 0 crash, flag bits 2/3 and v3 structured, B5Z2/B5Z3 v4 metadata, v2 fallback byte-identical 4/4, old-15B-binary rejection, old tokenized/v2/v3 archive decode), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.19). x86-64 Linux runtime verified on GitHub Actions run 53282123462 (head `de7f521d`, asset sha256 `0fdccaf2…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 63.3 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A/15B/15D changes).

Earlier build (Wave 15B H2k final verification on `main` `1fb261e` = ONTC DNA-CM2 block codec `BLOCK_DNA_CM2 = 4` (`84b3046` merged onto Wave 15A H2k `161ed44`) on Wave 15A FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28): `build/ontzip` **11,782,275 B** sha256 `ff280bc80a7b5d3647b9e5174e55ab88f2c9c853855f7f5bfa9adf92f8a571f3`, `build/ontzip-linux` **12,141,856 B** static x86-64 ELF sha256 `ea16cc2beeb3727cb610a5c8d1552a4fb8852d33c0eea9cb7bb7eeba5b5f5a59`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **322/322** (0 failures, 0 timeouts, 86 s, host load 2.5–4.9; 322 tests = 317 base + 4 Wave 15A + 1 Wave 15B), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `ff280bc8…`), Python **46/46** (3.114 s; 25 skipped without pod5 corpus), `make lib-test` 13/13 (`build/libontzip.dylib` 10,285,676 B `35453c8a…`, `build/libontzip.a` 15,133,896 B `4d89b63d…`), `make linux` ok. Adds append-only ONTC v2 block codec `BLOCK_DNA_CM2 = 4` (`src/ffi/dnacm.c`) for DNA/FASTA candidate blocks ≥1 MiB (`DNA_CM2_MIN_BLOCK = 1_048_576`), a port of the B4 `cm_dna` context-mixing model (mask-aware skipnon, 3 logistic mixers, 2 APM/SSE stages, `hbits24`, 16/24-mer verified match model) with `DNA2_MAX_INFLIGHT = 2` (pthread gate; ~1.75 GB for two 873 MB model instances); codec 3 retained for <1 MiB candidates and old archives; old readers reject codec 4 cleanly (`corpus: invalid: bad block table entry`). 28 DNA blocks 50,827,639 → **50,462,587 B** (−365,052 B, −0.7182%), 1.737034 → 1.724558 bits/ACGT, all 28 smaller; 2-member FASTA archive 50,856,226 → **50,491,347 B** (−364,879 B, −0.7175%). 16-member archive re-created on the combined build: **1,583,780,097 B** sha256 `f06553d51c8909e81eb6616a64ce6fda468a4059391ecf5c9a19a2cdeb565d1b` (16 members, 3 refs, 174,436 chunks, 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM2; `blocks_comp` 1,583,246,506 B, metadata raw 1,958,481 / comp 533,495 B; −365,057 B vs baseline 1,584,145,154 B `d3d94ace…` = −365,052 B DNA blocks + −5 B metadata comp; 184 non-DNA block payloads byte-identical, metadata prefix before block table identical; create 910.34 s real / 3,472.54 user / 11.56 sys, max RSS 4,182,261,760 B; verify OK 16/16 768.80 s / 2,557.40 user / 5.87 sys, max RSS 3,253,960,704 B; old 15A binary `55fbf510…` rejects it cleanly; new binary decodes the baseline H2j codec-3 archive byte-exactly). Block-layout trade-off measured (single-block persistence rejected: 5.55×/4.05× create wall, 7.8× range latency, ~1 GB/stream RSS); default stays 8 MiB per-block codec 4. Full conformance matrix fresh on `ff280bc8…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T06:01:24Z–2027-01-02T09:01:05Z, merged 2027-01-02T09:13:32Z, host load 2.7–59 (2.67 at start, 2.81 at end; brief 59 spike at 08:16 from concurrent host activity, typical 3–20)): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=ff280bc8…`; all 135 Wave 15A/H2j entries present with identical decoded SHA-256 and identical container sizes (Wave 15B changes only ONTC block-codec selection for DNA blocks ≥1 MiB; conformance fixtures use no large ONTC DNA blocks); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `ff280bc8…` (2027-01-02T06:50:32Z–2027-01-02T07:02:56Z, 744 s, host load 4.8–8.3; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **41/41** probe results (40 Wave 15A probes + new `ontc_dna_cm2` probe: mixed codec-4/codec-3 archive, pure codec-4, small codec-3, `--no-dna-cm`, 7 valid ranges, 43 crafted payload/metadata/truncation mutations → 38 clean_fail / 5 accepted_valid / 0 mixed / 0 silent corruption, old-15A-binary rejection, old codec-3 archive decode/creation), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.18). x86-64 Linux runtime verified on GitHub Actions run 53266818886 (head `9cb42cd`, asset sha256 `ea16cc2b…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 53.5 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A/15B changes).

Earlier build (Wave 15A H2k final verification on `main` `27519fc` = FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28): `build/ontzip` **11,765,619 B** sha256 `55fbf510e275a1bf88653fcc3a290c2bf6b5155476c9e9bb4747475ec9c0ba36`, `build/ontzip-linux` **12,128,800 B** static x86-64 ELF sha256 `5b7ac6100e0726183ff3a015a7243d6f878bd148bcb3e802ab9b35ae6c7dd628`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test` **321/321** effectively (318 passed + 3 timeouts at `--timeout 120`, 240 s for the SME test, host load 30–37; the 3 timeouts — SME at 240 s and two `platform v2 bam2 real multi-block random access` tests at 120 s — all pass standalone at higher timeouts: SME 561 s at load 31–53, bam2 63 s and 24 s; 0 assertion failures), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `55fbf510…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,285,676 B `981be663…`, `build/libontzip.a` 15,119,360 B `4d973b51…`), `make linux` ok. Full conformance matrix fresh on `55fbf510…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T02:11:28Z–2027-01-02T05:26:50Z, merged 2027-01-02T05:39:17Z, host load 2.5–113 (peak from the concurrent 8T/4T conformance decoders; the device was offline 02:38–02:49 and 03:06–03:36, pausing the run)): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=55fbf510…`; all 135 H2j entries present with identical decoded SHA-256 and identical container sizes (no default changes; FQZ9 v3 is opt-in via `--ref`/`--paf`); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `55fbf510…` (2027-01-02T01:44:58Z–2027-01-02T02:09:54Z, 1,496 s, host load 11–52; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **41/41** (40 previous + new `fqz9_v3_paf` probe with 46 checks: good round-trip/verify/info/index/get-record/get-range, bad/false/stale PAF and `*AA`/`*aa`, wrong/missing reference SHA/contig/length, container and archive mutations, flag rejections, old-binary rejection), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.17). GRCh38 no-alt real-data verification (`GCA_000001405.15_GRCh38_no_alt_analysis_set.fna.gz` 872,949,833 B sha256 `fb4243eb…` → `.fna` 3,144,230,986 B sha256 `9cce8b92…`, 195 contigs; minimap2 2.31-r1302 `-x map-ont -t 4 -c --cs=short --secondary=no`; host load 12–52): gm24631 v3 **54,253,769 B** (7 blocks, 3.5285 b/base, -29.01% vs FQZ10 76,418,655 B; enc 71.69 s / dec 68.71 s, RSS 638,140,416 / 652,017,664 B) and hg002 v3 **4,146,680 B** (1 block, 6.1847 b/base; enc 13.74 s / dec 20.18 s, RSS 210,862,080 / 181,207,040 B), decoded SHA-256 = sources (`417e1b94…` / `03a16671…`), `verify` rc 0, `info --deep --ref` `payloads_verified=true`, `index build` 3,886 records, `get-record 100` / `get-range 1000000 4096` byte-exact; missing/wrong reference rejected cleanly (`reference required`/`reference open`/`SHA-256 mismatch`/`contig table mismatch`, rc 1, no output), old binary `846289b7…` rejects v3 (`BadVersion { version: 3 }`, no output; `verify` `bad_version`; `info --deep` `payloads_verified=false`), no-ref FQZ10 gm **76,418,655 B** `829aac1a…` byte-identical on old and new binaries. x86-64 Linux runtime verified on GitHub Actions run 53255358105 (head `66aa903`, asset sha256 `5b7ac610…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 56.0 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A changes).

Earlier build (Wave 13+14 H2j final verification on `main` `b2fbcf1` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-01, Blood v0.0.28): `build/ontzip` **11,699,123 B** sha256 `846289b729788c7bd3bd551674852a62136b9c55204fed88bad6128104c350a6`, `build/ontzip-linux` **12,054,816 B** static x86-64 ELF sha256 `3b53e1e7cbbe81cee62d8e4af1e9c807d792b35d9b00bc794ae59f85c6f9ada3`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **317/317**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `846289b7…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`), `make linux` ok. Full conformance matrix fresh on `846289b7…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T12:18:57Z–14:36:14Z, merged 14:48:17Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=846289b7…`; all 135 H2i entries present with identical decoded SHA-256 and exactly the 15 expected container-size changes (12 `integrated-cli-bam2-*` entries: tumor +123,217 B, normal +89,867 B, demo +81,585 B; 3 `integrated-cli-fastq-nn-*` entries: gm +1,548 B, zymo +1,559 B, 16S +1,560 B) plus updated `expected_bytes`; see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `846289b7…` (2027-01-01T12:18:57Z–12:49:54Z, 1,857 s, host load 85–200 from sibling threads; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 40/40 (38 previous + new `fqz10_sme_batch`, `bamz6_default_block`), audit 48 probes 47 ok / 1 info / 0 defects (46 previous + new `bam2_default_block_size`, `fqz10_sme_roundtrip`; the two H2i `info` probes `help_no_dna_cm` and `corpus_range_overflow` are now `ok`; only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.16). Combined 16-member ONTC archive on the final tree **1,584,145,154 B** sha256 `d3d94ace3c9eea359dabf966dde0be81394705db385debe96ab174220523455d` (16 members, 3 refs, 174,436 chunks, 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM; create 1,983.18 s real / 3,950.88 user / 35.22 sys, max RSS 3,239,575,552 B; delta vs H2i archive 1,583,848,593 B `90715720…` = +296,561 B from the 6 MiB BAMZ and T=128 FQZ10 defaults). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **1,251.63 s real / 2,739.04 user / 23.03 sys, max RSS 2,240,888,832 B** (13:58:29Z→14:19:21Z). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 34.74 s real / 119.08 user / 1.11 sys / 1,468,661,760 B RSS at `--threads 12` and 111.04 s / 109.27 / 0.93 / 393,527,296 B at `--threads 1`; `chr20.fna` (65,518,244 B) 8.62 s / 30.64 / 0.35 / 1,466,531,840 B at 12T and 29.35 s / 28.80 / 0.26 / 393,969,664 B at 1T; SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12/12) and full extracts of all 4 routed members are byte-identical to source (0.23–1.10 s per range, 4.59–10.72 s full extracts); full extracts of the 3 BAM members stream to SHA-256 = source (`demo.bam` 180.33 s, `demo_normal.bam` 123.41 s, `demo_tumor.bam` 181.59 s at 12T). BAM partial ranges (Wave 13A path): 8/8 byte-identical vs source slices (23.27–56.74 s for non-empty ranges, 0.17 s for empty/clamp; load 7–17), bad requests fail cleanly rc=1–2. Old reader `999bfd1d…` reads the archive (`corpus info` rc=0), extracts the 6 MiB BAM2 `demo.bam` member byte-exactly (69,977,139 B `c48afe5d…` = source, 256.33 s at 12T), and rejects the new FQZ10 T=192 zymo member cleanly (rc=1 `corpus: invalid: decode failed ... fastq-nn quality decode`); Wave 13A/14A readers also read `corpus info` rc=0. Feature verification on `846289b7…`: Wave 13A `corpus range` overflow → rc=2 `corpus: range overflow: offset + length exceeds u64`; `--help` lists `--no-dna-cm`/`--no-lzma`/`--threads`; BAM2 random-access slice `demo_tumor.bam` chr20:17350000-17360000 (raw BAM 7,238,414 B `d2e8bb65…`, 173 records) encodes to 1,817,130 B `6c726949…` (block_size 6,291,456) and decode, `bam2sam`, `get-block` 0+1 concat, `get-record` 4/4 and `get-region` (158 records, 6,698,010 B, `7e2980ea…`) are byte-exact. FQZ10 (Wave 14A): gm default T=128 **76,418,655 B** `829aac1a…` (10 blocks), `ONTZIP_SME=0` 76,417,107 B `30bbdffc…`, `ONTZIP_SME_T=16` 76,417,259 B `928feab1…` byte-identical to canonical T=16, decoded `417e1b94…` = source; zymo with model 155,010,632 B `548bb553…` (19 blocks, T=128), decoded `4fb5bda6…`; 16S with model 270,171,281 B `dc859bd0…` (33 blocks, T=128), decoded `d8ea3349…`; old T=4 containers decode byte-exact on old and new readers, new T=128/T=192 containers are rejected cleanly by the old reader. BAMZ v6 (Wave 14B): tumor 91,593,234 B `dbe4c1b1…` (62 blocks), normal 41,653,647 B `ae0403d0…` (27), demo 30,208,111 B `944a257a…` (21), decoded SHA-256 = raw BAMs (`a1258890…`, `656f95f8…`, `cdb6ed56…`); explicit `--block-size 32M` reproduces tumor 91,470,017 B `edb4dbbc…` and demo 30,126,526 B `5e95373f…`; old binary `999bfd1d…` decodes new 6 MiB containers byte-exactly and the new binary decodes old 32 MiB containers byte-exactly (H2j timings are load-confounded; use the low-load Wave 14B numbers). VCF4 re-measured: GIAB **20,599,877 B** `47738bb6…`, Tier1 **9,795,367 B** `486b74d6…`, SUP **19,668,485 B** `26cb077f…`, decoded SHA-256 = sources. x86-64 Linux runtime verified on GitHub Actions run 53137245545 (head `9b0c78a`, asset sha256 `3b53e1e7…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 57.6 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2j (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B changes).

Earlier build (Wave 14B BAMZ v6 6 MiB default + SME batch worker policy on `main` `3e25cad`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,699,123 B** sha256 `846289b7…`, `build/ontzip-linux` **12,054,816 B** static x86-64 ELF sha256 `3b53e1e7…`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **317/317**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `846289b7…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`), `make linux` ok.

Earlier build (Wave 11+12 H2i final verification on `main` `8e58609`, build base `6d85ab1` = Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8` / Wave 10 H2h `3ecd996`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,666,019 B** sha256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`, `build/ontzip-linux` **12,048,096 B** static x86-64 ELF sha256 `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`), `make linux` ok. Full conformance matrix fresh on `999bfd1d…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T05:44:21Z–07:36:30Z, merged 07:36:57Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped (explicit `--experiment` selection of the 70 runnable experiments; the 31 non-runnable discovery entries H2h listed as skipped are not part of this run), **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=999bfd1d…`; all 129 H2h entries present with identical decoded SHA-256 and only the 9 VCF4 size changes (3 experiments × GIAB/SUP/Tier1) plus 6 added `integrated-cli-bam2-1t`/`integrated-cli-bam2-ref-1t` entries (3 bam corpora each; +102 edge checks, +6 extra checks); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `999bfd1d…` (2027-01-01T06:10:13Z–06:26:18Z, 965 s; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 38/38 (35 previous + new `ontc_dna_cm`, `vcf4_side_streams`, `ontc_bam_range`), audit 46 probes 43 ok / 3 info / 0 defects (2 new observations: top-level `--help` omits `--no-dna-cm`/`--no-lzma`; pre-existing `corpus range` offset+length u64 overflow trap at `src/corpus/cli.blood:220`, not fixed; see `docs/REDTEAM_WAVE4.md` §13.14). Combined 16-member ONTC archive on the final tree **1,583,848,593 B** sha256 `90715720e24c6bc036662fd60197c5bf6e7963d46b719add320da00a62ef4444` (16 members, 3 refs, 174,194 chunks, 212 blocks: 153 raw, 31 zstd, 0 LZMA, 28 DNA-CM; create 1,393.82 s real / 4,313.63 user / 17.50 sys, max RSS 4,540,497,920 B; delta vs Wave 12A archive 1,585,502,696 B `19d4e285…` = −1,654,103 B; vs Wave 11B baseline 1,588,552,216 B `41e44ef4…` = −4,703,623 B). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **2,362.71 s real / 5,452.64 s user / 14.91 s sys, max RSS 2,366,062,592 B** (06:07:41Z→06:47:04Z, load 15.62→26.92). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 41.08 s real / 132.69 user / 0.75 sys / 1,463,517,184 B RSS at `--threads 12` (load 21.79→22.59) and 113.41 s / 113.08 / 0.25 / 394,100,736 B at `--threads 1` (load 22.59→11.15); `chr20.fna` (65,518,244 B) 11.31 s / 35.36 / 0.48 / 1,466,499,072 B at 12T (load 11.15→11.70) and 29.57 s / 29.43 / 0.09 / 393,428,992 B at 1T (load 11.70→10.78); SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12 cases, load 10-24): all 12 byte-exact vs the original source file slice (4×64 KiB main ranges + 0+100 + 50,000,000+131072 + tail clamps 868 / 38,211 / 48,955 B + empty range 0 B `e3b0c442…` + 0+100); 0.17-1.43 s each, max RSS 57.5-346.8 MB. Full extracts streamed to SHA-256 for all 4 routed members match the source (`giab_hg001_happy.vcf.gz` 11.22 s / 359.6 MB RSS, `hg002_sup_wf_sv.vcf.gz` 4.53 s / 816.9 MB, `hg002_sv_tier1_v0.6.vcf.gz` 5.16 s / 305.9 MB, `chrom_acc_pba15156_pileup_A0.bed.gz` 8.96 s / 355.6 MB at `--threads 12`, load 6.75→7.58); full extracts of the 3 BAM members streamed to SHA-256 = source (`demo.bam` 271.30 s / 430.96 user / 1,257,865,216 B RSS, `demo_normal.bam` 233.47 s / 418.88 / 714,129,408 B, `demo_tumor.bam` 329.74 s / 623.29 / 918,110,208 B at `--threads 12`, load 7.58→2.39). BAM partial ranges (Wave 11B path) on the final archive: demo b3 211.76 s / 478.56 user / 770,293,760 B RSS (load 11.27→16.34); normal b0 227.71 s / 760.42 user / 476,299,264 B (load 16.34→15.54); tumor b3 412.72 s / 1,193.81 user / 690,667,520 B (load 15.54→43.91); demo boundary (blocks 0+1) 506.88 s / 752.93 user / 832,028,672 B (load 43.91→37.96); normal boundary 380.99 s / 686.42 user / 775,536,640 B (load 24.87→27.94); tumor boundary 395.94 s / 648.05 user / 1,145,143,296 B (load 27.94→11.09); demo empty 103.44 s / 103.14 user / 679,133,184 B (load 11.09→6.75); demo clamp 102.81 s / 102.56 user / 746,274,816 B (load 6.75→6.75). All 8 outputs byte-identical to the original `corpora/wave2/*.bam` slices (SHA-256 `1017f9a6…`, `941893a3…`, `f76bc4bc…`, `db391fa6…`, `ff5a79ec…`, `210a366a…`, `e3b0c442…`, `41f45e0c…`); bad requests (non-numeric offset/length, negative, missing member, 2^63 with len 0) fail cleanly rc=1-2. Note: the empty/clamp ranges take ~103 s single-thread CPU because `extract_range_ontz_bgzf` materializes the in-memory BAM reference from the ONTC ref member (`demo.fasta` 238 MB / `chr20.fna` 65 MB), which on the final tree are DNA-CM blocks (single-thread DNA-CM decode ~2.4 MB/s: 113.4 s for demo.fasta, 29.6 s for chr20.fna; LZMA in Wave 11B decoded in ~1.7 s). The range slice itself decodes only the overlapping BAM2 blocks; outputs are byte-exact. Wave 11B landing numbers were 86-330 s per range at load 4-26; H2i times are higher because of load 11-44 plus the DNA-CM ref decode. Old readers `bf2b6537…` / `86315f12…` / `4afd26f9…` / `2d1052a7…` reject the archive cleanly (`corpus: invalid: bad block table entry`). VCF4 re-measured on `999bfd1d…`: GIAB **20,599,877 B** (`de5edef1…`), Tier1 **9,795,367 B** (`acb72e39…`), SUP **19,668,485 B** (`787c06c9…`), decoded SHA-256 = source. `--no-dna-cm` chr20.fna archive 14,324,590 B `51045106…` (8 LZMA blocks, 0 DNA-CM; verify OK; extract SHA-256 = source). x86-64 Linux runtime verified on GitHub Actions run 53097702144 (head `dba7c88`, asset sha256 `cc915742…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 commands pass** (failures=0, 88.5 s; every size and SHA-256 matched the captured outputs; the `info` example now runs on `/tmp/ontz-qs/signal.ontz`; Python 46/46 tests). docs/RELEASE_NOTES_v1.0.1.md still describes the v1.0.1 candidate at `3ecd996` (tag/release pending; Wave 11+12 post-candidate changes are summarized in CHANGELOG.md and docs/RESULTS.md).

Earlier build (Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,666,019 B** sha256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`, `build/ontzip-linux` **12,048,096 B** static x86-64 ELF sha256 `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`), `make linux` ok. Adds ONTC v2 block codec `BLOCK_DNA_CM = 3` (`src/ffi/dnacm.c`) for DNA/FASTA blocks: blocks 0–27 LZMA 53,490,329 B → DNA-CM 50,827,639 B (−2,662,690 B, −4.9779%), 1.828031 → 1.737034 bits per ACGT base; full 16-member archive measured on `7c402ac` + Wave 12A **1,585,502,696 B** sha256 `19d4e2851d13ccd34d5f6c6b608aca105e5f2a21d8f1ecbe0ac9bc1dc676f009` vs Wave 11B baseline 1,588,552,216 B `41e44ef4…` = **−3,049,520 B (−0.1920%)** (vs Wave 11C 1,588,165,398 B `ad907ab8…` = −2,662,702 B; blocks 154 raw / 30 zstd / 0 LZMA / 28 DNA-CM; create 1,190.17 s real / 4,030.19 s user / 9.59 s sys, max RSS 4,605,132,800 B; verify OK 16/16 1,171.79 s real / 3,343.34 s user / 7.21 s sys, max RSS 3,760,013,312 B; `demo.fasta` extract 35.99 s / 1,470,152,704 B RSS at `--threads 12` and 100.07 s / 393,543,680 B RSS at `--threads 1`, `chr20.fna` 8.19 s / 1,466,548,224 B RSS at 12T and 25.94 s / 393,461,760 B at 1T, SHA-256 = source; old reader `86315f12…` fails cleanly `corpus: invalid: bad block table entry`). Wave 12B VCF4 side-stream and Wave 11B range decode landed concurrently; the combined final-tree archive was not re-created. Full conformance matrix, red-team refresh, and x86-64 Linux runtime verification were not re-run for Wave 12A (Wave 10 H2h / Wave 11A results remain the reference; superseded by the H2i final verification above).

Earlier build (Wave 12B VCF4 side-stream compression on Wave 11C ONTC probe fix `7c402ac`, 2027-01-01: VCF4 side-stream LZMA1 method 2 and container-wide side table method 4 (`FLAG_GLOBAL_SIDES`); on Wave 11C, Wave 11A fixes, Wave 11D Python libontzip backend, Wave 10 H2h; Blood v0.0.28): `build/ontzip` 11,616,147 B sha256 `4afd26f97acdc276ab5bab287e529902df15aa0b7493e98189b7e6ad4adf60a1`, `build/ontzip-linux` 11,988,832 B sha256 `50b2c74b4c9d3c33ad0af4c7cd65d5a0e1d054f53ff807ecb63db49c27ebafb8`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **310/310**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `4afd26f9…`), `make lib-test` ok (15 exported symbols, 13 ctypes tests; `build/libontzip.dylib` 10,202,860 B `081aeca1…`, `build/libontzip.a` 14,962,032 B `3050eb4d…`), Python **46/46**, `make linux` ok. VCF4 sizes: GIAB **20,599,877 B** (`de5edef1…`), Tier1 **9,795,367 B** (`acb72e39…`), SUP **19,668,485 B** (`787c06c9…`) = −1,645,312 B on the two SV VCFs (−5.29%) and −1,957 B on GIAB; old readers reject new containers cleanly (`CodecError.Truncated`/`Invalid`, exit 1). Full conformance matrix, red-team suites, and x86-64 Linux runtime verification were not re-run for Wave 12B (Wave 11A / Wave 10 H2h results remain the reference).

Earlier build (Wave 11C ONTC probe fix on Wave 11A/11D `8e2f4d8`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,549,683 B** sha256 `13e29b8d05d9cfca88a3e973e27a02ac361ef3cb806ba14c7b5bee5bc1360ddd`, `build/ontzip-linux` **11,921,120 B** static x86-64 ELF sha256 `7a65e53dfbcc453fd6363d3e3229103c0f614fd16be561d1798352e32bfb0e94`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **307/307**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `13e29b8d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `8f0f8df3…`, `build/libontzip.a` 14,876,048 B `4affc7da…`), `make linux` ok. ONTC writer change: always try zstd-19, LZMA only when zstd-19 is <1% smaller than raw; 28 raw blocks now store as zstd; full 16-member archive **1,588,165,398 B** sha256 `ad907ab89da3f28dcfda144346a8e964dd2f6d968fa11eb9aa7ed5610419968a` vs baseline 1,588,552,216 B `41e44ef4…` (−386,818 B; create 1,362.63 s real / 4,084.39 s user / 10.19 s sys; `verify_new16.py` OK (30/30 zstd blocks decompressed + CRC32C match; 28 raw→zstd blocks match zstd-19 sizes; all 184 other blocks unchanged; metadata raw differs only in block table: 28 codec bytes + comp_len/data_off fields; header offsets consistent); affected members 7, 8, 9, 10, 11, 13, 14 extracted streaming to SHA-256 matching `corpus info`; old binary `86315f12…` info rc=0 and member 11 extraction SHA-256 match; `corpus info` rc=0); ONTC v2 format/codecs unchanged and old readers accept new archives. Full conformance matrix, red-team refresh, and full 16-member verify were not re-run for Wave 11C (Wave 10 H2h / Wave 11A results remain the reference).

Earlier verified build (v1.0.1 candidate — Wave 10 H2h final verification on `5b95cba`, 2027-01-01: Wave 10A libontzip C ABI, Wave 10B `version`/v1.0.1 bump, Wave 10C ONTC parallel block compression + streaming VCF/BED range decode + verify cache/lanes, Wave 10D BAMZ multi-block standalone decode/random access, on Wave 9 H2g `c420996`; Blood v0.0.28): `build/ontzip` 11,533,043 B sha256 `bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432`, `build/ontzip-linux` 11,903,328 B sha256 `2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` 304/304, `selftest` 34/34, legacy conformance 50/50 (16 legacy, 34 current; refreshed for `bf2b6537…`), `make lib` / `make lib-test` ok (15 exported symbols, 13 ctypes tests; `build/libontzip.dylib` 10,153,244 B `e7b0b5b7…`, `build/libontzip.a` 14,870,672 B `7218adad…`), Python 29/29, `make linux` ok; full conformance matrix fresh on `bf2b6537…` (68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, 1,909/1,909 edge-case checks, 66/66 extra checks), red-team suites fresh on `bf2b6537…` (serious_total=0; corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 35/35 (33 + `ontc_stream_range` + `bamz_random_access`), audit 41 probes 40 ok / 1 info / 0 defects), 16-member ONTC archive 1,588,552,216 B sha256 `41e44ef4…` (16 members, 3 refs, 174,357 chunks, 212 blocks; create 1975.38 s real / 4561.50 s user / 15.85 s sys, max RSS 2,222,800,896 B at load 17.07→50.77; verify 1833.32 s real / 4395.22 s user / 11.52 s sys, max RSS 2,381,955,072 B, OK 16/16; 12/12 routed VCF/BED range reads byte-identical to full extracts, 0.15–1.50 s, RSS 48–120 MB under load 45–57), x86-64 Linux runtime verified on GitHub Actions run 53068715636 (asset sha256 `2cfa8746…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). The v1.0.1 tag and GitHub release are not created yet (candidate pending tag/release; see [RELEASE_NOTES_v1.0.1.md](RELEASE_NOTES_v1.0.1.md)).

Earlier intermediate post-1.0.0 build (superseded — Wave 10C on Wave 10A/10B, 2027-01-01, base `c10f8fc`; Blood v0.0.28): `build/ontzip` 11,499,891 B sha256 `9fd9603044dd8634f07cb9e35f0933a1fa6bb8f4c2470693026d0301d405a837`, `build/ontzip-linux` 11,864,160 B sha256 `ea5a8072178e49dd6cc6739d3227f13ebc2a7183251ebd54384ebbe335d19c07`; adds Wave 10C parallel ONTC block compression, streaming VCF/BED range decode, verify decode-cache/lanes, on Wave 10A libontzip C ABI + Wave 10B `version`/v1.0.1 bump. Gates: `blood check` ok; `blood lint` 0 findings (1 pre-existing advice); `blood test --timeout 120` **303/303**; `selftest` 34/34; legacy conformance **50/50** (16 legacy, 34 current; refreshed for `9fd96030…`); `make linux` ok. The intermediate v1.0.1 binaries were gates-verified only; the full conformance matrix, red-team suites, and x86-64 Linux runtime verification were not re-run on them (superseded by Wave 10 H2h, which re-verified the final build `bf2b6537…` / `2cfa8746…`).

Earlier verified build (v1.0.0 release — Wave 9 H2g on `c420996`, 2026-12-31: Wave 9A FQZ10 C SMix2 kernel + transposed 128/64 split pipeline, Wave 9B BAMZ v6 SME decode two-worker batch policy, Wave 9C competitor baselines docs, Wave 9D Python API package, Wave 9E v1.0.0 release readiness, on Wave 8 H2f `00d814e`; Blood v0.0.28):
`build/ontzip` 11,466,707 B sha256 `79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`, `build/ontzip-linux` 11,817,248 B sha256 `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **300/300**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `79bc926c…`), `make linux` ok. H2g final verification on `c420996`: full conformance matrix fresh on `79bc926c…` (2026-12-31T19:38:30Z–2026-12-31T20:58:12Z, 5 queues, merged 2026-12-31T21:01:41Z): **68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped**, every entry `build_sha256=79bc926c…` (new `sig-speed2` experiment; `sig-edge` bench rebuilt on the new tree; `integrated-cli-bam2-1t` / `integrated-cli-bam2-ref-1t` excluded as in H2e/H2f), **1,909/1,909 edge-case checks** and **66/66 extra checks** pass; all red-team suites fresh on `79bc926c…` (2026-12-31T19:40:17Z–19:54:09Z, 832.3 s): **0 serious findings** (corrupt 16 codecs / 28,616 cases: 28,566 clean_fail, 50 accepted_invalid bam2; fuzz 21 targets / 1,856 cases: 1,280 file + 576 payload; stream 22/22; cross_version 47/47 (21 legacy); platform 33/33 with `bamz6_mm6` and `ontc_cram_recipe` `oob=74` all clean fail; audit 39 probes, 38 ok / 1 info / 0 defects; details in `docs/REDTEAM_WAVE4.md` §13.11); x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` run 53027258651 (2026-12-31: asset sha256 verified, `ELF 64-bit LSB executable, x86-64, statically linked, stripped`, selftest 34/34, corpus selftest OK, legacy conformance 50/50 (16 legacy, 34 current), 9 byte-exact round-trips: signal-scm3, fastq, fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2); Python API 16/16 tests. Key sizes re-reproduced on `79bc926c…`: 16-member ONTC v2 archive **1,588,552,216 B** sha256 `41e44ef4…` (174,357 chunks, 212 blocks; BAMZ v6 members; create 2182.70 s real / 4159.46 s user / 39.27 s sys, max RSS 2,078,326,784 B); FST2 plasmid_subset 8M 116,636,621 B `d2f3fee0…`, signal_subset 56,578,012 B `d4712f0b…`, plasmid_556 516,167,464 B, chrom_acc_576 231,325,124 B; BAMZ v6 `bam2 --ref` tumor 91,470,017 B / normal 41,563,780 B / demo 30,126,526 B (decoded raw BAM `a1258890…` / `656f95f8…` / `cdb6ed56…`); FQZ10 76,417,107 B / 155,009,073 B / 270,169,721 B; VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B `8146a4c7…`.

Previous build — Wave 9B BAMZ v6 SME decode two-worker batch policy on `2266bb9` + Wave 9C + Wave 9A FQZ10 speed, 2026-12-31, base `00d814e` = v1.0.0 release + Wave 9D Python API + Wave 9E release readiness, Blood v0.0.28):
`build/ontzip` 11,466,707 B sha256 `79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`, `build/ontzip-linux` 11,817,248 B sha256 `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **300/300**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `79bc926c…`), `make linux` ok. Wave 9B is decoder-only (encoder output bytes unchanged; decoded raw BAM SHA-256 matches v5/v6): `bamz2_container_decode`'s SME batch path now uses two batch workers when a container has at most 16 blocks (each worker's batch fills up to 16 SMOPA columns per GEMM pass; four sparse workers doubled total SMOPA work), cutting 4T BAMZ v6 decode wall time on `demo_tumor.bam` from 350.61 s to **314.19 s** on the final build (**1.116x**, **1.2160 MB/s** raw BAM, decoded SHA `a1258890…`; 311.87 s / 1.2251 MB/s on the pre-rebase Wave 9B build `ea46902c…`, same `bamz2.c`), `demo_normal.bam` from 293.62 s to **212.10 s** (**1.384x**, SHA `656f95f8…`), and `demo.bam` from 241.16 s to **181.34 s** (**1.330x**, SHA `cdb6ed56…`); shared-batch row-split SME teams (team-of-4 / 2x2 / team-of-2) were byte-identical but slower on the full tumor container (421.13 / 374.83 / 365.28 s) and were not landed. Details in the Wave 9B sections of `docs/EXPERIMENTS.md`, `docs/BENCHMARKS.md`, `docs/PLATFORM.md`, and `docs/SPEC.md`.

Previous build — Wave 9A FQZ10 speed on `735bc81` + Wave 9A, 2026-12-31, base `00d814e` = v1.0.0 release + Wave 9D Python API + Wave 9E release readiness, Blood v0.0.28):
`build/ontzip` 11,466,707 B sha256 `dd5668874784ed156192cd3388d41a45a423f6f7a1584b8475b767591a283a5f`, `build/ontzip-linux` 11,817,248 B sha256 `266258c0e6ec46635fd84741af50b0ac529406d7620585af3d1e4619a85d960e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **300/300** (299 + new SMix2 C-vs-reference test), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `dd566887…`), `make linux` ok. Wave 9A FQZ10 (`--codec fastq-nn`) speed on gm24631 4T: encode **56.642 s = 4.354 MB/s**, decode **59.969 s = 4.113 MB/s** (`fqz9-speed` 3.52 -> 4.11 MB/s; host load 2.87 -> 5.88 encode / 5.88 -> 7.38 decode); containers byte-identical to baseline (gm 76,417,107 B `30bbdffc…`, zymo 155,009,073 B `547c9b03…`, 16S 270,169,721 B `e2e2e5da…`, gm200 5,033,608 B `f85b07f2…`), decoded SHA-256 matches raw (`417e1b94…`, `4fb5bda6…`, `d8ea3349…`, `e282f9d8…`); C SMix2 kernel (`src/ffi/smix2_kernel.c`) + transposed 128/64 split pipeline; full details in `docs/BENCHMARKS.md`, `docs/SPEC.md`, `docs/EXPERIMENTS.md`, `docs/PLATFORM.md` Wave 9A. The v1.0.0 release build remains `fd59bc10…` / `095e2801…` (release notes/quickstart).

Earlier verified build — Wave 8 H2f final verification on `00d814e`, 2026-12-31, build base main `caa61a3` + H2f fix `f201204` = Wave 8A2 FST2 C decode kernel + Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28):`build/ontzip` 11,416,851 B sha256 `fd59bc10c94a525dec5eeaaa291aaa54a49bce8cc8bf351cdabd0930ead345fc`, `build/ontzip-linux` 11,782,048 B sha256 `095e280108643e3a70650e719a918e4dc78c049b384b5bcc96b9d1894457dc1e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **299/299** (298 + 1 new FST2 C-vs-reference test), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `fd59bc10…`), `make linux` ok. H2f final verification on `caa61a3` (Wave 8A2 FST2 C decode kernel + Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R): full conformance matrix fresh on `fd59bc10…` (2026-12-31T03:00:07Z–2026-12-31T04:53:35Z, 5 queues, merged 2026-12-31T04:54:11Z): **67 experiments / 128 entries / 25 corpora, 0 failures, 0 probe failures, 14 skipped**, every entry `build_sha256=fd59bc10…` (3 new FST2 integrated CLI entries `integrated-cli-signal-fst2-4t`, `integrated-cli-pod5-fst2-plasmid-4t`, `integrated-cli-pod5-fst2-chrom-4t`); all red-team suites fresh on `fd59bc10…` (2026-12-31T02:42:28Z–2026-12-31T03:06:08Z): **0 serious findings** (corrupt 16 codecs / 28,616 cases: 28,566 clean_fail, 50 accepted_invalid bam2; fuzz 21 targets / 1,856 cases: 1,280 file + 576 payload; stream 22/22; cross_version 47/47 (21 legacy); platform **33/33** with the new `bamz6_mm6` probe and `ontc_cram_recipe` `oob=74` all clean fail; audit 39 probes, 38 ok / 1 info / 0 defects; details in `docs/REDTEAM_WAVE4.md` §13.10). H2f fix (`f201204`, `src/ffi/bamz2.c`): `bamz2_container_decode` loads the BAMZ v4 decode model for v4 payloads on non-SME hosts (previously only the SME batch worker path reloaded it), fixing legacy `bamz4` fixtures on x86-64 Linux and arm64 without SME (pre-H2f builds `49109b2a…` / `97b5583b…` failed `bamz4` with `CodecError.ChecksumMismatch` in GitHub Actions run 52885828860); x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` run 52886454198 (2026-12-31: asset sha256 verified, `ELF 64-bit LSB executable, x86-64, statically linked, stripped`, selftest 34/34, corpus selftest OK, legacy conformance 50/50 (16 legacy, 34 current), 9 byte-exact round-trips: signal-scm3, fastq, fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2). Key sizes re-reproduced on `fd59bc10…`: 16-member ONTC v2 archive **1,588,552,216 B** sha256 `41e44ef4…` (174,357 chunks, 212 blocks; BAMZ v6 members; create 2828.46 s real / 4330.75 s user / 24.57 s sys, max RSS 2,013,151,232 B) — 1,495,879 B smaller than the Wave 8D archive 1,590,048,095 B `6a539e66…` (created on BAMZ v5 before Wave 8C landed: unique bytes -1,553,248 B = the three bam2 member savings 920,641 + 404,663 + 227,944; blocks_comp -1,495,786 B, metadata -93 B); Wave 7A joint archive on the ONTC v2 writer **105,824,256 B** sha256 `cfb3f536…` (3 members, 83 chunks, 16 blocks, verify OK 3/3; Wave 7A v1 archive 107,161,847 B `aded78c0…`); FST2 plasmid_subset 8M 116,636,621 B `d2f3fee0…`, signal_subset 56,578,012 B `d4712f0b…`, plasmid_556 516,167,464 B, chrom_acc_576 231,325,124 B; BAMZ v6 `bam2 --ref` tumor 91,470,017 B / normal 41,563,780 B / demo 30,126,526 B (decoded raw BAM `a1258890…` / `656f95f8…` / `cdb6ed56…`); FQZ10 76,417,107 B; VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B `8146a4c7…`.

**Wave 9C competitor baselines refresh (2026-12-31, docs + benchmark refresh on the Wave 8 H2f build `fd59bc10…`, codec code unchanged; sizes re-verified on the final v1.0.0 build `79bc926c…` in H2g):** same-file lossless competitor measurements on the exact corpus files against the Wave 8 H2f build `build/ontzip` 11,416,851 B sha256 `fd59bc10c94a525dec5eeaaa291aaa54a49bce8cc8bf351cdabd0930ead345fc` (H2f conformance reference: 67 experiments / 128 entries / 25 corpora, 0 failures, every entry `build_sha256=fd59bc10…`; final v1.0.0 build `build/ontzip` 11,466,707 B sha256 `79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`, H2g conformance reference on `79bc926c…`: 68 experiments / 129 entries / 25 corpora, 0 failures, 31 skipped, all 128 H2f entries byte-identical). Full dated tables, per-row commands, round-trip SHA-256 checks, timings and caveats are in [docs/benchmarks/specialized_baselines.md](benchmarks/specialized_baselines.md); condensed tables are in the "Wave 9C — competitor baselines refresh" section below. Headline same-file results: signal FLAC -8 59,259,707 B vs ONTZ SF v3 55,669,815 B (-6.06%); plasmid POD5 bzip2 -9 552,311,787 B raw vs ONTZ SF v3 498,773,529 B full POD5 (-9.69% vs bzip2); gm SPRING 85,078,528 B vs FQZ10 76,417,107 B (-10.18%); zymo CoLoRd 183,765,563 B vs FQZ10 155,009,073 B (-15.65%, SPRING FAIL); 16S CoLoRd 310,677,608 B vs FQZ10 270,169,721 B (-13.04%); BAM tumor CRAM v3.1 L9 8T 109,797,818 B vs BAMZ v6 `--ref` 91,470,017 B (-16.69%); GIAB VCF xz -9e 56,619,740 B vs VCF4 20,601,834 B (-63.61%); 16-member ONTC archive 1,588,552,216 B vs tar+xz -9e -T4 2,340,288,064 B (-32.12%) and the sum of best per-file competitors 1,954,565,469 B (-18.73%). Documented failures: SPRING on zymo headers (not lossless), FQZcomp v4.6 on any read >65,535 bp (gm, 16S, plasmid_basecalls), CoLoRd segfault on plasmid_basecalls; Genozip not installed (commercial, not open source).

Previous build — Wave 8A2 FST2 C decode kernel, 2026-12-31, base main `75b04c9` = Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28):
`build/ontzip` 11,416,851 B sha256 `49109b2a4155f52f1822a61768068fed51ca3e305f5639ecfbedd683d95b4900`, `build/ontzip-linux` 11,781,856 B sha256 `97b5583b64df34c6279f433919cc5941994415cd4a63c9f883ca2882ce19ae39`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **299/299** (298 + 1 new FST2 C-vs-reference test), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `49109b2a…`), `make linux` ok. Wave 8A2 replaces the FST2 Blood scalar decode hot path with the C kernel `src/ffi/fst2_kernel.c` (`fst2_decode_chunk_c` / `fst2_decode_group4_c`, 4-lane interleaved chunks, packed fc/SYMINFO tables, branchless rANS renorm) wired through the existing `ontzip.signal.scm3.ScmC` extern service; the Blood reference decoder remains reachable as `decode_into_ref` and is cross-checked by the new test. FST2 containers and all existing codec outputs are byte-identical to Wave 8A/8C (plasmid_subset.ontr 8M 116,636,621 B sha256 `d2f3fee0…`, signal_subset.ontr 56,578,012 B `d4712f0b…`, plasmid_556.pod5 516,167,464 B, chrom_acc_576.pod5 231,325,124 B); old readers reject `FST2` cleanly (`CodecError.BadMagic`), `--codec auto` defaults unchanged. FST2 decode (`bench --codec signal-fst2 --block-size 8M`, shared host load 3.1–4.3): `plasmid_subset.ontr` 1T 392.1, 4T 1006.2, 8T **1291.9**, 12T **1320.7** MB/s (Wave 8A Blood port 170.8/360.5/499.9/522.1 = 2.3–2.8×; S13 prototype 194.8/661.9/1066.1/1174.1); `signal_subset.ontr` 1T 243.5, 4T 846.8, 8T **1467.7**, 12T **1459.5** MB/s (Wave 8A 88.7/269.6/462.5/452.3 = 2.7–3.2×); POD5 FST2 8T 249.9 MB/s plasmid_556, 215.8 chrom (Wave 8A 82.0/102.1). Same-window 8T comparisons (load 2.1–3.7): plasmid SCM3 910.6 / SFSH 1998.4; signal SCM3 1808.0 / SFSH 2673.1; POD5 plasmid_556 SCM3 208.6 / SFSH 335.7; chrom SCM3 247.6 / SFSH 364.9. FST2 reaches the 1 GB/s-class target on ONTR at 8T/12T (1.1–1.2× the S13 prototype's 8T/12T plasmid numbers) but remains slower than SFSH 8T on every corpus and 0.48–0.94% larger than SCM3 8M (SCM3 8T also beats FST2 on signal/chrom), so `--codec auto` is unchanged.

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

All numbers measured on Apple M4 Pro (12 cores, 24 GB RAM, macOS arm64). Wave 1–3 numbers were measured on Blood v0.0.23; Wave 4–6E numbers were measured on Blood v0.0.25; the current build is on Blood v0.0.28 (Wave 10 H2h final verification on `5b95cba` = Wave 10A libontzip C ABI + Wave 10B `version`/v1.0.1 bump + Wave 10C ONTC parallel block compression + streaming VCF/BED range decode + verify cache/lanes + Wave 10D BAMZ multi-block standalone decode/random access, on Wave 9 H2g `c420996`): `build/ontzip` 11,533,043 B sha256 `bf2b6537…`, `build/ontzip-linux` 11,903,328 B sha256 `2cfa8746…`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` 304/304, `selftest` 34/34, legacy conformance 50/50 (16 legacy, 34 current), `make lib`/`make lib-test` ok, Python 29/29, `make linux` ok; full conformance matrix and all red-team suites fresh on `bf2b6537…` (68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, 1,909/1,909 edge cases, 66/66 extra checks; red-team 0 serious; x86-64 Linux runtime verified on GitHub Actions run 53068715636). Previous build was on Blood v0.0.28
(Wave 7C H2e on base main `ec03fac` + Blood v0.0.28 upgrade, 2026-12-30: `build/ontzip` 11,333,923 B sha256 `8494d77e…`, `build/ontzip-linux` 11,699,040 B sha256 `65082148…`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` 276/276, `selftest` 34/34, legacy conformance 49/49, `make linux` ok; `blood pkg update` moved the `verify` pin to `refs/tags/v0.0.28`; `blood rewrite --to 0.0.28 --from 0.0.26` reports 0 files would change; encoder outputs are byte-identical to the v0.0.26 build of the same tree on 28/28 A/B fixture/codec cases, an 11-member ONTC tiny archive 150,231 B `1a6d72ea…` verify OK 11/11, and corpus encodes `signal_subset.ontr` 56,818,260 B `11f92265…`, `chrom_acc_576.pod5` 230,175,242 B `7955860b…`, `demo.bam` `bam2 --ref` 37,069,172 B, `gm24631_271.fastq.gz` fastq 87,700,166 B `8a86587e…`). Previous build was on Blood v0.0.26 (main `13f6794` + Wave 7C ONTC cross-member CRAM recipe, 2026-12-30: `build/ontzip` 11,583,107 B sha256 `3eba740b…`, `build/ontzip-linux` 11,681,008 B sha256 `d3791f60…`; full 16-member ONTC archive with the CRAM recipe **1,610,350,362 B** `0591251f…` = -114,160,752 B / -6.620% vs ONTC v2 1,724,511,114 B `678a5f92…`, recipe-attributable -110,500,616 B / -6.408%). Wave 7C H2e final verification on main `428fc7e` (Blood v0.0.28 upgrade on base main `ec03fac`; H2e commit rebased onto `b9e9c2f` = Wave 8R docs on `6379e87` code): `build/ontzip` 11,333,923 B sha256 `8494d77e…`; `build/ontzip-linux` 11,699,040 B sha256 `65082148…` on `428fc7e` (superseded on x86-64 after it failed 8/49 legacy fixtures; fixed in `6379e87`); on rebased `6379e87` the macOS build is byte-identical `8494d77e…` and `make linux` gives `build/ontzip-linux` 11,700,128 B sha256 `b2883590…`; x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` (run 52866886525, 2026-12-31: asset sha256 verified, selftest 34/34, corpus selftest OK, legacy conformance 49/49, 7 byte-exact round-trips; first run 52817184646 failed 8/49 legacy fixtures before the x86-64 scalar-path fixes in `6379e87`); `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` 276/276, `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current; refreshed for `8494d77e…`), `make linux` ok. Full conformance matrix fresh on `8494d77e…` (2026-12-30T20:55:45Z–23:00:28Z, merged 2026-12-31T00:04:57Z): 64 experiments / 125 entries / 25 corpora, 0 failures, 0 probe failures, 14 skipped, every entry `build_sha256=8494d77e…`, 34/34 key-size checks match. All red-team suites fresh on `8494d77e…` (2026-12-30T19:04:57Z–19:18:51Z): 0 serious findings (corrupt 15 codecs / 27,437 cases, 50 accepted_invalid bam2; fuzz 20 targets / 1,768 cases; stream 21/21; cross_version 47/47; platform 32/32 with the new ONTC kind 7 `ontc_cram_recipe` probe; audit 39 probes, 38 ok / 1 info / 0 defects). Key sizes re-reproduced on `8494d77e…`: Wave 7C 16-member ONTC archive 1,610,350,362 B `0591251f…` and Wave 7A joint archive 107,161,847 B `aded78c0…` byte-identical; ONTC v2 1,724,511,114 B `678a5f92…` is the historical `718cb91` baseline (BAMZ v4/VCF3/FQZ9) and is not byte-reproducible on current writers. Finding D26 (fixed in Wave 8F): crafted ONTC metadata with out-of-bounds length fields traps `bounds_check` in `open_archive` (pre-existing, not in the default suite; repro script in the H2e report handoff). Previous build (final integrated main `f4d7613` = Wave 6 + Wave 7A: `build/ontzip` 11,515,395 B sha256 `1378263d…`, `build/ontzip-linux` 11,572,696 B sha256 `019cbbab…`) had the Wave 6 H2d full conformance matrix (64 experiments / 125 entries / 25 corpora, 0 failures, 0 probe failures, 14 skipped) and all red-team suites (0 serious) fresh on `1378263d…`; superseded by H2e above. See the upgrade notes below and `docs/conformance/`).
Every row names the command that produced it. Decompression verification is in-memory (no temp
files). Wave 1 leaderboard locked 2026-12-25 22:25 UTC; Wave 2 results locked 2026-12-26
14:30 UTC (`build/ontzip` 1,282,819 B, sha256 `2da1d505…`; `make linux` 3,661,264 B, sha256
`494792f8…`); **Wave 3 results added 2026-12-27** (`build/ontzip` 3,304,275 B, sha256
`a3fb584c…`; `blood test` 180/180, `selftest` 10/10); **Wave 2C results added 2026-12-28**
(`build/ontzip` 4,152,835 B, sha256 `26aa1b99…`; `blood test` 215/215, `selftest` 26/26);
**Wave 2D1 results added 2026-12-28** (`build/ontzip` 5,513,763 B, sha256 `ec496533…`;
`build/ontzip-linux` 5,248,696 B, sha256 `df8cb277…`; `blood test` 220/220, `selftest` 26/26);
**Wave 2D2 results added 2026-12-28** (`build/ontzip` 6,059,219 B, sha256 `e99414f3…`;
`build/ontzip-linux` 5,783,864 B, sha256 `2af98176…`; `blood test` 227/227, `selftest` 29/29);
**Wave 2G3 results added 2026-12-28** (`build/ontzip` 8,488,147 B, sha256 `4014baef…`;
`build/ontzip-linux` 8,427,592 B, sha256 `b4ae1f3c…`; `blood test` 257/257, `selftest` 33/33).
**Wave 4C peak-RSS results added 2026-12-28** (rebased onto Wave 4B `954ced0`/`de938a2`; `build/ontzip` 8,705,283 B, sha256 `43009e5c…`;
`build/ontzip-linux` 8,668,712 B, sha256 `ffa78b76…`; `blood test` 261/261, `selftest` 33/33).
**Wave 4A compatibility results added 2026-12-28** (rebased onto Wave 4C `4291bb2`; pre-5G build `2112a80`; `build/ontzip` 10,143,027 B, sha256 `0cbad2c8…`;
`build/ontzip-linux` 10,252,136 B, sha256 `616a7034…`; `blood test` 263/263, `selftest` 34/34).
**Wave 2H2b final-build results added 2026-12-28** (pre-5G build `2112a80`; `build/ontzip` 10,143,027 B, sha256 `0cbad2c8…`;
`build/ontzip-linux` 10,252,136 B, sha256 `616a7034…`; `blood test` 263/263, `selftest` 34/34; legacy conformance 48/48).
**Wave 5G audit reconciliation added 2026-12-29** (on `b2feaf3`; `build/ontzip` 10,143,027 B, sha256 `2ed84946…`;
`build/ontzip-linux` 10,252,136 B, sha256 `4232ddd2…`; `blood test` 263/263, `selftest` 34/34; codec outputs identical to the
pre-5G build `2112a80` `0cbad2c8…` / `616a7034…` except the POD5 `get-read` ONTR header UUID fix).
**Wave 6B results added 2026-12-29** (on `718cb91` + BAMZ v5; `build/ontzip` 11,382,147 B, sha256 `8aea0691…`;
`build/ontzip-linux` 11,465,488 B, sha256 `3e4672f4…`; `blood check` ok, `blood lint` 0 findings, `blood test` 268/268,
`selftest` 34/34, legacy conformance 48/48 including `bamz4.ontz` decode-only; BAM2 now emits BAMZ v5: tumor
92,389,944 B / normal 41,968,121 B / demo 30,354,204 B, decoded SHAs verified).
**Integrated landing (Wave 6B BAMZ v5 + Wave 6C VCF4 on `a88e33e`, 2026-12-29, measured on Blood v0.0.25):** `build/ontzip` **11,547,859 B** sha256 `712ef227…`; `build/ontzip-linux` **11,660,592 B** static x86-64 ELF sha256 `0ef2c2fe…`; `blood check` ok, `blood lint` 0 findings, `blood test` 271/271, `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current; `bamz4` and `vcf3` decode-only); BAMZ v5 tumor 92,389,944 B (-1.230% vs v4) and VCF4 GIAB 20,601,834 B (-2.052% vs VCF3) both verified.
**Blood v0.0.26 upgrade (2026-12-29, upgrade commit `ca259e0`; main `88c67fb`):** `build/ontzip` **11,482,227 B** sha256 `30f2587bb5883818…`; `build/ontzip-linux` **11,528,344 B** static x86-64 ELF sha256 `a0bd169e42d8c747…`; `blood check` ok, `blood lint` 0 findings, `blood test --timeout 120` 272/272, `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current), `make linux` ok; `blood rewrite --to 0.0.26 --from 0.0.25` reports 0 files would change (1 note, no source edits); encoder outputs are byte-identical to the v0.0.25 build of the same tree on 19 A/B fixture encodes, and decoded SHA-256 values match the manifest. Previous v0.0.25 build of the same tree: `build/ontzip` 11,581,427 B sha256 `7cd19a29…`, `build/ontzip-linux` 11,639,248 B sha256 `d6219ce9…`; Wave 6A isolated v0.0.25 build: 11,564,883 B sha256 `0ffd15be…` / 11,625,616 B sha256 `47a44e3a…`. All benchmark numbers below were measured on earlier builds (Blood v0.0.23 for Wave 1–3, Blood v0.0.25 for Wave 4–6E) and are retained with their original toolchain labels; the upgrade did not change codec outputs. Wave 6 H2d re-ran the full conformance matrix fresh on `1378263d…` (64 experiments / 125 entries / 25 corpora, 0 failures, 0 probe failures, 14 skipped, every entry on `1378263d…`) and the red-team suites fresh on `1378263d…` (0 serious; corrupt 15 codecs / 27,437 cases, fuzz 20 targets / 1,768 cases, stream 21/21, cross-version 47/47, platform 31/31, audit 39 probes 38 ok / 1 info / 0 defects); the benchmark tables below retain their original build timings.
**Wave 7A landing (ONTC joint FASTQ+BAM recipe BFQ1 on `ca259e0`, 2026-12-30, Blood v0.0.26):** `build/ontzip` **11,515,395 B** sha256 `1378263de00283cb…`; `build/ontzip-linux` **11,572,696 B** static x86-64 ELF sha256 `019cbbab3e05395d…`; `blood check` ok, `blood lint` 0 findings, `blood test --timeout 120` **274/274**, `selftest` 34/34, `make linux` ok, legacy conformance 49/49 (15 legacy, 34 current); joint compact ONTC archive of `demo_tumor.bam` + `samtools fastq -T '*'` FASTQ + `chr20.fna` **107,161,847 B** (`aded78c0…`) = **48.71%** of the strongest per-file pair 219,998,610 B (BAMZ v5 92,390,658 B + xz -9e 127,607,952 B), saving 51.29%; FASTQ member 44 B BFQ1 recipe (kind 6 / recipe 4, zero exceptions).
**Wave 7C landing (ONTC cross-member CRAM recipe CRR1 on `13f6794`, 2026-12-30, measured on Blood v0.0.26):** `build/ontzip` **11,583,107 B** sha256 `3eba740b858c6059…`; `build/ontzip-linux` **11,681,008 B** static x86-64 ELF sha256 `d3791f60cca0fcb2…`; `blood check` ok, `blood lint` 0 findings (1 advice), `blood test --timeout 120` **276/276**, `selftest` 34/34, `make linux` ok, legacy conformance 49/49 (15 legacy, 34 current). Full 16-member ONTC archive with the CRAM recipe **1,610,350,362 B** (`0591251f…`) vs ONTC v2 1,724,511,114 B (`678a5f92…`) = **-114,160,752 B (-6.620%)**; recipe-attributable **-110,500,616 B (-6.408%)**; CRAM member 15 `kind=7 recipe=5` recipe 465,311 B (0.422% of the 110,193,369 B CRAM) referencing member 5 `demo_tumor.bam`; `corpus verify --threads 12` OK 16/16. Old readers fail cleanly (`unknown outer recipe`, exit 1).
**Wave 8C landing (BAMZ v6 AUX_MM predict-from-SEQ on base main `eb79ec7` = Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, 2026-12-31, Blood v0.0.28):** `build/ontzip` **11,400,195 B** sha256 `be044e7e89d7cceb6be052928607436f4d7b729bb20057992621d2cc46f60560`; `build/ontzip-linux` **11,763,872 B** static x86-64 ELF sha256 `4905e9157dd3121f635bfa55e04ad9bcaf2d6016f84dbc2b328579e2daa31086`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **288/288** (287 + 1 net new test), `selftest` 34/34, `make linux` ok, legacy conformance **50/50** (16 legacy, 34 current; new `bamz5` fixture; `docs/conformance/legacy_fixtures.{json,md}` refreshed for `be044e7e89d7cceb…`). BAMZ v6 (`--codec bam2`, payload `BAMZ` version 6; v5 decode-only) adds the AUX_MM `MM6` predict-from-SEQ section with cross-block primary prediction. Same-build 32 MiB 4T `--ref` sizes vs v5: `demo_tumor.bam` 92,390,658 -> **91,470,017 B** (-920,641 B, -0.9965%; 3.2596 bits/base vs 3.2924), `demo_normal.bam` 41,968,443 -> **41,563,780 B** (-404,663 B, -0.9642%; 3.4250 vs 3.4583 b/base), `demo.bam` 30,354,470 -> **30,126,526 B** (-227,944 B, -0.7509%; 3.3742 vs 3.3997 b/base); decoded raw BAM SHA-256 equals v5 (`a1258890…` / `656f95f8…` / `cdb6ed56…`). Tumor AUX_MM 902,745 -> **5,834 B** (raw 70,960 B; token kinds `{0:13525, 2:1465}`, 0 exceptions, 1,119 cross-block primaries), AUX_STRUCT 36,996 -> 13,266 B; normal AUX_MM 472,663 -> 80,196 B (`{0:7154, 1:373, 2:115}`); demo AUX_MM 267,627 B (`{0:3781, 1:2132, 2:719}`). Encode/decode timing and RSS (shared host, ambient load ~10–87; user CPU is the like-for-like comparison): tumor enc 141.56 s / 519.53 s user / 1,543,733,248 B -> 196.18 s / 596.63 s user / 1,591,541,760 B, dec 345.30 s / 1,333.93 s user / 816,742,400 B -> 352.35 s / 1,359.44 s user / 800,899,072 B; normal enc 85.71 s / 253.65 s user / 1,058,242,560 B -> 177.88 s / 264.20 s user / 1,032,175,616 B, dec 300.31 s / 1,149.39 s user / 434,339,840 B -> 307.88 s / 1,184.25 s user / 424,443,904 B; demo enc 71.03 s / 237.42 s user / 2,214,264,832 B -> 127.93 s / 242.82 s user / 1,870,364,672 B, dec 445.98 s / 1,107.41 s user / 835,977,216 B -> 528.54 s / 1,124.21 s user / 824,688,640 B. User CPU +2.3%/+4.2%/+14.8% enc and +1.5%/+3.0%/+1.9% dec (demo/normal/tumor). Old reader `ontzip-base` (v5 sha256 `8494d77e…`) on `tumor.v6.ontz`: verify `ok: 0 failed: 12 first_error: invalid: bam2 container decode failed`, dec `CodecError.Invalid { reason: bam2 container decode failed }`, exit 1, no crash. MM6 corruption: 11/11 mutations on single-block and multi-block small v6 containers + 5/5 on 12-block LZMA tumor (`magic`, `meta_kind`, `prim_oob`, `trunc_sec`, `blob_flip`) all clean exit 1. Multi-block random access on v6: `v6b_1024.ontz` verify 11/11, `get-block` 0..10 concatenated == full decode (7,188 B), `bam2sam` records match `samtools view`, `index build` works; tumor 12-block `verify` passed 12/12 blocks (382,070,490 B, 423,676 ms); tumor `bam2sam`/`get-block` were not completed (standalone block decode is O(container) with cross-block primaries; random-access mechanism verified on the 11-block `v6b_1024.ontz`; details in `docs/SPEC.md` Wave 8C). Full conformance matrix and red-team suites were not re-run for Wave 8C at the time (latest were Wave 7C H2e on `8494d77e…`). Superseded by the H2f verification on `fd59bc10…` and the Wave 9 H2g final verification on `79bc926c…` (68 experiments / 129 entries, 0 failures; red-team 0 serious; see `docs/REDTEAM_WAVE4.md` §13.11).

**Blood v0.0.28 upgrade (2026-12-30, base main `ec03fac`):** `build/ontzip` **11,333,923 B** sha256 `8494d77ee1d0b48f…`; `build/ontzip-linux` **11,699,040 B** static x86-64 ELF sha256 `65082148ce386926…`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **276/276**, `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current), `make linux` ok; `blood pkg update` moved the `verify` pin `5e39bf1d` → `c3b7430d` (`refs/tags/v0.0.28`); `blood rewrite --to 0.0.28 --from 0.0.26` reports 0 files would change (no Blood source edits needed; v0.0.27/v0.0.28 removed/changed APIs and silent changes audited). Encoder outputs are byte-identical to the v0.0.26 build of the same tree on **28/28** A/B fixture/codec cases (auto, `bam2 --ref`, `bam --ref`, `fastq`, `fastq --ref`, `fastq-cons`, `fastq-nn`, `vcf`, `bed`, POD5, FAST5, SLOW5, signal/SCM3, CRAM), decoded bytes identical both ways and raw SHA-256 matching; an 11-member ONTC tiny archive (150,231 B `1a6d72ea…`, verify OK 11/11, deterministic) and corpus encodes (`signal_subset.ontr` auto 56,818,260 B `11f92265…` decode `b647f6ca…`, `chrom_acc_576.pod5` pod5 230,175,242 B `7955860b…` decode `98e2130d…`, `demo.bam` `bam2 --ref chr20.fna` 37,069,172 B decode raw BAM 128,498,002 B, `gm24631_271.fastq.gz` fastq 87,700,166 B `8a86587e…`, decode raw FASTQ `417e1b94…`) are byte-identical too. Previous v0.0.26 build of the same tree (`ec03fac`): `build/ontzip` 11,583,107 B sha256 `3eba740b…`, `build/ontzip-linux` 11,681,008 B sha256 `d3791f60…` (-249,184 B / +18,032 B). Full conformance matrix fresh on `8494d77e…` in H2e (64 experiments / 125 entries / 25 corpora, 0 failures, 0 probe failures, 14 skipped, every entry `build_sha256=8494d77e…`, 34/34 key-size checks match) and all red-team suites fresh on `8494d77e…` (0 serious; corrupt 15 codecs / 27,437 cases, fuzz 20 targets / 1,768 cases, stream 21/21, cross_version 47/47, platform 32/32 with the new ONTC kind 7 `ontc_cram_recipe` probe, audit 39 probes 38 ok / 1 info / 0 defects); on rebased `6379e87` the macOS build is byte-identical `8494d77e…` and `make linux` gives 11,700,128 B sha256 `b2883590…`. All benchmark tables below retain their original build timings.
The final-build provenance table and re-run results are in [Wave 2H2b — final-build provenance and benchmark re-run](#wave-2h2b--final-build-provenance-and-benchmark-re-run-2026-12-28).

**Wave 4 competitor benchmarks + independent verification** (182 entries: 181 PASS / 1 FAIL SPRING on zymo; 245 claims: 242 PASS / 3 FAIL documented) are in `docs/benchmarks/wave4_competitors.md`.

## Corpus

- Signal: `corpora/signal_subset.ontr` — 242 reads, 69,097,518 samples, 138,195,036 raw sample
  bytes (ONTR file 138,208,120 B; 54 B per-read metadata: 16 B read_id + 34 B metadata + 4 B
  `n_samples`). Every 4th read of `corpora/chrom_acc_576.pod5` (966 reads / 282,753,070 samples /
  245,311,232 B POD5).
- FASTQ: `corpora/gm24631_271.fastq.gz` — 3,886 reads, 123,012,560 bases, 246,637,171 raw bytes,
  111,565,984 gzip bytes. Coverage ~0.04x, no read overlap.

## Wave 9C — competitor baselines refresh (2026-12-31, build `fd59bc10…`)

Same-file lossless competitor measurements on the exact corpus files against the Wave 8 H2f
build `build/ontzip` 11,416,851 B sha256 `fd59bc10c94a525dec5eeaaa291aaa54a49bce8cc8bf351cdabd0930ead345fc`
(base main `00d814e`; H2f conformance reference fresh on `fd59bc10…`: 67 experiments / 128 entries
/ 25 corpora, 0 failures, 0 probe failures; every entry `build_sha256=fd59bc10…`). Wave 9C
measurements were taken on that build; the final v1.0.0 build `79bc926c…` (`build/ontzip`
11,466,707 B) has byte-identical codec outputs on all 128 H2f entries, and the H2g conformance
reference on `79bc926c…` is 68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe
failures, 31 skipped (every entry `build_sha256=79bc926c…`). Codec code did not change in
Wave 9C. Full dated tables, per-row commands, round-trip SHA-256 checks, RSS, CPU seconds, load
notes and caveats are in
[docs/benchmarks/specialized_baselines.md](benchmarks/specialized_baselines.md). Sizes are exact;
wall times were measured on a shared host (load ~3–5 for light suites, ~10–30 for heavy shards);
ONTZ rows marked `conf` are H2f conformance runs on `fd59bc10…` (or H2g runs on `79bc926c…`,
identical sizes) at 5-queue load (pessimistic timings); every ONTZ size re-measured fresh in
Wave 9C matched conformance byte-for-byte.

| Corpus (basis) | Strongest competitor (bytes) | Competitor B | ONTZ (bytes) | ONTZ vs competitor | Other same-file rows |
|---|---|---:|---:|---:|---|
| `signal_subset.ontr` (raw int16 138,195,036 B) | FLAC 1.5.0 `-8` | 59,259,707 | **55,669,815** (SF v3 ss_128) | -6.06% | VBZ 59,830,803; bzip2 -9 62,796,885; xz -9e 65,690,368; zstd -22 71,042,005; ONTZ FST2 56,578,012 (-4.53%), SCM3 56,092,001 (-5.35%), SFSH 57,364,988 (-3.20%), auto 56,818,260 |
| `wave2/plasmid_556.pod5` (raw samples 1,308,261,890 B; POD5 file 556,222,416 B) | bzip2 1.0.8 `-9` (raw samples) | 552,311,787 | **498,773,529** (SF v3 plasmid_v3, full POD5) | -9.69% | FLAC -8 553,602,435; VBZ 553,997,927; xz -9e 570,384,252; zstd -22 608,477,607; ONTZ SF fast64 502,486,508 (-9.02%), SCM3 511,722,541 (-7.35%), FST2 516,167,464 (-6.54%), SFSH 529,901,363 (-4.06%) |
| `chrom_acc_576.pod5` (raw 565,506,140 B; file 245,311,232 B) | FLAC 1.5.0 `-8` (raw samples) | 242,558,776 | **226,750,552** (SF chrom_128, full POD5) | -6.52% | VBZ 244,780,185; bzip2 -9 256,618,289; xz -9e 268,095,156; zstd -22 288,690,528; ONTZ SCM3 230,175,242 (-5.11%), FST2 231,325,124 (-4.63%), SFSH 234,621,882 (-3.27%) |
| `wave4/corpus/hg002_paw71238_10.pod5` (raw 1,107,300,586 B; file 479,362,680 B) | FLAC 1.5.0 `-8` (Wave 4) | 474,217,583 | 480,002,959 (verbatim fallback) | +1.22% (ONTZ loses) | VBZ fresh 478,084,019; ONTZ stores VBZ blobs verbatim when the writer is not byte-identical to pod5 0.3.48 |
| `gm24631_271.fastq.gz` (raw FASTQ 246,637,171 B) | SPRING arm64 `-c -l -g` 1T | 85,078,528 | **76,417,107** (FQZ10 4T, conf) | -10.18% | CoLoRd 90,024,164; xz -9e 94,992,092; zstd -22 96,890,094; bzip2 -9 97,740,233; ONTZ FQZ4 v2 85,626,905 (+0.64%), FQZ1 87,700,166 (+3.08%); FQZcomp FAIL |
| `wave2/zymo_gut_200k.fastq.gz` (raw 711,760,223 B) | CoLoRd 1.2.1 4T `-q org` | 183,765,563 | **155,009,073** (FQZ10 4T, conf) | -15.65% | SPRING FAIL (207,489,536 B, header corruption); FQZcomp 202,400,446 PASS; xz -9e 205,155,160; zstd -22 209,193,546; ONTZ FQZ4 v2 180,514,770 (-1.77%), FQZ1 291,056,612 |
| `wave2/bact_16s_barcode05.fastq` (raw 1,039,248,644 B) | CoLoRd 1.2.1 4T `-q org` | 310,677,608 | **270,169,721** (FQZ10 4T, conf) | -13.04% | SPRING 348,765,696; xz -9e 360,344,952; zstd -22 357,919,190; bzip2 -9 410,849,028; ONTZ FQZ5 304,824,907 (-1.88%), FQZ4 v2 351,038,892; FQZcomp FAIL |
| `wave2/demo_tumor.bam` (raw BAM 382,070,490 B; file 207,601,904 B) | CRAM v3.1 L9 8T (samtools 1.25, `chr20.fna`) | 109,797,818 (1T 109,816,454) | **91,470,017** (BAMZ v6 `bam2 --ref` 4T, conf) | -16.69% vs 8T | xz -9e 131,842,660; zstd -22 135,386,191; bzip2 155,178,903; BGZF L9 197,811,734; BAMZ v6 no-ref 99,533,344; BAMZ v1 `--ref` 109,754,801; native CRAM 109,229,271 (-0.53% vs CRAM L9, SAM output) |
| `wave2/demo_normal.bam` (raw 163,501,549 B; file 90,012,452 B) | CRAM v3.1 L9 1T | 48,047,386 | **41,563,780** (BAMZ v6 `bam2 --ref` 4T, conf) | -13.49% | xz -9e 59,390,020; zstd -22 61,168,050; BGZF L9 85,914,903; BAMZ v6 no-ref 45,720,809; BAMZ v1 `--ref` 48,523,856 |
| `wave2/demo.bam` (raw 128,498,002 B; file 69,977,139 B) | CRAM v3.1 L9 1T (ref `demo.fasta`) | 53,724,892 | **30,126,526** (BAMZ v6 `bam2 --ref` 4T, conf) | -43.92% | xz -9e 45,048,384; zstd -22 46,532,130; bzip2 52,737,677; BGZF L9 66,486,188; BAMZ v6 no-ref 32,298,310; BAMZ v1 `--ref` 39,582,837 |
| `wave2/giab_hg001_happy.vcf.gz` (raw VCF 1,160,380,574 B; BGZF 102,304,634 B) | xz 5.8.5 `-9e -T1` | 56,619,740 | **20,599,877** (VCF4 4T, Wave 12B fresh) | -63.62% | bgzip -l 9 90,302,885; zstd -22 64,257,056; bzip2 64,891,703; gzip -9 92,187,037; VCF4 is 4.97× smaller than the distributed BGZF |
| `wave4/corpus/hg002_sv_tier1_v0.6.vcf.gz` (raw 154,770,760 B; .vcf.gz 25,738,211 B) | xz -9e | 14,598,048 | **9,795,367** (VCF4 4T, Wave 12B fresh) | -32.90% | zstd -19 16,030,030; gzip -9 22,303,256; bgzip -9 23,018,991 |
| `wave4/corpus/hg002_sup_wf_sv.vcf.gz` (raw 546,000,094 B; .vcf.gz 44,040,868 B) | xz -9e | 24,333,120 | **19,668,485** (VCF4 4T, Wave 12B fresh) | -19.17% | zstd -19 27,675,858; gzip -9 37,606,172; bgzip -9 41,499,980 |
| `wave4/bed/giab_hg001_happy.bed` (raw 166,794,900 B) | xz -9e | 25,268,968 | **10,745,826** (BEDZ v2 4T, fresh) | -57.47% | zstd -22 31,684,183; zstd -19 31,688,298; bgzip -9 33,064,966; gzip -9 41,036,094; bzip2 -9 46,271,947 |
| `wave4/corpus/chrom_acc_pba15156_pileup_A0.bed.gz` (raw BED 417,539,127 B) | xz -9e | 29,643,984 | **7,134,583** (BEDZ v2 4T, fresh) | -75.93% | zstd -22 38,908,757; zstd -19 38,688,528; bgzip -9 46,429,258; gzip -9 53,898,405 |
| `wave4/fast5/PAF27096_pass_d9de0dac_0.fast5` (149,411,680 B) | slow5tools 1.5.0 `f2s -c zstd -s ex-zd` (BLOW5 output) | 97,463,774 | **93,610,396** (F5Z2 4T, fresh) | -3.95% | zstd -19 98,152,261; xz -9e 98,907,320; bzip2 99,473,597; ONTZ F5Z3 92,943,292 (conf); ONTZ outputs byte-exact FAST5, slow5tools outputs BLOW5 |
| `wave4/slow5/paf_zstd_svb.blow5` (97,491,274 B) | slow5tools `view -c zstd -s ex-zd` | 97,463,774 | **91,908,126** (B5Z3 4T, conf) | -5.70% | B5Z2 fresh 92,604,020; zstd -19 97,492,967; gzip -9 97,520,421; slow5tools `-s svb-zd` reproduces the input file byte-for-byte |
| `wave4/corpus/uhr_rna004_20k.blow5` (719,411,836 B) | slow5tools `view -c zstd -s ex-zd` | 697,617,910 | **644,903,446** (B5Z3 4T, conf) | -7.56% | B5Z2 655,761,223; generic gzip/bzip2/zstd/xz cannot shrink this VBZ-compressed BLOW5 (gzip 719,628,861 B) |
| ONTC 16-member archive (raw input 2,600,545,666 B) | tar + xz `-9e -T4` (archive-level); best per-file sum 1,954,565,469 B | 2,340,288,064 | **1,588,552,216** (ONTC v2, H2g reproduction on `79bc926c…`) | -32.12% vs tar+xz; -18.73% vs per-file sum | tar+gzip -9 2,359,151,303; tar+zstd -19 -T4 2,342,583,675; ONTC create 2,828.46 s real / 4,330.75 s user, max RSS 2,013,151,232 B; full 16-member verify not re-run in H2f (Wave 7C/8D verified 16/16) |

**Not installed / failures (Wave 9C).** Genozip was not installed (commercial, not open source;
no Homebrew formula; no row claimed). FQZcomp v4.6 (built from source with QMAX 64→128 and
`-msse2` removed) passes only on zymo (202,400,446 B) and **FAILS** on any corpus with a read
>65,535 bp: gm (202/3,886 reads; 84,842,587 B encode, 0 B decode), 16S (1/334,571 reads, 66,189 bp;
326,047,729 B encode, 219,954,660 B decode vs 1,039,248,644 B expected), plasmid_basecalls
(26/203 reads, max 686,205 bp; 3,707,614 B encode, 0 B decode). SPRING on zymo is **not lossless**
(207,489,536 B, 38,118/200,000 headers corrupted, decoded 711,755,334 vs 711,760,223 B). CoLoRd
segfaults on `plasmid_basecalls.fastq` (exit 139, 1.15 s). ONTZ on hg002 POD5 is a verbatim
fallback, not SCM3 compression.

## Signal baselines

| Codec | Bytes | B/sample | bits/sample | Ratio | Enc MB/s | Dec MB/s | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| Raw int16 | 138,195,036 | 2.0000 | 16.000 | 1.00x | — | — | — | — |
| POD5 VBZ (sum of `pod5.vbz_compress_signal`) | 59,830,803 | 0.8659 | 6.927 | 2.31x | 1,023.2 (harness) | 1,119.5 (harness) | 511.3 MiB (Python) | PASS (sha256) |
| Delta+zigzag order-0 entropy (bound) | — | 0.8371 | 6.697 | 2.39x | — | — | — | — |
| Oracle dwell-mean segmentation H0 (bound, k=3.0) | — | 0.7714 | 6.171 | 2.59x | — | — | — | — |
| Causal floor (Signal D analysis) | — | ~0.82–0.83 | ~6.55–6.62 | ~2.4x | — | — | — | — |
| Noise floor at σ = 12.5 (`0.5·log2(2πeσ²)`) | — | ~0.71 | ~5.7 | ~2.8x | — | — | — | — |

Commands: `~/.local/ontzip-venv/bin/python tools/analyze_signal.py corpora/chrom_acc_576.pod5`
(full file); `./tools/sig_explore corpora/signal_subset.ontr` (delta bound);
`./tools/sig_explore2 corpora/signal_subset.ontr` (oracle dwell-mean);
`experiments/sig-fast/tools/predict4` and `model2_15` (causal floor);
`tools/bench.sh baselines --skip-slow` (VBZ harness row).

Full POD5 file: 245,311,232 B for 282,753,070 samples = 0.8676 B/sample; VBZ sum = 244,780,185 B
(0.8657 B/sample, 6.926 bits/sample). VBZ is already near the order-0 entropy of first differences
(6.70 bits/sample).

## FASTQ baselines

| Codec | Bytes | Ratio vs raw | bits/base | Enc time | Dec time | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---|
| gzip (original .fastq.gz) | 111,565,984 | 2.21x | 7.247 | — | — | — | — |
| gzip -9 | 111,431,629 | 2.21x | 7.247 | 47.4 s (ref) / 61.96 s wall | 0.86 s | 1.4 MiB | PASS (sha256) |
| zstd -1 | 117,798,039 | 2.09x | 7.661 | 0.42 s (ref) / 0.44 s wall | 0.21 s | 13.0 MiB | PASS (sha256) |
| zstd -3 | 113,685,781 | 2.17x | 7.393 | 0.91 s (ref) / 0.99 s wall | 0.25 s | 43.1 MiB | PASS (sha256) |
| zstd -19 | 98,851,859 | 2.49x | 6.428 | 142.4 s | — | 235.3 MB | — |
| zstd --ultra -22 | 96,890,094 | 2.55x | 6.301 | 244 s | — | 1.01 GB | — |
| Columnar split + zstd -19 | 94,117,881 | 2.62x | 6.120 | — | — | — | — |
| FASTQ entropy floor (bound) | ~85.9–86.0 MB | ~2.87x | ~5.59 | — | — | — | — |

Commands:
```
gzip -dc corpora/gm24631_271.fastq.gz | /usr/bin/time -l zstd -19 -T1 -c | wc -c
gzip -dc corpora/gm24631_271.fastq.gz | /usr/bin/time -l zstd --ultra -22 -T1 -c | wc -c
gzip -dc corpora/gm24631_271.fastq.gz | /usr/bin/time -l gzip -9 -c | wc -c
tools/bench.sh baselines --verify        # harness: gzip-9, zstd-1, zstd-3, VBZ MATCH
```
Columnar split = seq 28,704,894 + qual 65,304,597 + hdr 108,390 B. Harness single-thread speeds
(raw bytes / wall s): gzip-9 enc 4.0 / dec 286.0 MB/s; zstd-3 enc 250.0 / dec 978.9 MB/s; zstd-1
enc 556.1 / dec 1,168.3 MB/s. zstd-19, zstd-22, and columnar-zstd-19 were NOT RUN in the harness
(slow); their byte counts are from the reference runs above.

## Specialized baselines (measured 2026-12-26)

Domain-specific compressors on the same corpora, all PASS SHA-256 round-trip and independently
re-verified by the verification thread (`docs/benchmarks/specialized_baselines.md`,
`docs/benchmarks/specialized_results.json`). Wall times were measured under heavy shared
load (loadavg 30–288); CPU times and byte counts are the reliable figures.
**Wave 9C update (2026-12-31):** the same files were re-measured on build `fd59bc10…`; competitor
byte counts below are updated where they changed (CoLoRd 4T gm 90,024,164 B; CoLoRd zymo
183,765,563 B and 16S 310,677,608 B; fresh htslib BGZF/CRAM rows; bzip2 -9 POD5), and full current
tables with fresh timings are in [docs/benchmarks/specialized_baselines.md](benchmarks/specialized_baselines.md)
and the Wave 9C section below. Timing columns retain the 2026-12-26 run unless noted.

### Signal — raw int16 samples (138,195,036 B, 69,097,518 samples)

| Codec | Bytes | B/sample | bits/sample | Ratio | Enc MB/s (wall) | Dec MB/s (wall) | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| **FLAC 1.5.0 `-8`** | **59,259,707** | **0.8576** | **6.8610** | **2.33x** | 31.4 | 185.4 | 2.7 MiB | PASS (sha256) |
| zstd 1.6.0 `-19 -T1` | 72,118,275 | 1.0437 | 8.3497 | 1.92x | 1.2 | 693.5 | 224.3 MiB | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` | 71,042,005 | 1.0281 | 8.2251 | 1.95x | 0.2 | 445.7 | 840.6 MiB | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` | 84,730,503 | 1.2262 | 9.8100 | 1.63x | 7.3 | 247.3 | 7.6 MiB | PASS (sha256) |
| gzip 487.40.2 `-9` | 85,876,641 | 1.2428 | 9.9427 | 1.61x | 6.6 | 234.4 | 1.4 MiB | PASS (sha256) |
| zstd 1.6.0 `-3 -T1` (context) | 81,450,369 | 1.1788 | 9.4302 | 1.70x | 53.6 | 331.7 | 45.2 MiB | PASS (sha256) |

Commands: `tools/bench.sh run --corpus signal_raw --threads 1 --category specialized` with
`flac -8 --force-raw-format --endian=little --sign=signed --channels=1 --bps=16 --sample-rate=5000 -c -`,
`zstd -19 -T1 -c -`, `zstd --ultra -22 -T1 -c -`, `bgzip -l 9 -c`, `gzip -9 -c` (raw int16
extracted in memory from `signal_subset.ontr`; no decompressed file written to disk).

- FLAC `-8` is the strongest specialized signal baseline: 59,259,707 B = 6.8610 bits/sample =
  2.33x, 0.95% smaller than VBZ (59,830,803 B). FLAC sample rate is STREAMINFO metadata only
  (4000 vs 5000 gives identical size).
- ONTZ comparisons: SF v3 is **9.90% below FLAC -8** on plasmid (498,773,529 B) and **6.06%
  below** on ONTR (55,669,815 B); SCM3 64M 56,092,001 B is **5.35% below FLAC -8** (6.25% below
  VBZ); SEDG 8M 56,273,581 B is 5.04% below; `signal-speed` 57,364,988 B is 3.2% below; `auto`
  8M 56,818,260 B is 4.1% below; `signal-rice` 58,399,679 B is 1.45% below. Historical SCM1:
  single-block 56,071,332 B was 5.38% below FLAC -8 (6.28% below VBZ), 64M 56,113,986 B was
  5.3% below.
- zstd `--ultra -22` is required for level 22 (without `--ultra` zstd silently clamps to 19 and
  emits the 72,118,275 B stream); zstd -22 is 19.9% larger than FLAC -8; `bgzip -l 9` is 43.0%
  larger and gzip -9 44.9% larger; bzip2 -9 is 62,796,885 B (+6.0% vs FLAC -8) and xz -9e
  65,690,368 B (+10.9%) (Wave 9C fresh, same sizes as the 2026-12-26 run).

### FASTQ — `corpora/gm24631_271.fastq.gz` (246,637,171 raw B, 123,012,560 bases)

| Codec | Threads | Bytes | B/base | bits/base | Ratio | Enc MB/s (wall) | Dec MB/s (wall) | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **SPRING arm64 `-c -l -g`** | 1 | **85,078,528** | **0.6916** | **5.5330** | **2.90x** | 3.3 | 4.2 | 591 MiB | PASS (sha256) |
| CoLoRd 1.2.1 `-q org -p memory` | 4 | 90,024,164 | 0.7318 | 5.8546 | 2.74x | 0.6 | 3.1 | 347.6 MiB | PASS (sha256) |
| CoLoRd 1.2.1 `-q org -p memory` | 8 | 90,024,196 | 0.7318 | 5.8546 | 2.74x | 1.0 | 5.4 | 347.7 MiB | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` | 1 | 101,482,702 | 0.8250 | 6.5998 | 2.43x | 11.8 | 462.4 | 8.4 MiB | PASS (sha256) |

Commands: `tools/bench.sh stream --corpus fastq --category specialized` with
`spring-arm64 -c -i corpora/gm24631_271.fastq.gz -o archive.spring -g -l -t 1 -w ...`,
`colord-arm64 compress-ont -q org -p memory -t {4,8} corpora/gm24631_271.fastq.gz archive.colord`,
`bgzip -l 9 -c` (gzip/zstd FASTQ baselines are in the table above).

- SPRING is the strongest specialized FASTQ baseline: 85,078,528 B = 5.5330 bits/base = 2.90x,
  matching the independent verification thread's 1T measurement exactly.
- Honest ONTZ comparison: default 8 MiB FQZ1 87,700,166 B is **+3.1% vs SPRING** (but 424 MB/s
  1T / 26.5 MB RSS vs SPRING 4.2 MB/s / 591 MiB); FQZ10 is **-10.18% vs SPRING** (76,417,107 B; FQZ9 77,103,847 B historical, -9.37%);
  FQZ4 v2 64M 85,626,905 B is +0.64% vs SPRING; FQZ4 v1 (cm) single-block 81,940,062 B is
  **-3.7% vs SPRING** (historical/decode-only); FQZ3 single-block 84,083,787 B is -1.2% vs SPRING.
- CoLoRd lossless quality requires `-q org` (default `-q 4-avg` is lossy and was not used);
  independent 1T default `-p balanced` measured 90,024,178 B (18 B smaller; same 5.8546
  bits/base). CoLoRd uses multiple threads internally even at `-t 1`. **Wave 9C (2026-12-31)**
  re-measured CoLoRd 4T at **90,024,164 B** on the same file (fresh 37.2 s enc / 5.9 s dec,
  830/414 MiB RSS; 8T row retained from 2026-12-26) and measured the generic competitors on the
  same file: xz -9e 94,992,092 B, zstd -22 96,890,094 B, bzip2 -9 97,740,233 B, zstd -19
  98,851,859 B; FQZcomp v4.6 FAILs on gm (84,842,587 B, 202/3,886 reads >65,535 bp).
- SPRING RSS differs between the harness stream run (591.0/591.2 MiB) and independent
  verification (337.9/355.2 MiB); bytes, ratio, CPU times and round-trip agree. gzip compressed
  SHA-256 is non-deterministic (Apple gzip writes MTIME when stdin is a pipe); size and decoded
  SHA-256 match.
- Aligned reads (BAM/CRAM): Wave 9C re-measured on the same files (2026-12-31) — CRAM v3.1
  level 9 is the strongest competitor at **109,816,454 / 48,047,386 / 53,724,892 B** on
  demo_tumor / demo_normal / demo (8T tumor 109,797,818 B; 47.1% / 46.6% / 23.2% smaller than
  the distributed BAMs), CRAM v3.1 default 110,211,163 / 48,205,856 / 53,936,826 B, BGZF level 9
  197,811,734 / 85,914,903 / 66,486,188 B, BGZF default 207,540,374 / 90,012,472 / 69,977,147 B
  (fresh htslib 1.25; see Wave 9C section). ONTZ current sizes: BAMZ v6 `--codec bam2 --ref`
  **91,470,017 / 41,563,780 / 30,126,526 B** (-16.69% / -13.49% / -43.92% vs CRAM v3.1 L9; conf
  timings, see Wave 9C), BAMZ v1 `--codec bam --ref` 109,754,801 / 48,523,856 / 39,582,837 B
  (old Wave 2 range-coded containers 107,038,839 / 47,425,190 / 38,859,980 B still decode), and
  native CRAM v3.1 (`--codec cram --ref`) 109,229,271 B on tumor (-0.53% vs CRAM L9 from BAM;
  SAM output). See "Wave 2 codec results", "Wave 2C — BAMZ v3 and native CRAM v3.1", and the
  Wave 9C section below.

## Final signal leaderboard (locked 2026-12-26 14:30 UTC)

> **Historical locked snapshot (2026-12-26).** Current `--codec signal` / `--signal-mode max`
> dispatch is SEDG (< 24 MiB) / SCM3 (>= 24 MiB): **SCM3 64M 56,092,001 B = 6.4942 b/s**
> (-6.25% vs VBZ, -5.35% vs FLAC -8), SCM3 32M 56,143,543 B, SCM3 8M 56,307,718 B. SCM1 rows
> below are historical/decode-only (never emitted by the CLI).

| Rank | Codec / mode | Bytes | B/sample | bits/sample | vs VBZ | Ratio | Enc MB/s | Dec MB/s | Peak RSS | Round-trip |
|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 1 | **SCM1 single-block** (integrated-signal, conformance) | **56,071,340** | **0.8115** | **6.4918** | **−6.28%** | **2.4649x** | 64.5–65.3 | 56.0–65.7 | 418–533 MB | PASS 9/9, rank 1 |
| 2 | SCM1 64M (2 blocks, `--codec signal`) | 56,113,986 | 0.8121 | 6.4968 | −6.21% | 2.463x | 60.6 (1T) / 108.9 (4T) | 51.1 (1T) / 111.6 (4T) | 737.7 MB (bench) | OK |
| 3 | SCM1 32M (4 blocks, `--codec signal`) | 56,206,151 | 0.8134 | 6.5075 | −6.06% | 2.459x | 60.4 / 175.3 | 51.8 / 199.0 | 810.4 MB (bench) | OK |
| 4 | **SEDG 8M** (16 blocks, `--codec signal` default) | **56,273,581** | **0.8144** | **6.5152** | **−5.95%** | **2.456x** | 86.0 (1T) / 289.7 (4T) | 90.1 (1T) / 258.4 (4T) | 685.2 MB (bench); 51.9/58.6 MB streaming 4T | OK, SHA-256 matches |
| 5 | SEDG single-block experiment (`sig-edge`) | 56,221,896 | 0.8137 | 6.5093 | −5.95% | 2.458x | 92.8 | 100.0 | 410.7 MB | PASS 9/9 |
| 6 | SLVL levels single-block experiment (`sig-levels`) | 56,229,696 | 0.8138 | 6.5102 | −6.02% | 2.46x | 84.2 | 72.6 | 499.4 MB | PASS 9/9 |
| 7 | SLVL levels 64M (2 blocks, `--codec signal-levels`) | 56,250,698 | 0.8141 | 6.5120 | −5.98% | 2.457x | 63.7 / 141.3 | 69.3 / 137.5 | 770.2 MB (bench) | OK |
| 8 | SLVL levels 8M (16 blocks, `--codec signal-levels`) | 56,655,076 | 0.8199 | 6.5591 | −5.31% | 2.439x | 61.5 / 252.3 | 70.9 / 198.0 | 707.2 MB (bench) | OK |
| 9 | SKAL kalman experiment (`sig-kalman`, legacy decode) | 56,266,923 | 0.8143 | 6.514 | −5.96% | 2.46x | 94.5 | 108.0 | 411.6 MB | PASS 9/9 |
| 10 | **SDW1 dwell** (`--codec auto` default / `signal-fast`) | **56,818,260** | **0.8223** | **6.5783** | **−5.04%** | **2.432x** | 154.6 (1T) / 382.0 (4T) | 363.6 (1T) / 1002.7 (4T) bench; 485.4 / 1681.5 spine; ~642 MB/s 1T locked streaming | 666.4 MB (bench); 59.6 MB conformance | OK, SHA-256 matches |
| 11 | SFST rice (`--codec signal-rice`) | 58,399,679 | 0.8452 | 6.7614 | −2.39% | 2.367x | 114.6 / 499.8 | 179.1 / 826.4 | 689.9 MB (bench) | OK |
| 12 | SFSH rANS compact (`--codec signal-speed`) | 57,364,988 | 0.8302 | 6.6420 | −4.12% | 2.409x | 170.2 / 530.8 | 495.1 / 876.1 (bench); 602.4 (1T) / 2103.6 (4T) report; 704 MB/s 1T / 2.64–2.92 GB/s 8T streaming (2 MiB) | 674.4 MB (bench); 33.5 MB 1T / 52.6–61.1 MB 8T streaming | OK, SHA-256 matches |
| 13 | SFSH Rice (`--codec signal-speed-rice`) | 58,911,689 | 0.8526 | 6.8207 | −1.54% | 2.346x | 379.1 / 1288.0 | 475.4 / 1641.0 (bench); 704.0 (1T) / 2383.9 (4T) report | 676.2 MB (bench) | OK |
| 14 | Signal D rANS experiment (`sig-fast`) | 56,854,889 | 0.8228 | 6.5826 | −4.97% | 2.431x | 140.7 | 161.1 | 538.6 MB | true |
| 15 | Signal D Rice experiment (`sig-fast`) | 58,415,428 | 0.8454 | 6.7632 | −2.37% | 2.366x | 155.2 | 279.3 | 461.7 MB | true |
| 16 | ONTZ DELTA fallback | 73,281,262 | 1.0608 | 8.484 | +22.5% | 1.886x | 136.3 / 672.7 | 299.4 / 632.7 | 585.3 MB (bench) | OK |
| 17 | ONTZ STORE | 138,209,256 | 2.0002 | 16.002 | +131% | 1.000x | 753.9 / 528.4 | 500.8 / 578.3 | 565.2 MB (bench) | OK |

Commands:
```sh
./build/ontzip bench --codec signal --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal --block-size 32M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal --block-size 64M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec auto --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal-fast --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal-rice --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal-levels --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal-levels --block-size 64M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal-speed --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip bench --codec signal-speed-rice --block-size 8M --threads 4 corpora/signal_subset.ontr
./build/ontzip enc --codec signal --block-size 8M --threads 4 corpora/signal_subset.ontr /tmp/sig8.ontz
./build/ontzip info /tmp/sig8.ontz
./build/ontzip dec --threads 4 /tmp/sig8.ontz - | sha256sum   # b647f6ca… matches corpus
tools/conformance.sh --experiment integrated-signal           # historical: 56,071,340 B, 6.492 b/s, rank 1
tools/conformance.sh --experiment sig-edge
tools/conformance.sh --experiment sig-levels
tools/conformance.sh --experiment sig-kalman
tools/conformance.sh --experiment sig-dwell
tools/conformance.sh --experiment sig-speed
```
- `--codec signal` / `--signal-mode max` dispatches to **SEDG** for blocks < 24 MiB and **SCM3**
  for blocks ≥ 24 MiB (`SCM_MIN_BLOCK = 25165824`). Payload magic verified: 8M container starts
  `SEDG`, 64M container starts `SCM3`. `--codec signal-edge` / `--signal-mode edge` selects SEDG;
  `--codec signal-scm` / `--signal-mode scm` are aliases for max mode (SEDG/SCM3; SCM1 remains
  decodable but is never emitted by the CLI).
- `--codec auto` on ONTR = `signal-fast` (dwell `SDW1`): 56,818,260 B = 6.5783 bits/sample =
  5.04% below VBZ; conformance `integrated-cli-auto-4t` 56,818,260 B, enc 322.0 / dec 884.6 MB/s,
  RSS 59.6 MB, 9/9 PASS; 1T decode ~642 MB/s (locked; bench 485.4, streaming 553 measured here).
- Historical SCM1 single-block payload 56,071,332 B (experiment bench) / 56,071,340 B
  (conformance adds 8 B length prefix) = 0.8115 B/sample = 6.4918 bits/sample = 2.4649x =
  6.28% below VBZ; SCM1 64M 56,113,986 B / 32M 56,206,151 B are historical/decode-only.
- Current SCM3: 64M (2 blocks, mode 0) **56,092,001 B** = 6.4942 bits/sample (-6.25% vs VBZ,
  -5.35% vs FLAC -8; dec 185 MB/s pre-v3 / 345 MB/s v3 1T); 32M (4 blocks) **56,143,543 B** =
  6.5002 bits/sample; 8M (16 blocks) **56,307,718 B** = 6.5192 bits/sample (dec 166 MB/s pre-v3
  / 256 MB/s v3 1T).
- SEDG 8M: 16 blocks, 56,273,581 B, payload 56,272,509 B, ratio 2.456x; first block seq=0
  offset=16 raw=8,870,376 comp=3,629,421 crc=505f1555; footer valid. Historical SCM1 64M:
  2 blocks, 56,113,986 B, payload 56,113,810 B, ratio 2.463x.
- SFSH speed modes: `signal-speed` 57,364,988 B (6.642 bits/sample, 2.409x) at 1T dec 602.4 MB/s
  bench / 658–704 MB/s streaming (perf patch: 2 MiB blocks 704 MB/s devnull, 658 MB/s pipe), 4T
  2103.6 MB/s bench / 2.64 GB/s devnull streaming, 8T 2.64–2.92 GB/s at 2 MiB blocks (3.46 GB/s
  devnull observed under lower load); `signal-speed-rice` 58,911,689 B (6.821 bits/sample,
  2.346x) at 1T dec 704.0 MB/s, 4T 2383.9 MB/s. Streaming RSS 1T 33.5 MB (8 MiB), 8T 2 MiB
  52.6–61.1 MB devnull / 51.1–60.9 MB pipe (1 MiB 56.8–64.1 MB devnull / 50.6–53.1 MB pipe).
- Hardware CRC32C (`src/checksum_hw.c`, 4-way PMULL/PCLMUL): 14.1 GB/s from Blood (15.7 GB/s
  standalone) vs 6.3 GB/s `std.hash`; ~4–5% end-to-end streaming decode gain. `bench --breakdown`
  on `signal-speed`: `codec_decode` 777.0 MB/s, `comp_crc32c` 6323.9 MB/s, `raw_crc32c`
  6278.8 MB/s, `raw_xxh64` 13555.1 MB/s.
- Streaming decode (`dec --threads 8` on `signal-speed` containers, perf patch applied to
  `src/io.blood` + `src/checksum.blood`): 2 MiB devnull 2.92 GB/s at 52.6–61.1 MB RSS, pipe
  2.64 GB/s at 51.1–60.9 MB; 1 MiB devnull 2.95 GB/s at 56.8–64.1 MB, pipe 2.60 GB/s at
  50.6–53.1 MB; 1T 2 MiB 704 MB/s devnull / 658 MB/s pipe at 13.6–14.7 MB; 4T 2 MiB 2.64 GB/s
  devnull / 2.36 GB/s pipe at 49.6–62.1 MB; 4M/8M 8T devnull 1.70/1.73 GB/s at 45–52/60 MB.
  The patch trades ~6–11% devnull throughput at 8T for 12–20 MB lower RSS and +9–14% pipe
  throughput (channel pipeline + raw-buffer pool + initial_inflight 1M/2M = 8, 4M/8M = 3;
  max_inflight 1M = 10, 2M = 8, 4M/8M = 3; pure-Blood `xxh64_u2` ~24.5 GB/s vs `std.hash`
  ~13.6–14.4 GB/s). All measured streaming RSS values are ≤ 64.1 MB (61.1 MiB); 2 MiB is the
  recommended fast config.
- Signal D experiment single-block rANS 56,854,889 B = 0.8228 B/sample = 6.5826 bits/sample =
  4.97% below VBZ; Rice 58,415,428 B = 6.7632 bits/sample = 2.37% below VBZ.

## Final FASTQ leaderboard (locked 2026-12-26 14:30 UTC)

> **Historical locked snapshot (2026-12-26).** FQZ4 v1 (cm) rows are historical/decode-only;
> current best FASTQ codec is FQZ10 (`--codec fastq-nn`, FQZ9 magic/version; Wave 6A)
> **76,417,107 B = 4.9697 b/base** (-10.18% vs SPRING, -22.70% vs zstd -19); FQZ9
> 77,103,847 B = 5.0144 b/base is historical, and current `--codec fastq --block-size 64M`
> emits FQZ4 v2 **85,626,905 B**. See Wave 2G3, Wave 6A and Wave 2H2b provenance below.

| Rank | Codec / mode | Bytes | Ratio vs raw | bits/base | vs zstd -19 | vs gzip -9 | Enc MB/s | Dec MB/s | Peak RSS | Round-trip |
|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 1 | **fq-cm** (experiment binary) | **81,940,054** | **3.010x** | **5.3289** | **−17.11%** | **−26.47%** | 4.0 | 3.3 | 1.29 GB | PASS 12/12, rank 1 |
| 2 | **FQZ4 (cm) single-block** (integrated-fastq) | **81,940,062** | **3.010x** | **5.3289** | **−17.11%** | **−26.47%** | 3.5* (3.3–4.0) | 3.4* (3.3) | 1.44 GB | PASS 12/12, rank 2 |
| 3 | FQZ4 v1 (cm) 64M (4 blocks, `--codec fastq`) | 82,311,743 | 2.996x | 5.3531 | −16.73% | −26.13% | 3.31 | 2.86 | — | OK, SHA-256 matches |
| 4 | FQZ4 v1 (cm) 32M (8 blocks, `--codec fastq`) | 82,764,716 | 2.980x | 5.383 | −16.27% | −25.73% | 2.6 | 2.1 | — | OK, SHA-256 matches |
| 5 | FQZ4 v1 (cm) 16M (15 blocks, `--codec fastq`) | 83,059,897 | 2.969x | 5.402 | −15.98% | −25.46% | 1.4 / 5.1 (4T) | 2.4 / 4.0 (4T) | 3.03 GiB (bench) | OK, SHA-256 matches |
| 6 | **FQZ3 single-block** (integrated-fastq, fallback) | **84,083,787** | **2.93x** | **5.468** | **−14.9%** | **−24.5%** | 44.5* (48–56) | 52.4* | 1.29 GB | PASS 12/12 |
| 7 | FQZ3 64M (4 blocks, old build) | 85,036,759 | 2.900x | 5.530 | −14.0% | −23.7% | 38.9 / 73.5 | 54.9 / 146.7 | 2385.0 MB (bench) | OK |
| 8 | FQZ3 32M (8 blocks, old build) | 85,690,004 | 2.878x | 5.573 | −13.3% | −23.1% | 37.3 / 73.0 | 60.2 / 144.3 | 1950.1 MB (bench) | OK |
| 9 | FQZ3 16M (15 blocks, old build) | 86,521,250 | 2.851x | 5.627 | −12.5% | −22.4% | 34.3 / 68.4 | 62.0 / 156.2 | 1688.5 MB (bench); 274 MB streaming | OK |
| 10 | fq-compete FQZ2 (integrated decode-only) | 85,225,679 | 2.893x | 5.543 | −13.8% | −23.5% | 114–119 | 214–236 | 1.26 GB | PASS 12/12 |
| 11 | **FQZ1 8M default** (30 blocks, `--codec fastq`/`auto`) | **87,700,166** | **2.812x** | **5.703** | **−11.3%** | **−21.3%** | 158.1 (1T) / 500.9 (4T) | 362.0 (1T) / 657.3 (4T) bench; 424.1 (1T) / 785.4 (4T) clean harness; 308 (1T) / 578 (4T) locked streaming; 374.8 / 615.6 conformance | 1230.5 MB (bench); 26.5–58.9 MB streaming | OK, SHA-256 matches |
| 12 | fq-columnar FQZ1 single-block experiment | 86,179,820 | 2.862x | 5.605 | −12.8% | −22.7% | 156–168 | 373–389 | 800 MB (in-memory) / 548 MB (conformance) | PASS 12/12 |
| 13 | fq-dict prototype (not integrated) | 90,563,210 | 2.72x | 5.890 | −8.4% | −18.7% | 47.5* | 55.7* | 1.02 GB | PASS 12/12 |
| 14 | zstd --ultra -22 | 96,890,094 | 2.55x | 6.301 | −2.0% | −13.1% | — | — | 1.01 GB | — |
| 15 | zstd -19 | 98,851,859 | 2.49x | 6.428 | — | −11.3% | — | — | 235.3 MB | — |
| 16 | gzip -9 | 111,431,629 | 2.21x | 7.247 | +12.7% | — | 4.0 | 286.0 | 1.4 MiB | PASS (sha256) |
| 17 | ONTZ DELTA fallback | 221,202,753 | 1.115x | 14.385 | +123.8% | +98.5% | 160.0 / 584.6 | 289.9 / 679.5 | 1400.9 MB (bench) | OK |

Note: rows 3–5 are FQZ4 v1 (cm) containers from the locked 2026-12-26 Wave 2 leaderboard; the
current `--codec fastq --block-size 64M` path uses FQZ4 v2 (static rANS) and produces
85,626,905 B on gm24631 (5.5687 b/base, 2.880x, 4 blocks, 4T; see Wave 3 Track B and Wave 4).

Commands:
```sh
gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-cm/fq_cm encode | experiments/fq-cm/fq_cm decode | shasum -a 256
tools/conformance.sh --experiment fq-cm
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 8M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 16M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 32M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 64M --threads 4 -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip enc --codec fastq --block-size 8M --threads 4 - /tmp/fq8.ontz
./build/ontzip info /tmp/fq8.ontz
./build/ontzip dec --threads 4 /tmp/fq8.ontz - | shasum -a 256   # 417e1b94… matches corpus
tools/conformance.sh --experiment fq-overlap
tools/conformance.sh --experiment fq-compete
tools/conformance.sh --experiment fq-columnar
```
- Dispatch: `--codec fastq` / `auto` uses **FQZ1** for blocks < 16 MiB (default 8 MiB streaming
  path) and **FQZ4 v2** (static rANS, same `FQZ4` magic version 2) for blocks ≥ 16 MiB
  (`OVL_THRESHOLD = 16_777_216`) on template-header inputs, with FQZ3/columnar fallback for
  non-template/non-conforming inputs. Payload magic verified: 8M container starts `FQZ1`, 16M
  container starts `FQZ4` version 2; FQZ4 v1 (cm) and FQZ3 remain decodable; FQZ3 is the
  fallback path. FQZ2 (`fq-compete`) remains decodable but is no longer emitted.
- FQZ4 (cm) single-block breakdown: headers 95,263 + sequence 25,872,482 (1.6826 b/base) +
  quality 55,972,279 (3.6401 b/qual) + 30 B framing = 81,940,054 B (experiment binary);
  integrated-fastq 81,940,062 B includes the 8 B raw_len prefix. 16M 83,059,897 B (15 blocks,
  bench 1T 1.4/2.4, 4T 5.1/4.0 MB/s, 3.03 GiB RSS at loadavg 46.6); 32M 82,764,716 B (8 blocks,
  enc 96 s / dec 117 s 1T); 64M 82,311,743 B (FQZ4 v1 (cm), 4 blocks, enc 74.4 s = 3.31 MB/s,
  dec 86.1 s = 2.86 MB/s, SHA-256 exact). Speed 3.3–4.0 MB/s, RSS 1.29–1.44 GB.
- FQZ3 single-block breakdown (fallback/decode): hdr 99,756 + len 10,422 + seq 27,363,137
  (1.7795 b/base) + qual 56,610,436 (3.6816 b/qual) + 48 B header = 84,083,787 B (experiment
  84,083,779 B). FQZ3 at 8 MiB loses 122,831 B vs FQZ1 (87,830,174 vs 87,707,343 codec bytes)
  and is slower (54/61 vs 154/343 MB/s) with higher RSS; FQZ3 16M/32M/64M rows (86,521,250 /
  85,690,004 / 85,036,759 B) are from the pre-FQZ4 build and remain as fallback reference.
- FQZ1 8M: 30 blocks, 87,700,166 B, payload 87,698,198 B, ratio 2.812x; first block seq=0
  offset=16 raw=8,507,689 comp=3,026,492 crc=d3b7c375; footer valid. Single-block experiment
  86,179,820 B = 5.6046 bits/base = 12.8% below zstd -19 = 22.8% below gzip -9; breakdown
  hdr 90,915 + seq 28,136,167 + qual 57,952,690 + 48 B. Streaming 1T dec 308 MB/s, 4T 578 MB/s
  (locked; clean harness 424.1 / 785.4 MB/s), RSS 26.5–58.9 MB; conformance 1T 374.8 / 4T
  615.6 MB/s, 26.9 / 58.9 MB.
- fq-cm / FQZ4: experiment binary 81,940,054 B = 5.3289 bits/base = 17.11% below zstd -19,
  15.43% below zstd -22, 26.47% below gzip -9, 3.7% below SPRING; enc 4.0 / dec 3.3 MB/s, RSS
  1.29 GB, 12/12 PASS, rank 1. Integrated as FQZ4 (`src/fastq/cm_*.blood`): 81,940,062 B
  (8 B prefix), enc 3.5* / dec 3.4* MB/s, RSS 1.44 GB, 12/12 PASS, rank 2. < 80 MB not reached
  (best 81.94 MB; causal floor ~82.0–82.14 MB). FQZ4 hardening (4 trap classes fixed in
  `cm_codec.blood` + `cm_smix.blood`; malformed input fails `CodecError.Invalid { reason:
  "fastq cm" }`; 6 regression tests in `tests/fastq_cm_tests.blood`) leaves bytes unchanged:
  81,940,062 B integrated / 81,940,054 B experiment; 64M CLI 82,311,743 B (FQZ4 v1 (cm)); conformance `fq-cm`
  + `integrated-fastq` PASS 12/12; FQZ4 payload fuzz 1,455/1,455 clean_fail, 0 traps.
- fq-compete: 85,225,679 B = 5.543 bits/base = 13.8% below zstd -19; breakdown hdr 99,756 +
  len 10,422 + seq 28,097,662 (1.8273 b/base) + qual 57,017,811 (3.7080 b/qual); conformance
  109.7 / 207.1 MB/s, 1.26 GB, 12/12 PASS.

## Phase 2/3 targets and floor analysis (honest accounting)

User's Phase 2 targets: **signal < 45 MB / < 5.2 bits/sample; FASTQ < 80 MB**. Both are **not
reached**; the measured floors on this corpus are above the targets.

### Signal

| Bound / result | bits/sample | Bytes | MB |
|---|---:|---:|---:|
| Target | 5.2000 | 44,913,386 | 44.91 |
| Free segmentation + free sigma (held-out) | 5.1693 | 44,648,224 | 44.65 |
| Free segmentation + free sigma q=0.5 (in-sample) | 5.1146 | 44,175,771 | 44.18 |
| Free segmentation + 8-bucket sigma side info (held-out) | **5.4547** | **47,113,278** | **47.11** |
| Free segmentation + sigma + len + delta level (held-out) | 6.8301 | 58,992,870 | 58.99 |
| Explicit dwell decomposition (range) | 6.73–6.83 | 58.1–59.0 MB | — |
| **Best causal codec: SCM1** | **6.4918** | **56,071,332** | **56.07** |
| SEDG 8M container | 6.5152 | 56,273,581 | 56.27 |
| POD5 VBZ baseline | 6.9271 | 59,830,803 | 59.83 |

- The free-side-info noise floor is 5.11–5.17 bits/sample (44.2–44.6 MB), just below 45 MB, but
  it gives the decoder oracle dwell segmentation, levels, slopes, and per-dwell sigma for free.
  Paying only for the per-dwell sigma bucket (8 buckets, 0.2854 bits/sample) raises the cost to
  **5.4547 bits/sample = 47.11 MB**, already above the 45 MB target. Paying for the dwell
  structure (lengths 0.4545 bits/sample, steps 0.9209 bits/sample) gives ~6.73–6.83 bits/sample
  (58.1–59.0 MB).
- Best causal codec SCM1 is 6.4918 bits/sample (56,071,332 B), ~1.29 bits/sample (~11.2 MB) above
  the 5.2 target and within ~0.04 bits/sample of the best causal floor measured across Signals
  A/B/D/E/F. The gap is the dwell/step structure cost, not the noise.
- Rejected ideas with numbers: edge mask + jump delta best causal 6.6079 (T=30, W=8); edge split
  on Kalman residuals 6.5138–6.5170 vs direct 6.5045; multi-tap LPC AR2/AR4 6.6192/6.6179
  (LPC1–4 57.33–57.53 MB); bit-plane split 6.5267 / 56,629,139 B; per-read MAD 6.6135–6.8167
  (per-read Rice 6.8256, per-read rANS 6.6236, read-MAD context 6.5488 vs 6.5469); ADC mod-4/8/16
  comb KL 0.037, causal gain 0.0045–0.0133 bits/sample, table overhead +634 KB over 16 blocks;
  AR(1) 6.5055–6.5290; detrending no gain; context mixing 56,631,361 B; adaptive 56,816,705 B;
  larger contexts 56.15–56.31 MB; pb=12/14 worse net; GSF 6.60–6.63; two-pass explicit dwell
  7.66 bits/sample.

### FASTQ

| Bound / result | bits/base | Bytes | MB |
|---|---:|---:|---:|
| Target | 5.2027 | 80,000,000 | 80.00 |
| Measured causal floor (brotli seq + mixed qual + hdr + len) | 5.3417 | 82,138,269 | 82.14 |
| **Best codec: FQZ4 (cm) single-block** | **5.3289** | **81,940,062** | **81.94** |
| fq-cm experiment binary | 5.3289 | 81,940,054 | 81.94 |
| FQZ4 v1 (cm) 64M container | 5.3531 | 82,311,743 | 82.31 |
| FQZ3 single-block (fallback) | 5.468 | 84,083,787 | 84.08 |
| SPRING arm64 (specialized baseline) | 5.5330 | 85,078,528 | 85.08 |
| fq-compete FQZ2 | 5.543 | 85,225,679 | 85.23 |
| FQZ1 single-block | 5.605 | 86,179,820 | 86.18 |
| FQZ1 8M container (default) | 5.703 | 87,700,166 | 87.70 |
| zstd -19 | 6.428 | 98,851,859 | 98.85 |
| gzip -9 | 7.247 | 111,431,629 | 111.43 |

- Measured causal floor: brotli `-q 11 --large_window=30` sequence 26,052,719 B (1.6943 bits/base)
  + validated context-mixed quality 3.6418 bits/qual (55,998,623 B) + header floor 78,575 B +
  lengths 8,352 B = **82,138,269 B = 82.14 MB**, 2.14 MB above 80 MB. Static-model floor is
  ~85.0–85.2 MB. FQZ4's adaptive coder beats the held-out estimate: sequence 25,872,482 B
  (1.6826 b/base, 180,237 B below brotli) + quality 55,972,279 B (3.6401 b/qual, 26,344 B below
  the held-out estimate) + headers 95,263 B + 30 B framing = 81,940,054 B, 198,215 B below the
  82.14 MB estimate; the causal floor is therefore ~82.0–82.14 MB.
- Reaching 80 MB with the brotli sequence would require quality ≤ 3.5028 bits/qual (best causal
  3.6401; bidirectional bound 3.1415 is not causally achievable by tested schemes); with the
  mixed quality it would require sequence ≤ 1.5593 bits/base (best measured 1.6826). < 80 MB is
  not reached: best 81.94 MB, 1.94 MB above 80 MB.
- Overlap is dead at 0.04x coverage: exact matches ≥ 30 bp cover 8.18% of bases; mismatch-tolerant
  14.13% at ~75–80% identity; FASTQ E measured LZ best −48,151 B vs order-8 (8 MiB) / −86,283 B
  (16 MiB) and +399,479 B worse than order-10; canonical k=21 distinct 79.6%, De Bruijn unitig
  bound 2.61 bits/base; RC adds only ~0.1–0.2 MB.
- Quality: order-2 held-out 3.7134 bits/qual; best single context `prev1,prev2,base,hp8` 3.6801;
  context mixing (p1,p2,p_bh,p3,p5) 3.6418; homopolymer-conditioned deltas 3.860–3.874 lose; RLE
  loses (bases 1.9234, quals 3.7326); position quartiles lose.
- Sequence: order-8 held-out 1.8170; order-10 held-out 1.7634 (27.116 MB); brotli 1.6943; xz -9e
  1.7486; zstd -19 1.8260 (no newlines).

### Phase 3 speed targets

- Signal ≥ 500 MB/s single-thread decode: **met** by `signal-speed` (SFSH rANS): 602.4 MB/s bench
  1T, 658–704 MB/s streaming 1T (2 MiB blocks: 704 MB/s devnull, 658 MB/s pipe), 612–704 MB/s
  range; `signal-speed-rice` 704.0 MB/s 1T. High-compression modes are slower: SCM1 56–66 MB/s,
  SEDG 90–100 MB/s, dwell 364–485 MB/s.
- Signal ≥ 2.5 GB/s parallel decode: **met** by `signal-speed` at 8T: bench 2.49–3.46 GB/s
  (2492.5 MB/s measured, earlier 2651/3107); streaming with the perf patch at 2 MiB blocks:
  2.92 GB/s devnull at 52.6–61.1 MB RSS and 2.64 GB/s pipe at 51.1–60.9 MB (1 MiB: 2.95 GB/s
  devnull at 56.8–64.1 MB, 2.60 GB/s pipe at 50.6–53.1 MB; 3.46 GB/s devnull observed under
  lower load); 4T 2 MiB 2.64 GB/s devnull / 2.36 GB/s pipe; 4M/8M 8T devnull 1.70/1.73 GB/s.
  All measured streaming RSS values are ≤ 64.1 MB (61.1 MiB).
- FASTQ ≥ 300–600 MB/s single-thread decode: FQZ1 8M default 1T dec 308–375 MB/s (bench 362.0,
  clean harness 424.1, conformance 374.8), 4T 578–646 MB/s (clean harness 785.4); FQZ3
  single-block 48–56 MB/s; FQZ4 3.3–4.0 MB/s.
- Hardware CRC32C 14.1 GB/s from Blood (15.7 GB/s standalone); ~4–5% streaming decode gain;
  pure-Blood `xxh64_u2` ~24.5 GB/s vs `std.hash` ~13.6–14.4 GB/s.

## Wave 2 corpora and baselines (measured 2026-12-26 21:22Z+)

Wave 2 expanded the corpus to high-coverage FASTQ, real aligned BAMs with a reference, and a
native `.pod5` (workspace 2.9 GB < 4.8 GB cap). All Wave 2 baselines PASS SHA-256 round-trip
except SPRING on `zymo_gut_200k.fastq.gz` (header corruption, documented below). Raw data:
`experiments/bench/results.json`; full handoff: `docs/benchmarks/wave2_baselines.md`.

### Wave 2 corpora

| Corpus | Bytes | Content |
|---|---:|---|
| `corpora/wave2/zymo_gut_200k.fastq.gz` | 284,634,034 gz (711,760,223 raw) | Zymo gut mock, 200,000 reads, 317,695,885 bases, mean 1,588.5 bp, 8 bacteria ~20x+ coverage |
| `corpora/wave2/bact_16s_barcode05.fastq` | 1,039,248,644 | 16S amplicon, 334,571 reads, 512,598,331 bases, mean 1,532.1 bp, extreme coverage |
| `corpora/wave2/demo_tumor.bam` | 207,601,904 | ONT chr20 aligned BAM, 14,990 records, 224,493,646 bases, SAM 502,302,551 B |
| `corpora/wave2/demo_normal.bam` | 90,012,452 | ONT chr20 aligned BAM, 7,642 records, 97,084,654 bases, SAM 214,747,664 B |
| `corpora/wave2/demo.bam` | 69,977,139 | ONT chr6/chr20/chrM aligned BAM, 6,632 records, 71,428,107 bases, SAM 168,655,732 B |
| `corpora/wave2/chr20.fna` | 65,518,244 | GRCh38 chr20 reference (md5 `b18e6c53…`) |
| `corpora/wave2/demo.fasta` | 238,627,688 | chr6/chr20/chrM reference for `demo.bam` |
| `corpora/wave2/plasmid_556.pod5` | 556,222,416 | native POD5, 208 reads, 654,130,945 samples, 1,308,261,890 raw int16 B |
| `corpora/chrom_acc_576.pod5` | 245,311,232 | native POD5, 966 reads, 282,753,070 samples, 565,506,140 raw int16 B |

### Wave 2 FASTQ baselines

#### `zymo_gut_200k.fastq.gz` (711,760,223 raw B, 317,695,885 bases, 200,000 records)

| Codec | Threads | Bytes | B/base | bits/base | Ratio | Enc MB/s (wall) | Enc CPU s | Dec MB/s (wall) | Dec CPU s | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **CoLoRd 1.2.1 `-q org -p memory`** | 4 | **183,765,563** | **0.5784** | **4.6275** | **3.87x** | 6.8 | 171.95 | 20.3 | 33.21 | 462.4 MiB | PASS (sha256) |
| SPRING arm64 `-c -l -g` | 1 | 207,489,536 | 0.6531 | 5.2248 | 3.43x | 17.0 | 39.87 | 10.8 | 58.66 | 440.0 MiB | **FAIL (header corruption)** |
| gzip 487.40.2 `-9` | 1 | 273,403,797 | 0.8606 | 6.8847 | 2.60x | 15.1 | 44.18 | 736.2 | 0.94 | 1.4 MiB | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` | 1 | 282,121,447 | 0.8880 | 7.1042 | 2.52x | 13.5 | 51.58 | 805.1 | 0.85 | 7.9 MiB | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` | 1 | 209,193,546 | 0.6585 | 5.2680 | 3.40x | 0.78 | 798.82 | 890.9 | 1.08 | 1.39 GiB | PASS (sha256) |
| zstd 1.6.0 `-19 -T1` (Wave 9C) | 1 | 214,795,549 | 0.6759 | 5.4088 | 3.31x | 1.1 | 437.31 | 575.5 | 1.01 | 221.1 MiB | PASS (sha256) |
| xz 5.8.5 `-9e -T1` (Wave 9C) | 1 | 205,155,160 | 0.6458 | 5.1661 | 3.47x | 0.9 | 606.16 | 46.4 | 8.61 | 673.5 MiB | PASS (sha256) |

- **SPRING is NOT lossless on `zymo_gut_200k.fastq.gz`**: decode exits 0 but 38,118 of 200,000
  header lines differ (`hac@v4.2.0` → `hac2v4.2.0` / `hac4v4.2.0` / `hac0v4.2.0`; all 200,000
  zymo headers contain an internal `@`), decoded SHA-256 `3f8df98b…` vs raw `4fb5bda6…`, decoded
  length 711,755,334 vs 711,760,223 B (−4,889 B); sequence/`+`/quality lines are byte-identical.
  Root cause is SPRING's ID compression (`src/id_compression/src/id_compression.cpp`) with
  variable token counts across UUID hex runs; `-l` is required (default mode rejects reads >
  MAX_READ_LEN; zymo max 4,963 bp). Recorded as FAIL; not a valid lossless baseline. The
  strongest lossless specialized baseline on zymo is **CoLoRd 183,765,563 B** (4.6275 bits/base,
  3.87x; Wave 9C re-measured 183,765,563 B with fresh 38.0 s enc / 16.4 s dec, 967/474 MiB RSS).
  16S headers have no internal `@` (0 of 334,571), so SPRING round-trips there. Wave 9C also
  measured xz -9e **205,155,160 B** (5.1661 bits/base, smallest generic on zymo) and zstd -19
  **214,795,549 B** (5.4088 bits/base).
- zstd -22 on zymo is 209,193,546 B (5.2680 bits/base, 3.40x, PASS): 13.8% smaller than gzip -9
  (273,403,797 B), 25.9% smaller than BGZF -l 9 (282,121,447 B), 13.8% larger than CoLoRd
  (183,765,563 B), and 0.8% larger than SPRING's invalid 207,489,536 B. zstd -22 enc CPU 798.82 s
  (0.89 MB/s CPU), dec CPU 1.08 s (660 MB/s CPU), RSS 1.39 GiB.

#### `bact_16s_barcode05.fastq` (1,039,248,644 raw B, 512,598,331 bases, 334,571 records)

| Codec | Threads | Bytes | B/base | bits/base | Ratio | Enc MB/s (wall) | Enc CPU s | Dec MB/s (wall) | Dec CPU s | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **CoLoRd 1.2.1 `-q org -p memory`** | 4 | **310,677,608** | **0.6061** | **4.8487** | **3.35x** | 20.8 | 175.05 | 39.5 | 32.48 | 1.92 GiB (enc) / 483.2 MiB (dec) | PASS (sha256) |
| SPRING arm64 `-c -l` | 1 | 348,765,696 | 0.6804 | 5.4431 | 2.98x | 17.2 | 60.23 | 12.9 | 80.18 | 720.3 MiB | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` | 1 | 357,919,190 | 0.6982 | 5.5860 | 2.90x | 0.70 | 1364.84 | 836.4 | 1.43 | 1.51 GiB | PASS (sha256) |
| zstd 1.6.0 `-19 -T1` (Wave 9C) | 1 | 401,314,963 | 0.7829 | 6.2632 | 2.59x | 1.0 | 829.26 | 538.9 | 1.53 | 223.7 MiB | PASS (sha256) |
| xz 5.8.5 `-9e -T1` (Wave 9C) | 1 | 360,344,952 | 0.7030 | 5.6238 | 2.88x | 0.8 | 1249.97 | 73.8 | 14.07 | 672.2 MiB | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` | 1 | 492,040,937 | 0.9599 | 7.6792 | 2.11x | 12.5 | 79.95 | 680.8 | 1.47 | 7.6 MiB | PASS (sha256) |
| gzip 487.40.2 `-9` | 1 | 503,139,806 | 0.9816 | 7.8524 | 2.07x | 7.2 | 140.05 | 361.5 | 2.41 | 1.4 MiB | PASS (sha256) |

- SPRING round-trips on 16S (PASS sha256; 16S headers have no internal `@`), confirming the zymo
  failure is specific to headers with internal `@`. CoLoRd is the strongest lossless baseline on
  16S: 310,677,608 B = 4.8487 bits/base = 3.35x, 10.9% smaller than SPRING (348,765,696 B) and
  36.9% smaller than BGZF (492,040,937 B). CoLoRd encoder RSS is 1.92 GiB on 16S (extreme
  coverage; decoder 483.2 MiB). BGZF -l 9 is 2.2% smaller than gzip -9 on 16S (492.0 vs 503.1 MB).
  Wave 9C re-measured CoLoRd at **310,677,608 B** (fresh 58.5 s enc / 31.1 s dec, 1,964/483 MiB
  RSS) and measured xz -9e **360,344,952 B** (5.6238 bits/base) and zstd -19 **401,314,963 B**
  (6.2632 bits/base) on 16S.
- zstd -22 on 16S is 357,919,190 B (0.6982 B/base, 5.5860 bits/base, 2.90x, PASS): 2.6% larger
  than SPRING, 27.3% smaller than BGZF -9; enc CPU 1364.84 s (0.76 MB/s CPU), dec CPU 1.43 s
  (729 MB/s CPU), RSS 1.51 GiB.

### Wave 2 aligned BAM / CRAM v3.1 baselines (samtools 1.25)

All rows PASS SHA-256 round-trip (decoded SAM SHA-256 == original SAM SHA-256, byte-exact
length). `samtools view -@ 0` = single-threaded. CRAM files are CRAM v3.1 (magic `CRAM\x03\x01`).
`bam-orig` is the as-distributed BGZF BAM (verified by hashing `samtools view <bam>`).

#### `demo_tumor.bam` (chr20, 14,990 records, 224,493,646 bases, ref `chr20.fna`)

| Codec | Bytes | Ratio vs orig | bits/base | Enc MB/s | Dec MB/s | Enc CPU s | Dec CPU s | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **CRAM v3.1 level 9** | **109,816,454** | **1.89x** | **3.913** | 34.3 | 144.2 | 5.79 | 1.02 | 404.9 MiB | PASS (sha256) |
| CRAM v3.1 default | 110,211,163 | 1.88x | 3.927 | 71.3 | 174.7 | 2.79 | 0.94 | 406.4 MiB | PASS (sha256) |
| BGZF level 9 (`-O bam,level=9`) | 197,811,734 | 1.05x | 7.049 | 11.0 | 194.9 | 18.48 | 0.87 | 8.5 MiB | PASS (sha256) |
| BGZF default (`samtools view -b`) | 207,540,374 | 1.00x | 7.396 | 43.6 | 196.9 | 4.65 | 0.86 | 8.6 MiB | PASS (sha256) |
| Original BAM (as distributed) | 207,601,904 | 1.00x | 7.398 | — | — | — | — | — | PASS (sha256) |

#### `demo_normal.bam` (chr20, 7,642 records, 97,084,654 bases, ref `chr20.fna`)

| Codec | Bytes | Ratio vs orig | bits/base | Enc MB/s | Dec MB/s | Enc CPU s | Dec CPU s | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **CRAM v3.1 level 9** | **48,047,386** | **1.87x** | **3.959** | 41.2 | 186.9 | 2.17 | 0.38 | 266.3 MiB | PASS (sha256) |
| CRAM v3.1 default | 48,205,856 | 1.87x | 3.972 | 80.8 | 179.7 | 1.08 | 0.40 | 262.4 MiB | PASS (sha256) |
| BGZF level 9 | 85,914,903 | 1.05x | 7.080 | 11.5 | 196.3 | 7.74 | 0.37 | 9.4 MiB | PASS (sha256) |
| BGZF default | 90,012,472 | 1.00x | 7.417 | 44.5 | 176.6 | 1.99 | 0.42 | 10.0 MiB | PASS (sha256) |
| Original BAM (as distributed) | 90,012,452 | 1.00x | 7.417 | — | — | — | — | — | PASS (sha256) |

#### `demo.bam` (chr6/chr20/chrM, 6,632 records, 71,428,107 bases, ref `demo.fasta`)

| Codec | Bytes | Ratio vs orig | bits/base | Enc MB/s | Dec MB/s | Enc CPU s | Dec CPU s | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **CRAM v3.1 level 9** | **53,724,892** | **1.30x** | **6.017** | 30.8 | 144.7 | 2.25 | 0.42 | 389.9 MiB | PASS (sha256) |
| CRAM v3.1 default | 53,936,826 | 1.30x | 6.041 | 57.8 | 141.4 | 1.17 | 0.42 | 381.2 MiB | PASS (sha256) |
| BGZF level 9 | 66,486,188 | 1.05x | 7.447 | 10.9 | 139.7 | 6.31 | 0.38 | 10.4 MiB | PASS (sha256) |
| BGZF default | 69,977,147 | 1.00x | 7.838 | 46.6 | 185.9 | 1.48 | 0.31 | 10.6 MiB | PASS (sha256) |
| Original BAM (as distributed) | 69,977,139 | 1.00x | 7.837 | — | — | — | — | — | PASS (sha256) |

- CRAM v3.1 is the strongest aligned-read baseline: 46.9% smaller than the distributed BAM on
  `demo_tumor.bam` (110,211,163 vs 207,601,904 B; level 9 109,816,454 B = 47.1% smaller), 46.4%
  on `demo_normal.bam` (48,205,856 vs 90,012,452 B; level 9 48,047,386 B = 46.6% smaller), and
  22.9% on `demo.bam` (53,936,826 vs 69,977,139 B; level 9 53,724,892 B = 23.2% smaller).
  `demo.bam` has 1,910 secondary + 941 supplementary records and chr6/chrM reads, so its CRAM
  ratio is lower.
- BGZF level 9 saves only 4.7–5.0% vs the distributed BAM; default `samtools view -b` is within
  ±0.01% of the distributed size. `samtools view -l 9` is a library filter, not compression
  level; use `-O bam,level=9` / `-O cram,version=3.1,level=9`.
- **Wave 9C update (2026-12-31):** the byte counts in the three tables above are updated to the
  fresh same-file htslib 1.25 re-measurement on build `fd59bc10…` (CRAM L9 109,816,454 / 48,047,386
  / 53,724,892 B, 8T tumor 109,797,818 B; CRAM default 110,211,163 / 48,205,856 / 53,936,826 B;
  BGZF default 207,540,374 / 90,012,472 / 69,977,147 B; BGZF L9 197,811,734 / 85,914,903 /
  66,486,188 B); timing/RSS columns retain the 2026-12-26 run and fresh Wave 9C timings are in the
  Wave 9C section. Current ONTZ BAMZ v6 `bam2 --ref` sizes are **91,470,017 / 41,563,780 /
  30,126,526 B** (-16.69% / -13.49% / -43.92% vs CRAM v3.1 L9).

### Wave 2 POD5 signal baselines

All rows PASS SHA-256 round-trip (decoded raw int16 samples SHA-256 == samples SHA-256,
byte-exact length). VBZ = sum over reads of `pod5.vbz_compress_signal`; FLAC/zstd receive
concatenated raw int16 samples streamed from the `.pod5` (no raw file on disk).

#### `plasmid_556.pod5` (208 reads, 654,130,945 samples, 1,308,261,890 raw int16 bytes)

| Codec | Bytes | B/sample | bits/sample | Ratio vs raw | Enc MB/s (wall) | Dec MB/s (wall) | Enc CPU s | Dec CPU s | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **bzip2 1.0.8 `-9`** (Wave 9C) | **552,311,787** | **0.8443** | **6.7548** | **2.37x** | 12.9 | 34.2 | 66.83 | 32.31 | 7.4 MiB | PASS (sha256) |
| FLAC 1.5.0 `-8` | 553,602,435 | 0.8463 | 6.7705 | 2.36x | 90.4 | 272.1 | 12.14 | 4.38 | 2.66 MiB | PASS (sha256) |
| POD5 VBZ (sum) | 553,997,927 | 0.8469 | 6.7754 | 2.36x | 549.3 | 547.4 | 2.34 | 2.36 | 2.81 GiB (Python) | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` | 608,477,607 | 0.9302 | 7.4417 | 2.15x | 0.94 | 484.2 | 1275.34 | 2.01 | 2.00 GiB | PASS (sha256) |

#### `chrom_acc_576.pod5` (966 reads, 282,753,070 samples, 565,506,140 raw int16 bytes)

| Codec | Bytes | B/sample | bits/sample | Ratio vs raw | Enc MB/s (wall) | Dec MB/s (wall) | Enc CPU s | Dec CPU s | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **FLAC 1.5.0 `-8`** | **242,558,776** | **0.8578** | **6.8628** | **2.33x** | 77.3 | 272.8 | 6.28 | 1.62 | 2.61 MiB | PASS (sha256) |
| bzip2 1.0.8 `-9` (Wave 9C) | 256,618,289 | 0.9076 | 7.2606 | 2.20x | 19.8 | 37.7 | 27.76 | 14.87 | 7.4 MiB | PASS (sha256) |
| POD5 VBZ (sum) | 244,780,185 | 0.8657 | 6.9256 | 2.31x | 492.2 | 521.1 | 1.13 | 1.07 | 1.00 GiB (Python) | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` | 288,690,528 | 1.0211 | 8.1680 | 1.96x | 0.68 | 617.4 | 716.59 | 1.17 | 1.30 GiB | PASS (sha256) |

- `chrom_acc_576.pod5` VBZ sum 244,780,185 B matches the Wave 1 SPEC number exactly (0.8657
  B/sample, 6.9256 bits/sample); the POD5 file itself is 245,311,232 B (0.8676 B/sample).
- FLAC -8 is 0.91% smaller than VBZ on `chrom_acc_576` (242,558,776 vs 244,780,185 B) and 0.07%
  smaller on `plasmid_556` (553,602,435 vs 553,997,927 B). `plasmid_556.pod5` is 556,222,416 B on
  disk (VBZ sum is 0.40% smaller than the file). **Wave 9C (2026-12-31):** bzip2 -9 is the
  smallest raw-stream competitor on `plasmid_556` at **552,311,787 B** (0.8443 B/sample, 6.7548
  bits/sample), 0.23% smaller than FLAC -8 and 0.30% smaller than VBZ (fresh 101.1 s enc / 38.3 s
  dec, 7.4 MiB RSS); FLAC -8 remains smallest on `chrom_acc_576` (bzip2 -9 256,618,289 B is 5.8%
  larger than FLAC).
- VBZ RSS is the Python process peak (includes numpy+pod5 and mmap of the `.pod5`): 2.81 GiB for
  `plasmid_556.pod5`, 1.00 GiB for `chrom_acc_576.pod5` (each measured in its own harness
  invocation); FLAC/zstd RSS is the native child process (2.6 MiB for FLAC).
- zstd -22 on `chrom_acc_576` raw int16 is 288,690,528 B (1.0211 B/sample, 8.1680 bits/sample,
  1.96x, PASS): 19.0% larger than FLAC -8 (242,558,776 B) and 17.9% larger than VBZ
  (244,780,185 B); enc CPU 716.59 s (0.79 MB/s CPU), dec CPU 1.17 s (483 MB/s CPU), RSS 1.30 GiB.
  This matches the Wave 1 signal_raw ordering (zstd -22 71,042,005 B vs FLAC 59,259,707 B).
- zstd -22 on `plasmid_556` raw int16 is 608,477,607 B (0.9302 B/sample, 7.4417 bits/sample,
  2.15x, PASS): 9.9% larger than FLAC -8 (553,602,435 B) and 9.8% larger than VBZ
  (553,997,927 B); enc CPU 1275.34 s (1.03 MB/s CPU), dec CPU 2.01 s (650 MB/s CPU), RSS 2.00 GiB.

### Wave 2 add-on: Parquet+zstd and VCF baselines

Parquet (pyarrow 22.0.0) is a generic columnar container (dictionary/RLE/delta + zstd), not a
domain codec; VCF is a lossy variant summary (differences from a reference only), not a lossless
raw-read/signal format. **Correction: pyarrow's default zstd level is 1, not 3** (verified:
default == explicit level 1 on both tables; explicit L3 is smaller). Scripts:
`experiments/vcf-parquet/scripts/parquet_vcf.py`, `parquet_l3.py`; R4 independent comparison:
`docs/reports/track-r4-vcf-parquet.md`; full tables in `docs/benchmarks/wave2_baselines.md`.

**Parquet+zstd on FASTQ `gm24631_271.fastq.gz`** (3,886 records, 123,012,560 bases, 246,637,171
raw B; columns `name`, `seq`, `qual`; round-trip verified by reconstructing exact FASTQ bytes,
SHA-256 match):

| Encoding | Bytes | bits/base | Ratio | Write s |
|---|---:|---:|---:|---:|
| Parquet zstd default (level 1) | 114,635,137 | 7.4552 | 2.15x | 0.41–0.76 |
| Parquet zstd explicit level 3 | 108,567,322 | 7.0606 | 2.27x | 1.10 |
| Parquet zstd level 19 | 94,730,482 | 6.1607 | 2.60x | 176–181 |
| Parquet zstd level 19, no dict on seq/qual | 94,844,119 | 6.1681 | 2.60x | 177–182 |
| Parquet zstd default (L1), no dict on seq/qual | 114,638,640 | 7.4554 | 2.15x | 2.1–2.6 |

- ONTZ FQZ9 77,103,847 B (5.0144 b/base) is 18.6% smaller than Parquet zstd L19 and 32.7%
  smaller than Parquet default L1; ONTZ FQZ4 v2 64M 85,626,905 B is 9.6% / 25.3% smaller; ONTZ
  FQZ1 8M 87,700,166 B is 7.4% / 23.5% smaller; ONTZ FQZ3 84,083,787 B is 11.2% smaller than
  Parquet L19; historical FQZ4 v1 single-block 81,940,062 B was 13.5% smaller. Parquet L19 is 2.2% smaller than raw
  zstd -22 (96,890,094 B) and 0.65% larger than the Wave 1 custom columnar experiment
  (94,117,881 B); Parquet default L1 is 2.9% larger than gzip -9 (111,431,629 B). Peak RSS
  851.7 MiB. R4 on the 100 MB subset (1,506 reads, 49,856,930 bases): Parquet L3 tuned
  43,949,754 B (7.052 b/base), L9 41,278,289 B, L19 38,777,876 B (6.222 b/base, 42.05 s), L19
  4 MB pages 38,564,645 B; ONTZ FQZ4 64M 34,759,096 B (5.577 b/base, 3.94 s) is 10.4% smaller
  and 10.7x faster to write; ONTZ FQZ1 35,518,405 B (5.699 b/base, 0.33 s) is 8.4% smaller and
  127x faster.

**Parquet+zstd on BAM `demo_tumor.bam`** (14,990 records, 224,493,646 bases, SAM 502,302,551 B,
BAM 207,601,904 B; columns `qname, flag, rname, pos, mapq, cigar, rnext, pnext, tlen, seq, qual,
aux`; round-trip verified by reconstructing exact SAM bytes, SHA-256 `6dfe71de…` match):

| Encoding | Bytes | bits/base | Ratio vs BAM | Write s |
|---|---:|---:|---:|---:|
| Parquet zstd default (level 1) | 176,376,081 | 6.2853 | 1.177x | 0.77–2.29 |
| Parquet zstd explicit level 3 | 156,880,220 | 5.5905 | 1.324x | 1.63 |
| Parquet zstd level 19 | 130,075,867 | 4.6354 | 1.596x | 311.98 |
| Parquet zstd default (L1), no dict on long cols | 176,340,029 | 6.2840 | 1.177x | 2.98 |

- Parquet zstd L19 is 37.3% smaller than the original BAM and 34.2% smaller than BGZF level 9
  (197,811,852 B), but 18.4% larger than CRAM v3.1 level 9 (109,816,467 B), 21.5% larger than
  ONTZ BAMZ `--ref` (107,038,839 B), and 13.3% larger than ONTZ BAMZ no-ref (114,758,168 B).
  Parquet default L1 is 15.0% smaller than the original BAM and 60.6% larger than CRAM v3.1 L9.
  Peak RSS 982.6 MiB. R4 tuned writer: L3 156,851,031 B (5.5895 b/base, 2.42 s), L9 157,763,144 B
  (non-monotonic: larger than L3), snappy 318,240,290 B, split meta 13,069,065 B + seq+qual
  117,007,619 B = 130,076,684 B; L19 130,076,336 B (469 B from our writer). Per-column L19:
  seq 7,440,569 B (0.265 b/base, overlapping-read artifact), qual 109,554,455 B (3.904 b/base,
  84% of file), aux 10,354,930 B, cigar 2,384,067 B.

**VCF from `demo_tumor.bam` + `chr20.fna`** (majority-allele caller on `samtools mpileup -B -Q 13
-q 0`; 3,055,824 pileup positions, 3,491 SNPs, 0 indels; VCF 4.2 with `GT:DP:AD`):

| Metric | Value |
|---|---:|
| Raw VCF bytes | 221,489 |
| gzip -9 bytes | 28,879 (66.18 bits/variant) |
| BGZF (`bgzip -l 9`) bytes | 26,344 (60.37 bits/variant) |
| vs original BAM (207,601,904 B) | 0.0127% (7,881x smaller) |
| vs CRAM v3.1 level 9 (109,816,467 B) | 0.0240% (4,169x smaller) |

- VCF is lossy (only 3,491 variant sites; no read sequences, qualities, or raw signal), so it is
  compared only at its own level (60.37 bits/variant BGZF, 66.18 bits/variant gzip -9), not
  against lossless raw-read/signal formats. `bcftools` is not installed and samtools 1.25
  `mpileup` no longer emits VCF; BAQ was disabled for speed (9.7 s, 53.2 MiB RSS vs >10 min with
  BAQ). R4's strict caller (`mpileup -q 20 -Q 13 -d 10000`, min DP 8/alt 3/AF 0.25) got 79 SNVs:
  6,545 raw B, bgzip -l 9 1,651 B, gzip -9 1,775 B, zstd -19 1,511 B, Parquet L19 5,365 B,
  columnar v2 3,427 B.
- R4 real ONT VCF comparison (lossy vs raw reads; compare only at VCF level): Sniffles2 SV VCF
  (18,751 records, 385,321,231 raw B): BGZF 29,193,537 B, bgzip -l 9 27,029,156 B, gzip -9
  23,740,691 B, zstd -19 16,852,949 B, Parquet L3 21,322,368 B, Parquet L19 18,428,434 B,
  columnar v2 prototype 14,152,349 B (6,038 bits/record, -51.5% vs BGZF). Happy small-variant VCF
  (6,064,664 records, 1,198,241,194 raw B): BGZF 105,660,000 B, gzip -9 95,314,213 B, zstd -19
  68,618,554 B, Parquet L3 102,066,969 B, L9 82,777,424 B, snappy 183,056,187 B, columnar v2
  prototype 42,178,484 B (55.6 bits/record, -60.1% vs BGZF).

### Wave 2 codec results (2026-12-27)

**Track C — native BAM codec (`--codec bam`, BAMZ; optional `--ref <fasta>`)** — all rows PASS
SAM SHA-256 round-trip; raw BAM byte-identical (`gzip -dc` SHA-256) in both modes:

| Corpus | Uncompressed BAM | BGZF | BGZF -9 | CRAM v3.1 | CRAM v3.1 -9 | zstd -19 | zstd -22 | gzip -9 | **ONTZ BAMZ `--ref` (Wave 2 range-coded)** | ONTZ BAMZ no-ref (Wave 2 range-coded) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `demo_tumor.bam` | 382,070,490 | 207,601,904 | 197,811,852 | 110,211,169 | 109,816,467 | 138,378,693 | 135,545,861 | 209,580,210 | **107,038,839** (3.8144 b/b) | 114,758,168 (4.0895 b/b) |
| `demo_normal.bam` | 163,501,549 | 90,012,452 | 85,915,615 | 48,205,626 | 48,047,252 | 62,153,475 | 61,229,060 | 90,261,392 | **47,425,190** (3.9079 b/b) | 51,427,738 (4.2378 b/b) |
| `demo.bam` | 128,498,002 | 69,977,139 | 66,487,515 | 53,936,768 | 53,724,957 | 47,311,341 | 46,580,460 | 71,711,724 | **38,859,980** (4.3525 b/b) | 39,407,476 (4.4138 b/b) |

The current W3-P1 rANS fast path (`--codec bam --ref`) produces 109,754,801 / 48,523,856 /
39,582,837 B on demo_tumor / demo_normal / demo (+2.54% / +2.32% / +1.86% vs the Wave 2
range-coded containers above); the Wave 2 range-coded containers still decode.

- Wave 2 range-coded `--ref` beats CRAM v3.1 on all three corpora: -2.88% / -1.62% / -27.95% vs
  CRAM v3.1 default and -2.53% / -1.29% / -27.67% vs CRAM v3.1 level 9; beats BGZF by 1.80–1.94x
  (1.71–1.85x vs BGZF -9), zstd -19 by 1.22–1.31x, zstd -22 by 1.20–1.29x, gzip -9 by 1.82–1.96x.
  Wave 2 range-coded no-ref beats BGZF 1.75–1.81x and beats CRAM on `demo.bam` (-26.94%).
- Speed/RSS (final binary, `/usr/bin/time -l`): `demo_tumor --ref` enc 4.70 s / 622 MB, dec
  3.79 s / 517 MB; no-ref enc 15.25 s / 929 MB, dec 2.22 s / 459 MB. `bench --codec bam` 1T/4T:
  tumor `--ref` 28.2/22.0 → 69.7/63.8 MB/s; normal `--ref` 35.9/36.6 → 88.8/92.3 MB/s; demo
  `--ref` 32.0/38.6 → 100.4/137.2 MB/s. Decoded BAM is uncompressed BAM (382,070,490 B for
  tumor), not byte-identical BGZF; SAM SHA-256 matches.
- Tests: 13 new `tests/bam_tests.blood`; full suite 170/170; selftest 9/9; red-team bam group
  97 ok / 32 clean_fail / 2 accepted_invalid / 0 traps; `fuzz_bam.py --quick` 2,075 file + 493
  payload mutations, 0 traps.

**Track D2 — SCM2 signal codec (`--codec signal-scm2` / `--signal-mode scm2`)** — read-clustered
1080 contexts, 144-symbol rANS, 4-lane SIMD decode:

| Measurement | Bytes | bits/sample | Enc MB/s | Dec MB/s | RSS |
|---|---:|---:|---:|---:|---:|
| integrated-signal (single block, harness) | **56,055,846** | **6.490** | 26.7 | **217.3** (1T) | 415.0 MB |
| CLI 64M default (2 blocks, conformance) | 56,092,001 | 6.494 | 25.9 | 183.6 (streaming) | 208.3 MB |
| `bench --codec signal-scm2 --block-size 64M --threads 4` | 56,092,001 | 6.494 | 43.2 | 373.3 (4T) / 192.5 (1T) | 727 MB |
| `bench --block-size 32M --threads 4` | 56,171,698 | 6.5035 | 86.3 | 530.2 (4T) | — |
| `bench --block-size 8M --threads 4` | 56,559,437 | 6.548 | 92.5 | 469.5 (4T) | 709 MB |
| SCM1 reference (integrated-signal) | 56,071,332 | 6.4918 | 63.2 | 60.9 | 418.7 MB |
| `plasmid_subset.ontr` (292,207,140 B, 146,102,158 samples) | 116,799,932 | 6.395 | — | 218 (1T) | — |

- SCM2 is 15,486 B smaller than SCM1 on `signal_subset` (-0.028%) and 6.31% below VBZ
  (59,830,803 B); decode is 3.6x faster than SCM1 (217.3 vs 60.9 MB/s 1T integrated). Integrated
  for blocks >= 24 MiB; `--codec signal-scm2` defaults to 64M blocks. Wave 2D1 switches the SCM2
  fast path to the v3 kernels: `signal_subset` 64M 1T 0.40 s user = 345 MB/s (4.757B instructions
  vs 5.056B pre-v3, 1.063× fewer), 4T 0.43 s user; `bench --codec signal-scm2 --threads 4` 1T
  211–302 MB/s, 4T 574–580 MB/s (load-dependent).

**Track D1 — native `.pod5` end-to-end (`--codec pod5`, auto-detected by `--codec auto`)** —
byte-identical SHA-256 round-trip, preserving POD5 skeleton, Arrow IPC tables, read UUIDs,
calibration/run metadata and footer; container blocks `P5MD` (skeleton + blob table), `P5SG`
(SCM1/SEDG-compressed ONTR signal), `P5FB` (fallback original blob):

| Corpus | POD5 file | ONTZ native POD5 | bits/sample | vs VBZ | vs FLAC -8 | Round-trip |
|---|---:|---:|---:|---:|---:|---|
| `plasmid_556.pod5` | 556,222,416 | **514,970,977** | **6.298** | **-7.04%** (553,997,927) | **-6.98%** (553,602,435) | PASS (byte-identical SHA-256) |
| `chrom_acc_576.pod5` | 245,311,232 | **230,234,889** | **6.514** | **-5.94%** (244,780,185) | **-5.08%** (242,558,776) | PASS (byte-identical SHA-256) |

**Wave 2D1 — POD5 legacy zstd 1.5.0 byte-identity (`hg002_paw71238_10.pod5`)** — the file was
written by pod5 0.2.7 (MinKNOW 24.02.10) with zstd 1.5.0 level 1; zstd 1.5.1 rewrote the fast
compressor, so the current zstd 1.5.7/1.6.0 path cannot reproduce its VBZ frames. Root vendors
the zstd 1.5.0 compression side (`third_party/zstd-1.5.0/`, symbols prefixed `zstd150_`) and
stores the VBZ version in the POD5 blob-table `reserved` u16 (0 = current, 1 = legacy 1.5.0);
decode recompresses with the matching version, and rows matching neither stay verbatim in
`P5FB` (4 plasmid rows, 1,090,970 B). `tests/fixtures/pod5/tiny_legacy.pod5` (3 blobs: 2
current + 1 legacy, 1,388 samples) round-trips byte-exactly and re-encodes to identical
container bytes.

| HG002 POD5 (479,362,680 B, 2,027 reads, 553,650,293 samples) | Bytes | Ratio | bits/sample | vs verbatim 480,002,959 | vs VBZ 478,084,019 | vs FLAC -8 474,217,583 | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---|
| native POD5 8 MiB (140 blocks) | **449,754,503** | 93.82% | 6.4988 | **-6.30%** (-30,248,456) | **-5.93%** (-28,329,516) | **-5.16%** (-24,463,080) | PASS (`cf1ea546…`) |
| native POD5 64 MiB (18 blocks) | **447,939,273** | 93.44% | 6.4725 | **-6.68%** (-32,063,686) | **-6.31%** (-30,144,746) | **-5.54%** (-26,278,310) | PASS (`cf1ea546…`) |

- Root containers are 20,280 B (8M) / 25,160 B (64M) smaller than the prototype (root blob
  entries are 20 B vs 24 B). Encode 4T: 8M 29.36 s real / 63.89 s user / RSS 605 MB; 64M 68.22 s
  real / 63.90 s user / RSS 720 MB. Decode 4T: 8M 2.58 s real / 4.76 s user / RSS 81 MB; 64M
  2.91 s real / 4.28 s user / RSS 347 MB. Decode 1T 64M: 9.21 s real / 6.30 s user / RSS 1.61 GB
  with the 16-block window; the 256 MB raw batch cap bounds it to 1.15 GB and is ~15% faster on
  this file (4.78–5.08 s user, 16.7–17.4B cycles vs 19.7–19.8B uncapped).

**Track A2 — reference-guided FASTQ (`--codec fastq --ref <ref.fa>`, FQZR payload)** — 68-byte
header + minimizer index (K=15, W=16) + diagonal-bucket mapper + Rice edit script + FQZ1 quality
coder; SHA-256 round-trip verified:

| Corpus | Raw FASTQ B | Bases | Mapped | Container B | Ratio | bits/base | Seq bits/base | Enc 4T MB/s | Dec 4T MB/s | RSS MB |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| demo_tumor (chr20.fna) | 480,143,295 | 221,451,311 | 13,410/13,525 | **117,395,892** | 4.090x | 4.2408 | 0.3905 | 119.0 | 1311.2 | 2699.3 |
| demo_normal (chr20.fna) | 205,247,791 | 94,737,381 | 7,099/7,154 | **51,050,705** | 4.020x | 4.3108 | 0.3665 | 124.2 | 1294.0 | 1336.3 |
| demo (demo.fasta) | 132,838,968 | 60,558,067 | 1,789/3,781 | **40,190,961** | 3.305x | 5.3093 | — | 124.1 | 1374.0 | 900.4 |
| gm24631 (chr20.fna) | 246,637,171 | 123,012,560 | 313/3,886 | **87,195,811** | 2.829x | 5.6706 | — | 86.9 | 1172.2 | 1426.6 |

- Sequence component 0.37–0.39 bits/base (target 0.1–0.4), ~5.1x smaller than FQZ1 8M's sequence
  component on demo_normal (22,262,068 → 4,340,690 B). Baselines on the same extracted FASTQ:
  demo_tumor FQZ1 8M 184,644,291 B (6.670 b/b), FQZ3 64M 166,750,426 B (6.024 b/b), zstd -22
  130,571,750 B (4.717 b/b); demo_normal FQZ1 80,173,964 B (6.770 b/b), FQZ3 76,503,301 B
  (6.460 b/b), zstd -22 58,193,346 B (4.914 b/b). `--ref` with wrong/missing ref exits 1 cleanly;
  `tests/fastq_ref_tests.blood` 12/12.

**Track B — FQZ4 v2 (static rANS, same `FQZ4` magic, version byte 2; v1 decode kept)**:

| Corpus / mode | Bytes | bits/base | Enc MB/s | Dec MB/s | RSS | Notes |
|---|---:|---:|---:|---:|---:|---|
| gm24631 single-block | **84,033,924** | **5.4650** | 28.2 | **99.0** | 650.0 MB | -1.23% vs SPRING 85,078,528; +2.55% vs FQZ4 v1 81,940,062; dec 29x v1 |
| gm24631 CLI 32M 1T | 86,705,712 | 5.639 | 29.8 | 102.1 | 243.4 MB | +1.9% vs SPRING |
| zymo single-block | **173,646,091** | **4.373** | 33.7 | **93.3** | 1.92 GB | -5.51% vs CoLoRd 183,765,606 |
| zymo CLI 32M 1T | 185,447,570 | 4.670 | 24.9 | 92.2 | 161.0 MB | +0.9% vs CoLoRd |

- FQZ4 v2 trades 2.55% size vs v1 for 29x decode speed (99.0 MB/s) and 2.2x lower single-block
  RSS; 32M streaming blocks meet the 128–256 MB RSS target (243 MB gm, 161 MB zymo); the current
  `--codec fastq --block-size 64M` CLI container is 85,626,905 B on gm24631 (4 blocks, 4T;
  5.5687 b/base, 2.880x, enc 28.5 / dec 98.5 MB/s, RSS 307.8 / 224.6 MiB; Wave 4 table). Blocks
  < 16 MiB still dispatch to OVL/FQZ3 (`OVL_THRESHOLD = 16_777_216`).

**Track R2 — learned/neural signal model (experiment, `experiments/sig-neural/`, not integrated)**:

| Corpus | Bytes | bits/sample | vs SCM1 | vs VBZ | Notes |
|---|---:|---:|---:|---:|---|
| `signal_subset.ontr` | **55,737,508** | **6.4532** | **-0.595%** | **-6.84%** | MLP 52→48→48→72 int8 + range coder; 20.95/18.53 MB/s 8T; RSS 319 MiB |
| `plasmid_556.pod5` (trained) | 520,958,279 | 6.3713 | +0.468% | — | SCM1 remains best on plasmid (518,532,129 B = 6.3407 b/s) |

- Honest finding: the 5.1693 b/s free-side-info floor is non-causal; the causal entropy rate is
  ~6.4 b/s, and the learned model captures only ~0.039 b/s beyond SCM1. The < 5.8 b/s target was
  not reached.

**Track R5 — native VCF codec (`--codec vcf`, CODEC_VCF=6; VCF1 columnar adaptive range coder +
VCFR zstd raw fallback)** on `corpora/wave2/giab_hg001_happy.vcf.gz` (102,304,634 B BGZF;
1,160,380,574 B raw; 5,856,769 records; 212 header lines; 22 chroms; 2 samples; raw SHA-256
`de5edef1…`; lossy variant summary vs raw reads — compare only at VCF level). Historical Wave 2
VCF1 table (superseded by VCF2 21,191,237 B and VCF3 **21,033,368 B**; see Wave 2G1):

| Codec | Bytes | bits/record | Ratio vs raw | vs BGZF | Enc / Dec |
|---|---:|---:|---:|---:|---|
| **ONTZ `--codec vcf` (VCF1, historical/superseded)** | **28,733,704** | **39.248** | **40.388x** | **-71.9%** | 4T 520.3 / 580.2 MB/s (2.23 / 2.00 s, RSS 222.4 / 153.1 MB); 1T 164.6 / 199.7 MB/s |
| zstd `--ultra -22` | 64,257,056 | 87.77 | 18.06x | -37.2% | 1252.09 s, 2.24 GiB RSS |
| zstd -19 | 66,491,739 | 90.82 | 17.45x | -35.0% | 495.11 s, 205.8 MB RSS |
| Parquet zstd L19 tuned | 66,491,104 | 90.82 | 17.45x | -35.0% | 243.3 s |
| bgzip -l 9 | 90,302,885 | 123.35 | 12.85x | -11.7% | — |
| gzip -9 | 92,187,037 | 125.92 | 12.59x | -9.9% | 28.74 s |
| Parquet zstd L3 tuned | 99,167,680 | 135.46 | 11.70x | -3.1% | 9.97 s |
| BGZF as distributed | 102,304,634 | 139.74 | 11.34x | — | — |

- ONTZ VCF codec beats every baseline by 55–72% (vs BGZF -71.9%, bgzip -l 9 -68.2%, gzip -9
  -68.8%, zstd -19 -56.8%, zstd -22 -55.3%, Parquet L3 -71.0%, Parquet L19 -56.8%); decode
  SHA-256 matches raw. `bench --codec vcf --threads 4`: container 28,733,284 B (34 blocks), 1T
  enc 176.2 / dec 186.6 MB/s, 4T enc 472.5 / dec 483.5 MB/s, peak RSS 1,231.9 MB, round_trip OK.
  E1 conformance PASS on 01:49 build (historical VCF1): `integrated-cli-vcf-4t` 28,733,103 B (39.248 bits/record,
  264.9 MB/s enc, 268.9 MB/s dec, 234.0 MB RSS, edges 19/19 incl. long_info_100k, long_id_70k,
  long_sample_70k, BGZF-wrapped/truncated/corrupt); payload fuzz 1,269/1,269 clean_fail, 0 traps.
  Long-field ≥ 65,536 B bug fixed (32-bit lengths; 11 long-field cases round-trip).
  **Superseded by VCF2 in Wave 2A (see below): 21,191,237 B at 32 MiB, -26.25% vs VCF1.**

**Track R5 — Parquet mode** (`tools/parquet_ontz.py` + `src/table/` PQTZ + `ontzip table
enc|dec`; pyarrow 22.0.0):

- Generic lossless container on `.parquet` files: byte-identical STORE wrapper (+816…+1,264 B);
  `zstd -19` on the `.parquet` file is 0.02–0.34% smaller — not a generic compressor.
- Table mode on FASTQ `gm24631_271` (3,886 rows, 123,012,560 bases): ONTZ table auto FQZ4
  single-block **84,034,209 B** archive / **84,033,981 B** core (5.465 b/base; -11.3% vs
  Parquet L19 95,928,032 tuned / 94,730,381 default rg1; -22.6% vs tuned L3 108,640,898);
  PQTZ columnar 85,824,761 B (-9.4%); current tree FQZ4 v2 84,033,974 B; Wave 1 FQZ4 v1
  81,940,062 B (-13.5% vs Parquet L19). Table equality + canonical hash match.
- Table mode on SAM `demo_tumor.bam` (14,990 rows, 224,493,646 bases): ONTZ table auto BAMZ
  no-ref **117,063,668 B** archive / **117,063,008 B** core (4.090 b/base; -10.0% vs Parquet
  L19 130,076,336); with `--ref chr20.fna` **109,755,205 B** archive / **109,754,545 B** core
  (3.815 b/base; -15.6% vs Parquet L19; -0.06% vs CRAM v3.1 L9 109,816,467); PQTZ columnar
  no-ref 114,114,912 B (4.067 b/base; -12.3% vs Parquet L19; best reference-free). Table
  equality + canonical hash match. E1 table conformance PASS on `happy_200k.pqt0`
  (46,308,825 B → 2,679,370 B, 17.28x, edges 11/11).

**Track R1 — joint run-level archive (experiment, rejected)** on `plasmid_556.pod5` + matched
basecalls `plasmid_basecalls.fastq` (203 records, 15,383,355 B, 7,672,494 bases; 5 pod5 UUIDs
missing; basecalls far shorter than pod5 reads and do not align at base level): best separate sum
518,321,786 B (native pod5 514,970,977 + FQZ4 3,350,809); 10% target 466,489,607 B; empirical
cross-layer gain at most ~2.53 MB (0.49%; quality conditioned on signal 0.00623 b/base = 5,976 B
total; signal conditioned on bases 0.0094–0.0309 b/sample), joint projection 515.79 MB — still
49.3 MB above target. Separate basecall baselines on `plasmid_basecalls.fastq`: FQZ4 prototype
3,350,809 B (3.4938 b/base), SPRING 3,636,224 B (3.7914), FQZ1 16M 3,658,610 B (3.8148), zstd
-19 4,103,445 B, gzip -9 4,542,395 B; CoLoRd segfaulted (exit 139, 0-byte output).

### Wave 3 codec results (2026-12-27)

**Track W3-S1 — SCM3 + native pod5 SCM3** (`src/signal/scm3.blood`; `--codec signal-scm3` /
`--signal-mode scm3`; `--codec pod5` now routes P5SG blocks to SCM3): SCM2 predictor/config
selection + 13-bit rANS + 4-lane SIMD decode with per-block selectable context granularity
(modes 0=1080 SCM2 exact, 1=360, 2=240, 3=120, 4=540, 5=600; header byte 33 = ctx_mode). The
encoder aggregates 1080 counts into each mode, estimates stream bits + table bytes, picks the
minimum, then collects exact counts in the chosen mode; table coder `chain_ref(c, mode)` is
mode-aware. The pod5 container concatenates all signal rows of a read into one ONTR record
(164 → 86 signal blocks on plasmid), skips fallback rows from the signal stream (stored only in
P5FB and emitted from there on decode), and decodes with `min(threads,3)` inflight when the
header block size is large:

| Corpus / mode | Bytes | bits/sample | vs strongest baseline | Enc | Dec | RSS | Round-trip |
|---|---:|---:|---|---:|---:|---:|---|
| **`plasmid_556.pod5` native pod5 SCM3** | **511,722,541** | **6.2583** | **-7.63% vs VBZ** (553,997,927), -7.56% vs FLAC -8 (553,602,435), -0.63% vs SEDG 8M (514,970,977), -0.90% vs SCM2 8M (516,380,659) | 4T 18.86 s | 4T 4.54 s / 1T 10.80 s | 925 MB enc / 329 MB dec 4T / 248 MB dec 1T | PASS (byte-identical SHA-256) |
| `plasmid_556` SCM3 ONTR FIFO 8M (same signal, no container) | 511,419,166 | 6.2546 | -0.15% vs SCM1 (512,171,048), -0.10% vs SCM2 8M (511,935,331), -3.44% vs SFSH (529,660,416), -2.67% vs SDW1 (525,466,591), -0.54% vs SCM2 64M (514,184,105) | — | — | — | PASS |
| **`chrom_acc_576.pod5` native pod5 SCM3 8M (default)** | **230,175,242** | **6.5124** | **-5.97% vs VBZ** (244,780,185), -5.11% vs FLAC -8 (242,558,776), -0.03% vs SEDG 8M (230,234,889), -0.66% vs SCM2 8M (231,705,910) | 4T 12.10 s | 1T 4.98 s | 378 MB enc / 31 MB dec | PASS (byte-identical SHA-256) |
| `chrom_acc_576.pod5` native pod5 SCM3 64M | 229,329,414 | 6.4885 | -6.31% vs VBZ, -5.45% vs FLAC -8, -0.39% vs SEDG 8M, -0.02% vs SCM2 64M (229,380,292) | 1T 32.13 s | 1T 5.22 s | 526 MB enc / 182 MB dec | PASS (byte-identical SHA-256) |
| `signal_subset.ontr` SCM3 64M (2 blocks, mode 0) | 56,092,001 | 6.4942 | -0.32% vs SEDG 8M (56,273,581), -6.25% vs VBZ (59,830,803), -5.35% vs FLAC -8 (59,259,707); identical size to SCM2 64M | — | 1T 185 MB/s pre-v3; 345 MB/s v3 | — | PASS (SHA-256) |
| `signal_subset.ontr` SCM3 8M (16 blocks, modes {1:6, 3:8, 2:2}) | 56,307,718 | 6.5192 | — | — | 1T 166 MB/s pre-v3; 256 MB/s v3 | — | PASS (SHA-256) |

- Plasmid pod5 breakdown (91 blocks: 5 store + 86 signal; modes {1:24, 4:41, 5:14, 3:5, 0:2}):
  streams 508,538,591 + tables 1,891,818 + meta/desc 24,983 + P5SG 688 + store 1,260,589
  (P5MD 169,523 + 4 P5FB blobs 1,090,970) + container overhead ~5,872. SCM3 ONTR FIFO 8M
  tables 1,895,175 + streams 509,490,999. Chrom 8M 73 blocks (modes {2:16, 3:48, 1:8});
  64M 10 blocks (modes {0:9}).
- Targets: `< 55 MB` / `6.35 b/s` on `signal_subset` **not met** (56.09 MB, 1.09 MB above
  target); `> 300 MB/s` 1T decode **met by the Wave 2D1 v3 kernel** on `signal_subset` (345 MB/s
  user at 64M, 0.40 s; 256 MB/s at 8M, 0.54 s) and near on plasmid POD5 (250–260 MB/s user at
  load ~8–22; best 299.5 MB/s at load ~12.6). The pre-v3 kernel measured 185 MB/s 64M / 166 MB/s
  8M. SCM3 8M decode loses ~14% vs 64M because each block has ~7.6 chunks and the 4-lane
  grouping leaves ~20% scalar tail chunks.
- MLX neural 256×256 MLP over 70 causal features (8 epochs, 8.78M train / 9.33M val): val CE
  5.3425 + eb 1.0758 = **6.4183 b/s** vs SCM2 static table 6.4791 (-0.94%, -0.061 b/s) — far
  from the 6.35 target and ~1000x too slow for >300 MB/s decode; not integrated. MDN K=8
  diverged (val NLL 6.99–7.95). Rejected: parametric residual models (Laplace 6.63269, Gaussian
  6.60003, GenGauss 6.59210, TwoSideLaplace 6.59005 vs empirical 6.47708), Kalman predictor grid
  (6.48426 vs 6.48213), per-read predictor coordinate descent (6.48213 → 6.48113, -0.001 b/s),
  context refinements (valCE -0.004 b/s, overfit), tuned table estimates v2 (plasmid +9 KB worse,
  chrom -19/-55 KB better; reverted to v1).
- Caveats: pod5 container format semantics changed without bumping `P5_VERSION` (ONTR records
  are now per-read, fallback rows omitted from the signal stream; old containers with fallback
  rows fail cleanly on the new decoder, old containers without fallback rows still decode).
  `--codec signal-scm3` on ONTR defaults to 8M blocks (best for plasmid); signal_subset is
  better at 64M (56.09 MB vs 56.31 MB); chrom pod5 is better at `--block-size 64M` (229.33 MB
  vs 230.18 MB). `--codec auto` on pod5 uses FAST (525,714,496 B) rather than MAX/SCM3
  (511,722,541 B).

**Wave 2D1 — signal speed v3 kernel + cross-block chunk pooling** — `src/ffi/scm_kernel.c`
carries the v3.2 mixed-mode SCM3 kernels (per-lane mode constants, per-chunk
`comp_end`/`ctx_off`, eliminated `thr`/`agb` state, precomputed `tlo`/`thi`, shared lvb
thresholds, `load32` for `wb`/extra bits, `pv` via `vshrq_n_u32`, `clen2 = ce - 2`; 482
instructions / 8 lanes, 51 spills) plus the C table parser `s3_read_tables_c`. `scm3.blood`
wires the parser and v3 kernels; `scm2.blood` switches its fast path to the same v3 kernels
with `ctx_mode=0`. The 1T POD5 decode path pools up to 16 consecutive P5SG/SCM3 blocks (or
256 MB raw, whichever comes first) into one padded SCM3 buffer and calls `scm3.decode_batch`
once per batch; `pooled_comp`/`pooled_out` are reused across batches. `pod5_reader.c` adds the
16-sample NEON VBZ loop and thread-local `ZSTD_CCtx` reuse; a portable scalar fallback in
`scm_kernel.c` implements the same v2/v3/v3s semantics for non-aarch64 targets (static x86-64
Linux build compiles and links the legacy zstd + v3 kernel symbols).

| Interleaved A/B/C (3 reps, load ~8–22; user s median, instructions/cycles median, peak RSS) | root (v3) | pre-v3 | v3 prototype | root vs pre-v3 |
|---|---:|---:|---:|---:|
| `plasmid_556.pod5` 1T (1.306 GB raw signal) | 5.22 s / 59.99B / 18.52B / 1.02 GB | 6.16 s / 70.96B / 21.43B / 248 MB | 5.36 s / 60.18B / 18.72B / 1.40 GB | **1.183× fewer insns, 1.157× fewer cycles, 1.180× faster user** |
| `plasmid_556.pod5` 4T | 5.91 s / 68.16B / 20.90B / 316 MB | 6.04 s / 70.98B / 21.21B / 315 MB | 5.93 s / 68.15B / 20.82B / 329 MB | 1.041× fewer insns, 1.015× fewer cycles, 1.022× faster user |
| `signal_subset.ontr` SCM3 64M 1T | 0.40 s / 4.755B / 1.549B / 208 MB | 0.41 s / 5.061B / 1.574B / 208 MB | 0.41 s / 4.752B / 1.564B / 208 MB | 1.064× fewer insns, 1.016× fewer cycles, 1.025× faster user |
| `signal_subset.ontr` SCM3 64M 4T | 0.40 s / 4.756B / 1.546B / 208 MB | 0.42 s / 5.061B / 1.601B / 208 MB | 0.42 s / 4.751B / 1.606B / 208 MB | 1.064× fewer insns, 1.036× fewer cycles, 1.05× faster user |
| `signal_subset.ontr` SCM2 64M 1T | 0.40 s / 4.757B / 1.576B / 208 MB | 0.39 s / 5.056B / 1.561B / 208 MB | 0.41 s / 4.751B / 1.578B / 208 MB | 1.063× fewer insns; cycles/user within noise |
| `signal_subset.ontr` SCM2 64M 4T | 0.43 s / 4.770B / 1.558B / 208 MB | 0.44 s / 5.076B / 1.596B / 208 MB | 0.42 s / 4.765B / 1.549B / 208 MB | 1.064× fewer insns, 1.024× fewer cycles, 1.023× faster user |

- Throughput (raw bytes / user s): `signal_subset` SCM3/SCM2 64M 1T **345 MB/s** (0.40 s;
  best 0.39 s = 354 MB/s); SCM3 8M 1T 256 MB/s (0.54 s, 5.53B insns, 1.97B cycles, RSS 41 MB);
  plasmid 1T **250 MB/s** median / 260 MB/s best (5.22 / 5.03 s; prototype best 299.5 MB/s at load
  ~12.6, 4.36 s user); plasmid 4T 221 MB/s (5.91 s user). Root matches the v3 prototype within noise
  (≤0.3% fewer instructions, ≤1.1% fewer cycles) and is 1.18× fewer instructions / 1.16× fewer
  cycles / 1.18× faster user than pre-v3 on plasmid 1T. `bench --codec signal-scm3/signal-scm2/auto
  --threads 4` on `signal_subset` (load-dependent): SCM3 1T 174–295 MB/s, 4T 678–987 MB/s;
  SCM2 1T 211–302 MB/s, 4T 574–580 MB/s; auto 1T 264–392 MB/s, 4T 962–989 MB/s; round_trip OK
  on all three.
- **RSS caveat.** The 1T pooled POD5 path holds the batch's raw and compressed buffers plus
  `decode_batch` tables; peak RSS is 1.02 GB on plasmid 1T (vs 1.40 GB v3 prototype, 248 MB pre-v3) and
  1.15 GB on HG002 64M 1T (vs 2.23 GB uncapped). A 128 MB raw batch cap reduces plasmid 1T RSS
  to 572 MB at +1.1% instructions / +1.6% cycles (measured; not enabled by default). The 256 MB
  cap keeps full 16-block pooling for 8M blocks (plasmid batch 229 MB) while bounding 64M-block
  batches to 4 blocks (HG002 64M 1T: 16.7–17.4B cycles vs 19.7–19.8B uncapped, RSS 1.15 GB vs
  2.23 GB). 4T decode RSS is 316 MB (plasmid), 347 MB (HG002 64M), 81 MB (HG002 8M).

**Track A1 — FQZ5 high-coverage overlap/consensus FASTQ codec** (`--codec fastq-cons`, alias
`fqz5`, container `CODEC_FASTQ` + mode 200, payload magic `FQZ5`; `src/fastq/cons_{codec,hdr,seq,qual}.blood`):
tokenized `key=value` header schema with per-column modes (UUID_EQ, UUID_EQ_EXC, UUID, INT, TS,
DICT, RAW), packed sequence lengths, UUID bit packing (122 bits v4 / 126 bits variant-2); raw
SMix context-mixing DNA coder (9 contexts: orders 4, 6, 8, 9, 10, 12, 14, 16 + match; logistic
mixer + APM selected by `(node, prev_base, match_length_bucket)`; `SM_LIMIT=4096`,
`SM_WSHIFT=11`, APM rate 4 / weight 1/2; SMix state shared sequentially across blocks on encode
and decode; contig/diff path disabled); QMix adaptive bit-tree quality coder for K≤89 (6-bit
tree K≤64, 7-bit otherwise, 8 context models, delta mapping `q=(qraw-p1+K)%K`, reverse-order
coding, WM=15, AC=0, QHASH_BITS=18, QLIMIT=1024, WSHIFT=14, APM_W=2, APM_RATE=6; fallback to
`ovl.encode_qual` for K>89). Non-conforming blocks fall back losslessly to FQZ1/FQZ3/FQZ4;
default block 64 MiB:

| Corpus | Raw | gzip -9 | zstd -19 | zstd -22 | SPRING | CoLoRd | FQZ3 | **FQZ5** |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `bact_16s_barcode05.fastq` | 1,039,248,644 | 503,139,831 | 401,314,967 | 357,919,194 | 348,765,696 | 310,677,572 | 351,038,892 | **304,824,907** (4.757 b/b, 3.409x) |
| `zymo_gut_200k.fastq.gz` | 711,760,223 | 273,403,797 | 214,795,549 | 209,193,546 | 207,489,536 (FAIL header) | 183,765,527 | 186,081,966 | **168,120,059** (4.234 b/b, 4.234x) |

- 16S: **-1.88% vs CoLoRd**, -12.60% vs SPRING, -13.16% vs FQZ3, -24.04% vs zstd -19, -39.42%
  vs gzip -9; enc 268.97 s (3.86 MB/s raw, RSS 1.43 GB), dec 262.61 s (3.96 MB/s, RSS 1.14 GB);
  SHA-256 match. Zymo: **-8.51% vs CoLoRd**, -18.97% vs SPRING, -9.65% vs FQZ3, -21.73% vs
  zstd -19, -38.51% vs gzip -9; enc 149.99 s (4.75 MB/s raw, RSS 1.16 GB), dec 131.66 s
  (5.41 MB/s, RSS 1.08 GB); SHA-256 match. 64 MiB slices: 16S 20,037,634 vs CoLoRd 21,609,325
  (-7.3%); Zymo 15,958,446 vs CoLoRd 17,372,882 (-8.1%).
- Honest gap: the 15–35% below-CoLoRd target was **not reached** on full corpora (16S -1.88%,
  Zymo -8.51%). Quality is the floor: on 16S quality is ~251 MB of the 305 MB output (~3.9
  bits/qual), DNA ~50 MB; CoLoRd's 64M breakdown is DNA 4.02 MB / qual 17.11 MB / hdr 0.47 MB;
  FQZ5 already wins the DNA and header portions, and the remaining gap is the neural/context
  quality model (R3's 3.347 b/q on gm24631 could close much of it but runs ~0.4 MB/s and was
  not integrated).
- A1 final binary: `build/ontzip` 3,287,779 B sha256 `79dc1abd…`; root gates `blood check` ok,
  `blood lint` 0 findings, `blood test` 180/180, `blood build` ok, `selftest` 10/10. (W3-B1
  rebuilt the current tree to 3,304,275 B sha256 `a3fb584c…`.)

**Wave 2D2 — FQZ6 neural-quality FASTQ codec** (`--codec fastq-nn`, alias `fqz6`, container
`CODEC_FASTQ_NN = 12`, format `FORMAT_FASTQ = 2`, payload magic `FQZ6`; `src/fastq/nn_codec.blood`,
`src/ffi/fqz6_qual.c`): whole-file archive with FQZ5 tokenized header + raw SMix sequence +
learned int8 embedding-MLP quality coder (65536-total range coder, alphabet-general K symbols,
T balanced read groups with independent streams, T = clamped `--threads` 1..4 stored in the
archive) + zstd -19 model section (`[u32 raw_len LE][zstd frame]`). Default model
`models/gm_h320c.bin` embedded in C (`src/ffi/fqz6_model.h`, 467,533 B raw); `--model` selects
`models/zymo_h320.bin` or `models/16s_h320.bin`. Container mapping A: file codec 12, blocks are
`CODEC_STORE` chunks of the archive (default 8 MiB), footer index; decode concatenates chunks
and decodes the FASTQ. Whole-file in memory; sequential-only.

| Corpus | Raw | FQZ5 | CoLoRd | SPRING | **FQZ6** | Blocks | Enc | Dec | Peak RSS (enc / dec) |
|---|---:|---:|---:|---:|---:|---:|---|---|---|
| `gm24631_271.fastq.gz` | 246,637,171 | 81,856,090 | — | 85,078,528 | **77,691,641** (5.0526 b/b, 3.175x) | 10 | 207.66 s (1.188 MB/s) | 183.30 s (1.346 MB/s) | 1,316,765,696 B / 915,554,304 B |
| `zymo_gut_200k.fastq.gz` | 711,760,223 | 168,120,059 | 183,765,606 | 207,489,536 | **158,086,592** (3.9808 b/b, 4.502x) | 19 | 586.97 s (1.213 MB/s) | 634.37 s (1.122 MB/s) | 3,927,719,936 B / 2,299,199,488 B |
| `bact_16s_barcode05.fastq` | 1,039,248,644 | 304,824,907 | 310,677,652 | 348,765,696 | **290,276,587** (4.5303 b/b, 3.580x) | 35 | 1521.03 s (0.683 MB/s) | 1257.08 s (0.827 MB/s) | 5,226,430,464 B / 1,154,023,424 B |

- gm: **-5.09% vs FQZ5**, -8.68% vs SPRING, -21.41% vs zstd -19, -30.28% vs gzip -9; SHA-256
  `417e1b94…` match; `verify` 10/10, `info --deep` 3,886 records / 123,012,560 bases.
- zymo: **-5.97% vs FQZ5**, -13.97% vs CoLoRd, -23.81% vs SPRING, -26.40% vs zstd -19, -42.18%
  vs gzip -9; SHA-256 `4fb5bda6…` match; `verify` 19/19 (raw_bytes 711,760,223).
- 16S: **-4.77% vs FQZ5**, -6.57% vs CoLoRd, -16.77% vs SPRING, -27.67% vs zstd -19, -42.31%
  vs gzip -9; SHA-256 `d8ea3349…` match; `verify` 35/35 (raw_bytes 1,039,248,644).
- Model container is zstd -19 instead of xz (no liblzma dependency): gm 400,358 B vs xz
  392,640 (+7,718), zymo 393,619 vs 386,320 (+7,299), 16s 385,269 vs 376,412 (+8,857).
  Integrated containers vs prototype archives: gm 77,691,641 vs 77,683,235 (+8,406 B), zymo
  158,086,592 vs 158,078,029 (+8,563 B), 16S 290,276,587 vs 290,265,442 (+11,145 B), from the
  zstd model delta plus ONTZ framing (48 + 64 × blocks bytes).
- Commands:
  ```
  gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip enc --codec fastq-nn --threads 4 - /tmp/gm.ontz
  ./build/ontzip dec /tmp/gm.ontz - | shasum -a 256
  gzip -dc corpora/wave2/zymo_gut_200k.fastq.gz | ./build/ontzip enc --codec fastq-nn --model models/zymo_h320.bin --threads 4 - /tmp/zymo.ontz
  ./build/ontzip enc --codec fastq-nn --model models/16s_h320.bin --threads 4 corpora/wave2/bact_16s_barcode05.fastq /tmp/16s.ontz
  ./build/ontzip verify /tmp/gm.ontz
  ./build/ontzip info --deep /tmp/gm.ontz
  ```
- Limits: 4-line FASTQ with UUID headers (`@<uuid36> key=value ...`), plus line exactly `+`,
  non-empty sequences, quality bytes inside the model alphabet (gm 34..121 plus 123; zymo/16s
  34..83); gzip input rejected (pipe `gzip -dc`); `--ref`/`--index` rejected; sequential-only
  (`index build` rejects codec 12, `get-range` rejects codec 12).

**Track R3 — learned FASTQ quality model (experiment, `experiments/r3-learned/`, not
integrated)** on `corpora/gm24631_271.fastq.gz` (3,886 reads, 123,012,560 bases, 246,637,171
raw B; SHA-256 `417e1b94…`): **77,826,106 B** vs FQZ4 81,940,062 (-5.021%, 16,953 B below the
exact 5% threshold 77,843,059; below the 78 MB target; -8.5% vs SPRING 85,078,528):

| Section | FQZ4 | r3-learned | Delta |
|---|---:|---:|---:|
| header | 95,263 | 95,263 | 0 |
| sequence | 25,872,482 (1.6826 b/b) | 25,872,482 (1.6826 b/b) | 0 |
| quality | 55,972,279 (3.6401 b/q) | 51,465,767 (3.3470 b/q) | -4,506,512 (-8.05%) |
| model | 0 | 392,560 (xz -9e of 467,440 B) | — |
| container | 8 | 34 | — |
| **total** | **81,940,062** | **77,826,106** | **-4,113,956 (-5.021%)** |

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
  selftest round-trips `sample.fastq`. Earlier variants: `m_seq3_big` (h256, 20k steps,
  QTOT=4096) 78,302,577 B (-4.44%); `m_seq3_h320` (30k steps) 77,854,286 B (-4.986%, 11,227 B
  above the 5% threshold).

**Track W3-P1 — performance/SIMD push (BAMZ v1 rANS, SCM2 v6, FQZ4 v2 seq)**:

- **BAMZ v1 rANS** (`src/bam/codec.blood`, `src/bam/rans.blood`; `METHOD_RANS = 3` for QUAL and
  SEQ; old `METHOD_RANGE` decode kept): QUAL order-1 static rANS, 128 contexts × 128 symbols,
  prec=10 (512 KB slot table), 4 interleaved chunks, flat prev chain, 42-byte header +
  32,768-byte u16 freq table + has_q bitset + 4 streams; SEQ model B context = rcode*5 + prev1
  (25 ctx × 5 sym), prec=10, 4 interleaved chunks, flat prev1 chain, 292-byte header + 4
  streams; decoder builds `rcode_arr` from ref/cigar then 4-way decode; escapes replaced in
  qbuf; `all_hq` fast path; `build_md` optimized (AUX 22 → 12 ms/block). Two bugs fixed by
  `tests/bam_tests.blood`: SEQ slot-table mask `0x1FFFF` → `0x7FFF`; encoder escape put order
  (nibble before symbol). `blood test tests/bam_tests.blood` 13/13.
  - Size trade-off: `demo_tumor --ref` **109,754,801 B** (3.9112 b/base) vs old range
    107,038,839 B (3.8144) = **+2.54%**; `demo_normal --ref` 48,523,856 vs 47,425,190 (+2.32%);
    no-ref 52,358,745 vs 51,427,738 (+1.81%); SHA-256 identical on all.
  - Speed (`demo_tumor.bam`, 382,070,490 B raw, 224,492,945 bases, 14,990 records, 12 blocks,
    `--ref chr20.fna`): dec 1T **1.68 s user / 1.72 s real = 227 / 222 MB/s** (codec-only
    profile 26.3B insns, 6.78B cycles; old bench 22.0 MB/s ≈ 10x); dec 4T **0.67 s real = 570
    MB/s**; enc 1T 7.36 s user / 7.43 s real = 51.9 / 51.4 MB/s; enc 4T 2.55 s real = 149.8
    MB/s. Peak RSS: enc 1T 451 MB, enc 4T 792 MB, dec 1T 313 MB, dec 4T 841 MB.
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

**Track W3-B1 — BAMZ v2 (`--codec bam2`, codec id 7; `src/bam/v2.blood`, `src/ffi/bamz2.c` +
headers + embedded model; experiment package `experiments/bam-v2/`)**: learned quality model +
aux/MM/ML specialization:

| Corpus | Raw BAM | Bases | **ONTZ bam2** (root CLI container) | bits/base | QUAL bytes | bits/q | vs CRAM v3.1 | vs CRAM -9 | vs v1 range | vs BGZF |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `demo_tumor.bam` (chr20.fna) | 382,070,490 | 224,492,945 | **96,243,396** (C CLI 96,242,720) | 3.4297 | 85,798,977 | 3.0575 | **-12.67%** | -12.36% | -10.09% | 2.157x |
| `demo_normal.bam` (chr20.fna) | 163,501,549 | 97,084,611 | **43,297,186** (C CLI 43,297,627) | 3.5678 | 38,761,973 | 3.1941 | **-10.18%** | -9.89% | -8.70% | 2.079x |
| `demo.bam` (demo.fasta) | 128,498,002 | 71,426,197 | **35,435,672** (C CLI 35,433,912) | 3.9687 | 30,729,032 | 3.4418 | **-34.30%** | -34.05% | -8.82% | 1.975x |

- Targets: tumor <99 MB (96.24 MB, -12.67% vs CRAM 110,211,169), normal <44 MB (43.30 MB,
  -10.18% vs CRAM 48,205,626), demo <36 MB (35.43 MB, -34.30% vs CRAM 53,936,768) — all pass.
  Root CLI container sizes are 96,243,396 / 43,297,186 / 35,435,672 B (container overhead
  0.7–1.8 KB; normal is 441 B smaller than the C CLI because block boundaries differ).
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

**Track E1 — conformance + red-team fuzzing for Wave 2 (final)**: **97 entries across 48
experiments and 15 corpora, all PASS, 0 failures, 0 crashes/leaks, 100% SHA-256 bit-exact**.
The run started on `build/ontzip` sha256 `03a1caf3…` (04:26:39Z; 45 entries); W3-B1 rebuilt
to `76d9c192…` (3,287,779 B, 04:51:14Z) mid-run (46 entries: `fastq-cons` on zymo/16s, `pod5`,
`bam`, `bam --ref`, `vcf`, `table`, `ref`, `auto`, `pod5_wave1`, `ref_gm`); after the bam2
fixes, 6 bam2 rows were added on `a3fb584c…` (3,304,275 B, 06:07Z). The leaderboard header
lists the shas and the per-entry `build_sha256` in `results.json` attributes every row. Red team (`run_redteam.py --group all`): **1059 ok, 305 clean_fail, 69
accepted_invalid, 0 trap, 0 crash, 0 timeout, 0 silent_corruption, 0 wrong_roundtrip** (signal
224/30/8 incl. `signal-scm2`; fastq 249/14/20 incl. `fastq-cons`; pod5 52/13/3; bam 164/59/9
(bam v1 97/32/2 + bam2 67/27/7); vcf 104/2/4; ref 97/28/3; container 16/134/22; raw 147 ok;
cli 6 ok / 25 clean_fail). Fuzzers: **21,885 mutations on the final build, 0 serious findings**
(`fuzz_pod5.py --quick` 1,221 file + 1,057 payload; `fuzz_bam.py --quick` 2,075 file + 553
payload; `fuzz_bam.py --codec bam2 --quick` 2,075 file + 509 payload; `fuzz_ref.py --quick`
2,147 pair + 527 payload; `fuzz_table.py --quick` 1,664; `fuzz_codec_payloads.py` pod5 2,853,
bam 1,454, bam2 1,343, fastq-cons 1,454, signal-scm2 1,453, vcf 1,500). bam2 rows were added
on `a3fb584c…` (97 entries total).

### Wave 2A codec results (2026-12-28)

**Track W2A-VCF2 — VCF2 integration** (`src/vcf/codec.blood`, `src/vcf/rans.blood`; keeps `VCF1`
magic and `VCFR` fallback; codec ID 6) on `corpora/wave2/giab_hg001_happy.vcf.gz`
(102,304,634 B BGZF; 1,160,380,574 raw; 5,856,769 records; lossy variant summary vs raw reads —
compare only at VCF level):

| Codec | Bytes | bits/record | Ratio vs raw | vs BGZF | vs VCF1 | Enc / Dec |
|---|---:|---:|---:|---:|---:|---|
| **ONTZ `--codec vcf` (VCF2, 32 MiB, 35 blocks)** | **21,191,237** | **28.946** | **54.758x** | **-79.3%** | **-26.25%** | streaming 4T 335 / 416 MB/s (3.46 / 2.79 s, RSS 292 / 225 MB); bench 1T 83.8–155.4 / 77.2–191.3 MB/s, 4T 122.0–546.9 / 86.5–595.7 MB/s (host load varies), RSS 760–1468 MB |
| ONTZ `--codec vcf` (VCF2, 64 MiB, 18 blocks) | 21,069,424 | 28.780 | 55.074x | -79.4% | -26.67% | — |
| ONTZ `--codec vcf` (VCF1, 32 MiB, 35 blocks; superseded) | 28,733,704 | 39.248 | 40.388x | -71.9% | — | 4T 520.3 / 580.2 MB/s (2.23 / 2.00 s, RSS 222.4 / 153.1 MB); 1T 164.6 / 199.7 MB/s |
| zstd `--ultra -22` | 64,257,056 | 87.77 | 18.06x | -37.2% | — | 1252.09 s, 2.24 GiB RSS |
| zstd -19 | 66,491,739 | 90.82 | 17.45x | -35.0% | — | 495.11 s, 205.8 MB RSS |
| Parquet zstd L19 tuned | 66,491,104 | 90.82 | 17.45x | -35.0% | — | 243.3 s |
| bgzip -l 9 | 90,302,885 | 123.35 | 12.85x | -11.7% | — | — |
| gzip -9 | 92,187,037 | 125.92 | 12.59x | -9.9% | — | 28.74 s |
| Parquet zstd L3 tuned | 99,167,680 | 135.46 | 11.70x | -3.1% | — | 9.97 s |
| BGZF as distributed | 102,304,634 | 139.74 | 11.34x | — | — | — |

- VCF2 beats every baseline: -79.3% vs BGZF, -76.5% vs bgzip -l 9, -77.0% vs gzip -9, -68.1%
  vs zstd -19, -67.0% vs zstd -22, -78.6% vs Parquet L3, -68.1% vs Parquet L19; -26.25% vs VCF1
  at 32 MiB (-7,542,467 B) and -26.67% at 64 MiB (-7,664,280 B). Decode SHA-256 matches raw
  `de5edef1…`; `--codec auto` gives the same 21,191,237 B.
- Root streaming block splitting cuts at the last newline in the filled buffer, so containers
  are slightly smaller than the prototype payload sums (21,191,688 B at 32 MiB / 21,070,641 B at
  64 MiB); root payload sums are 21,188,949 / 21,068,224 B (ONTZ framing included in container
  sizes).
- VCF2 changes vs VCF1: cross-sample same-bit (QQ/GT/BD/BK/generic), semantic GT classes, QQ hi
  8-bit tree context `(gt,bi,region)` + lo 6-bit tree context `hi`, POS delta bucket context
  `(prev_bucket,avg4,prev_conf)`, REGIONS/FORMAT/BS/BD/BK contexts, derived BI/BVT/BLT with
  exception dicts, trimmed indel REF/ALT with order-1 base tree + `(ref_len,alt_len)` pair dict,
  SNP ref/alt base tree conditioned on refbase, CLS/NALT; header zstd-19; `VCFR` zstd raw
  fallback for irregular input. Payload magic stays `VCF1` for container compatibility.
- **SV VCF caveat (honest):** VCF2 is tuned for small-variant VCFs. On SV VCFs with very long
  REF/ALT (up to ~5 MB) and INFO (up to ~120 KB) sequences it is larger than BGZF:

| File | Raw B | BGZF B | VCF2 B | Blocks | bits/record | vs raw | vs BGZF | SHA-256 |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| `hg002_sup_wf_sv.vcf.gz` | 546,000,094 | 44,040,868 | 148,698,125 | 17 | 33,222.1 | 3.672x | +237.6% | `787c06c9…` |
| `hg002_sv_tier1_v0.6.vcf.gz` | 154,770,760 | 25,738,211 | 26,641,900 | 5 | 2,879.7 | 5.809x | +3.5% | `acb72e39…` |

  Both decode SHA-256 match raw (`gzip -dc`). Cause: per-base order-1 and generic string coders
  cost ~2–3 bits/byte where gzip's LZ77 wins on long sequences; keep BGZF/gzip for SV VCFs or
  use a long-sequence-aware coder.
- Tests: 10 in `tests/vcf_tests.blood` (7 existing + 3 new: VCF2 indels/multi-sample/missing
  values + `encode_block_stats`, VCFR fallback on duplicate FORMAT keys, CLI enc/dec/bench/auto).
  E1 conformance 19/19 edges and payload fuzz 1,269/1,269 clean_fail were measured on the VCF1
  build and were not rerun for VCF2.

**Track W2A-BEDZ — BEDZ integration** (`src/bed/{codec,stream,gz}.blood`, `src/bed/gz_ffi.c`;
`CODEC_BED = 10`, `FORMAT_BED = 8`, payload magic `BEDZ`) on 7 real BED/BED.gz files. Plain BED
round-trips byte-identically; `.bed.gz` input is stored decompressed and `dec` emits plain BED
(SHA-256 matches `gzip -dc`; logical lossless, not byte-identical `.bed.gz`):

| File (type, lines) | Raw B | ONTZ BEDZ (32 MiB default) | Blocks | gzip -9 | bgzip -l 9 | zstd -19 | vs zstd -19 | vs gzip -9 | vs bgzip -l 9 |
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
- Implementation: `src/bed/codec.blood` (BEDZ columnar rANS; reuses `ontzip.vcf.rans` and
  `ontzip.bam.zstd`; `encode_into`/`decode_into` wrappers plus prototype `encode_container`/
  `decode_container`), `src/bed/stream.blood` (32 MiB default via `effective_block_size` mapping
  the 8 MiB default to 33,554,432; line-aligned blocks; block 0 carries leading header lines;
  parallel encode/decode via `std.tasks.par_map`; `decode_prefixed`, `decode_container_mem`,
  `decode_compare_mem`, `bench`, `looks_like_bed`, `looks_like_bed_text`, `path_is_bed`,
  `split_bed_ranges`), `src/bed/gz.blood` (`GzC` service), `src/bed/gz_ffi.c` (self-contained
  RFC 1951/1952 gzip/BGZF inflater, no zlib headers/libz; concatenated members, CRC32/ISIZE
  verification, probe/fill two-pass; verified against `gzip -dc` SHA-256 on both BED.gz files).
- Codec IDs: `CODEC_BED = 10`, `FORMAT_BED = 8`; `codec_from_name("bed")`, `codec_name(10) =
  "bed"`, `format_name(8) = "bed"`, `format_from_codec`, `codec_for_format`,
  `auto_preferred(FORMAT_BED) = CODEC_BED`; BED dispatch in `encode_into_mode`/
  `encode_into_mode_hdr`/`decode_into` and `encode_auto_impl`. `FileCodec`/`BlockCodec` bounds
  widened to `<= 10` (`FileCodec` also `255`), `IndexEntry.decode` codec bound `> 10`; existing
  invalid-codec tests updated from 8 to 11. `ZstdC` needs propagated through `src/codec.blood`,
  `src/container.blood`, `src/io.blood`; `src/main.blood` provides `ontzip.bed.gz.GzC`.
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
- Tests: 17 in `tests/bed_tests.blood` (12 ported + 5 new: registry/format mapping, codec
  dispatch, detection/range splitting, CLI plain+gzip enc/dec/auto/bench/info, CLI multi-block);
  selftest adds "bed codec round-trip" (11/11).

**Track W2A-GATES — root gates (final tree, 2026-12-28):** `blood check` ok; `blood lint` 0
findings; `blood test` **200/200**; `blood build -o build/ontzip` ok; `./build/ontzip selftest`
**11/11**; `build/ontzip` 3,437,075 B sha256
`6492d961f3985b7a7b93f11cb10ff0fda98ca5885a9913b6b109e5a1fe9ff304`; `make linux` ok;
`build/ontzip-linux` 3,799,144 B static x86-64 ELF sha256
`bf7fc67834882b62df69dfd6f6b314cc517b8bf049a39fc9d41af6e292a7ff1f` (runtime on x86-64 Linux
unverified locally). Conformance/red-team/fuzz suites were not rerun for Wave 2A (Wave 3 results
remain the last full run).

## Wave 2C — BAMZ v3 and native CRAM v3.1

Measured 2026-12-28 on Apple M4 Pro (12 cores, 24 GB RAM, macOS arm64), Blood 0.0.25, zig
0.17.1, samtools 1.25. Root CLI, 8 MiB blocks, 4 threads; host load varied, timings are
single-run and should be read as approximate.

### BAMZ v3 (`--codec bam2`, codec ID 7, payload `BAMZ` version 3)

| Corpus | Raw BAM | Bases | **ONTZ bam2 v3** | bits/base | vs CRAM v3.1 | vs CRAM -9 | vs BGZF | vs v2 | Enc s | Dec s |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `demo_tumor.bam` (chr20.fna) | 382,070,490 | 224,492,945 | **95,011,691** | 3.3858 | **-13.79%** | -13.48% | 2.185x | -1.28% | 286 | 356 |
| `demo_normal.bam` (chr20.fna) | 163,501,549 | 97,084,611 | **42,775,170** | 3.5248 | **-11.27%** | -10.97% | 2.104x | -1.21% | 191 | 188 |
| `demo.bam` (demo.fasta) | 128,498,002 | 71,426,197 | **31,324,387** | 3.5084 | **-41.92%** | -41.69% | 2.234x | -11.60% | 100 | 84 |

- Decoded uncompressed BAM SHA-256: tumor `a125889076873e9a212d0188724067cdbbc0581a9ea3b191a9a7712e0445981c`,
  normal `656f95f8b735be02e3cde957315a507e4e01a3d51252fdadece0f1e3d87d8a62`, demo
  `cdb6ed56e3f7e98b164c572d06103036eb871c8daadd26eef07bd553fc2c81d1` — all match the raw
  BAM (`gzip -dc`).
- Root CLI 8 MiB block containers are slightly smaller than the C CLI 32 MB block sizes:
  95,011,691 vs 95,012,063 B tumor (-372 B), 42,775,170 vs 42,775,177 B normal (-7 B),
  31,324,387 vs 31,325,536 B demo (-1,149 B). Container overhead for 12/5/4 blocks is
  816/592/544 B.
- Encode/decode are compute-bound on the 256×2 int8 MLP: ~0.86–1.33 MB/s 4T encode and
  ~0.87–1.53 MB/s 4T decode on these runs (tumor decode 356 s, normal 188 s, demo 84 s).
  BAMZ v1 rANS remains the fast path.
- Model: 564,912 B int8 MLP (`src/ffi/bamz2_model.h`, regenerated from `model.bamq`); payload
  version 3 (legacy decode-only in the current build; v2 and v3 blocks decode).
- Tests: `tests/bam_tests.blood` adds model size 564,912, block decode via
  `decode_block_public`, CLI round-trip, and payload version 3 checks.

### Native CRAM v3.1 (`--codec cram`, codec ID 11, payload `CRAM` version 3)

| Corpus | BAM (BGZF) | Bases | CRAM stream | ONTZ container | bits/base | vs samtools CRAM v3.1 | vs CRAM -9 | Enc s | Dec s | SAM SHA-256 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| `demo_tumor.bam` (chr20.fna) | 207,601,904 | 224,492,945 | 113,430,267 | **113,431,211** | 4.0422 | +2.92% | +3.29% | 15.2 | 5.0 | `dc516cf2…` |
| `demo_normal.bam` (chr20.fna) | 90,012,452 | 97,084,611 | 49,525,742 | **49,526,174** | 4.0811 | +2.74% | +3.08% | 8.2 | 2.2 | `fb520c2a…` |
| `demo.bam` (demo.fasta) | 69,977,139 | 71,426,197 | 41,417,516 | **41,417,884** | 4.6389 | **-23.21%** | -22.91% | 31.8 | 13.0 | `7261aa72…` |

- `samtools CRAM v3.1` default sizes: 110,211,169 / 48,205,626 / 53,936,768 B; L9:
  109,816,467 / 48,047,252 / 53,724,957 B. Our CRAM is ~2–3% larger than samtools default on
  tumor/normal and 23.2% smaller on demo (the demo QS block compresses better with our rANS
  Nx16 variant search).
- SAM output matches `samtools view -h --no-PG -T ref` SHA-256 on all three corpora; external
  CRAM fixtures (`sample_default.cram`, `sample_bzip2.cram`, `sample_lzma.cram`) match
  `samtools view -h --no-PG -T ref` byte-for-byte.
- Integrated fixed-Huffman gzip is +1.05% / +0.72% / +1.93% larger than the zlib-deflate
  prototype (112,251,282 / 49,173,780 / 40,632,608 B stream). CRAM encode is single-threaded;
  decode writes SAM directly to the output path.
- Archive CRAM (`sample_archive.cram`, methods 2/6/7/8) fails cleanly at method 6 with
  `unsupported block method=6` and leaves no output. Methods 0/1/2/3/5 and tok3 rANS (8) are
  supported; methods 4/6/7 and tok3 arith are not.
- Container overhead: 944 B (14 blocks tumor), 432 B (6 blocks normal), 368 B (5 blocks demo).
- Tests: `tests/cram_tests.blood` (3 tests) + `tests/fixtures/cram/` (ref.fa, sample.bam/sam,
  default/bzip2/lzma/archive CRAM).

## Wave 2E — BAMZ v4 and SF neural signal codec (2026-12-28)

Measured on Apple M4 Pro (12 cores, 24 GB RAM, macOS arm64), Blood 0.0.25, zig 0.17.1. Root
CLI, 4 threads, 8 MiB default blocks unless noted; host load was high (load average 25–35), so
timings are single-run under contention and should be read as approximate.

### BAMZ v4 (`--codec bam2`, codec ID 7, payload `BAMZ` version 4, `B4` container)

| Corpus | Raw BAM | Bases | **ONTZ bam2 v4 (8 MiB)** | bits/base | vs CRAM v3.1 | vs BAMZ v3 | Enc s | Dec s | Decoded SHA-256 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| `demo_tumor.bam` (chr20.fna) | 382,070,490 | 224,492,945 | **93,540,363** (12 blocks) | 3.3334 | **-15.13%** | **-1.55%** | 1335 | 1023 | `a1258890…` ✓ |
| `demo_normal.bam` (chr20.fna) | 163,501,549 | 97,084,611 | not run (handoff 42,464,759) | — | — | — | — | — | `656f95f8…` |
| `demo.bam` (demo.fasta) | 128,498,002 | 71,426,197 | not run (handoff 31,230,367) | — | — | — | — | — | `cdb6ed56…` |

- BAMZ v4 adds a 640×2 int8 MLP quality model (111 v2fix features, 1,134,384 B BAMQ embedded
  in `src/ffi/bamz2_model.h`) and the `B4` container: global AUX streams (MM/MD/ML/REST/STRUCT
  stripped from blocks, concatenated across all blocks, compressed once with zstd -19) plus a
  global cross-block SEQ/QUAL dedupe plan (supplementary/secondary records whose SEQ is a
  hard-clipped substring of their primary are skipped; decoder post-pass reconstructs SEQ/QUAL
  across blocks). `B4` = `B4` + `nblocks` u32 + per block `[raw_len u32, comp_len u32,
  payload]`; block 0 payload embeds the global section after header/ref (`PFLAG_GLOBAL = 8`,
  `nblocks` in header reserved u16 at offset 6, `u32 glen` + global section); global section =
  `u32 5` + five streams `[total, clen, method, bytes, lens[nblocks]]` + plan `[n_plan, raw_len,
  clen, method, bytes]` (`AUX_GLOBAL_METHOD = 5`). ONTZ outer container keeps codec ID 7,
  40-byte block headers, and the `OIDX` footer (816 B overhead for 12 blocks).
- The 32 MB-block handoff reference sizes are 93,539,649 / 42,464,759 / 31,230,367 B on
  tumor / normal / demo; the root 8 MiB tumor container is **+714 B larger** than the 32 MB
  handoff reference (93,540,363 vs 93,539,649 B; 12 vs 4 blocks; the non-AUX per-block streams
  compress slightly differently, while the global AUX section is identical). The earlier
  "102 B smaller" claim in the Wave 2E report was an arithmetic error and is corrected here. The handoff C selftest on `sample.bam` matches exactly (51,475 raw -> 11,837 B,
  1 block); multi-block 4096/1024 block-size round-trips match. Root tumor decode: 1,023.1 s
  (0.3734 MB/s, 4T under load) -> 382,070,490 B uncompressed BAM, SHA-256 `a1258890…` matches
  the handoff target; `samtools view` SHA-256 `6dfe71de…` matches the original BGZF input
  (207,601,904 B). Normal and demo were not rerun on root (handoff reference sizes and SHAs
  above).
- `decode_block_public` decodes block 0 (self-contained); blocks > 0 are stripped and cannot be
  decoded standalone. This is a documented limitation: `bam2sam`/random access on multi-block
  BAM2 containers fail at block > 0 (platform tests use single-block BAMs). Legacy BAMZ v2/v3
  payloads decode (decode-only) alongside v4.
- Tests: `tests/bam_tests.blood` "bamz v4 model size and cli roundtrip" (model length
  1,134,384, payload version 4, `decode_block_public`, CLI round-trip); full `bam_tests.blood`
  14/14.

### SF neural signal codec (`--codec signal-sf`, codec ID 13)

| Corpus | Input B | Model | Params | **ONTZ SF B** | bits/sample | vs strongest baseline | Enc / Dec (Wave 5D; load noted) | Decoded SHA-256 |
|---|---:|---|---|---:|---:|---|---|---|
| `signal_subset.ontr` (69,097,518 samples) | 138,208,120 | `model_ss_128.sfm` (78,424 B raw / 57,030 B stored) | lr 0.003, decay 0, bias 0 | **55,669,815** (3 blocks, 64 MiB) | **6.4454** | **-6.95%** vs VBZ 59,830,803; **-6.06%** vs FLAC -8 59,259,707; **-0.75%** vs SCM3 56,092,001 | 33.5 s (4T, load 96; 61.0 s user) / 113.5 s (4T, load 40–90; 58.8 s user) | `b647f6ca…` ✓ |
| `plasmid_556.pod5` (654,130,945 samples) | 556,222,416 | `model_fast64.sfm` (45,904 B raw / 35,915 B stored) | lr 0, decay 0, bias 0 | **502,486,508** (93 blocks) | **6.1454** | **-9.30%** vs VBZ 553,997,927; **-9.23%** vs FLAC -8 553,602,435; **-1.80%** vs SCM3 511,722,541 | 435 s (4T, load 40–90; 322.5 s user) / 194 s (4T, load 40–90; 303.1 s user) | `342d303b…` ✓ |
| `chrom_acc_576.pod5` (282,753,070 samples) | 245,311,232 | `model_chrom_128.sfm` (84,216 B raw / 61,148 B stored) | lr 0.003, decay 0, bias 0 | **226,750,552** (75 blocks) | **6.4155** | **-7.37%** vs VBZ 244,780,185; **-6.52%** vs FLAC -8 242,558,776; **-1.49%** vs SCM3 8M 230,175,242; **-1.12%** vs SCM3 64M 229,329,414 | 343 s (4T, load 23–48; 244.4 s user) / 158 s (4T, load 23–48; 228.4 s user) | `98e2130d…` ✓ |
| `plasmid_556.pod5` v3 384×3 | 556,222,416 | `model_plasmid_v3.sfm` (452,016 B raw / 270,750 B stored) | lr 0, decay 0, bias 0, ad_lr_w 1e-6, ad_group_mode 1 | **498,773,529** (93 blocks) | **6.09998** | **-9.97%** vs VBZ 553,997,927; **-9.90%** vs FLAC -8 553,602,435; **-2.53%** vs SCM3 511,722,541; **-0.74%** vs v2 fast64 | 1209 s (8T, load 32–90; 4379 s user; 1.08 MB/s raw signal wall, 2.39 MB/s 8T-equiv) / 1072 s (8T, load 32–48; 4264 s user; 1.22 MB/s wall, 2.45 MB/s 8T-equiv) | `342d303b…` ✓ |
| `plasmid_556.pod5` QAT 384×3 | 556,222,416 | `model_plasmid_qat384.sfm` (442,704 B raw / 192,661 B stored) | lr 0.010, decay 0, bias 15 | not run (tiny fixture ✓) | — | — | — | `342d303b…` (prototype) |


Wave 5D (2026-12-29) sped up the SF v3 codec without changing container bytes or decoded
SHA-256: plasmid v3 8T-equivalent 2.39 MB/s encode / 2.45 MB/s decode raw signal (wall
1.08 / 1.22 MB/s under host load 32–90; pre-Wave 5D baseline 0.454 MB/s at load 5–7); the
rebased build (`1a8fdfd`, host load ~2) re-verified all four container and decoded SHA-256
byte-identical and ran plasmid v3 at 530.9 s enc / 526.7 s dec wall (2.46 / 2.48 MB/s wall,
2.98 / 2.96 MB/s 8T-equivalent); fast64 1.33x user/cycles and 1.70x fewer instructions;
ss_128 1.31x user/cycles and 1.72x
fewer instructions; chrom verified byte-identical. Container SHA-256 matches baseline for
plasmid v3 (`8146a4c7…`), fast64 (`82efc046…`), ss_128 (`3b5c1310…`) and chrom
(`82308e1b…`); decoded SHA-256 matches all corpora. See `docs/EXPERIMENTS.md` §Wave 5D for
slice, full-corpus and concurrent-workload numbers.


Wave 8B (2026-12-31) added ordered streaming POD5 decode/encode in `src/ffi/sf_api_impl.c`
with no container or decoded SHA-256 change: full plasmid v3 8T encode max RSS 4.00 GB
(Wave 5D rebased) / 2.87 GB (old binary under load 4-90) -> 1.22 GB (peak footprint
0.59 GB), 771.49 s real / 3911.84 s user / 27.86 s sys / 47.8287e12 instructions /
13.6943e12 cycles under load ~17-24; decode max RSS 2.22 GB -> 0.58 GB (peak footprint
0.65 GB), 1133.16 s real / 4359.54 s user / 17.09 s sys / 47.3477e12 instructions /
14.1483e12 cycles under load 154 (old binary 1289.70 s / 4471.86 s user under load 29-44;
Wave 5D rebased 526.74 s / 3540.50 s user / 47.310e12 instructions / 12.821e12 cycles
under load ~2), container SHA-256 `8146a4c7...` and decoded SHA-256 `342d303b...`
identical. `signal_subset` ONTR remains whole-file (365 MB enc / 215 MB dec; container
`3b5c1310...`, decoded `b647f6ca...` unchanged). SME batch-16 SMOPA SF decode
(`experiments/sme-sf/`) was rejected: full plasmid v3 8T hybrid user 3883.53 s / cycles
12.833e12 / instructions 35.922e12 vs NEON 4577.52 s / 14.635e12 / 47.819e12 (1.18x
user, 1.14x cycles; wall 1238.59 s vs 854.20 s under load 11.8->59.1), ss_128 ONTR 4T
55.68 s vs 54.06 s user (0.97x); details `docs/EXPERIMENTS.md` Wave 8B and
`experiments/sme-sf/RESULTS.md`.
Rebased onto `8090544` the full plasmid v3 runs re-verified byte-identical: decode 1030.81 s
real / 4213.59 s user / 47.4205e12 instructions / 14.1744e12 cycles / maxrss 592.8 MB /
footprint 577.7 MB (load 49.75->9.32), encode 666.91 s / 3955.18 s user / 47.8020e12
instructions / 13.7022e12 cycles / maxrss 1.187 GB / footprint 559.6 MB (load 9.32->4.85),
decoded `342d303b...` and container `8146a4c7...` both match.

- SF neural codec = SCM3 predictor/config selection + int8 MLP (NEON SDOT on arm64, scalar
  fallback elsewhere) + range coder with adaptive bias. v3 adds NF 128 features (104..127),
  QAT-pf per-feature input scales, a fullW output-layer online adapter (`--sf-ad-lr-w`,
  `--sf-ad-group-mode`), a static 144×8 uint16 eb table (2304 B, trained per corpus and
  range-coded), 16-bit h3 output layer K=2 for h3>0 models, bias modes 17..23, and vendored
  LZMA_Alone model compression (codec 2; codec 0 raw, codec 1 zstd-19). ONTR containers use
  ONTZ codec 13 with `SF01` blocks (version 2: 36-byte header with flags, model_len, lr_x,
  decay_x, bias_mode, ad_lr_w_x1e9, ad_group_mode + optional model pack + optional 2304-byte
  eb table + optional 16-byte ONTR header + 54-byte meta × n + 8-byte params × n + rc/eb/x0
  length tables + streams); block 0 carries the model, eb table, and ONTR header, later blocks
  carry none; default block size 64 MiB. POD5 containers use ONTZ codec 13 with `P5MD` block 0
  (v1 raw or v2 zstd wrapper: `P5MD`, version 2, reserved u8, reserved u16, raw_len u32,
  comp_len u32, zstd bytes), `SFMD` model block (version 3, 32-byte header with model_len,
  lr_x, decay_x, bias_mode, ad_lr_w_x1e9, ad_group_mode, model pack), `SFEB` eb-table block
  (version 1, 2304 bytes), `P5SG` signal blocks (version 2: 16-byte header + zstd-19
  compressed SFB1 header + streams, falling back to version 1 when compression does not help),
  and `P5FB` fallback blocks; the P5MD blob table `reserved` u16 stores the VBZ version (0
  current, 1 legacy 1.5.0); default block size 8 MiB (raised to the P5MD metadata length when
  larger, e.g. 51,782,148 B on plasmid). Decoders accept SF01 v1/v2, SFMD v1/v2/v3, model
  codecs 0/1/2, and P5SG v1/v2.
- QAT 384×3 full-corpus plasmid: not rerun for v3 (tiny fixture ✓). `tiny_vbz.pod5` with
  `model_plasmid_qat384.sfm`, lr 0.010, bias 15 round-trips byte-exactly (model 192,661 B,
  lr_x 1000, bias_mode 15) and the model selftest passes; v2 prototype full-corpus reference:
  500,577,583 B (6.12204 b/s, -9.64% vs VBZ 553,997,927, -9.58% vs FLAC -8 553,602,435,
  -2.18% vs SCM3 511,722,541).
- Exact size deltas vs the v3 prototype binary: plasmid v3 498,772,344 -> 498,773,529 B
  (+1,185 B = model pack +1,149 B [270,750 vs 269,601] + SFMD v3 header +20 B + P5MD v2
  wrapper +16 B; rc 412,434,740 and eb 84,915,757 match exactly). Plasmid fast64 502,486,974 ->
  502,486,508 B (-466 B = model pack -502 B [35,915 vs 36,417] + SFMD/P5MD +36 B; rc
  416,382,530 and eb 84,915,757 match exactly). Chrom 226,749,996 -> 226,750,552 B (+556 B =
  model pack -745 B [61,148 vs 61,893] + framing +36 B + rc +1,274 B; eb 38,033,461 matches).
  Signal_subset 55,669,589 -> 55,669,815 B (+226 B = model pack -807 B [57,030 vs 57,837] +
  framing +344 B + rc +689 B; eb 9,336,060 matches). The small rc deltas on the two lr=0.003
  runs are consistent with floating-point contraction/rounding differences in the adaptive
  bias update between the prototype binary and the root build; root's `bias_update` matches
  the prototype source exactly and all decoded SHA-256 values match the corpora.
- Model is embedded in the bitstream: `dec` needs no `--model`; `enc`/`bench` require
  `--model <path>` and accept `--sf-lr F`, `--sf-decay F`, `--sf-ad-lr-w F` (0..1, stored
  ×100000 or ×1e9), `--sf-bias-mode N` (0..23), and `--sf-ad-group-mode N` (-1..23). `info`
  prints format/codec/blocks/bytes/model/params and
  `--json`; `info --deep` is rejected for SF containers (exit 2). `bench --codec signal-sf`
  encodes with 1 and N threads, checks container byte-identity, decodes both, and verifies
  round-trip. SF encode/decode require file paths (stdin rejected) and write file outputs
  atomically (temp sibling + rename).
- POD5 SF fixes over the prototype: zero-row reads no longer consume a blob, uncompressed
  (`kind=1`) blobs are neural-coded and emitted raw, legacy VBZ blobs recompress with the
  legacy 1.5.0 path, and `read_sigma` handles zero-sample reads. All four POD5 fixtures
  (`tiny_vbz`, `tiny_fallback`, `tiny_uncompressed`, `tiny_legacy`) round-trip byte-exactly.
- Limitations: block-level `codec.decode_into` decodes only SF01 block 0 (model + header
  present); later SF01 blocks and POD5 blocks are not standalone-decodable; `verify`/random
  access are not supported for multi-block SF containers; `info` `raw_bytes` for POD5 SF
  containers is the sum of block raw lengths (P5MD + P5FB + SFMD + P5SG), not the original
  POD5 file size.
- Tests: `tests/sf_tests.blood` (5 tests: codec mapping + model selftest, ONTR CLI round-trip
  with model/multi-block/lr-decay-bias/v3 adapter/block decode/model-missing/corruption, POD5
  CLI round-trip on all four fixtures + v3 adapter, model codecs 0/1/2, bench/model/flag
  checks).

## Wave 2G1 — VCF3, CRAM v2, BEDZ v2 (2026-12-28)

Measured on Apple M4 Pro (12 cores, 24 GB RAM, macOS arm64), Blood 0.0.25, zig 0.17.1. Root
CLI, 4 threads unless noted; host load varied, timings are single-run and approximate. All
round-trips SHA-256 verified. This section supersedes the Wave 2A VCF2/BEDZ and Wave 2C CRAM
numbers for current builds.

### VCF3 (`--codec vcf`, codec ID 6, payload `VCF3` version 1, `VCFR` fallback)

> **Superseded for current builds by Wave 6C VCF4 (see the Wave 6C section at the end of
> this file).** VCF3 archives remain decode-only legacy; the numbers below are the VCF3
> baseline used for the VCF4 delta.

| Corpus | BGZF B | Raw B | Records | VCF3 payload B (blocks) | ONTZ container B | bits/record | vs BGZF | vs VCF2 | vs zstd -19 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| GIAB HG001 happy, 32 MiB | 102,304,634 | 1,160,380,574 | 5,856,769 | 21,031,080 (35) | **21,033,368** | 28.7272 | **-79.440%** | **-0.745%** | **-68.367%** |
| GIAB HG001 happy, 64 MiB | 102,304,634 | 1,160,380,574 | 5,856,769 | 20,899,323 (18) | **20,900,523** | 28.5472 | -79.570% | -1.372% | -68.567% |
| HG002 SV Tier 1 v0.6, 32 MiB | 25,738,211 | 154,770,760 | 74,012 | 10,472,235 (5) | **10,472,603** | 1131.95 | **-59.311%** | **-60.691%** | **-34.669%** |
| HG002 SUP WF SV, 32 MiB | 44,040,868 | 546,000,094 | 35,807 | 20,640,695 (17) | **20,641,831** | 4611.54 | **-53.130%** | **-86.118%** | **-25.416%** |

- VCF2 comparison uses the Wave 2A 32 MiB container sizes: GIAB 21,191,237 B, Tier 1
  26,641,900 B, SUP 148,698,125 B. zstd -19 whole-file: GIAB 66,491,739 B, Tier 1 16,030,030 B,
  SUP 27,675,858 B.
- ONTZ framing: payload sum + 2,288 B (35 blocks), + 368 B (5 blocks), + 1,136 B (17 blocks),
  + 1,200 B (18 blocks). GIAB 64 MiB payload is 131,757 B (-0.626%) smaller than 32 MiB.
- SHA-256: GIAB `de5edef1693fb800cd87286d5a2b36cabc8eaf3e3a6319be2d01566f08a428db`, Tier 1
  `acb72e39b603bfdb70cf0263a47edc25a339c8855c4b056fa7b0a30716a54184`, SUP
  `787c06c909a44a52b01441bb8fa5783a7a439413f2f14fb93f52d2eff307d37b`.
- Speed: GIAB bench 32 MiB 1T enc 163.8 / dec 175.0 MB/s, 4T enc 443.7 / dec 559.5 MB/s, RSS
  1,426.7 MB; streaming 4T GIAB enc 2.73 s (424.6 MB/s) / dec 4.24 s (273.8 MB/s); Tier 1 enc
  7.35 s / dec 0.48 s; SUP enc 5.08 s / dec 1.30 s.
- VCF3 adds named zstd-19/raw side streams, long REF/ALT (>64 B), INFO strategies (derived
  END/SVLEN, ANN split, RNAMES 122-bit UUID packing, ClusterIDs/ExactMatchIDs/REFWIDENED,
  generic `i:<KEY>`), ID prefix/number/suffix coding, and 32 MiB-tuned contexts. Legacy
  VCF1/VCF2 payloads decode (decode-only); VCF3 was current in Wave 2G1 (superseded by Wave 6C VCF4).

### CRAM v2 (`--codec cram`, codec ID 11, payload `CRAM` version 3)

| Corpus | BAM BGZF B | Bases | CRAM v2 stream B | ONTZ container B | bits/base | vs samtools default | vs CRAM v3 | Writer→htslib SHA-256 | htslib→reader SAM SHA-256 |
|---|---:|---:|---:|---:|---:|---:|---:|---|---|
| `demo_tumor.bam` + `chr20.fna` | 207,601,904 | 224,492,945 | 109,228,327 | **109,229,271** | 3.8924 | **-0.892%** | **-3.704%** | `6dfe71de…` | `dc516cf2…` |
| `demo_normal.bam` + `chr20.fna` | 90,012,452 | 97,084,611 | 47,817,698 | **47,818,130** | 3.9403 | **-0.805%** | **-3.449%** | `7c707cf8…` | `fb520c2a…` |
| `demo.bam` + `demo.fasta` | 69,977,139 | 71,426,197 | 39,451,337 | **39,451,705** | 4.4187 | **-26.856%** | **-4.747%** | `557f9e54…` | `7261aa72…` |
| `demo_tumor.bam` L9 (codec-level) | 207,601,904 | 224,492,945 | 109,136,964 | — | 3.8892 | -0.975% | -3.785% | — | — |

- Baselines: Wave 2C root CRAM v3 stream 113,430,267 / 49,525,742 / 41,417,516 B; samtools
  default 110,211,085 / 48,205,515 / 53,936,592 B. Container overhead 944 / 432 / 368 B for
  14 / 6 / 5 blocks.
- `samtools quickcheck` ok on all three; writer→htslib record SHA-256 matches `samtools view`
  on the input BAM; htslib→reader full SAM SHA-256 matches `samtools view --no-PG -h -T ref`.
- Root `bench --codec cram` on tumor (single-threaded): enc 38.4 MB/s, dec 464.8 MB/s, RSS
  906.8 MB. Level 6 is the CLI default; level 9 is optional via the native API
  (`encode_handle`/`cram_encode_handle`), with fixture round-trip coverage in `cram_tests`.
- CRAM v2 adds dynamic-Huffman DEFLATE, MD/NM/RG omission and regeneration, feature-encoding
  fixes, rANS variant pruning, branchless decode, buffered reference load, unrolled MD5,
  slicing-by-8 CRC32, and fast SAM formatting.

### BEDZ v2 (`--codec bed`, codec ID 10, payload `BEDZ` version 2)

| File | Raw B | BEDZ v1 B | BEDZ v2 B | ONTZ container B | v1→v2 | vs zstd -19 | vs gzip -9 | vs bgzip -l 9 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `giab_hg001_happy.bed` (BED5) | 166,794,900 | 11,339,335 | **10,745,551** | 10,745,826 | -5.236% | -66.090% | -73.814% | -67.502% |
| `human_GRCh38_trf.bed` (BED3) | 7,594,623 | 964,933 | **963,064** | 963,147 | -0.194% | -42.296% | -61.765% | -48.571% |
| `hg001_calls.bed` (BED6 + track) | 228,074 | 981 | **962** | 1,045 | -1.937% | -95.451% | -97.169% | -96.788% |
| `hg002_benchmark_v4.2.1.bed` (BED3) | 11,494,021 | 1,639,132 | **1,214,448** | 1,214,531 | -25.909% | -49.316% | -68.108% | -59.053% |
| `hg002_sv_tier1_v0.6.bed` (BED3) | 725,960 | 154,327 | **119,525** | 119,608 | -22.551% | -44.344% | -60.403% | -50.947% |
| `chrom_acc_pba15156_pileup_A0.bed.gz` (BED18) | 417,539,127 | 10,527,309 | **7,133,924** | 7,134,583 | -32.234% | -81.561% | -86.764% | -84.635% |
| `hg002_benchmark_v4.1_draft.bed.gz` (BED3) | 11,495,169 | 1,639,033 | **1,213,935** | 1,214,018 | -25.936% | -49.414% | -68.121% | -59.074% |

- BEDZ v2 container sizes match the codec package exactly; root ONTZ adds 83 B for 1 block,
  275 B for 5 blocks, 659 B for 13 blocks (83 + 48*(nblocks-1)). All 7 files round-trip SHA-256
  (`giab_hg001_happy.bed` `8ec49d7a…`; pileup raw `acff2922…`; draft raw `87a06d48…`).
- Original BGZF sizes: pileup 55,948,955 B (v2 container 7.842x smaller, -87.249%), draft
  3,836,289 B (3.160x smaller, -68.357%).
- Root `bench --codec bed` (4T): GIAB enc 193.0 / dec 259.4 MB/s, RSS 412.1 MB; pileup enc
  454.5 / dec 719.1 MB/s, RSS 1,051.3 MB. BEDZ v2 adds rich models (BED3 START context,
  end-derived DNA START, 186,624-ctx DNA, DNA_ALT paired alt column, order-2 DICT, derived
  D_SUB2/D_SUB3/D_PCT, gap mode selection, `RICH_MIN_LINES = 100,000` per block). Legacy
  BEDZ v1 archives decode (decode-only); BEDZ v2 is current.

## Wave 2G3 — FQZ9 fastq-nn codec (2026-12-28)

FQZ9 replaces FQZ6 as root codec 12 (`--codec fastq-nn`, alias `fqz9`, container
`CODEC_FASTQ_NN = 12`, format `FORMAT_FASTQ = 2`, payload magic `FQZ9`, registry
format_version 2; `src/fastq/nn_codec.blood`, `src/ffi/fqz9_qual.c` + `model.h`/`featstate.h`/
`rc.h`/`fqz9_model.h`). Whole-file archive with FQZ5 tokenized header + raw SMix sequence +
learned int8 embedding-MLP quality coder (160 causal features, dim2n embeddings D=560 fast2 /
D=578 fast2x2, 6-bit per-table embedding quantization, 64-bit range coder, 20-bit frequency
totals, T = clamped `--threads` 1..4 stored in the archive) + zstd -19 model section
(`[u32 raw_len LE][zstd frame]`). Default model `models/gm_fast2_dim2n_h192_all.bin` embedded
in C (`src/ffi/fqz9_model.h`, 503,093 B raw); `--model` selects
`models/zymo_fast2_dim2n_h192_all.bin` or `models/16s_fast2x2_h192_all.bin`; FQZ8 fast2 models
(same FQ8M format) remain loadable. Container mapping A: file codec 12, blocks are
`CODEC_STORE` chunks of the archive (default 8 MiB), footer index; decode concatenates chunks
and decodes the FASTQ. Whole-file in memory; sequential-only; legacy FQZ6 archives decode
(decode-only; embedded model, no external model file needed).

| Corpus | Raw | FQZ5 | CoLoRd | SPRING | **FQZ9** | Blocks | Enc | Dec | Peak RSS (enc / dec) |
|---|---:|---:|---:|---:|---:|---:|---|---|---|
| `gm24631_271.fastq.gz` | 246,637,171 | 81,856,090 | — | 85,078,528 | **77,103,847** (5.0144 b/b, 3.199x) | 10 | 256.6 s (0.961 MB/s) | 230.3 s (1.071 MB/s) | 0.65 GB (653,377,536 B) / 0.78 GB (778,518,528 B) |
| `zymo_gut_200k.fastq.gz` | 711,760,223 | 168,120,059 | 183,765,606 | 207,489,536 | **155,630,021** (3.9190 b/b, 4.573x) | 19 | 545.6 s (1.305 MB/s) | 505.8 s (1.407 MB/s) | 1.72 GB (1,722,040,320 B) / 1.70 GB (1,697,054,720 B) |
| `bact_16s_barcode05.fastq` | 1,039,248,644 | 304,824,907 | 310,677,652 | 348,765,696 | **287,299,511** (4.4838 b/b, 3.617x) | 35 | 1049.3 s (0.990 MB/s) | 934.2 s (1.112 MB/s) | 2.36 GB (2,362,998,784 B) / 2.84 GB (2,837,446,656 B) |

Peak RSS in the table is the Wave 4C final-build remeasurement (bytes and SHA-256 unchanged); Wave 2G3 times are retained here and Wave 4C times are in the Wave 4C section below.

- gm: **-5.81% vs FQZ5**, -9.37% vs SPRING, -22.00% vs zstd -19, -30.81% vs gzip -9; SHA-256
  `417e1b94…` match; `verify` 10/10, `info --deep` 3,886 records / 123,012,560 bases.
- zymo: **-7.43% vs FQZ5**, -15.31% vs CoLoRd, -24.99% vs SPRING, -27.55% vs zstd -19, -43.08%
  vs gzip -9; SHA-256 `4fb5bda6…` match; `verify` 19/19 (raw_bytes 711,760,223).
- 16S: **-5.75% vs FQZ5**, -7.52% vs CoLoRd, -17.62% vs SPRING, -28.41% vs zstd -19, -42.90%
  vs gzip -9; SHA-256 `d8ea3349…` match; `verify` 35/35 (raw_bytes 1,039,248,644).
- Model container is zstd -19 instead of the handoff's xz -9e (no liblzma dependency): gm
  342,289 B vs xz 338,412 (+3,877), zymo 327,147 vs 324,768 (+2,379), 16s 325,421 vs 320,372
  (+5,049). Root archive sizes 77,103,159 / 155,628,757 / 287,297,223 B vs handoff xz archives
  77,099,282 / 155,626,378 / 287,292,174 B; ONTZ framing adds 48 + 64 × blocks bytes (688 /
  1,264 / 2,288 B).
- Quality coder bits/qual: gm 3.3126, zymo 3.4753, 16S 3.6370 (handoff verified; section sizes
  unchanged by the zstd model container). Handoff slice speed: FQZ9 is ~1.05x (gm), ~1.13x
  (zymo), ~1.23x (16S) slower than FQZ8 fast2, i.e. ~1.8x / ~1.8-2.0x / ~1.65-1.86x faster
  than FQZ6.
- Commands:
  ```
  gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip enc --codec fastq-nn --threads 4 - /tmp/gm.ontz
  ./build/ontzip dec /tmp/gm.ontz - | shasum -a 256
  gzip -dc corpora/wave2/zymo_gut_200k.fastq.gz | ./build/ontzip enc --codec fastq-nn --model models/zymo_fast2_dim2n_h192_all.bin --threads 4 - /tmp/zymo.ontz
  ./build/ontzip enc --codec fastq-nn --model models/16s_fast2x2_h192_all.bin --threads 4 corpora/wave2/bact_16s_barcode05.fastq /tmp/16s.ontz
  ./build/ontzip verify /tmp/gm.ontz
  ./build/ontzip info --deep /tmp/gm.ontz
  ```
- Limits: 4-line FASTQ with UUID headers (`@<uuid36> key=value ...`), plus line exactly `+`,
  non-empty sequences, quality bytes inside the model alphabet (gm 34..121 plus 123; zymo/16s
  34..83); gzip input rejected (pipe `gzip -dc`); `--ref`/`--index` rejected; sequential-only
  (`index build` rejects codec 12, `get-range` rejects codec 12). Legacy FQZ6 archives decode
  (decode-only; embedded model).

## Wave 4B — random access for FQZ9, FAST5, SLOW5/BLOW5 (2026-12-28)

Final-build (`2112a80`) re-run of the Wave 4B random-access paths; exact container bytes/SHA-256
and timings are in the Wave 2H2b provenance table below. Original Wave 4B implementation results
(build `79c0de87…`) are in `docs/SPEC.md` §4 Wave 4B and `docs/EXPERIMENTS.md`.

- **FQZ9 v2 (`--codec fastq-nn --random-access --index`):** full gm container **78,225,912 B**
  (sha256 `78fc70eb…`, 10 blocks, 120 chunks, 5.0873 b/b; +1,122,065 B / +1.455% vs v1
  77,103,847 B) + sidecar **106,084 B** (3,886 records); decoded SHA-256 `417e1b94…` matches;
  enc 182.43 s / dec 91.47 s, RSS 625,541,120 / 381,976,576 B. `get-record` 0/1000/2000/3885:
  1,299 / 1,294 / 1,369 / 721 ms; `get-read` UUID `60cb321e-8438-4025-ab92-db192f794e82`:
  1,319 ms (output sha256 `e6f6e673…`); `get-range 100000000 4096`: 1,420 ms; record 0 and
  range slices byte-exact vs `gzip -dc` stream (`cmp` rc=0). v1 archives remain decodable and
  fall back to full-archive decode for index/get-record/get-range.
- **FAST5/SLOW5/BLOW5 `.oidx`:** PAF FAST5 `--codec fast5 --index` and PAF BLOW5 `--codec
  blow5 --index` produce the same containers as without `--index` plus `.oidx` sidecars;
  `get-record` 0/1/1234/3999 latencies and byte lengths are recorded in the Wave 2H2b
  provenance table. `get-range` full-decodes and slices; `get-region` fails cleanly with
  `region index not available` for codecs 8/9/12.

## Wave 4C — bounded peak RSS (FQZ9, FAST5/SLOW5, BAMZ v4, ONTC) (2026-12-28)

Final build (rebased onto Wave 4B `954ced0`/`de938a2`) `build/ontzip` 8,705,283 B sha256
`43009e5c…`; `build/ontzip-linux` 8,668,712 B sha256 `ffa78b76…`; `blood test` 261/261,
`selftest` 33/33. All compressed bytes and SHA-256
values are unchanged from the baseline (`7bf9b08`, `build/ontzip` 8,488,147 B sha256
`4014baef…`); measurements are `/usr/bin/time -l` peak RSS on Apple M4 Pro, 4T, 8 MiB blocks
(FQZ9/FAST5/SLOW5/BAMZ v4), single runs under concurrent host load.

### FQZ9 (`--codec fastq-nn`)

| Corpus | Container B (unchanged) | SHA-256 (unchanged) | Enc RSS baseline → new | Dec RSS baseline → new | Enc s | Dec s |
|---|---:|---|---:|---:|---:|---:|
| `gm24631_271.fastq.gz` | 77,103,847 | `da5cbf01…` | 1,311,293,440 → **653,377,536** (-50.2%) | 914,046,976 → **778,518,528** (-14.8%) | 328.4 | 255.7 |
| `zymo_gut_200k.fastq.gz` | 155,630,021 | `3631127b…` | 3,941,236,736 → **1,722,040,320** (-56.3%) | 2,339,258,368 → **1,697,054,720** (-27.5%) | 662.6 | 671.8 |
| `bact_16s_barcode05.fastq` | 287,299,511 | `3601d4d1…` | 4,420,730,880 → **2,362,998,784** (-46.6%) | 3,130,064,896 → **2,837,446,656** (-9.3%) | 1047.9 | 927.4 |

- Decoded SHA-256 matches raw for all three (`417e1b94…`, `4fb5bda6…`, `d8ea3349…`); baseline
  rerun of 16S encode measured 4,904,255,488 B under concurrent load (Wave 2G3 recorded
  4,420,730,880 B).
- FQZ9 encode uses offset-based raw access (`fqz9_qual_encode_mt_off`), exact raw capacity from
  file stat or a stdin temp file, and direct sequence/quality decode into the output buffer;
  `qbuf` retries on `-5` with a larger buffer. 16S decode floor is dominated by raw output
  (1,039,248,644 B), SMix history (512 MB), archive (287 MB), and chunk concatenation.

### FAST5 / SLOW5

| Corpus | Codec | Container B (unchanged) | SHA-256 | Enc RSS baseline → new | Dec RSS baseline → new | Enc s | Dec s |
|---|---|---:|---|---:|---:|---:|---:|
| `PAF27096_pass_d9de0dac_0.fast5` | FAST5 | 93,610,396 | `01f92b28…` | 941,031,424 → **582,221,824** (-38.1%) | 553,893,888 → **223,592,448** (-59.6%) | 59.5 | 4.98 |
| `paf_zstd_svb.blow5` | SLOW5 | 92,604,020 | `517d0f12…` | 899,809,280 → **446,382,080** (-50.4%) | 428,195,840 → **141,361,152** (-67.0%) | 62.0 | 5.70 |
| `uhr_rna004_20k.blow5` | SLOW5 | 655,761,223 | `7c58537a…` | 3,046,998,016 → **1,293,090,816** (-57.6%) | 3,086,958,592 → **205,701,120** (-93.3%) | 436.8 | 54.4 |

- Decoded SHA-256 matches raw (`06bc10ba…`, `10e12464…`, `bce9ba28…`). Streaming encode reads
  input via fd and writes ONTZ STORE blocks through `StoreWriter`; streaming decode uses
  `StoreReader` with in-memory fallback when `verbatim_len > 0`; stdin is copied to a temp file
  for FAST5/SLOW5. New test `fast5 slow5 stdin stdout streaming roundtrip` in
  `tests/fast5_slow5_tests.blood`.

### BAMZ v4 (`--codec bam2`)

| Corpus | Container B (unchanged) | SHA-256 | Enc RSS baseline → new | Dec RSS new | Enc s | Dec s |
|---|---:|---|---:|---:|---:|---:|
| `demo_tumor.bam` + `chr20.fna` | 93,540,363 | `73a2eb8a…` | 1,026,555,904 → **889,356,288** (-13.4%) | **838,762,496** | 1369.6 | 1122.1 |

- Decoded uncompressed BAM SHA-256 `a1258890…` matches; encode uses the C alloc-handle API
  (`bamz2_container_encode_alloc`/`bamz2_buf_*`) and `write_b4_framed`; decode writes blocks
  directly into caller `out` and applies global dedup on views.

### ONTC corpus create

| Archive | Size B | SHA-256 | Create RSS | Create s |
|---|---:|---|---:|---:|
| baseline `/tmp/w2o_base.ontc` | 1,774,307,106 | `c1a6a390…` | 3,018,342,400 | 1772.3 |
| new `/tmp/w2o_new2.ontc` | 1,774,307,106 | `c1a6a390…` | 3,139,567,616 | 1703.6 |

- Byte-identical archive (16/16 members verify OK). Member-level reductions: zymo FQZ5 cons
  create 1,258,504,192 → 1,099,874,304 B; uhr SLOW5 encode 3,046,998,016 → 1,293,090,816 B;
  full corpus create peak did not drop (new 3.14 GB vs baseline 3.02 GB) and remains dominated
  by another member/allocator; reported honestly as a partial result.

### Rebased verification (2026-12-28)

After rebasing onto Wave 4B (`954ced0`/`de938a2`), all container and decoded SHA-256 values
were rechecked and are unchanged: FQZ9 gm 77,103,847 B `da5cbf01…` / raw `417e1b94…`; zymo
155,630,021 B `3631127b…` / raw `4fb5bda6…`; 16S 287,299,511 B `3601d4d1…` / raw
`d8ea3349…`; FAST5 PAF 93,610,396 B `01f92b28…` / raw `06bc10ba…`; SLOW5 PAF 92,604,020 B
`517d0f12…` / raw `10e12464…`; SLOW5 uhr 655,761,223 B `7c58537a…` / raw `bce9ba28…`;
BAMZ v4 tumor 93,540,363 B `73a2eb8a…` / decoded BAM `a1258890…`. Rebased RSS measured
under concurrent verification load (7 heavy jobs): FQZ9 gm 763,265,024 / 778,452,992 B; zymo
1,735,344,128 / 2,042,183,680 B; 16S 2,328,117,248 / 2,837,364,736 B; FAST5 PAF 560,906,240 /
223,838,208 B; SLOW5 PAF 400,228,352 / 141,557,760 B; SLOW5 uhr 1,200,652,288 / 232,292,352 B;
BAMZ v4 tumor 914,391,040 / 921,255,936 B. These are in the same bounded range as the
isolated pre-rebase numbers above (load/allocator variance; zymo decode and BAMZ decode were
higher under concurrent load).

## Wave 5B — BAMZ v4 SME SMOPA and batched quality-model speedups (2026-12-29)

Measured on Apple M4 Pro (12 cores, 24 GB RAM, macOS arm64, FEAT_SME), Blood 0.0.25, zig
0.17.1. Root CLI, 4 threads, default BAM block size 32 MiB (`DEFAULT_BAM_BLOCK = 33_554_432`;
the CLI prints the generic 8 MiB default, mapped by `effective_block_size`), 12 / 5 / 4 blocks
on tumor / normal / demo. Host load was high and variable during these runs (load average
46–65 for the early tumor runs, ~19 for the final tumor encode/decode, 20–30 for normal/demo
decode); wall times are single-run under contention, while user CPU, instructions, and cycles
are load-independent.
Baseline numbers were recorded before the optimisation on the same machine
(pre-5F build `2112a80`, `build/ontzip` sha256 `0cbad2c8…`).

### Implementation

- Runtime SME detection (`bamz2_has_sme`: `hw.optional.arm.FEAT_SME` on macOS,
  `AT_HWCAP2 & HWCAP2_SME` on Linux arm64) with fallback to the existing NEON SDOT path on
  non-SME machines. Weights are repacked once at model load (`W0_sme/W1_sme/Wout_sme`) into
  16-row × 4-K blocks; padded scale/bias arrays are zero-filled.
- Quality-model GEMMs use `svmopa_za32_s8_m` (16×16×4 int8→int32 outer products) with four
  interleaved ZA tiles, pointer-increment inner loops, and streaming `target("sme")` wrappers.
  Integer accumulation is exact; float readout uses the same FMA/rounding sequence as the
  NEON path, so decoded/encoded bytes are identical.
- Encode batches 16 quality positions per record (`sme_model_forward_batch`): features and
  `qstate_update` are computed in order for up to 16 positions, one batched forward pass
  produces all logits, then `logits_to_freq`/escape/`fenc_freq` run in order.
- Decode batches independent blocks per thread (`C` = blocks assigned to the thread, up to
  16; tumor 12 blocks/4T → C=3; normal 5 blocks/4T → C=2,1,1,1; demo 4 blocks/4T → C=1).
  Each block keeps its own range decoder/feature state; `qual_decode_batch` advances all C
  blocks one position per call and runs one batched forward pass. Blocks are decoded directly
  into the caller's output buffer (no per-block output copy) and global AUX slices are
  referenced in place (no per-block reconstructed payload copy), keeping peak RSS at or below
  the Wave 4C baseline.
- The existing single-block `decode_block_public`/`bamz2_block_decode` path is unchanged; the
  batched container path is used only when `m.sme_ok` is set. Requested thread count is kept
  (no auto-thread heuristic).

### Tumor (`demo_tumor.bam`, 382,070,490 B raw, 224,492,945 bases, 12 blocks)

| Metric | Baseline (Wave 2E/4C) | Wave 5B | Change |
|---|---:|---:|---:|
| Encode wall | 1,059.22 s (0.3607 MB/s) | **175.58 s (2.176 MB/s)** | **6.03×** |
| Encode user CPU | 2,878.74 s | **473.09 s** | **6.08×** |
| Encode instructions | 40.308 T | **3.591 T** | **11.22×** |
| Encode cycles | 9.337 T | **1.445 T** | **6.46×** |
| Encode RSS (peak) | 878,460,928 B (1,002,784,064 B) | 1,010,647,040 B (994,772,360 B) | +15.0% RSS / -0.8% footprint |
| Container | 93,540,363 B sha256 `73a2eb8a…` | 93,540,363 B sha256 `73a2eb8a…` | identical |
| Decode wall | 1,023.1 s (0.3734 MB/s) | **433.63 s (0.8811 MB/s)** | **2.36×** |
| Decode user CPU | not recorded (1T subset 9.11 s / 680,958 bases) | **1,273.34 s** | — |
| Decode instructions | not recorded | **6.355 T** | — |
| Decode cycles | not recorded | **4.084 T** | — |
| Decode RSS (peak) | 838,762,496 B (Wave 4C) | 804,372,480 B (766,919,808 B) | **-4.1%** |
| Decoded BAM | 382,070,490 B SHA `a1258890…` | 382,070,490 B SHA `a1258890…` | identical |

- Baseline encode was measured under host load ~65 (1,059.22 s, 0.3607 MB/s); the Wave 2E
  brief baseline was 1,335 s (0.286 MB/s) under load 25–35. Wave 5B encode ran at 175.58 s
  (2.176 MB/s) under load ~19 (an earlier run under load 46–65 was 190.38 s / 2.007 MB/s,
  475.45 s user, 4.128 T instructions, 1.516 T cycles, RSS 981,073,920 B / peak 1,018,725,744
  B); the 6.08× user-CPU, 11.22× instruction, and 6.46× cycle reductions are load-independent.
  Peak memory footprint is slightly below baseline (-0.8%) while max RSS is +15.0% (allocator
  variance; the earlier run was +11.7% RSS).
- Baseline decode was 1,023.1 s (0.3734 MB/s) under load 25–35 (Wave 2E); Wave 5B decode ran
  at 433.63 s (0.8811 MB/s) under load ~19 (1,273.34 s user, 6.355 T instructions, 4.084 T
  cycles). On the 11-block 102 MB tumor subset, baseline vs Wave 5B decode: wall 349.55 s vs
  130.77 s (2.67×), user CPU 783.23 s vs 356.93 s (2.19×), instructions 10.966 T vs 1.753 T
  (6.25×), cycles 2.566 T vs 1.154 T (2.22×), RSS 318,226,432 B vs 294,469,632 B (-7.5%).
- Decode writes qualities directly into the caller output buffer (the output layout and
  absolute QUAL offsets are computed in `prepare` after AUX decode), so no per-block `qual`
  buffer is allocated; global AUX slices are referenced in place. This keeps decode RSS below
  the Wave 4C baseline despite C=3 blocks in flight per thread (the pre-direct-QUAL version
  used 910,557,184 B RSS and 1,188.27 s user; the direct-QUAL version uses 804,372,480 B RSS
  and 1,273.34 s user, trading ~7% CPU for -11.7% RSS). All `ZSTD_decompress` calls pass the
  exact expected decompressed size as `dstCapacity` (zstd 1.5.7 can write beyond the frame
  content size when given a larger capacity; the old code wrote QUAL after the header
  decompress and masked this, the new direct-QUAL path requires exact capacity).
- Correction to earlier BAMZ v4 wording: the default BAM block size is 32 MiB
  (`DEFAULT_BAM_BLOCK`), not 8 MiB; the CLI prints the generic 8 MiB default. Root and handoff
  both use 32 MiB blocks (12 / 5 / 4 blocks); root containers are +714 / +322 / +266 B vs the
  handoff reference sizes 93,539,649 / 42,464,759 / 31,230,367 B.

### Normal and demo

| Corpus | Raw BAM | Container | Container SHA-256 | Enc s (MB/s) | Dec s (MB/s) | Decoded SHA-256 |
|---|---:|---:|---|---:|---:|---|
| `demo_normal.bam` (chr20.fna) | 163,501,549 | 42,465,081 (5 blocks) | `3f11e1f6…` | 193.56 (0.845) | 592.77 (0.276) | `656f95f8…` ✓ |
| `demo.bam` (demo.fasta) | 128,498,002 | 31,230,633 (4 blocks) | `b766a885…` | 125.72 (1.022) | 534.76 (0.240) | `cdb6ed56…` ✓ |

- Normal/demo decode ran concurrently (both 4T) under load ~20–30; normal has 5 blocks
  (C=2,1,1,1) and demo has 4 blocks (C=1 per thread). The 16-column SMOPA tile is only 1/16
  useful at C=1, so per-base cost is much higher than tumor's C=3; on a single-block 1T subset
  the SME path is still 12% faster in user CPU than the NEON SDOT baseline (7.99 s vs 9.11 s
  for 680,958 bases; 44.1 G vs 130.0 G instructions; 25.9 G vs 30.5 G cycles). Normal/demo v4
  decode was not measured on root before Wave 5B (handoff C CLI: normal 739 s, demo 476 s under
  load 20–70, not directly comparable). Final normal/demo decode RSS: 350,928,896 B /
  836,386,816 B (demo's 238 MB reference dominates); decoded SHAs match the handoff targets.
- Normal/demo encode containers are +322 / +266 B vs handoff reference sizes (root integration
  differences); decoded SHAs match the handoff targets.

### Concurrent workload (BAMZ v4 alongside another ONTZ job)

Setup: 11-block 102,454,965 B tumor subset decode (4T) run concurrently with a signal-sf
`plasmid_556.pod5` encode (`model_fast64.sfm`, 4T, 556,222,416 B input, ~502 MB output); both
started together, `/usr/bin/time -l` per process. Isolated runs: signal-sf 122.06 s wall /
398.38 s user / 3,997,745,152 B RSS (peak 3,441,757,976 B); baseline BAMZ decode 349.55 s /
783.23 s user / 318,226,432 B RSS; Wave 5B BAMZ decode 130.77 s / 356.93 s user /
294,469,632 B RSS.

| Run | BAMZ wall (MB/s) | signal-sf wall | Makespan | Combined MB/s | BAMZ RSS | signal-sf RSS |
|---|---:|---:|---:|---:|---:|---:|
| Baseline concurrent #1 | 189.93 s (0.539) | 122.40 s | 189.93 s | 3.47 | 343,605,248 B | 3,984,654,336 B |
| Baseline concurrent #2 | 352.62 s (0.291) | 231.48 s | 352.62 s | 1.87 | 342,425,600 B | 3,994,779,648 B |
| Wave 5B concurrent #1 | 103.93 s (0.986) | 134.46 s | 134.46 s | 4.90 | 295,698,432 B | 3,995,238,400 B |
| Wave 5B concurrent #2 | 110.24 s (0.929) | 148.32 s | 148.32 s | 4.44 | 290,422,784 B | 2,643,591,168 B |

- Whole-platform makespan: baseline 189.93–352.62 s vs Wave 5B 134.46–148.32 s (1.28–2.62×
  faster); combined input throughput 1.87–3.47 MB/s vs 4.44–4.90 MB/s. The slowest Wave 5B
  BAMZ run (110.24 s) is faster than the fastest baseline BAMZ run (189.93 s).
- BAMZ RSS under concurrency: baseline 342.4–343.6 MB vs Wave 5B 290.4–295.7 MB (-13.9% to
  -15.5%). The signal-sf job dominates platform memory (3.4 GB peak footprint; max RSS
  2.64–4.00 GB, varying run to run); the BAMZ RSS reduction is a small but consistent
  improvement in the platform total.
- The background signal-sf job's wall time varied widely in both configurations (baseline
  122.40–231.48 s, Wave 5B 134.46–148.32 s) with identical instruction counts (8.42 T) but
  varying user CPU/cycles (401–462 s / 1.31–1.47 T), i.e. host/machine variability dominates
  the background job's latency; the Wave 5B runs fall within the baseline range. Total user
  CPU for the two jobs: baseline 1,081–1,313 s vs Wave 5B 806–811 s (-25% to -38%).
- Conclusion: the optimisation improves whole-platform throughput and reduces BAMZ RSS under
  concurrent load; it does not make the complete platform slower or less memory-efficient.

### Rebased-build verification (main `6a2cf23`, quiet host)

Rebased onto main `6a2cf23` (includes Wave 5C FQZ9, Wave 5D SF v3, Wave 5F lab readiness,
Wave 5G/H2a docs) as commit `a213972`; git rebase applied cleanly (main's new
`bamz2_block_primaries`/`bamz2_block_decode_global` and `src/bam/v2.blood` multi-block paths are
additive). Rebased build: `build/ontzip` 10,209,715 B sha256 `dedfa4da…`;
`build/ontzip-linux` 10,284,304 B static x86-64 ELF sha256 `d7f5c97c…`. Gates: `blood check`
ok, `blood lint` 0 findings, `blood test --timeout 120` 268/268, `selftest` 34/34, `make linux`
ok (legacy conformance 48/48 from Wave 5G not re-run).

Quiet-host re-verification (load ~2–5, `/usr/bin/time -l`, 4T): tumor encode 138.34 s
(2.762 MB/s), 508.12 s user, 3.581 T instructions, 1.545 T cycles, RSS 1,018,052,608 B (peak
footprint 1,000,310,080 B), container 93,540,363 B sha256 `73a2eb8a…`; tumor decode 354.32 s
(1.078 MB/s), 1,385.99 s user, 6.330 T instructions, 4.338 T cycles, RSS 826,687,488 B (peak
footprint 820,528,256 B), SHA `a1258890…`. Normal/demo encode (concurrent) 83.64 s (1.955 MB/s)
/ 54.54 s (2.356 MB/s), containers `3f11e1f6…` / `b766a885…`; normal/demo decode (concurrent)
469.20 s / 405.18 s, SHAs `656f95f8…` / `cdb6ed56…`; sample 51,475 -> 11,935 B, SHA
`59f4e001…`. Instructions retired are within 0.4% of the load ~19 runs; wall time on the quiet
host puts tumor decode above the 1.0 MB/s target (1.078 MB/s).

### Rejected experiments

- SMMLA (int8 matrix-multiply-accumulate) instead of SMOPA: no gain.
- Cooperative row-split of the quality model across 4 threads: no gain (19.3 µs/step vs
  14.7 µs for 1T C=12); mutex barrier +106 µs/step, spin barrier worse under load.
- C=3 readout unroll (~0.5%), separate B buffers (no gain), weight prefetch (no gain),
  prefetch stride 128 (no clear gain).
- Auto-thread heuristics (using fewer threads when blocks < threads): rejected to keep the
  requested thread count and match the brief's 4T comparison; fewer threads can reduce total
  CPU at C=1 but increase per-thread wall time at low load.

## Notes

- MB/s = raw input bytes / wall seconds (decimal MB); single thread unless noted (1T/4T/8T).
- Peak RSS from `/usr/bin/time -l` (macOS) or `std.perf` / `ru_maxrss`; `bench` peak RSS is
  in-memory (holds raw + encoded + decoded), streaming RSS is from `enc`/`dec` pipes.
- Round-trip = SHA-256(raw) == SHA-256(decoded) and byte-exact comparison.
- Machine load was high during measurements (load average 5–18 on 12 cores); timings are
  best-of-3/5 or single-run and vary ~10–20% run to run.
- Conformance leaderboard: the locked 2026-12-26T00:17Z snapshot (signal rank 1
  `integrated-signal` 56,071,340 B, 9/9 PASS; FASTQ rank 1 `fq-cm` 81,940,054 B, rank 2
  `integrated-fastq` 81,940,062 B, rank 3 `fq-overlap` 84,083,779 B) is historical. The
  current conformance results (25 corpora, 12 kinds, 64 experiments / 125 entries in Wave 7C
  H2e, build `8494d77e…` on `428fc7e` (byte-identical macOS rebuild on `6379e87`), 0 failures,
  0 probe failures, 14 skipped, every entry on that build, 34/34 key-size checks match) are in
  `docs/conformance/leaderboard.md` and `docs/conformance/results.json`, with per-entry build
  provenance in the leaderboard header. Wave 6 H2d (build `1378263d…` on `f4d7613`, same
  64/125/25 matrix) is retained as history; Wave 5 H2c (build `dedfa4da…` on `718cb91`, same 64/125/25 matrix, 0 failures, 14 skipped)
  is retained as history; its sizes for the Wave 6 codecs were FQZ9 77,103,847 / 155,630,021 /
  287,299,511 / 78,225,912 B, BAMZ v4 bam2 101,054,659 / 93,540,363 B, VCF3 21,033,368 /
  10,472,603 / 20,641,831 B. Wave 6 H2d conformance sizes: FQZ10 76,417,107 / 155,009,073 /
  270,169,721 B and FQZ10 v2 77,933,887 B; BAMZ v5 bam2 100,452,877 B no-ref / 92,390,658 B
  `--ref` (8 MiB default blocks); VCF4 20,601,834 / 10,469,194 / 20,639,970 B.
  Wave 2/3 final (E1): 97 entries / 48 experiments / 15 corpora all PASS, 0 failures, 100%
  SHA-256; red team 1059 ok / 305 clean_fail / 69 accepted_invalid / 0 traps; fuzzers 21,885
  mutations 0 findings; run spans builds `03a1caf3…` (45 entries), `76d9c192…` (46 entries) and
  `a3fb584c…` (6 bam2 rows). Wave 2H2a red-team/fuzz on build `0cbad2c8…` (and re-run on the
  final builds `2ed84946…`, `dedfa4da…`, `1378263d…` and `8494d77e…`): 0 serious findings
  (corrupt 15/15 codecs, 27,437 cases on `1378263d…`/`8494d77e…` vs 27,445 on `dedfa4da…`;
  fuzz 20/20 targets, 1,768 cases; stream 21/21; cross-version 47/47; platform 32/32 on
  `8494d77e…` with the new ONTC kind 7 `ontc_cram_recipe` probe (31/31 on earlier builds);
  audit 39 probes, 38 ok / 1 info, 0 defects; bam2 corrupt accepted_invalid is 50 on
  `1378263d…`/`8494d77e…` vs 34 on `dedfa4da…`, non-serious); see `docs/REDTEAM_WAVE4.md`
  §13, §13.6, §13.7 and §13.8.
- Specialized baselines (FLAC -8, zstd -19/-22 raw int16, BGZF, gzip -9, SPRING, CoLoRd) are in
  the section above and in `docs/benchmarks/specialized_baselines.md`; all PASS SHA-256 and were
  independently re-verified (`docs/benchmarks/specialized_results.json`).
- Wave 2A final build: `blood test` 200/200, `selftest` 11/11, `build/ontzip` 3,437,075 B sha256
  `6492d961…`, `build/ontzip-linux` 3,799,144 B sha256 `bf7fc678…`; VCF2 21,191,237 B (32M) /
  21,069,424 B (64M); BEDZ 7/7 files beat gzip -9/bgzip -l 9/zstd -19 (GIAB 11,339,610 B,
  pileup 10,527,968 B).
- Red-team status (Wave 1 build `2da1d505…`): all previously reported traps fixed and verified — 3 signal
  codecs (SFSH rANS freq table, SLVL freq sum + metadata, SDW1 bounds), 4 FQZ4 (cm) trap
  classes (header/length bounds, SMix capacity + `total`/`n` validation, varint bounds and
  shift >= 64 guard; 6 regression tests in `tests/fastq_cm_tests.blood`), and the
  `--codec auto` ONTR false positive (validates ONTR prefix, falls back to generic
  DELTA/STORE; `auto_fake_ontr.bin` 48 -> 142 B delta=1, byte-exact round-trip; regression
  test in `tests/container_tests.blood`). Root tests 129/129, selftest 9/9. Case suite 627
  checks: 410 ok, 181 clean_fail, 36 accepted_invalid, 0 traps, 0 wrong_roundtrip; payload fuzz
  on that build: all signal codecs (SEDG/edge, SCM1, SFSH rANS, SFSH rice, SLVL, SDW1, SFST
  rice, SKAL) 0 traps, FQZ1/FQZ3 0 traps, FQZ4 1,455/1,455 clean_fail 0 traps; container fuzz
  quick 1,470 cases (1,176 clean_fail, 294 timeout at 5 s cap, 0 traps); 36 accepted_invalid
  documented (4 signal ONTR edge, 10 FASTQ non-template/qual edge, 22 container info/raw_len
  edge). Wave 3 final build: `blood test` 180/180, `selftest` 10/10, `build/ontzip` 3,304,275 B
  sha256 `a3fb584c…`.

## Wave 4A — compatibility policy and legacy decode (2026-12-28)

No encoder or compression-ratio changes: Wave 4A-era writers still emit FQZ9/VCF3/BEDZ v2/BAMZ v4
(later superseded by Wave 6A FQZ10, Wave 6B BAMZ v5 and Wave 6C VCF4) and the Wave 4A-era
results above are unchanged. Wave 4A adds decode-only legacy
paths for FQZ6, VCF1/VCF2, BEDZ v1, and BAMZ v2/v3, plus the compatibility audit/policy in
`docs/COMPATIBILITY.md`.

- **Golden fixtures**: `tests/fixtures/legacy/` has 48 fixtures (13 legacy decode-only, 35
  current) with container/raw SHA-256 values in `manifest.json`. `tools/legacy_conformance.py`
  passes **48/48** (byte-exact decode at 1T and 4T, `info` magic/version, `verify`, registry
  status); `tests/legacy_compat_tests.blood` passes 2/2.
- **Current round-trips**: CLI encode/decode SHA-256 matches for FQZ1, FQZ4 v2, FQZ5, FQZ9
  v1/v2, FQZR, VCF3, BEDZ v2, BAMZ v4, native POD5, FAST5, SLOW5, SF v3 (ONTR SF01 v2 and
  POD5 P5MD v2 + SFMD v3 + SFEB v1 + P5SG v2/v1), and CRAM v3 (SAM matches
  `tests/fixtures/cram/sample.sam`). Full gm FQZ9 v1 re-verified on build `2112a80` (unchanged on Wave 5G):
  container **77,103,847 B** (10 blocks), decoded raw SHA-256 `417e1b94…` matches; encode
  105.8 s / 2.33 MB/s, decode 115.3 s / 2.14 MB/s (Wave 4A, lower load; Wave 2H2b re-run under
  concurrent load measured 301.10 s enc / 235.26 s dec, same bytes/SHA).
- **Gates**: `blood check` ok; `blood lint` 0 findings; `blood test` 263/263; `blood build -o
  build/ontzip` ok; `./build/ontzip selftest` 34/34; `make linux` ok.
- **Binary size**: pre-5G build `2112a80`: `build/ontzip` 10,143,027 B sha256
  `0cbad2c8451dec32a0b24aaf1b1baa7daa7b72c86b462f60bb5174495915ceab` (Wave 4C baseline
  8,705,283 B; +1,437,744 B = 1,129,824 B legacy BAMZ v2/v3 models + ~308 KB code/data);
  `build/ontzip-linux` 10,252,136 B static x86-64 ELF sha256
  `616a7034b334130934943ccc740132dd01884974cc3a532c79e44c092baaaa7d`. Wave 5G build on
  `b2feaf3`: `build/ontzip` 10,143,027 B sha256
  `2ed8494625a3c7559968b8ff71aba5d3a20a78e41a8f8605fb4dbae03b6e2e04`; `build/ontzip-linux`
  10,252,136 B sha256 `4232ddd2a1ebfd2d831707a2de3bd863e6df58983ee4849bcf55e420bf1bd561`.

## Wave 2H2b — final-build provenance and benchmark re-run (2026-12-28)

Final build (pre-5G; codec outputs unchanged on Wave 5G): **`2112a80`** (Wave 4A compatibility
policy + legacy decode). Binaries: `build/ontzip` **10,143,027 B** sha256
`0cbad2c8451dec32a0b24aaf1b1baa7daa7b72c86b462f60bb5174495915ceab`; `build/ontzip-linux`
**10,252,136 B** static x86-64 ELF sha256
`616a7034b334130934943ccc740132dd01884974cc3a532c79e44c092baaaa7d`. Wave 5G binaries on
`b2feaf3`: `build/ontzip` 10,143,027 B sha256 `2ed84946…`; `build/ontzip-linux` 10,252,136 B
sha256 `4232ddd2…`. Gates: `blood check` ok;
`blood lint` 0 findings; `blood test` 263/263; `./build/ontzip selftest` 34/34; `make linux`
ok; legacy conformance 48/48. All runs below are `/usr/bin/time -l` on Apple M4 Pro (12 cores,
24 GB RAM, macOS arm64), Blood v0.0.25, 4T unless noted, 8 MiB blocks unless noted. The host
was shared with the concurrent Wave 2H2a conformance/red-team run (load average 20–35), so
timings are pessimistic and not directly comparable to the isolated Wave 2G3/2G4/4C numbers;
container bytes and decoded SHA-256 values are the provenance anchors.

### Provenance table

| Workload | Codec / command | Container B | Container SHA-256 | Decoded SHA-256 | Enc s (user) / RSS B | Dec s (user) / RSS B | Status |
|---|---|---:|---|---|---|---|---|
| POD5 plasmid | `enc --codec pod5` (SCM3) | 511,722,541 | `b93dc8f4…` | `342d303b…` | 28.54 (50.40) / 906,084,352 | 7.93 (6.89) / 316,063,744 | verified on 2112a80 |
| POD5 chrom 8M | `enc --codec pod5` (SCM3) | 230,175,242 | `7955860b…` | `98e2130d…` | 13.79 (32.16) / 362,561,536 | 2.54 (2.85) / 74,711,040 | verified on 2112a80 |
| POD5 chrom 64M | `enc --codec pod5 --block-size 64M` (SCM3) | 229,329,414 | `88f35c74…` | `98e2130d…` | 40.51 (33.95) / 525,254,656 | 2.53 (2.43) / 390,873,088 | verified on 2112a80 |
| POD5 HG002 8M | `enc --codec pod5` (SCM3, legacy zstd 1.5.0) | 449,754,503 | `9268e456…` | `cf1ea546…` | 32.68 (64.57) / 606,683,136 | 6.15 (5.70) / 82,870,272 | verified on 2112a80 |
| POD5 HG002 64M | `enc --codec pod5 --block-size 64M` (SCM3) | 447,939,273 | `cfb61aa2…` | `cf1ea546…` | 105.03 (66.92) / 721,010,688 | 4.68 (4.77) / 346,849,280 | verified on 2112a80 |
| ONTR max dispatch | `enc --codec signal --block-size 64M` (SCM3) | 56,092,001 | `f41372f4…` | `b647f6ca…` | 10.89 (7.99) / 147,947,520 | — | verified on 2112a80; `signal-scm`/`signal-scm3` identical (SCM3=2) |
| SF v3 ss_128 | `enc --codec signal-sf --model model_ss_128.sfm --sf-lr 0.003` | 55,669,815 | `3b5c1310…` | `b647f6ca…` | 33.85 (73.55) / 369,147,904 | 28.70 (70.04) / 214,597,632 | verified on 2112a80 |
| SF v3 fast64 plasmid | `enc --codec signal-sf --model model_fast64.sfm` | 502,486,508 | `82efc046…` | `342d303b…` | 194.42 (431.96) / 3,995,811,840 | 206.36 (414.93) / 2,079,571,968 | verified on 2112a80 |
| SF v3 chrom_128 | `enc --codec signal-sf --model model_chrom_128.sfm --sf-lr 0.003` | 226,750,552 | `82308e1b…` | `98e2130d…` | 145.71 (283.35) / 1,528,758,272 | 119.73 (268.58) / 830,504,960 | verified on 2112a80 |
| SF v3 384×3 plasmid | `enc --codec signal-sf --model model_plasmid_v3.sfm --sf-ad-lr-w 1e-6 --sf-ad-group-mode 1 --threads 8` | 498,773,529 | `8146a4c7…` (Wave 2G4; not re-hashed) | `342d303b…` | 4169.50 (23071.24 CPU) / 2,063,777,792 | 4117.17 (23235.11 CPU) / 1,569,275,904 | verified on 2112a80 (Wave 2H2a conformance, same binary `0cbad2c8…`; 15/15 edge cases pass) |
| VCF3 GIAB | `enc --codec vcf --threads 4` | 21,033,368 | `e76edfeb…` | `de5edef1…` | 6.78 (8.76) / 246,611,968 | 5.23 (6.96) / 167,870,464 | verified on 2112a80 |
| VCF3 Tier 1 | `enc --codec vcf --threads 4` | 10,472,603 | `6f4504c1…` | `acb72e39…` | 8.40 (18.73) / 639,434,752 | 0.96 (0.44) / 222,461,952 | verified on 2112a80 |
| VCF3 SUP | `enc --codec vcf --threads 4` | 20,641,831 | `0e383119…` | `787c06c9…` | 7.85 (19.37) / 843,104,256 | 3.28 (0.79) / 370,098,176 | verified on 2112a80 |
| CRAM v2 tumor | `enc --codec cram --ref chr20.fna` | 109,229,271 | `31349c66…` | SAM `dc516cf2…` | 8.77 (6.85) / 692,142,080 | 3.74 (1.42) / 563,642,368 | verified on 2112a80 |
| CRAM v2 normal | `enc --codec cram --ref chr20.fna` | 47,818,130 | `66fe01dc…` | SAM `fb520c2a…` | 3.28 (2.62) / 372,473,856 | 1.68 (0.67) / 430,505,984 | verified on 2112a80 |
| CRAM v2 demo | `enc --codec cram --ref demo.fasta` | 39,451,705 | `2b12cce0…` | SAM `7261aa72…` | 4.93 (4.06) / 602,439,680 | 2.06 (1.15) / 1,101,004,800 | verified on 2112a80 |
| BEDZ v2 GIAB | `enc --codec bed --threads 4` | 10,745,826 | `0e892b1d…` | `8ec49d7a…` | 1.72 (3.04) / 479,789,056 | 1.64 (1.90) / 171,573,248 | verified on 2112a80 |
| BEDZ v2 pileup | `enc --codec bed --threads 4` | 7,134,583 | `7aae3b57…` | `acff2922…` | 4.55 (6.55) / 983,793,664 | 2.73 (2.37) / 180,322,304 | verified on 2112a80 |
| BEDZ v2 draft | `enc --codec bed --threads 4` | 1,214,018 | `592d2f86…` | `87a06d48…` | 0.28 (0.27) / 35,045,376 | 0.21 (0.15) / 16,449,536 | verified on 2112a80 |
| BAMZ v1 tumor | `enc --codec bam --ref chr20.fna` | 109,754,801 | `7503acf8…` | `a1258890…` | 4.24 (9.60) / 782,712,832 | 2.59 (1.78) / 858,931,200 | verified on 2112a80 |
| BAMZ v1 normal | `enc --codec bam --ref chr20.fna` | 48,523,856 | `e55b99a8…` | `656f95f8…` | 2.44 (4.22) / 699,777,024 | 1.29 (0.83) / 700,268,544 | verified on 2112a80 |
| BAMZ v1 demo | `enc --codec bam --ref demo.fasta` | 39,582,837 | `cc1961fa…` | `cdb6ed56…` | 2.35 (4.22) / 1,259,061,248 | 1.42 (1.05) / 1,183,088,640 | verified on 2112a80 |
| BAMZ v4 tumor | `enc --codec bam2 --ref chr20.fna` | 93,540,363 | `73a2eb8a…` | `a1258890…` | 836.22 (2315.45) / 928,579,584 | 1874.67 (2900.78) / 518,930,432 | verified on 2112a80 |
| BAMZ v4 normal | `enc --codec bam2 --ref chr20.fna` | 42,465,081 | `3f11e1f6…` | `656f95f8…` | 524.72 (1154.61) / 499,073,024 | 480.34 (1108.36) / 619,806,720 | verified on 2112a80; +322 B vs 32 MB handoff 42,464,759 B |
| BAMZ v4 demo | `enc --codec bam2 --ref demo.fasta` | 31,230,633 | `b766a885…` | `cdb6ed56…` | 360.46 (735.82) / 956,727,296 | 367.91 (771.15) / 817,201,152 | verified on 2112a80; +266 B vs 32 MB handoff 31,230,367 B |
| FQZ9 gm v1 | `enc --codec fastq-nn --threads 4` | 77,103,847 | `da5cbf01…` | `417e1b94…` | 301.10 (426.70) / 748,945,408 | 235.26 (430.64) / 636,846,080 | verified on 2112a80 |
| FQZ9 v2 gm | `enc --codec fastq-nn --random-access --index` | 78,225,912 (+106,084 sidecar) | `78fc70eb…` | `417e1b94…` | 182.43 (417.01) / 625,541,120 | 91.47 (405.73) / 381,976,576 | verified on 2112a80; get-record 0/1000/2000/3885 1299/1294/1369/721 ms, get-read 1319 ms, get-range 1420 ms, byte-exact |
| FQZ1 8M gm | `enc --codec fastq --block-size 8M` | 87,700,166 | `8a86587e…` | `417e1b94…` | 1.65 (1.70) / 61,554,688 | 1.41 (0.70) / 59,899,904 | verified on 2112a80 |
| FQZ4 v2 64M gm | `enc --codec fastq --block-size 64M` | 85,626,905 | `7bab3690…` | `417e1b94…` | 13.90 (11.74) / 269,549,568 | 5.13 (3.50) / 197,263,360 | verified on 2112a80 |
| FQZ5 gm | `enc --codec fastq-cons --block-size 64M` | 81,856,090 | `d6a99220…` | `417e1b94…` | 127.91 (102.20) / 708,427,776 | 142.06 (102.78) / 820,854,784 | verified on 2112a80 |
| FAST5 PAF F5Z2 | `enc --codec fast5 --index` | 93,610,396 (+123,955 sidecar) | `01f92b28…` | `06bc10ba…` | 86.69 (65.13) / 447,053,824 | 3.25 (2.52) / 223,428,608 | verified on 2112a80; get-record 0/1/1234/3999 460/152/438/151 ms (131,834/65,934/130,010/104,658 B) |
| FAST5 PAF F5Z3 | `enc --codec fast5-sf --model model_paf_fast5_fast64.sfm` | 92,943,292 | `4b7e5d64…` | `06bc10ba…` | 125.13 (188.35) / 556,335,104 | 34.64 (86.25) / 355,483,648 | verified on 2112a80; -1,826 B vs pre-2G4 SF (92,945,118 B), decoded SHA unchanged |
| BLOW5 PAF B5Z2 | `enc --codec blow5 --index` | 92,604,020 (+117,729 sidecar) | `517d0f12…` | `10e12464…` | 72.38 (54.60) / 383,139,840 | 3.35 (2.22) / 140,754,944 | verified on 2112a80; get-record 0/1/1234/3999 410/457/496/125 ms (45,524/22,536/43,580/35,350 B) |
| BLOW5 PAF B5Z3 | `enc --codec blow5-sf --model model_paf_blow5_fast64.sfm` | 91,908,126 | `8d9ee0ce…` | `10e12464…` | 128.45 (180.19) / 470,319,104 | 34.41 (87.96) / 260,341,760 | verified on 2112a80; -1,678 B vs pre-2G4 SF (91,909,804 B), decoded SHA unchanged |
| SLOW5 test1 | `enc --codec slow5` | 4,048,238 | `4688041d…` | `f41de08b…` | 2.00 (1.68) / 115,900,416 | 0.41 (0.33) / 29,310,976 | verified on 2112a80 |
| FAST5 ssm1 | `enc --codec fast5` | 55,685 | `b9b4c13e…` | `89fac398…` | 0.04 (0.03) / 13,107,200 | 0.02 (0.01) / 4,554,752 | verified on 2112a80 |
| FQZ9 zymo | `enc --codec fastq-nn --model zymo_fast2_dim2n_h192_all.bin` | 155,630,021 | `3631127b…` | `4fb5bda6…` | 1438.26 (981.10) / 1,723,285,504 | 427.50 (989.39) / 1,548,009,472 | verified on 2112a80; encode paused/resumed under shared load (enc.out wall 1438.26 s; `/usr/bin/time` real 34.92 s excludes stopped time) |
| FQZ9 16S | `enc --codec fastq-nn --model 16s_fast2x2_h192_all.bin` | 287,299,511 | `3601d4d1…` | `d8ea3349…` | 750.04 (1851.21) / 2,041,036,800 | 559.03 (1668.92) / 2,838,331,392 | verified on 2112a80 |
| FQZ5 zymo | `enc --codec fastq-cons --block-size 64M` | 168,120,059 | `a00f37f1…` | `4fb5bda6…` | 126.83 (125.55) / 1,060,503,552 | 137.83 (136.06) / 1,059,192,832 | verified on 2112a80 |
| FQZ5 16S | `enc --codec fastq-cons --block-size 64M` | 304,824,907 | `3bb13631…` | `d8ea3349…` | 291.56 (278.22) / 1,105,969,152 | 367.35 (323.09) / 1,065,844,736 | verified on 2112a80 |
| BLOW5 uhr B5Z2 | `enc --codec blow5` | 655,761,223 | `7c58537a…` | `bce9ba28…` | 301.85 (276.71) / 1,296,760,832 | 41.11 (35.95) / 217,399,296 | verified on 2112a80 |
| BLOW5 uhr B5Z3 | `enc --codec blow5-sf --model model_uhr_fast64.sfm --sf-lr 0.003 --sf-bias-mode 15` | 644,903,446 | `9b350fc2…` | `bce9ba28…` | 470.00 (929.81) / 1,475,379,200 | 178.24 (503.03) / 395,919,360 | verified on 2112a80; -682 B vs pre-2G4 SF (644,904,128 B), decoded SHA unchanged |
| ONTC 16-member | `corpus create` + `corpus verify` | 1,774,225,934 | `c9351e11…` | 16/16 members | 1712.45 (2671.97) / 3,109,175,296 | 1700.84 (2437.31) / 1,169,358,848 | verified on 2112a80 (229,049 chunks, 307 blocks, unique 2,577,878,875, dedup 94,548,520; verify OK 16/16) |

- **Platform v2 checks on 2112a80:** `selftest` 34/34; `profiles --json` 24 rows (max BAM
  codec `bam2` 32 MiB, i.e. BAMZ v4); `codecs --json` 14 codecs; `corpus selftest` OK;
  `table enc --mode auto happy_200k.pqt0` 2,679,418 B, `table dec` SHA-256 `e4960af6…`;
  `bam2sam demo.bam` SHA-256 `7261aa72…`; `pod5-to-ontr --stride 4 chrom_acc_576.pod5` SHA-256
  `b647f6ca…`; `verify ss_sf.ontz` blocks 3/3 ok, raw_bytes 138,208,120, elapsed 66,049 ms;
  `recover ss_sf.ontz --rebuild` rejected `CodecError.Unsupported { codec: 13 }` (documented);
  `bench-random ss_max64.ontz --samples 5 --range-len 4096`: index_load 848 µs, block median
  238,151 µs (277.4 MB/s), range median 216,662 µs, 0 errors; `bench-recovery
  golden_signal.ontz`: 10/10 variants verified=true, truncate_footer/corrupt_payload
  rebuilt_ok=true; `index build tumor_bam1.ontz` 14,990 records, sidecar 112,877 B, 2,011 ms;
  `get-region tumor_bam1.ontz chr20 1000000 1001000` records=0, decode_ms=158.
- **Discrepancies documented on build `2112a80` (unchanged on Wave 5G):** (1) `--codec signal-scm` / `--signal-mode scm`
  are aliases for max mode (`SEDG` < 24 MiB / `SCM3` >= 24 MiB), not explicit SCM1; SCM1 is
  decodable and only emitted by library `encode_scm_into` (tests), never by the CLI. (2) BAMZ v4
  root 8 MiB tumor 93,540,363 B is +714 B larger than the 32 MB handoff reference 93,539,649 B
  (not 102 B smaller; corrected in Wave 2E). (3) FQZ4 v1 (cm) 81,940,062 B is historical and
  decode-only; current CLI emits FQZ4 v2 64M 85,626,905 B; FQZ10 76,417,107 B is current best
  (FQZ9 77,103,847 B historical) and meets the Phase 2 < 80 MB FASTQ target on gm24631. (4) ONTC 16-member archive sizes vary
  across builds with identical content/chunks/blocks/unique/dedup (PLATFORM §16 1,774,225,934 B;
  Wave 4C 1,774,307,106 B `c1a6a390…`; Wave 2H1 1,774,404,688 B `2e0e5fa7…`; final build
  2112a80 1,774,225,934 B `c9351e11…`, same size as the original PLATFORM §16 archive). (5) Profile `max`/`archive` BAM selects codec 7 (`bam2`)
  at 32 MiB, which now emits BAMZ v4 (not v3); profile `max` ONTR uses explicit SCM2 64 MiB
  (same bytes as SCM3 64M, faster decode), while `--codec signal`/`--signal-mode max`
  dispatches SEDG/SCM3. (6) F5Z3/B5Z3 (SF-selected FAST5/SLOW5) are slightly smaller on
  build `2112a80` (unchanged on Wave 5G) than the Wave 2F/2H1 numbers recorded before Wave 2G4
  SF v3: PAF FAST5 F5Z3
  92,943,292 B vs 92,945,118 B (-1,826 B), PAF BLOW5 B5Z3 91,908,126 B vs 91,909,804 B
  (-1,678 B), uhr BLOW5 B5Z3 644,903,446 B vs 644,904,128 B (-682 B); decoded SHA-256 values
  are unchanged (`06bc10ba…` / `10e12464…` / `bce9ba28…`).

## Wave 5G — audit reconciliation (2026-12-29)

No codec output changes vs the pre-5G build `2112a80` (`0cbad2c8…` / `616a7034…`). The only
code change is the POD5 `get-read` ONTR header read_id UUID fix (D20). Wave 5G binaries:
`build/ontzip` **10,143,027 B** sha256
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

Worktree `wave5b` (rebased onto `ab54e3c` for landing; baseline `2112a80`); baseline `build/ontzip` 10,143,027 B sha256
`0cbad2c8…`. Goal: FQZ9 (`--codec fastq-nn`) encode/decode >= 4 MB/s gm (2x the quiet 4T
baseline 2.33/2.14 MB/s) with proportional zymo/16S gains, byte-identical containers and
decoded SHA-256, and no platform regression under concurrent load.

**Design.** On NEON hosts, streams with >= 4096 bases run a two-thread pipeline per stream:
a helper computes sequence-only features (`SeqState`) and the `W0_seq` half of layer 0 into
a 1024-entry ring (main releases in batches of 256); the main thread computes quality
features (`QualState`), the `W0_qual` half, layers 1/2, `logits_to_freq` and the range
coder. The split path is enabled only when `getloadavg(1) + 2T <= online CPUs` (so it does
not starve concurrent jobs); `ONTZIP_SPLIT=1/0` forces on/off. Non-NEON builds (`make
linux`) keep the original path. The QTOT = 1<<20 range-coder specialization and the
3017-entry uint16 exp table are byte-identical and always on.

### Full-corpus verification (split path forced/always-on, host load 28–123)

| Corpus | Container B (unchanged) | SHA-256 (unchanged) | Decoded SHA-256 | Enc wall / CPU / RSS | Dec wall / CPU / RSS |
|---|---:|---|---|---|---|
| `gm24631_271.fastq.gz` | 77,103,847 | `da5cbf01…` | `417e1b94…` | 450.74 s / 518.07 s / 602,259,456 B | 456.48 s / 472.46 s / 782,155,776 B |
| `zymo_gut_200k.fastq.gz` | 155,630,021 | `3631127b…` | `4fb5bda6…` | 1050.42 s / 1246.6 s / 1,196,982,272 B | 826.31 s / 1165.0 s / 1,894,825,984 B |
| `bact_16s_barcode05.fastq` | 287,299,511 | `3601d4d1…` | `d8ea3349…` | 1704.10 s / 1855.1 s / 2,067,218,432 B | 673.92 s / 1782.26 s / 2,841,247,744 B |

All container bytes and decoded SHA-256 values match the baseline exactly. Wall/CPU/RSS
are `/usr/bin/time -l` under heavy concurrent host load (other crew jobs ~10.6 cores); they
are not comparable to the quiet 4T baseline (gm 105.8/115.3 s, zymo 278.8/287.7 s, 16S
532.7/544.7 s). The audit baseline under load was gm 296.07/348.11 s, zymo 1266.46/1064.38 s,
16S enc 2153.24 s. Encode RSS is lower than the Wave 4C table (653/1722/2363 MB) because
that table was measured on an older build; the direct same-build deltas are below.

### Quiet-host verification (2026-12-29 06:20–06:38Z, host load 1.3–5.7, adaptive gate enabled split)

| Corpus | Baseline enc / dec | Adaptive split enc / dec | Speedup enc / dec | Throughput enc / dec | Container / decoded SHA |
|---|---|---|---|---|---|
| `gm24631_271.fastq.gz` | 101.26 s (2.436 MB/s) / 103.91 s (2.374 MB/s) | 66.87 s (3.689 MB/s) / 70.07 s (3.520 MB/s) | 1.51x / 1.48x | 3.689 / 3.520 MB/s | `da5cbf01…` / `417e1b94…` match |
| `zymo_gut_200k.fastq.gz` | 278.8 s / 287.7 s (reference quiet baseline) | 217.35 s (3.275 MB/s) / 137.02 s (5.195 MB/s) | 1.28x / 2.10x | 3.275 / 5.195 MB/s | `3631127b…` / `4fb5bda6…` match |
| `bact_16s_barcode05.fastq` | 532.7 s / 544.7 s (reference quiet baseline) | 261.29 s (3.978 MB/s) / 259.48 s (4.005 MB/s) | 2.04x / 2.10x | 3.978 / 4.005 MB/s | `3601d4d1…` / `d8ea3349…` match |

- gm baseline measured in the same quiet window; zymo/16S baselines are the reference quiet
  4T numbers (278.8/287.7 s, 532.7/544.7 s). The Captain's gm baseline was 105.8/115.3 s
  (2.33/2.14 MB/s); vs that, the gm speedup is 1.58x/1.65x.
- Quiet full-corpus RSS: gm enc 705,167,360 B / dec 782,139,392 B; zymo enc 1,876,197,376 B
  / dec 2,043,985,920 B; 16S enc 2,423,947,264 B / dec 2,842,968,064 B.
- Quiet gm_slice T=4: encode baseline 4.77 s / 15.23 s CPU / 134.0 MB vs adaptive 2.89 s /
  11.16 s CPU / 137.4 MB (1.65x wall, -26.7% CPU, +2.6% RSS); decode baseline 4.85 s /
  15.38 s CPU / 127.1 MB vs adaptive 3.24 s / 12.00 s CPU / 130.3 MB (1.50x wall, -22.0%
  CPU, +2.5% RSS).
- Quiet pipeline (gm_slice, 1 MiB chunks, index): baseline 11.09 s wall / 33.51 s CPU /
  137.8 MB peak vs adaptive 6.83 s / 24.56 s CPU / 147.6 MB (1.62x wall, -26.7% CPU, +7.1%
  RSS); container/index/record bytes identical.
- Quiet concurrent (FQZ9 gm_slice T=4 alongside 4× `fqz5` encode gm_slice T=2): baseline
  FQZ9 4.86 s, background 11.55 s (aggregate 4.99 MB/s); adaptive FQZ9 3.00 s, background
  11.47 s (aggregate 5.02 MB/s). FQZ9 1.62x faster, background unchanged, aggregate flat
  (background-bound), total CPU 29.53 → 25.49 s (-13.7%), FQZ9 RSS 134.0 → 139.7 MB (+4.3%).
- **Target verdict:** the >= 4 MB/s gm target was not met: gm encode 3.689 MB/s (1.51x vs
  same-window baseline; 1.58x vs 105.8 s reference) and decode 3.520 MB/s (1.48x; 1.65x vs
  115.3 s reference). 16S reached 3.978/4.005 MB/s (2.04x/2.10x); zymo decode reached 5.195
  MB/s (2.10x) but encode 3.275 MB/s (1.28x). The main thread's causal chain (qual features
  → `W0_qual` → layers 1/2 → `logits_to_freq` → range coder) is the bottleneck; the helper
  (seq features + `W0_seq`) runs in parallel and is faster than the main.

### Controlled back-to-back comparisons (gm_slice, 150 reads, 5,747,859 bases, 11,519,343 B raw, T=4, host load ~40)

| Workload | Baseline | Adaptive default (falls back under load) | Forced split (`ONTZIP_SPLIT=1`) |
|---|---|---|---|
| Encode | 16.28 s wall / 20.20 s CPU / 135.9 MB | 16.02 s / 19.48 s CPU / 136.2 MB | **12.32 s / 19.70 s CPU / 138.1 MB** (1.32x wall, -2.5% CPU, +1.6% RSS) |
| Decode | 10.81 s / 23.04 s CPU / 127.3 MB | 12.29 s / 22.78 s CPU / 127.6 MB | **8.57 s / 20.92 s CPU / 130.3 MB** (1.26x wall, -9.2% CPU, +2.4% RSS) |
| Pipeline (`enc --index --chunk-bases 1048576 --block-size 1048576` + `verify` + `get-record 37`) | 28.14 s wall / 49.57 s CPU / 136.1 MB peak | 33.97 s / 49.08 s CPU / 137.1 MB | **21.34 s / 47.00 s CPU / 145.9 MB** (1.32x wall, -5.2% CPU, +7.2% RSS) |
| Concurrent: FQZ9 alongside 4× `fqz5` encode gm_slice T=2 | FQZ9 16.28 s, background 39.23 s (aggregate 1.47 MB/s) | FQZ9 16.02 s, background 40.44 s (1.42 MB/s) | FQZ9 12.32 s, background 43.03 s (1.34 MB/s, -9% aggregate) |

Container, `.oidx`, and `get-record` bytes are identical in all three pipeline runs. The
adaptive default uses the original path under load (CPU/RSS same as baseline; wall
differences are host-load noise). Forced split is faster for FQZ9 but slows the background
job under oversubscription; the adaptive gate falls back under load and keeps aggregate
throughput flat. On a quiet 12-core host, 8+2 threads fit and the gate enables split.

### Isolated per-thread measurements (gm slice 100k bases, host load ~40)

- Original `model_forward` 2010.8 ns/base; fast unsplit 1752.4 ns/base; split main full
  1589.3 ns/base; split helper full 705.7 ns/base; split main forward (l0_qual+l1+out)
  1196.6 ns/base.
- Original full path ~2457 ns/base (forward + ~446 ns features/l2f/rc); split main is
  ~1.55x faster per thread and the helper runs in parallel. The quiet-host target verdict
  is in the quiet-host verification subsection above.

### Gates (Wave 5C)

`blood check` ok; `blood lint` 0 findings; `blood test` 268/268; `blood build -o build/ontzip`
ok (`build/ontzip` 10,193,027 B sha256
`e5fe311d286656dd857e27061d9aa6dabe7b097993c1de115e203d7a77758019`); `./build/ontzip
selftest` 34/34; `make linux` ok (`build/ontzip-linux` 10,269,600 B static x86-64 ELF sha256
`77c358b8143b88f015add55d856720c225a13ba54f8f63fc3fc36fa6687b95c6`).

## Wave 6B — BAMZ v5 (2026-12-29)

BAMZ v5 (`--codec bam2`, payload `BAMZ` version 5, `B4` container unchanged) targets a 1.0%
tumor reduction over BAMZ v4 while keeping byte-identical round-trips, no normal/demo
regression, v4 legacy decode, and speed within 1.5x of v4. Measurements below use the
experimental C driver linked from `src/ffi/bamz2.c` with the embedded v5 model and 32 MiB
blocks, 4 threads; host load was high (other crew jobs, load average ~40–60), so wall times
are pessimistic and load-dependent. Encoded container bytes and decoded SHAs are
load-independent.

| Corpus | Raw BAM | Bases | **BAMZ v5** | v4 baseline | Delta | bits/base | Decoded SHA-256 |
|---|---:|---:|---:|---:|---:|---:|---|
| `demo_tumor.bam` (chr20.fna) | 382,070,490 | 224,492,945 | **92,389,944** (12 blocks) | 93,540,363 | **-1,150,419 (-1.230%)** | 3.2924 | `a1258890…` ✓ |
| `demo_normal.bam` (chr20.fna) | 163,501,549 | 97,084,611 | **41,968,121** (5 blocks) | 42,465,081 | **-496,960 (-1.170%)** | 3.4583 | `656f95f8…` ✓ |
| `demo.bam` (demo.fasta) | 128,498,002 | 71,426,197 | **30,354,204** (4 blocks) | 31,230,633 | **-876,429 (-2.806%)** | 3.3998 | `cdb6ed56…` ✓ |

Tumor target: <= 92,604,959 B (-1.0% vs v4) met with **215,015 B margin**; vs CRAM v3.1
110,211,169 B = -16.17%, vs CRAM v3.1 L9 109,816,467 B = -15.87%, vs BAMZ v3 95,011,691 B =
-2.76%. Demo vs CRAM v3.1 53,936,592 B = -43.72%.

### Tumor section breakdown (32 MiB blocks)

| Section | BAMZ v4 | BAMZ v5 | Delta |
|---|---:|---:|---:|
| META | 129,440 | 102,920 | -26,520 |
| NAMES | 232,239 | 212,739 | -19,500 |
| CIGAR | 1,881,605 | 1,862,997 | -18,608 |
| QUAL | 83,558,150 | 83,212,472 | -345,678 |
| SEQ | 2,920,555 | 2,362,899 | -557,656 |
| AUX_MM | 984,894 | 902,745 | -82,149 |
| AUX_MD | 181,886 | 175,216 | -6,670 |
| AUX_ML | 2,888,518 | 2,871,409 | -17,109 |
| AUX_REST | 702,545 | 629,735 | -72,810 |
| AUX_STRUCT | 40,001 | 36,996 | -3,005 |
| MISC | 12,138 | 12,138 | 0 |
| Section sum | 93,531,971 | 92,382,266 | -1,149,705 |
| Container | 93,540,363 | 92,389,944 | -1,150,419 |

Model v5 (640×2, 111 v2fix features, 1,134,384 B) 50k-step training test bits/q 3.1002 float
/ 3.10091 quantized vs v4 3.1084; QUAL saving -345,678 B on tumor. Rejected: 1024×2 width
(3.1118), 8 interaction features (3.1205 vs 3.1143 at 20k), 8 non-causal read-stat features
(3.1378 vs 3.1331 at 10k). Details in `experiments/bamz5/RESULTS.md`.

### Soft-clip method 2 (reference-aligned clips)

Per-block clip method 2 totals in the final containers (segments emitted at >= 64 bp):

| Corpus | Clip bases | Segments | Aligned seq bases | Literal bases | lit_z | meta_z | clip range | Main SEQ range |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| tumor | 5,567,880 | 2,867 | 2,912,447 | 2,655,433 | 587,050 | 24,050 | 137,411 | 1,613,896 |
| normal | 2,681,083 | 1,622 | 1,292,037 | 1,389,046 | 305,044 | 13,236 | 62,537 | 681,902 |
| demo | 10,782,690 | 5,469 | 9,487,975 | 1,294,715 | 230,771 | 40,104 | 253,617 | 436,105 |

Global tumor aligner totals (minlen 16 recursion, before the 64 bp emission filter): 25,669
runs, 5,567,880 clip bases, 3,249,303 aligned (58.4%), 3,135,709 matches, 89,015 mismatches,
24,579 insertions, 47,099 deletions, 18,444 segments. Global simulator at minlen 64 gave
736,779 B (lit_z 579,480 + meta_z 22,989 + range 134,310); per-block container streams are
748,511 B (+11,732 B adaptation/header loss across 12 blocks). Demo has 10.78M clip bases and
88% aligned by method 2, explaining its larger-than-v4 improvement. Encoder index: k=13
count-sort, 2^26 buckets (268,435,456 B kstart + 4 bytes per reference position; chr20 256 MiB
kpos; demo.fasta 936 MiB kpos), built once per container and shared read-only across block
threads; decoder needs no index.

### Timings and RSS (4T, 32 MiB blocks, concurrent host load ~40–60)

| Corpus | Encode wall / user / RSS | Decode wall / user / RSS | Notes |
|---|---|---|---|
| tumor | 404.73 s / 688.46 s / 1,556,250,624 B | 1,253.42 s / 2,304.92 s / 528,547,840 B | encode 4.046 T instructions / 2.282 T cycles; decode 6.366 T instructions / 7.953 T cycles; v4 quiet baseline 138.34 s / 508.12 s user / 1.018 GB RSS; v4 quiet decode 354.32 s / 1,385.99 s user / 6.330 T instructions / 4.338 T cycles |
| normal | 178.19 s / 284.24 s / 987,824,128 B | 892.39 s / 1,969.87 s / 385,908,736 B | decode 4.642 T instructions / 6.659 T cycles; SHA `656f95f8…` match |
| demo | 178.08 s / 265.18 s / 2,039,234,560 B | 1,031.62 s / 1,672.77 s / 617,414,656 B | decode 3.520 T instructions / 5.809 T cycles; demo.fasta index dominates encode RSS; SHA `cdb6ed56…` match |

Encode CPU increased ~13% instructions vs quiet v4 tumor (4.046 T vs 3.581 T; +aligner and
LZMA AUX); decode uses the same v5 MLP shape and adds only clip reconstruction (no reference
index). Wall times are noisy under concurrent crew load; quiet-host decode threshold is
>= ~0.72 MB/s (<= ~531 s tumor 4T).

### Controlled v4 vs v5 benchmark (4 MB slices, same host state)

To compare v4 and v5 under identical host conditions (the full-corpus runs above were taken
while sibling crew jobs held host load ~40–60), 4 MB raw-BAM slices were cut from the first
records of each corpus with the original header: tumor 4,204,070 B / 322 records, normal
4,424,017 B / 187 records, demo 4,462,485 B / 1,511 records. Each slice is one block (C=1),
32 MiB block, 4 threads requested (single block uses one worker). The v4 driver was compiled
from `718cb91` sources; the v5 driver from the final source. Runs were interleaved v4/v5 on
the same host state; the table is the low-load rerun (load average 17–23, processes ~100% CPU;
a prior rerun at load ~135–145 gave identical decode instruction ratios within 0.3% but
1.2–1.8x higher wall/user/cycles, confirming cycles/wall depend on host load and core
placement while instruction counts do not). Decoded slice SHA-256 matches the input slice
byte-exact for both versions: tumor `ab49bc6d…`, normal `e47d51ab…`, demo `cfa590db…`.

Encode (total, including one-time reference index build; bytes/instructions/cycles):

| Corpus | Ver | Container B | Real s | User s | RSS B | Instructions | Cycles |
|---|---|---:|---:|---:|---:|---:|---:|
| tumor | v4 | 979,520 | 3.41 | 3.39 | 150,126,592 | 31.316 B | 10.596 B |
| tumor | v5 | **968,196** (-1.156%) | 4.73 | 4.64 | 676,167,680 | 36.615 B | 15.103 B |
| normal | v4 | 1,119,161 | 5.32 | 5.20 | 152,961,024 | 43.484 B | 15.778 B |
| normal | v5 | **1,104,976** (-1.267%) | 6.18 | 6.09 | 675,741,696 | 48.179 B | 20.107 B |
| demo | v4 | 932,494 | 1.83 | 1.74 | 509,542,400 | 18.906 B | 6.251 B |
| demo | v5 | **892,752** (-4.262%) | 5.58 | 5.38 | 1,715,339,264 | 38.540 B | 20.825 B |

One-record slice index-build overhead: chr20 (tumor/normal) 1.08 s real / 1.03 s user /
661,618,688 B RSS / 5.718 B instructions / 4.202 B cycles; demo.fasta 4.62 s / 4.46 s /
1,695,334,400 B / 20.848 B instructions / 14.132 B cycles. Subtracting the index build,
v5 vs v4 encode is: tumor 3.65 s vs 3.41 s (1.07x wall, 1.06x user, 0.987x instructions,
1.029x cycles); normal 5.10 s vs 5.32 s (0.96x, 0.97x, 0.976x, 1.008x); demo 0.96 s vs
1.83 s (0.52x, 0.53x, 0.936x, 1.071x). Total ratios including index build: tumor wall 1.39x
/ user 1.37x / instructions 1.169x / cycles 1.425x / RSS 4.50x; normal 1.16x / 1.17x /
1.108x / 1.274x / 4.42x; demo 3.05x / 3.09x / 2.039x / 3.332x / 3.37x (the index build
dominates these 4 MB slices; on the full demo container it is 4.6 s of the 175.8 s encode,
1.7% of user CPU and 1.1% of instructions, and its 1.70 GB index explains most of the
2.04 GB full demo encode RSS).

Decode (no reference index; C=1):

| Corpus | Ver | Real s | User s | RSS B | Instructions | Cycles | Ratios wall/user/ins/cyc/RSS (v5/v4) |
|---|---|---:|---:|---:|---:|---:|---|
| tumor | v4 | 19.16 | 18.93 | 148,471,808 | 101.551 B | 57.555 B | |
| tumor | v5 | 22.23 | 21.51 | 148,832,256 | 101.721 B | 63.822 B | 1.16x / 1.14x / 1.0017x / 1.109x / 1.002x |
| normal | v4 | 29.99 | 29.19 | 145,440,768 | 143.445 B | 88.755 B | |
| normal | v5 | 27.40 | 27.27 | 145,506,304 | 143.547 B | 84.456 B | 0.914x / 0.934x / 1.0007x / 0.952x / 1.0005x |
| demo | v4 | 5.97 | 5.93 | 499,482,624 | 36.755 B | 18.773 B | |
| demo | v5 | 5.99 | 5.94 | 500,613,120 | 36.862 B | 18.781 B | 1.003x / 1.002x / 1.0023x / 1.003x / 1.0004x |

Decode instruction counts are +0.07% to +0.23% on slices, matching the full-tumor
+0.57% (6.366 T vs 6.330 T quiet v4); decode wall/user are 0.91–1.16x on the same host state
(well within the 1.5x requirement) and RSS is within 0.25%. Full-corpus loaded decode wall
(1,253 s vs 354 s quiet) is not a valid speed ratio because sibling load pushed processes
onto slower cores (cycles 7.953 T vs 4.338 T); instruction counts and the same-state slice
runs are the controlled speed evidence.

### Concurrent workload (BAMZ decode + signal-sf encode)

Setup: 4 MB tumor slice decode (4T) run alongside root CLI `enc --codec signal-sf --model
src/signal/sf/models/model_ss_128.sfm --sf-lr 0.003 --block-size 8M --threads 4` on
`signal_subset.ontr` (138,208,120 B → 55,671,315 B, 18 blocks), both started together with
`/usr/bin/time -l`; host load ~34, processes ~100% CPU. Isolated signal-sf: 14.24 s wall /
49.90 s user / 308,379,648 B RSS / 864.29 B instructions / 174.61 B cycles. Isolated BAMZ
slice decode (quiet run above): v4 19.16 s / 18.93 s user / 148,471,808 B RSS; v5 22.23 s /
21.51 s user / 148,832,256 B RSS.

| Run | BAMZ wall (raw MB/s) | signal-sf wall | Makespan | Combined input MB/s | BAMZ RSS | signal-sf RSS |
|---|---:|---:|---:|---:|---:|---:|
| v4 concurrent | 19.55 s (0.215) | 15.35 s | 19.55 s | 7.28 | 149,929,984 B | 309,084,160 B |
| v5 concurrent | 19.44 s (0.216) | 15.51 s | 19.44 s | 7.33 | 150,274,048 B | 308,232,192 B |

Combined input = 4,204,070 B BAMZ + 138,208,120 B signal = 142,412,190 B. v5 vs v4 under
concurrency: BAMZ wall 0.994x, user 1.000x, instructions 1.0023x, cycles 0.996x, RSS 1.002x;
signal-sf wall 1.010x (within run-to-run noise; its instructions 0.997x), RSS 0.997x;
whole-platform makespan 19.44 s vs 19.55 s (-0.6%), combined throughput +0.6%, total RSS
458,506,240 B vs 459,014,144 B (-0.11%). Both concurrent BAMZ outputs match slice SHA
`ab49bc6d…`. The signal job adds ~8% wall/CPU to itself when sharing the machine; v5 does
not add measurable platform overhead vs v4, and BAMZ decode RSS (~150 MB) remains small
next to the signal job (~308 MB).

Gates (Wave 6B): `blood check` ok; `blood lint` 0 findings; `blood test --timeout 120`
268/268 passed; `selftest` 34/34; `make linux` ok (`build/ontzip-linux` 11,465,488 B sha256
`3e4672f4…`); `build/ontzip` 11,382,147 B sha256 `8aea0691…`; legacy conformance 48/48
(including `bamz4.ontz` decode-only byte-exact at 1T/4T); root CLI sample v5 round-trip SHA
`59f4e001…` matches.

## Wave 6C — VCF4 (2026-12-29)

Measured on Apple M4 Pro (12 cores, 24 GB RAM, macOS arm64), Blood 0.0.25, zig 0.17.1, root
CLI, 4 threads unless noted. Host load average was 30-70 during the session; timings are
same-run baseline/VCF4 pairs and approximate. All round-trips SHA-256 verified; VCF3 archive
decode byte-identical. VCF4 supersedes VCF3 for current writers; VCF3 (`VCF3` v1) and
VCF1/VCF2 remain decode-only legacy paths.

### VCF4 (`--codec vcf`, codec ID 6, payload `VCF4` version 1, `VCFR` fallback)

| Corpus | BGZF B | Raw B | Records | VCF4 payload B (blocks) | ONTZ container B | bits/record | vs BGZF | vs VCF3 | vs zstd -19 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| GIAB HG001 happy, 32 MiB | 102,304,634 | 1,160,380,574 | 5,856,769 | 20,599,546 (35) | **20,601,834** | 28.1409 | **-79.862%** | **-2.052%** | **-69.016%** |
| GIAB HG001 happy, 64 MiB | 102,304,634 | 1,160,380,574 | 5,856,769 | 20,592,424 (18) | **20,593,624** | 28.1297 | -79.870% | -1.468% | -69.028% |
| HG002 SV Tier 1 v0.6, 32 MiB | 25,738,211 | 154,770,760 | 74,012 | 10,468,826 (5) | **10,469,194** | 1131.62 | **-59.324%** | **-0.033%** | **-34.690%** |
| HG002 SUP WF SV, 32 MiB | 44,040,868 | 546,000,094 | 35,807 | 20,638,834 (17) | **20,639,970** | 4611.38 | **-53.135%** | **-0.009%** | **-25.422%** |
| HG002 SUP WF SV, 64 MiB | 44,040,868 | 546,000,094 | 35,807 | 20,531,047 (9) | **20,531,671** | 4587.19 | -53.380% | -0.007% | -25.814% |

- GIAB target <= 20,612,700 B: **20,601,834 B** (margin 10,866 B). VCF3 baselines:
  21,033,368 B (GIAB 32 MiB), 20,900,523 B (GIAB 64 MiB), 10,472,603 B (Tier 1),
  20,641,831 B (SUP 32 MiB), 20,533,197 B (SUP 64 MiB). ONTZ framing: 2,288 B (35 blocks),
  1,200 B (18), 368 B (5), 1,136 B (17), 624 B (9).
- SHA-256: GIAB `de5edef1693fb800cd87286d5a2b36cabc8eaf3e3a6319be2d01566f08a428db`,
  Tier 1 `acb72e39b603bfdb70cf0263a47edc25a339c8855c4b056fa7b0a30716a54184`, SUP
  `787c06c909a44a52b01441bb8fa5783a7a439413f2f14fb93f52d2eff307d37b`.
- VCF4 adds 8 persistent stream models (block `seq % 8`), logistic QQ and POS mixers,
  2048-context REGIONS/FMT, length escape, INDEL prefix seeding, early INFO pattern/REGIONS,
  32-context pair models. Blocks with < 8,192 records are sparse: fresh models + stream reset
  (`FLAG_STREAM_SPARSE`); this fixed the initial all-persistent SUP regression (20,660,485 B,
  +18,654 B vs VCF3) to 20,639,970 B. Dense blocks keep persistent sharing.
- Speed, VCF4/VCF3 ratio (same-run; gate <= 1.5x; host load 10-26 ambient, repeated and
  interleaved, plus controlled concurrent run at load ~130): GIAB enc 4T median 1.20x real /
  1.15x user / 1.11x instructions, 1T 1.10x / 1.23x; GIAB dec 4T median 1.19x real / 1.10x
  user / 1.14x instructions (interleaved paired median 1.18x real / 1.15x user, range
  1.01-1.30x), 1T 1.16x / 1.15x, 8T 1.07x / 1.17x; Tier 1 enc 4T 0.94x / 0.99x, dec 4T 1.06x
  / 1.13x / 1.13x, dec 1T 1.21x / 1.15x; SUP enc 4T 0.96x / 1.00x, dec 4T 1.00x / 1.03x /
  1.02x, dec 1T 0.97x / 0.97x. Controlled concurrent (4 CPU-bound workers): GIAB enc 1.08x
  real / 1.15x user, GIAB dec 1.25x / 1.20x, Tier 1 enc 0.95x / 1.01x, Tier 1 dec user 1.29x
  / insn 1.13x (real 1.59x is 0.2 s scheduling noise), SUP enc 1.06x / 1.01x, SUP dec 0.98x /
  1.00x. Peak RSS medians (VCF3 -> VCF4): GIAB enc 245.9 -> 254.8 MB (+3.6%), GIAB dec 163.8
  -> 180.4 MB (+10.1%), Tier 1 dec 224.2 -> 236.8 MB (+5.6%), SUP dec 370.0 -> 373.1 MB
  (+0.8%); concurrent GIAB enc +0.3%, dec +12.8%, Tier 1 enc +1.7%, dec +5.9%, SUP enc
  -5.4%, dec +0.3%. First-pair absolute CLI times at load ~24: GIAB 4T enc 5.12 s / dec
  4.08 s (VCF3 4.68 / 3.37 s); Tier 1 enc 16.78 s / dec 0.22 s (VCF3 13.98 / 0.20 s); SUP
  enc 9.68 s / dec 0.32 s (VCF3 10.61 / 0.31 s). Full per-run table:
  `experiments/vcf4/RESULTS.md`.
- `bench --codec vcf --threads 4` on Tier 1: VCF4 single enc 6.0 / dec 171.4 MB/s, multi enc
  12.7 / dec 199.7 MB/s, RSS 646.9 MB; baseline binary VCF3 single enc 5.6 / dec 230.7 MB/s,
  multi enc 13.1 / dec 498.7 MB/s, RSS 621.8 MB. The multi-dec output gap is dominated by the
  current bench harness's sequential `std.bytes.eq` memcmp over 155 MB raw (baseline binary's
  older bench used XXH64 + length); CLI 4T decode is 1.13x baseline.
- Rejected: S=4 streams (40,184 B smaller on GIAB experiment batch 3 but caps decode at 4
  streams), threshold 4,096 (not robust for 64 MiB SUP blocks; raised to 8,192), all-persistent
  SUP (regression), and VCF3-era context/transform rejects. Full record:
  `experiments/vcf4/RESULTS.md`.
- Gates (integrated landing on Wave 6B `a88e33e`; measured on Blood v0.0.25): `blood lint` 0; `blood check` ok; `blood test`
  271/271; `selftest` 34/34; `make linux` ok (`build/ontzip` 11,547,859 B sha256 `712ef227…`;
  `build/ontzip-linux` 11,660,592 B sha256 `0ef2c2fe…`); legacy conformance 49/49 (15 legacy, 34
  current; new `vcf4` fixture; `bamz4` and `vcf3` legacy decode-only).

## Wave 6A — FQZ10 FASTQ ratio frontier (2026-12-29)

Branch `wave6a` (base `718cb91`). Goal: gm24631 container <= 76,332,808 B (-1.0% vs FQZ9
77,103,847 B) with zymo/16S no regression, byte-identical round-trips, FQZ9 v1/v2 archives
still decoding, and speed within 1.5x of FQZ9. Full experiment log and rejected alternatives:
`experiments/fqz10/RESULTS.md`.

**Result: gm 76,417,107 B (-686,740 B, -0.891%), missing the -1.0% target by 84,299 B; zymo
155,009,073 B (-0.399%); 16S 270,169,721 B (-5.962%).** All three corpora improved and
round-trip SHA-256 matches; the gain is real but below the requested gm frontier.

### Implementation

- `src/fastq/cons_smix.blood`: SMix2 19-context logistic mixer (exact c4,c6,c8,c9,c10,c12,
  c5,c7,c11,c3,c2,c1; hashed c14,c16,c13h; match 16-base 2^26; match2 12-base 2^24; match3
  6-base 2^22; position-in-read; Laplace-1 prior; count limit 28; mixer shift 12; APM update
  shift 6; APM blend `(3*pmix+papm)>>2`). Counters stored as packed `u16` in Blood, bit-exact
  with the C prototype.
- `src/fastq/cons_seq.blood`: `DICT_FLAG_SMIX2 = 4` (new sequence sections write flags `5`,
  empty dict + SMIX2; old flags 1/2 decode through the old 9-context SMix path).
- `src/fastq/nn_codec.blood`: v1 and v2 writers use SMix2; model section now
  `[u32 raw_len|0x80000000][LZMA_Alone]` via new FFI `src/ffi/fqz10_lzma.c` (existing
  `ontzip.bam.zstd.ZstdC` service; legacy zstd -19 model sections decode when bit 31 is clear).
- Archive magic/version stays `FQZ9` v1/v2 (no version bump); new archives are identified by
  SMIX2 flag + model high bit. Old FQZ9 binaries do not decode new archives; the new binary
  decodes old FQZ9 v1/v2 archives.

### Full-corpus comparison (FQZ9 vs FQZ10, identical files)

| Corpus | FQZ9 container B | FQZ10 container B | Delta | bits/base FQZ9 → FQZ10 | Enc FQZ9 → FQZ10 | Dec FQZ9 → FQZ10 | Enc RSS | Dec RSS |
|---|---:|---:|---:|---:|---|---|---|---|
| gm24631 | 77,103,847 | **76,417,107** | -686,740 (-0.891%) | 5.0144 → 4.9697 | 101.26 s quiet / 256.6–328.4 s load → 204.99 s concurrent load | 103.91 s quiet / 230.3–255.7 s load → 368.22 s concurrent load | 653–705 MB → 1.372 GB | 779–782 MB → 1.355 GB |
| zymo | 155,630,021 | **155,009,073** | -620,948 (-0.399%) | 3.9190 → 3.9033 | 278.8 s quiet / 545.6–662.6 s load → 375.24 s concurrent load | 287.7 s quiet / 505.8–671.8 s load → 593.42 s concurrent load | 1.72 GB → 2.043 GB | 1.70 GB → 1.928 GB |
| 16S | 287,299,511 | **270,169,721** | -17,129,790 (-5.962%) | 4.4838 → 4.2164 | 532.7 s quiet / 1049.3 s load → 839.18 s concurrent load | 544.7 s quiet / 934.2 s load → 817.41 s concurrent load | 2.36 GB → 2.634 GB | 2.84 GB → 2.430 GB |

- FQZ9 references are the documented quiet 4T / Wave 4C / Wave 5C numbers; FQZ10 timings were
  measured with all three 4T encodes (or decodes) running concurrently plus sibling jobs
  (host load 17–45), so wall times are not directly comparable to quiet FQZ9. User CPU and
  retired instructions are recorded in `experiments/fqz10/RESULTS.md`; the +0.7 GB gm RSS
  comes from the SMix2 tables (581 MB u16 counters + 256 MB match + 64 MB match2 + 16 MB
  match3). A quiet-host FQZ10 vs FQZ9 speed rerun is still required to settle the 1.5x target.
- Concurrent workload: three 4T encodes (gm + zymo + 16S, 1,997,646,038 raw B total) finished
  in 839.18 s makespan (2.38 MB/s aggregate); three 4T decodes finished in 817.41 s
  makespan (2.44 MB/s aggregate). Decoded SHA-256: gm `417e1b94…`, zymo `4fb5bda6…`,
  16S `d8ea3349…` all match raw.
- Archive breakdown (bytes): gm hdr 105,838 + seq 25,036,097 + qual 50,936,159 + model 338,296
  + 29 = 76,416,419 archive (+688 ONTZ = 76,417,107); zymo 5,286,385 + 11,387,122 +
  138,009,658 + 324,611 + 33 = 155,007,809 (+1,264); 16S 5,813,187 + 30,994,521 +
  233,039,530 + 320,290 + 33 = 270,167,561 (+2,160). Sequence section deltas: gm -682,743 B
  (2.65% of seq), zymo -618,408 B (5.15%), 16S -17,124,527 B (35.59%); model LZMA saves
  3,997 / 2,540 / 5,135 B; quality and header bytes unchanged.
- Same-condition gm200 slice (quiet host load ~4.5, 15,057,575 B raw, 4T): FQZ9 baseline enc
  6.645 s (2.266 MB/s, RSS 145,571,840 B) / dec 6.478 s (2.324 MB/s, RSS 137,150,464 B) vs
  FQZ10 enc 7.807 s (1.929 MB/s, 1.175x, RSS 1,007,534,080 B) / dec 7.127 s (2.113 MB/s,
  1.100x, RSS 982,188,032 B); container 5,060,682 → 5,033,608 B (-0.536%). SMix2 overhead is
  ~1.1–1.2x on quiet host; full-corpus quiet rerun still recommended for the 1.5x gate.
- Rejected experiments (details in `experiments/fqz10/RESULTS.md`): match table 2^27
  (-8,863 B full gm for +256 MB), match2 2^26 (-119 B for +192 MB), 25-bit hashed tables
  (-600 B gm200 for +~400 MB), mixer context expansions, APM variants, order18/20, extra
  match length variants, per-read quality adaptation (~10 KB oracle bound), classical context
  mixing, 5-bit embeddings (net +14 KB), all-position quality retraining not attempted
  (<=~39 KB theoretical).
- Gates (rebased onto origin/main `604a766` with Wave 6B BAMZ v5 + Wave 6C VCF4; measured on
  Blood v0.0.25): `blood check`
  ok; `blood lint` 0 findings; `blood test --timeout 120` **271/271**; `blood build -o
  build/ontzip` ok, `./build/ontzip selftest` **34/34** (build/ontzip 11,564,883 B sha256
  `0ffd15be…`); `make linux` ok (build/ontzip-linux 11,625,616 B sha256 `47a44e3a…`). Legacy
  fixtures `tests/fixtures/legacy/fqz9.ontz` and `fqz9_v2.ontz` decode.

## Wave 6E — ONTC v2 corpus-layer compression frontier (2026-12-29)

Branch `wave6e`, base `718cb91` (Wave 5B build
`dedfa4da…`, codec outputs identical to `2112a80`). Baseline representative 16-member
archive **1,774,225,934 B** (`c9351e11…`, 229,049 chunks, 307 blocks, unique 2,577,878,875 B,
dedup 94,548,520 B); target <= **1,738,741,415 B** (-2.0%). The corpus layer now reads
optional manifest columns 6–11 (`model`, `sf_lr`, `sf_decay`, `sf_bias_mode`, `sf_ad_lr_w`,
`sf_ad_group_mode`) and `best` routes by content to the already-proven root codecs (BAMZ v4
`bam2`+recipe, VCF3+recipe, BEDZ v2+recipe, FQZ9 `fastq-nn` with in-memory gzip inflation,
SF `signal-sf`, F5Z3 `fast5-sf`, B5Z3 `blow5-sf`, etc.); ONTC stays v1 and old archives
remain readable. Full details and negative results: `experiments/ontc-v2/RESULTS.md`,
`docs/EXPERIMENTS.md` Wave 6E, `docs/PLATFORM.md` §22.

### Final Wave 6E archive (16 members, 3 refs)

| Metric | Value |
|---|---|
| Archive size | **1,724,511,114 B** (`678a5f92d1c112c92dbf413b6c1e4b93854e781f1072e4703391f79f445951fb`) |
| vs baseline 1,774,225,934 B | **-49,714,820 B (-2.802%)**; 14,230,301 B under target |
| vs raw 2,600,545,666 B | -33.687% |
| vs tar+zstd -19 2,342,583,675 B | -26.384% |
| vs per-file content baseline 2,005,926,535 B | -14.029% |
| vs per-file byte-exact baseline 2,436,673,752 B | -29.227% |
| Chunks / blocks | 224,681 / 302 (190 raw = 1,595,397,463 B; 112 zstd = 933,683,126 -> 122,834,795 B) |
| Unique / referenced / dedup | 2,529,080,589 / 2,623,629,109 / 94,548,520 B |
| Metadata | raw 8,761,857 B / comp 6,278,760 B (0.364% of archive) |
| Create (`--threads 12`, shared host) | 2473.34 s real / 4146.23 s user / 20.91 s sys; max RSS 4,546,494,464 B (peak footprint 4,753,806,376 B); load 71.84/93.34/86.57 -> 34.87/38.99/42.13 |
| Verify (`--threads 12`) | 2835.17 s real / 10693.68 s user / 49.29 s sys; max RSS 2,144,059,392 B (peak footprint 2,237,843,952 B); host load 62.93/47.82/44.96 -> 21.15/32.13/59.95; OK 16/16 SHA-256 |
| Build / gates | `blood check` ok, `blood lint` 0 findings, `blood test --timeout 120` 269/269, `blood build -o build/ontzip` ok, `./build/ontzip selftest` 34/34, `make linux` ok; final binaries `build/ontzip` 10,226,259 B sha256 `8f0cdb1a617d1045958ec8e821df653678ce865bc2a59a518237746e440d7421`, `build/ontzip-linux` 10,297,872 B static x86-64 ELF sha256 `e66515652efb1d8b261cbe8ce5bba3e74fc909e915d6baf6f8a3984fd64ef80c` (runtime on x86-64 Linux unverified locally) |

Member containers (content bytes): refs chr20 64,444,167 / demo.fasta 235,266,715 / tb
4,411,532; bam2 demo 31,230,633 / normal 42,465,081 / tumor 93,540,363; VCF3 giab 21,033,368;
auto BGZF sup 546,000,094 / tier1 154,770,760; BEDZ pileup 7,134,583; FQZ9 zymo 155,630,021;
FQZ5 plasmid_basecalls 3,658,610; SF fast64 plasmid 502,486,508; B5Z3 uhr 644,903,446;
F5Z2 fast5 6,459,859; CRAM raw 110,193,369.

Baseline deltas: BAMZ v4 tumor -16,214,438 B vs BAMZ v1 (demo/normal were already bam2 in
baseline); FQZ9 vs FQZ5 zymo -12,490,038 B; B5Z3 vs B5Z2 uhr -10,857,777 B;
SF fast64 vs SCM3 plasmid -9,236,033 B. Zymo single-member corpus test: container
155,630,021 B -> archive 154,933,770 B (stored blocks 154,512,949 B, meta raw 530,277 /
comp 420,725 B; create 294.77 s real / 904.23 s user / 1.69 s sys, RSS 1,514,127,360 B).

### Previous-vs-new and routing decomposition (same 16 members, 12T)

| Config | Archive B | SHA-256 | Create real / user / max RSS | Verify real / user / max RSS |
|---|---:|---|---|---|
| (a) old code (`718cb91`) + old manifest | 1,774,226,261 | `0991bec8…` | 822.81 / 1128.06 s / 3,022,159,872 B (load 3.7->5.1) | 1115.84 / 3230.14 s / 1,484,488,704 B (load 4.8->8.9) |
| (b1) old code + new manifest verbatim | 1,841,008,597 | `faf9442e…` | 1202.20 / 1093.21 s / 3,019,243,520 B (load 3.7->9.6) | — |
| (b2) old code + routing-only manifest (BAMZ v4 tumor) | 1,758,065,884 | `ff368f95…` | 1194.19 / 2180.64 s / 2,832,007,168 B (load 3.7->10.0) | — |
| (c) new code + new manifest (Wave 6E) | **1,724,511,114** | `678a5f92…` | first 2473.34 / 4146.23 s / 4,546,494,464 B (load 72->35); repeat 1348.88 / 3732.28 s / 4,041,867,264 B (load 3.7->6.1; byte-identical) | first 2835.17 / 10693.68 s / 2,144,059,392 B (load 63->21); repeat interrupted by a device session drop at demo_normal after demo.bam OK (demo.bam quiet repeat ~4 min vs ~22 min first run under load; no full repeat timing) |

Documented baseline 1,774,225,934 B `c9351e11…`; measured (a) is +327 B metadata-only
variance (blocks identical 1,767,877,836 B). Routing-only gain (a)->(b2) = -16,160,377 B
(BAMZ v4 tumor); code-change gain (b2)->(c) = -33,554,770 B (FQZ9 zymo -12,490,038, B5Z3
uhr -10,857,777, SF fast64 plasmid -9,236,033, plus block/metadata differences). Literal
new manifest on old code (b1) is +66,782,336 B worse (old `best` picks BAMZ v1 and `auto`
decompressed zymo store). High host load inflated wall ~1.83x on create (repeat
byte-identical); user CPU and archive bytes/SHA are stable. New verify user CPU is 3.31x
old (BAMZ v4/FQZ9/SF decode vs BAMZ v1/FQZ5/SCM3/B5Z2 + 12T overhead) and max RSS 2.14 vs
1.48 GB; the old fast manifest remains available for speed.

### Integrity and metadata

- Per-member `corpus extract ... - | sha256` matched the original files **16/16**
  (`experiments/ontc-v2/results/extract_sha256.tsv`; members 4 at a time, `--threads 4`,
  1121.7 s wall under host load ~50).
- `corpus ref` SHA-256 matched originals 3/3: chr20 `0ff3eab7…`, demo `50c15bd3…`, tb
  `a7ac0cce…`. `corpus range` matched `dd` slices: chr20.fna @1,000,000 len 65,536
  `59fc5d2b…`; demo.fasta @170,000,000 `77dd39f9…`; sup VCF.gz @1,000,000 `24424f05…`;
  tier1 VCF.gz @1,000,000 `589268e2…`; CRAM @50,000,000 `78786031…`; ONTZ range rejected
  (`Unsupported`). `corpus extract - | shasum` matched for plasmid_basecalls.fastq
  `bc957505…`, sup VCF.gz `ab4108ff…`, CRAM `176fc846…`.
- Old ONTC archive (Wave 5C binary `e5fe311d…`, `/tmp/w6e/old.ontc` 5,547 B, 3 members):
  new binary `verify: OK (3 members)`, extract SHA matched originals 3/3 (`fabb979a…`,
  `644b177d…`, `a2f2e5e5…`).
- Metadata probe: raw 8,761,857 B, zstd -19 6,278,760 B, lzma -9e 5,959,476 B;
  header+members+refs 1,564,817 B, chunk table 7,189,792 B raw, block table 7,248 B.
  Simulated compact 12 B chunk table zstd -19 3,740,470 B (saves 2,538,290 B); compact +
  varint len 3,525,559 B (saves 2,753,201 B); compact + CRC 5,373,877 B. Not integrated
  (ONTC v1 compatibility).

### Evaluated / rejected levers

- VCF3 `ontz+recipe` on SV VCFs: sup 20,641,831 B (546,000,094 logical; 17 blocks; enc
  7.85 s / 19.37 s user / RSS 843,104,256 B; dec 3.28 s / 0.79 s user), tier1 10,472,603 B
  (154,770,760 logical; 5 blocks; enc 8.40 s / 18.73 s user / RSS 639,434,752 B; dec 0.96 s
  / 0.44 s user) vs auto stored 46,219,767 B; rejected to preserve `corpus range`.
- Cross-member delta probe: sup 286 header/35,807 records/546,000,094 B raw; tier1 102
  header/74,012 records/154,770,760 B raw; shared variant keys 0, shared positions 0,
  identical lines 0.
- CRAM v2: root CRAM encodes BAM->CRAM decoded to SAM; CRAM input decode-only, cannot
  byte-exact round-trip. Root CRAM v2 on demo_tumor.bam 109,229,271 B vs BAMZ v4
  93,540,363 B; `samtools cram-size` QS stream 96,917,725 B dominates. CRAM stays raw
  110,193,369 B (stored est. 110,173,001 B).
- DNA refs: standalone zstd -19 chr20 16,156,108 B, demo 59,184,203 B, tb 1,206,614 B (sum
  76,546,925 B); xz -9e chr20 15,418,192 B (-4.57%, 74 s); bzip2 -9 chr20 17,272,338 B.
  FASTA recipe + dedup stored estimate 58,003,843 B already below standalone zstd sum; not
  integrated.
- SF v3 384x3 plasmid: 498,773,529 B (`8146a4c7…`) vs fast64 502,486,508 B (`82efc046…`):
  3,712,979 B smaller but Wave 5D 8T encode 530.94 s wall / 3511.56 s user / RSS 4.00 GB +
  decode 526.74 s wall / 3540.50 s user / RSS 2.22 GB vs fast64 4T encode 80.41 s wall /
  257.97 s user / RSS 3.98 GB + decode 69.00 s wall / 243.28 s user / RSS 2.10 GB; fast64
  used in the archive.

### Gates (Wave 6E)

Standalone Wave 6E build (base `718cb91`): `blood check` ok; `blood lint` 0 findings; `blood
test --timeout 120` **269/269**; `blood build -o build/ontzip` ok; `./build/ontzip selftest`
**34/34**; `make linux` ok; binaries `build/ontzip` 10,226,259 B sha256
`8f0cdb1a617d1045958ec8e821df653678ce865bc2a59a518237746e440d7421`, `build/ontzip-linux`
10,297,872 B static x86-64 ELF sha256
`e66515652efb1d8b261cbe8ce5bba3e74fc909e915d6baf6f8a3984fd64ef80c` (runtime on x86-64
Linux unverified locally).

Rebased onto main `2cb9563` (Wave 6A FQZ10 + Wave 6B BAMZ v5 + Wave 6C VCF4) for landing (measured on Blood v0.0.25):
gates on the rebased build: `blood check` ok, `blood lint` 0 findings, `blood test --timeout
120` **272/272**, `blood build -o build/ontzip` ok, `./build/ontzip selftest` **34/34**,
`make linux` ok; final binaries `build/ontzip` **11,581,427 B** sha256
`7cd19a29fc32be102804cde286bf01904a0dbbfaf546f29873ac4d911f0823f7` and `build/ontzip-linux`
**11,639,248 B** static x86-64 ELF sha256
`d6219ce9039ad14efcf0d1364df7ae6aef80c940585b5b34d4f72770ff7ad97f`. The 1,724,511,114 B
archive measurement above was made on base `718cb91` (BAMZ v4 / VCF3 / FQZ9 containers);
main's current BAMZ v5 / VCF4 / FQZ10 writers further reduce those containers when the
manifest is re-created on main (not re-measured in this landing).


## Wave 7A — ONTC joint FASTQ+BAM recipe (BFQ1) (2026-12-30)

Branch `wave7a`, base `ca259e0` ("Upgrade to Blood
v0.0.26", 2026-12-30), Blood 0.0.26, samtools 1.25. Integration of the frontier S3 lane
(`frontier-s3` worktree, base `76a3a82`) with independent verification. The ONTC FASTQ member
`tumor.fastq` references the earlier ONTZ BAM member `demo_tumor.bam` and stores only a 44 B
`BFQ1` v1 recipe (kind 6, outer recipe 4, zero exceptions); SEQ/QUAL/headers/plus lines are
reconstructed from the decoded BAM (`samtools fastq -T '*'` semantics).

### Inputs and joint archive

| Item | Size (B) | SHA-256 |
|---|---:|---|
| `corpora/wave2/demo_tumor.bam` (BGZF) | 207,601,904 | `3d11695b9c7b6110fafeec787c983dc30e62bc02eabfebc86b8280167c3cc485` |
| `demo_tumor.bam` decoded raw BAM | 382,070,490 | `a125889076873e9a212d0188724067cdbbc0581a9ea3b191a9a7712e0445981c` |
| `corpora/wave2/chr20.fna` | 65,518,244 | `0ff3eab72be69fad01973c2261b965e1e4bd6bc49b77bb858d603ffbe11456d7` |
| `tumor.fastq` (`samtools fastq -T '*'`, 13,525 records, 221,451,311 bases) | 480,143,295 | `516dd4e999c88e63d1cd92e13d7738f7dd6e257df73aa7bec0b50bf290d48977` |
| **Joint compact ONTC archive** (3 members, 1 ref; `--min-chunk 1048576 --max-chunk 8388608 --mask-bits 20 --threads 4`) | **107,161,847** | `aded78c0b1c90285cc1fedf376bf9de0198074c9a8a1bd3727ebe3daf4046247` |

Archive members (`results/joint_info.txt`): `chr20.fna` kind=ref recipe=3 content=64,444,167 B
chunks=37 recipe=27 B; `demo_tumor.bam` kind=ontz recipe=2 codec=bam2 content=92,390,658 B
chunks=47 recipe=91,753 B; `tumor.fastq` kind=6 recipe=4 content=0 chunks=0 recipe=44 B
(`sha256=516dd4e9…`). 84 chunks, 16 blocks, unique 156,834,825 B, dup_saved 0, blocks_raw
156,834,825 B, blocks_comp 107,123,562 B, meta_raw 95,853 B, meta_comp 38,189 B.
Create: 246.44 s real / 634.24 s user / 2.00 s sys, max RSS 2,225,635,328 B (peak footprint
2,212,104,520 B), host load ~5-12.

### Round-trip verification (independent extraction)

| Artifact | Size (B) | SHA-256 | Time / max RSS (shared host, load ~35-40) |
|---|---:|---|---|
| Extracted `demo_tumor.bam` (BGZF) | 207,601,904 | `3d11695b…` | 1047.44 s real / 2643.54 s user / 8.81 s sys; RSS 832,929,792 B |
| Extracted `tumor.fastq` (reconstructed via BFQ1) | 480,143,295 | `516dd4e9…` | 1046.64 s real / 2642.67 s user / 8.87 s sys; RSS 1,651,605,504 B |
| Extracted `chr20.fna` | 65,518,244 | `0ff3eab7…` | 2.6 s (`corpus extract`/`ref`/`range` checks) |
| BAMZ v5 baseline container -> decoded raw BAM | 382,070,490 | `a1258890…` | 1044.75 s real / 2629.19 s user / 8.68 s sys; RSS 817,938,432 B |

`corpus ref` -> `0ff3eab7…`; `corpus range chr20.fna 1000000 65536` ->
`59fc5d2bed8d5c984e62420c821fbe94553ba68fcd8cd158db6ac06247b439eb`; `corpus range` rejects
the bam-fastq member (`range extraction not supported for this recipe`) and ONTZ members
(`range extraction not supported for ONTZ members`), exit 1.

### Per-file baselines on the same files (re-measured)

| Codec | Size (B) | SHA-256 | Time / RSS | Notes |
|---|---:|---|---|---|
| **BAMZ v5** (`--codec bam2 --ref chr20.fna --threads 4`) | **92,390,658** | `8cdbe9d2…` | 198.28 s real / 605.23 s user / 1.93 s sys, RSS 1,518,698,496 B | 12 blocks, payload_bytes 92,389,842, block_size 33,554,432 |
| **xz -9e -T4** on `tumor.fastq` | **127,607,952** | `587ed5a4…` | 198.68 s real / 376.88 s user / 1.96 s sys, RSS 2,546,139,136 B | strongest FASTQ baseline; `xz -dc` SHA `516dd4e9…` |
| ontzip FQZ5/cons 24M (`--codec fastq-cons --block-size 24M`) | 164,320,263 | `36cdd3dc…` | 64.43 s real / 34.13 s user, RSS 356,958,208 B | 20 blocks (19 FQZ3 + 1 FQZ1) |
| FQZ10 (`--codec fastq-nn`) | FAIL | — | 0.08 s | `CodecError.Invalid { reason: fastq-nn header }` (tab-tag headers) |

| Pair | Pair sum (B) | Joint (B) | Joint % | Saving |
|---|---:|---:|---:|---:|
| BAMZ v5 + xz -9e -T4 (strongest) | 219,998,610 | 107,161,847 | **48.71%** | **51.29%** |
| BAMZ v5 + ontzip FQZ5/cons 24M | 256,710,921 | 107,161,847 | **41.74%** | **58.26%** |

Joint = 3.8713 bits per FASTQ base; 11.55% of combined raw (927,732,029 B). The FASTQ
member adds 105 B over the 2-member BAM+ref archive (S3 measured 107,161,742 B; joint
metadata comp 38,189 vs 38,084 B). The archive is byte-identical to the S3 prototype
(`aded78c0…`). Content-level estimate excluding the 65.5 MB reference (~92,428,943 B) is an
S3 projection, not a measured archive.

### 714 B BAMZ v5 discrepancy vs Wave 6B (explained)

Wave 6B's **92,389,944 B** is the C driver's **B4 container**: 6 B header (`B4` + u32
nblocks) + 12 x 8 B block table = **102 B** framing + 92,389,842 B payloads. The CLI's
**92,390,658 B** is an **ONTZ container** around the same payloads: 16 B file header + 12 x
40 B OBLK block headers + footer (32 B + 12 x 24 B index entries = 320 B) = **816 B** framing
+ 92,389,842 B payloads. 816 - 102 = **714 B**; `info` reports payload_bytes 92,389,842 and
the same 12 block sizes. No data difference.

### Old-reader behavior on the new archive

Pre-change binary `build/ontzip-base` (main `ca259e0`, 11,482,232 B sha256 `41e595da…`):
`corpus info` exit 0 (`member[2] tumor.fastq kind=? content=0 recipe=4 ...`), `corpus list`
exit 0, `corpus extract tumor.fastq` exit 1 `corpus: unsupported: unknown outer recipe`
(0-byte output created), `corpus range tumor.fastq` exit 1 `corpus: unsupported: range
extraction not supported for this recipe`, `corpus verify --threads 4` exit 1 with
`OK chr20.fna`, `OK demo_tumor.bam`, `FAIL tumor.fastq: unknown outer recipe`,
`verify: FAIL (1 of 3 members)` (1050.91 s real, RSS 844,578,816 B). No crash; existing
members remain extractable.

### Gates (Wave 7A)

Baseline on unmodified `ca259e0`: `blood check` ok, `blood lint` 0 findings, `blood test
--timeout 120` 272/272, `selftest` 34/34, legacy conformance 49/49; `build/ontzip-base`
11,482,232 B sha256 `41e595da…`. Post-change: `blood check` ok, `blood lint` 0 findings,
`blood test --timeout 120` **274/274** (272 + 2 new corpus tests), `blood build -o
build/ontzip` ok -> **11,515,395 B** sha256
`1378263de00283cb75114c6390e33a2e6be68d2e27f89ccf34cdaa9b61d8f251`, `./build/ontzip
selftest` **34/34**, `make linux` ok -> `build/ontzip-linux` **11,572,696 B** static x86-64
ELF sha256 `019cbbab3e05395d48b6ff1a123cd13790ae339fbf5daa3e1d5b33c9d9d5cb6a` (runtime on
x86-64 Linux unverified locally), legacy conformance **49/49** (15 legacy, 34 current;
`docs/conformance/legacy_fixtures.{json,md}` refreshed). Full evidence:
`experiments/ontc-joint/RESULTS.md`; details: `docs/PLATFORM.md` §23, `docs/EXPERIMENTS.md`
Wave 7A.

## Wave 7C — ONTC cross-member CRAM recipe (CRR1) (2026-12-30)

Base `origin/main` `13f6794` (Wave 6 H2d final verification on `f4d7613` + Wave 7A ONTC joint
FASTQ+BAM recipe BFQ1), Blood 0.0.26, samtools 1.25 / htslib 1.25 / htscodecs 1.6.7 /
libdeflate 1.27. Integration of the Wave 7B prototype (`CRR1`) with independent verification.
Wave 7A already uses ONTC member kind `6` / outer recipe `4` (`bam-fastq`, `BFQ1`); the CRAM
recipe is assigned append-only **kind 7** (`KIND_RECIPE_CRAM`, `kind_name(7) = "cram-recipe"`)
and **outer recipe 5** (`RECIPE_CRAM`). ONTC stays v1; ONTZ payload magics unchanged.

### Inputs and recipe

| Item | Size (B) | SHA-256 |
|---|---:|---|
| `corpora/wave4/corpus/demo_tumor.v31.cram` | 110,193,369 | `176fc846b7b34a0101a8b75fa7811e2b2656cd8ae36fccbadeff0d1896a5e7ce` |
| `corpora/wave2/demo_tumor.bam` (BGZF; member 5) | 207,601,904 | `3d11695b9c7b6110fafeec787c983dc30e62bc02eabfebc86b8280167c3cc485` |
| `corpora/wave2/chr20.fna` (ref) | 65,518,244 | `0ff3eab72be69fad01973c2261b965e1e4bd6bc49b77bb858d603ffbe11456d7` |
| `CRR1` recipe (stored in member 15 metadata) | 465,311 | — (0.422% of CRAM; 43,863 B zstd -19 alone, 0.0398%) |

Recipe layout: leading u32 LE BAM member index + `CRR1`, 26-byte CRAM file definition,
container 0 (SAM header container) verbatim, container count, per data container `nrec` + raw
compression-header/slice-header/core block bytes + per-external-block `cid` + 1-byte kind
(0 raw, 1 libdeflate gzip level 1, 2 libdeflate gzip level 6, 3 htscodecs rANS Nx16 + order
byte), EOF container bytes. `demo_tumor` has 57 data containers, 3,063 external blocks
(1,038 raw, 923 gzip, 1,102 rANS), 3,236 CRAM blocks total; all reproduce byte-exactly with
vendored htscodecs 1.6.7 (`third_party/htscodecs/`, BSD/Public Domain) and libdeflate 1.27.

### Full 16-member ONTC archive

Command (run from the main checkout so `corpora/` and `models/` resolve):

```
/usr/bin/time -l build/ontzip corpus create \
  experiments/ontc-cram-recipe/manifest.tsv /tmp/wave7c/full.ontc --threads 12
```

| Item | Value |
|---|---|
| Archive | **1,610,350,362 B** sha256 `0591251f3e9d0b089cab539715b674613eb9bc3eed16a6cc5cd07431c99d8292` |
| ONTC v2 baseline (`experiments/ontc-v2`) | 1,724,511,114 B sha256 `678a5f92…` |
| Delta | **-114,160,752 B (-6.620%)**; recipe-attributable **-110,500,616 B (-6.408%)** |
| vs raw 2,600,545,666 B | -990,195,304 B (-38.076%) |
| vs tar+zstd -19 2,342,583,675 B | -732,233,313 B (-31.258%) |
| vs per-file ONTZ content-level 2,005,926,535 B | -395,576,173 B (-19.720%) |
| vs per-file byte-exact ONTZ 2,436,673,752 B | -826,323,390 B (-33.912%) |
| vs previous archive 1,774,225,934 B | -163,875,572 B (-9.236%) |
| Members / chunks / blocks | 16 / 3 refs / 213,977 chunks / 288 blocks |
| Unique / referenced / dedup | 2,415,312,232 / 2,509,860,752 / 94,548,520 B |
| Blocks | raw 1,482,407,462 B + zstd 932,904,770 -> 121,971,291 B; blocks_comp 1,604,378,753 B |
| Metadata | raw 8,841,495 B / comp 5,971,513 B (3.71 permille of file) |
| Member 15 log | `corpora/wave4/corpus/demo_tumor.v31.cram kind=7 recipe=5 codec= raw=110193369 content=0 chunks=0 recipe_bytes=465311` |
| Create | 936.07 s real / 3,105.48 s user / 15.11 s sys, max RSS 4,151,738,368 B (peak footprint 3,607,531,720 B), instructions retired 38.30e12, host load ~2–9 |

Size decomposition vs ONTC v2 (1,724,511,114 → 1,610,350,362 = -114,160,752 B):

| Component | Bytes | Evidence |
|---|---:|---|
| CRAM raw chunks removed | -110,193,369 | member 15 raw/logical size (10,318 chunks) |
| Recipe + chunk-table/ids/metadata delta | -307,247 | metadata comp 6,278,760 → 5,971,513; raw 8,761,857 → 8,841,495 (+465,311 recipe, -342,528 chunk table, -42,816 member chunk ids, -336 block table, +7 needed_contigs) |
| **Recipe-attributable subtotal** | **-110,500,616 (-6.408%)** | sum of the two rows |
| Base-codec container gains already on base | -3,574,988 | demo.bam -876,163; demo_normal.bam -496,638; demo_tumor.bam -1,149,705; giab VCF -431,534; zymo -620,948 (create log vs ONTC v2 member table) |
| Block-compression residual from changed container bytes | -85,148 | block stored delta -113,853,505 = -110,193,369 - 3,574,988 - 85,148 |
| **Total measured vs ONTC v2** | **-114,160,752 (-6.620%)** | archive sizes |

The base-codec gains and residual are a decomposition of the measured archive delta using
per-member content sizes and block totals (no separate control create with the CRAM forced raw
was run; residual bounded at 85 KB). The recipe-attributable subtotal is measured directly.
The archive is 1 B smaller than the Wave 7B prototype (1,610,350,363 B `fb40cc2f…`) only
because metadata member kind/recipe bytes changed (`meta_comp` 5,971,513 vs 5,971,514 B);
content, chunk table, block bytes and member SHAs are identical.

### Round-trip verification (independent extraction)

```
/usr/bin/time -l build/ontzip corpus verify /tmp/wave7c/full.ontc --threads 12
/usr/bin/time -l build/ontzip corpus extract /tmp/wave7c/full.ontc \
  corpora/wave4/corpus/demo_tumor.v31.cram /tmp/wave7c/extracted.cram --threads 12
```

| Artifact | Size (B) | SHA-256 | Time / max RSS (host load) |
|---|---:|---|---|
| `corpus verify --threads 12` | 16/16 OK | all match ONTC v2 originals; CRAM `176fc846…` | 2392.17 s real / 18,798.10 s user / 39.99 s sys; RSS 3,158,540,288 B (peak footprint 3,062,483,896 B), load ~6–19 |
| Extracted `demo_tumor.v31.cram` (rebuilt via CRR1) | 110,193,369 | `176fc846b7b34a0101a8b75fa7811e2b2656cd8ae36fccbadeff0d1896a5e7ce` | 689.82 s real / 6,978.93 s user / 24.40 s sys; RSS 1,056,374,784 B (peak footprint 986,711,432 B) |
| Extracted non-CRAM member (`tb_nc000962.3.fasta`, old-reader check) | 4,474,618 | `a7ac0cce…` | — |

### Create/verify cost vs ONTC v2 baseline and Wave 7B prototype

| Run | Real (s) | User (s) | Sys (s) | Max RSS (B) | Peak footprint (B) | Load | Instructions |
|---|---:|---:|---:|---:|---:|---|---:|
| ONTC v2 baseline create | 2473.34 | 4146.23 | 20.91 | 4,546,494,464 | — | 71.84→34.87 | — |
| ONTC v2 baseline create repeat | 1348.88 | 3732.28 | 18.61 | 4,041,867,264 | — | 3.74→6.09 | — |
| Wave 7B prototype create | 2509.75 | 4213.23 | 47.06 | 3,236,446,208 | 4,159,197,792 | 38.6→40.7 | 38.59e12 |
| **Wave 7C create** | **936.07** | **3105.48** | **15.11** | **4,151,738,368** | **3,607,531,720** | **~2–9** | **38.30e12** |
| ONTC v2 baseline verify | 2835.17 | 10,693.68 | 49.29 | 2,144,059,392 | — | 63→21 | — |
| Wave 7B prototype verify | 3395.53 | 17,152.87 | 118.57 | 2,393,849,856 | 2,841,332,472 | 21→156 | 57.49e12 |
| **Wave 7C verify** | **2392.17** | **18,798.10** | **39.99** | **3,158,540,288** | **3,062,483,896** | **~6–19** | **57.28e12** |

Work performed is essentially identical between Wave 7B and Wave 7C (instructions retired
differ by 0.7% create / 0.4% verify); wall/user/RSS differences reflect host load and memory
pressure. Verify costs +75.8% user CPU vs the ONTC v2 baseline (extra cost dominated by
re-decoding the `demo_tumor` BAM2 container 92,390,658 B -> 382,070,490 B raw BAM during CRAM
extraction, plus the ~7 s C rebuild); wall was 15.6% lower than the loaded baseline run and
29.5% lower than the Wave 7B run at lower host load. Extraction writes temp files in `/tmp`
(removed by `defer`): BAM2 container ~92 MB, decoded raw BAM 382 MB, reference 65 MB, rebuilt
CRAM 110 MB; peak temp ~650 MB.

### Generalization and failure modes

| Case | Input | Result |
|---|---|---|
| Tiny fixture (`tests/fixtures/cram/sample_default.cram`) | 1,666 B CRAM + 664 B BAM + 1,538 B ref | archive 3,150 B vs old-base 3,414 B; recipe 1,390 B; verify OK 3/3; extract byte-exact (tested in `tests/corpus_tests.blood`) |
| `demo_normal` CRAM (`samtools view -C -T chr20.fna --output-fmt-option version=3.1 --output-fmt-option use_tok=0`) | 48,205,550 B (`fa776e5f…`) | recipe 130,033 B (0.270% of CRAM); archive 57,345,971 B; member kind=7 recipe=5; verify OK 3/3; extract byte-exact `fa776e5f…` |
| `demo_normal` default samtools 1.25 encoding (tok3 method 8) | 48,205,532 B (`7ba8e6e4…`) | `recipe_extract_file` returns -1 (unsupported method 8) → raw fallback kind=0; extract byte-exact |
| Multi-contig `demo.cram` (`samtools view -C -T demo.fasta --output-fmt-option version=3.1`, from `demo.bam`) | 53,936,597 B (`674687c5…`) | recipe extract 138,518 B; rebuild fails container 14 (`got=3244987 want=3063925`) → raw fallback kind=0; archive 139,685,115 B; verify OK 3/3; extract byte-exact `674687c5…` |
| CRAM before BAM / truncated CRAM / mutated reference | test fixtures | encode-time verification falls back to raw kind=0; extract byte-exact (tests) |

Encoder dependency: only raw/gzip(1,6)/rANS Nx16 external methods are supported; other
encoder versions/settings or block methods (tok3/arith/bzip2/lzma/rANS 4x8), non-SAM-identical
BAMs, or cross-contig multi-ref slices cause encode-time verification to store raw. Vendored
htscodecs `config.h` is empty (x86-64 scalar 32x16 rANS, arm64 NEON; Wave 7B verified both
produce identical bytes on all 1,102 demo_tumor rANS blocks).

### Old-reader behavior

Pre-change `build/ontzip-base` built from `f4d7613` (11,515,400 B sha256 `61fd8238…`): on the
full new archive `corpus info` exit 0 (`member[15] … kind=? content=0 recipe=5 raw=110193369
content_bytes=0 logical=110193369 chunks=0 sha256=176fc846… ref=chr20.fna needed=chr20`),
`corpus list` exit 0, `corpus extract … demo_tumor.v31.cram` exit 1 `corpus: unsupported:
unknown outer recipe` (0-byte output file created, no crash), `corpus range` exit 1 `range
extraction not supported for this recipe`; extracting another member succeeds
(`a7ac0cce…`). On the tiny new archive: `corpus info` prints `kind=? recipe=5`; `corpus
extract` exit 1 `unknown outer recipe`; `corpus verify` prints OK for members 0 and 1,
`FAIL …: unknown outer recipe`, `verify: FAIL (1 of 3 members)` (exit 1), no crash. New binary
on old archive (old-base stored CRAM raw kind=0): info/verify (OK 3/3)/extract (SHA matches)
all succeed.

### Gates (Wave 7C)

`blood check` ok; `blood lint` 0 findings (1 advice: `swappable_str_params` on
`ontzip.cram.recipe_rebuild_file`; exit 0); `blood test --timeout 120` **276/276** (274 + 2
new corpus tests, with the hardlink corpora workaround); `blood build -o build/ontzip` ->
**11,583,107 B** sha256
`3eba740b858c6059a86bc1bf144b1445aade37abe5a75d6f9e900a5a4146e891`; `./build/ontzip selftest`
**34/34**; `make linux` -> `build/ontzip-linux` **11,681,008 B** static x86-64 ELF sha256
`d3791f60cca0fcb27c5a9e262930b00276ae1d2c99b89b84c618018ca4312647` (runtime on x86-64 Linux
unverified locally); legacy conformance **49/49** (15 legacy, 34 current;
`docs/conformance/legacy_fixtures.{json,md}` refreshed for `3eba740b…`). Full conformance
matrix and red-team suites were re-run fresh in H2e on `8494d77e…` (125 entries / 64
experiments / 25 corpora, 0 failures, 0 probe failures, 14 skipped, 34/34 key-size checks
match; red-team 0 serious; see `docs/REDTEAM_WAVE4.md` §13.8). Wave 7C archive re-reproduced
byte-identically in H2e: 1,610,350,362 B `0591251f…`; Wave 7A joint archive 107,161,847 B
`aded78c0…`; ONTC v2 1,724,511,114 B `678a5f92…` is the historical `718cb91` baseline.
Full evidence: `experiments/ontc-cram-recipe/RESULTS.md`; details:
`docs/PLATFORM.md` §24, `docs/COMPATIBILITY.md` ONTC section, `docs/EXPERIMENTS.md` Wave 7C.

## Wave 8A — FST2 fast signal tier (2026-12-30)

Base main `428fc7e` (Wave 7C + Blood v0.0.28), Blood 0.0.28. Integrates the S13
`frontier-hardware` prototype `fasttier2.c` into `src/signal/fst2.blood` as an append-only
signal block payload magic `FST2` v1 under codec ID 1 (`--codec signal-fst2`,
`--signal-mode fst2`; POD5 via `--codec pod5 --signal-mode fst2`). No existing payload magic,
codec ID, or default was changed; `--codec auto` still selects `signal-fast`/SFSH on ONTR and
`pod5`/SCM3 on POD5.

### Gates (Wave 8A)

`blood check` ok; `blood lint` 0 findings (1 pre-existing advice:
`swappable_str_params` on `src/cram/cram.blood:113`); `blood test --timeout 120` **284/284**
(276 + 8 new tests in `tests/signal_fst2_tests.blood`); `blood build -o build/ontzip` ->
**11,383,475 B** sha256
`8c7254d9639581c55a0bde2da686afaf44cef613e97cb6c9c918a5e7fb49d78e`; `./build/ontzip selftest`
**34/34**; `make linux` -> `build/ontzip-linux` **11,733,216 B** static x86-64 ELF sha256
`6d23e19ee916171b90a4abb2c79726922a933b08ff4e21f3f66d4eef568a470b` (runtime on x86-64 Linux
not run locally); legacy conformance **49/49** (15 legacy, 34 current;
`docs/conformance/legacy_fixtures.{json,md}` refreshed for `8c7254d9…`).

### Format and tests

`FST2` v1 block: 32-byte header (`FST2`, version 1, flags bit0 has_header, chunk_log2=16,
u32 raw_len, u32 n_reads, u64 total_samples, u32 n_chunks, u32 reserved) + 16-byte ONTR header
slot + per-read 54-byte ONTR metadata + per-read 6-byte stats (`mean` i32, `stdq` u16) + 24×144
u16 frequency table (6,912 B) + 22-byte chunk descriptors (`x0 u16, n u32, state u32, rlen
u32, elen u32, reserved u32`) + chunk streams. Predictor: integer EWMA with hard step reset
`T=40`; 24 contexts = `prev_abs` bucket 4 × level bucket 6 relative to per-read mean/std;
144-symbol grouped alphabet (exact |ri| ≤ 3, power-of-two buckets to 2044, escape 143 + 32
raw bits); static per-block 13-bit rANS (`TOT=8192`, `RANS_L=8388608`) with exact
largest-remainder normalization; 64K-sample independent chunks; 4-way interleaved decode
(`decode_chunk4`) with scalar tail. The 8 tests cover full ONTR round-trip, headerless
blocks, ONTR-readid headerless blocks, edge residuals (32767/-32768/zeros), determinism,
container round-trip with chunk independence via `decode_container_parallel`, corrupt/empty
rejection, and truncation.

### Sizes (deterministic; 8M default blocks)

| Dataset | Input bytes | Reads / samples | Blocks | FST2 bytes | bits/sample | vs SCM3 8M | vs SFSH 8M | vs SF v3 | vs VBZ |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|
| `plasmid_subset.ontr` | 292,207,140 | 52 / 146,102,158 | 20 | **116,636,621** | 6.3866 | +0.943% (115,546,883) | -2.525% (119,658,273) | — | — |
| `signal_subset.ontr` | 138,208,120 | 242 / 69,097,518 | 16 | **56,578,012** | 6.5505 | +0.480% (56,307,718; 64M 56,092,001 +0.866%) | -1.372% (57,364,988) | +1.631% (55,669,815) | -5.437% (59,830,803) |
| `plasmid_556.pod5` | 556,222,416 | 208 / 654,130,945 | 91 | **516,167,464** | 6.3127 | +0.869% (511,722,541) | -2.592% (529,901,363) | +3.487% (498,773,529) | -6.829% (553,997,927) |
| `chrom_acc_576.pod5` | 245,311,232 | 966 / 282,753,070 | 73 | **231,325,124** | 6.5449 | +0.500% (230,175,242) | -1.405% (234,621,882) | +2.017% (226,750,552) | -5.497% (244,780,185) |
| `fast5_all.ontr` (scratch) | 15,305,922 | 214 / 7,647,175 | 2 | **5,913,096** | 6.1859 | — | — | — | — |
| `fast5_x8.ontr` (scratch) | 122,447,264 | 1,712 / 61,177,400 | 15 | **47,298,835** | 6.1851 | — | — | — | — |

The SF v3 (498,773,529 / 55,669,815 / 226,750,552 B), VBZ (553,997,927 / 59,830,803 /
244,780,185 B) and SFSH/SF baselines are the documented same-file values in `docs/RESULTS.md`
and `README.md`; they were not re-measured for Wave 8A (SF v3 plasmid v3 takes ~48 min encode
and ~48 min decode at 8T). FST2 is 3.49% larger than SF v3 on `plasmid_556.pod5`, 1.63% on
`signal_subset.ontr`, and 2.02% on `chrom_acc_576.pod5`; it is 5.44–6.83% below VBZ and
1.37–2.59% below SFSH 8M. `fast5_all.ontr`/`fast5_x8.ontr` were rebuilt in `/tmp` from
`corpora/wave4/corpus/fast5_pass_far58230_5533.fast5` with zeroed 54-byte ONTR metadata and
deleted after measurement; the S13 prototype reproduced 5,915,489 B and 47,323,828 B on the
same files.

**Block-size sweep (`plasmid_subset.ontr`, SCM3 8M baseline 115,546,883 B):**

| Requested | Blocks | FST2 bytes | vs SCM3 8M |
|---:|---:|---:|---:|
| 1M | 52 | 116,011,904 | +0.402% |
| 2M | 40 | 116,143,919 | +0.517% |
| 4M | 28 | 116,343,907 | +0.690% |
| 8M (default) | 20 | 116,636,621 | +0.943% |
| 16M | 14 | 116,883,116 | +1.156% |
| 64M | 5 | 117,641,209 | +1.813% |

ONTZ raises the ONTR header `block_size` to `max(requested, largest read)` = 35,159,266 B for
`plasmid_subset.ontr` (largest read), while blocks still stop at record boundaries based on
the requested size; smaller requested blocks specialize the per-block 6,912 B tables to fewer
reads and improve ratio. `signal_subset.ontr` at 1M: 90 blocks, 57,019,338 B, `verify` 90/90
OK, decoded SHA-256 matches the corpus.

### Speed and RSS (shared host, load 13.6–30.7 during the final runs)

`./build/ontzip bench` reports raw input bytes / wall seconds / 1e6; for POD5 the `input_bytes`
is the 556,222,416 B / 245,311,232 B POD5 file (not the 1.308 GB / 565 MB of raw int16
samples), so POD5 MB/s are not directly comparable to ONTR raw-signal MB/s. Each row is one
`bench` run; `single_thread` is 1T, `multi_thread` is the `--threads` value.

| Dataset | Codec (8M) | Threads | Enc MB/s | Dec MB/s | Peak RSS MB | Load before |
|---|---|---:|---:|---:|---:|---:|
| `plasmid_subset.ontr` | FST2 | 1 | 123.6 | 170.8 | — | 16.73 |
| `plasmid_subset.ontr` | FST2 | 4 | 113.9 | 360.5 | 269.5 | 15.95 |
| `plasmid_subset.ontr` | FST2 | 8 | 123.1 | 499.9 | 338.1 | 16.73 |
| `plasmid_subset.ontr` | FST2 | 12 | 116.8 | 522.1 | 332.5 | 15.37 |
| `plasmid_subset.ontr` | SCM3 | 8 (1T) | 18.7 (19.7) | 698.9 (168.0) | 390.2 | 14.70 |
| `plasmid_subset.ontr` | SFSH | 8 (1T) | 127.2 (153.9) | 1264.8 (370.9) | 339.6 | 26.90 |
| `signal_subset.ontr` | FST2 | 1 | 69.8 | 88.7 | — | 26.83 |
| `signal_subset.ontr` | FST2 | 4 | 114.2 | 269.6 | 157.4 | 26.44 |
| `signal_subset.ontr` | FST2 | 8 | 125.0 | 462.5 | 194.3 | 26.83 |
| `signal_subset.ontr` | FST2 | 12 | 128.0 | 452.3 | 194.7 | 27.85 |
| `signal_subset.ontr` | SCM3 | 8 (1T) | 22.8 (11.5) | 914.8 (153.9) | 275.6 | 30.67 |
| `signal_subset.ontr` | SFSH | 8 (1T) | 294.4 (151.5) | 1283.6 (324.2) | 195.0 | 28.21 |
| `plasmid_556.pod5` | FST2 | 1 | 22.7 | 27.8 | — | 28.21 |
| `plasmid_556.pod5` | FST2 | 4 | 53.0 | 83.6 | 932.1 | 25.17 |
| `plasmid_556.pod5` | FST2 | 8 | 43.1 | 82.0 | 931.3 | 28.21 |
| `plasmid_556.pod5` | SCM3 | 8 (1T) | 20.4 (7.5) | 206.2 (77.7) | 1097.8 | 27.87 |
| `plasmid_556.pod5` | SFSH | 8 (1T) | 76.9 (61.1) | 201.7 (127.7) | 982.9 | 20.00 |
| `chrom_acc_576.pod5` | FST2 | 8 (1T) | 61.0 (29.6) | 102.1 (42.9) | 321.7 | 17.23 |
| `chrom_acc_576.pod5` | FST2 | 4 | 74.1 | 128.8 | 321.6 | 15.62 |
| `chrom_acc_576.pod5` | SCM3 | 8 (1T) | 16.0 (8.2) | 130.6 (68.2) | 533.0 | 13.77 |
| `chrom_acc_576.pod5` | SFSH | 8 (1T) | 72.5 (40.6) | 159.0 (92.5) | 318.6 | 13.60 |

All `round_trip: OK (XXH64 + length)`. Earlier lower-load spot checks: at load 1.58, FST2 8T
`plasmid_subset.ontr` bench was enc 136.9 / dec 539.5 MB/s, RSS 324.9 MB, vs SCM3 8T
33.0 / 738.3 MB/s and SFSH 8T 209.1 / 1727.0 MB/s. The host is shared with other crew
workloads; timings moved by up to ~1.5× across the run window, sizes never changed.

**Speed verdict at Wave 8A (superseded by Wave 8A2 below).** In the Wave 8A Blood port FST2
encode is 4.7–6.6× faster than SCM3 on ONTR (123.1 vs 18.7 MB/s plasmid; 125.0 vs 22.8 MB/s
signal_subset) and 2.1–3.8× faster than SCM3 on POD5; FST2 encode on POD5 is also slower than
SFSH (43.1 vs 76.9; 61.0 vs 72.5). The Wave 8A Blood decode was slower than both SCM3 and SFSH
(plasmid 499.9 vs 698.9 / 1264.8 MB/s; signal_subset 462.5 vs 914.8 / 1283.6; POD5 plasmid
82.0 vs 206.2 / 201.7; chrom 102.1 vs 130.6 / 159.0) and did not reach the S13 prototype's
1 GB/s-class decode (prototype `tools/fasttier2`: `plasmid_subset.ontr` 116,223,343 B, 32
blocks, 6.3639 b/s, enc 193.9 / dec 1030.2 MB/s, RSS 479.6 MB; `fast5_all` 5,915,489 B, enc
148.7 / dec 816.1 MB/s; `fast5_x8` 47,323,828 B, enc 187.9 MB/s; decoded SHAs matched:
plasmid `1fb964ab…`, fast5_all `eb9c5714…`; integrated Wave 8A was ~0.63× prototype encode and
~0.49× prototype decode at load 16.7). **Wave 8A2 replaces the Blood scalar decode with the C
kernel `src/ffi/fst2_kernel.c`: `bench` 8T dec is now 1291.9 MB/s plasmid / 1467.7 MB/s
signal_subset at load 3.1–4.3 (12T 1320.7 / 1459.5; 1T 392.1 / 243.5), i.e. 1.1–1.2× the S13
prototype's 8T/12T plasmid numbers and above the 1 GB/s-class target; POD5 8T is 249.9 /
215.8 MB/s.** FST2 remains slower than SFSH 8T decode (1998.4 plasmid / 2673.1 signal /
335.7 plasmid_556 / 364.9 chrom in the same window) and 0.48–0.94% larger than SCM3 8M
(SCM3 8T also beats FST2 on signal 1808.0 vs 1467.7 and chrom 247.6 vs 215.8), so `--codec
auto` stays unchanged (`signal-fast`/SFSH on ONTR, `pod5`/SCM3 on POD5). Full Wave 8A2 tables
and caveats are below.

**Prototype vs integrated sizes.** `plasmid_subset.ontr`: prototype 116,223,343 B (32 blocks)
vs integrated 116,636,621 B (20 blocks) = +413,278 B (+0.356%). The gap is block
partitioning: the prototype splits into 32 blocks; ONTZ record-aligned blocks with the 8M
request yield 20 blocks (and the 1M request, 52 blocks, gives 116,011,904 B, smaller than the
prototype). `fast5_all.ontr`: prototype 5,915,489 vs integrated 5,913,096 B (-2,393 B);
`fast5_x8.ontr`: prototype 47,323,828 vs integrated 47,298,835 B (-24,993 B); both use 2/15
blocks in both implementations, and the residual difference comes from block boundaries and
framing (16-byte ONTR header slot per block + ONTZ container header/footer/checksums vs the
prototype's single 12-byte global header); a single-block 100-read slice `f5_100.ontr`
(7,418,060 B) was 2,881,903 B integrated vs 2,883,127 B prototype (-1,224 B); the exact byte
decomposition of these small deltas was not performed.

### Old-reader behavior and A/B byte-identity

Old binary the pre-Wave-8A `build/ontzip` (pre-Wave-8A base, 11,333,923 B sha256
`8494d77e…`):

- `signal_subset.ontr` FST2 1M archive (90 blocks, 57,019,338 B): `dec` exit 1 `ontzip: codec
  error: CodecError.BadMagic` (no output file); `verify` exit 1 `blocks: 90 ok: 0 failed: 90
  raw_bytes: 138195036 ok: false elapsed_ms: 8 first_error: bad_magic`; `info` exit 0 and lists
  `magic=FST2 ver=1 access=unknown`.
- Tiny POD5 FST2 archive (`tests/fixtures/pod5/tiny_vbz.pod5`, 2 blocks, 22,454 B): `dec`
  exit 1 `CodecError.BadMagic` (no output file); `verify` exit 1 `blocks: 2 ok: 1 failed: 1
  raw_bytes: 15046 ok: false elapsed_ms: 0 first_error: bad_magic` (block 0 `P5MD` decodes,
  block 1 `P5SG` carries the FST2 payload); `info` exit 0 lists `P5MD=1 P5SG=1` with
  `access=unknown`. New binary decodes it byte-exact (SHA-256
  `51fed1a07e6999d9b88dca01810ef1e25ba91e2cec0a565c6694cfef28aba1f3` matches the input).
- Existing codec outputs are byte-identical old vs new: on `signal_subset.ontr`, signal-fast
  8M 56,818,260 B sha256 `1b15aad0…`; signal-speed 8M 57,364,988 B `b91e77ce…`; signal-scm3
  64M 56,092,001 B `f41372f4…`; auto 8M 56,818,260 B `11f92265…`; `tiny_vbz.pod5` pod5
  default `f3384eca…` and pod5 scm3 1M `8f9edd4e…`. `enc --codec signal-fst2` on a POD5 file
  exits 2 `POD5 input requires --codec pod5 (or auto)` (same as `signal-scm3`/`signal-speed`);
  `bench --codec signal-fst2` on POD5 works, and `enc --codec pod5 --signal-mode fst2` is the
  supported POD5 encode path.

## Wave 8D — ONTC v3 headroom pass: block compressor choice, metadata compaction, SV-VCF4 routing (2026-12-31)

Base `origin/main` `b97b2d1` (Wave 8A FST2 on `c1a2d3e`, Blood v0.0.28), worktree `wave8d`, manifest
`experiments/ontc-v3/manifest.tsv` (same 16 members/3 refs as Wave 7C; the two HG002 SV VCFs
routed as `ontz+recipe` + codec `vcf` instead of `best`). ONTZ payload formats unchanged; ONTC
archive version 2 written (header byte 4 = 2, byte 6 = metadata codec). v1 archives remain
readable; pre-Wave-8D readers fail cleanly (`corpus: invalid: bad version`, exit 1, no output
file). Baseline for all deltas: the recreated Wave 7C archive on the same tree/manifest
(1,610,350,362 B, matching the documented Wave 7C size; baseline scratch was in `/tmp`, which
the OS wiped during a device outage mid-wave, so baseline per-block benchmark attribution below
is the recorded measurement from that run).

### Full 16-member ONTC archive

Command: `build/ontzip corpus create experiments/ontc-v3/manifest.tsv v3.ontc --threads 12`
(12 threads; host shared with other worktrees, load ~30–60).

| Item | Wave 7C baseline | Wave 8D | Delta |
|---|---:|---:|---:|
| Archive size | 1,610,350,362 B (`0591251f…`, documented 7C; recreated copy same size) | **1,590,048,095 B** sha256 `6a539e66387a4a997f2a1896f42ceba4e0b8f3083c9b267e4e72920b682fdc19` | **-20,302,267 B (-1.261%)** |
| Metadata raw / comp | 8,841,495 / 5,971,513 B (zstd) | **1,958,981 / 533,419 B** (LZMA, meta_codec 1) | -6,882,514 / **-5,438,094 B** |
| Blocks stored | 1,604,378,753 B (177 raw 1,482,407,462 + 111 zstd 932,904,770 → 121,971,291) | **1,589,514,580 B** (182 raw 1,523,587,701 + 2 zstd 16,792,375 → 12,436,550 + 28 LZMA 235,054,547 → 53,490,329) | **-14,864,173 B** |
| Members / refs / chunks / blocks | 16 / 3 / 213,977 / 288 | 16 / 3 / **174,536** / **212** | -39,441 chunks / -76 blocks |
| Unique / referenced / dedup | 2,415,312,232 / 2,509,860,752 / 94,548,520 B | 1,775,434,623 / 1,840,199,062 / 64,764,439 B | -639,877,609 / -669,661,690 / -29,784,081 B |
| chunk_refs | — | 182,844 | — |
| Create | 1,137.7 s at load ~1–5 | 3,373.94 s real / 4,699.86 s user / 37.22 s sys, max RSS 4,083,040,256 B, peak footprint 4,301,050,584 B at load ~30–60 | contended; not comparable |
| Verify (`--threads 12`) | 2,392.17 s real / 18,798.10 s user / 39.99 s sys, RSS 3,158,540,288 B (Wave 7C, load ~6–19) | **OK 16/16**, 2,403.17 s real / 18,294.81 s user / 66.11 s sys, max RSS 3,329,671,168 B, peak footprint 3,272,002,752 B | +0.5% wall, -2.7% user, +5.4% RSS |

Size decomposition (measured): metadata **-5,438,094 B**; blocks **-14,864,173 B** = LZMA
block choice **-1,868,681 B** + SV-VCF4 routing **-17,593,823 B** + block-stream residual
**+4,598,331 B** (loss of 29,784,081 B chunk dedup between the two SV VCFs when they switch
from raw-VCF chunks to ONTZ containers; incompressible FASTA blocks stored raw/zstd; block
boundary shifts).

### Item 1 — per-block compressor choice

Final archive's 30 compressed blocks (raw 251,846,922 B, stored 65,926,879 B = 28 LZMA
53,490,329 + 2 zstd 12,436,550). Each candidate run on the same 30 blocks
(`experiments/ontc-v3/scripts/bench_blocks.py`, 4 workers; totals are sums of compressed
sizes; all candidates except PPMd round-tripped `ok=True`; PPMd was encode-only via external
`7zz` with 7z container overhead):

| Codec | Total (B) | vs stored (B) | Encode (s) | Decode (s) |
|---|---:|---:|---:|---:|
| **stored (per-block min zstd-19/LZMA)** | **65,926,879** | 0 | — | — |
| brotli11 | 64,484,867 | **-1,442,012** | 700.88 | 2.05 |
| xz9e | 66,018,940 | +92,061 | 217.59 | 2.21 |
| sdk_lzma (LZMA1 alone, same params as `BLOCK_LZMA`) | 66,032,108 | +105,229 | 241.53 | 2.86 |
| lzip9 | 66,138,890 | +212,011 | 277.36 | 5.77 |
| zstd19 | 67,795,619 | +1,868,740 | 217.62 | 0.93 |
| zstd22 | 67,892,121 | +1,965,242 | 232.19 | 0.98 |
| ppmd16 | 68,440,413 | +2,513,534 | 66.16 | n/a (encode-only) |
| ppmd32 | 68,862,493 | +2,935,614 | 69.69 | n/a (encode-only) |
| bzip2 | 72,176,330 | +6,249,451 | 18.54 | 6.85 |

On the 28 LZMA blocks alone: stored 53,490,329 B vs zstd -19 CLI 55,359,010 B = **-1,868,681
B** (`lzma_vs_zstd.py`; zstd 1.6.0 CLI vs FFI zstd-19 differ by ~0.01% on the baseline 111
blocks ≈ 12 KB). brotli11 on those 28 blocks is 52,034,081 B (-1,456,248 B vs stored) at
670.9 s vs 236.4 s for sdk_lzma (~2.84x) — not adopted (would need a new block codec ID and
vendored brotli for 0.09% of the archive). zstd22 beat the stored choice on only 3 blocks
(7,554 B total) and is worse overall than zstd19. Baseline 7C-content benchmark (111 zstd
blocks, raw 932,904,770 B): LZMA smaller on 107 blocks saving 5,756,225 B (fasta 1,865,025;
sv_vcf 3,891,074; zymo 126; bed 0); brotli11 won 110 blocks saving 6,988,141 B (enc 1,854.2 s);
zstd22 only -51,632 B vs zstd19 (enc 1,020.9 s vs 806.9 s); bzip2 +18,110,656 (dec 206.7 s);
lzip9 +13,776,460 (dec 244.4 s); sdk_lzma all-blocks +14,058,272 (dec 113.1 s); ppmd16
+25,208,816 (enc 1,476.3 s); ppmd32 +23,669,387 (enc 1,433.4 s); PPMd beat zstd on block 115
(685,904 vs 841,406 stored) but requires the external 7z binary and is not adopted. LZMA
decode is 3.1x slower than zstd on the 30 blocks (2.86 s vs 0.93 s), but extraction is
dominated by codecs: chr20.fna (LZMA blocks, 64 MB output) extracts in 2.00 s real / 1.21 s
user / 41,304,064 B RSS; demo.fasta (LZMA blocks, 235 MB output) 5.64 s real / 4.27 s user /
41,369,600 B RSS (`--threads 12`, load ~16–17). `--no-lzma` opts out.

### Item 2 — metadata compaction

| Metadata section | Wave 7C v1 (B) | Wave 8D v2 (B) | Delta (B) |
|---|---:|---:|---:|
| counts header | 16 | 16 | 0 |
| members + recipes + chunk ids | 1,986,796 | 1,255,226 | -731,570 |
| refs | 507 | 507 | 0 |
| chunk table | 6,847,264 (213,977 × 32 B) | 698,144 (174,536 × 4 B) | -6,149,120 |
| block table | 6,912 (288 × 24 B) | 5,088 (212 × 24 B) | -1,824 |
| **raw metadata** | **8,841,495** | **1,958,981** | **-6,882,514** |
| **compressed metadata** | **5,971,513** (zstd-19) | **533,419** (LZMA, byte 6 = 1) | **-5,438,094 (-91.1%)** |

Chunk-id field simulation on the baseline content: ids_u32 914,452 B → zigzag-delta varint
230,189 B (-684,263 B; zstd 192,691 → 4,427; lzma 59,340 → 4,116); recipes 1,062,397 B (zstd
238,296; lzma 204,772); v2-format metadata simulated on baseline content: raw 2,165,841 B,
zstd19 681,546 B, LZMA 588,690 B → -5,382,823 B vs v1 compressed metadata (metadata compaction
alone, before routing). v2 drops the per-chunk 16 B hash, block id, offset and CRC32C from
disk; dedup at encode time still uses the 16 B SHA-256 prefix in memory; `chunk_block`/`chunk_off`
are reconstructed at open by tiling blocks exactly (validated).

### Item 3 — SV-VCF4 routing (two HG002 SV VCFs)

| Member | Raw (B) | Baseline stored (B) | Wave 8D container (B) | Chunks / logical (B) |
|---|---:|---:|---:|---|
| `corpora/wave4/corpus/hg002_sup_wf_sv.vcf.gz` | 44,040,868 | — | 20,639,970 (codec vcf) | 1,972 / 546,000,094 |
| `corpora/wave4/corpus/hg002_sv_tier1_v0.6.vcf.gz` | 25,738,211 | — | 10,469,194 (codec vcf) | 993 / 154,770,760 |
| **total SV members** | 69,779,079 | **48,702,987** (80 zstd blocks, baseline benchmark attribution; unique raw VCF chunks 670,986,773 after 29,784,081 B dedup between the two VCFs) | **31,109,164** (stored raw; ONTZ container bytes) | 2,965 |

Routing uses existing member kind 3 / outer recipe 2 with codec `vcf` (no new kind/recipe
IDs); net **-17,593,823 B**. Correctness and access costs (`--threads 12`):

| Operation | Result | Time / max RSS |
|---|---|---|
| `corpus verify` (16 members) | **OK 16/16**; sup SHA `ab4108ff572d378c5bbd01b11f1c74b3fce96cb09369385cabc9b36cace7cb02`, tier1 SHA `1bc8e515189e32eb02a8a2050a4f70e88a80d9ad1d9fafe65ca1931d6f7b7f13` = source files | 2,403.17 s real / 18,294.81 s user / 66.11 s sys, RSS 3,329,671,168 B |
| Extract sup SV VCF (`-` / `/dev/null`) | SHA = source | 4.36 s real / 4.86 s user, RSS 625,442,816 B (earlier 2-member archive: 4.33 s / 609,730,560 B) |
| Extract tier1 SV VCF | SHA = source | 4.92 s real / 5.15 s user, RSS 276,791,296 B |
| Range sup SV VCF (64 KiB @ 12,345,678) | byte-exact vs `dd` (sha `8e7b5d6a…`) | **1.11 s** real / 0.78 s user, RSS **1,188,659,200 B** |
| Range tier1 SV VCF (64 KiB @ 4,567,890) | byte-exact vs `dd` (sha `4a7ba250…`) | **0.72 s** real / 0.67 s user, RSS **371,015,680 B** |
| Range BED member (64 KiB @ 1,000,000) | byte-exact vs `dd` (sha `0695e7eb…`) | 2.75 s real / 2.59 s user, RSS 845,004,800 B |
| Range on pre-route chunk path (earlier in wave, 2-member test archive) | byte-exact | **0.02 s** real, RSS **28,131,328 B** |
| Range POD5 / CRAM | clean `Unsupported` exit 1 | `range extraction not supported for ONTZ members` / `... for this recipe` |

An intermediate implementation decoded the member to a temp file (`corpus range` sup 0.50 s /
352,518,144 B RSS, tier1 0.40 s / 239,534,080 B RSS) but wrote the 546 MB / 155 MB decoded
member to `/tmp`; it was replaced by the in-memory decode path for VCF/BED (higher RSS, no
decompressed temp file). BAM/BAM2 ONTZ+BGZF range uses the temp-file decode path (kept for
the tiny fixture test; heavy for large BAMs, e.g. demo.bam range decodes 128 MB raw BAM +
238 MB reference to temp files and exceeded a 120 s tool timeout under load 17). Decision:
routing kept — the 17.59 MB win is real and range/verify stay byte-correct; the range cost is
documented (whole-member ONTZ decode per range call).

### Compatibility and gates (Wave 8D)

- v1 fixture `tests/fixtures/ontc/legacy_v1.ontc` (17,750 B sha256
  `efeabddf58743fbecfbc7ee9b4f2316e8b5919ac5025060c78bcd8b292131881`): `archive: ONTC v1`,
  verify OK 2/2, range byte-identical to old binary (v1_fixture.fa 0..100 `ac22d1b1…`, 20300..40
  `e5485c57…`, v1_fixture.bin 500..1500 `db2185c7…`).
- Old binary (`8494d77e…`, pre-Wave-8D) on v2 tiny archive (`b2cd755a…`): `corpus
  info/list/verify/extract/range` exit 1 `corpus: invalid: bad version`; extract creates no
  output file.
- `blood check` ok; `blood lint` 0 findings (1 pre-existing advice `swappable_str_params`; exit
  0); `blood test --timeout 120` **287/287** (24.85 s real / 91.65 s user / 5.18 s sys, RSS
  1,777,336,320 B); `blood build -o build/ontzip` **11,400,179 B** sha256
  `6da6bf75343573af564c5d65bdbbbb72a51f1f382242c29cc6f7a74e28c3203a` (6.59 s, RSS
  213,221,376 B); `./build/ontzip selftest` **34/34**; `make linux` -> `build/ontzip-linux`
  **11,751,072 B** static x86-64 ELF sha256
  `44de8539faf6c34371a8e8f9870443d3d08b72a6d6e7782451bc46d341f2ea07` (68.58 s real / 105.51 s
  user / 13.38 s sys, RSS 948,142,080 B; runtime on x86-64 Linux unverified locally); legacy
  conformance **49/49** (15 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}`
  refreshed for `6da6bf75343573af…`). Full conformance matrix and red-team suites were not re-run for
  Wave 8D at the time; latest were Wave 6 H2d on `1378263d…`. Superseded by the H2f verification on `fd59bc10…` and the Wave 9 H2g final verification on `79bc926c…` (68 experiments / 129 entries, 0 failures; red-team 0 serious; see `docs/REDTEAM_WAVE4.md` §13.11).

### Honest limits

- Create timing was measured under heavy contention (load ~30–60 from sibling worktrees) and
  is not comparable to the Wave 7C 936.07 s create at load ~2–9; LZMA block encode cost on the
  final archive is bounded by the benchmark (sdk_lzma 241.53 s vs zstd19 217.62 s across the
  30 compressed blocks; the other 182 blocks are raw).
- Baseline per-block benchmark attribution (fasta/sv_vcf/bed/zymo block counts) came from the
  pre-outage baseline run; the baseline archive itself was in `/tmp` and was wiped by the OS.
  The recreated baseline archive matched the documented Wave 7C size exactly, and the final
  archive's own numbers are measured directly.
- brotli11 would save a further ~1.46 MB on the FASTA blocks at ~2.9x LZMA encode time and
  was not adopted; PPMd was encode-only and needs external 7z.
- SV-VCF4 range decodes the whole ONTZ member in memory per call (371 MB–1.19 GB RSS); BED
  range 845 MB RSS; BAM/BAM2 range still uses temp-file decode + reference materialization.
- v2 drops per-chunk CRC32C and the 16 B chunk hash from disk (block CRC32C and full member
  SHA-256/logical SHA-256/size checks remain); old readers cannot read v2 archives (clean
  `bad version` failure).


## Wave 8F — ONTC metadata OOB bounds checks (D26 fix) (2026-12-31)

Base `origin/main` `8090544` (Wave 8C BAMZ v6 + Wave 8D ONTC v2 + Wave 8A FST2 + Wave 7C H2e + Wave 8R; Blood v0.0.28). Fixes H2e finding **D26**: crafted ONTC metadata with out-of-bounds length fields and recomputed header/metadata CRCs trapped `bounds_check` in `open_archive` (exit 101).

`src/corpus/archive.blood` now bounds-checks every ONTC v1/v2 metadata length and count field before allocation/indexing (`meta_need`, `take_u16/u32/u64/take_str/take_hash32`, hardened 5-byte/35-bit `take_varint`, header `meta_off`/`meta_comp_len`/`meta_raw_len` caps and overflow guards, version-specific chunk-id count/varint/range checks, ref member index/contig ranges, v1/v2 chunk-table and block-table lengths, block entry validation, member chunk-sum/content-size checks); `src/corpus/extract.blood`, `src/corpus/util.blood`, and `src/corpus/fastq_bam.blood` add bounds checks for recipe/range paths (gzip/BGZF/FASTA/BFQ/ONTZ+BGZF/BAM-FASTQ), incremental `read_exact_at`, and capped preallocations. Crafted OOB metadata with recomputed CRCs returns clean `CorpusError.Invalid` (CLI exit 1, e.g. `corpus: invalid: metadata truncated: recipe`) with no trap; valid archives' bytes and extraction output are unchanged (v1 fixture verify OK 2/2; 4-member v2 tiny archive 3,013 B `1bbb0bf7…` deterministic).

**Tests and gates.** `tests/corpus_tests.blood` adds 4 tests (v2 tiny archive + metadata OOB; kind 6 BFQ1 recipe OOB; kind 7 CRR1/gzip/BGZF/ONTZ+BGZF range recipe OOB; legacy v1 fixture OOB) and `ontc_cram_recipe` platform probe now crafts ONTC v1/v2 metadata OOB cases (`oob=74` all clean fail). `blood check` ok; `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice in `src/cram/cram.blood:113`); `blood test --timeout 120` **292/292** (4 new ONTC regression tests); `blood build -o build/ontzip` -> **11,400,195 B** sha256 `efd16408cebbcbd145ea090cd476869b64ad370133da761f0333be3b41137d12`; `./build/ontzip selftest` **34/34**; `python3 tools/legacy_conformance.py --bin build/ontzip` **50/50** (16 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}` refreshed for `efd16408…`); `make linux` -> **11,768,160 B** static x86-64 ELF sha256 `0cea52fc3a243cf0807c20b7242ab75ddd465603c8395d94b9a95906835e3ccd`. Red-team suites refreshed on `efd16408…` (counts in `docs/REDTEAM_WAVE4.md` §13.9): `serious_total=0`. H2e repro script `ontc_metadata_oob_repro.py` is v1-only (pre-Wave-8D layout/zstd); it reproduced exit 101 on `c1a2d3e` and exit 1 on the fix, but cannot parse v2 LZMA metadata on `8090544` — v2-aware probe and v1 fixture tests cover both layouts. The 16-member Wave 7C archive is not present on disk (not re-verified; ONTC writer bytes unchanged).

## Wave 8E — BAM2 multi-block random-access fix + SF clean errors (2026-12-31)

Base `origin/main` `5d81d69` (Wave 8F ONTC metadata OOB bounds checks on `8090544` = Wave 8C BAMZ v6 on Wave 8D + Wave 8A FST2 + Wave 7C H2e + Wave 8R; Blood v0.0.28). Decoder-only: encoder output bytes and compression sizes are unchanged from Wave 8C (the BAMZ v6 corpus table above remains current). Decoder-only A/B: current build vs clean base `8090544` build (`be044e7e…`) produce byte-identical v6 containers on both v5 raw fixtures (`--codec bam2 --threads 2 --block-size 1024 --index`): `legacy_v5_gdedup.raw.bam` 2,280 B sha256 `b41339d7a804d10495123dd8e4a74664cdab244ffe27d2943b7ca50f4cc7c9d9`; `legacy_v5_auxdup.raw.bam` 1,613 B sha256 `fb76a3e101275e143a69998139495aa2d1f9c20f404d69266affbb57f157c936`. This entry records correctness/random-access evidence and test timings, not new compression results.

**Real multi-block random access (v6, 11 blocks).** `platform v2 bam2 real multi-block random access` and `... ref` encode a real `corpora/wave2/demo.bam` slice (8 query names -> 16 records; `samtools view -h --no-PG` with header contigs trimmed to chr20:240000 / chr6:264000 / chrM:16569) with `--codec bam2 --threads 2 --block-size 2048 --index`, once without `--ref` and once with a chrM-only 16,569-base `ref.fa`. Both encode to 11 blocks and verify/info --deep 11/11; decoded BAM is byte-exact vs the raw BAM, `bam2sam` equals `samtools view`, `index build` indexes 16 records, `get-block` 0..10 concatenates to the full raw BAM, `get-record` first/middle/last, `get-region` chr20 and chrM byte-exact, `recover` byte-exact. Measured 50,735 ms and 50,518 ms under host load 12–95 (with other worktrees active).

**Legacy v5 multi-block fixtures (produced by the v5-era writer `8494d77e…`).**
- `tests/fixtures/bam2/legacy_v5_gdedup.ontz` 2,273 B sha256 `8d13e4279f549bad183360abd204899e68fd40d78e86984e55b8d979308eaacd` (raw 2,952 B sha256 `bfb2e83210b25c950e4b4b3ff5dfee0fe0c26b4a04b72a477b36fb6927c10d2c`): 15 records, 4 blocks (raw 840/960/960/192), cross-block dedup plan n=3 (rec1→prim0 flags2, rec4→prim9, rec14→prim5; block 1 primaries 2, block 3 primaries 1).
- `tests/fixtures/bam2/legacy_v5_auxdup.ontz` 1,036 B sha256 `33c4201e9f82865fff7fdd43a15e3778f921a1a530d0ebed9dad7e43af5c2bef` (raw 19,524 B sha256 `3e86b4dfde6899a6d081e28208b2ff56615c27d76421b59253f5442c7c9f1ffa`): 4 records, 2 blocks with repeated AUX delta tags (MM/ML/MD).

**v6 MM6 cross-block dependency fix.** On the rebased v6 tree, the real 11-block no-ref slice encoded without `--index` produced an 11-block 8,694 B container whose `verify` was 11/11 but `get-block 5` failed rc=1 `bam2 decode failed`; `enc --index` failed rc=1. After `mm6_collect_deps` + transitive `bamz2_block_primaries`, `get-block 5` rc=0, index build rc=0 (16 records, 11 blocks, sidecar 820 B), `enc --index` no-ref 8,694 B / ref 9,082 B, `verify --ref` ok.

**Tests and gates.** 6 new tests in `tests/platform_v2_tests.blood` (+603 lines); full suite `blood test --timeout 120` **298/298** (288 + 4 Wave 8F ONTC + 6 Wave 8E; 41.11 s real / 141.16 s user / 5.93 s sys; with corpora hardlinks); `blood check` ok; `blood lint` 0 findings (1 pre-existing advice); `blood build -o build/ontzip` **11,400,195 B** sha256 `03aa3705426a8d2cdaed9deaea3fd185d94fa5df9d8185a20fc6bc4324d6bc31`; `./build/ontzip selftest` **34/34**; `python3 tools/legacy_conformance.py --bin build/ontzip` **50/50** (16 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}` refreshed for `03aa3705…`); `make linux` ok (`build/ontzip-linux` **11,767,904 B** static x86-64 ELF sha256 `b987c0286a6f7bde936ff0d1deb30cd78eb32cd1116213eafd60b6edecdd1feb`, 75.96 s real / 103.68 s user / 13.61 s sys, max RSS 946,667,520 B; runtime on x86-64 Linux unverified locally).

**Honest limits.** Large-block v5 random access is slow rather than broken: the 7-block `slice.b2.ontz` (51,623,430 B, raw 209,513,170 B, block_size 33,554,432, encoded with `--ref chr20.fna`) is ref-required (no-ref `verify`/`dec` fail fast `invalid: bam2 container decode failed` at the ref-hash check), and with `--ref` a 33.5 MiB block decode is dominated by the v5 quality-model `model_forward` (813/859 samples in `model_forward`; the Wave 6B full v5 `demo_tumor` decode of 382 MB raw took 1,044.75 s real / 2,629.19 s user). At landing, `get-block 0 --ref` on `slice.b2.ontz` had been running 5+ min at ~90–100% CPU without finishing (sampled in `model_forward`); no large-block completion time is claimed.

## Wave 8A2 — FST2 C decode kernel (2026-12-31)

Base main `75b04c9` (Wave 8B + Wave 8E + Wave 8F + Wave 8C BAMZ v6 + Wave 8D ONTC v3 + Wave 8A
FST2 on `c1a2d3e`, Blood v0.0.28). Follow-up to Wave 8A: the FST2 block format, encoder,
container bytes, CLI, registry and `--codec auto` defaults are unchanged; only the decode hot
path moves from the Blood scalar decoder to a C kernel. `src/ffi/fst2_kernel.c` (new, 245
lines) provides `fst2_decode_chunk_c` and `fst2_decode_group4_c` (4-lane interleaved chunks)
with packed `FST2_SYMINFO` (base/eb/neg) and `fc` (`freq | (cum << 16)`) tables, branchless
rANS renormalisation using the at-most-2-byte property, 32-bit extra-bit refill with a safe
fast path and a `noinline` bounds-checked slow path, and exact finish checks (`state ==
RANS_L`, stream/extra pointers at end, zero bit buffer). Error codes map to `Truncated` (1, 4)
or `Invalid` (2, 3, 5). The Blood reference decoder stays reachable as
`fst2.decode_into_ref` and is cross-checked by the new test `fst2 c decode matches blood
reference`. Wiring: `Fst2Chunk` `@repr(C)` struct and `fst2_decode_chunk` /
`fst2_decode_group4` methods on the existing `ontzip.signal.scm3.ScmC` extern service;
`package.blood` adds both symbols and `src/ffi/fst2_kernel.c` to `common.c_sources`. No
container format change.

### Gates (Wave 8A2)

`blood check` ok; `blood lint` 0 findings (1 pre-existing advice `swappable_str_params` on
`src/cram/cram.blood:113`); `blood test --timeout 120` **299/299** (298 + 1 new FST2
C-vs-reference test); `blood build -o build/ontzip` -> **11,416,851 B** sha256
`49109b2a4155f52f1822a61768068fed51ca3e305f5639ecfbedd683d95b4900`; `./build/ontzip selftest`
**34/34**; legacy conformance **50/50** (16 legacy, 34 current;
`docs/conformance/legacy_fixtures.{json,md}` refreshed for `49109b2a…`); `make linux` ->
`build/ontzip-linux` **11,781,856 B** static x86-64 ELF sha256
`97b5583b64df34c6279f433919cc5941994415cd4a63c9f883ca2882ce19ae39` (runtime on x86-64 Linux
not run locally; the kernel compiles clean with `clang -O3 -Wall -Wextra -Werror` for arm64
and x86-64 and the x86-64 Rosetta harness matched reference output on the 8M and 1M
containers).

### Correctness and byte-identity

- FST2 containers are byte-identical to the Wave 8A/8C encoder: `plasmid_subset.ontr` 8M
  116,636,621 B sha256 `d2f3fee0e56ff8f545825d0d6e68bab089e6d4b8b59f23c9b0429f629ef389a3`,
  `signal_subset.ontr` 8M 56,578,012 B sha256
  `d4712f0b6efdd6c28886a6f663026c988736ab56169f67a4a9073db95b84009c`, `plasmid_556.pod5`
  8M 516,167,464 B, `chrom_acc_576.pod5` 8M 231,325,124 B. The 1M/2M/4M/16M/64M plasmid and
  1M signal containers are also byte-identical (sizes in the Wave 8A block-size sweep).
- The new binary decodes Wave 8A containers byte-exact: plasmid raw sha256
  `1fb964abaa8d60a266f621576c2264b7c58a1b989a469aa920a65f076e8f4667`, signal
  `b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d`, plasmid_556
  `342d303bcd05ecb794398d12e3645e1386cddf1a7d2a2610a72da28c542af533`, chrom
  `98e2130ddf9476f6c7971c3d2d65126388ed2badfa30f4742dbd4da739a8992d`; `verify` 20/20,
  16/16, 91/91, 73/73. Tiny POD5 FST2 containers (1M) also round-trip byte-identical.
- Old pre-Wave-8A reader (`build/ontzip` 11,333,923 B sha256 `8494d77e…`): rejects the FST2
  containers cleanly (`dec` exit 1 `CodecError.BadMagic`, no output; `verify` `ok: 0 failed:
  20 first_error: bad_magic`; `info` exit 0 `magic=FST2 ver=1 access=unknown`), format
  unchanged from Wave 8A.
- New test `fst2 c decode matches blood reference` compares the C kernel against
  `decode_into_ref` byte-for-byte on normal, headerless, readid-headerless, edge-residual and
  chunked inputs.

### Speed and RSS (shared host, load 3.1–4.3 during the final FST2 runs)

`./build/ontzip bench ...` reports raw input bytes / wall seconds / 1e6; each row is one
`bench` run; `single_thread` is 1T, `multi_thread` is the `--threads` value. POD5 `input_bytes`
is the POD5 file size (556,222,416 / 245,311,232 B), not the raw int16 sample bytes, so POD5
MB/s are not directly comparable to ONTR raw-signal MB/s.

| Dataset | Codec (8M) | Threads | Enc MB/s | Dec MB/s | Peak RSS MB | Load before |
|---|---|---:|---:|---:|---:|---:|
| `plasmid_subset.ontr` | FST2 | 1 | 124.4 | 392.1 | 187.4 | 4.30 |
| `plasmid_subset.ontr` | FST2 | 4 | 124.2 | 1006.2 | 269.8 | 4.27 |
| `plasmid_subset.ontr` | FST2 | 8 | 125.9 | **1291.9** | 339.0 | 4.09 |
| `plasmid_subset.ontr` | FST2 | 12 | 124.3 | **1320.7** | 326.9 | 3.92 |
| `plasmid_subset.ontr` | SCM3 | 8 (1T) | 33.8 (34.3) | 910.6 (270.4) | 409.5 | 2.11 |
| `plasmid_subset.ontr` | SFSH | 8 (1T) | 228.4 (228.4) | 1998.4 (650.8) | 325.6 | 2.21 |
| `signal_subset.ontr` | FST2 | 1 | 120.2 | 243.5 | 119.8 | 3.94 |
| `signal_subset.ontr` | FST2 | 4 | 238.4 | 846.8 | 157.0 | 3.94 |
| `signal_subset.ontr` | FST2 | 8 | 238.8 | **1467.7** | 194.7 | 4.02 |
| `signal_subset.ontr` | FST2 | 12 | 238.1 | **1459.5** | 194.8 | 4.02 |
| `signal_subset.ontr` | SCM3 | 8 (1T) | 43.6 (22.1) | 1808.0 (332.7) | 284.1 | 2.14 |
| `signal_subset.ontr` | SFSH | 8 (1T) | 563.5 (221.4) | 2673.1 (617.2) | 194.2 | 2.14 |
| `plasmid_556.pod5` | FST2 | 1 | 43.5 | 143.9 | 800.0 | 4.18 |
| `plasmid_556.pod5` | FST2 | 4 | 82.6 | 247.5 | 972.9 | 3.83 |
| `plasmid_556.pod5` | FST2 | 8 | 82.8 | 249.9 | 973.6 | 4.08 |
| `plasmid_556.pod5` | SCM3 | 8 (1T) | 30.9 (13.5) | 208.6 (125.2) | 1116.0 | 2.08 |
| `plasmid_556.pod5` | SFSH | 8 (1T) | 113.2 (67.4) | 335.7 (210.8) | 970.6 | 2.20 |
| `chrom_acc_576.pod5` | FST2 | 1 | 42.8 | 100.7 | 271.8 | 4.10 |
| `chrom_acc_576.pod5` | FST2 | 4 | 102.3 | 212.9 | 318.2 | 3.63 |
| `chrom_acc_576.pod5` | FST2 | 8 | 102.6 | 215.8 | 317.4 | 3.38 |
| `chrom_acc_576.pod5` | SCM3 | 8 (1T) | 30.0 (9.2) | 247.6 (125.0) | 529.0 | 3.61 |
| `chrom_acc_576.pod5` | SFSH | 8 (1T) | 131.6 (65.4) | 364.9 (202.2) | 319.1 | 3.67 |

All `round_trip: OK (XXH64 + length)`. Single-thread (`single_thread`) dec in the FST2 rows:
plasmid 394.3 / 391.1 / 389.1 / 393.9 MB/s for 1/4/8/12T runs; signal 245.9 / 247.4 / 245.7 /
246.3 MB/s; plasmid_556 143.7 / 143.7 / 143.1 MB/s; chrom 99.5 / 99.9 / 100.3 MB/s. The host
is shared with other crew workloads; the final sweep ran in a quiet window (load 3.1–4.3 for
FST2, 2.1–3.7 for the comparisons). Earlier runs under load 9.8–12.9 measured 1256.6 MB/s
plasmid 8T and 1248.6 MB/s signal 8T (POD5 180.0 / 162.3 MB/s), and repeated 8T trials at load
11.2–17.3 gave 832.4–1256.6 MB/s plasmid and 820.0–1248.6 MB/s signal, tracking contention;
the quiet-window numbers above are the final measurements. The 8T plasmid best is 1.21× the
S13 prototype's 1066.1 MB/s and 12T is 1.12× its 1174.1 MB/s.

**Streaming `dec` (end-to-end, container file to stdout, load 7.09):** `plasmid_subset.ontr`
FST2 8M: 1T 0.74 s = 394.9 MB/s, 8T 0.73 s = 400.3 MB/s (RSS 109.1 MB); `signal_subset.ontr`:
1T 0.53 s = 260.8 MB/s, 8T 0.20 s = 691.0 MB/s (RSS 34.4 / 60.5 MB). Streaming `dec --threads
8` on plasmid is capped by the container header `block_size` (raised to 35,159,266 B = largest
read), which makes the spine's `decode_stream_impl` inflight limit 1 block at a time; that is
pre-existing behavior affecting all codecs (SCM3/SFSH streaming dec showed the same cap), not
an FST2 kernel limit. `bench`'s in-memory parallel decode batches `threads` blocks per wave
and exercises the kernel.

**Verdict.** The C kernel closes the Wave 8A decode gap: `bench` 8T dec is 1291.9 MB/s on
`plasmid_subset.ontr` and 1467.7 MB/s on `signal_subset.ontr` (12T 1320.7 / 1459.5), 2.3–2.8×
(plasmid) and 2.7–3.2× (signal) the Wave 8A Blood port, above the 1 GB/s-class target and
1.1–1.2× the S13 prototype's plasmid numbers. POD5 8T dec improves from 82.0 / 102.1 to 249.9
/ 215.8 MB/s (plasmid_556 / chrom). FST2 is still slower than SFSH 8T decode on every corpus
(plasmid 1291.9 vs 1998.4; signal 1467.7 vs 2673.1; POD5 249.9 vs 335.7 and 215.8 vs 364.9)
and 0.48–0.94% larger than SCM3 8M; SCM3 8T also beats FST2 decode on signal (1808.0 vs
1467.7) and chrom (247.6 vs 215.8), while FST2 8T beats SCM3 on plasmid (1291.9 vs 910.6) and
plasmid_556 (249.9 vs 208.6). FST2 encode is still slower than SFSH on POD5 (82.8 vs 113.2;
102.6 vs 131.6). `--codec auto` therefore stays unchanged (`signal-fast`/SFSH on ONTR,
`pod5`/SCM3 on POD5). Sizes are unchanged from Wave 8A (deterministic; see the Wave 8A size
tables and block-size sweep). Full conformance matrix and red-team suites were not re-run for
Wave 8A2 at the time (latest were Wave 7C H2e on `8494d77e…`). Superseded by the H2f verification on `fd59bc10…` and the Wave 9 H2g final verification on `79bc926c…` (68 experiments / 129 entries, 0 failures; red-team 0 serious; see `docs/REDTEAM_WAVE4.md` §13.11).

## Wave 9A — FQZ10 speed on gm24631 (2026-12-31)

Goal: push FQZ10 (`--codec fastq-nn`, FQZ9 magic/version) gm24631 4T encode/decode toward
>= 4.0 MB/s (`fqz9-speed` goal 3.52 -> 4.0) with byte-identical containers and decoded output.
Branch `wave9a` on main `00d814e` (rebased onto Wave 9D/9E `735bc81`); Blood v0.0.28.
Final build `build/ontzip` **11,466,707 B** sha256
`dd5668874784ed156192cd3388d41a45a423f6f7a1584b8475b767591a283a5f`;
`build/ontzip-linux` **11,817,248 B** sha256 `266258c0e6ec46635fd84741af50b0ac529406d7620585af3d1e4619a85d960e`.

**Result: full gm24631 raw 246,637,171 B (123,012,560 bases, 3,886 reads), 4T,
`ONTZIP_SPLIT=1`:**

- Encode **56.642 s = 4.354 MB/s** (host load 2.87 -> 5.88; user 311.01 s, sys 0.52 s;
  max RSS 1,670,070,272 B), container **76,417,107 B** sha256
  `30bbdffca3db96a054f73c56bf391b7d99bf7c81fa74c724a9e164e90ee3838a` = byte-identical to
  baseline `ontzip-base` (Wave 8 build `fd59bc10…`).
- Decode **59.969 s = 4.113 MB/s** (host load 5.88 -> 7.38; user 324.72 s, sys 0.59 s;
  max RSS 1,599,045,632 B), decoded sha256
  `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74` = raw gm FASTQ.
- Both encode and decode cross the 4.0 MB/s goal on the full corpus; `fqz9-speed` recorded
  3.52 -> 4.11 MB/s (decode). Earlier FQZ10 full-corpus runs were under concurrent load
  (17-45) and not comparable; the pre-Wave-9A gm200 slice baseline was 6.67-6.89 s encode
  (2.19-2.26 MB/s) / 7.24-8.01 s decode (1.88-2.08 MB/s).
- gm200 slice (15,057,575 B raw, 4T, `ONTZIP_SPLIT=1`): encode 3.981 s = 3.782 MB/s
  (load 3.72 -> 4.30; user 22.82 s, sys 0.20 s; RSS 1,016,250,368 B), decode 4.260 s =
  3.535 MB/s (load 4.30 -> 4.92; user 24.93 s, sys 0.13 s; RSS 985,415,680 B); container
  **5,033,608 B** sha256 `f85b07f299d55e142e5699290fc16cfea0c931c4b239e474a50ed9dcaa41c5e6`
  and decoded sha256
  `e282f9d8f3784fa19342119f35cc6459c0f41d50ff476752c0541028d731b117` match baseline. Under
  host load 6-10 the final binary measured 5.43-6.10 s encode / 6.34-6.61 s decode on gm200
  (sibling crew workloads + helper spinning; the adaptive gate disables split when
  load + 2T > 12, so normal runs fall back to the unsplit path under load).
- zymo (711,760,223 B raw, model `zymo_fast2_dim2n_h192_all.bin`, 4T, `ONTZIP_SPLIT=1`):
  encode 181.766 s = 3.916 MB/s (load 1.55 -> 14.66; user 1,206.76 s, sys 2.64 s;
  RSS 2,605,318,144 B), container **155,009,073 B** sha256
  `547c9b03f8fcfef49ded827487a54491d494ba343c06680e1784c3c0b8956b36` = byte-identical to
  baseline `ontzip-base` (baseline encode 233.044 s = 3.054 MB/s, load ~4-5; user
  770.89 s, sys 1.32 s, RSS 2,608,988,160 B); decode 225.450 s = 3.157 MB/s (load
  14.66 -> 8.39; user 1,411.50 s, sys 3.25 s; RSS 2,833,154,048 B), decoded sha256
  `4fb5bda6856852b4e374a010e70461509ef4538851c3b6bceb1c488453f8a7e2` = raw zymo FASTQ.
- 16S (1,039,248,644 B raw, model `16s_fast2x2_h192_all.bin`, 4T, `ONTZIP_SPLIT=1`):
  encode 200.963 s = 5.171 MB/s (load ~8-9; user 1,144.74 s, sys 1.79 s;
  RSS 3,236,020,224 B), container **270,169,721 B** sha256
  `e2e2e5da31bd05e7ffdd925025fe8bbe3df6500525a5714d0dea1de79d3ed654` = byte-identical to
  baseline `ontzip-base` (baseline encode 295.435 s = 3.518 MB/s, load 5.5 -> 10.9; user
  1,272.11 s, sys 11.51 s, RSS 3,340,156,928 B); decode 211.816 s = 4.906 MB/s (load ~8;
  user 1,198.56 s, sys 1.85 s; RSS 3,605,184,512 B), decoded sha256
  `d8ea3349fd58143fa0d6f8047847685d837f7418d6124c0d1c16841558aabffd` = raw 16S FASTQ.
  The zymo/16S runs overlapped sibling load 8-14.7, so their MB/s are not quiet-window
  comparisons; the full gm run is the authoritative goal measurement.
- Slice/fixture byte identity: `one.fastq` (83,768 B -> 365,794 B, sha256 `4cbed8ef…`) and
  `three.fastq` (328,485 B -> 443,909 B, sha256 `fbae457e…`) match baseline; 20k-read
  zymo slice (71,086,411 B raw, `zymo_fast2_dim2n_h192_all.bin`) container sha256
  `fcaf1250a87f785f472f270f5fbf93201f8c02f280b46f841f6ae241bda5f2fd` and 20k-read 16S
  slice (44,730,060 B raw, `16s_fast2x2_h192_all.bin`) container sha256
  `b834259852abeb93ce95266a3ee61db47ea2955c5786e421fe1744a90bd393a5` are byte-identical
  between baseline and final build; zero-length FASTQ reads are rejected by the fastq-nn
  parser in both baseline and new builds (the helper's zero-read handling is defensive
  only).

### Implementation

- `src/ffi/smix2_kernel.c` + `smix2_tables.h` (629 + 582 lines): bit-exact scalar C port of
  the Blood SMix2 reference (19-context logistic mixer, count limit 28, Laplace-1 prior,
  mixer shift 12, APM shift 6, 3:1 blend, 32-bit range coder), with prefetching and quad
  8-byte loads; no architecture intrinsics. Wired through the existing `ZstdC` service
  (`smix2_encode_raw_c`, `smix2_buf_len/copy/free`, `smix2_decode_raw_c`) in
  `src/fastq/nn_codec.blood`, `src/fastq/cons_smix.blood`, `src/fastq/cons_seq.blood`;
  legacy FQZ5/FQZ9 paths keep the Blood reference (`encode_seq_smix2_state_raw_ref` /
  `decode_seq_smix2_state_raw_ref`); new test `smix2 C kernel matches Blood reference`
  cross-checks bytes, decoded syms, and N exceptions.
- `src/ffi/rc.h`: `rc_decode_freq_20` replaced with branchless 64-bit binary lifting
  (optional step 128 when n > 128, then 64..1; clamped indices; exact 64-bit multiply;
  verified bit-exact in `bench_rc.c`; pure rc 25.4 -> 21.6 ns).
- `src/ffi/fqz9_qual.c` `logits_to_freq`: NEON vector max + vectorized `di`
  (`vcvtq_s32_f32`, clamp 0..EXP_TABLE_N-1), 4-way unrolled w-sum and 4-way prefix-sum
  freq/cum with branchless kmax selection; bit-exact in `bench_ltf2.c` (200k random cases,
  0 mismatches; ~79-90 ns vs ~115 ns).
- `src/ffi/fast_split.h`: packed 4-row-group transposed W0_qual/W0_seq/W1 layouts, by-element
  SDOT kernels `l0_qual_t_{256,288,320}`, `l0_seq_t_*`, `l0_192_t`, `l0_qual_t_main128_*`
  (rows 0..127, two 64-row passes) and `l0_qual_t_tail64_*` (rows 128..191), vectorized
  `relu_quant8_vecs`; old row-major kernels retained.
- `src/ffi/fqz9_qual.c` split pipeline: `SplitRing` helper state machine services tail64
  requests (`req`/`done` release/acquire, 256-relax spin then condvar `main_waiting` wait),
  produces sequence entries (`seq_compute` + `build_x_seq` + transposed `l0_seq_t_dispatch`)
  bounded to `head - req_seen < 2`, skips zero-length reads, signals `cond_data` when main
  waits; main runs main128, waits for `done`, copies 64 tail outputs, runs `l0_192_t`,
  `out_rows8_192`, `logits_to_freq`, range coder. Gate `split_should_use(T)` =
  `load + 2T <= online CPUs` with `ONTZIP_SPLIT=1/0` override; `fast_model_init` requires
  dsp/dqp in {256,288,320} and sets `t_ok`.
- Single-stream quality harness (`bench_qual.c`, hardcoded threads=1, `ONTZIP_SPLIT=1`,
  load 3.65-4.98): pre-half build enc 1084.2-1084.6 ns/base, dec 1125.7-1126.7; 96/96 half
  build enc 978.1-1014.8, dec 999.9-1039.1; final asymmetric 128/64 + transposed l0_seq
  enc 862.2-917.7, dec 893.9-913.7 (same-window ~12-15% faster than 96/96, ~20% faster than
  pre-half). Host load variance makes single-run absolute values noisy.
- Phase diagnostic (`bench_full`, gm 123M bases, 4T, load 10.5 -> 23): seq encode 21.307 s
  (173.2 ns/base), qual encode 72.609 s (590.3 ns/base), qual decode 84.270 s
  (685.1 ns/base, match=1); the scratch harness's seq decode call printed rc=4294967295 due
  to a harness argument-order bug, not a codec failure (full CLI decode verified above).

### Rejected experiments

- SME SMOPA path (`FEAT_SME=1`, SME2=1, SVL=64 B): streaming-only SMOPA mapping verified
  with `__arm_streaming` + `__arm_new("za")`; 2.155 ns per 4 SMOPAs (~2.25 cycles/SMOPA),
  l0_qual 690 ns vs NEON 379 ns; non-streaming SVE traps on this M4; NEON is illegal in
  streaming mode; abandoned.
- Transposed output rows (`out_rows8_192` transposed) slower (~111 ns vs original); x2 loads
  and v3 8-group 2-acc variants gave no gain; by-element SDOT same ~2.5/cycle with 8 accs
  (needs 16 accs); original row-major output kernel kept.
- Helper busy-polls `req` to keep per-base latency low; user CPU rises (gm200 4T user
  14.3 -> 20.1 s; full gm encode user 311.0 s, decode user 324.7 s); under heavy sibling
  load spinning helpers contend with mains (gm200 load 6-10: 5.43-6.10 s encode vs 3.98 s
  at load 3.7-4.3). Adaptive gate disables split under load + 2T > ncpu; `ONTZIP_SPLIT=1`
  is used only for forced split-path verification.

### Gates and caveats

- `blood check` ok; `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice on
  `ontzip.cram.recipe_rebuild_file`); `blood test --timeout 120` **300/300** (299 + new SMix2
  C-vs-reference test); `./build/ontzip selftest` **34/34**; `python3
  tools/legacy_conformance.py --bin build/ontzip` **50/50** (16 legacy, 34 current;
  `docs/conformance/legacy_fixtures.{json,md}` refreshed for `dd566887…` at
  2026-12-31T10:33:07Z); `make linux` ok.
- C sources clean under `clang -fsyntax-only -Wall -Wextra` for `fqz9_qual.c` and
  `smix2_kernel.c`; x86-64 compiles the scalar C kernel and NEON code is
  `#if defined(__ARM_NEON)` guarded.
- Shared host caveat: sibling crew threads (Wave 9B/9C, CHIM-46) caused load swings
  1.55-14.66; final gm run was load 2.87 -> 5.88 (encode) / 5.88 -> 7.38 (decode). No
  quiet-window repeat was possible; the full gm encode/decode is the authoritative goal
  measurement and zymo/16S timings are load-affected. Full zymo/16S containers are
  byte-identical to baseline `ontzip-base` (`547c9b03…` / `e2e2e5da…`), and decoded
  SHA-256 matches raw; gm full and the small split-path slices were also compared
  byte-for-byte against baseline.

## Wave 9B — BAMZ v6 decode speed (2026-12-31)

**Scope and baseline.** Goal `bam-decode-speed` = raw BAM MB/s on `demo_tumor.bam` at 4T =
382,070,490 / decode_seconds / 1e6 (v4 baseline 0.3734 -> 1.078; v6 baseline 1.0927). Baseline
build `fd59bc10...` (Wave 8 H2f), 32 MiB blocks, 4T, `--ref`, `/usr/bin/time -l`:
- `demo_tumor.bam`: enc 145.24 s real / 514.21 s user / 1,576,615,936 B RSS / 2.631 MB/s; dec
  349.65 s real / 1332.03 s user / 1.80 s sys / 797,933,568 B RSS / 6.3428 T insn / 4.2664 T
  cycles / 1.0927 MB/s (1T dec 455.45 s / 0.8389 MB/s); decoded SHA-256 `a1258890...`.
- `demo_normal.bam`: enc 79.06 s real / 221.22 s user / 1.0605 GB RSS / 2.068 MB/s; dec
  296.75 s real / 1134.75 s user / 423,870,464 B RSS / 4.6328 T insn / 3.6758 T cycles /
  0.5510 MB/s; decoded SHA-256 `656f95f8...`.
- `demo.bam`: enc 56.13 s real / 183.71 s user / 2.2168 GB RSS / 2.290 MB/s; dec 254.69 s
  real / 855.54 s user / 822,722,560 B RSS / 3.4958 T insn / 2.7320 T cycles / 0.5045 MB/s;
  decoded SHA-256 `cdb6ed56...`.
- Encoder bytes unchanged in Wave 9B (encoder source untouched): `s300.bam`
  `--block-size 262144` encodes to `81ccc475...` identically with baseline and new binaries.

**Profile (4T tumor, `/usr/bin/sample`).** GEMM W0/W1 inner loop 72.8%, W0/W1 readout 7.5%,
Wout inner loop 4.5%, `logits_to_freq` 4.1%, feature gather 3.3%, `qstate_compute` 2.7%,
`sme_pack_b` 2.5%. Model: 12,160 SMOPAs per full GEMM pass (W0 4,800 + W1 6,400 + Wout 960);
`logits_to_freq` 133.6 ns/call. On the M4 Pro (8 P + 4 E cores, 2 P-clusters) pure-SMOPA
microbenchmarks show one shared SME unit per 4-core cluster (~1.9-2.1 G SMOPA/s per cluster;
solo thread 0.54-0.64 ns/SMOPA; 4 threads typically 3+1 across clusters) and scheduler
placement variance; details in `docs/EXPERIMENTS.md` Wave 9B.

**Shared-batch SME teams (rejected, byte-identical).** Team decode split GEMM row blocks
across threads sharing one up-to-16-column batch; kernel equivalence 0 mismatches, decoded
SHAs matched on slices and full tumor, but full-tumor wall times were worse than baseline
(4T baseline 350.61 s vs 2x2 teams 374.83 s, team-of-4 421.13 s, single team-of-2 365.28 s;
6.34 T vs 10.26 T / 14.61 T / 4.67 T instructions). Barrier lockstep, per-cluster shared SME,
scheduler placement and shared-buffer false sharing outweighed the reduced SMOPA count. Not
landed.

**Landed change (two-worker SME batch cap).** `src/ffi/bamz2.c` `bamz2_container_decode`:
when the SME batch path has `nblocks <= 16`, use `nw = min(nt, 2)` batch workers (each batch
carries up to 16 columns per GEMM pass) instead of `nt` sparse batches; larger containers keep
`nt` workers. Decoder-only; no format or encoder change; x86-64 non-SME path untouched.

**Final measurements (build `ea46902c...` on the Wave 8 base, `src/ffi/bamz2.c` identical to the
rebased final build `79bc926c...`; 4T, 32 MiB blocks, `--ref`; baseline back-to-back and earlier
quiet in parentheses).**

| Corpus | baseline 4T dec real / user / RSS | new 4T dec real / user / RSS | speedup | new MB/s (raw) | decoded SHA-256 |
|---|---:|---:|---:|---:|---|
| `demo_tumor.bam` | 350.61 s (349.65) / 1343.19 s / 797,540,352 B | **311.87 s** / 608.09 s / 790,249,472 B | **1.124x** | **1.2251** | `a1258890...` |
| `demo_normal.bam` | 293.62 s (296.75) / 1147.03 s / 426,442,752 B | **212.10 s** / 400.67 s / 464,027,648 B | **1.384x** | **0.7709** | `656f95f8...` |
| `demo.bam` | 241.16 s (254.69) / 876.85 s / 826,474,496 B | **181.34 s** / 353.65 s / 815,726,592 B | **1.330x** | **0.7086** | `cdb6ed56...` |

New 4T instructions/cycles: tumor 4.961 T / 1.989 T (baseline 6.344 T / 4.302 T), normal
2.949 T / 1.406 T (baseline 4.634 T / 3.719 T), demo 2.320 T / 1.144 T (baseline 3.496 T /
2.771 T). Loads: new tumor 3.71 -> 5.67, normal 5.67 -> 6.10, demo 3.74 -> 3.20; baseline
tumor 7.17 -> 4.56, normal 4.02 -> 4.64, demo 3.20 -> 4.02. Host is shared; wall times are
single runs with load noted.

Slice checks (T=4, back-to-back): `s300_b512k` (7 blocks) 4.37 -> 3.70 s (1.18x);
`s300_b256k` (14 blocks) 2.68 -> 2.32 s (1.16x); unchanged-path noise floor: `s1500_b256k`
(141 blocks) 15.15 vs 14.20 s, `s1500_b1m` (18 blocks) 16.94 vs 18.01 s. Decoded SHAs match
at T=1 and T=4 (s30 `80d09838...`, s300 `0034f5bc...`, s1500 `8c855127...`).

**Verification and gates (final rebased build on `2266bb9`).** `blood check` ok; `blood lint` 0
findings (1 pre-existing advice); `blood test --timeout 120` **300/300**; `build/ontzip`
**11,466,707 B** sha256
`79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`; `selftest` 34/34; legacy
conformance **50/50** (16 legacy, 34 current; refreshed for `79bc926c...`); `make linux` ->
`build/ontzip-linux` **11,817,248 B** static x86-64 ELF sha256
`4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`. Final-build tumor
recheck: 314.19 s / 614.96 s user / 3.76 s sys / 679,936,000 B RSS / 4.961 T instructions / 1.985 T cycles / 1.2160 MB/s raw BAM (SHA `a1258890...`; load 2.45 -> 4.25; 1.116x vs back-to-back baseline 350.61 s). Encoder byte-identity:
`s300.bam` `--block-size 262144` -> `81ccc475...` identical to baseline binary and existing
container. Decoded raw BAM SHA-256 matches on all three corpora and all slice T=1/T=4 checks.
Full conformance matrix and red-team suites were re-run fresh on the same `79bc926c...` build
in Wave 9 H2g on main `c420996` (68 experiments / 129 entries, 0 failures, 1,909/1,909 edge
cases, 66/66 extra checks; red-team 0 serious; see `docs/REDTEAM_WAVE4.md` §13.11).

**Goal `bam-decode-speed`.** Value = 382,070,490 / decode_seconds / 1e6 = raw BAM MB/s on
`demo_tumor.bam` at 4T. Baseline v6 1.0927 MB/s (v4 baseline 0.3734 -> 1.078); final build
`79bc926c...` **1.2160 MB/s** (314.19 s; pre-rebase Wave 9B build `ea46902c...` 1.2251 MB/s at
311.87 s).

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
`79bc926c…`), `make linux` ok.

- **Full conformance matrix** fresh on `79bc926c…` (5 balanced queues, `tools/conformance.py
  --wave2 --timeout 21600`, 2026-12-31T19:38:30Z–2026-12-31T20:58:12Z, merged
  2026-12-31T21:01:41Z): **68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe
  failures, 31 skipped**, every entry `build_sha256=79bc926c…`; **1,909/1,909 edge-case
  checks** and **66/66 extra checks** pass; all 128 H2f entry sizes and decoded SHA-256 values
  byte-identical, plus new `sig-speed2` (56,055,846 B). Key sizes unchanged: FST2
  116,636,621 / 56,578,012 / 516,167,464 / 231,325,124 B; BAMZ v6 `bam2 --ref` 91,470,017 /
  41,563,780 / 30,126,526 B; FQZ10 76,417,107 / 155,009,073 / 270,169,721 B; VCF4 20,601,834 B;
  SF v3 plasmid_v3 498,773,529 B. Timings were measured under concurrent H2g jobs (5 queues +
  ONTC archive create), so MB/s and RSS in `docs/conformance/leaderboard.md` are pessimistic;
  sizes/ratios/round-trips/edge cases are deterministic.
- **Red-team suites** fresh on `79bc926c…` (2026-12-31T19:40:17Z–19:54:09Z, 832.3 s):
  `serious_total=0` — corrupt 16 codecs / 28,616 cases (28,566 clean_fail, 50 accepted_invalid
  bam2); fuzz 21 targets / 1,856 cases (1,280 file + 576 payload); stream 22/22; cross_version
  47/47 (21 legacy); platform 33/33 (`bamz6_mm6`, `ontc_cram_recipe` `oob=74`); audit 39
  probes, 38 ok / 1 info / 0 defects; see `docs/REDTEAM_WAVE4.md` §13.11.
- **16-member ONTC v2 archive** (`experiments/ontc-v3/manifest.tsv`, `--threads 12`):
  **1,588,552,216 B** sha256
  `41e44ef4c367e4e01fd233cacf56c720fee0c07359d7a07369632b6af9d70357` (16 members, 3 refs,
  174,357 chunks, 212 blocks; metadata raw 1,958,086 / comp 533,326; chunks unique
  1,773,881,375 / referenced 1,838,645,814 / dedup 64,764,439); create **2182.70 s real /
  4159.46 s user / 39.27 s sys**, max RSS **2,078,326,784 B** (2026-12-31T19:49:11Z–20:25:34Z).
  Byte-identical to the H2f reproduction (same build hash `79bc926c…`).
- **x86-64 Linux runtime verification:** GitHub Actions `ubuntu-latest` run
  [53027258651](https://github.com/Timmy6942025/ontzip/actions/runs/53027258651) (2026-12-31):
  asset sha256 `4d847616…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK,
  legacy conformance 50/50 (16 legacy, 34 current), 9 byte-exact round-trips (signal-scm3,
  fastq, fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2).

## Wave 10C — ONTC create/verify speed + streaming range decode RSS (2027-01-01)

Rebased onto `origin/main` `c10f8fc0b2829b8948246d57019f4c956ff7e10b` (Wave 10A/10B) from
`4b3cb8424a3794243395c81945c7f2a81407f92c`; final rebased `build/ontzip` **11,499,891 B**
sha256 `9fd9603044dd8634f07cb9e35f0933a1fa6bb8f4c2470693026d0301d405a837`; `build/ontzip-linux`
**11,864,160 B** static x86-64 ELF sha256
`ea5a8072178e49dd6cc6739d3227f13ebc2a7183251ebd54384ebbe335d19c07`; `blood check` ok,
`blood lint` 0 findings (1 pre-existing `swappable_str_params` advice on
`ontzip.cram.recipe_rebuild_file`), `blood test --timeout 120` **303/303** (300 + 2 Wave 10C +
1 Wave 10B), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed
for `9fd96030…`), `make linux` ok. Timings below were measured on the pre-rebase Wave 10C
build (`build/ontzip` 11,499,875 B sha256 `2a4c93d8…`, same corpus paths; Wave 10A/10B touch
the C ABI/version/io CLI only); the rebased build was re-checked for byte-identical range
outputs on all four benchmark cases (`cmp` equal to baseline) and passes the gates above.

Host: shared Apple Silicon MacBook Pro; final runs under load average 11–17 with sibling
agents active (one sibling `ontzip get-record` used ~200% CPU during final verify). Wall times
are contended, so user CPU, instructions retired, and cycles are reported alongside wall.

### 16-member ONTC v2 create (`experiments/ontc-v3/manifest.tsv`, `--threads 12`)

Baseline binary `79bc926c…` vs Wave 10C binary (create ran on the build immediately before the
final lint-only/verify-scheduling edits; encode path identical). Both archives:
**1,588,552,216 B** sha256 `41e44ef4c367e4e01fd233cacf56c720fee0c07359d7a07369632b6af9d70357`
(16 members, 3 refs, 174,357 chunks, 212 blocks, unique 1,773,881,375 B, dup_saved 64,764,439 B,
blocks_raw 1,773,881,375 / blocks_comp 1,588,018,794, metadata raw 1,958,086 / comp 533,326).

| metric | baseline `79bc926c…` | Wave 10C | delta |
|---|---:|---:|---:|
| real | 1181.19 s | **1089.60 s** | **-91.59 s (-7.8%)** |
| user | 3394.22 s | 3728.91 s | +334.69 s (+9.9%) |
| sys | 12.63 s | 6.16 s | -6.47 s |
| max RSS | 4,063,084,544 B | **3,866,116,096 B** | **-196,968,448 B (-4.8%)** |
| peak footprint | 4,094,807,736 B | **3,693,056,224 B** | **-401,751,512 B (-9.8%)** |
| instructions retired | 37,727,077,617,497 | 37,712,795,413,011 | -14.3e9 (-0.04%) |
| cycles elapsed | 11,918,890,807,023 | 11,974,209,205,373 | +55.3e9 (+0.46%) |
| avg cores (real) | 2.87 | 3.42 | +19% |

Instructions retired are flat while user CPU is +9.9% and cycles are +0.46%, i.e. the same work
at lower effective clock/E-core share under host contention; the parallel block compressor
(FASTA phase) still cut wall time. Per-member cumulative create times (baseline → Wave 10C):

| member | baseline | Wave 10C | delta |
|---|---:|---:|---:|
| 0 chr20.fna | 61.16 | 1.49 | -59.67 |
| 1 demo.fasta | 263.57 | 51.35 | -152.55 (m1 delta 49.86 vs 202.41) |
| 2 tb_nc000962.3.fasta | 272.15 | 51.44 | -8.49 (m2 delta 0.09 vs 8.58) |
| 3 demo.bam | 342.52 | 131.89 | +10.08 |
| 4 demo_normal.bam | 405.80 | 195.58 | +0.41 |
| 5 demo_tumor.bam | 499.02 | 298.73 | +9.93 |
| 6 giab_hg001_happy.vcf.gz | 512.95 | 310.36 | -2.30 |
| 7 hg002_sup_wf_sv.vcf.gz | 521.73 | 319.14 | 0.00 |
| 8 hg002_sv_tier1_v0.6.vcf.gz | 532.69 | 329.73 | -0.37 |
| 9 chrom_acc_pba15156_pileup_A0.bed.gz | 543.12 | 339.95 | -0.21 |
| 10 zymo_gut_200k.fastq.gz | 793.37 | 636.51 | +46.31 |
| 11 plasmid_basecalls.fastq | 793.56 | 636.75 | +0.05 |
| 12 plasmid_556.pod5 | 852.58 | 713.24 | +17.47 |
| 13 uhr_rna004_20k.blow5 | 1173.47 | 1080.54 | +46.41 |
| 14 fast5_pass_far58230_5533.fast5 | 1175.97 | 1083.06 | +0.02 |
| 15 demo_tumor.v31.cram | 1180.56 | 1088.81 | +1.16 |

FASTA members 0–2 finished by **51.44 s** vs **272.15 s** (**-220.71 s, 5.29x** faster);
VCF/BED members 6–9 took 41.22 s vs 44.10 s (-2.88 s). Single-threaded codecs (BAM, zymo,
POD5, uhr, fast5, CRAM) were 131.8 s slower in wall time under the host frequency/contention
variance recorded above (same instructions/cycles).

### 16-member ONTC v2 verify (`corpus verify ... --threads 12`)

Baseline `79bc926c…`: 1386.62 s real / 3489.25 user / 5.24 sys, max RSS 3,241,263,104 B,
peak footprint 3,234,712,600 B; OK 16/16. Wave 10C: **1355.59 s real / 3865.86 s user / 5.34 s sys**, max RSS
**2,838,364,160 B**, peak footprint **2,837,187,128 B**; OK 16/16. Speedup **1.023x** wall;
max RSS 12.4% lower (1.14x); peak footprint 12.3% lower (1.14x). Output member order is
unchanged. Heavy zymo member (logical 711,760,223 B) was verified first sequentially (first
lane output at 315.75 s, so heavy phase ended at ~314.2 s); then the serial BAM lane and light
non-BAM lane ran concurrently (lanes started at ~314.2 s). BAM lane per-member print times:
member 3 at 605.38 s (291.0 s lane time), member 4 at 918.24 s (312.9 s), member 5 at
1350.68 s (432.4 s), member 15 at 1355.58 s (4.9 s). CRAM member 15 (cache reuse of decoded
tumor BAM) took 4.90 s vs baseline member-15 delta 302.11 s (61.7x faster). Per-member
cumulative print times (baseline → Wave 10C):

| member | baseline | Wave 10C |
|---|---:|---:|
| 0 chr20.fna | 0.91 | 315.75 |
| 1 demo.fasta | 4.20 | 320.24 |
| 2 tb_nc000962.3.fasta | 4.29 | 320.35 |
| 3 demo.bam | 179.72 | 605.38 |
| 4 demo_normal.bam | 387.64 | 918.24 |
| 5 demo_tumor.bam | 699.53 | 1350.68 |
| 6 giab_hg001_happy.vcf.gz | 709.55 | 1350.68 |
| 7 hg002_sup_wf_sv.vcf.gz | 713.76 | 1350.68 |
| 8 hg002_sv_tier1_v0.6.vcf.gz | 718.52 | 1350.68 |
| 9 chrom_acc_pba15156_pileup_A0.bed.gz | 726.49 | 1350.68 |
| 10 zymo_gut_200k.fastq.gz | 978.81 | 1350.68 |
| 11 plasmid_basecalls.fastq | 978.92 | 1350.68 |
| 12 plasmid_556.pod5 | 1018.11 | 1350.68 |
| 13 uhr_rna004_20k.blow5 | 1084.31 | 1350.68 |
| 14 fast5_pass_far58230_5533.fast5 | 1084.50 | 1350.68 |
| 15 demo_tumor.v31.cram | 1386.61 | 1355.58 |

Instructions retired fell from 38,259,878,105,371 to **33,333,071,414,724** (-12.9%, the CRAM
cache removes the second tumor BAM decode); cycles elapsed 12,257,055,247,819 →
12,319,236,106,520 (+0.5%), user CPU 3489.25 → 3865.86 s (+10.8%, effective clock ~3.19 vs
~3.51 GHz), avg cores 2.52 → 2.85. The BAM lane ran 1.39–1.66x slower than baseline per member
under host contention (sibling `ontzip get-record` at ~200% CPU sharing bam2/SME and load
11–28), so wall time improved only **-31.03 s (-2.2%)** despite the CRAM cache cutting member
15 from 302.11 s to 4.90 s and the light lane being fully hidden; at baseline BAM-lane member
times the same schedule would be ~1014 s (314.2 + 175.43 + 207.92 + 311.89 + 4.90, estimate).
Max RSS dropped **12.4%** to 2,838,364,160 B (heavy zymo phase alone; baseline 3,241,263,104 B),
peak footprint 3,234,712,600 → 2,837,187,128 B (-12.3%). Members 6–14 were verified by the
light lane and buffered in member order until member 5 printed (all pending at 1350.68 s).

### ONTC range reads on routed VCF/BED members (64 KiB ranges, byte-identical)

`corpus range <archive> <member> <offset> <length> <out>` on the 16-member archive
(sha256 `41e44ef4…`), baseline binary vs Wave 10C binary, sequential runs (load average
17.06/17.34/15.89 → 14.22/16.62/15.71). Every output is byte-identical to the baseline binary
and to the original file slice (SHA-256 checked against a Python read of the original corpus
file).

| member / range | bytes | baseline real / user / sys | baseline max RSS | Wave 10C real / user / sys | Wave 10C max RSS | speedup | RSS reduction |
|---|---:|---|---:|---|---:|---:|---:|
| hg002_sup_wf_sv.vcf.gz @ 12,345,678 | 65,536 | 0.82 / 0.74 / 0.06 s | 1,230,979,072 B | 0.18 / 0.17 / 0.00 s | 119,947,264 B | 4.56x | 10.26x |
| hg002_sv_tier1_v0.6.vcf.gz @ 4,567,890 | 65,536 | 0.67 / 0.64 / 0.02 s | 379,273,216 B | 0.22 / 0.21 / 0.00 s | 100,663,296 B | 3.05x | 3.77x |
| chrom_acc_pba15156_pileup_A0.bed.gz @ 1,000,000 | 65,536 | 2.58 / 2.53 / 0.04 s | 836,222,976 B | 0.28 / 0.27 / 0.00 s | 74,104,832 B | 9.21x | 11.28x |
| giab_hg001_happy.vcf.gz @ 100,000,000 | 65,536 | 8.52 / 8.38 / 0.13 s | 2,363,392,000 B | 1.34 / 1.33 / 0.00 s | 101,728,256 B | 6.36x | 23.23x |

Expected slice SHA-256 and output SHA-256: sup `8e7b5d6a34ae…`, tier1 `4a7ba250fdc3…`, BED
`0695e7eb2fd0…`, giab `01495672db66…`; all match baseline output and original slices. Extra
boundary ranges checked byte-identical (baseline vs Wave 10C, and expected SHA-256): giab
0+100 `246fd57c6252…`, giab 50,000,000+131,072 `c3507fec1370…`, sup 0+100 `d7c3a9440b99…`,
sup 44,040,000+65,536 (868 B) `4c70c812e427…`, sup 12,345,678+0 (empty) `e3b0c44298fc…`,
tier1 25,700,000+65,536 (38,211 B) `f405a9a57034…`, BED 55,900,000+65,536 (48,955 B)
`65167d4726cf…`, BED 0+100 `d9d3f69c050b…`.


## Wave 10D — BAMZ v6/v5 multi-block standalone decode / random access (2027-01-01)

Decoder-only change; encoder/container bytes unchanged. Baseline binary `79bc926c…` built from
`4b3cb84`; Wave 10D measured on the pre-rebase build (same BAMZ code as final `bf2b6537…`).
Host: Apple M4 Pro (8 P + 4 E cores, 12 logical), shared load 2.7-25.6 from sibling jobs and
Spotlight; single runs with load noted.

### Tumor container (`demo_tumor.bam`, BAMZ v6 `--ref`, 12 blocks, 14,990 records, 91,470,017 B `edb4dbbc…`, raw 382,070,490 B `a1258890…`)

Dedup plan: 764 entries (all QUAL, 488 reverse-complement); every block's MM6 closure requires
all 12 blocks, so every standalone decode decodes all 12 SEQ streams, but only the quality
blocks in `Q = [12,3,2,1,3,4,10,3,3,4,1,12]` (target 0..11). SEQ-only primaries measured
~0.26 s/block (from `get-block 3`: wall 182.57 s / user 185.40 s vs single-block full 182.5 s).

| command | what it does | wall (s) | user (s) | max RSS (B) | load | output check |
|---|---|---:|---:|---:|---|---|
| `get-block 3` pre-team | target full + 11 SEQ-only primaries (1T) | 182.57 | 185.40 | 887,373,824 | 4.5-14.6 | SHA `1d7d59e7…` = raw block |
| `get-block 3` team | Q=1, row-split team of 4 | **70.0** | 270.42 | 805,584,896 | 7.4-6.7 | SHA `1d7d59e7…` |
| `get-block 0` | Q=12, container-level fallback | **321.9** | 624.91 | 847,872,000 | 13.7-20.4 | SHA `0095d7e4…` = raw block |
| `get-block 11` | Q=12, container-level fallback | **320.2** | 614.69 | 852,131,840 | 15.9-15.5 | SHA `6a5476a7…` = raw block |
| `get-record 0` | block 0 (Q=12, container fallback) | **319.0** | 629.81 | n/a | 25.6 | 4,611 B `13694a91…` = raw record |
| `get-record 7495` | block 5 (Q=4, row-split teams of 2) | **161.3** | 1156.73 | 785,235,968 | 11.6-14.6 | 5,857 B `7cc03516…` = raw record |
| `get-record 14989` | block 11 (Q=12, container fallback) | **412.6** | 776.14 | n/a | 9.7-25.7 | 1,930 B `2f1ef09f…` = raw record |
| `get-region chr20:17164000-17570000` | 4 hit blocks, container prefetch | **431.3** | 850.38 | 854,671,360 | 9.2-15.8 | 2,609 records, 72,815,719 B `75ca7014…` |
| `get-region chr20:17360000-17361000` | narrow region still hitting 2 blocks | **379.7** | 752.92 | 853,540,864 | 16.2-14.4 | 108 records, 5,484,030 B `8f415b1e…` |
| `bam2sam` | full container pass + SAM stream | **313.7** | 606.04 | 848,330,752 | 25.1-14.5 | 502,303,306 B `dc516cf2…` = `samtools view -h --no-PG` |
| `index build` | full container pass + parse/index | **304.2** | n/a | 845,365,248 | 6.0-6.5 | 112,881 B sidecar, 14,990 records, 12 blocks |
| `dec` (reference) | container-level SME decode | 313.3 | n/a | 790,561,896 | n/a | raw SHA `a1258890…` |

Baseline tumor `get-block` was not run to completion: the old standalone path decodes the
target and every primary block with full QUAL sequentially (12 × 182.5 s ≈ 2,190 s ≈ 36.5 min
for target 3; pre-team measured 182.57 s for target + SEQ-only primaries). Earlier
pre-heuristic team run for `get-block 11` (12 quality blocks as 8 single-thread + 4 teams of 2)
was 327.3 s (hash verified); under load 14-20 the same phases for `get-block 0` took 498.3 s,
which motivated the Q>=9 container-level fallback (321.9 s).

### Small 6-block slice (`demo_tumor.bam` chr20:17350000-17354000, 5,988,139 raw B, 138 records, 1,311,142 B container `66e06d32…`, 1 MiB blocks)

Baseline and Wave 10D run back-to-back on the same slice (load 8.8-9.8 for new, 2.7-9.8 for
baseline); container bytes identical `66e06d32…`.

| command | baseline `79bc926c…` (s) | Wave 10D (s) | speedup | output identity |
|---|---:|---:|---:|---|
| `index build` | 33.35 | **7.47** | 4.46x | sidecar 1,564 B `e5967c85…` identical; 138 records, 6 blocks |
| `get-block 0` | 6.06 | **2.55** | 2.38x | SHA `af5cc9cb…` |
| `get-block 5` | 4.65 | **1.77** | 2.63x | SHA `48dea9fc…` |
| `get-record 60` | 6.04 | **2.31** | 2.61x | 24,455 B `c4c73f7a…` |
| `get-region` chr20:17350000-17354000 | 33.40 | **7.46** | 4.48x | 138 records, 5,987,358 B `9137ac08…` |
| `get-range 0 5988139` | 33.46 | **7.67** | 4.36x | SHA `0f70b9d3…` = raw slice |
| `bam2sam` | 33.39 | **7.46** | 4.48x | 7,833,170 B `58b4b59f…` = `samtools view -h --no-PG` |

Why: the slice has no cross-block MM6/dedup dependencies for targets 0/5, so baseline
`get-block` already decoded only one block; Wave 10D speeds that block via the 4-thread
row-split team (2.38-2.63x). `index build`, `get-region`, `get-range`, and `bam2sam` previously
decoded all six blocks one by one (sequential QUAL); Wave 10D decodes the container once in
the batched container path (4.36-4.48x). A 4-block v6 fixture with cross-block dedup and a
4-block legacy v5 fixture (`legacy_v5_gdedup`/`auxdup`) pass byte-exact `get-block`,
`get-record`, `get-region`, `bam2sam`, `dec`, and `recover` tests.

### Rejected / not landed

- SME batch with C=1 (single stream) was 16-53 µs/base vs 8.8-11.3 µs NEON single — rejected
  for standalone single-block decode; SME batching only pays off across blocks (container
  path).
- Row-split NEON with 8 or 12 threads per block was slower (5.35 µs / 99 µs per base in the
  microbenchmark) due to barrier contention and E-core stragglers — capped at 4 threads and
  scheduled on `hw.perflevel0.physicalcpu` fast cores.
- Applying the container fallback to every target would make Q=1 `get-block 3` ~313 s instead
  of 70 s — threshold kept at Q>=9.
- Decoding QUAL for primaries that only supply SEQ was the baseline behavior; skipping it
  removes ~12x full-block work for Q=1 targets (SEQ-only primaries cost ~0.26 s each).

**Gates:** `blood check` ok; `blood lint` 0 findings (1 pre-existing advice); `blood test
--timeout 120` **304/304** (300 + 2 upstream Wave 10C/10B tests already in base + new Wave 10D
threads-options test); `selftest` 34/34; legacy conformance 50/50 (16 legacy, 34 current;
`docs/conformance/legacy_fixtures.{json,md}` refreshed for `bf2b6537…`); `make linux` ok.

## Wave 11C — ONTC block-codec ratio headroom (2027-01-01)

Base `origin/main` `8e2f4d8` (Wave 11A + Wave 11D; Blood v0.0.28). One writer change landed:
`compress_block` now always tries zstd-19 and only tries LZMA when zstd-19 is <1% smaller than
raw (removing the zstd-1 probe gate). No format/version/codec change; 28 raw blocks become
zstd blocks.

### 16-member ONTC v2 archive (`experiments/ontc-v3/manifest.tsv`, `--threads 12`)

| build | archive bytes | sha256 | members/refs/chunks/blocks | blocks by codec | blocks_comp | meta raw/comp | create real / user / sys | max RSS |
|---|---:|---|---|---|---:|---|---|---|
| baseline `bf2b6537…` (H2h reproduction) | 1,588,552,216 | `41e44ef4…` | 16 / 3 / 174,357 / 212 | 182 raw, 2 zstd, 28 LZMA | 1,588,018,794 | 1,958,086 / 533,326 | 1,669.08 s / 3,636.85 s / 13.15 s | 3,934,584,832 B |
| Wave 11C `13e29b8d…` (probe fix) | **1,588,165,398** | `ad907ab89da3f28dcfda144346a8e964dd2f6d968fa11eb9aa7ed5610419968a` | 16 / 3 / 174,357 / 212 | 154 raw, 30 zstd, 28 LZMA | 1,587,631,856 | 1,958,086 / 533,446 | 1,362.63 s / 4,084.39 s / 10.19 s | 4,116,758,528 B |
| delta | **−386,818 B (−0.0244%)** | | | +28 zstd, −28 raw | −386,938 B | 0 / +120 B | | |

Block-level decomposition: 28 raw→zstd blocks: raw 235,058,478 B → zstd 234,671,540 B, saving 386,938 B (block 54 62,210; block 73 51,289; block 170 12,324;
block 200 11,963; block 163 12,004; block 203 11,881; block 143 12,188; block 186 11,953;
block 147 11,891; block 153 11,859; block 133 11,463; block 177 11,556; block 183 10,823;
block 140 11,902; block 206 11,813; block 193 11,564; block 160 11,533; block 190 11,498;
block 167 11,484; block 150 11,309; block 180 11,271; block 173 10,977; block 157 10,720;
block 196 9,937; block 137 9,236; block 210 6,469; block 53 3,435; block 52 386). Members
affected: uhr_rna004_20k.blow5 (191,554,377 B of content across blocks 133–210),
hg002_sv_tier1_v0.6.vcf.gz (10,469,194 B), hg002_sup_wf_sv.vcf.gz (7,118,824 B),
chrom_acc_pba15156_pileup_A0.bed.gz (7,134,583 B), plasmid_556.pod5 (7,057,346 B),
fast5_pass_far58230_5533.fast5 (4,202,496 B), zymo_gut_200k.fastq.gz (3,863,048 B),
plasmid_basecalls.fastq (3,658,610 B). Verification: `verify_new16.py` OK (30/30 zstd blocks decompressed + CRC32C match; 28 raw→zstd blocks match zstd-19 sizes; all 184 other blocks unchanged; metadata raw differs only in block table: 28 codec bytes + comp_len/data_off fields; header offsets consistent); affected members 7, 8, 9, 10, 11, 13, 14 extracted streaming to SHA-256 matching `corpus info`; old binary `86315f12…` info rc=0 and member 11 extraction SHA-256 match; `corpus info` rc=0.

### Per-block codec sweep (small 3-ref archive, 29 blocks, stored 54,550,861 B)

| candidate | total bytes | delta vs stored | encode CPU s | decode CPU s |
|---|---:|---:|---:|---:|
| stored (28 LZMA + 1 zstd19) | 54,550,861 | 0 | — | — |
| zstd19 (all blocks) | 56,415,886 | +1,865,025 | 251.76 | 0.36 |
| zstd22 (all blocks) | 56,520,790 | +1,969,929 | 258.46 | 0.32 |
| brotli q9 w22 | 61,604,663 | +7,053,802 | 31.63 | 0.68 |
| brotli q10 w22 | 53,624,448 | −926,413 | 399.28 | 1.09 |
| brotli q11 w22 | 53,219,752 | −1,331,109 | 831.96 | 1.15 |
| stored + zstd22 per-block min | 54,539,650 | −11,211 | | |
| stored + brotli q10 min | 53,581,150 | −969,711 | | |
| stored + brotli q11 min | 53,196,459 | −1,354,402 | | |
| stored + brotli q10/q11 min | 53,193,352 | −1,357,509 | | |

Brotli q11 wins 28/29 blocks (only block 3 N-rich `chr20.fna` block keeps LZMA 1,136,399 vs
brotli 1,159,692); q10 beats q11 on block 7 by 3,107 B. Window sweep w20/w21/w23/w24 all
worse than w22; text mode == generic on tested block.

### Full-archive brotli candidate (rejected)

- Extra compressed blocks: block 28 stored zstd19 5,157,997 → brotli q11 5,156,350 (−1,647),
  zstd22 5,157,979 (−18), LZMA base 5,216,354 (worse); block 55 stored 7,332,980 → brotli q11
  7,268,031 (−64,949), q10 7,271,684 (−61,296), zstd22 7,332,962 (−18), LZMA base 7,395,787
  (worse).
- Raw blocks: zstd19 saves 386,938 B on 28 blocks; brotli q11 saves 285,095 B on 13 blocks;
  best-per-block saves 428,629 B (386,938 + 41,691 extra from brotli). Total full-archive
  brotli-enabled saving vs baseline: 1,341,168 (DNA blocks) + 1,647 + 64,949 + 428,629 =
  **1,836,393 B (0.1156%)**. Rejected: vendored brotli 1.2.0 adds 35 C files / 2.2 MB source
  and +860,407 B binary (+7.46%, 12,393,450 vs 11,533,043 B); requires new block codec ID
  (ONTC v3 or opt-in compatibility break; old binary rejects with `bad block table entry`);
  small archive create 48.62→268.11 s real / 303.81→870.52 s user / max RSS 2,287,927,296 B;
  ~2.7× LZMA block CPU; and 12A's DNA context-mixing codec supersedes the 1.34 MB DNA-block
  win, leaving ~108 KB unique brotli headroom.

### LZMA tuning, zstd22, metadata (all negative/negligible)

- LZMA on 6 blocks (base 10,425,203 B): lc4pb2 +326 B, lc0pb2 +301 B, lc4pb0 +5,022 B,
  lc0pb0 +8,097 B, pb0 +7,102 B, fb128 +7,845 B, hash5 +12,273 B; best per-block gain ≤608 B
  (block 3 lc4pb0), worst regression +5,139 B (block 3 fb128). Metadata lc4pb2 −142 B full /
  −75 B small. Default optimal; not landed.
- zstd22: small +104,904 B worse than zstd19; per-block min −11,211 B; block 28/55 −18 B
  each; raw candidates ≤1 B vs zstd19. Not landed.
- Metadata full (raw 1,958,086 / comp 533,326): lc4pb2 533,184 (−142); lc0pb2 537,051;
  pb0 537,622; fb128 535,129; zstd19 618,703; zstd22 618,192; brotli q10 w22 548,936;
  brotli q11 w22 540,757; varint chunk table LZMA 543,307 (+9,981). No change.

### CRAM-forced-raw control archive

| archive | bytes | sha256 | chunks / blocks | member 15 | blocks | metadata raw/comp | create real/user/sys | max RSS |
|---|---:|---|---|---|---|---|---|---|
| baseline (recipe) | 1,588,552,216 | `41e44ef4…` | 174,357 / 212 | kind 7 CRAM recipe | 182 raw, 2 zstd, 28 LZMA | 1,958,086 / 533,326 | 1,669.08 / 3,636.85 / 13.15 s | 3,934,584,832 B |
| control (raw CRAM) | 1,698,664,705 | `d1e304a8…` | 184,675 / 225 | kind 0 raw 110,193,369 B, 10,318 chunks | 194 raw, 3 zstd, 28 LZMA | 1,544,672 / 511,308 | 1,579.57 / 3,742.86 / 11.92 s | 3,809,574,912 B |
| delta (baseline−control) | **−110,112,489 B (−6.482%)** | | | | blocks +110,134,507 B | −413,414 / −22,018 B | | |

Blocks delta = raw CRAM chunks +110,193,369 B − 58,862 B zstd19 gain on 3,239,841 B
compressible CRAM portion (control has an extra zstd block raw +3,239,841 → comp +3,180,979).
Control CRAM extraction streamed to `shasum -a 256` matches original `176fc846…` in 0.666 s.
Wave 7C −6.620% (1,724,511,114→1,610,350,362) decomposition: recipe-attributable −6.408%
(CRAM chunks −110,193,369 + metadata −307,247) + non-recipe −0.212% (container codec gains
−3,574,988: demo.bam −876,163, demo_normal −496,638, demo_tumor −1,149,705, GIAB VCF −431,534,
zymo −620,948; block residual −85,148).

**Gates (Wave 11C):** `blood check` ok; `blood lint` 0 findings (1 pre-existing advice);
`blood test --timeout 120` **307/307**; `selftest` 34/34; legacy conformance 50/50 (16 legacy,
34 current; refreshed for `13e29b8d…`); Python 46/46; `make lib-test` 13/13; `make linux` ok
(`build/ontzip-linux` 11,921,120 B `7a65e53d…`). Full conformance matrix, red-team refresh,
and full 16-member verify were not re-run for Wave 11C.


## Wave 12B — VCF4 side-stream LZMA1 + container-wide side table (2027-01-01)

**Setup.** `build/ontzip` 11,616,147 B sha256 `4afd26f9…` (Wave 12B on Wave 11C `7c402ac`),
baseline `build/ontzip` 11,549,683 B sha256 `86315f12…` (Wave 11A). Commands: `ontzip enc
--codec vcf --threads 4 <vcf.gz> <out.ontz>`, `ontzip dec --threads 4 <out.ontz> /dev/null`,
`/usr/bin/time -l`; 32 MiB blocks (default), shared host load 15-30 during the back-to-back
run (wall times noisy; user CPU and RSS are the stable comparisons). Decoded raw SHA-256
verified by streaming `dec | shasum -a 256`: `de5edef1…` (GIAB), `acb72e39…` (Tier1),
`787c06c9…` (SUP).

| Corpus | Baseline B | Wave 12B B | Delta | Side bytes (stored -> new) | Enc wall (s) | Enc user (s) | Enc RSS (MB) | Dec wall (s) | Dec user (s) | Dec RSS (MB) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| GIAB HG001 happy | 20,601,834 | **20,599,877** | -1,957 (-0.010%) | 18,180 -> 16,143 | 7.60 -> 9.21 | 12.52 -> 13.14 | 257 -> 391 | 6.42 -> 6.10 | 11.04 -> 11.39 | 181 -> 186 |
| HG002 SV Tier 1 v0.6 | 10,469,194 | **9,795,367** | -673,827 (-6.436%) | 9,269,797 -> 8,594,534 | 8.00 -> 22.23 | 19.81 -> 26.88 | 660 -> 841 | 0.21 -> 0.48 | 0.59 -> 0.81 | 229 -> 270 |
| HG002 SUP WF SV | 20,639,970 | **19,668,485** | -971,485 (-4.707%) | 19,680,369 -> 18,708,254 | 6.64 -> 52.56 | 20.32 -> 61.48 | 845 -> 1,818 | 0.25 -> 0.41 | 0.79 -> 0.73 | 378 -> 564 |

SV pair 31,109,164 -> 29,463,852 B = -1,645,312 B (-5.29%); combined with GIAB -1,647,269 B.
GIAB decode wall is rANS-dominated and load-noisy (user 11.04 -> 11.39 s, +3%); new decode
decompresses the whole global side table at container open (SUP +223.6 MB raw sides, Tier1
+52.5 MB, GIAB +5.9 MB), and random access pays the same cost (Tier1 `get-block 4` /
`get-record 500` / `get-range` 0.38-0.43 s).

**Per-stream side tables (raw -> compressed, method 2 LZMA1 unless noted):**

| Corpus | Stream | Raw B | Wave 12B B | Baseline stored B |
|---|---|---:|---:|---:|
| SUP | `ann_f9` | 127,209,967 | 2,542,950 | 2,947,053 |
| SUP | `ann_rest` | 66,256,714 | 1,061,621 | 1,195,371 |
| SUP | `alt` | 8,061,540 | 933,991 | 1,088,910 |
| SUP | `ref` | 5,998,769 | 884,555 | 1,069,107 |
| SUP | `rnames_dict` (raw) | 12,789,817 | 12,789,817 | 12,789,817 |
| Tier1 | `ref` | 26,517,520 | 4,136,326 | 4,501,095 |
| Tier1 | `alt` | 10,695,449 | 1,606,012 | 1,676,746 |
| Tier1 | `cluster_ids` | 1,896,016 | 728,447 | 743,542 |
| GIAB | `id_tokens` | 5,856,769 | 910 | 875 |
| GIAB | `alt` | 65,489 | 8,625 | 10,257 |
| GIAB | `ref` | 34,673 | 6,608 (zstd-19) | 7,052 |

Decomposition: per-block LZMA1 alone (no global table) measured SUP 20,069,371 B (-570,599)
and Tier1 10,126,639 B (-342,555) = -913,154 B; the container-wide table adds -732,158 B on
the SV pair (SUP -400,886, Tier1 -331,272) plus -1,957 B on GIAB. Compressing each global
stream with LZMA directly (no zstd-19 pass) for raw_len >= 65,536 B and parallelizing across
streams with `par_map` cut Tier1 encode from 57.2 s (single-threaded zstd+LZMA pass) to 22.2 s
and SUP from >2 min to 52.6 s wall under load; the remaining SUP cost is `ann_f9` (127 MB,
~30.6 s single-core LZMA).

**DNA-CM (method 3) rejected for default.** H2 `dnacm3` prototype sizes on the raw REF/ALT
streams vs Wave 12B whole-stream LZMA: Tier1 `alt` 1,544,193 vs 1,606,012 (-61,819), SUP
`alt` 930,977 vs 933,991 (-3,014), SUP `ref` 882,747 vs 884,555 (-1,808), Tier1 `ref`
4,145,716 vs 4,136,326 (+9,390 worse) = only ~57 KB total saving across the four streams
while CM decode runs ~2.5 MB/s (~20 s extra decode for 51 MB) vs 150-780 MB/s LZMA decode and
needs ~335 MB/state. Per-block CM was -232,986 B vs per-block LZMA in H2, but the whole-stream
LZMA table already captures most of that cross-block redundancy. Method 3 stays reserved.

**Compatibility and gates.** Old readers reject new containers cleanly (`CodecError.Truncated`
on block 0's gside prefix / `Invalid` side method, exit 1); legacy conformance 50/50 (16
legacy, 34 current; refreshed for `4afd26f9…`); `blood test --timeout 120` 310/310 (+3 new
VCF4 tests); `selftest` 34/34; Python 46/46; `make lib-test` ok; `make linux` ok
(`build/ontzip-linux` 11,988,832 B `50b2c74b…`). Full conformance matrix, red-team suites, and
x86-64 Linux runtime verification were not re-run for Wave 12B.

## Wave 11B — BAM/BAM2 partial range decode for ONTC range reads (2027-01-01)

Full16 archive `experiments/ontc-v3/manifest.tsv` **1,588,552,216 B** sha256 `41e44ef4…`
(created with baseline binary; 1775.92 s real / 3910.35 user / 12.49 sys, max RSS 3,353,313,280 B
at load 7.03→62.48; byte-identical to Wave 10 H2h). BAM/BAM2 containers: `demo.bam` 30,126,526 B
`5e95373f…` (4 blocks, raw 128,498,002 B, q `[2,2,2,1]`), `demo_normal.bam` 41,563,780 B
`662cc3ed…` (5 blocks, raw 163,501,549 B, q `[1,1,1,1,1]`), `demo_tumor.bam` 91,470,017 B
`edb4dbbc…` (12 blocks, raw 382,070,490 B, q `[12,3,2,1,3,4,10,3,3,4,1,12]`). Baseline
Baseline `build/ontzip` Wave 11A `86315f12…`; new measurement build 11,582,739 B
`e45d0ac2…` (base `8e2f4d8`; final rebased build 11,632,691 B `2d1052a7…`, normal b0
re-verified byte-identical at 93.04 s / 369.00 user / 204.5 MiB, load 10.3→9.1); shared host,
one run each, load before→after in parentheses, all outputs
byte-identical (`match=true`) to expected SHA-256 of the original corpora file slices:

| member / range | baseline wall / user / max RSS | new wall / user / max RSS | wall speedup / user new÷base / RSS base÷new |
|---|---|---|---|
| demo b3 (q=1, block 3) | 253.87 s / 407.46 s / 1118.3 MiB (11.8→44.5) | **162.52 s / 462.75 s / 535.2 MiB** (23.6→26.6) | 1.56× / 1.14× / 2.09× |
| demo start (q=2, block 0) | same full decode | 189.41 s / 1206.95 s / 571.0 MiB (26.6→50.7) | 1.34× / 2.96× / 1.96× |
| demo mid (q=2, block 2) | same | 230.58 s / 1561.37 s / 560.3 MiB (50.7→41.4) | 1.10× / 3.83× / 2.00× |
| demo end (q=1, block 3) | same | 128.58 s / 396.18 s / 558.7 MiB (41.4→22.9) | 1.97× / 0.97× / 2.00× |
| demo boundary (blocks 0+1) | same | 206.88 s / 370.28 s / 562.2 MiB (22.9→15.0) | 1.23× / 0.91× / 1.99× |
| demo empty / clamp | same | 1.74 s / 1.68 s / 505.0 MiB; 1.72 s / 1.66 s / 505.1 MiB | container validation only |
| normal b0 (q=1, block 0) | 335.93 s / 575.04 s / 415.9 MiB (44.5→10.6) | **114.29 s / 396.76 s / 204.3 MiB** (13.5→14.6) | 2.94× / 0.69× / 2.04× |
| normal boundary (blocks 1+2) | same | 226.84 s / 431.74 s / 410.1 MiB (14.6→4.7) | 1.48× / 0.75× / 1.01× |
| normal empty | same | 0.62 s / 0.58 s / 149.8 MiB | container validation only |
| tumor b3 (q=1, block 3) | 392.88 s / 648.02 s / 1138.7 MiB (10.6→22.0) | **86.17 s / 307.28 s / 783.2 MiB** (4.4→6.5) | 4.56× / 0.47× / 1.45× |
| tumor b4 (q=3, block 4) | same | 187.21 s / 910.09 s / 788.2 MiB (6.5→23.5) | 2.10× / 1.40× / 1.44× |
| tumor boundary (blocks 3+4, q=1+3) | same | **327.56 s / 618.48 s / 771.7 MiB** (25.3→13.3) | 1.20× / 0.95× / 1.48× |
| tumor start (q=12, block 0) | same | **337.20 s / 638.32 s / 758.1 MiB** (15.2→7.0) | 1.17× / 0.99× / 1.50× |
| tumor empty | same | 0.94 s / 0.82 s / 149.9 MiB | container validation only |

Notes: baseline decodes the whole container for every range, so the three baseline rows
characterize the baseline cost per member (only the small output BGZF rebuild differs by
range). New single-block ranges decode standalone; multi-block ranges and q>=9 blocks use
one container-level batched decode and copy overlapping slices. On the lower-load pre-rebase
build demo b3 measured 76.36 s / 273.94 user / 555.6 MiB (load 22.4→15.3). Under shared-host
load the standalone 4/2-thread NEON teams (8 threads for q=2, 6 for q=3) spin on barriers:
user CPU is inflated (demo q=2 1207–1561 s; tumor b4 910 s) even though wall time and RSS
still improve; q=1 runs are the clear win (normal 2.94× wall / 2.04× RSS, tumor 4.56× / 1.45×,
demo 1.56× / 2.09× at load 23.6→26.6 and 3.32× / 2.01× at lower load). Container fallback
still saves ~399 MiB RSS and ~15% wall on tumor by avoiding the decoded BAM temp file/full
decoded buffer (baseline 1138.7 MiB → 758.1–771.7 MiB). Byte-identical SHAs: demo b3
`1017f9a6…`, start `3c2c0bc1…`, mid `60afcef4…`, end `a25fed68…`, boundary `db391fa6…`,
clamp `41f45e0c…`, empty `e3b0c442…`; normal b0 `941893a3…`, boundary `ff5a79ec…`; tumor b3
`f76bc4bc…`, b4 `60250ef1…`, boundary `210a366a…`, start `20a4cdd8…`, empty `e3b0c442…`.
Old multi-block standalone policy on tumor boundary was 383.79 s / 1627.49 user / 804.8 MiB
(load 23.5→15.2) and is rejected in favor of container fallback. Gates on final rebased build
`2d1052a7…` (11,632,691 B): `blood check` ok; `blood lint` 0 findings (1 pre-existing advice);
`blood test --timeout 120` **311/311**; `selftest` 34/34; legacy conformance 50/50 (refreshed
for `2d1052a7…`); `make lib-test` ok (13 ctypes); Python 46/46; `make linux` ok
(`build/ontzip-linux` 12,008,032 B `0f03ce1e…`). Full conformance/red-team/Actions runtime
not rerun.

## Wave 12A — ONTC DNA-CM block codec for FASTA/DNA blocks (2027-01-01)

Base `origin/main` `6066931` (Wave 11B on Wave 12B `0ab177c` on Wave 11C `7c402ac` on Wave
11A/11D `8e2f4d8`; Blood v0.0.28); the full-archive, block-level, verify, and extract
measurements below were taken on `7c402ac` + Wave 12A before Wave 12B/11B landed (Wave 12B
changes VCF4 member sizes and Wave 11B changes BAM/BAM2 range decode; the DNA-CM block
selection and sizes are unchanged, but the final combined archive was not re-created after
the rebase). Adds ONTC v2 block codec `BLOCK_DNA_CM = 3` (`src/ffi/dnacm.c`)
for DNA/FASTA blocks, a pure-integer port of the verified `dnacm3` context-mixing prototype
(CM_MIX=3, CM_CAP=31, APM disabled). No new ONTC version, metadata codec, member kind, outer
recipe, or ONTZ payload format/version.

### Block-level result on the 28 DNA blocks (blocks 0–27)

The 16-member archive's blocks 0–27 hold `chr20.fna`, `demo.fasta`, and the body of
`tb_nc000962.3.fasta` (235,054,547 raw bytes, 234,089,323 uppercase A/C/G/T bases, 99.589%;
per-block ACGT 96.09%–100%). All 28 blocks previously selected LZMA (Wave 8D/11C); all 28 now
select DNA-CM, and the C implementation's block sizes match the `dnacm3` prototype byte for
byte (all 28 prototype round-trips SHA-256 identical; C harness output identical to prototype
on block 3 and sum 50,827,639 B on blocks 0–27).

| block | member bytes | raw B | LZMA B | DNA-CM B | saved B | saved % |
|---:|---|---:|---:|---:|---:|---:|
| 0 | chr20.fna 8,391,159 | 8,391,159 | 1,944,541 | 1,831,145 | 113,396 | 5.83% |
| 1 | chr20.fna 8,389,220 | 8,389,220 | 2,015,846 | 1,910,852 | 104,994 | 5.21% |
| 2 | chr20.fna 8,390,589 | 8,390,589 | 1,965,056 | 1,878,792 | 86,264 | 4.39% |
| 3 | chr20.fna 8,405,279 | 8,405,279 | 1,136,399 | 1,124,896 | 11,503 | 1.01% |
| 4 | chr20.fna 8,394,306 | 8,394,306 | 1,955,992 | 1,816,720 | 139,272 | 7.12% |
| 5 | chr20.fna 8,393,358 | 8,393,358 | 1,966,825 | 1,840,424 | 126,401 | 6.43% |
| 6 | chr20.fna 8,389,795 | 8,389,795 | 1,984,052 | 1,857,173 | 126,879 | 6.39% |
| 7 | chr20.fna 5,675,485 + demo.fasta 2,716,905 | 8,392,390 | 1,976,554 | 1,853,768 | 122,786 | 6.21% |
| 8 | demo.fasta 8,390,799 | 8,390,799 | 1,979,947 | 1,870,815 | 109,132 | 5.51% |
| 9 | demo.fasta 8,393,143 | 8,393,143 | 1,977,591 | 1,865,153 | 112,438 | 5.69% |
| 10 | demo.fasta 8,413,362 | 8,413,362 | 1,960,360 | 1,861,306 | 99,054 | 5.05% |
| 11 | demo.fasta 8,395,349 | 8,395,349 | 1,874,836 | 1,793,812 | 81,024 | 4.32% |
| 12 | demo.fasta 8,391,480 | 8,391,480 | 1,988,463 | 1,849,572 | 138,891 | 6.98% |
| 13 | demo.fasta 8,392,320 | 8,392,320 | 1,956,897 | 1,872,851 | 84,046 | 4.29% |
| 14 | demo.fasta 8,398,997 | 8,398,997 | 1,439,700 | 1,425,419 | 14,281 | 0.99% |
| 15 | demo.fasta 8,392,107 | 8,392,107 | 1,938,369 | 1,858,259 | 80,110 | 4.13% |
| 16 | demo.fasta 8,389,244 | 8,389,244 | 1,899,104 | 1,822,833 | 76,271 | 4.02% |
| 17 | demo.fasta 8,390,177 | 8,390,177 | 1,873,942 | 1,812,301 | 61,641 | 3.29% |
| 18 | demo.fasta 8,403,059 | 8,403,059 | 1,962,391 | 1,865,069 | 97,322 | 4.96% |
| 19 | demo.fasta 8,403,572 | 8,403,572 | 1,960,596 | 1,873,648 | 86,948 | 4.43% |
| 20 | demo.fasta 8,398,923 | 8,398,923 | 1,945,306 | 1,837,442 | 107,864 | 5.54% |
| 21 | demo.fasta 8,391,761 | 8,391,761 | 1,951,898 | 1,867,809 | 84,089 | 4.31% |
| 22 | demo.fasta 8,400,001 | 8,400,001 | 1,969,064 | 1,879,331 | 89,733 | 4.56% |
| 23 | demo.fasta 8,394,790 | 8,394,790 | 1,983,496 | 1,879,762 | 103,734 | 5.23% |
| 24 | demo.fasta 8,388,681 | 8,388,681 | 1,968,938 | 1,877,452 | 91,486 | 4.65% |
| 25 | demo.fasta 8,398,008 | 8,398,008 | 1,971,709 | 1,868,621 | 103,088 | 5.23% |
| 26 | demo.fasta 8,391,727 | 8,391,727 | 1,966,346 | 1,861,207 | 105,139 | 5.35% |
| 27 | demo.fasta 8,282,847 + tb_nc000962.3.fasta 108,104 | 8,390,951 | 1,976,111 | 1,871,207 | 104,904 | 5.31% |
| **total** | | **235,054,547** | **53,490,329** | **50,827,639** | **2,662,690** | **4.98%** |

Aggregate: LZMA 53,490,329 B → DNA-CM 50,827,639 B = **−2,662,690 B (−4.9779%)**;
1.828031 → 1.737034 bits per ACGT base (1.820525 → 1.729901 bits per raw byte); per-block
saving 0.99%–7.12% (minimum block 14, maximum block 4); per-block DNA-CM size 1,124,896 B
(block 3) to 1,910,852 B (block 1). For comparison on the same 28 blocks, Wave 8D measured
zstd-19 CLI at 55,359,010 B; DNA-CM is 4,531,371 B (8.18%) smaller than zstd-19 and
2,662,690 B smaller than the prior best LZMA.

### Selection and skipped blocks

- Block 28 (8,399,429 raw B: 4,303,428 B `tb_nc000962.3.fasta` tail + 4,096,001 B `demo.bam`
  ONTZ container, zstd 5,157,997 B) is 52.0% ACGT with 16,364 NUL bytes → not a DNA-CM
  candidate, stays `BLOCK_ZSTD` (identical comp_len/crc/payload).
- Block 55 (8,389,911 raw B, 1.43% ACGT, 150,899 NULs, zstd 7,332,980 B) is not a candidate,
  stays `BLOCK_ZSTD`.
- Blocks 0–27 are the only DNA-CM blocks in the 16-member archive. `corpus create --no-dna-cm`
  on `chr20.fna` yields 8 blocks all `BLOCK_LZMA` (`blocks_comp` 14,309,094 B; archive 14,324,590 B
  on the final build), matching the Wave 11C block selection.
- Non-DNA members and blocks are unaffected by DNA-CM: block-level comparisons against the
  baseline show identical codec/raw_len/comp_len/crc and payload bytes for every block that
  does not select DNA-CM (and blocks 0–27 raw_len/crc unchanged, codec `3`, comp_len per
  table).

### 3-member FASTA archive and extraction diagnostics

A 3-member reference-only manifest (`chr20.fna`, `demo.fasta`, `tb_nc000962.3.fasta`;
`--threads 12`, pre-rebase build) produced a 51,878,949 B archive with 29 blocks, all codec 3
(`blocks_comp` 51,822,770 B, `blocks_raw` 239,357,975 B; create 107.41 s real / 520.84 s user
/ 2.73 s sys, max RSS 4,586,389,504 B under load ~13–27). `corpus verify --threads 12` OK 3/3
in 53.6 s. `corpus extract ... demo.fasta` (238,627,688 B output, sha256 `50c15bd3…` matching
the source) took **37.75 s real / 129.32 s user / 0.37 s sys, max RSS 1,465,483,264 B** at
`--threads 12` (6.32 MB/s output; 4-block prefetch windows) and **112.66 s real / 112.31 s
user / 0.14 s sys, max RSS 389,038,080 B** at `--threads 1` (2.12 MB/s output). Single-thread
DNA-CM decode is the cost: ~2.1 MB/s of extracted output with ~380 MB decoder state per
worker; the parallel prefetch window (cap 4) trades memory for ~3× faster extraction.

### Full 16-member archive (measured on `7c402ac` + Wave 12A, pre-rebase build `bd28cd7b…`; final tree build `999bfd1d…`)

Archive: `experiments/ontc-v3/manifest.tsv`, `corpus create ... --threads 12` on `7c402ac` +
Wave 12A (before Wave 12B VCF4 and Wave 11B BAM range decode landed; those change VCF4 member
sizes and BAM range decode, not DNA-CM block sizes; the combined final-tree archive was not
re-created). Baseline is the 16-member archive before DNA-CM: Wave 11B
**1,588,552,216 B** sha256 `41e44ef4…` (182 raw, 2 zstd, 28 LZMA); Wave 11C (zstd probe fix)
**1,588,165,398 B** sha256 `ad907ab8…` (154 raw, 30 zstd, 28 LZMA). Final Wave 12A archive:
**1,585,502,696 B** sha256 `19d4e2851d13ccd34d5f6c6b608aca105e5f2a21d8f1ecbe0ac9bc1dc676f009`,
16 members, 3 refs, 174,357 chunks, 212 blocks (154 raw, 30 zstd, 0 LZMA, 28 DNA-CM).

| archive | bytes | sha256 | blocks (raw/zstd/LZMA/DNA-CM) | blocks_comp | meta raw/comp | delta vs Wave 11B |
|---|---:|---|---|---:|---|---:|
| Wave 11B baseline | 1,588,552,216 | `41e44ef4…` | 182 / 2 / 28 / 0 | 1,588,018,794 | 1,958,086 / 533,326 | — |
| Wave 11C (zstd probe fix) | 1,588,165,398 | `ad907ab8…` | 154 / 30 / 28 / 0 | 1,587,631,856 | 1,958,086 / 533,446 | −386,818 B |
| Wave 12A (11C + DNA-CM) | 1,585,502,696 | `19d4e285…` | 154 / 30 / 0 / 28 | 1,584,969,166 | 1,958,086 / 533,434 | **−3,049,520 B (−0.1920%)** |

Breakdown vs Wave 11B: `blocks_comp` −3,049,628 B = DNA-CM on blocks 0–27 −2,662,690 B +
Wave 11C zstd probe fix on 28 blocks −386,938 B; metadata comp +108 B (vs Wave 11C alone:
−2,662,702 B = blocks −2,662,690 B + metadata −12 B, because block-table codec/comp_len/offset
values change). Member records, refs, chunk table, and metadata raw length (1,958,086 B) are
identical to baseline except the block-table fields; of blocks ≥28, all 156 unchanged by Wave
11C are byte-identical in payload, comp_len, codec, and CRC, and the 28 raw→zstd blocks
decompress to the baseline raw bytes (checked by comparison script; all 16 members verified by
`corpus verify` below).

Create (`--threads 12`, load 14.09→13.50 1-min): **1,190.17 s real / 4,030.19 s user / 9.59 s
sys, max RSS 4,605,132,800 B**. Wave 11C create: 1,362.63 s / 4,084.39 s user / 10.19 s sys /
4,116,758,528 B at load ~31; Wave 11B baseline: 1,669.08 s / 3,636.85 s user / 13.15 s sys /
3,934,584,832 B. DNA-CM raises peak create RSS by ~0.5 GB vs Wave 11C because up to 8 block
workers each hold a DNA-CM encoder state (~380 MB) while encoding the FASTA members.

Verify (`corpus verify ... --threads 12`): **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **1,171.79 s real /
3,343.34 s user / 7.21 s sys, max RSS 3,760,013,312 B** at load 3.27→2.11 (1-min).

Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the
source and `corpus info` member SHA-256):

| member (output B) | threads | real s | user s | sys s | max RSS B | load (1-min) | output SHA-256 |
|---|---:|---:|---:|---:|---:|---|---|
| `demo.fasta` (238,627,688) | 12 | 35.99 | 115.34 | 0.36 | 1,470,152,704 | 8.91→10.47 | `50c15bd3…` |
| `demo.fasta` (238,627,688) | 1 | 100.07 | 99.43 | 0.20 | 393,543,680 | 10.47→3.61 | `50c15bd3…` |
| `chr20.fna` (65,518,244) | 12 | 8.19 | 29.19 | 0.12 | 1,466,548,224 | 3.61→3.67 | `0ff3eab7…` |
| `chr20.fna` (65,518,244) | 1 | 25.94 | 25.74 | 0.07 | 393,461,760 | 3.67→3.16 | `0ff3eab7…` |

`demo.fasta` extracts at 6.63 MB/s output with `--threads 12` (4-block prefetch window) vs
2.38 MB/s with `--threads 1` (2.78×); `chr20.fna` at 8.00 MB/s vs 2.52 MB/s (3.17×). Decode
RSS is ~1.47 GB at `--threads 12` and ~394 MB at `--threads 1`.

Old-reader check on the final archive with the Wave 11A binary (`86315f12…`, pre-Wave-12A):
`corpus info` exit 1 and `corpus verify --threads 12` exit 1, both
`corpus: invalid: bad block table entry`; no crash, no partial output.

**Gates (Wave 12A):** `blood check` ok; `blood lint` 0 findings (1 pre-existing
`swappable_str_params` advice); `blood test --timeout 120` **312/312**; `blood
build -o build/ontzip` → **11,666,019 B** sha256
`999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`; `selftest` 34/34; legacy
conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`); Python **46/46**;
`make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a`
14,992,040 B `6c2ec5b6…`); `make linux` ok (`build/ontzip-linux` 12,048,096 B static x86-64 ELF
sha256 `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`). Full conformance
matrix, red-team refresh, and x86-64 Linux runtime verification were not re-run for Wave 12A
(Wave 10 H2h / Wave 11A results remain the reference).


## Wave 11+12 H2i — final verification on main `6d85ab1` (`999bfd1d…`, 2027-01-01)

**Setup.** Verification-only pass on `main` `6d85ab1` = Wave 12A ONTC DNA-CM block codec on
Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8` / Wave 10 H2h
`3ecd996` (Blood v0.0.28). Final binaries: `build/ontzip` **11,666,019 B** sha256
`999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`; `build/ontzip-linux`
**12,048,096 B** static x86-64 ELF sha256
`cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `build/libontzip.dylib`
10,202,860 B `d540b3c6…`; `build/libontzip.a` 14,992,040 B `6c2ec5b6…`. Gates: `blood
check` ok; `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at
`src/cram/cram.blood:113`); `blood test --timeout 120` **312/312**; `selftest` 34/34; legacy
conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`); Python **46/46**;
`make lib-test` 13/13 (C smoke both libs, 15 exported symbols, 13 ctypes tests); `make linux`
ok. No product code changed in H2i; all timings below were measured on a shared host under
concurrent load (1-min load averages recorded per row) and are not comparable to quieter
Wave 12A/12B landing runs.

### VCF4 re-measured on the final build

`ontzip enc --codec vcf --threads 4 <vcf.gz> <out.ontz>` (32 MiB blocks, default),
`ontzip dec --threads 4 <out.ontz> /dev/null`, decoded SHA-256 streamed via `dec | shasum -a
256`; `/usr/bin/time -l`, load 24-32 during the run. Sizes and container SHA-256 values are
byte-identical to the Wave 12B landing numbers.

| Corpus | Container B | Container sha256 | Decoded SHA-256 | Enc real / user / sys (s) | Enc max RSS (MB) | Dec real / user / sys (s) | Dec max RSS (MB) |
|---|---:|---|---|---:|---:|---:|---:|
| GIAB HG001 happy | **20,599,877** | `47738bb6ca1b64f3…` | `de5edef1…` (= source) | 5.54 / 11.46 / 0.10 | 373.5 | 3.46 / 9.14 / 0.05 | 186.5 |
| HG002 SUP WF SV | **19,668,485** | `26cb077fd699cb1a…` | `787c06c9…` (= source) | 79.07 / 72.93 / 0.63 | 1,431.8 | 0.62 / 0.97 / 0.04 | 561.7 |
| HG002 SV Tier 1 v0.6 | **9,795,367** | `486b74d60273748e…` | `acb72e39…` (= source) | 30.98 / 34.96 / 0.25 | 731.6 | 0.55 / 0.91 / 0.02 | 269.7 |

Source raw SHA-256 streamed from the original `.vcf.gz` files matches the decoded SHA-256
for all three (`de5edef1…`, `787c06c9…`, `acb72e39…`). The Wave 12B landing comparison
(baseline Wave 11A vs Wave 12B) remains in the Wave 12B section above.

### Combined 16-member ONTC archive on the final tree

`corpus create experiments/ontc-v3/manifest.tsv ontc16.ontc --threads 12` on `999bfd1d…`
(16 members, 3 refs, `--block-size 8M` default, `--codec-block-size` default), `/usr/bin/time
-l`; load 5.52→15.62. Archive: **1,583,848,593 B** sha256
`90715720e24c6bc036662fd60197c5bf6e7963d46b719add320da00a62ef4444` (16 members, 3 refs,
174,194 chunks, 212 blocks: **153 raw, 31 zstd, 0 LZMA, 28 DNA-CM**; `unique` 1,772,234,106 B,
`dup_saved` 64,764,439 B, `chunk_refs` 182,502, `blocks_raw` 1,772,234,106 B, `blocks_comp`
1,583,315,462 B, metadata raw 1,957,271 / comp 533,035 B). Create: **1,393.82 s real /
4,313.63 s user / 17.50 s sys, max RSS 4,540,497,920 B**.

| archive (measured on) | bytes | sha256 | blocks (raw/zstd/LZMA/DNA-CM) | blocks_comp | metadata raw/comp | delta vs Wave 11B |
|---|---:|---|---|---:|---|---:|
| Wave 11B baseline (`2d1052a7…`) | 1,588,552,216 | `41e44ef4…` | 182 / 2 / 28 / 0 | 1,588,018,794 | 1,958,086 / 533,326 | — |
| Wave 11C (`7c402ac` + 11C) | 1,588,165,398 | `ad907ab8…` | 154 / 30 / 28 / 0 | 1,587,631,856 | 1,958,086 / 533,446 | −386,818 B |
| Wave 12A (`7c402ac` + 12A) | 1,585,502,696 | `19d4e285…` | 154 / 30 / 0 / 28 | 1,584,969,166 | 1,958,086 / 533,434 | −3,049,520 B (−0.1920%) |
| **H2i final tree (`6d85ab1`, `999bfd1d…`)** | **1,583,848,593** | `90715720…` | **153 / 31 / 0 / 28** | 1,583,315,462 | 1,957,271 / 533,035 | **−4,703,623 B (−0.2961%)** |

Delta vs Wave 12A archive = **−1,654,103 B (−0.1043%)**: VCF4 member content −1,647,269 B
(GIAB −1,957, SUP −971,485, Tier1 −673,827; the Wave 12B savings on the two SV VCFs and
GIAB), metadata raw −815 / comp −399 B, and block composition −6,435 B from re-chunked VCF4
content (one block moved raw→zstd; blocks_comp 1,584,969,166 → 1,583,315,462). The 28 DNA-CM
blocks, the 3 FASTA refs, BAM/BAM2 members (demo 30,126,526 B, normal 41,563,780 B, tumor
91,470,017 B), zymo 155,009,073 B, plasmid FASTQ 3,658,610 B, pod5 502,486,508 B, blow5
644,903,446 B, fast5 6,459,859 B and the CRAM recipe member are unchanged in size.

`corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **2,362.71 s real / 5,452.64 s user / 14.91 s sys, max RSS 2,366,062,592 B** (06:07:41Z→06:47:04Z, load 15.62→26.92).

Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 41.08 s real / 132.69 user / 0.75 sys / 1,463,517,184 B RSS at `--threads 12` (load 21.79→22.59) and 113.41 s / 113.08 / 0.25 / 394,100,736 B at `--threads 1` (load 22.59→11.15); `chr20.fna` (65,518,244 B) 11.31 s / 35.36 / 0.48 / 1,466,499,072 B at 12T (load 11.15→11.70) and 29.57 s / 29.43 / 0.09 / 393,428,992 B at 1T (load 11.70→10.78); SHA-256 `50c15bd3…` / `0ff3eab7…` = source.

Routed VCF/BED range reads (12 cases, load 10-24): all 12 byte-exact vs the original source file slice (4×64 KiB main ranges + 0+100 + 50,000,000+131072 + tail clamps 868 / 38,211 / 48,955 B + empty range 0 B `e3b0c442…` + 0+100); 0.17-1.43 s each, max RSS 57.5-346.8 MB. Full extracts streamed to SHA-256 for all 4 routed members match the source (`giab_hg001_happy.vcf.gz` 11.22 s / 359.6 MB RSS, `hg002_sup_wf_sv.vcf.gz` 4.53 s / 816.9 MB, `hg002_sv_tier1_v0.6.vcf.gz` 5.16 s / 305.9 MB, `chrom_acc_pba15156_pileup_A0.bed.gz` 8.96 s / 355.6 MB at `--threads 12`, load 6.75→7.58); full extracts of the 3 BAM members streamed to SHA-256 = source (`demo.bam` 271.30 s / 430.96 user / 1,257,865,216 B RSS, `demo_normal.bam` 233.47 s / 418.88 / 714,129,408 B, `demo_tumor.bam` 329.74 s / 623.29 / 918,110,208 B at `--threads 12`, load 7.58→2.39). BAM partial ranges (Wave 11B path) on the final archive: demo b3 211.76 s / 478.56 user / 770,293,760 B RSS (load 11.27→16.34); normal b0 227.71 s / 760.42 user / 476,299,264 B (load 16.34→15.54); tumor b3 412.72 s / 1,193.81 user / 690,667,520 B (load 15.54→43.91); demo boundary (blocks 0+1) 506.88 s / 752.93 user / 832,028,672 B (load 43.91→37.96); normal boundary 380.99 s / 686.42 user / 775,536,640 B (load 24.87→27.94); tumor boundary 395.94 s / 648.05 user / 1,145,143,296 B (load 27.94→11.09); demo empty 103.44 s / 103.14 user / 679,133,184 B (load 11.09→6.75); demo clamp 102.81 s / 102.56 user / 746,274,816 B (load 6.75→6.75). All 8 outputs byte-identical to the original `corpora/wave2/*.bam` slices (SHA-256 `1017f9a6…`, `941893a3…`, `f76bc4bc…`, `db391fa6…`, `ff5a79ec…`, `210a366a…`, `e3b0c442…`, `41f45e0c…`); bad requests (non-numeric offset/length, negative, missing member, 2^63 with len 0) fail cleanly rc=1-2. Note: the empty/clamp ranges take ~103 s single-thread CPU because `extract_range_ontz_bgzf` materializes the in-memory BAM reference from the ONTC ref member (`demo.fasta` 238 MB / `chr20.fna` 65 MB), which on the final tree are DNA-CM blocks (single-thread DNA-CM decode ~2.4 MB/s: 113.4 s for demo.fasta, 29.6 s for chr20.fna; LZMA in Wave 11B decoded in ~1.7 s). The range slice itself decodes only the overlapping BAM2 blocks; outputs are byte-exact. Wave 11B landing numbers were 86-330 s per range at load 4-26; H2i times are higher because of load 11-44 plus the DNA-CM ref decode.

Old-reader check on the final archive: Wave 10 H2h `bf2b6537…`, Wave 11A `86315f12…`, Wave
12B `4afd26f9…` and Wave 11B `2d1052a7…` binaries exit 1 for `corpus info` and `corpus
verify --threads 12` with `corpus: invalid: bad block table entry`; no crash, no partial
output.

### `--no-dna-cm` opt-out on the final build

`corpus create corpora/wave2/chr20.fna chr20_opt.ontc --threads 12 --no-dna-cm`: **14,324,590 B**
sha256 `51045106b8e05fdfb36ebeeb949899fbd3296afcdf9aae08aeb2aa5ae488ddf3`, 8 blocks **all
LZMA** (0 DNA-CM; `blocks_comp` 14,309,094 B); create 19.44 s real / 98.67 user / 0.46 sys /
1,263,435,776 B max RSS (load 24.72→25.31); `corpus verify --threads 12` OK 1 member (0.94 s
/ 1.28 / 0.01 / 79,593,472 B RSS); extract SHA-256 `0ff3eab7…` equals source. This is the
Wave 11C selection (zstd-19/LZMA only) with DNA-CM disabled; the archive is byte-identical
to the Wave 12A opt-out measurement (same size/sha256).

### Verification summary

- **Conformance:** Full conformance matrix fresh on `999bfd1d…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T05:44:21Z–07:36:30Z, merged 07:36:57Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped (explicit `--experiment` selection of the 70 runnable experiments; the 31 non-runnable discovery entries H2h listed as skipped are not part of this run), **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=999bfd1d…`; all 129 H2h entries present with identical decoded SHA-256 and only the 9 VCF4 size changes (3 experiments × GIAB/SUP/Tier1) plus 6 added `integrated-cli-bam2-1t`/`integrated-cli-bam2-ref-1t` entries (3 bam corpora each; +102 edge checks, +6 extra checks); see `docs/conformance/README.md` and `docs/conformance/results.json`.
- **Red-team:** fresh on `999bfd1d…`, `serious_total=0` (corrupt 16/28,616, fuzz 21/1,856,
  stream 22/22, cross_version 47/47, platform 38/38 with new `ontc_dna_cm`, `vcf4_side_streams`,
  `ontc_bam_range`, audit 46 probes 43 ok / 3 info / 0 defects with new `help_no_dna_cm`,
  `dna_cm_opt_out`, `corpus_range_overflow`); see `docs/REDTEAM_WAVE4.md` §13.14.
- **x86-64 Linux runtime:** GitHub Actions run 53097702144 (head `dba7c88`, 06:00:04Z–06:00:22Z):
  asset sha256 `cc915742…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK,
  legacy conformance 50/50, 9 byte-exact round-trips.
- **Quickstart:** **67/67 commands pass** (failures=0, 88.5 s; every size and SHA-256 matched the captured outputs; the `info` example now runs on `/tmp/ontz-qs/signal.ontz`; Python 46/46 tests).
- **Not re-run in H2i:** the legacy `experiments/redteam` suite; the Wave 4 suites above plus
  legacy conformance 50/50 cover its code paths. The Wave 12A/12B/11C/11B "not re-run" notes
  above are superseded by this section (full conformance, red-team, combined archive, Linux
  runtime and docs were all refreshed on `999bfd1d…`).

## Wave 14A — FQZ10 SME batch-16 quality MLP path (2027-01-01)

Integrates the frontier round 3 H1 PASS prototype into the production FQZ10 quality coder
(`src/ffi/fqz9_qual.c`). On Apple SME hosts (runtime gate `hw.optional.arm.FEAT_SME` on macOS;
`HWCAP2_SME` on Linux; `__aarch64__`-guarded, x86-64 stub) with an eligible model (2-layer MLP,
H=192, Hpad=192, nout 1..96, Dpad 4..640 multiple of 4) and inputs of at least 262,144 bases
and 64 reads, encode uses SME batch-16 MLP kernels (16-position batching per stream, per-worker
packed-weight scratch, row-88 fused FMA tail) and T = 16 x min(12, 2 x clamp(threads,1,16))
streams capped to `floor(n_reads/16)x16` and 255 (minimum 64): default `--threads 4` -> T=128
(8 workers), `--threads 6+` -> T=192 (12 workers), `--threads 2` -> T=64, `--threads 1` ->
canonical T=1. T>16 uses a deterministic LPT read assignment; T<=16 keeps the canonical
contiguous split. Non-SME hosts, ineligible models, and smaller inputs keep
T=clamp(threads,1,16) (default `--threads 4` -> T=4) and write byte-identical old containers.
Decode parses T=1..255, derives workers from the stored T, uses the SME batch path when T>=64
(or `ONTZIP_SME_T` forces a stream count) on an SME host with an eligible model, else the
canonical NEON/scalar fallback (T<=16 split pipeline; T>16 LPT + unsplit dynamic jobs).
`ONTZIP_SME=0` disables the SME path on encode and decode; `ONTZIP_SME_T=N` (16..255) forces a
stream count for experiments/tests. `src/fastq/nn_codec.blood` raises `NN_MAX_THREADS` 4 -> 16.

### Full gm24631_271.fastq.gz (246,637,171 raw B, 3,886 reads, 123,012,560 bases; SHA-256 `417e1b94...`)

Old baseline = h2i build `999bfd1d...`; measurement build `9fc32514...` (pre-rebase base
`b87af1e` + Wave 14A, 11,682,595 B). After rebasing onto `origin/main` `8a3ae9e` (Wave 13A
product changes outside fastq-nn), the final build `6e616b39...` (11,699,123 B) reproduced
the gm200 T=1..192 containers and the full gm T=128/T=192 containers byte-identically
(T=128 `829aac1a...`, 80.11 s / 177.76 user enc at load 25.8; T=192 `b1000b66...`, 78.24 s /
182.94 user at load 25.3; gm200 old-container and v2 decodes/encodes byte-identical), and
full gm decode was verified on `9fc32514...` (identical fastq-nn sources). `/usr/bin/time -l`,
input streamed `gzip -dc | enc`, decode piped to `shasum -a 256`. Host load 7.3-12.8 during
the `9fc32514...` measurement window (sibling wave load; wall times are load-sensitive, user
CPU is robust).

| Run | Container bytes | sha256 | real s | user s | sys s | max RSS B | load | decoded SHA-256 |
|---|---:|---|---:|---:|---:|---:|---|---|
| old baseline enc 4T (T=4) | 76,417,107 | `30bbdffc...` | 137.07 | 394.80 | 0.75 | 1,441,824,768 | 10.77->9.46 | - |
| new enc 4T (T=128) | **76,418,655** | `829aac1a...` | 43.71 | 158.85 | 0.28 | 1,501,102,080 | 7.31->10.19 | - |
| new enc 6T (T=192) | **76,419,465** | `b1000b66...` | 42.00 | 158.04 | 0.28 | 1,520,500,736 | 9.85->12.75 | - |
| old baseline dec 4T (T=4) | - | - | 124.14 | 415.73 | 0.52 | 1,595,621,376 | 9.57->7.09 | `417e1b94...` |
| new dec 4T on old T=4 container | - | - | 122.77 | 409.85 | 0.35 | 1,594,834,944 | 12.74->10.84 | `417e1b94...` |
| new dec 4T on T=128 | - | - | 44.87 | 157.34 | 0.28 | 1,618,952,192 | 12.75->9.58 | `417e1b94...` |
| new dec 4T on T=192 | - | - | 44.51 | 165.27 | 0.41 | 1,630,945,280 | 9.58->12.74 | `417e1b94...` |
| new dec 4T on T=128, `ONTZIP_SME=0` (NEON fallback) | - | - | 60.89* | 432.21* | 0.88* | 1,619,394,560* | 8.80->60.06* | `417e1b94...` |

\* Fallback decode measured on the pre-fix build `28a58c7d...` (identical code except the
`qdst` pointer guard; output byte-identical) during a host load spike to 60; its wall time is
not comparable to the 8-12 load rows. Old-baseline enc/dec were measured on the same h2i
binary `999bfd1d...` in the same window as the pre-fix new runs (new T=128 42.98 s / 159.94
user enc, 45.88 s / 160.38 user dec; T=192 36.55 s / 154.78 user enc, 40.90 s / 163.35 user
dec); the `9fc32514...` follow-up rows are from the second run, except the fallback row noted
with *.

Speedups (same-window h2i baseline vs `9fc32514...` measurement build): encode T=128 **3.19x wall** (137.07 ->
43.71 s) and **2.49x user CPU** (394.80 -> 158.85 s); T=192 **3.26x wall** / **2.50x user**
(42.00 s / 158.04 s). Decode T=128 **2.77x wall** (124.14 -> 44.87 s) and **2.64x user**
(415.73 -> 157.34 s); T=192 **2.79x wall** / **2.52x user** (44.51 s / 165.27 s). Old T=4
container decode is unchanged (122.77 s / 409.85 user vs old 124.14 / 415.73; SHA match).
T=192 is not consistently faster than T=128 under load (first pre-fix window: 36.55 vs 42.98 s
enc, 40.90 vs 45.88 s dec; final window: 42.00 vs 43.71 s enc, 44.51 vs 44.87 s dec, user CPU
slightly higher for T=192 dec), so the default stays T=128; `--threads 6+` selects T=192 at
+810 B.

Size trade-off: T=128 is **+1,548 B (+0.0020%)** vs the old container, T=192 **+2,358 B
(+0.0031%)**; bits/base 4.96980 -> 4.96990 (T=128) / 4.96996 (T=192); decoded SHA-256 equals
raw for every archive. Peak RSS rises 59.3 MB (+4.1%) for T=128 encode and 23.3 MB (+1.5%)
for T=128 decode; T=192 +78.7 MB enc / +35.3 MB dec.

### gm200 fixture (15,057,575 raw B, 200 reads, 7,513,040 bases; SHA-256 `e282f9d8...`)

Container sizes and SHA-256 (decode SHA `e282f9d8...` match for all): T=128/T=192, old T=4
and v2 were re-verified byte-identically on final build `6e616b39...`; T=1/T=16/T=64 were
measured on the pre-rebase Wave 14A builds with identical fastq-nn sources. T=1 5,033,570 B
`62b5b78b...`; T=4 5,033,608 B `f85b07f2...` (byte-identical old baseline); T=16 5,033,759 B
`9e634c9f...`; T=64 5,034,360 B `c66f2ff9...`; T=128 5,035,156 B `6a8e35f0...`; T=192
5,035,956 B `0d1eab35...`. T=16 SME (`ONTZIP_SME_T=16`) and canonical
T=16 (`ONTZIP_SME=0 --threads 16`) containers are byte-identical (`9e634c9f...`). Old h2i
binary `999bfd1d...` decodes T=16 and old T=4 containers byte-exact and rejects T=128 cleanly
(exit 1, `ontzip: codec error: CodecError.Invalid { reason: fastq-nn quality decode }`).
`9fc32514...` gm200 timings at load 47.9 (heavy sibling load; noisy): T=128 enc 3.10 s real /
10.39 user / 1,028,767,744 B RSS; T=192 enc 2.91 s / 11.02 user / 1,036,926,976 B; decode
3.04-3.36 s.

### Zymo and 16S (measurement build `9fc32514...`, default `--threads 4` -> T=128 on SME host)

| Corpus | Raw bytes | Old container (bytes / sha256) | New T=128 container (bytes / sha256) | Delta | New enc (real/user/sys, RSS) | New dec (real/user/sys, RSS) | Decoded SHA-256 |
|---|---:|---|---|---:|---|---|---|
| zymo_gut_200k.fastq.gz | 711,760,223 | 155,009,073 / `547c9b03...` | **155,010,632** / `548bb553...` | +1,559 B (+0.0010%) | 77.74 / 346.57 / 0.56 s, 2,566,602,752 B (load 30.29->14.39) | 91.35 / 366.74 / 0.79 s, 2,841,165,824 B (load 14.39->10.28) | `4fb5bda6...` = raw |
| bact_16s_barcode05.fastq | 1,039,248,644 | 270,169,721 / `e2e2e5da...` | **270,171,281** / `dc859bd0...` | +1,560 B (+0.0006%) | 144.51 / 612.43 / 0.83 s, 3,164,127,232 B (load 10.28->8.87) | 160.27 / 628.33 / 1.07 s, 3,615,047,680 B (load 8.87->9.60) | `d8ea3349...` = raw |

Old container bytes/sha256 are the pre-Wave-14A baseline (unchanged on non-SME hosts /
`ONTZIP_SME=0`); old-baseline same-window timings were measured on gm24631 (above) and gm200,
not repeated on zymo/16S. New zymo/16S CLI throughput: 9.16 / 7.19 MB/s encode. RSS increase
vs older docs (2.04 / 2.63 GB enc, 2.34 / 3.13 GB dec) is ~+0.5 GB on zymo/16S; same-build
old-baseline RSS was not measured separately.

### FQZ9 v2 (random access)

gm200 v2 (`--random-access --threads 4`) old vs new: both 5,079,798 B sha256
`aa836fe4...`, byte-identical (v2 chunks contain <64 reads -> canonical T=4; re-verified on
final `6e616b39...`). Full gm24631 v2 on measurement build `9fc32514...`: **77,933,887 B**
sha256 `c94f1bb6...` (old baseline 77,933,887 B; v2 chunk
read counts are ~32 <64 so the SME gate keeps canonical T=4; size unchanged), enc 120.28 s
real / 384.80 user / 0.37 sys / 1,381,302,272 B RSS (load 10.84->6.88).

### Byte-exactness and compatibility evidence

- `blood test`: 314/314 including new `fastq-nn SME batch stream path round-trip and
  cross-decode` (192 reads x 2,048 bases = 393,216 bases; `--threads 4` T=128 on SME / T=4
  non-SME; cross-decodes T=1 archive; asserts T=4 or 128) and `fastq-nn quality section T
  parser cap 255` (T=0 -> -2; T=17 and T=255 accepted -> -6 on zero-length streams).
- Cross-decode matrix on gm200/full gm: new build decodes old T=1/T=4/T=16 containers;
  `ONTZIP_SME=0` decodes T=64/T=128/T=192 containers (NEON/scalar fallback) with raw SHA-256
  match; old h2i build decodes T=4/T=16 containers and rejects T=128 cleanly; T=16 SME vs
  canonical byte-identical; v2 gm200 byte-identical.
- Gates on final build `6e616b39...` (rebased onto `8a3ae9e`): `blood check` ok; `blood lint`
  0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`);
  `blood test --timeout 120` **316/316** (314 + 2 new Wave 14A tests; 313/316 without the
  pod5 corpus hardlink, i.e. the 3 corpus-dependent pod5 tests fail only when
  `corpora/chrom_acc_576.pod5` is absent); `selftest` 34/34; `tools/legacy_conformance.py
  --bin build/ontzip` **50/50** (16 legacy, 34 current; fixtures refreshed for `6e616b39...`);
  Python **46/46** (`Ran 46 tests ... OK`, skipped=25 optional-dependency tests); `make
  lib-test` 13/13 (15 exported symbols; `build/libontzip.dylib` 10,219,436 B `84a60708...`,
  `build/libontzip.a` 15,013,008 B `871d82cd...`, `include/libontzip.h` 12,370 B `b4d57643...`);
  `make linux` ok (`build/ontzip-linux` 12,054,688 B static x86-64 ELF sha256
  `afb33070...`). Full conformance matrix and red-team suites were not re-run for Wave 14A
  (superseded by the Wave 13+14 H2j final verification; see the Current build block above and
  `docs/RESULTS.md`).

## Wave 14B — BAMZ v6 6 MiB default block size + SME batch worker policy (2027-01-01)

Base `origin/main` `3e25cad` (Wave 14A FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e`
on Wave 13C `b87af1e` on H2i-verified `8e58609`; Blood v0.0.28). `build/ontzip` **11,699,123 B** sha256 `846289b729788c7bd3bd551674852a62136b9c55204fed88bad6128104c350a6`, `build/ontzip-linux`
**12,054,816 B** static x86-64 ELF sha256 `3b53e1e7cbbe81cee62d8e4af1e9c807d792b35d9b00bc794ae59f85c6f9ada3`. BAMZ v6 (`--codec bam2`) default
block size changed from 32 MiB effective to **6 MiB** (`DEFAULT_BAM2_BLOCK = 6_291_456`;
explicit `--block-size` honored verbatim; `--profile max`/`archive` explicitly 32 MiB; ONTC
BAM2 members follow the default). SME batch decode worker count is
`nw = clamp(ceil(nblocks / 16), 2, nt)`.

### Tumor block-size sweep (`demo_tumor.bam`, raw 382,070,490 B, decoded SHA-256 `a1258890…`)



| Block size | Blocks | Container bytes | Δ vs 32 MiB | 4T enc real / user (s) | 12T enc real / user (s) | 4T dec real / user (s) | 4T MB/s | 4T instr / cycles (T) | 12T dec real / user (s) | 12T MB/s | 12T instr / cycles (T) | Load (4T dec / 12T dec start) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 32M | 12 | 91,470,017 | +0 (+0.0000%) | 161.40 / 527.67 | 85.34 / 788.90 | 338.38 / 665.75 | 1.129 | 4.956 / 2.087 | 321.91 / 625.38 | 1.187 | 4.956 / 2.006 | 14.2 / 9.9 |
| 16M | 23 | 91,506,401 | +36,384 (+0.0398%) | 142.09 / 518.01 | 84.85 / 752.86 | 273.91 / 475.41 | 1.395 | 3.969 / 1.546 | — | — | — | 6.0 / — |
| 12M | 31 | 91,525,134 | +55,117 (+0.0603%) | 135.97 / 505.02 | 87.27 / 755.21 | 264.80 / 515.31 | 1.443 | 3.754 / 1.648 | — | — | — | 19.5 / — |
| 8M | 46 | 91,559,179 | +89,162 (+0.0975%) | 136.52 / 516.11 | 81.69 / 772.69 | 198.46 / 578.01 | 1.925 | 3.743 / 1.775 | — | — | — | 9.2 / — |
| 6M | 62 | 91,593,234 | +123,217 (+0.1347%) | 134.64 / 515.15 | 86.46 / 791.94 | 164.81 / 590.50 | 2.318 | 3.758 / 1.786 | 135.07 / 524.70 | 2.829 | 3.758 / 1.637 | 7.6 / 4.0 |
| 4M | 92 | 91,643,134 | +173,117 (+0.1893%) | 132.87 / 513.76 | 78.83 / 795.90 | 178.47 / 634.43 | 2.141 | 3.984 / 1.896 | 121.31 / 626.85 | 3.150 | 3.749 / 1.882 | 9.6 / 4.7 |


### Normal and demo (32 MiB baseline vs 6 MiB default, 4T/12T)



| Corpus | Block size | Blocks | Container bytes | Δ vs 32 MiB | 4T enc real / user (s) | 12T enc real / user (s) | 4T dec real / user (s) | 4T MB/s | 12T dec real / user (s) | 12T MB/s | Decoded SHA-256 |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| normal | 32M | 5 | 41,563,780 | +0 (+0.0000%) | 83.07 / 214.63 | 59.94 / 238.36 | 210.15 / 397.59 | 0.778 | 211.42 / 399.86 | 0.773 | `656f95f8b735…` |
| normal | 6M | 27 | 41,653,647 | +89,867 (+0.2162%) | 59.86 / 220.49 | 36.61 / 347.89 | 85.89 / 169.41 | 1.904 | 86.08 / 169.71 | 1.899 | `656f95f8b735…` |
| demo | 32M | 4 | 30,126,526 | +0 (+0.0000%) | 55.89 / 175.38 | 55.47 / 175.99 | 188.88 / 369.56 | 0.680 | 166.41 / 324.15 | 0.772 | `cdb6ed56e3f7…` |
| demo | 6M | 21 | 30,208,111 | +81,585 (+0.2708%) | 51.71 / 184.43 | 42.90 / 275.57 | 68.39 / 131.65 | 1.879 | 68.32 / 131.50 | 1.881 | `cdb6ed56e3f7…` |


### Worker-policy A/B (old binary `999bfd1d…` on the same containers)



| Corpus | Block size | Threads | New policy nw | New dec real / user (s) | Old policy nw | Old dec real / user (s) | New wall vs old | New vs old instr / cycles (T) | Old decoded SHA match |
|---|---|---:|---:|---:|---:|---:|---:|---|---|---|
| tumor | 12M | 4T | 2 | 264.80 / 515.31 | 4 | 188.54 / 713.16 | 0.71× | 3.754 / 1.648 vs 4.455 / 2.183 | True |
| tumor | 6M | 4T | 4 | 164.81 / 590.50 | 4 | 140.95 / 524.54 | 0.86× | 3.758 / 1.786 vs 3.759 / 1.608 | True |
| tumor | 6M | 12T | 4 | 135.07 / 524.70 | 12 | 172.81 / 1676.01 | 1.28× | 3.758 / 1.637 vs 5.183 / 5.507 | True |
| tumor | 4M | 12T | 6 | 121.31 / 626.85 | 12 | 140.00 / 1208.01 | 1.15× | 3.749 / 1.882 vs 4.451 / 3.910 | True |
| normal | 6M | 12T | 2 | 86.08 / 169.71 | 12 | 142.66 / 1572.94 | 1.66× | 1.672 / 0.605 vs 3.181 / 5.267 | True |
| demo | 6M | 12T | 2 | 68.32 / 131.50 | 12 | 123.06 / 1349.55 | 1.80× | 1.220 / 0.459 vs 2.509 / 4.517 | True |


### Compatibility and verification

Old binary `build/ontzip-baseline` (`999bfd1d…`) decoded every new 6 MiB container byte-exactly: tumor 12M 4T (188.54 s, decoded SHA match); tumor 6M 4T (140.95 s, decoded SHA match); tumor 6M 12T (172.81 s, decoded SHA match); tumor 4M 12T (140.00 s, decoded SHA match); normal 6M 12T (142.66 s, decoded SHA match); demo 6M 12T (123.06 s, decoded SHA match); plus the new default `sample.bam2.ontz` (`4af67696…`, 6,291,456 header) -> raw sample BAM `606ca21c…`. The new binary decoded every historical 32 MiB container byte-exactly: tumor 32M 4T (338.38 s, decoded SHA match); tumor 32M 12T (321.91 s, decoded SHA match); normal 32M 4T (210.15 s, decoded SHA match); normal 32M 12T (211.42 s, decoded SHA match); demo 32M 4T (188.88 s, decoded SHA match); demo 32M 12T (166.41 s, decoded SHA match). Explicit `--block-size 32M` on the new build reproduces the pre-Wave-14B containers byte-for-byte (tumor `edb4dbbc…` 91,470,017 B, normal `662cc3ed…` 41,563,780 B, demo `5e95373f…` 30,126,526 B; `sample.bam2.ontz` `e1cd24d3…`).

### ONTC 16-member archive delta

16-member ONTC archive created on the rebased final build `846289b7…` from `experiments/ontc-v3/manifest.tsv` (sha256 `c62a6d49…`, `corpus create ... --threads 12`): **1,584,145,154 B** sha256 `d3d94ace3c9eea359dabf966dde0be81394705db385debe96ab174220523455d`, 16 members, 3 refs, 174,436 chunks (+242), 212 blocks; `unique_bytes` 1,772,531,122 B, `dedup_saved` 64,764,439 B, `blocks_raw` 1,772,531,122 B, `blocks_comp` 1,583,611,558 B, metadata raw 1,958,481 / comp 533,500 B; create **821.18 s real / 3,404.49 s user / 24.11 s sys, max RSS 4,720,197,632 B**. Delta vs H2i archive 1,583,848,593 B sha256 `90715720…` = **+296,561 B (+0.0187%)**: BAM2 member content +294,669 B (demo +81,585 / normal +89,867 / tumor +123,217), zymo FQZ10 member content +2,347 B raw (155,011,420 B at Wave 14A T=192 vs 155,009,073 B old; +1,427 B compressed, 920 B zstd savings), metadata comp +465 B (raw +1,210 B for 242 extra chunks; blocks_comp +296,096 B). `corpus info` (new build) rc=0, 16 members; old reader `999bfd1d…` `corpus info` rc=0 and `corpus extract demo.bam` rc=0, output 69,977,139 B sha256 `c48afe5d…` = source (224.93 s real / 1,447.44 user / 4.49 sys / 1,258,668,032 B RSS at `--threads 12`). Full `corpus verify` was not re-run for Wave 14B.

### Gates

`blood check` ok; `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`); `blood test --timeout 120` **317/317** (314 base + 2 Wave 14A + the new BAMZ v6 default test); `blood build -o build/ontzip` -> `build/ontzip` **11,699,123 B** sha256 `846289b729788c7bd3bd551674852a62136b9c55204fed88bad6128104c350a6`; `./build/ontzip selftest` **34/34**; legacy conformance **50/50** (16 legacy, 34 current; refreshed `docs/conformance/legacy_fixtures.{json,md}` for `846289b7…`); `make lib-test` **13/13** (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`; `include/libontzip.h` 12,370 B `b4d57643…` unchanged); Python **46/46**; `make linux` ok (`build/ontzip-linux` **12,054,816 B** static x86-64 ELF sha256 `3b53e1e7…`). Final build `846289b7…` reproduces the measured BAMZ v6 default container bytes (2-block slice sha `8fb8629d…`; ONTC member content bytes match 91,593,234 / 41,653,647 / 30,208,111 B).

Full narrative and rejected alternatives are in `docs/EXPERIMENTS.md` Wave 14B and
`docs/RESULTS.md`; the mechanism is in `docs/PLATFORM.md` §36 and `docs/SPEC.md` Wave 14B.
The conformance matrix (`docs/conformance/results.json`, `leaderboard.md`) was refreshed in
the Wave 13+14 H2j final verification on `846289b7…` with the 6 MiB BAMZ v6 and T=128 FQZ10
defaults; see the Current build block above, `docs/conformance/README.md` and `docs/RESULTS.md`.

## Wave 15B — ONTC DNA-CM2 block codec (B4 cm_dna) (2027-01-02)

Base `27519fc` (Wave 15A FQZ9 v3 reference-relative fastq-nn on Wave 13+14 H2j final verification on `b2fbcf1`; Blood v0.0.28); landed on `main` `1fb261e` (`84b3046` merged onto Wave 15A H2k `161ed44`). Author measurements below were taken on the pre-rebase Wave 15B build `ae025b14…` (codec code unchanged on the combined final build `ff280bc8…`); H2k independently verified the combined final build `ff280bc8…` (gates, full conformance matrix, red-team, 16-member archive re-create, Linux Actions run, QUICKSTART; see `docs/RESULTS.md` Wave 15B H2k).
Adds append-only ONTC v2 block codec `BLOCK_DNA_CM2 = 4` (`src/ffi/dnacm.c`), a port of the
B4 `cm_dna` context-mixing model (mask-aware skipnon, 3 logistic mixers, 2 APM/SSE stages,
`hbits24` hashed states, 16/24-mer verified match model), selected for DNA candidate blocks
≥1 MiB (`DNA_CM2_MIN_BLOCK = 1_048_576`); codec 3 remains for <1 MiB candidates and decoding
old archives. Measurements below on the pre-rebase Wave 15B build ae025b140f187180d0a957485c49fb59a6820e15a12d8be079bd6a07b449bc44 (codec code unchanged on the combined final build `ff280bc8…`; host load noted; sibling lanes ran on the same host during parts of the measurement window).

### Block-level result on the 28 DNA blocks (blocks 0–27; raw 235,054,547 B; ACGT 234,089,323)

| Metric | Codec 3 (Wave 12A) | Codec 4 (Wave 15B) | Delta |
|---|---:|---:|---:|
| 28 blocks payload | 50,827,639 B | **50,462,587 B** | **−365,052 B (−0.7182%)** |
| bits / ACGT base | 1.737034 | **1.724558** | −0.012476 |
| blocks 0–7 payload | 14,113,770 B | 14,017,427 B | −96,343 B (−0.6826%) |
| blocks 8–27 payload | 36,713,869 B | 36,445,160 B | −268,709 B (−0.7319%) |
| per-block saving | — | 8,836–17,573 B | 0.4767%–1.4114% (28/28 smaller) |

Codec-4 output is byte-identical to B4 `bin/cm_dna` on all 28 blocks (`cmp` ok=28 bad=0,
50,462,587 B) and on both KATs (4096 ACGT seed 424242 → 1041 B sha256 `1f0d8a26…`; mixed
3000 B → 344 B sha256 `a240947e…`).

### 2-member FASTA archive (`chr20.fna` + `demo.fasta`, default 8 MiB blocks, `--threads 12`)

| Metric | Old writer (codec 3) | New writer (codec 4) | Delta |
|---|---:|---:|---:|
| Archive bytes | 50,856,226 | **50,491,347** | **−364,879 B (−0.7175%)** |
| Archive SHA-256 | `60dd1aa4…` | `6f894ffc…` | — |
| blocks_comp | 50,801,719 | 50,436,840 | −364,879 B |
| metadata raw / comp | 157,233 / 54,411 | 157,233 / 54,411 | 0 |
| create real / user / sys | 76.42 / 503.62 / 1.57 s | 139.73 / 571.82 / 3.25 s | — |
| create max RSS | 4,689,903,616 B | 3,271,294,976 B | — |

Extraction round-trips (SHA-256 = source): new archive `chr20.fna` 12T 18.83 s / 35.38 user / 1.85 GB RSS (cap-2 build; cap-3 build 30.37 s / 52.34 user / 2.73 GB at load 12–26), 1T
36.60 s / 36.37 user / 0.93 GB RSS (cap-2 build); `demo.fasta` 12T 85.97 s / 165.43 user / 1.85 GB RSS (cap-2 build; cap-3 build 90.43 s / 168.03 user / 2.73 GB at load 12–26), 1T 207.75 s / 189.11 user / 0.46 sys /
925,876,224 B. Old binary on the old archive: `chr20.fna` 12T 8.06 s / 28.91 user / 1.46 GB
RSS, `demo.fasta` 12T 33.59 s / 114.09 / 1.46 GB; new binary on the old archive matched
SHAs/timings (8.24 s, 33.23 s).

### Block layout vs single-block persistence (`--no-lzma`; decimal byte `--block-size`)

| Corpus | Layout | Archive bytes | Payload bytes | Create real / user / RSS | Extract | Range 64 KiB |
|---|---|---:|---:|---|---|---|
| chr20.fna | 8 × 8 MiB | 13,434,532 | 13,419,019 | 25.34 s / 104.98 s / 3.30 GB | 12T 19.91 s / 42.63 user / 2.73 GB (cap-3 build, load ~6–10; cap-2 build 18.83 s / 35.38 user / 1.85 GB on the same 8 blocks via fa2.ontc); 1T 36.60 s / 36.37 user / 0.93 GB (cap-2 build, fa2.ontc chr20 member = same 8 blocks) | 5.99 s / 0.90 GB |
| chr20.fna | 1 × 64 MiB | **13,289,131** | 13,273,733 | 140.56 s / 137.26 s / 1.17 GB | 1T 48.08 s / 47.91 s / 1.03 GB | 46.99 s / 1.03 GB |
| demo.fasta | 28 × 8 MiB | 50,588,560 | 50,534,212 | 102.01 s / 378.92 s / 3.51 GB | not measured* | not measured* |
| demo.fasta | 1 × 240 MiB | 49,479,221 | 49,425,263 | 413.60 s / 362.11 s / 3.85 s / 1.66 GB | not measured* | not measured* |

Single-block persistence saves 145,401 B (−1.0823%) on chr20 and 1,109,339 B (−2.1929%) on
demo.fasta, but loses block-level parallelism in both directions (create 5.55× slower on
chr20 and 4.05× slower on demo; extraction and range must decode the whole block). Old
codec-3 chr20 archive reference: 13,527,201 B (B4); new 8-block −92,669 B (−0.6851%), single
block −238,070 B (−1.760%). Both chr20 range outputs and extracts are byte-exact vs source;
the demo-only extract/range runs were aborted under host load 27 (sibling lanes), and decode
cost scales with block bytes (chr20 single block 64.4 MB: 48.08 s / 47.91 user / 1.03 GB →
~175 s for demo's 235 MB block, the same cost as a single-block range).

### 16-member archive (`experiments/ontc-v3/manifest.tsv`, `--threads 12`)

**Re-created on the combined final build in H2k:** **1,583,780,097 B** sha256 `f06553d51c8909e81eb6616a64ce6fda468a4059391ecf5c9a19a2cdeb565d1b` (create 910.34 s real / 3,472.54 user / 11.56 sys, max RSS 4,182,261,760 B; `corpus verify --threads 12` rc 0, `verify: OK (16 members)`, 768.80 s / 2,557.40 user / 5.87 sys, max RSS 3,253,960,704 B; 16/16 member SHA-256 = source). Delta vs baseline H2j archive 1,584,145,154 B `d3d94ace…` = **−365,057 B** = −365,052 B DNA blocks (28 blocks codec 3 → codec 4, 50,827,639 → 50,462,587 B, per-block −17,573..−8,836 B) + −5 B metadata comp (533,500 → 533,495 B; metadata raw 1,958,481 B unchanged). 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM2; `blocks_comp` 1,583,246,506 B; block-table comparison: all 212 block raw_len/CRC identical, 184 non-DNA payloads byte-identical, metadata prefix before block table identical; routed range tests 12/12 VCF/BED + 8/8 BAM PASS and 7/7 full extracts SHA-256 = source. Old 15A binary `55fbf510…` rejects the codec-4 archive cleanly (`corpus info`/`verify`/`extract` rc 1 `corpus: invalid: bad block table entry`, no output); new binary decodes the baseline H2j codec-3 archive byte-exactly (`chr20.fna` 12T 9.52 s, `demo.fasta` 12T 35.75 s, SHA-256 = source) and extracts the new archive byte-exactly (`chr20.fna` 12T 21.49 s / 1.85 GB RSS, 1T 39.83 s / 0.93 GB; `demo.fasta` 12T 78.71 s / 1.85 GB, 1T 152.37 s / 0.93 GB; load-confounded).

### Gates

`blood check` ok; `blood lint` 0 findings plus the pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`; `blood test --timeout 120` **322/322** passed, 0 failed, 0 timeouts, 86 s at host load 2.5–4.9 (322 tests = 317 base + 4 Wave 15A + 1 Wave 15B); `blood build -o build/ontzip` -> **11,782,275 B** sha256 `ff280bc8…`; `./build/ontzip selftest` 34/34; legacy conformance **50/50** (16 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}` refreshed for `ff280bc8…`); Python **46/46** (3.114 s; 25 skipped without pod5 corpus); `make lib-test` 13/13 (`build/libontzip.dylib` 10,285,676 B `35453c8a…`, `build/libontzip.a` 15,133,896 B `4d89b63d…`); `make linux` ok (`build/ontzip-linux` 12,141,856 B static x86-64 ELF sha256 `ea16cc2b…`). H2k independently re-ran the full gates, full conformance matrix (70 experiments / 135 entries, 0 failures, 0 skipped, 2,011/2,011 edges, 72/72 extra, all container sizes and decoded SHA-256 identical to Wave 15A/H2j), full red-team (`serious_total=0`, platform 41/41 probe results with the new `ontc_dna_cm2` probe, audit 47 ok / 1 info), re-created the 16-member archive, verified x86-64 Linux runtime on GitHub Actions run 53266818886, and re-ran QUICKSTART (67/67 commands, failures=0); see `docs/RESULTS.md` Wave 15B H2k and `docs/REDTEAM_WAVE4.md` §13.18.
