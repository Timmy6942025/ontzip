# ONTZ Platform & Ecosystem Layer (Wave 1 prototype)

Status: Wave 1 design + working prototype in `experiments/platform/` (2026-12-27, Wave 1 thread). Toolchain: Blood 0.0.25, zig 0.17.1, macOS arm64.
All numbers below come from saved logs in `experiments/platform/results/` and commands in this
document. The machine was shared with other crew threads; wall times are noisy, so user CPU time
and RSS from `/usr/bin/time -l` are reported alongside wall time where available.

## 1. What this layer is

`experiments/platform/` is a standalone Blood package (`ontzip_platform`) that turns the ONTZ v1
container and codecs into a reusable library + CLI surface:

| Module | Responsibility |
|---|---|
| `platform/profiles.blood` | User-facing profiles (`fast`, `balanced`, `max`, `archive`) mapped to concrete codec/mode/block-size plans per input format (24-row matrix). |
| `platform/registry.blood` | Versioned codec registry: container codec IDs, payload magics, payload versions, lifecycle status, random-access class, compatibility policy. |
| `platform/index.blood` | Footer block index reader, random-access `Reader` (block/range/record/read), sidecar `.oidx` record index builder/loader, FQZ5 sequential replay, POD5/BAM/BAM2/VCF payload dispatch. |
| `platform/info.blood` | Stable `ontzip.info.v1` JSON schema + text renderer, shallow/deep inspection, integrity report, sidecar auto-detection. |
| `platform/recovery.blood` | Resynchronizing recovery for truncated/corrupted containers, optional rebuilt container, `ontzip.recovery.v1` JSON report. |
| `platform/api.blood` | High-level encode/decode/verify API (file, bytes, stdin/stdout), gzip FASTQ auto-decompression, atomic file output, validation. |
| `platform/interop.blood` | `pod5 -> ontr` wrapper and pure-Blood `bam -> sam` converter (raw/BGZF BAM or ONTZ BAM/BAM2 container). |
| `platform/cli.blood`, `main.blood` | Thin CLI over the library: `enc`, `dec`, `info`, `verify`, `profiles`, `codecs`, `index`, `get-*`, `recover`, `table`, `bam2sam`, `pod5-to-ontr`, `bench-random`, `bench-recovery`, `selftest`. |

Because Wave 1 forbids editing root shared files and Blood rejects symlinks and `.Path` deps
without a root workspace file, the package compiles a copy of root `src/` under
`experiments/platform/src/` (3.8 MB snapshot, 66 `.blood` files). The only source change in that
copy is one additive public wrapper in `experiments/platform/src/bam/v2.blood`:

```blood
pub fn decode_block_public(header: BlockHeader, comp: [u8], br: ontzip.bam.ref.BamRef) -> DecodedBlock
```

Wave 2 should expose the same wrapper in root `src/bam/v2.blood` (or make `decode_block` public)
so the platform package can depend on root `src/` directly instead of a snapshot.

## 2. Quick start

```sh
cd experiments/platform
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
blood check
blood build -o build/ontzip-platform
./build/ontzip-platform selftest          # selftest: 25/25 passed
```

Encode/decode with a profile (file or `-` for stdin/stdout):

```sh
./build/ontzip-platform enc --profile balanced --threads 4 --json in.fastq out.ontz
./build/ontzip-platform dec --threads 4 out.ontz decoded.fastq
./build/ontzip-platform info --json --deep out.ontz
./build/ontzip-platform verify --json out.ontz
```

Random access and recovery:

```sh
./build/ontzip-platform index build out.ontz --json
./build/ontzip-platform get-block out.ontz 0 block.bin
./build/ontzip-platform get-range out.ontz 4096 4096 range.bin
./build/ontzip-platform get-record out.ontz 500 record.fastq
./build/ontzip-platform get-read out.ontz <uuid> read.ontr
./build/ontzip-platform recover broken.ontz recovered.ontr --rebuild --json
./build/ontzip-platform bench-random out.ontz --samples 50 --range-len 4096 --json
./build/ontzip-platform bench-recovery out.ontz --json
```

Interop and table mode:

```sh
./build/ontzip-platform pod5-to-ontr chrom_acc_576.pod5 chrom.ontr --stride 4
./build/ontzip-platform bam2sam --ref demo.fasta in.bam out.sam
./build/ontzip-platform table enc --mode auto happy_200k.pqt0 happy.pqtz
./build/ontzip-platform table dec happy.pqtz happy.dec.pqt0
```

CLI notes:

- File outputs are written to a sibling temp file (`<out>.tmp.<ns>`) and renamed on success;
  failed `enc`/`dec` leaves no partial output and preserves any existing output file.
- `enc` auto-decompresses gzip FASTQ/ONTR inputs in memory (single or multi-member gzip) and
  reports `format: fastq`/`ontr`; gzip + `--ref` and gzip + `fastq-cons` are rejected with a
  clear message (pipe `gzip -dc` for those).
