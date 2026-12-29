# Wave 5A — Independent audit and benchmark verification (final main `2112a80`)

**Audit date:** 2026-12-28/29 (Europe/London)
**Verified code commit:** `2112a80404ba3914c38b119a4c060cbf5363f7ae` — "Wave 4A: compatibility policy and legacy payload decode" (2026-12-28 20:39:28 +0000)
**Main at delivery:** `b2feaf3` — "Wave 2H2b: final benchmarks and docs reconciliation on 2112a80" (docs-only commit on top of `2112a80`; 14 docs files, no `src/` changes). Code is identical to `2112a80`; all codec measurements below apply to both. Documentation findings were re-checked against `b2feaf3` and the remaining stale items are listed in §4.
**Auditor:** Wave 5A (independent; no root edits, no commits)
**Deliverable:** this file (`experiments/audit-wave5/REPORT.md`)

## Scope and method

- Verified the final main commit `2112a80` in a fresh scratch worktree `/tmp/audit-wt` (clean checkout of `2112a80`), built with `blood build -o build/ontzip` (Blood v0.0.25, zig 0.17.1). All container sizes and SHA-256 values below were produced by that fresh binary unless stated otherwise.
- The main checkout `~/ontzip` was left untouched except for this report directory. H2a (`~/ontzip-wt/wave2p`, conformance/red-team) and H2b (`~/ontzip-wt/wave2q`, docs/benchmarks) were active during the audit; H2b's docs commit landed as `b2feaf3` on top of `2112a80` while the audit was running (docs-only; code identical). H2a's conformance/red-team work was still uncommitted at delivery.
- **Timing caveat:** the host was shared with concurrent crew threads (H2a/H2b and Wave 5B–5F jobs); load average was ~35–40 during most runs and reached ~58 during the long FQZ9/FQZ5/BAMZ v4/SF runs. Wall and user times are therefore pessimistic and not directly comparable to the isolated Wave 2G3/2G4/4C numbers. **Sizes and decoded SHA-256 values are deterministic and are the PASS/FAIL anchors.** Where a speed/RSS claim is checked, the measured value is reported with the load caveat.
- Every claim below is checked against the documentation as of `2112a80` (README.md, docs/SPEC.md, docs/BENCHMARKS.md, docs/USAGE.md, docs/PLATFORM.md, docs/ARCHITECTURE.md, docs/RESULTS.md, docs/EXPERIMENTS.md, docs/benchmarks/*), and re-checked against `b2feaf3` where H2b changed docs. Status legend: **PASS**, **PASS (load caveat)**, **FAIL**, **PARTIAL**, **NOT RERUN**, **PENDING**.

## 1. Executive verdict

| Area | Verdict | Notes |
|---|---|---|
| Build and root gates | **PASS** (with two reproducibility caveats) | Fresh build matches documented 10,143,027 B `0cbad2c8…`; `make linux` matches 10,252,136 B `616a7034…`; `blood check` ok, `blood lint` 0, `selftest` 34/34, `blood test` 263/263 with corpora, legacy conformance 48/48. Caveats: fresh clone without gitignored corpora fails 3 pod5 tests; `tools/conformance.py --wave2` integrated harness fails to build on `2112a80`. |
| Current codec sizes and lossless round-trips | **PASS** | All measured current codecs reproduce documented sizes and decoded SHA-256 exactly: SCM3/SEDG/SFSH/SFST/SLVL/SDW1, POD5, FQZ1/FQZ4 v2/FQZ5/FQZ9/FQZR, BAMZ v1/v4, CRAM v2, VCF3, BEDZ v2, FAST5 F5Z2/F5Z3, SLOW5/BLOW5 B5Z2/B5Z3, table FASTQ/SAM round-trips. |
| Documentation accuracy on `2112a80` / `b2feaf3` | **FAIL** | Multiple headline/current numbers are stale: FQZ4 v1 81,940,062 B as current FASTQ headline; SCM1 56,113,986/56,206,151/56,071,340 as current signal max; `--codec signal-scm` as explicit SCM1; F5Z3 92,945,118 B; B5Z3 644,904,128 B; Parquet SAM table 107,039,243 B and no-ref 114,758,573 B; `blood test` 257/257; README "best causal codec 6.4918"; README "-0.76% vs v2 fast64" (should be -0.74%); "-1.47% vs SCM3 8M" (should be -1.49%); SPEC §3 "< 5 GB" budget; stale ARCHITECTURE/RESULTS/USAGE/BENCHMARKS/PLATFORM sections. `b2feaf3` (H2b) fixes many but not all of these. |
| Reproducibility of documented commands | **PARTIAL** | Main checkout `build/ontzip` is a stale 3,271,315 B binary (sha `e61bf608…`, Dec 27 20:24), not the documented 10,143,027 B final build; docs commands run from the main repo without rebuilding use the old binary (e.g. VCF1 28,733,103 B instead of VCF3 21,033,368 B). `bench-wave4` verification results were produced with that stale binary. |
| Performance and RSS claims | **PASS (load caveat)** | Deterministic sizes match; measured speeds are 10–50% below documented isolated numbers under load 35–40 (e.g. SCM3 1T 0.44 s user vs 0.40 s; BAMZ v1 1T 202 MB/s user vs 222; FQZ1 1T dec 274 MB/s user vs 362–424). Streaming RSS claim verified (34.9 MB ≤ 64.1 MB). FQZ9 gm RSS 653/700 MB matches Wave 4C. |
| Hidden regressions / trade-offs | **See §5** | Real trade-offs documented: FQZ9 v2 +1.455% size for random access; SF v3 48 min enc/dec for -0.74% vs fast64; BAMZ v4 decode 0.37 MB/s 4T vs v1 222 MB/s 1T; Wave 4A binary +1,437,744 B (+16.5%) for legacy decode; 16S FQZ9 decode RSS 2.84 GB (only -9.3% vs 3.13 GB baseline); ONTC create RSS 3.14 GB (up from 3.02 GB). |

## 2. Build, gates, and provenance

Fresh worktree `/tmp/audit-wt` at `2112a80`; `export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"`.

| Check | Documented | Measured on fresh `2112a80` build | Status |
|---|---|---|---|
| `blood check` | ok | ok | PASS |
| `blood lint` | 0 findings | 0 findings | PASS |
| `blood test` | 263/263 | 263/263 with `corpora/` hardlinks; **3 pod5 tests fail without gitignored corpora** | PASS (caveat) |
| `./build/ontzip selftest` | 34/34 | 34/34 | PASS |
| `blood build -o build/ontzip` | 10,143,027 B sha256 `0cbad2c8451dec32a0b24aaf1b1baa7daa7b72c86b462f60bb5174495915ceab` | 10,143,027 B sha256 `0cbad2c8…` | PASS |
| `make linux` | 10,252,136 B static x86-64 ELF sha256 `616a7034b334130934943ccc740132dd01884974cc3a532c79e44c092baaaa7d` | 10,252,136 B sha256 `616a7034…`; `file` = ELF 64-bit LSB executable, x86-64, statically linked | PASS (runtime on x86-64 Linux not executed locally, as docs state) |
| Legacy conformance | 48/48 (13 legacy, 35 current) | 48/48 PASS | PASS |
| `tools/conformance.py --wave2` integrated harness | Wave 3 conformance 97 entries / 48 experiments / 15 corpora all PASS (README) | **Harness build fails on `2112a80`**: `integrated-signal` → `blood build failed (exit 1): [check] rejected service_wiring: this call needs ontzip.signal.scm3.ScmC … at src/zz_conformance_bench.blood:42:9`; `integrated-fastq` → `native link failed for conf_harness.bench.main -> bench; a native input is missing`. Both runs returned `tested: 0`. | FAIL (harness; H2a worktree has pending `tools/conformance.py` changes) |
| Main checkout `build/ontzip` | README/SPEC/PLATFORM say final build 10,143,027 B `0cbad2c8…` | `~/ontzip/build/ontzip` is **3,271,315 B sha256 `e61bf6089e748ae6a92ab0f089e9b2e8fd1f5efa332f4e426919b4890813a1ca`** (Dec 27 20:24); `selftest` 10/10; no `codecs` command; `enc --codec vcf` emits VCF1 28,733,103 B | FAIL (stale binary in main checkout; source rebuild is correct) |

Notes:
- `blood test` requires `corpora/chrom_acc_576.pod5` (gitignored). In a fresh clone without corpora, 3 pod5 tests fail; the README quick start does not mention this prerequisite.
- `tools/conformance.py --wave2` failure is a real `2112a80` state: the generated harness calls `ontzip.signal.codec.decode_into` without providing the `ScmC` service, and the FASTQ harness native link is missing. H2a is actively modifying `tools/conformance.py` in `~/ontzip-wt/wave2p` (89 lines changed) to address this; not landed on `2112a80`.

## 3. Claim-by-claim verification

### 3.1 Signal (ONTR and POD5)

All ONTR containers decode to SHA-256 `b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d` (raw `signal_subset.ontr`). All POD5 containers decode byte-identically to the source file (`342d303b…` plasmid, `98e2130d…` chrom, `cf1ea546…` HG002).

| Claim (doc location) | Documented | Measured on `2112a80` | Status |
|---|---|---|---|
| `--codec signal --block-size 8M` (SEDG) — README/BENCHMARKS/SPEC | 56,273,581 B | 56,273,581 B, magic SEDG, decode SHA `b647f6ca…` | PASS |
| `--codec signal --block-size 64M` — README/BENCHMARKS/SPEC/USAGE/ARCHITECTURE/RESULTS/EXPERIMENTS/leaderboard | SCM1, 56,113,986 B | **SCM3, 56,092,001 B** (magic `SCM3`; 2 blocks); `--codec signal-scm3` and `--codec signal-scm2` at 64M also 56,092,001 B | **FAIL** (stale dispatch/size; H2b fixes most docs) |
| `--codec signal --block-size 32M` — USAGE/ARCHITECTURE/EXPERIMENTS | SCM1, 56,206,151 B | **SCM3, 56,143,543 B** | **FAIL** (stale; H2b USAGE still says 56,206,151 at 32M) |
| `--codec signal-scm` / `--signal-mode scm` — USAGE/README | explicit SCM1 | **Alias for max mode**: 64M emits SCM3 56,092,001 B; SCM1 is decodable but never emitted by the CLI | **FAIL** (stale; H2b fixes) |
| `--codec signal-scm3` / `signal-scm2` 64M — README/SPEC | 56,092,001 B | 56,092,001 B each; decode SHA `b647f6ca…` | PASS |
| `auto` 8M — README/SPEC | 56,818,260 B | 56,818,260 B; decode SHA `b647f6ca…` | PASS |
| `signal-speed` 8M / 2M — README/SPEC | 57,364,988 / 57,484,252 B | 57,364,988 / 57,484,252 B; decode SHA `b647f6ca…` | PASS |
| `signal-rice` 8M — README/SPEC | 58,399,679 B | 58,399,679 B | PASS |
| `signal-levels` 8M / 64M — README/SPEC | 56,655,076 / 56,250,698 B | 56,655,076 / 56,250,698 B | PASS |
| `signal-edge` 8M — README/SPEC | SEDG 56,273,581 B | 56,273,581 B | PASS |
| SF `ss_128` ONTR — README/BENCHMARKS/SPEC | 55,669,815 B, 3 blocks, model 57,030 B, lr_x 300, decode SHA `b647f6ca…`, RSS 370/218 MB | 55,669,815 B, 3 blocks, model 57,030 B, lr_x 300, decode SHA `b647f6ca…`; RSS 369,147,904 B enc / 214,597,632 B dec (H2b; my earlier 370/218 MB) | PASS |
| SF `fast64` plasmid — README/BENCHMARKS/SPEC | 502,486,508 B | **502,486,508 B**; enc 602.39 s real / 463.72 s user, max RSS 1,875,591,168 B (peak footprint 3,434,762,008 B); dec 414.18 s real / 416.49 s user, max RSS 1,698,217,984 B, decode SHA `342d303b…`; verify 93/93 ok, raw_bytes 1,307,173,350 | PASS |
| SF `chrom_128` — README/BENCHMARKS/SPEC | 226,750,552 B (lr 0.003) | **226,750,552 B** with `--sf-lr 0.003`; enc 363.49 s real / 311.96 s user, max RSS 1,374,863,360 B (peak footprint 1,522,550,752 B); dec 245.85 s real / 284.27 s user, max RSS 573,882,368 B, decode SHA `98e2130d…`; verify 75/75 ok, raw_bytes 565,870,884. Note: without `--sf-lr 0.003` the same model gives 226,789,758 B (+39,206 B), so the flag is required to reproduce the documented size. | PASS |
| SF v3 384×3 plasmid — README/BENCHMARKS/SPEC | 498,773,529 B, 6.09998 b/s, 48.2 min enc / 47.9 min dec 8T | NOT RERUN (48 min/8T; H2b provenance records 498,773,529 B verified on `2112a80` via Wave 2H2a conformance with the same binary `0cbad2c8…`) | NOT RERUN |
| SCM3 1T decode `signal_subset` 64M — README/SPEC | 345 MB/s, 0.40 s user, RSS 208 MB | 0.44 s user (314 MB/s), 1.13 s real, RSS 208,109,568 B; decode SHA `b647f6ca…` | PASS (load caveat) |
| SCM3 plasmid 1T decode — README/SPEC | 250–260 MB/s (1.306 GB raw signal), RSS 1.02 GB | 6.26 s user = 208.6 MB/s user (12.88 s real), RSS 718,880,768 B; decode SHA `342d303b…` | PASS (load caveat; measured RSS below documented upper bound) |
| `signal-speed` 2M 8T streaming RSS — README/SPEC | ≤ 64.1 MB / 61.1 MiB | 34,930,688 B (33.3 MiB) dec; 0.87 s real / 0.29 s user; decode SHA `b647f6ca…` | PASS |
| POD5 plasmid 8M / 64M — README/BENCHMARKS/SPEC | 511,722,541 / 514,518,926 B | 511,722,541 / 514,518,926 B; decode SHA `342d303b…` | PASS |
| POD5 chrom 8M / 64M — README/BENCHMARKS/SPEC | 230,175,242 / 229,329,414 B | 230,175,242 / 229,329,414 B; decode SHA `98e2130d…` | PASS |
| POD5 HG002 8M / 64M — README/BENCHMARKS/SPEC | 449,754,503 / 447,939,273 B | 449,754,503 / 447,939,273 B; decode SHA `cf1ea546…`; 140 blocks P5MD=1 P5SG=139 (no P5FB) | PASS |
| `wave4_competitors.md` HG002 "verbatim fallback 480,002,959 B" | 480,002,959 B | Actual HG002 POD5 compresses to 449,754,503 / 447,939,273 B; 480,002,959 B is the verbatim baseline, not the ONTZ result | **FAIL** (stale wording; H2b adds historical note) |

### 3.2 FASTQ

All gm FASTQ containers decode to SHA-256 `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74` (raw gm FASTQ). FQZR `--ref` decodes to `516dd4e9…` (matches `samtools fastq -T '*' demo_tumor.bam`).

| Claim (doc location) | Documented | Measured on `2112a80` | Status |
|---|---|---|---|
| FQZ1 8M default (`--codec fastq`) — README/BENCHMARKS | 87,700,166 B | 87,700,166 B; decode SHA `417e1b94…`; enc 1.42 s real / 2.39 s user, RSS 73,924,608 B | PASS |
| FQZ4 v2 16M / 32M / 64M — README/BENCHMARKS/SPEC | 87,984,658 / 86,705,711 / 85,626,905 B | 87,984,658 / 86,705,711 / 85,626,905 B; decode SHA `417e1b94…` | PASS |
| FQZ4 v1 (cm) single-block — README "Strongest results" FASTQ row, SPEC, BENCHMARKS, USAGE, ARCHITECTURE, RESULTS, EXPERIMENTS, leaderboard | 81,940,062 B as current best | **Not CLI-producible on `2112a80`**: max `--block-size` is 64M (`128M`/`256M` rejected rc=2 "block size out of range (1024..67108864)"); FQZ4 v1 is decode-only/historical; only in-memory conformance harness can emit it. Current CLI FQZ4 v2 64M is 85,626,905 B; FQZ9 is 77,103,847 B. | **FAIL** (stale headline; H2b fixes README/SPEC/USAGE) |
| FQZ4 v2 single-block — BENCHMARKS/SPEC table | 84,033,974 B core (84,034,202 B table archive) | Not CLI-producible (max 64M); table archive measured 84,034,209 B / core 84,033,981 B (+7 B vs docs) | **FAIL** (7 B drift; negligible; docs should state in-memory only) |
| FQZ5 gm 64M — README/BENCHMARKS | 81,856,090 B | NOT RERUN (H2b measured 81,856,090 B, decode SHA `417e1b94…`) | NOT RERUN |
| FQZ5 zymo — README/BENCHMARKS | 168,120,059 B | 168,120,059 B; enc 386.85 s real / 202.85 s user, RSS 1,036,861,440 B; dec 854.86 s real / 240.67 s user, RSS 748,371,968 B (peak footprint 911,000,728 B), decode SHA `4fb5bda6…` | PASS |
| FQZ5 16S — README/BENCHMARKS | 304,824,907 B | **304,824,907 B**; enc 1347.34 s real / 377.59 s user, max RSS 984,907,776 B; dec 1354.76 s real / 397.77 s user, max RSS 1,069,023,232 B, decode SHA `d8ea3349…` | PASS |
| FQZ9 gm — README/BENCHMARKS/SPEC | 77,103,847 B, 5.0144 b/b | 77,103,847 B; enc 296.07 s real / 463.31 s user, RSS 653,492,224 B; dec 348.11 s real / 491.78 s user, RSS 699,760,640 B; decode SHA `417e1b94…`; verify 10/10 ok, raw_bytes 246,637,171, elapsed 694,348 ms | PASS |
| FQZ9 zymo — README/BENCHMARKS/SPEC | 155,630,021 B, 3.9190 b/b | **155,630,021 B**; enc 1266.46 s real / 1117.90 s user, max RSS 1,401,061,376 B; dec 1064.38 s real / 1116.31 s user, max RSS 2,041,413,632 B, decode SHA `4fb5bda6…` | PASS |
| FQZ9 16S — README/BENCHMARKS/SPEC | 287,299,511 B, 4.4838 b/b | **287,299,511 B**; enc 2153.24 s real / 2013.41 s user, max RSS 1,824,358,400 B; decode PENDING at report time (H2b decode SHA `d8ea3349…`) | PASS (size); decode PENDING |
| FQZ9 v2 gm (`--random-access --index`) — README/SPEC | 78,225,912 B + sidecar 106,084 B | NOT RERUN (H2b measured 78,225,912 B + 106,084 B sidecar, decode SHA `417e1b94…`) | NOT RERUN |
| FQZ9 rejects gzip path input — README/USAGE | rejected | `enc --codec fastq-nn gm24631_271.fastq.gz …` → rc=2, "gzip input with fastq-nn is not supported; use: gzip -dc …" | PASS |
| FQZ9 non-UUID header rejection — conformance edge | clean reject | `@notuuid` → rc=1, `CodecError.Invalid { reason: fastq-nn header }` | PASS |
| FQZ9 missing model file — USAGE | error | `--model /nonexistent.bin` → rc=1, `ontzip: I/O error` | PASS |
| FQZR `--ref` demo_tumor FASTQ — README | 117,395,892 B, 4.2408 b/b | 117,395,892 B; enc 40.12 s real / 19.15 s user, RSS 389,300,224 B; dec 7.63 s real / 2.00 s user, RSS 243,646,464 B; decode SHA `516dd4e9…` = raw SHA | PASS |
| FQZ4 v2 decode speed — README (H2b text "~99 MB/s") | ~99 MB/s | 1T dec 4.48 s user = 55 MB/s user (22.76 s real under load); H2b 4T 3.50 s user = 70.5 MB/s user | **PARTIAL** (not reproduced under load; docs should state thread count/load) |
| FQZ1 1T decode speed — README/BENCHMARKS | 362–424 MB/s 1T | 0.90 s user = 274 MB/s user (4.15 s real under load); decode SHA `417e1b94…`; RSS 23,085,056 B | PASS (load caveat) |

### 3.3 BAM and CRAM

| Claim (doc location) | Documented | Measured on `2112a80` | Status |
|---|---|---|---|
| BAMZ v1 tumor / normal / demo `--ref` — README/BENCHMARKS/SPEC | 109,754,801 / 48,523,856 / 39,582,837 B | 109,754,801 / 48,523,856 / 39,582,837 B; decode requires `--ref` (without: `CodecError.Invalid { reason: bam ref map }`); decode SHAs `a1258890…` / `656f95f8…` / `cdb6ed56…` match raw BAM | PASS |
| BAMZ v1 decode speed — README/SPEC | 222 MB/s 1T / 570 MB/s 4T (382,070,490 B raw BAM) | 1T: 1.89 s user = 202 MB/s user (4.62 s real under load), RSS 313,344,000 B; 4T: 1.03 s real / 1.97 s user = 371 MB/s real / 194 MB/s user, RSS 825,376,768 B | PASS (load caveat) |
| BAMZ v4 tumor — README/BENCHMARKS/SPEC | 93,540,363 B, 3.3334 b/b | **93,540,363 B**; enc 2088.79 s real / 2665.35 s user, max RSS 886,259,712 B; decode PENDING at report time (H2b decode pending; docs 0.34 MB/s 4T / 1,122 s) | PASS (size); decode PENDING |
| BAMZ v4 normal / demo — README/BENCHMARKS/SPEC | 42,465,081 / 31,230,633 B | NOT RERUN (H2b measured 42,465,081 / 31,230,633 B; +322 B / +266 B vs 32 MB handoff 42,464,759 / 31,230,367 B) | NOT RERUN |
| BAMZ v4 decode speed — README | ~0.34 MB/s 4T decode (1,122 s for 382 MB raw) | H2b measured 0.3734 MB/s 4T (1,023 s); my decode pending | NOT RERUN (H2b) |
| BAMZ v4 tumor enc RSS — README | Wave 4C 889 MB enc / 839 MB dec | My enc max RSS 886,259,712 B (matches 889 MB); H2b measured 928,579,584 B enc (+39.6 MB vs 889 MB) | PASS (my measurement matches; H2b variance noted) |
| CRAM v2 tumor / normal / demo — README/BENCHMARKS/SPEC | 109,229,271 / 47,818,130 / 39,451,705 B | 109,229,271 / 47,818,130 / 39,451,705 B; SAM SHAs `dc516cf2…` / `fb520c2a…` / `7261aa72…` | PASS |
| CRAM naming — README | "native CRAM v3.1 (v2 codec)" in one row, "native CRAM v2" in H2b | Codec ID 11, format ID 9, CRAM v3.1 stream, v2 codec. Both names refer to the same codec; docs should use one consistent label. | PARTIAL (naming) |

### 3.4 VCF and BED

| Claim (doc location) | Documented | Measured on `2112a80` | Status |
|---|---|---|---|
| VCF3 GIAB 32M — README/BENCHMARKS/SPEC | 21,033,368 B container (payload 21,031,080 B, 35 blocks) | 21,033,368 B (payload 21,031,080 B, 35 blocks); decode SHA `de5edef1…` | PASS |
| VCF3 GIAB 64M — README/BENCHMARKS/SPEC | 20,900,523 B container (payload 20,899,323 B, 18 blocks) | 20,900,523 B (payload 20,899,323 B, 18 blocks); decode SHA `de5edef1…` | PASS |
| VCF3 Tier 1 — README/BENCHMARKS/SPEC | 10,472,603 B container (payload 10,472,235 B, 5 blocks) | 10,472,603 B (payload 10,472,235 B, 5 blocks); decode SHA `acb72e39…` | PASS |
| VCF3 SUP — README/BENCHMARKS/SPEC | 20,641,831 B container (payload 20,640,695 B, 17 blocks) | 20,641,831 B (payload 20,640,695 B, 17 blocks); decode SHA `787c06c9…` | PASS |
| BEDZ v2 GIAB / pileup / trf / calls / v4.2.1 / sv_tier1 / draft — README/BENCHMARKS/SPEC | 10,745,826 / 7,134,583 / 963,147 / 1,045 / 1,214,531 / 119,608 / 1,214,018 B | All match exactly; decode SHAs `8ec49d7a…` (GIAB) / `acff2922…` (pileup) | PASS |
| BEDZ v2 64M GIAB / pileup — BENCHMARKS | 10,736,262 / 7,104,331 B | 10,736,262 / 7,104,331 B | PASS |
| BEDZ v2 vs v1 percentages — README/BENCHMARKS | -5.24% GIAB / -32.23% pileup vs v1 | NOT RERUN (v1 is decode-only; legacy fixture conformance 48/48 covers decode) | NOT RERUN |

### 3.5 FAST5, SLOW5, BLOW5

| Claim (doc location) | Documented | Measured on `2112a80` | Status |
|---|---|---|---|
| `fast5` ssm1 — README/BENCHMARKS | 55,685 B | 55,685 B; enc 0.05 s, RSS 14,647,296 B | PASS |
| `fast5` PAF — README/BENCHMARKS | 93,610,396 B (F5Z2, inner 93,609,580 B, 12 blocks) | 93,610,396 B, 12 blocks; enc 130.27 s real / 70.41 s user, RSS 484,769,792 B | PASS |
| `fast5-sf` PAF — README/BENCHMARKS | 92,945,118 B (F5Z3, inner 92,944,302 B) | **92,943,292 B** (F5Z3, 12 blocks; -1,826 B vs docs); enc 211.88 s real / 199.94 s user, RSS 521,240,576 B | **FAIL** on `2112a80` (stale docs); `b2feaf3` fixes README/USAGE/BENCHMARKS to 92,943,292 B |
| `slow5` test1 — README/BENCHMARKS | 4,048,238 B (inner 4,048,126 B) | 4,048,238 B, 1 block; enc 5.05 s real / 1.82 s user, RSS 117,358,592 B | PASS |
| `blow5` PAF — README/BENCHMARKS | 92,604,020 B (B5Z2, 12 blocks) | 92,604,020 B, 12 blocks; enc 106.36 s real / 59.14 s user, RSS 436,207,616 B | PASS |
| `blow5-sf` PAF — conformance leaderboard/README | 91,909,804 B (B5Z3) | **91,908,126 B** (B5Z3, -1,678 B vs docs); enc 423.98 s real / 211.51 s user, RSS 236,584,960 B; dec 116.46 s real / 98.76 s user, RSS 232,898,560 B, SHA `10e12464…` | **FAIL** (stale docs; H2b fixes to 91,908,126 B) |
| `blow5` uhr — README/BENCHMARKS | 655,761,223 B (B5Z2, inner 655,756,119 B, 79 blocks) | **655,761,223 B**; enc 1169.49 s real / 317.40 s user, max RSS 971,358,208 B (peak footprint 1,144,833,440 B); dec 94.15 s real / 37.69 s user, max RSS 199,540,736 B, decode SHA `bce9ba28…` | PASS |
| `blow5-sf` uhr — README/BENCHMARKS | 644,904,128 B (B5Z3, inner 644,899,152 B, 77 blocks) | **644,903,446 B** (B5Z3, -682 B vs docs); enc 1697.53 s real / 1046.21 s user, max RSS 1,125,187,584 B; dec 660.91 s real / 515.21 s user, max RSS 395,689,984 B, decode SHA `bce9ba28…` | **FAIL** (stale docs; H2b fixes to 644,903,446 B) |

### 3.6 Parquet table mode

| Claim (doc location) | Documented | Measured on `2112a80` | Status |
|---|---|---|---|
| `table enc --mode auto happy_200k.pqt0` — README/BENCHMARKS/PLATFORM | 2,679,418 B, decode SHA `e4960af6…` | 2,679,418 B; decode SHA `e4960af6…` | PASS |
| `enc --codec auto` on PQT0 — README | same 2,679,418 B; JSON works | 2,679,418 B; JSON works; decode SHA matches | PASS |
| Generic delta on PQT0 — README | 46,309,263 B, 0.05 s, 55 MB RSS | 46,309,263 B, 0.05 s, 54,984,704 B RSS | PASS |
| FASTQ table gm24631 — README/BENCHMARKS/SPEC/USAGE | 84,034,202 B archive (core 84,033,974 B), -11.3% vs Parquet L19 | 84,034,209 B archive / 84,033,981 B core (+7 B); table round-trip `table_equal: true`, canonical hash `c0f9d7b8…` matches | PASS (7 B drift; note in docs) |
| SAM table demo_tumor `--ref` — README/BENCHMARKS/SPEC/USAGE/RESULTS/ARCHITECTURE/EXPERIMENTS | 107,039,243 B, -17.7% vs Parquet L19, -2.5% vs CRAM L9 | **109,755,205 B archive / 109,754,545 B core** (+2,715,962 B, +2.54%); -0.06% vs CRAM v3.1 L9 109,816,467 B; table round-trip `table_equal: true`, canonical hash `1e40f295…` | **FAIL** (stale old range-coded BAMZ; H2b does not fix README/SPEC/USAGE/BENCHMARKS/RESULTS/ARCHITECTURE/EXPERIMENTS) |
| SAM table demo_tumor no-ref — README/BENCHMARKS/SPEC/USAGE/RESULTS/ARCHITECTURE/EXPERIMENTS | 114,758,573 B, -11.8% vs Parquet L19 | **117,063,668 B archive / 117,063,008 B core** (+2,305,095 B, +2.01%); -10.0% vs Parquet L19 130,076,336 B | **FAIL** (stale; same docs) |
| `info` on PQTZ | — | `CodecError.BadMagic` (expected: PQTZ is a standalone table archive, not ONTZ; docs say so) | PASS (expected) |

### 3.7 Platform features

| Claim (doc location) | Documented | Measured on `2112a80` | Status |
|---|---|---|---|
| `pod5-to-ontr --stride 4` — README/PLATFORM | byte-exact SHA `b647f6ca…` | SHA `b647f6ca…` | PASS |
| `bam2sam` raw/container — README/PLATFORM | demo `7261aa72…`, tumor `dc516cf2…` | demo `7261aa72…`, tumor `dc516cf2…` | PASS |
| `info --json --deep` signal 8M — README/USAGE | works | JSON emitted, 16 blocks, payload magics SEDG, raw 138,208,120 B | PASS |
| `info --deep` on SF container — README/USAGE | rejected exit 2 | exit 2 | PASS |
| `verify` — README/USAGE | 16/16 blocks ok | 16/16 ok | PASS |
| `index build` v2 sidecar — README/PLATFORM | 7,126 B for signal 8M (242 records) | 7,126 B, 242 records, 16 blocks, 4,472 ms | PASS |
| `get-record` — README/USAGE | works with `--index`; auto-detects `<container>.oidx` | With `--index`: works. Auto-detect works when sidecar is `<container>.oidx` (POD5 record 0: 251,400 B, 33 ms). Without a matching `.oidx` name: `ontzip: I/O error` (documented requirement). | PASS |
| `get-read` POD5 — README/PLATFORM | returns ONTR record for UUID | 251,400 B = 54 B ONTR header + 251,346 B signal; payload SHA `34e1d136…` matches pod5 signal bytes. **Header read_id UUID is all zeros** (not documented). | PASS (payload); minor doc gap |
| `recover` truncate footer — README/PLATFORM | raw SHA `b647f6ca…` | raw SHA `b647f6ca…`; 16/16 recovered | PASS |
| `recover --rebuild` — README/PLATFORM | verifies 16/16 | 16/16; rebuilt=true | PASS |
| `bench-random` — README/PLATFORM | ok | 8 samples, 0 block errors, 0 range errors; block median 279,487 µs (35.8 MB/s under load) | PASS |
| `bench-recovery` — README/PLATFORM | 10 variants verified true | 10/10 verified=true; `truncate_footer` and `corrupt_payload` rebuilt_ok=true | PASS |
| `get-region` BAM with index — README/PLATFORM | works | chr20 100000–110000: 206 records, 8,903,863 B, 790 ms | PASS |
| `corpus create/info/verify/extract/selftest` — README/PLATFORM | works | 4-member manifest: archive 4,236,857 B; info/verify OK 4/4; extract/selftest OK | PASS |
| `corpus range` on ONTZ member — README/PLATFORM | cleanly unsupported | `corpus: unsupported: range extraction not supported for ONTZ members` | PASS |
| BGZF recipe range — README/PLATFORM | returns original compressed-file bytes | `part == comp[1000000:1001000]`; raw range matches | PASS |
| `get-region` on FAST5/SLOW5/FQZ9 — README/PLATFORM | fails cleanly | NOT RERUN (H2b provenance records clean failure for codecs 8/9/12) | NOT RERUN |
| ONTC 16-member archive — PLATFORM/SPEC | 1,774,225,934 B `c9351e11…`, verify 16/16 | NOT RERUN (H2b measured 1,774,225,934 B `c9351e11…`, verify 16/16; my 4-member corpus test passed) | NOT RERUN |
| `profiles --json` / `codecs --json` — PLATFORM | 24 rows / 14 codecs | NOT RERUN directly (H2b provenance records 24 rows, 14 codecs; `--help` lists codecs) | NOT RERUN |

### 3.8 Performance and RSS claims

| Claim (doc location) | Documented | Measured on `2112a80` | Status |
|---|---|---|---|
| FQZ9 gm RSS — README/PLATFORM/USAGE | 0.65 GB enc / 0.78 GB dec | 653,492,224 B enc (0.65 GB) / 699,760,640 B dec (0.70 GB) | PASS |
| FQZ9 zymo / 16S RSS — README/PLATFORM/USAGE | 1.72/1.70 GB; 2.36/2.84 GB | zymo enc max RSS 1,401,061,376 B (docs/H2b 1.72 GB); zymo dec max RSS 2,041,413,632 B (docs/H2b 1.70 GB — measured higher); 16S enc max RSS 1,824,358,400 B (docs/H2b 2.36 GB); 16S dec PENDING | PARTIAL (RSS varies; 16S dec PENDING) |
| FQZ5 zymo enc RSS — H2b provenance | 1,060,503,552 B | 1,036,861,440 B | PASS |
| SF ss_128 RSS — README/BENCHMARKS | 370/218 MB | 369,147,904 / 214,597,632 B (H2b; my earlier 370/218 MB) | PASS |
| SF fast64 / chrom_128 RSS — README/BENCHMARKS | fast64 4.00/2.08 GB; chrom 1.53/0.83 GB (H2b) | fast64 enc max RSS 1,875,591,168 B / peak footprint 3,434,762,008 B; dec max RSS 1,698,217,984 B. chrom_128 enc max RSS 1,374,863,360 B / peak footprint 1,522,550,752 B (matches H2b 1.53 GB peak footprint); dec max RSS 573,882,368 B. | PASS (peak footprint; max RSS lower) |
| BAMZ v4 tumor enc/dec RSS — README | Wave 4C 889 MB enc / 839 MB dec | My enc max RSS 886,259,712 B (matches 889 MB); H2b measured 928,579,584 B enc (+39.6 MB vs docs); dec PENDING | PASS (my measurement matches; H2b variance noted) |
| BAMZ v4 decode speed — README | ~0.34 MB/s 4T (1,122 s) | H2b measured 0.3734 MB/s 4T (1,023 s); my decode PENDING at report time | NOT RERUN (H2b) |
| FQZ1 1T decode — README/BENCHMARKS | 362–424 MB/s | 274 MB/s user (0.90 s user; 4.15 s real under load) | PASS (load caveat) |
| FQZ4 v2 decode — README (H2b) | ~99 MB/s | 55 MB/s user 1T (4.48 s user; 22.76 s real); H2b 4T 70.5 MB/s user | **PARTIAL** (not reproduced; state threads/load) |
| SCM3 1T decode — README/SPEC | 345 MB/s / 0.40 s user | 0.44 s user = 314 MB/s; RSS 208 MB | PASS (load caveat) |
| SCM3 plasmid 1T — README/SPEC | 250–260 MB/s | 208.6 MB/s user (6.26 s user; 12.88 s real) | PASS (load caveat) |
| BAMZ v1 1T/4T decode — README/SPEC | 222 / 570 MB/s | 202 MB/s user 1T; 371 MB/s real 4T (194 MB/s user) | PASS (load caveat) |
| Streaming RSS ≤ 64.1 MB — README/SPEC | ≤ 64.1 MB / 61.1 MiB | 34,930,688 B (33.3 MiB) on `signal-speed` 2M 8T decode | PASS |

## 4. Discrepancy list

Severity: **H** = headline/current claim wrong or reproducibility blocker; **M** = stale secondary number or arithmetic error; **L** = wording/historical clarity.

| # | Sev | Location | Documented | Actual (code `2112a80` = `b2feaf3`) | Evidence | `b2feaf3` status |
|---|---|---|---|---|---|---|
| D1 | H | Main checkout `build/ontzip` vs README/SPEC/PLATFORM "final build 10,143,027 B `0cbad2c8…`" | 10,143,027 B `0cbad2c8…` | `~/ontzip/build/ontzip` = 3,271,315 B `e61bf608…` (Dec 27 20:24); `selftest` 10/10; no `codecs`; VCF1 28,733,103 B | `ls -l`, `shasum -a 256`, `./build/ontzip selftest`, `./build/ontzip enc --codec vcf` | Not addressed (main tree; H2b builds in worktree) |
| D2 | H | README "Strongest results" FASTQ row; SPEC §1/§6; BENCHMARKS; USAGE; ARCHITECTURE; RESULTS; EXPERIMENTS; leaderboard | FQZ4 v1 (cm) 81,940,062 B as current best | Not CLI-producible (max block 64M; v1 decode-only). Current CLI: FQZ4 v2 64M 85,626,905 B; FQZ9 77,103,847 B | `enc --codec fastq --block-size 64M` = 85,626,905; `--block-size 128M` rc=2; `enc --codec fastq-nn` = 77,103,847 | README/SPEC/USAGE fixed; ARCHITECTURE/RESULTS/EXPERIMENTS/leaderboard still stale |
| D3 | H | BENCHMARKS/SPEC/USAGE/ARCHITECTURE/RESULTS/EXPERIMENTS/leaderboard: `--codec signal` / `--signal-mode max` / `scm` | SCM1 56,113,986 B (64M), 56,206,151 B (32M), 56,071,340 B single-block; `signal-scm` = explicit SCM1 | SCM3 56,092,001 B (64M), 56,143,543 B (32M); `signal-scm`/`--signal-mode scm` alias max mode → SCM3; SCM1 never CLI-emitted | `enc --codec signal --block-size 64M` = 56,092,001 magic SCM3; 32M = 56,143,543; `--codec signal-scm` 64M = 56,092,001 | README/SPEC/USAGE/BENCHMARKS mostly fixed; USAGE still says 56,206,151 at 32M; ARCHITECTURE/RESULTS/EXPERIMENTS/leaderboard stale |
| D4 | H | README/BENCHMARKS/SPEC/USAGE/RESULTS/ARCHITECTURE/EXPERIMENTS: Parquet SAM table | 107,039,243 B `--ref` (-2.5% vs CRAM L9); 114,758,573 B no-ref (-11.8% vs Parquet L19) | 109,755,205 B archive / 109,754,545 B core `--ref` (-0.06% vs CRAM L9); 117,063,668 B archive / 117,063,008 B core no-ref (-10.0% vs Parquet L19) | `tools/parquet_ontz.py table-enc` on demo_tumor SAM table; round-trip `table_equal: true` | **Not fixed on b2feaf3** in README/SPEC/USAGE/BENCHMARKS/RESULTS/ARCHITECTURE/EXPERIMENTS |
| D5 | H | README/BENCHMARKS/SPEC/USAGE/ARCHITECTURE/PLATFORM/EXPERIMENTS: F5Z3/B5Z3 | F5Z3 92,945,118 B; B5Z3 PAF 91,909,804 B; B5Z3 uhr 644,904,128 B | F5Z3 92,943,292 B (-1,826 B); B5Z3 PAF 91,908,126 B (-1,678 B); B5Z3 uhr 644,903,446 B (-682 B) | `enc --codec fast5-sf` = 92,943,292; `enc --codec blow5-sf` PAF = 91,908,126, uhr = 644,903,446; decoded SHAs match | b2feaf3 fixes README table/paragraph, USAGE, PLATFORM note, BENCHMARKS provenance; PLATFORM lines 866/874, ARCHITECTURE, EXPERIMENTS lines 2506/2508 still carry old numbers (historical sections) |
| D6 | H | README quick start `make test # blood test: 257/257` | 257/257 | 263/263 with corpora; 3 pod5 tests fail without gitignored `corpora/chrom_acc_576.pod5` | `blood test` | Fixed to 263/263; fresh-clone caveat not documented |
| D7 | H | `tools/conformance.py --wave2` integrated harness | Wave 3 conformance 97 entries / 48 experiments / 15 corpora all PASS | Harness build fails on `2112a80` (signal service_wiring; fastq native link); `tested: 0` | `python tools/conformance.py --wave2 --work-dir …` | H2a worktree has pending `tools/conformance.py` changes |
| D8 | M | README/BENCHMARKS/SPEC: percentage arithmetic | "-0.76% vs v2 fast64"; "-1.47% vs SCM3 8M" | -0.74% (3,712,979 / 502,486,508 = 0.739%); -1.49% (3,424,690 / 230,175,242 = 1.488%) | arithmetic | **Not fixed on b2feaf3** in README/SPEC/BENCHMARKS |
| D9 | M | README "Honest targets": "Measured gains are -6.3% to -7.6% vs VBZ / -5.4% to -7.6% vs FLAC -8"; "best causal codec is 6.4918 bits/sample" | -6.3% to -7.6% vs VBZ; 6.4918 b/s | SF v3 plasmid -9.97% vs VBZ / -9.90% vs FLAC; SF ss_128 -6.95% / -6.06%; best causal codec 6.09998 b/s (plasmid) / 6.4454 (ONTR) | README table rows 21–23; SPEC §1 | **Not fixed on b2feaf3** in README "Honest targets" |
| D10 | M | README "Speed trade-offs": FQZ9 speeds "0.75/0.96 MB/s 4T on gm, 1.07/1.06 on zymo, 0.99/1.12 on 16S" | mixed Wave 4C gm/zymo + Wave 2G3 16S timings | gm measured 0.83 enc / 0.71 dec MB/s (296/348 s); H2b zymo 1438 s enc (paused) / 427.5 s dec; 16S 750/559 s; timings are load-dependent and should state build/load | my FQZ9 gm; H2b provenance | **Not fixed on b2feaf3** |
| D11 | M | README "FQZ4 (cm) runs at 3.3–4.0 MB/s" | 3.3–4.0 MB/s | FQZ4 v1 decode-only; current FQZ4 v2 1T dec 55 MB/s user under load (H2b ~99 MB/s claim not reproduced) | my 1T dec; H2b 4T 70.5 MB/s user | b2feaf3 fixes to "FQZ4 v1 decode-only; v2 ~99 MB/s"; ~99 MB/s not reproduced under load |
| D12 | M | SPEC §3 "Corpus (gitignored, hard budget < 5 GB on disk)" | < 5 GB | `du -sh ~/ontzip` = 6.0 GB (budget is 24 GB / keep ≤ 23 GB per CREW.md) | `du -sh` | **Not fixed on b2feaf3** |
| D13 | M | SPEC §2 "Final build (Wave 2F) 7,807,443 B"; §8 "blood test 129/129 … build 1,282,819 B"; PLATFORM §3 "4,152,835 B sha 26aa1b99" | historical Wave 1/2C/2F builds | Historical entries; final build is 10,143,027 B `0cbad2c8…`, 263/263, 34/34 | fresh build | b2feaf3 adds final-build provenance and labels previous builds; some old sections remain unlabeled |
| D14 | M | BENCHMARKS Wave 2E "root 8 MiB tumor container is 102 B smaller" | 102 B smaller | 93,540,363 vs 93,539,649 = **+714 B larger** | arithmetic | H2b fixes to +714 B |
| D15 | M | BENCHMARKS/SPEC/USAGE/ARCHITECTURE/EXPERIMENTS: table FASTQ 84,034,202 B / core 84,033,974 B | 84,034,202 / 84,033,974 B | 84,034,209 / 84,033,981 B (+7 B); round-trip passes | `table-enc` | Not fixed (7 B drift; negligible) |
| D16 | M | `docs/benchmarks/wave4_competitors.md` | HG002 "verbatim fallback 480,002,959 B"; BAMZ v2/VCF1/BEDZ v1 headline numbers; 3 documented FAILs | HG002 actual 449,754,503/447,939,273 B; VCF3 21,033,368 B; BEDZ v2 10,745,826 B; the 3 FAILs are stale docs claims (bam demo 38,859,980 vs 39,582,837; FQZ4 64M 82,311,743 vs 85,626,905; FQZ6 zymo 15,344,484 vs 15,344,513) | H2b note; my measurements | b2feaf3 adds historical snapshot note |
| D17 | M | `experiments/bench-wave4/claims/baselines.json` `ontz-vcf-t4` expected 28,733,704 ±2000 | VCF1 28,733,704 B | On `2112a80`/`b2feaf3`, `enc --codec vcf` emits VCF3 21,033,368 B; the recorded PASS (28,733,103 B) was produced with the stale main `build/ontzip` (VCF1), not the final build | main binary VCF1 28,733,103; fresh binary VCF3 21,033,368 | Not fixed on b2feaf3; manifest needs update or historical note |
| D18 | M | `docs/benchmarks/leaderboard.md` | Generated 2026-12-27 Blood v0.0.23; FQZ4 cm 82,311,743; VCF1 28,733,704; BAMZ v3 38,859,980 | Historical snapshot; not final-build numbers | file header/date | b2feaf3 adds historical note to baseline_verification/specialized_baselines/wave4_competitors; leaderboard itself not regenerated |
| D19 | M | README "Wave 3 conformance 97 entries / 48 experiments / 15 corpora all PASS … red team 1059 ok … fuzzers 21,885 … (not rerun for Wave 2E/2F/2G1/2G2/2G3/4A/4B/4C)" | stale on `2112a80` | Conformance/red-team/fuzz not rerun on final build in this audit; H2a is rerunning; `tools/conformance.py --wave2` harness fails on `2112a80` | README lines 337–343; conformance run | H2a pending |
| D20 | L | README/PLATFORM: `get-read` POD5 returns ONTR record | "returns ONTR record for UUID" | 54 B ONTR header has all-zero read_id UUID; signal payload matches pod5 | `get-read` + `xxd` + payload SHA | Not documented; recommend documenting or patching UUID |
| D21 | L | README/SPEC: CRAM naming | "native CRAM v3.1 (v2 codec)" vs "native CRAM v2" | Same codec (ID 11, format 9, CRAM v3.1 stream, v2 codec) | codecs/registry | H2b renames to CRAM v2; keep consistent |
| D22 | L | b2feaf3 SPEC §6 table: BAM v1 demo "-26.6% vs CRAM v3.1 L9" | -26.6% | (53,724,957 − 39,582,837) / 53,724,957 = 26.32% → -26.3% | arithmetic | b2feaf3 new table has -26.6%; fix to -26.3% |
| D23 | L | b2feaf3 USAGE `--signal-mode` table: "56,206,151 B at 32 MiB" | 56,206,151 B | 56,143,543 B (SCM3 32M) | my 32M run | b2feaf3 left 32M stale |
| D24 | L | `docs/benchmarks/specialized_baselines.md` line 70 "ONTZ signal max 64M is 56,113,986 B" | 56,113,986 B | 56,092,001 B (SCM3) | my 64M run | b2feaf3 adds historical note; line still stale |
| D25 | L | `docs/benchmarks/wave2_baselines.md` table SAM 114,758,573 / 107,039,243 | stale | 117,063,668 / 109,755,205 | my table runs | b2feaf3 adds historical note; numbers still stale |

## 5. Top risks

1. **Stale headline numbers in current-facing docs (H).** On `2112a80`, a reader of README/SPEC/USAGE/BENCHMARKS saw FQZ4 v1 81,940,062 B, SCM1 56,113,986 B, SAM table 107,039,243 B, F5Z3 92,945,118 B, B5Z3 644,904,128 B, and `blood test` 257/257 — none are what `2112a80` produces. `b2feaf3` (H2b, docs-only) fixes many of these (FQZ4 v1 historical, F5Z3/B5Z3, 263/263, CRAM v2 naming, SCM1→SCM3 dispatch, BAMZ v4 +714 B, provenance table, historical notes), but the SAM table claim (D4), README "Honest targets" (D9), -0.76%/-1.47% (D8), USAGE 32M 56,206,151 (D23), SPEC §3 <5 GB (D12), SPEC -26.6% (D22), and ARCHITECTURE/RESULTS/EXPERIMENTS/leaderboard remain stale. This is the largest audit risk because it undermines trust in every other number.
2. **Main checkout `build/ontzip` is stale (H).** The documented final binary (10,143,027 B `0cbad2c8…`) is not in `~/ontzip/build/ontzip`; that path holds a 3,271,315 B `e61bf608…` binary from Dec 27 20:24. Any doc command run from the repo root without `blood build` uses the old binary (e.g. VCF1 28,733,103 B instead of VCF3 21,033,368 B; no `codecs`/`profiles`/`table` routing). `bench-wave4` verification results were produced with this stale binary (D17). Fix: rebuild `build/ontzip` on main after H2 lands, or document `blood build` as mandatory before running benchmarks.
3. **Conformance harness broken on `2112a80` (H).** `tools/conformance.py --wave2` fails to build the integrated-signal harness (`ScmC` service wiring) and integrated-fastq harness (native link). Until H2a's `tools/conformance.py` changes land, the documented "Wave 3 conformance 97 entries / 48 experiments / 15 corpora all PASS" cannot be reproduced on `2112a80`.
4. **Fresh-clone test failure (H).** `blood test` fails 3 pod5 tests without gitignored `corpora/chrom_acc_576.pod5`. The README quick start (`git clone … && blood build && make check && make test`) does not mention the corpora prerequisite. Fix: document it or make the 3 tests skip cleanly when corpora are absent.
5. **Parquet SAM table claim is materially wrong (H).** 107,039,243 B / -2.5% vs CRAM L9 is the old range-coded BAMZ result; current BAMZ v1 rANS gives 109,755,205 B (-0.06% vs CRAM L9), and no-ref gives 117,063,668 B (-10.0% vs Parquet L19, not -11.8%). This is still in README, SPEC, USAGE, BENCHMARKS, RESULTS, ARCHITECTURE, EXPERIMENTS on `b2feaf3`.
6. **Performance claims are not reproducible under load and sometimes mix builds/threads (M).** FQZ4 v2 "~99 MB/s" measured 55 MB/s user 1T (70.5 MB/s user 4T per H2b); FQZ9 speed paragraph mixes Wave 4C gm/zymo timings with Wave 2G3 16S timings; BAMZ v4 enc RSS 928.6 MB (H2b) vs documented 889 MB. Recommend stating build, threads, and load for every timing, or moving timings to a provenance table with load columns (H2b's provenance table is a good model).
7. **Real trade-offs that should stay visible (M).** FQZ9 v2 random access costs +1.455% size (78,225,912 vs 77,103,847 B); SF v3 384×3 costs ~48 min enc/dec 8T for -0.74% vs fast64 (not -0.76%); BAMZ v4 decode is 0.37 MB/s 4T vs BAMZ v1 222 MB/s 1T; Wave 4A binary grew +1,437,744 B (+16.5%) for legacy decode; 16S FQZ9 decode RSS 2.84 GB is only -9.3% vs the 3.13 GB baseline; ONTC create RSS rose 3.02→3.14 GB. These are documented in places but easy to lose among headline numbers.
8. **POD5 `get-read` returns a zeroed UUID in the ONTR header (L).** The signal payload is byte-exact, but a consumer parsing the returned ONTR record sees an all-zero read_id. Document it or patch the header UUID.
9. **Historical snapshots are not uniformly labeled (L).** `docs/benchmarks/leaderboard.md`, `wave2_baselines.md`, `specialized_baselines.md`, `baseline_verification.txt`, `wave4_competitors.md`, `docs/ARCHITECTURE.md`, `docs/RESULTS.md`, and parts of `docs/EXPERIMENTS.md`/`docs/SPEC.md`/`docs/PLATFORM.md` retain Wave 1/2 numbers. H2b labels some; the rest should carry a clear "historical" banner or be regenerated.

## 6. Recommended fixes

Priority order:

1. **Rebuild main `build/ontzip`** from `b2feaf3` (code identical to `2112a80`) and verify 10,143,027 B `0cbad2c8…`; add a note to README quick start that `blood build` is required before running benchmark commands. Re-run `experiments/bench-wave4` claims with the final binary and update `ontz-vcf-t4` expected value to VCF3 21,033,368 B (or mark the manifest historical).
2. **Fix the Parquet SAM table numbers everywhere** (README lines 40/250, SPEC §6/§8/W2-PQ1, USAGE lines 589–593, BENCHMARKS lines 783–794, RESULTS lines 256–257/280–281, ARCHITECTURE lines 1011–1012, EXPERIMENTS lines 1461–1466, wave2_baselines lines 389–398): `--ref` 109,755,205 B archive / 109,754,545 B core (-0.06% vs CRAM v3.1 L9 109,816,467 B); no-ref 117,063,668 B archive / 117,063,008 B core (-10.0% vs Parquet L19 130,076,336 B). Update the FASTQ table to 84,034,209 B archive / 84,033,981 B core (or state 7 B drift).
3. **Finish the FQZ4 v1 / SCM1 historical labeling** across README, SPEC, USAGE, BENCHMARKS, ARCHITECTURE, RESULTS, EXPERIMENTS, leaderboard: FQZ4 v1 81,940,062 B is decode-only/in-memory; current CLI FQZ4 v2 64M 85,626,905 B; FQZ9 77,103,847 B is current best. SCM1 56,113,986/56,206,151/56,071,340 is historical; current `--codec signal`/`--signal-mode max`/`scm` emits SCM3 56,092,001 B (64M) / 56,143,543 B (32M). Fix b2feaf3's remaining USAGE 32M line (56,206,151 → 56,143,543) and label the SPEC §6 signal table's SCM1 rows as historical.
4. **Fix F5Z3/B5Z3 numbers** in PLATFORM lines 866/874 (old values; final-build note at 888–889), ARCHITECTURE lines 320–321/1293/1304, EXPERIMENTS lines 2506–2508, leaderboard/conformance README: F5Z3 92,943,292 B; B5Z3 PAF 91,908,126 B; B5Z3 uhr 644,903,446 B (or label pre-2G4 SF historical). `b2feaf3` already fixes README/USAGE/BENCHMARKS provenance.
5. **Fix README "Honest targets" and "Speed trade-offs"**: gains -9.97% vs VBZ / -9.90% vs FLAC (SF v3 plasmid), -6.95% / -6.06% (SF ss_128 ONTR), -7.63% / -7.56% (SCM3 plasmid); best causal codec 6.09998 b/s (plasmid) / 6.4454 b/s (ONTR); FQZ9 speed paragraph should separate Wave 4C gm/zymo from Wave 2G3 16S or point to the provenance table; FQZ4 v2 decode speed should state threads/load (my 1T 55 MB/s user; H2b 4T 70.5 MB/s user).
6. **Fix arithmetic**: -0.76% → -0.74% (README/SPEC/BENCHMARKS); -1.47% → -1.49% (README/SPEC/BENCHMARKS); H2b SPEC table BAM v1 demo -26.6% → -26.3%; BENCHMARKS Wave 2E +714 B (H2b already fixes).
7. **Fix SPEC §3 budget** ("hard budget < 5 GB" → 24 GB budget / keep ≤ 23 GB, actual `du -sh` 6.0 GB) and label historical build/test sections (SPEC §2 Wave 2F, §8 129/129, PLATFORM §3 4,152,835 B) as historical.
8. **Document fresh-clone test prerequisite** (corpora) and make the 3 pod5 tests skip cleanly if corpora are absent; update README `make test` comment to 263/263 (H2b already does).
9. **Land H2a's conformance harness fix** and re-run `tools/conformance.py --wave2` on the final build; update README conformance/red-team/fuzz status with the final-build run.
10. **Document POD5 `get-read` header UUID behavior** (zeroed read_id; payload byte-exact) or patch the returned ONTR header to the requested UUID.
11. **Regenerate or banner `docs/benchmarks/leaderboard.md`** with the final build (Blood v0.0.25) and add historical banners to `wave2_baselines.md`, `specialized_baselines.md`, `baseline_verification.txt`, `wave4_competitors.md`, `ARCHITECTURE.md`, `RESULTS.md` where they still present old numbers as current.
12. **Re-check BAMZ v4 enc RSS** (H2b 928,579,584 B vs README 889 MB) and either update the documented RSS or explain the difference (build/allocator/load).

## 7. Limitations and not-rerun items

- **Timings:** measured under host load average ~35–40 with concurrent H2a/H2b/Wave 5B–5F jobs. Sizes/SHAs are deterministic; timings are pessimistic. Do not compare these wall/user times directly to isolated Wave 2G3/2G4/4C numbers.
- **Not rerun (too expensive or redundant with H2b provenance):** SF v3 384×3 plasmid 498,773,529 B (48 min enc/dec 8T); FQZ9 v2 gm 78,225,912 B + sidecar 106,084 B; FQZ5 gm 81,856,090 B; BAMZ v4 normal 42,465,081 B / demo 31,230,633 B; BAMZ v4 tumor decode; ONTC 16-member archive 1,774,225,934 B; `profiles --json`/`codecs --json`; `get-region` clean failure on FAST5/SLOW5/FQZ9; BEDZ v2 vs v1 percentages.
- **Completed during the audit (after the first draft):** SF fast64 plasmid 502,486,508 B (enc; decode pending), SF chrom_128 226,750,552 B with `--sf-lr 0.003` (enc; decode pending), PAF blow5-sf 91,908,126 B (enc+dec, SHA `10e12464…`), FQZ5 zymo decode SHA `4fb5bda6…`, FQZ9 gm verify 10/10 ok.
- **Completed during the audit (after the first draft):** SF fast64 plasmid 502,486,508 B (enc+dec+verify 93/93), SF chrom_128 226,750,552 B with `--sf-lr 0.003` (enc+dec+verify 75/75), PAF blow5-sf 91,908,126 B (enc+dec, SHA `10e12464…`), uhr blow5/B5Z2 655,761,223 B (enc+dec, SHA `bce9ba28…`), uhr blow5-sf/B5Z3 644,903,446 B (enc; decode pending), FQZ9 zymo 155,630,021 B (enc+dec, SHA `4fb5bda6…`), FQZ9 16S 287,299,511 B (enc; decode pending), FQZ5 16S 304,824,907 B (enc+dec, SHA `d8ea3349…`), FQZ5 zymo decode SHA `4fb5bda6…`, FQZ9 gm verify 10/10 ok.
- **Pending at report time (jobs still running):** FQZ9 16S decode, BAMZ v4 tumor decode. H2b's provenance table has the FQZ9 16S decode SHA (`d8ea3349…`); BAMZ v4 tumor decode is pending in H2b too. This report marks them PENDING rather than claiming them. (Final status is appended in §9 if the jobs completed before delivery.)
- **Conformance/red-team/fuzz:** not rerun on `2112a80` by this audit; H2a owns the final-build refresh. The `tools/conformance.py --wave2` harness build failure is recorded in §2/§4.
- **Scope:** no root edits, no commits, no changes to other `experiments/*` directories; scratch worktree `/tmp/audit-wt` and outputs `/tmp/audit-out` are removed after the report is written.

## 8. Evidence appendix (commands and key outputs)

All commands run from `/tmp/audit-wt` with `B=./build/ontzip`, `C=~/ontzip/corpora`, unless stated.

### 8.1 Build and gates

```
blood check                      # ok
blood lint                       # 0 findings
blood test                       # 263/263 (with corpora hardlinks); 3 pod5 tests fail without corpora
blood build -o build/ontzip      # 10,143,027 B sha256 0cbad2c8451dec32a0b24aaf1b1baa7daa7b72c86b462f60bb5174495915ceab
./build/ontzip selftest          # 34/34
make linux                       # 10,252,136 B sha256 616a7034b334130934943ccc740132dd01884974cc3a532c79e44c092baaaa7d
python tools/legacy_conformance.py  # 48/48 PASS (13 legacy, 35 current)
```

### 8.2 Signal

```
$B enc --codec signal --block-size 8M $C/signal_subset.ontr /tmp/audit-out/sig_signal___block_size_8M.ontz
  # 56,273,581 B, magic SEDG, 16 blocks
$B enc --codec signal --block-size 64M $C/signal_subset.ontr /tmp/audit-out/sig_signal___block_size_64M.ontz
  # 56,092,001 B, magic SCM3, 2 blocks
$B enc --codec signal --block-size 32M $C/signal_subset.ontr /tmp/audit-out/sigx_signal___block_size_32M.ontz
  # 56,143,543 B, magic SCM3
$B enc --codec signal-scm --block-size 64M ...      # 56,092,001 B (SCM3)
$B enc --codec signal-scm3 --block-size 64M ...     # 56,092,001 B
$B enc --codec signal-scm2 --block-size 64M ...     # 56,092,001 B
$B enc --codec signal --signal-mode scm --block-size 64M ...  # 56,092,001 B
$B enc --codec auto --block-size 8M ...             # 56,818,260 B
$B enc --codec signal-speed --block-size 8M ...     # 57,364,988 B
$B enc --codec signal-speed --block-size 2M ...     # 57,484,252 B
$B enc --codec signal-rice --block-size 8M ...      # 58,399,679 B
$B enc --codec signal-levels --block-size 8M ...    # 56,655,076 B
$B enc --codec signal-levels --block-size 64M ...   # 56,250,698 B
$B enc --codec signal-edge --block-size 8M ...      # 56,273,581 B
$B dec --threads 1 /tmp/audit-out/sig_signal___block_size_64M.ontz - | shasum -a 256
  # b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d; 1.13 s real / 0.44 s user; RSS 208,109,568 B
$B dec --threads 8 /tmp/audit-out/sig_signal-speed___block_size_2M.ontz - | shasum -a 256
  # b647f6ca…; 0.87 s real / 0.29 s user; RSS 34,930,688 B
$B enc --codec signal-sf --model .../model_ss_128.sfm --sf-lr 0.003 --threads 4 $C/signal_subset.ontr /tmp/audit-out/sf_ss128.ontz
  # 55,669,815 B, 3 blocks, model 57,030 B, lr_x 300; decode SHA b647f6ca…; RSS 369,147,904 / 214,597,632 B
```

POD5:

```
$B enc --codec pod5 --block-size 8M $C/wave2/plasmid_556.pod5 ...   # 511,722,541 B; dec SHA 342d303b…
$B enc --codec pod5 --block-size 64M $C/wave2/plasmid_556.pod5 ...  # 514,518,926 B; dec SHA 342d303b…
$B enc --codec pod5 --block-size 8M $C/chrom_acc_576.pod5 ...       # 230,175,242 B; dec SHA 98e2130d…
$B enc --codec pod5 --block-size 64M $C/chrom_acc_576.pod5 ...      # 229,329,414 B; dec SHA 98e2130d…
$B enc --codec pod5 --block-size 8M $C/wave4/corpus/hg002_paw71238_10.pod5 ...   # 449,754,503 B; dec SHA cf1ea546…
$B enc --codec pod5 --block-size 64M $C/wave4/corpus/hg002_paw71238_10.pod5 ...  # 447,939,273 B; dec SHA cf1ea546…
$B dec --threads 1 /tmp/audit-out/pod5_plasmid_556_64M.ontz - | shasum -a 256
  # 342d303b…; 12.88 s real / 6.26 s user; RSS 718,880,768 B
```

### 8.3 FASTQ

```
gzip -dc $C/gm24631_271.fastq.gz | $B enc --codec fastq --block-size 8M --threads 4 - /tmp/audit-out/gm_fastq_8M.ontz
  # 87,700,166 B; dec SHA 417e1b94…
... --block-size 16M  # 87,984,658 B
... --block-size 32M  # 86,705,711 B
... --block-size 64M  # 85,626,905 B
... --block-size 128M # rc=2: block size out of range (1024..67108864): 128M
... --block-size 256M # rc=2
$B dec --threads 1 /tmp/audit-out/gm_fastq_8M.ontz - | shasum -a 256   # 417e1b94…; 0.90 s user; RSS 23,085,056 B
$B dec --threads 1 /tmp/audit-out/gm_fastq_64M.ontz - | shasum -a 256  # 417e1b94…; 4.48 s user; RSS 177,078,272 B
gzip -dc $C/wave2/zymo_gut_200k.fastq.gz | $B enc --codec fastq-cons --threads 4 - /tmp/audit-out/fqz5_zymo.ontz
  # 168,120,059 B; enc 386.85 s real / 202.85 s user; RSS 1,036,861,440 B
gzip -dc $C/gm24631_271.fastq.gz | $B enc --codec fastq-nn --threads 4 - /tmp/audit-out/fqz9_gm_v1.ontz
  # 77,103,847 B; enc 296.07 s real / 463.31 s user; RSS 653,492,224 B
$B dec --threads 4 /tmp/audit-out/fqz9_gm_v1.ontz - | shasum -a 256
  # 417e1b94…; 348.11 s real / 491.78 s user; RSS 699,760,640 B
samtools fastq -T '*' $C/wave2/demo_tumor.bam | $B enc --codec fastq --ref $C/wave2/chr20.fna --threads 4 - /tmp/audit-out/ref_fastq.ontz
  # 117,395,892 B; enc 40.12 s real / 19.15 s user; RSS 389,300,224 B
$B dec --ref $C/wave2/chr20.fna --threads 4 /tmp/audit-out/ref_fastq.ontz - | shasum -a 256
  # 516dd4e9… = raw SHA; 7.63 s real / 2.00 s user; RSS 243,646,464 B
```

Rejections:

```
printf '@notuuid\nACGT\n+\nIIII\n' | $B enc --codec fastq-nn - out   # rc=1 CodecError.Invalid { reason: fastq-nn header }
$B enc --codec fastq-nn $C/gm24631_271.fastq.gz out                  # rc=2 gzip input with fastq-nn is not supported
printf '@69f0e4dc-...\nACGT\n+\nIIII\n' | $B enc --codec fastq-nn --model /nonexistent.bin - out  # rc=1 I/O error
$B enc --codec fastq --block-size 128M ...                           # rc=2 block size out of range
```

### 8.4 BAM / CRAM

```
$B enc --codec bam --ref $C/wave2/chr20.fna --threads 4 $C/wave2/demo_tumor.bam /tmp/audit-out/bam_tumor_v1.ontz
  # 109,754,801 B; enc 5.17 s real / 10.67 s user; RSS 789,643,264 B
$B enc --codec bam --ref $C/wave2/chr20.fna --threads 4 $C/wave2/demo_normal.bam /tmp/audit-out/bam_normal_v1.ontz
  # 48,523,856 B
$B enc --codec bam --ref $C/wave2/demo.fasta --threads 4 $C/wave2/demo.bam /tmp/audit-out/bam_demo_v1.ontz
  # 39,582,837 B
$B dec --ref $C/wave2/chr20.fna --threads 4 /tmp/audit-out/bam_tumor_v1.ontz - | shasum -a 256
  # a1258890…; 1.03 s real / 1.97 s user; RSS 825,376,768 B
$B dec --ref $C/wave2/chr20.fna --threads 1 /tmp/audit-out/bam_tumor_v1.ontz - | shasum -a 256
  # a1258890…; 4.62 s real / 1.89 s user; RSS 313,344,000 B
$B dec /tmp/audit-out/bam_tumor_v1.ontz -   # without --ref: CodecError.Invalid { reason: bam ref map }
$B enc --codec cram --ref $C/wave2/chr20.fna $C/wave2/demo_tumor.bam /tmp/audit-out/cram_tumor.ontz
  # 109,229,271 B; dec SAM SHA dc516cf2…
$B enc --codec cram --ref $C/wave2/chr20.fna $C/wave2/demo_normal.bam /tmp/audit-out/cram_normal.ontz
  # 47,818,130 B; dec SAM SHA fb520c2a…
$B enc --codec cram --ref $C/wave2/demo.fasta $C/wave2/demo.bam /tmp/audit-out/cram_demo.ontz
  # 39,451,705 B; dec SAM SHA 7261aa72…
```

### 8.5 VCF / BED

```
$B enc --codec vcf --threads 4 $C/wave2/giab_hg001_happy.vcf.gz /tmp/audit-out/vcf_giab_32m.ontz
  # 21,033,368 B (payload 21,031,080 B, 35 blocks); dec SHA de5edef1…
$B enc --codec vcf --block-size 64M --threads 4 $C/wave2/giab_hg001_happy.vcf.gz /tmp/audit-out/vcf_giab_64m.ontz
  # 20,900,523 B (payload 20,899,323 B, 18 blocks); dec SHA de5edef1…
$B enc --codec vcf --threads 4 $C/wave4/corpus/hg002_sv_tier1_v0.6.vcf.gz /tmp/audit-out/vcf_tier1.ontz
  # 10,472,603 B (payload 10,472,235 B, 5 blocks); dec SHA acb72e39…
$B enc --codec vcf --threads 4 $C/wave4/corpus/hg002_sup_wf_sv.vcf.gz /tmp/audit-out/vcf_sup.ontz
  # 20,641,831 B (payload 20,640,695 B, 17 blocks); dec SHA 787c06c9…
$B enc --codec bed --threads 4 $C/wave4/bed/giab_hg001_happy.bed /tmp/audit-out/bed_giab.ontz
  # 10,745,826 B; dec SHA 8ec49d7a…
$B enc --codec bed --threads 4 $C/wave4/corpus/chrom_acc_pba15156_pileup_A0.bed.gz /tmp/audit-out/bed_pileup.ontz
  # 7,134,583 B; dec SHA acff2922…
$B enc --codec bed --threads 4 $C/wave4/bed/human_GRCh38_trf.bed /tmp/audit-out/bed_trf.ontz
  # 963,147 B
$B enc --codec bed --threads 4 $C/wave4/corpus/hg001_calls.bed /tmp/audit-out/bed_calls.ontz
  # 1,045 B
$B enc --codec bed --threads 4 $C/wave4/corpus/hg002_benchmark_v4.2.1.bed /tmp/audit-out/bed_v421.ontz
  # 1,214,531 B
$B enc --codec bed --threads 4 $C/wave4/corpus/hg002_sv_tier1_v0.6.bed /tmp/audit-out/bed_sv.ontz
  # 119,608 B
$B enc --codec bed --threads 4 $C/wave4/corpus/hg002_benchmark_v4.1_draft.bed.gz /tmp/audit-out/bed_draft.ontz
  # 1,214,018 B
$B enc --codec bed --block-size 64M --threads 4 $C/wave4/bed/giab_hg001_happy.bed ...  # 10,736,262 B
$B enc --codec bed --block-size 64M --threads 4 $C/wave4/corpus/chrom_acc_pba15156_pileup_A0.bed.gz ...  # 7,104,331 B
```

### 8.6 FAST5 / SLOW5 / BLOW5

```
$B enc --codec fast5 $C/wave4/fast5/ssm1.fast5 /tmp/audit-out/fast5_ssm1.ontz          # 55,685 B
$B enc --codec fast5 $C/wave4/fast5/PAF27096_pass_d9de0dac_0.fast5 /tmp/audit-out/fast5_paf.ontz
  # 93,610,396 B; enc 130.27 s real / 70.41 s user; RSS 484,769,792 B
$B enc --codec fast5-sf --model ~/ontzip/models/model_paf_fast5_fast64.sfm $C/wave4/fast5/PAF27096_pass_d9de0dac_0.fast5 /tmp/audit-out/fast5_paf_sf.ontz
  # 92,943,292 B; enc 211.88 s real / 199.94 s user; RSS 521,240,576 B
$B enc --codec slow5 $C/wave4/slow5/test1.slow5 /tmp/audit-out/slow5_test1.ontz        # 4,048,238 B
$B enc --codec blow5 $C/wave4/slow5/paf_zstd_svb.blow5 /tmp/audit-out/blow5_paf.ontz
  # 92,604,020 B; enc 106.36 s real / 59.14 s user; RSS 436,207,616 B
```

### 8.7 Parquet table

```
gzip -dc $C/gm24631_271.fastq.gz > /tmp/audit-out/gm.fastq
~/.local/ontzip-venv/bin/python experiments/vcf-parquet/scripts/fq_to_parquet.py write /tmp/audit-out/gm.fastq /tmp/audit-out/gm_table.parquet --compression zstd --level 3
~/.local/ontzip-venv/bin/python tools/parquet_ontz.py table-enc /tmp/audit-out/gm_table.parquet /tmp/audit-out/gm_table.pqtz --mode fastq --ontzip ./build/ontzip
  # archive_bytes 84,034,209; core_bytes 84,033,981; table-dec + verify: table_equal true, canonical hash c0f9d7b8…
~/.local/ontzip-venv/bin/python experiments/vcf-parquet/scripts/bam_to_parquet.py write $C/wave2/demo_tumor.bam /tmp/audit-out/tumor_table.parquet --compression zstd --level 3
~/.local/ontzip-venv/bin/python tools/parquet_ontz.py table-enc /tmp/audit-out/tumor_table.parquet /tmp/audit-out/tumor_table.pqtz --mode sam --ref $C/wave2/chr20.fna --ontzip ./build/ontzip --threads 4
  # archive_bytes 109,755,205; core_bytes 109,754,545; table-dec + verify: table_equal true, canonical hash 1e40f295…
~/.local/ontzip-venv/bin/python tools/parquet_ontz.py table-enc /tmp/audit-out/tumor_table.parquet /tmp/audit-out/tumor_table_noref.pqtz --mode sam --ontzip ./build/ontzip --threads 4
  # archive_bytes 117,063,668; core_bytes 117,063,008
$B table enc --mode auto $C/wave2/happy_200k.pqt0 /tmp/audit-out/happy_auto.ontz   # 2,679,418 B; dec SHA e4960af6…
$B enc --codec auto $C/wave2/happy_200k.pqt0 /tmp/audit-out/happy_auto2.ontz       # 2,679,418 B; dec SHA e4960af6…
$B enc --codec delta $C/wave2/happy_200k.pqt0 /tmp/audit-out/happy_delta.ontz      # 46,309,263 B; 0.05 s; RSS 54,984,704 B
```

### 8.8 Platform

```
$B pod5-to-ontr --stride 4 $C/chrom_acc_576.pod5 /tmp/audit-out/chrom_stride4.ontr  # SHA b647f6ca…
$B bam2sam $C/wave2/demo.bam - | shasum -a 256                                       # 7261aa72…
$B bam2sam /tmp/audit-out/cram_tumor.ontz - --ref $C/wave2/chr20.fna | shasum -a 256 # dc516cf2…
$B info --json --deep /tmp/audit-out/sig_signal___block_size_8M.ontz                 # 16 blocks, SEDG, raw 138,208,120 B
$B info --deep /tmp/audit-out/sf_ss128.ontz                                          # exit 2
$B verify /tmp/audit-out/sig_signal___block_size_8M.ontz                             # 16/16 ok
$B index build /tmp/audit-out/sig_signal___block_size_8M.ontz /tmp/audit-out/sig8.oidx --json
  # sidecar_bytes 7,126; 242 records; 16 blocks
$B get-record /tmp/audit-out/pod5_chrom_acc_576_8M.ontz 0 /tmp/audit-out/gr_auto.bin
  # with pod5_chrom_acc_576_8M.ontz.oidx present: bytes=251400 decode_ms=33
$B get-read /tmp/audit-out/pod5_chrom_acc_576_8M.ontz 69f0e4dc-2482-4b97-ae11-daabdd7ce246 /tmp/audit-out/gr_pod5.bin --index /tmp/audit-out/pod5_chrom.oidx
  # bytes=251400; header 54 B all-zero UUID; payload SHA 34e1d136… = pod5 signal bytes
$B recover /tmp/audit-out/sig_trunc.ontz - | shasum -a 256                           # b647f6ca…; 16/16 recovered
$B recover --rebuild /tmp/audit-out/sig_signal___block_size_8M.ontz ...              # 16/16; rebuilt=true
$B bench-random /tmp/audit-out/sig_signal___block_size_8M.ontz --samples 8 ...       # 0 block/range errors
$B bench-recovery /tmp/audit-out/sig_signal___block_size_8M.ontz ...                 # 10/10 verified=true; truncate_footer/corrupt_payload rebuilt_ok=true
$B index build /tmp/audit-out/bam_demo_v1.ontz /tmp/audit-out/bam_demo.oidx --ref $C/wave2/demo.fasta
$B get-region /tmp/audit-out/bam_demo_v1.ontz chr20 100000 110000 ... --ref $C/wave2/demo.fasta --index /tmp/audit-out/bam_demo.oidx
  # records=206 bytes=8903863 decode_ms=790
$B corpus create ... 4-member manifest ...                                           # 4,236,857 B; info/verify/extract/selftest OK
$B corpus range ...                                                                  # unsupported: range extraction not supported for ONTZ members
```

### 8.9 Main checkout stale binary

```
$ ls -l ~/ontzip/build/ontzip
  # -rwxr-xr-x 1 Timothy staff 3271315 Dec 27 20:24 ~/ontzip/build/ontzip
$ shasum -a 256 ~/ontzip/build/ontzip
  # e61bf6089e748ae6a92ab0f089e9b2e8fd1f5efa332f4e426919b4890813a1ca
$ ~/ontzip/build/ontzip selftest | tail -1
  # selftest: 10/10 passed
$ ~/ontzip/build/ontzip codecs
  # ontzip: unknown command: codecs
$ gzip -dc corpora/wave2/giab_hg001_happy.vcf.gz | ~/ontzip/build/ontzip enc --codec vcf --threads 4 - - | wc -c
  # 28733103  (VCF1; fresh 2112a80 build gives 21033368 VCF3)
```

## 9. Final status (appended before delivery)

- **Main advanced during the audit:** `main` moved from `2112a80` to `b2feaf3` ("Wave 2H2b: final benchmarks and docs reconciliation on 2112a80", docs-only: 14 files, no `src/` changes). Code is identical to `2112a80`; all codec measurements in this report apply to both. Documentation findings were re-checked on `b2feaf3`: H2b fixed FQZ4 v1 historical labeling, F5Z3/B5Z3 in README/USAGE/BENCHMARKS provenance/PLATFORM note, `blood test` 263/263, CRAM v2 naming, SCM1→SCM3 dispatch in README/SPEC/USAGE/BENCHMARKS, BAMZ v4 +714 B, and added historical notes to wave4_competitors/specialized_baselines/baseline_verification. Remaining stale on `b2feaf3`: SAM table 107,039,243/114,758,573 (README/SPEC/USAGE/BENCHMARKS/EXPERIMENTS/ARCHITECTURE/RESULTS), README -0.76%/-1.47%, README "Honest targets" -6.3..-7.6%/6.4918, README FQZ9 speed mixing, USAGE 32M 56,206,151, SPEC §3 <5 GB, SPEC -26.6%, ARCHITECTURE/RESULTS old numbers, PLATFORM lines 866/874 old F5Z3/B5Z3 (with final-build note), BENCHMARKS/SPEC old SCM1 rows (historical tables), EXPERIMENTS SAM table.
- **Completed during the audit:** SF fast64 502,486,508 B (enc+dec+verify 93/93), SF chrom_128 226,750,552 B with `--sf-lr 0.003` (enc+dec+verify 75/75), PAF blow5-sf 91,908,126 B (enc+dec SHA `10e12464…`), uhr blow5 655,761,223 B (enc+dec SHA `bce9ba28…`), uhr blow5-sf 644,903,446 B (enc+dec SHA `bce9ba28…`), FQZ9 zymo 155,630,021 B (enc+dec SHA `4fb5bda6…`), FQZ9 16S 287,299,511 B (enc; decode stopped at delivery), FQZ5 16S 304,824,907 B (enc+dec SHA `d8ea3349…`), FQZ5 zymo 168,120,059 B (enc+dec SHA `4fb5bda6…`), FQZ9 gm 77,103,847 B (enc+dec+verify 10/10), FQZR 117,395,892 B (enc+dec SHA `516dd4e9…`), BAMZ v4 tumor 93,540,363 B (enc; decode stopped at delivery), table FASTQ 84,034,209 B / SAM 109,755,205 B (`--ref`) / 117,063,668 B (no-ref) with `table_equal: true`.
- **Stopped at delivery (PENDING):** FQZ9 16S decode (H2b decode SHA `d8ea3349…`), BAMZ v4 tumor decode (pending in H2b too). Both sizes and all other SHAs are verified.
- **Scratch cleanup:** `/tmp/audit-wt` worktree removed (`git worktree remove /tmp/audit-wt --force`), `/tmp/audit-out` removed; `du -sh ~/ontzip` = 6.0 GB; main tree changes limited to untracked `experiments/audit-wave5/REPORT.md`.
