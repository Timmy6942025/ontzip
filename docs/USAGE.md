# ONTZ Usage

Status: CLI reference for the final ONTZ v1 implementation (2026-12-26 14:30 UTC; `build/ontzip`
1,282,819 B, sha256 `2da1d505…`; `make linux` 1,692,240 B, sha256 `f71b453c…`). `enc`, `dec`,
`info`, `bench`, `selftest`, `pod5-to-ontr`, and `--help` work; STORE, DELTA, SIGNAL, and FASTQ
codecs work end-to-end (`HAS_SIGNAL=true`, `HAS_FASTQ=true`). `--codec auto` on ONTR emits
SIGNAL blocks (default signal mode `fast` = dwell `SDW1`; `--codec signal` = max compression:
`SEDG` for blocks < 24 MiB, `SCM1` for blocks >= 24 MiB), and `--codec auto` on FASTQ emits
FASTQ blocks (`FQZ1` for blocks < 16 MiB, `FQZ4` (cm) for blocks >= 16 MiB on template-header
inputs, `FQZ3` fallback). All signal modes share container codec ID `SIGNAL=1`; the block
payload magic (`SKAL`, `SDW1`, `SFST`, `SLVL`, `SFSH`, `SEDG`, `SCM1`) selects the decoder.
FASTQ payload magics are `FQZ1`, `FQZ4`, `FQZ3`, and legacy `FQZ2` (decode-only). `SKAL`
containers still decode; the current CLI encoder emits `SEDG`/`SCM1` for the max mode. FQZ4 (cm)
is hardened: malformed payloads fail cleanly with `CodecError.Invalid { reason: "fastq cm" }`
(4 trap classes fixed, 6 regression tests in `tests/fastq_cm_tests.blood`); `--codec auto`
validates an ONTR prefix and falls back to generic DELTA/STORE on a malformed ONTR header
(`auto_fake_ontr.bin` 48 -> 142 B delta=1, byte-exact round-trip). Root tests 129/129,
selftest 9/9. Streaming `dec` uses hardware CRC32C (`src/checksum_hw.c`, 14.1 GB/s) when
available and the perf-patched channel pipeline + raw-buffer pool + pure-Blood `xxh64_u2`.

## Synopsis

```
ontzip enc   [--codec auto|signal|signal-fast|signal-rice|signal-levels|signal-speed|signal-speed-rice|signal-edge|signal-scm|fastq|store|delta]
             [--signal-mode max|fast|rice|levels|speed|speed-rice|edge|scm] [--block-size N] [--threads N] [in] [out]
ontzip dec   [--threads N] [in] [out]
ontzip info  <file>
ontzip bench [--codec auto|signal|signal-fast|signal-rice|signal-levels|signal-speed|signal-speed-rice|signal-edge|signal-scm|fastq|store|delta]
             [--signal-mode max|fast|rice|levels|speed|speed-rice|edge|scm] [--block-size N] [--threads N] [--breakdown] [file]
ontzip selftest
ontzip pod5-to-ontr <in.pod5> <out.ontr> [--stride N] [--limit N]
ontzip --help | -h | help
```

- `in` and `out` are file paths. Omitted or `-` means stdin / stdout.
- `enc` reads raw input (ONTR v1 for `signal`, 4-line FASTQ for `fastq`, arbitrary bytes for
  `store`/`delta`) and writes an ONTZ v1 stream. It prints a one-line stats summary to stderr:
  `enc: <raw> -> <comp> bytes, <blocks> blocks (store=… signal=… fastq=… delta=…)`.
- `dec` reads an ONTZ v1 stream and writes the exact original bytes; stderr summary:
  `dec: <comp> -> <raw> bytes, <blocks> blocks`.
- `info` prints container metadata and the block table (stdout). It validates the file header
  CRC, block header CRCs/sequence/offsets, and (when present) the footer CRC/entries; it does
  **not** read block payloads, so a container with a corrupted payload still reports metadata
  (exit 0) while `dec` rejects it with `CodecError.ChecksumMismatch` (exit 1).
