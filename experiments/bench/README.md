# bench harness workspace

Owned by the bench-harness thread. The harness itself lives in `tools/`:

- `tools/bench.py` — measurement engine (pipe mode, native bench parser, experiment scanner, leaderboard renderer)
- `tools/bench.sh` — wrapper using `~/.local/ontzip-venv/bin/python` (pod5/numpy available)
- `tools/leaderboard.md` — generated leaderboard (do not hand-edit; run `tools/bench.sh leaderboard`)
- `experiments/bench/results.json` — results store read by the leaderboard renderer

## Quick use

```sh
export PATH="$HOME/.blood/bin:$PATH"
tools/bench.sh baselines --verify          # all baselines (zstd -19/-22 + columnar are slow)
tools/bench.sh baselines --skip-slow       # VBZ, zstd -1/-3, gzip -9
tools/bench.sh verify                      # check recorded baseline bytes vs reference
tools/bench.sh run --name my-codec --corpus signal \
    --enc 'build/mycodec enc -t {threads}' --dec 'build/mycodec dec -t {threads}'
tools/bench.sh native --name ontzip-signal --corpus signal \
    --cmd 'build/ontzip bench --codec signal --threads {threads} {input}'
tools/bench.sh scan --run                  # discover experiments/*/ bench commands
tools/bench.sh leaderboard                 # re-render tools/leaderboard.md + handoff
tools/bench.sh selftest                    # synthetic codec/scanner self-tests
```

## Exposing an experiment to `scan`

Preferred: add `experiments/<name>/bench.json`:

```json
{"codecs": [
  {"name": "sig-kalman", "corpus": "signal", "mode": "native",
   "cmd": "build/sig_kalman bench --threads {threads} {input}"},
  {"name": "fq-columnar", "corpus": "fastq", "mode": "pipe",
   "enc": "build/fq_columnar enc -t {threads}", "dec": "build/fq_columnar dec -t {threads}"},
  {"name": "fq-compete", "corpus": "fastq", "mode": "native", "stdin": true,
   "cmd": "experiments/fq-compete/fqcompete"}
]}
```

Native bench commands should print JSON or `key=value` lines with keys such as
`bytes`/`comp_bytes`, `enc_mb_s`/`enc_mbps`, `dec_mb_s`/`dec_mbps`,
`peak_rss_mib`/`peak_rss_bytes`, `roundtrip=true` (or `sha256_ok=true`/`exact=1`).
`ontzip bench` output (`container_bytes`, `single_thread`, `multi_thread (N)`,
`peak_rss`, `round_trip`) is parsed too. Set `"stdin": true` for a native bench
command that reads the raw corpus from stdin.
Without a manifest, `scan` probes executables under `experiments/<name>/build/`, `bin/`,
`target/`, or the experiment root for a `bench` subcommand whose help mentions `bench`,
and scripts named `bench.sh`/`bench.py`.
