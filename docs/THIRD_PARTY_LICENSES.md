# Third-party licenses

ONTZ's own source code is licensed under the **Apache License, Version 2.0**
(`Apache-2.0`; see the root [`LICENSE`](../LICENSE), Copyright 2026 Timmy Thomas).
Vendored third-party components under `third_party/` and the few third-party-derived
source files under `src/` keep their own licenses; they are **not** relicensed under
Apache-2.0. Each component's license text is retained in this repository at the location
listed below.

This inventory covers the code actually compiled or linked into `build/ontzip`
(macOS arm64) and `build/ontzip-linux` (static `x86_64-unknown-linux-musl`), as configured
by [`package.blood`](../package.blood) (`ffi.common.c_sources`) and
[`tools/build_linux.sh`](../tools/build_linux.sh), as of 2026-12-30 (main `428fc7e` +
Wave 8R).

## Vendored components

| Component | Version | Location | License (SPDX) | License text | How it is used |
|---|---|---|---|---|---|
| htscodecs (rANS encoder subset) | 1.6.7 (commit `b9fc194f772e45bb0a1f44b08cbf8697a1384bae`) | `third_party/htscodecs/` | `BSD-3-Clause` (Genome Research Ltd); `rANS_word.h` is `CC0-1.0` / Public Domain (derived from Fabian Giesen's ryg_rans) | [`third_party/htscodecs/LICENSE.md`](../third_party/htscodecs/LICENSE.md) | Compiled: `rANS_static4x16pr.c`, `rANS_static32x16pr.c`, `rANS_static32x16pr_neon.c`, `pack.c`, `rle.c`, `utils.c` (CRAM cross-member recipe `CRR1` rebuild; `rANS_word.h` is included). |
| libdeflate | 1.27 | `third_party/libdeflate/` | `MIT` | [`third_party/libdeflate/COPYING`](../third_party/libdeflate/COPYING) | Compiled: `lib/deflate_compress.c`, `lib/gzip_compress.c`, `lib/crc32.c`, `lib/x86/cpu_features.c`, `lib/utils.c` (BGZF recipe encode). |
| LZMA SDK (Igor Pavlov) | vendored subset (file headers dated 2023-03-05 – 2024-01-22) | `third_party/lzma-sdk/` | `Public Domain` (per-file header `Igor Pavlov : Public domain`; no separate LICENSE file) | Each source/header in `third_party/lzma-sdk/` (e.g. [`LzmaDec.h`](../third_party/lzma-sdk/LzmaDec.h), [`LzmaEnc.c`](../third_party/lzma-sdk/LzmaEnc.c)); symbol-prefix header [`lzma_prefix.h`](../third_party/lzma-sdk/lzma_prefix.h) is ONTZ's own. | Compiled via `src/ffi/sf_lzma.c`, which `#include`s `CpuArch.c`, `LzFind.c`, `LzmaDec.c`, `LzmaEnc.c` (LZMA_Alone compression): BAMZ v2+ AUX and SF model sections on all platforms, and FQZ10 model compression on non-Apple/static builds (the macOS build's `src/ffi/fqz10_lzma.c` links the system liblzma instead). `Threads.c` is vendored but not compiled (`Z7_ST`). |
| zlib | 1.2.12 | `third_party/zlib-1.2.12/` | `Zlib` | [`third_party/zlib-1.2.12/README`](../third_party/zlib-1.2.12/README) (copyright notice and permission terms; see also [`README.ontzip`](../third_party/zlib-1.2.12/README.ontzip)) | Compiled with `-DZ_PREFIX`: `adler32.c`, `compress.c`, `crc32.c`, `deflate.c`, `infback.c`, `inffast.c`, `inflate.c`, `inftrees.c`, `trees.c`, `uncompr.c`, `zutil.c` (BGZF recipe levels 6/9). |
| zstd (single-file amalgamation) | 1.5.7 | `third_party/zstd/` | `BSD-3-Clause` (Meta Platforms, Inc. and affiliates) | [`third_party/zstd/LICENSE`](../third_party/zstd/LICENSE) | Compiled only by `tools/build_linux.sh` (`third_party/zstd/zstd.c`) to provide libzstd for `src/ffi/pod5_reader.c` in the static Linux binary. The macOS build links the system/Homebrew `libzstd` instead (see "External system libraries" below). |
| zstd | 1.5.0 | `third_party/zstd-1.5.0/` + `src/ffi/zstd150_lib.c`, `src/ffi/zstd150_common.c`, `src/ffi/zstd150_prefix.h`, `src/ffi/zstd150_api.h` | `BSD-3-Clause` (zstd 1.5.0 source headers carry the zstd dual `BSD-3-Clause` / `GPL-2.0-only` notice with an option to select either; ONTZ uses the BSD-3-Clause option) | [`third_party/zstd-1.5.0/LICENSE`](../third_party/zstd-1.5.0/LICENSE) | Compiled: compression side (unity build via `zstd150_lib.c`) for POD5 legacy VBZ 1.5.0 byte-identity. `src/ffi/zstd150_common.c` is a copy of `third_party/zstd-1.5.0/lib/common/zstd_common.c` with the symbol-prefix define added. |
| zstd | 1.4.5 | `third_party/zstd-1.4.5/` + `src/ffi/zstd145_lib.c`, `src/ffi/zstd145_prefix.h`, `src/ffi/zstd145_api.h`, `src/ffi/vbz_wrap145.c` | `BSD-3-Clause` (source headers carry the dual `BSD-3-Clause` / `GPL-2.0-only` notice; BSD-3-Clause option used) | [`third_party/zstd-1.4.5/LICENSE`](../third_party/zstd-1.4.5/LICENSE) | Compiled: compression side (unity build) for FAST5/SLOW5 legacy VBZ 1.4.5 frames. Modified vendored file: `third_party/zstd-1.4.5/common/zstd_common_patched.c` (adds the `ZSTD_isError` symbol prefix). |
| zstd | 1.4.8 | `third_party/zstd-1.4.8/` + `src/ffi/zstd148_lib.c`, `src/ffi/zstd148_prefix.h`, `src/ffi/zstd148_api.h`, `src/ffi/vbz_wrap148.c` | `BSD-3-Clause` (source headers carry the dual `BSD-3-Clause` / `GPL-2.0-only` notice; BSD-3-Clause option used) | [`third_party/zstd-1.4.8/LICENSE`](../third_party/zstd-1.4.8/LICENSE) | Compiled: compression side (unity build) for FAST5/SLOW5 legacy VBZ 1.4.8 frames. Modified vendored file: `third_party/zstd-1.4.8/common/zstd_common_patched.c` (adds the `ZSTD_isError` symbol prefix). |

