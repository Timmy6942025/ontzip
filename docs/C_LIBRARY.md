# libontzip — native C ABI

`libontzip` exposes the ONTZ engine as a native C library so ONTZ can be
embedded in other programs and called from Python via `ctypes`. It is a thin
Blood wrapper around the in-process platform API (`ontzip.platform.api`,
`ontzip.platform.info`, `ontzip.signal.sf`) — it does **not** shell out to the
`ontzip` CLI and does not reimplement any codec.

Wave 10A (2026-12-31, on the v1.0.1 candidate tree; Blood v0.0.28) adds:

- the public header [`include/libontzip.h`](../include/libontzip.h) (ABI
  version 1, library version `1.0.1` — the same version the CLI reports);
- the Blood wrappers in [`lib/capi.blood`](../lib/capi.blood) plus a small C
  support shim [`lib/libontzip_shim.c`](../lib/libontzip_shim.c) (thread-local
  error buffer, malloc-backed output copy);
- `make lib` / `make lib-test` targets and [`tools/build_lib.sh`](../tools/build_lib.sh);
- a C smoke test ([`tools/libontzip_smoke.c`](../tools/libontzip_smoke.c), run
  against both the dylib and the static archive) and a Python `ctypes` smoke
  test ([`python/tests/test_libontzip_ctypes.py`](../python/tests/test_libontzip_ctypes.py)).

The CLI binaries are unchanged by the library build: the Wave 15D H2k final
verification tree (`c4fa0a4` = `e7b0d4c` merged onto Wave 15B H2k `9b1933f`) builds
`build/ontzip` 11,931,395 B sha256
`36f2971395984dd69923bf89773ddffb3e762b020ce139ae5e174db5d0138237` and
`build/ontzip-linux` 12,276,832 B sha256
`0fdccaf2ab829de85d5ffd9db3f94d6e555a625c7796a6b2666c15ede82e3271`, both
byte-identical before and after `make lib`; the library output hashes below are
from this final H2k tree (`make lib-test` passed: C smoke against both libs, 15
exported symbols, 13 ctypes tests): `build/libontzip.dylib` 10,467,404 B
`1f9c13fb…`, `build/libontzip.a` 15,462,400 B `8c3152e9…`, `include/libontzip.h`
12,370 B `b4d57643…`. (The v1.0.1 release H2i tree `6d85ab1` builds
`999bfd1d…` / `cc915742…` and library outputs `d540b3c6…` / `6c2ec5b6…`; the
earlier Wave 10 H2h candidate builds were 11,533,043 B `bf2b6537…` /
11,903,328 B `2cfa8746…`.)

## Build

```sh
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$HOME/.homebrew/bin:$PATH"
blood --version                 # blood 0.0.28

make lib                        # build/libontzip.dylib + build/libontzip.a
make lib-test                   # build the libs, run C smoke (shared+static), ctypes smoke
```

Artifacts (macOS arm64, Blood v0.0.28; hashes are for the default `make lib`
output paths in `build/` — Blood builds are output-path-dependent):

| Artifact | Bytes | SHA-256 |
|---|---:|---|
| `build/libontzip.dylib` | 10,202,860 | `d540b3c6953b14aa2069d7928fd71d16e985fdea8e88537fda8dc8fdb6e6ce9a` |
| `build/libontzip.a` | 14,992,040 | `6c2ec5b666ef5edb96374314019624afcf0c5b8b778c03a416882568bc4ba4ef` |
| `include/libontzip.h` | 12,370 | `b4d5764393372fee4de408b90af612252cc9985bdf67b330410d0a6b3f9ba2e6` |
| `build/libontzip.generated.h` | 3,177 | Blood-generated header (cdylib) for reference |
| `build/libontzip.static.generated.h` | 3,198 | Blood-generated header (staticlib) for reference |

