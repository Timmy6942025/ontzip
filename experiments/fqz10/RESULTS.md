# FQZ10 FASTQ ratio frontier (Wave 6A) — results

Branch `wave6a` (base `718cb91`). Goal: gm24631 container <= 76,332,808 B (-1.0% vs FQZ9
77,103,847 B) with zymo/16S no regression, byte-identical round-trips, FQZ9 v1/v2 archives
still decoding, speed within 1.5x of FQZ9.

## Outcome

| Corpus | FQZ9 container B | FQZ10 container B | Delta B | Delta % | bits/base FQZ10 |
|---|---:|---:|---:|---:|---:|
| `gm24631_271.fastq.gz` | 77,103,847 | **76,417,107** | -686,740 | **-0.891%** | 4.9697 |
| `zymo_gut_200k.fastq.gz` | 155,630,021 | **155,009,073** | -620,948 | **-0.399%** | 3.9033 |
| `bact_16s_barcode05.fastq` | 287,299,511 | **270,169,721** | -17,129,790 | **-5.962%** | 4.2164 |

The -1.0% gm target was **not reached**: 76,417,107 B is 84,299 B above 76,332,808 B. The
result is still a real -0.891% reduction on gm, with zymo -0.399% and 16S -5.962% (no
regression on any corpus). Round-trips and resource measurements are below.

## What changed

1. **SMix2 sequence coder** (`src/fastq/cons_smix.blood`, flag `DICT_FLAG_SMIX2 = 4` in
   `src/fastq/cons_seq.blood`; archive magic stays `FQZ9` v1/v2 so old archives still decode):
   19-context logistic mixer replacing the 9-context SMix for newly written archives:
   - exact contexts c4,c6,c8,c9,c10,c12,c5,c7,c11,c3,c2,c1;
   - hashed c14,c16,c13h (24-bit tables), match (16-base, 2^26 table), match2 (12-base,
     2^24 table), match3 (6-base, 2^22 table), position-in-read (256 contexts);
   - Laplace-1 count prior (`(n1+1)*4096/(n+2)`), count limit 28, mixer update shift 12,
     APM update shift 6, APM blend `(3*pmix+papm)>>2`;
   - counters packed as `u16` (`n0 | n1<<8`) in Blood, matching the C prototype bit-for-bit.
   New archives emit sequence-section flags `5` (empty dict + SMIX2); old FQZ9 archives
   (flags 1/2, old SMix) decode through the unchanged old path.
2. **LZMA_Alone model section** (`src/ffi/fqz10_lzma.c`, new FFI symbols
   `fqz10_lzma_compress`/`fqz10_lzma_decompress` in the existing `ontzip.bam.zstd.ZstdC`
   service; `encode_model_section`/`decode_model_section` in `src/fastq/nn_codec.blood`):
   model section `[u32 raw_len|0x80000000][LZMA_Alone preset 6]`; legacy zstd -19 model
   sections (high bit clear) still decode. Saves gm 3,997 B, zymo 2,540 B, 16S 5,135 B.
   macOS uses system liblzma (measured here); non-Apple static builds use the vendored LZMA
   SDK wrapper (`sf_lzma_alone_*`, valid LZMA_Alone, model section ~1.8 KB larger on gm).

## Section breakdown (archive bytes)

| Corpus | hdr | seq FQZ9 | seq FQZ10 | seq delta | qual (unchanged) | model FQZ9 | model FQZ10 | archive FQZ10 | container FQZ10 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| gm | 105,838 | 25,718,840 | 25,036,097 | -682,743 | 50,936,159 | 342,293 | 338,296 | 76,416,419 | 76,417,107 |
| zymo | 5,286,385 | 12,005,530 | 11,387,122 | -618,408 | 138,009,658 | 327,151 | 324,611 | 155,007,809 | 155,009,073 |
| 16S | 5,813,187 | 48,119,048 | 30,994,521 | -17,124,527 | 233,039,530 | 325,425 | 320,290 | 270,167,561 | 270,169,721 |

