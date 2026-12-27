# Docs thread report

Thread: "Docs: README, architecture, experiment ledger". Final update 2026-12-26 14:30 UTC.

## Outcome

Final documentation set is updated with the **final locked numbers** (maintainer's 13:12 UTC
directive) and verified against the final build. All seven docs were updated: **README.md,
docs/SPEC.md, docs/BENCHMARKS.md, docs/EXPERIMENTS.md, docs/ARCHITECTURE.md, docs/USAGE.md, and
docs/CROSSCOMPILE.md** (SPEC.md and CROSSCOMPILE.md were edited per the maintainer's explicit
authorization).

Final build locked in every doc: `build/ontzip` **1,282,819 B**, sha256
`2da1d505bc006dcbe5e7669f80d769e5b6cc1302d4f3e754f3fe65c4da779e43` (mtime Dec 26 12:11);
`build/ontzip-linux` **1,692,240 B** static x86-64 ELF stripped, sha256
`f71b453ca4b67ce3ec136de573d8f4ad124f827cf93963fc34c6dec8f4ff6731` (BLOOD_CPU=x86-64-v3,
mtime Dec 26 13:12). Root gates re-run on this tree: `blood check` ok, `blood lint` 0 findings,
`blood test` **129/129** passed, `selftest` **9/9** passed. Workspace 516 MB + tools 9.2 MB =
~525 MB (< 600 MB). Docs lock timestamp: **2026-12-26 14:30 UTC**.

New in this sync:
- **FQZ4 (cm) hardening** — 4 HIGH trap classes fixed in `src/fastq/cm_codec.blood` +
  `src/fastq/cm_smix.blood`: (a) `decode_fast` bounds-checks `hdr_len`/`seq_len`/`qual_len`
  before `read_u32_le`; (b) `SMix.new` caps capacity and `decode_fast` validates
  `total <= raw_len` and `n <= raw_len/4 + 1` before allocating; (c) `read_varint` bounds-checks
  `pos < src.len()`; (d) `read_varint` guards `shift >= 64`. Malformed input fails
  `CodecError.Invalid { reason: "fastq cm" }`; 6 regression tests in
  `tests/fastq_cm_tests.blood`; repros `fq4_trunc30`/`fq4_oom_total`/`fq4_oom_n`/`fq4_varint2`
  exit 1. Bytes unchanged: 81,940,062 B integrated / 81,940,054 B experiment; 64M CLI
  82,311,743 B; conformance `fq-cm` + `integrated-fastq` PASS 12/12; corpus round-trip SHA-256
  `417e1b94…`; FQZ4 payload fuzz 1,455/1,455 clean_fail, 0 traps; `attack_fq_cm` 7 clean; quick
  container mutation fuzz 1,470 cases (1,176 clean_fail, 294 timeout at 5 s cap, 0 traps).
- **Auto ONTR fallback** — `--codec auto` validates an ONTR magic/version prefix as a complete
  ONTR stream; a generic file that merely starts with `ONTR\x01\x00\x00\x00` falls back to
  generic DELTA/STORE (`auto_fake_ontr.bin` 48 -> 142 B delta=1, byte-exact round-trip).
  Explicit `--codec signal` still rejects malformed ONTR; regression test in
  `tests/container_tests.blood`.
- **Final red-team status** — all previously reported traps fixed and verified on the final
  build: 3 signal codecs (SFSH rANS freq table, SLVL freq sum + metadata, SDW1 bounds) + 4 FQZ4
  trap classes + auto ONTR fallback. Case suite 627 checks: 410 ok, 181 clean_fail, 36
  accepted_invalid, 0 traps, 0 wrong_roundtrip; payload fuzz all signal codecs (SEDG/edge, SCM1,
  SFSH rANS, SFSH rice, SLVL, SDW1, SFST rice, SKAL) 0 traps; FQZ1/FQZ3 0 traps; FQZ4 0 traps;
  container fuzz quick 1,470 cases 0 traps; 36 accepted_invalid documented (4 signal ONTR edge,
  10 FASTQ non-template/qual edge, 22 container info/raw_len edge). All "re-fuzz running" /
  "02:49 build" wording removed.

### Files written (all in `~/ontzip`, uncommitted working tree)

