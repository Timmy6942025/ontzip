#!/usr/bin/env python3
"""POD5 VBZ baseline measurement (pod5-python, in-process, single-threaded).

Compresses every read signal with pod5.vbz_compress_signal, sums compressed
bytes, decompresses and verifies byte-exact reconstruction against the raw
samples SHA-256. Prints a JSON object with bytes, wall/CPU times, peak RSS and
round-trip status.

Usage: vbz_bench.py <file.pod5> [--verify-only]
"""
import hashlib
import json
import os
import resource
import sys
import time

import numpy as np
import pod5


def main() -> int:
    if len(sys.argv) < 2:
        print("usage: vbz_bench.py <file.pod5>", file=sys.stderr)
        return 2
    path = sys.argv[1]
    verify_only = "--verify-only" in sys.argv[2:]

    h = hashlib.sha256()
    n_reads = 0
    n_samples = 0
    reader = pod5.Reader(path)
    for rec in reader.reads():
        b = np.asarray(rec.signal, dtype="<i2").tobytes()
        h.update(b)
        n_reads += 1
        n_samples += len(b) // 2
    samples_sha = h.hexdigest()

    reader = pod5.Reader(path)
    first = next(reader.reads())
    c0 = pod5.vbz_compress_signal(np.asarray(first.signal, dtype="<i2"))
    _ = pod5.vbz_decompress_signal(c0, first.num_samples)
    del c0, first

    t0 = time.perf_counter()
    tc0 = time.process_time()
    comps = []
    reader = pod5.Reader(path)
    for rec in reader.reads():
        comps.append(pod5.vbz_compress_signal(np.asarray(rec.signal, dtype="<i2")))
    enc_wall = time.perf_counter() - t0
    enc_cpu = time.process_time() - tc0
    comp_bytes = sum(len(c) for c in comps)

    t0 = time.perf_counter()
    tc0 = time.process_time()
    hd = hashlib.sha256()
    ok = True
    reader = pod5.Reader(path)
    for rec, c in zip(reader.reads(), comps):
        dec = pod5.vbz_decompress_signal(c, rec.num_samples)
        b = np.asarray(dec, dtype="<i2").tobytes()
        hd.update(b)
        if b != np.asarray(rec.signal, dtype="<i2").tobytes():
            ok = False
            break
    dec_wall = time.perf_counter() - t0
    dec_cpu = time.process_time() - tc0
    dec_sha = hd.hexdigest()
    rss = resource.getrusage(resource.RUSAGE_SELF).ru_maxrss
    if sys.platform != "darwin":
        rss *= 1024
    out = {
        "file": path,
        "file_bytes": os.path.getsize(path),
        "reads": n_reads,
        "samples": n_samples,
        "raw_bytes": n_samples * 2,
        "comp_bytes": comp_bytes,
        "enc_wall_s": enc_wall,
        "enc_cpu_s": enc_cpu,
        "dec_wall_s": dec_wall,
        "dec_cpu_s": dec_cpu,
        "peak_rss_bytes": rss,
        "samples_sha256": samples_sha,
        "decoded_sha256": dec_sha,
        "roundtrip": bool(ok and samples_sha == dec_sha),
        "verify_only": verify_only,
    }
    print(json.dumps(out))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