Quality bytes/bits are unchanged (same quality model and 160-feature MLP): gm 3.3126 b/q,
zymo 3.4753 b/q, 16S 3.6370 b/q. Header sections are unchanged. Container overhead is ONTZ
framing only (48 + 64 × blocks: 688 / 1,264 / 2,160 B).

## Measurements

Encode/decode commands: `gzip -dc corpora/... | ./build/ontzip enc --codec fastq-nn
--threads 4 - out.ontz` (gm/zymo) and direct path for 16S; `dec out.ontz - | shasum -a 256`.
All three encodes ran concurrently (12 worker threads total; host load 17–36 from sibling
jobs), so wall times are not quiet-host numbers; `/usr/bin/time -l` RSS and user/instruction
counts are recorded.

| Corpus | Enc wall (load) | Enc user CPU | Enc MB/s | Enc peak RSS | Dec wall (load) | Dec user CPU | Dec MB/s | Dec peak RSS | SHA-256 decoded |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| gm | 204.99 s (load 17–36) | 424.34 s | 1.203 | 1,371,570,176 B | 368.22 s (load 36–45) | 470.12 s | 0.670 | 1,355,284,480 B | `417e1b94…` match |
| zymo | 375.24 s (load 17–36) | 957.63 s | 1.897 | 2,043,428,864 B | 593.42 s (load 36–45) | 1,013.04 s | 1.199 | 1,928,478,720 B | `4fb5bda6…` match |
| 16S | 839.18 s (load 17–36) | 1,739.46 s | 1.239 | 2,633,678,848 B | 817.41 s (load 36–45) | 1,652.26 s | 1.271 | 2,429,894,656 B | `d8ea3349…` match |

Same-condition gm200 slice (quiet host, load ~4.5, 15,057,575 B raw, 4T): FQZ9 baseline enc
6.645 s (2.266 MB/s, RSS 145,571,840 B) / dec 6.478 s (2.324 MB/s, RSS 137,150,464 B) vs
FQZ10 enc 7.807 s (1.929 MB/s, 1.175x, RSS 1,007,534,080 B) / dec 7.127 s (2.113 MB/s,
1.100x, RSS 982,188,032 B); container 5,060,682 → 5,033,608 B (-0.536%). This suggests quiet
full-gm SMix2 overhead is ~1.1–1.2x (within 1.5x), while full-corpus concurrent wall times
above are dominated by running three 4T jobs plus sibling load; full-corpus RSS grows ~2x
because the SMix2 tables are fixed-size (~917 MB) even for smaller inputs.
FQZ9 reference (Wave 5C quiet 4T gm): enc 101.26 s (2.436 MB/s), dec 103.91 s (2.374 MB/s),
quiet RSS enc 705,167,360 B / dec 782,139,392 B; Wave 4C concurrent gm enc 328.4 s / dec
255.7 s, RSS enc 653,377,536 B / dec 778,518,528 B. SMix2 raises RSS (+~0.7 GB on gm, mostly
the 581 MB u16 count tables + 256 MB match table + 64 MB match2 table + 16 MB match3 table)
and adds CPU; wall times above are under concurrent load with three 4T jobs, so the speed
verdict vs the quiet 2.3–2.4 MB/s baseline needs a quiet-host rerun. Peak RSS increased on
all corpora (gm 1.37 GB vs 0.65–0.71 GB; zymo 2.04 GB vs 1.72 GB; 16S 2.63 GB vs 2.36 GB).

## Experiments (gm200 slice: 200 reads, 7,513,040 bases; full gm 123,012,560 bases)

C prototype `smix_exp*.c` was validated bit-exact against Blood (`cmp` on gm200 stream).
Full-gm C runs used the same sequence bytes and read lengths as Blood.

- Baseline old 9-context SMix stream: gm200 1,594,512 B; full gm 25,718,329 B (1.67257 b/b).
- SMix2 first port (12 contexts: c4..c16 hashed, c11 exact, c13h, match, match2; limit 40,
  APM 3:1): gm200 1,574,890 B (-19,622 B, -1.23%); full gm seq section 25,086,632 B
  (container 76,471,639 B, -0.820% vs FQZ9).
