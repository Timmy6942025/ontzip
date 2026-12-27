# ONTZ Research Notebook — 2024–2026 compression literature and transferable techniques

Status: Wave 4 literature thread (2026-12-27). New file; no root shared files edited.
Every prototype number below was measured on this machine (Apple M4 Pro, 12 cores, 24 GB RAM,
macOS arm64) on the ONTZ corpora with the commands shown. Literature claims name their source;
numbers reported by papers are labelled as reported, not re-measured.

Companion artifacts:
- `experiments/lit-signal-models/` — shared tables, online adaptation, SSE/APM, read-clustered
  tables, table-delta analysis on the SCM2 signal model (`sig_models.c`, `sig_clusters.c`).
- `experiments/lit-sigcomp-mlp/` — SigComp-style 64-delta-window MLP (`prep.py`,
  `train_mlx.py`, `eval_model.py`).
- `experiments/lit-fastq-reorder/` — OReO-style minimizer read reordering (`reorder_test.py`).
- `experiments/lit-vcf-context/` — held-out context-entropy analysis for VCF QQ/POS
  (`vcf_context.py`).
- `experiments/lit-crossformat-dedup/` — chr20.fna vs demo.fasta dedup (`dedup_check.py`).
- `experiments/lit-r3-transfer/` — zero-shot transfer of the R3 learned quality model to 16S.

---

## 0. Executive summary

| # | Technique (source) | ONTZ target | Measured result on ONTZ corpora | Verdict |
|---|---|---|---|---|
| 1 | Corpus-level shared entropy tables + online adaptation + SSE/APM (PAQ/cmix SSE; semi-dynamic codecs in LRCBench 2026; OpenZL pre-trained graphs 2026) | Signal | On `signal_subset` 8 MiB blocks: per-block static 6.47061 b/s (16 tables) vs global static 6.48343 b/s (1 table, +886 KB stream, saves 15 tables ≈ 231 KB → net ~−120 KB, −0.21%); on `plasmid_subset`: per-block 6.29534 b/s vs global 6.39292 b/s (+14.26 MB stream, saves ~0.42 MB tables → net +13.8 MB worse). Online adaptation (P=0..524288) and SSE/APM all worse than static (APM 6.509–6.553 b/s on signal_subset; 6.359–6.418 on plasmid). Read clustering (sq/mean/stdq/cfg) never beat per-block tables on plasmid; cfg clustering tied per-block on signal_subset. Naive cross-block table delta is larger than the full table (51.2 vs 44.6 KB/block projected). | **Reject** for general use; optional shared-table mode only for homogeneous single-run signal (≤0.5% at 8 MiB blocks, still worse than 64 MiB/single-block). |
| 2 | SigComp-style 64-symbol delta-window MLP (Xie et al., Bioinformatics 2026) | Signal | Replication on `signal_subset`: one-byte zigzag delta stream (98.19% of deltas < 256; Rice k=6 exception cost 0.15235 b/sample). MLP E=64/H=512/3 layers trained on reads 0–100: val CE 6.5263 b/sym → **6.6787 b/sample**; test 6.6927. Larger E=64/H=512/4 layers trained on reads 0–180: val CE 6.5562 → **6.7086 b/sample**. Worse than SCM1 6.4918, SCM3 64M 6.4942, SCM3 8M 6.5192, and R2's 52-feature Kalman-residual MLP 6.4532. | **Reject** raw-delta MLP at our scale; ONTZ SCM3 already beats SigComp's reported 6.00–7.09% vs VBZ (SCM3: −5.97% chrom 8M, −6.31% chrom 64M, −7.63% plasmid POD5). |
| 3 | OReO-style minimizer read reordering (Girard et al., Bioinformatics Advances 2025) | FASTQ | 16 MiB slices, DNA-only zstd-12: 16S 1,453,150 → 1,288,468 B (−11.3%); zymo 576,023 → 505,656 B (−12.2%). But FQZ5 (`fastq-cons`) on the same slices: 16S 5,150,476 → 5,135,930 B (−0.28%, permutation cost ~12.1 KB → net −2.4 KB); zymo 4,046,102 → 4,044,484 B (−0.04%, permutation cost ~7.2 KB → net +5.6 KB worse). | **Reject** for FQZ5 (SMix match model + context mixing already captures the redundancy); useful only for generic-compressor pipelines. |
| 4 | Richer context modeling for VCF fields (context mixing / adaptive contexts; VCF1 already uses GT/BD/BK for QQ and prev-bucket for POS) | VCF | Held-out (first 250k train / next 250k test of GIAB happy VCF): QQ hi 5.3982 → 5.1549 bits with `qctx+prevhi_b8+BI` (−0.243); QQ lo +qctx −0.039; POS delta 6.8775 → 6.5616 bits with `(prevb,region)` (−0.316). Combined ≈ **−0.60 bits/variant = −1.5% of VCF1's 39.248 bits/variant ≈ −0.44 MB** on the full 28.73 MB VCF. | **Promising, small**; Wave 2 candidate (context changes in `src/vcf/codec.blood`). |
| 5 | Corpus-level dedup / shared reference objects (storage systems; content-defined chunking) | Cross-format / corpus | `chr20.fna` contig chr20 (64,444,167 bases) is byte-identical to the chr20 contig inside `demo.fasta` (238,627,688 B). CDC over both: 12,397 chunks, 235,266,715 B total, 170,822,548 B unique, **64,444,167 B dedup saved** (27.0% of demo.fasta). | **Adopt** as a corpus/archive-level feature (shared reference object or chunk dedup layer); zero codec risk. |
| 6 | Learned quality-score models (R3, Wave 2; quality-score compression review IEEE TCBB 2025) | FASTQ | R3 gm-trained model zero-shot on a 1,200-read 16S slice: **4.3147 bits/qual** vs 3.3673 on gm; FQZ5 16S quality is ~3.90 bits/qual. Zero-shot transfer fails; retraining on 16S is needed. If a 16S-trained model reaches ~3.45 bits/qual (same −8% relative gain as gm), it saves ~29 MB (~9.5%) of FQZ5's 304.8 MB. | **Highest-value FASTQ opportunity**; hand off to FASTQ-RESEARCH / Wave 2. |

---

## 1. Survey map (2024–2026)

### 1.1 Scientific data compression

| Source | Technique | Reported result | Transferability to ONT |
|---|---|---|---|
| *A Survey on Error-Bounded Lossy Compression for Scientific Datasets*, ACM Computing Surveys 2025 (DOI 10.1145/3733104) | Taxonomy of SZ-family, ZFP, SPERR, HPEZ, CliZ; prediction + quantization + entropy coding pipelines | Survey | Lossy; predictor ideas (Lorenzo, multi-component interpolation) are already weaker than ONTZ's Kalman/context models for noisy ONT current; not a lossless win. |
| *SZ3_SIMD: Accelerating Error-Bounded Lossy Compression with Architecture Independent SIMD*, IEEE BigData 2025 | Portable SIMD kernels for prediction/quantization | Speedups for SZ3 | SIMD kernel engineering is transferable (ONTZ already uses 4-lane SIMD rANS/predictor in SCM2/SCM3); no ratio change. |
| *Efficient Lossless Compression of Scientific Floating-Point Data on CPUs and GPUs*, ASPLOS 2025 (DOI 10.1145/3669940.3707280) | Lossless float compression with CPU/GPU kernels | CPU/GPU lossless throughput | Float-specific (XOR/delta/bit-plane); ONT signal is int16, so limited direct transfer; GPU-native entropy coding idea is relevant (see SigComp, L3). |
| *MeLLoC: Lossless Compression with High-order Mechanism Learning*, NeurIPS 2024 | Learn high-order mechanisms (periodic/structural) then classical encode residual | Better lossless ratio on scientific data | Mechanism learning resembles ONTZ's predictor + residual entropy split; ONT signal's mechanism is a step/dwell process already modeled by Kalman/soft-reset predictors. No new gain identified. |
| *Beyond Compression: A Comprehensive Evaluation of Lossless Floating-Point Compression*, PVLDB 18(11):4396–4409, 2025 | Evaluates lossless float codecs on ratio, DB ops, ML queries | No single method excels; some trade ratio for speed | Relevant to ONTZ table/Parquet mode: choose codec by workload (scan vs random access), not only ratio. |
| *FCBench: Cross-Domain Benchmarking of Lossless Compression for Floating-Point Data*, PVLDB 17:1418, 2024 | Cross-domain float benchmark | — | Same as above; table-mode context. |

### 1.2 Time-series and floating-point compression

