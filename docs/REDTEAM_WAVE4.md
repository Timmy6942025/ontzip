# ONTZ Wave 4 — reliability & correctness test plan

Status: Wave 1 deliverable (2026-12-27); Wave 2H1 verification added 2026-12-28;
Wave 2H1b FQZ9 codec 12 refresh added 2026-12-28; Wave 2H2a final integrated
verification added 2026-12-28.
Wave 1 baseline verified on Blood v0.0.25, `build/ontzip` 3,271,315 B sha256
`e61bf6089e748ae6a92ab0f089e9b2e8fd1f5efa332f4e426919b4890813a1ca`.
Wave 2H1 verified on the integrated Wave 2 root, `build/ontzip` 8,405,591 B sha256
`caa7a77bae80554eee2bc11f51a2d17fb0a096dd09353a051da9d9d7a9245cbc` (see §11).
Wave 2H1b verified on the FQZ9 root, `build/ontzip` 8,488,147 B sha256
`4014baefe001cd482ebdb832e030818fcf2dd0884c85017a17c9015d73602bd2` (see §12).
Wave 2H2a verified on the final integrated Wave 4 root (`2112a80`), `build/ontzip`
10,143,027 B sha256
`0cbad2c8451dec32a0b24aaf1b1baa7daa7b72c86b462f60bb5174495915ceab` (see §13);
re-run on the final main build (`ca1e896` + Wave 2H2a docs, Wave 5G POD5
`get-read` UUID patch), `build/ontzip` 10,143,027 B sha256
`2ed8494625a3c7559968b8ff71aba5d3a20a78e41a8f8605fb4dbae03b6e2e04` (see §13.5).
Wave 5 H2c final verification on integrated Wave 5 main (`718cb91`), `build/ontzip`
10,209,715 B sha256
`dedfa4dacd53799cf4240b00402d67552db7484ab0cf770be2d7a393f373f457` (see §13.6).
Wave 6 H2d final verification on integrated main (`f4d7613` = Wave 6 + Wave 7A), `build/ontzip`
11,515,395 B sha256
`1378263de00283cb75114c6390e33a2e6be68d2e27f89ccf34cdaa9b61d8f251` (see §13.7).
Wave 7C H2e final verification on main `428fc7e` (Wave 6 + Wave 7A + Wave 7C ONTC
cross-member CRAM recipe `CRR1` + Blood v0.0.28 upgrade; H2e commit rebased onto `b9e9c2f` =
Wave 8R docs on `6379e87` code), `build/ontzip` 11,333,923 B
sha256 `8494d77ee1d0b48f4771db731087ee4868e19f63c1f554e9ef229ff9d3550e96`;
`build/ontzip-linux` 11,699,040 B sha256
`65082148ce386926b2794580d45818597cfa35685e01b8872a1f2e32ef7054be` on `428fc7e` (on rebased
`6379e87` the macOS build is byte-identical `8494d77e…` and `make linux` gives 11,700,128 B
sha256 `b28835907dab49cad607282821ee9c1e8628bfe8bdfa6e2a749161418a0e3457`)
(see §13.8). The red-team suites were re-run fresh on `428fc7e` / build `8494d77e…`:
`serious_total=0` (corrupt 15 codecs / 27,437 cases, fuzz 20 targets / 1,768 cases, stream
21/21, cross_version 47/47, platform 32/32 including the new ONTC kind 7 `ontc_cram_recipe`
probe, audit 39 probes 38 ok / 1 info / 0 defects). Wave 8 H2f final verification on main
`caa61a3` + H2f fix `f201204` (2026-12-31, base main `caa61a3` = Wave 8A2 FST2 C decode kernel
+ Wave 8B + Wave 8E + Wave 8F + Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R, Blood
v0.0.28): `build/ontzip` 11,416,851 B sha256
`fd59bc10c94a525dec5eeaaa291aaa54a49bce8cc8bf351cdabd0930ead345fc`,
`build/ontzip-linux` 11,782,048 B sha256
`095e280108643e3a70650e719a918e4dc78c049b384b5bcc96b9d1894457dc1e`; all red-team suites
re-run fresh on `fd59bc10…` with `serious_total=0` (corrupt 16 codecs / 28,616 cases incl. new
`signal-fst2`; fuzz 21 targets / 1,856 cases incl. new `signal-fst2`; stream 22/22 incl. new
`signal-fst2`; cross_version 47/47; platform 33/33 incl. new `bamz6_mm6` probe and
`ontc_cram_recipe` `oob=74` all clean fail; audit 39 probes 38 ok / 1 info / 0 defects; see
§13.10). Wave 9 H2g final verification on main `c420996` (2026-12-31, Wave 9A FQZ10 speed +
Wave 9B BAMZ v6 SME decode two-worker batch policy + Wave 9C/9D/9E on Wave 8 H2f `00d814e`,
Blood v0.0.28): `build/ontzip` 11,466,707 B sha256
`79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`,
`build/ontzip-linux` 11,817,248 B sha256
`4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`; all red-team suites
re-run fresh on `79bc926c…` with `serious_total=0` (corrupt 16 codecs / 28,616 cases; fuzz 21
targets / 1,856 cases; stream 22/22; cross_version 47/47; platform 33/33; audit 39 probes 38
ok / 1 info / 0 defects; see §13.11). Wave 10 H2h final verification on main `5b95cba`
(2027-01-01, Wave 10A libontzip C ABI + Wave 10B `version`/v1.0.1 bump + Wave 10C ONTC
parallel block compression / streaming range decode / verify cache + Wave 10D BAMZ multi-block
random access on Wave 9 H2g `c420996`; Blood v0.0.28): `build/ontzip` 11,533,043 B sha256
`bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432`, `build/ontzip-linux`
11,903,328 B sha256
`2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef`; all red-team suites
re-run fresh on `bf2b6537…` with `serious_total=0` (corrupt 16 codecs / 28,616 cases; fuzz 21
targets / 1,856 cases; stream 22/22; cross_version 47/47; platform 35/35 with new
`ontc_stream_range` and `bamz_random_access` probes; audit 41 probes 40 ok / 1 info / 0
defects with new `version_command` and `libontzip_error_paths` probes; see §13.12). Wave 8F build (2026-12-31, base main `8090544` = Wave 8C + Wave 8D + Wave 8A + Wave 7C
H2e + Wave 8R, Blood v0.0.28): `build/ontzip` 11,400,195 B sha256
`efd16408cebbcbd145ea090cd476869b64ad370133da761f0333be3b41137d12`,
`build/ontzip-linux` 11,768,160 B sha256
`0cea52fc3a243cf0807c20b7242ab75ddd465603c8395d94b9a95906835e3ccd`; D26 fixed (see §13.9),
all red-team suites re-run fresh on `efd16408…` with `serious_total=0` (platform 32/32 with
ONTC v1/v2 metadata OOB cases, `ontc_cram_recipe` `oob=74` all clean fail). Results below
measured on earlier Blood v0.0.25 builds (Wave 1–5 H2c) are retained as history with their
original build labels.
Harness: `experiments/redteam-wave4/` (own Blood package + Python drivers).
Baseline evidence: `experiments/redteam-wave4/baseline/` and `results/`.

## 1. Scope

Extend red-team/fuzzing to the Wave 4 formats and codecs as they land — **FAST5,
SLOW5/BLOW5, CRAM, BED, VCF v2, FQZ9 (replaced FQZ6), SCM4, BAMZ v3** — plus platform features
(`info --json`, profiles, index/selective access, recovery, verify, extract).
The harness must test:

1. **Corruption detection** — every structural byte is checksummed; any single-bit
   flip, truncation, or trailing append on a valid container must be rejected
   cleanly, never accepted, never a trap/crash/timeout.
2. **Malformed inputs** — deterministic mutations of valid inputs must be rejected
   cleanly or round-trip losslessly; container payload fuzzing with valid framing
   must fail cleanly inside codec decoders.
3. **Large-file / streaming** — multi-MB stdin→stdout encode/decode with bounded
   RSS, multi-block footer validation, block-size independence, truncated /
   concatenated / broken-pipe streams, oversized single records.
4. **Deterministic behavior** — encode twice byte-identical; 1T == 4T encode;
   1T == 4T decode; block-size independent output; Python and Blood mutation
   schedules agree.
5. **Cross-version compatibility** — old containers decode with the new build to
   the recorded raw SHA-256 (golden fixtures + legacy SKAL/FQZ1/STORE containers +
   stream-mode `flags=0` containers); existing codec IDs 0..7 still parse under
   the strict legacy reference (`max_codec=7`).
6. **Format/codec specs** — magic bytes, container codec IDs, payload magics,
   version fields, expected rejection behavior, and spec checklists per format.
7. **Platform features** — probe and exercise each feature when present; skip with
   a reason until it lands.

## 2. Audit of the existing harness (Wave 1–3)

### 2.1 `experiments/redteam/` (CLI red-team + fuzzers)

| Component | What it does | Coverage |
|---|---|---|
| `tools/run_redteam.py` | 293 manifest cases across signal/fastq/pod5/bam/vcf/ref/container/raw + CLI misuse; runs enc/dec/info/bench/auto/multiblock/stdio; classifies ok / clean_fail / accepted_invalid / silent_corruption / trap / crash / timeout / wrong_roundtrip / spec_mismatch | 1,433 checks on current build |
| `tools/gen_cases.py` | Generates the 293 synthetic valid/invalid cases (never writes decompressed corpora) | signal 38, fastq 41, pod5 25, bam 49, vcf 22, ref 22, container 86, raw 10 |
| `tools/fuzz_mutations.py` | Container decoder corruption fuzzer (random + boundary mutations) | store/delta/signal/fastq containers |
| `tools/fuzz_codec_payloads.py` | Adversarial payloads wrapped in valid container framing (valid block-header CRC + comp_crc32c) | delta, signal modes, fastq, pod5, bam, bam2, fastq-cons, vcf |
| `tools/fuzz_pod5.py`, `fuzz_bam.py`, `fuzz_ref.py`, `fuzz_table.py` | File-level + container-payload fuzzers for POD5, BAM/BAM2, `--ref`, PQTZ table | 21,885 mutations recorded, 0 serious findings (Wave 3 build) |
| `tools/attack_signal.py`, `attack_fastq.py`, `attack_fq_cm.py`, `attack_fq_columnar.py`, `diff_signal.py` | Targeted crafted-payload attacks + differential decoder oracle | signal SFST/rANS, FQZ1/FQCM payloads |
| `tools/check_checksums.py`, `check_ref.py` | CRC32C/XXH64 cross-check vs Python; Blood reference vs Python reference | all lengths 0..1M |
| `src/ref.blood` | Independent Blood container/ONTR parser + CRC32C/XXH64 | 3 tests |

Strengths: broad malformed-input coverage for existing formats, independent
Python + Blood references, payload-level fuzzing with valid framing, repro files
for findings.

Gaps for Wave 4:
- No cases/fuzzers for FAST5, SLOW5/BLOW5, CRAM, BED, VCF v2, FQZ9 (FQZ6), SCM4, BAMZ v3.
- No systematic (exhaustive) corruption matrix: random sampling only, no
  assertion that *every* bit flip/truncation is rejected.
- No determinism checks (encode twice, 1T vs 4T, block-size independence).
- No streaming RSS / large-file tests (stdio only for ≤ 200 KB inputs).
- No cross-version golden fixtures or legacy-container contract.
- No platform-feature probes.
- `experiments/redteam/src/ref.blood` rejects stream-mode (`flags=0`) containers
  and codec IDs > 3 (outdated vs current codec IDs 0..7).

### 2.2 `tools/conformance.py` (codec conformance + leaderboard)

- 4,008 lines, stdlib-only; discovers `experiments/*` benches (stdio-v1), Blood
  package harnesses, and integrated CLI adapters; runs 15 corpora + per-kind edge
  cases (signal 9, fastq 18, pod5 15, bam 17, vcf 19, table 11, ref 16); writes
  `results.json` (schema 2) + `leaderboard.md`; `--selftest` validates the runner.
- Wave 3 baseline: 97 entries / 48 experiments / 15 corpora, 0 failures.
- Gaps for Wave 4: adapter lists are hard-coded (new codecs need explicit
  adapters); no corruption/determinism/streaming-RSS/cross-version suites; edge
  cases are per-kind not per-codec; no platform-feature checks.

## 3. Baseline verification on the current build

Build: `build/ontzip` 3,271,315 B sha256
`e61bf6089e748ae6a92ab0f089e9b2e8fd1f5efa332f4e426919b4890813a1ca` (Blood v0.0.25).

### 3.1 Red-team baseline (existing suite)

Command:
```sh
~/.local/ontzip-venv/bin/python experiments/redteam/tools/run_redteam.py \
  --bin build/ontzip --cases experiments/redteam/build/cases --group all \
  --out experiments/redteam-wave4/baseline/redteam_baseline.json
```

Result: **1059 ok, 305 clean_fail, 69 accepted_invalid, 0 trap, 0 crash, 0 timeout,
0 silent_corruption, 0 wrong_roundtrip, 0 spec_mismatch** (1,433 checks, 31.8 s).

| Group | ok | clean_fail | accepted_invalid |
|---|---:|---:|---:|
| signal | 224 | 30 | 8 |
| fastq | 249 | 14 | 20 |
| pod5 | 52 | 13 | 3 |
| bam | 164 | 59 | 9 |
| vcf | 104 | 2 | 4 |
| ref | 97 | 28 | 3 |
| container | 16 | 134 | 22 |
| raw | 147 | 0 | 0 |
| cli | 6 | 25 | 0 |

### 3.2 Conformance baseline (existing suite)

Command (run in chunks so `results.json` persists after each chunk; the four heavy
experiments ran one corpus at a time in parallel out-dirs and were merged with
`baseline/merge_conformance.py`):
```sh
PY=~/.local/ontzip-venv/bin/python
# chunk A: 44 non-heavy experiments
$PY tools/conformance.py --project <repo> --experiment fq-cm ... \
  --experiment integrated-cli-auto-4t --wave2 \
  --out-dir experiments/redteam-wave4/baseline/conformance \
  --work-dir /tmp/redteam-wave4/conformance-work
# chunks B-E: integrated-cli-fastq-cons-1t / -4t, integrated-cli-bam2-4t,
# integrated-cli-bam2-ref-4t (each --experiment X --wave2 --timeout 1800 into
# baseline/conformance-{b,c,d,e}); chunk extra: --corpus pod5_wave1 --corpus ref_gm
$PY experiments/redteam-wave4/baseline/merge_conformance.py
```

Result (`experiments/redteam-wave4/baseline/conformance/results.json`,
`leaderboard.md`): **48 experiments / 97 entries / 15 corpora, 97/97 pass,
0 probe_failures, 0 skipped, 1,513/1,513 edge cases pass** on build sha256
`e61bf608…`. All 97 `comp_bytes` values are identical to
`docs/conformance/results.json` (previous build `a3fb584c…`), i.e. the Blood
v0.0.25 build is byte-size-identical on the full conformance matrix. Timings in
this baseline were measured under heavy shared-device contention (load average
17–51 on 12 cores), so MB/s figures are lower than the isolated numbers in
`docs/BENCHMARKS.md`; sizes, SHA-256 round-trips and edge cases are unaffected.

### 3.3 Wave 4 harness baseline

See §9 (quick + full run results).

## 4. Audit-routed findings: regression probe results

The Stage A audit (Wave 1 handoff artifacts: `findings.md`, `opportunities.md`) routed
missing root tests and robustness gaps to this thread. `tools/audit_probe.py`
exercises every item against the current build and records a repro command.
Run: `~/.local/ontzip-venv/bin/python experiments/redteam-wave4/tools/audit_probe.py`
→ `results/audit_probe.json` (**22 defects, 10 ok, 1 info** on the Wave 1 baseline).

Wave 2H1 re-run on the integrated Wave 2 root: **38 ok, 1 info, 0 defects**
(§11.1). The 22 baseline defects are resolved: table flag rejection, bench
stdin/breakdown, SCM3 max-mode routing, gzip FASTQ rejection, VCF3 auto routing,
PQT0 table routing, atomic output, POD5 header codec ID 1 (documented), oversized
BAM/VCF rejection, POD5 34M-sample single read, BAM/VCF encode RSS thread cap,
and table/bench streaming RSS probes.

### 4.1 Confirmed defects (with repro)

| # | Finding | Observed | Repro |
|---:|---|---|---|
| 1 | `table` CLI ignores `--threads` | `rc=1 I/O error` | `ontzip table enc --mode auto --threads 4 tiny.pqt0 out.ontz` |
| 2 | `table` CLI ignores `--ref` | `rc=1 I/O error` | `ontzip table enc --mode auto --ref ref.fa tiny.pqt0 out.ontz` |
| 3 | `table --mode sam` silently becomes auto | `rc=0` | `ontzip table enc --mode sam tiny.pqt0 out.ontz` |
| 4 | `bench --codec bam -` (stdin) | `rc=1 I/O error` | `cat tiny.bam \| ontzip bench --codec bam -` |
| 5 | `bench --codec vcf -` (stdin) | `rc=1 I/O error` | `cat tiny.vcf \| ontzip bench --codec vcf -` |
| 6 | `bench --codec bam2 -` (stdin) | `rc=1 I/O error` | `cat tiny.bam \| ontzip bench --codec bam2 -` |
| 7 | `bench --breakdown` ignored for BAM | no breakdown output | `ontzip bench --codec bam --breakdown tiny.bam` |
| 8 | `bench --breakdown` ignored for VCF | no breakdown output | `ontzip bench --codec vcf --breakdown tiny.vcf` |
| 9 | `bench --breakdown` ignored for POD5 | no breakdown output | `ontzip bench --codec pod5 --breakdown tiny.pod5` |
| 10 | SCM1 unreachable: `--codec signal-scm --block-size 64M` emits `SCM3` | magic `SCM3` (docs say `SCM1`) | `ontzip enc --codec signal-scm --block-size 64M big.ontr - \| head -c 64` |
| 11 | gzip FASTQ rejected by `--codec fastq` | `CodecError.Invalid { reason: truncated FASTQ record }` | `ontzip enc --codec fastq tiny.fastq.gz out.ontz` |
| 12 | gzip FASTQ rejected by `--codec fastq-cons` | same | `ontzip enc --codec fastq-cons tiny.fastq.gz out.ontz` |
| 13 | `--codec auto` stores gzip FASTQ | payload magic `\x1f\x8b\x08\x00` (store) | `ontzip enc --codec auto tiny.fastq.gz - \| head -c 64` |
| 14 | `--codec auto` stores Parquet/PQT0 | payload magic `PQT0` (store) | `ontzip enc --codec auto tiny.pqt0 - \| head -c 64` |
| 15 | Failed `enc` leaves partial output file | 410,316 B truncated ONTR → 13,622 B partial `.ontz` | `ontzip enc --codec signal --block-size 64K trunc.ontr partial.ontz; ls -l partial.ontz` |
| 16 | POD5 container header codec byte is 1 (SIGNAL), not 4 (POD5) | header byte `1` | `ontzip enc --codec pod5 tiny.pod5 - \| xxd -l 16` |
| 17 | Oversized BAM record encodes then fails decode | enc ok, dec `raw length exceeds block size` | `ontzip enc --codec bam --block-size 1024 oversized.bam o.ontz && ontzip dec o.ontz out.bam` |
| 18 | Oversized VCF line encodes then fails decode | enc ok, dec `raw length exceeds block size` | `ontzip enc --codec vcf --block-size 1024 oversized.vcf o.ontz && ontzip dec o.ontz out.vcf` |
| 19 | POD5 single read > ~33.5M samples fails | `CodecError.TooLarge` (34M samples) | `ontzip enc --codec pod5 big_read.pod5 out.ontz` |
| 20 | BAM encode batch scales with `--threads` | 16 MB BAM 1M blocks: RSS 72.1 MB @4T → 179.7 MB @64T | `ontzip enc --codec bam --block-size 1M --threads 64 big16.bam out.ontz` |
| 21 | `table` reads whole input into memory | 20.9 MB PQT0 → 139.6 MB RSS | `ontzip table enc --mode columnar big.pqt0 out.ontz` |
| 22 | `bench` reads whole input into memory | 32 MB file → 163.4 MB RSS | `ontzip bench --codec store big32.bin` |

Notes:
- VCF encode batch memory also scales with threads in code (`batch = threads`), but
  measured 16 MB VCF 1M blocks was 18.6 MB @4T vs 23.1 MB @64T (1.24×; one run
  1.59×) — marginal vs BAM; still a code-level gap (`src/vcf/stream.blood`).
- `enc --codec fastq` on a *large* gzip file (257 KB) happened to succeed via the
  FQZ1 raw fallback and round-tripped losslessly; the tiny gzip case fails. Both
  are recorded: the documented direct `.fastq.gz` commands fail on real corpora.
- `pod5-to-ontr --stride/--limit` dispatch and same-file guard: **ok**.
- `--codec auto` on plain and gzip VCF emits `VCF1`: **ok**.
- `bench --codec fastq-cons -` stdin: **ok**.
- `bench --codec store --breakdown`: **ok** (breakdown present).

### 4.2 Missing root tests (from audit §4)

