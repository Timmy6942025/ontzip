# Wave 8B SME batch-16 SMOPA SF v3 decode experiment — negative result

Date: 2026-12-30/31. Base `origin/main` `428fc7e` (prototype), rebased onto `origin/main`
`8090544` for landing (the upstream `src/ffi/sf_codec.c` diff in `428fc7e..8090544` is the
x86-64 scalar softmax path only and does not change the arm64 NEON path).

**Hypothesis / mechanism.** S13's proto microbenchmark showed the arm64 SME `SMOPA` 16x16x4
int8->int32 kernel computing the SF v3 MLP for 16 independent samples in parallel:
`mlp_logits` 4,822.5 ns/sample single vs 846.7 ns/sample amortized at B=16 (5.70x, best
5.81x) on `model_plasmid_v3.sfm` (nf=128, h1=h2=h3=384, nsym=144, nin=160, hlast_pad=384;
adapter `ad_lr_w=1e-6`, `ad_group_mode=1`), and 342.5 ns vs 150.0 ns (2.28x) on
`model_ss_128.sfm` (nf=104, h1=h2=128, h3=0, nsym=144, nin=136, hlast_pad=128). The
hypothesis was that 16-lane batching of whole SF reads would turn that MLP gain into a
>=1.5x end-to-end SF v3 decode speedup with byte-identical output and no non-SME regression.

**Prototype.** `experiments/sme-sf/` is a standalone copy of the SF C sources (`sf_codec.c`,
`sf_api_impl.c` with the old whole-container paths, `pod5_reader.c`, etc.) plus:
- `sf_sme.h`: runtime `sysctlbyname("hw.optional.arm.FEAT_SME")` detection (cached; `SF_NO_SME=1`
  disables packing and batching), `SF_SME_THRESH` (default 4,000,000 samples),
  `SF_SME_MIN_READS` (default 4); repacked `W1p/W2p/W3p/Wop` weights in `Model` when all
  layer dims are multiples of 16; `sme_relu_stream`, `sme_h3_stream`,
  `sme_out_single_stream`, `sme_out_dual_stream` kernels with 4-tile/2-tile ZA interleaving.
  Epilogues use `svrintn_f32_x` before `svcvt_s32_f32_x` (the latter alone truncates toward
  zero); bit-exactness vs NEON `lrintf`/`vcvtnq` verified including ties.
- `DecLane`/`batch_worker`/`sf_decode_tasks_batch_mt`: 16 lanes per worker thread, greedy LPT
  assignment of short reads across `16 * threads` lanes, long reads decoded by NEON after the
  batch phase; `lane_init` calls `sf_tables_init`; per-lane `AdaptState` fullW adapter.
- `main.c` (`sfx`): `enc-ontr`, `dec-ontr`, `enc-pod5`, `dec-pod5`, `selftest`, `test-sme`.
  `dec-pod5` batch path parses all P5SG blocks and verifies raw CRC32C/XXH64 before output;
  `SF_TIMING=1` prints pass3 (signal decode) and pass4 (write) times.

Build/run:
```sh
sh experiments/sme-sf/build.sh
./experiments/sme-sf/sfx test-sme src/signal/sf/models/model_plasmid_v3.sfm 50
./experiments/sme-sf/sfx test-sme src/signal/sf/models/model_ss_128.sfm 50
SF_NO_SME=1 SF_TIMING=1 /usr/bin/time -l ./experiments/sme-sf/sfx dec-pod5 plasmid_v3.ontz - 8 | shasum -a 256
SF_SME_THRESH=4000000 SF_TIMING=1 /usr/bin/time -l ./experiments/sme-sf/sfx dec-pod5 plasmid_v3.ontz - 8 | shasum -a 256
SF_NO_SME=1 /usr/bin/time -l ./experiments/sme-sf/sfx dec-ontr ss_128.ontz - 4 | shasum -a 256
SF_SME_THRESH=4000000 /usr/bin/time -l ./experiments/sme-sf/sfx dec-ontr ss_128.ontz - 4 | shasum -a 256
```

**Microbenchmark / bit-exactness.**
- `test-sme`: `bad_logits=0 bad_hlast=0` for both `model_plasmid_v3` and `model_ss_128`
  over 50 iterations x 16 lanes.
- Byte-exact SME vs NEON decoded output: tiny 8-read x 20,000-sample ONTR with plasmid v3
  adapter (`SME=OK`); 10-read ONTR slice (18.6M samples, 1T/8T forced SME batch,
  `P10_SME_OK`); tiny POD5 `tiny_vbz.pod5` encoded with plasmid v3 adapter decoded SME ==
  original SHA-256 `51fed1a07e6999d9b88dca01810ef1e25ba91e2cec0a565c6694cfef28aba1f3`.
