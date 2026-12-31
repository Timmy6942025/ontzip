# ONTZ codec conformance + leaderboard

Current build (Wave 8A2 FST2 C decode kernel, 2026-12-31, base main `75b04c9` = Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28):
`build/ontzip` 11,416,851 B sha256 `49109b2a4155f52f1822a61768068fed51ca3e305f5639ecfbedd683d95b4900`, `build/ontzip-linux` 11,781,856 B sha256 `97b5583b64df34c6279f433919cc5941994415cd4a63c9f883ca2882ce19ae39`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **299/299** (298 + 1 new FST2 C-vs-reference test), `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `49109b2a…`), `make linux` ok. Wave 8A2 replaces the FST2 Blood scalar decode hot path with the C kernel `src/ffi/fst2_kernel.c` (`fst2_decode_chunk_c` / `fst2_decode_group4_c`, 4-lane interleaved chunks, packed fc/SYMINFO tables, branchless rANS renorm) wired through the existing `ontzip.signal.scm3.ScmC` extern service; the Blood reference decoder remains reachable as `decode_into_ref` and is cross-checked by the new test. FST2 containers and all existing codec outputs are byte-identical to Wave 8A/8C (plasmid_subset.ontr 8M 116,636,621 B sha256 `d2f3fee0…`, signal_subset.ontr 56,578,012 B `d4712f0b…`, plasmid_556.pod5 516,167,464 B, chrom_acc_576.pod5 231,325,124 B); old readers reject `FST2` cleanly (`CodecError.BadMagic`), `--codec auto` defaults unchanged. FST2 decode (`bench --codec signal-fst2 --block-size 8M`, shared host load 3.1–4.3): `plasmid_subset.ontr` 1T 392.1, 4T 1006.2, 8T **1291.9**, 12T **1320.7** MB/s (Wave 8A Blood port 170.8/360.5/499.9/522.1 = 2.3–2.8×; S13 prototype 194.8/661.9/1066.1/1174.1); `signal_subset.ontr` 1T 243.5, 4T 846.8, 8T **1467.7**, 12T **1459.5** MB/s (Wave 8A 88.7/269.6/462.5/452.3 = 2.7–3.2×); POD5 FST2 8T 249.9 MB/s plasmid_556, 215.8 chrom (Wave 8A 82.0/102.1). Same-window 8T comparisons (load 2.1–3.7): plasmid SCM3 910.6 / SFSH 1998.4; signal SCM3 1808.0 / SFSH 2673.1; POD5 plasmid_556 SCM3 208.6 / SFSH 335.7; chrom SCM3 247.6 / SFSH 364.9. FST2 reaches the 1 GB/s-class target on ONTR at 8T/12T (1.1–1.2× the S13 prototype's 8T/12T plasmid numbers) but remains slower than SFSH 8T on every corpus and 0.48–0.94% larger than SCM3 8M (SCM3 8T also beats FST2 on signal/chrom), so `--codec auto` is unchanged.

Previous build — Wave 8F ONTC metadata OOB bounds checks for D26, 2026-12-31, base main `8090544` = Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28): `build/ontzip` 11,400,195 B sha256 `efd16408cebbcbd145ea090cd476869b64ad370133da761f0333be3b41137d12`, `build/ontzip-linux` 11,768,160 B sha256 `0cea52fc3a243cf0807c20b7242ab75ddd465603c8395d94b9a95906835e3ccd`; `blood check` ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120` **292/292**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for `efd16408…`), `make linux` ok. D26 ONTC metadata OOB bounds fix landed; red-team suites refreshed on `efd16408…` (`serious_total=0`, platform 32/32, `ontc_cram_recipe` `oob=74` all clean fail; details in `docs/REDTEAM_WAVE4.md` §13.9). The full conformance matrix below remains the Wave 7C H2e run on `8494d77e…` (125 entries / 64 experiments / 25 corpora); Wave 8C/8D/8F did not re-run the full matrix. Previous build — Wave 8C BAMZ v6 (base main `eb79ec7`): `build/ontzip` 11,400,195 B sha256 `be044e7e89d7cceb…`, `build/ontzip-linux` 11,763,872 B sha256 `4905e9157dd3121f…`, 288/288 tests, legacy conformance 50/50. Previous build — Wave 8A FST2 (base main `c1a2d3e`): `build/ontzip` 11,383,475 B sha256 `8c7254d9…`, `build/ontzip-linux` 11,733,216 B sha256 `6d23e19e…`, 284/284 tests.

Runner: `tools/conformance.sh` (wrapper) + `tools/conformance.py` (stdlib-only Python).
Reference codec / bench template: `experiments/conformance/` (`src/codec.blood`, `src/bench.blood`).

## Final status (Wave 7C H2e final build `8494d77e…` on `428fc7e`, rebased onto `b9e9c2f` = Wave 8R docs on `6379e87` code — see `leaderboard.md` for the generated timestamp and build sha256)

