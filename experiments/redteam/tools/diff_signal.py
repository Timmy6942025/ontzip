#!/usr/bin/env python3
"""Differential test of the signal decoder against the independent Python model.

Encodes ONTR inputs with Python rANS (and rice with fixed ktab), wraps in a container
with correct raw CRC32C/XXH64, runs `ontzip dec`, and compares output byte-for-byte.
Also tests multi-block containers (block 0 with ONTR header, blocks 1..N headerless).
"""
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
import ref_signal as rs
from run_redteam import run_cmd, classify

BIN = os.path.join(ROOT, "build", "ontzip")
CASES = os.path.join(HERE, "..", "build", "cases", "signal")


def i16s(vals):
    return struct.pack("<%dh" % len(vals), *vals)


def make_container(blocks, codec=ref.CODEC_SIGNAL):
    """blocks: list of (raw_block, payload)."""
    out = bytearray(ref.file_header(codec=codec, flags=0))
    for seq, (raw, payload) in enumerate(blocks):
        hdr = ref.block_header(codec, len(raw), len(payload), ref.crc32c(raw),
                               ref.crc32c(payload), ref.xxh64(raw), seq=seq)
        out += hdr + payload
    return bytes(out)


def split_ontr_blocks(raw, block_size):
    """Split ONTR raw into record-aligned blocks; block 0 keeps the 16-byte header."""
    if len(raw) < 16 or raw[:4] != b"ONTR":
        raise ValueError("not ONTR")
    pos = 16
    blocks = []
    start = 0
    while pos < len(raw):
        if pos + 54 > len(raw):
            raise ValueError("truncated meta")
        n = struct.unpack_from("<I", raw, pos + 50)[0]
        rec_len = 54 + n * 2
        if pos + rec_len > len(raw):
            raise ValueError("truncated samples")
        pos += rec_len
        if pos - start >= block_size:
            blocks.append(raw[start:pos])
            start = pos
    if start < len(raw):
        blocks.append(raw[start:])
    return blocks


def run_case(name, raw, mode, ktab=None, block_size=None, tmp=None):
    if block_size is None:
        blocks_raw = [raw]
    else:
        blocks_raw = split_ontr_blocks(raw, block_size)
    blocks = []
    for i, rb in enumerate(blocks_raw):
        if mode == "rans":
            payload = rs.rans_encode_body(rb)
        else:
            payload = rs.rice_encode_body(rb, ktab)
        blocks.append((rb, payload))
    data = make_container(blocks)
    p = os.path.join(tmp, name + ".ontz")
    o = os.path.join(tmp, name + ".out")
    open(p, "wb").write(data)
    if os.path.exists(o):
        os.unlink(o)
    r = run_cmd([BIN, "dec", p, o], timeout=30)
    v, d = classify(r)
    if v != "ok":
        return ("fail", f"dec {v}: {d}")
    out = open(o, "rb").read()
    if out != raw:
        # find first diff
        n = min(len(out), len(raw))
        first = next((i for i in range(n) if out[i] != raw[i]), n)
        return ("mismatch", f"len {len(out)} vs {len(raw)}, first diff at {first}")
    return ("ok", f"{len(raw)} bytes, {len(blocks)} blocks")


def main():
    tmp = tempfile.mkdtemp(prefix="ontzip-diffsig-")
    try:
        cases = []
        # generated valid ONTR cases
        for fn in sorted(os.listdir(CASES)):
            if fn.endswith(".ontr") and "readid_ontr" not in fn:
                raw = open(os.path.join(CASES, fn), "rb").read()
                # skip invalid ones (parse_ontr raises)
                try:
                    ref.parse_ontr(raw)
                except Exception:
                    continue
                cases.append((fn, raw))
        # synthetic edge cases
        rng = random.Random(123)
        cases.append(("syn_1read_1smp", ref.ontr_file([ref.ontr_read(samples=i16s([0]))])))
        cases.append(("syn_1read_0smp", ref.ontr_file([ref.ontr_read(samples=b"", n_samples=0)])))
        cases.append(("syn_0reads", ref.ontr_file([])))
        cases.append(("syn_esc_minmax", ref.ontr_file([ref.ontr_read(
            samples=i16s([-32768, 32767] * 300))])))
        cases.append(("syn_esc_alt", ref.ontr_file([ref.ontr_read(
            samples=i16s([(-32768 if i % 2 else 32767) for i in range(500)]))])))
        cases.append(("syn_noise_2k", ref.ontr_file([ref.ontr_read(
            samples=i16s([rng.randint(-32768, 32767) for _ in range(2000)]))])))
        cases.append(("syn_walk_5k", ref.ontr_file([ref.ontr_read(
            samples=i16s([max(-32768, min(32767, (i * 37) % 2000 - 1000)) for i in range(5000)]))])))
        # multi-record with n=0 in the middle
        recs = [ref.ontr_read(samples=i16s([1, 2, 3])),
                ref.ontr_read(samples=b"", n_samples=0),
                ref.ontr_read(samples=i16s([-5, 5] * 50))]
        cases.append(("syn_3rec_n0mid", ref.ontr_file(recs)))
        # multi-block split cases
        many = [ref.ontr_read(read_id=bytes([i]) * 16,
                              samples=i16s([((i * 17 + j * 3) % 400) - 200 for j in range(200)]))
                for i in range(12)]
        cases.append(("syn_12reads_200smp", ref.ontr_file(many)))

        results = []
        for name, raw in cases:
            for mode in ("rans", "rice"):
                if mode == "rice":
                    ktabs = [[k] * 32 for k in (0, 1, 3, 8, 16)]
                    ktabs.append([(i * 7) % 17 for i in range(32)])
                else:
                    ktabs = [None]
                for kt in ktabs:
                    tag = f"{name}:{mode}" + (f":k{kt[0]}" if kt and len(set(kt)) == 1 else
                                              (":kmix" if kt else ""))
                    st, detail = run_case(tag.replace(":", "_"), raw, mode, kt, None, tmp)
                    results.append((tag, st, detail))
                    if st != "ok":
                        print(f"[{st}] {tag}: {detail}")
            # multi-block (block-size 1024) for inputs > 1024 bytes
            if len(raw) > 1024:
                for mode in ("rans", "rice"):
                    kt = [3] * 32 if mode == "rice" else None
                    tag = f"{name}:{mode}:mb1024"
                    st, detail = run_case(tag.replace(":", "_"), raw, mode, kt, 1024, tmp)
                    results.append((tag, st, detail))
                    if st != "ok":
                        print(f"[{st}] {tag}: {detail}")
        ok = sum(1 for _, st, _ in results if st == "ok")
        bad = [r for r in results if r[1] != "ok"]
        print(f"differential signal: {ok}/{len(results)} ok, {len(bad)} failed")
        return 1 if bad else 0
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
