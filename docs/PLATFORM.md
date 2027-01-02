# ONTZ Platform & Ecosystem Layer (Wave 2B/2C, integrated)

Current build (Wave 15D H2k final verification on `main` `c4fa0a4` = structured FASTQ header codec (FQZ10/FQZ9 header flags bit 2 typed-column, bit 3 raw-zstd UUID-header fallback) + structured BLOW5 metadata (B5Z2/B5Z3 inner version 4) (`e7b0d4c` merged onto Wave 15B H2k `9b1933f`) on Wave 15B ONTC DNA-CM2 block codec `BLOCK_DNA_CM2 = 4` (`84b3046` merged onto Wave 15A H2k `161ed44`) on Wave 15A FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28): `build/ontzip` **11,931,395 B** sha256 `36f2971395984dd69923bf89773ddffb3e762b020ce139ae5e174db5d0138237`, `build/ontzip-linux` **12,276,832 B** static x86-64 ELF sha256 `0fdccaf2ab829de85d5ffd9db3f94d6e555a625c7796a6b2666c15ede82e3271`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **328/328** (0 failures, 0 skipped, 0 timeouts, 92 s, host load 2.7–5.8; 328 tests = 322 Wave 15B + 6 Wave 15D), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `36f29713…`), Python **46/46** (3.090 s; 25 skipped without pod5 corpus), `make lib-test` 13/13 (`build/libontzip.dylib` 10,467,404 B `1f9c13fb…`, `build/libontzip.a` 15,462,400 B `8c3152e9…`), `make linux` ok. Adds FQZ9/FQZ10 header-section flags bit 2 structured typed-column (legacy tokenized bit 1 decode-only) and bit 3 raw-zstd UUID-header fallback: FQZ10 no-ref now encodes heterogeneous UUID-headered FASTQ (hg002 10,782,077 → 4,930,925 B), sizes gm 76,418,655 → **76,398,740 B** (−19,915 B), zymo 155,010,632 → **153,543,279 B** (−1,467,353 B), 16S 270,171,281 → **269,986,436 B** (−184,845 B), v2 gm 77,933,887 → **77,919,792 B** (−14,095 B); FQZ9 v3 mode 0 uses the same header section. Adds structured BLOW5 metadata (B5Z2/B5Z3 inner version 4, typed-column format 1, emitted only when strictly smaller than `zstd_best2(12,19)` of `meta_raw`, else version 2/3 byte-identically): UHR B5Z2 655,761,223 → **655,480,870 B** (−280,353 B), UHR B5Z3 644,903,446 → **644,623,093 B** (−280,353 B). 16-member archive re-created on the combined build: **1,583,113,580 B** sha256 `dd90b38b1cfef6217117cce8a44263426776c2a1c323907141c86157f0fe8995` (174,254 chunks, 211 blocks: 150 raw, 33 zstd, 0 LZMA, 28 DNA-CM2; −666,517 B (−0.0421%) vs Wave 15B H2k 1,583,780,097 B `f06553d5…`, −1,031,574 B (−0.0651%) vs baseline 1,584,145,154 B `d3d94ace…`); verify OK 16/16; plasmid_basecalls routing unchanged (`fastq-cons`); old binaries reject new payload formats cleanly (`fastq header` / `Unknown frame descriptor`), new binary decodes old 15B and baseline H2j archives byte-exactly. Full conformance matrix fresh on `36f29713…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T09:54:01Z–2027-01-02T12:21:06Z, merged 2027-01-02T12:34:47Z, host load 1.9–8.0 at window boundaries, spikes to 17–51 during concurrent archive/range checks, load-confounded): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=36f29713…`; all 135 Wave 15B entries present with identical decoded SHA-256, and only 12 container sizes reduced — the four FQZ10 no-ref entries (gm 76,418,655 → 76,398,740 B, zymo 155,010,632 → 153,543,279 B, 16S 270,171,281 → 269,986,436 B, v2 gm 77,933,887 → 77,919,792 B), the two UHR BLOW5 entries (B5Z3 644,903,446 → 644,623,093 B, B5Z2 655,761,223 → 655,480,870 B), and the six fastq-cons 1t/4t entries from the same shared structured header section (gm 81,856,090 → 81,837,569 B, 16s 304,824,907 → 304,722,400 B, zymo 168,120,059 → 166,825,140 B); all other 123 containers byte-identical, all 135 decoded SHA-256 values identical to Wave 15B H2k; see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `36f29713…` (2027-01-02T09:38:33Z–2027-01-02T09:47:46Z, 553 s, host load 1.6–2.9; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **43/43** probe results (41 Wave 15B probes + new `fqz10_structured` and `blow5_meta_v4` probes: 34 + 27 crafted mutations → 61 clean_fail / 0 accepted / 0 crash, flag bits 2/3 and v3 structured, B5Z2/B5Z3 v4 metadata, v2 fallback byte-identical 4/4, old-15B-binary rejection, old tokenized/v2/v3 archive decode), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.19). x86-64 Linux runtime verified on GitHub Actions run 53282123462 (head `de7f521d`, asset sha256 `0fdccaf2…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 63.3 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A/15B/15D changes).

Earlier build (Wave 15B H2k final verification on `main` `1fb261e` = ONTC DNA-CM2 block codec `BLOCK_DNA_CM2 = 4` (`84b3046` merged onto Wave 15A H2k `161ed44`) on Wave 15A FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28): `build/ontzip` **11,782,275 B** sha256 `ff280bc80a7b5d3647b9e5174e55ab88f2c9c853855f7f5bfa9adf92f8a571f3`, `build/ontzip-linux` **12,141,856 B** static x86-64 ELF sha256 `ea16cc2beeb3727cb610a5c8d1552a4fb8852d33c0eea9cb7bb7eeba5b5f5a59`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **322/322** (0 failures, 0 timeouts, 86 s, host load 2.5–4.9; 322 tests = 317 base + 4 Wave 15A + 1 Wave 15B), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `ff280bc8…`), Python **46/46** (3.114 s; 25 skipped without pod5 corpus), `make lib-test` 13/13 (`build/libontzip.dylib` 10,285,676 B `35453c8a…`, `build/libontzip.a` 15,133,896 B `4d89b63d…`), `make linux` ok. Adds append-only ONTC v2 block codec `BLOCK_DNA_CM2 = 4` (`src/ffi/dnacm.c`) for DNA/FASTA candidate blocks ≥1 MiB (`DNA_CM2_MIN_BLOCK = 1_048_576`), a port of the B4 `cm_dna` context-mixing model (mask-aware skipnon, 3 logistic mixers, 2 APM/SSE stages, `hbits24`, 16/24-mer verified match model) with `DNA2_MAX_INFLIGHT = 2` (pthread gate; ~1.75 GB for two 873 MB model instances); codec 3 retained for <1 MiB candidates and old archives; old readers reject codec 4 cleanly (`corpus: invalid: bad block table entry`). 28 DNA blocks 50,827,639 → **50,462,587 B** (−365,052 B, −0.7182%), 1.737034 → 1.724558 bits/ACGT, all 28 smaller; 2-member FASTA archive 50,856,226 → **50,491,347 B** (−364,879 B, −0.7175%). 16-member archive re-created on the combined build: **1,583,780,097 B** sha256 `f06553d51c8909e81eb6616a64ce6fda468a4059391ecf5c9a19a2cdeb565d1b` (16 members, 3 refs, 174,436 chunks, 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM2; `blocks_comp` 1,583,246,506 B, metadata raw 1,958,481 / comp 533,495 B; −365,057 B vs baseline 1,584,145,154 B `d3d94ace…` = −365,052 B DNA blocks + −5 B metadata comp; 184 non-DNA block payloads byte-identical, metadata prefix before block table identical; create 910.34 s real / 3,472.54 user / 11.56 sys, max RSS 4,182,261,760 B; verify OK 16/16 768.80 s / 2,557.40 user / 5.87 sys, max RSS 3,253,960,704 B; old 15A binary `55fbf510…` rejects it cleanly; new binary decodes the baseline H2j codec-3 archive byte-exactly). Block-layout trade-off measured (single-block persistence rejected: 5.55×/4.05× create wall, 7.8× range latency, ~1 GB/stream RSS); default stays 8 MiB per-block codec 4. Full conformance matrix fresh on `ff280bc8…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T06:01:24Z–2027-01-02T09:01:05Z, merged 2027-01-02T09:13:32Z, host load 2.7–59 (2.67 at start, 2.81 at end; brief 59 spike at 08:16 from concurrent host activity, typical 3–20)): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=ff280bc8…`; all 135 Wave 15A/H2j entries present with identical decoded SHA-256 and identical container sizes (Wave 15B changes only ONTC block-codec selection for DNA blocks ≥1 MiB; conformance fixtures use no large ONTC DNA blocks); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `ff280bc8…` (2027-01-02T06:50:32Z–2027-01-02T07:02:56Z, 744 s, host load 4.8–8.3; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **41/41** probe results (40 Wave 15A probes + new `ontc_dna_cm2` probe: mixed codec-4/codec-3 archive, pure codec-4, small codec-3, `--no-dna-cm`, 7 valid ranges, 43 crafted payload/metadata/truncation mutations → 38 clean_fail / 5 accepted_valid / 0 mixed / 0 silent corruption, old-15A-binary rejection, old codec-3 archive decode/creation), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.18). x86-64 Linux runtime verified on GitHub Actions run 53266818886 (head `9cb42cd`, asset sha256 `ea16cc2b…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 53.5 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A/15B changes).

Earlier build (Wave 15A H2k final verification on `main` `27519fc` = FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28): `build/ontzip` **11,765,619 B** sha256 `55fbf510e275a1bf88653fcc3a290c2bf6b5155476c9e9bb4747475ec9c0ba36`, `build/ontzip-linux` **12,128,800 B** static x86-64 ELF sha256 `5b7ac6100e0726183ff3a015a7243d6f878bd148bcb3e802ab9b35ae6c7dd628`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test` **321/321** effectively (318 passed + 3 timeouts at `--timeout 120`, 240 s for the SME test, host load 30–37; the 3 timeouts — SME at 240 s and two `platform v2 bam2 real multi-block random access` tests at 120 s — all pass standalone at higher timeouts: SME 561 s at load 31–53, bam2 63 s and 24 s; 0 assertion failures), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `55fbf510…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,285,676 B `981be663…`, `build/libontzip.a` 15,119,360 B `4d973b51…`), `make linux` ok. Full conformance matrix fresh on `55fbf510…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T02:11:28Z–2027-01-02T05:26:50Z, merged 2027-01-02T05:39:17Z, host load 2.5–113 (peak from the concurrent 8T/4T conformance decoders; the device was offline 02:38–02:49 and 03:06–03:36, pausing the run)): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=55fbf510…`; all 135 H2j entries present with identical decoded SHA-256 and identical container sizes (no default changes; FQZ9 v3 is opt-in via `--ref`/`--paf`); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `55fbf510…` (2027-01-02T01:44:58Z–2027-01-02T02:09:54Z, 1,496 s, host load 11–52; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **41/41** (40 previous + new `fqz9_v3_paf` probe with 46 checks: good round-trip/verify/info/index/get-record/get-range, bad/false/stale PAF and `*AA`/`*aa`, wrong/missing reference SHA/contig/length, container and archive mutations, flag rejections, old-binary rejection), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.17). GRCh38 no-alt real-data verification (`GCA_000001405.15_GRCh38_no_alt_analysis_set.fna.gz` 872,949,833 B sha256 `fb4243eb…` → `.fna` 3,144,230,986 B sha256 `9cce8b92…`, 195 contigs; minimap2 2.31-r1302 `-x map-ont -t 4 -c --cs=short --secondary=no`; host load 12–52): gm24631 v3 **54,253,769 B** (7 blocks, 3.5285 b/base, -29.01% vs FQZ10 76,418,655 B; enc 71.69 s / dec 68.71 s, RSS 638,140,416 / 652,017,664 B) and hg002 v3 **4,146,680 B** (1 block, 6.1847 b/base; enc 13.74 s / dec 20.18 s, RSS 210,862,080 / 181,207,040 B), decoded SHA-256 = sources (`417e1b94…` / `03a16671…`), `verify` rc 0, `info --deep --ref` `payloads_verified=true`, `index build` 3,886 records, `get-record 100` / `get-range 1000000 4096` byte-exact; missing/wrong reference rejected cleanly (`reference required`/`reference open`/`SHA-256 mismatch`/`contig table mismatch`, rc 1, no output), old binary `846289b7…` rejects v3 (`BadVersion { version: 3 }`, no output; `verify` `bad_version`; `info --deep` `payloads_verified=false`), no-ref FQZ10 gm **76,418,655 B** `829aac1a…` byte-identical on old and new binaries. x86-64 Linux runtime verified on GitHub Actions run 53255358105 (head `66aa903`, asset sha256 `5b7ac610…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 56.0 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A changes).

Earlier build (Wave 13+14 H2j final verification on `main` `b2fbcf1` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-01, Blood v0.0.28): `build/ontzip` **11,699,123 B** sha256 `846289b729788c7bd3bd551674852a62136b9c55204fed88bad6128104c350a6`, `build/ontzip-linux` **12,054,816 B** static x86-64 ELF sha256 `3b53e1e7cbbe81cee62d8e4af1e9c807d792b35d9b00bc794ae59f85c6f9ada3`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **317/317**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `846289b7…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`), `make linux` ok. Full conformance matrix fresh on `846289b7…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T12:18:57Z–14:36:14Z, merged 14:48:17Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=846289b7…`; all 135 H2i entries present with identical decoded SHA-256 and exactly the 15 expected container-size changes (12 `integrated-cli-bam2-*` entries: tumor +123,217 B, normal +89,867 B, demo +81,585 B; 3 `integrated-cli-fastq-nn-*` entries: gm +1,548 B, zymo +1,559 B, 16S +1,560 B) plus updated `expected_bytes`; see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `846289b7…` (2027-01-01T12:18:57Z–12:49:54Z, 1,857 s, host load 85–200 from sibling threads; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 40/40 (38 previous + new `fqz10_sme_batch`, `bamz6_default_block`), audit 48 probes 47 ok / 1 info / 0 defects (46 previous + new `bam2_default_block_size`, `fqz10_sme_roundtrip`; the two H2i `info` probes `help_no_dna_cm` and `corpus_range_overflow` are now `ok`; only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.16). Combined 16-member ONTC archive on the final tree **1,584,145,154 B** sha256 `d3d94ace3c9eea359dabf966dde0be81394705db385debe96ab174220523455d` (16 members, 3 refs, 174,436 chunks, 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM; create 1,983.18 s real / 3,950.88 user / 35.22 sys, max RSS 3,239,575,552 B; delta vs H2i archive 1,583,848,593 B `90715720…` = +296,561 B from the 6 MiB BAMZ and T=128 FQZ10 defaults). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **1,251.63 s real / 2,739.04 user / 23.03 sys, max RSS 2,240,888,832 B** (13:58:29Z→14:19:21Z). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 34.74 s real / 119.08 user / 1.11 sys / 1,468,661,760 B RSS at `--threads 12` and 111.04 s / 109.27 / 0.93 / 393,527,296 B at `--threads 1`; `chr20.fna` (65,518,244 B) 8.62 s / 30.64 / 0.35 / 1,466,531,840 B at 12T and 29.35 s / 28.80 / 0.26 / 393,969,664 B at 1T; SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12/12) and full extracts of all 4 routed members are byte-identical to source (0.23–1.10 s per range, 4.59–10.72 s full extracts); full extracts of the 3 BAM members stream to SHA-256 = source (`demo.bam` 180.33 s, `demo_normal.bam` 123.41 s, `demo_tumor.bam` 181.59 s at 12T). BAM partial ranges (Wave 13A path): 8/8 byte-identical vs source slices (23.27–56.74 s for non-empty ranges, 0.17 s for empty/clamp; load 7–17), bad requests fail cleanly rc=1–2. Old reader `999bfd1d…` reads the archive (`corpus info` rc=0), extracts the 6 MiB BAM2 `demo.bam` member byte-exactly (69,977,139 B `c48afe5d…` = source, 256.33 s at 12T), and rejects the new FQZ10 T=192 zymo member cleanly (rc=1 `corpus: invalid: decode failed ... fastq-nn quality decode`); Wave 13A/14A readers also read `corpus info` rc=0. Feature verification on `846289b7…`: Wave 13A `corpus range` overflow → rc=2 `corpus: range overflow: offset + length exceeds u64`; `--help` lists `--no-dna-cm`/`--no-lzma`/`--threads`; BAM2 random-access slice `demo_tumor.bam` chr20:17350000-17360000 (raw BAM 7,238,414 B `d2e8bb65…`, 173 records) encodes to 1,817,130 B `6c726949…` (block_size 6,291,456) and decode, `bam2sam`, `get-block` 0+1 concat, `get-record` 4/4 and `get-region` (158 records, 6,698,010 B, `7e2980ea…`) are byte-exact. FQZ10 (Wave 14A): gm default T=128 **76,418,655 B** `829aac1a…` (10 blocks), `ONTZIP_SME=0` 76,417,107 B `30bbdffc…`, `ONTZIP_SME_T=16` 76,417,259 B `928feab1…` byte-identical to canonical T=16, decoded `417e1b94…` = source; zymo with model 155,010,632 B `548bb553…` (19 blocks, T=128), decoded `4fb5bda6…`; 16S with model 270,171,281 B `dc859bd0…` (33 blocks, T=128), decoded `d8ea3349…`; old T=4 containers decode byte-exact on old and new readers, new T=128/T=192 containers are rejected cleanly by the old reader. BAMZ v6 (Wave 14B): tumor 91,593,234 B `dbe4c1b1…` (62 blocks), normal 41,653,647 B `ae0403d0…` (27), demo 30,208,111 B `944a257a…` (21), decoded SHA-256 = raw BAMs (`a1258890…`, `656f95f8…`, `cdb6ed56…`); explicit `--block-size 32M` reproduces tumor 91,470,017 B `edb4dbbc…` and demo 30,126,526 B `5e95373f…`; old binary `999bfd1d…` decodes new 6 MiB containers byte-exactly and the new binary decodes old 32 MiB containers byte-exactly (H2j timings are load-confounded; use the low-load Wave 14B numbers). VCF4 re-measured: GIAB **20,599,877 B** `47738bb6…`, Tier1 **9,795,367 B** `486b74d6…`, SUP **19,668,485 B** `26cb077f…`, decoded SHA-256 = sources. x86-64 Linux runtime verified on GitHub Actions run 53137245545 (head `9b0c78a`, asset sha256 `3b53e1e7…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 57.6 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2j (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B changes).

Earlier build (Wave 14B BAMZ v6 6 MiB default + SME batch worker policy on `main` `3e25cad`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,699,123 B** sha256 `846289b7…`, `build/ontzip-linux` **12,054,816 B** static x86-64 ELF sha256 `3b53e1e7…`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **317/317**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `846289b7…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`), `make linux` ok.

Earlier build (Wave 13A fixes for the Wave 11+12 H2i observations on `main` `b87af1e` = Wave 13C v1.0.1 release notes/changelog on H2i-verified `8e58609`; product tree same as `8e58609`, 2027-01-01, Blood v0.0.28: `corpus range` offset+length u64 overflow clean usage error; top-level `--help` lists `--no-lzma`/`--no-dna-cm`; BAM/BAM2 ONTC range skips the reference build for empty/zero-raw ranges and parallelizes in-memory reference block decode in 4-block windows with `corpus range --threads N`): `build/ontzip` **11,666,019 B** sha256 `e426ce814cfb318d52eb2e99bc10bbd2cd9a728a9b589c718da71a709dc97782`, `build/ontzip-linux` **12,051,488 B** static x86-64 ELF sha256 `ddc42d69f30072822ba1d44fe69a5e875a2df92928ba33aed8bf470985cdc036`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **314/314**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `e426ce81…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`, `include/libontzip.h` 12,370 B `b4d57643…`), `make linux` ok. Red-team suites fresh on `e426ce81…` (2027-01-01T08:30:57Z–08:39:06Z, 489.4 s; `serious_total=0`): corrupt 16/16 codecs / **28,616 cases** (28,566 `clean_fail`, 50 `accepted_invalid` bam2), fuzz 21/21 targets / **1,856 cases** (1,280 file: 808 `accepted_invalid` / 472 `clean_fail`; 576 payload `clean_fail`), stream 22/22, cross_version 47/47 (21 legacy), platform 38/38 (`ontc_bam_range` `archives=2 crafted=66 clean_fail=55 accepted_valid=49 bad_requests=20 bad_clean_fail=20`), audit 46 probes 45 ok / 1 info / 0 defects (only `auto_tiny_fastq` info; `help_no_dna_cm` ok; `corpus_range_overflow` ok clean_fail rc=2); see `docs/REDTEAM_WAVE4.md` §13.15. BAM/BAM2 ONTC range on the 4-member `small.ontc` archive (122,688,585 B `8fc6ec03…`; baseline `999bfd1d…` → Wave 13A `e426ce81…` default 4T): demo empty 105.62 s → **0.21 s** (RSS 804.9 MB → 37.0 MB), demo clamp 103.79 s → **0.21 s** (RSS 804.9 MB → 37.1 MB), demo b3 194.30 s → **76.10 s** (RSS 804.9 MB → 1,934.8 MB), normal b0 144.10 s → **112.38 s** (RSS 517.8 MB → 1,565.7 MB), all outputs byte-exact vs source slices; see §35 below.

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

Status: integrated into root `src/platform/` (Wave 2B, 2026-12-28; Wave 2C BAMZ v3 + CRAM
integrated 2026-12-28; Wave 2D2 FQZ6 `fastq-nn` integrated 2026-12-28; Wave 2E BAMZ v4 + SF
neural signal integrated 2026-12-28; Wave 2F FAST5 + SLOW5/BLOW5 integrated 2026-12-28;
Wave 2G1 VCF3 + CRAM v2 + BEDZ v2 integrated 2026-12-28; Wave 2G2 platform v2 + ONTC corpus
layer integrated 2026-12-28; Wave 2G3 FQZ9 `fastq-nn` integrated 2026-12-28; Wave 4B random
access for FQZ9/FAST5/SLOW5/BLOW5 integrated 2026-12-28; Wave 4C bounded peak RSS integrated
2026-12-28; Wave 4A compatibility policy + legacy decode paths integrated 2026-12-28; Wave 5G
audit reconciliation 2026-12-29; Wave 5C FQZ9 split-pipeline speedup 2026-12-29; Wave 5D SF
v3 speedup 2026-12-29; Wave 5B BAMZ v4 SME/batch speedup 2026-12-29; Wave 6C VCF4
2026-12-29; Wave 8R readiness 2026-12-30; Wave 8C BAMZ v6 AUX_MM predict-from-SEQ 2026-12-31; Wave 8F ONTC metadata OOB bounds checks 2026-12-31; Wave 8E BAM2 multi-block random-access fix + SF clean errors 2026-12-31; Wave 8A2 FST2 C decode kernel 2026-12-31; Wave 8 H2f final verification 2026-12-31; Wave 9A FQZ10 speed 2026-12-31; Wave 9B BAMZ v6 SME decode two-worker batch policy 2026-12-31; Wave 9C competitor baselines docs 2026-12-31; Wave 9D Python API 2026-12-31; Wave 9E v1.0.0 release readiness 2026-12-31; Wave 9 H2g final verification 2026-12-31).
Toolchain: Blood 0.0.28, zig 0.17.1, macOS arm64 (Wave 1–6E measurements below were on Blood
0.0.25 and Wave 7A/7C on Blood 0.0.26 where noted). The Wave 1 prototype in
`experiments/platform/` is superseded; root `src/` is the single source of truth and the
platform modules compile directly against it (no `src/` snapshot, no `.Path` dependency).
Root gates (Wave 10 H2h final verification on main `5b95cba` = Wave 10A libontzip C ABI + Wave 10B `version`/v1.0.1 bump + Wave 10C ONTC parallel block compression/streaming range decode/verify cache + Wave 10D BAMZ multi-block standalone decode/random access, on Wave 9 H2g `c420996`; Blood v0.0.28): `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **304/304**, `blood build -o build/ontzip` ok (`build/ontzip` 11,533,043 B, sha256 `bf2b6537…`), `./build/ontzip selftest` 34/34, `make lib`/`make lib-test` ok (15 exported symbols, 13 ctypes tests), Python 29/29, `make linux` ok (`build/ontzip-linux` 11,903,328 B static x86-64 ELF, sha256 `2cfa8746…`), legacy conformance 50/50 fixtures (16 legacy, 34 current; refreshed for `bf2b6537…`). Full conformance matrix fresh on `bf2b6537…` (68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, 1,909/1,909 edge-case checks, 66/66 extra checks), all 129 H2g entries byte-identical. All red-team suites fresh on `bf2b6537…` (2027-01-01T01:22:59Z–01:43:35Z, 1236.3 s): 0 serious findings (corrupt 16 codecs / 28,616 cases, 50 accepted_invalid bam2; fuzz 21 targets / 1,856 cases; stream 22/22; cross_version 47/47; platform 35/35 with new `ontc_stream_range` + `bamz_random_access`; audit 41 probes, 40 ok / 1 info / 0 defects with new `version_command` + `libontzip_error_paths`). x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` (run 53068715636, 2027-01-01: asset sha256 verified, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips: signal-scm3, fastq, fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2). Key sizes re-reproduced on `bf2b6537…`: 16-member ONTC v2 archive 1,588,552,216 B `41e44ef4…` (174,357 chunks, 212 blocks; H2h re-create on `bf2b6537…`: create 1975.38 s real / 4561.50 s user / 15.85 s sys, max RSS 2,222,800,896 B; verify 1833.32 s real / 4395.22 s user / 11.52 s sys, max RSS 2,381,955,072 B, OK 16/16; 12/12 range reads byte-identical); Wave 7A joint archive on the ONTC v2 writer 105,824,256 B `cfb3f536…`; FST2 plasmid_subset 8M 116,636,621 B, signal_subset 56,578,012 B, plasmid_556 516,167,464 B, chrom_acc_576 231,325,124 B; BAMZ v6 `bam2 --ref` tumor 91,470,017 / normal 41,563,780 / demo 30,126,526 B; FQZ10 76,417,107 B; VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B.

## 1. What this layer is

`src/platform/` turns the ONTZ v1 container and codecs into a reusable library + CLI surface:

| Module | Responsibility |
|---|---|
| `src/platform/profiles.blood` | User-facing profiles (`fast`, `balanced`, `max`, `archive`) mapped to concrete codec/mode/block-size plans per input format (24-row matrix = 4 profiles × 6 formats; `resolve` also handles BED). |
| `src/platform/registry.blood` | Versioned codec registry: container codec IDs, payload magics, payload versions, lifecycle status, random-access class, compatibility policy. |
| `src/platform/index.blood` | Footer block index reader, random-access `Reader` (block/range/record/read), sidecar `.oidx` record index builder/loader, FQZ5 sequential replay, POD5/BAM/BAM2/CRAM/VCF payload dispatch. |
| `src/platform/info.blood` | Stable `ontzip.info.v1` JSON schema + text renderer, shallow/deep inspection, integrity report, sidecar auto-detection. |
| `src/platform/recovery.blood` | Resynchronizing recovery for truncated/corrupted containers, optional rebuilt container, `ontzip.recovery.v1` JSON report. |
| `src/platform/api.blood` | High-level encode/decode/verify API (file, bytes, stdin/stdout), gzip FASTQ auto-decompression, atomic file output, validation. |
| `src/platform/interop.blood` | `pod5 -> ontr` wrapper and pure-Blood `bam -> sam` converter (raw/BGZF BAM or ONTZ BAM/BAM2 container). |
| `src/platform/cli.blood` | CLI command implementations for `verify`, `profiles`, `codecs`, `index`, `get-*`, `recover`, `bam2sam`, `bench-random`, `bench-recovery`. |
| `src/platform/fmt.c` | 25-line C shim for atomic rename/unlink (`ontzip_rename`, `ontzip_unlink`) used by `write_file_atomic`; declared in `package.blood`. |

Root integration points:

- `src/bam/v2.blood` exposes `pub fn decode_block_public(...)` so `platform/index.blood` and
  `platform/recovery.blood` can decode BAMZ v2/v3/v4/v5 blocks.
- `src/io.blood` dispatches the platform commands and provides the new FFI capabilities
  (`FmtC`, `FsxC`, `Env`, `CramC`); `src/main.blood` provides them.
- Wave 2C: `src/cram/` adds native CRAM v3.1 (`CODEC_CRAM = 11`, `FORMAT_CRAM = 9`, payload
  `CRAM` v3, sequential). `platform/api.blood` routes `--codec cram` encode (BAM file path +
  `--ref`) and CRAM decode (container or external `CRAM` magic, `--ref`, SAM direct to output
  path); `platform/info.blood` reports `codec: cram (11)` and `cram=`; `platform/index.blood`
  treats CRAM as counts-only; `platform/registry.blood` registers CRAM and BAMZ v6 (codec 7
  version 6) with legacy v2/v3/v4/v5 decode entries.
- `src/table/stream.blood` rejects `--threads`, `--ref`, and unknown `--mode` values (including
  `sam`) with `UsageError` (exit 2), and writes output atomically.
- `src/io.blood` `enc`/`dec`/`table` write file outputs to a sibling temp file and rename on
  success; failed runs leave no partial output and preserve any existing output file.
- `src/io.blood` `GzBlockReader` streams gzip FASTQ/ONTR inputs (single or multi-member) through
  the block encoder; gzip + `--ref`, gzip + `fastq-cons`, and gzip + `fastq-nn` are rejected
  with exit 2.
- Wave 2D2: `src/fastq/nn_codec.blood` + `src/ffi/fqz6_qual.c` added FQZ6 (`CODEC_FASTQ_NN = 12`,
  `FORMAT_FASTQ = 2`, payload magic `FQZ6`, sequential); superseded by Wave 2G3 FQZ9 below.
- Wave 2G3: `src/fastq/nn_codec.blood` + `src/ffi/fqz9_qual.c` + `model.h`/`featstate.h`/`rc.h`
  + `fqz9_model.h` replace FQZ6 with FQZ9 (`CODEC_FASTQ_NN = 12`, `FORMAT_FASTQ = 2`, payload
  magic `FQZ9`, sequential in Wave 2G3, registry format_version 2; FQZ6 remains a legacy
  decode-only magic). `platform/api.blood` routes `--codec fastq-nn` encode (whole-file
  archive wrapped in STORE chunks, default built-in gm model or `--model <model.bin>`) and
  decode; `platform/info.blood` reports `codec: fastq-nn (12)`, `fastq_nn=` and deep FASTQ
  stats; `platform/index.blood` rejected record-index build and range access for codec 12 in
  Wave 2G3 (Wave 4B adds v2 chunked random access below); `platform/registry.blood` registers
  codec 12 and magics `FQZ9` (current v1/v2) and `FQZ6` (legacy decode-only).
- Wave 2F: `src/fast5/` and `src/slow5/` add native FAST5 (`CODEC_FAST5 = 8`,
  `FORMAT_FAST5 = 10`, payload magics `F5Z2`/`F5Z3`) and SLOW5/BLOW5 (`CODEC_SLOW5 = 9`,
  `FORMAT_SLOW5 = 11`, payload magics `B5Z2`/`B5Z3`) codecs. `platform/api.blood` routes
  `--codec fast5`/`fast5-sf`/`slow5`/`slow5-sf`/`blow5`/`blow5-sf` encode (whole-file
  inner stream wrapped in STORE chunks, mapping A) and decode; `platform/info.blood` reports
  `codec: fast5 (8)`/`slow5 (9)`, `payload_magics`, `format: fast5`/`slow5`, and
  `access=sequential` in Wave 2F (Wave 4B adds `.oidx` record/read access below);
  `platform/index.blood` rejected record-index build and range access for codecs 8/9 in
  Wave 2F; `platform/registry.blood` registers codecs 8/9 and magics `F5Z2`/`F5Z3`/
  `B5Z2`/`B5Z3`; `platform/profiles.blood` labels them and keeps the 24-row matrix.
- Wave 4B: random access for FQZ9 (`--random-access`/`--chunk-bases`/`--index` emit v2
  chunked archives; `index build`/`get-record`/`get-read`/`get-range` decode only overlapping
  chunks) and FAST5/SLOW5/BLOW5 (`.oidx` sidecar with per-read chunk lists / meta offsets and
  inner block table; `get-record`/`get-read` decode only the needed inner block(s));
  `platform/registry.blood` marks codecs 8/9/12 `record` and magic `FQZ9` version 2;
  `platform/info.blood` reports `access=record`; `get-region` fails cleanly for codecs 8/9/12.
- `src/io.blood` `bench` accepts stdin for BAM/BAM2/VCF/POD5/gzip FASTQ and reports per-stage
  decode breakdown for all codecs.
- Oversized BAM/VCF/BED/FASTQ records fail `enc` cleanly with `CodecError.TooLarge` (exit 1)
  when a block would exceed `block_size + ONTR_EXTENSION_CAP` (4 MiB), leaving no output.

## 2. Quick start

```sh
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
blood check && blood lint && blood test && blood build -o build/ontzip
./build/ontzip selftest          # selftest: 34/34 passed
```

Encode/decode with a profile (file or `-` for stdin/stdout):

```sh
./build/ontzip enc --profile balanced --threads 4 --json in.fastq out.ontz
./build/ontzip dec --threads 4 out.ontz decoded.fastq
./build/ontzip info --json --deep out.ontz
./build/ontzip verify --json out.ontz
```

Random access and recovery:

```sh
./build/ontzip index build out.ontz --json
./build/ontzip get-block out.ontz 0 block.bin
./build/ontzip get-range out.ontz 4096 4096 range.bin
./build/ontzip get-record out.ontz 500 record.fastq
./build/ontzip get-read out.ontz <uuid> read.ontr
./build/ontzip recover broken.ontz recovered.ontr --rebuild --json
./build/ontzip bench-random out.ontz --samples 50 --range-len 4096 --json
./build/ontzip bench-recovery out.ontz --json
```

Interop and table mode:

```sh
./build/ontzip pod5-to-ontr chrom_acc_576.pod5 chrom.ontr --stride 4
./build/ontzip bam2sam --ref demo.fasta in.bam out.sam
./build/ontzip table enc --mode auto happy_200k.pqt0 happy.pqtz
./build/ontzip table dec happy.pqtz happy.dec.pqt0
```

CLI notes:

- `enc` without `--profile` keeps the legacy root defaults: codec `auto`, signal mode `fast`,
  8 MiB blocks (`PROFILE_NONE`). `--profile` selects the 4×6 plan below.
- `enc` auto-decompresses gzip FASTQ/ONTR inputs as a stream (single or multi-member gzip) and
  reports `format: fastq`/`ontr`; gzip + `--ref` and gzip + `fastq-cons` are rejected with a
  clear message (pipe `gzip -dc` for those).
- `--ref` is validated: only FASTQ and BAM/BAM2/CRAM inputs accept it, and incompatible
  explicit `--codec` values are rejected with exit code 2. CRAM is explicit-only (`--codec
  cram --ref`); profiles never select it. CRAM encode requires a BAM file path and `--ref`;
  CRAM decode requires `--ref`; external CRAM is auto-detected by its `CRAM` magic; CRAM input
  is decode-only. CRAM decode supports methods 0/1/2/3/5/8 (bzip2/lzma on macOS only); archive
  methods 4/6/7 and tok3 arith fail cleanly with `unsupported block method=N` and leave no
  output.
- `PAR1` (Parquet) and `PQT0` (ONTZ table interchange) inputs are detected and reported as
  `format: parquet` / `format: pqt0`; generic `enc` stores their bytes as-is. Use `table enc`
  for PQT0 columnar compression (2,679,418 B on `happy_200k.pqt0` vs 46.3 MB generic).
- `table` rejects `--threads`, `--ref`, and unknown `--mode` values (including `--mode sam`)
  instead of silently ignoring them.
- `info`, `index`, `get-*`, and `bench-*` need a seekable file; `enc`/`dec`/`table` accept
  stdin/stdout. Reports go to stderr when the binary output is stdout, else stdout.
- `enc --verify` runs post-encode verification; `enc --index` builds the sidecar record index;
  `--json` prints a machine-readable report (stdout for file output, stderr when binary output
  is stdout).

## 3. Library API

`ontzip.platform.api` is the high-level entry point. Options are plain structs:

```blood
let opts = ontzip.platform.api.EncodeOptions.with_profile(ontzip.platform.profiles.PROFILE_BALANCED)
opts.threads = 4
let rep = ontzip.platform.api.encode_file("in.fastq", "out.ontz", opts)?
let dec = ontzip.platform.api.decode_file("out.ontz", "decoded.fastq", ontzip.platform.api.DecodeOptions.default())?
```

In-memory API (generic, ONTR, FASTQ, VCF decode):

```blood
let cont = ontzip.platform.api.encode_bytes(raw_bytes, opts)?
let raw = ontzip.platform.api.decode_bytes(cont.view_of(), ontzip.platform.api.DecodeOptions.default())?
```

Inspection, verification, recovery, random access:

```blood
let doc = ontzip.platform.info.info_file("out.ontz", true, "", "")?
let vr = ontzip.platform.api.verify_file("out.ontz", "")?
let rr = ontzip.platform.recovery.recover_file("broken.ontz", "recovered.ontr", true, "")?
let r = ontzip.platform.index.Reader.open("out.ontz", "")?
let block = r.decode_block(0)?
let range = r.read_range(4096, 4096)?
```

Interop and atomic output:

```blood
let st = ontzip.platform.interop.bam_to_sam_file("in.bam", "out.sam", "ref.fa")?
let st2 = ontzip.platform.interop.pod5_to_ontr("in.pod5", "out.ontr", 4, 0)?
ontzip.platform.api.write_file_atomic("out.bin", data)?
```

### API ergonomics

- Minimal encode/decode snippet: 2 calls (`encode_file` + `decode_file`) or 2 calls for bytes
  (`encode_bytes` + `decode_bytes`); options default to `balanced`, 4 threads.
- Platform modules total 10,808 lines including `tests/platform_tests.blood` (702 lines) and
  `tests/platform_v2_tests.blood` (526 lines); the library modules are `api` 1,129,
  `bench_stream` 621, `cli` 1,091, `index` 3,449, `info` 681, `interop` 548, `profiles` 290,
  `recovery` 1,359, `registry` 412 lines plus `fmt.c` 25 lines.
- Warm `blood check`: ~0.02 s; warm `blood build`: ~0.7 s; historical Wave 2C binary
  `build/ontzip`: 4,152,835 B (Blood 0.0.25, macOS arm64, sha256 `26aa1b99…`); historical
  Wave 5B binary (Blood 0.0.25): 10,209,715 B sha256 `dedfa4da…`; historical Blood 0.0.26 upgrade
  binary: 11,482,227 B sha256 `30f2587b…`; previous Blood 0.0.28 binary: 11,333,923 B sha256
  `8494d77e…`; Wave 8A binary: 11,383,475 B sha256 `8c7254d9…`.
- CLI process overhead vs in-process API: `get-block` on `signal_fast.ontz` took 0.00–0.01 s
  wall (3 runs) while the in-process block decode median is 4,007 µs (Wave 1 prototype);
  `get-record` on `fastq_fast.ontz` took 0.02–0.03 s wall vs 76,389 µs in-process record median;
  `info` took 0.00–0.01 s.
- C ABI option (from `docs/BLOOD.md`): `blood pkg add abi` + `@derive(abi.C)` produces a
  staticlib + header or cdylib for embedding; the platform modules currently build into the
  `ontzip` executable and expose the same functions as a Blood library.