Verified on main `428fc7e` (Blood v0.0.28 upgrade on base main `ec03fac`: Wave 6A FQZ10 +
Wave 6B BAMZ v5 + Wave 6C VCF4 + Wave 6E ONTC v2 + Blood v0.0.26 upgrade + Wave 7A ONTC joint
FASTQ+BAM recipe BFQ1 + Wave 6 H2d final verification + Wave 7C ONTC cross-member CRAM recipe
`CRR1` + Blood v0.0.28 upgrade; H2e commit rebased onto `b9e9c2f` = Wave 8R docs on
`6379e87` code): `build/ontzip` 11,333,923 B
sha256 `8494d77ee1d0b48f4771db731087ee4868e19f63c1f554e9ef229ff9d3550e96`;
`build/ontzip-linux` 11,699,040 B sha256 `65082148…` on `428fc7e` (superseded on x86-64
after it failed 8/49 legacy fixtures; fixed in `6379e87`); on rebased `6379e87` the macOS
build is byte-identical `8494d77e…` and `make linux` gives 11,700,128 B sha256 `b2883590…`
(matching the Linux verification workflow); x86-64 Linux runtime verified on GitHub Actions `ubuntu-latest` (run 52866886525, 2026-12-31: asset sha256 verified, selftest 34/34, corpus selftest OK, legacy conformance 49/49, 7 byte-exact round-trips; first run 52817184646 failed 8/49 legacy fixtures before the x86-64 scalar-path fixes in `6379e87`); `blood check` ok, `blood lint` 0
findings (1 pre-existing advice), `blood test --timeout 120` 276/276, `selftest` 34/34, legacy
conformance 49/49 (15 legacy, 34 current; refreshed for `8494d77e…`); encoder outputs are
byte-identical to the v0.0.26 build of the same tree (28/28 A/B fixture/codec cases + ONTC
tiny archive + corpus encodes). Full conformance matrix and all red-team suites were re-run
fresh on `8494d77e…` in H2e (see below; supersedes the Wave 6 H2d run on `1378263d…`).

## Legacy payload compatibility suite (Wave 4A)

`tools/legacy_conformance.py` verifies the golden ONTZ v1 payload fixtures in
`tests/fixtures/legacy/` (49 fixtures: 15 legacy decode-only, 34 current) against
`tests/fixtures/legacy/manifest.json`: container/raw SHA-256, byte-exact decode at 1T and 4T
(with `--ref` where required), `info` payload magic/version (or SF metadata), `verify`, and
registry status. It writes `legacy_fixtures.json` and `legacy_fixtures.md` in this directory.
The Blood test `tests/legacy_compat_tests.blood` runs the same checks through
`ontzip.platform.api.decode_file` and `registry.compat()`. The shared `results.json` and
`leaderboard.md` are owned by the Wave 2H2a conformance track and are not modified by this
suite. See [../COMPATIBILITY.md](../COMPATIBILITY.md) for the payload matrix and policy.

`results.json` (schema 2) holds every tested codec on every corpus, with the exact build
provenance (`build.sha256`, `build.mtime` at run start, plus per-entry `build_sha256` so a
row measured on a different binary is visible), per-corpus bytes/ratio/bits-per-unit, wall
and CPU times, peak RSS, SHA-256 round-trip and per-edge-case status. `leaderboard.md`
renders the ranked tables per corpus with baselines, the edge-case matrix and repro
commands; if any entry was measured on a different build than the header build, the header
lists those entries and their sha256.

### Final results (Wave 7C H2e, build `8494d77e…` on `428fc7e`, conformance window 2026-12-30T20:55:45Z–23:00:28Z, merged 2026-12-31T00:04:57Z; 125 entries / 64 experiments / 25 corpora, 0 failures)

Selected rows (full ranked tables, baselines and edge-case matrix in `leaderboard.md`):