| File | Lines | What it contains |
|---|---:|---|
| `README.md` | 456 | Final status (2026-12-26 14:30 UTC), build/make linux hashes (1,282,819 B / 2da1d505…; 1,692,240 B / f71b453c…), 129/129, workspace 516 MB + tools 9.2 MB = ~525 MB (< 600 MB), FQZ4 hardening + auto ONTR fallback, honest targets-vs-reality with FQZ4 (81,940,062 B = 5.3289 b/base = 17.11% below zstd -19 = 3.7% below SPRING) and FLAC -8 comparison, quick start, corpus, baselines + specialized baselines tables, final results table (FQZ4/FQZ3/FQZ1 + all signal codecs), perf-patch streaming numbers, architecture mermaid, verification + final red-team status (627 checks, 1,455/1,455 FQZ4, 1,470 container fuzz, 36 accepted_invalid), cross-compile, layout, docs index |
| `docs/BENCHMARKS.md` | 399 | Final signal leaderboard (SCM1/SEDG/SLVL/SFSH/SDW1/SFST/SKAL + experiments + FLAC -8/VBZ), final FASTQ leaderboard (fq-cm/FQZ4/FQZ3/FQZ2/FQZ1/fq-dict + SPRING), specialized baselines section (FLAC -8 59,259,707 B; zstd -19/-22 raw int16; BGZF; gzip -9; SPRING 85,078,528 B; CoLoRd 90,024,198/90,024,196 B; BGZF FASTQ 101,482,702 B), FQZ4/FQZ3 breakdowns and dispatch, FQZ4 hardening note (bytes unchanged, `fastq cm` error, 1,455/1,455 fuzz), perf-patch streaming decode numbers, Phase 2/3 targets and floor analysis, commands, notes with final red-team status + 129/129 |
| `docs/EXPERIMENTS.md` | 1061 | Full final ledger: baselines + §1.3 specialized baselines, corpus stats, predictor sweeps, floor analyses, all track results (S4–S11, F1–F5, spine, perf, red team, conformance, bench, verification, cross-compile, POD5), F4 rewritten for FQZ4 integration (design, what won/lost, 16M/32M/64M, <80 MB not reached, hardening bullet), F5 labeled FQZ3 fallback, §5.1 spine adds FQZ4 hardening + auto ONTR fallback bullets, §5.3 red team rewritten to final status (3 signal codecs + 4 FQZ4 + auto fallback; case suite 627 checks; payload fuzz all codecs 0 traps; container fuzz quick 1,470 cases; 36 accepted_invalid), §5.6 verification adds `fastq_cm_tests`, perf patch, rejected ideas, report index, reproducibility, final verdict with hardening/red-team bullet |
| `docs/ARCHITECTURE.md` | 644 | Final container format, codec registry + dispatch (FQZ1 < 16 MiB; FQZ4 ≥ 16 MiB template-header inputs; FQZ3 fallback; FQZ2 decode-only), §5.2 FQZ4 (cm) design/results + hardening bullet, FQZ3 relabeled fallback/decode, FQZ2 renumbered §5.4, FASTQ summary §5.5 + floor §5.6, signal codecs + FLAC -8 row, §6 pipeline adds auto ONTR fallback bullet, perf patch, memory matrix with perf-patch RSS, §8 error handling + final red-team status, §9 status table (auto fallback, FQZ4 hardened + 6 tests, red-team final), open items (item 7 = final verified status) |
| `docs/USAGE.md` | 422 | Final CLI reference: status (1,282,819 B / 2da1d505…; make linux 1,692,240 B / f71b453c…; FQZ4 hardening + auto fallback + 129/129), synopsis, options with final numbers + auto ONTR fallback note, exit codes + `CodecError.Invalid { reason: "fastq cm" }`, info examples, verified signal/FASTQ examples (FQZ4 16M/32M/64M numbers; FQZ3 fallback), Linux pipelines, static Linux binary (1,692,240 B, f71b453c…), troubleshooting (perf-patch RSS/throughput numbers; `fastq cm` row; auto fallback row) |
| `docs/SPEC.md` | 452 | Final SPEC: mission + honest outcome with FQZ4/FLAC -8/SPRING, hardware, corpus + ONTR 54 B metadata correction + workspace 516 MB + tools 9.2 MB = ~525 MB (< 600 MB; corpus budget 5 GB), complete baselines + specialized baselines subsection, final signal/FASTQ results tables (FQZ4/FQZ3/FQZ1/SPRING), Phase 2/3 verdict, architecture/container/CLI (FQZ4 magic, bench aliases, FQZ4 hardening, auto fallback), final experiment ledger (F4 integrated, F5 fallback, C0/X0/R0/B0/K0/Q0 updated), verification gates (129/129, rank 2 integrated-fastq 81,940,062 B, FQZ4 hardening + auto fallback + red-team final status), corrections 10–15 (FQZ4, specialized baselines, perf patch, trap fixes, final hashes, FQZ4 hardening + auto fallback) |
| `docs/CROSSCOMPILE.md` | 256 | Final tree note: `make linux` → `build/ontzip-linux` 1,692,240 B, sha256 `f71b453ca4b67ce3ec136de573d8f4ad124f827cf93963fc34c6dec8f4ff6731` (BLOOD_CPU=x86-64-v3; includes FQZ4 (cm) hardening, auto ONTR fallback, perf patch, red-team trap fixes), static stripped ELF, no INTERP/NEEDED; earlier 2026-12-25 rows kept as history; runtime on x86-64 Linux still unverified locally |
| `docs/reports/docs.md` | — | This report |

