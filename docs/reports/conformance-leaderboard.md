# Conformance + leaderboard report

## Outcome

**Verdict:** Final full conformance run on `build/ontzip` 02:49 (1,282,803 B, sha256 `90d3c210ad3eacc3712196db4c14fcb5d2266a4fc9835351a8564254abb95d48`) is **all green**: 30 codec entries (29 experiment keys) in `results.json` (updated `2026-12-26T05:40:40Z`), **all 30 PASS** byte-exact SHA-256 corpus round-trip and all edge cases (9/9 signal, 12/12 FASTQ), **zero probe failures**. `integrated-cli-signal-edge-4t` now passes 9/9 (mode 6 wired in `src/codec_glue.blood`; SEDG 8M 56,273,581 B). `tools/conformance.sh --selftest` passes.

### Rank 1 per corpus

**Signal** (corpus 138,208,120 B, 242 reads, 69,097,518 samples, sha256 `b647f6ca126712cd…`):

| Rank | Codec | Compressed B | Ratio | bits/sample | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases |
|---:|---|---:|---:|---:|---:|---:|---:|---|---|
| 1 | `integrated-signal` (`src/signal`) | 56,071,340 | 2.465x | 6.4918 | 63.2* | 60.9* | 418.7 MB | PASS | 9/9 |
| 1 (tie) | `sig-cm` | 56,071,340 | 2.465x | 6.4918 | 62.4* | 64.1* | 418.2 MB | PASS | 9/9 |
| 3 | `sig-edge` | 56,221,896 | 2.458x | 6.5093 | 90.6* | 96.5* | 411.8 MB | PASS | 9/9 |
| 4 | `sig-levels` | 56,229,696 | 2.458x | 6.5102 | 79.9* | 79.6* | 499.4 MB | PASS | 9/9 |
| 5 | `sig-kalman` | 56,266,923 | 2.456x | 6.5145 | 92.7* | 105.3* | 410.6 MB | PASS | 9/9 |
| 6 | `integrated-cli-signal-1t` | 56,273,581 | 2.456x | 6.5153 | 85.8 | 94.9 | 36.4 MB | PASS | 9/9 |
| 7 | `integrated-cli-signal-4t` | 56,273,581 | 2.456x | 6.5153 | 168.7 | 243.7 | 66.9 MB | PASS | 9/9 |
| 8 | `integrated-cli-signal-edge-4t` | 56,273,581 | 2.456x | 6.5153 | 167.5 | 240.1 | 67.0 MB | PASS | 9/9 |

`integrated-signal` and `sig-cm` are the same SCM1 codec (identical 56,071,340 B); the integrated module is 0.5 MB higher RSS and slightly faster in this run. CLI `signal-scm` and `signal-edge` at 8M blocks both emit SEDG (56,273,581 B, identical output; `SCM_MIN_BLOCK = 25,165,824` so blocks below 24 MiB use SEDG, whole-corpus/32M+ uses SCM1). Fastest near-top: `sig-edge` (90.6/96.5 MB/s at +0.0175 bits/sample), `sig-kalman` (92.7/105.3 at +0.0227), CLI `signal-edge` 4t (167.5/240.1 at 67.0 MB RSS, +0.0235). Full signal table: `sig-dwell` 56,732,772 B (6.5684, 202.2/593.1), CLI `auto`/`signal-fast` 4t 56,818,260 B (6.5783, 300.7/894.9 and 335.9/899.9, RSS 60.1 MB), `sig-fast` 56,854,897 B (6.5826), `sig-speed` 57,364,252 B (6.6415, 217.5/1319.4, RSS 33.9 MB), CLI `signal-speed` 4t 57,364,988 B (6.6416, 516.8/1151.2), CLI `signal-rice` 4t 58,399,679 B (6.7614), CLI `signal-speed-rice` 4t 58,911,689 B (6.8207, 867.0/1275.3). Baseline VBZ 59,830,803 B (6.927 bits/sample).

**FASTQ** (corpus 246,637,171 B, 3,886 records, 123,012,560 bases, sha256 `417e1b94156214b5…`):