- Baseline SF_PROFILE 10-read plasmid v3 slice (load 1.4-2.5): ~4.5-4.6 us/sample total;
  logits ~3.8-3.9 us (85%), adfwd 0.25-0.3, rank 0.02, softmax/prefix 0.085, feat 0.03,
  tree 0.03, bias/adapt_update 0.15-0.25, eb/state 0.045; avg adapter nnz ~13-26 (~20).
  Adapter fullW state per read = 6 * 384 * 144 * 4 = 1.33 MB; 16 lanes/thread = 21 MB
  (exceeds the 16 MB P-core L2); 128 lanes = 170 MB of adapter state.

**Full plasmid v3 decode (8T, 498,773,529 B container, decoded SHA-256
`342d303bcd05ecb794398d12e3645e1386cddf1a7d2a2610a72da28c542af533` both).**
Host load: NEON start 14.99/15.56/15.96 -> end 24.04/19.44/18.19; SME start
11.83/16.42/17.28 -> end 15.59/59.05/58.46 (another agent load spike during the SME run;
wall times are not directly comparable, user CPU / instructions / cycles are).

| Metric | NEON (`SF_NO_SME=1`) | SME hybrid (`SF_SME_THRESH=4000000`) | Ratio |
|---|---:|---:|---:|
| wall real | 854.20 s | 1238.59 s | 0.69x |
| user CPU | 4577.52 s | 3883.53 s | 1.18x |
| sys | 46.94 s | 64.89 s | — |
| instructions retired | 47.819e12 | 35.922e12 | 1.33x |
| cycles elapsed | 14.635e12 | 12.833e12 | 1.14x |
| max RSS / peak footprint | 2,043,101,184 / 2,226,849,952 B | 1,703,985,152 / 2,352,056,672 B | — |
| pass3 decode / pass4 write | 849.84 / 4.17 s | 1235.28 / 3.09 s | — |
| batch used | 0 | 1 (161 short / 47 long reads) | — |

The 86 P5SG blocks hold 208 reads (total signal samples 652.93M; P5MD total 654.13M) with
min 607,282 / median 1,709,293 / p90 7,510,791 / max 25,891,039 samples. At threshold
4,000,000: 161 short reads (249.8M samples, 38.3%) go to 128 SME lanes; LPT gives max lane
3.78M vs average 1.95M samples (52% lane utilization); 47 long reads (403.2M samples, 61.7%)
stay on NEON. Using the measured 4M short-phase cycles (~15.2k cycles/sample vs baseline
22.37k) a threshold model peaks at ~5M with only ~1.16x total cycles (4M 1.14x, 8M 1.10x);
all-SME (threshold >= 25.9M) puts the 25.89M-sample read in one lane, where one lane advances
one sample per 16-lane iteration (~24 us) -> ~620 s single-lane wall alone, worse than the
527 s rebased baseline. No threshold reaches 1.5x.

**signal_subset ONTR ss_128 decode (4T, 55,669,815 B container, decoded SHA-256
`b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d` both; 242 reads,
69,097,518 samples, max read 1,733,992 samples; 3 blocks of 64 MiB).**

| Metric | NEON (`SF_NO_SME=1`) | SME (`SF_SME_THRESH=4000000`) | Ratio |
|---|---:|---:|---:|
| wall real | 15.89 s | 16.50 s | 0.96x |
| user CPU | 54.06 s | 55.68 s | 0.97x |
| instructions retired | 840.746e9 | 422.482e9 | 1.99x fewer |
| cycles elapsed | 172.016e9 | 178.613e9 | 0.96x |
| max RSS | 218,546,176 B | 227,606,528 B | — |

The experiment's ONTR path batches per SF01 block (3 sequential blocks, ~80 reads each on
64 lanes); the largest read (1.73M samples) dominates each block's lockstep wall. Even with
perfect cross-block batching, the MLP microbench gain (342.5 -> 150.0 ns) saves only
~0.19 us/sample out of ~0.78 us/sample CPU -> ideal Amdahl ceiling ~1.33x < 1.5x.

**Why rejected.** (1) 16-lane SMOPA needs 16 independent reads per thread; plasmid v3 has
only 208 reads with a long tail (max 25.9M samples), so lane utilization is ~52% at the
best threshold and long reads cannot be split (sequential decode state). (2) Per-lane
fullW adapter state is 1.33 MB (128 lanes = 170 MB) with sparse row traffic per sample;
the batch phase is memory/lockstep bound and only ~1.47x fewer cycles per short sample than
NEON even at 52% utilization, while 62% of samples stay on NEON at threshold 4M. (3) Non-MLP
post work is sequential per lane, so Amdahl limits ss_128 to ~1.33x and plasmid short reads
to far below 1.5x. (4) Streaming integration would also require holding many decoded reads
to fill 16 lanes, conflicting with the ordered streaming RSS bound. Root `src/ffi/sf_codec.c`
was left unchanged (NEON path), so there is no non-SME regression; SME code remains only in
this experiment directory.
