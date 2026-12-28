#!/usr/bin/env python3
"""Hash raw int16 signal bytes (little-endian) and read ids from a FAST5 file.

Works on multi-read FAST5 files and single-read FAST5 files (v1 `Raw/Signal`
and v2 `Raw/Reads/Read_N/Signal` layouts). Streams datasets one at a time;
never writes decompressed data to disk. Prints a JSON object.

Usage: fast5_signal_hash.py <file.fast5> [--json]
"""
import hashlib
import json
import os
import sys
import time

import h5py
import numpy as np


def _rid(attrs, fallback):
    if "read_id" in attrs:
        v = attrs["read_id"]
        return v.decode() if isinstance(v, bytes) else str(v)
    return fallback


def iter_reads(f, path):
    if "Raw" in f:
        raw = f["Raw"]
        if "Signal" in raw:
            yield _rid(raw.attrs, os.path.basename(path)[:-6]), raw["Signal"]
        elif "Reads" in raw:
            for rk in raw["Reads"].keys():
                rg = raw["Reads"][rk]
                if "Signal" in rg:
                    yield _rid(rg.attrs, os.path.basename(path)[:-6]), rg["Signal"]
        return
    for key in f.keys():
        grp = f[key]
        if "Raw" in grp and "Signal" in grp["Raw"]:
            yield _rid(grp["Raw"].attrs, key), grp["Raw"]["Signal"]


def main() -> int:
    if len(sys.argv) < 2:
        print("usage: fast5_signal_hash.py <file.fast5>", file=sys.stderr)
        return 2
    path = sys.argv[1]
    t0 = time.perf_counter()
    h_sig = hashlib.sha256()
    h_ids = hashlib.sha256()
    per_read = []
    reads = 0
    samples = 0
    with h5py.File(path, "r") as f:
        for rid, ds in iter_reads(f, path):
            arr = np.asarray(ds[...], dtype="<i2")
            raw = arr.tobytes()
            h_sig.update(raw)
            samples += int(arr.shape[0])
            reads += 1
            h_ids.update(rid.encode())
            per_read.append(f"{rid}:{hashlib.sha256(raw).hexdigest()}")
    set_sha = hashlib.sha256("\n".join(sorted(per_read)).encode()).hexdigest()
    wall = time.perf_counter() - t0
    print(json.dumps({
        "file": path,
        "file_bytes": os.path.getsize(path),
        "reads": reads,
        "samples": samples,
        "raw_signal_bytes": samples * 2,
        "signal_sha256": h_sig.hexdigest(),
        "read_ids_sha256": h_ids.hexdigest(),
        "set_sha256": set_sha,
        "wall_s": wall,
    }))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
