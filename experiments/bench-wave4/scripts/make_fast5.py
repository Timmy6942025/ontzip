#!/usr/bin/env python3
"""Derive FAST5 test files from a POD5 file for FAST5/SLOW5 benchmarks.

1. `pod5 convert to_fast5` writes a multi-read FAST5 with VBZ-compressed Signal
   datasets (HDF5 filter 32020) and `Raw/end_reason` stored as uint8.
2. slow5tools requires `Raw/end_reason` to be an H5T_ENUM (ONT's FAST5 spec);
   `patch_end_reason` rewrites that attribute in place as a 10-label enum.
3. `--variant gzip6` / `--variant raw` writes an HDF5 copy with gzip-6 or no
   dataset compression (classic FAST5 style) for h5repack / generic baselines.

Usage: make_fast5.py <in.pod5> <out_dir> [--variant vbz|gzip6|raw|all]
"""
import os
import shutil
import subprocess
import sys

import h5py

END_REASON_LABELS = [
    "unknown",
    "mux_change",
    "unblock_mux_change",
    "data_service_unblock_mux_change",
    "signal_positive",
    "signal_negative",
    "api_request",
    "device_data_error",
    "analysis_config_change",
    "paused",
]


def patch_end_reason(path: str) -> int:
    enum_dt = h5py.enum_dtype({l: i for i, l in enumerate(END_REASON_LABELS)}, basetype="u1")
    n = 0
    with h5py.File(path, "r+") as f:
        for k in f.keys():
            g = f[k]["Raw"]
            if "end_reason" in g.attrs:
                v = int(g.attrs["end_reason"])
                del g.attrs["end_reason"]
                g.attrs.create("end_reason", v, dtype=enum_dt)
                n += 1
    return n


def write_variant(src: str, dst: str, comp, opts) -> None:
    with h5py.File(src, "r") as fi, h5py.File(dst, "w") as fo:
        def copy(name, obj):
            if isinstance(obj, h5py.Dataset):
                kw = {}
                if comp:
                    kw = dict(compression=comp, compression_opts=opts, chunks=obj.chunks or True, shuffle=False)
                d = fo.create_dataset(name, shape=obj.shape, dtype=obj.dtype, data=obj[()], **kw)
                for k, v in obj.attrs.items():
                    d.attrs[k] = v
            else:
                g = fo.create_group(name)
                for k, v in obj.attrs.items():
                    g.attrs[k] = v

        fi.visititems(copy)
        for k, v in fi.attrs.items():
            fo.attrs[k] = v


def main() -> int:
    if len(sys.argv) < 3:
        print(__doc__, file=sys.stderr)
        return 2
    pod5_path = sys.argv[1]
    out_dir = sys.argv[2]
    variant = "all"
    if "--variant" in sys.argv:
        variant = sys.argv[sys.argv.index("--variant") + 1]
    os.makedirs(out_dir, exist_ok=True)
    base = os.path.splitext(os.path.basename(pod5_path))[0]
    vbz = os.path.join(out_dir, f"{base}_vbz.fast5")
    if variant in ("vbz", "all"):
        subprocess.run(
            ["pod5", "convert", "to_fast5", pod5_path, "-o", out_dir, "-t", "4", "-f"],
            check=True,
            stdout=subprocess.DEVNULL,
        )
        # pod5 names the output <base>.0_0.fast5
        produced = os.path.join(out_dir, f"{base}.0_0.fast5")
        if os.path.exists(produced) and produced != vbz:
            os.replace(produced, vbz)
        n = patch_end_reason(vbz)
        print(f"vbz {vbz} bytes={os.path.getsize(vbz)} patched={n}")
    if variant in ("gzip6", "raw", "all"):
        if not os.path.exists(vbz):
            print("vbz FAST5 missing; run with --variant vbz first", file=sys.stderr)
            return 1
        for name, comp, opts in (("gzip6", "gzip", 6), ("raw", None, None)):
            if variant not in (name, "all"):
                continue
            dst = os.path.join(out_dir, f"{base}_{name}.fast5")
            write_variant(vbz, dst, comp, opts)
            n = patch_end_reason(dst)
            print(f"{name} {dst} bytes={os.path.getsize(dst)} patched={n}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
