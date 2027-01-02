# ONTZ quickstart

This walkthrough was run end-to-end on the **Wave 15D H2k final verification build** on
`main` `c4fa0a4` (structured FASTQ header codec + structured BLOW5 metadata (`e7b0d4c`)
on Wave 15B ONTC DNA-CM2 block codec `BLOCK_DNA_CM2 = 4` (`84b3046`) on Wave 15A FQZ9 v3
reference-relative `fastq-nn` (`--ref`/`--paf`) on Wave 13+14 H2j-verified `7395555` = Wave
14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A `3e25cad` FQZ10
SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C `b87af1e` v1.0.1
release notes on H2i-verified `8e58609`, 2027-01-02): `build/ontzip`
**11,931,395 B**, SHA-256 `36f2971395984dd69923bf89773ddffb3e762b020ce139ae5e174db5d0138237`
(Apple M4 Pro, macOS arm64, Blood v0.0.28). Every command below was executed on that binary
and every size and SHA-256 value matched the captured outputs (first captured on the Wave 8
H2f build `fd59bc10…`, re-verified on the v1.0.0 build `79bc926c…`, the v1.0.1 candidate Wave
10 H2h `bf2b6537…`, the H2i build `999bfd1d…`, the H2j build `846289b7…`, the Wave 15A H2k
build `55fbf510…`, the Wave 15B H2k build `ff280bc8…`, and the Wave 15D H2k build
`36f29713…`). Paths use `/tmp/ontz-qs` for scratch containers.

Wave 13+14 changed three writer defaults relative to H2i: BAMZ v6 (`--codec bam2`) now defaults
to 6 MiB blocks (explicit `--block-size 32M` reproduces every pre-14B BAMZ v6 container hash),
SME-host `fastq-nn` (`--codec fastq-nn`) writes T=128 stream archives by default (canonical
T=4 with `ONTZIP_SME=0` or on non-SME hosts; the BAMZ v6 and ONTC rows below reflect the new
defaults), and BAM/BAM2 ONTC range reads skip the reference build for empty/zero-raw ranges.

The same build is also cross-compiled to a static x86-64 Linux binary:
`build/ontzip-linux` **12,276,832 B**, SHA-256
`0fdccaf2ab829de85d5ffd9db3f94d6e555a625c7796a6b2666c15ede82e3271` (`make linux`), runtime
verified on GitHub Actions run 53282123462. Sizes and SHA-256 values are deterministic;
timings (`elapsed_ms`, MB/s) vary with host load and are shown as captured.

The v1.0.0 release binaries remain `79bc926c…` / `4d847616…`. v1.0.1 is **released** at tag
`v1.0.1` (commit `e85df74`, 2027-01-01) with binaries `999bfd1d…` / `cc915742…`; see
[RELEASE_NOTES_v1.0.1.md](RELEASE_NOTES_v1.0.1.md). `main` (`c4fa0a4`, Wave 15D H2k docs) is ahead of
v1.0.1 with the post-release Wave 13A/14A/14B/15A/15B/15D changes, verified in the H2k passes
(`55fbf510…`, `ff280bc8…`, `36f29713…`) and summarized in [CHANGELOG.md](../CHANGELOG.md) and [RESULTS.md](RESULTS.md).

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
# 36f2971395984dd69923bf89773ddffb3e762b020ce139ae5e174db5d0138237  build/ontzip  (final Wave 15D H2k build; earlier Wave 15B H2k ff280bc8…, Wave 15A H2k 55fbf510…, H2j 846289b7…, v1.0.1 release 999bfd1d…, v1.0.0 79bc926c…)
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
`ontzip: unknown command: ...`). v1.0.1 (released at tag `e85df74`) adds `version`, `--version`,
and `-V` (exit 0), printing:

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

See the v1.0.1 release changes in [RELEASE_NOTES_v1.0.1.md](RELEASE_NOTES_v1.0.1.md) and the
version-reporting note in [RELEASE_NOTES_v1.0.0.md](RELEASE_NOTES_v1.0.0.md); post-v1.0.1
Wave 13A/14A/14B changes and the H2j verification are in [CHANGELOG.md](../CHANGELOG.md) and
[RESULTS.md](RESULTS.md).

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
and decodes with `./build/ontzip dec archive.ontz out.fastq`. Wave 14A selects `T=128` on
SME hosts at `--threads 4` (T=192 at `--threads 6+`); `ONTZIP_SME=0` or a non-SME host
uses the canonical T=4 stream encoder (byte-identical to pre-14A containers), and
`ONTZIP_SME_T=N` forces a stream count (T=16 reproduces canonical T=16 bytes). On the Wave 15D
build `gm24631_271` is **76,398,740 B** (`3388a7a9…`, 10 blocks, T=128) by default and
**76,397,192 B** (derived from the header delta; T=4) with `ONTZIP_SME=0`; both decode to
SHA-256 `417e1b94…`.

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