| Source | Technique | Reported result | Transferability to ONT |
|---|---|---|---|
| *ALP: Adaptive Lossless floating-Point Compression*, SIGMOD 2024 (PACMMOD, DOI 10.1145/3626717) | Adaptive decimal scaling + FOR + bit-packing + exceptions | State of the art for lossless doubles in columnar engines | Not directly for int16 signal; relevant if ONTZ table mode stores float columns (e.g., VCF QQ as decimal cents — VCF1 already uses canonical cents). |
| *Elf: Erasing-based lossless compression for streaming floating-point time series*, arXiv 2306.16053 | Erase predictable low bits, XOR with previous, encode leading zeros | Better than Gorilla/Chimp on floats | Float-specific; ONT int16 signal has no mantissa redundancy; the "erase predictable bits" idea maps to ONTZ's residual symbolization/extra-bit split (already used). |
| *Camel: Efficient Compression of Floating-Point Time Series*, ACM 2024 (DOI 10.1145/3698802) | Split integer/decimal parts, encode separately | Improves ratio/efficiency | Decimal split is relevant to VCF QQ/BD (VCF1 already canonical-cents hi/lo tree). |
| *Adaptive Encoding Strategies for Lossless Floating-Point Compression*, IEEE IoT J 2025 (DOI 10.1109/JIOT.2025.3554999) | Adaptive per-block encoding selection | Better ratio on IoT series | ONTZ SCM3 already selects context granularity per block (modes 0–5); adaptive codec selection per block is a validated pattern. |
| *TerseTS: A Framework for Time Series Compression*, EDBT 2026 | Unifies >12 lossless/lossy time-series methods | Framework | Engineering reference; no new entropy model. |
| *Lossless Compression of Time Series Data: A Comparative Study*, arXiv 2510.07015 (2025) | Benchmark of lossless time-series codecs | — | Confirms Gorilla/Chimp/Elf/ALP family; ONT signal's Kalman+context rANS is well beyond these on int16 current. |
| *A New Benchmark for Time Series Model Evaluation* (OpenReview 2026) | Uses lossless compression (bits/sample) as a model-quality metric | — | Validates ONTZ's use of bits/sample as a predictive-model metric; no codec change. |
| *Neural Compression of High-Rate Time Series Using Learned Entropy Models and Temporal Priors* (2025) | Causal dilated convolutions + parametric density + entropy coding | Beats gzip/FPZIP/FLAC/L-LSTM on seismic/finance/IoT BPD | Closest time-series analogue to SigComp; ONTZ's Kalman + context rANS already achieves ~6.49 b/s on int16 current; a causal CNN/MLP residual model is the main learned alternative (R2 tried MLP: 6.4532 b/s, −0.595% vs SCM1). |
| *SEP: A General Lossless Compression Framework* (IJCAI 2025) | Reuses time-series backbone networks as probability models | Lossless compression gains | Same learned-predictor family; too slow for ONTZ's speed targets unless quantized/GPU-native. |
| *A time series long-short term codec for compression and representation*, Applied Intelligence 2025 | Trend + fluctuation decomposition | — | Decomposition is already implicit in ONTZ's level/age predictor state. |

### 1.3 Biological sequence and FASTQ compression

| Source | Technique | Reported result | Transferability to ONT |
|---|---|---|---|
| *GeneSqueeze: Lossless and reference-free compression of FASTQ/A files*, Scientific Reports 2025 (bioRxiv 2024) | Pattern-based field transforms, auto-tuning, lossless IUPAC/metadata | Up to 3× gzip; Python implementation slower than SPRING; SPRING loses non-ACGTN IUPAC and metadata after `+` | Confirms lossless metadata handling matters (ONTZ FQZ5 preserves headers/pluses); no ratio win over ONTZ. |
| *PgRC2: engineering the compression of sequencing reads*, Bioinformatics 2025 | Multi-threaded pseudogenome (shortest common superstring over high-quality reads), read mapping with mismatches, LZMA/PPMd/FSE/range-coder backends | 8–9× faster compression, 2–2.5× faster decompression than PgRC; strong short-read ratios | Pseudogenome/consensus idea is strong for high-coverage short reads; ONT 16S is diverse (20k reads → 19,991 unique in our slice) and FQZ5's SMix already gets DNA to ~0.78 b/base; not a clear win for ONT long reads. |
| *zDUR: reference-free FASTQ compressor with high compression ratio and speed*, BMC Bioinformatics 2026 (DOI 10.1186/s12859-025-06364-1) | Similarity-tree (minimizer-binned reads, sorted within bins), range coding with contextual quality frequencies, libbsc; omits contig assembly | >10× faster than SPRING on scRNA/sST with higher ratio; faster on metagenome/WGS but lower ratio; 1.5% below fqzcomp5 on sST | 2026 NGS-focused competitor; its minimizer binning is the same idea as OReO (tested in H3: big win for zstd, ~0 for FQZ5). Not a long-read competitor on our corpora. |
| *OReO: optimizing read order for practical compression*, Bioinformatics Advances 2025 (DOI 10.1093/bioadv/vbaf128) | Group overlapping reads by minimizer before generic compressors | Ratios on par with SOTA tools on ONT/HiFi; faster decompression; no special decoder | Tested in H3: DNA zstd-12 −11–12%, FQZ5 only −0.04…−0.28% (net ~0 after permutation cost). |
| *FIBRA: A Random-Accessible Compression Scheme for FASTQ Files via Fibonacci Encoding and Wavelet Tree Indexing*, IEEE BIBM 2025 | Fibonacci encoding + wavelet tree for random access | Random-access FASTQ | Relevant to ONTZ indexing/selective access (platform thread), not ratio. |
| *JARVIS3: an efficient encoder for genomic data*, Bioinformatics 2024 | Finite-context models + substitution-tolerant context models + repeat models + neural mixing; 40 presets; cache tables | Neural mixing gains 1–3% over soft-blending; competitive reference-free DNA ratios | Confirms context mixing + repeat/match models are the right family for DNA (ONTZ SMix already does this); JARVIS3 is FASTA/genome-oriented, not FASTQ quality. |
| *DNA Compression with Genomic Language Models: Tokenization, Benchmarking, and an Information-Content Map*, bioRxiv 2026 (DOI 10.64898/2026.06.10.731316) | DNAGPT2 (GPT-2-small, 86M params) with BPE vocabularies 16–8192 + arithmetic coding | Best 1.47 bpb on T2T human genome; JARVIS3 leads at 1.384 bpb; 32-token BPE beats larger vocabularies; long-context genomic LMs underperform short-context BPE GPT-2 | DNA LM compression is not yet better than specialized context-mixing on genomes; on ONT reads FQZ4 SMix is 1.6826 b/base and R3's learned seq model was 1.7711 (worse). No clear ONT win. |
| *GeneZip: Region-Aware Compression for Long Context DNA Modeling*, arXiv 2602.17739 (2026) | Region-aware token routing for DNA foundation models | 137.6× compression with +0.31 perplexity | Representation compression for ML models, not lossless storage; not applicable. |
| *DeepGeCo / Adaptive Lossless Compression for Genomics Data by Multiple (s,k)-mer Encoding and XLSTM*, AAAI 2025 / ICASSP 2025 | (s,k)-mer encoding + xLSTM learned predictor | Learned genomics compression | Learned DNA predictors remain slower/weaker than context mixing on ONT reads (R3 seq model 1.77 vs SMix 1.68 b/base). |
| *Quality Scores Compression of Genomic Sequencing Data*, IEEE TCBB 2025 (DOI 10.1109/TCBB.2025.10878259) | Review + benchmark of 12 quality-score codecs on 14 datasets | Lossless vs lossy taxonomy | Confirms quality scores dominate FASTQ size; ONTZ's R3 learned quality model (3.347 vs 3.640 bits/qual on gm) is the strongest lever (H6). |
| *LRCBench: Benchmarking Traditional and Learning-Based Reference-Free Compressors for Long-Read Sequencing Data*, arXiv 2611.23794 (2026) | 35 compressors, 16 long-read datasets, ratio/speed/memory/robustness | CoLoRd best AvgCR 1.050 / WavgCR 0.902; learning-based on 6 MinION sets: CMIX 1.299, NNCP 1.363, MSDZip 1.415, PAC 1.438, MSDLC 1.473, TRACE 1.473, DZip 1.625, DeepZip 1.652, AGDLC 1.802, lstm-compress 6.815 (as reported) | Confirms CoLoRd is the reference-free long-read baseline (ONTZ FQZ5 beats it by 1.88% on 16S and 8.51% on zymo); generic neural compressors (CMIX/NNCP) are far too slow and not better than CoLoRd on average. |
| *LRCB: A Comprehensive Benchmark Evaluation of Reference-free Lossless Compression Tools for Genomics Sequencing Long Reads Data*, IEEE DCC 2024 | 30 compressors, 31 datasets | Benchmark | Same conclusion as LRCBench. |
| *NYX: Byte-exact, format-aware compression for FASTA, FASTQ, BED and VCF files*, bioRxiv 2026 (DOI 10.64898/2026.03.16.712193) | Reversible format-specific transforms + OpenZL graphs | 1000 Genomes VCF 468.67×; within 3–5% of NAF on 9.3 GB FASTA at 57–73× speed; matches SPRING within 2.3% on FASTQ libraries without duplicates; 2.3× faster than SPRING on some | Strongest 2026 format-aware generalist; ONTZ's per-format codecs are deeper (FQZ5 beats SPRING/CoLoRd; BAMZ v2 beats CRAM by 12.7%; VCF1 beats zstd -19 by 56.8%). OpenZL graph approach is worth watching for table/Parquet and BED. |

