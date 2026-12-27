#!/usr/bin/env python3
"""Convert a BAM file to Parquet (one row per alignment record) and verify round-trip.

Columns: qname, flag, rname, pos, mapq, cigar, rnext, pnext, tlen, seq, qual, aux
(aux = tab-joined optional SAM tags, exactly as emitted by `samtools view`).

Modes:
  write   BAM -> Parquet (streaming row groups or in-memory), prints JSON stats
  verify  Parquet -> SAM stream -> SHA-256, compares with `samtools view <bam> | sha256`
  read    Parquet -> Arrow table timing (library-only read throughput)

This is a benchmark harness, not production code: it intentionally uses the
generic Parquet encodings (dictionary / RLE / delta / plain + zstd/snappy) that
any Parquet writer would use, with no genomic-specific preprocessing.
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

COLS = ["qname", "flag", "rname", "pos", "mapq", "cigar",
        "rnext", "pnext", "tlen", "seq", "qual", "aux"]
TYPES = {
    "qname": pa.string(), "flag": pa.uint16(), "rname": pa.string(),
    "pos": pa.int32(), "mapq": pa.uint8(), "cigar": pa.string(),
    "rnext": pa.string(), "pnext": pa.int32(), "tlen": pa.int32(),
    "seq": pa.string(), "qual": pa.string(), "aux": pa.string(),
}
SCHEMA = pa.schema([(c, TYPES[c]) for c in COLS])

# Tuned generic Parquet settings: dictionary for low-cardinality columns,
# delta for sorted integer coordinates, plain+zstd for high-cardinality text.
TUNED_DICT_COLS = ["flag", "rname", "mapq", "rnext"]
TUNED_DELTA_COLS = ["pos", "pnext", "tlen"]


def parse_sam_stream(bam, row_group_size, limit=None):
    """Yield (table, n_records, parse_seconds) batches from `samtools view`."""
    proc = subprocess.Popen(["samtools", "view", bam], stdout=subprocess.PIPE,
                            stderr=subprocess.DEVNULL, bufsize=1 << 20)
    cols = {c: [] for c in COLS}
    n_total = 0
    stopped_early = False
    t0 = time.perf_counter()
    parse_s = 0.0
    for raw in proc.stdout:
        t_a = time.perf_counter()
        line = raw.rstrip(b"\n")
        f = line.split(b"\t")
        if len(f) < 11:
            raise ValueError("short SAM line: %r" % line[:80])
        cols["qname"].append(f[0].decode("ascii"))
        cols["flag"].append(int(f[1]))
        cols["rname"].append(f[2].decode("ascii"))
        cols["pos"].append(int(f[3]))
        cols["mapq"].append(int(f[4]))
        cols["cigar"].append(f[5].decode("ascii"))
        cols["rnext"].append(f[6].decode("ascii"))
        cols["pnext"].append(int(f[7]))
        cols["tlen"].append(int(f[8]))
        cols["seq"].append(f[9].decode("ascii"))
        cols["qual"].append(f[10].decode("ascii"))
        cols["aux"].append(b"\t".join(f[11:]).decode("ascii"))
        parse_s += time.perf_counter() - t_a
        n_total += 1
        if len(cols["qname"]) >= row_group_size:
            yield pa.table(cols, schema=SCHEMA), len(cols["qname"]), parse_s
            parse_s = 0.0
            cols = {c: [] for c in COLS}
            if limit and n_total >= limit:
                stopped_early = True
                break
    if cols["qname"]:
        yield pa.table(cols, schema=SCHEMA), len(cols["qname"]), parse_s
    if stopped_early:
        proc.terminate()
    proc.stdout.close()
    rc = proc.wait()
    if rc != 0 and not stopped_early:
        raise RuntimeError("samtools view failed rc=%d" % rc)


def selected_cols(args):
    if not getattr(args, "columns", None):
        return COLS
    cols = [c.strip() for c in args.columns.split(",") if c.strip()]
    for c in cols:
        if c not in COLS:
            raise ValueError("unknown column %r" % c)
    return cols


def selected_schema(args):
    return pa.schema([(c, TYPES[c]) for c in selected_cols(args)])


def writer_kwargs(args):
    cols = selected_cols(args)
    kw = dict(compression=args.compression, version="2.6",
              write_statistics=True, data_page_size=args.data_page_size)
    if args.compression in ("zstd", "gzip", "brotli") and args.level is not None:
        kw["compression_level"] = args.level
    if args.encoding == "default":
        kw["use_dictionary"] = True
    else:
        kw["use_dictionary"] = [c for c in TUNED_DICT_COLS if c in cols]
        delta = {c: "DELTA_BINARY_PACKED" for c in TUNED_DELTA_COLS if c in cols}
        if delta:
            kw["column_encoding"] = delta
    return kw


def cmd_write(args):
    t0 = time.perf_counter()
    kw = writer_kwargs(args)
    cols = selected_cols(args)
    schema = selected_schema(args)
    writer = pq.ParquetWriter(args.out, schema, **kw)
    n = 0
    write_s = 0.0
    parse_s = 0.0
    for table, nrows, ps in parse_sam_stream(args.bam, args.row_group_size, args.limit):
        if cols != COLS:
            table = table.select(cols)
        t_a = time.perf_counter()
        writer.write_table(table)
        write_s += time.perf_counter() - t_a
        parse_s += ps
        n += nrows
    writer.close()
    total_s = time.perf_counter() - t0
    size = os.path.getsize(args.out)
    stats = {
        "bam": args.bam, "out": args.out, "records": n, "bytes": size,
        "compression": args.compression, "level": args.level,
        "encoding": args.encoding, "row_group_size": args.row_group_size,
        "data_page_size": args.data_page_size, "columns": cols,
        "wall_s": round(total_s, 3), "parse_s": round(parse_s, 3),
        "parquet_write_s": round(write_s, 3),
    }
    print(json.dumps(stats))


def cmd_memory(args):
    """Parse everything, build one Arrow table, time library-only write and read."""
    t0 = time.perf_counter()
    tables = []
    parse_s = 0.0
    n = 0
    for table, nrows, ps in parse_sam_stream(args.bam, 1 << 30, args.limit):
        tables.append(table)
        parse_s += ps
        n += nrows
    table = pa.concat_tables(tables) if len(tables) > 1 else tables[0]
    cols = selected_cols(args)
    if cols != COLS:
        table = table.select(cols)
    t_parse = time.perf_counter() - t0
    kw = writer_kwargs(args)
    t_a = time.perf_counter()
    pq.write_table(table, args.out, **kw)
    write_s = time.perf_counter() - t_a
    size = os.path.getsize(args.out)
    t_b = time.perf_counter()
    rt = pq.read_table(args.out)
    read_s = time.perf_counter() - t_b
    assert rt.num_rows == n
    stats = {
        "bam": args.bam, "out": args.out, "records": n, "bytes": size,
        "compression": args.compression, "level": args.level,
        "encoding": args.encoding, "row_group_size": args.row_group_size,
        "data_page_size": args.data_page_size,
        "parse_s": round(t_parse, 3), "parquet_write_s": round(write_s, 3),
        "parquet_read_s": round(read_s, 3),
    }
    print(json.dumps(stats))


def cmd_read(args):
    t0 = time.perf_counter()
    table = pq.read_table(args.parquet, columns=COLS)
    read_s = time.perf_counter() - t0
    stats = {"parquet": args.parquet, "records": table.num_rows,
             "read_s": round(read_s, 3),
             "nbytes": sum(b.nbytes for b in table.columns)}
    print(json.dumps(stats))


def cmd_verify(args):
    """Reconstruct SAM text from Parquet and hash it; compare to samtools view hash."""
    t0 = time.perf_counter()
    h = hashlib.sha256()
    n = 0
    nbytes = 0
    pf = pq.ParquetFile(args.parquet)
    for batch in pf.iter_batches(batch_size=2048, columns=COLS):
        d = batch.to_pydict()
        for i in range(batch.num_rows):
            aux = d["aux"][i]
            line = "\t".join((
                d["qname"][i], str(d["flag"][i]), d["rname"][i], str(d["pos"][i]),
                str(d["mapq"][i]), d["cigar"][i], d["rnext"][i], str(d["pnext"][i]),
                str(d["tlen"][i]), d["seq"][i], d["qual"][i],
            ))
            if aux:
                line += "\t" + aux
            b = (line + "\n").encode("ascii")
            h.update(b)
            nbytes += len(b)
        n += batch.num_rows
    recon_s = time.perf_counter() - t0
    ref = subprocess.run(["samtools", "view", args.bam], stdout=subprocess.PIPE,
                         stderr=subprocess.DEVNULL, check=True)
    ref_hash = hashlib.sha256(ref.stdout).hexdigest()
    stats = {
        "parquet": args.parquet, "bam": args.bam, "records": n,
        "sam_bytes": nbytes, "reconstruct_s": round(recon_s, 3),
        "sha256_reconstructed": h.hexdigest(), "sha256_samtools_view": ref_hash,
        "match": h.hexdigest() == ref_hash,
    }
    print(json.dumps(stats))
    if h.hexdigest() != ref_hash:
        sys.exit(1)


def main():
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    for name in ("write", "memory"):
        p = sub.add_parser(name)
        p.add_argument("bam")
        p.add_argument("out")
        p.add_argument("--compression", default="zstd")
        p.add_argument("--level", type=int, default=None)
        p.add_argument("--encoding", choices=["default", "tuned"], default="tuned")
        p.add_argument("--row-group-size", type=int, default=2048)
        p.add_argument("--data-page-size", type=int, default=1 << 20)
        p.add_argument("--limit", type=int, default=None)
        p.add_argument("--columns", default=None)
    p = sub.add_parser("read")
    p.add_argument("parquet")
    p = sub.add_parser("verify")
    p.add_argument("parquet")
    p.add_argument("bam")
    args = ap.parse_args()
    {"write": cmd_write, "memory": cmd_memory, "read": cmd_read,
     "verify": cmd_verify}[args.cmd](args)


if __name__ == "__main__":
    main()
