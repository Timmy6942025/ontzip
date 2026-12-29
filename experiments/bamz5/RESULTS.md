# Wave 6B — BAMZ v5 (BAM ratio frontier)

Status: complete (all measurements and gates from final runs below).

## Target and baseline

- Baseline on `main` 718cb91 (`bam2 --ref`, 32 MiB blocks, 4T): `demo_tumor.bam` **93,540,363 B**
  (3.3334 bits/base; container sha256 `73a2eb8a…`), normal `demo_normal.bam` **42,465,081 B**,
  demo `demo.bam` **31,230,633 B**.
- Target: tumor **<= 92,604,959 B** (-1.0% vs baseline), normal/demo no regression,
  byte-identical round-trip for all three corpora, BAMZ v4 archives still decode, decode speed
  within 1.5x of BAMZ v4 (4T quiet tumor decode >= ~0.72 MB/s; baseline 354.32 s / 1.078 MB/s,
  encode 138.34 s).
- Decoded raw BAM SHA-256 expectations: tumor
  `a125889076873e9a212d0188724067cdbbc0581a9ea3b191a9a7712e0445981c`, normal
  `656f95f8b735be02e3cde957315a507e4e01a3d51252fdadece0f1e3d87d8a62`, demo
  `cdb6ed56e3f7e98b164c572d06103036eb871c8daadd26eef07bd553fc2c81d1`.

## Codec changes in BAMZ v5 (payload version 5, B4 container unchanged)

1. **Global AUX LZMA method 2.** `sf_lzma_alone_compress_ex` (dict 16 MiB, lc=3 lp=0 pb=2,
   fb=273, btMode=1, numHashBytes=4, mc=0) is tried for global AUX streams; method 2 is emitted
   when smaller than zstd-19/raw. Exact tumor AUX totals: MM 902,745; MD 175,216; ML 2,871,409;
   REST 629,735; STRUCT 36,996 = **4,616,101 B** vs baseline 4,797,844 B (**-181,743 B**).
2. **v5 columnar META** (10 length-prefixed varint columns: ref_id delta, pos, mapq, flag, l_seq,
   n_cig, nref, npos, tlen, name_idx). Exact tumor META **102,920 B** vs 129,440 B (-26,520 B).
3. **v5 bit-packed NAMES** (kind bitstream, 122 bits per UUID when fixed v4/variant-2 bits are
   present, literal strings otherwise). Exact tumor NAMES **212,739 B** vs 232,239 B (-19,500 B).
4. **v5 CIGAR** (op-first, op2 context, adaptive top-4 mantissa bits, and per-record skip of the
   last query-consuming op length for records with `l_seq > 0`; records with `l_seq == 0` encode
   all op lengths because secondary/supplementary records in the corpora carry CIGAR without SEQ).
   The earlier global `qsum == l_seq` gate disabled skipping for the whole block because 701
   tumor / 43 normal / 1,910 demo records have `l_seq == 0`; fixing the rule recovers the expected
   saving (see final section breakdown).
5. **v5 SEQ contexts** (match context includes `prev_mm/prev2_mm/prev_indel/refbase/mm8/dist_b`;
   mismatch and literal trees condition on ref 3-mer context). Exact tumor range-coded SEQ
   **2,818,991 B** vs 2,920,555 B (-101,564 B); clip stream handled by item 6.