- `--ref` is validated: only FASTQ and BAM/BAM2 inputs accept it, and incompatible explicit
  `--codec` values are rejected with exit code 2.
- `PAR1` (Parquet) and `PQT0` (ONTZ table interchange) inputs are detected and reported as
  `format: parquet` / `format: pqt0`; generic `enc` stores their bytes as-is. Use `table enc`
  for PQT0 columnar compression (2,679,418 B on `happy_200k.pqt0` vs 46.3 MB generic).
- `table` rejects `--threads`, `--ref`, and unknown `--mode` values (including `--mode sam`)
  instead of silently ignoring them.
- `info`, `index`, `get-*`, and `bench-*` need a seekable file; `enc`/`dec`/`table` accept
  stdin/stdout. Reports go to stderr when the binary output is stdout.

## 3. Library API

`ontzip.platform.api` is the high-level entry point. Options are plain structs:

```blood
let opts = ontzip.platform.api.EncodeOptions.with_profile(ontzip.platform.profiles.PROFILE_BALANCED)
opts.threads = 4
let rep = ontzip.platform.api.encode_file("in.fastq", "out.ontz", opts)?
let dec = ontzip.platform.api.decode_file("out.ontz", "decoded.fastq", ontzip.platform.api.DecodeOptions.default())?
```

In-memory API (generic, ONTR, FASTQ, VCF decode):

```blood
let cont = ontzip.platform.api.encode_bytes(raw_bytes, opts)?
let raw = ontzip.platform.api.decode_bytes(cont.view_of(), ontzip.platform.api.DecodeOptions.default())?
```

Inspection, verification, recovery, random access:

```blood
let doc = ontzip.platform.info.info_file("out.ontz", true, "", "")?
let vr = ontzip.platform.api.verify_file("out.ontz", "")?
let rr = ontzip.platform.recovery.recover_file("broken.ontz", "recovered.ontr", true, "")?
let r = ontzip.platform.index.Reader.open("out.ontz", "")?
let block = r.decode_block(0)?
let range = r.read_range(4096, 4096)?
```

Interop:

```blood
let st = ontzip.platform.interop.bam_to_sam_file("in.bam", "out.sam", "ref.fa")?
let st2 = ontzip.platform.interop.pod5_to_ontr("in.pod5", "out.ontr", 4, 0)?
```

### API ergonomics

- Minimal encode/decode snippet: 2 calls (`encode_file` + `decode_file`) or 2 calls for bytes
  (`encode_bytes` + `decode_bytes`); options default to `balanced`, 4 threads.
- Platform modules total 5,227 lines (`wc -l platform/*.blood main.blood`), including the CLI
  (1,516 lines) and index (1,120 lines); the library API surface is 708 lines (`api.blood`).
- Warm `blood check`: 0.02 s; warm `blood build`: 0.70 s; binary `build/ontzip-platform`:
  3,537,212 B (Blood 0.0.25, macOS arm64). A cold build + selftest took ~9.8 s in this session.
- CLI process overhead vs in-process API: `get-block` on `signal_fast.ontz` took 0.00–0.01 s
  wall (3 runs) while the in-process block decode median is 4,007 µs; `get-record` on
  `fastq_fast.ontz` took 0.02–0.03 s wall vs 76,389 µs in-process record median (the CLI
  includes process start + index load + block decode); `info` took 0.00–0.01 s.
- C ABI option (from `docs/BLOOD.md`): `blood pkg add abi` + `@derive(abi.C)` produces a
  532,648 B staticlib + header or 118,377 B cdylib for embedding; the platform package currently
  builds a 3.5 MB executable and exposes the same functions as a Blood library.

## 4. Profiles

`profiles.resolve(profile, format, has_ref, threads)` maps the four user profiles to concrete
plans. `archive` = `max` codec + post-encode verification + sidecar record index.

| Profile | ONTR | FASTQ | BAM | VCF | POD5 | Generic/Parquet/PQT0 |
|---|---|---|---|---|---|---|
| `fast` | SIGNAL SFSH speed, 2 MiB | FQZ1 8 MiB | BAMZ v1 32 MiB | VCF1 8 MiB | POD5 SDW1 8 MiB | AUTO 8 MiB |
| `balanced` | SIGNAL SCM3 8 MiB | FQZ4 v2 32 MiB | BAMZ v1 16 MiB | VCF1 32 MiB | POD5 SCM3 8 MiB | AUTO 16 MiB |
| `max` | SIGNAL SCM2 64 MiB | FQZ4 v2 64 MiB | BAMZ v2 32 MiB | VCF1 64 MiB | POD5 SCM3 64 MiB | AUTO 32 MiB |
| `archive` | SIGNAL SCM2 64 MiB + verify + index | FQZ4 v2 64 MiB + verify + index | BAMZ v2 32 MiB + verify + index | VCF1 64 MiB + verify + index | POD5 SCM3 64 MiB + verify + index | AUTO 32 MiB + verify + index |