| Codec / mode | Corpus | Compressed B | Ratio | bits/unit | Enc MB/s | Dec MB/s | Peak RSS | Edges |
|---|---|---:|---:|---:|---:|---:|---:|---|
| ontzip-cli signal-sf ss_128 4t | signal | 55,669,815 | 2.48x | 6.445 b/s | 4.0 | 2.9 | 366.6 MB | 9/9 +2/2 |
| ontzip-cli signal-sf plasmid_v3 8t | pod5 (plasmid_556) | 498,773,529 | 1.12x | 6.100 b/s | 0.5 | 0.4 | 3.7 GB | 15/15 +2/2 |
| ontzip-cli signal-sf fast64 4t | pod5 (plasmid_556) | 502,486,508 | 1.11x | 6.145 b/s | 3.0 | 2.7 | 2.5 GB | 15/15 +2/2 |
| ontzip-cli signal-sf chrom_128 4t | pod5_wave1 (chrom_acc_576) | 226,750,552 | 1.08x | 6.416 b/s | 1.7 | 1.9 | 1.8 GB | 15/15 +2/2 |
| ontzip-cli fastq-nn gm 4t | fastq | 76,417,107 | 3.23x | 4.970 b/b | 0.5 | 0.7 | 1.4 GB | 13/13 +2/2 |
| ontzip-cli fastq-nn zymo 4t | fastq_zymo | 155,009,073 | 4.59x | 3.903 b/b | 0.8 | 1.0 | 2.4 GB | 13/13 +2/2 |
| ontzip-cli fastq-nn 16s 4t | fastq_16s | 270,169,721 | 3.85x | 4.216 b/b | 0.8 | 0.8 | 2.6 GB | 13/13 +2/2 |
| ontzip-cli fastq-nn v2 gm 4t | fastq | 77,933,887 | 3.16x | 5.068 b/b | 0.8 | 0.9 | 1.4 GB | 13/13 +2/2 |
| ontzip-cli fastq-cons 4t | fastq | 81,856,090 | 3.01x | 5.323 b/b | 1.2 | 0.8 | 778.7 MB | 18/18 |
| ontzip-cli fastq-cons 4t | fastq_zymo | 168,120,059 | 4.23x | 4.233 b/b | 1.5 | 2.3 | 1.0 GB | 18/18 |
| ontzip-cli fastq-cons 4t | fastq_16s | 304,824,907 | 3.41x | 4.757 b/b | 1.6 | 1.2 | 861.3 MB | 18/18 |
| ontzip-cli pod5 4t | pod5 (plasmid_556) | 511,722,541 | 1.09x | 6.258 b/s | 30.7 | 200.0 | 1.9 GB | 15/15 |
| ontzip-cli pod5 4t | pod5_wave1 (chrom_acc_576) | 230,175,242 | 1.07x | 6.512 b/s | 29.1 | 232.0 | 622.6 MB | 15/15 |
| ontzip-cli bam2 --ref 4t | bam (demo_tumor) | 92,390,658 | 2.25x | 3.292 b/b | 1.4 | 0.6 | 1.3 GB | 17/17 +2/2 |
| ontzip-cli bam2 4t | bam (demo_tumor) | 100,452,877 | 2.07x | 3.580 b/b | 1.1 | 0.6 | 1.2 GB | 17/17 |
| ontzip-cli bam --ref 4t | bam (demo_tumor) | 109,754,801 | 1.89x | 3.911 b/b | 97.1 | 307.0 | 805.3 MB | 17/17 +2/2 |
| ontzip-cli bam 4t | bam (demo_tumor) | 117,063,263 | 1.77x | 4.172 b/b | 9.4 | 435.4 | 1.2 GB | 17/17 |
| ontzip-cli vcf 4t | vcf (giab_hg001_happy) | 20,601,834 | 4.97x | 28.141 b/rec | 446.4 | 512.7 | 259.4 MB | 19/19 |
| ontzip-cli vcf 4t | vcf_tier1 | 10,469,194 | 2.46x | 1131.621 b/rec | 24.7 | 641.0 | 651.7 MB | 19/19 |
| ontzip-cli vcf 4t | vcf_sup | 20,639,970 | 2.13x | 4611.382 b/rec | 116.3 | 1320.8 | 840.4 MB | 19/19 |
| ontzip-cli table auto 4t | table (happy_200k.pqt0) | 2,679,418 | 17.28x | 107.177 b/row | 7.6 | 69.5 | 188.5 MB | 11/11 |
| ontzip-cli bed 4t | bed_giab | 10,745,826 | 15.52x | 14.678 b/line | 173.4 | 227.8 | 486.7 MB | 12/12 |
| ontzip-cli bed 4t | bed_pileup | 7,134,583 | 58.52x | 10.898 b/line | 370.8 | 554.4 | 989.4 MB | 12/12 |
| ontzip-cli cram 4t | cram | 109,229,271 | 1.90x | 3.892 b/b | 32.1 | 142.5 | 696.5 MB | 17/17 +2/2 |
| ontzip-cli fast5-sf 4t | fast5_paf | 92,943,292 | 1.61x | 4.976 b/byte | 1.1 | 4.2 | 681.5 MB | 6/6 |
| ontzip-cli fast5 4t | fast5_paf | 93,610,396 | 1.60x | 5.012 b/byte | 2.0 | 37.6 | 462.2 MB | 6/6 |
| ontzip-cli fast5 4t | fast5_ssm1 | 55,685 | 4.76x | 1.679 b/byte | 4.3 | 10.7 | 14.0 MB | 6/6 |
| ontzip-cli slow5 4t | slow5_test1 | 4,048,238 | 5.01x | 1.597 b/byte | 11.3 | 70.2 | 115.4 MB | 6/6 |
| ontzip-cli blow5-sf uhr 4t | blow5_uhr | 644,903,446 | 1.12x | 7.171 b/byte | 0.7 | 3.6 | 1.2 GB | 6/6 |
| ontzip-cli blow5 4t | blow5_uhr | 655,761,223 | 1.10x | 7.292 b/byte | 1.3 | 11.9 | 808.7 MB | 6/6 |
| ontzip-cli blow5 4t | blow5_paf | 92,604,020 | 1.05x | 7.599 b/byte | 1.0 | 21.6 | 341.5 MB | 6/6 |
| ontzip-cli blow5-sf paf 4t | blow5_paf | 91,908,126 | 1.06x | 7.542 b/byte | 0.5 | 2.3 | 365.5 MB | 6/6 |
| ontzip-cli fastq --ref 4t | ref (demo_tumor FASTQ) | 117,395,892 | 4.09x | 4.241 b/b | 30.9 | 355.7 | 425.6 MB | 16/16 +2/2 |
| ontzip-cli fastq --ref 4t | ref_normal | 51,050,705 | 4.02x | 4.311 b/b | 26.3 | 297.1 | 428.3 MB | 16/16 +2/2 |
| ontzip-cli fastq --ref 4t | ref_demo | 40,190,961 | 3.31x | 5.309 b/b | 22.8 | 256.0 | 422.1 MB | 16/16 +2/2 |
| ontzip-cli fastq --ref 4t | ref_gm | 87,195,811 | 2.83x | 5.671 b/b | 20.4 | 282.6 | 400.6 MB | 16/16 +2/2 |
| ontzip-cli auto 4t | pod5_wave1 (chrom_acc_576) | 232,393,550 | 1.06x | 6.575 b/s | 60.0 | 113.1 | 594.8 MB | 15/15 |

