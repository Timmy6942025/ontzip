# Track R3: learned FASTQ quality/sequence model — beat FQZ4/SPRING by a large margin

## Outcome

Built a working learned (quantized neural) quality model for ONT FASTQ and shipped a
complete C prototype + Blood experiment package in `experiments/r3-learned/` (working
tree, no commits). On `corpora/gm24631_271.fastq.gz` (3,886 reads, 123,012,560 bases,
246,637,171 raw bytes) the codec round-trips byte-exact (SHA-256
`417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74`) and beats FQZ4
(`experiments/fq-cm/fq_cm`, 81,940,062 B) by **5.02%** with the final fine-tuned
h320c model: **77,826,106 B** (16,953 B below the exact 5% threshold 77,843,059 B,
and below the 78 MB target).

### Final measured result (corpus `corpora/gm24631_271.fastq.gz`)

| Section | FQZ4 | r3-learned (final) | Delta |
|---|---:|---:|---:|
| header | 95,263 B | 95,263 B | 0 |
| sequence | 25,872,482 B (1.6826 bits/base) | 25,872,482 B (1.6826 bits/base) | 0 |
| quality | 55,972,279 B (3.6401 bits/qual) | 51,465,767 B (3.3470 bits/qual) | -4,506,512 B (-8.05%) |
| model | 0 | 392,560 B (xz -9e of 467,440 B) | |
| container | 8 B | 34 B | |
| **total** | **81,940,062 B** | **77,826,106 B** | **-4,113,956 B (-5.021%)** |

- Final model: `m_seq3_h320c` — embedding MLP over 87 causal features, hidden 320,
  2 layers, 30,000 steps + 10,000 + 10,000 fine-tune steps (AdamW wd=0.01, cosine
  lr 1e-3->5e-5, then 1e-4->1e-5, then 5e-5->1e-5), quantized int8 (per-table
  embedding scales folded into W0, per-row weight scales, activation scales from
  calibration max). Held-out (read_id % 5 == 0, 500k positions): 3.3443 bits/qual
  float32, 3.3452 quantized. Model file 467,440 B raw, 392,560 B xz -9e.
- Quality coder: 89-symbol softmax -> exp table -> 65536-total frequency range coder
  (QTOT=65536; 4096-total cost 0.015 bits/qual = 0.23 MB).
- Sequence: FQZ4 SMix ported to C, bit-exact 25,872,482 B. Header: FQZ4 header coder
  ported to C, bit-exact 95,263 B.
- C feature implementation verified against Python on the first 200 reads
  (7,513,040 positions, 87/87 features, 0 mismatches).
- Speed (single-threaded, h320c model): encode 619.04 s (597.76 s user) for 246.6 MB
  raw = 0.40 MB/s; decode 651.39 s = 0.38 MB/s; peak RSS 693,731,328 B encode /
  496,795,648 B decode. (The h256 model is ~25% faster: encode 494 s, decode 479 s.)
- Blood package gates: `blood check` ok, `blood lint` 0 findings, `blood test` 1/1
  passed, `blood build` ok, selftest round-trips `sample.fastq` (3 reads, 328,485 B
  raw -> 498,967 B archive).

### Measured full-corpus runs

1. **m_seq3_big (hidden 256, 2 layers, 20k steps), QTOT=4096, raw model**:
   hdr 95,263; seq 25,872,482; qual 51,935,518; model 399,280; total **78,302,577 B**
   (bits/qual 3.3776, bits/base 5.0923); encode 494.42 s, peak RSS 502 MB; decode
   479.40 s, peak RSS 513 MB; SHA-256 match. vs FQZ4: -4.44%.
2. **m_seq3_h320 (hidden 320, 2 layers, 30k steps), QTOT=65536, xz model**:
   hdr 95,263; seq 25,872,482; qual 51,494,203; model 392,304; total **77,854,286 B**
   (bits/qual 3.3489, bits/base 5.0632); encode 660.42 s, peak RSS 371 MB; decode
   695.38 s, peak RSS 497 MB; SHA-256 match. vs FQZ4: -4.986% (11,227 B above the
   exact 5% threshold).
