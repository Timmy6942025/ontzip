# lit-r3-transfer results

R3 C codec built from `experiments/r3-learned/src/r3codec.c`; model `model_q_seq3_h320c.bin`
(gm-trained, 467,440 B; xz 392,560 B).

```
=== 16s ===
raw 2677448 reads 1200 bases 1313524
hdr 47977 seq 179893 qual 708425 model 392560 total 1328889
bits/qual 4.3147 bits/base 8.0936
time hdr 0.00 seq 0.36 qual 15.38 total 15.74
=== gm ===
raw 3343845 reads 40 bases 1668772
hdr 1046 seq 358417 qual 702410 model 392560 total 1454467
bits/qual 3.3673 bits/base 6.9726
time hdr 0.00 seq 0.34 qual 13.19 total 13.53
```

FQZ5 16S quality ~3.90 bits/qual (251 MB / 512.6M bases). Zero-shot transfer fails; retraining on
16S/zymo is the highest-value FASTQ opportunity (~29 MB potential on 16S).
