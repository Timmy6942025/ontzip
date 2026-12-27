# Datasets — provenance, licenses, hashes, and how to obtain them

ONTZ's benchmark corpora are **not committed to the repository** (they are ~3.4 GB and are
listed in `.gitignore`). This page documents exactly where every corpus file comes from, its
license, its byte size and SHA-256, and the commands to download it and reproduce the
benchmark results in [BENCHMARKS.md](BENCHMARKS.md) and [benchmarks/](benchmarks/).

All raw datasets are public objects in the **ONT Open Data** S3 bucket
(`s3://ont-open-data`, region `eu-west-1`, no AWS account or credentials required):

- Bucket: <https://ont-open-data.s3.amazonaws.com/>
- Registry entry: <https://registry.opendata.aws/ont-open-data/>
- Documentation: <https://labs.epi2me.io/dataindex/>

## Licenses

| Source | License | Notes |
|---|---|---|
| ONT Open Data bucket (`ont-open-data`) | **CC BY-NC 4.0** (Attribution-NonCommercial 4.0 International) | Per <https://registry.opendata.aws/ont-open-data/>. Attribution: Oxford Nanopore Technologies Benchmark Datasets, accessed from `https://registry.opendata.aws/ont-open-data`. Non-commercial use only; check the bucket's per-dataset `README.md` for any dataset-specific terms. |
| GIAB benchmark VCF (`giab_hg001_happy.vcf.gz`, hosted in the ONT bucket under `giab_2025.01/`) | **No restrictions** (NIST / Genome in a Bottle) | Per <https://registry.opendata.aws/giab/>: "There are no restrictions on the use of this data." The file is redistributed by ONT inside the `ont-open-data` bucket. |
| GRCh38 chr20 reference (`chr20.fna`, `demo.fasta`) | GRCh38 reference sequence, public | `chr20.fna` is `GCA_000001405.15_GRCh38_no_alt_analysis_set_chr20.fna` from the ONT Open Data demo bundle (md5 `b18e6c531b0bd70e949a7fc20859cb01`); `demo.fasta` is the chr6/chr20/chrM reference shipped with the ONT `wf-human-variation` demo. |
| Derived files (`signal_subset.ontr`, `plasmid_subset.ontr`, `plasmid_basecalls.fastq`, `happy_200k.pqt0`, `ref*` FASTQ) | Same as their source datasets | Generated locally by the commands below; not redistributed. |

If you use these datasets in academic work, cite the original data providers (Oxford Nanopore
Technologies for the ONT Open Data bucket; NIST/GIAB for the GIAB benchmark VCF).

## Corpora

Sizes are exact bytes. "File SHA-256" is the hash of the downloaded file; "raw SHA-256" is the
hash of the uncompressed payload that ONTZ round-trips (FASTQ text, raw BAM stream, raw VCF
text, or raw int16 samples for POD5).

### Wave 1

| Local path | Source URL | Bytes | File SHA-256 | Raw payload |
|---|---|---:|---|---|
| `corpora/chrom_acc_576.pod5` | `https://ont-open-data.s3.amazonaws.com/chrom_acc_2025.06/raw/PBA15156/PBA15156_e690665b_92d7d834_576.pod5` | 245,311,232 | `98e2130ddf9476f6c7971c3d2d65126388ed2badfa30f4742dbd4da739a8992d` | 966 reads, 282,753,070 samples (565,506,140 raw int16 B); samples SHA-256 `ddc86c29a4a31679bd7178f73f19cb4eb2dde220701848f06ee48a431e71d60a` |
| `corpora/gm24631_271.fastq.gz` | `https://ont-open-data.s3.amazonaws.com/gm24631_q20_2021.08/basecalls/20210728_1704_1F_PAH87255_db2ae4b3/pass/fastq_runid_ead1d58e0a7e595450e7473c2050bae604c8b722_client1_271_0.fastq.gz` | 111,565,984 | `58b0bd6c613d50a7aca06539ca6806c3d1519c4701792e2ad2ec7a56314a41fc` | 3,886 reads, 123,012,560 bases, 246,637,171 raw FASTQ B; raw SHA-256 `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74` |
| `corpora/signal_subset.ontr` | derived from `chrom_acc_576.pod5` (see below) | 138,208,120 | `b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d` | 242 reads (every 4th), 69,097,518 samples; samples SHA-256 `af9c243542625103cd5b18e42ed7dceef671927d3b948b16b3525f00e2483589` |

