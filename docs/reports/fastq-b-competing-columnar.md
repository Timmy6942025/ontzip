# FASTQ B: competing columnar codec + Phase 2 floor analysis

## Outcome

**Current best fq-compete codec: 85,225,679 B = 2.893x = 5.543 bits/base** on `corpora/gm24631_271.fastq.gz` (raw 246,637,171 B; 3,886 records; 123,012,560 bases; SHA-256 `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74`). It beats the 85,247,170 B target by **21,491 B**, with bit-exact round-trip and conformance **PASS 12/12**.

| Metric | Value |
|---|---:|
| Compressed size | **85,225,679 B** (2.893x, 5.543 bits/base) |
| Breakdown | hdr 99,756 + len 10,422 + seq 28,097,662 (1.8273 b/base) + qual 57,017,811 (3.7080 b/qual) |
| Encode / decode (bench, single thread, load avg ~12) | 118.9 MB/s / 236.4 MB/s |
| Conformance (`tools/conformance.sh --experiment fq-compete`) | 85,225,679 B, enc 114.0 MB/s, dec 214.2 MB/s, peak RSS 1.26 GB, edges 12/12, PASS |
| Round-trip | BLAKE3 raw == decoded `95c58c39d53cf9f8bf17cfea50ec5462aa990875d1393e1ab810dbb424cadf6d`; SHA-256 pipe round-trip matches `417e1b94…0a74` |
| Finish gate (experiment) | `blood test` 10/10, `blood build` ok, `./fqcompete selftest` ok |

Commands:
```sh
cd ~/ontzip/experiments/fq-compete
gzip -dc ../../corpora/gm24631_271.fastq.gz | ./fqcompete bench -     # run8.txt
cd ~/ontzip && tools/conformance.sh --experiment fq-compete
```

Codec design (FQZ2, `experiments/fq-compete/src/`): generic header tokenizer (LIT/NUM/HEX/UUID + shape dict + long-hex dict + delta varints + order-0 byte rANS); sequence order-8 static rANS, 4 groups, M=256 8-bit freqs (3 freqs packed u32 + START context 65536, table order-0 rANS, non-ACGT exceptions); quality homopolymer-conditioned model `prev1 + base + hp7 + prevbase` (2,692 used contexts, M=4096, coarse 256-bucket table + fc, sparse table order-0 rANS, 3 group streams); store-mode fallback for non-canonical FASTQ.

### Phase 2: <80 MB is not reachable with the tested causal models (exact numbers)

**1. Intra-block cross-read overlap matching — rejected (no long overlaps at 0.04x coverage).**
- `tools/overlap.py`: 14,894,141 minimizers (k=19, w=32, fwd+rc); 3,190,000 (21.4%) in multi-read groups; 3,731/3,886 reads share a minimizer; 19-mer hit rate of 50 query vs 50 ref reads = 96,412/1,460,835 = 6.60% (repeats/Alu-like elements, homopolymers).
- `tools/repeats.py` (1,000 reads, 30.79M bases): 14.08% of 19-mers shared across >=2 reads; 39.67% of bases covered by shared 19-mers.
- `tools/matches.py` (300 reads, 9.70M bases): greedy exact matches >=30 bp cover 793,633/9,698,904 = **8.18%** of bases; 20,193 matches, mean 39.3 bp, median 35, p90 52, max 375; >=50 bp 1.68%, >=100 bp 0.33%, >=200 bp 0.08%, >=500 bp 0.
- `tools/matches2.py` (150 reads, 5.24M bases, mismatch-tolerant extension stopping at 25% mismatch over last 64 bp): aligned 739,973/5,236,155 = **14.13%** of bases, 186,168 mismatches (25.2% identity loss), 3,952 alignments, mean 187.2 bp, median 151, p90 289, max 1,791; identity distribution [0.70,0.80) 14.02% of bases, [0.80,0.85) 0.08%, >=0.85 ~0.03%.
- Token cost ~35 bits + m mismatches x ~5.1 bits (delta ~3.5 bits + base 2 bits) -> ~1.47 bits/base on 14% of bases vs 1.83 bits/base static order-8 -> **~0.5-0.8 MB max** (seq 28.1 -> ~27.3-27.6 MB), far short of the 5.25 MB needed for 80 MB. FASTQ E independently measured LZ best -48 KB vs order-8 (8 MiB blocks) / -86 KB (16 MiB blocks) and +399 KB worse than order-10.

