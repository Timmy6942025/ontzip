# lit-r3-transfer — zero-shot transfer of the R3 learned quality model to 16S

Tests whether the R3 learned quality model (trained on `gm24631_271`, 3.347 bits/qual vs FQZ4
3.640) transfers zero-shot to 16S amplicon quality (FQZ5 ~3.90 bits/qual).

## Method

Build the R3 C codec from `experiments/r3-learned/src/r3codec.c` and run it on complete-record
slices with the gm-trained model `experiments/r3-learned/model_q_seq3_h320c.bin`.

```sh
cd ~/ontzip/experiments/r3-learned
clang -O3 -march=native -I/opt/homebrew/include -o /tmp/r3codec src/r3codec.c -L/opt/homebrew/lib -llzma -lm
# 1,200-record 16S slice (2,677,448 B raw, 1,313,524 bases) and 40-record gm slice (3,343,845 B raw, 1,668,772 bases)
/tmp/r3codec enc /tmp/16s_2m.fastq model_q_seq3_h320c.bin /tmp/16s_2m.r3q
/tmp/r3codec enc /tmp/gm_2m.fastq  model_q_seq3_h320c.bin /tmp/gm_2m.r3q
```

## Results

| Slice | Raw B | Bases | hdr | seq | qual | bits/qual |
|---|---:|---:|---:|---:|---:|---:|
| 16S (1,200 reads) | 2,677,448 | 1,313,524 | 47,977 | 179,893 | 708,425 | **4.3147** |
| gm (40 reads) | 3,343,845 | 1,668,772 | 1,046 | 358,417 | 702,410 | 3.3673 |

FQZ5 16S quality is ~3.90 bits/qual (251 MB / 512.6M bases); zero-shot gm model is ~0.4 bits/qual
worse. Learned quality models are corpus/chemistry-specific; retraining on 16S (or a mixture) is
the highest-value FASTQ experiment (potential ~29 MB / ~9.5% of FQZ5's 304.8 MB if it reaches
~3.45 bits/qual).