- `bench` runs encode + decode in memory (single-thread and multi-thread), verifies the
  round-trip, and prints size, ratio, MB/s, peak RSS, and round-trip status. It writes no output
  files. Input may be a file or `-` (stdin). `--breakdown` adds per-stage decode timings
  (`parse`, `codec_decode`, `comp_crc32c`, `raw_crc32c`, `raw_xxh64`) in ns and MB/s; the
  in-memory bench uses `std.hash` CRC32C, while streaming `dec` uses the hardware CRC32C
  (`CrcHw`) when available.
- `selftest` runs 9 built-in checks (CRC32C/XXH64 vectors, STORE/DELTA round-trip, empty block
  rejection, container round-trip, corruption/truncation detection, empty container round-trip)
  and exits non-zero on any failure.
- `pod5-to-ontr` converts a POD5 file to ONTR v1 (lossless raw-read interchange) so it can be
  encoded with `--codec signal`. `--stride N` keeps every Nth read (e.g. `--stride 4` reproduces
  `corpora/signal_subset.ontr` byte-exactly from `chrom_acc_576.pod5`); `--limit N` caps the
  number of reads. Prints `pod5-to-ontr: <n> reads` to stderr; missing/invalid args exit 1 with
  usage.

## Options

| Option | Values | Default | Meaning |
|---|---|---|---|
| `--codec` | `auto`, `signal`, `signal-fast`, `signal-rice`, `signal-levels`, `signal-speed`, `signal-speed-rice`, `signal-edge`, `signal-scm`, `signal-kalman`/`signal-max`, `fastq`, `store`, `delta` | `auto` | Codec selection. `auto` detects `"ONTR"` magic → SIGNAL (default mode `fast` = dwell), 4-line FASTQ → FASTQ, then DELTA, then STORE, picking the smaller result per block. `signal` = max compression (`SEDG` for blocks < 24 MiB; `SCM1` for blocks >= 24 MiB), `signal-fast` = dwell (fast decode, `SDW1`), `signal-rice` = Golomb-Rice (`SFST`), `signal-levels` = 540-context rANS (`SLVL`), `signal-speed` = SFSH rANS compact (fast decode, `SFSH` mode 4), `signal-speed-rice` = SFSH Rice (fastest encode/decode, `SFSH` mode 5), `signal-edge` = explicit `SEDG`, `signal-scm` = explicit `SCM1`. `signal-kalman`/`signal-max` are accepted aliases for the same max mode. All signal aliases write container/block codec ID `SIGNAL=1`; `dec` auto-detects the payload mode. |
| `--signal-mode` | `max`, `fast`, `rice`, `levels`, `speed`, `speed-rice`, `edge`, `scm` (aliases `kalman`, `dwell`) | `fast` for `auto`; `max` for `--codec signal` | Overrides the signal encoder mode. `max` = `SEDG` (< 24 MiB) / `SCM1` (>= 24 MiB): 56,273,581 B at 8 MiB blocks (6.5152 bits/sample, 5.95% below VBZ; ~90–100 MB/s 1T / ~326–357 MB/s 4T bench decode), 56,206,151 B at 32 MiB, 56,113,986 B at 64 MiB (6.4968 bits/sample); `fast` = dwell (56,818,260 B, 6.5783 bits/sample, ~364–485 MB/s 1T / ~1003–1682 MB/s 4T bench decode, ~642 MB/s 1T streaming), `rice` = Golomb-Rice (58,399,679 B, 6.7614 bits/sample, ~179–262 MB/s 1T / ~826–963 MB/s 4T), `levels` = 540-context rANS (`SLVL`, 56,655,076 B at 8 MiB / 56,250,698 B at 64 MiB, ~69–73 MB/s 1T / ~138–287 MB/s 4T), `speed` = SFSH rANS compact (57,364,988 B, 6.6420 bits/sample, 2.409x, 602–704 MB/s 1T / 2.64–2.92 GB/s 8T at 2 MiB blocks; 3.46 GB/s devnull observed under lower load), `speed-rice` = SFSH Rice (58,911,689 B, 6.8207 bits/sample, 2.346x, ~704 MB/s 1T / ~2384 MB/s 4T), `edge` = `SEDG`, `scm` = `SCM1`. Last flag wins (`--codec signal --signal-mode fast` = dwell; `--signal-mode max --codec signal-fast` = dwell). |
| `--block-size` | bytes, or integer with `K`/`M`/`G` suffix (e.g. `8M`, `16777216`) | `8388608` (8 MiB) | Nominal raw bytes per independent block. Validated `1024..67108864`. ONTR/FASTQ blocks extend to the next record boundary and are marked `BLOCK_FLAG_RECORD_ALIGNED`. |
| `--threads` | integer 1..64 | `4` | Worker threads for parallel block encode/decode. Output bytes are identical for any value (`bench` verifies single-thread and multi-thread containers are byte-identical). |

