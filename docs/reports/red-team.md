# Red team report

Final verified build: `~/ontzip/build/ontzip`, 1,282,819 bytes, sha256 `2da1d505bc006dcbe5e7669f80d769e5b6cc1302d4f3e754f3fe65c4da779e43` (commit `af43b30`), `HAS_SIGNAL=true`, `HAS_FASTQ=true`.

## Outcome

**Verdict on the final build: clean.** Case suite: 627 checks, 410 ok, 181 clean_fail, 36 accepted_invalid, **0 traps, 0 wrong_roundtrip**. All 4 FQZ4 trap repros now fail cleanly with `CodecError.Invalid { reason: "fastq cm" }`; `auto_fake_ontr.bin` falls back to a delta block and round-trips byte-exact; FQZ4 payload fuzz (1245 cases), `attack_fastq.py` (555 cases) and FQZ4 container fuzz (500 mutations) all have **0 traps**; valid FQZ4 round-trip and corpus size/sha unchanged. The FQZ4 traps found on the 02:49 build are fixed/verified.

### Final-build verification (12:11 build, sha256 `2da1d505…`)

1. **4 FQZ4 repros — all clean fails (rc=1, `CodecError.Invalid { reason: "fastq cm" }`):**
   - `./build/ontzip dec experiments/redteam/build/repros/fq4_trunc30.ontz /tmp/o` -> rc=1 `fastq cm`
   - `./build/ontzip dec experiments/redteam/build/repros/fq4_oom_total.ontz /tmp/o` -> rc=1 `fastq cm`
   - `./build/ontzip dec experiments/redteam/build/repros/fq4_oom_n.ontz /tmp/o` -> rc=1 `fastq cm`
   - `./build/ontzip dec experiments/redteam/build/repros/fq4_varint2.ontz /tmp/o` -> rc=1 `fastq cm`
2. **Auto fallback:** `./build/ontzip enc --codec auto experiments/redteam/build/repros/auto_fake_ontr.bin /tmp/auto.ontz` -> rc=0, `enc: 48 -> 142 bytes, 1 blocks (store=0 signal=0 fastq=0 delta=1)`; `dec` -> 142 -> 48 bytes, `cmp` identical.
3. **FQZ4 payload fuzz + attack_fastq:** `python3 tools/fuzz_codec_payloads.py --codec fastq --raw /tmp/fq_tmpl_16m.fastq --block-size 33554432 --random 20` -> 1245 cases: 1245 clean_fail, **0 traps**. `python3 tools/attack_fastq.py` -> 555 cases: 555 clean_fail, **0 traps**.
4. **FQZ4 container mutation fuzz (quick, 500 mutations):** `python3 tools/fuzz_mutations.py --container /tmp/fq_tmpl_16m.ontz --quick --limit 500 --random 50` -> 500 mutations: 500 clean_fail, **0 traps**.
5. **Valid FQZ4 round-trip:** 17,916,894 B template-header FASTQ -> 1,590,478 B, 1 block, magic FQZ4, `cmp` identical. **Corpus:** single-block integrated codec (harness binary built from identical `src/fastq` + top-level sources; `diff -rq` clean) -> wire 81,940,062 B (8-byte header + 81,940,054 B payload), decode sha256 `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74` matches `gzip -dc corpora/gm24631_271.fastq.gz`; CLI 32M-block FQZ4 -> 82,764,716 B, 8 blocks, decode sha256 matches (72.1 s, 673.6 MB RSS).

### Case suite on final build (`python3 tools/run_redteam.py --group all --out build/results_all.json`)

**627 checks: 410 ok, 181 clean_fail, 36 accepted_invalid, 0 traps, 0 wrong_roundtrip.**

| Group | ok | clean_fail | accepted_invalid | wrong_roundtrip | traps |
|---|---|---|---|---|---|
| container | 16 | 134 | 22 | 0 | 0 |
| signal | 140 | 15 | 4 | 0 | 0 |
| fastq | 101 | 7 | 10 | 0 | 0 |
| raw | 147 | 0 | 0 | 0 | 0 |
| cli | 4 | 25 | 0 | 0 | 0 |
| pipe head | 2 | 0 | 0 | 0 | 0 |

