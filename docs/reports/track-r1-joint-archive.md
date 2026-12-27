# Track R1 — joint run-level archive (signal + basecalls + quality) on `plasmid_556.pod5`

Thread: `experiment` — completed 2026-12-27 01:57 UTC.

## Outcome

**Verdict: the joint run-level archive does not beat the best separate codecs on this
pair.** Best separate sum is **518,321,786 B** (native pod5 codec 514,970,977 B +
FQZ4 3,350,809 B); the 10% target is **466,489,607 B**. Measured cross-layer
conditioning saves at most **~2.53 MB (0.49%)** empirically (quality ~6 KB + signal
k-mer ~2.52 MB extrapolated), leaving the joint projection at **515.79 MB**, still
**49.3 MB above** the 10% target. No commits, no PR; experiment package and handoff
data are left in the working tree and artifacts.

### 1. Data matching and the critical data finding

- `corpora/wave2/plasmid_556.pod5`: 556,222,416 B, 208 reads, 654,130,945 samples
  (avg 3,144,860 samples/read; max 25,891,039 samples = 51.8 MB raw int16),
  1,308,261,890 raw int16 bytes, samples SHA-256 `96a8c579…` (bench).
- Matched S3 `plasmid_2025.04` hac basecalls by pod5 read UUID:
  - streamed all 96 hac barcode FASTQs → 99 UUIDs found;
  - streamed the 1 GB hac unclassified FASTQ (166,814 records, 496,055,525 bases,
    0 `pi:Z` tags) → 104 of the remaining 109 UUIDs found; **5 UUIDs missing**;
  - assembled `corpora/wave2/plasmid_basecalls.fastq`: **203 records, 15,383,355 B,
    7,672,494 bases**, SHA-256
    `bc95750529491dad0d55ff81e83704d37ae8a801695df429776702d26d69499b`.
- **The matched basecalls are far shorter than the pod5 reads.** Median basecall
  ~14 kb vs ~250 kb expected at ~12.3 samples/base; only one read
  (`f1f6f1e4-24ca-4bfa-878c-d3cc42548f1e`) has a full-length ratio (12.285); the
  others have ratios 29–394,000. The pod5 reads are ultra-long chimeric reads
  (many quiet/open-pore runs). Dorado read-splitting gave subreads new UUIDs, so
  the parent-UUID record is only the first subread. Sup basecalls are also
  truncated (checked 3 reads: `a839d19d` hac 2,540 / sup 24,467; `6a275a67` hac
  4,534 / sup 30,215; `b9275219` hac 306,605 / sup 357,601; `f1f6f1e4` hac 53,605 /
  sup 53,678 — 28–49% of expected). FASTQ headers carry only `st/RG/DS`, no
  `pi/sp/ns/ts` tags.
- **Basecalls do not align to the pod5 signal at base level.** Evidence:
  - single-read held-out k-mer R² is negative (`f1f6f1e4`: **−0.0098**);
  - across-read first-4k-bases held-out R² 0.1471, but empirical residual entropy
    gain is only **0.0094 b/sample** (0.77 MB extrapolated to all 654M samples);
  - full-prefix held-out R² 0.0527, empirical gain **0.0309 b/sample** (2.52 MB
    extrapolated, 0.49% of the archive); Gaussian variance-based estimates are
    optimistic (0.115 / 0.039 b/sample); empirical H(y) 8.452 vs H(residual)
    8.442 / 8.421 bits;
  - earlier exploratory checks: within-read k-mer R² negative (~−0.09 on
    `f1f6f1e4`); base identity/GC correlation with chunk means ~0 at all lags and
    orientations (fwd, rc, reversed, complement); shift search ±3,000 bases and
    sample-offset search found no alignment; wide-band EM DP alignment (W=200)
    drifts at most 5 steps and R² stays 0.14.

### 2. Joint conditioning measurements (`experiments/joint-archive/tools/joint_probe.py`)

**Signal conditioned on bases** (12-sample chunk means, k-mer K=6, offset=2,
per-context ridge λ=10, held-out by read, seed 0, test 20%):

| Mode | Reads | Covered bases | Covered samples | Held-out R² | Gaussian b/sample | Empirical H(y) | Empirical H(resid) | Empirical gain b/sample | Extrapolated to 654M samples |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| First 4,000 bases | 202 | 732,279 | 8,787,348 | 0.1471 | 0.1148 | 8.4517 | 8.4423 | 0.0094 | 769,502 B |
| Full prefix | 203 | 7,672,487 | 92,069,844 | 0.0527 | 0.0391 | 8.4520 | 8.4211 | 0.0309 | 2,522,945 B |

Single-read within-read check (`f1f6f1e4`): held-out R² **−0.0098**, Gaussian
−0.0070 b/sample (overfits; no within-read predictability).

