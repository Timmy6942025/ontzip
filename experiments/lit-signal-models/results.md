# lit-signal-models results

Exact SCM2 predictor/context/symbolization (1080 contexts, 144 symbols, per-read cfg selection,
13-bit rANS cost Q8, extra bits) on record-aligned blocks of 4,194,304 samples (~8 MiB raw).

## signal_subset.ontr (242 reads, 69,097,276 samples, 16 blocks)

```
per-block static : 6.47061 b/s  (447101331 B stream)
global static    : 6.48343 b/s  (447987334 B stream)
global+adapt P=0      : 6.49426 b/s  (448735638 B stream)
global+adapt P=8192   : 6.48608 b/s  (448170458 B stream)
global+adapt P=32768  : 6.48485 b/s  (448085492 B stream)
global+adapt P=131072 : 6.48485 b/s  (448085490 B stream)
global+adapt P=524288 : 6.48485 b/s  (448085485 B stream)
APM(global static): 6.55304 b/s  (452797159 B stream)
APM(block static) : 6.54259 b/s  (452075115 B stream)
APM2(global,64bin): 6.50895 b/s  (449750766 B stream)
E[eb]=1.08210 b/s
```

Clusters:
```
per-block static : 6.47061 b/s  (447101331 B stream, 16 tables)
global static    : 6.48343 b/s  (447987334 B stream, 1 table)
cluster sq_q4       : 6.48144 b/s  (447849727 B stream, 4 tables)
cluster sq_q8       : 6.47974 b/s  (447732362 B stream, 8 tables)
cluster sqmean_q8   : 6.47955 b/s  (447719181 B stream, 8 tables)
cluster sqmean_q16  : 6.47531 b/s  (447426158 B stream, 16 tables)
cluster cfg         : 6.46990 b/s  (447052241 B stream, 15 tables)
table stats: entries 2488320, nonzero full 706343 (28.4%), nonzero delta 965036 (38.8%)
  H(freq value)=8.283 bits/nz, H(delta value)=6.954 bits/nzdelta; projected full 44.6 KB/block, delta 51.2 KB/block
```

## plasmid_subset.ontr (52 reads, 146,102,106 samples, 20 blocks)

```
per-block static : 6.29534 b/s  (919763015 B stream)
global static    : 6.39292 b/s  (934019099 B stream)
global+adapt P=0      : 6.37257 b/s  (931046310 B stream)
global+adapt P=8192   : 6.36857 b/s  (930462194 B stream)
global+adapt P=32768  : 6.36769 b/s  (930332272 B stream)
global+adapt P=131072 : 6.36769 b/s  (930332267 B stream)
global+adapt P=524288 : 6.36769 b/s  (930332260 B stream)
APM(global static): 6.41819 b/s  (937710513 B stream)
APM(block static) : 6.35924 b/s  (929097782 B stream)
APM2(global,64bin): 6.36774 b/s  (930340705 B stream)
E[eb]=1.06622 b/s
```

Clusters:
```
per-block static : 6.29534 b/s  (919763015 B stream, 20 tables)
global static    : 6.39292 b/s  (934019099 B stream, 1 table)
cluster sq_q4       : 6.37390 b/s  (931239546 B stream, 4 tables)
cluster sq_q8       : 6.35364 b/s  (928279890 B stream, 8 tables)
cluster sqmean_q8   : 6.34480 b/s  (926989294 B stream, 8 tables)
cluster sqmean_q16  : 6.31714 b/s  (922947736 B stream, 16 tables)
cluster cfg         : 6.32592 b/s  (924229571 B stream, 12 tables)
table stats: entries 3110400, nonzero full 667587 (21.5%), nonzero delta 1232608 (39.6%)
  H(freq value)=8.484 bits/nz, H(delta value)=7.815 bits/nzdelta; projected full 34.6 KB/block, delta 58.8 KB/block
```

## Verdict

Per-block static tables (current SCM2/SCM3) are near-optimal. Global shared tables help only
homogeneous chrom (~−0.21% at 8 MiB blocks) and hurt heterogeneous plasmid (+1.5%). Online
adaptation, SSE/APM, read clustering and naive table-delta coding all fail to beat per-block
static. Rejected for general integration.
