# ONTZ quickstart

> **Wave 14B note (BAMZ v6 6 MiB default).** This walkthrough was captured on the H2i build
> `999bfd1d…`; Wave 14B (`846289b7…`) changes the BAMZ v6 writer default block size (6 MiB)
> and the SME decode worker count relative to its Wave 14A base `3e25cad` (Wave 14A also changes
> SME-host `fastq-nn` container sizes; see the Wave 14A sections in `docs/RESULTS.md` and
> `docs/BENCHMARKS.md`). BAMZ v6 outputs in the BAMZ section below therefore change: on Wave
> 14B the sample container is `4af67696…` (1,261 B, header 6,291,456), tumor **91,593,234 B**
> (62 blocks), normal **41,653,647 B** (27 blocks), demo **30,208,111 B** (21 blocks), all
> decoded SHA-256 values unchanged. Adding `--block-size 32M` reproduces every BAMZ v6 value
> captured below (`e1cd24d3…` sample, 91,470,017 B tumor, 41,563,780 B normal, 30,126,526 B
> demo).

This walkthrough was run end-to-end on the **Wave 11+12 H2i final verification build** on
`main` `8e58609` (build base `6d85ab1`; Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B `6066931` / Wave 11C
`7c402ac` / Wave 11A/11D `8e2f4d8` / Wave 10 H2h `3ecd996`, 2027-01-01): `build/ontzip`
**11,666,019 B**, SHA-256 `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`
(Apple M4 Pro, macOS arm64, Blood v0.0.28). Every command below was executed on that binary
and every size and SHA-256 value matched the captured outputs (first captured on the Wave 8
H2f build `fd59bc10…`, re-verified on the v1.0.0 build `79bc926c…`, the v1.0.1 candidate Wave
10 H2h `bf2b6537…`, and the final H2i build `999bfd1d…`). Paths use `/tmp/ontz-qs` for scratch
containers.

The same build is also cross-compiled to a static x86-64 Linux binary:
`build/ontzip-linux` **12,048,096 B**, SHA-256
`cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e` (`make linux`), runtime
verified on GitHub Actions run 53097702144. Sizes and SHA-256 values are deterministic;
timings (`elapsed_ms`, MB/s) vary with host load and are shown as captured.

The v1.0.0 release binaries remain `79bc926c…` / `4d847616…`; the v1.0.1 tag and GitHub release
are created by the Captain after the owner's go-ahead (candidate pending tag/release; see
[RELEASE_NOTES_v1.0.1.md](RELEASE_NOTES_v1.0.1.md)). `main` (`8e58609`, H2i docs on build base
`6d85ab1`) carries the v1.0.1 candidate changes (Wave 10A–10D, Wave 11A/11B/11C/11D and
Wave 12A/12B), verified in the Wave 11+12 H2i pass (`999bfd1d…`) and summarized in
[RELEASE_NOTES_v1.0.1.md](RELEASE_NOTES_v1.0.1.md), [CHANGELOG.md](../CHANGELOG.md) and
[RESULTS.md](RESULTS.md).

## 1. Build and identify the binary