6. **Reference-aligned soft-clip method 2** (only when `--ref` is supplied and a reference map is
   present). The encoder builds one shared k=13 count-sort k-mer index over the reference
   (`CLIP_K=13`, 2^26 buckets, shifted-boundary cursor layout avoids a third 256 MiB array;
   peak RSS reported below), finds candidate diagonals by voting, aligns with banded edit
   distance (`CLIP_BAND=24`), Kadane-selects high-identity segments (identity >= 0.70, min
   segment 16 bp during recursion, segments >= 64 bp emitted), and range-codes M/I/D events,
   match/mismatch flags, mismatch bases and inserted/literal bases with reference contexts.
   Segment metadata and the packed literal nibble stream are zstd-19 streams. The decoder
   reconstructs the exact packed soft-clip nibble buffer from the payload before the normal SEQ
   loop consumes it; no reference index is needed on decode. Method 1 (zstd packed nibbles)
   remains for no-ref mode and as fallback when method 2 is larger.
   - Tumor aligner totals after fixing the traceback column-buffer cap (the prototype buffer was
     `n + 2*BAND + 16`, which truncated the first 222 seq columns on long strand-1 alignments and
     shifted stored segment offsets; fixed to `2*n + 2*BAND + 32` with growth):
     runs 25,669; clip bases 5,567,880; aligned 3,249,303 (58.4%); matches 3,135,709; mismatches
     89,015; insertions 24,579; deletions 47,099; segments 18,444; runs with >=1 aligned segment
     2,135; literal bases 2,318,577.
   - Simulator (`clip_codec_sim.c`, exact range-coder mirror, verified matches/mm/ins/del equal to
     aligner totals at minlen 16: 3,224,724 M columns, 89,015 mm, 24,579 ins, 47,099 del) sweep on
     tumor: minlen 16 total 780,147 B; 24 743,547; 32 740,012; 48 737,787; **64 736,779 B**
     (lit_z 579,480 + meta_z 22,989 + range 134,310; 2,867 segments, 2,655,433 literal bases);
     80 737,842; 96 738,158. Current baseline clip stream is 1,204,939 B; global simulator saving
     at minlen 64 is ~468 KB. Actual per-block container result is in the final table.
   - Normal aligner totals: runs 13,798 / clip bases 2,681,083 / aligned 1,547,343 (57.7%),
     matches 1,487,986, mm 49,079, ins 10,278, del 20,375, segments 10,408, runs with >=1
     aligned segment 1,123, literal bases 1,133,740.
7. **Model v5 (640x2 MLP, 111 v2fix features, 1,134,384 B BAMQ embedded as
   `src/ffi/bamz2_model_v5.h`; v4 model kept in `src/ffi/bamz2_model.h` for legacy decode).**
   50k-step training run (`train_v4.py --hidden 640,640 --steps 50000 --seed 0`, feats
   `feats_t,feats_n,feats_d`) reached test_bits **3.1002** float / **3.10091** quantized vs
   baseline v4 640x2 20k test_bits 3.1084 (-0.0082 bits/q). The v5 decoder selects the embedded
   v4 model when a block payload has version 4, including the batched SME decode path.
8. **Legacy v4 decode**: payload version 4 accepted by block/global/container decode; v4
   columnar META/NAMES/CIGAR/SEQ paths preserved; legacy fixture `tests/fixtures/legacy/bamz4.ontz`
   moved to `legacy: true / decode_only: true / expected_compat: legacy` in the manifest and
   still decodes byte-exact at 1T and 4T.

## Rejected / negative QUAL model experiments

- 1024x2 hidden width, 30k steps: test_bits 3.1118 vs 640x2 baseline 3.1084 (worse by 0.0034
  bits/q; reject).
- 640x2 + 8 interaction features (`q1_base,q1_hpl,q1_match,q1_relb,base_hpl,q1_rmean16,
  rmean_prev,rstd_prev`), 20k: 3.1205 vs baseline 20k 3.1143 (worse by 0.0062; reject).
- 640x2 + 8 non-causal read-stat features (`rmean,rstd_all,rfrac_low,rfrac_high,rfrac_90,
  rmed,rmean_first,rmean_last`), 10k: 3.1378 vs baseline 10k 3.1331 (worse; run killed, reject).
- 50k training was kept: gain ~0.0082 bits/q (quantized) and no model-format change.

## Final measurements (32 MiB blocks, 4T; experimental C driver from `src/ffi/bamz2.c`)

Host load was high during these runs (other crew jobs, load average ~40–60), so wall times are
pessimistic and load-dependent; container bytes and decoded SHAs are load-independent.

| Corpus | Raw BAM | Bases | BAMZ v5 | v4 baseline | Delta | bits/base | Decoded SHA-256 |
|---|---:|---:|---:|---:|---:|---:|---|
| `demo_tumor.bam` (chr20.fna) | 382,070,490 | 224,492,945 | **92,389,944** (12 blocks) | 93,540,363 | **-1,150,419 (-1.230%)** | 3.2924 | `a1258890…` ✓ |
| `demo_normal.bam` (chr20.fna) | 163,501,549 | 97,084,611 | **41,968,121** (5 blocks) | 42,465,081 | **-496,960 (-1.170%)** | 3.4583 | `656f95f8…` ✓ |
| `demo.bam` (demo.fasta) | 128,498,002 | 71,426,197 | **30,354,204** (4 blocks) | 31,230,633 | **-876,429 (-2.806%)** | 3.3998 | `cdb6ed56…` ✓ |

