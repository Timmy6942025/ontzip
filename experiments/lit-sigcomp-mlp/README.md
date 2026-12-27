# lit-sigcomp-mlp — SigComp-style 64-delta-window MLP on ONT signal

Replication of the core idea of SigComp (Xie et al., Bioinformatics 2026): predict the next
one-byte zigzag delta from the previous 64 one-byte deltas with an embedding MLP, code the
one-byte stream with its softmax probabilities, and code exceptions (deltas >= 256) separately
with Rice(k=6).

## Files

- `prep.py` — parse `corpora/signal_subset.ontr`, build one-byte zigzag delta streams, sample
  64-symbol context windows for train/val/test (writes `.npy` to `/tmp/lit_sigcomp*`; no
  decompressed corpus files written).
- `train_mlx.py` — MLX training (embedding 256×E → flatten 64·E → hidden ReLU layers → 256
  logits; AdamW lr 1e-3, wd 0.01, batch 4096).
- `eval_model.py` — evaluate a saved `.npz` on a random 2M-window subset of val/test.

## Commands

```sh
cd ~/ontzip/experiments/lit-sigcomp-mlp
~/.local/ontzip-venv/bin/python prep.py /tmp/lit_sigcomp
~/.local/ontzip-venv/bin/python train_mlx.py /tmp/lit_sigcomp 64 512 3 3 0
~/.local/ontzip-venv/bin/python eval_model.py /tmp/lit_sigcomp /tmp/lit_sigcomp/model_best.npz 64 512 3
```

## Results

See `results.md`. Headline: one-byte delta stream is 98.19% of samples (H0 6.5370 b/sym);
Rice k=6 exception cost is 0.15235 b/sample. Run 1 (train reads 0–100, val 100–140): val CE
6.5263 → **6.6787 b/sample**, test 6.6927. Run 2 (train reads 0–180, val 180–242, 4 layers):
val CE 6.5562 → **6.7086 b/sample**. Worse than SCM1 6.4918, SCM3 64M 6.4942, SCM3 8M 6.5192,
and R2's 52-feature Kalman-residual MLP 6.4532. Rejected as an ONTZ direction.
