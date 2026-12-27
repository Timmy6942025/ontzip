# CRAM v3.1 native prototype (ONTZ experiment)

Native CRAM v3.1 writer + reader prototype with a thin Blood CLI wrapper. No htslib is linked; htslib 1.25 is used only as a reference implementation and as the external interop oracle (`samtools`). The C code links only zlib, bzip2, liblzma and libm.

## Layout

- `src/cram_common.h` — buffers, ITF8/LTF8, CRC32, MD5 helpers.
- `src/cram_md5.c` — MD5 for CRAM slice reference checksums.
- `src/cram_codecs.h`, `src/cram_codecs.c` — gzip/bzip2/lzma, rANS Nx16 (order 0/1, RLE, pack, CAT fallback), rANS 4x8/arith/fqzcomp stubs, block compression dispatch.
- `src/cram_tok3.c` — CRAM tok3 (method 8) name tokenizer decoder, rANS Nx16 path only (ported from htscodecs `tokenise_name3.c`).
- `src/cram_native.h`, `src/cram_native.c` — BAM reader, CRAM writer, CRAM reader, SAM formatter, stats getters.
- `src/main.blood` — Blood CLI (`encode`, `decode`, `stats`, `selftest`, `help`).
- `src/main_tests.blood` — Blood tests for CLI argument helpers.
- `package.blood` — Blood package + C FFI link configuration.

## Build and gates

```sh
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
cd <repo>/experiments/cram
blood check
blood lint
blood test
blood build -o build/cram
```

Observed gates: `ok: check`, `ok: 0 lint findings`, `ok listed=0 picked=2 executed=2 passed=2 failed=0 skipped=0 refused=0`, `ok: built cram.main -> build/cram`. The linker emits a benign macOS deployment-target warning for `/opt/homebrew/opt/xz/lib/liblzma.5.dylib` (built for macOS 26.0, binary targets macOS 15.0).

## CLI

```text
cram encode <in.bam> <ref.fa> <out.cram> [level=6] [mode=auto|gzip|rans] [max_records=2000] [max_bases=20000000]
cram decode <in.cram> <ref.fa> <out.sam|-> [--no-header]
cram stats <in.cram> <ref.fa>
cram selftest <in.bam> <ref.fa> <tmp.cram> <tmp.sam>
```

`decode` accepts `-` for stdout. `stats` decodes to `/dev/null` and prints the same counters. `selftest` encodes then decodes; it does not compare against the BAM (external SHA-256 checks below do that).

## What is Blood-native vs C FFI

- Blood-native: CLI argument parsing, mode/header-flag parsing, usage text, stats formatting, and the two unit tests.
- C FFI: all CRAM/BAM parsing, CRAM writing, codecs, MD5, tok3, SAM formatting, and stats counters.

## Writer subset

- CRAM v3.1 file definition, header container, data containers, EOF container.
- One slice per container; default chunking 2000 records or 20,000,000 bases; single reference per slice.
- `AP_delta=1`, `RN=1`, `RR=1` for mapped slices and `RR=0` for unmapped slices, `SM=1b874b931b`.
- Detached mates (`CF 0x2`, `MF=0`, `NS=-1`, `NP=0`, `TS=0`).
- `CF 0x1` quality array; `CF 0x8` `NO_SEQ` for `l_seq==0` (synthetic `N` bases and `QS=255` for the CIGAR query length; decoder discards them).
- `RG` series `-1` and `RG:Z` stored verbatim; all other tags stored verbatim.
- External blocks plus HUFFMAN constants; block compression picks the smallest of raw, gzip, and rANS Nx16 variants (order 0/1, RLE, pack, CAT fallback).

## Reader support

- CRAM v3.1 file definition, header container, containers/blocks with CRC checks, compression header `PM/DS/TE`, slice headers.
- Codecs: `NULL`, `EXTERNAL`, `HUFFMAN`, `BYTE_ARRAY_LEN`, `BYTE_ARRAY_STOP`, `BETA`, `SUBEXP`, `GAMMA`.
- Block methods: 0 raw, 1 gzip, 2 bzip2, 3 lzma, 5 rANS Nx16, 8 tok3 (rANS Nx16 path only; tok3 arith streams return an error).
- Not implemented: method 4 rANS 4x8, method 6 arith, method 7 fqzcomp, tok3 arith streams.
- Features: `FN/FC/FP/BS/IN/DL/BA/BB/MQ/HC/RS/PD/SC/QS/QQ`, mate xref, `RG:Z` append after generated `MD/NM`.
- `MD/NM` auto-generation matches `samtools view` default (`decode_md=auto`); stored-tag decode also matches `decode_md=0`.
- SAM output formatting includes `kputd`-style `B:f` and `%g` single `f`; optional header via `cram_decode_file_ex(..., include_header)`.

