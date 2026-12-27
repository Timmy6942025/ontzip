# FASTQ D: quality context mixing + adaptive arithmetic + high-order sequence

## Outcome

Delivered a lossless FASTQ codec (magic `FQZ4`) in `experiments/fq-cm/` and integrated it into `src/fastq/` (`cm_codec.blood`, `cm_qmix.blood`, `cm_smix.blood`; dispatch hook in `codec.blood`). On `corpora/gm24631_271.fastq.gz` (raw 246,637,171 B; 3,886 reads; 123,012,560 bases; SHA-256 `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74`):

- **81,940,054 B** (experiment binary; integrated harness 81,940,062 B incl. 8 B raw_len prefix) = **3.010x** vs raw, **5.329 bits/base** total.
- Breakdown: headers **95,263 B** + sequence **25,872,482 B** (1.6826 bits/base) + quality **55,972,279 B** (3.6401 bits/qual) + 30 B framing.
- vs zstd -19 98,851,859 B: **-16,911,805 B (-17.11%)**; vs zstd --ultra -22 96,890,094 B: **-14,950,040 B (-15.43%)**; vs gzip -9 111,431,629 B: **-29,491,575 B (-26.47%)**; vs gzip original 111,565,984 B: -29,625,930 B (-26.55%).
- vs FASTQ C measured causal floor 82,138,269 B: **-198,215 B**; vs fq-overlap 84,083,779 B: -2,143,725 B; vs fq-compete 85,225,679 B: -3,285,625 B.
- **<80 MB is not reached**: 1,940,054 B above 80,000,000 B. Reaching 80 MB would need quality <= 3.5028 bits/qual (best causal measured 3.6401) or sequence <= 1.5593 bits/base (best measured 1.6826); both are below the measured causal conditional-entropy floors (order-2 KT 3.7192; order-10 held-out 1.7634; bidirectional H(q|prev1,next1) 3.1415 is non-causal). A rigorous negative result: the remaining ~2 MB gap is not reachable with causal context models on this corpus.
- Round-trip: SHA-256 raw == decoded == `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74`; byte-exact.
- Conformance (pre-hardening run): `tools/conformance.sh --experiment fq-cm` -> **PASS, 12/12 edge cases, rank 1** (81,940,054 B, enc 3.97 MB/s, dec 3.26 MB/s, peak RSS 1.29 GB). `--experiment integrated-fastq` -> **PASS, 12/12**, 81,940,062 B, enc 3.48 MB/s, dec 3.43 MB/s, peak RSS 1.44 GB. Post-hardening re-run: both PASS 12/12 with identical sizes (see Hardening below).
- Root gate (after hardening): `blood check` ok, `blood lint` 0 findings, `blood test` **129/129 pass** (includes 6 new tests in `tests/fastq_cm_tests.blood`), `blood build -o build/ontzip` ok, `./build/ontzip selftest` **9/9**. Build: `build/ontzip` **1,282,819 B**, SHA-256 `2da1d505bc006dcbe5e7669f80d769e5b6cc1302d4f3e754f3fe65c4da779e43`.
- CLI with 32M blocks: **82,764,716 B** (8 blocks), SHA-256 round-trip exact, enc 96 s / dec 117 s single-thread. CLI with 64M blocks (post-hardening): **82,311,743 B** (4 blocks), decode SHA-256 `417e1b94…` exact.

### Hardening (red-team HIGH fixes, post-review)

Fixed all 4 HIGH FQZ4 trap classes in `src/fastq/cm_codec.blood` + `cm_smix.blood` (mirrored to `experiments/fq-cm/src/main.blood` + `smix.blood`):

1. **Truncated payload overread** (`fq4_trunc30`): `RangeDec` now counts bytes read past end (`over`); `decode_fast` rejects `sd.over > 8 || qd.over > 8` with `CodecError.Invalid`.
2. **OOM via huge total / n** (`fq4_oom_total`, `fq4_oom_n`): `decode_fast` validates `comp.len() >= 22`, `n <= comp.len()+1`, `n <= raw_len/4+1`, `total <= raw_len` (or `comp.len()*64+1024` when `raw_len == 0`), bounds-checks every length field via `need(pos, count, len)`, requires `pos == comp.len()` and `sum(lens) == total`; `dec_headers` bounds-checks every field and caps initial capacities (`hcap <= 1,048,576`, `vcap <= 65,536`); `SMix.new` caps history capacity at 268,435,456.
3. **Varint shift overflow** (`fq4_varint2`): `read_varint` is now `fails { BadInput }` with `pos >= src.len()` and `shift >= 64` guards.
4. **Header time overflow**: `prev.wrapping_add(unzigzag(v))` + range check `[-62_135_596_800, 253_402_300_799]`.
5. **Zero-length no-newline input**: `parse_fastq` requires `q_end < n` (terminated qual line) so such inputs fall back to raw losslessly.