### 1.4 Nanopore signal compression (2024–2026)

| Source | Technique | Reported result | ONTZ comparison |
|---|---|---|---|
| *A new compression strategy to reduce the size of nanopore sequencing data* (ex-zd), Genome Research 2025 (DOI 10.1101/gr.280090.124) | Delta+zigzag split into dominant one-byte stream + sparse two-byte exception stream; lossy mode zeroes 3 LSBs | Lossless: 2.23% smaller than VBZ on BLOW5, 2.35% vs native POD5 (39 GiB saved on a typical human dataset); lossy: 3 LSBs mostly noise | ONTZ SCM3 is 5.97–7.63% below VBZ on chrom/plasmid, i.e. ~4–5 points ahead of ex-zd lossless. |
| *Efficient lossless compression of nanopore sequencing signals* (PDZ), Bioinformatics Advances 2026 (DOI 10.1093/bioadv/vbag157) | Piecewise-differential zstd coder with SIMD buffer separation; adaptive zero-order arithmetic-coder variant | 0.87–2.84% better than VBZ; 1.09–2.25× faster compression, 1.01–1.52× faster decompression; 1.39–1.83× faster than ex-zd; arithmetic-coder variant 3.66% better than VBZ | ONTZ SCM3 ratio is ~2–4 points better than PDZ's best variant; SCM3 decode 149–185 MB/s 1T (SCM2 193–217 MB/s) is in the same speed class. |
| *Integer quantized multilayer perceptron neural network for lossless compression of nanopore signal* (SigComp), Bioinformatics 2026 (DOI 10.1093/bioinformatics/btag835) | One-byte delta stream + Rice exception stream; 8-layer 512-wide MLP over 64-symbol context window (8192-dim embedding input); INT8 PTQ; GPU-native Triton range coder | 6.00–7.09% smaller than VBZ, 3.86–5.34% smaller than ex-zd; BPS 6.354–6.584 on DNA R10.4.1 datasets; 17–20 MB/s; 24–30× faster than NNCP, 46–74× faster than FADE; 0.008–0.009 b/s coding overhead | ONTZ SCM3: 6.2583 b/s plasmid POD5 (−7.63% vs VBZ), 6.4885–6.5124 b/s chrom (−5.97…−6.31%), SCM1 6.4918 b/s signal_subset (−6.28%); at 149–185 MB/s 1T decode (≈8–10× faster). ONTZ is at or ahead of SigComp's reported ratios at much higher speed. H2 replicates the 64-delta MLP idea at smaller scale: 6.68–6.69 b/s (worse than SCM1/SCM3). |
| *NanoStream: Joint Lossless Compression and Task-Oriented Analytics for Raw Nanopore Signal Data*, Zenodo 2026 (DOI 10.5281/zenodo.23343244) | Lossless codec unifying compression + analytics | 2.15× and 2.27× on E. coli + Zymo reads (as reported) | Below ONTZ SCM3 (2.43–2.49× on plasmid/chrom); not a ratio threat. |
| *Uncalled4 improves nanopore DNA and RNA modification detection via fast and accurate signal alignment*, Nature Methods 2025 | Compressed/indexable BAM for signal-to-read alignment (eventalign replacement) | >20× smaller than Nanopolish/f5c eventalign; 6× smaller than eventalign gzip | Adjacent format (signal alignment), not raw signal compression; relevant to platform/indexing thread. |
| *Nanopore signal compression benchmark data in BLOW5*, Dryad (DOI 10.5061/dryad.1vhhmgr3p) | Benchmark dataset for signal codecs | — | Useful for future external validation of SCM3 vs ex-zd/PDZ/SigComp on BLOW5. |

### 1.5 Learned / neural compression and entropy coding

