#!/usr/bin/env python3
"""Systematic corruption fuzzer for the ontzip container decoder.

Usage:
  fuzz_mutations.py [--bin PATH] [--raw FILE] [--container FILE] [--out results.json]
                    [--random N] [--timeout SEC] [--quick]

If --container is omitted, encodes --raw (or a built-in small payload) with
`enc --codec store` to get a valid base container, then mutates it.
Every mutation is run through `dec` and `info`; crashes/traps/timeouts and
silent corruption are recorded with a repro file.
"""
import argparse
import hashlib
import json
import os
import random
import shutil
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, HERE)
import ref
from run_redteam import run_cmd, classify, sha

BOUND32 = [0, 1, 2, 0x7F, 0x80, 0xFF, 0xFFFF, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFE, 0xFFFFFFFF]
BOUND64 = [0, 1, 0xFF, 0xFFFFFFFF, 0x7FFFFFFFFFFFFFFF, 0x8000000000000000, 0xFFFFFFFFFFFFFFFF]


def make_base(bin_path, raw_path, tmp, codec="store", block_size=None):
    out = os.path.join(tmp, "base.ontz")
    args = [bin_path, "enc", "--codec", codec]
    if block_size:
        args += ["--block-size", str(block_size)]
    args += [raw_path, out]
    r = run_cmd(args, timeout=30)
    v, d = classify(r)
    if v != "ok":
        raise SystemExit(f"base encode failed: {v} {d}")
    dec = os.path.join(tmp, "base.dec")
    r2 = run_cmd([bin_path, "dec", out, dec], timeout=30)
    v2, d2 = classify(r2)
    if v2 != "ok":
        raise SystemExit(f"base decode failed: {v2} {d2}")
    raw = open(raw_path, "rb").read()
    if open(dec, "rb").read() != raw:
        raise SystemExit("base container does not round-trip")
    return out, open(out, "rb").read(), raw