## 4. Profiles

`profiles.resolve(profile, format, has_ref, threads)` maps the four user profiles to concrete
plans. `archive` = `max` codec + post-encode verification + sidecar record index.

| Profile | ONTR | FASTQ | BAM | VCF | POD5 | Generic/Parquet/PQT0 |
|---|---|---|---|---|---|---|
| `fast` | SIGNAL SFSH speed, 2 MiB | FQZ1 8 MiB | BAMZ v1 32 MiB | VCF4 8 MiB (effective 32 MiB) | POD5 SDW1 8 MiB | AUTO 8 MiB |
| `balanced` | SIGNAL SCM3 8 MiB | FQZ4 v2 32 MiB | BAMZ v1 16 MiB | VCF4 32 MiB | POD5 SCM3 8 MiB | AUTO 16 MiB |
| `max` | SIGNAL SCM2 64 MiB | FQZ4 v2 64 MiB | BAMZ v6 (`bam2`) 32 MiB | VCF4 64 MiB | POD5 SCM3 64 MiB | AUTO 32 MiB |
| `archive` | SIGNAL SCM2 64 MiB + verify + index | FQZ4 v2 64 MiB + verify + index | BAMZ v6 (`bam2`) 32 MiB + verify + index | VCF4 64 MiB + verify + index | POD5 SCM3 64 MiB + verify + index | AUTO 32 MiB + verify + index |

BED is handled by `resolve` (fast 8 MiB → effective 32 MiB, balanced 32 MiB, max/archive
64 MiB) but is not one of the 24 matrix rows. CRAM is explicit-only (`--codec cram --ref`);
profiles never select it (`resolve` returns a CRAM plan for API completeness only).
`./build/ontzip profiles --json` emits the full 24-row matrix with descriptions.

### Measured profile results

All round-trips verified by SHA-256 against the original raw bytes (or raw BAM `gzip -dc` for
BAM). Wave 2B numbers were measured on the integrated root build; rows marked "Wave 1
prototype" were measured in `experiments/platform/` with the same codecs (VCF rows there used
the old VCF1 codec and are superseded by the Wave 2G1 VCF3 and Wave 6C VCF4 numbers).

#### Signal — `corpora/signal_subset.ontr` (138,208,120 B, 242 reads, 69,097,518 samples)

| Profile | Bytes | Blocks | Enc ms (MB/s) | Dec ms (MB/s, 4T) | RSS enc/dec MB | Index |
|---|---:|---:|---:|---:|---:|---|
| fast | 57,484,252 | 54 | 377 (366.6) | 187 (739.1) | 31.5 / 31.8 | 242 recs, 8,136 B |
| balanced | 56,307,718 | 16 | 6,020 (23.0) | 427 (323.7) | 77.8 / 78.5 | 242 recs, 7,224 B |
| max | 56,092,001 | 2 | 9,122 (15.2) | 883 (156.5) | 137.2 / 198.3 | not built |
| archive | 56,092,001 | 2 | 8,634 (16.0) + verify/index (11.77 s wall) | 1,678 (82.4) | 141.8 / 198.0 | 242 recs, 6,888 B |

Wave 2B verified sizes on the root build: fast 57,484,252 B (54 blocks, SFSH), balanced
56,307,718 B (16 blocks, SCM3), max 56,092,001 B (2 blocks, SCM2 at the time; current max
mode emits SCM3 with the same 56,092,001 B at 64 MiB) — identical sizes to the Wave 1
prototype. Strongest specialized competitor on the exact same file: **FLAC 1.5.0 `-8` =
59,259,707 B** (measured: `ontr_raw.py signal_subset.ontr | flac -8 --force-raw-format
--endian=little --sign=signed --channels=1 --bps=16 --sample-rate=5000 -c -` → 59,259,707 B).
ONTZ balanced is 5.0% smaller, max 5.34% smaller, fast 3.0% smaller. Docs baselines: VBZ
59,830,803 B, zstd -19 72,118,275 B.

#### FASTQ — `corpora/gm24631_271.fastq.gz` (111,565,984 gz; 246,637,171 raw B; 3,886 records)

Streamed via gzip auto-decompression (`enc --profile ... corpora/gm24631_271.fastq.gz out.ontz`)
or `gzip -dc ... | enc -`; wall time includes gzip.

| Profile | Bytes | Blocks | Enc wall/user ms | Dec wall/user ms (MB/s wall) | RSS enc/dec MB | Index |
|---|---:|---:|---:|---:|---:|---|
| fast | 87,700,166 | 30 | 3,677 / 2,280 | 786 / 750 (313.8) | 55.9 / 56.8 | 3,886 recs, 16,328 B |
| balanced | 86,705,711 | 8 | 39,162 / 12,960 | 6,492 / 2,810 (38.0) | 165.0 / 159.4 | 3,886 recs, 15,800 B |
| max | 85,626,905 | 4 | 35,603 / 13,120 | 9,451 / 3,050 (26.1) | 244.5 / 177.9 | 3,886 recs, 15,704 B |
| archive | 85,626,905 | 4 | 40,893 / 21,490 + verify/index (78.92 s wall) | 12,543 / 3,580 (19.7) | 273.5 / 186.6 | 3,886 recs, 15,704 B |

Wave 2B verified on the root build: gzip streaming fast 87,700,166 B (30 blocks FQZ1, records
3,886, bases 123,012,560); archive 85,626,905 B (4 blocks FQZ4, verified=true, index 3,886
records / 15,704 B). `fastq-cons` and `--ref` on gzip input are rejected with exit 2; a
pathological all-A gzip FASTQ and a multi-member gzip FASTQ round-trip byte-exactly.

Strongest specialized competitor on the exact same file: **SPRING arm64 `-c -l -g -t 1` =
85,078,528 B** (measured: `spring-arm64 -c -i gm24631_271.fastq.gz -o archive.spring -g -l
-t 1 -w ...` → 85,078,528 B). ONTZ max/archive is +0.64% vs SPRING (not smaller), balanced
+1.9%, fast +3.1%. Docs baselines: zstd -19 98,851,859 B, gzip -9 111,565,984 B, FQZ4 v2
single-block 84,033,924 B (-1.23% vs SPRING; not produced by the streaming 64 MiB max profile);
FQZ10 (`--codec fastq-nn`, FQZ9 magic/version) 76,417,107 B is -10.18% vs SPRING (current best FASTQ codec; FQZ9 77,103,847 B historical, -9.37%).

#### BAM — `corpora/wave2/demo.bam` (69,977,139 BGZF; 128,498,002 raw B; 6,632 records)

`--ref corpora/wave2/demo.fasta`; decoded raw BAM SHA-256 matches `gzip -dc demo.bam`
(`cdb6ed56…`).

| Profile | Bytes | Blocks | Enc ms (MB/s) | Dec ms (MB/s, 4T) | RSS enc/dec MB | Index |
|---|---:|---:|---:|---:|---:|---|
| fast | 39,582,837 | 4 | 5,034 (25.5) | 1,542 (83.3) | 543.0 / 1,059.6 | 6,632 recs, 160 B (counts) |
| balanced | 39,734,885 | 8 | 7,561 (17.0) | 1,474 (87.2) | 414.0 / 916.1 | 6,632 recs, 256 B (counts) |
| max | 35,435,672 | 4 | 168,891 (0.76) | 212,223 (0.61) | 969.5 / 763.2 | not built |
| archive | 35,435,672 | 4 | 185,745 (0.69) + verify/index (1,063.9 s wall) | — | 967.1 / — | 6,632 recs, 160 B (counts) |

Wave 2B verified on the root build: `enc --profile fast --ref demo.fasta demo.bam` →
39,582,837 B (4 blocks), matching the Wave 1 prototype. `demo_tumor.bam` (207,601,904 BGZF;
382,070,490 raw B; 14,990 records; `--ref demo.fasta`):

| Profile | Bytes | Blocks | Enc ms (MB/s) | Dec ms (MB/s, 4T) | RSS enc/dec MB |
|---|---:|---:|---:|---:|---:|
| fast | 109,754,801 | 12 | 5,229 (73.1) | 1,375 (277.9) | 1,358.4 / 1,246.9 |
| balanced | 110,145,244 | 23 | 5,503 (69.4) | 1,470 (259.9) | 1,042.1 / 1,013.4 |

Competitor on the exact same `demo_tumor.bam`: **CRAM v3.1 level 9 = 109,813,798 B** (measured:
`samtools view -C -T demo.fasta -@ 4 -O cram,level=9 -o tumor.cram demo_tumor.bam`; encode
3.23 s wall / 7.50 s user, decode 0.37 s wall / 0.98 s user, SAM SHA matches `samtools view`).
ONTZ fast is 0.05% smaller than CRAM L9; balanced is +0.30%. Docs baselines: BGZF 207,601,904 B,
CRAM v3.1 default 110,211,169 B. Wave 2C BAMZ v3 root CLI (8 MiB blocks, 4T) gave 95,011,691 B
on tumor (-13.79% vs CRAM v3.1), 42,775,170 B normal, 31,324,387 B demo (historical; BAMZ v4
is current: tumor 93,540,363 B, -15.13% vs CRAM v3.1); native CRAM v3.1 v2
(`--codec cram --ref`) gives 109,229,271 / 47,818,130 / 39,451,705 B containers (-0.892% /
-0.805% / -26.856% vs samtools CRAM v3.1 default).

#### VCF — `corpora/wave2/giab_hg001_happy.vcf.gz` (102,304,634 BGZF; 1,160,380,574 raw B; 5,856,769 records)

Decoded to stdout and piped to `shasum -a 256` (no 1.16 GB file written); all profiles match
raw SHA-256 `de5edef1…`. The table below is the Wave 2A VCF2 profile measurement (historical);
current Wave 6C VCF4 results: fast/balanced (32 MiB) **20,601,834 B** container, max/archive
(64 MiB) **20,593,624 B** container (VCF3 legacy 21,033,368 / 20,900,523 B; see §15 and
`experiments/vcf4/RESULTS.md`).

| Profile | Bytes | Blocks | Enc ms (MB/s) | Dec ms (MB/s, 4T) | RSS enc/dec MB | Index |
|---|---:|---:|---:|---:|---:|---|
| fast | 21,191,237 | 35 | 2,700 (429.8) | 3,431 (338.2) | 289.4 / 140.4 | 5,856,769 recs, 904 B (counts) |
| balanced | 21,191,237 | 35 | 3,161 (367.1) | 3,302 (351.4) | 179.9 / 143.0 | not built |
| max | 21,069,424 | 18 | 4,079 (284.5) | 2,796 (415.0) | 466.9 / 295.0 | 5,856,769 recs, 496 B (counts) |
| archive | 21,069,424 | 18 | 3,548 (327.1) + verify/index (17.84 s wall) | 3,114 (372.6) | 472.2 / 275.1 | 5,856,769 recs, 496 B (counts) |

Wave 2B verified on the root build: `enc --profile fast --json` → 21,191,237 B, 35 blocks,
encode 2.70 s (429.8 MB/s), RSS 289.4 MB; decode SHA-256 `de5edef1…` matches raw. VCF
`effective_block_size` maps the 8 MiB fast plan to 32 MiB, so fast and balanced produce the
same 35-block container; max/archive use 64 MiB (18 blocks, 21,069,424 B, Wave 2A measurement).
Competitors: BGZF original 102,304,634 B; docs baselines zstd -19 66,491,739 B. ONTZ max is
-79.4% vs BGZF and -68.3% vs zstd -19.

#### POD5 — `corpora/chrom_acc_576.pod5` (245,311,232 B; 966 reads; 282,753,070 samples)

Wave 2B verified on the root build: `enc --profile fast` → 232,393,550 B (73 blocks, SEDG;
current SCM3 gives 230,175,242 B at 8 MiB / 229,329,414 B at 64 MiB);
`info --json --deep` reports `format.name=pod5`, `payload_magic=P5MD`,
`container_codec_id=1`, `container_codec=signal`, `codec_counts.signal=73`, payload magics
`P5MD`/`P5SG`, `records=966`, `reads=966`, `samples=282,753,070`.

Wave 1 prototype profile measurements on `corpora/wave2/plasmid_556.pod5` (556,222,416 B;
208 blobs, 2,290 P5SG reads, 654,130,945 samples; decoded SHA-256 `342d303b…`; not re-run in
Wave 2B):

| Profile | Bytes | Blocks | Enc ms (MB/s) | Dec ms (MB/s, 4T) | RSS enc/dec MB | Index |
|---|---:|---:|---:|---:|---:|---|
| fast | 525,714,496 | 91 | 12,176 (45.7) | 2,430 (228.9) | 941.4 / 239.0 | 208 recs, 3,080 B |
| balanced | 511,722,541 | 91 | 29,927 (18.6) | 4,740 (117.3) | 812.2 / 276.5 | 208 recs, 3,080 B |
| max | 514,518,926 | 27 | 57,892 (9.6) | 4,293 (129.6) | 722.8 / 378.4 | 208 recs, 1,544 B |
| archive | 514,518,926 | 27 | 50,862 (10.9) + verify/index (65.97 s wall) | 5,174 (107.5) | 722.8 / 380.7 | 208 recs, 1,544 B |

Finding: for POD5 plasmid, **balanced (SCM3 8 MiB) is 0.55% smaller than max/archive (SCM3
64 MiB)** and 2.7% smaller than fast; the `max` profile is not the smallest for this corpus.
Docs baselines: FLAC -8 553,602,435 B, VBZ 553,997,927 B, zstd -22 608,477,607 B. ONTZ balanced
is -7.57% vs FLAC -8 and -7.63% vs VBZ.

#### BED and generic / table — `corpora/wave2/happy_200k.pqt0` (46,308,825 B; PQT0 table interchange)

| Path | Bytes | Notes |
|---|---:|---|
| `enc --profile fast` | 46,309,257 | format=pqt0, codec=auto (DELTA/STORE fallback; 6 blocks) |
| `enc --profile balanced` | 46,309,065 | 3 blocks |
| `enc --profile max/archive` | 46,309,001 | 2 blocks; archive verified=true, index 0 records/112 B |
| `table enc --mode auto` | 2,679,418 | PQTZ columnar archive; `table dec` SHA matches `e4960af6…` |

Wave 2B verified on the root build: `table enc --mode auto happy_200k.pqt0` → 2,679,418 B,
`table dec` SHA-256 `e4960af6…` matches; generic `enc` reports `format: pqt0` / `format:
parquet` honestly and stores bytes as-is. BED: `enc --profile fast` on a tiny BED file → 211 B,
format `bed`, codec `BEDZ`, records 3, round-trip OK; Wave 2G1 BEDZ v2 results on GIAB BED are
10,745,826 B root ONTZ (BEDZ container 10,745,551 B) at 32 MiB. Generic `enc` does not columnar-compress
PQT0/Parquet; `table enc` is the table path.

## 5. Container registry and compatibility

`src/platform/registry.blood` is the single source of truth for codec IDs, payload magics,
payload versions, status, and random-access class. `./build/ontzip codecs --json` emits it
(`schema: "ontzip.registry.v1"`, `schema_version: 1`, `container_version: 1`).

| ID | Codec | Payload magics | Format version | Random access | Notes |
|---:|---|---|---:|---|---|
| 0 | store | — | 1 | block | raw bytes, no payload header |
| 1 | signal | SFSH, SCM1, SCM2, SCM3, SEDG, SLVL, SDW1, SFST, FST2, SKAL, P5MD, P5SG, P5FB | 1 | block | ONTR signal; POD5 container blocks reuse ID 1; `SKAL` legacy decode-only; `FST2` is the Wave 8A fast high-ratio tier (`--signal-mode fst2` / `--codec signal-fst2`), decoded by the Wave 8A2 C kernel `src/ffi/fst2_kernel.c` via `ScmC` (Blood reference decoder kept as `decode_into_ref`) |
| 2 | fastq | FQZ1, FQZ4, FQZ3, FQZ2, FQZR, FQZ5 | 2 | block (FQZ5 sequential) | FQZ4 v1 legacy decode-only, v2 current; FQZ2 legacy decode-only |
| 3 | delta | — | 1 | block | generic delta with raw fallback |
| 4 | pod5 | P5MD, P5SG, P5FB | 1 | block | legacy/alternate POD5 ID; current writer uses ID 1 |
| 5 | bam | BAMZ | 1 | block | BAMZ v1 rANS |
| 6 | vcf | VCF4, VCF3, VCFR, VCF1 | 3 | block | VCF4 current (persistent stream models + sparse reset, raw/zstd-19/LZMA1 side streams, optional container-wide side table) + VCFR fallback; VCF3 v1 and VCF1 magic (legacy VCF1/VCF2) decode-only |
| 7 | bam2 | BAMZ | 6 | block | BAMZ v6 current (AUX_MM predict-from-SEQ MM6); v2/v3/v4/v5 legacy decode-only; Wave 8E fixes multi-block random access (v5 AUX delta self-append + dedup-plan primaries; v6 transitive MM6 cross-block primaries) |
| 8 | fast5 | F5Z2, F5Z3 | 2 | record | native FAST5 whole-file codec; format ID `FORMAT_FAST5 = 10`; blocks are STORE chunks of the inner F5Z2/F5Z3 stream (mapping A); `.oidx` read index enables `get-record`/`get-read` (raw Signal bytes) |
| 9 | slow5 | B5Z2, B5Z3 | 2 (and 4) | record | native SLOW5/BLOW5 whole-file codec; format ID `FORMAT_SLOW5 = 11`; blocks are STORE chunks of the inner B5Z2/B5Z3 stream (mapping A); v2/v3 use zstd-19 metadata, v4 (Wave 15D) uses structured typed-column metadata when smaller; `.oidx` read index enables `get-record`/`get-read` (original record bytes) |
| 10 | bed | BEDZ | 2 | block | BEDZ v2 current (rich models, derived rules); v1 legacy decode-only; BED3–BED18; format ID `FORMAT_BED = 8` |
| 11 | cram | CRAM | 3 | sequential | native CRAM v3.1 v2 stream; format ID `FORMAT_CRAM = 9`; blocks store raw CRAM chunks |
| 12 | fastq-nn | FQZ9, FQZ6 | 3 | record (v2) / sequential (v1, v3, FQZ6) | FQZ9 current neural-quality FASTQ archive (160 features, dim2n/6-bit embeddings, 64-bit range coder); v2 chunked archives (`--random-access`/`--chunk-bases`/`--index`) support record/range access, v1 archives decode sequentially; v3 (`--ref`/`--paf`) reference-relative B10 sequence section + FRF1 reference SHA-256/contig metadata, decode requires `--ref`, sequential-only; header sections use structured typed-column (Wave 15D) / legacy tokenized / raw-zstd UUID-header codecs; FQZ6 legacy decode-only (87 features, R3MQ); format ID `FORMAT_FASTQ = 2`; blocks are STORE chunks of the archive (mapping A) |
| 13 | signal-sf | SF01, SFMD, SFEB, P5MD, P5SG, P5FB | 3 | sequential | SF v3 neural signal codec (ONTR SF01 v2; POD5 P5MD v1/v2 + SFMD v3 + SFEB v1 + P5SG v2/v1 + P5FB v1); SF v2 payloads (SF01 v1, SFMD v2) legacy decode-only; model embedded in bitstream; Wave 8E clean errors for record access and `get-block` seq>0 (use FST2 for block random access) |

Codec 13 (`signal-sf`) is whole-file sequential: `verify` decodes the SF stream (ONTR `SF01`
or POD5 `P5MD`/`SFMD`/`SFEB`/`P5SG`/`P5FB`) to `/dev/null` and reports all blocks ok/failed
as a unit; `recover` decodes the whole SF container to the output (or stdout) and reports all
blocks recovered/corrupt together (`recover --rebuild` is rejected with `Unsupported` for SF);
per-block resync is not available because SF blocks are not standalone-decodable.
Record and partial-block random access are also unavailable: Wave 8E makes `get-record`,
`get-read`, and `get-region` fail exit 1 with `record access is not supported for
signal-sf containers (whole-file sequential codec; use verify, dec, or recover)`, makes
`get-block` fail exit 1 for `seq > 0` with `signal-sf blocks > 0 are not standalone-decodable
(whole-file sequential codec)`, and makes `get-range` report a clean range error instead of
`CodecError.BadMagic`; use the block-based FST2 tier (`--codec signal-fst2` /
`--signal-mode fst2`) when per-block random access is required.

Compatibility policy (full matrix and rationale in [COMPATIBILITY.md](COMPATIBILITY.md)):

1. Container version is 1; unknown versions fail `BadVersion`.
2. Codec IDs are append-only; unknown IDs fail `Unsupported`.
3. Payload magics are append-only within a codec ID; decoders dispatch on magic and reject
   unknown magics with `BadMagic`. A magic/version pair is never reused for different bytes.
   Historical exception: VCF1 and VCF2 payloads share magic `VCF1` version 1 with incompatible
   layouts; the current decoder tries VCF2 then VCF1. Both are decode-only.
4. Payload versions are monotonic; readers decode all versions <= current; writers emit current
   formats only. Legacy payloads are decode-only and never emitted: `FQZ2`, `FQZ4` v1, `FQZ6`,
   `VCF1` (VCF1/VCF2 payloads), `BEDZ` v1, `BAMZ` v2/v3/v4/v5, and `SKAL`. No legacy encode aliases
   exist. Shipped decoders are retained; removing one requires a container major-version bump
   and an explicit deprecation window.
5. Blocks are independent unless the registry marks the codec sequential-only (currently FQZ5,
   whose SMix state crosses blocks; CRAM, whose raw CRAM chunks must be concatenated in order;
   FQZ9 v1/FQZ6, whose STORE chunks form one whole-file archive; and SF, whose blocks form one
   whole-file SF stream). FQZ9 v2 archives split reads into independent chunks (v1 archives
   remain sequential-only and decode via full-archive fallback); FAST5/SLOW5 inner blocks are
   independently decodable and the `.oidx` read index maps reads to inner blocks. BAMZ
   v2/v3/v4 share magic `BAMZ` and are distinguished by version byte; v2/v3 decode-only, v4
   current. BAMZ v1 rANS remains decodable.
6. Every shipped payload magic/version has a golden fixture under `tests/fixtures/legacy/` with
   SHA-256 manifest entries, byte-exact 1T/4T decode checks, `info` magic/version checks,
   `verify`, and registry status checks (`tools/legacy_conformance.py`,
   `tests/legacy_compat_tests.blood`).

