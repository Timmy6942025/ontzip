# FASTQ C: entropy floor + quality context deep dive + cross-read dictionary

## Outcome

Measured the full FASTQ entropy floor on `corpora/gm24631_271.fastq.gz` (3,886 records, 123,012,560 bases/quals, raw 246,637,171 B, SHA-256 `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74`), tested cross-read sequence dictionaries (forward + reverse-complement, unlimited and 8/16 MB intra-block), tested homopolymer-conditioned quality deltas / position quartiles / second differences / two-pass and hierarchical schemes, and confirmed the zstd -19 column baselines. Also shipped a conformance-scored Blood prototype (`experiments/fq-dict`, 90,563,210 B, 12/12 edge cases PASS) and a clean Blood package (`blood check` ok, `blood lint` 0 findings, `blood test` 3/3, `blood build` ok).

**Bottom line for Phase 2:** `<80 MB` is **not reachable** with the measured causal models on this corpus. Best measured causal components are brotli `-q 11 --large_window=30` sequence 26,052,719 B (1.6943 bits/base) + validated context-mixed quality 3.6418 bits/qual (55,998,623 B) + header floor 78,575 B + lengths 8,352 B = **82,138,269 B = 82.14 MB**. That is 2.14 MB above 80 MB. Reaching 80 MB with the brotli sequence would require quality <= 3.5028 bits/qual (best causal 3.6418; bidirectional bound 3.1415 is not causally achievable by tested schemes); with the mixed quality it would require sequence <= 1.5593 bits/base (best measured 1.6943). Current leaders fq-compete 85,894,954 B and fq-columnar 86,179,820 B are 2.8-3.0 MB above the measured causal floor; the remaining gains are quality context mixing (~1-1.5 MB) and sequence match/LZ modeling (~1-2 MB), not cross-read dictionary.

### 1. Baselines confirmed (exact commands)

| Stream | Codec | Bytes | Bits/unit |
|---|---|---:|---:|
| sequences (with `\n` between records) | zstd -19 | 28,704,894 | 1.866794 bits/base |
| sequences (concatenated, no `\n`) | zstd -19 | 28,077,577 | 1.825997 bits/base |
| sequences (no `\n`) | zstd -19 --long=27 | 28,010,903 | 1.821661 bits/base |
| sequences (no `\n`) | xz -9e | 26,886,924 | 1.748564 bits/base |
| sequences (no `\n`) | brotli -q 11 --large_window=30 | 26,052,719 | 1.694313 bits/base |
| qualities (with `\n`) | zstd -19 | 65,304,597 | 4.247020 bits/qual |
| qualities (no `\n`) | zstd -19 | 65,299,463 | 4.246686 bits/qual |
| qualities (no `\n`) | xz -9e | 63,887,008 | 4.154828 bits/qual |
| headers (with `\n`) | zstd -19 | 108,390 | — |
| headers (with `\n`) | xz -9e | 105,164 | — |

Commands:
```sh
gzip -dc corpora/gm24631_271.fastq.gz | awk 'NR%4==2' | zstd -19 -T1 -c | wc -c   # 28,704,894
gzip -dc corpora/gm24631_271.fastq.gz | awk 'NR%4==0' | zstd -19 -T1 -c | wc -c   # 65,304,597
gzip -dc corpora/gm24631_271.fastq.gz | awk 'NR%4==1' | zstd -19 -T1 -c | wc -c   # 108,390
# no-newline streams via Python gzip reader writing seq/qual bytes to stdout:
... | zstd -19 -T1 -c | wc -c            # seq 28,077,577; qual 65,299,463
... | zstd -19 --long=27 -T1 -c | wc -c  # seq 28,010,903
... | xz -9e -T1 -c | wc -c              # seq 26,886,924; qual 63,887,008; hdr 105,164
... | brotli -q 11 --large_window=30 -c | wc -c  # seq 26,052,719 (318 s)
```
`zstd -19 --long=27` saves only 66,674 B over the default 8 MB window on sequences, confirming long-range cross-read matches are minor.

### 2. Sequence entropy floor (order 0..10)

Full-corpus plug-in, Miller-Madow (MM) corrected, and held-out interpolated cross-entropy (80/20 split by read index `r % 5 == 0` test; sentinel symbol for missing context; alpha=1.0 unless noted). Bytes = bits/base * 123,012,560 / 8.