Notes:

- `--codec` and `--block-size` affect the encoded container; `dec` needs no codec flag because
  each block frame carries its codec ID.
- `--threads 1` gives single-thread throughput numbers; `--threads N` scales across blocks.
- Changing `--block-size` changes block boundaries and therefore compressed bytes, but never the
  decoded stream.
- The current encoder always writes the `OIDX` index footer (`flags=1`, `FLAG_INDEX`), including
  when output is stdout/`-`. The format and decoder support footer-less stream containers
  (`flags=0`); `info` reports `footer: absent` for them. (Whether `enc` to stdout should omit the
  footer is an open spine decision.)
- Both `--flag value` and `--flag=value` forms are accepted for `--codec`, `--signal-mode`,
  `--block-size`, and `--threads`.
- `--codec auto` on ONTR defaults to `signal-fast` (dwell) so the default CLI meets the
  single-thread decode speed target; use `--codec signal` or `--signal-mode max` for max
  compression (56.27 MB vs 56.82 MB at 8 MiB blocks, ~0.96% smaller, ~5x slower decode; 56.11 MB
  at 64 MiB blocks with `SCM1`).
- `--codec auto` validates an ONTR magic/version prefix as a complete ONTR stream; a generic
  file that merely starts with `ONTR\x01\x00\x00\x00` falls back to generic (DELTA/STORE)
  instead of failing. Explicit `--codec signal` still rejects malformed ONTR.
- `--codec auto` on FASTQ uses `FQZ1` for blocks < 16 MiB (default 8 MiB streaming path:
  87,700,166 B; 1T dec 424 MB/s clean harness / 308 MB/s locked streaming, 4T 785 MB/s clean
  harness / 578 MB/s locked streaming, RSS 26.5–58.9 MB) and `FQZ4` (cm) for blocks >= 16 MiB
  on template-header inputs (16 MiB: 83,059,897 B; 32 MiB: 82,764,716 B; 64 MiB: 82,311,743 B;
  3.3–4.0 MB/s, RSS 1.29–1.44 GB). FQZ3 remains the fallback/decode path (single-block
  84,083,787 B; 16M/32M/64M 86,521,250 / 85,690,004 / 85,036,759 B from the pre-FQZ4 build).
  FQZ4 is far slower and higher RSS than FQZ1; keep 8 MiB for streaming and use 32–64 MiB blocks
  when ratio matters.
- `info` validates header/footer CRCs and block header CRCs/sequence/offsets only; block payload
  CRCs (comp CRC32C, raw CRC32C, raw XXH64) are verified by `dec`.
- Streaming `dec` uses hardware CRC32C (`CrcHw`, 14.1 GB/s) when available; `bench`/in-memory
  decode uses `std.hash` CRC32C.

## Exit codes

Verified against `build/ontzip` (2026-12-26 14:30 UTC; 1,282,819 B, sha256 `2da1d505…`):