| Source | Technique | Reported result | Transferability to ONT |
|---|---|---|---|
| *Language Modeling Is Compression*, ICLR 2024 (Delétang et al.) | Predict with a model, arithmetic-code with its probabilities | LLMs compress text/images/audio competitively | Theoretical framing for learned compression; ONTZ's R2/R3/BAMZ v2 are the practical instantiations. |
| *A survey and benchmark evaluation for neural-network-based lossless universal compressors toward multi-source data*, Frontiers of Computer Science 2025 (Sun et al.) | Survey/benchmark of NN lossless compressors | — | Confirms NN compressors are slow; quantization + fast entropy coding is the practical path (SigComp, R2, BAMZ v2). |
| *Finite-State Autoregressive Entropy Coding for Efficient Learned Lossless Compression* (FSAR), ICLR 2024 | Lookup-table finite-state entropy coding for quantized latents | Up to 6% ratio improvement with negligible extra time | Could speed up R2/BAMZ v2 neural probability coding (replace per-symbol range coder with LUT/FSAR-style coding); not tested here. |
| *Diversify, Contextualize, and Adapt: Efficient Entropy Modeling for Neural Image Codec*, NeurIPS 2024 | Backward-adaptive entropy model | Faster/better neural codec entropy modeling | Backward adaptation is what ONTZ's adaptive range coders already do; no direct gain. |
| *HENCE: Hardware End-to-End Neural Conditional Entropy Encoder for Lossless 3D Medical Image Compression*, IEEE Access 2024 | Hardware entropy encoder for neural lossless compression | Hardware efficiency | Hardware co-design pattern (INT8 + fixed-point CDF) matches SigComp's lesson. |
| *L3: A GPU-Native Co-Designed Data Format for Learned Lossless Lightweight Compression*, SIGMOD 2026 (DOI 10.1145/3802078) | GPU-native learned lossless format | End-to-end GPU compression/decompression + random access | Confirms GPU-native range coding + INT8 is the emerging practical design (SigComp); ONTZ is CPU/NEON-first, so this is a future direction, not a near-term ratio win. |
| *Nacrith: Neural Lossless Compression via Ensemble Context Modeling and High-Precision CDF Coding*, arXiv 2602.19626 (2026) | 135M transformer + ensemble online predictors + 32-bit arithmetic coding | SOTA general-purpose neural compression | Too slow for ONTZ; ensemble of online predictors + high-precision CDF is conceptually similar to ONTZ context mixing. |
| *StateSMix: Online Lossless Compression via Mamba State Space Models and Sparse N-gram Context Mixing*, arXiv 2605.02904 (2026) | Online Mamba SSM + sparse n-gram context mixing | Online lossless compression | Online SSM predictor could be a future signal predictor (replacing Kalman); untested, likely too slow for >100 MB/s. |
| *Lossless Compression via Chained Lightweight Neural Predictors with Information Inheritance*, arXiv 2604.15472 (2026) | Chained lightweight NN predictors | Lossless compression | Lightweight chained predictors are relevant to fast neural signal/quality models; not tested. |
| *A Model-Driven Lossless Compression Algorithm Resistant to Mismatch*, arXiv 2601.17684 (2026); *Efficient Mismatch-Tolerant Coding for Model-Driven Compression*, PMLR v306 (2026) | Mismatch-robust coding for LLM/model-driven compression | Reliable encode/decode under model mismatch | Directly relevant to cross-platform determinism of learned codecs (SigComp's INT8 motivation; ONTZ R2/BAMZ v2 int8 models already deterministic). |
| *Asymmetric Encoding-Decoding Schemes for Lossless Data Compression*, arXiv 2601.10991 (2026) | Generalization of tANS | New entropy-coding scheme | Potential alternative to rANS for speed; not tested. |
| *BWT-based Archiver with Symbol Elimination*, arXiv 2612.32565 (2026) | BWT + symbol elimination instead of MTF | Lossless archiver | BWT is poor for ONT signal/quality; not applicable. |
| *L3TC: Leveraging RWKV for Learned Lossless Low-Complexity Text Compression*, arXiv 2412.16642 (2024); *AlphaZip* (2024); *ALCZip* (2024) | Small RWKV/transformer LLM compressors | Better than zstd on text | Text-specific; no ONT transfer. |
| *Point Cloud Compression with Bits-back Coding*, arXiv 2410.18115 (2024); *Compression with Bayesian Implicit Neural Representations*, NeurIPS 2024 | Bits-back / INR lossless compression | Near-optimal latent-variable coding | Bits-back requires a latent-variable model; ONTZ's deterministic predictors don't fit; not pursued. |
| *MSDZip* (2025), *SEP* (IJCAI 2025), *FADE* (ACL 2026, dual-stream feature decoupling), *PAC* (2023), *TRACE* (2022), *DZip* (2021), *NNCP* (Bellard), *CMIX* (Knoll) | General-purpose neural/context-mixing compressors | Strong ratios, very slow (LRCBench: CMIX 1.299, NNCP 1.363 avg CR on 6 MinION sets; SigComp is 24–74× faster than NNCP/FADE) | Too slow for ONTZ; their ideas (context mixing, match models, logistic mixing) are already in FQZ4/FQZ5 and SCM. |

### 1.6 Information theory, entropy coding, predictive coding

| Source | Technique | Reported result | Transferability to ONT |
|---|---|---|---|
| *Interleaved entropy coders* (arXiv 1402.3392) + rANS/tANS literature | Interleaved rANS, SIMD-vectorizable | Vectorizable entropy coding | Already used in ONTZ SCM2/SCM3 (4-lane SIMD rANS) and SFSH (3-way interleaved). |
| *Asymmetric Encoding-Decoding Schemes* (2026) | tANS generalization | New scheme | Watch; no measured ONT gain. |
| *Lossy Compression of Individual Sequences Revisited* (PMC10887498, 2024) | Finite-state encoders for individual sequences | Theory | Not directly applicable to lossless ONT. |
| *A Delta Recurrent Neural Network Over TinyML Framework for Arithmetic Coding on the Edge*, IEEE TCE 2025 | TinyML RNN + arithmetic coding | Edge compression | Relevant to low-power/edge ONT devices; not a ratio win. |
| *A New Benchmark for Time Series Model Evaluation* (2026) | Lossless compression as model evaluation | — | Validates bits/sample as the right metric. |
| *Language Modeling Is Compression* (ICLR 2024) | Predictive coding = compression | — | Frames R2/R3/BAMZ v2 learned models. |

### 1.7 Hardware-aware compression and high-performance data processing

| Source | Technique | Reported result | Transferability to ONT |
|---|---|---|---|
| SigComp (Bioinformatics 2026) | INT8 PTQ + GPU-native Triton range coder | 7.75–8.30× throughput over FP32 hybrid GPU–CPU; bit-exact across platforms | Strongest hardware-aware lesson: integer-only inference + fused entropy coding. ONTZ R2/BAMZ v2 use int8 NEON; a GPU-native path is future work. |
| *L3* (SIGMOD 2026) | GPU-native learned lossless format | GPU end-to-end | Future direction. |
| *SZ3_SIMD* (IEEE BigData 2025) | Architecture-independent SIMD | Speedups | ONTZ already SIMD-vectorized; portable SIMD kernels could help `make linux`. |
| *Efficient Lossless Compression of Scientific Floating-Point Data on CPUs and GPUs* (ASPLOS 2025) | CPU/GPU lossless kernels | Throughput | GPU kernel patterns; float-specific. |
| *Learned Image Codec on FPGA* (2024), *Multi-Stage Optimization Framework for Deploying LIC on FPGAs* (arXiv 2511.17135, 2025), *StreamLIC* (VCIP 2025), *Exploring Efficient Hardware Accelerator for LIC* (TCAD 2024), *FPGA Codec System of LIC* (JETCAS 2024) | FPGA accelerators for learned codecs | Real-time learned codec inference | Not near-term for ONTZ (CPU/NEON target), but shows learned codecs can be hardware-deployed. |
| *FastLanes File Format*, PVLDB 18:4629 (2025) | Data-parallel bit-packing, vector-at-a-time decompression, multi-column compression | Faster scans/decompression | Relevant to ONTZ table/Parquet mode and BED/VCF columnar layouts; bit-packing kernels could speed table decode. |
| *Vortex* (SpiralDB, 2025; Linux Foundation) | Extensible columnar format with hierarchical compression (Dict+ALP+FastLanes), zero-copy | Parquet ratios at 10–20× faster scans, up to 5× faster writes, 100× faster random access (as reported) | Relevant to ONTZ table mode / platform indexing; not a genomic codec. |
| *ALP* (SIGMOD 2024), *Beyond Compression* (PVLDB 2025), *Camel* (2024) | Float compression + workload-aware evaluation | See §1.2 | Table-mode context. |

### 1.8 Storage systems, columnar formats, VCF/BAM ecosystem

| Source | Technique | Reported result | Transferability to ONT |
|---|---|---|---|
| *OpenZL: Using Graphs to Compress Smaller and Faster*, ICDE 2026 (arXiv 2605.09928); OpenZL v0.3.0 "Compression Transformer" (2026) | DAG of modular codecs + self-describing wire format + universal decoder; per-input graph construction | Competitive with ratio-focused DL compressors, orders of magnitude faster; v0.3.0: 35% better than zstd -19 on 868 numeric stream families, within 1.1% of trained graphs (as reported) | Validates ONTZ's per-format codec registry + universal decoder design; NYX applies OpenZL to FASTA/FASTQ/BED/VCF. A future "codec graph" layer for ONTZ table/BED/Parquet could reuse this idea. |
| *NYX* (bioRxiv 2026) | Format-aware transforms + OpenZL | See §1.3 | 2026 format-aware generalist; ONTZ's specialized codecs are stronger on ONT FASTQ/BAM/VCF today. |
| *GSC: efficient lossless compression of VCF files with fast query* (PMC11258903, 2024) | Columnar VCF compression with query support | Lossless VCF + fast query | ONTZ VCF1 is ratio-focused (28.73 MB, 39.25 bits/variant); query/index support is platform-thread scope. |
| *Analysis-ready VCF at Biobank scale using Zarr*, GigaScience 2025 (DOI 10.1093/gigascience/giaf049) | Zarr columnar storage for VCF | Biobank-scale analysis-ready VCF | Storage/ecosystem direction; not a codec ratio win. |
| *vcf2agds* (2025) | Converts UK Biobank pVCF to aGDS | 1,473.85 TiB pVCF → 1.10 TiB (as reported) | Shows multi-sample cohort compression is a storage-system problem; ONTZ VCF1 is single-file columnar. |
| *Dynamic μ-PBWT: Dynamic Run-length Compressed PBWT for Biobank Scale Data* (2025); PBWT literature | Positional Burrows-Wheeler transform for haplotypes/genotypes | Efficient haplotype matching/compression at biobank scale | PBWT needs many samples/haplotypes; our GIAB happy VCF has 2 samples (TRUTH+QUERY), so PBWT is not applicable to the current corpus. Revisit if a multi-sample ONT cohort VCF is added. |
| *Compression of Genetic Variation Data in VCF Files* (World Scientific book chapter, 2026) | Survey of VCF/genotype compression | — | Confirms genotype-aware columnar coding is the right direction (VCF1 already does GT/QQ/BD/BK/BI/BVT/BLT specialization). |
| *Genozip 15* (2026) | Commercial lossless genomic compressor (FASTQ/BAM/CRAM/VCF) | — | Proprietary; not benchmarked here. |
| *Survey of storage systems in high performance computing* (2025); *Past, Present and Future of Computational Storage: A Survey* (arXiv 2112.09691) | HPC storage / computational storage surveys | — | Context for corpus-level dedup and shared-reference objects (H5). |
| *CRAM 3.1: advances in the CRAM file format*, Bioinformatics 2022 | Reference-based alignment compression | 7–15% smaller than CRAM 3.0; 50–70% smaller than BAM (Illumina); long-read gains more modest | Baseline: ONTZ BAMZ v2 beats CRAM v3.1 L9 by 12.67% (tumor), 10.18% (normal), 34.30% (demo). |

---

## 2. Hypotheses and prototypes (measured)

### H1 — Signal: corpus-level shared tables, online adaptation, SSE/APM, read clustering

**Hypothesis.** Per-block entropy tables cost ~15–22 KB/block; sharing one global table (or a
global prior + online adaptation, or a PAQ-style SSE/APM calibration layer, or read-clustered
tables) could recover table overhead and/or improve stream bits on 8 MiB blocks.

**Sources.** Semi-dynamic/adaptive codecs in LRCBench (2026); OpenZL pre-trained graphs (2026);
PAQ/cmix SSE/APM; JARVIS3 neural mixing (2024); PDZ adaptive zero-order coder (2026).

**Method.** `experiments/lit-signal-models/sig_models.c` and `sig_clusters.c` replicate the exact
SCM2 predictor, 1080-context/144-symbol model, per-read cfg selection (2 iterations on a 32K
prefix), 13-bit rANS cost (Q8) and extra-bit cost. Blocks are record-aligned at 4,194,304 samples
(≈ 8 MiB raw). `sig_models` compares per-block static, global static, global prior + online
adaptation (prior mass P = 0, 8192, 32768, 131072, 524288; rescale at 65536), and SSE/APM
(18 buckets × 8 bit positions × 32/64 bins, rate 1/32 and 1/64) on a bit-tree decomposition of
the 144 symbols. `sig_clusters` compares read clusterings (sq quantiles, (sq,mean) quantiles,
cfg id, stdq quantiles) and estimates cross-block table-delta cost.

**Commands.**
```sh
cd ~/ontzip/experiments/lit-signal-models
clang -O3 -march=native -o sig_models sig_models.c -lm
clang -O3 -march=native -o sig_clusters sig_clusters.c -lm
./sig_models   ~/ontzip/corpora/signal_subset.ontr 4194304
./sig_models   ~/ontzip/corpora/wave2/plasmid_subset.ontr 4194304
./sig_clusters ~/ontzip/corpora/signal_subset.ontr 4194304
./sig_clusters ~/ontzip/corpora/wave2/plasmid_subset.ontr 4194304
```

**Results — `signal_subset.ontr` (242 reads, 69,097,276 samples, 16 blocks).**

| Model | bits/sample | Stream bytes | Tables | Notes |
|---|---:|---:|---:|---|
| Per-block static | **6.47061** | 447,101,331 | 16 | best stream bits |
| Global static | 6.48343 | 447,987,334 | 1 | +886,003 B stream; saves 15 tables |
| Global + adapt P=0 | 6.49426 | 448,735,638 | 1 | pure adaptive, worse |
| Global + adapt P=8192 | 6.48608 | 448,170,458 | 1 | worse than global static |
| Global + adapt P≥32768 | 6.48485 | 448,085,492 | 1 | ≈ global static |
| APM (global static, 32 bins, r=1/32) | 6.55304 | 452,797,159 | 1 | worse |
| APM (block static, 32 bins, r=1/32) | 6.54259 | 452,075,115 | 16 | worse |
| APM2 (global, 64 bins, r=1/64) | 6.50895 | 449,750,766 | 1 | worse |
| Cluster sq_q4 | 6.48144 | 447,849,727 | 4 | worse than per-block |
| Cluster sq_q8 | 6.47974 | 447,732,362 | 8 | worse |
| Cluster sqmean_q8 | 6.47955 | 447,719,181 | 8 | worse |
| Cluster sqmean_q16 | 6.47531 | 447,426,158 | 16 | worse |
| Cluster cfg | 6.46990 | 447,052,241 | 15 | −0.00071 b/s vs per-block, 1 fewer table (negligible) |

Table-delta stats: 2,488,320 entries, 28.4% nonzero full, 38.8% nonzero delta; H(freq)=8.283
bits/nz, H(delta)=6.954 bits/nzdelta; projected full 44.6 KB/block vs delta 51.2 KB/block
(naive delta is worse; SCM2's own table coder already achieves ~15.4 KB/block measured).

Reference ONTZ numbers: SCM3 8M 56,307,718 B (16 blocks), SCM3 64M 56,092,001 B (2 blocks),
SCM1 single-block 56,071,332 B. Measured table overhead from SCM3 8M vs 64M: 215,717 B / 14 extra
blocks ≈ 15.4 KB/block. With that, per-block static total ≈ 55,887,666 + 16×15.4K = 56,134,066 B;
global static total ≈ 55,998,417 + 15.4K = 56,013,817 B → **global saves ~120 KB (−0.21%)** on
homogeneous chrom, still worse than SCM3 64M (56,092,001 B) and SCM1 (56,071,332 B).

**Results — `plasmid_subset.ontr` (52 reads, 146,102,106 samples, 20 blocks).**

| Model | bits/sample | Stream bytes | Tables | Notes |
|---|---:|---:|---:|---|
| Per-block static | **6.29534** | 919,763,015 | 20 | best by a wide margin |
| Global static | 6.39292 | 934,019,099 | 1 | +14,256,084 B stream; saves 19 tables (~0.42 MB) → net +13.8 MB worse |
| Global + adapt P=0 | 6.37257 | 931,046,310 | 1 | better than global static, still +10.6 MB worse than per-block |
| Global + adapt P=8192 | 6.36857 | 930,462,194 | 1 | worse than per-block |
| Global + adapt P≥32768 | 6.36769 | 930,332,272 | 1 | worse than per-block |
| APM (global static) | 6.41819 | 937,710,513 | 1 | worse |
| APM (block static) | 6.35924 | 929,097,782 | 20 | worse than per-block static |
| APM2 (global, 64 bins) | 6.36774 | 930,340,705 | 1 | worse |
| Cluster sq_q4 | 6.37390 | 931,239,546 | 4 | worse |
| Cluster sq_q8 | 6.35364 | 928,279,890 | 8 | worse |
| Cluster sqmean_q8 | 6.34480 | 926,989,294 | 8 | worse |
| Cluster sqmean_q16 | 6.31714 | 922,947,736 | 16 | worse than per-block |
| Cluster cfg | 6.32592 | 924,229,571 | 12 | worse |

Table-delta stats: 21.5% nonzero full, 39.6% nonzero delta; H(freq)=8.484, H(delta)=7.815;
projected full 34.6 KB/block vs delta 58.8 KB/block (delta worse).

Reference ONTZ numbers: SCM3 ONTR 8M 511,419,166 B (86 blocks, tables 1,895,175 B = 22.0 KB/block);
SCM1 8M 512,171,048 B; SCM2 8M 511,935,331 B; SCM2 64M 514,184,105 B (8M beats 64M by 2.25 MB
on plasmid because per-block tables adapt to heterogeneous reads).

**Verdict.** Per-block static tables (current SCM2/SCM3 design) are near-optimal. Corpus-level
shared tables help only homogeneous runs (chrom: ~−0.2% at 8 MiB blocks) and hurt heterogeneous
runs (plasmid: +1.5%). Online adaptation, SSE/APM, read clustering and naive table-delta coding
all fail to beat per-block static. **Rejected for general integration**; an optional shared-table
mode for homogeneous single-run signal is low priority (and still worse than 64 MiB blocks).

---

### H2 — Signal: SigComp-style 64-delta-window MLP

**Hypothesis.** SigComp (Bioinformatics 2026) reports 6.00–7.09% better than VBZ using an INT8
MLP over a 64-symbol window of one-byte zigzag deltas. Does the same raw-delta context model beat
ONTZ SCM1/SCM3 or R2's Kalman-residual MLP on `signal_subset`?

**Source.** Xie et al., *Integer quantized multilayer perceptron neural network for lossless
compression of nanopore signal*, Bioinformatics 42(12):btag835, 2026 (DOI 10.1093/bioinformatics/btag835).

**Method.** `experiments/lit-sigcomp-mlp/prep.py` builds the one-byte zigzag delta stream per read
(98.19% of deltas < 256; 1.806% exceptions; Rice k=6 exception cost 0.15235 b/sample) and 64-symbol
context windows. `train_mlx.py` trains an embedding MLP (256×E embedding → flatten 64·E → hidden
ReLU layers → 256 logits) with MLX on the M4 Pro GPU, AdamW lr 1e-3, wd 0.01, batch 4096.
`eval_model.py` evaluates on a random 2M-window subset of val/test.

**Commands.**
```sh
cd ~/ontzip/experiments/lit-sigcomp-mlp
~/.local/ontzip-venv/bin/python prep.py /tmp/lit_sigcomp
~/.local/ontzip-venv/bin/python train_mlx.py /tmp/lit_sigcomp 64 512 3 3 0
~/.local/ontzip-venv/bin/python eval_model.py /tmp/lit_sigcomp /tmp/lit_sigcomp/model_best.npz 64 512 3
```

**Results.**

| Model | Train reads | Val reads | Params | Val CE (b/sym) | + Rice6 exceptions (b/sample) | Test (b/sample) |
|---|---|---|---:|---:|---:|---:|
| E=64, H=512, 3 layers, 3 epochs | 0–100 (10M windows) | 100–140 (6.34M) | 2,770,688 | 6.5263 | **6.6787** | 6.6927 (reads 140–242) |
| E=64, H=512, 4 layers, 2 epochs | 0–180 (12M windows) | 180–242 (34.1M) | 3,033,344 | 6.5562 | **6.7086** | — |

Reference on the same corpus: order-0 one-byte stream H0 = 6.5370 b/sym; full zigzag H0 = 6.6966
b/s; SCM1 6.4918 b/s; SCM3 64M 6.4942 b/s; SCM3 8M 6.5192 b/s; SEDG 8M 6.5152 b/s; R2 neural
(52 features on Kalman residuals) 6.4532 b/s; VBZ 6.9271 b/s; FLAC -8 6.8610 b/s.

**Verdict.** The raw-delta 64-symbol MLP gains only ~0.01 b/sym over order-0 on held-out reads
and is worse than SCM1/SCM3/R2. SigComp's reported ratios (BPS 6.354–6.584, −6.00…−7.09% vs VBZ)
are matched or beaten by ONTZ SCM3 (6.2583 plasmid POD5, −7.63% vs VBZ; 6.4885–6.5124 chrom,
−5.97…−6.31%) at 149–185 MB/s 1T decode. Caveat: SigComp trained an 8-layer 512-wide MLP on 3.2B
samples for ~8 h on GPU; our replication is smaller (2–3M params, 10–12M windows) and is a lower
bound on what the raw-delta MLP family can do. **Rejected** as an ONTZ direction; Kalman-residual
context modeling is the stronger inductive bias for ONT current.

---

### H3 — FASTQ: OReO-style minimizer read reordering

**Hypothesis.** Reordering overlapping reads by canonical minimizer (OReO 2025; zDUR 2026;
SPRING/HARC) improves compression; does it help FQZ5's SMix context-mixing codec after paying
the permutation cost?

**Sources.** Girard et al., *OReO: optimizing read order for practical compression*,
Bioinformatics Advances 2025 (DOI 10.1093/bioadv/vbaf128); Ershov et al., *zDUR*, BMC
Bioinformatics 2026 (DOI 10.1186/s12859-025-06364-1).

**Method.** `experiments/lit-fastq-reorder/reorder_test.py`: 16 MiB FASTQ slices of
`bact_16s_barcode05.fastq` (7,526 reads, 8,231,189 bases) and `zymo_gut_200k.fastq.gz` (4,704
reads, 7,490,793 bases). Sort reads by canonical minimizer (k=15, w=10) or first 24 bases; measure
DNA-only zstd-12 size and full-file FQZ5 (`./build/ontzip enc --codec fastq-cons --block-size 64M
--threads 1`) size; permutation cost estimated as n·log2(n)/8 bytes.

**Results.**

| Corpus (16 MiB slice) | DNA zstd-12 orig | DNA first24 | DNA minimizer | Perm est | FQZ5 orig | FQZ5 first24 | FQZ5 minimizer | FQZ5 net (minim − perm) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 16S | 1,453,150 | 1,381,415 (−71,735) | **1,288,468 (−164,682, −11.3%)** | 12,114 | 5,150,476 | 5,146,038 (−4,438) | 5,135,930 (−14,546, −0.28%) | **−2,432 B (−0.05%)** |
| Zymo | 576,023 | 566,812 (−9,211) | **505,656 (−70,367, −12.2%)** | 7,173 | 4,046,102 | 4,052,845 (+6,743) | 4,044,484 (−1,618, −0.04%) | **+5,555 B (worse)** |

**Verdict.** Minimizer reordering is a large win for generic compressors (DNA −11–12% with
zstd-12) but FQZ5's SMix match model + context mixing already captures the redundancy; after
permutation cost the net is ~0 on 16S and negative on zymo. Consistent with FQZ5's earlier
first-24 sort test (−38 KB vs 56 KB permutation cost on a 64 MiB slice). **Rejected** for FQZ5
integration; useful for generic-compressor pipelines and as a benchmark insight.

---

### H4 — VCF: richer contexts for QQ and POS delta

**Hypothesis.** VCF1's adaptive range coder uses `qctx = (GT, BD, BK)` for QQ hi and
`min(prev_bucket, 7)` for POS delta. Richer contexts (previous QQ hi bucket, BI; previous-two
POS buckets, Regions) could reduce bits/variant.

**Source.** VCF1 design (`src/vcf/codec.blood`); VCF compression literature (GSC 2024; Zarr VCF
2025; *Compression of Genetic Variation Data in VCF Files* 2026).

**Method.** `experiments/lit-vcf-context/vcf_context.py`: stream the first 500,000 records of
`corpora/wave2/giab_hg001_happy.vcf.gz` (no decompressed file written), split 250k train / 250k
test, evaluate held-out cross-entropy with add-α smoothing/backoff (QQ hi: α=8 with qctx backoff;
POS: bucket α=4, extra bits α=2).

**Results (held-out bits/variant).**

| Field / context | Held-out bits | Δ vs VCF1 |
|---|---:|---:|
| QQ hi, VCF1 `qctx(GT,BD,BK)` | 5.3982 | — |
| QQ hi, `qctx+BI` | 5.3110 | −0.0872 |
| QQ hi, `qctx+prevhi_b8` | 5.2054 | −0.1928 |
| QQ hi, `qctx+prevhi_b8+BI` | **5.1549** | **−0.2433** |
| QQ hi, `qctx+prevhi_b8+BI+prevlo_b4` | 5.4037 | +0.0055 (context dilution) |
| QQ hi, `qctx+prevhi_b8+BI+prevlo_exact` | 5.6156 | +0.2174 (overfit) |
| QQ lo (6 bits), VCF1 `(hi&7,bitpos)` | 5.9944 | — |
| QQ lo, `+qctx` | 5.9550 | −0.0394 |
| POS delta, VCF1 `min(prevb,7)` bucket + extra | 6.8775 | — |
| POS delta, `(prevb,prev2b)` | 6.6495 | −0.2280 |
| POS delta, `(prevb,region)` | **6.5616** | **−0.3159** |

In-sample entropy (first 500k, no held-out split) suggested larger gains (e.g., QQ hi with
`qctx+prevhi_b8+BI+prevlo` = 4.2481 bits; POS delta `H(delta|prev exact)` = 6.18 bits), but
held-out evaluation shows those are overfitting; only the smoothed held-out numbers are credible.

**Projected impact.** QQ −0.28 bits/variant + POS −0.32 bits/variant ≈ **−0.60 bits/variant =
−1.5% of VCF1's 39.248 bits/variant ≈ −0.44 MB** on the full 28.73 MB VCF (28.73 → ~28.29 MB).
**Promising, small**; Wave 2 candidate (context changes in `src/vcf/codec.blood`, no format change).

---

### H5 — Cross-format/corpus-level dedup: chr20.fna vs demo.fasta

**Hypothesis.** ONTZ compresses each file independently; multi-file ONT projects share reference
sequences (and sometimes reads). A corpus-level dedup/shared-reference layer can remove exact
duplicates.

**Source.** Storage-system dedup / content-defined chunking (FastCDC/Gear); HPC storage surveys
(2025); shared-reference design in CRAM/BAM `--ref`.

**Method.** `experiments/lit-crossformat-dedup/dedup_check.py`: compare contigs of
`corpora/wave2/chr20.fna` and `corpora/wave2/demo.fasta`; run Gear-hash content-defined chunking
(avg 8 KiB, min 2 KiB) over both and count unique/shared bytes.

**Results.**
- `chr20.fna` contig `chr20` (64,444,167 bases) is **byte-identical** to the `chr20` contig in
  `demo.fasta` (chr6 170,805,979 + chr20 64,444,167 + chrM 16,569 bases; file 238,627,688 B).
- CDC over both: 12,397 chunks, 235,266,715 B total, 170,822,548 B unique, **64,444,167 B dedup
  saved** (27.0% of `demo.fasta`'s file size; 27.4% of the two files' sequence bytes).

**Verdict.** **Adopt** as a corpus/archive-level feature: a shared reference object (or chunk
dedup layer) across ONTZ archives saves 64.4 MB on this pair alone; also enables sharing the same
reference between BAM `--ref`, VCF, and FASTA archives. Zero codec risk.

---

### H6 — FASTQ quality: zero-shot transfer of the R3 learned model to 16S

**Hypothesis.** R3's learned quality model (trained on `gm24631_271`, 3.347 bits/qual vs FQZ4
3.640) might transfer zero-shot to 16S amplicon quality (FQZ5 ~3.90 bits/qual), where quality is
~251 MB of the 304.8 MB output.

**Source.** R3 (`experiments/r3-learned/`); quality-score compression review (IEEE TCBB 2025).

**Method.** Build `experiments/r3-learned/src/r3codec.c` with clang; run `r3codec enc` on a
1,200-record 16S slice (2,677,448 B raw, 1,313,524 bases) and a 40-record gm slice (3,343,845 B
raw, 1,668,772 bases) with the gm-trained model `model_q_seq3_h320c.bin`.

**Results.**

| Slice | Raw B | Bases | hdr | seq | qual | bits/qual |
|---|---:|---:|---:|---:|---:|---:|
| 16S (1,200 reads) | 2,677,448 | 1,313,524 | 47,977 | 179,893 | 708,425 | **4.3147** |
| gm (40 reads) | 3,343,845 | 1,668,772 | 1,046 | 358,417 | 702,410 | 3.3673 |

FQZ5 16S quality is ~3.90 bits/qual (251 MB / 512.6M bases); zero-shot gm model is ~0.4 bits/qual
worse. **Verdict.** Learned quality models are corpus/chemistry-specific; zero-shot transfer
fails. Retraining on 16S (or a mixture of ONT chemistries) is the highest-value FASTQ experiment:
if a 16S-trained model reaches ~3.45 bits/qual (same −8% relative gain as gm), it saves ~29 MB
(~9.5%) of FQZ5's 304.8 MB. Hand off to FASTQ-RESEARCH / Wave 2.

---

## 3. Negative / rejected results ledger

| ID | Experiment | Result | Why rejected |
|---|---|---|---|
| N1 | Signal global shared table (8 MiB blocks) | signal_subset: +886 KB stream, saves 15 tables (~231 KB) → net −120 KB (−0.21%); plasmid_subset: +14.26 MB stream, saves ~0.42 MB tables → net +13.8 MB | Only helps homogeneous chrom slightly; hurts heterogeneous plasmid badly. |
| N2 | Signal global prior + online adaptation | signal_subset 6.48485–6.49426 vs global static 6.48343; plasmid 6.36769–6.37257 vs per-block 6.29534 | Adaptation adds noise; static empirical tables are better. |
| N3 | Signal SSE/APM on static tables | signal_subset 6.50895–6.55304 vs 6.48343; plasmid 6.35924–6.41819 vs 6.29534 | Static per-block tables are already calibrated; APM adds quantization/adaptation noise. |
| N4 | Signal read-clustered tables | signal_subset cfg cluster 6.46990 (15 tables) ≈ per-block 6.47061 (16); plasmid all clusters 6.31714–6.37390 vs per-block 6.29534 | Per-block tables already capture local read statistics; clustering loses information. |
| N5 | Signal cross-block table delta | nonzero delta 38.8%/39.6% vs full 28.4%/21.5%; projected delta 51.2/58.8 KB/block vs full 44.6/34.6 KB/block | Naive delta is larger than the full table; SCM2's table coder is already efficient. |
| N6 | SigComp-style 64-delta MLP | val 6.6787 b/sample (run 1, test 6.6927) and 6.7086 (run 2) vs SCM1 6.4918, SCM3 6.4942, R2 6.4532 | Raw-delta context gains ~0.01 b/sym over order-0; Kalman-residual modeling is stronger. |
| N7 | OReO minimizer reordering for FQZ5 | 16S −0.28% (−14.5 KB) vs perm ~12.1 KB → net −2.4 KB; zymo −0.04% vs perm ~7.2 KB → net +5.6 KB | SMix match model + context mixing already captures the redundancy; permutation cost dominates. |
| N8 | VCF QQ with previous low bits (prevlo) | held-out 5.30–5.62 bits vs 5.1549 without prevlo | Context dilution/overfitting; only prevhi_b8+BI helps. |
| N9 | VCF PBWT on GIAB happy VCF | Not implemented | Corpus has only 2 samples (TRUTH+QUERY); PBWT needs many haplotypes/samples. |
| N10 | R3 quality model zero-shot on 16S | 4.3147 bits/qual vs FQZ5 ~3.90 | Corpus/chemistry mismatch; retraining required. |
| N11 | Bits-back / latent-variable coding | Not implemented | ONTZ predictors are deterministic; bits-back needs a latent-variable model and adds complexity with no demonstrated ONT gain. |
| N12 | DNA LM / learned sequence model for ONT reads | Literature: DNAGPT2 1.47 bpb on T2T vs JARVIS3 1.384; R3 seq model 1.7711 vs FQZ4 SMix 1.6826 b/base | Learned DNA LMs do not beat context mixing on ONT reads at practical scale. |

---

## 4. Recommendations and handoff (Wave 2 candidates)

1. **P0 — 16S/zymo neural quality model (FASTQ).** Retrain R3's 87-feature MLP on 16S (and/or a
   mixture of gm+16S+zymo) and measure bits/qual vs FQZ5's ~3.90 (16S) and ~3.45 (zymo). Potential
   ~20–29 MB on 16S alone; quality is 82% of FQZ5's 16S output. Zero-shot fails (H6).
