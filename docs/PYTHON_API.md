# ONTZ Python API

The `ontzip` Python package is a small, pure-standard-library wrapper around
ONTZ containers. It lets Python code (labs, pipelines, notebooks) encode,
decode, verify, inspect, and randomly access ONTZ containers without
hand-writing subprocess calls. It has no third-party dependencies and requires
Python 3.9+.

The package has two interchangeable backends:

- **`lib`** — calls the native `libontzip` C ABI (ABI v1) in-process through
  `ctypes`, with no subprocess startup and no reimplemented codec. Built by
  `make lib` (`build/libontzip.dylib` on macOS, `build/libontzip.so` on
  Linux); see [C_LIBRARY.md](C_LIBRARY.md).
- **`cli`** — spawns the compiled `ontzip` command-line executable via
  `subprocess` (the original Wave 9D backend). It remains the only backend for
  random access (`index_build`, `get_record`, `get_region`, `get_block`), `run`,
  stdin/stdout streaming, timeouts, custom block sizes/extra flags, and
  `info(json=False)`.

`backend="auto"` (the default) uses `libontzip` when it is discoverable and
the call is expressible through the C ABI, and falls back to the CLI otherwise.
Both backends return the same results and produce byte-identical containers.
See the Wave 9D section of [ARCHITECTURE.md](ARCHITECTURE.md) for the
shared-library feasibility findings and the Wave 10A section for the shipped
ABI.

## Install from source

Build the CLI (and optionally the shared library) first from the repository
root:

```sh
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
blood build -o build/ontzip        # or: make build
make lib                           # optional: build/libontzip.dylib (or .so)
pip install ./python               # installs the pure-Python package `ontzip`
```

`pip install ./python` builds a pure-Python wheel (`ontzip-1.0.1-py3-none-any.whl`)
with setuptools; the shared library is not bundled in the wheel and is
discovered at runtime (see below). If the machine is offline, add
`--no-build-isolation` (needs setuptools installed) or skip installation and
run with `PYTHONPATH=python`.

You can also install editable with `pip install -e ./python` or run directly
from the checkout with `PYTHONPATH=python`.

### Binary discovery

Every call needs the `ontzip` executable. `find_binary()` resolves it in this
order:

1. `ONTZIP_BIN` environment variable, if set. When set it must point to an
   executable file; there is no silent fallback.
2. `ontzip` on `PATH` (`shutil.which("ontzip")`).
3. `build/ontzip` in the repository checkout that contains the package
   (`python/ontzip/_cli.py` -> repository root). This only applies when the
   package is imported from the source tree (including editable installs);
   a wheel installed into `site-packages` needs `ONTZIP_BIN` or `ontzip` on
   `PATH`.

If none is found, `OntzipNotFoundError` (a subclass of `OntzipError`) is
raised. To pin a specific binary, pass it explicitly to the `Ontzip` class or
set `ONTZIP_BIN`:

```sh
export ONTZIP_BIN=/path/to/ontzip
```

### Library discovery

`find_library()` resolves the `libontzip` shared library in this order:

1. `ONTZIP_LIB` environment variable, if set. When set it must point to a
   file; there is no silent fallback (`OntzipLibraryError` otherwise).
2. `build/libontzip.dylib` (macOS) / `build/libontzip.so` (Linux) in the
   repository checkout that contains the package (source tree and editable
   installs). A wheel installed into `site-packages` does not see it.
3. `libontzip.dylib` / `libontzip.so` next to the resolved `ontzip` binary
   (including one named by `ONTZIP_BIN`), when a binary path is known.

If none is found, `find_library()` raises `OntzipLibraryError` (a subclass of
`OntzipError`). Under `backend="auto"` a missing library is not an error: the
package uses the CLI backend. Under `backend="lib"` it raises
`OntzipLibraryError` with a message naming `ONTZIP_LIB` and `make lib`.

```sh
export ONTZIP_LIB=/path/to/libontzip.dylib
```

## Quick start

