# Datasets — provenance, licenses, hashes, and how to obtain them

ONTZ's benchmark corpora are **not committed to the repository** (they are ~5.4 GB and are
listed in `.gitignore`). This page documents exactly where every corpus file comes from, its
license, its byte size and SHA-256, and the commands to download it and reproduce the
benchmark results in [BENCHMARKS.md](BENCHMARKS.md) and [benchmarks/](benchmarks/).

Most raw datasets are public objects in the **ONT Open Data** S3 bucket
(`s3://ont-open-data`, region `eu-west-1`, no AWS account or credentials required):

- Bucket: <https://ont-open-data.s3.amazonaws.com/>
- Registry entry: <https://registry.opendata.aws/ont-open-data/>
- Documentation: <https://labs.epi2me.io/dataindex/>

Wave 4 adds two non-ONT-bucket sources: the **gtgseq** AWS Open Data bucket (Garvan Institute
long-read benchmark data, BLOW5) and the **slow5lib** GitHub repository (MIT-licensed BLOW5
example). See the license table and Wave 4 section below.

## Licenses

| Source | License | Notes |
|---|---|---|
| ONT Open Data bucket (`ont-open-data`) | **CC BY-NC 4.0** (Attribution-NonCommercial 4.0 International) | Per <https://registry.opendata.aws/ont-open-data/>. Attribution: Oxford Nanopore Technologies Benchmark Datasets, accessed from `https://registry.opendata.aws/ont-open-data`. Non-commercial use only; check the bucket's per-dataset `README.md` for any dataset-specific terms. |
| GIAB benchmark VCF (`giab_hg001_happy.vcf.gz`, hosted in the ONT bucket under `giab_2025.01/`) | **No restrictions** (NIST / Genome in a Bottle) | Per <https://registry.opendata.aws/giab/>: "There are no restrictions on the use of this data." The file is redistributed by ONT inside the `ont-open-data` bucket. |
| GRCh38 chr20 reference (`chr20.fna`, `demo.fasta`) | GRCh38 reference sequence, public | `chr20.fna` is `GCA_000001405.15_GRCh38_no_alt_analysis_set_chr20.fna` from the ONT Open Data demo bundle (md5 `b18e6c531b0bd70e949a7fc20859cb01`); `demo.fasta` is the chr6/chr20/chrM reference shipped with the ONT `wf-human-variation` demo. |
| Garvan Institute long-read benchmark data (`gtgseq` bucket; `uhr_rna004_20k.blow5`) | **No explicit license file**; AWS Open Data bucket, citation requested | <https://gentechgp.github.io/gtgseq/>; cite Wong et al., *GigaScience* 2024, doi:10.1093/gigascience/giae016. Underlying UHR RNA004 reads are deposited in ENA under `ERR12997170`. |
| `slow5lib` example (`example3.blow5`) | **MIT** | From <https://github.com/hasindu2008/slow5lib> (`examples/adv/example3.blow5`); slow5lib is MIT-licensed. |
| GIAB benchmark BEDs and SV truth VCF (`hg002_benchmark_*.bed*`, `hg002_sv_tier1_v0.6.{bed,vcf.gz}`, `hg001_calls.bed`) | **No restrictions** (NIST / Genome in a Bottle) | Same terms as the GIAB benchmark VCF above; redistributed inside the ONT Open Data bucket. |
| *M. tuberculosis* H37Rv reference (`tb_nc000962.3.fasta`) | ONT Open Data bucket **CC BY-NC 4.0**; sequence is NCBI RefSeq `NC_000962.3` | Shipped with the ONT `wf-tb-amr` demo; reference sequence is public NCBI data. |
| Derived files (`signal_subset.ontr`, `plasmid_subset.ontr`, `plasmid_basecalls.fastq`, `happy_200k.pqt0`, `ref*` FASTQ, `demo_tumor.v31.cram`) | Same as their source datasets | Generated locally by the commands below; not redistributed. |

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

