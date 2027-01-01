# Specialized domain competitor baselines — Wave 9C refresh (2026-12-31)

> **Wave 14B note (BAMZ v6 6 MiB default).** BAMZ v6 (`bam2`) now defaults to 6 MiB blocks on build `f770d6fe…`; the BAMZ v6 sizes quoted in this Wave 9C snapshot (91,470,017 / 41,563,780 / 30,126,526 B) are the historical 32 MiB effective default and are reproduced with `--block-size 32M`. Wave 14B default sizes are 91,593,234 / 41,653,647 / 30,208,111 B (no-ref 100,962,058 / 46,273,359 / 32,795,805 B); decoded SHA-256 values unchanged.

> **Current snapshot (Wave 9C, 2026-12-31, Blood v0.0.28).** Same-file lossless competitor
> measurements were taken in Wave 9C on the Wave 8 H2f build `build/ontzip` **11,416,851 B**
> sha256 `fd59bc10c94a525dec5eeaaa291aaa54a49bce8cc8bf351cdabd0930ead345fc` (base main
> `00d814e`, H2f verification on `caa61a3` + H2f fix `f201204`); codec bytes are unchanged on
> the final v1.0.0 build `build/ontzip` **11,466,707 B** sha256
> `79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd` (`build/ontzip-linux`
> 11,817,248 B sha256 `4d8476169bf0a17b7b11dfb24a36a3a256cd5718616d29b6e386a053ce890c52`,
> Wave 9 H2g final verification on `c420996`). Supersedes the 2026-12-26 snapshot below for
> competitor numbers; ONTZ reference sizes are from the H2g conformance matrix fresh on
> `79bc926c…` (2026-12-31T19:38:30Z–20:58:12Z, 5 queues, merged 21:01:41Z: 68 experiments /
> 129 entries / 25 corpora, 0 failures, 31 skipped; all 128 H2f entries byte-identical) plus
> fresh Wave 9C harness runs whose sizes matched conformance byte-for-byte; see
> `docs/conformance/README.md`, `docs/conformance/results.json`, and `docs/REDTEAM_WAVE4.md`
> §13.11. Codec code did not change in Wave 9C; this is a docs + benchmark refresh.
>
> **Final v1.0.1 candidate (Wave 10 H2h, 2027-01-01, on `5b95cba`, Blood v0.0.28):**
> `build/ontzip` **11,533,043 B** sha256 `bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432`,
> `build/ontzip-linux` **11,903,328 B** sha256
> `2cfa8746e8858281612ab9f2d1721d51bcc296fa72a61220b77bbe35fdc1e9ef`. No codec or container
> format changed in Wave 10; the H2h conformance matrix fresh on `bf2b6537…` (68 experiments /
> 129 entries / 25 corpora, 0 failures, 0 probe failures, 31 skipped, 1,909/1,909 edge-case
> checks, 66/66 extra checks) has all 129 H2g entries byte-identical, so the competitor and
> ONTZ reference sizes below are unchanged. Red-team suites fresh on `bf2b6537…`: 0 serious
> findings (§13.12). H2h timings were measured under heavy concurrent load and are not
> comparable to the quieter Wave 9C/10D measurements retained here.
>
> **Wave 11+12 H2i final verification (2027-01-01, on `main` `6d85ab1`, Blood v0.0.28):**
> `build/ontzip` **11,666,019 B** sha256
> `999bfd1d979a0651f6bf888e37d2f673a73e0450730b903bc941caa7f763d0e5`, `build/ontzip-linux`
> **12,048,096 B** sha256
> `cc915742d3e0d3a6e0e13b4957e85b49ec330c22afc384a07324a92361c4201e` (GitHub Actions run
> 53097702144). Competitor measurements below are unchanged (same-file baselines measured in
> Wave 9C; no competitor-affecting format changed). ONTZ container sizes on the final tree:
> VCF4 GIAB **20,599,877 B** (was 20,601,834 B), SUP **19,668,485 B** (was 20,639,970 B),
> Tier1 **9,795,367 B** (was 10,469,194 B) from Wave 12B side-stream compression; combined
> 16-member ONTC archive **1,583,848,593 B** sha256
> `90715720e24c6bc036662fd60197c5bf6e7963d46b719add320da00a62ef4444` (153 raw, 31 zstd, 0
> LZMA, 28 DNA-CM); all other ONTZ reference sizes are unchanged. The H2i conformance matrix
> and red-team suites were run fresh on `999bfd1d…` (see `docs/conformance/README.md` and
> `docs/REDTEAM_WAVE4.md` §13.14). H2i timings were measured under concurrent verification
> load and are not comparable to the quieter Wave 9C/10D measurements retained here.
>
> Historical 2026-12-26 snapshot (retained for provenance, with its tables updated where
> Wave 9C changed a value) follows below the Wave 9C section.

## Wave 9C — same-file competitor measurements on build `fd59bc10…` (2026-12-31)

**Host:** macOS arm64, Apple M4 Pro (12 cores: 8 performance + 4 efficiency), 24 GiB RAM,
shared with other crew work. **Build:** `build/ontzip` 11,416,851 B sha256
`fd59bc10c94a525dec5eeaaa291aaa54a49bce8cc8bf351cdabd0930ead345fc`; `build/ontzip-linux`
11,782,048 B sha256 `095e280108643e3a70650e719a918e4dc78c049b384b5bcc96b9d1894457dc1e`
(Blood v0.0.28, base `00d814e`). Wave 9C measurements were taken on this Wave 8 H2f build;
the final v1.0.0 build is `build/ontzip` 11,466,707 B sha256 `79bc926c…` / `build/ontzip-linux`
11,817,248 B sha256 `4d847616…` (Wave 9 H2g on `c420996`), with identical codec bytes on all
128 H2f conformance entries. H2g reference: full conformance matrix and red-team suites fresh
on `79bc926c…` (68 experiments / 129 entries / 25 corpora, 0 failures, 31 skipped, 1,909/1,909
edge-case checks, 66/66 extra checks; 0 serious findings; every entry
`build_sha256=79bc926c…`), see `docs/conformance/README.md` and `docs/REDTEAM_WAVE4.md`
§13.11; the H2f matrix on `fd59bc10…` had 67 experiments / 128 entries, 0 failures, 14 skipped
(§13.10).

**Methodology.**

- Exact corpus files under `corpora/` (gitignored; sizes/SHAs in `docs/DATASETS.md`).
  Raw int16 samples for ONTR/POD5 were extracted in memory and streamed to each encoder
  (no decompressed multi-hundred-MB file was written to disk); FASTQ/BAM/VCF/BED raw
  streams were piped (`gzip -dc` / `bgzip -dc` / `cat`); container corpora (FAST5, BLOW5,
  SLOW5, BAM, CRAM, POD5) were read as files by container tools.
- **Round-trip:** every passing row decoded and matched the expected payload SHA-256 and
  byte-exact length (`PASS (sha256)`); documented failures (SPRING on zymo; FQZcomp v4.6 on
  gm, 16S and plasmid_basecalls; CoLoRd crash on plasmid_basecalls) are listed below.
- **RSS:** per-child `wait4` `ru_maxrss` (macOS bytes → MiB), encoder / decoder where
  available. For ONTR and POD5 raw-signal rows the raw bytes were fed from the parent
  process's memory so the RSS is the compressor's own (no Python feeder inflation). VBZ is
  in-process Python (`pod5` 0.3.49), so its RSS includes Python + numpy + mmap.
- **Speed:** wall seconds and MB/s on the row's stated input basis, plus CPU seconds
  (`user+sys`; multi-thread tools accumulate CPU across threads). The host was shared:
  fast suites ran at load ~3–5, the heavy single-threaded zstd -19/-22/xz/bzip2 jobs ran
  in 4–8 concurrent shards (load ~10–30, recorded per job), and the parent-fed raw-signal
  jobs ran concurrently with heavy jobs. **Byte counts are deterministic and exact; wall
  times are indicative under the recorded load, CPU seconds are the like-for-like figure
  (they also vary when macOS schedules a process on an E-core).** Where a row's wall time
  was measured under heavy contention, the notes say so; sizes never depend on load.
- **ONTZ rows:** fresh Wave 9C harness runs (`enc`/`dec` CLI, both timed) where measured,
  otherwise H2f conformance rows on `fd59bc10…` or H2g rows on `79bc926c…` (5-queue load;
  MB/s and RSS pessimistic; marked `conf`). Every re-measured ONTZ size matched conformance
  exactly.
- **Tool versions:** FLAC 1.5.0; zstd 1.6.0 CLI; xz 5.8.5; bzip2 1.0.8; Apple gzip 487.40.2;
  pigz 2.8 (source build); BGZF/tabix/samtools 1.25 (htslib); SPRING arm64 source build
  (sha256 `cf01e2cb…`); CoLoRd 1.2.1 arm64 source build (sha256 `fc67c390…`); FQZcomp v4.6
  source build (`fqzcomp-qmax128`, QMAX patched 64→128 for ONT quality 34..123, `-msse2`
  removed); slow5tools 1.5.0; pod5-python 0.3.49 (VBZ); 7zz 26.02 (installed, not used).
  Genozip was **not installed** (commercial, not open source; no brew formula; see
  "Not installed / failures").

### Signal — `corpora/signal_subset.ontr` (raw int16 138,195,036 B, 69,097,518 samples, sha256 `af9c2435…`; ONTR file 138,208,120 B)

Table columns: Bytes, Ratio and bits/sample vs raw int16 (138,195,036 B); MB/s = input MB/s
(138.2 MB basis); Enc/Dec CPU s = user+sys; RSS = enc/dec MiB. ONTZ rows from fresh runs
(4T unless noted) with conformance `conf` rows where not re-run; ONTZ MB/s on the 138.2 MB
input basis.

| Codec / tool | Th | Bytes | Ratio | bits/sample | Enc MB/s | Enc CPU s | Dec MB/s | Dec CPU s | RSS enc/dec MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| POD5 VBZ (`pod5.vbz_compress_signal`, in-process Python) | 1 | 59,830,803 | 2.31x | 6.9271 | 891.1 | 0.15 | 664.9 | 0.21 | 385.4 / 385.4 | PASS (sha256) |
| **FLAC 1.5.0 `-8`** | 1 | 59,259,707 | 2.33x | 6.8610 | 79.6 | 1.51 | 405.9 | 0.30 | 2.5 / 2.3 | PASS (sha256) |
| bzip2 1.0.8 `-9` | 1 | 62,796,885 | 2.20x | 7.2705 | 20.9 | 6.55 | 36.6 | 3.74 | 7.4 / 4.6 | PASS (sha256) |
| zstd 1.6.0 `-19 -T1` | 1 | 72,118,275 | 1.92x | 8.3497 | 1.4 | 100.73 | 427.3 | 0.34 | 244.4 / 13.1 | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` | 1 | 71,042,005 | 1.95x | 8.2251 | 0.6 | 176.20 | 494.1 | 0.28 | 810.4 / 133.0 | PASS (sha256) |
| xz 5.8.5 `-9e -T1` | 1 | 65,690,368 | 2.10x | 7.6055 | 1.1 | 123.23 | 19.3 | 3.23 | 672.7 / 65.2 | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` | 1 | 84,730,503 | 1.63x | 9.8100 | 23.5 | 5.67 | 692.0 | 0.20 | 7.7 / 5.9 | PASS (sha256) |
| gzip 487.40.2 `-9` | 1 | 85,876,641 | 1.61x | 9.9427 | 23.0 | 5.70 | 526.5 | 0.25 | 2.1 / 2.1 | PASS (sha256) |
| pigz 2.8 `-9 -p 8` | 8 | 85,940,765 | 1.61x | 9.9501 | 115.4 | 6.10 | 428.6 | 0.39 | 8.3 / 2.1 | PASS (sha256) |
| ONTZ SF v3 ss_128 (`--codec signal-sf --model …ss_128.sfm --sf-lr 0.003`) | 4 | 55,669,815 | 2.48x | 6.4454 | 11.5 | 42.08 | 12.4 | 41.12 | 348.4 / 206.9 | PASS (sha256) |
| ONTZ SCM3 64M (`--codec signal-scm2`) | 4 | 56,092,001 | 2.46x | 6.4942 | 22.3 | 6.18 | 338.7 | 0.40 | 136.6 / 199.0 | PASS (sha256) |
| ONTZ FST2 8M (`--codec signal-fst2 --block-size 8M`) | 4 | 56,578,012 | 2.44x | 6.5505 | 221.6 | 1.23 | 647.9 | 0.55 | 54.6 / 57.9 | PASS (sha256) |
| ONTZ FST2 8M 1T | 1 | 56,578,012 | 2.44x | 6.5505 | 120.0 | 1.15 | 244.3 | 0.56 | 32.6 / 33.0 | PASS (sha256) |
| ONTZ SEDG 8M (`--codec signal`/`signal-scm` default) conf | 4 | 56,273,581 | 2.46x | 6.5153 | 69.0 | — | 73.2 | — | 37.0 / 35.1 | PASS (sha256) |
| ONTZ auto 8M (SDW1 dwell) | 4 | 56,818,260 | 2.43x | 6.5783 | 363.4 | 0.73 | 1274.9 | 0.27 | 54.4 / 57.6 | PASS (sha256) |
| ONTZ SFSH 8M (`--codec signal-speed`) | 4 | 57,364,988 | 2.41x | 6.6416 | 544.1 | 0.63 | 1520.3 | 0.23 | 62.0 / 57.5 | PASS (sha256) |
| ONTZ SFST 8M (`--codec signal-rice`) conf | 4 | 58,399,679 | 2.37x | 6.7614 | 64.4 | — | 139.7 | — | 25.3 / 28.9 | PASS (sha256) |

- **FLAC -8 59,259,707 B is the strongest generic competitor**; bzip2 -9 (62,796,885 B) is next, then xz -9e (65,690,368 B), zstd -22 (71,042,005 B), zstd -19 (72,118,275 B); VBZ is 59,830,803 B. ONTZ is smaller than every competitor on the exact same signal: SF v3 ss_128 55,669,815 B (-6.06% vs FLAC, -6.95% vs VBZ), SCM3 64M 56,092,001 B (-5.35% vs FLAC, -6.25% vs VBZ), FST2 8M 56,578,012 B (-4.53% vs FLAC, -5.44% vs VBZ), auto/SDW1 56,818,260 B (-4.12% vs FLAC), SFSH 57,364,988 B (-3.20% vs FLAC).
- **Speed, honestly:** FLAC -8 encodes 138 MB in 1.74 s wall / 1.51 s CPU (79.6 MB/s wall) and decodes in 0.34 s (406 MB/s) at 2.5 MiB RSS — faster encode and far less memory than every high-compression ONTZ mode (SCM3 64M fresh: 6.19 s enc / 0.41 s dec, 137/199 MiB; SF v3: 11.98 s enc / 11.15 s dec, 348/207 MiB). ONTZ FST2 8M 4T encodes in 0.62 s (222 MB/s) and decodes in 0.21 s (648 MB/s) at 55/58 MiB, beating FLAC -8 on both speed and size; SFSH 8M 4T is 0.25 s enc / 0.09 s dec (544 / 1,520 MB/s) and still 3.2% smaller than FLAC. VBZ is the fastest encoder (0.16 s, 891 MB/s) but 385 MiB RSS and 0.21 s decode. bzip2 -9 is 6.6 s enc / 3.8 s dec, 7 MiB RSS.
- **bzip2 -9 is 6.0% larger than FLAC -8** on raw int16; zstd -22 is 19.9% larger than FLAC -8, xz -9e 10.9% larger, bgzip -l 9 43.0% larger and gzip -9 44.9% larger.
- Timings: FLAC/gzip/pigz/bgzip/bzip2/zstd -19/-22/xz rows are parent-fed child-only runs under load ~5.7–12.3 at start (xz -9e at load 32.7; see the raw results for per-job load); sizes match the 2026-12-26 and Wave 4 measurements exactly where those tools were run before.
- Commands: `flac -8 --force-raw-format --endian=little --sign=signed --channels=1 --bps=16 --sample-rate=5000 -c -` / `flac -d --force-raw-format --endian=little --sign=signed -c`; `zstd -19 -T1 -c` / `zstd --ultra -22 -T1 -c` / `zstd -d -c`; `xz -9e -T1 -c` / `xz -d -c`; `bzip2 -9 -c` / `bzip2 -d -c`; `bgzip -l 9 -c` / `bgzip -d -c`; `gzip -9 -c` / `gzip -d -c`; `pigz -9 -p 8 -c` / `pigz -d -c`; VBZ `pod5.vbz_compress_signal` per read; ONTZ `./build/ontzip enc --codec signal-fst2 --block-size 8M --threads 4 corpora/signal_subset.ontr out` / `dec --threads 4 out -` (other ONTZ modes: `--codec signal-scm2`, `--codec auto --block-size 8M`, `--codec signal-speed --block-size 8M`, `--codec signal-sf --model src/signal/sf/models/model_ss_128.sfm --sf-lr 0.003`).

### POD5 — `corpora/wave2/plasmid_556.pod5` (208 reads, 654,130,945 samples, raw int16 1,308,261,890 B sha256 `96a8c579…`; POD5 file 556,222,416 B sha256 `342d303b…`)

Competitors encode the raw int16 sample stream (1,308.3 MB); ONTZ encodes the whole POD5 file (556.2 MB) and decodes it byte-exactly, so its output also carries the container metadata. Table: Bytes, Ratio and bits/sample vs the 1,308,261,890 raw sample bytes (and 654,130,945 samples); **Enc/Dec MB/s: raw-stream competitor rows are on the 1,308.3 MB raw-sample basis; ONTZ rows are on the 556.2 MB POD5-file basis** (multiply ONTZ MB/s by 2.352 for raw-sample-equivalent MB/s). RSS = enc/dec MiB.