POD5 disambiguation (audit finding #5): the POD5 container file header uses codec ID **1**
(`CODEC_SIGNAL`), not ID 4; `info` reports `format.name=pod5`, `payload_magic=P5MD/P5SG/P5FB`,
and `format.container_codec_id=1`, `format.container_codec=signal` explicitly. The random-access
decoder dispatches `CODEC_SIGNAL` + `P5MD/P5SG/P5FB` to `decode_pod5_block` (this was a real bug
found by the archive profile's post-encode verification on POD5; fixed in `platform/index.blood`).

## 6. Block index, selective access, and random access

Every ONTZ v1 container carries a footer index (`ONTZI` + entries + CRC32C + total length +
`ONTZIEND`). `platform/index.blood` loads it with a fast tail read and falls back to a forward
scan for footer-damaged files. `Reader` keeps one fd and uses `pread` for block payloads.
`build_record_index` and `Reader.open` detect the header format for AUTO containers from block 0
payload magic, so ONTR/FASTQ/POD5/BAM/VCF/BED containers work without a codec flag.

Sidecar record index `.oidx` (v1 baseline: `ONTZI`, header 44 B, block table 24 B/entry,
optional full u32 record offsets or counts-only, optional ONTR read-id table 24 B/entry,
footer `ONTZIEND` + CRC32C; v2 adds the region/record/read-id tables below; the current writer
emits v3, which adds a 32-byte container SHA-256 binding):

| Format | Directory mode | Record lookup | Read-id lookup |
|---|---|---|---|
| ONTR | full (u32 offsets) | `get-record` | `get-read <uuid>` |
| FASTQ | full (u32 offsets) | `get-record` | — |
| FQZ9 v2 | full (delta-varint offsets per archive chunk) | `get-record` | `get-read <uuid>` |
| FQZ9 v1 | full (single-block fallback) | `get-record` (full decode) | `get-read <uuid>` (full decode) |
| FQZ9 v3 | full (single-block fallback; requires `--ref`) | `get-record` (full decode; `--ref`) | `get-read <uuid>` (full decode; `--ref`) |
| POD5 | full (u32 offsets, blobs) | `get-record` | `get-read <uuid>` (P5MD skeleton read-id table when `n_reads == n_records`; returned ONTR header carries the requested 16-byte read_id UUID, stored payload UUID is zero) |
| BAM/BAM2 | full (u32 offsets) default; coarse optional | `get-record` | — |
| CRAM | counts-only | — | — |
| VCF | coarse (block summaries) default; full optional | `get-record` | — |
| BED | full (u32 offsets) | `get-record` | — |
| FQZ5 | sequential + opt-in checkpoints (`--checkpoints N`) | — | — |
| FAST5 | full (per-read chunk lists + inner block table) | `get-record` (raw Signal bytes) | `get-read <uuid>` (raw Signal bytes) |
| SLOW5/BLOW5 | full (meta offsets + inner block table) | `get-record` (original record bytes) | `get-read <uuid>` (original record bytes) |
| generic | none | — | — |

`.oidx` v2 (header 96 B, block table 32 B/entry, footer 20 B) adds per-record offsets, a
chromosome table, block region summaries (`min_ref/max_ref/min_pos/max_pos/max_end`), a
delta-varint directory section (zstd optional), a region section (varint ref code + zigzag pos
delta; BAM also stores end), a 24 B/record read-id table, and an optional checkpoint table with
zstd SMix snapshots. Flags: `READ_IDS=1`, `DIR_ZSTD=2`, `REGION=4`, `REGION_ZSTD=8`,
`CKPTS=16`, `REGION_COARSE=32`. `.oidx` v3 (Wave 11A; header 128 B = the v2 96 B header plus
the 32-byte SHA-256 of the container file at offset 96) keeps all v2 tables and binds the
sidecar to its container: `validate_record_index` / `validate_sidecar_file` check container
size, block size, and block count (block-indexed formats; FQZ9/FAST5/SLOW5 skip block count),
and v3 additionally verifies the container SHA-256 (`sidecar container sha256 mismatch`).
v1/v2 sidecars remain readable and are validated by container size/block size/block count
only; a sidecar built for another container is rejected cleanly (exit 1) instead of returning
wrong bytes. `index build --index full|coarse|none` selects the region index; the default
(`auto`) builds a full index for BAM and a coarse block-summary index for VCF, so VCF sidecars
stay small instead of carrying per-record offsets for millions of records. `get-region` scans
candidate blocks using the summaries and parses BAM/VCF records inside them; `get-record` uses
the directory offsets. `Reader.open_with_index` validates an existing sidecar and restores the
nearest FQZ5 checkpoint and replays; checkpoints are opt-in because the full SMix state is
large (a 5.09 MB FQZ5 container produced a 48.6 MB sidecar with `--checkpoints 3`, 9.5x the
container, for ~6-7x late-block speedup). POD5 read-id lookup maps read `i` to ordinal `i`
only when the P5MD read count equals the record count; otherwise the table is skipped
honestly.

FQZ5 is sequential-only: `Reader.decode_block(seq)` replays blocks 0..seq with shared SMix
state; `verify_file` replays once. POD5 `read_range` is rejected (use block/record access).
FQZ9 (`fastq-nn`) v2 archives (`enc --codec fastq-nn --random-access` or `--chunk-bases N`, or
`--index` which implies v2) split reads into independent chunks (default target 1,048,576
bases per chunk, at least one read per chunk) with fresh SMix/range-coder state per chunk and
one shared model section; the chunk table (48 B/entry) enables `get-record`, `get-read`, and
`get-range` by decoding only overlapping chunks. v1 archives remain decodable; `index build`
on v1 falls back to full decode and `get-record`/`get-range` decode the whole archive.
`verify_file` verifies the STORE chunks then decodes the whole archive (`raw_bytes` = decoded
FASTQ length). FAST5/SLOW5 (codecs 8/9) keep the inner F5Z2/F5Z3 and B5Z2/B5Z3 formats
unchanged; `index build` parses the inner header/meta/block table (FAST5 reconstructs a sparse
temp file from the skeleton + verbatim chunks and runs h5scan to map reads to chunks; SLOW5
parses the meta stream and block headers), and `get-record`/`get-read` decode only the inner
block(s) needed for the target record/read. FAST5 `get-record`/`get-read` return the logical
raw Signal dataset bytes (int16 LE, trimmed to dataset length); SLOW5/BLOW5 return the original
record bytes (SLOW5 line or BLOW5 8-byte size prefix + payload). `get-range` on FAST5/SLOW5
currently full-decodes the inner stream and slices the original file bytes. `get-region` is
not applicable (no region index; fails cleanly with `region index not available`).

### Random-access measurements

Wave 2B verified on the root build: `index build/show`, `get-block`, `get-range`, `get-record`,
and `get-read` work on ONTR (UUID from record 1), FASTQ (record 2), and POD5 (record 0 with
`--index`). POD5 `get-read <uuid>` returns the 54 B ONTR record with the requested 16-byte
read_id UUID patched into the header (the stored ONTR payload carries a zero UUID; `get-record`
returns the stored record unchanged); payload bytes match `get-record` (Wave 5G D20 fix).
`bench-random /tmp/signal_fast.ontz --samples 20 --range-len 4096 --json`:
`index_load_us=387`, block decode median 5,328 µs (502.1 MB/s), range median 4,658 µs, record
median 4,308 µs, 0 errors (load-dependent; the Wave 1 prototype measured 4,007 µs block /
4,364 µs record on the same container).

Wave 1 prototype measurements (`bench-random <container> --samples N --range-len 4096 --json`,
medians in µs; 0 errors in all runs; `index_load_us` includes reference loading for BAM
(`--ref demo.fasta`, 238 MB), which dominates BAM index load (~0.7–0.84 s); index parse itself
is sub-ms):

| Container | Blocks | Index load µs | Block decode median µs (MB/s) | Range median µs | Record median µs |
|---|---:|---:|---:|---:|---:|
| signal_fast | 54 | 216 | 4,007 (636.9) | 4,052 | 4,364 |
| signal_balanced | 16 | 127 | 68,001 (122.3) | 87,892 | 67,207 |
| signal_max | 2 | 99 | 571,623 (116.4) | 812,381 | — |
| signal_archive | 2 | 1,301 | 790,855 (85.5) | 552,465 | 669,149 |
| fastq_fast | 30 | 64 | 46,849 (190.0) | 80,200 | 76,389 |
| fastq_balanced | 8 | 3,907 | 1,020,427 (33.4) | 393,196 | 416,230 |
| fastq_max | 4 | 571 | 808,276 (65.9) | 723,150 | 734,866 |
| fastq_archive | 4 | 434 | 710,862 (88.2) | 817,046 | 1,105,182 |
| bam_fast | 4 | 839,552* | 289,311 (115.9) | 238,547 | — |
| bam_balanced | 8 | 701,919* | 84,674 (198.3) | 106,675 | — |
| vcf_fast | 35 | 2,855 | 299,453 (103.2) | 352,964 | — |
| vcf_max | 18 | 76 | 530,458 (120.7) | 593,689 | — |
| pod5_fast | 91 | 100 | 28,205 (430.4) | 25,192 | 26,496 |
| pod5_balanced | 91 | 540 | 87,304 (151.0) | 78,358 | 83,863 |
| pod5_max | 27 | 306 | 397,978 (110.2) | 408,000 | 392,109 |
| pod5_archive | 27 | 241 | 306,840 (190.5) | 487,077 | 483,156 |

\* BAM `index_load_us` includes loading the 238 MB `demo.fasta` reference; the container index
parse is microseconds. BAM/VCF record access is counts-only (no per-record offsets), so
`record_samples=0`. BAM/VCF random access is block/range-level; for small genomic regions a
BAM `.bai` + `samtools view region` is faster than decoding a 16–32 MiB block (documented
limitation; per-record BAM/VCF offsets remain future work).

## 7. Info JSON (`ontzip.info.v1`)

`info --json [--deep] [--ref ref.fa] [--index sidecar] <file>` returns:

- `schema: "ontzip.info.v1"`, `schema_version: 1`, `file`, `size_bytes`
- `container`: `magic`, `version`, `codec_id`, `codec`, `flags`, `index_flag`, `block_size`,
  `header_crc_ok`
- `footer`: `present`, `valid`, `entries`, `total_len`, `offset`
- `block_count`, `raw_bytes`, `payload_bytes`, `ratio`, `codec_counts` (store, signal, fastq,
  delta, pod5, bam, vcf, bam2, bed, cram, fastq_nn), `payload_magics`
- `blocks[]`: `seq`, `offset`, `comp_len`, `raw_len`, `raw_crc32c`, `codec_id`, `codec`,
  `flags`, `record_aligned`, `payload_magic`, `payload_version`, `random_access`
- `format`: `name`, `payload_magic`, `container_codec_id`, `container_codec`, and deep-only
  `records`, `bases`, `samples`, `reads`
- `record_index`: `present`, `path`, `format`, `dir_mode`, `records`, `read_ids`
- `integrity`: `header_ok`, `footer_ok`, `block_headers_ok`, `payloads_verified`, `blocks_ok`,
  `blocks_failed`
- `deep`: bool

Deep inspection decodes every block and verifies payload checksums; it computes format stats
(ONTR reads/samples, FASTQ records/bases, POD5 records/reads/samples, BAM records/bases, VCF
records, BED records). For `fastq-nn` containers the blocks are STORE chunks of the FQZ9
archive, so `raw_bytes`/`payload_bytes` count the archive chunks; `--deep` decodes the whole
archive to compute FASTQ `records`/`bases` and reports `format.payload_magic=FQZ9`. CRAM deep
inspection verifies chunk checksums but does not compute records/bases (`records` is omitted).
POD5 deep stats: `records` and `reads` both count P5SG ONTR records,
`samples` comes from P5MD. BAM `bases` sums `l_seq` at record offset +20 (fixed in Wave 2B;
requires block raw length >= 32). FAST5/SLOW5 containers report `format.name=fast5`/`slow5`,
`payload_magic=F5Z2/F5Z3`/`B5Z2/B5Z3`, `container_codec_id=8/9`, `access=record`, and
omit record counts (`records` is None); `raw_bytes`/`payload_bytes` count the inner stream
chunks. FQZ9 blocks report `access=record` (v2 chunked archives) and `access=sequential` for v1/v3
archives (v3 requires `--ref` for deep decode). Auto-detects `<path>.oidx` unless `--index` is given.

`info` text output (verified on a 6-byte STORE container, `--block-size 1024`):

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

`info --json/--deep/--ref/--index` on stdin (`info -`) is rejected with `UsageError` (exit 2);
stdin `info -` keeps the root sequential text path.

## 8. Recovery

`recover <container> [out] [--rebuild] [--ref ref.fa] [--report path] [--json]` resynchronizes
on block headers (`find_oblk`), recovers intact blocks, reports corrupt/truncated blocks, and
optionally rebuilds a new container (re-framed blocks, renumbered seq, new header/footer).
`bench-recovery` tests 10 variants: intact, truncate_50, truncate_90, truncate_footer,
truncate_mid_block, corrupt_payload, corrupt_block_header, corrupt_file_header, empty,
append_garbage. Every recovered block's raw bytes are compared against the original block raw
bytes (`verified=true` means all recovered bytes match).

Wave 2B verified on the root build: truncating the footer of `signal_fast.ontz` and running
`recover` reproduces raw bytes matching `signal_subset.ontr`; corrupting a payload and running
`recover --rebuild` produces a container that passes `verify` with 53 of 54 blocks recovered;
`bench-recovery /tmp/signal_fast.ontz --json` reports all 10 variants `verified=true`,
`truncate_footer` and `corrupt_payload` `rebuilt_ok=true`, elapsed 134–319 ms per variant.

Representative Wave 1 prototype results (`signal_fast`, 54 blocks, 138,208,120 raw B):

| Variant | Blocks seen | Recovered | Corrupt | Truncated | Resyncs | Raw bytes recovered | Verified | Rebuilt ok |
|---|---:|---:|---:|---:|---:|---:|---|---|
| intact | 54 | 54 | 0 | 0 | 0 | 138,208,120 | true | false |
| truncate_50 | 29 | 29 | 0 | 1 | 0 | 69,213,626 | true | false |
| truncate_90 | 50 | 50 | 0 | 1 | 0 | 124,228,288 | true | false |
| truncate_footer | 54 | 54 | 0 | 0 | 0 | 138,208,120 | true | true |
| truncate_mid_block | 53 | 53 | 0 | 1 | 0 | 134,742,082 | true | false |
| corrupt_payload | 54 | 53 | 1 | 0 | 0 | 135,833,416 | true | true |
| corrupt_block_header | 53 | 53 | 1 | 0 | 1 | 135,833,416 | true | false |
| corrupt_file_header | 54 | 54 | 1 | 0 | 1 | 138,208,120 | true | false |
| empty | 0 | 0 | 0 | 0 | 0 | 0 | true | false |
| append_garbage | 54 | 54 | 0 | 0 | 0 | 138,208,120 | true | false |

All 10 variants verified true on `signal_fast`, `fastq_fast`, `generic_fast`, `vcf_fast`,
`bam_fast`, and `pod5_fast` in the Wave 1 prototype. `corrupt_block_header` loses the corrupted
block itself (resync finds the next block); `corrupt_file_header` recovers all blocks via
resync; `truncate_footer` and `corrupt_payload` rebuild successfully. Wave 2G2 made
`recover`/`bench-recovery` stream in 8 MiB chunks for block codecs (all 10 variants verified;
`truncate_footer`/`corrupt_payload` rebuilt_ok); Wave 5F streams the input in 8 MiB chunks
(see §11) and cleans its `.ontzip-tmp` file on rebuild/rename failure. FQZ5 recovery is
sequential and requires replaying from block 0; BAM/FQZR recovery needs `--ref`.

**signal-sf recovery/verify (Wave 2H1, Wave 5F errors)**: SF containers are whole-file
sequential, so `recover` uses `recover_sf`: it decodes the whole SF container (multi-block
ONTR `SF01` or POD5 `P5MD`/`SFMD`/`SFEB`/`P5SG`/`P5FB`) to the output (or stdout), reports
every block as `recovered` when the decode succeeds or `corrupt` when it fails, and rejects
`--rebuild` with `Invalid { reason: "recover --rebuild is not supported for signal-sf
containers; use recover without --rebuild" }`. There is no per-block resync for SF. `verify`
on an SF container runs the same whole-file SF decode to `/dev/null` and reports
`blocks_ok`/`blocks_failed` and `raw_bytes` from the SF info schema (it does not
independently verify per-block CRC32C/XXH64). `index build` and `bench-recovery` on SF
containers fail with clear `Invalid` messages (Wave 5F).

## 9. Interoperability

### POD5 → ONTR

`pod5-to-ontr <in.pod5> <out.ontr> [--stride N] [--limit N]` wraps the native POD5 reader.
Wave 2B verified byte-identical on the exact corpus:

```sh
./build/ontzip pod5-to-ontr corpora/chrom_acc_576.pod5 /tmp/chrom_stride4.ontr --stride 4
shasum -a 256 /tmp/chrom_stride4.ontr corpora/signal_subset.ontr
# b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d  both
```

A tiny POD5 round-trip (`pod5-to-ontr` then `enc --codec signal` / `dec`) is also covered in
`tests/platform_tests.blood`.

### BAM → SAM

`bam2sam [in] [out] [--ref ref.fa]` accepts raw/BGZF BAM or an ONTZ BAM/BAM2 container. Output
includes the SAM header and matches `samtools view -h --no-PG` byte-for-byte. File inputs are
streamed block-by-block; stdin is buffered in memory.

```sh
samtools view -h --no-PG corpora/wave2/demo.bam | shasum -a 256
# 7261aa7248eabd5335f3bef64bbe8da70307585af3b5f351e868322cde3240bb
./build/ontzip bam2sam corpora/wave2/demo.bam - | shasum -a 256
# 7261aa7248eabd5335f3bef64bbe8da70307585af3b5f351e868322cde3240bb
./build/ontzip bam2sam --ref corpora/wave2/demo.fasta /tmp/bam_fast.ontz - | shasum -a 256
# 7261aa7248eabd5335f3bef64bbe8da70307585af3b5f351e868322cde3240bb
```

Wave 2B verified the same SHA-256 on raw `demo.bam` and on the ONTZ BAM container (the container
needs `--ref demo.fasta`); a small BAM2 container (`small.bam`) also matches `samtools view -h
--no-PG`. `demo_tumor.bam` (207,601,904 B): `samtools view -h --no-PG` and `bam2sam` both give
SHA-256 `dc516cf2e22dd9e6ce6bff42ca5f60f1cf29c7ea6c1fa948e5f8805783a919a3` (Wave 1 prototype
in-memory run: 6.93 s wall / 1.06 s user, 1,477,361,664 B peak RSS; Wave 2B streams file
inputs).

Note: `samtools view` without `-h` omits the header; `samtools view -h` adds a `@PG` line
unless `--no-PG` is passed. The converter normalizes BAM-only integer aux types
(`c/C/s/S/I`) to SAM `i` (found and fixed during verification: `NM:i:1588` was emitted as
`NM:S:1588` before the fix).

### VCF → BCF / VCF.gz

BCF conversion is deferred: `bcftools` is not installed in this environment, so a BCF writer
could not be verified. VCF → VCF.gz is a pipe with `bgzip`:

```sh
./build/ontzip dec vcf.ontz - | bgzip -c > out.vcf.gz
```

The VCF codec itself is verified byte-identical to raw VCF (`de5edef1…` on
`giab_hg001_happy.vcf.gz`). Future roadmap: BCF 2.2 writer/reader once `bcftools` is available
for verification, plus `tabix` index generation.

### Table / Parquet

`table enc|dec [--mode auto|columnar|fastq] [in] [out]` wraps the PQT0/PQTZ table codec with
validation and atomic output. `happy_200k.pqt0` → 2,679,418 B, round-trip SHA matches
`e4960af6…`. Root `enc --codec auto` on PQT0 now routes to the streaming table codec and emits
PQTZ (`format=pqt0`, `codec=table`, `signal_mode=table`, `block_size=0`); `dec` detects PQTZ and
streams back to PQT0. Explicit `--codec store` or `--codec delta` keeps generic ONTZ as an
escape hatch. The tradeoff is honest: table routing is 17.3x smaller than generic delta on
`happy_200k.pqt0` (2,679,418 B vs 46,309,263 B) but ~80x slower to encode (5.2 s vs 0.06 s) and
uses more RSS (184.6 MB vs 54.6 MB); decode is 0.54 s / 68 MB. Parquet (`PAR1`) has no Blood
reader and stays generic bytes (reported as `format=parquet`); it does not pretend to be a
columnar codec.

## 10. Audit findings coverage

All audit findings from the Wave 1 audit are addressed in the integrated root build:

| Audit finding | Wave 2B root status |
|---|---|
| 1. `ontzip table` ignores `--threads`/`--ref`; README quick start fails; `--mode sam` silently maps to auto | `src/table/stream.blood` rejects `--threads`, `--ref`, and unknown `--mode` (including `sam`) with exit 2; README/USAGE examples updated |
| 2. `bench --codec bam/vcf/bam2 -` fails I/O; `bench --codec auto -` on BAM stdin falls back generic | `bench` accepts stdin for BAM/BAM2/VCF/POD5/gzip FASTQ; `--codec auto` on BAM stdin detects BAM; `--breakdown` works for all codecs |
| 3. gzipped FASTQ not auto-decompressed | `GzBlockReader` streams gzip FASTQ/ONTR through the encoder (single/multi-member); gzip + `--ref`/`fastq-cons`/`fastq-nn` rejected exit 2 |
| 4. `--codec auto` stores Parquet/PQT0 (46.3 MB vs 2.68 MB) | `enc` reports `format=parquet`/`pqt0` honestly; `table enc` produces 2,679,418 B on `happy_200k.pqt0` with round-trip SHA |
| 5. POD5 header codec is CODEC_SIGNAL (1), not CODEC_POD5 (4); info special-cases | `info` reports `format.name=pod5`, `payload_magic`, `container_codec_id=1`, `container_codec=signal`; random-access decoder dispatches P5MD/P5SG/P5FB under codec 1 |
| 6. Failed enc leaves partial output; table/bench read whole input | `enc`/`dec`/`table` write temp sibling + rename on success; failed validation/verify leaves no partial output and preserves existing output; `table` uses `write_file_atomic`; `bench-random` uses `pread` per block |
| 7. Oversized BAM/VCF records encode then fail decode | `enc` rejects blocks exceeding `block_size + ONTR_EXTENSION_CAP` (4 MiB) with `CodecError.TooLarge` (exit 1) and leaves no output |
| 8. `bench --breakdown` ignored for BAM/VCF/POD5 | `bench_decode_breakdown_ref` wired for BAM/BAM2/VCF/POD5/BED/FASTQ/generic |

## 11. Limitations and open items

- **BAM/VCF/CRAM record index**: `.oidx` v3 provides per-record offsets, region summaries, and
  container SHA-256 binding
  for BAM (full default) and VCF (coarse default, full optional); CRAM remains counts-only.
  BAM/VCF region queries still decode whole candidate blocks; `samtools` + `.bai` can be faster
  for small regions. VCF full sidecars are expensive (13.05 MB for a 21.19 MB container, 61.6%)
  so coarse is the default; coarse `region_at` returns none and `get-region` scans candidate
  blocks.
- **CRAM caveats**: native CRAM v3.1 v2 is smaller than samtools default on all three corpora
  (-0.892% tumor, -0.805% normal, -26.856% demo); integrated gzip is self-contained
  dynamic-Huffman; MD/NM are regenerated on decode and matching `RG:Z` is omitted; level 6 is
  the CLI default and level 9 is available through the native API; bzip2/lzma decode is
  macOS-only; archive methods 4/6/7 and tok3 arith fail cleanly; encode is single-threaded and
  requires a BAM file path + `--ref`; decode requires `--ref`.
- **BAMZ v2/v3/v4/v5/v6**: payload version 6 (AUX_MM predict-from-SEQ `MM6` + 640×2 int8
  MLP quality model v5 + B4 global AUX/dedupe) is current; v2/v3/v4/v5 are legacy decode-only
  and decode in the current build alongside v6. Encode/decode are compute-bound on the int8
  MLP and sequence/quality modeling; BAMZ v1 rANS remains the fast path.
- **POD5 read-id lookup**: the P5MD skeleton read-id table maps read `i` to ordinal `i` only
  when `n_reads == n_records`; otherwise the table is skipped honestly (e.g., `tiny_vbz.pod5`
  and `tiny_uncompressed.pod5` have 4 reads vs 3 records).
- **FQZ5 random access**: sequential-only by design; `Reader` replays 0..seq. Opt-in
  checkpoints (`--checkpoints N`) store zstd SMix snapshots and restore the nearest one; the
  sidecar is 9.5x the container (48.6 MB for 5.09 MB) for ~6-7x late-block speedup, so the
  default is 0.
- **FAST5/SLOW5**: whole-file codecs (inner F5Z2/F5Z3 or B5Z2/B5Z3 stream encoded/decoded
  in memory); `.oidx` read indexes enable `get-record`/`get-read` by decoding only the needed
  inner block(s) (Wave 4B); `get-range` full-decodes and slices the original file; `get-region`
  is not applicable; `--ref` is rejected; SF variants require `--model` for encode/bench and
  embed the model in the bitstream; `info` `raw_bytes` is the inner stream size, not the
  original file size; FAST5 stdin input is staged to a temporary file for the HDF5 scan.
- **FQZ9 (`fastq-nn`)**: whole-file codec (archive encoded/decoded in memory; build `2112a80`, unchanged on Wave 5G,
  peak RSS, Wave 4C: gm 653,377,536 B enc / 778,518,528 B dec, zymo 1,722,040,320 B /
  1,697,054,720 B, 16S 2,362,998,784 B / 2,837,446,656 B; pre-4C baseline gm 1.29 GB /
  0.91 GB, zymo 3.93 GB / 2.34 GB, 16S 4.42 GB / 3.13 GB); v1 archives are sequential;
  v2 chunked archives (`--random-access`/`--chunk-bases`/`--index`) support record/range
  access by decoding only overlapping chunks (Wave 4B); requires 4-line FASTQ with UUID
  headers, plus line exactly `+`, and quality bytes inside the model alphabet; `--threads`
  clamps to 1..4 and is stored in the archive; gzip input is rejected (pipe `gzip -dc`);
  `--ref` is rejected. Streaming/checkpointed FQZ9 is future work. Legacy FQZ6 archives decode
  (decode-only; embedded model, no external model file needed).
- **Recovery memory**: `recover`/`bench-recovery` stream in 8 MiB chunks; `corrupt_block_header`
  loses the corrupted block (resync finds the next block). signal-sf containers use whole-file
  `recover_sf` (no per-block resync; `--rebuild` rejected); `verify` on SF runs a whole-file
  decode. FQZ5 corrupt-block recovery loses sequential state and marks subsequent blocks
  corrupt (`fqz5 state lost`); FQZ5 `bench-recovery` is slow (~79 s) and sidecar checkpoints
  are not used in recover.
- **Interop**: `bam2sam` streams file and stdin inputs (raw/BGZF and ONTZ); VCF→BCF deferred
  until `bcftools` is available. `pod5-to-ontr` verified byte-identical on `chrom_acc_576.pod5
  --stride 4`.
- **Table**: root `enc --codec auto` routes PQT0 to the streaming table codec (PQTZ); explicit
  `--codec store`/`delta` keeps generic ONTZ. Parquet (`PAR1`) has no Blood reader and stays
  generic. Table routing is 17.3x smaller but ~80x slower to encode and uses more RSS than
  generic delta (184.6 MB vs 54.6 MB).
- **Streaming bench**: BAM RSS remains ~1.12 GB (238 MB reference + decode buffers); BED and
  CRAM bench still use the in-memory paths; PQT0 bench routes to table regardless of requested
  codec; FQZ5 in a mixed parallel batch fails cleanly (`fqz5 block in parallel batch`).
- **Profiles**: POD5 `max`/`archive` (64 MiB SCM3) is larger than `balanced` (8 MiB SCM3) on
  plasmid; consider per-format block-size tuning. FASTQ `max` streaming (85.63 MB) is +0.64%
  vs SPRING; single-block FQZ4 v2 (84.03 MB) is -1.23% but not produced by the 64 MiB streaming
  profile.
- **VCF4/BEDZ compatibility**: VCF4 beats BGZF on both small and SV VCFs (GIAB 20,601,834 B,
  Tier 1 10,469,194 B, SUP 20,639,970 B containers; VCF3 legacy 21,033,368 / 10,472,603 /
  20,641,831 B) and uses no reference FASTA; VCF3/VCF2/VCF1 payloads decode (decode-only).
  BEDZ v2 is current and legacy BEDZ v1 archives decode (decode-only).

## 12. Reproduce

```sh
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
blood check && blood lint && blood test && blood build -o build/ontzip
./build/ontzip selftest
./build/ontzip profiles --json
./build/ontzip codecs --json
# profile matrix example (signal):
/usr/bin/time -l ./build/ontzip enc --profile balanced --threads 4 --json \
  corpora/signal_subset.ontr /tmp/signal_balanced.ontz
./build/ontzip dec --threads 4 --json /tmp/signal_balanced.ontz /dev/null
./build/ontzip index build /tmp/signal_balanced.ontz --json
./build/ontzip bench-random /tmp/signal_balanced.ontz --samples 50 --range-len 4096 --json
./build/ontzip bench-recovery /tmp/signal_balanced.ontz --json
```

Wave 2B manual verification scratch commands (all in `/tmp/ontzip-w2b`, cleaned after the run):
profile encodes on signal/FASTQ/BAM/VCF/POD5/BED/table, gzip streaming, `info --json --deep`,
`verify` good/corrupt, `index build/show`, `get-block/get-range/get-record/get-read`, `recover`
truncate/corrupt `--rebuild`, `bench-random`, `bench-recovery`, `bam2sam` SHA checks,
`pod5-to-ontr --stride 4`, atomic-output sentinel checks, and oversized-record rejection.

## 13. Wave 2C integration notes (BAMZ v3 + native CRAM v3.1)

CRAM numbers in this section are superseded by CRAM v2 in §15; BAMZ v3 remains historical
(BAMZ v6 is current).

- **BAMZ v3**: `src/ffi/bamz2.c`, `src/ffi/bamz2_common.h`, `src/ffi/bamz2_feat.h`,
  `src/ffi/bamz2_model.h` regenerated from `model.bamq` (564,912 B); `src/bam/v2.blood` API
  unchanged. Payload version 2 -> 3; registry `MagicDef` BAMZ codec 7 version 3 (legacy
  decode-only in the current build). Root CLI 8 MiB
  blocks (4T): tumor 95,011,691 B (3.3858 b/base, -13.79% vs CRAM v3.1), normal 42,775,170 B
  (3.5248 b/b, -11.27%), demo 31,324,387 B (3.5084 b/b, -41.92%); decoded BAM SHA-256 matches
  raw BAM on all three.
- **Native CRAM v3.1**: `src/cram/{cram.blood,stream.blood,cram_native.c,cram_codecs.c,
  cram_tok3.c,cram_md5.c,cram_gzip.c}`; `CODEC_CRAM = 11`, `FORMAT_CRAM = 9`, payload magic
  `CRAM` version 3, sequential. BAM -> CRAM v3.1 in C (no htslib) -> ONTZ blocks storing raw
  CRAM chunks (default 8 MiB, `raw_len == comp_len`, flags 0); `dec --ref` concatenates chunks
  and decodes CRAM -> SAM directly to the output path (atomic temp + rename). External CRAM is
  auto-detected by `CRAM` magic; CRAM input is decode-only; encode requires a BAM file path and
  `--ref`; decode requires `--ref`. `info` shows `codec: cram (11)` and `cram=`; `verify`,
  `index build/show`, `bench --codec cram` work. Results (8 MiB blocks): tumor 113,431,211 B
  (+2.92% vs samtools CRAM v3.1 default), normal 49,526,174 B (+2.74%), demo 41,417,884 B
  (-23.21%); SAM SHA-256 matches `samtools view -h --no-PG -T ref` on all three. External
  fixtures default/bzip2/lzma decode matches samtools; archive CRAM fails cleanly at method 6
  with `unsupported block method=6` and leaves no output.
- **Tests/gates**: `tests/cram_tests.blood` (3 tests) + `tests/fixtures/cram/`; BAMZ v3 test
  added to `tests/bam_tests.blood`; invalid-codec tests updated 11 -> 12; registry codecs 10;
  `CramC` added to test `provide` blocks. `blood check` ok; `blood lint` 0 findings; `blood
  test` 215/215; `blood build -o build/ontzip` ok; `./build/ontzip selftest` 26/26; `make linux`
  ok; `build/ontzip` 4,152,835 B sha256
  `26aa1b99d542a01d61d5e0cde4d144e43d66138b441bd0f1b2ebf3a8e91b5fac`; `build/ontzip-linux`
  4,557,192 B static x86-64 ELF sha256
  `0d150b5917b9caa174eeeaa038409e4a7abd4cdf896ff39eec3406bb6efb826a` (runtime on x86-64 Linux
  unverified locally). Conformance/red-team/fuzz suites were not rerun for Wave 2C.

## 14. Wave 2F integration notes (FAST5 + SLOW5/BLOW5)

- **Codecs**: `src/fast5/` (`fast5_v2.blood`, `block.blood`, `codec.blood`, `stream.blood`)
  and `src/slow5/` (`slow5_v2.blood`, `codec.blood`, `stream.blood`) wrap C sources
  `src/ffi/{fast5_v2.c,slow5_v2.c,h5scan.c,h5scan_fast5_adapter.c,sf_block_impl.c,
  vbz_wrap145.c,vbz_wrap148.c,zstd145_lib.c,zstd148_lib.c}` plus vendored zstd 1.4.5/1.4.8
  (symbol-prefixed `zstd145_`/`zstd148_`) and zlib 1.2.12 (`Z_PREFIX`). FAST5 uses
  `CODEC_FAST5 = 8`, `FORMAT_FAST5 = 10`, payload magics `F5Z2` (v2) / `F5Z3` (v3, SF);
  SLOW5/BLOW5 uses `CODEC_SLOW5 = 9`, `FORMAT_SLOW5 = 11`, payload magics `B5Z2` (v2) /
  `B5Z3` (v3, SF).
- **Mapping A**: ONTZ file/block codec is 8 or 9; blocks are `CODEC_STORE` chunks of the inner
  F5Z2/F5Z3 or B5Z2/B5Z3 byte stream (default 8 MiB chunks), flags 0, `raw_len == comp_len`,
  CRC32C + XXH64 per chunk, footer index. Decode concatenates the STORE chunks and runs the
  inner decoder. ONTZ framing adds 112 B for a 1-block file (16 B header + 40 B block header +
  56 B footer); 12 blocks add 816 B, 11 blocks 752 B, 79 blocks 5,104 B, 77 blocks 4,976 B.
- **CLI**: `--codec fast5`/`slow5`/`blow5` emit F5Z2/B5Z2 by default;
  `--codec fast5-sf`/`slow5-sf`/`blow5-sf` require `--model <model.sfm>` and emit
  F5Z3/B5Z3 with the embedded model (decode reads the embedded model and needs no `--model`).
  `--ref` is rejected (exit 2); `--index` builds a `.oidx` read index (Wave 4B);
  `--signal-mode` is not supported with these codecs; `--block-size` controls the STORE chunk
  size (default 8 MiB); `--verify` verifies
  the STORE chunks then decodes the inner stream; `bench --codec fast5|slow5|blow5` checks
  single-thread/multi-thread container byte-identity and round-trip. `--codec auto` detects
  FAST5 (HDF5 signature) and SLOW5/BLOW5 (BLOW5 magic, `#slow5_version`, or `@` header with
  tab-separated fields and a >=7-tab data line).
- **Results** (byte-exact SHA-256 round-trips; inner sizes match the reference prototypes):
  - `ssm1.fast5` 265,252 -> 55,685 B (inner F5Z2 55,573 B, 1 block).
  - `single_fast5_v0.6.fast5` 31,379 -> 11,025 B.
  - `PAF27096_pass_d9de0dac_0.fast5` 149,411,680 -> F5Z2 93,610,396 B (inner 93,609,580 B,
    12 blocks); F5Z3 with `model_paf_fast5_fast64.sfm` 92,943,292 B on build `2112a80`
    (unchanged on Wave 5G; 92,945,118 B pre-2G4 SF, inner 92,944,302 B, 12 blocks).
  - `test1.slow5` 20,281,193 -> 4,048,238 B (inner B5Z2 4,048,126 B); `test1.blow5`
    6,202,664 -> 4,048,872 B (inner 4,048,760 B); `example3.blow5` 706,116 -> 657,742 B
    (inner 657,630 B).
  - `paf_zstd_svb.blow5` 97,491,274 -> B5Z2 92,604,020 B (inner 92,603,204 B, 12 blocks);
    B5Z3 with `model_paf_blow5_fast64.sfm` 91,908,126 B on build `2112a80` (unchanged on Wave
    5G; 91,909,804 B pre-2G4 SF, inner 91,909,052 B, 11 blocks).
  - `uhr_rna004_20k.blow5` 719,411,836 -> B5Z2 655,761,223 B (inner 655,756,119 B, 79 blocks);
    B5Z3 with `model_uhr_fast64.sfm --sf-lr 0.003 --sf-bias-mode 15` 644,903,446 B on build
    `2112a80` (unchanged on Wave 5G; 644,904,128 B pre-2G4 SF, inner 644,899,152 B, 77 blocks).
  - Small SF fixtures (`ssm1.fast5`, `example3.blow5`, `test1.slow5`) round-trip byte-exact
    and emit F5Z3/B5Z3 magic with `model_len=0` when SF is not selected by the encoder.
- **Tests/gates**: `tests/fast5_slow5_tests.blood` (3 tests) + `tests/fixtures/fast5/` and
  `tests/fixtures/slow5/`; registry codec count updated 11 -> 13 in
  `tests/platform_tests.blood` and `tests/cram_tests.blood`; selftest adds FAST5/SLOW5
  mapping and a SLOW5 round-trip (33/33). `blood check` ok; `blood lint` 0 findings;
  `blood test` 234/234; `blood build -o build/ontzip` ok; `./build/ontzip selftest` 33/33;
  `make linux` ok; `build/ontzip` 7,807,443 B sha256
  `61b68d5efff4f4efe022debe30c84375cc6da25db7ef2e9905be986e0e6185a0`; `build/ontzip-linux`
  7,712,376 B static x86-64 ELF sha256
  `3da33594dee2524d4fb1cb1db98afa943b5dfe9a1a0cb9c71494974b68f435ff` (runtime on x86-64 Linux
  unverified locally). Conformance/red-team/fuzz suites were not rerun for Wave 2F.
  Build `2112a80` (unchanged on Wave 5G) SF v3 values: F5Z3 92,943,292 B, B5Z3 PAF 91,908,126 B,
  B5Z3 uhr 644,903,446 B (decoded SHAs unchanged; see SPEC correction 95).

## 15. Wave 2G1 integration notes (VCF3 + CRAM v2 + BEDZ v2)

- **VCF3**: `src/vcf/{codec,rans,stream}.blood`; codec ID 6, payload magic `VCF3` version 1,
  `VCFR` fallback; registry format_version 3, MagicDef `VCF3` v1 current and `VCF1` v1
  legacy-decode. VCF3 keeps
  the VCF2 rANS core and adds named zstd-19/raw side streams, long REF/ALT (>64 B), INFO
  strategies (derived END/SVLEN, ANN split, RNAMES 122-bit UUID packing, ClusterIDs/
  ExactMatchIDs/REFWIDENED, generic `i:<KEY>`), ID prefix/number/suffix coding, and 32 MiB-tuned
  contexts. `src/vcf/rans.blood` cost vector 48 with `col`/`col_cost` per-column tracking;
  `src/vcf/stream.blood` cuts blocks at the first newline at or after `block_size`. Results
  (root CLI): GIAB 32M 21,031,080 B payload / 21,033,368 B container (35 blocks, 28.7272
  bits/record; -79.440% vs BGZF, -0.745% vs VCF2, -68.367% vs zstd -19); GIAB 64M 20,899,323 /
  20,900,523 B (18 blocks); Tier1 10,472,235 / 10,472,603 B (5 blocks; -59.311% vs BGZF,
  -60.691% vs VCF2); SUP 20,640,695 / 20,641,831 B (17 blocks; -53.130% vs BGZF, -86.118% vs
  VCF2); all SHA-256 match. Bench GIAB 32M: 1T enc 163.8 / dec 175.0 MB/s, 4T enc 443.7 / dec
  559.5 MB/s, RSS 1,426.7 MB; streaming 4T GIAB enc 2.73 s / dec 4.24 s, Tier1 enc 7.35 s / dec
  0.48 s, SUP enc 5.08 s / dec 1.30 s. Legacy VCF1/VCF2 payloads decode (decode-only). 14 tests in
  `tests/vcf_tests.blood`.
- **CRAM v2**: `src/cram/{cram_native.c,cram_codecs.c,cram_codecs.h,cram_md5.c,cram_gzip.c}`
  ported from the v2 codec; `src/cram/stream.blood` uses level 6, `cram.blood` exposes the
  level parameter; level-9 fixture round-trip test added. Adds dynamic-Huffman DEFLATE, MD/NM/RG
  omission and regeneration, feature-encoding fixes, rANS variant pruning keyed by content id,
  rANS-only selection for QS/FP/FC/BS/DL/BA, and decode speed work. Results (level 6, 8 MiB
  blocks): tumor 109,228,327 B stream / 109,229,271 B container (14 blocks, 3.8924 b/base;
  -0.892% vs samtools default 110,211,085 B, -3.704% vs CRAM v3 113,430,267 B); normal
  47,817,698 / 47,818,130 B (6 blocks; -0.805% / -3.449%); demo 39,451,337 / 39,451,705 B (5
  blocks; -26.856% / -4.747%). Writer->htslib SHAs `6dfe71de…` / `7c707cf8…` / `557f9e54…`;
  htslib->reader SAM SHAs `dc516cf2…` / `fb520c2a…` / `7261aa72…`; quickcheck ok all. Root
  `bench --codec cram` tumor: enc 38.4 / dec 464.8 MB/s, RSS 906.8 MB. Level 9 optional via
  native API; codec-level tumor L9 109,136,964 B (3.8892 b/base). 4 tests in
  `tests/cram_tests.blood`; `tests/fixtures/cram/sample.sam` updated to v2 writer tag order (MD
  before NM).
- **BEDZ v2**: `src/bed/codec.blood`; codec ID 10, payload `BEDZ` version 2, registry
  format_version 2, MagicDef version 2. Adds rich models (BED3 START context, end-derived DNA
  START, 186,624-context DNA, DNA_ALT paired alt column, order-2 DICT, derived `D_SUB2`/
  `D_SUB3`/`D_PCT`, gap mode selection, `RICH_MIN_LINES = 100,000` per block). Results (32 MiB
  blocks; BEDZ container / root ONTZ container): GIAB 10,745,551 / 10,745,826 B (5 blocks;
  -66.090% vs zstd -19, -73.814% vs gzip -9, -5.236% vs v1); pileup 7,133,924 / 7,134,583 B
  (13 blocks; -81.561% vs zstd -19, -86.764% vs gzip -9, -32.234% vs v1); draft 1,213,935 /
  1,214,018 B; trf 963,064 / 963,147 B; calls 962 / 1,045 B; v4.2.1 1,214,448 / 1,214,531 B;
  sv_tier1 119,525 / 119,608 B. All 7 files SHA-256 match and beat gzip -9, bgzip -l 9, and
  zstd -19. Root ONTZ adds 83 B for 1 block, 275 B for 5 blocks, 659 B for 13 blocks
  (83 + 48*(nblocks-1)). Root `bench --codec bed` (4T): GIAB enc 193.0 / dec 259.4 MB/s, RSS
  412.1 MB; pileup enc 454.5 / dec 719.1 MB/s, RSS 1,051.3 MB. Legacy BEDZ v1 archives decode
  (decode-only). 20 tests in `tests/bed_tests.blood`.
- **Tests/gates**: `src/io.blood` selftest checks BEDZ compat 2 and VCF3 magic/compat;
  `tests/platform_tests.blood` updated for BEDZ compat 2, VCF3 magic, format_version checks.
  Full suite 242/242 (vcf_tests 14, bed_tests 20, cram_tests 4), selftest 33/33; `blood check`
  ok; `blood lint` 0 findings; `blood build -o build/ontzip` ok; `make linux` ok. Conformance/
  red-team/fuzz suites were not rerun for Wave 2G1.

## 16. Wave 2G2 integration notes (platform v2 + ONTC corpus layer)

- **`.oidx` v2**: 96 B header, 32 B block entries, chrom table, block region summaries,
  delta-varint directory (zstd optional), region section (varint ref code + zigzag pos delta;
  BAM also end), 24 B read-id entries, checkpoint table + zstd SMix snapshots, 20 B footer.
  Flags `READ_IDS=1`, `DIR_ZSTD=2`, `REGION=4`, `REGION_ZSTD=8`, `CKPTS=16`,
  `REGION_COARSE=32`; v1 sidecars remain readable. (Wave 11A bumps the writer to v3: 128 B
  header adding the 32-byte container SHA-256 at offset 96; v1/v2 sidecars remain readable and
  are validated by container size/block size/block count — see §6 and §30.) `index build --index full|coarse|none`
  defaults to `auto` = full for BAM, coarse for VCF; `get-region` scans candidate blocks via
  summaries and parses BAM/VCF records; `get-record` uses directory offsets; `get-read` uses the
  POD5 read-id table from the P5MD skeleton Arrow reads table (mapping only when
  `n_reads == n_records`); `get-block --index` restores the nearest FQZ5 checkpoint and
  replays; `bench-random --index` samples regions. Measured sidecars: BAM 46,159 B for a
  39,582,837 B container (flags 14, 6,632 records, 195 chroms, 1,743 ms); VCF full 13,049,538 B
  for a 21,191,237 B container (flags 14, 5,856,769 records, 22 chroms, 12,101 ms; 61.6% of
  container, so coarse is default); POD5 28,308 B for a 232,393,550 B container (flags 3, 966
  read ids, 2,067 ms); FQZ5 `--checkpoints 3` 48,573,880 B for a 5,090,889 B container (flags
  18, 2 checkpoints at block_seq 3 and 6, 6,894 ms, 9.54x container; `get-block 6` 6,866 ms
  without sidecar vs 1,095 ms with sidecar; `bench-random --samples 8` 58.2 s -> 43.6 s).
- **Streaming platform paths**: `recover`/`bench-recovery` stream in 8 MiB chunks (all 10
  corruption/truncation variants verified; `truncate_footer`/`corrupt_payload` rebuilt_ok; FQZ5
  corrupt-block recovery loses sequential state and marks later blocks corrupt; FQZ5
  bench-recovery ~79 s); `bam2sam` streams file and stdin inputs (raw/BGZF and ONTZ; stdin
  SHA-256 matches samtools; direct RSS 49 MB raw / 861 MB ONTZ with ref); `bench` streams
  (`cmd_bench_stream`; RSS 4.1x lower on signal 174.5 MB vs 722 MB, 6.8x lower on FASTQ
  201.5 MB vs 1,429 MB, ~9-11% slower; BAM 1.12 GB RSS due to ref + decode buffers; BED and
  CRAM bench remain in-memory; PQT0 bench routes to table regardless of requested codec).
- **PQT0 routing and streaming table**: root `enc --codec auto` routes PQT0 to streaming table
  PQTZ (`format=pqt0`, `codec=table`, `signal_mode=table`, `block_size=0`); `dec` detects PQTZ;
  explicit `--codec store`/`delta` keeps generic ONTZ. `happy_200k.pqt0`: 46,308,634 B ->
  2,679,418 B (11 blocks, 17.283x, 5.20 s enc, 184.6 MB RSS; output SHA-256 `da11898d…`;
  decode 0.54 s / 68 MB, SHA-256 `e4960af6…` matches original) vs generic delta 46,309,263 B
  (0.06 s, 54.6 MB RSS): 17.3x smaller but ~80x slower encode and higher RSS. Parquet (`PAR1`)
  stays generic (no Blood reader). Streaming table: 46,308,634 -> 2,679,418 B, 4.99 s,
  188.7 MB RSS; decode 0.50 s, 67.2 MB RSS; stdin/stdout verified; temp spool cleaned.
- **ONTC corpus layer**: `src/corpus/{ffi,util,recipe,archive,extract,cli}.blood` and
  `src/ffi/corpus_ffi.c`; `package.blood` adds `corpus_*` symbols and c_source; `src/io.blood`
  dispatches `corpus`; `src/main.blood` provides `ontzip.corpus.ffi.CorpusC`. Commands:
  `corpus create <manifest.tsv|files...> <out.ontc> [--block-size N] [--level N]
  [--min-chunk N] [--max-chunk N] [--mask-bits N] [--codec-block-size N] [--threads N]`,
  `corpus info|list|verify <archive.ontc>`, `corpus extract <archive.ontc> <member> [out|-]
  [--threads N]`, `corpus range <archive.ontc> <member> <offset> <len> <out>`, `corpus ref
  <archive.ontc> <ref-name> <out> [--threads N]`, `corpus selftest`. Manifest columns:
  `path`, `mode`, `ref_name`, `codec`, `member_name`; modes `best`, `auto`, `raw`, `ref`,
  `recipe`, `ontz`, `ontz+recipe`, `ontz+auto`. In-process codecs via
  `ontzip.platform.api.encode_file`/`decode_file`; no external commands. ONTC v1: 96 B header,
  24 B block table entries, zstd-19 blocks with level-1 probe, 32 B chunk table entries
  (16 B hash, raw_len, block_id, offset_in_block, crc32c), metadata with member/ref/chunk/
  block tables and member `needed_contigs`. Recipes: gzip (level 6/9/1 recompress-match),
  BGZF (vendored libdeflate 1.27 levels 6/7 + zlib 6/9; unmatched blocks stored as exceptions), FASTA (per-contig sequence-only
  content + header/width/trailing recipe). Refs: FASTA members with contig name/length/hash/
  offset/byte-length; BAM/BAM2/CRAM extraction materializes only `needed_contigs` parsed from
  the BAM header that exist in the reference (header contigs absent from the reference are skipped); `corpus ref` extracts full ref. Extraction verifies SHA-256 of original and
  logical content and sizes; temp files in `/tmp/ontc_<pid>_<idx>_*` are removed. `corpus
  range` supports raw, BGZF-recipe, and FASTA-recipe members (chunk-level random access; FASTA
  range accounts for per-contig sequence offsets) and rejects ONTZ and gzip-recipe members with
  `Unsupported`. Tests: `tests/corpus_tests.blood` 9 tests; `tests/platform_v2_tests.blood`
  5 tests; `tests/fast5_slow5_tests.blood` adds a regression test that FASTQ headers with
  tabs are not misdetected as SLOW5; full suite 257/257. Two root bugs exposed by the
  representative corpus were fixed: `looks_like_slow5` misdetected FASTQ headers containing
  tabs as SLOW5 (`plasmid_basecalls.fastq`), and BAM header contigs absent from the reference
  are now skipped during ref materialization (`demo.bam`/`demo_normal.bam` headers list 195
  GRCh38 contigs while `demo.fasta` has 3 and `chr20.fna` has 1).
- **Representative ONTC archive** (16 members, 3 refs; manifest modes/codecs as above): **1,774,225,934 B** vs raw **2,600,545,666 B** (-31.77%), tar+zstd -19 -T4 **2,342,583,675 B** (-24.26%; 372.65 s real / 636.98 s user, max RSS 777,158,656 B), per-file ONTZ content-level baseline **2,005,926,535 B** (-11.55%; saved 231,700,601 B), per-file byte-exact ONTZ baseline **2,436,673,752 B** (-27.19%; saved 662,447,818 B). The content-level baseline sums ONTZ member content sizes (demo.bam 31,230,633; demo_normal 42,465,081; demo_tumor 109,754,801; giab 21,033,368; pileup 7,134,583; zymo 168,120,059; plasmid_basecalls 3,658,610; plasmid_556 511,722,541; uhr BLOW5 655,761,223; fast5 6,459,859), DELTA refs (57,210,047 + 207,368,884 + 4,032,718), STORE SV VCFs (44,041,300 + 25,738,515), and STORE CRAM (110,194,313); the byte-exact baseline uses STORE for compressed files and ONTZ for uncompressed plasmid/POD5/BLOW5/FAST5. Encode: 1,416.14 s real / 2,405.92 s user / 8.08 s sys, max RSS 3,037,347,840 B (peak footprint 3,158,690,864 B). 229,049 chunks; unique 2,577,878,875 B; referenced 2,672,427,395 B; dedup_saved 94,548,520 B. Blocks: 307 (196 raw = 1,645,010,419 B; 111 zstd = 932,868,456 -> 122,867,417 B); metadata raw 8,919,209 B / comp 6,348,002 B (0.36% of archive). BGZF recipe blocks: demo.bam 2,561 (libdeflate 2,559, exceptions 2), demo_normal 3,194 (3,192, 2), demo_tumor 7,603 (7,601, 2), giab 17,805 (17,805, 0), sup 9,705 (9,705, 0), tier1 2,372 (zlib 2,372, 0), pileup 6,401 (zlib 6,401, 0); zymo gzip recipe 1 block; 3 FASTA recipes. Verification: `corpus verify` OK all 16 members (SHA-256 match; 1,443.25 s real / 2,126.22 s user, max RSS 3,482,058,752 B; peak footprint 3,446,967,368 B); original files' `shasum -a 256` matched archive metadata 16/16. Range extraction matched `dd` slices for chr20.fna, demo.fasta, sup VCF.gz, and CRAM; ONTZ range rejected. demo_tumor uses bam v1 (109,754,801 B) rather than bam2 v4 (93,540,363 B measured earlier) to keep encode time; bam2 would save ~16.2 MB but adds ~22 min encode. BAM header contigs absent from the reference are skipped during ref materialization (demo.bam/demo_normal headers list 195 GRCh38 contigs while demo.fasta has 3 and chr20.fna has 1).
- **Build variance:** the same 16-member archive has identical members, chunks, blocks, unique
  bytes and dedup across builds, but compressed block/metadata bytes differ: this section's
  original 1,774,225,934 B; Wave 4C 1,774,307,106 B `c1a6a390…`; Wave 2H1 1,774,404,688 B
  `2e0e5fa7…`; build `2112a80` (unchanged on Wave 5G) 1,774,225,934 B `c9351e11…` (same size as the original,
  different SHA; 229,049 chunks, 307 blocks, unique 2,577,878,875, dedup 94,548,520; create
  1712.45 s real / 2671.97 s user, RSS 3,109,175,296 B; verify 1700.84 s real / 2437.31 s
  user, RSS 1,169,358,848 B, OK 16/16). The differences are zstd/metadata
  encoding/build differences, not content differences. See
  [BENCHMARKS.md#final-build-provenance](BENCHMARKS.md#final-build-provenance).
- **Honest losses**: VCF full sidecar 61.6% of container (coarse default); FQZ5 checkpoints
  9.5x container (opt-in); PQT0 table routing ~80x slower encode and higher RSS; streaming
  bench BAM RSS ~1.12 GB and BED/CRAM bench in-memory; Parquet no Blood reader; BGZF recipes use vendored libdeflate 1.27 + zlib (unmatched blocks stored as exceptions; with zlib only, demo.bam's recipe was 69,941,305 B, nearly all blocks exceptions); ONTZ and gzip-recipe members reject
  `corpus range`; per-file ONTZ containers are opaque chunked content (no re-encoding inside a
  container; BAMZ v4 model bytes remain inside compressed blocks and are not externalized);
  CRAM members are raw chunks because root CRAM v2 decodes to SAM, not byte-exact BAM/CRAM;
  `corpus create` reads each original file into memory for recipe detection (peak RSS scales
  with the largest member); ONTC metadata can be large for millions of chunks.

## 17. Wave 2G3 integration notes (FQZ9 fastq-nn codec)

- **Codec swap**: FQZ9 replaces FQZ6 as root codec 12 (`--codec fastq-nn`, alias `fqz9`,
  `CODEC_FASTQ_NN = 12`, `FORMAT_FASTQ = 2`, payload magic `FQZ9`, archive version 1,
  sequential; registry format_version 2, MagicDef `FQZ9` version 1; Wave 4B adds archive
  version 2 and bumps MagicDef to version 2, see §18). `src/fastq/nn_codec.blood`
  keeps the FQZ5 tokenized header + raw SMix sequence sections and the zstd -19 model section
  `[u32 raw_len LE][zstd frame]` (no liblzma dependency); the quality coder is
  `src/ffi/fqz9_qual.c` with `model.h`/`featstate.h`/`rc.h` (160 causal features, dim2n
  embeddings D=560 fast2 / D=578 fast2x2, 6-bit per-table embedding quantization, 64-bit range
  coder, 20-bit frequency totals, T = clamped `--threads` 1..4 stored in the archive);
  `model.h` adds `model_free`, bounds checks, and scalar `dot4_*` fallbacks for non-NEON
  builds (`make linux`). Default
  model `models/gm_fast2_dim2n_h192_all.bin` embedded in C (`src/ffi/fqz9_model.h`, 503,093 B
  raw); `--model` overrides with `models/zymo_fast2_dim2n_h192_all.bin` or
  `models/16s_fast2x2_h192_all.bin`; FQZ8 fast2 models (same FQ8M format) remain loadable.
  FQZ6 archives decode (decode-only; embedded model, no external model file needed); legacy
  VCF1/VCF2, BEDZ v1, and BAMZ v2/v3/v4/v5 payloads also decode (decode-only).
- **Model container deviation**: root keeps zstd -19 instead of the handoff's xz -9e: gm
  342,289 B vs xz 338,412 (+3,877), zymo 327,147 vs 324,768 (+2,379), 16s 325,421 vs 320,372
  (+5,049). Root archive sizes are therefore 77,103,159 / 155,628,757 / 287,297,223 B
  (handoff xz archives 77,099,282 / 155,626,378 / 287,292,174 B); ONTZ containers add
  48 + 64 × blocks bytes (10 / 19 / 35 blocks) = 77,103,847 / 155,630,021 / 287,299,511 B.
- **Results (root CLI, 4T, 8 MiB chunks)**: gm **77,103,847 B** container (5.0144 b/b, 3.199x;
  -5.81% vs FQZ5 81,856,090, -9.37% vs SPRING 85,078,528, -22.00% vs zstd -19, -30.81% vs
  gzip -9; enc 256.6 s / 0.961 MB/s, RSS 1.29 GB (1,292,320,768 B; Wave 4C build
  653,377,536 B); dec 230.3 s / 1.071 MB/s, RSS 0.91 GB (914,046,976 B; Wave 4C
  778,518,528 B); SHA-256 `417e1b94…` match; verify 10/10, info --deep
  3,886 records / 123,012,560 bases); zymo **155,630,021 B** (3.9190 b/b, 4.573x; -7.43% vs
  FQZ5 168,120,059, -15.31% vs CoLoRd 183,765,606, -24.99% vs SPRING 207,489,536, -27.55% vs
  zstd -19, -43.08% vs gzip -9; enc 545.6 s / 1.305 MB/s, RSS
  3.93 GB (3,925,458,944 B; Wave 4C 1,722,040,320 B); dec 505.8 s / 1.407 MB/s, RSS 2.34 GB
  (2,339,258,368 B; Wave 4C 1,697,054,720 B);
  SHA-256 `4fb5bda6…` match; verify 19/19); 16S **287,299,511 B** (4.4838 b/b, 3.617x; -5.75%
  vs FQZ5 304,824,907, -7.52% vs CoLoRd 310,677,652, -17.62% vs SPRING 348,765,696, -28.41%
  vs zstd -19, -42.90% vs gzip -9; enc 1049.3 s / 0.990 MB/s, RSS
  4.42 GB (4,420,730,880 B; Wave 4C 2,362,998,784 B); dec 934.2 s / 1.112 MB/s, RSS 3.13 GB
  (3,130,064,896 B; Wave 4C 2,837,446,656 B); SHA-256
  `d8ea3349…` match; verify 35/35). Build `2112a80` (unchanged on Wave 5G) re-run peak RSS: gm 748,945,408
  enc / 636,846,080 dec; zymo 1,723,285,504 enc / 1,548,009,472 dec; 16S 2,041,036,800 enc /
  2,838,331,392 dec (BENCHMARKS.md#final-build-provenance).
- **Tests/gates**: `tests/fastq_nn_tests.blood` updated for FQZ9 magic, model filenames, and
  `fqz9` alias; selftest magic check updated to `FQZ9`; full suite 257/257, selftest 33/33;
  `blood check` ok; `blood lint` 0 findings; `blood build -o build/ontzip` ok; `make linux` ok.
  Final binaries: `build/ontzip` 8,488,147 B sha256 `4014baef…`; `build/ontzip-linux`
  8,427,592 B static x86-64 ELF sha256 `b4ae1f3c…`. Conformance/red-team/fuzz suites
  were not rerun for Wave 2G3.

## 18. Wave 4B integration notes (random access for FQZ9, FAST5, SLOW5/BLOW5)

- **FQZ9 v2 archive**: `src/fastq/nn_codec.blood` adds version 2 (`NN_VERSION_V2 = 2`,
  `NN_DEFAULT_CHUNK_BASES = 1_048_576`, `NN_MAX_CHUNK_READS = 65536`,
  `NN_CHUNK_ENTRY_LEN = 48`): magic `FQZ9`, version 2, varints `raw_len`, `n_reads`,
  `total_bases`, `n_chunks`, `model_len`, the model section once, a chunk table (`n_chunks` ×
  48 B: `first_read`, `n_reads`, `raw_off`, `raw_len`, `body_off`, `body_len`), and independent
  chunk bodies with fresh SMix/range-coder state (at least one read per chunk; default target
  1,048,576 bases). `encode_into` remains v1; `decode_into` dispatches v1/v2. v2 is opt-in at
  encode via `--random-access`, `--chunk-bases N` (1024..1073741824), or `--index` (implies
  v2); default FQZ9 encode stays v1 for Wave 2H1b conformance compatibility. v1 archives
  remain decodable; `index build`/`get-record`/`get-read`/`get-range` on v1 fall back to
  full-archive decode.
- **CLI/platform wiring**: `EncConfig`/`EncodeOptions`/`parse_enc_args`/`cmd_enc` add
  `--random-access` and `--chunk-bases`; `--random-access` is accepted for
  `fastq-nn`/`fast5`/`slow5` (no-op for FAST5/SLOW5), `--chunk-bases` only for `fastq-nn`;
  `--index` is accepted for codecs 8/9/12. `platform/registry.blood` marks codecs 8/9/12
  `random_access="record"`, MagicDef `FQZ9` version 2, and `F5Z2`/`F5Z3`/`B5Z2`/`B5Z3`
  `record`; `platform/info.blood` reports `access=record` for codecs 8/9/12 and includes codec
  12 in `magic_codec` so FQZ9 blocks report `magic=FQZ9 ver=2 access=record`; `get-region`
  fails cleanly with `region index not available` for codecs 8/9/12.
- **FAST5/SLOW5**: inner F5Z2/F5Z3 and B5Z2/B5Z3 formats are unchanged. The `.oidx` sidecar
  (`dir_mode=full`, flags=3) stores a per-read directory and inner block table: FAST5
  `src/ffi/fast5_v2.h` + `h5scan_fast5_adapter.c` add `f5_read_info` (UUID, `signal_bytes`,
  `n_chunks`), `f5_num_reads`, `f5_read_info_at`, `f5_read_chunk_at`; `f5_build_index`
  reconstructs a sparse temp FAST5 from the skeleton + verbatim chunks and runs h5scan to map
  reads to chunks; SLOW5 parses the header/meta/block headers and stores meta offsets.
  `get-record`/`get-read` decode only the inner block(s) needed; FAST5 returns logical raw
  Signal bytes (int16 LE, trimmed to dataset length); SLOW5/BLOW5 returns original record bytes
  (SLOW5 line or BLOW5 8-byte size prefix + payload). `get-range` full-decodes the inner
  stream and slices the original file bytes; `get-region` fails cleanly.
- **FQZ9 chunk-size tradeoff** (subset `/tmp/gm_sub200.fastq`, 15,057,575 B, 200 reads,
  7,513,040 bases; v1 container 5,060,682 B): `--chunk-bases` 262144 → 5,135,727 B (+75,045,
  +1.48%); 524288 → 5,115,972 B (+55,290, +1.09%); 1048576 → 5,101,313 B (+40,631, +0.80%);
  2097152 → 5,086,158 B (+25,476, +0.50%); 4194304 → 5,071,814 B (+11,132, +0.22%);
  8388608 → 5,060,741 B (+59, +0.001%). v1 enc 12.7 s; v2 1M enc ~9.6 s. v2 1M `--index`
  sidecar 5,706 B, 8 chunks, 200 records; `get-record` 0 1,508 ms, 100 1,302 ms, 199 385 ms;
  `get-range` 4096 at 1,000,000 1,307 ms; `get-read` UUID
  `60cb321e-8438-4025-ab92-db192f794e82` 1,444 ms; all byte-exact. `info --deep` reports
  records 200, bases 7,513,040, `payloads_verified=true`; `verify` raw_bytes 15,057,575, ok
  true, 13,442 ms. Subset timings were measured under host load; size deltas are exact.
- **Full gm v2** (`gm24631_271.fastq.gz` 111,565,984 gz / 246,637,171 raw, 3,886 reads,
  123,012,560 bases; `enc --codec fastq-nn --random-access --index --threads 4 - /tmp/gm_v2.ontz`):
  container **78,225,912 B** (archive 78,225,224 B, 10 blocks, 120 chunks, 5.0873 b/b, 3.153x)
  vs v1 77,103,847 B (+1,122,065 B, +1.455%); encode 169,095 ms real / 401.54 s user / 0.94 s
  sys (1.459 MB/s); decode 174.78 s real / 396.46 s user / 0.91 s sys, max RSS 552,206,336 B
  (1.411 MB/s); SHA-256 `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74`
  matches v1; `verify` 10/10 blocks, raw_bytes 246,637,171, ok true, 178,088 ms. Sidecar
  106,084 B, 3,886 records, 120 chunks, `dir_raw_bytes=10304`, flags 3; standalone `index
  build` 21 ms and byte-identical to the encode-time sidecar. Random access: `get-record` 0
  83,768 B 908 ms; 1000 954 B 914 ms; 2000 133,268 B 906 ms; 3885 2,961 B 540 ms; `get-read`
  UUID `60cb321e-8438-4025-ab92-db192f794e82` 740 B 871 ms; `get-range` offset 100,000,000
  length 4096 954 ms; all byte-exact vs the original gzip stream. `bench-random --samples 8`:
  block decode median 1,457 µs (STORE 8 MiB copy, 5.67 GB/s), range 4096 median 905,688 µs,
  record median 913,967 µs (8 samples, 319,782 B, 0 errors), region samples 0. Encode/decode
  ran under concurrent host load from other threads; Wave 2G3 v1 timings (256.6 s enc / 230.3 s
  dec) are historical and not same-session head-to-head.
- **FAST5 results**:
  - `ssm1.fast5` 265,252 → 55,685 B; sidecar 294 B; 3 reads, 1 inner block; `get-record`
    0/1/2 127,844 B each (1/1/0 ms), `get-read` UUID
    `bc5615d7-dc94-4315-9cf1-5112555c19d2` 127,844 B 0 ms, `get-range` 1000/500 5 ms;
    byte-exact vs h5py; `bench-random`: block median 9 µs, range 4,600 µs, record median
    579 µs (32 samples, 4,091,008 B, 0 errors).
  - `single_fast5_v0.6.fast5` 31,379 → 11,025 B; sidecar 237 B; `get-record` 0 21,550 B
    byte-exact vs h5py.
  - `multi.fast5` 7,689,605 → 4,114,215 B; sidecar 3,659 B; 100 reads, 301 unique chunks,
    1 inner block; `index build` 6 ms; `get-record` 0 152,920 B 246 ms (cold), 50 32,908 B
    63 ms, 99 37,650 B 62 ms; byte-exact vs h5py (logical bytes trimmed).
  - `PAF27096_pass_d9de0dac_0.fast5` 149,411,680 → 93,610,396 B (12 ONTZ blocks); sidecar
    123,955 B; 4,000 reads, 5 inner blocks (4,000 chunks); `index build` 648 ms; `get-record`
    0 131,834 B 345 ms, 1 65,934 B 105 ms, 1234 130,010 B 324 ms, 3999 104,658 B 101 ms;
    `get-read` UUID `0002c831-ce10-4db0-b8e1-79078e2959d6` 131,834 B 326 ms equals
    `get-record` 0; `get-range` 0/4096 2,065 ms (full decode); lengths match h5py dims×2;
    byte-exact vs h5py was not possible (VBZ plugin missing), full decode SHA-256 matches the
    original; `bench-random --samples 4`: block median 1,579 µs, range 7,505,383 µs, record
    median 1,203,835 µs (4 samples, 190,466 B, 0 errors; individual `get-record` ~0.1–0.35 s).
- **SLOW5/BLOW5 results**:
  - `ssm1.slow5` 768,928 → 54,548 B; sidecar 281 B; 3 records; `get-record` 0/1/2 255,782 B
    each (2/2/2 ms), `get-read` UUID `bc5615d7-dc94-4315-9cf1-5112555c19d2` 255,782 B 2 ms,
    `get-range` 1000/500 7 ms; byte-exact; `bench-random`: block median 8 µs, range 7,657 µs,
    record median 2,413 µs (32 samples, 8,185,024 B, 0 errors).
  - `test1.slow5` 20,281,193 → 4,048,238 B; sidecar 3,029 B; 100 records, 1 inner block;
    `index build` 2 ms; `get-record` 0 305,937 B 54 ms, 50 65,912 B 52 ms, 99 75,397 B 51 ms;
    `get-read` UUID `0a238451-b9ed-446d-a152-badd074006c4` 305,937 B 52 ms; byte-exact.
  - `paf_zstd_svb.blow5` 97,491,274 → 92,604,020 B (12 ONTZ blocks); sidecar 117,729 B;
    4,000 records, 5 inner blocks; `index build` 11 ms; `get-record` 0 45,524 B 321 ms, 1
    22,536 B 320 ms, 1234 43,580 B 323 ms, 3999 35,350 B 102 ms; `get-read` UUID
    `0002c831-ce10-4db0-b8e1-79078e2959d6` 45,524 B 320 ms; `get-range` 0/4096 1,779 ms
    (full decode); byte-exact; `bench-random --samples 4`: block median 1,572 µs, range
    6,750,476 µs, record median 1,243,441 µs (4 samples, 64,276 B, 0 errors; individual
    `get-record` ~0.1–0.32 s).
  - `uhr_rna004_20k.blow5` (719,411,836 B) was not encoded/tested for random access.
- **Tests/gates**: `tests/fastq_nn_tests.blood` adds a v2 random-access test (80 reads,
  `--random-access --chunk-bases 1024 --block-size 1024`, archive version 2, index build,
  `get-record` 37, `get-read` UUID, `get-range` 1000/500, verify, v1 fallback index/get-record,
  `--index` implies v2 + sidecar) and option validation; `tests/fast5_slow5_tests.blood`
  updates access/random_access_class and adds FAST5/SLOW5 `--index`/`get-record`/`get-read`
  checks vs `chunk_raw`/first data line and a BLOW5 random-access test on
  `exp_1_lossless_zstd_svb_v0.2.0.blow5`. Full suite **260/260**, selftest **33/33**;
  `blood check` ok; `blood lint` 0 findings; `blood build -o build/ontzip` ok; `make linux` ok.
  Final binaries: `build/ontzip` 8,638,483 B sha256
  `79c0de87633d1fba0fd434b477156ed739523959c149fecbad76b4b3f7f1814c`; `build/ontzip-linux`
  8,593,320 B static x86-64 ELF sha256
  `b756228921d603604030831dfd3fe975002757aa62002f69f32e96560a20d7cc`. Conformance/red-team/fuzz
  suites were not rerun for Wave 4B.
- **Honest caveats**: FQZ9 v2 full gm costs +1.455% vs v1 at 1M-base chunks (subset +0.80%);
  v1 archives fall back to full decode; PAF FAST5 raw Signal bytes are not independently
  byte-exact verified vs h5py (VBZ plugin missing; lengths match h5py dims×2 and full decode
  SHA-256 matches); the SF-selected random-access path (F5Z3/B5Z3 with model) is unverified on
  a real SF-selected container (`ssm1`/`multi` SF did not select SF, `model_len=0`; PAF SF not
  tested); `uhr_rna004_20k.blow5` not tested; `get-range` on FAST5/SLOW5 full-decodes;
  `get-region` unavailable; `bench-random` range/record on FAST5/SLOW5 includes the full-decode
  range fallback and was noisy under host load.

## 19. Wave 4A integration notes (compatibility policy + legacy decode)

- **Policy and audit**: `docs/COMPATIBILITY.md` records every ONTZ v1 payload magic/version that
  shipped in the root tree, the current writer vs decode-only status, first commit, fixture,
  and the long-term compatibility rules. `src/platform/registry.blood` now registers codec 13
  (`signal-sf`) and legacy decode-only entries for `FQZ6`, `VCF1` (VCF1/VCF2 payloads), `BEDZ`
  v1, `BAMZ` v2/v3/v4/v5, `FQZ4` v1, `FQZ2`, `SKAL`, `SF01` v1, and `SFMD` v2; `compat()` returns
  `legacy` for those and `ok` for current formats. `payload_version` handles FQZ1/FQZ2/FQZ3/FQZ5 (byte 4 is a mode or
  flags byte, version is 1) and FQZ4/FQZR/FQZ6/FQZ9/BAMZ/BEDZ/VCF/CRAM/SF version bytes.
- **Decode-only legacy paths**: FQZ6 (`src/ffi/fqz6_legacy/`, `src/fastq/nn_codec.blood`),
  VCF1/VCF2 (`src/vcf/legacy_v1.blood`, `src/vcf/legacy_v2.blood`, `src/vcf/codec.blood`),
  BEDZ v1 (`src/bed/legacy_v1.blood`, `src/bed/codec.blood`), and BAMZ v2/v3/v4/v5
  (`src/ffi/bamz2_legacy_v2/`, `src/ffi/bamz2_legacy_v3/`, `src/bam/v2.blood`) are retained
  decode-only. The current encoder never emits them and there are no legacy encode aliases.
  SF v2 payloads (`SF01` v1, `SFMD` v2) are decoded by the SF v3 decoder and marked
  `legacy-decode` in the registry; `P5SG` v1 remains a current writer fallback. FQZ6 archives
  embed their model; the old external FQZ6 model files were not restored and are not needed.
  BAMZ v2/v3/v4/v5 containers encoded with `--ref` require the same reference on decode.
- **Fixtures and conformance**: `tests/fixtures/legacy/` contains 48 golden fixtures (13 legacy
  decode-only, 35 current) with container/raw SHA-256 values in `manifest.json`.
  `tools/legacy_conformance.py` checks container/raw hashes, byte-exact decode at 1T and 4T
  (with `--ref` where required), `info` payload magic/version (or SF metadata), `verify`, and
  registry status, and writes `docs/conformance/legacy_fixtures.json` and
  `docs/conformance/legacy_fixtures.md`. `tests/legacy_compat_tests.blood` performs the same
  checks through `ontzip.platform.api.decode_file` and `registry.compat()`.
- **Info**: `src/platform/info.blood` reports the archive magic/version for FQZ6/FQZ9 (codec
  12 STORE-chunk mapping), legacy VCF1/VCF2 as `VCF1` v1, BEDZ v1 as `BEDZ` v1, BAMZ v2/v3/v4/v5 as
  `BAMZ` v2/v3/v4/v5, and SF containers through the SF info schema.
- **Deviation**: shared `docs/conformance/results.json` and `leaderboard.md` were not modified
  (Wave 2H1b owns them); legacy conformance entries live in
  `docs/conformance/legacy_fixtures.{json,md}`.

## 20. Wave 5G audit reconciliation (2026-12-29)

No codec output changes vs the pre-5G build `2112a80` (`0cbad2c8…` / `616a7034…`). The only
code change is the POD5 `get-read` ONTR header read_id UUID fix (D20): `Reader.read_read` in
`src/platform/index.blood` patches the requested 16-byte UUID into the returned ONTR record
header when `ri.format == ontzip.codec.FORMAT_POD5 && rec.len() >= 16`; `get-record` still
returns the stored record (zero UUID), and the payload is byte-identical. Wave 5G binaries on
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

## 21. Wave 5F lab readiness (2026-12-29)

Wave 5F assessed lab readiness on multi-GB streams, mixed real-corpus workloads, corruption
recovery across codecs, resources (RSS/disk/temp files), the static Linux build, and docs
accuracy. Host load during measurements was 35–55 from sibling threads, so wall times are
load-sensitive; user CPU times are reported alongside wall times.

### Fixes shipped

- **BAM2 multi-block support**: block 0 carries the global AUX + cross-block dedup plan; blocks
  > 0 now decode standalone by reading block 0 plus any primary blocks they reference
  (`src/ffi/bamz2.c` `bamz2_block_primaries`/`bamz2_block_decode_global`, `src/bam/v2.blood`
  `decode_block_with_global`/`decode_container_raw`, `Reader.decode_block`, `verify_file`,
  `info --deep`, and `recovery.blood` BAM2 stream decode). `verify`, `info --deep`,
  `index build`, `get-block`, `get-record`, `get-region`, `bam2sam`, `dec`, `recover`, and
  `bench-recovery` now work on multi-block BAM2 containers (e.g. a 733-block BAM2 container
  with 1000 records: verify 733/733 ok, info --deep `payloads_verified: true`, index 1000
  records, get-block 0/1/2/366/732, get-record 0, get-region chr6 1–100000000 = 1000 records,
  dec/bam2sam/recover byte-exact, bench-recovery 10/10 verified, rebuilt_ok 1).
  Also fixed `split_b4_ranges` (`src/bam/v2.blood`) to match the C encoder's block split when
  header + first record exceeds `block_size` (small block sizes with large BAM headers).
- **FQZ5 `info --deep` linear replay**: deep inspection now replays FQZ5 blocks sequentially
  with shared dict/SMix state instead of re-decoding from block 0 per block; 228 blocks on a
  3.9 MB FASTQ took 7.33 s wall / 1.48 s user (previously 776 blocks took >100 s).
  `payloads_verified` is now `blocks_failed == 0 && blocks_ok == entries.len()`; a corrupt
  FQZ5 container reports `payloads_verified: false` (was `true` with `blocks_failed: 1`).
- **FQZ9 stdin without temp files**: `encode_nn_stream` reads stdin directly into memory
  instead of staging the whole decompressed FASTQ to `/tmp/ontzip-nn-*.fastq` (no temp file,
  no leak on error); stdin round-trip verified byte-exact.
- **Clear signal-sf errors**: `index build` → `record index is not supported for signal-sf
  containers`; `bench-recovery` → `bench-recovery is not supported for signal-sf containers;
  use verify or recover`; `recover --rebuild` → `recover --rebuild is not supported for
  signal-sf containers; use recover without --rebuild` (all exit 1). `verify` works on SF
  containers.
- **Recovery temp cleanup**: `recover` removes its `.ontzip-tmp` file when rebuild or rename
  fails.
- **Clear missing-sidecar error**: `get-record`/`get-read`/`get-region`/`index show`/
  `bench-random --index` now report `record index not found: <path> (build it with: ontzip
  index build <container>)` instead of a generic I/O error.
- **Tests**: 4 new tests in `tests/platform_v2_tests.blood` (BAM2 multi-block end-to-end,
  FQZ5 `info --deep` linear + corrupt `payloads_verified`, FQZ9 stdin round-trip, SF clear
  errors); full suite 267/267.

### Multi-GB streaming (2 GiB raw each)

Each stream was generated deterministically by `/tmp/wave5d-lab/gen_stream.py` and piped into
`enc --threads 4 - out.ontz`; decode streamed to stdout piped to `shasum -a 256`. Wall and
peak RSS measured with `/usr/bin/time -l`; enc wall includes the Python generator (user is
encoder CPU), dec wall includes `shasum`. No decompressed files were written to disk.

| Stream | Raw bytes | Codec | Enc wall (user) | Enc MB/s wall | Enc peak RSS | Container bytes | Ratio | Blocks | Dec wall (user) | Dec peak RSS | SHA-256 |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| FASTQ | 2,148,106,776 | `fastq` (FQZ1) | 24.13 s (14.64 s) | 89.1 | 59,490,304 B (56.7 MiB) | 841,962,453 | 2.551x | 257 | 21.91 s (5.80 s) | 68,698,112 B (65.5 MiB) | match |
| BAM | 2,147,483,983 | `bam` (BAMZ v1) | 143.15 s (41.39 s) | 15.0 | 898,891,776 B (857 MiB) | 861,348,495 | 2.493x | 64 | 24.35 s (4.35 s) | 578,224,128 B (551 MiB) | match |
| VCF | 2,147,563,896 | `vcf` (VCF3) | 58.53 s (18.91 s) | 36.7 | 780,468,224 B (744 MiB) | 31,444,687 | 68.3x | 65 | 28.84 s (13.33 s) | 287,457,280 B (274 MiB) | match |
| signal | 2,147,455,172 | `signal-fast` (SDW1) | 77.59 s (13.87 s) | 27.7 | 15,106,048 B (14.4 MiB) | 415,195,138 | 5.172x | 256 | 36.74 s (4.94 s) | 17,383,424 B (16.6 MiB) | match |

All four decoded SHA-256 values match the generator's raw SHA-256; zero temp files were left
(`/tmp/ontzip-nn-*`, `*.tmp*`). The four containers total 2,149,950,773 B for 8,590,608,827 B
raw (4.0x overall). Peak disk during encode is the container size (encode writes a temp file
then renames; decode streams to stdout).

VCF3 note: the synthetic VCF above omits the long `ANN` field. A 32 MiB synthetic VCF with a
long `ANN=...` field encoded at 1.05 MB/s wall (33,640,905 B → 692,207 B, 2 blocks, 32.0 s
wall / 9.32 s user 1T, 259 MB RSS), while the same stream without the long ANN field encoded
at 40.8 MB/s wall (33,874,242 B → 505,059 B, 2 blocks, 0.85 s wall / 0.34 s user 1T, 228 MB
RSS). Real GIAB VCF (`giab_hg001_happy.vcf.gz`, 102 MB gz / 1.16 GB raw) encoded in 8.41 s and
decoded in 7.24 s (4T, mixed workload below).

### Mixed workload on real corpora

51-step sequence on real corpora (enc → dec SHA-256 → verify → info --deep → index build →
get-block/get-record/get-region → bench-random → recover → bench-recovery → bam2sam), all
steps rc=0 except the documented non-applicable cases (PQTZ is not an ONTZ container so
`info`/`verify` do not apply; `get-region`/`get-record` need a sidecar). Wall/RSS from
`/usr/bin/time -l` under host load 35–45.

| Corpus | Operation | Wall | Peak RSS | Result |
|---|---|---:|---:|---|
| `signal_subset.ontr` (138,208,120 B) | enc `signal-fast` 4T | 1.36 s | 53.4 MB | 56,818,260 B container |
| | dec 4T | 0.29 s | 57.8 MB | SHA-256 `b647f6ca…` match |
| | verify / info --deep / index | 0.95 / 0.81 / 1.07 s | 28.5–29.0 MB | ok / ok / 242 records |
| | get-block 0 / get-record 0 / bench-random | 0.05 / 0.02 / 0.90 s | 15.1–22.9 MB | ok |
| | recover / bench-recovery | 1.07 / 10.51 s | 26.9 / 117.0 MB | ok / 10/10 verified |
| `gm24631_271.fastq.gz` (111,565,984 gz; 246,637,171 raw) | enc `fastq` 4T (gzip auto) | 4.30 s | 69.9 MB | 87,700,166 B container |
| | dec 4T | 1.00 s | 57.1 MB | SHA-256 `417e1b94…` match |
| | verify / info --deep / index / get-record | 2.69 / 2.89 / 2.62 / 0.04 s | 20.5–22.5 MB | ok / ok / 3,886 records / ok |
| `demo.bam` (69,977,139 B; 128,498,002 raw) | enc `bam` 4T | 19.68 s | 764.8 MB | 39,967,311 B container |
| | dec 4T | 0.45 s | 407.3 MB | SHA-256 match (raw BAM) |
| | verify / info --deep / index / get-record | 1.09 / 1.12 / 1.18 / 0.12 s | 123.5–206.7 MB | ok / ok / 6,632 records / ok |
| | get-region chr6 1–100000000 (`--index`) | 0.63 s decode | — | 3,469 records, 57,213,072 B |
| | bam2sam | 1.68 s | 253.9 MB | matches `samtools view -h --no-PG` |
| `giab_hg001_happy.vcf.gz` (102,304,634 gz; 1,160,380,574 raw) | enc `vcf` 4T (gzip auto) | 8.41 s | 234.0 MB | 21,033,368 B container |
| | dec 4T | 7.24 s | 160.9 MB | SHA-256 match |
| | verify / info --deep / index / get-record | 23.47 / 34.23 / 29.24 / 0.55 s | 45.4–82.9 MB | ok / ok / 5,856,769 records / ok |
| `plasmid_556.pod5` (556,222,416 B) | enc `pod5` 4T | 81.37 s | 864.2 MB | 511,722,541 B container |
| | dec 4T | 13.08 s | 314.6 MB | SHA-256 match |
| | verify / info --deep | 24.00 / 22.55 s | 234.2 / 187.6 MB | ok / ok |
| | get-record 0 (`--index`) | 0.04 s decode | — | 2,033,916 B |
| `giab_hg001_happy.bed` (166,794,900 B) | enc `bed` 4T | 4.85 s | 457.8 MB | 10,745,826 B container |
| | dec 4T | 3.41 s | 165.3 MB | SHA-256 match |
| | verify / info --deep | 7.71 / 8.10 s | 85.0 MB | ok / ok |
| `happy_200k.pqt0` (46,308,825 B) | enc `auto` (PQTZ) 4T | 31.40 s | 168.1 MB | 2,679,418 B PQTZ (not ONTZ) |
| | dec 4T | 2.93 s | 66.9 MB | SHA-256 match |
| `fast5_pass_far58230_5533.fast5` (10,455,943 B) | enc `fast5` 4T | 12.02 s | 164.6 MB | 6,459,859 B container |
| | dec 4T | 0.46 s | 51.5 MB | SHA-256 match |
| | verify / info --deep | 0.77 / 0.02 s | 58.8 / 15.5 MB | ok / ok |
| `example3.blow5` (706,116 B) | enc `slow5` 4T | 1.19 s | 85.6 MB | 657,742 B container |
| | dec 4T | 0.08 s | 13.1 MB | SHA-256 match |
| | verify / info --deep | 0.19 / 0.02 s | 14.2 / 4.4 MB | ok / ok |

### Recovery across codecs

`/tmp/wave5d-lab/probe.py` rerun (46.7 s total) exercised 17 codecs on synthetic fixtures:
enc → info --deep → verify → index build → get-block 0/1 → get-record 0 → bench-recovery
(10 variants) → truncate-50% recover → corrupt-payload `recover --rebuild` → verify/dec
rebuilt. `bench-recovery` reported 10/10 verified for all 16 codecs that encode (store, delta,
signal-fast, signal-scm3, fastq, fastq-cons, fastq-nn, fastq-nn-v2, bam, bam2, cram, vcf, bed,
pod5, fast5, slow5); `signal-sf` rejects `--verify`/`--index` at encode (exit 2, documented);
the probe's synthetic PQT0 fixture is malformed (`pqt0 trailing`), while real PQT0 is handled
by the table codec. `rebuilt_ok` is 2 for most codecs, 1 for BAM2 (`corrupt_payload` rebuild
has a block-count mismatch), and 2 for fastq-cons. `recover --rebuild` on a corrupt payload
produces a container that verifies for store/delta/signal-fast/signal-scm3/fastq/vcf/bed/cram/
pod5, and does not verify/decode for whole-file/sequential codecs (fastq-nn/v2, bam, bam2,
fast5, slow5, fastq-cons) because recovered blocks are missing or lack the inner stream
header/state. BAM2 multi-block bench-recovery on a 733-block container: 10/10 verified,
`rebuilt_ok` 1 (`truncate_footer`); `truncate_90` recovers 612/733 blocks, `corrupt_payload`
732/733, `corrupt_block_header` 732/733 with 1 resync.

### Resources and limitations

- **RSS**: FASTQ and signal streaming stay small (14–66 MiB). BAM v1 and VCF3 peak at
  744–857 MiB encode and 274–551 MiB decode at 4T with 8 MiB blocks (BAMZ v1 uses zstd level
  19 per section; VCF3 uses 32 MiB effective blocks with range-coder models). RSS is bounded
  by threads × block size, not file size (2 GiB streams). POD5 encode peaked at 864 MB on the
  556 MB plasmid; BED 458 MB; table 168 MB; FAST5 165 MB; SLOW5 86 MB.
- **Disk/temp**: multi-GB containers total 2.0 GiB for 8.6 GB raw; no temp files left by the
  multi-GB runs. `recover` cleans `.ontzip-tmp` on failure/rename error; FQZ9 stdin no longer
  creates `/tmp/ontzip-nn-*`.
- **Known limitations (documented, not fixed)**:
  - signal-sf partial recovery/bench-recovery unsupported; `recover` extracts the SF inner
    stream and `--rebuild` is rejected with a clear error.
  - Mapping-A whole-file codecs (FAST5, SLOW5, FQZ9, POD5, CRAM, BAM/BAM2) `recover` without
    `--rebuild` writes the recovered inner stream (or raw BAM), not the original file.
  - Sequential/whole-file codecs rebuilt containers may not verify/decode when blocks are
    missing (BAM2 rebuilt containers with dropped blocks fail `verify`; BAM v1 rebuilt
    containers missing the header block fail; FQZ9/FQZ5/F5Z/B5Z rebuilt containers fail
    magic/state).
  - BAM2 recovery with a corrupt block header may fail later blocks whose primary records are
    after the corrupt block (the global record index shifts by the missing block's record
    count; raw CRC catches it).
  - Hardcoded `/tmp` paths remain in FAST5/SLOW5/table/bench/corpus staging (e.g.
    `/tmp/ontzip-f5-*`, `/tmp/ontzip-bench-*`, `/tmp/ontc_*`); interrupted runs can leave them.
  - VCF3 encode on ANN-heavy VCF is ~1 MB/s wall (32 MiB in 32 s wall / 9.3 s user 1T) vs
    40.8 MB/s without the long ANN field; real GIAB VCF is fast (8.4 s enc / 7.2 s dec for
    1.16 GB raw).
  - `enc --codec auto` on PQT0 emits PQTZ directly (not an ONTZ container), so `info`/`verify`
    do not apply; use `table enc`/`table dec`.
  - Linux static binary runtime is verified via GitHub Actions run 53068715636 (2027-01-01 on
    the final v1.0.1 candidate build `2cfa8746…`; previous run 53027258651 on the v1.0.0 build
    `4d847616…`; local `qemu-x86_64`/Docker remain unavailable on the macOS host).

## 22. Wave 6E integration notes (ONTC v2 corpus compression frontier, 2026-12-29)

- **Manifest columns 6–11:** `SpecEntry` gains optional `model`, `sf_lr` (x1e5 fixed point),
  `sf_decay` (x1e5), `sf_bias_mode` (int), `sf_ad_lr_w` (x1e9), `sf_ad_group_mode` (int);
  `-`/empty defaults (`model=""`, 0/0/0/0/-1). Existing 5-column manifests parse unchanged.
  New codec names: `fast5-sf`, `slow5-sf`/`blow5-sf`, `signal-sf`/`sf`.
- **`best` routing:** `detect_best_mode(path, model)` selects from content/extension:
  POD5 -> `signal-sf` if model else `pod5`; FAST5 -> `fast5-sf` if model else `fast5`;
  SLOW5/BLOW5 -> `blow5-sf` if model else `slow5`; BAM -> `ontz` + `bam2` + BGZF recipe;
  VCF -> `ontz` + `vcf` + recipe; BED -> `ontz` + `bed` + recipe; FASTQ (including
  `.fastq.gz`/`.fq.gz`) -> `fastq-nn` if model else `fastq-cons`; ONTR -> `signal-scm3`;
  CRAM -> `raw`; FASTA `>` -> `auto` (FASTA recipe); generic gzip/BGZF -> `auto`; else
  `raw`. An explicit non-`-` codec column overrides the selected codec while keeping the
  detected mode. `encode_ontz_container` has an in-memory `fastq-nn` path (inflate gzip in
  memory, load FQZ9 model, `encode_into`, `build_container(bs=8 MiB)`) and a `signal-sf`
  path (`ontzip.signal.sf.encode_file(input, model, cont, threads, lr, decay, bias,
  bs=0 unless override, ad_lr_w, group_mode)`); generic `encode_file` receives the model and
  SF parameters. No external commands; ONTC format remains v1 and old archives remain
  readable.
- **Representative 16-member archive (Wave 6E manifest):** **1,724,511,114 B**
  (`678a5f92d1c112c92dbf413b6c1e4b93854e781f1072e4703391f79f445951fb`), **-49,714,820 B
  (-2.802%)** vs the 1,774,225,934 B baseline (`c9351e11…`), **14,230,301 B under the
  1,738,741,415 B (-2.0%) target**; vs raw 2,600,545,666 B -33.687%, vs tar+zstd -19
  2,342,583,675 B -26.384%, vs per-file content baseline 2,005,926,535 B -14.029%, vs
  per-file byte-exact baseline 2,436,673,752 B -29.227%. 16 members, 3 refs, 224,681 chunks,
  302 blocks (190 raw = 1,595,397,463 B; 112 zstd = 933,683,126 -> 122,834,795 B), unique
  2,529,080,589 B, referenced 2,623,629,109 B, dedup_saved 94,548,520 B; metadata raw
  8,761,857 B / comp 6,278,760 B (0.364% of the archive). Create: 2473.34 s real / 4146.23 s
  user / 20.91 s sys, max RSS 4,546,494,464 B (peak memory footprint 4,753,806,376 B), 12
  threads on a shared host (load 71.84/93.34/86.57 at start, 34.87/38.99/42.13 at end).
  Member containers: refs 64,444,167 / 235,266,715 / 4,411,532; bam2 31,230,633 / 42,465,081
  / 93,540,363; vcf3 21,033,368; auto BGZF content 546,000,094 / 154,770,760; bedz 7,134,583;
  FQZ9 155,630,021; FQZ5 3,658,610; SF fast64 502,486,508; B5Z3 644,903,446; fast5 6,459,859;
  CRAM raw 110,193,369. Wins vs baseline: BAMZ v4 tumor -16,214,438 B (demo/normal already bam2; demo 31,230,633, normal 42,465,081, tumor 93,540,363), FQZ9 zymo
  -12,490,038 B, B5Z3 uhr -10,857,777 B, SF fast64 plasmid -9,236,033 B.
- **Verification:** `corpus verify --threads 12`: OK 16/16 SHA-256 (2835.17 s real / 10693.68 s user / 49.29 s sys, max RSS 2,144,059,392 B, peak memory footprint 2,237,843,952 B; host load 62.93/47.82/44.96 -> 21.15/32.13/59.95).
  Per-member `corpus extract ... - | sha256` matched the original files **16/16** (`experiments/ontc-v2/results/extract_sha256.tsv`); `corpus ref` SHA-256 matched originals 3/3; `corpus range` matched `dd` slices for
  chr20.fna, demo.fasta, both HG002 SV VCFs (BGZF recipe, original-file offsets), and CRAM;
  ONTZ range still rejected; `corpus extract - | shasum` matched for plasmid_basecalls.fastq,
  sup VCF.gz, and CRAM. Old ONTC archive created by the Wave 5C binary (`e5fe311d…`):
  `corpus verify` OK 3/3 and extract SHA-256 matched originals 3/3.
- **Previous-vs-new:** old base `718cb91` binary + old manifest 1,774,226,261 B
  `0991bec8…` (documented 1,774,225,934 B `c9351e11…`, +327 B metadata variance); old binary
  + new manifest verbatim 1,841,008,597 B `faf9442e…`; old binary + routing-only manifest
  (BAMZ v4 tumor) 1,758,065,884 B `ff368f95…` (-16,160,377 B routing gain); new binary + new
  manifest 1,724,511,114 B `678a5f92…` (-33,554,770 B code-change gain). Old verify OK 16/16
  (1115.84 s real / 3230.14 s user / RSS 1,484,488,704 B); new verify first run 2835.17 s
  real / 10693.68 s user / RSS 2,144,059,392 B under load 63->21. New create repeat at load
  3.7->6.1: 1348.88 s real / 3732.28 s user / RSS 4,041,867,264 B, byte-identical
  `678a5f92…` (first run under load 72->35: 2473.34 s / 4146.23 s / 4,546,494,464 B).
- **Evaluated and rejected:** VCF3 `ontz+recipe` on the two HG002 SV VCFs (20,641,831 B sup +
  10,472,603 B tier1 containers vs 46,219,767 B `auto` stored; rejected to preserve
  `corpus range`, which ONTZ members reject); cross-member delta probe between the SV VCFs
  (0 shared variant keys/positions/identical lines); CRAM v2 on CRAM input (decode-only to
  SAM, cannot byte-exact round-trip; root CRAM v2 on demo_tumor.bam 109,229,271 B vs BAMZ v4
  93,540,363 B; CRAM QS stream 96,917,725 B dominates); standalone zstd -19/xz -9e/bzip2 -9
  on DNA refs (FASTA recipe + dedup refs stored estimate 58,003,843 B vs standalone zstd sum
  76,546,925 B); SF v3 384x3 plasmid 498,773,529 B (`8146a4c7…`) vs fast64 502,486,508 B
  (`82efc046…`) — only 3,712,979 B smaller but ~10x user CPU (Wave 5D 8T 3511.56 s + 3540.50 s
  user vs fast64 4T 257.97 s + 243.28 s user), so fast64 is used and the archive still beats
  target by 14.23 MB; ONTC v2 compact metadata simulation (zstd -19 3,740,470 B compact12 /
  3,525,559 B compact12+varint vs current 6,278,760 B, saving 2.54–2.75 MB) not integrated
  to keep ONTC v1 compatibility.
- **Honest losses / limits:** metadata compacting and LZMA DNA blocks remain unimplemented;
  VCF3 SV members remain range-incompatible; `corpus create` still reads originals for
  recipe detection and peaks at 4.55 GB RSS with SF fast64; the SF v3 plasmid container is
  not in the representative archive; timings were measured under concurrent crew load and
  are pessimistic.
- **Tests and gates:** `tests/corpus_tests.blood` 10 tests; standalone Wave 6E build (base
  `718cb91`): full `blood test` 269/269; `build/ontzip` 10,226,259 B sha256
  `8f0cdb1a617d1045958ec8e821df653678ce865bc2a59a518237746e440d7421`; `build/ontzip-linux`
  10,297,872 B static x86-64 ELF sha256
  `e66515652efb1d8b261cbe8ce5bba3e74fc909e915d6baf6f8a3984fd64ef80c`; selftest 34/34; make
  linux ok. Rebased onto main `2cb9563` (Wave 6A FQZ10 + Wave 6B BAMZ v5 + Wave 6C VCF4) for landing:
gates on the rebased build: `blood check` ok, `blood lint` 0 findings, `blood test --timeout
120` **272/272**, `blood build -o build/ontzip` ok, `./build/ontzip selftest` **34/34**,
`make linux` ok; final binaries `build/ontzip` **11,581,427 B** sha256
`7cd19a29fc32be102804cde286bf01904a0dbbfaf546f29873ac4d911f0823f7` and `build/ontzip-linux`
**11,639,248 B** static x86-64 ELF sha256
`d6219ce9039ad14efcf0d1364df7ae6aef80c940585b5b34d4f72770ff7ad97f` (measured on Blood
0.0.25). The 1,724,511,114 B
archive measurement above was made on base `718cb91` (BAMZ v4 / VCF3 / FQZ9 containers);
main's current BAMZ v6 / VCF4 / FQZ10 writers further reduce those containers when the
manifest is re-created on main (not re-measured in this landing). Build on Blood
0.0.26 (2026-12-30, final integrated main `f4d7613` = Wave 6 + Wave 7A): `build/ontzip`
11,515,395 B sha256 `1378263d…`, `build/ontzip-linux` 11,572,696 B sha256 `019cbbab…`,
`blood test --timeout 120` 274/274, `selftest` 34/34, legacy conformance 49/49, conformance
and red-team fresh on `1378263d…` (Wave 6 H2d). Previous build (Blood v0.0.26 upgrade on
`88c67fb`): `build/ontzip` 11,482,227 B sha256 `30f2587b…`, `build/ontzip-linux` 11,528,344 B
sha256 `a0bd169e…`, `blood test` 272/272. Previous build on Blood 0.0.28 (2026-12-30, base main
`ec03fac` + Blood v0.0.28 upgrade; Wave 7C H2e verified on main `428fc7e`, rebased onto
`b9e9c2f` = Wave 8R docs on `6379e87` code): `build/ontzip` 11,333,923 B sha256 `8494d77e…`,
`build/ontzip-linux` 11,699,040 B sha256 `65082148…` on `428fc7e` (superseded on x86-64
after it failed 8/49 legacy fixtures; fixed in `6379e87`; byte-identical macOS
rebuild on `6379e87`; `make linux` on `6379e87` 11,700,128 B sha256 `b2883590…`; x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` (run 52866886525, 2026-12-31: asset sha256 verified, selftest 34/34, corpus selftest OK, legacy conformance 49/49, 7 byte-exact round-trips; first run 52817184646 failed 8/49 legacy fixtures before the x86-64 scalar-path fixes in `6379e87`)), `blood
check` ok, `blood lint` 0 findings (1 advice), `blood test --timeout 120` 276/276, `selftest`
34/34, legacy conformance 49/49, `make linux` ok; `blood rewrite --to 0.0.28 --from 0.0.26`
reports 0 files would change; encoder outputs byte-identical to the v0.0.26 build of the same
tree (28/28 A/B fixture/codec cases + ONTC tiny archive + corpus encodes). H2e full
verification on this tree (2026-12-30/31): conformance 64 experiments / 125 entries / 25
corpora, 0 failures, 0 probe failures, 14 skipped, every entry `build_sha256=8494d77e…`, 34/34
key-size checks match; red-team 0 serious (corrupt 15 codecs / 27,437 cases, fuzz 20 targets /
1,768 cases, stream 21/21, cross_version 47/47, platform 32/32 with the new ONTC kind 7
`ontc_cram_recipe` probe, audit 39 probes 38 ok / 1 info / 0 defects).


## 23. Wave 7A integration notes (ONTC joint FASTQ+BAM recipe BFQ1, 2026-12-30)

- **What landed:** the frontier S3 `bam-fastq` recipe integrated onto main `ca259e0` (Blood
  0.0.26). New module `src/corpus/fastq_bam.blood` (`BFQ1` v1 recipe, BAM->FASTQ derivation,
  exception matching, reconstruction); `src/corpus/archive.blood` adds `KIND_RECIPE_BAM_FASTQ
  = 6` and the `bam-fastq` / `fastq-from-bam` manifest mode (column 3 `ref_name` names an
  earlier `ontz` BAM member; `kind_name(6) = "bam-fastq"`); `src/corpus/recipe.blood` adds
  `RECIPE_BAM_FASTQ = 4`; `src/corpus/extract.blood` adds `extract_bam_fastq` (decode the
  referenced ONTZ BAM member with materialized ref, verify decoded raw BAM SHA-256/size
  against the referenced member's `logical_sha256`/`logical_size`, reconstruct FASTQ,
  verify FASTQ SHA-256/size against the member metadata, emit) and dispatches
  `RECIPE_BAM_FASTQ`; `src/platform/interop.blood` exports `push_aux_value` for SAM aux-tag
  formatting; `src/corpus/cli.blood` usage lists the mode. `FmtC` need was added to the
  corpus functions and tests. `ReconState` is `@derive(Copy)` for `blood lint` 0 findings.
  ONTC stays v1; member kind 6 / outer recipe 4 are append-only.
- **BFQ1 recipe layout:** `"BFQ1"` magic, version 1, flags (bit 0 = implicit BAM-derived
  order), filter_mask u16 (`0x900`), ref_member u32, n_records u32, fastq_raw_len u64, then
  (if not implicit) u32 n_order + u32 order[n_order], four exception lists (hdr, seq, plus,
  qual: u32 n + [u32 rec, u32 len, bytes]), and extras (u32 n + [u32 after, u32 len, full
  4-line record bytes]). Byte-equal FASTQ -> implicit recipe with zero exceptions = 44 B,
  `content_bytes=0`, `chunks=0`. Otherwise records are matched by qname with an explicit
  order array for reorder/subset, per-field exceptions for differing header/SEQ/plus/QUAL,
  and extra records for unmatched FASTQ records.
- **Htslib edge cases matched by the emitter:** `@qname` + tab-separated SAM aux tags via
  `interop.push_aux_value` (integer types `c/C/s/S/i/I` emitted as `i`); reverse-strand bases
  use `!TGKCYSBAWRDMHVN` (htslib maps `=` nibble to `!`); QUAL reversed on `flag & 0x10`;
  `qual[0] == 0xFF` emits `'B' * l_seq`; `l_seq == 0` emits empty SEQ/QUAL lines; plus line
  `+`.
- **Independent verification (Wave 7A, main `ca259e0` + change, Blood 0.0.26):**
  `samtools fastq -T '*' corpora/wave2/demo_tumor.bam` -> 480,143,295 B sha256
  `516dd4e999c88e63d1cd92e13d7738f7dd6e257df73aa7bec0b50bf290d48977` (13,525 records,
  221,451,311 bases). Joint compact archive (`--threads 4 --min-chunk 1048576 --max-chunk
  8388608 --mask-bits 20`) **107,161,847 B** sha256
  `aded78c0b1c90285cc1fedf376bf9de0198074c9a8a1bd3727ebe3daf4046247` (byte-identical to the
  S3 prototype archive), members: `chr20.fna` ref content 64,444,167 B; `demo_tumor.bam`
  ontz+recipe bam2 content 92,390,658 B; `tumor.fastq` kind=6 recipe=4 content=0 chunks=0
  recipe=44 B; 84 chunks, 16 blocks, blocks_comp 107,123,562 B, meta_raw 95,853 / meta_comp
  38,189 B. Create 246.44 s real / 634.24 s user / 2.00 s sys, max RSS 2,225,635,328 B.
  Extraction: BAM member 207,601,904 B sha256 `3d11695b…` (1047.44 s real / 2643.54 s user,
  RSS 832,929,792 B); FASTQ member reconstructed 480,143,295 B sha256 `516dd4e9…` (1046.64 s
  real / 2642.67 s user, RSS 1,651,605,504 B); chr20 65,518,244 B sha256 `0ff3eab7…`;
  decoded raw BAM 382,070,490 B sha256 `a1258890…` (1044.75 s, RSS 817,938,432 B). Timings
  were measured under shared host load (~35-40); sizes/SHAs are load-independent.
- **Baselines on the same files (re-measured):** BAMZ v5 `--codec bam2 --ref chr20.fna
  --threads 4` 92,390,658 B sha256 `8cdbe9d2…` (12 blocks, payload_bytes 92,389,842;
  encode 198.28 s / 605.23 s user, RSS 1,518,698,496 B); `xz -9e -T4` on tumor.fastq
  127,607,952 B sha256 `587ed5a4…` (198.68 s / 376.88 s user, RSS 2,546,139,136 B; `xz -dc`
  SHA = `516dd4e9…`); ontzip FQZ5/cons 24M 164,320,263 B (`36cdd3dc…`); FQZ10
  (`--codec fastq-nn`) fails cleanly with `CodecError.Invalid { reason: fastq-nn header }`
  (tab-tag headers). Strongest pair 92,390,658 + 127,607,952 = 219,998,610 B; joint =
  **48.71%** of pair (51.29% saving); vs FQZ5/cons pair 256,710,921 B = 41.74% (58.26%
  saving); 3.8713 bits/FASTQ base. The FASTQ member adds 105 B over the 2-member BAM+ref
  archive (S3 measured 107,161,742 B).
- **714 B BAMZ v5 discrepancy explained:** Wave 6B's 92,389,944 B is the C driver's **B4
  container** (6 B header + 12 x 8 B block table = 102 B + 92,389,842 B payloads). The CLI
  writes an ONTZ container: 16 B file header + 12 x 40 B block headers + 320 B footer/index
  = 816 B + 92,389,842 B payloads = 92,390,658 B. 816 - 102 = **714 B**; payload bytes and
  block sizes are identical.
- **Old-reader behavior (pre-Wave-7A build `41e595da…`, 11,482,232 B):** `corpus info` exit 0
  (member printed `kind=? recipe=4`), `corpus list` exit 0, `corpus extract tumor.fastq` exit 1
  with `corpus: unsupported: unknown outer recipe` (0-byte output file created), `corpus range
  tumor.fastq` exit 1 `corpus: unsupported: range extraction not supported for this recipe`,
  `corpus verify --threads 4` exit 1: `OK chr20.fna`, `OK demo_tumor.bam`,
  `FAIL tumor.fastq: unknown outer recipe`, `verify: FAIL (1 of 3 members)` (1050.91 s real,
  RSS 844,578,816 B). No crash; existing members remain extractable.
- **Tests and gates:** `tests/corpus_tests.blood` 12 tests (kept S3
  `"corpus bam-fastq joint recipe roundtrip and exceptions"`; added
  `"corpus bam-fastq rejects malformed recipes and bad references"` covering bad magic,
  truncated recipe, wrong raw length, wrong record count, non-ONTZ reference, forward
  reference, missing column 3). Full `blood test --timeout 120` **274/274** (baseline on
  `ca259e0`: 272/272); `blood check` ok; `blood lint` 0 findings; `build/ontzip` 11,515,395 B
  sha256 `1378263de00283cb75114c6390e33a2e6be68d2e27f89ccf34cdaa9b61d8f251`;
  `build/ontzip-linux` 11,572,696 B sha256
  `019cbbab3e05395d48b6ff1a123cd13790ae339fbf5daa3e1d5b33c9d9d5cb6a`; selftest 34/34;
  legacy conformance 49/49 (15 legacy, 34 current).
- **Honest limits / caveats:** the joint archive is self-contained (includes the 65.5 MB
  chr20 reference member), so ratios vs the reference-excluding pair are conservative; S3's
  content-level estimate (~92,428,943 B) is a projection, not a measured archive. Extraction
  is slow because the FASTQ member decodes the BAMZ v5 container (~10 min under shared load;
  ~9-10 min in S3 at lower load). `corpus range` is unsupported for bam-fastq members. FQZ10
  cannot parse this FASTQ's tab-tag headers. Full evidence: `experiments/ontc-joint/RESULTS.md`.

## 24. Wave 7C integration notes (ONTC cross-member CRAM recipe CRR1, 2026-12-30)

- **What landed:** the Wave 7B prototype `CRR1` cross-member CRAM recipe integrated onto main
  `13f6794` (Blood 0.0.26), with the Wave 7A ID collision resolved: Wave 7A uses ONTC kind `6`
  / recipe `4` (`bam-fastq`, `BFQ1`); Wave 7C uses append-only **kind 7**
  (`KIND_RECIPE_CRAM`, `kind_name(7) = "cram-recipe"`) and **outer recipe 5**
  (`RECIPE_CRAM`). ONTC stays v1; ONTZ payload magics unchanged.
- **Files:** `third_party/htscodecs/` (vendored htscodecs 1.6.7 rANS encoder subset, 20 files
  incl. `LICENSE.md`; commit `b9fc194f772e45bb0a1f44b08cbf8697a1384bae`, BSD/Public Domain);
  `package.blood` (FFI symbols `cram_recipe_extract_file`/`cram_recipe_rebuild_file`;
  `c_sources` adds libdeflate `gzip_compress.c`, `crc32.c`, `x86/cpu_features.c` and 6
  htscodecs files; `include_dirs` adds `third_party/htscodecs`); `src/cram/cram_native.c`
  (`cram_recipe_extract_file`, `cram_recipe_rebuild_file`); `src/cram/cram.blood` (extern
  declarations + `recipe_extract_file`/`recipe_rebuild_file` wrappers);
  `src/corpus/recipe.blood` (`RECIPE_CRAM = 5`); `src/corpus/archive.blood` (`KIND_RECIPE_CRAM
  = 7`, `kind_name`, `CramRecipeHit` + `try_cram_recipe`, `best`-mode CRAM hook in
  `encode_spec`); `src/corpus/extract.blood` (`extract_cram_recipe` + dispatch in
  `extract_member`, `FmtC` need added because `materialize_ref` requires it after Wave 7A);
  `tests/corpus_tests.blood` (+2 tests, 14 total); `experiments/ontc-cram-recipe/`
  (`RESULTS.md`, `manifest.tsv`, `scripts/`).
- **CRR1 recipe layout:** leading u32 LE BAM member index + magic `CRR1`; 26-byte CRAM file
  definition; container 0 (SAM header container) verbatim; container count; per data
  container `nrec` + raw compression-header block bytes + slice-header block bytes + core
  block bytes + per-external-block `cid` + 1-byte kind (0 raw, 1 libdeflate gzip level 1,
  2 libdeflate gzip level 6, 3 htscodecs rANS Nx16) + 1-byte rANS order byte for kind 3; EOF
  container bytes. `demo_tumor` recipe: 465,311 B raw (0.422% of the 110,193,369 B CRAM;
  43,863 B zstd -19), 57 data containers, 3,063 external blocks (1,038 raw, 923 gzip, 1,102
  rANS), 3,236 CRAM blocks total.
- **Encode-time verification and fallback:** `best`-mode CRAM inputs probe earlier `ontz`
  `bam2`/`bam` BGZF-recipe members in manifest order; for each, extract the recipe, rebuild
  the CRAM from `spec[j].path` + the manifest reference via `encode_slice_records` and
  vendored libdeflate/htscodecs, compare SHA-256/size against the original; on match store
  kind 7 / recipe 5 / recipe bytes / empty chunks (`content_size=0`) and copy the BAM member's
  `needed_contigs`; on any failure (unsupported method, rebuild error, mismatch) fall through
  to raw storage (`kind=0`) exactly as before. Non-matching BAMs fail fast (e.g. `rebuild: ref
  chr6 not found c0`, `rebuild: no series for c0 cid=5131587`); the correct BAM rebuild takes
  ~7 s.
- **Extraction:** `extract_cram_recipe` validates the referenced earlier BAM2 member and its
  kind/recipe, writes its container to `/tmp/ontc_<pid>_*`, materializes the reference once
  when BAM/CRAM share ref name + needed contigs (else separately), decodes the BAM2 container
  via `platform.api.decode_file`, writes the recipe temp, calls the C rebuild, streams the
  rebuilt CRAM to output while hashing, verifies SHA-256/logical SHA-256 and sizes, and
  removes all temp files via `defer`. `corpus range` rejects cram-recipe members with
  `Unsupported` (`range extraction not supported for this recipe`).
- **Encoder dependency:** rebuild reproduces CRAMs encoded by htslib 1.25 / htscodecs 1.6.7 /
  libdeflate 1.27 with raw/gzip(1,6)/rANS Nx16 external methods. Other encoder versions or
  settings, tok3/arith/bzip2/lzma/rANS 4x8 blocks, non-SAM-identical BAMs, or multi-contig
  CRAMs with cross-contig slices fail encode-time verification and are stored raw. Vendored
  htscodecs `config.h` is empty (x86-64 scalar 32x16 rANS, arm64 NEON; both produce identical
  bytes on the 1,102 demo_tumor rANS blocks per the Wave 7B prototype).
- **Independent verification (Wave 7C, final tree `13f6794` + change, Blood 0.0.26):**
  full 16-member ONTC archive (`experiments/ontc-cram-recipe/manifest.tsv`, `--threads 12`)
  **1,610,350,362 B** sha256
  `0591251f3e9d0b089cab539715b674613eb9bc3eed16a6cc5cd07431c99d8292` vs ONTC v2
  1,724,511,114 B (`678a5f92…`) = **-114,160,752 B (-6.620%)**; recipe-attributable
  **-110,500,616 B (-6.408%)** (CRAM raw chunks -110,193,369 B; metadata delta -307,247 B:
  recipe +465,311, chunk table -342,528, chunk ids -42,816, block table -336,
  needed_contigs +7; meta comp 6,278,760 → 5,971,513); base-codec container gains -3,574,988
  B and block residual -85,148 B (measured decomposition). Member 15 `kind=7 recipe=5
  content=0 chunks=0 recipe_bytes=465311` referencing member 5 `demo_tumor.bam`; archive
  structure: 213,977 chunks, 288 blocks, unique 2,415,312,232 B, referenced 2,509,860,752 B,
  dedup 94,548,520 B, blocks_comp 1,604,378,753 B, meta raw 8,841,495 / comp 5,971,513 B.
  Create 936.07 s real / 3,105.48 s user / 15.11 s sys, RSS 4,151,738,368 B (peak footprint
  3,607,531,720 B) at load ~2–9 (ONTC v2 baseline 2473.34 s / 4146.23 s user / 20.91 s sys,
  RSS 4,546,494,464 B at load 72→35; repeat 1348.88 s / 3732.28 s / 18.61 s, RSS
  4,041,867,264 B at load 3.7→6.1). Verify `--threads 12` **OK 16/16** (all member SHAs match
  ONTC v2 originals; CRAM `176fc846b7b34a0101a8b75fa7811e2b2656cd8ae36fccbadeff0d1896a5e7ce`):
  2392.17 s real / 18,798.10 s user / 39.99 s sys, RSS 3,158,540,288 B (peak footprint
  3,062,483,896 B) at load ~6–19 (ONTC v2 baseline 2835.17 s / 10,693.68 s user / 49.29 s sys,
  RSS 2,144,059,392 B at load 63→21; Wave 7B prototype 3395.53 s / 17,152.87 s user / 118.57 s
  sys, RSS 2,393,849,856 B, peak footprint 2,841,332,472 B at load 21→156; instructions
  retired 57.28e12 vs 57.49e12). Extract CRAM member 689.82 s real / 6,978.93 s user / 24.40 s
  sys, RSS 1,056,374,784 B (peak footprint 986,711,432 B), SHA `176fc846…` = original.
- **Generalization:** `demo_normal` CRAM with `samtools view -C -T corpora/wave2/chr20.fna
  --output-fmt-option version=3.1 --output-fmt-option use_tok=0` (48,205,550 B) → recipe
  130,033 B, archive 57,345,971 B (`kind=7 recipe=5`), verify OK 3/3, extract byte-exact
  (`fa776e5f…`); default samtools 1.25 encoding (48,205,532 B, includes tok3 method-8 blocks)
  → `recipe_extract_file` returns -1 and encode falls back to raw (`kind=0`); multi-contig
  `demo.cram` (`samtools view -C -T corpora/wave2/demo.fasta --output-fmt-option version=3.1`,
  53,936,597 B, from `demo.bam` + `demo.fasta`) → recipe extract 138,518 B, rebuild fails
  container 14 (`rebuild: container 14 length mismatch got=3244987 want=3063925`) → raw
  fallback (`kind=0`, archive 139,685,115 B, verify OK 3/3, extract byte-exact `674687c5…`);
  tiny fixture (`tests/fixtures/cram/sample_default.cram`) archive 3,150 B vs old-base
  3,414 B (1,390 B recipe).
- **Old-reader behavior (pre-change `build/ontzip-base` built from `f4d7613`, 11,515,400 B
  sha256 `61fd8238ed73bb9b5e3cfa989f4ce7376d7a434c0cc659ba16a8a6f8db967008`):** on the full
  new archive `corpus info` exit 0 (`member[15] … kind=? content=0 recipe=5 raw=110193369
  content_bytes=0 logical=110193369 chunks=0 sha256=176fc846… ref=chr20.fna needed=chr20`),
  `corpus list` exit 0, `corpus extract … demo_tumor.v31.cram` exit 1 `corpus: unsupported:
  unknown outer recipe` (0-byte output file created, no crash), `corpus range` exit 1 `range
  extraction not supported for this recipe`; extracting another member (`tb_nc000962.3.fasta`)
  succeeds (`a7ac0cce…`). On the tiny new archive: `corpus info` prints `kind=? recipe=5`;
  `corpus extract` exit 1 `unknown outer recipe`; `corpus verify` prints OK for members 0 and
  1, `FAIL …: unknown outer recipe`, `verify: FAIL (1 of 3 members)` (exit 1), no crash. New
  binary on old archive (old-base stored CRAM raw `kind=0`): `corpus info`, `corpus verify`
  (OK 3/3) and `corpus extract` (SHA matches) all succeed.
- **Tests and gates:** `tests/corpus_tests.blood` 14 tests (2 new: `"corpus cram recipe
  roundtrip and verification"`, `"corpus cram recipe fallback and malformed recipe
  rejection"` covering direct C API round-trip, bad magic, truncated recipe, non-CRAM input,
  mutated-reference fallback, truncated-CRAM fallback, CRAM-before-BAM fallback). Full `blood
  test --timeout 120` **276/276** (274 + 2); `blood check` ok; `blood lint` 0 findings (1
  advice: `swappable_str_params` on `ontzip.cram.recipe_rebuild_file`; exit 0); `build/ontzip`
  **11,583,107 B** sha256
  `3eba740b858c6059a86bc1bf144b1445aade37abe5a75d6f9e900a5a4146e891`; `build/ontzip-linux`
  **11,681,008 B** static x86-64 ELF sha256
  `d3791f60cca0fcb27c5a9e262930b00276ae1d2c99b89b84c618018ca4312647` (runtime on x86-64
  Linux unverified locally); selftest 34/34; legacy conformance 49/49 (15 legacy, 34 current;
  `docs/conformance/legacy_fixtures.{json,md}` refreshed for `3eba740b…`). Full conformance
  matrix and red-team suites were re-run fresh in H2e on `8494d77e…` (125 entries, 0 failures,
  14 skipped; red-team 0 serious; see `docs/REDTEAM_WAVE4.md` §13.8).
- **Honest limits:** only `demo_tumor.bam` + `demo_tumor.v31.cram` are SAM-identical in the
  16-member archive; real-world frequency of same-reads BAM+CRAM pairs was not statistically
  measured. Encoder-version dependent (htslib 1.25 / htscodecs 1.6.7 / libdeflate 1.27);
  encode-time verification guarantees correctness via raw fallback, not that every CRAM
  compresses. Verify is heavier (+75.8% user CPU vs ONTC v2 baseline; wall 15.6% lower than
  the loaded baseline run and 29.5% lower than the Wave 7B run at lower load). Extraction
  writes ~650 MB of temp files in `/tmp` for `demo_tumor` (92 MB BAM2 container, 382 MB
  decoded raw BAM, 65 MB ref, 110 MB rebuilt CRAM); streaming/verify-caching follow-ups were
  not integrated. Archive is 1 B smaller than the Wave 7B prototype (1,610,350,363 B
  `fb40cc2f…`) due to the kind/recipe ID bytes in metadata. Full evidence:
  `experiments/ontc-cram-recipe/RESULTS.md`.

## 25. Wave 8D integration notes (ONTC v3 headroom pass: block compressor choice, metadata compaction, SV-VCF4 routing, 2026-12-31)

Base `origin/main` `b97b2d1` (Wave 8A FST2 on `c1a2d3e`, Blood v0.0.28), worktree `wave8d`. ONTZ payload formats
unchanged; ONTC archive version 2 written (header byte 4 = 2, byte 6 = metadata codec). v1
archives remain readable; pre-Wave-8D readers fail cleanly (`corpus: invalid: bad version`,
exit 1, no output file).

- **Format (`src/corpus/archive.blood`):** `VERSION = 2`, `VERSION_1 = 1`, `VERSION_2 = 2`,
  `BLOCK_LZMA = 2` (append-only; `BLOCK_RAW = 0`, `BLOCK_ZSTD = 1`), `META_ZSTD = 0`,
  `META_LZMA = 1` (header byte 6, v2 only), `MAX_BLOCK_RAW = 268,435,456`, `EncodeOpts.use_lzma`
  default true. `flush_block` keeps the smaller of zstd-19 and LZMA (LZMA1 alone, lc=3 lp=0
  pb=2 fb=273 bt4 mc=0, dict = next power of two of raw_len clamped to [4 KiB, 16 MiB], via
  vendored `third_party/lzma-sdk/` + `src/ffi/sf_lzma.c`; `corpus_lzma_block_compress` /
  `corpus_lzma_block_decompress` in `src/ffi/corpus_ffi.c` + `src/corpus/ffi.blood` +
  `package.blood`). v2 member chunk ids are zigzag-delta varints; chunk table is a bare
  `n_chunks × u32 LE` raw-length array; block table unchanged (24 B/entry); metadata compressed
  with smaller-of zstd-19/LZMA; `open_archive` validates the block table (raw_len 1..MAX,
  comp_len ≤ raw_len, offsets inside `[96, meta_off)`, codec ∈ {0,1,2}) and for v2 rebuilds
  `chunk_block`/`chunk_off` by tiling blocks and requires exact tiling; `chunk_raw_len` /
  `chunk_loc` / `chunk_crc` helpers; `corpus info` prints `archive: ONTC v2`; `--no-lzma` on
  `corpus create`.
- **Extraction (`src/corpus/extract.blood`):** `load_block` decodes `BLOCK_LZMA` (block CRC32C
  checked for all codecs) and rejects unknown codecs; `load_chunk` skips per-chunk CRC for v2
  (checked for v1); `extract_range_ontz_bgzf` makes `corpus range` work for ONTZ+BGZF members:
  VCF/BED assemble the ONTZ container in memory (SHA-256 + size check), decode with
  `vcf.stream.decode_container_mem` / `bed.stream.decode_container_mem`, check decoded logical
  size, and rebuild only the requested BGZF blocks; BAM/BAM2 write container + materialized
  reference to temp files, decode with `decode_file`, read the decoded member back, and
  rebuild the requested BGZF blocks. Other ONTZ members reject range (`range extraction not
  supported for ONTZ members`); gzip/bam-fastq/cram recipes reject range (`range extraction
  not supported for this recipe`). No new member kind or outer recipe IDs were added.
- **Manifest (`experiments/ontc-v3/manifest.tsv`):** same 16 members/3 refs as Wave 7C; the
  two HG002 SV VCFs are routed as `ontz+recipe` + codec `vcf` (existing kind 3 / recipe 2)
  instead of `best`.
- **Measured results (final tree):** full 16-member archive **1,590,048,095 B** sha256
  `6a539e66387a4a997f2a1896f42ceba4e0b8f3083c9b267e4e72920b682fdc19` vs Wave 7C
  **1,610,350,362 B** (`0591251f…`) = **-20,302,267 B (-1.261%)**: metadata **-5,438,094 B**
  (raw 8,841,495 → 1,958,981; comp 5,971,513 zstd → 533,419 LZMA; sections members 1,986,796 →
  1,255,226, refs 507, chunk_table 6,847,264 → 698,144, block_table 6,912 → 5,088), blocks
  **-14,864,173 B** = LZMA block choice -1,868,681 B (28 LZMA blocks 235,054,547 → 53,490,329
  vs zstd -19 CLI 55,359,010) + SV-VCF4 routing -17,593,823 B (two SV VCFs stored raw as ONTZ
  VCF4 containers 20,639,970 + 10,469,194 = 31,109,164 B vs baseline 48,702,987 B in 80 zstd
  blocks) + block-stream residual +4,598,331 B (loss of 29,784,081 B chunk dedup between the
  two SV VCFs, incompressible FASTA blocks stored raw/zstd, block boundary shifts). Archive
  structure: 16 members, 3 refs, 174,536 chunks, 212 blocks (182 raw 1,523,587,701 B; 2 zstd
  16,792,375 → 12,436,550 B; 28 LZMA 235,054,547 → 53,490,329 B), unique 1,775,434,623 B,
  referenced 1,840,199,062 B, dedup 64,764,439 B, chunk_refs 182,844, blocks_raw 1,775,434,623
  B, blocks_comp 1,589,514,580 B, meta_raw 1,958,981 B, meta_comp 533,419 B (meta_codec 1).
- **Cost:** create (`--threads 12`, host load ~30–60, shared with other worktrees): 3,373.94 s
  real / 4,699.86 s user / 37.22 s sys, max RSS 4,083,040,256 B (peak footprint
  4,301,050,584 B); not comparable to Wave 7C 936.07 s at load ~2–9. Verify (`--threads 12`):
  **OK 16/16**, 2,403.17 s real / 18,294.81 s user / 66.11 s sys, max RSS 3,329,671,168 B
  (peak footprint 3,272,002,752 B) vs Wave 7C 2,392.17 s / 18,798.10 s user / 39.99 s sys /
  3,158,540,288 B. Per-member extract (`--threads 12`, load ~16–17): chr20.fna 2.00 s /
  41,304,064 B RSS; demo.fasta 5.64 s / 41,369,600 B RSS; sup SV VCF 4.36 s / 625,442,816 B
  RSS; tier1 SV VCF 4.92 s / 276,791,296 B RSS. Range (64 KiB): sup SV VCF 1.11 s /
  1,188,659,200 B RSS, tier1 SV VCF 0.72 s / 371,015,680 B RSS, BED 2.75 s / 845,004,800 B RSS
  (byte-exact vs `dd`), vs pre-route chunk path 0.02 s / 28,131,328 B measured earlier on a
  2-member test archive.
- **Block-compressor benchmark (30 compressed blocks of the final archive, raw 251,846,922 B,
  stored 65,926,879 B):** zstd19 67,795,619 B (+1,868,740; enc 217.62 s, dec 0.93 s); zstd22
  67,892,121 (+1,965,242; 232.19 s, 0.98 s); bzip2 72,176,330 (+6,249,451; 18.54 s, 6.85 s);
  brotli11 64,484,867 (**-1,442,012**; 700.88 s, 2.05 s; -1,456,248 B on the 28 LZMA blocks at
  ~2.9x LZMA encode time — not adopted); xz9e 66,018,940 (+92,061; 217.59 s, 2.21 s); lzip9
  66,138,890 (+212,011; 277.36 s, 5.77 s); sdk_lzma 66,032,108 (+105,229; 241.53 s, 2.86 s);
  ppmd16 68,440,413 (+2,513,534; 66.16 s, encode-only, external 7z); ppmd32 68,862,493
  (+2,935,614; 69.69 s, encode-only). All non-PPMd candidates round-tripped ok=True. On the
  baseline 7C content (111 zstd blocks): LZMA won 107 blocks saving 5,756,225 B; brotli11 won
  110 blocks saving 6,988,141 B at 1,854.2 s; zstd22 only 51,632 B better than zstd19; bzip2
  +18,110,656; lzip9 +13,776,460; sdk_lzma all-blocks +14,058,272; ppmd16 +25,208,816; ppmd32
  +23,669,387 (PPMd beat zstd on block 115 685,904 vs 841,406 stored but needs external 7z).
- **Compatibility:** v1 fixture `tests/fixtures/ontc/legacy_v1.ontc` (17,750 B sha256
  `efeabddf58743fbecfbc7ee9b4f2316e8b5919ac5025060c78bcd8b292131881`): `archive: ONTC v1`,
  verify OK 2/2, range identical to old binary. Old binary (`8494d77e…`, pre-Wave-8D) on v2
  tiny archive (`b2cd755a129ff937559d6fcdd7a3c3da061680aaa1b1defe036cf3f0588267ab`): `corpus
  info/list/verify/extract/range` exit 1 `corpus: invalid: bad version`, extract creates no
  output file.
- **Tests and gates:** `tests/corpus_tests.blood` 17 tests (1141 lines; 13 `EncodeOpts`
  literals updated with `use_lzma: true`; 3 new: `"corpus v2 archive lzma blocks and legacy v1
  fixture"`, `"corpus ontz bgzf recipe range extraction"`, `"corpus archive rejects bad version
  and metadata codec"`). Full `blood test --timeout 120` **287/287** (24.85 s real, RSS
  1,777,336,320 B); `blood check` ok; `blood lint` 0 findings (1 pre-existing advice
  `swappable_str_params`; exit 0); `build/ontzip` **11,400,179 B** sha256
  `6da6bf75343573af564c5d65bdbbbb72a51f1f382242c29cc6f7a74e28c3203a`; `build/ontzip-linux`
  **11,751,072 B** static x86-64 ELF sha256
  `44de8539faf6c34371a8e8f9870443d3d08b72a6d6e7782451bc46d341f2ea07` (68.58 s, RSS
  948,142,080 B; runtime on x86-64 Linux unverified locally); selftest 34/34; legacy
  conformance 49/49 (15 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}`
  refreshed for `6da6bf75343573af…`). Full conformance matrix and red-team suites were not re-run for
  Wave 8D at the time (latest were Wave 6 H2d on `1378263d…`). Superseded by the H2f verification on `fd59bc10…` and the Wave 9 H2g final verification on `79bc926c…` (68 experiments / 129 entries, 0 failures; red-team 0 serious; see `docs/REDTEAM_WAVE4.md` §13.11).
- **Honest limits:** SV-VCF4 routing saves 17,593,823 B but makes `corpus range` on those two
  members decode the whole ONTZ container in memory (0.72–1.11 s and 371 MB–1.19 GB RSS vs
  0.02 s / 28 MB on the pre-route chunk path); BED ONTZ+BGZF range is 2.75 s / 845 MB RSS.
  BAM/BAM2 ONTZ+BGZF range still writes temp container/ref/decoded files and reads the whole
  decoded member into memory (heavy for large BAMs; unchanged rejection for other ONTZ
  members). brotli11 would save a further ~1.46 MB on the FASTA blocks at ~2.9x LZMA encode
  time (not adopted; no new codec ID added). Create timing is contended (load ~30–60) and not
  comparable to Wave 7C. v2 drops per-chunk CRC32C/16 B hash from disk (block CRC32C and member
  SHA-256 checks remain). Full evidence: `experiments/ontc-v3/` scripts and manifest; details:
  `docs/COMPATIBILITY.md` ONTC section, `docs/SPEC.md` Wave 8D, `docs/BENCHMARKS.md` Wave 8D,
  `docs/EXPERIMENTS.md` Wave 8D.


## Wave 8F — ONTC metadata OOB bounds checks (D26 fix) (2026-12-31)

Base `origin/main` `8090544` (Wave 8C BAMZ v6 + Wave 8D ONTC v2 + Wave 8A FST2 + Wave 7C H2e + Wave 8R; Blood v0.0.28). Fixes H2e finding **D26**: crafted ONTC metadata with out-of-bounds length fields and recomputed header/metadata CRCs trapped `bounds_check` in `open_archive` (exit 101).

`src/corpus/archive.blood` now bounds-checks every ONTC v1/v2 metadata length and count field before allocation/indexing (`meta_need`, `take_u16/u32/u64/take_str/take_hash32`, hardened 5-byte/35-bit `take_varint`, header `meta_off`/`meta_comp_len`/`meta_raw_len` caps and overflow guards, version-specific chunk-id count/varint/range checks, ref member index/contig ranges, v1/v2 chunk-table and block-table lengths, block entry validation, member chunk-sum/content-size checks); `src/corpus/extract.blood`, `src/corpus/util.blood`, and `src/corpus/fastq_bam.blood` add bounds checks for recipe/range paths (gzip/BGZF/FASTA/BFQ/ONTZ+BGZF/BAM-FASTQ), incremental `read_exact_at`, and capped preallocations. Crafted OOB metadata with recomputed CRCs returns clean `CorpusError.Invalid` (CLI exit 1, e.g. `corpus: invalid: metadata truncated: recipe`) with no trap; valid archives' bytes and extraction output are unchanged (v1 fixture verify OK 2/2; 4-member v2 tiny archive 3,013 B `1bbb0bf7…` deterministic).

**Tests and gates.** `tests/corpus_tests.blood` adds 4 tests (v2 tiny archive + metadata OOB; kind 6 BFQ1 recipe OOB; kind 7 CRR1/gzip/BGZF/ONTZ+BGZF range recipe OOB; legacy v1 fixture OOB) and `ontc_cram_recipe` platform probe now crafts ONTC v1/v2 metadata OOB cases (`oob=74` all clean fail). `blood check` ok; `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice in `src/cram/cram.blood:113`); `blood test --timeout 120` **292/292** (4 new ONTC regression tests); `blood build -o build/ontzip` -> **11,400,195 B** sha256 `efd16408cebbcbd145ea090cd476869b64ad370133da761f0333be3b41137d12`; `./build/ontzip selftest` **34/34**; `python3 tools/legacy_conformance.py --bin build/ontzip` **50/50** (16 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}` refreshed for `efd16408…`); `make linux` -> **11,768,160 B** static x86-64 ELF sha256 `0cea52fc3a243cf0807c20b7242ab75ddd465603c8395d94b9a95906835e3ccd`. Red-team suites refreshed on `efd16408…` (counts in `docs/REDTEAM_WAVE4.md` §13.9): `serious_total=0`. H2e repro script `ontc_metadata_oob_repro.py` is v1-only (pre-Wave-8D layout/zstd); it reproduced exit 101 on `c1a2d3e` and exit 1 on the fix, but cannot parse v2 LZMA metadata on `8090544` — v2-aware probe and v1 fixture tests cover both layouts. The 16-member Wave 7C archive is not present on disk (not re-verified; ONTC writer bytes unchanged).

## 26. Wave 8E integration notes (BAM2 multi-block random-access fixes + SF clean errors, 2026-12-31)

Base `origin/main` `5d81d69` (Wave 8F ONTC metadata OOB bounds checks on `8090544` = Wave 8C BAMZ v6 on Wave 8D + Wave 8A FST2 + Wave 7C H2e + Wave 8R; Blood v0.0.28). Decoder-only changes; encoder bytes unchanged. Decoder-only A/B: current build vs clean base `8090544` build (`be044e7e…`) produce byte-identical v6 containers on both v5 raw fixtures (`--codec bam2 --threads 2 --block-size 1024 --index`): `legacy_v5_gdedup.raw.bam` 2,280 B sha256 `b41339d7a804d10495123dd8e4a74664cdab244ffe27d2943b7ca50f4cc7c9d9`; `legacy_v5_auxdup.raw.bam` 1,613 B sha256 `fb76a3e101275e143a69998139495aa2d1f9c20f404d69266affbb57f157c936`.

**Root causes and fixes (`src/ffi/bamz2.c`).**
- **v5 AUX delta self-append use-after-free** (`aux_decode_block`): delta-coded MM (flag 4), ML
  (flag 1), and MD (flag 1) entries took `v = store.p + off` and then appended `v` into the
  same `Buf`; `buf_putn` reallocation invalidated `v`. Added `buf_append_self(Buf*, off, n)`
  (bounds check, reserve, `memmove`, new offset) and removed the duplicate unsafe append.
  This corrupted/failed v5 multi-block blocks with repeated AUX delta tags; reproduced by
  `tests/fixtures/bam2/legacy_v5_auxdup.ontz` (1,036 B sha256 `33c4201e…`, 2 blocks, 4
  records; raw 19,524 B sha256 `3e86b4df…`).
- **Cross-block dedup primaries decoded without the container dedup plan**
  (`bamz2_decode_block_global` / `bamz2_block_decode_global`): the primary-block decode loop
  now sets `g_gdedup = g.dedup_plan` / `g_gdedup_n = g.n_dedup` with save/restore, so a
  primary record's SEQ/QUAL are filled before the plan applies to the target block.
  Isolation on the v5-era tree: with only the AUX fix and `g_gdedup = NULL`,
  `mix3_refchrM.ontz` index build fails `bam2 decode failed` and `get-block 5` fails while
  blocks 0–4 pass; synthetic 4-block `gd_iso4.bam` old binary fails block 3
  `CodecError.ChecksumMismatch` (fixed binary encodes/decodes raw 840/960/960/192; plan n=3
  rec1→prim0 flags2, rec4→prim9, rec14→prim5; block 1 primaries 2, block 3 primaries 1).
  Fixture `tests/fixtures/bam2/legacy_v5_gdedup.ontz` (2,273 B sha256 `8d13e427…`, 4 blocks,
  15 records; raw 2,952 B sha256 `bfb2e832…`).
- **v6 MM6 cross-block primary dependencies** (`bamz2_block_primaries`): MM6 kind-2 tokens can
  reference a primary record in another block, and a collected primary block can itself have
  kind-2 tokens. Added `mm6_collect_deps` (validates `MM6` v1 magic/version, header name
  table, `n_tokens`, meta/exc lengths; collects primary block indices for `mk==2` tokens) and
  transitive collection in `bamz2_block_primaries` (target block deps + dedup-plan deps +
  MM6 deps of each collected primary; returns -2 when `out_cap` exceeded). On the rebased v6
  tree this fixed `enc --index` on the real 11-block demo slice (previously rc=1 `bam2 decode
  failed`), `get-block 5` (previously rc=1; no-index container verify was 11/11 but block 5
  failed), and index build (16 records, 11 blocks, sidecar 820 B; `enc --index` no-ref
  8,694 B / ref 9,082 B, `verify --ref` ok).

**SF clean errors (`src/platform/cli.blood`, `src/platform/index.blood`).**
`get-record`/`get-read`/`get-region` reject SF containers with exit 1 `record access is not
supported for signal-sf containers (whole-file sequential codec; use verify, dec, or
recover)`; `Reader.decode_block` rejects SF `seq > 0` with exit 1 `signal-sf blocks > 0 are
not standalone-decodable (whole-file sequential codec)`; `decode_payload_at` rejects
non-SF01 SF payloads with `signal-sf block is not standalone-decodable (whole-file
sequential codec)` (so `get-range` returns a clean range error, not `BadMagic`). Existing
`index build`/`bench-recovery`/`recover --rebuild` clean errors unchanged. No SF state
redesign; FST2 (`--codec signal-fst2` / `--signal-mode fst2`, codec ID 1) is the block-based
fast signal tier for per-block random access.

**Tests and gates.** 6 new tests in `tests/platform_v2_tests.blood` (+603 lines):
`"platform v2 bam2 multi-block aux delta random access"`, `"platform v2 bam2 multi-block
cross-block dedup primary"`, `"platform v2 bam2 real multi-block random access"` + `"... ref"`
(8 real `corpora/wave2/demo.bam` reads -> 16 records, `--block-size 2048` -> 11 blocks, with
and without `--ref`; info/verify/info --deep/dec/bam2sam==samtools/index build/get-block/
get-record/get-region/recover; 50,735 ms and 50,518 ms under load 12–95), `"platform v2 bam2
legacy v5 multi-block decode"` (both fixtures), `"platform v2 signal-sf multi-block clean
errors"`. On base `428fc7e` (with the current test file) the aux test fails at line 609 (1 != 0),
cross-block dedup at line 960 (1 != 0), real multi-block (no-ref and ref) at line 789
(assertion_failed), legacy v5 multi-block at line 693 (assertion_failed), and signal-sf
multi-block clean errors at line 1113 (assert failed). Gates on `5d81d69` + Wave 8E: `blood check` ok;
`blood lint` 0 findings (1 pre-existing advice); `blood test --timeout 120` **298/298** (288 +
4 Wave 8F ONTC + 6 Wave 8E; 41.11 s real / 141.16 s user / 5.93 s sys; with corpora hardlinks); `blood build -o
build/ontzip` **11,400,195 B** sha256
`03aa3705426a8d2cdaed9deaea3fd185d94fa5df9d8185a20fc6bc4324d6bc31`; `./build/ontzip selftest`
**34/34**; `python3 tools/legacy_conformance.py --bin build/ontzip` **50/50** (16 legacy, 34
current; `docs/conformance/legacy_fixtures.{json,md}` refreshed for `03aa3705…`); `make
linux` ok (`build/ontzip-linux` **11,767,904 B** static x86-64 ELF sha256 `b987c0286a6f7bde936ff0d1deb30cd78eb32cd1116213eafd60b6edecdd1feb`, 75.96 s real / 103.68 s user / 13.61 s sys, max RSS 946,667,520 B; runtime on x86-64 Linux unverified locally).

**Honest limits.** The 7-block v5 container `slice.b2.ontz` (51,623,430 B, raw 209,513,170 B,
block_size 33,554,432, encoded with `--ref chr20.fna`) is ref-required: `verify`/`dec`
without `--ref` fail fast with `invalid: bam2 container decode failed` (ref hash check in
`bamz2_decode_block_prepare`). With `--ref`, a 33.5 MiB block decode is dominated by the v5
quality-model `model_forward` (sampled 813/859 samples in `model_forward`; full v5
`demo_tumor` decode of 382 MB raw took 1,044.75 s real / 2,629.19 s user in Wave 6B), so
large-block single-block random access is slow rather than broken; multi-block correctness is
covered by the 11-block real tests and the v5/v6 fixtures. At landing, `get-block 0 --ref` on `slice.b2.ontz` had been running 5+ min at ~90–100% CPU without finishing (sampled in `model_forward`); no large-block completion time is claimed.

## 27. Wave 8B integration notes (SF ordered streaming RSS + SME batch-16 experiment, 2026-12-31)

- **Ordered streaming SF POD5 decode/encode** (`src/ffi/sf_api_impl.c`, no format/model/
  bitstream changes): pread header/footer CRC scan, bounded signal-block window
  (`window = threads*2`) with a persistent worker pool, main-thread in-order output, and
  streaming encode with chunked cfg selection (3 collect + 2 select passes over <=64 MB read
  chunks), chunked EB training, and ordered block emission through a header/index/footer
  writer. Full plasmid v3 8T container 498,773,529 B SHA-256 `8146a4c7...` and decoded
  SHA-256 `342d303b...` are byte-identical to the old paths; encode max RSS 4.00 GB (Wave 5D
  rebased) / 2.87 GB (old binary) -> 1.22 GB (peak footprint 0.59 GB), decode max RSS
  2.22 GB -> 0.58 GB (peak footprint 0.65 GB); `signal_subset` ONTR unchanged (365 MB enc /
  215 MB dec; container `3b5c1310...`, decoded `b647f6ca...`). Tiny POD5 fixtures and
  ss_128 container/output SHAs match the old encoder/decoder.
- **SME batch-16 SMOPA SF decode experiment — rejected** (`experiments/sme-sf/`): runtime
  SME detection and bit-exact SMOPA batch-16 kernels (microbench 5.70x plasmid v3 MLP,
  2.28x ss_128) but end-to-end full plasmid v3 8T hybrid user 3883.53 s / cycles 12.833e12
  vs NEON 4577.52 s / 14.635e12 (1.18x user, 1.14x cycles; wall 1238.59 s vs 854.20 s under
  load 11.8->59.1), ss_128 ONTR 4T 55.68 s vs 54.06 s user (0.97x), both byte-exact. Root
  `src/ffi/sf_codec.c` remains NEON-only (no non-SME regression); see
  `experiments/sme-sf/RESULTS.md` and `docs/EXPERIMENTS.md` Wave 8B.

## 28. Wave 8A2 integration notes (FST2 C decode kernel, 2026-12-31)

Base main `75b04c9` (Wave 8B + Wave 8E + Wave 8F + Wave 8C BAMZ v6 + Wave 8D ONTC v3 + Wave 8A
FST2, Blood v0.0.28). The FST2 payload (`FST2` v1, codec ID 1) and encoder are unchanged;
only the decode hot path moves to C. `src/ffi/fst2_kernel.c` (new) exposes
`fst2_decode_chunk_c` and `fst2_decode_group4_c`; `src/signal/scm3.blood` adds `@repr(C)
Fst2Chunk` and the two `fst2_decode_chunk` / `fst2_decode_group4` methods on the existing
`ScmC` service; `package.blood` adds the symbols and C source; `src/signal/fst2.blood` uses
`Fst2Chunk`, builds the packed `fc` table, dispatches `decode_into` to C (4-lane groups when
four consecutive descriptors share `n > 1`, else single-lane), and keeps the Blood reference
path as `decode_into_ref` (cross-checked by the new test `fst2 c decode matches blood
reference`). No new service, no new `needs` on shared callers, no `std.Unsafe` outside
`src/ffi/`.

- **Correctness:** FST2 containers are byte-identical to Wave 8A/8C (plasmid_subset.ontr 8M
  116,636,621 B sha256 `d2f3fee0…`, signal_subset.ontr 8M 56,578,012 B `d4712f0b…`,
  plasmid_556.pod5 8M 516,167,464 B, chrom_acc_576.pod5 8M 231,325,124 B); Wave 8A containers
  decode byte-exact (raw sha256 `1fb964ab…` / `b647f6ca…` / `342d303b…` / `98e2130d…`;
  `verify` 20/20, 16/16, 91/91, 73/73). Old pre-Wave-8A readers still reject FST2 cleanly
  (`CodecError.BadMagic`, `bad_magic`, `info` `magic=FST2 ver=1 access=unknown`).
- **Speed (load 3.1–4.3):** `bench --codec signal-fst2 --block-size 8M` 8T dec **1291.9 MB/s**
  plasmid_subset, **1467.7 MB/s** signal_subset (12T 1320.7 / 1459.5; 4T 1006.2 / 846.8; 1T
  392.1 / 243.5), 2.3–2.8× / 2.7–3.2× Wave 8A and 1.1–1.2× the S13 prototype's plasmid
  numbers; POD5 FST2 8T 249.9 MB/s plasmid_556, 215.8 MB/s chrom. Peak RSS 339.0 MB plasmid
  8T, 194.7 MB signal, 973.6 MB plasmid_556, 317.4 MB chrom. Streaming `dec` plasmid 8T is
  capped at inflight 1 by header `block_size` 35,159,266 B (pre-existing spine behavior;
  `bench` parallel decode exercises the kernel). Same-window 8T comparisons: plasmid SCM3
  910.6 / SFSH 1998.4; signal SCM3 1808.0 / SFSH 2673.1; plasmid_556 SCM3 208.6 / SFSH 335.7;
  chrom SCM3 247.6 / SFSH 364.9. `--codec auto` unchanged (`signal-fast`/SFSH on ONTR,
  `pod5`/SCM3 on POD5).
- **Gates:** `blood check` ok; `blood lint` 0 findings (1 pre-existing advice); `blood test
  --timeout 120` **299/299**; `build/ontzip` **11,416,851 B** sha256 `49109b2a…`;
  `build/ontzip-linux` **11,781,856 B** sha256 `97b5583b…`; `selftest` 34/34; legacy
  conformance **50/50** (16 legacy, 34 current; refreshed for `49109b2a…`). Full conformance
  matrix and red-team suites were not re-run for Wave 8A2 at the time (latest were Wave 7C
  H2e on `8494d77e…`). Superseded by the H2f verification on `fd59bc10…` and the Wave 9 H2g final verification on `79bc926c…` (68 experiments / 129 entries, 0 failures; red-team 0 serious; see `docs/REDTEAM_WAVE4.md` §13.11). Details: `docs/BENCHMARKS.md` Wave 8A2, `docs/SPEC.md` Wave 8A2,
  `docs/EXPERIMENTS.md` Wave 8A2.

## Wave 9A — FQZ10 speed on gm24631 (2026-12-31)

Integration notes for the Wave 9A FQZ10 speed landing (`--codec fastq-nn`, FQZ9
magic/version) on branch `wave9a` from `00d814e`, rebased onto Wave 9D/9E `735bc81`,
Blood v0.0.28. No container format change; all existing containers and fixtures decode
byte-exactly, and the new build emits byte-identical FQZ10 containers for the verified
corpora. No new extern service: the C SMix2 kernel is exposed through the existing
`ZstdC` service (`smix2_encode_raw_c`, `smix2_buf_len/copy/free`, `smix2_decode_raw_c`)
and `package.blood` adds `src/ffi/smix2_kernel.c` to `common.c_sources` plus the five
exported symbols. FQZ5 and legacy FQZ9 decode keep the Blood SMix2 reference; fastq-nn
uses the C path only for SMIX2 sections (`seq_sec_is_smix2`), with `decode_seq_sec_smix2`
/ `decode_seq_sec_smix2_into` used by `nn_codec.blood`. No `std.Unsafe` outside
`src/ffi/`; no heap allocation in Blood hot loops; model transposition and split ring are
bounded allocations freed at exit.

**Build and gates (final):** `build/ontzip` **11,466,707 B** sha256
`dd5668874784ed156192cd3388d41a45a423f6f7a1584b8475b767591a283a5f`;
`build/ontzip-linux` **11,817,248 B** static x86-64 ELF sha256
`266258c0e6ec46635fd84741af50b0ac529406d7620585af3d1e4619a85d960e`; `blood check` ok;
`blood lint` 0 findings (1 pre-existing `swappable_str_params` advice on
`ontzip.cram.recipe_rebuild_file`); `blood test --timeout 120` **300/300** (299 + new
SMix2 C-vs-reference test); `./build/ontzip selftest` **34/34**; `python3
tools/legacy_conformance.py --bin build/ontzip` **50/50** (16 legacy, 34 current;
`docs/conformance/legacy_fixtures.{json,md}` refreshed for `dd566887…` at
2026-12-31T10:33:07Z); `make linux` ok (only pre-existing zstd150 macro-redefinition and
checksum_hw crypto-attribute warnings; no warnings from Wave 9A C files). C sources clean
under `clang -fsyntax-only -Wall -Wextra` for `fqz9_qual.c` and `smix2_kernel.c`; x86-64
uses the scalar C kernel and NEON code is `#if defined(__ARM_NEON)` guarded. Full
conformance matrix and red-team suites were re-run fresh in Wave 9 H2g on the final build
`79bc926c…` on main `c420996` (68 experiments / 129 entries, 0 failures, 1,909/1,909 edge
cases, 66/66 extra checks; red-team 0 serious; see `docs/REDTEAM_WAVE4.md` §13.11).

**Performance (shared host caveat):** full gm24631 4T `ONTZIP_SPLIT=1`: encode 56.642 s =
**4.354 MB/s**, decode 59.969 s = **4.113 MB/s** (load 2.87 -> 5.88 encode, 5.88 -> 7.38
decode; user 311.01 / 324.72 s; max RSS 1.670 / 1.599 GB); container `30bbdffc…` matches
baseline, decoded `417e1b94…` matches raw; `fqz9-speed` goal 3.52 -> 4.11 MB/s. gm200
slice final: encode 3.981 s (3.782 MB/s, load 3.72 -> 4.30, RSS 1.016 GB), decode 4.260 s
(3.535 MB/s, load 4.30 -> 4.92, RSS 985 MB); earlier baseline `ontzip-base` gm200 encode
6.67-6.89 s / decode 7.24-8.01 s. zymo: encode 181.766 s = 3.916 MB/s (container
155,009,073 B `547c9b03…` = byte-identical to baseline; baseline encode 233.044 s =
3.054 MB/s), decode 225.450 s = 3.157 MB/s (decoded `4fb5bda6…` = raw); 16S: encode
200.963 s = 5.171 MB/s (container 270,169,721 B `e2e2e5da…` = byte-identical to baseline;
baseline encode 295.435 s = 3.518 MB/s), decode 211.816 s = 4.906 MB/s (decoded
`d8ea3349…` = raw); both zymo/16S ran under load 8-14.7. Helper
threads busy-poll `req` for low latency, raising user CPU (gm encode 311 s, decode 324.7 s);
the adaptive gate `load + 2T <= ncpu` disables the split path under contention
(`ONTZIP_SPLIT=1/0` overrides), so normal runs under load use the unsplit path (slower)
and the measured 4.1-4.4 MB/s figures are forced-split numbers. Details and rejected
experiments (SME SMOPA, transposed output, load variants) are in `docs/BENCHMARKS.md`,
`docs/SPEC.md`, and `docs/EXPERIMENTS.md` Wave 9A.

## 29. Wave 9B integration notes (BAMZ v6 SME decode worker policy, 2026-12-31)

- **Change:** `bamz2_container_decode` (SME batch path, `src/ffi/bamz2.c`) caps batch workers
  at 2 when the container has at most 16 blocks (`nw = min(nt, 2)`); each worker's batch
  carries up to 16 block columns per GEMM pass. Above 16 blocks the existing `nt`-worker
  assignment is unchanged. Non-SME (x86-64) path unchanged. No container format, model, or
  encoder change; decoded bytes are identical.
- **Why:** the v6 decode profile is 72.8% SME GEMM inner loop, and each worker runs one full
  pass per step for its columns (up to 16 SMOPA columns per pass). With 12 tumor blocks, four
  workers used C=3 columns per pass (4 passes/step = 48,640 SMOPAs); two workers use C=6
  (2 passes/step = 24,320 SMOPAs) with no barriers. Shared-batch row-split teams cut SMOPAs
  further but lost to barrier lockstep, shared per-cluster SME, scheduler placement and false
  sharing on the full tumor container (`docs/EXPERIMENTS.md` Wave 9B).
- **Measurements (4T, 32 MiB blocks, `--ref`, `/usr/bin/time -l`, baseline `fd59bc10...`
  back-to-back):** `demo_tumor.bam` 350.61 -> **311.87 s** (1.124x, 1.2251 MB/s raw BAM;
  instructions 6.344 T -> 4.961 T, cycles 4.302 T -> 1.989 T; SHA `a1258890...`);
  `demo_normal.bam` 293.62 -> **212.10 s** (1.384x; 4.634 T -> 2.949 T insn; SHA
  `656f95f8...`); `demo.bam` 241.16 -> **181.34 s** (1.330x; 3.496 T -> 2.320 T insn; SHA
  `cdb6ed56...`). Slices: `s300_b512k` 4.37 -> 3.70 s, `s300_b256k` 2.68 -> 2.32 s;
  unchanged-path containers within noise. Encoder bytes identical (`s300.bam`
  `--block-size 262144` -> `81ccc475...`).
- **Gates (final rebased build on `2266bb9`):** `blood check` ok; `blood lint` 0 findings (1
  pre-existing advice); `blood test --timeout 120` **300/300**; `build/ontzip` **11,466,707 B**
  sha256 `79bc926c96013c6b...`; `build/ontzip-linux` **11,817,248 B** static x86-64 ELF
  sha256 `4d8476169bf0a17b...`; `selftest` 34/34; legacy conformance **50/50** (16 legacy, 34
  current; refreshed for `79bc926c...`); `make linux` ok. Final-build tumor recheck:
  314.19 s / 614.96 s user / 3.76 s sys / 679,936,000 B RSS / 4.961 T instructions / 1.985 T cycles / 1.2160 MB/s raw BAM (SHA `a1258890...`; load 2.45 -> 4.25; 1.116x vs back-to-back baseline 350.61 s). Full conformance matrix and red-team suites were re-run fresh in Wave 9 H2g on main `c420996` (68 experiments / 129 entries, 0 failures,
1,909/1,909 edge cases, 66/66 extra checks; red-team 0 serious; `docs/REDTEAM_WAVE4.md` §13.11).
Note (Wave 14B): the worker policy described above is superseded by
`nw = clamp(ceil(nblocks / 16), 2, nt)` (`docs/PLATFORM.md` §36; `docs/EXPERIMENTS.md`
Wave 14B); the Wave 9B numbers above remain the historical 32 MiB two-worker results.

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
  byte-identical, plus new `sig-speed2` (56,055,846 B).
- **Red-team suites** fresh on `79bc926c…` (2026-12-31T19:40:17Z–19:54:09Z, 832.3 s):
  `serious_total=0` — corrupt 16 codecs / 28,616 cases (28,566 clean_fail, 50 accepted_invalid
  bam2); fuzz 21 targets / 1,856 cases (1,280 file + 576 payload); stream 22/22; cross_version
  47/47 (21 legacy); platform 33/33 (`bamz6_mm6`, `ontc_cram_recipe` `oob=74`); audit 39
  probes, 38 ok / 1 info / 0 defects; see `docs/REDTEAM_WAVE4.md` §13.11.
- **16-member ONTC v2 archive** (`experiments/ontc-v3/manifest.tsv`, `--threads 12`):
  **1,588,552,216 B** sha256
  `41e44ef4c367e4e01fd233cacf56c720fee0c07359d7a07369632b6af9d70357` (16 members, 3 refs,
  174,357 chunks, 212 blocks; create **2182.70 s real / 4159.46 s user / 39.27 s sys**, max
  RSS **2,078,326,784 B**, 2026-12-31T19:49:11Z–20:25:34Z); byte-identical to H2f.
- **x86-64 Linux runtime verification:** GitHub Actions `ubuntu-latest` run
  [53027258651](https://github.com/Timmy6942025/ontzip/actions/runs/53027258651) (2026-12-31):
  asset sha256 `4d847616…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK,
  legacy conformance 50/50 (16 legacy, 34 current), 9 byte-exact round-trips (signal-scm3,
  fastq, fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2).

## Wave 10C — ONTC create/verify speed + streaming range decode RSS (2027-01-01)

**Final Wave 10 H2h state (2027-01-01, `5b95cba`):** `build/ontzip` 11,533,043 B sha256
`bf2b6537…`, `build/ontzip-linux` 11,903,328 B sha256 `2cfa8746…`; 304/304 tests, selftest
34/34, legacy conformance 50/50, full conformance matrix 68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, 1,909/1,909 edge cases, 66/66 extra checks, red-team 0 serious,
16-member ONTC archive + range checks and Linux run 53068715636 verified on the final build
(see §29). The timings below were measured on the pre-rebase Wave 10C build; archive and range
outputs are byte-identical on the final build.

Integration notes (rebased onto `origin/main` `c10f8fc…` (Wave 10A/10B) from `4b3cb842…`;
intermediate Wave 10C binaries `build/ontzip` 11,499,891 B sha256 `9fd96030…`,
`build/ontzip-linux` 11,864,160 B sha256 `ea5a8072…`; Blood v0.0.28; timings measured on
pre-rebase `2a4c93d8…`, rebased `9fd96030…` re-checked for byte-identical range outputs):

- **Files:** `src/corpus/archive.blood` parallel block compression (`BlockComp`,
  `ChunkStore.pending`/`batch_cap`, `compress_block`, `drain_pending`, `flush_block` stages raw
  blocks; BAM header contig prefix read); `src/vcf/stream.blood` and `src/bed/stream.blood`
  `decode_container_range_mem`; `src/corpus/extract.blood` range decode integration,
  `BamDecCache`, `extract_member_cached`, `verify_all` heavy-first + BAM/light lanes with
  member-order output; `src/platform/api.blood`, `src/platform/interop.blood`,
  `src/pod5/pod5.blood` shareable extern services and Env removal from decode needs; lint
  cleanups in `src/corpus/cli.blood`, `src/io.blood`, `tests/corpus_tests.blood` (removed
  now-unused `std.sys.Env` needs; `dec_path` clone).
- **Behavior:** archives byte-identical (`41e44ef4…`); range outputs byte-identical for all
  tested VCF/BED ranges (full container SHA-256/size + footer/block validation retained);
  verify OK output unchanged (member order, exit 0/1), OK 16/16. BAM/BAM2 ONTZ+BGZF range
  still uses temp-file full decode (residual limit). Signal-sf stdin temp path uses `/tmp` on
  macOS/Linux (portability caveat outside those platforms); `/tmp/ontc_*` decode temps are
  cleaned by defers.
- **Gates:** `blood check` ok; `blood lint` 0 findings (1 pre-existing `swappable_str_params`
  advice on `ontzip.cram.recipe_rebuild_file`); `blood test --timeout 120` **303/303** (300 +
  new "corpus parallel block compression byte identical" and "corpus ontz vcf bed streaming
  range decode"; CRAM recipe roundtrip test extended with `verify_all` and dec temp cleanup;
  + Wave 10B test; with `corpora/chrom_acc_576.pod5` + `corpora/wave2/demo.bam` hardlinks);
  `./build/ontzip selftest` **34/34**; `python3 tools/legacy_conformance.py --bin build/ontzip`
  **50/50** (16 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}` refreshed for
  `9fd96030…`); `make linux` ok.
- **Performance:** create 1181.19 → 1089.60 s (-7.8%), max RSS 4,063,084,544 →
  3,866,116,096 B, footprint 4,094,807,736 → 3,693,056,224 B; verify 1355.59 s vs 1386.62 s
  (-2.2% wall under host contention; instructions -12.9%, CRAM member 15 4.90 s vs 302.11 s),
  max RSS 2,838,364,160 B vs 3,241,263,104 B (-12.4%); range 64 KiB RSS 1.23 GB→120 MB
  (sup), 379 MB→101 MB (tier1), 836 MB→74 MB (BED), 2.36 GB→102 MB (giab), 3.05–9.21x faster.
  Host load 11–17 with sibling agents; wall times contended; instructions retired flat in
  create (-0.04%) while user CPU +9.9%/cycles +0.46% (frequency/E-core share). Details in
  Wave 10C sections of `docs/BENCHMARKS.md`, `docs/EXPERIMENTS.md`, `docs/SPEC.md`.


## 28. Wave 10D integration notes (BAMZ v6/v5 multi-block standalone decode / random access, 2027-01-01)

Rebased onto `origin/main` `76e40d8` (Wave 10C on Wave 10A/10B) from `4b3cb84`; baseline for
timing comparisons is the exact `79bc926c…` binary built from `4b3cb84`; Blood v0.0.28.
Wave 10D is decoder-only: no encoder or container bytes changed.

- **Dependency-aware standalone decode.** `bamz2_block_decode_global` now takes the explicit
  global dedup plan and decodes the target + primary dependency closure in parallel. Primary
  blocks needed only for cross-block MM6/dedup SEQ skip the neural QUAL stream
  (`skip_qual_all`); their quality bytes are zeroed and never used. On `demo_tumor.bam` the
  SEQ-only primaries cost ~0.26 s each, so standalone `get-block 3` dropped from 182.57 s
  (single-thread full target + SEQ-only primaries) to **70.0 s** with the row-split NEON team
  (2.61x; block SHA `1d7d59e7…` matches the raw BAM slice).
- **Row-split NEON teams.** `qual_decode_one_team` runs the three quality-model GEMM layers
  across 2 or 4 persistent threads with spin barriers (same dot-product order, byte-identical
  logits). `bamz2_block_decode_global` schedules quality jobs on the fast-core count
  (`hw.perflevel0.physicalcpu`, 8 on the test M4 Pro): 4 threads for 1-2 quality blocks, 2 for
  3-4, one per block for 5-8, and phases (8 single-thread then row-split remainder) for 9+.
  Small payloads (<2 KiB total compressed payload) stay single-threaded; non-NEON builds
  (x86-64 Linux) use the existing scalar path.
- **Container fallback for high-Q targets.** New `bamz2_block_qual_blocks` reports how many
  blocks need QUAL for a target (target plus cross-block dedup primaries with the QUAL flag).
  On the 12-block tumor container the counts are `[12,3,2,1,3,4,10,3,3,4,1,12]`. When a target
  needs QUAL from 9+ blocks, `Reader.decode_bam2_block_best` performs one container-level
  batched decode (SME two-worker policy on Apple silicon), verifies every block CRC32C/XXH64,
  and slices the target. This is used by `get-block`, `get-record`/`get-read`, single-block
  `get-region`, and single-block `get-range`; `get-region`/`get-range` spanning multiple blocks
  prefetch the container once; `bam2sam` and `index build` use the same single-pass decode for
  v4+ multi-block BAM2 containers. Legacy v2/v3 payloads still decode block-by-block.
- **CLI/API surface.** Additive `--threads N` (0/default = auto) on `get-block`, `get-range`,
  `get-record`, `get-read`, `get-region`, `bam2sam`, and `index build`; existing public Blood
  APIs (`build_record_index*`, `bam_to_sam_file`) remain wrappers. `package.blood` adds the
  `bamz2_block_qual_blocks` FFI symbol. New test "platform v2 bam2 multi-block threads options"
  covers every new `--threads` option on a 4-block v6 fixture.
- **Byte identity (tumor container `edb4dbbc…`, 91,470,017 B, 12 blocks, 14,990 records, raw
  SHA `a1258890…`):** `get-block` 0/3/11 SHA `0095d7e4…`/`1d7d59e7…`/`6a5476a7…`; `get-record`
  0/7495/14989 bytes 4611/5857/1930 SHA `13694a91…`/`7cc03516…`/`2f1ef09f…`; `get-region`
  chr20:17164000-17570000 2,609 records 72,815,719 B SHA `75ca7014…`; narrow region
  chr20:17360000-17361000 108 records 5,484,030 B SHA `8f415b1e…`; `bam2sam` 14,990 records
  502,303,306 B SHA `dc516cf2…` equals `samtools view -h --no-PG`; index 112,881 B, 14,990
  records, 12 blocks; full `dec` raw SHA `a1258890…`.
- **Small 6-block slice (5,988,139 raw B, 138 records, container `66e06d32…`):** baseline vs
  Wave 10D back-to-back: `get-block 0` 6.06 → 2.55 s (2.38x), `get-block 5` 4.65 → 1.77 s
  (2.63x), `get-record 60` 6.04 → 2.31 s (2.61x), `get-region` (all 6 blocks) 33.40 → 7.46 s
  (4.48x), `get-range` (full raw) 33.46 → 7.67 s (4.36x), `bam2sam` 33.39 → 7.46 s (4.48x),
  `index build` 33.35 → 7.47 s (4.46x). Outputs identical: block/record/region/raw hashes and
  SAM hash `58b4b59f…` (also equal to `samtools view -h --no-PG`), sidecar SHA `e5967c85…`
  (1,564 B). Container bytes are byte-identical baseline vs new (`66e06d32…`), confirming the
  encoder is untouched.
- **Tumor timings** (Apple M4 Pro 8P+4E, shared host; wall seconds; load in parentheses):
  `get-block 0` **321.9 s** (13.7-20.4), `get-block 11` **320.2 s** (15.9-15.5), `get-block 3`
  **70.0 s** (7.4-6.7), `get-record 0` **319.0 s** (25.6), `get-record 7495` **161.3 s**
  (11.6-14.6), `get-record 14989` **412.6 s** (9.7-25.7), `get-region` multi-block **431.3 s**
  (9.2-15.8), `get-region` narrow two-block region **379.7 s** (16.2-14.4), `bam2sam`
  **313.7 s** (25.1-14.5), `index build` **304.2 s** (6.0-6.5), full `dec` **313.3 s**.
  Baseline tumor `get-block` was not run to completion (old algorithm decodes all 12 blocks
  with full QUAL sequentially; measured single full block 182.57 s → ~2,190 s ≈ 36.5 min for
  target 3). Peak RSS 785-888 MB for standalone/container paths, 847-855 MB for region/bam2sam.
- **Gates (final rebased build `bf2b6537…`):** `blood check` ok; `blood lint` 0 findings (1
  pre-existing `swappable_str_params` advice); `blood test --timeout 120` **304/304**;
  `./build/ontzip selftest` **34/34**; `python3 tools/legacy_conformance.py --bin build/ontzip`
  **50/50** (16 legacy, 34 current); `make linux` ok (`build/ontzip-linux` 11,903,328 B
  `2cfa8746…`). Host load was 2.7-25.6 during measurements due to sibling jobs and Spotlight;
  timings are single runs with load noted, not quiet-machine guarantees.

## 29. Wave 10 H2h final verification (2027-01-01, `5b95cba`, `bf2b6537…`)

Full verification of the v1.0.1 candidate (Wave 10A libontzip C ABI, Wave 10B `version`/v1.0.1
bump, Wave 10C ONTC parallel block compression + streaming VCF/BED range decode + verify
cache/lanes, Wave 10D BAMZ multi-block standalone decode/random access; on Wave 9 H2g
`c420996`; Blood v0.0.28). `build/ontzip` **11,533,043 B** sha256
`bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432`; `build/ontzip-linux`
**11,903,328 B** sha256 `2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef`;
`blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120`
**304/304**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed
for `bf2b6537…`), `make lib` / `make lib-test` ok (15 exported symbols, 13 ctypes tests),
Python **29/29**, `make linux` ok. No product code changed in H2h.

- **Full conformance matrix** fresh on `bf2b6537…`: 68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, 1,909/1,909 edge-case checks, 66/66 extra checks; all 129 H2g entries byte-identical.
- **Red-team suites** fresh on `bf2b6537…`: `serious_total=0` (corrupt 16/28,616, fuzz
  21/1,856, stream 22/22, cross_version 47/47, platform 35/35 with new `ontc_stream_range` +
  `bamz_random_access`, audit 41 probes 40 ok / 1 info / 0 defects with new `version_command` +
  `libontzip_error_paths`); see `docs/REDTEAM_WAVE4.md` §13.12.
- **16-member ONTC archive + ranges:** 1,588,552,216 B sha256 `41e44ef4…` (16 members, 3 refs, 174,357 chunks, 212 blocks; create 1975.38 s real / 4561.50 s user / 15.85 s sys, max RSS 2,222,800,896 B at load 17.07→50.77; verify 1833.32 s real / 4395.22 s user / 11.52 s sys, max RSS 2,381,955,072 B, OK 16/16; 12/12 routed VCF/BED range reads byte-identical to full extracts, 0.15–1.50 s, RSS 48–120 MB under load 45–57); routed VCF/BED range slices (4×64 KiB + 8
  boundary ranges) byte-identical to full extracts and expected SHA-256 values.
- **BAMZ random-access feature check** on a 6-block `demo_tumor.bam` slice: container
  1,311,142 B `66e06d32…` (6 blocks, 138 records, raw 5,988,139 B); sidecar 1,564 B
  `e5967c85…`; `get-block` 0/2/5, `get-record 60`, `get-region chr20 17350000 17354000`
  (138 records, 5,987,358 B), `get-range` (full raw, equals `dec`), `bam2sam` (equals
  `samtools view -h --no-PG`) all byte-exact; timings under load 50–66 were 20–160 s per
  command (dedicated Wave 10D numbers at load 8.8–9.8 are the reference).
- **x86-64 Linux runtime** verified on GitHub Actions run 53068715636 (asset sha256
  `2cfa8746…` OK, static stripped ELF, selftest 34/34, corpus selftest OK, legacy conformance
  50/50, 9 byte-exact round-trips); `.github/workflows/linux-verify.yml` pin updated in
  `5b95cba`.
- **Quickstart** walkthrough re-run end-to-end on `bf2b6537…` with every size/SHA-256 matching.
- **Pre-existing observations** (reproduced on the v1.0.0 build `79bc926c…`, kept out of the
  scored probes): `corpus range` on a crafted semantically invalid BGZF recipe, cross-container
  `.oidx` acceptance by `get-record`/`get-region`, VCF gzip-prefix > block-size encode, and
  `--help` missing `--threads N` on Wave 10D commands; see `docs/REDTEAM_WAVE4.md` §13.12.

## 30. Wave 11A — fix four disclosed observations (2027-01-01)

Fixes the four pre-existing observations disclosed by Wave 10 H2h (`docs/REDTEAM_WAVE4.md`
§13.12) on the v1.0.1 candidate. No container/codec output bytes change for valid inputs.
`build/ontzip` **11,549,683 B** sha256
`86315f1268ad8a4cce855f4ceef63480299fade1ef091decf5cf83ea9a9fe524`.

- **ONTC `corpus range` BGZF recipe validation (`src/corpus/extract.blood`).**
  `validate_bgzf_recipe_meta` checks recipe bounds, `comp_id` in `{0,1,2}`, sum `raw_len` ==
  `logical_size`, and sum `comp_len + 26` == `raw_size`; it runs in both `extract_range`
  (CODEC_CHUNKS BGZF branch) and `extract_range_ontz_bgzf`. `verify_exc_payload` inflates
  `COMP_EXC` payloads and verifies them against the raw block in both range loops, and
  `bgzf_process_block` rejects unknown `comp_id` values so `verify`/`extract` and `range`
  agree. Crafted invalid recipes (`n_blocks=0`, reduced `comp_len`, invalid `comp_id`) now
  return exit 1 (`bgzf recipe content size mismatch`, `bgzf recipe output size mismatch`,
  `bad bgzf recipe block`) instead of rc 0 with empty/wrong bytes; valid archives still range
  byte-exact (rc 0).
- **`.oidx` sidecar container binding (`src/platform/index.blood`, `cli.blood`, `api.blood`,
  `lib/capi.blood`).** Sidecar format v3: `INDEX_VERSION=3`, `INDEX_HEADER_LEN=128`, container
  SHA-256 stored at offset 96 (`INDEX_CONTAINER_SHA_OFF`), `RecordIndex.container_sha256`.
  `validate_record_index` / `validate_sidecar_file` check container size, block size, block
  count (block-indexed formats; FQZ9/FAST5/SLOW5 skip block count), and for v3 the container
  SHA-256 (`sha256_file` via `CorpusC`). `Reader.open_with_index` validates an existing sidecar
  before attaching FQZ5 checkpoints; `get-record`/`get-read`/`get-region`, `bench-random`, and
  `index build` validate the sidecar. Legacy v1/v2 sidecars remain readable and are validated
  by size/block size/block count. Repro: cross-container `get-record`/`get-region` exit 1
  `sidecar container size mismatch` (previously rc 0 wrong bytes); tampered SHA-256 with
  resealed CRC fails `sidecar container sha256 mismatch`; own v3 sidecar works.
- **VCF gzip/BGZF prefix larger than `--block-size` (`src/vcf/stream.blood`).**
  `VcfIn.next_block` calls `fill_raw(bs + 1)` when the raw buffer is empty or mode is still 0,
  so gzip/BGZF mode detection runs even when the gzip prefix exceeds the block size. Repro on
  a 67,151 B gzip VCF (378,629 B raw, 10,000 records) with `enc --codec vcf --block-size
  16384`: 39,925 B container (9.484x, 24 blocks), `dec` == raw, `verify` 24/24; BGZF variant
  (72,265 B) `corpus create --codec-block-size 16384` verifies OK and `corpus range` rc 0.
- **`--help` `--threads N` (`src/io.blood`).** `print_usage` now lists `[--threads N]` on
  `index build`, `get-block`, `get-range`, `get-record`, `get-read`, `get-region`, and
  `bam2sam`.
- **Tests/probes.** `tests/platform_tests.blood` asserts `--threads N` on all 7 help lines;
  `tests/vcf_tests.blood` adds "vcf gzip prefix larger than block size roundtrip";
  `tests/platform_v2_tests.blood` adds "platform v2 sidecar container binding" and updates
  sidecar version expectations 2 → 3; `tests/corpus_tests.blood` extends the ONTC BGZF range
  test with `n_blocks=0` and reduced `comp_len` recipes. Red-team
  `experiments/redteam-wave4/tools/platform_test.py` adds `ontc_stream_range` mutations
  `recipe_nblocks0` / `recipe_b0_complen_minus8` and `bamz_random_access` cross-container
  sidecar cases (`sidecar_bind=2`, `side_sha_flip_resealed`, `side_legacy_v2`);
  `audit_probe.py` adds `help_threads_flags` and `vcf_gzip_prefix_block_size`.

## 31. Wave 11C integration notes (ONTC block-codec probe fix, 2027-01-01)

Base `origin/main` `8e2f4d8` (Wave 11A + Wave 11D; Blood v0.0.28). One ONTC writer change:
`src/corpus/archive.blood` `compress_block` removes the zstd level-1 probe gate. It now
always tries zstd-19 (`level`; default 19) and stores `BLOCK_ZSTD` when `cn > 0 && cn <
raw_len`; LZMA is tried only when `use_lzma && raw_len >= 64 && codec == BLOCK_ZSTD && cn *
100 < raw_len * 99`. The old probe rejected all 182 raw blocks (zstd-1 ratios
0.9942–1.000028), leaving 28 blocks where zstd-19 saves 386,938 B total as raw; the 30
previously compressed blocks (28 LZMA + 2 zstd) have zstd-19 ratios 0.23–0.87 and are
unchanged. New full 16-member archive: **1,588,165,398 B** sha256 `ad907ab89da3f28dcfda144346a8e964dd2f6d968fa11eb9aa7ed5610419968a`
(1,362.63 s real / 4,084.39 s user / 10.19 s sys / max RSS 4,116,758,528 B) vs baseline **1,588,552,216 B**
`41e44ef4…` = **−386,818 B** (blocks −386,938 B; metadata comp +120 B). No format, version,
codec ID, metadata layout, or reader change; `BLOCK_ZSTD = 1` was already supported in ONTC
v2, so old readers accept new archives and new readers accept old ones. Create 1,362.63 s
real / 4,084.39 s user / 10.19 s sys, max RSS 4,116,758,528 B at load ~31 (baseline
1,669.08 s / 3,636.85 s / 13.15 s at different load; full-run user +447.54 s including
zstd-19 on the 182 raw blocks; standalone zstd-19 microbenchmark ~+106 s CPU).

- **Compatibility:** `tests/fixtures/ontc/legacy_v1.ontc` verify OK 2/2; legacy conformance
  50/50 (16 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}` refreshed for
  `13e29b8d…`); new archive verification: `verify_new16.py` OK (30/30 zstd blocks decompressed + CRC32C match; 28 raw→zstd blocks match zstd-19 sizes; all 184 other blocks unchanged; metadata raw differs only in block table: 28 codec bytes + comp_len/data_off fields; header offsets consistent); affected members 7, 8, 9, 10, 11, 13, 14 extracted streaming to SHA-256 matching `corpus info`; old binary `86315f12…` info rc=0 and member 11 extraction SHA-256 match; `corpus info` rc=0.
- **Tests:** `tests/corpus_tests.blood` adds "corpus zstd19 compresses blocks missed by
  zstd1 probe" (1.2 MB raw member with a 600 KB repeat at 600 KB distance; asserts
  `BLOCK_ZSTD`, `comp_len < raw_len`, byte-exact extraction, verify OK). `blood test
  --timeout 120` **307/307** (306 + 1 new).
- **Gates:** `blood check` ok; `blood lint` 0 findings (1 pre-existing
  `swappable_str_params` advice at `src/cram/cram.blood:113`); `blood build -o build/ontzip`
  → **11,549,683 B** sha256 `13e29b8d05d9cfca88a3e973e27a02ac361ef3cb806ba14c7b5bee5bc1360ddd`;
  `selftest` 34/34; Python 46/46; `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B
  `8f0f8df3…`, `build/libontzip.a` 14,876,048 B `4affc7da…`); `make linux` → **11,921,120 B**
  static x86-64 ELF sha256 `7a65e53dfbcc453fd6363d3e3229103c0f614fd16be561d1798352e32bfb0e94`.
  Full conformance matrix, red-team refresh, and full 16-member `corpus verify` were not
  re-run for Wave 11C.
- **Rejected experiments (details in `docs/EXPERIMENTS.md` Wave 11C):** per-block brotli q11
  (small archive −1,354,402 B, full potential −1,836,393 B, rejected: +860,407 B binary, 35
  vendored files, new codec ID/compatibility break, ~2.7× LZMA CPU, and 12A DNA codec
  supersedes 1.34 MB of its win); LZMA tuning (default optimal; alternatives +301 to +12,273
  B over 6 blocks); zstd22 (small −11,211 B per-block min, block 28/55 −18 B each); metadata
  (already LZMA; alternatives worse/negligible). CRAM-forced-raw control archive
  1,698,664,705 B `d1e304a8…` isolates the CRAM recipe at −110,112,489 B (−6.482% of
  control); Wave 7C's −6.620% decomposes into −6.408% recipe/metadata and −0.212% unrelated
  container codec/writer changes.

## 31. Wave 12B integration notes (VCF4 side-stream LZMA1 + container-wide side table, 2027-01-01)

- **Format:** `VCF4` magic/version 1 unchanged; append-only side methods 2 (LZMA1) and 4
  (container-wide slice), `FLAG_GLOBAL_SIDES = 32` on block 0 inserting `u32 gside_len` +
  gside blob (`u32 n_entries`; per entry u16 name_len, name, method 0/1/2, raw_len u64,
  comp_len u64, bytes) after the fixed 20-byte prefix. Each block side entry with method 4
  stores raw_len = slice length and comp_len = offset into the per-name global stream (blocks
  concatenate in block order). `rnames_dict` stays raw; method 3 is reserved for DNA-CM and
  never emitted. Per-block LZMA dict cap 16 MiB; global dict cap 64 MiB; LZMA tried only when
  raw_len >= 1024 (and for global streams >= 65,536 B LZMA is tried directly without a
  zstd-19 pass; smaller streams compare raw/zstd-19/LZMA1). Global table emitted when pending
  group has >= 2 VCF4 blocks and >= 65,536 B raw side bytes (<= 1 GiB); encoder pending caps
  512 MiB raw side bytes or 512 MiB compressed payload, after which blocks are finalized
  per-block and later blocks stay per-block. Decoder caps per-side raw 512 MiB, total global
  raw 1 GiB.
- **Code:** `src/ffi/vcf_side.c` (`vcf_lzma_side_compress` / `vcf_lzma_side_decompress`
  wrapping `sf_lzma_alone_compress_ex` / `sf_lzma_alone_decompress`), `package.blood` symbols
  and C source, `src/bam/zstd.blood` (`vcf_lzma_compress` / `vcf_lzma_decompress` through
  `ZstdC`), `src/vcf/codec.blood` (SideSet deferred finish, `side_compress_best`,
  `side_compress_global`, `GlobalSides`/`parse_global_sides`, `parse_vcf4_layout`,
  `finalize_block_sides`, `rewrite_global_blocks`, `side_raw_total`,
  `decode_block_with_gs`), `src/vcf/stream.blood` (deferred pending pipeline,
  `finalize_group`, `flush_pending`, `append_group`, global-aware decode in
  `decode_prefixed`/`decode_container_mem`/`decode_container_range_mem`/`decode_compare_mem`/
  `bench_bytes`), `src/platform/index.blood` (`decode_vcf_frame_mut_gs`,
  `decode_vcf4_block`, `build_record_index`), `src/platform/api.blood` (`verify_file`),
  `src/platform/bench_stream.blood`, `src/io.blood` (`bench_decode_breakdown_ref`),
  `src/platform/registry.blood` VCF4 notes.
- **Sizes (32 MiB blocks, 4T):** GIAB 20,601,834 -> **20,599,877 B** (-1,957 B; sides 18,180
  -> 16,143); Tier1 10,469,194 -> **9,795,367 B** (-673,827 B, -6.436%; sides 9,269,797 ->
  8,594,534); SUP 20,639,970 -> **19,668,485 B** (-971,485 B, -4.707%; sides 19,680,369 ->
  18,708,254). SV pair 31,109,164 -> 29,463,852 B (-1,645,312 B, -5.29%). Decoded SHA-256
  unchanged (`de5edef1…` / `acb72e39…` / `787c06c9…`); per-block LZMA alone was -913,154 B
  (SUP 20,069,371 / Tier1 10,126,639) and the global table adds -732,158 B on the SV pair.
- **Side tables:** SUP `ann_f9` 127,209,967 -> 2,542,950, `ann_rest` 66,256,714 -> 1,061,621,
  `alt` 8,061,540 -> 933,991, `ref` 5,998,769 -> 884,555, `rnames_dict` 12,789,817 raw; Tier1
  `ref` 26,517,520 -> 4,136,326, `alt` 10,695,449 -> 1,606,012, `cluster_ids` 1,896,016 ->
  728,447; GIAB `id_tokens` 5,856,769 -> 910, `alt` 65,489 -> 8,625, `ref` 34,673 -> 6,608.
- **Trade-offs (back-to-back, load 15-30):** encode SUP 6.64 -> 52.56 s wall / 20.32 -> 61.48
  s user / RSS 845 -> 1,818 MB; Tier1 8.00 -> 22.23 s / 19.81 -> 26.88 s user / RSS 660 -> 841
  MB; GIAB 7.60 -> 9.21 s wall (user 12.52 -> 13.14 s) / RSS 257 -> 391 MB. Decode 4T to
  `/dev/null`: SUP 0.25 -> 0.41 s / RSS 378 -> 564 MB; Tier1 0.21 -> 0.48 s / RSS 229 -> 270
  MB; GIAB 6.42 -> 6.10 s wall (user 11.04 -> 11.39 s) / RSS 181 -> 186 MB. Range/record
  access parses/decompresses the whole global table (Tier1 `get-block 4` / `get-record 500` /
  `get-range` 0.38-0.43 s); `verify` tier1 5/5 1.36 s, SUP 17/17 1.29 s, GIAB 35/35 10.4 s.
- **Rejected:** DNA-CM method 3 for REF/ALT. Against these whole-stream LZMA sizes the H2
  `dnacm3` prototype saves ~57 KB across the four REF/ALT streams (Tier1 alt -61,819 B, SUP
  alt -3,014 B, SUP ref -1,808 B, Tier1 ref +9,390 B worse) while costing ~20 s extra decode
  (~2.5 MB/s CM vs 150-780 MB/s LZMA) and ~335 MB/state; per-block CM (-232,986 B vs per-block
  LZMA in H2) is mostly subsumed by the whole-stream table. Also rejected: skipping zstd-19
  comparison for global streams < 65,536 B, and per-stream sequential zstd-19+LZMA passes
  (parallelized with `par_map`, LZMA direct for >= 65,536 B).
- **Compatibility:** old readers fail cleanly on new containers (`CodecError.Truncated` /
  `Invalid`, exit 1); legacy conformance 50/50 (16 legacy, 34 current; refreshed for
  `4afd26f9…`).
- **Tests/gates:** `tests/vcf_tests.blood` +3 (per-block LZMA roundtrip + corrupt fail,
  global table roundtrip/isolation/corruption, multi-block CLI 1T/4T + verify/get-block/
  index/get-record); `blood test --timeout 120` **310/310**; `blood check` ok; `blood lint` 0
  findings (1 pre-existing advice); `selftest` 34/34; Python 46/46; `make lib-test` ok;
  `make linux` ok (`build/ontzip-linux` 11,988,832 B `50b2c74b…`). Full conformance matrix,
  red-team suites, and x86-64 Linux runtime verification were not re-run for Wave 12B.

## 32. Wave 11B — BAM/BAM2 partial range decode for ONTC range reads (2027-01-01)

`corpus range` on ONTZ+BGZF BAM/BAM2 members no longer decodes the whole member to a temp BAM.
`extract_range_ontz_bgzf` scans the BGZF recipe for the overlapping blocks and raw span,
writes the container to a temp file while verifying its full SHA-256/size
(`write_container_to_file`), builds the BAM reference in memory from the reference member's
FASTA-recipe content chunks when `content_codec == CODEC_CHUNKS && outer_recipe ==
RECIPE_FASTA` and the contig lengths sum to the member logical size (otherwise
`materialize_ref` writes the needed contigs to a temp FASTA and `load_refs` parses it), opens
`Reader.open_refs` on the temp container (validating codec `bam`/`bam2`, non-empty entries,
`total_raw == logical_size`), decodes only the overlapping ONTZ blocks with
`Reader.read_raw_range_partial`, and rebuilds only the requested BGZF blocks (`bam_raw_lo` as
the decoded base). No decoded BAM temp file or full decoded BAM buffer is created; empty BAM
ranges validate the container and return without inner decode/rebuild.

`Reader.read_raw_range_partial` policy: BAM2 v4+ single-block ranges decode standalone via
`decode_block` (`decode_bam2_block` with cross-block dedup/QUAL dependency closure); multi-block
ranges (`n_hit > 1`, including full coverage) and single blocks whose `bam2_qual_blocks` count
reaches 3/4 of the container's block count (`sum_q * 4 >= n_total * 3`; q >= 9 for the 12-block
tumor container, matching Wave 10D) call `decode_bam2_all_raw` once (4 threads) and copy the
overlapping slices. BAM v1 and BAM2 single-block/legacy containers use the existing per-block
decode path. Wave 11A's full BGZF recipe metadata validation remains in place before rebuild.

**Layout findings** (full16 `experiments/ontc-v3/manifest.tsv`, created with baseline binary:
**1,588,552,216 B** sha256 `41e44ef4c367e4e01fd233cacf56c720fee0c07359d7a07369632b6af9d70357`,
16 members / 3 refs / 174,357 chunks / 212 blocks; create 1775.92 s real / 3910.35 user / 12.49
sys, max RSS 3,353,313,280 B, peak footprint 3,343,076,544 B, load 7.03→62.48):
- `demo.bam`: container **30,126,526 B** `5e95373ff5532d94…`, 4 blocks raw 128,498,002 B,
  q per block `[2,2,2,1]`, 2,561 BGZF blocks.
- `demo_normal.bam`: container **41,563,780 B** `662cc3edbc21d63e…`, 5 blocks raw
  163,501,549 B, q `[1,1,1,1,1]`, 3,194 BGZF blocks.
- `demo_tumor.bam`: container **91,470,017 B** `edb4dbbc64d1658f…` (matches Wave 10D), 12
  blocks raw 382,070,490 B, q `[12,3,2,1,3,4,10,3,3,4,1,12]`, 7,603 BGZF blocks.
- Reference members are FASTA-recipe content chunks (chr20 64,444,167 bases, demo.fasta
  235,266,715 bases, tb 4,411,532 bases), so the in-memory ref builder is used for all three
  BAM members.

**Measured `corpus range`** on full16 (baseline `build/ontzip` Wave 11A
11,549,683 B `86315f12…`; new measurement build 11,582,739 B `e45d0ac2…` on base `8e2f4d8`
(rebased onto Wave 12B for landing: final build 11,632,691 B `2d1052a7…`, BAM range path
unchanged; normal b0 re-verified byte-identical on the final build at 93.04 s / 369.00 user /
204.5 MiB, load 10.3→9.1); one run each, shared host,
load before→after in parentheses; all outputs `match=true` against expected SHA-256 of the
original corpora file slice):

| member / range | baseline wall / user / RSS | new wall / user / RSS | notes |
|---|---|---|---|
| demo b3 q=1 | 253.87 s / 407.46 s / 1118.3 MiB (11.8→44.5) | **162.52 s / 462.75 s / 535.2 MiB** (23.6→26.6) | best lower-load run on pre-rebase build: 76.36 s / 273.94 s / 555.6 MiB (22.4→15.3) |
| demo start q=2 | (baseline same full decode) | 189.41 s / 1206.95 s / 571.0 MiB (26.6→50.7) | 8-thread NEON teams spin under load; user > baseline |
| demo mid q=2 | — | 230.58 s / 1561.37 s / 560.3 MiB (50.7→41.4) | |
| demo end q=1 | — | 128.58 s / 396.18 s / 558.7 MiB (41.4→22.9) | |
| demo boundary (2 blocks) | — | 206.88 s / 370.28 s / 562.2 MiB (22.9→15.0) | container fallback; 1.23× wall / 1.10× user / 1.99× RSS vs baseline |
| demo empty / clamp | — | 1.74 s / 1.68 s / 505.0 MiB; 1.72 s / 1.66 s / 505.1 MiB | clamp hits EOF BGZF block only |
| normal b0 q=1 | 335.93 s / 575.04 s / 415.9 MiB (44.5→10.6) | **114.29 s / 396.76 s / 204.3 MiB** (13.5→14.6) | 2.94× wall / 1.45× user / 2.04× RSS |
| normal boundary (2 blocks) | — | 226.84 s / 431.74 s / 410.1 MiB (14.6→4.7) | container fallback; 1.48× wall / 1.33× user vs baseline |
| normal empty | — | 0.62 s / 0.58 s / 149.8 MiB | |
| tumor b3 q=1 | 392.88 s / 648.02 s / 1138.7 MiB (10.6→22.0) | **86.17 s / 307.28 s / 783.2 MiB** (4.4→6.5) | 4.56× wall / 2.11× user / 1.45× RSS |
| tumor b4 q=3 | — | 187.21 s / 910.09 s / 788.2 MiB (6.5→23.5) | |
| tumor boundary (blocks 3+4, q=1+3) | — | **327.56 s / 618.48 s / 771.7 MiB** (25.3→13.3) | container fallback (final policy); old standalone policy was 383.79 s / 1627.49 s / 804.8 MiB |
| tumor start (q=12) | — | **337.20 s / 638.32 s / 758.1 MiB** (15.2→7.0) | container fallback; 1.17× wall / 1.02× user / 1.50× RSS vs baseline |
| tumor empty | — | 0.94 s / 0.82 s / 149.9 MiB | |

Byte-identical range SHA-256 evidence (expected slice = original corpora file slice): demo
b3 `1017f9a6…`, start `3c2c0bc1…`, mid `60afcef4…`, end `a25fed68…`, boundary `db391fa6…`,
clamp `41f45e0c…`, empty `e3b0c442…`; normal b0 `941893a3…`, boundary `ff5a79ec…`, empty
`e3b0c442…`; tumor b3 `f76bc4bc…`, b4 `60250ef1…`, boundary `210a366a…`, start `20a4cdd8…`,
empty `e3b0c442…`; all 16 full16 range runs matched.

**Gates (final rebased build `2d1052a7…`):** `blood check` ok; `blood lint` 0 findings (1
pre-existing advice `src/cram/cram.blood:113`); `blood test --timeout 120` **311/311** (310
upstream + new `corpus ontz bam2 partial range decode`); `selftest` 34/34; legacy conformance
**50/50** (16 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}` refreshed for
`2d1052a7…`); `make lib-test` ok (13 ctypes tests); Python **46/46**; `make linux` ok
(`build/ontzip-linux` 12,008,032 B `0f03ce1e…`, static stripped x86-64 ELF). New tests: `corpus ontz bam2 partial
range decode` (ref-required + no-ref bam2, 2 blocks, start/mid/end/empty/clamp/full,
corrupted payload clean fail, temp cleanup) and `legacy_bam2_v5` partial range checks.

**Honest limits:** q>=9 blocks and multi-block ranges still decode the full container (tumor
start/boundary ~328–337 s, RSS ~758–772 MiB vs baseline 1139 MiB); partial decode wins most
on q=1 single-block ranges (normal/tumor 2.9–4.6× wall, ~2.0–2.1× RSS on demo/normal q=1,
1.45× on tumor because MM6 closure still decodes SEQ primaries); q=2–4 standalone blocks use
multiple NEON teams (8/6 threads) whose spin barriers inflate user CPU under shared-host load
(demo q=2 189–231 s / 1207–1561 user vs baseline 254 s / 407 user; wall still 1.1–1.3× faster
and RSS ~2× lower; quiet-load demo q=1 76 s / 274 user); no full conformance matrix,
red-team suites, or x86-64 Linux Actions runtime rerun in this wave; BAM v1 is covered by
tests/fixtures, not a full16 member; unusual FASTA layouts fall back to materialized reference
files; the full16 archive was created with the baseline binary and is byte-identical to Wave
10 H2h (`41e44ef4…`).

## 33. Wave 12A — ONTC DNA-CM block codec (2027-01-01)

Base `origin/main` `6066931` (Wave 11B on Wave 12B `0ab177c` on Wave 11C `7c402ac` on
Wave 11A/11D `8e2f4d8`; Blood v0.0.28); Wave 12A archive measurements below were taken on
`7c402ac` + Wave 12A before Wave 12B/11B landed (their changes affect VCF4 and BAM range decode,
not the DNA-CM blocks). Adds ONTC v2 block codec `BLOCK_DNA_CM = 3` (`src/ffi/dnacm.c`) for DNA/FASTA blocks,
ported from the verified `dnacm3` context-mixing prototype; no new ONTC version, metadata
codec, member kind, outer recipe, or ONTZ payload format/version.

- **Format and selection (`src/corpus/archive.blood`, `src/corpus/ffi.blood`,
  `src/corpus/cli.blood`, `package.blood`):** `BLOCK_DNA_CM = 3` is appended after `0` raw,
  `1` zstd, `2` LZMA; `open_archive` accepts codec ≤ `BLOCK_DNA_CM`. `EncodeOpts.use_dna_cm`
  / `ChunkStore.use_dna_cm` default true; `corpus create --no-dna-cm` opts out. `compress_block`
  always tries zstd at the requested level (`BLOCK_ZSTD` when smaller than raw), tries LZMA
  (unless `--no-lzma`) when zstd-19 is <1% smaller than raw, and tries DNA-CM (unless
  `--no-dna-cm`) when the block has no NUL bytes, ≥90% uppercase A/C/G/T, and length
  64 B..256 MiB; the smallest output wins. DNA-CM
  payload: u64 LE raw_len + u32 LE run count + varint gap/len/byte runs for non-ACGT bytes +
  arithmetic-coded 2-bit-per-base context-mixing stream (direct orders 1..8, hashed orders
  10..32 at 2^23 states, count-adaptive state maps, 4-context logistic mixer, 16/24-mer match
  model; embedded stretch/squash tables). `corpus_dnacm_is_candidate`,
  `corpus_dnacm_compress`, `corpus_dnacm_decompress` are exported through `package.blood` +
  `src/corpus/ffi.blood`.
- **Extraction (`src/corpus/extract.blood`):** `decode_block_payload` centralizes block decode
  for zstd/LZMA/DNA-CM/raw (malformed DNA-CM payloads fail `block dna-cm failed`; CRC mismatch
  fails `block crc mismatch`; unknown codec fails `unknown block codec`). `ParChunks` decodes
  chunked-member blocks (raw/gzip/BGZF/FASTA recipes) in parallel windows of up to 4 blocks
  when `--threads N` > 1, capping decode memory; ONTZ container members and `corpus range`
  stay sequential.
- **Compatibility:** old readers (Wave 11A `86315f12…` and earlier) reject archives containing
  a DNA-CM block at open with `corpus: invalid: bad block table entry` (exit 1, no partial
  output; checked with the Wave 11A binary on a 3-member DNA-CM archive). `--no-dna-cm`
  reproduces the Wave 11C zstd-19/LZMA block codec selection (checked on chr20.fna: 8 blocks
  all LZMA, `blocks_comp` 14,309,094 B; archive 14,324,590 B on the final build).
- **Block-level measurements (28 DNA blocks 0–27 of the 16-member archive, raw 235,054,547 B,
  ACGT 234,089,323 bases):** LZMA 53,490,329 B → DNA-CM 50,827,639 B, saving 2,662,690 B
  (−4.9779%), 1.828031 → 1.737034 bits/base; all 28 prototype/C-harness roundtrips SHA-256
  identical. Block 28 (mixed FASTA tail + BAM container, 52% ACGT, NULs) and block 55 (1.4%
  ACGT) are skipped and stay zstd. 3-member FASTA archive (`chr20.fna`, `demo.fasta`,
  `tb_nc000962.3.fasta`): 51,878,949 B, 29 blocks all codec 3, `blocks_comp` 51,822,770 B
  (raw 239,357,975 B), verify OK 3/3 (`--threads 12`, 53.6 s), extract `demo.fasta`
  (238,627,688 B) 37.75 s / 1,465,483,264 B RSS at `--threads 12` and 112.66 s / 389,038,080 B
  RSS at `--threads 1`. Full 16-member archive, verify, extract and gates are in
  `docs/BENCHMARKS.md` and `docs/EXPERIMENTS.md` Wave 12A.

## 34. Wave 11+12 H2i final verification (2027-01-01, `6d85ab1`, `999bfd1d…`)

Full verification of the Wave 11+12 tree on main `6d85ab1` (Wave 12A ONTC DNA-CM block codec
on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8` / Wave 10 H2h
`3ecd996`; Blood v0.0.28). `build/ontzip` **11,666,019 B** sha256
`999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`; `build/ontzip-linux`
**12,048,096 B** sha256 `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`;
`blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at
`src/cram/cram.blood:113`), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy
conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), Python **46/46**,
`make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a`
14,992,040 B `6c2ec5b6…`, `include/libontzip.h` 12,370 B `b4d57643…`), `make linux` ok. No
product code changed in H2i (verification pass only: docs, conformance/legacy fixtures,
red-team harness probes/results, Linux workflow pin).

- **Full conformance matrix** fresh on `999bfd1d…`: Full conformance matrix fresh on `999bfd1d…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T05:44:21Z–07:36:30Z, merged 07:36:57Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped (explicit `--experiment` selection of the 70 runnable experiments; the 31 non-runnable discovery entries H2h listed as skipped are not part of this run), **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=999bfd1d…`; all 129 H2h entries present with identical decoded SHA-256 and only the 9 VCF4 size changes (3 experiments × GIAB/SUP/Tier1) plus 6 added `integrated-cli-bam2-1t`/`integrated-cli-bam2-ref-1t` entries (3 bam corpora each; +102 edge checks, +6 extra checks); see `docs/conformance/README.md` and `docs/conformance/results.json`.
- **Red-team suites** fresh on `999bfd1d…` (2027-01-01T06:10:13Z–06:26:18Z, 965 s;
  `serious_total=0`): corrupt 16/16 codecs / **28,616 cases** (28,566 `clean_fail`, 50
  `accepted_invalid` bam2), fuzz 21/21 targets / **1,856 cases** (1,280 file: 808
  `accepted_invalid` / 472 `clean_fail`; 576 payload `clean_fail`), stream 22/22,
  cross_version 47/47 (21 legacy), platform **38/38** (35 previous + new `ontc_dna_cm`,
  `vcf4_side_streams`, `ontc_bam_range`), audit **46 probes**, 43 ok / 3 info / 0 defects
  (43 previous + new `help_no_dna_cm`, `dna_cm_opt_out`, `corpus_range_overflow`); see
  `docs/REDTEAM_WAVE4.md` §13.14.
- **Combined 16-member ONTC archive on the final tree** (`experiments/ontc-v3/manifest.tsv`,
  `corpus create ... --threads 12` on `999bfd1d…`): **1,583,848,593 B** sha256
  `90715720e24c6bc036662fd60197c5bf6e7963d46b719add320da00a62ef4444` (16 members, 3 refs,
  174,194 chunks, 212 blocks: **153 raw, 31 zstd, 0 LZMA, 28 DNA-CM**; `unique` 1,772,234,106 B,
  `dup_saved` 64,764,439 B, `blocks_raw` 1,772,234,106 B, `blocks_comp` 1,583,315,462 B,
  metadata raw 1,957,271 / comp 533,035 B). Create: **1,393.82 s real / 4,313.63 s user /
  17.50 s sys, max RSS 4,540,497,920 B** (load 5.52→15.62). Delta vs Wave 12A archive
  1,585,502,696 B `19d4e285…` = **−1,654,103 B (−0.1043%)** (VCF4 member content −1,647,269 B:
  GIAB −1,957, SUP −971,485, Tier1 −673,827; metadata raw −815 / comp −399 B; block
  composition change from re-chunked VCF4 content −6,435 B: one block moved raw→zstd). Delta vs
  Wave 11B baseline 1,588,552,216 B `41e44ef4…` = **−4,703,623 B (−0.2961%)**.
  `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **2,362.71 s real / 5,452.64 s user / 14.91 s sys, max RSS 2,366,062,592 B** (06:07:41Z→06:47:04Z, load 15.62→26.92).
  Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 41.08 s real / 132.69 user / 0.75 sys / 1,463,517,184 B RSS at `--threads 12` (load 21.79→22.59) and 113.41 s / 113.08 / 0.25 / 394,100,736 B at `--threads 1` (load 22.59→11.15); `chr20.fna` (65,518,244 B) 11.31 s / 35.36 / 0.48 / 1,466,499,072 B at 12T (load 11.15→11.70) and 29.57 s / 29.43 / 0.09 / 393,428,992 B at 1T (load 11.70→10.78); SHA-256 `50c15bd3…` / `0ff3eab7…` = source.
  Routed VCF/BED range reads (12 cases, load 10-24): all 12 byte-exact vs the original source file slice (4×64 KiB main ranges + 0+100 + 50,000,000+131072 + tail clamps 868 / 38,211 / 48,955 B + empty range 0 B `e3b0c442…` + 0+100); 0.17-1.43 s each, max RSS 57.5-346.8 MB. Full extracts streamed to SHA-256 for all 4 routed members match the source (`giab_hg001_happy.vcf.gz` 11.22 s / 359.6 MB RSS, `hg002_sup_wf_sv.vcf.gz` 4.53 s / 816.9 MB, `hg002_sv_tier1_v0.6.vcf.gz` 5.16 s / 305.9 MB, `chrom_acc_pba15156_pileup_A0.bed.gz` 8.96 s / 355.6 MB at `--threads 12`, load 6.75→7.58); full extracts of the 3 BAM members streamed to SHA-256 = source (`demo.bam` 271.30 s / 430.96 user / 1,257,865,216 B RSS, `demo_normal.bam` 233.47 s / 418.88 / 714,129,408 B, `demo_tumor.bam` 329.74 s / 623.29 / 918,110,208 B at `--threads 12`, load 7.58→2.39). BAM partial ranges (Wave 11B path) on the final archive: demo b3 211.76 s / 478.56 user / 770,293,760 B RSS (load 11.27→16.34); normal b0 227.71 s / 760.42 user / 476,299,264 B (load 16.34→15.54); tumor b3 412.72 s / 1,193.81 user / 690,667,520 B (load 15.54→43.91); demo boundary (blocks 0+1) 506.88 s / 752.93 user / 832,028,672 B (load 43.91→37.96); normal boundary 380.99 s / 686.42 user / 775,536,640 B (load 24.87→27.94); tumor boundary 395.94 s / 648.05 user / 1,145,143,296 B (load 27.94→11.09); demo empty 103.44 s / 103.14 user / 679,133,184 B (load 11.09→6.75); demo clamp 102.81 s / 102.56 user / 746,274,816 B (load 6.75→6.75). All 8 outputs byte-identical to the original `corpora/wave2/*.bam` slices (SHA-256 `1017f9a6…`, `941893a3…`, `f76bc4bc…`, `db391fa6…`, `ff5a79ec…`, `210a366a…`, `e3b0c442…`, `41f45e0c…`); bad requests (non-numeric offset/length, negative, missing member, 2^63 with len 0) fail cleanly rc=1-2. Note: the empty/clamp ranges take ~103 s single-thread CPU because `extract_range_ontz_bgzf` materializes the in-memory BAM reference from the ONTC ref member (`demo.fasta` 238 MB / `chr20.fna` 65 MB), which on the final tree are DNA-CM blocks (single-thread DNA-CM decode ~2.4 MB/s: 113.4 s for demo.fasta, 29.6 s for chr20.fna; LZMA in Wave 11B decoded in ~1.7 s). The range slice itself decodes only the overlapping BAM2 blocks; outputs are byte-exact. Wave 11B landing numbers were 86-330 s per range at load 4-26; H2i times are higher because of load 11-44 plus the DNA-CM ref decode.
  Old-reader check on the final archive: Wave 10 H2h `bf2b6537…`, Wave 11A `86315f12…`,
  Wave 12B `4afd26f9…`, and Wave 11B `2d1052a7…` binaries all exit 1 for `corpus info` and
  `corpus verify --threads 12` with `corpus: invalid: bad block table entry` (no crash, no
  partial output).