**Quality conditioned on signal features** (all 7,672,494 matched bases; signal
chunk features = 12-sample mean/std/mean|diff| quantized to 8 levels, q8):

- H(Q) = **4.2806 b/base**; H(Q|prevQ) = **2.6452 b/base**.
- MI(Q; base) = 0.0361; MI(Q; runlen) = 0.0291.
- MI(Q; signal chunk mean q8) = **0.0588**; std = 0.0094; noise = 0.0050.
- H(Q|prevQ, cmean) = **2.6390** → gain **0.00623 b/base = 5,976 B total**;
  cstd gain 0.00204 b/base; cnoise gain 0.00163 b/base. Negligible.

### 3. Separate codec baselines on the exact pair

**Signal** (`plasmid_556.pod5`, 208 reads, 654,130,945 samples):

| Codec | Bytes | bits/sample | Enc MB/s | Dec MB/s | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---|
| **Native pod5 codec (`--codec pod5`)** | **514,970,977** | **6.2981** | 26.9 (20.69 s) | 32.3 (17.21 s) | 51.15 MB enc / 33.26 MB dec | **PASS** SHA-256 `342d303b…` |
| POD5 VBZ (sum, bench) | 553,997,927 | 6.7754 | 549.3 | 547.4 | 2.81 GiB (Python) | PASS SHA-256 |
| FLAC 1.5.0 `-8` (bench) | 553,602,435 | 6.7705 | 90.4 | 272.1 | 2.66 MiB | PASS SHA-256 |
| zstd 1.6.0 `--ultra -22 -T1` (bench) | 608,477,607 | 7.4417 | 0.94 | 484.2 | 2.00 GiB | PASS SHA-256 |
| SCM1 8M blocks (nominal, **unverified**) | 512,189,761 | 6.2641 | — | — | — | **FAIL decode** (see §5) |
| SCM1 64M blocks (nominal, **unverified**) | 514,868,147 | 6.2968 | — | — | — | **FAIL decode** (see §5) |

**Basecalls** (`plasmid_basecalls.fastq`, 15,383,355 B, 7,672,494 bases):

| Codec | Bytes | bits/base | Enc MB/s | Dec MB/s | Peak RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---|
| **FQZ4 prototype (`experiments/fq-cm/fq_cm`)** | **3,350,809** | **3.4938** | 4.9 (3.15 s) | 4.1 (3.74 s) | 364.4 MB enc / 376.9 MB dec | **PASS** SHA-256 `bc957505…` |
| SPRING arm64 `-c -l` | 3,636,224 | 3.7914 | 15.9 (0.97 s) | 18.6 (0.83 s) | 93.0 MB enc / 83.9 MB dec | PASS SHA-256 |
| ONTZ FQZ1 (`--codec fastq --block-size 16M`) | 3,658,610 | 3.8148 | 118.3 (0.13 s) | 327.3 (0.05 s) | 26.2 MB enc / 29.0 MB dec | PASS SHA-256 |
| zstd 1.6.0 `-19 -T1` | 4,103,445 | 4.2786 | 1.6 (9.89 s) | 375.2 (0.04 s) | 105.4 MB enc / 13.7 MB dec | PASS SHA-256 |
| gzip `-9` | 4,542,395 | 4.7363 | 2.0 (7.62 s) | 699.2 (0.02 s) | 1.46 MB enc / 1.26 MB dec | PASS SHA-256 |
| CoLoRd 1.2.1 `-q org -p memory` | — | — | — | — | — | **FAIL** segfault exit 139, 0-byte output |

### 4. Joint ledger vs separate best (`experiments/joint-archive/results/ledger.json`)

- Best separate: native pod5 514,970,977 B + FQZ4 3,350,809 B = **518,321,786 B**.
- 10% target: **466,489,607 B**.
- Joint projection (empirical): **517,546,308 B** (first-4k gain, 0.15% below
  separate) to **515,792,865 B** (full-prefix gain, 0.49% below separate).
  Gap to the 10% target: **51.06 MB** / **49.30 MB**.
- Even with **zero-cost basecalls**, the signal would need ≤ 466,489,607 B =
  **5.705 b/s**, 9.4% below the native pod5 codec's 6.298 b/s. The nominal SCM1
  8M size (512,189,761 B) would give a sum of 515,540,570 B — still 49.05 MB above
  target and unverified. The basecalls are only 0.6% of the archive; the joint
  cross-layer redundancy measured here is <0.5%.

### 5. Root `ontzip` bug found: SCM1 on ONTR with ultra-long reads is undecodable

`ontzip enc --codec signal-scm` on an ONTR file with ultra-long reads produces an
archive that `ontzip dec` rejects with
`CodecError.Invalid { reason: raw length exceeds block size }`:

- Full plasmid ONTR (1,308,273,138 B raw, 208 reads): 8M blocks → 512,189,761 B
  (86 blocks, block raw lengths up to 18,969,846 B > 8 MiB); 64M blocks →
  514,868,147 B (17 blocks, block raw lengths 67.3–104.2 MB > 64 MiB). Both fail
  decode at 98,437,372 B output.
- `corpora/wave2/plasmid_subset.ontr` SCM1 (115,784,186 B, 20 blocks, raw up to
  37,333,618 B) also fails decode at 39,632,116 B with the same error.
- Root cause: `src/io.blood` `BlockReader.next_block` accumulates whole ONTR
  records until `cut >= block_size`, so a block can overshoot `block_size` by up
  to one record (up to 51.8 MB here); `src/container.blood` `block_raw_len_ok`
  allows only `block_size + ONTR_EXTENSION_CAP` (4 MiB) when
  `BLOCK_FLAG_RECORD_ALIGNED` is set. The Wave 1 `signal_subset.ontr` works because
  its reads are small (overshoot < 4 MiB). The native pod5 codec (`--codec pod5`)
  is verified and is the best verified signal codec on this corpus.

### 6. Files left

- `experiments/joint-archive/`: `package.blood`, `README.md`,
  `tools/joint_probe.py`, `tools/joint_ledger.py`, `tools/find_bc.py`,
  `tools/extract_unclass.py`, `tools/scan_unclass2.py`, `tools/getrec.py`,
  `results/joint_probe_4k.json`, `results/joint_probe_full.json`,
  `results/ledger.json`.
- `docs/reports/`:
  `plasmid_basecalls.fastq` (15,383,355 B, SHA-256 `bc957505…`),
  `parent_meta.json`, `pod5_meta.json`, `scan.log`, `missing_ids.txt`,
  `joint_probe_4k.json`, `joint_probe_full.json`, `ledger.json`,
  `joint_probe.py`, `joint_ledger.py`, `README.md`.

## PR

None. No commits were made; no PR was opened. Only `experiments/joint-archive/`
was added to the working tree; no root files were touched.

## Needs

- **maintainer decision:** fix the root ONTR block overshoot bug in
  `src/io.blood` `BlockReader.next_block` / `src/container.blood`
  `block_raw_len_ok` (out of my file ownership). Options: cap blocks at
  `block_size` (split a record across blocks), or allow the decoder to accept
  overshoot up to the largest record (or `MAX_DECODE_RAW`). This affects SCM1/SCM2
  on any ONTR with reads > 4 MiB raw, including `plasmid_556.pod5` and
  `plasmid_subset.ontr`.
- **Data:** the S3 hac basecalls are truncated subreads and do not align to the
  pod5 signal at base level. A true joint test needs full-length basecalls for the
  same molecules (e.g., full-length sup basecalls or re-basecalling the pod5
  without read splitting, or the original run's full-length FASTQ with matching
  UUIDs). Five UUIDs are absent from hac basecalls; sup was not fully scanned
  (3 reads checked showed 28–49% of expected length).
- No credentials or access needed.

## Cost

- Wall time: ~3.9 h thread wall (created 22:0xZ, report 01:57Z), including S3
  streaming of 96 barcode FASTQs + the 1 GB unclassified FASTQ, exploratory
  alignment/entropy analysis, baselines, and the probe.
- Compute: probe 6.2 s (4k) / 23.9 s (full prefix); native pod5 enc 20.69 s /
  dec 17.21 s; FASTQ baselines 0.02–9.9 s each; peak RSS 376.9 MB (FQZ4 dec),
  51.15 MB (native pod5 enc), 33.26 MB (native pod5 dec).
- Disk: workspace `du -sh ~/ontzip` = **3.4 GB** (cap 4.8 GB);
  `experiments/joint-archive/` ~100 KB; handoff 15.4 MB; large scratch `/tmp/r1`
  cleaned after the run (1.9 MB small JSONs/scripts remain).

## Lesson

- **UUID matching is not molecule matching.** Dorado read-splitting assigns new
  UUIDs to subreads, so parent-UUID basecalls are only the first subread. Check the
  length ratio (samples/base) and base-level alignment before building a joint
  model: here only 1 of 203 matched reads had a full-length ratio (12.285), which
  would have flagged the data problem immediately.
- **Weak slow-composition correlation is not exploitable.** Chunk-mean R² of
  0.05–0.15 across reads looks nonzero, but the empirical residual entropy gain is
  only 0.01–0.03 b/sample (0.15–0.49% of the archive), Gaussian variance-based
  estimates overstate it, and single-read held-out R² is negative (overfitting).