| Codec / tool | Th | Bytes | Ratio vs raw samples | bits/sample | Enc MB/s (basis) | Enc CPU s | Dec MB/s (basis) | Dec CPU s | RSS enc/dec MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| POD5 VBZ (`pod5.vbz_compress_signal`, in-process Python) | 1 | 553,997,927 | 2.36x | 6.7754 | 584.3 | 2.23 | 498.8 | 2.61 | 2805.8 / 2805.8 | PASS (sha256) |
| FLAC 1.5.0 `-8` | 1 | 553,602,435 | 2.36x | 6.7705 | 118.2 | 10.91 | 512.3 | 2.55 | 2.5 / 2.2 | PASS (sha256) |
| **bzip2 1.0.8 `-9`** (smallest raw-stream competitor) | 1 | 552,311,787 | 2.37x | 6.7548 | 12.9 | 66.83 | 34.2 | 32.31 | 7.4 / 4.5 | PASS (sha256) |
| xz 5.8.5 `-9e -T1` | 1 | 570,384,252 | 2.29x | 6.9758 | 1.1 | 1115.12 | 55.3 | 23.45 | 667.8 / 65.9 | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` | 1 | 608,477,607 | 2.15x | 7.4417 | 0.9 | 1414.93 | 762.4 | 1.91 | 1261.3 / 133.4 | PASS (sha256) |
| zstd 1.6.0 `-19 -T1` | 1 | 614,229,753 | 2.13x | 7.5120 | 1.1 | 829.82 | 264.2 | 2.72 | 243.0 / 13.2 | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` | 1 | 698,875,126 | 1.87x | 8.5472 | 18.5 | 63.03 | 866.3 | 1.50 | 7.8 / 5.9 | PASS (sha256) |
| gzip 487.40.2 `-9` | 1 | 712,240,864 | 1.84x | 8.7107 | 15.1 | 85.63 | 401.6 | 2.19 | 2.1 / 2.1 | PASS (sha256) |
| pigz 2.8 `-9 -p 8` | 8 | 712,484,688 | 1.84x | 8.7137 | 47.2 | 105.28 | 303.2 | 3.37 | 8.1 / 2.1 | PASS (sha256) |
| ONTZ SF v3 plasmid_v3 8T (conf, POD5-file basis) | 8 | 498,773,529 | 2.62x | 6.1000 | 0.7 | — | 0.8 | — | 1111.5 / 1095.7 | PASS (sha256) |
| ONTZ SF fast64 4T (conf, POD5-file basis) | 4 | 502,486,508 | 2.60x | 6.1454 | 4.7 | — | 5.5 | — | 1050.4 / 1146.7 | PASS (sha256) |
| ONTZ SCM3 8M 4T (`--codec pod5`, POD5-file basis) | 4 | 511,722,541 | 2.56x | 6.2583 | 28.8 | 41.86 | 193.8 | 5.41 | 876.6 / 313.2 | PASS (sha256) |
| ONTZ FST2 8M 4T (`--codec pod5 --signal-mode fst2 --block-size 8M`, POD5-file basis) | 4 | 516,167,464 | 2.53x | 6.3127 | 83.4 | 12.60 | 253.2 | 3.84 | 909.0 / 285.0 | PASS (sha256) |
| ONTZ SFSH 8M 4T (`--codec pod5 --signal-mode speed`, POD5-file basis) | 4 | 529,901,363 | 2.47x | 6.4807 | 102.8 | 9.14 | 309.5 | 2.87 | 906.4 / 295.7 | PASS (sha256) |
| ONTZ auto 4T (conf, POD5-file basis) | 4 | 525,714,496 | 2.49x | 6.4295 | 46.9 | — | 141.1 | — | 1609.7 / 273.7 | PASS (sha256) |

- **bzip2 -9 (552,311,787 B) is the strongest raw-stream competitor on this file**, 0.23% smaller than FLAC -8 (553,602,435 B) and 0.30% smaller than VBZ (553,997,927 B); xz -9e is 570,384,252 B, zstd -22 608,477,607 B. ONTZ stores the full POD5 file and still beats every competitor: SF v3 plasmid_v3 498,773,529 B (-9.69% vs bzip2), SF fast64 502,486,508 B (-9.02%), SCM3 8M 511,722,541 B (-7.35%), FST2 8M 516,167,464 B (-6.54%), SFSH 8M 529,901,363 B (-4.06%).
- **Speed:** bzip2 -9 encodes in 101.1 s (12.9 MB/s raw) and decodes in 38.3 s at 7 MiB RSS; FLAC -8 encodes in 11.07 s (118 MB/s raw) and decodes in 2.55 s (512 MB/s) at 2.5 MiB RSS; VBZ encodes in 2.24 s (584 MB/s raw) and decodes in 2.62 s (499 MB/s) but needs 2.74 GiB RSS; xz -9e takes 1,211 s and zstd -22 1,517 s to encode (heavy shards, load 5.7–21). ONTZ FST2 8M 4T encodes the 556 MB POD5 file in 6.67 s (83.4 MB/s file basis) and decodes in 2.20 s (253.2 MB/s file) at 909/285 MiB — ~15× faster than bzip2 to encode and 6.5% smaller; SCM3 8M 4T is 19.3 s enc / 2.87 s dec, 877/313 MiB; SFSH 8M 4T 5.41 s / 1.80 s, 906/296 MiB. On a raw-sample-equivalent basis (×2.352) ONTZ encode times are 12.7 s (SFSH), 15.7 s (FST2) and 45.4 s (SCM3) vs FLAC -8 11.1 s, and ONTZ decode times are 4.2 / 5.2 / 6.8 s vs FLAC 2.55 s: FLAC -8 is 1.15–4.1× faster to encode and 1.7–2.6× faster to decode than ONTZ in raw-sample-equivalent wall time, while every ONTZ mode is smaller on the full POD5 file (-4.1% to -9.7% vs bzip2; FLAC uses 2.5 MiB RSS vs 877–909 MiB enc for ONTZ).
- Timings for plasmid raw-stream rows are parent-fed child-only runs measured concurrently with heavy jobs (load ~5.7–21 at start); bzip2/gzip/pigz/bgzip were also run earlier in the light pipeline with matching sizes. ONTZ fresh rows ran at load 2.9–5.0; conformance rows at 5-queue load.
- Commands: raw int16 extracted in memory from `corpora/wave2/plasmid_556.pod5`; FLAC/zstd/xz/bzip2/bgzip/gzip/pigz commands as in the signal section; VBZ `pod5.vbz_compress_signal` per read; ONTZ `./build/ontzip enc --codec pod5 --threads 4 corpora/wave2/plasmid_556.pod5 out` (SCM3 8M default), `--codec pod5 --signal-mode fst2 --block-size 8M`, `--codec pod5 --signal-mode speed`, `--codec signal-sf --model src/signal/sf/models/model_fast64.sfm --threads 4` / `model_plasmid_v3.sfm --sf-ad-lr-w 0.000001 --sf-ad-group-mode 1 --threads 8` / `model_chrom_128.sfm --sf-lr 0.003`; `dec --threads 4 out -`.

### POD5 — `corpora/chrom_acc_576.pod5` (966 reads, 282,753,070 samples, raw int16 565,506,140 B sha256 `ddc86c29…`; POD5 file 245,311,232 B sha256 `98e2130d…`)

Same basis convention: ratio and bits/sample vs 565,506,140 raw sample bytes (282,753,070 samples); raw-stream competitor MB/s on the 565.5 MB raw-sample basis; ONTZ MB/s on the 245.3 MB POD5-file basis (×2.305 for raw-sample-equivalent).

| Codec / tool | Th | Bytes | Ratio vs raw samples | bits/sample | Enc MB/s (basis) | Enc CPU s | Dec MB/s (basis) | Dec CPU s | RSS enc/dec MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| POD5 VBZ (`pod5.vbz_compress_signal`, in-process Python) | 1 | 244,780,185 | 2.31x | 6.9256 | 553.2 | 1.01 | 474.6 | 1.19 | 994.5 / 994.5 | PASS (sha256) |
| **FLAC 1.5.0 `-8`** (smallest raw-stream competitor) | 1 | 242,558,776 | 2.33x | 6.8628 | 106.1 | 5.11 | 542.0 | 1.00 | 2.5 / 2.3 | PASS (sha256) |
| bzip2 1.0.8 `-9` | 1 | 256,618,289 | 2.20x | 7.2606 | 19.8 | 27.76 | 37.7 | 14.87 | 7.4 / 4.5 | PASS (sha256) |
| xz 5.8.5 `-9e -T1` | 1 | 268,095,156 | 2.11x | 7.5853 | 0.8 | 582.25 | 46.1 | 12.04 | 674.2 / 65.2 | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` | 1 | 288,690,528 | 1.96x | 8.1680 | 0.7 | 765.84 | 554.6 | 1.10 | 1152.4 / 133.1 | PASS (sha256) |
| zstd 1.6.0 `-19 -T1` | 1 | 295,059,107 | 1.92x | 8.3482 | 1.4 | 385.20 | 516.5 | 1.16 | 245.2 / 13.2 | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` | 1 | 347,327,439 | 1.63x | 9.8270 | 27.7 | 20.32 | 732.5 | 0.77 | 7.8 / 5.9 | PASS (sha256) |
| gzip 487.40.2 `-9` | 1 | 351,861,294 | 1.61x | 9.9553 | 24.9 | 21.92 | 544.1 | 1.01 | 2.1 / 2.1 | PASS (sha256) |
| pigz 2.8 `-9 -p 8` | 8 | 352,136,934 | 1.61x | 9.9631 | 115.3 | 23.68 | 423.6 | 1.56 | 8.3 / 2.1 | PASS (sha256) |
| ONTZ SF v3 chrom_128 4T (conf, POD5-file basis) | 4 | 226,750,552 | 2.49x | 6.4155 | 2.1 | — | 1.5 | — | 419.2 / 538.7 | PASS (sha256) |
| ONTZ SCM3 8M 4T (`--codec pod5`, POD5-file basis) | 4 | 230,175,242 | 2.46x | 6.5124 | 30.5 | 26.45 | 256.1 | 2.00 | 359.4 / 71.7 | PASS (sha256) |
| ONTZ FST2 8M 4T (`--codec pod5 --signal-mode fst2 --block-size 8M`, POD5-file basis) | 4 | 231,325,124 | 2.44x | 6.5449 | 103.7 | 5.72 | 218.1 | 2.47 | 320.5 / 46.4 | PASS (sha256) |
| ONTZ SFSH 8M 4T (`--codec pod5 --signal-mode speed`, POD5-file basis) | 4 | 234,621,882 | 2.41x | 6.6382 | 133.7 | 3.67 | 383.4 | 1.20 | 319.1 / 45.9 | PASS (sha256) |
| ONTZ auto 4T (conf, POD5-file basis) | 4 | 232,393,550 | 2.43x | 6.5752 | 55.5 | — | 119.9 | — | 573.7 / 47.5 | PASS (sha256) |

- **FLAC -8 (242,558,776 B) is the strongest raw-stream competitor** (0.91% smaller than VBZ 244,780,185 B; bzip2 -9 256,618,289 B is 5.8% larger than FLAC). ONTZ beats it on the full POD5 file: SF chrom_128 226,750,552 B (-6.52% vs FLAC), SCM3 8M 230,175,242 B (-5.11%), FST2 8M 231,325,124 B (-4.63%), SFSH 8M 234,621,882 B (-3.27%).
- **Speed:** FLAC -8 encodes 565.5 MB raw in 5.33 s (106 MB/s) and decodes in 1.04 s (542 MB/s) at 2.5 MiB RSS; VBZ 1.02 s enc / 1.19 s dec at 995 MiB RSS. ONTZ FST2 8M 4T: 2.36 s enc (103.7 MB/s file basis = 239 MB/s raw-equivalent) / 1.12 s dec (218.1 MB/s file = 503 MB/s raw-equivalent), 321/46 MiB; SCM3 8M 4T 8.05 s / 0.96 s (30.5 MB/s file enc = 70 raw-eq; 256.1 file dec = 590 raw-eq), 359/72 MiB; SFSH 8M 4T 1.83 s / 0.64 s (133.7 MB/s file enc = 308 raw-eq; 383.4 file dec = 884 raw-eq), 319/46 MiB. FLAC -8 decode (542 MB/s raw) is comparable to FST2/SCM3 raw-equivalent (503/590 MB/s) and slower than SFSH (884 MB/s raw-eq); FLAC encode (106 MB/s raw) is slower than FST2 (239 raw-eq) and SFSH (308 raw-eq) but faster than SCM3 (70 raw-eq).
- Commands as for plasmid with `corpora/chrom_acc_576.pod5` and models `src/signal/sf/models/model_chrom_128.sfm --sf-lr 0.003`; `--codec pod5 --threads 4` (SCM3 8M), `--codec pod5 --signal-mode fst2 --block-size 8M`, `--codec pod5 --signal-mode speed`.

### POD5 — `corpora/wave4/corpus/hg002_paw71238_10.pod5` (2,027 reads, 553,650,293 samples, raw int16 1,107,300,586 B; POD5 file 479,362,680 B sha256 `cf1ea546…`)

| Codec / tool | Th | Bytes | Ratio vs raw samples | bits/sample | Enc MB/s | Enc CPU s | Dec MB/s | Dec CPU s | RSS MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| POD5 VBZ (`pod5.vbz_compress_signal`) | 1 | 478,084,019 | 2.32x | 6.9081 | 545.9 | 2.02 | 473.1 | 2.33 | 1766.4 / 1766.4 | PASS (sha256) |
| FLAC 1.5.0 `-8` (Wave 4 measurement, same file) | 1 | 474,217,583 | 2.34x | 6.8522 | — | — | — | — | — | PASS (sha256) |
| ONTZ `--codec pod5` (Wave 4 measurement; **verbatim fallback**, not SCM3 compression) | 4 | 480,002,959 | 2.31x | 6.9358 | — | — | — | — | — | PASS (sha256) |

- Fresh VBZ: 478,084,019 B (0.8634 B/sample, 6.9081 bits/sample), enc 2.03 s / dec 2.34 s, peak RSS 1,852,243,968 B (1.73 GiB), round-trip SHA-256 `17b0221d…` PASS. FLAC -8 (474,217,583 B) is 1.21% smaller than ONTZ and 0.81% smaller than VBZ; **ONTZ loses to FLAC -8 on this file** because the current POD5 codec stores VBZ blobs verbatim when the writer is not byte-identical to pod5 0.3.48 (see `docs/benchmarks/wave4_competitors.md`). Not re-measured for ONTZ/FLAC in Wave 9C; VBZ is fresh.

### FASTQ — `corpora/gm24631_271.fastq.gz` (3,886 reads, 123,012,560 bases, raw FASTQ 246,637,171 B sha256 `417e1b94…`; gz file 111,565,984 B)

Ratio and bits/base vs raw FASTQ bytes (246,637,171 B, 123,012,560 bases); MB/s on raw FASTQ bytes; RSS enc/dec MiB. SPRING and CoLoRd read the `.fastq.gz` file directly (their enc/dec times include gzip inflation); FQZcomp/gzip/pigz/bgzip/bzip2/zstd/xz read raw FASTQ via `gzip -dc`.

| Codec / tool | Th | Bytes | Ratio | bits/base | Enc MB/s | Enc CPU s | Dec MB/s | Dec CPU s | RSS enc/dec MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **SPRING arm64 `-c -l -g` 1T** (smallest passing competitor) | 1 | 85,078,528 | 2.90x | 5.5330 | 15.0 | 16.40 | 11.5 | 21.50 | 672.8 / 667.3 | PASS (sha256) |
| CoLoRd 1.2.1 `-q org -p memory -t 4` | 4 | 90,024,164 | 2.74x | 5.8546 | 6.6 | 114.62 | 41.8 | 9.84 | 830.4 / 413.8 | PASS (sha256) |
| FQZcomp v4.6 `-s5 -q3` (QMAX=128 patch) | default | 84,842,587 | 2.91x | 5.5177 | 85.8 | 4.89 | 1179.5 | 0.21 | 633.8 / 626.9 | **FAIL** |
| bzip2 1.0.8 `-9` | 1 | 97,740,233 | 2.52x | 6.3564 | 21.3 | 11.94 | 40.8 | 6.04 | 7.4 / 4.5 | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` | 1 | 101,482,702 | 2.43x | 6.5998 | 12.0 | 20.95 | 792.0 | 0.31 | 8.4 / 5.9 | PASS (sha256) |
| pigz 2.8 `-9 -p 8` | 8 | 111,152,863 | 2.22x | 7.2287 | 38.8 | 51.26 | 637.3 | 0.47 | 8.0 / 2.1 | PASS (sha256) |
| gzip 487.40.2 `-9` | 1 | 111,431,629 | 2.21x | 7.2468 | 5.2 | 48.15 | 681.3 | 0.36 | 2.1 / 2.1 | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` | 1 | 96,890,094 | 2.55x | 6.3012 | 0.6 | 323.52 | 599.4 | 0.44 | 985.9 / 133.0 | PASS (sha256) |
| zstd 1.6.0 `-19 -T1` | 1 | 98,851,859 | 2.50x | 6.4287 | 1.5 | 164.37 | 584.3 | 0.46 | 229.0 / 12.2 | PASS (sha256) |
| xz 5.8.5 `-9e -T1` | 1 | 94,992,092 | 2.60x | 6.1777 | 0.8 | 276.07 | 43.2 | 4.30 | 675.1 / 65.9 | PASS (sha256) |
| ONTZ FQZ10 4T (`--codec fastq-nn --threads 4`, conf) | 4 | 76,417,107 | 3.23x | 4.9697 | 0.9 | — | 0.5 | — | 1331.0 / 1305.5 | PASS (sha256) |
| ONTZ FQZ10 v2 `--random-access` 4T (conf) | 4 | 77,933,887 | 3.16x | 5.0684 | 0.7 | — | 0.5 | — | 1310.6 / 1173.7 | PASS (sha256) |
| ONTZ FQZ5 4T (`--codec fastq-cons --threads 4`, conf) | 4 | 81,856,090 | 3.01x | 5.3234 | 1.4 | — | 1.2 | — | 813.4 / 1088.5 | PASS (sha256) |
| ONTZ FQZ4 v2 64M 4T (`--codec fastq --block-size 64M`) | 4 | 85,626,905 | 2.88x | 5.5687 | 28.4 | 8.69 | 112.7 | 2.19 | 308.2 / 216.5 | PASS (sha256) |
| ONTZ FQZ1 8M 4T (`--codec fastq --block-size 8M`) | 4 | 87,700,166 | 2.81x | 5.7035 | 221.1 | 1.91 | 816.7 | 0.60 | 57.6 / 56.9 | PASS (sha256) |