| order k | plug-in H | H_MM | held-out a=1.0 | held-out bytes (MB) |
|---:|---:|---:|---:|---:|
| 0 | 1.975536 | 1.975536 | 1.975058 | 30.370 |
| 1 | 1.933096 | 1.933096 | 1.933589 | 29.732 |
| 2 | 1.922993 | 1.922993 | 1.923532 | 29.577 |
| 3 | 1.918589 | 1.918591 | 1.919139 | 29.510 |
| 4 | 1.910621 | 1.910626 | 1.911095 | 29.386 |
| 5 | 1.898176 | 1.898196 | 1.898771 | 29.197 |
| 6 | 1.876637 | 1.876713 | 1.877695 | 28.873 |
| 7 | 1.848440 | 1.848735 | 1.850462 | 28.454 |
| 8 | 1.812498 | 1.813660 | 1.816983 | 27.939 |
| 9 | 1.769206 | 1.773778 | 1.783046 | 27.417 |
| 10 | 1.712297 | 1.729041 | 1.763449 | 27.116 |

- Order-10 held-out with alpha=0.5: 1.767233; alpha=2.0: 1.759848 (27.060 MB). Order-10 plug-in MM 1.729041 (26.587 MB) is optimistic (adaptation redundancy ~1.3 MB).
- Full-corpus order-6 no-sentinel check: 1.876753 (vs SPEC's 1.868; SPEC likely used a subset/sample — first 100 reads alone give 1.857950).
- Sequence floor: order-8 held-out 1.816983 (27.939 MB); order-10 held-out 1.763449 (27.116 MB); real codecs brotli 1.694313 (26.053 MB), xz -9e 1.748564 (26.887 MB), zstd -19 1.825997 nonl (28.078 MB).

### 3. Quality entropy floor: causal, bidirectional, context variants

Quality alphabet: ASCII 34..121 and 123 (89 symbols; ASCII 122 is absent). Prev/next contexts use sentinel 89 for missing neighbors; held-out split as above; alpha=1.0 unless noted.

| model | plug-in H | H_MM | held-out | bytes (MB) |
|---|---:|---:|---:|---:|
| H(q \| prev1) | 3.759813 | 3.759844 | 3.758709 | 57.796 |
| H(q \| prev1,prev2) | 3.710143 | 3.711026 | 3.713393 | 57.099 |
| H(q \| prev1..3) | 3.668440 | 3.680313 | 3.738317 | 57.482 |
| H(q \| prev1..4) | 3.483297 | 3.545475 | 3.945194 | 60.664 |
| H(q \| next1) | 3.759983 | 3.760014 | 3.758869 | — |
| H(q \| next1,next2) | 3.710266 | 3.711150 | 3.713459 | — |
| H(q \| next1..3) | 3.668531 | 3.680413 | 3.737963 | — |
| H(q \| next1..4) | 3.483323 | 3.545516 | 3.944839 | — |
| H(q \| prev1,next1) | 3.139235 | 3.140119 | **3.141524** | **48.306** |
| H(q \| prev1..2,next1..2) | 2.890058 | 2.951004 | 3.297545 (bo both1) / 3.315597 (bo prev2) | 50.705 |
| H(q \| prev1..4,next1..4) | — | — | 3.440657 (bo both2) | 52.930 |

- **Bidirectional bound:** `H(q | prev1,next1)` held-out 3.141524 bits/qual = 48.306 MB, 0.572 bits/qual below causal order-2. It is a valid upper bound on the entropy rate but not causally achievable by the tested schemes below.
- Neighbor-distance table `H(q_i | q_{i-d}, q_{i+d})` held-out: d=1 3.141120, d=2 3.823036, d=3 4.296985, d=4 4.587231, d=8 4.889776, d=16 5.021425. Quality correlation is very local (distance 1 only).

Context variants (plug-in / H_MM / held-out with backoff to order-2 prev; bytes at held-out):

| context | plug-in | H_MM | held-out | MB |
|---|---:|---:|---:|---:|
| prev1,prev2 (double-layer baseline) | 3.710143 | 3.711026 | 3.715884 | 57.138 |
| prev1,prev2,base | 3.678159 | 3.680780 | 3.692987 | 56.785 |
| prev1,prev2,hp8 | 3.680842 | 3.683861 | 3.698325 | 56.868 |
| prev1,prev2,hp4 | 3.684716 | 3.687055 | 3.698116 | 56.864 |
| prev1,prev2,hp16 | 3.680085 | 3.683329 | 3.698961 | 56.877 |
| prev1,prev2,pos64 | 3.690934 | 3.700032 | 3.746936 | 57.615 |
| prev1,prev2,pos16 | 3.703175 | 3.707576 | 3.729296 | 57.344 |
| prev1,prev2,poslog | 3.702755 | 3.707615 | 3.730406 | 57.361 |
| prev1,prev2,posend64 | 3.690742 | 3.699913 | 3.747355 | 57.621 |
| prev1,prev2,base,hp8 | 3.638102 | 3.645541 | **3.680126** | **56.588** |
| prev1,prev2,base,pos64 | 3.633594 | 3.651303 | 3.747568 | 57.625 |
| **prev1,prev2,base,hp8,pos64** (brief's context) | 3.561522 | 3.588070 | 3.745220 | 57.589 |
| prev1,base,hp8,pos64 | 3.693121 | 3.699590 | 3.730454 | 57.362 |
| base,hp8,pos64 | 5.134653 | 5.135185 | 5.143343 | 79.087 |
| prev1,prev2,base,hp8,pos64,next1 | 2.753415 | 2.817752 | 3.319019 | 51.035 |

- The brief's exact `H(q | prev1,prev2,base,hp,pos)` with pos64 is **worse** than order-2 held-out (3.7452 vs 3.7134): 16.6M contexts overfit (plug-in 3.5615, MM 3.5881, held-out 3.7452). Dropping pos gives the best single context: `prev1,prev2,base,hp8` 3.680126 (56.588 MB), a 0.033 bits/qual (~0.51 MB) gain over order-2.
- Position quartile / half / near-end also hurt or are neutral: `prev1,hp8,posq` 3.739048; `prev1,prev2,hp8,posq` 3.717363; `prev1,prev2,base,hp8,posq` 3.723515 (bo prev2) / 3.747764 (bo base_hp8); `bh_near_end` 3.681365; `bh_pos_half` 3.697254; `bh_gc4` 3.701171; `bh_base_next` 3.704249; `bh_base_prev_next` 3.710830; `bh_hp_next8` 3.704421; `bh_base_next_hp_next8_near_end` 3.722523.
- **Homopolymer-conditioned quality deltas do not win:** `H(d | prev_delta)` 3.874368; `H(d | prev_delta,hp8,posq)` 3.859962; second difference `H(e | prev_e)` 4.302043; `H(e | prev_e,prev_e2)` 4.171273; `H(e | prev_e,hp8,posq)` 4.300950. Delta coding with `(prev_qual,hp8,posq)` is equivalent to raw `prev1,hp8,posq` = 3.739048, still worse than order-2 3.713393.
- **Two-pass / hierarchical schemes do not beat order-2:** coarse+residual b=1 3.716463, b=2 3.726087, b=3 3.744665, b=4 3.763995; stride-2 parity (phase0 order-2 4.292571 + odd|both-neighbors 3.143305) total 3.717947; stride 4/8/16 3.727252/3.728429/3.729936. The bidirectional gain is offset by the higher cost of the skeleton.
- **Context mixing helps:** mixing p1 (order-1), p2 (order-2), p_bh (`prev1,prev2,base,hp8`), p3 (`prev1,prev2,kmer3`), p5 (`prev1,prev2,kmer5`) with weights (0.05,0.1,0.2,0.2,0.2) tuned on a validation half gives **3.641815 bits/qual = 55,998,623 B (56.00 MB)** on the held-out test half (same-half baselines: p_bh 3.683890, p_prev2 3.718687). Test-tuned weights (0.05,0.1,0.4,0.2,0.2) give 3.637743 (55.936 MB), optimistic by ~0.004 bits/qual. Centered 3-mer/5-mer contexts alone are worse (3.7185/3.9192) but help as mixture components.
- Order-3/4 alpha tuning: order-3 alpha 2/4/8/16 = 3.715331/3.714793/3.714278/3.713791; order-4 alpha 2/4/8 = 3.892355/3.844971/3.804030. No gain over order-2 3.713393.

### 4. Homopolymer / quality RLE entropy

| RLE | runs | mean run | max run | per-run entropy | bits/base or bits/qual |
|---|---:|---:|---:|---|---:|
| bases | 86,255,895 | 1.426135 | 309 | H(base)=1.987882, H(runlen)=1.248138, H(base,runlen)=3.228145 | simple 2.263562; cond prevbase 1.926437; cond prevbase+prevrunlen 1.923446 |
| qualities | 95,516,790 | 1.287863 | 549 | H(val)=5.131167, H(runlen)=0.976562, H(val,runlen)=6.076808 | simple 4.718520; cond prevval 3.744345; cond prevval+prevrunlen b8 3.732596 |

Base RLE (1.9234 bits/base) is worse than order-6 1.8766 and order-8 1.8170; quality RLE (3.7326 bits/qual) is worse than order-2 3.7134. RLE rejected for both columns.

### 5. Header, lengths, and total floor

Header template: `@<uuid> runid=<40hex> sampleid=no_sample read=<int> ch=<int> start_time=<ISO8601>`; raw headers 596,507 B incl newline. UUIDs are all v4 (version nibble `4`, variant nibbles 8/9/a/b): 122 random bits/record = 59,261.5 B total. runid (1 distinct, 40 hex) and sampleid (`no_sample`, 1 distinct) cost 0 bits/record.

| field | distinct | H_MM bits/rec | H_MM bytes | range bits/rec | range bytes |
|---|---:|---:|---:|---:|---:|
| UUID | 3,886 | 122 exact | 59,261.5 | 122 | 59,261.5 |
| read (150..55,993) | 2,797 | 11.817664 | 5,740.4 | 15.769115 | 7,659.8 |
| ch (15..2,994) | 1,743 | 10.820463 | 5,256.0 | 11.541097 | 5,606.1 |
| start_time (5,593 s span) | 965 | 9.632781 | 4,679.1 | 12.449665 | 6,047.4 |
| **header total** | | | **74,937.1** | | **78,574.9** |

- read/time linear fit R2=0.584, residual std 917 s; residual entropy at 1 s bins 10.83 bits (worse than independent time 9.63), binned MI 0.18/0.46/0.70 bits for 8/16/32 bins — correlation does not help simple coding. zstd -19 headers 108,390 B; xz -9e 105,164 B.
- Lengths (3,886 values, 146..150,005, mean 31,655.3): H_MM 12.298485 bits = 5,974.0 B; log2 range 17.193256 bits = 8,351.6 B; fixed 18-bit 8,743.5 B; varint 10,422 B; log-bucket 8,798.5 B.

Total floor combinations (header range 78,575 B + lengths log2-range 8,352 B = 86,927 B):

| sequence model | quality model | total bytes | MB |
|---|---|---:|---:|
| brotli q11 lw30 (26,052,719) | mixed 3.641815 (55,998,623) | **82,138,269** | **82.14** |
| brotli q11 lw30 | base_hp8 3.680126 (56,587,715) | 82,727,361 | 82.73 |
| brotli q11 lw30 | order-2 3.713393 (57,099,247) | 83,238,893 | 83.24 |
| xz -9e (26,886,924) | mixed 3.641815 | 82,972,474 | 82.97 |
| xz -9e | order-2 | 84,073,098 | 84.07 |
| order-10 held-out (27,115,797) | mixed 3.641815 | 83,201,347 | 83.20 |
| order-10 held-out | base_hp8 | 83,790,439 | 83.79 |
| order-8 held-out (27,938,966) | order-2 | 85,125,140 | 85.13 |
| order-6 plug-in (28,856,240) | order-2 | 86,042,414 | 86.04 |
| brotli q11 lw30 | bidirectional bound 3.141524 (48,305,864) | 74,445,509 | 74.45 |

**<80 MB gap:** 82.14 - 80.00 = 2.14 MB. With brotli sequence, quality must be <= 3.5028 bits/qual (best causal 3.6418; gap 0.139 bits/qual = 2.14 MB). With mixed quality, sequence must be <= 1.5593 bits/base (best measured 1.6943; gap 0.135 bits/base = 2.14 MB). The bidirectional quality bound 3.1415 would give 74.45 MB, but tested causal two-pass/hierarchical schemes only reach 3.716-3.730 bits/qual (57.15-57.33 MB), and order-3/4 backoff does not beat order-2. **Plainly: <80 MB is unreachable on this corpus without a reference or a fundamentally stronger bidirectional/CM quality model.**

### 6. Cross-read sequence dictionary (forward + reverse-complement)

Forward k-mer stats (all k-mer occurrences across reads; df = distinct reads containing k-mer):

| k | total k-mers | distinct | distinct frac | occ in repeat k-mers | cross-read shared occ | novel occ (first read) | base cov cross | 2D/N bits/base |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 11 | 122,973,700 | 3,892,167 | 3.165% | 99.742% | 99.734% | 3.345% | 100.000% | 0.0633 |
| 15 | 122,958,156 | 81,838,110 | 66.558% | 44.980% | 44.263% | 67.774% | 92.416% | 1.3306 |
| 21 | 122,934,840 | 104,059,261 | 84.646% | 18.061% | 16.990% | 86.218% | 26.639% | 1.6918 |
| 31 | 122,895,980 | 110,666,057 | 90.049% | 12.101% | — | — | — | 1.7993 |

Canonical k-mer stats (forward + reverse-complement, canonical = min(kmer, revcomp(kmer))):

| k | distinct | distinct frac | occ in repeat k-mers | cross-read shared occ | novel occ | base cov cross | 2D/N bits/base |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 15 | 68,362,089 | 55.598% | 60.286% | 56.573% | 58.676% | 97.249% | 1.1115 |
| 21 | 97,872,971 | 79.614% | 26.560% | 20.488% | 83.560% | 30.871% | 1.5913 |
| 31 | 105,346,791 | 85.720% | 19.618% | — | — | — | 1.7128 |

- Reverse-complement adds ~3.5 pp cross-read shared occurrences at k=21 (20.49% vs 16.99%) and ~7.5 pp repeat occurrences at k=31 (19.62% vs 12.10%), but 79.6% of canonical 21-mers are still distinct and 83.6% of occurrences are novel. At k=21, 2D/N = 1.591 bits/base is only the naive 2-bits-per-edge dictionary storage, before graph structure/path costs.
- De Bruijn dictionary + path bounds (static graph over all reads; unitig bases = D + U*(k-1); path uniform = first k-mer 2k bits/read + sum log2(out-degree); path empirical = H(next base | (k-1)-mer node)):

| k | distinct D | unitigs U | unitig bases | dict 2D bits/base | dict unitig bits/base | path uniform | total 2D uniform | total unitig uniform | total 2D empirical |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 15 | 81,838,110 | 40,964,202 | 655,336,938 | 1.3306 | 10.6548 | 0.8020 | 2.1325 | 11.4568 | 1.9148 |
| 21 | 104,059,261 | 2,308,523 | 150,229,721 | 1.6918 | 2.4425 | 0.1659 | 1.8577 | 2.6084 | 1.7543 |
| 31 | 110,666,057 | 1,193,672 | 146,476,217 | 1.7993 | 2.3815 | 0.0718 | 1.8711 | 2.4533 | 1.8269 |

- **De Bruijn dictionary does not win:** realistic unitig bounds are 2.61 bits/base (k=21), 2.45 (k=31), 11.46 (k=15); even the optimistic 2D uniform bound is 1.858 (k=21) and 1.871 (k=31), above order-8 held-out 1.817, order-10 held-out 1.763, xz 1.749, and brotli 1.694. The k=21 2D empirical 1.754 requires an order-20 context model and ignores graph structure.

LZ match scans (MIN_MATCH=16, chain depth 48 for `lz_scan_rc`, 64 for `lz_scan`; cost models: literal 2 bits/base; match cost ideal = log2(offset+1)+log2(len)+2 for `lz_scan`, plus log2(ref_read+1)+1 strand bit for `lz_scan_rc`; gamma = 2*log2(len); fixed = 34 or 47 bits):

| scan | match bytes | cross bytes | cross RC bytes | cross fwd bytes | intra bytes | bits_ideal | bits_gamma | bits_fixed |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| forward, unlimited (`lz_scan` m16) | 27,797,861 | 20,451,535 | — | 20,451,535 | 7,346,326 | 1.761024 | 1.798969 | 1.833070 |
| forward, unlimited (`lz_scan_rc` use_rc=0) | 26,324,472 | 18,774,544 | 0 | 18,774,544 | 7,549,928 | 1.823527 | 1.851644 | 1.887444 |
| RC, unlimited (`lz_scan_rc` use_rc=1) | 26,298,611 | 18,723,060 | 10,160,282 | 8,562,778 | 7,575,551 | 1.822194 | 1.850225 | 1.885911 |
| RC, 8 MB blocks | 25,151,791 | 17,404,819 | 9,416,456 | 7,988,363 | 7,746,972 | 1.831119 | 1.858141 | 1.892702 |
| RC, 16 MB blocks | 25,618,446 | 17,946,036 | 9,677,665 | 8,268,371 | 7,672,410 | 1.828042 | 1.855514 | 1.890582 |

Long-match coverage (RC unlimited; cross / cross-RC bytes): >=16 18,723,060 / 10,160,282; >=32 4,628,301 / 2,542,280; >=64 1,283,572 / 712,659; >=128 459,672 / 260,990; >=256 152,008 / 90,686; >=512 25,036 / 17,510; >=1024 0 / 0. Max match 3,382 bp. Forward-only unlimited >=64 cross 1,164,393; >=128 377,478; >=256 115,321; >=512 15,346.

- **Reverse-complement matching does not materially help:** RC adds ~0.12 MB of cross matches >=64 bp and ~0.08 MB >=128 bp, but total match bytes and cost are essentially unchanged (1.8222 vs 1.8235 bits/base) because RC candidates crowd the hash chain and short matches dominate. Separate forward/RC tables could recover at most ~0.1-0.2 MB.
- **Intra-block 8/16 MB captures almost all cross-read matches:** 8 MB loses 0.0089 bits/base (137 KB) vs unlimited; 16 MB loses 0.0058 bits/base (89 KB). Cross-read long matches >=64 bp cover only ~1.0% of bases (>=128 ~0.37%, >=256 ~0.12%); most cross-read match bytes are 16-31 bp (14.1 MB of 18.7 MB). A token-based overlap codec (ref_read_idx, offset, match_len, mismatch_mask) will not beat brotli/xz; it is at best a small complement to a strong order-8 literal coder (~0.1-0.3 MB).

### 7. Conformance prototype in `experiments/fq-dict`

Blood package `fq_dict` exposes `pub fn encode_into(raw: [u8], mut out: Bytes) fails { CodecError }` and `pub fn decode_into(comp: [u8], raw_len: u64, mut out: Bytes) fails { CodecError }`. It is a columnar FASTQ split (headers, sequences, plus lines, qualities, 3 varint lengths/record, CRLF/trailing-newline flags) with an LZMA-style 11-bit adaptive bit-tree range coder (order-1 byte context, shift 5) per column, plus a generic order-1 byte fallback mode for non-standard input (mixed line endings, seq/qual length mismatch, non-4-line input). It handles all 12 conformance edge cases.

- Conformance: `tools/conformance.sh --experiment fq-dict` -> **90,563,210 B, ratio 2.72x, 5.890 bits/base, enc 46.7 MB/s (codec-only), dec 56.0 MB/s, peak RSS 1.02 GB, round-trip PASS, edges 12/12 PASS, leaderboard rank 6**.
- Breakdown: sequence 31,276,534 B (2.034038 bits/byte adaptive vs 1.933096 static order-1 = 29.72 MB); quality 59,034,544 B (3.839253 bits/byte adaptive vs 3.759813 static order-1 = 57.80 MB); headers ~216 KB static order-1 + adaptation; plus lines/metadata ~20 KB. Slower adaptation shifts are worse: shift 6 seq 2.163189 / qual 3.866675; shift 7 seq 2.439595 / qual 3.985063.
- Blood gate: `blood check` ok, `blood lint` 0 findings, `blood test` 3/3, `blood build` ok, `./fq_dict` self-test ok.
- Not integrated into `src/fastq/`: 90.56 MB does not beat fq-compete 85,894,954 B or fq-columnar 86,179,820 B.

### 8. Recommendations for FASTQ codec tracks

1. **Quality is the main remaining win.** Order-2 (prev1,prev2) held-out 3.7134 (57.10 MB) is the best single context; add current base + hp8 -> 3.6801 (56.59 MB); add a light context mixture of order-1, order-2, base+hp8, and centered 3-mer/5-mer models -> **3.6418 bits/qual (56.00 MB)** validated. Do **not** use pos64/pos_quartile, homopolymer-conditioned deltas, or second differences (all worse: 3.72-4.30 bits/qual). Do **not** expect the bidirectional 3.1415 bound from simple two-pass/parity schemes (3.716-3.730). A static/adaptive rANS or CM with `(prev1,prev2,base,hp8)` + mixture is the right target; ~56.0-56.6 MB quality.
2. **Sequence:** order-8 static/adaptive rANS is near the context-model floor (1.817 held-out, 27.94 MB); order-10 held-out 1.763 (27.12 MB) but adaptive redundancy ~1.3 MB. Long-range LZ + literal context modeling wins: brotli q11 lw30 26.05 MB (1.694), xz -9e 26.89 MB (1.749). A match model + order-8 CM (FASTQ A's match k=12 + ctx8 27.14 MB) or an LZMA-like literal coder is the best route to ~26-27 MB. Cross-read dictionary/overlap tokens are not the main win: canonical k=21 distinct 79.6%, unitig bound 2.61 bits/base; LZ cross matches >=64 bp cover ~1% of bases; RC adds only ~0.1-0.2 MB; 8/16 MB intra-block loses only ~0.1 MB vs unlimited. If implementing overlap tokens, use 8-16 MB blocks, separate forward/RC hash tables, min match >=32-64, and combine with order-8 literal coding; expected gain ~0.1-0.3 MB.
3. **Header/lengths:** template + 16 B UUID (or 122-bit pack) + range/entropy coding of read/ch/time -> ~75-79 KB floor; FASTQ A's 90.9 KB can shave ~12-15 KB. Lengths ~8.4 KB (log2 range) or ~6 KB (H_MM); varint 10.4 KB.
4. **Target realism:** best measured causal total 82.14 MB (brotli seq + mixed qual + header + lengths); realistic fast-codec total ~83-84 MB (xz/order-10 seq + mixed/base_hp8 qual). `<80 MB` is unreachable without a reference or a much stronger bidirectional/CM quality model. Current leaders 85.25-86.18 MB are ~2-3 MB above the measured causal floor; focus on quality context mixing (~1-1.5 MB) and sequence match/LZ modeling (~1-2 MB).

### Commands

```sh
cd ~/ontzip/experiments/fq-dict
export PATH="$HOME/.blood/bin:$PATH"
# analysis scripts (all stream gzip in memory; no decompressed file written)
~/.local/ontzip-venv/bin/python entropy_base.py
~/.local/ontzip-venv/bin/python entropy_qual.py
~/.local/ontzip-venv/bin/python entropy_qual_ctx.py
~/.local/ontzip-venv/bin/python qual_bidir_ach.py
~/.local/ontzip-venv/bin/python qual_twopass.py
~/.local/ontzip-venv/bin/python entropy_rle.py
~/.local/ontzip-venv/bin/python entropy_headers.py
~/.local/ontzip-venv/bin/python kmer_stats.py
~/.local/ontzip-venv/bin/python kmer_canonical.py
~/.local/ontzip-venv/bin/python debruijn_bound.py
~/.local/ontzip-venv/bin/python qual_phase2.py
~/.local/ontzip-venv/bin/python qual_phase2b.py
~/.local/ontzip-venv/bin/python qual_seqctx.py
~/.local/ontzip-venv/bin/python qual_mix_validate.py
~/.local/ontzip-venv/bin/python floor_summary.py
# C scanners
cc -O3 -o lz_scan lz_scan.c
cc -O3 -o lz_scan_rc lz_scan_rc.c
cc -O3 -o sim_bt sim_bt.c -lm
gzip -dc ../../corpora/gm24631_271.fastq.gz | ./lz_scan 16 > results/lz_scan_m16.txt
gzip -dc ../../corpora/gm24631_271.fastq.gz | ./lz_scan_rc 16 0 1 > results/lz_rc_m16_unlim.txt
gzip -dc ../../corpora/gm24631_271.fastq.gz | ./lz_scan_rc 16 8388608 1 > results/lz_rc_m16_b8.txt
gzip -dc ../../corpora/gm24631_271.fastq.gz | ./lz_scan_rc 16 16777216 1 > results/lz_rc_m16_b16.txt
gzip -dc ../../corpora/gm24631_271.fastq.gz | ./lz_scan_rc 16 0 0 > results/lz_fwd_m16_unlim.txt
# Blood gate
blood check && blood lint && blood test && blood build
# conformance
cd ~/ontzip && tools/conformance.sh --experiment fq-dict
```

### Files

- `experiments/fq-dict/package.blood`, `src/fq_dict.blood`, `src/codec.blood` — Blood package (RLE/kmer helpers + conformance codec).
- Python tools: `fqcommon.py`, `inspect_fastq.py`, `inspect_headers.py`, `inspect_headers2.py`, `entropy_base.py`, `entropy_qual.py`, `entropy_qual_ctx.py`, `qual_bidir_ach.py`, `qual_twopass.py`, `entropy_rle.py`, `entropy_headers.py`, `kmer_stats.py`, `kmer_canonical.py`, `debruijn_bound.py`, `qual_phase2.py`, `qual_phase2b.py`, `qual_seqctx.py`, `qual_mix_validate.py`, `floor_summary.py`.
- C tools: `lz_scan.c`, `lz_scan_rc.c`, `sim_bt.c` (+ built binaries `lz_scan`, `lz_scan_rc`, `sim_bt`, `fq_dict`).
- Results: `experiments/fq-dict/results/*.json`, `*.log`, `*.txt` (base/qual/ctx/bidir/twopass/rle/header/kmer/canonical/debruijn/lz/zstd/xz/brotli/sim).
- Report: `docs/reports/fastq-c-entropy-floor.md`.

## PR

None. No commits made (per crew rules); all changes are in the working tree under `experiments/fq-dict/`.

## Needs

None blocking. Recommendations are in Outcome section 8. The conformance prototype is 90.56 MB and not integrated; fq-compete (85.89 MB) and fq-columnar (86.18 MB) remain the leaders. If a quality context-mixing coder is built, use `(prev1,prev2,base,hp8)` + mixture of order-1/2/3/5-mer probabilities; if a sequence match model is built, combine it with order-8 literal coding rather than a standalone cross-read dictionary.

## Cost

$0.00 (no-charge route); token usage not exposed in this thread. Wall time ~1.5 h (21:29-23:00Z).

## Lesson

- Plug-in conditional entropy overfits badly at high context orders: quality order-4 plug-in 3.483 vs held-out 3.945; `prev1,prev2,base,hp8,pos64` plug-in 3.562 vs held-out 3.745. Always use held-out interpolation (alpha ~1) and report both.
- The bidirectional quality bound `H(q|prev1,next1)=3.1415` is real but not causally free: parity/stride-2 pays 4.293 bits/qual for the even skeleton and only saves to 3.718 total; coarse+residual two-pass b=1 gives 3.716. The gap is mutual information with the future, not a free lunch.
- Homopolymer-conditioned quality deltas and position quartiles did not help; the best causal quality context is `(prev1,prev2,base,hp8)` (3.6801) plus light context mixing (3.6418 validated). Quality is very local (neighbor distance 2 jumps to 3.82 bits/qual).
- Cross-read dictionary loses on this corpus: canonical k=21 distinct 79.6%, unitig dictionary bound 2.61 bits/base, LZ cross matches >=64 bp cover ~1% of bases, RC adds only ~0.1-0.2 MB, and 8/16 MB intra-block loses only ~0.1 MB vs unlimited. Long-range LZ + literal context modeling (brotli 1.694, xz 1.749 bits/base) is the sequence win, not overlap tokens.
- `zstd -19` on sequences with newlines (28,704,894) is 627 KB larger than without newlines (28,077,577); columnar codecs should not pay newline bytes. `zstd --long=27` saves only 66 KB, confirming cross-read long matches are minor.
- Blood range coder with 11-bit probabilities and shift 5 has ~0.08-0.10 bits/byte adaptation overhead vs static order-1; slower shifts (6/7) are worse on these nonstationary streams. The conformance harness's `catch` requires `fails { CodecError }` on `encode_into`; a real failure guard (raw.len() > 0x7FFFFFFF) keeps lint clean.