## Verification (exact commands and results)

All SHA-256 values below are over SAM text. `samtools` is 1.25 at `~/.homebrew/bin/samtools`.

### Writer -> htslib (samtools quickcheck + records SHA)

```sh
samtools quickcheck test/our_<name>.cram
samtools view -T <ref> test/our_<name>.cram | sha256sum
samtools view <in.bam> | sha256sum
```

| input | our CRAM | bytes | records | bases | quickcheck | records SHA-256 (both sides) |
|---|---|---:|---:|---:|---|---|
| `small.bam` | `our_small.cram` | 16,071 | 9 | 3,318 | ok | `fa7493d81a3c64f8489f5bcf07ec219eb87a1a69217f41e271069232af61ecf4` |
| `sample2k.bam` | `our_sample2k.cram` | 61,985,081 | 8,063 | 123,811,385 | ok | `1f90331a74d31ca5dc46919c238c001d172bc6339dffc8f7004db8392e6bd64e` |
| `demo_tumor.bam` | `our_tumor.cram` | 112,251,282 | 14,990 | 224,492,945 | ok | `6dfe71de4d8c7c15c70e22bbfe58ede9fed0b8a2a08c7b410902da2196e6ad94` |
| `demo_normal.bam` | `our_normal.cram` | 49,173,780 | 7,642 | 97,084,611 | ok | `7c707cf837530f4f73b021a9307a7a1133304711a381ab8da0bf0952989f800c` |
| `demo.bam` | `our_demo.cram` | 40,632,608 | 6,632 | 71,426,197 | ok | `557f9e5473d4186d401e3a62ff552caf531a8e1202e5c31f99ebd8de59c3bc6c` |

L9 writer outputs were also quickcheck-ok and records-SHA-identical: `blood_tumor_l9.cram` 112,114,361 B, `blood_normal_l9.cram` 49,129,184 B, `blood_demo_l9.cram` 39,896,329 B.

### htslib -> our reader (full SAM SHA)

```sh
./build/cram decode <cram> <ref> - | sha256sum
samtools view --no-PG -h -T <ref> <cram> | sha256sum
```

| CRAM | source | full SAM SHA-256 (both sides) |
|---|---|---|
| `our_small.cram` | our writer | `2ea0c5c2be92deb71903184180447661b6b5b0222bf46790b271e4f4c2c833cb` |
| `our_sample2k.cram` | our writer | `6d64bd081926e154bbd8c249182912aa486f2d3f6f4577529352a03394b7dcd7` |
| `our_tumor.cram` | our writer | `dc516cf2e22dd9e6ce6bff42ca5f60f1cf29c7ea6c1fa948e5f8805783a919a3` |
| `our_normal.cram` | our writer | `fb520c2a3edd142f4c86e771858e4ef22f4af677306ae87875926a4dec9c6895` |
| `our_demo.cram` | our writer | `7261aa7248eabd5335f3bef64bbe8da70307585af3b5f351e868322cde3240bb` |
| `tumor_default.cram` | samtools default | `1ad399a3cb8188b775b05b68a492ed059d935d5fddd81a3ef529c16c3bc5c267` |
| `normal_default.cram` | samtools default | `9bba6c96de1b97f346bc8c529fed7aa5993922b0142ddf3da03f5b8af65f9019` |
| `demo_default.cram` | samtools default | `85ff2e7688c5ad7ea89c0cac381f9156042116d42071dd9aa5a640d3b8fe6a22` |
| `sample2k_default.cram` | samtools default | `366a691c126772212c3b01d74de4a86d483b0d783c3416db51f60f598fff37de` |
| `small_lzma.cram` | samtools `use_lzma=1` | `b450737bf4a159be74a973f369691061cd9f6dc72b70dd02bab35cf0140058da` |
| `small_bzip2.cram` | samtools `use_bzip2=1` | `e983e61dd52f8605fcdd988dbfb14ba44bbda9ff7202dadf4c692afe2f68da17` |
| `small_rans.cram` | samtools `use_rans=1` | `c6ae9a44b0f1afd1da54255fe003a0e8dea1b4211ba1bef8fb118022a13ca94a` |

