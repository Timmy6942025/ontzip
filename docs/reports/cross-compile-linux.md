# Cross-compile: static x86_64-linux-musl via zig cc

## Outcome

Working, self-contained recipe and script for `make linux`:

- `tools/build_linux.sh` (new, executable): emits target-specific LLVM IR with
  `blood build --target x86_64-unknown-linux-musl --emit ir`, compiles every
  shard + native C source with `zig cc -target x86_64-linux-musl`, compiles the
  vendored zstd amalgamation (`third_party/zstd/zstd.c`) and adds
  `-I$ROOT/third_party/zstd` to native C flags, links `-static` against zig's
  bundled musl, verifies `file` + no `INTERP`/`NEEDED`, cleans its temp dir,
  and writes `build/ontzip-linux`.
- `third_party/zstd/` (new): zstd 1.5.7 single-file amalgamation (`zstd.c`
  2,174,920 B, `zstd.h`, `zstd_errors.h`, `LICENSE`, `README.md` provenance).
- `docs/CROSSCOMPILE.md` (new): exact recipe, verification, gotchas, rejected
  alternatives.
- Handoff for spine: `docs/crosscompile/README.md`.
- Test fixtures: `experiments/crosscompile/{hello,rich,dummy,broken,pod5probe}`
  and the FFI probe at `experiments/crosscompile/{package.blood,main.blood,shim.c,inc/probe.h}`.

### Canonical recipe (recipe B)

```sh
BLOOD_CPU=x86-64-v3 blood build --target x86_64-unknown-linux-musl --emit ir -o "$IR_DIR"
# for each shard listed in $IR_DIR/MANIFEST.txt:
zig cc -target x86_64-linux-musl -mcpu=x86_64_v3 -O3 \
  -ffp-contract=off -Wno-override-module \
  -ffunction-sections -fdata-sections -faddrsig -fPIC \
  -c "$IR_DIR/0004-entry.ll" -o "$OBJ_DIR/0004-entry.o"
# native C from MANIFEST native-src/native-cflags, run from $IR_DIR:
zig cc -O3 -mcpu=x86_64_v3 -target x86_64-linux-musl -Inative/inc-0000 \
  -I"$ROOT/third_party/zstd" -c native/p0000/shim.c -o "$OBJ_DIR/native-0001.o"
# vendored zstd (when third_party/zstd/zstd.c exists):
zig cc -O3 -mcpu=x86_64_v3 -target x86_64-linux-musl \
  -ffunction-sections -fdata-sections -I"$ROOT/third_party/zstd" \
  -c "$ROOT/third_party/zstd/zstd.c" -o "$OBJ_DIR/zstd.o"
# link:
zig cc -target x86_64-linux-musl -mcpu=x86_64_v3 -O3 -static \
  -Wl,--gc-sections -Wl,--build-id=none -Wl,-z,relro,-z,now -Wl,-s \
  -lm -pthread "$OBJ_DIR"/*.o -o build/ontzip-linux
```