### Wave 2

| Local path | Source URL | Bytes | File SHA-256 | Raw payload |
|---|---|---:|---|---|
| `corpora/wave2/zymo_gut_200k.fastq.gz` | `https://ont-open-data.s3.amazonaws.com/misc/zymo.gut.200k.fastq.gz` | 284,634,034 | `4dd14919744a6efbf4dc7243edce9cf39c19730ebb89a7263c52a1ceced9124d` | 200,000 reads, 317,695,885 bases, 711,760,223 raw FASTQ B; raw SHA-256 `4fb5bda6856852b4e374a010e70461509ef4538851c3b6bceb1c488453f8a7e2` |
| `corpora/wave2/bact_16s_barcode05.fastq` | `https://ont-open-data.s3.amazonaws.com/pathogen_surveillance_2025.09/basecalls/fastq/barcode05/barcode05.fastq` | 1,039,248,644 | `d8ea3349fd58143fa0d6f8047847685d837f7418d6124c0d1c16841558aabffd` | 334,571 reads, 512,598,331 bases (plain FASTQ; file SHA = raw SHA) |
| `corpora/wave2/demo_tumor.bam` | `https://ont-open-data.s3.amazonaws.com/misc/demo-setup/app-home/demo/epi2me-labs/wf-somatic-variation/v1.4.0/wf-somatic-variation-demo/demo_tumor.bam` | 207,601,904 | `3d11695b9c7b6110fafeec787c983dc30e62bc02eabfebc86b8280167c3cc485` | 14,990 records, 224,492,945 bases, 382,070,490 raw BAM B; raw SHA-256 `a125889076873e9a212d0188724067cdbbc0581a9ea3b191a9a7712e0445981c` |
| `corpora/wave2/demo_normal.bam` | `https://ont-open-data.s3.amazonaws.com/misc/demo-setup/app-home/demo/epi2me-labs/wf-somatic-variation/v1.4.0/wf-somatic-variation-demo/demo_normal.bam` | 90,012,452 | `c3d7f3c5e82732e0ade5c1524c17a03561397915f8ed410da2372443f162869e` | 7,642 records, 97,084,611 bases, 163,501,549 raw BAM B; raw SHA-256 `656f95f8b735be02e3cde957315a507e4e01a3d51252fdadece0f1e3d87d8a62` |
| `corpora/wave2/demo.bam` | `https://ont-open-data.s3.amazonaws.com/misc/demo-setup/app-home/demo/epi2me-labs/wf-human-variation/2.4.1/wf-human-variation-demo/demo.bam` | 69,977,139 | `c48afe5d794c781582dc9e0be11d4e68e4373903f1c5f15ce8beca11643b303c` | 6,632 records, 71,426,197 bases, 128,498,002 raw BAM B; raw SHA-256 `cdb6ed56e3f7e98b164c572d06103036eb871c8daadd26eef07bd553fc2c81d1` |
| `corpora/wave2/chr20.fna` | `https://ont-open-data.s3.amazonaws.com/misc/demo-setup/app-home/demo/epi2me-labs/wf-somatic-variation/v1.4.0/wf-somatic-variation-demo/GCA_000001405.15_GRCh38_no_alt_analysis_set_chr20.fna` | 65,518,244 | `0ff3eab72be69fad01973c2261b965e1e4bd6bc49b77bb858d603ffbe11456d7` | GRCh38 chr20 reference (md5 `b18e6c531b0bd70e949a7fc20859cb01`) |
| `corpora/wave2/demo.fasta` | `https://ont-open-data.s3.amazonaws.com/misc/demo-setup/app-home/demo/epi2me-labs/wf-human-variation/2.4.1/wf-human-variation-demo/demo.fasta` | 238,627,688 | `50c15bd3c4bf5a3ee288db8f48bed59801c5d522bac6ab4188a6c452fc331995` | chr6/chr20/chrM reference for `demo.bam` |
| `corpora/wave2/plasmid_556.pod5` | `https://ont-open-data.s3.amazonaws.com/plasmid_2025.04/raw/FBC24981_rep2/pod5/FBC24981_f1e239a2_ce156b78_36.pod5` | 556,222,416 | `342d303bcd05ecb794398d12e3645e1386cddf1a7d2a2610a72da28c542af533` | 208 reads, 654,130,945 samples (1,308,261,890 raw int16 B); samples SHA-256 `96a8c5797b0a4737d1b7dfd0ef5279b4567b6091e75329f379c235b19e0ef2fe` |
| `corpora/wave2/giab_hg001_happy.vcf.gz` | `https://ont-open-data.s3.amazonaws.com/giab_2025.01/analysis/happy-benchmark/hac/HG001_PAW81754/happy_GIABv4.2.1.vcf.gz` | 102,304,634 | `78a37b2b63c30181fdd2d473fc7ab9ea77fdae0c5a8f5bde63df4ad6f590e161` | 5,856,769 records, 1,160,380,574 raw VCF B, 212 header lines, 2 samples; raw SHA-256 `de5edef1693fb800cd87286d5a2b36cabc8eaf3e3a6319be2d01566f08a428db` |