| Rank | Codec | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases |
|---:|---|---:|---:|---:|---:|---:|---:|---|---|
| 1 | `fq-cm` | 81,940,054 | 3.010x | 5.3289 | 3.4 | 3.2 | 1.30 GB | PASS | 12/12 |
| 2 | `integrated-fastq` (`src/fastq`) | 81,940,062 | 3.010x | 5.3289 | 3.4* | 3.4* | 1.13 GB | PASS | 12/12 |
| 3 | `integrated-cli-fastq-4t-64m` | 82,311,743 | 2.996x | 5.3531 | 3.4 | 3.0 | 811.0 MB | PASS | 12/12 |
| 4 | `integrated-cli-fastq-1t-32m` | 82,764,716 | 2.980x | 5.3825 | 3.2 | 2.2 | 730.3 MB | PASS | 12/12 |
| 5 | `integrated-cli-fastq-4t-32m` | 82,764,716 | 2.980x | 5.3825 | 2.7 | 3.1 | 728.0 MB | PASS | 12/12 |
| 6 | `integrated-cli-fastq-4t-16m` | 83,059,897 | 2.969x | 5.4017 | 3.1 | 2.7 | 658.6 MB | PASS | 12/12 |
| 7 | `fq-overlap` | 84,083,779 | 2.933x | 5.4683 | 50.2 | 55.1 | 1.34 GB | PASS | 12/12 |
| 8 | `fq-compete` | 85,225,679 | 2.894x | 5.5426 | 105.5 | 207.0 | 1.26 GB | PASS | 12/12 |
| 9 | `fq-columnar` | 86,179,820 | 2.862x | 5.6046 | 156.6* | 358.7* | 548.4 MB | PASS | 12/12 |
| 10 | `integrated-cli-auto-4t` | 87,700,166 | 2.812x | 5.7035 | 275.4 | 686.4 | 59.7 MB | PASS | 12/12 |
| 11 | `integrated-cli-fastq-1t` | 87,700,166 | 2.812x | 5.7035 | 157.2 | 391.7 | 27.7 MB | PASS | 12/12 |
| 12 | `integrated-cli-fastq-4t` | 87,700,166 | 2.812x | 5.7035 | 290.7 | 576.6 | 59.1 MB | PASS | 12/12 |
| 13 | `fq-dict` | 90,563,210 | 2.723x | 5.8897 | 46.9* | 55.6* | 1.02 GB | PASS | 12/12 |

`fq-cm` and `integrated-fastq` are the same codec; the 8-byte difference is the ONTZ wire header. FQZ4 (cm) is now integrated in `src/fastq` for blocks >=16 MiB: CLI 64M 82,311,743 B (4 blocks), 32M 82,764,716 B, 16M 83,059,897 B, all SHA-256 verified and 12/12 edge cases, at ~3 MB/s and 658.6–811.0 MB RSS. Default 8M blocks stay FQZ1 87,700,166 B at 290.7/576.6 MB/s and 59.1 MB RSS. Best speed/size compromise: `fq-overlap` 84.08 MB at 50.2/55.1 MB/s; `fq-compete` 85.23 MB at 105.5/207.0 MB/s; `fq-columnar` 86.18 MB at 156.6/358.7 MB/s. Baselines: gzip 111,565,984 B (7.256 bits/base), zstd -19 98,851,859 B (6.429), zstd --ultra -22 96,890,094 B (6.301).

### Integrated verification (SHA-256 + edge cases)

- `integrated-signal` (`src/signal`): raw sha256 `b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d` == decoded sha256; 56,071,340 B; 9/9 edge cases PASS (`empty_input`, `empty_ontr`, `zero_sample_record`, `one_record`, `one_sample`, `max_int16`, `all_zero_signal`, `multi_record`, `very_long_read_1m`).
- `integrated-fastq` (`src/fastq`): raw sha256 `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74` == decoded sha256; 81,940,062 B; 12/12 edge cases PASS (`empty_input`, `one_record`, `one_base`, `n_bases`, `lowercase_bases`, `crlf`, `missing_trailing_newline`, `plus_line_with_id`, `qual_starts_with_at_plus`, `header_with_description`, `multi_record`, `very_long_read_1m`).
- CLI `integrated-cli-signal-1t`/`-4t`, `integrated-cli-signal-edge-4t`, `integrated-cli-fastq-1t`/`-4t`, `integrated-cli-auto-4t`, all signal modes (`signal-fast`, `signal-levels`, `signal-rice`, `signal-speed`, `signal-speed-rice`) and fastq block sizes (`32M` 1t/4t, `16M` 4t, `64M` 4t): all pass SHA-256 round-trip and 9/9 or 12/12 edge cases.
- All 30 entries: `roundtrip_ok=true` and `sha256_raw == sha256_decoded`; every experiment passes all its edge cases.

### Resolved since the 00:33 run

- `integrated-cli-signal-edge-4t` now passes: `./build/ontzip enc --codec signal-edge --threads 4 < corpora/signal_subset.ontr > /dev/null` exits 0, 56,273,581 B, decoded sha256 matches raw; `src/codec_glue.blood` now dispatches mode 6 to `encode_edge_into`/`encode_edge_into_hdr` (lines 19-20, 39-40). `--signal-mode edge` also works (56,273,581 B, same SEDG output).
- FQZ4 (cm) integrated in `src/fastq` for blocks >=16 MiB: CLI 16M 83,059,897 B, 32M 82,764,716 B, 64M 82,311,743 B (4 blocks), all SHA-256 verified; default 8M FQZ1 87,700,166 B.
- Trap fixes landed in `src/signal/{speed,levels,dwell}.blood`; all signal experiments and CLI modes pass 9/9.

### Caveats