`make lib` runs `tools/build_lib.sh all`, which builds the shared library with
`blood build --emit cdylib --rt-prefix ontzip --emit-header …` and the static
archive with `blood build --emit staticlib --rt-prefix ontzip --emit-header …`.
The generated headers declare the same 15 `ontzip_*` functions and the 24-byte
`ontzip_buf` layout (`int32_t status; uint8_t *data; size_t len`); the public
header is hand-written from them with the ownership/error/threading contract
and is checked against the library's exported symbols by `make lib-test`.

### Why `lib/` and a staging package

Blood compiles every `.blood` file under `src/` into the root package (even an
unreferenced file changes `build/ontzip`'s bytes; verified in Wave 10A by
adding a stub module and by adding the C ABI directly under `src/`). To keep
the CLI binaries byte-identical, the C ABI module lives in `lib/`, the root
`package.blood` excludes it with `unloaded: ["experiments/**", "lib/**"]`, and
`tools/build_lib.sh` stages a temporary package in `build/.libpkg`:

1. copies `src/`, `third_party/`, `package.lock`, and root `package.blood`;
2. adds `lib/capi.blood` as `src/capi.blood` and `lib/libontzip_shim.c` as
   `src/ffi/libontzip_shim.c`;
3. patches the staged `package.blood` to list the 10 exported symbols + 5 shim
   symbols in `ffi.symbols`, add the shim to `ffi.common.c_sources`, and drop
   the repo-only `unloaded` glob (the staged tree has no `experiments/`);
4. builds the cdylib, then drops `libs:`/`ld_flags:` from the staged manifest
   (a static archive cannot embed `-l`/`-L` flags) and builds the staticlib.

The staging directory is removed on exit (`KEEP_PKG=1` keeps it for
debugging). `build/ontzip` and `build/ontzip-linux` are not touched by
`make lib`.

### Linking

Shared library (macOS):

```sh
cc app.c -Iinclude -Lbuild -lontzip -Wl,-rpath,"$PWD/build"
```

The dylib's install name is `@rpath/libontzip.dylib`; it links Homebrew zstd
and xz (`/opt/homebrew/opt/zstd/lib/libzstd.1.dylib`,
`/opt/homebrew/opt/xz/lib/liblzma.5.dylib`) plus system zlib/bzip2, so those
must be present at runtime (they already are on the build host).

Static archive (macOS):

```sh
cc app.c -Iinclude build/libontzip.a \
  -L/opt/homebrew/lib -lzstd -lz -lbz2 -llzma -lm -lpthread
```

