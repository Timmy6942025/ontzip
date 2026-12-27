# Track A1 — FQZ5 high-coverage overlap/consensus FASTQ codec

## Outcome

Shipped FQZ5 as `--codec fastq-cons` (alias `fqz5`, container `CODEC_FASTQ` + mode 200, payload magic `FQZ5`) in `~/ontzip`, with tests, experiment package, baselines, and docs. Lossless on both full Wave 2 corpora with SHA-256 round-trip matches.

**Final binary:** `build/ontzip` sha256 `79dc1abdad7cf0f0555a27ed449df4ad8a5e7362326c2843cb42bfe6c038ef13` (3,287,779 B), rebuilt after all source edits. Root gates on the final tree: `blood check` ok, `blood lint` 0 findings, `blood test` 180/180, `blood build -o build/ontzip` ok, `./build/ontzip selftest` 10/10.

### Full-corpus results (4 threads, `--block-size 64M`)

| Corpus | Raw | gzip -9 | zstd -19 | zstd -22 | SPRING | CoLoRd | FQZ3 | **FQZ5** |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `bact_16s_barcode05.fastq` | 1,039,248,644 | 503,139,831 | 401,314,967 | 357,919,194 | 348,765,696 | 310,677,572 | 351,038,892 | **304,824,907** |
| `zymo_gut_200k.fastq.gz` | 711,760,223 | 273,403,797 | 214,795,549 | 209,193,546 | 207,489,536 (FAIL header) | 183,765,527 | 186,081,966 | **168,120,059** |

- **16S:** 304,824,907 B = 4.757 bits/base, 3.409x raw; **1.88% below CoLoRd**, 12.60% below SPRING, 13.16% below FQZ3, 24.04% below zstd -19, 39.42% below gzip -9. Encode 268.97 s (3.86 MB/s raw, RSS 1.43 GB); decode 262.61 s (3.96 MB/s, RSS 1.14 GB). SHA-256 `d8ea3349fd58143fa0d6f8047847685d837f7418d6124c0d1c16841558aabffd` match.
- **Zymo:** 168,120,059 B = 4.234 bits/base, 4.234x raw; **8.51% below CoLoRd**, 18.97% below SPRING, 9.65% below FQZ3, 21.73% below zstd -19, 38.51% below gzip -9. Encode 149.99 s (4.75 MB/s raw, RSS 1.16 GB); decode 131.66 s (5.41 MB/s, RSS 1.08 GB). SHA-256 `4fb5bda6856852b4e374a010e70461509ef4538851c3b6bceb1c488453f8a7e2` match.
- **64 MiB slices:** 16S 20,037,634 B vs CoLoRd 21,609,325 (-7.3%); Zymo 15,958,446 B vs CoLoRd 17,372,882 (-8.1%). Re-verified 16S slice with the final binary: 20,037,634 B, round-trip SHA match.

**Honest gap vs brief:** the 15-35% below-CoLoRd target was **not** reached on full corpora. 16S is 1.88% below CoLoRd (12.60% below SPRING); Zymo is 8.51% below CoLoRd (18.97% below SPRING). The quality stream is the floor: on 16S, quality is ~251 MB of the 305 MB output (~3.9 bits/qual), while DNA is ~50 MB. CoLoRd's 64M breakdown is DNA 4.02 MB / qual 17.11 MB / hdr 0.47 MB; FQZ5 already wins the DNA and header portions, and the remaining gap is the neural/context quality model. R3's neural quality model (3.347 bits/qual on gm24631) could close much of it but runs ~0.4 MB/s and was not integrated.

### Final architecture

- **Container:** `CODEC_FASTQ` + mode 200 (`FASTQ_MODE_CONS`), payload magic `FQZ5`, default block 64 MiB. Non-conforming blocks fall back losslessly to FQZ1/FQZ3/FQZ4 via `encode_into_opts`.
- **Header (`cons_hdr.blood`):** tokenized `key=value` schema with per-column modes (UUID_EQ, UUID_EQ_EXC, UUID, INT, TS, DICT, RAW), packed sequence lengths, UUID bit packing (122 bits for v4, 126 bits for variant-2). UUID packing saved ~0.35 MB on 16S, ~0.05 MB on Zymo.
- **Sequence (`cons_smix.blood`):** raw SMix context-mixing DNA coder: 9 contexts (orders 4, 6, 8, 9, 10, 12, 14, 16 + match), logistic mixer and APM selected by `(node, prev_base, match_length_bucket)`, `SM_LIMIT=4096`, `SM_WSHIFT=11`, APM rate 4 / weight 1/2. Production path is raw-only (`CONS_RAW_ONLY=true`); SMix state is shared sequentially across blocks on encode and decode, cutting full-corpus DNA by ~13 MB on 16S. The contig/diff path (`build_contigs`, `polish_dict`, `encode_seq_sec`) remains for tests/experiments but is disabled.
- **Quality (`cons_qual.blood`):** QMix adaptive bit-tree coder for K<=89 (6-bit tree K<=64, 7-bit otherwise), 8 context models, delta mapping `q=(qraw-p1+K)%K`, reverse-order coding (decode right-to-left), WM=15, AC=0, QHASH_BITS=18, QLIMIT=1024, WSHIFT=14, APM_W=2, APM_RATE=6; fallback to `ovl.encode_qual` for K>89. Reverse-order coding saved ~0.68 MB on 16S, ~0.5 MB on Zymo.

### Commands