- **VCF4 on the final build** (`enc --codec vcf --threads 4`, 32 MiB blocks, `/usr/bin/time -l`,
  load 24-32): GIAB happy **20,599,877 B** `de5edef1…` (container sha256 `47738bb6…`; enc
  5.54 s real / 11.46 user / 0.10 sys / 373.5 MB RSS; dec 3.46 s / 9.14 / 0.05 / 186.5 MB);
  HG002 SUP **19,668,485 B** `787c06c9…` (container `26cb077f…`; enc 79.07 s / 72.93 / 0.63 /
  1,431.8 MB; dec 0.62 s / 0.97 / 0.04 / 561.7 MB); Tier1 **9,795,367 B** `acb72e39…`
  (container `486b74d6…`; enc 30.98 s / 34.96 / 0.25 / 731.6 MB; dec 0.55 s / 0.91 / 0.02 /
  269.7 MB). Decoded SHA-256 equals the source raw SHA-256 for all three; sizes match the
  Wave 12B landing numbers exactly.
- **`--no-dna-cm` opt-out on the final build** (`corpus create corpora/wave2/chr20.fna
  chr20_opt.ontc --threads 12 --no-dna-cm`): **14,324,590 B** sha256
  `51045106b8e05fdfb36ebeeb949899fbd3296afcdf9aae08aeb2aa5ae488ddf3`, 8 blocks **all LZMA**
  (0 DNA-CM; `blocks_comp` 14,309,094 B); create 19.44 s real / 98.67 user / 0.46 sys / 1,263.4
  MB RSS; `corpus verify --threads 12` OK 1 member (0.94 s / 1.28 / 0.01 / 79.6 MB); extract
  SHA-256 `0ff3eab7…` equals source. Matches the Wave 11C/12A behavior (DNA-CM is opt-out
  only via `--no-dna-cm`; default selects DNA-CM for DNA/FASTA blocks when smaller).
