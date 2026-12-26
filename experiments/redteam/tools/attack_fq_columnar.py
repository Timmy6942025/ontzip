#!/usr/bin/env python3
"""Pre-integration attacks on the candidate FASTQ codec in experiments/fq-columnar.

Builds crafted FQZ1 mode-1 payloads (48-byte fixed header + header/seq/qual sections)
and runs the experiment CLI `experiments/fq-columnar/columnar dec`. Reports traps,
crashes, timeouts, and memory amplification. Does not modify the experiment.
"""
import os
import struct
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
BIN = os.path.join(ROOT, "experiments", "fq-columnar", "columnar")
OUT = os.path.join(HERE, "..", "build")


def make_fqcol(sec, raw_len=None, n_records=1):
    hdr = bytearray(48)
    hdr[0:4] = b"FQZ1"
    hdr[4] = 1
    if raw_len is None:
        raw_len = 48 + len(sec) + 1 + 1
    struct.pack_into("<Q", hdr, 8, raw_len)
    struct.pack_into("<I", hdr, 16, n_records)
    struct.pack_into("<I", hdr, 28, len(sec))
    struct.pack_into("<I", hdr, 32, 1)
    struct.pack_into("<I", hdr, 36, 1)
    return bytes(hdr) + bytes(sec) + b"\x03" + b"\x02"


def base_sec(n=1, len_min=0, len_bw=0, len_bits=b"", flags=3):
    sec = bytearray()
    sec += bytes([flags])
    sec += struct.pack("<I", n)
    sec += struct.pack("<Q", len_min)
    sec += bytes([len_bw])
    sec += len_bits
    sec += b"\x00" * 16
    sec += struct.pack("<I", 0)  # rcnt
    sec += struct.pack("<I", 0)  # scnt
    sec += struct.pack("<Q", 0) + bytes([0])
    sec += struct.pack("<Q", 0) + bytes([0])
    sec += struct.pack("<Q", 0) + bytes([0])
    return sec


def main():
    os.makedirs(OUT, exist_ok=True)
    cases = []
    # 1. len_min = u64::MAX, len_vals=[1] -> sl = len_min + len_vals overflows
    cases.append(("fqcol_overflow", make_fqcol(base_sec(1, 0xFFFFFFFFFFFFFFFF, 1, b"\x01"))))
    # 2. len_bw = 65 -> unpack_bits shifts bit << 64
    cases.append(("fqcol_shift", make_fqcol(base_sec(1, 0, 65, b"\x00" * 9))))
    # 3. n = u32::MAX with len_bw = 0 -> Vec.with_capacity<u64>(n) + push n zeros
    cases.append(("fqcol_oom_max", make_fqcol(base_sec(0xFFFFFFFF, 0, 0, b""))))
    bad = 0
    for name, data in cases:
        p = os.path.join(OUT, name + ".ontz")
        open(p, "wb").write(data)
        t = time.time()
        try:
            r = subprocess.run([BIN, "dec", p, "/tmp/fqcol_attack.out"],
                               capture_output=True, timeout=15)
            rc = r.returncode
            err = r.stderr.decode("utf-8", "replace")
        except subprocess.TimeoutExpired:
            rc = "TIMEOUT"
            err = ""
        dt = time.time() - t
        trap = (rc == "TIMEOUT" or rc == 101 or (isinstance(rc, int) and rc < 0)
                or "blood trap" in err or "blood failure" in err)
        print(f"{name}: size={len(data)} rc={rc} time={dt:.2f}s "
              f"{'TRAP/FAIL' if trap else 'clean'} {err.strip().splitlines()[0] if err.strip() else ''}")
        if trap:
            bad += 1
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
