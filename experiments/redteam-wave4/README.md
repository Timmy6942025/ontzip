# redteam-wave4 — Wave 4 reliability & correctness harness

Extends the Wave 1–3 red-team/conformance harness to new formats and codecs
(FAST5, SLOW5/BLOW5, CRAM, BED, VCF v2, FQZ9, SCM4, BAMZ v3, platform features)
and adds systematic corruption detection, deterministic fuzzing, large-file /
streaming checks, and cross-version golden fixtures.

## Layout

```
package.blood              own Blood package (entry redteam_wave4.main)
src/spec.blood             format + codec + payload-magic registry (mirrors spec/registry.json)
src/ref.blood              independent ONTZ v1 / ONTR v1 parser, CRC32C, XXH64, format sniff
src/mutate.blood           deterministic xorshift64* mutation planner + applier
src/main.blood             CLI: spec | sniff | verify | mutate | apply | codec-id | selftest
src/*_tests.blood          Blood tests (12) — `blood test`
spec/registry.json         machine-readable codec/format/platform registry
tools/ref.py               independent Python reference (container + sniff + magics)
tools/formats.py           synthetic valid/malformed builders for every format
tools/common.py            CLI runner, classifier, RSS measurement, registry discovery
tools/corrupt.py           exhaustive bit-flip / truncation / append corruption matrix
tools/fuzz_wave4.py        deterministic file-level + container-payload fuzzer
tools/stream_test.py       determinism, block-size independence, streaming RSS, edge streams
tools/gen_golden.py        builds golden/ fixtures (current build + legacy containers)
tools/cross_version.py     decodes every golden fixture and verifies raw SHA-256
tools/platform_test.py     probes info --json, profiles, index, recover, verify, extract
tools/run_wave4.py         orchestrator -> results/wave4_summary.json + wave4_report.md
tools/run_all.sh           Blood gates + all suites
golden/                    small golden containers + manifest.json (cross-version contract)
baseline/                  baseline red-team + conformance results on the current build
results/                   latest Wave 4 suite outputs
```

## Quick start

```sh
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$HOME/.homebrew/bin:$PATH"
cd experiments/redteam-wave4
blood test && blood check && blood lint && blood build -o build/redteam-wave4
./build/redteam-wave4 selftest
./build/redteam-wave4 spec
./build/redteam-wave4 verify ../../build/ontzip   # (any ONTZ container)
./build/redteam-wave4 sniff ../../corpora/signal_subset.ontr

# all Wave 4 suites (full)
tools/run_all.sh --with-legacy
# fast smoke
tools/run_all.sh --quick
```

## Adding a new codec / format

1. Add its CLI alias, container codec ID, payload magic, and input kind to
   `spec/registry.json` (and `src/spec.blood` + `tools/ref.py` for the magic).
2. If it is a new input format, add a synthetic builder to `tools/formats.py`
   (`GENERATORS`) and a streaming generator to `tools/stream_test.py`.
3. Run `tools/gen_golden.py` to capture a golden container for the new codec.
4. `tools/run_all.sh` auto-discovers the alias via `enc --codec <alias> - -` and
   runs corruption, fuzz, streaming, cross-version, and platform suites on it.

## Invariants checked

- **Corruption detection**: every single-bit flip, truncation, and trailing
  append on a valid ONTZ v1 container must be rejected cleanly (`clean_fail`);
  never accepted, never a trap/crash/timeout. The Blood oracle must agree.
- **Malformed inputs**: deterministic mutations of valid inputs must either be
  rejected cleanly or round-trip losslessly; never trap/crash/silent corruption.
- **Container payload fuzzing**: adversarial payloads wrapped in valid container
  framing (valid block-header CRC + comp_crc32c, raw_len boundaries) must fail
  cleanly in the codec decoder.
- **Determinism**: encode twice byte-identical; encode 1T == 4T; decode 1T == 4T;
  block-size independent output; Python and Blood mutation schedules agree.
- **Streaming**: multi-MB stdin→stdout encode/decode with bounded RSS (default
  limit 128 MB at 2 MiB blocks, 1T), multi-block footer validation, truncated /
  concatenated / broken-pipe streams handled without traps.
- **Cross-version**: golden fixtures (including legacy SKAL/FQZ1/STORE containers
  and stream-mode flags=0 containers) decode to the recorded raw SHA-256 with the
  current build; existing codec IDs (0..7) still parse under the strict legacy
  reference (max_codec=7).
- **Platform features**: `info --json`, `--profile`, `index`, `recover`, `verify`,
  `extract` are probed and exercised when present; skipped with a reason until
  they land.
- **ONTC corpus layer**: `corpus_ontc` exercises selftest/create/info/list/verify/extract on
  a raw-member archive; `ontc_cram_recipe` (Wave 7C H2e) builds a tiny kind 7 / recipe 5
  (CRAM recipe) archive from `tests/fixtures/cram/`, checks info/verify/extract/range, and
  runs 44 corrupt/crafted-recipe cases (file bit flips, truncations, appends, and in-bounds
  malformed CRRC1 recipes with valid metadata CRC).