| Code | Meaning | Examples |
|---:|---|---|
| 0 | Success | Encode/decode/bench/info/selftest/help completed; checksums verified |
| 1 | Runtime, I/O, container, or codec error | Missing file (`ontzip: I/O error`), bad magic (`CodecError.BadMagic`), truncated container (`CodecError.Truncated`), checksum mismatch, malformed payload, `--codec signal` on non-ONTR input (`CodecError.Invalid { reason: bad ONTR magic }`), `info` on a footer-overflow container (`CodecError.Invalid { reason: footer length mismatch }`), `raw_len` DoS (`CodecError.Invalid { reason: raw length exceeds block size }`), corrupted SFSH rANS table (`CodecError.Invalid { reason: bad rANS freq table }`), corrupted SLVL table/metadata (`CodecError.Invalid { reason: levels length mismatch }`), corrupted SDW1 payload (`CodecError.Truncated`), corrupted FQZ4 (cm) payload (`CodecError.Invalid { reason: fastq cm }`) |
| 2 | Usage error | No args, unknown command (`ontzip: unknown command: frobnicate`), unknown codec (`ontzip: unknown codec: nope`), unknown signal mode (`ontzip: unknown signal mode: bogus (expected max\|fast\|rice\|levels\|speed\|speed-rice\|edge\|scm)`), bad block size (`ontzip: block size out of range (1024..67108864): 100`), missing operand, unknown option, same input/output file (`ontzip: input and output are the same file: <path>`; input preserved) |
| 101 | Internal trap (bug) | Bounds/overflow/assertion failure in Blood; must never occur on malformed input (fuzz-tested) |

On any non-zero exit, a diagnostic is written to stderr and no unverified decoded bytes are
emitted. A checksum failure aborts with `CodecError.ChecksumMismatch`.

## Container info

`ontzip info <file>` prints the file header, block table, and footer summary. Verified output on
a 38-byte STORE container (`--block-size 1024`):

```
file: /tmp/ontz_small.ontz
size: 150 bytes
format: ONTZ v1
codec: store (0)
flags: 1 (index: yes)
block_size: 1024
blocks: 1
raw_bytes: 38
payload_bytes: 38
ratio: 0.253x (raw/container)
codec_blocks: store=1 signal=0 fastq=0 delta=0
footer: valid
blocks:
  seq=0 offset=16 codec=store flags=0 raw=38 comp=38 crc=dbe83275
```

Verified output on the SIGNAL container (`enc --codec signal --block-size 8M --threads 4
corpora/signal_subset.ontr /tmp/sig8.ontz`, 2026-12-26 14:30 UTC; `SEDG` payload):

```
file: /tmp/sig8.ontz
size: 56273581 bytes
format: ONTZ v1
codec: signal (1)
flags: 1 (index: yes)
block_size: 8388608
blocks: 16
raw_bytes: 138208120
payload_bytes: 56272509
ratio: 2.456x (raw/container)
codec_blocks: store=0 signal=16 fastq=0 delta=0
footer: valid
blocks:
  seq=0 offset=16 codec=signal flags=1 raw=8870376 comp=3629421 crc=505f1555
  ...
```

With `--block-size 64M` the same command emits 2 `SCM1` blocks: `size: 56113986 bytes`,
`payload_bytes: 56113810`, `ratio: 2.463x`, `blocks: 2`, first block `seq=0 offset=16
raw=67960506 comp=27499660 crc=550c8b1b`.

`info` validates the file header CRC, block header CRCs/sequence/offsets, and footer CRC/entries.
It does not read block payloads: a container with a corrupted payload reports metadata (exit 0),
while `dec` verifies each block's comp CRC32C, raw CRC32C, and raw XXH64 and fails with
`CodecError.ChecksumMismatch` (exit 1).

Fields:

- `codec`: file header codec (`auto (255)`, `store (0)`, `signal (1)`, `fastq (2)`, `delta (3)`).
- `flags`: file header flags; `index: yes` when `FLAG_INDEX` (bit 0) is set.
- `raw_bytes` / `payload_bytes`: sum of block `raw_len` / `comp_len`.
- `ratio`: `raw_bytes / file size` (includes headers/footer).
- `codec_blocks`: count of blocks per codec ID.
- `footer`: `valid` (index present and CRC/entries checked) or `absent` (stream mode).
- Per-block line: `seq`, file `offset` of the 40-byte frame header, `codec`, `flags`, `raw`,
  `comp`, `crc` (raw CRC32C hex).

For a stream-mode file (`flags=0`, no footer), `info` scans block frames sequentially and reports
`footer: absent`. `info -` reads the container from stdin.

## Examples

### Verified today (STORE / DELTA)