```python
import ontzip

# Encode with the CLI's codec/thread/block-size options.
result = ontzip.encode(
    "reads.fastq", "reads.fastq.ontz",
    codec="fastq", threads=4, block_size="8M",
)
print(result.bytes_in, result.bytes_out, result.ratio, result.seconds)

# Verify every block (checksum failure returns VerifyResult(ok=False)).
report = ontzip.verify("reads.fastq.ontz")
assert report.ok, report.first_error

# Inspect container metadata as a dict (ontzip.info.v1).
meta = ontzip.info("reads.fastq.ontz")
print(meta["container"]["codec"], meta["block_count"], meta["raw_bytes"])

# Decode to a file (returns the output path) or to bytes.
out_path = ontzip.decode("reads.fastq.ontz", "reads.out.fastq")
raw = ontzip.decode("reads.fastq.ontz")

# Random access with a sidecar record index.
index = ontzip.index_build("reads.fastq.ontz", "reads.fastq.oidx")
record0 = ontzip.get_record("reads.fastq.ontz", 0, index="reads.fastq.oidx")
block0 = ontzip.get_block("reads.fastq.ontz", 0)

# Reference-guided codecs pass ref=; model-based codecs pass model=.
ontzip.encode("sample.bam", "sample.bam.ontz", codec="bam", ref="ref.fa")
ontzip.decode("sample.bam.ontz", "sample.dec.bam", ref="ref.fa")

# Region access needs a region index (e.g. VCF containers built with --index).
ontzip.encode("small.vcf", "small.vcf.ontz", codec="vcf", extra_args=("--index",))
region = ontzip.get_region("small.vcf.ontz", "chr1", 0, 1000)

# Raw escape hatch for any other CLI command.
proc = ontzip.run("codecs", "--json")
print(proc.stdout.decode())
```

### Choosing a backend

Every function accepts a keyword-only `backend=` (`"auto"`, `"lib"`, or
`"cli"`), and `Ontzip(..., backend=...)` sets it for the client:

```python
import ontzip

# auto (default): in-process libontzip when built, CLI fallback otherwise
ontzip.encode("reads.fastq", "reads.fastq.ontz", codec="fastq")

# force the in-process library (raises if the library or feature is unavailable)
ontzip.encode("reads.fastq", "reads.fastq.ontz", codec="fastq", backend="lib")

# force the subprocess CLI
ontzip.encode("reads.fastq", "reads.fastq.ontz", codec="fastq", backend="cli")
```

Under `backend="auto"` the library is used for:

- `encode` with a known codec, file input and output (not `"-"`), UTF-8 paths
  (input, output, `ref`, `model`), `timeout=None`, `block_size=None`, no
  `extra_args`, and `threads=None` or `1..64` (and not `codec="auto"` on a
  `PQT0` input; `signal-sf` on POD5 input also needs Python's stdlib
  `compression.zstd` to reconstruct the report).
- `decode` to a file path for any container format; `decode` to `bytes` for
  containers the ABI's buffer API accepts: ONTZ v1 containers whose codec is
  not BAM/BAM2/CRAM/POD5 and whose first block payload is not
  P5MD/P5FB/P5SG/SFMD (for example FASTQ, ONTR/signal, signal-sf, VCF, BED,
  FAST5, SLOW5, store, delta, fastq-nn). PQTZ table containers, raw CRAM
  input, and the other containers fall back to the CLI.
- `verify` and `info(..., json=True)`.

Everything else falls back to the CLI under `backend="auto"`: `index_build`,
`get_record`, `get_region`, `get_block`, `run`, `info(json=False)`,
`decode`/`verify` from stdin (`"-"`), any non-`None` `timeout`, `block_size=`,
`extra_args=`, `encode` to/from `"-"`, non-UTF-8 paths, and unknown codecs.
With `backend="lib"`, those calls raise `OntzipUnsupportedError`; a missing
library raises `OntzipLibraryError`; an unknown codec or out-of-range
`threads` raises `OntzipError` with `returncode=2` and the CLI's stderr
wording.

### Reusing one binary: the `Ontzip` class

Module-level functions resolve the binary and library on every call. `Ontzip`
binds a binary path, library, backend, and optional default timeout once:

