# FASTQ E: intra-block cross-read overlap matching + homopolymer-conditioned quality

## Outcome

Delivered a working Blood FASTQ codec in `experiments/fq-overlap/` (package `fq-overlap`, entry `fqoverlap.main`, binary `bench/fq-overlap`) and integrated it into `src/fastq/` as format **FQZ3** (namespace `ontzip.fastq.ovl`), dispatched for blocks >= 16 MiB.

**Result on `corpora/gm24631_271.fastq.gz` (raw 246,637,171 B; 3,886 records; 123,012,560 bases; SHA-256 `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74`):**

| Metric | Value |
|---|---:|
| Compressed size | **84,083,779 B** |
| Ratio / bits per base | **2.93x / 5.468 bits/base** |
| Breakdown | hdr 99,756 + len 10,422 + seq 27,363,137 (1.7795 b/base) + qual 56,610,436 (3.6816 b/qual) |
| Encode / decode (bench, single thread) | 54.6 MB/s / 61.0 MB/s |
| Peak RSS (in-memory full corpus) | 1,592,901,632 B |
| Round-trip | BLAKE3 raw == decoded; SHA-256 pipe round-trip matches `417e1b94…0a74` |
| Conformance | **PASS, 12/12 edge cases** (`tools/conformance.sh --experiment fq-overlap`) |

**Comparison:** beats the 85,247,170 B target by **1,163,391 B (1.37%)**, current fq-compete (85,894,954 B) by 1,811,175 B, and FASTQ A (86,179,820 B) by 2,096,041 B (2.43%). vs zstd -19 (98,851,859 B) −14.9%; vs gzip -9 (111,431,629 B) −24.5%. The 85,247,170 B target came from an earlier fq-compete `qual.blood`; the current fq-compete binary produces 85,894,954 B.

**Honest verdict on the two assigned ideas:**
1. **Intra-block cross-read overlap matching: rejected as a compression win.** The corpus is 0.04x human coverage with no meaningful long-read overlaps; matches are short low-complexity repeats that the order-8 sequence model already codes at ~1.17 bits/base. Best LZ result is −48,151 B vs order-8 (8 MiB blocks, k=15, w=10, min 32, ≤1 mismatch) and −86,283 B at 16 MiB blocks, but **+399,479 B worse than order-10** (8 MiB) / +408,072 B worse (16 MiB). Not implemented in the codec.
2. **Homopolymer-conditioned quality coding: real gain, implemented.** Best hierarchical pruned model `B2=(prev1*5+base)*7+hp7 -> d2 -> prev_base -> qrp4 -> next_base` (M=4096, cost 384 bits/context, field-conditioned rANS table coder) gives qual 56,610,436 B = 3.6816 bits/qual including tables/bitmaps (data stream 3.6597 b/q), vs order-1 3.75981 b/q and order-2+base+hp7 3.64054 b/q (which loses after its 2.48 MB table). Sequence uses a hierarchical pruned order-7 base + selected order-8/9/10 model (M=256, cost 32 bits/context) giving 27,363,137 B = 1.7795 b/base.

### Overlap analysis (exact numbers)

Tool: `experiments/fq-overlap/tools/overlap_scan.c` (compiled `tools/overlap_scan`), reads FASTQ stdin, minimizer index of forward strands per block, queries forward+RC, exact/mismatch extension (max 4 mismatches, 5% rate), greedy non-overlap selection, exact order-8/order-10 conditional costs (full-corpus model, alpha=0.5) + concrete token cost (flag+strand+ref_read_idx+ref_pos+gamma(len)+mm count+mm positions). Logs in `experiments/fq-overlap/results/overlap_*.txt`.

Command: `gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-overlap/tools/overlap_scan 15 10 8388608 32 1 > results/overlap_k15_w10_b8M.txt`

| Config | Matches | Match bases | % bases | Mismatch rate | Max match | Δ vs order-8 | Δ vs order-10 |
|---|---:|---:|---:|---:|---:|---:|---:|
| k=15, w=10, 8 MiB, min 32, mm≤1 | 142,850 | 8,314,717 | 6.76% | 3.70% | 1,255 | **−48,151 B** | **+399,479 B** |
| k=19, w=10, 8 MiB, min 32, mm≤1 | 143,629 | 8,345,717 | 6.78% | 3.70% | 936 | −45,939 B | +402,442 B |
| k=15, w=10, 16 MiB, min 32, mm≤1 | 158,095 | 9,312,011 | 7.57% | 3.70% | 1,034 | −86,283 B | +408,072 B |
| k=15, w=10, 8 MiB, min 32, exact only | 162,423 | 7,463,614 | 6.07% | 0% | 860 | +7,075 B | +430,753 B |
| k=15, w=10, 8 MiB, min 128, mm≤1 | 1,786 | 468,223 | 0.38% | 1.53% | 1,034 | −50,480 B | −12,841 B |