## Third-party-derived files under `src/`

| Component | Location | License (SPDX) | License text / notice | How it is used |
|---|---|---|---|---|
| htscodecs `tokenise_name3.c` port | `src/cram/cram_tok3.c` | `BSD-3-Clause` (Genome Research Ltd) | File header states "Ported from htscodecs tokenise_name3.c (BSD-3-Clause, Genome Research Ltd)"; license text in [`third_party/htscodecs/LICENSE.md`](../third_party/htscodecs/LICENSE.md) | Compiled: CRAM block method 8 (`tok3`) read-name decode. |
| MurmurHash3 x64 128-bit | `src/ffi/hash128.h` | `Public Domain` (Austin Appleby) | File header: `MurmurHash3 x64 128-bit (public domain, Austin Appleby)` | Compiled: 128-bit hash for FAST5/SLOW5 codecs. |

The remaining C sources under `src/` are ONTZ's own code (Apache-2.0) and carry no
third-party copyright notices. This includes `src/cram/cram_codecs.c` (an ONTZ clean-room
implementation of the documented CRAM v3.1 / htscodecs rANS Nx16 wire format — it does not
link or copy htscodecs), `src/cram/cram_gzip.c` (adapted from ONTZ's own
`src/bed/gz_ffi.c`), `src/ffi/pod5_reader.c` (POD5/VBZ reader/writer), `src/ffi/h5scan.c`
(HDF5 scanner), `src/ffi/svb_zd.h` (SLOW5 svb-zd signal format), `src/ffi/bamz2*.c`,
`src/ffi/fqz9_qual.c`, `src/ffi/fqz6_legacy/`, `src/ffi/sf_*.c`, `src/ffi/scm_kernel.c`,
and `src/ffi/zstd_ffi.c`.

The trained model files under `models/` (FQZ9/FQZ10 int8 quality models) and the bundled
SF `.sfm` models under `src/signal/sf/models/` are ONTZ project artifacts. Benchmark
datasets are not part of the repository and have their own terms — see
[`docs/DATASETS.md`](DATASETS.md).

## External system libraries (not vendored)

The macOS arm64 build links these dynamically from the host (as reported by `otool -L
build/ontzip`); they are not redistributed in this repository:

- `/opt/homebrew/opt/zstd/lib/libzstd.1.dylib` (zstd 1.5.7, BSD-3-Clause)
- `/usr/lib/libz.1.dylib` (zlib 1.2.12, Zlib)
- `/usr/lib/libbz2.1.0.dylib` (bzip2 1.0.8, bzip2 license)
- `/opt/homebrew/opt/xz/lib/liblzma.5.dylib` (liblzma from xz, Public Domain)
- `/usr/lib/libSystem.B.dylib` (macOS system library)

The static `x86_64-unknown-linux-musl` build (`make linux`) links only the vendored
sources above, musl libc (via `zig cc`), `libm` and `pthread` — no system zlib, bzip2,
liblzma, libzstd or HDF5.

## License texts

Copies of the full license texts are kept alongside the vendored sources:

- `third_party/htscodecs/LICENSE.md` (BSD-3-Clause and the CC0/Public Domain note for `rANS_word.h`)
- `third_party/libdeflate/COPYING` (MIT)
- `third_party/zlib-1.2.12/README` (Zlib)
- `third_party/zstd/LICENSE`, `third_party/zstd-1.5.0/LICENSE`, `third_party/zstd-1.4.5/LICENSE`, `third_party/zstd-1.4.8/LICENSE` (BSD-3-Clause)
- `third_party/lzma-sdk/*` (Public Domain notice in each file header)

If you redistribute ONTZ binaries or source, keep these notices with the corresponding
components and comply with Apache-2.0 for ONTZ's own code.