```python
import ontzip

client = ontzip.Ontzip("/opt/ontzip/bin/ontzip", timeout=600)
client.encode("in.ontr", "out.ontz", codec="signal-fst2", threads=8)
assert client.verify("out.ontz").ok
raw = client.decode("out.ontz")

# In-process library client; no binary needed for encode/decode/verify/info.
lib_client = ontzip.Ontzip(backend="lib")
lib_client.encode("reads.fastq", "reads.fastq.ontz", codec="fastq")
```

Passing a non-existent or non-executable path to `Ontzip(...)` raises
`OntzipNotFoundError` immediately. With `bin_path=None`, the binary is
resolved with `find_binary()` for `backend="cli"`; for `backend="auto"` and
`backend="lib"` the binary is optional when the library is available
(`bin_path` is then `None`), and CLI-only calls raise `OntzipNotFoundError`.

### Stdin/stdout

`decode(input, output=None)` (or `output="-"`) streams the decoded bytes to
stdout and returns them as `bytes`. `encode(input, output)` accepts `"-"` for
either side, matching the CLI: `input="-"` reads the current process's stdin,
and `output="-"` streams the container to the current process's stdout while
the JSON report is captured from stderr. To feed stdin bytes or capture a
container stream in Python, use `run(..., input=...)`:

```python
raw = open("reads.fastq", "rb").read()
proc = ontzip.run("enc", "--codec", "fastq", "--json", "-", "reads.ontz", input=raw)
print(proc.stdout.decode())  # JSON report

proc = ontzip.run("enc", "--codec", "fastq", "reads.fastq", "-")
container_bytes = proc.stdout  # JSON report is on proc.stderr
```

## API reference

All paths accept `str`, `bytes`, or any `os.PathLike` (converted with
`os.fspath` / `os.fsdecode`). Functions accept a keyword-only `timeout`
(seconds) that kills the subprocess and raises `OntzipTimeoutError`, and a
keyword-only `backend` (`"auto"`, `"lib"`, or `"cli"`; default `"auto"`).
`timeout` applies to the CLI backend only: under `backend="auto"` any
non-`None` timeout selects the CLI, and under `backend="lib"` it raises
`OntzipUnsupportedError`.

### Data classes

- `EncodeResult(bytes_in, bytes_out, ratio, seconds, stdout)` (frozen
  dataclass). `bytes_in` is the raw input size (`raw_bytes`), `bytes_out` the
  container size (`comp_bytes`), `ratio = bytes_in / bytes_out` (`> 1` means
  smaller), `seconds` is the CLI-reported encoder time (`encode_ms / 1000`,
  excluding process startup and Python overhead), and `stdout` is the raw JSON
  encode report text (from stderr when `output="-"`).
- `VerifyResult(ok, blocks, blocks_ok, blocks_failed, raw_bytes, first_error="", elapsed_ms=0, stdout="")`
  (frozen dataclass). Mirrors `ontzip verify --json`.

### Functions

| Function | Returns | CLI call |
|---|---|---|
| `encode(input, output, codec="auto", threads=None, ref=None, model=None, block_size=None, extra_args=(), *, timeout=None, backend="auto")` | `EncodeResult` | `enc --codec <codec> --json [--threads N] [--ref F] [--model F] [--block-size N] [extra_args...] <input> <output>` |
| `decode(input, output=None, threads=None, ref=None, *, timeout=None, backend="auto")` | `bytes` if `output` is `None`/`"-"`, else output path `str` | `dec [--threads N] [--ref F] <input> [<output>]` |
| `verify(path, ref=None, *, timeout=None, backend="auto")` | `VerifyResult` | `verify --json [--ref F] <path>` |
| `info(path, json=True, *, timeout=None, backend="auto")` | `dict` (`ontzip.info.v1`) when `json=True`, else report text `str` | `info [--json] <path>` |
| `index_build(container, sidecar=None, ref=None, *, timeout=None, backend="auto")` | parsed JSON report `dict` | `index build <container> [sidecar] [--ref F] --json` |
| `get_record(container, ordinal, output=None, *, index=None, ref=None, timeout=None, backend="auto")` | `bytes` or output path `str` | `get-record <container> <ordinal> [out] [--index F] [--ref F]` |
| `get_region(container, chrom, start, end, output=None, *, index=None, ref=None, timeout=None, backend="auto")` | `bytes` or output path `str` | `get-region <container> <chrom> <start> <end> [out] [--index F] [--ref F]` |
| `get_block(container, seq, output=None, *, index=None, ref=None, timeout=None, backend="auto")` | `bytes` or output path `str` | `get-block <container> <seq> [out] [--index F] [--ref F]` |
| `run(*args, timeout=None, input=None, check=True, backend="auto")` | `subprocess.CompletedProcess` (`stdout`/`stderr` bytes) | `<binary> <args...>` |
| `find_binary()` | executable path `str` | discovery only |
| `find_library()` | shared-library path `str` | discovery only |