- **SPRING is the strongest passing specialized competitor: 85,078,528 B (5.5330 bits/base, 2.90x)**; CoLoRd is 90,024,164 B (+5.81% vs SPRING). xz -9e (94,992,092 B) is the smallest generic compressor, then zstd -22 (96,890,094 B, +13.9% vs SPRING), bzip2 -9 (97,740,233 B, +14.9%) and zstd -19 (98,851,859 B, +16.2%). ONTZ FQZ10 76,417,107 B is -10.18% vs SPRING; FQZ4 v2 64M 85,626,905 B is +0.64%; default FQZ1 8M 87,700,166 B is +3.08% vs SPRING but ~15× faster to encode than SPRING (1.12 s / 221 MB/s 4T, 58 MiB vs 16.4 s / 15.0 MB/s, 673 MiB) and ~33× faster than CoLoRd (37.2 s / 6.6 MB/s, 830 MiB).
- **FQZcomp v4.6 FAILS on gm**: it emits 84,842,587 B (encode exits 0) but 202 of 3,886 reads exceed 65,535 bp (16-bit length field), the stream is corrupt, and decode emits 0 B (checksum failure). It also needs the QMAX 64→128 source patch to accept ONT quality scores (34..123). Recorded as **FAIL**, not a usable baseline.
- Timings: SPRING/CoLoRd ran in the light suite at load 3.9–5.4; gzip/pigz/bgzip/bzip2 at load 3.3–5.4; zstd -19/-22/xz ran in the heavy sharded suite (load 12–23; zstd -22 401 s wall / 322 s CPU; zstd -19 167 s wall / 164 s CPU; xz -9e 296 s wall / 275 s CPU). Sizes match the 2026-12-26 measurements exactly (zstd -22 96,890,094 B, zstd -19 98,851,859 B, gzip -9 111,431,629 B, bgzip -9 101,482,702 B, SPRING 85,078,528 B).
- Commands: `spring-arm64 -c -i corpora/gm24631_271.fastq.gz -o out -g -l -t 1 -w work` / `spring-dec out -`; `colord-arm64 compress-ont -q org -p memory -t 4 corpora/gm24631_271.fastq.gz out` / `colord-dec out -`; `gzip -dc corpora/gm24631_271.fastq.gz | fqzcomp-qmax128 -s5 -q3 > out` / `fqzcomp-qmax128 -d out`; `gzip -dc … | {gzip -9 -c, pigz -9 -p 8 -c, bgzip -l 9 -c, bzip2 -9 -c, zstd -19 -T1 -c, zstd --ultra -22 -T1 -c, xz -9e -T1 -c}`; ONTZ `gzip -dc corpora/gm24631_271.fastq.gz | ./build/ontzip enc --codec fastq --block-size 8M --threads 4 - out` (`--block-size 64M` for FQZ4 v2; `--codec fastq-nn --threads 4` for FQZ10).

### FASTQ — `corpora/wave2/zymo_gut_200k.fastq.gz` (200,000 reads, 317,695,885 bases, raw FASTQ 711,760,223 B sha256 `4fb5bda6…`; gz file 284,634,034 B)

| Codec / tool | Th | Bytes | Ratio | bits/base | Enc MB/s | Enc CPU s | Dec MB/s | Dec CPU s | RSS enc/dec MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **CoLoRd 1.2.1 `-q org -p memory -t 4`** (smallest passing competitor) | 4 | 183,765,563 | 3.87x | 4.6275 | 18.7 | 129.35 | 43.5 | 20.61 | 966.5 / 474.1 | PASS (sha256) |
| SPRING arm64 `-c -l -g` 1T | 1 | 207,489,536 | 3.43x | 5.2249 | 18.8 | 37.90 | 16.7 | 43.06 | 321.0 / 449.5 | **FAIL** |
| bzip2 1.0.8 `-9` | 1 | 217,786,480 | 3.27x | 5.4841 | 18.2 | 40.11 | 49.5 | 14.37 | 7.4 / 4.5 | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` | 1 | 282,121,447 | 2.52x | 7.1042 | 14.7 | 49.24 | 895.0 | 0.79 | 7.8 / 5.9 | PASS (sha256) |
| pigz 2.8 `-9 -p 8` | 8 | 273,586,730 | 2.60x | 6.8893 | 135.1 | 43.96 | 684.9 | 1.26 | 7.6 / 2.1 | PASS (sha256) |
| gzip 487.40.2 `-9` | 1 | 273,403,797 | 2.60x | 6.8847 | 17.1 | 42.61 | 811.5 | 0.88 | 2.1 / 2.1 | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` | 1 | 209,193,546 | 3.40x | 5.2678 | 0.7 | 772.62 | 696.1 | 0.86 | 1522.4 / 133.0 | PASS (sha256) |
| zstd 1.6.0 `-19 -T1` | 1 | 214,795,549 | 3.31x | 5.4088 | 1.1 | 437.31 | 575.5 | 1.01 | 221.1 / 13.0 | PASS (sha256) |
| xz 5.8.5 `-9e -T1` | 1 | 205,155,160 | 3.47x | 5.1661 | 0.9 | 606.16 | 46.4 | 8.61 | 673.5 / 65.9 | PASS (sha256) |
| FQZcomp v4.6 `-s5 -q3` (QMAX=128 patch) | default | 202,400,446 | 3.52x | 5.0967 | 72.8 | 15.24 | 53.4 | 20.53 | 633.0 / 629.9 | PASS (sha256) |
| ONTZ FQZ10 4T (conf) | 4 | 155,009,073 | 4.59x | 3.9033 | 2.2 | — | 2.0 | — | 2019.3 / 2713.2 | PASS (sha256) |
| ONTZ FQZ5 4T (`fastq-cons`, conf) | 4 | 168,120,059 | 4.23x | 4.2335 | 1.2 | — | 1.0 | — | 965.5 / 923.8 | PASS (sha256) |
| ONTZ FQZ4 v2 64M 4T | 4 | 180,514,770 | 3.94x | 4.5456 | 35.9 | 19.90 | 140.3 | 5.07 | 252.1 / 148.8 | PASS (sha256) |
| ONTZ FQZ1 8M 4T | 4 | 291,056,612 | 2.45x | 7.3292 | 235.9 | 5.14 | 951.0 | 1.48 | 62.0 / 57.5 | PASS (sha256) |

- **CoLoRd is the strongest passing competitor: 183,765,563 B (4.6275 bits/base, 3.87x)**. **SPRING FAILS on zymo** (207,489,536 B, encode exits 0, but 38,118/200,000 headers are corrupted by its ID compressor: decoded 711,755,334 B vs 711,760,223 B, SHA-256 `3f8df98b…` vs `4fb5bda6…`; sequence/`+`/quality lines match). ONTZ FQZ10 155,009,073 B is -15.65% vs CoLoRd, FQZ4 v2 64M 180,514,770 B is -1.77% vs CoLoRd; default FQZ1 8M 291,056,612 B is +58.38% vs CoLoRd.
- FQZcomp v4.6 on zymo: 202,400,446 B, round-trip PASS (max read 4,963 bp < 65,535; quality 34..83). CoLoRd 4T encodes in 38.0 s (18.7 MB/s) at 966 MiB RSS; ONTZ FQZ4 v2 64M 4T encodes in 19.9 s (35.9 MB/s) at 252 MiB and decodes in 5.1 s; FQZ1 3.0 s enc / 0.75 s dec.
- Commands as for gm with `corpora/wave2/zymo_gut_200k.fastq.gz`; ONTZ FQZ10 uses `--model models/zymo_fast2_dim2n_h192_all.bin --threads 4`.

### FASTQ — `corpora/wave2/bact_16s_barcode05.fastq` (334,571 reads, 512,598,331 bases, raw FASTQ 1,039,248,644 B sha256 `d8ea3349…`)

| Codec / tool | Th | Bytes | Ratio | bits/base | Enc MB/s | Enc CPU s | Dec MB/s | Dec CPU s | RSS enc/dec MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **CoLoRd 1.2.1 `-q org -p memory -t 4`** (smallest passing competitor) | 4 | 310,677,608 | 3.35x | 4.8487 | 17.8 | 202.10 | 33.4 | 39.39 | 1964.3 / 483.3 | PASS (sha256) |
| SPRING arm64 `-c -l` 1T | 1 | 348,765,696 | 2.98x | 5.4431 | 17.7 | 58.53 | 14.3 | 73.22 | 719.3 / 661.3 | PASS (sha256) |
| bzip2 1.0.8 `-9` | 1 | 410,849,028 | 2.53x | 6.4120 | 16.7 | 62.43 | 35.9 | 28.94 | 7.4 / 4.5 | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` | 1 | 492,040,937 | 2.11x | 7.6792 | 14.8 | 70.39 | 767.9 | 1.35 | 8.3 / 5.9 | PASS (sha256) |
| pigz 2.8 `-9 -p 8` | 8 | 503,221,100 | 2.07x | 7.8537 | 62.3 | 133.90 | 582.5 | 2.11 | 8.0 / 2.1 | PASS (sha256) |
| gzip 487.40.2 `-9` | 1 | 503,139,806 | 2.07x | 7.8524 | 7.9 | 131.15 | 662.2 | 1.57 | 2.1 / 2.1 | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` | 1 | 357,919,190 | 2.90x | 5.5860 | 0.7 | 1476.58 | 704.6 | 1.56 | 1726.4 / 133.2 | PASS (sha256) |
| zstd 1.6.0 `-19 -T1` | 1 | 401,314,963 | 2.59x | 6.2632 | 1.0 | 829.26 | 538.9 | 1.53 | 223.7 / 13.1 | PASS (sha256) |
| xz 5.8.5 `-9e -T1` | 1 | 360,344,952 | 2.88x | 5.6238 | 0.8 | 1249.97 | 73.8 | 14.07 | 672.2 / 65.9 | PASS (sha256) |
| FQZcomp v4.6 `-s5 -q3` (QMAX=128 patch) | default | 326,047,729 | 3.19x | 5.0885 | 69.1 | 24.51 | 198.2 | 8.53 | 633.7 / 683.1 | **FAIL** |
| ONTZ FQZ10 4T (conf) | 4 | 270,169,721 | 3.85x | 4.2165 | 0.7 | — | 1.0 | — | 2447.6 / 2897.3 | PASS (sha256) |
| ONTZ FQZ5 4T (`fastq-cons`, conf) | 4 | 304,824,907 | 3.41x | 4.7573 | 2.0 | — | 2.0 | — | 823.0 / 926.7 | PASS (sha256) |
| ONTZ FQZ4 v2 64M 4T (conf) | 4 | 351,038,892 | 2.96x | 5.4786 | 8.8 | — | 11.3 | — | 567.7 / 307.6 | PASS (sha256) |
| ONTZ FQZ1 8M 4T | 4 | 399,797,120 | 2.60x | 6.2395 | 303.9 | 6.66 | 832.1 | 2.45 | 66.0 / 65.7 | PASS (sha256) |

- **CoLoRd is the strongest passing competitor: 310,677,608 B (4.8487 bits/base, 3.35x)**; SPRING is 348,765,696 B (+12.26% vs CoLoRd; PASS on 16S). ONTZ FQZ10 270,169,721 B is -13.04% vs CoLoRd; FQZ5 304,824,907 B is -1.88%.
- **FQZcomp v4.6 FAILS on full 16S**: encode exits 0 with 326,047,729 B, but 1 read of 334,571 is 66,189 bp (>65,535), the stream is corrupt and decode emits 219,954,660 B instead of 1,039,248,644 B (SHA mismatch). FQZcomp round-tripped only on slices whose reads were all <65,535 bp.
- Generic compressors on 16S: xz -9e 360,344,952 B, zstd -22 357,919,190 B, bzip2 -9 410,849,028 B, gzip -9 503,139,806 B. CoLoRd 16S RSS is 1.92 GiB (1964 MiB) enc / 483 MiB dec; SPRING 719 MiB. ONTZ FQZ1 4T: 3.42 s enc / 1.25 s dec, 66/66 MiB.
- Commands as for gm with `corpora/wave2/bact_16s_barcode05.fastq` (plain FASTQ, `cat` instead of `gzip -dc`; SPRING without `-g`); ONTZ FQZ10 `--model models/16s_fast2x2_h192_all.bin --threads 4`.

### Aligned reads — BAM (samtools 1.25) and native CRAM

#### `tumor` (distributed BAM 207,601,904 B; raw BAM stream 382,070,490 B; 224,492,945 bases; ref `corpora/wave2/chr20.fna`)

Ratio/bits/base and MB/s use the **raw decompressed BAM stream** (`bgzip -dc`) as basis for every row, so container rows (BGZF, CRAM, ONTZ) and raw-stream rows (gzip/pigz/bgzip/bzip2/zstd/xz) are directly comparable; `vs BAM file` percentages in the notes use the distributed BAM size. RSS enc/dec MiB.

| Codec / tool | Th | Bytes | Ratio vs raw stream | bits/base | Enc MB/s | Enc CPU s | Dec MB/s | Dec CPU s | RSS enc/dec MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **CRAM v3.1 level 9 1T** (samtools 1.25, ref `corpora/wave2/chr20.fna`) | 1 | 109,816,454 | 3.48x | 3.9134 | 74.3 | 5.12 | 505.7 | 0.75 | 395.9 / 227.6 | PASS (sha256) |
| CRAM v3.1 level 9 8T (`-@ 7`) | 8 | 109,797,818 | 3.48x | 3.9127 | 248.0 | 9.58 | 2233.0 | 0.83 | 742.3 / 547.6 | PASS (sha256) |
| CRAM v3.1 default 1T | 1 | 110,211,163 | 3.47x | 3.9275 | 149.2 | 2.54 | 500.7 | 0.76 | 386.6 / 223.9 | PASS (sha256) |
| BGZF level 9 (`samtools view --no-PG -b -O bam,level=9`) | 1 | 197,811,734 | 1.93x | 7.0492 | 21.8 | 17.38 | 560.7 | 0.68 | 8.4 / 5.9 | PASS (sha256) |
| BGZF default level 6 (`samtools view --no-PG -b`) | 1 | 207,540,374 | 1.84x | 7.3959 | 87.3 | 4.34 | 729.0 | 0.52 | 8.0 / 5.9 | PASS (sha256) |
| gzip 487.40.2 `-9` on raw BAM stream | 1 | 209,312,589 | 1.83x | 7.4590 | 24.4 | 16.26 | 542.2 | 0.70 | 5.9 / 2.1 | PASS (sha256) |
| pigz 2.8 `-9 -p 8` on raw BAM stream | 8 | 209,187,921 | 1.83x | 7.4546 | 178.8 | 17.76 | 507.1 | 0.89 | 8.1 / 2.1 | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` on raw BAM stream | 1 | 196,617,013 | 1.94x | 7.0066 | 21.3 | 18.52 | 713.8 | 0.53 | 7.8 / 5.9 | PASS (sha256) |
| bzip2 1.0.8 `-9` on raw BAM stream | 1 | 155,178,903 | 2.46x | 5.5299 | 21.7 | 18.21 | 39.6 | 9.64 | 7.4 / 4.5 | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` on raw BAM stream | 1 | 135,386,191 | 2.82x | 4.8246 | 0.6 | 416.32 | 577.2 | 0.64 | 1128.6 / 132.7 | PASS (sha256) |
| zstd 1.6.0 `-19 -T1` on raw BAM stream | 1 | 138,214,585 | 2.76x | 4.9254 | 0.9 | 284.35 | 576.4 | 0.65 | 223.7 / 12.6 | PASS (sha256) |
| xz 5.8.5 `-9e -T1` on raw BAM stream | 1 | 131,842,660 | 2.90x | 4.6983 | 0.7 | 357.53 | 49.6 | 5.54 | 675.0 / 66.0 | PASS (sha256) |
| **ONTZ BAMZ v6 `--codec bam2 --ref` 4T** (conf, 8 MiB blocks) | 4 | 91,470,017 | 4.18x | 3.2596 | 1.7 | — | 0.5 | — | 995.3 / 521.5 | PASS (sha256) |
| ONTZ BAMZ v6 `--codec bam2` no-ref 4T (conf) | 4 | 99,533,344 | 3.84x | 3.5470 | 1.0 | — | 0.5 | — | 1179.4 / 534.6 | PASS (sha256) |
| ONTZ BAMZ v1 `--codec bam --ref` 4T | 4 | 109,754,801 | 3.48x | 3.9112 | 144.6 | 7.70 | 680.4 | 1.65 | 767.0 / 806.3 | PASS (sha256) |
| ONTZ BAMZ v1 `--codec bam --ref` 1T | 1 | 109,754,801 | 3.48x | 3.9112 | 49.2 | 7.73 | 233.6 | 1.63 | 434.0 / 297.7 | PASS (sha256) |

- **ONTZ BAMZ v6 `--ref` 91,470,017 B is the smallest row on tumor**: -16.69% vs CRAM v3.1 L9 8T (109,797,818 B), -16.71% vs CRAM v3.1 L9 1T (109,816,454 B), -55.94% vs the distributed BAM file (207,601,904 B). CRAM v3.1 L9 is the strongest competitor (109,797,818 B 8T / 109,816,454 B 1T; -47.11% vs BAM file). Generic raw-stream compressors are far larger: xz -9e 131,842,660 B, zstd -22 135,386,191 B, bzip2 155,178,903 B, gzip -9 209,312,589 B. **Speed:** BAMZ v6 `--ref` is the slowest row (conf at 5-queue load: 1.66 MB/s enc / 0.45 MB/s dec on the 382 MB raw basis, 229.8 s enc / 844.7 s dec); fresh BAMZ v1 `--ref` 4T is 2.64 s enc / 0.56 s dec (145 / 680 MB/s raw basis) at 767/806 MiB; fresh CRAM v3.1 L9 1T 5.14 s enc / 0.76 s dec, 8T 1.54 s enc / 0.17 s dec (2,233 MB/s raw-basis wall with `-@ 7`); fresh BGZF L9 17.50 s enc / 0.68 s dec; xz -9e 561.2 s enc; zstd -22 661.5 s enc (heavy shards). ONTZ trades encode speed for ratio here: BAMZ v6's conformance timing is at 5-queue load and not directly comparable to the fresh rows, but CRAM v3.1 L9 (1.54–5.14 s) and BAMZ v1 (2.64 s) encode orders of magnitude faster than BAMZ v6's 229.8 s conf while BAMZ v6 saves 16.7% over CRAM.
#### `normal` (distributed BAM 90,012,452 B; raw BAM stream 163,501,549 B; 97,084,611 bases; ref `corpora/wave2/chr20.fna`)

