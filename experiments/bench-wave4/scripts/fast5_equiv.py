#!/usr/bin/env python3
"""Verify per-read signal equivalence between two FAST5 sources.

Each source may be a multi-read FAST5 file, a single-read FAST5 file (v1
`Raw/Signal` or v2 `Raw/Reads/Read_N/Signal` layout), or a directory of FAST5
files (searched recursively). For every read id, hashes the raw int16 signal
bytes and compares the two maps. Prints a JSON summary.

Usage: fast5_equiv.py <source_a> <source_b> [--allow-subset]
"""
import hashlib
import json
import os
import sys

import h5py
import numpy as np


def _rid(attrs, fallback):
    if "read_id" in attrs:
        v = attrs["read_id"]
        return v.decode() if isinstance(v, bytes) else str(v)
    return fallback


def iter_reads(f, fp):
    if "Raw" in f:
        raw = f["Raw"]
        if "Signal" in raw:
            yield _rid(raw.attrs, os.path.basename(fp)[:-6]), raw["Signal"]
        elif "Reads" in raw:
            for rk in raw["Reads"].keys():
                rg = raw["Reads"][rk]
                if "Signal" in rg:
                    yield _rid(rg.attrs, os.path.basename(fp)[:-6]), rg["Signal"]
        return
    for key in f.keys():
        grp = f[key]
        if "Raw" in grp and "Signal" in grp["Raw"]:
            yield _rid(grp["Raw"].attrs, key), grp["Raw"]["Signal"]


def collect(path: str) -> dict:
    files = []
    if os.path.isdir(path):
        for root, _dirs, names in os.walk(path):
            for n in sorted(names):
                if n.endswith(".fast5"):
                    files.append(os.path.join(root, n))
    else:
        files = [path]
    out = {}
    for fp in files:
        with h5py.File(fp, "r") as f:
            for rid, ds in iter_reads(f, fp):
                arr = np.asarray(ds[...], dtype="<i2")
                out[rid] = (hashlib.sha256(arr.tobytes()).hexdigest(), int(arr.shape[0]))
    return out


def main() -> int:
    if len(sys.argv) < 3:
        print("usage: fast5_equiv.py <source_a> <source_b>", file=sys.stderr)
        return 2
    allow_subset = "--allow-subset" in sys.argv[3:]
    a = collect(sys.argv[1])
    b = collect(sys.argv[2])
    common = set(a) & set(b)
    mism = [k for k in common if a[k] != b[k]]
    only_a = len(set(a) - set(b))
    only_b = len(set(b) - set(a))
    if allow_subset:
        ok = len(mism) == 0 and only_b == 0 and len(common) > 0
    else:
        ok = len(mism) == 0 and only_a == 0 and only_b == 0 and len(common) > 0
    print(json.dumps({
        "a": sys.argv[1], "b": sys.argv[2],
        "reads_a": len(a), "reads_b": len(b), "common": len(common),
        "only_a": only_a, "only_b": only_b, "mismatched": len(mism),
        "mismatch_ids": mism[:5], "ok": ok,
    }))
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