Notes:

- `backend="lib"` (or `"auto"` when the library is available) serves
  `encode`, `decode`, `verify`, and `info(json=True)` in-process through
  `libontzip`; the other functions are CLI-only and raise
  `OntzipUnsupportedError` with `backend="lib"` (they fall back to the CLI
  under `"auto"`).
- `encode`'s `extra_args` are appended before the positional paths (for
  example `("--verify", "--index")` or `("--profile", "max")`). They are not
  supported by the lib backend.
- `block_size` accepts an `int` (bytes) or a string with `K`/`M`/`G` suffix.
- `verify` returns `VerifyResult(ok=False, ...)` for a corrupted container
  because the CLI emits a JSON report and exits 1; it raises `OntzipError`
  only when there is no structured report (for example a missing file).
- `index_build` returns the parsed `index build --json` report; `sidecar=None`
  uses the CLI default `<container>.oidx`.
- `get_record`/`get_region`/`get_block` return `bytes` when `output` is `None`
  or `"-"`, otherwise write the file and return its path. `get_region`
  requires a region index in the sidecar (for example a VCF container encoded
  with `--index`); formats without region records fail with exit 1 and
  `OntzipError` (`region index not available`). `get_record`/`get_region`
  auto-detect `<container>.oidx` unless `index=` is given.
- `run` is the raw escape hatch: arguments are converted with `os.fspath` /
  `os.fsdecode` (or `str()` for other values), stdin can be supplied as
  `input=` bytes or text, and `check=False` returns non-zero processes instead
  of raising.

### `Ontzip(bin_path=None, *, timeout=None, backend="auto")`

A thin class with the same methods (`encode`, `decode`, `verify`, `info`,
`index_build`, `get_record`, `get_region`, `get_block`, `run`) bound to one
binary, library, backend, and optional default timeout. `bin_path=None`
resolves the binary with `find_binary()` for `backend="cli"`; for `"auto"`
and `"lib"` the binary is optional when the library is available. Attributes:
`bin_path` (`str | None`), `lib_path` (`str | None`), `backend` (`str`),
`timeout` (`float | None`). Each method also accepts a per-call `timeout=`
and `backend=`; a per-call `backend=` selects a fresh target for that call.
With `backend="auto"`, each call picks the lib or CLI path as described in
[Choosing a backend](#choosing-a-backend).

### Errors

- `OntzipError(RuntimeError)`: attributes `returncode` (`int | None`),
  `stderr` (`str`), `command` (`tuple[str, ...]`). Raised when the CLI exits
  non-zero, cannot be started, emits an unparseable JSON report, or (lib
  backend) when a `libontzip` ABI call returns a non-zero status. For lib
  failures `returncode` is the ABI status (`1` error, `2` usage) and `stderr`
  uses the CLI's wording (`ontzip: <message>`).
- `OntzipNotFoundError(OntzipError)`: no usable executable was found or the
  binary could not be started (`returncode` is `None`).
- `OntzipTimeoutError(OntzipError)`: the invocation exceeded `timeout`
  (`returncode` is `None`); the subprocess is killed.
- `OntzipLibraryError(OntzipError)`: `backend="lib"` was requested (or
  `ONTZIP_LIB` was set) and the shared library is missing, invalid, or could
  not be loaded (`returncode` is `None`). Under `backend="auto"`, a missing
  library silently selects the CLI; an invalid `ONTZIP_LIB` raises.
- `OntzipUnsupportedError(OntzipError)`: `backend="lib"` was requested for an
  option or function the C ABI does not expose (random access, `run`,
  `info(json=False)`, stdin/stdout, `block_size`, `extra_args`, `timeout`,
  non-UTF-8 paths, or a decode-to-bytes container the buffer API rejects).

## Exit codes

The wrapper maps the CLI's exit codes directly to `OntzipError.returncode`:

| Code | Meaning | Wrapper behaviour |
|---:|---|---|
| 0 | Success | Result returned (`verify` reports `ok` from JSON) |
| 1 | Runtime, I/O, container, or codec error | `OntzipError(returncode=1, stderr=...)`; `verify` returns `VerifyResult(ok=False)` when a JSON report is present |
| 2 | Usage error (unknown codec, bad block size, missing operand, bad option combination) | `OntzipError(returncode=2, stderr=...)` |
| 101 | Internal trap (bug; must never occur on malformed input) | `OntzipError(returncode=101, stderr=...)` |

`OntzipError.stderr` contains the CLI's diagnostic (for example
`ontzip: unknown codec: nope`).