The static archive does not embed `-l`/`-L` flags; the final link supplies
them (same dependency set as the CLI). On Linux, `make lib` builds
`build/libontzip.so` and `build/libontzip.a` with the host toolchain and
`-lzstd -lz -lbz2 -llzma -lm -lpthread`; see [Linux and other platforms](#linux-and-other-platforms).

## ABI reference

All symbols use C types and the C calling convention. ABI version is
`ONTZIP_ABI_VERSION == 1`; `ONTZIP_VERSION_STRING == "1.0.1"`.

### Types and status codes

```c
#define ONTZIP_ABI_VERSION 1
#define ONTZIP_VERSION_STRING "1.0.1"

#define ONTZIP_OK    0   /* success */
#define ONTZIP_ERR   1   /* I/O, codec, verification, corruption, allocation */
#define ONTZIP_USAGE 2   /* bad argument, unknown codec, unsupported API use */

typedef struct ontzip_buf {
    int32_t status;   /* ONTZIP_OK / ONTZIP_ERR / ONTZIP_USAGE */
    uint8_t *data;    /* malloc'd by libontzip; free with ontzip_free(); NULL on error */
    size_t len;       /* byte length; 0 on error; JSON len excludes the NUL */
} ontzip_buf;
```

`ontzip_buf` is 24 bytes on 64-bit targets (`offsetof(status)=0`,
`offsetof(data)=8`, `offsetof(len)=16`); both the public header and the
generated header static-assert this, and the C smoke test repeats the asserts.

### Functions

| Function | Returns | Purpose |
|---|---|---|
| `const char *ontzip_version(void)` | static string | ONTZ version (`"1.0.1"`) |
| `const char *ontzip_last_error(void)` | thread-local string | last error on this thread, `""` on success; never NULL |
| `void ontzip_clear_error(void)` | — | reset this thread's last error to `""` |
| `void ontzip_free(void *ptr)` | — | free a buffer returned by libontzip; `NULL` is a no-op |
| `int32_t ontzip_encode_file(in_path, out_path, codec, threads, ref_path, model_path)` | status | encode a file to a container (atomic output) |
| `int32_t ontzip_decode_file(in_path, out_path, threads, ref_path)` | status | decode a container to a file (atomic output) |
| `int32_t ontzip_verify_file(in_path, ref_path)` | status | verify every block (checksums + codec decode) |
| `ontzip_buf ontzip_info_json(in_path, ref_path)` | status + JSON | `ontzip.info.v1` JSON (or signal-sf info JSON) |
| `ontzip_buf ontzip_encode_buffer(in_data, in_len, codec, threads, model_path)` | status + bytes | encode an in-memory payload |
| `ontzip_decode_buffer(in_data, in_len, threads, ref_path)` | status + bytes | decode an in-memory container |

Runtime helpers emitted by Blood with `--rt-prefix ontzip`:
`int32_t ontzip_thread_enter(void)`, `void ontzip_thread_leave(void)`,
`int32_t ontzip_last_trap_code(void)`, `const char *ontzip_last_trap_msg(void)`,
`int32_t ontzip_cdylib_last_trap(void)`. Foreign threads should call
`ontzip_thread_enter()` once before the first libontzip call and
`ontzip_thread_leave()` before exiting (the runtime adopts a thread-local
arena on first allocation). The C smoke test exercises both with and without
the helpers on pthreads.

### Parameters

- `in_path`, `out_path`: required, non-NULL, non-empty file paths. `"-"` is
  rejected with `ONTZIP_USAGE` (the library does not use process
  stdin/stdout); use the CLI for streaming.
- `codec`: `NULL`, `""`, or `"auto"` selects automatic codec selection;
  otherwise any CLI `--codec` name: `store`, `delta`, `signal`, `signal-fast`,
  `signal-rice`, `signal-levels`, `signal-speed`, `signal-speed-rice`,
  `signal-edge`, `signal-scm`, `signal-scm2`, `signal-scm3`, `signal-fst2`,
  `signal-sf`, `fastq`, `fastq-cons`, `fastq-nn`, `bam`, `bam2`, `cram`, `vcf`,
  `bed`, `pod5`, `fast5`, `fast5-sf`, `slow5`, `blow5`, `slow5-sf`,
  `blow5-sf`. Unknown names return `ONTZIP_USAGE` with
  `last_error = "unknown codec: <name>"`. Default block sizes match the CLI
  for the chosen codec (e.g. 64 MiB for `signal-scm2`/`fastq-cons`, 8 MiB
  otherwise).
- `threads`: `0` selects the default (4); otherwise `1..64`. Values `> 64`
  return `ONTZIP_USAGE`.
- `ref_path`: `NULL`/`""` for none, or a FASTA path (FASTQ reference codec,
  BAM/BAM2; CRAM encode and decode require it).
- `model_path`: `NULL`/`""` for none; required for `signal-sf`, `fast5-sf`,
  `slow5-sf`, optional for `fastq-nn`.
- `in_data`, `in_len`: payload/container bytes. `in_data` may be `NULL` only
  when `in_len == 0`.

### Errors and ownership

- Every entry point clears the calling thread's last error on entry and sets
  it on failure. `ontzip_last_error()` is thread-local, never NULL, and valid
  until the next libontzip call on the same thread; copy it if you keep it.
- `ontzip_free(ontzip_buf.data)` frees buffers returned by
  `ontzip_encode_buffer`, `ontzip_decode_buffer`, and `ontzip_info_json`.
  `ontzip_free(NULL)` is safe. On failure `status != 0`, `data == NULL`,
  `len == 0`.
- `ontzip_info_json` returns NUL-terminated JSON; `len` is the JSON length
  excluding the terminating NUL (allocation is `len + 1`).
- File outputs are written through a sibling temp file and renamed on success
  (no partial output on failure; same behavior as the CLI).
- Inputs are borrowed for the duration of the call; output buffers never alias
  inputs.

### Thread safety and reentrancy

- libontzip has no mutable globals of its own; each call is independent and
  reentrant. Concurrent calls from different threads are safe (each call sets
  up its own host/extern service layers and thread pool; `last_error` is
  thread-local). Calls on the same thread are sequential.
- No callbacks are invoked and no signal handlers are installed.
- Pointer contract: `in_data == NULL` with `in_len > 0` violates the ABI and
  traps in the Blood entry wrapper (zeroed return, `ontzip_last_trap_code()`
  non-zero). NULL optional strings are valid; NULL required paths return
  `ONTZIP_USAGE`.

### What is NOT covered

Use the CLI (or `python/ontzip`, the subprocess wrapper) for:

- streaming stdin/stdout (`"-"`) and bounded in-flight streaming pipelines;
- random access: `index build/show`, `get-block`, `get-range`, `get-record`,
  `get-read`, `get-region`, `.oidx` sidecars, recovery (`recover`);
- ONTC corpus archives (`corpus ...`), table/Parquet (`table`), `bench*`,
  `bam2sam`, `profiles`/`codecs` JSON;
- deep info (`info --deep`) and post-encode verification/index flags (call
  `ontzip_verify_file` explicitly; build indexes via the CLI);
- block size, `--random-access`/`--chunk-bases`, and signal-sf tuning options
  (`--sf-lr`, `--sf-decay`, `--sf-bias-mode`, `--sf-ad-lr-w`,
  `--sf-ad-group-mode`);
- FQZ9 v3 encoding (`--paf`; the C ABI has no PAF parameter — decode/verify/
  info/decode_buffer accept `ref_path` for v3 containers).

Buffer API codec coverage (it wraps `ontzip.platform.api.encode_bytes` /
`decode_bytes`):

- `ontzip_encode_buffer` supports generic, ONTR, FASTQ (including `fastq-nn`,
  optionally with a custom model file) and BED inputs. `bam`, `bam2`, `pod5`,
  `vcf`, `cram`, `fast5`, `slow5`, `signal-sf` and `fastq-cons` return
  `ONTZIP_USAGE` ("requires ontzip_encode_file").
- `ontzip_decode_buffer` supports generic, ONTR, FASTQ, VCF, `fastq-nn`,
  FAST5 and SLOW5 containers. BAM/BAM2/POD5/CRAM containers return
  `ONTZIP_USAGE`; use `ontzip_decode_file`. `ref_path` is for reference-guided
  FASTQ containers (FQZR) and FQZ9 v3 reference-relative `fastq-nn` containers
  (reference FASTA; `.fai` auto-used if present). `ontzip_decode_file`,
  `ontzip_verify_file`, and `ontzip_info_json` also pass `ref_path` through for
  FQZ9 v3. `ontzip_encode_file`/`ontzip_encode_buffer` cannot emit FQZ9 v3
  because the C ABI has no PAF parameter (use the CLI `enc --codec fastq-nn
  --ref <ref.fa> --paf <reads.paf>`).

There is no opaque context/handle yet: the API is stateless. A handle for
reusing a thread pool or streaming state is a possible follow-up.

## C example

```c
#include <libontzip.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    printf("libontzip %s (ABI %d)\n", ontzip_version(), ONTZIP_ABI_VERSION);

    if (ontzip_encode_file("reads.fastq", "reads.ontz", "fastq", 4, NULL, NULL) != ONTZIP_OK) {
        fprintf(stderr, "encode failed: %s\n", ontzip_last_error());
        return 1;
    }
    if (ontzip_verify_file("reads.ontz", NULL) != ONTZIP_OK) {
        fprintf(stderr, "verify failed: %s\n", ontzip_last_error());
        return 1;
    }
    if (ontzip_decode_file("reads.ontz", "reads.out.fastq", 4, NULL) != ONTZIP_OK) {
        fprintf(stderr, "decode failed: %s\n", ontzip_last_error());
        return 1;
    }

    ontzip_buf info = ontzip_info_json("reads.ontz", NULL);
    if (info.status == ONTZIP_OK) {
        fputs((const char *)info.data, stdout);
        fputc('\n', stdout);
    }
    ontzip_free(info.data);

    /* In-memory round trip. */
    const char *payload = "hello ONTZ\n";
    size_t n = strlen(payload);
    ontzip_buf enc = ontzip_encode_buffer((const uint8_t *)payload, n, "auto", 1, NULL);
    if (enc.status == ONTZIP_OK) {
        ontzip_buf dec = ontzip_decode_buffer(enc.data, enc.len, 1, NULL);
        if (dec.status == ONTZIP_OK && dec.len == n && memcmp(dec.data, payload, n) == 0) {
            puts("buffer round trip ok");
        }
        ontzip_free(dec.data);
    }
    ontzip_free(enc.data);

    /* Error path: last_error is thread-local and never NULL. */
    if (ontzip_encode_file("reads.fastq", "x.ontz", "no-such-codec", 4, NULL, NULL) != 0) {
        fprintf(stderr, "expected failure: %s\n", ontzip_last_error());
    }
    return 0;
}
```

The full C smoke test is [`tools/libontzip_smoke.c`](../tools/libontzip_smoke.c);
it is compiled twice by `make lib-test` (against the dylib and against the
static archive) and covers FASTQ/ONTR/VCF file round-trips, byte-exact decode,
verify ok/corrupt, info JSON, buffer round-trips, auto/NULL-codec defaults,
error paths, and pthreads with thread-local errors.

## Python `ctypes` example

```python
import ctypes, json

lib = ctypes.CDLL("build/libontzip.dylib")  # or libontzip.so on Linux

class OntzipBuf(ctypes.Structure):
    _fields_ = [("status", ctypes.c_int32),
                ("data", ctypes.POINTER(ctypes.c_uint8)),
                ("len", ctypes.c_size_t)]

lib.ontzip_version.restype = ctypes.c_char_p
lib.ontzip_last_error.restype = ctypes.c_char_p
lib.ontzip_free.argtypes = [ctypes.c_void_p]
lib.ontzip_encode_file.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_char_p,
                                   ctypes.c_uint32, ctypes.c_char_p, ctypes.c_char_p]
lib.ontzip_encode_file.restype = ctypes.c_int32
lib.ontzip_verify_file.argtypes = [ctypes.c_char_p, ctypes.c_char_p]
lib.ontzip_verify_file.restype = ctypes.c_int32
lib.ontzip_decode_file.argtypes = [ctypes.c_char_p, ctypes.c_char_p,
                                   ctypes.c_uint32, ctypes.c_char_p]
lib.ontzip_decode_file.restype = ctypes.c_int32
lib.ontzip_info_json.argtypes = [ctypes.c_char_p, ctypes.c_char_p]
lib.ontzip_info_json.restype = OntzipBuf
lib.ontzip_encode_buffer.argtypes = [ctypes.POINTER(ctypes.c_uint8), ctypes.c_size_t,
                                     ctypes.c_char_p, ctypes.c_uint32, ctypes.c_char_p]
lib.ontzip_encode_buffer.restype = OntzipBuf
lib.ontzip_decode_buffer.argtypes = [ctypes.POINTER(ctypes.c_uint8), ctypes.c_size_t,
                                     ctypes.c_uint32, ctypes.c_char_p]
lib.ontzip_decode_buffer.restype = OntzipBuf

print(lib.ontzip_version().decode())
rc = lib.ontzip_encode_file(b"reads.fastq", b"reads.ontz", b"fastq", 4, None, None)
assert rc == 0, lib.ontzip_last_error().decode()
assert lib.ontzip_verify_file(b"reads.ontz", None) == 0
assert lib.ontzip_decode_file(b"reads.ontz", b"reads.out.fastq", 4, None) == 0

info = lib.ontzip_info_json(b"reads.ontz", None)
assert info.status == 0
doc = json.loads(ctypes.string_at(info.data, info.len).decode())
lib.ontzip_free(ctypes.cast(info.data, ctypes.c_void_p))

raw = open("reads.fastq", "rb").read()
buf = (ctypes.c_uint8 * len(raw)).from_buffer_copy(raw)
enc = lib.ontzip_encode_buffer(buf, len(raw), b"fastq", 4, None)
assert enc.status == 0, lib.ontzip_last_error().decode()
dec = lib.ontzip_decode_buffer(enc.data, enc.len, 4, None)
assert dec.status == 0
assert ctypes.string_at(dec.data, dec.len) == raw
lib.ontzip_free(ctypes.cast(enc.data, ctypes.c_void_p))
lib.ontzip_free(ctypes.cast(dec.data, ctypes.c_void_p))
```

The complete binding and tests are in
[`python/tests/test_libontzip_ctypes.py`](../python/tests/test_libontzip_ctypes.py)
(13 tests: version, FASTQ/ONTR/auto/ref/fastq-nn/signal-sf file round-trips,
buffer round-trips, info JSON, corrupt verify, error paths, thread-local
errors, and byte-identical containers vs the CLI). Run it with:

```sh
python3 python/tests/test_libontzip_ctypes.py -v
```

The `python/ontzip` package now uses this ABI as its default in-process
backend (`backend="auto"`): `encode`, `decode`, `verify`, and `info(json=True)`
call the library through `ctypes` (in `python/ontzip/_lib.py`), falling back
to the CLI for CLI-only features and container types the buffer API rejects;
see [PYTHON_API.md](PYTHON_API.md) for the dispatch rules, report
reconstruction, and parity tests.

## Verification (Wave 10A; refreshed on the final Wave 15D H2k tree)

Final-build results on macOS arm64 (Apple M4 Pro, Blood v0.0.28, tree
`c4fa0a4` = Wave 15D structured FASTQ headers + structured BLOW5 metadata (`e7b0d4c`)
merged onto Wave 15B H2k `9b1933f` = ONTC DNA-CM2 (`84b3046`) merged onto Wave 15A H2k
`161ed44` = FQZ9 v3 reference-relative `fastq-nn` (`--ref`/`--paf`) on Wave 13+14
H2j-verified `7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker
policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e`
fixes on Wave 13C `b87af1e` on H2i-verified `8e58609`, 2027-01-02): `make lib` produces
`build/libontzip.dylib` 10,467,404 B `1f9c13fb…` and `build/libontzip.a`
15,462,400 B `8c3152e9…`; `make lib-test` passes the C smoke test against both the
shared dylib and the static archive, confirms the 15 exported symbols in the dylib
match `include/libontzip.h` (12,370 B `b4d57643…`), and passes the 13 Python `ctypes`
tests; `python3 -m unittest discover -s python/tests` runs **46/46** tests (16
subprocess + 13 ctypes + 17 lib-backend/parity) in 3.1 s. `build/ontzip`
(`36f29713…`, 11,931,395 B) and `build/ontzip-linux` (`0fdccaf2…`, 12,276,832 B) are
unchanged before and after `make lib`; root gates on the same tree are `blood check`
ok, `blood lint` 0 findings (1 pre-existing advice), `blood test --timeout 120`
**328/328** (0 failures, 0 skipped, 0 timeouts, 92 s), `selftest` 34/34, legacy
conformance 50/50 (refreshed for `36f29713…`), `make linux` ok. Linux library
build/runtime remains unverified (see below).
Earlier H2i results (`6d85ab1`: `build/libontzip.dylib` 10,202,860 B `d540b3c6…`,
`build/libontzip.a` 14,992,040 B `6c2ec5b6…`, 46/46 in ~7.6 s, `blood test`
312/312) remain in the history.

Wave 11D (`python/ontzip` ctypes backend with CLI fallback) adds
`python/tests/test_lib_backend.py` (17 tests): the Python suite runs **46/46**
(16 subprocess + 13 ctypes + 17 lib-backend/parity, including byte-identical
containers and matching verify/info reports vs the CLI across 21 encode cases),
re-verified on the Wave 15D H2k final tree (`build/libontzip.dylib` `1f9c13fb…`,
`build/ontzip` `36f29713…`; earlier Wave 15B H2k `35453c8a…` / `ff280bc8…`, Wave 15A H2k `981be663…` / `55fbf510…`, H2j `aa1a5024…` / `846289b7…`, H2i `d540b3c6…` / `999bfd1d…`). See [PYTHON_API.md](PYTHON_API.md) for the backend
selection rules and documented limitations (CLI-only random access, `timeout`,
`block_size`, `extra_args`, stdin/stdout, `info` text, decode-to-bytes
containers BAM/BAM2/CRAM/POD5, and partial multi-block verify `raw_bytes`).
(Original Wave 10 H2h candidate numbers: `build/libontzip.dylib` 10,153,244 B
`e7b0b5b7…`, `build/libontzip.a` 14,870,672 B `7218adad…`, Python 29/29,
`build/ontzip` `bf2b6537…`, `blood test --timeout 120` 304/304.)

Original Wave 10A run (macOS arm64, Apple M4 Pro, Blood v0.0.28, tree on
Wave 10B `12df349` + Wave 10A; intermediate hashes):

```text
$ make lib-test
==> blood build --emit cdylib (libontzip)
ok: built ontzip -> build/libontzip.dylib
==> blood build --emit staticlib (libontzip)
ok: built ontzip -> build/libontzip.a
==> C smoke: shared library (build/libontzip.dylib)
PASS libontzip smoke          # 40 checks
==> C smoke: static archive (build/libontzip.a)
PASS libontzip smoke          # 40 checks
==> exported symbol check
ok   15 exported symbols present in build/libontzip.dylib
==> Python ctypes smoke
Ran 13 tests in 1.426s
OK
```

- `build/ontzip` sha256 `f8f79678…` (11,466,707 B) before and after the wave
  — byte-identical to the Wave 10B CLI-only build; `make linux` reproduces
  `7bc7bd37…` (11,819,744 B) (intermediate Wave 10B build; the final Wave 15D H2k
  binaries are `36f29713…` / `0fdccaf2…` (earlier Wave 15B H2k `ff280bc8…` / `ea16cc2b…`, Wave 15A H2k `55fbf510…` / `5b7ac610…`, H2j `846289b7…` / `3b53e1e7…`, v1.0.1 release `999bfd1d…` / `cc915742…`), see
  above).
- C smoke checks: 40 per binary (FASTQ/ONTR/VCF encode/verify/info/decode,
  corrupt-verify failure, buffer encode/decode, generic auto buffer round-trip,
  auto defaults, 8 error paths, clear_error, `ontzip_free(NULL)`, and pthreads
  with thread-local errors).
- Python ctypes: 13/13 tests pass, including byte-identical containers vs the
  CLI for `fastq`, `signal`, `vcf`, `auto`, `--ref`, `fastq-nn`, and
  `signal-sf --model` (`models/model_uhr_fast64.sfm`).
- `blood check` ok; `blood lint` 0 findings (1 pre-existing advice
  `src/cram/cram.blood:113`); `blood test --timeout 120` **301/301** in Wave
  10A (**312/312** on the final H2i tree); `./build/ontzip selftest` 34/34;
  legacy conformance 50/50; `make linux` ok; Python suite 29/29 when the
  library is built (`python3 -m unittest discover -s python/tests -v`: 16
  existing subprocess tests + 13 ctypes tests; the ctypes tests skip cleanly
  when the library is absent).
- Staged library package (`build/.libpkg` with `KEEP_PKG=1`): `blood check` ok,
  `blood lint` reports only the pre-existing `src/cram/cram.blood:113` advice.

## Blood `@export` findings (v0.0.28)

Recorded for future library work (details in [BLOOD.md](BLOOD.md)):

- `@export("name")` functions must be non-generic, have no `fails`, and have
  `needs` limited to non-`@indirect` extern services. They can call host-using
  helpers by wrapping the body in `provide { std.sys.SystemFs,
  std.sys.SystemStdio, std.sys.SystemEnv, std.tasks.PoolTasks, <extern
  services> }` — `std.sys.Host` itself is main/test-only. The exported symbol
  names must also be listed in the package's `ffi.symbols` (the compiler
  reports `ffi.symbols does not admit C symbol …` otherwise).