### Wave 4 (`corpora/wave4/corpus/`)

Added 2026-12-27 by the corpus-expansion & provenance thread: FAST5, SLOW5/BLOW5, CRAM,
BED, plus extra POD5/FASTQ/BAM/VCF. 19 files, 1,635,631,307 B total. Sibling directories
`corpora/wave4/{fast5,slow5,bed}/` are populated by other Wave 1 threads and are not listed
here. Full manifest with licenses and raw-payload hashes:
`corpus-wave4/manifest.tsv` (Wave 1 handoff artifacts).

| Local path | Source URL | Bytes | File SHA-256 | Raw payload |
|---|---|---:|---|---|
| `corpora/wave4/corpus/fast5_pass_pag25415_549.fast5` | `https://ont-open-data.s3.amazonaws.com/gm24385_q20_2021.07/flowcells/20210702_1659_2A_PAG25415_51bbc449/fast5_pass/PAG25415_pass_6de80015_549.fast5` | 3,232,511 | `59aec932473f5c7fab1717bcdccf330d8fb7e8cd9ecf9121718510e5afeaf981` | multi-read FAST5 v2.3, 67 reads, 2,623,770 samples (5,247,540 raw int16 B), all 67 reads carry Basecall_1D Fastq; Raw/Signal is VBZ-compressed (HDF5 filter 32020); signal SHA-256 `cee5c3217a8c2c21f11578661fc729b04f3fb509d949f0f7349d35828708b12c` |
| `corpora/wave4/corpus/fast5_pass_far58230_5533.fast5` | `https://ont-open-data.s3.amazonaws.com/rrms_2022.07/flowcells/Benchmarking_ASmethylation_COLO829BL_1-5/COLO829BL_2/20211123_1709_X2_FAR58230_e24aee17/fast5_pass/FAR58230_pass_79fbdf94_5533.fast5` | 10,455,943 | `ff0d2a7464498a525248c57b67983fdc0283753d23d5504d693fdc363796c6bb` | multi-read FAST5 v2.3, 214 reads, 7,647,175 samples (15,294,350 raw int16 B), all 214 reads carry Basecall_1D Fastq; signal SHA-256 `9319225ae39ff494ebeff088682e97ffd86704076101efe3c3653f273dcbb7ff` |
| `corpora/wave4/corpus/uhr_rna004_20k.blow5` | `https://gtgseq.s3.amazonaws.com/misc/sub/ont-rna004-rna/PNXRXX240011_reads_20k.blow5` | 719,411,836 | `bce9ba28305cf477a30b9ded2df9095df3e3e604602893952440a725d5f80ed9` | BLOW5 v0.2.0 (zlib records, svb-zd signal), 1 read group, 6 aux fields, 20,000 records (UHR RNA004 direct-RNA 20k subset), 772,479,808 samples (1,544,959,616 raw int16 B); signal SHA-256 `18167f44cef07384f88801e2dd2c140d4848c5f783b3a44b8fac4e5148671bfa` |
| `corpora/wave4/corpus/example3.blow5` | `https://raw.githubusercontent.com/hasindu2008/slow5lib/master/examples/adv/example3.blow5` | 706,116 | `f5716e06780fc03fb6e15bc6056c8a9f4fb05b911b87fdcbd825c95d6567a157` | BLOW5 v0.2.0 (zlib records, svb-zd signal), 1 read group, 6 aux fields, 10 records, 939,392 samples (1,878,784 raw int16 B); signal SHA-256 `3f2d954abbf9f41a84ab8ed33b9edb6a772e0e572dae4876238de459868b00ed`; `slow5tools view` text SHA-256 `b41f5a7cc2bc794e8929fa5b067f35d34647ed91ebb86466a336935510620b7d` |
| `corpora/wave4/corpus/demo_tumor.v31.cram` | derived from `corpora/wave2/demo_tumor.bam` + `corpora/wave2/chr20.fna` (see derived table) | 110,193,369 | `176fc846b7b34a0101a8b75fa7811e2b2656cd8ae36fccbadeff0d1896a5e7ce` | CRAM v3.1 (magic `CRAM`, version bytes `03 01`), chr20 reference (M5 `b18e6c531b0bd70e949a7fc20859cb01`), 14,990 records, 224,493,646 bases; 502,302,551 raw SAM B; SAM SHA-256 `6dfe71de4d8c7c15c70e22bbfe58ede9fed0b8a2a08c7b410902da2196e6ad94` (identical to source BAM) |
| `corpora/wave4/corpus/demo_haplotagged_v30.cram` | `https://ont-open-data.s3.amazonaws.com/misc/demo-setup/app-home/instances/wf-human-variation_01JBT4WC4QA5KQ9WMMYA0B7H29/output/DEMO.haplotagged.cram` | 37,771,468 | `384023011beb9c78a0a2fbc9e66ad9170ce0b960c7bee00cb85b700eddee0937` | genuine ONT CRAM v3.0 (magic `CRAM`, version bytes `03 00`), aligned chr6/chr20/chrM (decodes with `corpora/wave2/demo.fasta`), 5,318 records, 70,183,980 bases; 163,370,985 raw SAM B; SAM SHA-256 `e4a8179cb3974c6f9bc706b634c9ca5f6f7f01c3213b7cf54cb3461c2e0dbcc9` |
| `corpora/wave4/corpus/chrom_acc_pba15156_pileup_A0.bed.gz` | `https://ont-open-data.s3.amazonaws.com/chrom_acc_2025.06/analysis/PBA15156/pileup_A0.bed.gz` | 55,948,955 | `632dcd63e7158cd9edf006741ef5f4bf7846dcd8d83fd89bd2f559ab11fb7cb8` | real ONT pileup BED.gz (same flowcell PBA15156 as `corpora/chrom_acc_576.pod5`), 5,237,433 lines, 18 columns; 417,539,127 raw B; raw SHA-256 `acff2922d6800980a51d68353fdd941042df7af10d75cb776f39b64e6c3fec1b` |
| `corpora/wave4/corpus/hg002_benchmark_v4.2.1.bed` | `https://ont-open-data.s3.amazonaws.com/giab_2023.05/analysis/benchmarking/truthset/HG002_GRCh38_1_22_v4.2.1_benchmark_noinconsistent.bed` | 11,494,021 | `fba9a57c36ec88e5d14ea3e259c8866c7935f4998d3ec0fa2d6c3962da5b5575` | GIAB HG002 v4.2.1 benchmark regions BED3, 481,622 lines; plain text (file SHA = raw SHA) |
| `corpora/wave4/corpus/hg002_benchmark_v4.1_draft.bed.gz` (+ `.tbi`) | `https://ont-open-data.s3.amazonaws.com/gm24385_2020.09/extra_analyses/r9.4.1_smallvariant/HG002_GRCh38_1_22_v4.1_draft_benchmark.bed.gz` | 3,836,289 (+289,253) | `0c739a7b3c03a84a5560cd7d58ab38c9961b23dda01ba8db6969c91d398e42fc` (+`0437961209bbb6a1c5d6da1cc968c8b7daa9646ff418e687bf3e4f241c530321`) | GIAB HG002 v4.1 draft benchmark regions BED3, 481,695 lines; 11,495,169 raw B; raw SHA-256 `87a06d48b492966be08da126a3f5a6fcaf1de73c56c5bdd52c20d5cf1349a4f6`; bgzip + tabix index |
| `corpora/wave4/corpus/hg002_sv_tier1_v0.6.bed` | `https://ont-open-data.s3.amazonaws.com/gm24385_q20_2021.10/extra_analysis/structural_variants/truth/HG002_SVs_Tier1_v0.6.bed` | 725,960 | `a9bf43a242e74d403cf78f158dbf5b657b5aa5b4961fbba7218bbfe54072d82c` | GIAB HG002 SV Tier 1 v0.6 truth BED3, 34,830 lines; plain text (file SHA = raw SHA) |
| `corpora/wave4/corpus/hg001_calls.bed` | `https://ont-open-data.s3.amazonaws.com/giab_2023.05/analysis/variant_calling/hg001_hac_60x/qdna_seq/hg001_calls.bed` | 228,074 | `85907129b4936a3bf8252f7e08ebe628a61ff840604800b821b55d9636751371` | HG001 qDNAseq calls BED6 with 1 UCSC track header line, 4,978 intervals; plain text (file SHA = raw SHA) |
| `corpora/wave4/corpus/hg002_paw71238_10.pod5` | `https://ont-open-data.s3.amazonaws.com/giab_2025.01/flowcells/HG002/PAW71238/pod5/PAW71238_a8351990_11d77535_10.pod5` | 479,362,680 | `cf1ea546411b14b5cc06e7e4ad1876c615a00c7921c8bdc84b43fa89492f8db1` | HG002 R10.4.1 SUP pass reads (PAW71238, POD5 v0.3.48, MinKNOW), 2,027 reads, 553,650,293 samples (1,107,300,586 raw int16 B); samples SHA-256 `17b0221d100d798a444ae32bdf6a1caf0b7c831ea8c730ef505e6114d7841a13` |
| `corpora/wave4/corpus/tb_sample_1.bam` | `https://ont-open-data.s3.amazonaws.com/misc/demo-setup/app-home/instances/wf-tb-amr_01JBT5TRTRPNYD94BR11YT8GTC/output/Sample_1.bam` | 116,939,029 | `8dc6fc29f6529d78c4ca6626b5ac56d82c41c36608997cd9d2a251d8256e7457` | ONT aligned BAM (minimap2 `-x map-ont`) on *M. tuberculosis* H37Rv `NC_000962.3`, 119,861 records, 123,929,839 bases, 230,053,654 raw BAM B; raw SHA-256 `d41a9f97ea826e4fac0a2c4edb4972affb8fba24140e13003467a11f19c80372` |
| `corpora/wave4/corpus/tb_nc000962.3.fasta` (+ `.fai`) | `https://ont-open-data.s3.amazonaws.com/misc/demo-setup/app-home/workflows/epi2me-labs/wf-tb-amr/data/primer_schemes/V3/NC_000962.3.fasta` | 4,474,618 | `a7ac0ccec9a03ceaca06f6b2ee06126f02e991e703800134f20811418c765809` | *M. tuberculosis* H37Rv reference, 4,411,532 bp; sequence md5 `57b12ff2773c5fd3a0f879972f176e50`; `.fai` generated locally (`samtools faidx`) |
| `corpora/wave4/corpus/hg002_sup_wf_sv.vcf.gz` | `https://ont-open-data.s3.amazonaws.com/giab_2025.01/analysis/wf-human-variation/sup/HG002/PAW70337/output/SAMPLE.wf_sv.vcf.gz` | 44,040,868 | `ab4108ff572d378c5bbd01b11f1c74b3fce96cb09369385cabc9b36cace7cb02` | ONT wf-human-variation SUP HG002 SV VCF (Sniffles2), 35,807 records, 286 header lines; 546,000,094 raw VCF B; raw SHA-256 `787c06c909a44a52b01441bb8fa5783a7a439413f2f14fb93f52d2eff307d37b` |
| `corpora/wave4/corpus/hg002_sv_tier1_v0.6.vcf.gz` | `https://ont-open-data.s3.amazonaws.com/gm24385_q20_2021.10/extra_analysis/structural_variants/truth/HG002_SVs_Tier1_v0.6.vcf.gz` | 25,738,211 | `1bc8e515189e32eb02a8a2050a4f70e88a80d9ad1d9fafe65ca1931d6f7b7f13` | GIAB HG002 SV Tier 1 v0.6 truth VCF, 74,012 records, 102 header lines; 154,770,760 raw VCF B; raw SHA-256 `acb72e39b603bfdb70cf0263a47edc25a339c8855c4b056fa7b0a30716a54184` |
| `corpora/wave4/corpus/hg002_r1041_pass_61.fastq` | `https://ont-open-data.s3.amazonaws.com/giab_2023.05/flowcells/hg002/20230429_1600_2E_PAO83395_124388f5/basecalled/pass/fastq_runid_0a73e955b30dc4b0182e1abb710bca268b16d689_61_1.fastq` | 10,782,077 | `03a16671db7ff7e0f9c1ca0eeeac65c1004ca7a53199d47569972cd8f3b9fecc` | plain FASTQ (R10.4.1 pass), 246 reads, 5,363,847 bases (file SHA = raw SHA) |