## Streaming and memory behaviour

- **No daemon; `lib` runs in-process, `cli` spawns one subprocess per call.**
  With `libontzip` loaded, `encode`/`decode`/`verify`/`info(json=True)` make
  no subprocess call; CLI-only calls and fallbacks spawn the `ontzip`
  executable. Measured on macOS arm64 (this host): `ontzip codecs --json`
  median **3.3 ms** over 20 runs (min 2.9, max 3.7); `ontzip selftest` median
  **121.0 ms** (min 116.6, max 129.5).
- **File-to-file `encode` / `decode`** stream through the block pipeline with
  bounded in-flight memory (see the memory matrix in
  [ARCHITECTURE.md](ARCHITECTURE.md)); the Python wrapper only parses the
  JSON report and holds no payload bytes. The lib backend calls
  `ontzip_encode_file` / `ontzip_decode_file` directly.
- **`decode(input)` with `output=None`** returns the entire decoded output as
  a Python `bytes` object, so memory is proportional to the decoded size (the
  lib backend uses `ontzip_decode_buffer`, holding the container and decoded
  bytes in memory; containers the buffer API rejects use the CLI's stdout
  stream). For large files, pass an output path (or stream with `run` if you
  need a pipe).
- **Lib report reconstruction** (`backend="auto"`/`"lib"`): the C ABI does not
  return the CLI's `enc --json` / `verify --json` reports, so the package
  reconstructs them from `ontzip_info_json` plus small header reads — the
  input's first 256 KiB (up to 4 MiB when the header looks like FASTQ) for
  format/codec detection, and the first block's payload header for
  `fast5`/`slow5`/`fastq-nn` sizes and `signal-sf` rc/eb/x0 byte counts
  (P5SG v2 needs Python's stdlib `compression.zstd`). `encode_ms` /
  `elapsed_ms` are the measured in-process wall time rounded to whole
  milliseconds; `encode_mbps` is derived from it. All other report fields
  match the CLI.
- **`run(..., input=...)`** buffers the supplied stdin bytes in memory; the
  CLI reads stdin as a stream. `encode(..., output="-")` streams the container
  directly to the current process's stdout (not captured by the wrapper).
- **Random access helpers** return the extracted record/region/block as
  `bytes` when no output path is given; pass `output=` to write it to disk.
- **Timeouts** apply to the whole subprocess invocation; on expiry the child
  is killed and `OntzipTimeoutError` is raised. There is no built-in retry.
  The lib backend is synchronous and has no timeout (`timeout=` forces the
  CLI under `"auto"` and raises `OntzipUnsupportedError` under `"lib"`).
- **Threads** are per invocation (`threads=N`); thread pools are not shared
  between calls. The lib backend passes `threads` to the ABI (0/`None` uses
  the CLI default of 4).

## Native library (`ctypes`)

`make lib` builds `build/libontzip.dylib` (macOS) / `build/libontzip.so`
(Linux) and `build/libontzip.a` from the C ABI in `lib/capi.blood`; the header
is `include/libontzip.h` (ABI v1). Python can call it directly with `ctypes`
for in-process encode/decode/verify/info and buffer round-trips — no subprocess
startup. The full binding example and 13 tests are in
[`python/tests/test_libontzip_ctypes.py`](../python/tests/test_libontzip_ctypes.py):

```sh
make lib
python3 python/tests/test_libontzip_ctypes.py -v
```

```python
import ctypes
lib = ctypes.CDLL("build/libontzip.dylib")
lib.ontzip_version.restype = ctypes.c_char_p
print(lib.ontzip_version().decode())   # "1.0.1"
```

The ABI, ownership rules, thread-safety, error codes, and limitations are
documented in [C_LIBRARY.md](C_LIBRARY.md). The `ontzip` package uses this
ABI as its default (`backend="auto"`) in-process backend; see
[Choosing a backend](#choosing-a-backend) for the dispatch rules and
[Limitations](#limitations) for the cases that still use the CLI.

## Limitations

- **Lib backend coverage.** `libontzip` ABI v1 exposes file encode/decode/
  verify, buffer encode/decode, and JSON info only. Random access
  (`index_build`, `get_record`, `get_region`, `get_block`), `run`,
  `info(json=False)`, stdin/stdout (`"-"`), `block_size`, `extra_args`,
  timeouts, and non-UTF-8 paths stay CLI-only: they fall back under
  `backend="auto"` and raise `OntzipUnsupportedError` under `backend="lib"`.
- **Lib decode-to-bytes containers.** `ontzip_decode_buffer` rejects BAM,
  BAM2, CRAM, and POD5 containers, PQTZ table containers, raw CRAM input, and
  containers whose first block payload is P5MD/P5FB/P5SG/SFMD; `decode(...)`
  without an output path falls back to the CLI under `"auto"` and raises
  `OntzipUnsupportedError` under `"lib"`. Decoding to a file path works for
  every format, including PQTZ table containers.
- **Partial multi-block verify failures.** When `verify` fails on a container
  with some blocks still passing, the CLI reports the raw bytes of the
  verified blocks, which the ABI does not expose. Under `backend="auto"` (with
  a CLI binary available) the package re-runs the CLI verify to match the
  report exactly; with `backend="lib"` (or without a binary) `raw_bytes` is
  `0` for such failures. `ok`, `blocks`, `blocks_ok`, `blocks_failed`, and
  `first_error` always match.
- **`signal-sf` on POD5 and P5SG v2 containers** need Python's stdlib
  `compression.zstd` (Python 3.14+) only to reconstruct the CLI encode
  report's `rc_bytes` / `eb_bytes` / `x0_bytes` breakdown; without it,
  `signal-sf` encode on POD5 falls back to the CLI under `"auto"` (and raises
  `OntzipUnsupportedError` under `"lib"`). Decode, verify, and info of those
  containers work without it.
- **Error wording differences.** Lib failures synthesize the CLI's `stderr`
  text (`ontzip: <message>`) and use the ABI status as `returncode`
  (`1` error, `2` usage). The text matches the CLI's (`ontzip: I/O error`,
  `ontzip: codec error: CodecError.<Kind>`, `ontzip: unknown codec: <name>`)
  except that lib `stderr` has no trailing newline, `OntzipError.command` is
  `(library_path, "ontzip_<fn>")` instead of the CLI argv, and the exception
  message reads `libontzip <fn> failed with status N: <detail> (library: <path>)`
  instead of `ontzip exited with status N: <stderr> (command: <argv>)`. The
  lib `detail` for I/O errors includes the path.
- **Linux library.** `make lib` targets the host platform; `build/libontzip.so`
  is not cross-built by `make linux`, and the lib backend is only
  smoke-tested on macOS arm64 so far (see [C_LIBRARY.md](C_LIBRARY.md)).
- **`info` is shallow by default** (metadata and block headers only, like the
  CLI without `--deep`). Use `run("info", "--deep", path)` or the CLI directly
  for deep verification/format stats.
- **`get_region` needs a region index.** Sidecars without region records
  (for example FASTQ or BED) fail with exit 1; use `get_record`, `get_block`,
  or `decode`.
- **Model/ref arguments are plain paths.** They are passed through to the
  backend; validation and error messages come from the CLI or library.
- **Wheel installation outside the checkout** does not find `build/ontzip`
  or `build/libontzip.*` automatically; set `ONTZIP_BIN` / `ONTZIP_LIB` or
  put `ontzip` (and the library next to it) on `PATH`.

## Tests

The test suite uses only `unittest` (stdlib) and the tiny fixtures under
`tests/fixtures/`:

```sh
python3 -m unittest discover -s python/tests -v
```

Tests that need the binary skip cleanly (with `skipped 'ontzip binary not
found'`) when no executable is available; discovery/error-type tests still
run. The native `ctypes` smoke test lives in
`python/tests/test_libontzip_ctypes.py` (13 tests; needs `make lib`, skips
cleanly when `build/libontzip.dylib`/`.so` is absent). Backend selection,
in-process lib behaviour, and lib-vs-CLI parity are covered by
`python/tests/test_lib_backend.py` (17 tests: 5 backend/discovery unit tests
that always run, 7 lib-backend tests that need `make lib`, and 5 parity tests
that need both the library and the CLI; parity covers 21 encode cases —
`fastq`, `auto`, `signal`, `signal-scm2`, `vcf`, `bed`, `bam`, `bam2`, `cram`,
`pod5`, `fast5`, `slow5`, `fastq-nn`, `fastq-cons`, `store`, `delta`,
`ref-fastq`, `signal-sf`, `fast5-sf`, `slow5-sf`, gzip FASTQ — plus corrupt/
missing/garbage verify, auto fallback options, and module-level `backend=`
keywords). The ctypes test can also be run directly:

```sh
python3 python/tests/test_libontzip_ctypes.py -v
```

Against the final v1.0.0 build (Wave 9 H2g on `c420996`: `build/ontzip`
11,466,707 B sha256 `79bc926c…`), all 16 subprocess tests pass in ~0.6 s
(first run on the earlier Wave 8 H2f build `fd59bc10…`, re-run on the final
build). On the final v1.0.1 candidate (`Wave 10 H2h`, `build/ontzip`
11,533,043 B sha256 `bf2b6537…`, package version `1.0.1`, `build/libontzip.dylib`
built by `make lib`), the suite ran **29/29** tests (16 subprocess + 13
ctypes) in ~1.6 s. With the Wave 11D lib backend, discovery runs **46/46**
tests (16 subprocess + 13 ctypes + 17 lib-backend/parity), re-verified on the
Wave 11+12 H2i final tree (`main` `6d85ab1`: `build/ontzip` 11,666,019 B
`999bfd1d…`, `build/libontzip.dylib` 10,202,860 B `d540b3c6…`, package
version `1.0.1`): **46/46** in ~7.6 s; re-verified on the Wave 13+14 H2j final tree
(`main` `b2fbcf1`: `build/ontzip` 11,699,123 B `846289b7…`, `build/libontzip.dylib`
10,219,436 B `aa1a5024…`, `build/libontzip.a` 15,013,376 B `375aafd7…`, package
version `1.0.1`): **46/46** in ~6.4 s. Without the library built, the 13
ctypes and 12 lib/parity tests skip and 21 tests run (16 subprocess + 5
backend unit tests); without the CLI binary, the subprocess and parity tests
skip and the lib-backend tests still pass. The package `__version__` and
`pyproject.toml` version stay `1.0.1`. (Original Wave 11D numbers on the
Wave 10 H2h binaries `bf2b6537…` / `e7b0b5b7…`: 46/46 in ~8.6 s.)
