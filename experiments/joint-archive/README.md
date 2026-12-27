# experiments/joint-archive — Track R1: joint run-level archive probe

Python probe (numpy 2.5.5, pod5, zstandard; no Blood code) measuring whether a joint
run-level archive (pod5 signal + matching basecalls + quality, signal conditioned on
bases, quality conditioned on signal features) beats the best separate codecs on
`corpora/wave2/plasmid_556.pod5` + matching S3 basecalls.

## Data matching (S3 `plasmid_2025.04`, hac, FBC24981)

- 208 pod5 read UUIDs extracted from `corpora/wave2/plasmid_556.pod5`.
- Streamed all 96 hac barcode FASTQs from S3 (`tools/find_bc.py`): 99 UUIDs found
  (`/tmp/r1/bc_NN.fastq` during the run).
- Streamed the 1 GB hac unclassified FASTQ (`tools/extract_unclass.py`): 104 of the
  remaining 109 UUIDs found; 5 UUIDs absent from hac basecalls.
- Assembled `corpora/wave2/plasmid_basecalls.fastq`: 203 records, 15,383,355 B,
  7,672,494 bases, SHA-256 `bc95750529491dad0d55ff81e83704d37ae8a801695df429776702d26d69499b`.
- Critical finding: the matched basecalls are far shorter than the pod5 reads
  (median ~14 kb vs ~250 kb expected at ~12.3 samples/base). The pod5 reads are
  ultra-long chimeric reads (avg 3.1M samples; 654,130,945 samples total). Dorado
  read-splitting gave subreads new UUIDs, so the parent-UUID record is only the first
  subread; sup basecalls are also truncated (28-49% of expected on 3 checked reads).
  Only 1 read (`f1f6f1e4-24ca-4bfa-878c-d3cc42548f1e`) has a full-length ratio (12.285).

## Scripts (`tools/`)

| Script | Purpose |
|---|---|
| `joint_probe.py` | Matched-pair probe: quality H(Q)/H(Q|prevQ)/MI(Q; base, runlen, signal chunk mean/std/noise q8) over all 7,672,494 bases; signal chunk-mean (12-sample) k-mer (K=6, offset=2) held-out-by-read R^2, Gaussian entropy reduction, empirical histogram entropy of y vs residual; single-read within-read R^2. |
| `joint_ledger.py` | Builds the joint-vs-separate ledger from the probe JSONs and the verified baseline byte counts. |
| `find_bc.py`, `extract_unclass.py`, `scan_unclass2.py`, `getrec.py` | S3 barcode/unclassified FASTQ streaming matchers used to assemble the matched basecalls (paths in the scripts are the `/tmp/r1` scratch paths used during the run). |

## Exact commands

```sh
# probe (first 4,000 bases per matched read; 202 reads used, 732,279 covered bases)
~/.local/ontzip-venv/bin/python experiments/joint-archive/tools/joint_probe.py \
  --pod5 corpora/wave2/plasmid_556.pod5 \
  --fastq corpora/wave2/plasmid_basecalls.fastq \
  --out experiments/joint-archive/results/joint_probe_4k.json \
  --max-bases 4000 --single-read f1f6f1e4-24ca-4bfa-878c-d3cc42548f1e

# probe (full basecall prefix; 203 reads, 7,672,487 covered bases, 92,069,844 samples)
~/.local/ontzip-venv/bin/python experiments/joint-archive/tools/joint_probe.py \
  --pod5 corpora/wave2/plasmid_556.pod5 \
  --fastq corpora/wave2/plasmid_basecalls.fastq \
  --out experiments/joint-archive/results/joint_probe_full.json --full-prefix

# ledger
~/.local/ontzip-venv/bin/python experiments/joint-archive/tools/joint_ledger.py \
  --probe-4k experiments/joint-archive/results/joint_probe_4k.json \
  --probe-full experiments/joint-archive/results/joint_probe_full.json \
  --out experiments/joint-archive/results/ledger.json
```

## Results (see `results/ledger.json`)

- Best separate codecs on the exact pair: native pod5 codec 514,970,977 B
  (6.298 b/s, SHA-256 `342d303b...` round-trip verified) + FQZ4 3,350,809 B
  (3.4938 b/base, SHA-256 `bc957505...` round-trip verified) = **518,321,786 B**.
  10% target = 466,489,607 B.
- Quality: H(Q)=4.2806, H(Q|prevQ)=2.6452 b/base; MI(Q; signal chunk mean q8)=0.0588,
  std=0.0094, noise=0.0050; H(Q|prevQ, cmean)=2.6390 -> gain 0.00623 b/base =
  5,976 B total. Negligible.
- Signal k-mer conditioning: held-out R^2 0.1471 (first 4k bases) / 0.0527 (full
  prefix); empirical residual entropy gain 0.0094 / 0.0309 b/sample -> 0.77 MB /
  2.52 MB extrapolated to all 654M samples (0.15% / 0.49% of the archive). Gaussian
  estimates are optimistic (0.115 / 0.039 b/sample); single-read held-out R^2 is
  negative (-0.0098).
- Joint projected size: 517.55 MB (4k empirical) to 515.79 MB (full-prefix empirical),
  i.e. 0.15-0.49% below separate best, versus 10% required. **Joint does not win on
  this pair.**

## Root ontzip bug found (report to maintainer)

`ontzip enc --codec signal-scm` on an ONTR file with ultra-long reads produces an
archive that `ontzip dec` rejects with `CodecError.Invalid { reason: raw length
exceeds block size }`. Cause: `src/io.blood` ONTR `BlockReader.next_block` accumulates
whole records until `cut >= block_size`, so a block can overshoot `block_size` by up
to one record (up to 51.8 MB for the plasmid's largest read); `src/container.blood`
`block_raw_len_ok` allows only `block_size + ONTR_EXTENSION_CAP` (4 MiB) when
`BLOCK_FLAG_RECORD_ALIGNED` is set. Nominal SCM1 sizes on the full plasmid
(512,189,761 B at 8M blocks; 514,868,147 B at 64M blocks) are therefore **not
round-trip verified**. The native pod5 codec (`--codec pod5`) is verified and is the
best verified signal codec on this corpus.