```sh
# Generic file round-trip
./build/ontzip enc --codec delta --block-size 8M --threads 4 in.bin out.ontz
./build/ontzip info out.ontz
./build/ontzip dec --threads 4 out.ontz out.dec
cmp in.bin out.dec && echo "bit-exact"

# Pipe round-trip with SHA-256 verification (no temp files)
./build/ontzip enc --codec delta --block-size 8M corpora/signal_subset.ontr - \
  | ./build/ontzip dec - - \
  | sha256sum
sha256sum corpora/signal_subset.ontr

# Benchmark in memory (single-thread + multi-thread, round-trip verified)
./build/ontzip bench --codec delta --block-size 8M --threads 4 corpora/signal_subset.ontr
gzip -dc corpora/gm24631_271.fastq.gz \
  | ./build/ontzip bench --codec delta --block-size 8M --threads 4 -

# Self-test
./build/ontzip selftest
```

Example `bench` output (signal corpus, DELTA fallback, 2026-12-25 21:55 UTC):

```
bench: corpora/signal_subset.ontr
codec: delta (requested)
block_size: 8388608
blocks: 17
raw_bytes: 138208120
container_bytes: 73281262
ratio: 1.886x
codec_blocks: store=0 signal=0 fastq=0 delta=17
single_thread: enc 136.3 MB/s, dec 299.4 MB/s
multi_thread (4): enc 672.7 MB/s, dec 632.7 MB/s
peak_rss: 585.3 MB
round_trip: OK (CRC32C + XXH64 + memcmp)
```

### Signal (ONTR v1)

```sh
# Default auto mode on ONTR = signal-fast (dwell, SDW1)
./build/ontzip enc --codec auto corpora/signal_subset.ontr signal.ontz
./build/ontzip info signal.ontz
./build/ontzip dec signal.ontz signal.dec.ontr
cmp corpora/signal_subset.ontr signal.dec.ontr && echo "bit-exact"

# Explicit modes: signal = max (SEDG < 24 MiB; SCM1 >= 24 MiB), signal-fast = dwell (SDW1),
# signal-rice = rice (SFST), signal-levels = 540-context rANS (SLVL), signal-speed = SFSH rANS compact,
# signal-speed-rice = SFSH Rice, signal-edge = SEDG, signal-scm = SCM1
./build/ontzip enc --codec signal corpora/signal_subset.ontr signal_max.ontz
./build/ontzip enc --codec signal --block-size 64M corpora/signal_subset.ontr signal_max64.ontz
./build/ontzip enc --codec signal-fast corpora/signal_subset.ontr signal_fast.ontz
./build/ontzip enc --codec signal-rice corpora/signal_subset.ontr signal_rice.ontz
./build/ontzip enc --codec signal-levels corpora/signal_subset.ontr signal_levels.ontz
./build/ontzip enc --codec signal-speed corpora/signal_subset.ontr signal_speed.ontz
./build/ontzip enc --codec signal-speed-rice corpora/signal_subset.ontr signal_speed_rice.ontz
./build/ontzip enc --codec signal --signal-mode fast corpora/signal_subset.ontr signal_fast2.ontz

# Pipe round-trip with SHA-256 verification (no temp files)
./build/ontzip enc --codec signal corpora/signal_subset.ontr - \
  | ./build/ontzip dec - - \
  | sha256sum
sha256sum corpora/signal_subset.ontr

# Parallel encode/decode with 16 MiB blocks
./build/ontzip enc --codec signal --block-size 16M --threads 8 corpora/signal_subset.ontr signal.ontz
./build/ontzip dec --threads 8 signal.ontz - | wc -c

# Benchmark in memory (prints signal_mode; --breakdown adds per-stage decode timings)
./build/ontzip bench --codec signal corpora/signal_subset.ontr
./build/ontzip bench --codec signal --block-size 64M corpora/signal_subset.ontr
./build/ontzip bench --codec signal-speed --threads 8 --breakdown corpora/signal_subset.ontr
./build/ontzip bench --codec signal-fast corpora/signal_subset.ontr
./build/ontzip bench --codec signal-rice corpora/signal_subset.ontr
./build/ontzip bench --codec signal-levels corpora/signal_subset.ontr
./build/ontzip bench --codec signal-speed corpora/signal_subset.ontr
./build/ontzip bench --codec signal-speed-rice corpora/signal_subset.ontr

# Fast streaming decode: signal-speed (SFSH rANS), 8T, 1-2 MiB blocks
./build/ontzip enc --codec signal-speed --block-size 2M --threads 4 corpora/signal_subset.ontr /tmp/spd2.ontz
./build/ontzip dec --threads 8 /tmp/spd2.ontz - | shasum -a 256
```

