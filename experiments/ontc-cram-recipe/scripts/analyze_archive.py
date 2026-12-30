#!/usr/bin/env python3
"""Analyze a root ONTC v1 corpus archive: metadata, per-member bytes, block codecs,
cross-member sharing, and estimated per-member archive contribution."""
import json
import struct
import sys
import zstandard as zstd

KIND = {0: "raw", 1: "gzip", 2: "bgzf", 3: "ontz", 4: "ref", 5: "fasta", 6: "bam-fastq", 7: "cram-recipe"}


def parse(path):
    data = open(path, "rb").read()
    if data[:4] != b"ONTC":
        raise SystemExit("bad magic")
    version = data[4]
    flags = data[5]
    min_chunk, max_chunk, block_size, n_members, n_refs, n_chunks, n_blocks = struct.unpack_from("<7I", data, 8)
    meta_off, meta_comp_len, meta_raw_len, data_off = struct.unpack_from("<4Q", data, 40)
    hcrc, mcrc = struct.unpack_from("<2I", data, 80)
    meta = zstd.ZstdDecompressor().decompress(data[meta_off:meta_off + meta_comp_len], max_output_size=meta_raw_len)
    assert len(meta) == meta_raw_len
    pos = 0
    nm, nr, nc, nb = struct.unpack_from("<4I", meta, pos)
    pos += 16
    members = []
    for _ in range(nm):
        (plen,) = struct.unpack_from("<H", meta, pos); pos += 2
        mpath = meta[pos:pos + plen].decode(); pos += plen
        kind, ccodec, recipe, mflags = struct.unpack_from("<4B", meta, pos); pos += 4
        raw_size, content_size, logical_size = struct.unpack_from("<3Q", meta, pos); pos += 24
        sha = meta[pos:pos + 32]; pos += 32
        csha = meta[pos:pos + 32]; pos += 32
        lsha = meta[pos:pos + 32]; pos += 32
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
        members.append({
            "path": mpath, "kind": kind, "kind_name": KIND.get(kind, "?"),
            "content_codec": ccodec, "outer_recipe": recipe, "flags": mflags,
            "raw_size": raw_size, "content_size": content_size, "logical_size": logical_size,
            "sha256": sha.hex(), "chunk_sha256": csha.hex(), "logical_sha256": lsha.hex(),
            "chunk_ids": ids, "recipe": rec, "codec_name": codec_name, "ref_name": ref_name,
            "needed_contigs": needed,
        })
    refs = []
    for _ in range(nr):
        (nlen,) = struct.unpack_from("<H", meta, pos); pos += 2
        name = meta[pos:pos + nlen].decode(); pos += nlen
        sha = meta[pos:pos + 32]; pos += 32
        (size, midx, ncont) = struct.unpack_from("<QII", meta, pos); pos += 16
        contigs = []
        for _ in range(ncont):
            (clen,) = struct.unpack_from("<H", meta, pos); pos += 2
            cn = meta[pos:pos + clen].decode(); pos += clen
            (slen,) = struct.unpack_from("<Q", meta, pos); pos += 8
            ch = meta[pos:pos + 32]; pos += 32
            (coff, cflen) = struct.unpack_from("<QQ", meta, pos); pos += 16
            contigs.append({"name": cn, "len": slen, "sha256": ch.hex(), "off": coff, "file_len": cflen})
        refs.append({"name": name, "sha256": sha.hex(), "size": size, "member_index": midx, "contigs": contigs})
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
        "path": path, "file_size": len(data), "version": version, "flags": flags,
        "min_chunk": min_chunk, "max_chunk": max_chunk, "block_size": block_size,
        "meta_off": meta_off, "meta_comp_len": meta_comp_len, "meta_raw_len": meta_raw_len,
        "data_off": data_off, "members": members, "refs": refs, "chunks": chunks, "blocks": blocks,
        "meta_raw": meta,
    }


