# ontzip Python package

Pure-standard-library Python wrapper around the compiled `ontzip` CLI. No
third-party dependencies; requires Python 3.9+ and an `ontzip` executable.

```sh
# from the repository root, after building the binary (`blood build -o build/ontzip` or `make build`)
pip install ./python
```

The package calls the `ontzip` executable via `subprocess`. Binary discovery
order: `$ONTZIP_BIN`, `ontzip` on `PATH`, then `<repo>/build/ontzip` when
running from a source checkout.

```python
import ontzip

result = ontzip.encode("reads.fastq", "reads.fastq.ontz", codec="fastq", threads=4)
print(result.bytes_in, result.bytes_out, result.ratio, result.seconds)

data = ontzip.decode("reads.fastq.ontz")          # bytes (stdout stream)
ontzip.decode("reads.fastq.ontz", "reads.out.fastq")  # writes file, returns path

assert ontzip.verify("reads.fastq.ontz").ok
meta = ontzip.info("reads.fastq.ontz")            # parsed ontzip.info.v1 dict
```

Also available: `index_build`, `get_record`, `get_region`, `get_block`, the
raw escape hatch `run(*args)`, and the `Ontzip(bin_path)` class. Errors raise
`OntzipError` with `returncode` (1 = runtime/I/O/codec error, 2 = usage error)
and `stderr`.

Run the tests from the repository root:

```sh
python3 -m unittest discover -s python/tests -v
```

Full reference, exit codes, streaming/memory behaviour, and limitations:
[../docs/PYTHON_API.md](../docs/PYTHON_API.md).