`./build/ontzip-platform profiles --json` emits the full 24-row matrix with descriptions.

### Measured profile results

All round-trips verified by SHA-256 against the original raw bytes (or raw BAM `gzip -dc` for
BAM). Enc/dec times are wall ms from `--json`; RSS is `/usr/bin/time -l` peak.

#### Signal — `corpora/signal_subset.ontr` (138,208,120 B, 242 reads, 69,097,518 samples)

| Profile | Bytes | Blocks | Enc ms (MB/s) | Dec ms (MB/s, 4T) | RSS enc/dec MB | Index |
|---|---:|---:|---:|---:|---:|---|
| fast | 57,484,252 | 54 | 377 (366.6) | 187 (739.1) | 31.5 / 31.8 | 242 recs, 8,136 B |
| balanced | 56,307,718 | 16 | 6,020 (23.0) | 427 (323.7) | 77.8 / 78.5 | 242 recs, 7,224 B |
| max | 56,092,001 | 2 | 9,122 (15.2) | 883 (156.5) | 137.2 / 198.3 | not built |
| archive | 56,092,001 | 2 | 8,634 (16.0) + verify/index (11.77 s wall) | 1,678 (82.4) | 141.8 / 198.0 | 242 recs, 6,888 B |

Strongest specialized competitor on the exact same file: **FLAC 1.5.0 `-8` = 59,259,707 B**
(measured: `ontr_raw.py signal_subset.ontr | flac -8 --force-raw-format --endian=little
--sign=signed --channels=1 --bps=16 --sample-rate=5000 -c -` → 59,259,707 B). ONTZ balanced is
5.0% smaller, max 5.34% smaller, fast 3.0% smaller. Docs baselines: VBZ 59,830,803 B, zstd -19
72,118,275 B.

#### FASTQ — `corpora/gm24631_271.fastq.gz` (111,565,984 gz; 246,637,171 raw B; 3,886 records)

Streamed via `gzip -dc corpora/gm24631_271.fastq.gz | enc -`; wall time includes gzip.

| Profile | Bytes | Blocks | Enc wall/user ms | Dec wall/user ms (MB/s wall) | RSS enc/dec MB | Index |
|---|---:|---:|---:|---:|---:|---|
| fast | 87,700,166 | 30 | 3,677 / 2,280 | 786 / 750 (313.8) | 55.9 / 56.8 | 3,886 recs, 16,328 B |
| balanced | 86,705,711 | 8 | 39,162 / 12,960 | 6,492 / 2,810 (38.0) | 165.0 / 159.4 | 3,886 recs, 15,800 B |
| max | 85,626,905 | 4 | 35,603 / 13,120 | 9,451 / 3,050 (26.1) | 244.5 / 177.9 | 3,886 recs, 15,704 B |
| archive | 85,626,905 | 4 | 40,893 / 21,490 + verify/index (78.92 s wall) | 12,543 / 3,580 (19.7) | 273.5 / 186.6 | 3,886 recs, 15,704 B |

Strongest specialized competitor on the exact same file: **SPRING arm64 `-c -l -g -t 1` =
85,078,528 B** (measured: `spring-arm64 -c -i gm24631_271.fastq.gz -o archive.spring -g -l
-t 1 -w ...` → 85,078,528 B). ONTZ max/archive is +0.64% vs SPRING (not smaller), balanced
+1.9%, fast +3.1%. Docs baselines: zstd -19 98,851,859 B, gzip -9 111,565,984 B, FQZ4 v2
single-block 84,033,924 B (-1.23% vs SPRING; not produced by the streaming 64 MiB max profile).

#### BAM — `corpora/wave2/demo.bam` (69,977,139 BGZF; 128,498,002 raw B; 6,632 records)

`--ref corpora/wave2/demo.fasta`; decoded raw BAM SHA-256 matches `gzip -dc demo.bam`
(`cdb6ed56…`).

| Profile | Bytes | Blocks | Enc ms (MB/s) | Dec ms (MB/s, 4T) | RSS enc/dec MB | Index |
|---|---:|---:|---:|---:|---:|---|
| fast | 39,582,837 | 4 | 5,034 (25.5) | 1,542 (83.3) | 543.0 / 1,059.6 | 6,632 recs, 160 B (counts) |
| balanced | 39,734,885 | 8 | 7,561 (17.0) | 1,474 (87.2) | 414.0 / 916.1 | 6,632 recs, 256 B (counts) |
| max | 35,435,672 | 4 | 168,891 (0.76) | 212,223 (0.61) | 969.5 / 763.2 | not built |
| archive | 35,435,672 | 4 | 185,745 (0.69) + verify/index (1,063.9 s wall) | — | 967.1 / — | 6,632 recs, 160 B (counts) |