**CRAM v3.1 provenance.** No small genuine ONT CRAM v3.1 was found publicly: all 115 CRAMs in
the ONT Open Data bucket are v3.0 (including `demo_haplotagged_v30.cram` above), all 136 ONT
CRAMs in ENA are v3.0, and the HPRC R2 Fiber-seq ONT CRAMs are v3.1 with embedded reference but
67–100 GB each. `demo_tumor.v31.cram` is therefore a **derived** CRAM v3.1 re-encoding of the
real ONT aligned BAM `corpora/wave2/demo_tumor.bam` with samtools 1.25 (see the derived table).

### Derived corpora (generated locally, not downloaded)

| Local path | Generated from | Command / method | Bytes | SHA-256 |
|---|---|---|---:|---|
| `corpora/signal_subset.ontr` | `corpora/chrom_acc_576.pod5` | `./build/ontzip pod5-to-ontr corpora/chrom_acc_576.pod5 corpora/signal_subset.ontr --stride 4` (every 4th read) | 138,208,120 | `b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d` |
| `corpora/wave2/plasmid_subset.ontr` | `corpora/wave2/plasmid_556.pod5` | `./build/ontzip pod5-to-ontr corpora/wave2/plasmid_556.pod5 corpora/wave2/plasmid_subset.ontr --stride 4` (every 4th read: 52 reads) | 292,207,140 | `1fb964abaa8d60a266f621576c2264b7c58a1b989a469aa920a65f076e8f4667` |
| `corpora/wave2/plasmid_basecalls.fastq` | S3 `plasmid_2025.04/basecalls/hac/FBC24981/` (`barcodeNN/*.fastq` + `unclassified/*.fastq`) | Match the 208 pod5 read UUIDs by streaming the S3 FASTQs; scripts in `experiments/joint-archive/tools/` (`find_bc.py`, `extract_unclass.py`, `getrec.py`). 203 records matched (5 UUIDs absent from hac basecalls). | 15,383,355 | `bc95750529491dad0d55ff81e83704d37ae8a801695df429776702d26d69499b` |
| `corpora/wave2/happy_200k.pqt0` | `corpora/wave2/giab_hg001_happy.vcf.gz` (first 200,000 records) | `experiments/vcf-parquet/scripts/vcf_to_parquet.py` (R4) + `tools/parquet_ontz.py` `build_pqt` (R5) — PQT0 columnar interchange table, 200,000 rows, 11 columns | 46,308,825 | `e4960af6954da1e44f60cd9c507c39f0ee9d44db37953b8e3fecc3552ce0276d` |
| `corpora/wave2/demo_tumor.bam.bai`, `demo.bam.bai`, `chr20.fna.fai`, `demo.fasta.fai` | `samtools index` / `samtools faidx` | Index files for the BAM/FASTA corpora (not needed for ONTZ itself) | — | — |
| `corpora/wave4/corpus/demo_tumor.v31.cram` | `corpora/wave2/demo_tumor.bam` + `corpora/wave2/chr20.fna` | `samtools view -C -T corpora/wave2/chr20.fna --output-fmt-option version=3.1 -@ 4 -o corpora/wave4/corpus/demo_tumor.v31.cram corpora/wave2/demo_tumor.bam` (samtools 1.25; CRAM v3.1, version bytes `03 01`; 14,990 records, 224,493,646 bases; SAM SHA-256 identical to source BAM) | 110,193,369 | `176fc846b7b34a0101a8b75fa7811e2b2656cd8ae36fccbadeff0d1896a5e7ce` |
| `corpora/wave4/corpus/tb_nc000962.3.fasta.fai` | `corpora/wave4/corpus/tb_nc000962.3.fasta` | `samtools faidx corpora/wave4/corpus/tb_nc000962.3.fasta` | 29 | — |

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

