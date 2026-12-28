#!/usr/bin/env bash
# Cross-compile the ontzip Blood package to a static x86_64-unknown-linux-musl ELF.
#
# Recipe: blood emits target-specific LLVM IR shards (+ copies of native C
# sources) for x86_64-unknown-linux-musl; zig cc compiles each shard and links
# against zig's bundled musl libc with -static. No musl sysroot or external
# toolchain is needed. The vendored zstd amalgamation (third_party/zstd/zstd.c)
# is compiled automatically when present and its headers are on the native C
# include path.
#
# Usage:
#   tools/build_linux.sh [PACKAGE_DIR]
#
# PACKAGE_DIR defaults to the repository root. Output defaults to
# <PACKAGE_DIR>/build/ontzip-linux (override with ONTZIP_LINUX_OUT).
#
# Environment:
#   BLOOD_CPU=x86-64-v3|generic   CPU target (default x86-64-v3; generic = baseline x86-64)
#   JOBS=N                        parallel compile jobs (default CPU count)
#   BLOOD=path                    blood binary (default: blood on PATH, ~/.blood/bin prepended)
#   ZIG=path                      zig binary (default: ~/.local/bin/zig, then zig on PATH)
#   ONTZIP_LINUX_KEEP_SYMBOLS=1   keep debug symbols (default: stripped like blood build)
#   ONTZIP_LINUX_LDFLAGS="..."    extra link flags (e.g. -L<dir> -lfoo; zstd is vendored)
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PKG_DIR="${1:-$ROOT}"
if [ ! -d "$PKG_DIR" ]; then
  echo "error: package directory not found: $PKG_DIR" >&2
  exit 2
fi
PKG_DIR="$(cd "$PKG_DIR" && pwd)"
OUT="${ONTZIP_LINUX_OUT:-$PKG_DIR/build/ontzip-linux}"

export PATH="$HOME/.blood/bin:$PATH"
BLOOD="${BLOOD:-blood}"
if ! command -v "$BLOOD" >/dev/null 2>&1; then
  echo "error: blood not found (set BLOOD=... or add ~/.blood/bin to PATH)" >&2
  exit 1
fi
ZIG="${ZIG:-$HOME/.local/bin/zig}"
if [ ! -x "$ZIG" ]; then
  ZIG="$(command -v zig 2>/dev/null || true)"
fi
if [ -z "$ZIG" ] || [ ! -x "$ZIG" ]; then
  echo "error: zig not found (set ZIG=... or install zig at ~/.local/bin/zig)" >&2
  exit 1
fi

# Blood must emit IR with the same CPU as zig cc compiles it with: std's AVX2
# intrinsics (std.kl_eval32) otherwise fail LLVM lowering on baseline x86-64
# with "Do not know how to split the result of this operator!".
CPU="${BLOOD_CPU:-x86-64-v3}"
case "$CPU" in
  x86-64-v3|x86_64_v3|v3)
    BLOOD_CPU_VALUE="x86-64-v3"
    ZIG_CPU="x86_64_v3"
    ;;
  generic|baseline|x86-64|x86_64)
    BLOOD_CPU_VALUE="generic"
    ZIG_CPU="baseline"
    ;;
  *)
    echo "error: unsupported BLOOD_CPU='$CPU' (use x86-64-v3 or generic)" >&2
    exit 2
    ;;
esac

JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)}"
case "$JOBS" in
  ''|*[!0-9]*) JOBS=4 ;;
esac
if [ "$JOBS" -lt 1 ]; then JOBS=1; fi

TMP="$(mktemp -d "${TMPDIR:-/tmp}/ontzip-linux.XXXXXX")"
cleanup() { rm -rf "$TMP"; }
trap cleanup EXIT INT TERM

IR_DIR="$TMP/ir"
OBJ_DIR="$TMP/obj"
mkdir -p "$OBJ_DIR" "$(dirname "$OUT")"

echo "==> blood build --target x86_64-unknown-linux-musl --emit ir (BLOOD_CPU=$BLOOD_CPU_VALUE)"
(
  cd "$PKG_DIR"
  BLOOD_CPU="$BLOOD_CPU_VALUE" "$BLOOD" build --target x86_64-unknown-linux-musl --emit ir -o "$IR_DIR"
)
if [ ! -f "$IR_DIR/MANIFEST.txt" ]; then
  echo "error: blood did not emit $IR_DIR/MANIFEST.txt" >&2
  exit 1
fi

CC_FLAGS="-target x86_64-linux-musl -mcpu=$ZIG_CPU -O3 -ffp-contract=off -Wno-override-module -ffunction-sections -fdata-sections -faddrsig -fPIC"
export ZIG OBJ_DIR IR_DIR CC_FLAGS