2. **P1 — VCF context enrichment.** Add `prevhi_b8 + BI` to QQ hi context and `(prevb, region)`
   to POS delta context in `src/vcf/codec.blood`; projected −0.44 MB (−1.5%) on GIAB happy VCF.
   Held-out evaluation in H4; verify with full round-trip and conformance.
3. **P2 — Corpus-level dedup / shared reference objects.** Implement a shared-reference/chunk
   dedup layer for multi-file archives (H5: 64.4 MB saved on `demo.fasta` + `chr20.fna`); also
   allows BAM `--ref`, VCF, and FASTA archives to share one reference object.
4. **P3 — Optional shared-table mode for homogeneous signal runs.** Only if a single-run signal
   archive needs 8 MiB blocks and cannot use 64 MiB blocks; expected ~−0.2% on chrom-like data,
   harmful on plasmid-like data (H1). Low priority.
5. **P4 — External 2026 competitor validation.** Where runnable, benchmark ONTZ against SigComp
   (needs NVIDIA GPU; not runnable here), PDZ (C++ POD5 fork), ex-zd (BLOW5), NYX/OpenZL (build
   from source), zDUR (NGS-focused). Reported numbers already put ONTZ SCM3 ahead of SigComp/PDZ/
   ex-zd ratios; a direct run would strengthen the benchmark table.