The cold-archive BAM path is `--codec bam2 --ref` (BAMZ v6). Wave 14B makes **6 MiB** the
default block size: on `demo_tumor.bam` the container is **91,593,234 B** (`dbe4c1b1…`, 62
blocks; +123,217 B / +0.1347% vs the historical 32 MiB container), normal **41,653,647 B**
(`ae0403d0…`, 27 blocks), demo **30,208,111 B** (`944a257a…`, 21 blocks); decoded SHA-256
values are unchanged. Explicit `--block-size 32M` reproduces the old bytes: tumor 91,470,017 B
(`edb4dbbc…`, -17.01% vs CRAM v3.1, -0.9965% vs BAMZ v5), demo 30,126,526 B (`5e95373f…`).
It is slow and timings are load-sensitive (H2j measured 326.56 s encode / 278.76 s decode at
4T for the 382 MB tumor BAM under host load 107–265, so treat those as host-load numbers, not
product throughput). To exercise the same CLI path quickly, use the small fixture (`info` on it shows
`block_size: 6291456`; adding `--block-size 32M` reproduces the old `e1cd24d3…` bytes):

```sh
./build/ontzip enc --codec bam2 --ref tests/fixtures/cram/ref.fa \
  tests/fixtures/cram/sample.bam /tmp/ontz-qs/sample.bam2.ontz
# bytes: 1339 -> 1261 (1.062x) blocks: 1
shasum -a 256 /tmp/ontz-qs/sample.bam2.ontz
# 4af6769641ea4ed7e3177ddb3b4935deda830f3c57e98263b91b398cbfc157ec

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
| FASTQ | `fastq` (FQZ1 at 8M): 87,700,166 B on `gm24631_271`; FQZ4 v2 at 64M: 85,626,905 B | `fastq-nn` (FQZ10): 76,398,740 B on `gm24631_271` (-10.20% vs SPRING, -22.71% vs zstd `-19`; SME-host default T=128, canonical `ONTZIP_SME=0`/non-SME 76,397,192 B); 153,543,279 B zymo (canonical 153,541,720 B); 269,986,436 B 16S (canonical 269,984,876 B); v2 gm 77,919,792 B (slow, whole-file, UUID-headered 4-line input) |
| BAM | `bam --ref` (BAMZ v1 rANS): 109,754,801 B on `demo_tumor.bam`; 222 MB/s 1T / 570 MB/s 4T decode | `bam2 --ref` (BAMZ v6, 6 MiB default): 91,593,234 B (`dbe4c1b1…`, 62 blocks; +0.1347% vs 32 MiB); normal 41,653,647 B; demo 30,208,111 B; explicit `--block-size 32M` reproduces 91,470,017 B (-17.01% vs CRAM v3.1), normal 41,563,780 B, demo 30,126,526 B (slow) |
| VCF | `vcf` (VCF4): 20,599,877 B on GIAB happy (-79.86% vs BGZF); Tier 1 9,795,367 B; SUP 19,668,485 B | VCF4 is already the smallest VCF format in ONTZ |
| BED | `bed` (BEDZ v2): GIAB BED 10,745,826 B (-66.09% vs zstd `-19`); pileup 7,134,583 B | BEDZ v2 is the archive format |
| Many files | `corpus create` manifest mode `best` (ONTC v2, dedup + recipes) | `best` with structured FQZ10 headers + structured BLOW5 metadata + DNA-CM2 / CRAM recipe `CRR1` / joint FASTQ+BAM recipe `BFQ1`: 16-member archive **1,583,113,580 B** (`dd90b38b…`; 174,254 chunks, 211 blocks: 150 raw, 33 zstd, 0 LZMA, 28 DNA-CM2; −666,517 B vs the Wave 15B archive 1,583,780,097 B `f06553d5…`, −1,031,574 B vs the H2j archive 1,584,145,154 B `d3d94ace…`; 16 members, 3 refs; plasmid_basecalls routing unchanged `fastq-cons`); joint FASTQ+BAM archive 105,824,256 B (H2i measurement, not re-run in H2j/H2k) |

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
python3 -m unittest discover -s python/tests -v   # 46 tests (16 API + 13 ctypes + 17 lib-backend/parity), ~6.4 s with build/ontzip + build/libontzip.dylib
```

Full reference, exit codes, streaming/memory behaviour, and limitations:
[PYTHON_API.md](PYTHON_API.md).

## 8. Troubleshooting and cleanup

| Symptom | Cause / fix |
|---|---|
| `ontzip: unknown command: --version` (exit 2) | Only on the v1.0.0 binary (no `version`/`--version`/`-V`); v1.0.1 prints `ontzip 1.0.1` + container/codec info and exits 0. On v1.0.0 use `--help`, `codecs`, `info`, `selftest`, and the binary SHA-256 |
| `record index not found: <path>.oidx (build it with: ontzip index build <container>)` | Build the sidecar with `ontzip index build <container>` (add `--ref <ref.fa>` for BAM/BAM2) |
| `ontzip: unknown codec: X` (exit 2) | Check `./build/ontzip codecs` or the codec list in `--help` / [USAGE.md](USAGE.md) |
| `gzip` FASTQ rejected by `fastq-nn` | FQZ10 needs plain 4-line FASTQ with UUID headers; pipe `gzip -dc file.fastq.gz \| ...` |
| `verify`/`info` on a PQTZ file | PQTZ is the table format (`format=pqt0`, `codec=table`); use `dec` or `table dec` |
| BAM/BAM2/CRAM decode needs reference | Pass the same `--ref` used for encode (CRAM decode always requires `--ref`) |
| `/tmp/ontz-qs` scratch files | Remove with `rm -rf /tmp/ontz-qs` when done |

```sh
rm -rf /tmp/ontz-qs
```