- **x86-64 Linux runtime** verified on GitHub Actions run **53097702144** (2027-01-01, head
  `dba7c88`, created 06:00:04Z, completed 06:00:22Z): asset sha256 `cc915742…` OK, `file`:
  `ELF 64-bit LSB executable, x86-64, version 1 (SYSV), statically linked, stripped`,
  `selftest` 34/34, `corpus selftest` OK, legacy conformance 50/50 (16 legacy, 34 current),
  9 byte-exact round-trips (`signal-scm3`, `fastq`, `fastq-nn`, `vcf`, `bed`, `pod5`,
  `bam --ref`, `bam2 --ref`, `signal-fst2`); `.github/workflows/linux-verify.yml` pin updated
  to `cc915742…` in `dba7c88` and the `linux-verify-20261230` release asset replaced.
- **Quickstart** (`docs/QUICKSTART.md`) re-run end-to-end on `999bfd1d…`: **67/67 commands pass** (failures=0, 88.5 s; every size and SHA-256 matched the captured outputs; the `info` example now runs on `/tmp/ontz-qs/signal.ontz`; Python 46/46 tests).
- **Observations (not fixed in this verification-only pass):**
  - Pre-existing `corpus range` CLI offset+length u64 overflow trap (`src/corpus/cli.blood:220`;
    reproduced on Wave 10 H2h `bf2b6537…`, Wave 11A `86315f12…`, Wave 11B `2d1052a7…`, Wave
    12B `4afd26f9…`); recorded as audit `info` in `docs/REDTEAM_WAVE4.md` §13.14.
  - Top-level `--help` (`src/io.blood` `print_usage`) omits `--no-dna-cm` and `--no-lzma`;
    the `corpus` subcommand usage lists both and docs/USAGE.md + docs/PLATFORM.md document
    them (audit `info`).
  - `docs/RELEASE_NOTES_v1.0.1.md` describes this H2i-verified v1.0.1 candidate (`main`
    `8e58609`, covering Wave 10A–10D, Wave 11A/11B/11C/11D and Wave 12A/12B); the consolidated
    v1.0.1 history is in `CHANGELOG.md`. The v1.0.1 tag and GitHub release are created by the
    Captain after the owner's go-ahead.