### Derived corpora (generated locally, not downloaded)

| Local path | Generated from | Command / method | Bytes | SHA-256 |
|---|---|---|---:|---|
| `corpora/signal_subset.ontr` | `corpora/chrom_acc_576.pod5` | `./build/ontzip pod5-to-ontr corpora/chrom_acc_576.pod5 corpora/signal_subset.ontr --stride 4` (every 4th read) | 138,208,120 | `b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d` |
| `corpora/wave2/plasmid_subset.ontr` | `corpora/wave2/plasmid_556.pod5` | `./build/ontzip pod5-to-ontr corpora/wave2/plasmid_556.pod5 corpora/wave2/plasmid_subset.ontr --stride 4` (every 4th read: 52 reads) | 292,207,140 | `1fb964abaa8d60a266f621576c2264b7c58a1b989a469aa920a65f076e8f4667` |
| `corpora/wave2/plasmid_basecalls.fastq` | S3 `plasmid_2025.04/basecalls/hac/FBC24981/` (`barcodeNN/*.fastq` + `unclassified/*.fastq`) | Match the 208 pod5 read UUIDs by streaming the S3 FASTQs; scripts in `experiments/joint-archive/tools/` (`find_bc.py`, `extract_unclass.py`, `getrec.py`). 203 records matched (5 UUIDs absent from hac basecalls). | 15,383,355 | `bc95750529491dad0d55ff81e83704d37ae8a801695df429776702d26d69499b` |
| `corpora/wave2/happy_200k.pqt0` | `corpora/wave2/giab_hg001_happy.vcf.gz` (first 200,000 records) | `experiments/vcf-parquet/scripts/vcf_to_parquet.py` (R4) + `tools/parquet_ontz.py` `build_pqt` (R5) — PQT0 columnar interchange table, 200,000 rows, 11 columns | 46,308,825 | `e4960af6954da1e44f60cd9c507c39f0ee9d44db37953b8e3fecc3552ce0276d` |
| `corpora/wave2/demo_tumor.bam.bai`, `demo.bam.bai`, `chr20.fna.fai`, `demo.fasta.fai` | `samtools index` / `samtools faidx` | Index files for the BAM/FASTA corpora (not needed for ONTZ itself) | — | — |