Ratio/bits/base and MB/s use the **raw decompressed BAM stream** (`bgzip -dc`) as basis for every row, so container rows (BGZF, CRAM, ONTZ) and raw-stream rows (gzip/pigz/bgzip/bzip2/zstd/xz) are directly comparable; `vs BAM file` percentages in the notes use the distributed BAM size. RSS enc/dec MiB.

| Codec / tool | Th | Bytes | Ratio vs raw stream | bits/base | Enc MB/s | Enc CPU s | Dec MB/s | Dec CPU s | RSS enc/dec MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **CRAM v3.1 level 9 1T** (samtools 1.25, ref `corpora/wave2/chr20.fna`) | 1 | 48,047,386 | 3.40x | 3.9592 | 76.6 | 2.11 | 525.9 | 0.31 | 253.7 / 165.6 | PASS (sha256) |
| CRAM v3.1 default 1T | 1 | 48,205,856 | 3.39x | 3.9723 | 160.8 | 1.00 | 532.2 | 0.30 | 249.7 / 165.5 | PASS (sha256) |
| BGZF level 9 (`samtools view --no-PG -b -O bam,level=9`) | 1 | 85,914,903 | 1.90x | 7.0796 | 21.2 | 7.70 | 668.4 | 0.24 | 8.6 / 5.9 | PASS (sha256) |
| BGZF default level 6 (`samtools view --no-PG -b`) | 1 | 90,012,472 | 1.82x | 7.4172 | 68.2 | 2.38 | 534.8 | 0.30 | 8.3 / 5.9 | PASS (sha256) |
| gzip 487.40.2 `-9` on raw BAM stream | 1 | 90,152,617 | 1.81x | 7.4288 | 27.3 | 6.25 | 531.7 | 0.31 | 5.9 / 2.1 | PASS (sha256) |
| pigz 2.8 `-9 -p 8` on raw BAM stream | 8 | 90,113,995 | 1.81x | 7.4256 | 201.0 | 6.85 | 486.5 | 0.39 | 8.0 / 2.1 | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` on raw BAM stream | 1 | 85,484,704 | 1.91x | 7.0441 | 22.0 | 7.70 | 678.4 | 0.24 | 7.7 / 5.9 | PASS (sha256) |
| bzip2 1.0.8 `-9` on raw BAM stream | 1 | 67,939,154 | 2.41x | 5.5983 | 21.7 | 7.80 | 40.8 | 4.01 | 7.4 / 4.5 | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` on raw BAM stream | 1 | 61,168,050 | 2.67x | 5.0404 | 0.6 | 185.73 | 653.0 | 0.27 | 925.0 / 132.5 | PASS (sha256) |
| zstd 1.6.0 `-19 -T1` on raw BAM stream | 1 | 62,093,173 | 2.63x | 5.1166 | 1.7 | 95.39 | 628.4 | 0.27 | 223.8 / 12.3 | PASS (sha256) |
| xz 5.8.5 `-9e -T1` on raw BAM stream | 1 | 59,390,020 | 2.75x | 4.8939 | 0.8 | 163.92 | 52.2 | 2.46 | 674.5 / 65.9 | PASS (sha256) |
| **ONTZ BAMZ v6 `--codec bam2 --ref` 4T** (conf, 8 MiB blocks) | 4 | 41,563,780 | 3.93x | 3.4250 | 1.3 | — | 0.3 | — | 1041.7 / 289.9 | PASS (sha256) |
| ONTZ BAMZ v6 `--codec bam2` no-ref 4T (conf) | 4 | 45,720,809 | 3.58x | 3.7675 | 1.2 | — | 0.3 | — | 701.2 / 217.0 | PASS (sha256) |
| ONTZ BAMZ v1 `--codec bam --ref` 4T | 4 | 48,523,856 | 3.37x | 3.9985 | 105.3 | 3.41 | 402.8 | 0.81 | 687.9 / 669.2 | PASS (sha256) |

- **ONTZ BAMZ v6 `--ref` 41,563,780 B** is -13.49% vs CRAM v3.1 L9 (48,047,386 B) and -53.82% vs the distributed BAM (90,012,452 B). xz -9e on the raw stream 59,390,020 B, zstd -22 61,168,050 B; BAMZ v1 `--ref` fresh 1.55 s enc / 0.41 s dec at 688/669 MiB.
#### `demo` (distributed BAM 69,977,139 B; raw BAM stream 128,498,002 B; 71,426,197 bases; ref `corpora/wave2/demo.fasta`)

Ratio/bits/base and MB/s use the **raw decompressed BAM stream** (`bgzip -dc`) as basis for every row, so container rows (BGZF, CRAM, ONTZ) and raw-stream rows (gzip/pigz/bgzip/bzip2/zstd/xz) are directly comparable; `vs BAM file` percentages in the notes use the distributed BAM size. RSS enc/dec MiB.

| Codec / tool | Th | Bytes | Ratio vs raw stream | bits/base | Enc MB/s | Enc CPU s | Dec MB/s | Dec CPU s | RSS enc/dec MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **CRAM v3.1 level 9 1T** (samtools 1.25, ref `corpora/wave2/demo.fasta`) | 1 | 53,724,892 | 2.39x | 6.0174 | 59.2 | 2.14 | 360.2 | 0.35 | 391.8 / 307.7 | PASS (sha256) |
| CRAM v3.1 default 1T | 1 | 53,936,826 | 2.38x | 6.0411 | 116.4 | 1.10 | 373.0 | 0.34 | 365.8 / 312.5 | PASS (sha256) |
| BGZF level 9 (`samtools view --no-PG -b -O bam,level=9`) | 1 | 66,486,188 | 1.93x | 7.4467 | 21.6 | 5.92 | 690.8 | 0.18 | 9.4 / 5.9 | PASS (sha256) |
| BGZF default level 6 (`samtools view --no-PG -b`) | 1 | 69,977,147 | 1.84x | 7.8377 | 88.6 | 1.43 | 673.1 | 0.19 | 8.8 / 5.9 | PASS (sha256) |
| gzip 487.40.2 `-9` on raw BAM stream | 1 | 71,626,946 | 1.79x | 8.0225 | 25.4 | 5.25 | 527.5 | 0.24 | 5.9 / 2.1 | PASS (sha256) |
| pigz 2.8 `-9 -p 8` on raw BAM stream | 8 | 71,508,627 | 1.80x | 8.0092 | 187.8 | 5.71 | 475.0 | 0.32 | 8.0 / 2.1 | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` on raw BAM stream | 1 | 66,230,127 | 1.94x | 7.4180 | 21.3 | 6.23 | 669.3 | 0.19 | 8.1 / 5.9 | PASS (sha256) |
| bzip2 1.0.8 `-9` on raw BAM stream | 1 | 52,737,677 | 2.44x | 5.9068 | 21.5 | 6.17 | 43.5 | 2.95 | 7.4 / 4.5 | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` on raw BAM stream | 1 | 46,532,130 | 2.76x | 5.2118 | 0.8 | 123.55 | 624.1 | 0.22 | 877.1 / 127.4 | PASS (sha256) |
| zstd 1.6.0 `-19 -T1` on raw BAM stream | 1 | 47,263,407 | 2.72x | 5.2937 | 1.6 | 75.00 | 379.8 | 0.32 | 218.2 / 13.1 | PASS (sha256) |
| xz 5.8.5 `-9e -T1` on raw BAM stream | 1 | 45,048,384 | 2.85x | 5.0456 | 1.3 | 95.51 | 72.1 | 1.78 | 675.1 / 65.9 | PASS (sha256) |
| **ONTZ BAMZ v6 `--codec bam2 --ref` 4T** (conf, 8 MiB blocks) | 4 | 30,126,526 | 4.27x | 3.3743 | 1.1 | — | 0.2 | — | 1771.1 / 784.4 | PASS (sha256) |
| ONTZ BAMZ v6 `--codec bam2` no-ref 4T (conf) | 4 | 32,298,310 | 3.98x | 3.6175 | 1.5 | — | 0.2 | — | 608.1 / 155.2 | PASS (sha256) |
| ONTZ BAMZ v1 `--codec bam --ref` 4T | 4 | 39,582,837 | 3.25x | 4.4334 | 76.5 | 3.47 | 199.9 | 0.99 | 1211.3 / 1122.0 | PASS (sha256) |

- **ONTZ BAMZ v6 `--ref` 30,126,526 B** is -43.92% vs CRAM v3.1 L9 (53,724,892 B) and -56.95% vs the distributed BAM (69,977,139 B); CRAM v3.1 L9 is -23.23% vs the BAM file. BAMZ v1 `--ref` fresh 1.68 s enc / 0.64 s dec at 1,211/1,122 MiB (RSS grows with the reference + block size).
- Commands: `samtools view -C -T ref -O cram,version=3.1,level=9 -@ 0 -o out in.bam` / `samtools view -T ref -@ 0 out` (dec = SAM body, `-@ 7` for 8T); `samtools view --no-PG -b -O bam,level=9 -@ 0 -o out in.bam` / `bgzip -d -c out` (the `--no-PG` flag keeps the decoded raw BAM stream byte-identical to `bgzip -dc in.bam`; without it samtools adds a `@PG` header line, +~200 B raw / +~100 B compressed); `bgzip -dc in.bam | {gzip -9 -c, pigz -9 -p 8 -c, bgzip -l 9 -c, bzip2 -9 -c, zstd -19 -T1 -c, zstd --ultra -22 -T1 -c, xz -9e -T1 -c}`; ONTZ `./build/ontzip enc --codec bam --ref ref in.bam out` / `enc --codec bam2 --ref ref in.bam out` / `dec --ref ref --threads 4 out -` (BAMZ decodes to the raw uncompressed BAM stream, SHA `a1258890…` / `656f95f8…` / `cdb6ed56…`).

#### CRAM fixtures and ONTZ native CRAM (`--codec cram`)

| Item | Th | Input B | Output B | Enc wall s | Enc CPU s | Dec wall s | Dec CPU s | RSS enc/dec MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| `demo_tumor.v31.cram` → CRAM v3.1 L9 (1T) | 1 | 110,193,369 | 109,816,542 | 5.13 | 5.09 | 0.75 | 0.74 | 396.0 / 223.2 | PASS (sha256) |
| `demo_tumor.v31.cram` → CRAM v3.1 default (1T) | 1 | 110,193,369 | 110,211,250 | 2.55 | 2.54 | 0.75 | 0.74 | 400.0 / 223.0 | PASS (sha256) |
| `demo_haplotagged_v30.cram` (v3.0, 37,771,468 B) → CRAM v3.1 L9 (1T, ref `demo.fasta`) | 1 | 37,771,468 | 37,205,114 | 4.36 | 4.33 | 0.53 | 0.53 | 715.2 / 309.1 | PASS (sha256) |
| ONTZ native CRAM v3.1 `--codec cram --ref chr20.fna` on `demo_tumor.bam` (dec = SAM 502,303,306 B, SHA `dc516cf2…`) | 4 | 207,601,904 | 109,229,271 | 5.47 | 5.45 | 1.20 | 1.20 | 673.5 / 504.7 | PASS (sha256) |

- CRAM re-encode is essentially size-preserving: `demo_tumor.v31.cram` (110,193,369 B) → v3.1 L9 109,816,542 B (88 B larger than encoding from `demo_tumor.bam`, 109,816,454 B, because re-encoding CRAM adds a `@PG` header line); `demo_haplotagged_v30.cram` (v3.0, 37,771,468 B) → v3.1 L9 37,205,114 B (-1.50%). CRAM rows decode to SAM body (`samtools view -T ref out`), verified by SHA-256 (tumor `6dfe71de…` 502,302,551 B; hap `e4a8179c…` 163,370,985 B); the BAM tables quote CRAM MB/s on the raw decompressed BAM stream basis (382,070,490 / 163,501,549 B tumor/normal) for comparability with the other rows.
- **ONTZ native CRAM `--codec cram --ref`** takes the BAM file and emits 109,229,271 B, decodable to SAM (502,303,306 B, SHA `dc516cf2…` = `samtools view -h --no-PG` of `demo_tumor.bam`): -0.53% vs CRAM v3.1 L9 from BAM (109,816,454 B) and -47.39% vs the BAM file. Fresh 4T: 5.47 s enc (38.0 MB/s on the 207.6 MB file basis) / 1.20 s dec (172 MB/s on the same basis; SAM output 502.3 MB), 674/505 MiB — encode time is comparable to samtools CRAM v3.1 L9 1T (5.14 s) and 3.5× slower than 8T (1.54 s); decode is slower than samtools 1T (0.76 s) and 8T (0.17 s), though it emits SAM text (with header) rather than SAM body. Conformance `integrated-cli-cram-4t` reported 19.67 / 77.48 MB/s at 5-queue load.

### VCF — GIAB HG001 happy, HG002 SV tier1 and SUP (samtools/htslib 1.25, tabix)

#### `corpora/wave2/giab_hg001_happy.vcf.gz` (raw VCF text 1,160,380,574 B sha256 `de5edef1…`, 5,856,769 records; distributed BGZF 102,304,634 B)