- Extended SMix2 chosen here: gm200 1,571,448 B (-3,442 B vs first port, -0.219%);
  full gm stream 25,035,870 B (1.62818 b/b), seq section 25,036,097 B.
- Rejected / measured alternatives:
  - Bigger match table 2^27: full gm 25,027,007 B (-8,863 B) for +256 MB table — rejected.
  - match2 table 2^26: full gm 25,035,751 B (-119 B) for +192 MB — rejected.
  - tbl25 (24→25-bit hashed tables): gm200 1,574,290 B (-600 B) for +~400 MB counts — rejected.
  - matchlen 12/14/18/20: 1,580,455 / 1,575,124 / 1,576,368 / 1,577,812 B (16 best).
  - mixer modes 1/2/3/4 (more weight sets): 1,577,063 / 1,574,890 / 1,577,845 / 1,579,502 B;
    mix-psym 1,575,200 B (rejected).
  - mb8 (8 match buckets) 1,575,067 B; order18 1,574,886 B; order20 1,574,932 B; RC/extra
    orders rejected earlier.
  - APM blend 1/3/4: 1,587,567 / 1,575,358 / 1,576,130 B; APM shift 3/5/7: 1,576,076 /
    1,574,621 / 1,575,114 B (shift 6 best in combination); APM2/context-APM variants worse
    (1,574,958–1,585,510 B).
  - Count limits 32/48/64 on first port: 1,574,947 / 1,574,987 / 1,575,307 B; final limit 28
    chosen after combined sweep (lim 28 1,571,448; 32 1,571,459; 24 1,571,546).
  - Weight shift 11/13: 1,576,128 / 1,574,898 B; prior a=0.25/1.0/0.125: 1,579,987 /
    1,574,267 / 1,587,813 B (a=1.0 chosen).
  - Quality model: per-read temperature oracle +0.00066 b/q and bias oracle +0.00070 b/q
    (~10 KB gm upper bound; per-read adaptation rejected); linear/product-of-experts mixing
    with classical context models always hurt; 5-bit embeddings saved 38,700 B model but cost
    0.00342 b/q (~52.6 KB gm), net worse; 6-bit embeddings retained. All-position quality
    retraining was not attempted (estimated <=~39 KB gm theoretical, time/memory risk).
  - Model compression: zstd -19 342,293 B vs LZMA_Alone 338,296 B (chosen); LZMA custom
    lc/lp/pb grid and gmean quantization not pursued (small upside).

## Compatibility / gates

- Legacy fixtures `tests/fixtures/legacy/fqz9.ontz` (v1) and `fqz9_v2.ontz` (v2) decode
  successfully with the new binary.
- New v1 and v2 archives: v2 random access round-trip covered by `blood test`; `--random-access`
  chunk bodies use SMix2 and LZMA model section.
- Gates (rebased onto origin/main `604a766` with Wave 6B BAMZ v5 + Wave 6C VCF4): `blood check`
  ok; `blood lint` 0 findings; `blood test --timeout 120` 271/271; `blood build -o build/ontzip`
  ok (11,564,883 B sha256 `0ffd15be…`); `./build/ontzip selftest` 34/34; `make linux` ok
  (build/ontzip-linux 11,625,616 B sha256 `47a44e3a…`, static x86-64; non-Apple path uses
  vendored LZMA SDK wrappers in src/ffi/sf_lzma.c because static musl builds have no liblzma).
- Note: the FQZ9 v1/v2 archive magic/version stays `FQZ9`/1–2; new archives are identified by
  sequence-section flag `SMIX2` (4) and model-section high bit, so no version bump was needed.
  Old FQZ9 binaries will reject the new SMIX2 flag (decode compatibility is one-way: new binary
  reads old archives; old binary does not read FQZ10 archives).
