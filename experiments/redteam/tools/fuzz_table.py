#!/usr/bin/env python3
"""Fuzz the PQTZ table codec (`ontzip table enc|dec`): file-level mutations of a
valid PQTZ archive (truncations, byte flips, appends, random edits) plus
payload-region mutations. Any trap, crash, timeout or silent corruption is
recorded with a repro file.

Usage:
  fuzz_table.py [--bin PATH] [--random N] [--timeout SEC] [--out results.json]
                [--seed N] [--quick]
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
from run_redteam import run_cmd, classify

SERIOUS = ("trap", "crash", "timeout", "silent_corruption")
T_STRING, T_INT64, T_DOUBLE, T_BOOL, T_BINARY = 0, 1, 2, 3, 4


def pqt0(n_rows, cols):
    b = bytearray(b"PQT0" + struct.pack("<QI", n_rows, len(cols)))
    for name, typ, _ in cols:
        nb = name.encode()
        b += struct.pack("<H", len(nb)) + nb + bytes([typ])
    for _, _, pay in cols:
        b += struct.pack("<Q", len(pay)) + pay
    return bytes(b)


def str_col(vals):
    out = bytearray()
    for v in vals:
        out += struct.pack("<I", len(v)) + v
    return bytes(out)


def make_base():
    rows = 16
    return pqt0(rows, [
        ("name", T_STRING, str_col([f"read{i}".encode() for i in range(rows)])),
        ("seq", T_STRING, str_col([(b"ACGT" * (i + 1)) for i in range(rows)])),
        ("pos", T_INT64, b"".join(struct.pack("<q", i * 1000 - 5) for i in range(rows))),
        ("val", T_DOUBLE, b"".join(struct.pack("<d", i * 0.5 - 1.25) for i in range(rows))),
        ("flag", T_BOOL, bytes([i % 2 for i in range(rows)])),
        ("blob", T_BINARY, str_col([bytes([i, 0, 255]) for i in range(rows)])),
    ])


def mutations(data, rng, random_n, quick):
    n = len(data)
    if not quick and n <= 2048:
        truncs = list(range(n))
        offs = list(range(n))
    else:
        truncs = sorted(set(list(range(min(n, 96))) + list(range(max(0, n - 96), n)) +
                            [rng.randrange(n) for _ in range(96)]))
        offs = sorted(set(list(range(min(n, 96))) + list(range(max(0, n - 96), n)) +
                          rng.sample(range(n), min(n, 192))))
    for L in truncs:
        yield f"trunc@{L}", data[:L]
    for off in offs:
        m = bytearray(data)
        m[off] ^= 0xFF
        yield f"xor_ff@{off}", bytes(m)
    for off in offs[:48]:
        for bit in (0, 7):
            m = bytearray(data)
            m[off] ^= (1 << bit)
            yield f"bit{bit}@{off}", bytes(m)
    for extra in (b"\x00", b"\xff", b"garbage!", b"\x00" * 16):
        yield f"append_{len(extra)}", data + extra
    for i in range(random_n):
        m = bytearray(data)
        k = rng.randint(1, min(8, max(1, n)))
        desc = []
        for _ in range(k):
            off = rng.randrange(n)
            val = rng.randrange(256)
            m[off] = val
            desc.append(f"{off}:{val}")
        yield "rand_" + ",".join(desc[:4]), bytes(m)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default=os.path.join(ROOT, "build", "ontzip"))
    ap.add_argument("--random", type=int, default=200)
    ap.add_argument("--timeout", type=float, default=10.0)
    ap.add_argument("--out", default=os.path.join(HERE, "..", "build", "fuzz_table.json"))
    ap.add_argument("--seed", type=int, default=20261227)
    ap.add_argument("--quick", action="store_true")
    args = ap.parse_args()
    tmp = tempfile.mkdtemp(prefix="ontzip-fuzz-table-")
    repro_dir = os.path.join(HERE, "..", "build", "fuzz_repro")
    os.makedirs(repro_dir, exist_ok=True)
    try:
        raw = make_base()
        raw_path = os.path.join(tmp, "base.pqt0")
        open(raw_path, "wb").write(raw)
        counts = {}
        findings = []
        total = 0

        def note(verdict, label, detail, repro_bytes=None):
            counts[verdict] = counts.get(verdict, 0) + 1
            if verdict in SERIOUS:
                rid = f"{len(findings):04d}"
                rpath = os.path.join(repro_dir, f"table_{rid}_{label.replace('/', '_').replace(':', '_').replace('@', '_')}.pqtz")
                if repro_bytes is not None:
                    open(rpath, "wb").write(repro_bytes)
                findings.append(dict(id=rid, label=label, verdict=verdict, detail=detail, repro=rpath))
                print(f"[{verdict}] {label}: {detail[:160]} -> {rpath}")

        for mode in ("auto", "columnar"):
            base_path = os.path.join(tmp, f"base_{mode}.pqtz")
            r = run_cmd([args.bin, "table", "enc", "--mode", mode, raw_path, base_path], timeout=30)
            v, d = classify(r)
            if v != "ok":
                raise SystemExit(f"base table encode ({mode}) failed: {v} {d}")
            base = open(base_path, "rb").read()
            print(f"base {mode}: {len(base)} bytes (raw {len(raw)})")
            rng = random.Random(args.seed)
            mut_path = os.path.join(tmp, "mut.pqtz")
            out_path = os.path.join(tmp, "mut.out")
            for label, mut in mutations(base, rng, args.random, args.quick):
                total += 1
                open(mut_path, "wb").write(mut)
                if os.path.exists(out_path):
                    os.unlink(out_path)
                rr = run_cmd([args.bin, "table", "dec", mut_path, out_path], timeout=args.timeout)
                vv, dd = classify(rr)
                if vv in ("trap", "crash", "timeout"):
                    note(vv, f"{mode}:{label}", "dec: " + dd, mut)
                    continue
                if vv == "clean_fail":
                    note("clean_fail", f"{mode}:{label}", dd)
                    continue
                out = open(out_path, "rb").read() if os.path.exists(out_path) else None
                if out == raw:
                    note("accepted_same", f"{mode}:{label}", "round-tripped")
                else:
                    note("silent_corruption", f"{mode}:{label}",
                         f"decoded {len(out) if out is not None else 'missing'} != raw {len(raw)}", mut)
                if total % 500 == 0:
                    print(f"  ... {total} mutations, counts={counts}")

        print(f"total {total} mutations, counts={json.dumps(counts, sort_keys=True)}")
        os.makedirs(os.path.dirname(args.out), exist_ok=True)
        with open(args.out, "w") as f:
            json.dump(dict(raw_size=len(raw), mutations=total, counts=counts, findings=findings), f, indent=1)
        print("wrote", args.out)
        return 1 if findings else 0
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