6. **P5 — Watch list (no immediate action).** OpenZL graph/Compression Transformer for table/BED/
   Parquet; FSAR lookup-table entropy coding for R2/BAMZ v2 speed; mismatch-robust coding for
   cross-platform learned codecs; GPU-native INT8 range coding (SigComp/L3); PBWT for multi-sample
   VCF cohorts if such a corpus is added.

---

## 5. Open questions

- Can a full-scale SigComp replication (8-layer 512-wide MLP, 3.2B training samples, INT8 GPU
  range coder) beat SCM3 on plasmid/chrom? Our smaller raw-delta MLP did not; SigComp's reported
  ratios are already below SCM3's, so the expected upside is small.
- Can a learned quality model trained on 16S/zymo reach ~3.4–3.5 bits/qual, and can it be
  quantized to run at >10 MB/s (R3 runs ~0.4 MB/s on gm)? A distilled/lookup-table or smaller
  MLP may be needed for practical integration.
- Does a DNA language model with a larger pretrained corpus (e.g., DNAGPT2-style, 86M params)
  beat FQZ4 SMix's 1.6826 b/base on ONT reads? Literature says 1.47 bpb on T2T genomes vs
  JARVIS3 1.384; ONT reads are noisier and lower-coverage, so likely not without a big model.