**accepted_invalid (36):**
- signal (4): `ontr_empty.ontr`, `ontr_n_reads_huge.ontr`, `ontr_n_reads_more.ontr`, `ontr_n_reads_less.ontr` — accepted and round-tripped losslessly.
- fastq (10): `fq_qual_low_0`, `fq_qual_low_space`, `fq_qual_high_127`, `fq_qual_high_ff`, `fq_header_no_at`, `fq_plus_not_plus`, `fq_qual_short`, `fq_qual_long`, `fq_nul_in_seq`, `fq_space_in_seq` — accepted and round-tripped losslessly.
- container (22): `ctr_raw_len_gt_blocksize.ontz` (dec accepted, output 270 B), `ctr_file_codec_255.ontz` (dec accepted, output 270 B), and 20 `info` exited 0 on invalid containers: `ctr_comp_crc_bad`, `ctr_xxh_bad`, `ctr_payload_flip`, `ctr_store_rawlen_mismatch`, `ctr_signal_garbage_payload`, `ctr_signal_truncated_payload`, `ctr_fastq_garbage_payload`, `ctr_fastq_truncated_payload`, `ctr_delta_garbage_payload`, `ctr_delta_truncated_payload`, `ctr_delta_mode0_len_mismatch`, `ctr_delta_mode1_trunc_varint`, `ctr_delta_mode1_overlong_varint`, `ctr_delta_mode1_varint_gt255`, `ctr_delta_mode1_trailing`, `ctr_delta_mode1_short_body`, `ctr_delta_mode2_odd_missing_tail`, `ctr_delta_mode2_trailing`, `ctr_delta_mode2_short_body`, `ctr_delta_mode255`.

### FQZ4 traps found on 02:49 build — now fixed/verified

- `fq4_trunc30.ontz` (86 B): was `bounds_check` in `read_u32_le` at `src/fastq/cm_codec.blood:611` (unchecked `hdr_len`/`seq_len`/`qual_len` reads) -> now rc=1 `CodecError.Invalid { reason: "fastq cm" }`.
- `fq4_oom_total.ontz` (86 B): was `arena_out_of_memory` in `Vec.with_capacity` (`SMix.new(total)` sized `hist` from untrusted `total`) -> now rc=1 `fastq cm`.
- `fq4_oom_n.ontz` (86 B): was `bounds_check` in `read_varint` at `cm_codec.blood:298` (`dec_headers` with `n=0xFFFFFFFF`) -> now rc=1 `fastq cm`.
- `fq4_varint2.ontz` (116 B): was `shift_out_of_bounds` in `read_varint` at `cm_codec.blood:300` (overlong varint) -> now rc=1 `fastq cm`.
- Payload fuzz on 02:49 build had 26 traps (25 truncation + 1 arena OOM); on final build: 1245/1245 clean_fail, 0 traps.

### Earlier findings — fixed/verified on 02:49 build (unchanged on final)

- 3 signal trap repros fixed: `sfsh_freq_sum_trap` -> `CodecError.Invalid "bad rANS freq table"`; `slvl_freq_sum_trap` -> `CodecError.Invalid "levels length mismatch"`; `sdw1_stream_end_trap` -> `CodecError.Truncated`.
- `--codec signal-edge` works: 131,142 -> 249,753 -> 131,142 identical, magic SEDG.
- info footer overflow: rc=1 `footer length mismatch` (was trap rc=101).
- read_id ONTR v1: 2524 -> 860 -> 2524 identical.
- rice escape: rc=0, 207 -> 74 bytes.
- raw_len DoS: `sig_rans_dos_4blocks.ontz`, `sig_rice_dos_256mb.ontz`, `repros/skal_dos_256mb.ontz` all -> rc=1 `raw length exceeds block size`, 2.65 MB RSS, 0.00 s.
- zero-length FASTQ no newline: 7 -> 167 -> 7 identical; `fq_1record.fastq`: 28 -> 19223 -> 28 identical.
- Same-path guard: enc/dec same path, symlink, hardlink, relative vs absolute -> rc=2 `input and output are the same file`; distinct rc=0.
- Checksums: `check_checksums.py` 148 lengths 0..1M, 0 fails.
- Signal corpus round-trips (sha256 `b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d` matches): default SEDG 56,273,581 B, 16 blocks, enc 0.88 s/63.6 MB, dec 0.93 s/67.0 MB; SCM1 56,206,151 B, 4 blocks, enc 2.29 s/67.0 MB, dec 2.65 s/128.1 MB; SFSH 57,364,988 B, 16 blocks, enc 0.26 s/62.6 MB, dec 0.35 s/59.8 MB; edge 56,273,581 B, enc 0.83 s/61.3 MB, dec 0.83 s/66.9 MB.
- Signal codec payload fuzz on 02:49 build: 0 traps for default max (SEDG) 1339, signal-edge 1339, signal-scm (SCM1) 1245, signal-speed (SFSH rANS) 1337, signal-speed-rice 1337, signal-levels (SLVL) 1339, signal-fast (SDW1) 1337, signal-rice (SFST rice) 1337; container fuzz 0 traps for SEDG/SFSH rANS/SFSH rice/SLVL/SDW1/SKAL (13-block) and FQZ1 3-block.