These are coverage gaps, not runtime defects; the Wave 4 harness covers them at
the CLI level today, and root `tests/*.blood` additions remain for the integrator:
table CLI/codec, VCF stream/CLI/bench, BAMZ v2, FQZ5 CLI/stream, `bench --breakdown`,
`pod5-to-ontr` dispatch, `--codec auto` on VCF, SCM1 CLI reachability, gzip FASTQ /
table flag rejection / bench stdin / auto Parquet.

## 5. Wave 4 test matrix

Legend: **C** corruption matrix (`corrupt.py`), **M** malformed/fuzz
(`fuzz_wave4.py` + `formats.edge_cases`), **S** streaming/large-file
(`stream_test.py`), **D** determinism (in `stream_test.py`), **X** cross-version
(`cross_version.py` + `golden/`), **P** platform (`platform_test.py`), **A** audit
regressions (`audit_probe.py`).

| Format / codec | CLI alias(es) | Container ID | Payload magic(s) | C | M | S | D | X | P | A |
|---|---|---:|---|---|---|---|---|---|---|---|
| STORE | `store` | 0 | — | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ |
| DELTA | `delta` | 3 | — | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ |
| SIGNAL (SEDG/SCM1/SCM2/SCM3/SLVL/SFSH/SDW1/SFST/SKAL) | `signal`, `signal-*`, `auto` | 1 | `SEDG` `SCM1` `SCM2` `SCM3` `SLVL` `SFSH` `SDW1` `SFST` `SKAL` | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ |
| SCM4 (planned) | `scm4`, `signal-scm4` | 1 | `SCM4` | auto | auto | auto | auto | auto | — | — |
| FASTQ (FQZ1/FQZ3/FQZ4/FQZ5/FQZR/FQZ2 legacy) | `fastq`, `fastq-cons`, `fqz5` | 2 | `FQZ1` `FQZ2` `FQZ3` `FQZ4` `FQZ5` `FQZR` | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ |
| FQZ9 (fastq-nn) | `fastq-nn`, `fqz9` | 12 | `FQZ9` | ✓ | ✓ | ✓ | ✓ | ✓ | — | — |
| POD5 native | `pod5` | 4* | `P5MD` `P5SG` `P5FB` | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ |
| BAM (BAMZ v1) | `bam` | 5 | `BAMZ` | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ |
| BAMZ v2 | `bam2` | 7 | `BAMZ` | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ |
| BAMZ v3 (planned) | `bam3`, `bamz3` | 5/7/8 | `BAM3`/`BAMZ` | auto | auto | auto | auto | auto | — | — |
| VCF (VCF1/VCFR) | `vcf` | 6 | `VCF1` `VCFR` | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ |
| VCF v2 (planned) | `vcf2` | 6/8 | `VCF2` | auto | auto | auto | auto | auto | — | — |
| Table (PQT1/PQTZ) | `table enc/dec` | — | `PQT1` `PQTZ` | — | ✓ | — | — | ✓ | ✓ | ✓ |
| FAST5 (planned) | `fast5` | 8..15 | `F5Z1` | auto | auto | auto | auto | auto | — | — |
| SLOW5 (planned) | `slow5` | 8..15 | `SLW5` | auto | auto | auto | auto | auto | — | — |
| BLOW5 (planned) | `blow5` | 8..15 | `BLW5` | auto | auto | auto | auto | auto | — | — |
| CRAM (planned) | `cram` | 8..15 | `CRM1` | auto | auto | auto | auto | auto | — | — |
| BED (planned) | `bed` | 8..15 | `BED1` | auto | auto | auto | auto | auto | — | — |
| `--ref` FASTQ | `fastq --ref` | 2 | `FQZR` | ✓ | ✓ | ✓ | ✓ | ✓ | — | — |

`auto` = the harness auto-discovers the alias via `enc --codec <alias> - -` and
runs the full suite as soon as the codec lands. `*` POD5 currently writes header
codec byte 1 (SIGNAL) — finding #16.

## 6. Invariants & acceptance criteria

1. **Container corruption**: for every valid ONTZ v1 container, every single-bit
   flip (exhaustive for containers ≤ 512 B; header + block header + footer +
   sampled payload otherwise), every truncation, and every trailing append must
   exit nonzero with no trap/crash/timeout, and the Blood oracle must agree.
2. **Codec payloads**: adversarial payloads wrapped with valid block-header CRC +
   comp_crc32c (raw CRCs zero) and `raw_len` boundary values (0, 1, 2, block_size,
   block_size+1, 64 MiB, 64 MiB+4 MiB, 0xFFFFFFFF) must fail cleanly or be
   rejected; never trap/crash/timeout/silent corruption.
3. **File-level fuzz**: deterministic mutations (xorshift64* schedule shared with
   `src/mutate.blood`) must be rejected cleanly or round-trip losslessly.
4. **Determinism**: encode twice at 1T byte-identical; encode 1T == 4T; decode
   1T == 4T; block sizes 1024/4096/65536/1M decode to identical raw bytes; `info`
   output stable; Python and Blood mutation plans agree exactly.
5. **Streaming**: multi-MB stdin→stdout encode/decode round-trips with peak RSS
   ≤ 128 MB at 2 MiB blocks / 1T (slow codecs: ≤ 1 GB); 64 MB ONTR and 32 MB
   FASTQ streams pass; truncated/concatenated streams never trap; broken pipe
   never prints a trap marker; large single ONTR record (> block size) round-trips.
6. **Cross-version**: every fixture in `golden/manifest.json` decodes at 1T and
   4T to the recorded raw SHA-256; fixture container SHA-256 unchanged; codec IDs
   0..7 parse under strict legacy `max_codec=7`; legacy SKAL/FQZ1/STORE and
   stream-mode (`flags=0`) containers decode.
7. **Platform**: when a feature is present, its probe must pass (JSON schema,
   profile round-trip, index magic, recover salvage, verify reject corrupt,
   extract); when absent, record `skipped` with a reason.
8. **Audit regressions**: every routed finding has a probe with a repro command;
   status `defect` is reported with observed output.

## 7. Format / codec specs

### 7.1 ONTZ v1 container (authoritative: `src/container.blood`)

```
File header (16 B LE): "ONTZ" | version u8=1 | codec u8 | flags u16 | block_size u32 |
                       header_crc32c u32 (CRC32C of bytes 0..11)
Block frame (40 B LE): "OBLK" | codec u8 | flags u8 | hdr_len u16=40 | seq u32 |
                       raw_len u32 | comp_len u32 | raw_crc32c u32 | comp_crc32c u32 |
                       raw_xxh64 u64 | header_crc32c u32 (CRC32C of bytes 0..35)
Index footer:          "OIDX" | n_blocks u64 | entries[24 B] | footer_crc32c u32 |
                       total_len u64 | "ONTZEND1"
```

