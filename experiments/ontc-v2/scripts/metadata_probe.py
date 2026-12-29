#!/usr/bin/env python3
"""Measure metadata component sizes and alternate encodings on an ONTC v1 archive."""
import lzma
import struct
import sys
import zstandard as zstd

sys.path.insert(0, __file__.rsplit("/", 1)[0])
from analyze_archive import parse


def main():
    if len(sys.argv) < 2:
        raise SystemExit("usage: metadata_probe.py <archive.ontc>")
    a = parse(sys.argv[1])
    meta = a["meta_raw"]
    nc, nb = len(a["chunks"]), len(a["blocks"])
    nm, nr = len(a["members"]), len(a["refs"])
    # layout: counts(16) + member/ref section + chunk table + block table
    fixed_tail = nc * 32 + nb * 24
    # member/ref section size: find by reconstructing position
    pos = 16
    for m in a["members"]:
        pos += 2 + len(m["path"].encode()) + 4 + 24 + 96 + 4 + 4 * len(m["chunk_ids"]) + 4 + len(m["recipe"]) + 2 + len(m["codec_name"].encode()) + 2 + len(m["ref_name"].encode()) + 2
        for cn in m["needed_contigs"]:
            pos += 2 + len(cn.encode())
    for r in a["refs"]:
        pos += 2 + len(r["name"].encode()) + 32 + 8 + 4 + 4
        for c in r["contigs"]:
            pos += 2 + len(c["name"].encode()) + 8 + 32 + 8 + 8
    section = pos
    chunk_tbl = meta[section:section + nc * 32]
    block_tbl = meta[section + nc * 32:section + nc * 32 + nb * 24]
    print(f"metadata raw={len(meta)} zstd19={len(zstd.ZstdCompressor(level=19).compress(meta))} lzma9e={len(lzma.compress(meta, preset=9 | lzma.PRESET_EXTREME))}")
    print(f"  header+members+refs={section} chunk_table={len(chunk_tbl)} block_table={len(block_tbl)}")
    hashes = b"".join(chunk_tbl[i * 32:i * 32 + 16] for i in range(nc))
    lens = b"".join(chunk_tbl[i * 32 + 16:i * 32 + 20] for i in range(nc))
    bids = b"".join(chunk_tbl[i * 32 + 20:i * 32 + 24] for i in range(nc))
    offs = b"".join(chunk_tbl[i * 32 + 24:i * 32 + 28] for i in range(nc))
    crcs = b"".join(chunk_tbl[i * 32 + 28:i * 32 + 32] for i in range(nc))
    z = lambda b: len(zstd.ZstdCompressor(level=19).compress(b))
    print(f"  chunk fields raw/zstd19: hashes={len(hashes)}/{z(hashes)} lens={len(lens)}/{z(lens)} block_ids={len(bids)}/{z(bids)} offsets={len(offs)}/{z(offs)} crcs={len(crcs)}/{z(crcs)}")
    # simulate v2 chunk table: 12B hash + u32 raw_len (block/offset derived; crc dropped)
    v2 = b"".join(chunk_tbl[i * 32:i * 32 + 12] + chunk_tbl[i * 32 + 16:i * 32 + 20] for i in range(nc))
    v2_keepcrc = b"".join(chunk_tbl[i * 32:i * 32 + 12] + chunk_tbl[i * 32 + 16:i * 32 + 32] for i in range(nc))
    rest = meta[:section] + meta[section + nc * 32:]
    print(f"  sim compact12(no crc, no block/off): chunk_table={len(v2)} total_raw={len(rest)+len(v2)} zstd19={z(rest)+z(v2)} (vs current {z(meta)})")
    print(f"  sim compact12+keepcrc: chunk_table={len(v2_keepcrc)} zstd19={z(rest)+z(v2_keepcrc)}")
    v2var = b"".join(chunk_tbl[i * 32:i * 32 + 12] for i in range(nc))
    lens_var = bytearray()
    for i in range(nc):
        v = struct.unpack_from("<I", chunk_tbl, i * 32 + 16)[0]
        while v >= 0x80:
            lens_var.append((v & 0x7f) | 0x80)
            v >>= 7
        lens_var.append(v)
    print(f"  sim compact12+varint len: chunk_table={len(v2var)+len(lens_var)} zstd19={z(rest)+z(bytes(v2var))+z(bytes(lens_var))}")


if __name__ == "__main__":
    main()