Length histogram (k=15, 8 MiB, mm≤1): 32–63 bp: 108,457 matches / 4,873,727 bases; 64–127: 28,496 / 2,364,355; 128–255: 5,309 / 872,831; 256–511: 542 / 173,530; 512–1023: 45 / 29,019; 1024+: **1 match / 1,255 bases**. Only 19 reads have a match ≥512 bp; 1 read ≥1024 bp. Forward 78,642 matches / 4,607,208 bases; RC 64,208 / 3,707,509. 3,746/3,886 reads have a shared seed; 3,020 have a match.

Why rejected: order-8 all-bases cost 222,981,776 bits (27,872,722 B); order-10 210,829,447 bits (26,353,681 B). LZ total8 = 222,596,569 bits (27,824,571 B) → −48,151 B; LZ total10 = 214,025,280 bits (26,753,160 B) → +399,479 B. The matched bases cost 9,700,837 bits under order-8 vs 9,315,629 bits for tokens (only 385,208 bits saved), while the literal cost rises because matched bases are removed from the order-8 stream. At min_match=128 the LZ win vs order-8 is −50,480 B and vs order-10 −12,841 B, still negligible (<0.06% of total) and not worth the decoder complexity. FASTQ C independently found the same 0.04x coverage / dictionary-loss result.

### Quality model analysis (exact numbers)

Tools: `tools/analyze_qual*.py`; logs `results/qual_models.log`, `qual_models2.log`, `qual_hier.log`, `qual_prune.log`, `qual_final_models*.log`, `table_analysis.log`.

Full-corpus empirical H (bits/qual, 123,012,560 quals, K=89 symbols ASCII 34..123):
- order-1: 3.75981; order-1+base: 3.73264; order-1+base+hp7: **3.70656**; order-1+base+hp7+prevbase: 3.69500; order-1+base+hp7+d2: 3.67596; order-2: 3.71014; order-2+base: 3.67816; order-2+base+hp7: **3.64054** (but table 2,482.5 KB raw → net worse).
- Rejected: position quartile `posq` (order-1+base+hp7+posq 3.70514, table +317 KB → net worse); `near_end` (3.70628); `p2b4` (3.70611); non-causal `qrun6` (2.97059 — bogus, includes current symbol; rejected); causal `qrun_prev` helps.
- Bug found and fixed: `qrp4` initially had 5 values causing context collisions; redefined as 4 buckets (run≤1→0, ==2→1, ==3→2, ≥4→3).

Best hierarchical pruned model (implemented): base `B2=(prev1*5+base)*7+hp7` (3,150 contexts) → `C2=B2*9+d2` (28,350) → `C3=C2*5+prev_base` (141,750) → `C4=C3*4+qrp4` (567,000) → `C5=C4*5+next_base` (2,835,000); M=4096, cost=384 bits/context, greedy marginal-KL quantization, sparse table layout A (varint npres, per present sym 1 B delta + varint freq), field-conditioned order-0 rANS table coder (4 field types: npres varint, delta, freq first, freq cont). Analysis prediction: data 56.279 MB (3.66005 b/q), tbl_hf 310.9 KB, bm 3.5 KB → total_hf 56.603 MB. Actual: qual section 56,610,436 B = streams 56,280,906 + tbl_comp 320,197 + bm_comp 6,648 + 2,685 B headers/coder tables; 3.6816 b/qual. Table coder analysis (`table_analysis.log`): layout A M=2048 B+prevbase+d2 raw 1,075.3 KB, h0 591.8 KB, h_field 479.1 KB, zstd 459.3 KB; layout B slightly better h_field_cls but layout A chosen for simpler decode.

### Sequence model analysis (exact numbers)

Tools: `tools/analyze_seq*.py`; logs `results/seq_models.log`, `seq_hier.log`, `seq_final_models.log`.
- order-8 H 1.812931 b/base (27,876,663 B); order-9 1.769787 (27,213,246 B); order-10 1.714212 (26,358,707 B).
- Hierarchical pruned: base order-7 all 16,384 tables + selected order-8/9/10 contexts (gain > cost), M=256 (8-bit freqs, 3 B/table), cost=32 bits/ctx: data 26.966 MB (1.753712 b/base), tbl_h0 325.1 KB, bm_h0 62.1 KB → total 27.363 MB; selected {8: 20,938, 9: 36,663, 10: 49,258}. M=256 cost=48: 27.376 MB; M=512 cost=32: 27.466 MB; order-11 M=512 cost=48: 27.313 MB (only ~50 KB better, needs 16–32 MB lookup; not implemented). Actual seq section: 27,363,137 B = streams 26,964,078 + tbl_comp 334,133 + bm_comp 63,869 + 1,057 B headers; 1.7795 b/base.

