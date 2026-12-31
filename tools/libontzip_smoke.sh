#!/usr/bin/env bash
# Build libontzip and run the C smoke test against both the shared library
# (dylib on macOS, .so on Linux) and the static archive, plus the Python
# ctypes smoke test.
#
# Usage: tools/libontzip_smoke.sh [--no-build]
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$HOME/.homebrew/bin:$PATH"

if [ "${1:-}" != "--no-build" ]; then
  tools/build_lib.sh all
fi

case "$(uname -s)" in
  Darwin)
    SHLIB="$ROOT/build/libontzip.dylib"
    SHLIB_LINK="-L$ROOT/build -lontzip -Wl,-rpath,$ROOT/build"
    STATIC_LIBS="-L/opt/homebrew/lib -lzstd -lz -lbz2 -llzma -lm -lpthread"
    ;;
  Linux)
    SHLIB="$ROOT/build/libontzip.so"
    SHLIB_LINK="-L$ROOT/build -lontzip -Wl,-rpath,$ROOT/build"
    STATIC_LIBS="-lzstd -lz -lbz2 -llzma -lm -lpthread"
    ;;
  *) echo "error: unsupported host $(uname -s)" >&2; exit 1 ;;
esac

CC="${CC:-cc}"
TMP="$(mktemp -d "${TMPDIR:-/tmp}/ontzip-lib-smoke-bin.XXXXXX")"
cleanup() { rm -rf "$TMP"; }
trap cleanup EXIT

echo "==> C smoke: shared library ($SHLIB)"
"$CC" -O2 -Wall -Wextra -I"$ROOT/include" -o "$TMP/smoke_shared" \
  "$ROOT/tools/libontzip_smoke.c" $SHLIB_LINK -lpthread
"$TMP/smoke_shared" \
  "$ROOT/tests/fixtures/legacy/raw/small.fastq" \
  "$ROOT/tests/fixtures/legacy/raw/small.ontr" \
  "$ROOT/tests/fixtures/legacy/raw/small.vcf"

echo "==> C smoke: static archive ($ROOT/build/libontzip.a)"
"$CC" -O2 -Wall -Wextra -I"$ROOT/include" -o "$TMP/smoke_static" \
  "$ROOT/tools/libontzip_smoke.c" "$ROOT/build/libontzip.a" $STATIC_LIBS
"$TMP/smoke_static" \
  "$ROOT/tests/fixtures/legacy/raw/small.fastq" \
  "$ROOT/tests/fixtures/legacy/raw/small.ontr" \
  "$ROOT/tests/fixtures/legacy/raw/small.vcf"

echo "==> exported symbol check"
python3 - "$ROOT/include/libontzip.h" "$SHLIB" <<'PY'
import re, subprocess, sys
header, shlib = sys.argv[1], sys.argv[2]
names = re.findall(r'^(?:int32_t|void|const char\s*\*|ontzip_buf)\s*(ontzip_[a-z0-9_]+)\s*\(', open(header).read(), re.M)
if not names:
    raise SystemExit("no ontzip_* declarations found in header")
out = subprocess.run(["nm", "-gU", shlib], capture_output=True, text=True, check=True).stdout
missing = [n for n in names if not re.search(r'\b_?%s$' % re.escape(n), out, re.M)]
if missing:
    raise SystemExit("missing exported symbols: %s" % ", ".join(missing))
print("ok   %d exported symbols present in %s" % (len(names), shlib))
PY

echo "==> Python ctypes smoke"
python3 "$ROOT/python/tests/test_libontzip_ctypes.py" -v