The `ref` conformance corpora are produced on the fly from the BAMs with
`samtools fastq -T '*' <bam>` (for example `samtools fastq -T '*' corpora/wave2/demo_tumor.bam`
→ 480,143,295 B FASTQ, 13,525 reads, 221,451,311 bases, SHA-256
`516dd4e999c88e63d1cd92e13d7738f7dd6e257df73aa7bec0b50bf290d48977`).

## Download commands

Run from the repository root. The script is idempotent (skips files whose size already
matches) and verifies sizes; afterwards check the SHA-256 values against the tables above.

```sh
mkdir -p corpora/wave2
B=https://ont-open-data.s3.amazonaws.com

dl() {  # dl <url> <out> <expected_bytes>
  if [ -f "$2" ] && [ "$(stat -f%z "$2" 2>/dev/null || stat -c%s "$2")" = "$3" ]; then
    echo "SKIP $2 ($3 B)"; return 0
  fi
  curl -fsSL -C - --retry 5 --retry-delay 3 -o "$2" "$1" || { echo "FAIL $2"; return 1; }
  got=$(stat -f%z "$2" 2>/dev/null || stat -c%s "$2")
  [ "$got" = "$3" ] && echo "OK $2 $got" || echo "SIZE_MISMATCH $2 got=$got exp=$3"
}

# Wave 1
dl "$B/chrom_acc_2025.06/raw/PBA15156/PBA15156_e690665b_92d7d834_576.pod5" corpora/chrom_acc_576.pod5 245311232
dl "$B/gm24631_q20_2021.08/basecalls/20210728_1704_1F_PAH87255_db2ae4b3/pass/fastq_runid_ead1d58e0a7e595450e7473c2050bae604c8b722_client1_271_0.fastq.gz" corpora/gm24631_271.fastq.gz 111565984

# Wave 2
dl "$B/misc/zymo.gut.200k.fastq.gz" corpora/wave2/zymo_gut_200k.fastq.gz 284634034
dl "$B/pathogen_surveillance_2025.09/basecalls/fastq/barcode05/barcode05.fastq" corpora/wave2/bact_16s_barcode05.fastq 1039248644
dl "$B/misc/demo-setup/app-home/demo/epi2me-labs/wf-somatic-variation/v1.4.0/wf-somatic-variation-demo/demo_tumor.bam" corpora/wave2/demo_tumor.bam 207601904
dl "$B/misc/demo-setup/app-home/demo/epi2me-labs/wf-somatic-variation/v1.4.0/wf-somatic-variation-demo/demo_normal.bam" corpora/wave2/demo_normal.bam 90012452
dl "$B/misc/demo-setup/app-home/demo/epi2me-labs/wf-human-variation/2.4.1/wf-human-variation-demo/demo.bam" corpora/wave2/demo.bam 69977139
dl "$B/misc/demo-setup/app-home/demo/epi2me-labs/wf-somatic-variation/v1.4.0/wf-somatic-variation-demo/GCA_000001405.15_GRCh38_no_alt_analysis_set_chr20.fna" corpora/wave2/chr20.fna 65518244
dl "$B/misc/demo-setup/app-home/demo/epi2me-labs/wf-human-variation/2.4.1/wf-human-variation-demo/demo.fasta" corpora/wave2/demo.fasta 238627688
dl "$B/plasmid_2025.04/raw/FBC24981_rep2/pod5/FBC24981_f1e239a2_ce156b78_36.pod5" corpora/wave2/plasmid_556.pod5 556222416
dl "$B/giab_2025.01/analysis/happy-benchmark/hac/HG001_PAW81754/happy_GIABv4.2.1.vcf.gz" corpora/wave2/giab_hg001_happy.vcf.gz 102304634

# Derived corpora (after building ./build/ontzip; see README Quick start)
./build/ontzip pod5-to-ontr corpora/chrom_acc_576.pod5 corpora/signal_subset.ontr --stride 4
./build/ontzip pod5-to-ontr corpora/wave2/plasmid_556.pod5 corpora/wave2/plasmid_subset.ontr --stride 4
```

