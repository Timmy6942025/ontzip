#!/usr/bin/env python3
"""Hash raw int16 signal bytes and read ids from a SLOW5/BLOW5 file via pyslow5.

Independent of slow5tools CLI: uses the slow5lib Python binding (pyslow5) to
decode records and hash concatenated little-endian int16 signal bytes in file
order. Prints a JSON object.

Usage: slow5_signal_hash.py <file.blow5> [--limit N]
"""
import hashlib
import json
import os
import sys
import time

import numpy as np
import pyslow5


def main() -> int:
    if len(sys.argv) < 2:
        print("usage: slow5_signal_hash.py <file.blow5>", file=sys.stderr)
        return 2
    path = sys.argv[1]
    limit = None
    if "--limit" in sys.argv:
        limit = int(sys.argv[sys.argv.index("--limit") + 1])
    t0 = time.perf_counter()
    h_sig = hashlib.sha256()
    h_ids = hashlib.sha256()
    per_read = []
    reads = 0
    samples = 0
    s5 = pyslow5.Open(path, "r")
    try:
        for rec in s5.seq_reads():
            arr = np.asarray(rec["signal"], dtype="<i2")
            raw = arr.tobytes()
            h_sig.update(raw)
            samples += int(arr.shape[0])
            reads += 1
            rid = str(rec["read_id"])
            h_ids.update(rid.encode())
            per_read.append(f"{rid}:{hashlib.sha256(raw).hexdigest()}")
            if limit is not None and reads >= limit:
                break
    finally:
        s5.close()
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