### Codec implementation and format (FQZ3)

Container: magic `FQZ3`, mode 0 columnar / mode 1 raw store fallback, varint raw_len, nrec, n_bases, hdr_len, len_len, seq_len, qual_len, then sections. Header codec and length section kept from fq-compete (99,756 B / 10,422 B). Sequence: hierarchical pruned order-7..10 model, 4 group rANS streams (reads r%4), bitmap+table bytes compressed with order-0 rANS, exceptions preserved. Quality: hierarchical pruned B2→C2→C3→C4→C5 model, 5 group rANS streams (reads r%5), bitmaps compressed with order-0 rANS, field-conditioned table coder, sparse hash map + dense u16 idx arrays, reciprocal-multiply encode, coarse 64-bucket table + short linear scan decode.

Speed optimizations measured: quality decode 5,193 ms → 2,709 ms (coarse table, u16 idx, reciprocal encode); total decode 6,790 ms → 4,038 ms; encode 6,626 ms → 4,517 ms (combined 4 count passes into one pass with 4 sparse maps, combined qrp+base_counts pass, reciprocal encode for seq/qual). Phase breakdown (`parts`): encode_ms=4,539, seq_ms=1,240, seqmap_ms=92, qual_ms=2,709, recon_ms=37, total_dec_ms=4,080.

### Integration into `src/fastq/`

Added files (namespace `ontzip.fastq.ovl`): `src/fastq/ovl_codec.blood`, `ovl_header.blood`, `ovl_logtab.blood`, `ovl_qual.blood`, `ovl_rans.blood`, `ovl_seq.blood`, `ovl_util.blood`. Modified `src/fastq/codec.blood`: `OVL_THRESHOLD = 16_777_216`; `encode_into_opts` dispatches to `ontzip.fastq.ovl.encode_into` for blocks ≥ 16 MiB (replacing the old FQZ2 bcodec dispatch); `decode_into` dispatches on magic `FQZ3` (FQZ2 decode retained for compatibility). Added `tests/fastq_ovl_tests.blood` (roundtrip/edge cases, truncation/flip clean failures, decode dispatch, large-block encode dispatch).

Root verification (`results/root_integration.log`):
- `blood check` ok; `blood lint` **0 findings**; `blood test` **103/103**; `blood build ontzip.main -o build/ontzip` ok; `./build/ontzip selftest` 9/9.
- Root bench 8M blocks (FASTQ A, unchanged): 87,700,166 B, enc 154.6 / dec 343.5 MB/s, round_trip OK.
- Root bench 16M blocks (now FQZ3): **86,521,250 B** (was 87,277,203 B; −755,953 B), enc 45.4 / dec 68.2 MB/s, round_trip OK.
- Root bench 64M blocks (now FQZ3): **85,036,759 B** (was 86,091,467 B; −1,054,708 B), enc 49.6 / dec 61.7 MB/s, round_trip OK.
- Streaming pipe SHA-256 at 8M and 64M both match `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74`.
- Corruption fuzz: 200 KB and 1.5 MB blocks, 280/281 truncations + 250 bit flips + garbage each → 0 traps (all clean exit 0/1); root container 16M-block fuzz (truncations + 60 flips) → 0 traps.

Why 16 MiB threshold: measured on record-aligned blocks, FQZ3 loses at 8 MiB (87,830,174 B vs FASTQ A 87,707,343 B codec bytes, +122,831 B) but wins at 16 MiB (86,510,737 vs 87,277,203 B), 32 MiB (85,675,767 vs 86,969,362 B), 48 MiB (85,256,938 vs 86,400,964 B), 64 MiB (85,036,455 vs 86,091,467 B). FQZ3 is also slower (54/61 MB/s vs 154/343 MB/s) and higher RSS at 8 MiB (77 MB vs ~64 MB target), so keeping FASTQ A for the default 8 MiB streaming path preserves the <64 MB / 300+ MB/s streaming behavior.

### Rejected experiments (recorded)

