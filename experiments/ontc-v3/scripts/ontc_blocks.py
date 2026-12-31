#!/usr/bin/env python3
"""Lightweight ONTC v1 reader for block-stream benchmarking (parse header/metadata/block table
without loading the whole archive)."""
import struct
import zstandard as zstd


def parse_meta(path):
    f = open(path, "rb")
    hdr = f.read(96)
    assert hdr[:4] == b"ONTC", "bad magic"
    version = hdr[4]
    flags = hdr[5]
    min_chunk, max_chunk, block_size, n_members, n_refs, n_chunks, n_blocks = struct.unpack_from("<7I", hdr, 8)
    meta_off, meta_comp_len, meta_raw_len, data_off = struct.unpack_from("<4Q", hdr, 40)
    hcrc, mcrc = struct.unpack_from("<2I", hdr, 80)
    f.seek(meta_off)
    mcomp = f.read(meta_comp_len)
    meta = zstd.ZstdDecompressor().decompress(mcomp, max_output_size=meta_raw_len)
    assert len(meta) == meta_raw_len
    pos = 0
    nm, nr, nc, nb = struct.unpack_from("<4I", meta, pos)
    pos += 16
    assert nm == n_members and nr == n_refs and nc == n_chunks and nb == n_blocks
    members = []
    for _ in range(nm):
        (plen,) = struct.unpack_from("<H", meta, pos); pos += 2
        mpath = meta[pos:pos + plen].decode(); pos += plen
        kind, ccodec, recipe, mflags = struct.unpack_from("<4B", meta, pos); pos += 4
        raw_size, content_size, logical_size = struct.unpack_from("<3Q", meta, pos); pos += 24
        sha = meta[pos:pos + 32].hex(); pos += 32
        csha = meta[pos:pos + 32].hex(); pos += 32
        lsha = meta[pos:pos + 32].hex(); pos += 32
        (nch,) = struct.unpack_from("<I", meta, pos); pos += 4
        ids = list(struct.unpack_from(f"<{nch}I", meta, pos)); pos += 4 * nch
        (rlen,) = struct.unpack_from("<I", meta, pos); pos += 4
        rec = meta[pos:pos + rlen]; pos += rlen
        (cnlen,) = struct.unpack_from("<H", meta, pos); pos += 2
        codec_name = meta[pos:pos + cnlen].decode(); pos += cnlen
        (rnlen,) = struct.unpack_from("<H", meta, pos); pos += 2
        ref_name = meta[pos:pos + rnlen].decode(); pos += rnlen
        (nnc,) = struct.unpack_from("<H", meta, pos); pos += 2
        needed = []
        for _ in range(nnc):
            (l,) = struct.unpack_from("<H", meta, pos); pos += 2
            needed.append(meta[pos:pos + l].decode()); pos += l
        members.append({"path": mpath, "kind": kind, "content_codec": ccodec, "outer_recipe": recipe,
                        "raw_size": raw_size, "content_size": content_size, "logical_size": logical_size,
                        "sha256": sha, "chunk_sha256": csha, "logical_sha256": lsha,
                        "chunk_ids": ids, "recipe": rec, "codec_name": codec_name, "ref_name": ref_name,
                        "needed_contigs": needed})
    refs = []
    for _ in range(nr):
        (nlen,) = struct.unpack_from("<H", meta, pos); pos += 2
        name = meta[pos:pos + nlen].decode(); pos += nlen
        sha = meta[pos:pos + 32].hex(); pos += 32
        (size, midx, ncont) = struct.unpack_from("<QII", meta, pos); pos += 16
        contigs = []
        for _ in range(ncont):
            (clen,) = struct.unpack_from("<H", meta, pos); pos += 2
            cn = meta[pos:pos + clen].decode(); pos += clen
            (slen,) = struct.unpack_from("<Q", meta, pos); pos += 8
            ch = meta[pos:pos + 32].hex(); pos += 32
            (coff, cflen) = struct.unpack_from("<QQ", meta, pos); pos += 16
            contigs.append({"name": cn, "len": slen, "sha256": ch, "off": coff, "file_len": cflen})
        refs.append({"name": name, "sha256": sha, "size": size, "member_index": midx, "contigs": contigs})
    chunk_table = meta[pos:pos + nc * 32]; pos += nc * 32
    block_table = meta[pos:pos + nb * 24]; pos += nb * 24
    assert pos == len(meta), (pos, len(meta))
    chunks = []
    for i in range(nc):
        h = chunk_table[i * 32:i * 32 + 16].hex()
        raw_len, block_id, off, crc = struct.unpack_from("<4I", chunk_table, i * 32 + 16)
        chunks.append({"hash": h, "raw_len": raw_len, "block_id": block_id, "off": off, "crc": crc})
    blocks = []
    for i in range(nb):
        doff, clen, rlen = struct.unpack_from("<QII", block_table, i * 24)
        codec, bflags, res, crc = struct.unpack_from("<BBHI", block_table, i * 24 + 16)
        blocks.append({"data_off": doff, "comp_len": clen, "raw_len": rlen, "codec": codec, "crc": crc})
    return {
        "path": path, "file_size": f.seek(0, 2), "version": version, "flags": flags,
        "min_chunk": min_chunk, "max_chunk": max_chunk, "block_size": block_size,
        "meta_off": meta_off, "meta_comp_len": meta_comp_len, "meta_raw_len": meta_raw_len,
        "data_off": data_off, "members": members, "refs": refs, "chunks": chunks, "blocks": blocks,
        "meta_raw": meta, "chunk_table": chunk_table, "block_table": block_table,
    }


def read_block_raw(f, b):
    f.seek(b["data_off"])
    stored = f.read(b["comp_len"])
    if b["codec"] == 1:
        raw = zstd.ZstdDecompressor().decompress(stored, max_output_size=b["raw_len"])
        assert len(raw) == b["raw_len"]
        return raw
    elif b["codec"] == 0:
        return stored
    raise SystemExit(f"unknown block codec {b['codec']}")