- Codec IDs: 0 STORE, 1 SIGNAL, 2 FASTQ, 3 DELTA, 4 POD5 (reserved; current
  encoder writes 1 — finding #16), 5 BAM, 6 VCF, 7 BAM2, 255 AUTO. Wave 4
  reserves 8..15 for FAST5, SLOW5/BLOW5, CRAM, BED, VCF v2, BAMZ v3.
- `block_size` 1024..67,108,864; `raw_len` ≤ block_size (+4 MiB for record-aligned
  blocks); global decode cap `MAX_DECODE_RAW = 64 MiB + 4 MiB`.
- Every byte of a valid container is covered by a CRC or explicit check, so any
  single-bit flip must be rejected (verified exhaustively in `corrupt.py`).
- Stream mode (`flags=0`, no footer) is valid and must decode (legacy encoders).

### 7.2 Payload magics

| Codec | Magic | Version/notes |
|---|---|---|
| SIGNAL | `SEDG` `SCM1` `SCM2` `SCM3` `SLVL` `SFSH` `SDW1` `SFST` `SKAL` | `SKAL` decode-only legacy; `SCM4` planned |
| FASTQ | `FQZ1` `FQZ2` `FQZ3` `FQZ4` `FQZ5` `FQZR` | `FQZ2` decode-only legacy; `FQZ4` version byte 1 (cm) / 2 (static rANS) |
| FQZ9 (codec 12) | `FQZ9` | neural-quality FASTQ archive (160 features, dim2n embeddings, 6-bit embeddings, 64-bit range coder, embedded zstd-compressed int8 model); registry format_version 2; `FQZ6` archives are not decodable (magic replaced by `FQZ9`) |
| POD5 | `P5MD` `P5SG` `P5FB` | block 0 `P5MD` skeleton + blob table |
| BAM/BAM2 | `BAMZ` | v1/v2 share magic; `BAM3` planned for v3 |
| VCF | `VCF1` `VCFR` | `VCFR` zstd raw fallback; `VCF2` planned |
| Table | `PQT1` `PQTZ` | `PQT0` raw input; `PQTZ` container payload |
| FAST5 (planned) | `F5Z1` | HDF5 input magic `89 48 44 46 0d 0a 1a 0a` |
| SLOW5 (planned) | `SLW5` | ASCII header `#slow5_version\t0.2.0` |
| BLOW5 (planned) | `BLW5` | input magic `BLOW5\x01`, EOF `5WOLB`, header size at offset 64 |
| CRAM (planned) | `CRM1` | input magic `CRAM` + major/minor (`03 01` = v3.1) |
| BED (planned) | `BED1` | tab-separated text; optional gzip/BGZF |

### 7.3 New input formats (spec checklists)

- **FAST5**: HDF5 file (`\x89HDF\r\n\x1a\n`). Must reject truncated HDF5, bad
  magic, missing `Raw/Signal`, non-int16 signal, corrupt superblock; must
  round-trip exact HDF5 bytes (or documented canonical form) and be deterministic.
  Reference converter: `slow5tools f2s` (slow5lib 1.5.0 / SLOW5 0.2.0).
- **SLOW5**: ASCII; header lines `#slow5_version`, `#num_read_groups`, `@key\tvalue`,
  `#type` row, `#column` row, then tab-separated records (`read_id`, `read_group`,
  `digitisation`, `offset`, `range`, `sampling_rate`, `len_raw_signal`,
  `raw_signal` comma-separated int16, optional aux columns). Must reject missing
  header, wrong column count, non-numeric signal, length mismatch, truncated line.
- **BLOW5**: binary magic `BLOW5\x01`, header size at offset 64, EOF marker
  `5WOLB`; record compression none/zlib, signal compression svb-zd/zstd. Must
  reject bad magic, missing EOF, truncated record, corrupt compressed block.
- **CRAM**: magic `CRAM`, version major/minor (3.0/3.1), container/compression
  headers; reference `samtools view -C -T ref.fa`. Must reject bad magic/version,
  truncated container, bad reference MD5, corrupt block CRC; round-trip exact
  CRAM bytes (or documented canonical form).
- **BED**: tab-separated `chrom start end [name score strand ...]`; optional
  gzip/BGZF. Must reject non-numeric start/end, start > end, missing columns,
  binary garbage; round-trip exact text including CRLF/no-final-newline.
- **VCF v2**: VCF text/BGZF (`##fileformat=VCFv4.x`), same edge cases as VCF1
  (empty, header-only, 65,535/100,000-byte INFO, 70,000-byte ID, symbolic ALT,
  CRLF, no final newline, truncated record, binary garbage, BGZF corrupt).
- **FQZ9** (codec 12, `fastq-nn`/`fqz9`; replaced FQZ6): FASTQ 4-line input with
  lowercase UUID headers and quality bytes in the model alphabet; same edge cases
  as FQZ1/FQZ4/FQZ5 (empty, one record/base, N bases, lowercase, CRLF, missing
  trailing newline, plus line with id, header description, identical/near-identical
  reads, homopolymer, quality extremes, zero-length seq, 1M-base read). FQZ6
  archives are not decodable (magic replaced by `FQZ9`).
- **SCM4**: ONTR v1 input; same edge cases as signal (empty, 0 reads, 0-sample
  record, 1 sample, int16 min/max, constant, alternating, noise, all step
  magnitudes, 1M-sample read, multi-record).
- **BAMZ v3**: raw BAM + BGZF `.bam`; same edge cases as BAM/BAM2 (empty, minimal
  header, header-only, one record, unmapped, aux tags, 100k-base read, zero-seq,
  truncated, bad magic, huge block size, BGZF corrupt) + oversized-record check.

## 8. Harness architecture & usage

`experiments/redteam-wave4/` (own `package.blood`, entry `redteam_wave4.main`):

- **Blood oracle** (`src/spec.blood`, `src/ref.blood`, `src/mutate.blood`,
  `src/main.blood`): format/codec registry, independent ONTZ v1/ONTR parser,
  CRC32C/XXH64, format sniffing (ONTZ/ONTR/POD5/FAST5/SLOW5/BLOW5/CRAM/BAM/VCF/
  FASTQ/BED/table/gzip), deterministic xorshift64* mutation planner/applier.
  CLI: `spec`, `sniff <file>`, `verify <file>`, `mutate <file> <seed> <count>`,
  `apply <file> <seed> <count> <idx> <out>`, `codec-id <name>`, `selftest`.
  Gates: `blood check`, `blood lint` (0 findings), `blood test` (12/12),
  `blood build -o build/redteam-wave4`, `./build/redteam-wave4 selftest` (5/5).
- **Python drivers** (`tools/`):
  - `ref.py` — independent container reference + sniff + payload magics.
  - `formats.py` — synthetic valid/malformed builders for ontr, fastq, bam, vcf,
    bed, pod5, fast5 (h5py), slow5, blow5 (slow5tools), cram (samtools), table.
  - `corrupt.py` — exhaustive/sampled bit-flip, truncation, append matrix +
    Blood oracle cross-check.
  - `fuzz_wave4.py` — deterministic file-level + container-payload fuzzer;
    cross-checks the Python mutation schedule against `redteam-wave4 mutate`.
  - `stream_test.py` — determinism, block-size independence, streaming RSS,
    64 MB ONTR / 32 MB FASTQ large streams, edge streams, large single record.
  - `gen_golden.py` / `cross_version.py` — golden fixtures (current build +
    legacy SKAL/SEDG/SDW1/SLVL/SFSH/FQZ1/STORE + stream-mode) and decode checks.
  - `platform_test.py` — probes `info --json`, `--profile`, `index`, `recover`,
    `verify`, `extract`; exercises `info`, `selftest`, `bench`, `pod5-to-ontr`,
    `table`.
  - `audit_probe.py` — audit-routed regression probes with repro commands.
  - `run_wave4.py` — orchestrator → `results/wave4_summary.json` +
    `results/wave4_report.md`; `run_all.sh` runs Blood gates + all suites.

Commands:
```sh
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$HOME/.homebrew/bin:$PATH"
cd experiments/redteam-wave4
blood check && blood lint && blood test && blood build -o build/redteam-wave4
./build/redteam-wave4 selftest
tools/run_all.sh --with-legacy          # full
tools/run_all.sh --quick                # smoke
~/.local/ontzip-venv/bin/python tools/run_wave4.py --suites audit
```

### Adding a new codec / format

1. Add CLI alias, container codec ID, payload magic, input kind to
   `spec/registry.json` (and `src/spec.blood` + `tools/ref.py` for the magic).
2. Add a synthetic builder to `tools/formats.py` (`GENERATORS`) and a streaming
   generator to `tools/stream_test.py` if it is a new input format.
3. Run `tools/gen_golden.py` to capture a golden container for the new codec.
4. `tools/run_all.sh` auto-discovers the alias (`enc --codec <alias> - -`) and
   runs corruption, fuzz, streaming, cross-version, and platform suites on it.

## 9. Current results

### 9.1 Wave 4 harness — full run (all 8 current codecs)

Command:
```sh
~/.local/ontzip-venv/bin/python experiments/redteam-wave4/tools/run_wave4.py \
  --out-dir experiments/redteam-wave4/results
```
Result (`results/wave4_summary.json`, `results/wave4_report.md`, 796 s):

| Suite | total | serious | counts |
|---|---:|---:|---|
| corrupt | 8 codecs | 0 | 17,074 corruption cases, all `clean_fail` |
| fuzz | 9 | 0 | 720 file+payload cases, 0 serious |
| stream | 10 | 0 | 8 codecs + large_single_record + large_stream, all pass |
| cross_version | 20 | 0 | 20/20 fixtures pass |
| platform | 12 | 0 | 6 ok, 6 skipped (planned features absent) |
| audit | 33 | 22 | 22 defects, 10 ok, 1 info (see §4) |

Corruption matrix detail (exhaustive for containers ≤ 512 B; header + block
header + footer + sampled payload otherwise):
- store 3,892; delta 3,901; vcf 3,388 (exhaustive, 432/433/376 B containers)
- signal 1,178; fastq 1,179; pod5 1,179; bam 1,179; bam2 1,178 (sampled)
- every case rejected cleanly; Blood oracle agreed on valid + sampled mutated
  containers (0 mismatches).

Fuzz detail: 64 file-level mutations + 24 payload mutations per codec (pod5 40
payload) + `raw_len` boundary values (0, 1, 2, 1024, 1025, 64 MiB, 64 MiB+4 MiB,
0xFFFFFFFF); Python/Blood mutation schedule cross-check passed.

Streaming detail (2 MiB blocks, 1T, RSS limit 128 MB; bam2 1 GB):
- 16 MB synthetic inputs: enc RSS 4.9–40.0 MB, dec RSS 8.3–23.4 MB; all codecs
  deterministic (encode twice, 1T == 4T, decode 1T == 4T, `info` stable) and
  block-size independent (1024/4096/65536/1M; pod5 65536/1M; bam2 1M).
- large streams: 64 MB ONTR through store (enc 4.9 / dec 8.5 MB RSS, 31 blocks),
  delta (7.6 / 7.5 MB, 31 blocks), signal-fast (13.3 / 10.8 MB, 16 blocks);
  32 MB FASTQ through fastq (RSS ≤ 14 MB); all SHA-256 round-trips exact.
- large single ONTR record (4M samples, 1M blocks): pass for signal-fast/store/delta.
- truncated / concatenated / broken-pipe streams: no traps.

Quick run (`--quick`, 167 s): `results_quick/wave4_report.md` — corrupt 8/8
(12,700 cases), fuzz 9/9, stream 9 ok + 1 skipped (large_stream skipped in quick),
cross_version 20/20, platform 6 ok + 6 skipped, audit 15 defects (heavy checks
skipped in quick mode).

### 9.2 Conformance baseline

`experiments/redteam-wave4/baseline/conformance/results.json` + `leaderboard.md`:
48 experiments, 97 entries, 15 corpora, **97 pass / 0 fail / 0 probe_failures /
0 skipped**, 1,513/1,513 edge cases pass, build sha256 `e61bf608…`.
All 97 `comp_bytes` equal the previous baseline (`docs/conformance/results.json`,
build `a3fb584c…`), so no size regression or drift on the current build.

Heavy entries re-run on the current build (sizes exact; MB/s under shared-device
contention, load avg 17–51):

| Experiment | Corpus | comp_bytes | bits/unit | enc MB/s | dec MB/s | RSS |
|---|---|---:|---:|---:|---:|---:|
| integrated-cli-fastq-cons-1t | fastq | 81,856,090 | 5.323 b/b | 0.94 | 1.18 | 1.09 GB |
| integrated-cli-fastq-cons-1t | fastq_zymo | 168,120,059 | 4.233 b/b | 2.22 | 1.90 | 1.16 GB |
| integrated-cli-fastq-cons-1t | fastq_16s | 304,824,907 | 4.757 b/b | 1.42 | 2.19 | 1.22 GB |
| integrated-cli-fastq-cons-4t | fastq | 81,856,090 | 5.323 b/b | 0.94 | 1.18 | 1.05 GB |
| integrated-cli-fastq-cons-4t | fastq_zymo | 168,120,059 | 4.233 b/b | 2.22 | 1.90 | 1.16 GB |
| integrated-cli-fastq-cons-4t | fastq_16s | 304,824,907 | 4.757 b/b | 1.42 | 2.19 | 1.20 GB |
| integrated-cli-bam2-4t | bam (tumor) | 103,968,744 | 3.705 b/b | 0.52 | 0.51 | 760 MB |
| integrated-cli-bam2-4t | bam_normal | 47,270,872 | 3.895 b/b | 0.78 | 0.67 | 600 MB |
| integrated-cli-bam2-4t | bam_demo | 37,072,262 | 4.152 b/b | 0.75 | 1.03 | 591 MB |
| integrated-cli-bam2-ref-4t | bam (tumor) | 96,243,396 | 3.430 b/b | 0.53 | 0.51 | 589 MB |
| integrated-cli-bam2-ref-4t | bam_normal | 43,297,186 | 3.568 b/b | 0.79 | 0.66 | 576 MB |
| integrated-cli-bam2-ref-4t | bam_demo | 35,435,672 | 3.969 b/b | 0.76 | 1.03 | 1.03 GB |

The 5 wave-1-only corpora (`pod5_wave1` ×2, `ref_gm` ×3) were run explicitly with
`--corpus` to match the 97-entry baseline set.

## 10. Risks, limitations, next steps

- **New codecs not landed yet**: FAST5, SLOW5/BLOW5, CRAM, BED, VCF v2, FQZ9
  (replaced FQZ6), SCM4, BAMZ v3 are registered and auto-discovered; their builders are ready
  (`formats.py`), but no codec-specific fuzzing has run because the CLI aliases
  do not exist yet. When they land: run `gen_golden.py`, `run_all.sh`, and add
  conformance adapters + root tests.
- **Legacy fixtures missing for FQZ2 and old BAMZ range-coded containers**:
  `golden/` has SKAL, SEDG, SDW1, SLVL, SFSH, FQZ1, STORE. Capture FQZ2 and old
  BAMZ v1 range-coded containers from an old build if available and add to
  `golden/legacy/` (the manifest format is generic).
- **>4 GB streaming**: current large-stream test is 64 MB ONTR / 32 MB FASTQ
  (RSS ~7–12 MB confirms bounded memory); a >4 GB sparse/streaming test needs a
  generator that does not materialize the input in Python.
- **Platform features**: `info --json`, `--profile`, `index`, `recover`, `verify`,
  `extract` are probed and skipped until integrated; the probes assume the CLI
  names in `spec/registry.json` — adjust if the platform thread picks different
  flags/subcommands.
- **Audit defects**: 22 confirmed defects are listed with repro commands in §4;
  they are outside this thread's Wave 1 edit scope (root shared files) and should
  be fixed by the integrator/owners. Re-run `audit_probe.py` after fixes.
- **sig-cm experiment lock**: `experiments/sig-cm/package.lock` pins `verify` to
  the pre-v0.0.25 ref; a fresh Blood harness build fails until `blood pkg update`
  is run there. The baseline conformance run used a cached harness built from a
  scratch copy with an updated lock (no repo edit).

## 11. Wave 2H1 verification (2026-12-28)

Build: `build/ontzip` 8,405,591 B sha256
`caa7a77bae80554eee2bc11f51a2d17fb0a096dd09353a051da9d9d7a9245cbc`
(Blood v0.0.25, macOS arm64). Worktree branch `wave2i` based on `48ab869`.
Red-team numbers below are from the final build after the fixes in §11.3;
conformance entries were measured across Wave 2H1 builds (provenance in §11.2
and the leaderboard header). The machine was shared (load average 15–45), so
MB/s values are pessimistic.

### 11.1 Red-team suites (full, not quick)

Command:
```sh
~/.local/ontzip-venv/bin/python experiments/redteam-wave4/tools/run_wave4.py \
  --bin build/ontzip --out-dir experiments/redteam-wave4/results
```

| Suite | total | serious | counts |
|---|---:|---:|---|
| corrupt | 14 codecs | 0 | 26,266 corruption cases: 26,248 `clean_fail`, 18 `accepted_invalid` (bam2), 0 trap/crash/timeout/silent_corruption |
| fuzz | 19 targets | 0 | 1,648 file+payload cases (1,152 file + 496 payload), 0 serious |
| stream | 20 | 0 | 20 ok (18 codecs + large single record + large stream) |
| cross_version | 30 | 0 | 30/30 golden fixtures pass |
| platform | 24 | 0 | 24/24 platform probes pass |
| audit | 39 | 0 | 38 ok, 1 info, 0 defects |

Corruption matrix detail (exhaustive for containers ≤ 512 B; header + block
header + footer + sampled payload otherwise): store 3,892; signal 1,178; fastq
1,179; delta 3,901; pod5 1,179; bam 1,179; vcf 4,495; bam2 1,178 (1,160 clean +
18 accepted_invalid); fast5 1,179; slow5 1,178; bed 2,191; cram 1,179; fastq-nn
1,179; signal-sf 1,179. Every case was rejected cleanly or accepted without
trap/crash/timeout/silent corruption; the Blood oracle agreed on valid and
sampled mutated containers.

Fuzz detail (64 file-level mutations + 24 payload mutations per codec; pod5/cram/
fastq-nn payload counts differ; raw_len boundary values 0, 1, 2, 1024, 1025,
64 MiB, 64 MiB+4 MiB, 0xFFFFFFFF): store 64/24, signal 32/32 + 24 payload,
fastq 42/22 + 24, delta 64/24, pod5 34/30 + 40, bam 25/39 + 24, vcf 62/2 + 24,
bam2 27/37 + 24, fast5 47/17 + 24, slow5 62/2 + 24, bed 64/24, cram 21/43 + 40,
fastq-nn 13/51 + 56, signal-sf 29/35 + 24, fast5-sf 47/17 + 24, slow5-sf 62/2 + 24,
blow5 34/30 + 24, blow5-sf 34/30 + 24. Python and Blood mutation schedules agreed.

Stream detail: 20/20 pass, 0 serious. 18 codec/format targets (store, signal, fastq, delta, pod5, bam, vcf, bam2, fast5, slow5, bed, cram, fastq-nn, signal-sf, fast5-sf, slow5-sf, blow5, blow5-sf) each passed 1T twice + 1T-vs-4T determinism (fastq-nn is thread-count-dependent by design and skipped for 1T-vs-4T), block-size independence (1024/4096/65536/1M for block codecs; 65536/1M for POD5/FAST5/SLOW5/CRAM/SF; 1M for bam2/fastq-nn), streaming encode+decode RSS, truncated/concatenated containers and broken pipe. RSS limits: 128 MB for store/signal/fastq/delta/pod5/bam/vcf/bed; 1024 MB for whole-file codecs. Peak measured RSS: fast5 191.2 MB enc / 74.5 MB dec; fast5-sf 208.7 / 74.5; blow5 219.1 / 90.2; blow5-sf 225.7 / 90.2; slow5 92.3 / 29.6; slow5-sf 100.4 / 29.6; bam2 25.7 / 12.1 (1 MB input); fastq-nn 100.2 / 99.4 (1 MB); signal-sf 16.9 / 12.9 (4 MB); cram 25.5 / 23.3 (8 MB). `large_single_record` (8 MB ONTR read with 1M blocks; signal-fast/store/delta) and `large_stream` (64 MB ONTR store/delta/signal-fast + 32 MB FASTQ; 31/31/16/16 blocks; enc RSS 5.8/8.0/13.8/11.7 MB) pass. The first stream run failed `bam2` stream decode at the 180 s timeout because the test cache reused the 16 MB BAM input for the 1 MB bam2 target; fixed the cache key to `(kind, target)` and reran clean.

Cross-version: 30 fixtures in `golden/manifest.json` (14 codecs + 4 formats + 4
stream + 8 legacy) decode at 1T and 4T to the recorded raw SHA-256; container
SHA-256 unchanged; codec IDs 0..13 parse under the reference parser.

Platform: 24/24 probes pass — `info --json` schema, profiles, `.oidx` v2 index,
`get-record`/`get-region`/`get-read`/`get-block`, `bam2sam`, `pqt0` routing,
streaming table, `bench-stream`, streaming recover, `verify`, `extract`, ONTC
corpus create/info/list/verify/extract, signal-sf verify/recover/stdin.

Audit: 38 ok + 1 info, 0 defects. New Wave 2H1 probes: `signal_sf_stdin_ontr`,
`signal_sf_multiblock_stdin_recover` (multi-block ONTR SF stdin decode + recover),
in addition to the existing POD5 SF stdin/verify/recover probes.

### 11.2 Conformance additions

`tools/conformance.py` now covers 12 kinds and 25 corpora (added `vcf_tier1`,
`vcf_sup`, `bed_giab`, `bed_pileup`, `cram`, `fast5_paf`, `fast5_ssm1`,
`slow5_test1`, `blow5_uhr`, `blow5_paf`). New edge-case suites: BED (12), CRAM
(17, SAM compared to `samtools view -h --no-PG -T ref` after stripping
regenerated MD/NM tags and sorting optional tags), FASTQ-NN (13), FAST5 (6),
SLOW5 (6). New CLI adapters: `integrated-cli-bed-4t`,
`integrated-cli-cram-4t`, `integrated-cli-signal-sf-ss-4t`,
`integrated-cli-signal-sf-plasmid-4t`, `integrated-cli-signal-sf-chrom-4t`,
`integrated-cli-fastq-nn-gm-4t`, `integrated-cli-fastq-nn-zymo-4t`,
`integrated-cli-fastq-nn-16s-4t`, `integrated-cli-fast5-4t`,
`integrated-cli-fast5-sf-4t`, `integrated-cli-slow5-4t`,
`integrated-cli-blow5-4t`, `integrated-cli-blow5-sf-uhr-4t`,
`integrated-cli-blow5-sf-paf-4t`; `integrated-cli-auto-4t` also covers BED;
`integrated-cli-vcf-*` covers `vcf_tier1`/`vcf_sup`; `integrated-cli-pod5-*`
keeps `pod5_wave1`; `integrated-cli-ref-*` keeps `ref_gm`.

New-entry results (exact sizes match the handoffs; entries were measured across
Wave 2H1 builds — per-entry provenance is in `results.json` and the leaderboard
header; ref and fastq-nn zymo/16s were rerun on the final `caa7a77b…` build):

| Experiment | Corpus | Compressed B | bits/unit | Edges |
|---|---|---:|---:|---:|
| `integrated-cli-bed-4t` | bed_giab | 10,745,826 | 14.678 b/line | 12/12 |
| `integrated-cli-bed-4t` | bed_pileup | 7,134,583 | 10.898 b/line | 12/12 |
| `integrated-cli-cram-4t` | cram | 109,229,271 | 3.892 b/base | 17/17 +2/2 |
| `integrated-cli-signal-sf-ss-4t` | signal | 55,681,095 | 6.447 b/sample | 9/9 |
| `integrated-cli-signal-sf-plasmid-4t` | pod5 | 502,598,132 | 6.147 b/sample | 15/15 |
| `integrated-cli-signal-sf-chrom-4t` | pod5_wave1 | 226,801,532 | 6.417 b/sample | 15/15 |
| `integrated-cli-fastq-nn-gm-4t` | fastq | 77,103,847 | 5.014 b/base | 13/13 +2/2 |
| `integrated-cli-fastq-nn-zymo-4t` | fastq_zymo | 155,630,021 | 3.919 b/base | 13/13 +2/2 |
| `integrated-cli-fastq-nn-16s-4t` | fastq_16s | 287,299,511 | 4.484 b/base | 13/13 +2/2 |
| `integrated-cli-fast5-4t` | fast5_paf | 93,610,396 | 5.012 b/byte | 6/6 |
| `integrated-cli-fast5-4t` | fast5_ssm1 | 55,685 | 1.679 b/byte | 6/6 |
| `integrated-cli-fast5-sf-4t` | fast5_paf | 92,945,118 | 4.977 b/byte | 6/6 |
| `integrated-cli-slow5-4t` | slow5_test1 | 4,048,238 | 1.597 b/byte | 6/6 |
| `integrated-cli-blow5-4t` | blow5_uhr | 655,761,223 | 7.292 b/byte | 6/6 |
| `integrated-cli-blow5-4t` | blow5_paf | 92,604,020 | 7.599 b/byte | 6/6 |
| `integrated-cli-blow5-sf-uhr-4t` | blow5_uhr | 644,904,128 | 7.171 b/byte | 6/6 |
| `integrated-cli-blow5-sf-paf-4t` | blow5_paf | 91,909,804 | 7.542 b/byte | 6/6 |

Existing entries re-run on Wave 2H1 builds (fast set): VCF3 GIAB 21,033,368 B
(was 28,733,103 B VCF2), VCF Tier1/SUP (10,472,603 B / 1,131.990 b/record and
20,641,831 B / 4,611.798 b/record, 19/19), BAM/BAM-ref, auto (including VCF3 and
BED), signal modes, FASTQ/FQZ4, POD5, table, ref. Heavy entries (`fastq-cons`
1t/4t, `bam2` 4t/ref 4t) were re-run separately; see
`docs/conformance/results.json` and `leaderboard.md` for the final entry set and
build provenance. Entries measured on earlier builds are listed in the
leaderboard header; the final build sha is `caa7a77b…`.

ONTC 16-member archive (16 members, 3 refs; SV VCFs `auto` BGZF recipe, demo.bam
bam2, demo_tumor bam v1, demo_normal bam2, giab vcf, pileup bed,
zymo/plasmid_basecalls fastq-cons, plasmid_556 pod5, uhr blow5, fast5 fast5,
CRAM raw): **1,774,404,688 B**,
sha256 `2e0e5fa7981ce0600fa78452fc80727391c8cda26e4cb5c4dedbcd1fe6880189`.
Encode: 1,639.68 s real / 2,706.13 s user, max RSS 3,213,377,536 B (peak
footprint 3,155,168,256 B); 229,049 chunks, 307 blocks, unique 2,577,878,875 B,
dup_saved 94,548,520 B, chunk_refs 243,685, blocks_raw 2,577,878,875 B,
blocks_comp 1,768,036,089 B, meta_raw 8,919,218 B, meta_comp 6,368,503 B.
`corpus verify` OK all 16 members (SHA-256 match; 834.75 s real / 1,983.14 s
user, max RSS 3,191,848,960 B, peak footprint 3,146,206,184 B). Member content
sizes match PLATFORM §16 exactly. The archive is +178,754 B (+0.010%) vs
PLATFORM §16's 1,774,225,934 B with the same 16 members, 3 refs, 229,049 chunks,
307 blocks, unique bytes and dedup: the difference is compressed block bytes
(+158,253 B), compressed metadata (+20,501 B) and raw metadata (+9 B), i.e.
zstd/metadata encoding differences between builds, not a content difference.

### 11.3 Bugs found and fixed in Wave 2H1

All fixes are in the worktree root (branch `wave2i`), with full root gates
re-run after the final edit (`blood check`, `blood lint` 0, `blood test`
257/257, `blood build -o build/ontzip`, `./build/ontzip selftest` 33/33,
`make linux` static x86-64 build).

1. **Codec 13 (signal-sf) platform support** — `src/platform/index.blood`
   `entries_contiguous` accepted codecs only ≤ 12 and `decode_payload_at` had no
   codec 13 branch; `verify`/`recover`/`get-block` failed on SF containers.
   Added codec 13 handling (`ontzip.signal.sf.decode_into` for SF01 block 0) and
   `verify_file` whole-file SF decode for ONTR/POD5.
2. **signal-sf multi-block ONTR stdin decode** — `dec - -` on a multi-block ONTR
   SF container failed with `signal-sf block decode failed` because streaming
   decode called block-level `decode_into` on block 1 (which has no model/header).
   `dispatch_decode` now spools ONTR SF (`SF01` payload magic) stdin to a temp
   file and calls whole-file `decode_file`, matching the existing POD5 SF path.
3. **signal-sf multi-block ONTR recover** — `recover` reported block 1 corrupt
   and recovered only block 0; generalized `recover_sf_pod5` to `recover_sf`
   for both ONTR and POD5 SF.
4. **POD5 single read > 33.5M samples** — `src/pod5/container.blood` rejected a
   34M-sample read with `TooLarge`; `encode_layout` now computes the needed
   block size and caps the effective block size at `MAX_BLOCK_SIZE` with the
   ONTR extension allowance.
5. **BAM/VCF encode RSS scaling with `--threads`** — `src/bam/stream.blood` and
   `src/vcf/stream.blood` used `batch = threads`; capped at `min(threads, 4)`
   (audit probe, 16 MB BAM 1M blocks: 77.1 MB @4T vs 77.3 MB @64T; VCF 29.8 vs
   31.5 MB).
6. **CRAM empty/NUL read names** — `src/cram/cram_native.c` synthesized
   `ontzip.cram:N` for empty read names and accepted embedded NULs; the encoder
   now rejects empty or NUL-containing BAM read names cleanly, and the decoder
   preserves an empty read name from CRAM instead of synthesizing one.
7. **CRAM all-match records** — a read matching the reference with zero features
   decoded with `*` CIGAR and NUL/empty sequence because the decoder skipped
   match reconstruction when FC/FP blocks were absent; fixed `decode_seq_record`
   to reconstruct the full match when no features exist.
8. **CRAM empty header** — an empty BAM header decoded to a single newline;
   fixed to emit nothing for a zero-length header.
9. **CRAM mate fields** — `RNEXT`/`PNEXT`/`TLEN` were dropped (hardcoded MF=0,
   NS=-1, NP=0, TS=0); now preserves `next_refID`/`next_pos`/`tlen`, including
   `PNEXT` when `next_refID == -1` (BAM next_pos can be set on unmapped reads),
   and no longer clears `mate_ref_id` for unpaired records.
10. **CRAM malformed header** — BAM header text containing NUL bytes is now
    rejected cleanly instead of being parsed with `strlen`/`strchr`.
11. **SLOW5 numeric overflow trap** — `parse_u64_field` in
    `src/slow5/codec.blood` trapped (`integer_overflow`) on mutated SLOW5 input;
    now saturates and rejects a record whose declared sample count exceeds its
    signal text length.
12. **Audit probe expectations** — updated for intended Wave 2 behavior: VCF3
    auto routing, SCM3 max-mode routing, gzip FASTQ rejection, PQT0 table
    routing, POD5 header codec ID 1 (documented), table/bench streaming RSS
    probes, and new signal-sf stdin/recover probes.
13. **Headerless VCF detection** — `looks_like_vcf` only recognized
    `##fileformat=V`/`#CHROM` headers, so headerless VCF records on stdin were
    detected as generic and `enc --codec vcf` failed with
    `CodecError.Unsupported { codec: 6 }` (the `no_header` conformance edge
    case). Added a strict record-line heuristic (>=8 tab columns, numeric POS,
    base REF, allele ALT, numeric/dot QUAL) for raw and BGZF first members;
    BED lines are rejected by the REF/ALT/QUAL checks.
14. **Long-read FASTQ stdin detection** — Wave 2G2's `encode_file` peeked only
    `PEEK_BYTES` (262,144 B) before `detect_format`; a 262,144-base FASTQ read
    (524,296 B with header/quality) on stdin was detected as generic and
    `enc --codec fastq --ref` failed with `--ref is only supported for FASTQ
    and BAM inputs` (the `long_read_256k` ref edge case, which passed on the
    Wave 2+3 build). Restored the 4 MiB `FASTQ_PEEK_MAX` extension when the
    peek starts with `@` and is still generic; ref entries were rerun on the
    final build.

Fuzz repro inputs for the fixed CRAM/SLOW5 findings are kept in
`experiments/redteam-wave4/findings/` (`fuzz_cram_*`, `fuzz_slow5*`).

### 11.4 What is left for H2

- Re-run the two heavy conformance groups (`integrated-cli-fastq-cons-1t/4t`,
  `integrated-cli-bam2-4t`, `integrated-cli-bam2-ref-4t`) on the final build if
  a single-build leaderboard is required; current results may include entries
  measured on earlier builds (visible in the leaderboard header).
- Update stale docs: `docs/USAGE.md` still describes `signal-scm` as SCM1 (now
  SCM3 max mode) and `docs/PLATFORM.md` registry table lacks the codec 13 row;
  signal-sf verify/recover docs need the ONTR multi-block behavior.
- Final Wave 2 benchmarks/report (H2) and any remaining root test additions
  (`tests/*.blood`) for the new codecs/platform features.
- ONTC archive verification is complete in this thread (16/16 members OK, see
  §11.2); the archive itself is scratch and not committed.

## 12. Wave 2H1b verification — FQZ9 codec 12 refresh (2026-12-28)

Build: `build/ontzip` 8,488,147 B sha256
`4014baefe001cd482ebdb832e030818fcf2dd0884c85017a17c9015d73602bd2`
(Blood v0.0.25, macOS arm64). Worktree branch `wave2l` based on `7bf9b08` (main,
Wave 2G3 FQZ9 root). The machine was shared, so MB/s values are pessimistic.

### 12.1 What changed for codec 12

Main `7bf9b08` replaced FQZ6 with FQZ9 in root codec 12: `--codec fastq-nn`,
alias `fqz9` (`--codec fqz6` is now `unknown codec`), payload magic `FQZ9`,
registry `format_version` 2, archive version 1, FQZ6 archives are not decodable
(magic replaced by `FQZ9`). Models: built-in gm
`models/gm_fast2_dim2n_h192_all.bin` (embedded as `src/ffi/fqz9_model.h`),
`models/zymo_fast2_dim2n_h192_all.bin`, `models/16s_fast2x2_h192_all.bin`.

Harness refresh:

- `experiments/redteam-wave4/spec/registry.json`: codec 12 `cli` is
  `["fastq-nn", "fqz9"]`, `payload_magics` `["FQZ9"]`, `model`
  `models/gm_fast2_dim2n_h192_all.bin`; codec 2 notes updated (FQZ6 archives not
  decodable).
- `src/spec.blood` + `src/main.blood` + `tools/ref.py`: FQZ9 payload magic
  (`fastq:fqz9`) and `fqz9` alias added; FQZ6 remains recognized as a legacy
  magic (`fastq:fqz6`) for sniffing only. Blood tests 12/12, `ref.py` self-test
  ok.
- `tools/formats.py` / `tools/stream_test.py`: FQZ9 docstring and `fqz9` alias
  tuples (synthetic FASTQ quality bytes 35..74 stay inside the FQZ9 gm alphabet
  34..121,123).
- `tools/gen_golden.py`: reuses existing `golden/legacy_*.ontz` fixtures when the
  scratch `experiments/redteam/build/` sources are absent in a fresh worktree, so
  the 8 legacy fixtures stay in the manifest.
- `golden/golden_fastq_nn.ontz` regenerated as FQZ9: 364,397 B, 335 blocks, raw
  720 B, payload magic `fastq:fqz9` (was 426,088 B FQZ6). `golden_pod5.ontz` was
  also regenerated (the POD5 writer embeds non-deterministic bytes; container
  size unchanged at 15,075 B). There was no separate legacy FQZ6 fixture in
  `golden/`; the FQZ6 golden was the old `golden_fastq_nn.ontz`, now replaced by
  FQZ9. FQZ6 archives are documented as not decodable (version bump).
- `tools/conformance.py`: fastq-nn adapters use the FQZ9 model paths
  (`models/zymo_fast2_dim2n_h192_all.bin`,
  `models/16s_fast2x2_h192_all.bin`; gm built-in
  `gm_fast2_dim2n_h192_all`), assert payload magic `FQZ9` and exact container
  sizes 77,103,847 / 155,630,021 / 287,299,511 B as extra checks, and keep the
  13-case edge suite.

### 12.2 Red-team suites (full, not quick)

Command:
```sh
~/.local/ontzip-venv/bin/python experiments/redteam-wave4/tools/run_wave4.py \
  --bin build/ontzip --out-dir experiments/redteam-wave4/results
```

| Suite | total | serious | counts |
|---|---:|---:|---|
| corrupt | 14 codecs | 0 | 26,266 cases: 26,248 `clean_fail`, 18 `accepted_invalid` (bam2), 0 trap/crash/timeout/silent_corruption |
| fuzz | 19 targets | 0 | 1,648 cases (1,152 file + 496 payload), 0 serious |
| stream | 20 | 0 | 20 ok (18 codecs + large single record + large stream) |
| cross_version | 30 | 0 | 30/30 golden fixtures |
| platform | 24 | 0 | 24/24 probes |
| audit | 39 | 0 | 38 ok, 1 info, 0 defects |

`serious_total=0`. Codec 12 detail:

- corrupt fastq-nn: 1,179 `clean_fail` (container 364,422 B, 335 blocks, payload
  magic `fastq:fqz9`, Blood oracle valid, 0 oracle mismatches).
- fuzz fastq-nn: file 13 `accepted_invalid` + 51 `clean_fail`, payload 56
  `clean_fail`, 0 serious.
- stream fastq-nn: 1,000,035 B input, 1M block size ok (1 block), determinism ok
  (1T-vs-4T skipped by design), payload magic `fastq:fqz9`, enc RSS 99.7 MB /
  dec RSS 99.1 MB (limit 1024 MB), enc 1.22 s / dec 1.17 s.
- cross_version `golden_fastq_nn`: pass, codec 12, magic `fastq:fqz9`, 335
  blocks, raw 720 B, decoded at 1T and 4T to the recorded SHA-256.
- `results/audit_probe.json` + `audit_probe.log` refreshed on the final build
  (38 ok, 1 info, 0 defects).

### 12.3 Conformance (fastq-nn group, final build)

Command:
```sh
tools/conformance.sh --experiment integrated-cli-fastq-nn-gm-4t \
  --experiment integrated-cli-fastq-nn-zymo-4t \
  --experiment integrated-cli-fastq-nn-16s-4t --out-dir docs/conformance
```

3 codecs tested, all passed, 0 failures; `docs/conformance/results.json` and
`leaderboard.md` updated (build `4014baef…`, 2026-12-28T14:07:27Z; 122 entries /
62 experiments / 25 corpora, 0 failures):

| Experiment | Corpus | Compressed B | Ratio | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Edges |
|---|---|---:|---:|---:|---:|---:|---:|---|
| `integrated-cli-fastq-nn-gm-4t` | fastq | 77,103,847 | 3.20x | 5.014 | 2.4 | 2.3 | 1.31 GB | 13/13 +2/2 |
| `integrated-cli-fastq-nn-zymo-4t` | fastq_zymo | 155,630,021 | 4.57x | 3.919 | 3.2 | 3.2 | 3.33 GB | 13/13 +2/2 |
| `integrated-cli-fastq-nn-16s-4t` | fastq_16s | 287,299,511 | 3.62x | 4.484 | 2.5 | 2.4 | 5.40 GB | 13/13 +2/2 |

The `+2/2` extra checks are payload magic `FQZ9` and the exact expected container
size; all three round-trip byte-exactly to the corpus SHA-256 (`417e1b94…`,
`4fb5bda6…`, `d8ea3349…`). The other 119 conformance entries were not rerun on
the final build (provenance per entry is in `results.json` and the leaderboard
header: 12 on `caa7a77b…`, 62 on `92c47e20…`, 45 on earlier builds).

### 12.4 Gates

- `experiments/redteam-wave4`: `blood check`, `blood lint` (0 findings),
  `blood test` (12/12), `blood build -o build/redteam-wave4`,
  `./build/redteam-wave4 selftest` (5/5), `python3 tools/ref.py` ok.
- Root: `blood check` ok, `blood lint` 0 findings, `blood test` 257/257,
  `blood build -o build/ontzip` (8,488,147 B sha256 `4014baef…`, identical to
  the binary used for the conformance and red-team runs), `./build/ontzip
  selftest` 33/33, `make linux` static x86-64 ELF `build/ontzip-linux`
  8,427,592 B sha256
  `b4ae1f3c7b9920ee41abac3ae10253afbe3ff4430433da6bdab8b77eec4812bd`.
- Note: `blood` refuses the `corpora` symlink in the package root ("is a
  symbolic link, and a load reads only a package's own regular files"), so root
  gates were run with the symlink temporarily moved aside; `blood test` needs
  `corpora/chrom_acc_576.pod5` and `corpora/wave2/demo.bam`, so a temporary real
  `corpora/` directory with those two files (APFS clones) was used for the test
  run and removed afterwards; the symlink was restored.

## 13. Wave 2H2a verification — final integrated build (2026-12-28)

Build: `build/ontzip` 10,143,027 B sha256
`0cbad2c8451dec32a0b24aaf1b1baa7daa7b72c86b462f60bb5174495915ceab`
(Blood v0.0.25, macOS arm64). Worktree branch `wave2p` based on `2112a80` (main,
Wave 4A legacy decode root). The machine was shared with concurrent heavy
benchmarks, so MB/s values are pessimistic; sizes, hashes and verdicts are
deterministic. The suites were re-run on the final main build `2ed84946…`
(`ca1e896` + Wave 2H2a docs; see §13.5) with identical results.

### 13.1 What changed in the harness

- **SF v3 (codec 13)**: `spec/registry.json` notes describe SF01 v2 (36-byte
  header), P5MD v1/v2 + SFMD v3 + SFEB v1 + P5SG v2/v1 + P5FB v1, and SF v2
  (SF01 v1, SFMD v2) as decode-only legacy; `SFEB` added to codec 13
  `payload_magics`. `src/spec.blood`, `src/main.blood` and `tools/ref.py` add
  the `signal:sfeb` payload magic (Blood tests 12/12, `ref.py` self-test ok).
- **FQZ9 v2 (codec 12)**: registry codec 12 gains a `variants` entry
  `fastq-nn-v2` (alias `fastq-nn`, `extra_args: ["--random-access"]`).
  `tools/common.py` (`entry_variants`), `corrupt.py`, `fuzz_wave4.py` and
  `stream_test.py` run the variant as its own target; `fuzz_wave4.py` also fixes
  the `--codecs`/`--formats` filter.
- **Golden fixtures (`tools/gen_golden.py`)**: existing fixtures are preserved
  unless `--force`; `golden_signal_sf` stays as the SF v2 legacy fixture
  (`legacy=True`, `payload_version=1`). New fixtures captured on the final
  build: `golden_signal_sf3.ontz` (38,572 B, SF01 v2, raw 188 B),
  `golden_signal_sf3_pod5.ontz` (45,776 B, P5MD v2 + SFMD v3 + SFEB v1 +
  P5SG v2, raw 16,456 B), `golden_fastq_nn_v2.ontz` (367,483 B, FQZ9 v2
  `--random-access --chunk-bases 1024`, 2 chunks, raw 4,512 B). The 14 Wave 4A
  legacy fixtures (`fqz2`, `fqz4v1`, `fqz6`, `vcf1`, `vcf2`, `bedz1`,
  `bedz1_18`, `bamz2`, `bamz3`, `bamz2_ref`, `bamz3_ref`, `sf2`, `sf2_pod5`,
  `sf2_pod5_fb`) plus `legacy_ref.fa` were copied from `tests/fixtures/legacy/`;
  `cross_version.py` supports `ref_file`. Manifest: 47 fixtures (21 legacy).
- **Platform probes (`tools/platform_test.py`)**: `probe_random_access`
  (`fqz9_v2_random_access`, `fast5_random_access`, `slow5_random_access`,
  `blow5_random_access`), `probe_sf_v3` (`signal_sf_v3_ontr`,
  `signal_sf_v3_pod5`), `probe_legacy_decode` (`legacy_decode_paths`, 16 legacy
  fixtures) — 24 → 31 probes.

### 13.2 Red-team suites (full, not quick)

Command:
```sh
experiments/redteam-wave4/tools/run_all.sh
```
(Blood oracle gates: `blood check` ok, `blood lint` 0 findings, `blood test`
12/12, `blood build -o build/redteam-wave4`, `selftest` 5/5; then
`run_wave4.py --bin build/ontzip`.)

| Suite | total | serious | counts |
|---|---:|---:|---|
| corrupt | 15 codecs | 0 | 27,445 cases: 27,427 `clean_fail`, 18 `accepted_invalid` (bam2), 0 trap/crash/timeout/silent_corruption |
| fuzz | 20 targets | 0 | 1,768 cases (1,216 file + 552 payload), 0 serious |
| stream | 21 | 0 | 21 ok (19 codecs + large single record + large stream) |
| cross_version | 47 | 0 | 47/47 golden fixtures (21 legacy) |
| platform | 31 | 0 | 31/31 probes |
| audit | 39 | 0 | 38 ok, 1 info, 0 defects |

`serious_total=0`. New-target detail:

- corrupt fastq-nn-v2: 1,179 `clean_fail` (FQZ9 v2 container, 0 oracle
  mismatches).
- fuzz fastq-nn-v2: file 13 `accepted_invalid` + 51 `clean_fail`, payload 56
  `clean_fail`, 0 serious.
- stream fastq-nn-v2: determinism ok, info ok, 1M block size ok (1 block),
  enc RSS 109.9 MB / dec RSS 99.6 MB (limit 1024 MB), enc 1.79 s / dec 1.65 s.
- cross_version new fixtures: `golden_signal_sf3` (SF01 v2, 1 block, raw
  188 B), `golden_signal_sf3_pod5` (P5MD v2 + SFMD v3 + SFEB v1 + P5SG v2,
  4 blocks, raw 16,456 B), `golden_fastq_nn_v2` (FQZ9 v2, 338 blocks, raw
  4,512 B), `golden_signal_sf` (SF v2 legacy, SF01 v1, raw 188 B); all decode
  at 1T and 4T to the recorded raw SHA-256. The 14 legacy fixtures decode
  byte-exactly (with `--ref` for the `_ref` variants).
- platform: `fqz9_v2_random_access` (sidecar `.oidx` version 2, 4 records,
  `get-record`/`get-read` 180 B, full decode), `fast5_random_access` (2
  records), `slow5_random_access` (2 records), `blow5_random_access` (sidecar
  version 2, 2 records, `get-record` 83 B), `signal_sf_v3_ontr` (SF01 v2),
  `signal_sf_v3_pod5` (blocks P5MD 2, SFMD 3, SFEB 1, P5SG 2; verify ok),
  `legacy_decode_paths` (16 legacy fixtures, 0 bad).
- `results/audit_probe.json` + `audit_probe.log` refreshed on the final build
  (38 ok, 1 info, 0 defects).

### 13.3 Conformance + legacy (final build)

- `tools/conformance.py`: harness copy now includes `third_party/` (needed by
  the integrated-signal/integrated-fastq harnesses); `build_blood_harness`
  parses `needs { ... }` and wraps calls in `provide { ... } { ... }`; SF v3
  adapters assert payload magic `SF01`/`P5MD` and exact sizes (ss 55,669,815 B;
  plasmid fast64 502,486,508 B; chrom 226,750,552 B; plasmid v3 498,773,529 B);
  new `integrated-cli-signal-sf-plasmid-v3-8t` (model_plasmid_v3.sfm,
  `--sf-ad-lr-w 0.000001 --sf-ad-group-mode 1 --threads 8`) and
  `integrated-cli-fastq-nn-v2-gm-4t` (`--codec fastq-nn --random-access
  --threads 4`, expected 78,225,912 B, magic `FQZ9`); heavy timeouts raised for
  shared-machine contention.
- `docs/conformance/results.json` + `leaderboard.md` refreshed on the final
  build (see `docs/conformance/README.md`).
- `tools/legacy_conformance.py`: 48 passed, 0 failed (13 legacy, 35 current);
  `docs/conformance/legacy_fixtures.{json,md}` refreshed with the final build
  sha256.

### 13.4 Gates

- Root: `blood check` ok, `blood lint` 0 findings, `blood test` 263/263,
  `blood build -o build/ontzip` (10,143,027 B sha256 `0cbad2c8…`, identical to
  the binary used for the conformance and red-team runs), `./build/ontzip
  selftest` 34/34, `make linux` static x86-64 ELF `build/ontzip-linux`
  10,252,136 B sha256
  `616a7034b334130934943ccc740132dd01884974cc3a532c79e44c092baaaa7d`.
- `experiments/redteam-wave4`: `blood check`, `blood lint` (0 findings),
  `blood test` (12/12), `blood build -o build/redteam-wave4`, `selftest` (5/5),
  `python3 tools/ref.py` ok.
- Note: root gates were run with the `corpora` symlink temporarily moved aside
  (Blood refuses symlinks in the package root) and a temporary real `corpora/`
  directory with hardlinks to `chrom_acc_576.pod5` and `wave2/demo.bam` for
  `blood test`; the symlink was restored afterwards.

### 13.5 Final main build re-run (`2ed84946…`, 2026-12-29)

Main advanced after the Wave 2H2a runs: `b2feaf3` (Wave 2H2b docs) and
`ca1e896` (Wave 5G: docs + POD5 `get-read` ONTR header UUID patch in
`src/platform/index.blood` + test). `wave2p` was rebased onto `ca1e896`; the
final build is `build/ontzip` 10,143,027 B sha256
`2ed8494625a3c7559968b8ff71aba5d3a20a78e41a8f8605fb4dbae03b6e2e04`
(`build/ontzip-linux` 10,252,136 B sha256
`4232ddd2a1ebfd2d831707a2de3bd863e6df58983ee4849bcf55e420bf1bd561`). Codec
encode/decode paths are unchanged from `0cbad2c8…` (only `Reader.read_read`
patches the POD5 ONTR header UUID), so the conformance sizes/SHAs in §13.3 and
`docs/conformance/results.json` (measured on `0cbad2c8…`) are identical.

Re-run on `2ed84946…`:

- Root gates: `blood check` ok, `blood lint` 0 findings, `blood test` 263/263,
  `blood build -o build/ontzip` (hash above), `./build/ontzip selftest` 34/34,
  `make linux` (hash above).
- `experiments/redteam-wave4/tools/run_all.sh`: Blood gates ok (12/12, 5/5);
  corrupt 15/15 codecs (27,445 cases), fuzz 20/20 targets (1,768 cases), stream
  21/21, cross_version 47/47, platform 31/31, audit 39 (38 ok, 1 info, 0
  defects); `serious_total=0`. `results/wave4_summary.json` records build
  `2ed84946…`; `results/audit_probe.json` + `audit_probe.log` refreshed (38 ok,
  1 info).
- `tools/legacy_conformance.py`: 48 passed, 0 failed (13 legacy, 35 current);
  `docs/conformance/legacy_fixtures.{json,md}` regenerated on `2ed84946…`.
- `tools/conformance.py --wave2 --experiment integrated-signal --experiment
  integrated-fastq` (D7 harness check on the final tree): 4/4 passed —
  integrated-signal 56,055,846 B (9/9), integrated-fastq 84,033,923 /
  173,643,218 / 337,237,778 B (18/18), all on `2ed84946…`.

### 13.6 Wave 5 H2c final verification (`718cb91`, `dedfa4da…`, 2026-12-29)

Final integrated Wave 5 main `718cb91` (Wave 5F/5G/H2a/5C/5D/5B; `main == origin/main`).
Build: `build/ontzip` 10,209,715 B sha256
`dedfa4dacd53799cf4240b00402d67552db7484ab0cf770be2d7a393f373f457`;
`build/ontzip-linux` 10,284,304 B static x86-64 ELF sha256
`d7f5c97c5e2e49f959a5b26ae25081ccf23014bf210789ccd850eb6febae8ccc`.
Root gates on `718cb91`: `blood check` ok, `blood lint` 0 findings, `blood test --timeout 120`
268/268 (with the `corpora` hardlink workaround), `blood build -o build/ontzip` (hash
above), `./build/ontzip selftest` 34/34, `make linux` (hash above).

Re-run on `dedfa4da…` (2026-12-29T10:13Z–10:37Z):

- `experiments/redteam-wave4`: `blood check` ok, `blood lint` 0 findings, `blood test`
  12/12, `blood build -o build/redteam-wave4`, `selftest` 5/5.
- `python3 experiments/redteam-wave4/tools/run_wave4.py --bin build/ontzip --out-dir
  experiments/redteam-wave4/results` and `tools/audit_probe.py --bin build/ontzip --out
  experiments/redteam-wave4/results/audit_probe.json`: `serious_total=0`.
  corrupt 15 codecs / 27,445 cases (27,411 `clean_fail`, 34 `accepted_invalid` bam2,
  0 trap/crash/timeout/silent_corruption); fuzz 20 targets / 1,768 cases (1,216 file:
  776 `accepted_invalid` + 440 `clean_fail`; 552 payload `clean_fail`); stream 21/21;
  cross_version 47/47 (21 legacy); platform 31/31; audit 39 probes (38 ok, 1 info,
  0 defects). `results/wave4_summary.json` records build `dedfa4da…`; all
  `results/*.json`, `run.log`, `wave4_report.md`, `audit_probe.json` and
  `audit_probe.log` refreshed.
- Note: bam2 corrupt `accepted_invalid` is 34 (vs 18 on pre-Wave-5B builds; BAMZ v4
  changes, non-serious/allowed); total corrupt cases are unchanged at 27,445.
- `python3 tools/legacy_conformance.py`: 48/48 passed (13 legacy, 35 current);
  `docs/conformance/legacy_fixtures.{json,md}` regenerated on `dedfa4da…`.
- `python3 tools/conformance.py --wave2` (chunked with `--experiment` / `--out-dir`):
  64 experiments / 125 entries / 25 corpora, 0 failures, 0 probe failures, 14 skipped;
  every entry `build_sha256=dedfa4da…` (no old-build rows);
  `docs/conformance/{results.json,leaderboard.md,README.md}` refreshed.
- Machine load during the run was ~5–180 (concurrent Wave 6 jobs); sizes, SHA-256
  round-trips and edge cases are deterministic, timings are pessimistic.

### 13.7 Wave 6 H2d final verification (`f4d7613`, `1378263d…`, 2026-12-30)

Final integrated main `f4d7613` (Wave 6A FQZ10 + Wave 6B BAMZ v5 + Wave 6C VCF4 + Wave 6E
ONTC v2 + Blood v0.0.26 upgrade `ca259e0` + Wave 6D BEDZ v3 docs `88c67fb` + Wave 7A ONTC
joint FASTQ+BAM recipe BFQ1; `main == origin/main` at verification start). `origin/main`
advanced from `88c67fb` to `f4d7613` while the initial Wave 6 H2d verification on `88c67fb`
(Blood v0.0.26 upgrade build `30f2587b…`, 11,482,227 B / `a0bd169e…`, 11,528,344 B) was in
progress; the final gates, conformance matrix, legacy fixtures and red-team suites were all
re-run on `f4d7613`. Build: `build/ontzip` 11,515,395 B sha256
`1378263de00283cb75114c6390e33a2e6be68d2e27f89ccf34cdaa9b61d8f251`;
`build/ontzip-linux` 11,572,696 B static x86-64 ELF sha256
`019cbbab3e05395d48b6ff1a123cd13790ae339fbf5daa3e1d5b33c9d9d5cb6a`.
Root gates on `f4d7613`: `blood check` ok, `blood lint` 0 findings, `blood test --timeout 120`
274/274 (with the `corpora` hardlink workaround), `blood build -o build/ontzip` (hash
above), `./build/ontzip selftest` 34/34, `make linux` (hash above).

Re-run on `1378263d…` (2026-12-30T02:27:04Z–02:44:59Z):

- `experiments/redteam-wave4`: `blood check` ok, `blood lint` 0 findings, `blood test`
  12/12, `blood build -o build/redteam-wave4`, `selftest` 5/5.
- `python3 experiments/redteam-wave4/tools/run_wave4.py --bin build/ontzip --out-dir
  experiments/redteam-wave4/results` and `tools/audit_probe.py --bin build/ontzip --out
  experiments/redteam-wave4/results/audit_probe.json`: `serious_total=0`.
  corrupt 15 codecs / 27,437 cases (27,387 `clean_fail`, 50 `accepted_invalid` bam2,
  0 trap/crash/timeout/silent_corruption); fuzz 20 targets / 1,768 cases (1,216 file:
  776 `accepted_invalid` + 440 `clean_fail`; 552 payload `clean_fail`); stream 21/21;
  cross_version 47/47 (21 legacy); platform 31/31 (includes the `corpus_ontc` probe on the
  Wave 7A binary); audit 39 probes (38 ok, 1 info, 0 defects). `results/wave4_summary.json`
  records build `1378263d…`; all `results/*.json`, `run.log`, `wave4_report.md`,
  `audit_probe.json` and `audit_probe.log` refreshed.
- Test-harness fixes (stale Wave 5 expectations, not runtime changes): `audit_probe.py`
  expected `auto` on tiny VCF to emit magic `VCF3`; Wave 6C makes the encoder emit `VCF4`
  (verified byte-exact round-trip, `info --json` reports `VCF4`), so the expectation was
  updated to `VCF4`. `tools/conformance.py` expected the Wave 5 FQZ9 container sizes for
  `--codec fastq-nn`; Wave 6A emits FQZ10 (same `FQZ9` magic) so the exact-size
  expectations were updated to FQZ10 (see §13.7 conformance note below).
- Note: bam2 corrupt `accepted_invalid` is 50 (vs 34 on Wave 5 H2c / BAMZ v4; BAMZ v5
  changes; non-serious/allowed); corrupt cases total 27,437 vs 27,445 (vcf 4,486 and
  bam2 1,179; generated mutation counts follow the new VCF4/BAMZ v5 container lengths).
- `python3 tools/legacy_conformance.py --bin build/ontzip`: 49/49 passed (15 legacy,
  34 current); `docs/conformance/legacy_fixtures.{json,md}` regenerated on `1378263d…`.
- `python3 tools/conformance.py --wave2` (chunked with `--experiment` / `--out-dir`):
  64 experiments / 125 entries / 25 corpora, 0 failures, 0 probe failures, 14 skipped;
  every entry `build_sha256=1378263d…` (no old-build rows); tested
  02:27:10Z–04:07:45Z; `docs/conformance/{results.json,leaderboard.md,README.md}`
  refreshed.
- Machine load during the run was ~16–42 (concurrent Wave 7 sibling jobs); sizes,
  SHA-256 round-trips and edge cases are deterministic, timings are pessimistic.

### 13.8 Wave 7C H2e final verification (`428fc7e`, `8494d77e…`, 2026-12-30)

Final main `428fc7e5193386585ad813c41ca57a6498bc9d25` ("Upgrade to Blood v0.0.28", on top of
Wave 7C `ec03fac` ONTC cross-member CRAM recipe `CRR1`; includes Wave 6A FQZ10 + 6B BAMZ v5 +
6C VCF4 + 6E ONTC v2 + Blood v0.0.26 upgrade + Wave 7A ONTC joint FASTQ+BAM recipe BFQ1 +
Wave 7C + Blood v0.0.28 upgrade; `main == origin/main` at verification start). `origin/main`
later advanced to `b3bccdc` (Wave 8R: Apache-2.0 LICENSE, third-party license docs, README
daily-driver matrix, `.github/workflows/linux-verify.yml` — no codec/container/source changes)
and then `6379e87` (Wave 8R: x86-64 scalar SCM/SF decode fixes in `src/ffi/scm_kernel.c` and
`src/ffi/sf_codec.c` + workflow Linux binary sha; the fixed code is compiled only on x86-64,
not arm64) while the verification was running; all results in this section are verified on
`428fc7e` / build `8494d77e…` and the docs record the newer main sha. The H2e commit is
rebased onto `b9e9c2f` (Wave 8R docs on `6379e87` code), where the macOS arm64 build is byte-identical (`build/ontzip`
11,333,923 B sha256 `8494d77ee1d0b48f4771db731087ee4868e19f63c1f554e9ef229ff9d3550e96`) and
`make linux` produces `build/ontzip-linux` **11,700,128 B** static x86-64 ELF sha256
`b28835907dab49cad607282821ee9c1e8628bfe8bdfa6e2a749161418a0e3457` (matches the workflow).
Build on `428fc7e`: `build/ontzip` 11,333,923 B sha256
`8494d77ee1d0b48f4771db731087ee4868e19f63c1f554e9ef229ff9d3550e96`; `build/ontzip-linux`
11,699,040 B static x86-64 ELF sha256
`65082148ce386926b2794580d45818597cfa35685e01b8872a1f2e32ef7054be`.

Root gates on `428fc7e`: `blood check` ok; `blood lint` 0 findings (1 pre-existing advice
`swappable_str_params` on `ontzip.cram.recipe_rebuild_file`); `blood test --timeout 120`
**276/276** (with the `corpora` hardlink workaround for `chrom_acc_576.pod5` + `wave2/demo.bam`);
`blood build -o build/ontzip` (hash above); `./build/ontzip selftest` 34/34; `make linux`
(hash above); legacy conformance **49/49** (15 legacy, 34 current; refreshed for `8494d77e…`).

Red-team gates in `experiments/redteam-wave4` on `428fc7e`: `blood check` ok, `blood lint`
0 findings, `blood test` 12/12, `blood build -o build/redteam-wave4`, `selftest` 5/5.
Suites re-run fresh on `8494d77e…` (2026-12-30T19:04:57Z–19:18:51Z; gates 19:04:57Z,
`run_wave4.py` 19:18:12Z, `audit_probe.py` 19:18:51Z):

- `python3 experiments/redteam-wave4/tools/run_wave4.py --bin build/ontzip --out-dir
  experiments/redteam-wave4/results` and `tools/audit_probe.py --bin build/ontzip --out
  experiments/redteam-wave4/results/audit_probe.json`: **`serious_total=0`**.
  corrupt 15 codecs / 27,437 cases (27,387 `clean_fail`, 50 `accepted_invalid` bam2,
  0 trap/crash/timeout/silent_corruption); fuzz 20 targets / 1,768 cases (1,216 file:
  776 `accepted_invalid` + 440 `clean_fail`; 552 payload `clean_fail`); stream 21/21;
  cross_version 47/47 (21 legacy); **platform 32/32** (adds the new `ontc_cram_recipe` probe;
  includes `corpus_ontc`); audit 39 probes (38 ok, 1 info, 0 defects; `audit_probe.json`
  38 ok / 1 info). `results/wave4_summary.json` records build `8494d77e…`; all
  `results/*.json`, `run.log`, `wave4_report.md`, `audit_probe.json` and `audit_probe.log`
  refreshed.
- **New ONTC kind 7 / recipe 5 (CRAM recipe) coverage.** The harness previously exercised
  ONTC only through the raw-member `corpus_ontc` probe (selftest/create/info/list/verify/
  extract); it had no CRAM-recipe or corrupt/fuzz coverage of the kind 7 recipe container.
  Added `probe_ontc_cram_recipe` to `tools/platform_test.py`:
  - builds a tiny kind 7 / recipe 5 archive from `tests/fixtures/cram/{ref.fa,sample.bam,
    sample_default.cram}` via `corpus create --threads 1` (archive 3,182 B in the probe
    tmpdir, recipe 1,390 B), asserts `corpus info` reports `kind=cram-recipe recipe=5`,
    `corpus verify` is OK (3 members), `corpus extract` of the CRAM member is byte-exact, and
    `corpus range` rejects cleanly.
  - corrupt/fuzz cases: **44** (`corrupt=44`, `crafted_recipe=17`, `clean_fail=40`,
    `accepted_valid=4`, 0 trap/crash/timeout/silent_corruption): 21 single-bit flips across
    header/metadata/data-block offsets, 8 truncations, 2 trailing appends, and 17 crafted
    in-bounds malformed recipe archives (valid header CRC + zstd metadata + metadata CRC
    recomputed with `zstandard` + `ref.crc32c`): recipe truncated to 0/4/7/8/20/128 B, bad
    magic `XXXX`, `bam_mi` 0/2/99, recipe byte flips at 6 offsets, zeroed recipe. All 17
    crafted malformed recipes clean-fail (`corpus verify` exit 1, clear `short cram recipe` /
    `cram recipe rebuild failed` / `bad cram recipe bam member` / `member sha mismatch`
    messages; `corpus extract` exit 1, no trap). The 4 `accepted_valid` cases are the two
    reserved header padding bytes (offsets 88/95, not covered by the header CRC) and the two
    trailing appends: `corpus verify` stays OK and `corpus extract` is still byte-exact (no
    silent corruption).
- Test-harness fixes (test-only, no runtime/codec changes): `experiments/sig-cm/package.lock`
  updated from `refs/tags/v0.0.23` to `refs/tags/v0.0.28` (`blood pkg update`; Blood 0.0.28
  rejects the stale pin when the conformance harness is built, which blocked the `sig-cm`
  matrix entry on a fresh worktree); `tools/conformance.py` now qualifies bare capability
  names in generated Blood harnesses (`needs { Scm2C }` → `sig_speed2.scm2.Scm2C`), fixing
  the `sig-speed2` harness build so fresh discovery matches the 14-skipped set;
  `experiments/sig-edge/bench/sigedge` rebuilt locally (gitignored) for the `sig-edge`
  matrix entry.
- **Finding while checking ONTC coverage (fixed in Wave 8F — see §13.9; original H2e repro
  required a runtime fix + new binary):** crafted ONTC metadata with out-of-bounds length
  fields and recomputed header/metadata CRCs traps with `blood trap: bounds_check in
  ontzip:ontzip.corpus.archive.open_archive` (exit 101). Repro: create the tiny kind 7
  archive as above, decompress the metadata, set the kind 7 member's recipe length
  (`rlen`) to 100000 or 0x7FFFFFFF, recompress with zstd and update
  `meta_comp_len`/`meta_raw_len`/`meta_crc`/header CRC32C, then run `./build/ontzip corpus
  verify <crafted>.ontc`: exit 101, `blood trap: bounds_check in
  ontzip:ontzip.corpus.archive.open_archive at src/corpus/archive.blood:1753: index 2534 out
  of bounds for len 2534`. Accidental corruption is caught by the header/metadata CRC; the
  trap requires a deliberately crafted archive. It is a pre-existing ONTC metadata-parser
  bounds gap (since ONTC v2, not introduced by Wave 7C and not specific to kind 7).
  Fixed in Wave 8F: bounds-check member/ref string, hash, chunk-id, table and recipe lengths
  against the metadata buffer in `open_archive` before indexing; repro script in the H2e
  report handoff (`ontc_metadata_oob_repro.py`, v1 layout/zstd only; v2-aware cases are in
  `platform_test.py` and `tests/corpus_tests.blood`).
- Conformance: `python3 tools/conformance.py --wave2` (5 balanced queues, chunked with
  `--experiment` / `--out-dir`, `--wave2`): **64 experiments / 125 entries / 25 corpora,
  0 failures, 0 probe failures, 14 skipped**, every entry `build_sha256=8494d77e…` (no
  old-build rows), 34/34 key-size checks match, all 1,861 edge-case checks pass; tested
  2026-12-30T20:55:45Z–23:00:28Z over 5 balanced queues, merged 2026-12-31T00:04:57Z (results
  `updated_at` 2026-12-31T00:04:57Z); `docs/conformance/{results.json,leaderboard.md,README.md}`
  refreshed. Full fresh discovery also skips 17 non-matrix experiment directories (bam-v3,
  bamz5, fast5, fqz10, fqz6, slow5, vcf4, vcf-v2, sig-frontier, platform, lit-fastq-reorder,
  lit-sigcomp-mlp, lit-signal-models, lit-vcf-context, integrated-bed, integrated-fast5,
  integrated-slow5); `results.json` keeps the canonical 14 skipped list.
- Wave 7C/7A key sizes re-reproduced on `8494d77e…`: 16-member ONTC archive with CRAM recipe
  **1,610,350,362 B** sha256
  `0591251f3e9d0b089cab539715b674613eb9bc3eed16a6cc5cd07431c99d8292` (byte-identical to
  Wave 7C; `corpus create --threads 12`, 2671.57 s real / 4174.22 s user / 44.80 s sys, max
  RSS 2,875,064,320 B; member 15 `kind=7 recipe=5 recipe_bytes=465311`; chunks 213,977,
  blocks 288, unique 2,415,312,232 B, dup_saved 94,548,520 B, blocks_comp 1,604,378,753 B,
  meta_raw 8,841,495 B, meta_comp 5,971,513 B). Wave 7A joint archive **107,161,847 B** sha256
  `aded78c0b1c90285cc1fedf376bf9de0198074c9a8a1bd3727ebe3daf4046247` (byte-identical to
  Wave 7A; reproduced via a 1 GB RAM disk with `samtools fastq -T '*'` and `corpus create
  --threads 4 --min-chunk 1048576 --max-chunk 8388608 --mask-bits 20`). ONTC v2
  **1,724,511,114 B** `678a5f92…` is the historical baseline measured on base `718cb91`
  (BAMZ v4/VCF3/FQZ9) and is not byte-reproducible on current writers (Wave 7C decomposition
  attributes -3,660,136 B to Wave 6A/6B/6C codec changes).
- Machine load during the run was high (~20–90; concurrent Wave 8 jobs); sizes, ratios,
  SHA-256 round-trips and edge cases are deterministic, timings are pessimistic.

### 13.9 Wave 8F D26 fix and refreshed red-team suites (`8090544`, `efd16408…`, 2026-12-31)

Base `origin/main` `8090544` (Wave 8C BAMZ v6 + Wave 8D ONTC v2 + Wave 8A FST2 + Wave 7C H2e +
Wave 8R; Blood v0.0.28). Final binaries: `build/ontzip` **11,400,195 B** sha256
`efd16408cebbcbd145ea090cd476869b64ad370133da761f0333be3b41137d12`; `build/ontzip-linux`
**11,768,160 B** static x86-64 ELF sha256
`0cea52fc3a243cf0807c20b7242ab75ddd465603c8395d94b9a95906835e3ccd`; `blood check` ok,
`blood lint` 0 findings (1 pre-existing `swappable_str_params` advice), `blood test --timeout
120` **292/292**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current;
refreshed for `efd16408…`), `make linux` ok.

- **D26 fix.** `src/corpus/archive.blood` bounds-checks every ONTC v1/v2 metadata length/count
  field before indexing (`meta_need`, `take_u16/u32/u64/take_str/take_hash32`, hardened
  5-byte/35-bit `take_varint`, header `meta_off`/`meta_comp_len`/`meta_raw_len` caps and
  overflow guards, version-specific chunk-id count/varint/range checks, ref member index and
  contig ranges, v1/v2 chunk-table and block-table lengths, block entry validation, member
  chunk-sum/content-size checks). `src/corpus/extract.blood`, `src/corpus/util.blood`, and
  `src/corpus/fastq_bam.blood` add recipe/range bounds checks (gzip/BGZF/FASTA/BFQ/ONTZ+BGZF/
  BAM-FASTQ), incremental `read_exact_at`, and capped preallocations. Crafted OOB metadata with
  recomputed CRCs now returns clean `CorpusError.Invalid` (CLI exit 1, e.g. `corpus: invalid:
  metadata truncated: recipe`) with no `bounds_check` trap. Valid archives' bytes are
  unchanged (legacy v1 fixture 17,750 B verify OK 2/2; deterministic 4-member v2 tiny archive
  3,013 B sha256 `1bbb0bf7…`).
- **Tests.** `tests/corpus_tests.blood` adds 4 tests (292 total): `corpus ontc metadata oob
  bounds and valid tiny archive` (v2 tiny archive + crafted rlen 100000/0x7FFFFFFF,
  path/codec/ref/nnc/ncstr lengths, nch count, chunk-id varint, chunk-table lengths, block
  rawlen/complen/codec, ref member/contig OOB, counts huge, content_size mismatch,
  truncations, header meta_off/comp_len/raw_len huge; kind 7 CRAM recipe length/truncation and
  byte-identical valid extract), `corpus ontc kind 6 recipe oob bounds and valid roundtrip`
  (BFQ1 kind 6/recipe 4 valid roundtrip + recipe/truncation/BFQ rawlen/order OOB), `corpus
  malformed gzip and bgzf recipe length fields fail cleanly` (extended with gzip/BGZF/ONTZ+BGZF
  range recipe length/template/exception/trailer OOB), and `corpus ontc v1 metadata oob
  bounds` (legacy v1 fixture: valid open + recipe/path/codec/ref/nnc/nch/chunk/block/content/
  truncation/header OOB all clean Invalid).
- **Probe changes (`tools/platform_test.py`).** `_ontc_header_meta` now parses ONTC v1/v2
  headers and zstd/LZMA metadata (`meta_codec` byte 6); `_ontc_layout` walks v1 u32 chunk ids
  and v2 zigzag-delta varints plus the v2 4 B/chunk table; `_ontc_rebuild` resets header byte 6
  to 0 (zstd) and preserves version. The D26 block crafts ONTC v2 metadata OOB cases on the
  fresh kind 7 archive and kind 6 BFQ1 archive plus legacy v1 fixture cases (v1 chunk
  block/rawlen, rlen, nch, content size, header meta lengths), recomputing header/metadata
  CRCs. `ontc_cram_recipe` reports `archive=2980B recipe=1390B corrupt=44 clean_fail=40
  accepted_valid=4 crafted=17 oob=74` — all 74 OOB cases clean fail on verify/info/extract.
- **Additional crafted sweeps.** V2-aware broad metadata sweep: 168 cases, 0 failures
  (including block codec 3/255, chunk length 0/huge, counts huge, ref OOB, truncations at
  every metadata field, header meta fields, info/list). Recipe corruption sweep across
  fasta/BGZF/BFQ/gzip: 227 cases, 0 traps/crashes (3 byte flips in unused recipe bytes stayed
  valid and verified OK). H2e repro script `ontc_metadata_oob_repro.py` (v1 layout/zstd only)
  reproduced exit 101 `bounds_check` at `archive.blood:1753` on pre-rebase `c1a2d3e` and exit 1
  on the fix; on v2 LZMA metadata it cannot parse, so v2 coverage is via the probe/tests above.
- **Refreshed suites on `efd16408…`** (`run_wave4.py --bin build/ontzip --out-dir
  experiments/redteam-wave4/results`, 760.6 s, `serious_total=0`): corrupt 15/15 codecs,
  27,437 cases (27,387 clean_fail, 50 accepted_invalid bam2); fuzz 20/20 targets, 1,768 cases
  (1,216 file + 552 payload); stream 21/21; cross_version 47/47 (21 legacy); platform 32/32
  (ONTC `ontc_cram_recipe` `oob=74` all clean fail); audit 39 probes, 38 ok / 1 info / 0
  defects. `results/wave4_summary.json`, `wave4_report.md`, `platform.json`, `corrupt.json`,
  `fuzz.json`, `stream.json`, `cross_version.json`, `audit.json` refreshed; `audit_probe.json`
  and `audit_probe.log` re-run separately. The 16-member Wave 7C archive was not present on
  disk and was not re-verified; ONTC writer bytes are unchanged by Wave 8F.

### 13.10 Wave 8 H2f final verification (`caa61a3` + `f201204`, `fd59bc10…`, 2026-12-31)

Base `origin/main` `caa61a3` (Wave 8A2 FST2 C decode kernel on Wave 8B + Wave 8E + Wave 8F +
Wave 8C + Wave 8D + Wave 8A + Wave 7C H2e + Wave 8R; Blood v0.0.28). H2f landed `7a1a101`
(Linux workflow asset sha update) and `f201204` (BAMZ v4 legacy container decode model
selection on non-SME hosts + workflow sha). Final binaries: `build/ontzip` **11,416,851 B**
sha256 `fd59bc10c94a525dec5eeaaa291aaa54a49bce8cc8bf351cdabd0930ead345fc`;
`build/ontzip-linux` **11,782,048 B** static x86-64 ELF sha256
`095e280108643e3a70650e719a918e4dc78c049b384b5bcc96b9d1894457dc1e`; `blood check` ok,
`blood lint` 0 findings (1 pre-existing `swappable_str_params` advice), `blood test --timeout
120` **299/299**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current;
refreshed for `fd59bc10…`), `make linux` ok.

