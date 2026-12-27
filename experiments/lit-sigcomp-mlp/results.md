# lit-sigcomp-mlp results

Corpus: `corpora/signal_subset.ontr` (242 reads, 69,097,518 samples; one-byte delta stream
67,821,633 symbols = 98.19% of 69,097,276 deltas; exceptions 1,247,643 = 1.806%; Rice k=6
exception cost 0.15235 b/sample).

Baselines on the same corpus: order-0 one-byte stream H0 = 6.5370 b/sym; full zigzag H0 =
6.6966 b/s; SCM1 6.4918 b/s; SCM3 64M 6.4942 b/s; SCM3 8M 6.5192 b/s; SEDG 8M 6.5152 b/s;
R2 neural 6.4532 b/s; VBZ 6.9271 b/s; FLAC -8 6.8610 b/s.

## Run 1 — E=64, H=512, 3 layers, 3 epochs; train reads 0–100 (10M sampled windows), val reads 100–140 (6,343,240 windows), test reads 140–242 (4M sampled)

```
params 2770688 E=64 H=512 NL=3 train=10000000 val=6343240
epoch 0: train CE 6.5642 val CE 6.6654 total+exc 6.8178
epoch 1: train CE 6.5155 val CE 6.6581 total+exc 6.8104
epoch 2: train CE 6.5085 val CE 6.6648 total+exc 6.8171
best val CE 6.6581 total+exc 6.8104 elapsed 143.1s
```
(Note: the training-loop val CE uses the first 1M val windows, which is biased to the first
val reads. Random 2M-window evaluation:)
```
val: n=6343240 eval=2000000 CE=6.5263 b/sym  +Rice6 0.15235 = 6.6787 b/sample
test: n=4000000 eval=2000000 CE=6.5404 b/sym  +Rice6 0.15235 = 6.6927 b/sample
```

## Run 2 — E=64, H=512, 4 layers, 2 epochs; train reads 0–180 (12M sampled windows), val reads 180–242 (34,135,283 windows)

```
params 3033344 E=64 H=512 NL=4 train=12000000 val=34135283
epoch 0: train CE 6.5133 val CE 6.5294 total+exc 6.6818
epoch 1: train CE 6.5068 val CE 6.5293 total+exc 6.6817
best val CE 6.5293 total+exc 6.6817 elapsed 171.4s
```
Random 2M-window evaluation:
```
val: n=34135283 eval=2000000 CE=6.5562 b/sym  +Rice6 0.15235 = 6.7086 b/sample
```

## Verdict

Raw-delta 64-symbol MLP gains only ~0.01 b/sym over order-0 on held-out reads and is worse than
SCM1/SCM3/R2. SigComp's reported BPS 6.354–6.584 (−6.00…−7.09% vs VBZ) is matched or beaten by
ONTZ SCM3 (6.2583 plasmid POD5, −7.63% vs VBZ; 6.4885–6.5124 chrom, −5.97…−6.31%) at 149–185 MB/s
1T decode. Caveat: SigComp trained an 8-layer 512-wide MLP on 3.2B samples (~8 h GPU); this
replication is smaller (2.8–3.0M params, 10–12M windows) and is a lower bound for the raw-delta
MLP family. Rejected as an ONTZ direction.