| Codec / tool | Th | Bytes | Ratio vs raw VCF | bits/record | Enc MB/s | Enc CPU s | Dec MB/s | Dec CPU s | RSS enc/dec MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| BGZF default (htslib 1.25 `bgzip -c`; equals distributed .vcf.gz) | 1 | 102,304,634 | 11.34x | 139.7421 | 279.1 | 4.57 | 3439.2 | 0.33 | 6.9 / 5.9 | PASS (sha256) |
| BGZF `bgzip -l 9` | 1 | 90,302,885 | 12.85x | 123.3484 | 12.8 | 91.09 | 3728.7 | 0.31 | 8.1 / 5.9 | PASS (sha256) |
| gzip 487.40.2 `-9` | 1 | 92,187,037 | 12.59x | 125.9220 | 63.0 | 18.88 | 3381.1 | 0.34 | 5.9 / 2.1 | PASS (sha256) |
| pigz 2.8 `-9 -p 8` | 8 | 92,422,384 | 12.56x | 126.2435 | 453.1 | 21.35 | 2706.1 | 0.69 | 6.7 / 2.1 | PASS (sha256) |
| bzip2 1.0.8 `-9` | 1 | 64,891,703 | 17.88x | 88.6382 | 10.6 | 99.81 | 72.2 | 16.06 | 7.4 / 4.6 | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` | 1 | 64,257,056 | 18.06x | 87.7713 | 0.4 | 2235.40 | 2142.1 | 0.58 | 1781.2 / 132.3 | PASS (sha256) |
| zstd 1.6.0 `-19 -T1` | 1 | 66,491,739 | 17.45x | 90.8238 | 1.6 | 557.50 | 1506.2 | 0.55 | 213.1 / 13.2 | PASS (sha256) |
| **xz 5.8.5 `-9e -T1`** (smallest competitor) | 1 | 56,619,740 | 20.49x | 77.3392 | 0.5 | 1947.22 | 271.7 | 3.81 | 637.8 / 65.9 | PASS (sha256) |
| **ONTZ VCF4 4T** (`--codec vcf --threads 4`) | 4 | 20,601,834 | 56.32x | 28.1409 | 437.0 | 8.72 | 524.0 | 8.25 | 248.0 / 169.2 | PASS (sha256) |
| ONTZ VCF4 1T | 1 | 20,601,834 | 56.32x | 28.1409 | 148.2 | 7.82 | 150.8 | 7.69 | 139.9 / 70.6 | PASS (sha256) |

- **ONTZ VCF4 20,601,834 B is -63.61% vs xz -9e (56,619,740 B), -77.19% vs `bgzip -l 9` (90,302,885 B) and -79.86% vs the distributed .vcf.gz (102,304,634 B)**; zstd -22 64,257,056 B, bzip2 64,891,703 B, gzip -9 92,187,037 B. VCF4 is 4.97× smaller than the distributed BGZF VCF and 4.38× smaller than `bgzip -l 9`. **Speed:** VCF4 4T encodes in 2.66 s (437 MB/s) and decodes in 2.21 s (524 MB/s) at 248/169 MiB; 1T 7.83 s / 7.70 s. bgzip -l 9 90.9 s enc / 0.31 s dec; xz -9e 2,576 s enc (load ~15–20) / 4.3 s dec; zstd -22 2,889 s enc / 0.54 s dec. The slow generic compressors were run in heavy shards under load; sizes are exact.
- Commands: `bgzip -dc corpora/wave2/giab_hg001_happy.vcf.gz | {bgzip -l 9 -c, bgzip -c, gzip -9 -c, pigz -9 -p 8 -c, bzip2 -9 -c, zstd -19 -T1 -c, zstd --ultra -22 -T1 -c, xz -9e -T1 -c}`; ONTZ `./build/ontzip enc --codec vcf --threads 4 corpora/wave2/giab_hg001_happy.vcf.gz out` / `dec --threads 4 out -` (input is the BGZF `.vcf.gz`; ONTZ emits raw VCF text on decode, SHA `de5edef1…`).

#### HG002 SV VCFs (`hg002_sv_tier1_v0.6.vcf.gz` and `hg002_sup_wf_sv.vcf.gz`)

| Corpus | Codec / tool | Th | Bytes | Ratio vs raw VCF | Enc MB/s | Enc CPU s | Dec MB/s | Dec CPU s | RSS enc/dec MiB | Round-trip |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| tier1 (25,738,211 B .vcf.gz) | BGZF `bgzip -l 9` | 1 | 23,018,991 | 6.72x | 10.4 | 14.97 | 1584.1 | 0.09 | 8.4 / 5.9 | PASS (sha256) |
| tier1 (25,738,211 B .vcf.gz) | gzip 487.40.2 `-9` | 1 | 22,303,256 | 6.94x | 10.7 | 14.56 | 1495.4 | 0.10 | 5.9 / 2.1 | PASS (sha256) |
| tier1 (25,738,211 B .vcf.gz) | zstd 1.6.0 `-19 -T1` | 1 | 16,030,030 | 9.66x | 0.8 | 113.11 | 1593.9 | 0.11 | 214.4 / 12.6 | PASS (sha256) |
| tier1 (25,738,211 B .vcf.gz) | xz 5.8.5 `-9e -T1` | 1 | 14,598,048 | 10.60x | 0.5 | 316.96 | 197.4 | 0.72 | 650.4 / 65.9 | PASS (sha256) |
| tier1 (25,738,211 B .vcf.gz) | **ONTZ VCF4 4T** | 4 | 10,469,194 | 14.78x | 23.5 | 17.58 | 765.1 | 0.54 | 625.4 / 223.0 | PASS (sha256) |
| sup (44,040,868 B .vcf.gz) | BGZF `bgzip -l 9` | 1 | 41,499,980 | 13.16x | 15.4 | 35.76 | 3552.4 | 0.15 | 8.4 / 5.9 | PASS (sha256) |
| sup (44,040,868 B .vcf.gz) | gzip 487.40.2 `-9` | 1 | 37,606,172 | 14.52x | 61.3 | 9.12 | 3500.0 | 0.15 | 5.9 / 2.1 | PASS (sha256) |
| sup (44,040,868 B .vcf.gz) | zstd 1.6.0 `-19 -T1` | 1 | 27,675,858 | 19.73x | 5.0 | 78.83 | 2938.6 | 0.23 | 213.4 / 13.1 | PASS (sha256) |
| sup (44,040,868 B .vcf.gz) | xz 5.8.5 `-9e -T1` | 1 | 24,333,120 | 22.44x | 3.9 | 121.06 | 183.8 | 1.83 | 673.2 / 65.9 | PASS (sha256) |
| sup (44,040,868 B .vcf.gz) | **ONTZ VCF4 4T** | 4 | 20,639,970 | 26.45x | 112.5 | 16.65 | 2330.3 | 0.71 | 811.9 / 346.5 | PASS (sha256) |

- **tier1:** ONTZ VCF4 10,469,194 B = -28.28% vs xz -9e (14,598,048 B), -59.32% vs the distributed .vcf.gz (25,738,211 B); zstd -19 16,030,030 B, gzip -9 22,303,256 B, bgzip -9 23,018,991 B.
- **sup:** ONTZ VCF4 20,639,970 B = -15.18% vs xz -9e (24,333,120 B), -53.13% vs the distributed .vcf.gz (44,040,868 B); zstd -19 27,675,858 B, gzip -9 37,606,172 B, bgzip -9 41,499,980 B. VCF4 4T timings: tier1 6.60 s enc / 0.20 s dec, 625/223 MiB; sup 4.85 s enc / 0.23 s dec, 812/347 MiB (the 546 MB raw VCF includes a large shared header/INFO structure; VCF4 is 15.18% smaller than xz -9e).

#### tabix 1.25 random access (same GIAB VCF)

| Operation | Result | Time / RSS |
|---|---|---|
| `tabix -f -p vcf giab.vcf.gz` (distributed 102,304,634 B BGZF) | `.tbi` index 1,570,881 B | 2.36 s real / 2.09 s user, 20.2 MiB RSS |
| `tabix giab.vcf.gz chr20:1000000-2000000` (3 runs) | 510,648 B output | 0.03 / 0.03 / 0.04 s real, ~19 MiB RSS |
| `tabix giab.vcf.gz chr1:1000000-2000000` | 396,543 B | 0.02 s real, 18.9 MiB RSS |
| `tabix giab.vcf.gz chr1` (whole chromosome dump) | 115,207,190 B | 0.31 s real, 29.4 MiB RSS |
| `tabix giab.vcf.gz chr20` | 32,284,251 B | 0.11 s real, 29.2 MiB RSS |
| `bgzip -l 9` re-encode raw VCF + `tabix -f -p vcf` | BGZF 90,302,885 B + `.tbi` 1,570,266 B | 134.49 s real / 111.74 s user, 8.5 MiB RSS; index 1.78 s, 20.4 MiB |
| `tabix giab9.vcf.gz chr20:1000000-2000000` | 510,648 B | 0.02 s real |

- tabix gives ~10–40 ms region queries on the distributed BGZF VCF with a 1.57 MB index; ONTZ VCF4 has block-level `get-range` (not measured in Wave 9C) and is 4.46× smaller than `bgzip -l 9` + index (20.60 MB vs 91.87 MB). The index overhead is 1.54% of the distributed file / 1.74% of the bgzip-9 file. The `bgzip -l 9` + tabix run in the table above was measured at load ~15–22 (134.49 s real / 111.74 s user; the standalone `bgzip -l 9` run in the VCF table was 90.9 s wall / 91.1 s CPU); query latencies are wall-clock on a shared host.

### BED — 7 real BED/BED.gz files (ONTZ BEDZ v2 vs gzip/bgzip/bzip2/zstd/xz)

GIAB BED and the BED18 pileup (`.bed.gz`, decoded to raw BED by all tools via `bgzip -dc`):

| File | Codec / tool | Th | Bytes | Ratio vs raw | Enc MB/s | Enc CPU s | Dec MB/s | Dec CPU s | RSS enc/dec MiB | Round-trip |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| giab_hg001_happy.bed (166,794,900 B, 5,856,769 lines) | gzip 487.40.2 `-9` | 1 | 41,036,094 | 4.06x | 9.8 | 16.98 | 991.6 | 0.17 | 2.1 / 2.1 | PASS (sha256) |
| giab_hg001_happy.bed (166,794,900 B, 5,856,769 lines) | pigz 2.8 `-9 -p 8` | 8 | 41,059,961 | 4.06x | 73.4 | 18.16 | 910.5 | 0.23 | 7.3 / 2.1 | PASS (sha256) |
| giab_hg001_happy.bed (166,794,900 B, 5,856,769 lines) | BGZF `bgzip -l 9` | 1 | 33,064,966 | 5.04x | 30.0 | 5.58 | 1599.2 | 0.10 | 7.8 / 5.9 | PASS (sha256) |
| giab_hg001_happy.bed (166,794,900 B, 5,856,769 lines) | bzip2 1.0.8 `-9` | 1 | 46,271,947 | 3.60x | 26.3 | 6.35 | 65.1 | 2.56 | 7.4 / 4.5 | PASS (sha256) |
| giab_hg001_happy.bed (166,794,900 B, 5,856,769 lines) | zstd 1.6.0 `--ultra -22 -T1` | 1 | 31,684,183 | 5.26x | 0.3 | 543.63 | 997.6 | 0.17 | 896.8 / 132.3 | PASS (sha256) |
| giab_hg001_happy.bed (166,794,900 B, 5,856,769 lines) | zstd 1.6.0 `-19 -T1` | 1 | 31,688,298 | 5.26x | 0.6 | 250.38 | 1033.4 | 0.17 | 214.8 / 13.2 | PASS (sha256) |
| giab_hg001_happy.bed (166,794,900 B, 5,856,769 lines) | xz 5.8.5 `-9e -T1` | 1 | 25,268,968 | 6.60x | 0.4 | 422.92 | 103.3 | 1.61 | 619.6 / 65.9 | PASS (sha256) |
| giab_hg001_happy.bed (166,794,900 B, 5,856,769 lines) | **ONTZ BEDZ v2 4T** | 4 | 10,745,826 | 15.52x | 184.8 | 2.19 | 254.7 | 1.62 | 460.7 / 163.8 | PASS (sha256) |
| chrom_acc_pba15156_pileup_A0.bed.gz (raw 417,539,127 B, 5,237,433 lines; .bed.gz 55,948,955 B) | gzip 487.40.2 `-9` | 1 | 53,898,405 | 7.75x | 12.7 | 33.02 | 2258.2 | 0.18 | 5.9 / 2.1 | PASS (sha256) |
| chrom_acc_pba15156_pileup_A0.bed.gz (raw 417,539,127 B, 5,237,433 lines; .bed.gz 55,948,955 B) | pigz 2.8 `-9 -p 8` | 8 | 53,908,823 | 7.75x | 92.7 | 36.21 | 2023.9 | 0.31 | 7.1 / 2.1 | PASS (sha256) |
| chrom_acc_pba15156_pileup_A0.bed.gz (raw 417,539,127 B, 5,237,433 lines; .bed.gz 55,948,955 B) | BGZF `bgzip -l 9` | 1 | 46,429,258 | 8.99x | 17.6 | 23.91 | 2544.4 | 0.16 | 8.0 / 5.9 | PASS (sha256) |
| chrom_acc_pba15156_pileup_A0.bed.gz (raw 417,539,127 B, 5,237,433 lines; .bed.gz 55,948,955 B) | bzip2 1.0.8 `-9` | 1 | 54,807,648 | 7.62x | 23.1 | 18.30 | 99.1 | 4.21 | 7.4 / 4.5 | PASS (sha256) |
| chrom_acc_pba15156_pileup_A0.bed.gz (raw 417,539,127 B, 5,237,433 lines; .bed.gz 55,948,955 B) | zstd 1.6.0 `--ultra -22 -T1` | 1 | 38,908,757 | 10.73x | 0.2 | 1476.15 | 1227.7 | 0.36 | 1158.5 / 133.2 | PASS (sha256) |
| chrom_acc_pba15156_pileup_A0.bed.gz (raw 417,539,127 B, 5,237,433 lines; .bed.gz 55,948,955 B) | zstd 1.6.0 `-19 -T1` | 1 | 38,688,528 | 10.79x | 1.1 | 275.64 | 908.7 | 0.31 | 214.4 / 13.0 | PASS (sha256) |
| chrom_acc_pba15156_pileup_A0.bed.gz (raw 417,539,127 B, 5,237,433 lines; .bed.gz 55,948,955 B) | xz 5.8.5 `-9e -T1` | 1 | 29,643,984 | 14.09x | 0.2 | 1510.07 | 180.6 | 2.31 | 619.1 / 65.9 | PASS (sha256) |
| chrom_acc_pba15156_pileup_A0.bed.gz (raw 417,539,127 B, 5,237,433 lines; .bed.gz 55,948,955 B) | **ONTZ BEDZ v2 4T** | 4 | 7,134,583 | 58.52x | 144.8 | 5.20 | 723.5 | 2.01 | 945.9 / 171.0 | PASS (sha256) |

- **GIAB BED:** ONTZ BEDZ v2 10,745,826 B = -57.47% vs xz -9e (25,268,968 B), -66.08% vs zstd -22 (31,684,183 B), -66.09% vs zstd -19 (31,688,298 B), -76.78% vs bzip2 -9 (46,271,947 B), -67.50% vs bgzip -9 (33,064,966 B), -73.81% vs gzip -9 (41,036,094 B); 15.52× raw. BEDZ 4T 0.90 s enc / 0.65 s dec, 461/164 MiB; gzip 17.0 s enc, xz 422.8 s enc (heavy shard).
- **BED18 pileup:** ONTZ BEDZ v2 7,134,583 B = -75.93% vs xz -9e (29,643,984 B), -81.56% vs zstd -19 (38,688,528 B; zstd -22 38,908,757 B), -84.63% vs bgzip -9 (46,429,258 B), -86.76% vs gzip -9 (53,898,405 B); 58.53× raw. BEDZ 4T 2.88 s enc / 0.58 s dec, 946/171 MiB. xz -9e (2,053 s) and zstd -22 (2,043 s) were slow on this file's long BED18 lines under heavy shard load; sizes exact.

Smaller BED files (all fresh, same basis; `--codec bed --threads 4`):

| File (raw B) | gzip -9 | bgzip -9 | bzip2 -9 | zstd -19 | zstd -22 | xz -9e | ONTZ BEDZ v2 4T |
|---|---:|---:|---:|---:|---:|---:|---:|
| human_GRCh38_trf.bed (7,594,623) | 2,518,795 | 1,872,615 | 2,705,664 | 1,668,973 | 1,668,686 | 1,377,528 | 963,147 |
| hg001_calls.bed (228,074) | 33,983 | 29,952 | 23,533 | 21,149 | 20,686 | 11,128 | 1,045 |
| hg002_benchmark_v4.2.1.bed (11,494,021) | 3,807,991 | 2,965,906 | 4,034,667 | 2,396,140 | 2,394,493 | 2,051,148 | 1,214,531 |
| hg002_sv_tier1_v0.6.bed (725,960) | 301,853 | 243,665 | 310,430 | 214,757 | 214,762 | 188,904 | 119,608 |
| hg002_benchmark_v4.1_draft.bed.gz (raw 11,495,169) | 3,807,905 | 2,966,143 | 4,034,976 | 2,399,755 | 2,397,111 | 2,028,620 | 1,214,018 |

- All 7 BED files PASS SHA-256; ONTZ BEDZ v2 is smaller than every generic competitor on every file (e.g. `hg001_calls.bed`: 1,045 B vs xz -9e 11,128 B, zstd -22 20,686 B, gzip -9 33,983 B; `trf`: 963,147 B vs xz -9e 1,377,528 B). Commands: `bgzip -dc file.bed.gz | {gzip -9 -c, bgzip -l 9 -c, bzip2 -9 -c, zstd -19 -T1 -c, zstd --ultra -22 -T1 -c, xz -9e -T1 -c}` (plain BED: `cat`); `./build/ontzip enc --codec bed --threads 4 file out` / `dec --threads 4 out -` (plain BED byte-exact; `.bed.gz` input stored decompressed, `dec` emits plain BED matching `gzip -dc`).

### FAST5, SLOW5 and BLOW5 (slow5tools 1.5.0, generic compressors, ONTZ F5Z2/F5Z3/B5Z2/B5Z3)

Generic compressors read the container file as-is; slow5tools `f2s` converts FAST5→BLOW5 and `view --to blow5` recompresses SLOW5/BLOW5 (verified by comparing `slow5tools view --to slow5` ASCII hashes against a reference `f2s -c none -s none` conversion; for `test1.slow5` the only difference is the `#slow5_version` header line 0.1.0→0.2.0, same byte length). slow5tools decode timing is `view --to slow5 out > /dev/null` (ASCII-SLOW5-bound; noted). Ratio vs source file bytes; MB/s on source file bytes; RSS enc/dec MiB.

#### `corpora/wave4/fast5/PAF27096_pass_d9de0dac_0.fast5` (149,411,680 B, 4,000 reads, VBZ filter)

| Codec / tool | Th | Bytes | Ratio | Enc MB/s | Enc CPU s | Dec MB/s | Dec CPU s | RSS enc/dec MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| gzip 487.40.2 `-9` | 1 | 99,742,954 | 1.50x | 50.6 | 2.96 | 1202.0 | 0.12 | 2.1 / 2.1 | PASS (sha256) |
| pigz 2.8 `-9 -p 8` | 8 | 99,755,970 | 1.50x | 365.3 | 3.33 | 988.2 | 0.21 | 8.9 / 2.1 | PASS (sha256) |
| bzip2 1.0.8 `-9` | 1 | 99,473,597 | 1.50x | 19.7 | 7.58 | 40.4 | 3.70 | 7.4 / 4.5 | PASS (sha256) |
| zstd 1.6.0 `-19 -T1` | 1 | 98,152,261 | 1.52x | 5.8 | 19.89 | 2576.1 | 0.08 | 234.5 / 13.3 | PASS (sha256) |
| xz 5.8.5 `-9e -T1` | 1 | 98,907,320 | 1.51x | 2.2 | 35.94 | 24.1 | 3.14 | 674.9 / 65.9 | PASS (sha256) |
| slow5tools 1.5.0 `f2s -c zstd -s ex-zd` (FAST5→BLOW5) | 4 | 97,463,774 | 1.53x | 82.1 | 0.98 | 12.5 | 49.26 | 44.7 / 705.1 | PASS (ascii-slow5 sha256) |
| slow5tools `f2s -c zstd -s svb-zd` | 4 | 97,491,274 | 1.53x | 79.9 | 0.98 | 12.8 | 47.18 | 44.8 / 726.6 | PASS (ascii-slow5 sha256) |
| slow5tools `f2s -c zlib -s svb-zd` | 4 | 103,360,059 | 1.45x | 31.9 | 3.80 | 12.2 | 49.94 | 44.4 / 837.4 | PASS (ascii-slow5 sha256) |
| **ONTZ F5Z2 4T** (`--codec fast5`) | 4 | 93,610,396 | 1.60x | 2.9 | 51.43 | 80.1 | 1.86 | 555.1 / 211.6 | PASS (sha256) |
| ONTZ F5Z3 4T (`--codec fast5-sf`, model_paf_fast5_fast64) conf | 4 | 92,943,292 | 1.61x | 0.6 | — | 2.9 | — | 550.0 / 324.6 | PASS (sha256) |

- **ONTZ F5Z2 93,610,396 B** (fresh 4T: 51.45 s enc / 1.86 s dec, 555/212 MiB) and **F5Z3 92,943,292 B** (conf) are smaller than every generic compressor on the FAST5 file (zstd -19 98,152,261 B is the smallest generic, xz -9e 98,907,320 B, bzip2 99,473,597 B) and smaller than slow5tools `f2s` BLOW5 outputs (97,463,774 B best), while decoding to the byte-exact FAST5 file. slow5tools `f2s` is far faster (1.8 s enc / 12 s ASCII-view decode) and reproduces `paf_zstd_svb.blow5` byte-for-byte (97,491,274 B) but outputs a different container (BLOW5), not FAST5.

#### `corpora/wave4/corpus/fast5_pass_pag25415_549.fast5` (3,232,511 B) and `fast5_pass_far58230_5533.fast5` (10,455,943 B)