### Remaining issues

- **LOW / observation — fastq `--block-size 1024` expansion:** 84,722 B -> 1,539,495 B (79 blocks, 18.2x) because each block carries the 17,860 B `QTABLE_LEN` qual table (`src/fastq/qual.blood:6`). Default block size 84,722 -> 46,077 B (0.54x). Not a correctness issue.
- No traps/crashes or wrong_roundtrip remain on the final build.

### Files left

- Report: this file.
- Scripts: `experiments/redteam/tools/*.py` (`fuzz_mutations.py` has `--limit`; `fuzz_codec_payloads.py` accepts signal codec aliases).
- Results: `experiments/redteam/build/results_all.json`, `results_{container,signal,fastq,raw,cli}.json`, `attack_fastq.json`, `attack_signal.json`, `codec_fuzz_{fastq,fastq_ovl,fastq_cm,signal_default,signal_edge,signal_scm,signal_speed,signal_speed_rice,signal_levels,signal_fast,signal_rice}.json`, `fuzz_{fastq_mb,fastq_ovl_mb,fastq_cm_mb,signal_edge_mb,signal_speed_mb,signal_speed_rice_mb,signal_levels_mb,signal_fast_mb,signal_skal_mb}.json`.
- Minimal repros: `experiments/redteam/build/repros/{fq4_trunc30,fq4_oom_total,fq4_oom_n,fq4_varint2,sfsh_freq_sum_trap,slvl_freq_sum_trap,sdw1_stream_end_trap,auto_fake_ontr,fq_overflow,fq_shift,fq_n_max_bw0,fq_rcnt1_scnt0,skal_dos_256mb}.{ontz,bin}`; existing `build/sig_rans_dos_4blocks.ontz`, `build/sig_rice_dos_256mb.ontz`, `build/repro_rice_escape.ontz`, `build/cases/container/ctr_info_footer_overflow.ontz`, `build/cases/signal/ontr_readid_ontr_v1.ontr`.
- `build/fuzz_repro/` pruned; `experiments/redteam/build` 12 MB.

## PR

None. Red-team work only in `experiments/redteam/`; no commits, no edits to root `src/` or other experiments.

## Needs

- Nothing blocking. Optional: if small-block fastq compression matters, consider skipping/amortizing the 17,860 B qual table for `--block-size 1024` (observation only).

## Cost

Local compute only; no cloud spend, no downloads. Final-build checks: case suite 35.8 s; 4 repros + auto <1 s; attack_fastq 4.5 s; FQZ4 payload fuzz + container fuzz 54.9 s; valid FQZ4 round-trip 2.2 s; corpus single-block harness encode 61.5 s / decode 67.5 s; CLI 32M corpus encode 58.2 s / decode 72.1 s.

## Lesson

The FQZ4 hardening closed all four trap classes (unchecked header length reads, untrusted `total` allocation, unguarded varint bounds/shift) and the auto fallback now works; payload fuzz + container fuzz + valid round-trip confirm no regression in compressed size (81,940,062 B wire single-block; 82,764,716 B at 32M blocks). Keep running payload fuzz on every new codec before integration.