Prerequisites: [Blood](https://github.com/anomalyco/blood) v0.0.28 (`~/.blood/bin/blood`), a C
compiler (clang 16+), and Zig 0.17.1 (`~/.local/bin/zig`) for `make linux`. Python 3 with
`numpy`, `zstandard`, `pod5`, and `pyarrow` is only needed for corpus tools and Parquet
interop.

```sh
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
cd ontzip
blood build -o build/ontzip
shasum -a 256 build/ontzip
# 999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5  build/ontzip  (final Wave 11+12 H2i build; v1.0.0 was 79bc926c…)
./build/ontzip --version
# ontzip 1.0.1
# container: ontz-v1 (version 1)
# codecs: 14
./build/ontzip selftest
# selftest: 34/34 passed
```

`build/ontzip` is the native macOS arm64 binary. On this toolchain the build is
byte-reproducible; other compilers/architectures produce different hashes, so verify
behavior with `selftest` and `codecs`.

The v1.0.0 release binary had no `--version`/`version`/`-V` command (they exited 2 with
`ontzip: unknown command: ...`). The v1.0.1 candidate adds `version`, `--version`, and `-V`
(exit 0), printing:

```text
$ ./build/ontzip --version
ontzip 1.0.1
container: ontz-v1 (version 1)
codecs: 14
```

The Python package under `python/` reports `ontzip.__version__ == "1.0.1"` (v1.0.0 reported
`"0.1.0"`; see [Python API](#7-python-api) below). `--help` exits 0 and prints usage (including
the `version` command and the ONTC v2 footer). Identify the build and its supported formats
with:

```sh
./build/ontzip --version
./build/ontzip --help
./build/ontzip codecs        # container: ontz-v1 (version 1); per-codec format_version/status/magics
./build/ontzip selftest      # selftest: 34/34 passed
```

See the v1.0.1 candidate changes and verification in
[RELEASE_NOTES_v1.0.1.md](RELEASE_NOTES_v1.0.1.md) and the version-reporting note in
[RELEASE_NOTES_v1.0.0.md](RELEASE_NOTES_v1.0.0.md).

## 2. Corpora

The commands below use the gitignored corpora described in [DATASETS.md](DATASETS.md):

- `corpora/signal_subset.ontr` (138,208,120 B)
- `corpora/chrom_acc_576.pod5` (245,311,232 B)
- `corpora/gm24631_271.fastq.gz` (111,565,984 B gzip; 246,637,171 B raw)
- `corpora/wave2/demo_tumor.bam` (207,601,904 B) and `corpora/wave2/chr20.fna`
- `corpora/wave2/giab_hg001_happy.vcf.gz` (102,304,634 B BGZF)
- `corpora/wave4/corpus/hg002_benchmark_v4.2.1.bed`, `corpora/wave4/corpus/hg001_calls.bed`,
  `corpora/wave4/corpus/example3.blow5`
- `corpora/wave2/happy_200k.pqt0` (46,308,634 B raw table)
- small repo fixtures: `tests/fixtures/cram/sample.bam` + `tests/fixtures/cram/ref.fa`,
  `corpora/wave2/demo.bam` + `corpora/wave2/demo.fasta`

Download commands and SHA-256 hashes are in [DATASETS.md](DATASETS.md). Never write a
decompressed multi-hundred-MB file to disk; pipe `gzip -dc` (as shown for FASTQ) or use
stdin/stdout.

```sh
mkdir -p /tmp/ontz-qs
```

## 3. Compress, verify, decode

`enc` writes the ONTZ v1 container; `verify` checks block CRCs/XXH64 and payloads; `dec`
streams the original bytes to stdout (`-`) or a file. `--threads` parallelizes blocks.
Decoded SHA-256 values below match the source corpora (or the raw stream for gzip inputs).

### Raw signal: ONTR (SCM3, 64 MiB blocks)

```sh
./build/ontzip enc --codec signal-scm3 --block-size 64M --threads 4 \
  corpora/signal_subset.ontr /tmp/ontz-qs/signal.ontz
# bytes: 138208120 -> 56092001 (2.464x) blocks: 2
shasum -a 256 /tmp/ontz-qs/signal.ontz
# f41372f45b8c48d017f0c24ee2c50cc5e24fa65b03c8424d2b6e46c23eb91984

./build/ontzip verify /tmp/ontz-qs/signal.ontz
# verify: /tmp/ontz-qs/signal.ontz
# blocks: 2 ok: 2 failed: 0 raw_bytes: 138208120
# ok: true elapsed_ms: 483

./build/ontzip info /tmp/ontz-qs/signal.ontz
# file: /tmp/ontz-qs/signal.ontz
# size: 56092001 bytes
# format: ONTZ v1
# codec: signal (1)
# blocks: 2
# raw_bytes: 138208120
# ratio: 2.464x (raw/container)
# format: ontr (payload SCM3, container codec signal 1)
# footer: valid

./build/ontzip dec --threads 4 /tmp/ontz-qs/signal.ontz - | shasum -a 256
# b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d  -
```

### Raw signal: native POD5 (SCM3)

```sh
./build/ontzip enc --codec pod5 --threads 4 \
  corpora/chrom_acc_576.pod5 /tmp/ontz-qs/chrom.ontz
# bytes: 245311232 -> 230175242 (1.066x) blocks: 73
shasum -a 256 /tmp/ontz-qs/chrom.ontz
# 7955860bad48d8dbfa0ff4e3abea06fc8b5252128737e0c9a75e718303707b24

./build/ontzip verify /tmp/ontz-qs/chrom.ontz
# blocks: 73 ok: 73 failed: 0 raw_bytes: 565807388
# ok: true

./build/ontzip dec --threads 4 /tmp/ontz-qs/chrom.ontz - | shasum -a 256
# 98e2130ddf9476f6c7971c3d2d65126388ed2badfa30f4742dbd4da739a8992d  -
```

### FASTQ: stream from gzip (FQZ1, 8 MiB blocks)

```sh
gzip -dc corpora/gm24631_271.fastq.gz \
  | ./build/ontzip enc --codec fastq --block-size 8M --threads 4 - /tmp/ontz-qs/reads.ontz
# bytes: 246637171 -> 87700166 (2.812x) blocks: 30
shasum -a 256 /tmp/ontz-qs/reads.ontz
# 8a86587e5aea353cfad85833b5bd37272d62d2d52328cb53db6806c0a618cd80

./build/ontzip verify /tmp/ontz-qs/reads.ontz
# blocks: 30 ok: 30 failed: 0 raw_bytes: 246637171
# ok: true

./build/ontzip dec --threads 4 /tmp/ontz-qs/reads.ontz - | shasum -a 256
# 417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74  -
```

For the smallest FASTQ bytes, `--codec fastq-nn` (FQZ10) writes a whole-file archive and
requires UUID-headered 4-line FASTQ (pipe `gzip -dc`; gzip input is rejected). It is slow
(~1–2 MB/s) and decodes with `./build/ontzip dec archive.ontz out.fastq`.

### BED (BEDZ v2)

```sh
./build/ontzip enc --codec bed --threads 4 \
  corpora/wave4/corpus/hg002_benchmark_v4.2.1.bed /tmp/ontz-qs/regions.ontz
# bytes: 11494021 -> 1214531 (9.464x) blocks: 1
shasum -a 256 /tmp/ontz-qs/regions.ontz
# 5b4d64296926528f834c0b18734f2fc9b331944b7057c38827de93b8306c8a38

./build/ontzip verify /tmp/ontz-qs/regions.ontz
# blocks: 1 ok: 1 failed: 0 raw_bytes: 11494021
# ok: true

./build/ontzip dec /tmp/ontz-qs/regions.ontz - | shasum -a 256
# fba9a57c36ec88e5d14ea3e259c8866c7935f4998d3ec0fa2d6c3962da5b5575  -
```

### BAM: fast path (`--codec bam --ref`) and small BAM2 fixture

```sh
./build/ontzip enc --codec bam --ref corpora/wave2/chr20.fna --threads 4 \
  corpora/wave2/demo_tumor.bam /tmp/ontz-qs/tumor.ontz
# bytes: 382070490 -> 109754801 (3.481x) blocks: 12
shasum -a 256 /tmp/ontz-qs/tumor.ontz
# 7503acf870d8790ebcd4135e262f09e4327aa8c2240f67f8235a0a76e4a32cfa

./build/ontzip verify --ref corpora/wave2/chr20.fna /tmp/ontz-qs/tumor.ontz
# blocks: 12 ok: 12 failed: 0 raw_bytes: 382070490
# ok: true

./build/ontzip dec --ref corpora/wave2/chr20.fna /tmp/ontz-qs/tumor.ontz - | shasum -a 256
# a125889076873e9a212d0188724067cdbbc0581a9ea3b191a9a7712e0445981c  -
```

The cold-archive BAM path is `--codec bam2 --ref` (BAMZ v6). It is much slower (~3 minutes
encode, ~6 minutes decode for the full 382 MB tumor BAM at 4T under shared host load) and
reaches **91,470,017 B** on `demo_tumor.bam` (-17.01% vs CRAM v3.1, -0.9965% vs BAMZ v5;
normal 41,563,780 B, demo 30,126,526 B). To exercise the same CLI path quickly, use the small
fixture:

```sh
./build/ontzip enc --codec bam2 --ref tests/fixtures/cram/ref.fa \
  tests/fixtures/cram/sample.bam /tmp/ontz-qs/sample.bam2.ontz
# bytes: 1339 -> 1261 (1.062x) blocks: 1
shasum -a 256 /tmp/ontz-qs/sample.bam2.ontz
# e1cd24d3df60cd39a83471bf82fdabda465deef0299e197ddaaaf09acd759be7

./build/ontzip verify --ref tests/fixtures/cram/ref.fa /tmp/ontz-qs/sample.bam2.ontz
# blocks: 1 ok: 1 failed: 0 raw_bytes: 1339
# ok: true

./build/ontzip dec --ref tests/fixtures/cram/ref.fa /tmp/ontz-qs/sample.bam2.ontz - | shasum -a 256
# 606ca21c6fd0d019d3b9510dd730c87c71f56bda198300130b97ef063cb88ade  -
```

### VCF (VCF4)

```sh
./build/ontzip enc --codec vcf --threads 4 \
  corpora/wave2/giab_hg001_happy.vcf.gz /tmp/ontz-qs/happy.ontz
# bytes: 1160380574 -> 20599877 (56.329x) blocks: 35
shasum -a 256 /tmp/ontz-qs/happy.ontz
# 47738bb6ca1b64f31d3e79298ee87b1379f5ecb364066afb64d90814936435b7

./build/ontzip verify /tmp/ontz-qs/happy.ontz
# blocks: 35 ok: 35 failed: 0 raw_bytes: 1160380574
# ok: true

./build/ontzip dec /tmp/ontz-qs/happy.ontz - | shasum -a 256
# de5edef1693fb800cd87286d5a2b36cabc8eaf3e3a6319be2d01566f08a428db  -
```

### Parquet-shaped table (PQT0 → PQTZ)

`enc --codec auto` routes PQT0 inputs to the streaming table codec (`format=pqt0`,
`codec=table`), so use `table dec` (or plain `dec`) to read it back; `info`/`verify` do not
apply to PQTZ output.

```sh
./build/ontzip enc --codec auto corpora/wave2/happy_200k.pqt0 /tmp/ontz-qs/happy.pqtz --json
# (JSON summary: format pqt0, codec table, raw 46,308,634 B, comp 2,679,418 B, blocks 11, ratio 17.283x)
shasum -a 256 /tmp/ontz-qs/happy.pqtz
# da11898d618113cfe8c84a1086e4998de991e5bf43e2df196c52a13fd1061405

./build/ontzip dec /tmp/ontz-qs/happy.pqtz - | shasum -a 256
# e4960af6954da1e44f60cd9c507c39f0ee9d44db37953b8e3fecc3552ce0276d  -
```

### ONTC corpus archive

Create a manifest (tab-separated: source path, mode, ref, codec hint, member path):

```sh
printf 'corpora/wave4/corpus/hg001_calls.bed\tbest\t\t\tbed/hg001_calls.bed\ncorpora/wave4/corpus/hg002_benchmark_v4.2.1.bed\tbest\t\t\tbed/hg002_benchmark_v4.2.1.bed\ncorpora/wave4/corpus/example3.blow5\tbest\t\t\tslow5/example3.blow5\n' > /tmp/ontz-qs/demo.tsv

./build/ontzip corpus create /tmp/ontz-qs/demo.tsv /tmp/ontz-qs/demo.ontc --threads 4
# corpus create: /tmp/ontz-qs/demo.ontc size=1874174 members=3 refs=0 chunks=176 blocks=1 unique=1873318 dup_saved=0 chunk_refs=176 blocks_raw=1873318 blocks_comp=1873318 meta_raw=1421 meta_comp=760
shasum -a 256 /tmp/ontz-qs/demo.ontc
# 363a129e5586d9156964f48010898cce4ea2383cfc286ca6eda318528efdd4c0

./build/ontzip corpus info /tmp/ontz-qs/demo.ontc
# archive: ONTC v2 size=1874174 members=3 refs=0 chunks=176 blocks=1
# chunking: min=2048 max=65536 block_size=8388608
# metadata: raw=1421 comp=760 (0 permille of file)
# chunks: unique_bytes=1873318 referenced_bytes=1873318 dedup_saved=0
# member[0] bed/hg001_calls.bed kind=ontz content=1 recipe=0 codec=bed raw=228074 content_bytes=1045 logical=228074 chunks=1 sha256=85907129b4936a3bf8252f7e08ebe628a61ff840604800b821b55d9636751371
# member[1] bed/hg002_benchmark_v4.2.1.bed kind=ontz content=1 recipe=0 codec=bed raw=11494021 content_bytes=1214531 logical=11494021 chunks=115 sha256=fba9a57c36ec88e5d14ea3e259c8866c7935f4998d3ec0fa2d6c3962da5b5575
# member[2] slow5/example3.blow5 kind=ontz content=1 recipe=0 codec=slow5 raw=706116 content_bytes=657742 logical=706116 chunks=60 sha256=f5716e06780fc03fb6e15bc6056c8a9f4fb05b911b87fdcbd825c95d6567a157

./build/ontzip corpus list /tmp/ontz-qs/demo.ontc
# bed/hg001_calls.bed
# bed/hg002_benchmark_v4.2.1.bed
# slow5/example3.blow5

./build/ontzip corpus verify /tmp/ontz-qs/demo.ontc --threads 4
# OK bed/hg001_calls.bed sha256=85907129b4936a3bf8252f7e08ebe628a61ff840604800b821b55d9636751371
# OK bed/hg002_benchmark_v4.2.1.bed sha256=fba9a57c36ec88e5d14ea3e259c8866c7935f4998d3ec0fa2d6c3962da5b5575
# OK slow5/example3.blow5 sha256=f5716e06780fc03fb6e15bc6056c8a9f4fb05b911b87fdcbd825c95d6567a157
# verify: OK (3 members)

./build/ontzip corpus extract /tmp/ontz-qs/demo.ontc bed/hg001_calls.bed - | shasum -a 256
# 85907129b4936a3bf8252f7e08ebe628a61ff840604800b821b55d9636751371  -
./build/ontzip corpus extract /tmp/ontz-qs/demo.ontc slow5/example3.blow5 - | shasum -a 256
# f5716e06780fc03fb6e15bc6056c8a9f4fb05b911b87fdcbd825c95d6567a157  -
./build/ontzip corpus extract /tmp/ontz-qs/demo.ontc bed/hg002_benchmark_v4.2.1.bed - | shasum -a 256
# fba9a57c36ec88e5d14ea3e259c8866c7935f4998d3ec0fa2d6c3962da5b5575  -
```

`corpus create` emits ONTC v2 (per-block smaller-of zstd-19/LZMA, compact metadata,
SV-VCF4 routing). Manifest modes `best`, `bam-fastq` (BFQ1), `ontz+recipe`, `gzip`, `bgzf`,
`fasta`, and reference rows are documented in [USAGE.md](USAGE.md) and [PLATFORM.md](PLATFORM.md)
§22–24.

## 4. Index and random access

Build a `.oidx` v3 sidecar next to a container (or at an explicit path) and use it for
record/region access. `get-record` and `get-region` require the sidecar; without one the CLI
returns a clean error (`record index not found: <path>.oidx (build it with: ontzip index
build <container>)`, exit 1).

```sh
./build/ontzip index build /tmp/ontz-qs/tumor.ontz --ref corpora/wave2/chr20.fna
# index build: /tmp/ontz-qs/tumor.ontz -> /tmp/ontz-qs/tumor.ontz.oidx
# version: 3 format: bam dir_mode: full flags: 14 blocks: 12 records: 14990 read_ids: 0
# chroms: 1 region_records: 14990 checkpoints: 0
# dir: raw=36997 comp=34546 region: raw=100422 comp=77584
# sidecar_bytes: 112909 build_ms: 2745
shasum -a 256 /tmp/ontz-qs/tumor.ontz.oidx
# 4c54aa13bc507229a732d9249c09d266ba50301ed884362da1896e505814fd07

./build/ontzip index show /tmp/ontz-qs/tumor.ontz.oidx
# version: 3 format: bam dir_mode: full flags: 14
# container_size: 109754801 blocks: 12 records: 14990 block_size: 33554432 read_ids: 0 chroms: 1 checkpoints: 0
# dir_raw_bytes: 36997 region_raw_bytes: 100422
# (per-block directory rows follow: block=0 raw_len=33586108 records=1534 first_record=0 ...)

./build/ontzip get-record /tmp/ontz-qs/tumor.ontz 0 /tmp/ontz-qs/rec0.bam --ref corpora/wave2/chr20.fna
# get-record: ordinal=0 bytes=4611 decode_ms=170
shasum -a 256 /tmp/ontz-qs/rec0.bam
# 13694a919a147c05e26516b92f1b1e1042a44b946ca13536ae6609a98e288553

./build/ontzip get-region /tmp/ontz-qs/tumor.ontz chr20 1 2000000 /tmp/ontz-qs/region.bam --ref corpora/wave2/chr20.fna
# get-region: chrom=chr20 start=1 end=2000000 records=37 bytes=210322 decode_ms=170
shasum -a 256 /tmp/ontz-qs/region.bam
# 2506097dd8fdf7853f1efe5a44ab6670fe3eb4b665bb480e50508582480ece1e
```

Signal containers use a read index instead of a BAM record directory:

```sh
./build/ontzip index build /tmp/ontz-qs/signal.ontz /tmp/ontz-qs/signal.oidx
# index build: /tmp/ontz-qs/signal.ontz -> /tmp/ontz-qs/signal.oidx
# version: 3 format: ontr dir_mode: full flags: 1 blocks: 2 records: 242 read_ids: 242
# chroms: 0 region_records: 0 checkpoints: 0
# dir: raw=718 comp=718 region: raw=0 comp=0
# sidecar_bytes: 6738 build_ms: 886
shasum -a 256 /tmp/ontz-qs/signal.oidx
# aa50a5dea96036e791d7574a423f741358082d1e75345c4bbd8dc1eeffeda7b4

./build/ontzip get-record /tmp/ontz-qs/signal.ontz 0 /tmp/ontz-qs/read0.ontr --index /tmp/ontz-qs/signal.oidx
# get-record: ordinal=0 bytes=251400 decode_ms=208
shasum -a 256 /tmp/ontz-qs/read0.ontr
# 8d2a536c828ecc628f8c27c2a4c9529682df42ffc1c76c59221fb796e5e70faa
```

Note: `get-region` returns records that actually overlap the requested interval. In
`demo_tumor.bam` the first reads start at chr20:94362 and chr20:104161, so a region such as
`chr20 1000000 1010000` can legitimately return 0 records.

## 5. Interop

```sh
./build/ontzip bam2sam --ref corpora/wave2/demo.fasta corpora/wave2/demo.bam - | shasum -a 256
# records=6632 refs=195; SHA-256:
# 7261aa7248eabd5335f3bef64bbe8da70307585af3b5f351e868322cde3240bb  -

./build/ontzip bam2sam --ref corpora/wave2/chr20.fna /tmp/ontz-qs/tumor.ontz - | shasum -a 256
# records=14990 refs=1; SHA-256:
# dc516cf2e22dd9e6ce6bff42ca5f60f1cf29c7ea6c1fa948e5f8805783a919a3  -

./build/ontzip pod5-to-ontr corpora/chrom_acc_576.pod5 /tmp/ontz-qs/chrom_stride4.ontr --stride 4
# pod5-to-ontr: 242 reads
shasum -a 256 /tmp/ontz-qs/chrom_stride4.ontr
# b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d
# (138,208,120 B; byte-identical to corpora/signal_subset.ontr)
```

## 6. Choosing a path: daily driver vs cold archive

`--codec auto` (the default) picks a fast daily-driver codec from the input format; cold
archive paths are explicit or selected by `--profile max|archive`. The full guidance,
including measured throughput and RSS, is in the README section
[Choosing a path: daily driver vs cold archive](../README.md#choosing-a-path-daily-driver-vs-cold-archive)
and in [PLATFORM.md](PLATFORM.md) §4. Summary of the release build:

| Data | Daily driver (`auto` / fast) | Cold archive (smallest) |
|---|---|---|
| Raw signal ONTR | `auto` → `signal-fast` SDW1: 56,818,260 B (6.5783 b/s) on `signal_subset.ontr`; fastest decode `signal-speed` SFSH 57,364,988 B (6.6420 b/s) | `signal-scm3` 64M: 56,092,001 B (6.4942 b/s); `signal-fst2` fast high-ratio tier: 56,578,012 B, decode 1467.7 MB/s 8T; `signal-sf --model <model.sfm>` SF v3: 55,669,815 B (6.4454 b/s) on `signal_subset.ontr` |
| Raw signal POD5 | `pod5` (native POD5, SCM3): 511,722,541 B on `plasmid_556.pod5`; 230,175,242 B on `chrom_acc_576.pod5` | `signal-sf --model` (SF v3): 498,773,529 B on `plasmid_556.pod5` (-9.97% vs VBZ), 226,750,552 B on `chrom_acc_576.pod5`; `pod5 --block-size 64M` SCM3: 229,329,414 B on chrom |
| FASTQ | `fastq` (FQZ1 at 8M): 87,700,166 B on `gm24631_271`; FQZ4 v2 at 64M: 85,626,905 B | `fastq-nn` (FQZ10): 76,417,107 B on `gm24631_271` (-10.18% vs SPRING, -22.70% vs zstd `-19`); 155,009,073 B zymo; 270,169,721 B 16S (slow, whole-file, UUID-headered 4-line input) |
| BAM | `bam --ref` (BAMZ v1 rANS): 109,754,801 B on `demo_tumor.bam`; 222 MB/s 1T / 570 MB/s 4T decode | `bam2 --ref` (BAMZ v6): 91,470,017 B (-17.01% vs CRAM v3.1); normal 41,563,780 B; demo 30,126,526 B (slow) |
| VCF | `vcf` (VCF4): 20,599,877 B on GIAB happy (-79.86% vs BGZF); Tier 1 9,795,367 B; SUP 19,668,485 B | VCF4 is already the smallest VCF format in ONTZ |
| BED | `bed` (BEDZ v2): GIAB BED 10,745,826 B (-66.09% vs zstd `-19`); pileup 7,134,583 B | BEDZ v2 is the archive format |
| Many files | `corpus create` manifest mode `best` (ONTC v2, dedup + recipes) | `best` with DNA-CM / CRAM recipe `CRR1` / joint FASTQ+BAM recipe `BFQ1`: 16-member archive **1,583,848,593 B** (`90715720…`; 153 raw, 31 zstd, 0 LZMA, 28 DNA-CM); joint FASTQ+BAM archive 105,824,256 B |

`signal-sf`, `fastq-nn`, `cram`, and ONTC recipes are explicit-only: neither `auto` nor
`--profile` selects them. `--profile fast|balanced|max|archive` selects the per-format plan
in [PLATFORM.md](PLATFORM.md) §4 (`archive` = `max` + post-encode verification + `.oidx`).
`--verify` on `enc` verifies the container after writing; `--index` builds the `.oidx` sidecar
in the same pass.

## 7. Python API

The pure-standard-library Python package under `python/` wraps the CLI (`pip install ./python`
or `PYTHONPATH=python`; Python 3.9+, no third-party dependencies):

```python
import ontzip

result = ontzip.encode("reads.fastq", "reads.fastq.ontz", codec="fastq", threads=4)
assert ontzip.verify("reads.fastq.ontz").ok
raw = ontzip.decode("reads.fastq.ontz")      # bytes; or pass an output path
meta = ontzip.info("reads.fastq.ontz")       # ontzip.info.v1 dict
```

`encode`, `decode`, `verify`, `info`, `index_build`, `get_record`, `get_region`, `get_block`,
`run(*args)`, `Ontzip(bin_path)`, and `OntzipError` are available. Binary discovery checks
`ONTZIP_BIN`, then `ontzip` on `PATH`, then `build/ontzip`. Run the package tests with:

```sh
python3 -m unittest discover -s python/tests -v   # 46 tests (16 API + 13 ctypes + 17 lib-backend/parity), ~7.6 s with build/ontzip + build/libontzip.dylib
```

Full reference, exit codes, streaming/memory behaviour, and limitations:
[PYTHON_API.md](PYTHON_API.md).

## 8. Troubleshooting and cleanup

| Symptom | Cause / fix |
|---|---|
| `ontzip: unknown command: --version` (exit 2) | Only on the v1.0.0 binary (no `version`/`--version`/`-V`); the v1.0.1 candidate prints `ontzip 1.0.1` + container/codec info and exits 0. On v1.0.0 use `--help`, `codecs`, `info`, `selftest`, and the binary SHA-256 |
| `record index not found: <path>.oidx (build it with: ontzip index build <container>)` | Build the sidecar with `ontzip index build <container>` (add `--ref <ref.fa>` for BAM/BAM2) |
| `ontzip: unknown codec: X` (exit 2) | Check `./build/ontzip codecs` or the codec list in `--help` / [USAGE.md](USAGE.md) |
| `gzip` FASTQ rejected by `fastq-nn` | FQZ10 needs plain 4-line FASTQ with UUID headers; pipe `gzip -dc file.fastq.gz \| ...` |
| `verify`/`info` on a PQTZ file | PQTZ is the table format (`format=pqt0`, `codec=table`); use `dec` or `table dec` |
| BAM/BAM2/CRAM decode needs reference | Pass the same `--ref` used for encode (CRAM decode always requires `--ref`) |
| `/tmp/ontz-qs` scratch files | Remove with `rm -rf /tmp/ontz-qs` when done |

```sh
rm -rf /tmp/ontz-qs
```