- **H2f fix (`f201204`, `src/ffi/bamz2.c`).** `bamz2_container_decode` used the v5 quality
  model supplied by Blood (`bamz2_model_copy` returns the v5 data) for BAMZ v4 payloads; only
  the SME batch worker path (`b2_dec_batch_worker`, used on arm64 with SME) reloaded the v4
  model. On non-SME hosts (x86-64 Linux, arm64 without SME) legacy `bamz4` fixtures failed
  with `CodecError.ChecksumMismatch` in `dec_1t`/`dec_4t`/`verify` (49/50); this failed the
  Linux runtime verification run 52885828860 on the pre-fix binary `97b5583b…`. The fix reloads
  the v4 model (`bamz2_model_v4_data`) in `bamz2_container_decode` after the block-table parse
  when the first payload is `BAMZ` v4. Reproduced locally by forcing `bamz2_has_sme()` to 0
  (49/50 before, 50/50 after); encoder outputs and container bytes are unchanged.
- **Refreshed suites on `fd59bc10…`** (`run_wave4.py --bin build/ontzip --out-dir
  experiments/redteam-wave4/results` with the venv Python (numpy/pod5/h5py); gates
  2026-12-31T02:42:28Z, suites 02:42:28Z–03:05:04Z, audit probe 03:06:08Z; 1,420.6 s;
  `serious_total=0`): corrupt 16/16 codecs, **28,616 cases** (28,566 `clean_fail`, 50
  `accepted_invalid` bam2), new `signal-fst2` 1,179 `clean_fail`; fuzz 21/21 targets, **1,856
  cases** (1,280 file: 808 `accepted_invalid` / 472 `clean_fail`; 576 payload `clean_fail`),
  new `signal-fst2`; stream 22/22 (new `signal-fst2`); cross_version 47/47 (21 legacy);
  platform **33/33** with the new `bamz6_mm6` probe (BAM with MM/ML tags encoded with `bam2` at
  block-size 1024 (3 blocks) and 100000 (1 block), payload BAMZ v6, `info` `ver=6`, byte-exact
  1T/4T decode, 42 valid-CRC crafted mutations at the compressed global AUX blob offsets where
  MM6 lives plus payload header/frac offsets: 41 `clean_fail`, 1 `accepted_valid`, 0 serious)
  and `ontc_cram_recipe` (`archive=2980B recipe=1390B corrupt=44 clean_fail=40 accepted_valid=4
  crafted=17 oob=74` all clean fail); audit 39 probes, 38 ok / 1 info / 0 defects.
  `results/wave4_summary.json`, `wave4_report.md`, `corrupt.json`, `fuzz.json`, `stream.json`,
  `platform.json`, `audit.json`, `audit_probe.json`, `audit_probe.log` and `run.log` refreshed
  (`cross_version.json` byte-identical to the prior run); `run.log` and `cross_version.json`
  scrubbed to `~/ontzip/...` paths.