Verify the downloads:

```sh
shasum -a 256 corpora/chrom_acc_576.pod5 corpora/gm24631_271.fastq.gz corpora/signal_subset.ontr \
  corpora/wave2/zymo_gut_200k.fastq.gz corpora/wave2/bact_16s_barcode05.fastq \
  corpora/wave2/demo_tumor.bam corpora/wave2/demo_normal.bam corpora/wave2/demo.bam \
  corpora/wave2/chr20.fna corpora/wave2/demo.fasta corpora/wave2/plasmid_556.pod5 \
  corpora/wave2/giab_hg001_happy.vcf.gz corpora/wave2/plasmid_subset.ontr \
  corpora/wave2/plasmid_basecalls.fastq corpora/wave2/happy_200k.pqt0
```

## Reproducing the benchmark results

All benchmark numbers in [BENCHMARKS.md](BENCHMARKS.md), [benchmarks/leaderboard.md](benchmarks/leaderboard.md)
and [conformance/leaderboard.md](conformance/leaderboard.md) were measured on the same host
(Apple M4 Pro, 12 cores, 24 GB RAM, macOS arm64) with the corpora above.

```sh
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
blood build -o build/ontzip
./build/ontzip selftest

# ONTZ vs generic baselines (zstd, gzip, BGZF) — writes results.json + leaderboard.md
tools/bench.sh verify          # re-check recorded baseline bytes
tools/bench.sh selftest        # validate the harness
tools/bench.sh baselines --only wave2 --timeout 7200   # Wave 2 baselines

# Codec conformance + leaderboard (all codecs, all corpora, edge cases)
tools/conformance.sh --all --wave2

# Single-corpus examples
./build/ontzip bench --codec signal --block-size 8M --threads 4 corpora/signal_subset.ontr
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 8M --threads 4 -
./build/ontzip bench --codec pod5 --threads 4 corpora/wave2/plasmid_556.pod5
./build/ontzip bench --codec bam2 --ref corpora/wave2/chr20.fna --threads 4 corpora/wave2/demo_tumor.bam
./build/ontzip bench --codec vcf --threads 4 corpora/wave2/giab_hg001_happy.vcf.gz
```

The specialized baselines (POD5 VBZ, FLAC, SPRING, CoLoRd, CRAM v3.1, BGZF, zstd, gzip,
Parquet+zstd) are documented with exact commands in
[benchmarks/specialized_baselines.md](benchmarks/specialized_baselines.md) and
[benchmarks/wave2_baselines.md](benchmarks/wave2_baselines.md); the tools are external
(`samtools`/`bgzip`, `flac`, `zstd`, `gzip`, `pod5` Python package, SPRING, CoLoRd, `pyarrow`)
and are not vendored in this repository.

## Notes

- **Disk usage**: all corpora together are ~3.4 GB. `corpora/` is gitignored; do not commit
  dataset files.
- **No decompressed temp files**: ONTZ streams FASTQ from `gzip -dc` and BAM/VCF from
  `bgzip -dc` over stdin/stdout; benchmark harnesses load corpora in memory or pipe them and
  never write multi-hundred-MB decompressed files to disk.
- **Hashes**: the raw-payload SHA-256 values above are the same values checked by
  `tools/conformance.sh` and `tools/bench.sh` for every round-trip; the file SHA-256 values
  let you confirm a download is byte-identical to the file used for the published numbers.
- **SPRING on `zymo_gut_200k.fastq.gz`**: SPRING is not lossless on this file (header `@`
  corruption); see [benchmarks/wave2_baselines.md](benchmarks/wave2_baselines.md). CoLoRd is
  the strongest lossless FASTQ baseline on zymo and 16S.
