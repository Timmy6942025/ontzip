#!/usr/bin/env python3
"""Benchmark block compressors on the real ONTC archive block streams.

Usage: bench_blocks.py <archive.ontc> <out.json> [workers] [all|zstd|raw|comp] [codecs]
Handles ONTC v1 and v2 archives (parse via analyze_v2.py). Each worker processes one block at
a time: decompress the stored block, then run each candidate compressor in memory (subprocess
stdin/stdout pipes; per-worker temp file only for 7zz PPMd). lzc/lzd (vendored LZMA SDK
harness, see lzc.c) must be built in this directory or set LZC/LZD env vars.
"""
import hashlib
import json
import multiprocessing as mp
import os
import shutil
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import analyze_v2 as av
import lzma


def parse_any(path):
    return av.parse(path)


def read_block_raw(f, b):
    f.seek(b["data_off"])
    stored = f.read(b["comp_len"])
    if b["codec"] == 1:
        import zstandard as zstd
        raw = zstd.ZstdDecompressor().decompress(stored, max_output_size=b["raw_len"])
        assert len(raw) == b["raw_len"]
        return raw
    elif b["codec"] == 2:
        raw = lzma.decompress(stored, format=lzma.FORMAT_ALONE)
        assert len(raw) == b["raw_len"]
        return raw
    elif b["codec"] == 0:
        return stored
    raise SystemExit(f"unknown block codec {b['codec']}")

HOME = os.path.expanduser("~")
PATH = f"{HOME}/.homebrew/bin:/opt/homebrew/bin:/usr/bin:/bin:/usr/sbin:/sbin"
ENV = dict(os.environ)
ENV["PATH"] = PATH
HERE = os.path.dirname(os.path.abspath(__file__))
LZC = os.environ.get("LZC", os.path.join(HERE, "lzc"))
LZD = os.environ.get("LZD", os.path.join(HERE, "lzd"))
ALL = ["zstd19", "zstd22", "bzip2", "brotli11", "xz9e", "lzip9", "sdk_lzma", "ppmd16", "ppmd32"]
CLIS = {
    "zstd19": ["zstd", "-19", "-c"],
    "zstd22": ["zstd", "--ultra", "-22", "-c"],
    "bzip2": ["bzip2", "-9", "-c"],
    "brotli11": ["brotli", "-q", "11", "-c"],
    "xz9e": ["xz", "-9e", "-c"],
    "lzip9": ["lzip", "-9", "-c"],
}
DECS = {
    "zstd19": ["zstd", "-d", "-c"],
    "zstd22": ["zstd", "-d", "-c"],
    "bzip2": ["bzip2", "-d", "-c"],
    "brotli11": ["brotli", "-d", "-c"],
    "xz9e": ["xz", "-d", "-c"],
    "lzip9": ["lzip", "-d", "-c"],
}


def run_cli(cmd, data):
    t0 = time.monotonic()
    p = subprocess.run(cmd, input=data, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, env=ENV)
    dt = time.monotonic() - t0
    if p.returncode != 0:
        return None, dt
    return p.stdout, dt


def ppmd_compress(raw, tmpdir, order):
    fn = os.path.join(tmpdir, "p.7z")
    inp = os.path.join(tmpdir, "in.bin")
    try:
        os.unlink(fn)
    except FileNotFoundError:
        pass
    with open(inp, "wb") as f:
        f.write(raw)
    t0 = time.monotonic()
    p = subprocess.run(["7zz", "a", "-t7z", f"-m0=PPMd:mem=64m:o={order}", "-bso0", "-bsp0", fn, inp],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env=ENV)
    dt = time.monotonic() - t0
    if p.returncode != 0 or not os.path.exists(fn):
        return None, dt
    size = os.path.getsize(fn)
    os.unlink(fn)
    os.unlink(inp)
    return size, dt


def worker(args):
    path, bi, codecs = args
    f = open(path, "rb")
    a = parse_any(path)
    b = a["blocks"][bi]
    raw = read_block_raw(f, b)
    f.close()
    h = hashlib.sha256(raw).hexdigest()
    res = {"block": bi, "codec": b["codec"], "raw_len": b["raw_len"], "stored_len": b["comp_len"], "sha256": h, "comp": {}}
    tmpdir = tempfile.mkdtemp(prefix="ontcbench")
    try:
        for name in codecs:
            if name in CLIS:
                out, dt = run_cli(CLIS[name], raw)
                if out is None:
                    res["comp"][name] = {"err": True, "enc_s": round(dt, 4)}
                    continue
                dec, ddt = run_cli(DECS[name], out)
                ok = dec is not None and hashlib.sha256(dec).hexdigest() == h
                res["comp"][name] = {"size": len(out), "enc_s": round(dt, 4), "dec_s": round(ddt, 4), "ok": ok}
            elif name == "sdk_lzma":
                out, dt = run_cli([LZC, "c", "-"], raw)
                if out is None:
                    res["comp"][name] = {"err": True, "enc_s": round(dt, 4)}
                    continue
                dec, ddt = run_cli([LZD, "d", "-"], out)
                ok = dec is not None and hashlib.sha256(dec).hexdigest() == h
                res["comp"][name] = {"size": len(out), "enc_s": round(dt, 4), "dec_s": round(ddt, 4), "ok": ok}
            elif name in ("ppmd16", "ppmd32"):
                size, dt = ppmd_compress(raw, tmpdir, 16 if name == "ppmd16" else 32)
                if size is None:
                    res["comp"][name] = {"err": True, "enc_s": round(dt, 4)}
                else:
                    res["comp"][name] = {"size": size, "enc_s": round(dt, 4), "note": "7z container overhead"}
    finally:
        shutil.rmtree(tmpdir, ignore_errors=True)
    return res


def main():
    path = sys.argv[1]
    outp = sys.argv[2]
    workers = int(sys.argv[3]) if len(sys.argv) > 3 else 8
    filt = sys.argv[4] if len(sys.argv) > 4 else "all"
    codecs = sys.argv[5].split(",") if len(sys.argv) > 5 else ALL
    a = parse_any(path)
    blocks = []
    for bi, b in enumerate(a["blocks"]):
        if filt == "zstd" and b["codec"] != 1:
            continue
        if filt == "raw" and b["codec"] != 0:
            continue
        if filt == "comp" and b["codec"] == 0:
            continue
        blocks.append(bi)
    print(f"benchmarking {len(blocks)} blocks codecs={codecs} workers={workers} -> {outp}", flush=True)
    t0 = time.monotonic()
    out = []
    with mp.Pool(workers) as pool:
        for i, r in enumerate(pool.imap_unordered(worker, [(path, bi, codecs) for bi in blocks], chunksize=1)):
            out.append(r)
            if (i + 1) % 10 == 0:
                print(f"  {i+1}/{len(blocks)} blocks done in {time.monotonic()-t0:.1f}s", flush=True)
            with open(outp + ".partial", "w") as f:
                json.dump(sorted(out, key=lambda x: x["block"]), f)
    out.sort(key=lambda x: x["block"])
    json.dump(out, open(outp, "w"), indent=0)
    print(f"done {len(out)} blocks in {time.monotonic()-t0:.1f}s", flush=True)


if __name__ == "__main__":
    main()