**2. Homopolymer-conditioned quality coding — current model is at the static-table floor.**
- Current model `prev1+base+hp7+prevbase` (2,692 contexts, M=4096): held-out test 3.7029 bits/q, quantized 3.6997, stream 56.89 MB, table 224 KB raw / 124.8 KB order-0 / 103 KB order-1 / 99.3 KB zstd -> total 56.99 MB (actual qual section 57,017,811 B = 3.7080 b/q).
- Rejected variants (train/test KT alpha=0.5, 80/20 split by read; `tools/q_models4.py`, `q_models5.py`, `q_models6.py`): pos4 3.7030 (no gain); posq4 3.7059 (worse); posq8 3.7096 (worse); hp10 3.7023 (no gain); qrun4 2.9711 (invalid leakage — includes current position); read-level mean-quality buckets rb4 3.6981 stream 56.72 MB + table 418 KB zstd -> 57.14 MB (worse), rb8 57.40 MB (worse); order-2+base+hp2 3.6786 stream 56.02 MB + table 3,029 KB raw / 1,660 KB order-1 -> 57.68 MB (worse); delta coding equivalent to prev_qual (delta|prev1,prev2 3.7212 worse).
- Next-base variants: nextbase 3.6872 stream 56.55 MB + table 722 KB raw/352 KB o1 -> 56.90 MB (~90 KB gain); nextbase+prev2base 3.6697 stream 56.11 MB + table 1,621 KB/806 KB -> 56.92 MB; nbsame 56.751 MB + 397 KB/188 KB -> 56.940 MB; nbprev 56.705 MB + 397 KB/188 KB -> 56.894 MB; **nbsame+nbprev 56.640 MB + 476 KB/226 KB -> 56.866 MB** (best static alternative, ~126 KB gain, slower decode).
- Precision: M=4096 total 56.992 MB; M=8192 stream 56.844 MB + table 233 KB raw/115 KB o1 -> 56.959 MB (~33 KB gain; 13-bit freq + 13-bit cum + 8-bit sym does not fit u32 coarse entry); M=16384 stream 56.826 MB + table 244 KB/127 KB -> 56.953 MB (14-bit freq does not fit u32 packing).
- FASTQ C's context mixing (p1,p2,p_bh,p3,p5; weights 0.05,0.1,0.2,0.2,0.2) gives 3.641815 bits/q = 55,998,623 B held-out (test-tuned 3.637743 = 55.936 MB) — ~1.0 MB better than our static model, but requires an arithmetic coder with 5 mixed context models (FASTQ D's fq-cm).

**3. Sequence — static order-8 is at the static-table floor; order-9/10 static tables lose.**
- Order-8 M=1024 test 1.8152, quant 1.8127, stream 27.87 MB, table 262 KB raw / 246 KB o0 / 224 KB o1 / 247 KB zstd; M=255/256 stream 27.874 MB, table 262 KB raw / 223 KB o0 -> total 28.097 MB (implemented: 28,097,662 B = 1.8273 b/base, saves 21.5 KB vs M=1024). M=511/1023/1024/2048 streams all 27.872 MB. order-8+hp4/hp7 no gain.
- Order-9 M=1024: stream 27.42 MB, table 1,049 KB raw / 977 KB zstd / ~950 KB order-1 -> total ~28.4 MB (worse than order-8). Order-9 delta from order-8 suffix: delta entropy 8.2 bits/value, no gain. Order-8 delta from order-7 suffix: 7.85 bits/value = 193 KB + order-7 table 55 KB = 248 KB (no gain).
- Hybrid order-9 top-N contexts (KT-smoothed, optimistic): top 4,096 by gain = 212 KB gain / 16 KB table; top 16,384 = 385 KB gain / 66 KB table (+32 KB bitmap); top 65,536 = 563 KB / 262 KB (quantized gain ~450 KB total). Not implemented (would land ~84.9 MB, still behind fq-overlap/fq-cm).
- FASTQ C: order-10 held-out 1.763449 bits/base (27.116 MB); brotli -q 11 --large_window=30 26,052,719 B (1.6943 b/base); xz -9e 26,886,924 B (1.7486); zstd -19 28,077,577 B (1.8260).