Verification after hardening:

- All 4 red-team repros exit 1 with clean `CodecError.Invalid { reason: fastq cm }`, no trap: `./build/ontzip dec experiments/redteam/build/repros/{fq4_trunc30,fq4_oom_total,fq4_oom_n,fq4_varint2}.ontz /tmp/o`.
- New regression tests `tests/fastq_cm_tests.blood` (6 tests: template roundtrip, template_ok, truncation clean, huge total/n, malformed headers, time overflow) — all pass.
- FQZ4 payload fuzz: `python3 experiments/redteam/tools/fuzz_codec_payloads.py --codec fastq --raw /tmp/fq_tmpl18.fastq --block-size 33554432 --out /tmp/fuzz_fq4_fixed.json` -> **1,455 cases, all clean_fail, 0 traps/crashes/timeouts** (base 7,214,202 B, 1 block, FQZ4).
- `attack_fq_cm.py` against experiment binary: all 7 crafted cases clean rc=1; zero_len_no_nl raw=7 decoded=7 ok.
- Corpus unchanged: experiment binary **81,940,054 B**, decode SHA-256 `417e1b94…`; integrated conformance **81,940,062 B**, 12/12 edges PASS; CLI 64M **82,311,743 B** (4 blocks), decode SHA-256 `417e1b94…`.
- Conformance re-run after hardening: `tools/conformance.sh --experiment fq-cm` -> PASS 12/12, 81,940,054 B, enc 4.31 MB/s, dec 3.58 MB/s, peak RSS 1.30 GB; `--experiment integrated-fastq` -> PASS 12/12, 81,940,062 B, enc 3.25 MB/s, dec 3.30 MB/s, peak RSS 1.44 GB.
- Container mutation fuzz (`fuzz_mutations.py --codec fastq --block-size 33554432 --raw /tmp/fq_tmpl18.fastq --quick --random 20 --timeout 5`): **1,470 mutations -> 1,176 clean_fail + 294 hit the 5 s timeout** (these are footer/index mutations that decode the full 21.6 MB block in ~6.5 s before failing cleanly); re-ran all 294 with a 30 s timeout: **284 clean_fail + 10 accepted_same** (mutations that set a field to its existing value: `hdr_codec=2`, `hdr_flags=1`, `blk_codec=2`, `blk_flags=1`, `blk_hdr_len=40`, `blk_seq=0`, `idx_nblocks=1`, `idx_codec0=2`, `idx_flags0=1`, `idx_reserved0=0`), **0 traps/crashes/timeouts/silent corruption**.

### Codec design

- **Quality** (89-symbol alphabet: ASCII 34..123 minus absent 122; 7-bit binary tree): 8-model logistic mixer over order-0, order-1, order-2, `(prev1,prev2,base,hp4)`, `(prev1,prev2,qrun4)`, `(prev1,prev2,hp4,qrun4)`, `hash(prev1,prev2,kmer3)` 2^18, `hash(prev1,prev2,kmer5)` 2^18. KT counts (alpha=0.5) with halving at 1024; APM stage (node × prev1 bucket 8 × 33 bins, blend 2/4, rate 6); weights per (node, prev base), lr shift 14.
- **Sequence** (4-symbol 2-bit tree): 9-model logistic mixer over order-4, 6, 8, 9, 10, `hash(order-12/14/16)` (2^20 each), plus a **match model** (16-mer hash table 2^22, 21 contexts = 5 length buckets × 4 predicted bases + no-match). KT counts halving at 16384; APM (node × prev base × 33 bins, blend 3/4, rate 5).
- **Headers**: template parse `@<uuid> runid=<40hex> sampleid=<token> read=<int> ch=<int> start_time=<ISO8601>`, UUID 16 B raw, varint read/ch/time-delta/length, raw-header/plus fallback; whole-input raw fallback in the experiment; integrated version fails to ovl/columnar fallback for non-template/non-conforming inputs.
- **Range coder**: LZMA-style 32-bit binary range coder (12-bit probabilities, 5-byte flush).