No commits, no PR, no `.github/workflows`, no Dockerfiles. Root `src/`, `package.blood`, and
`experiments/<name>/` untouched.

### Final numbers locked in the docs

**Signal** (`corpora/signal_subset.ontr`, 138,208,120 B file / 69,097,518 samples):

| Codec / mode | Bytes | bits/sample | vs VBZ | vs FLAC -8 | Enc MB/s | Dec MB/s | RSS |
|---|---:|---:|---:|---:|---:|---:|---:|
| SCM1 single-block (conformance) | 56,071,340 (payload 56,071,332) | 6.4918 | −6.28% | −5.38% | 64.5–65.3 | 56.0–65.7 | 418–533 MB |
| SCM1 64M (2 blocks) | 56,113,986 | 6.4968 | −6.21% | −5.3% | 60.6 / 108.9 | 51.1 / 111.6 | 737.7 MB |
| SCM1 32M (4 blocks) | 56,206,151 | 6.5075 | −6.06% | — | 60.4 / 175.3 | 51.8 / 199.0 | 810.4 MB |
| SEDG 8M (`--codec signal` default) | 56,273,581 | 6.5152 | −5.95% | −5.04% | 86.0 / 289.7 | 90.1 / 258.4 | 685.2 MB bench; 51.9/58.6 MB streaming 4T |
| SEDG single-block experiment | 56,221,896 | 6.5093 | −5.95% | — | 92.8 | 100.0 | 410.7 MB |
| SLVL levels single-block | 56,229,696 | 6.5102 | −6.02% | — | 84.2 | 72.6 | 499.4 MB |
| SLVL levels 64M | 56,250,698 | 6.5120 | −5.98% | — | 63.7 / 141.3 | 69.3 / 137.5 | 770.2 MB |
| SLVL levels 8M | 56,655,076 | 6.5591 | −5.31% | — | 61.5 / 252.3 | 70.9 / 198.0 | 707.2 MB |
| SDW1 dwell (`--codec auto` default) | 56,818,260 | 6.5783 | −5.04% | −4.1% | 154.6 / 382.0 | 363.6 / 1002.7 bench; ~642 MB/s 1T locked streaming | 666.4 MB bench; 59.6 MB conformance |
| SFST rice (`--codec signal-rice`) | 58,399,679 | 6.7614 | −2.39% | −1.45% | 114.6 / 499.8 | 179.1 / 826.4 | 689.9 MB |
| SFSH rANS (`--codec signal-speed`) | 57,364,988 | 6.6420 | −4.12% | −3.2% | 170.2 / 530.8 | 495.1 / 876.1 bench; 602.4 / 2103.6 report; 704 MB/s 1T / 2.64–2.92 GB/s 8T streaming (2 MiB) | 674.4 MB bench; 33.5 MB 1T / 52.6–61.1 MB 8T streaming |
| SFSH Rice (`--codec signal-speed-rice`) | 58,911,689 | 6.8207 | −1.54% | — | 379.1 / 1288.0 | 475.4 / 1641.0 bench; 704.0 / 2383.9 report | 676.2 MB |
| Signal D rANS / Rice experiments | 56,854,889 / 58,415,428 | 6.5826 / 6.7632 | −4.97% / −2.37% | — | 140.7 / 155.2 | 161.1 / 279.3 | 538.6 / 461.7 MB |
| FLAC 1.5.0 `-8` (specialized baseline) | 59,259,707 | 6.8610 | −0.95% | — | 31.4 | 185.4 | 2.7 MiB |
| POD5 VBZ baseline | 59,830,803 | 6.927 | — | — | 1,023.2 | 1,119.5 | 511.3 MiB |