- FQZ4 CLI 16M/32M/64M blocks pass 12/12 but peak RSS 658.6–811.0 MB exceeds the <64 MB streaming target; default 8M FQZ1 blocks stay at 27.7–59.7 MB.
- `integrated-signal`/`sig-cm` use SCM1 for whole-corpus input (>=24 MiB `SCM_MIN_BLOCK`); CLI 8M/16M blocks use SEDG, 32M/64M blocks use SCM1.
- `sig-floor` skipped (no codec yet); `perf-velocity` skipped (not a codec; unknown kind).
- Earlier failures found and fixed by owning threads during the session (all now pass): fq-cm decode trap (`bounds_check in fq_cm:fq_cm.qpred at src/qmix.blood:66`), sig-speed parallel decode length mismatch, sig-cm compile error (`let mask: u64 = (1 << bits) - 1` type mismatch at src/model.blood:51/91), integrated fastq `BadHeader { reason: fastq header }` on non-template headers (`@r1`) due to `rcnt == 0 ||`/`scnt == 0 ||` checks in `src/fastq/headers.blood`, and CLI auto FASTQ falling back to DELTA (221,202,753 B) because `looks_like_fastq` needed 4 newlines within `PEEK_BYTES=65,536` while the first record is 83,768 B.

### Commands

```sh
tools/conformance.sh --selftest                 # SELFTEST PASSED
tools/conformance.sh --all --timeout 300        # full run: experiments/* + integrated src/signal, src/fastq, build/ontzip (30 codecs, all passed)
tools/conformance.sh --experiment integrated    # integrated codecs only
tools/conformance.sh --experiment integrated-cli-signal-edge-4t --list
tools/conformance.sh --list                     # discovered adapters + skip reasons
```

### Files

- `tools/conformance.sh` — wrapper (`export PATH="$HOME/.blood/bin:$PATH"`, venv python, `--project`).
- `tools/conformance.py` — runner (~2,160 lines): stdio-v1 protocol, arg aliases, `conformance.json` and bench-harness `bench.json` manifests, Blood package `encode_into`/`decode_into` harness fallback, integrated discovery (`integrated-signal`, `integrated-fastq`, CLI 1t/4t, signal modes incl. edge, fastq 16M/32M/64M blocks, auto), in-memory corpus handling, edge-case generation, SHA-256 round-trip, leaderboard renderer with exact probe-failure repro commands.
- `experiments/conformance/` — reference store codec (`src/codec.blood`), stdio-v1 bench (`src/bench.blood`), built `bench`.
- `docs/conformance/leaderboard.md` — final ranked tables, edge-case matrix, no failures, skipped list (generated 2026-12-26T05:40:40Z).
- `docs/conformance/results.json` — structured results (29 experiment keys, 30 codec entries, `updated_at` 2026-12-26T05:40:40Z, `probe_failures` empty).
- `docs/conformance/README.md` — protocol, usage, integrated mode docs, final status.
- Run log: `~/.ontzip-work/conformance/final_run_0445.log`.

## PR

None. No commits were made; all changes are in the working tree (`tools/conformance.sh`, `tools/conformance.py`, `experiments/conformance/`). Root `src/` and `package.blood` were not touched.

## Needs

None blocking. Optional follow-ups for the spine:
1. Decide whether FQZ4 CLI 16M/32M/64M blocks (658.6–811.0 MB RSS) need a memory bound to meet the <64 MB streaming target; default 8M FQZ1 blocks stay at 27.7–59.7 MB.
2. `sig-floor` remains skipped until a codec exists.

## Cost

47,319,582 tokens (467,311 uncached input, 46,632,960 cache read, 219,311 output, 118,132 reasoning), 220 turns, $0.00 (no-charge route).

## Lesson

- **Concurrent runner invocations share `results.json`/`leaderboard.md`:** another thread's run clobbered the file once at 00:17; the runner merges per-experiment entries and the final file was re-verified at report time (30 entries, 0 probe failures). Re-check `updated_at` before reporting.
- **`build/ontzip` can lag `src/`:** the 00:01 binary was 29 minutes older than `src/fastq`; always compare mtimes and report module-harness vs CLI results separately when they diverge. The 02:49 build is now current with `src/` (mode 6 + FQZ4 + trap fixes).
- **Probe failures need the exact command:** the leaderboard records the failing encode command (`cmd`) in `probe_failures` and renders a copy-pasteable repro, not just `--list`.
- **Edge cases catch real bugs:** the generated 1M-read/1M-base, CRLF, missing-newline, plus-line-id, quality-starting-with-`@`/`+`, and non-template header cases caught the `BadHeader` and auto-FASTQ fallback regressions in integrated codecs.
- **`empty_input`/`zero_sample_record` accept clean rejection:** some codecs reject empty input rather than round-tripping it; the runner treats a clean nonzero exit as pass for those two cases only.
- **Block-size codec selection matters:** `SCM_MIN_BLOCK = 24 MiB` means CLI 8M/16M signal blocks use SEDG while 32M/64M and whole-corpus use SCM1; FQZ4 is selected for fastq blocks >=16 MiB, so CLI size/speed/RSS depend strongly on `--block-size`.
