# ONTZ — Oxford Nanopore Genomic Compression Engine (Blood v0.0.28)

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

Earlier verified build (v1.0.1 candidate + Wave 11A fixes on Wave 11D `4fa2cfa` / Wave 10 H2h `3ecd996`, 2027-01-01: Wave 11A fixes four Wave 10 H2h observations — ONTC `corpus range` BGZF recipe validation, `.oidx` v3 container SHA-256 binding, VCF gzip-prefix > `--block-size` guard, `--help` `--threads N`; on Wave 10A libontzip C ABI, Wave 10B `version`/v1.0.1 bump, Wave 10C ONTC parallel block compression + streaming VCF/BED range decode + verify cache/lanes, Wave 10D BAMZ multi-block standalone decode/random access, on Wave 9 H2g `c420996`; Blood v0.0.28): `build/ontzip` 11,549,683 B sha256 `86315f1268ad8a4cce855f4ceef63480299fade1ef091decf5cf83ea9a9fe524`, `build/ontzip-linux` 11,921,184 B sha256 `3d22eaacb901bcd40ffa44335794914f64b95b7794f713b5c84c701b65231377`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` 306/306, `selftest` 34/34, legacy conformance 50/50 (16 legacy, 34 current; refreshed for `86315f12…`), `make lib` / `make lib-test` ok (15 exported symbols, 13 ctypes tests; `build/libontzip.dylib` 10,202,860 B `8f0f8df3…`, `build/libontzip.a` 14,876,048 B `4affc7da…`), Python 46/46, `make linux` ok; red-team suites fresh on `86315f12…` (serious_total=0; corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 35/35 (`ontc_stream_range` crafted=89 clean_fail=79 accepted_valid=10, `bamz_random_access` bad=12 sidecar=17 sidecar_bind=2), audit 43 probes 42 ok / 1 info / 0 defects). Full conformance matrix, 16-member ONTC archive, and x86-64 Linux runtime verification were not re-run for Wave 11A (Wave 10 H2h results on `bf2b6537…` / `2cfa8746…` remain the reference). The v1.0.1 tag and GitHub release are not created yet (candidate pending tag/release; see [RELEASE_NOTES_v1.0.1.md](RELEASE_NOTES_v1.0.1.md)).

Earlier v1.0.1 candidate build (superseded — Wave 10 H2h final verification on `5b95cba`, 2027-01-01: Wave 10A libontzip C ABI, Wave 10B `version`/v1.0.1 bump, Wave 10C ONTC parallel block compression + streaming VCF/BED range decode + verify cache/lanes, Wave 10D BAMZ multi-block standalone decode/random access, on Wave 9 H2g `c420996`; Blood v0.0.28): `build/ontzip` 11,533,043 B sha256 `bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432`, `build/ontzip-linux` 11,903,328 B sha256 `2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` 304/304, `selftest` 34/34, legacy conformance 50/50 (16 legacy, 34 current; refreshed for `bf2b6537…`), `make lib` / `make lib-test` ok (15 exported symbols, 13 ctypes tests; `build/libontzip.dylib` 10,153,244 B `e7b0b5b7…`, `build/libontzip.a` 14,870,672 B `7218adad…`), Python 29/29, `make linux` ok; full conformance matrix fresh on `bf2b6537…` (68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, 1,909/1,909 edge-case checks, 66/66 extra checks), red-team suites fresh on `bf2b6537…` (serious_total=0; corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 35/35 (33 + `ontc_stream_range` + `bamz_random_access`), audit 41 probes 40 ok / 1 info / 0 defects), 16-member ONTC archive 1,588,552,216 B sha256 `41e44ef4…` (16 members, 3 refs, 174,357 chunks, 212 blocks; create 1975.38 s real / 4561.50 s user / 15.85 s sys, max RSS 2,222,800,896 B at load 17.07→50.77; verify 1833.32 s real / 4395.22 s user / 11.52 s sys, max RSS 2,381,955,072 B, OK 16/16; 12/12 routed VCF/BED range reads byte-identical to full extracts, 0.15–1.50 s, RSS 48–120 MB under load 45–57), x86-64 Linux runtime verified on GitHub Actions run 53068715636 (asset sha256 `2cfa8746…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). The v1.0.1 tag and GitHub release are not created yet (candidate pending tag/release; see [RELEASE_NOTES_v1.0.1.md](RELEASE_NOTES_v1.0.1.md)).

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

Status: final engineering ledger (2026-12-26 14:30 UTC); Wave 2 baselines added 2026-12-26 23:58 UTC;
Wave 2 codec results (BAMZ, SCM2, native POD5, `--ref` FASTQ, FQZ4 v2, neural signal, R4
VCF/Parquet, R5 native VCF + Parquet table mode, R1 joint archive) folded in 2026-12-27 02:05 UTC;
Wave 3 results folded in 2026-12-27 05:55 UTC; Wave 2A VCF2 + BEDZ integration folded in
2026-12-28 00:30 UTC (§4 Wave 2A results, §5 VCF2/BEDZ, §7 W2A rows, §8 Wave 2A verification,
§9 corrections 38–44); Wave 2G1 VCF3 + CRAM v2 + BEDZ v2 integration folded in 2026-12-28
(§4 Wave 2G1 results, §5 VCF3/CRAM v2/BEDZ v2, §7 W2G1 rows, §8 Wave 2G1 verification, §9
corrections 61–67); Wave 2G3 FQZ9 fastq-nn integration folded in 2026-12-28 (§4 Wave 2G3
results, §5 codec 12, §7 W2G3 row, §8 Wave 2G3 verification, §9 corrections 74–78); Wave 2G4
SF v3 signal codec folded in 2026-12-28 (§4 Wave 2G4 results, §5 SF v3, §6 SF v3 rows);
Wave 4B random access for FQZ9/FAST5/SLOW5/BLOW5 folded in 2026-12-28 (§4 Wave 4B results,
§5 FQZ9 v2/FAST5/SLOW5, §7 W4B row, §9 corrections 79–82); Wave 4C peak-RSS results folded in
2026-12-28 (§4 Wave 4C results, §8 Wave 4C verification); Wave 4A compatibility policy folded
in 2026-12-28 (§4 Wave 4A, §7 W4A row, §9 corrections 83–87); Wave 2H2b final-build benchmark
re-run and provenance folded in 2026-12-28 (§6 final-build headline results, §8 final-build verification,
§9 corrections 88–94); Wave 6C VCF4 folded in 2026-12-29 (§4 Wave 6C results, §5 VCF4,
§7 W6C row, §8 Wave 6C verification); Wave 7A ONTC joint FASTQ+BAM recipe folded in 2026-12-30
(§4 Wave 7A results, §5 ONTC `bam-fastq` recipe, §7 W7A row, §8 Wave 7A verification, §9
correction 99); Wave 7C ONTC cross-member CRAM recipe folded in 2026-12-30 (§4 Wave 7C results,
§5 ONTC `cram-recipe` recipe, §6 W7C row, §8 Wave 7C verification, §9 correction 100); Wave 7C
H2e final verification on main `428fc7e` (rebased onto `b9e9c2f` = Wave 8R docs on `6379e87` code) folded in 2026-12-31 (§8
Wave 7C H2e verification). Wave 8 (A FST2, A2 FST2 C decode kernel, B SF streaming RSS, C BAMZ v6, D ONTC v2, E BAM2 fixes, F ONTC metadata OOB bounds), the H2f verification on main `caa61a3` + H2f fix `f201204`, and Wave 9 (A FQZ10 speed, B BAMZ v6 SME decode two-worker batch policy, C competitor baselines, D Python API, E v1.0.0 release readiness) with the H2g final verification on main `c420996` folded in 2026-12-31 (§2 current build, `docs/REDTEAM_WAVE4.md` §13.11, `docs/conformance/`). Every
claim here is reproducible with a command in this repo. Final
leaderboard: [BENCHMARKS.md](BENCHMARKS.md); full experiment record:
[EXPERIMENTS.md](EXPERIMENTS.md); implementation reference: [ARCHITECTURE.md](ARCHITECTURE.md);
CLI reference: [USAGE.md](USAGE.md).

## 1. Mission

Build a standalone, lossless, high-throughput genomic compression suite in **Blood v0.0.28** that
beats Oxford Nanopore's **POD5 (VBZ)** and **zstd** on both compression ratio and decompression
throughput:

- **Signal (raw ONT current, int16 @ 4–5 kHz):** beat POD5/VBZ by >= 20–40% size at >= 500 MB/s
  decode per core (multi-GB/s parallel).
- **FASTQ (basecalled reads):** beat zstd -19 and gzip by >= 30–50% size at >= 300–600 MB/s
  single-thread decode.
- **Container (ONTZ v1):** seekable, checksummed (CRC32C + XXH64), independent 8/16 MiB blocks,
  stdin/stdout streaming with < 64 MB constant RAM on arbitrarily large streams for the
  streaming container path (STORE/delta/signal fast; codec-specific peak RSS is higher, see §4),
  parallel block encode/decode.
- **Portability:** native macOS arm64 build + local `make linux` cross-compile to a static
  `x86_64-unknown-linux-musl` binary via `zig cc` (no Docker). x86-64 Linux runtime is
  verified on GitHub Actions `ubuntu-latest` via `.github/workflows/linux-verify.yml`, which
  runs the prebuilt release binary without installing Blood/Zig or compiling in CI (run
  53068715636, 2027-01-01 on the final v1.0.1 candidate build `2cfa8746…`: asset sha256
  verified, selftest 34/34, corpus selftest OK, legacy conformance 50/50 (16 legacy, 34
  current), 9 byte-exact round-trips; previous run 53027258651 on the v1.0.0 release build
  `4d847616…`).

**Outcome (honest accounting).** The original ≥ 20–40% signal and ≥ 30–50% FASTQ size targets are
**not met** on the signal side and are **partly met** on FASTQ. Signal's causal floor is
~6.55–6.62 bits/sample (vs VBZ 6.927); the best signal codec **SF v3** (384×3 model, `--codec
signal-sf --model model_plasmid_v3.sfm --sf-ad-lr-w 1e-6 --sf-ad-group-mode 1`, 8T) reaches
**498,773,529 B = 6.09998 bits/sample = 9.97% below VBZ** (553,997,927 B) = **9.90% below FLAC
1.5.0 `-8`** (553,602,435 B) = **2.53% below SCM3** (511,722,541 B) on `plasmid_556.pod5`;
SF `chrom_128` reaches **226,750,552 B = 6.4155 b/s = 7.37% below VBZ** (244,780,185 B) and
SF `ss_128` reaches **55,669,815 B = 6.4454 b/s = 6.95% below VBZ** (59,830,803 B) on
`signal_subset.ontr`. The fast SCM3 path gives **511,722,541 B = 6.2583 b/s** (plasmid,
-7.63% vs VBZ), **230,175,242 B** (chrom 8M) / **229,329,414 B** (chrom 64M), **449,754,503 B**
(HG002 8M) / **447,939,273 B** (HG002 64M), and **56,092,001 B = 6.4942 b/s** (ONTR 64M).
FASTQ's best codec **FQZ10** (the FQZ9 `--codec fastq-nn` archive with SMix2 sequence coding
and LZMA model compression; Wave 6A) reaches **76,417,107 B = 4.9697 bits/base = 22.70% below
zstd -19 = 10.18% below SPRING = 6.64% below FQZ5** on `gm24631_271.fastq.gz`,
**155,009,073 B = 3.9033 b/b** on zymo (-15.65% vs CoLoRd, -25.29% vs SPRING, -7.80% vs
FQZ5), and **270,169,721 B = 4.2164 b/b** on 16S (-13.04% vs CoLoRd, -22.53% vs SPRING,
-11.37% vs FQZ5). The **Phase 2 FASTQ < 80 MB target
is met** on `gm24631` by FQZ10 (76.42 MB < 80 MB; FQZ9 77.10 MB; FQZ4 v1 (cm) 81,940,062 B was 1.94 MB above,
and the current CLI emits FQZ4 v2 64M 85,626,905 B; FQZ1 8M default 87,700,166 B). The
**Phase 2 signal target** (< 45 MB / < 5.2 bits/sample) is **not reached**: the free-side-info
noise floor is 5.11–5.17 bits/sample (44.2–44.6 MB), paying for the per-dwell sigma bucket
costs 5.4547 bits/sample = 47.11 MB, and the best causal codec is 6.09998 bits/sample
(498.77 MB plasmid; 55.67 MB ONTR). **Phase 3 speed targets** are met by `signal-speed`
(SFSH rANS): 602–704 MB/s 1T decode, 2.64–2.92 GB/s at 8T at 2 MiB blocks (3.46 GB/s devnull
observed under lower load), streaming RSS 51.1–61.1 MB at 8T 2 MiB (all measured streaming
configurations ≤ 64.1 MB / 61.1 MiB). Hardware CRC32C 14.1 GB/s.

## 2. Hardware & environment

- Host: Apple M4 Pro, 12 cores, 24 GB unified RAM, macOS arm64.
- Blood: `v0.0.28` at `~/.blood/bin/blood` (`export PATH="$HOME/.blood/bin:$PATH"`).
- Zig: `0.17.1` at `~/.local/bin/zig` (for `make linux`).
- Python analysis venv: `~/.local/ontzip-venv/bin/python` (pod5 0.3.49, numpy, zstandard).
- Project root: `~/ontzip` (git repo, author Timmy6942025 only).
- **Current build (Wave 11+12 H2i final verification on `main` `8e58609`, build base `6d85ab1` = Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8` / Wave 10 H2h `3ecd996`, 2027-01-01, Blood v0.0.28):** `build/ontzip` **11,666,019 B** sha256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`, `build/ontzip-linux` **12,048,096 B** static x86-64 ELF sha256 `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`), `make linux` ok. Full conformance matrix fresh on `999bfd1d…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T05:44:21Z–07:36:30Z, merged 07:36:57Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped (explicit `--experiment` selection of the 70 runnable experiments; the 31 non-runnable discovery entries H2h listed as skipped are not part of this run), **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=999bfd1d…`; all 129 H2h entries present with identical decoded SHA-256 and only the 9 VCF4 size changes (3 experiments × GIAB/SUP/Tier1) plus 6 added `integrated-cli-bam2-1t`/`integrated-cli-bam2-ref-1t` entries (3 bam corpora each; +102 edge checks, +6 extra checks); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `999bfd1d…` (2027-01-01T06:10:13Z–06:26:18Z, 965 s; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 38/38 (35 previous + new `ontc_dna_cm`, `vcf4_side_streams`, `ontc_bam_range`), audit 46 probes 43 ok / 3 info / 0 defects (2 new observations: top-level `--help` omits `--no-dna-cm`/`--no-lzma`; pre-existing `corpus range` offset+length u64 overflow trap at `src/corpus/cli.blood:220`, not fixed; see `docs/REDTEAM_WAVE4.md` §13.14). Combined 16-member ONTC archive on the final tree **1,583,848,593 B** sha256 `90715720e24c6bc036662fd60197c5bf6e7963d46b719add320da00a62ef4444` (16 members, 3 refs, 174,194 chunks, 212 blocks: 153 raw, 31 zstd, 0 LZMA, 28 DNA-CM; create 1,393.82 s real / 4,313.63 user / 17.50 sys, max RSS 4,540,497,920 B; delta vs Wave 12A archive 1,585,502,696 B `19d4e285…` = −1,654,103 B; vs Wave 11B baseline 1,588,552,216 B `41e44ef4…` = −4,703,623 B). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **2,362.71 s real / 5,452.64 s user / 14.91 s sys, max RSS 2,366,062,592 B** (06:07:41Z→06:47:04Z, load 15.62→26.92). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 41.08 s real / 132.69 user / 0.75 sys / 1,463,517,184 B RSS at `--threads 12` (load 21.79→22.59) and 113.41 s / 113.08 / 0.25 / 394,100,736 B at `--threads 1` (load 22.59→11.15); `chr20.fna` (65,518,244 B) 11.31 s / 35.36 / 0.48 / 1,466,499,072 B at 12T (load 11.15→11.70) and 29.57 s / 29.43 / 0.09 / 393,428,992 B at 1T (load 11.70→10.78); SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12 cases, load 10-24): all 12 byte-exact vs the original source file slice (4×64 KiB main ranges + 0+100 + 50,000,000+131072 + tail clamps 868 / 38,211 / 48,955 B + empty range 0 B `e3b0c442…` + 0+100); 0.17-1.43 s each, max RSS 57.5-346.8 MB. Full extracts streamed to SHA-256 for all 4 routed members match the source (`giab_hg001_happy.vcf.gz` 11.22 s / 359.6 MB RSS, `hg002_sup_wf_sv.vcf.gz` 4.53 s / 816.9 MB, `hg002_sv_tier1_v0.6.vcf.gz` 5.16 s / 305.9 MB, `chrom_acc_pba15156_pileup_A0.bed.gz` 8.96 s / 355.6 MB at `--threads 12`, load 6.75→7.58); full extracts of the 3 BAM members streamed to SHA-256 = source (`demo.bam` 271.30 s / 430.96 user / 1,257,865,216 B RSS, `demo_normal.bam` 233.47 s / 418.88 / 714,129,408 B, `demo_tumor.bam` 329.74 s / 623.29 / 918,110,208 B at `--threads 12`, load 7.58→2.39). BAM partial ranges (Wave 11B path) on the final archive: demo b3 211.76 s / 478.56 user / 770,293,760 B RSS (load 11.27→16.34); normal b0 227.71 s / 760.42 user / 476,299,264 B (load 16.34→15.54); tumor b3 412.72 s / 1,193.81 user / 690,667,520 B (load 15.54→43.91); demo boundary (blocks 0+1) 506.88 s / 752.93 user / 832,028,672 B (load 43.91→37.96); normal boundary 380.99 s / 686.42 user / 775,536,640 B (load 24.87→27.94); tumor boundary 395.94 s / 648.05 user / 1,145,143,296 B (load 27.94→11.09); demo empty 103.44 s / 103.14 user / 679,133,184 B (load 11.09→6.75); demo clamp 102.81 s / 102.56 user / 746,274,816 B (load 6.75→6.75). All 8 outputs byte-identical to the original `corpora/wave2/*.bam` slices (SHA-256 `1017f9a6…`, `941893a3…`, `f76bc4bc…`, `db391fa6…`, `ff5a79ec…`, `210a366a…`, `e3b0c442…`, `41f45e0c…`); bad requests (non-numeric offset/length, negative, missing member, 2^63 with len 0) fail cleanly rc=1-2. Note: the empty/clamp ranges take ~103 s single-thread CPU because `extract_range_ontz_bgzf` materializes the in-memory BAM reference from the ONTC ref member (`demo.fasta` 238 MB / `chr20.fna` 65 MB), which on the final tree are DNA-CM blocks (single-thread DNA-CM decode ~2.4 MB/s: 113.4 s for demo.fasta, 29.6 s for chr20.fna; LZMA in Wave 11B decoded in ~1.7 s). The range slice itself decodes only the overlapping BAM2 blocks; outputs are byte-exact. Wave 11B landing numbers were 86-330 s per range at load 4-26; H2i times are higher because of load 11-44 plus the DNA-CM ref decode. Old readers `bf2b6537…` / `86315f12…` / `4afd26f9…` / `2d1052a7…` reject the archive cleanly (`corpus: invalid: bad block table entry`). VCF4 re-measured on `999bfd1d…`: GIAB **20,599,877 B** (`de5edef1…`), Tier1 **9,795,367 B** (`acb72e39…`), SUP **19,668,485 B** (`787c06c9…`), decoded SHA-256 = source. `--no-dna-cm` chr20.fna archive 14,324,590 B `51045106…` (8 LZMA blocks, 0 DNA-CM; verify OK; extract SHA-256 = source). x86-64 Linux runtime verified on GitHub Actions run 53097702144 (head `dba7c88`, asset sha256 `cc915742…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 commands pass** (failures=0, 88.5 s; every size and SHA-256 matched the captured outputs; the `info` example now runs on `/tmp/ontz-qs/signal.ontz`; Python 46/46 tests). docs/RELEASE_NOTES_v1.0.1.md still describes the v1.0.1 candidate at `3ecd996` (tag/release pending; Wave 11+12 post-candidate changes are summarized in CHANGELOG.md and docs/RESULTS.md).
- **Earlier build (Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8`, 2027-01-01, Blood v0.0.28)**: `build/ontzip` **11,666,019 B** sha256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`, `build/ontzip-linux` **12,048,096 B** static x86-64 ELF sha256 `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`), `make linux` ok. Adds ONTC v2 block codec `BLOCK_DNA_CM = 3` (`src/ffi/dnacm.c`) for DNA/FASTA blocks: blocks 0–27 LZMA 53,490,329 B → DNA-CM 50,827,639 B (−2,662,690 B, −4.9779%), 1.828031 → 1.737034 bits per ACGT base; full 16-member archive measured on `7c402ac` + Wave 12A **1,585,502,696 B** sha256 `19d4e2851d13ccd34d5f6c6b608aca105e5f2a21d8f1ecbe0ac9bc1dc676f009` vs Wave 11B baseline 1,588,552,216 B `41e44ef4…` = **−3,049,520 B (−0.1920%)** (vs Wave 11C 1,588,165,398 B `ad907ab8…` = −2,662,702 B; blocks 154 raw / 30 zstd / 0 LZMA / 28 DNA-CM; create 1,190.17 s real / 4,030.19 s user / 9.59 s sys, max RSS 4,605,132,800 B; verify OK 16/16 1,171.79 s real / 3,343.34 s user / 7.21 s sys, max RSS 3,760,013,312 B; `demo.fasta` extract 35.99 s / 1,470,152,704 B RSS at `--threads 12` and 100.07 s / 393,543,680 B RSS at `--threads 1`, `chr20.fna` 8.19 s / 1,466,548,224 B RSS at 12T and 25.94 s / 393,461,760 B at 1T, SHA-256 = source; old reader `86315f12…` fails cleanly `corpus: invalid: bad block table entry`). Wave 12B VCF4 side-stream and Wave 11B range decode landed concurrently; the combined final-tree archive was not re-created. Full conformance matrix, red-team refresh, and x86-64 Linux runtime verification were not re-run for Wave 12A (Wave 10 H2h / Wave 11A results remain the reference; superseded by the H2i final verification above).

Earlier verified build (v1.0.0 release — Wave 9 H2g on `c420996`, 2026-12-31: Wave 9A FQZ10 C SMix2 kernel + transposed 128/64 split pipeline, Wave 9B BAMZ v6 SME decode two-worker batch policy, Wave 9C competitor baselines docs, Wave 9D Python API package, Wave 9E v1.0.0 release readiness, on Wave 8 H2f `00d814e`; Blood v0.0.28):** `build/ontzip` **11,466,707 B**, sha256 `79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`; `build/ontzip-linux` **11,817,248 B** static x86-64 ELF, sha256 `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **300/300**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `79bc926c…`), `make linux` ok. Full conformance matrix fresh on `79bc926c…` (2026-12-31T19:38:30Z–2026-12-31T20:58:12Z, 5 queues, merged 2026-12-31T21:01:41Z): **68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped**, every entry `build_sha256=79bc926c…`, **1,909/1,909 edge-case checks** and **66/66 extra checks** pass (new `sig-speed2` experiment; all 128 H2f entry sizes/decoded SHAs byte-identical); all red-team suites fresh on `79bc926c…` (2026-12-31T19:40:17Z–19:54:09Z, 832.3 s): **0 serious findings** (corrupt 16 codecs / 28,616 cases: 28,566 clean_fail, 50 accepted_invalid bam2; fuzz 21 targets / 1,856 cases; stream 22/22; cross_version 47/47; platform 33/33 with `bamz6_mm6` and `ontc_cram_recipe` `oob=74`; audit 39 probes, 38 ok / 1 info / 0 defects; `docs/REDTEAM_WAVE4.md` §13.11); x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` run 53027258651 (2026-12-31: asset sha256 verified, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips: signal-scm3, fastq, fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2); Python API 16/16 tests. Key sizes re-reproduced on `79bc926c…`: 16-member ONTC v2 archive **1,588,552,216 B** `41e44ef4…` (174,357 chunks, 212 blocks; create 2182.70 s real / 4159.46 s user / 39.27 s sys, max RSS 2,078,326,784 B); Wave 7A joint archive on the ONTC v2 writer 105,824,256 B `cfb3f536…`; FST2 plasmid_subset 8M 116,636,621 B `d2f3fee0…`, signal_subset 56,578,012 B `d4712f0b…`, plasmid_556 516,167,464 B, chrom_acc_576 231,325,124 B; BAMZ v6 `bam2 --ref` tumor 91,470,017 / normal 41,563,780 / demo 30,126,526 B (decoded raw BAM `a1258890…` / `656f95f8…` / `cdb6ed56…`); FQZ10 76,417,107 B; VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B `8146a4c7…`.
- **Earlier verified build (Wave 8 H2f final verification on `00d814e`, build base main `caa61a3` + H2f fix `f201204` = Wave 8A2 FST2 C
  decode kernel + Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood
  v0.0.28, 2026-12-31):** `build/ontzip` **11,416,851 B**, sha256
  `fd59bc10c94a525dec5eeaaa291aaa54a49bce8cc8bf351cdabd0930ead345fc`; `build/ontzip-linux`
  **11,782,048 B** static x86-64 ELF, sha256
  `095e280108643e3a70650e719a918e4dc78c049b384b5bcc96b9d1894457dc1e`; `blood check` ok, `blood lint` 0 findings
  (1 pre-existing advice), `blood test --timeout 120` **299/299**, `selftest` 34/34, legacy
  conformance **50/50** (16 legacy, 34 current; refreshed for `fd59bc10…`), `make linux` ok.
  Full conformance matrix fresh on `fd59bc10…` (2026-12-31T03:00:07Z–2026-12-31T04:53:35Z, merged 2026-12-31T04:54:11Z): 67 experiments /
  128 entries / 25 corpora, 0 failures, 0 probe failures, 14 skipped, every entry
  `build_sha256=fd59bc10…` (3 new FST2 integrated CLI entries); all red-team suites fresh on
  `fd59bc10…` (2026-12-31T02:42:28Z–2026-12-31T03:06:08Z): 0 serious findings (corrupt 16 codecs / 28,616 cases, 50
  accepted_invalid bam2; fuzz 21 targets / 1,856 cases; stream 22/22; cross_version 47/47;
  platform 33/33 with the new `bamz6_mm6` probe and `ontc_cram_recipe` `oob=74`; audit 39 probes,
  38 ok / 1 info / 0 defects). H2f fix (`f201204`, `src/ffi/bamz2.c`): non-SME hosts load the
  BAMZ v4 decode model for v4 payloads (pre-fix `97b5583b…` failed legacy `bamz4` on x86-64 Linux,
  run 52885828860); x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` run
  52886454198 (2026-12-31: asset sha256 verified, static stripped x86-64 ELF, selftest 34/34,
  corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips: signal-scm3, fastq,
  fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2). Key sizes re-reproduced on `fd59bc10…`:
  16-member ONTC v2 archive 1,588,552,216 B `41e44ef4…` (174,357 chunks, 212 blocks; BAMZ v6
  members — 1,495,879 B smaller than the Wave 8D archive 1,590,048,095 B `6a539e66…` built on
  BAMZ v5 before Wave 8C); Wave 7A joint archive on the ONTC v2
  writer 105,824,256 B `cfb3f536…` (v1 107,161,847 B `aded78c0…`); FST2 plasmid_subset 8M
  116,636,621 B `d2f3fee0…`, signal_subset 56,578,012 B `d4712f0b…`, plasmid_556 516,167,464 B,
  chrom_acc_576 231,325,124 B; BAMZ v6 `bam2 --ref` tumor 91,470,017 / normal 41,563,780 / demo
  30,126,526 B (decoded raw BAM `a1258890…` / `656f95f8…` / `cdb6ed56…`); FQZ10 76,417,107 B;
  VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B `8146a4c7…`.
- **Previous build (Wave 7C H2e final verification on main `428fc7e` = Blood v0.0.28 upgrade on
  base main `ec03fac`; H2e commit rebased onto `b9e9c2f` = Wave 8R docs on `6379e87` code):**
  `build/ontzip` **11,333,923 B**, sha256
  `8494d77ee1d0b48f4771db731087ee4868e19f63c1f554e9ef229ff9d3550e96`; `build/ontzip-linux`
  **11,699,040 B** static x86-64 ELF, sha256
  `65082148ce386926b2794580d45818597cfa35685e01b8872a1f2e32ef7054be` on `428fc7e`. On
  rebased `6379e87` the macOS build is byte-identical (`8494d77e…`) and `make linux` gives
  `build/ontzip-linux` **11,700,128 B** static x86-64 ELF, sha256
  `b28835907dab49cad607282821ee9c1e8628bfe8bdfa6e2a749161418a0e3457` (matches the workflow);
  x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` (run 52866886525, 2026-12-31: asset sha256 verified, selftest 34/34, corpus selftest OK, legacy conformance 49/49, 7 byte-exact round-trips; first run 52817184646 failed 8/49 legacy fixtures before the x86-64 scalar-path fixes in `6379e87`); the `428fc7e` x86-64 Linux build `65082148…` was superseded after failing 8/49
  legacy fixtures on x86-64 (fixed in `6379e87`).
  `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120`
  **276/276**, `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current; refreshed
  for `8494d77e…`), `make linux` ok; `blood pkg update` moved the `verify` pin to
  `refs/tags/v0.0.28` (commit `c3b7430d145ebedb7248e0b92a86780d14c8c211`, hash
  `blake3:11a28cbf2cb3c2915410378eaa02fb52e521b58189988a679ef5468294e0ca1f`);
  `blood rewrite --to 0.0.28 --from 0.0.26` reports 0 files would change (no Blood source edits
  needed); encoder outputs are byte-identical to the v0.0.26 build of the same tree on 28/28 A/B
  fixture/codec cases, an 11-member ONTC tiny archive (150,231 B `1a6d72ea…`, verify OK 11/11,
  deterministic), and corpus encodes (`signal_subset.ontr` auto 56,818,260 B `11f92265…` decode
  `b647f6ca…`, `chrom_acc_576.pod5` pod5 230,175,242 B `7955860b…` decode `98e2130d…`,
  `demo.bam` `bam2 --ref chr20.fna` 37,069,172 B, `gm24631_271.fastq.gz` fastq 87,700,166 B `8a86587e…`), with decoded
  SHA-256 matching. Full conformance matrix fresh on `8494d77e…` (2026-12-30T20:55:45Z–23:00:28Z,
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
  H2e report handoff).
- **Previous build (Blood v0.0.26, 2026-12-30, main `13f6794` + Wave 7C ONTC
  cross-member CRAM recipe `CRR1`; measured on Blood v0.0.26):** `build/ontzip` **11,583,107 B**, sha256
  `3eba740b858c6059a86bc1bf144b1445aade37abe5a75d6f9e900a5a4146e891`; `build/ontzip-linux`
  **11,681,008 B** static x86-64 ELF, sha256
  `d3791f60cca0fcb27c5a9e262930b00276ae1d2c99b89b84c618018ca4312647`. `blood check` ok,
  `blood lint` 0 findings (1 advice), `blood test --timeout 120` **276/276**, `selftest` 34/34,
  legacy conformance 49/49 (15 legacy, 34 current), `make linux` ok; the full 16-member ONTC
  archive with the CRAM recipe is **1,610,350,362 B** (`0591251f…`) vs ONTC v2 1,724,511,114 B
  (`678a5f92…`) = **-114,160,752 B (-6.620%; recipe-attributable -110,500,616 B, -6.408%)**.
  Previous build (Wave 6 H2d final verification on `f4d7613` = Wave 6 + Wave 7A):
  `build/ontzip` **11,515,395 B**, sha256
  `1378263de00283cb75114c6390e33a2e6be68d2e27f89ccf34cdaa9b61d8f251`; `build/ontzip-linux`
  **11,572,696 B** static x86-64 ELF, sha256
  `019cbbab3e05395d48b6ff1a123cd13790ae339fbf5daa3e1d5b33c9d9d5cb6a`; `blood test --timeout
  120` 274/274; Wave 6 H2d re-ran the full conformance matrix fresh on that binary (64
  experiments / 125 entries / 25 corpora, 0 failures, 0 probe failures, 14 skipped, every entry
  `build_sha256=1378263d…`) and the red-team suites fresh on that binary (0 serious; corrupt 15
  codecs / 27,437 cases, fuzz 20 targets / 1,768 cases, stream 21/21, cross-version 47/47,
  platform 31/31, audit 39 probes, 38 ok / 1 info / 0 defects); superseded by H2e above.
  `blood rewrite --to 0.0.26 --from 0.0.25` reports 0 files would change (1 note);
  `package.lock` verify pin `427981f4` → `5e39bf1d` (`v0.0.26`). Encoder outputs are
  byte-identical to the v0.0.25 build of the same tree on 19 A/B fixture encodes; the previous
  Blood v0.0.26 upgrade build on `88c67fb` was `build/ontzip` 11,482,227 B sha256
  `30f2587bb5883818…` and `build/ontzip-linux` 11,528,344 B sha256 `a0bd169e42d8c747…`
  (`blood test` 272/272); the previous v0.0.25 build of this tree was `build/ontzip`
  11,581,427 B sha256 `7cd19a29…` and `build/ontzip-linux` 11,639,248 B sha256 `d6219ce9…`.
  Historical Wave 6B build on `718cb91` + BAMZ v5: 11,382,147 B `8aea0691…` / 11,465,488 B
  `3e4672f4…`; Wave 5 H2c on `718cb91`: 10,209,715 B `dedfa4da…` / 10,284,304 B `d7f5c97c…`.
  Wave 7A adds the ONTC `bam-fastq` joint recipe (`BFQ1`, member kind 6 / recipe 4); Wave 7C
  adds the ONTC `cram-recipe` (`CRR1`, member kind 7 / recipe 5, vendored htscodecs 1.6.7);
  ONTC stays v1, ONTZ payload magics unchanged; see §5 and the Wave 7A / Wave 7C sections at
  the end.
- **Historical build records below were measured on Blood v0.0.25 (or earlier where noted).**
- **Integrated final build measured on Blood v0.0.25 (Wave 6B BAMZ v5 + Wave 6C VCF4 on `a88e33e`, 2026-12-29):**
  `build/ontzip` **11,547,859 B**, sha256
  `712ef227ea625824089718c93f244a44752da324b9fc550a8a7806b7c1946afe`; `build/ontzip-linux`
  **11,660,592 B** static x86-64 ELF, sha256
  `0ef2c2fefa0718ef6f07e2a03a3b930215eca0387eb3c3dfd45f632501cd44c5`. `blood check` ok,
  `blood lint` 0 findings, `blood test` 271/271, `selftest` 34/34, legacy conformance 49/49
  (15 legacy, 34 current; `bamz4` and `vcf3` decode-only).
- **Wave 6B build (on `718cb91` + BAMZ v5, 2026-12-29):**
  `build/ontzip` **11,382,147 B**, sha256
  `8aea0691767344f23e8409b5a56709d613d75065e2d05e8ef182d2cc42922cfa`; `build/ontzip-linux`
  **11,465,488 B** static x86-64 ELF, sha256
  `3e4672f4b1740b924e9afd08f17de4396421bf7c7a0708087330cdbd495e6b73`. `blood check` ok,
  `blood lint` 0 findings, `blood test` 268/268, `selftest` 34/34, legacy conformance 48/48
  (including `bamz4.ontz` decode-only). Wave 5 H2c verification on the integrated Wave 5 main
  `718cb91` recorded `build/ontzip` **10,209,715 B** sha256
  `dedfa4dacd53799cf4240b00402d67552db7484ab0cf770be2d7a393f373f457`,
  `build/ontzip-linux` **10,284,304 B** sha256
  `d7f5c97c5e2e49f959a5b26ae25081ccf23014bf210789ccd850eb6febae8ccc`, conformance 125/125
  entries fresh on `dedfa4da…`, red-team 0 serious, `blood test` 268/268, `selftest` 34/34,
  legacy conformance 48/48. Codec outputs are identical to the pre-5C build
  `2ed84946…` / `2112a80` (`build/ontzip` 10,143,027 B sha256 `0cbad2c8…`; `build/ontzip-linux`
  10,252,136 B sha256 `616a7034…`) except BAM2 now emits BAMZ v5 (v4 payloads decode-only;
  tumor 92,389,944 B / normal 41,968,121 B / demo 30,354,204 B) and the POD5 `get-read` ONTR
  header UUID fix (correction 96).
  Previous Wave 4C build: `build/ontzip` 8,705,283 B
  sha256 `43009e5c…`; `build/ontzip-linux` 8,668,712 B sha256 `ffa78b76…`. Previous Wave 2G3
  build: `build/ontzip` 8,488,147 B sha256 `4014baef…`; `build/ontzip-linux` 8,427,592 B sha256
  `b4ae1f3c…`. Previous Wave 2F build: `build/ontzip` 7,807,443 B, sha256
  `61b68d5efff4f4efe022debe30c84375cc6da25db7ef2e9905be986e0e6185a0`; `build/ontzip-linux`
  7,712,376 B static x86-64 ELF, sha256
  `3da33594dee2524d4fb1cb1db98afa943b5dfe9a1a0cb9c71494974b68f435ff`. Previous Wave 2D1 build:
  `build/ontzip` 5,513,763 B, sha256
  `ec49653398b7fcbed4429c751310b2d801f863aaf3dcf3536dbebb77cd329100`; `build/ontzip-linux`
  5,248,696 B static x86-64 ELF, sha256
  `df8cb2772a3f4f0f88f7d15b100855aea64194ad3603fd9fce87da13cdf1a2c9`. Previous Wave 2C build:
  `build/ontzip` 4,152,835 B, sha256
  `26aa1b99d542a01d61d5e0cde4d144e43d66138b441bd0f1b2ebf3a8e91b5fac`; `build/ontzip-linux`
  4,557,192 B static x86-64 ELF, sha256
  `0d150b5917b9caa174eeeaa038409e4a7abd4cdf896ff39eec3406bb6efb826a`. Previous Wave 2B build:
  `build/ontzip` 4,001,635 B, sha256
  `77423ab37808e6973b5dca8d75d61c38487198fde3456f9bf3bd7711a819dec4`; `build/ontzip-linux`
  4,336,456 B static x86-64 ELF, sha256
  `6d6aaa31036b79833bd0fba6b7256fa096cd196a7c1d7448410127b637a0bba6`. Previous Wave 2A build:
  `build/ontzip` 3,437,075 B, sha256
  `6492d961f3985b7a7b93f11cb10ff0fda98ca5885a9913b6b109e5a1fe9ff304`; `build/ontzip-linux`
  3,799,144 B static x86-64 ELF, sha256
  `bf7fc67834882b62df69dfd6f6b314cc517b8bf049a39fc9d41af6e292a7ff1f`. Previous Wave 3 build:
  `build/ontzip` 3,304,275 B sha256
  `a3fb584c0a5e37fc8bb905a7e2943a4945bd525b10589be2842a47e826cd19ac` (W3-B1; A1's final binary
  was 3,287,779 B sha256 `79dc1abdad7cf0f0555a27ed449df4ad8a5e7362326c2843cb42bfe6c038ef13`);
  `build/ontzip-linux` 3,661,264 B sha256
  `494792f83b42d84d3a7c645f08ea9887f8dd496a3d4b06fb54038181544a034c` (BLOOD_CPU=x86-64-v3).

## 3. Corpus (gitignored; 24 GB workspace budget, keep ≤ 23 GB on disk)

Current workspace `du -sh ~/ontzip` = **6.0 GB** (Wave 5A audit, 2026-12-29); the
crew budget is 24 GB and the workspace must stay ≤ 23 GB. Earlier Wave 1–3 notes below mention
a 4.8 GB cap; that was a historical Wave 2/3 limit.

| File | Bytes | Content |
|---|---:|---|
| `corpora/chrom_acc_576.pod5` | 245,311,232 | SOTA POD5/VBZ baseline file: 966 reads, 282,753,070 samples (565,506,140 raw int16 bytes), R10.4.1 5 kHz |
| `corpora/signal_subset.ontr` | 138,208,120 | ONTR v1 subset: every 4th read (242 reads), 69,097,518 samples, 138,195,036 raw signal bytes |
| `corpora/gm24631_271.fastq.gz` | 111,565,984 | gzip baseline: 3,886 reads, 123,012,560 bases, 246,637,171 raw FASTQ bytes |
| `corpora/signal_baselines.json` | 306 | exact baseline numbers |
| `corpora/wave2/zymo_gut_200k.fastq.gz` | 284,634,034 | Wave 2 Zymo gut mock: 200,000 reads, 317,695,885 bases, 711,760,223 raw FASTQ bytes, mean 1,588.5 bp, 8 bacteria ~20x+ coverage |
| `corpora/wave2/bact_16s_barcode05.fastq` | 1,039,248,644 | Wave 2 16S amplicon: 334,571 reads, 512,598,331 bases, mean 1,532.1 bp, extreme coverage |
| `corpora/wave2/demo_tumor.bam` | 207,601,904 | Wave 2 ONT chr20 aligned BAM: 14,990 records, 224,493,646 bases, SAM 502,302,551 B |
| `corpora/wave2/demo_normal.bam` | 90,012,452 | Wave 2 ONT chr20 aligned BAM: 7,642 records, 97,084,654 bases, SAM 214,747,664 B |
| `corpora/wave2/demo.bam` | 69,977,139 | Wave 2 ONT chr6/chr20/chrM aligned BAM: 6,632 records, 71,428,107 bases, SAM 168,655,732 B |
| `corpora/wave2/chr20.fna` | 65,518,244 | GRCh38 chr20 reference (md5 `b18e6c531b0bd70e949a7fc20859cb01`) |
| `corpora/wave2/demo.fasta` | 238,627,688 | chr6/chr20/chrM reference for `demo.bam` (chr20 identical to `chr20.fna`) |
| `corpora/wave2/plasmid_556.pod5` | 556,222,416 | Wave 2 native POD5: 208 reads, 654,130,945 samples, 1,308,261,890 raw int16 bytes |
| `corpora/wave2/giab_hg001_happy.vcf.gz` | 102,304,634 | Wave 2 GIAB HG001 happy VCF (BGZF): 1,160,380,574 raw B, 5,856,769 records, 22 chroms, 2 samples, raw SHA-256 `de5edef1…` |
| `corpora/wave2/happy_200k.pqt0` | 46,308,825 | Parquet table fixture (200,000 rows, 11 cols) for table-mode conformance |
| `corpora/wave2/plasmid_basecalls.fastq` | 15,383,355 | Matched basecalls for plasmid_556.pod5 (203 records, 7,672,494 bases; 5 pod5 UUIDs missing) |
| `corpora/wave2/plasmid_subset.ontr` | 292,207,140 | ONTR subset of plasmid_556.pod5 (52 reads, 146,102,158 samples) |
| `corpora/wave4/bed/giab_hg001_happy.bed` | 166,794,900 | Wave 4 BED5 from GIAB HG001 happy VCF: 5,856,769 lines, raw SHA-256 `8ec49d7a…` |
| `corpora/wave4/bed/human_GRCh38_trf.bed` | 7,594,623 | Wave 4 BED3 GRCh38 tandem repeats: 318,457 lines, raw SHA-256 `729cbb38…` |
| `corpora/wave4/corpus/hg001_calls.bed` | 228,074 | Wave 4 BED6 + track header: 4,978 lines, raw SHA-256 `85907129…` |
| `corpora/wave4/corpus/hg002_benchmark_v4.2.1.bed` | 11,494,021 | Wave 4 BED3 GIAB HG002 v4.2.1 benchmark regions: 481,622 lines, raw SHA-256 `fba9a57c…` |
| `corpora/wave4/corpus/hg002_sv_tier1_v0.6.bed` | 725,960 | Wave 4 BED3 GIAB HG002 SV Tier 1 v0.6 truth: 34,830 lines, raw SHA-256 `a9bf43a2…` |
| `corpora/wave4/corpus/chrom_acc_pba15156_pileup_A0.bed.gz` | 55,948,955 | Wave 4 BED18 ONT pileup BGZF: 417,539,127 raw B, 5,237,433 lines, raw SHA-256 `acff2922…` |
| `corpora/wave4/corpus/hg002_benchmark_v4.1_draft.bed.gz` | 3,836,289 | Wave 4 BED3 GIAB HG002 v4.1 draft BGZF: 11,495,169 raw B, 481,695 lines, raw SHA-256 `87a06d48…` |
| `corpora/wave4/corpus/hg002_sup_wf_sv.vcf.gz` | 44,040,868 | Wave 4 Sniffles2 SV VCF BGZF: 546,000,094 raw B, 35,807 records, raw SHA-256 `787c06c9…` |
| `corpora/wave4/corpus/hg002_sv_tier1_v0.6.vcf.gz` | 25,738,211 | Wave 4 GIAB HG002 SV Tier 1 v0.6 VCF BGZF: 154,770,760 raw B, 74,012 records, raw SHA-256 `acb72e39…` |

Rules: additional corpora are documented in `docs/DATASETS.md` (provenance, licenses, SHA-256);
never write decompressed multi-hundred-MB files to disk; verify decompression in memory (24 GB
RAM is plentiful). Wave 1 workspace 516 MB; Wave 2 corpora ~2.9 GB (total workspace 3.4 GB at
2026-12-27 02:05 UTC); Wave 4 adds BED/VCF corpora under `corpora/wave4/` (see
`docs/DATASETS.md`).

### ONTR v1 (raw reads interchange, little-endian)

```
magic "ONTR" (4) | version u32 = 1 | n_reads u64
per read:
  read_id 16B | channel u16 | well u8 | pore_type u8 | end_reason u8 | forced u8
  read_number i32 | start_sample i64 | offset f32 | scale f32 | median_before f32 | reserved f32
  n_samples u32 | samples n_samples * i16 LE
```

Header = 16 bytes; **per-read metadata = 54 bytes** (16 B read_id + 34 B fields + 4 B
`n_samples`) before samples. Confirmed by corpus size: 138,208,120 − 16 − 138,195,036 = 242 × 54.
(Earlier SPEC prose said 50 bytes (16 + 34) before samples; that excluded the 4-byte `n_samples`
field. Corrected.)

## 4. Baselines (measured 2026-12-25)

### Signal (subset: 242 reads, 69,097,518 samples, 138,195,036 raw bytes)

| Codec | Bytes | Bytes/sample | Bits/sample | Ratio vs raw |
|---|---:|---:|---:|---:|
| Raw int16 | 138,195,036 | 2.0000 | 16.000 | 1.00x |
| POD5 VBZ (`pod5.vbz_compress_signal`, sum) | 59,830,803 | 0.8659 | 6.927 | 2.31x |
| Delta + zigzag order-0 entropy (bound) | — | 0.8371 | 6.697 | 2.39x |
| Oracle dwell-mean segmentation H0 (bound, k=3.0) | — | 0.7714 | 6.171 | 2.59x |
| Causal floor (Signal D analysis) | — | ~0.82–0.83 | ~6.55–6.62 | ~2.4x |
| Free-side-info noise floor (Signal G, held-out) | 44,648,224 | 0.6462 | 5.1693 | 3.10x |
| Free segmentation + 8-bucket sigma side info | 47,113,278 | 0.6818 | 5.4547 | 2.93x |

Full POD5 file: 245,311,232 bytes for 282,753,070 samples = 0.8676 B/sample; VBZ sum = 244,780,185 B
(0.8657 B/sample). VBZ is already near the order-0 entropy of first differences (6.70 bits/sample).

### FASTQ (raw 246,637,171 bytes; gz 111,565,984 bytes)

| Codec | Bytes | Ratio vs raw | Time (s) | Peak RSS |
|---|---:|---:|---:|---:|
| gzip (original .fastq.gz) | 111,565,984 | 2.21x | — | — |
| gzip -9 | 111,431,629 | 2.21x | 47.4 | 1.4 MiB |
| zstd -1 | 117,798,039 | 2.09x | 0.42 | 13.6 MB |
| zstd -3 | 113,685,781 | 2.17x | 0.91 | 42.9 MB |
| zstd -19 | 98,851,859 | 2.49x | 142.4 | 235.3 MB |
| zstd --ultra -22 | 96,890,094 | 2.55x | 244 | 1.01 GB |
| Columnar split + zstd -19 | 94,117,881 | 2.62x | — | — |

Columnar split = seq 28,704,894 + qual 65,304,597 + hdr 108,390 B.

### Specialized baselines (measured 2026-12-26)

Signal — raw int16 samples (138,195,036 B, 69,097,518 samples):

| Codec | Bytes | B/sample | bits/sample | Ratio | Enc MB/s | Dec MB/s | Peak RSS |
|---|---:|---:|---:|---:|---:|---:|---:|
| **FLAC 1.5.0 `-8`** | **59,259,707** | **0.8576** | **6.8610** | **2.33x** | 31.4 | 185.4 | 2.7 MiB |
| zstd 1.6.0 `-19 -T1` | 72,118,275 | 1.0437 | 8.3497 | 1.92x | 1.2 | 693.5 | 224.3 MiB |
| zstd 1.6.0 `--ultra -22 -T1` | 71,042,005 | 1.0281 | 8.2251 | 1.95x | 0.2 | 445.7 | 840.6 MiB |
| BGZF 1.25 `bgzip -l 9` | 84,730,503 | 1.2262 | 9.8100 | 1.63x | 7.3 | 247.3 | 7.6 MiB |
| gzip 487.40.2 `-9` | 85,876,641 | 1.2428 | 9.9427 | 1.61x | 6.6 | 234.4 | 1.4 MiB |
| zstd 1.6.0 `-3 -T1` (context) | 81,450,369 | 1.1788 | 9.4302 | 1.70x | 53.6 | 331.7 | 45.2 MiB |

FASTQ — `corpora/gm24631_271.fastq.gz` (246,637,171 raw B, 123,012,560 bases):

| Codec | Threads | Bytes | B/base | bits/base | Ratio | Enc MB/s | Dec MB/s | Peak RSS |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **SPRING arm64 `-c -l -g`** | 1 | **85,078,528** | **0.6916** | **5.5330** | **2.90x** | 3.3 | 4.2 | 591 MiB |
| CoLoRd 1.2.1 `-q org -p memory` | 4 | 90,024,198 | 0.7318 | 5.8546 | 2.74x | 0.6 | 3.1 | 347.6 MiB |
| CoLoRd 1.2.1 `-q org -p memory` | 8 | 90,024,196 | 0.7318 | 5.8546 | 2.74x | 1.0 | 5.4 | 347.7 MiB |
| BGZF 1.25 `bgzip -l 9` | 1 | 101,482,702 | 0.8250 | 6.5998 | 2.43x | 11.8 | 462.4 | 8.4 MiB |

All PASS SHA-256 round-trip and were independently re-verified
(`docs/benchmarks/specialized_baselines.md`, `docs/benchmarks/specialized_results.json`).
FLAC `-8` is 0.95% smaller than VBZ; ONTZ SF v3 is 9.90% below FLAC `-8` on plasmid
(498,773,529 B) and 6.06% below on ONTR (55,669,815 B); SCM3 64M is 5.35% below FLAC `-8`
(56,092,001 B; SCM1 64M 56,113,986 B was the pre-SCM3 value); SEDG 8M 5.04% below,
`signal-speed` 3.2% below, `auto` 8M 4.1% below, `signal-rice` 1.45% below.
SPRING is the strongest specialized FASTQ baseline: ONTZ default 8M FQZ1 is +3.1% vs SPRING
(but 424 MB/s 1T / 26.5 MB RSS vs 4.2 MB/s / 591 MiB); FQZ10 is -10.18% vs SPRING (76,417,107 B; FQZ9 77,103,847 B historical);
FQZ4 v2 64M 85,626,905 B is +0.64% vs SPRING; FQZ4 v1 single-block 81,940,062 B (historical,
decode-only) was -3.7% vs SPRING; FQZ3 single-block 84,083,787 B is -1.2% vs SPRING.
CoLoRd default `-q 4-avg` is lossy (not used); 1T default `-p balanced` measured 90,024,178 B.
SPRING RSS differs between harness (591 MiB) and verification (337.9/355.2 MiB); bytes, ratio,
CPU and round-trip agree. gzip compressed SHA-256 is non-deterministic (MTIME); size and decoded
SHA-256 match. Aligned reads (BAM/CRAM): measured in Wave 2 — CRAM v3.1 level 9 is the strongest
aligned baseline (109,816,467 / 48,047,252 / 53,724,957 B on demo_tumor / demo_normal / demo;
47.1% / 46.6% / 23.2% smaller than the distributed BAMs), and ONTZ's native BAM codec (`--codec
bam`, optional `--ref`) beats it on all three corpora: 107,038,839 / 47,425,190 / 38,859,980 B
with `--ref` (-2.88% / -1.62% / -27.95% vs CRAM v3.1; 114,758,168 / 51,427,738 / 39,407,476 B
no-ref). See "Wave 2 codec results" below and the BAMZ section in §5.

### Wave 2 baselines (measured 2026-12-26 21:22Z+)

Full tables, exact commands and caveats: [BENCHMARKS.md](BENCHMARKS.md) Wave 2 section and
`docs/benchmarks/wave2_baselines.md`. All rows PASS SHA-256 round-trip except SPRING on
`zymo_gut_200k.fastq.gz` (header corruption, see below).

FASTQ — `zymo_gut_200k.fastq.gz` (711,760,223 raw B, 317,695,885 bases, 200,000 records):

| Codec | Threads | Bytes | B/base | bits/base | Ratio | Enc MB/s | Dec MB/s | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **CoLoRd 1.2.1 `-q org -p memory`** | 4 | **183,765,606** | **0.5784** | **4.6275** | **3.87x** | 6.8 | 20.3 | 462.4 MiB | PASS (sha256) |
| SPRING arm64 `-c -l -g` | 1 | 207,489,536 | 0.6531 | 5.2248 | 3.43x | 17.0 | 10.8 | 440.0 MiB | **FAIL (header corruption)** |
| zstd 1.6.0 `--ultra -22 -T1` | 1 | 209,193,546 | 0.6585 | 5.2680 | 3.40x | 0.78 | 890.9 | 1.39 GiB | PASS (sha256) |
| gzip 487.40.2 `-9` | 1 | 273,403,797 | 0.8606 | 6.8847 | 2.60x | 15.1 | 736.2 | 1.4 MiB | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` | 1 | 282,121,447 | 0.8880 | 7.1042 | 2.52x | 13.5 | 805.1 | 7.9 MiB | PASS (sha256) |

FASTQ — `bact_16s_barcode05.fastq` (1,039,248,644 raw B, 512,598,331 bases, 334,571 records):

| Codec | Threads | Bytes | B/base | bits/base | Ratio | Enc MB/s | Dec MB/s | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **CoLoRd 1.2.1 `-q org -p memory`** | 4 | **310,677,652** | **0.6061** | **4.8487** | **3.35x** | 20.8 | 39.5 | 1.92 GiB (enc) / 483.2 MiB (dec) | PASS (sha256) |
| SPRING arm64 `-c -l` | 1 | 348,765,696 | 0.6804 | 5.4431 | 2.98x | 17.2 | 12.9 | 720.3 MiB | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` | 1 | 357,919,190 | 0.6982 | 5.5860 | 2.90x | 0.70 | 836.4 | 1.51 GiB | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` | 1 | 492,040,937 | 0.9599 | 7.6792 | 2.11x | 12.5 | 680.8 | 7.6 MiB | PASS (sha256) |
| gzip 487.40.2 `-9` | 1 | 503,139,806 | 0.9816 | 7.8524 | 2.07x | 7.2 | 361.5 | 1.4 MiB | PASS (sha256) |

- **SPRING is not lossless on zymo**: 38,118/200,000 header lines differ (`hac@v4.2.0` →
  `hac2v4.2.0`/`hac4v4.2.0`/`hac0v4.2.0`; all zymo headers contain an internal `@`), decoded
  SHA-256 `3f8df98b…` vs raw `4fb5bda6…`, decoded 711,755,334 vs 711,760,223 B; sequence/`+`/
  quality lines are byte-identical. Root cause: SPRING ID compression with variable token counts
  across UUID hex runs. 16S headers have no internal `@` and SPRING round-trips there (PASS).
  CoLoRd is the strongest lossless baseline on both Wave 2 FASTQ corpora (183.8 MB zymo,
  310.7 MB 16S).

Aligned BAM/CRAM v3.1 (samtools 1.25; all PASS SHA-256 SAM round-trip):

| Corpus | Original BAM | BGZF default | BGZF level 9 | CRAM v3.1 | CRAM v3.1 level 9 | Ref |
|---|---:|---:|---:|---:|---:|---|
| `demo_tumor.bam` | 207,601,904 | 207,540,478 | 197,811,852 | 110,211,169 | **109,816,467** | `chr20.fna` |
| `demo_normal.bam` | 90,012,452 | 90,013,463 | 85,915,615 | 48,205,626 | **48,047,252** | `chr20.fna` |
| `demo.bam` | 69,977,139 | 69,978,547 | 66,487,515 | 53,936,768 | **53,724,957** | `demo.fasta` |

- CRAM v3.1 is the strongest aligned-read baseline: 47.1% smaller than the distributed BAM on
  `demo_tumor.bam`, 46.6% on `demo_normal.bam`, 23.2% on `demo.bam` (level 9). BGZF level 9 saves
  4.7–5.0%; default `samtools view -b` is within ±0.01% of the distributed size. `samtools view
  -l` is a library filter, not compression level (`-O bam,level=9` / `-O cram,version=3.1,level=9`).

POD5 signal (raw int16 samples; all PASS SHA-256 round-trip):

| Corpus | VBZ sum | FLAC 1.5.0 `-8` | zstd 1.6.0 `--ultra -22 -T1` |
|---|---:|---:|---:|
| `plasmid_556.pod5` (208 reads, 654,130,945 samples, 1,308,261,890 raw B) | 553,997,927 (0.8469 B/s, 6.7754 b/s) | **553,602,435** (0.8463 B/s, 6.7705 b/s) | 608,477,607 (0.9302 B/s, 7.4417 b/s) |
| `chrom_acc_576.pod5` (966 reads, 282,753,070 samples, 565,506,140 raw B) | 244,780,185 (0.8657 B/s, 6.9256 b/s) | **242,558,776** (0.8578 B/s, 6.8628 b/s) | 288,690,528 (1.0211 B/s, 8.1680 b/s) |

- `chrom_acc_576.pod5` VBZ sum 244,780,185 B matches the Wave 1 number exactly. FLAC -8 is
  0.91% smaller than VBZ on `chrom_acc_576` and 0.07% smaller on `plasmid_556`. zstd -22 raw
  int16 is 19.0% larger than FLAC -8 on `chrom_acc_576` (matches Wave 1 signal_raw ordering).
  VBZ RSS is the Python process peak (2.81 GiB plasmid, 1.00 GiB chrom); FLAC RSS 2.6 MiB.

Parquet+zstd (pyarrow 22.0.0; generic columnar container, not a domain codec; round-trip verified
by reconstructing exact FASTQ/SAM bytes, SHA-256 match; **pyarrow's default zstd level is 1, not
3** — verified: default == explicit L1):

| Data | Parquet zstd default (L1) | Parquet zstd explicit L3 | Parquet zstd L19 | ONTZ / strongest lossless on same rows |
|---|---:|---:|---:|---|
| `gm24631_271.fastq.gz` `name/seq/qual` (123,012,560 bases) | 114,635,137 B (7.4552 b/base) | 108,567,322 B (7.0606 b/base) | 94,730,482 B (6.1607 b/base) | **FQZ10 76,417,107 B (4.9697 b/base)**; FQZ9 77,103,847 B (5.0144 b/base); FQZ4 v2 64M 85,626,905 B; FQZ1 8M 87,700,166 B; FQZ3 84,083,787 B; FQZ4 v1 81,940,062 B historical/decode-only |
| `demo_tumor.bam` SAM columns (224,493,646 bases) | 176,376,081 B (6.2853 b/base) | 156,880,220 B (5.5905 b/base; R4 tuned 156,851,031) | 130,075,867 B (4.6354 b/base; R4 130,076,336) | **ONTZ BAMZ `--ref` 107,038,839 B (3.8144 b/base)**; CRAM v3.1 L9 109,816,467 B; BGZF L9 197,811,852 B; BAM 207,601,904 B |

- Parquet zstd L19 is 18.6% larger than ONTZ FQZ9 on FASTQ (9.6% larger than FQZ4 v2 64M,
  7.4% larger than FQZ1 8M) and 18.4% larger than CRAM v3.1 L9 on BAM (15.6% larger than current
  BAMZ v1 `--ref` 109,754,801 B, 28.1% larger than BAMZ v4 93,540,363 B, 21.5% larger than the
  historical Wave 2 range-coded BAMZ 107,038,839 B; 37.3% smaller than the original BAM). Parquet default L1 is 2.9% larger than gzip -9 on FASTQ and 60.6% larger than
  CRAM v3.1 L9 on BAM. R4 tuned writer: BAM L3 156,851,031 B (2.42 s), L9 157,763,144 B
  (non-monotonic), snappy 318,240,290 B, split meta 13,069,065 B + seq+qual 117,007,619 B; FASTQ
  subset L3 43,949,754 B, L19 38,777,876 B (vs FQZ4 64M 34,759,096 B, FQZ1 35,518,405 B).

VCF (lossy variant summary; `demo_tumor.bam` + `chr20.fna`, majority-allele caller on
`samtools mpileup -B -Q 13 -q 0`; 3,055,824 pileup positions, 3,491 SNPs, 0 indels):

| Metric | Value |
|---|---:|
| Raw VCF bytes | 221,489 |
| gzip -9 bytes | 28,879 (66.18 bits/variant) |
| BGZF (`bgzip -l 9`) bytes | 26,344 (60.37 bits/variant) |
| vs original BAM / CRAM v3.1 L9 | 0.0127% (7,881x smaller) / 0.0240% (4,169x smaller) |

- VCF keeps only differences from the reference (no read sequences, qualities, or raw signal), so
  it is compared only at its own level (bits/variant), not against lossless raw-read/signal
  formats. `bcftools` is not installed and samtools 1.25 `mpileup` no longer emits VCF; BAQ was
  disabled for speed (9.7 s, 53.2 MiB RSS vs >10 min with BAQ). R4's real ONT VCF comparison:
  Sniffles2 SV VCF (18,751 records, 385,321,231 raw B) BGZF 29,193,537 B → columnar v2 prototype
  14,152,349 B (-51.5%); happy small-variant VCF (6,064,664 records, 1,198,241,194 raw B) BGZF
  105,660,000 B → columnar v2 42,178,484 B (-60.1%); Parquet L19 18,428,434 / 82,777,424 B.

### Wave 2 codec results (2026-12-27)

**BAMZ — native BAM codec (`--codec bam`, optional `--ref <fasta>`; Track C)** — all rows PASS
SAM SHA-256 round-trip and raw BAM byte-identical (`gzip -dc` SHA-256) in both modes:

| Corpus | Uncompressed BAM | BGZF | BGZF -9 | CRAM v3.1 | CRAM v3.1 -9 | zstd -19 | zstd -22 | gzip -9 | **ONTZ BAMZ `--ref`** | ONTZ BAMZ no-ref |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `demo_tumor.bam` | 382,070,490 | 207,601,904 | 197,811,852 | 110,211,169 | 109,816,467 | 138,378,693 | 135,545,861 | 209,580,210 | **107,038,839** (3.8144 b/b) | 114,758,168 (4.0895 b/b) |
| `demo_normal.bam` | 163,501,549 | 90,012,452 | 85,915,615 | 48,205,626 | 48,047,252 | 62,153,475 | 61,229,060 | 90,261,392 | **47,425,190** (3.9079 b/b) | 51,427,738 (4.2378 b/b) |
| `demo.bam` | 128,498,002 | 69,977,139 | 66,487,515 | 53,936,768 | 53,724,957 | 47,311,341 | 46,580,460 | 71,711,724 | **38,859,980** (4.3525 b/b) | 39,407,476 (4.4138 b/b) |

- `--ref` beats CRAM v3.1 on all three corpora (-2.88% / -1.62% / -27.95% vs CRAM v3.1 default;
  -2.53% / -1.29% / -27.67% vs CRAM v3.1 L9) and beats BGZF 1.80–1.94x (1.71–1.85x vs BGZF -9),
  zstd -19 1.22–1.31x, zstd -22 1.20–1.29x, gzip -9 1.82–1.96x. No-ref beats BGZF 1.75–1.81x
  and beats CRAM on `demo.bam` (-26.94%). Decoded BAM is uncompressed BAM (382,070,490 B tumor),
  not byte-identical BGZF; SAM SHA-256 matches. Speed: `demo_tumor --ref` enc 4.70 s / 622 MB,
  dec 3.79 s / 517 MB; `bench --codec bam` 1T/4T tumor `--ref` 28.2/22.0 → 69.7/63.8 MB/s,
  normal `--ref` 35.9/36.6 → 88.8/92.3 MB/s, demo `--ref` 32.0/38.6 → 100.4/137.2 MB/s.
- Tests: 13 new `tests/bam_tests.blood`; full suite 170/170; selftest 9/9; red-team bam group
  97 ok / 32 clean_fail / 2 accepted_invalid / 0 traps; `fuzz_bam.py --quick` 2,075 file + 493
  payload mutations, 0 traps.

**SCM2 — signal codec (`--codec signal-scm2` / `--signal-mode scm2`; Track D2)** — read-clustered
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

**Native `.pod5` (`--codec pod5`, auto-detected by `--codec auto`; Track D1)** — byte-identical
SHA-256 round-trip, preserving POD5 skeleton, Arrow IPC tables, read UUIDs, calibration/run
metadata and footer; container blocks `P5MD` (skeleton + blob table), `P5SG` (SCM1/SEDG-compressed
ONTR signal), `P5FB` (fallback original blob):

| Corpus | POD5 file | ONTZ native POD5 | bits/sample | vs VBZ | vs FLAC -8 | Round-trip |
|---|---:|---:|---:|---:|---:|---|
| `plasmid_556.pod5` | 556,222,416 | **514,970,977** | **6.298** | **-7.04%** (553,997,927) | **-6.98%** (553,602,435) | PASS (byte-identical SHA-256) |
| `chrom_acc_576.pod5` | 245,311,232 | **230,234,889** | **6.514** | **-5.94%** (244,780,185) | **-5.08%** (242,558,776) | PASS (byte-identical SHA-256) |

**Reference-guided FASTQ (`--codec fastq --ref <ref.fa>`, FQZR payload; Track A2)** — 68-byte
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

**FQZ4 v2 (static rANS, same `FQZ4` magic, version byte 2; v1 decode kept; Track B)**:

| Corpus / mode | Bytes | bits/base | Enc MB/s | Dec MB/s | RSS | Notes |
|---|---:|---:|---:|---:|---:|---|
| gm24631 single-block | **84,033,924** | **5.4650** | 28.2 | **99.0** | 650.0 MB | -1.23% vs SPRING 85,078,528; +2.55% vs FQZ4 v1 81,940,062; dec 29x v1 |
| gm24631 CLI 32M 1T | 86,705,712 | 5.639 | 29.8 | 102.1 | 243.4 MB | +1.9% vs SPRING |
| zymo single-block | **173,646,091** | **4.373** | 33.7 | **93.3** | 1.92 GB | -5.51% vs CoLoRd 183,765,606 |
| zymo CLI 32M 1T | 185,447,570 | 4.670 | 24.9 | 92.2 | 161.0 MB | +0.9% vs CoLoRd |

- FQZ4 v2 trades 2.55% size vs v1 for 29x decode speed (99.0 MB/s) and 2.2x lower single-block
  RSS; 32M streaming blocks meet the 128–256 MB RSS target (243 MB gm, 161 MB zymo). Blocks
  < 16 MiB still dispatch to OVL/FQZ3 (`OVL_THRESHOLD = 16_777_216`).

**Learned/neural signal model (experiment, `experiments/sig-neural/`, not integrated; Track R2)**:
`signal_subset.ontr` **55,737,508 B = 6.4532 b/s** (-0.595% vs SCM1, -6.84% vs VBZ, -5.94% vs
FLAC -8; MLP 52→48→48→72 int8 + range coder, 20.95/18.53 MB/s 8T, RSS 319 MiB);
`plasmid_556.pod5` trained 520,958,279 B = 6.3713 b/s (+0.468% vs SCM1 518,532,129 B = 6.3407
b/s). Honest finding: the 5.1693 b/s free-side-info floor is non-causal; the causal entropy rate
is ~6.4 b/s and the learned model captures only ~0.039 b/s beyond SCM1; < 5.8 b/s not reached.

**Native VCF codec (`--codec vcf`, VCF2; Track R5 + Wave 2A)** on
`corpora/wave2/giab_hg001_happy.vcf.gz` (102,304,634 B BGZF; 1,160,380,574 raw; 5,856,769
records; lossy variant summary vs raw reads):

| Codec | Bytes | bits/record | vs BGZF | Enc / Dec |
|---|---:|---:|---:|---|
| **ONTZ `--codec vcf` (VCF2, 32 MiB blocks, 35 blocks)** | **21,191,237** | **28.946** | **-79.3%** | streaming 4T 335 / 416 MB/s (3.46 / 2.79 s, RSS 292 / 225 MB); bench 1T 83.8–155.4 / 77.2–191.3 MB/s, 4T 122.0–546.9 / 86.5–595.7 MB/s (host load varies), RSS 760–1468 MB |
| ONTZ `--codec vcf` (VCF2, 64 MiB blocks, 18 blocks) | 21,069,424 | 28.780 | -79.4% | — |
| ONTZ `--codec vcf` (VCF1, 32 MiB blocks, 35 blocks; superseded) | 28,733,704 | 39.248 | -71.9% | 4T 520.3 / 580.2 MB/s (2.23 / 2.00 s, RSS 222.4 / 153.1 MB); 1T 164.6 / 199.7 MB/s |
| zstd `--ultra -22` | 64,257,056 | 87.77 | -37.2% | 1252.09 s, 2.24 GiB RSS |
| zstd -19 | 66,491,739 | 90.82 | -35.0% | 495.11 s, 205.8 MB RSS |
| Parquet zstd L19 tuned | 66,491,104 | 90.82 | -35.0% | 243.3 s |
| bgzip -l 9 | 90,302,885 | 123.35 | -11.7% | — |
| gzip -9 | 92,187,037 | 125.92 | -9.9% | 28.74 s |
| Parquet zstd L3 tuned | 99,167,680 | 135.46 | -3.1% | 9.97 s |
| BGZF as distributed | 102,304,634 | 139.74 | — | — |

- VCF2 is **26.25% smaller than VCF1** at 32 MiB (-7,542,467 B) and **26.67%** at 64 MiB
  (-7,664,280 B); 28.946 bits/record, 54.758x raw, 4.828x BGZF. It beats every baseline:
  -79.3% vs BGZF, -76.5% vs bgzip -l 9, -77.0% vs gzip -9, -68.1% vs zstd -19, -67.0% vs zstd
  -22, -78.6% vs Parquet L3, -68.1% vs Parquet L19. Decode SHA-256 matches raw
  `de5edef1…`; `--codec auto` produces the same 21,191,237 B.
- VCF2 changes vs VCF1: cross-sample same-bit (QQ/GT/BD/BK/generic), semantic GT classes, QQ
  hi 8-bit tree context `(gt,bi,region)` + lo 6-bit tree context `hi`, POS delta bucket context
  `(prev_bucket,avg4,prev_conf)`, REGIONS/FORMAT/BS/BD/BK contexts, derived BI/BVT/BLT with
  exception dicts, trimmed indel REF/ALT with order-1 base tree + `(ref_len,alt_len)` pair dict,
  SNP ref/alt base tree conditioned on refbase, CLS/NALT; header zstd-19; `VCFR` zstd raw
  fallback for irregular input. The payload magic stays `VCF1` for container compatibility.
- Root streaming block splitting cuts at the last newline in the filled buffer, so container
  sizes are slightly smaller than the prototype payload sums (21,191,688 B at 32 MiB / 21,070,641
  B at 64 MiB); root containers include ONTZ framing (payload 21,188,949 / 21,068,224 B).
- **SV VCF caveat (honest):** VCF2 is tuned for small-variant VCFs. On SV VCFs with very long
  REF/ALT (up to ~5 MB) and INFO (up to ~120 KB) sequences it is larger than BGZF:
  `hg002_sup_wf_sv.vcf.gz` 546,000,094 raw / 44,040,868 BGZF → **148,698,125 B** (17 blocks;
  33,222 bits/record; 3.672x raw; +237.6% vs BGZF); `hg002_sv_tier1_v0.6.vcf.gz` 154,770,760
  raw / 25,738,211 BGZF → **26,641,900 B** (5 blocks; 2,879.7 bits/record; 5.809x raw; +3.5% vs
  BGZF). Both decode SHA-256 match raw (`787c06c9…`, `acb72e39…`). Cause: per-base order-1 and
  generic string coders cost ~2–3 bits/byte where gzip's LZ77 wins on long sequences; keep
  BGZF/gzip for SV VCFs or use a long-sequence-aware coder.
- Tests: 10 tests in `tests/vcf_tests.blood` (7 existing + 3 new: VCF2 indels/multi-sample/
  missing values + `encode_block_stats`, VCFR fallback on duplicate FORMAT keys, CLI
  enc/dec/bench/auto). E1 conformance 19/19 edges and payload fuzz 1,269/1,269 clean_fail were
  measured on the VCF1 build and were not rerun for VCF2.

**Native BED codec (`--codec bed`, BEDZ; Wave 2A)** on 7 real BED/BED.gz files (plain BED
round-trips byte-identically; `.bed.gz` input is stored decompressed and `dec` emits plain BED,
SHA-256 matching `gzip -dc` — logical lossless, not byte-identical `.bed.gz`):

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
  `hg001_calls.bed`. `--block-size 64M` gives 11,337,953 B (3 blocks) on GIAB BED and 10,508,312
  B (7 blocks) on pileup; 32 MiB default is within 0.02% / 0.18% of 64 MiB.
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
- Tests: 17 tests in `tests/bed_tests.blood` (12 ported + 5 new: registry/format mapping, codec
  dispatch, detection/range splitting, CLI plain+gzip enc/dec/auto/bench/info, CLI multi-block);
  selftest adds "bed codec round-trip" (11/11).

**Parquet table mode (`ontzip table enc|dec`, `tools/parquet_ontz.py`, PQTZ; Track R5)**:
generic lossless container on `.parquet` is a byte-identical STORE wrapper (+816…+1,264 B; zstd
-19 on the `.parquet` file is 0.02–0.34% smaller). Table mode (re-measured on final build
`2112a80` by the Wave 5A audit): FASTQ `gm24631_271` → ONTZ table auto FQZ4 single-block
**84,034,209 B** archive / **84,033,981 B** core (5.465 b/base; +7 B vs earlier docs; -11.3% vs
Parquet L19 94,730,381 default rg1; -22.6% vs tuned L3 108,640,898), PQTZ columnar 85,824,761 B
(-9.4%); SAM `demo_tumor.bam` → ONTZ table auto BAMZ no-ref **117,063,668 B** archive /
**117,063,008 B** core (4.090 b/base; -10.0% vs Parquet L19 130,076,336), with `--ref chr20.fna`
**109,755,205 B** archive / **109,754,545 B** core (3.815 b/base; -15.6% vs Parquet L19;
-0.06% vs CRAM v3.1 L9 109,816,467 B), PQTZ columnar no-ref 114,114,912 B (4.067 b/base;
-12.3% vs Parquet L19; best reference-free). Table equality + canonical hash match; E1 table
conformance PASS on `happy_200k.pqt0` (46,308,825 B → 2,679,370 B, 17.28x, edges 11/11).

**Joint run-level archive (experiment, rejected; Track R1)** on `plasmid_556.pod5` + matched
basecalls `plasmid_basecalls.fastq` (203 records, 15,383,355 B, 7,672,494 bases): best separate
sum 518,321,786 B (native pod5 514,970,977 + FQZ4 3,350,809); 10% target 466,489,607 B;
empirical cross-layer gain at most ~2.53 MB (0.49%; quality conditioned on signal 0.00623 b/base
= 5,976 B total; signal conditioned on bases 0.0094–0.0309 b/sample), joint projection 515.79 MB
— still 49.3 MB above target. Basecalls do not align to the pod5 signal at base level (held-out
R² negative/0.05–0.15; 5 pod5 UUIDs missing). Separate basecall baselines on
`plasmid_basecalls.fastq`: FQZ4 prototype 3,350,809 B (3.4938 b/base), SPRING 3,636,224 B
(3.7914), FQZ1 16M 3,658,610 B (3.8148), zstd -19 4,103,445 B, gzip -9 4,542,395 B; CoLoRd
segfaulted (exit 139, 0-byte output).

### Wave 3 codec results (2026-12-27)

**SCM3 + native pod5 SCM3 (W3-S1; `src/signal/scm3.blood`; `--codec signal-scm3` /
`--signal-mode scm3`; `--codec pod5` routes P5SG to SCM3)** — SCM2 predictor/config selection +
13-bit rANS + 4-lane SIMD decode with per-block selectable context granularity (modes 0=1080
SCM2 exact, 1=360, 2=240, 3=120, 4=540, 5=600; header byte 33 = ctx_mode); pod5 concatenates
all signal rows of a read into one ONTR record (164 → 86 signal blocks on plasmid), skips
fallback rows from the signal stream (stored only in P5FB), decodes with `min(threads,3)`
inflight when the header block size is large:

| Corpus / mode | Bytes | bits/sample | vs strongest baseline | Enc / Dec | Round-trip |
|---|---:|---:|---|---|---|
| **`plasmid_556.pod5` native pod5 SCM3** | **511,722,541** | **6.2583** | **-7.63% vs VBZ** (553,997,927), -7.56% vs FLAC -8 (553,602,435), -0.63% vs SEDG 8M (514,970,977) | 4T 18.86 s / 4T 4.54 s (1T 10.80 s); RSS 925 / 329 / 248 MB | PASS (byte-identical SHA-256) |
| `plasmid_556` SCM3 ONTR FIFO 8M (same signal, no container) | 511,419,166 | 6.2546 | -0.15% vs SCM1 (512,171,048), -0.10% vs SCM2 8M (511,935,331), -3.44% vs SFSH (529,660,416), -2.67% vs SDW1 (525,466,591), -0.54% vs SCM2 64M (514,184,105) | — | PASS |
| **`chrom_acc_576.pod5` native pod5 SCM3 8M (default)** | **230,175,242** | **6.5124** | **-5.97% vs VBZ** (244,780,185), -5.11% vs FLAC -8 (242,558,776), -0.03% vs SEDG 8M (230,234,889), -0.66% vs SCM2 8M (231,705,910) | 4T 12.10 s / 1T 4.98 s; RSS 378 / 31 MB | PASS (byte-identical SHA-256) |
| `chrom_acc_576.pod5` native pod5 SCM3 64M | 229,329,414 | 6.4885 | -6.31% vs VBZ, -5.45% vs FLAC -8, -0.39% vs SEDG 8M, -0.02% vs SCM2 64M (229,380,292) | 1T 32.13 s / 1T 5.22 s; RSS 526 / 182 MB | PASS (byte-identical SHA-256) |
| `signal_subset.ontr` SCM3 64M (2 blocks, mode 0) | 56,092,001 | 6.4942 | -0.32% vs SEDG 8M (56,273,581), -6.25% vs VBZ (59,830,803), -5.35% vs FLAC -8 (59,259,707); identical size to SCM2 64M | dec 1T 185 MB/s pre-v3; 345 MB/s v3 | PASS (SHA-256) |
| `signal_subset.ontr` SCM3 8M (16 blocks, modes {1:6, 3:8, 2:2}) | 56,307,718 | 6.5192 | — | dec 1T 166 MB/s pre-v3; 256 MB/s v3 | PASS (SHA-256) |

- Targets: `< 55 MB` / `6.35 b/s` on `signal_subset` **not met** (56.09 MB, 1.09 MB above
  target); `> 300 MB/s` 1T decode **met by the Wave 2D1 v3 kernel** on `signal_subset` (345 MB/s
  user at 64M, 0.40 s; 256 MB/s at 8M, 0.54 s) and near on plasmid POD5 (250–260 MB/s user at
  load ~8–22; best 299.5 MB/s at load ~12.6). The pre-v3 kernel measured 185 MB/s 64M / 166 MB/s
  8M. SCM3 8M decode loses ~14% vs 64M (~20% scalar tail chunks). MLX neural 256×256 MLP over 70 causal features: val
  6.4183 b/s vs SCM2 static table 6.4791 (-0.94%, -0.061 b/s) — far from 6.35 and ~1000x too
  slow for >300 MB/s decode; not integrated. MDN K=8 diverged (val NLL 6.99–7.95). Rejected:
  parametric residual models (Laplace 6.63269, Gaussian 6.60003, GenGauss 6.59210,
  TwoSideLaplace 6.59005 vs empirical 6.47708), Kalman predictor grid (6.48426 vs 6.48213),
  per-read predictor coordinate descent (6.48213 → 6.48113, -0.001 b/s), context refinements
  (valCE -0.004 b/s, overfit), tuned table estimates v2 (plasmid +9 KB worse, chrom -19/-55 KB
  better; reverted to v1).
- Caveats: pod5 container semantics changed without bumping `P5_VERSION` (ONTR records now
  per-read, fallback rows omitted from the signal stream; old containers with fallback rows
  fail cleanly on the new decoder, old containers without fallback rows still decode).
  `--codec signal-scm3` on ONTR defaults to 8M blocks; signal_subset is better at 64M; chrom
  pod5 is better at `--block-size 64M`. `--codec auto` on pod5 uses FAST (525,714,496 B)
  rather than MAX/SCM3 (511,722,541 B).

**Wave 2D1 — POD5 legacy zstd 1.5.0 + signal speed v3 kernel (2026-12-28)**

- **POD5 legacy zstd 1.5.0 byte-identity.** `hg002_paw71238_10.pod5` was written by pod5 0.2.7
  (MinKNOW 24.02.10) with zstd 1.5.0 level 1; zstd 1.5.1 rewrote the fast compressor, so the
  current zstd 1.5.7/1.6.0 path cannot reproduce its VBZ frames. Root vendors the zstd 1.5.0
  compression side (`third_party/zstd-1.5.0/`, 1.3 MB) with all symbols prefixed `zstd150_`
  (`src/ffi/zstd150_prefix.h`, `zstd150_lib.c`, `zstd150_common.c`); `src/ffi/zstd160_api.h`
  declares the current libzstd entry points so the vendored headers do not shadow the system
  `zstd.h`. `vbz_compress_bound` is the max of both bounds; `vbz_compress_into_ver` /
  `vbz_compress_le_into_ver` dispatch on version; new `vbz_compress_legacy_into` /
  `vbz_compress_legacy_le_into` encode with 1.5.0. The POD5 blob table entry `reserved` u16 now
  stores the VBZ version (0 = current, 1 = legacy 1.5.0); `parse_metadata` accepts `reserved <= 1`
  and old containers with `reserved == 0` remain valid. Decode recompresses with the matching
  version; rows matching neither version stay verbatim in `P5FB` (4 plasmid rows, 1,090,970 B).
  Fixture `tests/fixtures/pod5/tiny_legacy.pod5` (3 blobs: 2 current + 1 legacy, 1,388 samples)
  round-trips byte-exactly and re-encodes to identical container bytes.

| HG002 POD5 (`hg002_paw71238_10.pod5`, 479,362,680 B, 2,027 reads, 553,650,293 samples) | Bytes | Ratio | bits/sample | vs verbatim 480,002,959 | vs VBZ 478,084,019 | vs FLAC -8 474,217,583 | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---|
| native POD5 8 MiB (140 blocks) | **449,754,503** | 93.82% | 6.4988 | **-6.30%** (-30,248,456) | **-5.93%** (-28,329,516) | **-5.16%** (-24,463,080) | PASS (`cf1ea546…`) |
| native POD5 64 MiB (18 blocks) | **447,939,273** | 93.44% | 6.4725 | **-6.68%** (-32,063,686) | **-6.31%** (-30,144,746) | **-5.54%** (-26,278,310) | PASS (`cf1ea546…`) |

  Root containers are 20,280 B (8M) / 25,160 B (64M) smaller than the prototype (root blob
  entries are 20 B vs 24 B). Encode 4T: 8M 29.36 s real / 63.89 s user / RSS 605 MB; 64M 68.22 s
  real / 63.90 s user / RSS 720 MB. Decode 4T: 8M 2.58 s real / 4.76 s user / RSS 81 MB; 64M
  2.91 s real / 4.28 s user / RSS 347 MB. Decode 1T 64M: 9.21 s real / 6.30 s user / RSS 1.61 GB
  with the 16-block window; the 256 MB raw batch cap (below) bounds it to 1.15 GB and is ~15%
  faster on this file (4.78–5.08 s user, 16.7–17.4B cycles vs 19.7–19.8B uncapped).

- **Signal speed v3 kernel + cross-block chunk pooling.** `src/ffi/scm_kernel.c` now carries the
  v3.2 mixed-mode SCM3 kernels (per-lane mode constants, per-chunk `comp_end`/`ctx_off`,
  eliminated `thr`/`agb` state, precomputed `tlo`/`thi`, shared lvb thresholds, `load32` for
  `wb`/extra bits, `pv` via `vshrq_n_u32`, `clen2 = ce - 2`; 482 instructions / 8 lanes, 51
  spills) plus the C table parser `s3_read_tables_c` (bit-exact port of the Blood parser).
  `src/signal/scm3.blood` wires the parser and the v3 kernels; `src/signal/scm2.blood` switches
  its fast path to the same v3 kernels with `ctx_mode=0`. The 1T POD5 decode path
  (`src/pod5/container.blood`) pools up to 16 consecutive P5SG/SCM3 blocks (or 256 MB raw,
  whichever comes first) into one padded SCM3 buffer and calls `scm3.decode_batch` once per
  batch; `pooled_comp`/`pooled_out` are reused across batches. `src/ffi/pod5_reader.c` adds the
  16-sample NEON VBZ loop and thread-local `ZSTD_CCtx` reuse for the current path. A portable
  scalar fallback in `scm_kernel.c` implements the same v2/v3/v3s semantics for non-aarch64
  targets, so the static x86-64 Linux build compiles and decodes correctly (x86-64 runtime
  verified via GitHub Actions run 52866886525, 2026-12-31, after the Wave 8R scalar-path
  fixes: legacy conformance 49/49).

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

**FQZ5 high-coverage overlap/consensus FASTQ codec (A1; `--codec fastq-cons`, alias `fqz5`,
container `CODEC_FASTQ` + mode 200, payload magic `FQZ5`; `src/fastq/cons_{codec,hdr,seq,qual}.blood`)**:
tokenized `key=value` header schema with per-column modes (UUID_EQ, UUID_EQ_EXC, UUID, INT, TS,
DICT, RAW), packed sequence lengths, UUID bit packing (122 bits v4 / 126 bits variant-2); raw
SMix context-mixing DNA coder (9 contexts: orders 4, 6, 8, 9, 10, 12, 14, 16 + match; logistic
mixer + APM selected by `(node, prev_base, match_length_bucket)`; `SM_LIMIT=4096`,
`SM_WSHIFT=11`, APM rate 4 / weight 1/2; SMix state shared sequentially across blocks; contig/
diff path disabled); QMix adaptive bit-tree quality coder for K≤89 (6-bit tree K≤64, 7-bit
otherwise, 8 context models, delta mapping `q=(qraw-p1+K)%K`, reverse-order coding, WM=15, AC=0,
QHASH_BITS=18, QLIMIT=1024, WSHIFT=14, APM_W=2, APM_RATE=6; fallback to `ovl.encode_qual` for
K>89). Non-conforming blocks fall back losslessly to FQZ1/FQZ3/FQZ4; default block 64 MiB:

| Corpus | Raw | gzip -9 | zstd -19 | zstd -22 | SPRING | CoLoRd | FQZ3 | **FQZ5** |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `bact_16s_barcode05.fastq` | 1,039,248,644 | 503,139,831 | 401,314,967 | 357,919,194 | 348,765,696 | 310,677,572 | 351,038,892 | **304,824,907** (4.757 b/b, 3.409x) |
| `zymo_gut_200k.fastq.gz` | 711,760,223 | 273,403,797 | 214,795,549 | 209,193,546 | 207,489,536 (FAIL header) | 183,765,527 | 186,081,966 | **168,120,059** (4.234 b/b, 4.234x) |

- 16S: **-1.88% vs CoLoRd**, -12.60% vs SPRING, -13.16% vs FQZ3, -24.04% vs zstd -19, -39.42%
  vs gzip -9; enc 268.97 s (3.86 MB/s raw, RSS 1.43 GB), dec 262.61 s (3.96 MB/s, RSS 1.14 GB);
  SHA-256 match. Zymo: **-8.51% vs CoLoRd**, -18.97% vs SPRING, -9.65% vs FQZ3, -21.73% vs
  zstd -19, -38.51% vs gzip -9; enc 149.99 s (4.75 MB/s raw, RSS 1.16 GB), dec 131.66 s
  (5.41 MB/s, RSS 1.08 GB); SHA-256 match. 64 MiB slices: 16S 20,037,634 vs CoLoRd 21,609,325
  (-7.3%); Zymo 15,958,446 vs CoLoRd 17,372,882 (-8.1%). Honest gap: 15–35% below-CoLoRd target
  **not reached** on full corpora; quality is the floor (~251 MB of the 305 MB 16S output,
  ~3.9 bits/qual; DNA ~50 MB; CoLoRd 64M breakdown DNA 4.02 MB / qual 17.11 MB / hdr 0.47 MB;
  FQZ5 wins DNA and header, remaining gap is the neural/context quality model). A1 final
  binary 3,287,779 B sha256 `79dc1abd…`; root gates test 180/180, selftest 10/10 (current tree
  rebuilt by W3-B1 to 3,304,275 B sha256 `a3fb584c…`).

**FQZ9 neural-quality FASTQ codec (Wave 2G3; `--codec fastq-nn`, alias `fqz9`, container
`CODEC_FASTQ_NN = 12`, format `FORMAT_FASTQ = 2`, payload magic `FQZ9`; `src/fastq/nn_codec.blood`,
`src/ffi/fqz9_qual.c` + `model.h`/`featstate.h`/`rc.h`/`fqz9_model.h`)**:
whole-file archive: magic `FQZ9`; v1 (default) has version 1, varints `raw_len`, `n_reads`,
`total_bases`, `hdr_len`, `seq_len`, `qual_len`, `model_len`, then the FASTQ header section
(flags byte bit 0 all-plus, bit 1 legacy tokenized, bit 2 structured typed-column, bit 3
raw-zstd UUID-header fallback; see the Wave 15D section below), the FQZ5 raw SMix sequence
section, the learned quality section, and the model section `[u32 raw_len LE][zstd -19 frame]`. v2 (`--random-access`/`--chunk-bases`/`--index`)
has version 2, varints `raw_len`, `n_reads`, `total_bases`, `n_chunks`, `model_len`, then the
model section once, a chunk table (`n_chunks` × 48 B: `first_read`, `n_reads`, `raw_off`,
`raw_len`, `body_off`, `body_len`), and independent chunk bodies (each a v1-style body with
fresh SMix/range-coder state; default target 1,048,576 bases per chunk, at least one read per
chunk). v3 (Wave 15A, opt-in `enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`) has
version 3: magic `FQZ9`, version 3, varints `raw_len`, `n_reads`, `total_bases`, `hdr_len`,
`seq_len`, `qual_len`, `model_len`, `meta_len`, then byte `ok_order` (12), byte `flags` (bit 0 =
header mode: 0 = the same FASTQ header section as v1/v2 — structured typed-column, legacy
tokenized, or raw-zstd UUID-header fallback; 1 = zstd-19 raw header fallback `[varint
hdr_raw_len][zstd frame]` of `@header\n` lines for non-UUID headers), the
FRF1 reference metadata `[4 "FRF1"][32 SHA-256 of the reference FASTA file][u32 n_contigs
LE][per contig u32 name_len LE + name bytes + u64 contig_len LE]`, then `hdr_sec`, `seq_sec`
(B10 reference-relative range-coded sequence section driven by the PAF `cs:Z:` short tags;
order-12 models; `src/ffi/fqz_ref.c` + `fqz_ref_rc.h`), `qual_sec` (the same FQZ10 neural
quality section/model as v1/v2), and `model_sec` (embedded int8 model). Reference handling:
`--paf` is an external `minimap2 -x map-ont -c --cs=short --secondary=no` PAF (no minimap2
invocation inside ontzip); PAF lines map by the first FASTQ header token; `tp:A:S` secondary
and `tp:A:I`/`i` lines are dropped, remaining primary/supplementary alignments are sorted by
`qs` ascending / `qe` descending; reads without PAF lines are unmapped; reads must be
uppercase ACGT and plus lines exactly `+`. The encoder loads and hashes the reference once,
records the reference contig table and full-file SHA-256, and verifies every PAF `cs:Z:` match
run and mismatch reference base against the actual reference FASTA before emitting `seq_sec`;
stale/false match runs, mismatch reference bases that disagree with the reference, and
identical-base mismatches (`*AA`/`*aa`, which have no valid mismatch symbol) are rejected with
`fastq-nn reference alignment PAF`, so accepted v3 archives decode exactly to the input.
Decode requires the reference FASTA (`--ref`), uses `<ref>.fai` if present (otherwise scans
the FASTA), verifies the contig table and then the full-file SHA-256 before decoding. v3
archives are sequential-only (`--random-access`/`--chunk-bases` rejected with `--ref`); `dec`, `info --deep`, `verify`, `index build`, `get-record`, `get-read`, and
`get-range` require `--ref` and fall back to full-archive decode. Old binaries reject v3
cleanly (`CodecError.BadVersion { version: 3 }`). Measured on GRCh38 no-alt (`.fna`
3,144,230,986 B sha256 `9cce8b92…`, 195 contigs; `minimap2 -x map-ont -t 4 -c --cs=short
--secondary=no`): gm24631 `54,253,769 B` (7 blocks, 3.5285 b/base, -29.01% vs FQZ10
76,418,655 B; seq section 2,865,921 B byte-identical to B10 `gm24631.b10`; enc 31.71 s /
168.15 s user / 644,513,792 B RSS, dec 31.88 s / 167.51 s user / 652,558,336 B RSS; decoded
SHA-256 `417e1b94…` = source); hg002 `4,146,680 B` (1 block, 6.1847 b/base; seq 343,574 B
byte-identical to B10; enc 8.49 s / 12.83 s user / 211,386,368 B RSS, dec 8.56 s / 12.78 s
user / 181,141,504 B RSS; decoded SHA-256 `03a16671…` = source). Quality coder: int8
embedding-MLP over 160 causal features
(hidden 192, 2 layers; dim2n embeddings D=560 for the 114-feature fast2 preset, D=578 for the
134-feature fast2x2 preset; 6-bit per-table embedding quantization, weights 8-bit), 64-bit range
coder with 20-bit frequency totals (`QTOT = 1<<20`), alphabet-general K symbols; the encoder
splits reads into T groups (T = 1..255, stored in the archive) with independent range-coded
streams; T≤16 uses the canonical contiguous balanced split, T>16 uses a deterministic
longest-processing-time read assignment, and decode uses the stored T. On Apple SME hosts with
an eligible model (2×192 MLP, `Dpad` 4..640 multiple of 4) and inputs of at least 262,144 bases
and 64 reads, encode uses the SME batch-16 MLP path with T = 16 × min(12, 2 × clamp(threads,1,16))
capped to `floor(n_reads/16)×16` and 255 (minimum 64): default `--threads 4` → T=128 (8
workers), `--threads 6+` → T=192 (12 workers), `--threads 2` → T=64, `--threads 1` → canonical
T=1. Non-SME hosts, ineligible models, and small inputs keep T = clamp(threads,1,16) capped to
the read count (default 4 → T=4, byte-identical old archives). Decode parses T=1..255 and uses
the SME batch path when T≥64 (or `ONTZIP_SME_T` forces a stream count) on SME hosts with an
eligible model, else the canonical NEON/scalar fallback (T≤16 split pipeline; T>16 LPT +
unsplit dynamic jobs). `ONTZIP_SME=0` disables the SME path on encode and decode;
`ONTZIP_SME_T=N` (16..255) forces a stream count for experiments/tests. The default model is
`models/gm_fast2_dim2n_h192_all.bin` embedded in C (`src/ffi/fqz9_model.h`, 503,093 B raw);
`--model` overrides with `models/zymo_fast2_dim2n_h192_all.bin` or
`models/16s_fast2x2_h192_all.bin`; FQZ8 fast2 models (same FQ8M format) remain loadable. Model
container is zstd -19 (no liblzma dependency): gm 342,289 B vs xz 338,412 (+3,877), zymo
327,147 vs 324,768 (+2,379), 16s 325,421 vs 320,372 (+5,049). Container mapping A: ONTZ file
header codec 12, blocks are `CODEC_STORE` chunks of the archive (chunk size = `block_size`,
default 8 MiB), flags 0, `raw_len = comp_len = chunk len`, `raw_crc32c = comp_crc32c =
CRC32C(chunk)`, `raw_xxh64 = XXH64(chunk)`, footer index; decode concatenates the STORE chunks
into the archive and decodes the FASTQ. Whole-file in memory; measured peak RSS: gm
1.29 GB (1,292,320,768 B) enc / 0.91 GB (914,046,976 B) dec, zymo 3.93 GB (3,925,458,944 B) / 2.34 GB (2,339,258,368 B), 16S
4.42 GB (4,420,730,880 B) / 3.13 GB (3,130,064,896 B). Limits: 4-line FASTQ with UUID header (`@<uuid36> key=value ...`),
plus line exactly `+`, non-empty sequences, `raw_len <= 0xFFFFFFFF`, `total_bases <= 0xFFFFFFFF`,
quality bytes inside the model alphabet (gm 34..121 plus 123; zymo/16s 34..83); gzip input
rejected (pipe `gzip -dc`); `--ref` without `--paf` rejected (`--ref --paf` selects v3, see
above; v1/v2 require UUID headers, and their header section uses the structured typed-column
codec when smaller than the legacy tokenized codec, with a raw-zstd UUID-header fallback for
heterogeneous schemas such as hg002); v1 archives are
sequential-only (decode supported; `index build`/`get-record`/`get-range` fall back to
full-archive decode); v3 archives are sequential-only and require `--ref` for decode/verify/
info --deep/index/get-*; v2
chunked archives support `index build` (chunk headers only), `get-record`, `get-read`, and
`get-range` by decoding only overlapping chunks; `verify` verifies the STORE chunks then
decodes the archive (`raw_bytes` = decoded FASTQ length); `info --deep` decodes the archive for FASTQ `records`/`bases`, reports
`format.payload_magic=FQZ9`, and `codec_counts.fastq_nn` counts block codec 12 (mapping A
blocks are STORE, so `store=N`, `fastq_nn=0`). FQZ6 archives decode (decode-only; embedded
model, no external model file needed); legacy VCF1/VCF2, BEDZ v1, and BAMZ v2/v3 payloads also
decode (decode-only). See `docs/COMPATIBILITY.md` for the full matrix and policy.

| Corpus | Raw | FQZ5 | CoLoRd | SPRING | **FQZ9** |
|---|---:|---:|---:|---:|---:|
| `gm24631_271.fastq.gz` | 246,637,171 | 81,856,090 | — | 85,078,528 | **77,103,847** (5.0144 b/b, 3.199x) |
| `zymo_gut_200k.fastq.gz` | 711,760,223 | 168,120,059 | 183,765,606 | 207,489,536 | **155,630,021** (3.9190 b/b, 4.573x) |
| `bact_16s_barcode05.fastq` | 1,039,248,644 | 304,824,907 | 310,677,652 | 348,765,696 | **287,299,511** (4.4838 b/b, 3.617x) |

- gm: **-5.81% vs FQZ5**, -9.37% vs SPRING, -22.00% vs zstd -19, -30.81% vs gzip -9; 10 blocks;
  enc 256.6 s (0.961 MB/s raw, RSS 1.29 GB (1,292,320,768 B)), dec 230.3 s
  (1.071 MB/s, RSS 0.91 GB (914,046,976 B)); SHA-256 `417e1b94…` match; `verify` 10/10,
  `info --deep` 3,886 records / 123,012,560 bases.
- zymo: **-7.43% vs FQZ5**, -15.31% vs CoLoRd, -24.99% vs SPRING, -27.55% vs zstd -19,
  -43.08% vs gzip -9; 19 blocks; enc 545.6 s (1.305 MB/s raw, RSS
  3.93 GB (3,925,458,944 B)), dec 505.8 s (1.407 MB/s, RSS 2.34 GB (2,339,258,368 B));
  SHA-256 `4fb5bda6…` match; `verify` 19/19 (raw_bytes 711,760,223).
- 16S: **-5.75% vs FQZ5**, -7.52% vs CoLoRd, -17.62% vs SPRING, -28.41% vs zstd -19, -42.90%
  vs gzip -9; 35 blocks; enc 1049.3 s (0.990 MB/s raw, RSS 4.42 GB (4,420,730,880 B)),
  dec 934.2 s (1.112 MB/s, RSS 3.13 GB (3,130,064,896 B)); SHA-256 `d8ea3349…` match;
  `verify` 35/35 (raw_bytes 1,039,248,644).
- Archive section breakdown (root zstd model container): gm hdr 105,838 + seq 25,718,840 +
  qual 50,936,159 (3.3126 b/q) + model 342,293 + 29 overhead = 77,103,159 B archive; zymo
  5,286,385 + 12,005,530 + 138,009,658 (3.4753 b/q) + 327,151 + 33 = 155,628,757 B; 16S
  5,813,187 + 48,119,048 + 233,039,530 (3.6370 b/q) + 325,425 + 33 = 287,297,223 B. Root ONTZ
  containers add 48 + 64 × blocks bytes (688 / 1,264 / 2,288 B). The handoff xz-model archives
  were 77,099,282 / 155,626,378 / 287,292,174 B; the zstd model container adds 3,877 / 2,379 /
  5,049 B. The FQZ9 FFI ops extend the existing `ontzip.bam.zstd.ZstdC` service rather than
  adding a new service to every `needs`/`provide` list.

**Wave 6A FQZ10 update (2026-12-29; `experiments/fqz10/RESULTS.md`, `docs/BENCHMARKS.md`
§Wave 6A):** the FQZ9 archive magic/version stays `FQZ9` v1/v2. New sequence sections write
`flags = 5` (`DICT_FLAG_SMIX2 = 4`, empty dict) and use the 19-context SMix2 coder (exact
c4,c6,c8,c9,c10,c12,c5,c7,c11,c3,c2,c1; hashed c14,c16,c13h; match 16-base 2^26, match2
12-base 2^24, match3 6-base 2^22, position-in-read; Laplace-1 prior, count limit 28, mixer
shift 12, APM shift 6, blend 3:1). Old FQZ9 sections (`flags` 1/2) decode through the old
9-context SMix path. The model section is `[u32 raw_len|0x80000000][LZMA_Alone preset 6]`
(`src/ffi/fqz10_lzma.c`; legacy zstd -19 sections decode when bit 31 is clear). Current
containers: gm 76,417,107 B (archive 76,416,419: hdr 105,838 + seq 25,036,097 + qual
50,936,159 + model 338,296 + 29; -0.891% vs FQZ9, 84,299 B above the -1.0% target),
zymo 155,009,073 B (-0.399%; seq 11,387,122 + model 324,611), 16S 270,169,721 B (-5.962%;
seq 30,994,521 + model 320,290). Peak RSS rises to gm 1.37 GB enc, zymo 2.04 GB, 16S
2.63 GB (SMix2 tables); old FQZ9 binaries do not decode new SMIX2 archives.

**Learned FASTQ quality model (R3; experiment `experiments/r3-learned/`, not integrated)** on
`gm24631_271.fastq.gz` (3,886 reads, 123,012,560 bases, 246,637,171 raw B; SHA-256
`417e1b94…`): **77,826,106 B** vs FQZ4 81,940,062 (-5.021%, 16,953 B below the exact 5%
threshold 77,843,059; below the 78 MB target; -8.5% vs SPRING 85,078,528). Breakdown: hdr
95,263 B, seq 25,872,482 B (1.6826 b/b), qual 51,465,767 B (3.3470 b/q vs FQZ4 3.6401;
-4,506,512 B / -8.05%), model 392,560 B (xz -9e of 467,440 B), container 34 B. Model
`m_seq3_h320c`: embedding MLP over 87 causal features, hidden 320, 2 layers, 30k + 10k + 10k
fine-tune steps, int8 quantized; held-out (read_id % 5 == 0, 500k positions) 3.3443 b/q
float32, 3.3452 quantized. Quality coder: 89-symbol softmax → exp table → 65536-total frequency
range coder (QTOT=65536; 4096-total cost 0.015 b/q = 0.23 MB). Sequence FQZ4 SMix port bit-exact
25,872,482 B; header FQZ4 header coder port bit-exact 95,263 B. Speed 1T: encode 619.04 s
(597.76 s user) = 0.40 MB/s, decode 651.39 s = 0.38 MB/s; peak RSS 693,731,328 B enc /
496,795,648 B dec (h256 ~25% faster: enc 494 s, dec 479 s). MLX/Metal training ~15 min. Earlier
variants: `m_seq3_big` (h256, 20k steps, QTOT=4096) 78,302,577 B (-4.44%); `m_seq3_h320` (30k
steps) 77,854,286 B (-4.986%, 11,227 B above the 5% threshold).

**Performance/SIMD push (W3-P1)**:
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
  `--ref chr20.fna`): dec 1T **1.68 s user / 1.72 s real = 227 / 222 MB/s** (old bench 22.0
  MB/s ≈ 10x); dec 4T **0.67 s real = 570 MB/s**; enc 1T 7.36 s user / 7.43 s real = 51.9 /
  51.4 MB/s; enc 4T 2.55 s real = 149.8 MB/s. Peak RSS: enc 1T 451 MB, enc 4T 792 MB, dec 1T
  313 MB, dec 4T 841 MB.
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
  decoded `b647f6ca…` for both block sizes. Wave 2D1 replaces the fast path with the v3
  8-lane/4-lane state-resume kernels (shared with SCM3): `signal_subset` 64M 1T 0.40 s user =
  345 MB/s, 4.757B instructions (1.063× fewer than the v6 kernel's 5.056B); 4T 0.43 s user; see
  the Wave 2D1 section. Gap: loop is ~658 instructions per 4 samples
  (register spills of st/p/bp, `fmov` lane extracts, 8-way unrolled branchy symbol search);
  300 MB/s needs a structural rewrite, not micro-tweaks (rejected: inline slow lookup, p+bp
  packing, ctx mask removal, sub-slice store, clut_fc u32/shift2/shift3, w_v clamp, lvb tree,
  --no-hoist, per-lane by).
- **FQZ4 v2 seq decode**: 1T 110.6 MB/s user / 109.6 real on gm24631 32M (86,705,711 B),
  133.8/132.8 MB/s on zymo 32M (185,447,162 B); target >150 MB/s 1T **not met**.

**BAMZ v2 (`--codec bam2`, codec id 7; `src/bam/v2.blood`, `src/ffi/bamz2.c` + headers + embedded
model; experiment package `experiments/bam-v2/`; W3-B1)** — learned quality model + aux/MM/ML
specialization:

| Corpus | Raw BAM | Bases | **ONTZ bam2** (root CLI container) | bits/base | QUAL bytes | bits/q | vs CRAM v3.1 | vs CRAM -9 | vs v1 range | vs BGZF |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `demo_tumor.bam` (chr20.fna) | 382,070,490 | 224,492,945 | **96,243,396** (C CLI 96,242,720) | 3.4297 | 85,798,977 | 3.0575 | **-12.67%** | -12.36% | -10.09% | 2.157x |
| `demo_normal.bam` (chr20.fna) | 163,501,549 | 97,084,611 | **43,297,186** (C CLI 43,297,627) | 3.5678 | 38,761,973 | 3.1941 | **-10.18%** | -9.89% | -8.70% | 2.079x |
| `demo.bam` (demo.fasta) | 128,498,002 | 71,426,197 | **35,435,672** (C CLI 35,433,912) | 3.9687 | 30,729,032 | 3.4418 | **-34.30%** | -34.05% | -8.82% | 1.975x |

- Targets: tumor <99 MB (96.24 MB, -12.67% vs CRAM 110,211,169), normal <44 MB (43.30 MB,
  -10.18% vs CRAM 48,205,626), demo <36 MB (35.43 MB, -34.30% vs CRAM 53,936,768) — all pass.
  SHA-256 round-trip (raw BAM, `gzip -dc` vs decoded, both C CLI and root CLI): tumor
  `a1258890…`, normal `656f95f8…`, demo `cdb6ed56…`.
- Model `m_s1p8s2`: 111-feature MLP, hidden 256×2 (533,931 params), int8-quantized to 564,912 B
  (`model_final.bamq`, embedded as `src/ffi/bamz2_model.h`). Trained 30k steps on
  stride-1/pstride-8 features from all records (tumor 28.07M + normal 12.14M + demo 8.93M =
  49.1M positions). Held-out test bits/q (records i%5==0): tumor 3.0554, normal 3.1858, demo
  3.3625; quantized vs float loss 0.0011 b/q.
- What changed: strand-aware `flagb` feature (card 8: primary/secondary/supplementary/other ×
  forward/reverse) — biggest QUAL win (-0.048 to -0.057 b/q); soft-clip literal stream moved out
  of the range coder into a 4-bit-packed zstd -19 stream inside the SEQ section (demo SEQ 3.17
  MB → 1.42 MB; 0.60 b/base vs 1.9 b/base order-2 range coder); MM/ML fixes (explicit `nparts`
  in the MM struct stream, raw MM tags count parts like the encoder pre-pass, `prev_mm_deltas`
  growable, ML split uses parts seen before ML and the 2 mode bytes ml1/mlx/ml2/mlraw);
  match-flag context extended to (prev_mm, prev2_mm, prev_indel, ref_base) — 32 contexts (SEQ
  -2.0% on normal); QUAL frequency precision 4096 → 16384 (14-bit) and CIGAR escape lengths
  coded as 5-bit bitlen tree + raw mantissa (tumor CIGAR 2.62 MB → 1.88 MB); new model trained
  on all records (pstride=8).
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

**Conformance + red-team final (E1)**: **97 entries across 48 experiments and 15 corpora, all
PASS, 0 failures, 0 crashes/leaks, 100% SHA-256 bit-exact**. The run started on `build/ontzip`
sha256 `03a1caf3…` (04:26:39Z; 45 entries); W3-B1 rebuilt `build/ontzip` to `76d9c192…`
(3,287,779 B, 04:51:14Z) mid-run (46 entries); after the bam2 fixes, 6 bam2 rows were added on
`a3fb584c…` (3,304,275 B, 06:07:02Z). The leaderboard header lists all three shas and the
per-entry `build_sha256` in `results.json` attributes every row. Red team (`run_redteam.py
--group all`): **1059 ok, 305 clean_fail, 69 accepted_invalid, 0 trap, 0 crash, 0 timeout, 0
silent_corruption, 0 wrong_roundtrip** (signal 224/30/8 incl. `signal-scm2`; fastq 249/14/20
incl. `fastq-cons`; pod5 52/13/3; bam 164/59/9 (bam v1 97/32/2 + bam2 67/27/7); vcf 104/2/4;
ref 97/28/3; container 16/134/22; raw 147 ok; cli 6 ok / 25 clean_fail). Fuzzers: **21,885
mutations on the final build, 0 serious findings** (`fuzz_pod5.py --quick` 1,221 file + 1,057
payload; `fuzz_bam.py --quick` 2,075 file + 553 payload; `fuzz_bam.py --codec bam2 --quick`
2,075 file + 509 payload; `fuzz_ref.py --quick` 2,147 pair + 527 payload; `fuzz_table.py
--quick` 1,664; `fuzz_codec_payloads.py` pod5 2,853, bam 1,454, bam2 1,343, fastq-cons 1,454,
signal-scm2 1,453, vcf 1,500).

### FASTQ entropy analysis (measured on the full corpus)

- 3,886 records; mean read length 31,655 bp; bases A 29.59%, T 29.59%, C 20.43%, G 20.39%
  (H0 = 1.9755 bits/base).
- Homopolymer runs: 28.2% of runs > 1; 49.6% of bases lie in runs > 1; mean run 1.426.
- Base conditional entropy: order1 1.932, order2 1.922, order3 1.917, order4 1.908, order5 1.894,
  order6 1.868 bits/base; held-out order-8 1.8170, order-10 1.7634; brotli q11 lw30 1.6943;
  xz -9e 1.7486; zstd -19 1.8260 (no newlines).
- Quality: ASCII 34..123 (89 distinct values), mean 64.1; H0 = 5.161 bits/qual.
- Quality conditional entropy: H(q|prev) 3.76; H(q|prev,hp) 3.738; H(q|prev,hp,pos) 3.737;
  H(q|prev1,prev2) 3.705 bits/qual; held-out order-2 3.7134; best single context
  `prev1,prev2,base,hp8` 3.6801; context mixing 3.6418; bidirectional H(q|prev1,next1) 3.1415
  (not causally achievable).
- Header template: `@<uuid> runid=<40hex> sampleid=no_sample read=<int> ch=<int> start_time=<ISO8601>`;
  header floor H_MM 74,937 B / range 78,575 B; lengths H_MM 5,974 B / log2 range 8,352 B.
- Quality run-length: mean run 1.29, 20.2% runs > 1; H(runlen)=0.981 bits/run, H(val)=5.158
  bits/run (RLE loses vs order-2).

### Signal physics (measured on subset)

- Noise σ per read (robust median |d2| estimate): ~9.44–17.82 ADC counts (median 11.53); quiet
  16-sample windows reach std ~7.7–9.2 (p5–p10), median window std 33.2 (steps/drift dominate).
- Dwells ~10–50 samples; steps 30–200 counts; slow drift within long dwells; noise nearly white
  (diff autocorr lag1 ~ ±0.1).
- Simple causal predictors (EWMA/Kalman with step reset) give residual H0 ≈ 6.64–6.70 bits/sample;
  oracle dwell-mean segmentation H0 ≈ 6.17 bits/sample (k=3.0). The gap to the noise floor
  (0.5·log2(2πeσ²) ≈ 5.7 bits at σ=12.5) is the target for better segmentation/context modeling.
- ADC has a real period-4/8/16 comb in absolute value (mod 4 residue 3 = 32.08%, mod 8 residue 7
  = 17.9%, mod 16 H=3.9709); causal gain only 0.0045–0.0133 bits/sample, smaller than table
  overhead (+634 KB over 16 blocks) — rejected.

### Wave 2E — BAMZ v4 and SF neural signal codec results (2026-12-28)

**BAMZ v4 (`--codec bam2`, codec ID 7, payload `BAMZ` version 4, `B4` container)** — ported the
handoff C codec (`src/ffi/bamz2.c`, `bamz2_common.h`, `bamz2_bam.h`, `bamz2_feat.h`,
`bamz2_model.h` 1,134,384 B; 640×2 int8 MLP quality model, 111 v2fix features) and rewrote
`src/bam/v2.blood` for the B4 container: `B4` + `nblocks` u32 + per block `[raw_len u32,
comp_len u32, payload]`; block 0 payload embeds the global section after header/ref
(`PFLAG_GLOBAL = 8`, `nblocks` in header reserved u16 at offset 6, `u32 glen` + global
section); global section = `u32 5` + five AUX streams `[total, clen, method, bytes,
lens[nblocks]]` + dedupe plan `[n_plan, raw_len, clen, method, bytes]` (`AUX_GLOBAL_METHOD =
5`). ONTZ outer container keeps codec ID 7, 40-byte block headers, and the `OIDX` footer. C
selftest on handoff `sample.bam` matches exactly (51,475 raw -> 11,837 B, 1 block); multi-block
4096/1024 block-size round-trips match. Root CLI (8 MiB blocks, 4T, host load 25–35):

| Corpus | Raw BAM | Bases | **ONTZ bam2 v4 (8 MiB)** | bits/base | vs CRAM v3.1 | vs BAMZ v3 | Enc s | Dec s | Decoded SHA-256 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| `demo_tumor.bam` (chr20.fna) | 382,070,490 | 224,492,945 | **93,540,363** (12 blocks) | 3.3334 | **-15.13%** | **-1.55%** | 1335 | 1023 | `a1258890…` ✓ |
| `demo_normal.bam` (chr20.fna) | 163,501,549 | 97,084,611 | 42,464,759 (handoff 32M ref) | — | — | — | — | — | `656f95f8…` |
| `demo.bam` (demo.fasta) | 128,498,002 | 71,426,197 | 31,230,367 (handoff 32M ref) | — | — | — | — | — | `cdb6ed56…` |

- Tumor decode: 1,023.1 s (0.3734 MB/s) -> 382,070,490 B uncompressed BAM, SHA-256
  `a125889076873e9a212d0188724067cdbbc0581a9ea3b191a9a7712e0445981c` matches the handoff
  target; `samtools view` SHA-256 `6dfe71de…` matches the original BGZF input (207,601,904 B).
  Root 8 MiB tumor container is **+714 B larger** than the 32 MB-block handoff reference
  (93,539,649 B; 12 vs 4 blocks; global AUX section identical; the earlier "102 B smaller"
  claim was an arithmetic error, corrected in Wave 2E/Wave 2H2b). Normal/demo were not rerun on
  root; handoff 32 MB-block reference sizes/SHAs are listed above.
- `decode_block_public` decodes block 0 only; multi-block containers decode via
  `decode_block_with_global`/`decode_container_raw` (block 0 global AUX + cross-block dedup;
  blocks > 0 decode standalone by reading block 0 plus any primary blocks they reference; Wave
  5F). Legacy BAMZ v2/v3 payloads decode (decode-only)
alongside v4. Guarded the
  unused handoff CLI/selftest block in `src/ffi/bamz2.c` behind `#if defined(BAMZ2_CLI) &&
  !defined(BAMZ2_LIB)` (and `<zlib.h>` behind `#ifdef BAMZ2_CLI`) so the static Linux build
  needs no zlib headers.

**SF neural signal codec (`--codec signal-sf`, codec ID 13)** — ported `src/ffi/sf_{common,
s2_consts,pred,feat,codec,api,api_impl,block_impl,lzma}.{c,h}` from the handoff prototype and
added ONTR (`SF01`) and POD5 (`P5MD` v1/v2 + `SFMD` v3 + `SFEB` + `P5SG` v1/v2 + `P5FB`)
containers with ONTZ codec 13 framing, header/block/footer CRC32C + raw XXH64 verification, and
embedded model (decode needs no `--model`). v3 codec changes: NF 128 features (104..127),
QAT-pf per-feature input scales (`inv_s_in` per feature when any feature `s_in` differs from
1/16, else 16.0), fullW output-layer online adapter (`AdaptState.W`, `ad_lr_w_x1e9`,
`ad_group_mode`, no basis file), static 144×8 uint16 eb table (2304 B, trained on the corpus,
range-coded eb bits), vendored LZMA SDK model compression (codec 2 = LZMA_Alone: 5-byte props +
8-byte LE uncompressed size + stream; codec 0 raw, codec 1 zstd-19), P5SG version 2 compressed
SFB1 header (zstd-19 when smaller; decoder accepts v1/v2), 16-bit h3 output layer K=2 for
h3>0 models (h3==0 keeps int8 output layer), bias modes 17..23, and SF01 version 2 (36-byte
header with `ad_lr_w_x1e9` at 28 and `ad_group_mode` i8 at 32) / SFMD version 3 (32-byte header
with the same fields at 24/28). Decoders accept SF01 v1/v2, SFMD v1/v2/v3, model codecs 0/1/2,
and P5SG v1/v2. Models in `src/signal/sf/models/`: `model_fast64.sfm` (45,904 B raw / 35,915 B
stored), `model_plasmid_qat384.sfm` (442,704 / 192,661), `model_ss_128.sfm` (78,424 / 57,030),
`model_chrom_128.sfm` (84,216 / 61,148), `model_plasmid_v3.sfm` (452,016 / 270,750; SFM3
nf=128 h=384,384,384 with per-feature `s_in`). Blood wrappers: `src/signal/sf/sf.blood` (FFI
calls on the existing `ScmC` service), `src/signal/sf/codec.blood` (`decode_into` for SF01 block
0), `src/signal/sf/container.blood` (encode/decode with atomic temp+rename, format detection,
`info_file`, streaming `files_equal`). CLI: `--model`, `--sf-lr`, `--sf-decay`,
`--sf-bias-mode`, `--sf-ad-lr-w`, `--sf-ad-group-mode` on `enc`/`bench`; `signal-sf`/`sf` codec
alias; `info` prints SF metadata (including `ad_lr_w_x1e9`/`ad_group_mode`) and `--json`,
`info --deep` rejected (exit 2); `bench` encodes 1T and NT, checks container byte-identity,
decodes both, verifies round-trip. `FileCodec`/`BlockCodec`/`IndexEntry` bounds widened to
`<= 13`; invalid-codec tests updated from 12 to 14.

| Corpus | Input B | Model | Params | **ONTZ SF B** | bits/sample | vs strongest baseline | Enc / Dec (Wave 5D; load noted) | Decoded SHA-256 |
|---|---:|---|---|---:|---:|---|---|---|
| `signal_subset.ontr` (69,097,518 samples) | 138,208,120 | `model_ss_128.sfm` | lr 0.003, decay 0, bias 0 | **55,669,815** (3 blocks, 64 MiB) | **6.4454** | **-6.95%** vs VBZ 59,830,803; **-6.06%** vs FLAC -8 59,259,707; **-0.75%** vs SCM3 56,092,001 | 33.5 s (4T, load 96; 61.0 s user) / 113.5 s (4T, load 40–90; 58.8 s user) | `b647f6ca…` ✓ |
| `plasmid_556.pod5` (654,130,945 samples) | 556,222,416 | `model_fast64.sfm` | lr 0, decay 0, bias 0 | **502,486,508** (93 blocks) | **6.1454** | **-9.30%** vs VBZ 553,997,927; **-9.23%** vs FLAC -8 553,602,435; **-1.80%** vs SCM3 511,722,541 | 435 s (4T, load 40–90; 322.5 s user) / 194 s (4T, load 40–90; 303.1 s user) | `342d303b…` ✓ |
| `chrom_acc_576.pod5` (282,753,070 samples) | 245,311,232 | `model_chrom_128.sfm` | lr 0.003, decay 0, bias 0 | **226,750,552** (75 blocks) | **6.4155** | **-7.37%** vs VBZ 244,780,185; **-6.52%** vs FLAC -8 242,558,776; **-1.49%** vs SCM3 8M 230,175,242; **-1.12%** vs SCM3 64M 229,329,414 | 343 s (4T, load 23–48; 244.4 s user) / 158 s (4T, load 23–48; 228.4 s user) | `98e2130d…` ✓ |
| `plasmid_556.pod5` v3 384×3 | 556,222,416 | `model_plasmid_v3.sfm` | lr 0, decay 0, bias 0, ad_lr_w 1e-6, ad_group_mode 1 | **498,773,529** (93 blocks) | **6.09998** | **-9.97%** vs VBZ 553,997,927; **-9.90%** vs FLAC -8 553,602,435; **-2.53%** vs SCM3 511,722,541; **-0.74%** vs v2 fast64 | 1209 s (8T, load 32–90; 4379 s user; 1.08 MB/s raw signal wall, 2.39 MB/s 8T-equiv) / 1072 s (8T, load 32–48; 4264 s user; 1.22 MB/s wall, 2.45 MB/s 8T-equiv) | `342d303b…` ✓ |
| `plasmid_556.pod5` QAT 384×3 | 556,222,416 | `model_plasmid_qat384.sfm` | lr 0.010, decay 0, bias 15 | not run (tiny fixture ✓) | — | — | — | `342d303b…` (prototype) |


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

- Exact deltas vs v3 prototype binary: plasmid v3 498,772,344 -> 498,773,529 B (+1,185 B =
  model pack +1,149 B [270,750 vs 269,601] + SFMD v3 header +20 B + P5MD v2 wrapper +16 B; rc
  412,434,740 and eb 84,915,757 match exactly). Plasmid fast64 502,486,974 -> 502,486,508 B
  (-466 B = model pack -502 B [35,915 vs 36,417] + SFMD/P5MD +36 B; rc 416,382,530 and eb
  84,915,757 match exactly). Chrom 226,749,996 -> 226,750,552 B (+556 B = model pack -745 B
  [61,148 vs 61,893] + framing +36 B + rc +1,274 B; eb 38,033,461 matches). Signal_subset
  55,669,589 -> 55,669,815 B (+226 B = model pack -807 B [57,030 vs 57,837] + framing +344 B
  + rc +689 B; eb 9,336,060 matches). The small rc deltas on the two lr=0.003 runs are
  consistent with floating-point contraction/rounding differences in the adaptive bias update
  between the prototype binary and the root build; root's `bias_update` matches the prototype
  source exactly and all decoded SHA-256 values match the corpora. QAT 384×3 prototype
  500,577,583 B (tiny fixture round-trips byte-exactly with model 192,661 B, lr_x 1000,
  bias_mode 15; model selftest passes).
- SF C fixes over the prototype: zero-row reads no longer consume a blob; uncompressed
  (`kind=1`) blobs are neural-coded and emitted raw; legacy VBZ blobs recompress with the
  legacy 1.5.0 path (`reserved` u16 stores VBZ version); `read_sigma` handles zero-sample reads
  (`n==0` guard, fixing an `-O2` SIGBUS); `SfStats.out_bytes` / `sf_last_out_bytes` added for
  CLI decode byte counts. All four POD5 fixtures (`tiny_vbz`, `tiny_fallback`,
  `tiny_uncompressed`, `tiny_legacy`) and tiny ONTR round-trip byte-exactly at `-O2` and under
  ASan/UBSan.
- Limitations: block-level `decode_into` decodes only SF01 block 0 (model + header present);
  later SF01 blocks and POD5 blocks are not standalone-decodable; `verify`/random access are not
  supported for multi-block SF containers; POD5 SF `info` `raw_bytes` is the sum of block raw
  lengths (P5MD + P5FB + SFMD + SFEB + P5SG), not the original POD5 file size; SF encode/decode
  require file paths (stdin rejected); `--profile`/`--verify`/`--index`/`--ref` rejected with
  `--codec signal-sf`. Decoders accept SF01 v1/v2, SFMD v1/v2/v3, model codecs 0/1/2, and P5SG
  v1/v2; the experimental v3 prototype's 12-byte SFMD v2 header is not accepted (root v2 used a
  24-byte SFMD v2 header). The vendored LZMA_Alone model codec is deterministic on macOS arm64
  and compiles clean for x86_64-linux-musl; x86-64 Linux runtime is verified via GitHub
  Actions `ubuntu-latest` (run 52866886525, 2026-12-31: legacy conformance 49/49 including
  `sf2`/`sf3`; local Rosetta hangs and Docker is unavailable on the macOS host).
- Tests: `tests/sf_tests.blood` (5 tests: codec mapping + model selftest; ONTR CLI round-trip
  with model, block-level decode, info plain/JSON, multi-block, lr/decay/bias, v3 adapter,
  adapter flag range validation, model-missing exit 2, bad model exit 1, info --deep exit 2,
  corruption exit 1 + no partial output; POD5 CLI round-trip on all four fixtures + lr/decay/
  bias + v3 adapter; model codecs 0/1/2; bench/model/flag checks). Final root gates: `blood
  check` ok, `blood lint` 0 findings, `blood test` **258/258**, `blood build -o build/ontzip`
  ok, `build/ontzip` 8,538,755 B sha256
  `390ac454a67c1d6421fa5d0738dbb9fa18c259eeda244f3745403721f34781ab`, `./build/ontzip
  selftest` **33/33**, `make linux` ok, `build/ontzip-linux` 8,504,136 B static x86-64 ELF
  sha256 `04a06ad6630751f1a566f9d1edea13199c70a74e60f991a709828def004ccdc4` (runtime on
  x86-64 Linux unverified locally). Conformance/red-team/fuzz suites were not rerun for Wave
  2G4.

### Wave 2G1 — VCF3, CRAM v2, BEDZ v2 results (2026-12-28)

Root CLI, Apple M4 Pro (12 cores, 24 GB RAM, macOS arm64), Blood 0.0.25, zig 0.17.1; host load
varied, timings are single-run and approximate. All round-trips verified by SHA-256.

**VCF3 (`--codec vcf`, codec ID 6, payload `VCF3` version 1, `VCFR` fallback).** Payload sums
are the sum of block payloads; the ONTZ container adds framing (2,288 B for 35 blocks, 368 B for
5, 1,136 B for 17, 1,200 B for 18). VCF2 comparison uses the Wave 2A 32 MiB container sizes
(21,191,237 / 26,641,900 / 148,698,125 B).

| Corpus | BGZF B | Records | VCF3 payload B (blocks) | ONTZ container B | bits/record | vs BGZF | vs VCF2 | vs zstd -19 | SHA-256 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| GIAB HG001 happy, 32 MiB | 102,304,634 | 5,856,769 | 21,031,080 (35) | **21,033,368** | 28.7272 | **-79.440%** | **-0.745%** | **-68.367%** | `de5edef1…` |
| GIAB HG001 happy, 64 MiB | 102,304,634 | 5,856,769 | 20,899,323 (18) | **20,900,523** | 28.5472 | -79.570% | -1.372% | -68.567% | `de5edef1…` |
| HG002 SV Tier 1 v0.6, 32 MiB | 25,738,211 | 74,012 | 10,472,235 (5) | **10,472,603** | 1131.95 | **-59.311%** | **-60.691%** | **-34.669%** | `acb72e39…` |
| HG002 SUP WF SV, 32 MiB | 44,040,868 | 35,807 | 20,640,695 (17) | **20,641,831** | 4611.54 | **-53.130%** | **-86.118%** | **-25.416%** | `787c06c9…` |

- GIAB 64 MiB payload is 131,757 B (-0.626%) smaller than 32 MiB. VCF3 bench on GIAB 32 MiB:
  1T enc 163.8 / dec 175.0 MB/s, 4T enc 443.7 / dec 559.5 MB/s, RSS 1,426.7 MB; streaming 4T
  GIAB enc 2.73 s (424.6 MB/s) / dec 4.24 s (273.8 MB/s); Tier 1 enc 7.35 s / dec 0.48 s; SUP
  enc 5.08 s / dec 1.30 s.
- VCF3 adds named zstd-19/raw side streams, long REF/ALT (>64 B) side streams, INFO strategies
  (derived END/SVLEN, ANN split, RNAMES 122-bit UUID packing, ClusterIDs/ExactMatchIDs/
  REFWIDENED), ID prefix/number/suffix coding, and 32 MiB-tuned contexts. Legacy VCF1/VCF2
  payloads decode (decode-only); VCF3 is current.

**CRAM v2 (`--codec cram`, codec ID 11, payload `CRAM` version 3).** Root CLI, 8 MiB blocks,
level 6 default. Stream = CRAM bytes; the ONTZ container adds 944 / 432 / 368 B for 14 / 6 / 5
blocks. Baseline = Wave 2C root CRAM v3 (113,430,267 / 49,525,742 / 41,417,516 B stream);
samtools default = 110,211,085 / 48,205,515 / 53,936,592 B.

| Corpus | BAM BGZF B | Bases | CRAM v2 stream B | ONTZ container B | bits/base | vs samtools | vs CRAM v3 | SAM SHA-256 |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| `demo_tumor.bam` + `chr20.fna` | 207,601,904 | 224,492,945 | 109,228,327 | **109,229,271** | 3.8924 | **-0.892%** | **-3.704%** | `dc516cf2…` |
| `demo_normal.bam` + `chr20.fna` | 90,012,452 | 97,084,611 | 47,817,698 | **47,818,130** | 3.9403 | **-0.805%** | **-3.449%** | `fb520c2a…` |
| `demo.bam` + `demo.fasta` | 69,977,139 | 71,426,197 | 39,451,337 | **39,451,705** | 4.4187 | **-26.856%** | **-4.747%** | `7261aa72…` |

- Root `bench --codec cram` on tumor (single-threaded): enc 38.4 MB/s, dec 464.8 MB/s, RSS
  906.8 MB. Writer -> htslib record SHA-256: tumor `6dfe71de…`, normal `7c707cf8…`, demo
  `557f9e54…`; `samtools quickcheck` ok on all three; htslib -> reader SAM SHA-256 matches
  `samtools view --no-PG -h -T ref` on all three.
- Level 9 is optional through the native API (`encode_handle`/`cram_encode_handle`); codec-level
  tumor L9 measurement is 109,136,964 B (3.8892 b/base); the root test covers L9 round-trip on
  the fixture. CRAM v2 adds dynamic-Huffman DEFLATE, MD/NM/RG omission and regeneration, rANS
  variant pruning, branchless decode, buffered reference load, unrolled MD5, slicing-by-8 CRC32,
  and fast SAM formatting.

**BEDZ v2 (`--codec bed`, codec ID 10, payload `BEDZ` version 2).** 32 MiB blocks. BEDZ
container sizes match the codec package exactly; the root ONTZ container adds 83 B for 1 block,
275 B for 5 blocks, 659 B for 13 blocks (83 + 48*(nblocks-1)). All 7 files round-trip SHA-256.

| File | Raw B | BEDZ v1 B | BEDZ v2 B | ONTZ container B | v1→v2 | vs zstd -19 | vs gzip -9 | vs bgzip -l 9 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `giab_hg001_happy.bed` (BED5) | 166,794,900 | 11,339,335 | **10,745,551** | 10,745,826 | -5.236% | -66.090% | -73.814% | -67.502% |
| `human_GRCh38_trf.bed` (BED3) | 7,594,623 | 964,933 | **963,064** | 963,147 | -0.194% | -42.296% | -61.765% | -48.571% |
| `hg001_calls.bed` (BED6 + track) | 228,074 | 981 | **962** | 1,045 | -1.937% | -95.451% | -97.169% | -96.788% |
| `hg002_benchmark_v4.2.1.bed` (BED3) | 11,494,021 | 1,639,132 | **1,214,448** | 1,214,531 | -25.909% | -49.316% | -68.108% | -59.053% |
| `hg002_sv_tier1_v0.6.bed` (BED3) | 725,960 | 154,327 | **119,525** | 119,608 | -22.551% | -44.344% | -60.403% | -50.947% |
| `chrom_acc_pba15156_pileup_A0.bed.gz` (BED18) | 417,539,127 | 10,527,309 | **7,133,924** | 7,134,583 | -32.234% | -81.561% | -86.764% | -84.635% |
| `hg002_benchmark_v4.1_draft.bed.gz` (BED3) | 11,495,169 | 1,639,033 | **1,213,935** | 1,214,018 | -25.936% | -49.414% | -68.121% | -59.074% |

- Root `bench --codec bed` (4T): GIAB enc 193.0 / dec 259.4 MB/s, RSS 412.1 MB; pileup enc
  454.5 / dec 719.1 MB/s, RSS 1,051.3 MB. Pileup BEDZ v2 container is 7.842x smaller than the
  original BGZF (55,948,955 B); draft is 3.160x smaller (3,836,289 B).
- BEDZ v2 adds rich models (BED3 START context, end-derived DNA START, 186,624-context DNA,
  DNA_ALT paired alt column, order-2 DICT, derived D_SUB2/D_SUB3/D_PCT, gap mode selection,
  `RICH_MIN_LINES = 100,000` per block). Legacy BEDZ v1 archives decode (decode-only); BEDZ v2
  is current.

### Wave 6C — VCF4 results (2026-12-29)

Root CLI, Apple M4 Pro (12 cores, 24 GB RAM, macOS arm64), Blood 0.0.25, zig 0.17.1; host
load average 30-70, timings are same-run baseline/VCF4 pairs and approximate. All round-trips
verified by SHA-256; legacy VCF3 archive decoded byte-identically.

**VCF4 (`--codec vcf`, codec ID 6, payload `VCF4` version 1, `VCFR` fallback).** Payload sums
include all named side streams; ONTZ framing adds 2,288 B (35 blocks), 1,200 B (18 blocks),
368 B (5 blocks), 1,136 B (17 blocks), 624 B (9 blocks).

| Corpus | BGZF B | Records | VCF4 payload B (blocks) | ONTZ container B | bits/record | vs BGZF | vs VCF3 | vs zstd -19 | SHA-256 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| GIAB HG001 happy, 32 MiB | 102,304,634 | 5,856,769 | 20,599,546 (35) | **20,601,834** | 28.1409 | **-79.862%** | **-2.052%** | **-69.016%** | `de5edef1…` |
| GIAB HG001 happy, 64 MiB | 102,304,634 | 5,856,769 | 20,592,424 (18) | **20,593,624** | 28.1297 | -79.870% | -1.468% | -69.028% | `de5edef1…` |
| HG002 SV Tier 1 v0.6, 32 MiB | 25,738,211 | 74,012 | 10,468,826 (5) | **10,469,194** | 1131.62 | **-59.324%** | **-0.033%** | **-34.690%** | `acb72e39…` |
| HG002 SUP WF SV, 32 MiB | 44,040,868 | 35,807 | 20,638,834 (17) | **20,639,970** | 4611.38 | **-53.135%** | **-0.009%** | **-25.422%** | `787c06c9…` |
| HG002 SUP WF SV, 64 MiB | 44,040,868 | 35,807 | 20,531,047 (9) | **20,531,671** | 4587.19 | -53.380% | -0.007% | -25.814% | `787c06c9…` |

- GIAB target <= 20,612,700 B: **20,601,834 B**, margin 10,866 B. Tier 1 and SUP are both
  below VCF3 baseline; all decoded SHA-256 values match raw. Competitor anchors on GIAB:
  BGZF 102,304,634 B, `zstd -19` 66,491,739 B, VCF3 21,033,368 B.
- VCF4 adds cross-block persistent stream models (8 streams, block `seq % 8`), logistic QQ
  and POS mixers, 2048-context REGIONS/FMT models, length escape coding, INDEL base prefix
  seeding, INFO pattern/REGIONS before REF/ALT, and 32-context pair models. Sparse blocks
  (< 8,192 records) use fresh models and reset stream state; SUP's earlier all-persistent
  regression (+18,654 B, 20,660,485 B) was eliminated by this threshold.
- Speed (same-run baseline/current VCF3 vs VCF4; ratio VCF4/VCF3, gate <= 1.5x; host load
  10-26 ambient, repeated/interleaved, plus controlled concurrent run at load ~130): GIAB enc
  4T median 1.20x real / 1.15x user / 1.11x instructions, 1T 1.10x / 1.23x; GIAB dec 4T median
  1.19x real / 1.10x user / 1.14x instructions (interleaved paired median 1.18x real / 1.15x
  user, real range 1.01-1.30x), 1T 1.16x / 1.15x, 8T 1.07x / 1.17x; Tier 1 enc 4T 0.94x /
  0.99x, dec 4T 1.06x / 1.13x / 1.13x, dec 1T 1.21x / 1.15x; SUP enc 4T 0.96x / 1.00x, dec 4T
  1.00x / 1.03x / 1.02x, dec 1T 0.97x / 0.97x. Controlled concurrent (4 CPU-bound workers):
  GIAB enc 1.08x real / 1.15x user, GIAB dec 1.25x / 1.20x, Tier 1 enc 0.95x / 1.01x, Tier 1
  dec user 1.29x / instructions 1.13x (0.2 s wall job; real 1.59x is scheduling noise), SUP
  enc 1.06x / 1.01x, SUP dec 0.98x / 1.00x. Peak RSS medians (VCF3 -> VCF4): GIAB enc
  245.9 -> 254.8 MB (+3.6%), GIAB dec 163.8 -> 180.4 MB (+10.1%), Tier 1 dec 224.2 -> 236.8 MB
  (+5.6%), SUP dec 370.0 -> 373.1 MB (+0.8%); concurrent GIAB enc +0.3%, dec +12.8%, Tier 1
  enc +1.7%, dec +5.9%, SUP enc -5.4%, dec +0.3%. `bench` multi-dec output is dominated by the
  bench harness's sequential memcmp (199.7 MB/s vs baseline binary 498.7 MB/s on Tier 1); CLI
  4T decode is 1.13x baseline. See `experiments/vcf4/RESULTS.md` for the full tables and
  negative results.
- Tests: 17 in `tests/vcf_tests.blood` (VCF3 legacy decode, stream dependency/sparse reset,
  8191/8192 threshold boundary, multi-block persistent CLI 1T/4T round-trip, verify, index,
  get-record); legacy conformance **49/49** (15 legacy, 34 current) with new `vcf4` fixture.
- Rejected: S=4 streams (40,184 B smaller on GIAB batch 3 but caps decode at 4 streams);
  threshold 4,096 (not robust for 64 MiB SUP blocks); all-persistent SUP blocks (regression);
  VCF3-era context/transform rejects remain rejected (see `docs/EXPERIMENTS.md`).

### Wave 2G3 — FQZ9 fastq-nn codec results (2026-12-28)

Root CLI, Apple M4 Pro (12 cores, 24 GB RAM, macOS arm64), Blood 0.0.25, zig 0.17.1; 4T,
8 MiB STORE chunks; host load 34–38 during the run (shared machine), timings are single-run
and approximate. All round-trips verified by SHA-256. FQZ9 replaces FQZ6 as codec 12
(`--codec fastq-nn`, alias `fqz9`, payload magic `FQZ9`, archive version 1, registry
format_version 2); FQZ6 archives decode (decode-only; embedded model).

| Corpus | Raw B | Bases | FQZ5 B | CoLoRd B | SPRING B | **FQZ9 container B** | Archive B | Blocks | bits/base | vs FQZ5 | vs FQZ6 container |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `gm24631_271.fastq.gz` | 246,637,171 | 123,012,560 | 81,856,090 | — | 85,078,528 | **77,103,847** | 77,103,159 | 10 | 5.0144 | -5.81% | -587,794 (-0.757%) |
| `zymo_gut_200k.fastq.gz` | 711,760,223 | 317,695,885 | 168,120,059 | 183,765,606 | 207,489,536 | **155,630,021** | 155,628,757 | 19 | 3.9190 | -7.43% | -2,456,571 (-1.554%) |
| `bact_16s_barcode05.fastq` | 1,039,248,644 | 512,598,331 | 304,824,907 | 310,677,652 | 348,765,696 | **287,299,511** | 287,297,223 | 35 | 4.4838 | -5.75% | -2,977,076 (-1.026%) |

- gm: -9.37% vs SPRING, -22.00% vs zstd -19, -30.81% vs gzip -9; enc 256.6 s
  (0.961 MB/s raw, RSS 0.65 GB (653,377,536 B)), dec 230.3 s (1.071 MB/s,
  RSS 0.78 GB (778,518,528 B)); SHA-256 `417e1b94…` match; verify 10/10, info --deep 3,886 records /
  123,012,560 bases.
- zymo: -15.31% vs CoLoRd, -24.99% vs SPRING, -27.55% vs zstd -19, -43.08% vs gzip -9; enc
  545.6 s (1.305 MB/s raw, RSS 1.72 GB (1,722,040,320 B)), dec 505.8 s
  (1.407 MB/s, RSS 1.70 GB (1,697,054,720 B)); SHA-256 `4fb5bda6…` match; verify 19/19.
- 16S: -7.52% vs CoLoRd, -17.62% vs SPRING, -28.41% vs zstd -19, -42.90% vs gzip -9; enc
  1049.3 s (0.990 MB/s raw, RSS 2.36 GB (2,362,998,784 B)), dec 934.2 s
  (1.112 MB/s, RSS 2.84 GB (2,837,446,656 B)); SHA-256 `d8ea3349…` match; verify 35/35.
- Model container is zstd -19 instead of the handoff's xz -9e (no liblzma dependency): gm
  342,289 B vs xz 338,412 (+3,877), zymo 327,147 vs 324,768 (+2,379), 16s 325,421 vs 320,372
  (+5,049). Root archive sizes 77,103,159 / 155,628,757 / 287,297,223 B vs handoff xz archives
  77,099,282 / 155,626,378 / 287,292,174 B; ONTZ framing adds 48 + 64 × blocks bytes (688 /
  1,264 / 2,288 B). Quality coder bits/qual: gm 3.3126, zymo 3.4753, 16S 3.6370.
- FQZ8 fast2 model sanity: `gm_fast2_h192_all.bin` encodes/decodes `sample.fastq` byte-exactly
  under the FQZ9 coder. Mismatched model: 16S model on the gm sample fails cleanly with
  `CodecError.Invalid { reason: quality byte outside model alphabet }` and no output file (root
  CLI exit 1 per its codec-error contract; the standalone FQZ9 experiment CLI exits 3).

### Wave 4B — random access for FQZ9, FAST5, SLOW5/BLOW5 results (2026-12-28)

Root CLI, Apple M4 Pro (12 cores, 24 GB RAM, macOS arm64), Blood 0.0.25, zig 0.17.1; 4T for
FQZ9, single-run timings under concurrent host load from other threads (approximate). FQZ9 v2
is opt-in (`--random-access`, `--chunk-bases N`, or `--index`); default FQZ9 encode remains v1.
FAST5/SLOW5 inner formats are unchanged; `.oidx` sidecars add per-read directories and inner
block tables.

| Corpus | Raw B | v1 container B | **v2 container B** | Archive B | Blocks / chunks | bits/base | vs v1 | Encode | Decode | SHA-256 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| `gm24631_271.fastq.gz` | 246,637,171 | 77,103,847 | **78,225,912** | 78,225,224 | 10 / 120 | 5.0873 | +1,122,065 (+1.455%) | 169.1 s (1.459 MB/s) | 174.8 s (1.411 MB/s), RSS 552,206,336 B | `417e1b94…` match |

- gm v2 `verify`: 10/10 blocks, raw_bytes 246,637,171, ok true, 178,088 ms. Sidecar 106,084 B
  (3,886 records, 120 chunks, `dir_raw_bytes=10304`, flags 3); standalone `index build` 21 ms
  and byte-identical to the encode-time sidecar. `get-record` 0 83,768 B 908 ms; 1000 954 B
  914 ms; 2000 133,268 B 906 ms; 3885 2,961 B 540 ms; `get-read` UUID
  `60cb321e-8438-4025-ab92-db192f794e82` 740 B 871 ms; `get-range` offset 100,000,000 length
  4096 954 ms; all byte-exact vs the original gzip stream. `bench-random --samples 8`: block
  decode median 1,457 µs (STORE 8 MiB copy, 5.67 GB/s), range 4096 median 905,688 µs, record
  median 913,967 µs (8 samples, 319,782 B, 0 errors), region 0.
- FQZ9 chunk-size tradeoff on `/tmp/gm_sub200.fastq` (15,057,575 B, 200 reads, 7,513,040 bases;
  v1 container 5,060,682 B): `--chunk-bases` 262144 → 5,135,727 B (+75,045, +1.48%); 524288 →
  5,115,972 B (+55,290, +1.09%); 1048576 → 5,101,313 B (+40,631, +0.80%); 2097152 → 5,086,158 B
  (+25,476, +0.50%); 4194304 → 5,071,814 B (+11,132, +0.22%); 8388608 → 5,060,741 B (+59,
  +0.001%). v1 enc 12.7 s; v2 1M enc ~9.6 s. v2 1M `--index` sidecar 5,706 B, 8 chunks, 200
  records; `get-record` 0 1,508 ms, 100 1,302 ms, 199 385 ms; `get-range` 4096 at 1,000,000
  1,307 ms; `get-read` UUID `60cb321e-8438-4025-ab92-db192f794e82` 1,444 ms; all byte-exact;
  `info --deep` records 200, bases 7,513,040, `payloads_verified=true`; `verify` raw_bytes
  15,057,575, ok true, 13,442 ms.
- FAST5: `ssm1.fast5` 265,252 → 55,685 B, sidecar 294 B, 3 reads/1 inner block, `get-record`
  0/1/2 127,844 B each (1/1/0 ms), `get-read` UUID `bc5615d7-dc94-4315-9cf1-5112555c19d2`
  127,844 B 0 ms, `get-range` 1000/500 5 ms, byte-exact vs h5py; `single_fast5_v0.6.fast5`
  31,379 → 11,025 B, sidecar 237 B, `get-record` 0 21,550 B byte-exact; `multi.fast5`
  7,689,605 → 4,114,215 B, sidecar 3,659 B, 100 reads/301 unique chunks/1 inner block, index
  build 6 ms, `get-record` 0 152,920 B 246 ms (cold), 50 32,908 B 63 ms, 99 37,650 B 62 ms,
  byte-exact vs h5py (logical bytes trimmed); `PAF27096_pass_d9de0dac_0.fast5` 149,411,680 →
  93,610,396 B (12 ONTZ blocks), sidecar 123,955 B, 4,000 reads/5 inner blocks (4,000 chunks),
  index build 648 ms, `get-record` 0 131,834 B 345 ms, 1 65,934 B 105 ms, 1234 130,010 B
  324 ms, 3999 104,658 B 101 ms, `get-read` UUID
  `0002c831-ce10-4db0-b8e1-79078e2959d6` 131,834 B 326 ms equals `get-record` 0, `get-range`
  0/4096 2,065 ms (full decode); lengths match h5py dims×2; byte-exact vs h5py not possible
  (VBZ plugin missing), full decode SHA-256 matches original.
- SLOW5/BLOW5: `ssm1.slow5` 768,928 → 54,548 B, sidecar 281 B, 3 records, `get-record` 0/1/2
  255,782 B each (2/2/2 ms), `get-read` UUID `bc5615d7-dc94-4315-9cf1-5112555c19d2` 255,782 B
  2 ms, `get-range` 1000/500 7 ms, byte-exact; `test1.slow5` 20,281,193 → 4,048,238 B, sidecar
  3,029 B, 100 records/1 inner block, index build 2 ms, `get-record` 0 305,937 B 54 ms, 50
  65,912 B 52 ms, 99 75,397 B 51 ms, `get-read` UUID
  `0a238451-b9ed-446d-a152-badd074006c4` 305,937 B 52 ms, byte-exact; `paf_zstd_svb.blow5`
  97,491,274 → 92,604,020 B (12 ONTZ blocks), sidecar 117,729 B, 4,000 records/5 inner blocks,
  index build 11 ms, `get-record` 0 45,524 B 321 ms, 1 22,536 B 320 ms, 1234 43,580 B 323 ms,
  3999 35,350 B 102 ms, `get-read` UUID `0002c831-ce10-4db0-b8e1-79078e2959d6` 45,524 B 320 ms,
  `get-range` 0/4096 1,779 ms (full decode), byte-exact. `uhr_rna004_20k.blow5` (719,411,836 B)
  was not encoded/tested for random access.
- `bench-random` small containers: `ssm1_f5` block median 9 µs, range 4,600 µs, record median
  579 µs (32 samples, 4,091,008 B, 0 errors); `ssm1_s5` block median 8 µs, range 7,657 µs,
  record median 2,413 µs (32 samples, 8,185,024 B, 0 errors); `paf_f5 --samples 4` block
  median 1,579 µs, range 7,505,383 µs, record median 1,203,835 µs (4 samples, 190,466 B, 0
  errors; individual `get-record` ~0.1–0.35 s); `paf_b5 --samples 4` block median 1,572 µs,
  range 6,750,476 µs, record median 1,243,441 µs (4 samples, 64,276 B, 0 errors; individual
  `get-record` ~0.1–0.32 s).
- Tests/gates: `tests/fastq_nn_tests.blood` adds v2 random access (80 reads, `--random-access
  --chunk-bases 1024 --block-size 1024`, archive version 2, index build, `get-record` 37,
  `get-read` UUID, `get-range` 1000/500, verify, v1 fallback index/get-record, `--index`
  implies v2 + sidecar) and option validation; `tests/fast5_slow5_tests.blood` updates
  access/random_access_class and adds FAST5/SLOW5 `--index`/`get-record`/`get-read` checks vs
  `chunk_raw`/first data line and a BLOW5 random-access test on
  `exp_1_lossless_zstd_svb_v0.2.0.blow5`. Full suite **260/260**, selftest **33/33**;
  `blood check` ok; `blood lint` 0 findings; `blood build -o build/ontzip` ok; `make linux` ok.
  Final binaries: `build/ontzip` 8,638,483 B sha256
  `79c0de87633d1fba0fd434b477156ed739523959c149fecbad76b4b3f7f1814c`; `build/ontzip-linux`
  8,593,320 B static x86-64 ELF sha256
  `b756228921d603604030831dfd3fe975002757aa62002f69f32e96560a20d7cc`. Conformance/red-team/fuzz
  suites were not rerun for Wave 4B.
- Honest caveats: FQZ9 v2 full gm costs +1.455% vs v1 at 1M-base chunks (subset +0.80%); v1
  archives fall back to full decode; PAF FAST5 raw Signal bytes are not independently byte-exact
  verified vs h5py (VBZ plugin missing; lengths match h5py dims×2 and full decode SHA-256
  matches); SF-selected random-access path (F5Z3/B5Z3 with model) is unverified on a real
  SF-selected container (`ssm1`/`multi` SF did not select SF, `model_len=0`; PAF SF not tested);
  `uhr_rna004_20k.blow5` not tested; `get-range` on FAST5/SLOW5 full-decodes; `get-region`
  unavailable; `bench-random` range/record on FAST5/SLOW5 includes the full-decode range
  fallback and was noisy under host load.


### Wave 4C — bounded peak RSS results (2026-12-28)

Final build (rebased onto Wave 4B `954ced0`/`de938a2`) `build/ontzip` 8,705,283 B sha256
`43009e5c…`; `build/ontzip-linux` 8,668,712 B sha256 `ffa78b76…`; `blood test` 261/261,
`selftest` 33/33. Compressed bytes and SHA-256 are
unchanged from baseline `7bf9b08`; RSS is `/usr/bin/time -l` peak on Apple M4 Pro, 4T, 8 MiB
blocks, single runs under concurrent host load. Peak RSS in the Wave 2G3 bullets above was
updated to the final-build measurements; bytes/times there remain Wave 2G3.

| Workload | Bytes (unchanged) | SHA-256 | Enc RSS baseline → new | Dec RSS baseline → new |
|---|---:|---|---:|---:|
| FQZ9 gm | 77,103,847 | `da5cbf01…` | 1,311,293,440 → **653,377,536** | 914,046,976 → **778,518,528** |
| FQZ9 zymo | 155,630,021 | `3631127b…` | 3,941,236,736 → **1,722,040,320** | 2,339,258,368 → **1,697,054,720** |
| FQZ9 16S | 287,299,511 | `3601d4d1…` | 4,420,730,880 → **2,362,998,784** | 3,130,064,896 → **2,837,446,656** |
| FAST5 PAF | 93,610,396 | `01f92b28…` | 941,031,424 → **582,221,824** | 553,893,888 → **223,592,448** |
| SLOW5 PAF | 92,604,020 | `517d0f12…` | 899,809,280 → **446,382,080** | 428,195,840 → **141,361,152** |
| SLOW5 uhr | 655,761,223 | `7c58537a…` | 3,046,998,016 → **1,293,090,816** | 3,086,958,592 → **205,701,120** |
| BAMZ v4 tumor | 93,540,363 | `73a2eb8a…` | 1,026,555,904 → **889,356,288** | **838,762,496** (new) |

- FQZ9: offset-based raw access in `fqz9_qual.c` (`fqz9_qual_encode_mt_off`/
  `fqz9_qual_decode_mt_off`), exact raw capacity from file stat or stdin temp file, direct
  sequence/quality decode into output, `qbuf` retry on `-5`. Decoded SHAs match raw
  (`417e1b94…`, `4fb5bda6…`, `d8ea3349…`).
- FAST5/SLOW5: streaming encode via `StoreWriter`/`OutStream`/`S5Out`, streaming decode via
  `StoreReader` with in-memory fallback; stdin copied to temp file; decoded SHAs match raw
  (`06bc10ba…`, `10e12464…`, `bce9ba28…`). New test `fast5 slow5 stdin stdout streaming
  roundtrip`.
- BAMZ v4: C alloc-handle API (`bamz2_container_encode_alloc`/`bamz2_buf_*`) + `write_b4_framed`;
  decode writes blocks directly into caller `out` with global dedup on views; decoded BAM SHA
  `a1258890…` matches.
- ONTC: new archive 1,774,307,106 B SHA `c1a6a390…` identical to baseline; create RSS
  3,139,567,616 B vs baseline 3,018,342,400 B (no corpus-level reduction; member zymo FQZ5
  cons 1,258,504,192 → 1,099,874,304 B, uhr SLOW5 3,046,998,016 → 1,293,090,816 B); 16/16
  members verify OK.

- Rebased verification (onto Wave 4B `954ced0`/`de938a2`): container and decoded SHA-256
  unchanged for FQZ9 gm/zymo/16S (`da5cbf01…`/`417e1b94…`, `3631127b…`/`4fb5bda6…`,
  `3601d4d1…`/`d8ea3349…`), FAST5 PAF (`01f92b28…`/`06bc10ba…`), SLOW5 PAF
  (`517d0f12…`/`10e12464…`), SLOW5 uhr (`7c58537a…`/`bce9ba28…`), BAMZ v4 tumor
  (`73a2eb8a…`/`a1258890…`). Rebased RSS under concurrent verification load: FQZ9 gm
  763,265,024 / 778,452,992 B; zymo 1,735,344,128 / 2,042,183,680 B; 16S 2,328,117,248 /
  2,837,364,736 B; FAST5 PAF 560,906,240 / 223,838,208 B; SLOW5 PAF 400,228,352 /
  141,557,760 B; SLOW5 uhr 1,200,652,288 / 232,292,352 B; BAMZ v4 tumor 914,391,040 /
  921,255,936 B.

## 5. Architecture

```
src/
  main.blood          CLI: enc / dec / info / bench / selftest / pod5-to-ontr
  container.blood     ONTZ v1 header, block frames, index footer, CRC32C, XXH64
  io.blood            streaming stdin/stdout/file I/O, bounded parallel pipeline, CLI parsing
  codec.blood         codec registry + block dispatch (store/signal/fastq/fastq-nn/bam/pod5/vcf/bed/cram/delta)
  codec_glue.blood    generated codec glue (make sync-codecs)
  checksum.blood      CRC32C (Castagnoli) + XXH64; CrcHw service
  checksum_hw.c       hardware CRC32C (4-way PMULL/PCLMUL, scalar fallback)
  signal/             edge (SEDG), scm (SCM1), scm2 (SCM2 + v3 kernels), scm3 (SCM3 + v3
                      kernels/C table parser), levels (SLVL), speed (SFSH), dwell (SDW1),
                      rice (SFST), kalman (SKAL), rans, bitio, ontr, sf/ (neural SF codec
                      wrappers, container, block decode, models/)
  fastq/              seq/qual/headers (FQZ1), cm_* (FQZ4 v1), cm_v2_* (FQZ4 v2 static rANS),
                      ovl_* (FQZ3), ref_* (FQZR --ref), cons_* (FQZ5), nn_codec (FQZ9/FQZ6
                      neural-quality archive + container mapping), legacy b_* (FQZ2)
  bam/                BAMZ v1 native BAM codec (bgzf, rans, ref, stream, codec, zstd) +
                      v6 (BAMZ v6 AUX_MM predict-from-SEQ MM6 + quality model v5 + LZMA
                      global AUX + aligned clips + v5 columnar sections, B4 container,
                      codec id 7, payload version 6); legacy BAMZ v2/v3/v4/v5 decode
  cram/               native CRAM v3.1 stream codec (BAM -> CRAM, SAM output; codec id 11)
  vcf/                VCF4 native VCF codec (VCF4 magic, persistent stream models,
                      sparse-block reset, VCFR fallback) + legacy VCF3/VCF2/VCF1 decode paths
  bed/                BEDZ v2 native BED/BED.gz codec (codec, stream, gz) + self-contained
                      gzip/BGZF inflater (gz_ffi.c, no zlib dependency); legacy BEDZ v1 decode
  table/              PQTZ Parquet table columnar codec (ontzip table enc|dec)
  pod5/               POD5 reader + native POD5 container (P5MD/P5SG/P5FB; 1T cross-block
                      chunk pooling)
  ffi/                thin C11 shims (POD5 Arrow IPC reader, libzstd for VBZ baseline, zstd
                      1.5.0 legacy VBZ, scm_kernel v3, bamz2, bamz2_legacy_v2/v3,
                      fqz9_qual.c + model.h + featstate.h + rc.h + generated fqz9_model.h,
                      fqz6_legacy/, sf_codec/sf_api)
                      + src/cram C sources
models/               FQZ9 int8 model files (gm_fast2_dim2n_h192_all.bin default, zymo_fast2_dim2n_h192_all.bin, 16s_fast2x2_h192_all.bin)
tests/                Blood tests: unit, property (std.Tape/verify.property), model (verify.spec), fuzz
tools/                corpus extraction, analysis, benchmark harness, conformance, build_linux.sh
experiments/<name>/   isolated prototype packages (own package.blood), never loaded by root
docs/                 SPEC.md, BENCHMARKS.md, ARCHITECTURE.md, EXPERIMENTS.md, USAGE.md,
                      CROSSCOMPILE.md
third_party/zstd/     vendored zstd 1.5.7 amalgamation (for static Linux builds)
third_party/zstd-1.5.0/  vendored zstd 1.5.0 compression side (symbol-prefixed zstd150_)
                      for POD5 legacy VBZ byte-identity
```

### ONTZ v1 container (implemented in `src/container.blood`)

File header (16 bytes, LE): `magic "ONTZ" | version u8=1 | codec u8 | flags u16 | block_size u32 |
header_crc32c u32`, where `header_crc32c` = **CRC32C of the first 12 bytes** (offsets 0..11).
`FLAG_INDEX = 1` (bit 0 of flags) marks the index footer; `enc` always writes `flags = 1`.

Block frame header (40 bytes, LE): `magic "OBLK" | codec u8 | flags u8 | hdr_len u16=40 | seq u32 |
raw_len u32 | comp_len u32 | raw_crc32c u32 | comp_crc32c u32 | raw_xxh64 u64 | header_crc32c u32`,
where `header_crc32c` = **CRC32C of the first 36 bytes** (offsets 0..35). Block flags bit 0 =
`BLOCK_FLAG_RECORD_ALIGNED` (block ends on a record boundary).

Index footer (file mode, `FLAG_INDEX = 1`): `magic "OIDX" | n_blocks u64 | entries {offset u64,
comp_len u32, raw_len u32, raw_crc32c u32, codec u8, flags u8, reserved u16} | footer_crc32c u32 |
total_len u64 | magic "ONTZEND1"`.

Codec IDs: 0 = STORE, 1 = SIGNAL (ONT raw reads), 2 = FASTQ (4-line text), 3 = DELTA (generic
fallback), 4 = POD5 (native `.pod5`), 5 = BAM (native BAM/SAM), 6 = VCF (native VCF/VCF.gz),
7 = BAM2 (BAMZ v4 learned quality model + B4 global AUX/dedupe container), 8 = FAST5 (native
FAST5 whole-file codec; `FORMAT_FAST5 = 10`), 9 = SLOW5 (native SLOW5/BLOW5 whole-file codec;
`FORMAT_SLOW5 = 11`), 10 = BED (native BED/BED.gz; `FORMAT_BED = 8`), 11 = CRAM (native CRAM
v3.1 stream; `FORMAT_CRAM = 9`), 12 = FASTQ_NN (FQZ9 neural-quality FASTQ archive;
`FORMAT_FASTQ = 2`), 13 = SIGNAL_SF (SF neural signal codec, `--codec signal-sf`), 255 = auto.
`FileCodec = u8 where self <= 13 || self == 255`, `BlockCodec = u8 where self <= 13`, and
`IndexEntry.decode` accepts codec `<= 13`; invalid-codec tests use 14.

Signal payload magics: `SEDG` (edge-aware Kalman, max < 24 MiB), `SCM1` (sigma-scaled Kalman +
1080-context range coder, max ≥ 24 MiB), `SCM2` (read-clustered 1080-context rANS + 4-lane SIMD,
`signal-scm2` / `--signal-mode scm2`, ≥ 24 MiB), `SCM3` (SCM2 predictor + context granularity),
`SLVL` (540-context rANS levels), `SFSH` (fast rANS/Rice, `signal-speed`/`signal-speed-rice`),
`SDW1` (dwell, auto default), `SFST` (Golomb-Rice), legacy `SKAL` (decode-only). FASTQ payload
magics: `FQZ1` (columnar rANS, < 16 MiB), `FQZ4` (cm: v1 logistic-mixed adaptive range coder,
decode-only; v2 static two-pass rANS, same magic version byte 2, ≥ 16 MiB for template-header
inputs), `FQZ3` (hierarchical pruned order-7..10 + homopolymer quality, fallback/decode),
`FQZ5` (high-coverage overlap/consensus, sequential), `FQZR` (reference-guided `--ref` payload,
codec ID stays 2), legacy `FQZ2` (decode-only). FASTQ_NN (codec 12) archive magics: `FQZ9`
(current; versions 1/2 neural-quality archives and version 3 reference-relative archives) and
legacy `FQZ6` (decode-only); all embed their model and use STORE-chunk container mapping. POD5 containers are identified by block 0 payload magic `P5MD` (skeleton +
blob table) with `P5SG` signal blocks and `P5FB` fallback blocks; BAM payload magic is `BAMZ`
(v1 codec 5; v2/v3/v4 codec 7, v4 current, v2/v3 decode-only); CRAM payload magic is `CRAM`
(codec 11, payload version 3, sequential); FAST5 payload magics are `F5Z2` (default) and `F5Z3`
(SF model embedded); SLOW5/BLOW5 payload magics are `B5Z2` (default) and `B5Z3` (SF model
embedded); VCF payload magics are `VCF4` (current), `VCFR` (zstd raw fallback), legacy `VCF3`
(v1, decode-only), and legacy `VCF1` (v1; VCF1 and VCF2 payloads share magic/version, decode-only); BED payload magic is `BEDZ`
(v2 current, v1 decode-only); SF (codec 13) payload magics are `SF01` (ONTR), `SFMD`, `P5MD`
(v1/v2), `P5SG`, `P5FB` (POD5); Parquet table archive magic is `PQTZ` (standalone table codec,
not an ONTZ payload). See `docs/COMPATIBILITY.md` for the full payload matrix. FQZ4 decode is hardened: `decode_fast` bounds-checks
`hdr_len`/`seq_len`/`qual_len` before `read_u32_le`; `SMix.new` caps capacity and `decode_fast`
validates `total <= raw_len` and `n <= raw_len/4 + 1` before allocating; `read_varint`
bounds-checks `pos < src.len()` and guards `shift >= 64`; malformed input fails
`CodecError.Invalid { reason: "fastq cm" }`. `--codec auto` validates an ONTR magic/version
prefix as a complete ONTR stream; a generic file that merely starts with `ONTR\x01\x00\x00\x00`
falls back to generic DELTA/STORE (explicit `--codec signal` still rejects malformed ONTR).
`--codec auto` also detects POD5 (`P5MD`/POD5 magic), BAM (BGZF/raw BAM), FASTQ, VCF, and BED
(plain BED, `.bed.gz`, BGZF; `peek_is_bed`).

### BAMZ (native BAM codec, `--codec bam`, optional `--ref <fasta>`) and BAMZ v2/v3/v4 (`--codec bam2`)

BAMZ v1 is implemented in `src/bam/{codec,stream,bgzf,ref,rans,zstd}.blood` (Track C; W3-P1
rANS fast path). Accepts raw BAM and BGZF `.bam` inputs (file or stdin/stdout), auto-detected by
`--codec auto`, supported by `enc`/`dec`/`bench`/`info`. Payload magic `BAMZ` (codec ID 5);
columnar sections for BAM records (header, qname/flag/rname/pos/mapq/cigar/rnext/pnext/tlen/
seq/qual/aux, reference-guided sequence/quality coding with `--ref`, rANS entropy coding, zstd
for metadata). Decoded output is uncompressed BAM (e.g. 382,070,490 B for `demo_tumor.bam`), not
byte-identical BGZF; SAM SHA-256 and raw BAM (`gzip -dc`) SHA-256 match the input. Current tree
(W3-P1 rANS): `--ref` **109,754,801 / 48,523,856 / 38,859,980 B** on demo_tumor / demo_normal /
demo (+2.54% / +2.32% / 0% vs the old range-coded 107,038,839 / 47,425,190 / 38,859,980 B, which
still decode), no-ref 52,358,745 B on normal (+1.81% vs 51,427,738); dec 222 MB/s 1T / 570 MB/s
4T, enc 51.4 / 149.8 MB/s. BAMZ v2 (`--codec bam2`, codec ID 7; `src/bam/v2.blood`,
`src/ffi/bamz2.c` + embedded model; W3-B1, historical) added a learned 111-feature 256×2 int8
MLP quality model (564,912 B embedded), strand-aware `flagb` feature, 4-bit-packed zstd -19
soft-clip stream, MM/ML fixes, 32-context match flags, 14-bit QUAL frequencies and bitlen-tree
CIGAR escapes: `--ref` 96,243,396 / 43,297,186 / 35,435,672 B (3.4297 / 3.5678 / 3.9687 b/base;
-12.67% / -10.18% / -34.30% vs CRAM v3.1; -10.09% / -8.70% / -8.82% vs v1 range; 2.157x / 2.079x
/ 1.975x vs BGZF), QUAL 3.0575 / 3.1941 / 3.4418 b/q; slow max-compression tier (~0.35–0.40
MB/s 1T, ~1.0–1.4 MB/s 4T). Tests: 13 new `tests/bam_tests.blood`; full suite 180/180; selftest
10/10; red-team bam group 0 traps.

BAMZ v3 (`--codec bam2`, codec ID 7; `src/bam/v2.blood`, `src/ffi/bamz2.c` + embedded model;
Wave 2C) supersedes v2 with supplementary/secondary SEQ+QUAL dedupe (MISC plan; 764 records /
3,040,928 bases on tumor), 16-bit QUAL frequency precision, a fixed-reference retrained model
(564,912 B), faster `model_forward`/`qstate`, and MM/ML duplicate-tag dedupe. Root CLI (8 MiB
blocks, 4 threads) produces **95,011,691 / 42,775,170 / 31,324,387 B** on demo_tumor /
demo_normal / demo (3.3858 / 3.5248 / 3.5084 b/base; -13.79% / -11.27% / -41.92% vs CRAM v3.1
default 110,211,169 / 48,205,626 / 53,936,768 B; 2.185x / 2.104x / 2.234x vs BGZF). Decoded
uncompressed BAM SHA-256 matches the raw BAM (`gzip -dc`): tumor `a1258890…`, normal `656f95f8…`, demo
`cdb6ed56…`; encode 286 / 191 / 100 s and decode 356 / 188 / 84 s (4T, 8 MiB blocks, host
load varies). Payload magic `BAMZ` version 3 (legacy decode-only; v2 and v3 blocks decode in
the current build).

BAMZ v4 (`--codec bam2`, codec ID 7; payload version 4, legacy decode-only after Wave 6B;
`src/bam/v2.blood`, `src/ffi/bamz2.c` + embedded model; Wave 2E, Wave 5B speedups)
supersedes v3 with a wider 640×2 int8 MLP quality model (111 v2fix
features, 1,134,384 B BAMQ embedded in `src/ffi/bamz2_model.h`) and the `B4` container: the five
AUX sections (MM, MD, ML, REST, STRUCT) are stripped from each block payload, concatenated
across all blocks, and compressed once with zstd -19 (global AUX streams), and
supplementary/secondary records whose SEQ is a hard-clipped substring (forward or RC) of their
primary's SEQ are skipped globally with a cross-block dedupe plan (decoder post-pass
reconstructs SEQ/QUAL across blocks). `B4` layout: magic `B4` + `nblocks` u32 + per block
`[raw_len u32, comp_len u32, payload]`; block 0 payload embeds the global section after its
header/ref (block flag `PFLAG_GLOBAL = 8`, `nblocks` in the header reserved u16 at offset 6,
`u32 glen` + global section); the global section is `u32 5` + five streams `[total, clen,
method, bytes, lens[nblocks]]` + plan `[n_plan, raw_len, clen, method, bytes]`
(`AUX_GLOBAL_METHOD = 5`). The ONTZ outer container keeps codec ID 7, 40-byte block headers,
and the `OIDX` footer. BAMZ v6 (`--codec bam2`) default block size is 6 MiB since Wave 14B
(`DEFAULT_BAM2_BLOCK = 6_291_456` in `src/bam/v2.blood`; `effective_block_size(requested,
explicit)` honors an explicit `--block-size` verbatim and returns the 6 MiB default only for the
generic unset 8 MiB request; `--profile max`/`archive` explicitly select 32 MiB). BAMZ v1
(`--codec bam`) keeps the 32 MiB default (`DEFAULT_BAM_BLOCK = 33_554_432`, mapped from the
generic 8 MiB default by `bam.stream.effective_block_size`). The historical 32 MiB BAMZ v6
containers remain readable and `--block-size 32M` reproduces their bytes. Historical Root CLI
(32 MiB blocks, 4 threads) tumor encode produced **93,540,363 B** (12 blocks, 3.3334 b/base; Wave 5B: 175.6 s /
2.176 MB/s encode under load ~19, 190.4 s / 2.007 MB/s under load 46–65; 433.6 s / 0.881 MB/s
decode under load ~19, 1,273.3 s user CPU, 6.355 T instructions, 4.084 T cycles; quiet rebase
build `6a2cf23` load ~2–5: 138.3 s / 2.762 MB/s encode, 354.3 s / 1.078 MB/s decode; decoded raw
BAM SHA-256 `a1258890…` verified); the
32 MiB-block handoff reference sizes are 93,539,649 / 42,464,759 / 31,230,367 B on tumor /
normal / demo (root containers are +714 / +322 / +266 B due to root integration differences).
Wave 5B adds runtime-detected SME SMOPA quality-model GEMMs (16×16×4 int8→int32, repacked
weights, NEON SDOT fallback on non-SME), 16-position encode batching, and cross-block decode
batching (C = blocks per thread, up to 16; tumor 12 blocks/4T → C=3) writing directly into the
caller output with in-place global AUX slices; output bytes are unchanged. `decode_block_public`
decodes block 0 (self-contained); multi-block containers decode via
`decode_block_with_global`/`decode_container_raw` (block 0 global AUX + cross-block dedup; blocks
> 0 decode standalone by reading block 0 plus any primary blocks they reference). Legacy BAMZ
v2/v3/v4 payloads decode (decode-only) alongside v5.

BAMZ v5 (`--codec bam2`, codec ID 7; payload version 5, `B4` container unchanged; Wave 6B)
keeps the v4 640×2 int8 MLP architecture but embeds a 50k-step retrained model
(`src/ffi/bamz2_model_v5.h`, 1,134,384 B; `src/ffi/bamz2_model.h` remains v4 for legacy
decode) and adds: global AUX method 2 LZMA (dict 16 MiB, lc=3 lp=0 pb=2 fb=273 btMode=1
numHashBytes=4 mc=0; chosen per stream when smaller than zstd-19/raw), v5 columnar META,
bit-packed NAMES, op-first CIGAR with per-record skip of the last query-consuming length for
`l_seq > 0` records, SEQ contexts with mismatch history and ref 3-mer conditioning, and
reference-aligned soft-clip method 2 (k=13 count-sort reference k-mer index built once per
container encode and shared read-only across block threads; banded edit-distance alignment
with band 24; Kadane segment selection at >=70% identity, min segment 16 bp, emitted segments
>=64 bp; range-coded M/I/D + match/mismatch + mismatch/literal bases; zstd-19 metadata and
packed literal nibble streams; decoder reconstructs the clip nibble buffer from the payload
with no reference index). Method 1 (zstd packed clip nibbles) remains for no-ref mode and
fallback. Payload version 4 blocks select the embedded v4 model in block/global/container
decode (including the batched SME path). Tumor `demo_tumor.bam` 32 MiB 4T container is
**92,389,944 B** (12 blocks, 3.2924 b/base; -1.23% vs v4 93,540,363 B, -16.17% vs CRAM v3.1,
-2.76% vs BAMZ v3; target <= 92,604,959 B met by 215,015 B); normal **41,968,121 B** (-1.17%
vs v4 42,465,081 B); demo **30,354,204 B** (-2.81% vs v4 31,230,633 B). Decoded SHAs match raw BAM (tumor `a1258890…`, normal
`656f95f8…`, demo `cdb6ed56…`). Legacy v2/v3/v4 payloads decode (decode-only).

BAMZ v6 (`--codec bam2`, codec ID 7; payload version 6, `B4` container and model v5 unchanged; Wave 8C) replaces the AUX_MM section with a self-contained `MM6` v1 predict-from-SEQ codec: header table of MM tag prefixes (`C+h?`, `C+m?`), `n_tokens` u32, per-record meta tokens (kind 0 predicted from the record's SEQ; kind 1 raw exception; kind 2 predicted from the same-name primary record's SEQ, including hard-clipped/`L=0` records and cross-block primaries stored as a global record index), exception stream, and per-block streams concatenated in the global AUX. The decoder recomputes MM strings from SEQ, defers kind-2 tokens until container decode (`mm_apply_deferred`), and random access resolves primary blocks via `bamz2_block_primaries` + `prim_buf`. Same-build 32 MiB 4T `--ref` sizes: tumor **91,470,017 B** (3.2596 b/base, -920,641 B / -0.9965% vs v5 92,390,658 B; AUX_MM 902,745 -> 5,834 B, token kinds `{0:13525, 2:1465}`, 0 exceptions), normal **41,563,780 B** (-404,663 B / -0.9642%), demo **30,126,526 B** (-227,944 B / -0.7509%); decoded raw BAM SHA-256 `a1258890…` / `656f95f8…` / `cdb6ed56…` matches v5. Legacy v2/v3/v4/v5 payloads decode (decode-only).

SF neural signal codec (`--codec signal-sf`, codec ID 13;
`src/ffi/sf_{common,s2_consts,pred,feat,codec,api,api_impl,block_impl,lzma}.{c,h}`,
`third_party/lzma-sdk/`, `src/signal/sf/{sf,codec,container}.blood`, models in
`src/signal/sf/models/`; Wave 2E, v3 codec in Wave 2G4) is a learned signal codec: SCM3
predictor/config selection + int8 MLP (NEON SDOT on arm64, scalar fallback elsewhere) + range
coder with adaptive bias, supporting ONTR and native POD5 inputs. v3 adds NF 128 features
(104..127), QAT-pf per-feature input scales, a fullW output-layer online adapter, a static
144×8 uint16 eb table (2304 B, range-coded), 16-bit h3 output layer K=2 for h3>0 models, bias
modes 17..23, and vendored LZMA_Alone model compression (codec 2; codec 0 raw, codec 1
zstd-19). Models: `model_fast64.sfm` (64×64, 45,904 B raw / 35,915 B stored),
`model_plasmid_qat384.sfm` (384×3 QAT, 442,704 B raw / 192,661 B stored), `model_ss_128.sfm`
(128×128, 78,424 B raw / 57,030 B stored), `model_chrom_128.sfm` (128×128, 84,216 B raw /
61,148 B stored), `model_plasmid_v3.sfm` (384×3, 452,016 B raw / 270,750 B stored). ONTR
containers use ONTZ codec 13 with `SF01` blocks (version 2: 36-byte header with flags bit 0
has_model / bit 1 has_header / bit 2 has_eb_table, reserved u16, n_reads u32, model_len u32,
lr_x100000 i32, decay_x100000 i32, bias_mode u8, reserved 3, ad_lr_w_x1e9 i32 at 28,
ad_group_mode i8 at 32, reserved 3, optional model pack, optional 2304-byte eb table, optional
16-byte ONTR header, 54-byte read meta × n, 8-byte params × n, rc/eb/x0 length tables, rc/eb/x0
streams); block 0 carries the model, eb table, and ONTR header, later blocks carry none; default
block size 64 MiB. POD5 containers use ONTZ codec 13 with `P5MD` block 0 (v1 raw or v2 zstd
wrapper: `P5MD`, version 2, reserved u8, reserved u16, raw_len u32, comp_len u32, zstd bytes),
`SFMD` model block (version 3, 32-byte header with model_len, lr_x, decay_x, bias_mode,
ad_lr_w_x1e9 at 24, ad_group_mode i8 at 28, model pack), `SFEB` eb-table block (version 1,
2304 bytes), `P5SG` signal blocks (version 2: 16-byte header + zstd-19 compressed SFB1 header +
streams, falling back to version 1 when compression does not help), and `P5FB` fallback blocks;
the P5MD blob table `reserved` u16 stores the VBZ version (0 current, 1 legacy 1.5.0); default
block size 8 MiB. The model is embedded in the bitstream, so `dec` needs no `--model`; `enc`
requires `--model <path>` and accepts `--sf-lr F`, `--sf-decay F`, `--sf-ad-lr-w F` (0..1,
stored ×100000 or ×1e9), `--sf-bias-mode N` (0..23), and `--sf-ad-group-mode N` (-1..23).
`info` prints SF container metadata (format, codec, blocks, raw/comp bytes, model bytes, lr_x,
decay_x, bias_mode, ad_lr_w_x1e9, ad_group_mode) and `--json`; `info --deep` is rejected for SF
containers (exit 2). `bench --codec signal-sf --model ...` encodes with 1 and N threads, checks
container byte-identity, decodes both, and verifies round-trip. Block-level `codec.decode_into`
decodes SF01 block 0 (model + header present); later blocks and POD5 blocks are not
standalone-decodable. SF encode/decode require file paths (stdin rejected) and write file
outputs atomically (temp sibling + rename). Decoders accept SF01 v1/v2, SFMD v1/v2/v3, model
codecs 0/1/2, and P5SG v1/v2. POD5 SF fixes over the prototype: zero-row reads no longer
consume a blob, uncompressed (`kind=1`) blobs are neural-coded and emitted raw, legacy VBZ blobs
recompress with the legacy 1.5.0 path, and `read_sigma` handles zero-sample reads.

### CRAM v3.1 (native codec, `--codec cram`, `--ref <fasta>` required)

Implemented in `src/cram/{cram.blood,stream.blood,cram_native.c,cram_codecs.c,cram_codecs.h,cram_tok3.c,cram_md5.c,cram_gzip.c}`
(Wave 2C, codec v2 in Wave 2G1; codec ID 11, format ID `FORMAT_CRAM = 9`, payload magic `CRAM`,
payload version 3, sequential). `enc --codec cram --ref <ref.fa> <in.bam> <out.ontz>` encodes a
BAM file to a CRAM v3.1 stream in C (no htslib) and stores raw CRAM chunks as ONTZ blocks
(default 8 MiB chunks; `raw_len == comp_len`, block flags 0); `dec --ref <ref.fa> <out.ontz>
<out.sam>` concatenates the chunks and decodes CRAM to SAM directly to the output path (atomic
temp file + rename). External CRAM files are auto-detected by the `CRAM` magic and decoded with
`dec --ref`; CRAM input is decode-only (`enc` rejects it). CRAM encode requires a BAM file path
(stdin rejected) and `--ref`; decode requires `--ref`. The C codec is self-contained for gzip
(RFC 1951/1952 dynamic-Huffman deflate + inflate) on all platforms; bzip2/lzma decode uses
system `libbz2`/`liblzma` on macOS and returns a clean unsupported error on Linux. Reader
support: methods 0/1/2/3/5 and tok3 rANS (method 8); archive blocks using methods 4/6/7 (rANS
4x8, arith, fqzcomp) and tok3 arith streams fail cleanly with `unsupported block method=N` and
leave no output.

CRAM v2 (Wave 2G1) adds dynamic-Huffman DEFLATE (hash3 lazy LZ77, stored/fixed/dynamic block
selection, level 6 chain 128 / level 9 chain 1024), MD/NM omission and regeneration for mapped
reads with sequence (verbatim fallback for unmapped, `l_seq==0`, N/N, off-end, non-ACGTN, or
deletion beyond reference), `RG:Z` omission via `DS_RG`, feature-encoding fixes (single-base
insertions `'i'` + `DS_BA`, multi-base insertions `'I'` + `DS_IN` + NUL, soft clips `'S'` +
`DS_SC` + NUL, `l_seq==0` synthetic QS 255), rANS variant pruning keyed by content id (QS
order-1 only plus RLE when adjacent-equal run fraction >= 50%; FP order-0 only; SC/IN order-1
with RLE/pack; FC/BS/DL/BA/RN/tags full search), and rANS-only selection for QS/FP/FC/BS/DL/BA.
Decode speed work: padded input buffers, branchless rANS renorm, precomputed row pointers, fast
32-way order-0/1 paths, cached block pointers, zero-copy span decode, direct QS copy, buffered
reference load (1 MB chunks), unrolled MD5, slicing-by-8 CRC32, and fast SAM formatting. Level 6
is the CLI default; level 9 is available through the native API (`encode_handle` /
`cram_encode_handle`; `cram_codecs.h` adds `content_id` to the block-compress signature) and is
covered by a fixture round-trip test.

Results (root CLI, 8 MiB blocks, level 6; CRAM stream / ONTZ container): demo_tumor
**109,228,327 / 109,229,271 B** (3.8924 b/base; -0.892% vs samtools CRAM v3.1 default
110,211,085 B, -3.704% vs Wave 2C CRAM v3 113,430,267 B), demo_normal **47,817,698 / 47,818,130
B** (3.9403 b/base; -0.805% vs 48,205,515 B, -3.449% vs 49,525,742 B), demo **39,451,337 /
39,451,705 B** (4.4187 b/base; -26.856% vs 53,936,592 B, -4.747% vs 41,417,516 B). Writer ->
htslib record SHA-256: tumor `6dfe71de…`, normal `7c707cf8…`, demo `557f9e54…`; `samtools
quickcheck` ok on all three. htslib -> reader full SAM SHA-256 matches `samtools view --no-PG -h
-T ref` on all three (tumor `dc516cf2…`, normal `fb520c2a…`, demo `7261aa72…`). Root `bench
--codec cram` on tumor (single-threaded): enc 38.4 MB/s, dec 464.8 MB/s, RSS 906.8 MB. Codec-level
level-9 tumor measurement: 109,136,964 B (3.8892 b/base). Tests: `tests/cram_tests.blood` (4
tests, including level-9 fixture round-trip) + fixtures `tests/fixtures/cram/{ref.fa,sample.bam,
sample.sam,sample_default.cram,sample_bzip2.cram,sample_lzma.cram,sample_archive.cram}`;
`sample.sam` reflects the v2 writer tag order (MD before NM).

### FAST5 and SLOW5/BLOW5 (native codecs, `--codec fast5/slow5/blow5`)

Implemented in `src/fast5/{fast5_v2,block,codec,stream}.blood` and
`src/slow5/{slow5_v2,codec,stream}.blood` with C sources `src/ffi/{fast5_v2.c,slow5_v2.c,
h5scan.c,h5scan_fast5_adapter.c,sf_block_impl.c,vbz_wrap145.c,vbz_wrap148.c,zstd145_lib.c,
zstd148_lib.c}` plus vendored zstd 1.4.5/1.4.8 (symbol-prefixed `zstd145_`/`zstd148_`) and
zlib 1.2.12 (`Z_PREFIX`). FAST5 uses `CODEC_FAST5 = 8`, `FORMAT_FAST5 = 10`, payload magics
`F5Z2` (v2) / `F5Z3` (v3, SF); SLOW5/BLOW5 uses `CODEC_SLOW5 = 9`, `FORMAT_SLOW5 = 11`,
payload magics `B5Z2` (v2 raw-zstd metadata, v4 structured metadata) / `B5Z3` (v3 raw-zstd
metadata, v4 structured metadata; SF model section; see Wave 15D below). Both use mapping A: ONTZ blocks are
`CODEC_STORE` chunks of the inner F5Z2/F5Z3 or B5Z2/B5Z3 byte stream (default 8 MiB chunks),
flags 0, `raw_len == comp_len`, CRC32C + XXH64 per chunk, footer index; decode concatenates
the STORE chunks and runs the inner decoder. `--codec fast5`/`slow5`/`blow5` emit
F5Z2/B5Z2; `--codec fast5-sf`/`slow5-sf`/`blow5-sf` require `--model <model.sfm>` and
emit F5Z3/B5Z3 with the embedded model (decode reads the embedded model and needs no
`--model`). `--ref` and `--signal-mode` are rejected; `--index` builds a `.oidx` read index
(FAST5: per-read chunk lists + inner block table; SLOW5: meta offsets + inner block table) and
`get-record`/`get-read` decode only the needed inner block(s) (FAST5 returns logical raw
Signal int16 LE bytes; SLOW5/BLOW5 returns original record bytes; `get-range` full-decodes and
slices the original file); `--verify` verifies the STORE chunks then decodes the inner stream;
`bench --codec fast5|slow5|blow5` checks single-thread/multi-thread container byte-identity
and round-trip. Results (byte-exact SHA-256):
`ssm1.fast5` 265,252 -> 55,685 B (inner 55,573 B); `single_fast5_v0.6.fast5` 31,379 ->
11,025 B; `PAF27096_pass_d9de0dac_0.fast5` 149,411,680 -> F5Z2 93,610,396 B (inner
93,609,580 B, 12 blocks) / F5Z3 92,945,118 B (inner 92,944,302 B, 12 blocks); `test1.slow5`
20,281,193 -> 4,048,238 B (inner 4,048,126 B); `test1.blow5` 6,202,664 -> 4,048,872 B (inner
4,048,760 B); `example3.blow5` 706,116 -> 657,742 B (inner 657,630 B); `paf_zstd_svb.blow5`
97,491,274 -> B5Z2 92,604,020 B (inner 92,603,204 B, 12 blocks) / B5Z3 91,909,804 B (inner
91,909,052 B, 11 blocks); `uhr_rna004_20k.blow5` 719,411,836 -> B5Z2 655,761,223 B (inner
655,756,119 B, 79 blocks) / B5Z3 644,904,128 B (inner 644,899,152 B, 77 blocks). ONTZ framing
adds 112 B for a 1-block file (16 B header + 40 B block header + 56 B footer), 816 B for 12
blocks, 752 B for 11 blocks, 5,104 B for 79 blocks, 4,976 B for 77 blocks. Final-build
(`2112a80`) SF v3 values: F5Z3 92,943,292 B, B5Z3 PAF 91,908,126 B, B5Z3 uhr 644,903,446 B
(decoded SHAs unchanged; correction 95).

### VCF4 (native VCF codec, `--codec vcf`) and Parquet table mode (`ontzip table enc|dec`)

Implemented in `src/vcf/{rans,codec,stream}.blood` (Track R5, Wave 2A VCF2, Wave 2G1 VCF3,
Wave 6C VCF4; codec ID 6, current payload magic `VCF4` columnar adaptive range coder with
persistent stream models + `VCFR` zstd raw fallback; VCF3/VCF2/VCF1 payloads decode via
`src/vcf/legacy_v3.blood`, `legacy_v2.blood`, `legacy_v1.blood` as decode-only). Accepts raw
`.vcf`, plain-gzip and BGZF `.vcf.gz` (file or stdin/stdout), auto-detected by `--codec auto`
(`.vcf`/`.vcf.gz`), supported by `enc`/`dec`/`bench`/`info`. VCF4 keeps the VCF2/VCF3 rANS core
(cross-sample same-bit QQ/GT/BD/BK/generic, semantic GT classes, QQ hi/lo trees, POS delta
bucket context, REGIONS/FORMAT/BS/BD/BK contexts, derived BI/BVT/BLT with exception dicts,
trimmed indel REF/ALT with base trees + `(ref_len,alt_len)` pair dict, SNP ref/alt base tree
conditioned on refbase, CLS/NALT) and named side streams (each raw, zstd-19 or LZMA1, with an
optional container-wide side table in Wave 12B) plus
SV/long-variant strategies (long REF/ALT via `long_bit`/length buckets + `ref`/`alt` side
streams; INFO strategies for `END`, `SVLEN`, `ANN`, `RNAMES` 122-bit UUID packing, `ClusterIDs`,
`ExactMatchIDs`, `REFWIDENED`, generic `i:<KEY>`; ID prefix/number/suffix coding). VCF4 adds
2048-context REGIONS and FMT models, length escape tree + extra bits, INDEL base model seeded
from the common prefix, INFO pattern + REGIONS encoded before REF/ALT into an early buffer,
32-context pair model, a 3-model logistic QQ mixer (`hi` 1120 ctx, `hi2` 70, `hi3` 560, 32
per-bit weights, shift 10), and a logistic POS mixer (`pos_bucket` 256 7-bit tree +
`pos_bucket2` 264, 21 weights, shift 10). Cross-block model sharing uses 8 persistent stream
models (`VCF_STREAMS = 8`, block `seq % 8`); blocks with fewer than `STREAM_MIN_RECORDS = 8192`
records are independent (`FLAG_STREAM_SPARSE = 16`): they use fresh models and reset the
stream state, avoiding stale-model drift on sparse SV blocks. Dense blocks set
`FLAG_STREAM_MODEL = 8` when they depend on a predecessor stream model. Block format: `VCF4`
magic, version 1, flags (HAS_HEADER/HEADER_ZSTD/TRAILING_NL/STREAM_MODEL/STREAM_SPARSE/
GLOBAL_SIDES), n_cols u16, n_records u32, header lengths + zstd-19 header, rc_len + rANS stream,
n_side u32 + named side entries (name, method 0 raw / 1 zstd-19 / 2 LZMA1 / 4 global slice,
raw_len u64, comp_len u64, bytes). Wave 12B adds append-only side methods 2 (LZMA1, vendored
LZMA SDK lc3 lp0 pb2 fb273 bt4, dict next_pow2 clamped to 16 MiB per block and 64 MiB in the
container-wide table, tried only when raw_len >= 1024) and 4 (container-wide slice); method 3
is reserved for DNA-CM and never emitted. When the encoder buffers >= 2 VCF4 blocks with
>= 65,536 B (and <= 1 GiB) of raw side bytes, block 0 sets `FLAG_GLOBAL_SIDES = 32`: its fixed
20-byte prefix is followed by u32 gside_len + gside blob (`u32 n_entries`; per entry u16
name_len, name, method 0/1/2, raw_len u64, comp_len u64, bytes) before the header/rc/side
section; each block's side entry then stores method 4, raw_len = slice length and comp_len =
byte offset into the per-name global stream (blocks concatenate in block order). Blocks after
block 0 may still use methods 0/1/2; `VCFR` fallback blocks pass through unchanged. `rnames_dict`
stays raw method 0; decoder caps per-side raw at 512 MiB and total global raw at 1 GiB; encoder
pending caps are 512 MiB raw side bytes or 512 MiB compressed payload, after which blocks are
finalized per-block (no second global table). `VCFR` raw fallback is unchanged. `src/vcf/rans.blood` uses a 48-entry cost vector with `col`/`col_cost`
fields; `VcfIn` in `src/vcf/stream.blood` cuts blocks at the first newline at or after
`block_size`. Streaming encode/decode uses per-stream `Shared<Mutex<Models>>` pools (up to 4
parallel encode batches, 8 parallel decode batches). Platform random access replays same-stream
predecessor blocks for dependent VCF4 blocks (`Reader.decode_block`); independent blocks decode
directly. `verify` and `index build` decode VCF sequentially with a per-stream model pool rather
than replaying per block. Lossless for arbitrary VCF text (per-field and per-block `VCFR`
fallback) and uses no reference FASTA.

Results on `corpora/wave2/giab_hg001_happy.vcf.gz` (102,304,634 B BGZF; 1,160,380,574 raw;
5,856,769 records): **20,599,546 B payload / 20,601,834 B ONTZ container** at 32 MiB blocks
(35 blocks, 28.1409 bits/record, 56.324x raw, 4.965x BGZF; -79.862% vs BGZF, -69.016% vs zstd
-19, -2.052% vs VCF3 21,033,368 B; target <= 20,612,700 B, margin 10,866 B); 64 MiB blocks
**20,592,424 B payload / 20,593,624 B container** (18 blocks, 28.1297 bits/record; -1.468% vs
VCF3 64 MiB 20,900,523 B). SV VCFs: HG002 SV Tier 1 v0.6 (25,738,211 B BGZF; 154,770,760 raw;
74,012 records) **10,468,826 B payload / 10,469,194 B container** (5 blocks, 1131.62
bits/record; -59.324% vs BGZF, -34.690% vs zstd -19, -0.033% vs VCF3 10,472,603 B); HG002 SUP
WF SV (44,040,868 B BGZF; 546,000,094 raw; 35,807 records) **20,638,834 B payload / 20,639,970 B
container** (17 blocks, 4611.38 bits/record; -53.135% vs BGZF, -25.422% vs zstd -19, -0.009% vs
VCF3 20,641,831 B); SUP 64 MiB **20,531,671 B** container (9 blocks; -0.007% vs VCF3
20,533,197 B). Decode SHA-256 matches raw on all corpora (`de5edef1…`, `acb72e39…`,
`787c06c9…`); VCF3 archives decode byte-identically. Speed (same-run baseline/current VCF3 vs
VCF4; ratio VCF4/VCF3 <= 1.5x; ambient load 10-26 plus controlled concurrent run at load
~130): GIAB enc 4T median 1.20x real / 1.15x user / 1.11x instructions, 1T 1.10x / 1.23x;
GIAB dec 4T median 1.19x real / 1.10x user / 1.14x instructions (interleaved paired median
1.18x real / 1.15x user, range 1.01-1.30x), 1T 1.16x / 1.15x, 8T 1.07x / 1.17x; Tier 1 enc
4T 0.94x / 0.99x, dec 4T 1.06x / 1.13x / 1.13x, dec 1T 1.21x / 1.15x; SUP enc 4T 0.96x /
1.00x, dec 4T 1.00x / 1.03x / 1.02x, dec 1T 0.97x / 0.97x. Controlled concurrent (4 CPU-bound
workers): GIAB enc 1.08x real / 1.15x user, GIAB dec 1.25x / 1.20x, Tier 1 enc 0.95x / 1.01x,
Tier 1 dec user 1.29x / insn 1.13x (real 1.59x is 0.2 s scheduling noise), SUP enc 1.06x /
1.01x, SUP dec 0.98x / 1.00x. Peak RSS medians: GIAB enc 245.9 -> 254.8 MB (+3.6%), GIAB dec
163.8 -> 180.4 MB (+10.1%), Tier 1 dec 224.2 -> 236.8 MB (+5.6%), SUP dec 370.0 -> 373.1 MB
(+0.8%); concurrent GIAB enc +0.3%, dec +12.8%, Tier 1 enc +1.7%, dec +5.9%, SUP enc -5.4%,
dec +0.3%. Bench Tier 1 multi-dec output (199.7 MB/s vs baseline binary 498.7 MB/s) is
dominated by the current bench harness's sequential memcmp, not CLI decode (195 ms vs 172 ms,
1.13x). Tests: 17 in
`tests/vcf_tests.blood` (VCF3 legacy decode, stream dependency/sparse reset, 8191/8192 boundary,
multi-block persistent CLI 1T/4T round-trip, verify, index, get-record, VCF3 magic, cost 48,
SV/structured INFO, corruption, helper primitives); legacy conformance 49/49 (15 legacy, 34
current; new `vcf4` fixture). Full experiment record: `experiments/vcf4/RESULTS.md`.
**Wave 12B (2027-01-01) — side-stream LZMA1 + container-wide side table.** Payload version
stays 1; new containers decode byte-identically on the current build and old readers fail
cleanly (`CodecError.Truncated` on block 0's gside prefix / `Invalid` side method, exit 1).
Results (32 MiB blocks, 4T): SUP **20,639,970 -> 19,668,485 B** (-971,485 B, -4.707%; side
bytes 19,680,369 -> 18,708,254), Tier1 **10,469,194 -> 9,795,367 B** (-673,827 B, -6.436%;
sides 9,269,797 -> 8,594,534), GIAB **20,601,834 -> 20,599,877 B** (-1,957 B; sides 18,180 ->
16,143); decoded SHA-256 unchanged (`787c06c9…` / `acb72e39…` / `de5edef1…`). Side-table
breakdown (raw -> comp): SUP `ann_f9` 127,209,967 -> 2,542,950, `ann_rest` 66,256,714 ->
1,061,621, `alt` 8,061,540 -> 933,991, `ref` 5,998,769 -> 884,555, `rnames_dict` 12,789,817
raw; Tier1 `ref` 26,517,520 -> 4,136,326, `alt` 10,695,449 -> 1,606,012, `cluster_ids`
1,896,016 -> 728,447. Per-block LZMA alone (no global table) was measured at SUP 20,069,371 B
/ Tier1 10,126,639 B (-913,154 B combined); the container-wide table adds -732,158 B on the
SV pair. Encode cost rises (same-load back-to-back vs baseline, load 15-30): SUP 6.64 ->
52.56 s wall, 20.32 -> 61.48 s user, RSS 845 -> 1,818 MB; Tier1 8.00 -> 22.23 s wall, 19.81 ->
26.88 s user, RSS 660 -> 841 MB; GIAB 7.60 -> 9.21 s wall (user 12.52 -> 13.14 s), RSS 257 ->
391 MB. Decode to `/dev/null` 4T: SUP 0.25 -> 0.41 s / RSS 378 -> 564 MB, Tier1 0.21 -> 0.48 s
/ RSS 229 -> 270 MB, GIAB 6.42 -> 6.10 s / RSS 181 -> 186 MB (rANS-dominated wall noise; user
11.04 -> 11.39 s), because the whole global side table is decompressed at container open;
get-block/get-record/get-range pay the same table cost (Tier1 0.38-0.43 s). DNA-CM (method 3) was rejected for default use: against
these whole-stream LZMA sizes the H2 `dnacm3` prototype adds only ~57 KB across the four
REF/ALT streams (Tier1 `alt` -61,819 B, SUP `alt` -3,014 B, SUP `ref` -1,808 B, Tier1 `ref`
+9,390 B worse) while costing ~20 s extra decode (~2.5 MB/s CM decode vs 150-780 MB/s LZMA
decode) and ~335 MB/state; per-block CM (-232,986 B vs per-block LZMA in H2) is mostly
subsumed by the whole-stream table. Tests: 3 new in `tests/vcf_tests.blood` (per-block LZMA
method + corrupt fail, global table roundtrip/isolation/corruption, multi-block CLI 1T/4T
byte-identical + verify/get-block/index/get-record); suite 310/310.

Parquet mode: generic lossless container on `.parquet` is a byte-identical STORE wrapper
(+816…+1,264 B); table mode (`tools/parquet_ontz.py` + `src/table/` PQTZ + `ontzip table
enc|dec`) routes FASTQ-shaped tables to FQZ4 (84,034,209 B archive / 84,033,981 B core on
gm24631, -11.3% vs Parquet L19), SAM-shaped tables to BAMZ (117,063,668 B archive /
117,063,008 B core no-ref; 109,755,205 B archive / 109,754,545 B core `--ref chr20.fna` on
demo_tumor; -10.0% / -15.6% vs Parquet L19, -0.06% vs CRAM v3.1 L9) or PQTZ columnar
(85,824,761 B FASTQ, 114,114,912 B SAM no-ref); table equality + canonical hash match; E1 table
conformance PASS on `happy_200k.pqt0` (46,308,825 B → 2,679,370 B, 17.28x, edges 11/11).

### BEDZ v2 (native BED codec, `--codec bed`)

Implemented in `src/bed/{codec,stream,gz}.blood` + `src/bed/gz_ffi.c` (Wave 2A BEDZ, Wave 2G1
BEDZ v2; codec ID 10, format ID `FORMAT_BED = 8`, payload magic `BEDZ` version 2). Accepts plain
BED, plain-gzip `.bed.gz` and BGZF `.bed.gz` (file or stdin/stdout), auto-detected by `--codec
auto` (`peek_is_bed`), supported by `enc`/`dec`/`bench`/`info`. BEDZ v2 blocks are self-contained
columnar rANS payloads: CHROM dict + same-as-prev; START delta/gap mode selection with rich
contexts (BED3 `(pb7,p2b7,plb7,changed)` 1024 ctx + extra mode 1; end-derived DNA
`(pb7,ema4,plb7,currl7,changed)` 16,384 ctx + extra mode 2; v1-like `(pb7,avg4,changed)` 256 ctx
below `RICH_MIN_LINES = 100,000` lines per block); END length bucket+extra; INT_DELTA;
INT_SMALL/INT_SMALL8; FLOAT_FIXED; DICT (order-2 `prev*dict_size+prev2` when rich and
`1 < dict_size <= 64`, else order-1); DERIVED 0-bit rules (`D_START`, `D_END`, `D_CHROM`,
`D_NAME_P1`, `D_NAME`, `D_NAME_US`, `D_START_P1`, `D_END_M1`, `D_COPY_COL`, `D_END_LEN_COL`,
`D_SUB2`, `D_SUB3`, `D_PCT`); DNA (length + 3-bit base tree, rich context `(prev,prev2,prev3,
prev4,first,idx,len7)` 186,624 ctx); DNA_ALT paired alt column (alt length bucket tree 256 ctx,
SNP alt base 125 ctx `(ref_code,last_ref,last_alt)`, non-SNP prefix/suffix trees + mid bases);
STRING (length + order-1 byte tree); per-line regular bit with raw-line fallback; whole-block raw
zstd-19 fallback; header zstd-19; CRLF/no-trailing-newline flags. `src/bed/codec.blood` exposes
`encode_into`/`decode_into` (and `encode_container`/`decode_container` for tests) and reuses
`ontzip.vcf.rans` and `ontzip.bam.zstd`. `src/bed/stream.blood` splits at line boundaries (block
0 carries leading header lines), defaults to 32 MiB blocks via `effective_block_size` (maps the
8 MiB default to 33,554,432), parallelizes encode/decode with `std.tasks.par_map`, and provides
`decode_prefixed`, `decode_container_mem`, `decode_compare_mem`, `bench`, `looks_like_bed`,
`looks_like_bed_text`, `path_is_bed`, `split_bed_ranges`. `src/bed/gz.blood` provides the `GzC`
service; `src/bed/gz_ffi.c` is a self-contained RFC 1951/1952 gzip/BGZF inflater (no zlib
headers/libz; concatenated members, CRC32/ISIZE verification, probe/fill two-pass), verified
against `gzip -dc` SHA-256 on both BED.gz corpus files. gzip/BGZF BED input is stored
decompressed and `dec` emits plain BED (logical lossless, not byte-identical `.bed.gz`); plain
BED round-trips byte-identically.

Results on 7 real files (32 MiB default; BEDZ container / root ONTZ container): GIAB BED
166,794,900 → **10,745,551 / 10,745,826 B** (5 blocks; 15.522x raw; -66.090% vs zstd -19,
-73.814% vs gzip -9, -67.502% vs bgzip -l 9, -5.236% vs BEDZ v1); BED18 pileup 417,539,127 raw /
55,948,955 BGZF → **7,133,924 / 7,134,583 B** (13 blocks; 58.529x raw; -81.561% vs zstd -19,
-86.764% vs gzip -9, -84.635% vs bgzip -l 9, -87.249% vs original BGZF, -32.234% vs BEDZ v1);
draft 11,495,169 raw / 3,836,289 BGZF → **1,213,935 / 1,214,018 B** (1 block; -49.414% vs zstd
-19, -68.121% vs gzip -9, -25.936% vs v1, 3.160x smaller than BGZF); trf 7,594,623 →
**963,064 / 963,147 B**; calls 228,074 → **962 / 1,045 B**; v4.2.1 11,494,021 →
**1,214,448 / 1,214,531 B**; sv_tier1 725,960 → **119,525 / 119,608 B**. Full 7-file table in
§4. Root `bench --codec bed` (4T): GIAB enc 193.0 / dec 259.4 MB/s, RSS 412.1 MB; pileup enc
454.5 / dec 719.1 MB/s, RSS 1,051.3 MB. Legacy BEDZ v1 archives decode (decode-only); BEDZ v2
is current.
Tests: 20 in `tests/bed_tests.blood` (added arithmetic derived rules, rich models/DNA alt/dict
100k-line test, gap mode/container version); selftest 11/11 (adds "bed codec round-trip").

Codec interface (each codec module):

```
pub fn encode_into(raw: [u8], mut out: Bytes) fails { CodecError }
pub fn decode_into(comp: [u8], raw_len: u64, mut out: Bytes) fails { CodecError }
```

Blocks are independent; a block boundary must fall on a record boundary for SIGNAL/FASTQ (encoder
extends to the next boundary and sets block flags bit 0). Decoder verifies comp CRC32C before
decode and raw CRC32C + XXH64 after decode. `raw_len` is validated before allocation: `raw_len <=
block_size`, or `block_size + 4 MiB` for record-aligned blocks (`ONTR_EXTENSION_CAP`), global cap
`MAX_DECODE_RAW = MAX_BLOCK_SIZE + 4 MiB`. For ONTR streams with a single record larger than the
requested block size, the encoder raises the file header `block_size` to cover the largest record
(capped at `MAX_BLOCK_SIZE = 64 MiB`) and stops accumulating before a block would exceed
`block_size + 4 MiB`; the decoder contract is unchanged.

### CLI

```
ontzip enc   [--profile fast|balanced|max|archive] [--codec auto|signal|signal-fast|signal-rice|signal-levels|signal-speed|signal-speed-rice|signal-edge|signal-scm|signal-scm2|signal-scm3|signal-sf|fastq|fastq-cons|fqz5|fastq-nn|fqz9|bam|bam2|cram|vcf|bed|pod5|fast5|fast5-sf|slow5|slow5-sf|blow5|blow5-sf|store|delta]
             [--signal-mode max|fast|rice|levels|speed|speed-rice|edge|scm|scm2|scm3] [--ref <ref.fa>] [--paf <reads.paf>] [--model <model>] [--sf-lr F] [--sf-decay F] [--sf-bias-mode N] [--block-size N] [--threads N] [--verify] [--index] [--json] [in] [out]
ontzip dec   [--threads N] [--ref <ref.fa>] [--model <model>] [--json] [in] [out]
ontzip info  [--json] [--deep] [--ref <ref.fa>] [--index <sidecar>] <file>
ontzip verify [--json] [--ref <ref.fa>] <file>
ontzip profiles [--json]
ontzip codecs [--json]
ontzip index build <container> [sidecar] [--ref <ref.fa>] [--threads N] [--json]
ontzip index show <sidecar> [--json]
ontzip get-block <container> <seq> [out] [--ref <ref.fa>] [--threads N]
ontzip get-range <container> <offset> <length> [out] [--ref <ref.fa>] [--threads N]
ontzip get-record <container> <ordinal> [out] [--index <sidecar>] [--ref <ref.fa>] [--threads N]
ontzip get-read <container> <uuid> [out] [--index <sidecar>] [--ref <ref.fa>] [--threads N]
ontzip recover <container> [out] [--rebuild] [--ref <ref.fa>] [--report path] [--json]
ontzip bam2sam [in] [out] [--ref <ref.fa>] [--threads N]
ontzip bench [--codec ...] [--signal-mode ...] [--ref <ref.fa>] [--model <model>] [--sf-lr F] [--sf-decay F] [--sf-bias-mode N] [--block-size N] [--threads N] [--breakdown] [file]
ontzip bench-random <container> [--samples N] [--seed N] [--range-len N] [--ref <ref.fa>] [--json]
ontzip bench-recovery <container> [--ref <ref.fa>] [--json]
ontzip table enc|dec [--mode auto|columnar|fastq] [in] [out]
ontzip selftest
ontzip pod5-to-ontr <in.pod5> <out.ontr> [--stride N] [--limit N]
ontzip --help | -h | help
```

`in`/`out` omitted or `-` means stdin/stdout. `bench` runs in memory and prints bytes, ratio,
encode/decode MB/s, peak RSS, SHA-256/CRC round-trip status; `--breakdown` adds per-stage decode
timings for all codecs, and stdin is accepted for ONTR/FASTQ/BAM/BAM2/VCF/POD5/BED/gzip FASTQ
(CRAM bench requires a BAM file path and `--ref`). `--codec bed` defaults to 32 MiB blocks;
gzip/BGZF BED input is stored decompressed and `dec` emits plain BED (logical lossless).
`--codec cram` requires a BAM file path and `--ref`; CRAM input is decode-only (`dec --ref`);
CRAM decode supports methods 0/1/2/3/5/8 (bzip2/lzma on macOS only); archive methods 4/6/7 and
tok3 arith are not decoded. `--codec fast5`/`slow5`/`blow5` encode whole files to F5Z2/B5Z2;
`fast5-sf`/`slow5-sf`/`blow5-sf` require `--model <model.sfm>` and emit F5Z3/B5Z3 with the
embedded model (decode needs no `--model`); `--ref` is rejected; `--index` builds a `.oidx`
read index for `get-record`/`get-read` (FAST5 raw Signal bytes; SLOW5/BLOW5 original record
bytes). `--codec signal-sf` requires `--model <model.sfm>` for encode/bench
and ONTR or POD5 file input; decode reads the embedded model and needs no `--model`;
`--sf-lr`/`--sf-decay`/`--sf-ad-lr-w` are in 0..1, `--sf-bias-mode` is 0..23, and `--sf-ad-group-mode` is -1..23. `enc` without `--profile` keeps legacy defaults (codec
`auto`, signal mode `fast`, 8 MiB blocks); `--profile` selects the 4×6 plan in
[PLATFORM.md](PLATFORM.md). `enc`/`dec`/`table` write file outputs to a sibling temp file and
rename on success; gzip FASTQ/ONTR inputs are stream-decompressed automatically (not with
`--ref`, `fastq-cons`, or `fastq-nn`; pipe `gzip -dc` for those); `fastq-nn` (FQZ9) encodes
whole FASTQ files with the built-in gm model or `--model <model.bin>` (decode needs no model
file; `--threads` 1..4; `--ref` without `--paf` is rejected; `--ref <ref.fa> --paf
<reads.paf>` emits an FQZ9 v3 reference-relative archive (minimap2 ONT PAF with `cs:Z:` short
tags; decode requires `--ref`; sequential-only, so `--random-access`/`--chunk-bases` are
rejected with `--ref`; `--index` builds a full-decode `.oidx`); `--random-access`/
`--chunk-bases`/`--index` without `--ref` emit an FQZ9 v2 chunked archive for record/range
access); `table` rejects `--threads`,
`--ref`, and unknown `--mode` values
(including `sam`) with exit 2. (Earlier SPEC had the typo `ontzib info`; corrected to
`ontzip info`.)

### Platform layer (Wave 2B, integrated in `src/platform/`)

- **Profiles** (`src/platform/profiles.blood`): `fast`, `balanced`, `max`, `archive` resolve to
  per-format codec/mode/block-size plans (24-row matrix = 4 profiles × 6 formats; `resolve`
  also handles BED). `archive` = `max` + post-encode verification + sidecar record index.
  Wave 2B verified on the root build: signal fast 57,484,252 B (54 blocks) / balanced
  56,307,718 B (16 blocks) / max 56,092,001 B (2 blocks); FASTQ gzip streaming fast 87,700,166
  B (30 blocks FQZ1, 3,886 records, 123,012,560 bases) / archive 85,626,905 B (4 blocks FQZ4,
  verified=true, index 3,886 records / 15,704 B); BAM `demo.bam --ref demo.fasta` fast
  39,582,837 B (4 blocks); VCF fast 21,191,237 B (35 blocks, 2.70 s / 429.8 MB/s encode, RSS
  289.4 MB); POD5 `chrom_acc_576.pod5` fast 232,393,550 B (73 blocks); BED tiny fast 211 B
  (format bed, BEDZ, records 3); table `happy_200k.pqt0` 2,679,418 B (SHA-256 `e4960af6…`).
- **Registry** (`src/platform/registry.blood`): `codecs --json` emits `ontzip.registry.v1`
  with codec IDs 0–7, 8 (FAST5, magics `F5Z2`/`F5Z3`), 9 (SLOW5, magics `B5Z2`/`B5Z3`),
  10 (BED, `BEDZ` v1/v2), 11 (CRAM), 12 (FASTQ_NN, `FQZ9` v1/v2/v3 + legacy `FQZ6`), and 13
  (SIGNAL_SF, SF v3), payload magics, format versions, status, random-access class, and
  compatibility policy (container version 1, append-only IDs/magics, monotonic payload
  versions, legacy decode-only paths for FQZ2/FQZ4 v1/FQZ6/VCF1/VCF2/BEDZ v1/BAMZ v2/v3/v4/v5/SKAL/
  SF01 v1/SFMD v2; FQZ5/FQZ9 v1/FQZ6/CRAM/SF sequential-only, while FQZ9 v2, FAST5, and SLOW5
  have record-level random access via `.oidx`). See `docs/COMPATIBILITY.md`. CRAM is
  explicit-only; the profile matrix remains 24 rows (4 profiles × 6
  formats).
- **Info JSON** (`src/platform/info.blood`): `ontzip.info.v1` schema (`info --json [--deep]
  [--ref] [--index]`), text renderer with `schema`, `format`, `record_index`, `integrity`, and
  per-block `magic`/`ver`/`access`; AUTO header format detection from block 0 payload magic;
  POD5 disambiguation (`format.name=pod5`, `payload_magic=P5MD`, `container_codec_id=1`,
  `container_codec=signal`); POD5 deep `records` = `reads` (P5SG ONTR records), `samples` from
  P5MD; BAM deep `bases` sums `l_seq` at record offset +20 (fixed). `codec_counts` includes
  `fastq_nn` (block codec 12); for `fastq-nn` containers the blocks are STORE chunks of the
  FQZ9 archive (mapping A), so `raw_bytes`/`payload_bytes` count the archive chunks and
  `--deep` decodes the whole archive to report FASTQ `records`/`bases` (`format.payload_magic`
  is `FQZ9`). FAST5/SLOW5 containers report `format.name=fast5`/`slow5`,
  `payload_magic=F5Z2/F5Z3`/`B5Z2/B5Z3`, `container_codec_id=8/9`, `access=record`, and
  omit record counts; `raw_bytes`/`payload_bytes` count the inner stream chunks. FQZ9 blocks
  report `access=record` (v2 chunked archives).
  `info --json/--deep/--ref/--index` on stdin rejected with exit 2.
- **Index and random access** (`src/platform/index.blood`): footer block index + sidecar
  `.oidx` record index (`index build/show`, `get-block`, `get-range`, `get-record`,
  `get-read`), `Reader` with `pread` block payloads, FQZ5 sequential replay, POD5/BAM/BAM2/VCF
  payload dispatch. `fastq-nn` v2 archives support `index build` (chunk headers only),
  `get-record`/`get-read`/`get-range` (overlapping chunks only); v1 archives fall back to
  full-archive decode. FAST5/SLOW5 (codecs 8/9) support `index build` (inner block table +
  per-read chunk lists / meta offsets) and `get-record`/`get-read` by decoding only the needed
  inner block(s); `get-range` full-decodes and slices the original file; `get-region` fails
  cleanly (no region index). Wave 2B verified get-block/get-range/get-record/get-read on ONTR (UUID from
  record 1), FASTQ (record 2), and POD5 (record 0 with `--index`); `bench-random
  signal_fast.ontz --samples 20 --range-len 4096` → index_load 387 µs, block median 5,328 µs
  (502.1 MB/s), range median 4,658 µs, record median 4,308 µs, 0 errors.
- **Recovery** (`src/platform/recovery.blood`): `recover [--rebuild] [--report] [--json]` and
  `bench-recovery` (10 variants). Wave 2B verified truncate-footer recovery reproduces
  `signal_subset.ontr` raw bytes; corrupt payload + `--rebuild` passes `verify` with 53/54
  blocks; `bench-recovery signal_fast.ontz` all 10 variants `verified=true`,
  `truncate_footer`/`corrupt_payload` `rebuilt_ok=true`.
- **Verify** (`src/platform/api.blood`): `verify [--json] [--ref]` decodes every block and
  checks comp CRC32C, raw CRC32C, raw XXH64; corrupt container exits 1 with `blocks_failed: 1`
  and `checksum_mismatch`. For `fastq-nn` containers it verifies the STORE chunks and then
  decodes the whole FQZ9 archive, reporting `raw_bytes` as the decoded FASTQ length. For
  FAST5/SLOW5 containers it verifies the STORE chunks and then decodes the inner F5Z2/F5Z3 or
  B5Z2/B5Z3 stream.
- **Interop** (`src/platform/interop.blood`): `bam2sam` streams file inputs block-by-block
  (stdin buffered), matches `samtools view -h --no-PG` SHA-256 `7261aa72…` on raw `demo.bam`
  and on the ONTZ BAM container with `--ref demo.fasta`; BAM2 container `small.bam` matches
  samtools; `pod5-to-ontr --stride 4` on `chrom_acc_576.pod5` matches `signal_subset.ontr`
  SHA-256 `b647f6ca…`.
- **Atomic output and validation**: `enc`/`dec`/`table` write `<out>.tmp.<ns>` and rename on
  success (`src/platform/fmt.c` `ontzip_rename`/`ontzip_unlink`); failed enc/dec/table preserve
  an existing sentinel output and leave no output/tmp; oversized BAM/VCF records (4.5 MB
  record/line) fail `enc` with `CodecError.TooLarge` (exit 1) and no output; `table --threads`,
  `--ref`, `--mode sam` exit 2; gzip + `--ref`/`fastq-cons`/`fastq-nn` exit 2.
- **Streaming gzip FASTQ**: `GzBlockReader` streams single/multi-member gzip through the block
  encoder; pathological all-A gzip and multi-member gzip round-trip byte-exactly; `bench`
  accepts gzip FASTQ stdin with `--breakdown`.
- **Tests**: 11 new platform tests in `tests/platform_tests.blood` (profiles/registry, info
  JSON + POD5 disambiguation, deep stats, index/random access, verify/recovery, gzip streaming
  and rejections, table flags/atomic output, bench stdin/breakdown, bam2sam/interop,
  Parquet/PQT0 detection + oversized records, archive profile verify+index); root suite
  211/211, selftest 24/24.

### ONTC v1 archive recipes (Wave 2G2, Wave 6E, Wave 7A, Wave 7C)

ONTC v1 archives store a per-member `kind` byte, content codec, and outer `recipe` ID
(append-only; see `docs/COMPATIBILITY.md`). Recipes are stored in member metadata and
reference other archive members or reconstruct logical content from chunked data:

- `0` none / `kind` raw, `kind=3` ONTZ container (opaque chunked container content),
  `kind=4` ref (FASTA recipe + contig table), `kind=5` FASTA recipe.
- `1` gzip (`RECIPE_GZIP`): 1-byte level + u16 header length + header/trailer bytes; logical
  content is chunked inflated bytes and recompressed with the same level/header/trailer.
- `2` BGZF (`RECIPE_BGZF`): per-block raw/compressed lengths + compression method/level
  (libdeflate 1.27 levels 6/7, zlib 6/9) or stored exception bytes + 26-byte BGZF template.
- `3` FASTA (`RECIPE_FASTA`): per-contig sequence-only content + header/width/trailing recipe.
- `4` bam-fastq (`RECIPE_BAM_FASTQ`, `kind=6`, `BFQ1` v1; Wave 7A): FASTQ member whose
  column 3 names an earlier `ontz` BAM member; reconstructs FASTQ from the decoded raw BAM
  (`samtools fastq -T '*'` semantics) with implicit order + exception lists + extras; 44 B
  for the zero-exception demo pair.
- `5` cram-recipe (`RECIPE_CRAM`, `kind=7`, `CRR1` v1; Wave 7C): leading u32 LE BAM member
  index + magic `CRR1`, 26-byte CRAM file definition, header container (container 0)
  verbatim, container count, per data container `nrec` + raw compression-header/slice-header/
  core block bytes + per-external-block `cid` + 1-byte kind (0 raw, 1 libdeflate gzip level 1,
  2 libdeflate gzip level 6, 3 htscodecs rANS Nx16 + 1-byte order byte), EOF container bytes.
  `best`-mode CRAM inputs probe earlier `ontz` `bam2`/`bam` BGZF-recipe members, rebuild the
  CRAM from the BAM member + reference via `encode_slice_records`, and accept only on exact
  SHA-256/size match; otherwise the CRAM is stored raw. Extraction re-decodes the referenced
  BAM2 member (materializing the reference once when BAM/CRAM share ref name + needed
  contigs), rebuilds the CRAM in C, streams it while hashing, and verifies SHA-256/logical
  SHA-256 and sizes. Encoder-version dependent (htslib 1.25 / htscodecs 1.6.7 / libdeflate
  1.27; vendored `third_party/htscodecs/`); unsupported block methods, other encoder
  versions/settings, non-SAM-identical BAMs, or cross-contig multi-ref slices fall back to
  raw at encode time. `corpus range` rejects cram-recipe members (`Unsupported`).

### ONTC archive version 2 (Wave 8D)

`src/corpus/archive.blood` writes header version 2 (`VERSION = 2`; v1 = 1). The 96-byte header
is unchanged except byte 4 = 2 and byte 6 = metadata codec (`META_ZSTD = 0`, `META_LZMA = 1`;
v1 has no metadata codec byte and always uses zstd); bytes 8..32 hold min/max chunk,
block_size, n_members, n_refs, n_chunks, n_blocks; 40 meta_off, 48 meta_comp_len, 56
meta_raw_len, 64 data_off; 80 header CRC32C over bytes 0..80; 84 metadata CRC32C over the raw
metadata. The 24-byte block table entry is unchanged (u64 offset, u32 comp_len, u32 raw_len,
u8 codec, 3 pad, u32 raw CRC32C). Block codec IDs are append-only: `BLOCK_RAW = 0`,
`BLOCK_ZSTD = 1`, `BLOCK_LZMA = 2` (Wave 8D), `BLOCK_DNA_CM = 3` (Wave 12A), `BLOCK_DNA_CM2 = 4` (Wave 15B). `flush_block` stages each raw block in
`pending`; `drain_pending` compresses up to `min(max(threads, 1), 8)` pending blocks
concurrently (`std.tasks.par_map` over `compress_block`) and then appends block-table entries
and payloads in original block order (Wave 10C), so archive bytes are identical to the
sequential writer. Each block is compressed with zstd-19 (`level`; default 19) and stored as
`BLOCK_ZSTD` when `comp_len < raw_len` (raw otherwise); unless `--no-lzma`, LZMA is also tried
when zstd-19 is <1% smaller than raw (`cn * 100 < raw_len * 99`) and the smaller of the two is
kept (Wave 11C removed the level-1 probe that skipped zstd-19/LZMA on blocks with <1% zstd-1
gain; 28 raw blocks now store as zstd, saving 386,938 B of block bytes in the 16-member
archive); DNA-CM (Wave 12A) is also tried unless `--no-dna-cm` when the block is a DNA
candidate (no NUL bytes, ≥90% uppercase A/C/G/T, 64 B..256 MiB) and kept when strictly smaller
than the current best (including raw); Wave 15B encodes DNA candidates of at least 1 MiB
(`DNA_CM2_MIN_BLOCK = 1_048_576`) with codec 4 and smaller candidates with codec 3 (the
threshold keeps small DNA blocks, where the 2^24-state codec 4 tables cost more than they
save, on codec 3 and old-reader-compatible); LZMA is LZMA1 alone format, lc=3 lp=0 pb=2 fb=273
bt4 mc=0, dictionary = next power of two of raw_len clamped to [4 KiB, 16 MiB], through
vendored `third_party/lzma-sdk/` + `src/ffi/sf_lzma.c`. Decode checks the block CRC32C for all
block codecs. v2 metadata: member chunk ids are zigzag-delta varints (previous id starts at 0;
ids validated in `[0, n_chunks)`); chunk table is a bare `n_chunks × u32 LE` raw-length array
(v1: 32 B/entry with 16 B SHA-256 prefix, raw_len, block_id, offset, CRC32C); `chunk_block` and
`chunk_off` are reconstructed at open by walking blocks in order and requiring chunks to tile
every block exactly; metadata is compressed with the smaller of zstd-19 and LZMA (byte 6);
`meta_crc` covers the raw metadata. `open_archive` accepts v1 and v2, validates the block table
(raw_len 1..268,435,456, comp_len ≤ raw_len, offsets inside `[96, meta_off)`, codec ∈
{0,1,2,3,4}), rejects unknown versions (`bad version`) and metadata codecs (`unknown metadata
codec`), and rejects v2 chunk tables that do not tile the block table. Wave 8F (D26) adds
bounds checks for every metadata length and count field before allocation/indexing (both v1
and v2): header `meta_off`/`meta_comp_len`/`meta_raw_len` caps and overflow guards (raw ≤ 1 GiB,
comp ≤ 2×raw + 1 MiB), `meta_need` for each member header/string/hash/recipe/needed-contig
read, v2 chunk-id varints capped at 5 bytes/35 bits and validated in `[0, n_chunks)`, v1/v2
chunk-table and block-table byte lengths checked against remaining metadata, ref member index
and contig ranges bounded by the ref member `raw_size`, member chunk-count sum checked against
`content_size`, and kind 6/7 recipe lengths bounded by the remaining metadata. Crafted OOB
metadata with recomputed CRCs fails cleanly with `CorpusError.Invalid` (CLI exit 1) rather
than trapping. `corpus info` prints
`archive: ONTC v1` or `archive: ONTC v2`. v2 drops the per-chunk CRC32C and 16-byte chunk hash
from disk (encode-time dedup still uses the in-memory 16-byte hash; block CRC32C and full
member SHA-256/logical SHA-256/size checks remain). `corpus range` on ONTZ+BGZF members: VCF
and BED assemble the ONTZ container in memory, check its full SHA-256/size, and decode only the
container blocks overlapping the requested logical range via
`vcf.stream.decode_container_range_mem` / `bed.stream.decode_container_range_mem` (Wave 10C;
BED blocks are self-contained; VCF4 blocks with `FLAG_STREAM_MODEL` also replay their stream
predecessor chain back to a non-dependent block or the stream's first block), returning only
the requested overlap slices, then rebuild only the requested BGZF blocks from the recipe;
BAM/BAM2 (Wave 11B) scan the BGZF recipe for the overlapping BGZF blocks and raw span, write
the container to a temp file (verifying the full container SHA-256 and size), build the BAM
reference in memory from the reference member's FASTA-recipe content chunks when available
(otherwise materialize the needed contigs to a temp FASTA), validate the container codec,
non-empty entry table and raw length against the member metadata, and decode only the
overlapping ONTZ blocks with `Reader.read_raw_range_partial` (BAM2 v4+ single-block ranges
decode standalone with cross-block dependency closure; multi-block ranges and single blocks
whose QUAL-block count reaches 3/4 of the container's block count, e.g. the q=12 blocks of the
12-block tumor container, use the container-level batched decode once and copy the overlapping
slices), then rebuild only the requested BGZF blocks from the recipe. No decoded BAM temp file or full decoded BAM buffer is created; the output is
byte-identical to full extraction and the full container SHA-256/size and header/index checks
remain (inner block CRC/xxh checks cover the decoded blocks). Other ONTZ members reject range
(`range extraction not supported for ONTZ members`).
### ONTC DNA-CM block codec (Wave 12A)

`src/ffi/dnacm.c` adds `BLOCK_DNA_CM = 3` (append-only block codec ID after `2`), a
pure-integer DNA context-mixing coder ported from the verified `dnacm3` prototype (CM_MIX=3,
CM_CAP=31, APM disabled). Encoder selection: `compress_block` always tries zstd-19 (`BLOCK_ZSTD` when smaller
than raw), tries LZMA (unless `--no-lzma`) when zstd-19 is <1% smaller than raw, then tries
DNA-CM when `--no-dna-cm` is not passed and `corpus_dnacm_is_candidate` accepts the block (no
NUL bytes, ≥90% uppercase A/C/G/T, raw length 64 B..256 MiB); the smallest output wins
(including raw). Blocks with NULs or <90% uppercase ACGT (for
example block 28 of the 16-member archive, a mixed FASTA tail + BAM container block at 52%
ACGT) are skipped and stay zstd/LZMA/raw. DNA-CM payload format: u64 LE raw_len, u32 LE run
count, then each maximal non-ACGT run as varint gap from the previous run end, varint run
length, u8 byte value (non-zero), followed by an arithmetic-coded bitstream of 2 bits per raw
byte position: ACGT bases are coded with the context-mixing model (direct context orders 1..8
plus hashed orders 10,12,14,16,18,20,24,32 at 2^23 states, count-adaptive 22-bit probability +
10-bit count state maps, 4-context logistic mixer keyed by bit position and match state,
16/24-mer verified match model), while non-ACGT positions are coded as `A` and restored from
the mask on decode. Lookup tables (stretch/squash) are embedded constants generated from the
prototype's `init_tables`, so encoder and decoder are bit-identical across platforms without
libm. The decoder validates raw_len against the block table, run count ≤ raw_len, strict
varints, runs inside raw_len, and non-zero mask bytes, rejecting malformed payloads with
`block dna-cm failed`; the block CRC32C is then checked (`block crc mismatch`). Old readers
(pre-Wave-12A builds) reject archives containing codec 3 at open with `corpus: invalid: bad
block table entry` (exit 1, no partial output). `corpus create --no-dna-cm` disables DNA-CM
block candidates (zstd-19/LZMA only); `corpus extract --threads N` decodes chunked
raw/gzip/BGZF/FASTA member blocks in parallel windows of up to 4 blocks (`ParChunks` in
`src/corpus/extract.blood`), bounding decode memory. Measured on the 28 DNA blocks (blocks
0–27: `chr20.fna`, `demo.fasta`, and the `tb_nc000962.3.fasta` body; 235,054,547 raw bytes,
234,089,323 ACGT bases): LZMA 53,490,329 B → DNA-CM 50,827,639 B, saving 2,662,690 B
(−4.9779%), 1.828031 → 1.737034 bits/base; full-archive numbers are in `docs/BENCHMARKS.md`
Wave 12A and `docs/EXPERIMENTS.md`.

### ONTC DNA-CM2 block codec (Wave 15B)

`src/ffi/dnacm.c` adds `BLOCK_DNA_CM2 = 4` (append-only block codec ID after `3`), a port of
the B4 `cm_dna` prototype with its fixed best parameters: direct context orders 1..8 plus 12
hashed orders (9, 10, 12, 13, 14, 16, 18, 20, 22, 24, 28, 32) at 2^24 states, count-adaptive
22-bit probability + 10-bit count state maps (cap 31), three logistic mixers (mix 0
contexts), two APM/SSE stages (rate 7, blend 2), 16/24-mer verified match model, and
mask-aware skipping of non-ACGT positions (only ACGT positions enter the arithmetic stream
and context history; non-ACGT runs come from the shared RLE mask framing). The payload
framing is identical to codec 3: u64 LE raw_len, u32 LE run count, varint gap/length/byte
mask runs, then an arithmetic-coded stream at 2 bits per raw byte position. Stretch/squash
tables are shared with codec 3; `DNA2_INV` is the prototype's `lrint(65536/(n+1.5))` table
(codec 3 uses the truncated variant), both embedded constants so encoder and decoder are
bit-identical across platforms without libm. `corpus_dnacm2_compress` /
`corpus_dnacm2_decompress` validate header raw_len, run count ≤ raw_len, strict varints, runs
inside raw_len, and non-zero mask bytes, and handle allocation failures; malformed payloads
fail `block dna-cm2 failed` before the block CRC32C check (`block crc mismatch`). Table
allocations are gated by a pthread mutex/cond counter to at most `DNA2_MAX_INFLIGHT = 2`
concurrent model instances (~873 MB each, ~1.75 GB), bounding peak RSS for the ONTC writer (up
to 8 block workers) and the extractor's `ParChunks` window.

Encoder selection (`src/corpus/archive.blood`): a DNA candidate (no NUL bytes, ≥90% uppercase
A/C/G/T, 64 B..256 MiB) with raw_len ≥ `DNA_CM2_MIN_BLOCK = 1_048_576` is compressed with
codec 4; candidates below 1 MiB keep codec 3 (the 2^24-state codec 4 tables cost more than
they save on small blocks: block 0 slices codec 3 → codec 4: 64 B 31→32 B, 1 KiB 270→268 B,
4 KiB 1003→997 B, 16 KiB 3936→3917 B, 64 KiB 15623→15540 B, 256 KiB 60876→60567 B, 1 MiB
241116→239932 B, 4 MiB 917612→911512 B). Both codecs are tried only when strictly smaller
than the current best (raw/zstd-19/LZMA); `--no-dna-cm` disables both. `open_archive` accepts
codec ≤ `BLOCK_DNA_CM2`; `extract.blood` decodes codec 4 with error `block dna-cm2 failed`.
Codec 3 remains decode-only for archives written before Wave 15B and is still selected for
DNA candidates <1 MiB. Old readers (e.g. H2j baseline `846289b7…`) reject archives containing
codec 4 at open with `corpus: invalid: bad block table entry` (exit 1, no partial output).

source SHA-256 (`chr20.fna` `0ff3eab7…`, `demo.fasta` `50c15bd3…`). Full 16-member archive (`experiments/ontc-v3/manifest.tsv`, `--threads 12`): re-created on the combined final build in H2k — **1,583,780,097 B** sha256 `f06553d51c8909e81eb6616a64ce6fda468a4059391ecf5c9a19a2cdeb565d1b` (create 910.34 s real / 3,472.54 user / 11.56 sys, max RSS 4,182,261,760 B; `corpus verify --threads 12` rc 0, `verify: OK (16 members)`, 768.80 s / 2,557.40 user / 5.87 sys, max RSS 3,253,960,704 B). From the baseline H2j archive (1,584,145,154 B `d3d94ace…`; blocks_comp 1,583,611,558 B; metadata raw 1,958,481 / comp 533,500 B; 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM) the new archive is −365,057 B (−0.0230%): −365,052 B DNA blocks (28 blocks codec 3 → codec 4, 50,827,639 → 50,462,587 B, per-block −17,573..−8,836 B, all smaller) + −5 B metadata comp (533,495 B); `blocks_comp` 1,583,246,506 B; 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM2; all 212 block raw_len/CRC identical, 184 non-DNA block payloads byte-identical, metadata prefix before block table identical. Old 15A binary `55fbf510…` rejects the codec-4 archive cleanly (`corpus info`/`verify`/`extract` rc 1 `corpus: invalid: bad block table entry`, no output); new binary decodes the baseline H2j codec-3 archive byte-exactly (`chr20.fna` 12T 9.52 s, `demo.fasta` 12T 35.75 s, SHA-256 = source).

Block layout versus single-block persistence (measured on `chr20.fna` and `demo.fasta`): on
`chr20.fna`, 8 default 8 MiB blocks give a 13,434,532 B archive (payload 13,419,019 B) while
one 64 MiB block (`--block-size 67108864`) gives 13,289,131 B (payload 13,273,733 B), saving
145,401 B (−1.0823%) but increasing create wall time 25.34 → 140.56 s (5.55×; one block
cannot use the writer's block workers), making range extraction 5.99 → 46.99 s (7.8×; the
whole block must be decoded), and keeping only single-block decode parallelism (1T 48.08 s vs
8-block 12T 18.83–19.91 s). On `demo.fasta`, 28 default 8 MiB blocks give 50,588,560 B
(payload 50,534,212 B) while one 240 MiB block (`--block-size 251658240`) gives 49,479,221 B
(payload 49,425,263 B), saving 1,109,339 B (−2.1929%) but increasing create 102.01 → 413.60 s
(4.05×) and single-block decode/range cost to the whole 235 MB block (~175 s estimated from
the chr20 single-block 48.08 s / 64.4 MB measurement).
The 16-member archive mixes DNA/FASTA with BAM/ONTZ members whose blocks are raw/zstd; raising
the archive block size globally would mix DNA with non-DNA content (losing DNA-CM candidate
selection), enlarge non-DNA blocks, and break the per-block parallelism, so the default stays
at 8 MiB with codec 4 per block. Full numbers are in `docs/BENCHMARKS.md` and
`docs/EXPERIMENTS.md` Wave 15B.

## 6. Final results

### Final-build headline results (Wave 11+12 H2i on `6d85ab1`, `999bfd1d…`; earlier Wave 10 H2h on `5b95cba`, `bf2b6537…` had sizes byte-identical to Wave 9 H2g `79bc926c…`; Wave 9A FQZ10 speed + Wave 9B BAMZ v6 SME decode two-worker batch policy + Wave 9C + Wave 9D Python API + Wave 9E release readiness on Wave 8 H2f `00d814e`; Wave 8A2 FST2 C decode kernel + Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C + Wave 6 + Wave 7A integrated)

Current build (Wave 11+12 H2i final verification on `main` `8e58609`, build base `6d85ab1` = Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8` / Wave 10 H2h `3ecd996`, 2027-01-01, Blood v0.0.28): `build/ontzip` **11,666,019 B** sha256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`, `build/ontzip-linux` **12,048,096 B** static x86-64 ELF sha256 `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`), `make linux` ok. Full conformance matrix fresh on `999bfd1d…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T05:44:21Z–07:36:30Z, merged 07:36:57Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped (explicit `--experiment` selection of the 70 runnable experiments; the 31 non-runnable discovery entries H2h listed as skipped are not part of this run), **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=999bfd1d…`; all 129 H2h entries present with identical decoded SHA-256 and only the 9 VCF4 size changes (3 experiments × GIAB/SUP/Tier1) plus 6 added `integrated-cli-bam2-1t`/`integrated-cli-bam2-ref-1t` entries (3 bam corpora each; +102 edge checks, +6 extra checks); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `999bfd1d…` (2027-01-01T06:10:13Z–06:26:18Z, 965 s; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 38/38 (35 previous + new `ontc_dna_cm`, `vcf4_side_streams`, `ontc_bam_range`), audit 46 probes 43 ok / 3 info / 0 defects (2 new observations: top-level `--help` omits `--no-dna-cm`/`--no-lzma`; pre-existing `corpus range` offset+length u64 overflow trap at `src/corpus/cli.blood:220`, not fixed; see `docs/REDTEAM_WAVE4.md` §13.14). Combined 16-member ONTC archive on the final tree **1,583,848,593 B** sha256 `90715720e24c6bc036662fd60197c5bf6e7963d46b719add320da00a62ef4444` (16 members, 3 refs, 174,194 chunks, 212 blocks: 153 raw, 31 zstd, 0 LZMA, 28 DNA-CM; create 1,393.82 s real / 4,313.63 user / 17.50 sys, max RSS 4,540,497,920 B; delta vs Wave 12A archive 1,585,502,696 B `19d4e285…` = −1,654,103 B; vs Wave 11B baseline 1,588,552,216 B `41e44ef4…` = −4,703,623 B). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **2,362.71 s real / 5,452.64 s user / 14.91 s sys, max RSS 2,366,062,592 B** (06:07:41Z→06:47:04Z, load 15.62→26.92). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 41.08 s real / 132.69 user / 0.75 sys / 1,463,517,184 B RSS at `--threads 12` (load 21.79→22.59) and 113.41 s / 113.08 / 0.25 / 394,100,736 B at `--threads 1` (load 22.59→11.15); `chr20.fna` (65,518,244 B) 11.31 s / 35.36 / 0.48 / 1,466,499,072 B at 12T (load 11.15→11.70) and 29.57 s / 29.43 / 0.09 / 393,428,992 B at 1T (load 11.70→10.78); SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12 cases, load 10-24): all 12 byte-exact vs the original source file slice (4×64 KiB main ranges + 0+100 + 50,000,000+131072 + tail clamps 868 / 38,211 / 48,955 B + empty range 0 B `e3b0c442…` + 0+100); 0.17-1.43 s each, max RSS 57.5-346.8 MB. Full extracts streamed to SHA-256 for all 4 routed members match the source (`giab_hg001_happy.vcf.gz` 11.22 s / 359.6 MB RSS, `hg002_sup_wf_sv.vcf.gz` 4.53 s / 816.9 MB, `hg002_sv_tier1_v0.6.vcf.gz` 5.16 s / 305.9 MB, `chrom_acc_pba15156_pileup_A0.bed.gz` 8.96 s / 355.6 MB at `--threads 12`, load 6.75→7.58); full extracts of the 3 BAM members streamed to SHA-256 = source (`demo.bam` 271.30 s / 430.96 user / 1,257,865,216 B RSS, `demo_normal.bam` 233.47 s / 418.88 / 714,129,408 B, `demo_tumor.bam` 329.74 s / 623.29 / 918,110,208 B at `--threads 12`, load 7.58→2.39). BAM partial ranges (Wave 11B path) on the final archive: demo b3 211.76 s / 478.56 user / 770,293,760 B RSS (load 11.27→16.34); normal b0 227.71 s / 760.42 user / 476,299,264 B (load 16.34→15.54); tumor b3 412.72 s / 1,193.81 user / 690,667,520 B (load 15.54→43.91); demo boundary (blocks 0+1) 506.88 s / 752.93 user / 832,028,672 B (load 43.91→37.96); normal boundary 380.99 s / 686.42 user / 775,536,640 B (load 24.87→27.94); tumor boundary 395.94 s / 648.05 user / 1,145,143,296 B (load 27.94→11.09); demo empty 103.44 s / 103.14 user / 679,133,184 B (load 11.09→6.75); demo clamp 102.81 s / 102.56 user / 746,274,816 B (load 6.75→6.75). All 8 outputs byte-identical to the original `corpora/wave2/*.bam` slices (SHA-256 `1017f9a6…`, `941893a3…`, `f76bc4bc…`, `db391fa6…`, `ff5a79ec…`, `210a366a…`, `e3b0c442…`, `41f45e0c…`); bad requests (non-numeric offset/length, negative, missing member, 2^63 with len 0) fail cleanly rc=1-2. Note: the empty/clamp ranges take ~103 s single-thread CPU because `extract_range_ontz_bgzf` materializes the in-memory BAM reference from the ONTC ref member (`demo.fasta` 238 MB / `chr20.fna` 65 MB), which on the final tree are DNA-CM blocks (single-thread DNA-CM decode ~2.4 MB/s: 113.4 s for demo.fasta, 29.6 s for chr20.fna; LZMA in Wave 11B decoded in ~1.7 s). The range slice itself decodes only the overlapping BAM2 blocks; outputs are byte-exact. Wave 11B landing numbers were 86-330 s per range at load 4-26; H2i times are higher because of load 11-44 plus the DNA-CM ref decode. Old readers `bf2b6537…` / `86315f12…` / `4afd26f9…` / `2d1052a7…` reject the archive cleanly (`corpus: invalid: bad block table entry`). VCF4 re-measured on `999bfd1d…`: GIAB **20,599,877 B** (`de5edef1…`), Tier1 **9,795,367 B** (`acb72e39…`), SUP **19,668,485 B** (`787c06c9…`), decoded SHA-256 = source. `--no-dna-cm` chr20.fna archive 14,324,590 B `51045106…` (8 LZMA blocks, 0 DNA-CM; verify OK; extract SHA-256 = source). x86-64 Linux runtime verified on GitHub Actions run 53097702144 (head `dba7c88`, asset sha256 `cc915742…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 commands pass** (failures=0, 88.5 s; every size and SHA-256 matched the captured outputs; the `info` example now runs on `/tmp/ontz-qs/signal.ontz`; Python 46/46 tests). docs/RELEASE_NOTES_v1.0.1.md still describes the v1.0.1 candidate at `3ecd996` (tag/release pending; Wave 11+12 post-candidate changes are summarized in CHANGELOG.md and docs/RESULTS.md).

Earlier verified build (v1.0.1 candidate — Wave 10 H2h on `5b95cba`, 2027-01-01: Wave 10A libontzip C ABI, Wave 10B `version`/v1.0.1 bump, Wave 10C ONTC parallel block compression + streaming VCF/BED range decode + verify cache/lanes, Wave 10D BAMZ multi-block standalone decode/random access, on Wave 9 H2g `c420996`; Blood v0.0.28): `build/ontzip` 11,533,043 B sha256 `bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432`, `build/ontzip-linux` 11,903,328 B sha256 `2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef`; full conformance matrix fresh on `bf2b6537…` (68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, 1,909/1,909 edge-case checks, 66/66 extra checks); all 129 H2g entries byte-identical; red-team suites fresh on `bf2b6537…` (`serious_total=0`; platform 35/35, audit 41 probes 40 ok / 1 info / 0 defects); x86-64 Linux runtime verified on GitHub Actions run 53068715636. The headline sizes below are unchanged from the Wave 9 H2g build.

Earlier verified build (v1.0.0 release — Wave 9 H2g on `c420996`, 2026-12-31: Wave 9A FQZ10 C SMix2 kernel + transposed 128/64 split pipeline, Wave 9B BAMZ v6 SME decode two-worker batch policy, Wave 9C competitor baselines docs, Wave 9D Python API package, Wave 9E v1.0.0 release readiness, on Wave 8 H2f `00d814e`; Blood v0.0.28):
`build/ontzip` 11,466,707 B sha256 `79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`, `build/ontzip-linux` 11,817,248 B sha256 `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **300/300**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `79bc926c…`), `make linux` ok. H2g final verification on `c420996`: full conformance matrix fresh on `79bc926c…` (2026-12-31T19:38:30Z–2026-12-31T20:58:12Z, 5 queues, merged 2026-12-31T21:01:41Z): **68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped**, every entry `build_sha256=79bc926c…` (new `sig-speed2` experiment; `sig-edge` bench rebuilt on the new tree; `integrated-cli-bam2-1t` / `integrated-cli-bam2-ref-1t` excluded as in H2e/H2f), **1,909/1,909 edge-case checks** and **66/66 extra checks** pass; all red-team suites fresh on `79bc926c…` (2026-12-31T19:40:17Z–19:54:09Z, 832.3 s): **0 serious findings** (corrupt 16 codecs / 28,616 cases: 28,566 clean_fail, 50 accepted_invalid bam2; fuzz 21 targets / 1,856 cases: 1,280 file + 576 payload; stream 22/22; cross_version 47/47 (21 legacy); platform 33/33 with `bamz6_mm6` and `ontc_cram_recipe` `oob=74` all clean fail; audit 39 probes, 38 ok / 1 info / 0 defects; details in `docs/REDTEAM_WAVE4.md` §13.11); x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` run 53027258651 (2026-12-31: asset sha256 verified, `ELF 64-bit LSB executable, x86-64, statically linked, stripped`, selftest 34/34, corpus selftest OK, legacy conformance 50/50 (16 legacy, 34 current), 9 byte-exact round-trips: signal-scm3, fastq, fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2); Python API 16/16 tests. Key sizes re-reproduced on `79bc926c…`: 16-member ONTC v2 archive **1,588,552,216 B** sha256 `41e44ef4…` (174,357 chunks, 212 blocks; BAMZ v6 members; create 2182.70 s real / 4159.46 s user / 39.27 s sys, max RSS 2,078,326,784 B); FST2 plasmid_subset 8M 116,636,621 B `d2f3fee0…`, signal_subset 56,578,012 B `d4712f0b…`, plasmid_556 516,167,464 B, chrom_acc_576 231,325,124 B; BAMZ v6 `bam2 --ref` tumor 91,470,017 B / normal 41,563,780 B / demo 30,126,526 B (decoded raw BAM `a1258890…` / `656f95f8…` / `cdb6ed56…`); FQZ10 76,417,107 B / 155,009,073 B / 270,169,721 B; VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B `8146a4c7…`.

Earlier verified build — Wave 8 H2f final verification on `00d814e`, 2026-12-31, build base main `caa61a3` + H2f fix `f201204` = Wave 8A2 FST2 C decode kernel + Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28):
`build/ontzip` 11,416,851 B sha256 `fd59bc10c94a525dec5eeaaa291aaa54a49bce8cc8bf351cdabd0930ead345fc`, `build/ontzip-linux` 11,782,048 B sha256 `095e280108643e3a70650e719a918e4dc78c049b384b5bcc96b9d1894457dc1e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **299/299** (298 + 1 new FST2 C-vs-reference test), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `fd59bc10…`), `make linux` ok. H2f final verification on `caa61a3` (Wave 8A2 FST2 C decode kernel + Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R): full conformance matrix fresh on `fd59bc10…` (2026-12-31T03:00:07Z–2026-12-31T04:53:35Z, 5 queues, merged 2026-12-31T04:54:11Z): **67 experiments / 128 entries / 25 corpora, 0 failures, 0 probe failures, 14 skipped**, every entry `build_sha256=fd59bc10…` (3 new FST2 integrated CLI entries `integrated-cli-signal-fst2-4t`, `integrated-cli-pod5-fst2-plasmid-4t`, `integrated-cli-pod5-fst2-chrom-4t`); all red-team suites fresh on `fd59bc10…` (2026-12-31T02:42:28Z–2026-12-31T03:06:08Z): **0 serious findings** (corrupt 16 codecs / 28,616 cases: 28,566 clean_fail, 50 accepted_invalid bam2; fuzz 21 targets / 1,856 cases: 1,280 file + 576 payload; stream 22/22; cross_version 47/47 (21 legacy); platform **33/33** with the new `bamz6_mm6` probe and `ontc_cram_recipe` `oob=74` all clean fail; audit 39 probes, 38 ok / 1 info / 0 defects; details in `docs/REDTEAM_WAVE4.md` §13.10). H2f fix (`f201204`, `src/ffi/bamz2.c`): `bamz2_container_decode` loads the BAMZ v4 decode model for v4 payloads on non-SME hosts (previously only the SME batch worker path reloaded it), fixing legacy `bamz4` fixtures on x86-64 Linux and arm64 without SME (pre-H2f builds `49109b2a…` / `97b5583b…` failed `bamz4` with `CodecError.ChecksumMismatch` in GitHub Actions run 52885828860); x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` run 52886454198 (2026-12-31: asset sha256 verified, `ELF 64-bit LSB executable, x86-64, statically linked, stripped`, selftest 34/34, corpus selftest OK, legacy conformance 50/50 (16 legacy, 34 current), 9 byte-exact round-trips: signal-scm3, fastq, fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2). Key sizes re-reproduced on `fd59bc10…`: 16-member ONTC v2 archive **1,588,552,216 B** sha256 `41e44ef4…` (174,357 chunks, 212 blocks; BAMZ v6 members; create 2828.46 s real / 4330.75 s user / 24.57 s sys, max RSS 2,013,151,232 B) — 1,495,879 B smaller than the Wave 8D archive 1,590,048,095 B `6a539e66…` (created on BAMZ v5 before Wave 8C landed: unique bytes -1,553,248 B = the three bam2 member savings 920,641 + 404,663 + 227,944; blocks_comp -1,495,786 B, metadata -93 B); Wave 7A joint archive on the ONTC v2 writer **105,824,256 B** sha256 `cfb3f536…` (3 members, 83 chunks, 16 blocks, verify OK 3/3; Wave 7A v1 archive 107,161,847 B `aded78c0…`); FST2 plasmid_subset 8M 116,636,621 B `d2f3fee0…`, signal_subset 56,578,012 B `d4712f0b…`, plasmid_556 516,167,464 B, chrom_acc_576 231,325,124 B; BAMZ v6 `bam2 --ref` tumor 91,470,017 B / normal 41,563,780 B / demo 30,126,526 B (decoded raw BAM `a1258890…` / `656f95f8…` / `cdb6ed56…`); FQZ10 76,417,107 B; VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B `8146a4c7…`. ONTC archive version 2: full 16-member archive **1,590,048,095 B** sha256
`6a539e66387a4a997f2a1896f42ceba4e0b8f3083c9b267e4e72920b682fdc19` vs Wave 7C 1,610,350,362 B
(`0591251f…`) = **-20,302,267 B (-1.261%)** (metadata -5,438,094 B; blocks -14,864,173 B =
LZMA block choice -1,868,681 B + SV-VCF4 routing -17,593,823 B + block-stream residual
+4,598,331 B); `corpus verify --threads 12` **OK 16/16** (2,403.17 s real / 18,294.81 s user /
66.11 s sys, RSS 3,329,671,168 B); v1 archives remain readable and pre-Wave-8D readers fail
cleanly (`corpus: invalid: bad version`, exit 1).

Previous build (Wave 7C H2e final verification on main `428fc7e` = Blood v0.0.28 upgrade on base
main `ec03fac`; H2e commit rebased onto `b9e9c2f` = Wave 8R docs on `6379e87` code): `build/ontzip` **11,333,923 B** sha256 `8494d77ee1d0b48f…`;
`build/ontzip-linux` **11,699,040 B** sha256 `65082148ce386926…` on `428fc7e` (on rebased
`6379e87` the macOS build is byte-identical `8494d77e…` and `make linux` gives `build/ontzip-linux`
11,700,128 B sha256 `b2883590…`); `blood check` ok, `blood lint` 0 findings (1 advice), `blood
test --timeout 120` **276/276**, `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34
current; refreshed for `8494d77e…`), `make linux` ok; `blood pkg update` moved the `verify`
pin to `refs/tags/v0.0.28` (commit `c3b7430d…`); `blood rewrite --to 0.0.28 --from 0.0.26`
reports 0 files would change; encoder outputs are byte-identical to the v0.0.26 build of the
same tree (28/28 A/B fixture/codec cases + 11-member ONTC tiny archive 150,231 B `1a6d72ea…` +
corpus encodes `signal_subset.ontr` 56,818,260 B `11f92265…`, `chrom_acc_576.pod5`
230,175,242 B `7955860b…`, `demo.bam` `bam2 --ref chr20.fna` 37,069,172 B,
`gm24631_271.fastq.gz` fastq 87,700,166 B `8a86587e…`), decoded SHA-256 matching. Full
conformance matrix fresh on `8494d77e…` (2026-12-30T20:55:45Z–23:00:28Z, merged
2026-12-31T00:04:57Z): 64 experiments / 125 entries / 25 corpora, 0 failures, 0 probe
failures, 14 skipped, every entry `build_sha256=8494d77e…`, 34/34 key-size checks match. All
red-team suites fresh on `8494d77e…` (2026-12-30T19:04:57Z–19:18:51Z): 0 serious findings
(corrupt 15 codecs / 27,437 cases, 50 accepted_invalid bam2; fuzz 20 targets / 1,768 cases;
stream 21/21; cross_version 47/47; platform 32/32 with the new ONTC kind 7 `ontc_cram_recipe`
probe; audit 39 probes, 38 ok / 1 info / 0 defects). Wave 7C 16-member ONTC archive with the
CRAM recipe re-reproduced byte-identically on `8494d77e…`: **1,610,350,362 B** (`0591251f…`)
vs ONTC v2 1,724,511,114 B (`678a5f92…`, historical `718cb91` baseline, not
byte-reproducible on current writers); Wave 7A joint archive re-reproduced byte-identically:
107,161,847 B (`aded78c0…`). Finding D26 (fixed in Wave 8F): crafted ONTC metadata with out-of-bounds length
fields traps `bounds_check` in `open_archive` (pre-existing, not in the default suite; repro
script in the H2e report handoff).

Wave 7C final integrated main `13f6794` (measured on Blood v0.0.26; Wave 6A FQZ10 + Wave 6B BAMZ v5 + Wave 6C VCF4 + Wave 6E
ONTC v2 + Blood v0.0.26 upgrade + Wave 7A ONTC joint FASTQ+BAM recipe BFQ1 + Wave 6 H2d final
verification + Wave 7C ONTC cross-member CRAM recipe CRR1): `build/ontzip` **11,583,107 B**
sha256 `3eba740b858c6059…`; `build/ontzip-linux` **11,681,008 B** sha256 `d3791f60cca0fcb2…`;
`blood check` ok, `blood lint` 0 findings (1 advice), `blood test --timeout 120` **276/276**,
`selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current; `bamz4` and `vcf3`
decode-only), `make linux` ok; full 16-member ONTC archive with the CRAM recipe
**1,610,350,362 B** (`0591251f…`) vs ONTC v2 **1,724,511,114 B** (`678a5f92…`) =
**-114,160,752 B (-6.620%)**, recipe-attributable **-110,500,616 B (-6.408%)**; `corpus verify
--threads 12` OK 16/16 (CRAM member SHA `176fc846…` matches original); superseded by H2e
above.

Previous integrated main `f4d7613` (Wave 6 H2d final verification; Wave 6 + Wave 7A):
`build/ontzip` **11,515,395 B** sha256 `1378263de00283cb…`; `build/ontzip-linux` **11,572,696 B**
sha256 `019cbbab3e05395d…`; `blood check` ok, `blood lint` 0 findings, `blood test --timeout
120` 274/274, `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current; `bamz4` and
`vcf3` decode-only), `make linux` ok; full conformance 64 experiments / 125 entries / 25
corpora fresh on `1378263d…` (0 failures, 0 probe failures, 14 skipped; every entry on
`1378263d…`); red-team 0 serious fresh on `1378263d…` (corrupt 15 codecs / 27,437 cases, fuzz
20 targets / 1,768 cases, stream 21/21, cross-version 47/47, platform 31/31, audit 39 probes
38 ok / 1 info / 0 defects). Wave 6 codec outputs on the conformance corpora: FQZ10 76,417,107 B
(gm) / 155,009,073 B (zymo) / 270,169,721 B (16S), FQZ10 v2 77,933,887 B (gm); BAMZ v5 `bam2`
at 8 MiB default blocks 92,390,658 B `--ref` / 100,452,877 B no-ref (tumor; 32 MiB blocks:
92,389,944 B, normal 41,968,121 B, demo 30,354,204 B per Wave 6B); VCF4 20,601,834 B (GIAB) /
10,469,194 B (Tier1) / 20,639,970 B (SUP); ONTC v2 archive 1,724,511,114 B; Wave 7A joint
FASTQ+BAM archive 107,161,847 B; Wave 7C ONTC archive with CRAM recipe 1,610,350,362 B.
Historical builds: Blood v0.0.28 upgrade on `ec03fac` (`build/ontzip` 11,333,923 B sha256
`8494d77e…`, `build/ontzip-linux` 11,699,040 B sha256 `65082148…`); Blood v0.0.26 upgrade on `88c67fb`
(`build/ontzip` 11,482,227 B sha256 `30f2587b…`, `build/ontzip-linux` 11,528,344 B sha256
`a0bd169e…`, `blood test` 272/272); Wave 6B on `718cb91` + BAMZ v5 (`build/ontzip` 11,382,147 B
sha256 `8aea0691…`; `build/ontzip-linux` 11,465,488 B sha256 `3e4672f4…`; `blood test` 268/268,
legacy 48/48); Wave 5 H2c on integrated Wave 5 main `718cb91` (`build/ontzip` 10,209,715 B
sha256 `dedfa4da…`, `build/ontzip-linux` 10,284,304 B sha256 `d7f5c97c…`, conformance 125/125
entries on `dedfa4da…`, red-team 0 serious, legacy 48/48). Exact container bytes/SHA-256,
decoded SHA-256, timings and RSS for every re-run are in `docs/BENCHMARKS.md` Wave 6B/6C/6A/7A
and `docs/BENCHMARKS.md#final-build-provenance`; the tables below retain the Wave 2F/2G4
history.

| Data | Corpus | Best current codec | Bytes | bits/unit | vs strongest baseline |
|---|---|---|---:|---:|---|
| Signal (SF v3 384×3) | `plasmid_556.pod5` | `signal-sf` `model_plasmid_v3.sfm` | **498,773,529** | 6.09998 b/s | -9.97% vs VBZ 553,997,927; -9.90% vs FLAC -8 553,602,435; -2.53% vs SCM3 511,722,541 |
| Signal (SF v3 chrom_128) | `chrom_acc_576.pod5` | `signal-sf` `model_chrom_128.sfm` | **226,750,552** | 6.4155 b/s | -7.37% vs VBZ 244,780,185; -6.52% vs FLAC -8 242,558,776; -1.49% vs SCM3 8M |
| Signal (SF v3 ss_128) | `signal_subset.ontr` | `signal-sf` `model_ss_128.sfm` | **55,669,815** | 6.4454 b/s | -6.95% vs VBZ 59,830,803; -6.06% vs FLAC -8 59,259,707; -0.75% vs SCM3 56,092,001 |
| Signal (SCM3 fast) | `plasmid_556.pod5` | `pod5` / `signal` | **511,722,541** | 6.2583 b/s | -7.63% vs VBZ; -7.56% vs FLAC -8 |
| Signal (SCM3 fast) | `chrom_acc_576.pod5` | `pod5` | **230,175,242** (8M) / **229,329,414** (64M) | 6.5124 / 6.4885 b/s | -5.97% / -6.31% vs VBZ |
| Signal (SCM3 fast) | `hg002_paw71238_10.pod5` | `pod5` (legacy zstd 1.5.0) | **449,754,503** (8M) / **447,939,273** (64M) | 6.4988 / 6.4725 b/s | -5.93% / -6.31% vs VBZ |
| Signal (SCM3 fast) | `signal_subset.ontr` | `signal` 64M | **56,092,001** | 6.4942 b/s | -6.25% vs VBZ; -5.35% vs FLAC -8 |
| Signal (FST2 fast tier, Wave 8A2) | `plasmid_subset.ontr` / `signal_subset.ontr` / `plasmid_556.pod5` / `chrom_acc_576.pod5` | `signal-fst2` / `pod5 --signal-mode fst2` (8M) | **116,636,621** / **56,578,012** / **516,167,464** / **231,325,124** | 6.3866 / 6.5505 / 6.3127 / 6.5449 b/s | +0.94% / +0.48% / +0.87% / +0.50% vs SCM3 8M; -2.53% / -1.37% / -2.59% / -1.41% vs SFSH 8M; -6.83% vs VBZ (plasmid) |
| FASTQ (FQZ10) | `gm24631_271.fastq.gz` | `fastq-nn` | **76,417,107** | 4.9697 b/b | -6.64% vs FQZ5; -10.18% vs SPRING; -22.70% vs zstd -19 |
| FASTQ (FQZ10) | `zymo_gut_200k.fastq.gz` | `fastq-nn` `zymo_fast2_dim2n_h192_all.bin` | **155,009,073** | 3.9033 b/b | -7.80% vs FQZ5; -15.65% vs CoLoRd; -25.29% vs SPRING |
| FASTQ (FQZ10) | `bact_16s_barcode05.fastq` | `fastq-nn` `16s_fast2x2_h192_all.bin` | **270,169,721** | 4.2164 b/b | -11.37% vs FQZ5; -13.04% vs CoLoRd; -22.53% vs SPRING |
| FASTQ (FQZ9 historical) | `gm24631_271.fastq.gz` | `fastq-nn` (old archives) | 77,103,847 | 5.0144 b/b | -5.81% vs FQZ5; -9.37% vs SPRING; -22.00% vs zstd -19 |
| FASTQ (FQZ5) | zymo / 16S | `fastq-cons` 64M | **168,120,059** / **304,824,907** | 4.234 / 4.757 b/b | -8.51% / -1.88% vs CoLoRd |
| FASTQ (FQZ1 default) | `gm24631_271.fastq.gz` | `fastq` 8M | **87,700,166** | 5.703 b/b | +3.1% vs SPRING; -11.3% vs zstd -19 |
| FASTQ (FQZ4 v2) | `gm24631_271.fastq.gz` | `fastq` 64M | **85,626,905** | 5.5687 b/b | +0.64% vs SPRING; -13.38% vs zstd -19 |
| BAM (BAMZ v5) | tumor / normal / demo | `bam2 --ref` | **92,389,944** / **41,968,121** / **30,354,204** | 3.2924 / 3.4583 / 3.3998 b/b | -16.17% vs CRAM v3.1 (tumor); -1.23% / -1.17% / -2.81% vs BAMZ v4; target <= 92,604,959 B met |
| BAM (BAMZ v1) | tumor / normal / demo | `bam --ref` | **109,754,801** / **48,523,856** / **39,582,837** | 3.9112 / 3.929 / 4.434 b/b | -0.06% / +0.66% / -26.3% vs CRAM v3.1 L9 |
| BAM (CRAM v2) | tumor / normal / demo | `cram --ref` | **109,229,271** / **47,818,130** / **39,451,705** | 3.8924 / 3.9403 / 4.4187 b/b | -0.892% / -0.805% / -26.856% vs samtools CRAM v3.1 |
| VCF (VCF4) | GIAB / Tier1 / SUP | `vcf` | **20,599,877** / **9,795,367** / **19,668,485** | 28.1382 / 1058.79 / 4394.33 b/rec | -79.86% / -61.94% / -55.34% vs BGZF |
| VCF (VCF3 legacy) | GIAB / Tier1 / SUP | `vcf` | 21,033,368 / 10,472,603 / 20,641,831 | 28.7272 / 1131.95 / 4611.54 b/rec | -79.44% / -59.31% / -53.13% vs BGZF |
| BED (BEDZ v2) | GIAB / pileup / draft | `bed` | **10,745,826** / **7,134,583** / **1,214,018** | 15.522x / 58.529x / 9.47x raw | -66.09% / -81.56% / -49.41% vs zstd -19 |
| FAST5 (PAF) | `PAF27096_pass_d9de0dac_0.fast5` | `fast5` / `fast5-sf` | **93,610,396** / **92,943,292** | 5.012 / 4.977 b/byte | -37.3% / -37.8% vs raw 149,411,680 |
| SLOW5/BLOW5 (uhr) | `uhr_rna004_20k.blow5` | `blow5` / `blow5-sf` | **655,761,223** / **644,903,446** | 7.292 / 7.171 b/byte | -8.85% / -10.36% vs raw 719,411,836 |
| SLOW5/BLOW5 (PAF) | `paf_zstd_svb.blow5` | `blow5` / `blow5-sf` | **92,604,020** / **91,908,126** | 7.599 / 7.542 b/byte | -5.0% / -5.7% vs raw 97,491,274 |
| ONTC 16-member | representative corpus | `corpus create` (Wave 6E) | **1,724,511,114** (`678a5f92…`) | — | -2.802% vs baseline 1,774,225,934 (`c9351e11…`); -33.687% vs raw 2,600,545,666; -26.384% vs tar+zstd -19; 14,230,301 B under the -2.0% target 1,738,741,415 |
| ONTC joint FASTQ+BAM (Wave 7A) | `demo_tumor.bam` + `tumor.fastq` + `chr20.fna` | `corpus create` (`bam-fastq`, BFQ1) | **107,161,847** (`aded78c0…`) | 3.8713 b/FASTQ base | **48.71%** of strongest per-file pair 219,998,610 B (BAMZ v5 92,390,658 + xz -9e 127,607,952; **-51.29%**); 41.74% of FQZ5/cons pair 256,710,921 B; self-contained incl. 65.5 MB chr20 ref |
| ONTC 16-member with CRAM recipe (Wave 7C) | representative corpus (2,600,545,666 B raw) | `corpus create` (`best`; CRAM recipe `CRR1`) | **1,610,350,362** (`0591251f…`) | — | **-114,160,752 B (-6.620%)** vs ONTC v2 1,724,511,114 (`678a5f92…`); recipe-attributable **-110,500,616 (-6.408%)**; -38.076% vs raw; -31.258% vs tar+zstd -19 |


### Signal (corpora/signal_subset.ontr)

Historical Wave 1/2/2G4 rows (SCM1/SEDG/SLVL/SDW1/SFST/SFSH/SF v3); current max-mode dispatch
is SEDG (< 24 MiB) / SCM3 (>= 24 MiB): SCM3 64M 56,092,001 B = 6.4942 b/s, 32M 56,143,543 B,
8M 56,307,718 B; SCM1 is historical/decode-only (never emitted by the CLI).

| Codec / mode | Bytes | bits/sample | vs VBZ | Enc MB/s | Dec MB/s | Peak RSS |
|---|---:|---:|---:|---:|---:|---:|
| **SCM3 64M** (2 blocks, current max mode) | **56,092,001** | **6.4942** | **−6.25%** | — | 185 (pre-v3) / 345 MB/s 1T v3 | — |
| SCM3 32M (4 blocks) | 56,143,543 | 6.5002 | −6.16% | — | — | — |
| SCM3 8M (16 blocks) | 56,307,718 | 6.5192 | −5.89% | — | 166 (pre-v3) / 256 MB/s 1T v3 | — |
| SCM1 single-block (conformance; historical/decode-only) | 56,071,340 | 6.4918 | −6.28% | 64.5–65.3 | 56.0–65.7 | 418–533 MB |
| SCM1 64M (2 blocks; historical/decode-only) | 56,113,986 | 6.4968 | −6.21% | 60.6 / 108.9 | 51.1 / 111.6 | 737.7 MB |
| SCM1 32M (4 blocks; historical/decode-only) | 56,206,151 | 6.5075 | −6.06% | 60.4 / 175.3 | 51.8 / 199.0 | 810.4 MB |
| **SEDG 8M** (`--codec signal` default) | **56,273,581** | **6.5152** | **−5.95%** | 86.0 / 289.7 | 90.1 / 258.4 | 685.2 MB |
| SEDG single-block experiment | 56,221,896 | 6.5093 | −5.95% | 92.8 | 100.0 | 410.7 MB |
| SLVL levels single-block experiment | 56,229,696 | 6.5102 | −6.02% | 84.2 | 72.6 | 499.4 MB |
| SLVL levels 64M | 56,250,698 | 6.5120 | −5.98% | 63.7 / 141.3 | 69.3 / 137.5 | 770.2 MB |
| SLVL levels 8M | 56,655,076 | 6.5591 | −5.31% | 61.5 / 252.3 | 70.9 / 198.0 | 707.2 MB |
| SKAL kalman experiment (legacy decode) | 56,266,923 | 6.514 | −5.96% | 94.5 | 108.0 | 411.6 MB |
| **SDW1 dwell** (`--codec auto` default) | **56,818,260** | **6.5783** | **−5.04%** | 154.6 / 382.0 | 363.6 / 1002.7 bench; ~642 MB/s 1T locked streaming | 666.4 MB |
| SFST rice (`--codec signal-rice`) | 58,399,679 | 6.7614 | −2.39% | 114.6 / 499.8 | 179.1 / 826.4 | 689.9 MB |
| SFSH rANS (`--codec signal-speed`) | 57,364,988 | 6.6420 | −4.12% | 170.2 / 530.8 | 495.1 / 876.1 bench; 602.4 / 2103.6 report; 704 MB/s 1T / 2.64–2.92 GB/s 8T streaming (2 MiB) | 674.4 MB |
| SFSH Rice (`--codec signal-speed-rice`) | 58,911,689 | 6.8207 | −1.54% | 379.1 / 1288.0 | 475.4 / 1641.0 bench; 704.0 / 2383.9 report | 676.2 MB |
| Signal D rANS experiment | 56,854,889 | 6.5826 | −4.97% | 140.7 | 161.1 | 538.6 MB |
| Signal D Rice experiment | 58,415,428 | 6.7632 | −2.37% | 155.2 | 279.3 | 461.7 MB |
| FLAC 1.5.0 `-8` (specialized baseline) | 59,259,707 | 6.8610 | −0.95% | 31.4 | 185.4 | 2.7 MiB |
| POD5 VBZ baseline | 59,830,803 | 6.927 | — | 1,023.2 | 1,119.5 | 511.3 MiB |
| **SF neural ss_128** (v3, 64M, lr 0.003) | **55,669,815** | **6.4454** | **−6.95%** | 10.9 (4T) | 10.2 (4T) | — |
| SF neural fast64 plasmid (v3, 8M) | 502,486,508 | 6.1454 | −9.30% vs VBZ | 6.9 (4T) | 6.5 (4T) | — |
| SF neural chrom_128 chrom POD5 (v3, 8M) | 226,750,552 | 6.4155 | −7.37% vs VBZ | 4.6 (4T) | 4.6 (4T) | — |
| SF neural v3 384×3 plasmid (v3, 8M) | 498,773,529 | 6.09998 | −9.97% vs VBZ | 0.2 (8T) | 0.2 (8T) | — |


Wave 5D (2026-12-29) SF rows above are pre-Wave 5D (load 5–7). Wave 5D keeps the same
container bytes and decoded SHA-256 while raising plasmid v3 to 2.39 MB/s raw signal
encode / 2.45 MB/s decode at 8T-equivalent (1.08 / 1.22 MB/s wall under host load 32–90;
baseline 0.454 MB/s), and reducing fast64/ss_128/chrom instructions by 1.7x; see
`docs/EXPERIMENTS.md` §Wave 5D.

`--codec signal` / `--signal-mode max` dispatches to SEDG for blocks < 24 MiB and SCM3 for blocks
≥ 24 MiB (`SCM_MIN_BLOCK = 25,165,824`); `--codec signal-scm` / `--signal-mode scm` are aliases
for max mode (SCM1 remains decodable but is never emitted by the CLI). `--codec auto` on ONTR =
dwell (`SDW1`). `signal-speed`
meets Phase 3: 602–704 MB/s 1T decode, 2.64–2.92 GB/s at 8T at 2 MiB blocks (3.46 GB/s devnull
observed under lower load), streaming RSS 51.1–61.1 MB at 8T 2 MiB (1 MiB 56.8–64.1 MB devnull /
50.6–53.1 MB pipe; 1T 2 MiB 704 MB/s devnull / 658 MB/s pipe; 4T 2 MiB 2.64 GB/s devnull / 2.36
GB/s pipe; all measured streaming configurations ≤ 64.1 MB / 61.1 MiB). Hardware CRC32C 14.1
GB/s from Blood (15.7 GB/s standalone); pure-Blood `xxh64_u2` ~24.5 GB/s vs `std.hash`
~13.6–14.4 GB/s.

### FASTQ (corpora/gm24631_271.fastq.gz)

Historical Wave 1/2 rows (fq-cm/FQZ4 v1/FQZ4 v1 64M/32M/16M/FQZ3 old build); current FQZ9,
FQZ4 v2 and FQZ1 results are in the final-build headline table above.

| Codec / mode | Bytes | bits/base | vs zstd -19 | vs gzip -9 | Enc MB/s | Dec MB/s | Peak RSS |
|---|---:|---:|---:|---:|---:|---:|---:|
| **fq-cm** (experiment binary) | **81,940,054** | **5.3289** | **−17.11%** | **−26.47%** | 4.0 | 3.3 | 1.29 GB |
| **FQZ4 (cm) single-block** (integrated-fastq; v1 historical/decode-only) | **81,940,062** | **5.3289** | **−17.11%** | **−26.47%** | 3.5* (3.3–4.0) | 3.4* (3.3) | 1.44 GB |
| FQZ4 v1 64M (4 blocks; historical/decode-only) | 82,311,743 | 5.3531 | −16.73% | −26.13% | 3.31 | 2.86 | — |
| FQZ4 v1 32M (8 blocks; historical/decode-only) | 82,764,716 | 5.383 | −16.27% | −25.73% | 2.6 | 2.1 | — |
| FQZ4 v1 16M (15 blocks; historical/decode-only) | 83,059,897 | 5.402 | −15.98% | −25.46% | 1.4 / 5.1 (4T) | 2.4 / 4.0 (4T) | 3.03 GiB (bench) |
| **FQZ3 single-block** (integrated-fastq, fallback) | **84,083,787** | **5.468** | **−14.9%** | **−24.5%** | 44.5* (48–56) | 52.4* | 1.29 GB |
| FQZ3 64M (4 blocks, old build) | 85,036,759 | 5.530 | −14.0% | −23.7% | 38.9 / 73.5 | 54.9 / 146.7 | 2385.0 MB |
| FQZ3 32M (8 blocks, old build) | 85,690,004 | 5.573 | −13.3% | −23.1% | 37.3 / 73.0 | 60.2 / 144.3 | 1950.1 MB |
| FQZ3 16M (15 blocks, old build) | 86,521,250 | 5.627 | −12.5% | −22.4% | 34.3 / 68.4 | 62.0 / 156.2 | 1688.5 MB |
| SPRING arm64 (specialized baseline) | 85,078,528 | 5.5330 | −13.93% | −23.65% | 3.3 | 4.2 | 591 MiB |
| fq-compete FQZ2 (decode-only) | 85,225,679 | 5.543 | −13.8% | −23.5% | 114–119 | 214–236 | 1.26 GB |
| **FQZ1 8M default** (30 blocks) | **87,700,166** | **5.703** | **−11.3%** | **−21.3%** | 158.1 / 500.9 | 362.0 / 657.3 bench; 424.1 / 785.4 clean harness; 308 / 578 locked streaming; 374.8 / 615.6 conformance | 1230.5 MB (bench); 26.5–58.9 MB streaming |
| fq-columnar FQZ1 single-block | 86,179,820 | 5.605 | −12.8% | −22.7% | 156–168 | 373–389 | 800 MB |
| fq-dict prototype (not integrated) | 90,563,210 | 5.890 | −8.4% | −18.7% | 47.5* | 55.7* | 1.02 GB |
| zstd --ultra -22 | 96,890,094 | 6.301 | −2.0% | −13.1% | — | — | 1.01 GB |
| zstd -19 | 98,851,859 | 6.428 | — | −11.3% | — | — | 235.3 MB |
| gzip -9 | 111,431,629 | 7.247 | +12.7% | — | 4.0 | 286.0 | 1.4 MiB |

`--codec fastq`/`auto` uses FQZ1 for blocks < 16 MiB (default 8 MiB streaming path) and FQZ4 v2
(static rANS) for blocks ≥ 16 MiB (`OVL_THRESHOLD = 16_777_216`) on template-header inputs, with FQZ3/columnar
fallback for non-template/non-conforming inputs. FQZ2 remains decodable. FQZ10 (`--codec
fastq-nn`, FQZ9 magic/version) is the current best FASTQ codec (76,417,107 B = 4.9697 b/b on
gm24631; FQZ9 77,103,847 B historical); FQZ4 v2 64M
is 85,626,905 B; FQZ4 v1 (cm) 81,940,062 B single-block (3.3–4.0 MB/s, 1.29–1.44 GB RSS) is
historical/decode-only; FQZ1 remains the fast default. FQZ4 hardening (4 trap classes fixed in
`src/fastq/cm_codec.blood` + `cm_smix.blood`; 6 regression tests in
`tests/fastq_cm_tests.blood`) leaves bytes unchanged: 81,940,062 B integrated / 81,940,054 B
experiment (v1 historical); current 64M CLI FQZ4 v2 is 85,626,905 B; conformance `fq-cm` +
`integrated-fastq` PASS 12/12.

### Wave 2E (BAMZ v4 and SF neural signal)

- BAMZ v4 tumor (`demo_tumor.bam`, 8 MiB blocks, 4T under load): **93,540,363 B** (12 blocks,
  3.3334 b/base, -15.13% vs CRAM v3.1, -1.55% vs BAMZ v3); enc 1,335 s / dec 1,023 s; decoded
  uncompressed BAM 382,070,490 B SHA-256 `a1258890…` matches handoff target, `samtools view`
  SHA-256 `6dfe71de…` matches original BGZF input. Handoff 32 MB-block reference sizes:
  93,539,649 / 42,464,759 / 31,230,367 B (tumor / normal / demo); normal/demo not rerun in
  Wave 2E (final build `2112a80` reran them: 42,465,081 / 31,230,633 B; §6).
- SF neural signal: `signal_subset.ontr` ss_128 **55,681,095 B** (6.4467 b/s, -6.94% vs VBZ,
  -6.04% vs FLAC -8, -0.73% vs SCM3); `plasmid_556.pod5` fast64 **502,598,132 B** (6.1468 b/s,
  -9.28% vs VBZ, -9.21% vs FLAC -8, -1.78% vs SCM3); `chrom_acc_576.pod5` chrom_128
  **226,801,532 B** (6.4169 b/s, -7.34% vs VBZ, -6.50% vs FLAC -8, -1.47% vs SCM3 8M, -1.10%
  vs SCM3 64M); all SHA-256 verified. QAT 384×3 full-corpus plasmid not completed (tiny
  fixture round-trip + model selftest pass; prototype 500,577,583 B).

### Wave 2F (FAST5 and SLOW5/BLOW5)

- FAST5 (`--codec fast5`/`fast5-sf`, codec 8, format 10, F5Z2/F5Z3): `ssm1.fast5` 265,252 ->
  55,685 B (inner 55,573 B, 1 block); `single_fast5_v0.6.fast5` 31,379 -> 11,025 B;
  `PAF27096_pass_d9de0dac_0.fast5` 149,411,680 -> F5Z2 93,610,396 B (inner 93,609,580 B,
  12 blocks) / F5Z3 with `model_paf_fast5_fast64.sfm` 92,945,118 B (inner 92,944,302 B,
  12 blocks). All byte-exact SHA-256.
- SLOW5/BLOW5 (`--codec slow5`/`slow5-sf`/`blow5`/`blow5-sf`, codec 9, format 11,
  B5Z2/B5Z3): `test1.slow5` 20,281,193 -> 4,048,238 B (inner 4,048,126 B); `test1.blow5`
  6,202,664 -> 4,048,872 B (inner 4,048,760 B); `example3.blow5` 706,116 -> 657,742 B (inner
  657,630 B); `paf_zstd_svb.blow5` 97,491,274 -> B5Z2 92,604,020 B (inner 92,603,204 B,
  12 blocks) / B5Z3 91,909,804 B (inner 91,909,052 B, 11 blocks); `uhr_rna004_20k.blow5`
  719,411,836 -> B5Z2 655,761,223 B (inner 655,756,119 B, 79 blocks) / B5Z3 644,904,128 B
  (inner 644,899,152 B, 77 blocks). All byte-exact SHA-256.
- ONTZ framing overhead: 112 B for a 1-block file (16 B header + 40 B block header + 56 B
  footer); 816 B for 12 blocks, 752 B for 11 blocks, 5,104 B for 79 blocks, 4,976 B for 77
  blocks. Small SF fixtures emit F5Z3/B5Z3 magic with `model_len=0` when SF is not selected.
- These Wave 2F numbers are pre-2G4 SF; on build `2112a80` (unchanged on Wave 5G) F5Z3 is
  92,943,292 B, B5Z3 PAF 91,908,126 B, B5Z3 uhr 644,903,446 B (correction 95).

### Wave 2G1 (VCF3, CRAM v2, BEDZ v2)

- VCF3 (`--codec vcf`, magic `VCF3` v1, `VCFR` fallback; superseded by Wave 6C VCF4 above): GIAB 32 MiB **21,033,368 B** container
  (payload 21,031,080 B, 35 blocks, 28.7272 bits/record; -79.440% vs BGZF, -0.745% vs VCF2,
  -68.367% vs zstd -19); 64 MiB **20,900,523 B** container (payload 20,899,323 B, 18 blocks);
  Tier 1 **10,472,603 B** container (payload 10,472,235 B, 5 blocks; -59.311% vs BGZF, -60.691%
  vs VCF2); SUP **20,641,831 B** container (payload 20,640,695 B, 17 blocks; -53.130% vs BGZF,
  -86.118% vs VCF2); all SHA-256 verified. Legacy VCF1/VCF2 payloads decode (decode-only).
- CRAM v2 (`--codec cram`, level 6 default): tumor **109,229,271 B** container (stream
  109,228,327 B, 14 blocks; -0.892% vs samtools default, -3.704% vs CRAM v3), normal
  **47,818,130 B** container (stream 47,817,698 B, 6 blocks; -0.805% / -3.449%), demo
  **39,451,705 B** container (stream 39,451,337 B, 5 blocks; -26.856% / -4.747%); writer ->
  htslib and htslib -> reader SHA-256 match on all three; level 9 optional via native API.
- BEDZ v2 (`--codec bed`, version 2): GIAB **10,745,826 B** root ONTZ (BEDZ container 10,745,551
  B, 5 blocks; -66.090% vs zstd -19, -73.814% vs gzip -9, -5.236% vs v1); pileup **7,134,583 B**
  root ONTZ (container 7,133,924 B, 13 blocks; -81.561% vs zstd -19, -86.764% vs gzip -9,
  -32.234% vs v1); all 7 files beat gzip -9, bgzip -l 9, and zstd -19; legacy BEDZ v1 archives
  decode (decode-only).

### Phase 2/3 verdict

- **Signal < 45 MB / < 5.2 bits/sample: NOT reachable.** Free-side-info noise floor 5.1693
  bits/sample = 44,648,224 B (44.65 MB) held-out; paying for the 8-bucket sigma side info gives
  **5.4547 bits/sample = 47,113,278 B (47.11 MB)** > 45 MB; explicit dwell decomposition 6.73–6.83
  bits/sample (58.1–59.0 MB); best causal SF v3 6.09998 bits/sample on plasmid (498,773,529 B)
  and SF ss_128 6.4454 on ONTR (55,669,815 B); SCM1 6.4918 bits/sample (56,071,332 B) was the
  best non-neural causal codec, ~1.29 bits/sample (~11.2 MB) above the target. The gap is the
  dwell/step structure cost (steps 0.9209 + lengths 0.4545 bits/sample), not the noise.
- **FASTQ < 80 MB: met by FQZ10** (76,417,107 B = 4.9697 bits/base on gm24631; FQZ9 77,103,847 B historical). FQZ4 v1 (cm)
  81,940,062 B (5.3289 bits/base) was 1.94 MB above 80 MB; current FQZ4 v2 64M is 85,626,905 B; measured causal floor 82,138,269 B = 82.14 MB (brotli seq 26,052,719 + mixed qual
  55,998,623 + hdr 78,575 + len 8,352); FQZ4's adaptive coder beats the held-out estimate by
  198,215 B (sequence 25,872,482 B = 1.6826 b/base; quality 55,972,279 B = 3.6401 b/qual;
  headers 95,263 B), so the causal floor is ~82.0–82.14 MB; static-model floor ~85.0–85.2 MB.
  Overlap dead at 0.04x coverage (exact matches ≥ 30 bp cover 8.18% of bases; LZ best −48 KB vs
  order-8, +399 KB vs order-10). Reaching 80 MB would need quality ≤ 3.5028 bits/qual (best
  causal 3.6401) or sequence ≤ 1.5593 bits/base (best measured 1.6826).
- **Phase 3 speed: met** by `signal-speed` (602–704 MB/s 1T, 2.64–2.92 GB/s 8T at 2 MiB blocks,
  3.46 GB/s devnull observed under lower load; streaming RSS 51.1–61.1 MB at 8T 2 MiB, 1 MiB
  56.8–64.1 MB devnull / 50.6–53.1 MB pipe; all measured streaming configurations ≤ 64.1 MB /
  61.1 MiB). Hardware CRC32C 14.1 GB/s.

## 7. Experiment ledger (final statuses)

| ID | Track | Hypothesis | Result | Status |
|---|---|---|---|---|
| S0 | signal | VBZ baseline (pod5.vbz_compress_signal) | 0.8659 B/sample (6.927 bits) | baseline |
| S1 | signal | delta+zigzag order-0 entropy | 6.697 bits/sample | bound |
| S2 | signal | EWMA/Kalman causal predictor + step reset | H0 6.64–6.70 bits | explored |
| S3 | signal | oracle dwell-mean segmentation | H0 6.17 bits (k=3.0) | bound |
| S4 | signal | Kalman + context rANS (Signal A) | 56,266,923 B = 6.514 b/s (SKAL, legacy decode) | complete |
| S5 | signal | dwell segmentation + level/step/noise coding (Signal B) | 56,732,772 B = 6.568 b/s (SDW1, auto default) | complete |
| S6 | signal | context-mixing / bitplane / LPC (Signal C) | **SCM1 56,071,332 B = 6.4918 b/s = 6.28% below VBZ** | complete, integrated |
| S7 | signal | fast Golomb-Rice + SIMD + floor (Signal D) | rANS 56,854,889 B (6.5826 b/s), Rice 58,415,428 B (6.7632 b/s); floor ~6.55–6.62 | complete |
| S8 | signal | level dictionary + dwell-time modeling (Signal E) | SLVL 56,229,696 B = 6.5102 b/s; 64M 56,250,698 B | complete, integrated |
| S9 | signal | edge mask + jump delta + MAD + LPC + bitplane (Signal F) | SEDG 56,221,896 B = 6.5093 b/s; 8M 56,273,581 B = 6.5152 b/s | complete, integrated |
| S10 | signal | noise-floor attack (Signal G) | free-side-info floor 5.1693 b/s; paying sigma 5.4547 b/s = 47.11 MB; < 5.2 not reachable | complete |
| S11 | signal | fast decode architecture (Signal H) | SFSH rANS 57,364,988 B = 6.6420 b/s; 602–704 MB/s 1T, 2.64–2.92 GB/s 8T at 2 MiB | complete, integrated |
| F0 | fastq | zstd -19 / gzip -9 / zstd -22 baselines | 98,851,859 / 111,431,629 / 96,890,094 B; specialized SPRING 85,078,528 B, CoLoRd 90,024,198 B, BGZF 101,482,702 B | baseline |
| F1 | fastq | columnar + context rANS (FASTQ A) | FQZ1 86,179,820 B single-block; 8M 87,700,166 B = 5.703 b/base | complete, integrated |
| F2 | fastq | competing columnar codec (FASTQ B) | FQZ2 85,225,679 B = 5.543 b/base | complete, decode-only |
| F3 | fastq | entropy floor + dictionary (FASTQ C) | floor 82.14 MB; fq-dict 90,563,210 B | complete |
| F4 | fastq | quality context mixing + adaptive arithmetic + high-order sequence (FASTQ D) | FQZ4 v1 (cm) 81,940,062 B = 5.3289 b/base = 17.11% below zstd -19, 3.7% below SPRING (3.3–4.0 MB/s, 1.29–1.44 GB RSS); 64M 82,311,743 B; hardened (4 trap classes fixed, 6 regression tests); v1 historical/decode-only, current writer FQZ4 v2 (84,033,924 B single-block, 64M 85,626,905 B) | complete, integrated ≥ 16 MiB (v2 current) |
| F5 | fastq | overlap + homopolymer quality (FASTQ E) | FQZ3 84,083,787 B single-block = 5.468 b/base; 64M 85,036,759 B | complete, fallback/decode |
| C0 | container | ONTZ v1 + streaming + parallel (spine) | landed; 129/129 tests; hardware CRC32C 14.1 GB/s; perf patch (channel pipeline + raw pool + xxh64_u2); auto ONTR fallback; make linux 3,661,264 B | complete |
| P0 | pod5 | C Arrow IPC reader + ONTR export | landed; `pod5-to-ontr --stride 4` byte-exact | complete |
| X0 | build | zig cc static x86_64-linux-musl | landed; 3,661,264 B static ELF, sha256 `494792f8…` (BLOOD_CPU=x86-64-v3) | complete |
| R0 | red team | adversarial inputs, corruption fuzzing | all previously reported traps fixed and verified on final build: 3 signal codecs (SFSH rANS freq table, SLVL freq sum + metadata, SDW1 bounds) + 4 FQZ4 (cm) trap classes + auto ONTR fallback; 6 new FQZ4 regression tests; case suite 627 checks 0 traps, payload fuzz all codecs 0 traps, container fuzz quick 1,470 cases 0 traps; 36 accepted_invalid documented | complete |
| B0 | bench | reproducible size/speed/RSS leaderboard | 7 baselines MATCH; specialized FLAC/zstd/BGZF/gzip/SPRING/CoLoRd baselines verified; final rows in BENCHMARKS.md | complete |
| K0 | conformance | conformance + leaderboard runner | signal 9/9, FASTQ 12/12, all PASS; FASTQ rank 2 integrated-fastq 81,940,062 B (FQZ4) | complete |
| Q0 | perf | profiling, SIMD, multi-core scaling, <64 MB streaming | perf patch applied: 8T 2 MiB 2.92 GB/s devnull at 52.6–61.1 MB, 2.64 GB/s pipe at 51.1–60.9 MB; 1T 704/658 MB/s; SIMD negative on hot loops | complete |
| D0 | docs | README, ARCHITECTURE, EXPERIMENTS, USAGE, BENCHMARKS, SPEC | final 2026-12-26 14:30 UTC | complete |
| W2-F0 | fastq | Wave 2 FASTQ baselines (zymo 200k, 16S) | CoLoRd 183,765,606 / 310,677,652 B (4.6275 / 4.8487 b/base); SPRING 207,489,536 B **FAIL zymo** (38,118 headers corrupted), 348,765,696 B PASS 16S; zstd -22 209,193,546 / 357,919,190 B; gzip -9 273,403,797 / 503,139,806 B; BGZF -9 282,121,447 / 492,040,937 B | complete |
| W2-B0 | bam | Wave 2 aligned BAM/CRAM v3.1 baselines (samtools 1.25) | orig 207,601,904 / 90,012,452 / 69,977,139 B; BGZF 207,540,478 / 90,013,463 / 69,978,547; BGZF9 197,811,852 / 85,915,615 / 66,487,515; CRAM31 110,211,169 / 48,205,626 / 53,936,768; CRAM31-l9 109,816,467 / 48,047,252 / 53,724,957 B; all PASS | complete |
| W2-P0 | pod5 | Wave 2 POD5 signal baselines | plasmid: VBZ 553,997,927, FLAC -8 553,602,435, zstd -22 608,477,607 B; chrom: VBZ 244,780,185, FLAC -8 242,558,776, zstd -22 288,690,528 B; all PASS | complete |
| W2-PQ0 | parquet | Parquet+zstd (pyarrow 22.0.0) columnar baseline | gm24631_271 name/seq/qual: zstd default **L1** 114,635,137 B (7.4552 b/base), explicit L3 108,567,322 B (7.0606), L19 94,730,482 B (6.1607); demo_tumor.bam SAM columns: default L1 176,376,081 B (6.2853), explicit L3 156,880,220 B (5.5905; R4 tuned 156,851,031), L19 130,075,867 B (4.6354; R4 130,076,336); both round-trip SHA-256 match | complete |
| W2-V0 | vcf | VCF lossy variant summary baseline | demo_tumor.bam + chr20.fna: 3,491 SNPs / 3,055,824 pileup positions; raw 221,489 B; gzip -9 28,879 B (66.18 bits/variant); BGZF 26,344 B (60.37 bits/variant); R4 real ONT VCFs: Sniffles2 SV 29,193,537 BGZF → 14,152,349 columnar (-51.5%), happy 105,660,000 BGZF → 42,178,484 columnar (-60.1%); lossy, compared only at its own level | complete |
| W2-C0 | codec | Wave 2 codec tracks (BAMZ, SCM2, native POD5, --ref FASTQ, FQZ4 v2, neural signal, FQZ5, conformance/red-team) | landed: BAMZ `--ref` 107,038,839 / 47,425,190 / 38,859,980 B (-2.53% / -1.29% / -27.67% vs CRAM31-L9), no-ref 114,758,168 / 51,427,738 / 39,407,476; SCM2 56,055,846 B = 6.490 b/s (integrated), CLI 64M 56,092,001 B, dec 217.3 MB/s 1T; native POD5 514,970,977 B plasmid (6.298 b/s, -7.04% vs VBZ) / 230,234,889 B chrom (6.514 b/s, -5.94% vs VBZ), byte-identical; --ref FASTQ 117,395,892 / 51,050,705 / 40,190,961 / 87,195,811 B (4.2408 / 4.3108 / 5.3093 / 5.6706 b/b); FQZ4 v2 84,033,924 B gm (-1.23% vs SPRING, dec 99.0 MB/s), 173,646,091 B zymo (-5.51% vs CoLoRd); neural 55,737,508 B = 6.4532 b/s (-0.595% vs SCM1); FQZ5 (A1) and E1 final folded in W3-A1/W3-E1 | complete (FQZ5/E1 folded) |
| W2-R4 | vcf/parquet | R4 VCF + Parquet comparison | Sniffles2 SV VCF 29,193,537 BGZF → 14,152,349 columnar (-51.5%); happy VCF 105,660,000 BGZF → 42,178,484 columnar (-60.1%); Parquet L19 130,076,336 B BAM (18.5% > CRAM31-L9, 21.5% > BAMZ --ref); pyarrow default zstd = L1 | complete |
| W2-VCF | vcf | R5 native VCF codec (`--codec vcf`, VCF1/VCFR, CODEC_VCF=6; historical, superseded by VCF2/VCF3) | giab_hg001_happy.vcf.gz (102,304,634 BGZF; 1,160,380,574 raw; 5,856,769 records): **28,733,704 B** = 39.248 bits/variant = 3.560x BGZF (-71.9% vs BGZF, -68.2% vs bgzip -l 9, -68.8% vs gzip -9, -56.8% vs zstd -19, -55.3% vs zstd -22, -71.0% vs Parquet L3, -56.8% vs Parquet L19); 4T enc 520.3 / dec 580.2 MB/s; E1 conformance 19/19 PASS, fuzz 1,269/1,269 clean_fail | complete |
| W2-PQ1 | parquet | R5 Parquet table mode (`ontzip table enc|dec`, PQTZ) | FASTQ table gm24631: FQZ4 84,034,209 B archive / 84,033,981 B core (-11.3% vs Parquet L19), PQTZ 85,824,761 B (-9.4%); SAM table demo_tumor: BAMZ no-ref 117,063,668 B archive / 117,063,008 B core (-10.0% vs Parquet L19), BAMZ --ref 109,755,205 B archive / 109,754,545 B core (-15.6% vs Parquet L19; -0.06% vs CRAM31-L9), PQTZ 114,114,912 B (-12.3%); generic .parquet container = STORE wrapper (+816…+1,264 B); E1 table conformance 11/11 PASS | complete |
| W2-R1 | joint | R1 joint run-level archive (signal + basecalls + quality) | rejected: best separate sum 518,321,786 B (native pod5 514,970,977 + FQZ4 3,350,809); 10% target 466,489,607 B; empirical cross-layer gain ≤ 2.53 MB (0.49%), joint projection 515.79 MB (49.3 MB above target); basecalls do not align to signal at base level; plasmid_basecalls FQZ4 3,350,809 B, SPRING 3,636,224 B, FQZ1 3,658,610 B, zstd -19 4,103,445 B, gzip -9 4,542,395 B, CoLoRd segfault | complete (rejected) |
| W3-S1 | signal/pod5 | SCM3 + native pod5 SCM3 + GPU-trained signal model | SCM3 (`--codec signal-scm3` / `--signal-mode scm3`; per-block context granularity modes 0=1080, 1=360, 2=240, 3=120, 4=540, 5=600): plasmid pod5 **511,722,541 B = 6.2583 b/s** (91 blocks; -7.63% vs VBZ, -7.56% vs FLAC -8, -0.63% vs SEDG 8M 514,970,977; enc 4T 18.86 s / 925 MB, dec 4T 4.54 s / 329 MB, dec 1T 10.80 s / 248 MB); SCM3 ONTR FIFO 8M plasmid 511,419,166 B = 6.2546 b/s; chrom pod5 230,175,242 B = 6.5124 b/s 8M / 229,329,414 B = 6.4885 b/s 64M; signal_subset SCM3 64M 56,092,001 B = 6.4942 b/s (pre-v3 dec 185 MB/s 1T; Wave 2D1 v3 kernel 345 MB/s 1T / 0.40 s user), 8M 56,307,718 B = 6.5192 b/s (pre-v3 166 MB/s; v3 256 MB/s 1T / 0.54 s user); <55 MB target not met, >300 MB/s 1T target met by Wave 2D1 v3 kernel; MLX 256×256 MLP val 6.4183 b/s (too slow, rejected); byte-identical SHA-256 | complete |
| W3-A1 | fastq | FQZ5 high-coverage overlap/consensus FASTQ codec (`--codec fastq-cons`, alias `fqz5`, magic FQZ5, CODEC_FASTQ + mode 200) | 16S **304,824,907 B** (4.757 b/b, -1.88% vs CoLoRd 310,677,572, -12.60% vs SPRING 348,765,696, -24.04% vs zstd -19); zymo **168,120,059 B** (4.234 b/b, -8.51% vs CoLoRd 183,765,527, -18.97% vs SPRING 207,489,536, -21.73% vs zstd -19); 64M slices 16S 20,037,634 vs CoLoRd 21,609,325 (-7.3%), zymo 15,958,446 vs 17,372,882 (-8.1%); enc/dec 3.9–5.4 MB/s; 15–35% target not reached (quality is the floor); final binary sha256 `79dc1abd…` (3,287,779 B), blood test 180/180, selftest 10/10 | complete |
| W3-R3 | fastq | R3 learned FASTQ quality model (experiment `experiments/r3-learned`, not integrated) | gm24631 **77,826,106 B** vs FQZ4 81,940,062 (-5.021%; below 78 MB target; -8.5% vs SPRING 85,078,528); qual 51,465,767 B (3.3470 b/q vs 3.6401), seq 25,872,482 B (1.6826 b/b), model 392,560 B, hdr 95,263 B; 0.40/0.38 MB/s 1T; MLX/Metal training ~15 min; SHA-256 match | complete (experiment) |
| W3-P1 | perf | performance/SIMD push (BAMZ v1 rANS, SCM2 v6, FQZ4 v2 seq) | BAMZ `--codec bam` rANS dec 1T 222 MB/s real / 227 user, 4T 570 MB/s; enc 52/150 MB/s; demo_tumor `--ref` 109,754,801 B (+2.54% vs old range-coded 107,038,839), normal 48,523,856 (+2.32%), no-ref 52,358,745 (+1.81%); SCM2 v6 dec 1T 209/203 MB/s 64M, 4T 384 MB/s 8M, bitstream unchanged 56,092,001 B; FQZ4 v2 seq dec 1T 110.6/109.6 MB/s gm32 (86,705,711 B), 133.8/132.8 MB/s zymo32 (185,447,162 B); targets: BAMZ met, SCM2/FQZ4 not met | complete |
| W3-B1 | bam | BAMZ v2 (`--codec bam2`, codec id 7) learned quality model + aux/MM/ML specialization | demo_tumor `--ref` **96,243,396 B** (3.4297 b/b, -12.67% vs CRAM v3.1 110,211,169, -10.09% vs v1 range 107,038,839, 2.157x vs BGZF); normal **43,297,186 B** (3.5678 b/b, -10.18% vs CRAM, -8.70% vs v1); demo **35,435,672 B** (3.9687 b/b, -34.30% vs CRAM, -8.82% vs v1); QUAL 3.0575/3.1941/3.4418 b/q; model embedded 565 KB; slow max-compression tier (~1.4 MB/s 4T, ~0.4 MB/s 1T); v1 rANS stays fast path; blood test 180/180, selftest 10/10 | complete |
| W3-E1 | conformance | E1 conformance + red-team fuzzing for Wave 2 (final) | 97 entries / 48 experiments / 15 corpora ALL PASS, 0 failures, 100% SHA-256; red team 1059 ok / 305 clean_fail / 69 accepted_invalid / 0 traps; fuzzers 21,885 mutations 0 findings; bam2 rows on a3fb584c | complete |
| W2A-VCF2 | vcf | Wave 2A VCF2 integration (`src/vcf/codec.blood`, `src/vcf/rans.blood`) | giab_hg001_happy.vcf.gz (102,304,634 BGZF; 1,160,380,574 raw; 5,856,769 records): **21,191,237 B** (35 blocks, 28.946 bits/record, 54.758x raw, 4.828x BGZF; -79.3% vs BGZF, -68.1% vs zstd -19, -26.25% vs VCF1 28,733,704); 64M 21,069,424 B (18 blocks, -26.67% vs VCF1); streaming 4T enc 335 / dec 416 MB/s; SHA-256 `de5edef1…`; SV VCFs 148,698,125 B (546,000,094 raw / 44,040,868 BGZF, +237.6% vs BGZF) and 26,641,900 B (154,770,760 raw / 25,738,211 BGZF, +3.5% vs BGZF) — caveat; 10 tests in vcf_tests | complete |
| W2B-PLAT | platform | Wave 2B platform layer integration (`src/platform/*`, `src/platform/fmt.c`, `tests/platform_tests.blood`) | profiles/registry/info JSON/index+random access/recovery/verify/interop/atomic output/streaming gzip/bench stdin+breakdown/table flag validation/oversized-record rejection; 11 new tests; root 211/211, selftest 24/24; `build/ontzip` 4,001,635 B sha256 `77423ab3…`, `build/ontzip-linux` 4,336,456 B sha256 `6d6aaa31…` | complete |
| W2A-BEDZ | bed | Wave 2A BEDZ integration (`src/bed/{codec,stream,gz}.blood`, `src/bed/gz_ffi.c`, `CODEC_BED=10`, `FORMAT_BED=8`) | 7 files all beat gzip -9/bgzip -l 9/zstd -19: GIAB BED 166,794,900 → 11,339,610 B (5 blocks, 14.709x raw, -64.2% vs zstd -19); pileup 417,539,127 raw / 55,948,955 BGZF → 10,527,968 B (13 blocks, 39.660x raw, -72.8% vs zstd -19, -81.2% vs BGZF); 64M 11,337,953 / 10,508,312 B; plain BED byte-identical, `.bed.gz` decoded plain BED SHA-256 matches `gzip -dc` (logical lossless); self-contained gzip/BGZF inflater (no zlib); 17 tests in bed_tests | complete |
| W2A-GATES | gates | Wave 2A root gates | `blood check` ok; `blood lint` 0 findings; `blood test` 200/200; `blood build -o build/ontzip` ok (3,437,075 B sha256 `6492d961…`); `./build/ontzip selftest` 11/11; `make linux` ok (3,799,144 B static x86-64 ELF sha256 `bf7fc678…`, runtime unverified) | complete |
| W2G1-VCF3 | vcf | Wave 2G1 VCF3 integration (`src/vcf/{codec,rans,stream}.blood`, magic `VCF3` v1, `VCFR` fallback) | GIAB 32M **21,033,368 B** container (payload 21,031,080 B, 35 blocks, 28.7272 bits/record; -79.440% vs BGZF, -0.745% vs VCF2, -68.367% vs zstd -19); 64M 20,900,523 B container (payload 20,899,323 B, 18 blocks); Tier1 10,472,603 B container (payload 10,472,235 B, 5 blocks; -59.311% vs BGZF, -60.691% vs VCF2); SUP 20,641,831 B container (payload 20,640,695 B, 17 blocks; -53.130% vs BGZF, -86.118% vs VCF2); SHA-256 `de5edef1…` / `acb72e39…` / `787c06c9…`; 14 tests in vcf_tests | complete |
| W6C-VCF4 | vcf | Wave 6C VCF4 integration (`src/vcf/{codec,stream}.blood`, `legacy_v3.blood`, magic `VCF4` v1, persistent stream models + sparse reset, `VCFR` fallback) | GIAB 32M **20,601,834 B** container (payload 20,599,546 B, 35 blocks, 28.1409 bits/record; -2.052% vs VCF3, -79.862% vs BGZF, -69.016% vs zstd -19; target <= 20,612,700 B, margin 10,866 B); GIAB 64M 20,593,624 B; Tier1 10,469,194 B (-0.033% vs VCF3); SUP 20,639,970 B (-0.009% vs VCF3); SUP 64M 20,531,671 B; SHA-256 `de5edef1…` / `acb72e39…` / `787c06c9…`; VCF3 archives decode; speed user/insn <=1.23x VCF3 (ambient median 1.20x enc / 1.19x dec; concurrent 1.25x max), RSS GIAB enc 245.9->254.8 MB / dec 163.8->180.4 MB; 17 tests in vcf_tests; legacy conformance 49/49 | complete |
| W2G1-CRAM2 | cram | Wave 2G1 CRAM v2 integration (`src/cram/{cram_native,cram_codecs,cram_md5,cram_gzip}.c`, `cram_codecs.h`) | tumor **109,229,271 B** container (stream 109,228,327 B, 14 blocks, 3.8924 b/base; -0.892% vs samtools default 110,211,085, -3.704% vs CRAM v3); normal **47,818,130 B** container (stream 47,817,698 B, 6 blocks; -0.805% / -3.449%); demo **39,451,705 B** container (stream 39,451,337 B, 5 blocks; -26.856% / -4.747%); writer->htslib SHAs `6dfe71de…` / `7c707cf8…` / `557f9e54…`; htslib->reader SAM SHAs `dc516cf2…` / `fb520c2a…` / `7261aa72…`; quickcheck ok all; level 6 default, level 9 optional via native API; 4 tests in cram_tests | complete |
| W2G1-BEDZ2 | bed | Wave 2G1 BEDZ v2 integration (`src/bed/codec.blood`, payload `BEDZ` v2) | 7/7 files beat gzip -9/bgzip -l 9/zstd -19: GIAB **10,745,551 B** BEDZ / 10,745,826 B ONTZ (5 blocks, -66.090% vs zstd -19, -5.236% vs v1); pileup **7,133,924 B** BEDZ / 7,134,583 B ONTZ (13 blocks, -81.561% vs zstd -19, -32.234% vs v1); draft 1,213,935 B; trf 963,064 B; calls 962 B; v4.2.1 1,214,448 B; sv_tier1 119,525 B; all SHA-256 match; 20 tests in bed_tests | complete |
| W2G1-GATES | gates | Wave 2G1 root gates | `blood check` ok; `blood lint` 0 findings; `blood test` 242/242; `blood build -o build/ontzip` ok; `./build/ontzip selftest` 33/33; `make linux` ok (static x86-64 ELF); final binary hashes in §8/§9 | complete |
| W2G3-FQZ9 | fastq | Wave 2G3 FQZ9 fastq-nn swap (`src/fastq/nn_codec.blood`, `src/ffi/fqz9_qual.c` + `model.h`/`featstate.h`/`rc.h`/`fqz9_model.h`, payload magic `FQZ9`, registry format_version 2) | gm **77,103,847 B** container (archive 77,103,159 B, 10 blocks, 5.0144 b/b; -5.81% vs FQZ5, -9.37% vs SPRING, -22.00% vs zstd -19; -587,794 B vs FQZ6 container); zymo **155,630,021 B** (archive 155,628,757 B, 19 blocks, 3.9190 b/b; -7.43% vs FQZ5, -15.31% vs CoLoRd; -2,456,571 B vs FQZ6); 16S **287,299,511 B** (archive 287,297,223 B, 35 blocks, 4.4838 b/b; -5.75% vs FQZ5, -7.52% vs CoLoRd; -2,977,076 B vs FQZ6); SHA-256 `417e1b94…` / `4fb5bda6…` / `d8ea3349…`; zstd model container (+3,877 / +2,379 / +5,049 B vs handoff xz); FQZ6 archives decode (decode-only); tests 257/257, selftest 33/33 | complete |
| W4B-RA | platform/fastq/fast5/slow5 | Wave 4B random access for FQZ9, FAST5, SLOW5/BLOW5 (`src/fastq/nn_codec.blood`, `src/platform/{api,index,info,registry,cli}.blood`, `src/ffi/{fast5_v2.h,h5scan_fast5_adapter.c}`, `src/fast5/fast5_v2.blood`, `src/signal/scm3.blood`) | FQZ9 v2 opt-in (`--random-access`/`--chunk-bases`/`--index`, default 1,048,576 bases/chunk, 48 B chunk table, shared model); full gm v2 **78,225,912 B** (archive 78,225,224 B, 10 blocks, 120 chunks, 5.0873 b/b, +1,122,065 B / +1.455% vs v1 77,103,847 B), enc 169.1 s / 1.459 MB/s, dec 174.8 s / 1.411 MB/s RSS 552,206,336 B, SHA-256 `417e1b94…` match, verify 10/10, sidecar 106,084 B (3,886 records, 21 ms), get-record 0/1000/2000/3885 908/914/906/540 ms, get-read 871 ms, get-range 954 ms, all byte-exact; subset chunk tradeoff 1M +0.80%, 2M +0.50%, 4M +0.22%, 8M +0.001%; FAST5 `.oidx` get-record/get-read raw Signal bytes (ssm1 127,844 B×3, multi 100 reads/301 chunks, PAF 4,000 reads/5 inner blocks, 93,610,396 B, sidecar 123,955 B, get-record 0/1/1234/3999 345/105/324/101 ms); SLOW5/BLOW5 `.oidx` get-record/get-read original record bytes (ssm1 255,782 B×3, test1 100 records, PAF 4,000 records/5 inner blocks, 92,604,020 B, sidecar 117,729 B, get-record 0/1/1234/3999 321/320/323/102 ms); get-range on FAST5/SLOW5 full-decodes; get-region fails cleanly; tests 260/260, selftest 33/33; `build/ontzip` 8,638,483 B sha256 `79c0de87…`, `build/ontzip-linux` 8,593,320 B sha256 `b7562289…` | complete |
| W2E-BAMZ4/SF | bam/signal | Wave 2E BAMZ v4 + SF neural signal codec (`src/bam/v2.blood`, `src/ffi/bamz2.c`, `src/signal/sf/*`, codec 13) | BAMZ v4 tumor 93,540,363 B (12 blocks, 3.3334 b/base, -15.13% vs CRAM v3.1, -1.55% vs BAMZ v3; decoded BAM `a1258890…`; 32 MB handoff 93,539,649 B; root 8 MiB +714 B); SF v2 fast64 plasmid 502,598,132 B (v3 codec 502,486,508 B), ss 55,681,095 B (v3 55,669,815 B), chrom 226,801,532 B (v3 226,750,552 B); v3 384×3 plasmid 498,773,529 B | complete |
| W2G4-SF3 | signal | Wave 2G4 SF v3 signal codec (`src/ffi/sf_*`, `third_party/lzma-sdk`, `src/signal/sf/models/model_plasmid_v3.sfm`) | plasmid v3 498,773,529 B (6.09998 b/s, -9.97% vs VBZ, -9.90% vs FLAC -8, -2.53% vs SCM3; container `8146a4c7…`, decoded `342d303b…`); fast64 502,486,508 B; ss 55,669,815 B; chrom 226,750,552 B; SF01 v2/SFMD v3/SFEB v1/P5SG v2; tests 258/258, selftest 33/33; build 8,538,755 B `390ac454…` | complete |
| W2H1-VERIFY | verification | Wave 2H1 reliability/conformance verification (commit `a488937`) | 62 experiments / 122 entries / 25 corpora / 0 failures; red-team/fuzz 0 serious (corrupt 26,266 cases, fuzz 1,648, stream 20/20, cross-version 30/30, platform 24/24, audit 39 probes 0 defects); 14 fixes; ONTC 16-member 1,774,404,688 B `2e0e5fa7…`, verify OK 16/16; tests 257/257, selftest 33/33; build 8,405,591 B `caa7a77b…` | complete |
| W4C-RSS | perf | Wave 4C bounded peak RSS (FQZ9, FAST5/SLOW5, BAMZ v4, ONTC) | FQZ9 gm/zymo/16S RSS 653,377,536 / 1,722,040,320 / 2,362,998,784 B enc, 778,518,528 / 1,697,054,720 / 2,837,446,656 B dec; FAST5 PAF 582,221,824 / 223,592,448 B; SLOW5 PAF 446,382,080 / 141,361,152 B; SLOW5 uhr 1,293,090,816 / 205,701,120 B; BAMZ v4 tumor 889,356,288 / 838,762,496 B; ONTC create 3,139,567,616 B (archive 1,774,307,106 B `c1a6a390…`); tests 261/261, selftest 33/33; build 8,705,283 B `43009e5c…` | complete |
| W4A-COMPAT | compatibility | Wave 4A compatibility policy and legacy decode (`docs/COMPATIBILITY.md`, `src/platform/registry.blood`, `src/vcf/legacy_v1.blood`, `src/vcf/legacy_v2.blood`, `src/bed/legacy_v1.blood`, `src/ffi/bamz2_legacy_v2/`, `src/ffi/bamz2_legacy_v3/`, `tests/fixtures/legacy/`, `tools/legacy_conformance.py`) | 48 golden fixtures (13 legacy, 35 current), legacy conformance 48/48; current round-trips unchanged; tests 263/263, selftest 34/34; build 10,143,027 B `0cbad2c8…`, linux 10,252,136 B `616a7034…` | complete |
| W2H2b-FINAL | benchmarks/docs | Wave 2H2b final-build benchmark re-run and docs reconciliation (`2112a80`) | final build 10,143,027 B `0cbad2c8…`; selftest 34/34, legacy conformance 48/48; headline benchmarks re-run on final build (see §6 and BENCHMARKS.md#final-build-provenance); docs reconciled (BENCHMARKS, SPEC, EXPERIMENTS, README, USAGE, PLATFORM, COMPATIBILITY, docs/benchmarks/*) | complete |

## 8. Verification plan (final gates)

- **Wave 8R readiness (2026-12-30, main `6379e87`):** `blood check` ok; `blood lint` 0
  findings (1 pre-existing advice); `blood test --timeout 120` **276/276**; `blood build -o
  build/ontzip` ok (`build/ontzip` 11,333,923 B sha256 `8494d77e…`, unchanged); `./build/ontzip
  selftest` 34/34; legacy conformance 49/49; `make linux` ok (`build/ontzip-linux` 11,700,128 B
  sha256 `b28835907dab49cad607282821ee9c1e8628bfe8bdfa6e2a749161418a0e3457`). x86-64 Linux
  runtime verified on GitHub Actions `ubuntu-latest` (run 52866886525, 2026-12-31): asset
  sha256 verified, `selftest` 34/34, `corpus selftest` OK, legacy conformance 49/49, 7
  byte-exact round-trips. First run (52817184646) failed 8/49 legacy fixtures (`scm2`, `scm3`,
  `pod5_scm3`, `sf2`, `sf2_pod5`, `sf2_pod5_v1`, `sf3`, `sf3_pod5`), exposing scalar-path bugs
  in `src/ffi/scm_kernel.c` (duplicate lane indices) and `src/ffi/sf_codec.c` (`mlp_probs`
  reset and summation order), fixed in `6379e87`. Full conformance matrix and red-team suites
  were not re-run for Wave 8R at the time (latest were Wave 7C H2e on `8494d77e…`). Superseded by the H2f verification on `fd59bc10…` and the Wave 9 H2g final verification on `79bc926c…` (68 experiments / 129 entries, 0 failures; red-team 0 serious; see `docs/REDTEAM_WAVE4.md` §13.11).

- **Wave 1 gates (2026-12-26, historical build `2da1d505…`):** `blood check` ok; `blood lint`
  0 findings; `blood test` **129/129**; `blood build` ok; `./build/ontzip selftest` **9/9**;
  `build/ontzip` 1,282,819 B, sha256 `2da1d505…`.
- Property tests (`std.Tape` / `verify.property`) for entropy coder, predictors, varint, checksums,
  container; model checking (`verify.spec`) for the streaming container state machine (proved 1511
  states); fuzz corrupted frame headers, truncated blocks, bad CRCs, oversized lengths (0 traps on
  final build; `raw_len` DoS rejected at ~2.5 MB RSS).
- Bit-exact round-trip on both corpora (SHA-256 of raw vs decoded) with zero temp files:
  signal `b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d`, FASTQ
  `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74`.
- Conformance: signal 9/9 edge cases, FASTQ 12/12 edge cases, all PASS (leaderboard
  2026-12-26T00:17Z; signal rank 1 `integrated-signal` 56,071,340 B; FASTQ rank 1 `fq-cm`
  81,940,054 B, rank 2 `integrated-fastq` 81,940,062 B (FQZ4), rank 3 `fq-overlap` 84,083,779 B).
- FQZ4 hardening: 4 repros `fq4_trunc30`/`fq4_oom_total`/`fq4_oom_n`/`fq4_varint2` exit 1
  with `CodecError.Invalid { reason: "fastq cm" }`; FQZ4 payload fuzz 1,455/1,455 clean_fail,
  0 traps; `attack_fq_cm` 7 clean; quick container mutation fuzz 1,470 cases (1,176 clean_fail,
  294 timeout at 5 s cap, 0 traps); conformance `fq-cm` + `integrated-fastq` PASS 12/12;
  corpus round-trip 81,940,054 B (fq-cm) / 81,940,062 B (integrated) SHA-256 `417e1b94…`;
  64M CLI 82,311,743 B (FQZ4 v1 historical). Auto fallback: `auto_fake_ontr.bin` 48 -> 142 B delta=1, byte-exact
  round-trip; explicit `--codec signal` still rejects malformed ONTR.
- Red-team status (Wave 1 build `2da1d505…`): all previously reported traps fixed and verified
  on that build — 3 signal codecs + 4 FQZ4 + auto fallback. Case suite 627 checks: 410 ok, 181 clean_fail, 36
  accepted_invalid, 0 traps, 0 wrong_roundtrip; payload fuzz on final build: all signal codecs
  (SEDG/edge, SCM1, SFSH rANS, SFSH rice, SLVL, SDW1, SFST rice, SKAL) 0 traps; FQZ1/FQZ3 0
  traps; FQZ4 1,455/1,455 clean_fail 0 traps; container fuzz quick 1,470 cases (1,176
  clean_fail, 294 timeout at 5 s cap, 0 traps); 36 accepted_invalid documented (4 signal ONTR
  edge, 10 FASTQ non-template/qual edge, 22 container info/raw_len edge).
- Refinement types (`where`) for header invariants/bit widths; typed effects (`needs`/`provide`)
  for I/O; hardware CRC32C via C FFI (`CrcHw`).
- **Wave 3 cross-compile (historical build `a3fb584c…`):** `make linux` → `build/ontzip-linux`
  3,661,264 B static x86-64 ELF stripped, sha256
  `494792f83b42d84d3a7c645f08ea9887f8dd496a3d4b06fb54038181544a034c` (BLOOD_CPU=x86-64-v3);
  runtime execution on x86-64 Linux unverified locally (no qemu/Docker).
- Wave 2 baselines: `tools/bench.sh verify` PASS — all Wave 1 and Wave 2 reference bytes match
  (fastq_zymo 5 entries, fastq_16s 5, bam_tumor 5, bam_normal 5, bam_demo 5, pod5_plasmid 3,
  pod5_chrom 3); `tools/bench.sh selftest` PASS (14 checks). All Wave 2 baseline round-trips
  PASS SHA-256 except SPRING on `zymo_gut_200k.fastq.gz` (FAIL: 38,118/200,000 headers
  corrupted at internal `@`, decoded 711,755,334 vs 711,760,223 B, SHA-256 `3f8df98b…` vs
  `4fb5bda6…`; recorded as FAIL, not a valid lossless baseline). BAM/CRAM round-trip verified
  by streaming `samtools view` SAM SHA-256; POD5 FLAC/zstd round-trip verified by streaming raw
  int16 samples SHA-256; VBZ verified in-process. Parquet+zstd round-trip verified by
  reconstructing the exact FASTQ/SAM bytes from the Parquet table (SHA-256 match); VCF generated
  from `demo_tumor.bam` + `chr20.fna` (3,491 SNPs; BGZF 26,344 B = 60.37 bits/variant; gzip -9
  28,879 B = 66.18 bits/variant) and compared only at its own level (lossy variant summary).
- Wave 2 codec gates (final tree, 2026-12-27): `blood check` ok; `blood test` **170/170**;
  `blood build -o build/ontzip` ok; `./build/ontzip selftest` **9/9**; `blood lint` 0 findings in
  each track's own files (pre-existing findings in other tracks' files noted by tracks).
  BAMZ: SAM SHA-256 equal on all three corpora in `--ref` and no-ref modes (tumor `6dfe71de…`,
  normal `7c707cf8…`, demo `557f9e54…`), raw BAM `gzip -dc` SHA-256 equal; 13 new
  `tests/bam_tests.blood`; red-team bam group 97 ok / 32 clean_fail / 2 accepted_invalid / 0
  traps; `fuzz_bam.py --quick` 2,075 file + 493 payload mutations, 0 traps.
  SCM2: `tests/signal_tests.blood` edge cases + corrupted-payload tests; conformance
  integrated-signal 56,055,846 B and CLI 64M 56,092,001 B PASS.
  Native POD5: byte-identical SHA-256 round-trip on `plasmid_556.pod5` (514,970,977 B) and
  `chrom_acc_576.pod5` (230,234,889 B); 5 new `tests/pod5_tests.blood`; tiny fixtures
  (`tiny_vbz.pod5`, `tiny_uncompressed.pod5`, `tiny_fallback.pod5`).
  `--ref` FASTQ: SHA-256 round-trip on demo_tumor `516dd4e9…`, demo_normal `032991fd…`; 12/12
  `tests/fastq_ref_tests.blood`; wrong/missing ref exits 1 cleanly.
  FQZ4 v2: conformance `integrated-fastq` 84,033,924 B and `integrated-cli-fastq-1t-32m`
  86,705,712 B PASS 18/18 edges; v1 blobs still decode.
  Neural signal: round-trip SHA-256 `b647f6ca…` on `signal_subset.ontr`; experiment only.
  VCF codec (R5): decode SHA-256 `de5edef1…` matches raw on `giab_hg001_happy.vcf.gz`; E1
  conformance `integrated-cli-vcf-4t` 28,733,103 B (39.248 bits/record, 264.9 MB/s enc, 268.9
  MB/s dec, 234.0 MB RSS, edges 19/19 PASS incl. long_info_100k, long_id_70k, long_sample_70k,
  BGZF-wrapped/truncated/corrupt); payload fuzz 1,269/1,269 clean_fail, 0 traps; 7 tests in
  `tests/vcf_tests.blood`; long-field ≥ 65,536 B bug fixed (11 long-field cases round-trip).
  Parquet table mode (R5): table equality + canonical hash match on FASTQ/SAM tables; E1 table
  conformance PASS on `happy_200k.pqt0` (46,308,825 B → 2,679,370 B, 17.28x, edges 11/11);
  generic `.parquet` container byte-identical SHA-256 on all four files.
  R1 joint archive: experiment only (rejected); basecall baselines SHA-256 verified except CoLoRd
  segfault (exit 139).
- Wave 3 gates (final tree, 2026-12-27): `blood check` ok; `blood lint` 0 findings; `blood test`
  **180/180**; `blood build -o build/ontzip` ok; `./build/ontzip selftest` **10/10**;
  `build/ontzip` 3,304,275 B sha256 `a3fb584c…` (W3-B1 rebuild; A1's final binary was
  `79dc1abd…`). SCM3/pod5 SCM3: byte-identical SHA-256 on `plasmid_556.pod5` (511,722,541 B)
  and `chrom_acc_576.pod5` (230,175,242 B 8M / 229,329,414 B 64M); signal_subset SCM3 64M
  56,092,001 B / 8M 56,307,718 B SHA-256 `b647f6ca…`; guard fix `n_reads > raw_len/54`.
  FQZ5: SHA-256 round-trip on zymo (`4fb5bda6…`) and 16S (`d8ea3349…`); conformance
  `fastq-cons` 1t/4t PASS 18/18 edges; red-team fastq group incl. `fastq-cons` 0 traps.
  R3: experiment package `blood check` ok, lint 0, test 1/1, build ok, selftest round-trips
  `sample.fastq`; corpus SHA-256 `417e1b94…` matches.
  W3-P1: BAMZ rANS `tests/bam_tests.blood` 13/13; old range-coded containers still decode with
  matching SHA; SCM2 v6 bitstream unchanged (56,092,001 B, SHA-256 `b647f6ca…`); FQZ4 v2 seq
  SHA-256 match.
  BAMZ v2: raw BAM `gzip -dc` SHA-256 matches on all three corpora (tumor `a1258890…`, normal
  `656f95f8…`, demo `cdb6ed56…`) in both C CLI and root CLI; experiment package test 1/1,
  roundtrip ok `raw=355830 comp=99063 blocks=1`; shared test invalid-codec assertions updated
  from 7 to 8.
  E1 final: 97 entries / 48 experiments / 15 corpora all PASS, 0 failures, 100% SHA-256; red
  team 1059 ok / 305 clean_fail / 69 accepted_invalid / 0 traps; fuzzers 21,885 mutations 0
  findings; bam2 rows added on `a3fb584c…`.
  Bench harness: `tools/bench.sh verify` PASS (all Wave 1 + 31 Wave 2 reference baseline bytes
  match); `tools/bench.sh selftest` PASS (14 checks); `du -sh ~/ontzip` = 3.4 GB
  (≤ 4.8 GB cap).
- Wave 2A gates (final tree, 2026-12-28): `blood check` ok; `blood lint` 0 findings; `blood test`
  **200/200**; `blood build -o build/ontzip` ok; `./build/ontzip selftest` **11/11**;
  `build/ontzip` 3,437,075 B sha256
  `6492d961f3985b7a7b93f11cb10ff0fda98ca5885a9913b6b109e5a1fe9ff304`; `make linux` ok;
  `build/ontzip-linux` 3,799,144 B static x86-64 ELF sha256
  `bf7fc67834882b62df69dfd6f6b314cc517b8bf049a39fc9d41af6e292a7ff1f` (runtime on x86-64 Linux
  unverified locally). VCF2: giab 21,191,237 B (32M) / 21,069,424 B (64M), SHA-256 `de5edef1…`;
  SV VCFs 148,698,125 B (`787c06c9…`) / 26,641,900 B (`acb72e39…`), both SHA-256 match raw;
  `--codec auto` same 21,191,237 B; 10 tests in `tests/vcf_tests.blood`. BEDZ: 7/7 files
  SHA-256 match (plain BED byte-identical; `.bed.gz` decoded plain BED matches `gzip -dc`:
  `acff2922…`, `87a06d48…`); `--codec auto` plain/gz/stdin detected; `bench --codec bed`/`auto`
  round_trip OK; `info` shows `codec: bed (10)`, `block_size: 33554432`, `bed=5`, footer valid;
  17 tests in `tests/bed_tests.blood`. Conformance/red-team/fuzz suites were not rerun for
  Wave 2A (Wave 3 results remain the last full run).

- Wave 2B gates (final tree, 2026-12-28): `blood check` ok; `blood lint` 0 findings; `blood
  test` **211/211** (200 existing + 11 platform tests in `tests/platform_tests.blood`);
  `blood build -o build/ontzip` ok; `./build/ontzip selftest` **24/24**; `build/ontzip`
  4,001,635 B sha256 `77423ab37808e6973b5dca8d75d61c38487198fde3456f9bf3bd7711a819dec4`;
  `make linux` ok; `build/ontzip-linux` 4,336,456 B static x86-64 ELF sha256
  `6d6aaa31036b79833bd0fba6b7256fa096cd196a7c1d7448410127b637a0bba6` (runtime on x86-64 Linux
  unverified locally). Wave 2B manual CLI verification (scratch `/tmp/ontzip-w2b`, cleaned):
  profiles --json/codecs --json (24 rows, 9 codecs incl bed id=10 BEDZ); signal fast
  57,484,252 B (54 blocks SFSH) / balanced 56,307,718 B (16 blocks SCM3) / max 56,092,001 B
  (2 blocks SCM2); gzip FASTQ streaming fast 87,700,166 B (30 blocks FQZ1, 3,886 records,
  123,012,560 bases) / archive 85,626,905 B (4 blocks FQZ4, verified=true, index 3,886
  records/15,704 B), fastq-cons and --ref on gzip rejected exit 2, pathological all-A and
  multi-member gzip round-trip OK; BAM `demo.bam --ref demo.fasta` fast 39,582,837 B (4
  blocks), `bam2sam` SHA-256 `7261aa72…` matches `samtools view -h --no-PG` on raw demo.bam
  and ONTZ BAM container (container needs `--ref`), BAM2 container `small.bam` matches
  samtools, BAM stdin with ref produces identical container; VCF fast 21,191,237 B (35 blocks
  VCF1, 5,856,769 records), dec SHA-256 `de5edef1…` matches raw; POD5 tiny + chrom_acc_576
  `info --json --deep` reports format.name=pod5, payload_magic=P5MD, container_codec_id=1,
  container_codec=signal, codec_counts.signal=2/73, magics P5MD/P5SG, records=966, reads=966,
  samples=282,753,070, chrom fast 232,393,550 B (73 blocks); BED small fast 211 B (format bed,
  BEDZ, records 3, round-trip OK); verify good/corrupt (corrupt exit 1, blocks_failed 1,
  checksum_mismatch); index build/show/get-block/get-range/get-record/get-read (ONTR UUID from
  record 1, FASTQ record 2, POD5 record 0 with --index); recover truncate footer → raw matches
  signal_subset.ontr, recover corrupt --rebuild → verify ok, blocks 53<54; bench-random
  signal_fast.ontz (20 samples, 4096 range): index_load 387 µs, block median 5,328 µs (502.1
  MB/s), range median 4,658 µs, record median 4,308 µs, 0 errors; bench-recovery signal_fast
  all 10 variants verified=true, truncate_footer/corrupt_payload rebuilt_ok=true; table
  happy_200k.pqt0 → 2,679,418 B, dec SHA-256 `e4960af6…` matches, --threads/--ref/--mode sam
  exit 2; atomic output: failed enc/dec/table preserve existing sentinel and leave no
  output/tmp; bench stdin BAM auto + breakdown, VCF stdin + breakdown, BAM2 stdin, POD5
  breakdown, gzip FASTQ bench breakdown all exit 0; Parquet/PQT0 generic enc reports format
  parquet/pqt0 honestly; oversized BAM (4.5 MB record) and VCF (4.5 MB line) enc fail exit 1
  TooLarge with no output; pod5-to-ontr tiny round-trip OK and chrom_acc_576 --stride 4 SHA-256
  `b647f6ca…` matches signal_subset.ontr; enc/dec --json works (stdout for file output, stderr
  when binary output is stdout); enc --verify --index works. Conformance/red-team/fuzz suites
  were not rerun for Wave 2B.

- Wave 2G1 gates (final tree, 2026-12-28): `blood check` ok; `blood lint` 0 findings; `blood
  test` **242/242** (vcf_tests 14, bed_tests 20, cram_tests 4, platform_tests updated for
  BEDZ v2/VCF3); `blood build -o build/ontzip` ok; `./build/ontzip selftest` **33/33**; `make
  linux` ok. Final binary sizes/SHA-256 recorded in §9 item 66. Corpus verification (root CLI):
  VCF3 GIAB 32M 21,033,368 B container (payload 21,031,080 B, 35 blocks, SHA-256 `de5edef1…`),
  64M 20,900,523 B container (payload 20,899,323 B, 18 blocks, same SHA); Tier1 10,472,603 B
  container (payload 10,472,235 B, 5 blocks, SHA `acb72e39…`); SUP 20,641,831 B container
  (payload 20,640,695 B, 17 blocks, SHA `787c06c9…`); streaming GIAB enc 2.73 s / dec 4.24 s,
  Tier1 enc 7.35 s / dec 0.48 s, SUP enc 5.08 s / dec 1.30 s; bench GIAB 4T enc 443.7 / dec
  559.5 MB/s, 1T 163.8 / 175.0 MB/s, RSS 1,426.7 MB. CRAM v2 tumor 109,229,271 B container
  (stream 109,228,327 B, 14 blocks), normal 47,818,130 B (stream 47,817,698 B, 6 blocks), demo
  39,451,705 B (stream 39,451,337 B, 5 blocks); quickcheck ok all; writer->htslib SHAs
  `6dfe71de…` / `7c707cf8…` / `557f9e54…`; htslib->reader SAM SHAs `dc516cf2…` / `fb520c2a…` /
  `7261aa72…`; bench tumor enc 38.4 / dec 464.8 MB/s, RSS 906.8 MB. BEDZ v2 all 7 files SHA-256
  match; GIAB 10,745,826 B ONTZ (BEDZ container 10,745,551 B, 5 blocks), pileup 7,134,583 B ONTZ
  (container 7,133,924 B, 13 blocks), draft 1,214,018 B, trf 963,147 B, calls 1,045 B, v4.2.1
  1,214,531 B, sv_tier1 119,608 B; bench GIAB 4T enc 193.0 / dec 259.4 MB/s, RSS 412.1 MB;
  pileup 4T enc 454.5 / dec 719.1 MB/s, RSS 1,051.3 MB. Conformance/red-team/fuzz suites were
  not rerun for Wave 2G1.

- Wave 2G3 gates (final tree, 2026-12-28): `blood check` ok; `blood lint` 0 findings; `blood
  test` **257/257**; `blood build -o build/ontzip` ok; `./build/ontzip selftest` **33/33**;
  `make linux` ok. Final binary sizes/SHA-256 recorded in §9 item 78. Corpus verification
  (root CLI, 4T, 8 MiB chunks): gm 77,103,847 B container (archive 77,103,159 B, 10 blocks,
  SHA-256 `417e1b94…`), zymo 155,630,021 B container (archive 155,628,757 B, 19 blocks,
  SHA-256 `4fb5bda6…`), 16S 287,299,511 B container (archive 287,297,223 B, 35 blocks,
  SHA-256 `d8ea3349…`); enc/dec timings and RSS in §4 Wave 2G3 results. FQZ8 fast2 model
  sanity and mismatched-model rejection verified. Conformance/red-team/fuzz suites were not
  rerun for Wave 2G3.

- Wave 4C gates (final tree rebased onto Wave 4B `954ced0`, 2026-12-28): `blood check` ok;
  `blood lint` 0 findings; `blood test` **261/261**; `blood build -o build/ontzip` ok;
  `./build/ontzip selftest` **33/33**; `make linux` ok. Final binaries: `build/ontzip`
  8,705,283 B sha256 `43009e5c…`; `build/ontzip-linux` 8,668,712 B static x86-64 ELF sha256
  `ffa78b76…`. Byte-identical
  verification against baseline `7bf9b08`: FQZ9 gm/zymo/16S containers 77,103,847 /
  155,630,021 / 287,299,511 B with SHAs `da5cbf01…` / `3631127b…` / `3601d4d1…`; decoded
  SHAs `417e1b94…` / `4fb5bda6…` / `d8ea3349…`; FAST5 PAF 93,610,396 B `01f92b28…`, SLOW5 PAF
  92,604,020 B `517d0f12…`, SLOW5 uhr 655,761,223 B `7c58537a…`; BAMZ v4 tumor 93,540,363 B
  `73a2eb8a…`, decoded BAM `a1258890…`; ONTC 1,774,307,106 B `c1a6a390…`, `corpus verify`
  16/16 OK. Peak RSS in §4 Wave 4C results. Conformance/red-team/fuzz suites were not rerun
  for Wave 4C.

### Final-build verification (Wave 2H2b, `2112a80`, 2026-12-28)

- **Gates:** `blood check` ok; `blood lint` 0 findings; `blood test` **263/263**; `blood build -o
  build/ontzip` ok; `./build/ontzip selftest` **34/34**; `make linux` ok; legacy conformance
  **48/48** (13 legacy, 35 current; byte-exact decode at 1T and 4T, `info`, `verify`, registry
  status). Final binaries: `build/ontzip` **10,143,027 B** sha256
  `0cbad2c8451dec32a0b24aaf1b1baa7daa7b72c86b462f60bb5174495915ceab`; `build/ontzip-linux`
  **10,252,136 B** static x86-64 ELF sha256
  `616a7034b334130934943ccc740132dd01884974cc3a532c79e44c092baaaa7d` (runtime on x86-64 Linux
  unverified locally).
- **Final-build benchmark re-run:** headline codecs re-encoded and decoded on `2112a80` with
  `/usr/bin/time -l` (wall/user/sys/RSS) and SHA-256 checks; exact bytes, container SHAs,
  decoded SHAs, timings and RSS are in §6 final-build headline results and
  `docs/BENCHMARKS.md#final-build-provenance`. All container sizes and decoded SHAs match the
  documented values (F5Z3/B5Z3 SF-selected sizes are slightly smaller than the pre-2G4
  numbers; correction 95); timings were measured on a shared machine with concurrent Wave 2H2a
  conformance/red-team load and are therefore pessimistic (not directly comparable to the
  isolated Wave 2G3/2G4/4C numbers).
- **Conformance/red-team:** Wave 2H2a conformance (build `0cbad2c8…`, commit `2112a80`)
  recorded 64 experiments / 125 entries / 25 corpora / 0 failures in
  `docs/conformance/leaderboard.md` and `docs/conformance/results.json` (every entry on that
  build); Wave 2H2a red-team/fuzz recorded 0 serious findings (corrupt 15/15 codecs, 27,445
  cases; fuzz 20/20 targets, 1,768 cases; stream 21/21; cross-version 47/47; platform 31/31;
  audit 39 probes, 0 defects) in `docs/REDTEAM_WAVE4.md` §13, re-run on the final build
  `2ed84946…` (`ca1e896`, Wave 5G POD5 `get-read` UUID patch; codec outputs identical) with
  the same 0-serious result.

### Wave 5G verification (2026-12-29, on `b2feaf3`)

- **Gates:** `blood check` ok; `blood lint` 0 findings; `blood test` **263/263** (with
  `corpora/chrom_acc_576.pod5` and `corpora/wave2/demo.bam` hardlinked; 3 POD5 tests need the
  gitignored `corpora/chrom_acc_576.pod5`); `blood build -o build/ontzip` ok; `./build/ontzip
  selftest` **34/34**; `make linux` ok; legacy conformance 48/48.
- **Binaries:** `build/ontzip` **10,143,027 B** sha256
  `2ed8494625a3c7559968b8ff71aba5d3a20a78e41a8f8605fb4dbae03b6e2e04`; `build/ontzip-linux`
  **10,252,136 B** static x86-64 ELF sha256
  `4232ddd2a1ebfd2d831707a2de3bd863e6df58983ee4849bcf55e420bf1bd561`. Codec outputs are
  identical to the pre-5G build `2112a80` (`0cbad2c8…`); the only code change is the POD5
  `get-read` ONTR header read_id UUID fix (D20).
- **D20 verification:** on `tests/fixtures/pod5/tiny_readids.pod5` encoded to ONTRZ + `.oidx`,
  `get-read <uuid>` returns the 54 B ONTR record with the requested 16-byte read_id UUID in the
  header and payload byte-identical to `get-record` (which keeps the stored zero UUID).

### Wave 6C verification (2026-12-29)

- **Gates:** `blood lint` 0 findings; `blood check` ok; `blood test --timeout 120`
  **271/271**; `blood build -o build/ontzip` ok; `./build/ontzip selftest` **34/34**;
  `make linux` ok (isolated Wave 6C branch build: `build/ontzip` 10,375,427 B, `build/ontzip-linux`
  10,427,408 B; integrated landing on Wave 6B `a88e33e` (measured on Blood v0.0.25): `build/ontzip` 11,547,859 B sha256
  `712ef227…`, `build/ontzip-linux` 11,660,592 B sha256 `0ef2c2fe…`); legacy conformance
  **49/49** (15 legacy, 34 current; new `vcf4` fixture; `bamz4` and `vcf3` decode-only).
- **Containers:** GIAB 32 MiB VCF4 **20,601,834 B** (payload 20,599,546 B, 35 blocks, target
  <= 20,612,700 B); GIAB 64 MiB 20,593,624 B; Tier 1 32 MiB 10,469,194 B; SUP 32 MiB
  20,639,970 B; SUP 64 MiB 20,531,671 B; decoded SHA-256 `de5edef1…` / `acb72e39…` /
  `787c06c9…` match raw. Baseline VCF3 GIAB container decodes to `de5edef1…` with the new
  binary. Mixed sparse/dense synthetic container (26 blocks) and GIAB 35-block random access
  (`verify`, `index build`, `get-record`, `get-region`) verified.
- **Tests:** `tests/vcf_tests.blood` 17 tests (VCF3 legacy decode, stream dependency/sparse
  reset, 8191/8192 threshold boundary, multi-block persistent CLI 1T/4T round-trip, verify,
  index, get-record, VCF3 magic, cost 48, SV/structured INFO, corruption, helper primitives);
  `tests/legacy_compat_tests.blood` 2/2; full suite 271/271.
- **Docs/experiment:** `experiments/vcf4/RESULTS.md` records batches, feature attribution,
  SUP sparse-block regression/fix, speed/RSS, and rejected experiments.

## 9. Corrections applied to this SPEC

1. ONTR per-read metadata is **54 B** (16 B read_id + 34 B fields + 4 B `n_samples`), not 50 B.
2. ONTZ file header trailing u32 is **CRC32C of the first 12 bytes** (not reserved).
3. Block header trailing u32 is **CRC32C of the first 36 bytes** (not reserved).
4. `FLAG_INDEX = 1` (bit 0 of file flags); block flags bit 0 = record-aligned.
5. CLI typo `ontzib info` → `ontzip info`.
6. zstd --ultra -22 (96,890,094 B) and gzip -9 (111,431,629 B) baselines filled in.
7. Phase 2 targets (< 45 MB / < 5.2 bits/sample signal; < 80 MB FASTQ) are below the measured
   floors on this corpus; final results and floor analysis added.
8. `raw_len <= block_size` is enforced (with a 4 MiB record-alignment extension); `raw_len` DoS
   rejected before allocation. Ultra-long ONTR records raise the file header `block_size` to cover
   the largest record (capped at 64 MiB) and cap block accumulation at `block_size + 4 MiB`.
9. FASTQ non-template headers are supported (`rcnt/scnt == 0` allowed); zero-length FASTQ
   no-newline round-trips; `make linux` succeeds with vendored zstd; red-team findings fixed.
10. FQZ4 (cm) is integrated for FASTQ blocks ≥ 16 MiB on template-header inputs (81,940,062 B
    single-block; 64M 82,311,743 B); this is FQZ4 v1, now historical/decode-only — current
    writer emits FQZ4 v2 (static rANS; 64M 85,626,905 B; single-block 84,033,924 B); FQZ3
    remains the fallback/decode path (84,083,787 B
    single-block; 16M/32M/64M 86,521,250 / 85,690,004 / 85,036,759 B from the pre-FQZ4 build).
11. Specialized baselines added (FLAC -8 59,259,707 B; zstd -19/-22 raw int16 72,118,275 /
    71,042,005 B; BGZF 84,730,503 B signal / 101,482,702 B FASTQ; gzip -9 85,876,641 B signal;
    SPRING 85,078,528 B; CoLoRd 90,024,198 B); BAM/CRAM N/A at the time (no corpus, no BAM
    support) — superseded by items 17, 22 and 36 (`--codec bam` / `--codec bam2`).
12. Perf patch applied to `src/io.blood` + `src/checksum.blood` (channel pipeline, raw-buffer
    pool, inflight caps 1M/2M = 8 initial / 1M = 10, 2M = 8 max, 4M/8M = 3, pure-Blood
    `xxh64_u2`); 8T 2 MiB 2.92 GB/s devnull at 52.6–61.1 MB, 2.64 GB/s pipe at 51.1–60.9 MB.
13. Red-team trap fixes: SFSH rANS freq table validation, SLVL freq sum + metadata validation,
    SDW1 bounds checks, `--codec signal-edge` mode 6; regression tests added (129/129).
14. Final build hashes: `build/ontzip` 1,282,819 B sha256 `2da1d505…` (rebuilt 12:11 UTC);
    `build/ontzip-linux` 3,661,264 B sha256 `494792f8…`.
15. FQZ4 (cm) hardening: 4 HIGH trap classes fixed in `src/fastq/cm_codec.blood` +
    `cm_smix.blood` (header/length bounds before `read_u32_le`; `SMix.new` capacity cap +
    `total <= raw_len` and `n <= raw_len/4 + 1` validation; `read_varint` bounds + shift >= 64
    guard); 6 regression tests in `tests/fastq_cm_tests.blood`; malformed input fails
    `CodecError.Invalid { reason: "fastq cm" }`. `--codec auto` ONTR false positive fixed
    (validates ONTR prefix, falls back to generic DELTA/STORE; regression test in
    `tests/container_tests.blood`).
16. Wave 2 corpora added under `corpora/wave2/` (zymo_gut_200k.fastq.gz, bact_16s_barcode05.fastq,
    demo_tumor.bam, demo_normal.bam, demo.bam, chr20.fna, demo.fasta, plasmid_556.pod5); workspace
    `du -sh ~/ontzip` = 3.2 GB at 00:23 UTC (< 4.8 GB cap; includes other tracks'
    experiments). No decompressed corpus written to disk.
17. Item 11's "BAM/CRAM N/A" is superseded: aligned BAM/CRAM v3.1 baselines measured with
    samtools 1.25 — CRAM v3.1 level 9 is strongest (109,816,467 B tumor, 48,047,252 B normal,
    53,724,957 B demo; 47.1% / 46.6% / 23.2% smaller than the distributed BAMs); BGZF level 9
    saves 4.7–5.0%; default `samtools view -b` is within ±0.01%.
18. SPRING is **not lossless** on `zymo_gut_200k.fastq.gz`: 38,118/200,000 headers corrupted at
    the internal `@` (`hac@v4.2.0` → `hac2v4.2.0`/`hac4v4.2.0`/`hac0v4.2.0`), decoded
    711,755,334 vs 711,760,223 B, SHA-256 `3f8df98b…` vs `4fb5bda6…`; sequence/`+`/quality are
    byte-identical. Root cause SPRING ID compression with variable token counts across UUID hex
    runs. Recorded as FAIL; 16S headers have no internal `@` and SPRING round-trips there (PASS).
    CoLoRd is the strongest lossless baseline on both Wave 2 FASTQ corpora (183,765,606 B zymo =
    4.6275 bits/base; 310,677,652 B 16S = 4.8487 bits/base).
19. Wave 2 zstd -22 (single-thread `--ultra -22 -T1`): 16S 357,919,190 B (5.5860 bits/base),
    plasmid raw int16 608,477,607 B (7.4417 bits/sample), chrom raw int16 288,690,528 B
    (8.1680 bits/sample); FLAC -8 is strongest POD5 signal baseline (553,602,435 B plasmid,
    242,558,776 B chrom; VBZ 553,997,927 / 244,780,185 B).
20. Parquet+zstd (pyarrow 22.0.0) and VCF add-on baselines: see §4 Wave 2 baselines and
    `docs/benchmarks/wave2_baselines.md`; Parquet is a generic columnar container (dictionary/RLE/
    delta + zstd), VCF is a lossy variant summary (differences from reference only), so VCF is
    compared only at its own level (bits/variant), not against lossless raw-read/signal formats.
21. **Correction: pyarrow's default zstd level is 1, not 3** (verified: default == explicit L1 on
    both tables). E2's "Parquet default (L3)" rows are L1: FASTQ 114,635,137 B, BAM 176,376,081 B.
    Explicit L3: FASTQ 108,567,322 B (7.0606 b/base), BAM 156,880,220 B (5.5905 b/base; R4 tuned
    writer 156,851,031 B). L19: FASTQ 94,730,482 B, BAM 130,075,867 B (R4 130,076,336 B).
22. Track C native BAM codec (BAMZ, `--codec bam`, optional `--ref`) landed: `--ref` 107,038,839
    / 47,425,190 / 38,859,980 B on demo_tumor / demo_normal / demo (-2.88% / -1.62% / -27.95% vs
    CRAM v3.1; -2.53% / -1.29% / -27.67% vs CRAM v3.1 L9; 1.80–1.94x vs BGZF), no-ref 114,758,168
    / 51,427,738 / 39,407,476 B. Decoded BAM is uncompressed BAM, not byte-identical BGZF; SAM
    SHA-256 and raw BAM SHA-256 match. Item 17's "ONTZ has no BAM support" is superseded.
23. Track D2 SCM2 (`--codec signal-scm2` / `--signal-mode scm2`) landed: 56,055,846 B = 6.490
    b/s integrated (-0.028% vs SCM1, -6.31% vs VBZ), CLI 64M 56,092,001 B = 6.494 b/s, decode
    217.3 MB/s 1T integrated / 183.6 MB/s streaming; plasmid_subset 116,799,932 B = 6.395 b/s.
24. Track D1 native `.pod5` (`--codec pod5`, auto-detected) landed: plasmid_556 556,222,416 →
    514,970,977 B (6.298 b/s; -7.04% vs VBZ, -6.98% vs FLAC -8); chrom_acc_576 245,311,232 →
    230,234,889 B (6.514 b/s; -5.94% vs VBZ, -5.08% vs FLAC -8); byte-identical SHA-256.
25. Track A2 `--ref` FASTQ (FQZR) landed: demo_tumor 480,143,295 → 117,395,892 B (4.2408 b/b;
    seq 0.3905 b/b), demo_normal 205,247,791 → 51,050,705 B (4.3108 b/b), demo 132,838,968 →
    40,190,961 B (5.3093 b/b), gm24631 246,637,171 → 87,195,811 B (5.6706 b/b).
26. Track B FQZ4 v2 (static rANS, version byte 2; v1 decode kept) landed: gm24631 single-block
    84,033,924 B (5.4650 b/b, -1.23% vs SPRING, +2.55% vs v1, dec 99.0 MB/s = 29x v1, RSS 650 MB);
    zymo single-block 173,646,091 B (4.373 b/b, -5.51% vs CoLoRd, dec 93.3 MB/s); CLI 32M
    86,705,712 / 185,447,570 B (dec 102.1 / 92.2 MB/s, RSS 243 / 161 MB).
27. Track R2 neural signal (experiment, not integrated): signal_subset 55,737,508 B = 6.4532 b/s
    (-0.595% vs SCM1, -6.84% vs VBZ); plasmid 520,958,279 B = 6.3713 b/s (+0.468% vs SCM1
    518,532,129 B). 5.1693 b/s floor is non-causal; causal rate ~6.4 b/s.
28. Track R4 VCF/Parquet comparison: Sniffles2 SV VCF 29,193,537 B BGZF → 14,152,349 B columnar
    v2 (-51.5%); happy small-variant VCF 105,660,000 B BGZF → 42,178,484 B columnar v2 (-60.1%);
    Parquet L19 130,076,336 B on demo_tumor.bam is 18.5% larger than CRAM v3.1 L9 and 21.5%
    larger than ONTZ BAMZ `--ref`. VCF is lossy vs raw reads; compare only at VCF level.
29. Track R5 native VCF codec (`--codec vcf`, CODEC_VCF=6, VCF1/VCFR; historical, superseded by VCF2/VCF3) landed: on
    `corpora/wave2/giab_hg001_happy.vcf.gz` (102,304,634 B BGZF; 1,160,380,574 raw; 5,856,769
    records) **28,733,704 B** = 39.248 bits/variant = 3.560x BGZF (-71.9% vs BGZF, -68.2% vs
    bgzip -l 9, -68.8% vs gzip -9, -56.8% vs zstd -19, -55.3% vs zstd -22, -71.0% vs Parquet L3,
    -56.8% vs Parquet L19); 4T enc 520.3 / dec 580.2 MB/s; E1 conformance 19/19 PASS; payload
    fuzz 1,269/1,269 clean_fail; long-field ≥ 65,536 B bug fixed.
30. Track R5 Parquet mode: generic `.parquet` container is a byte-identical STORE wrapper
    (+816…+1,264 B; zstd -19 on the `.parquet` file is 0.02–0.34% smaller); table mode
    (`ontzip table enc|dec`, PQTZ) on FASTQ gm24631: FQZ4 84,034,209 B archive / 84,033,981 B
    core (-11.3% vs Parquet L19), PQTZ 85,824,761 B (-9.4%); on SAM demo_tumor: BAMZ no-ref
    117,063,668 B archive / 117,063,008 B core (-10.0% vs Parquet L19), BAMZ `--ref`
    109,755,205 B archive / 109,754,545 B core (-15.6% vs Parquet L19; -0.06% vs CRAM v3.1 L9),
    PQTZ 114,114,912 B (-12.3%); E1 table conformance 11/11 PASS on `happy_200k.pqt0`.
31. Track R1 joint run-level archive (experiment, rejected): best separate sum 518,321,786 B
    (native pod5 514,970,977 + FQZ4 3,350,809) vs 10% target 466,489,607 B; empirical
    cross-layer gain ≤ 2.53 MB (0.49%), joint projection 515.79 MB (49.3 MB above target);
    basecalls do not align to pod5 signal at base level (5 UUIDs missing); plasmid_basecalls
    baselines FQZ4 3,350,809 B, SPRING 3,636,224 B, FQZ1 3,658,610 B, zstd -19 4,103,445 B,
    gzip -9 4,542,395 B, CoLoRd segfault (exit 139).
32. Track W3-S1 SCM3 + native pod5 SCM3 landed: `--codec signal-scm3` / `--signal-mode scm3`
    (`src/signal/scm3.blood`; per-block context granularity modes 0=1080, 1=360, 2=240, 3=120,
    4=540, 5=600); `--codec pod5` routes P5SG to SCM3, concatenates all signal rows of a read
    into one ONTR record (164 → 86 signal blocks on plasmid), skips fallback rows from the
    signal stream (stored only in P5FB). Results: plasmid_556 511,722,541 B = 6.2583 b/s
    (-7.63% vs VBZ, -7.56% vs FLAC -8, -0.63% vs SEDG 8M 514,970,977); SCM3 ONTR FIFO 8M
    plasmid 511,419,166 B = 6.2546 b/s; chrom_acc_576 230,175,242 B = 6.5124 b/s 8M /
    229,329,414 B = 6.4885 b/s 64M; signal_subset SCM3 64M 56,092,001 B = 6.4942 b/s (pre-v3
    dec 185 MB/s 1T; Wave 2D1 v3 kernel 345 MB/s 1T / 0.40 s user), 8M 56,307,718 B = 6.5192
    b/s (pre-v3 166 MB/s; v3 256 MB/s 1T / 0.54 s user); <55 MB target not met, >300 MB/s 1T
    target met by Wave 2D1 v3 kernel; MLX 256×256 MLP val 6.4183 b/s (too slow, rejected);
    byte-identical SHA-256.
    Pod5 container semantics changed without bumping P5_VERSION (old containers with fallback
    rows fail cleanly; old containers without fallback rows still decode).
33. Track A1 FQZ5 landed: `--codec fastq-cons` (alias `fqz5`, container CODEC_FASTQ + mode 200,
    payload magic FQZ5; `src/fastq/cons_{codec,hdr,seq,qual}.blood`): 16S 304,824,907 B (4.757
    b/b, -1.88% vs CoLoRd 310,677,572, -12.60% vs SPRING 348,765,696, -24.04% vs zstd -19);
    zymo 168,120,059 B (4.234 b/b, -8.51% vs CoLoRd 183,765,527, -18.97% vs SPRING 207,489,536,
    -21.73% vs zstd -19); 64M slices 16S 20,037,634 vs CoLoRd 21,609,325 (-7.3%), zymo
    15,958,446 vs 17,372,882 (-8.1%); enc/dec 3.9–5.4 MB/s; 15–35% below-CoLoRd target not
    reached (quality is the floor); final binary 3,287,779 B sha256 `79dc1abd…`, blood test
    180/180, selftest 10/10.
34. Track R3 learned FASTQ quality model (experiment `experiments/r3-learned`, not integrated):
    gm24631 77,826,106 B vs FQZ4 81,940,062 (-5.021%; below 78 MB target; -8.5% vs SPRING
    85,078,528); qual 51,465,767 B (3.3470 b/q vs 3.6401), seq 25,872,482 B (1.6826 b/b), model
    392,560 B, hdr 95,263 B; 0.40/0.38 MB/s 1T; MLX/Metal training ~15 min; SHA-256 match.
35. Track W3-P1 performance/SIMD push: BAMZ v1 rANS (`--codec bam`, METHOD_RANS=3 for QUAL/SEQ;
    old range decode kept) dec 1T 222 MB/s real / 227 user, 4T 570 MB/s; enc 52/150 MB/s;
    demo_tumor `--ref` 109,754,801 B (+2.54% vs old range-coded 107,038,839), normal 48,523,856
    (+2.32%), no-ref 52,358,745 (+1.81%); SCM2 v6 kernel dec 1T 209/203 MB/s 64M, 4T 384 MB/s
    8M, bitstream unchanged 56,092,001 B, guard fix `n_reads > raw_len/54`; FQZ4 v2 seq dec 1T
    110.6/109.6 MB/s gm32 (86,705,711 B), 133.8/132.8 MB/s zymo32 (185,447,162 B); BAMZ target
    met, SCM2/FQZ4 targets not met.
36. Track W3-B1 BAMZ v2 (`--codec bam2`, codec id 7; `src/bam/v2.blood`, `src/ffi/bamz2.c` +
    embedded model; experiment package `experiments/bam-v2/`) landed: demo_tumor `--ref`
    96,243,396 B (3.4297 b/b, -12.67% vs CRAM v3.1 110,211,169, -10.09% vs v1 range 107,038,839,
    2.157x vs BGZF); normal 43,297,186 B (3.5678 b/b, -10.18% vs CRAM, -8.70% vs v1); demo
    35,435,672 B (3.9687 b/b, -34.30% vs CRAM, -8.82% vs v1); QUAL 3.0575/3.1941/3.4418 b/q;
    model embedded 565 KB; slow max-compression tier (~1.4 MB/s 4T, ~0.4 MB/s 1T); v1 rANS
    stays fast path; blood test 180/180, selftest 10/10; shared test invalid-codec assertions
    changed from 7 to 8.
37. Track E1 conformance/red-team final: 97 entries / 48 experiments / 15 corpora ALL PASS, 0
    failures, 100% SHA-256; red team 1059 ok / 305 clean_fail / 69 accepted_invalid / 0 traps;
    fuzzers 21,885 mutations 0 findings; run spans builds `03a1caf3…` (45 entries),
    `76d9c192…` (46 entries) and `a3fb584c…` (6 bam2 rows).
38. Wave 2A VCF2 integration (`src/vcf/codec.blood`, `src/vcf/rans.blood`; keeps `VCF1` magic and
    `VCFR` fallback): giab_hg001_happy.vcf.gz **21,191,237 B** at 32 MiB (35 blocks, 28.946
    bits/record, -26.25% vs VCF1 28,733,704 B) and **21,069,424 B** at 64 MiB (18 blocks, -26.67%
    vs VCF1); streaming 4T enc 335 / dec 416 MB/s. Root streaming block splitting cuts at the
    last newline in the filled buffer, so containers are slightly smaller than prototype payload
    sums (21,191,688 B at 32M / 21,070,641 B at 64M). SV VCFs with long REF/ALT/INFO are larger
    than BGZF: `hg002_sup_wf_sv.vcf.gz` 148,698,125 B vs 44,040,868 BGZF (+237.6%);
    `hg002_sv_tier1_v0.6.vcf.gz` 26,641,900 B vs 25,738,211 BGZF (+3.5%); VCF2 is tuned for
    small-variant VCFs.
39. Wave 2A BEDZ integration (`CODEC_BED = 10`, `FORMAT_BED = 8`; `src/bed/{codec,stream,gz}.blood`,
    `src/bed/gz_ffi.c`): 7/7 real BED/BED.gz files beat gzip -9, bgzip -l 9 and zstd -19; GIAB
    BED 166,794,900 → **11,339,610 B** (5 blocks, 14.709x raw, -64.2% vs zstd -19); BED18 pileup
    417,539,127 raw / 55,948,955 BGZF → **10,527,968 B** (13 blocks, 39.660x raw, -72.8% vs zstd
    -19, -81.2% vs original BGZF); 64M 11,337,953 / 10,508,312 B. Default 32 MiB blocks via
    `effective_block_size`; line-aligned blocks; block 0 carries leading header lines; parallel
    encode/decode via `std.tasks.par_map`. gzip/BGZF input is stored decompressed and `dec` emits
    plain BED (logical lossless, not byte-identical `.bed.gz`); plain BED round-trips byte-identically.
40. BEDZ gzip/BGZF inflater is **self-contained** (`src/bed/gz_ffi.c`, RFC 1951/1952, concatenated
    members, CRC32/ISIZE verification, probe/fill two-pass; no zlib headers/libz) instead of the
    prototype's zlib FFI, because the static x86_64-musl cross-build has no zlib headers/libz.
    Same `ontzip_gz_decompress` API; verified against `gzip -dc` SHA-256 on both BED.gz files.
41. Codec bounds widened for BED: `FileCodec = u8 where self <= 10 || self == 255`,
    `BlockCodec = u8 where self <= 10`, `IndexEntry.decode` codec `<= 10`; existing invalid-codec
    tests updated from 8 to 11. `ZstdC` needs propagated through `src/codec.blood`,
    `src/container.blood`, `src/io.blood`; `src/main.blood` provides `ontzip.bed.gz.GzC`; existing
    tests updated with the required `provide`/`needs`.
42. BEDZ root container sizes differ slightly from prototype BEDZ containers because root ONTZ
    framing replaces BEDZ outer framing and block boundaries differ: GIAB 11,339,610 B vs
    prototype 11,339,335 B (payload 11,339,242 B); pileup 10,527,968 B vs 10,527,309 B (payload
    10,527,088 B); 64M 11,337,953 / 10,508,312 B vs prototype 11,337,774 / 10,507,941 B.
43. VCF2 bench timings vary with host load: 1T 83.8–155.4 / 77.2–191.3 MB/s, 4T 122.0–546.9 /
    86.5–595.7 MB/s, RSS 760–1468 MB; streaming 4T is 335 / 416 MB/s at RSS 292 / 225 MB. `bench`
    holds raw + encoded + decoded in memory; use streaming numbers for throughput.
44. `info` `codec_blocks` now includes `bed=$c4`; `--help` includes `bed` and the note "bed:
    gzip/BGZF BED input is stored decompressed; dec emits plain BED (logical lossless)".

Wave 2B corrections and additions:

37. Platform layer integrated into root `src/platform/` (profiles, registry, index/random
    access, info JSON, recovery, verify, interop, CLI commands) with `src/platform/fmt.c`
    atomic rename/unlink FFI; `src/bam/v2.blood` exposes `decode_block_public`; root
    `src/io.blood` dispatches the platform commands and provides `FmtC`/`FsxC`/`Env`.
38. Root `enc` without `--profile` keeps legacy defaults (codec `auto`, signal mode `fast`,
    8 MiB blocks); `--profile` selects the 4×6 plan. `profiles --json` emits 24 rows; BED is
    handled by `resolve` but is not a matrix row.
39. `info` text output now includes `schema`, `format`, `record_index`, `integrity`, and
    per-block `magic`/`ver`/`access`; `info --json` emits `ontzip.info.v1`; `info --deep`
    verifies payloads and computes format stats. POD5 deep `records` = `reads` (P5SG ONTR
    records), `samples` from P5MD; BAM deep `bases` sums `l_seq` at record offset +20 (fixed
    from the Wave 1 prototype's wrong offset).
40. `enc`/`dec`/`table` write file outputs atomically (temp sibling + rename); failed runs
    leave no partial output and preserve existing output. `table` rejects `--threads`, `--ref`,
    and unknown `--mode` values (including `sam`) with exit 2.
41. gzip FASTQ/ONTR inputs are stream-decompressed by `enc`/`bench` (single/multi-member);
    gzip + `--ref` and gzip + `fastq-cons` are rejected with exit 2. `bench` accepts stdin for
    BAM/BAM2/VCF/POD5/gzip FASTQ and reports `--breakdown` for all codecs.
42. Oversized BAM/VCF/BED/FASTQ records fail `enc` cleanly with `CodecError.TooLarge` (exit 1)
    when a block would exceed `block_size + ONTR_EXTENSION_CAP` (4 MiB), leaving no output.
43. `bam2sam` streams file inputs block-by-block (stdin buffered) and matches `samtools view -h
    --no-PG` SHA-256 on raw and ONTZ BAM containers (containers need `--ref`); `pod5-to-ontr
    --stride 4` on `chrom_acc_576.pod5` matches `signal_subset.ontr` SHA-256 `b647f6ca…`.
44. Wave 2B gates: `blood test` 211/211, `selftest` 24/24, `build/ontzip` 4,001,635 B sha256
    `77423ab3…`, `build/ontzip-linux` 4,336,456 B sha256 `6d6aaa31…`; conformance/red-team/fuzz
    suites were not rerun for Wave 2B.

Wave 2C additions (BAMZ v3 + native CRAM v3.1):

45. BAMZ v3 integrated into root `src/ffi/bamz2.c` + `src/ffi/bamz2_model.h` (564,912 B model
    regenerated from `model.bamq`), `src/bam/v2.blood` API unchanged. Root CLI 8 MiB blocks:
    tumor 95,011,691 B (3.3858 b/base, -13.79% vs CRAM v3.1), normal 42,775,170 B (3.5248 b/b,
    -11.27%), demo 31,324,387 B (3.5084 b/b, -41.92%); decoded BAM SHA-256 `a1258890…` /
    `656f95f8…` / `cdb6ed56…`; encode 286 / 191 / 100 s, decode 356 / 188 / 84 s (4T). Payload
    version bumped to 3; registry MagicDef BAMZ codec 7 version 3; legacy v2 blocks decode
    (decode-only) in the current build.
46. Native CRAM v3.1 integrated (`CODEC_CRAM = 11`, `FORMAT_CRAM = 9`, payload magic `CRAM`,
    sequential; `src/cram/`): BAM -> CRAM v3.1 -> ONTZ chunks; external CRAM auto-detect; SAM
    output direct to path; `--ref` required for encode/decode; archive methods 4/6/7 and tok3
    arith fail cleanly. Results: tumor 113,431,211 B (+2.92% vs samtools default), normal
    49,526,174 B (+2.74%), demo 41,417,884 B (-23.21%); SAM SHA-256 matches samtools on all
    three; fixed-Huffman gzip +1.05% / +0.72% / +1.93% vs zlib prototype.
47. Container bounds widened to codec 11 (`FileCodec`/`BlockCodec` <= 11, `IndexEntry` <= 11);
    invalid-codec tests updated from 11 to 12; registry codecs 10; selftest 26/26; blood test
    215/215; `blood check` ok, `blood lint` 0 findings; `build/ontzip` 4,152,835 B sha256
    `26aa1b99…`; `build/ontzip-linux` 4,557,192 B sha256 `0d150b59…` (static x86-64 ELF).
48. CRAM tests/fixtures: `tests/cram_tests.blood` (3 tests) + `tests/fixtures/cram/` (ref.fa,
    sample.bam/sam, default/bzip2/lzma/archive CRAM); BAMZ v3 test added to `tests/bam_tests.blood`
    (model size 564,912, block decode, CLI round-trip, payload version 3).
49. Wave 2D1: POD5 legacy zstd 1.5.0 byte-identity (`third_party/zstd-1.5.0/`, `src/ffi/
    zstd150_{lib,common}.c`, `zstd150_prefix.h`, `zstd160_api.h`; blob-table `reserved` u16
    0=current/1=legacy; `vbz_compress_legacy_into`/`vbz_compress_legacy_le_into`; fixture
    `tests/fixtures/pod5/tiny_legacy.pod5`). HG002 POD5: 449,754,503 B at 8M / 447,939,273 B at
    64M (6.4988 / 6.4725 b/s; -6.30% / -6.68% vs verbatim 480,002,959, -5.93% / -6.31% vs VBZ
    478,084,019, -5.16% / -5.54% vs FLAC -8 474,217,583); decode SHA `cf1ea546…` matches.
50. Wave 2D1: signal speed v3 kernel (`src/ffi/scm_kernel.c` v3.2 mixed-mode kernels + C table
    parser; `src/signal/scm3.blood`/`scm2.blood`; 16-sample NEON VBZ + thread-local ZSTD_CCtx;
    portable scalar fallback for non-aarch64) + 1T POD5 cross-block chunk pooling (up to 16
    P5SG/SCM3 blocks or 256 MB raw; pooled buffers reused across batches). Interleaved A/B/C
    (load ~8–22): plasmid 1T 5.22 s user / 59.99B insns / 18.52B cycles / 1.02 GB RSS vs pre-v3
    6.16 s / 70.96B / 21.43B / 248 MB (1.183× fewer insns, 1.180× faster user) and v3 prototype
    5.36 s / 60.18B / 18.72B / 1.40 GB; signal_subset SCM3/SCM2 64M 1T 0.40 s user = 345 MB/s (4.755B /
    4.757B insns vs 5.061B / 5.056B pre-v3, 1.064× / 1.063× fewer); plasmid 4T 5.91 s user /
    68.16B insns / 316 MB RSS; signal_subset 4T 0.40–0.43 s user. New tests: POD5 legacy
    fixture, SCM3/SCM2 kernel roundtrip, decode_into vs decode_into_blood, decode_batch pooling,
    POD5 SCM3/SCM2 roundtrip. Gates: `blood check` ok, `blood lint` 0 findings, `blood test`
    220/220, `selftest` 26/26, `make linux` ok (5,248,696 B static x86-64 ELF, sha256
    `df8cb277…`; unstripped binary contains `vbz_compress_legacy_le_into`,
    `vbz_zstd150_compress`, `scm3_decode_group8_state_v3_c`, `scm3_decode_group8_state_v3s_c`);
    `build/ontzip` 5,513,763 B sha256 `ec496533…`. Conformance/red-team/fuzz not rerun for
    Wave 2D1.

Wave 2D2 additions (FQZ6 neural-quality FASTQ codec):

51. FQZ6 integrated into root (`--codec fastq-nn`, alias `fqz6`, `CODEC_FASTQ_NN = 12`,
    `FORMAT_FASTQ = 2`, payload magic `FQZ6`, sequential; `src/fastq/nn_codec.blood`,
    `src/ffi/fqz6_qual.c` + `model.h`/`featstate.h`/`rc.h`/`fqz6_model.h`). Whole-file archive:
    magic `FQZ6`, version 1, varints `raw_len`, `n_reads`, `total_bases`, `hdr_len`, `seq_len`,
    `qual_len`, `model_len`, FQZ5 tokenized header section, FQZ5 raw SMix sequence section,
    learned int8 embedding-MLP quality section (65536-total range coder, alphabet-general K
    symbols, T balanced read groups with independent streams, T = clamped `--threads` 1..4
    stored in the archive), and model section `[u32 raw_len LE][zstd -19 frame]`. Default model
    `models/gm_h320c.bin` embedded in C (`src/ffi/fqz6_model.h`, 467,533 B raw); `--model`
    overrides with `models/zymo_h320.bin` or `models/16s_h320.bin`. Model container switched
    from xz to zstd -19 (no liblzma in the FQZ6 path): gm 400,358 B vs xz 392,640 (+7,718),
    zymo 393,619 vs 386,320 (+7,299), 16s 385,269 vs 376,412 (+8,857).
52. Container mapping A: ONTZ file header codec 12; blocks are `CODEC_STORE` chunks of the
    archive (chunk size = `block_size`, default 8 MiB), flags 0, `raw_len = comp_len = chunk
    len`, `raw_crc32c = comp_crc32c = CRC32C(chunk)`, `raw_xxh64 = XXH64(chunk)`, footer index;
    decode concatenates chunks into the archive and decodes the FASTQ. Whole-file in memory;
    peak RSS gm 1,316,765,696 B enc / 915,554,304 B dec, zymo 3,927,719,936 / 2,299,199,488 B,
    16S 5,226,430,464 / 1,154,023,424 B. Results: gm **77,691,641 B** (10 blocks, 5.0526 b/b,
    3.175x; -5.09% vs FQZ5 81,856,090, -8.68% vs SPRING 85,078,528, -21.41% vs zstd -19,
    -30.28% vs gzip -9; enc 207.66 s / 1.188 MB/s, dec 183.30 s / 1.346 MB/s; SHA-256
    `417e1b94…` match; verify 10/10, info --deep 3,886 records / 123,012,560 bases); zymo
    **158,086,592 B** (19 blocks, 3.9808 b/b, 4.502x; -5.97% vs FQZ5 168,120,059, -13.97% vs
    CoLoRd 183,765,606, -23.81% vs SPRING 207,489,536, -26.40% vs zstd -19, -42.18% vs gzip -9;
    enc 586.97 s / 1.213 MB/s, dec 634.37 s / 1.122 MB/s; SHA-256 `4fb5bda6…` match); 16S
    **290,276,587 B** (35 blocks, 4.5303 b/b, 3.580x; -4.77% vs FQZ5 304,824,907, -6.57% vs
    CoLoRd 310,677,652, -16.77% vs SPRING 348,765,696, -27.67% vs zstd -19, -42.31% vs gzip -9;
    enc 1521.03 s / 0.683 MB/s, dec 1257.08 s / 0.827 MB/s; SHA-256 `d8ea3349…` match).
    Integrated containers vs prototype archives (xz model): gm +8,406 B, zymo +8,563 B, 16S
    +11,145 B (zstd model delta + ONTZ framing 48 + 64 × blocks bytes).
53. FQZ6 limits/validation: 4-line FASTQ with UUID header (`@<uuid36> key=value ...`), plus
    line exactly `+`, non-empty sequences, `raw_len <= 0xFFFFFFFF`, `total_bases <= 0xFFFFFFFF`,
    quality bytes inside the model alphabet (gm 34..121 plus 123; zymo/16s 34..83); gzip input
    rejected (pipe `gzip -dc`); `--ref` and `--index` rejected; sequential-only
    (`build_record_index` rejects codec 12 with `Unsupported`, `Reader.read_range` rejects with
    `Invalid`); `verify` verifies STORE chunks then decodes the archive (`raw_bytes` = decoded
    FASTQ length); `info --deep` decodes the archive for FASTQ `records`/`bases`, reports
    `format.payload_magic=FQZ6`, and `codec_counts.fastq_nn` counts block codec 12 (mapping A
    blocks are STORE, so `store=N`, `fastq_nn=0`). The FQZ6 FFI ops extend the existing
    `ontzip.bam.zstd.ZstdC` service rather than adding a new service to every `needs`/`provide`
    list.
54. Tests: new `tests/fastq_nn_tests.blood` (6 tests: round-trip + container layout + parallel
    decode, model override, alphabet mismatch, malformed FASTQ, corruption/truncation, platform
    info/verify/index/range rejection, CLI option validation); registry codec count updated
    10 → 11; invalid-codec tests updated 12 → 13; selftest 29/29.
55. Wave 2D2 gates: `blood check` ok; `blood lint` 0 findings; `blood test` 227/227;
    `blood build -o build/ontzip` ok; `./build/ontzip selftest` 29/29; `make linux` ok (static
    x86-64 ELF). `build/ontzip` 6,059,219 B sha256
    `e99414f396182cca67670ec522fd453493cc162b4f3cdc90129ddad74b4f7086`; `build/ontzip-linux`
    5,783,864 B sha256 `2af981764aab4236e958738d1b37c92a3b4d751d2851b9350c29e22f31f15357`.
    Conformance/red-team/fuzz suites were not rerun for Wave 2D2.

Wave 2F additions (FAST5 + SLOW5/BLOW5 codecs):

56. FAST5 integrated into root (`--codec fast5`/`fast5-sf`, `CODEC_FAST5 = 8`,
    `FORMAT_FAST5 = 10`, payload magics `F5Z2`/`F5Z3`, sequential;
    `src/fast5/{fast5_v2,block,codec,stream}.blood` + `src/ffi/{fast5_v2.c,h5scan.c,
    h5scan_fast5_adapter.c,sf_block_impl.c,vbz_wrap145.c,vbz_wrap148.c,zstd145_lib.c,
    zstd148_lib.c}` + vendored zstd 1.4.5/1.4.8). Mapping A: ONTZ blocks are STORE chunks of
    the inner F5Z2/F5Z3 stream (default 8 MiB), flags 0, `raw_len == comp_len`, CRC32C + XXH64
    per chunk, footer index. Results: `ssm1.fast5` 265,252 -> 55,685 B (inner 55,573 B);
    `single_fast5_v0.6.fast5` 31,379 -> 11,025 B; `PAF27096_pass_d9de0dac_0.fast5`
    149,411,680 -> F5Z2 93,610,396 B (inner 93,609,580 B, 12 blocks) / F5Z3 92,945,118 B
    (inner 92,944,302 B, 12 blocks); all SHA-256 verified.
57. SLOW5/BLOW5 integrated into root (`--codec slow5`/`slow5-sf`/`blow5`/`blow5-sf`,
    `CODEC_SLOW5 = 9`, `FORMAT_SLOW5 = 11`, payload magics `B5Z2`/`B5Z3`, sequential;
    `src/slow5/{slow5_v2,codec,stream}.blood` + `src/ffi/{slow5_v2.c,sf_block_impl.c,
    vbz_wrap145.c,vbz_wrap148.c,zstd145_lib.c,zstd148_lib.c}` + vendored zlib 1.2.12 with
    `Z_PREFIX`). Results: `test1.slow5` 20,281,193 -> 4,048,238 B (inner 4,048,126 B);
    `test1.blow5` 6,202,664 -> 4,048,872 B (inner 4,048,760 B); `example3.blow5` 706,116 ->
    657,742 B (inner 657,630 B); `paf_zstd_svb.blow5` 97,491,274 -> B5Z2 92,604,020 B (inner
    92,603,204 B, 12 blocks) / B5Z3 91,909,804 B (inner 91,909,052 B, 11 blocks);
    `uhr_rna004_20k.blow5` 719,411,836 -> B5Z2 655,761,223 B (inner 655,756,119 B, 79 blocks) /
    B5Z3 644,904,128 B (inner 644,899,152 B, 77 blocks); all SHA-256 verified.
58. Container/CLI wiring: `CODEC_FAST5 = 8`, `CODEC_SLOW5 = 9`, `FAST5_MODE_SF = 201`,
    `SLOW5_MODE_SF = 202`, `FORMAT_FAST5 = 10`, `FORMAT_SLOW5 = 11`; registry codec defs and
    magic defs `F5Z2`/`F5Z3`/`B5Z2`/`B5Z3`; profiles labels; info format/payload/access;
    index rejects record index and range access for codecs 8/9 (superseded by Wave 4B item 79);
    `--index`/`--ref`/`--signal-mode` rejected in Wave 2F; `--verify` verifies STORE chunks then inner decode; `bench`
    checks single-thread/multi-thread container byte-identity and round-trip; `--codec auto`
    detects FAST5 and SLOW5/BLOW5.
59. Tests: new `tests/fast5_slow5_tests.blood` (3 tests) + `tests/fixtures/fast5/` and
    `tests/fixtures/slow5/`; registry codec count updated 11 -> 13 in
    `tests/platform_tests.blood` and `tests/cram_tests.blood`; selftest adds FAST5/SLOW5
    mappings and a SLOW5 round-trip (33/33).
60. Wave 2F gates: `blood check` ok; `blood lint` 0 findings; `blood test` 234/234;
    `blood build -o build/ontzip` ok; `./build/ontzip selftest` 33/33; `make linux` ok;
    `build/ontzip` 7,807,443 B sha256
    `61b68d5efff4f4efe022debe30c84375cc6da25db7ef2e9905be986e0e6185a0`; `build/ontzip-linux`
    7,712,376 B static x86-64 ELF sha256
    `3da33594dee2524d4fb1cb1db98afa943b5dfe9a1a0cb9c71494974b68f435ff` (runtime on x86-64 Linux
    unverified locally). Conformance/red-team/fuzz suites were not rerun for Wave 2F.

Wave 2G1 additions (VCF3 + CRAM v2 + BEDZ v2):

61. VCF3 integrated into root (`src/vcf/{codec,rans,stream}.blood`; codec ID 6, payload magic
    `VCF3` version 1, `VCFR` fallback; registry format_version 3, magic `VCF3` v1 replaces
    `VCF1`). VCF3 keeps the VCF2 rANS core and adds named zstd-19/raw side streams, long
    REF/ALT (>64 B), INFO strategies (derived END/SVLEN, ANN split, RNAMES 122-bit UUID
    packing, ClusterIDs/ExactMatchIDs/REFWIDENED, generic `i:<KEY>`), ID prefix/number/suffix
    coding, and 32 MiB-tuned contexts. `src/vcf/rans.blood` cost vector 48 with `col`/`col_cost`
    per-column tracking; `src/vcf/stream.blood` cuts blocks at the first newline at or after
    `block_size`. Results: GIAB 32M 21,031,080 B payload / 21,033,368 B container (35 blocks,
    28.7272 bits/record; -79.440% vs BGZF, -0.745% vs VCF2, -68.367% vs zstd -19); GIAB 64M
    20,899,323 B payload / 20,900,523 B container (18 blocks); Tier1 10,472,235 B payload /
    10,472,603 B container (5 blocks; -59.311% vs BGZF, -60.691% vs VCF2); SUP 20,640,695 B
    payload / 20,641,831 B container (17 blocks; -53.130% vs BGZF, -86.118% vs VCF2); all
    SHA-256 match. Legacy VCF1/VCF2 payloads decode (decode-only); VCF3 is current. 14 tests in
    `tests/vcf_tests.blood`.
62. CRAM v2 integrated into root (`src/cram/{cram_native,cram_codecs,cram_md5,cram_gzip}.c`,
    `cram_codecs.h` adds `content_id` to the block-compress signature; `src/cram/stream.blood`
    uses level 6, `cram.blood` exposes level parameter). Adds dynamic-Huffman DEFLATE, MD/NM/RG
    omission and regeneration, feature-encoding fixes, rANS variant pruning, branchless decode,
    buffered reference load, unrolled MD5, slicing-by-8 CRC32, fast SAM formatting. Results
    (level 6, 8 MiB blocks): tumor 109,228,327 B stream / 109,229,271 B container (14 blocks,
    3.8924 b/base; -0.892% vs samtools default 110,211,085 B, -3.704% vs CRAM v3 113,430,267 B);
    normal 47,817,698 / 47,818,130 B (6 blocks; -0.805% / -3.449%); demo 39,451,337 / 39,451,705
    B (5 blocks; -26.856% / -4.747%). Writer->htslib SHAs `6dfe71de…` / `7c707cf8…` /
    `557f9e54…`; htslib->reader SAM SHAs `dc516cf2…` / `fb520c2a…` / `7261aa72…`; quickcheck ok
    all. Level 9 optional via native API (`encode_handle`/`cram_encode_handle`); codec-level
    tumor L9 109,136,964 B (3.8892 b/base); fixture L9 round-trip test added. 4 tests in
    `tests/cram_tests.blood`; `tests/fixtures/cram/sample.sam` updated to the v2 writer tag order
    (MD before NM).
63. BEDZ v2 integrated into root (`src/bed/codec.blood`; codec ID 10, payload `BEDZ` version 2,
    registry format_version 2). Adds rich models (BED3 START context, end-derived DNA START,
    186,624-ctx DNA, DNA_ALT paired alt column, order-2 DICT, derived D_SUB2/D_SUB3/D_PCT, gap
    mode selection, `RICH_MIN_LINES = 100,000` per block). Results (32 MiB blocks; BEDZ container
    / root ONTZ container): GIAB 10,745,551 / 10,745,826 B (5 blocks; -66.090% vs zstd -19,
    -73.814% vs gzip -9, -5.236% vs v1); pileup 7,133,924 / 7,134,583 B (13 blocks; -81.561% vs
    zstd -19, -86.764% vs gzip -9, -32.234% vs v1); draft 1,213,935 / 1,214,018 B; trf 963,064 /
    963,147 B; calls 962 / 1,045 B; v4.2.1 1,214,448 / 1,214,531 B; sv_tier1 119,525 / 119,608 B.
    All 7 files SHA-256 match and beat gzip -9, bgzip -l 9, and zstd -19. Root ONTZ adds 83 B
    for 1 block, 275 B for 5 blocks, 659 B for 13 blocks (83 + 48*(nblocks-1)). Legacy BEDZ v1
    archives decode (decode-only); BEDZ v2 is current. 20 tests in `tests/bed_tests.blood`.
64. Registry/compat updates: `src/platform/registry.blood` VCF payload magics `["VCF3","VCFR","VCF1"]`,
    format_version 3, MagicDef `VCF3` version 1 (current) and `VCF1` version 1 (legacy-decode);
    BEDZ format_version 2, MagicDef version 2 (current) and version 1 (legacy-decode);
    descriptions updated. `src/io.blood` selftest checks BEDZ compat 2 and
    VCF3 magic/compat; `tests/platform_tests.blood` updated for BEDZ compat 2, VCF3 magic, and
    format_version checks.
65. Tests: `tests/vcf_tests.blood` 14 tests (VCF3 magic, cost 48, SV/structured INFO,
    multi-block/stats, corruption, helper primitives); `tests/bed_tests.blood` 20 tests (added
    arithmetic derived rules, rich models/DNA alt/dict 100k-line test, gap mode/container
    version); `tests/cram_tests.blood` 4 tests (added level 9 optional round-trip);
    `tests/platform_tests.blood` updated; full suite 242/242, selftest 33/33.
66. Wave 2G1 gates: `blood check` ok; `blood lint` 0 findings; `blood test` 242/242; `blood
    build -o build/ontzip` ok; `./build/ontzip selftest` 33/33; `make linux` ok. Final binaries:
    `build/ontzip` 7,940,083 B sha256
    `224c34eedaa66b8c8fdd426cd6085654098dff06150b68d2baf02ddf859091d2`; `build/ontzip-linux`
    7,823,096 B static x86-64 ELF sha256
    `6962d878e1f2d3f3f257e95ac8cceb1dc738b09efb6c34788d8cd7187a30c412` (runtime on x86-64 Linux
    unverified locally).
67. Wave 2G1 corpus verification (root CLI): VCF3 GIAB 32M 21,033,368 B container (payload
    21,031,080 B, 35 blocks, SHA `de5edef1…`), 64M 20,900,523 B container (payload 20,899,323 B,
    18 blocks, same SHA); Tier1 10,472,603 B container (payload 10,472,235 B, 5 blocks, SHA
    `acb72e39…`); SUP 20,641,831 B container (payload 20,640,695 B, 17 blocks, SHA `787c06c9…`);
    streaming GIAB enc 2.73 s / dec 4.24 s, Tier1 enc 7.35 s / dec 0.48 s, SUP enc 5.08 s / dec
    1.30 s; bench GIAB 4T enc 443.7 / dec 559.5 MB/s, 1T 163.8 / 175.0 MB/s, RSS 1,426.7 MB.
    CRAM v2 tumor 109,229,271 B container (stream 109,228,327 B, 14 blocks), normal 47,818,130 B
    (stream 47,817,698 B, 6 blocks), demo 39,451,705 B (stream 39,451,337 B, 5 blocks); bench
    tumor enc 38.4 / dec 464.8 MB/s, RSS 906.8 MB. BEDZ v2 all 7 files SHA-256 match; GIAB
    10,745,826 B ONTZ (BEDZ container 10,745,551 B, 5 blocks), pileup 7,134,583 B ONTZ
    (container 7,133,924 B, 13 blocks), draft 1,214,018 B, trf 963,147 B, calls 1,045 B, v4.2.1
    1,214,531 B, sv_tier1 119,608 B; bench GIAB 4T enc 193.0 / dec 259.4 MB/s, RSS 412.1 MB;
    pileup 4T enc 454.5 / dec 719.1 MB/s, RSS 1,051.3 MB. Conformance/red-team/fuzz suites were
    not rerun for Wave 2G1.

Wave 2G2 additions (platform v2 + ONTC corpus layer):

68. Platform v2 integrated into root (`src/platform/{index,cli,info,api,interop,recovery,bench_stream}.blood`,
    `src/table/stream.blood`, `src/fastq/cons_smix.blood`, `src/checksum.blood`,
    `src/pod5/{pod5,container}.blood`, `src/ffi/pod5_reader.{c,h}`, `src/io.blood`).
    `.oidx` v2 (96 B header, 32 B block entries, chrom table, block region summaries,
    delta-varint directory, region section, 24 B read-id table, checkpoint table + zstd SMix
    snapshots, 20 B footer; flags `READ_IDS=1`, `DIR_ZSTD=2`, `REGION=4`, `REGION_ZSTD=8`,
    `CKPTS=16`, `REGION_COARSE=32`; v1 sidecars remain readable). `index build --index
    full|coarse|none` defaults to `auto` = full for BAM, coarse for VCF; `get-region` scans
    candidate blocks via summaries and parses BAM/VCF records; `get-record` uses directory
    offsets; `get-read` uses the POD5 read-id table parsed from the P5MD skeleton Arrow reads
    table `read_id` column (mapping applied only when `n_reads == n_records`); `get-block
    --index` restores the nearest FQZ5 checkpoint and replays; `bench-random --index` samples
    regions. `SMix.snapshot`/`restore` (SMX1) added to `src/fastq/cons_smix.blood`.
    Measured: BAM `.oidx` v2 sidecar 46,159 B for a 39,582,837 B container (flags 14, 6,632
    records, 195 chroms, 1,743 ms); VCF full sidecar 13,049,538 B for a 21,191,237 B container
    (flags 14, 5,856,769 records, 22 chroms, 12,101 ms; 61.6% of container, so coarse is the
    default); POD5 sidecar 28,308 B for a 232,393,550 B container (flags 3, 966 read ids,
    2,067 ms); FQZ5 `--checkpoints 3` sidecar 48,573,880 B for a 5,090,889 B container (flags
    18, 2 checkpoints at block_seq 3 and 6, 6,894 ms, 9.54x container; `get-block 6` 6,866 ms
    without sidecar vs 1,095 ms with sidecar; `bench-random --samples 8` 58.2 s -> 43.6 s).
69. Streaming platform paths: `recover`/`bench-recovery` stream in 8 MiB chunks (all 10
    corruption/truncation variants verified; `truncate_footer`/`corrupt_payload` rebuilt_ok;
    FQZ5 corrupt-block recovery loses sequential state and marks later blocks corrupt; FQZ5
    bench-recovery ~79 s); `bam2sam` streams file and stdin inputs (raw/BGZF and ONTZ; stdin
    SHA-256 matches samtools; direct RSS 49 MB raw / 861 MB ONTZ with ref); `bench` streams
    (`cmd_bench_stream`; RSS 4.1x lower on signal 174.5 MB vs 722 MB, 6.8x lower on FASTQ
    201.5 MB vs 1,429 MB, ~9-11% slower; BAM 1.12 GB RSS due to ref + decode buffers; BED and
    CRAM bench remain in-memory; PQT0 bench routes to table regardless of requested codec).
    Root `enc --codec auto` routes PQT0 to streaming table PQTZ (`format=pqt0`, `codec=table`,
    `signal_mode=table`, `block_size=0`); `dec` detects PQTZ; explicit `--codec store`/`delta`
    keeps generic ONTZ. `happy_200k.pqt0`: 46,308,634 B -> 2,679,418 B (11 blocks, 17.283x,
    5.20 s enc, 184.6 MB RSS; output SHA-256 `da11898d…`; decode 0.54 s / 68 MB, SHA-256
    `e4960af6…` matches original) vs generic delta 46,309,263 B (0.06 s, 54.6 MB RSS): 17.3x
    smaller but ~80x slower encode and higher RSS. Parquet (`PAR1`) stays generic (no Blood
    reader). Streaming table: 46,308,634 -> 2,679,418 B, 4.99 s, 188.7 MB RSS; decode 0.50 s,
    67.2 MB RSS; stdin/stdout verified; temp spool cleaned.
70. ONTC corpus layer integrated into root (`src/corpus/{ffi,util,recipe,archive,extract,cli}.blood`,
    `src/ffi/corpus_ffi.c`, `package.blood` `corpus_*` symbols + c_source, `src/io.blood`
    `corpus` dispatch, `src/main.blood` provides `ontzip.corpus.ffi.CorpusC`). Commands:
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
    block tables, member `needed_contigs` list. Recipes: gzip (level 6/9/1 recompress-match),
    BGZF (vendored libdeflate 1.27 levels 6/7 + zlib 6/9; unmatched blocks stored as exceptions), FASTA (per-contig sequence-only
    content + header/width/trailing recipe). Refs: FASTA members with contig name/length/hash/
    offset/byte-length; BAM/BAM2/CRAM extraction materializes only `needed_contigs` parsed from
    the BAM header that exist in the reference (header contigs absent from the reference are skipped); `corpus ref` extracts full ref. Extraction verifies SHA-256 of original and
    logical content and sizes; temp files in `/tmp/ontc_<pid>_<idx>_*` are removed. `corpus
    range` supports raw, BGZF-recipe, and FASTA-recipe members (chunk-level random access;
    FASTA range accounts for per-contig sequence offsets) and rejects ONTZ and gzip-recipe
    members with `Unsupported`. Tests: `tests/corpus_tests.blood` 9 tests (SHA-256, chunker
    dedup, raw dedup/range, gzip recipe, BGZF recipe/range, FASTA recipe dedup/range, ONTZ
    FASTQ roundtrip + range rejection, ONTZ POD5 roundtrip, ONTZ BAM with ref + BGZF recipe);
    `tests/platform_v2_tests.blood` 5 tests (index BAM/VCF/POD5, FQZ5 checkpoints + streaming
    recovery, streaming bam2sam stdin, PQT0 routing + streaming table, streaming bench);
    `tests/fast5_slow5_tests.blood` adds a regression test that FASTQ headers with tabs are
    not misdetected as SLOW5. Full suite 257/257. Two root bugs exposed by the representative
    corpus were fixed: `looks_like_slow5` misdetected FASTQ headers containing tabs as SLOW5
    (`plasmid_basecalls.fastq`), and BAM header contigs absent from the reference are skipped
    during ref materialization (`demo.bam`/`demo_normal.bam` headers list 195 GRCh38 contigs
    while `demo.fasta` has 3 and `chr20.fna` has 1).
71. Representative ONTC corpus archive (16 members, 3 refs; manifest modes/codecs: refs
    chr20.fna/demo.fasta/tb_nc000962.3.fasta; demo.bam bam2 + BGZF recipe ref demo.fasta;
    demo_normal.bam bam2 + BGZF recipe ref chr20.fna; demo_tumor.bam bam + BGZF recipe ref
    chr20.fna; giab_hg001_happy.vcf.gz vcf + recipe; hg002_sup_wf_sv.vcf.gz and
    hg002_sv_tier1_v0.6.vcf.gz auto recipe + zstd; chrom_acc_pba15156_pileup_A0.bed.gz bed +
    recipe; zymo_gut_200k.fastq.gz fastq-cons + recipe; plasmid_basecalls.fastq fastq-cons;
    plasmid_556.pod5 pod5; uhr_rna004_20k.blow5 slow5; fast5_pass_far58230_5533.fast5 fast5;
    demo_tumor.v31.cram raw). Results: Representative ONTC archive (16 members, 3 refs; manifest modes/codecs as above): **1,774,225,934 B** vs raw **2,600,545,666 B** (-31.77%), tar+zstd -19 -T4 **2,342,583,675 B** (-24.26%; 372.65 s real / 636.98 s user, max RSS 777,158,656 B), per-file ONTZ content-level baseline **2,005,926,535 B** (-11.55%; saved 231,700,601 B), per-file byte-exact ONTZ baseline **2,436,673,752 B** (-27.19%; saved 662,447,818 B). The content-level baseline sums ONTZ member content sizes (demo.bam 31,230,633; demo_normal 42,465,081; demo_tumor 109,754,801; giab 21,033,368; pileup 7,134,583; zymo 168,120,059; plasmid_basecalls 3,658,610; plasmid_556 511,722,541; uhr BLOW5 655,761,223; fast5 6,459,859), DELTA refs (57,210,047 + 207,368,884 + 4,032,718), STORE SV VCFs (44,041,300 + 25,738,515), and STORE CRAM (110,194,313); the byte-exact baseline uses STORE for compressed files and ONTZ for uncompressed plasmid/POD5/BLOW5/FAST5. Encode: 1,416.14 s real / 2,405.92 s user / 8.08 s sys, max RSS 3,037,347,840 B (peak footprint 3,158,690,864 B). 229,049 chunks; unique 2,577,878,875 B; referenced 2,672,427,395 B; dedup_saved 94,548,520 B. Blocks: 307 (196 raw = 1,645,010,419 B; 111 zstd = 932,868,456 -> 122,867,417 B); metadata raw 8,919,209 B / comp 6,348,002 B (0.36% of archive). BGZF recipe blocks: demo.bam 2,561 (libdeflate 2,559, exceptions 2), demo_normal 3,194 (3,192, 2), demo_tumor 7,603 (7,601, 2), giab 17,805 (17,805, 0), sup 9,705 (9,705, 0), tier1 2,372 (zlib 2,372, 0), pileup 6,401 (zlib 6,401, 0); zymo gzip recipe 1 block; 3 FASTA recipes. Verification: `corpus verify` OK all 16 members (SHA-256 match; 1,443.25 s real / 2,126.22 s user, max RSS 3,482,058,752 B; peak footprint 3,446,967,368 B); original files' `shasum -a 256` matched archive metadata 16/16. Range extraction matched `dd` slices for chr20.fna, demo.fasta, sup VCF.gz, and CRAM; ONTZ range rejected. demo_tumor uses bam v1 (109,754,801 B) rather than bam2 v4 (93,540,363 B measured earlier) to keep encode time; bam2 would save ~16.2 MB but adds ~22 min encode. BAM header contigs absent from the reference are skipped during ref materialization (demo.bam/demo_normal headers list 195 GRCh38 contigs while demo.fasta has 3 and chr20.fna has 1).
72. Wave 2G2 gates: `blood check` ok; `blood lint` 0 findings; `blood test` 257/257;
    `blood build -o build/ontzip` ok; `./build/ontzip selftest` 33/33; `make linux` ok.
    Final binaries: `build/ontzip` 8,389,027 B (sha256 `c0854b8fce30e8bf3d1f59c5169c348776c9c5808da1e80b677682794c84c05d`); `build/ontzip-linux` 8,324,464 B static x86-64 ELF (sha256 `9ae4a9bffe0c4ad5feee35944ca3b07776937c1a97e16a031af2e28c08713ef1`).
73. Wave 2G2 honest losses/limitations: VCF full `.oidx` v2 sidecar is 61.6% of container
    (13.05 MB vs 21.19 MB) so coarse is default; FQZ5 checkpoints are 9.5x container (48.6 MB
    vs 5.09 MB) for ~6-7x late-block speedup and are opt-in; PQT0 table routing is 17.3x
    smaller but ~80x slower encode and higher RSS (184.6 MB vs 54.6 MB); streaming bench BAM
    RSS remains ~1.12 GB and BED/CRAM bench remain in-memory; Parquet has no Blood reader;
    BGZF recipes use vendored libdeflate 1.27 (levels 6/7) + zlib (6/9); blocks matching
    neither are stored as exceptions (with zlib only, demo.bam's recipe was 69,941,305 B,
    nearly all blocks exceptions, so libdeflate is vendored); ONTZ and gzip-recipe members reject `corpus range`; per-file ONTZ containers
    are opaque chunked content (no re-encoding inside a container; BAMZ v4 model bytes remain
    inside compressed blocks and are not externalized); CRAM members are raw chunks because
    root CRAM v2 decodes to SAM, not byte-exact BAM/CRAM; `corpus create` reads each original
    file into memory for recipe detection (peak RSS scales with the largest member); ONTC
    metadata can be large for millions of chunks.

Wave 2G3 additions (FQZ9 fastq-nn codec):

74. FQZ9 integrated into root (`--codec fastq-nn`, alias `fqz9`, `CODEC_FASTQ_NN = 12`,
    `FORMAT_FASTQ = 2`, payload magic `FQZ9`, archive version 1, sequential; registry
    format_version 2, MagicDef `FQZ9` version 1; `src/fastq/nn_codec.blood`,
    `src/ffi/fqz9_qual.c` + `model.h`/`featstate.h`/`rc.h`/`fqz9_model.h`). Whole-file archive:
    magic `FQZ9`, version 1, varints `raw_len`, `n_reads`, `total_bases`, `hdr_len`, `seq_len`,
    `qual_len`, `model_len`, FQZ5 tokenized header section, FQZ5 raw SMix sequence section,
    learned int8 embedding-MLP quality section (160 causal features, dim2n embeddings D=560
    fast2 / D=578 fast2x2, 6-bit per-table embedding quantization, 64-bit range coder with
    20-bit frequency totals, alphabet-general K symbols, T balanced read groups with
    independent streams, T = clamped `--threads` 1..4 stored in the archive), and model
    section `[u32 raw_len LE][zstd -19 frame]`. Default model
    `models/gm_fast2_dim2n_h192_all.bin` embedded in C (`src/ffi/fqz9_model.h`, 503,093 B raw);
    `--model` overrides with `models/zymo_fast2_dim2n_h192_all.bin` (487,298 B) or
    `models/16s_fast2x2_h192_all.bin` (486,782 B); FQZ8 fast2 models (same FQ8M format) remain
    loadable. Old FQZ6 models `gm_h320c.bin`/`zymo_h320.bin`/`16s_h320.bin` removed. Model
    container kept zstd -19 (no liblzma in the FQZ9 path): gm 342,289 B vs xz 338,412 (+3,877),
    zymo 327,147 vs 324,768 (+2,379), 16s 325,421 vs 320,372 (+5,049). FQZ6 archives decode
    (decode-only; embedded model, no external model file needed); legacy VCF1/VCF2, BEDZ v1, and
    BAMZ v2/v3/v4/v5 payloads also decode (decode-only). See `docs/COMPATIBILITY.md`.
75. Container mapping A unchanged: ONTZ file header codec 12; blocks are `CODEC_STORE` chunks
    of the archive (chunk size = `block_size`, default 8 MiB), flags 0, `raw_len = comp_len =
    chunk len`, `raw_crc32c = comp_crc32c = CRC32C(chunk)`, `raw_xxh64 = XXH64(chunk)`, footer
    index; decode concatenates chunks into the archive and decodes the FASTQ. Whole-file in
    memory; peak RSS gm 1.29 GB (1,292,320,768 B) enc / 0.91 GB (914,046,976 B) dec, zymo 3.93 GB (3,925,458,944 B) /
    2.34 GB (2,339,258,368 B), 16S 4.42 GB (4,420,730,880 B) / 3.13 GB (3,130,064,896 B). Results: gm **77,103,847 B**
    container (archive 77,103,159 B, 10 blocks, 5.0144 b/b, 3.199x; -5.81% vs FQZ5 81,856,090,
    -9.37% vs SPRING 85,078,528, -22.00% vs zstd -19, -30.81% vs gzip -9; enc 256.6 s /
    0.961 MB/s, dec 230.3 s / 1.071 MB/s; SHA-256 `417e1b94…`
    match; verify 10/10, info --deep 3,886 records / 123,012,560 bases); zymo **155,630,021 B**
    (archive 155,628,757 B, 19 blocks, 3.9190 b/b, 4.573x; -7.43% vs FQZ5 168,120,059, -15.31%
    vs CoLoRd 183,765,606, -24.99% vs SPRING 207,489,536, -27.55% vs zstd -19, -43.08% vs
    gzip -9; enc 545.6 s / 1.305 MB/s, dec 505.8 s /
    1.407 MB/s; SHA-256 `4fb5bda6…` match; verify 19/19); 16S **287,299,511 B**
    (archive 287,297,223 B, 35 blocks, 4.4838 b/b, 3.617x; -5.75% vs FQZ5 304,824,907, -7.52%
    vs CoLoRd 310,677,652, -17.62% vs SPRING 348,765,696, -28.41% vs zstd -19, -42.90% vs
    gzip -9; enc 1049.3 s / 0.990 MB/s, dec 934.2 s /
    1.112 MB/s; SHA-256 `d8ea3349…` match; verify 35/35). Handoff xz-model archives
    were 77,099,282 / 155,626,378 / 287,292,174 B; the zstd model container adds 3,877 / 2,379
    / 5,049 B.
76. FQZ9 C port details: `fqz9_qual.c` drops the experiment's xz helpers and liblzma include,
    adds `fqz9_default_model_len`/`fqz9_default_model_copy`; `model.h` adds `model_free` and
    bounds checks (D/H/Hpad <= 4096, nfeat <= 192, fidx < 160, embedding bytes <= 64 MiB,
    gmean lengths <= 65536, xbuf end <= Dpad) so malformed embedded models fail cleanly, and
    scalar `dot4_*` fallbacks in the non-NEON branch so the static x86-64 Linux build compiles
    (the experiment header only defined them under `__ARM_NEON`).
    `src/bam/zstd.blood` FFI declarations renamed `fqz6_*` -> `fqz9_*` (still extending
    `ontzip.bam.zstd.ZstdC`); `package.blood` c_sources/FFI symbols updated. `nn_codec.blood`
    uses `qcap = total_bases * 2 + 65536 * T` for the T streams.
77. FQZ9 limits/validation unchanged: 4-line FASTQ with UUID header (`@<uuid36> key=value ...`),
    plus line exactly `+`, non-empty sequences, `raw_len <= 0xFFFFFFFF`, `total_bases <=
    0xFFFFFFFF`, quality bytes inside the model alphabet (gm 34..121 plus 123; zymo/16s 34..83);
    gzip input rejected (pipe `gzip -dc`); `--ref` and `--index` rejected; sequential-only
    (`build_record_index` rejects codec 12 with `Unsupported`, `Reader.read_range` rejects with
    `Invalid`) — superseded by Wave 4B item 79; `verify` verifies STORE chunks then decodes the archive (`raw_bytes` = decoded
    FASTQ length); `info --deep` decodes the archive for FASTQ `records`/`bases`, reports
    `format.payload_magic=FQZ9`, and `codec_counts.fastq_nn` counts block codec 12 (mapping A
    blocks are STORE, so `store=N`, `fastq_nn=0`). FQZ8 fast2 model sanity passed; mismatched
    model (16S model on gm sample) fails cleanly with `quality byte outside model alphabet`
    and no output file (root CLI exit 1; standalone FQZ9 experiment CLI exit 3).
78. Tests/gates: `tests/fastq_nn_tests.blood` updated for `FQZ9` magic, new model filenames,
    and `fqz9` alias; `src/io.blood` selftest magic check updated to `FQZ9`. Full suite
    **257/257**, selftest **33/33**; `blood check` ok; `blood lint` 0 findings; `blood build -o
    build/ontzip` ok; `make linux` ok. Final binaries: `build/ontzip` 8,488,147 B (sha256
    `4014baefe001cd482ebdb832e030818fcf2dd0884c85017a17c9015d73602bd2`); `build/ontzip-linux`
    8,427,592 B static x86-64 ELF (sha256
    `b4ae1f3c7b9920ee41abac3ae10253afbe3ff4430433da6bdab8b77eec4812bd`). Conformance/red-team/fuzz
    suites were not rerun for Wave 2G3.

Wave 4B additions (random access for FQZ9, FAST5, SLOW5/BLOW5):

79. Wave 4B supersedes Wave 2G3 item 77 and Wave 2F items 56–58 for random access: FQZ9
    (`fastq-nn`, codec 12) gains opt-in v2 chunked archives via `--random-access`,
    `--chunk-bases N` (1024..1073741824), or `--index` (implies v2); default FQZ9 encode stays
    v1 for Wave 2H1b conformance compatibility. `--index` is accepted for codecs 8/9/12;
    `--random-access` is accepted for `fastq-nn`/`fast5`/`slow5` (no-op for FAST5/SLOW5) and
    rejected for other codecs; `--chunk-bases` is valid only with `fastq-nn`. Registry marks
    codecs 8/9/12 `random_access="record"`, MagicDef `FQZ9` version 2, and
    `F5Z2`/`F5Z3`/`B5Z2`/`B5Z3` `record`; `info` reports `access=record` for codecs 8/9/12 and
    `magic=FQZ9 ver=2 access=record` for FQZ9 blocks; `get-region` fails cleanly with
    `region index not available` for codecs 8/9/12.
80. FQZ9 v2 archive: magic `FQZ9`, version 2, varints `raw_len`, `n_reads`, `total_bases`,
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
81. FAST5/SLOW5 inner formats are unchanged; `.oidx` sidecars (`dir_mode=full`, flags=3) store
    per-read directories and inner block tables. FAST5 `src/ffi/fast5_v2.h` +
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
    reads/301 chunks, get-record 0/50/99 152,920/32,908/37,650 B byte-exact), PAF
    93,610,396 B (sidecar 123,955 B, 4,000 reads/5 inner blocks, index 648 ms, get-record
    0/1/1234/3999 345/105/324/101 ms, lengths match h5py dims×2; byte-exact vs h5py not
    possible because the VBZ plugin is missing, full decode SHA-256 matches); SLOW5
    `ssm1.slow5` 54,548 B (sidecar 281 B, 3 records, get-record 255,782 B ×3 byte-exact),
    `test1.slow5` 4,048,238 B (sidecar 3,029 B, 100 records, get-record 0/50/99
    305,937/65,912/75,397 B byte-exact), `paf_zstd_svb.blow5` 92,604,020 B (sidecar 117,729 B,
    4,000 records/5 inner blocks, index 11 ms, get-record 0/1/1234/3999 321/320/323/102 ms
    byte-exact). `uhr_rna004_20k.blow5` was not tested.
82. Tests/gates: `tests/fastq_nn_tests.blood` adds v2 random access (80 reads, `--random-access
    --chunk-bases 1024 --block-size 1024`, archive version 2, index build, get-record 37,
    get-read UUID, get-range 1000/500, verify, v1 fallback index/get-record, `--index` implies
    v2 + sidecar) and option validation; `tests/fast5_slow5_tests.blood` updates
    access/random_access_class and adds FAST5/SLOW5 `--index`/get-record/get-read checks vs
    `chunk_raw`/first data line and a BLOW5 random-access test on
    `exp_1_lossless_zstd_svb_v0.2.0.blow5`. Full suite **260/260**, selftest **33/33**;
    `blood check` ok; `blood lint` 0 findings; `blood build -o build/ontzip` ok; `make linux`
    ok. Final binaries: `build/ontzip` 8,638,483 B sha256
    `79c0de87633d1fba0fd434b477156ed739523959c149fecbad76b4b3f7f1814c`; `build/ontzip-linux`
    8,593,320 B static x86-64 ELF sha256
    `b756228921d603604030831dfd3fe975002757aa62002f69f32e96560a20d7cc`. Conformance/red-team/fuzz
    suites were not rerun for Wave 4B. Caveats: FQZ9 v2 full gm +1.455% vs v1 at 1M-base
    chunks; SF-selected random-access path (F5Z3/B5Z3 with model) unverified on a real
    SF-selected container (`ssm1`/`multi` SF did not select SF, `model_len=0`; PAF SF not
    tested); `get-range` on FAST5/SLOW5 full-decodes; `get-region` unavailable; measurements
    under concurrent host load.

Wave 4A additions (compatibility policy + legacy decode, 2026-12-28):

83. Compatibility audit and policy: `docs/COMPATIBILITY.md` records every ONTZ v1 payload
    magic/version shipped in root history (first commit, current writer vs decode-only,
    fixture, notes), the never-shipped red-team names (`SCM4`, `BAM3`, `VCF2` magic, `PQT1`,
    `F5Z1`, `SLW5`, `BLW5`, `CRM1`, `BED1`), and the long-term rules: frozen container v1
    framing, append-only codec IDs/magics, monotonic payload versions, current-only writers,
    retained decode-only legacy paths, and a golden fixture for every shipped magic/version.
    `src/platform/registry.blood` now registers codec 13 (`signal-sf`, SF v3) and legacy
    decode-only entries for `FQZ6`, `VCF1` (VCF1/VCF2 payloads), `BEDZ` v1, `BAMZ` v2/v3,
    `FQZ4` v1, `FQZ2`, `SKAL`, `SF01` v1, and `SFMD` v2; `compat()` returns `legacy` for those
    and `ok` for current formats.
84. Decode-only legacy paths: FQZ6 (`src/ffi/fqz6_legacy/`, `src/fastq/nn_codec.blood`),
    VCF1/VCF2 (`src/vcf/legacy_v1.blood`, `src/vcf/legacy_v2.blood`, `src/vcf/codec.blood`),
    BEDZ v1 (`src/bed/legacy_v1.blood`, `src/bed/codec.blood`), and BAMZ v2/v3/v4/v5
    (`src/ffi/bamz2_legacy_v2/`, `src/ffi/bamz2_legacy_v3/`, `src/bam/v2.blood`) are retained
    decode-only. The current encoder never emits them and there are no legacy encode aliases.
    SF v2 payloads (`SF01` v1, `SFMD` v2) are decoded by the SF v3 decoder and marked
    `legacy-decode` in the registry; `P5SG` v1 remains a current writer fallback. FQZ6 archives
    embed their model; the old external FQZ6 model files were not restored and are not needed.
    BAMZ v2/v3/v4/v5 containers encoded with `--ref` require the same reference on decode.
    `src/platform/info.blood` reports archive magic/version for FQZ6/FQZ9 and legacy payload
    versions for VCF1/VCF2, BEDZ v1, and BAMZ v2/v3/v4/v5.
85. Golden fixtures and conformance: `tests/fixtures/legacy/` contains 48 fixtures (13 legacy
    decode-only, 35 current) with container/raw SHA-256 values in `manifest.json`.
    `tools/legacy_conformance.py` checks container/raw hashes, byte-exact decode at 1T and 4T
    (with `--ref` where required), `info` payload magic/version (or SF metadata), `verify`, and
    registry status, and writes `docs/conformance/legacy_fixtures.json` and
    `docs/conformance/legacy_fixtures.md`. `tests/legacy_compat_tests.blood` performs the same
    checks through `ontzip.platform.api.decode_file` and `registry.compat()`. Shared
    `docs/conformance/results.json` and `leaderboard.md` were not modified (Wave 2H1b owns
    them).
86. Current-format round-trips unchanged: CLI encode/decode SHA-256 matches for FQZ1, FQZ4 v2,
    FQZ5, FQZ9 v1/v2, FQZR, VCF3, BEDZ v2, BAMZ v4, native POD5, FAST5, SLOW5, SF v3 (ONTR
    SF01 v2 and POD5 P5MD v2 + SFMD v3 + SFEB v1 + P5SG v2/v1), and CRAM v3 (SAM matches
    `tests/fixtures/cram/sample.sam`); full gm FQZ9 v1 container 77,103,847 B decodes to raw
    SHA-256 `417e1b94…` (encode 105.8 s / 2.33 MB/s, decode 115.3 s / 2.14 MB/s in Wave 4A;
    Wave 2H2b re-run under concurrent load measured 301.10 s enc / 235.26 s dec, same
    bytes/SHA); selftest 34/34 and full suite 263/263 pass.
87. Gates: `blood check` ok; `blood lint` 0 findings; `blood test` 263/263; `blood build -o
    build/ontzip` ok; `./build/ontzip selftest` 34/34; `make linux` ok; legacy conformance
    48/48. Final binaries: `build/ontzip` 10,143,027 B sha256
    `0cbad2c8451dec32a0b24aaf1b1baa7daa7b72c86b462f60bb5174495915ceab`; `build/ontzip-linux`
    10,252,136 B static x86-64 ELF sha256
    `616a7034b334130934943ccc740132dd01884974cc3a532c79e44c092baaaa7d` (runtime on x86-64
    Linux unverified locally). Binary growth vs Wave 4C baseline (8,705,283 B) is +1,437,744 B
    (1,129,824 B legacy BAMZ v2/v3 models + ~308 KB code/data).

Final-build / Wave 2H2b corrections (2026-12-28):

88. Final build `2112a80`: `build/ontzip` 10,143,027 B sha256
    `0cbad2c8451dec32a0b24aaf1b1baa7daa7b72c86b462f60bb5174495915ceab`; `build/ontzip-linux`
    10,252,136 B sha256 `616a7034b334130934943ccc740132dd01884974cc3a532c79e44c092baaaa7d`;
    `blood check` ok, `blood lint` 0 findings, `blood test` 263/263, `selftest` 34/34, legacy
    conformance 48/48. Previous Wave 4C build was 8,705,283 B `43009e5c…`; previous Wave 2G3
    build was 8,488,147 B `4014baef…`.
89. **SCM1 CLI discrepancy:** `--codec signal-scm` and `--signal-mode scm` are aliases for the
    max mode (`SEDG` for blocks < 24 MiB, `SCM3` for blocks >= 24 MiB), not an explicit SCM1
    encoder. SCM1 remains decodable and is emitted only by the library `encode_scm_into` path
    (tests); the CLI never emits SCM1. Verified on build `2112a80` (unchanged on Wave 5G):
    `--codec signal --block-size 64M`, `--codec signal-scm --block-size 64M`, and `--codec
    signal-scm3 --block-size 64M` all produce 56,092,001 B with payload magics `SCM3=2`
    (container sha256 `f41372f4…`).
90. **BAMZ v4 root vs handoff size:** the root 8 MiB tumor container is 93,540,363 B vs the
    32 MB-block handoff reference 93,539,649 B, i.e. **+714 B larger**, not 102 B smaller as
    stated in the Wave 2E report. The global AUX section is identical; the non-AUX per-block
    streams compress slightly differently across 12 vs 4 blocks.
91. **FQZ4 v1 vs v2 and Phase 2 FASTQ target:** FQZ4 v1 (cm) single-block 81,940,062 B is
    historical and decode-only; the current CLI emits FQZ4 v2 for blocks >= 16 MiB (64M
    85,626,905 B on gm24631). FQZ10 (`--codec fastq-nn`, FQZ9 magic/version; Wave 6A) is the
    current best FASTQ codec at 76,417,107 B = 4.9697 b/b on gm24631 (FQZ9 77,103,847 B
    historical), which **meets the Phase 2 < 80 MB target** (76.42 MB < 80 MB); the earlier
    statement that the FASTQ target was not reached is superseded.
92. **ONTC archive size variance:** the 16-member representative archive has identical members,
    chunks, blocks, unique bytes and dedup across builds, but compressed block/metadata bytes
    differ: PLATFORM §16 1,774,225,934 B; Wave 4C 1,774,307,106 B `c1a6a390…`; Wave 2H1
    1,774,404,688 B `2e0e5fa7…`; final build `2112a80` 1,774,225,934 B `c9351e11…` (same size as
    the original PLATFORM §16 archive).
    The differences are zstd/metadata encoding/build differences, not content differences.
93. **Profile `max`/`archive` BAM codec:** `profiles.resolve` selects codec 7 (`bam2`) at 32 MiB
    for BAM max/archive; the current writer emits BAMZ v6 (payload version 6), not BAMZ v3/v4/v5 as
    the Wave 2B profile table stated. Profile `max` ONTR uses explicit SCM2 64 MiB (same bytes
    as SCM3 64M, faster decode); `--codec signal` / `--signal-mode max` dispatches SEDG/SCM3.
94. **Final-build provenance:** the Wave 2H2b provenance table in `docs/BENCHMARKS.md` lists
    every benchmark re-run on the pre-5G final build `2112a80` with container bytes/SHA-256,
    decoded SHA-256, timings and RSS; historical rows from earlier builds remain in the wave
    sections and are labeled with their build hashes. Timings measured under concurrent Wave
    2H2a load are pessimistic. Wave 5G (on `b2feaf3`) keeps identical codec outputs; its
    binaries are `build/ontzip` 10,143,027 B sha256 `2ed84946…` and `build/ontzip-linux`
    10,252,136 B sha256 `4232ddd2…`. Wave 5C (on `ab54e3c`) keeps identical codec outputs; its
    binaries are `build/ontzip` 10,193,027 B sha256 `e5fe311d…` and `build/ontzip-linux`
    10,269,600 B sha256 `77c358b8…`. Wave 5D (on `1a8fdfd`, rebased onto `3ee22d5`) keeps
    identical codec outputs and speeds up SF v3; its binaries are `build/ontzip` 10,193,075 B
    sha256 `28c8f950…` and `build/ontzip-linux` 10,269,584 B sha256 `0f5b6b06…`. Wave 5B (on
    `6a2cf23`, rebased onto Wave 5C/5D/5F/5G/H2a) keeps identical codec outputs and speeds up
    BAMZ v4; its binaries are `build/ontzip` 10,209,715 B sha256 `dedfa4da…` and
    `build/ontzip-linux` 10,284,304 B sha256 `d7f5c97c…`.
95. **F5Z3/B5Z3 SF-selected FAST5/SLOW5 sizes:** the Wave 2F/2H1 numbers (PAF FAST5 F5Z3
    92,945,118 B, PAF BLOW5 B5Z3 91,909,804 B, uhr BLOW5 B5Z3 644,904,128 B) were measured
    before Wave 2G4 SF v3. On build `2112a80` (unchanged on Wave 5G), PAF FAST5 F5Z3 is 92,943,292 B
    (`4b7e5d64…`, -1,826 B), PAF BLOW5 B5Z3 is 91,908,126 B (`8d9ee0ce…`, -1,678 B), and
    uhr BLOW5 B5Z3 is 644,903,446 B (`9b350fc2…`, -682 B); decoded SHA-256 values are unchanged
    (`06bc10ba…` / `10e12464…` / `bce9ba28…`). F5Z2/B5Z2 default outputs are unchanged
    (93,610,396 B `01f92b28…` / 92,604,020 B `517d0f12…` / uhr 655,761,223 B `7c58537a…`).
96. **Wave 5G audit reconciliation (2026-12-29):** POD5 `get-read` now patches the requested
    16-byte read_id UUID into the returned ONTR record header (previously all-zero; payload was
    already byte-exact; `get-record` still returns the stored zero UUID). Documentation fixes:
    SAM Parquet table 109,755,205 B `--ref` / 117,063,668 B no-ref (-0.06% vs CRAM v3.1 L9,
    -10.0% vs Parquet L19), FASTQ table 84,034,209 B archive / 84,033,981 B core (+7 B),
    F5Z3/B5Z3 final-build values 92,943,292 / 91,908,126 / 644,903,446 B, percentage fixes
    (-0.74%, -1.49%, -26.3%), SCM1/FQZ4 v1 historical labeling, SPEC §3 budget 24 GB / keep
    ≤ 23 GB (actual 6.0 GB), and historical build labels. New binaries: `build/ontzip`
    10,143,027 B sha256 `2ed84946…`; `build/ontzip-linux` 10,252,136 B sha256 `4232ddd2…`.
97. **Wave 5 H2c final verification (2026-12-29, main `718cb91`):** all gates and result suites
    were re-run on the final build `dedfa4da…` (`build/ontzip` 10,209,715 B; `build/ontzip-linux`
    10,284,304 B `d7f5c97c…`): `blood check` ok, `blood lint` 0 findings, `blood test` 268/268,
    `selftest` 34/34; conformance 64 experiments / 125 entries / 25 corpora, 0 failures,
    0 probe failures, 14 skipped, every entry on `dedfa4da…` (no old-build rows); red-team/fuzz
    0 serious (corrupt 15 codecs / 27,445 cases with 34 non-serious bam2 accepted_invalid; fuzz
    20 targets / 1,768 cases; stream 21/21; cross_version 47/47; platform 31/31; audit 39
    probes, 38 ok / 1 info / 0 defects); legacy conformance 48/48 (13 legacy, 35 current);
    Wave 5A audit items D2–D25 verified fixed on `718cb91` / `dedfa4da…`.

98. **Wave 6E ONTC corpus frontier (2026-12-29):** manifest optional columns 6–11 (`model`,
    `sf_lr` x1e5, `sf_decay` x1e5, `sf_bias_mode`, `sf_ad_lr_w` x1e9, `sf_ad_group_mode`;
    `-` defaults model="" / 0/0/0/0/-1) and `best` auto-routing (BAM->bam2+recipe,
    VCF->vcf+recipe, BED->bed+recipe, FASTA->auto recipe, POD5->signal-sf if model else
    pod5, SLOW5/BLOW5->blow5-sf if model else slow5, FAST5->fast5-sf if model else fast5,
    FASTQ incl. gzip->fastq-nn if model else fastq-cons, ONTR->signal-scm3, CRAM->raw,
    gzip/BGZF->auto, else raw; explicit codec overrides selected codec while keeping
    detected mode); codec aliases `fast5-sf`, `slow5-sf`/`blow5-sf`, `signal-sf`/`sf`;
    in-memory `fastq-nn` corpus path (gzip inflated in memory, no temp decompressed file);
    `signal-sf` corpus path passes SF tuning flags. ONTC stays v1; old archives remain
    readable (Wave 5C `e5fe311d…` archive `/tmp/w6e/old.ontc` 5,547 B verified 3/3 and
    extracted SHA-matched 3/3 by the new binary). Final 16-member archive **1,724,511,114 B**
    (`678a5f92d1c112c92dbf413b6c1e4b93854e781f1072e4703391f79f445951fb`), **-49,714,820 B
    (-2.802%)** vs baseline 1,774,225,934 B (`c9351e11…`), **14,230,301 B under the
    1,738,741,415 B (-2.0%) target**; vs raw 2,600,545,666 B -33.687%, tar+zstd -19
    2,342,583,675 B -26.384%, content baseline 2,005,926,535 B -14.029%, byte-exact
    baseline 2,436,673,752 B -29.227%. 224,681 chunks, 302 blocks (190 raw = 1,595,397,463 B;
    112 zstd = 933,683,126 -> 122,834,795 B), unique 2,529,080,589 B, referenced
    2,623,629,109 B, dedup 94,548,520 B; metadata raw 8,761,857 B / comp 6,278,760 B
    (0.364%). Create 2473.34 s real / 4146.23 s user / 20.91 s sys, RSS 4,546,494,464 B
    (peak footprint 4,753,806,376 B), 12 threads under shared load; verify 2835.17 s real / 10693.68 s user / 49.29 s sys, max RSS 2,144,059,392 B (peak footprint 2,237,843,952 B), host load 62.93/47.82/44.96 -> 21.15/32.13/59.95; OK 16/16 SHA-256.
    Per-member `corpus extract` SHA-256 matched originals 16/16 (`experiments/ontc-v2/results/extract_sha256.tsv`). Wins: BAMZ v4 tumor -16,214,438 B (demo/normal already bam2; demo 31,230,633, normal
    42,465,081, tumor 93,540,363), FQZ9 zymo 155,630,021 (-12,490,038), B5Z3 uhr 644,903,446 (-10,857,777),
    SF fast64 plasmid 502,486,508 (-9,236,033). Rejected: VCF3 on SV VCFs (sup 20,641,831,
    tier1 10,472,603 vs auto stored 46,219,767; preserves `corpus range`), cross-member
    delta (0 shared keys/positions/lines), CRAM v2 on CRAM input (decode-only to SAM;
    root CRAM v2 tumor 109,229,271 vs BAMZ v4 93,540,363), xz/zstd/bzip2 DNA refs
    (standalone zstd sum 76,546,925 vs FASTA recipe+dedup stored estimate 58,003,843),
    SF v3 384x3 plasmid 498,773,529 vs fast64 502,486,508 (3,712,979 B smaller but ~10x
    user CPU; fast64 used), compact ONTC v2 metadata simulation (zstd -19 3,740,470 compact12
    / 3,525,559 compact12+varint vs 6,278,760; not integrated).
    Previous-vs-new/routing comparison (same 16 members, 12T): old code+old manifest
    1,774,226,261 B `0991bec8…` (documented baseline 1,774,225,934 B `c9351e11…`, +327 B
    metadata variance); old code+new manifest verbatim 1,841,008,597 B `faf9442e…` (old
    best picks BAMZ v1 + auto zymo store); old code+routing-only manifest (BAMZ v4 tumor)
    1,758,065,884 B `ff368f95…` (-16,160,377 B routing gain); new code+new manifest
    1,724,511,114 B `678a5f92…` (-33,554,770 B code-change gain; -49,715,147 B / -2.802% vs
    measured old, -49,714,820 B vs documented baseline). Old verify OK 16/16 1115.84 s real /
    3230.14 s user / RSS 1,484,488,704 B; new verify first run 2835.17 s real / 10693.68 s
    user / RSS 2,144,059,392 B under load 63->21; new create repeat at load 3.7->6.1
    1348.88 s real / 3732.28 s user / RSS 4,041,867,264 B, byte-identical `678a5f92…`.
    Standalone Wave 6E gates: `blood check` ok,
    `blood lint` 0 findings, `blood test --timeout 120` **269/269**, `blood build -o
    build/ontzip` ok, `./build/ontzip selftest` **34/34**, `make linux` ok; final binaries
    `build/ontzip` 10,226,259 B sha256 `8f0cdb1a617d1045958ec8e821df653678ce865bc2a59a518237746e440d7421`; `build/ontzip-linux` 10,297,872 B static x86-64 ELF sha256 `e66515652efb1d8b261cbe8ce5bba3e74fc909e915d6baf6f8a3984fd64ef80c` (runtime on x86-64 Linux unverified locally).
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
99. **Wave 7A ONTC joint FASTQ+BAM recipe (2026-12-30, main `ca259e0`, Blood v0.0.26):** new
    module `src/corpus/fastq_bam.blood` implements the `BFQ1` v1 recipe (magic `BFQ1`,
    version 1; flags bit 0 = implicit BAM-derived order; filter_mask u16 default `0x900`;
    ref_member u32; n_records u32; fastq_raw_len u64; optional explicit order array; four
    exception lists hdr/seq/plus/qual; extras). `src/corpus/archive.blood` adds
    `KIND_RECIPE_BAM_FASTQ = 6`, the `bam-fastq`/`fastq-from-bam` manifest mode (column 3
    `ref_name` names an earlier `ontz` BAM member; `kind_name(6) = "bam-fastq"`);
    `src/corpus/recipe.blood` adds `RECIPE_BAM_FASTQ = 4`; `src/corpus/extract.blood` adds
    `extract_bam_fastq` (decode referenced ONTZ BAM member with materialized ref, verify
    decoded raw BAM SHA-256/size against `logical_sha256`/`logical_size`, reconstruct FASTQ
    matching `samtools fastq -T '*'` semantics, verify reconstructed FASTQ SHA-256/size
    against `sha256`/`raw_size`, emit) and dispatches `RECIPE_BAM_FASTQ`;
    `src/platform/interop.blood` exports `push_aux_value`; `src/corpus/cli.blood` usage
    lists the mode; `FmtC` need added to corpus functions/tests; `ReconState` `@derive(Copy)`.
    ONTC stays v1; kind 6 / recipe 4 are append-only; no ONTZ payload magic changed. Tests:
    `tests/corpus_tests.blood` 12 tests (kept S3 `"corpus bam-fastq joint recipe roundtrip
    and exceptions"`: 44 B implicit recipe + explicit order/header/SEQ/plus/QUAL exceptions +
    extra record; added `"corpus bam-fastq rejects malformed recipes and bad references"`:
    bad magic, truncated recipe, wrong raw length, wrong record count, non-ONTZ reference,
    forward reference, missing column 3).
    Independent verification (base `ca259e0` + change): `samtools fastq -T '*'` FASTQ
    480,143,295 B sha256 `516dd4e9…` (13,525 records, 221,451,311 bases); joint compact
    archive (`--threads 4 --min-chunk 1048576 --max-chunk 8388608 --mask-bits 20`)
    **107,161,847 B** sha256 `aded78c0…` (byte-identical to S3 prototype), members
    chr20.fna content 64,444,167 B; demo_tumor.bam ontz+recipe bam2 content 92,390,658 B;
    tumor.fastq kind=6 recipe=4 content=0 chunks=0 recipe=44 B; 84 chunks, 16 blocks,
    blocks_comp 107,123,562 B, meta_raw 95,853 / meta_comp 38,189 B; create 246.44 s real /
    634.24 s user / 2.00 s sys, RSS 2,225,635,328 B. Extracted SHAs: BAM `3d11695b…`
    (207,601,904 B; 1047.44 s real / 2643.54 s user, RSS 832,929,792 B), FASTQ `516dd4e9…`
    (480,143,295 B; 1046.64 s real / 2642.67 s user, RSS 1,651,605,504 B), chr20
    `0ff3eab7…` (65,518,244 B), decoded raw BAM `a1258890…` (382,070,490 B; 1044.75 s,
    RSS 817,938,432 B); `corpus ref`/`range` chr20 verified (`0ff3eab7…`,
    `59fc5d2b…`); range on bam-fastq rejected (`range extraction not supported for this
    recipe`). Baselines re-measured: BAMZ v5 `--codec bam2 --ref chr20.fna --threads 4`
    92,390,658 B sha256 `8cdbe9d2…` (12 blocks, payload_bytes 92,389,842; 198.28 s /
    605.23 s user, RSS 1,518,698,496 B); xz -9e -T4 127,607,952 B sha256 `587ed5a4…`
    (198.68 s / 376.88 s user, RSS 2,546,139,136 B; `xz -dc` SHA `516dd4e9…`); ontzip
    FQZ5/cons 24M 164,320,263 B (`36cdd3dc…`); FQZ10 fails cleanly (`CodecError.Invalid {
    reason: fastq-nn header }`). Strongest pair 219,998,610 B -> joint **48.71%** (saving
    **51.29%**); FQZ5/cons pair 256,710,921 B -> 41.74% (saving 58.26%); FASTQ member adds
    105 B (S3 bamref 107,161,742 B). 714 B BAMZ v5 discrepancy explained: Wave 6B
    92,389,944 B is the C driver B4 container (102 B framing + 92,389,842 B payloads);
    CLI ONTZ container is 816 B framing + same payloads = 92,390,658 B (816 - 102 = 714).
    Old-reader behavior (pre-change `build/ontzip-base` 11,482,232 B sha256 `41e595da…`):
    `corpus info` exit 0 (`kind=? recipe=4`), `corpus list` exit 0, `corpus extract
    tumor.fastq` exit 1 `corpus: unsupported: unknown outer recipe` (0-byte output created),
    `corpus range` exit 1 `range extraction not supported for this recipe`, `corpus verify
    --threads 4` exit 1 (`OK chr20.fna`, `OK demo_tumor.bam`, `FAIL tumor.fastq: unknown
    outer recipe`, `verify: FAIL (1 of 3 members)`; 1050.91 s, RSS 844,578,816 B); no crash,
    existing members extractable. Gates: baseline `ca259e0` 272/272; post-change `blood
    check` ok, `blood lint` 0 findings, `blood test --timeout 120` **274/274**, `blood
    build -o build/ontzip` -> 11,515,395 B sha256
    `1378263de00283cb75114c6390e33a2e6be68d2e27f89ccf34cdaa9b61d8f251`, `selftest` **34/34**,
    `make linux` -> `build/ontzip-linux` 11,572,696 B sha256
    `019cbbab3e05395d48b6ff1a123cd13790ae339fbf5daa3e1d5b33c9d9d5cb6a`, legacy conformance
    **49/49** (15 legacy, 34 current). Full evidence: `experiments/ontc-joint/RESULTS.md`;
    details: `docs/PLATFORM.md` §23, `docs/COMPATIBILITY.md` ONTC section,
    `docs/BENCHMARKS.md` Wave 7A, `docs/EXPERIMENTS.md` Wave 7A.
100. **Wave 7C ONTC cross-member CRAM recipe (2026-12-30, main `13f6794`, Blood v0.0.26):**
    integrates the Wave 7B prototype `CRR1` recipe with independent verification and resolves
    the Wave 7A ID collision (Wave 7A uses kind 6 / recipe 4 for `BFQ1`; CRAM recipe is
    append-only **kind 7** `KIND_RECIPE_CRAM` / **recipe 5** `RECIPE_CRAM`, `kind_name(7) =
    "cram-recipe"`). Vendored htscodecs 1.6.7 rANS subset in `third_party/htscodecs/` (20
    files incl. `LICENSE.md`; commit `b9fc194f772e45bb0a1f44b08cbf8697a1384bae`); `package.blood`
    adds FFI symbols `cram_recipe_extract_file`/`cram_recipe_rebuild_file`, libdeflate
    `gzip_compress.c`/`crc32.c`/`x86/cpu_features.c`, 6 htscodecs C sources, and
    `third_party/htscodecs` include dir; `src/cram/cram_native.c` adds the extract/rebuild C
    functions and `src/cram/cram.blood` their wrappers; `src/corpus/archive.blood` adds
    `CramRecipeHit` + `try_cram_recipe` + `best`-mode CRAM hook; `src/corpus/extract.blood` adds
    `extract_cram_recipe` + dispatch (`FmtC` need added); `src/corpus/recipe.blood` adds
    `RECIPE_CRAM = 5`. ONTC stays v1; ONTZ payload magics unchanged. Tests:
    `tests/corpus_tests.blood` 14 tests (2 new: `"corpus cram recipe roundtrip and
    verification"`, `"corpus cram recipe fallback and malformed recipe rejection"` covering
    direct C API round-trip, bad magic/truncated recipe/non-CRAM input, mutated-reference
    fallback, truncated-CRAM fallback, CRAM-before-BAM fallback). Independent verification:
    full 16-member archive **1,610,350,362 B** sha256
    `0591251f3e9d0b089cab539715b674613eb9bc3eed16a6cc5cd07431c99d8292` vs ONTC v2
    1,724,511,114 B (`678a5f92…`) = **-114,160,752 B (-6.620%)**; recipe-attributable
    **-110,500,616 B (-6.408%)** = CRAM raw chunks -110,193,369 B + metadata delta -307,247 B
    (recipe +465,311 B, chunk table -342,528 B, chunk ids -42,816 B, block table -336 B,
    needed_contigs +7 B; meta comp 6,278,760 → 5,971,513 B); base-codec container gains
    -3,574,988 B and block residual -85,148 B (decomposition of measured delta). Member 15
    `kind=7 recipe=5 content=0 chunks=0 recipe_bytes=465311` referencing member 5
    `demo_tumor.bam`; recipe 465,311 B raw = 0.422% of the 110,193,369 B CRAM (43,863 B zstd
    -19); 213,977 chunks / 288 blocks / unique 2,415,312,232 B; blocks_comp 1,604,378,753 B;
    meta raw 8,841,495 B / comp 5,971,513 B. Create 936.07 s real / 3,105.48 s user / 15.11 s
    sys, RSS 4,151,738,368 B (peak footprint 3,607,531,720 B) at load ~2–9 (ONTC v2 baseline
    2473.34 s / 4146.23 s user / 20.91 s sys, RSS 4,546,494,464 B at load 72→35; repeat
    1348.88 s / 3732.28 s / 18.61 s, RSS 4,041,867,264 B at load 3.7→6.1). Verify --threads 12
    **OK 16/16** (all member SHAs match ONTC v2 originals; CRAM
    `176fc846b7b34a0101a8b75fa7811e2b2656cd8ae36fccbadeff0d1896a5e7ce`): 2392.17 s real /
    18,798.10 s user / 39.99 s sys, RSS 3,158,540,288 B (peak footprint 3,062,483,896 B) at
    load ~6–19 (ONTC v2 baseline 2835.17 s / 10,693.68 s user / 49.29 s sys, RSS
    2,144,059,392 B at load 63→21; Wave 7B prototype 3395.53 s / 17,152.87 s user / 118.57 s
    sys, RSS 2,393,849,856 B, peak footprint 2,841,332,472 B at load 21→156; instructions
    retired 57.28e12 vs 57.49e12). Extract CRAM member 689.82 s real / 6,978.93 s user /
    24.40 s sys, RSS 1,056,374,784 B (peak footprint 986,711,432 B), SHA `176fc846…` = original.
    Generalization: `demo_normal` CRAM with `use_tok=0` (48,205,550 B) recipe 130,033 B,
    archive 57,345,971 B, verify OK 3/3, extract byte-exact (`fa776e5f…`); default samtools
    1.25 encoding (48,205,532 B, tok3 method 8) falls back to raw; multi-contig `demo.cram`
    (53,936,597 B) extract recipe 138,518 B but rebuild fails container 14 (`got=3244987
    want=3063925`) → raw fallback (`kind=0`, archive 139,685,115 B, extract byte-exact
    `674687c5…`); tiny fixture archive 3,150 B vs old-base 3,414 B. Old-reader behavior
    (pre-change `build/ontzip-base` from `f4d7613`, 11,515,400 B sha256 `61fd8238…`): `corpus
    info` exit 0 (`kind=? recipe=5`), `corpus list` exit 0, `corpus extract` exit 1 `corpus:
    unsupported: unknown outer recipe` (0-byte output, no crash), `corpus range` exit 1
    `range extraction not supported for this recipe`, tiny `corpus verify` exit 1 (`FAIL …
    unknown outer recipe`, `verify: FAIL (1 of 3 members)`); other members extractable; new
    binary reads old archives (CRAM raw `kind=0`) unchanged. Gates: `blood check` ok, `blood
    lint` 0 findings (1 advice), `blood test --timeout 120` **276/276**, `blood build -o
    build/ontzip` -> **11,583,107 B** sha256
    `3eba740b858c6059a86bc1bf144b1445aade37abe5a75d6f9e900a5a4146e891`, `selftest` **34/34**,
    `make linux` -> `build/ontzip-linux` **11,681,008 B** static x86-64 ELF sha256
    `d3791f60cca0fcb27c5a9e262930b00276ae1d2c99b89b84c618018ca4312647`, legacy conformance
    **49/49** (15 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}` refreshed
    for `3eba740b…`). Full conformance matrix and red-team suites were re-run fresh in H2e on
    `8494d77e…` (125 entries / 64 experiments / 25 corpora, 0 failures, 0 probe failures, 14
    skipped, 34/34 key-size checks match; red-team 0 serious; see §8 Wave 7C H2e
    verification). Evidence: `experiments/ontc-cram-recipe/RESULTS.md`; details:
    `docs/PLATFORM.md` §24, `docs/COMPATIBILITY.md` ONTC section, `docs/BENCHMARKS.md` Wave 7C,
    `docs/EXPERIMENTS.md` Wave 7C.

## Wave 6B — BAMZ v5 (2026-12-29)

BAMZ v5 (`--codec bam2`, payload `BAMZ` version 5, `B4` container unchanged) targets the BAM
ratio frontier with a 1.0% tumor reduction while keeping byte-identical round-trips and v4
legacy decode. Final 32 MiB 4T measurements:

| Corpus | Baseline v4 | BAMZ v5 | Delta | Decoded SHA-256 |
|---|---:|---:|---:|---|
| `demo_tumor.bam` | 93,540,363 | **92,389,944** | -1,150,419 (-1.230%) | `a1258890…` ✓ |
| `demo_normal.bam` | 42,465,081 | **41,968,121** | -496,960 (-1.170%) | `656f95f8…` ✓ |
| `demo.bam` | 31,230,633 | **30,354,204** | -876,429 (-2.806%) | `cdb6ed56…` ✓ |

Tumor section breakdown (v5 vs baseline): META 102,920 (-26,520); NAMES 212,739 (-19,500);
CIGAR 1,862,997 (-18,608); QUAL 83,212,472 (-345,678); SEQ 2,362,899 (-557,656); AUX MM
902,745 (-82,149), MD 175,216 (-6,670), ML 2,871,409 (-17,109), REST 629,735 (-72,810),
STRUCT 36,996 (-3,005), AUX total 4,616,101 (-181,743); MISC 12,138. Model v5 test bits/q
3.1002 float / 3.10091 quantized vs v4 3.1084. Negative model experiments (1024×2 width,
interaction features, read-stat features) are recorded in `experiments/bamz5/RESULTS.md`.
Tumor clip method 2 aligned 3,249,303 of 5,567,880 clip bases (58.4%; 18,444 segments) with
per-block payloads; total tumor SEQ 2,362,899 B vs 2,920,555 B baseline. Encode/decode timings
under concurrent host load and full gate results are in `docs/BENCHMARKS.md` and
`docs/EXPERIMENTS.md`.


## Wave 7A — ONTC joint FASTQ+BAM recipe (BFQ1) (2026-12-30)

Branch `wave7a`, base `ca259e0` ("Upgrade to Blood
v0.0.26"), Blood 0.0.26. Integrates the frontier S3 lane (`experiments/frontier-crossformat/`
on base `76a3a82`) with independent verification.

**Design.** ONTC member kind `6` (`KIND_RECIPE_BAM_FASTQ`, `bam-fastq`) + outer recipe `4`
(`RECIPE_BAM_FASTQ`) store a `BFQ1` v1 recipe and no content chunks; manifest column 3
(`ref_name`) names an earlier `ontz` BAM member. The recipe encodes: magic `BFQ1`, version 1,
flags (bit 0 = implicit BAM-derived order), filter_mask u16 (`0x900`), ref_member u32,
n_records u32, fastq_raw_len u64, optional u32 order[n_records], four exception lists
(header, SEQ, plus, QUAL), and extras (4-line record bytes). Encode derives the FASTQ from
the inflated raw BAM (`samtools fastq -T '*'` semantics: skip `flag & 0x900`; header =
`@qname` + SAM-formatted aux tags via `interop.push_aux_value`; reverse-complement with
htslib's `!TGKCYSBAWRDMHVN` table on `flag & 0x10`; QUAL reversed on `flag & 0x10`;
`qual[0] == 0xFF` -> `'B' * l_seq`; `l_seq == 0` -> empty lines; `+` plus line), compares
byte-for-byte (implicit 44 B recipe on the demo pair), otherwise matches records by qname and
stores explicit order + per-field exceptions + extra records. Extraction decodes the
referenced ONTZ BAM member with the archive reference, verifies decoded raw BAM SHA-256/size
against the member's `logical_sha256`/`logical_size`, reconstructs the FASTQ, verifies its
SHA-256/size against `sha256`/`raw_size`, and emits it.

**Results (independently verified).**

| Item | Value |
|---|---|
| `tumor.fastq` (`samtools fastq -T '*'`, 13,525 records, 221,451,311 bases) | 480,143,295 B sha256 `516dd4e9…` |
| Joint compact archive (`--min-chunk 1048576 --max-chunk 8388608 --mask-bits 20 --threads 4`) | **107,161,847 B** sha256 `aded78c0…` (byte-identical to S3) |
| Members | chr20.fna ref content 64,444,167 B; demo_tumor.bam ontz+recipe bam2 content 92,390,658 B; tumor.fastq kind=6 recipe=4 content=0 chunks=0 recipe=44 B |
| Blocks / metadata | 84 chunks, 16 blocks, blocks_comp 107,123,562 B, meta_raw 95,853 / meta_comp 38,189 B |
| Create | 246.44 s real / 634.24 s user / 2.00 s sys, RSS 2,225,635,328 B |
| Extraction | BAM `3d11695b…` 207,601,904 B (1047.44 s, RSS 832,929,792 B); FASTQ `516dd4e9…` 480,143,295 B (1046.64 s, RSS 1,651,605,504 B); chr20 `0ff3eab7…` 65,518,244 B; decoded raw BAM `a1258890…` 382,070,490 B (1044.75 s, RSS 817,938,432 B) |
| Baselines (same files) | BAMZ v5 92,390,658 B (`8cdbe9d2…`, 12 blocks, payload_bytes 92,389,842; 198.28 s / 605.23 s user, RSS 1,518,698,496 B); xz -9e -T4 127,607,952 B (`587ed5a4…`; 198.68 s / 376.88 s user, RSS 2,546,139,136 B; `xz -dc` SHA `516dd4e9…`); ontzip FQZ5/cons 24M 164,320,263 B (`36cdd3dc…`); FQZ10 fails (`CodecError.Invalid { reason: fastq-nn header }`) |
| Ratios | strongest pair 219,998,610 B -> **48.71%** (saving **51.29%**); FQZ5/cons pair 256,710,921 B -> **41.74%** (saving **58.26%**); 3.8713 bits/FASTQ base; 11.55% of combined raw 927,732,029 B; FASTQ member adds 105 B (S3 bamref 107,161,742 B) |

**714 B BAMZ v5 discrepancy explained.** Wave 6B's 92,389,944 B is the C driver's B4
container: 6 B header + 12 x 8 B block table = 102 B + 92,389,842 B payloads. The CLI's
92,390,658 B is an ONTZ container: 16 B file header + 12 x 40 B block headers + 320 B
footer/index = 816 B + the same 92,389,842 B payloads. 816 - 102 = 714 B.

**Old-reader behavior.** Pre-change `build/ontzip-base` (main `ca259e0`, 11,482,232 B sha256
`41e595da…`) on the new archive: `corpus info` exit 0 (`kind=? recipe=4`), `corpus list`
exit 0, `corpus extract tumor.fastq` exit 1 `corpus: unsupported: unknown outer recipe`
(0-byte output created), `corpus range` exit 1 `range extraction not supported for this
recipe`, `corpus verify --threads 4` exit 1 (`OK chr20.fna`, `OK demo_tumor.bam`, `FAIL
tumor.fastq: unknown outer recipe`, `verify: FAIL (1 of 3 members)`). No crash; other
members remain extractable. Compatibility policy: ONTC member kinds and outer recipe IDs are
append-only (documented in `docs/COMPATIBILITY.md`).

**Tests and gates.** `tests/corpus_tests.blood` 12 tests (S3 round-trip/exceptions test kept;
new malformed-recipe/bad-reference rejection test). Baseline `ca259e0`: `blood check` ok,
`blood lint` 0 findings, `blood test --timeout 120` 272/272, `selftest` 34/34, legacy
conformance 49/49. Post-change: `blood check` ok, `blood lint` 0 findings, `blood test
--timeout 120` **274/274**, `blood build -o build/ontzip` -> **11,515,395 B** sha256
`1378263de00283cb75114c6390e33a2e6be68d2e27f89ccf34cdaa9b61d8f251`, `./build/ontzip selftest`
**34/34**, `make linux` -> `build/ontzip-linux` **11,572,696 B** sha256
`019cbbab3e05395d48b6ff1a123cd13790ae339fbf5daa3e1d5b33c9d9d5cb6a`, legacy conformance
**49/49** (15 legacy, 34 current). Full evidence: `experiments/ontc-joint/RESULTS.md`.

## Wave 6 H2d — final verification on integrated main `f4d7613` (Wave 6 + Wave 7A, 2026-12-30)

`origin/main` advanced from `88c67fb` to `f4d7613` (Wave 7A ONTC joint FASTQ+BAM recipe BFQ1)
while the initial Wave 6 H2d verification on `88c67fb` was in progress; the final verification
was re-run on the updated tree `f4d7613` (Wave 6A FQZ10 + Wave 6B BAMZ v5 + Wave 6C VCF4 +
Wave 6E ONTC v2 + Blood v0.0.26 upgrade `ca259e0` + Wave 7A).

- **Gates:** `blood check` ok; `blood lint` 0 findings; `blood test --timeout 120` **274/274**
  (with the `corpora` hardlink workaround); `blood build -o build/ontzip` **11,515,395 B**
  sha256 `1378263de00283cb75114c6390e33a2e6be68d2e27f89ccf34cdaa9b61d8f251`; `./build/ontzip
  selftest` **34/34**; `make linux` **11,572,696 B** static x86-64 ELF stripped sha256
  `019cbbab3e05395d48b6ff1a123cd13790ae339fbf5daa3e1d5b33c9d9d5cb6a`; legacy conformance
  **49/49** (15 legacy, 34 current).
- **Conformance:** `tools/conformance.py --wave2` (chunked) fresh on `1378263d…`: 64
  experiments / 125 entries / 25 corpora, 0 failures, 0 probe failures, 14 skipped; every
  entry `build_sha256=1378263d…`; `docs/conformance/{results.json,leaderboard.md,README.md}`
  refreshed. `tools/conformance.py` FQZ9 exact-size assertions were updated to FQZ10
  (76,417,107 / 155,009,073 / 270,169,721 B; FQZ10 v2 gm 77,933,887 B) since Wave 6A makes
  `--codec fastq-nn` emit FQZ10 (same `FQZ9` magic). Tested 02:27:10Z–04:07:45Z.
- **Red team:** `experiments/redteam-wave4` gates (`blood check` ok, `blood lint` 0 findings,
  `blood test` 12/12, `blood build`, `selftest` 5/5) and all suites fresh on `1378263d…`:
  `serious_total=0`; corrupt 15 codecs / 27,437 cases (27,387 `clean_fail`, 50
  `accepted_invalid` bam2), fuzz 20 targets / 1,768 cases (1,216 file + 552 payload), stream
  21/21, cross_version 47/47 (21 legacy), platform 31/31, audit 39 probes (38 ok, 1 info,
  0 defects). `audit_probe.py` expected `auto` on VCF to emit `VCF3` and was updated to
  `VCF4` (Wave 6C; byte-exact round-trip verified). See `docs/REDTEAM_WAVE4.md` §13.7.
- **Machine load:** ~16–42; sizes, ratios, round-trips and edge cases are
  deterministic, timings are pessimistic.

## Wave 7C — ONTC cross-member CRAM recipe (CRR1) (2026-12-30)

Base `origin/main` `13f6794` (Wave 6 H2d final verification on `f4d7613` + Wave 7A ONTC joint
FASTQ+BAM recipe BFQ1), Blood 0.0.26, samtools 1.25 / htslib 1.25 / htscodecs 1.6.7 /
libdeflate 1.27. Integrates the Wave 7B prototype (`CRR1`) with independent verification and
resolves the Wave 7A ID collision: Wave 7A uses ONTC kind `6` (`bam-fastq`) / recipe `4`
(`BFQ1`); the CRAM recipe is assigned append-only **kind 7** (`KIND_RECIPE_CRAM`,
`kind_name(7) = "cram-recipe"`) / **outer recipe 5** (`RECIPE_CRAM`). ONTC stays v1; ONTZ
payload magics unchanged.

**Design.** `CRR1` recipe = u32 LE BAM member index + `"CRR1"`, 26-byte CRAM file definition,
container 0 (SAM header container) verbatim, container count, per data container `nrec` + raw
compression-header block + slice-header block + core block + per-external-block `cid` + 1-byte
kind (0 raw, 1 libdeflate gzip level 1, 2 libdeflate gzip level 6, 3 htscodecs rANS Nx16 + the
original 1-byte order byte), and EOF container bytes. `best`-mode CRAM inputs probe earlier
`ontz` `bam2`/`bam` BGZF-recipe members, extract the recipe, rebuild the CRAM from the BAM
member + reference via the repo's `encode_slice_records` and vendored htscodecs rANS +
libdeflate 1.27 gzip, and accept only if SHA-256 and size match the original; otherwise the
CRAM is stored raw (`kind=0`) as before. Extraction validates the referenced BAM2 member,
decodes its ONTZ container (materializing the reference once when BAM/CRAM share ref name +
needed contigs), rebuilds the CRAM in C, streams it while hashing, and verifies SHA-256/
logical SHA-256 and sizes. `corpus range` rejects cram-recipe members (`Unsupported`). The
rebuild is encoder-version dependent (htslib 1.25 / htscodecs 1.6.7 / libdeflate 1.27; only
raw/gzip/rANS Nx16 external methods supported); other methods (tok3/arith/bzip2/lzma/rANS
4x8), other versions/settings, non-SAM-identical BAMs, or cross-contig multi-ref slices fall
back to raw at encode time.

**Results (independently measured on the final tree).**

| Item | Value |
|---|---|
| Full 16-member ONTC archive (`manifest.tsv`, `--threads 12`) | **1,610,350,362 B** sha256 `0591251f3e9d0b089cab539715b674613eb9bc3eed16a6cc5cd07431c99d8292` |
| ONTC v2 baseline | 1,724,511,114 B sha256 `678a5f92…`; delta **-114,160,752 B (-6.620%)** |
| Recipe-attributable delta | **-110,500,616 B (-6.408%)** = CRAM raw chunks -110,193,369 B + metadata delta -307,247 B |
| Recipe | 465,311 B raw (0.422% of 110,193,369 B CRAM; 43,863 B zstd -19, 0.0398%); `CRR1` v1, leading BAM index 5 |
| Member 15 | `demo_tumor.v31.cram kind=7 recipe=5 content=0 chunks=0 recipe_bytes=465311 ref=chr20.fna needed=chr20`; SHA `176fc846…` |
| Archive structure | 16 members, 3 refs, 213,977 chunks, 288 blocks; unique 2,415,312,232 B; referenced 2,509,860,752 B; dedup 94,548,520 B; blocks raw 1,482,407,462 B + zstd 932,904,770 -> 121,971,291 B; meta raw 8,841,495 B / comp 5,971,513 B |
| Create | 936.07 s real / 3,105.48 s user / 15.11 s sys, RSS 4,151,738,368 B (peak footprint 3,607,531,720 B), load ~2–9 |
| Verify (`--threads 12`) | **OK 16/16**; 2392.17 s real / 18,798.10 s user / 39.99 s sys, RSS 3,158,540,288 B (peak footprint 3,062,483,896 B), load ~6–19 |
| Extract CRAM member | 689.82 s real / 6,978.93 s user / 24.40 s sys, RSS 1,056,374,784 B (peak footprint 986,711,432 B); SHA `176fc846b7b34a0101a8b75fa7811e2b2656cd8ae36fccbadeff0d1896a5e7ce` = original |
| Generalization | `demo_normal` CRAM `use_tok=0` (48,205,550 B) recipe 130,033 B, archive 57,345,971 B, verify OK 3/3, extract byte-exact; default tok3 CRAM (48,205,532 B) falls back raw; multi-contig `demo.cram` (53,936,597 B) fails rebuild container 14 (`got=3244987 want=3063925`) → raw fallback (archive 139,685,115 B, extract byte-exact) |
| Old-reader (`build/ontzip-base` from `f4d7613`, 11,515,400 B `61fd8238…`) | `info` exit 0 (`kind=? recipe=5`); `extract` exit 1 `corpus: unsupported: unknown outer recipe` (0-byte output); `range` exit 1; tiny `verify` exit 1 (`FAIL … unknown outer recipe`, `FAIL (1 of 3 members)`); no crash; new binary reads old archives |
| Gates | `blood check` ok; `blood lint` 0 findings (1 advice); `blood test --timeout 120` **276/276**; `build/ontzip` **11,583,107 B** sha256 `3eba740b858c6059a86bc1bf144b1445aade37abe5a75d6f9e900a5a4146e891`; `selftest` 34/34; `make linux` **11,681,008 B** sha256 `d3791f60cca0fcb27c5a9e262930b00276ae1d2c99b89b84c618018ca4312647`; legacy conformance **49/49** |

**Honest limits.** Only `demo_tumor.bam` + `demo_tumor.v31.cram` are SAM-identical in the
16-member archive; real-world frequency of same-reads BAM+CRAM pairs was not statistically
measured. The recipe is encoder-version dependent; encode-time verification guarantees
correctness (raw fallback), not that every CRAM compresses. Verify is heavier (+75.8% user CPU
vs the ONTC v2 baseline; wall 15.6% lower than the loaded baseline and 29.5% lower than the
Wave 7B run at lower load); extraction temp disk is ~650 MB for `demo_tumor`; streaming/
verify-caching optimizations were not integrated. The archive is 1 B smaller than the Wave 7B
prototype (1,610,350,363 B `fb40cc2f…`) only because metadata member kind/recipe bytes changed
(`meta_comp` 5,971,513 vs 5,971,514 B). Full conformance matrix and red-team suites were
re-run fresh in H2e on `8494d77e…` (see the next section). Full evidence:
`experiments/ontc-cram-recipe/RESULTS.md`.

## Wave 7C H2e — final verification on main `428fc7e` (Blood v0.0.28, 2026-12-30/31)

Verified on main `428fc7e5193386585ad813c41ca57a6498bc9d25` ("Upgrade to Blood v0.0.28" on top
of Wave 7C `ec03fac` ONTC cross-member CRAM recipe `CRR1`; Wave 6 + Wave 7A + Wave 7C + Blood
v0.0.28 integrated). `origin/main` advanced during verification to `b3bccdc` (Wave 8R: Apache-2.0
LICENSE, third-party license docs, README daily-driver matrix, `.github/workflows/linux-verify.yml`)
and then `6379e87` (Wave 8R: x86-64 scalar SCM/SF decode fixes + workflow Linux binary sha);
the H2e commit is rebased onto `b9e9c2f` (Wave 8R docs on `6379e87` code). Build on `428fc7e`: `build/ontzip` **11,333,923 B**
sha256 `8494d77ee1d0b48f4771db731087ee4868e19f63c1f554e9ef229ff9d3550e96`; `build/ontzip-linux`
**11,699,040 B** static x86-64 ELF sha256
`65082148ce386926b2794580d45818597cfa35685e01b8872a1f2e32ef7054be`. On rebased `6379e87`
(arm64 code unchanged) the macOS build is byte-identical `8494d77e…` and `make linux` gives
`build/ontzip-linux` **11,700,128 B** sha256
`b28835907dab49cad607282821ee9c1e8628bfe8bdfa6e2a749161418a0e3457` (matches the workflow).

- **Gates:** `blood check` ok; `blood lint` 0 findings (1 pre-existing advice); `blood test
  --timeout 120` **276/276** (with the `corpora` hardlink workaround); `blood build -o
  build/ontzip` (hash above); `./build/ontzip selftest` 34/34; `make linux` (hash above);
  legacy conformance **49/49** (15 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}`
  refreshed for `8494d77e…`, updated_at 2026-12-31T00:03:37Z).
- **Conformance:** `tools/conformance.py --wave2` fresh on `8494d77e…` over 5 balanced queues
  (`--experiment` / `--out-dir`), 2026-12-30T20:55:45Z–23:00:28Z, merged 2026-12-31T00:04:57Z:
  **64 experiments / 125 entries / 25 corpora, 0 failures, 0 probe failures, 14 skipped**,
  every entry `build_sha256=8494d77e…` (no old-build rows), 34/34 key-size checks match.
  `docs/conformance/{results.json,leaderboard.md,README.md}` refreshed. Full fresh discovery
  also skips 17 non-matrix experiment directories (bam-v3, bamz5, fast5, fqz10, fqz6, slow5,
  vcf4, vcf-v2, sig-frontier, platform, lit-fastq-reorder, lit-sigcomp-mlp, lit-signal-models,
  lit-vcf-context, integrated-bed, integrated-fast5, integrated-slow5); `results.json` keeps
  the canonical 14 skipped list.
- **Red team:** `experiments/redteam-wave4` gates (`blood check` ok, `blood lint` 0 findings,
  `blood test` 12/12, `blood build -o build/redteam-wave4`, `selftest` 5/5) and all suites
  fresh on `8494d77e…` (2026-12-30T19:04:57Z–19:18:51Z): **`serious_total=0`**; corrupt 15
  codecs / 27,437 cases (27,387 `clean_fail`, 50 `accepted_invalid` bam2, 0
  trap/crash/timeout/silent_corruption); fuzz 20 targets / 1,768 cases (1,216 file: 776
  `accepted_invalid` + 440 `clean_fail`; 552 payload `clean_fail`); stream 21/21;
  cross_version 47/47 (21 legacy); **platform 32/32** (adds the new ONTC kind 7 / recipe 5
  `ontc_cram_recipe` probe: tiny kind 7 archive 3,182 B, recipe 1,390 B, verify OK 3/3,
  extract byte-exact, range rejects, 44 corrupt/crafted cases, 0 serious); audit 39 probes
  (38 ok, 1 info, 0 defects). `results/wave4_summary.json` records build `8494d77e…`; all
  `results/*.json`, `run.log`, `wave4_report.md`, `audit_probe.json` and `audit_probe.log`
  refreshed.
- **Test-harness fixes (test-only, no runtime/codec changes):** `experiments/sig-cm/package.lock`
  updated `refs/tags/v0.0.23` → `refs/tags/v0.0.28` (`blood pkg update`);
  `tools/conformance.py` qualifies bare capability names in generated harnesses
  (`needs { Scm2C }` → `sig_speed2.scm2.Scm2C`, fixing the `sig-speed2` harness build);
  `experiments/redteam-wave4/tools/platform_test.py` adds `probe_ontc_cram_recipe`;
  `experiments/sig-edge/bench/sigedge` rebuilt locally (gitignored).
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
  and edge cases are deterministic, timings are pessimistic.

## Wave 8A — FST2 fast signal tier (2026-12-30)

Base `origin/main` `428fc7e` (Wave 7C + Blood v0.0.28), Blood 0.0.28. Integrates the S13
`frontier-hardware` prototype `fasttier2.c` as an append-only signal block mode: new payload
magic **`FST2` v1** under existing codec ID 1, `--codec signal-fst2` / `--signal-mode fst2`
(ONTR; POD5 via `--codec pod5 --signal-mode fst2`). No existing payload magic, codec ID, or
default changed; `--codec auto` remains `signal-fast`/SFSH on ONTR and `pod5`/SCM3 on POD5.

**Design.** `src/signal/fst2.blood`: 32-byte block header (`FST2`, version 1, flags bit0
has_header, chunk_log2=16, u32 raw_len, u32 n_reads, u64 total_samples, u32 n_chunks, u32
reserved) + 16-byte ONTR header slot + per-read 54-byte ONTR metadata + per-read 6-byte stats
(`mean` i32, `stdq` u16) + 24×144 u16 frequency table (6,912 B) + 22-byte chunk descriptors
(`x0 u16, n u32, state u32, rlen u32, elen u32, reserved u32`) + chunk streams. Predictor:
integer EWMA with hard step reset `T=40` (`level += if |ri| > 40 { ri } else { ri >> 1 }`);
144-symbol grouped alphabet (exact |ri| ≤ 3, power-of-two buckets to 2044, escape 143 + 32 raw
bits, LSB-first extra bits); 24 contexts = `prev_abs` bucket 4 × level bucket 6 relative to
per-read mean/std (`F2_LV_TAB`); static per-block 13-bit rANS (`TOT=8192`, `RANS_L=8388608`)
with exact largest-remainder frequency normalization; 64K-sample independent chunks; 4-way
interleaved decode (`decode_chunk4`) with scalar tail. Tables `F2_BASE/F2_EB/F2_NEG/F2_LV_TAB`
copied from SCM3 `S3_*` and verified identical to prototype `S2_*`. Decode validates magic,
version, flags, chunk_log2, raw length, record layout, total samples, chunk count/lengths,
freq sums (each context = 8192), descriptor state/reserved, stream bounds, exact stream
consumption, final rANS state `RANS_L` and zero padding bits. Wiring: `SIGNAL_MODE_FST2=9` /
name `fst2` in `src/codec.blood`; alias, signal-mode parser, overheads (`block_overhead`
262,144; `encode_overhead` 1,048,576), usage in `src/io.blood`; `encode_fst2_into`/
`encode_fst2_into_hdr` and `decode_into` dispatch in `src/signal/codec.blood`; `Makefile`
sync-codecs mode 9 and `signal_decode ... needs { ontzip.signal.scm3.ScmC,
ontzip.signal.scm2.Scm2C }` (regenerated `src/codec_glue.blood`); `FST2` `MagicDef` in
`src/platform/registry.blood` (codec ID 1, version 1, status stable, random_access block) and
`signal-fst2` name mappings in `src/platform/api.blood`, `src/platform/profiles.blood`,
`src/corpus/archive.blood`. `tests/signal_fst2_tests.blood` adds 8 tests (full ONTR,
headerless, ONTR-readid headerless, edge residuals 32767/-32768/zeros, determinism, container
round-trip + chunk independence via `decode_container_parallel`, corrupt/empty rejection,
truncation).

**Results (independently measured on the final tree).**

| Item | Value |
|---|---|
| `plasmid_subset.ontr` (292,207,140 B; 52 reads; 146,102,158 samples) | 8M: 20 blocks, **116,636,621 B** = 6.3866 b/s (+0.943% vs SCM3 8M 115,546,883 B; -2.525% vs SFSH 8M 119,658,273 B); 1M 52 blocks 116,011,904 B (+0.402%); 2M 40 blocks 116,143,919 (+0.517%); 4M 28 blocks 116,343,907 (+0.690%); 16M 14 blocks 116,883,116 (+1.156%); 64M 5 blocks 117,641,209 (+1.813%) |
| `signal_subset.ontr` (138,208,120 B; 242 reads; 69,097,518 samples) | 8M: 16 blocks, **56,578,012 B** = 6.5505 b/s (+0.480% vs SCM3 8M 56,307,718; +0.866% vs SCM3 64M 56,092,001; -1.372% vs SFSH 8M 57,364,988; +1.631% vs SF v3 55,669,815; -5.437% vs VBZ 59,830,803); 1M 90 blocks 57,019,338 B, verify 90/90 OK |
| `plasmid_556.pod5` (556,222,416 B; 208 reads; 654,130,945 samples) | 8M: 91 blocks, **516,167,464 B** = 6.3127 b/s (+0.869% vs SCM3 8M 511,722,541; -2.592% vs SFSH 8M 529,901,363; +3.487% vs SF v3 498,773,529; -6.829% vs VBZ 553,997,927; -6.762% vs FLAC -8 553,602,435), round_trip OK, peak RSS 774.1 MB |
| `chrom_acc_576.pod5` (245,311,232 B; 966 reads; 282,753,070 samples) | 8M: 73 blocks, **231,325,124 B** = 6.5449 b/s (+0.500% vs SCM3 8M 230,175,242; -1.405% vs SFSH 8M 234,621,882; +2.017% vs SF chrom 226,750,552; -5.497% vs VBZ 244,780,185) |
| `fast5_all.ontr` / `fast5_x8.ontr` (scratch, rebuilt) | 5,913,096 B (2 blocks, 6.1859 b/s) / 47,298,835 B (15 blocks, 6.1851 b/s); S13 prototype 5,915,489 / 47,323,828 B on the same files |
| Speeds (final runs, load 13.6–30.7) | `plasmid_subset` FST2 8M 8T enc 123.1 / dec 499.9 MB/s (1T 123.6 / 170.8; 4T 113.9 / 360.5; 12T 116.8 / 522.1; RSS 338.1 MB) vs SCM3 8M 8T 18.7 / 698.9 (RSS 390.2) and SFSH 8M 8T 127.2 / 1264.8 (RSS 339.6); `signal_subset` FST2 8M 8T 125.0 / 462.5 (RSS 194.3) vs SCM3 22.8 / 914.8 (RSS 275.6) and SFSH 294.4 / 1283.6 (RSS 195.0); `plasmid_556.pod5` FST2 8T 43.1 / 82.0 (RSS 931.3) vs SCM3 20.4 / 206.2 (RSS 1097.8) and SFSH 76.9 / 201.7 (RSS 982.9); `chrom_acc_576.pod5` FST2 8T 61.0 / 102.1 (RSS 321.7) vs SCM3 16.0 / 130.6 (RSS 533.0) and SFSH 72.5 / 159.0 (RSS 318.6). Earlier load 1.58 spot check: plasmid FST2 8T 136.9 / 539.5 MB/s, RSS 324.9 MB vs SCM3 33.0 / 738.3, SFSH 209.1 / 1727.0 |
| Prototype vs integrated | plasmid 116,223,343 B (32 blocks, 193.9 / 1030.2 MB/s) vs 116,636,621 B (20 blocks) = +413,278 B (+0.356%) from block partitioning (integrated 1M 116,011,904 B < prototype); fast5_all -2,393 B; fast5_x8 -24,993 B; single-block f5_100 2,881,903 vs 2,883,127 B (-1,224 B); exact byte decomposition not performed |
| Old reader (the pre-Wave-8A `build/ontzip`, 11,333,923 B `8494d77e…`) | FST2 90-block ONTR archive: `dec` exit 1 `CodecError.BadMagic` (no output), `verify` `ok: 0 failed: 90 first_error: bad_magic`, `info` exit 0 `magic=FST2 ver=1 access=unknown`; tiny POD5 FST2 archive: `dec` exit 1 `BadMagic` (no output), `verify` `ok: 1 failed: 1 first_error: bad_magic`, `info` exit 0 `P5MD=1 P5SG=1 access=unknown`; new binary decodes tiny archive byte-exact SHA `51fed1a0…` |
| A/B existing codecs | old vs new byte-identical on `signal_subset.ontr`: signal-fast 8M 56,818,260 B `1b15aad0…`; signal-speed 8M 57,364,988 B `b91e77ce…`; signal-scm3 64M 56,092,001 B `f41372f4…`; auto 8M 56,818,260 B `11f92265…`; `tiny_vbz.pod5` pod5 default `f3384eca…`, pod5 scm3 1M `8f9edd4e…` |
| Gates | `blood check` ok; `blood lint` 0 findings (1 pre-existing advice `src/cram/cram.blood:113`); `blood test --timeout 120` **284/284** (276 + 8 FST2 tests); `build/ontzip` **11,383,475 B** sha256 `8c7254d9639581c55a0bde2da686afaf44cef613e97cb6c9c918a5e7fb49d78e`; `selftest` 34/34; `make linux` **11,733,216 B** sha256 `6d23e19ee916171b90a4abb2c79726922a933b08ff4e21f3f66d4eef568a470b`; legacy conformance **49/49** (15 legacy, 34 current; refreshed for `8c7254d9…`) |

**Honest limits at Wave 8A (decode superseded by Wave 8A2).** The Wave 8A Blood port did not
reach the S13 prototype's 1 GB/s-class decode: on `plasmid_subset.ontr` at load 16.7 it
measured enc 123.1 / dec 499.9 MB/s vs the prototype's 193.9 / 1030.2 MB/s (0.63× / 0.49×),
and Blood FST2 decode was slower than SCM3 and SFSH on both ONTR and POD5. **Wave 8A2 moves
decode to the C kernel `src/ffi/fst2_kernel.c`: `bench` 8T dec is 1291.9 MB/s plasmid /
1467.7 MB/s signal_subset at load 3.1–4.3 (12T 1320.7 / 1459.5; 4T 1006.2 / 846.8; 1T 392.1 /
243.5), 2.3–2.8× / 2.7–3.2× the Wave 8A Blood port, above the 1 GB/s-class target and
1.1–1.2× the prototype's 8T/12T plasmid numbers; POD5 8T is 249.9 / 215.8 MB/s (plasmid_556 /
chrom).** FST2 encode is 4.7–6.6× faster than SCM3 on ONTR and 2.1–3.8× faster on POD5. The
ratio is 0.48–0.94% larger than SCM3 8M (smaller than SFSH by 1.37–2.59%, larger than SF v3
by 1.63–3.49%). FST2 remains slower than SFSH 8T decode on every corpus (1998.4 / 2673.1 /
335.7 / 364.9 MB/s in the same window) and 0.48–0.94% vs SCM3 8M; SCM3 8T also beats FST2 on
signal (1808.0 vs 1467.7) and chrom (247.6 vs 215.8), so `--codec auto` stays unchanged
(`signal-fast`/SFSH on ONTR, `pod5`/SCM3 on POD5). Block-size behavior differs from the
prototype (record-aligned ONTZ blocks; header `block_size` raised to largest read, 35,159,266
B for `plasmid_subset.ontr`); 1M blocks recover a smaller size on plasmid but are worse on
`signal_subset`; streaming `dec --threads 8` on plasmid is capped at one inflight block by
that header size (pre-existing spine behavior affecting all codecs; `bench` parallel decode
exercises the kernel). SF v3/VBZ baselines were not re-measured (documented same-file values).
Full conformance matrix and red-team suites were not re-run for Wave 8A/8A2 at the time
(latest were Wave 7C H2e on `8494d77e…`). Superseded by the H2f verification on `fd59bc10…` and the Wave 9 H2g final verification on `79bc926c…` (68 experiments / 129 entries, 0 failures; red-team 0 serious; see `docs/REDTEAM_WAVE4.md` §13.11). Full evidence: `docs/BENCHMARKS.md` Wave 8A/8A2,
`docs/EXPERIMENTS.md` Wave 8A/8A2.

## Wave 8D — ONTC v3 headroom pass (2026-12-31)

Base `origin/main` `b97b2d1` (Wave 8A FST2 on `c1a2d3e`, Blood v0.0.28), worktree `wave8d`, manifest
`experiments/ontc-v3/manifest.tsv` (same 16 members/3 refs as Wave 7C; the two HG002 SV VCFs
routed as `ontz+recipe` + codec `vcf` instead of `best`). ONTZ payload formats unchanged.
ONTC archive version 2 is written (header byte 4 = 2, byte 6 = metadata codec); v1 archives
remain readable; pre-Wave-8D readers fail cleanly with `corpus: invalid: bad version` (exit 1,
no output file).

**Headroom items.**

1. **Per-block compressor choice (adopted).** Append-only `BLOCK_LZMA = 2`; `flush_block`
   keeps the smaller of zstd-19 and LZMA (LZMA1 alone, lc=3 lp=0 pb=2 fb=273 bt4 mc=0, dict =
   next power of two of raw_len clamped to [4 KiB, 16 MiB], vendored `third_party/lzma-sdk/` +
   `src/ffi/sf_lzma.c`); `corpus create --no-lzma` restores zstd-19-only blocks. Final archive:
   28 LZMA blocks 235,054,547 -> 53,490,329 B vs zstd -19 CLI 55,359,010 B = **-1,868,681 B**
   (`lzma_vs_zstd.py`). 2 blocks remain zstd (16,792,375 -> 12,436,550 B); 182 blocks are raw
   (1,523,587,701 B, already-compressed ONTZ containers). Benchmark on the 30 compressed blocks
   (raw 251,846,922 B, stored 65,926,879 B): stored < xz9e 66,018,940 (+92,061; enc 217.59 s,
   dec 2.21 s) < sdk_lzma all 66,032,108 (+105,229; 241.53 s, 2.86 s) < lzip9 66,138,890
   (+212,011; 277.36 s, 5.77 s) < zstd19 67,795,619 (+1,868,740; 217.62 s, 0.93 s) < zstd22
   67,892,121 (+1,965,242; 232.19 s, 0.98 s) < ppmd16 68,440,413 (+2,513,534; 66.16 s,
   encode-only) < ppmd32 68,862,493 (+2,935,614; 69.69 s, encode-only) < bzip2 72,176,330
   (+6,249,451; 18.54 s, 6.85 s); brotli11 64,484,867 (**-1,442,012**; 700.88 s, 2.05 s)
   beats the stored choice by 1,442,012 B (1,456,248 B on the 28 LZMA blocks) but costs ~2.9x
   LZMA encode time and is not adopted.
2. **Metadata compaction (adopted).** v2 metadata: zigzag-delta varint member chunk ids;
   chunk table = bare u32 LE raw-length array (4 B/chunk vs 32 B/chunk); block table unchanged
   (24 B/entry); metadata compressed with smaller-of zstd-19/LZMA (byte 6). Final: meta_raw
   1,958,981 B / meta_comp 533,419 B (LZMA) vs Wave 7C raw 8,841,495 B / comp 5,971,513 B
   (zstd) = **-5,438,094 B** compressed (-6,882,514 B raw). Sections: counts 16, members
   1,255,226, refs 507, chunk_table 698,144, block_table 5,088 (vs members 1,986,796, refs 507,
   chunk_table 6,847,264, block_table 6,912). v2 simulation on the baseline content: raw
   2,165,841 -> zstd19 681,546 / LZMA 588,690 = -5,382,823 B vs v1 comp.
3. **SV-VCF4 routing (adopted, trade-off documented).** The two HG002 SV VCFs use existing
   kind 3 / recipe 2 with codec `vcf` (no new IDs): `hg002_sup_wf_sv.vcf.gz` 44,040,868 ->
   20,639,970 B container (1,972 chunks, logical 546,000,094); `hg002_sv_tier1_v0.6.vcf.gz`
   25,738,211 -> 10,469,194 B (993 chunks, logical 154,770,760); stored raw 31,109,164 B vs
   baseline 48,702,987 B in 80 zstd blocks = **-17,593,823 B**. Range stays byte-exact via
   ONTZ+BGZF in-memory decode (sup 1.11 s / 1,188,659,200 B RSS; tier1 0.72 s / 371,015,680 B
   RSS; BED 2.75 s / 845,004,800 B RSS) vs 0.02 s / 28,131,328 B on the pre-route chunk path
   (measured earlier in the wave on a 2-member test archive); extract sup 4.36 s / 625,442,816
   B RSS, tier1 4.92 s / 276,791,296 B RSS; verify OK.

**Final archive.** 1,590,048,095 B sha256
`6a539e66387a4a997f2a1896f42ceba4e0b8f3083c9b267e4e72920b682fdc19`; 16 members, 3 refs,
174,536 chunks, 212 blocks (182 raw 1,523,587,701; 2 zstd 16,792,375 -> 12,436,550; 28 LZMA
235,054,547 -> 53,490,329); unique 1,775,434,623 B; referenced 1,840,199,062 B; dedup
64,764,439 B; chunk_refs 182,844; blocks_raw 1,775,434,623; blocks_comp 1,589,514,580; meta_raw
1,958,981; meta_comp 533,419 (meta_codec 1 LZMA). Delta vs Wave 7C 1,610,350,362 B
(`0591251f…`) = **-20,302,267 B (-1.261%)**: metadata -5,438,094 B; blocks -14,864,173 B =
LZMA block choice -1,868,681 B + SV-VCF4 routing -17,593,823 B + block-stream residual
+4,598,331 B (loss of 29,784,081 B chunk dedup between the two SV VCFs, incompressible FASTA
blocks stored raw/zstd, block boundary shifts). Create (`--threads 12`, contended host load
~30–60): 3,373.94 s real / 4,699.86 s user / 37.22 s sys, max RSS 4,083,040,256 B (peak
footprint 4,301,050,584 B) — not comparable to the Wave 7C 936.07 s create at load ~2–9.
Verify (`--threads 12`): **OK 16/16**, 2,403.17 s real / 18,294.81 s user / 66.11 s sys, max
RSS 3,329,671,168 B (peak footprint 3,272,002,752 B). Per-member extraction (`--threads 12`,
load ~16–17): chr20.fna 2.00 s / 41,304,064 B RSS; demo.fasta 5.64 s / 41,369,600 B RSS; sup
SV VCF 4.36 s / 625,442,816 B RSS; tier1 SV VCF 4.92 s / 276,791,296 B RSS.

**Compatibility.** v1 fixture `tests/fixtures/ontc/legacy_v1.ontc` (17,750 B sha256
`efeabddf58743fbecfbc7ee9b4f2316e8b5919ac5025060c78bcd8b292131881`): `archive: ONTC v1`,
verify OK 2/2, range identical to old binary. Old binary (`8494d77e…`, pre-Wave-8D) on v2 tiny
archive (`b2cd755a…`): info/list/verify/extract/range all exit 1 `corpus: invalid: bad
version`, extract creates no output file. Gates: `blood check` ok; `blood lint` 0 findings (1
pre-existing advice); `blood test --timeout 120` **287/287** (24.85 s real, RSS
1,777,336,320 B); `blood build` **11,400,179 B** sha256
`6da6bf75343573af564c5d65bdbbbb72a51f1f382242c29cc6f7a74e28c3203a`; `selftest` **34/34**;
`make linux` **11,751,072 B** static x86-64 ELF sha256
`44de8539faf6c34371a8e8f9870443d3d08b72a6d6e7782451bc46d341f2ea07` (68.58 s, RSS
948,142,080 B); legacy conformance **49/49** (15 legacy, 34 current). Full conformance matrix
and red-team suites were not re-run for Wave 8D at the time (latest were Wave 6 H2d on `1378263d…`). Superseded by the H2f verification on `fd59bc10…` and the Wave 9 H2g final verification on `79bc926c…` (68 experiments / 129 entries, 0 failures; red-team 0 serious; see `docs/REDTEAM_WAVE4.md` §13.11).

## Wave 8C — BAMZ v6 AUX_MM predict-from-SEQ (S5 salvage) (2026-12-31)

Base `origin/main` `eb79ec7` (Wave 8D ONTC v2 + Wave 8A FST2 + Wave 7C H2e + Wave 8R; Blood v0.0.28; Wave 6A FQZ10 + Wave 6B BAMZ v5 + Wave 6C VCF4 +
Wave 6E ONTC v2 + Wave 7A BFQ1 + Wave 7C CRR1 + Blood v0.0.28 upgrade), independent
verification of the S5 salvage prototype (`experiments/frontier-pileup-bam/tools/mm_codec.py`).

**Design.** `src/ffi/bamz2.c` writes payload `BAMZ` version 6 (`BAMZ2_VERSION 6`,
`BAMZ2_VER_V5 5`, `BAMZ2_VER_V4 4`; decoder accepts v4..v6). The B4 container, model v5, and
v5 META/NAMES/CIGAR/QUAL/SEQ/AUX_MD/AUX_ML/AUX_REST/AUX_STRUCT sections are unchanged. The
AUX_MM section is a self-contained `MM6` v1 stream: `"MM6"`, version byte 1, u16 header table
of `[u8 len, bytes]` MM tag prefixes, u32 `n_tokens`, meta token stream, exception stream
(per-block streams concatenated in the existing global AUX LZMA/zstd blob). Tokens: kind 0
(one byte per token plus nparts header ids) predicts the MM string from the record's own SEQ
(CpG deltas: revcomp when flag 16; drop a trailing CpG when the read ends `CG`); kind 1 stores
the raw MM string in the exception stream; kind 2 stores per-part delta counts and the global
index of the same-name primary record for hard-clipped, `L=0`, and dedup records, decoded via
`MmDeferTok`/`MmDeferCtx`/`mm_apply_deferred` after container decode. Random access resolves
primary blocks through `bamz2_block_primaries` (parses `MM6` kind-2 tokens) and
`bamz2_block_decode_global` (`prim_buf`). v5 AUX_MM decode is preserved decode-only; v4/v3/v2
paths are untouched. Registry: BAMZ v6 stable, v5 legacy-decode; new
`tests/fixtures/legacy/bamz5.ontz` fixture (1,376 B sha256 `227cf7f9…`, generated by the
`428fc7e` v5 writer) added to the manifest (50 fixtures: 16 legacy, 34 current).

**Results (same build, 32 MiB blocks, 4T, `--ref`, Blood v0.0.28).**

| Corpus | v5 container | v6 container | Delta | v6 bits/base | Decoded SHA-256 |
|---|---:|---:|---:|---:|---|
| `demo_tumor.bam` | 92,390,658 | **91,470,017** | -920,641 (-0.9965%) | 3.2596 | `a1258890…` = v5 |
| `demo_normal.bam` | 41,968,443 | **41,563,780** | -404,663 (-0.9642%) | 3.4250 | `656f95f8…` = v5 |
| `demo.bam` | 30,354,470 | **30,126,526** | -227,944 (-0.7509%) | 3.3742 | `cdb6ed56…` = v5 |

Section breakdown: tumor AUX_MM 902,745 -> **5,834 B** (raw 70,960 B; token kinds `{0:13525,
2:1465}`, 0 exceptions; 1,119 cross-block kind-2 primaries: block 0 has 272, block 11 has
735), AUX_STRUCT 36,996 -> 13,266 B, other sections unchanged; normal AUX_MM 472,663 ->
80,196 B (raw 524,711; `{0:7154, 1:373, 2:115}`), AUX_STRUCT 14,549 -> 2,353 B; demo AUX_MM
267,627 B (raw 2,611,180; `{0:3781, 1:2132, 2:719}`), AUX_STRUCT 7,222 B. Headers observed:
`C+h?`, `C+m?`. Exception strings are stored raw (matching the S5/sim raw-exception
projection); delta-coded exceptions would have projected ~63.7 KB normal / ~217.8 KB demo
LZMA but were not implemented.

**Encode/decode timings and RSS** (`/usr/bin/time -l`, threads 4, shared host with ambient
load ~10–87; wall times inflated/variable, user CPU is the like-for-like comparison):

| Corpus | v5 enc real/user/RSS | v6 enc real/user/RSS | v5 dec real/user/RSS | v6 dec real/user/RSS |
|---|---|---|---|---|
| tumor | 141.56 s / 519.53 s / 1,543,733,248 B | 196.18 s / 596.63 s / 1,591,541,760 B | 345.30 s / 1,333.93 s / 816,742,400 B | 352.35 s / 1,359.44 s / 800,899,072 B |
| normal | 85.71 s / 253.65 s / 1,058,242,560 B | 177.88 s / 264.20 s / 1,032,175,616 B | 300.31 s / 1,149.39 s / 434,339,840 B | 307.88 s / 1,184.25 s / 424,443,904 B |
| demo | 71.03 s / 237.42 s / 2,214,264,832 B | 127.93 s / 242.82 s / 1,870,364,672 B | 445.98 s / 1,107.41 s / 835,977,216 B | 528.54 s / 1,124.21 s / 824,688,640 B |

User CPU: encode +2.3% demo / +4.2% normal / +14.8% tumor; decode +1.5% / +3.0% / +1.9%.
RSS: encode -15.5% / -2.5% / +3.1%; decode -1.4% / -2.3% / -1.9%. New binary decoding the v5
demo container: SHA `cdb6ed56…`, 536.32 s real / 1,230.02 s user / 844,496,896 B RSS.

**Verification.** Full `dec` piped to `shasum -a 256` (no decompressed BAM written to disk)
matches v5 on all three corpora. Old reader (`ontzip-base`, v5 build sha256 `8494d77e…`) on
`tumor.v6.ontz`: `verify` exit 1 (`ok: 0 failed: 12 ... first_error: invalid: bam2 container
decode failed`), `dec` exit 1 (`codec error: CodecError.Invalid { reason: bam2 container decode
failed }`), no crash. Legacy conformance 50/50 (new `bamz5` fixture decoded at 1T/4T by the v6
reader; v4/v3/v2 fixtures unchanged). Multi-block v6 with cross-block MM (`v6b_1024.ontz`, 11
blocks): `verify` 11/11, `info --deep` payloads_verified=true, `get-block` 0..10 concatenated
equals full decode (7,188 B), `bam2sam` records match `samtools view`, `index build` works.
MM6 corruption: 11 mutations (bad magic/version/header count/header len/meta kind/meta len/
exception len/header id/primary out of range/truncated section, plus compressed-blob flip)
all clean exit-1 errors on single-block `v6b_100000.ontz` and multi-block `v6b_1024.ontz`,
and 5/5 on the 12-block LZMA tumor container (`magic`, `meta_kind`, `prim_oob`, `trunc_sec`,
`blob_flip`), each `ontzip: codec error: CodecError.Invalid { reason: bam2 container decode
failed }`, no crash/hang. Encoder determinism: 1T and 4T encodes byte-identical (`small_mm2.bam`
block-size 1024 sha256 `d5ded3c2…`; Blood test asserts 1T==4T). Tumor 12-block verification: `verify --ref chr20.fna tumor.v6.ontz` passed **12/12 blocks**,
raw_bytes 382,070,490, elapsed 423,676 ms (`ok: true`), and the full decode SHA-256 matched v5
(`a1258890…`). Tumor `bam2sam`/`get-block` on the 12-block container were not completed:
standalone block decode re-decodes cross-block primary blocks single-threaded (block 0 has 272
cross-block primaries, block 11 has 735), making it O(container) per block; the mechanism is
verified on the 11-block `v6b_1024.ontz` (blocks 9/10 have cross-block kind-2 primaries;
`get-block` concat == full decode 7,188 B; `bam2sam` matches `samtools view`; `index build`
works), and multi-block random-access optimization was Wave 8E scope, not a v6 regression (fixed in Wave 8E below).

**Tests and gates.** `tests/bam_tests.blood` v6 model/CLI roundtrip updated; new `bamz v6
aux_mm predict v5 legacy corruption and determinism` test (cross-block kind-2 primary,
exception, 1T/4T determinism, v5 fixture decode, AUX_MM mutation and truncation clean errors);
`tests/legacy_compat_tests.blood`, `tests/platform_tests.blood`, and `src/io.blood` selftest
compat assertions updated for v6 current / v5 legacy. Gates: `blood check` ok; `blood lint` 0
findings (1 pre-existing advice); `blood test --timeout 120` **288/288** (287 + 1 net new test; with corpora
hardlinks); `blood build -o build/ontzip` -> **11,400,195 B** sha256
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

**Root cause.** `open_archive` read metadata lengths/counts (member path/codec/ref/needed-contig strings, chunk-id list count, chunk/block table counts, kind 6/7 recipe length, ref contig counts, header meta offsets/lengths) and indexed into the metadata buffer without first proving the bytes were present or the values were in range; `take_varint` also accepted unbounded varints. A valid CRC over crafted metadata reached unchecked slices.

**Fix (`src/corpus/archive.blood`, `src/corpus/extract.blood`, `src/corpus/util.blood`, `src/corpus/fastq_bam.blood`).** Added bounds-checked metadata readers (`meta_need`, `take_u16/u32/u64/take_str/take_hash32`, hardened `take_varint` with 5-byte/35-bit cap → `metadata varint truncated`/`metadata varint too large`), header guards (`meta_off ≥ 96`, `meta_comp_len ≤ meta_raw_len×2 + 1 MiB`, no u64 overflow), version-specific chunk-id decode checks (v1 `nch×4`, v2 varints), v2 chunk-id range validation `v ∈ [0, 8,589,934,590]` → Invalid, ref member index and contig offset/length checks against ref member `raw_size`, v1/v2 chunk-table and block-table byte-length checks, block table entry validation (`codec ≤ 2`, `raw_len > 0`, `comp_len ≤ raw_len`, `raw_len ≤ 268,435,456`, `raw_len ≤ block_size + max_chunk + 65536`, `data_off ∈ [96, meta_off]`, `comp_len ≤ meta_off − data_off`), and member chunk-sum/content-size checks. Recipe/extract range paths were also bounds-checked (gzip/BGZF template/trailer, BGZF block `raw_len ≤ 65536`/`comp_len ≤ 65510`, exception payload offsets, FASTA recipe contig/seq lengths, BFQ recipe lengths, ONTZ+BGZF range recipe blocks, BAM-FASTQ raw length); `read_exact_at` reads incrementally (1 MiB chunks) instead of preallocating attacker-controlled sizes. Valid archives' bytes and extraction output are unchanged (v1/v2 tiny archives deterministic and byte-identical; legacy v1 fixture verify OK 2/2; 4-member v2 tiny archive 3,013 B `1bbb0bf7…` deterministic).

**Regression tests.** `tests/corpus_tests.blood` adds 4 tests (292 total): `corpus ontc metadata oob bounds and valid tiny archive` (v2 tiny archive valid extract + crafted rlen 100000/0x7FFFFFFF, path/codec/ref/nnc/ncstr lengths, nch count, chunk-id varint, chunk table lengths, block rawlen/complen/codec, ref member/contig OOB, counts huge, content_size mismatch, truncations at each field, header meta_off/comp_len/raw_len huge; plus kind 7 CRAM recipe length/truncation and valid byte-identical extract), `corpus ontc kind 6 recipe oob bounds and valid roundtrip` (BFQ1 kind 6/recipe 4 tiny archive valid extract + recipe length 100000/0x7FFFFFFF/0xFFFFFFFF, truncation, BFQ rawlen/order OOB), `corpus malformed gzip and bgzf recipe length fields fail cleanly` (extended: gzip/BGZF recipe length/truncation/trailer/template/exception/rawlen/complen OOB, extract and range), and `corpus ontc v1 metadata oob bounds` (legacy v1 fixture 17,750 B: valid open, recipe/path/codec/ref/nnc/nch/chunk/block/content/truncation/header OOB all clean Invalid); `corpus ontz bgzf recipe range extraction` also crafts ONTZ+BGZF range recipe template/nblocks/rawlen/complen/exception truncation OOB. Red-team `experiments/redteam-wave4/tools/platform_test.py` now parses ONTC v1/v2 metadata (zstd/LZMA, varint chunk ids, v2 chunk table) and crafts OOB metadata cases for both v2 tiny archives and the v1 fixture; `ontc_cram_recipe` probe reports `oob=74` crafted cases, all clean fail (exit 1, no 101/trap).

**Gates (final build on `8090544`).** `blood check` ok; `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice in `src/cram/cram.blood:113`); `blood test --timeout 120` **292/292**; `blood build -o build/ontzip` → **11,400,195 B** sha256 `efd16408cebbcbd145ea090cd476869b64ad370133da761f0333be3b41137d12`; `./build/ontzip selftest` **34/34**; `python3 tools/legacy_conformance.py --bin build/ontzip` **50/50** (16 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}` refreshed for `efd16408…`); `make linux` → **11,768,160 B** static x86-64 ELF sha256 `0cea52fc3a243cf0807c20b7242ab75ddd465603c8395d94b9a95906835e3ccd`. Red-team suites refreshed on `efd16408…` (counts in `docs/REDTEAM_WAVE4.md` §13.9): `serious_total=0`, platform **32/32** with `ontc_cram_recipe` `oob=74` all clean fail, corrupt/fuzz/stream/cross_version/audit clean. H2e repro script `ontc_metadata_oob_repro.py` predates ONTC v2 metadata (v1 layout/zstd only): on the pre-rebase build it reproduced exit 101 on `c1a2d3e` and exit 1 on the fix; on `8090544` v2 archives it cannot parse LZMA/v2 metadata, and the v2-aware platform probe plus the legacy v1 fixture test cover both layouts. 16-member Wave 7C archive is not present on disk (not re-verified; ONTC writer bytes unchanged).

## Wave 8E — BAM2 multi-block random access fix + SF clean errors (2026-12-31)

Base `origin/main` `5d81d69` (Wave 8F ONTC metadata OOB bounds checks on `8090544` = Wave 8C BAMZ v6 on Wave 8D + Wave 8A FST2 + Wave 7C H2e + Wave 8R; Blood v0.0.28). Decoder-only fix: encoder output bytes are unchanged. Decoder-only A/B: current build vs clean base `8090544` build (`be044e7e…`) produce byte-identical v6 containers on both v5 raw fixtures (`--codec bam2 --threads 2 --block-size 1024 --index`): `legacy_v5_gdedup.raw.bam` 2,280 B sha256 `b41339d7a804d10495123dd8e4a74664cdab244ffe27d2943b7ca50f4cc7c9d9`; `legacy_v5_auxdup.raw.bam` 1,613 B sha256 `fb76a3e101275e143a69998139495aa2d1f9c20f404d69266affbb57f157c936`.

**Root causes and fixes (`src/ffi/bamz2.c`).**
1. **v5 AUX delta self-append use-after-free** (`aux_decode_block`): delta-coded MM (flag 4), ML
   (flag 1), and MD (flag 1) entries took `v = store.p + off` and then appended `v` into the
   same `Buf`; `buf_putn` reallocation invalidated `v`. Added `buf_append_self(Buf*, off, n)`
   (bounds check, reserve, `memmove`, new offset) and removed the duplicate unsafe append.
   Reproduced with `tests/fixtures/bam2/legacy_v5_auxdup.ontz` (1,036 B sha256 `33c4201e…`,
   2 blocks, 4 records; raw 19,524 B sha256 `3e86b4df…`) and the real demo.bam slice.
2. **Cross-block dedup primaries decoded without the container dedup plan**
   (`bamz2_decode_block_global` / `bamz2_block_decode_global`): the primary-block decode loop
   now sets `g_gdedup = g.dedup_plan` / `g_gdedup_n = g.n_dedup` with save/restore, so a
   primary record's SEQ/QUAL are filled before the plan applies to the target block.
   Isolation on the v5-era tree: with only fix 1 and `g_gdedup = NULL`,
   `mix3_refchrM.ontz` index build fails `bam2 decode failed` and `get-block 5` fails while
   blocks 0–4 pass; synthetic 4-block `gd_iso4.bam` old binary fails block 3
   `CodecError.ChecksumMismatch` (fixed binary encodes/decodes raw 840/960/960/192; plan n=3
   rec1→prim0 flags2, rec4→prim9, rec14→prim5; block 1 primaries 2, block 3 primaries 1).
   Fixture `tests/fixtures/bam2/legacy_v5_gdedup.ontz` (2,273 B sha256 `8d13e427…`, 4 blocks,
   15 records; raw 2,952 B sha256 `bfb2e832…`).
3. **v6 MM6 cross-block primary dependencies** (`bamz2_block_primaries`): MM6 kind-2 tokens can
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

## Wave 8A2 — FST2 C decode kernel (2026-12-31)

Base main `75b04c9` (Wave 8B + Wave 8E + Wave 8F + Wave 8C BAMZ v6 + Wave 8D ONTC v3 + Wave 8A
FST2, Blood v0.0.28). Follow-up to Wave 8A: FST2 block format (`FST2` v1), encoder, container
bytes, CLI, registry and `--codec auto` defaults are unchanged. Only the decode hot path
changes: the Blood scalar decoder is replaced by `src/ffi/fst2_kernel.c` (new, 245 lines)
exposing `fst2_decode_chunk_c` and `fst2_decode_group4_c` (4-lane interleaved 64K-sample
chunks) with packed `FST2_SYMINFO` (base/eb/neg) and `fc` (`freq | (cum << 16)`) tables,
branchless rANS renormalisation (at-most-2-byte property), 32-bit extra-bit refill with a safe
fast path and a `noinline` bounds-checked slow path, and exact finish checks (`state ==
RANS_L`, stream/extra pointers at end, zero bit buffer). Return codes: 0 ok, 1 truncated
stream, 2 bad finish state, 3 output overflow, 4 stream bounds, 5 bad chunk descriptor;
`fst2_decode_error` maps 1/4 to `CodecError.Truncated`, 3/5/2 to `CodecError.Invalid`. The
Blood reference decoder stays reachable as `fst2.decode_into_ref` and is cross-checked by the
new test `fst2 c decode matches blood reference` (normal, headerless, readid-headerless, edge
residuals and chunked inputs).

**Wiring.** `src/signal/scm3.blood`: `@repr(C)` `Fst2Chunk` struct (`x0 i16, n/state/rlen/elen
u32, stream_off/extra_off/out_off u64, mean i32, stdq u16, pad u16`) and two methods
`fst2_decode_chunk` / `fst2_decode_group4` on the existing `shareable extern service ScmC`.
`package.blood`: both symbols and `src/ffi/fst2_kernel.c` added to `common.c_sources`.
`src/signal/fst2.blood`: local `ChunkDesc` removed (uses `Fst2Chunk`), `fc: Vec<u32>` built
alongside `freq`/`cum`/`dec`; `decode_into` dispatches to C (4-lane groups when four
consecutive descriptors share `n > 1`, else single-lane), `decode_into_ref` runs the Blood
reference path through the shared `decode_into_impl(use_c)`; `decode_chunk`/`lane_init`/
`decode_chunk4` take `Fst2Chunk`. No `std.Unsafe` added outside `src/ffi/`.

**Correctness.** All FST2 containers are byte-identical to Wave 8A/8C (plasmid_subset.ontr 8M
116,636,621 B sha256 `d2f3fee0e56ff8f545825d0d6e68bab089e6d4b8b59f23c9b0429f629ef389a3`,
signal_subset.ontr 8M 56,578,012 B sha256
`d4712f0b6efdd6c28886a6f663026c988736ab56169f67a4a9073db95b84009c`, plasmid_556.pod5 8M
516,167,464 B, chrom_acc_576.pod5 8M 231,325,124 B; 1M/2M/4M/16M/64M plasmid and 1M signal
also identical). Decoding Wave 8A containers with the new binary reproduces raw sha256
`1fb964ab…` (plasmid), `b647f6ca…` (signal), `342d303b…` (plasmid_556), `98e2130d…` (chrom)
and `verify` 20/20, 16/16, 91/91, 73/73. Old pre-Wave-8A reader (`build/ontzip` 11,333,923 B
`8494d77e…`) rejects FST2 cleanly (`CodecError.BadMagic`, `verify bad_magic`, `info` exit 0
`magic=FST2 ver=1 access=unknown`).

**Speed (shared host, load 3.1–4.3).** `bench --codec signal-fst2 --block-size 8M` (multi
thread dec): `plasmid_subset.ontr` 1T 392.1, 4T 1006.2, 8T **1291.9**, 12T **1320.7** MB/s
(Wave 8A 170.8 / 360.5 / 499.9 / 522.1; S13 prototype 194.8 / 661.9 / 1066.1 / 1174.1);
`signal_subset.ontr` 1T 243.5, 4T 846.8, 8T **1467.7**, 12T **1459.5** MB/s (Wave 8A 88.7 /
269.6 / 462.5 / 452.3). POD5 (`--codec pod5 --signal-mode fst2`, file-size MB/s): plasmid_556
1T 143.9, 4T 247.5, 8T 249.9 MB/s; chrom 1T 100.7, 4T 212.9, 8T 215.8 MB/s. Peak RSS: plasmid
339.0 MB at 8T, signal 194.7 MB, plasmid_556 973.6 MB, chrom 317.4 MB. Single-thread dec in
the same runs: plasmid 389.1–394.3 MB/s, signal 245.7–247.4 MB/s. Earlier runs under load
9.8–17.3 measured 832.4–1256.6 MB/s plasmid 8T and 820.0–1248.6 MB/s signal 8T (host
contention; user CPU per byte is stable). Same-window 8T comparisons (load 2.1–3.7): plasmid
SCM3 910.6 / SFSH 1998.4 MB/s; signal SCM3 1808.0 / SFSH 2673.1 MB/s; plasmid_556 SCM3 208.6 /
SFSH 335.7 MB/s; chrom SCM3 247.6 / SFSH 364.9 MB/s. Streaming `dec` (load 7.09): plasmid 1T
0.74 s (394.9 MB/s), 8T 0.73 s (400.3 MB/s); signal 1T 0.53 s (260.8 MB/s), 8T 0.20 s (691.0
MB/s); plasmid streaming 8T is capped at inflight 1 by header `block_size` 35,159,266 B
(pre-existing spine behavior for all codecs), while `bench` parallel decode exercises the
kernel.

**Decision.** The C kernel reaches the 1 GB/s-class target on ONTR at 8T/12T (1291.9 / 1467.7
MB/s at 8T, 1320.7 / 1459.5 at 12T; 1.1–1.2× the S13 prototype's plasmid numbers). FST2
remains slower than SFSH 8T decode on every corpus and 0.48–0.94% larger than SCM3 8M; SCM3
8T also beats FST2 on signal/chrom, so `--codec auto` stays unchanged (`signal-fast`/SFSH on
ONTR, `pod5`/SCM3 on POD5).

**Gates.** `blood check` ok; `blood lint` 0 findings (1 pre-existing advice); `blood test
--timeout 120` **299/299**; `build/ontzip` **11,416,851 B** sha256
`49109b2a4155f52f1822a61768068fed51ca3e305f5639ecfbedd683d95b4900`; `selftest` 34/34;
`make linux` **11,781,856 B** static x86-64 ELF sha256
`97b5583b64df34c6279f433919cc5941994415cd4a63c9f883ca2882ce19ae39`; legacy conformance
**50/50** (16 legacy, 34 current; refreshed for `49109b2a…`). Full conformance matrix and
red-team suites were not re-run for Wave 8A2 at the time (latest were Wave 7C H2e on `8494d77e…`). Superseded by the H2f verification on `fd59bc10…` and the Wave 9 H2g final verification on `79bc926c…` (68 experiments / 129 entries, 0 failures; red-team 0 serious; see `docs/REDTEAM_WAVE4.md` §13.11). Full
evidence: `docs/BENCHMARKS.md` Wave 8A2, `docs/EXPERIMENTS.md` Wave 8A2.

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

Goal: FQZ10 (`--codec fastq-nn`, FQZ9 magic/version) gm24631 4T encode/decode >= 4.0 MB/s
(`fqz9-speed` 3.52 -> 4.0) with byte-identical containers and decoded output. Branch
`wave9a` on `00d814e` (rebased onto Wave 9D/9E `735bc81`), Blood v0.0.28. Final build
`build/ontzip` **11,466,707 B** sha256
`dd5668874784ed156192cd3388d41a45a423f6f7a1584b8475b767591a283a5f`;
`build/ontzip-linux` **11,817,248 B** sha256
`266258c0e6ec46635fd84741af50b0ac529406d7620585af3d1e4619a85d960e`.

**Result.** Full gm24631 (246,637,171 raw B, 123,012,560 bases, 3,886 reads), 4T,
`ONTZIP_SPLIT=1`: encode **56.642 s = 4.354 MB/s** (load 2.87 -> 5.88; user 311.01 s, sys
0.52 s; RSS 1,670,070,272 B), container **76,417,107 B** sha256
`30bbdffca3db96a054f73c56bf391b7d99bf7c81fa74c724a9e164e90ee3838a` = byte-identical to
baseline `ontzip-base` (`fd59bc10…`); decode **59.969 s = 4.113 MB/s** (load 5.88 -> 7.38;
user 324.72 s, sys 0.59 s; RSS 1,599,045,632 B), decoded sha256
`417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74` = raw gm FASTQ.
`fqz9-speed` recorded 3.52 -> 4.11 MB/s (decode). gm200 slice: encode 3.981 s = 3.782 MB/s,
decode 4.260 s = 3.535 MB/s; container `f85b07f2…` (5,033,608 B) and decoded `e282f9d8…`
identical to baseline. zymo: encode 181.766 s = 3.916 MB/s (container 155,009,073 B sha
`547c9b03…`), decode 225.450 s = 3.157 MB/s (decoded `4fb5bda6…` = raw). 16S: encode
200.963 s = 5.171 MB/s (container 270,169,721 B sha `e2e2e5da…`), decode 211.816 s =
4.906 MB/s (decoded `d8ea3349…` = raw). zymo/16S ran under load 8-14.7 (sibling crew
workloads); their full containers are byte-identical to baseline `ontzip-base` (baseline
encode 233.044 s = 3.054 MB/s zymo, 295.435 s = 3.518 MB/s 16S), as are gm full and the
small split-path slices.

**Implementation.**

- `src/ffi/smix2_kernel.c` + `src/ffi/smix2_tables.h`: bit-exact scalar C port of the Blood
  SMix2 sequence coder (19-context logistic mixer, count limit 28, Laplace-1 prior, mixer
  shift 12, APM update shift 6, 3:1 blend, 32-bit range coder), prefetching and quad 8-byte
  loads, no architecture intrinsics. Exposed through the existing `ZstdC` service as
  `smix2_encode_raw_c`, `smix2_buf_len`, `smix2_buf_copy`, `smix2_buf_free`,
  `smix2_decode_raw_c`; `src/fastq/cons_smix.blood` adds `encode_seq_smix2_state_raw_c` /
  `decode_seq_smix2_state_raw_c`; `src/fastq/cons_seq.blood` adds
  `seq_sec_is_smix2`, `decode_seq_sec_smix2`, `decode_seq_sec_smix2_into`; `nn_codec.blood`
  uses the C encode/decode for FQZ10 SMIX2 sections. FQZ5 and legacy FQZ9 sections keep the
  Blood reference (`encode_seq_smix2_state_raw_ref`, `decode_seq_smix2_state_raw_ref`).
  No new extern service; `ZstdC` is only required where fastq-nn already required it.
- `src/ffi/rc.h`: `rc_decode_freq_20` uses branchless 64-bit binary lifting (optional step
  128 when n > 128, then 64..1; clamped indices; exact 64-bit multiply).
- `src/ffi/fqz9_qual.c`: `logits_to_freq` uses NEON vector max, vectorized `di`
  (`vcvtq_s32_f32`, clamp 0..EXP_TABLE_N-1), 4-way unrolled w-sum and 4-way prefix-sum
  freq/cum with branchless kmax selection (bit-exact; 200k-case harness 0 mismatches).
- `src/ffi/fast_split.h`: packed 4-row-group transposed W0_qual/W0_seq/W1 layouts and
  by-element SDOT kernels `l0_qual_t_{256,288,320}`, `l0_seq_t_*`, `l0_192_t`,
  `l0_qual_t_main128_*` (rows 0..127, two 64-row passes), `l0_qual_t_tail64_*` (rows
  128..191), vectorized `relu_quant8_vecs`; old row-major kernels retained. Model shape
  check: `dsp`/`dqp` must be in {256,288,320}; otherwise `fast_model_init` returns shape
  mismatch and the unsplit path is used.
- `src/ffi/fqz9_qual.c` split pipeline: `SplitRing` helper state machine services tail64
  requests (`req`/`done` release/acquire, 256-relax spin then condvar wait), produces
  sequence entries via `seq_compute` + `build_x_seq` + transposed `l0_seq_t_dispatch`
  bounded to `head - req_seen < 2`, skips zero-length reads, and signals `cond_data` when
  main waits. Main runs main128, waits for `done`, copies 64 tail outputs, then `l0_192_t`
  + `out_rows8_192` + `logits_to_freq` + range coder. Gate `split_should_use(T)` =
  `load + 2T <= online CPUs` with `ONTZIP_SPLIT=1/0` override; split path only when
  `fast_model_init` succeeds (so `fm.split` implies `t_ok`). Zero-length FASTQ reads are
  rejected by the parser in both baseline and new builds; helper zero-read skip is
  defensive.

**Correctness and gates.** Container bytes unchanged: gm full 76,417,107 B `30bbdffc…`,
gm200 5,033,608 B `f85b07f2…`, one.fastq `4cbed8ef…`, three.fastq `fbae457e…` all match
baseline; decoded gm `417e1b94…`, gm200 `e282f9d8…`, zymo `4fb5bda6…`, 16S `d8ea3349…`
match raw. New test `smix2 C kernel matches Blood reference` cross-checks encode bytes,
decoded syms, and N exceptions. `blood check` ok; `blood lint` 0 findings (1 pre-existing
advice); `blood test --timeout 120` **300/300**; `selftest` **34/34**; legacy conformance
**50/50** (16 legacy, 34 current; `docs/conformance/legacy_fixtures.{json,md}` refreshed
for `dd566887…` at 2026-12-31T10:33:07Z); `make linux` ok (11,817,248 B, `266258c0…`).
x86-64 compiles the scalar C kernel; NEON code is `#if defined(__ARM_NEON)` guarded; C
sources clean under `clang -fsyntax-only -Wall -Wextra`. Shared-host caveat: sibling crew
threads caused load swings 1.55-14.66; full gm run was load 2.87 -> 5.88 (encode) /
5.88 -> 7.38 (decode), and no quiet-window repeat was possible. Rejected experiments (SME
SMOPA slower, transposed output slower, x2/v3 load variants no gain) are recorded in
`docs/EXPERIMENTS.md` Wave 9A.

## Wave 9B — BAMZ v6 SME decode worker policy (2026-12-31)

Decoder-only implementation note (no format change; payloads and encoder bytes are unchanged).
`bamz2_container_decode` on SME hosts now runs two batch workers when a container has at most
16 blocks (`nw = min(nt, 2)`), each worker batching up to 16 block columns per GEMM pass;
containers with more than 16 blocks keep `nt` workers. Two workers halve the per-step SME GEMM
passes for the 12-block tumor container (2 batches of 6 columns vs 4 batches of 3) with
byte-identical output; the non-SME scalar/x86-64 path is untouched. Full-tumor 4T decode
improves from 350.61 s to 311.87 s (1.2251 MB/s raw BAM, decoded SHA-256 `a1258890...`);
normal 293.62 -> 212.10 s; demo 241.16 -> 181.34 s. Final rebased build `79bc926c...`
(11,466,707 B; gates `blood test` 300/300, legacy conformance 50/50, `selftest` 34/34,
`make linux` 11,817,248 B `4d847616...`) re-verified on `demo_tumor.bam`: 314.19 s / 614.96 s user / 3.76 s sys / 679,936,000 B RSS / 4.961 T instructions / 1.985 T cycles / 1.2160 MB/s raw BAM (SHA `a1258890...`; load 2.45 -> 4.25; 1.116x vs back-to-back baseline 350.61 s).
Shared-batch row-split teams were byte-identical but slower on the full tumor container and
are not part of the format or the build; measurements and rejected variants are in
`docs/EXPERIMENTS.md` Wave 9B and `docs/BENCHMARKS.md` Wave 9B.

## Wave 9 H2g — final verification on main `c420996` (2026-12-31)

Final Wave 9 verification pass on `origin/main` `c420996` (Wave 9A FQZ10 speed on `735bc81` +
Wave 9B BAMZ v6 SME decode two-worker batch policy on `2266bb9` + Wave 9C competitor baselines +
Wave 9D Python API + Wave 9E release readiness, on Wave 8 H2f `00d814e`; Blood v0.0.28).
Final binaries: `build/ontzip` **11,466,707 B** sha256
`79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`;
`build/ontzip-linux` **11,817,248 B** static x86-64 ELF sha256
`4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52` (identical on the h2g
worktree and the fast-forwarded main checkout).

- **Gates:** `blood check` ok; `blood lint` 0 findings (1 pre-existing `swappable_str_params`
  advice on `ontzip.cram.recipe_rebuild_file`); `blood test --timeout 120` **300/300**;
  `./build/ontzip selftest` **34/34**; legacy conformance **50/50** (16 legacy, 34 current;
  `docs/conformance/legacy_fixtures.{json,md}` refreshed for `79bc926c…`); Python API
  `python3 -m unittest discover -s python/tests -v` **16/16**; `make linux` ok.
- **Full conformance matrix** (5 balanced queues, `tools/conformance.py --wave2 --timeout
  21600`, 2026-12-31T19:38:30Z–2026-12-31T20:58:12Z, merged 2026-12-31T21:01:41Z): **68
  experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped**, every
  entry `build_sha256=79bc926c…`; **1,909/1,909 edge-case checks** and **66/66 extra checks**
  pass; all 128 H2f entry sizes and decoded SHA-256 values are byte-identical, plus the new
  `sig-speed2` experiment (signal 56,055,846 B, 9/9 edges; `sig-edge` bench rebuilt on the new
  tree, 56,221,896 B). `integrated-cli-bam2-1t` / `integrated-cli-bam2-ref-1t` excluded as in
  H2e/H2f; the 31 skipped entries are the 25 skipped experiment directories + 6 integrated
  modules without encode/decode pairs.
- **Red-team suites fresh on `79bc926c…`** (`run_wave4.py` + `audit_probe.py`,
  2026-12-31T19:40:17Z–2026-12-31T19:54:09Z, 832.3 s; gates 19:40:17Z–19:40:19Z,
  `wave4_summary.json` `generated_at` 2026-12-31T19:53:10Z): `serious_total=0` — corrupt 16/16
  codecs, 28,616 cases (28,566 clean_fail, 50 accepted_invalid bam2); fuzz 21 targets, 1,856
  cases (1,280 file + 576 payload); stream 22/22; cross_version 47/47 (21 legacy); platform
  33/33 (`bamz6_mm6`, `ontc_cram_recipe` `oob=74`); audit 39 probes, 38 ok / 1 info / 0
  defects. Counts identical to H2f (`fd59bc10…`); see `docs/REDTEAM_WAVE4.md` §13.11.
- **x86-64 Linux runtime verification:** GitHub Actions `ubuntu-latest` run
  [53027258651](https://github.com/Timmy6942025/ontzip/actions/runs/53027258651) (2026-12-31,
  on the workflow commit on top of `c420996`): asset sha256 `4d847616…` OK, `ELF 64-bit LSB
  executable, x86-64, statically linked, stripped`, selftest 34/34, corpus selftest OK, legacy
  conformance 50/50 (16 legacy, 34 current), 9 byte-exact round-trips (signal-scm3, fastq,
  fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2). Release `linux-verify-20261230` updated
  (Revision 5).
- **Key sizes re-reproduced on `79bc926c…`:** 16-member ONTC v2 archive **1,588,552,216 B**
  sha256 `41e44ef4c367e4e01fd233cacf56c720fee0c07359d7a07369632b6af9d70357` (16 members, 3 refs,
  174,357 chunks, 212 blocks; metadata raw 1,958,086 / comp 533,326; chunks unique
  1,773,881,375 / referenced 1,838,645,814 / dedup 64,764,439; create 2182.70 s real / 4159.46 s
  user / 39.27 s sys, max RSS 2,078,326,784 B; 2026-12-31T19:49:11Z–20:25:34Z); FST2
  plasmid_subset 8M 116,636,621 B `d2f3fee0…`, signal_subset 56,578,012 B `d4712f0b…`,
  plasmid_556 516,167,464 B, chrom_acc_576 231,325,124 B; BAMZ v6 `bam2 --ref` tumor
  91,470,017 B / normal 41,563,780 B / demo 30,126,526 B (decoded raw BAM `a1258890…` /
  `656f95f8…` / `cdb6ed56…`); FQZ10 76,417,107 / 155,009,073 / 270,169,721 B; VCF4 20,601,834 B;
  SF v3 plasmid_v3 498,773,529 B `8146a4c7…`. All match the H2f sizes.
- **Docs:** all verification docs refreshed to `c420996` / `79bc926c…` / `4d847616…` / 300/300 /
  legacy 50/50 (conformance results/leaderboard/README, red-team §13.11, results, benchmarks,
  SPEC, platform, experiments, release notes, changelog, quickstart); discrepancy tracker
  updated (D1/D7/D19/D20/D26 verified on `c420996` / `79bc926c…`).

## Wave 10C — ONTC create/verify speed + streaming range decode RSS (2027-01-01)

**Final Wave 10 H2h state (2027-01-01, `5b95cba`):** after rebasing onto Wave 10D and the
docs/workflow commits, the final candidate build is `build/ontzip` 11,533,043 B sha256
`bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432` / `build/ontzip-linux`
11,903,328 B sha256 `2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef`; it
passes 304/304 tests, selftest 34/34, legacy conformance 50/50, full conformance matrix
(68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, 1,909/1,909 edge cases, 66/66 extra checks; all 129 H2g entries byte-identical), red-team 0 serious, 16-member ONTC
archive re-create/verify/ranges and Linux run 53068715636. The Wave 10C timings below were
measured on the pre-rebase build (`2a4c93d8…`); the rebased final build re-verified
byte-identical archive and range outputs.

- **Parallel ONTC block compression (archive bytes unchanged):** `ChunkStore` stages raw blocks
  in `pending` (`flush_block` moves the filled block buffer to a fresh buffer and increments
  `n_blocks`); `drain_pending` compresses up to `batch_cap = clamp(opts.threads, 1, 8)` blocks
  with `std.tasks.par_map` over `compress_block` (sequential loop when `batch_cap <= 1` or one
  pending block), then appends the 24-byte block-table entries and payloads in original block
  order and updates `data_off`/`total_blocks_raw`/`total_blocks_comp`; RAW blocks write the
  original pending bytes. Compression selection per block is unchanged (zstd-1 probe, zstd
  level, optional LZMA, keep smaller with `comp_len < raw_len`; raw when probe <1%
  compressibility), so archives are byte-identical to the sequential writer. `encode_spec`
  drains the final batch after the last `flush_block`. Test "corpus parallel block compression
  byte identical" asserts threads=1 and threads=4 archives are byte-identical.
- **Streaming range decode for ONTZ+BGZF VCF/BED:** `vcf.stream.decode_container_range_mem(data,
  lo, hi)` and `bed.stream.decode_container_range_mem(data, lo, hi)` return `(decoded_slice,
  total_logical_len)`. They validate container header, block magic/sequence, raw-length limits,
  payload bounds, footer/entries when `FLAG_INDEX` is set (total length, entry count and every
  entry field) or trailing bytes/no footer otherwise, then decode only blocks overlapping
  `[lo, hi)`. BED blocks are self-contained; VCF4 blocks whose payload byte 5 has
  `FLAG_STREAM_MODEL` also replay their stream predecessor chain (`seq - VCF_STREAMS`, step 8)
  back to a non-dependent block or the first block of the stream, using a per-stream `Models`
  pool (`decode_frame_with`); BED uses `decode_frame`. Only the overlap slices are appended to
  the output (`Bytes` initial capacity capped at 1 MiB); `hi == lo` returns empty after
  validation. `extract_range_ontz_bgzf` reassembles the container, checks full container
  SHA-256/size and recipe bounds, calls the range decoder for VCF/BED, checks
  `rd_total == m.logical_size` and slice length, and rebuilds only requested BGZF blocks from
  the recipe. BAM/BAM2 ONTZ+BGZF range keeps the temp-file full decode path (residual limit).
- **Verify scheduling/cache:** `verify_all` partitions members into heavy fastq-nn
  (`CODEC_ONTZ`, codec `fastq-nn`, `logical_size >= 268,435,456`), BAM lane (`CODEC_ONTZ`
  codec `bam`/`bam2`/`cram`, or `CODEC_CHUNKS` outer recipe `RECIPE_CRAM`/`RECIPE_BAM_FASTQ`),
  and light lane. Heavy members run sequentially first with a fresh `BamDecCache`; then two
  forks run the BAM lane (serial, shared cache) and light lane concurrently, sending
  `VerifyDone` over a capacity-64 channel; main prints OK/FAIL in member index order and keeps
  exit semantics. `extract_member_cached` accepts a `BamDecCache`; `extract_ontz` caches the
  decoded BAM path for BAM/BAM2 ONTZ+BGZF members; `extract_cram_recipe` reuses it only after
  `cached_bam_valid` (streaming SHA-256 + size) and still validates the CRAM member container;
  `cleanup_bam_cache` removes cached temp files via defer. `Pod5C`, `FmtC`, `FsxC` are marked
  `shareable extern service` for fork use; decode/extract needs no longer include
  `std.sys.Env` (signal-sf stdin temp file uses `/tmp/ontzip-sf-stdin-<pid>-<ns>.ontz` with
  defer unlink; caveat outside macOS/Linux).

## Wave 11A — fix four disclosed observations (2027-01-01)

Fixes the four pre-existing observations disclosed by Wave 10 H2h (`docs/REDTEAM_WAVE4.md`
§13.12) on the v1.0.1 candidate. No container format, codec payload, or encoder output bytes
change for valid inputs. `build/ontzip` **11,549,683 B** sha256
`86315f1268ad8a4cce855f4ceef63480299fade1ef091decf5cf83ea9a9fe524`.

- **ONTC BGZF recipe range validation (`src/corpus/extract.blood`).** `validate_bgzf_recipe_meta`
  validates recipe bounds (`tlen == 16`, `2 + tlen + 4` header, per-block 12 B entry and
  `comp_len` exception payload), `comp_id` in `{0,1,2}` (`COMP_ZLIB`, `COMP_LD`, `COMP_EXC`),
  `sum(raw_len) == logical_size`, and `sum(comp_len + 26) == raw_size`. It is called in the
  `CODEC_CHUNKS` BGZF branch of `extract_range` (recipe range path) and in
  `extract_range_ontz_bgzf` (ONTZ+BGZF VCF/BED/BAM range path). `verify_exc_payload` inflates
  `COMP_EXC` payloads with `inflate_raw` and requires the result to match the raw block in both
  range loops. `bgzf_process_block` also rejects unknown `comp_id` values so `corpus
  verify`/`extract` and `corpus range` agree on malformed recipes. Crafted recipes such as
  `n_blocks=0` or `comp_len - 8` now return exit 1 (`bgzf recipe content size mismatch`,
  `bgzf recipe output size mismatch`, `bad bgzf recipe block`, `bgzf exception payload
  mismatch`) instead of rc 0 with empty/wrong bytes; valid archives still range byte-exact.
- **`.oidx` sidecar v3 container binding (`src/platform/index.blood`).** `INDEX_VERSION=3`,
  `INDEX_HEADER_LEN=128` (v2's 96 B header plus 32-byte container SHA-256 at offset 96),
  `RecordIndex.container_sha256`; `build_record_index*` hashes the container with
  `ontzip.corpus.ffi.sha256_file` (new `CorpusC` effect on the builder and validation
  functions). `validate_record_index` checks container size (`sidecar container size
  mismatch`), block count for block-indexed formats (`sidecar block count mismatch`; skipped
  for FQZ9/FAST5/SLOW5 whose sidecar block table is logical chunks/inner blocks), block size
  (`sidecar block size mismatch`), and for v3 the container SHA-256 (`sidecar container sha256
  mismatch`). `validate_sidecar_file` applies the same checks to an existing sidecar before
  FQZ5 checkpoint attachment in `Reader.open_with_index`; a missing sidecar path is ignored as
  before. CLI `get-record`/`get-read`/`get-region`/`bench-random`/`index build` and
  `lib/capi.blood`/`platform/api.blood` callers validate the loaded sidecar. v1/v2 sidecars
  remain readable and are validated by container size, block size, and block count.
- **VCF gzip/BGZF prefix > `--block-size` (`src/vcf/stream.blood`).** `VcfIn.next_block` calls
  `fill_raw(bs + 1)` when the raw buffer is empty or mode is still undetected (`mode == 0`),
  so gzip/BGZF mode detection runs even when the gzip prefix is larger than the block size.
  Repro on a 67,151 B gzip VCF (378,629 B raw, 10,000 records) with `enc --codec vcf
  --block-size 16384`: 39,925 B container (9.484x, 24 blocks), `dec` byte-exact to raw VCF,
  `verify` 24/24; the BGZF variant (72,265 B) `corpus create --codec-block-size 16384`
  verifies OK and `corpus range` exits 0.
- **`--help` `--threads N` (`src/io.blood`).** `print_usage` lists `[--threads N]` on `index
  build`, `get-block`, `get-range`, `get-record`, `get-read`, `get-region`, and `bam2sam`.
- **Tests/probes.** New/updated tests: `tests/vcf_tests.blood` "vcf gzip prefix larger than
  block size roundtrip"; `tests/platform_v2_tests.blood` "platform v2 sidecar container
  binding" (cross-container rejection, own sidecar, tampered SHA resealed CRC, legacy v2
  compatibility) and sidecar version expectations 2 → 3; `tests/platform_tests.blood`
  `--threads N` help assertions on all 7 commands; `tests/corpus_tests.blood` ONTC BGZF range
  test extended with `n_blocks=0` and reduced `comp_len` recipes. Red-team:
  `platform_test.py` `ontc_stream_range` adds `recipe_nblocks0` / `recipe_b0_complen_minus8`
  mutations and `bamz_random_access` adds cross-container sidecar cases (`sidecar_bind=2`,
  `side_sha_flip_resealed`, `side_legacy_v2`); `audit_probe.py` adds `help_threads_flags`
  and `vcf_gzip_prefix_block_size`.

## Wave 14B — BAMZ v6 default block size and SME batch worker policy (2027-01-01)

Base `origin/main` `3e25cad` (Wave 14A FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e`
on Wave 13C `b87af1e` on H2i-verified `8e58609`; Blood v0.0.28). No ONTZ v1 container, B4 container, payload magic/version, model, or codec ID
changes.

- **Default block size:** BAMZ v6 (`--codec bam2`, codec ID 7, payload `BAMZ` version 6) now
  defaults to **6 MiB** (`DEFAULT_BAM2_BLOCK = 6_291_456` in `src/bam/v2.blood`). The ONTZ
  file header stores `block_size` per container (valid 1024..67,108,864); B4 blocks carry no
  block size and the decoder's `raw_len <= block_size + 4 MiB` bound for record-aligned
  blocks is unchanged. `effective_block_size(requested, explicit)` honors an explicit
  `--block-size` verbatim and returns 6 MiB only for the unset generic 8 MiB request; an
  explicit `--block-size 8M` is 8 MiB, `--block-size 32M` reproduces the historical 32 MiB
  containers byte-for-byte, and `--profile max`/`archive` explicitly select 32 MiB. BAMZ v1
  (`--codec bam`) keeps the 32 MiB default (`DEFAULT_BAM_BLOCK = 33_554_432` mapped from the
  generic 8 MiB default); VCF4/BEDZ defaults are unchanged. ONTC BAM2 members follow the 6 MiB
  default unless the manifest sets `--codec-block-size`.
- **SME decode batch workers:** `bamz2_container_decode` (SME batch path, `src/ffi/bamz2.c`)
  uses `nw = clamp(ceil(nblocks / 16), 2, nt)` workers (at least two, at most `nt`, one worker
  per 16-block batch). Each worker runs one 16-lane SMOPA pass per batch step; this keeps
  batches full and avoids sparse extra workers multiplying SMOPA work. Output bytes are
  independent of the worker count; non-SME (x86-64) path unchanged.
- **Compatibility:** old readers (`999bfd1d…`) decode new 6 MiB containers byte-exactly; the
  new reader decodes old 32 MiB containers byte-exactly; legacy BAMZ v2–v5 fixtures remain
  decodable (legacy conformance 50/50). Measurements on the final build (`demo_tumor.bam` 382,070,490 B raw): 6 MiB default 62 blocks, 91,593,234 B (+123,217 B / +0.1347% vs 32 MiB), 4T decode 164.81 s (2.318 MB/s) vs 338.38 s at 32 MiB (2.05× wall, 3.758 T vs 4.956 T instructions, 1.786 T vs 2.087 T cycles); 12T decode 135.07 s (2.829 MB/s) vs 321.91 s (2.38× wall, 1.637 T vs 2.006 T cycles). `demo_normal.bam`: 41,653,647 B (+89,867 B / +0.2162%), 4T/12T decode 85.89/86.08 s vs 210.15/211.42 s at 32 MiB (2.45× wall, 1.672 T vs 2.947 T instructions). `demo.bam`: 30,208,111 B (+81,585 B / +0.2708%), 4T/12T decode 68.39/68.32 s vs 188.88/166.41 s (2.44–2.76× wall, 1.220 T vs 2.319 T instructions). Full tables in `docs/BENCHMARKS.md`, `docs/EXPERIMENTS.md` Wave 14B, `docs/RESULTS.md`.

## Wave 15D — structured FASTQ header codec + structured BLOW5 metadata (2027-01-02)

Base `84b3046` (Wave 15B ONTC DNA-CM2 on H2k `27519fc` on Wave 15A `ed36be50`; Blood v0.0.28).
No ONTZ v1 container or codec ID changes; payload changes are FQZ9 header-section flags
(v1/v2/v3) and B5Z2/B5Z3 inner version byte 4.

- **FQZ10 no-ref heterogeneous UUID headers + structured header codec
  (`src/fastq/cons_hdr_codec.blood`, `src/fastq/cons_hdr.blood`, `src/fastq/cons_codec.blood`,
  `src/fastq/codec.blood`, `src/fastq/nn_codec.blood`).** The FQZ9 header section flags byte is
  bit 0 all-plus (`+` lines exactly `+`), bit 1 tokenized (legacy decode-only), bit 2
  structured typed-column, bit 3 raw-zstd UUID-header fallback; exactly one of bits 1/2/3 is
  set. Old readers reject unknown flag bits (`CodecError.Invalid { reason: fastq header }` for
  no-ref FQZ10; `fastq-nn header` on v3); new readers decode all four layouts. The encoder
  computes structured for single-schema UUID-headered records and tokenized for legacy-shaped
  headers, keeps the smaller (ties keep tokenized, preserving legacy fixtures byte-identically),
  and falls back to raw-zstd when every header is `@<uuid36>` optionally followed by ` key=value`
  tokens; non-UUID headers still fail (`fastq-nn header`). FQZ10 no-ref now encodes
  heterogeneous UUID-headered FASTQ (`hg002_r1041_pass_61.fastq`: two key schemas) that
  previously failed with `CodecError.Invalid { reason: fastq-nn header }`.
- **Structured header layout (format v1):** flags u8; varint n_reads; varint k_keys; k keys
  (varint len + bytes); UUID column; sequence lengths; per key column; plus lines if not
  all-plus (n × varint len + bytes). UUID column: u8 mode 1 = packed 122-bit UUIDs (version
  nibble 4 and variant 2 implied, bitstream MSB-first) + varint n_exc + n_exc × (varint delta
  from previous exception, u8 `(version_nibble << 2) | variant_bits`), or mode 0 = raw 16-byte
  UUIDs; encoder picks packed when packed size + exceptions < 16·n. Sequence lengths: u8 method
  0 bitpack (u64 min LE, u8 bit width, packed LSB-first values), 1 LZMA_Alone, 2 zstd-19 (1/2:
  u8 width 2/4, varint raw_len, varint comp_len, comp). Column payload = u8 method + varint
  payload_len + payload: 0 CONST (varint len + bytes); 1 EQ_UUID (value equals record UUID, no
  payload); 2 EQ_UUID_EXC (varint n_eq + n_eq × (varint delta + 16-byte UUID)); 3 UUID (UUID
  column layout); 4 INT (u8 submethod: 0 bitpack [u64 min, u8 bw, packed]; 1/2 column
  LZMA/zstd [u8 width 2/4/8, varint raw_len, varint comp_len, comp]; 3/4 seqdelta LZMA/zstd
  [u64 first, zigzag varint deltas]; 5/6 ctxdelta LZMA/zstd [key `read` when key `ch` is all
  integers: zigzag delta against the previous value in the same channel context; decoder
  resolves in a second pass since `read` precedes `ch`]); 5 TS (u8 submethod 0 zstd / 1 LZMA;
  u64 first epoch seconds; u8 frac_len + frac; u8 tz_len + tz; varint raw_len, varint comp_len,
  compressed zigzag delta varints; requires shared frac/tz and canonical
  `YYYY-MM-DDTHH:MM:SS` validated via days_from_civil/civil_from_days); 6 DICT_RLE (varint nd,
  dict entries, varint n_runs, runs of varint index + varint run length); 7 DICT_BITPACK
  (varint nd, dict entries, packed indices with bw = bits_for(nd-1)); 8 RAW (n × varint len +
  bytes). Decoder validates flags/methods/lengths, rebuilds `@key=value\t...` header lines,
  checks the reconstructed byte count equals `raw_len`, and rejects truncation/trailing bytes.
- **Raw-zstd UUID-header layout (flag bit 3):** varint n_reads; u64 min seq_len LE; u8 bw;
  packed seq_lens; varint raw_header_len; varint zstd_len; zstd-19 frame of `@header\n` lines;
  plus lines if not all-plus. Encoder requires every header to be a 36-char lowercase UUID
  (optional ` key=value` tokens). FQZ9 v3 mode 0 uses this same header section; v3 mode 1
  remains the legacy zstd raw-header fallback for non-UUID headers (Wave 15A archives decode
  unchanged).
- **Structured BLOW5 metadata (`src/slow5/meta.blood`, `src/slow5/codec.blood`,
  `src/slow5/stream.blood`, `src/platform/index.blood`, `src/platform/registry.blood`).**
  B5Z2/B5Z3 inner version byte 4 keeps the 80-byte header layout and field offsets;
  `meta_raw_len` is still the uncompressed mode-framed metadata length, while the meta section
  (`meta_comp_len` bytes) is the structured metadata blob instead of a zstd frame. The encoder
  compares the structured blob against `zstd_best2(12,19)` of `meta_raw` and writes version 4
  only when structured is strictly smaller; otherwise it writes version 2 (B5Z2) / version 3
  (B5Z3) byte-identically. Structured encoding applies only when every record is mode 0 and
  matches the slow5 binary schema: prefix 82 bytes (u16 rid_len=36, lowercase 36-char UUID,
  u32 read_group constant across records, f64 digitisation, f64 offset, f64 range, f64
  sampling_rate, u64 len_field), suffix 30+ch_len bytes (u8 end_reason, u64 ch_len, canonical
  decimal channel_number of ch_len digits, f64 median_before, u32 read_number, u8 start_mux,
  u64 start_time); mode 1/2/3 records, non-UUID ids, varying read_group, or non-canonical
  channel strings fall back to version 2/3. Structured blob format 1: u8 fmt=1; u64 n_records
  LE; UUID column (same packed/exceptions or raw layout); f64 columns digitisation, range,
  sampling_rate, u32 read_group LE, offset, median_before (the last after the int/enum columns),
  each as u8 tag 0 const8 (8 raw bytes) / 1 LZMA_Alone / 2 zstd-19 (1/2: varint raw_len = 8·n,
  varint comp_len, comp) preserving IEEE-754 bits exactly; int columns len_field, read_number
  (u32 bit pattern), start_mux, start_time, channel_number, each varint payload_len + payload
  (u8 submethod 0 bitpack / 1 col LZMA / 2 col zstd / 3 seqdelta LZMA / 4 seqdelta zstd, same
  payload layouts as FASTQ INT 0..4); enum end_reason column (u8 n_uniq 1..256, n_uniq bytes,
  varint bit_len, packed indices). The decoder validates bounds/lengths/trailing bytes and
  rebuilds `meta_raw` byte-exactly, failing cleanly (`bad slow5 metadata` / `slow5 meta`) on
  corruption. Readers accept versions 2/3/4 for both magics; registry adds `B5Z2` v4 and
  `B5Z3` v4 MagicDefs. Old readers reject version 4 cleanly (platform header parser
  `BadVersion { version: 4 }`; CLI `dec`/`verify` stream path rejects the structured meta
  section, no output written). New readers decode old version 2/3 B5Z2/B5Z3 containers
  byte-exactly (UHR B5Z2 v2 baseline decodes to the same SHA-256).
- **Compatibility:** old binary `846289b7…` rejects new structured FQZ10 containers (`dec`
  rc 1, `CodecError.Invalid { reason: fastq header }`, no output) and new B5Z2 v4 containers
  (`dec` rc 1 `Unknown frame descriptor`, `verify` `ok: false inner decode failed`); old
  readers decode all legacy tokenized FQZ10 and B5Z v2/v3 fixtures unchanged (legacy
  conformance 50/50). New build `36f29713…` (11,931,395 B).
- **Measurements (build `36f29713…`, 11,931,395 B; 4T; host load noted in
  `docs/EXPERIMENTS.md`):** hg002 no-ref FQZ10 10,782,077 → **4,930,925 B** (1 block; container
  SHA-256 `4a2abe82…`; hdr 8,299 B flags 9 = all-plus + raw-zstd; seq 1,132,795; qual
  3,451,396; model 338,296; decoded SHA-256 `03a16671…` = source; enc 1.739 s at load 20–36
  pre-rebase, 14.7 s at load 106 on final build). gm FQZ10 default (SME T=128, 4T, stdin via
  `gzip -dc`): 76,418,655 → **76,398,740 B** (−19,915 B; container SHA-256 `3388a7a9…`; hdr
  85,923 B flags 5 = all-plus + structured; seq 25,036,097; qual 50,937,707; model 338,296;
  decoded SHA-256 `417e1b94…` = source; enc 90.406 s, 239.68 s user, 1,479,540,736 B RSS; dec
  116.721 s; combined final build 36f29713… reproduces the same container bytes
  (`3388a7a9…`), enc 105.436 s / 246.05 s user / 1.18 s sys / 1,389,690,880 B RSS at
  load 20–30). zymo FQZ10 model `models/zymo_fast2_dim2n_h192_all.bin` (4T, stdin via
  `gzip -dc`): 155,010,632 → **153,543,279 B** (−1,467,353 B; container SHA-256 `5b1a8619…`;
  hdr 3,819,032 B flags 5; seq 11,387,122; qual 138,011,217; model 324,611; decoded SHA-256
  `4fb5bda6…` = source; enc 317.905 s, 636.36 s user, 2,569,060,352 B RSS; dec 182.324 s). 16S
  FQZ10 model `models/16s_fast2x2_h192_all.bin` (4T): 270,171,281 → **269,986,436 B**
  (−184,845 B; container SHA-256 `d4bf00d4…`; hdr 5,628,342 B flags 5; seq 30,994,521;
  qual 233,041,090; model 320,290; decoded SHA-256 `d8ea3349…` = source; enc 505.822 s real /
  956.89 s user / 7.94 s sys / 3,166,617,600 B RSS at host load ~90). v2 gm (`--random-access
  --threads 4`): 77,933,887 → **77,919,792 B** (−14,095 B; container SHA-256 `92f50c0c…`;
  10 blocks; decoded SHA-256 `417e1b94…` = source; enc 407.438 s real / 749.87 s user / 4.64 s
  sys / 1,387,544,576 B RSS at host load 25–44). Non-SME canonical (`ONTZIP_SME=0`) derived from the same header delta:
  gm 76,417,107 → 76,397,192 B; zymo 155,009,073 → 153,541,720 B; 16S 269,984,876 B; v2
  unchanged 77,919,792 B (v2 uses no SME split). UHR BLOW5 B5Z2 (UHR fastq input, default
  `--codec blow5`, 4T): 655,761,223 → **655,480,870 B** (−280,353 B; inner version 4, 79
  blocks; container SHA-256 `cd018f27…`; hdr 1,969 B; hdr_comp 1,017 B; meta_raw 2,372,611 B;
  meta_comp 587,080 B vs 867,433 B zstd baseline; decoded SHA-256 `bce9ba28…` = source; enc
  564.1 s real / 422.9 s user / 1,165,180,928 B RSS; dec 88.3 s). UHR BLOW5 B5Z3
  (`--codec blow5-sf --model models/model_uhr_fast64.sfm --sf-lr 0.003 --sf-bias-mode 15`,
  4T): 644,903,446 → **644,623,093 B** (−280,353 B; container SHA-256 `0100f14a…`; inner
  B5Z3 v4, 77 blocks; meta_comp 587,080 B; decoded SHA-256 `bce9ba28…` = source; enc
  1,220.526 s real / 1,426.07 s user / 12.88 s sys / 1,218,379,776 B RSS at host load
  18–60; dec 309.582 s real / 746.21 s user / 3.93 s sys / 406,093,824 B RSS at host load
  20–30).

**H2k final verification (`c4fa0a4` = `e7b0d4c` merged onto Wave 15B H2k `9b1933f`, build
`36f29713…`).** 16-member archive re-created on `36f29713…`: **1,583,113,580 B** sha256 `dd90b38b1cfef6217117ce8a44263426776c2a1c323907141c86157f0fe8995` (16 members, 3 refs, 174,254 chunks, 211 blocks: 150 raw, 33 zstd, 0 LZMA, 28 DNA-CM2; meta_raw 1,957,547 / meta_comp 533,113), verify OK 16/16; −666,517 B vs Wave 15B H2k 1,583,780,097 B `f06553d5…`, −1,031,574 B vs baseline H2j 1,584,145,154 B `d3d94ace…`. Member content deltas vs 15B: zymo 155,011,420 → 153,544,067 B (−1,467,353), UHR 644,903,446 → 644,623,093 B (−280,353), all other 14 members unchanged including plasmid_basecalls (recipe 0 `fastq-cons`, 3,658,610 B, 318 chunks); total member content −1,747,706 B, with ONTC block repacking after the chunk-boundary shifts (212 → 211 blocks, zstd 34 → 33, raw-block bytes +7,743,579, zstd raw bytes −9,491,285, zstd comp −8,409,714, DNA-CM2 totals identical) offsetting +1,081,571 B so the realized archive delta is −666,517 B (blocks −666,135, meta_comp −382, meta_raw −934). Old 15A `55fbf510…`/H2j `846289b7…` reject codec-4 cleanly (`corpus: invalid: bad block table entry`, rc 1, no output); old 15B `ff280bc8…` rejects zymo (`fastq header`) and UHR (`Unknown frame descriptor`) on verify/extract (rc 1, 0-byte output) while extracting chr20/plasmid byte-exactly; new binary decodes old 15B archive members (zymo `4dd14919…`, UHR `bce9ba28…`, plasmid `bc957505…`, chr20 `0ff3eab7…`, demo.fasta `50c15bd3…`) and baseline H2j chr20/demo.fasta byte-exactly; new archive extracts SHA = source; routed range checks 12/12 VCF/BED + 8/8 BAM + 6/6 malformed requests rejected cleanly + 7/7 full extracts SHA = source pass. H2k conformance also measured `fastq-cons` (FQZ5)
containers shrinking via the shared structured header section: gm 81,856,090 → 81,837,569 B,
16s 304,824,907 → 304,722,400 B, zymo 168,120,059 → 166,825,140 B (decoded SHA-256 unchanged).
Full conformance matrix fresh on `36f29713…`: 70 experiments / 135 entries / 25 corpora, 0
failures, 0 skipped, 2,011/2,011 edges, 72/72 extra
checks, every entry `build_sha256=36f29713…`, all 135 Wave 15B entries present with identical
decoded SHA-256 and only 12 container sizes reduced — 4 FQZ10 no-ref, 2 UHR BLOW5, 6 fastq-cons 1t/4t from the shared structured header section; other 123 containers byte-identical. Red-team fresh on `36f29713…`: corrupt 16
codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21
legacy), platform 43/43 probe results (new `fqz10_structured`: flags 5/9/5, 34 crafted
mutations clean_fail, old-15B rejection, old tokenized/v3 decode; new `blow5_meta_v4`: B5Z2
and B5Z3 v4, 4/4 v2 fallbacks byte-identical to old 15B, 27 crafted mutations clean_fail,
old-15B rejection, old v2 decode), audit 47 ok / 1 info, `serious_total=0`. Gates on
`36f29713…`: `blood check` ok, `blood lint` 0 findings + 1 pre-existing advice, `blood test
--timeout 120` 328/328 (0 failures, 0 skipped, 0 timeouts, 92 s, host load 2.7–5.8), selftest
34/34, legacy conformance 50/50, Python 46/46, `make lib-test` 13/13, `make linux` ok; Linux
Actions run 53282123462 (head `de7f521d`, asset `0fdccaf2…` OK).
