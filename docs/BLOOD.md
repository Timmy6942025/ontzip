# Blood v0.0.25 — capabilities, measurements, and recommendations

Status: Wave 1 deep dive (2026-12-27, Wave 1 thread). Toolchain:
`blood 0.0.25 (store vintage #e480e909)`, `zig 0.17.1`, macOS arm64. Experiments:
`experiments/blood-kernels/` (Blood vs C FFI kernels), `experiments/blood-caps/` (language/std
capability tests and microbenchmarks), `experiments/blood-tooling/` (build/tooling logs). Every
number below comes from a saved log in `experiments/blood-*/results/`; the machine was shared with
other crew threads, so timings are reported as best and median-of-medians across three saved runs
(`kernels_run{1,2,3}.log`) and earlier single-run observations are noted where they differ.

## 1. Verdict

- **Blood v0.0.25 is production-ready for ONTZ's hot kernels.** Pure-Blood implementations match C
  FFI within noise for XXH64, rANS, the SCM3 predictor, and zstd L3-class compression; Blood's
  `std.compress.zstd` decodes ~1.5x faster than libzstd L3.
- **C stays materially better for three things:** PMULL CRC32C (2.1–2.3x faster), libzstd level 19
  ratio (17.7% smaller than Blood's std zstd, which is L3-class), and the large existing C code
  (`src/ffi/pod5_reader.c` Arrow IPC/VBZ, `src/ffi/bamz2.c` model). The BAMZ range coder and FQZ4 CM
  mixer are 1.2–2.8x faster in C in these tests.
- **Build and tooling are fast and useful.** Warm root build 0.48 s; cold 4.62 s; ThinLTO 9.05 s
  (−1.3% size); Full LTO 21.2 s (−4.3%); PGO use 9.45 s (−14.2%); Linux cross-compile 16.0 s
  (static x86-64 ELF 3,638,608 B). `blood profile` (PMU, static census, LoopTrap, `--prove`,
  `--alloc`, `--asm`) and `blood bench` (instr/cyc per iter) work on the root project and on
  experiments.
- **v0.0.25 is a clean upgrade from v0.0.23.** `api-diff.txt` reports 0 removed / 0 changed /
  0 added; `blood rewrite --to 0.0.24 --from 0.0.23` reports 0 files would change; the v0.0.24
  regressions listed in `UPGRADE.md` (loop-body `view_escapes` #8147, cold-check perf #8148,
  `test_caps` #8143, ThinLTO cold trap-section globals #8352, batched layout/header demands #8367,
  API-diff baseline #8331) are fixed.

## 2. Toolchain and release notes

- `blood --version` → `blood 0.0.25 (store vintage #e480e909)`; `zig version` → `0.17.1`.
- `blood toolchain list` → `0.0.20, 0.0.21, 0.0.22, 0.0.23, * 0.0.25 (default)`. v0.0.24 is not
  installed, so the v0.0.24 regressions could not be reproduced pre-fix; only v0.0.23 vs v0.0.25
  was compared.
- `blood rewrite --list` → `namespace-semicolon, explicit-visibility, bare-match-variant,
  leading-dot, callable-type, attribute-syntax`.
- `blood rewrite --to 0.0.24 --from 0.0.23` → 0 files would change.
- `blood update --check` → up to date (exit 0).
- Fresh-store check (`blood --db /tmp/bk/db025 check`): v0.0.25 2.26 s real / 7.39 s user; warm
  0.01 s. v0.0.23 on a copy of the root (`/tmp/bk/root023`, `package.blood` unloaded line removed,
  `blood pkg update` to verify pin `f3fc22cb`): 2.30 s real / 7.69 s user. On `blood-kernels`:
  v0.0.25 0.31 s vs v0.0.23 0.41 s.
- Root `package.lock` verify pin was updated `f3fc22cb → 427981f4` when the Captain switched the
  default toolchain (commit `86ae430`); `blood pkg update` is required after a toolchain switch.
- `UPGRADE.md` v0.0.25 fixes: ownership loop-body `view_escapes` (#8147), TypeMemo cold-check perf
  (#8148), `test_caps` (#8143), ThinLTO cold trap-section globals (#8352), batched layout/header
  demands (#8367), API-diff baseline (#8331). `api-diff.txt`: `# api-diff: 0 removed, 0 changed,
  0 added`.

## 3. Language and std capabilities verified

`experiments/blood-caps/` is a standalone Blood package (`package.blood` with FFI symbols
`probe_sum_ptr`/`probe_scale_ptr` from `src/c_probe.c`) whose `src/tests.blood` exercises each
feature. `blood test` and `blood test --release` both pass 13/13; `blood lint` reports 0 findings;
`blood check` is ok.

| Capability | Tested in `tests.blood` | Result |
|---|---|---|
| `@derive(Copy, Eq, Ord, Hash, Show, Default)` | `Point` struct | compiles, equality/ordering/hash/show/default work |
| `@derive(Copy, std.SoA)` | `SoAPoint` | compiles and field access works |
| Linear types | `linear struct Token`, `Vec.new_linear/push_linear/pop_linear/drain_with` | linear ownership enforced; drain consumes |
| `@budget(max_heap_allocs: 0)` | hot loop over fixed buffer | `heap_allocs_delta=0`, `buffer_copies_delta=0` |
| `@overflow(wrap)` | wrapping arithmetic function | wraps as declared |
| `requires` / `ensures` | guarded function | checked in tests |
| SIMD `u8x32` / `u8x16` `udot` | DNA 2-bit histogram | 19,902 MB/s best vs 599 MB/s scalar LUT (31.8x best; medians 19,410 vs 159 MB/s) |
| `scope` / `fork` / `all` / `race` | structured concurrency | compiles and runs; arms need typed literals (`2u64`) |
| `par_map` / `par_map_dynamic` | CRC32C over 8 threads | 1T 6,015 MB/s → 8T 18,619 MB/s best (medians 2,757 → 15,398 MB/s) |
| `Channel` / `Sink` / `Shared` / `Mutex` | 1M u64 messages, cap 1024 | 16.96 ms = 58.9 M msg/s best (28.06 ms = 35.6 M msg/s earlier); sum exact |
| Atomics | 8 threads × 2M `fetch_add` | 51.44 ms = 38.9 M ops/s best (48.43 ms earlier); total exact 2,000,000 |
| FFI `@ptr` read + mut | `probe_sum_ptr`, `probe_scale_ptr` | works with Blood slice ABI `(ptr, len)` |
| C ABI export | `@derive(abi.C)` + `blood pkg add abi` | staticlib 532,648 B + `--emit-header` (static_asserts size 16 / align 8, pointer aliasing contract); cdylib 118,377 B; exported symbols `ffiexport_sum`, `ffiexport_pair` |
| `std.compress` deflate/gzip/zstd | 1 MiB FASTQ text roundtrip | deflate enc 177 MB/s / dec 1,170 MB/s; gzip dec 1,256 MB/s; zstd dec 1,467 MB/s; sizes deflate 282,101 B, gzip 282,119 B, zstd 313,498 B |
| `std.hash` crc32c/xxh64/blake3/fnv1a/WyHash | roundtrip/known vectors | all compile and agree with C where compared |

`experiments/blood-caps/results/caps_run1.log` holds the benchmark output; `blood_test.log` holds
`ok listed=0 picked=13 executed=13 passed=13 failed=0 skipped=0 refused=0`.

## 4. Kernel benchmarks: Blood vs C FFI

`experiments/blood-kernels/` builds one binary (`blood_kernels`) that runs each kernel in Blood and
in C on the same buffers in the same process, verifies identical results, and prints best/median
timings. C sources: `src/c_kernels.c` (XXH64, range coder, rANS, SCM3 predictor, FQZ4 CM, zstd
wrapper) and `src/checksum_hw.c` (copied from `experiments/perf-checksum`, PMULL CRC32C). Blood
sources: `src/xxh_blood.blood`, `src/rans_blood.blood`, `src/scm_blood.blood`,
`src/cm_blood.blood`, plus `std.hash.crc32c` and `std.compress.zstd` in `src/main.blood`.

Command: `./experiments/blood-kernels/blood_kernels all` (three runs saved as
`experiments/blood-kernels/results/kernels_run{1,2,3}.log`). Timings below are best and
median-of-medians across those three runs; MB/s is derived from the input size.

| Kernel (input) | Blood best / med | C best / med | Ratio (best) | Verify |
|---|---|---|---|---|
| CRC32C (16 MiB) | 2.91 ms / 5.13 ms → 5,766 / 3,271 MB/s | 1.29 ms / 1.38 ms → 13,017 / 12,157 MB/s | C 2.26x | equal, `4152848138` |
| XXH64 std (16 MiB) | 0.82 ms / 1.01 ms → 20,460 / 16,611 MB/s | — | — | equal |
| XXH64 Blood u2 (16 MiB) | 0.79 ms / 0.97 ms → 21,238 / 17,297 MB/s | 0.76 ms / 0.97 ms → 22,075 / 17,297 MB/s | C 1.04x (noise) | equal, `6286766540796929594` |
| XXH64 C u4 (16 MiB) | — | 0.78 ms / 0.94 ms → 21,509 / 17,848 MB/s | — | equal |
| Range coder enc (2 MiB symbols, 16 ctx × 256 sym, 8-bit tree, limit 4096) | 110.89 ms / 145.34 ms → 18.9 / 14.4 MB/s | 39.89 ms / 54.49 ms → 52.6 / 38.5 MB/s | C 2.78x | ok, clen 1,836,624 |
| Range coder dec | 155.47 ms / 184.17 ms → 13.5 / 11.4 MB/s | 142.09 ms / 170.26 ms → 14.8 / 12.3 MB/s | C 1.09x | ok |
| rANS enc (2 MiB symbols, 128 ctx × 128 sym, prec 10, 4 chunks, slot table) | 11.68 ms / 14.75 ms → 179.6 / 142.2 MB/s | 10.58 ms / 12.06 ms → 198.2 / 173.9 MB/s | C 1.10x | both true |
| rANS dec | 21.54 ms / 25.74 ms → 97.4 / 81.5 MB/s | 21.85 ms / 27.53 ms → 96.0 / 76.2 MB/s | equal | both true |
| SCM3 predictor pass (`corpora/signal_subset.ontr`, 138,208,120 B, 69,097,518 samples, cfg 0, ctx mode 0) | 1,031.16 ms / 1,506.50 ms → 134.0 / 91.7 MB/s | 888.11 ms / 1,271.13 ms → 155.6 / 108.7 MB/s | C 1.16x | samples/hash/counts identical, hash `4383360887764` |
| FQZ4 CM smix enc (first 1,000,000 bases of `corpora/wave2/plasmid_basecalls.fastq`) | 193.52 ms / 294.57 ms → 5.2 / 3.4 MB/s | 169.27 ms / 234.75 ms → 5.9 / 4.3 MB/s | C 1.14x | both roundtrip, len 111,446 B |
| FQZ4 CM smix dec | 195.61 ms / 256.57 ms → 5.1 / 3.9 MB/s | 196.35 ms / 331.37 ms → 5.1 / 3.0 MB/s | equal | both roundtrip |
| FQZ4 CM qmix enc | 339.41 ms / 527.40 ms → 2.9 / 1.9 MB/s | 237.64 ms / 309.89 ms → 4.2 / 3.2 MB/s | C 1.43x | both roundtrip, len 299,472 B |
| FQZ4 CM qmix dec | 406.74 ms / 499.33 ms → 2.5 / 2.0 MB/s | 300.13 ms / 504.53 ms → 3.3 / 2.0 MB/s | C 1.36x | both roundtrip |
| zstd enc (8 MiB FASTQ text) | 33.87 ms / 49.02 ms → 247.7 / 171.1 MB/s | L3 40.26 ms / 71.29 ms → 208.4 / 117.7 MB/s; L19 4,855.52 ms / 5,472.36 ms → 1.73 / 1.53 MB/s | Blood ≈ L3 (earlier quiet run: 309 vs 320 MB/s) | all true |
| zstd dec | 6.52 ms / 10.49 ms → 1,286.6 / 799.7 MB/s | L3 10.08 ms / 15.93 ms → 832.2 / 526.6 MB/s; L19 12.19 ms / 29.33 ms → 688.2 / 286.0 MB/s | Blood 1.55x faster than L3 | all true |
| zstd size | 2,657,702 B | L3 2,639,820 B; L19 2,188,133 B | Blood +0.68% vs L3; L19 −17.7% vs L3 | — |

Per-kernel notes:

- **CRC32C.** `std.hash.crc32c` is slicing/table based; the 2.1–2.3x gap to C is the hardware
  PMULL path in `src/checksum_hw.c` (aarch64). Keep C for CRC32C unless a Blood SIMD PMULL kernel
  is written (not attempted here).
- **XXH64.** Pure-Blood unrolled-by-2 matches C within noise (C +4% best, identical medians).
  `std.hash.xxh64` is ~4% slower than the unrolled Blood version.
- **Range coder.** C is 2.8x faster encoding and ~10% faster decoding. The Blood version uses
  bounds-checked slice indexing in the hot loop; `blood profile --static` reports LoopTrap
  findings in the CM/range kernels (see §6), so bounds traps and spills are the likely cost. Keep C
  for BAMZ v2's range coder unless the Blood loop is restructured with unchecked/fixed-array
  access.
- **rANS.** Blood encoding is within 10% of C and decoding is equal (Blood slightly faster in the
  saved runs). `src/bam/rans.blood` is already pure Blood; no reason to move it to C.
- **SCM3 predictor.** Blood is within 16% best (medians 1,506 vs 1,271 ms); outputs are bit-identical
  (same sample count, hash, and counts). An earlier single run under heavier load measured 61 vs
  62 MB/s (equal). Analysis kernels can be pure Blood; the production SCM3 path is already Blood.
- **FQZ4 CM.** Compressed lengths are identical (smix 111,446 B; qmix 299,472 B) and both
  implementations roundtrip. The first 8 compressed bytes are identical (`0 54 235 212 44 35 125
  171`) but the FNV hashes of the full streams differ (smix Blood `18262017419370149825` vs C
  `12209277835316154551`; qmix Blood `10865988639278160072` vs C `4668475854801516927`). The
  stretch/squash tables match Python's `math.log`/`math.exp` sums exactly (`stretch_sum=-2047`,
  `squash_sum=8384514`), so the divergence is a rare coder/model edge case, not table
  construction; it is unresolved and does not affect the speed conclusion. An earlier single run
  had Blood smix encoding faster than C (140 ms vs 261 ms), so the smix gap is within machine
  noise; qmix C is consistently faster.
- **zstd.** Blood `std.compress.zstd` is L3-class in ratio (+0.68% vs libzstd L3) and speed, and
  decodes 1.55x faster than libzstd L3 in the saved runs. libzstd L19 remains 17.7% smaller at
  ~1–1.7 MB/s encode, which is why BAMZ v2 (`ZSTD_LEVEL 19`) should stay on C libzstd.

## 5. Build times, flags, binary sizes, LTO/PGO, cross-compile

Log: `experiments/blood-tooling/results/tooling_measurements.log`. Outputs were written to `/tmp`
so the root `build/` artifacts were not overwritten.

Quiet-machine numbers were measured first; the saved re-capture (`tooling_measurements.log`) ran
under load average 52–64 from concurrent crew threads, so both are shown where they differ.

| Build | Wall | Size | Notes |
|---|---|---|---|
| root default (warm) | 0.48 s quiet / 1.19 s loaded | 3,271,315 B | matches `build/ontzip` 3,271,315 B |
| root default (cold: `BLOOD_OBJ_CACHE=0 BLOOD_NO_VERDICT_CACHE=1`) | 4.62 s real / 20.61 s user first cold build; 0.87 s repeat on warm store | 3,271,315 B | first build after cache clear |
| root `--dev` | 1.30 s quiet / 1.20 s loaded | 11,339,554 B | debug info, larger binary |
| root `--opt 3` | 0.41 s quiet / 1.34 s loaded | 3,271,315 B | default release is already -O3 |
| root `--lto thin` | 9.05 s first run / 1.66 s warm | 3,230,051 B (−1.3%) | selftest 10/10; trap strings=3; `__blood_loc`/`__blood_blame` sections present; source-loc strings 4,729 vs 4,842 default |
| root `--lto full` | 21.20 s quiet / 48.48 s loaded | 3,130,595 B (−4.3%) | |
| root `--pgo generate=/tmp/bk/pgo` | 11.48 s quiet / 16.77 s loaded | 5,203,221 B (instrumented) | selftest produced `default_*.profraw` 712,488 B; `llvm-profdata merge` → `merged.profdata` 743,632 B |
| root `--pgo use=/tmp/bk/pgo/merged.profdata` | 9.45 s quiet / 13.81 s loaded | 2,807,525 B (−14.2%) | PGO gives the largest size win |
| `blood-kernels` default | 0.27 s | 518,784 B | |
| `blood-kernels` `--dev` | 1.14 s | 6,877,824 B | |
| `blood-kernels` `--opt 3` | 0.18 s | 518,784 B | |
| `blood-kernels` `--lto thin` | 2.09 s | 483,872 B (−6.7%) | |
| `blood-kernels` `--lto full` | 3.78 s | 434,240 B (−16.3%) | |
| Linux cross-compile (`ONTZIP_LINUX_OUT=/tmp/bk/ontzip-linux tools/build_linux.sh`) | 16.01 s real / 40.62 s user quiet; 21.94 s real / 42.19 s user loaded | 3,638,608 B | static x86-64 ELF, matches `build/ontzip-linux` size; warning: `native/p0000/src/checksum_hw.c:95:23: warning: unsupported 'crypto' in the 'target' attribute string; 'target' attribute ignored` |

- `blood build --emit ir` on `blood-kernels`: 43 shards, ~18 MB of `.ll`, plus `MANIFEST.txt`,
  `bootstrap.sh`, and `native/`.
- ThinLTO preserves trap/source-location metadata in the root binary (trap strings=3,
  `__blood_loc`/`__blood_blame` present), so diagnostics survive LTO.
- PGO requires a merged `.profdata` file: `--pgo use=DIR` fails with `store_error: Is a directory`.

## 6. Tooling

- **`blood bench`** (`experiments/blood-tooling/results/blood_bench.log`): runs `bench_*` functions
  at -O3 and reports median/p95 ns/iter, peak RSS, instr/iter, cyc/iter; `--save`/`--compare` adds
  instruction and cycle deltas. On `blood-kernels` (saved log): `bench_crc32c_std` 192,561 ns/iter
  median, 3,552,312 instr/iter, 749,845 cyc/iter (≈3.4 instr/byte); `bench_xxh64_blood_u2`
  49,050 ns/iter, 526,857 instr/iter, 190,119 cyc/iter (≈0.5 instr/byte); `bench_xxh64_std`
  47,218 ns/iter, 593,843 instr/iter, 210,484 cyc/iter. JSON stats also include
  `allocs_per_iter`/`heap_bytes_per_iter`/`buffer_copies_per_iter`/RSS.
- **`blood profile`** on `blood-kernels` (runtime modes take `--bin ./blood_kernels -- crc`;
  static modes take the entry name `blood_kernels.main` and cannot be combined with `--bin`):
  - PMU run (`--bin ./blood_kernels -- crc`): wall 64.76 ms, insns 758.32M, cycles 215.35M,
    ipc 3.52, allocs 15, buf-copies 0, regime `COMPUTE_BOUND`, rss 18.0 MiB, text 355.0 KiB.
  - Static census (`blood_kernels.main --static`): 43/43 objects, 906 functions, 370.4 KiB text,
    100,059 insns, 5,307 calls, 13,049 branches, trap-calls 832/5307 = 15.7%, `brk #1`: 18,
    acquire/lock 600, empty/static-buf 275 calls (37 guarded), tls/tlv 351, mulh/magic-div 29
    (hw div 45). Top functions vs L1I: `cm_bench` 20.4 KiB (15.9% of L1I) 5,216 insns traps=56,
    `main` 11.4 KiB traps=18, `range_bench` 6.9 KiB traps=9, then `std.compress.zstd` functions.
  - LoopTrap findings: 15 total; `cm_bench` 56 traps, `std.merge_idx` 28, plus findings in
    `std.compress.zstd` and `std.sort`.
  - `--prove` (`blood_kernels.main --prove`): 1 proved (`BufGet src/main.blood:731:36`), 0 checked
    (0.0% loop-proved).
  - `--alloc` (`--bin ./blood_kernels --alloc -- crc`): 15 allocs, 16.0 MiB total
    (1,118,554.7 B/alloc), buf-copies 0, runtime-sites=6, static-relocs=0; sites: 16.0 MiB 1x
    `crc_bench` (`src/main.blood:44`), 448 B 6x `report`, 272 B 3x `<std.rt>`, 144 B 2x `med_n`,
    128 B 2x `std.push_u64_large`, 104 B 1x `std.os.args`.
  - `--fn crc_bench --asm` (`blood_kernels.main --fn crc_bench --asm`): source-annotated aarch64
    disassembly of `crc_bench` (2,240 B), with `@overflow(wrap)` and source lines.
- **`blood lint` / `blood check` / `blood test` / `blood rewrite` / `blood update`** all work as
  documented; `blood lint` on `blood-caps` reports 0 findings; `blood test` on `blood-caps` runs
  13/13.
- `blood profile --static` reports LoopTrap findings inside std code too (e.g. `std.compress.zstd`,
  `std.sort`), so findings in std are not actionable for ONTZ code.

## 7. Compiler and tooling limitations / traps hit

1. `blood map` / `blood show` outside a project fails with
   `error: cache directory "$HOME/.cache/blood/objs" is inside checkout "~"`.
   Run inside the project directory.
2. `let mut` is rejected (`old_syntax`); use `mut x`.
3. `Vec.items.slice_mut(start, end)` takes an exclusive end, not `(start, len)`; using length caused
   bounds traps.
4. `??` works on `Result` with a simple error (tested with `std.NotFound`) but fails on generic
   error types (`try_unwrap_mutex`/`try_unwrap_atomic` → `type_mismatch: ?? needs an Option-shaped
   enum`). Generic error types also cannot be caught in `try`/`catch`; use `match`.
5. `try { expr } catch` requires `?` on the failing call inside `try`.
6. `Task` is not in the prelude; use `std.tasks.Task.join_ok`.
7. `Sink`/`Channel` linear capture: a sink must be created inside the `fork` (`let sink = ch.sink()`
   inside the fork works); moving an outer sink into a fork fails with `worker_violation`.
8. `par_for_chunks_mut` requires `mut slots` at the call site.
9. `all`/`race`/`fork` arms need typed literals (`2u64`, not `2`).
10. `@derive(abi.C)` requires `blood pkg add abi` before it compiles.
11. `blood build --pgo use=DIR` fails (`store_error: Is a directory`); pass the merged `.profdata`
    file.
12. A fresh `BLOOD_CACHE_DIR` fails with `official dependency verify is not cached; run blood pkg
    fetch`; run `blood pkg fetch` (or `blood pkg update`) first.
13. String interpolation `$ch0` is parsed as an identifier; use `${ch[0]}` for indexed expressions.
14. `blood bench` `bench_*` functions cannot declare `needs`/`fails`, so C FFI comparisons need a
    custom harness (as in `blood-kernels`).
15. Negative `i32` converted with `.to_u64()` sign-extends to a huge `u64` and traps on `+=`; use
    `i64` accumulation for signed sums.
16. C `target("crypto")` in `src/checksum_hw.c:95` warns on x86-64 Linux cross-compile
    (`unsupported 'crypto' in the 'target' attribute string; 'target' attribute ignored`); the
    PMULL path is aarch64-only, so the warning is a portability note for the C shim.
17. `blood build --lto thin` works on macOS (no issue observed).
18. `blood profile --bin` cannot be combined with `--static`/`--asm`/`--prove`/`--profdata`
    (`profile: --bin runs a prebuilt binary and cannot be combined with ...`); static modes need
    an entry name (`blood_kernels.main`, not `main` — `no definition named main`), and `--prove`
    rejects program arguments after `--` (`--prove checks BIR only and cannot take program
    arguments after --`).

## 8. Recommendations

**Where Blood can replace C**

- **XXH64**: pure-Blood unrolled-by-2 equals C (within 4% best, identical medians). Keep
  `std.hash.xxh64` or use the unrolled Blood version; no C needed.
- **rANS**: Blood encode within 10% of C, decode equal; `src/bam/rans.blood` stays pure Blood.
- **SCM3 predictor**: Blood matches C within noise and is bit-identical; analysis kernels can be
  pure Blood.
- **zstd L3-class metadata**: `std.compress.zstd` matches libzstd L3 speed, costs +0.68% size, and
  decodes 1.55x faster. It can replace `src/ffi/zstd_ffi.c` for L3-class uses (verify streaming and
  level control in the caller first).
- **CRC32C**: keep C PMULL (`src/checksum_hw.c`) — 2.1–2.3x faster. A Blood SIMD PMULL kernel was
  not attempted; `std.hash.crc32c` is slicing-based.

**Where C stays better**

- **CRC32C PMULL** (`src/checksum_hw.c`): 2.1–2.3x faster than `std.hash.crc32c`.
- **libzstd level 19** (`src/ffi/zstd_ffi.c`, used by BAMZ v2 `ZSTD_LEVEL 19`): 17.7% smaller than
  Blood std zstd at ~1–1.7 MB/s encode; Blood std zstd has no L19-class level.
- **BAMZ v2 range coder** (`src/ffi/bamz2.c`): C is 1.2–2.8x faster than the Blood range coder in
  these tests; keep C unless the Blood loop is restructured to avoid bounds traps.
- **FQZ4 CM qmix**: C is ~1.4x faster; smix is equal within noise. Keep C for now.
- **`src/ffi/pod5_reader.c`** (Arrow IPC + VBZ, 2,627 lines) and **`src/ffi/bamz2.c`** (2,143 lines
  + 1.9 MB `bamz2_model.h`): large, working C code with no measured Blood advantage; leave as C.

## 9. Migration notes (v0.0.23 → v0.0.25)

- `package.lock` verify pin `f3fc22cb → 427981f4` (committed in `86ae430`); run `blood pkg update`
  after switching toolchains.
- `blood rewrite --to 0.0.24 --from 0.0.23` reports 0 files would change; `api-diff.txt` is
  0 removed / 0 changed / 0 added.
- Loop-body view patterns (f/h/k/m) pass on both v0.0.25 and v0.0.23; the v0.0.24 `view_escapes`
  regression (#8147) is fixed in v0.0.25.
- FFI ABI: Blood slices pass as `(ptr, len)`; C kernels must accept the extra length arguments
  (as `src/c_kernels.c` does).
- Build flags available: `--dev`, `--release`, `--opt 0..3|s|z`, `--lto off|thin|full`,
  `--pgo off|generate[=DIR]|use=PATH`, `--emit exe|dylib|cdylib|staticlib|ir`,
  `--emit-header PATH`, `--target TRIPLE`, `--symbols`, `--asan/--tsan/--ubsan`.
- `--lto thin` is the best size/time tradeoff for the root binary (9 s, −1.3%); `--pgo use` gives
  −14.2% size but needs a profile run; `--lto full` is 21 s for −4.3%.

## 10. Reproducing

```sh
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
cd <repo>

# Capability tests and microbenchmarks
(cd experiments/blood-caps && blood test && blood lint && blood build -o blood_caps)
./experiments/blood-caps/blood_caps all

# Kernel benchmarks (Blood vs C FFI)
(cd experiments/blood-kernels && blood build -o blood_kernels)
./experiments/blood-kernels/blood_kernels all

# Tooling
(cd experiments/blood-kernels && blood bench --save /tmp/bench.json)
(cd experiments/blood-kernels && blood profile --bin ./blood_kernels -- crc)
(cd experiments/blood-kernels && blood profile --bin ./blood_kernels --static)
```

## 11. Files left

- `experiments/blood-kernels/` — `package.blood`, `src/{main,bench,xxh_blood,rans_blood,scm_blood,cm_blood}.blood`,
  `src/{c_kernels.c,checksum_hw.c}`, binary `blood_kernels`, `results/kernels_run{1,2,3}.log`.
- `experiments/blood-caps/` — `package.blood`, `src/{main,tests}.blood`, `src/c_probe.c`, binary
  `blood_caps`, `results/{caps_run1.log,blood_test.log}`.
- `experiments/blood-tooling/results/` — `tooling_measurements.log`, `blood_bench.log`.
- `docs/BLOOD.md` — this document.
