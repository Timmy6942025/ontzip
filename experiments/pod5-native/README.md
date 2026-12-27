# POD5 native-codec experiment (Track D1)

Standalone experiment for the native `.pod5` container path:

- `pod5_native.blood` + `main.blood` + `package.blood`: isolated Blood program that
  scans a POD5 layout through the C FFI (`pod5_layout_*`), reconstructs the original
  file by splicing the skeleton and per-row VBZ blobs (fallback rows use the stored
  original blob), and verifies byte-exact reconstruction against the input file.
- `baselines.py`: POD5 VBZ (`pod5` Python API), raw int16 extraction, SHA-256, stats.
- `run_baselines.sh`: reproducible FLAC -8 / zstd --ultra -22 / ontzip CLI baseline run.

The root package unloads `experiments/**`; this experiment has its own `package.blood`
and its own copy of `src/ffi/pod5_reader.c` so it builds independently.

## Build and run

```
cd experiments/pod5-native
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
blood check
blood build -o /tmp/ontzip-d1/pod5_native_exp
POD5_PATH=/Users/Timothy/ontzip/corpora/chrom_acc_576.pod5 /tmp/ontzip-d1/pod5_native_exp
POD5_PATH=/Users/Timothy/ontzip/corpora/wave2/plasmid_556.pod5 /tmp/ontzip-d1/pod5_native_exp
```

## Layout + VBZ recompress experiment

| Corpus | File bytes | Skeleton bytes | Blobs | Fallback rows | Samples | Layout open ms | Reconstruct ms | Reconstruct MB/s | Verify |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| `chrom_acc_576.pod5` | 245,311,232 | 199,640 | 2,413 | 0 | 282,753,070 | 1,046 | 1,183 | 207 | OK |
| `plasmid_556.pod5` | 556,222,416 | 123,691 | 2,290 | 4 | 654,130,945 | 2,736 | 2,181 | 254 | OK |

`layout_open_ms` includes the C layout scan and fallback detection (VBZ decode +
recompress compare for every row). `reconstruct_ms` includes VBZ recompression of all
non-fallback rows and byte-exact splice reconstruction; `verify: OK` means the
reconstructed bytes equal the original `.pod5` file.

## Baselines on the same files

All sizes are bytes; bits/sample uses the POD5 signal sample count. Throughput is
raw int16 sample bytes (samples × 2) per second. FLAC/zstd encode times are measured
on the compressor process with raw samples streamed from `baselines.py extract`; decode
times are measured on the decoder process writing raw samples to `shasum -a 256`.
Every baseline decode SHA-256 matches the raw sample SHA-256.

### `corpora/chrom_acc_576.pod5` (245,311,232 B; 282,753,070 samples; raw 565,506,140 B)

| Tool | Compressed B | bits/sample | vs original | Enc MB/s | Dec MB/s | Peak RSS |
|---|---:|---:|---:|---:|---:|---:|
| POD5 VBZ original file | 245,311,232 | 6.9406 | 100.00% | — | — | — |
| POD5 VBZ blobs (original) | 245,111,592 | 6.9350 | 99.92% | — | — | — |
| POD5 VBZ Python API (`vbz_compress_signal`) | 245,111,592 | 6.9350 | 99.92% | 913.3 | 1,051.7 | 1,234.7 MB |
| FLAC 1.5.0 `-8` raw int16 | 242,558,776 | 6.8628 | 98.88% | 73.8 | 174.0 | 2.7 MB |
| zstd 1.6.0 `--ultra -22 -T4` raw int16 | 288,690,528 | 8.1680 | 117.68% | 1.13 | 218.3 | 2,013.6 MB |
| **ontzip `--codec pod5` 4T** | **230,234,889** | **6.5141** | **93.85%** | **65.9** | **77.4** | **347.2 / 65.4 MB** |

### `corpora/wave2/plasmid_556.pod5` (556,222,416 B; 654,130,945 samples; raw 1,308,261,890 B)