Target `demo_tumor.bam` <= 92,604,959 B met by **215,015 B**. Tumor section breakdown
(v5 vs v4): META 102,920 (-26,520); NAMES 212,739 (-19,500); CIGAR 1,862,997 (-18,608); QUAL
83,212,472 (-345,678); SEQ 2,362,899 (-557,656); AUX_MM 902,745 (-82,149); AUX_MD 175,216
(-6,670); AUX_ML 2,871,409 (-17,109); AUX_REST 629,735 (-72,810); AUX_STRUCT 36,996 (-3,005);
AUX total 4,616,101 (-181,743); MISC 12,138; section sum 92,382,266 vs 93,531,971.

Per-block clip method 2 totals (emitted segments >= 64 bp): tumor clip bases 5,567,880;
segments 2,867; aligned seq 2,912,447; literal 2,655,433; lit_z 587,050; meta_z 24,050;
clip range 137,411; main SEQ range 1,613,896. Normal: clip bases 2,681,083; segments 1,622;
aligned 1,292,037; literal 1,389,046; lit_z 305,044; meta_z 13,236; clip range 62,537; main
range 681,902. Demo: clip bases 10,782,690; segments 5,469; aligned 9,487,975; literal
1,294,715; lit_z 230,771; meta_z 40,104; clip range 253,617; main range 436,105.

Timings/RSS: tumor encode 404.73 s wall / 688.46 s user / 1,556,250,624 B RSS (4.046 T
instructions) under concurrent load; normal encode 178.19 s / 284.24 s / 987,824,128 B;
demo encode 178.08 s / 265.18 s / 2,039,234,560 B; normal decode 892.39 s / 1,969.87 s /
385,908,736 B (4.642 T instructions); tumor decode 1,253.42 s / 2,304.92 s / 528,547,840 B
(6.366 T instructions, 7.953 T cycles); demo decode 1,031.62 s / 1,672.77 s / 617,414,656 B
(3.520 T instructions, 5.809 T cycles); decoded SHAs match all corpora and sample
`59f4e001…`; legacy v4 fixture `bamz4.ontz` decodes byte-exact. Quiet v4 baseline tumor:
encode 138.34 s / 508.12 s user / 1.018 GB RSS; decode 354.32 s / 1,385.99 s user / 6.330 T
instructions.

### Controlled v4 vs v5 benchmark (4 MB slices, same host state)

4 MB raw-BAM slices with original headers: tumor 4,204,070 B / 322 records; normal 4,424,017 B
/ 187 records; demo 4,462,485 B / 1,511 records; one block C=1, 32 MiB block, 4T requested.
v4 driver compiled from `718cb91`, v5 from final source; interleaved v4/v5 on same host state;
low-load rerun (load 17–23, ~100% CPU). Both decode outputs match slice input SHA-256:
tumor `ab49bc6d…`, normal `e47d51ab…`, demo `cfa590db…`.

| Corpus | Op | v4 real/user s | v5 real/user s | v4 ins / v5 ins | v4 RSS / v5 RSS B | v5/v4 real,user,ins,cycles,RSS |
|---|---|---|---:|---:|---:|---|
| tumor | enc | 3.41 / 3.39 | 4.73 / 4.64 | 31.316 B / 36.615 B | 150,126,592 / 676,167,680 | 1.39x, 1.37x, 1.169x, 1.425x, 4.50x |
| tumor | dec | 19.16 / 18.93 | 22.23 / 21.51 | 101.551 B / 101.721 B | 148,471,808 / 148,832,256 | 1.16x, 1.14x, 1.0017x, 1.109x, 1.002x |
| normal | enc | 5.32 / 5.20 | 6.18 / 6.09 | 43.484 B / 48.179 B | 152,961,024 / 675,741,696 | 1.16x, 1.17x, 1.108x, 1.274x, 4.42x |
| normal | dec | 29.99 / 29.19 | 27.40 / 27.27 | 143.445 B / 143.547 B | 145,440,768 / 145,506,304 | 0.914x, 0.934x, 1.0007x, 0.952x, 1.0005x |
| demo | enc | 1.83 / 1.74 | 5.58 / 5.38 | 18.906 B / 38.540 B | 509,542,400 / 1,715,339,264 | 3.05x, 3.09x, 2.039x, 3.332x, 3.37x |
| demo | dec | 5.97 / 5.93 | 5.99 / 5.94 | 36.755 B / 36.862 B | 499,482,624 / 500,613,120 | 1.003x, 1.002x, 1.0023x, 1.003x, 1.0004x |

