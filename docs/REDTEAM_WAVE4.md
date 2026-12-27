# ONTZ Wave 4 — reliability & correctness test plan

Status: Wave 1 deliverable (2026-12-27). Baseline verified on Blood v0.0.25,
`build/ontzip` 3,271,315 B sha256 `e61bf6089e748ae6a92ab0f089e9b2e8fd1f5efa332f4e426919b4890813a1ca`.
Harness: `experiments/redteam-wave4/` (own Blood package + Python drivers).
Baseline evidence: `experiments/redteam-wave4/baseline/` and `results/`.

## 1. Scope

Extend red-team/fuzzing to the Wave 4 formats and codecs as they land — **FAST5,
SLOW5/BLOW5, CRAM, BED, VCF v2, FQZ6, SCM4, BAMZ v3** — plus platform features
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
- No cases/fuzzers for FAST5, SLOW5/BLOW5, CRAM, BED, VCF v2, FQZ6, SCM4, BAMZ v3.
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
→ `results/audit_probe.json` (**22 defects, 10 ok, 1 info**).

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
| FQZ6 (planned) | `fqz6` | 2 | `FQZ6` | auto | auto | auto | auto | auto | — | — |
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
| FASTQ | `FQZ1` `FQZ2` `FQZ3` `FQZ4` `FQZ5` `FQZR` | `FQZ2` decode-only legacy; `FQZ4` version byte 1 (cm) / 2 (static rANS); `FQZ6` planned |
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
- **FQZ6**: FASTQ 4-line input; same edge cases as FQZ1/FQZ4/FQZ5 (empty, one
  record/base, N bases, lowercase, CRLF, missing trailing newline, plus line with
  id, header description, identical/near-identical reads, homopolymer, quality
  extremes, zero-length seq, 1M-base read).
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

- **New codecs not landed yet**: FAST5, SLOW5/BLOW5, CRAM, BED, VCF v2, FQZ6,
  SCM4, BAMZ v3 are registered and auto-discovered; their builders are ready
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