**FASTQ** (`corpora/gm24631_271.fastq.gz`, 246,637,171 raw B / 123,012,560 bases):

| Codec / mode | Bytes | bits/base | vs zstd -19 | vs gzip -9 | vs SPRING | Enc MB/s | Dec MB/s | RSS |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| fq-cm (experiment binary) | 81,940,054 | 5.3289 | −17.11% | −26.47% | −3.7% | 4.0 | 3.3 | 1.29 GB |
| FQZ4 (cm) single-block (integrated-fastq) | 81,940,062 | 5.3289 | −17.11% | −26.47% | −3.7% | 3.5* (3.3–4.0) | 3.4* (3.3) | 1.44 GB |
| FQZ4 64M (4 blocks) | 82,311,743 | 5.3531 | −16.73% | −26.13% | −3.3% | 3.31 | 2.86 | — |
| FQZ4 32M (8 blocks) | 82,764,716 | 5.383 | −16.27% | −25.73% | — | 2.6 | 2.1 | — |
| FQZ4 16M (15 blocks) | 83,059,897 | 5.402 | −15.98% | −25.46% | — | 1.4 / 5.1 (4T) | 2.4 / 4.0 (4T) | 3.03 GiB bench |
| FQZ3 single-block (fallback) | 84,083,787 | 5.468 | −14.9% | −24.5% | −1.2% | 44.5* (48–56) | 52.4* | 1.29 GB |
| FQZ3 64M / 32M / 16M (old build) | 85,036,759 / 85,690,004 / 86,521,250 | 5.530 / 5.573 / 5.627 | −14.0% / −13.3% / −12.5% | −23.7% / −23.1% / −22.4% | — | 38.9/73.5; 37.3/73.0; 34.3/68.4 | 54.9/146.7; 60.2/144.3; 62.0/156.2 | 2385.0 / 1950.1 / 1688.5 MB |
| SPRING arm64 (specialized baseline) | 85,078,528 | 5.5330 | −13.93% | −23.65% | — | 3.3 | 4.2 | 591 MiB |
| fq-compete FQZ2 (decode-only) | 85,225,679 | 5.543 | −13.8% | −23.5% | — | 114–119 | 214–236 | 1.26 GB |
| FQZ1 8M default (30 blocks) | 87,700,166 | 5.703 | −11.3% | −21.3% | +3.1% | 158.1 / 500.9 bench; 424.1 / 785.4 clean harness | 362.0 / 657.3 bench; 308 / 578 locked streaming; 374.8 / 615.6 conformance | 1230.5 MB bench; 26.5–58.9 MB streaming |
| fq-columnar FQZ1 single-block | 86,179,820 | 5.605 | −12.8% | −22.7% | — | 156–168 | 373–389 | 800 MB |
| fq-dict prototype (not integrated) | 90,563,210 | 5.890 | −8.4% | −18.7% | — | 47.5* | 55.7* | 1.02 GB |

- Dispatch: FQZ1 < 16 MiB; FQZ4 (cm) ≥ 16 MiB (`OVL_THRESHOLD = 16_777_216`) on template-header
  inputs with FQZ3/columnar fallback; FQZ3 remains fallback/decode; FQZ2 decode-only.
- FQZ4 breakdown: headers 95,263 + sequence 25,872,482 (1.6826 b/base) + quality 55,972,279
  (3.6401 b/qual) + 30 B framing; integrated adds 8 B raw_len prefix. < 80 MB not reached (best
  81.94 MB, 1.94 MB above 80 MB; causal floor ~82.0–82.14 MB; FQZ4 is 198,215 B below FASTQ C's
  held-out 82.14 MB estimate). Hardening leaves bytes unchanged.
