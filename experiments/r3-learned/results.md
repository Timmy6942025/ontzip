# r3-learned results ledger

All numbers measured on this machine (macOS arm64, 12 cores, 24 GB RAM, MLX 0.33.0
Metal GPU for training, clang -O3 -march=native for the C codec). Held-out split is
`read_id % 5 == 0` (20% of reads); held-out bits/qual are on 500,000 random held-out
positions unless noted. Corpus: `corpora/gm24631_271.fastq.gz` (3,886 reads,
123,012,560 bases, 246,637,171 raw bytes, 89 quality symbols, SHA-256 of decompressed
FASTQ `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74`).

## FQZ4 baseline (experiments/fq-cm/fq_cm, exact breakdown)

| Section | Bytes | Bits/unit |
|---|---:|---:|
| header | 95,263 | |
| sequence | 25,872,482 | 1.6826 bits/base |
| quality | 55,972,279 | 3.6401 bits/qual |
| payload | 81,940,054 | |
| container | 8 | |
| **total** | **81,940,062** | |

## Quality model progression (held-out)

| Model | Features | Hidden / layers / steps | Held-out bits/qual | Ideal MB | Notes |
|---|---|---|---:|---:|---|
| m_ext | FEATS_EXT (73) | 128 / 1 / 6000 | 3.4890 | 53.65 | first full model |
| m_ext_big | FEATS_EXT (73) | 256 / 2 / 12000 | 3.4467 | 53.00 | |
| m_ext_big2 | FEATS_EXT (73) | 256 / 2 / 20000, wd=0.01, cosine 1e-3->5e-5 | 3.4360 | 52.83 | quantized 3.4347 |
| m_seq2 | FEATS_SEQ2 (81: +sp3..sn5, hp_prev, gc8) | 128 / 1 / 6000 | 3.4616 | 53.23 | |
| m_seq3 | FEATS_SEQ3 (87: +sp6/sn6/sp7/sn7, hp_prev2, gc4) | 128 / 1 / 6000 | 3.4482 | 53.02 | |
| m_seq4 | FEATS_SEQ4 (97: +sp8..sn12) | 128 / 1 / 6000 | 3.4472 | 53.01 | rejected: +0.001 only |
| m_seq3_big | FEATS_SEQ3 (87) | 256 / 2 / 20000, wd=0.01 | 3.3594 | 51.66 | quantized 3.3595; model 399,280 B (xz 338,700 B) |
| m_seq3_h320 | FEATS_SEQ3 (87) | 320 / 2 / 30000, wd=0.01 | 3.3465 | 51.46 | quantized 3.3467; model 467,440 B (xz 392,304 B) |
| m_seq3_h384 | FEATS_SEQ3 (87) | 384 / 2 / 30000, wd=0.01 | see final section | | |

Feature ablation (zeroing one embedding table in m_ext_big, held-out bits/qual increase):
k9 +0.024, k5 +0.025, k7 +0.017, k3 +0.017, gc16 +0.014, hpl +0.012, k5g +0.007,
hpnl +0.006, rstd +0.005, k7g +0.004, ema/k5a/k7a ~0.001-0.002.

## Rejected / negative results

| Experiment | Result | Why rejected |
|---|---|---|
| Learned sequence model seq1 (last-16 bases + k4..k12 hashed + match features, hidden 128, 6000 steps) | 1.7711 bits/base (27.23 MB) held-out; 1.768 in-sample | worse than FQZ4 SMix 1.6826 bits/base (25.87 MB) |
| Hybrid SMix + seq1 logistic mixing (5% subset, reads r%20==0) | SMix 1.6369, NN 1.7504, mix 1.6686 bits/base | mix worse than SMix alone |
| Hybrid FQZ4 qmix + neural quality logistic mixing (5% subset, per-bit tree mixer) | qmix 3.6774, neural ~3.4387, mix 3.4378 bits/qual | gain 0.0009 bits/qual |
| Two-pass block-mean oracle (fm16+fm64+fm256, 2.0-precision means) | oracle 3.4119 vs ext 3.4890 = 0.077 bits/qual (1.19 MB) | encoding block means costs more than the gain (fm16 alone: 7.69M means) |
| Stride-8 coarse/fine oracle (m_s8) | 3.3572 overall (fine 3.336, coarse 3.502) | coarse pass cost negates gain |
| Read-level oracle stats (m_r) | 3.4865 vs 3.4890 | non-causal, tiny gain |
| Extra quality-history features (m_ext2: q13..q24, med8/16, m512/1024, k11/k13, gc32) | 3.4850 vs 3.4890 | tiny gain, more features |
| Online bias adaptation | ~0.002 bits/qual | rejected |
| Adaptive count-model mixing | ~0.001 bits/qual | rejected |
| Ensemble big + ext | 3.4547 vs 3.4467 | worse |
| TCN over quality history | timed out at 121 s under load | not pursued |
| sp8..sn12 (FEATS_SEQ4) | 3.4472 vs 3.4482 (seq3) at 128/1/6000 | +0.001 only |

