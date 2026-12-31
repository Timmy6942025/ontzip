#!/bin/sh
set -e
cd "$(dirname "$0")"
ROOT=../..
clang -O3 -mcpu=native -pthread -I. -I$ROOT/third_party/zstd -I$ROOT/third_party/zstd-1.5.0/lib -I$ROOT/third_party/zstd-1.5.0/lib/common -I$ROOT/third_party/zstd-1.5.0/lib/compress -I/opt/homebrew/include \
  -DZSTD_MULTITHREAD=0 -DZSTD_LEGACY_SUPPORT=0 -DZSTD_NO_TRACE -DXXH_NAMESPACE=ZSTD150 \
  -DSF_PROFILE -o sfx_prof main.c sf_codec.c sf_api.c sf_lzma.c pod5_reader.c checksum_hw.c zstd150_lib.c \
  -L/opt/homebrew/lib -lzstd -lz -lbz2 -llzma -lm
