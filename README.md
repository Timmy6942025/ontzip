# ONTZ — Oxford Nanopore Genomic Compression Engine

ONTZ is a standalone, lossless compression suite for Oxford Nanopore Technologies (ONT) data,
written in [Blood](https://github.com/anomalyco/blood) v0.0.28. It compresses raw signal
(POD5/ONTR/FAST5/SLOW5/BLOW5), basecalled reads (FASTQ), aligned reads (BAM/SAM/CRAM), variants
(VCF), BED intervals (BED/BED.gz), and Parquet-shaped tables into a seekable, checksummed
streaming container.

> **ONTZ v1.0.1 released 2027-01-01 (tag `v1.0.1` = `e85df74`; binaries `999bfd1d…` / `cc915742…`) — `main` `c4fa0a4` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A/15B/15D changes.** New here? Start with
> [docs/QUICKSTART.md](docs/QUICKSTART.md) for copy-paste commands with expected sizes and
> SHA-256 hashes, [docs/RELEASE_NOTES_v1.0.1.md](docs/RELEASE_NOTES_v1.0.1.md) for the v1.0.1
> changes, [docs/RELEASE_NOTES_v1.0.0.md](docs/RELEASE_NOTES_v1.0.0.md) for the v1.0.0 release,
> and [CHANGELOG.md](CHANGELOG.md) for the full history.
> Wave 15D H2k verification build hashes: macOS arm64 `build/ontzip` 11,931,395 B sha256
> `36f29713…`; static x86-64 Linux `build/ontzip-linux` 12,276,832 B sha256 `0fdccaf2…`
> (verified on GitHub Actions run 53282123462). The v1.0.1 release build remains `999bfd1d…` /
> `cc915742…` (run 53097702144); the v1.0.0 release build remains `79bc926c…` / `4d847616…`
> (run 53027258651). Current `main` (`c4fa0a4`, Wave 15D H2k docs) carries the post-v1.0.1
> Wave 13A fixes (range overflow usage error, `--help` flags, BAM range empty/clamp fast path + parallel
> reference decode, BAM2 subset-header ref fix), Wave 14A FQZ10 SME batch-16 quality MLP path
> (T=128 default on SME hosts, canonical T=4 with `ONTZIP_SME=0`), Wave 14B BAMZ v6 6 MiB
> default block size + SME batch worker policy, Wave 15A FQZ9 v3 reference-relative `fastq-nn`
> (`--ref`/`--paf`), Wave 15B ONTC DNA-CM2 block codec (`BLOCK_DNA_CM2 = 4`), and Wave 15D
> structured FASTQ header codec + structured BLOW5 metadata (FQZ10/FQZ9 header flags bit 2/3,
> B5Z2/B5Z3 inner version 4); the Wave 15D H2k pass is the full verification reference (gates
> 328/328, conformance, red-team, re-created 16-member archive 1,583,113,580 B
> `dd90b38b…`, Linux runtime, refreshed QUICKSTART).

Every result below is lossless (SHA-256 verified) and measured on public ONT Open Data corpora
on the same host (Apple M4 Pro, 12 cores, 24 GB RAM, macOS arm64). Full tables, commands,
baselines, and rejected experiments are in [docs/BENCHMARKS.md](docs/BENCHMARKS.md),
[docs/RESULTS.md](docs/RESULTS.md), and [docs/EXPERIMENTS.md](docs/EXPERIMENTS.md).

**Current build (Wave 15D H2k final verification on `main` `c4fa0a4` = structured FASTQ header codec (FQZ10/FQZ9 header flags bit 2 typed-column, bit 3 raw-zstd UUID-header fallback) + structured BLOW5 metadata (B5Z2/B5Z3 inner version 4) (`e7b0d4c` merged onto Wave 15B H2k `9b1933f`) on Wave 15B ONTC DNA-CM2 block codec `BLOCK_DNA_CM2 = 4` (`84b3046` merged onto Wave 15A H2k `161ed44`) on Wave 15A FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28)**: `build/ontzip` **11,931,395 B** sha256 `36f2971395984dd69923bf89773ddffb3e762b020ce139ae5e174db5d0138237`, `build/ontzip-linux` **12,276,832 B** static x86-64 ELF sha256 `0fdccaf2ab829de85d5ffd9db3f94d6e555a625c7796a6b2666c15ede82e3271`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **328/328** (0 failures, 0 skipped, 0 timeouts, 92 s, host load 2.7–5.8; 328 tests = 322 Wave 15B + 6 Wave 15D), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `36f29713…`), Python **46/46** (3.090 s; 25 skipped without pod5 corpus), `make lib-test` 13/13 (`build/libontzip.dylib` 10,467,404 B `1f9c13fb…`, `build/libontzip.a` 15,462,400 B `8c3152e9…`), `make linux` ok. Adds FQZ9/FQZ10 header-section flags bit 2 structured typed-column (legacy tokenized bit 1 decode-only) and bit 3 raw-zstd UUID-header fallback: FQZ10 no-ref now encodes heterogeneous UUID-headered FASTQ (hg002 10,782,077 → 4,930,925 B), sizes gm 76,418,655 → **76,398,740 B** (−19,915 B), zymo 155,010,632 → **153,543,279 B** (−1,467,353 B), 16S 270,171,281 → **269,986,436 B** (−184,845 B), v2 gm 77,933,887 → **77,919,792 B** (−14,095 B); FQZ9 v3 mode 0 uses the same header section. Adds structured BLOW5 metadata (B5Z2/B5Z3 inner version 4, typed-column format 1, emitted only when strictly smaller than `zstd_best2(12,19)` of `meta_raw`, else version 2/3 byte-identically): UHR B5Z2 655,761,223 → **655,480,870 B** (−280,353 B), UHR B5Z3 644,903,446 → **644,623,093 B** (−280,353 B). 16-member archive re-created on the combined build: **1,583,113,580 B** sha256 `dd90b38b1cfef6217117cce8a44263426776c2a1c323907141c86157f0fe8995` (174,254 chunks, 211 blocks: 150 raw, 33 zstd, 0 LZMA, 28 DNA-CM2; −666,517 B (−0.0421%) vs Wave 15B H2k 1,583,780,097 B `f06553d5…`, −1,031,574 B (−0.0651%) vs baseline 1,584,145,154 B `d3d94ace…`); verify OK 16/16; plasmid_basecalls routing unchanged (`fastq-cons`); old binaries reject new payload formats cleanly (`fastq header` / `Unknown frame descriptor`), new binary decodes old 15B and baseline H2j archives byte-exactly. Full conformance matrix fresh on `36f29713…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T09:54:01Z–2027-01-02T12:21:06Z, merged 2027-01-02T12:34:47Z, host load 1.9–8.0 at window boundaries, spikes to 17–51 during concurrent archive/range checks, load-confounded): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=36f29713…`; all 135 Wave 15B entries present with identical decoded SHA-256, and only 12 container sizes reduced — the four FQZ10 no-ref entries (gm 76,418,655 → 76,398,740 B, zymo 155,010,632 → 153,543,279 B, 16S 270,171,281 → 269,986,436 B, v2 gm 77,933,887 → 77,919,792 B), the two UHR BLOW5 entries (B5Z3 644,903,446 → 644,623,093 B, B5Z2 655,761,223 → 655,480,870 B), and the six fastq-cons 1t/4t entries from the same shared structured header section (gm 81,856,090 → 81,837,569 B, 16s 304,824,907 → 304,722,400 B, zymo 168,120,059 → 166,825,140 B); all other 123 containers byte-identical, all 135 decoded SHA-256 values identical to Wave 15B H2k; see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `36f29713…` (2027-01-02T09:38:33Z–2027-01-02T09:47:46Z, 553 s, host load 1.6–2.9; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **43/43** probe results (41 Wave 15B probes + new `fqz10_structured` and `blow5_meta_v4` probes: 34 + 27 crafted mutations → 61 clean_fail / 0 accepted / 0 crash, flag bits 2/3 and v3 structured, B5Z2/B5Z3 v4 metadata, v2 fallback byte-identical 4/4, old-15B-binary rejection, old tokenized/v2/v3 archive decode), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.19). x86-64 Linux runtime verified on GitHub Actions run 53282123462 (head `de7f521d`, asset sha256 `0fdccaf2…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 63.3 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A/15B/15D changes).

**Earlier build (Wave 15B H2k final verification on `main` `1fb261e` = ONTC DNA-CM2 block codec `BLOCK_DNA_CM2 = 4` (`84b3046` merged onto Wave 15A H2k `161ed44`) on Wave 15A FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28)**: `build/ontzip` **11,782,275 B** sha256 `ff280bc80a7b5d3647b9e5174e55ab88f2c9c853855f7f5bfa9adf92f8a571f3`, `build/ontzip-linux` **12,141,856 B** static x86-64 ELF sha256 `ea16cc2beeb3727cb610a5c8d1552a4fb8852d33c0eea9cb7bb7eeba5b5f5a59`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **322/322** (0 failures, 0 timeouts, 86 s, host load 2.5–4.9; 322 tests = 317 base + 4 Wave 15A + 1 Wave 15B), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `ff280bc8…`), Python **46/46** (3.114 s; 25 skipped without pod5 corpus), `make lib-test` 13/13 (`build/libontzip.dylib` 10,285,676 B `35453c8a…`, `build/libontzip.a` 15,133,896 B `4d89b63d…`), `make linux` ok. Adds append-only ONTC v2 block codec `BLOCK_DNA_CM2 = 4` (`src/ffi/dnacm.c`) for DNA/FASTA candidate blocks ≥1 MiB (`DNA_CM2_MIN_BLOCK = 1_048_576`), a port of the B4 `cm_dna` context-mixing model (mask-aware skipnon, 3 logistic mixers, 2 APM/SSE stages, `hbits24`, 16/24-mer verified match model) with `DNA2_MAX_INFLIGHT = 2` (pthread gate; ~1.75 GB for two 873 MB model instances); codec 3 retained for <1 MiB candidates and old archives; old readers reject codec 4 cleanly (`corpus: invalid: bad block table entry`). 28 DNA blocks 50,827,639 → **50,462,587 B** (−365,052 B, −0.7182%), 1.737034 → 1.724558 bits/ACGT, all 28 smaller; 2-member FASTA archive 50,856,226 → **50,491,347 B** (−364,879 B, −0.7175%). 16-member archive re-created on the combined build: **1,583,780,097 B** sha256 `f06553d51c8909e81eb6616a64ce6fda468a4059391ecf5c9a19a2cdeb565d1b` (16 members, 3 refs, 174,436 chunks, 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM2; `blocks_comp` 1,583,246,506 B, metadata raw 1,958,481 / comp 533,495 B; −365,057 B vs baseline 1,584,145,154 B `d3d94ace…` = −365,052 B DNA blocks + −5 B metadata comp; 184 non-DNA block payloads byte-identical, metadata prefix before block table identical; create 910.34 s real / 3,472.54 user / 11.56 sys, max RSS 4,182,261,760 B; verify OK 16/16 768.80 s / 2,557.40 user / 5.87 sys, max RSS 3,253,960,704 B; old 15A binary `55fbf510…` rejects it cleanly; new binary decodes the baseline H2j codec-3 archive byte-exactly). Block-layout trade-off measured (single-block persistence rejected: 5.55×/4.05× create wall, 7.8× range latency, ~1 GB/stream RSS); default stays 8 MiB per-block codec 4. Full conformance matrix fresh on `ff280bc8…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T06:01:24Z–2027-01-02T09:01:05Z, merged 2027-01-02T09:13:32Z, host load 2.7–59 (2.67 at start, 2.81 at end; brief 59 spike at 08:16 from concurrent host activity, typical 3–20)): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=ff280bc8…`; all 135 Wave 15A/H2j entries present with identical decoded SHA-256 and identical container sizes (Wave 15B changes only ONTC block-codec selection for DNA blocks ≥1 MiB; conformance fixtures use no large ONTC DNA blocks); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `ff280bc8…` (2027-01-02T06:50:32Z–2027-01-02T07:02:56Z, 744 s, host load 4.8–8.3; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **41/41** probe results (40 Wave 15A probes + new `ontc_dna_cm2` probe: mixed codec-4/codec-3 archive, pure codec-4, small codec-3, `--no-dna-cm`, 7 valid ranges, 43 crafted payload/metadata/truncation mutations → 38 clean_fail / 5 accepted_valid / 0 mixed / 0 silent corruption, old-15A-binary rejection, old codec-3 archive decode/creation), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.18). x86-64 Linux runtime verified on GitHub Actions run 53266818886 (head `9cb42cd`, asset sha256 `ea16cc2b…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 53.5 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A/15B changes).

**Earlier build (Wave 15A H2k final verification on `main` `27519fc` = FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, append-only archive version 3; on Wave 13+14 H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-02, Blood v0.0.28)**: `build/ontzip` **11,765,619 B** sha256 `55fbf510e275a1bf88653fcc3a290c2bf6b5155476c9e9bb4747475ec9c0ba36`, `build/ontzip-linux` **12,128,800 B** static x86-64 ELF sha256 `5b7ac6100e0726183ff3a015a7243d6f878bd148bcb3e802ab9b35ae6c7dd628`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test` **321/321** effectively (318 passed + 3 timeouts at `--timeout 120`, 240 s for the SME test, host load 30–37; the 3 timeouts — SME at 240 s and two `platform v2 bam2 real multi-block random access` tests at 120 s — all pass standalone at higher timeouts: SME 561 s at load 31–53, bam2 63 s and 24 s; 0 assertion failures), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `55fbf510…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,285,676 B `981be663…`, `build/libontzip.a` 15,119,360 B `4d973b51…`), `make linux` ok. Full conformance matrix fresh on `55fbf510…` (2 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-02T02:11:28Z–2027-01-02T05:26:50Z, merged 2027-01-02T05:39:17Z, host load 2.5–113 (peak from the concurrent 8T/4T conformance decoders; the device was offline 02:38–02:49 and 03:06–03:36, pausing the run)): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=55fbf510…`; all 135 H2j entries present with identical decoded SHA-256 and identical container sizes (no default changes; FQZ9 v3 is opt-in via `--ref`/`--paf`); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `55fbf510…` (2027-01-02T01:44:58Z–2027-01-02T02:09:54Z, 1,496 s, host load 11–52; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform **41/41** (40 previous + new `fqz9_v3_paf` probe with 46 checks: good round-trip/verify/info/index/get-record/get-range, bad/false/stale PAF and `*AA`/`*aa`, wrong/missing reference SHA/contig/length, container and archive mutations, flag rejections, old-binary rejection), audit 48 probes 47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.17). GRCh38 no-alt real-data verification (`GCA_000001405.15_GRCh38_no_alt_analysis_set.fna.gz` 872,949,833 B sha256 `fb4243eb…` → `.fna` 3,144,230,986 B sha256 `9cce8b92…`, 195 contigs; minimap2 2.31-r1302 `-x map-ont -t 4 -c --cs=short --secondary=no`; host load 12–52): gm24631 v3 **54,253,769 B** (7 blocks, 3.5285 b/base, -29.01% vs FQZ10 76,418,655 B; enc 71.69 s / dec 68.71 s, RSS 638,140,416 / 652,017,664 B) and hg002 v3 **4,146,680 B** (1 block, 6.1847 b/base; enc 13.74 s / dec 20.18 s, RSS 210,862,080 / 181,207,040 B), decoded SHA-256 = sources (`417e1b94…` / `03a16671…`), `verify` rc 0, `info --deep --ref` `payloads_verified=true`, `index build` 3,886 records, `get-record 100` / `get-range 1000000 4096` byte-exact; missing/wrong reference rejected cleanly (`reference required`/`reference open`/`SHA-256 mismatch`/`contig table mismatch`, rc 1, no output), old binary `846289b7…` rejects v3 (`BadVersion { version: 3 }`, no output; `verify` `bad_version`; `info --deep` `payloads_verified=false`), no-ref FQZ10 gm **76,418,655 B** `829aac1a…` byte-identical on old and new binaries. x86-64 Linux runtime verified on GitHub Actions run 53255358105 (head `66aa903`, asset sha256 `5b7ac610…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 56.0 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2k (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B/15A changes).

**Wave 15A (verified on `main` `27519fc` by H2k, 2027-01-02):** FQZ9 v3 reference-relative `fastq-nn` (`enc --codec fastq-nn --ref <ref.fa> --paf <reads.paf>`, external minimap2 ONT PAF with `cs:Z:` short tags, append-only archive version 3) cuts gm24631 to **54,253,769 B** (-29.01% vs FQZ10 76,418,655 B; 3.5285 bits/base, 7 blocks) and hg002 to **4,146,680 B** (6.1847 bits/base, 1 block) against GRCh38 no-alt (`.fna` 3,144,230,986 B sha256 `9cce8b92…`, 195 contigs); decoded SHA-256 matches the sources (`417e1b94…` / `03a16671…`). The H2k-fix commit `27519fc` (on `ed36be50`) loads/hashes the reference once and verifies every PAF `cs:Z:` match run and mismatch reference base against the actual reference, so false/stale match runs, wrong `*<ref>` bases, and identical-base `*AA`/`*aa` mismatches fail cleanly (`fastq-nn reference alignment PAF`, exit 1, no output file) instead of silently corrupting bases or hanging; valid-PAF output is byte-identical to `e0f74baa…` on the synthetic fixture. Decode/verify/info --deep/index/get-* require `--ref` (contig table + full-file SHA-256 verified; `.fai` auto-used if present); missing/wrong references fail cleanly; old binaries reject v3 (`CodecError.BadVersion { version: 3 }`); no-`--ref` FQZ10 output is byte-identical to the previous build (`829aac1a…`). H2k independently verified the build: gates, full conformance matrix (70 experiments / 135 entries, all container sizes and decoded SHA-256 identical to H2j), red-team (`serious_total=0`, platform 41/41 with the new `fqz9_v3_paf` probe), GRCh38 real-data re-run, and Linux Actions run 53255358105; see `docs/RESULTS.md` Wave 15A H2k and `docs/REDTEAM_WAVE4.md` §13.17.

**Wave 15B (verified on `main` `1fb261e` by H2k, 2027-01-02):** ONTC DNA-CM2 block codec (`BLOCK_DNA_CM2 = 4`, `src/ffi/dnacm.c`, a port of the B4 `cm_dna` context-mixing model) cuts the 28 DNA blocks of the 16-member archive from 50,827,639 B to **50,462,587 B** (−365,052 B, −0.7182%; 1.737034 → 1.724558 bits/ACGT) and the 2-member FASTA archive from 50,856,226 B to **50,491,347 B** (−364,879 B, −0.7175%); codec 4 is selected for DNA candidates ≥1 MiB (`DNA_CM2_MIN_BLOCK = 1_048_576`), codec 3 remains for <1 MiB candidates and old archives, and old readers reject codec-4 archives cleanly (`corpus: invalid: bad block table entry`). The 16-member archive re-created on the combined build is **1,583,780,097 B** sha256 `f06553d51c8909e81eb6616a64ce6fda468a4059391ecf5c9a19a2cdeb565d1b` (−365,057 B vs the H2j baseline 1,584,145,154 B `d3d94ace…`: −365,052 B DNA blocks + −5 B metadata comp; 212 blocks = 150 raw + 34 zstd + 28 DNA-CM2; 184 non-DNA payloads byte-identical; verify OK 16/16; old 15A binary rejects it cleanly; new binary decodes the baseline codec-3 archive byte-exactly). H2k independently verified the build: gates (322/322 blood tests, 0 timeouts), full conformance matrix (70 experiments / 135 entries, all container sizes and decoded SHA-256 identical to Wave 15A/H2j), red-team (`serious_total=0`, platform 41/41 probe results with the new `ontc_dna_cm2` probe), 16-member archive re-create, and Linux Actions run 53266818886; see `docs/RESULTS.md` Wave 15B H2k and `docs/REDTEAM_WAVE4.md` §13.18.

**Wave 15D (verified on `main` `c4fa0a4` by H2k, 2027-01-02):** structured FASTQ header codec (FQZ10/FQZ9 header flags bit 2 typed-column, bit 3 raw-zstd UUID-header fallback) and structured BLOW5 metadata (B5Z2/B5Z3 inner version 4, typed-column format 1, emitted only when strictly smaller than `zstd_best2(12,19)`, else version 2/3 byte-identically). FQZ10 no-ref now encodes heterogeneous UUID-headered hg002 (4,930,925 B) and cuts gm 76,418,655 → **76,398,740 B** (−19,915 B), zymo 155,010,632 → **153,543,279 B** (−1,467,353 B), 16S 270,171,281 → **269,986,436 B** (−184,845 B), v2 gm 77,933,887 → **77,919,792 B** (−14,095 B); UHR B5Z2 655,761,223 → **655,480,870 B** (−280,353 B) and UHR B5Z3 644,903,446 → **644,623,093 B** (−280,353 B); decoded SHA-256 = sources. H2k conformance also measured the shared structured header section shrinking `fastq-cons` (FQZ5) containers: gm 81,856,090 → 81,837,569 B, 16s 304,824,907 → 304,722,400 B, zymo 168,120,059 → 166,825,140 B (decoded SHA-256 unchanged). The 16-member archive re-created on the combined build is **1,583,113,580 B** sha256 `dd90b38b1cfef6217117cce8a44263426776c2a1c323907141c86157f0fe8995` (−666,517 B vs the Wave 15B archive `f06553d5…`, −1,031,574 B vs the H2j archive `d3d94ace…`; verify OK 16/16; plasmid_basecalls routing unchanged `fastq-cons`); old binaries reject new payload formats cleanly, new binary decodes old 15B and baseline H2j archives byte-exactly. H2k independently verified the build: gates (328/328 blood tests, 0 timeouts), full conformance matrix (70 experiments / 135 entries; all decoded SHA-256 identical to Wave 15B, only 12 container sizes reduced — 4 FQZ10 no-ref, 2 UHR BLOW5, 6 fastq-cons 1t/4t from the shared structured header section; other 123 containers byte-identical), red-team (`serious_total=0`, platform 43/43 probe results with new `fqz10_structured` and `blow5_meta_v4` probes), 16-member archive re-create, and Linux Actions run 53282123462; see `docs/RESULTS.md` Wave 15D H2k and `docs/REDTEAM_WAVE4.md` §13.19.