## C codec verification

- Feature parity: `codec/featdump` vs Python `feats/*.npy` on first 200 reads
  (7,513,040 positions): 87/87 features, 0 mismatches (after fixing d88 to use base
  offsets instead of raw byte offsets across read boundaries).
- Small file (`/tmp/small.fastq`: 30 reads, 2,610,607 B raw, 1,302,941 bases):
  - m_seq3_big, QTOT=4096, raw model: hdr 799, seq 282,609, qual 556,294, model 399,280, total 1,239,016 B; bits/qual 3.4156; encode 4.83 s, decode 4.77 s; round-trip OK.
  - m_seq3_big, QTOT=65536: qual 553,877 B (3.4008 bits/qual); ideal float32 553,558 B (3.3988); quantized ideal 553,679 B (3.3996).
  - m_seq3_h320, QTOT=65536, xz model: hdr 799, seq 282,609, qual 551,702, model 392,304, total 1,227,448 B; bits/qual 3.3874; encode 6.06 s, decode 6.53 s; round-trip OK.
- Blood package selftest (`sample.fastq`: 3 reads, 328,485 B raw): hdr 128, seq 36,259, qual 70,025, model 392,304, total 498,750 B; enc 868 ms, dec 871 ms; round-trip OK.

## Full-corpus runs (encode + decode + SHA-256)

### Run 1: m_seq3_big, QTOT=4096, raw model

- Encode: hdr 95,263; seq 25,872,482; qual 51,935,518; model 399,280; total **78,302,577 B**;
  bits/qual 3.3776; bits/base 5.0923; time hdr 0.00 s, seq 27.87 s, qual 466.55 s, total 494.42 s;
  peak RSS 502,300,672 B (502 MB).
- Decode: 479.40 s real; peak RSS 513,392,640 B (513 MB); SHA-256
  `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74` matches corpus.
- vs FQZ4 81,940,062 B: -3,637,485 B = -4.44%.

### Run 2: m_seq3_h320, QTOT=65536, xz model

- Encode: hdr 95,263; seq 25,872,482; qual 51,494,203; model 392,304 (xz -9e of 467,440 B);
  total **77,854,286 B**; bits/qual 3.3489; bits/base 5.0632; time hdr 0.00 s, seq 31.87 s,
  qual 628.55 s, total 660.42 s; peak RSS 370,851,840 B (371 MB).
- Decode: 695.38 s real; peak RSS 497,287,168 B (497 MB); SHA-256
  `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74` matches corpus.
- vs FQZ4 81,940,062 B: -4,085,776 B = -4.986% (11,227 B above the exact 5% threshold
  77,843,059 B; below the 78 MB target).

### Fine-tuned variants (held-out, quantized)

- m_seq3_h320b (m_seq3_h320 + 10,000 steps, lr 1e-4 -> 1e-5 cosine, wd=0.01):
  3.34566 bits/qual quantized (float32 3.34476); model 467,440 B (xz 392,704 B).
- m_seq3_h320c (m_seq3_h320b + 10,000 steps, lr 5e-5 -> 1e-5 cosine, wd=0.01):
  3.34516 bits/qual quantized (float32 3.34428); model 467,440 B (xz 392,560 B).
- m_seq3_h384 (384 / 2 / 30000): 3.34258 bits/qual quantized (float32 3.34190);
  model 543,792 B (xz 461,844 B) — rejected: model grew +69.5 KB xz while quality
  gained only 63 KB, net -6.5 KB vs h320.

### Run 3 (final): m_seq3_h320c, QTOT=65536, xz model

- Encode: hdr 95,263; seq 25,872,482; qual 51,465,767; model 392,560 (xz -9e of 467,440 B);
  total **77,826,106 B**; bits/qual 3.3470; bits/base 5.0613; time total 619.04 s
  (597.76 s user); peak RSS 693,731,328 B (694 MB).
- Decode: 651.39 s real (600.87 s user); peak RSS 496,795,648 B (497 MB); SHA-256
  `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74` matches corpus.
- vs FQZ4 81,940,062 B: -4,113,956 B = **-5.021%** (16,953 B below the exact 5%
  threshold 77,843,059 B; below the 78 MB target).