- Overlap/LZ matching: rejected (see table above; −48 KB vs order-8, +399 KB vs order-10; no long-read overlaps).
- Full order-9/order-10 sequence tables: lose after table cost (order-9 net +314 KB vs order-8; order-10 net +89 KB vs order-9 at 4 B/ctx; hierarchical pruned wins).
- Full order-2 quality model: order-2+base+hp7 3.64054 b/q but 2.48 MB raw table → net worse than hierarchical pruned.
- Position quartile `posq`, `near_end`, `p2b4`, non-causal `qrun6`: rejected (bogus or net worse).
- 5-value `qrp4` bug: fixed to 4 buckets.
- Naive floor+min1+adjust-argmax quantization: worse than greedy marginal-KL quantization (measured on B2 at M=2048, 2,097 used contexts: naive ql 0.01313 vs greedy ql 0.01264 bits/qual).
- 16-bit counts / dense level-2/3 arrays: rejected for memory; sparse hash map + u16 idx chosen.
- `sc_clear` and unused `pmask`: removed after lint.

### Commands

```sh
cd ~/ontzip/experiments/fq-overlap
export PATH="$HOME/.blood/bin:$PATH"
blood check && blood lint && blood test && blood build fqoverlap.main -o bench/fq-overlap
cd ~/ontzip
gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-overlap/bench/fq-overlap bench -
gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-overlap/bench/fq-overlap parts -
gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-overlap/bench/fq-overlap encode | experiments/fq-overlap/bench/fq-overlap decode | shasum -a 256
tools/conformance.sh --experiment fq-overlap
# root integration
export PATH="$HOME/.blood/bin:$PATH"
blood check && blood lint && blood test && blood build ontzip.main -o build/ontzip
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 8M -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 16M -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip bench --codec fastq --block-size 64M -
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip enc --codec fastq --block-size 64M - - | ./build/ontzip dec - - | shasum -a 256
```

### Files left

- Experiment: `experiments/fq-overlap/` (src, tests, tools, results logs, bench binary; 948 KB).
- Root: `src/fastq/ovl_{codec,header,logtab,qual,rans,seq,util}.blood`, `src/fastq/codec.blood` (dispatch), `tests/fastq_ovl_tests.blood`.
- Report: this file.

## PR

None. No commits were made; all changes are left in the working tree per crew rules (no `gh pr create`, no commits unless brief says so).

## Needs

Nothing blocking. One decision for the maintainer: FQZ3 is integrated for blocks ≥ 16 MiB, not for the default 8 MiB streaming path, because at 8 MiB it is 122,831 B larger than FASTQ A and slower (54/61 vs 154/343 MB/s) with higher RSS (77 MB vs ~64 MB target). If the maintainer wants FQZ3 as the default 8 MiB codec anyway, it is a one-line threshold change (`OVL_THRESHOLD = 8_388_608`), at the cost of +123 KB and lower streaming speed/RSS. Also note the 85,247,170 B baseline is from an earlier fq-compete build; current fq-compete is 85,894,954 B.

## Cost

$0.00 (no-charge route), single thread, ~2.5 h wall, ~30M tokens, ~120 turns. Workspace total 509 MB (<600 MB budget); `experiments/fq-overlap/` 948 KB; no downloads; no decompressed corpus files written to disk.

## Lesson

- On a 0.04x-coverage human FASTQ corpus, cross-read overlap matching is not a compression lever: matches are short low-complexity repeats already coded at ~1.17 bits/base by order-8; LZ saves only ~50–86 KB vs order-8 and loses ~400 KB vs order-10. Measure the empirical overlap rate before building a matcher.
- Homopolymer-conditioned quality coding is a real win when the context hierarchy is pruned by gain-vs-table-cost: `prev1+base+hp7` is the strong base (3.70656 b/q vs order-1 3.75981), and adding `d2`, `prev_base`, `qrp4`, `next_base` hierarchically with M=4096 and a field-conditioned table coder reaches 3.6816 b/qual including tables (56.61 MB). Full order-2+base+hp7 has lower empirical H (3.64054) but loses after its 2.48 MB table.
- Per-block model cost dominates small blocks: the same codec loses 123 KB at 8 MiB but wins 0.76–2.1 MB at 16–64 MiB. Dispatch by block size is the right integration; keep the fast low-RSS codec for 8 MiB streaming.
- Sparse hash maps + dense u16 table-index arrays + coarse 64-bucket decode table + reciprocal-multiply encode cut decode from 6.79 s to 4.04 s and encode from 6.63 s to 4.52 s without changing a byte.
- Corruption hardening needs explicit validation of frequency-table sums, table-count caps, and per-symbol stream bounds; without them, bit flips trap in `build_slot_table`/`decode_qual` and garbage raw_len can OOM. Fuzz truncations, flips, and garbage on both small and 1.5 MB blocks.
