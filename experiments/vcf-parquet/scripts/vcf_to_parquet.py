#!/usr/bin/env python3
"""Convert a VCF (bgzip/gzip or plain) to Parquet with generic VCF columns.

Columns: chrom, pos, id, ref, alt, qual, filter, info, format, <sample columns>
The VCF header (# lines) is stored verbatim in the Parquet schema metadata
(key b"vcf_header") so the file is self-contained and the round-trip is lossless
over the VCF text (not over raw reads: VCF itself is a lossy variant summary).

Modes: write, memory, read, verify.
"""
import argparse
import hashlib
import json
import os
import subprocess
import sys
import time

import pyarrow as pa
import pyarrow.parquet as pq

TUNED_DICT_COLS = ["chrom", "id", "qual", "filter", "format"]


def open_vcf(path):
    if path.endswith(".gz") or path.endswith(".bgz"):
        return subprocess.Popen(["/Users/Timothy/.homebrew/bin/bgzip", "-dc", path],
                                stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    return None


def iter_vcf(path, batch_size, limit=None):
    proc = open_vcf(path)
    f = proc.stdout if proc else open(path, "rb")
    header = []
    samples = []
    cols = None
    n = 0
    stopped = False
    while True:
        line = f.readline()
        if not line:
            break
        if line.startswith(b"##"):
            header.append(line)
            continue
        if line.startswith(b"#CHROM"):
            header.append(line)
            fields = line.rstrip(b"\n").split(b"\t")
            samples = [x.decode("utf-8") for x in fields[9:]]
            cols = ["chrom", "pos", "id", "ref", "alt", "qual", "filter", "info", "format"] + \
                   ["s_%d_%s" % (i, s) for i, s in enumerate(samples)]
            continue
        if cols is None:
            raise ValueError("VCF record before #CHROM header")
        fields = line.rstrip(b"\n").split(b"\t")
        if len(fields) != len(cols):
            raise ValueError("expected %d fields, got %d" % (len(cols), len(fields)))
        yield header, samples, cols, fields
        n += 1
        if limit and n >= limit:
            stopped = True
            break
    if proc:
        if stopped:
            proc.terminate()
        proc.stdout.close()
        proc.wait()
    elif f:
        f.close()


def write_vcf_parquet(path, out, compression, level, encoding, batch_size, limit=None):
    t0 = time.perf_counter()
    header_bytes = b""
    samples = []
    cols = None
    schema = None
    writer = None
    batch = []
    n = 0
    write_s = 0.0
    parse_s = 0.0
    t_parse = time.perf_counter()
    for header, samples, cols, fields in iter_vcf(path, batch_size, limit):
        if schema is None:
            header_bytes = b"".join(header)
            types = [("chrom", pa.string()), ("pos", pa.int32()), ("id", pa.string()),
                     ("ref", pa.string()), ("alt", pa.string()), ("qual", pa.string()),
                     ("filter", pa.string()), ("info", pa.string()), ("format", pa.string())]
            types += [(c, pa.string()) for c in cols[9:]]
            schema = pa.schema(types, metadata={b"vcf_header": header_bytes,
                                                b"vcf_samples": ",".join(samples).encode()})
            kw = dict(compression=compression, version="2.6", write_statistics=True)
            if compression in ("zstd", "gzip", "brotli") and level is not None:
                kw["compression_level"] = level
            if encoding == "default":
                kw["use_dictionary"] = True
            else:
                kw["use_dictionary"] = TUNED_DICT_COLS
                kw["column_encoding"] = {"pos": "DELTA_BINARY_PACKED"}
            writer = pq.ParquetWriter(out, schema, **kw)
        batch.append(fields)
        n += 1
        if len(batch) >= batch_size:
            parse_s += time.perf_counter() - t_parse
            t_a = time.perf_counter()
            writer.write_table(build_table(schema, cols, batch))
            write_s += time.perf_counter() - t_a
            batch = []
            t_parse = time.perf_counter()
    if batch:
        parse_s += time.perf_counter() - t_parse
        t_a = time.perf_counter()
        writer.write_table(build_table(schema, cols, batch))
        write_s += time.perf_counter() - t_a
    if writer is None:
        raise ValueError("empty VCF")
    writer.close()
    total_s = time.perf_counter() - t0
    return {"vcf": path, "out": out, "records": n, "bytes": os.path.getsize(out),
            "compression": compression, "level": level, "encoding": encoding,
            "batch_size": batch_size, "wall_s": round(total_s, 3),
            "parse_s": round(parse_s, 3), "parquet_write_s": round(write_s, 3)}


def build_table(schema, cols, batch):
    d = {c: [] for c in cols}
    for f in batch:
        for i, c in enumerate(cols):
            v = f[i]
            if c == "pos":
                d[c].append(int(v))
            else:
                d[c].append(v.decode("utf-8"))
    return pa.table(d, schema=schema)


def cmd_write(args):
    stats = write_vcf_parquet(args.vcf, args.out, args.compression, args.level,
                              args.encoding, args.batch_size, args.limit)
    print(json.dumps(stats))


def cmd_memory(args):
    t0 = time.perf_counter()
    header_bytes = b""
    samples = []
    cols = None
    schema = None
    all_rows = []
    n = 0
    for header, samples, cols, fields in iter_vcf(args.vcf, args.batch_size, args.limit):
        if schema is None:
            header_bytes = b"".join(header)
            types = [("chrom", pa.string()), ("pos", pa.int32()), ("id", pa.string()),
                     ("ref", pa.string()), ("alt", pa.string()), ("qual", pa.string()),
                     ("filter", pa.string()), ("info", pa.string()), ("format", pa.string())]
            types += [(c, pa.string()) for c in cols[9:]]
            schema = pa.schema(types, metadata={b"vcf_header": header_bytes,
                                                b"vcf_samples": ",".join(samples).encode()})
        all_rows.append(fields)
        n += 1
    parse_s = time.perf_counter() - t0
    table = build_table(schema, cols, all_rows)
    kw = dict(compression=args.compression, version="2.6", write_statistics=True)
    if args.compression in ("zstd", "gzip", "brotli") and args.level is not None:
        kw["compression_level"] = args.level
    if args.encoding == "default":
        kw["use_dictionary"] = True
    else:
        kw["use_dictionary"] = TUNED_DICT_COLS
        kw["column_encoding"] = {"pos": "DELTA_BINARY_PACKED"}
    t_a = time.perf_counter()
    pq.write_table(table, args.out, **kw)
    write_s = time.perf_counter() - t_a
    t_b = time.perf_counter()
    rt = pq.read_table(args.out)
    read_s = time.perf_counter() - t_b
    assert rt.num_rows == n
    print(json.dumps({"vcf": args.vcf, "out": args.out, "records": n,
                      "bytes": os.path.getsize(args.out), "compression": args.compression,
                      "level": args.level, "encoding": args.encoding,
                      "parse_s": round(parse_s, 3), "parquet_write_s": round(write_s, 3),
                      "parquet_read_s": round(read_s, 3)}))


def cmd_read(args):
    t0 = time.perf_counter()
    table = pq.read_table(args.parquet)
    read_s = time.perf_counter() - t0
    print(json.dumps({"parquet": args.parquet, "records": table.num_rows,
                      "read_s": round(read_s, 3),
                      "nbytes": sum(b.nbytes for b in table.columns)}))


def cmd_verify(args):
    t0 = time.perf_counter()
    pf = pq.ParquetFile(args.parquet)
    schema = pf.schema_arrow
    header = schema.metadata[b"vcf_header"]
    cols = [f.name for f in schema]
    h = hashlib.sha256()
    h.update(header)
    n = 0
    nbytes = len(header)
    for batch in pf.iter_batches(batch_size=65536):
        d = batch.to_pydict()
        for i in range(batch.num_rows):
            parts = [d["chrom"][i], str(d["pos"][i]), d["id"][i], d["ref"][i], d["alt"][i],
                     d["qual"][i], d["filter"][i], d["info"][i], d["format"][i]]
            parts += [d[c][i] for c in cols[9:]]
            b = ("\t".join(parts) + "\n").encode("utf-8")
            h.update(b)
            nbytes += len(b)
        n += batch.num_rows
    recon_s = time.perf_counter() - t0
    proc = open_vcf(args.vcf)
    ref = hashlib.sha256()
    ref_bytes = 0
    if proc:
        while True:
            chunk = proc.stdout.read(1 << 20)
            if not chunk:
                break
            ref.update(chunk)
            ref_bytes += len(chunk)
        proc.wait()
    else:
        with open(args.vcf, "rb") as f:
            for chunk in iter(lambda: f.read(1 << 20), b""):
                ref.update(chunk)
                ref_bytes += len(chunk)
    stats = {"parquet": args.parquet, "vcf": args.vcf, "records": n,
             "vcf_bytes": nbytes, "reconstruct_s": round(recon_s, 3),
             "sha256_reconstructed": h.hexdigest(), "sha256_vcf": ref.hexdigest(),
             "match": h.hexdigest() == ref.hexdigest() and nbytes == ref_bytes}
    print(json.dumps(stats))
    if not stats["match"]:
        sys.exit(1)


def main():
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    for name in ("write", "memory"):
        p = sub.add_parser(name)
        p.add_argument("vcf")
        p.add_argument("out")
        p.add_argument("--compression", default="zstd")
        p.add_argument("--level", type=int, default=None)
        p.add_argument("--encoding", choices=["default", "tuned"], default="tuned")
        p.add_argument("--batch-size", type=int, default=65536)
        p.add_argument("--limit", type=int, default=None)
    p = sub.add_parser("read")
    p.add_argument("parquet")
    p = sub.add_parser("verify")
    p.add_argument("parquet")
    p.add_argument("vcf")
    args = ap.parse_args()
    {"write": cmd_write, "memory": cmd_memory, "read": cmd_read,
     "verify": cmd_verify}[args.cmd](args)


if __name__ == "__main__":
    main()
