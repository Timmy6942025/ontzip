#!/usr/bin/env bash
# Build/install the external competitor tools used by experiments/bench-wave4.
# Everything goes outside the repo under ~/.local/ontzip-tools (or /tmp scratch).
# Verified on macOS arm64 (Apple M4 Pro), 2026-12-27.
set -euo pipefail
TOOLS="$HOME/.local/ontzip-tools"
SRC=/tmp/ontzip-tools/src
mkdir -p "$TOOLS/bin" "$SRC"

# --- bedtools 2.31.1 (bottled) ---
if ! command -v bedtools >/dev/null 2>&1; then
  export PATH="$HOME/.homebrew/bin:$PATH"
  brew install bedtools
fi
bedtools --version

# --- HDF5 2.3.1 bottle (for h5repack/h5ls/h5dump; no gcc build) ---
# brew's hdf5 formula depends on gcc (source build); fetch the bottle directly.
if [ ! -x "$TOOLS/hdf5/hdf5/2.3.1/bin/h5repack" ]; then
  export PATH="$HOME/.homebrew/bin:$PATH"
  export HOMEBREW_NO_ENV_HINTS=1
  brew fetch --force --bottle-tag=arm64_golden_gate hdf5 libaec
  mkdir -p "$TOOLS/hdf5" "$TOOLS/hdf5/libaec"
  H5_TGZ=$(ls "$HOME"/Library/Caches/Homebrew/downloads/*--hdf5--*.bottle.tar.gz | head -1)
  AE_TGZ=$(ls "$HOME"/Library/Caches/Homebrew/downloads/*--libaec--*.bottle.tar.gz | head -1)
  tar -xzf "$H5_TGZ" -C "$TOOLS/hdf5"
  tar -xzf "$AE_TGZ" -C "$TOOLS/hdf5/libaec"
  H="$TOOLS/hdf5/hdf5/2.3.1"; A="$TOOLS/hdf5/libaec/libaec/1.1.8"
  for f in "$H"/lib/*.dylib "$A"/lib/*.dylib "$H"/bin/h5repack "$H"/bin/h5ls "$H"/bin/h5dump; do
    [ -L "$f" ] && continue
    install_name_tool -change "@@HOMEBREW_PREFIX@@/opt/hdf5/lib/libhdf5.320.dylib" "$H/lib/libhdf5.320.dylib" "$f" 2>/dev/null || true
    install_name_tool -change "@@HOMEBREW_PREFIX@@/opt/libaec/lib/libsz.2.dylib" "$A/lib/libsz.2.dylib" "$f" 2>/dev/null || true
    install_name_tool -change "@@HOMEBREW_PREFIX@@/opt/libaec/lib/libaec.0.dylib" "$A/lib/libaec.0.dylib" "$f" 2>/dev/null || true
    codesign --force --sign - "$f" 2>/dev/null || true
  done
fi
"$TOOLS/hdf5/hdf5/2.3.1/bin/h5repack" --version

# --- HDF5 1.14.6 from source (needed so slow5tools can load the ONT VBZ HDF5 plugin) ---
if [ ! -f "$TOOLS/hdf5-1.14/lib/libhdf5.dylib" ]; then
  cd "$SRC"
  curl -fsSL --retry 3 -o hdf5.tar.gz https://github.com/HDFGroup/hdf5/archive/refs/tags/hdf5_1.14.6.tar.gz
  tar -xzf hdf5.tar.gz
  cd hdf5-hdf5_1.14.6
  ./configure --prefix="$TOOLS/hdf5-1.14" --disable-fortran --disable-cxx --disable-hl \
    --disable-tests --disable-tools --enable-shared --disable-static
  make -j8 && make install
fi

# --- slow5tools 1.5.0 (with HDF5 + zstd) ---
if [ ! -x "$TOOLS/bin/slow5tools" ]; then
  cd "$SRC"
  rm -rf slow5tools
  git clone --recursive --depth 1 https://github.com/hasindu2008/slow5tools.git
  cd slow5tools
  autoreconf --install
  HDF5="$TOOLS/hdf5-1.14"
  export CPPFLAGS="-I$HDF5/include -I$HOME/.homebrew/include"
  export LDFLAGS="-L$HDF5/lib -L$HOME/.homebrew/lib -Wl,-rpath,$HDF5/lib"
  ./configure
  make -j4 zstd=1
  cp slow5tools "$TOOLS/bin/slow5tools"
  codesign --force --sign - "$TOOLS/bin/slow5tools"
fi
"$TOOLS/bin/slow5tools" --version

# --- VBZ HDF5 plugin path for h5py / slow5tools ---
mkdir -p /tmp/ontzip-tools/vbzplug
VBZ_DIR="$HOME/.local/ontzip-venv/lib/python3.14/site-packages/vbz_h5py_plugin/lib"
ln -sf "$VBZ_DIR/libvbz_hdf_plugin_m1.dylib" /tmp/ontzip-tools/vbzplug/libvbz_hdf_plugin_m1.dylib
ln -sf libvbz_hdf_plugin_m1.dylib /tmp/ontzip-tools/vbzplug/libvbz_hdf_plugin.dylib
ln -sf libvbz_hdf_plugin_m1.dylib /tmp/ontzip-tools/vbzplug/libvbz_hdf_plugin.so

# --- ont_fast5_api 4.1.3 + pyslow5 (venv-fast5) ---
if [ ! -x "$TOOLS/venv-fast5/bin/multi_to_single_fast5" ]; then
  python3 -m venv "$TOOLS/venv-fast5"
  "$TOOLS/venv-fast5/bin/pip" install ont-fast5-api pyslow5 h5py numpy
fi
"$TOOLS/venv-fast5/bin/python" -c "import ont_fast5_api, pyslow5; print('ont_fast5_api', ont_fast5_api.__version__)"

echo "tools ready: bedtools, h5repack, slow5tools, ont_fast5_api, pyslow5"
