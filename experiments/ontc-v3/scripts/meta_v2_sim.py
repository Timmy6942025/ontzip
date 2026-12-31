#!/usr/bin/env python3
"""Build the exact ONTC v2 metadata bytes for a v1 archive's members/chunks/blocks and measure
compressed sizes with zstd -19 (CLI) and the vendored-LZMA lzc tool (writer params:
dict=next_pow2(n) <= 16 MiB, lc=3 lp=0 pb=2, fb=273, bt4)."""
import os
import struct
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ontc_blocks as ob


def varint(v):
    out = bytearray()
    while v >= 0x80:
        out.append((v & 0x7F) | 0x80)
        v >>= 7
    out.append(v)
    return bytes(out)


def zigzag(d):
    return d * 2 if d >= 0 else -d * 2 - 1


def build_v2_meta(a):
    meta = bytearray()
    meta += struct.pack("<4I", len(a["members"]), len(a["refs"]), len(a["chunks"]), len(a["blocks"]))
    for m in a["members"]:
        p = m["path"].encode()
        meta += struct.pack("<H", len(p)) + p
        meta += struct.pack("<4B", m["kind"], m["content_codec"], m["outer_recipe"], 0)
        meta += struct.pack("<3Q", m["raw_size"], m["content_size"], m["logical_size"])
        meta += bytes.fromhex(m["sha256"]) + bytes.fromhex(m["chunk_sha256"]) + bytes.fromhex(m["logical_sha256"])
        ids = m["chunk_ids"]
        meta += struct.pack("<I", len(ids))
        prev = 0
        for cid in ids:
            meta += varint(zigzag(cid - prev))
            prev = cid
        meta += struct.pack("<I", len(m["recipe"])) + m["recipe"]
        cn = m["codec_name"].encode()
        meta += struct.pack("<H", len(cn)) + cn
        rn = m["ref_name"].encode()
        meta += struct.pack("<H", len(rn)) + rn
        meta += struct.pack("<H", len(m["needed_contigs"]))
        for c in m["needed_contigs"]:
            cb = c.encode()
            meta += struct.pack("<H", len(cb)) + cb
    for r in a["refs"]:
        n = r["name"].encode()
        meta += struct.pack("<H", len(n)) + n
        meta += bytes.fromhex(r["sha256"])
        meta += struct.pack("<QII", r["size"], r["member_index"], len(r["contigs"]))
        for c in r["contigs"]:
            cb = c["name"].encode()
            meta += struct.pack("<H", len(cb)) + cb
            meta += struct.pack("<Q", c["len"]) + bytes.fromhex(c["sha256"])
            meta += struct.pack("<QQ", c["off"], c["file_len"])
    for c in a["chunks"]:
        meta += struct.pack("<I", c["raw_len"])
    for b in a["blocks"]:
        meta += struct.pack("<QIIBBHI", b["data_off"], b["comp_len"], b["raw_len"], b["codec"], 0, 0, b["crc"])
    return bytes(meta)


def main():
    path = sys.argv[1]
    lzc = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "lzc")
    a = ob.parse_meta(path)
    v2 = build_v2_meta(a)
    tmp = "/tmp/meta_v2_sim.bin"
    open(tmp, "wb").write(v2)
    z = subprocess.run(["zstd", "-19", "-c", tmp], stdout=subprocess.PIPE).stdout
    l = subprocess.run([lzc, "c", tmp], stdout=subprocess.PIPE).stdout if os.path.exists(lzc) else b""
    best = min(len(z), len(l)) if l else len(z)
    print(f"archive {path} version={a['version']} meta_raw_v1={a['meta_raw_len']} meta_comp_v1={a['meta_comp_len']}")
    print(f"v2 metadata raw={len(v2)} zstd19={len(z)} lzma={len(l) if l else 'n/a'} best={best} codec={'lzma' if l and len(l) < len(z) else 'zstd'}")
    print(f"v2 metadata format delta vs v1 comp: {best - a['meta_comp_len']}")
    os.unlink(tmp)


if __name__ == "__main__":
    main()