`demo_tumor.bam` (207,601,904 BGZF; 382,070,490 raw B; 14,990 records; `--ref demo.fasta`):

| Profile | Bytes | Blocks | Enc ms (MB/s) | Dec ms (MB/s, 4T) | RSS enc/dec MB |
|---|---:|---:|---:|---:|---:|
| fast | 109,754,801 | 12 | 5,229 (73.1) | 1,375 (277.9) | 1,358.4 / 1,246.9 |
| balanced | 110,145,244 | 23 | 5,503 (69.4) | 1,470 (259.9) | 1,042.1 / 1,013.4 |

Competitor on the exact same `demo_tumor.bam`: **CRAM v3.1 level 9 = 109,813,798 B** (measured:
`samtools view -C -T demo.fasta -@ 4 -O cram,level=9 -o tumor.cram demo_tumor.bam`; encode
3.23 s wall / 7.50 s user, decode 0.37 s wall / 0.98 s user, SAM SHA matches `samtools view`).
ONTZ fast is 0.05% smaller than CRAM L9; balanced is +0.30%. Docs baselines: BGZF 207,601,904 B,
CRAM v3.1 default 110,211,169 B, BAMZ v2 96,243,396 B (not re-run here; BAMZ v2 is ~0.6 MB/s
4T decode on demo.bam, so tumor BAMZ v2 was not re-run in this session).

#### VCF — `corpora/wave2/giab_hg001_happy.vcf.gz` (102,304,634 BGZF; 1,160,380,574 raw B; 5,856,769 records)

Decoded to stdout and piped to `shasum -a 256` (no 1.16 GB file written); all four profiles
match raw SHA-256 `de5edef1…`.

| Profile | Bytes | Blocks | Enc ms (MB/s) | Dec ms (MB/s, 4T) | RSS enc/dec MB | Index |
|---|---:|---:|---:|---:|---:|---|
| fast | 28,733,704 | 35 | 4,173 (278.1) | 3,431 (338.2) | 207.0 / 140.4 | 5,856,769 recs, 904 B (counts) |
| balanced | 28,733,704 | 35 | 3,161 (367.1) | 3,302 (351.4) | 179.9 / 143.0 | not built |
| max | 28,695,221 | 18 | 4,079 (284.5) | 2,796 (415.0) | 466.9 / 295.0 | 5,856,769 recs, 496 B (counts) |
| archive | 28,695,221 | 18 | 3,548 (327.1) + verify/index (17.84 s wall) | 3,114 (372.6) | 472.2 / 275.1 | 5,856,769 recs, 496 B (counts) |

Competitors: BGZF original 102,304,634 B (measured `ls -l`); docs baselines zstd -19
66,491,739 B, bgzip -l 9 68.2% larger than ONTZ. ONTZ max is -71.9% vs BGZF and -56.8% vs
zstd -19 (docs baseline).

#### POD5 — `corpora/wave2/plasmid_556.pod5` (556,222,416 B; 208 blobs, 2,290 reads, 654,130,945 samples)

Decoded to stdout and piped to `shasum -a 256`; all profiles match raw SHA-256 `342d303b…`.
`info --deep` reports `format.name=pod5`, `payload_magic=P5MD`, `container_codec_id=1`,
`container_codec=signal`, magics `P5MD=1, P5FB=4, P5SG=86`, records=208, reads=2,290,
samples=654,130,945.

| Profile | Bytes | Blocks | Enc ms (MB/s) | Dec ms (MB/s, 4T) | RSS enc/dec MB | Index |
|---|---:|---:|---:|---:|---:|---|
| fast | 525,714,496 | 91 | 12,176 (45.7) | 2,430 (228.9) | 941.4 / 239.0 | 208 recs, 3,080 B |
| balanced | 511,722,541 | 91 | 29,927 (18.6) | 4,740 (117.3) | 812.2 / 276.5 | 208 recs, 3,080 B |
| max | 514,518,926 | 27 | 57,892 (9.6) | 4,293 (129.6) | 722.8 / 378.4 | 208 recs, 1,544 B |
| archive | 514,518,926 | 27 | 50,862 (10.9) + verify/index (65.97 s wall) | 5,174 (107.5) | 722.8 / 380.7 | 208 recs, 1,544 B |

Finding: for POD5 plasmid, **balanced (SCM3 8 MiB) is 0.55% smaller than max/archive (SCM3
64 MiB)** and 2.7% smaller than fast; the `max` profile is not the smallest for this corpus.
Docs baselines: FLAC -8 553,602,435 B, VBZ 553,997,927 B, zstd -22 608,477,607 B. ONTZ balanced
is -7.57% vs FLAC -8 and -7.63% vs VBZ.

