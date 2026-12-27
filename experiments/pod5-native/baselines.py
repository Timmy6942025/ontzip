#!/usr/bin/env python3
"""POD5 native-codec baselines: POD5 VBZ, FLAC -8, zstd -22.

Subcommands:
  stats <pod5>    print corpus stats (reads, rows, samples, VBZ blob bytes)
  vbz <pod5>      measure POD5 VBZ compress/decompress via the pod5 Python API
  extract <pod5>  write raw little-endian int16 samples to stdout (row order)
  sha <pod5>      print sha256 of the raw little-endian int16 sample stream
"""
import hashlib
import json
import os
import resource
import sys
import time

import numpy as np
import pod5


def iter_reads(path):
    with pod5.Reader(path) as r:
        for read in r.reads():
            yield read


def cmd_stats(path):
    reads = 0
    rows = 0
    samples = 0
    vbz_bytes = 0
    for read in iter_reads(path):
        reads += 1
        for row in read.signal_rows:
            rows += 1
            samples += int(row.sample_count)
            vbz_bytes += int(row.byte_count)
    file_bytes = os.path.getsize(path)
    out = {
        "path": path,
        "file_bytes": file_bytes,
        "reads": reads,
        "rows": rows,
        "samples": samples,
        "vbz_blob_bytes": vbz_bytes,
        "bits_per_sample_file": file_bytes * 8.0 / samples,
        "bits_per_sample_vbz": vbz_bytes * 8.0 / samples,
    }
    print(json.dumps(out, indent=2))


def cmd_vbz(path):
    raw_chunks = []
    orig_bytes = 0
    reads = 0
    rows = 0
    samples = 0
    t0 = time.perf_counter()
    for read in iter_reads(path):
        reads += 1
        for idx, row in enumerate(read.signal_rows):
            rows += 1
            samples += int(row.sample_count)
            orig_bytes += int(row.byte_count)
            raw_chunks.append(np.ascontiguousarray(read.signal_for_chunk(idx), dtype=np.int16))
    read_s = time.perf_counter() - t0
    t1 = time.perf_counter()
    comp_chunks = []
    comp_bytes = 0
    for chunk in raw_chunks:
        c = pod5.vbz_compress_signal(chunk)
        comp_chunks.append(c)
        comp_bytes += int(c.size)
    enc_s = time.perf_counter() - t1
    t2 = time.perf_counter()
    ok = True
    for chunk, c in zip(raw_chunks, comp_chunks):
        d = pod5.vbz_decompress_signal(c, chunk.size)
        if not np.array_equal(d, chunk):
            ok = False
            break
    dec_s = time.perf_counter() - t2
    raw_bytes = samples * 2
    out = {
        "path": path,
        "reads": reads,
        "rows": rows,
        "samples": samples,
        "raw_bytes": raw_bytes,
        "orig_vbz_blob_bytes": orig_bytes,
        "vbz_blob_bytes": comp_bytes,
        "bits_per_sample": comp_bytes * 8.0 / samples,
        "read_s": read_s,
        "read_mbps": raw_bytes / 1e6 / read_s if read_s > 0 else 0.0,
        "enc_s": enc_s,
        "enc_mbps": raw_bytes / 1e6 / enc_s if enc_s > 0 else 0.0,
        "dec_s": dec_s,
        "dec_mbps": raw_bytes / 1e6 / dec_s if dec_s > 0 else 0.0,
        "round_trip": "OK" if ok else "FAIL",
        "peak_rss_mb": resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / (1024.0 * 1024.0),
    }
    print(json.dumps(out, indent=2))


def cmd_extract(path):
    out = sys.stdout.buffer
    for read in iter_reads(path):
        sig = np.ascontiguousarray(read.signal, dtype="<i2")
        out.write(sig.tobytes())
    out.flush()


def cmd_sha(path):
    h = hashlib.sha256()
    for read in iter_reads(path):
        sig = np.ascontiguousarray(read.signal, dtype="<i2")
        h.update(sig.tobytes())
    print(h.hexdigest())


def main():
    if len(sys.argv) != 3:
        print(__doc__, file=sys.stderr)
        sys.exit(2)
    cmd, path = sys.argv[1], sys.argv[2]
    if cmd == "stats":
        cmd_stats(path)
    elif cmd == "vbz":
        cmd_vbz(path)
    elif cmd == "extract":
        cmd_extract(path)
    elif cmd == "sha":
        cmd_sha(path)
    else:
        print(f"unknown command: {cmd}", file=sys.stderr)
        sys.exit(2)


if __name__ == "__main__":
    main()
