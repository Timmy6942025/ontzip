#!/usr/bin/env python3
"""For an ONTC v2 archive, compute the exact block-compressor contribution: recompress every
LZMA block (codec 2) with zstd -19 (CLI) and compare with the stored size. Blocks stored raw or
zstd are unchanged in a zstd-only writer (same probe gate), so:
  lzma_saving = sum(stored comp_len) - sum(zstd-only block size)
Usage: lzma_vs_zstd.py <archive.ontc> [workers] [out.json]"""
import json
import multiprocessing as mp
import os
import struct
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import analyze_v2 as av


def worker(args):
    path, bi, b = args
    f = open(path, "rb")
    f.seek(b["data_off"])
    comp = f.read(b["comp_len"])
    f.close()
    import lzma
    raw = lzma.decompress(comp, format=lzma.FORMAT_ALONE)
    assert len(raw) == b["raw_len"]
    z = subprocess.run(["zstd", "-19", "-c"], input=raw, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL).stdout
    return {"block": bi, "raw_len": b["raw_len"], "stored_len": b["comp_len"], "zstd19_len": min(len(z), b["raw_len"]), "zstd19_cli_len": len(z)}


def main():
    path = sys.argv[1]
    workers = int(sys.argv[2]) if len(sys.argv) > 2 else 4
    outp = sys.argv[3] if len(sys.argv) > 3 else None
    a = av.parse(path)
    tasks = [(path, bi, b) for bi, b in enumerate(a["blocks"]) if b["codec"] == 2]
    with mp.Pool(workers) as pool:
        rows = pool.map(worker, tasks)
    stored_all = sum(b["comp_len"] for b in a["blocks"])
    lz_stored = sum(r["stored_len"] for r in rows)
    lz_zstd = sum(r["zstd19_len"] for r in rows)
    other = sum(b["comp_len"] for b in a["blocks"] if b["codec"] != 2)
    print(f"archive {path} blocks={len(a['blocks'])} lzma_blocks={len(rows)}")
    print(f"all blocks stored comp = {stored_all}")
    print(f"lzma blocks stored = {lz_stored} raw = {sum(r['raw_len'] for r in rows)}")
    print(f"lzma blocks as zstd -19 (CLI) = {lz_zstd} (raw-clamped)")
    print(f"lzma block saving vs zstd -19 = {lz_zstd - lz_stored} ({(lz_zstd - lz_stored) * 100.0 / stored_all:.4f}% of blocks)")
    print(f"zstd-only archive blocks = {other + lz_zstd}")
    for r in sorted(rows, key=lambda x: x["stored_len"] - x["zstd19_len"])[:8]:
        print(f"  block {r['block']}: raw={r['raw_len']} lzma={r['stored_len']} zstd19={r['zstd19_len']} delta={r['zstd19_len']-r['stored_len']}")
    if outp:
        json.dump({"archive": path, "lzma_blocks": rows, "stored_all": stored_all, "lzma_stored": lz_stored, "lzma_as_zstd19": lz_zstd}, open(outp, "w"), indent=1)


if __name__ == "__main__":
    main()