3. **m_seq3_h320c (hidden 320, 2 layers, 30k + 10k + 10k steps), QTOT=65536, xz model**:
   hdr 95,263; seq 25,872,482; qual 51,465,767; model 392,560; total **77,826,106 B**
   (bits/qual 3.3470, bits/base 5.0613); encode 619.04 s, peak RSS 693,731,328 B;
   decode 651.39 s, peak RSS 496,795,648 B; SHA-256 matches corpus. vs FQZ4: **-5.021%**.

### What worked

- **Learned quality model**: embedding MLP over 87 causal features. Feature groups:
  quality history q1..q12, deltas d1..d3, window means m2..m256, std s8/s32, running
  mean rm, min/max 8/16/32, volatility vol8/vol16, q=88 burst stats c88_16/c88_64/d88,
  trends tr1..tr3, sequence context base/sp1/sn1/sp2/sn2 + sp3..sn7/sn3..sn7,
  homopolymer hp/hpn/hpl/hpnl/hp_prev/hp_prev2, hashed k-mers k3/k5/k7/k9, GC
  gc4/gc8/gc16, position/end/relative/length buckets, qrun, channel chb/chb2, f64,
  ema8/32/128, rstd, adaptive k-mer means k5a/k7a/k5g/k7g.
- **Sequence context features were the biggest late win**: adding sp3..sn7, hp_prev,
  hp_prev2, gc4, gc8 (FEATS_SEQ3) improved held-out bits/qual by 0.0408 at hidden-128
  and by 0.0766 at hidden-256 (1.18 MB on the corpus). sp8..sn12 added only 0.001.
- **QTOT=65536** frequency total saved 0.0148 bits/qual (0.23 MB) vs 4096; the C coder
  is within 198 B (0.0012 bits/qual) of the quantized model's ideal on the small file.
- **xz -9e model compression** in the container (liblzma) saved 75 KB (467,440 ->
  392,560 B) with no accuracy loss.
- **Fine-tuning** h320 for 10k + 10k steps at low lr gained 0.0016 bits/qual (24 KB)
  with no model size change.

### Rejected / negative results (all measured, see `experiments/r3-learned/results.md`)

- Learned sequence model seq1 (last-16 bases + k4..k12 hashed + match features, hidden
  128, 6000 steps): 1.7711 bits/base (27.23 MB) held-out vs FQZ4 SMix 1.6826 bits/base
  (25.87 MB) — rejected for standalone use.
- Hybrid SMix + seq1 logistic mixing (5% subset): SMix 1.6369, NN 1.7504, mix 1.6686
  bits/base — worse than SMix alone.
- Hybrid FQZ4 qmix + neural quality logistic mixing (5% subset, per-bit tree mixer):
  qmix 3.6774, neural ~3.4387, mix 3.4378 bits/qual — gain 0.0009 bits/qual.
- Two-pass block-mean oracle (fm16+fm64+fm256): oracle gain 0.077 bits/qual (1.19 MB)
  but encoding block means costs more than the gain — rejected.
- Stride-8 coarse/fine oracle: 3.3572 overall (fine 3.336, coarse 3.502) — coarse pass
  cost negates gain.
- Read-level oracle stats (m_r): 3.4865 vs 3.4890 — rejected.
- Extra quality-history features (m_ext2): 3.4850 vs 3.4890 — rejected.
- Online bias adaptation (~0.002 bits/qual), adaptive count-model mixing (~0.001) —
  rejected.
- Ensemble big+ext: 3.4547 vs 3.4467 — worse.
- TCN over quality history: timed out at 121 s under load, not pursued.
- h384 (384/2/30000): 3.3426 quantized but model grew to 543,792 B (xz 461,844 B,
  +69.5 KB) while quality gained 63 KB — net -6.5 KB vs h320, rejected.
