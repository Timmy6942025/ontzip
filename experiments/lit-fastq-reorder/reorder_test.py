#!/usr/bin/env python3
"""OReO-style minimizer read reordering test (literature prototype).

Measures DNA-only zstd-12 size and FQZ5 (fastq-cons) size on 16 MiB FASTQ slices
before/after sorting reads by canonical minimizer (k=15, w=10) or first 24 bases.
Permutation cost is estimated as n*log2(n)/8 bytes (uniform permutation).
"""
import gzip, math, os, subprocess, sys, time
import numpy as np
import zstandard as zstd
from numpy.lib.stride_tricks import sliding_window_view

ROOT = "<repo>"
OUT = "/tmp/lit_reorder"
LUT = np.zeros(256, dtype=np.uint8)
for ch, v in zip(b"ACGT", range(4)):
    LUT[ch] = v

def minimizer(s, k=15, w=10):
    b = LUT[np.frombuffer(s, dtype=np.uint8)]
    n = len(b) - k + 1
    if n <= 0:
        return 0
    code = np.zeros(n, dtype=np.uint64); rc = np.zeros(n, dtype=np.uint64)
    for i in range(k):
        code = (code << np.uint64(2)) | b[i:i+n].astype(np.uint64)
        rc = (rc << np.uint64(2)) | (3 - b[k-1-i:k-1-i+n]).astype(np.uint64)
    can = np.minimum(code, rc)
    if n < w:
        return int(can.min())
    return int(sliding_window_view(can, w).min(axis=1).min())

def load_records(path, limit, gz=False):
    op = gzip.open if gz else open
    recs = []; tot = 0
    with op(path, "rb") as f:
        while tot < limit:
            h = f.readline()
            if not h: break
            s = f.readline(); p = f.readline(); q = f.readline()
            rec = h + s + p + q
            recs.append((h, s.strip(), rec)); tot += len(rec)
    return recs

def zsize(seqs, level=12):
    return len(zstd.ZstdCompressor(level=level).compress(b"\n".join(seqs)))

def main():
    os.makedirs(OUT, exist_ok=True)
    for name, path, gz in [("16s", f"{ROOT}/corpora/wave2/bact_16s_barcode05.fastq", False),
                           ("zymo", f"{ROOT}/corpora/wave2/zymo_gut_200k.fastq.gz", True)]:
        recs = load_records(path, 16 * 1024 * 1024, gz)
        n = len(recs); bases = sum(len(r[1]) for r in recs)
        perm = int(n * math.log2(n) / 8)
        print(f"{name}: reads {n} bases {bases} raw {sum(len(r[2]) for r in recs)} perm_est {perm}")
        seqs = [r[1] for r in recs]
        z0 = zsize(seqs)
        order24 = sorted(range(n), key=lambda i: seqs[i][:24])
        z24 = zsize([seqs[i] for i in order24])
        keys = [minimizer(s) for s in seqs]
        order = sorted(range(n), key=lambda i: (keys[i], i))
        zmin = zsize([seqs[i] for i in order])
        print(f"  zstd12 DNA: orig {z0} first24 {z24} ({z24-z0:+d}) minimizer {zmin} ({zmin-z0:+d}); net minimizer {zmin-z0+perm:+d}")
        for tag, order_ in [("orig", list(range(n))), ("first24", order24), ("minim", order)]:
            fp = f"{OUT}/{name}_{tag}.fastq"
            with open(fp, "wb") as o:
                o.write(b"".join(recs[i][2] for i in order_))
            op = f"{OUT}/{name}_{tag}.ontz"
            subprocess.run([f"{ROOT}/build/ontzip", "enc", "--codec", "fastq-cons", "--block-size", "64M",
                            "--threads", "1", fp, op], check=True, stdout=subprocess.DEVNULL)
            print(f"  FQZ5 {tag}: {os.path.getsize(op)}")

if __name__ == "__main__":
    main()
