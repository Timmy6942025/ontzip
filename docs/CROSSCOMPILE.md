# Cross-compiling ontzip to static x86_64-unknown-linux-musl

Status: working recipe verified 2026-12-25 on macOS arm64 (Apple M4 Pro) with
Blood v0.0.25 (`~/.blood/bin/blood`) and Zig 0.17.1 (`~/.local/bin/zig`); re-verified
2026-12-29 with Blood v0.0.26 and 2026-12-30 with Blood v0.0.28.
Runtime execution of the static binary on x86-64 Linux is verified on GitHub Actions
`ubuntu-latest` via `.github/workflows/linux-verify.yml` (latest run 53137245545, 2027-01-01,
head `9b0c78a`: asset sha256 `3b53e1e7…` verified, `ELF 64-bit LSB executable, x86-64, version
1 (SYSV), statically linked, stripped`, selftest 34/34, corpus selftest OK, legacy conformance
50/50 (16 legacy, 34 current), 9 byte-exact round-trips: signal-scm3, fastq, fastq-nn, vcf,
bed, pod5, bam, bam2, signal-fst2; previous run 53097702144 verified `cc915742…` on Wave 11+12
H2i); the workflow only downloads and runs the prebuilt release binary, it does not install
Blood/Zig or compile in CI. No Docker, no external musl sysroot. Current tree (Wave 13+14 H2j
final verification on main `b2fbcf1` = Wave 14B BAMZ v6 6 MiB default block size + SME batch
worker policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e`
fixes on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; Blood v0.0.28):
`make linux` → `build/ontzip-linux` **12,054,816 B**, sha256
`3b53e1e7cbbe81cee62d8e4af1e9c807d792b35d9b00bc794ae59f85c6f9ada3` (BLOOD_CPU=x86-64-v3;
stripped static ELF, no `INTERP`/`NEEDED`; matches the Linux verification workflow and the
`linux-verify-20261230` release asset); `build/ontzip` 11,699,123 B sha256 `846289b7…`;
`blood test --timeout 120` 317/317, legacy conformance 50/50 (16 legacy, 34 current; refreshed
for `846289b7…`), full conformance matrix and red-team suites fresh on `846289b7…` (see
`docs/RESULTS.md` and `docs/REDTEAM_WAVE4.md` §13.16). The build compiles LLVM IR shards,
native C sources, and the vendored zstd 1.5.7 amalgamation (`third_party/zstd/zstd.c`).
Previous build (Wave 10 H2h final verification on main `5b95cba`; Blood v0.0.28): `make
linux` → `build/ontzip-linux` **11,903,328 B**, sha256
`2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef`; `build/ontzip` 11,533,043 B
sha256 `bf2b6537…`; `blood test --timeout 120` 304/304, legacy conformance 50/50 (refreshed
for `bf2b6537…`).
Previous build (Wave 9 H2g final verification on main `c420996` = Wave 9A FQZ10 C SMix2 kernel
+ transposed 128/64 split pipeline, Wave 9B BAMZ v6 SME decode two-worker batch policy, Wave
9C competitor baselines docs, Wave 9D Python API package, Wave 9E v1.0.0 release readiness, on
Wave 8 H2f `00d814e`; Blood v0.0.28): `make linux` → `build/ontzip-linux` **11,817,248 B**,
sha256 `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52` (matches Linux
verification run 53027258651); `build/ontzip` 11,466,707 B sha256 `79bc926c…`; `blood test
--timeout 120` 300/300, legacy conformance 50/50 (16 legacy, 34 current; refreshed for
`79bc926c…`).
Previous build (Wave 8 H2f final verification on main `caa61a3` + H2f fix `f201204` = Wave 8A2
FST2 C decode kernel + Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C
H2e + Wave 8R; Blood v0.0.28): `make linux` → `build/ontzip-linux` **11,782,048 B**, sha256
`095e280108643e3a70650e719a918e4dc78c049b384b5bcc96b9d1894457dc1e` (BLOOD_CPU=x86-64-v3;
stripped static ELF, no `INTERP`/`NEEDED`; matches Linux verification run 52886454198);
`build/ontzip` 11,416,851 B sha256 `fd59bc10…`; `blood test --timeout 120` 299/299, legacy
conformance 50/50 (16 legacy, 34 current; refreshed for `fd59bc10…`). H2f fix (`f201204`,
`src/ffi/bamz2.c`): non-SME hosts load the BAMZ v4 decode model for v4 payloads (the pre-H2f
binary `97b5583b…` failed legacy `bamz4` with `CodecError.ChecksumMismatch` on x86-64 Linux,
run 52885828860).
Previous build (Wave 7C H2e verification on main `428fc7e`, rebased onto `b9e9c2f` = Wave 8R
docs on `6379e87` code; Blood v0.0.28): on `428fc7e`, `make linux` → `build/ontzip-linux`
**11,699,040 B**, sha256
`65082148ce386926b2794580d45818597cfa35685e01b8872a1f2e32ef7054be` (BLOOD_CPU=x86-64-v3;
stripped static ELF, no `INTERP`/`NEEDED`; superseded on x86-64 after it failed 8/49 legacy
fixtures; fixed in `6379e87`). On rebased `6379e87` (Wave 8R x86-64 scalar SCM/SF decode
fixes; macOS build byte-identical `8494d77e…`), `make linux` → `build/ontzip-linux`
**11,700,128 B**, sha256
`b28835907dab49cad607282821ee9c1e8628bfe8bdfa6e2a749161418a0e3457` (matches Linux
verification run 52866886525; 177 LLVM IR shards, 52 native C sources).
Previous build (Blood v0.0.26, 2026-12-30, Wave 7C on `13f6794` + ONTC cross-member CRAM
recipe): `build/ontzip-linux` **11,681,008 B**, sha256
`d3791f60cca0fcb27c5a9e262930b00276ae1d2c99b89b84c618018ca4312647`. Previous build (Wave 6
H2d final verification on `f4d7613` = Wave 6 + Wave 7A, Blood v0.0.26): `build/ontzip-linux`
11,572,696 B, sha256 `019cbbab3e05395d48b6ff1a123cd13790ae339fbf5daa3e1d5b33c9d9d5cb6a`.
Previous build (Blood v0.0.26 upgrade on `88c67fb`): `build/ontzip-linux` 11,528,344 B, sha256
`a0bd169e42d8c747addd07a9c58e325a24bb2cdb0df39cf3471ee14d90ba3340` (176 LLVM IR shards, 43
native C sources). Previous Blood v0.0.25 build of the same tree: `build/ontzip-linux`
11,639,248 B, sha256
`d6219ce9039ad14efcf0d1364df7ae6aef80c940585b5b34d4f72770ff7ad97f`. Historical Wave 5B
record measured on Blood v0.0.25 (`6a2cf23`, rebased onto Wave 5C/5D/5F/5G/H2a):
`build/ontzip-linux` 10,284,304 B, sha256
`d7f5c97c5e2e49f959a5b26ae25081ccf23014bf210789ccd850eb6febae8ccc` (170 LLVM IR shards, 42
native C sources).

## Quick start

From `~/ontzip`:

```sh
tools/build_linux.sh                 # x86-64-v3 (AVX2, Blood's x86-64 default)
BLOOD_CPU=generic tools/build_linux.sh   # baseline x86-64 (portable, no AVX2)
```

Output: `build/ontzip-linux` — `ELF 64-bit LSB executable, x86-64, statically
linked`. The script resolves the repo root from its own path, so it also works
from any cwd. Optional first argument: a package directory (default: repo root),
useful for experiments:

```sh
tools/build_linux.sh experiments/crosscompile/rich
```

Makefile integration (spine owns `Makefile`; already wired):

```make
.PHONY: linux
linux:
	tools/build_linux.sh
```

`make linux` and `BLOOD_CPU=generic make linux` both work from the repo root.

Environment knobs: `BLOOD_CPU=x86-64-v3|generic`, `JOBS=N`,
`ONTZIP_LINUX_OUT=path`, `ONTZIP_LINUX_KEEP_SYMBOLS=1`,
`ONTZIP_LINUX_LDFLAGS="..."`, `BLOOD=path`, `ZIG=path`.

## Canonical recipe (what `tools/build_linux.sh` does)

1. Emit target-specific LLVM IR shards (no link, no sysroot needed):

   ```sh
   BLOOD_CPU=x86-64-v3 blood build --target x86_64-unknown-linux-musl --emit ir -o "$IR_DIR"
   ```

   This writes `NNNN-*.ll` shards, `MANIFEST.txt`, `bootstrap.sh`, and copies
   native C sources/headers under `native/` (`native-src:` lines in
   `MANIFEST.txt`). The shards carry
   `target triple = "x86_64-unknown-linux-musl"` and the x86-64 datalayout.

2. Compile every shard listed in `MANIFEST.txt` with `zig cc`:

   ```sh
   zig cc -target x86_64-linux-musl -mcpu=x86_64_v3 -O3 \
     -ffp-contract=off -Wno-override-module \
     -ffunction-sections -fdata-sections -faddrsig -fPIC \
     -c "$IR_DIR/0004-entry.ll" -o "$OBJ_DIR/0004-entry.o"
   ```

   (The script runs these in parallel with `xargs -P "$JOBS"`.)

3. Compile native C sources from `MANIFEST.txt` (`native-src: <path> <size> <hash>`)
   using the preceding `native-cflags:` line, translated for `zig cc`:

   - `-march=x86-64-v3` → `-mcpu=x86_64_v3`
   - `--target=x86_64-unknown-linux-musl` → `-target x86_64-linux-musl`
   - keep `-I...`, `-D...`, `-O3`, etc.

   Run `zig cc` from `$IR_DIR`: `native-cflags` contains paths relative to the
   IR directory (for example `-Inative/inc-0000` for `include_dirs`), and
   `native-src` paths are relative too. The script also appends
   `-I$ROOT/third_party/zstd` so `src/ffi/pod5_reader.c` finds `<zstd.h>` even
   on a Linux host without `/opt/homebrew/include`.

3b. Compile the vendored zstd amalgamation when present
   (`third_party/zstd/zstd.c`, zstd 1.5.7):

   ```sh
   zig cc -O3 -mcpu=x86_64_v3 -target x86_64-linux-musl \
     -ffunction-sections -fdata-sections -I"$ROOT/third_party/zstd" \
     -c "$ROOT/third_party/zstd/zstd.c" -o "$OBJ_DIR/zstd.o"
   ```

   This provides `ZSTD_*` for `pod5_reader.c`; no `-lzstd` is passed on Linux
   (`Link.libs`/`ld_flags` are not serialized into `MANIFEST.txt`).

4. Link statically against zig's bundled musl libc:

   ```sh
   zig cc -target x86_64-linux-musl -mcpu=x86_64_v3 -O3 -static \
     -Wl,--gc-sections -Wl,--build-id=none -Wl,-z,relro,-z,now -Wl,-s \
     -lm -pthread "$OBJ_DIR"/*.o -o build/ontzip-linux
   ```

   `-Wl,-s` strips (matching `blood build`); set `ONTZIP_LINUX_KEEP_SYMBOLS=1`
   to keep debug info. The first link builds musl from source (~12 s, cached in
   `~/.cache/zig`); later links take ~0.1–0.3 s.

`zig cc` ships musl as source plus pre-generated headers under
`~/.local/zig/zig-aarch64-macos-0.17.1/lib/libc/`; it builds `libc.a` and the
CRT objects for the target itself. Nothing else is required.

## Verification

`tools/build_linux.sh` checks `file` output and, when `objdump` exists, that
`objdump -p` has no `INTERP` or `NEEDED` entries. Manual checks used:

```sh
file build/ontzip-linux
# ELF 64-bit LSB executable, x86-64, version 1 (SYSV), statically linked, stripped

objdump -p build/ontzip-linux | grep -E 'INTERP|NEEDED'   # no output
objdump -p build/ontzip-linux | sed -n '/Dynamic Section/,$p'  # empty
strings -a build/ontzip-linux | grep -E 'ld-musl|ld-linux|/lib/ld|GLIBC'  # no output
```

ELF header parsed with Python (`struct`): `e_type=2` (`ET_EXEC`),
`e_machine=62` (`EM_X86_64`), 9 program headers, no `PT_INTERP` (3), no
`PT_DYNAMIC` (2). Unstripped build (`ONTZIP_LINUX_KEEP_SYMBOLS=1`) has symbols
`_start`, `_start_c`, `main`, `__libc_start_main`; entry disassembly is the
musl `_start` sequence (`xor %rbp,%rbp; mov %rsp,%rdi; ...`). For the real
root binary the unstripped build also has `pod5_open`, `ZSTD_compress`,
`ZSTD_decompress` (198 defined `ZSTD_*` symbols), and `nm -u` shows no
undefined `ZSTD_*` (only `_DYNAMIC`).

Runtime execution is not possible on this macOS host: there is no
`qemu-x86_64` (only `qemu-system-x86_64`), and the Docker daemon is not
reachable for this user. It is verified on GitHub Actions `ubuntu-latest`
(x86_64) by `.github/workflows/linux-verify.yml` (Wave 8R, user-approved as
the single workflow in the repo): the workflow downloads the prebuilt
`ontzip-linux` asset from the GitHub prerelease `linux-verify-20261230`,
verifies its sha256, and runs it without installing Blood/Zig or compiling.

- Run `53097702144` (2027-01-01, Wave 11+12 H2i final verification build, head `dba7c88`,
  https://github.com/Timmy6942025/ontzip/actions/runs/53097702144): asset
  `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e` OK, `file`: `ELF 64-bit
  LSB executable, x86-64, version 1 (SYSV), statically linked, stripped`, `selftest` **34/34**,
  `corpus selftest` OK, legacy conformance **50/50** (16 legacy, 34 current), and byte-exact
  `enc`/`verify`/`dec` round-trips for `signal-scm3`, `fastq`, `fastq-nn`, `vcf`, `bed`, `pod5`,
  `bam --ref`, `bam2 --ref`, and `signal-fst2` (created 06:00:04Z, completed 06:00:22Z).
- Run `53068715636` (2027-01-01, https://github.com/Timmy6942025/ontzip/actions/runs/53068715636):
  asset `2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef` OK, `file`: `ELF
  64-bit LSB executable, x86-64, version 1 (SYSV), statically linked, stripped`, `selftest`
  **34/34**, `corpus selftest` OK, legacy conformance **50/50** (16 legacy, 34 current), and
  byte-exact `enc`/`verify`/`dec` round-trips for `signal-scm3`, `fastq`, `fastq-nn`, `vcf`,
  `bed`, `pod5`, `bam --ref`, `bam2 --ref`, and `signal-fst2`.
- Run `53027258651` (2026-12-31, https://github.com/Timmy6942025/ontzip/actions/runs/53027258651):
  asset `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52` OK, `file`: `ELF
  64-bit LSB executable, x86-64, version 1 (SYSV), statically linked, stripped`, `selftest`
  **34/34**, `corpus selftest` OK, legacy conformance **50/50** (16 legacy, 34 current), and
  byte-exact `enc`/`verify`/`dec` round-trips for `signal-scm3`, `fastq`, `fastq-nn`, `vcf`,
  `bed`, `pod5`, `bam`, `bam2 --ref`, and `signal-fst2`.
- Run `52886454198` (2026-12-31, Wave 8 H2f build, https://github.com/Timmy6942025/ontzip/actions/runs/52886454198):
  asset `095e280108643e3a70650e719a918e4dc78c049b384b5bcc96b9d1894457dc1e` OK, `file`: `ELF
  64-bit LSB executable, x86-64, version 1 (SYSV), statically linked, stripped`, `selftest`
  **34/34**, `corpus selftest` OK, legacy conformance **50/50** (16 legacy, 34 current), and
  byte-exact `enc`/`verify`/`dec` round-trips for `signal-scm3`, `fastq`, `fastq-nn`, `vcf`,
  `bed`, `pod5`, `bam`, `bam2 --ref`, and `signal-fst2`.
- Run `52885828860` (2026-12-31) failed legacy `bamz4` on x86-64 (`CodecError.ChecksumMismatch`
  in `dec_1t`/`dec_4t`/`verify`, 49/50) on the pre-fix Wave 8 binary `97b5583b…`: on non-SME
  hosts `bamz2_container_decode` used the v5 quality model for BAMZ v4 payloads (only the SME
  batch worker reloaded the v4 model). Fixed in `f201204` (`src/ffi/bamz2.c`); the rebuilt
  binary `095e2801…` passes 50/50 in run 52886454198.
- Run `52866886525` (2026-12-31, https://github.com/Timmy6942025/ontzip/actions/runs/52866886525):
  asset `b28835907dab49cad607282821ee9c1e8628bfe8bdfa6e2a749161418a0e3457` OK, `file`: `ELF
  64-bit LSB executable, x86-64, version 1 (SYSV), statically linked, stripped`, `selftest`
  **34/34**, `corpus selftest` OK, legacy conformance **49/49** (15 legacy, 34 current), and
  byte-exact `enc`/`verify`/`dec` round-trips for `signal-scm3`, `fastq`, `fastq-nn`, `vcf`,
  `bed`, `pod5`, and `bam --ref`.
- Run `52817184646` (first attempt, 2026-12-30) failed 8/49 legacy fixtures on x86-64 (`scm2`,
  `scm3`, `pod5_scm3`, `sf2`, `sf2_pod5`, `sf2_pod5_v1`, `sf3`, `sf3_pod5`). The cause was in
  the scalar (non-NEON) fallbacks: `scm3_scalar_group_n`/`scm3_scalar_state_group` in
  `src/ffi/scm_kernel.c` processed duplicated 4-lane group indices more than once, and scalar
  `mlp_probs` in `src/ffi/sf_codec.c` never reset `r` before the exp/sum loop and summed in a
  different order than the NEON reduction. Fixed in commit `6379e87`; the macOS arm64 build
  (`8494d77e…`, NEON path untouched) is byte-identical to before the fix and passes the same
  suites, and the Linux binary was rebuilt (`b2883590…`, 11,700,128 B).

Final-tree checks (2027-01-01, Wave 11+12 H2i on main `6d85ab1` = Wave 12A ONTC DNA-CM block
codec on Wave 11B/Wave 12B `6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8` / Wave 10
H2h `3ecd996`; Blood v0.0.28): `make linux` ok, `build/ontzip-linux` **12,048,096 B**, sha256
`cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`, static x86-64 ELF stripped
(`file`: `ELF 64-bit LSB executable, x86-64, version 1 (SYSV), statically linked, stripped`),
no `INTERP`/`NEEDED`, BLOOD_CPU=x86-64-v3 (matches run 53097702144); macOS build `build/ontzip`
11,666,019 B sha256
`999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`. H2i conformance and
red-team suites were run fresh on the macOS build `999bfd1d…` (see `docs/RESULTS.md` and
`docs/REDTEAM_WAVE4.md` §13.14). Previous final-tree checks (2027-01-01, Wave 10 H2h on main
`5b95cba`; Blood v0.0.28): `make linux` ok, `build/ontzip-linux` **11,903,328 B**, sha256
`2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef` (matches run 53068715636);
macOS build `build/ontzip` 11,533,043 B sha256 `bf2b6537…`; H2h conformance and red-team
suites fresh on `bf2b6537…` (§13.12). Earlier final-tree checks (2026-12-31, Wave 9 H2g on
main `c420996` = Wave 9A FQZ10 C SMix2 kernel +
transposed 128/64 split pipeline, Wave 9B BAMZ v6 SME decode two-worker batch policy, Wave 9C
competitor baselines docs, Wave 9D Python API package, Wave 9E v1.0.0 release readiness, on
Wave 8 H2f `00d814e`; Blood v0.0.28): `make linux` ok, `build/ontzip-linux` **11,817,248 B**,
sha256 `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`, static x86-64 ELF
stripped (`file`: `ELF 64-bit LSB executable, x86-64, version 1 (SYSV), statically linked,
stripped`), no `INTERP`/`NEEDED`, BLOOD_CPU=x86-64-v3 (matches run 53027258651); macOS build
`build/ontzip` 11,466,707 B sha256
`79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`. H2g conformance and
red-team suites were run fresh on the macOS build `79bc926c…` (68 experiments / 129 entries,
0 failures, 31 skipped, 1,909/1,909 edge-case checks, 66/66 extra checks; red-team 0 serious;
see `docs/REDTEAM_WAVE4.md` §13.11). Previous final-tree checks (2026-12-31, Wave 8 H2f on main
`caa61a3` + `f201204` = Wave 8A2 FST2 C decode kernel + Wave 8B + Wave 8E + Wave 8F + Wave 8C +
Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood v0.0.28): `make linux` ok,
`build/ontzip-linux` **11,782,048 B**, sha256
`095e280108643e3a70650e719a918e4dc78c049b384b5bcc96b9d1894457dc1e`, static x86-64 ELF
stripped, no `INTERP`/`NEEDED`, BLOOD_CPU=x86-64-v3 (matches run 52886454198); macOS build
`build/ontzip` 11,416,851 B sha256
`fd59bc10c94a525dec5eeaaa291aaa54a49bce8cc8bf351cdabd0930ead345fc`. H2f conformance and
red-team suites were run fresh on the macOS build `fd59bc10…` (67 experiments / 128 entries,
0 failures, 14 skipped; red-team 0 serious; see `docs/REDTEAM_WAVE4.md` §13.10). Previous
final-tree checks (2026-12-30/31, Wave 7C H2e on main `428fc7e` = Blood v0.0.28 upgrade on
base main `ec03fac`, rebased onto `b9e9c2f` = Wave 8R docs on `6379e87` code): `make linux`
ok, `build/ontzip-linux` **11,699,040 B**, sha256
`65082148ce386926b2794580d45818597cfa35685e01b8872a1f2e32ef7054be` on `428fc7e` (superseded
on x86-64 after it failed 8/49 legacy fixtures; fixed in `6379e87`), static x86-64 ELF
stripped (`file`: `ELF 64-bit LSB executable, x86-64, version 1 (SYSV), statically linked,
stripped`), no `INTERP`/`NEEDED`, built with BLOOD_CPU=x86-64-v3 (177 LLVM IR shards, 52
native C sources, vendored zstd 1.5.7; 58.4 s real / 102.6 s user / 15.2 s sys). On rebased
`6379e87` (Wave 8R x86-64 scalar SCM/SF decode fixes; macOS build byte-identical
`8494d77e…`) `make linux` gives **11,700,128 B**, sha256
`b28835907dab49cad607282821ee9c1e8628bfe8bdfa6e2a749161418a0e3457` (matches the Linux
verification workflow). H2e conformance and red-team suites were run fresh on the macOS build
`8494d77e…` (125/125 entries, 0 failures, 14 skipped, 34/34 key-size checks match; red-team 0
serious; see `docs/REDTEAM_WAVE4.md` §13.8). Previous build (Blood v0.0.26, Wave 7C on `13f6794`):
`build/ontzip-linux` 11,681,008 B, sha256
`d3791f60cca0fcb27c5a9e262930b00276ae1d2c99b89b84c618018ca4312647`. Previous build (Wave 6
H2d final verification on `f4d7613` = Wave 6 + Wave 7A, Blood v0.0.26): `build/ontzip-linux`
11,572,696 B, sha256 `019cbbab3e05395d48b6ff1a123cd13790ae339fbf5daa3e1d5b33c9d9d5cb6a`.
Previous Blood v0.0.26 upgrade build on `88c67fb`: `build/ontzip-linux` 11,528,344 B, sha256
`a0bd169e42d8c747addd07a9c58e325a24bb2cdb0df39cf3471ee14d90ba3340`. Previous Blood v0.0.25 build of the
same tree: `build/ontzip-linux` 11,639,248 B, sha256
`d6219ce9039ad14efcf0d1364df7ae6aef80c940585b5b34d4f72770ff7ad97f`. Historical Wave 5B
checks measured on Blood v0.0.25 (`6a2cf23`, rebased onto Wave 5C/5D/5F/5G/H2a):
`build/ontzip-linux` 10,284,304 B, sha256
`d7f5c97c5e2e49f959a5b26ae25081ccf23014bf210789ccd850eb6febae8ccc`, static x86-64 ELF stripped,
no `INTERP`/`NEEDED`, built with BLOOD_CPU=x86-64-v3. Runtime execution on x86-64 Linux is
verified via GitHub Actions run 53027258651 on the final build `4d847616…` (see the
runtime-verification notes above); local `qemu-x86_64`/Docker remain unavailable on the macOS
host. Previous build (Blood v0.0.28
upgrade on base main `ec03fac`, 2026-12-30): `build/ontzip-linux` 11,699,040 B, sha256
`65082148ce386926b2794580d45818597cfa35685e01b8872a1f2e32ef7054be` (superseded).

## Measured results (2026-12-25/26)

| Package | Shards | Native C | BLOOD_CPU | Output bytes | Time |
|---|---:|---:|---|---:|---:|
| `experiments/crosscompile/hello` | 32 | — | x86-64-v3 | 114,000 | 2.4 s |
| `experiments/crosscompile/hello` | 32 | — | generic | 111,808 | 2.4 s |
| root `ontzip` (hello `main` before spine wired CLI) | 32 | — | x86-64-v3 | 114,000 | 2.5 s |
| root `ontzip` (hello `main` before spine wired CLI) | 32 | — | generic | 111,808 | 2.5 s |
| `experiments/crosscompile` (FFI probe, `include_dirs` + `c_flags`) | 33 | 1 (`shim.c`) | x86-64-v3 | 123,520 | 2.5 s |
| `experiments/crosscompile/rich` (threads/Fs/hash/f64) | 44 | — | x86-64-v3 | 447,560 | 2.6 s |
| `experiments/crosscompile/rich` (threads/Fs/hash/f64) | 44 | — | generic | 464,344 | 2.6 s |
| `experiments/crosscompile/rich` with `KEEP_SYMBOLS=1` | 44 | — | x86-64-v3 | 2,084,968 | 2.6 s |
| `experiments/crosscompile/pod5probe` (`pod5_reader.c` + vendored zstd) | 32 | 2 (`pod5_reader.c`, `zstd.c`) | x86-64-v3 | 620,224 | 8.5 s |
| `experiments/crosscompile/pod5probe` (`pod5_reader.c` + vendored zstd) | 32 | 2 (`pod5_reader.c`, `zstd.c`) | generic | 649,680 | 8.5 s |
| `experiments/crosscompile/pod5probe` with `KEEP_SYMBOLS=1` | 32 | 2 | x86-64-v3 | 5,779,696 | 8.5 s |
| **root `ontzip`** (real CLI, `pod5_reader.c` + vendored zstd) | 47 | 2 (`pod5_reader.c`, `zstd.c`) | x86-64-v3 | **1,120,656** | 9.6 s |
| **root `ontzip`** (real CLI, `pod5_reader.c` + vendored zstd) | 47 | 2 (`pod5_reader.c`, `zstd.c`) | generic | **1,170,320** | 9.6 s |
| **root `ontzip`** with `KEEP_SYMBOLS=1` | 47 | 2 | x86-64-v3 | 6,491,976 | 9.6 s |

All outputs: `ELF 64-bit LSB executable, x86-64, version 1 (SYSV), statically
linked, stripped` (except the symbols build: `with debug_info, not stripped`).

Final tree (2026-12-31, Wave 9 H2g on main `c420996` = Wave 9A FQZ10 C SMix2 kernel +
transposed 128/64 split pipeline, Wave 9B BAMZ v6 SME decode two-worker batch policy, Wave 9C
competitor baselines docs, Wave 9D Python API package, Wave 9E v1.0.0 release readiness, on
Wave 8 H2f `00d814e`): `make linux` → `build/ontzip-linux` **11,817,248 B**, sha256
`4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`, BLOOD_CPU=x86-64-v3,
static x86-64 ELF stripped, no `INTERP`/`NEEDED` (runtime verified on GitHub Actions run
53027258651, 2026-12-31: asset sha256 verified, selftest 34/34, corpus selftest OK, legacy
conformance 50/50, 9 byte-exact round-trips). Previous final tree (2026-12-31, Wave 8 H2f on
main `caa61a3` + `f201204` = Wave 8A2 FST2 C decode kernel + Wave 8B + Wave 8E + Wave 8F +
Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R): `make linux` →
`build/ontzip-linux` **11,782,048 B**, sha256
`095e280108643e3a70650e719a918e4dc78c049b384b5bcc96b9d1894457dc1e`, BLOOD_CPU=x86-64-v3,
static x86-64 ELF stripped, no `INTERP`/`NEEDED` (runtime verified on GitHub Actions run
52886454198, 2026-12-31: asset sha256 verified, selftest 34/34, corpus selftest OK, legacy
conformance 50/50, 9 byte-exact round-trips). Previous final tree (2026-12-30, Wave 7C H2e on
main `428fc7e` = Blood v0.0.28 upgrade on base main
`ec03fac`, rebased onto `b9e9c2f` = Wave 8R docs on `6379e87` code): `make linux` →
`build/ontzip-linux` **11,699,040 B**, sha256
`65082148ce386926b2794580d45818597cfa35685e01b8872a1f2e32ef7054be` on `428fc7e` (superseded
on x86-64 after it failed 8/49 legacy fixtures; fixed in `6379e87`), BLOOD_CPU=x86-64-v3,
177 LLVM IR shards + 52 native C sources + vendored zstd 1.5.7 amalgamation (`make linux`
58.4 s real / 102.6 s user / 15.2 s sys). On rebased `6379e87` (Wave 8R x86-64 scalar SCM/SF
decode fixes): `build/ontzip-linux` **11,700,128 B**, sha256
`b28835907dab49cad607282821ee9c1e8628bfe8bdfa6e2a749161418a0e3457` (macOS build byte-identical
`8494d77e…`; runtime verified on GitHub Actions run 52866886525, 2026-12-31: asset sha256
verified, selftest 34/34, corpus selftest OK, legacy conformance 49/49, 7 byte-exact
round-trips). Previous build (Blood v0.0.26, Wave 7C on `13f6794`): `build/ontzip-linux`
11,681,008 B, sha256
`d3791f60cca0fcb27c5a9e262930b00276ae1d2c99b89b84c618018ca4312647`. Previous build (Wave 6
H2d final verification on `f4d7613` = Wave 6 + Wave 7A, Blood v0.0.26):
`make linux` → `build/ontzip-linux` 11,572,696 B, sha256
`019cbbab3e05395d48b6ff1a123cd13790ae339fbf5daa3e1d5b33c9d9d5cb6a`, 178 LLVM IR shards + 43
native C sources. Previous Blood v0.0.26 upgrade build on `88c67fb`:
`build/ontzip-linux` 11,528,344 B, sha256
`a0bd169e42d8c747addd07a9c58e325a24bb2cdb0df39cf3471ee14d90ba3340` (176 LLVM IR shards + 43
native C sources; `make linux` 54.3 s real / 97.6 s user / 13.4 s sys on the shared host).
Previous Blood v0.0.25 build of
the same tree: `build/ontzip-linux` 11,639,248 B, sha256
`d6219ce9039ad14efcf0d1364df7ae6aef80c940585b5b34d4f72770ff7ad97f`. Historical Wave 5B
record measured on Blood v0.0.25 (`6a2cf23`, rebased onto Wave 5C/5D/5F/5G/H2a; includes
Wave 5F lab-readiness fixes, the Wave 5C FQZ9 split-pipeline speedup, the Wave 5D SF v3 speedup
and the Wave 5B BAMZ v4 SME/batch speedup):
`make linux` → `build/ontzip-linux` **10,284,304 B**, sha256
`d7f5c97c5e2e49f959a5b26ae25081ccf23014bf210789ccd850eb6febae8ccc`, BLOOD_CPU=x86-64-v3,
170 LLVM IR shards + 42 native C sources + vendored zstd 1.5.7 amalgamation.
The earlier root rows above are from the 2026-12-25/26 builds and are kept as history.

## Gotchas and rejected alternatives

### CPU must match between Blood and zig cc

Blood's default x86-64 CPU is `x86-64-v3`. Its IR for `std.kl_eval32` contains
`llvm.x86.avx2.pshuf.b` and 32-byte vector ops. Compiling that IR with
`-mcpu=baseline`, `-mcpu=x86_64`, or `-mcpu=x86_64_v2` crashes LLVM:

```
fatal error: error in backend: Do not know how to split the result of this operator!
```

With `BLOOD_CPU=generic`, Blood emits generic IR (no AVX2 `pshuf` intrinsic)
that compiles cleanly with `-mcpu=baseline`. Therefore:

- `BLOOD_CPU=x86-64-v3` → zig `-mcpu=x86_64_v3` (default)
- `BLOOD_CPU=generic` → zig `-mcpu=baseline`

Do not mix them.

### zig cc flag spelling

- Use `-mcpu=x86_64_v3` (underscore), not `-march=x86-64-v3`: `zig cc
  -march=x86-64-v3` fails with `info: available CPUs for architecture 'x86_64'`
  and exit 1.
- Use `-target x86_64-linux-musl`, not `--target=x86_64-unknown-linux-musl`:
  zig rejects the latter with `error: unable to parse target query
  'x86_64-unknown-linux-musl': UnknownOperatingSystem`.
- Do not pass `--` before the `.ll` file: zig cc rejects it with
  `error: unknown clang option: "--"`.

### Native C sources and headers

- `MANIFEST.txt` lists `native-cflags:` and `native-src:` lines; blood copies
  the C sources and `include_dirs` headers into the IR directory. Compile from
  the IR directory so relative `-I` paths resolve.
- `Link.libs` and `Link.ld_flags` are **not** serialized into `MANIFEST.txt`.
  `tools/build_linux.sh` always links `-lm -pthread` (harmless with musl). For
  any other library, pass `ONTZIP_LINUX_LDFLAGS`, e.g.
  `ONTZIP_LINUX_LDFLAGS="-L/path/to/lib -lfoo"`.
- **zstd:** `src/ffi/pod5_reader.c` includes `<zstd.h>` and calls
  `ZSTD_decompress`, `ZSTD_isError`, `ZSTD_getErrorName`, `ZSTD_compressBound`,
  `ZSTD_compress`. zstd 1.5.7 is vendored as a single-file amalgamation in
  `third_party/zstd/` (`zstd.c`, `zstd.h`, `zstd_errors.h`, `LICENSE`;
  provenance in `third_party/zstd/README.md`). `tools/build_linux.sh` compiles
  `third_party/zstd/zstd.c` automatically when present and adds
  `-I$ROOT/third_party/zstd` to native C compile flags, so no x86_64-linux-musl
  `libzstd` is needed and no `-lzstd` is passed on Linux. The root
  `package.blood` still lists `c_flags: ["-I/opt/homebrew/include"]`,
  `libs: ["zstd"]`, `ld_flags: ["-L/opt/homebrew/lib"]` for the native macOS
  build; `libs`/`ld_flags` are ignored by the cross-build script and the
  vendored object supplies `ZSTD_*`.

### Blood's own `--target` link path (recipe A) — tested, not used

`blood build --target x86_64-unknown-linux-musl` fails before linking:

```
missing musl CRT or static libc for x86_64-unknown-linux-musl: install musl-dev
(Debian/Ubuntu) or set BLOOD_MUSL_SYSROOT to a musl sysroot containing
usr/lib/x86_64-linux-musl/crt1.o and libc.a
```

`--target x86_64-unknown-linux-gnu` fails linking (`cannot open Scrt1.o`,
`unable to find library -lm`, ...).

Zig's musl tree is source-only (no prebuilt `crt1.o`/`crti.o`/`crtn.o`/`libc.a`;
`bits/alltypes.h` and `bits/syscall.h` are generated by zig at compile time).
A sysroot can be hand-assembled from zig's headers
(`lib/libc/include/{generic-musl,x86_64-linux-musl,any-linux-any}`), the
`libc.a`/`crt1.o` that appear in `~/.cache/zig/o/<hash>/` after a zig cc link,
dummy `crti.o`/`crtn.o`, and empty `libm.a`/`libpthread.a`. With a `BLOOD_CC`
wrapper that translates `-march=x86-64-v3` → `-mcpu=x86_64_v3`,
`--target=x86_64-unknown-linux-musl` → `-target x86_64-linux-musl`, drops
`--`, and strips `-Wl,--push-state`, `-Wl,--pop-state`, and
`-Wl,-z,nopack-relative-relocs` (zig's linker arg parser rejects them:
`error: unsupported linker arg: --push-state`, `error: unsupported linker
extension flag: -z nopack-relative-relocs`), this produced a 101,320-byte
static stripped ELF. It was rejected as the default because the sysroot
depends on zig cache hash paths, dummy CRT objects, and flag stripping. The
IR + `zig cc` recipe needs none of that.

### Native IR (recipe C) — rejected

`blood build --emit ir` without `--target` emits `aarch64-apple-darwin` IR.
Compiling those shards with `zig cc -target x86_64-linux-musl` warns
`'apple-m1' is not a recognized processor for this target (ignoring
processor)` and `overriding the module target triple`; the datalayout/triple
mismatch makes the result untrustworthy. Always emit IR with
`--target x86_64-unknown-linux-musl`.
