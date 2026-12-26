# Vendored zstd 1.5.7 (single-file amalgamation)

Source: https://github.com/facebook/zstd/releases/download/v1.5.7/zstd-1.5.7.tar.gz
(2,434,947 bytes). Generated with:

```sh
cd zstd-1.5.7/build/single_file_libs
python3 combine.py -r ../../lib -x legacy/zstd_legacy.h -o zstd.c zstd-in.c
```

Files:
- `zstd.c` (2,174,920 bytes) — single-file library (includes zstd.h, zstd_errors.h, zdict.h inline)
- `zstd.h` (181,748 bytes) — from `lib/zstd.h`
- `zstd_errors.h` (4,278 bytes) — from `lib/zstd_errors.h`
- `LICENSE` (1,549 bytes) — BSD license from the zstd distribution

Used by `tools/build_linux.sh` to cross-compile `src/ffi/pod5_reader.c` for
x86_64-unknown-linux-musl without a system `libzstd`. The script compiles
`zstd.c` with `zig cc` and adds `-I third_party/zstd` to native C compile
flags; no `-lzstd` is passed on Linux.
