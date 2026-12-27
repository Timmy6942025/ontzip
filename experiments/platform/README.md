# ontzip_platform — ONTZ platform/ecosystem prototype (Wave 1)

Standalone Blood package implementing the ONTZ platform layer: profiles, versioned codec
registry, block/record index and random access, info JSON, recovery, high-level encode/decode
API, interop (`pod5 -> ontr`, `bam -> sam`), table wrapper, and a thin CLI. Full design and
measurements: [`docs/PLATFORM.md`](../../docs/PLATFORM.md).

## Layout

```
experiments/platform/
  package.blood          standalone package (name ontzip_platform, entry ontzip_platform.main)
  main.blood             CLI entry (provides PoolTasks + FFI services)
  platform/
    profiles.blood       4 profiles x 6 formats -> codec/mode/block-size plan (24 rows)
    registry.blood       codec IDs, payload magics, versions, status, random-access class
    index.blood          footer index reader, Reader (block/range/record/read), .oidx sidecar
    info.blood           ontzip.info.v1 JSON + text, shallow/deep inspection
    recovery.blood       resync recovery + optional rebuilt container (ontzip.recovery.v1)
    api.blood            encode_file/decode_file/encode_bytes/decode_bytes/verify_file
    interop.blood        pod5->ontr wrapper, pure-Blood bam->sam
    cli.blood            CLI commands
    fmt.c                %g float formatting + rename/unlink helpers for atomic output
  src/                   copied root src/ snapshot (66 .blood files) + one additive wrapper
                         src/bam/v2.blood: decode_block_public
  results/               saved JSON + /usr/bin/time -l logs for all measurements
  build/ontzip-platform  built binary (3,537,212 B)
```

## Build and test

```sh
cd experiments/platform
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
blood check
blood lint
blood build -o build/ontzip-platform
./build/ontzip-platform selftest     # selftest: 25/25 passed
```

## Commands

```
enc [--profile fast|balanced|max|archive] [--codec ...] [--signal-mode ...]
    [--block-size N] [--threads N] [--ref ref.fa] [--verify] [--index] [--json] [in] [out]
dec [--threads N] [--ref ref.fa] [--json] [in] [out]
info [--json] [--deep] [--ref ref.fa] [--index path] <file>
verify [--json] [--ref ref.fa] <file>
profiles [--json]
codecs [--json]
index build <container> [sidecar] [--ref ref.fa] [--json]
index show <sidecar> [--json]
get-block <container> <seq> [out] [--ref ref.fa]
get-range <container> <offset> <length> [out] [--ref ref.fa]
get-record <container> <ordinal> [out] [--index sidecar] [--ref ref.fa]
get-read <container> <uuid> [out] [--index sidecar] [--ref ref.fa]
recover <container> [out] [--rebuild] [--ref ref.fa] [--report path] [--json]
table enc|dec [--mode auto|columnar|fastq] [in] [out]
bam2sam [in] [out] [--ref ref.fa]
pod5-to-ontr <in.pod5> <out.ontr> [--stride N] [--limit N]
bench-random <container> [--samples N] [--seed N] [--range-len N] [--ref ref.fa] [--json]
bench-recovery <container> [--ref ref.fa] [--json]
selftest
```

`in`/`out` omitted or `-` means stdin/stdout. File outputs are written to a sibling temp file
and renamed on success; reports go to stderr when the binary output is stdout.

## Results summary (details in docs/PLATFORM.md)

- Signal `signal_subset.ontr`: fast 57,484,252 B / balanced 56,307,718 B / max+archive
  56,092,001 B; FLAC -8 59,259,707 B measured on the same file.
- FASTQ `gm24631_271.fastq.gz`: fast 87,700,166 B / balanced 86,705,711 B / max+archive
  85,626,905 B; SPRING 85,078,528 B measured on the same file.
- BAM `demo.bam --ref demo.fasta`: fast 39,582,837 B / balanced 39,734,885 B / max+archive
  35,435,672 B; `demo_tumor.bam`: fast 109,754,801 B vs CRAM v3.1 L9 109,813,798 B measured.
- VCF `giab_hg001_happy.vcf.gz`: fast/balanced 28,733,704 B / max+archive 28,695,221 B vs
  BGZF 102,304,634 B.
- POD5 `plasmid_556.pod5`: fast 525,714,496 B / balanced 511,722,541 B / max+archive
  514,518,926 B; balanced is smallest (64 MiB SCM3 is larger than 8 MiB SCM3 on this corpus).
- PQT0 `happy_200k.pqt0`: generic 46.3 MB; `table enc` 2,679,418 B (round-trip SHA matches).
- Random access: signal fast block median 4,007 µs (637 MB/s), record 4,364 µs; FASTQ fast
  block 46,849 µs, record 76,389 µs; POD5 fast block 28,205 µs, record 26,496 µs; BAM/VCF
  block-level only (counts-only sidecar).
- Recovery: all 10 variants verified true on signal/fastq/generic/vcf/bam/pod5 containers.
- Interop: `pod5-to-ontr --stride 4` on `chrom_acc_576.pod5` SHA matches `signal_subset.ontr`;
  `bam2sam` matches `samtools view -h --no-PG` SHA on `demo.bam` (raw and ONTZ BAM container).

## Wave 2 integration notes

1. Expose `decode_block_public` (or make `decode_block` public) in root `src/bam/v2.blood`;
   then replace `experiments/platform/src/` snapshot with a real dependency on root `src/`.
2. Root `src/table/stream.blood` should reject `--threads`/`--ref`/unknown `--mode` like
   `platform/cli.blood` does; root `enc` should route PQT0/Parquet to table mode or document
   the generic fallback.
3. Root `io.blood` should stream gzip FASTQ auto-decompression (prototype is in-memory) and
   root `bench` should accept BAM/VCF stdin.
4. Add per-record offsets for BAM/VCF `.oidx` and a POD5 read-id table; stream `bam2sam` and
   `recover` for multi-GB inputs.
5. `platform/fmt.c` adds `ontzip_rename`/`ontzip_unlink`; root can use `std.sys.Fs.write_atomic`
   or equivalent C helpers for atomic streaming output.
