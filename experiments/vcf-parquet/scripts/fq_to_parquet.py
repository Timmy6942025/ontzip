#!/usr/bin/env python3
"""Convert a raw 4-line FASTQ file to Parquet (name, seq, qual) and verify round-trip.

Columns: name (header line without leading '@'), seq, qual.
The plus line is asserted to be exactly '+' (standard ONT FASTQ); the harness
records that fact so the reconstruction is byte-exact.

Modes: write, memory, read, verify (same conventions as bam_to_parquet.py).
"""
import argparse
import hashlib
import json
import os
import sys
import time

import pyarrow as pa
import pyarrow.parquet as pq

COLS = ["name", "seq", "qual"]
SCHEMA = pa.schema([("name", pa.string()), ("seq", pa.string()), ("qual", pa.string())])


def parse_fastq(path, row_group_size, limit=None):
    cols = {c: [] for c in COLS}
    n_total = 0
    plus_nonstd = 0
    t0 = time.perf_counter()
    parse_s = 0.0
    with open(path, "rb") as f:
        while True:
            t_a = time.perf_counter()
            hdr = f.readline()
            if not hdr:
                break
            seq = f.readline()
            plus = f.readline()
            qual = f.readline()
            if not qual:
                raise ValueError("truncated FASTQ record at %d" % n_total)
            if hdr[:1] != b"@" or plus.rstrip(b"\n") != b"+":
                plus_nonstd += 1
            cols["name"].append(hdr[1:].rstrip(b"\n").decode("ascii"))
            cols["seq"].append(seq.rstrip(b"\n").decode("ascii"))
            cols["qual"].append(qual.rstrip(b"\n").decode("ascii"))
            parse_s += time.perf_counter() - t_a
            n_total += 1
            if len(cols["name"]) >= row_group_size:
                yield pa.table(cols, schema=SCHEMA), len(cols["name"]), parse_s, plus_nonstd
                parse_s = 0.0
                plus_nonstd = 0
                cols = {c: [] for c in COLS}
                if limit and n_total >= limit:
                    break
    if cols["name"]:
        yield pa.table(cols, schema=SCHEMA), len(cols["name"]), parse_s, plus_nonstd


def writer_kwargs(args):
    kw = dict(compression=args.compression, version="2.6",
              write_statistics=True, data_page_size=args.data_page_size)
    if args.compression in ("zstd", "gzip", "brotli") and args.level is not None:
        kw["compression_level"] = args.level
    kw["use_dictionary"] = True if args.encoding == "default" else []
    return kw


def cmd_write(args):
    t0 = time.perf_counter()
    writer = pq.ParquetWriter(args.out, SCHEMA, **writer_kwargs(args))
    n = 0
    write_s = 0.0
    parse_s = 0.0
    plus_nonstd = 0
    for table, nrows, ps, pn in parse_fastq(args.fastq, args.row_group_size, args.limit):
        t_a = time.perf_counter()
        writer.write_table(table)
        write_s += time.perf_counter() - t_a
        parse_s += ps
        plus_nonstd += pn
        n += nrows
    writer.close()
    total_s = time.perf_counter() - t0
    stats = {
        "fastq": args.fastq, "out": args.out, "records": n,
        "bytes": os.path.getsize(args.out), "compression": args.compression,
        "level": args.level, "encoding": args.encoding,
        "row_group_size": args.row_group_size, "data_page_size": args.data_page_size,
        "plus_nonstd": plus_nonstd,
        "wall_s": round(total_s, 3), "parse_s": round(parse_s, 3),
        "parquet_write_s": round(write_s, 3),
    }
    print(json.dumps(stats))


def cmd_memory(args):
    t0 = time.perf_counter()
    tables = []
    parse_s = 0.0
    n = 0
    for table, nrows, ps, pn in parse_fastq(args.fastq, 1 << 30, args.limit):
        tables.append(table)
        parse_s += ps
        n += nrows
    table = pa.concat_tables(tables) if len(tables) > 1 else tables[0]
    t_parse = time.perf_counter() - t0
    t_a = time.perf_counter()
    pq.write_table(table, args.out, **writer_kwargs(args))
    write_s = time.perf_counter() - t_a
    t_b = time.perf_counter()
    rt = pq.read_table(args.out)
    read_s = time.perf_counter() - t_b
    assert rt.num_rows == n
    stats = {
        "fastq": args.fastq, "out": args.out, "records": n,
        "bytes": os.path.getsize(args.out), "compression": args.compression,
        "level": args.level, "encoding": args.encoding,
        "row_group_size": args.row_group_size, "data_page_size": args.data_page_size,
        "parse_s": round(t_parse, 3), "parquet_write_s": round(write_s, 3),
        "parquet_read_s": round(read_s, 3),
    }
    print(json.dumps(stats))


def cmd_read(args):
    t0 = time.perf_counter()
    table = pq.read_table(args.parquet, columns=COLS)
    read_s = time.perf_counter() - t0
    print(json.dumps({"parquet": args.parquet, "records": table.num_rows,
                      "read_s": round(read_s, 3),
                      "nbytes": sum(b.nbytes for b in table.columns)}))


def cmd_verify(args):
    t0 = time.perf_counter()
    h = hashlib.sha256()
    n = 0
    nbytes = 0
    pf = pq.ParquetFile(args.parquet)
    for batch in pf.iter_batches(batch_size=256, columns=COLS):
        d = batch.to_pydict()
        for i in range(batch.num_rows):
            b = ("@" + d["name"][i] + "\n" + d["seq"][i] + "\n+\n" + d["qual"][i] + "\n").encode("ascii")
            h.update(b)
            nbytes += len(b)
        n += batch.num_rows
    recon_s = time.perf_counter() - t0
    ref_hash = hashlib.sha256()
    ref_bytes = 0
    with open(args.fastq, "rb") as f:
        while True:
            chunk = f.read(1 << 20)
            if not chunk:
                break
            ref_hash.update(chunk)
            ref_bytes += len(chunk)
    stats = {
        "parquet": args.parquet, "fastq": args.fastq, "records": n,
        "fastq_bytes": nbytes, "reconstruct_s": round(recon_s, 3),
        "sha256_reconstructed": h.hexdigest(),
        "sha256_fastq": ref_hash.hexdigest(),
        "match": h.hexdigest() == ref_hash.hexdigest() and nbytes == ref_bytes,
    }
    print(json.dumps(stats))
    if not stats["match"]:
        sys.exit(1)


def main():
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    for name in ("write", "memory"):
        p = sub.add_parser(name)
        p.add_argument("fastq")
        p.add_argument("out")
        p.add_argument("--compression", default="zstd")
        p.add_argument("--level", type=int, default=None)
        p.add_argument("--encoding", choices=["default", "tuned"], default="tuned")
        p.add_argument("--row-group-size", type=int, default=256)
        p.add_argument("--data-page-size", type=int, default=1 << 20)
        p.add_argument("--limit", type=int, default=None)
    p = sub.add_parser("read")
    p.add_argument("parquet")
    p = sub.add_parser("verify")
    p.add_argument("parquet")
    p.add_argument("fastq")
    args = ap.parse_args()
    {"write": cmd_write, "memory": cmd_memory, "read": cmd_read,
     "verify": cmd_verify}[args.cmd](args)


if __name__ == "__main__":
    main()