| Codec / tool | Th | Bytes | Ratio | Enc MB/s | Enc CPU s | Dec MB/s | Dec CPU s | RSS enc/dec MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| pag: gzip -9 | 1 | 2,218,172 | 1.46x | 35.1 | 0.09 | 468.5 | 0.01 | 2.1 / 2.1 | PASS (sha256) |
| pag: pigz -9 -p 8 | 8 | 2,217,457 | 1.46x | 164.1 | 0.10 | 389.5 | 0.01 | 8.2 / 2.1 | PASS (sha256) |
| pag: bgzip -l 9 | 1 | 2,208,876 | 1.46x | 16.8 | 0.19 | 310.8 | 0.01 | 7.4 / 5.9 | PASS (sha256) |
| pag: bzip2 -9 | 1 | 2,181,170 | 1.48x | 20.5 | 0.16 | 44.4 | 0.07 | 7.4 / 4.5 | PASS (sha256) |
| pag: zstd -19 | 1 | 2,160,743 | 1.50x | 17.6 | 0.18 | 513.1 | 0.00 | 88.6 / 7.2 | PASS (sha256) |
| pag: zstd -22 | 1 | 2,161,327 | 1.50x | 6.5 | 0.49 | 521.4 | 0.00 | 712.7 / 7.2 | PASS (sha256) |
| pag: xz -9e | 1 | 2,154,640 | 1.50x | 8.2 | 0.39 | 49.5 | 0.06 | 94.2 / 5.0 | PASS (sha256) |
| pag: slow5tools f2s zstd/ex-zd | 4 | 1,944,233 | 1.66x | 48.4 | 0.03 | 14.9 | 0.89 | 12.3 / 20.7 | PASS (ascii-slow5 sha256) |
| pag: slow5tools f2s zstd/svb-zd | 4 | 2,001,192 | 1.62x | 67.8 | 0.03 | 13.6 | 1.04 | 12.7 / 20.7 | PASS (ascii-slow5 sha256) |
| pag: slow5tools f2s zlib/svb-zd | 4 | 2,019,356 | 1.60x | 33.1 | 0.08 | 14.8 | 0.77 | 13.1 / 20.6 | PASS (ascii-slow5 sha256) |
| pag: **ONTZ F5Z2 4T** | 4 | 2,000,864 | 1.62x | 3.4 | 0.96 | 79.0 | 0.04 | 123.4 / 17.8 | PASS (sha256) |
| pag: ONTZ F5Z3 4T | 4 | 2,000,864 | 1.62x | 2.4 | 2.33 | 76.1 | 0.04 | 133.7 / 17.8 | PASS (sha256) |
| far: gzip -9 | 1 | 7,047,138 | 1.48x | 30.2 | 0.35 | 1045.6 | 0.01 | 2.1 / 2.1 | PASS (sha256) |
| far: pigz -9 -p 8 | 8 | 7,042,045 | 1.48x | 161.4 | 0.37 | 864.1 | 0.01 | 9.0 / 2.1 | PASS (sha256) |
| far: bgzip -l 9 | 1 | 6,993,097 | 1.50x | 16.6 | 0.63 | 786.2 | 0.01 | 8.1 / 5.9 | PASS (sha256) |
| far: bzip2 -9 | 1 | 6,919,356 | 1.51x | 21.5 | 0.49 | 46.9 | 0.22 | 7.4 / 4.5 | PASS (sha256) |
| far: zstd -19 | 1 | 6,837,624 | 1.53x | 13.0 | 0.80 | 1149.0 | 0.01 | 100.1 / 12.3 | PASS (sha256) |
| far: zstd -22 | 1 | 6,838,175 | 1.53x | 5.5 | 1.90 | 1201.8 | 0.01 | 724.3 / 14.1 | PASS (sha256) |
| far: xz -9e | 1 | 6,797,820 | 1.54x | 7.4 | 1.41 | 100.9 | 0.10 | 156.3 / 11.9 | PASS (sha256) |
| far: slow5tools f2s zstd/ex-zd | 4 | 6,160,595 | 1.70x | 139.4 | 0.07 | 17.2 | 2.27 | 40.4 / 57.0 | PASS (ascii-slow5 sha256) |
| far: slow5tools f2s zstd/svb-zd | 4 | 6,233,487 | 1.68x | 101.7 | 0.07 | 15.2 | 3.09 | 35.8 / 61.5 | PASS (ascii-slow5 sha256) |
| far: slow5tools f2s zlib/svb-zd | 4 | 6,324,897 | 1.65x | 36.5 | 0.25 | 16.8 | 2.31 | 40.8 / 61.4 | PASS (ascii-slow5 sha256) |
| far: **ONTZ F5Z2 4T** | 4 | 6,459,859 | 1.62x | 5.7 | 1.83 | 88.9 | 0.11 | 201.8 / 50.9 | PASS (sha256) |
| far: ONTZ F5Z3 4T | 4 | 6,459,859 | 1.62x | 3.6 | 5.06 | 88.8 | 0.12 | 223.5 / 51.0 | PASS (sha256) |

- **pag / far FAST5:** slow5tools `f2s -c zstd -s ex-zd` (BLOW5 output) is the smallest row on both files: pag 1,944,233 B vs ONTZ F5Z2/F5Z3 2,000,864 B (+2.91% vs slow5tools) and xz -9e 2,154,640 B; far 6,160,595 B vs ONTZ 6,459,859 B (+4.86%) and xz -9e 6,797,820 B. ONTZ outputs a byte-exact FAST5 file; slow5tools outputs a BLOW5 container.

#### `corpora/wave4/slow5/test1.slow5` (20,281,193 B, ASCII SLOW5) and `corpora/wave4/corpus/example3.blow5` (706,116 B)

| Codec / tool | Th | Bytes | Ratio | Enc MB/s | Enc CPU s | Dec MB/s | Dec CPU s | RSS enc/dec MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| test1: gzip -9 | 1 | 6,405,857 | 3.17x | 7.5 | 2.71 | 863.0 | 0.02 | 2.1 / 2.1 | PASS (sha256) |
| test1: pigz -9 -p 8 | 8 | 6,408,068 | 3.16x | 54.4 | 2.89 | 719.2 | 0.03 | 7.2 / 2.1 | PASS (sha256) |
| test1: bgzip -l 9 | 1 | 6,182,815 | 3.28x | 14.6 | 1.39 | 917.7 | 0.02 | 7.9 / 5.9 | PASS (sha256) |
| test1: bzip2 -9 | 1 | 4,571,980 | 4.44x | 26.6 | 0.77 | 66.5 | 0.30 | 7.4 / 4.5 | PASS (sha256) |
| test1: zstd -19 | 1 | 5,587,043 | 3.63x | 3.2 | 6.37 | 970.4 | 0.02 | 108.2 / 12.3 | PASS (sha256) |
| test1: zstd -22 | 1 | 5,571,219 | 3.64x | 2.1 | 9.73 | 1084.6 | 0.02 | 732.2 / 23.4 | PASS (sha256) |
| test1: xz -9e | 1 | 5,016,420 | 4.04x | 1.7 | 12.02 | 95.9 | 0.21 | 201.1 / 21.2 | PASS (sha256) |
| test1: slow5tools `view --to blow5 -c zstd -s ex-zd` | 4 | 4,202,877 | 4.83x | 375.6 | 0.12 | 46.0 | 1.85 | 31.3 / 31.1 | PASS (ascii-slow5 sha256) |
| test1: slow5tools `view -c zstd -s svb-zd` | 4 | 4,285,564 | 4.73x | 415.6 | 0.12 | 44.1 | 2.16 | 35.3 / 33.5 | PASS (ascii-slow5 sha256) |
| test1: slow5tools `view -c zlib -s svb-zd` | 4 | 4,348,099 | 4.66x | 238.3 | 0.23 | 46.4 | 1.92 | 36.7 / 35.0 | PASS (ascii-slow5 sha256) |
| test1: **ONTZ B5Z2 4T** (`--codec slow5`) | 4 | 4,048,238 | 5.01x | 13.7 | 1.48 | 102.1 | 0.20 | 109.8 / 26.9 | PASS (sha256) |
| ex3: gzip -9 | 1 | 705,404 | 1.00x | 48.0 | 0.01 | 196.1 | 0.00 | 2.1 / 2.1 | PASS (sha256) |
| ex3: pigz -9 -p 8 | 8 | 705,399 | 1.00x | 89.4 | 0.02 | 160.5 | 0.00 | 5.0 / 2.1 | PASS (sha256) |
| ex3: bgzip -l 9 | 1 | 705,496 | 1.00x | 43.6 | 0.02 | 110.3 | 0.00 | 7.4 / 5.9 | PASS (sha256) |
| ex3: bzip2 -9 | 1 | 709,036 | 1.00x | 14.4 | 0.05 | 29.1 | 0.02 | 6.1 / 3.8 | PASS (sha256) |
| ex3: zstd -19 | 1 | 705,590 | 1.00x | 26.5 | 0.03 | 133.2 | 0.00 | 84.7 / 3.9 | PASS (sha256) |
| ex3: zstd -22 | 1 | 705,590 | 1.00x | 9.5 | 0.07 | 147.1 | 0.00 | 708.7 / 3.9 | PASS (sha256) |
| ex3: xz -9e | 1 | 706,060 | 1.00x | 14.1 | 0.05 | 108.6 | 0.01 | 72.4 / 2.6 | PASS (sha256) |
| ex3: slow5tools view zstd/ex-zd | 4 | 684,585 | 1.03x | 25.4 | 0.02 | 9.0 | 0.20 | 10.3 / 11.7 | PASS (ascii-slow5 sha256) |
| ex3: slow5tools view zstd/svb-zd | 4 | 684,831 | 1.03x | 34.8 | 0.02 | 11.0 | 0.11 | 13.8 / 11.2 | PASS (ascii-slow5 sha256) |
| ex3: slow5tools view zlib/svb-zd | 4 | 706,116 | 1.00x | 28.5 | 0.03 | 8.2 | 0.23 | 14.0 / 12.3 | PASS (ascii-slow5 sha256) |
| ex3: **ONTZ B5Z2 4T** (`--codec blow5`) | 4 | 657,742 | 1.07x | 3.7 | 0.19 | 16.9 | 0.04 | 79.9 / 12.9 | PASS (sha256) |


#### `corpora/wave4/slow5/paf_zstd_svb.blow5` (97,491,274 B)

| Codec / tool | Th | Bytes | Ratio | Enc MB/s | Enc CPU s | Dec MB/s | Dec CPU s | RSS enc/dec MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| paf: gzip -9 | 1 | 97,520,421 | 1.00x | 68.6 | 1.44 | 5104.3 | 0.02 | 2.1 / 2.1 | PASS (sha256) |
| paf: pigz -9 -p 8 | 8 | 97,520,486 | 1.00x | 480.3 | 1.63 | 2200.7 | 0.08 | 9.2 / 2.1 | PASS (sha256) |
| paf: bzip2 -9 | 1 | 97,924,129 | 1.00x | 14.9 | 6.53 | 34.1 | 2.86 | 7.4 / 4.5 | PASS (sha256) |
| paf: zstd -19 | 1 | 97,492,967 | 1.00x | 5.3 | 15.35 | 2039.6 | 0.05 | 240.4 / 13.1 | PASS (sha256) |
| paf: xz -9e | 1 | 97,495,864 | 1.00x | 4.4 | 22.23 | 703.4 | 0.14 | 671.4 / 65.9 | PASS (sha256) |
| paf: slow5tools view zstd/ex-zd | 4 | 97,463,774 | 1.00x | 507.0 | 0.50 | 8.7 | 41.56 | 187.2 / 708.4 | PASS (ascii-slow5 sha256) |
| paf: slow5tools view zstd/svb-zd | 4 | 97,491,274 | 1.00x | 472.8 | 0.52 | 7.7 | 56.34 | 196.0 / 735.0 | PASS (ascii-slow5 sha256) |
| paf: slow5tools view zlib/svb-zd | 4 | 103,360,059 | 0.94x | 87.6 | 3.50 | 7.9 | 54.06 | 216.7 / 841.0 | PASS (ascii-slow5 sha256) |
| paf: **ONTZ B5Z2 4T** (`--codec blow5`) | 4 | 92,604,020 | 1.05x | 2.2 | 44.16 | 56.8 | 1.71 | 424.6 / 134.0 | PASS (sha256) |
| paf: ONTZ B5Z3 4T (conf) | 4 | 91,908,126 | 1.06x | 0.7 | — | 2.9 | — | 402.7 / 270.1 | PASS (sha256) |


#### `corpora/wave4/corpus/uhr_rna004_20k.blow5` (719,411,836 B)

| Codec / tool | Th | Bytes | Ratio | Enc MB/s | Enc CPU s | Dec MB/s | Dec CPU s | RSS enc/dec MiB | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| uhr: gzip -9 | 1 | 719,628,861 | 1.00x | 70.0 | 10.21 | 8119.8 | 0.09 | 2.1 / 2.1 | PASS (sha256) |
| uhr: pigz -9 -p 8 | 8 | 719,629,041 | 1.00x | 511.5 | 11.63 | 2822.3 | 0.49 | 9.2 / 2.1 | PASS (sha256) |
| uhr: bzip2 -9 | 1 | 722,916,150 | 1.00x | 7.4 | 65.03 | 18.5 | 33.06 | 7.4 / 4.6 | PASS (sha256) |
| uhr: zstd -19 | 1 | 719,427,605 | 1.00x | 4.9 | 98.83 | 4638.4 | 0.26 | 275.3 / 13.0 | PASS (sha256) |
| uhr: xz -9e | 1 | 719,447,248 | 1.00x | 2.3 | 231.83 | 638.3 | 0.82 | 674.9 / 65.9 | PASS (sha256) |
| uhr: slow5tools view zstd/ex-zd | 4 | 697,617,910 | 1.03x | 558.4 | 4.11 | 11.3 | 252.82 | 355.8 / 1301.7 | PASS (ascii-slow5 sha256) |
| uhr: slow5tools view zstd/svb-zd | 4 | 714,740,307 | 1.01x | 451.0 | 4.22 | 11.9 | 235.61 | 470.9 / 1376.2 | PASS (ascii-slow5 sha256) |
| uhr: slow5tools view zlib/svb-zd | 4 | 719,411,836 | 1.00x | 104.5 | 22.28 | 11.4 | 249.77 | 482.1 / 1344.6 | PASS (ascii-slow5 sha256) |
| uhr: ONTZ B5Z2 4T (conf) | 4 | 655,761,223 | 1.10x | 0.8 | — | 6.9 | — | 854.9 / 172.5 | PASS (sha256) |
| uhr: ONTZ B5Z3 4T (conf) | 4 | 644,903,446 | 1.12x | 0.6 | — | 2.1 | — | 963.0 / 429.3 | PASS (sha256) |

- **test1.slow5:** ONTZ B5Z2 4,048,238 B = -19.30% vs xz -9e (5,016,420 B) and -3.68% vs slow5tools zstd/ex-zd (4,202,877 B).
- **example3.blow5:** ONTZ B5Z2 657,742 B = -6.78% vs zstd -19 (705,590 B) and -3.92% vs slow5tools (684,585 B).
- **paf_zstd_svb.blow5:** ONTZ B5Z3 91,908,126 B (conf) / B5Z2 fresh 92,604,020 B vs slow5tools zstd/ex-zd 97,463,774 B, zstd -19 97,492,967 B (zstd -19 adds 1,693 B to this already zstd/SVB-compressed BLOW5). slow5tools `view -c zstd -s svb-zd` reproduces the input file byte-for-byte (97,491,274 B); B5Z3 saves 5.73% vs the BLOW5 file and 5.70% vs slow5tools.
- **uhr_rna004_20k.blow5:** ONTZ B5Z3 644,903,446 B (conf, 0.63/2.08 MB/s 4T, 963/429 MiB) / B5Z2 655,761,223 B (conf, 0.84/6.94 MB/s) vs best competitor slow5tools `view -c zstd -s ex-zd` 697,617,910 B (-7.56% vs slow5tools, -10.36% vs the input file). Generic gzip/bzip2/zstd/xz cannot compress this already-VBZ-compressed BLOW5 (gzip -9 719,628,861 B is 0.03% larger than input; xz 719,447,248 B, bzip2 722,916,150 B). slow5tools recompression is fast (1.3–6.9 s enc) but leaves 697–719 MB; ONTZ B5Z3 saves 52.7 MB (7.6%) vs slow5tools and 74.5 MB vs the file, at 0.63 MB/s enc / 2.08 MB/s dec (conf).

### ONTC corpus archive — 16 manifest members (2,600,545,666 B raw input)

Manifest: `experiments/ontc-v3/manifest.tsv` (16 members, 3 refs; same files as Wave 7C/8D). ONTZ ONTC v2 archive on the final build (H2g reproduction on `79bc926c…`, 2026-12-31): **1,588,552,216 B** sha256 `41e44ef4c367e4e01fd233cacf56c720fee0c07359d7a07369632b6af9d70357` (174,357 chunks, 212 blocks; BAMZ v6 members), create `build/ontzip corpus create experiments/ontc-v3/manifest.tsv <out> --threads 12`: **2,182.70 s real / 4,159.46 s user / 39.27 s sys**, max RSS 2,078,326,784 B (1.94 GiB); H2g did not re-run the full `corpus verify` on this archive (Wave 7C verified 16/16; Wave 8D verified 16/16 on the v2 writer with BAMZ v5; H2f re-ran the Wave 7A 3-member archive verify OK 3/3). **Wave 9C did not rebuild the archive** (36-minute create); the H2f reproduction on `fd59bc10…` gave the identical size/sha (2,828.46 s real / 4,330.75 s user / 24.57 s sys, max RSS 2,013,151,232 B).

Archive-level competitors over the exact same 16 files (`tar -cf - -T <16 member paths>` piped to each compressor, 2,600,545,666 input bytes; fresh Wave 9C):