`BLOOD_CPU=generic` switches Blood to generic IR and zig to `-mcpu=baseline`
(portable, no AVX2). Default is `x86-64-v3` (Blood's x86-64 default).

### Measured results (2026-12-25, macOS arm64, Blood v0.0.23, zig 0.17.1)

| Package | Shards | Native C | BLOOD_CPU | Output bytes | Time |
|---|---:|---:|---|---:|---:|
| `experiments/crosscompile/hello` | 32 | — | x86-64-v3 | 114,000 | 2.4 s |
| `experiments/crosscompile/hello` | 32 | — | generic | 111,808 | 2.4 s |
| root `ontzip` (hello `main` before spine wired CLI) | 32 | — | x86-64-v3 | 114,000 | 2.5 s |
| root `ontzip` (hello `main` before spine wired CLI) | 32 | — | generic | 111,808 | 2.5 s |
| `experiments/crosscompile` FFI probe (`include_dirs` + `c_flags`) | 33 | 1 (`shim.c`) | x86-64-v3 | 123,520 | 2.5 s |
| `experiments/crosscompile/rich` (threads/Fs/Xxh64/f64) | 44 | — | x86-64-v3 | 447,560 | 2.6 s |
| `experiments/crosscompile/rich` (threads/Fs/Xxh64/f64) | 44 | — | generic | 464,344 | 2.6 s |
| `experiments/crosscompile/rich` with `KEEP_SYMBOLS=1` | 44 | — | x86-64-v3 | 2,084,968 | 2.6 s |
| `experiments/crosscompile/dummy` (`ONTZIP_LINUX_LDFLAGS=-L/tmp/dummy-lib -ldummy`) | 33 | 1 (`shim.c`) | x86-64-v3 | 125,536 | 2.5 s |
| `experiments/crosscompile/pod5probe` (`pod5_reader.c` + vendored zstd) | 32 | 2 (`pod5_reader.c`, `zstd.c`) | x86-64-v3 | 620,224 | 8.5 s |
| `experiments/crosscompile/pod5probe` (`pod5_reader.c` + vendored zstd) | 32 | 2 (`pod5_reader.c`, `zstd.c`) | generic | 649,680 | 8.5 s |
| `experiments/crosscompile/pod5probe` with `KEEP_SYMBOLS=1` | 32 | 2 | x86-64-v3 | 5,779,696 | 8.5 s |
| **root `ontzip`** (real CLI, `pod5_reader.c` + vendored zstd) | 47 | 2 (`pod5_reader.c`, `zstd.c`) | x86-64-v3 | **1,120,656** | 9.6 s |
| **root `ontzip`** (real CLI, `pod5_reader.c` + vendored zstd) | 47 | 2 (`pod5_reader.c`, `zstd.c`) | generic | **1,170,320** | 9.6 s |
| **root `ontzip`** with `KEEP_SYMBOLS=1` | 47 | 2 | x86-64-v3 | 6,491,976 | 9.6 s |

All outputs: `ELF 64-bit LSB executable, x86-64, version 1 (SYSV), statically
linked, stripped` (symbols build: `with debug_info, not stripped`).

### Verification (static; no qemu-x86_64 / Docker daemon available)

- `file build/ontzip-linux` → `ELF 64-bit LSB executable, x86-64, version 1
  (SYSV), statically linked, stripped`.
- `objdump -p build/ontzip-linux`: Program Header has PHDR, 4×LOAD, TLS, RELRO,
  EH_FRAME, STACK; no `INTERP`; `Dynamic Section:` empty; no `NEEDED`.
- Python ELF parse: `e_type=2` (`ET_EXEC`), `e_machine=62` (`EM_X86_64`),
  `phnum=9`, no `PT_INTERP` (3), no `PT_DYNAMIC` (2).
- `strings -a ... | grep -E 'ld-musl|ld-linux|/lib/ld|GLIBC'` → no output.
- Unstripped build symbols: `_start`, `_start_c`, `main`, `__libc_start_main`;
  entry disassembly is the musl `_start` sequence (`xor %rbp,%rbp; mov
  %rsp,%rdi; ...`). Real root binary also has `pod5_open`, `ZSTD_compress`,
  `ZSTD_decompress` (198 defined `ZSTD_*` symbols); `nm -u` shows no undefined
  `ZSTD_*` (only `_DYNAMIC`).
- `strings -a build/ontzip-linux` contains `usage: ontzip <command> [options]`,
  `pod5-to-ontr`, `selftest`; no `ld-musl`/`ld-linux`/`GLIBC`.
- Runtime execution not possible locally: no `qemu-x86_64` (only
  `qemu-system-x86_64` with an arm64 Docker kernel), Docker socket not
  accessible to this user. Run on any x86-64 Linux host or `qemu-x86_64`.

### Rejected alternatives

- **Recipe A (`BLOOD_MUSL_SYSROOT` + `blood build --target`):** Blood refuses
  without a sysroot (`missing musl CRT or static libc ... set
  BLOOD_MUSL_SYSROOT ...`). Zig's musl tree is source-only; no prebuilt
  `crt1.o`/`crti.o`/`crtn.o`/`libc.a` (only `libc.a`/`crt1.o` appear in
  `~/.cache/zig/o/<hash>/` after a zig cc link; no crti/crtn). Hand-assembled
  sysroot from zig headers + cache `libc.a`/`crt1.o` + dummy crti/crtn + empty
  libm/libpthread, plus a `BLOOD_CC` wrapper translating flags and stripping
  `--`, `-Wl,--push-state`, `-Wl,--pop-state`, `-Wl,-z,nopack-relative-relocs`
  (zig rejects them: `unsupported linker arg: --push-state`, `unsupported
  linker extension flag: -z nopack-relative-relocs`), produced a 101,320-byte
  static stripped ELF. Rejected as default: depends on zig cache hash paths,
  dummy CRT objects, and flag stripping.
- **Recipe C (native IR + x86 target):** native IR is
  `aarch64-apple-darwin`; compiling with zig cc x86 target warns `'apple-m1' is
  not a recognized processor for this target (ignoring processor)` and
  overrides the triple; datalayout/triple mismatch, untrustworthy. Rejected.

### Gotchas found

- CPU mismatch crashes LLVM: default Blood x86-64 IR contains AVX2
  `llvm.x86.avx2.pshuf.b` in `std.kl_eval32`; compiling with
  `-mcpu=baseline`/`x86_64`/`x86_64_v2` fails with `fatal error: error in
  backend: Do not know how to split the result of this operator!`. Use
  `BLOOD_CPU=generic` with `-mcpu=baseline`, or default with `-mcpu=x86_64_v3`.
- `zig cc` wants `-mcpu=x86_64_v3` (not `-march=x86-64-v3`) and
  `-target x86_64-linux-musl` (not `--target=x86_64-unknown-linux-musl`:
  `error: unable to parse target query ... UnknownOperatingSystem`).
- Do not pass `--` before `.ll` files to zig cc (`unknown clang option: "--"`).
- `native-cflags` contains paths relative to the IR dir (`-Inative/inc-0000`);
  run native C compilation from `$IR_DIR` (fixed in script after probe failed
  with `'probe.h' file not found`).
- `Link.libs` / `Link.ld_flags` are not serialized into `MANIFEST.txt`; script
  always links `-lm -pthread` and accepts `ONTZIP_LINUX_LDFLAGS` for extras.
  Root `package.blood` lists `c_flags: ["-I/opt/homebrew/include"]`,
  `libs: ["zstd"]`, `ld_flags: ["-L/opt/homebrew/lib"]` for native macOS; the
  cross script ignores `libs`/`ld_flags` and supplies `ZSTD_*` from the
  vendored `third_party/zstd/zstd.c` object (no `-lzstd` on Linux).
- First static link builds musl from source (~12 s, cached in `~/.cache/zig`);
  later links ~0.1–0.3 s. Compiling vendored zstd adds ~5–6 s.

### Real root binary verified

Spine finished wiring root (`package.blood` with `ffi: Ffi { symbols:
["pod5_open", ...] common: Link { c_sources: ["src/ffi/pod5_reader.c"] ... } }`,
`Makefile` with `linux: tools/build_linux.sh`). `make linux` and
`BLOOD_CPU=generic make linux` both succeed on the real CLI:

- 47 IR shards + `native/p0000/src/ffi/pod5_reader.c` + vendored `zstd.c`.
- v3: **1,120,656 B**, generic: **1,170,320 B**, symbols build: 6,491,976 B.
- `file`: `ELF 64-bit LSB executable, x86-64, version 1 (SYSV), statically
  linked, stripped`; `objdump -p` no `INTERP`/`NEEDED`; ELF parse `e_type=2`,
  `e_machine=62`, no `PT_INTERP`/`PT_DYNAMIC`; `nm -u` no undefined `ZSTD_*`
  (only `_DYNAMIC`), 198 defined `ZSTD_*`; symbols `_start`, `_start_c`,
  `main`, `pod5_open`, `ZSTD_compress`, `ZSTD_decompress`.

zstd 1.5.7 was vendored per maintainer's follow-up: downloaded
`zstd-1.5.7.tar.gz` (2,434,947 B), generated `zstd.c` with
`python3 combine.py -r ../../lib -x legacy/zstd_legacy.h -o zstd.c zstd-in.c`
(2,174,920 B), copied `zstd.h`, `zstd_errors.h`, `LICENSE` into
`third_party/zstd/`.

## PR

None. No commits made (per crew rules). Working-tree files:
- `tools/build_linux.sh` (updated: vendored zstd compile + include path)
- `third_party/zstd/{zstd.c,zstd.h,zstd_errors.h,LICENSE,README.md}` (new)
- `docs/CROSSCOMPILE.md` (new)
- `experiments/crosscompile/` test fixtures (new, incl. `pod5probe`; build
  outputs cleaned)

## Needs

- Runtime verification on x86-64 Linux or with `qemu-x86_64` (not available
  here); static ELF verification is complete. `make linux` is wired and green
  on the real root package.
- Optional: spine may drop `libs: ["zstd"]` / `ld_flags: ["-L/opt/homebrew/lib"]`
  from root `package.blood` for cross builds, but they are harmless because
  the cross script ignores them and uses vendored zstd.

## Cost

$0.00 (no-charge route), 21,012,522 tokens, 131 turns at report time.

## Lesson

Match `BLOOD_CPU` to zig's `-mcpu` (v3 ↔ `x86_64_v3`, generic ↔ `baseline`);
zig cc uses `-mcpu`/`-target x86_64-linux-musl` and rejects Blood's clang
`--`/`-march`/`--target=` forms; emit target-specific IR with
`--target x86_64-unknown-linux-musl --emit ir` and compile native C from the
IR dir so relative `-I` paths resolve; `MANIFEST.txt` omits `Link.libs` and
`ld_flags`, so extra libraries need `ONTZIP_LINUX_LDFLAGS` or a vendored
single-file source (zstd 1.5.7 amalgamation in `third_party/zstd/`).