Notes: 125 entries across 64 experiments and 25 corpora, 0 failures, 0 probe failures,
14 skipped; every entry was measured fresh on the final build `8494d77e…` (11,333,923 B,
commit `428fc7e` = Wave 6 + Wave 7A + Wave 7C + Blood v0.0.28 upgrade; byte-identical macOS
rebuild on rebased `6379e87`), so the leaderboard header lists no other-build rows; 34/34
key-size checks match and all 1,861 edge-case checks pass. The integrated codecs are
reflected in the sizes: FQZ10 (`--codec fastq-nn`, FQZ9 magic/version) 76,417,107 B (gm) /
155,009,073 B (zymo) / 270,169,721 B (16S) and FQZ10 v2 `--random-access` 77,933,887 B (gm);
BAMZ v5 (`bam2`, 8 MiB default blocks) 92,390,658 B `--ref` / 100,452,877 B no-ref (32 MiB
blocks: 92,389,944 B per Wave 6B); VCF4 20,601,834 B (GIAB) / 10,469,194 B (Tier 1) /
20,639,970 B (SUP). Wave 7A (ONTC `bam-fastq` BFQ1 joint recipe, 107,161,847 B demo archive)
leaves the ONTZ codec/CLI sizes above unchanged and its corpus layer is exercised by the
red-team platform `corpus_ontc` probe; Wave 7C (`CRR1` CRAM recipe) adds the platform
`ontc_cram_recipe` probe. SF v3 (ss 55,669,815 B; plasmid v3 498,773,529 B; fast64
502,486,508 B; chrom 226,750,552 B; all extra checks 9/9 +2/2 or 15/15 +2/2), FQZ5
(81,856,090 / 168,120,059 / 304,824,907 B, 18/18), BAMZ v1 `bam` (109,754,801 B `--ref` /
117,063,263 B no-ref, 17/17), CRAM 109,229,271 B (17/17 +2/2), BEDZ v2 (10,745,826 /
7,134,583 B, 12/12), table auto 2,679,418 B (11/11), ref FASTQ (117,395,892 / 51,050,705 /
40,190,961 / 87,195,811 B, 16/16 +2/2), fast5/fast5-sf/slow5/blow5/blow5-sf, and auto
pod5_wave1 232,393,550 B (15/15) are unchanged from Wave 5. Historical decode-only
experiments remain in the matrix for compatibility evidence: `fq-cm`/`integrated-fastq`
(FQZ4 v1 81,940,062 B) and `sig-cm`/`integrated-signal` (SCM1 56,071,340 B); current CLI
encoders emit FQZ10/FQZ4 v2 and SCM3. Timings were measured on a shared machine with
concurrent Wave 8 jobs (load averages ~20–90), so MB/s and RSS are pessimistic; sizes,
ratios, round-trips and edge cases are deterministic. The 14 skipped experiments are listed
in `leaderboard.md` (no bench binary / no `encode_into` pair / unknown kind); a full fresh
discovery on a clean worktree also skips 17 non-matrix experiment directories (bam-v3, bamz5,
fast5, fqz10, fqz6, slow5, vcf4, vcf-v2, sig-frontier, platform, lit-fastq-reorder,
lit-sigcomp-mlp, lit-signal-models, lit-vcf-context, integrated-bed, integrated-fast5,
integrated-slow5) that are not part of the 64-experiment matrix.

Historical Wave 5 H2c run (build `dedfa4da…` on `718cb91`, 2026-12-29): same 64
experiments / 125 entries / 25 corpora matrix, 0 failures, 0 probe failures, 14
skipped, all entries on `dedfa4da…`; superseded by the Wave 6 H2d and Wave 7C H2e runs
above (FQZ9 77,103,847 / 155,630,021 / 287,299,511 / 78,225,912 B, BAMZ v4 bam2
101,054,659 / 93,540,363 B, VCF3 21,033,368 / 10,472,603 / 20,641,831 B).

Wave 6 H2d main build note (historical; measured on Blood v0.0.26): `main` was `f4d7613`
(integrated Wave 6A FQZ10 + Wave 6B BAMZ v5 + Wave 6C VCF4 + Wave 6E ONTC v2 + Blood v0.0.26
upgrade + Wave 7A ONTC joint FASTQ+BAM recipe BFQ1); `build/ontzip` 11,515,395 B sha256
`1378263d…` (`build/ontzip-linux` 11,572,696 B sha256 `019cbbab…`). All 125 entries were
re-run fresh on that binary (every entry `build_sha256=1378263d…`; no old-build rows).
The red-team suites (0 serious) and legacy conformance (49/49) were also refreshed on
`1378263d…`. Superseded by the Wave 7C H2e run above.

### Red team + fuzzers (Wave 7C H2e, final build `8494d77e…`)

`experiments/redteam-wave4/tools/run_all.sh` on the final build: **0 serious findings**
across all six suites.

| Suite | total | serious | counts |
|---|---:|---:|---|
| corrupt | 15 codecs | 0 | 27,437 cases: 27,387 `clean_fail`, 50 `accepted_invalid` (bam2), 0 trap/crash/timeout/silent_corruption |
| fuzz | 20 targets | 0 | 1,768 cases (1,216 file + 552 payload), 0 serious |
| stream | 21 | 0 | 21 ok (19 codecs + large single record + large stream) |
| cross_version | 47 | 0 | 47/47 golden fixtures (21 legacy) |
| platform | 32 | 0 | 32/32 probes (incl. `corpus_ontc` + new ONTC kind 7 `ontc_cram_recipe`) |
| audit | 39 | 0 | 38 ok, 1 info, 0 defects |