| Tool | Compressed B | bits/sample | vs original | Enc MB/s | Dec MB/s | Peak RSS |
|---|---:|---:|---:|---:|---:|---:|
| POD5 VBZ original file | 556,222,416 | 6.8026 | 100.00% | — | — | — |
| POD5 VBZ blobs (original) | 556,098,725 | 6.8011 | 99.98% | — | — | — |
| POD5 VBZ Python API (`vbz_compress_signal`) | 556,098,922 | 6.8011 | 99.98% | 984.2 | 1,047.4 | 2,794.8 MB |
| FLAC 1.5.0 `-8` raw int16 | 553,602,435 | 6.7705 | 99.53% | 106.7 | 287.5 | 2.7 MB |
| zstd 1.6.0 `--ultra -22 -T4` raw int16 | 608,477,607 | 7.4417 | 109.39% | 1.78 | 446.5 | 2,605.2 MB |
| **ontzip `--codec pod5` 4T** | **514,970,977** | **6.2981** | **92.58%** | **63.0** | **87.6** | **671.3 / 61.3 MB** |

Notes:
- POD5 VBZ Python API numbers measure `vbz_compress_signal` / `vbz_decompress_signal`
  per signal row; the Python process RSS includes all raw and compressed rows held in
  memory. `read_s` (POD5 reader VBZ decode) was 0.620 s / 1.327 s for chrom / plasmid.
- ontzip CLI numbers are wall-clock `/usr/bin/time -l` on the exact commands in
  `run_baselines.sh` (clean run, no concurrent load); throughput is POD5 input bytes per
  second (raw ONTR bytes/s: chrom enc 152.0 / dec 178.4 MB/s; plasmid enc 148.2 /
  dec 206.0 MB/s); RSS is enc/dec maximum resident set size. `ontzip bench --codec pod5`
  (in-memory MemFs, 4T) measured chrom enc 35.9 / dec 36.2 MB/s and plasmid enc 59.3 /
  dec 70.6 MB/s; single-thread bench measured chrom 12.7 / 12.2 MB/s and plasmid
  21.1 / 26.5 MB/s.
- ontzip's default `--codec pod5` uses signal mode max (SEDG at 8 MiB blocks; SCM1 at
  >=24 MiB blocks). The current SEDG/SCM1 signal codec is the throughput bottleneck;
  Track D2 owns SIMD signal speed. The container path itself adds layout scan + VBZ
  recompression overhead (see experiment table above).
- `plasmid_556.pod5` has 4 VBZ rows whose libzstd 1.5.7 level-1 recompression differs
  from the original blob; those rows are stored verbatim as P5FB fallback chunks
  (1,090,970 B total) and spliced back byte-exactly.

## Verification (final build)

- `blood check` ok; `blood test` 165/165; `blood build -o build/ontzip`; `./build/ontzip selftest` 9/9.
- `tools/conformance.sh --experiment integrated-cli-pod5-4t --corpus pod5,pod5_wave1`:
  plasmid 514,970,977 B / 6.298 b/s / enc 43.8 / dec 68.9 MB/s / enc RSS 1.73 GB / dec RSS 61.8 MB / edges 15/15;
  chrom 230,234,889 B / 6.514 b/s / enc 55.8 / dec 66.9 MB/s / enc RSS 595.1 MB / dec RSS 65.0 MB / edges 15/15.
  (Conformance feeds stdin/stdout pipes; the file-path CLI numbers above are faster and use less enc RSS.)
- `integrated-cli-pod5-1t`: plasmid enc 29.8 / dec 38.4 MB/s; chrom enc 31.7 / dec 37.8 MB/s; edges 15/15.
- `integrated-cli-auto-4t` (auto-detect POD5, default signal mode fast): plasmid 527,712,878 B
  (6.454 b/s, enc 107.5 / dec 263.8 MB/s); chrom 232,686,072 B (6.583 b/s, enc 107.8 /
  dec 269.1 MB/s); edges 15/15.
- `run_redteam.py --group pod5`: 52 ok, 13 clean_fail, 3 accepted_invalid (all round-tripped
  losslessly), 0 traps/crashes/silent corruption.
- `fuzz_pod5.py --quick`: 1,221 file + 1,010 container payload mutations; 602 accepted_same,
  1,629 clean_fail, 0 traps/crashes/silent corruption.
- Structured numbers: `results.json`.
