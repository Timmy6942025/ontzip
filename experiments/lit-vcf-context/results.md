# lit-vcf-context results

First 500,000 records of `corpora/wave2/giab_hg001_happy.vcf.gz`; train 250,000 / test 250,000;
add-α smoothing/backoff (QQ hi α=8 with qctx backoff; POS bucket α=4, extra bits α=2).

```
records 500000 (train 250000 / test 250000)
QQ hi VCF1 qctx(GT,BD,BK)          : 5.3982 bits
QQ hi qctx+BI                      : 5.3110 bits
QQ hi qctx+prevhi_b8               : 5.2054 bits
QQ hi qctx+prevhi_b8+BI            : 5.1549 bits
POS VCF1 ctx min(prevb,7)          : 6.8775 bits
POS ctx (prevb,prev2b)             : 6.6495 bits
POS ctx (prevb,region)             : 6.5616 bits
```

Additional held-out checks (same split): QQ lo VCF1 `(hi&7,bitpos)` 5.9944 bits, `+qctx` 5.9550
(−0.0394). QQ hi with `prevlo` added is worse (5.30–5.62 bits) due to context dilution; in-sample
entropy (4.2481 bits) was overfit.

Projected impact: QQ −0.28 + POS −0.32 ≈ −0.60 bits/variant = −1.5% of VCF1's 39.248
bits/variant ≈ −0.44 MB on the full 28.73 MB VCF. Wave 2 candidate (context changes in
`src/vcf/codec.blood`).