- Specialized baselines: FLAC -8 59,259,707 B (6.8610 b/s, 0.95% below VBZ); zstd 1.6.0 -19
  72,118,275 B; zstd --ultra -22 71,042,005 B; BGZF 84,730,503 B (signal) / 101,482,702 B
  (FASTQ); gzip -9 85,876,641 B (signal); zstd -3 81,450,369 B; SPRING 85,078,528 B (5.5330
  b/base, strongest FASTQ baseline); CoLoRd 1.2.1 -q org -p memory 90,024,198 B (4T) /
  90,024,196 B (8T) (5.8546 b/base); BAM/CRAM N/A (no corpus, no BAM support). All PASS SHA-256
  and independently re-verified (`handoffs/bench/specialized_baselines.md`,
  `handoffs/verification/specialized_results.json`).

**Perf patch (applied to `src/io.blood` + `src/checksum.blood`):** channel pipeline + raw-buffer
pool + inflight caps (initial 1M/2M = 8, 4M/8M = 3; max 1M = 10, 2M = 8, 4M/8M = 3) + pure-Blood
`xxh64_u2` (~24.5 GB/s vs `std.hash` ~13.6–14.4 GB/s). 8T 2 MiB devnull 2.92 GB/s at 52.6–61.1 MB
RSS, pipe 2.64 GB/s at 51.1–60.9 MB; 1 MiB devnull 2.95 GB/s at 56.8–64.1 MB, pipe 2.60 GB/s at
50.6–53.1 MB; 1T 2 MiB 704 MB/s devnull / 658 MB/s pipe; 4T 2 MiB 2.64 GB/s devnull / 2.36 GB/s
pipe; 4M/8M 8T devnull 1.70/1.73 GB/s. Patch trades ~6–11% devnull throughput at 8T for 12–20 MB
lower RSS and +9–14% pipe throughput; all measured streaming RSS values ≤ 64.1 MB (61.1 MiB).

**FQZ4 (cm) hardening (final build):** 4 HIGH trap classes fixed in `src/fastq/cm_codec.blood` +
`src/fastq/cm_smix.blood`: (a) `decode_fast` bounds-checks `hdr_len`/`seq_len`/`qual_len` before
`read_u32_le`; (b) `SMix.new` caps capacity and `decode_fast` validates `total <= raw_len` and
`n <= raw_len/4 + 1` before allocating; (c) `read_varint` bounds-checks `pos < src.len()`;
(d) `read_varint` guards `shift >= 64`. Malformed input fails
`CodecError.Invalid { reason: "fastq cm" }`; 6 regression tests in
`tests/fastq_cm_tests.blood`; repros `fq4_trunc30`/`fq4_oom_total`/`fq4_oom_n`/`fq4_varint2`
exit 1; FQZ4 payload fuzz 1,455/1,455 clean_fail, 0 traps; `attack_fq_cm` 7 clean; quick
container mutation fuzz 1,470 cases (1,176 clean_fail, 294 timeout at 5 s cap, 0 traps);
conformance `fq-cm` + `integrated-fastq` PASS 12/12; corpus round-trip 81,940,054 B (fq-cm) /
81,940,062 B (integrated) SHA-256 `417e1b94…`; 64M CLI 82,311,743 B.

**Auto ONTR fallback (final build):** `--codec auto` validates an ONTR magic/version prefix as a
complete ONTR stream; a generic file that merely starts with `ONTR\x01\x00\x00\x00` falls back
to generic DELTA/STORE (`auto_fake_ontr.bin` 48 -> 142 B delta=1, byte-exact round-trip).
Explicit `--codec signal` still rejects malformed ONTR; regression test in
`tests/container_tests.blood`.

**Red-team status (final build):** all previously reported traps fixed and verified — 3 signal
codecs (SFSH rANS freq table `CodecError.Invalid { reason: "bad rANS freq table" }`, SLVL freq
sum + metadata `CodecError.Invalid { reason: "levels length mismatch" }`, SDW1 bounds
`CodecError.Truncated`), 4 FQZ4 (cm) trap classes, and the `--codec auto` ONTR false positive;
`--codec signal-edge` mode 6 in `make sync-codecs`; regression tests added (root tests 129/129).
Case suite 627 checks: 410 ok, 181 clean_fail, 36 accepted_invalid, 0 traps, 0 wrong_roundtrip;
payload fuzz on final build: all signal codecs (SEDG/edge, SCM1, SFSH rANS, SFSH rice, SLVL,
SDW1, SFST rice, SKAL) 0 traps; FQZ1/FQZ3 0 traps; FQZ4 1,455/1,455 clean_fail 0 traps;
container fuzz quick 1,470 cases (1,176 clean_fail, 294 timeout at 5 s cap, 0 traps); 36
accepted_invalid documented (4 signal ONTR edge, 10 FASTQ non-template/qual edge, 22 container
info/raw_len edge). Earlier pre-fix runs (kept as history in EXPERIMENTS §5.3): container fuzz
18,608 mutations 0 traps; crafted FQZ1 attacks 555/555; FQZ1 payload fuzz 1339/1339; FASTQ
3-block container fuzz 2449/2449; SKAL payload fuzz 1339/1339; SKAL 13-block container fuzz
2447 mutations (2437 clean_fail, 10 accepted_same, 0 traps); legacy SFST targeted attacks
147/147.