- `std.ffi.CStr` and `Option<std.ffi.CStr>` cross as `const char *` (NULL
  allowed for `Option`); `[u8]`/`mut [u8]` cross as `(ptr, size_t)`; `mut`
  scalar out-params work for ints/bools/enums but not `std.ffi.CSize`;
  `std.ffi.MutPtr<u8>`/`Ptr<u8>` and `@repr(C)` structs cross as pointers /
  by-value records. Returning `std.ffi.CStr` from an `@export` and calling an
  `extern service` returning `CStr` both work.
- `provide { std.mem.Arena }` inside a helper allows `CStr.from_str` for
  dynamic error messages; the shim copies them into a `_Thread_local` buffer.
- `--rt-prefix ontzip` renames the five runtime helpers to
  `ontzip_thread_enter/leave`, `ontzip_last_trap_code/msg`,
  `ontzip_cdylib_last_trap`; the default prefix is `blood_`.
- `blood build --emit staticlib` refuses packages whose `Ffi.common` carries
  `libs`/`ld_flags` ("static archive cannot embed a package's -l/-L/… flags");
  the staging script drops them for the staticlib build and the caller links
  them.
- `blood build --emit staticlib --target x86_64-unknown-linux-musl` on macOS
  fails with "missing musl C headers … set BLOOD_MUSL_SYSROOT"; cross-building
  the library would need the same IR + `zig cc` pipeline as `make linux`.