### FASTQ

```sh
# Stream from gzip into ONTZ (never write the decompressed FASTQ to disk)
gzip -dc corpora/gm24631_271.fastq.gz \
  | ./build/ontzip enc --codec fastq --threads 4 - reads.ontz
# --codec auto on FASTQ also emits FASTQ blocks (87,700,166 B from 246,637,171 B, 2.81x at 8 MiB)
# Larger blocks use FQZ4 (cm): 16M -> 83,059,897 B; 32M -> 82,764,716 B; 64M -> 82,311,743 B
# (FQZ3 fallback: 16M 86,521,250 B; 32M 85,690,004 B; 64M 85,036,759 B)
gzip -dc corpora/gm24631_271.fastq.gz \
  | ./build/ontzip enc --codec fastq --block-size 64M --threads 4 - reads64.ontz

# Decode to a gzip stream and verify the decompressed bytes
./build/ontzip dec --threads 4 reads.ontz - \
  | gzip -c \
  | gzip -dc \
  | sha256sum
gzip -dc corpora/gm24631_271.fastq.gz | sha256sum

# Benchmark in memory (stdin input)
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 16M --threads 4 -
```

### POD5 → ONTR → ONTZ

```sh
# Convert POD5 to ONTR v1 (verified: --stride 4 reproduces signal_subset.ontr byte-exactly)
./build/ontzip pod5-to-ontr corpora/chrom_acc_576.pod5 /tmp/subset.ontr --stride 4
cmp /tmp/subset.ontr corpora/signal_subset.ontr && echo "byte-exact"
rm -f /tmp/subset.ontr

# Full file, then compress the signal
./build/ontzip pod5-to-ontr corpora/chrom_acc_576.pod5 chrom_acc_576.ontr
./build/ontzip enc --codec signal --threads 8 chrom_acc_576.ontr chrom_acc_576.ontz
./build/ontzip dec --threads 8 chrom_acc_576.ontz - | wc -c
```

(`chrom_acc_576.ontr` is ~565 MB raw; keep it out of the repo and delete it after use.
`tools/pod5_reader.c` also provides a standalone C converter with `--info`, `--vbz-bench`, and
`--vbz-roundtrip`; see the POD5 report.)

## Linux pipelines

ONTZ is a normal Unix filter: it reads stdin and writes stdout when paths are omitted or `-`.
Pipe decoded FASTQ into standard ONT tools; pipe their output into `ontzip enc` to archive.

### Dorado basecalling → ONTZ

```sh
# Basecall a POD5 directory and stream FASTQ straight into ONTZ
dorado basecaller dna_r10.4.1_e8.2_400bps_sup@v4.3.0 pod5_dir --emit-fastq \
  | ontzip enc --codec fastq --threads 8 - run.ontz

# Or write FASTQ.gz, then compress
dorado basecaller dna_r10.4.1_e8.2_400bps_sup@v4.3.0 pod5_dir --emit-fastq \
  | gzip > run.fastq.gz
gzip -dc run.fastq.gz | ontzip enc --codec fastq --threads 8 - run.ontz
```

### ONTZ → minimap2 → samtools

```sh
# Decode and align in one pipeline; sort to BAM
ontzip dec --threads 8 run.ontz - \
  | minimap2 -ax map-ont -t 8 ref.fa - \
  | samtools sort -@ 4 -o aligned.bam -

# Index and summarize
samtools index aligned.bam
samtools flagstat aligned.bam
```

### ONTZ → samtools / gzip

```sh
# Re-compress decoded FASTQ with gzip
ontzip dec run.ontz - | gzip > run.fastq.gz

# Convert to BAM via samtools
ontzip dec run.ontz - | samtools view -b -o reads.bam -

# Count reads without writing anything
ontzip dec run.ontz - | awk 'NR % 4 == 1 { n++ } END { print n }'
```

### Signal pipelines

