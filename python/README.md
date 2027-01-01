# ontzip Python package

Pure-standard-library Python wrapper around ONTZ containers. No third-party
dependencies; requires Python 3.9+.

```sh
# from the repository root, after building the binary (`blood build -o build/ontzip` or `make build`)
pip install ./python
```

The package has two backends:

- `lib` — calls the native `libontzip` shared library in-process through
  `ctypes` (`make lib` -> `build/libontzip.dylib` on macOS / `.so` on Linux).
- `cli` — spawns the `ontzip` executable via `subprocess`.

`backend="auto"` (the default) uses `libontzip` when it is discoverable and
falls back to the CLI for CLI-only features (random access, `run`,
stdin/stdout, timeouts, `block_size`, `extra_args`, `info(json=False)`) or
containers the buffer API rejects. Both backends produce byte-identical
containers and matching reports.

Binary discovery order: `$ONTZIP_BIN`, `ontzip` on `PATH`, then
`<repo>/build/ontzip` when running from a source checkout. Library discovery
order: `$ONTZIP_LIB`, `<repo>/build/libontzip.dylib`/`.so`, then the library
next to the `ontzip` binary.

```python
import ontzip

result = ontzip.encode("reads.fastq", "reads.fastq.ontz", codec="fastq", threads=4)
print(result.bytes_in, result.bytes_out, result.ratio, result.seconds)

data = ontzip.decode("reads.fastq.ontz")          # bytes
ontzip.decode("reads.fastq.ontz", "reads.out.fastq")  # writes file, returns path

assert ontzip.verify("reads.fastq.ontz").ok
meta = ontzip.info("reads.fastq.ontz")            # parsed ontzip.info.v1 dict

# Explicit backend selection (keyword-only, also on every module function):
ontzip.encode("reads.fastq", "reads.fastq.ontz", codec="fastq", backend="lib")
ontzip.encode("reads.fastq", "reads.fastq.ontz", codec="fastq", backend="cli")
```

Also available: `index_build`, `get_record`, `get_region`, `get_block`, the
raw escape hatch `run(*args)`, `find_binary()`, `find_library()`, and the
`Ontzip(bin_path=None, *, timeout=None, backend="auto")` class. Errors raise
`OntzipError` with `returncode` (1 = runtime/I/O/codec error, 2 = usage error)
and `stderr`; subclasses are `OntzipNotFoundError`, `OntzipTimeoutError`,
`OntzipLibraryError`, and `OntzipUnsupportedError`.

Run the tests from the repository root:

```sh
python3 -m unittest discover -s python/tests -v
```

Full reference, backends, exit codes, streaming/memory behaviour, and
limitations: [../docs/PYTHON_API.md](../docs/PYTHON_API.md).