Stored-tag decode check: `samtools view --no-PG -h --input-fmt-option decode_md=0 -T chr20.fna tumor_default.cram` SHA-256 `62a8478dc3b73320afeb1dbda2d8c9770ac86cac711e1184d523bd6696eca06c` matched our reader.

Archive CRAM failure (expected): `sample2k_archive.cram` (methods 2,6,7,8) fails with `cram_decode: tok3 arith streams not implemented` / `block decompress failed method=8 csize=36929 usize=95127`.

## Measurements (Blood CLI, `/usr/bin/time -l`)

Corpora: `corpora/wave2/{demo_tumor.bam,demo_normal.bam,demo.bam}` with `chr20.fna` (tumor/normal) and `demo.fasta` (demo). `samtools` commands used default single-threaded CRAM (`samtools view -C -T ref -o out.cram in.bam`) and L9 (`--output-fmt-option level=9`). Decode times are to `/dev/null` (`cram stats` for ours; `samtools view -T ref -o /dev/null` for samtools).

| corpus | writer | bytes | bits/base | encode real s | encode RSS MB | decode real s | decode RSS MB |
|---|---|---:|---:|---:|---:|---:|---:|
| tumor | ours L6 auto | 112,251,282 | 4.0002 | 20.02 | 486.5 | 3.88 | 325.3 |
| tumor | samtools default | 110,211,099 | 3.9275 | 6.31 | 352.0 | 1.61 | 240.8 |
| tumor | samtools L9 | 109,816,421 | 3.9134 | 11.66 | 325.4 | 1.63 | 241.3 |
| tumor | ours L9 | 112,114,361 | 3.9953 | 72.39 | 623.3 | — | — |
| normal | ours L6 auto | 49,173,780 | 4.0520 | 9.62 | 566.8 | 2.16 | 244.3 |
| normal | samtools default | 48,205,530 | 3.9722 | 2.45 | 277.6 | 0.54 | 176.4 |
| normal | samtools L9 | 48,047,041 | 3.9592 | 5.51 | 218.7 | 0.59 | 178.1 |
| normal | ours L9 | 49,129,184 | 4.0484 | 26.40 | 563.6 | — | — |
| demo | ours L6 auto | 40,632,608 | 4.5510 | 13.88 | 513.7 | 5.99 | 604.6 |
| demo | samtools default | 53,936,643 | 6.0411 | 2.80 | 334.2 | 0.77 | 329.5 |
| demo | samtools L9 | 53,724,825 | 6.0174 | 5.16 | 412.4 | 0.71 | 330.4 |
| demo | ours L9 | 39,896,329 | 4.4685 | 30.47 | 681.4 | — | — |

Size deltas vs samtools default: tumor +1.851%, normal +2.009%, demo -24.666%. Vs samtools L9: tumor +2.217%, normal +2.345%, demo -24.369%.

The demo advantage is real and lossless (records SHA matches BAM). Block breakdown: our demo QS block is 32,120,012 B vs htslib's QS block 46,299,406 B (htslib internal content id 12 = `DS_QS`); both have ~107 MB uncompressed QS because `l_seq==0` records synthesize `QS=255` runs. Our rANS Nx16 variant search (RLE/pack/order) compresses those runs much better. Tumor/normal are slightly larger than htslib because our writer uses a simpler container/slice layout and does not implement all htslib transforms.

Encode/decode throughput is 3–5x slower than htslib (tumor encode 20.0 s vs 6.3 s; decode 3.9 s vs 1.6 s; demo decode 6.0 s vs 0.8 s) and RSS is higher on demo decode (605 MB vs 330 MB). This is a prototype, not a performance win.

## Limitations / next steps

- Writer: no multi-reference slices, no embedded reference, no BAM output, no full tag codec optimization, no multi-threading, no rANS 4x8/arith/fqzcomp writer.
- Reader: methods 4/6/7 and tok3 arith streams unimplemented; no BAM output; no index/region queries.
- Speed/memory: rANS Nx16 variant search is the main writer cost; reader allocates whole CRAM file and per-block buffers.
- Blood wrapper is intentionally thin; the codec is C FFI, not Blood-native.