**Stale notes removed:** old build hashes/sizes (90d3c210 / dfeb2c3f / 1,282,803 / 1,689,936 /
1,692,304 / 405d73aa / 71fb0e4b), 122/122 (now 129/129), "7.0 s" build-time claims, "02:49
build" / "re-fuzz running" wording, "517 MB + tools 9.2 MB = ~526 MB" (now 516 MB + 9.2 MB =
~525 MB < 600 MB), 05:25/07:54 timestamps (now 14:30 UTC).

### Verification commands run (this final update)

```sh
export PATH="$HOME/.blood/bin:$PATH"
cd ~/ontzip
blood check && blood lint && blood test && ./build/ontzip selftest
# ok: check; ok: 0 lint findings; ok listed=0 picked=129 executed=129 passed=129 failed=0 skipped=0 refused=0; selftest: 9/9 passed
shasum -a 256 build/ontzip build/ontzip-linux
# 2da1d505bc006dcbe5e7669f80d769e5b6cc1302d4f3e754f3fe65c4da779e43  build/ontzip
# f71b453ca4b67ce3ec136de573d8f4ad124f827cf93963fc34c6dec8f4ff6731  build/ontzip-linux
ls -l build/ontzip build/ontzip-linux
# 1,282,819 B Dec 26 12:11 build/ontzip; 1,692,240 B Dec 26 13:12 build/ontzip-linux
for f in /tmp/fq4_trunc30.ontz /tmp/fq4_oom_total.ontz /tmp/fq4_oom_n.ontz /tmp/fq4_varint2.ontz; do ./build/ontzip dec "$f" - >/dev/null; done
# all exit 1: ontzip: codec error: CodecError.Invalid { reason: fastq cm }
./build/ontzip enc --codec auto /tmp/auto_fake_ontr.bin /tmp/auto_fake_ontr.ontz   # 48 -> 142 B, delta=1
./build/ontzip dec /tmp/auto_fake_ontr.ontz /tmp/auto_fake_ontr.out && cmp /tmp/auto_fake_ontr.bin /tmp/auto_fake_ontr.out  # exact
./build/ontzip enc --codec signal /tmp/auto_fake_ontr.bin /tmp/x.ontz  # exit 1: CodecError.Invalid { reason: truncated ONTR record metadata }
wc -l README.md docs/SPEC.md docs/BENCHMARKS.md docs/ARCHITECTURE.md docs/EXPERIMENTS.md docs/USAGE.md docs/CROSSCOMPILE.md
# 456 / 452 / 399 / 644 / 1061 / 422 / 256 (total 3690)
# markdown table column check (escaped pipes handled): 0 issues in all 7 docs
# stale-string scan (90d3c210|dfeb2c3f|1,689,936|122/122|02:49|re-fuzz|1,282,803|1,692,304|405d73aa|71fb0e4b|7.0 s|07:54|05:25): 0 hits
```

FQZ4 16M/32M/64M and specialized baseline numbers are taken from the locked reports
(`experiment.md` 03:07 UTC, `experiment.md` 03:53 UTC,
`handoffs/bench/specialized_baselines.md`, `handoffs/verification/specialized_results.json`);
they were not re-run in this update (FQZ4 is ~3.3 MB/s; full 16M/64M bench is very slow under
load). Signal/FQZ1/FQZ3 rows are from the locked leaderboard; the final build's FQZ1 8M default
was re-verified earlier in the thread (87,700,166 B, SHA-256 exact). FQZ4 hardening, auto
fallback, and the 4 repros were re-verified on the final build in this update.

## PR

None. No commits, no PR opened (crew rules: leave changes in the working tree; no `gh pr create`).
All seven docs are uncommitted in `~/ontzip`.