Container sizes on slices: tumor 979,520 -> 968,196 (-1.156%); normal 1,119,161 -> 1,104,976
(-1.267%); demo 932,494 -> 892,752 (-4.262%). Index build overhead (one-record slice):
chr20 1.08 s real / 1.03 s user / 661,618,688 B RSS / 5.718 B instructions / 4.202 B cycles;
demo.fasta 4.62 s / 4.46 s / 1,695,334,400 B / 20.848 B / 14.132 B. Excluding index build,
v5 encode vs v4: tumor 3.65 vs 3.41 s (1.07x real, 0.987x instructions, 1.029x cycles),
normal 5.10 vs 5.32 s (0.96x real, 0.976x instructions, 1.008x cycles), demo 0.96 vs 1.83 s
(0.52x real, 0.936x instructions, 1.071x cycles). Decode instructions +0.07% to +0.23%,
matching full-tumor +0.57% (6.366 T vs 6.330 T); decode wall/user 0.91–1.16x same-state.
A prior rerun at load ~135–145 gave identical decode instruction ratios (+0.16% to +0.29%)
with 1.2–1.8x higher wall/user/cycles, showing load/core placement affects cycles/wall but
not instruction counts.

### Concurrent workload

4 MB tumor slice decode (4T) alongside root CLI `enc --codec signal-sf --model
src/signal/sf/models/model_ss_128.sfm --sf-lr 0.003 --block-size 8M --threads 4` on
`signal_subset.ontr` (138,208,120 B -> 55,671,315 B, 18 blocks), both started together, host
load ~34, ~100% CPU. Isolated signal-sf 14.24 s / 49.90 s user / 308,379,648 B RSS / 864.29 B
instructions. Isolated BAMZ slice decode: v4 19.16 s / 18.93 s user / 148,471,808 B; v5
22.23 s / 21.51 s user / 148,832,256 B.

| Run | BAMZ wall (raw MB/s) | signal-sf wall | Makespan | Combined MB/s | BAMZ RSS | signal-sf RSS |
|---|---:|---:|---:|---:|---:|---:|
| v4 concurrent | 19.55 s (0.215) | 15.35 s | 19.55 s | 7.28 | 149,929,984 B | 309,084,160 B |
| v5 concurrent | 19.44 s (0.216) | 15.51 s | 19.44 s | 7.33 | 150,274,048 B | 308,232,192 B |

Combined input 142,412,190 B. v5 vs v4 concurrent BAMZ: wall 0.994x, user 1.000x,
instructions 1.0023x, cycles 0.996x, RSS 1.002x; signal-sf wall 1.010x (noise), instructions
0.997x; whole-platform makespan 19.44 vs 19.55 s (-0.6%), combined throughput +0.6%, total
RSS 458,506,240 vs 459,014,144 B (-0.11%). Both concurrent outputs match `ab49bc6d…`.

Gates: `blood check` ok; `blood lint` 0 findings; `blood test --timeout 120` 268/268 passed
(after updating the legacy registry compat assertion for BAMZ v5 current / v6 unsupported);
`selftest` 34/34; `blood build -o build/ontzip` 11,382,147 B sha256
`8aea0691767344f23e8409b5a56709d613d75065e2d05e8ef182d2cc42922cfa`; `make linux` ok
(`build/ontzip-linux` 11,465,488 B sha256
`3e4672f4b1740b924e9afd08f17de4396421bf7c7a0708087330cdbd495e6b73`); legacy conformance
48/48 including `bamz4.ontz` decode-only byte-exact at 1T/4T; root CLI v5 sample round-trip
SHA `59f4e001…` matches.