**Earlier build (Wave 13+14 H2j final verification on `main` `b2fbcf1` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; 2027-01-01, Blood v0.0.28):** `build/ontzip` **11,699,123 B** sha256 `846289b729788c7bd3bd551674852a62136b9c55204fed88bad6128104c350a6`, `build/ontzip-linux` **12,054,816 B** static x86-64 ELF sha256 `3b53e1e7cbbe81cee62d8e4af1e9c807d792b35d9b00bc794ae59f85c6f9ada3`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **317/317**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `846289b7…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`), `make linux` ok. Full conformance matrix fresh on `846289b7…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T12:18:57Z–14:36:14Z, merged 14:48:17Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped, **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=846289b7…`; all 135 H2i entries present with identical decoded SHA-256 and exactly the 15 expected container-size changes (12 `integrated-cli-bam2-*` entries: tumor +123,217 B, normal +89,867 B, demo +81,585 B; 3 `integrated-cli-fastq-nn-*` entries: gm +1,548 B, zymo +1,559 B, 16S +1,560 B) plus updated `expected_bytes`; see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `846289b7…` (2027-01-01T12:18:57Z–12:49:54Z, 1,857 s, host load 85–200 from sibling threads; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 40/40 (38 previous + new `fqz10_sme_batch`, `bamz6_default_block`), audit 48 probes 47 ok / 1 info / 0 defects (46 previous + new `bam2_default_block_size`, `fqz10_sme_roundtrip`; the two H2i `info` probes `help_no_dna_cm` and `corpus_range_overflow` are now `ok`; only pre-existing `auto_tiny_fastq` remains info; see `docs/REDTEAM_WAVE4.md` §13.16). Combined 16-member ONTC archive on the final tree **1,584,145,154 B** sha256 `d3d94ace3c9eea359dabf966dde0be81394705db385debe96ab174220523455d` (16 members, 3 refs, 174,436 chunks, 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM; create 1,983.18 s real / 3,950.88 user / 35.22 sys, max RSS 3,239,575,552 B; delta vs H2i archive 1,583,848,593 B `90715720…` = +296,561 B from the 6 MiB BAMZ and T=128 FQZ10 defaults). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **1,251.63 s real / 2,739.04 user / 23.03 sys, max RSS 2,240,888,832 B** (13:58:29Z→14:19:21Z). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 34.74 s real / 119.08 user / 1.11 sys / 1,468,661,760 B RSS at `--threads 12` and 111.04 s / 109.27 / 0.93 / 393,527,296 B at `--threads 1`; `chr20.fna` (65,518,244 B) 8.62 s / 30.64 / 0.35 / 1,466,531,840 B at 12T and 29.35 s / 28.80 / 0.26 / 393,969,664 B at 1T; SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12/12) and full extracts of all 4 routed members are byte-identical to source (0.23–1.10 s per range, 4.59–10.72 s full extracts); full extracts of the 3 BAM members stream to SHA-256 = source (`demo.bam` 180.33 s, `demo_normal.bam` 123.41 s, `demo_tumor.bam` 181.59 s at 12T). BAM partial ranges (Wave 13A path): 8/8 byte-identical vs source slices (23.27–56.74 s for non-empty ranges, 0.17 s for empty/clamp; load 7–17), bad requests fail cleanly rc=1–2. Old reader `999bfd1d…` reads the archive (`corpus info` rc=0), extracts the 6 MiB BAM2 `demo.bam` member byte-exactly (69,977,139 B `c48afe5d…` = source, 256.33 s at 12T), and rejects the new FQZ10 T=192 zymo member cleanly (rc=1 `corpus: invalid: decode failed ... fastq-nn quality decode`); Wave 13A/14A readers also read `corpus info` rc=0. Feature verification on `846289b7…`: Wave 13A `corpus range` overflow → rc=2 `corpus: range overflow: offset + length exceeds u64`; `--help` lists `--no-dna-cm`/`--no-lzma`/`--threads`; BAM2 random-access slice `demo_tumor.bam` chr20:17350000-17360000 (raw BAM 7,238,414 B `d2e8bb65…`, 173 records) encodes to 1,817,130 B `6c726949…` (block_size 6,291,456) and decode, `bam2sam`, `get-block` 0+1 concat, `get-record` 4/4 and `get-region` (158 records, 6,698,010 B, `7e2980ea…`) are byte-exact. FQZ10 (Wave 14A): gm default T=128 **76,418,655 B** `829aac1a…` (10 blocks), `ONTZIP_SME=0` 76,417,107 B `30bbdffc…`, `ONTZIP_SME_T=16` 76,417,259 B `928feab1…` byte-identical to canonical T=16, decoded `417e1b94…` = source; zymo with model 155,010,632 B `548bb553…` (19 blocks, T=128), decoded `4fb5bda6…`; 16S with model 270,171,281 B `dc859bd0…` (33 blocks, T=128), decoded `d8ea3349…`; old T=4 containers decode byte-exact on old and new readers, new T=128/T=192 containers are rejected cleanly by the old reader. BAMZ v6 (Wave 14B): tumor 91,593,234 B `dbe4c1b1…` (62 blocks), normal 41,653,647 B `ae0403d0…` (27), demo 30,208,111 B `944a257a…` (21), decoded SHA-256 = raw BAMs (`a1258890…`, `656f95f8…`, `cdb6ed56…`); explicit `--block-size 32M` reproduces tumor 91,470,017 B `edb4dbbc…` and demo 30,126,526 B `5e95373f…`; old binary `999bfd1d…` decodes new 6 MiB containers byte-exactly and the new binary decodes old 32 MiB containers byte-exactly (H2j timings are load-confounded; use the low-load Wave 14B numbers). VCF4 re-measured: GIAB **20,599,877 B** `47738bb6…`, Tier1 **9,795,367 B** `486b74d6…`, SUP **19,668,485 B** `26cb077f…`, decoded SHA-256 = sources. x86-64 Linux runtime verified on GitHub Actions run 53137245545 (head `9b0c78a`, asset sha256 `3b53e1e7…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 QUICKSTART commands pass** (failures=0, 57.6 s; every size and SHA-256 matched; Python 46/46 tests). `docs/RELEASE_NOTES_v1.0.1.md` not edited by H2j (v1.0.1 is released at tag `e85df74`, 2027-01-01, binaries `999bfd1d…`/`cc915742…`; `main` is ahead with post-v1.0.1 Wave 13A/14A/14B changes).

**Earlier build (Wave 11+12 H2i final verification on `main` `8e58609`, build base `6d85ab1` = Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8` / Wave 10 H2h `3ecd996`, 2027-01-01, Blood v0.0.28):** `build/ontzip` **11,666,019 B** sha256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`, `build/ontzip-linux` **12,048,096 B** static x86-64 ELF sha256 `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`), `make linux` ok. Full conformance matrix fresh on `999bfd1d…` (5 balanced queues, `tools/conformance.py --wave2 --timeout 21600`; window 2027-01-01T05:44:21Z–07:36:30Z, merged 07:36:57Z): **70 experiments / 135 entries / 25 corpora**, 0 failures, 0 probe failures, 0 skipped (explicit `--experiment` selection of the 70 runnable experiments; the 31 non-runnable discovery entries H2h listed as skipped are not part of this run), **2,011/2,011** edge-case checks, **72/72** extra checks, every entry `build_sha256=999bfd1d…`; all 129 H2h entries present with identical decoded SHA-256 and only the 9 VCF4 size changes (3 experiments × GIAB/SUP/Tier1) plus 6 added `integrated-cli-bam2-1t`/`integrated-cli-bam2-ref-1t` entries (3 bam corpora each; +102 edge checks, +6 extra checks); see `docs/conformance/README.md` and `docs/conformance/results.json`. Red-team suites fresh on `999bfd1d…` (2027-01-01T06:10:13Z–06:26:18Z, 965 s; `serious_total=0`): corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 38/38 (35 previous + new `ontc_dna_cm`, `vcf4_side_streams`, `ontc_bam_range`), audit 46 probes 43 ok / 3 info / 0 defects (2 new observations: top-level `--help` omits `--no-dna-cm`/`--no-lzma`; pre-existing `corpus range` offset+length u64 overflow trap at `src/corpus/cli.blood:220`, not fixed; see `docs/REDTEAM_WAVE4.md` §13.14). Combined 16-member ONTC archive on the final tree **1,583,848,593 B** sha256 `90715720e24c6bc036662fd60197c5bf6e7963d46b719add320da00a62ef4444` (16 members, 3 refs, 174,194 chunks, 212 blocks: 153 raw, 31 zstd, 0 LZMA, 28 DNA-CM; create 1,393.82 s real / 4,313.63 user / 17.50 sys, max RSS 4,540,497,920 B; delta vs Wave 12A archive 1,585,502,696 B `19d4e285…` = −1,654,103 B; vs Wave 11B baseline 1,588,552,216 B `41e44ef4…` = −4,703,623 B). `corpus verify --threads 12`: **OK 16/16** (all 16 member SHA-256 values match `corpus info`), **2,362.71 s real / 5,452.64 s user / 14.91 s sys, max RSS 2,366,062,592 B** (06:07:41Z→06:47:04Z, load 15.62→26.92). Extract from the final archive (output streamed to `shasum -a 256`, rc 0; SHA-256 equals the source and `corpus info` member SHA-256): `demo.fasta` (238,627,688 B) 41.08 s real / 132.69 user / 0.75 sys / 1,463,517,184 B RSS at `--threads 12` (load 21.79→22.59) and 113.41 s / 113.08 / 0.25 / 394,100,736 B at `--threads 1` (load 22.59→11.15); `chr20.fna` (65,518,244 B) 11.31 s / 35.36 / 0.48 / 1,466,499,072 B at 12T (load 11.15→11.70) and 29.57 s / 29.43 / 0.09 / 393,428,992 B at 1T (load 11.70→10.78); SHA-256 `50c15bd3…` / `0ff3eab7…` = source. Routed VCF/BED range reads (12 cases, load 10-24): all 12 byte-exact vs the original source file slice (4×64 KiB main ranges + 0+100 + 50,000,000+131072 + tail clamps 868 / 38,211 / 48,955 B + empty range 0 B `e3b0c442…` + 0+100); 0.17-1.43 s each, max RSS 57.5-346.8 MB. Full extracts streamed to SHA-256 for all 4 routed members match the source (`giab_hg001_happy.vcf.gz` 11.22 s / 359.6 MB RSS, `hg002_sup_wf_sv.vcf.gz` 4.53 s / 816.9 MB, `hg002_sv_tier1_v0.6.vcf.gz` 5.16 s / 305.9 MB, `chrom_acc_pba15156_pileup_A0.bed.gz` 8.96 s / 355.6 MB at `--threads 12`, load 6.75→7.58); full extracts of the 3 BAM members streamed to SHA-256 = source (`demo.bam` 271.30 s / 430.96 user / 1,257,865,216 B RSS, `demo_normal.bam` 233.47 s / 418.88 / 714,129,408 B, `demo_tumor.bam` 329.74 s / 623.29 / 918,110,208 B at `--threads 12`, load 7.58→2.39). BAM partial ranges (Wave 11B path) on the final archive: demo b3 211.76 s / 478.56 user / 770,293,760 B RSS (load 11.27→16.34); normal b0 227.71 s / 760.42 user / 476,299,264 B (load 16.34→15.54); tumor b3 412.72 s / 1,193.81 user / 690,667,520 B (load 15.54→43.91); demo boundary (blocks 0+1) 506.88 s / 752.93 user / 832,028,672 B (load 43.91→37.96); normal boundary 380.99 s / 686.42 user / 775,536,640 B (load 24.87→27.94); tumor boundary 395.94 s / 648.05 user / 1,145,143,296 B (load 27.94→11.09); demo empty 103.44 s / 103.14 user / 679,133,184 B (load 11.09→6.75); demo clamp 102.81 s / 102.56 user / 746,274,816 B (load 6.75→6.75). All 8 outputs byte-identical to the original `corpora/wave2/*.bam` slices (SHA-256 `1017f9a6…`, `941893a3…`, `f76bc4bc…`, `db391fa6…`, `ff5a79ec…`, `210a366a…`, `e3b0c442…`, `41f45e0c…`); bad requests (non-numeric offset/length, negative, missing member, 2^63 with len 0) fail cleanly rc=1-2. Note: the empty/clamp ranges take ~103 s single-thread CPU because `extract_range_ontz_bgzf` materializes the in-memory BAM reference from the ONTC ref member (`demo.fasta` 238 MB / `chr20.fna` 65 MB), which on the final tree are DNA-CM blocks (single-thread DNA-CM decode ~2.4 MB/s: 113.4 s for demo.fasta, 29.6 s for chr20.fna; LZMA in Wave 11B decoded in ~1.7 s). The range slice itself decodes only the overlapping BAM2 blocks; outputs are byte-exact. Wave 11B landing numbers were 86-330 s per range at load 4-26; H2i times are higher because of load 11-44 plus the DNA-CM ref decode. Old readers `bf2b6537…` / `86315f12…` / `4afd26f9…` / `2d1052a7…` reject the archive cleanly (`corpus: invalid: bad block table entry`). VCF4 re-measured on `999bfd1d…`: GIAB **20,599,877 B** (`de5edef1…`), Tier1 **9,795,367 B** (`acb72e39…`), SUP **19,668,485 B** (`787c06c9…`), decoded SHA-256 = source. `--no-dna-cm` chr20.fna archive 14,324,590 B `51045106…` (8 LZMA blocks, 0 DNA-CM; verify OK; extract SHA-256 = source). x86-64 Linux runtime verified on GitHub Actions run 53097702144 (head `dba7c88`, asset sha256 `cc915742…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). **67/67 commands pass** (failures=0, 88.5 s; every size and SHA-256 matched the captured outputs; the `info` example now runs on `/tmp/ontz-qs/signal.ontz`; Python 46/46 tests). docs/RELEASE_NOTES_v1.0.1.md describes this H2i-verified v1.0.1 candidate (tag/release pending; the consolidated v1.0.1 history is in CHANGELOG.md).

**Earlier build (Wave 12B VCF4 side-stream compression on Wave 11C ONTC probe fix `7c402ac`, 2027-01-01: VCF4 side-stream LZMA1 method 2 and container-wide side table method 4 (`FLAG_GLOBAL_SIDES`); on Wave 11C, Wave 11A fixes, Wave 11D Python libontzip backend, Wave 10 H2h; Blood v0.0.28):** `build/ontzip` **11,616,147 B** sha256 `4afd26f97acdc276ab5bab287e529902df15aa0b7493e98189b7e6ad4adf60a1`, `build/ontzip-linux` **11,988,832 B** static x86-64 ELF sha256 `50b2c74b4c9d3c33ad0af4c7cd65d5a0e1d054f53ff807ecb63db49c27ebafb8`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **310/310**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `4afd26f9…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `081aeca1…`, `build/libontzip.a` 14,962,032 B `3050eb4d…`), `make linux` ok. VCF4 sizes: GIAB **20,599,877 B** (`de5edef1…`), Tier1 **9,795,367 B** (`acb72e39…`), SUP **19,668,485 B** (`787c06c9…`) = −1,645,312 B on the two SV VCFs (−5.29%) and −1,957 B on GIAB; old readers reject new containers cleanly (`CodecError.Truncated`/`Invalid`, exit 1). Full conformance matrix, red-team suites, and x86-64 Linux runtime verification were not re-run for Wave 12B (Wave 11A / Wave 10 H2h results remain the reference).

**Earlier build (Wave 11C ONTC probe fix on Wave 11A/11D `8e2f4d8`, 2027-01-01, Blood v0.0.28):** `build/ontzip` **11,549,683 B** sha256 `13e29b8d05d9cfca88a3e973e27a02ac361ef3cb806ba14c7b5bee5bc1360ddd`, `build/ontzip-linux` **11,921,120 B** static x86-64 ELF sha256 `7a65e53dfbcc453fd6363d3e3229103c0f614fd16be561d1798352e32bfb0e94`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **307/307**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `13e29b8d…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,169,756 B `8f0f8df3…`, `build/libontzip.a` 14,876,048 B `4affc7da…`), `make linux` ok. ONTC writer change: always try zstd-19, LZMA only when zstd-19 is <1% smaller than raw; 28 raw blocks now store as zstd; full 16-member archive **1,588,165,398 B** sha256 `ad907ab89da3f28dcfda144346a8e964dd2f6d968fa11eb9aa7ed5610419968a` vs baseline 1,588,552,216 B `41e44ef4…` (−386,818 B; create 1,362.63 s real / 4,084.39 s user / 10.19 s sys; `verify_new16.py` OK (30/30 zstd blocks decompressed + CRC32C match; 28 raw→zstd blocks match zstd-19 sizes; all 184 other blocks unchanged; metadata raw differs only in block table: 28 codec bytes + comp_len/data_off fields; header offsets consistent); affected members 7, 8, 9, 10, 11, 13, 14 extracted streaming to SHA-256 matching `corpus info`; old binary `86315f12…` info rc=0 and member 11 extraction SHA-256 match; `corpus info` rc=0); ONTC v2 format/codecs unchanged and old readers accept new archives. Full conformance matrix, red-team refresh, and full 16-member verify were not re-run for Wave 11C (Wave 10 H2h / Wave 11A results remain the reference).

**Earlier build (Wave 10 H2h v1.0.1 candidate — final verification on `5b95cba`, 2027-01-01: Wave 10A libontzip C ABI, Wave 10B `version`/v1.0.1 bump, Wave 10C ONTC parallel block compression + streaming VCF/BED range decode + verify cache/lanes, Wave 10D BAMZ multi-block standalone decode/random access, on Wave 9 H2g `c420996`; Blood v0.0.28):**
`build/ontzip` 11,533,043 B sha256 `bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432`, `build/ontzip-linux` 11,903,328 B sha256 `2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` 304/304, `selftest` 34/34, legacy conformance 50/50 (16 legacy, 34 current; refreshed for `bf2b6537…`), `make lib` / `make lib-test` ok (15 exported symbols, 13 ctypes tests; `build/libontzip.dylib` 10,153,244 B `e7b0b5b7…`, `build/libontzip.a` 14,870,672 B `7218adad…`), Python 29/29, `make linux` ok; full conformance matrix fresh on `bf2b6537…` (68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, 1,909/1,909 edge-case checks, 66/66 extra checks), red-team suites fresh on `bf2b6537…` (serious_total=0; corrupt 16 codecs / 28,616 cases, fuzz 21 targets / 1,856 cases, stream 22/22, cross_version 47/47 (21 legacy), platform 35/35 (33 + `ontc_stream_range` + `bamz_random_access`), audit 41 probes 40 ok / 1 info / 0 defects), 16-member ONTC archive 1,588,552,216 B sha256 `41e44ef4…` (16 members, 3 refs, 174,357 chunks, 212 blocks; create 1975.38 s real / 4561.50 s user / 15.85 s sys, max RSS 2,222,800,896 B at load 17.07→50.77; verify 1833.32 s real / 4395.22 s user / 11.52 s sys, max RSS 2,381,955,072 B, OK 16/16; 12/12 routed VCF/BED range reads byte-identical to full extracts, 0.15–1.50 s, RSS 48–120 MB under load 45–57), x86-64 Linux runtime verified on GitHub Actions run 53068715636 (asset sha256 `2cfa8746…` OK, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). Superseded by the Wave 11+12 H2i final build above; see [docs/RELEASE_NOTES_v1.0.1.md](docs/RELEASE_NOTES_v1.0.1.md) for the final v1.0.1 candidate notes.

**Earlier verified build (v1.0.0 release — Wave 9 H2g on `c420996`, 2026-12-31: Wave 9A FQZ10 C SMix2 kernel + transposed 128/64 split pipeline, Wave 9B BAMZ v6 SME decode two-worker batch policy, Wave 9C competitor baselines docs, Wave 9D Python API package, Wave 9E v1.0.0 release readiness, on Wave 8 H2f `00d814e`; Blood v0.0.28):
`build/ontzip` 11,466,707 B sha256 `79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`, `build/ontzip-linux` 11,817,248 B sha256 `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **300/300**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `79bc926c…`), `make linux` ok. H2g final verification on `c420996`: full conformance matrix fresh on `79bc926c…` (2026-12-31T19:38:30Z–2026-12-31T20:58:12Z, 5 queues, merged 2026-12-31T21:01:41Z): **68 experiments / 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped**, every entry `build_sha256=79bc926c…` (new `sig-speed2` experiment; `sig-edge` bench rebuilt on the new tree; `integrated-cli-bam2-1t` / `integrated-cli-bam2-ref-1t` excluded as in H2e/H2f), **1,909/1,909 edge-case checks** and **66/66 extra checks** pass; all red-team suites fresh on `79bc926c…` (2026-12-31T19:40:17Z–19:54:09Z, 832.3 s): **0 serious findings** (corrupt 16 codecs / 28,616 cases: 28,566 clean_fail, 50 accepted_invalid bam2; fuzz 21 targets / 1,856 cases: 1,280 file + 576 payload; stream 22/22; cross_version 47/47 (21 legacy); platform 33/33 with `bamz6_mm6` and `ontc_cram_recipe` `oob=74` all clean fail; audit 39 probes, 38 ok / 1 info / 0 defects; details in `docs/REDTEAM_WAVE4.md` §13.11); x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` run 53027258651 (2026-12-31: asset sha256 verified, `ELF 64-bit LSB executable, x86-64, statically linked, stripped`, selftest 34/34, corpus selftest OK, legacy conformance 50/50 (16 legacy, 34 current), 9 byte-exact round-trips: signal-scm3, fastq, fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2); Python API 16/16 tests. Key sizes re-reproduced on `79bc926c…`: 16-member ONTC v2 archive **1,588,552,216 B** sha256 `41e44ef4…` (174,357 chunks, 212 blocks; BAMZ v6 members; create 2182.70 s real / 4159.46 s user / 39.27 s sys, max RSS 2,078,326,784 B); FST2 plasmid_subset 8M 116,636,621 B `d2f3fee0…`, signal_subset 56,578,012 B `d4712f0b…`, plasmid_556 516,167,464 B, chrom_acc_576 231,325,124 B; BAMZ v6 `bam2 --ref` tumor 91,470,017 B / normal 41,563,780 B / demo 30,126,526 B (decoded raw BAM `a1258890…` / `656f95f8…` / `cdb6ed56…`); FQZ10 76,417,107 B / 155,009,073 B / 270,169,721 B; VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B `8146a4c7…`.**

**Previous build — Wave 9B BAMZ v6 SME decode two-worker batch policy on `2266bb9` + Wave 9C + Wave 9A FQZ10 speed, 2026-12-31, base `00d814e` = v1.0.0 release + Wave 9D Python API + Wave 9E release readiness, Blood v0.0.28):** `build/ontzip` 11,466,707 B sha256 `79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`, `build/ontzip-linux` 11,817,248 B sha256 `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **300/300**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `79bc926c…`), `make linux` ok. Wave 9B is decoder-only (encoder output bytes unchanged; decoded raw BAM SHA-256 matches v5/v6): `bamz2_container_decode`'s SME batch path now uses two batch workers when a container has at most 16 blocks (each worker's batch fills up to 16 SMOPA columns per GEMM pass; four sparse workers doubled total SMOPA work), cutting 4T BAMZ v6 decode wall time on `demo_tumor.bam` from 350.61 s to **314.19 s** on the final build (**1.116x**, **1.2160 MB/s** raw BAM, decoded SHA `a1258890…`; 311.87 s / 1.2251 MB/s on the pre-rebase Wave 9B build `ea46902c…`, same `bamz2.c`), `demo_normal.bam` from 293.62 s to **212.10 s** (**1.384x**, SHA `656f95f8…`), and `demo.bam` from 241.16 s to **181.34 s** (**1.330x**, SHA `cdb6ed56…`); shared-batch row-split SME teams (team-of-4 / 2x2 / team-of-2) were byte-identical but slower on the full tumor container (421.13 / 374.83 / 365.28 s) and were not landed. Details in the Wave 9B sections of `docs/EXPERIMENTS.md`, `docs/BENCHMARKS.md`, `docs/PLATFORM.md`, and `docs/SPEC.md`.

**Previous build — Wave 9A FQZ10 speed on `735bc81` + Wave 9A, 2026-12-31, base `00d814e` = v1.0.0 release + Wave 9D Python API + Wave 9E release readiness, Blood v0.0.28):** `build/ontzip` 11,466,707 B sha256 `dd5668874784ed156192cd3388d41a45a423f6f7a1584b8475b767591a283a5f`, `build/ontzip-linux` 11,817,248 B sha256 `266258c0e6ec46635fd84741af50b0ac529406d7620585af3d1e4619a85d960e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **300/300** (299 + new SMix2 C-vs-reference test), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `dd566887…`), `make linux` ok. Wave 9A FQZ10 (`--codec fastq-nn`) speed on gm24631 4T: encode **56.642 s = 4.354 MB/s**, decode **59.969 s = 4.113 MB/s** (`fqz9-speed` 3.52 -> 4.11 MB/s; host load 2.87 -> 5.88 encode / 5.88 -> 7.38 decode); containers byte-identical to baseline (gm 76,417,107 B `30bbdffc…`, zymo 155,009,073 B `547c9b03…`, 16S 270,169,721 B `e2e2e5da…`, gm200 5,033,608 B `f85b07f2…`), decoded SHA-256 matches raw (`417e1b94…`, `4fb5bda6…`, `d8ea3349…`, `e282f9d8…`); C SMix2 kernel (`src/ffi/smix2_kernel.c`) + transposed 128/64 split pipeline; full details in `docs/BENCHMARKS.md`, `docs/SPEC.md`, `docs/EXPERIMENTS.md`, `docs/PLATFORM.md` Wave 9A. Earlier verified build (superseded by Wave 9B `79bc926c…` and the H2g final verification; the v1.0.0 release build is `79bc926c…` / `4d847616…`).

**Earlier verified build — Wave 8 H2f final verification on `00d814e`, 2026-12-31, build base main `caa61a3` + H2f fix `f201204` = Wave 8A2 FST2 C decode kernel + Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28):** `build/ontzip` 11,416,851 B sha256 `fd59bc10c94a525dec5eeaaa291aaa54a49bce8cc8bf351cdabd0930ead345fc`, `build/ontzip-linux` 11,782,048 B sha256 `095e280108643e3a70650e719a918e4dc78c049b384b5bcc96b9d1894457dc1e`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **299/299**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `fd59bc10…`), `make linux` ok. Full conformance matrix fresh on `fd59bc10…` (2026-12-31T03:00:07Z–2026-12-31T04:53:35Z, merged 2026-12-31T04:54:11Z): **67 experiments / 128 entries / 25 corpora, 0 failures, 0 probe failures, 14 skipped**, every entry `build_sha256=fd59bc10…`; all red-team suites fresh on `fd59bc10…` (2026-12-31T02:42:28Z–2026-12-31T03:06:08Z): **0 serious findings** (corrupt 16 codecs / 28,616 cases, 50 accepted_invalid bam2; fuzz 21 targets / 1,856 cases; stream 22/22; cross_version 47/47; platform **33/33** with the new `bamz6_mm6` probe; audit 39 probes, 38 ok / 1 info / 0 defects; `docs/REDTEAM_WAVE4.md` §13.10). H2f fix (`f201204`, `src/ffi/bamz2.c`): non-SME hosts load the BAMZ v4 decode model for v4 payloads (fixes legacy `bamz4` fixtures on x86-64 Linux and arm64 without SME; pre-H2f `49109b2a…` / `97b5583b…` failed `bamz4` with `CodecError.ChecksumMismatch` in GitHub Actions run 52885828860); x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` run 52886454198 (2026-12-31: asset sha256 verified, static stripped x86-64 ELF, selftest 34/34, corpus selftest OK, legacy conformance 50/50 (16 legacy, 34 current), 9 byte-exact round-trips: signal-scm3, fastq, fastq-nn, vcf, bed, pod5, bam, bam2, signal-fst2). Key sizes re-reproduced on `fd59bc10…`: 16-member ONTC v2 archive 1,588,552,216 B `41e44ef4…` (174,357 chunks, 212 blocks; BAMZ v6 members — 1,495,879 B smaller than Wave 8D's BAMZ v5 archive 1,590,048,095 B `6a539e66…`); Wave 7A joint archive on the ONTC v2 writer 105,824,256 B `cfb3f536…` (v1 107,161,847 B `aded78c0…`); FST2 plasmid_subset 8M 116,636,621 B `d2f3fee0…`, signal_subset 56,578,012 B `d4712f0b…`, plasmid_556 516,167,464 B, chrom_acc_576 231,325,124 B; BAMZ v6 `bam2 --ref` tumor 91,470,017 B / normal 41,563,780 B / demo 30,126,526 B (raw BAM `a1258890…` / `656f95f8…` / `cdb6ed56…`); FQZ10 76,417,107 B; VCF4 20,601,834 B; SF v3 plasmid_v3 498,773,529 B `8146a4c7…`.

**Previous build — Wave 8A2 FST2 C decode kernel, 2026-12-31, base main `75b04c9` = Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28):** `build/ontzip` 11,416,851 B sha256 `49109b2a4155f52f1822a61768068fed51ca3e305f5639ecfbedd683d95b4900`, `build/ontzip-linux` 11,781,856 B sha256 `97b5583b64df34c6279f433919cc5941994415cd4a63c9f883ca2882ce19ae39`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **299/299** (298 + 1 new FST2 C-vs-reference test), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `49109b2a…`), `make linux` ok. Wave 8A2 replaces the FST2 Blood scalar decode hot path with the C kernel `src/ffi/fst2_kernel.c` (`fst2_decode_chunk_c` / `fst2_decode_group4_c`, 4-lane interleaved chunks, packed fc/SYMINFO tables, branchless rANS renorm) wired through the existing `ontzip.signal.scm3.ScmC` extern service; the Blood reference decoder remains reachable as `decode_into_ref` and is cross-checked by the new test. FST2 containers and all existing codec outputs are byte-identical to Wave 8A/8C (plasmid_subset.ontr 8M 116,636,621 B sha256 `d2f3fee0…`, signal_subset.ontr 56,578,012 B `d4712f0b…`, plasmid_556.pod5 516,167,464 B, chrom_acc_576.pod5 231,325,124 B); old readers reject `FST2` cleanly (`CodecError.BadMagic`), `--codec auto` defaults unchanged. FST2 decode (`bench --codec signal-fst2 --block-size 8M`, shared host load 3.1–4.3): `plasmid_subset.ontr` 1T 392.1, 4T 1006.2, 8T **1291.9**, 12T **1320.7** MB/s (Wave 8A Blood port 170.8/360.5/499.9/522.1 = 2.3–2.8×; S13 prototype 194.8/661.9/1066.1/1174.1); `signal_subset.ontr` 1T 243.5, 4T 846.8, 8T **1467.7**, 12T **1459.5** MB/s (Wave 8A 88.7/269.6/462.5/452.3 = 2.7–3.2×); POD5 FST2 8T 249.9 MB/s plasmid_556, 215.8 chrom (Wave 8A 82.0/102.1). Same-window 8T comparisons (load 2.1–3.7): plasmid SCM3 910.6 / SFSH 1998.4; signal SCM3 1808.0 / SFSH 2673.1; POD5 plasmid_556 SCM3 208.6 / SFSH 335.7; chrom SCM3 247.6 / SFSH 364.9. FST2 reaches the 1 GB/s-class target on ONTR at 8T/12T (1.1–1.2× the S13 prototype's 8T/12T plasmid numbers) but remains slower than SFSH 8T on every corpus and 0.48–0.94% larger than SCM3 8M (SCM3 8T also beats FST2 on signal/chrom), so `--codec auto` is unchanged.

**Previous build — Wave 8F ONTC metadata OOB bounds checks for D26, 2026-12-31, base main `8090544` = Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28):** `build/ontzip` **11,400,195 B** sha256 `efd16408cebbcbd145ea090cd476869b64ad370133da761f0333be3b41137d12`, `build/ontzip-linux` **11,768,160 B** sha256 `0cea52fc3a243cf0807c20b7242ab75ddd465603c8395d94b9a95906835e3ccd`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **292/292**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `efd16408…`), `make linux` ok. D26 fix: `open_archive` now bounds-checks every ONTC v1/v2 metadata length field before indexing — member path/codec/ref/needed-contig strings, member/ref/chunk/block counts, chunk-id list and varint ids (5-byte/35-bit cap), chunk-table and block-table counts, recipe length (kind 6/7), header meta_off/comp_len/raw_len, ref member index/contig ranges, and chunk/block table entries — so crafted out-of-bounds metadata with recomputed CRCs returns clean `CorpusError.Invalid` (CLI exit 1, e.g. `corpus: invalid: metadata truncated: recipe`) with no `bounds_check` trap; valid archive bytes are unchanged. Regression tests: 4 new ONTC tests in `tests/corpus_tests.blood` (v2 tiny archive + metadata OOB, kind 6 BFQ1 recipe OOB, kind 7 CRR1/gzip/BGZF/ONTZ+BGZF range recipe OOB, legacy v1 fixture OOB); `ontc_cram_recipe` platform probe now crafts ONTC v1/v2 metadata OOB cases (`oob=74` all clean fail). Red-team suites refreshed on `efd16408…` (counts in `docs/REDTEAM_WAVE4.md` §13.9).

**Previous build — Wave 8C BAMZ v6 AUX_MM predict-from-SEQ, 2026-12-31, base main `eb79ec7` = Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28):** `build/ontzip` **11,400,195 B** sha256 `be044e7e89d7cceb`, `build/ontzip-linux` **11,763,872 B** sha256 `4905e9157dd3121f`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **288/288**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; new `bamz5` fixture), `make linux` ok; BAM2 now emits BAMZ payload version 6 (v5 decode-only): `demo_tumor.bam` **91,470,017 B** (-920,641 B, -0.9965% vs same-build v5), `demo_normal.bam` **41,563,780 B** (-404,663 B), `demo.bam` **30,126,526 B** (-227,944 B), decoded raw BAM SHA-256 `a1258890…` / `656f95f8…` / `cdb6ed56…` matches v5.

**Previous build — Wave 8D ONTC v3 headroom pass, 2026-12-31, base main `b97b2d1`:**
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

**Previous build — Wave 8A FST2 fast signal tier on main `c1a2d3e`, 2026-12-31, Blood v0.0.28:**
`build/ontzip` **11,383,475 B** sha256 `8c7254d9639581c5…`, `build/ontzip-linux` **11,733,216 B**
static x86-64 ELF sha256 `6d23e19ee916171b…`; `blood check` ok, `blood lint` 0 findings
(1 pre-existing advice), `blood test --timeout 120` **284/284** (276 + 8 FST2 tests), `selftest`
34/34, legacy conformance 49/49 (15 legacy, 34 current; refreshed for `8c7254d9…`), `make linux`
ok. Wave 8A adds the append-only `FST2` payload magic (codec ID 1) and `--codec signal-fst2` /
`--signal-mode fst2` (ONTR; POD5 via `--codec pod5 --signal-mode fst2`): `plasmid_subset.ontr`
292,207,140 B -> **116,636,621 B** = 6.3866 b/s (8M blocks, 20 blocks; +0.94% vs SCM3 8M
115,546,883 B, -2.53% vs SFSH 8M 119,658,273 B); `signal_subset.ontr` -> **56,578,012 B** =
6.5505 b/s (+0.48% vs SCM3 8M 56,307,718 B, -1.37% vs SFSH 8M 57,364,988 B, +1.63% vs SF v3
55,669,815 B); `plasmid_556.pod5` -> **516,167,464 B** = 6.3127 b/s (+0.87% vs SCM3 8M
511,722,541 B, -6.83% vs VBZ 553,997,927 B, +3.49% vs SF v3 498,773,529 B);
`chrom_acc_576.pod5` -> **231,325,124 B** = 6.5449 b/s (+0.50% vs SCM3 8M 230,175,242 B).
FST2 encode is 4.7–6.6× SCM3 on ONTR. Wave 8A2 moves decode to the C kernel: `bench` 8T dec
**1291.9 MB/s** plasmid / **1467.7 MB/s** signal_subset at load 3.1–4.3 (12T 1320.7 / 1459.5;
Wave 8A Blood port 499.9 / 462.5), reaching the S13 prototype's 1 GB/s-class target; FST2 is
still slower than SFSH 8T (1998.4 / 2673.1) and 0.48–0.94% larger than SCM3 8M, so
`--codec auto` defaults are unchanged (`signal-fast`/SFSH on ONTR, `pod5` SCM3 on POD5).
Existing codec outputs and FST2 containers are byte-identical to the previous build; old
readers reject `FST2` cleanly (`CodecError.BadMagic`).
Previous build (Wave 8R readiness on main `6379e87`, 2026-12-30):** `build/ontzip` **11,333,923 B**
sha256 `8494d77ee1d0b48f…` (unchanged; NEON path untouched), `build/ontzip-linux` **11,700,128 B**
static x86-64 ELF sha256 `b28835907dab49cad607282821ee9c1e8628bfe8bdfa6e2a749161418a0e3457`;
`blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120`
**276/276**, `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current), `make linux`
ok; Apache-2.0 [`LICENSE`](LICENSE) + [`docs/THIRD_PARTY_LICENSES.md`](docs/THIRD_PARTY_LICENSES.md)
inventory; README daily-driver vs cold-archive matrix. **Linux runtime verified** on GitHub
Actions `ubuntu-latest` (x86_64) via [`.github/workflows/linux-verify.yml`](.github/workflows/linux-verify.yml):
run [52866886525](https://github.com/Timmy6942025/ontzip/actions/runs/52866886525) (2026-12-31)
downloaded the release asset, checked its sha256, and passed `selftest` **34/34**, `corpus
selftest` OK, legacy conformance **49/49** (15 legacy, 34 current), and byte-exact
`enc`/`verify`/`dec` round-trips for `signal-scm3`, `fastq`, `fastq-nn`, `vcf`, `bed`, `pod5`,
and `bam --ref`. The first Linux run
([52817184646](https://github.com/Timmy6942025/ontzip/actions/runs/52817184646)) failed 8/49
legacy fixtures (`scm2`, `scm3`, `pod5_scm3`, `sf2`, `sf2_pod5`, `sf2_pod5_v1`, `sf3`,
`sf3_pod5`) and exposed x86-64 scalar-path bugs (duplicate-lane handling in
`scm3_scalar_group_n`/`scm3_scalar_state_group` in `src/ffi/scm_kernel.c`; missing `r = 0`
reset and NEON-order summation in scalar `mlp_probs` in `src/ffi/sf_codec.c`), fixed in
`6379e87`; the superseded Linux binary was `65082148ce386926…`. Encoder outputs remain
byte-identical to the v0.0.26 build of the same tree on 28/28 A/B fixture/codec cases, an
11-member ONTC tiny archive (150,231 B `1a6d72ea…`, verify OK 11/11), and corpus encodes
(`signal_subset.ontr` auto 56,818,260 B `11f92265…`, `chrom_acc_576.pod5` pod5 230,175,242 B
`7955860b…`, `demo.bam` `bam2 --ref chr20.fna` 37,069,172 B, `gm24631_271.fastq.gz` fastq
87,700,166 B `8a86587e…`), with decoded SHA-256 matching.

Previous build — Blood v0.0.28 upgrade on base main `ec03fac` (2026-12-30): `build/ontzip`
11,333,923 B sha256 `8494d77ee1d0b48f…`, `build/ontzip-linux` 11,699,040 B sha256
`65082148ce386926…` (superseded in Wave 8R after it failed 8/49 legacy fixtures on x86-64);
`blood pkg update` moved the `verify` pin to `refs/tags/v0.0.28` (commit `c3b7430d…`); `blood
rewrite --to 0.0.28 --from 0.0.26` reports 0 files would change; encoder outputs byte-identical
to the v0.0.26 build of the same tree (28/28 A/B fixture/codec cases, 11-member ONTC tiny
archive, corpus encodes).

**Wave 8C landing (BAMZ v6 AUX_MM predict-from-SEQ, 2026-12-31, base main `eb79ec7` = Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28):** `build/ontzip` **11,400,195 B** sha256 `be044e7e89d7cceb…`; `build/ontzip-linux` **11,763,872 B** static x86-64 ELF sha256 `4905e9157dd3121f…`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **288/288** (287 + 1 net new test), `selftest` 34/34, `make linux` ok, legacy conformance **50/50** (16 legacy, 34 current; new `bamz5` fixture). BAMZ v6 (`--codec bam2`, payload `BAMZ` version 6, v5 decode-only) predicts MM/ML tags from SEQ via an `MM6` section with cross-block primary prediction for hard-clipped/`L=0` records: tumor AUX_MM 902,745 -> 5,834 B; container **91,470,017 B** (-920,641 B, -0.9965% vs same-build v5 92,390,658 B), normal **41,563,780 B** (-404,663 B, -0.9642%), demo **30,126,526 B** (-227,944 B, -0.7509%); decoded raw BAM SHA-256 matches v5 on all three (`a1258890…`, `656f95f8…`, `cdb6ed56…`). Old readers fail cleanly on v6 containers (`bam2 container decode failed`, exit 1); v5/v4/v3/v2 decode-only fixtures still pass. Full numbers in `docs/BENCHMARKS.md` Wave 8C.

**Wave 7C H2e final verification (2026-12-30/31, verified on main `428fc7e`; rebased onto `b9e9c2f` = Wave 8R docs on `6379e87`):** `build/ontzip` **11,333,923 B** sha256 `8494d77ee1d0b48f…`; `build/ontzip-linux` **11,699,040 B** sha256 `65082148…` on `428fc7e` (that x86-64 build failed 8/49 legacy fixtures on x86-64 and was superseded by `6379e87`; the macOS arm64 build is byte-identical). `origin/main` advanced during verification to `b3bccdc` (Wave 8R: Apache-2.0 LICENSE, third-party license docs, README daily-driver matrix, Linux verification workflow), then `6379e87` (Wave 8R: x86-64 scalar SCM/SF decode fixes + workflow Linux binary sha), then `b9e9c2f` (Wave 8R: document x86-64 Linux runtime verification — GitHub Actions `ubuntu-latest` run 52866886525, 2026-12-31: asset sha256 verified, selftest 34/34, corpus selftest OK, legacy conformance 49/49, 7 byte-exact round-trips; first run 52817184646 failed 8/49 legacy fixtures before the scalar-path fixes in `6379e87`); the H2e commit is rebased onto `b9e9c2f`, where the macOS arm64 build is byte-identical (`build/ontzip` 11,333,923 B sha256 `8494d77e…`) and `make linux` produces `build/ontzip-linux` **11,700,128 B** sha256 `b2883590…` (matching the workflow). `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **276/276**, `selftest` 34/34, legacy conformance **49/49** (15 legacy, 34 current; refreshed for `8494d77e…`). Full conformance matrix fresh on `8494d77e…` (2026-12-30T20:55:45Z–23:00:28Z, 5 queues, merged 2026-12-31T00:04:57Z): **64 experiments / 125 entries / 25 corpora, 0 failures, 0 probe failures, 14 skipped**, every entry `build_sha256=8494d77e…`, 34/34 key-size checks match. All red-team suites fresh on `8494d77e…` (2026-12-30T19:04:57Z–19:18:51Z): **0 serious findings** (corrupt 15 codecs / 27,437 cases: 27,387 clean_fail, 50 accepted_invalid bam2; fuzz 20 targets / 1,768 cases: 1,216 file + 552 payload; stream 21/21; cross_version 47/47 (21 legacy); platform **32/32** with the new ONTC kind 7 `ontc_cram_recipe` probe; audit 39 probes, 38 ok / 1 info / 0 defects). Key sizes re-reproduced on `8494d77e…`: Wave 7C 16-member ONTC archive **1,610,350,362 B** `0591251f…` and Wave 7A joint archive **107,161,847 B** `aded78c0…` both byte-identical; ONTC v2 1,724,511,114 B `678a5f92…` is the historical `718cb91` baseline (BAMZ v4/VCF3/FQZ9) and is not byte-reproducible on current writers. Finding D26 (fixed in Wave 8F): crafted ONTC metadata with out-of-bounds length fields and recomputed CRCs traps `bounds_check` in `open_archive` (pre-existing, not in the default suite; repro script in the H2e report handoff).

Previous build — Wave 7C on main `13f6794` (Wave 6A FQZ10 + Wave 6B BAMZ v5 + Wave 6C VCF4 +
Wave 6E ONTC v2 + Blood v0.0.26 upgrade + Wave 7A ONTC joint FASTQ+BAM recipe BFQ1 + Wave 6
H2d final verification + Wave 7C ONTC cross-member CRAM recipe `CRR1`, 2026-12-30; measured on
Blood v0.0.26):
`build/ontzip` **11,583,107 B** sha256 `3eba740b858c6059…`, `build/ontzip-linux` **11,681,008 B**
sha256 `d3791f60cca0fcb2…`; `blood check` ok, `blood lint` 0 findings (1 advice), `blood test
--timeout 120` **276/276**, `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current),
`make linux` ok; full 16-member ONTC archive with the CRAM recipe **1,610,350,362 B**
(`0591251f…`) vs ONTC v2 1,724,511,114 B (`678a5f92…`) = **-114,160,752 B (-6.620%)**;
recipe-attributable **-110,500,616 B (-6.408%)**; `corpus verify --threads 12` OK 16/16.
Previous build — Wave 6 H2d final verification on integrated main `f4d7613` (Wave 6 + Wave 7A):
`build/ontzip` **11,515,395 B** sha256 `1378263de00283cb…`, `build/ontzip-linux` **11,572,696 B**
sha256 `019cbbab3e05395d…`; `blood test --timeout 120` 274/274, `selftest` 34/34, legacy
conformance 49/49; conformance **64 experiments / 125 entries / 25 corpora, 0 failures, 0
probe failures, 14 skipped** re-run fresh on `1378263d…` (every entry
`build_sha256=1378263d…`, 100% SHA-256 bit-exact; FQZ10 76,417,107 / 155,009,073 / 270,169,721 B
and FQZ10 v2 77,933,887 B, BAMZ v5 `bam2` 92,390,658 B `--ref` / 100,452,877 B no-ref at 8 MiB
blocks, VCF4 20,601,834 / 10,469,194 / 20,639,970 B); red-team **0 serious findings** re-run
fresh on `1378263d…` (corrupt 15/15 codecs, 27,437 cases; fuzz 20/20 targets, 1,768 cases;
stream 21/21; cross-version 47/47; platform 31/31; audit 39 probes, 38 ok / 1 info, 0 defects;
bam2 corrupt accepted_invalid 50, non-serious); Wave 7A joint ONTC archive 107,161,847 B
(`aded78c0…`) = 48.71% of the strongest per-file pair 219,998,610 B (re-reproduced
byte-identically in H2e on `8494d77e…`). Superseded by the Wave 7C H2e verification above
(full conformance matrix and red-team suites fresh on `8494d77e…`). Historical builds:
Blood v0.0.26 upgrade on `88c67fb`
(`build/ontzip` 11,482,227 B sha256 `30f2587b…`, `build/ontzip-linux` 11,528,344 B sha256
`a0bd169e…`, `blood test` 272/272); Wave 6B isolated build on `718cb91` + BAMZ v5
(2026-12-29: `build/ontzip` 11,382,147 B sha256 `8aea0691…`, `build/ontzip-linux` 11,465,488 B
sha256 `3e4672f4…`; `blood test` 268/268, legacy 48/48; BAM2 emits BAMZ v5: tumor 92,389,944 B
/ normal 41,968,121 B / demo 30,354,204 B at 32 MiB blocks, v4 payloads decode byte-exact);
Wave 5 H2c on integrated Wave 5 main `718cb91` (`build/ontzip` 10,209,715 B sha256
`dedfa4da…`, `build/ontzip-linux` 10,284,304 B sha256 `d7f5c97c…`, conformance 125/125 entries
on `dedfa4da…`, red-team 0 serious, `blood test` 268/268, legacy 48/48). The re-run table is in
[docs/BENCHMARKS.md#final-build-provenance](docs/BENCHMARKS.md#final-build-provenance).

**Integrated landing (Wave 6A FQZ10 + Wave 6B BAMZ v5 + Wave 6C VCF4 + Wave 6E ONTC v2 on `2cb9563`, 2026-12-29, measured on Blood v0.0.25):** `build/ontzip` **11,581,427 B** sha256 `7cd19a29…`; `build/ontzip-linux` **11,639,248 B** static x86-64 ELF sha256 `d6219ce9…`; `blood check` ok, `blood lint` 0 findings, `blood test` 272/272, `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current; `bamz4` and `vcf3` decode-only); BAMZ v5 tumor 92,389,944 B (-1.230% vs v4), VCF4 GIAB 20,601,834 B (-2.052% vs VCF3), FQZ10 gm 76,417,107 B, and ONTC v2 archive 1,724,511,114 B on base `718cb91` (BAMZ v4/VCF3/FQZ9; re-creation on main's BAMZ v5/VCF4/FQZ10 will be smaller) all verified.

**Blood v0.0.26 upgrade (2026-12-29, upgrade commit `ca259e0`; main `88c67fb`):** `build/ontzip` **11,482,227 B** sha256 `30f2587bb5883818…`; `build/ontzip-linux` **11,528,344 B** static x86-64 ELF sha256 `a0bd169e42d8c747…`; `blood check` ok, `blood lint` 0 findings, `blood test --timeout 120` 272/272, `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current), `make linux` ok; `blood rewrite --to 0.0.26 --from 0.0.25` reports 0 files would change (1 note, no source edits needed; `package.lock` verify pin updated `427981f4` → `5e39bf1d`). Encoder outputs are byte-identical to the v0.0.25 build of the same tree (19/19 A/B fixture encodes) and decoded SHA-256 values match the manifest. The v0.0.25 build of the same tree was `build/ontzip` 11,581,427 B sha256 `7cd19a29…` / `build/ontzip-linux` 11,639,248 B sha256 `d6219ce9…`; Wave 6A isolated v0.0.25 build was 11,564,883 B sha256 `0ffd15be…` / 11,625,616 B sha256 `47a44e3a…`.

**Wave 7A landing (ONTC joint FASTQ+BAM recipe BFQ1 on `ca259e0`, 2026-12-30, Blood v0.0.26):** `build/ontzip` **11,515,395 B** sha256 `1378263de00283cb…`; `build/ontzip-linux` **11,572,696 B** static x86-64 ELF sha256 `019cbbab3e05395d…`; `blood check` ok, `blood lint` 0 findings, `blood test --timeout 120` **274/274** (272 + 2 new corpus tests), `selftest` 34/34, `make linux` ok, legacy conformance 49/49 (15 legacy, 34 current). A self-contained joint ONTC archive of `demo_tumor.bam` + `samtools fastq -T '*'` FASTQ + `chr20.fna` is **107,161,847 B** (`aded78c0…`) vs **219,998,610 B** for the strongest per-file pair (BAMZ v5 92,390,658 B + xz -9e 127,607,952 B) = **48.71%** (51.29% saving); the FASTQ member stores only a 44 B `BFQ1` recipe (kind 6 / recipe 4, zero exceptions) because SEQ/QUAL/headers are reconstructed from the referenced BAM member. Byte-exact round-trips verified independently for all three members; pre-Wave-7A readers fail cleanly on the new member (`corpus: unsupported: unknown outer recipe`, exit 1).
**Blood v0.0.28 upgrade (2026-12-30, base main `ec03fac`):** `build/ontzip` **11,333,923 B** sha256 `8494d77ee1d0b48f…`; `build/ontzip-linux` **11,699,040 B** static x86-64 ELF sha256 `65082148ce386926…`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **276/276**, `selftest` 34/34, `make linux` ok, legacy conformance 49/49 (15 legacy, 34 current); `blood pkg update` moved the `verify` pin `5e39bf1d` → `c3b7430d` (`refs/tags/v0.0.28`); `blood rewrite --to 0.0.28 --from 0.0.26` reports 0 files would change (no Blood source edits needed; v0.0.27/v0.0.28 removed/changed APIs and silent changes audited against the tree). Encoder outputs are byte-identical to the v0.0.26 build of the same tree (28/28 A/B fixture/codec cases including auto, `bam2 --ref`, `bam --ref`, `fastq`, `fastq --ref`, `fastq-cons`, `fastq-nn`, `vcf`, `bed`, POD5, FAST5, SLOW5, signal/SCM3, CRAM; decoded bytes identical both ways and raw SHA-256 matches; 11-member ONTC tiny archive 150,231 B `1a6d72ea…` verify OK 11/11 and deterministic; corpus encodes `signal_subset.ontr` auto 56,818,260 B `11f92265…`, `chrom_acc_576.pod5` pod5 230,175,242 B `7955860b…`, `demo.bam` `bam2 --ref chr20.fna` 37,069,172 B, `gm24631_271.fastq.gz` fastq 87,700,166 B `8a86587e…`). Previous Blood v0.0.26 build of the same tree (`ec03fac`): `build/ontzip` 11,583,107 B sha256 `3eba740b…` / `build/ontzip-linux` 11,681,008 B sha256 `d3791f60…` (-249,184 B / +18,032 B). The Wave 7C archive results below were measured on that v0.0.26 build and are unchanged by the compiler upgrade.

**Wave 7C landing (ONTC cross-member CRAM recipe CRR1 on `13f6794`, 2026-12-30, measured on Blood v0.0.26):** `build/ontzip` **11,583,107 B** sha256 `3eba740b858c6059…`; `build/ontzip-linux` **11,681,008 B** static x86-64 ELF sha256 `d3791f60cca0fcb2…`; `blood check` ok, `blood lint` 0 findings (1 advice), `blood test --timeout 120` **276/276** (274 + 2 new corpus tests), `selftest` 34/34, `make linux` ok, legacy conformance 49/49 (15 legacy, 34 current). Wave 7A keeps ONTC member kind 6 / recipe 4 (`BFQ1`); the CRAM recipe is assigned append-only **kind 7** (`cram-recipe`) / **recipe 5** (`CRR1` v1) and references an earlier SAM-identical ONTZ BAM2 member. Full 16-member ONTC archive with the recipe: **1,610,350,362 B** (`0591251f…`) vs ONTC v2 **1,724,511,114 B** (`678a5f92…`) = **-114,160,752 B (-6.620%)**; recipe-attributable **-110,500,616 B (-6.408%)** (CRAM member 15 recipe 465,311 B = 0.422% of the 110,193,369 B CRAM, referencing member 5 `demo_tumor.bam`); `corpus verify --threads 12` OK 16/16; extract CRAM member SHA `176fc846…` = original. Old readers fail cleanly (`corpus: unsupported: unknown outer recipe`, exit 1); new binary reads old archives.

**Wave 8D landing (ONTC v3 headroom: block compressor choice, metadata compaction, SV-VCF4 routing on `b97b2d1`, 2026-12-31, Blood v0.0.28):** `build/ontzip` **11,400,179 B** sha256 `6da6bf75343573af…`; `build/ontzip-linux` **11,751,072 B** static x86-64 ELF sha256 `44de8539faf6c343…`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **287/287** (284 + 3 new corpus tests), `selftest` 34/34, `make linux` ok, legacy conformance 49/49 (15 legacy, 34 current). ONTC archive version **2** (header version byte 2, header byte 6 = metadata codec; v1 archives still readable; pre-Wave-8D readers fail cleanly with `corpus: invalid: bad version`, exit 1, no output file): append-only block codec **`BLOCK_LZMA = 2`** with per-block smaller-of zstd-19/LZMA (`--no-lzma` opt-out), compact v2 metadata (zigzag-delta varint member chunk ids; bare u32 LE raw-length chunk table dropping the 16 B chunk hash, block id, offset and per-chunk CRC; block table unchanged; metadata compressed with smaller-of zstd-19/LZMA; `chunk_block`/`chunk_off` reconstructed at open by tiling blocks; block table validated). Full 16-member archive (`experiments/ontc-v3/manifest.tsv`, `--threads 12`): **1,590,048,095 B** sha256 `6a539e66387a4a997f2a1896f42ceba4e0b8f3083c9b267e4e72920b682fdc19` vs Wave 7C **1,610,350,362 B** (`0591251f…`) = **-20,302,267 B (-1.261%)**: metadata **-5,438,094 B** (raw 8,841,495 → 1,958,981; comp 5,971,513 → 533,419 LZMA), blocks **-14,864,173 B** = LZMA block choice -1,868,681 B (28 LZMA blocks: 53,490,329 vs zstd -19 55,359,010) + SV-VCF4 routing -17,593,823 B (two HG002 SV VCFs stored as ONTZ VCF4 containers 31,109,164 B raw vs 48,702,987 B in baseline zstd blocks) + block-stream residual +4,598,331 B (loss of 29.8 MB chunk dedup between the two SV VCFs, incompressible FASTA blocks stored raw/zstd, boundary shifts). `corpus verify --threads 12` **OK 16/16** (2,403.17 s real / 18,294.81 s user / 66.11 s sys, max RSS 3,329,671,168 B); archive 16 members / 3 refs / 174,536 chunks / 212 blocks (182 raw 1,523,587,701 B; 2 zstd 16,792,375 → 12,436,550 B; 28 LZMA 235,054,547 → 53,490,329 B), unique 1,775,434,623 B, dedup 64,764,439 B. `corpus range` on the routed SV VCFs is byte-exact vs `dd` via in-memory ONTZ decode + BGZF rebuild (sup 1.11 s / 1,188,659,200 B RSS; tier1 0.72 s / 371,015,680 B RSS; pre-route chunk path 0.02 s / 28,131,328 B) — trade-off documented in `docs/BENCHMARKS.md`; BED range 2.75 s / 845,004,800 B; POD5/CRAM still reject range. Rejected compressors on the final blocks: brotli11 -1,442,012 B vs stored at 700.88 s encode (2.9x LZMA; not adopted), zstd22 +1,965,242 B, bzip2 +6,249,451 B, xz9e +92,061 B, lzip9 +212,011 B, PPMd16 +2,513,534 B (encode-only, external 7z).

## Choosing a path: daily driver vs cold archive

Most inputs have two sensible settings. **Daily driver** paths keep up with a sequencer or a
laptop; **cold archive** paths buy the last few percent of size for much more CPU (and
sometimes RAM). `--codec auto` (the default when no `--profile` is given) detects ONTR, FASTQ,
POD5, BAM, VCF, BED, CRAM (decode), FAST5, SLOW5/BLOW5 and Parquet and picks a fast default
(ONTR → `signal-fast` dwell `SDW1`: 56,818,260 B, 6.5783 b/s, 1T bench dec 474 MB/s / 4T
1,601 MB/s; FASTQ → `fastq` FQZ1 at 8 MiB; BAM → `bam` BAMZ v1; VCF → `vcf` VCF4; BED → `bed`
BEDZ v2; POD5 → native `pod5` SCM3). `--profile fast|balanced|max|archive` selects the
per-format plan in [docs/PLATFORM.md](docs/PLATFORM.md) §4 (`archive` = `max` + post-encode
verification + `.oidx` record index). `signal-sf` (SF v3), `fastq-nn` (FQZ10), `cram` and the
ONTC corpus recipes are explicit-only — neither `auto` nor `--profile` picks them. Throughput
is raw-input MB/s on the Apple M4 Pro benchmark host (12 cores, 24 GB, macOS arm64) from
[docs/BENCHMARKS.md](docs/BENCHMARKS.md), [docs/PLATFORM.md](docs/PLATFORM.md) and
[docs/RESULTS.md](docs/RESULTS.md); wall times depend on thread count, block size, dataset and
host load, so each row names its conditions.

### Fast / daily-driver paths

| Data | CLI (`--codec`, mode, profile) | Pick it when | Measured throughput (dataset, threads) | Size on the same corpus |
|---|---|---|---|---|
| Raw signal (ONTR) | `--codec signal-speed` (SFSH rANS compact; `--profile fast` = SFSH speed 2 MiB) | Need the fastest decode; still 4%+ under VBZ | Dec **602–704 MB/s 1T**, **2.64–2.92 GB/s 8T** streaming (2 MiB blocks; `signal_subset.ontr`, 138 MB raw, ≤ 64 MB RSS); enc 220 MB/s 1T / 1,370 MB/s 8T bench | 57,364,988 B = 6.6420 b/s (-4.12% vs VBZ) |
| Raw signal (ONTR) | `--codec signal-scm3` (SCM3; `--profile balanced` = 8 MiB, `max`/`archive` = SCM2/SCM3 64 MiB) | Daily driver that still wants max non-neural ratio | Dec **345 MB/s 1T** (64M, v3 kernel, `signal_subset.ontr`); 4T profile runs: dec 157–324 MB/s, enc 15–23 MB/s (Wave 2B) | 56,092,001 B = 6.4942 b/s (64M) / 56,307,718 B (8M) (-6.25% vs VBZ) |
| Raw signal (POD5) | `--codec pod5` (native POD5 container, SCM3; `--profile balanced` 8M, `max`/`archive` 64M; `fast` = SDW1 dwell) | Native POD5 without converting to ONTR | Dec **250–260 MB/s 1T** (v3 kernel, `plasmid_556.pod5`; best 299.5 MB/s); 4T provenance run 28.54 s enc / 7.93 s dec (1.31 GB raw int16) | `plasmid_556.pod5` 511,722,541 B = 6.2583 b/s (-7.63% vs VBZ); `chrom_acc_576.pod5` 230,175,242 B (8M) / 229,329,414 B (64M) |
| FASTQ | `--codec fastq` (FQZ1 at 8 MiB default; FQZ4 v2 at blocks ≥ 16 MiB; `--profile fast` = FQZ1 8M, `balanced`/`max` = FQZ4 v2 32/64M) | Default FASTQ path: FQZ1 for speed, FQZ4 v2 64M for ~2.4% smaller at lower speed (decode ~99 MB/s 1T vs FQZ1 424 MB/s) | FQZ1 8M: enc 158 MB/s 1T / 501 MB/s 4T, dec 362 / 657 MB/s (bench; clean harness 424 / 785 MB/s); 26.5–58.9 MB streaming RSS. FQZ4 v2 64M: dec ~99 MB/s 1T isolated (55 MB/s user under load); 4T provenance 13.9 s enc / 5.1 s dec wall (17.7 / 48.0 MB/s) | FQZ1 8M 87,700,166 B = 5.703 b/b (+3.1% vs SPRING); FQZ4 v2 64M 85,626,905 B = 5.5687 b/b (+0.64% vs SPRING, -13.38% vs zstd -19) on `gm24631_271.fastq.gz` |
| FASTQ (high-coverage / amplicon) | `--codec fastq-cons` (alias `fqz5`, FQZ5 overlap/consensus; 64 MiB blocks) | Redundant reads (zymo mock, 16S amplicon) where quality is still classical | 4T provenance wall: zymo 127 s enc / 138 s dec (5.6 / 5.2 MB/s), 16S 292 / 367 s (3.6 / 2.8 MB/s), gm 128 / 142 s (1.9 / 1.7 MB/s) | zymo 166,825,140 B = 4.2009 b/b (-9.22% vs CoLoRd); 16S 304,722,400 B = 4.7557 b/b (-1.92% vs CoLoRd); gm 81,837,569 B = 5.3222 b/b |
| BAM | `--codec bam` (BAMZ v1 rANS; `--profile fast` = 32 MiB, `balanced` = 16 MiB) | Fast BAM path; comparable ratio to CRAM v3.1 L9 | Dec **222 MB/s 1T / 570 MB/s 4T**, enc 51.4 / 149.8 MB/s (`demo_tumor.bam --ref`, 382 MB raw) | `demo_tumor.bam --ref` 109,754,801 B = 3.9112 b/base (-0.06% vs CRAM v3.1 L9); normal 48,523,856 B |
| BAM (CRAM output) | `--codec cram --ref` (native CRAM v3.1 stream; explicit only) | Need a real CRAM v3.1 file | Bench `demo_tumor.bam`: enc 38.4 MB/s (single-threaded) / dec 464.8 MB/s, RSS 906.8 MB | tumor 109,229,271 B (-0.89% vs samtools), normal 47,818,130 B (-0.80%), demo 39,451,705 B (-26.86%) |
| VCF | `--codec vcf` (VCF4; `--profile fast` 8 MiB→32 MiB effective, `balanced` 32 MiB, `max`/`archive` 64 MiB) | Any VCF; columnar range coder beats BGZF and zstd -19 | Streaming 4T GIAB: enc **223 MB/s / dec 293 MB/s** (raw VCF, shared load); Tier 1 bench 4T single 6.0 / 171.4 MB/s, multi 12.7 / 199.7 MB/s | `giab_hg001_happy.vcf.gz` 20,601,834 B = 28.1409 bits/variant (-79.86% vs BGZF, -69.02% vs zstd -19); 64M 20,593,624 B; SV Tier 1 10,469,194 B; SUP 20,639,970 B |
| BED | `--codec bed` (BEDZ v2; `--profile fast` 8→32 MiB, `balanced` 32 MiB, `max`/`archive` 64 MiB) | BED3–BED18, plain or gzip/BGZF input | `bench --codec bed` 4T: GIAB enc 193.0 / dec 259.4 MB/s (RSS 412 MB); pileup enc 454.5 / dec 719.1 MB/s (RSS 1,051 MB) | GIAB BED 10,745,826 B root ONTZ (-66.09% vs zstd -19, -73.81% vs gzip -9); pileup BED18 7,134,583 B (-81.56% vs zstd -19, -87.25% vs BGZF) |
| Many files (ONTC archive) | `ontzip corpus create manifest.tsv out.ontc --threads N`, manifest mode `bam-fastq` (BFQ1, kind 6 / recipe 4) | Bundle a BAM and its `samtools fastq -T '*'` FASTQ; the FASTQ member stores only a recipe | 3-member joint archive: 246.44 s real / 634.24 s user, 2.23 GB RSS create (host load ~5–12); extract ~1,047 s per member (shared host, load ~35–40) | Final build (ONTC v2 writer): **105,824,256 B** = 48.10% of the strongest per-file pair (BAMZ v6 91,470,017 + xz -9e 127,607,952 = 219,077,969 B), -1.248% vs Wave 7A v1 107,161,847 B; FASTQ member 44 B BFQ1 recipe |
| Many files (ONTC archive) | `corpus create` manifest mode `best` (CRAM cross-member recipe CRR1, kind 7 / recipe 5) | Archive a CRAM next to a SAM-identical BAM2 member; the CRAM member stores only a recipe | Final build 16-member 2.60 GB raw archive: create 2,182.70 s real / 4,159.46 s user / 39.27 s sys / max RSS 2,078,326,784 B (12T, H2g on `79bc926c…`; H2f on `fd59bc10…`: 2,828.46 s / 4,330.75 s user / 24.57 s sys, 2,013,151,232 B); Wave 7C verify 2,392.17 s real (16/16 OK) and CRAM extract 689.82 s real (RSS 1.06 GB) | Final build 16-member archive **1,588,552,216 B** (`41e44ef4…`) vs Wave 7C 1,610,350,362 B (`0591251f…`) = **-1.354%** (-21,798,146 B); vs ONTC v2 1,724,511,114 B = **-7.884%**; CRAM recipe-attributable -110,500,616 B (-6.408% in Wave 7C), CRAM member recipe 465,311 B (0.422% of the 110,193,369 B CRAM) |

### Max-compression / cold-archive paths

| Data | CLI (`--codec`, mode) | Pick it when | Measured throughput (dataset, threads) | Size / gain |
|---|---|---|---|---|
| Raw signal (ONTR/POD5) | `--codec signal-sf --model <model.sfm>` (SF v3 neural, codec 13; model embedded; encode/bench need `--model`) | Cold archive: smallest signal bytes; decode can run on any machine without the model file | Plasmid v3 8T: **2.39 MB/s enc / 2.45 MB/s dec** 8T-equivalent (1.08 / 1.22 MB/s wall at load 32–90; quiet rebase 530.9 / 526.7 s = 2.46 / 2.48 MB/s wall); chrom_128 4T 343 s enc / 158 s dec; ss_128 4T 33.5 s enc / 113.5 s dec | `plasmid_556.pod5` v3 **498,773,529 B** = 6.09998 b/s (-9.97% vs VBZ, -9.90% vs FLAC -8, -2.53% vs SCM3); `chrom_acc_576.pod5` 226,750,552 B = 6.4155 b/s (-7.37% vs VBZ); `signal_subset.ontr` 55,669,815 B = 6.4454 b/s (-6.95% vs VBZ) |
| FASTQ | `--codec fastq-nn` (FQZ10: FQZ9 container + SMix2 + LZMA model; `--threads` 1..4; whole-file) | Cold archive: smallest FASTQ bytes; needs UUID-headered 4-line FASTQ (pipe `gzip -dc`; gzip input rejected) | Quiet gm200 slice 4T (15.1 MB raw): enc **1.93 MB/s** / dec **2.11 MB/s** (1.175x / 1.100x vs FQZ9); full-corpus concurrent (load 17–45): gm 205 s enc / 368 s dec (1.20 / 0.67 MB/s), zymo 375 / 593 s (1.90 / 1.20 MB/s), 16S 839 / 817 s (1.24 / 1.27 MB/s); RSS 1.37–2.63 GB enc / 1.36–2.43 GB dec; quiet full-corpus FQZ10 rerun not measured | `gm24631` **76,417,107 B** = 4.9697 b/b (-6.64% vs FQZ5, -10.18% vs SPRING, -22.70% vs zstd -19); `zymo` 155,009,073 B = 3.9033 b/b (-15.65% vs CoLoRd); `16S` 270,169,721 B = 4.2164 b/b (-13.04% vs CoLoRd) |
| FASTQ (reference-relative) | `--codec fastq-nn --ref <ref.fa> --paf <reads.paf>` (FQZ9 v3; needs external minimap2 ONT PAF with `cs:Z:` short tags + the reference FASTA at decode) | Smallest FASTQ bytes when the reference is already stored/available; encode verifies PAF `cs:Z:` match/mismatch bases against the reference (false/stale matches and identical-base mismatches rejected cleanly); decode requires the same reference (contig table + full-file SHA-256 verified); sequential-only | GRCh38 no-alt, 4T (host load ~4–8): gm24631 enc 31.71 s / dec 31.88 s (7.78 / 7.74 MB/s raw; RSS 644,513,792 / 652,558,336 B); hg002 enc 8.49 s / dec 8.56 s (1.27 / 1.26 MB/s raw; RSS 211,386,368 / 181,141,504 B) | `gm24631` **54,253,769 B** = 3.5285 b/b (-29.01% vs FQZ10, -33.72% vs FQZ5); `hg002_r1041_pass_61` **4,146,680 B** = 6.1847 b/b (raw 10,782,077 B, 2.600x); seq/qual/model sections byte-identical to B10 |
| BAM | `--codec bam2 --ref <ref.fa>` (BAMZ v6; `--profile max`/`archive` select `bam2` 32 MiB) | Cold archive: smallest BAM bytes; slow | Wave 8C 4T 32 MiB blocks on `demo_tumor.bam` (382 MB raw, shared host load ~10–87): enc 196.18 s real / 596.63 s user, dec 352.35 s real / 1,359.44 s user; Wave 6B v5 run: enc 198.28 s real / 605.23 s user (1.93 MB/s wall), dec 1,044.75 s real (0.37 MB/s); controlled 4 MB slices: decode 1.16x v4 wall, +0.07–0.23% instructions | `demo_tumor.bam` **91,470,017 B** CLI ONTZ container (3.2596 b/base, -17.01% vs CRAM v3.1, -0.9965% vs BAMZ v5, -2.21% vs v4); normal 41,563,780 B; demo 30,126,526 B |

Notes:
- `FQZ1`, `FQZ4 v2` and `BAMZ v1` are payload formats, not CLI codec names: `--codec fastq`
  emits FQZ1 for blocks < 16 MiB and FQZ4 v2 for blocks ≥ 16 MiB (32 MiB with `--profile
  balanced`, 64 MiB with `--profile max`/`archive` or `--block-size 64M`); `--codec bam` is
  BAMZ v1; `--codec bam2` is BAMZ v6; `--codec fastq-nn` (alias `fqz9`) is FQZ10; `--codec
  signal-sf` is SF v3.
- `fastq-nn`, `signal-sf` and `cram` require explicit flags (`--codec ...`, plus `--model`
  for `signal-sf` encode/bench, `--ref` for `bam`/`bam2`/`cram`); `--profile` never selects
  them. FQZ9 v3 is the same `--codec fastq-nn` with `--ref <ref.fa> --paf <reads.paf>`
  (external minimap2 PAF; decode/verify/info --deep/index/get-* require `--ref`; sequential
  only, so `--random-access`/`--chunk-bases` are rejected with `--ref`). `archive` adds post-encode verification and a `.oidx` record index on top of `max`.
- ONTC archives are built with `ontzip corpus create` (not `enc --profile`); manifest modes
  and columns are documented in [docs/USAGE.md](docs/USAGE.md) and recipe format details in
  [docs/PLATFORM.md](docs/PLATFORM.md) §23–24.
- The BAMZ v6/v5 decode/encode wall numbers vary strongly with host load; the controlled 4 MB
  slice comparison and instruction counts are the load-independent evidence (Wave 6B,
  [docs/BENCHMARKS.md](docs/BENCHMARKS.md)).

## Strongest results

| Data | Corpus | ONTZ | Strongest baseline | Gain |
|---|---|---|---|---|
| **Raw signal** (SF neural, native POD5) | `plasmid_556.pod5` (556,222,416 B) | **498,773,529 B** = 6.09998 b/s (v3 384×3 model, ad_lr_w 1e-6, ad_group_mode 1) | VBZ 553,997,927 B; FLAC `-8` 553,602,435 B; SCM3 511,722,541 B | **-9.97%** vs VBZ, **-9.90%** vs FLAC `-8`, **-2.53%** vs SCM3, **-0.74%** vs v2 fast64 |
| **Raw signal** (SF neural, native POD5) | `chrom_acc_576.pod5` (245,311,232 B) | **226,750,552 B** = 6.4155 b/s (chrom_128 model, lr 0.003) | VBZ 244,780,185 B; FLAC `-8` 242,558,776 B; SCM3 230,175,242 B (8M) / 229,329,414 B (64M) | **-7.37%** vs VBZ, **-6.52%** vs FLAC `-8`, **-1.49% / -1.12%** vs SCM3 |
| **Raw signal** (SF neural, ONTR) | `signal_subset.ontr` (138,208,120 B) | **55,669,815 B** = 6.4454 b/s (ss_128 model, lr 0.003) | VBZ 59,830,803 B; FLAC `-8` 59,259,707 B; SCM3 56,092,001 B | **-6.95%** vs VBZ, **-6.06%** vs FLAC `-8`, **-0.75%** vs SCM3 |
| **Raw signal** (SCM3, fast) | `plasmid_556.pod5` (556,222,416 B) | **511,722,541 B** = 6.2583 bits/sample | VBZ 553,997,927 B; FLAC `-8` 553,602,435 B | **-7.63%** vs VBZ, **-7.56%** vs FLAC `-8` |
| **Raw signal** (SCM3, fast) | `chrom_acc_576.pod5` (245,311,232 B) | **230,175,242 B** (8M) / **229,329,414 B** (64M) = 6.5124 / 6.4885 b/s | VBZ 244,780,185 B; FLAC `-8` 242,558,776 B | **-5.97% / -6.31%** vs VBZ, **-5.11% / -5.45%** vs FLAC `-8` |
| **Raw signal** (SCM3, native POD5, legacy zstd 1.5.0) | `hg002_paw71238_10.pod5` (479,362,680 B) | **449,754,503 B** (8M) / **447,939,273 B** (64M) = 6.4988 / 6.4725 b/s | verbatim 480,002,959 B; VBZ 478,084,019 B; FLAC `-8` 474,217,583 B | **-6.30% / -6.68%** vs verbatim, **-5.93% / -6.31%** vs VBZ, **-5.16% / -5.54%** vs FLAC `-8` |
| **Raw signal** (SCM3, ONTR) | `signal_subset.ontr` (138,208,120 B) | **56,092,001 B** = 6.4942 b/s | VBZ 59,830,803 B; FLAC `-8` 59,259,707 B | **-6.25%** vs VBZ, **-5.35%** vs FLAC `-8` |
| **Raw signal** (FST2 fast tier, Wave 8A2) | `plasmid_subset.ontr` (292,207,140 B) | **116,636,621 B** = 6.3866 b/s (8M blocks, 20 blocks; 1M 116,011,904 B) | SCM3 8M 115,546,883 B; SFSH 8M 119,658,273 B | +0.94% vs SCM3 8M (-2.53% vs SFSH 8M) |
| **Raw signal** (FST2 fast tier, Wave 8A2) | `signal_subset.ontr` (138,208,120 B) | **56,578,012 B** = 6.5505 b/s (8M blocks, 16 blocks) | SCM3 8M 56,307,718 B / 64M 56,092,001 B; SFSH 8M 57,364,988 B; SF v3 55,669,815 B; VBZ 59,830,803 B | +0.48% vs SCM3 8M (+0.87% vs SCM3 64M), -1.37% vs SFSH 8M, +1.63% vs SF v3, -5.44% vs VBZ |
| **Raw signal** (FST2 fast tier, Wave 8A2) | `plasmid_556.pod5` (556,222,416 B) | **516,167,464 B** = 6.3127 b/s (8M blocks, 91 blocks) | SCM3 8M 511,722,541 B; SFSH 8M 529,901,363 B; SF v3 498,773,529 B; VBZ 553,997,927 B | +0.87% vs SCM3 8M (-2.59% vs SFSH 8M), -6.83% vs VBZ, +3.49% vs SF v3 |
| **FASTQ** (neural quality, FQZ10) | `gm24631_271.fastq.gz` (246,637,171 raw B) | **76,398,740 B** = 4.9685 bits/base (SME-host default T=128; canonical `ONTZIP_SME=0`/non-SME 76,397,192 B = 4.9684 bits/base) | FQZ5 81,837,569 B; SPRING 85,078,528 B; zstd `-19` 98,851,859 B | **-6.65%** vs FQZ5, **-10.20%** vs SPRING, **-22.71%** vs zstd `-19` (-22.71% canonical) |
| **FASTQ** (neural quality, FQZ10, high-coverage) | `zymo_gut_200k.fastq.gz` (711,760,223 raw B) | **153,543,279 B** = 3.8664 bits/base (SME-host default T=128; canonical 153,541,720 B = 3.8663 bits/base) | CoLoRd 183,765,606 B; SPRING 207,489,536 B; FQZ5 166,825,140 B | **-16.45%** vs CoLoRd, **-26.00%** vs SPRING, **-7.96%** vs FQZ5 |
| **FASTQ** (neural quality, FQZ10, 16S amplicon) | `bact_16s_barcode05.fastq` (1,039,248,644 B) | **269,986,436 B** = 4.2136 bits/base (SME-host default T=128; canonical 269,984,876 B = 4.2136 bits/base) | CoLoRd 310,677,652 B; SPRING 348,765,696 B; FQZ5 304,722,400 B | **-13.10%** vs CoLoRd, **-22.59%** vs SPRING, **-11.40%** vs FQZ5 |
| **FASTQ** (FQZ5, high-coverage) | `zymo_gut_200k.fastq.gz` (711,760,223 raw B) | **166,825,140 B** = 4.2009 bits/base | CoLoRd 183,765,606 B; SPRING 207,489,536 B | **-9.22%** vs CoLoRd, **-19.60%** vs SPRING |
| **FASTQ** (FQZ5, 16S amplicon) | `bact_16s_barcode05.fastq` (1,039,248,644 B) | **304,722,400 B** = 4.7557 bits/base | CoLoRd 310,677,652 B; SPRING 348,765,696 B | **-1.92%** vs CoLoRd, **-12.63%** vs SPRING |
| **FASTQ** (FQZ1 8M default) | `gm24631_271.fastq.gz` (246,637,171 raw B) | **87,700,166 B** = 5.703 bits/base | SPRING 85,078,528 B; zstd `-19` 98,851,859 B | +3.1% vs SPRING, **-11.3%** vs zstd `-19` |
| **FASTQ** (FQZ4 v2 64M) | `gm24631_271.fastq.gz` (246,637,171 raw B) | **85,626,905 B** = 5.5687 bits/base (current `--codec fastq --block-size 64M`) | SPRING 85,078,528 B; zstd `-19` 98,851,859 B | +0.64% vs SPRING, **-13.38%** vs zstd `-19` |
| **FASTQ** (FQZ4 v1 (cm) single-block, historical) | `gm24631_271.fastq.gz` (246,637,171 raw B) | **81,940,062 B** = 5.3289 bits/base (decode-only; not emitted by current CLI) | SPRING 85,078,528 B; zstd `-19` 98,851,859 B | **-3.7%** vs SPRING, **-17.11%** vs zstd `-19` |
| **FASTQ** (`--ref`) | `demo_tumor` FASTQ (480,143,295 B) | **117,395,892 B** = 4.2408 bits/base | gzip `-9` 206,484,804 B | **-43.1%** vs gzip `-9`; 4.09x vs raw |
| **BAM** (max compression) | `demo_tumor.bam` (207,601,904 B BGZF) | **91,593,234 B** = 3.2640 bits/base (BAMZ v6 `--ref`, 6 MiB default blocks; normal 41,653,647 B, demo 30,208,111 B; explicit `--block-size 32M` reproduces 91,470,017 B = 3.2596 bits/base, normal 41,563,780 B, demo 30,126,526 B) | CRAM v3.1 110,211,169 B; CRAM v3.1 L9 109,816,467 B; BAMZ v5 92,390,658 B; BAMZ v4 93,540,363 B; BAMZ v3 95,011,691 B | **-16.89%** vs CRAM v3.1, **-0.86%** vs BAMZ v5, **-2.08%** vs BAMZ v4, **-3.60%** vs BAMZ v3 (-17.01% / -0.9965% at 32 MiB) |
| **BAM** (fast path) | `demo_tumor.bam` | **109,754,801 B** = 3.9112 bits/base (BAMZ v1 rANS `--ref`) | CRAM v3.1 L9 109,816,467 B | -0.06% vs CRAM v3.1 L9; decode **222 MB/s 1T / 570 MB/s 4T** |
| **BAM** (native CRAM v2) | `demo.bam` (69,977,139 B BGZF) | **39,451,705 B** = 4.4187 bits/base (`--codec cram --ref`, container; stream 39,451,337 B) | samtools CRAM v3.1 53,936,592 B; CRAM v3.1 L9 53,724,957 B; CRAM v3 41,417,516 B | **-26.86%** vs CRAM v3.1, **-4.75%** vs CRAM v3 (tumor 109,229,271 B -0.89% vs samtools; normal 47,818,130 B -0.80%) |
| **VCF** | `giab_hg001_happy.vcf.gz` (102,304,634 B BGZF) | **20,601,834 B** container (payload 20,599,546 B) = 28.1409 bits/variant (VCF4) | BGZF 102,304,634 B; zstd `-19` 66,491,739 B; VCF3 21,033,368 B | **-79.86%** vs BGZF, **-69.02%** vs zstd `-19`, **-2.052%** vs VCF3 |
| **VCF** (SV Tier 1) | `hg002_sv_tier1_v0.6.vcf.gz` (25,738,211 B BGZF) | **10,469,194 B** container (payload 10,468,826 B) = 1131.62 bits/record (VCF4) | BGZF 25,738,211 B; VCF3 10,472,603 B; zstd `-19` 16,030,030 B | **-59.32%** vs BGZF, **-34.69%** vs zstd `-19`, **-0.033%** vs VCF3 |
| **VCF** (SUP SV) | `hg002_sup_wf_sv.vcf.gz` (44,040,868 B BGZF) | **20,639,970 B** container (payload 20,638,834 B) = 4611.38 bits/record (VCF4) | BGZF 44,040,868 B; VCF3 20,641,831 B; zstd `-19` 27,675,858 B | **-53.13%** vs BGZF, **-25.42%** vs zstd `-19`, **-0.009%** vs VCF3 |
| **BED** | `giab_hg001_happy.bed` (166,794,900 B) | **10,745,826 B** root ONTZ (BEDZ container 10,745,551 B) = 15.522x raw (BEDZ v2) | zstd `-19` 31,688,298 B; gzip `-9` 41,036,094 B; BEDZ v1 11,339,335 B | **-66.09%** vs zstd `-19`, **-73.81%** vs gzip `-9`, **-5.24%** vs BEDZ v1 |
| **BED** (BED18 pileup) | `chrom_acc_pba15156_pileup_A0.bed.gz` (417,539,127 raw / 55,948,955 BGZF) | **7,134,583 B** root ONTZ (BEDZ container 7,133,924 B) = 58.529x raw (BEDZ v2) | zstd `-19` 38,688,528 B; original BGZF 55,948,955 B; BEDZ v1 10,527,309 B | **-81.56%** vs zstd `-19`, **-87.25%** vs BGZF, **-32.23%** vs BEDZ v1 |
| **Parquet table** | FASTQ `gm24631` table | **84,034,209 B** (core 84,033,981 B) | Parquet zstd L19 94,730,381 B | **-11.3%** vs Parquet L19 |
| **Parquet table** | SAM `demo_tumor` table | **109,755,205 B** (`--ref`; core 109,754,545 B; no-ref 117,063,668 B) | Parquet zstd L19 130,076,336 B; CRAM v3.1 L9 109,816,467 B | **-15.6%** vs Parquet L19 (`--ref`), **-10.0%** no-ref; **-0.06%** vs CRAM L9 |
| **ONTC corpus archive** (16 members) | representative corpus (2,600,545,666 B raw) | **1,724,511,114 B** (`678a5f92…`; Wave 6E manifest, BAMZ v4 + FQZ9 + SF fast64 + B5Z3 + recipes/dedup) | previous archive 1,774,225,934 B (`c9351e11…`); tar+zstd -19 2,342,583,675 B | **-2.80%** vs previous archive (**14,230,301 B under the 1,738,741,415 B target**), **-33.69%** vs raw, **-26.38%** vs tar+zstd |
| **ONTC corpus archive + CRAM recipe** (16 members) | representative corpus (2,600,545,666 B raw) | **1,610,350,362 B** (`0591251f…`; Wave 7C: CRAM recipe `CRR1` + Wave 6A/6B/6C codecs) | ONTC v2 1,724,511,114 B (`678a5f92…`); tar+zstd -19 2,342,583,675 B | **-6.620%** vs ONTC v2 (**-114,160,752 B**; recipe-attributable **-110,500,616 B / -6.408%**), **-38.08%** vs raw, **-31.26%** vs tar+zstd |
| **ONTC corpus archive + v3 headroom** (16 members) | representative corpus (2,600,545,666 B raw) | **1,590,048,095 B** (`6a539e66…`; Wave 8D: ONTC v2 metadata + per-block LZMA + SV-VCF4 routing) | Wave 7C 1,610,350,362 B (`0591251f…`); tar+zstd -19 2,342,583,675 B | **-1.261%** vs Wave 7C (**-20,302,267 B**: metadata -5,438,094 B, blocks -14,864,173 B), **-38.86%** vs raw, **-32.12%** vs tar+zstd |
| **ONTC corpus archive + v3 headroom (final build)** (16 members) | representative corpus (2,600,545,666 B raw) | **1,588,552,216 B** (`41e44ef4…`; Wave 8 H2f: ONTC v2 metadata + per-block LZMA + SV-VCF4 routing + BAMZ v6 bam2 members) | Wave 8D 1,590,048,095 B (`6a539e66…`, BAMZ v5 members); Wave 7C 1,610,350,362 B (`0591251f…`); tar+zstd -19 2,342,583,675 B | **-1.354%** vs Wave 7C (**-21,798,146 B**), **-0.094%** vs Wave 8D (**-1,495,879 B** from BAMZ v6 members), **-38.91%** vs raw, **-32.19%** vs tar+zstd |
| **ONTC corpus archive (Wave 13+14 H2j final build)** (16 members) | representative corpus (2,600,545,666 B raw) | **1,584,145,154 B** (`d3d94ace…`; H2j: DNA-CM FASTA blocks + CRAM recipe + VCF4 routing + 6 MiB BAMZ v6 + T=128 FQZ10; 174,436 chunks, 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM) | H2i 1,583,848,593 B (`90715720…`); Wave 8 H2f 1,588,552,216 B (`41e44ef4…`); tar+zstd -19 2,342,583,675 B | **+0.0187%** vs H2i (**+296,561 B** from the 6 MiB BAMZ and T=128 FQZ10 defaults), **-0.2774%** vs H2f (**-4,407,062 B**), **-39.08%** vs raw, **-32.38%** vs tar+zstd |
| **ONTC corpus archive (Wave 15B H2k final build)** (16 members) | representative corpus (2,600,545,666 B raw) | **1,583,780,097 B** (`f06553d5…`; Wave 15B: ONTC DNA-CM2 codec 4 on 28 DNA blocks + CRAM recipe + VCF4 routing + 6 MiB BAMZ v6 + T=128 FQZ10; 174,436 chunks, 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM2; verify OK 16/16) | Wave 13+14 H2j 1,584,145,154 B (`d3d94ace…`); −365,057 B (−0.0230%) = −365,052 B DNA blocks + −5 B metadata comp; tar+zstd -19 2,342,583,675 B | *
| **ONTC corpus archive (Wave 15D H2k final build)** (16 members) | representative corpus (2,600,545,666 B raw) | **1,583,113,580 B** (`dd90b38b…`; Wave 15D: structured FQZ10 headers + structured BLOW5 metadata on DNA-CM2 codec 4 + CRAM recipe + VCF4 routing + 6 MiB BAMZ v6 + T=128 FQZ10; 174,254 chunks, 211 blocks: 150 raw, 33 zstd, 0 LZMA, 28 DNA-CM2; verify OK 16/16; plasmid_basecalls routing unchanged `fastq-cons`) | Wave 15B H2k 1,583,780,097 B (`f06553d5…`); Wave 13+14 H2j 1,584,145,154 B (`d3d94ace…`); tar+zstd -19 2,342,583,675 B | * |
| **Joint FASTQ+BAM archive** (ONTC `bam-fastq` recipe) | `demo_tumor.bam` + `tumor.fastq` + `chr20.fna` (927,732,029 B decoded raw) | **107,161,847 B** (`aded78c0…`; self-contained incl. 65,518,244 B chr20 ref; FASTQ member = 44 B BFQ1 recipe, zero exceptions, adds 105 B) | BAMZ v5 92,390,658 B + xz -9e 127,607,952 B = 219,998,610 B; ontzip FQZ5/cons 24M pair 256,710,921 B | **-51.29%** vs strongest per-file pair (**48.71%** of pair), **-58.26%** vs FQZ5/cons pair; 3.8713 bits/FASTQ base; content-level estimate ~92,428,943 B (S3 projection, not measured) |
| **Joint FASTQ+BAM archive (ONTC v2 writer)** (ONTC `bam-fastq` recipe) | `demo_tumor.bam` + `tumor.fastq` + `chr20.fna` (927,732,029 B decoded raw) | **105,824,256 B** (`cfb3f536…`; self-contained incl. 64,444,167 B chr20 ref; BAMZ v6 bam2 member 91,470,017 B + 44 B BFQ1 FASTQ recipe; `corpus verify` OK 3/3; H2i measurement, not re-run in H2j) | Wave 7A v1 107,161,847 B (`aded78c0…`); BAMZ v6 91,470,017 B + xz -9e 127,607,952 B = 219,077,969 B | **-1.248%** vs Wave 7A (**-1,337,591 B**), **-51.90%** vs strongest per-file pair (**48.10%** of pair), **-58.78%** vs FQZ5/cons pair; 3.8229 bits/FASTQ base |

Rows listed in the final-build provenance table were re-run on `2112a80` (codec outputs are
identical on the Wave 5G build `2ed84946…`); the Parquet table rows were re-measured on
`2112a80` by the Wave 5A audit (FASTQ 84,034,209 B archive / 84,033,981 B core; SAM `--ref`
109,755,205 B archive / 109,754,545 B core; no-ref 117,063,668 B archive / 117,063,008 B core;
+7 B vs earlier FASTQ docs); `--ref` FASTQ and FQZ4 v1 historical retain their wave-build
values noted in [docs/BENCHMARKS.md](docs/BENCHMARKS.md).

**FAST5 and SLOW5/BLOW5:** whole-file native codecs wrap the inner F5Z2/F5Z3 (FAST5) or
B5Z2/B5Z3 (SLOW5/BLOW5) stream in ONTZ STORE chunks (mapping A). On
`PAF27096_pass_d9de0dac_0.fast5` (149,411,680 B), `--codec fast5` produces 93,610,396 B
(inner F5Z2 93,609,580 B, 12 blocks) and `--codec fast5-sf --model model_paf_fast5_fast64.sfm`
produces 92,943,292 B on build `2112a80` (unchanged on Wave 5G; inner F5Z3; 92,945,118 B was the pre-Wave-2G4
SF number). On `uhr_rna004_20k.blow5` (719,411,836 B), `--codec blow5` produces 655,480,870 B
(inner B5Z2 version 4 structured metadata, 79 blocks; baseline 655,761,223 B, inner 655,756,119 B) and
`--codec blow5-sf --model model_uhr_fast64.sfm --sf-lr 0.003 --sf-bias-mode 15` produces
644,623,093 B on build `36f29713…` (version 4 structured metadata; baseline 644,903,446 B;
inner B5Z3 baseline 644,899,152 B). ONTZ framing adds 112 B
for a 1-block container (16 B header + 40 B block header + 56 B footer). All round-trips are
byte-exact (SHA-256).

**Container:** ONTZ v1 is a seekable, checksummed (CRC32C + XXH64) block container with
independent blocks, parallel encode/decode, stdin/stdout streaming, and **< 64 MB constant RAM**
on arbitrarily large streams for the streaming container path (STORE/delta/signal fast; measured
≤ 64.1 MB / 61.1 MiB). Codec-specific peak RSS is higher: the 1T pooled POD5 decode path is
1.02 GB on plasmid 1T / 1.15 GB on HG002 64M 1T (4T: 316–347 MB; 8M 4T: 81 MB); FQZ9 gm
0.65/0.78 GB, zymo 1.72/1.55 GB, 16S 2.36/2.84 GB; SF v3 fast64 plasmid 4.00/2.08 GB; BAMZ v4
tumor 0.93 GB enc; ONTC create 4.55 GB (peak footprint 4.75 GB with SF fast64); see [docs/BENCHMARKS.md](docs/BENCHMARKS.md). **Platform layer:** profiles
(`fast`/`balanced`/`max`/`archive`), versioned codec registry, `ontzip.info.v1` JSON inspection,
footer block index + `.oidx` record index with block/range/record/read random access, `verify`,
resynchronizing `recover`, `bam2sam`/`pod5-to-ontr` interop, atomic file output, streaming gzip
FASTQ input, and `bench-random`/`bench-recovery` (see [docs/PLATFORM.md](docs/PLATFORM.md)).
**Portability:** native macOS arm64 build plus a local `make linux` cross-compile to a static
`x86_64-unknown-linux-musl` binary via `zig cc` (no Docker). Runtime execution on x86-64 Linux
is verified on GitHub Actions `ubuntu-latest` via `.github/workflows/linux-verify.yml`, which
runs the prebuilt release binary without installing Blood/Zig or compiling in CI (run
53137245545, 2027-01-01 on the Wave 13+14 H2j build `3b53e1e7…`: asset sha256 verified,
selftest 34/34, corpus selftest OK, legacy conformance 50/50 (16 legacy, 34 current), 9
byte-exact round-trips; previous runs 53097702144 on the v1.0.1 release build `cc915742…`,
53068715636 on the Wave 10 H2h candidate `2cfa8746…` and 53027258651 on the v1.0.0 release
build `4d847616…`).

## Quick start

For a fully verified walkthrough — exact commands, expected sizes and SHA-256 hashes for
ONTR, POD5, FASTQ, BAM/BAM2, VCF, BED, Parquet tables, ONTC archives, indexing and interop —
see [docs/QUICKSTART.md](docs/QUICKSTART.md).

Prerequisites: [Blood](https://github.com/anomalyco/blood) v0.0.28 (`~/.blood/bin/blood`), a C
compiler (clang 16+), and Zig 0.17.1 (`~/.local/bin/zig`) for `make linux`. Python 3 with
`numpy`, `zstandard`, `pod5`, and `pyarrow` is only needed for corpus tools and Parquet
interop.

```sh
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
git clone https://github.com/Timmy6942025/ontzip.git && cd ontzip
blood build                      # -> build/ontzip
make check                       # blood check + blood lint (0 findings)
make test                        # blood test: 304/304 with corpora/ (3 pod5 tests need corpora/chrom_acc_576.pod5)
make selftest                    # ./build/ontzip selftest: 34/34
make linux                       # -> build/ontzip-linux (static x86-64 ELF)
```

`blood test` needs the gitignored `corpora/chrom_acc_576.pod5` for 3 POD5 tests (and
`corpora/wave2/demo.bam` for the optional samtools cross-check); in a fresh clone without
`corpora/`, those 3 POD5 tests fail until the corpus is downloaded (see
[docs/DATASETS.md](docs/DATASETS.md)).

Compress and verify (streams from stdin/stdout; no decompressed temp files):

```sh
# Raw signal (ONTR v1): --codec signal = max compression; --codec auto = fast dwell default
./build/ontzip enc --codec signal --block-size 8M --threads 4 corpora/signal_subset.ontr /tmp/sig.ontz
./build/ontzip info /tmp/sig.ontz
./build/ontzip dec --threads 4 /tmp/sig.ontz - | shasum -a 256
# b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d  -  (matches corpus)

# FST2 fast high-ratio tier (Wave 8A; codec ID 1, magic FST2)
./build/ontzip enc --codec signal-fst2 --block-size 8M --threads 8 corpora/wave2/plasmid_subset.ontr /tmp/sig_fst2.ontz
./build/ontzip dec --threads 8 /tmp/sig_fst2.ontz - | shasum -a 256

# SF neural signal codec (codec 13): model embedded in the bitstream, decode needs no --model
./build/ontzip enc --codec signal-sf --model src/signal/sf/models/model_ss_128.sfm --sf-lr 0.003 --threads 4 corpora/signal_subset.ontr /tmp/sig_sf.ontz
./build/ontzip dec --threads 4 /tmp/sig_sf.ontz - | shasum -a 256
# b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d  -  (matches corpus)

# FAST5 and SLOW5/BLOW5: whole-file codecs; F5Z2/B5Z2 by default, F5Z3/B5Z3 with --model
./build/ontzip enc --codec fast5 --threads 4 in.fast5 /tmp/reads.fast5.ontz
./build/ontzip enc --codec fast5-sf --model model.sfm --threads 4 in.fast5 /tmp/reads.fast5.sf.ontz
./build/ontzip enc --codec blow5 --threads 4 in.blow5 /tmp/reads.blow5.ontz
./build/ontzip dec /tmp/reads.blow5.ontz - | shasum -a 256

# FASTQ: stream from gzip, never write the decompressed file to disk
gzip -dc corpora/gm24631_271.fastq.gz \
  | ./build/ontzip enc --codec fastq --block-size 8M --threads 4 - /tmp/reads.ontz
./build/ontzip dec --threads 4 /tmp/reads.ontz - | shasum -a 256
# 417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74  -  (matches corpus)

# Native POD5, BAM with reference, VCF, BED, and Parquet table mode
./build/ontzip enc --codec pod5 --threads 4 corpora/wave2/plasmid_556.pod5 /tmp/plasmid.ontz
./build/ontzip enc --codec bam2 --ref corpora/wave2/chr20.fna --threads 4 corpora/wave2/demo_tumor.bam /tmp/tumor.ontz
./build/ontzip enc --codec cram --ref corpora/wave2/chr20.fna --threads 4 corpora/wave2/demo_tumor.bam /tmp/tumor.cram.ontz
./build/ontzip dec --ref corpora/wave2/chr20.fna /tmp/tumor.cram.ontz /tmp/tumor.sam
./build/ontzip dec --ref corpora/wave2/chr20.fna external.cram /tmp/external.sam
./build/ontzip enc --codec vcf --threads 4 corpora/wave2/giab_hg001_happy.vcf.gz /tmp/happy.ontz
./build/ontzip enc --codec bed --threads 4 corpora/wave4/bed/giab_hg001_happy.bed /tmp/happy.bed.ontz
./build/ontzip table enc --mode auto input.pqt0 /tmp/table.ontz

# Platform layer: profiles, JSON inspection, verification, random access, recovery, interop
./build/ontzip profiles --json
./build/ontzip info --json --deep /tmp/sig.ontz
./build/ontzip verify /tmp/sig.ontz
./build/ontzip index build /tmp/sig.ontz /tmp/sig.oidx
./build/ontzip get-record /tmp/sig.ontz 0 /tmp/read0.ontr
./build/ontzip recover /tmp/sig.ontz /tmp/recovered.ontr --rebuild
./build/ontzip bam2sam --ref corpora/wave2/demo.fasta corpora/wave2/demo.bam - | shasum -a 256

# Platform v2: .oidx v2 region/record/read access, PQT0 table routing, streaming bench
./build/ontzip index build /tmp/sig.ontz --index full --json
./build/ontzip get-region /tmp/bam.ontz chr20 100000 110000 /tmp/region.bin --ref corpora/wave2/chr20.fna
./build/ontzip get-read /tmp/pod5.ontz <uuid> /tmp/read.bin   # ONTR record with requested read_id UUID in the 54 B header
./build/ontzip enc --codec auto corpora/wave2/happy_200k.pqt0 /tmp/happy.pqtz --json
./build/ontzip dec /tmp/happy.pqtz /tmp/happy.pqt0 --json

# ONTC corpus archive: many files, CDC dedup, recipes, in-process ONTZ codecs
./build/ontzip corpus create manifest.tsv /tmp/corpus.ontc --threads 4
./build/ontzip corpus info /tmp/corpus.ontc
./build/ontzip corpus verify /tmp/corpus.ontc --threads 4
./build/ontzip corpus extract /tmp/corpus.ontc path/to/member - | shasum -a 256
./build/ontzip corpus range /tmp/corpus.ontc path/to/member 1000000 1000000 /tmp/part.bin

# Joint FASTQ+BAM archive: FASTQ member references an earlier ONTZ BAM member (column 3)
printf 'chr20.fna\tref\tchr20.fna\t\tchr20.fna\ndemo_tumor.bam\tontz+recipe\tchr20.fna\tbam2\tdemo_tumor.bam\ntumor.fastq\tbam-fastq\tdemo_tumor.bam\t\ttumor.fastq\n' > /tmp/joint.tsv
./build/ontzip corpus create /tmp/joint.tsv /tmp/joint.ontc --threads 4 --min-chunk 1048576 --max-chunk 8388608 --mask-bits 20

# Cross-member CRAM recipe: CRAM member references an earlier SAM-identical ONTZ BAM2 member
printf 'corpora/wave2/chr20.fna\tref\tchr20.fna\t\tchr20.fna\ncorpora/wave2/demo_tumor.bam\tbest\tchr20.fna\t\t-\ncorpora/wave4/corpus/demo_tumor.v31.cram\tbest\tchr20.fna\t\t-\n' > /tmp/cram.tsv
./build/ontzip corpus create /tmp/cram.tsv /tmp/cram.ontc --threads 12
./build/ontzip corpus extract /tmp/cram.ontc corpora/wave4/corpus/demo_tumor.v31.cram - --threads 12 | shasum -a 256
```

CLI summary (full reference in [docs/USAGE.md](docs/USAGE.md)):

```
ontzip enc   [--profile fast|balanced|max|archive] [--codec auto|signal|signal-fast|signal-rice|signal-levels|signal-speed|signal-speed-rice|signal-edge|signal-scm|signal-scm2|signal-scm3|signal-fst2|signal-sf|fastq|fastq-cons|fqz5|fastq-nn|fqz9|bam|bam2|cram|vcf|bed|pod5|fast5|fast5-sf|slow5|slow5-sf|blow5|blow5-sf|store|delta]
             [--signal-mode max|fast|rice|levels|speed|speed-rice|edge|scm|scm2|scm3|fst2] [--ref <ref.fa>] [--model <model>] [--sf-lr F] [--sf-decay F] [--sf-bias-mode N] [--sf-ad-lr-w F] [--sf-ad-group-mode N] [--block-size N] [--threads N] [--verify] [--index] [--random-access] [--chunk-bases N] [--json] [in] [out]
ontzip dec   [--threads N] [--ref <ref.fa>] [--model <model>] [--json] [in] [out]
ontzip info  [--json] [--deep] [--ref <ref.fa>] [--index <sidecar>] <file>
ontzip verify [--json] [--ref <ref.fa>] <file>
ontzip profiles [--json]
ontzip codecs [--json]
ontzip index build <container> [sidecar] [--ref <ref.fa>] [--checkpoints N] [--index full|coarse|none] [--json]
ontzip index show <sidecar> [--json]
ontzip get-block <container> <seq> [out] [--index <sidecar>] [--ref <ref.fa>]
ontzip get-range <container> <offset> <length> [out] [--index <sidecar>] [--ref <ref.fa>]
ontzip get-record <container> <ordinal> [out] [--index <sidecar>] [--ref <ref.fa>]
ontzip get-read <container> <uuid> [out] [--index <sidecar>] [--ref <ref.fa>]
ontzip get-region <container> <chrom> <start> <end> [out] [--index <sidecar>] [--ref <ref.fa>]
ontzip recover <container> [out] [--rebuild] [--ref <ref.fa>] [--report path] [--json]
ontzip bam2sam [in] [out] [--ref <ref.fa>]
ontzip bench [--codec ...] [--signal-mode ...] [--ref <ref.fa>] [--model <model>] [--sf-lr F] [--sf-decay F] [--sf-bias-mode N] [--sf-ad-lr-w F] [--sf-ad-group-mode N] [--block-size N] [--threads N] [--breakdown] [file]
ontzip bench-random <container> [--samples N] [--seed N] [--range-len N] [--index <sidecar>] [--ref <ref.fa>] [--json]
ontzip bench-recovery <container> [--ref <ref.fa>] [--json]
ontzip table enc|dec [--mode auto|columnar|fastq] [in] [out]
ontzip corpus create <manifest.tsv|files...> <out.ontc> [--block-size N] [--level N] [--min-chunk N] [--max-chunk N] [--mask-bits N] [--codec-block-size N] [--threads N]
ontzip corpus info|list|verify <archive.ontc>
ontzip corpus extract <archive.ontc> <member> [out|-] [--threads N]
ontzip corpus range <archive.ontc> <member> <offset> <len> <out>
ontzip corpus ref <archive.ontc> <ref-name> <out> [--threads N]
ontzip corpus selftest
ontzip selftest
ontzip pod5-to-ontr <in.pod5> <out.ontr> [--stride N] [--limit N]
ontzip --help | -h | help
```

`in`/`out` omitted or `-` means stdin/stdout. `--codec auto` detects ONTR, FASTQ, POD5, BAM/BGZF,
VCF, BED/BED.gz/BGZF, CRAM (decode-only), FAST5, SLOW5/BLOW5, and Parquet, and falls back to
DELTA/STORE for anything else. `--codec fast5`/`slow5`/`blow5` encode whole files to F5Z2/B5Z2;
`fast5-sf`/`slow5-sf`/`blow5-sf` require `--model <model.sfm>` and emit F5Z3/B5Z3 with the
embedded model (decode needs no `--model`); `--ref` is rejected; `--index` builds a `.oidx`
read index for `get-record`/`get-read` (FAST5 raw Signal bytes; SLOW5/BLOW5 original record
bytes). For BED, gzip/BGZF input is stored decompressed and `dec` emits plain BED
(logical lossless). `--codec cram` requires a BAM file path and `--ref`; CRAM decode requires
`--ref` and writes SAM directly to the output path; external CRAM is auto-detected by its
`CRAM` magic. `--codec signal-sf` requires `--model <model.sfm>` for encode/bench and ONTR or
POD5 file input; decode reads the embedded model and needs no `--model`; `--sf-lr`/`--sf-decay`/
`--sf-ad-lr-w` are in 0..1, `--sf-bias-mode` is 0..23, and `--sf-ad-group-mode` is -1..23
(`-1` = follow `--sf-bias-mode`). `enc` without `--profile` keeps the legacy defaults (codec `auto`, signal mode
`fast`, 8 MiB blocks); `--profile` selects the 4×6 plan in
[docs/PLATFORM.md](docs/PLATFORM.md). `enc`/`dec`/`table` write file outputs to a sibling temp
file and rename on success; gzip FASTQ/ONTR inputs are stream-decompressed automatically (not
with `--ref`, `fastq-cons`, or `fastq-nn`); `fastq-nn` (FQZ9) encodes whole FASTQ files with
the built-in gm model or `--model <model.bin>` (decode needs no model file; `--threads` 1..4;
`--ref` rejected; `--random-access`/`--chunk-bases`/`--index` emit a v2 chunked archive for
record/range access); `table` rejects `--threads`, `--ref`, and unknown `--mode` values
(including `sam`).

## Python API

A pure-standard-library Python package under [`python/`](python/) wraps the built binary for
labs and pipelines that call ONTZ from Python (`pip install ./python`; no third-party
dependencies, Python 3.9+). It provides typed `encode`, `decode`, `verify`, `info`,
`index_build`, `get_record`, `get_region`, `get_block`, a raw `run(*args)` escape hatch, an
`Ontzip(bin_path)` class, and `OntzipError` mapping CLI exit codes 0/1/2.

```python
import ontzip

result = ontzip.encode("reads.fastq", "reads.fastq.ontz", codec="fastq", threads=4)
assert ontzip.verify("reads.fastq.ontz").ok
raw = ontzip.decode("reads.fastq.ontz")      # bytes; or pass an output path
meta = ontzip.info("reads.fastq.ontz")       # ontzip.info.v1 dict
```

Binary discovery checks `ONTZIP_BIN`, then `ontzip` on `PATH`, then `build/ontzip`. Tests:
`python3 -m unittest discover -s python/tests -v` (skip cleanly without a binary). Full
reference, exit codes, streaming/memory behaviour, limitations, and the shared-library
feasibility findings: [docs/PYTHON_API.md](docs/PYTHON_API.md).

## C library (libontzip)

A native C ABI (`libontzip`, ABI version 1, library version `1.0.1`) lets C/C++ programs
and Python `ctypes` embed ONTZ in-process without spawning the CLI. It wraps the same
in-process platform API (no shelling out): file encode/decode/verify, info JSON, and
buffer encode/decode with caller-freed output (`ontzip_free`).

```sh
make lib          # build/libontzip.dylib + build/libontzip.a + generated headers
make lib-test     # C smoke (shared + static) + Python ctypes smoke
```

```c
#include <libontzip.h>
ontzip_encode_file("reads.fastq", "reads.ontz", "fastq", 4, NULL, NULL);
ontzip_buf info = ontzip_info_json("reads.ontz", NULL);
if (info.status == 0) fputs((char *)info.data, stdout);
ontzip_free(info.data);
```

The C ABI lives in `lib/capi.blood` and is staged into a temporary package by
`tools/build_lib.sh`, so `build/ontzip` and `build/ontzip-linux` stay byte-identical to the
CLI-only build (`846289b7…` / `3b53e1e7…` on the Wave 13+14 H2j build; v1.0.1 release `999bfd1d…` / `cc915742…`; earlier builds: Wave 10 H2h `bf2b6537…` / `2cfa8746…`, intermediate Wave 10B `f8f79678…` / `7bc7bd37…`). Full ABI reference, C
and Python `ctypes` examples, ownership, thread-safety, error codes, limitations, and
verification: [docs/C_LIBRARY.md](docs/C_LIBRARY.md).

## Architecture

ONTZ is a block-oriented container around pluggable codecs. Blocks are independent, so encode
and decode parallelize trivially and a corrupted block never poisons its neighbours.

```mermaid
flowchart LR
    IN[raw input: ONTR / FASTQ / POD5 / FAST5 / SLOW5 / BAM / VCF / BED / table] --> BR[BlockReader<br/>record-aligned blocks]
    BR --> Q[parallel pipeline<br/>bounded in-flight]
    Q --> ENC[codec encode<br/>STORE / DELTA / SIGNAL / FASTQ / POD5 / FAST5 / SLOW5 / BAM / BAM2 / CRAM / VCF / BED]
    ENC --> FR[block frame<br/>OBLK + CRC32C + XXH64]
    FR --> OUT[ONTZ v1 stream<br/>header + blocks + OIDX footer]
    OUT --> DEC[decoder<br/>codec dispatch by magic]
    DEC --> VER[verify comp CRC32C, raw CRC32C, raw XXH64]
    VER --> RAW[exact original bytes]
```

- **Container:** 16-byte file header (`ONTZ`, version 1, codec, flags, block_size, CRC32C),
  40-byte block frames (`OBLK`, codec, flags, hdr_len, seq, raw_len, comp_len, raw CRC32C,
  comp CRC32C, raw XXH64, frame CRC32C), optional `OIDX` index footer for seeking. See
  [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for the exact layout and limits.
- **Codecs:** `STORE` (0), `SIGNAL` (1), `FASTQ` (2), `DELTA` (3), `POD5` (4), `BAM` (5),
  `VCF` (6), `BAM2` (7), `FAST5` (8; format ID `FORMAT_FAST5 = 10`), `SLOW5` (9; format ID
  `FORMAT_SLOW5 = 11`), `BED` (10; format ID `FORMAT_BED = 8`), `CRAM` (11; format ID
  `FORMAT_CRAM = 9`), `FASTQ_NN` (12; format ID `FORMAT_FASTQ = 2`), `SIGNAL_SF` (13; SF neural
  signal codec). Signal payload magics: `SEDG`, `SCM1`, `SCM2`, `SCM3`, `SLVL`, `SFSH`, `SDW1`,
  `SFST`, legacy `SKAL`; SF: `SF01` (ONTR), `P5MD`/`SFMD`/`SFEB`/`P5SG`/`P5FB` (POD5). FASTQ: `FQZ1`,
  `FQZ4` v1/v2, `FQZ3`, `FQZ5`, `FQZ9`, `FQZR`, legacy `FQZ2`; FASTQ_NN: `FQZ9` v1/v2, legacy `FQZ6`
  (decode-only). FAST5: `F5Z2` (default) /
  `F5Z3` (SF model embedded). SLOW5/BLOW5: `B5Z2` (default) / `B5Z3` (SF model embedded). POD5:
  `P5MD`/`P5SG`/`P5FB`. BAM: `BAMZ` v1/v5 current, v2/v3/v4 decode-only. CRAM:
  `CRAM` v3 (CRAM v2 codec; blocks store raw CRAM v3.1 chunks, sequential). VCF: `VCF4` v1 /
  `VCFR` fallback, legacy `VCF3` v1 and `VCF1` v1 (VCF1/VCF2 payloads, decode-only). BED: `BEDZ` v2 current,
  v1 decode-only. Table: `PQTZ` v1 standalone table archive. BED gzip/BGZF input is stored
  decompressed; `dec` emits plain BED (logical lossless). See
  [docs/COMPATIBILITY.md](docs/COMPATIBILITY.md) for the full payload matrix and policy.
- **Checksums:** CRC32C (Castagnoli) + XXH64 per block; hardware CRC32C via
  `src/checksum_hw.c` (14.1 GB/s) and pure-Blood `xxh64_u2` (~24.5 GB/s).
- **Streaming:** bounded in-flight blocks, raw-buffer pool, stdin/stdout, no temp files.

## Codecs at a glance

| Data | Flags | Codec | Best result |
|---|---|---|---|
| Raw signal (ONTR/POD5) | `--codec signal`, `signal-scm3`, `signal-scm2`, `signal-scm`, `signal-speed`, `signal-rice`, `signal-levels`, `signal-edge`, `signal-fst2`, `--codec pod5` | SCM3 / SCM2 / SCM1 / SEDG / SFSH / SFST / SLVL / SDW1 / FST2 | POD5 plasmid **511,722,541 B** (6.2583 b/s, -7.63% vs VBZ); HG002 POD5 **447,939,273 B** at 64M (6.4725 b/s, -6.31% vs VBZ, byte-exact via legacy zstd 1.5.0); ONTR **56,092,001 B** (6.4942 b/s); SCM3/SCM2 v3 kernel decode **345 MB/s 1T** on signal_subset, **250–260 MB/s 1T** on plasmid POD5 (best 299.5 MB/s at load ~12.6); fast path `signal-speed` 602–704 MB/s 1T, 2.64–2.92 GB/s 8T |
| Raw signal (FST2 fast tier) | `--codec signal-fst2`, `--signal-mode fst2`, `--codec pod5 --signal-mode fst2` | FST2 (codec ID 1, magic `FST2`), 24-context EWMA + 144-symbol rANS, 64K chunks, 4-way decode | `plasmid_subset.ontr` 292,207,140 B → **116,636,621 B** = 6.3866 b/s (+0.94% vs SCM3 8M, -2.53% vs SFSH 8M; 1M blocks 116,011,904 B +0.40%); `signal_subset.ontr` → **56,578,012 B** = 6.5505 b/s (+0.48% vs SCM3 8M, -1.37% vs SFSH 8M, +1.63% vs SF v3); `plasmid_556.pod5` → **516,167,464 B** = 6.3127 b/s (+0.87% vs SCM3 8M, -6.83% vs VBZ, +3.49% vs SF v3); encode 4.7–6.6× SCM3 on ONTR (2.1–3.8× on POD5) but slower than SFSH (plasmid 125.9 vs 228.4; signal_subset 238.8 vs 563.5 MB/s); Wave 8A2 C decode kernel `bench` 8T dec **1291.9 MB/s** plasmid / **1467.7 MB/s** signal_subset (12T 1320.7 / 1459.5; 1T 392.1 / 243.5; Wave 8A Blood port 499.9 / 462.5) and 249.9 / 215.8 MB/s 8T on POD5; still behind SFSH 8T (1998.4 / 2673.1 / 335.7 / 364.9) and +0.48–0.94% vs SCM3 8M, so `--codec auto` unchanged; peak RSS 339 MB plasmid, 974 MB plasmid POD5 |
| Raw signal (SF neural) | `--codec signal-sf --model <model.sfm> [--sf-lr F] [--sf-decay F] [--sf-bias-mode N] [--sf-ad-lr-w F] [--sf-ad-group-mode N]` | SF01 (ONTR) / P5MD+SFMD+SFEB+P5SG+P5FB (POD5), codec ID 13 | plasmid POD5 v3 **498,773,529 B** (6.09998 b/s, -9.97% vs VBZ, -2.53% vs SCM3, -0.74% vs v2 fast64; model_plasmid_v3, ad_lr_w 1e-6, ad_group_mode 1); plasmid fast64 **502,486,508 B** (6.1454 b/s); ONTR signal_subset **55,669,815 B** (6.4454 b/s, -6.95% vs VBZ, -0.75% vs SCM3, ss_128); chrom **226,750,552 B** (6.4155 b/s); model embedded in bitstream; slow (~3–7 MB/s 4T under load; v3 384×3 ~48 min encode / ~48 min decode at 8T) |
| FASTQ | `--codec fastq`, `fastq-cons` (`fqz5`), `fastq-nn` (`fqz9`), `--ref` | FQZ10 (FQZ9 archive + SMix2 + LZMA model), FQZ5, FQZ4 v2, FQZ1, FQZ3, FQZ4 v1 (decode-only), FQZR | gm24631 **76,398,740 B** (FQZ10 SME-host default T=128, 4.9685 b/b, -6.65% vs FQZ5, -10.20% vs SPRING, -22.71% vs zstd -19; canonical `ONTZIP_SME=0`/non-SME 76,397,192 B = 4.9684 b/b); zymo **153,543,279 B** (FQZ10, 3.8664 b/b, -16.45% vs CoLoRd, -7.96% vs FQZ5; canonical 153,541,720 B); 16S **269,986,436 B** (FQZ10, 4.2136 b/b, -13.10% vs CoLoRd, -11.40% vs FQZ5; canonical 269,984,876 B); v2 gm 77,919,792 B; FQZ9 baseline 77,103,847 / 155,630,021 / 287,299,511 B; FQZ5 81,837,569 / 166,825,140 / 304,722,400 B; FQZ1 8M 87,700,166 B at 424 MB/s 1T; FQZ4 v2 64M 85,626,905 B; FQZ4 v1 (cm) single-block 81,940,062 B is historical/decode-only (current CLI emits FQZ4 v2 for blocks ≥ 16 MiB) |
| Aligned reads | `--codec bam`, `--codec bam2`, `--codec cram`, `--ref` | BAMZ v1 rANS (fast), BAMZ v6 learned quality model v5 + LZMA AUX + MM6 AUX_MM predict-from-SEQ + reference-aligned soft clips + columnar sections (max), native CRAM v2 (CRAM v3.1 stream) | tumor **91,593,234 B** (-16.89% vs CRAM v3.1, -0.86% vs BAMZ v5, -2.08% vs BAMZ v4, -3.60% vs BAMZ v3; 6 MiB default blocks; explicit `--block-size 32M` reproduces 91,470,017 B = -17.01% vs CRAM v3.1, -0.9965% vs BAMZ v5); normal **41,653,647 B** (32M 41,563,780 B); demo 30,208,111 B (32M 30,126,526 B); v1 rANS 109,754,801 B at 222 MB/s 1T / 570 MB/s 4T; CRAM tumor 109,229,271 B container (-0.89% vs samtools), normal 47,818,130 B (-0.80%), demo 39,451,705 B (-26.86%); level 6 default, level 9 optional via native API |
| Variants | `--codec vcf` | VCF4 columnar range coder with 8 persistent stream models + sparse reset (`VCF4` magic, `VCFR` fallback) | GIAB happy **20,601,834 B** container (payload 20,599,546 B; 28.1409 bits/variant, -79.86% vs BGZF, -69.02% vs zstd -19, -2.052% vs VCF3); 64M 20,593,624 B container; SV Tier 1 **10,469,194 B** (-59.32% vs BGZF, -0.033% vs VCF3); SUP **20,639,970 B** (-53.13% vs BGZF, -0.009% vs VCF3); streaming 4T GIAB enc 223 / dec 293 MB/s under shared load. Legacy VCF3/VCF2/VCF1 payloads decode (decode-only) |
| BED | `--codec bed` | BEDZ v2 columnar rANS (BED3–BED18; plain or gzip/BGZF input) | GIAB BED **10,745,826 B** root ONTZ (BEDZ container 10,745,551 B; -66.09% vs zstd -19, -73.81% vs gzip -9, -5.24% vs v1); BED18 pileup **7,134,583 B** root ONTZ (container 7,133,924 B; -81.56% vs zstd -19, -87.25% vs original BGZF, -32.23% vs v1); 32 MiB default blocks, `--block-size 64M` option; legacy BEDZ v1 decodes (decode-only) |
| FAST5 | `--codec fast5`, `fast5-sf --model <model.sfm>` | F5Z2 (default) / F5Z3 (SF), codec ID 8 | `PAF27096_pass_d9de0dac_0.fast5` 149,411,680 B → **93,610,396 B** (F5Z2, inner 93,609,580 B) / **92,943,292 B** (F5Z3 on build `2112a80` (unchanged on Wave 5G); 92,945,118 B pre-2G4 SF); `ssm1.fast5` 265,252 B → **55,685 B** (inner 55,573 B); byte-exact SHA-256 |
| SLOW5/BLOW5 | `--codec slow5`, `blow5`, `slow5-sf`, `blow5-sf` | B5Z2 (default) / B5Z3 (SF), codec ID 9 | `uhr_rna004_20k.blow5` 719,411,836 B → **655,480,870 B** (B5Z2 v4 structured metadata, 79 blocks; baseline 655,761,223 B) / **644,623,093 B** (B5Z3 v4 on build `36f29713…`; baseline 644,903,446 B); `test1.slow5` 20,281,193 B → **4,048,238 B** (inner 4,048,126 B); byte-exact SHA-256 |
| Tables | `ontzip table enc\|dec` | PQTZ columnar / FQZ4 / BAMZ routing | FASTQ table **84,034,209 B** (-11.3% vs Parquet L19); SAM table **109,755,205 B** (`--ref`; -0.06% vs CRAM v3.1 L9, -15.6% vs Parquet L19; no-ref 117,063,668 B, -10.0% vs Parquet L19) |
| Generic | `--codec auto`, `store`, `delta` | STORE / DELTA fallback | lossless container for any byte stream |

## Repository layout

```
lib/                  C ABI wrappers (capi.blood) + C support shim (libontzip_shim.c)
include/              public C header libontzip.h (ABI v1)
src/                  Blood sources: container, streaming pipeline, CLI, codecs
  signal/             SEDG, SCM1, SCM2, SCM3, SLVL, SFSH, SDW1, SFST, SKAL; sf/ (SF neural
                      codec wrappers, container, block decode, models/)
  fastq/              FQZ1, FQZ4 v1/v2, FQZ3, FQZ5, FQZ9/FQZ6 (nn_codec), FQZR, legacy FQZ2
  bam/                BAMZ v1 (rANS fast path) + BAMZ v6 (quality model v5, LZMA AUX,
                      MM6 AUX_MM predict-from-SEQ, aligned clips, columnar sections, B4
                      container); legacy BAMZ v2/v3/v4/v5 decode paths
  cram/               native CRAM v2 (CRAM v3.1 stream; BAM -> CRAM, SAM output)
  vcf/                VCF4 native VCF codec (VCF4 magic, persistent stream models, sparse reset) + VCFR fallback; legacy VCF3/VCF2/VCF1
  bed/                BEDZ v2 native BED/BED.gz codec + self-contained gzip/BGZF inflater;
                      legacy BEDZ v1
  fast5/              FAST5 (F5Z2/F5Z3) codec, shared block stream, container/bench
  slow5/              SLOW5/BLOW5 (B5Z2/B5Z3) codec, container/bench
  table/              PQTZ Parquet table codec
  pod5/               POD5 reader + native POD5 container (P5MD/P5SG/P5FB)
  platform/           profiles, registry, info JSON, index/random access (.oidx v2), recovery,
                      verify, interop (bam2sam, pod5-to-ontr), streaming bench, atomic output,
                      CLI commands
  corpus/             ONTC v1/v2 corpus archive: CDC chunk store, zstd/LZMA blocks, compact
                      v2 metadata, gzip/BGZF/FASTA recipes, reference store, in-process ONTZ
                      member encode/decode, CLI
  ffi/                thin C11 shims (POD5 reader, zstd, zstd 1.5.0 legacy VBZ, scm_kernel v3,
                      bamz2, bamz2_legacy_v2/v3, fqz9_qual.c + model/featstate/rc/fqz9_model.h,
                      fqz6_legacy/, sf_codec/sf_api,
                      fast5_v2.c, slow5_v2.c, h5scan.c, h5scan_fast5_adapter.c, sf_block_impl.c,
                      vbz_wrap145.c, vbz_wrap148.c, zstd145_lib.c, zstd148_lib.c, corpus_ffi.c)
                      + src/cram C sources
models/               FQZ9 int8 model files (gm_fast2_dim2n_h192_all.bin default, zymo_fast2_dim2n_h192_all.bin, 16s_fast2x2_h192_all.bin)
python/               pure-stdlib Python wrapper package (ontzip), tests (incl. ctypes libontzip smoke), pyproject.toml, README
tests/                unit, property, model, fuzz, container, codec edge cases
tools/                bench harness, conformance runner, corpus tools, build_linux.sh, build_lib.sh, libontzip_smoke.{c,sh}
experiments/<name>/   isolated prototype packages (own package.blood), never loaded by root
docs/                 SPEC, BENCHMARKS, ARCHITECTURE, EXPERIMENTS, USAGE, CROSSCOMPILE,
                      DATASETS, RESULTS, THIRD_PARTY_LICENSES, benchmarks/, conformance/,
                      reports/
LICENSE               Apache License 2.0 (ONTZ's own code; Copyright 2026 Timmy Thomas)
.github/workflows/    linux-verify.yml: runs the prebuilt static Linux binary on ubuntu-latest
third_party/htscodecs/ vendored htscodecs 1.6.7 rANS encoder subset (CRAM recipe CRR1)
third_party/lzma-sdk/ vendored public-domain LZMA SDK (LZMA_Alone model/AUX compression)
third_party/zstd/     vendored zstd 1.5.7 amalgamation (for static Linux builds)
third_party/zstd-1.5.0/  vendored zstd 1.5.0 compression side (symbol-prefixed zstd150_)
                      for POD5 legacy VBZ byte-identity
third_party/zstd-1.4.5/  vendored zstd 1.4.5 (symbol-prefixed zstd145_) for FAST5/SLOW5
third_party/zstd-1.4.8/  vendored zstd 1.4.8 (symbol-prefixed zstd148_) for FAST5/SLOW5
third_party/zlib-1.2.12/ vendored zlib 1.2.12 (Z_PREFIX) for SLOW5 zlib frames
third_party/libdeflate/ vendored libdeflate 1.27 (deflate_compress.c + utils.c) for BGZF recipes
```

## Documentation

- [docs/QUICKSTART.md](docs/QUICKSTART.md) — verified quickstart: build, compress, verify,
  decode, index, archive, and daily-driver vs cold-archive guidance with exact outputs.
- [docs/RELEASE_NOTES_v1.0.1.md](docs/RELEASE_NOTES_v1.0.1.md) — v1.0.1 release (tag `v1.0.1` =
  `e85df74`, 2027-01-01) highlights, verified results, compatibility, known limitations, and
  release artifacts.
- [docs/RELEASE_NOTES_v1.0.0.md](docs/RELEASE_NOTES_v1.0.0.md) — v1.0.0 highlights,
  verified results, compatibility, known limitations, and release artifacts.
- [CHANGELOG.md](CHANGELOG.md) — release history (v1.0.1 and v1.0.0, plus the Wave 1–9
  development milestones).
- [docs/DATASETS.md](docs/DATASETS.md) — where every corpus comes from, licenses, SHA-256
  hashes, download commands, and how to reproduce the benchmarks.
- [docs/BENCHMARKS.md](docs/BENCHMARKS.md) — authoritative benchmark tables and floor analysis.
- [docs/RESULTS.md](docs/RESULTS.md) — detailed baseline comparisons, full results tables,
  verification details, and cross-compile notes.
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — container format, codec interfaces, pipeline,
  memory matrix, error handling.
- [docs/SPEC.md](docs/SPEC.md) — mission, corpus, format specification, CLI, verification plan,
  final results and corrections.
- [docs/EXPERIMENTS.md](docs/EXPERIMENTS.md) — exhaustive hypothesis ledger, including rejected
  ideas and exact commands.
- [docs/USAGE.md](docs/USAGE.md) — CLI reference, examples, troubleshooting.
- [docs/PYTHON_API.md](docs/PYTHON_API.md) — Python package (`ontzip`): install, usage, API
  reference, exit codes, streaming/memory behaviour, limitations, shared-library feasibility.
- [docs/C_LIBRARY.md](docs/C_LIBRARY.md) — native C ABI (`libontzip`): build, ABI reference,
  C and Python `ctypes` examples, ownership, thread-safety, limitations, verification.
- [docs/PLATFORM.md](docs/PLATFORM.md) — platform layer: profiles, registry, info JSON,
  random access/index, recovery, verify, interop, audit coverage.
- [docs/COMPATIBILITY.md](docs/COMPATIBILITY.md) — ONTZ v1 payload magic/version audit, legacy
  decode-only matrix, golden fixtures, and long-term format compatibility policy.
- [docs/CROSSCOMPILE.md](docs/CROSSCOMPILE.md) — static `x86_64-unknown-linux-musl` recipe.
- [docs/REDTEAM_WAVE4.md](docs/REDTEAM_WAVE4.md) — corrupt-input, fuzz, stream,
  cross-version, platform, and audit red-team results.
- [docs/BLOOD.md](docs/BLOOD.md) — Blood compiler notes, limitations, and version history.
- [docs/RESEARCH.md](docs/RESEARCH.md) — research notes and frontier experiment summaries.
- [docs/THIRD_PARTY_LICENSES.md](docs/THIRD_PARTY_LICENSES.md) — license of ONTZ (Apache-2.0)
  and of every vendored third-party component.
- [docs/benchmarks/](docs/benchmarks/) — leaderboards, Wave 2/3 baselines, specialized baselines.
- [docs/conformance/](docs/conformance/) — conformance + red-team leaderboard and `results.json`.
- [docs/reports/](docs/reports/) — per-track experiment reports.

## Reproducing the benchmarks

```sh
tools/bench.sh verify && tools/bench.sh selftest     # validate the harness
tools/bench.sh baselines --only wave2 --timeout 7200 # ONTZ vs zstd/gzip/BGZF baselines
tools/conformance.sh --all --wave2                   # all codecs, all corpora, edge cases
```

Corpus download commands, hashes, and licenses are in [docs/DATASETS.md](docs/DATASETS.md).
The specialized baselines (POD5 VBZ, FLAC, SPRING, CoLoRd, CRAM v3.1, BGZF, zstd, gzip,
Parquet+zstd) are documented with exact commands in
[docs/benchmarks/specialized_baselines.md](docs/benchmarks/specialized_baselines.md) and
[docs/benchmarks/wave2_baselines.md](docs/benchmarks/wave2_baselines.md).

## Status and limitations

- **Verification (Wave 13+14 H2j on `main` `b2fbcf1`, 2027-01-01):**
  `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120`
  **317/317**, `selftest` 34/34; legacy payload conformance **50/50 fixtures** (16 legacy
  decode-only, 34 current; byte-exact 1T/4T decode, `info`, `verify`, registry status;
  refreshed for `846289b7…`); `make lib-test` ok (15 exported symbols, C smoke against both
  libraries, 13 ctypes tests; `build/libontzip.dylib` 10,219,436 B `aa1a5024…`,
  `build/libontzip.a` 15,013,376 B `375aafd7…`); Python API **46/46** (16 API + 13 ctypes +
  17 lib-backend/parity); conformance **70 experiments / 135 entries / 25 corpora, 0 failures,
  0 probe failures, 0 skipped, 2,011/2,011 edge-case checks, 72/72 extra checks** on
  `846289b7…` (window 2027-01-01T12:18:57Z–14:36:14Z, merged 14:48:17Z; all 135 H2i entries
  present with identical decoded SHA-256 and exactly the 15 expected size changes: 12
  `integrated-cli-bam2-*` entries tumor +123,217 B / normal +89,867 B / demo +81,585 B, and 3
  `integrated-cli-fastq-nn-*` entries gm +1,548 B / zymo +1,559 B / 16S +1,560 B; 100% SHA-256
  bit-exact); red-team/fuzz **0 serious findings** (corrupt 16/16 codecs, 28,616 cases; fuzz
  21/21 targets, 1,856 cases; stream 22/22; cross-version 47/47; platform **40/40** with new
  `fqz10_sme_batch` + `bamz6_default_block`; audit **48 probes**, 47 ok / 1 info / 0 defects,
  with new `bam2_default_block_size` + `fqz10_sme_roundtrip` and the two H2i info probes now
  ok; bam2 corrupt accepted_invalid 50, non-serious; see
  [docs/REDTEAM_WAVE4.md](docs/REDTEAM_WAVE4.md) §13.16). Combined 16-member ONTC archive
  **1,584,145,154 B** sha256 `d3d94ace…`, verify OK 16/16 (create 1,983.18 s real / 3,950.88 s
  user / 35.22 s sys, max RSS 3,239,575,552 B; verify 1,251.63 s real / 2,739.04 s user /
  23.03 s sys, max RSS 2,240,888,832 B; 212 blocks: 150 raw, 34 zstd, 0 LZMA, 28 DNA-CM) with
  routed VCF/BED range reads (12/12), BAM partial range reads (8/8), old-reader reads and clean
  FQZ10 T>16 rejection, byte-identical. Wave 5F lab-readiness: 2 GiB streaming round-trips for
  FASTQ/BAM/VCF/signal all SHA-256 match with no temp files (see
  [docs/PLATFORM.md](docs/PLATFORM.md) §21). Final H2j build: `build/ontzip` **11,699,123 B**
  (sha256 `846289b7…`, 317/317 tests, legacy conformance 50/50, Python 46/46);
  `build/ontzip-linux` **12,054,816 B** static x86-64 ELF (sha256 `3b53e1e7…`, runtime
  verified on GitHub Actions `ubuntu-latest` run 53137245545: asset sha256 verified, selftest
  34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips). v1.0.1 is
  released at tag `e85df74` (2027-01-01, binaries `999bfd1d…` / `cc915742…`, run
  53097702144); `main` is ahead with post-v1.0.1 Wave 13A/14A/14B changes. Earlier verified
  build (Wave 10 H2h v1.0.1 candidate on `5b95cba`: `build/ontzip` 11,533,043 B `bf2b6537…`, 304/304 tests; `build/ontzip-linux`
  11,903,328 B `2cfa8746…`, run 53068715636). Earlier verified build (v1.0.0 release — Wave 9 H2g verification on main `c420996` =
  Wave 9A FQZ10 C SMix2 kernel + transposed 128/64 split pipeline, Wave 9B BAMZ v6 SME decode
  two-worker batch policy, Wave 9C competitor baselines docs, Wave 9D Python API package, Wave
  9E v1.0.0 release readiness, on Wave 8 H2f `00d814e`; Blood v0.0.28): `build/ontzip`
  11,466,707 B (sha256 `79bc926c96013c6b…`, 300/300 tests, legacy conformance 50/50, Python
  16/16); `build/ontzip-linux` 11,817,248 B static x86-64 ELF (sha256 `4d8476169bf0a17b…`,
  runtime verified on GitHub Actions `ubuntu-latest` run 53027258651: asset sha256 verified,
  selftest 34/34, corpus selftest OK, legacy conformance 50/50, 9 byte-exact round-trips).
  Earlier verified build (Wave 8 H2f on `00d814e`, build
  base `caa61a3` + H2f fix `f201204`): `build/ontzip` 11,416,851 B (`fd59bc10…`, 299/299
  tests), `build/ontzip-linux` 11,782,048 B (`095e2801…`, run 52886454198), conformance
  67/128 entries / 14 skipped, red-team 0 serious (§13.10). H2f fix (`src/ffi/bamz2.c`):
  non-SME hosts load the BAMZ v4 decode model for v4 payloads (pre-fix `97b5583b…` failed
  `bamz4` in run 52885828860). Previous build (Wave 8A2 FST2 C decode kernel on base main
  `75b04c9` = Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A, Blood v0.0.28):
  `build/ontzip` 11,416,851 B (sha256 `49109b2a4155f52f…`, 299/299 tests, legacy conformance
  50/50); `build/ontzip-linux` 11,781,856 B static x86-64 ELF (sha256 `97b5583b64df34c6…`);
  FST2 decode moves to the C kernel `src/ffi/fst2_kernel.c` (`bench` 8T dec 1291.9 MB/s
  plasmid / 1467.7 MB/s signal_subset; 12T 1320.7 / 1459.5) with byte-identical containers. Previous build (Wave 8F ONTC metadata OOB bounds checks for D26
  on `8090544`): `build/ontzip` 11,400,195 B (sha256 `efd16408cebbcbd1…`, 292/292 tests,
  legacy conformance 50/50); `build/ontzip-linux` 11,768,160 B static x86-64 ELF (sha256
  `0cea52fc3a243cf0…`); red-team suites fresh on `efd16408…` (0 serious; platform 32/32 with
  ONTC v1/v2 metadata OOB cases, `ontc_cram_recipe` `oob=74` all clean fail; counts in
  [docs/REDTEAM_WAVE4.md](docs/REDTEAM_WAVE4.md) §13.9). Previous build (Wave 8C BAMZ v6 on
  `eb79ec7`): `build/ontzip` 11,400,195 B (sha256 `be044e7e89d7cceb…`, 288/288 tests);
  `build/ontzip-linux` 11,763,872 B (sha256 `4905e9157dd3121f…`). Previous build (Wave 7C
  H2e final verification on main
  `428fc7e` = Blood v0.0.28 upgrade on base main `ec03fac`; H2e commit rebased onto
  `b9e9c2f` = Wave 8R docs on `6379e87` code):
  `build/ontzip` 11,333,923 B (sha256 `8494d77e…`); `build/ontzip-linux` 11,699,040 B static
  x86-64 ELF (sha256 `65082148…`) on `428fc7e`; on rebased `6379e87` the macOS build is
  byte-identical `8494d77e…` and `make linux` gives 11,700,128 B static x86-64 ELF (sha256
  `b2883590…`, matching the workflow; x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` (run 52866886525, 2026-12-31: asset sha256 verified, selftest 34/34, corpus selftest OK, legacy conformance 49/49, 7 byte-exact round-trips; first run 52817184646 failed 8/49 legacy fixtures before the x86-64 scalar-path fixes in `6379e87`)); `blood rewrite --to 0.0.28 --from 0.0.26` reports 0
  files would change; encoder outputs byte-identical to the v0.0.26 build of the same tree
  (28/28 A/B fixture/codec cases + ONTC tiny archive + corpus encodes); Wave 7C 16-member ONTC
  archive 1,610,350,362 B (`0591251f…`) and Wave 7A joint archive 107,161,847 B (`aded78c0…`)
  re-reproduced byte-identically (ONTC v2 1,724,511,114 B `678a5f92…` is the historical
  `718cb91` baseline and is not byte-reproducible on current writers); finding D26 (crafted
  ONTC metadata OOB lengths trap `bounds_check` in `open_archive`, fixed in Wave 8F; H2e
  repro script in the report handoff). Previous build (Blood v0.0.26,
  2026-12-30, Wave 7C on `13f6794` = Wave 6 + Wave 7A + Wave 7C): `build/ontzip` 11,583,107 B
  (sha256 `3eba740b…`); `build/ontzip-linux` 11,681,008 B static x86-64 ELF (sha256
  `d3791f60…`); `blood check` ok, `blood lint` 0 findings (1 advice), `blood test --timeout
  120` 276/276, `selftest` 34/34, legacy conformance 49/49. Previous build (Wave 6 H2d final
  verification on `f4d7613` = Wave 6 + Wave 7A, Blood v0.0.26): `build/ontzip` 11,515,395 B
  (sha256 `1378263d…`); `build/ontzip-linux` 11,572,696 B static x86-64 ELF (sha256
  `019cbbab…`); `blood check` ok, `blood lint` 0 findings, `blood test --timeout 120` 274/274,
  `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current), conformance fresh on
  `1378263d…`, red-team 0 serious fresh on `1378263d…`. Previous build (Blood v0.0.26 upgrade,
  2026-12-29, main `88c67fb`):
  `build/ontzip` 11,482,227 B (sha256 `30f2587b…`); `build/ontzip-linux` 11,528,344 B static
  x86-64 ELF (sha256 `a0bd169e…`); `blood check` ok, `blood lint` 0 findings, `blood test
  --timeout 120` 272/272, `selftest` 34/34, legacy conformance 49/49. Previous build measured
  on Blood v0.0.25 (Wave 6B BAMZ v5 + Wave 6C VCF4 on `a88e33e`, 2026-12-29):
  `build/ontzip` 11,547,859 B (sha256 `712ef227…`); `build/ontzip-linux` 11,660,592 B static
  x86-64 ELF (sha256 `0ef2c2fe…`); `blood check` ok, `blood lint` 0 findings, `blood test`
  271/271, `selftest` 34/34, legacy conformance 49/49 (15 legacy, 34 current). Wave 6B
  isolated build (on `718cb91` + BAMZ v5, 2026-12-29): `build/ontzip` 11,382,147 B (sha256
  `8aea0691…`); `build/ontzip-linux` 11,465,488 B static x86-64 ELF (sha256 `3e4672f4…`);
  `blood check` ok, `blood lint` 0 findings, `blood test` 268/268, `selftest` 34/34, legacy
  conformance 48/48. Wave 5 H2c verification on the
  integrated Wave 5 main `718cb91` recorded `build/ontzip` 10,209,715 B (sha256 `dedfa4da…`),
  `build/ontzip-linux` 10,284,304 B (sha256 `d7f5c97c…`), conformance 125/125 entries fresh
  on `dedfa4da…`, red-team 0 serious, `blood test` 268/268, `selftest` 34/34, legacy
  conformance 48/48.
  Pre-5F build `2112a80`: `build/ontzip` 10,143,027 B (sha256 `0cbad2c8…`);
  `build/ontzip-linux` 10,252,136 B (sha256 `616a7034…`); codec outputs are identical except
  the POD5 `get-read` ONTR header UUID fix.
- **Honest targets:** the original goals (≥ 20–40% below VBZ on signal, ≥ 30–50% below zstd -19
  on FASTQ) are not physically reachable on these corpora and were not met. Measured gains are
  **-6.95% to -9.97% vs VBZ / -6.06% to -9.90% vs FLAC -8** on signal with SF v3 (plasmid
  498,773,529 B: -9.97% / -9.90%; chrom 226,750,552 B: -7.37% / -6.52%; ONTR 55,669,815 B:
  -6.95% / -6.06%; SCM3 fast path plasmid -7.63% / -7.56%, HG002 POD5 -6.31% / -5.54% at 64M)
  and **-22.71% vs zstd -19 / -10.20% vs SPRING** on FASTQ with FQZ10 (gm24631 76,398,740 B SME-host default T=128; canonical `ONTZIP_SME=0` 76,397,192 B = -22.71% / -10.20%;
  FQZ4 v1 historical -17.11% / -3.7%; FQZ4 v2 64M 85,626,905 B -13.38% / +0.64%). The
  free-side-info signal noise floor is 5.11–5.17 bits/sample; the best causal codec is SF v3
  6.09998 bits/sample on plasmid (6.4454 on ONTR; SCM1 6.4918 was the best non-neural causal
  codec). The Wave 8A/8A2 FST2 fast tier reaches 6.3866 b/s on `plasmid_subset.ontr` (+0.94% vs
  SCM3 8M, -2.53% vs SFSH 8M), 6.5505 b/s on `signal_subset.ontr` (+0.48% vs SCM3 8M), and
  6.3127 b/s on `plasmid_556.pod5` (+0.87% vs SCM3 8M); it does not beat SF v3 on ratio.
- **Speed trade-offs:** FQZ4 v1 (cm) is historical/decode-only (Wave 1/2: 3.3–4.0 MB/s,
  1.29–1.44 GB RSS); current FQZ4 v2 decodes at ~99 MB/s 1T in the isolated Wave 2 Track B run
  (not reproduced under Wave 5A load ~35–40: 55 MB/s user 1T; H2b 4T 70.5 MB/s user — timings
  are load-dependent); FQZ5 at 3.9–5.4 MB/s; FQZ9 (`fastq-nn`) timings are load-dependent and
  mix builds: Wave 4C isolated gm 0.75/0.96 MB/s 4T, zymo 1.07/1.06, 16S 0.99/1.12; Wave 2H2b
  re-run on `2112a80` under shared load (loadavg 20–35) measured gm 0.83 enc / 0.71 dec MB/s
  (301.10 s / 235.26 s), zymo 1,438.26 s enc (paused/resumed) / 427.50 s dec, 16S 750.04 s enc
  / 559.03 s dec; Wave 5A under load ~35–58 measured gm 0.83 enc / 0.71 dec MB/s (296.07 s /
  348.11 s), zymo 1,266.46 s enc / 1,064.38 s dec, 16S 2,153.24 s enc (decode pending). v2
  chunked gm measured 1.459/1.411 MB/s at 78,225,912 B, +1.46% vs v1 (historical FQZ9 v2;
  FQZ10 v2 chunked gm is 77,933,887 B, +1.98% vs FQZ10 v1 76,417,107 B, measured 0.8/0.8 MB/s
  4T under load in Wave 6 H2d); whole-file memory;
  Wave 4C peak RSS 0.65 GB (653,377,536 B) / 0.78 GB (778,518,528 B) on gm, 1.72 GB
  (1,722,040,320 B) / 1.70 GB (1,697,054,720 B) on zymo, 2.36 GB (2,362,998,784 B) / 2.84 GB
  (2,837,446,656 B) on 16S; baseline was 1.31/0.91, 3.94/2.34, 4.42/3.13 GB; Wave 5A measured
  gm 653,492,224 B enc / 699,760,640 B dec, zymo 1,401,061,376 B enc / 2,041,413,632 B dec,
  16S 1,824,358,400 B enc); BAMZ v5 (Wave 6B): tumor **92,389,944 B** (-1.230% vs v4
  93,540,363 B, 3.2924 b/base; target met by 215,015 B), normal **41,968,121 B** (-1.170%),
  demo **30,354,204 B** (-2.806%), all decoded SHAs byte-exact; full 4T encode 404.73 s
  loaded / 688.46 s user / 1.556 GB RSS (4.046 T instructions; quiet v4 138.34 s / 508.12 s
  user / 1.018 GB / 3.581 T) and decode 1,253.42 s loaded / 2,304.92 s user / 528.5 MB RSS
  (6.366 T instructions, +0.57% vs quiet v4 6.330 T); controlled 4 MB slices decode
  instructions +0.07–0.23% and wall/user 0.91–1.16x v4; concurrent with signal-sf makespan
  19.44 vs 19.55 s and total RSS 458.5 vs 459.0 MB (details in docs/BENCHMARKS.md Wave 6B).
  BAMZ v4 (Wave 5B, byte-identical): tumor 4T encode **2.18 MB/s** (175.6 s) / decode
  **0.88 MB/s** (433.6 s) at load ~19; quiet rebase build (`6a2cf23`, load ~2–5) 2.76 MB/s
  (138.3 s) / 1.08 MB/s (354.3 s); baseline 0.36 / 0.37 MB/s; enc user CPU 2,878.7 -> 473.1 s,
  instructions 40.31 -> 3.59 T; dec 1,273.3 s user, 6.33 T instructions; RSS 1.01 GB enc /
  804 MB dec (peak footprint 995 / 767 MB; Wave 4C 889 MB enc / 839 MB dec; Wave 5A
  886,259,712 B enc); concurrent BAMZ RSS 290–296 MB (-14% to -16%) with whole-platform
  makespan 1.28–2.62x faster; SF neural signal (Wave 5D, byte-identical): plasmid v3 2.39 / 2.45 MB/s raw signal at
  8T-equivalent (1.08 / 1.22 MB/s wall under host load 32–90; baseline 0.454 MB/s); fast64
  1.33x fewer cycles / 1.70x fewer instructions; ss_128 1.31x fewer cycles / 1.72x fewer
  instructions; chrom_128 verified byte-identical; rebased build (`1a8fdfd`, load ~2)
re-verified all four byte-identical and ran plasmid v3 at 2.98 / 2.96 MB/s 8T-equiv
(2.46 / 2.48 MB/s wall); SCM3/SCM2 decode is **345 MB/s 1T** on
  `signal_subset`
  (0.40 s user; Wave 5A 0.44 s user = 314 MB/s under load) and **250–260 MB/s 1T** on plasmid
  POD5 (v3 kernel + cross-block pooling; best 299.5 MB/s at load ~12.6; Wave 5A 208.6 MB/s
  user under load); 4T plasmid 221 MB/s (5.91 s user), 4T signal_subset 345 MB/s (0.40 s user).
  Fast paths: FQZ1 424 MB/s 1T (Wave 5A 274 MB/s user under load), `signal-speed` 602–704 MB/s
  1T / 2.64–2.92 GB/s 8T, BAMZ v1 rANS 222 MB/s 1T / 570 MB/s 4T (Wave 5A 202 MB/s user 1T /
  371 MB/s real 4T), VCF4 streaming 4T GIAB enc 223 / dec 293 MB/s under shared load (same-run VCF4/VCF3 CLI decode median 1.19x real / 1.10x user; interleaved 1.18x / 1.15x; concurrent 1.25x / 1.20x; peak RSS GIAB enc 245.9->254.8 MB, dec 163.8->180.4 MB), BEDZ v2 bench 4T enc
  193–455 / dec 259–719 MB/s. CRAM encode is single-threaded (root bench tumor enc 38.4 / dec
  464.8 MB/s, RSS 906.8 MB) and decode writes SAM directly.
- **Wave 4C peak RSS:** FQZ9 offset-based raw access/direct decode, FAST5/SLOW5 streaming
  encode/decode, BAMZ v4 alloc-handle encode/direct decode, and FQZ5 cons offset quality path
  cut peak RSS on FQZ9 (gm 1.31→0.65 GB enc, 0.91→0.78 GB dec; zymo 3.94→1.72 / 2.34→1.70;
  16S 4.42→2.36 / 3.13→2.84), FAST5 PAF (0.94→0.58 / 0.55→0.22), SLOW5 PAF (0.90→0.45 /
  0.43→0.14), SLOW5 uhr (3.05→1.29 / 3.09→0.21), and BAMZ v4 tumor enc (1.03→0.89); all
  compressed bytes/SHA-256 unchanged. Rebased onto Wave 4B (`954ced0`/`de938a2`) and
  re-verified: container/decoded SHAs unchanged; concurrent-load RSS gm 763/778 MB, zymo
  1.74/2.04 GB, 16S 2.33/2.84 GB, FAST5 PAF 561/224 MB, SLOW5 PAF 400/142 MB, SLOW5 uhr
  1.20/0.23 GB, BAMZ v4 tumor 914/921 MB. Wave 5A re-measured on `2112a80`: FQZ9 gm
  0.65/0.70 GB, zymo 1.40/2.04 GB, 16S 1.82 GB enc (decode pending); RSS varies with
  allocator/load. ONTC create archive is byte-identical
  (1,774,307,106 B SHA `c1a6a390…`); corpus-level create RSS was 3.14 GB vs baseline 3.02 GB
  (member zymo FQZ5 1.26→1.10 GB, uhr SLOW5 3.05→1.29 GB; peak not reduced at corpus level).
- **Codec caveats:** BEDZ v2 gzip/BGZF input is stored decompressed and `dec` emits plain BED
  (logical lossless, not byte-identical `.bed.gz`); its gzip/BGZF inflater is self-contained (no
  zlib dependency); legacy BEDZ v1 archives decode (decode-only). VCF4 is lossless for
  arbitrary VCF text (per-field and per-block `VCFR` fallback), beats BGZF on both small and
  SV VCFs, uses 8 persistent stream models with a sparse-block reset (< 8,192 records) and
  same-stream predecessor replay for random access, and uses no reference FASTA; legacy
  VCF3/VCF2/VCF1 payloads decode (decode-only). BAMZ v6 payload version 6 is current; legacy
  BAMZ v2/v3/v4/v5 blocks decode (decode-only); `decode_block_public` decodes block 0, and
  multi-block decode/random access resolves blocks > 0 through the global AUX plus any
  primary blocks they reference (standalone block decode is O(container) for cross-block
  MM6 kind-2 primaries). FST2 (Wave 8A, magic `FST2`, codec ID 1,
  `--codec signal-fst2` / `--signal-mode fst2`; C decode kernel in Wave 8A2) is append-only:
  old readers fail cleanly with
  `CodecError.BadMagic` (`dec` exit 1, no output; `verify` reports `bad_magic`); it stores
  per-block static frequency tables (6,912 B) and 64K-sample independent chunks, and ONTZ
  raises the ONTR header `block_size` to the largest read, so `--block-size 8M` produces
  ~35 MB blocks on `plasmid_subset.ontr` (20 blocks) rather than 8 MB blocks. SF neural signal
  (`--codec signal-sf`,
  codec 13) requires `--model` for encode/bench and ONTR/POD5 file input (stdin rejected);
  decode reads the embedded model; `info --deep` is rejected for SF containers; block-level
  `decode_into` decodes only SF01 block 0; `verify`/random access are not supported for
  multi-block SF containers; POD5 SF `info` `raw_bytes` is the sum of block raw lengths, not
  the original POD5 size. FQZ9 (`fastq-nn`, codec 12) replaces FQZ6: FQZ6 archives decode
  (decode-only; embedded model, no external model file needed); FQZ9 requires 4-line FASTQ with UUID headers, rejects gzip input
  (pipe `gzip -dc`), and `--ref`; v1 archives are sequential-only while v2 chunked archives
  (`--random-access`/`--chunk-bases`/`--index`) support record/range access; quality bytes must lie in
  the model alphabet (mismatched model fails cleanly with `CodecError.Invalid` and no output
  file; root CLI exit 1). The default model is embedded (`models/gm_fast2_dim2n_h192_all.bin`);
  `--model` selects `zymo_fast2_dim2n_h192_all.bin` or `16s_fast2x2_h192_all.bin` (FQZ8 fast2
  models also load). The model container is zstd -19 (no liblzma), +3,877 / +2,379 / +5,049 B
  vs the handoff's xz -9e archives. FAST5/SLOW5/BLOW5 codecs are whole-file with `.oidx` read
  indexes: ONTZ blocks are STORE chunks of the inner F5Z2/F5Z3 or B5Z2/B5Z3 stream (mapping A),
  `get-record`/`get-read` decode only the needed inner block(s), `get-range` full-decodes and
  slices the original file, `get-region` fails cleanly (no region index), `--ref` is rejected,
  and `info` `raw_bytes` reports the inner stream size rather than the original file size; SF
  variants require `--model` for encode/bench and embed the model in the bitstream for decode.
  POD5 `get-read` returns the ONTR record with the requested 16-byte read_id UUID patched into
  the 54 B header (the stored P5SG record has a zero UUID; `get-record` returns the stored
  record with zero UUID; signal payload byte-exact). Native CRAM v2 (CRAM v3.1 stream) is smaller than samtools default on all
  three corpora (-0.89% tumor, -0.80% normal, -26.86% demo) and uses self-contained
  dynamic-Huffman gzip; MD/NM are regenerated on decode and matching `RG:Z` is omitted; level 6
  is the CLI default and level 9 is available through the native API; bzip2/lzma decode works on
  macOS only (Linux returns unsupported), and archive methods 4/6/7 and tok3 arith are rejected
  cleanly; CRAM encode requires a BAM file path and `--ref`, decode requires `--ref`, and CRAM
  containers are sequential (no record-level random access).
- **FQZ9 fastq-nn (Wave 2G3):** codec 12 (`--codec fastq-nn`, alias `fqz9`) now uses the FQZ9
  coder: FQZ5 header/sequence sections plus a learned int8 embedding-MLP quality model (160
  causal features, dim2n embeddings D=560 fast2 / D=578 fast2x2, 6-bit embedding quantization,
  T balanced read groups with independent range-coder streams, T = clamped `--threads` 1..4).
  Container mapping A unchanged (STORE chunks of the archive, default 8 MiB). Results: gm
  **77,103,847 B** container (archive 77,103,159 B, 5.0144 b/b, -5.81% vs FQZ5, -9.37% vs
  SPRING, -22.00% vs zstd -19, -587,794 B vs FQZ6 container); zymo **155,630,021 B** (archive
  155,628,757 B, 3.9190 b/b, -7.43% vs FQZ5, -15.31% vs CoLoRd, -2,456,571 B vs FQZ6); 16S
  **287,299,511 B** (archive 287,297,223 B, 4.4838 b/b, -5.75% vs FQZ5, -7.52% vs CoLoRd,
  -2,977,076 B vs FQZ6); all SHA-256 verified, `verify` 10/10, 19/19, 35/35. FQZ8 fast2 model
  sanity passed; mismatched model rejected cleanly. FQZ6 archives decode (decode-only; embedded
  model); old external FQZ6 models were removed and are not needed. `tests/fastq_nn_tests.blood`
  and `src/io.blood` selftest updated.
- **Random access (Wave 4B):** FQZ9 v2 (`--random-access`/`--chunk-bases`/`--index`) splits
  reads into independent chunks (default 1,048,576 bases, 48 B chunk table, shared model
  section) so `index build` parses chunk headers only and `get-record`/`get-read`/`get-range`
  decode only overlapping chunks. Full gm v2: **78,225,912 B** container (archive 78,225,224 B,
  10 blocks, 120 chunks, 5.0873 b/b) vs v1 77,103,847 B (+1,122,065 B, +1.46%); encode
  169.1 s / 1.459 MB/s, decode 174.8 s / 1.411 MB/s, SHA-256 `417e1b94…` match; sidecar
  106,084 B (3,886 records); `get-record` 0/3885 83,768/2,961 B, `get-read` 740 B,
  `get-range` 4,096 B byte-exact. Subset chunk tradeoff: 1M +0.80%, 2M +0.50%, 4M +0.22%,
  8M +0.001%. FAST5/SLOW5 keep inner formats and add `.oidx` read indexes: FAST5
  `get-record`/`get-read` return raw Signal bytes (`ssm1` 127,844 B ×3, `multi` 100 reads/301
  chunks, PAF 4,000 reads/5 inner blocks, 93,610,396 B container); SLOW5/BLOW5 return original
  record bytes (`ssm1` 255,782 B ×3, `test1` 100 records, PAF 4,000 records/5 inner blocks,
  92,604,020 B container); `get-range` full-decodes and slices, `get-region` fails cleanly.
  Caveats: v1 FQZ9 archives fall back to full decode; PAF FAST5 raw Signal bytes are not
  independently byte-exact verified vs h5py (VBZ plugin missing; lengths match and full decode
  SHA-256 matches); SF-selected random-access path unverified on a real SF container;
  `uhr_rna004_20k.blow5` random access not tested.
- **Platform v2 (Wave 2G2):** `.oidx` v2 adds per-record offsets and region summaries
  (`index build --index full|coarse|none`; default auto = full BAM, coarse VCF), POD5 read-id
  lookup from the P5MD skeleton table (only when `n_reads == n_records`), and opt-in FQZ5
  checkpoints (`--checkpoints N`). VCF full region sidecars are expensive (13.05 MB for a
  21.19 MB container, 61.6%), so coarse is the default; FQZ5 checkpoints are 9.5x the container
  (48.6 MB for 5.09 MB) for ~6-7x late-block speedup. Root `enc --codec auto` routes PQT0 to
  the streaming table codec (PQTZ): 17.3x smaller than generic delta (2.68 MB vs 46.3 MB) but
  ~80x slower to encode and higher RSS (184.6 MB vs 54.6 MB); explicit `--codec store`/`delta`
  keeps generic ONTZ. Parquet has no Blood reader and stays generic. Streaming `recover`,
  `bench-recovery`, `bam2sam` stdin, and `bench` cut memory (bench RSS 4.1x lower on signal,
  6.8x lower on FASTQ, ~9-11% slower; BAM bench still ~1.12 GB due to the reference and decode
  buffers; BED/CRAM bench remain in-memory).
- **ONTC corpus archives (Wave 2G2, Wave 6E, Wave 7A, Wave 7C, Wave 8D):** `ontzip corpus create|info|list|extract|range|ref|verify|selftest`
  build one archive for many files with gear CDC dedup, zstd-19 blocks, byte-exact
  gzip/BGZF/FASTA recipes, a reference store, and in-process ONTZ codecs (BAM/BAM2, VCF, BED,
  FASTQ, POD5, FAST5, SLOW5/BLOW5). Wave 6E adds optional manifest columns 6–11 (`model`,
  `sf_lr`, `sf_decay`, `sf_bias_mode`, `sf_ad_lr_w`, `sf_ad_group_mode`) and `best` routing
  (BAM->bam2+recipe, VCF->vcf+recipe, BED->bed+recipe, FASTA->auto recipe, POD5/SLOW5/FAST5/
  FASTQ -> SF/FQZ9 when a model is set, CRAM->raw, generic gzip/BGZF->auto); ONTC stays v1
  and old archives remain readable. Wave 7A adds the `bam-fastq` manifest mode and member
  kind 6 / outer recipe 4 (`BFQ1` v1): a FASTQ member whose column 3 (`ref_name`) names an
  earlier `ontz` BAM member stores no SEQ/QUAL content chunks and is reconstructed from the
  decoded BAM (`samtools fastq -T '*'` semantics: skip `flag & 0x900`, header `@qname` + SAM
  aux tags, reverse-complement/reverse on `flag & 0x10`, `+` plus line); the demo pair needs
  only a 44 B recipe with zero exceptions, and extraction verifies the decoded raw BAM SHA-256
  and reconstructed FASTQ SHA-256/size. The joint archive of `demo_tumor.bam` + FASTQ +
  `chr20.fna` is **107,161,847 B** (`aded78c0…`) vs **219,998,610 B** for the strongest
  per-file pair (BAMZ v5 + xz -9e) = **48.71%** (51.29% saving). Pre-Wave-7A readers fail
  cleanly on the new member (`corpus: unsupported: unknown outer recipe`, exit 1); ONTC stays
  v1. Wave 7C adds the cross-member CRAM recipe (`CRR1` v1, member kind 7 / outer recipe 5,
  `kind_name(7) = "cram-recipe"`): in `best` mode a CRAM input probes earlier `ontz` `bam2`/`bam`
  BGZF-recipe members, rebuilds the CRAM from the decoded BAM + reference with vendored
  htscodecs 1.6.7 rANS (`third_party/htscodecs/`, BSD/Public Domain) and libdeflate 1.27 gzip,
  and accepts the recipe only on exact SHA-256/size match; otherwise the CRAM is stored raw
  (kind 0). Extraction re-decodes the referenced BAM2 member, rebuilds the CRAM in C, streams
  it while hashing, and verifies SHA-256/logical SHA-256 and sizes. Encoder-version dependent
  (htslib 1.25 / htscodecs 1.6.7 / libdeflate 1.27; only raw/gzip(1,6)/rANS Nx16 external
  methods; tok3/arith/bzip2/lzma blocks, other versions/settings, non-SAM-identical BAMs, or
  cross-contig multi-ref slices fall back to raw at encode time). Pre-Wave-7C readers fail
  cleanly on the new member (`corpus: unsupported: unknown outer recipe`, exit 1; `corpus
  info` prints `kind=? recipe=5`). The representative 16-member archive with the CRAM recipe
  is **1,610,350,362 B** (`0591251f…`) vs ONTC v2 **1,724,511,114 B** (`678a5f92…`) =
  **-114,160,752 B (-6.620%; recipe-attributable -110,500,616 B, -6.408%)**; verify OK 16/16
  (CRAM member SHA `176fc846…`). Extraction verifies SHA-256 and sizes; BAM members
  materialize only the contigs named in the BAM header that exist in the reference. ONTZ
  members without a BGZF recipe (POD5/FAST5/SLOW5/FASTQ/plasmid), gzip-recipe, bam-fastq, and
  cram-recipe members reject `corpus range` (`Unsupported`); raw, BGZF-recipe, and
  FASTA-recipe members support chunk-level range extraction. Wave 8D adds ONTC v2 (header
  version 2, compact metadata, per-block zstd-19/LZMA choice with `BLOCK_LZMA = 2`, metadata
  compressed with smaller-of zstd-19/LZMA) and ONTZ+BGZF range: VCF/BED members decode the
  ONTZ container in memory and rebuild only the requested BGZF blocks (byte-exact; sup SV VCF
  1.11 s / 1.19 GB RSS, tier1 0.72 s / 371 MB RSS), while BAM/BAM2 members use the temp-file
  decode path (whole-member decode + reference materialization; heavy for large BAMs). Wave
  8D routes the two HG002 SV VCFs as `ontz+recipe` + `vcf` (existing kind 3 / recipe 2;
  31,109,164 B vs 48,702,987 B in baseline zstd blocks = -17,593,823 B) and compacts metadata
  (-5,438,094 B); the full 16-member archive is **1,590,048,095 B** (`6a539e66…`) vs Wave 7C
  **1,610,350,362 B** (`0591251f…`) = **-20,302,267 B (-1.261%)**, verify OK 16/16; v1
  archives remain readable and pre-Wave-8D readers fail cleanly (`corpus: invalid: bad
  version`, exit 1, no output file). BGZF recipes use
  vendored libdeflate 1.27 (levels 6/7) + zlib (6/9); blocks matching neither are stored as
  exceptions (with zlib only, demo.bam's recipe was 69,941,305 B, nearly all blocks
  exceptions, so libdeflate is vendored). Per-file ONTZ containers are stored as opaque chunked
  content (the corpus layer dedups identical container chunks but does not re-encode inside a
  container); BAMZ v4 model bytes remain inside compressed blocks (not externalized). CRAM
  members without a SAM-identical earlier BAM2 member are stored as raw chunks (root CRAM v2
  decodes to SAM, not byte-exact BAM/CRAM).
- **Compatibility and legacy decode (Wave 4A):** `docs/COMPATIBILITY.md` audits every ONTZ v1
  payload magic/version in root history. FQZ6, VCF1/VCF2/VCF3, BEDZ v1, BAMZ v2/v3/v4/v5, SF01 v1, and SFMD v2 are
  decode-only legacy paths (current encoder writes current formats only: FQZ9 v1/v2, VCF4,
  BEDZ v2, BAMZ v6, SF v3, and the other current codecs; no legacy encode aliases); `FQZ2`,
  `FQZ4` v1, and `SKAL` remain decode-only as before. Golden fixtures
  live in `tests/fixtures/legacy/` (50 fixtures, SHA-256 manifest; 16 legacy, 34 current) and are checked by
  `tools/legacy_conformance.py` and `tests/legacy_compat_tests.blood`. FQZ6 archives embed
  their model; the old external FQZ6 model files were not restored and are not needed.
- **Platforms:** the static Linux binary builds locally via `zig cc`; runtime execution on
  x86-64 Linux is verified on GitHub Actions `ubuntu-latest` via the single workflow
  `.github/workflows/linux-verify.yml` (run 53137245545, 2027-01-01 on the Wave 13+14 H2j
  build `3b53e1e7…`: asset sha256 verified, selftest 34/34, corpus selftest OK, legacy
  conformance 50/50 (16 legacy, 34 current), 9 byte-exact round-trips; previous runs 53097702144
  on the v1.0.1 release build `cc915742…`, 53068715636 on the Wave 10 H2h candidate
  `2cfa8746…` and 53027258651 on the v1.0.0 build `4d847616…`). The
  workflow only downloads and runs the prebuilt release binary; it does not install Blood/Zig
  or compile in CI. No local qemu/Docker.
- **License:** ONTZ's own source code is licensed under the **Apache License, Version 2.0**
  ([`LICENSE`](LICENSE), Copyright 2026 Timmy Thomas). Vendored third-party components under
  `third_party/` (htscodecs, libdeflate, LZMA SDK, zlib, zstd 1.4.5/1.4.8/1.5.0/1.5.7) and
  third-party-derived files keep their own licenses — see
  [docs/THIRD_PARTY_LICENSES.md](docs/THIRD_PARTY_LICENSES.md). The benchmark datasets have
  their own licenses (ONT Open Data: CC BY-NC 4.0; GIAB: no restrictions) — see
  [docs/DATASETS.md](docs/DATASETS.md).
