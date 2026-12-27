# POD5 C reader + ONTR export + VBZ baseline

## Outcome

Delivered a dependency-free C11 POD5 v0.3 reader (no libpod5, no Arrow library; only libc + libzstd), a Blood FFI wrapper, a standalone C CLI, and 7 Blood tests. The C reader parses the POD5 container (signature, section markers, FlatBuffers footer, embedded Arrow IPC files), the Arrow IPC file format (FlatBuffers footer, schema, dictionary batches, record batches, all needed column types), and VBZ (zstd frame + SVB16 delta/zigzag). It also supports uncompressed POD5 (`large_list<int16>` signal). It writes ONTR v1 byte-for-byte identical to `tools/extract_pod5.py` for the same read selection.

Exact results (Apple M4 Pro, macOS arm64, Blood v0.0.23, libzstd 1.5.7/1.6.0):

- **Corpus read**: `corpora/chrom_acc_576.pod5` = 245,311,232 B, 966 reads, 282,753,070 samples, 565,506,140 raw int16 bytes. Signal table = 25 record batches / 2,413 signal rows (634 reads are multi-chunk, max 12 chunks); reads table = 1 record batch / 966 rows / 21 columns; 3 dictionary batches (pore_type, end_reason, run_info).
- **ONTR subset export**: `--stride 4` -> 242 reads, 69,097,518 samples, 138,195,036 raw bytes, 138,208,120 B file; `cmp` byte-exact against `corpora/signal_subset.ontr` (exit 0). Export time 0.32 s (first run) / 0.45 s (later run) = ~300–430 MB/s raw including VBZ decompression and ONTR write.
- **All 966 reads verified bit-exact** against Python pod5 0.3.49 via ctypes: read_id, channel, well, pore_type, end_reason, forced, read_number, start_sample, calibration offset/scale, median_before (including 18 NaN bit patterns), n_samples, signal_rows, and every signal sample. 0 mismatches.
- **Selection modes**: `--limit 5` matches `tools/extract_pod5.py --limit 5` byte-for-byte; `--stride 4 --limit 3` matches a Python selection of reads 0,4,8 byte-for-byte. Uncompressed POD5 (created with `pod5.Writer(SignalType.UncompressedSignal)`) exports byte-exact vs Python.
- **VBZ format confirmed**: zstd frame (magic `28 b5 2f fd`, content size present, no checksum) of payload = key buffer `ceil(n/8)` bytes (1 bit/value LSB-first; 1 = 2-byte value) + data buffer (1 byte if key 0, 2 bytes LE if key 1); zigzag delta with wrapping i16, first delta from 0. zstd level 1 via libzstd 1.5.7 and 1.6.0 both reproduce original POD5 blobs byte-for-byte. (The brief's 2-bit/4-value StreamVByte description is not the VBZ variant used here; SVB16 is 1 bit/value.)
- **VBZ baseline on subset**: **59,830,803 B = 0.8659 B/sample = 6.927 bits/sample = 2.310x** vs raw, byte-for-byte identical to `pod5.vbz_compress_signal` for all 242 reads (0 mismatches). Full file: **244,780,185 B = 0.8657 B/sample = 6.926 bits/sample**, matching SPEC.
- **VBZ speed** (C tool, single thread, raw bytes / wall s): encode from ONTR 1,065–1,280 MB/s; decode 390–678 MB/s (timing varies on shared machine); `--vbz-roundtrip` from POD5 (includes POD5 VBZ decode) ~335–406 MB/s.
- **Robustness**: 17,081 fuzz cases (truncations, every single-byte flip of a 14,560 B uncompressed POD5, 2,000 random multi-byte flips, 500 random garbage files, 5,000 random VBZ blobs) under ASan/UBSan: 0 crashes/sanitizer errors; 13,713 opened (mostly data-byte flips), 3,368 rejected cleanly. ASan/UBSan run on the real corpus subset export is byte-exact.
- **Blood tests**: 7/7 pass at root (`blood test tests/pod5_tests.blood`); `blood check` ok at root. `blood lint` exits 0 with `unwired_export` warnings for the pod5 wrapper functions (CLI not wired yet) and the 3 VBZ baseline helpers.

Commands:
```sh
cd ~/ontzip
export PATH="$HOME/.blood/bin:$PATH"
cc -std=c11 -O2 -Wall -Wextra -Werror -I src/ffi -I/opt/homebrew/include \
  tools/pod5_reader.c src/ffi/pod5_reader.c -L/opt/homebrew/lib -lzstd -o /tmp/pod5_reader
/tmp/pod5_reader corpora/chrom_acc_576.pod5 /tmp/subset_c.ontr --stride 4
cmp /tmp/subset_c.ontr corpora/signal_subset.ontr          # exit 0
/tmp/pod5_reader --vbz-bench /tmp/subset_c.ontr
# reads=242 samples=69097518 raw_bytes=138195036 vbz_bytes=59830803
# bytes_per_sample=0.8659 bits_per_sample=6.927 ratio=2.310x enc_mb_s=... dec_mb_s=... roundtrip=ok
/tmp/pod5_reader --vbz-roundtrip corpora/chrom_acc_576.pod5
# reads=966 samples=282753070 raw_bytes=565506140 vbz_bytes=244780185 ... roundtrip=ok
blood check && blood test tests/pod5_tests.blood
```

Files (working tree, no commits):
- `src/ffi/pod5_reader.h` — C API (`pod5_open/close/num_reads/num_samples/read_meta_at/read_signal_at/to_ontr`, `vbz_compress_bound/compress_into/compress/decompress`).
- `src/ffi/pod5_reader.c` — C11 reader + VBZ codec + ONTR writer (~1,500 lines).
- `src/pod5/pod5.blood` — Blood FFI wrapper (`ReadMeta`, linear `Reader`, `open`, `to_ontr`, `vbz_*`, `parse_ontr_args`, `run_pod5_to_ontr`).
- `tests/pod5_tests.blood` — 7 tests (VBZ vectors/edge/empty, corpus metadata+signal+VBZ size, ONTR limit 2, arg parsing, error paths).
- `tools/pod5_reader.c` — standalone C CLI (`convert`, `--info`, `--vbz-bench`, `--vbz-roundtrip`).
- Scratch: `experiments/pod5/` (own package.blood + copies for testing; root unloads `experiments/**`).

FFI symbols (all already in root `package.blood`): `pod5_open`, `pod5_close`, `pod5_num_reads`, `pod5_num_samples`, `pod5_read_meta_at`, `pod5_read_signal_at`, `pod5_to_ontr`, `vbz_compress_bound`, `vbz_compress`, `vbz_decompress`.

Handoff for spine: `docs/pod5/README.md` (exact CLI wiring patch, tested in `/tmp/ontzip_integration_test2`).

## PR

None. No commits made (per crew rules); all changes are in the working tree.

## Needs

1. **Spine/maintainer: wire `pod5-to-ontr` CLI** in `src/main.blood` and `src/io.blood` (exact patch in `handoffs/pod5/README.md`). Root `package.blood` FFI config is already in place; `blood check` and `tests/pod5_tests.blood` pass at root. The patch was verified end-to-end in a copy of the current root tree: `./ontzip pod5-to-ontr corpora/chrom_acc_576.pod5 /tmp/out.ontr --stride 4` -> 242 reads, byte-exact match with `corpora/signal_subset.ontr`.
2. **Linux cross-compile zstd dependency**: `src/ffi/pod5_reader.c` calls libzstd; there is no x86_64-linux-musl libzstd on this machine. Options: vendor zstd C sources into `Link.c_sources`, build static musl `libzstd.a` + `ONTZIP_LINUX_LDFLAGS="-L<dir> -lzstd"`, or guard/stub VBZ for cross builds. (Crosscompile thread documented the same blocker.)
3. **SPEC correction**: `docs/SPEC.md` says ONTR per-read metadata is 50 bytes (16 + 34); actual format (and `signal_subset.ontr`) is **54 bytes** (16 + 38-byte `<HBBBBiqffffI`). File size confirms `16 + 242*54 + 69,097,518*2 = 138,208,120`.

## Cost

$0.00 (no-charge route), 25,074,586 tokens, 123 turns at report time.

## Lesson

POD5 v0.3 is a container of embedded Arrow IPC files with a FlatBuffers footer; the signal table is chunked (reads reference absolute signal row indices via `list<uint64>`), so a reader must map row indices across 25 record batches and concatenate chunks. VBZ is SVB16 (1-bit keys + 1/2-byte data) inside a zstd level-1 frame with content size; libzstd 1.5.7 and 1.6.0 produce identical bytes. Blood `Link.c_sources`/`include_dirs`/`lib_dirs` must stay inside the package (symlinks are rejected); use `c_flags` for `-I/opt/homebrew/include` and `ld_flags` for `-L/opt/homebrew/lib`, and remember `Link.libs`/`ld_flags` are not serialized for the Linux cross-build.
