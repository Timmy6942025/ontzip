#!/usr/bin/env bash
# Build libontzip (cdylib + staticlib) from the root ONTZ package plus the
# C ABI module in lib/.
#
# Why a staging package: Blood compiles every .blood file under src/ into the
# package, so adding the C ABI to src/ changes build/ontzip's bytes even though
# the CLI never calls it. The library sources live in lib/ instead; this script
# copies the root package into build/.libpkg, adds lib/capi.blood and
# lib/libontzip_shim.c, patches the staged package.blood (ffi symbols + shim
# C source), and builds there. The CLI binary stays byte-identical to the
# CLI-only build.
#
# Usage:
#   tools/build_lib.sh [all|cdylib|staticlib]
#
# Outputs (default OUT_DIR=build):
#   build/libontzip.dylib (macOS) or build/libontzip.so (Linux)
#   build/libontzip.a
#   build/libontzip.generated.h          (cdylib header from Blood)
#   build/libontzip.static.generated.h   (staticlib header from Blood)
#
# Environment:
#   BLOOD=path           blood binary (default: blood on PATH, ~/.blood/bin prepended)
#   OUT_DIR=dir          output directory (default: <repo>/build)
#   RT_PREFIX=name       runtime symbol prefix (default: ontzip)
#   KEEP_PKG=1           keep the staged package under build/.libpkg
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
export PATH="$HOME/.blood/bin:$HOME/.local/bin:$HOME/.homebrew/bin:$PATH"
BLOOD="${BLOOD:-blood}"
if ! command -v "$BLOOD" >/dev/null 2>&1; then
  echo "error: blood not found (set BLOOD=... or add ~/.blood/bin to PATH)" >&2
  exit 1
fi
if ! command -v python3 >/dev/null 2>&1; then
  echo "error: python3 is required to stage package.blood" >&2
  exit 1
fi

MODE="${1:-all}"
case "$MODE" in
  all|cdylib|staticlib) ;;
  *) echo "error: unknown mode '$MODE' (use all, cdylib, or staticlib)" >&2; exit 2 ;;
esac

OUT_DIR="${OUT_DIR:-$ROOT/build}"
RT_PREFIX="${RT_PREFIX:-ontzip}"
PKG_DIR="${ONTZIP_LIB_PKG_DIR:-$OUT_DIR/.libpkg}"
case "$(uname -s)" in
  Darwin) SHLIB="$OUT_DIR/libontzip.dylib" ;;
  Linux)  SHLIB="$OUT_DIR/libontzip.so" ;;
  *) echo "error: unsupported host $(uname -s) (macOS or Linux)" >&2; exit 1 ;;
esac
STATIC="$OUT_DIR/libontzip.a"
GEN_SHARED="$OUT_DIR/libontzip.generated.h"
GEN_STATIC="$OUT_DIR/libontzip.static.generated.h"

cleanup() {
  if [ "${KEEP_PKG:-0}" != "1" ]; then
    rm -rf "$PKG_DIR"
  fi
}
trap cleanup EXIT

rm -rf "$PKG_DIR"
mkdir -p "$PKG_DIR" "$OUT_DIR"
cp -R "$ROOT/src" "$PKG_DIR/src"
cp -R "$ROOT/third_party" "$PKG_DIR/third_party"
if [ -f "$ROOT/package.lock" ]; then
  cp "$ROOT/package.lock" "$PKG_DIR/package.lock"
fi
cp "$ROOT/lib/capi.blood" "$PKG_DIR/src/capi.blood"
cp "$ROOT/lib/libontzip_shim.c" "$PKG_DIR/src/ffi/libontzip_shim.c"

python3 - "$ROOT/package.blood" "$PKG_DIR/package.blood" <<'PY'
import re
import sys

src, dst = sys.argv[1], sys.argv[2]
s = open(src).read()

exports = [
    "ontzip_version",
    "ontzip_last_error",
    "ontzip_clear_error",
    "ontzip_free",
    "ontzip_encode_file",
    "ontzip_decode_file",
    "ontzip_verify_file",
    "ontzip_info_json",
    "ontzip_encode_buffer",
    "ontzip_decode_buffer",
]
shim = [
    "ontzip_shim_copy",
    "ontzip_shim_free",
    "ontzip_shim_set_error",
    "ontzip_shim_get_error",
    "ontzip_shim_clear_error",
]

m = re.search(r"(symbols: \[)(.*?)(\n\s*\])", s, re.S)
if not m:
    raise SystemExit("package.blood: ffi.symbols list not found")
add = "".join('\n            "%s",' % name for name in exports + shim)
s = s[: m.end(2)] + add + s[m.end(2) :]

needle = 'c_sources: ["src/ffi/corpus_ffi.c", '
if needle not in s:
    raise SystemExit("package.blood: c_sources list not found")
s = s.replace(
    needle,
    'c_sources: ["src/ffi/corpus_ffi.c", "src/ffi/libontzip_shim.c", ',
    1,
)

# The staged package has no experiments/ directory; drop the repo-only unloaded glob.
s = re.sub(r"^\s*unloaded: \[[^\]]*\],?\n", "", s, flags=re.M)
open(dst, "w").write(s)
PY

cd "$PKG_DIR"

if [ "$MODE" = "all" ] || [ "$MODE" = "cdylib" ]; then
  echo "==> blood build --emit cdylib (libontzip)"
  "$BLOOD" build --emit cdylib --rt-prefix "$RT_PREFIX" --emit-header "$GEN_SHARED" -o "$SHLIB"
fi

if [ "$MODE" = "all" ] || [ "$MODE" = "staticlib" ]; then
  # A static archive cannot embed -l/-L flags; drop libs/ld_flags from the
  # staged manifest and let the final link supply them (see docs/C_LIBRARY.md).
  python3 - "$PKG_DIR/package.blood" <<'PY'
import re
import sys

p = sys.argv[1]
s = open(p).read()
s2 = re.sub(r"\n\s*libs: \[[^\]]*\]", "", s)
s2 = re.sub(r"\n\s*ld_flags: \[[^\]]*\]", "", s2)
if s2 == s:
    raise SystemExit("package.blood: libs/ld_flags not found for staticlib staging")
open(p, "w").write(s2)
PY
  echo "==> blood build --emit staticlib (libontzip)"
  "$BLOOD" build --emit staticlib --rt-prefix "$RT_PREFIX" --emit-header "$GEN_STATIC" -o "$STATIC"
fi

if [ "$MODE" = "all" ] || [ "$MODE" = "cdylib" ]; then
  ls -l "$SHLIB"
fi
if [ "$MODE" = "all" ] || [ "$MODE" = "staticlib" ]; then
  ls -l "$STATIC"
fi