Run on `8494d77e…` (`428fc7e`, 2026-12-30T19:04:57Z–19:18:51Z): `bam2` corrupt
`accepted_invalid` is 50 (vs 34 on Wave 5 H2c / BAMZ v4; BAMZ v5 changes, still
non-serious/allowed); corrupt cases total 27,437 (vcf 4,486, bam2 1,179; generated mutation
counts follow the VCF4/BAMZ v5 container lengths); fuzz file counts are 776
`accepted_invalid` / 440 `clean_fail` (1,216 total) + 552 payload `clean_fail`;
`results/wave4_summary.json` records `8494d77e…`; `audit_probe.py` expected `auto` on VCF to
emit `VCF3` and was updated to `VCF4` (Wave 6C; byte-exact round-trip verified); platform
32/32 adds the new `ontc_cram_recipe` probe (tiny kind 7 / recipe 5 archive 3,182 B, recipe
1,390 B, verify OK 3/3, extract byte-exact, range rejects, 44 corrupt/crafted cases, 0
serious); see `docs/REDTEAM_WAVE4.md` §13.8. Historical Wave 6 H2d run on `1378263d…`
(`f4d7613` = Wave 6 + Wave 7A, 2026-12-30T02:27:04Z–02:44:59Z): same corrupt/fuzz/stream/
cross_version/audit counts, platform 31/31. Historical Wave 5 H2c run on `dedfa4da…`:
corrupt 27,445 cases (34 accepted_invalid bam2), same fuzz/stream/cross-version/audit counts.

New in Wave 2H2a (retained): `fastq-nn-v2` variant (corrupt 1,179 `clean_fail`; fuzz 13/51
file + 56 payload; stream determinism/info/1M block ok, enc RSS 109.9 MB / dec
RSS 99.6 MB), SF v3 golden fixtures (`golden_signal_sf3` 38,572 B SF01 v2,
`golden_signal_sf3_pod5` 45,776 B P5MD v2 + SFMD v3 + SFEB v1 + P5SG v2,
`golden_fastq_nn_v2` 367,483 B FQZ9 v2 2 chunks; `golden_signal_sf` kept as SF
v2 legacy), 14 Wave 4A legacy fixtures (manifest 47 fixtures, 21 legacy), and
platform probes `fqz9_v2_random_access`, `fast5_random_access`,
`slow5_random_access`, `blow5_random_access`, `signal_sf_v3_ontr`,
`signal_sf_v3_pod5`, `legacy_decode_paths` (16 legacy fixtures). See
[../REDTEAM_WAVE4.md](../REDTEAM_WAVE4.md) §13.

Wave 1 legacy red-team baseline (not rerun in Wave 2H2a): `run_redteam.py --group all`
1,059 ok, 305 clean_fail, 69 accepted_invalid, 0 trap/crash/timeout/silent_corruption/
wrong_roundtrip; legacy fuzzers 21,885 mutations, 0 serious.

### Corpora (25)