```sh
# POD5 -> ONTR -> ONTZ -> ONTR (bit-exact)
ontzip pod5-to-ontr reads.pod5 reads.ontr
ontzip enc --codec signal --threads 8 reads.ontr reads.ontz
ontzip dec --threads 8 reads.ontz - | cmp - reads.ontr && echo "bit-exact"

# Verify a compressed archive without keeping the decoded file
ontzip dec reads.ontz - | sha256sum
```

### Static Linux binary

After `tools/build_linux.sh` (see [CROSSCOMPILE.md](CROSSCOMPILE.md)), copy
`build/ontzip-linux` to an `x86_64` Linux host and use it exactly like the macOS binary:

```sh
chmod +x ontzip-linux
gzip -dc run.fastq.gz | ./ontzip-linux enc --codec fastq --threads 8 - run.ontz
./ontzip-linux dec --threads 8 run.ontz - | minimap2 -ax map-ont ref.fa - | samtools sort -o aligned.bam -
```

Cross-compile commands:

```sh
export PATH="$HOME/.blood/bin:$PATH"
tools/build_linux.sh                      # x86-64-v3 (AVX2, Blood's x86-64 default)
BLOOD_CPU=generic tools/build_linux.sh    # baseline x86-64 (portable, no AVX2)
file build/ontzip-linux                   # ELF 64-bit LSB executable, x86-64, statically linked
```

`make linux` now succeeds with the vendored zstd 1.5.7 amalgamation (`third_party/zstd/`):
`build/ontzip-linux` is **1,692,240 B**, static x86-64 ELF stripped, sha256
`f71b453ca4b67ce3ec136de573d8f4ad124f827cf93963fc34c6dec8f4ff6731` (BLOOD_CPU=x86-64-v3 default;
`BLOOD_CPU=generic` for baseline x86-64). See [CROSSCOMPILE.md](CROSSCOMPILE.md) for the
recipe. Runtime execution on x86-64 Linux is still unverified locally (no `qemu-x86_64`/Docker).

## Troubleshooting