- **Quality conditioning on signal features is negligible** on this pair: 5,976 B
  total (0.00623 b/base); quality is dominated by `prevQ` (2.645 vs 4.281 b/base).
- **Root ONTR block reader overshoots `block_size` by up to one record** while the
  decoder allows only +4 MiB; ultra-long reads (up to 51.8 MB raw) break SCM1
  round-trip. The native pod5 codec avoids this and is verified at 514,970,977 B
  (6.298 b/s).
- **The 10% joint target is unreachable on this pair:** basecalls are 0.6% of the
  archive; even zero-cost basecalls leaves the signal needing 5.705 b/s (9.4% below
  native pod5 6.298 b/s), and the measured cross-layer gain is <0.5%.

## Appendix — exact commands

```sh
# S3 matching (scratch paths /tmp/r1 as used)
python /tmp/r1/find_bc.py NN                     # 96 barcode FASTQs, 99 UUIDs
python /tmp/r1/extract_unclass.py                # 1 GB unclassified, 104/109 UUIDs
# assembled corpora/wave2/plasmid_basecalls.fastq (203 records, 15,383,355 B)

# signal baselines
./build/ontzip enc --codec pod5 --threads 1 corpora/wave2/plasmid_556.pod5 /tmp/r1/plasmid_pod5.ontz
./build/ontzip dec --threads 1 /tmp/r1/plasmid_pod5.ontz - | sha256sum
# -> 342d303bcd05ecb794398d12e3645e1386cddf1a7d2a2610a72da28c542af533 (== input)

# SCM1 (nominal, decode fails)
mkfifo /tmp/r1/plasmid.ontr
./build/ontzip pod5-to-ontr corpora/wave2/plasmid_556.pod5 /tmp/r1/plasmid.ontr &
./build/ontzip enc --codec signal-scm --threads 1 /tmp/r1/plasmid.ontr /tmp/r1/full_scm.ontz
./build/ontzip enc --codec signal-scm --block-size 64M --threads 1 /tmp/r1/plasmid.ontr /tmp/r1/full_scm64.ontz
./build/ontzip dec --threads 1 /tmp/r1/full_scm.ontz - >/dev/null
# -> CodecError.Invalid { reason: raw length exceeds block size } (exit 1, 98,437,372 B emitted)

# FASTQ baselines
./experiments/fq-cm/fq_cm < corpora/wave2/plasmid_basecalls.fastq > /tmp/r1/fq/fqcm.bin
./experiments/fq-cm/fq_cm dec < /tmp/r1/fq/fqcm.bin | sha256sum
# -> bc95750529491dad0d55ff81e83704d37ae8a801695df429776702d26d69499b (== input)
./build/ontzip enc --codec fastq --block-size 16M --threads 1 corpora/wave2/plasmid_basecalls.fastq /tmp/r1/fq/fqz1.ontz
./build/ontzip dec --threads 1 /tmp/r1/fq/fqz1.ontz - | sha256sum
~/.local/ontzip-tools/bin/spring-arm64 -c -l -i corpora/wave2/plasmid_basecalls.fastq -o /tmp/r1/fq/spring_out -t 1 -w /tmp/r1/fq/springwork
~/.local/ontzip-tools/bin/spring-dec /tmp/r1/fq/spring_out - | sha256sum
zstd -19 -T1 -c corpora/wave2/plasmid_basecalls.fastq > /tmp/r1/fq/zstd19
gzip -9 -c corpora/wave2/plasmid_basecalls.fastq > /tmp/r1/fq/gzip9
~/.local/ontzip-tools/bin/colord-arm64 compress-ont -q org -p memory -t 1 corpora/wave2/plasmid_basecalls.fastq /tmp/r1/fq/colord_out
# -> segfault exit 139, 0-byte output

# joint probe + ledger
~/.local/ontzip-venv/bin/python experiments/joint-archive/tools/joint_probe.py \
  --pod5 corpora/wave2/plasmid_556.pod5 --fastq corpora/wave2/plasmid_basecalls.fastq \
  --out experiments/joint-archive/results/joint_probe_4k.json --max-bases 4000 \
  --single-read f1f6f1e4-24ca-4bfa-878c-d3cc42548f1e
~/.local/ontzip-venv/bin/python experiments/joint-archive/tools/joint_probe.py \
  --pod5 corpora/wave2/plasmid_556.pod5 --fastq corpora/wave2/plasmid_basecalls.fastq \
  --out experiments/joint-archive/results/joint_probe_full.json --full-prefix
~/.local/ontzip-venv/bin/python experiments/joint-archive/tools/joint_ledger.py \
  --probe-4k experiments/joint-archive/results/joint_probe_4k.json \
  --probe-full experiments/joint-archive/results/joint_probe_full.json \
  --out experiments/joint-archive/results/ledger.json
```