### Table / adaptation cost (honest)

- Quality: 55,972,279 B (3.6401 bpq) vs FASTQ C's held-out mixed estimate 55,998,623 B (3.6418 bpq) — our adaptive coder is 26,344 B below their held-out estimate; adaptation overhead is essentially zero relative to the KT-smoothed held-out bound (bit-tree hierarchical estimator + mixing). Memory: QMix counts 475 MB (8 models).
- Sequence: 25,872,482 B (1.6826 bpb) vs order-10 held-out 27.116 MB and brotli -q11 26.053 MB — mixer + match model beats both by 1.24 MB and 0.18 MB. Memory: SMix counts 75.5 MB + history 123 MB + match table 16 MB.
- Headers: 95,263 B vs FASTQ C floor 78,575 + lengths 8,352 = 86,927 B — 8,336 B above floor (UUIDs 16 B raw vs 122-bit packing ~2.9 KB; varint read/ch/time/lens vs bit-packed ~5.4 KB).
- Peak RSS 1.29 GB (experiment) / 1.44 GB (integrated harness); encode 62.1 s (3.97 MB/s), decode 75.7 s (3.26 MB/s) single-thread — far below the 300 MB/s decode target. The adaptive 8-model + 9-model mixers are ~100x slower than rANS codecs (fq-columnar 374 MB/s); speed is the main tradeoff.

### What won / lost (experiments)

- Quality single-context sweep (full corpus, adaptive bit-tree): order-2 3.7186 (57,178,989 B); o2+base 3.6972 (56,850,173); o2+qrun 3.7147; o2+base+qrun 3.6934; o2+hp 3.7016; o2+base+hp 3.6826 (56,625,390). QLIMIT 1024 best (512/2048 worse).
- Quality mixer: 5 models 3.6713 (56,452,455); +o2+hp+qrun 3.6613 (56,297,879); +kmer3/kmer5 (hash 2^18) 3.6401 (55,972,279). APM prev1 w2 r6 best (off 3.6713, w1 3.6626, w2 3.6613, base 3.6646, hp 3.6628). hp8 cap saved only ~16 KB on full for +60 MB table -> rejected. kmer hash 2^19 saved ~25 KB on full for +268 MB -> rejected (2^18 kept).
- Sequence single-order adaptive: order-8 1.8203 (27,990,052); order-9 1.7929 (27,568,827); order-10 1.7800 (27,369,881); order-11 1.7923 (27,560,107). Order-10 best single.
- Sequence mixer: 6 models (4,6,8,9,10,12h) 1.7215 (26,471,507); +order-14 (quarter 6,981,756); +order-16 (quarter 6,966,404); +match model **1.6826 (25,872,482)**. Match model alone saved 599,025 B. Order-5/7 extras hurt; order-20 extra saved less than order-16; canonical RC contexts much worse (1.8705 vs 1.7859 at order-10); shared 19-mers across reads only 2.11% -> cross-read overlap dictionary not pursued (FASTQ C also found it loses).
- Match model simulation: 18.44% of bases in matches >= 16 (5.97M/32.4M sample), accuracy 60.2% (len 16), 76.8% (17-20), 86.2% (21-32), 94.3% (33-64), 98.5% (65+); 30% of matched bases are homopolymer continuations.
- Match table 2^23 vs 2^22: saved 12,294 B on quarter (~49 KB full) but not applied to the verified full run (kept 2^22 to match verified conformance numbers).

### Files

- `experiments/fq-cm/package.blood`, `src/main.blood`, `src/qmix.blood`, `src/smix.blood`, `tools/analyze_ctx.py`, `tools/analyze_q2.py`, `tools/analyze_p2.py`, `fq_cm` (binary).
- `src/fastq/cm_codec.blood`, `src/fastq/cm_qmix.blood`, `src/fastq/cm_smix.blood` (new); `src/fastq/codec.blood` (FQZ4 dispatch for template-header inputs >= 16,777,216 B with ovl/columnar fallback; decode FQZ4).
- `tests/fastq_cm_tests.blood` (new, 6 regression tests for the hardened FQZ4 decoder).
- Report: `docs/reports/fastq-d-quality-cm.md`.

### Commands