- Feature ablation (m_ext_big): k9 +0.024, k5 +0.025, k7 +0.017, k3 +0.017, gc16
  +0.014, hpl +0.012, k5g +0.007, hpnl +0.006, rstd +0.005, k7g +0.004.

### Files

- `experiments/r3-learned/` — Blood package (`package.blood`, `src/main.blood`),
  C codec (`src/r3codec.c`, `rc.h`, `hdr.h`, `smix.h`, `model.h`, `featstate.h`),
  final model (`model_q_seq3_h320c.bin`, `.xz`), training pipeline (`train.py`,
  `train_mlx.py`, `quantize.py`, `features.py`, `add_feats.py`, `fix_feats.py`,
  `gen_seq3_feats.py`, `mkfeats.c`, `mkfeats2.c`, `mkseqfeats.c`), `tools/`,
  `sample.fastq`, `README.md`, `results.md`.
- Handoff copy: `docs/reports/`
  (same files, 1.3 MB).
- Scratch work (training features, npz models, logs): `~/.ontzip-work/r3/`.

### Commands

```sh
# build + run C codec
cd ~/.ontzip-work/r3
clang -O3 -march=native -I/opt/homebrew/include -o codec/r3codec codec/r3codec.c \
  -L/opt/homebrew/lib -llzma -lm
gzip -dc ~/ontzip/corpora/gm24631_271.fastq.gz | \
  ./codec/r3codec enc - model_q_seq3_h320c.bin /tmp/full.r3q
./codec/r3codec dec /tmp/full.r3q - | shasum -a 256

# Blood package gates
cd ~/ontzip/experiments/r3-learned
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
blood check && blood lint && blood build -o /tmp/r3_learned && /tmp/r3_learned
```

## PR

No PR opened (brief says no commits unless asked; working tree only). Changes are
untracked files under `experiments/r3-learned/`; no root files touched.

## Needs

Nothing blocking. Optional next steps for the maintainer:
- The exact 5% threshold is cleared by 16,953 B. If more margin is wanted, the cheapest
  remaining levers are a range-coded header (~6-7 KB estimated from the varint
  breakdown: UUID 62,176 B is incompressible, read/ch/time/len varints total
  33,036 B) and/or a longer fine-tune (diminishing: +0.0005 bits/qual per 10k steps).
- The learned sequence model is still 0.09 bits/base behind SMix; a stronger
  sequence model (transformer/GRU + match model) is the main unexplored lever for
  another ~1-2 MB, but it is a larger research effort.

## Cost

- Wall time: ~5.5 hours (training runs ~15 min total GPU time on MLX/Metal; the rest
  was feature engineering, C codec work, and full-corpus encode/decode runs ~20 min
  each under heavy sibling load).
- Disk: experiment package 1.3 MB; scratch in `~/.ontzip-work/r3/` (feature .npy files
  outside the repo); workspace `du -sh ~/ontzip` = 3.4 GB (cap 4.8 GB).
- No cloud resources, no paid APIs.

## Lesson

- **Sequence context ±3..±7 bases is the dominant quality signal** for this corpus:
  adding it to the 73-feature model gave 0.077 bits/qual (1.18 MB) at hidden 256 —
  more than doubling the model width or adding quality-history features.
- **The range coder's frequency total matters**: 4096-total quantization cost 0.015
  bits/qual (0.23 MB); 65536-total is within 0.0012 bits/qual of ideal.
- **Model size is part of the objective**: h384 gained 63 KB of quality but cost
  69.5 KB of compressed model — a net loss. Always count the model bytes.
- **Mixing with FQZ4's qmix or SMix does not pay** once the neural model has the same
  context: qmix hybrid gained 0.0009 bits/qual; SMix+NN sequence mixing was worse
  than SMix alone.
- **Cross-read state bugs are subtle**: d88 used raw byte offsets instead of base
  offsets across read boundaries; caught by the 200-read feature parity test.