- Every `.blood` file under `src/` is compiled into the root package and
  changes `build/ontzip`'s bytes even when unreferenced; the C ABI is kept in
  `lib/` (excluded via `unloaded`) so the CLI stays byte-identical.

## Linux and other platforms

- macOS arm64 is built and smoke-tested here (dylib + static archive, C and
  Python ctypes).
- Linux: `tools/build_lib.sh` selects `build/libontzip.so` and the host
  linker (`-lzstd -lz -lbz2 -llzma -lm -lpthread`); `make lib` is intended to
  run natively on Linux with Blood v0.0.28 and the zstd/zlib/bzip2/lzma
  development packages. It was **not** cross-built or runtime-verified in
  Wave 10A (or in H2h/H2i): `make linux` emits only the static x86-64 CLI
  binary (unchanged, `cc915742…` on the final H2i tree), and cross-building the
  library needs a musl sysroot or the
  IR + `zig cc` pipeline (the same one `tools/build_linux.sh` uses for the
  CLI). Runtime verification of a Linux library needs a Linux runner.
- Windows is not supported by Blood v0.0.28 staticlib/cdylib targets in this
  tree and is not tested.

## Follow-ups

- Add a Linux library build (IR + `zig cc` or native CI) with the same smoke
  tests.
- Optional opaque context/handle for a reusable thread pool and streaming
  (Source/Sink) entry points; random-access (`index`/`get-*`) wrappers; and
  ABI entry points for CLI-report fields and buffer-decodable BAM/POD5 so
  more of the Python package's CLI-only calls can move in-process.
- Sync `ONTZIP_VERSION_STRING` / `ontzip_version()` with `package.blood` on
  future version bumps (currently `1.0.1`, checked by the ctypes test against
  `package.blood`).