SHARD_LIST="$TMP/shards.txt"
sed -n 's/^\([0-9][0-9][0-9][0-9]-[^ ]*\.ll\) [0-9].*/\1/p' "$IR_DIR/MANIFEST.txt" > "$SHARD_LIST"
if [ ! -s "$SHARD_LIST" ]; then
  echo "error: no LLVM IR shards listed in $IR_DIR/MANIFEST.txt" >&2
  exit 1
fi
echo "==> compiling $(wc -l < "$SHARD_LIST" | tr -d ' ') LLVM IR shards with zig cc ($JOBS jobs)"
xargs -P "$JOBS" -n 1 sh -c '
    src="$1"
    name=$(basename "$src" .ll)
    exec "$ZIG" cc $CC_FLAGS -c "$IR_DIR/$src" -o "$OBJ_DIR/$name.o"
  ' _ < "$SHARD_LIST"

translate_native_flags() {
  out=""
  for tok in $1; do
    case "$tok" in
      -march=x86-64-v3) out="$out -mcpu=x86_64_v3" ;;
      -march=x86-64-v2) out="$out -mcpu=x86_64_v2" ;;
      -march=x86-64-v4) out="$out -mcpu=x86_64_v4" ;;
      --target=*) out="$out -target x86_64-linux-musl" ;;
      -I/opt/homebrew/*) ;;
      *) out="$out $tok" ;;
    esac
  done
  printf '%s' "$out"
}

NATIVE_INDEX=0
NATIVE_FLAGS="-O3 -mcpu=$ZIG_CPU -target x86_64-linux-musl"
ZSTD_DIR="$ROOT/third_party/zstd"
ZSTD_INC=""
if [ -d "$ZSTD_DIR" ]; then
  ZSTD_INC="-I$ZSTD_DIR"
fi
while IFS= read -r line; do
  case "$line" in
    "native-cflags: "*)
      NATIVE_FLAGS="$(translate_native_flags "${line#native-cflags: }")"
      ;;
    "native-src: "*)
      rest="${line#native-src: }"
      src="${rest%% *}"
      NATIVE_INDEX=$((NATIVE_INDEX + 1))
      obj="$OBJ_DIR/native-$(printf '%04d' "$NATIVE_INDEX").o"
      echo "==> compiling native C $src"
      (cd "$IR_DIR" && "$ZIG" cc $NATIVE_FLAGS $ZSTD_INC -c "$src" -o "$obj")
      ;;
  esac
done < "$IR_DIR/MANIFEST.txt"

if [ -f "$ZSTD_DIR/zstd.c" ]; then
  echo "==> compiling vendored zstd ($ZSTD_DIR/zstd.c)"
  "$ZIG" cc $NATIVE_FLAGS -ffunction-sections -fdata-sections $ZSTD_INC \
    -c "$ZSTD_DIR/zstd.c" -o "$OBJ_DIR/zstd.o"
fi

LINK_FLAGS="-target x86_64-linux-musl -mcpu=$ZIG_CPU -O3 -static -Wl,--gc-sections -Wl,--build-id=none -Wl,-z,relro,-z,now"
if [ "${ONTZIP_LINUX_KEEP_SYMBOLS:-0}" != "1" ]; then
  LINK_FLAGS="$LINK_FLAGS -Wl,-s"
fi
LINK_FLAGS="$LINK_FLAGS -lm -pthread"
if [ -n "${ONTZIP_LINUX_LDFLAGS:-}" ]; then
  LINK_FLAGS="$LINK_FLAGS $ONTZIP_LINUX_LDFLAGS"
fi

echo "==> linking static x86_64-linux-musl binary"
"$ZIG" cc $LINK_FLAGS "$OBJ_DIR"/*.o -o "$TMP/ontzip-linux"

FILE_OUT="$(file -b "$TMP/ontzip-linux")"
echo "==> file: $FILE_OUT"
case "$FILE_OUT" in
  *"ELF 64-bit LSB executable, x86-64"*"statically linked"*) ;;
  *)
    echo "error: unexpected output type: $FILE_OUT" >&2
    exit 1
    ;;
esac
if command -v objdump >/dev/null 2>&1; then
  if objdump -p "$TMP/ontzip-linux" 2>/dev/null | grep -qE '^[[:space:]]*(INTERP|NEEDED)'; then
    echo "error: output has a dynamic interpreter or NEEDED entries" >&2
    exit 1
  fi
fi

mv -f "$TMP/ontzip-linux" "$OUT"
BYTES="$(wc -c < "$OUT" | tr -d ' ')"
echo "==> built $OUT ($BYTES bytes, BLOOD_CPU=$BLOOD_CPU_VALUE)"