def mutations_for(base, rng, random_n, quick):
    """Yield (label, mutated_bytes)."""
    n = len(base)
    # 1. single-byte XOR 0xFF
    offsets = list(range(n)) if (not quick and n <= 4096) else \
        sorted(set(list(range(min(n, 128))) + list(range(max(0, n - 128), n)) +
                   rng.sample(range(n), min(n, 256))))
    for off in offsets:
        m = bytearray(base)
        m[off] ^= 0xFF
        yield f"xor_ff@{off}", bytes(m)
    # 2. single-bit flips (sampled)
    bit_offsets = list(range(n)) if (not quick and n <= 512) else \
        sorted(set(list(range(min(n, 64))) + list(range(max(0, n - 64), n)) +
                   rng.sample(range(n), min(n, 128))))
    for off in bit_offsets:
        for bit in (0, 7):
            m = bytearray(base)
            m[off] ^= (1 << bit)
            yield f"bit{bit}@{off}", bytes(m)
    # 3. truncations
    if not quick and n <= 1024:
        truncs = list(range(n))
    else:
        truncs = sorted(set(list(range(min(n, 64))) + list(range(max(0, n - 64), n)) +
                            [rng.randrange(n) for _ in range(128)]))
    for L in truncs:
        yield f"truncate@{L}", base[:L]
    # 4. extensions
    for extra in (b"\x00", b"\xff", b"garbage!", b"\x00" * 16):
        yield f"append_{len(extra)}", base + extra
    # 5. targeted field mutations (raw bytes, no checksum recompute)
    try:
        parsed = ref.parse_container(base)
    except Exception:
        parsed = None
    if parsed:
        # file header fields: version(4), codec(5), flags(6..8), block_size(8..12), reserved(12..16)
        for off, width, name, vals in [
            (4, 1, "hdr_version", [0, 2, 255]),
            (5, 1, "hdr_codec", [0, 1, 2, 3, 4, 255]),
            (6, 2, "hdr_flags", [0, 1, 0xFFFF]),
            (8, 4, "hdr_block_size", BOUND32),
            (12, 4, "hdr_reserved", BOUND32),
        ]:
            for val in vals:
                m = bytearray(base)
                m[off:off + width] = val.to_bytes(width, "little")
                yield f"{name}={val}", bytes(m)
        # block header fields of block 0
        boff = 16
        for off, width, name, vals in [
            (boff + 4, 1, "blk_codec", [0, 1, 2, 3, 4, 255]),
            (boff + 5, 1, "blk_flags", [0, 1, 0xFF]),
            (boff + 6, 2, "blk_hdr_len", [0, 1, 39, 40, 41, 0xFFFF]),
            (boff + 8, 4, "blk_seq", BOUND32),
            (boff + 12, 4, "blk_raw_len", BOUND32),
            (boff + 16, 4, "blk_comp_len", BOUND32),
            (boff + 20, 4, "blk_raw_crc", [0, 1, 0xFFFFFFFF]),
            (boff + 24, 4, "blk_comp_crc", [0, 1, 0xFFFFFFFF]),
            (boff + 28, 8, "blk_raw_xxh", BOUND64),
            (boff + 36, 4, "blk_reserved", BOUND32),
        ]:
            for val in vals:
                m = bytearray(base)
                m[off:off + width] = val.to_bytes(width, "little")
                yield f"{name}={val}", bytes(m)
        # footer fields
        if parsed["has_index"]:
            fstart = n - (32 + 24 * len(parsed["blocks"]))
            for off, width, name, vals in [
                (fstart + 4, 8, "idx_nblocks", BOUND64),
                (fstart + 12, 8, "idx_off0", BOUND64),
                (fstart + 20, 4, "idx_complen0", BOUND32),
                (fstart + 24, 4, "idx_rawlen0", BOUND32),
                (fstart + 28, 4, "idx_rawcrc0", [0, 1, 0xFFFFFFFF]),
                (fstart + 32, 1, "idx_codec0", [0, 1, 2, 3, 255]),
                (fstart + 33, 1, "idx_flags0", [0, 1, 255]),
                (fstart + 34, 2, "idx_reserved0", [0, 1, 0xFFFF]),
                (n - 20, 4, "footer_crc", [0, 1, 0xFFFFFFFF]),
                (n - 16, 8, "footer_total_len", BOUND64),
            ]:
                for val in vals:
                    m = bytearray(base)
                    m[off:off + width] = val.to_bytes(width, "little")
                    yield f"{name}={val}", bytes(m)
    # 6. random multi-byte mutations
    for i in range(random_n):
        m = bytearray(base)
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
    ap.add_argument("--raw", default=None)
    ap.add_argument("--container", default=None)
    ap.add_argument("--out", default=os.path.join(HERE, "..", "build", "fuzz_results.json"))
    ap.add_argument("--random", type=int, default=1000)
    ap.add_argument("--timeout", type=float, default=10.0)
    ap.add_argument("--quick", action="store_true")
    ap.add_argument("--seed", type=int, default=20261225)
    ap.add_argument("--codec", default="store")
    ap.add_argument("--block-size", type=int, default=None)
    ap.add_argument("--limit", type=int, default=0)
    args = ap.parse_args()
    tmp = tempfile.mkdtemp(prefix="ontzip-fuzz-")
    repro_dir = os.path.join(HERE, "..", "build", "fuzz_repro")
    os.makedirs(repro_dir, exist_ok=True)
    try:
        if args.container:
            base = open(args.container, "rb").read()
            raw = b""
            # try to decode base to get expected raw
            dec = os.path.join(tmp, "base.dec")
            r = run_cmd([args.bin, "dec", args.container, dec], timeout=30)
            if r["rc"] == 0 and os.path.exists(dec):
                raw = open(dec, "rb").read()
        else:
            if args.raw is None:
                raw_path = os.path.join(tmp, "raw.bin")
                payload = b"".join(bytes([i % 256]) * 7 for i in range(64))
                open(raw_path, "wb").write(payload)
            else:
                raw_path = args.raw
            _, base, raw = make_base(args.bin, raw_path, tmp, args.codec, args.block_size)
        print(f"base container: {len(base)} bytes, raw: {len(raw)} bytes")
        rng = random.Random(args.seed)
        counts = {}
        findings = []
        total = 0
        for label, mut in mutations_for(base, rng, args.random, args.quick):
            if args.limit and total >= args.limit:
                break
            total += 1
            mpath = os.path.join(tmp, "mut.ontz")
            dpath = os.path.join(tmp, "mut.dec")
            open(mpath, "wb").write(mut)
            if os.path.exists(dpath):
                os.unlink(dpath)
            r = run_cmd([args.bin, "dec", mpath, dpath], timeout=args.timeout)
            v, d = classify(r)
            verdict = None
            if v in ("trap", "crash", "timeout"):
                verdict = v
            elif v == "ok":
                out = open(dpath, "rb").read() if os.path.exists(dpath) else None
                if out is None:
                    verdict = "silent_corruption"
                    d = "exit 0 but no output"
                elif out != raw:
                    verdict = "silent_corruption"
                    d = f"decoded {len(out)} bytes != raw {len(raw)} bytes"
                else:
                    verdict = "accepted_same"
            else:
                verdict = "clean_fail"
            # info check
            ri = run_cmd([args.bin, "info", mpath], timeout=args.timeout)
            vi, di = classify(ri)
            if vi in ("trap", "crash", "timeout"):
                verdict = vi
                d = "info: " + di
            counts[verdict] = counts.get(verdict, 0) + 1
            if verdict in ("trap", "crash", "timeout", "silent_corruption"):
                rid = f"{len(findings):04d}"
                rpath = os.path.join(repro_dir, f"{rid}_{label.replace('/', '_').replace(':', '_')}.ontz")
                open(rpath, "wb").write(mut)
                findings.append(dict(id=rid, label=label, verdict=verdict, detail=d,
                                     repro=rpath, size=len(mut)))
                print(f"[{verdict}] {label}: {d} -> {rpath}")
            if total % 500 == 0:
                print(f"  ... {total} mutations, counts={counts}")
        print(f"total {total} mutations, counts={json.dumps(counts, sort_keys=True)}")
        os.makedirs(os.path.dirname(args.out), exist_ok=True)
        with open(args.out, "w") as f:
            json.dump(dict(base_size=len(base), raw_size=len(raw), total=total,
                           counts=counts, findings=findings), f, indent=1)
        print("wrote", args.out)
        return 1 if findings else 0
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