## 35. Wave 13A fixes for the Wave 11+12 H2i observations (2027-01-01, `b87af1e` / `8e58609`, `e426ce81…`)

Wave 13A on base `origin/main` `b87af1e` (Wave 13C v1.0.1 release notes/changelog on the
Wave 11+12 H2i-verified `8e58609`, which is the same product tree as Wave 12A ONTC DNA-CM
block codec / Wave 11B / Wave 12B / Wave 11C / Wave 11A / Wave 11D / Wave 10 H2h; Blood
v0.0.28) fixes the three H2i observations: the `corpus range` CLI offset+length u64
overflow trap, the top-level `--help` omission of `--no-lzma`/`--no-dna-cm`, and BAM/BAM2
ONTC range reference-materialization cost. `build/ontzip` **11,666,019 B** sha256
`e426ce814cfb318d52eb2e99bc10bbd2cd9a728a9b589c718da71a709dc97782`; `build/ontzip-linux`
**12,051,488 B** static x86-64 ELF sha256
`ddc42d69f30072822ba1d44fe69a5e875a2df92928ba33aed8bf470985cdc036`; `blood check` ok,
`blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at
`src/cram/cram.blood:113`), `blood test --timeout 120` **314/314** (312 previous + 2 new),
`selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for
`e426ce81…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B
`d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`, `include/libontzip.h` 12,370 B
`b4d57643…`; lib hashes unchanged from H2i), `make linux` ok.

- **`corpus range` CLI overflow guard (`src/corpus/cli.blood`).** The range branch now parses
  positional arguments plus optional `--threads N` (default 4; unknown `-` options fail
  `UsageError`), rejects `len > std.u64.MAX - start` with
  `ontzip.io.UsageError { msg: "range overflow: offset + length exceeds u64" }` before
  computing `end = start + len`, and calls `ontzip.corpus.extract.extract_range_t(..., threads)`.
  `corpus range <arc> <member> 1 18446744073709551615 -` now exits 2 with
  `corpus: range overflow: offset + length exceeds u64`, no trap and no output; offset `0`
  with length `18446744073709551615` still succeeds (clamped at `raw_size`, returns the member).
- **Top-level `--help` (`src/io.blood`).** `print_usage` now prints the full `corpus create`
  line ending `[--threads N] [--no-lzma] [--no-dna-cm]` and the `corpus range` line ending
  `[--threads N]` (the `corpus` subcommand usage already listed both flags).
- **BAM/BAM2 ONTC range reference efficiency (`src/corpus/extract.blood`).**
  - *Empty and zero-raw ranges:* `extract_range_ontz_bgzf` validates the ONTZ container first
    (`Reader.open_refs(cont_path, empty_refs())`, codec/entries/`total_raw` checks) and only
    builds the reference when `raw_hi > raw_lo && m.ref_name.len() > 0`. Empty ranges
    (`start == end`) and tail clamps whose only overlapping BGZF block has `raw_len == 0`
    (EOF block, `raw_hi == raw_lo`) skip reference decode and emit the rebuilt BGZF slice
    directly; crafted container errors still fail cleanly because container validation runs
    first.
  - *Parallel in-memory reference decode:* `append_ref_bases` builds flat block-span arrays
    (`RefChunkSpan` per chunk slice, grouped by block) and decodes blocks in windows of
    `clamp(threads, 1, 4)` with `std.tasks.par_map` (`decode_block_payload`), then validates
    each span (`from <= to`, `to <= chunk_raw_len`, `in_block + chunk_raw_len <= raw.len()`,
    v1 chunk CRC32C) and copies uppercased non-whitespace bases; `threads <= 1` keeps the
    sequential low-memory path. `build_bam_ref_memory` passes `threads`; `extract_range_t`
    accepts `threads` (wrapper `extract_range` keeps default 4); `corpus range ... [--threads N]`
    defaults to 4 and rejects unknown options cleanly. The BAM2 container decode itself still
    uses its existing 4-thread default (`Reader.threads == 0` → 4).
  - *Full reference order:* `build_bam_ref_memory` and `materialize_ref` now select all
    reference contigs in reference order for `bam`/`bam2` members (CRAM/other codecs keep
    `needed_contigs` matching). This fixes a latent mismatch when a BAM header names only a
    subset of reference contigs (`tests/fixtures/cram/sample_chr2.bam` @SQ chr2 only against
    two-contig `ref.fa`): previously the BAM2 `ref_hash` over the full reference rejected the
    partial `BamRef` with `bam2 container decode failed`; full extract and range now match
    byte-exact.
- **Per-contig FASTA block selection (evaluated, not landed).** Selecting only reference
  contigs needed by a range would cut the in-memory reference build for single-contig ranges
  (e.g. demo b3 touches chr20 only; demo.fasta holds chr6+chr20+chrM, 170,805,979 +
  64,444,167 + 16,569 B). It is blocked by the BAM2 reference binding: block headers store
  `ref_hash = XXH64(concatenated uppercase ref) mixed with each contig length in order`
  (`src/bam/ref.blood` `ref_hash`; computed at encode in `src/ffi/bamz2.c`), the decoder
  rejects any `ref->hash != ref_hash` (`src/ffi/bamz2.c`, legacy v2/v3 copies), and `ref_map`
  indexes the full reference contig order. A partial reference would have to forge the
  container's stored `ref_hash` and remap `ref_map`, weakening the hash binding and breaking
  container-level decode of blocks whose records touch other contigs; the estimated gain was
  modest (~12% on demo b3) versus the full-ref parallel build landed here. Kept out of scope.
- **Measurements (4-member ONTC archive `small.ontc`, 122,688,585 B sha256
  `8fc6ec0375b1a7055b08013048dbd2628dbe03378bc0efb0fcf1a204473b0fab`,
  created on baseline `999bfd1d…` with `--threads 12`: `chr20.fna` ref, `demo.fasta` ref,
  `demo.bam` best→`demo.fasta`, `demo_normal.bam` best→`chr20.fna`; 4 members, 2 refs, 36,292
  chunks, 37 blocks, `blocks_comp` 122,595,504 B; create 262.49 s real / 1,021.07 user / 3.73
  sys, max RSS 4,304,617,472 B).** `/usr/bin/time -l`; every output compared byte-exact to
  the original `corpora/wave2/*.bam` slice (matching SHA-256 in the table):

| case (member, offset, length) | baseline `999bfd1d…` wall / RSS | Wave 13A `e426ce81…` default 4T wall / RSS | Wave 13A `--threads 1` wall / RSS | output bytes / sha256 |
|---|---|---|---|---|
| `demo.bam` empty (45,927,020, 0) | 105.62 s / 804,896,768 B | **0.21 s** / 37,044,224 B | 0.20 s / 37,060,608 B | 0 B `e3b0c442…` |
| `demo.bam` clamp (69,977,129, 100) | 103.79 s / 804,896,768 B | **0.21 s** / 37,076,992 B | 0.20 s / 37,109,760 B | 10 B `41f45e0c…` |
| `demo.bam` b3 (63,035,972, 34,928) | 194.30 s / 804,913,152 B | **76.10 s** / 1,934,835,712 B | 202.72 s / 822,886,400 B (load 10.09→19.18; dev-build `f0d6b073…` 168.57 s / 764,248,064 B at load 10.97→8.36) | 34,928 B `1017f9a6…` |
| `demo_normal.bam` b0 (9,163,065, 32,913) | 144.10 s / 517,750,784 B | **112.38 s** / 1,565,720,576 B | 93.11 s / 503,889,920 B (load 19.18→7.69; dev-build `f0d6b073…` 148.16 s / 457,605,120 B at load 10.97→8.36) | 32,913 B `941893a3…` |

  Load (1/5/15 min averages): baseline empty 9.90→5.94, clamp 5.94→5.57, b3 5.57→14.31,
  normal b0 14.31→10.01; final default empty/clamp 3.72→3.72, b3 3.72→6.08, normal b0
  6.08→26.05 (host load from a sibling thread varied during the run); final `--threads 1`
  empty/clamp 10.09→10.09, b3 10.09→19.18, normal b0 19.18→7.69; earlier dev-build default
  run at load 18.51→13.66 gave empty 0.48 s / 37,044,224 B, clamp 0.27 s / 37,093,376 B, b3
  103.20 s / 1,931,083,776 B, normal b0 110.21 s / 1,566,261,248 B, and dev-build `--threads
  1` at load 10.97→8.36 gave empty 0.27 s / 37,978,112 B, clamp 0.27 s / 38,191,104 B, b3
  168.57 s / 764,248,064 B, normal b0 148.16 s / 457,605,120 B (same source tree; dev binary
  differed only in the embedded output name; all outputs byte-exact). Empty/clamp drop ~500x
  in wall and ~22x in RSS by skipping the reference build; non-empty b3/normal_b0 remain
  dominated by BAM2 container decode (4 threads) and its wall time is load-sensitive under
  the sibling load, while the reference build is parallelized in 4-block windows. `--threads 1`
  keeps RSS at/below baseline (764-823 MB b3, 458-504 MB normal b0) at the cost of sequential
  reference decode.
- **Tests and probes.** `tests/corpus_tests.blood` adds `corpus range cli rejects offset
  plus length overflow` (rc 2 message; offset 0 + max length rc 0) and `corpus ontz bam2
  multi-contig ref subset header and range threads` (subset-header `sample_chr2.bam` full
  extract + 8 ranges × `--threads 1/2`); `tests/platform_tests.blood` asserts the full
  `--help` corpus create/range lines and both flags; new fixture
  `tests/fixtures/cram/sample_chr2.bam` (462 B, sha256 `29dbcc6e…`, @SQ chr2 only; r5/r6 on
  chr2 + unmapped r4). `experiments/redteam-wave4/tools/audit_probe.py`: `help_no_dna_cm`
  checks both flags in top-level `--help`, `corpus` usage and USAGE/PLATFORM docs (status
  `ok` iff all; no longer `info`); `corpus_range_overflow` status `ok` iff `clean_fail`
  (no longer `info`). `experiments/redteam-wave4/tools/platform_test.py` `ontc_bam_range`
  adds the subset-header BAM2 archive (full extract + 18 valid ranges across `--threads
  1/2/4`) and unknown-option bad request: `archives=2 crafted=66 clean_fail=55
  accepted_valid=49 bad_requests=20 bad_clean_fail=20` (was `accepted_valid=31
  bad_requests=19 bad_clean_fail=19`), 0 serious. Full red-team suites fresh on `e426ce81…`
  (2027-01-01T08:30:57Z–08:39:06Z, 489.4 s, `serious_total=0`): corrupt 16/16 / 28,616
  cases (28,566 `clean_fail`, 50 `accepted_invalid` bam2), fuzz 21/21 / 1,856 cases (1,280
  file: 808 `accepted_invalid` / 472 `clean_fail`; 576 payload `clean_fail`), stream 22/22,
  cross_version 47/47 (21 legacy), platform 38/38, audit 46 probes 45 ok / 1 info / 0 defects
  (only `auto_tiny_fastq` info); results refreshed under `experiments/redteam-wave4/results/`
  (see `docs/REDTEAM_WAVE4.md` §13.15).
- **Not re-run in Wave 13A:** the full conformance matrix, the 16-member combined ONTC
  archive create/verify/extract/range checks, and the GitHub Actions x86-64 Linux runtime
  workflow (`make linux` built the static binary locally: `build/ontzip-linux` 12,051,488 B
  `ddc42d69…`, `file` reports static stripped x86-64 ELF). `docs/RELEASE_NOTES_v1.0.1.md` is
  not edited by Wave 13A (Wave 13C `b87af1e` rewrote it for the H2i-verified `8e58609` build);
  `docs/conformance/legacy_fixtures.{json,md}` refreshed for `e426ce81…`.

## 36. Wave 14B — BAMZ v6 6 MiB default block size + SME batch worker policy (2027-01-01)

Base `origin/main` `3e25cad` (Wave 14A FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e`
on Wave 13C `b87af1e` on H2i-verified `8e58609`; Blood v0.0.28). No ONTZ container, payload magic/version, B4 framing, model, codec ID, or
decoder acceptance rule changes.

- **Default block size (`src/bam/v2.blood`, `src/platform/api.blood`, `src/io.blood`,
  `src/platform/bench_stream.blood`, `src/corpus/archive.blood`).** BAMZ v6 (`--codec bam2`)
  now defaults to **6 MiB** (`DEFAULT_BAM2_BLOCK = 6_291_456`) instead of the historical
  32 MiB effective default. `effective_block_size(requested, explicit)` honors an explicit
  `--block-size` verbatim and returns the 6 MiB default only for the unset generic 8 MiB
  request; `bam2_explicit` in `encode_file` is true when `opts.block_size != 0` or a profile is
  selected, so `--profile max`/`archive` keep their explicit 32 MiB plan. `cmd_enc` passes
  `opts.block_size = 0` when `--block-size` is unset (an explicit `--block-size 8M` stays
  8 MiB). `bench_stream` and the encode report use the effective BAMZ v6 size. ONTC BAM2
  members follow the 6 MiB default unless the manifest sets `--codec-block-size`. BAMZ v1
  (`--codec bam`), VCF4, BEDZ, and all other codec defaults are unchanged; `--block-size 32M`
  reproduces the historical BAMZ v6 container bytes exactly (`demo_tumor.bam` 91,470,017 B
  sha256 `edb4dbbc…`).
- **SME batch worker policy (`src/ffi/bamz2.c`).** The SME batch decode path now uses
  `nw = clamp(ceil(nblocks / 16), 2, nt)` workers instead of `nt` for >16 blocks / 2 for ≤16
  blocks. Each worker runs one 16-lane SMOPA pass per step; filling batches with
  `ceil(nblocks/16)` workers avoids sparse extra workers multiplying SMOPA work. Decoded
  bytes are identical for any worker count; non-SME (x86-64) decode is unchanged.
- **Compatibility.** The ONTZ file header's `block_size` is per-container (validated
  1024..67,108,864; block raw-length bound `block_size + 4 MiB` for record-aligned blocks is
  unchanged). Old readers including `999bfd1d…` decode the new 6 MiB containers byte-exactly
  (tumor 12M 4T (188.54 s, decoded SHA match); tumor 6M 4T (140.95 s, decoded SHA match); tumor 6M 12T (172.81 s, decoded SHA match); tumor 4M 12T (140.00 s, decoded SHA match); normal 6M 12T (142.66 s, decoded SHA match); demo 6M 12T (123.06 s, decoded SHA match); plus the new default `sample.bam2.ontz` (`4af67696…`, 6,291,456 header) -> raw sample BAM `606ca21c…`.); the new reader decodes the historical 32 MiB containers byte-exactly
  (tumor 32M 4T 338.38 s / 12T 321.91 s; normal 32M 4T 210.15 s / 12T 211.42 s; demo 32M 4T 188.88 s / 12T 166.41 s — all decoded SHA-256 values match the raw BAMs; plus new binary decodes old `sample32.bam2.ontz` (`e1cd24d3…`) and legacy BAMZ v2–v5 fixtures (legacy conformance 50/50).); `--block-size 32M` on the new build reproduces the old 32 MiB
  container bytes; legacy conformance **50/50** (16 legacy, 34 current).
- **Measurements.** Tumor 6 MiB default: 91,593,234 B (+123,217 B / +0.1347%), 4T decode 164.81 s (2.318 MB/s) vs 338.38 s at 32 MiB (2.05× wall; 3.758 T vs 4.956 T instructions, 1.786 T vs 2.087 T cycles), 12T 135.07 s vs 321.91 s (2.38× wall); normal 41,653,647 B (+89,867 B / +0.2162%), 4T/12T decode 85.89/86.08 s vs 210.15/211.42 s (2.45× wall, 1.672 T vs 2.947 T instructions); demo 30,208,111 B (+81,585 B / +0.2708%), 4T/12T decode 68.39/68.32 s vs 188.88/166.41 s (2.44–2.76× wall, 1.220 T vs 2.319 T instructions). Worker policy: 12T 6M tumor 135.07 s vs old 172.81 s (1.28× wall, 3.19× less user, 1.38× fewer instructions, 3.36× fewer cycles), normal 86.08 vs 142.66 s (1.66×), demo 68.32 vs 123.06 s (1.80×); tumor 12M 12T old 283.58 s / 3,124.38 user avoided. Full tables in `docs/BENCHMARKS.md`,
  `docs/EXPERIMENTS.md` Wave 14B, and `docs/RESULTS.md`.
- **ONTC archive delta.** 16-member archive **1,584,145,154 B** sha256 `d3d94ace…` (16 members, 3 refs, 174,436 chunks, 212 blocks; metadata raw 1,958,481 / comp 533,500 B), create **821.18 s real / 3,404.49 user / 24.11 sys / 4,720,197,632 B RSS**; delta vs H2i 1,583,848,593 B `90715720…` = **+296,561 B (+0.0187%)** (BAM2 members +294,669 B, zymo FQZ10 +1,427 B compressed, metadata +465 B). Old reader `999bfd1d…` `corpus info` rc=0 and `corpus extract demo.bam` output 69,977,139 B `c48afe5d…` = source (224.93 s / 1,447.44 user / 4.49 sys / 1,258,668,032 B RSS at 12T). Full `corpus verify` not re-run.
- **Tests.** `tests/bam_tests.blood` adds "bamz v6 default block size and explicit override"
  (default header 6,291,456 B; 1T/4T byte-identical default container; explicit `--block-size
  8M` header 8,388,608 B and bytes differ from default; explicit `1024` multi-block roundtrip
  with payload version 6; `--profile max` header 33,554,432 B; `effective_block_size` unit
  checks). `python/ontzip/_report.py` lib report `block_size` for `bam2` updated to 6,291,456.
- **Gates.** `blood check` ok; `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`); `blood test --timeout 120` **317/317** (314 base + 2 Wave 14A + the new BAMZ v6 default test); `blood build -o build/ontzip` -> `build/ontzip` **11,699,123 B** sha256 `846289b729788c7bd3bd551674852a62136b9c55204fed88bad6128104c350a6`; `./build/ontzip selftest` **34/34**; legacy conformance **50/50** (16 legacy, 34 current; refreshed `docs/conformance/legacy_fixtures.{json,md}` for `846289b7…`); `make lib-test` **13/13** (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`; `include/libontzip.h` 12,370 B `b4d57643…` unchanged); Python **46/46**; `make linux` ok (`build/ontzip-linux` **12,054,816 B** static x86-64 ELF sha256 `3b53e1e7…`). Final build `846289b7…` reproduces the measured BAMZ v6 default container bytes (2-block slice sha `8fb8629d…`; ONTC member content bytes match 91,593,234 / 41,653,647 / 30,208,111 B).
- **Superseded by the Wave 13+14 H2j final verification:** the full conformance matrix and
  red-team suites were re-run on the final `846289b7…` build (see the Current build block
  above, `docs/RESULTS.md` and `docs/REDTEAM_WAVE4.md` §13.16); `docs/conformance/results.json`
  and `leaderboard.md` now hold the H2j matrix with the 6 MiB BAMZ v6 and T=128 FQZ10
  defaults. `docs/RELEASE_NOTES_v1.0.1.md` is not edited.


## Wave 15A integration notes (FQZ9 v3 reference-relative fastq-nn)

- **Format/registry:** FQZ9 archive version 3 (`NN_VERSION_V3 = 3`) extends the FQZ9 magic with
  an opt-in reference-relative sequence section (B10 range coder ported to
  `src/ffi/fqz_ref.c` + `src/ffi/fqz_ref_rc.h`, `ok_order = 12`) and FRF1 metadata (reference
  FASTA SHA-256 + contig table). `platform/registry.blood` codec 12 is format_version 3 with a
  new `MagicDef` `FQZ9` v3 (`sequential`); v2 remains the first `FQZ9` entry so
  `random_access_class(CODEC_FASTQ_NN, "FQZ9") == "record"` is unchanged; `info` reports
  `ver=3 access=sequential` for v3 blocks. v1/v2 encode paths and bytes are untouched
  (old/new binaries both emit gm FQZ10 `76,418,655 B` sha256 `829aac1a…`).
- **C FFI:** `fqz_ref_prepare_ref` (FASTA scanner + `.fai` loader/validator + full-file SHA-256
  + FRF1 builder), `fqz_ref_enc_seq` (single-pass reference load/hash + FRF1 builder + PAF
  `cs:Z:` parser + reference-verified B10 sequence encoder), `fqz_ref_dec_seq` (reference
  window `pread` + B10 decoder), `fqz_ref_last_need` (capacity retry); exposed through
  `ontzip.bam.zstd.ZstdC` wrappers (`fqz_ref_prepare_ref`, `fqz_ref_enc_seq`,
  `fqz_ref_dec_seq`, `fqz_ref_last_need`). `fqz_ref_enc_seq` takes `ref_path`/`fai_path` and
  the PAF path, writes FRF1 metadata to the caller buffer, and verifies every match run and
  mismatch reference base against the actual reference (using a `pread` reference window):
  stale/false `cs:Z:` match runs, `cs` reference bases that disagree with the reference, and
  malformed `*xy` mismatches with identical bases (`*AA`/`*aa`, which have no valid
  `mm_model[rb]` symbol) are rejected as `FR_ERR_PAF` before encoding, so an accepted archive
  decodes to the exact input and never hangs in the range coder. `fm_enc`/`rc_enc_freq` also
  guard zero-frequency/out-of-range symbols defensively. Error codes map to
  `fastq-nn reference …` `CodecError.Invalid` reasons (open/PAF/non-ACGT/contig table/SHA-256/
  decode/FASTA/FAI).
- **Codec (`src/fastq/nn_codec.blood`):** `encode_into_ref` uses the FQZ10 quality coder/model
  and FQZ5 tokenized headers with a zstd-19 raw-header fallback (flag bit 0) for heterogeneous
  headers; its sequence step calls `fqz_ref_enc_seq` once with `ref_path`/`fai_path`/`paf_path`
  (the call writes FRF1 meta and returns the verified sequence section, retrying caller
  buffers via `fqz_ref_last_need` on `FR_ERR_CAP`); `decode_into_ref` dispatches v1/v2
  unchanged and v3 with reference verification;
  `decode_container_ref` and `archive_raw_len` accept v3; `parse_ref_meta` exposes the FRF1
  contig table. v3 requires strict uppercase ACGT reads and `+` plus lines; decode without
  `--ref` fails `invalid: fastq-nn reference required`.
- **CLI/API plumbing:** `enc --paf <reads.paf>` (new `EncConfig.paf`/`EncodeOptions.paf` and
  `parse_enc_args`/`validate_plan` rules: `--paf` requires `--codec fastq-nn` and `--ref`;
  `--ref` with fastq-nn requires `--paf`; `--ref --paf` rejects `--random-access`/
  `--chunk-bases`); `encode_nn_stream` selects `encode_into_ref` when `ref != ""`;
  `dispatch_decode` routes ONTZ codec 12 to `decode_stream_nn_prefixed(..., ref_path)` so
  `--ref` is passed as a FASTA path instead of loading the 3 GB reference as an FQZR
  `Reference`; `verify_file`, `info --deep`, `index` (`load_refs` returns the path for codec 12;
  `nn_build_index`/`nn_decode_chunk_for_record`/`nn_read_range` use `decode_into_ref`) and
  `lib/capi.blood` `ontzip_decode_buffer` (ref path for FQZ9 containers) all support v3.
  `ontzip_encode_file`/`ontzip_encode_buffer` cannot emit v3 (no PAF parameter in the C ABI).
- **Measured (GRCh38 no-alt `.fna` 3,144,230,986 B sha256 `9cce8b92…`, 195 contigs; minimap2
  2.31-r1302 `-x map-ont -t 4 -c --cs=short --secondary=no`; gm PAF 18,664,860 B, 116.35 s /
  9,149,808,640 B RSS; hg002 PAF 2,310,034 B, 34.71 s / 11,198,660,608 B RSS):** gm24631
  **54,253,769 B** (7 blocks, 3.5285 b/base, -29.01% vs FQZ10 76,418,655 B; archive sections
  hdr 105,838 / seq 2,865,921 / qual 50,937,707 / model 338,296 / meta 5,478, flags=0 FQZ5
  header mode; seq/qual/model byte-identical to B10 `gm24631.b10`); hg002 **4,146,680 B**
  (1 block, 6.1847 b/base; hdr 7,793 / seq 343,574 / qual 3,451,396 / model 338,296 / meta
  5,478, flags=1 zstd-19 header fallback; seq/qual/model byte-identical to B10 `hg002.b10`).
  Encode/decode gm 31.71 s / 31.88 s (7.78 / 7.74 MB/s raw, 644,513,792 / 652,558,336 B RSS),
  hg002 8.49 s / 8.56 s (1.27 / 1.26 MB/s raw, 211,386,368 / 181,141,504 B RSS); decoded
  SHA-256 `417e1b94…` and `03a16671…` match the sources. Old binary `846289b7…` rejects v3
  cleanly (`CodecError.BadVersion { version: 3 }`, `verify` `fastq-nn: bad_version`, `info
  --deep` `payloads_verified=false`, no output file) and rejects `--ref` with fastq-nn /
  unknown `--paf`.
- **Tests/gates:** `tests/fastq_ref_nn_tests.blood` adds 4 tests (round-trip both header
  modes + `.fai` decode; error/corruption paths; CLI/API/info/verify/index/get-record/
  get-range and option validation; false PAF match/mismatch validation including `*AA`/`*aa`
  and reference-N). Red-team platform probe `fqz9_v3_paf` added. H2k independent
  verification on `55fbf510…` (build
  `55fbf510e275a1bf88653fcc3a290c2bf6b5155476c9e9bb4747475ec9c0ba36`, 11,765,619 B):
  `blood check` ok; `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice);
  `blood test` **321/321** effectively (318 passed + 3 timeouts at `--timeout 120`, 240 s for
  the SME test, host load 30–37; the 3 timeouts — pre-existing Wave 14A `fastq-nn SME batch
  stream path round-trip and cross-decode` at 240 s and two `platform v2 bam2 real
  multi-block random access` tests at 120 s — all pass standalone at higher timeouts: SME
  561 s at load 31–53, bam2 63 s and 24 s; 0 assertion failures); `selftest` 34/34; legacy
  conformance **50/50** (refreshed for `55fbf510…`); Python 46/46; `make lib-test` 13/13
  (`build/libontzip.dylib` 10,285,676 B `981be663…`, `build/libontzip.a` 15,119,360 B
  `4d973b51…`, `include/libontzip.h` 12,370 B `b4d57643…` unchanged); `make linux` ok
  (`build/ontzip-linux` 12,128,800 B `5b7ac610…`). Full conformance matrix and red-team
  suites were re-run on `55fbf510…` in H2k (see `docs/RESULTS.md` Wave 15A H2k and
  `docs/REDTEAM_WAVE4.md` §13.17).

## 37. Wave 15B — ONTC DNA-CM2 block codec (2027-01-02)

Base `27519fc` (Wave 15A FQZ9 v3 reference-relative fastq-nn on Wave 13+14 H2j final verification on `b2fbcf1`; Blood v0.0.28); landed on `main` `1fb261e` (`84b3046` merged onto Wave 15A H2k `161ed44`). Author measurements below were taken on the pre-rebase Wave 15B build `ae025b14…` (codec code unchanged on the combined final build `ff280bc8…`); H2k independently verified the combined final build `ff280bc8…` (gates 322/322, full conformance matrix 70/135, red-team `serious_total=0` with new `ontc_dna_cm2` probe, 16-member archive re-created 1,583,780,097 B `f06553d5…` verify OK 16/16, Linux Actions run 53266818886, QUICKSTART 67/67; see `docs/RESULTS.md` Wave 15B H2k).
Adds ONTC v2 block codec `BLOCK_DNA_CM2 = 4` (`src/ffi/dnacm.c`) for DNA/FASTA candidate
blocks ≥1 MiB (`DNA_CM2_MIN_BLOCK = 1_048_576`), a port of the B4 `cm_dna` context-mixing
model (mask-aware skipping of non-ACGT positions, three logistic mixers, two APM/SSE stages
rate 7 / blend 2, `hbits24` hashed states, 16/24-mer verified match model, embedded
stretch/squash + `DNA2_INV` tables). Codec IDs are append-only (`0` raw, `1` zstd, `2` LZMA,
`3` DNA-CM, `4` DNA-CM2); no ONTC version, header, metadata codec, member kind, outer recipe,
or ONTZ payload magic/version changed.

- **Format and selection (`src/corpus/archive.blood`, `src/corpus/ffi.blood`,
  `package.blood`):** same RLE mask + arithmetic stream framing as codec 3 (u64 LE raw_len, u32
  LE run count, varint gap/len/byte runs, 2 bits per raw byte position); codec 4 selected for
  DNA candidates ≥1 MiB, codec 3 below that; smallest of raw/zstd-19/LZMA/DNA-CM wins;
  `--no-dna-cm` disables both; `open_archive` accepts codec ≤ `BLOCK_DNA_CM2`.
  `corpus_dnacm2_compress`/`corpus_dnacm2_decompress` exported through `package.blood` +
  `src/corpus/ffi.blood`; malformed payloads fail `block dna-cm2 failed` before the CRC32C
  check (`block crc mismatch`).
- **Extraction (`src/corpus/extract.blood`):** `decode_block_payload` decodes codec 4
  (`block dna-cm2 failed`, then CRC32C); `ParChunks` parallel block prefetch is unchanged.
  `DNA2_MAX_INFLIGHT = 2` (pthread mutex/cond) caps concurrent 873 MB model instances at
  ~1.75 GB, bounding writer/extractor peak RSS (measured 1.85 GB at 12T extraction, 3.27 GB
  at 12T create, 1.03 GB single-block extraction).
- **Measurements:** 28 DNA blocks (blocks 0–27) 50,827,639 → 50,462,587 B (−365,052 B,
  −0.7182%; 1.737034 → 1.724558 bits/ACGT; all 28 smaller); byte-identical to B4 `bin/cm_dna`
  on all 28 blocks and KATs. 2-member FASTA archive 50,856,226 → 50,491,347 B (−364,879 B,
  −0.7175%). 16-member archive re-created on the combined final build in H2k: **1,583,780,097 B** sha256 `f06553d5…` (baseline 1,584,145,154 B `d3d94ace…` − 365,057 B = −365,052 B DNA blocks + −5 B metadata comp; 212 blocks: 150 raw, 34 zstd, 28 DNA-CM2; `blocks_comp` 1,583,246,506 B; metadata raw 1,958,481 / comp 533,495 B; create 910.34 s, verify OK 16/16 768.80 s; 184 non-DNA block payloads byte-identical, metadata prefix before block table identical; old 15A binary `55fbf510…` rejects it cleanly; new binary decodes the baseline H2j codec-3 archive byte-exactly). Block-layout trade-off (chr20.fna 8 × 8 MiB 13,434,532 B vs
  1 × 64 MiB 13,289,131 B, −1.0823% but create 25.34 → 140.56 s and range 5.99 → 46.99 s;
  demo.fasta 28 × 8 MiB 50,588,560 B vs 1 × 240 MiB 49,479,221 B, −1,109,339 B
  (−2.1929%), create 102.01 → 413.60 s): default stays 8 MiB per-block codec 4.
- **Compatibility.** Old readers (H2j baseline `846289b7…`) reject codec-4 archives at open
  with `corpus: invalid: bad block table entry` (exit 1, no partial output; checked on
  2-member and single-block archives); new readers decode old codec-3 archives
  byte-exactly (2-member and 16-member) and new codec-4 archives to source SHA-256.
- **Tests.** `tests/corpus_tests.blood` adds "corpus dna-cm2 block codec kat mixed archive and
  corruption" (KATs 1041 B `1f0d8a26…` / 344 B `a240947e…`, malformed FFI payloads,
  NUL/small-cap rejects, 1.6 MB FASTA archive with `block_size = DNA_CM2_MIN_BLOCK` containing
  codec-4 and codec-3 blocks, extract/range/verify, corrupted payload rejection); unknown-codec
  mutations use 5; opt-out checks cover codecs 3 and 4.
- **Gates.** `blood check` ok; `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`); `blood test --timeout 120` **322/322** passed, 0 failed, 0 timeouts, 86 s at host load 2.5–4.9 (322 tests = 317 base + 4 Wave 15A + 1 Wave 15B); `selftest` 34/34; legacy conformance 50/50 (refreshed for `ff280bc8…`); Python 46/46 (3.114 s; 25 skipped); `make lib-test` 13/13 (`build/libontzip.dylib` 10,285,676 B `35453c8a…`, `build/libontzip.a` 15,133,896 B `4d89b63d…`); `make linux` ok (`build/ontzip-linux` 12,141,856 B `ea16cc2b…`). H2k independently re-ran the full gates, full conformance matrix (70 experiments / 135 entries, 0 failures, 0 skipped, 2,011/2,011 edges, 72/72 extra, all container sizes and decoded SHA-256 identical to Wave 15A/H2j), full red-team (`serious_total=0`, platform 41/41 probe results with the new `ontc_dna_cm2` probe, audit 47 ok / 1 info), re-created the 16-member archive, verified x86-64 Linux runtime on GitHub Actions run 53266818886, and re-ran QUICKSTART (67/67 commands, failures=0). Details in `docs/SPEC.md` "ONTC DNA-CM2 block codec (Wave 15B)", `docs/BENCHMARKS.md`, `docs/EXPERIMENTS.md`, `docs/RESULTS.md` Wave 15B H2k and `docs/REDTEAM_WAVE4.md` §13.18.

## Wave 15D integration notes (structured FASTQ headers + structured BLOW5 metadata)

- **FASTQ header codecs (`src/fastq/cons_hdr_codec.blood`, `src/fastq/cons_hdr.blood`,
  `src/fastq/cons_codec.blood`, `src/fastq/codec.blood`, `src/fastq/nn_codec.blood`):** the
  FQZ9/FQZ10 header section flags byte selects all-plus (bit 0), legacy tokenized (bit 1,
  decode-only), structured typed-column (bit 2), or raw-zstd UUID headers (bit 3).
  `encode_hdr_sec` computes structured and tokenized candidates and keeps the smaller (ties
  keep tokenized); structured supports typed columns `COL_CONST`..`COL_RAW` (UUID 122-bit
  pack + version/variant exceptions or raw UUIDs, sequence lengths bitpack/LZMA/zstd,
  INT bitpack/column/seqdelta/ctxdelta, TS epoch-delta, dict RLE/bitpack, raw) and requires
  UUID-headered single-schema records; when structured fails it emits raw-zstd only when
  every header is a lowercase 36-char UUID (optional ` key=value` tokens), otherwise
  `fastq-nn header`. `decode_hdr_sec` validates flags/methods/bounds and reconstructs exact
  header lines/sequence lengths; needs `ontzip.bam.zstd.ZstdC`/`ontzip.signal.scm3.ScmC`
  propagated through `encode_into`/`decode_into_ref`/container glue. FQZ9 v3 mode 0 uses the
  same header section; mode 1 legacy zstd fallback is retained for non-UUID headers.
- **BLOW5 structured metadata (`src/slow5/meta.blood`, `src/slow5/codec.blood`,
  `src/slow5/stream.blood`, `src/platform/index.blood`, `src/platform/registry.blood`):**
  B5Z2/B5Z3 inner version 4 uses `encode_meta_structured`/`decode_meta_structured` (format 1)
  for the meta section; `s5_make_pieces` emits version 4 only when structured is strictly
  smaller than `zstd_best2(12,19)` of `meta_raw` and all mode-0 records match the slow5 binary
  schema (constant read_group, lowercase UUID rid, canonical decimal channel), else version
  2/3 byte-identically. `decode_slow5` accepts versions 2/3/4 for B5Z2/B5Z3; streaming
  `decode_prefixed` accepts 2/4 or 3/4 and `decode_s5_stream_body` decodes structured meta on
  v4; `S5Inner.version` carries 4; `s5_parse_header` accepts 4 for both magics; `s5_read_meta`
  dispatches structured decode on version 4; `platform/registry.blood` adds `B5Z2` v4 and
  `B5Z3` v4 MagicDefs (existing v2/v3 entries unchanged).
- **Measured (build `36f29713…`, 11,931,395 B):** FQZ10 no-ref hg002 4,930,925 B (header
  8,299 B flags 9 raw-zstd; decoded `03a16671…` = source); gm 76,398,740 B (header 85,923 B
  flags 5 structured; decoded `417e1b94…`), zymo 153,543,279 B (header 3,819,032 B; decoded
  `4fb5bda6…`), 16S 269,986,436 B (header 5,628,342 B; decoded `d8ea3349…`), v2 gm 77,919,792 B
  (10 blocks; decoded `417e1b94…`); UHR BLOW5 B5Z2 655,480,870 B (inner v4, 79 blocks, hdr
  1,969 / hdr_comp 1,017, meta_raw 2,372,611 / meta_comp 587,080 vs 867,433 zstd; decoded
  `bce9ba28…` = source), UHR B5Z3 644,623,093 B (inner v4; decoded `bce9ba28…` = source). Old binary
  `846289b7…` rejects new structured FQZ10 headers (`fastq header`) and B5Z v4 containers
  cleanly (`Unknown frame descriptor`, no output; `verify` `inner decode failed`); new reader
  decodes old B5Z2 v2 UHR byte-exact (`7c58537a…` → `bce9ba28…`).
- **Tests/gates:** `tests/slow5_meta_tests.blood` 2/2 (structured meta validation/fallback/
  corruption, B5Z2 v4 container/stream/index, B5Z3 v4 CLI file/stream/info/verify);
  `tests/fastq_cons_tests.blood` + `tests/fastq_ref_nn_tests.blood` 13/13; `blood check` ok;
  `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice); legacy conformance
  **50/50** (refreshed for `36f29713…`); `blood test --timeout 120` **328/328** passed on the
  combined final build (0 failures, 0 skipped, 0 timeouts, 92 s at host load 2.7–5.8; the SME
  batch test passed within 120 s); `selftest` 34/34; Python 46/46; `make lib-test` 13/13;
  `make linux` ok. H2k independent verification on `36f29713…`: full conformance matrix 70
  experiments / 135 entries / 25 corpora, 0 failures, 0 skipped, 2,011/2,011 edges, 72/72
  extra checks, every entry `build_sha256=36f29713…`, all 135 Wave 15B entries present with
  identical decoded SHA-256 and only 12 container sizes reduced — 4 FQZ10 no-ref, 2 UHR BLOW5, 6 fastq-cons 1t/4t from the shared structured header section; other 123 containers byte-identical; full red-team suites
  `serious_total=0` (corrupt 28,616 cases, fuzz 1,856 cases, stream 22/22, cross_version
  47/47, platform 43/43 with new `fqz10_structured` and `blow5_meta_v4` probes, audit 47 ok /
  1 info); H2k full conformance also showed the shared structured header section shrinks
  `fastq-cons` (FQZ5) containers (gm 81,856,090 → 81,837,569 B, 16s 304,824,907 → 304,722,400 B,
  zymo 168,120,059 → 166,825,140 B; decoded SHA-256 unchanged); 16-member archive re-created
  (−666,517 B vs the Wave 15B archive `f06553d5…`, −1,031,574 B vs the H2j archive `d3d94ace…`; verify OK 16/16; plasmid_basecalls routing unchanged `fastq-cons`); Linux Actions run 53282123462; see `docs/RESULTS.md` Wave 15D H2k
  and `docs/REDTEAM_WAVE4.md` §13.19.