def analyze(path):
    a = parse(path)
    chunks = a["chunks"]
    members = a["members"]
    blocks = a["blocks"]
    first_owner = {}
    for mi, m in enumerate(members):
        for cid in m["chunk_ids"]:
            if cid not in first_owner:
                first_owner[cid] = mi
    per_member = []
    for mi, m in enumerate(members):
        ref_bytes = sum(chunks[c]["raw_len"] for c in m["chunk_ids"])
        uniq_bytes = sum(chunks[c]["raw_len"] for c in set(m["chunk_ids"]) if first_owner[c] == mi)
        dup_bytes = ref_bytes - uniq_bytes
        own_dup = ref_bytes - sum(chunks[c]["raw_len"] for c in set(m["chunk_ids"]))
        per_member.append({
            "path": m["path"], "kind": m["kind_name"], "codec_name": m["codec_name"],
            "content_codec": m["content_codec"], "outer_recipe": m["outer_recipe"],
            "raw_size": m["raw_size"], "content_size": m["content_size"],
            "logical_size": m["logical_size"], "n_chunks": len(m["chunk_ids"]),
            "ref_bytes": ref_bytes, "unique_bytes": uniq_bytes,
            "shared_bytes": dup_bytes, "within_member_dup": own_dup,
            "recipe_bytes": len(m["recipe"]), "ref_name": m["ref_name"], "sha256": m["sha256"],
            "archive_bytes_est": 0.0, "zstd_block_raw": 0, "raw_block_raw": 0,
        })
    # attribute block compressed bytes to first-owner members (proportional within block)
    for bi, b in enumerate(blocks):
        by_owner = {}
        for cid, c in enumerate(chunks):
            if c["block_id"] != bi:
                continue
            o = first_owner.get(cid)
            by_owner[o] = by_owner.get(o, 0) + c["raw_len"]
        tot = sum(by_owner.values())
        if tot == 0:
            continue
        for o, raw_in_block in by_owner.items():
            share = b["comp_len"] * raw_in_block / tot
            per_member[o]["archive_bytes_est"] += share
            if b["codec"] == 1:
                per_member[o]["zstd_block_raw"] += raw_in_block
            else:
                per_member[o]["raw_block_raw"] += raw_in_block
    sets = [set(m["chunk_ids"]) for m in members]
    pairs = []
    for i in range(len(members)):
        for j in range(i + 1, len(members)):
            inter = sets[i] & sets[j]
            if inter:
                b = sum(chunks[c]["raw_len"] for c in inter)
                pairs.append({"a": members[i]["path"], "b": members[j]["path"],
                              "shared_bytes": b, "shared_chunks": len(inter)})
    pairs.sort(key=lambda x: -x["shared_bytes"])
    total_ref = sum(p["ref_bytes"] for p in per_member)
    total_unique = sum(c["raw_len"] for c in chunks)
    block_codecs = {"raw": 0, "zstd": 0}
    block_raw = {"raw": 0, "zstd": 0}
    block_comp = {"raw": 0, "zstd": 0}
    for b in blocks:
        k = "zstd" if b["codec"] == 1 else "raw"
        block_codecs[k] += 1
        block_raw[k] += b["raw_len"]
        block_comp[k] += b["comp_len"]
    recipe_stats = {}
    for m in members:
        if m["outer_recipe"] == 2 and len(m["recipe"]) >= 6:
            r = m["recipe"]
            tlen = struct.unpack_from("<H", r, 0)[0]
            pos = 2 + tlen
            nb = struct.unpack_from("<I", r, pos)[0]; pos += 4
            exc = 0
            for _ in range(nb):
                rl, cl = struct.unpack_from("<II", r, pos)
                cid = r[pos + 8]
                pos += 12
                if cid == 2:
                    exc += 1
                    pos += cl
            recipe_stats[m["path"]] = {"blocks": nb, "exceptions": exc, "recipe_bytes": len(r)}
    return {
        "path": a["path"], "file_size": a["file_size"], "min_chunk": a["min_chunk"],
        "max_chunk": a["max_chunk"], "block_size": a["block_size"],
        "meta_raw_len": a["meta_raw_len"], "meta_comp_len": a["meta_comp_len"],
        "n_members": len(members), "n_refs": len(a["refs"]), "n_chunks": len(chunks),
        "n_blocks": len(blocks), "total_ref_bytes": total_ref,
        "total_unique_bytes": total_unique, "dedup_saved_bytes": total_ref - total_unique,
        "blocks": {"count": block_codecs, "raw_bytes": block_raw, "comp_bytes": block_comp},
        "members": per_member, "shared_pairs": pairs[:20], "recipe_stats": recipe_stats,
        "refs": [{"name": r["name"], "size": r["size"], "member_index": r["member_index"],
                  "contigs": [{"name": c["name"], "len": c["len"], "sha256": c["sha256"]} for c in r["contigs"]]}
                 for r in a["refs"]],
    }


def main():
    if len(sys.argv) < 2:
        raise SystemExit("usage: analyze_archive.py <archive.ontc> [--json out.json] [--dump-meta path]")
    a = parse(sys.argv[1])
    if "--dump-meta" in sys.argv:
        open(sys.argv[sys.argv.index("--dump-meta") + 1], "wb").write(a["meta_raw"])
    out = analyze(sys.argv[1])
    if "--json" in sys.argv:
        jp = sys.argv[sys.argv.index("--json") + 1]
        json.dump(out, open(jp, "w"), indent=1)
    print(f"archive {out['path']} size={out['file_size']} members={out['n_members']} refs={out['n_refs']} chunks={out['n_chunks']} blocks={out['n_blocks']}")
    print(f"metadata raw={out['meta_raw_len']} comp={out['meta_comp_len']} ({out['meta_comp_len']*1000/out['file_size']:.2f} permille)")
    print(f"blocks: raw_codec={out['blocks']['count']['raw']} zstd_codec={out['blocks']['count']['zstd']} raw_bytes={out['blocks']['raw_bytes']} comp_bytes={out['blocks']['comp_bytes']}")
    print(f"chunks: referenced={out['total_ref_bytes']} unique={out['total_unique_bytes']} dedup_saved={out['dedup_saved_bytes']}")
    print("members:")
    for p in out["members"]:
        print(f"  {p['path']}: kind={p['kind']} codec={p['codec_name'] or '-'} recipe={p['outer_recipe']} raw={p['raw_size']} content={p['content_size']} chunks={p['n_chunks']} ref={p['ref_bytes']} uniq={p['unique_bytes']} shared={p['shared_bytes']} own_dup={p['within_member_dup']} recipe_bytes={p['recipe_bytes']} archive_est={p['archive_bytes_est']:.0f} (zstd_raw={p['zstd_block_raw']} raw_raw={p['raw_block_raw']})")
    print("top shared pairs:")
    for p in out["shared_pairs"]:
        print(f"  {p['a']} <-> {p['b']}: {p['shared_bytes']} bytes ({p['shared_chunks']} chunks)")
    if out["recipe_stats"]:
        print("bgzf recipes:")
        for k, v in out["recipe_stats"].items():
            print(f"  {k}: blocks={v['blocks']} exceptions={v['exceptions']} recipe_bytes={v['recipe_bytes']}")


if __name__ == "__main__":
    main()
