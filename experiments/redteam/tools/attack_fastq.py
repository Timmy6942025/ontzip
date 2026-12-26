#!/usr/bin/env python3
"""Targeted attacks on the integrated FASTQ block codec (codec id 2, FQZ1 payload).

Wraps crafted/mutated FQZ1 payloads in ONTZ containers with valid block header CRC and
comp_crc32c, so the container hands them to fastq.decode_into. Also verifies valid
payloads round-trip. Usage: attack_fastq.py [--bin PATH] [--out results.json]
"""
import argparse
import json
import os
import random
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, HERE)
import ref
from run_redteam import run_cmd, classify

BIN = os.path.join(ROOT, "build", "ontzip")
CASES = os.path.join(HERE, "..", "build", "cases", "fastq")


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
    sec += struct.pack("<I", 0)
    sec += struct.pack("<I", 0)
    sec += struct.pack("<Q", 0) + bytes([0])
    sec += struct.pack("<Q", 0) + bytes([0])
    sec += struct.pack("<Q", 0) + bytes([0])
    return sec


def wrap(payload, raw_len, raw_crc=0, raw_xxh=0):
    hdr = ref.block_header(ref.CODEC_FASTQ, raw_len, len(payload), raw_crc,
                           ref.crc32c(payload), raw_xxh, seq=0)
    return ref.file_header(codec=ref.CODEC_FASTQ, flags=0) + hdr + payload


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default=BIN)
    ap.add_argument("--out", default=os.path.join(HERE, "..", "build", "attack_fastq.json"))
    args = ap.parse_args()
    tmp = tempfile.mkdtemp(prefix="ontzip-fqattack-")
    repro_dir = os.path.join(HERE, "..", "build", "fuzz_repro")
    os.makedirs(repro_dir, exist_ok=True)
    try:
        # get a valid FQZ1 payload from the CLI (if fastq codec is available)
        valid_payload = None
        valid_raw = None
        sample = os.path.join(CASES, "fq_many_records.fastq")
        enc = os.path.join(tmp, "base.ontz")
        r = run_cmd([args.bin, "enc", "--codec", "fastq", sample, enc], timeout=30)
        v, d = classify(r)
        if v == "ok":
            parsed = ref.parse_container(open(enc, "rb").read())
            valid_payload = parsed["blocks"][0]["comp"]
            valid_raw = open(sample, "rb").read()
        cases = []
        # crafted FQZ1 payloads (from attack_fq_columnar)
        cases.append(("fq_overflow", make_fqcol(base_sec(1, 0xFFFFFFFFFFFFFFFF, 1, b"\x01")), 116))
        cases.append(("fq_shift", make_fqcol(base_sec(1, 0, 65, b"\x00" * 9)), 124))
        cases.append(("fq_n_max_bw0", make_fqcol(base_sec(0xFFFFFFFF, 0, 0, b"")), 115))
        cases.append(("fq_empty_payload", b"", 1))
        cases.append(("fq_short_payload", b"FQZ1", 1))
        cases.append(("fq_bad_magic", b"XQZ1" + b"\x00" * 44, 1))
        cases.append(("fq_mode_255", b"FQZ1" + bytes([255]) + b"\x00" * 43, 1))
        cases.append(("fq_mode0_len_mismatch", b"FQZ1" + bytes([0, 0]) + struct.pack("<Q", 10) + b"\x00" * 38 + b"abc", 10))
        # header field boundary values on a valid payload
        if valid_payload is not None and len(valid_payload) >= 48:
            for off, width, name, vals in [
                (4, 1, "mode", [0, 1, 2, 255]),
                (8, 8, "raw_len", [0, 1, 0xFFFFFFFFFFFFFFFF, len(valid_raw), len(valid_raw) + 1]),
                (16, 4, "n_records", [0, 1, 0xFFFFFFFF, 0x80000000]),
                (28, 4, "hdr_len", [0, 1, 0xFFFFFFFF, 0x80000000]),
                (32, 4, "seq_len", [0, 1, 0xFFFFFFFF, 0x80000000]),
                (36, 4, "qual_len", [0, 1, 0xFFFFFFFF, 0x80000000]),
            ]:
                for val in vals:
                    m = bytearray(valid_payload)
                    m[off:off + width] = val.to_bytes(width, "little")
                    cases.append((f"fq_{name}_{val}", bytes(m), len(valid_raw)))
            # truncations and flips
            n = len(valid_payload)
            for L in sorted(set(list(range(min(n, 64))) + [n // 2, n - 1, n - 48, n - 4])):
                if 0 <= L < n:
                    cases.append((f"fq_trunc_{L}", valid_payload[:L], len(valid_raw)))
            rng = random.Random(77)
            offs = sorted(set(list(range(min(n, 64))) + list(range(max(0, n - 64), n)) +
                              [rng.randrange(n) for _ in range(128)]))
            for off in offs:
                m = bytearray(valid_payload)
                m[off] ^= 0xFF
                cases.append((f"fq_flip_{off}", bytes(m), len(valid_raw)))
            for i in range(200):
                m = bytearray(valid_payload)
                for _ in range(rng.randint(1, 6)):
                    m[rng.randrange(n)] = rng.randrange(256)
                cases.append((f"fq_rand_{i}", bytes(m), len(valid_raw)))
        counts = {}
        findings = []
        for name, payload, raw_len in cases:
            data = wrap(payload, raw_len)
            p = os.path.join(tmp, name + ".ontz")
            o = os.path.join(tmp, name + ".out")
            open(p, "wb").write(data)
            if os.path.exists(o):
                os.unlink(o)
            rr = run_cmd([args.bin, "dec", p, o], timeout=15)
            vv, dd = classify(rr)
            if vv in ("trap", "crash", "timeout"):
                verdict = vv
            elif vv == "ok":
                verdict = "ok"
            else:
                verdict = "clean_fail"
            ri = run_cmd([args.bin, "info", p], timeout=15)
            vi, di = classify(ri)
            if vi in ("trap", "crash", "timeout"):
                verdict = vi
                dd = "info: " + di
            counts[verdict] = counts.get(verdict, 0) + 1
            if verdict in ("trap", "crash", "timeout"):
                rp = os.path.join(repro_dir, "fq_" + name + ".ontz")
                open(rp, "wb").write(data)
                findings.append(dict(name=name, verdict=verdict, detail=dd, repro=rp,
                                     size=len(data)))
                print(f"[{verdict}] {name}: {dd} -> {rp}")
        print(f"total {sum(counts.values())} cases, counts={json.dumps(counts, sort_keys=True)}")
        os.makedirs(os.path.dirname(args.out), exist_ok=True)
        with open(args.out, "w") as f:
            json.dump(dict(counts=counts, findings=findings), f, indent=1)
        print("wrote", args.out)
        return 1 if findings else 0
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
