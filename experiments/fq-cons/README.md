# FQZ5 high-coverage FASTQ codec experiments

FQZ5 is the `--codec fastq-cons` (alias `fqz5`) codec in the root package. It targets
high-coverage ONT FASTQ (16S amplicon and Zymo gut mock community) and is lossless.

## Final design (shipped in `src/fastq/cons_*.blood`)

- **Container**: `CODEC_FASTQ` + signal mode `FASTQ_MODE_CONS=200`, payload magic `FQZ5`,
  default block size 64 MiB. Payload sections: header, sequence, quality.
- **Header (`cons_hdr.blood`)**: tokenized `key=value` schema with per-column modes
  (UUID_EQ, UUID_EQ_EXC, UUID, INT, TS, DICT, RAW), packed sequence lengths, and
  UUID bit packing (122 bits for v4 UUIDs, 126 bits for any variant-2 UUID).
- **Sequence (`cons_smix.blood`)**: raw SMix context-mixing DNA coder. Nine context
  models (orders 4, 6, 8, 9, 10, 12, 14, 16 + match model), logistic mixer and APM
  selected by `(node, prev_base, match_length_bucket)`, `SM_LIMIT=4096`,
  `SM_WSHIFT=11`, APM rate 4 / weight 1/2. In raw-only mode the SMix state is shared
  across blocks (sequential encode/decode), which cuts full-corpus DNA by ~13 MB on
  16S. A contig/diff path (`build_contigs`, `polish_dict`, `encode_seq_sec`) remains
  in the tree for tests/experiments but `CONS_RAW_ONLY=true` selects raw SMix.
- **Quality (`cons_qual.blood`)**: QMix adaptive bit-tree coder for K<=89 symbols
  (6-bit tree for K<=64, 7-bit otherwise), 8 context models, delta mapping
  `q=(qraw-p1+K)%K`, reverse-order coding (decode right-to-left), WM=15, AC=0,
  QHASH_BITS=18, QLIMIT=1024, WSHIFT=14, APM_W=2, APM_RATE=6; fallback to
  `ovl.encode_qual` for K>89.
- **Fallback**: non-conforming blocks fall back to FQZ1/FQZ3/FQZ4 via
  `encode_into_opts` (lossless).

## Tools

- `tools/breakdown.py <file.ontz>` prints per-block FQZ5 section sizes.

## Reproduce

```sh
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
blood check && blood lint && blood test
blood build -o build/ontzip
./build/ontzip selftest

# 16S full corpus
./build/ontzip enc --codec fastq-cons --block-size 64M --threads 4 \
  corpora/wave2/bact_16s_barcode05.fastq /tmp/16s.ontz
./build/ontzip dec /tmp/16s.ontz /tmp/16s.out

# Zymo full corpus (gzip input is piped; CLI does not auto-gunzip)
gzip -dc corpora/wave2/zymo_gut_200k.fastq.gz | \
  ./build/ontzip enc --codec fastq-cons --block-size 64M --threads 4 - /tmp/zymo.ontz
./build/ontzip dec /tmp/zymo.ontz /tmp/zymo.out
```

See `results.md` for measured sizes, baselines, and rejected experiments.