- **FST2 / BAMZ v6 / ONTC v2 coverage:** `experiments/redteam-wave4/spec/registry.json` adds
  `FST2` to the signal payload magics and a `signal-fst2` variant (`--codec signal-fst2`),
  `tools/ref.py` and `src/spec.blood` map `FST2` to `signal:fst2`; BAMZ v6 is exercised by the
  existing bam2 corrupt/fuzz/stream/cross_version targets (v6 is the current writer) plus the
  new `bamz6_mm6` platform probe; ONTC v2 metadata OOB coverage remains in `ontc_cram_recipe`
  (`oob=74`).

### 13.11 Wave 9 H2g final verification (`c420996`, `79bc926c…`, 2026-12-31)

Base `origin/main` `c420996` (Wave 9A FQZ10 C SMix2 kernel + transposed 128/64 split pipeline,
Wave 9B BAMZ v6 SME decode two-worker batch policy, Wave 9C competitor baselines docs, Wave 9D
Python API package, Wave 9E v1.0.0 release readiness; on Wave 8 H2f `00d814e`; Blood v0.0.28).
Final binaries: `build/ontzip` **11,466,707 B** sha256
`79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd`; `build/ontzip-linux`
**11,817,248 B** static x86-64 ELF sha256
`4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`; `blood check` ok,
`blood lint` 0 findings (1 pre-existing `swappable_str_params` advice), `blood test --timeout
120` **300/300**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current;
refreshed for `79bc926c…`), `make linux` ok.