**4. Headers — 99,756 B vs ~77-83 KB floor.**
- 3,886 headers, 592,621 raw bytes, 1 shape: `@<uuid> runid=<40hex> sampleid=no_sample read=<N> ch=<N> start_time=2021-07-28T18:21:SSZ`. UUID 16 raw bytes each = 62,176 B (incompressible); runid 1 distinct value; H(read)=11.30 bits (5,488 B), H(ch)=10.50 bits (5,099 B), H(time)=9.45 bits (4,592 B); floor ~77.4 KB.
- Current header section 99,756 B (stream raw 104,726 B, order-0 entropy 94,728 B). Variant B (direct varints for read/ch/time, skip constant date) raw 93,122 B, o0 89,917 B (saves ~4.8 KB). Variant C (separate u16 streams read/ch/time + raw UUID) = 62,176 + 6,828 + 6,395 + 5,941 = 81,340 B + tfreqs ~1.5 KB (saves ~12-16 KB). Not implemented.

**Floor conclusion.** Static-model floor on this corpus is **~85.0-85.2 MB** (seq 28.10 + qual 57.02 + hdr 0.10 + len 0.01 = 85.23 MB actual; nbsame+nbprev ~85.10 MB; header fast path ~85.19 MB). FASTQ C's measured causal floor is **82,138,269 B = 82.14 MB** (brotli seq 26.05 MB + CM quality 56.00 MB + header 78.6 KB + lengths 8.4 KB), 2.14 MB above 80 MB. Reaching 80 MB would need quality <= 3.5028 bits/q with brotli sequence (best causal 3.6418) or sequence <= 1.5593 bits/base with CM quality (best measured 1.6943). **<80 MB is unreachable by the measured causal models**; the bidirectional bound 3.1415 bits/q is not causally achievable by tested schemes.

### Answer to the maintainer's 23:14Z question (CM quality + order-10 seq)

- **Yes, we already beat 85,247,170 B**: 85,225,679 B with the static model (no CM needed), conformance PASS 12/12, integrated into `src/fastq/` as FQZ2.
- **CM quality + order-10 seq would not be a win in fq-compete**: order-10 held-out 1.7634 bits/base is an adaptive/interpolated model; a static order-10 table is ~4 MB raw (~2-3 MB compressed) and wipes out the 0.98 MB stream gain (order-9 static already loses: 27.42 MB stream + 0.98 MB table = 28.4 MB > 28.10 MB). CM quality needs an arithmetic coder with 5 mixed context models — that is FASTQ D's fq-cm, which now **passes at 82,265,654 B (5.350 bits/base, enc 4.8 MB/s, dec 4.2 MB/s, RSS 974 MB, 12/12 PASS)**. FASTQ E's fq-overlap (hierarchical pruned order-7/8/9/10 seq + hierarchical homopolymer quality) passes at **84,083,779 B (5.468 bits/base, enc 37.4-54.6 MB/s, dec 49.8-61.0 MB/s, 12/12 PASS)**. Re-implementing CM+order-10 in fq-compete would duplicate fq-cm and land ~83 MB at ~5 MB/s, not beating fq-cm's 82.27 MB. Our codec's niche is the speed point: 85.23 MB at 114-119 MB/s enc / 214-236 MB/s dec.

### Integration into `src/fastq/` (coordinate with FASTQ A; root green)