| Key | Kind | Source | Raw payload | Notes |
|---|---|---|---|---|
| `signal` | signal | `corpora/signal_subset.ontr` | 138,208,120 B, 242 reads, 69,097,518 samples | Wave 1 ONTR v1 |
| `fastq` | fastq | `corpora/gm24631_271.fastq.gz` | 246,637,171 B, 3,886 reads, 123,012,560 bases | Wave 1 gzip FASTQ |
| `fastq_zymo` | fastq | `corpora/wave2/zymo_gut_200k.fastq.gz` | 711,760,223 B, 200,000 reads, 317,695,885 bases | Wave 2 Zymo gut mock |
| `fastq_16s` | fastq | `corpora/wave2/bact_16s_barcode05.fastq` | 1,039,248,644 B, 334,571 reads, 512,598,331 bases | Wave 2 16S amplicon |
| `pod5` | pod5 | `corpora/wave2/plasmid_556.pod5` | 556,222,416 B, 208 reads, 654,130,945 samples | Wave 2 native .pod5 |
| `pod5_wave1` | pod5 | `corpora/chrom_acc_576.pod5` | 245,311,232 B, 966 reads, 282,753,070 samples | Wave 1 .pod5 |
| `bam` | bam | `corpora/wave2/demo_tumor.bam` | 382,070,490 B raw BAM (207,601,904 B BGZF), 14,990 records, 224,492,945 bases | Wave 2 aligned BAM, ref `chr20.fna` |
| `bam_normal` | bam | `corpora/wave2/demo_normal.bam` | 163,501,549 B raw (90,012,452 B BGZF), 7,642 records, 97,084,611 bases | ref `chr20.fna` |
| `bam_demo` | bam | `corpora/wave2/demo.bam` | 128,498,002 B raw (69,977,139 B BGZF), 6,632 records, 71,426,197 bases | ref `demo.fasta` |
| `vcf` | vcf | `corpora/wave2/giab_hg001_happy.vcf.gz` | 1,160,380,574 B raw VCF (102,304,634 B BGZF), 5,856,769 records, 212 header lines, 2 samples | Wave 2 GIAB happy VCF |
| `table` | table | `corpora/wave2/happy_200k.pqt0` | 46,308,825 B PQT0, 200,000 rows, 11 columns | Parquet-shaped table (happy VCF first 200k records) |
| `vcf_tier1` | vcf | `corpora/wave4/corpus/hg002_sv_tier1_v0.6.vcf.gz` | 154,770,760 B raw VCF (25,738,211 B BGZF), 74,012 records, 1 sample | Wave 4 SV tier1 VCF |
| `vcf_sup` | vcf | `corpora/wave4/corpus/hg002_sup_wf_sv.vcf.gz` | 546,000,094 B raw VCF (44,040,868 B BGZF), 35,807 records, 1 sample | Wave 4 SV SUP VCF |
| `bed_giab` | bed | `corpora/wave4/bed/giab_hg001_happy.bed` | 166,794,900 B, 5,856,769 lines | GIAB HG001 happy BED5 |
| `bed_pileup` | bed | `corpora/wave4/corpus/chrom_acc_pba15156_pileup_A0.bed.gz` | 417,539,127 B raw (55,948,955 B BGZF), 5,237,433 lines | Pileup BED18 gzip |
| `cram` | cram | `corpora/wave2/demo_tumor.bam` + `chr20.fna` | 207,601,904 B BGZF BAM, 14,990 records, 224,492,945 bases | CRAM v3.1 v2 encode; decoded SAM compared to samtools |
| `fast5_paf` | fast5 | `corpora/wave4/fast5/PAF27096_pass_d9de0dac_0.fast5` | 149,411,680 B | Native FAST5 PAF27096 |
| `fast5_ssm1` | fast5 | `corpora/wave4/fast5/ssm1.fast5` | 265,252 B | Native FAST5 ssm1 fixture |
| `slow5_test1` | slow5 | `corpora/wave4/slow5/test1.slow5` | 20,281,193 B | SLOW5 ASCII test1 |
| `blow5_uhr` | slow5 | `corpora/wave4/corpus/uhr_rna004_20k.blow5` | 719,411,836 B | BLOW5 UHR RNA004 20k |
| `blow5_paf` | slow5 | `corpora/wave4/slow5/paf_zstd_svb.blow5` | 97,491,274 B | BLOW5 PAF zstd svb |
| `ref` | ref | `samtools fastq -T '*' demo_tumor.bam` + `chr20.fna` | 480,143,295 B FASTQ, 13,525 reads, 221,451,311 bases | `--ref` mode |
| `ref_normal` | ref | `samtools fastq -T '*' demo_normal.bam` + `chr20.fna` | 205,247,791 B FASTQ, 7,154 reads, 94,737,381 bases | `--ref` mode |
| `ref_demo` | ref | `samtools fastq -T '*' demo.bam` + `chr20.fna` | 132,838,968 B FASTQ, 3,781 reads, 60,558,067 bases | `--ref` mode |
| `ref_gm` | ref | `gzip -dc gm24631_271.fastq.gz` + `chr20.fna` | 246,637,171 B FASTQ, 3,886 reads, 123,012,560 bases | `--ref` fallback (mostly unmapped) |

No decompressed corpus is ever written to disk: everything is loaded in memory and piped
over stdin/stdout.

### Edge cases (in memory, byte-exact round-trip required unless `allow_reject`)

- signal (9): empty, empty ONTR, zero-sample record, one record, one sample, int16 min/max,
  all-zero signal, multi-record, 1M-sample read.
- fastq (18): empty, one record, one base, N bases, lowercase, CRLF, missing trailing
  newline, plus line with id, qual starting with @/+, header with description, multi-record,
  identical reads, near-identical reads, high-coverage shared prefix, homopolymer, quality
  extremes, zero-length seq, 1M-base read.
- pod5 (15): tiny valid .pod5 files (1/8/16 reads, max int16, uncompressed, 100k-read
  skeleton) + empty/truncated/corrupt/concatenated.
- bam (17): empty, minimal/empty header, header-only, one record, unmapped, aux tags
  (NM/AS/XS/MD/RG/SA/B:C/H/f/A), multi-record, 100k-base read, zero-seq, truncated, bad
  magic, truncated record, huge block size, BGZF-wrapped/header-only/truncated/corrupt.
- vcf (19): empty, header-only, one record, multi-record (SNV/indel/symbolic `<DEL>`),
  no-header, CRLF, no final newline, 65,535-byte INFO, 100,000-byte INFO, 70,000-byte ID,
  70,002-byte sample value, lowercase bases, symbolic ALT, 2 samples, truncated record,
  binary garbage, BGZF-wrapped/truncated/corrupt.
- table (11): empty, zero rows, one row, mixed string/int64/double(NaN,-0.0,1e300)/bool
  columns, binary column, 1000 rows, 100,000-byte string, zero columns, bad magic,
  truncated, trailing garbage.
- ref (16): mismatch, empty/header-only/lowercase-N/short/CRLF refs, reverse complement,
  long 256k read, IUPAC reads, NUL ref, binary ref, truncated/bad FASTQ, qual mismatch.
- bed (12): empty, header-only, BED3/6/12/18, CRLF, no final newline, malformed
  fields, binary garbage, gzip/BGZF-wrapped.
- cram (17): empty, minimal empty header, header-only, one record, unmapped read,
  aux tags, multi-record, 100k-base read, zero-seq read, truncated BAM, bad magic,
  truncated record, huge block size, BGZF one-record/header-only/truncated/corrupt;
  decoded SAM compared to `samtools view -h --no-PG -T ref` after stripping
  regenerated MD/NM tags and sorting optional tags.
- fastq_nn (13, FQZ9): empty, one/multi read, low/high quality, non-UUID header,
  uppercase UUID, plus text, quality outside alphabet, CRLF, gzip input, truncated,
  binary garbage.