- **What changed in Wave 9 (code).** Wave 9A adds the C SMix2 kernel (`src/ffi/smix2_kernel.c`,
  `src/ffi/smix2_tables.h`) and transposed 128/64 split pipeline for FQZ10 (`--codec fastq-nn`)
  speed; FQZ10 containers are byte-identical to the H2f build. Wave 9B changes the BAMZ v6 SME
  decode batch policy in `src/ffi/bamz2.c` (two batch workers for containers with at most 16
  blocks; decoder-only, encoder output bytes unchanged). Wave 9C/9D/9E are docs + the `python/`
  package only. Red-team targets, registry and fixtures are unchanged.
- **Harness gates (`experiments/redteam-wave4`):** `blood check` ok; `blood lint` 0 findings;
  `blood test` 12/12; `blood build -o build/redteam-wave4` ok; `./build/redteam-wave4 selftest`
  5/5 (2026-12-31T19:40:17Z–19:40:19Z).
- **Refreshed suites on `79bc926c…`** (`run_wave4.py --bin build/ontzip --out-dir
  experiments/redteam-wave4/results` with the venv Python (numpy/pod5/h5py); gates
  2026-12-31T19:40:17Z, suites 19:40:19Z–19:53:10Z (`wave4_summary.json` `generated_at`
  2026-12-31T19:53:10Z), audit probe 19:54:09Z; 832.3 s; `serious_total=0`): corrupt 16/16
  codecs, **28,616 cases** (28,566 `clean_fail`, 50 `accepted_invalid` bam2); fuzz 21/21
  targets, **1,856 cases** (1,280 file: 808 `accepted_invalid` / 472 `clean_fail`; 576 payload
  `clean_fail`); stream 22/22; cross_version 47/47 (21 legacy); platform **33/33**
  (`bamz6_mm6` 42 crafted mutations: 41 `clean_fail`, 1 `accepted_valid`, 0 serious;
  `ontc_cram_recipe` `archive=2980B recipe=1390B corrupt=44 clean_fail=40 accepted_valid=4
  crafted=17 oob=74` all clean fail); audit 39 probes, 38 ok / 1 info / 0 defects. Counts are
  identical to the H2f run on `fd59bc10…` (§13.10).
- **Results refreshed:** `results/wave4_summary.json`, `wave4_report.md`, `stream.json`,
  `audit.json`, `audit_probe.json`, `audit_probe.log` and `run.log` (build sha256 `79bc926c…`,
  size 11,466,707 B; `run.log` scrubbed to `python3` command paths); `corrupt.json`,
  `fuzz.json`, `platform.json` and `cross_version.json` are byte-identical to the H2f run
  (deterministic suite outputs; `cross_version.json` manifest path scrubbed to
  `~/ontzip/experiments/redteam-wave4/golden/manifest.json`).

### 13.12 Wave 10 H2h final verification (`5b95cba`, `bf2b6537…`, 2027-01-01)

Base `origin/main` `5b95cba` (Wave 10A libontzip C ABI, Wave 10B `version`/v1.0.1 bump, Wave
10C parallel ONTC block compression + streaming VCF/BED range decode + verify cache/lanes,
Wave 10D BAMZ v6/v5 multi-block standalone decode/random access; on Wave 9 H2g `c420996`;
Blood v0.0.28). Final v1.0.1 candidate binaries: `build/ontzip` **11,533,043 B** sha256
`bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432`; `build/ontzip-linux`
**11,903,328 B** static x86-64 ELF sha256
`2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef`; `blood check` ok,
`blood lint` 0 findings (1 pre-existing `swappable_str_params` advice), `blood test --timeout
120` **304/304**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current;
refreshed for `bf2b6537…`), `make lib`/`make lib-test` ok (15 exported symbols, 13 ctypes
tests), `make linux` ok.

- **What changed in Wave 10 (code).** Wave 10A adds the native C ABI in `lib/`
  (`include/libontzip.h`, `lib/capi.blood`, `lib/libontzip_shim.c`, `tools/build_lib.sh`,
  `make lib`/`make lib-test`) staged outside the root package, leaving both CLI binaries
  unchanged. Wave 10B adds `version`/`--version`/`-V` (`ontzip 1.0.1`, `container: ontz-v1
  (version 1)`, `codecs: 14`) and bumps `package.blood` and the Python package to `1.0.1`.
  Wave 10C parallelizes ONTC block compression, adds streaming VCF/BED range decode
  (`decode_container_range_mem`) and verify decode-cache/lanes; archive and range outputs are
  byte-identical. Wave 10D is decoder-only: dependency-aware BAMZ multi-block standalone
  decode, row-split NEON quality teams, container fallback for high-Q targets, and additive
  `--threads N` on `get-block`/`get-range`/`get-record`/`get-read`/`get-region`/`bam2sam`/
  `index build`; containers and decoded bytes are unchanged.
- **Harness gates (`experiments/redteam-wave4`):** `blood check` ok; `blood lint` 0 findings;
  `blood test` 12/12; `blood build -o build/redteam-wave4` ok; `./build/redteam-wave4 selftest`
  5/5 (2027-01-01T01:22:59Z).
- **New probes (Wave 10 paths).**
  - `ontc_stream_range` (platform): 40,000-record VCF and 12,000-record BED BGZF routed
    `ontz+recipe` with `corpus create --codec-block-size 262144 --block-size 16384`; 20 range
    slices (block boundaries, stdout, bad requests) byte-exact; 87 crafted ONTC
    block-table/chunk-table/member/header/flip/truncation mutations: `blocks=7 chunks=19
    ranges=20 crafted=87 clean_fail=74 accepted_valid=13`, 0 serious.
  - `bamz_random_access` (platform): BAMZ v6 `bam2 --ref` 3-block / 11-record fixture;
    `get-block` concatenation equals full decode, index JSON checks,
    `get-record`/`get-region`/`get-range`/`bam2sam` vs `samtools`, `--threads` variants, 15 bad
    sidecars, 8 truncated containers, 14 byte-flip containers: `blocks=3 records=11 bad=10
    sidecar=15 trunc=8 flips=14`, 0 serious.
  - `version_command` (audit): `version`/`--version`/`-V` exit 0 with the three-line report and
    `--help` lists the version command.
  - `libontzip_error_paths` (audit): ctypes probe of `build/libontzip.dylib` — version `1.0.1`,
    empty initial error, unknown codec / threads range / NULL path usage errors, missing file /
    garbage decode errors, `encode_buffer` on bam rejected, `ontzip_free(NULL)`, buffer
    round-trip: 11/11 checks pass.
- **Refreshed suites on `bf2b6537…`** (`run_wave4.py --bin build/ontzip --out-dir
  experiments/redteam-wave4/results` with the venv Python (numpy/pod5/h5py); gates
  2027-01-01T01:22:59Z, suites 01:22:59Z–01:42:55Z (`wave4_summary.json` `generated_at`
  2027-01-01T01:42:55Z), audit probe 01:43:35Z; 1236.3 s; `serious_total=0`): corrupt 16/16
  codecs, **28,616 cases** (28,566 `clean_fail`, 50 `accepted_invalid` bam2, non-serious);
  fuzz 21/21 targets, **1,856 cases** (1,280 file: 808 `accepted_invalid` / 472 `clean_fail`;
  576 payload `clean_fail`); stream 22/22; cross_version 47/47 (21 legacy); platform **35/35**
  (33 previous + `ontc_stream_range` + `bamz_random_access`); audit **41 probes**, 40 ok / 1
  info / 0 defects (39 previous + `version_command` + `libontzip_error_paths`; the 1 info is
  the pre-existing `auto_tiny_fastq` note). Counts for the unchanged suites are identical to
  the H2g run on `79bc926c…` (§13.11); host load was 25-70 during the run, so wall time is
  longer than H2g's 832.3 s.
- **Results refreshed:** `results/wave4_summary.json` (build sha256 `bf2b6537…`, size
  11,533,043), `wave4_report.md`, `stream.json`, `cross_version.json`, `platform.json`,
  `audit.json`, `audit_probe.json`, `audit_probe.log`, and `run.log` (scrubbed to `python3`
  command paths). `corrupt.json` and `fuzz.json` are byte-identical to the H2g run
  (deterministic outputs); `cross_version.json` manifest path scrubbed to
  `~/ontzip/experiments/redteam-wave4/golden/manifest.json`.
- **Pre-existing observations found while building the new probes (not introduced by Wave 10;
  reproduced on the v1.0.0 release build `79bc926c…`; kept out of the scored probes and not
  fixed in H2h, which changes only tests/tools/docs):**
  - `corpus range` on a crafted ONTC archive with a valid metadata CRC but a semantically
    invalid BGZF recipe (e.g. `n_blocks=0` or a reduced `comp_len`) returns exit 0 with
    empty/wrong bytes, while `corpus verify` and `corpus extract` reject the same archive
    cleanly (`bgzf content length mismatch` / `bgzf recompress length mismatch`).
  - `get-record`/`get-region --index <sidecar>` accepts a `.oidx` sidecar produced for a
    different container (container size mismatch) and returns exit 0 with wrong record bytes
    instead of rejecting the index.
  - `enc --codec vcf --block-size <B>` on a gzip/BGZF VCF whose gzip prefix is larger than
    `<B>` skips VcfIn mode detection in `next_block` and stores compressed bytes as VCFR
    (ratio ~1x); with `corpus create --codec-block-size 65536` on a 68 KB gzip VCF this yields
    an archive that fails `verify` (`bgzf recompress length mismatch`) and `range` (`decoded
    content size mismatch`). Default 8 MiB blocks and real corpora are unaffected.
  - `--help` in `src/io.blood` omits `--threads N` on the Wave 10D commands (`index build`,
    `get-block`, `get-range`, `get-record`, `get-read`, `get-region`, `bam2sam`); the flags are
    accepted and documented in `docs/USAGE.md`.

### 13.13 Wave 11A fixes for the four Wave 10 H2h observations (`4fa2cfa`, `86315f12…`, 2027-01-01)