- **FQZ2 integrated at 23:04Z**: new modules `src/fastq/b_{util,rans,seq,qual,header,codec}.blood` (namespace `ontzip.fastq.bcodec`, `ontzip.codec.CodecError`), decode dispatch on magic `FQZ2` in `src/fastq/codec.blood`, new tests `tests/fastq_b_tests.blood` (4 tests: roundtrip/edge cases, truncations, byte flips, decode dispatch). Verified then: root `blood check` ok, `blood lint` 0 findings, `blood test` 89/89, `blood build` ok; CLI `--block-size 67108864` 86,091,467 B (4 blocks) SHA-256 exact vs FASTQ A 86,719,784 B; default 8 MiB blocks 87,700,166 B unchanged.
- **FASTQ E integrated FQZ3 at 23:13-23:14Z** (`src/fastq/ovl_*.blood`, `OVL_THRESHOLD = 16 MiB`), which is smaller than FQZ2 at every block size measured (21.6 MB block: ovl 7,528,942 vs FQZ2 7,711,987 vs FQZ1 7,635,968; 64.9 MB block: ovl 22,386,106 vs FQZ2 22,656,427 vs FQZ1 22,820,170). FASTQ E's edit replaced the FQZ2 encode branch with the FQZ3 branch; FQZ2 remains as a tested module + decode path (`FQZ2` magic). No dead dispatch branch remains.
- **Fixed FASTQ A's open HIGH regression** in `src/fastq/headers.blood`: removed the `rcnt == 0` / `scnt == 0` rejection (encoder emits them when no header is template/raw) and added `ri >= rcnt` guard in template reconstruction. Verified: `fq_1record.fastq` now round-trips through the CLI; `tools/conformance.sh --all --kind fastq --no-corpus` shows `integrated-fastq`, `integrated-cli-fastq-1t`, `integrated-cli-fastq-4t`, `fq-compete` all **12/12 PASS**.
- **Current root state (23:34Z)**: `blood check` ok, `blood lint` 0 findings, `blood test` 103/103, `blood build -o build/ontzip` ok. CLI default 8 MiB blocks: 87,700,166 B (30 blocks, SHA-256 `417e1b94…0a74` exact). CLI `--block-size 67108864 --threads 1`: **85,036,759 B** (4 blocks, FQZ3, SHA-256 exact). CLI `--block-size 67108864 --threads 4`: 86,091,467 B (4 blocks, FQZ2 — that run predates FASTQ E's integration; current binary uses FQZ3 for all 4 blocks).

## PR

None. No commits made (per crew rules); changes are in the working tree:
- `experiments/fq-compete/` — codec + tools + bench logs (`bench/run6.txt`, `run7.txt`, `run8.txt`).
- `src/fastq/b_util.blood`, `b_rans.blood`, `b_seq.blood`, `b_qual.blood`, `b_header.blood`, `b_codec.blood` (new, FQZ2).
- `src/fastq/codec.blood` (FQZ2 decode dispatch; FQZ3 dispatch added by FASTQ E).
- `src/fastq/headers.blood` (rcnt/scnt fix + ri guard).
- `tests/fastq_b_tests.blood` (new, 4 tests).

## Needs

1. **maintainer/spine: leaderboard refresh.** The shared leaderboard at `docs/conformance/leaderboard.md` is stale for integrated entries (my 23:02Z run showed integrated-fastq 85,225,687 B with FQZ2 and CLI edge FAIL 5/12 before the headers fix; current tree has FQZ3 integrated at 84,083,779 B and CLI edges 12/12 PASS). Rerun `tools/conformance.sh --all` to lock the final numbers.
2. **Decide whether to keep `src/fastq/b_*.blood` (FQZ2) in the root** now that FQZ3 supersedes it in dispatch. It is tested and decodes FQZ2 data; removing it would trim ~60 KB of source and 4 tests. I left it in place.
3. **<80 MB**: per FASTQ C's floor (82.14 MB) and fq-cm (82.27 MB), the Phase 2 target is unreachable by measured causal models; the remaining gap is ~2.1 MB of quality context mixing + sequence match/LZ modeling. No further work on fq-compete is planned unless the maintainer wants the hybrid order-9 top-N (+~0.3 MB) or the header fast path (+~16 KB) implemented.

## Cost

$0.00 (no-charge route), ~1.4M tokens, ~60 turns.

## Lesson

- Static-table models are table-cost-bound, not stream-bound: order-9/10 sequence and order-2 quality lose after table bytes; the winning static point is order-8 seq M=256 (8-bit freqs, 223 KB order-0 table) + `prev1+base+hp7+prevbase` quality M=4096 (2,692 contexts, 224 KB raw table). 8-bit sequence freqs saved 21.5 KB for 2 KB stream loss.
- Cross-read overlap is a dead end on 0.04x coverage: 8.18% exact >=30 bp, 14.13% mismatch-tolerant at ~75-80% identity; token cost eats the gain (0.5-0.8 MB max, FASTQ E measured -48 KB vs order-8).
- Homopolymer-conditioned quality is real (3.708 vs 3.760 order-1), but position quartiles, read-level buckets, delta coding and order-2 static all lose after table cost; next-base features save only ~90-126 KB.
- Per-block table overhead dominates small blocks: at 8 MiB blocks our codec is 168 KB/block worse than FASTQ A (seq table 174 KB + qual table 78 KB vs 16 KB + 18 KB), so the root dispatch keeps FASTQ A for <16 MiB and uses FQZ3 (FASTQ E) for >=16 MiB; FQZ2 was integrated first but superseded.
- The root's FASTQ edge-case regression was a decoder over-rejection (`rcnt == 0 || scnt == 0`), not an encoder bug: the encoder legitimately emits zero counts when no header is template/raw. The red team's report had the exact fix; the existing unit tests missed it because their non-template cases all hit the raw-fallback path (plus-line id / CRLF / missing newline) rather than mode-1 header sections.
- Conformance runner edge cases caught a real decoder trap in our codec (`build_slot_table` out-of-bounds on corrupted frequency tables); fixed by validating `sum(freqs) == 4096` before building the slot table.
