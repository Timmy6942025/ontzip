#!/usr/bin/env python3
"""Analyze ONTC v1/v2 archive: metadata breakdown, block codecs, member attribution."""
import json
import lzma
import struct
import sys
import zstandard as zstd


def varint(d, pos):
    v = 0
    shift = 0
    while True:
        b = d[pos]
        pos += 1
        v |= (b & 0x7F) << shift
        if not (b & 0x80):
            return v, pos
        shift += 7


def unzigzag(v):
    return (v >> 1) if (v & 1) == 0 else -((v >> 1) + 1)


def parse(path):
    f = open(path, "rb")
    hdr = f.read(96)
    assert hdr[:4] == b"ONTC"
    version = hdr[4]
    flags = hdr[5]
    meta_codec = hdr[6] if version >= 2 else 0
    min_chunk, max_chunk, block_size, n_members, n_refs, n_chunks, n_blocks = struct.unpack_from("<7I", hdr, 8)
    meta_off, meta_comp_len, meta_raw_len, data_off = struct.unpack_from("<4Q", hdr, 40)
    hcrc, mcrc = struct.unpack_from("<2I", hdr, 80)
    f.seek(meta_off)
    mcomp = f.read(meta_comp_len)
    if meta_codec == 1:
        meta = lzma.decompress(mcomp, format=lzma.FORMAT_ALONE)
    else:
        meta = zstd.ZstdDecompressor().decompress(mcomp, max_output_size=meta_raw_len)
    assert len(meta) == meta_raw_len
    pos = 0
    nm, nr, nc, nb = struct.unpack_from("<4I", meta, pos)
    pos += 16
    assert (nm, nr, nc, nb) == (n_members, n_refs, n_chunks, n_blocks)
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
        ids = []
        if version == 1:
            ids = list(struct.unpack_from(f"<{nch}I", meta, pos)); pos += 4 * nch
        else:
            prev = 0
            for _ in range(nch):
                v, pos = varint(meta, pos)
                cid = prev + unzigzag(v)
                ids.append(cid)
                prev = cid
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
                        "flags": mflags, "raw_size": raw_size, "content_size": content_size,
                        "logical_size": logical_size, "sha256": sha, "chunk_sha256": csha,
                        "logical_sha256": lsha, "chunk_ids": ids, "recipe": rec,
                        "codec_name": codec_name, "ref_name": ref_name, "needed_contigs": needed})
    member_end = pos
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
    refs_end = pos
    chunks = []
    if version == 1:
        ct = meta[pos:pos + nc * 32]; pos += nc * 32
        for i in range(nc):
            raw_len, block_id, off, crc = struct.unpack_from("<4I", ct, i * 32 + 16)
            chunks.append({"raw_len": raw_len, "block_id": block_id, "off": off, "crc": crc})
    else:
        lens = struct.unpack_from(f"<{nc}I", meta, pos); pos += 4 * nc
        chunks = [{"raw_len": l} for l in lens]
    chunks_end = pos
    bt = meta[pos:pos + nb * 24]; pos += nb * 24
    assert pos == len(meta), (pos, len(meta))
    blocks = []
    for i in range(nb):
        doff, clen, rlen = struct.unpack_from("<QII", bt, i * 24)
        codec, bflags, res, crc = struct.unpack_from("<BBHI", bt, i * 24 + 16)
        blocks.append({"data_off": doff, "comp_len": clen, "raw_len": rlen, "codec": codec, "crc": crc})
    if version == 2:
        bi = 0
        off = 0
        braw = blocks[0]["raw_len"] if blocks else 0
        for c in chunks:
            while bi < len(blocks) and off >= braw:
                bi += 1
                off = 0
                braw = blocks[bi]["raw_len"] if bi < len(blocks) else 0
            assert bi < len(blocks) and off + c["raw_len"] <= braw
            c["block_id"] = bi
            c["off"] = off
            off += c["raw_len"]
        assert (bi == len(blocks) - 1 and off == braw) if chunks else len(blocks) == 0
    return {"path": path, "file_size": f.seek(0, 2), "version": version, "flags": flags,
            "meta_codec": meta_codec, "min_chunk": min_chunk, "max_chunk": max_chunk,
            "block_size": block_size, "meta_off": meta_off, "meta_comp_len": meta_comp_len,
            "meta_raw_len": meta_raw_len, "data_off": data_off, "members": members, "refs": refs,
            "chunks": chunks, "blocks": blocks, "meta_raw": meta,
            "section_sizes": {"counts": 16, "members": member_end - 16, "refs": refs_end - member_end,
                              "chunk_table": chunks_end - refs_end, "block_table": len(bt)}}


def main():
    path = sys.argv[1]
    a = parse(path)
    nc, nb = len(a["chunks"]), len(a["blocks"])
    print(f"archive {path} size={a['file_size']} version={a['version']} meta_codec={a['meta_codec']} members={len(a['members'])} refs={len(a['refs'])} chunks={nc} blocks={nb}")
    print(f"metadata raw={a['meta_raw_len']} comp={a['meta_comp_len']} sections={a['section_sizes']}")
    codecs = {0: "raw", 1: "zstd", 2: "lzma"}
    for c in (0, 1, 2):
        bl = [b for b in a["blocks"] if b["codec"] == c]
        print(f"blocks codec={codecs[c]}: count={len(bl)} raw={sum(b['raw_len'] for b in bl)} comp={sum(b['comp_len'] for b in bl)}")
    first_owner = {}
    for mi, m in enumerate(a["members"]):
        for cid in m["chunk_ids"]:
            if cid not in first_owner:
                first_owner[cid] = mi
    est = [0.0] * len(a["members"])
    zraw = [0] * len(a["members"])
    for bi, b in enumerate(a["blocks"]):
        by_owner = {}
        for cid, c in enumerate(a["chunks"]):
            if c["block_id"] == bi:
                o = first_owner.get(cid)
                by_owner[o] = by_owner.get(o, 0) + c["raw_len"]
        tot = sum(by_owner.values())
        if tot == 0:
            continue
        for o, raw_in_block in by_owner.items():
            if o is not None:
                est[o] += b["comp_len"] * raw_in_block / tot
                if b["codec"] != 0:
                    zraw[o] += raw_in_block
    for mi, m in enumerate(a["members"]):
        ref = sum(a["chunks"][c]["raw_len"] for c in m["chunk_ids"])
        print(f"  member[{mi}] {m['path']} kind={m['kind']} recipe={m['outer_recipe']} codec={m['codec_name']} raw={m['raw_size']} content={m['content_size']} logical={m['logical_size']} chunks={len(m['chunk_ids'])} recipe_bytes={len(m['recipe'])} ref_bytes={ref} archive_est={est[mi]:.0f} comp_block_raw={zraw[mi]}")


if __name__ == "__main__":
    main()