## Needs

Nothing blocking. Notes for the maintainer:
- Final docs lock timestamp is 2026-12-26 14:30 UTC; `build/ontzip` 1,282,819 B / `2da1d505…`,
  `make linux` 1,692,240 B / `f71b453c…` (BLOOD_CPU=x86-64-v3), 129/129 tests, selftest 9/9.
- Workspace wording: README says "Workspace 516 MB + tools 9.2 MB = ~525 MB (< 600 MB)"; SPEC
  says "(< 600 MB; corpus budget 5 GB)" because the spine's CREW.md update changed the corpus
  heading to "< 5 GB on disk". If the maintainer wants "< 5 GB" everywhere, that is a one-line edit.
- Runtime execution of `build/ontzip-linux` on x86-64 Linux remains unverified locally (no
  qemu/Docker).
- If a newer `build/ontzip` replaces 2da1d505, re-run FQZ4 16M/32M/64M rows and update the
  hashes in README, SPEC, BENCHMARKS, ARCHITECTURE, EXPERIMENTS, USAGE, CROSSCOMPILE.

## Cost

Thread `experiment`: $0.00 (no-charge route). Token snapshot at 22:26 UTC
was 27,232,188 tokens / 115 turns; the doc-update passes after that (00:25, 05:25, and 14:30
UTC) were not re-snapshotted. No external services or spend.

## Lesson

- **Lock the final binary hash before writing final numbers.** The build moved through
  e13263c6 (00:01) → 7ed56cc3 (00:53) → 90d3c210 (02:49) → 2da1d505 (12:11 final); every doc now
  carries the final `build/ontzip` 1,282,819 B / `2da1d505…` and `make linux` 1,692,240 B /
  `f71b453c…` hashes, and the stale intermediate hashes were removed.
- **Label FQZ3 vs FQZ4 explicitly.** FQZ4 (cm) is the integrated ≥ 16 MiB codec (81,940,062 B
  single-block; 83,059,897 / 82,764,716 / 82,311,743 B at 16/32/64 MiB; 3.3–4.0 MB/s, 1.29–1.44
  GB RSS; hardened, bytes unchanged); FQZ3 remains fallback/decode (84,083,787 B single-block;
  16M/32M/64M 86,521,250 / 85,690,004 / 85,036,759 B from the pre-FQZ4 build). FQZ1 remains the
  fast 8 MiB default (87,700,166 B, 424 MB/s 1T, 26.5 MB RSS).
- **Specialized baselines change the honest comparison.** FLAC -8 (59,259,707 B = 6.8610 b/s) is
  0.95% smaller than VBZ; ONTZ SCM1 is 5.38% below FLAC -8. SPRING (85,078,528 B = 5.5330
  b/base) is the strongest FASTQ baseline: FQZ1 8M is +3.1% vs SPRING (but ~100x faster), FQZ4
  is -3.7%, FQZ3 is -1.2%. BAM/CRAM is N/A (no corpus, no BAM support).
- **Perf patch trades devnull throughput for RSS and pipe throughput.** 8T 2 MiB devnull 2.92
  GB/s at 52.6–61.1 MB (was 3.12 GB/s at 71.6 MB), pipe 2.64 GB/s at 51.1–60.9 MB (was 2.31
  GB/s at 66.7 MB); 1 MiB devnull touches 64.1 MB (61.1 MiB), so 2 MiB is the recommended fast
  config. Docs state both the tradeoff and the ≤ 64.1 MB bound.
- **Red-team trap fixes need regression tests and exact error strings.** SFSH rANS freq table
  validation, SLVL freq sum + metadata validation, SDW1 bounds checks, 4 FQZ4 (cm) trap classes,
  auto ONTR fallback, and signal-edge mode 6 are documented with their `CodecError` reasons and
  test names; the final red-team re-fuzz is complete (0 traps on all codecs), so the docs state
  the final verified status with counts rather than "running".
- **Remove stale open-bug notes and old streaming numbers.** The old FQZ3-only ≥ 16 MiB claims,
  "fq-cm not integrated", 117/117 and 122/122, old build hashes, "02:49 build"/"re-fuzz
  running", and the 2.34–3.25 GB/s / 62.8–58.8 MB streaming table were all replaced; a
  stale-string scan across all seven docs returns 0 hits.