# Wave 4 (full script: corpus-wave4/download_wave4.sh in the Wave 1 handoff artifacts)
mkdir -p corpora/wave4/corpus
W=corpora/wave4/corpus
dl "$B/gm24385_q20_2021.07/flowcells/20210702_1659_2A_PAG25415_51bbc449/fast5_pass/PAG25415_pass_6de80015_549.fast5" $W/fast5_pass_pag25415_549.fast5 3232511
dl "$B/rrms_2022.07/flowcells/Benchmarking_ASmethylation_COLO829BL_1-5/COLO829BL_2/20211123_1709_X2_FAR58230_e24aee17/fast5_pass/FAR58230_pass_79fbdf94_5533.fast5" $W/fast5_pass_far58230_5533.fast5 10455943
dl "https://gtgseq.s3.amazonaws.com/misc/sub/ont-rna004-rna/PNXRXX240011_reads_20k.blow5" $W/uhr_rna004_20k.blow5 719411836
dl "https://raw.githubusercontent.com/hasindu2008/slow5lib/master/examples/adv/example3.blow5" $W/example3.blow5 706116
dl "$B/misc/demo-setup/app-home/instances/wf-human-variation_01JBT4WC4QA5KQ9WMMYA0B7H29/output/DEMO.haplotagged.cram" $W/demo_haplotagged_v30.cram 37771468
dl "$B/chrom_acc_2025.06/analysis/PBA15156/pileup_A0.bed.gz" $W/chrom_acc_pba15156_pileup_A0.bed.gz 55948955
dl "$B/giab_2023.05/analysis/benchmarking/truthset/HG002_GRCh38_1_22_v4.2.1_benchmark_noinconsistent.bed" $W/hg002_benchmark_v4.2.1.bed 11494021
dl "$B/gm24385_q20_2021.10/extra_analysis/structural_variants/truth/HG002_SVs_Tier1_v0.6.bed" $W/hg002_sv_tier1_v0.6.bed 725960
dl "$B/gm24385_2020.09/extra_analyses/r9.4.1_smallvariant/HG002_GRCh38_1_22_v4.1_draft_benchmark.bed.gz" $W/hg002_benchmark_v4.1_draft.bed.gz 3836289
dl "$B/gm24385_2020.09/extra_analyses/r9.4.1_smallvariant/HG002_GRCh38_1_22_v4.1_draft_benchmark.bed.gz.tbi" $W/hg002_benchmark_v4.1_draft.bed.gz.tbi 289253
dl "$B/giab_2023.05/analysis/variant_calling/hg001_hac_60x/qdna_seq/hg001_calls.bed" $W/hg001_calls.bed 228074
dl "$B/giab_2025.01/flowcells/HG002/PAW71238/pod5/PAW71238_a8351990_11d77535_10.pod5" $W/hg002_paw71238_10.pod5 479362680
dl "$B/misc/demo-setup/app-home/instances/wf-tb-amr_01JBT5TRTRPNYD94BR11YT8GTC/output/Sample_1.bam" $W/tb_sample_1.bam 116939029
dl "$B/misc/demo-setup/app-home/workflows/epi2me-labs/wf-tb-amr/data/primer_schemes/V3/NC_000962.3.fasta" $W/tb_nc000962.3.fasta 4474618
dl "$B/giab_2025.01/analysis/wf-human-variation/sup/HG002/PAW70337/output/SAMPLE.wf_sv.vcf.gz" $W/hg002_sup_wf_sv.vcf.gz 44040868
dl "$B/gm24385_q20_2021.10/extra_analysis/structural_variants/truth/HG002_SVs_Tier1_v0.6.vcf.gz" $W/hg002_sv_tier1_v0.6.vcf.gz 25738211
dl "$B/giab_2023.05/flowcells/hg002/20230429_1600_2E_PAO83395_124388f5/basecalled/pass/fastq_runid_0a73e955b30dc4b0182e1abb710bca268b16d689_61_1.fastq" $W/hg002_r1041_pass_61.fastq 10782077
samtools faidx $W/tb_nc000962.3.fasta
samtools view -C -T corpora/wave2/chr20.fna --output-fmt-option version=3.1 -@ 4 -o $W/demo_tumor.v31.cram corpora/wave2/demo_tumor.bam
```

Verify the downloads:

```sh
shasum -a 256 corpora/chrom_acc_576.pod5 corpora/gm24631_271.fastq.gz corpora/signal_subset.ontr \
  corpora/wave2/zymo_gut_200k.fastq.gz corpora/wave2/bact_16s_barcode05.fastq \
  corpora/wave2/demo_tumor.bam corpora/wave2/demo_normal.bam corpora/wave2/demo.bam \
  corpora/wave2/chr20.fna corpora/wave2/demo.fasta corpora/wave2/plasmid_556.pod5 \
  corpora/wave2/giab_hg001_happy.vcf.gz corpora/wave2/plasmid_subset.ontr \
  corpora/wave2/plasmid_basecalls.fastq corpora/wave2/happy_200k.pqt0