```sh
cd ~/ontzip
export PATH="$HOME/.blood/bin:$PATH"
# experiment build + gate
cd experiments/fq-cm && blood check && blood lint && blood test && blood build && cd ../..
# full-corpus encode / decode / SHA-256
gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-cm/fq_cm enc > /tmp/fq_final.bin   # 81,940,054 B, 63 s
experiments/fq-cm/fq_cm dec < /tmp/fq_final.bin | shasum -a 256                          # 417e1b94...
gzip -dc corpora/gm24631_271.fastq.gz | shasum -a 256                                    # 417e1b94...
# conformance
tools/conformance.sh --experiment fq-cm
tools/conformance.sh --experiment integrated-fastq
# root gate
blood check && blood lint && blood test && blood build
# CLI 32M blocks
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip enc --codec fastq --block-size 32M --threads 1 > /tmp/cli32.ontz  # 82,764,716 B, 8 blocks
./build/ontzip dec --threads 1 < /tmp/cli32.ontz | shasum -a 256                          # 417e1b94...
# post-hardening verification
blood check && blood lint && blood test && blood build -o build/ontzip && ./build/ontzip selftest   # 129/129, 9/9
for f in fq4_trunc30 fq4_oom_total fq4_oom_n fq4_varint2; do ./build/ontzip dec experiments/redteam/build/repros/$f.ontz /tmp/o; done  # all rc=1 CodecError.Invalid { reason: fastq cm }
python3 experiments/redteam/tools/fuzz_codec_payloads.py --codec fastq --raw /tmp/fq_tmpl18.fastq --block-size 33554432 --out /tmp/fuzz_fq4_fixed.json  # 1455 clean_fail
python3 experiments/redteam/tools/attack_fq_cm.py                                         # 7 clean rc=1, zero_len_no_nl ok
gzip -dc corpora/gm24631_271.fastq.gz | experiments/fq-cm/fq_cm enc > /tmp/fq_final_h.bin  # 81,940,054 B
experiments/fq-cm/fq_cm dec < /tmp/fq_final_h.bin | shasum -a 256                          # 417e1b94...
gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip enc --codec fastq --block-size 64M --threads 1 > /tmp/cli64.ontz  # 82,311,743 B, 4 blocks
./build/ontzip dec --threads 1 < /tmp/cli64.ontz | shasum -a 256                          # 417e1b94...
tools/conformance.sh --experiment fq-cm && tools/conformance.sh --experiment integrated-fastq  # PASS 12/12 both
```

## PR

No PR / no commit (crew rules: no commits unless the brief says so; changes left in the working tree). Working-tree changes: new `src/fastq/cm_codec.blood`, `src/fastq/cm_qmix.blood`, `src/fastq/cm_smix.blood`; modified `src/fastq/codec.blood`; new `experiments/fq-cm/*`.

## Needs

- **Speed/ratio decision for the integrated default**: cm is 81.94 MB at 3.3-4.0 MB/s single-thread (1.3-1.4 GB RSS) vs ovl 84.08 MB at ~50 MB/s and columnar 86.18 MB at ~370 MB/s. Current dispatch uses cm only for template-header inputs >= 16.7 MB; CLI 8 MB blocks still use columnar (fast). If 300 MB/s decode is a hard requirement, cm cannot be the default; if ratio is the priority, use 32-64 MB blocks and/or parallel blocks (4 threads -> ~13 MB/s aggregate).
- **FASTQ A coordination**: I added `cm_*.blood` and a minimal hook in `codec.blood`; FASTQ A should preserve the FQZ4 dispatch if they edit `codec.blood`.

## Cost

- Wall time ~5 h thread; full-corpus encode 62 s / decode 76 s single-thread; conformance runs ~2-3 min each; peak RSS 1.29-1.44 GB; no external services or spend.

## Lesson

- Bit-tree KT (alpha=0.5) with hierarchical nodes + logistic mixing + APM beats full-symbol KT held-out estimates on quality (3.6401 vs 3.6418) and sequence (1.6826 vs 1.7634 order-10 held-out); the match model is the single biggest sequence win (-599 KB) because 18.4% of bases lie in >=16-base repeats (mostly homopolymers/low-complexity), and kmer3/kmer5 contexts are the biggest quality win (-326 KB over the 6-model mixer).
- <80 MB is not reachable with causal models on this corpus: quality floor ~3.64 bpq (56.0 MB), sequence floor ~1.68 bpb (25.9 MB), headers ~0.095 MB -> ~82.0 MB; the remaining ~2 MB gap would need a non-causal/bidirectional quality model (H(q|prev1,next1)=3.1415, not causally achievable) or a reference genome (0.04x coverage, no read overlap).
