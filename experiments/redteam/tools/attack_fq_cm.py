#!/usr/bin/env python3
"""Pre-integration attacks on the candidate FASTQ codec in experiments/fq-cm.

Builds crafted FQCM payloads and pipes them to `experiments/fq-cm/fq_cm dec`.
Also checks round-trip of a zero-length-sequence FASTQ without final newline.
"""
import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
BIN = os.path.join(ROOT, "experiments", "fq-cm", "fq_cm")
OUT = os.path.join(HERE, "..", "build")


def varint(v):
    out = bytearray()
    while v >= 128:
        out.append((v & 0x7F) | 0x80)
        v >>= 7
    out.append(v)
    return bytes(out)


def comp(flags, n, hdr, seq=b"", qual=b"", total=0):
    return b"FQCM" + bytes([1, flags]) + struct.pack("<I", n) + struct.pack("<Q", total) + \
        struct.pack("<I", len(hdr)) + hdr + struct.pack("<I", len(seq)) + seq + \
        struct.pack("<I", len(qual)) + qual


def main():
    os.makedirs(OUT, exist_ok=True)
    cases = []
    # 1. hdr_len = u32::MAX -> read_u32_le(comp, pos) out of bounds
    cases.append(("fqcm_hdr_len_max",
                  b"FQCM" + bytes([1, 0]) + struct.pack("<I", 1) + struct.pack("<Q", 0) +
                  struct.pack("<I", 0xFFFFFFFF) + b"\x00" * 8))
    # 2. seq_len = u32::MAX -> read_u32_le(comp, pos) out of bounds
    cases.append(("fqcm_seq_len_max",
                  b"FQCM" + bytes([1, 0]) + struct.pack("<I", 1) + struct.pack("<Q", 0) +
                  struct.pack("<I", 0) + struct.pack("<I", 0xFFFFFFFF) + b"\x00" * 8))
    # 3. n = u32::MAX -> read_varint out of bounds in dec_headers
    cases.append(("fqcm_n_max",
                  b"FQCM" + bytes([1, 0]) + struct.pack("<I", 0xFFFFFFFF) + struct.pack("<Q", 0) +
                  struct.pack("<I", 0) + struct.pack("<I", 0) + struct.pack("<I", 0) + b"\x00" * 8))
    # 4. template header rl=255 with 1-byte hdr -> dec_headers src[pos] out of bounds
    cases.append(("fqcm_tmpl_rl_max", comp(1, 1, bytes([255]))))
    # 5. raw header hl=255 -> slice out of bounds in dec_headers
    cases.append(("fqcm_raw_hl_max", comp(0, 1, b"\xff\x01")))
    # 6. overlong varint -> shift_out_of_bounds in read_varint
    cases.append(("fqcm_varint_shift", comp(0, 1, b"\x80" * 10, seq=b"\x00" * 128)))
    # 7. times delta overflow -> integer_overflow in dec_headers
    hdr = bytes([0, 0]) + b"\x00" * 32 + varint(0) + varint(0) + varint(0) + varint(0) + \
        varint(0xFFFFFFFFFFFFFFFE) + varint(0xFFFFFFFFFFFFFFFE)
    cases.append(("fqcm_times_overflow", comp(1, 2, hdr)))
    bad = 0
    for name, data in cases:
        p = os.path.join(OUT, name + ".fqcm")
        open(p, "wb").write(data)
        try:
            r = subprocess.run([BIN, "dec"], input=data, capture_output=True, timeout=10)
            rc = r.returncode
            err = r.stderr.decode("utf-8", "replace")
        except subprocess.TimeoutExpired:
            rc = "TIMEOUT"
            err = ""
        trap = (rc == "TIMEOUT" or rc == 101 or (isinstance(rc, int) and rc < 0)
                or "blood trap" in err or "blood failure" in err)
        print(f"{name}: size={len(data)} rc={rc} {'TRAP/FAIL' if trap else 'clean'} "
              f"{err.strip().splitlines()[0] if err.strip() else ''}")
        if trap:
            bad += 1
    # lossy round-trip: zero-length sequence, no final newline
    raw = b"@r1\n\n+\n"
    r = subprocess.run([BIN, "enc"], input=raw, capture_output=True, timeout=10)
    if r.returncode == 0:
        d = subprocess.run([BIN, "dec"], input=r.stdout, capture_output=True, timeout=10)
        out = d.stdout
        print(f"fqcm_zero_len_no_nl: raw={len(raw)} decoded={len(out)} "
              f"{'MISMATCH' if out != raw else 'ok'}")
        if out != raw:
            bad += 1
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