# Wave 4 (or: cd corpora/wave4/corpus && shasum -a 256 -c /path/to/corpus-wave4/SHA256SUMS)
shasum -a 256 corpora/wave4/corpus/*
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

- **Disk usage**: all corpora together are ~5.4 GB (`du -sh <repo>` = 5.4 GB;
  Wave 4 `corpora/wave4/corpus/` = 1,635,631,307 B). `corpora/` is gitignored; do not commit
  dataset files. Keep the workspace at or below 18 GB.
- **FAST5 reads need the VBZ HDF5 plugin**: the Wave 4 FAST5 `Raw/Signal` datasets are
  VBZ-compressed (HDF5 filter 32020). With the `ontzip-venv` h5py, set
  `HDF5_PLUGIN_PATH="$HOME/.local/ontzip-venv/lib/python3.14/site-packages/vbz_h5py_plugin/lib"`
  before reading `Raw/Signal`; `slow5tools` (at `~/.local/ontzip-tools/bin/slow5tools`) reads
  BLOW5/SLOW5 directly.
- **No decompressed temp files**: ONTZ streams FASTQ from `gzip -dc` and BAM/VCF from
  `bgzip -dc` over stdin/stdout; benchmark harnesses load corpora in memory or pipe them and
  never write multi-hundred-MB decompressed files to disk.
- **Hashes**: the raw-payload SHA-256 values above are the same values checked by
  `tools/conformance.sh` and `tools/bench.sh` for every round-trip; the file SHA-256 values
  let you confirm a download is byte-identical to the file used for the published numbers.
- **SPRING on `zymo_gut_200k.fastq.gz`**: SPRING is not lossless on this file (header `@`
  corruption); see [benchmarks/wave2_baselines.md](benchmarks/wave2_baselines.md). CoLoRd is
  the strongest lossless FASTQ baseline on zymo and 16S.