#### Generic / table — `corpora/wave2/happy_200k.pqt0` (46,308,825 B; PQT0 table interchange)

| Path | Bytes | Notes |
|---|---:|---|
| `enc --profile fast` | 46,309,257 | format=pqt0, codec=auto (DELTA/STORE fallback; 6 blocks) |
| `enc --profile balanced` | 46,309,065 | 3 blocks |
| `enc --profile max/archive` | 46,309,001 | 2 blocks; archive verified=true, index 0 records/112 B |
| `table enc --mode auto` | 2,679,418 | PQTZ columnar archive; `table dec` SHA matches `e4960af6…` |

Generic `enc` does not columnar-compress PQT0/Parquet; `table enc` is the table path (root
`ontzip table` equivalent, with validation and atomic output). Docs baseline for `table enc`
is 2,679,370 B (48 B difference from this build; same order and round-trip).

## 5. Container registry and compatibility

`platform/registry.blood` is the single source of truth for codec IDs, payload magics, payload
versions, status, and random-access class. `./build/ontzip-platform codecs --json` emits it.

| ID | Codec | Payload magics | Format version | Random access | Notes |
|---:|---|---|---:|---|---|
| 0 | store | — | 1 | block | raw bytes, no payload header |
| 1 | signal | SFSH, SCM1, SCM2, SCM3, SEDG, SLVL, SDW1, SFST, SKAL, P5MD, P5SG, P5FB | 1 | block | ONTR signal; POD5 container blocks reuse ID 1 |
| 2 | fastq | FQZ1, FQZ4, FQZ3, FQZ2, FQZR, FQZ5 | 2 | block (FQZ5 sequential) | FQZ4 v1/v2 share magic + version byte |
| 3 | delta | — | 1 | block | generic delta with raw fallback |
| 4 | pod5 | P5MD, P5SG, P5FB | 1 | block | legacy/alternate POD5 ID; current writer uses ID 1 |
| 5 | bam | BAMZ | 1 | block | BAMZ v1 rANS |
| 6 | vcf | VCF1, VCFR | 1 | block | VCF1/VCFR |
| 7 | bam2 | BAMZ | 2 | block | BAMZ v2 learned quality model |

Compatibility policy:

1. Container version is 1; unknown versions fail `BadVersion`.
2. Codec IDs are append-only; unknown IDs fail `Unsupported`.
3. Payload magics are append-only within a codec ID; decoders dispatch on magic and reject
   unknown magics with `BadMagic`.
4. Payload versions are monotonic; readers decode all versions <= current; writers emit current.
5. Blocks are independent unless the registry marks the codec sequential-only (currently FQZ5,
   whose SMix state crosses blocks).