- fast5 (6): base FAST5, empty, truncated half, bad magic, trailing garbage, first
  byte flipped.
- slow5 (6): base SLOW5, empty, truncated half, bad magic, trailing garbage, first
  byte flipped.

### Adapters

- `integrated-<kind>` — generated Blood harness calling `ontzip.<kind>.codec.encode_into/decode_into`
  (built from a scratch copy of the root package in `~/.ontzip/work/conformance/integrated/`,
  including `third_party/`; `needs { ... }` signatures are wrapped in `provide { ... } { ... }`).
  The harness supports both failing and non-failing `encode_into`/`decode_into` signatures.
- `integrated-cli-*` — `build/ontzip` CLI adapters: `signal-scm` 1t/4t, `signal-scm2` 4t,
  `signal-edge/fast/levels/rice/speed/speed-rice` 4t, `fastq` 1t/4t + block sizes
  32M/16M/64M, `fastq-cons` (FQZ5) 1t/4t, `pod5` 1t/4t, `bam` 1t/4t, `bam --ref` 1t/4t,
  `vcf` 1t/4t, `table --mode auto|columnar` 4t, `ref` (`--codec fastq --ref`) 1t/4t,
  `ref-auto` 4t, `bam2` 4t and `bam2 --ref` 4t (BAMZ v4, codec id 7), `bed` 4t,
  `cram` 4t (BAM + `--ref`, SAM compared to samtools), `signal-sf` 4t (ss/plasmid/chrom
  models) and `signal-sf` plasmid_v3 8t (`model_plasmid_v3.sfm`,
  `--sf-ad-lr-w 0.000001 --sf-ad-group-mode 1`), `fastq-nn` 4t (FQZ9: built-in gm
  `gm_fast2_dim2n_h192_all`, `models/zymo_fast2_dim2n_h192_all.bin`,
  `models/16s_fast2x2_h192_all.bin`) and `fastq-nn --random-access` 4t (FQZ9 v2 gm;
  payload magic `FQZ9` + expected-size checks), `fast5`/`fast5-sf` 4t, `slow5` 4t,
  `blow5`/`blow5-sf` 4t (paf/uhr models), and `auto` 4t for
  signal/fastq/pod5/bam/vcf/bed. Per-adapter timeouts (raised for shared-machine
  contention): `fastq-cons` 7200 s (1t) / 5400 s (4t); `bam2` 7200 s; `fastq-nn`
  5400 s (7200 s for 16S); `signal-sf` 3600–21600 s (plasmid_v3 8t 21600 s;
  plasmid/chrom 5400 s); `cram` 5400 s; `blow5` 5400 s; `blow5-sf` 2400–7200 s;
  `fast5`/`fast5-sf`/`slow5` 1800 s; `bed` 1200 s; every other adapter uses the
  runner `--timeout` (default 600 s).
- `experiments/*` — bench binaries (stdio-v1), `bench.json`/`conformance.json` manifests,
  or Blood-package harness fallback (`encode_into`/`decode_into`). A binary that ignores
  stdin (e.g. a standalone self-bench program) is skipped with a clear reason instead of
  being reported as a probe failure.

## Run

```sh
tools/conformance.sh --all                 # Wave 1 experiments + integrated
tools/conformance.sh --all --wave2         # + Wave 2/4 corpora (fastq_zymo, fastq_16s, pod5, pod5_wave1, bam*, vcf*, bed*, cram, fast5*, slow5*, blow5*, table, ref*)
tools/conformance.sh --experiment NAME [--corpus KEY[,KEY]] [--timeout N]
tools/conformance.sh --experiment NAME --no-corpus     # edge cases only
tools/conformance.sh --list                # show discovered adapters and skip reasons
tools/conformance.sh --selftest            # validate the runner itself (15 corpora, 12 kinds, identity benches)
tools/conformance.sh --all --no-integrated # experiments only
tools/conformance.sh --all --no-bgzf-check # skip the BGZF-source re-encode check for bam/vcf
```

Outputs (in `docs/conformance/`):
- `leaderboard.md` — ranked tables per corpus (signal by bits/sample, FASTQ by bits/base,
  BAM/VCF/ref by bits/base, table by bits/row), baselines, edge-case matrix, failures with
  repro commands.
- `results.json` — full structured results (schema 2; build provenance, bytes, ratio,
  bits/unit, enc/dec wall+internal+CPU times, peak RSS, SHA-256, per-edge-case status).

Exit code: 0 if every tested codec passes, 1 if any codec fails, 2 on usage/setup error.

## Standard bench protocol (stdio-v1)

A bench binary in `experiments/<name>/bench/` (or `bench`, `build/*bench*`, top-level
`*bench*`) must support:

```sh
<bench> encode    # stdin: raw bytes  -> stdout: self-describing compressed blob
<bench> decode    # stdin: compressed -> stdout: exact raw bytes
```

- Exit 0 on success; nonzero with a message on stderr on failure.
- The compressed blob must be self-describing (the decoder gets no separate raw-length
  argument on the wire; the bench binary may prepend `u64 LE raw_len` itself, as the
  reference does).
- The binary reads all of stdin into memory, encodes/decodes in memory, writes stdout. No
  temp files.
- Optional stderr timing line (recommended; used for codec-only MB/s):
  `ontz-bench encode_ns=<u64>` and `ontz-bench decode_ns=<u64>`.
  Without it the runner reports end-to-end wall MB/s (which includes pipe I/O).