| Archive / codec | Th | Bytes | vs raw input | vs ONTC | Enc wall s | Enc CPU s | Max RSS MiB |
|---|---:|---:|---:|---:|---:|---:|---:|
| **ONTZ ONTC v2 archive** (H2g, `--threads 12`) | 12 | **1,588,552,216** | -38.91% | — | 2,182.70 | 4,159.46 | 1,982.1 |
| tar + gzip -9 (1T) | 1/4 | 2,359,151,303 | -9.28% | -32.66% | 278.63 | 201.04 | 2.5 |
| tar + pigz -9 -p 4 | 1/4 | 2,359,217,918 | -9.28% | -32.67% | 109.72 | 213.00 | 5.9 |
| tar + zstd -19 -T4 | 1/4 | 2,342,583,675 | -9.92% | -32.19% | 318.34 | 729.85 | 742.1 |
| tar + xz -9e -T4 | 1/4 | 2,340,288,064 | -10.01% | -32.12% | 537.38 | 1167.52 | 4981.3 |

Per-file best passing competitor measured in Wave 9C on each member's payload (lossless round-trip verified; for BAM/CRAM members CRAM v3.1 L9 or raw-stream xz/zstd on the decompressed BAM stream, for FAST5→BLOW5 slow5tools f2s, for BLOW5 slow5tools view; the ONTC archive was verified byte-exact on the original 16 files in Wave 7C/8D):

| Member | Input B | Best competitor (tool) | Competitor B | ONTZ member codec (reference B) |
|---|---:|---|---:|---|
| chr20.fna | 65,518,244 | xz -9e | 15,418,184 | ref/FASTA recipe |
| demo.fasta | 238,627,688 | xz -9e | 56,575,184 | ref/FASTA recipe (shares with chr20) |
| tb_nc000962.3.fasta | 4,474,618 | xz -9e | 1,175,000 | ref/FASTA recipe |
| demo.bam | 69,977,139 | xz -9e on raw BAM stream | 45,048,384 | BAMZ v6 `bam2` 30,126,526 (conf) |
| demo_normal.bam | 90,012,452 | CRAM v3.1 L9 | 48,047,386 | BAMZ v6 `bam2` 41,563,780 (conf) |
| demo_tumor.bam | 207,601,904 | CRAM v3.1 L9 8T | 109,797,818 | BAMZ v6 `bam2` 91,470,017 (conf) |
| giab_hg001_happy.vcf.gz | 102,304,634 | xz -9e | 56,619,740 | VCF4 20,601,834 (fresh) |
| hg002_sup_wf_sv.vcf.gz | 44,040,868 | xz -9e | 24,333,120 | VCF4 20,639,970 (fresh) |
| hg002_sv_tier1_v0.6.vcf.gz | 25,738,211 | xz -9e | 14,598,048 | VCF4 10,469,194 (fresh) |
| chrom_acc_pba15156_pileup_A0.bed.gz | 55,948,955 | xz -9e on raw BED | 29,643,984 | BEDZ v2 7,134,583 (fresh) |
| zymo_gut_200k.fastq.gz | 284,634,034 | CoLoRd 4T | 183,765,563 | FQZ9 model 155,630,021 (Wave 6E; FQZ10 155,009,073 conf) |
| plasmid_basecalls.fastq | 15,383,355 | SPRING 1T | 3,636,224 | FQZ4 v2 64M 3,658,610 (fresh) |
| plasmid_556.pod5 | 556,222,416 | bzip2 -9 on raw samples | 552,311,787 | SF fast64 502,486,508 (conf) |
| uhr_rna004_20k.blow5 | 719,411,836 | slow5tools view zstd/ex-zd | 697,617,910 | B5Z3 644,903,446 (conf) |
| fast5_pass_far58230_5533.fast5 | 10,455,943 | slow5tools f2s zstd/ex-zd | 6,160,595 | F5Z2/F5Z3 6,459,859 (fresh) |
| demo_tumor.v31.cram | 110,193,369 | CRAM v3.1 L9 re-encode | 109,816,542 | CRR1 recipe referencing demo_tumor.bam (Wave 7C; 465,311 B) |
| **Sum of best per-file competitors** | **2,600,545,666** | | **1,954,565,469** | ONTC archive **1,588,552,216** (-18.73% vs per-file sum) |

- **ONTZ ONTC v2 archive 1,588,552,216 B is -32.66% vs tar+gzip -9 (2,359,151,303 B), -32.19% vs tar+zstd -19 -T4 (2,342,583,675 B), -32.12% vs tar+xz -9e -T4 (2,340,288,064 B) and -18.73% vs the sum of best per-file competitors (1,954,565,469 B).** It wins through cross-member recipes (FASTA refs shared; BAM/VCF/BED/CRAM recipes) and block-level zstd-19/LZMA choice; tar+xz -9e -T4 costs 1,167.5 s CPU and 4.86 GiB RSS to produce 2.34 GB, while ONTC create took 4,330.75 s CPU / 1.87 GiB RSS to produce 1.59 GB. tar+zstd -19 -T4 reproduces the Wave 6E documented 2,342,583,675 B exactly.
- tar rows were measured at load ~17–34 (concurrent with the heavy shard suite); tar+xz -9e -T4 is 4-thread xz (`-T4`), pigz is `-p 4`; gzip is 1T. Wall times inflated by load; CPU s and bytes are the reliable figures.

### Not installed / failures and rejected baselines (Wave 9C)

- **Genozip — not installed.** Commercial, not open source: the upstream README states the
  source is not public and modification/forking is prohibited; free for students with
  registration; no Homebrew formula (`brew search genozip` / formula lookup found none).
  Not measured; no Genozip row is claimed.
- **FQZcomp v4.6 — built from source, partial failure.** The upstream source needed a build
  patch on this host: removed `-msse2` (arm64), compiled with `-std=gnu++98`, and raised
  `QMAX` 64→128 because ONT qualities span 34..123 (`fqzcomp-qmax128`). It round-trips
  zymo_gut_200k (`202,400,446 B`, PASS) but **FAILS on any corpus containing a read longer
  than 65,535 bp** because read lengths are stored in 16 bits:
  - `gm24631_271.fastq.gz`: 202/3,886 reads >65,535 bp; encode exits 0 with 84,842,587 B,
    decode emits 0 B (checksum failure) — FAIL.
  - `bact_16s_barcode05.fastq`: 1/334,571 reads (66,189 bp); encode 326,047,729 B, decode
    219,954,660 B vs 1,039,248,644 B expected (SHA mismatch) — FAIL.
  - `plasmid_basecalls.fastq`: 26/203 reads >65,535 bp (max 686,205 bp); encode 3,707,614 B,
    decode "Mismatching checksums. Aborting." 0 B — FAIL.
  FQZcomp is therefore not a usable lossless ONT FASTQ baseline; its only passing result
  (zymo) is still 10.1% larger than CoLoRd.
- **SPRING on `zymo_gut_200k.fastq.gz` — lossless violation, FAIL.** Encode exits 0 with
  207,489,536 B; decode emits 711,755,334 B vs 711,760,223 B, SHA-256 `3f8df98b…` vs
  `4fb5bda6…`; 38,118/200,000 header lines are corrupted (`hac@v4.2.0` → `hac2v4.2.0` etc.,
  internal `@` in headers). SPRING passes on gm and 16S (no internal `@`).
- **CoLoRd on `plasmid_basecalls.fastq` — crash, FAIL.** `colord-arm64 compress-ont -q org
  -p memory -t 4` segfaults (exit 139, 1.15 s, 326 MiB) on this file (203 reads, 7 bp–686,205
  bp, qualities 34..83). Not usable there; SPRING passes (3,636,224 B).
- **ONTZ on `hg002_paw71238_10.pod5`** is a verbatim fallback, not SCM3 compression (see the
  POD5 section); FLAC -8 474,217,583 B beats ONTZ 480,002,959 B on that file.
- **bgzip vs gzip on raw signal**: `bgzip -l 9` (84,730,503 B) is 1.3% smaller than
  gzip -9 (85,876,641 B) on raw int16; both are 43.0–44.9% larger than FLAC -8 (59,259,707 B).
- **zstd level 22 requires `--ultra`**; without it zstd clamps to 19 and emits the level-19
  stream. All zstd -22 rows here used `--ultra -22 -T1`.
- **gzip MTIME**: Apple gzip writes the current time into the gzip header when stdin is a
  pipe, so compressed SHA-256 is non-deterministic; sizes and decoded SHA-256 are
  deterministic.

### Reproduce

Harness: a Python driver runs each encoder/decoder under `/bin/bash -c` with `os.wait4`
(per-child `ru_maxrss`, wall/user/sys, loadavg), appends a JSONL record per job, verifies
decoded length + SHA-256 (`dec | tee >(wc -c) | shasum -a 256`), and supports parent-memory
feeding for raw ONTR/POD5 streams. Scratch scripts (not committed, kept outside the
repository): `bench9c.py`, `make_jobs.py`, `make_fed.py`, `make_extra.py`, `run_shards.py`,
`special_vbz.sh`, `special_slow5.py`, `special_tabix.sh`, `special_ontc_tar.sh`.

```bash
# environment
export PATH="$HOME/.homebrew/bin:$HOME/.local/ontzip-tools/bin:$PATH"
export HDF5_PLUGIN_PATH="$HOME/.local/ontzip-venv/lib/python3.14/site-packages/vbz_h5py_plugin/lib"

# ONTZ reference build + gates
blood check && blood lint && blood test --timeout 120
blood build -o build/ontzip     # 11,466,707 B sha256 79bc926c96013c6b2b798130f5afe29ff93797ea23d333d85fe9f49b2db628bd
./build/ontzip selftest         # 34/34
make linux                      # 11,817,248 B sha256 4d847616…
python3 tools/legacy_conformance.py --bin build/ontzip   # 50/50

# signal (raw int16 in memory from corpora/signal_subset.ontr)
flac -8 --force-raw-format --endian=little --sign=signed --channels=1 --bps=16 --sample-rate=5000 -c -
zstd -19 -T1 -c   / zstd --ultra -22 -T1 -c   / xz -9e -T1 -c   / bzip2 -9 -c
bgzip -l 9 -c     / gzip -9 -c                / pigz -9 -p 8 -c
./build/ontzip enc --codec signal-fst2 --block-size 8M --threads 4 corpora/signal_subset.ontr out.ontz
./build/ontzip dec --threads 4 out.ontz - | shasum -a 256

# POD5 raw int16 extracted in memory from corpora/wave2/plasmid_556.pod5 / chrom_acc_576.pod5
# (same encoders as signal; VBZ via pod5.vbz_compress_signal; ONTZ --codec pod5 [--signal-mode fst2|speed])

# FASTQ
spring-arm64 -c -i corpora/gm24631_271.fastq.gz -o out.spring -g -l -t 1 -w work
colord-arm64 compress-ont -q org -p memory -t 4 corpora/gm24631_271.fastq.gz out.colord
gzip -dc corpora/gm24631_271.fastq.gz | fqzcomp-qmax128 -s5 -q3 > out.fqz
gzip -dc corpora/gm24631_271.fastq.gz | xz -9e -T1 -c | wc -c
./build/ontzip enc --codec fastq --block-size 8M --threads 4 - out.ontz   # FQZ1
./build/ontzip enc --codec fastq --block-size 64M --threads 4 - out.ontz  # FQZ4 v2
./build/ontzip enc --codec fastq-nn --threads 4 - out.ontz                # FQZ10

# BAM / CRAM
samtools view -C -T corpora/wave2/chr20.fna -O cram,version=3.1,level=9 -@ 0 -o out.cram corpora/wave2/demo_tumor.bam
samtools view --no-PG -b -O bam,level=9 -@ 0 -o out.bam corpora/wave2/demo_tumor.bam
./build/ontzip enc --codec bam2 --ref corpora/wave2/chr20.fna --threads 4 corpora/wave2/demo_tumor.bam out.ontz

# VCF / tabix
bgzip -dc corpora/wave2/giab_hg001_happy.vcf.gz | xz -9e -T1 -c | wc -c
tabix -f -p vcf corpora/wave2/giab_hg001_happy.vcf.gz
tabix corpora/wave2/giab_hg001_happy.vcf.gz chr20:1000000-2000000 | wc -c
./build/ontzip enc --codec vcf --threads 4 corpora/wave2/giab_hg001_happy.vcf.gz out.ontz

# BED
./build/ontzip enc --codec bed --threads 4 corpora/wave4/bed/giab_hg001_happy.bed out.ontz

# FAST5 / SLOW5 / BLOW5
slow5tools f2s -c zstd -s ex-zd -p 4 -o out.blow5 corpora/wave4/fast5/PAF27096_pass_d9de0dac_0.fast5
slow5tools view --to blow5 -c zstd -s ex-zd -t 4 -o out.blow5 corpora/wave4/corpus/uhr_rna004_20k.blow5
slow5tools view --to slow5 out.blow5 | shasum -a 256    # vs reference f2s -c none -s none view
./build/ontzip enc --codec fast5 --threads 4 corpora/wave4/fast5/PAF27096_pass_d9de0dac_0.fast5 out.ontz
./build/ontzip enc --codec blow5-sf --model models/model_uhr_fast64.sfm --sf-lr 0.003 --sf-bias-mode 15 --threads 4 corpora/wave4/corpus/uhr_rna004_20k.blow5 out.ontz

# ONTC archive (H2f reproduction)
./build/ontzip corpus create experiments/ontc-v3/manifest.tsv out.ontc --threads 12
tar -cf - -T <(cut -f1 experiments/ontc-v3/manifest.tsv) | xz -9e -T4 -c | wc -c
```

### Caveats

- **Load-dependent timings.** The host is shared with other crew work. Fast suites ran at
  load ~3–5; heavy zstd/xz/bzip2 rows ran in concurrent shards (load ~10–30); the ONTZ
  conformance rows are from the H2f 5-queue run. Wall times and MB/s are indicative; CPU
  seconds vary when macOS schedules a job on an E-core. Byte counts, ratios, bits/unit and
  round-trips are deterministic.
- **Different input bases.** POD5 tables state both bases explicitly: ONTZ encodes the POD5
  file; FLAC/VBZ/zstd/xz/bzip2/gzip encode the raw int16 sample stream. BAM tables use the
  raw decompressed BAM stream as the common basis for ratio and MB/s, with distributed-BAM
  percentages in the notes; container rows (BGZF/CRAM) can be compared byte-for-byte with
  BAMZ/ONTZ rows because they store the same reads. FAST5/BLOW5/SLOW5 tables use the source
  container file bytes; slow5tools `f2s` outputs a BLOW5 container, not a FAST5 file.
- **ONTZ container semantics.** ONTZ POD5 decodes to the byte-exact original `.pod5` file;
  BAMZ decodes to the raw uncompressed BAM stream; native CRAM decodes to SAM; BED `.bed.gz`
  input is stored decompressed and decodes to plain BED (logical lossless, matching
  `gzip -dc`), while plain BED is byte-exact. ONTZ ONTC archive is byte-exact on all 16
  member files (verified on Wave 7C/8D; H2f and H2g re-reproduced the archive size/sha, H2f
  verified the 3-member joint archive, but neither re-ran the 16-member verify).
- **Conformance timings.** ONTZ rows marked `conf` are H2f conformance runs on `fd59bc10…`
  and H2g rows on `79bc926c…` (identical sizes) measured with 5 concurrent queues (+ archive
  create); their MB/s and RSS are pessimistic. Every ONTZ size re-measured fresh in Wave 9C
  matched the conformance value exactly.
- **BGZF re-encode** uses `samtools view --no-PG` so the decoded raw BAM stream equals
  `bgzip -dc` of the distributed BAM; without `--no-PG` samtools adds a `@PG` header line
  (raw stream +201 B, compressed +~100 B). CRAM re-encode from CRAM adds a `@PG` line too
  (+88 B vs encoding from BAM).
- **FLAC sample rate** is STREAMINFO metadata only; 5000 Hz used per maintainer directive.
- **zstd -22** requires `--ultra`; without it zstd clamps to 19.
- **gzip MTIME** makes compressed SHA-256 non-deterministic when stdin is a pipe; size and
  decoded SHA-256 are deterministic.
- **CoLoRd** lossless quality is `-q org`; the default `-q 4-avg` is lossy and was not used.
- **SPRING** is not lossless on zymo headers; **FQZcomp v4.6** fails on any read >65,535 bp;
  **CoLoRd** crashes on plasmid_basecalls; **Genozip** is commercial and was not installed.
- **Old snapshot:** the 2026-12-26 tables at the end of this file are retained as historical
  provenance; where Wave 9C changed a number (e.g. CoLoRd zymo 183,765,563 vs 183,765,606,
  16S 310,677,608 vs 310,677,652, BGZF/CRAM rows with `--no-PG`/fresh htslib, ONTZ BAMZ v6
  vs older BAMZ rows), the Wave 9C section above is authoritative.

## Historical snapshot (2026-12-26, Blood v0.0.23) — retained for provenance

> Superseded by the Wave 9C section above for all competitor numbers (measured 2026-12-31 on
> build `fd59bc10…`; H2g re-verified the same sizes on the final build `79bc926c…`). This
> snapshot is the 2026-12-26 publication, kept as historical record with
> one value updated where Wave 9C re-measured the same tool on the same file: the CoLoRd 4T gm
> FASTQ row below is 90,024,164 B (was 90,024,198 B); the 8T row (90,024,196 B) is historical and
> was not re-run. The aligned-reads paragraph describes Wave 2 BAM/CRAM measurements and the older
> BAMZ v2 codec; see the Wave 9C BAM section above and `docs/BENCHMARKS.md` for current numbers.

Generated: 2026-12-26 (UTC) by the bench thread.
Machine: macOS arm64 (Apple M4 Pro), 12 cores, 24 GiB RAM, shared with concurrent benchmark runs.
Raw data: `experiments/bench/results.json` (entries with `category: "specialized"`); rendered in `leaderboard.md`.

## Scope and methodology

- **Signal corpus**: raw int16 little-endian samples extracted in memory from `corpora/signal_subset.ontr`:
  138,195,036 B, 69,097,518 samples, 242 reads, SHA-256 `af9c243542625103cd5b18e42ed7dceef671927d3b948b16b3525f00e2483589`.
  No decompressed corpus was written to disk; the harness feeds the raw sample bytes to each encoder on stdin.