POD5 disambiguation (audit finding #5): the POD5 container file header uses codec ID **1**
(`CODEC_SIGNAL`), not ID 4; `info` reports `format.name=pod5`, `payload_magic=P5MD/P5SG/P5FB`,
and `format.container_codec_id=1`, `format.container_codec=signal` explicitly. The random-access
decoder dispatches `CODEC_SIGNAL` + `P5MD/P5SG/P5FB` to `decode_pod5_block` (this was a real bug
found by the archive profile's post-encode verification on POD5; fixed in `platform/index.blood`).

## 6. Block index, selective access, and random access

Every ONTZ v1 container carries a footer index (`ONTZI` + entries + CRC32C + total length +
`ONTZIEND`). `platform/index.blood` loads it with a fast tail read and falls back to a forward
scan for footer-damaged files. `Reader` keeps one fd and uses `pread` for block payloads.

Sidecar record index `.oidx` (`ONTZI` v1, header 44 B, block table 24 B/entry, optional full
u32 record offsets or counts-only, optional ONTR read-id table 24 B/entry, footer `ONTZIEND` +
CRC32C):

| Format | Directory mode | Record lookup | Read-id lookup |
|---|---|---|---|
| ONTR | full (u32 offsets) | `get-record` | `get-read <uuid>` |
| FASTQ | full (u32 offsets) | `get-record` | — |
| POD5 | full (u32 offsets, blobs) | `get-record` | deferred (P5SG ONTR read_ids are zeroed) |
| BAM/BAM2 | counts-only | — | — |
| VCF | counts-only | — | — |
| generic | none | — | — |

FQZ5 is sequential-only: `Reader.decode_block(seq)` replays blocks 0..seq with shared SMix
state; `verify_file` replays once. POD5 `read_range` is rejected (use block/record access).

### Random-access measurements

`bench-random <container> --samples N --range-len 4096 --json` (medians in µs; 0 errors in all
runs). `index_load_us` includes reference loading for BAM (`--ref demo.fasta`, 238 MB), which
dominates BAM index load (~0.7–0.84 s); index parse itself is sub-ms.

| Container | Blocks | Index load µs | Block decode median µs (MB/s) | Range median µs | Record median µs |
|---|---:|---:|---:|---:|---:|
| signal_fast | 54 | 216 | 4,007 (636.9) | 4,052 | 4,364 |
| signal_balanced | 16 | 127 | 68,001 (122.3) | 87,892 | 67,207 |
| signal_max | 2 | 99 | 571,623 (116.4) | 812,381 | — |
| signal_archive | 2 | 1,301 | 790,855 (85.5) | 552,465 | 669,149 |
| fastq_fast | 30 | 64 | 46,849 (190.0) | 80,200 | 76,389 |
| fastq_balanced | 8 | 3,907 | 1,020,427 (33.4) | 393,196 | 416,230 |
| fastq_max | 4 | 571 | 808,276 (65.9) | 723,150 | 734,866 |
| fastq_archive | 4 | 434 | 710,862 (88.2) | 817,046 | 1,105,182 |
| bam_fast | 4 | 839,552* | 289,311 (115.9) | 238,547 | — |
| bam_balanced | 8 | 701,919* | 84,674 (198.3) | 106,675 | — |
| vcf_fast | 35 | 2,855 | 299,453 (103.2) | 352,964 | — |
| vcf_max | 18 | 76 | 530,458 (120.7) | 593,689 | — |
| pod5_fast | 91 | 100 | 28,205 (430.4) | 25,192 | 26,496 |
| pod5_balanced | 91 | 540 | 87,304 (151.0) | 78,358 | 83,863 |
| pod5_max | 27 | 306 | 397,978 (110.2) | 408,000 | 392,109 |
| pod5_archive | 27 | 241 | 306,840 (190.5) | 487,077 | 483,156 |

\* BAM `index_load_us` includes loading the 238 MB `demo.fasta` reference; the container index
parse is microseconds. BAM/VCF record access is counts-only (no per-record offsets), so
`record_samples=0`. BAM/VCF random access is block/range-level; for small genomic regions a
BAM `.bai` + `samtools view region` is faster than decoding a 16–32 MiB block (documented
limitation, Wave 2: add record-level BAM/VCF index).

## 7. Info JSON (`ontzip.info.v1`)

`info --json [--deep] [--ref ref.fa] [--index sidecar] <file>` returns:

- `schema: "ontzip.info.v1"`, `schema_version: 1`, `file`, `size_bytes`
- `container`: `magic`, `version`, `codec_id`, `codec`, `flags`, `index_flag`, `block_size`,
  `header_crc_ok`
- `footer`: `present`, `valid`, `entries`, `total_len`, `offset`
- `block_count`, `raw_bytes`, `payload_bytes`, `ratio`, `codec_counts`, `payload_magics`
- `blocks[]`: `seq`, `offset`, `comp_len`, `raw_len`, `raw_crc32c`, `codec_id`, `codec`,
  `flags`, `record_aligned`, `payload_magic`, `payload_version`, `random_access`
- `format`: `name`, `payload_magic`, `container_codec_id`, `container_codec`, and deep-only
  `records`, `bases`, `samples`, `reads`
- `record_index`: `present`, `path`, `format`, `dir_mode`, `records`, `read_ids`
- `integrity`: `header_ok`, `footer_ok`, `block_headers_ok`, `payloads_verified`, `blocks_ok`,
  `blocks_failed`
- `deep`: bool

Deep inspection decodes every block and verifies payload checksums; it computes format stats
(ONTR reads/samples, FASTQ records/bases, POD5 blobs/reads/samples, BAM records/bases, VCF
records). Auto-detects `<path>.oidx` unless `--index` is given.

## 8. Recovery

`recover <container> [out] [--rebuild] [--ref ref.fa] [--report path] [--json]` resynchronizes
on block headers (`find_oblk`), recovers intact blocks, reports corrupt/truncated blocks, and
optionally rebuilds a new container (re-framed blocks, renumbered seq, new header/footer).
`bench-recovery` tests 10 variants: intact, truncate_50, truncate_90, truncate_footer,
truncate_mid_block, corrupt_payload, corrupt_block_header, corrupt_file_header, empty,
append_garbage. Every recovered block's raw bytes are compared against the original block raw
bytes (`verified=true` means all recovered bytes match).

Representative results (`signal_fast`, 54 blocks, 138,208,120 raw B):

| Variant | Blocks seen | Recovered | Corrupt | Truncated | Resyncs | Raw bytes recovered | Verified | Rebuilt ok |
|---|---:|---:|---:|---:|---:|---:|---|---|
| intact | 54 | 54 | 0 | 0 | 0 | 138,208,120 | true | false |
| truncate_50 | 29 | 29 | 0 | 1 | 0 | 69,213,626 | true | false |
| truncate_90 | 50 | 50 | 0 | 1 | 0 | 124,228,288 | true | false |
| truncate_footer | 54 | 54 | 0 | 0 | 0 | 138,208,120 | true | true |
| truncate_mid_block | 53 | 53 | 0 | 1 | 0 | 134,742,082 | true | false |
| corrupt_payload | 54 | 53 | 1 | 0 | 0 | 135,833,416 | true | true |
| corrupt_block_header | 53 | 53 | 1 | 0 | 1 | 135,833,416 | true | false |
| corrupt_file_header | 54 | 54 | 1 | 0 | 1 | 138,208,120 | true | false |
| empty | 0 | 0 | 0 | 0 | 0 | 0 | true | false |
| append_garbage | 54 | 54 | 0 | 0 | 0 | 138,208,120 | true | false |

All 10 variants verified true on `signal_fast`, `fastq_fast`, `generic_fast`, `vcf_fast`,
`bam_fast`, and `pod5_fast` (saved in `results/*.recovery.json`). `corrupt_block_header` loses the corrupted
block itself (resync finds the next block); `corrupt_file_header` recovers all blocks via
resync; `truncate_footer` and `corrupt_payload` rebuild successfully. Recovery is in-memory
(reads the whole file); Wave 2 should stream it for multi-GB files. FQZ5 recovery is sequential
and requires replaying from block 0; BAM/FQZR recovery needs `--ref`.

## 9. Interoperability

### POD5 → ONTR

`pod5-to-ontr <in.pod5> <out.ontr> [--stride N] [--limit N]` wraps the native POD5 reader.
Verified byte-identical on the exact corpus:

```sh
./build/ontzip-platform pod5-to-ontr corpora/chrom_acc_576.pod5 /tmp/chrom_stride4.ontr --stride 4
shasum -a 256 /tmp/chrom_stride4.ontr corpora/signal_subset.ontr
# b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d  both
```

### BAM → SAM

`bam2sam [in] [out] [--ref ref.fa]` accepts raw/BGZF BAM or an ONTZ BAM/BAM2 container. Output
includes the SAM header and matches `samtools view -h --no-PG` byte-for-byte:

```sh
samtools view -h --no-PG corpora/wave2/demo.bam | shasum -a 256
# 7261aa7248eabd5335f3bef64bbe8da70307585af3b5f351e868322cde3240bb
./build/ontzip-platform bam2sam corpora/wave2/demo.bam - | shasum -a 256
# 7261aa7248eabd5335f3bef64bbe8da70307585af3b5f351e868322cde3240bb
./build/ontzip-platform bam2sam --ref corpora/wave2/demo.fasta /tmp/bam_fast.ontz - | shasum -a 256
# 7261aa7248eabd5335f3bef64bbe8da70307585af3b5f351e868322cde3240bb
```

Also verified on `demo_tumor.bam` (207,601,904 B): `samtools view -h --no-PG` and `bam2sam`
both give SHA-256 `dc516cf2e22dd9e6ce6bff42ca5f60f1cf29c7ea6c1fa948e5f8805783a919a3`;
`bam2sam` took 6.93 s wall / 1.06 s user and 1,477,361,664 B peak RSS (whole input + SAM
output in memory).

Note: `samtools view` without `-h` omits the header; `samtools view -h` adds a `@PG` line
unless `--no-PG` is passed. The converter normalizes BAM-only integer aux types
(`c/C/s/S/I`) to SAM `i` (found and fixed during verification: `NM:i:1588` was emitted as
`NM:S:1588` before the fix). `bam2sam` reads the whole input into memory (207 MB tumor BAM
works; 500 MB SAM output is built in memory); Wave 2 should stream it.

### VCF → BCF / VCF.gz

BCF conversion is deferred: `bcftools` is not installed in this environment, so a BCF writer
could not be verified. VCF → VCF.gz is a pipe with `bgzip`:

```sh
./build/ontzip-platform dec vcf.ontz - | bgzip -c > out.vcf.gz
```

The VCF codec itself is verified byte-identical to raw VCF (`de5edef1…` on
`giab_hg001_happy.vcf.gz`). Wave 2 roadmap: BCF 2.2 writer/reader once `bcftools` is available
for verification, plus `tabix` index generation.

### Table / Parquet

`table enc|dec [--mode auto|columnar|fastq] [in] [out]` wraps the PQT0/PQTZ table codec with
validation and atomic output. `happy_200k.pqt0` → 2,679,418 B, round-trip SHA matches
`e4960af6…`. Generic `enc` on Parquet (`PAR1`) or PQT0 reports the format honestly and stores
bytes as-is; it does not pretend to be a columnar codec.

## 10. Audit findings coverage

| Audit finding | Platform prototype response | Remaining root work (Wave 2) |
|---|---|---|
| 1. `ontzip table` ignores `--threads`/`--ref`; README quick start fails; `--mode sam` silently maps to auto | `table` rejects `--threads`, `--ref`, and unknown `--mode` (including `sam`) with exit 2 and a clear message; `docs/PLATFORM.md` quick start is tested | Fix root `src/table/stream.blood` and root README/USAGE |
| 2. `bench --codec bam/vcf/bam2 -` fails I/O; `bench --codec auto -` on BAM stdin falls back generic | `enc` detects BAM/VCF/POD5 on stdin; verified `cat demo.bam | enc --profile fast - out.ontz` → format=bam, codec=bam, raw BAM SHA matches; `bench-random` operates on containers, not raw stdin | Fix root `bench` stdin path |
| 3. gzipped FASTQ not auto-decompressed | `enc` auto-decompresses gzip FASTQ/ONTR in memory; verified `small.fastq.gz` → format=fastq, SHA matches; archive profile verify+index works | Stream gzip in root `io` (avoid whole-file memory for 1 GB FASTQ) |
| 4. `--codec auto` stores Parquet/PQT0 (46.3 MB vs 2.68 MB) | `enc` reports `format=parquet`/`pqt0` honestly; `table enc` produces 2,679,418 B on `happy_200k.pqt0` with round-trip SHA | Root `enc` should route PQT0/Parquet to table mode or document explicitly |
| 5. POD5 header codec is CODEC_SIGNAL (1), not CODEC_POD5 (4); info special-cases | `info` reports `format.name=pod5`, `payload_magic`, `container_codec_id=1`, `container_codec=signal`; random-access decoder dispatches P5MD/P5SG/P5FB under codec 1 (fixed) | Keep registry as source of truth; add POD5 read-id table |
| 6. Failed enc leaves partial output; table/bench read whole input | `enc`/`dec` write temp sibling + rename on success; failed validation/verify leaves no partial output and preserves existing output; `table` uses `write_atomic`; `bench-random` uses `pread` per block | Stream `table`/`bam2sam`/`recover` for multi-GB inputs |

## 11. Limitations and Wave 2 roadmap

- **Root wrapper**: expose `decode_block_public` (or make `decode_block` public) in root
  `src/bam/v2.blood`; then replace the copied `src/` snapshot with a real dependency.
- **Streaming gzip**: current gzip FASTQ auto-decompression holds the decompressed stream in
  memory (246 MB for gm24631; 711 MB for zymo; 1.04 GB for 16S). Wave 2 should stream-decompress
  into the block encoder.
- **BAM/VCF record index**: `.oidx` is counts-only for BAM/VCF; add per-record offsets (or
  region index) for `get-record`/region queries. BAM random access currently decodes a whole
  16–32 MiB block; `samtools` + `.bai` is faster for small regions.
- **POD5 read-id lookup**: P5SG ONTR read_ids are zeroed; add a read-id table in the POD5
  container or sidecar.
- **FQZ5 random access**: sequential-only by design; `Reader` replays 0..seq. Consider periodic
  checkpoints if random access on FQZ5 is required.
- **Recovery memory**: `recover`/`bench-recovery` read the whole container; stream for multi-GB
  files. `corrupt_block_header` loses the corrupted block (resync finds the next block).
- **Interop**: `bam2sam` is in-memory; add streaming. VCF→BCF deferred until `bcftools` is
  available. `pod5-to-ontr` verified byte-identical on `chrom_acc_576.pod5 --stride 4`.
- **Table**: platform `table` wraps PQT0/PQTZ; root `enc` still stores PQT0/Parquet as generic
  bytes. Consider routing PQT0 to table mode in root `enc`.
- **Profiles**: POD5 `max`/`archive` (64 MiB SCM3) is larger than `balanced` (8 MiB SCM3) on
  plasmid; consider per-format block-size tuning. FASTQ `max` streaming (85.63 MB) is +0.64%
  vs SPRING; single-block FQZ4 v2 (84.03 MB) is -1.23% but not produced by the 64 MiB streaming
  profile.

## 12. Reproduce

```sh
cd experiments/platform
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
blood check && blood build -o build/ontzip-platform && ./build/ontzip-platform selftest
./build/ontzip-platform profiles --json
./build/ontzip-platform codecs --json
# profile matrix example (signal):
/usr/bin/time -l ./build/ontzip-platform enc --profile balanced --threads 4 --json \
  ../../corpora/signal_subset.ontr /tmp/signal_balanced.ontz
./build/ontzip-platform dec --threads 4 --json /tmp/signal_balanced.ontz /dev/null
./build/ontzip-platform index build /tmp/signal_balanced.ontz --json
./build/ontzip-platform bench-random /tmp/signal_balanced.ontz --samples 50 --range-len 4096 --json
./build/ontzip-platform bench-recovery /tmp/signal_balanced.ontz --json
```

Saved result files: `experiments/platform/results/*.json` and `*.time` (enc/dec/index/random/
recovery/info for signal, fastq, bam, tumor, vcf, pod5, generic).