Minimal Blood bench: see `experiments/conformance/src/bench.blood`.

### Arg aliases

If `encode`/`decode` are not the binary's subcommands, the runner probes `enc`/`dec`,
`e`/`d`, `--encode`/`--decode`, `-e`/`-d`, and `encode --stdin --stdout` /
`decode --stdin --stdout`. For anything else, add a `conformance.json` in the experiment
directory:

```json
{
  "kind": "signal",
  "bench": "bench/bench",
  "encode_args": ["enc", "--stdio"],
  "decode_args": ["dec", "--stdio"],
  "label": "my-codec"
}
```

`kind` may be `signal`, `fastq`, `pod5`, `bam`, `vcf`, `table`, `ref`, or `both` (default
inferred from the directory name). The runner also understands the bench-harness `bench.json`
schema (`tools/bench.py`).

## Blood package fallback (no bench binary)

If the experiment has a `package.blood` and any `.blood` file declares free functions
`pub fn encode_into(raw: [u8], mut out: Bytes)` and
`pub fn decode_into(comp: [u8], raw_len: u64, mut out: Bytes)` (the SPEC codec interface),
the runner copies the package to `~/.ontzip/work/conformance/harness/<exp>/`, adds a generated
`conf_harness.bench.main` that speaks stdio-v1 (with timing lines), builds it with
`blood build --release -o bench`, and runs it. The original experiment directory is not
modified. `encode_into`/`decode_into` may or may not have a `fails` clause.

## What is measured

- **Round-trip**: decoded bytes must equal the expected raw bytes and SHA-256 must match.
  For `bam`, raw = uncompressed BAM stream (`BAM\1` + header + records); the original BGZF
  `.bam` is also encoded and its decoded output checked against the same raw stream.
  For `vcf`, raw = raw VCF text (`gzip -dc` of the BGZF `.vcf.gz`); the original BGZF
  `.vcf.gz` is also encoded and checked against the same raw text. For `table`, raw = PQT0
  columnar interchange bytes.
- **MB/s**: raw input bytes / seconds. With the optional `ontz-bench` stderr line, the
  codec-only time around `encode_into`/`decode_into` is used (marked `*` in the leaderboard);
  otherwise end-to-end wall time including pipe I/O is used. `results.json` records wall,
  internal, and child-CPU times separately.
- **Peak RSS**: child `ru_maxrss` from `wait4` (max of encode and decode).
- **Ratio**: vs raw bytes, except `bam`/`vcf` where it is vs the original BGZF file size
  (`ratio_vs_raw` is also recorded).
- **bits/unit**: bits/sample (signal, pod5), bits/base (fastq, bam, ref), bits/record (vcf),
  bits/row (table).
- **Build provenance**: `results.json["build"]` records `build/ontzip` sha256/size/mtime at
  run start; every entry also records `build_sha256` of `build/ontzip` at the moment it was
  tested. When the tree is rebuilt mid-run (other tracks landing codecs), re-run the
  affected rows with `--experiment NAME` (merges by corpus key into the existing
  `results.json`) and the leaderboard header lists any rows measured on another build.

## Baselines (same host; E2 Wave 2 baselines + R4 VCF/Parquet)

- Signal: POD5 VBZ sum 59,830,803 B = 6.927 bits/sample; delta+zigzag H0 bound 6.697.
- FASTQ: gzip 111,565,984 B (7.256 bits/base); zstd -19 98,851,859; zstd --ultra -22
  96,890,094; CoLoRd 90,024,198; SPRING 85,078,528.
- fastq_zymo: CoLoRd 183,765,606 B (4.6275 bits/base); SPRING 207,489,536 B (FAIL round-trip,
  header `@` corruption); zstd -22 209,193,546; gzip -9 273,403,797; BGZF -l 9 282,121,447.
- fastq_16s: CoLoRd 310,677,652 B (4.8487 bits/base); SPRING 348,765,696; BGZF -l 9
  492,040,937; gzip -9 503,139,806.
- pod5 (plasmid_556): FLAC -8 553,602,435 B (6.7705 bits/sample); VBZ sum 553,997,927;
  original .pod5 556,222,416.
- pod5_wave1 (chrom_acc_576): FLAC -8 242,558,776 B (6.8628 bits/sample); VBZ sum
  244,780,185; original .pod5 245,311,232; zstd -22 288,690,528.
- bam (demo_tumor): CRAM v3.1 L9 109,816,467 B (3.913 bits/base); CRAM default 110,211,169;
  BGZF L9 197,811,852; BGZF default 207,540,478; original 207,601,904.
- bam_normal: CRAM v3.1 L9 48,047,252; CRAM default 48,205,626; BGZF L9 85,915,615;
  BGZF default 90,013,463; original 90,012,452.
- bam_demo: CRAM v3.1 L9 53,724,957; CRAM default 53,936,768; BGZF L9 66,487,515;
  BGZF default 69,978,547; original 69,977,139.
- vcf (giab_hg001_happy): zstd -9 88,352,255 B (120.7 bits/record); gzip -9 92,187,037;
  BGZF original 102,304,634; zstd -3 106,025,109.
- table (happy_200k.pqt0): Parquet zstd L3 tuned 3,789,747 B (151.6 bits/row); raw PQT0
  46,308,825.
- ref: gzip -9 of the `samtools fastq -T '*'` stream — 206,484,804 (ref), 89,243,093
  (ref_normal), 59,081,048 (ref_demo), 111,431,629 (ref_gm).