Base `origin/main` `4fa2cfa` (Wave 11D Python libontzip ctypes backend with CLI fallback; on
Wave 10 H2h `3ecd996` final verification; on Wave 10A libontzip C ABI,
Wave 10B `version`/v1.0.1 bump, Wave 10C ONTC parallel block compression + streaming VCF/BED
range decode + verify cache/lanes, Wave 10D BAMZ multi-block standalone decode/random access;
Blood v0.0.28). Final binaries: `build/ontzip` **11,549,683 B** sha256
`86315f1268ad8a4cce855f4ceef63480299fade1ef091decf5cf83ea9a9fe524`; `build/ontzip-linux`
**11,921,184 B** static x86-64 ELF sha256
`3d22eaacb901bcd40ffa44335794914f64b95b7794f713b5c84c701b65231377`; `blood check` ok,
`blood lint` 0 findings (1 pre-existing `swappable_str_params` advice), `blood test --timeout
120` **306/306**, `selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current;
refreshed for `86315f12…`), `make lib`/`make lib-test` ok (15 exported symbols, 13 ctypes
tests; `build/libontzip.dylib` 10,169,756 B `8f0f8df3…`, `build/libontzip.a` 14,876,048 B
`4affc7da…`), Python 46/46 (Wave 11D), `make linux` ok.

- **What changed in Wave 11A (code).** Fixes the four pre-existing observations disclosed in
  §13.12 without changing container/codec output bytes for valid inputs:
  - `src/corpus/extract.blood`: `validate_bgzf_recipe_meta` (recipe bounds, `comp_id` in
    `{0,1,2}`, sum `raw_len` == `logical_size`, sum `comp_len + 26` == `raw_size`) in the
    `extract_range` CODEC_CHUNKS BGZF branch and `extract_range_ontz_bgzf`;
    `verify_exc_payload` inflates `COMP_EXC` payloads against the raw block in both range
    loops; `bgzf_process_block` rejects unknown `comp_id` values so `corpus verify`/`extract`
    and `corpus range` agree. Crafted `n_blocks=0` / reduced-`comp_len` / invalid-`comp_id`
    recipes now exit 1 instead of rc 0 with empty/wrong bytes.
  - `src/platform/index.blood` (+ `cli.blood`, `api.blood`, `lib/capi.blood`): sidecar v3
    (`INDEX_VERSION=3`, 128 B header = v2 96 B + 32-byte container SHA-256 at offset 96,
    `RecordIndex.container_sha256`); `validate_record_index` / `validate_sidecar_file` check
    container size, block size, block count (block-indexed formats; FQZ9/FAST5/SLOW5 skip),
    and v3 SHA-256. `Reader.open_with_index` validates before FQZ5 checkpoints;
    `get-record`/`get-read`/`get-region`, `bench-random`, `index build` validate. Legacy v1/v2
    sidecars remain readable with size/block-size/block-count validation; cross-container
    `get-record`/`get-region` now exit 1 (`sidecar container size mismatch`), tampered SHA
    with resealed CRC fails `sidecar container sha256 mismatch`.
  - `src/vcf/stream.blood`: `VcfIn.next_block` calls `fill_raw(bs + 1)` when the raw buffer is
    empty or mode is still 0, so gzip/BGZF prefixes larger than `--block-size` still trigger
    mode detection (67,151 B gzip VCF at `--block-size 16384`: 39,925 B, 9.484x, 24 blocks,
    `dec` == raw VCF; BGZF variant `corpus create --codec-block-size 16384` verifies and
    ranges).
  - `src/io.blood`: `print_usage` adds `[--threads N]` on `index build`, `get-block`,
    `get-range`, `get-record`, `get-read`, `get-region`, `bam2sam`.
- **Harness gates (`experiments/redteam-wave4`):** `blood check` ok; `blood lint` 0 findings;
  `blood test` 12/12; `blood build -o build/redteam-wave4` ok; `./build/redteam-wave4 selftest`
  5/5 (2027-01-01T03:44:23Z).
- **Probe updates (Wave 11A).**
  - `ontc_stream_range` (platform): adds crafted recipe mutations `recipe_nblocks0` and
    `recipe_b0_complen_minus8` (plus existing `recipe_b0_compid_99`, now rejected by both
    verify and range): `blocks=7 chunks=19 ranges=20 crafted=89 clean_fail=79 accepted_valid=10`
    (was `crafted=87 clean_fail=74 accepted_valid=13`), 0 serious. Valid ranges still 20/20
    byte-exact; bad requests 3/3 clean fail.
  - `bamz_random_access` (platform): adds cross-container sidecar cases
    `sidecar_other_record` / `sidecar_other_region` (`sidecar_bind=2`), tampered-SHA
    resealed-CRC case and legacy v2 compatibility case: `blocks=3 records=11 bad=12 sidecar=17
    trunc=8 flips=14` (`bad_clean_fail=9 bad_accepted_valid=3 sidecar_bind=2 sidecar_clean_fail=32
    sidecar_ok=2 trunc_clean_fail=48 flip_clean_fail=55 flip_ok=1`; was `bad=10 sidecar=15`),
    0 serious.
  - Sidecar version expectations in `oidx_v2`, `fqz9_v2_random_access`, `fast5_random_access`,
    `slow5_random_access`, `blow5_random_access` updated from 2 to 3 (new writer emits v3).
  - `version_command` unchanged; `help_threads_flags` (audit): 7/7 help lines list
    `[--threads N]`; `vcf_gzip_prefix_block_size` (audit): `gz=67151B raw=378629B block=16384
    dec=ok match_raw=True match_gz=False`; `libontzip_error_paths`: 11/11.
- **Refreshed suites on `86315f12…`** (`run_wave4.py --bin build/ontzip --out-dir
  experiments/redteam-wave4/results` with the venv Python (numpy/pod5/h5py); gates
  2027-01-01T03:44:23Z, suites 2027-01-01T03:25:17Z–03:42:48Z (`wave4_summary.json`
  `generated_at` 2027-01-01T03:42:48Z), audit probe standalone 03:43:46Z; 1051.0 s;
  `serious_total=0`): corrupt 16/16 codecs, **28,616 cases** (28,566 `clean_fail`, 50
  `accepted_invalid` bam2, non-serious); fuzz 21/21 targets, **1,856 cases** (1,280 file: 808
  `accepted_invalid` / 472 `clean_fail`; 576 payload `clean_fail`); stream 22/22;
  cross_version 47/47 (21 legacy); platform **35/35**; audit **43 probes**, 42 ok / 1 info / 0
  defects (the 1 info is the pre-existing `auto_tiny_fastq` note). Counts for the unchanged
  suites are identical to the Wave 10 H2h run on `bf2b6537…` (§13.12).
- **Results refreshed:** `results/wave4_summary.json` (build sha256 `86315f12…`, size
  11,549,683), `wave4_report.md`, `stream.json`, `platform.json`, `audit.json`,
  `audit_probe.json`, `audit_probe.log`, and `run.log` (scrubbed to `python3` command paths).
  `corrupt.json` and `fuzz.json` are byte-identical to the H2h run (deterministic outputs;
  `corrupt.json` was regenerated with the harness oracle binary present after the harness
  build); `cross_version.json` manifest path scrubbed to
  `~/ontzip/experiments/redteam-wave4/golden/manifest.json` (byte-identical after scrub).
- **Not re-run in Wave 11A:** full conformance matrix (68 experiments / 129 entries), the
  16-member ONTC archive create/verify/range checks, and x86-64 Linux runtime verification on
  GitHub Actions; the Wave 10 H2h results on `bf2b6537…` / `2cfa8746…` (§13.12) remain the
  reference for those. Legacy conformance fixtures were refreshed for `86315f12…`
  (`docs/conformance/legacy_fixtures.{json,md}`).

### 13.14 Wave 11+12 H2i final verification (`6d85ab1`, `999bfd1d…`, 2027-01-01)

Base `origin/main` `6d85ab1` (Wave 12A ONTC DNA-CM block codec on Wave 11B/Wave 12B
`6066931` / Wave 11C `7c402ac` / Wave 11A/11D `8e2f4d8` / Wave 10 H2h `3ecd996`; Blood
v0.0.28). Final binaries: `build/ontzip` **11,666,019 B** sha256
`999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`; `build/ontzip-linux`
**12,048,096 B** static x86-64 ELF sha256
`cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e`; `blood check` ok,
`blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at
`src/cram/cram.blood:113`), `blood test --timeout 120` **312/312**, `selftest` 34/34, legacy
conformance **50/50** (16 legacy, 34 current; refreshed for `999bfd1d…`), Python **46/46**,
`make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B `d540b3c6…`,
`build/libontzip.a` 14,992,040 B `6c2ec5b6…`), `make linux` ok.

- **What changed in Waves 11A/11B/11C/11D/12A/12B (code, since Wave 10 H2h `bf2b6537…`).**
  Wave 11A fixes the four observations disclosed in §13.12 (`corpus range` BGZF recipe
  validation, `.oidx` v3 container SHA-256 binding, VCF gzip-prefix > `--block-size` guard,
  `--help` `--threads N`). Wave 11D adds the Python `ctypes` libontzip backend with CLI
  fallback (`python/ontzip/_lib.py`, `python/tests/test_lib_backend.py` 17 tests). Wave 11C
  changes the ONTC block-codec probe (always try zstd-19, LZMA only when zstd-19 is <1%
  smaller than raw). Wave 12B adds VCF4 side-stream LZMA1 method 2 and the container-wide
  side table method 4 (`FLAG_GLOBAL_SIDES`). Wave 11B adds BAM/BAM2 partial range decode for
  ONTC `ontz+recipe` members. Wave 12A adds ONTC block codec `BLOCK_DNA_CM = 3`
  (`src/ffi/dnacm.c`) for DNA/FASTA blocks. None of these change legacy container/codec
  bytes for valid inputs; the combined 16-member archive on the final tree is
  **1,583,848,593 B** sha256
  `90715720e24c6bc036662fd60197c5bf6e7963d46b719add320da00a62ef4444` (16 members, 3 refs,
  174,194 chunks, 212 blocks: 153 raw, 31 zstd, 0 LZMA, 28 DNA-CM).
- **Harness gates (`experiments/redteam-wave4`):** `blood check` ok; `blood lint` 0 findings;
  `blood test` 12/12; `blood build -o build/redteam-wave4` ok; `./build/redteam-wave4 selftest`
  5/5 (2027-01-01T06:10:13Z).
- **New probes (Wave 11B/12A/12B paths).**
  - `ontc_dna_cm` (platform): synthetic 196,608 B ACGT raw → 3 DNA-CM blocks; valid
    verify/extract/range byte-exact; `--no-dna-cm` archive stores 3 zstd blocks with 0
    DNA-CM; 131 crafted mutations (payload flips; internal header mutations raw_len / run
    count / mask zero / bad varint / run OOB; block-table codec 0/1/2/4/255, raw_len,
    comp_len, offset, raw_crc; header mutations; truncations; appends; flips):
    `blocks=3 dna_cm=3 hist={'dna_cm': 3} opt_out_blocks=3 opt_out_dna_cm=0 dna_cm_bytes=49669
    opt_out_bytes=50008 crafted=131 clean_fail=123 accepted_valid=8 cmd_ok=24
    cmd_clean_fail=369`, 0 serious. Accepted mutations are benign (valid-codec rewrites that
    still decode to identical bytes / mutations in blocks not read by the checked range, with
    `corpus verify` clean-failing where payload semantics changed).
  - `vcf4_side_streams` (platform): per-block container (4 records × 16,000-byte alleles → 1
    block, `block_method2=2`, raw 64,000, comp 914); global container (200 records ×
    500-byte alleles at `--block-size 65536` → 3 blocks, `FLAG_GLOBAL_SIDES`,
    `gside_method2=2`, raw 89,600, comp 1,202, `side_method4=12`); 312 crafted mutations of
    method bytes, raw_len, comp_len, gside, raw CRC, truncations, flips and flag bits via
    container rebuild with valid container CRCs: `crafted=312 clean_fail=186 accepted_valid=126
    cmd_ok=183 cmd_clean_fail=1065`, 0 serious. Accepted mutations are benign: mutations in
    blocks 1/2 where the block-0 range read still returns the correct bytes; LZMA props byte
    0x5d→0x5c (liblzma decodes identically); rANS leading cache byte 0; trailing extra slice
    bytes; all-zero id_tokens stream.
  - `ontc_bam_range` (platform): fixtures `tests/fixtures/cram/ref.fa` + `sample.bam` → ONTC
    archives with `bam2` and `bam` members via manifest `ref` + `ontz+recipe`,
    `--block-size 16384 --min-chunk 512 --max-chunk 4096 --codec-block-size 1024`; valid
    ranges byte-exact; bad offsets/lengths (size+1, size+10, -1, non-numeric, 2^63, 2^64-1
    with len 0) clean fail; missing member; ONTZ BAM2 member without BGZF recipe rejects
    range cleanly; 66 corrupted-archive mutations (member hashes/sizes/kind/recipe, recipe
    nblocks0, complen-8, compid99, ref recipe/path, metadata raw flip, header mutations,
    flips, truncations, appends): `archives=2 crafted=66 clean_fail=55 accepted_valid=31
    bad_requests=19 bad_clean_fail=19`, 0 serious.
  - `help_no_dna_cm` (audit, `info`): top-level `--help` lists `--no-dna-cm=False`; `corpus`
    usage lists it=True; docs/USAGE.md + docs/PLATFORM.md document it=True. Observation:
    top-level `--help` (`print_usage` in `src/io.blood`) omits both `--no-dna-cm` and
    `--no-lzma`; both are listed in the `corpus` subcommand usage, accepted by the CLI, and
    documented in docs/USAGE.md and docs/PLATFORM.md.
  - `dna_cm_opt_out` (audit, `ok`): `on={'dna_cm': 1} off={'zstd': 1} on_bytes=16717
    off_bytes=16828 roundtrip=True`.
  - `corpus_range_overflow` (audit, `info`): `corpus range <arc> <member> 1 18446744073709551615
    <out>` traps `blood trap: integer_overflow in ontzip:ontzip.corpus.cli.run_corpus at
    src/corpus/cli.blood:220` (exit 101). Pre-existing defect: `start + len` u64 overflow in
    the `corpus range` CLI wrapper; reproduced identically on Wave 10 H2h `bf2b6537…`
    (`cli.blood:217`), Wave 11A `86315f12…` (217), Wave 11B `2d1052a7…` (217), Wave 12B
    `4afd26f9…` (217). Generic to the `corpus range` CLI, not specific to BAM; the ONTC
    `get-range` path handles bounds cleanly. Not fixed in this verification-only pass; kept
    out of the scored probes and recorded as status `info` (so `serious_total=0`); disclosed
    in CHANGELOG.md, docs/PLATFORM.md §34 and docs/RESULTS.md.
- **Probe updates forced by Wave 12A (`BLOCK_DNA_CM = 3`).** Two Wave 10 probes used block
  codec value `3` as their "invalid codec" mutation. On the first H2i red-team pass,
  `ontc_cram_recipe` reported `oob:block_codec:info unexpected_accept` because `corpus info`
  accepted codec 3 (now a valid codec ID), and `ontc_stream_range` accepted one extra
  mutation (`b7_codec3`: range reads only block 0, block 7's codec 3 is not touched, verify
  clean-failed). Both mutations were updated to invalid codec ID `4` (`block_codec` →
  `b"\x04"`; `codec3` → `codec4`); `ontc_cram_recipe` now reports `oob=74 oob_clean_fail=74`
  and `ontc_stream_range` `crafted=89 clean_fail=79 accepted_valid=10` (identical to Wave
  11A). DNA-CM-on-wrong-payload and DNA-CM crafted cases are covered by `ontc_dna_cm`.
- **Refreshed suites on `999bfd1d…`** (`run_wave4.py --bin build/ontzip --out-dir
  experiments/redteam-wave4/results` with the venv Python (numpy/pod5/h5py); gates
  2027-01-01T06:10:13Z, suites 06:10:13Z–06:25:17Z (`wave4_summary.json` `generated_at`
  06:25:17Z), audit probe standalone 06:26:18Z; 965 s; `serious_total=0`): corrupt 16/16
  codecs, **28,616 cases** (28,566 `clean_fail`, 50 `accepted_invalid` bam2, non-serious);
  fuzz 21/21 targets, **1,856 cases** (1,280 file: 808 `accepted_invalid` / 472 `clean_fail`;
  576 payload `clean_fail`); stream 22/22; cross_version 47/47 (21 legacy); platform **38/38**
  (35 previous + `ontc_dna_cm` + `vcf4_side_streams` + `ontc_bam_range`); audit **46 probes**,
  43 ok / 3 info / 0 defects (43 previous + `help_no_dna_cm` + `dna_cm_opt_out` +
  `corpus_range_overflow`; the 3 info are the pre-existing `auto_tiny_fastq` note plus the two
  new observations above). Counts for the unchanged suites are identical to the Wave 11A run
  on `86315f12…` (§13.13); host load was 14-25 during the run.
- **Results refreshed:** `results/wave4_summary.json` (build sha256 `999bfd1d…`, size
  11,666,019), `wave4_report.md`, `stream.json`, `platform.json`, `audit.json`,
  `audit_probe.json`, `audit_probe.log`, and `run.log` (scrubbed to `python3` command paths).
  `corrupt.json`, `fuzz.json`, and `cross_version.json` are byte-identical to the Wave 11A
  committed results (deterministic outputs; `cross_version.json` manifest path scrubbed to
  `~/ontzip/experiments/redteam-wave4/golden/manifest.json`).
- **Not re-run in H2i:** the legacy `experiments/redteam` suite (unchanged; the Wave 4
  suites above plus legacy conformance 50/50 cover its code paths).

### 13.15 Wave 13A fixes for the Wave 11+12 H2i observations (`b87af1e` / `8e58609`, `e426ce81…`, 2027-01-01)

Base `origin/main` `b87af1e` (Wave 13C v1.0.1 release notes/changelog on the Wave 11+12 H2i
verified `8e58609`; same product tree as Wave 12A ONTC DNA-CM block codec / Wave 11B / Wave
12B / Wave 11C / Wave 11A / Wave 11D / Wave 10 H2h; Blood v0.0.28). Final binaries: `build/ontzip` **11,666,019 B** sha256
`e426ce814cfb318d52eb2e99bc10bbd2cd9a728a9b589c718da71a709dc97782`; `build/ontzip-linux`
**12,051,488 B** static x86-64 ELF sha256
`ddc42d69f30072822ba1d44fe69a5e875a2df92928ba33aed8bf470985cdc036`; `blood check` ok,
`blood lint` 0 findings (1 pre-existing `swappable_str_params` advice at
`src/cram/cram.blood:113`), `blood test --timeout 120` **314/314** (312 previous + 2 new),
`selftest` 34/34, legacy conformance **50/50** (16 legacy, 34 current; refreshed for
`e426ce81…`), Python **46/46**, `make lib-test` 13/13 (`build/libontzip.dylib` 10,202,860 B
`d540b3c6…`, `build/libontzip.a` 14,992,040 B `6c2ec5b6…`, `include/libontzip.h` 12,370 B
`b4d57643…`; lib hashes unchanged from H2i), `make linux` ok.

- **What changed in Wave 13A (code).** Fixes the three H2i observations (§13.14):
  - `src/corpus/cli.blood`: `corpus range` parses positional arguments plus optional
    `--threads N` (default 4; unknown `-` options fail `UsageError`), rejects
    `len > std.u64.MAX - start` with
    `ontzip.io.UsageError { msg: "range overflow: offset + length exceeds u64" }` before
    computing `end = start + len`, and calls `extract_range_t(..., threads)`.
    `corpus range <arc> <member> 1 18446744073709551615 -` now exits 2 with
    `corpus: range overflow: offset + length exceeds u64`, no trap, no output; offset `0`
    with length `18446744073709551615` still succeeds (clamped at `raw_size`, returns the
    member).
  - `src/io.blood`: `print_usage` corpus create line ends `[--threads N] [--no-lzma]
    [--no-dna-cm]` and corpus range line ends `[--threads N]` (the `corpus` subcommand usage
    already listed both flags).
  - `src/corpus/extract.blood`: `extract_range_ontz_bgzf` validates the ONTZ container first
    (`Reader.open_refs(cont_path, empty_refs())`, codec/entries/`total_raw` checks) and only
    builds the reference when `raw_hi > raw_lo && m.ref_name.len() > 0`, so empty ranges and
    zero-raw EOF-block clamps (`raw_hi == raw_lo`) skip reference decode while crafted
    container errors still fail cleanly; `append_ref_bases` groups chunk slices into block
    spans (`RefChunkSpan`) and decodes blocks in windows of `clamp(threads, 1, 4)` via
    `std.tasks.par_map(decode_block_payload)`, validating span bounds and v1 chunk CRC32C
    (`threads <= 1` keeps the sequential path); `build_bam_ref_memory` and `materialize_ref`
    now select all reference contigs in reference order for `bam`/`bam2` members (CRAM/other
    codecs keep `needed_contigs`), fixing a latent BAM2 `ref_hash` mismatch when a BAM header
    names a subset of reference contigs; `extract_range_t` accepts `threads` (wrapper
    `extract_range` keeps default 4).
  - Per-contig FASTA block selection was evaluated and not landed: BAM2 block headers store
    `ref_hash` over the full concatenated reference mixed with each contig length
    (`src/bam/ref.blood` `ref_hash`; computed at encode in `src/ffi/bamz2.c`), the decoder
    rejects `ref->hash != ref_hash` (current and legacy v2/v3 copies), and `ref_map` indexes
    full reference contig order. A partial reference would require forging the stored
    `ref_hash` and remapping `ref_map`, weakening the hash binding and breaking
    container-level decode for records on other contigs; estimated gain was modest (~12% on
    demo b3) versus the full-ref parallel build landed here.
- **Tests and fixture.** `tests/corpus_tests.blood` adds `corpus range cli rejects offset
  plus length overflow` (rc 2 message; offset 0 + max length rc 0) and `corpus ontz bam2
  multi-contig ref subset header and range threads` (subset-header `sample_chr2.bam` full
  extract + 8 ranges × `--threads 1/2`); `tests/platform_tests.blood` asserts the full
  `--help` corpus create/range lines and both flags. New fixture
  `tests/fixtures/cram/sample_chr2.bam` (462 B, sha256
  `29dbcc6ef7fb21532d2161e3d81ec41db07e5d708e87a4ee880ae44a479fecbc`; @SQ chr2 only; r5/r6
  on chr2 + unmapped r4).
- **Measurements (BAM/BAM2 ONTC range on 4-member `small.ontc`, 122,688,585 B sha256
  `8fc6ec0375b1a7055b08013048dbd2628dbe03378bc0efb0fcf1a204473b0fab`, created on `999bfd1d…`
  with `--threads 12`; 4 members, 2 refs, 36,292 chunks, 37 blocks, `blocks_comp`
  122,595,504 B; full details in `docs/PLATFORM.md` §35).** Baseline `999bfd1d…` → Wave 13A
  `e426ce81…` default 4T: demo empty 105.62 s / 804,896,768 B → **0.21 s** / 37,044,224 B;
  demo clamp 103.79 s / 804,896,768 B → **0.21 s** / 37,076,992 B; demo b3 194.30 s /
  804,913,152 B → **76.10 s** / 1,934,835,712 B; normal b0 144.10 s / 517,750,784 B →
  **112.38 s** / 1,565,720,576 B; all outputs byte-exact vs the original
  `corpora/wave2/*.bam` slices (SHA-256 `e3b0c442…`, `41f45e0c…`, `1017f9a6…`, `941893a3…`).
  `--threads 1` (sequential low-memory reference decode) on the final build: empty 0.20 s /
  37,060,608 B, clamp 0.20 s / 37,109,760 B, b3 202.72 s / 822,886,400 B (load 10.09→19.18),
  normal b0 93.11 s / 503,889,920 B (load 19.18→7.69); an earlier dev-build `--threads 1`
  run at load 10.97→8.36 gave 168.57 s / 764,248,064 B and 148.16 s / 457,605,120 B. Host
  load varied (sibling thread); non-empty wall times remain dominated by the 4-thread BAM2
  container decode, while empty/clamp skip the reference build and drop ~500x wall / ~22x
  RSS.
- **Probe updates (Wave 13A).**
  - `help_no_dna_cm` (audit): checks `--no-dna-cm` and `--no-lzma` in top-level `--help`,
    `corpus` usage, and `docs/USAGE.md` + `docs/PLATFORM.md`; status `ok` iff all pass (no
    longer `info`). Observed: `top-level --help lists --no-dna-cm=True --no-lzma=True;
    corpus usage lists --no-dna-cm=True --no-lzma=True; docs/USAGE.md+docs/PLATFORM.md
    document both=True`.
  - `corpus_range_overflow` (audit): status `ok` iff `clean_fail` (no longer `info`).
    Observed: `clean_fail: rc=2 stderr=corpus: range overflow: offset + length exceeds u64`
    (pre-existing trap on `bf2b6537…`, `86315f12…`, `2d1052a7…`, `4afd26f9…`).
  - `ontc_bam_range` (platform): adds the subset-header BAM2 archive (full extract + 18
    valid ranges across `--threads 1/2/4`) and an unknown-option bad request:
    `archives=2 crafted=66 clean_fail=55 accepted_valid=49 bad_requests=20 bad_clean_fail=20`
    (was `accepted_valid=31 bad_requests=19 bad_clean_fail=19`), 0 serious.
- **Refreshed suites on `e426ce81…`** (`run_wave4.py --bin build/ontzip --out-dir
  experiments/redteam-wave4/results` with the venv Python; window
  2027-01-01T08:30:57Z–08:39:06Z (`wave4_summary.json` `generated_at` 08:39:06Z), 489.4 s;
  `serious_total=0`): corrupt 16/16 codecs, **28,616 cases** (28,566 `clean_fail`, 50
  `accepted_invalid` bam2, non-serious); fuzz 21/21 targets, **1,856 cases** (1,280 file:
  808 `accepted_invalid` / 472 `clean_fail`; 576 payload `clean_fail`); stream 22/22;
  cross_version 47/47 (21 legacy); platform **38/38**; audit **46 probes**, 45 ok / 1 info
  / 0 defects (the 1 info is the pre-existing `auto_tiny_fastq` note). Audit probe
  standalone rerun 2027-01-01T08:54:35Z: same 45 ok / 1 info / 0 defects. Counts for the
  unchanged suites are identical to the H2i run on `999bfd1d…` (§13.14).
- **Results refreshed:** `results/wave4_summary.json` (build sha256 `e426ce81…`, size
  11,666,019), `wave4_report.md`, `platform.json`, `audit.json`, `audit_probe.json`,
  `audit_probe.log`, `corrupt.json` (regenerated with the harness oracle binary
  `build/redteam-wave4` present, `oracle_valid: true`, same counts), `stream.json`,
  `cross_version.json` (manifest path scrubbed to
  `~/ontzip/experiments/redteam-wave4/golden/manifest.json`), and `run.log` (scrubbed to
  `python3`/`~/ontzip` paths). `fuzz.json` is byte-identical to the H2i run.
  `docs/conformance/legacy_fixtures.{json,md}` refreshed for `e426ce81…`.
- **Not re-run in Wave 13A:** full conformance matrix, the 16-member combined ONTC archive
  create/verify/extract/range checks, and GitHub Actions x86-64 Linux runtime verification
  (`make linux` built the static binary locally: 12,051,488 B `ddc42d69…`, static stripped
  x86-64 ELF). `docs/RELEASE_NOTES_v1.0.1.md` not edited by Wave 13A (Wave 13C `b87af1e`
  rewrote it for the H2i-verified `8e58609` build).

### 13.16 Wave 13+14 H2j final verification (`b2fbcf1`, `846289b7…`, 2027-01-01)

Base `origin/main` `b2fbcf1` (Wave 14B BAMZ v6 6 MiB default block size + SME batch worker
policy on Wave 14A `3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes
on Wave 13C `b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; Blood v0.0.28). Final
binaries: `build/ontzip` **11,699,123 B** sha256
`846289b729788c7bd3bd551674852a62136b9c55204fed88bad6128104c350a6`; `build/ontzip-linux`
**12,054,816 B** static x86-64 ELF sha256
`3b53e1e7cbbe81cee62d8e4af1e9c807d792b35d9b00bc794ae59f85c6f9ada3`; `build/libontzip.dylib`
10,219,436 B `aa1a5024…`; `build/libontzip.a` 15,013,376 B `375aafd7…`;
`include/libontzip.h` 12,370 B `b4d57643…`. Gates: `blood check` ok; `blood lint` 0 findings
(1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`); `blood test
--timeout 120` **317/317**; `selftest` 34/34; legacy conformance **50/50** (16 legacy, 34
current; refreshed for `846289b7…`); Python **46/46**; `make lib-test` 13/13; `make linux` ok.

- **What changed in Waves 13A/14A/14B (code, since H2i `999bfd1d…`).** Wave 13A fixes the
  three H2i observations (`corpus range` offset+length u64 overflow clean usage error exit 2;
  top-level `--help` lists `--no-lzma`/`--no-dna-cm`/`--threads`; BAM/BAM2 ONTC range skips
  the reference build for empty/zero-raw ranges and parallelizes reference block decode in
  4-block windows, `corpus range --threads N` default 4; BAM2 subset-header ref fix). Wave 14A
  integrates the FQZ10 SME batch-16 quality MLP path (`src/ffi/fqz9_qual.c`): runtime SME
  gate + model/input eligibility, T=128 default on SME hosts at `--threads 4` (T=192 at
  `--threads 6+`), T=1..255 decoder support, deterministic LPT for T>16, canonical
  byte-identical fallback for non-SME hosts/small inputs, `ONTZIP_SME=0` / `ONTZIP_SME_T=N`
  hooks; old T≤16 archives decode unchanged, old readers reject T>16 cleanly. Wave 14B changes
  the BAMZ v6 (`--codec bam2`) default block size to **6 MiB**
  (`DEFAULT_BAM2_BLOCK = 6_291_456`); explicit `--block-size` is honored verbatim
  (`--block-size 32M` reproduces pre-14B bytes), `--profile max`/`archive` select 32 MiB, BAMZ
  v1/VCF4/BEDZ defaults unchanged, ONTC BAM2 members follow the 6 MiB default unless
  `--codec-block-size` is set; SME batch decode worker policy is
  `nw = clamp(ceil(nblocks/16), 2, nt)`. No ONTZ container, payload magic/version, B4 framing,
  model, codec ID or decoder acceptance rule changed.
- **New probes (Wave 14A/14B paths).**
  - `fqz10_sme_batch` (platform): synthetic 192 reads × 2,048 bases FASTQ (393,216 bases,
    built-in gm model) → default `T=128`, `ONTZIP_SME=0` `T=4`, `ONTZIP_SME_T=16` `T=16` with
    container bytes equal to canonical T=16 (`T16_bytes_equal=True`), `ONTZIP_SME_T=255` →
    `T=192`; all round-trips byte-exact; 18 crafted mutations (T=0/17/255 with valid block
    CRCs, payload flips, truncations, appends): `crafted=18 clean_fail=18 accepted_valid=0`,
    0 serious.
  - `bamz6_default_block` (platform): synthetic BAM encode header checks —
    `bam2_default=6291456`, `bam2_explicit_8m=8388608`, `bam2_explicit_32m=33554432`,
    `bam2_profile_max=33554432`, `bam2_profile_archive=33554432`, `auto_profile_max=33554432`,
    `bam_v1_default=33554432`; all round-trip byte-exact; 0 serious.
  - `bam2_default_block_size` (audit, `ok`): `bam2_default=6291456 bam2_8M=8388608
    bam2_profile_max=33554432 bam_v1_default=33554432 docs_6MiB=True roundtrip_ok=True`.
  - `fqz10_sme_roundtrip` (audit, `ok`): `sme_host=True default_T=128 sme0_T=4 sme_T16_T=16
    canonical_T16_T=16 sme_T255_T=192 T16_bytes_equal=True roundtrip_ok=True`.
  - `help_no_dna_cm` and `corpus_range_overflow` (audit) are now `ok`: the two H2i
    observations are fixed by Wave 13A (range overflow → `clean_fail: rc=2 stderr=corpus: range
    overflow: offset + length exceeds u64`; top-level `--help` lists both flags). The only
    remaining audit `info` is the pre-existing `auto_tiny_fastq` note.
  - Harness: `common.run_cmd`/`Cli.run` accept `env` so probes can exercise the
    `ONTZIP_SME`/`ONTZIP_SME_T` hooks; `platform_test.py` and `audit_probe.py` gained the four
    probes above.
- **Refreshed suites on `846289b7…`** (`run_wave4.py --bin build/ontzip --out-dir
  experiments/redteam-wave4/results` with the venv Python; gates 2027-01-01T12:18:57Z, suites
  12:18:57Z–12:47:42Z (`wave4_summary.json` `generated_at` 12:47:42Z), audit standalone
  12:49:54Z; 1,857 s; host load 85–200 from sibling experiment threads; `serious_total=0`):
  corrupt 16/16 codecs, **28,616 cases** (28,566 `clean_fail`, 50 `accepted_invalid` bam2,
  non-serious); fuzz 21/21 targets, **1,856 cases** (1,280 file: 808 `accepted_invalid` / 472
  `clean_fail`; 576 payload `clean_fail`); stream 22/22; cross_version 47/47 (21 legacy);
  platform **40/40** (38 previous + `fqz10_sme_batch` + `bamz6_default_block`); audit **48
  probes**, 47 ok / 1 info / 0 defects (46 previous + `bam2_default_block_size` +
  `fqz10_sme_roundtrip`; the 2 previously-info probes now ok). Counts for the unchanged
  suites are identical to the H2i run on `999bfd1d…` (§13.14).
- **Results refreshed:** `results/wave4_summary.json` (build sha256 `846289b7…`, size
  11,699,123), `wave4_report.md`, `platform.json`, `audit.json`, `audit_probe.json`,
  `audit_probe.log`, `stream.json` (timings load-confounded), `cross_version.json` (manifest
  path scrubbed to `~/ontzip/experiments/redteam-wave4/golden/manifest.json`), and `run.log`
  (scrubbed to `python3`/`~/ontzip` paths). `corrupt.json` and `fuzz.json` are byte-identical
  to the H2i run.
- **Not re-run in H2j:** the legacy `experiments/redteam` suite (unchanged; the Wave 4
  suites above plus legacy conformance 50/50 cover its code paths).

### 13.17 Wave 15A H2k final verification (`27519fc`, `55fbf510…`, 2027-01-02)

Base `origin/main` `27519fc` (FQZ9 v3 reference-relative `fastq-nn` on Wave 13+14 H2j-verified
`7395555` = Wave 14B BAMZ v6 6 MiB default block size + SME batch worker policy on Wave 14A
`3e25cad` FQZ10 SME batch-16 quality MLP path on Wave 13A `8a3ae9e` fixes on Wave 13C
`b87af1e` v1.0.1 release notes on H2i-verified `8e58609`; Blood v0.0.28). Final binaries:
`build/ontzip` **11,765,619 B** sha256
`55fbf510e275a1bf88653fcc3a290c2bf6b5155476c9e9bb4747475ec9c0ba36`;
`build/ontzip-linux` **12,128,800 B** static x86-64 ELF sha256
`5b7ac6100e0726183ff3a015a7243d6f878bd148bcb3e802ab9b35ae6c7dd628`; `build/libontzip.dylib`
10,285,676 B `981be663…`; `build/libontzip.a` 15,119,360 B `4d973b51…`;
`include/libontzip.h` 12,370 B `b4d57643…`. Gates: `blood check` ok; `blood lint` 0 findings
(1 pre-existing `swappable_str_params` advice at `src/cram/cram.blood:113`); `blood test`
321 tests — 318 passed at `--timeout 120` (240 s for the SME test) under host load 30–37,
3 timeouts (SME at 240 s; two platform v2 bam2 random-access tests at 120 s), all 3 pass
standalone at higher timeouts (SME 561 s, bam2 63 s and 24 s), 0 assertion failures;
`selftest` 34/34; legacy conformance **50/50** (16 legacy, 34 current; refreshed for
`55fbf510…`); Python **46/46**; `make lib-test` 13/13; `make linux` ok.

- **What changed in Wave 15A (code, since H2j `7395555`).** Append-only FQZ9 archive version 3
  (`src/ffi/fqz_ref.c` + `fqz_ref_rc.h`, `src/fastq/nn_codec.blood`, `src/bam/zstd.blood`,
  `lib/capi.blood`, `src/io.blood`, `src/platform/{api,index,info,registry}.blood`): FRF1
  metadata (reference SHA-256 + contig table) and B10 order-12 reference-relative range-coded
  sequence section from minimap2 PAF `cs:Z:` short tags; FQZ10 neural quality section/model
  and FQZ5 tokenized headers (zstd-19 raw-header fallback for hg002) unchanged; `--ref`/`--paf`
  CLI options; decode/verify/info --deep/index/get-* require `--ref`; old readers reject v3
  cleanly. H2k's first pass on `ed36be50` found D1 (false/stale PAF match runs trusted →
  silent base corruption) and D2 (`*AA`/`*aa` → zero-frequency symbol → infinite loop);
  `27519fc` fixes both by loading/hashing the reference once in `fqz_ref_enc_seq` and
  verifying every match run and mismatch reference base against the reference via a `pread`
  window, rejecting identical-base mismatches, validating `cs` reference letters and bounds,
  and guarding `fm_enc`/`rc_enc_freq`.
- **New probe (Wave 15A path).**
  - `fqz9_v3_paf` (platform, **pass**, 46 checks): synthetic 120 bp ref + 4 reads (forward
    mismatch/indel, reverse match, reverse mismatch, unaligned); good `enc`/`dec`/`verify`/
    `info --deep --ref`/`index build`/`get-record`/`get-range`/decode-with-`.fai` ok; no-ref,
    missing ref, wrong reference SHA, wrong contig table, wrong contig length, verify
    wrong SHA, container header/block-header/payload corruption, truncation/append, crafted
    archive mutations with refreshed CRCs (version, raw length, meta, truncation) all
    clean-fail; bad PAFs (false match, wrong mismatch ref base, `*AA`, `*aa`, truncated
    `*`, no `cs`, garbage, unknown qname, `tend` mismatch, missing file, non-ACGT read) all
    clean-fail; flag rejections (`--bogus`, `--paf` non-fastq-nn, `--paf` without `--ref`,
    `--ref` without `--paf`, `--random-access`, `--chunk-bases`, `--index` with `--ref`)
    rc 2 / clean-fail; old binary `846289b7…` (`ONTZIP_OLD_BIN`) rejects v3: `dec` rc 1
    `CodecError.BadVersion { version: 3 }` no output, `verify` rc 1, `enc` clean-fail.
- **Refreshed suites on `55fbf510…`** (`run_wave4.py --bin build/ontzip --out-dir
  experiments/redteam-wave4/results` with the venv Python and `ONTZIP_OLD_BIN` set to the
  pre-v3 `846289b7…` binary; gates 2027-01-02T01:44:58Z, suites 01:45:04Z–02:09:19Z
  (`wave4_summary.json` `generated_at` 02:09:19Z), audit standalone 02:09:54Z; 1,496 s;
  host load 11–52; `serious_total=0`): corrupt 16/16 codecs, **28,616 cases** (28,566
  `clean_fail`, 50 `accepted_invalid` bam2, non-serious); fuzz 21/21 targets, **1,856
  cases** (1,280 file + 576 payload); stream 22/22; cross_version 47/47 (21 legacy);
  platform **41/41** (40 previous + `fqz9_v3_paf`); audit **48 probes**, 47 ok / 1 info /
  0 defects (only pre-existing `auto_tiny_fastq` remains info). Counts for the unchanged
  suites are identical to H2j on `846289b7…` (§13.16); `platform.json` adds `fqz9_v3_paf`.
- **Results refreshed:** `results/wave4_summary.json` (build sha256 `55fbf510…`, size
  11,765,619), `wave4_report.md`, `platform.json`, `audit.json`, `audit_probe.json`,
  `audit_probe.log`, `stream.json`, `cross_version.json` (manifest path scrubbed to
  `~/ontzip/experiments/redteam-wave4/golden/manifest.json`), and `run.log` (scrubbed to
  `python3`/`~/ontzip` paths).
- **Not re-run in H2k:** the legacy `experiments/redteam` suite (unchanged; the Wave 4
  suites above plus legacy conformance 50/50 cover its code paths).

### 13.18 Wave 15B H2k final verification (`1fb261e` / `84b3046`, `ff280bc8…`, 2027-01-02)

Independent verification and landing of Wave 15B (ONTC DNA-CM2 block codec `BLOCK_DNA_CM2 = 4`,
`84b3046` merged onto Wave 15A H2k `161ed44`). Gates: `blood check` ok, `blood lint` 0
findings + 1 pre-existing advice, `blood test --timeout 120` 322/322 (0 failures, 0 timeouts,
86 s), selftest 34/34, legacy 50/50 (refreshed `ff280bc8…`), Python 46/46, `make lib-test`
13/13, `make linux` ok (`ea16cc2b…`).

- **New probe `ontc_dna_cm2` (platform):** builds a 1.5 MiB random-ACGT archive at 1 MiB
  blocks (1 codec-4 + 1 codec-3 block), a 4 MiB archive at 2 MiB blocks (2 codec-4 blocks), a
  192 KiB archive at 64 KiB blocks (3 codec-3 blocks) and a `--no-dna-cm` 4 MiB archive (0
  codec-3/4 blocks); round-trips, `verify`, `extract` and 7 valid ranges byte-exact; 43
  crafted mutations (payload byte flips, truncations, append, codec 0/1/3/5/255, raw_len,
  comp_len, off, raw_crc; codec 3↔4 swaps) → 38 clean_fail, 5 accepted_valid (mutations that
  leave decoded bytes + CRC valid), 0 mixed, 0 silent corruption, 0 crash/trap; old 15A
  binary `55fbf510…` rejects the codec-4 archive (`info`/`extract` rc 1 `bad block table
  entry`, no output) and still decodes/creates codec-3 archives; new binary decodes old
  codec-3 archives.
- **Probe updates:** `probe_ontc_cram_recipe` OOB block codec mutation changed 4 → 5 (codec
  4 is now valid); `probe_wave15_fqz9_v3_paf` old-binary checks use `ONTZIP_OLD_BIN_PRE15A`
  (H2j `846289b7…`) and unpack `common.classify` correctly (latent tuple bug when the old
  binary accepted v3); the 15B probe uses `ONTZIP_OLD_BIN_PRE15B` falling back to
  `ONTZIP_OLD_BIN` (15A `55fbf510…`).
- **Refreshed suites on `ff280bc8…`** (2027-01-02T06:50:32Z–2027-01-02T07:02:56Z, 744 s, host load
  4.8–8.3; `serious_total=0`): corrupt 16/16 codecs, 28,616 cases; fuzz 21/21 targets,
  1,856 cases; stream 22/22; cross_version 47/47 (21 legacy); platform **41/41** probe
  results (40 Wave 15A probes + `ontc_dna_cm2`); audit 48 probes, 47 ok / 1 info / 0 defects
  (only pre-existing `auto_tiny_fastq`). Counts for unchanged suites match §13.17.
- **Results refreshed:** `results/wave4_summary.json` (build sha256 `ff280bc8…`, size
  11,782,275), `wave4_report.md`, `platform.json`, `audit.json`, `audit_probe.json`,
  `audit_probe.log`, `stream.json`, `cross_version.json` (manifest path scrubbed), `run.log`
  (scrubbed to `python3`/`~/ontzip` paths); `corrupt.json`/`fuzz.json` refreshed.
- **16-member archive re-create (ONTC):** 1,583,780,097 B `f06553d5…` vs baseline
  1,584,145,154 B `d3d94ace…` (−365,057 B = −365,052 B DNA blocks + −5 B metadata comp);
  verify OK 16/16; old 15A binary rejects cleanly; new binary decodes baseline codec-3
  archive byte-exactly. Details in `docs/RESULTS.md` Wave 15B H2k.

### 13.19 Wave 15D H2k final verification (`c4fa0a4` / `e7b0d4c`, `36f29713…`, 2027-01-02)

Independent verification and landing of Wave 15D (FQZ10 no-ref header robustness + structured
FASTQ headers + structured BLOW5 metadata, `e7b0d4c` merged onto Wave 15B H2k `9b1933f`).
Gates: `blood check` ok, `blood lint` 0 findings + 1 pre-existing advice, `blood test --timeout
120` 328/328 (0 failures, 0 skipped, 0 timeouts, 92 s), selftest 34/34, legacy 50/50
(refreshed `36f29713…`), Python 46/46, `make lib-test` 13/13, `make linux` ok (`0fdccaf2…`).

- **New probe `fqz10_structured` (platform):** synthetic 200-read UUID-headered FASTQ with
  keys encodes to FQZ9 v1 flags 5 (all-plus + structured typed-column), decodes byte-exact,
  verifies; rebuilt container decodes identically. 34 crafted mutations with refreshed
  container CRCs (flags unknown bit 4/5, two layouts 0x07, no layout 0x01, zero 0x00; header
  n_reads/n_keys/keylen corruption; truncations, trailing byte; archive version 2/9) →
  34 clean_fail, 0 accepted, 0 crash/trap. Heterogeneous UUID-header FASTQ → flags 9
  (all-plus + raw-zstd); rebuilt decodes byte-exact; 6 crafted mutations (flags 5/11/1,
  truncation, trailing, corrupt raw frame) clean_fail. Non-UUID headers rejected cleanly
  (`fastq-nn header`). FQZ9 v3 64-read `--ref`/`--paf` synthetic → mode 0 header flags 5,
  decodes byte-exact, verify --ref ok; 7 crafted mutations (flags 0x07/0x15, header n_reads,
  header mode 2, version 9, truncation, trailing) clean_fail. Old 15B binary `ff280bc8…`
  rejects structured FQZ10 (`dec` rc 1 `fastq header`, no output), raw-zstd flag bit 3,
  and v3 structured (rc 1, no output; verify not ok), and encodes legacy tokenized FQZ10
  (flags 3) and v3 mode 0 archives that the new reader decodes byte-exactly.
- **New probe `blow5_meta_v4` (platform):** synthetic 300-record mode-0 BLOW5 matching the
  structured schema encodes to B5Z2 inner version 4 (meta_raw 35,292 B → meta_comp 5,982 B,
  fmt 1), decodes byte-exact, verifies; rebuilt container decodes identically. B5Z3 v4
  (`--codec blow5-sf --model models/model_uhr_fast64.sfm --sf-lr 0.003 --sf-bias-mode 15`)
  also version 4 fmt 1, decodes byte-exact, verifies. Four fallback inputs (varying
  read_group, non-UUID rid, non-canonical channel, 2-record tiny) all write B5Z2 version 2
  byte-identically to the old 15B binary and round-trip. 27 crafted mutations with refreshed
  container CRCs (version 5/1/2, fmt 2, corrupt meta, meta truncation/append, meta_raw +100,
  meta_comp −5, header CRC, flags/recm/sigm/n_records/hdr_len flips, fallback v2 forced to
  v4, B5Z3 version 5/3, fmt 2, meta truncation) → 27 clean_fail, 0 accepted, 0 crash/trap;
  container-level corrupt/truncated/append cases clean_fail. Old 15B binary `ff280bc8…`
  rejects B5Z2 v4 and B5Z3 v4 cleanly (`dec` rc 1 `Unknown frame descriptor`, no output;
  `verify` ok: false) and decodes the fallback v2 containers; new reader decodes old 15B
  B5Z2 v2 containers byte-exactly.
- **Probe updates:** `platform_test.py` on main (15B fixes: `probe_ontc_cram_recipe` OOB
  codec 5, `probe_wave15_fqz9_v3_paf` `ONTZIP_OLD_BIN_PRE15A` + classify fix,
  `probe_wave15_ontc_dna_cm2`) plus `probe_wave15_fqz10_structured` and
  `probe_wave15_blow5_meta_v4`; old-binary checks use `ONTZIP_OLD_BIN` (15B `ff280bc8…`).
- **Refreshed suites on `36f29713…`** (2027-01-02T09:38:33Z–2027-01-02T09:47:46Z, 553 s, host load
  1.6–2.9; `serious_total=0`): corrupt 16/16 codecs, 28,616 cases; fuzz 21/21 targets,
  1,856 cases; stream 22/22; cross_version 47/47 (21 legacy); platform **43/43** probe
  results (41 Wave 15B probes + `fqz10_structured` + `blow5_meta_v4`); audit 48 probes,
  47 ok / 1 info / 0 defects (only pre-existing `auto_tiny_fastq`). Counts for unchanged
  suites match §13.18.
- **Results refreshed:** `results/wave4_summary.json` (build sha256 `36f29713…`, size
  11,931,395), `wave4_report.md`, `platform.json`, `audit.json`, `audit_probe.json`,
  `audit_probe.log`, `stream.json`, `cross_version.json`, `corrupt.json`, `fuzz.json`,
  `run.log` (paths scrubbed to `python3`/`~/ontzip`).
- **16-member archive re-create (ONTC):** re-created on the combined build `36f29713…`: **1,583,113,580 B** sha256 `dd90b38b1cfef6217117ce8a44263426776c2a1c323907141c86157f0fe8995` (174,254 chunks, 211 blocks: 150 raw, 33 zstd, 0 LZMA, 28 DNA-CM2; verify OK 16/16; create 882.52 s / verify 894.06 s, max RSS 4.19 GB / 2.81 GB, host load 2.25–7.54); −666,517 B vs Wave 15B H2k 1,583,780,097 B `f06553d5…`, −1,031,574 B vs baseline H2j 1,584,145,154 B `d3d94ace…`; zymo content −1,467,353 B, UHR −280,353 B, other 14 members unchanged (plasmid_basecalls routing unchanged `fastq-cons`); block repacking (212 → 211 blocks, zstd 34 → 33) offsets the member delta by +1,081,571 B; old binaries reject new payloads cleanly; new binary decodes old 15B/H2j archives byte-exactly; range checks 12/12 VCF/BED + 8/8 BAM + 6/6 malformed requests rejected cleanly + 7/7 full extracts SHA = source.