| Symptom | Cause / fix |
|---|---|
| `usage: ontzip <command> ...` and exit 2 | No args, unknown command/flag, or missing operand; check `ontzip --help` |
| `ontzip: unknown codec: X` (exit 2) | `--codec` must be `auto`, `signal`, `signal-fast`, `signal-rice`, `signal-levels`, `signal-speed`, `signal-speed-rice`, `signal-edge`, `signal-scm`, `signal-kalman`/`signal-max`, `fastq`, `store`, or `delta` |
| `ontzip: unknown signal mode: X (expected max\|fast\|rice\|levels\|speed\|speed-rice\|edge\|scm)` (exit 2) | `--signal-mode` must be `max`, `fast`, `rice`, `levels`, `speed`, `speed-rice`, `edge`, or `scm` (aliases `kalman`, `dwell`) |
| `ontzip: block size out of range (1024..67108864): X` (exit 2) | Use bytes or `K`/`M`/`G` suffix within 1024..67,108,864 |
| `ontzip: threads out of range (1..64): X` (exit 2) | `--threads` must be 1..64 |
| `ontzip: I/O error` (exit 1) | Missing/unreadable input or unwritable output path |
| `ontzip: codec error: CodecError.BadMagic` | Input is not an ONTZ v1 file (or not ONTR/FASTQ where expected) |
| `ontzip: codec error: CodecError.Truncated` | Input file or pipe was cut short; re-transfer the archive |
| `ontzip: codec error: CodecError.ChecksumMismatch` | Data corruption in the archive; the block cannot be decoded losslessly |
| `ontzip: codec error: CodecError.Invalid { reason: bad ONTR magic }` | `--codec signal`/`signal-fast`/`signal-rice`/`signal-levels`/`signal-speed`/`signal-speed-rice`/`signal-edge`/`signal-scm` need ONTR v1 input (starts with `"ONTR"`) |
| `ontzip: codec error: CodecError.Invalid { reason: truncated FASTQ record }` | `--codec fastq` needs complete 4-line FASTQ records |
| `ontzip: codec error: CodecError.Invalid { reason: raw length exceeds block size }` | Corrupted block header requests more raw bytes than the file's `block_size` (+4 MiB for record-aligned blocks); rejected before allocation (~2.5 MB RSS) |
| `ontzip: codec error: CodecError.BadHeader { reason: fastq header }` | Corrupted FASTQ header section (bad counts/indices/lengths); valid non-template headers are supported (raw-header fallback, `rcnt/scnt == 0` allowed) |
| `ontzip: codec error: CodecError.Unsupported { codec: 1 }` | Signal codec glue disabled (`HAS_SIGNAL=false`); run `make sync-codecs` |
| `ontzip: codec error: CodecError.Unsupported { codec: 2 }` | FASTQ codec glue disabled (`HAS_FASTQ=false`); run `make sync-codecs` |
| `ontzip: codec error: CodecError.Invalid { reason: footer length mismatch }` (from `info`, exit 1) | Footer block count/length is inconsistent with the file size (e.g. overflow attempt); rejected cleanly before allocation |
| High RSS with large `--block-size` or many threads | Peak RSS scales with in-flight block buffers; the channel pipeline caps in-flight blocks by block size and codec overhead and recycles raw buffers through a pool. Measured on `signal_subset.ontr` (138,208,120 B) with the final build: streaming `dec --threads 8` to a file uses 1 MiB 52.0 MB RSS, 2 MiB 51.4 MB, 4 MiB 43.6 MB, 8 MiB 59.9 MB; to stdout (`-`, devnull) 1 MiB 60.9 MB, 2 MiB 61.7 MB, 4 MiB 53.5 MB, 8 MiB 59.8 MB; `dec --threads 1` 2 MiB 15.5 MB (0.23 s, ~601 MB/s file). Perf handoff (load 4–18): 8T 2 MiB devnull 2.92 GB/s at 52.6–61.1 MB, pipe 2.64 GB/s at 51.1–60.9 MB; 1 MiB devnull 2.95 GB/s at 56.8–64.1 MB, pipe 2.60 GB/s at 50.6–53.1 MB; 1T 2 MiB devnull 704 MB/s, pipe 658 MB/s; 4T 2 MiB 2.64 GB/s devnull / 2.36 GB/s pipe. Under heavy sibling load (22–35) the same final build measured 2.15–2.29 GB/s devnull and 1.72–1.81 GB/s file, so absolute throughput is load-sensitive; all measured streaming RSS values are ≤ 64.1 MB (61.1 MiB). 16 MiB blocks use in-flight = 1, so threads do not speed them up |
| `ontzip: codec error: CodecError.Invalid { reason: bad rANS freq table }` | Corrupted SFSH rANS frequency table (a context sum != 8192 or a freq > 8192); rejected cleanly before building the decode table (red-team trap fix) |
| `ontzip: codec error: CodecError.Invalid { reason: levels length mismatch }` | Corrupted SLVL metadata/sample counts or frequency table; rejected cleanly (red-team trap fix) |
| `ontzip: codec error: CodecError.Truncated` on a `signal-fast` (SDW1) container | Corrupted SDW1 payload reaches the stream end; bounds-checked and rejected cleanly (red-team trap fix) |
| `ontzip: codec error: CodecError.Invalid { reason: fastq cm }` | Corrupted FQZ4 (cm) payload (bad header/sequence/quality lengths, impossible `total`/`n`, or truncated/oversized varint); bounds-checked before allocation and rejected cleanly (red-team trap fix, 6 regression tests in `tests/fastq_cm_tests.blood`) |
| `ontzip: codec error: CodecError.Invalid { reason: bad ONTR magic }` from `--codec auto` on a file starting with `ONTR\x01\x00\x00\x00` | Not expected: `--codec auto` validates the ONTR prefix and falls back to generic DELTA/STORE (byte-exact round-trip); only explicit `--codec signal`/`signal-*` rejects it |
| `info` says `footer: absent` | Archive is a footer-less stream container (`flags=0`); sequential decode works, random access does not. The current `enc` always writes the footer, so this only appears for containers produced by other tools/tests |
| `pod5-to-ontr` prints usage and exits 1 | Missing `<in.pod5>` or `<out.ontr>`; usage: `pod5-to-ontr <in.pod5> <out.ontr> [--stride N] [--limit N]` |
