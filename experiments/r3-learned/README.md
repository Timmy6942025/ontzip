# r3-learned — quantized neural quality model for ONT FASTQ

Track R3 (Wave 2 radical R&D): replace FQZ4's adaptive quality context mixer with a
learned, quantized neural quality model, keep FQZ4's SMix sequence coder and header
coder (ported to C), and measure the result on `corpora/gm24631_271.fastq.gz`.

## Result (corpus `corpora/gm24631_271.fastq.gz`, 3,886 reads, 123,012,560 bases)

| Section | FQZ4 (`experiments/fq-cm/fq_cm`) | r3-learned | Delta |
|---|---:|---:|---:|
| header | 95,263 B | 95,263 B | 0 |
| sequence | 25,872,482 B (1.6826 bits/base) | 25,872,482 B (1.6826 bits/base) | 0 |
| quality | 55,972,279 B (3.6401 bits/qual) | 51,465,767 B (3.3470 bits/qual) | -4,506,512 B (-8.05%) |
| model | 0 | 392,560 B (xz -9e of 467,440 B) | |
| container | 8 B | 34 B | |
| **total** | **81,940,062 B** | **77,826,106 B** | **-4,113,956 B (-5.021%)** |

The quality model is an embedding MLP over 87 causal features (quality history,
sequence context ±7 bases, homopolymer runs, GC, position/length, adaptive k-mer
means), trained with MLX on Metal, quantized to int8 (per-table embedding scales
folded into W0, per-row weight scales, activation scales from calibration max), and
run in C with NEON `vdotq_s32` dot products. The C feature implementation matches the
Python training features exactly on the first 200 reads (7,513,040 positions, 87/87
features, 0 mismatches).

## Files

- `src/r3codec.c` — C codec (CLI `enc`/`dec` and `R3_LIB` library exports for Blood FFI).
- `src/rc.h` — LZMA-style range coder (bit and frequency variants).
- `src/hdr.h` — FQZ4 header coder port (bit-exact with FQZ4: 95,263 B on corpus).
- `src/smix.h` — FQZ4 SMix sequence coder port (bit-exact with FQZ4: 25,872,482 B).
- `src/model.h` — int8 quantized model loader + NEON inference.
- `src/featstate.h` — 87 causal features (C implementation, verified against Python).
- `src/main.blood` — Blood entry point: round-trips `sample.fastq` through the C codec.
- `package.blood` — Blood package manifest (FFI links `src/r3codec.c` with `-DR3_LIB`).
- `model_q_seq3_h320c.bin` — final quantized model (467,440 B); `.xz` is the xz -9e copy (392,560 B).
- `sample.fastq` — 3-read sample for the Blood selftest (328,485 B raw).
- `train.py` — feature-set definitions (`FEATS`, `FEATS_EXT`, `FEATS_SEQ2`, `FEATS_SEQ3`, ...).
- `train_mlx.py` — MLX training loop (`--featset seq3 --hidden 320 --layers 2 --steps 30000 --lr 1e-3 --lr_end 5e-5 --wd 0.01`, then fine-tuned 10k steps at 1e-4->1e-5 and 10k steps at 5e-5->1e-5 (`--init`)).
- `quantize.py` — float npz -> int8 model file (`--model m_seq3_h320c.npz --featset seq3 --out model_q_seq3_h320c.bin --pct 100`).
- `features.py`, `add_feats.py`, `fix_feats.py`, `gen_seq3_feats.py`, `mkfeats.c`, `mkfeats2.c`, `mkseqfeats.c` — feature generation pipeline (writes `feats/*.npy`).
- `tools/` — verification/analysis scripts (`verify_model.py`, `analyze_errors.py`, `adapt_sim.py`, `adapt_ctx.py`).
- `results.md` — full ledger of measured numbers, including rejected experiments.

## Build and run

```sh
# C codec CLI
clang -O3 -march=native -I/opt/homebrew/include -o r3codec src/r3codec.c -L/opt/homebrew/lib -llzma -lm
./r3codec enc <fastq> model_q_seq3_h320c.bin out.r3q
./r3codec dec out.r3q out.fastq

# Blood package (selftest round-trips sample.fastq)
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
blood check && blood lint && blood build -o /tmp/r3_learned
/tmp/r3_learned
```

The container format `R3Q1` embeds the xz-compressed model (392,560 B) in every archive; the
decoder needs only the archive. `r3codec enc - model out.r3q` reads FASTQ from stdin
and `r3codec dec in.r3q -` writes the reconstructed FASTQ to stdout.

## Training pipeline (from scratch)

1. Decompress the corpus in memory and write `lens.bin`, `s.bin`, `q.bin` (symbols
   0..88; byte 34..121 -> 0..87, byte 123 -> 88), `feats/read_id.npy`, `feats/q.npy`.
2. `python features.py` / `add_feats.py` / `fix_feats.py` / `gen_seq3_feats.py` and the
   C feature generators (`mkfeats.c`, `mkfeats2.c`, `mkseqfeats.c`) produce `feats/*.npy`.
3. `python train_mlx.py --featset seq3 --hidden 320 --layers 2 --steps 30000 --batch 8192 --lr 1e-3 --lr_end 5e-5 --wd 0.01 --eval_every 5000 --out m_seq3_h320.npz`
4. `python train_mlx.py --featset seq3 --hidden 320 --layers 2 --steps 10000 --batch 8192 --lr 1e-4 --lr_end 1e-5 --wd 0.01 --init m_seq3_h320.npz --out m_seq3_h320b.npz`
5. `python train_mlx.py --featset seq3 --hidden 320 --layers 2 --steps 10000 --batch 8192 --lr 5e-5 --lr_end 1e-5 --wd 0.01 --init m_seq3_h320b.npz --out m_seq3_h320c.npz`
6. `python quantize.py --model m_seq3_h320c.npz --featset seq3 --out model_q_seq3_h320c.bin --pct 100 --eval_n 500000`

Held-out split is `read_id % 5 == 0` (20% of reads); all reported bits/qual are on
500,000 random held-out positions unless noted.

## Rejected / negative results (details in `results.md`)

- Learned sequence model (last-16 bases + k-mer embeddings + match features, hidden 128):
  1.7711 bits/base (27.23 MB) vs FQZ4 SMix 1.6826 bits/base (25.87 MB) — rejected.
- Hybrid SMix + neural sequence logistic mixing: SMix 1.6369 -> mix 1.6686 bits/base on
  a 5% subset — worse, rejected.
- Hybrid FQZ4 qmix + neural quality logistic mixing: gain 0.0009 bits/qual — rejected.
- Two-pass block-mean oracle (fm16+fm64+fm256): oracle gain 0.077 bits/qual (1.19 MB)
  but encoding the block means costs more than the gain — rejected.
- Stride-8 coarse/fine oracle: 3.3572 overall but coarse pass cost negates gain — rejected.
- Read-level oracle stats (m_r): 3.4865 vs 3.4890 — rejected.
- Extra quality-history features (q13..q24, medians, m512/1024, k11/k13, gc32): 3.4850
  vs 3.4890 — rejected (tiny gain, more features).
- Online bias adaptation (~0.002 bits/qual) and adaptive count-model mixing (~0.001) — rejected.
- Ensemble of big + ext models: 3.4547 vs 3.4467 — worse, rejected.
- TCN over quality history: timed out at 121 s under load, not pursued.
- sp8..sn12 sequence features (FEATS_SEQ4): 3.4472 vs 3.4482 (seq3) at hidden-128/6000
  steps — 0.001 bits/qual, rejected.