- Can PBWT/genotype-aware coding beat VCF1 on multi-sample ONT cohort VCFs (not testable on the
  2-sample GIAB happy VCF)?
- Can OpenZL/NYX-style format-aware graphs beat ONTZ's specialized table/BED codecs? Not tested
  (OpenZL not built here).

---

## 6. Sources (2024–2026)

Nanopore signal:
- Xie S. et al. *Integer quantized multilayer perceptron neural network for lossless compression
  of nanopore signal.* Bioinformatics 42(12):btag835, 2026. DOI 10.1093/bioinformatics/btag835.
  https://pmc.ncbi.nlm.nih.gov/articles/PMC13817126/ ; code https://github.com/BioinfoSZU/SigComp
- Castelli R. et al. *Efficient lossless compression of nanopore sequencing signals* (PDZ).
  Bioinformatics Advances 6(1):vbag157, 2026. DOI 10.1093/bioadv/vbag157.
  https://pmc.ncbi.nlm.nih.gov/articles/PMC13271238/
- Jayasooriya K. et al. *A new compression strategy to reduce the size of nanopore sequencing
  data* (ex-zd). Genome Research 35(7):1574–1582, 2025. DOI 10.1101/gr.280090.124.
  https://pmc.ncbi.nlm.nih.gov/articles/PMC12212073/
- *NanoStream: Joint Lossless Compression and Task-Oriented Analytics for Raw Nanopore Signal
  Data.* Zenodo 2026. DOI 10.5281/zenodo.23343244.
- Kovaka S. et al. *Uncalled4 improves nanopore DNA and RNA modification detection via fast and
  accurate signal alignment.* Nature Methods 2025. DOI 10.1038/s41592-025-02631-4.
- *Nanopore signal compression benchmark data in BLOW5.* Dryad. DOI 10.5061/dryad.1vhhmgr3p.

FASTQ / genomics:
- Nazari F. et al. *Lossless and reference-free compression of FASTQ/A files using GeneSqueeze.*
  Scientific Reports 2025. DOI 10.1038/s41598-024-79258-6.
- Kowalski T.M. et al. *PgRC2: engineering the compression of sequencing reads.* Bioinformatics
  2025. https://pmc.ncbi.nlm.nih.gov/articles/PMC11908645/
- Ershov A. et al. *zDUR: reference-free FASTQ compressor with high compression ratio and speed.*
  BMC Bioinformatics 27:46, 2026. DOI 10.1186/s12859-025-06364-1.
- Girard M. et al. *OReO: optimizing read order for practical compression.* Bioinformatics
  Advances 5(1):vbaf128, 2025. DOI 10.1093/bioadv/vbaf128.
- *FIBRA: A Random-Accessible Compression Scheme for FASTQ Files via Fibonacci Encoding and
  Wavelet Tree Indexing.* IEEE BIBM 2025. DOI 10.1109/BIBM66473.2025.11356366.
- Sousa A. et al. *JARVIS3: an efficient encoder for genomic data.* Bioinformatics
  40(12):btae725, 2024. DOI 10.1093/bioinformatics/btae725.
