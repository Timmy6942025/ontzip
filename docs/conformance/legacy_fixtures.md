# ONTZ legacy payload compatibility conformance

Generated: 2027-01-01T03:49:10Z  
Build: `build/ontzip` sha256 `86315f1268ad8a4c…` (11,549,683 B)  
Manifest: `tests/fixtures/legacy/manifest.json`  
Fixtures: 50 (16 legacy decode-only, 34 current) — 50 passed, 0 failed  

Every fixture is checked for container/raw SHA-256, byte-exact decode at 1T and 4T, `info` payload magic/version, `verify`, and registry compatibility status.

| Fixture | Codec | Magic | Ver | Legacy | 1T | 4T | Info | Verify | Registry | Status |
|---|---|---|---:|---|---|---|---|---|---|---|
| `fqz1` | fastq (2) | `FQZ1` | 1 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `fqz2` | fastq (2) | `FQZ2` | 1 | yes | PASS | PASS | PASS | PASS | PASS | PASS |
| `fqz3` | fastq (2) | `FQZ3` | 1 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `fqz4v1` | fastq (2) | `FQZ4` | 1 | yes | PASS | PASS | PASS | PASS | PASS | PASS |
| `fqz4v2` | fastq (2) | `FQZ4` | 2 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `fqz5` | fastq (2) | `FQZ5` | 1 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `fqz6` | fastq-nn (12) | `FQZ6` | 1 | yes | PASS | PASS | PASS | PASS | PASS | PASS |
| `fqz9` | fastq-nn (12) | `FQZ9` | 1 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `fqzr` | fastq (2) | `FQZR` | 1 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `vcf1` | vcf (6) | `VCF1` | 1 | yes | PASS | PASS | PASS | PASS | PASS | PASS |
| `vcf2` | vcf (6) | `VCF1` | 1 | yes | PASS | PASS | PASS | PASS | PASS | PASS |
| `vcfr` | vcf (6) | `VCFR` | 1 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `vcf3` | vcf (6) | `VCF3` | 1 | yes | PASS | PASS | PASS | PASS | PASS | PASS |
| `vcf4` | vcf (6) | `VCF4` | 1 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `bedz1` | bed (10) | `BEDZ` | 1 | yes | PASS | PASS | PASS | PASS | PASS | PASS |
| `bedz1_18` | bed (10) | `BEDZ` | 1 | yes | PASS | PASS | PASS | PASS | PASS | PASS |
| `bedz2` | bed (10) | `BEDZ` | 2 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `bam1` | bam (5) | `BAMZ` | 1 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `bamz2` | bam2 (7) | `BAMZ` | 2 | yes | PASS | PASS | PASS | PASS | PASS | PASS |
| `bamz3` | bam2 (7) | `BAMZ` | 3 | yes | PASS | PASS | PASS | PASS | PASS | PASS |
| `bamz2_ref` | bam2 (7) | `BAMZ` | 2 | yes | PASS | PASS | PASS | PASS | PASS | PASS |
| `bamz3_ref` | bam2 (7) | `BAMZ` | 3 | yes | PASS | PASS | PASS | PASS | PASS | PASS |
| `bamz4` | bam2 (7) | `BAMZ` | 4 | yes | PASS | PASS | PASS | PASS | PASS | PASS |
| `bamz5` | bam2 (7) | `BAMZ` | 5 | yes | PASS | PASS | PASS | PASS | PASS | PASS |
| `sedg` | signal (1) | `SEDG` | 1 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `sdw1` | signal (1) | `SDW1` | 1 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `sfsh` | signal (1) | `SFSH` | 1 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `sfsh_rice` | signal (1) | `SFSH` | 1 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `slvl` | signal (1) | `SLVL` | 1 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `sfst` | signal (1) | `SFST` | 1 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `scm1` | signal (1) | `SCM1` | 1 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `scm2` | signal (1) | `SCM2` | 1 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `scm3` | signal (1) | `SCM3` | 1 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `skal` | signal (1) | `SKAL` | 1 | yes | PASS | PASS | PASS | PASS | PASS | PASS |
| `pod5_scm2` | pod5 (4; container 1) | `P5MD` | 1 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `pod5_scm3` | pod5 (4; container 1) | `P5MD` | 1 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `pod5_fb` | pod5 (4; container 1) | `P5MD` | 1 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `sf2` | signal-sf (13) | `SF01` | 1 | yes | PASS | PASS | PASS | PASS | PASS | PASS |
| `sf2_pod5` | signal-sf (13) | `P5MD` | 2 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `sf2_pod5_v1` | signal-sf (13) | `P5MD` | 1 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `sf2_pod5_fb` | signal-sf (13) | `P5MD` | 2 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `cram3` | cram (11) | `CRAM` | 3 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `fast5` | fast5 (8) | `F5Z2` | 2 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `slow5` | slow5 (9) | `B5Z2` | 2 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `fast5_sf` | fast5 (8) | `F5Z3` | 3 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `slow5_sf` | slow5 (9) | `B5Z3` | 3 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `sf3` | signal-sf (13) | `SF01` | 2 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `sf3_pod5` | signal-sf (13) | `P5MD` | 2 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `sf3_pod5_fb` | signal-sf (13) | `P5MD` | 2 | no | PASS | PASS | PASS | PASS | PASS | PASS |
| `fqz9_v2` | fastq-nn (12) | `FQZ9` | 2 | no | PASS | PASS | PASS | PASS | PASS | PASS |

_No failures._