```sh
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$PATH"
cd ~/ontzip
blood check && blood lint && blood test && blood build -o build/ontzip && ./build/ontzip selftest

# 16S full corpus
/usr/bin/time -l ./build/ontzip enc --codec fastq-cons --block-size 64M --threads 4 \
  corpora/wave2/bact_16s_barcode05.fastq /tmp/16s.ontz
/usr/bin/time -l ./build/ontzip dec /tmp/16s.ontz /tmp/16s.out
sha256sum corpora/wave2/bact_16s_barcode05.fastq /tmp/16s.out

# Zymo full corpus (gzip input must be piped; CLI does not auto-gunzip)
/usr/bin/time -l sh -c 'gzip -dc corpora/wave2/zymo_gut_200k.fastq.gz | \
  ./build/ontzip enc --codec fastq-cons --block-size 64M --threads 4 - /tmp/zymo.ontz'
/usr/bin/time -l ./build/ontzip dec /tmp/zymo.ontz /tmp/zymo.out
sha256sum /tmp/zymo.out
```

### Files

- New codec: `src/fastq/cons_codec.blood`, `src/fastq/cons_hdr.blood`, `src/fastq/cons_seq.blood`, `src/fastq/cons_qual.blood`, `src/fastq/cons_smix.blood`.
- Tests: `tests/fastq_cons_tests.blood` (4 tests; all pass).
- Shared additive edits: `src/fastq/codec.blood`, `src/codec.blood`, `src/container.blood`, `src/io.blood` (state variants `encode_block_cons_state`, `decode_block_slice_dict_state`, `decode_block_slice_hw_dict_state`; shared SMix sequential raw-only encode/decode; adaptive stride code remains but is skipped when `CONS_RAW_ONLY`).
- Experiment package: `experiments/fq-cons/package.blood`, `README.md`, `results.md`, `tools/breakdown.py`.
- No commits made; all changes are in the working tree.

### Rejected / negative experiments

- **Contig + diff coding** (`build_contigs` + `polish_dict` + event stream): 64M slices 20.57 MB (16S) / 16.93 MB (Zymo) with support>=2, worse than raw SMix (20.14 MB / 16.03 MB) and much slower. Support filtering to >=80 collapsed to one contig and raw SMix won.
- **Global dict sampling** stride 4 / stride 2 on 256M 16S: 81.80 MB / 81.28 MB vs local raw 4x20.14 = 80.55 MB; sampling diluted coverage and increased raw.
- **Priming SMix with dict contigs** (support 2 / 10): 16S 20.45 MB / 20.36 MB vs 20.14 MB raw; Zymo 16.90 MB / 16.66 MB vs 16.03 MB raw. Priming hurt.
- **Reverse-complement normalization** before SMix: 16S 20.18 MB vs 20.16 MB, Zymo 16.13 MB vs 16.07 MB; worse.
- **Extra SMix contexts order 5/7:** 16S 20.15 MB vs 20.14 MB; worse.
- **Read sorting** by first 24 bases: 16S 20.10 MB vs 20.14 MB (-38 KB) but permutation cost ~56 KB/block; not worth it.
- **Quality model:** extra contexts/order3/APM2/two-layer mixer gave only 0.002-0.003 bits/qual; frequency-rank mapping hurt (3.9452 vs 3.9108); skip conditioning on k/prev_op hurt; dedicated same-quality flag hurt (3.9228 vs 3.9108).
- **Kept:** reverse-order quality coding (16S 3.9108 -> 3.9003 bits/qual, Zymo 3.8205 -> 3.8081); SMix tuning `SM_LIMIT=4096` (vs 16384), match-bucket mixer/APM context, `WSHIFT=11` (vs 14), APM rate 4 / weight 1/2.

## PR

None. Per brief, no commits, no PR; changes are left uncommitted in `~/ontzip` for the maintainer to commit.

## Needs

- **E1 (conformance/redteam):** notified with final binary sha `79dc1abdad7cf0f0555a27ed449df4ad8a5e7362326c2843cb42bfe6c038ef13` and full-corpus timings; E1 needs to re-run the `fastq-cons` conformance and redteam rows against this build (earlier 02:05 build passed 18/18 edges and redteam 0 traps, but the final shared-state/raw-only changes need a re-run).
- **maintainer:** commit the working-tree changes (including the new `cons_*.blood` files, `tests/fastq_cons_tests.blood`, `experiments/fq-cons/`, and shared additive edits). Note other threads are editing shared root files; `build/ontzip` sha may change if rebuilt again, though FQZ5 behavior is verified on the 64M slice with the current binary.
- **Optional follow-up:** integrate R3's neural quality model or a stronger quality coder to approach the 15% target; the DNA/header side is already below CoLoRd.

## Cost

- Local CPU only; no external spend.
- Full-corpus FQZ5 runs: 16S encode 268.97 s / decode 262.61 s (4T); Zymo encode 149.99 s / decode 131.66 s (4T). Peak RSS 1.43 GB encode / 1.14 GB decode (16S), 1.16 GB / 1.08 GB (Zymo).
- Baselines (gzip -9, zstd -19/-22, SPRING, CoLoRd, FQZ3) were measured on the exact same corpora; SPRING on Zymo failed its header check.
- Scratch `/tmp/a1` (~9.9 GB) cleaned; workspace `~/ontzip` is 3.4 GB (under the 4.8 GB cap).

## Lesson

- On high-coverage ONT FASTQ, a strong raw context-mixing DNA coder (SMix) beats explicit contig/diff consensus coding once support filtering and dictionary overhead are counted; sharing SMix state across blocks is worth ~13 MB on 16S for free.
- The quality stream dominates the compressed size (~3.9 bits/qual, ~82% of 16S output). DNA/header wins cannot reach a 15% total gap without a better quality model; measure section breakdowns before optimizing.
- Reverse-order quality coding and UUID bit packing are cheap, reliable wins; extra quality contexts and frequency-rank mappings were noise or worse.
- Gzip input must be piped (`gzip -dc ... | ontzip enc ... -`); the CLI does not auto-gunzip `.gz`.