- **FASTQ corpus**: `corpora/gm24631_271.fastq.gz` — 246,637,171 raw B, 3,886 records, 123,012,560 bases,
  SHA-256 `417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74`.
  bgzip/gzip/zstd receive raw FASTQ bytes in memory via stdin; CoLoRd and SPRING read the gzipped corpus file directly
  (`-g` / gz input path) and write compressed archives to temp files; decoders stream to `/dev/null` or a FIFO
  for SHA-256 verification. No decompressed FASTQ was written to disk.
- **Round-trip**: `PASS (sha256)` means the harness independently checked decoded SHA-256 == raw SHA-256 and byte-exact
  length (and for pipe entries, byte-exact equality). CoLoRd/SPRING stream entries use a separate verification decode
  pass hashing stdout/FIFO output.
- **Wall times are inflated by concurrent benchmark load** (loadavg 30–288 during these runs). CPU time (user+sys) and byte
  counts are the reliable figures; each run records `loadavg_start`/`loadavg_end` in `results.json`.
- **RSS** is per-child `wait4` `ru_maxrss` (macOS bytes → MiB), max of encoder/decoder where shown.
- **Versions**: FLAC 1.5.0, zstd CLI 1.6.0, BGZF/htslib 1.25, Apple gzip 487.40.2, CoLoRd 1.2.1 (arm64 source build),
  SPRING (arm64 source build).

## Signal — raw int16 samples (138,195,036 B, 69,097,518 samples)

| Codec | Bytes | B/sample | bits/sample | Ratio | Enc MB/s (wall) | Enc CPU s | Dec MB/s (wall) | Dec CPU s | Enc RSS | Dec RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| FLAC 1.5.0 `-8` | 59,259,707 | 0.8576 | 6.8610 | 2.33x | 31.4 | 1.47 | 185.4 | 0.33 | 2.66 MiB | 2.39 MiB | PASS (sha256) |
| zstd 1.6.0 `-3 -T1` | 81,450,369 | 1.1788 | 9.4302 | 1.70x | 53.6 | 0.89 | 331.7 | 0.21 | 45.23 MiB | 7.23 MiB | PASS (sha256) |
| zstd 1.6.0 `-19 -T1` | 72,118,275 | 1.0437 | 8.3497 | 1.92x | 1.2 | 85.75 | 693.5 | 0.23 | 224.31 MiB | 12.48 MiB | PASS (sha256) |
| zstd 1.6.0 `--ultra -22 -T1` | 71,042,005 | 1.0281 | 8.2251 | 1.95x | 0.2 | 177.08 | 445.7 | 0.29 | 840.61 MiB | 133.14 MiB | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` | 84,730,503 | 1.2262 | 9.8100 | 1.63x | 7.3 | 6.18 | 247.3 | 0.22 | 7.62 MiB | 5.97 MiB | PASS (sha256) |
| gzip 487.40.2 `-9` | 85,876,641 | 1.2428 | 9.9427 | 1.61x | 6.6 | 6.05 | 234.4 | 0.28 | 1.41 MiB | 1.22 MiB | PASS (sha256) |

Exact commands (harness `tools/bench.sh run --corpus signal_raw --threads 1 --category specialized`):

```bash
# FLAC -8 (lossless; sample rate 5000 per maintainer directive; stored only in STREAMINFO)
flac -8 --force-raw-format --endian=little --sign=signed --channels=1 --bps=16 --sample-rate=5000 -c -
flac -d --force-raw-format --endian=little --sign=signed -c -

# zstd on raw int16 (note --ultra is required for level 22; without it zstd silently clamps to 19)
zstd -3 -T1 -c -                 / zstd -d -c -
zstd -19 -T1 -c -                / zstd -d -c -
zstd --ultra -22 -T1 -c -        / zstd -d -c -

# BGZF and gzip
bgzip -l 9 -c                    / bgzip -d -c
gzip -9 -c                       / gzip -d -c
```

Notes:
- FLAC writes no MD5 when encoding to stdout (`WARNING, cannot write back MD5 sum when encoding to stdout`); the
  harness still verified byte-exact round-trip. Sample rate 4000 vs 5000 changes only STREAMINFO, not size
  (both 59,259,707 B); the recorded entry uses 5000.
- zstd `-22` without `--ultra` prints `Warning : compression level higher than max, reduced to 19` and emits the
  level-19 stream (72,118,275 B). The corrected `--ultra -22` entry is 71,042,005 B.
- Compressed SHA-256 (independent verification): FLAC `d1cc8421d4d1b651c1e8788f44407c0bacdee790d6dde806e93d15053cc29b81`;
  zstd-19 `c069c3d9e78f07bb5985a659cb14cb3b8b9997aaabe70cfcdd29bec903351aea`;
  zstd-22 `b963f8847b7bec3a7d2e7147c2af9b6f67b443f0b28927fc4bf3227ada94a586`.
- Comparison: VBZ baseline 59,830,803 B (0.8659 B/sample, 6.927 bits/sample). FLAC -8 is 571,096 B (0.95%) smaller
  than VBZ. ONTZ signal max 64M (SCM3) is 56,092,001 B (3,167,706 B / 5.35% smaller than FLAC -8); SF v3 is
  9.90% below FLAC -8 on plasmid (498,773,529 B) and 6.06% below on ONTR (55,669,815 B); signal-speed 8M is
  57,364,988 B (3.2% smaller); auto 8M is 56,818,260 B (4.1% smaller); signal-rice 8M is 58,399,679 B (1.45% smaller).
  Historical SCM1 64M was 56,113,986 B (5.3% smaller). zstd -22 raw int16 is 19.9% larger than FLAC -8; BGZF/gzip are ~43% larger.

## FASTQ — `corpora/gm24631_271.fastq.gz` (246,637,171 raw B, 123,012,560 bases)

| Codec | Threads | Bytes | B/base | bits/base | Ratio | Enc MB/s (wall) | Enc CPU s | Dec MB/s (wall) | Dec CPU s | Enc RSS | Dec RSS | Round-trip |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| SPRING arm64 `-c -l -g` (lossless) | 1 | 85,078,528 | 0.6916 | 5.5330 | 2.90x | 3.3 | 22.69 | 4.2 | 23.34 | 590.98 MiB | 591.20 MiB | PASS (sha256) |
| CoLoRd 1.2.1 `-q org -p memory` | 4 | 90,024,164 | 0.7318 | 5.8546 | 2.74x | 0.6 | 127.10 | 3.1 | 14.06 | 219.73 MiB | 347.58 MiB | PASS (sha256) |
| CoLoRd 1.2.1 `-q org -p memory` | 8 | 90,024,196 | 0.7318 | 5.8546 | 2.74x | 1.0 | 129.91 | 5.4 | 13.81 | 242.12 MiB | 347.73 MiB | PASS (sha256) |
| BGZF 1.25 `bgzip -l 9` | 1 | 101,482,702 | 0.8250 | 6.5998 | 2.43x | 11.8 | 20.75 | 462.4 | 0.34 | 8.41 MiB | 5.98 MiB | PASS (sha256) |

Exact commands (harness `tools/bench.sh stream --corpus fastq --category specialized`):

```bash
# SPRING (lossless default; -l long-read mode; -g gzipped input; -w temp work dir)
spring -c -i corpora/gm24631_271.fastq.gz -o archive.spring -g -l -t 1 -w /tmp/ontzip-tools/spring-work
spring -d -i archive.spring -o <out> -w /tmp/ontzip-tools/spring-work
# harness decoder wrapper maps out=/dev/null for measurement and out=- to a FIFO -> stdout for SHA-256 verification

# CoLoRd (lossless quality -q org; -p memory default priority; input gz path; decoder streams to FIFO/stdout)
colord compress-ont -q org -p memory -t {4,8} corpora/gm24631_271.fastq.gz archive.colord
colord decompress archive.colord <out>

# BGZF
bgzip -l 9 -c                     / bgzip -d -c
```

Notes:
- **SPRING** is the strongest specialized FASTQ baseline measured: 85,078,528 B (5.5330 bits/base, 0.6916 B/base,
  2.90x vs raw), matching the independent verification thread's 1T measurement exactly. Independent verification
  reported enc CPU 24.87 s (wall 214.22 s), dec CPU 35.88 s (wall 340.60 s), RSS 337.88/355.16 MiB, compressed SHA-256
  `869dec63dfaf74d6580cc23000217016b31df4ed7547a8d1af3391f00a056d9f`. Our harness stream run measured the same bytes
  and PASS SHA-256, with enc CPU 22.69 s / dec CPU 23.34 s and RSS 590.98/591.20 MiB; RSS differs between the two
  measurement setups (likely decoder output mode: our measurement decodes raw FASTQ to /dev/null, verification decodes
  gzipped FASTQ to a temp file). Report both; bytes/ratio/round-trip agree.
- **CoLoRd** lossless quality requires `-q org`; its default `-q 4-avg` is lossy quality binning and is not a fair
  lossless baseline. Our 4T/8T runs used `-p memory`; independent verification's 1T run used default `-p balanced`
  and measured 90,024,178 B (18 B smaller: Info 243 vs 261 B and DNA 27,660,951 vs 27,660,953 B; Quality/Header/Meta
  identical; ratio identical 5.8546 bits/base). Compressed SHA-256 (verification): `534ea8c57161ce8bf23850ca3148c2fee38bd6f509bc7df539b2008520c26869`.
  CoLoRd uses multiple threads internally even at `-t 1` (enc CPU > wall).
- **BGZF** `-l 9` is 101,482,702 B (compressed SHA-256 `89bec1f91a675cbd96ae1580a2477a69c2b646ad75fc7fac0300fa0c9c7f1048`),
  worse than zstd -22 (96,890,094 B) and gzip -9 (111,431,629 B is larger; BGZF is smaller than gzip -9).
- **Context**: existing FASTQ baselines are zstd -22 96,890,094 B, zstd -19 98,851,859 B, gzip -9 111,431,629 B,
  columnar-zstd-19 94,117,881 B. ONTZ default 8M FQZ1 is 87,700,166 B (+3.1% vs SPRING, but 424 MB/s / 26.5 MiB RSS);
  FQZ10 is 76,417,107 B (-10.18% vs SPRING, current best; FQZ9 77,103,847 B historical, -9.37%); FQZ4 v2 64M is 85,626,905 B (+0.64% vs SPRING); FQZ4 (cm)
  is 81,940,062 B CLI (fq-cm experiment 81,940,054 B; -3.7% vs SPRING; historical/decode-only); FQZ3 single-block is 84,083,787 B
  CLI (fq-overlap experiment 84,083,779 B; -1.2% vs SPRING); FQZ3 64M is 85,036,759 B; fq-compete is 85,225,679 B.
  SPRING 85,078,528 B is the strongest specialized baseline; FQZ9 beats it by 7,974,681 B (9.37%); historical fq-cm beat it by 3,138,474 B (3.7%). CoLoRd 90,024,196 B
  is 5.8% larger than SPRING.
- **Aligned reads (BAM/CRAM)**: measured in Wave 2 (2026-12-27) on `corpora/wave2/demo_tumor.bam`,
  `demo_normal.bam` and `demo.bam` with `samtools 1.25` — CRAM v3.1 level 9 is the strongest aligned
  baseline (109,816,467 / 48,047,252 / 53,724,957 B; 47.1% / 46.6% / 23.2% smaller than the distributed
  BAMs), CRAM v3.1 default 110,211,169 / 48,205,626 / 53,936,768 B, BGZF level 9 197,811,852 /
  85,915,615 / 66,487,515 B. ONTZ now has two native BAM codecs: `--codec bam` (BAMZ v1 rANS fast path,
  109,754,801 / 48,523,856 / 38,859,980 B with `--ref`, decode 222 MB/s 1T / 570 MB/s 4T) and
  `--codec bam2` (BAMZ v2 learned quality model, 96,243,396 / 43,297,186 / 35,435,672 B with `--ref`,
  -12.67% / -10.18% / -34.30% vs CRAM v3.1 level 9, ~1.4 MB/s 4T). Full tables and commands:
  `docs/benchmarks/wave2_baselines.md` and `docs/BENCHMARKS.md`.

## Independent verification cross-check

The verification thread independently re-ran the specialized baselines (see
`docs/reports/verification.md` and
`docs/benchmarks/specialized_results.json`). Byte counts match exactly for FLAC -8 (59,259,707), zstd -19
(72,118,275), zstd --ultra -22 (71,042,005), BGZF -9 FASTQ (101,482,702), gzip -9 FASTQ (111,431,629), zstd --ultra -22
FASTQ (96,890,094), and SPRING 1T (85,078,528). CoLoRd differs by 18–20 B due to priority metadata/thread-dependent DNA
stream (same ratio 5.8546 bits/base). gzip compressed SHA differs only because Apple gzip writes current time into the
gzip MTIME header when stdin is a pipe; size and decoded SHA-256 match.

## Build provenance and arm64 portability patches

Both specialized tools were built from source on this arm64 host; the prebuilt x86_64 CoLoRd binary in
`/tmp/ontzip-tools/bin/colord` hung in state `U` (no Rosetta) and was not used.

- **CoLoRd 1.2.1** (commit `25b2860`), clang 21 + libomp, system zlib/bz2:
  - arm64 compatibility headers for `_mm_prefetch` (`mmintrin.h`/`xmmintrin.h` stubs using `__builtin_prefetch`);
  - `libdivide.h` `operator==` fix (`other.div.denom` instead of `other.denom`);
  - KMC `defs.h`: `<ext/algorithm>` → `<algorithm>`, `std::copy_n`;
  - KMC `cpu_info.cpp`: arm64 stub (no x86 `cpuid`);
  - KMC `intr_copy.h`: plain loops/`__builtin_memcpy` instead of SSE streaming stores;
  - binary SHA-256 `fc67c39032122c014b6241dc13a411b4985d4cb8fb5e1258d9fc2ccb65e9f1b2`.
- **SPRING** (arm64 source build), clang 21 + libomp:
  - `CMakeLists.txt`: accept `AppleClang` alongside `Clang`;
  - `cloudflare_zlib/zutil.h`: removed legacy `fdopen` macro that conflicts with modern macOS SDK;
  - configured with `-Dspring_optimize_for_native=OFF -Dspring_optimize_for_portability=OFF` (no x86 `-march=native`);
  - binary SHA-256 `cf01e2cb495389c3f019b39ee1b4968610ac904789dea22ce82010d7f1e03964`.
- After measurement, binaries were copied to `/tmp/ontzip-tools/bin/colord-arm64` and
  `/tmp/ontzip-tools/bin/spring-arm64` (same SHA-256) and build trees were deleted to stay under the disk budget.
  Recorded commands in `results.json` reference the original build paths; wrappers `colord-dec` and `spring-dec`
  now point at the relocated binaries.
- Disk after cleanup: `/tmp/ontzip-tools` 9.2 MB (`bin/` 9.2 MB, `include/` 12 KB); repo 517 MB; brew tools ~10 MB;
  total ~536 MB < 600 MB budget.

## Reproduce

```bash
export PATH="$HOME/.homebrew/bin:$PATH"
cd ~/ontzip

# specialized signal pipe baselines
tools/bench.sh run --name flac-8 --corpus signal_raw --enc 'flac -8 --force-raw-format --endian=little --sign=signed --channels=1 --bps=16 --sample-rate=5000 -c -' --dec 'flac -d --force-raw-format --endian=little --sign=signed -c -' --threads 1 --category specialized
tools/bench.sh run --name zstd-19 --corpus signal_raw --enc 'zstd -19 -T1 -c -' --dec 'zstd -d -c -' --threads 1 --category specialized
tools/bench.sh run --name zstd-22 --corpus signal_raw --enc 'zstd --ultra -22 -T1 -c -' --dec 'zstd -d -c -' --threads 1 --category specialized
tools/bench.sh run --name bgzf-9 --corpus signal_raw --enc 'bgzip -l 9 -c' --dec 'bgzip -d -c' --threads 1 --category specialized
tools/bench.sh run --name gzip-9 --corpus signal_raw --enc 'gzip -9 -c' --dec 'gzip -d -c' --threads 1 --category specialized

# specialized FASTQ
tools/bench.sh run --name bgzf-9 --corpus fastq --enc 'bgzip -l 9 -c' --dec 'bgzip -d -c' --threads 1 --category specialized
tools/bench.sh stream --name spring-long-lossless --corpus fastq --enc '/tmp/ontzip-tools/bin/spring-arm64 -c -i {input} -o {comp} -g -l -t {threads} -w /tmp/ontzip-tools/spring-work' --dec '/tmp/ontzip-tools/bin/spring-dec {comp} {out}' --threads 1 --category specialized
tools/bench.sh stream --name colord-ont-lossless --corpus fastq --enc '/tmp/ontzip-tools/bin/colord-arm64 compress-ont -q org -p memory -t {threads} {input} {comp}' --dec '/tmp/ontzip-tools/bin/colord-dec {comp} {out}' --threads 4,8 --category specialized

tools/bench.sh leaderboard
tools/bench.sh verify
tools/bench.sh selftest
```

## Caveats

- Wall times and MB/s in the leaderboard are wall-clock and were measured under heavy shared-machine load (loadavg
  30–288); use CPU times in `results.json` for speed comparisons. Byte counts are deterministic and independently
  matched.
- zstd level 22 requires `--ultra`; without it zstd clamps to 19.
- FLAC sample rate is metadata-only; the recorded command uses 5000 per maintainer directive.
- Apple gzip writes current time into the gzip header when stdin is a pipe, so compressed SHA-256 is non-deterministic;
  size and decoded SHA-256 are deterministic.
- CoLoRd default quality mode is lossy (`4-avg`); the recorded baseline uses `-q org` (lossless). CoLoRd 1T default
  `-p balanced` is 90,024,178 B vs the original 2026-12-26 4T/8T `-p memory` 90,024,198/90,024,196 B (metadata/thread differences); Wave 9C re-measured 4T at 90,024,164 B (table above) and did not re-run 8T.
- SPRING RSS differs between our harness stream run (590.98/591.20 MiB) and independent verification
  (337.88/355.16 MiB); bytes, ratio, CPU times and round-trip agree. Both are reported.
- The prebuilt x86_64 CoLoRd binary hung in state `U` and was not used; two stuck processes remain unkillable
  (pids 4511, 99947) but consume 0 CPU.