- *DNA Compression with Genomic Language Models: Tokenization, Benchmarking, and an
  Information-Content Map.* bioRxiv 2026. DOI 10.64898/2026.06.10.731316.
- *GeneZip: Region-Aware Compression for Long Context DNA Modeling.* arXiv 2602.17739, 2026.
- Sun H. et al. *DeepGeCo / Adaptive Lossless Compression for Genomics Data by Multiple (s,k)-mer
  Encoding and XLSTM.* AAAI 2025 / ICASSP 2025. DOI 10.1109/ICASSP49660.2025.10887721.
- Liu Y. et al. *Quality Scores Compression of Genomic Sequencing Data.* IEEE/ACM TCBB 2025.
  DOI 10.1109/TCBB.2025.10878259.
- Ma H. et al. *Benchmarking Traditional and Learning-Based Reference-Free Compressors for
  Long-Read Sequencing Data* (LRCBench). arXiv 2611.23794, 2026.
- Sun H. et al. *LRCB: A Comprehensive Benchmark Evaluation of Reference-free Lossless
  Compression Tools for Genomics Sequencing Long Reads Data.* IEEE DCC 2024.
  DOI 10.1109/DCC58796.2024.00101.
- Patsakis M. et al. *Byte-exact, format-aware compression for FASTA, FASTQ, BED and VCF files*
  (NYX). bioRxiv 2026. DOI 10.64898/2026.03.16.712193.

VCF / BAM / storage:
- *GSC: efficient lossless compression of VCF files with fast query.* PMC11258903, 2024.
- *Analysis-ready VCF at Biobank scale using Zarr.* GigaScience 2025. DOI 10.1093/gigascience/giaf049.
- *vcf2agds* (UK Biobank pVCF). PMC11838927, 2025.
- *Dynamic μ-PBWT: Dynamic Run-length Compressed PBWT for Biobank Scale Data.* PMC11838588, 2025.
- *Compression of Genetic Variation Data in VCF Files.* World Scientific book chapter, 2026.
  DOI 10.1142/9789819833696_0007.
- Bonfield J.K. *CRAM 3.1: advances in the CRAM file format.* Bioinformatics 38(6):1497, 2022.
- *Survey of storage systems in high performance computing.* 2025.
  DOI 10.1007/s42514-025-00268-5.
- Lukken C. et al. *Past, Present and Future of Computational Storage: A Survey.* arXiv 2112.09691.

Learned / neural / entropy coding:
- Delétang G. et al. *Language Modeling Is Compression.* ICLR 2024.
- Sun H. et al. *A survey and benchmark evaluation for neural-network-based lossless universal
  compressors toward multi-source data.* Frontiers of Computer Science 2025.
  DOI 10.1007/s11704-024-40300-5.
- Zhang Y. et al. *Finite-State Autoregressive Entropy Coding for Efficient Learned Lossless
  Compression.* ICLR 2024.
- *Diversify, Contextualize, and Adapt: Efficient Entropy Modeling for Neural Image Codec.*
  NeurIPS 2024.
- *HENCE: Hardware End-to-End Neural Conditional Entropy Encoder for Lossless 3D Medical Image
  Compression.* IEEE Access 2024. DOI 10.1109/ACCESS.2024.3514215.
- *L3: A GPU-Native Co-Designed Data Format for Learned Lossless Lightweight Compression.*
  SIGMOD 2026. DOI 10.1145/3802078.
- *Nacrith: Neural Lossless Compression via Ensemble Context Modeling and High-Precision CDF
  Coding.* arXiv 2602.19626, 2026.
- *StateSMix: Online Lossless Compression via Mamba State Space Models and Sparse N-gram Context
  Mixing.* arXiv 2605.02904, 2026.
- *Lossless Compression via Chained Lightweight Neural Predictors with Information Inheritance.*
  arXiv 2604.15472, 2026.
- *A Model-Driven Lossless Compression Algorithm Resistant to Mismatch.* arXiv 2601.17684, 2026.
- *Efficient Mismatch-Tolerant Coding for Model-Driven Compression.* PMLR v306, 2026.
- *Asymmetric Encoding-Decoding Schemes for Lossless Data Compression.* arXiv 2601.10991, 2026.
- *BWT-based Archiver with Symbol Elimination.* arXiv 2612.32565, 2026.
- *OmniZip: Learning a Unified and Lightweight Lossless Compressor for Multi-Modal Data.* CVPR 2026.
- *Efficient Learned Data Compression via Dual-Stream Feature Decoupling* (FADE). ACL 2026.
- *L3TC: Leveraging RWKV for Learned Lossless Low-Complexity Text Compression.* arXiv 2412.16642, 2024.
- *AlphaZip: Neural Network-Enhanced Lossless Text Compression.* arXiv 2409.15046, 2024.
- *ALCZip: Fully Exploitation of Large models in Lossless Text Compression.* IEEE EIECC 2024.
- *Point Cloud Compression with Bits-back Coding.* arXiv 2410.18115, 2024.
- *Compression with Bayesian Implicit Neural Representations.* NeurIPS 2024.
- *Learned Compression for Compressed Learning.* arXiv 2412.09405, 2024.
- *MSDZip: Universal Lossless Compression for Multi-source Data.* OpenReview 2025.
- *SEP: A General Lossless Compression Framework.* IJCAI 2025.
- *Neural Compression of High-Rate Time Series Using Learned Entropy Models and Temporal Priors.*
  2025. DOI 10.71465/ajdsa3462.
- *A time series long-short term codec for compression and representation.* Applied Intelligence
  2025. DOI 10.1007/s10489-025-06842-2.
- *A Delta Recurrent Neural Network Over TinyML Framework for Arithmetic Coding on the Edge.*
  IEEE TCE 2025. DOI 10.1109/TCE.2025.3582301.
- *Lossy Compression of Individual Sequences Revisited.* PMC10887498, 2024.

Scientific / time-series / columnar / hardware:
- *A Survey on Error-Bounded Lossy Compression for Scientific Datasets.* ACM Computing Surveys
  2025. DOI 10.1145/3733104.
- *SZ3_SIMD: Accelerating Error-Bounded Lossy Compression with Architecture Independent SIMD.*
  IEEE BigData 2025. DOI 10.1109/BigData66926.2025.11401598.
- *Efficient Lossless Compression of Scientific Floating-Point Data on CPUs and GPUs.* ASPLOS
  2025. DOI 10.1145/3669940.3707280.
- Luo X. et al. *MeLLoC: Lossless Compression with High-order Mechanism Learning.* NeurIPS 2024.
- Kuffo L. et al. *ALP: Adaptive Lossless floating-Point Compression.* SIGMOD 2024.
  DOI 10.1145/3626717.
- *Elf: Erasing-based lossless compression method for streaming floating-point time series.*
  arXiv 2306.16053.
- *Camel: Efficient Compression of Floating-Point Time Series.* ACM 2024. DOI 10.1145/3698802.
- *Adaptive Encoding Strategies for Lossless Floating-Point Compression.* IEEE IoT J 2025.
  DOI 10.1109/JIOT.2025.3554999.
- *TerseTS: A Framework for Time Series Compression.* EDBT 2026.
- *Lossless Compression of Time Series Data: A Comparative Study.* arXiv 2510.07015, 2025.
- *A New Benchmark for Time Series Model Evaluation.* OpenReview 2026.
- Hishida K. et al. *Beyond Compression: A Comprehensive Evaluation of Lossless Floating-Point
  Compression.* PVLDB 18(11):4396–4409, 2025.
- *FCBench: Cross-Domain Benchmarking of Lossless Compression for Floating-Point Data.* PVLDB
  17:1418, 2024.
- Afroozeh A. et al. *The FastLanes File Format.* PVLDB 18:4629, 2025.
- *Vortex: a Linux Foundation Project* / *Life in the fastlanes.* SpiralDB blog, 2025.
- Collet Y. et al. *OpenZL: Using Graphs to Compress Smaller and Faster.* ICDE 2026.
  arXiv 2605.09928. https://github.com/facebook/openzl
- *Learned Image Codec on FPGA: Algorithm, Architecture and System Design.* ACM 2024.
  DOI 10.1145/3658617.3698489.
- *A Multi-Stage Optimization Framework for Deploying Learned Image Compression on FPGAs.*
  arXiv 2511.17135, 2025.
- *StreamLIC: A Lightweight Learned Image Compression Model for Stream Processing On FPGA.*
  IEEE VCIP 2025. DOI 10.1109/VCIP67698.2025.11396907.
- *Exploring Efficient Hardware Accelerator for Learning-Based Image Compression.* IEEE TCAD
  2024. DOI 10.1109/TCAD.2024.3515856.
- *FPGA Codec System of Learned Image Compression With Algorithm-Architecture Co-Optimization.*
  IEEE JETCAS 2024. DOI 10.1109/JETCAS.2024.3386328.
