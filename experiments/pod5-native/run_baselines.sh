#!/usr/bin/env bash
# Reproduce Track D1 baselines on one POD5 file.
# Usage: run_baselines.sh <pod5> <outdir>
set -euo pipefail
POD5="$1"
OUT="${2:-/tmp/ontzip-d1/baselines}"
mkdir -p "$OUT"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
PY="$HOME/.local/ontzip-venv/bin/python"
export PATH="$HOME/.homebrew/bin:$PATH"
B="$ROOT/experiments/pod5-native/baselines.py"
ONTZIP="$ROOT/build/ontzip"

"$PY" "$B" stats "$POD5" > "$OUT/stats.json"
"$PY" "$B" sha "$POD5" > "$OUT/raw.sha256"
/usr/bin/time -l "$PY" "$B" vbz "$POD5" > "$OUT/vbz.json" 2> "$OUT/vbz.time"

"$PY" "$B" extract "$POD5" | /usr/bin/time -l flac -8 -f --force-raw-format \
  --endian=little --sign=signed --channels=1 --bps=16 --sample-rate=4000 \
  -o "$OUT/raw.flac" - 2> "$OUT/flac_enc.time"
/usr/bin/time -l flac -d -f --force-raw-format --endian=little --sign=signed \
  -c "$OUT/raw.flac" 2> "$OUT/flac_dec.time" | shasum -a 256 > "$OUT/flac_dec.sha256"

"$PY" "$B" extract "$POD5" | /usr/bin/time -l zstd --ultra -22 -T4 -c \
  > "$OUT/raw.zst" 2> "$OUT/zstd_enc.time"
/usr/bin/time -l zstd -d -c "$OUT/raw.zst" 2> "$OUT/zstd_dec.time" \
  | shasum -a 256 > "$OUT/zstd_dec.sha256"

/usr/bin/time -l "$ONTZIP" enc --codec pod5 --threads 4 "$POD5" "$OUT/raw.ontz" \
  2> "$OUT/ontzip_enc.time"
/usr/bin/time -l "$ONTZIP" dec --threads 4 "$OUT/raw.ontz" - \
  2> "$OUT/ontzip_dec.time" | shasum -a 256 > "$OUT/ontzip_dec.sha256"
"$ONTZIP" info "$OUT/raw.ontz" > "$OUT/ontzip_info.txt"
echo "done: $OUT"
