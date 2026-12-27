#!/usr/bin/env python3
"""Parquet mode for ONTZ.

Two modes:
  generic  byte-identical lossless round-trip of a .parquet file through the
           ONTZ container (`ontzip enc --codec auto` / `ontzip dec`).
  table    Parquet-aware table mode: pyarrow reads the schema and columns,
           columns are re-encoded with ONTZ codecs (PQTZ archive), and decode
           rebuilds a valid Parquet file with identical schema and values.
           - FASTQ-shaped tables (name, seq, qual): ONTZ FQZ4 single-block.
           - SAM-shaped tables (12 SAM columns): ONTZ native BAM codec (BAMZ)
             via a SAM->BAM pipe (samtools required; optional --ref).
           - arbitrary tables: PQT1 columnar codec in Blood (dictionary /
             order-1 string models, int64 delta+rANS / dictionary, quality
             order-2 range model, DNA 4-bit pack+zstd, bool bitpack+zstd).

Commands:
  generic-enc <in.parquet> <out.ontz> [--ontzip BIN]
  generic-dec <in.ontz> <out.parquet> [--ontzip BIN]
  table-enc <in.parquet> <out.pqtz> [--mode auto|columnar|fastq|sam]
            [--ref REF.fa] [--ontzip BIN] [--threads N]
  table-dec <in.pqtz> <out.parquet> [--ref REF.fa] [--ontzip BIN] [--threads N]
  verify <a.parquet> <b.parquet>
  info <in.pqtz>
"""
import argparse
import hashlib
import json
import os
import resource
import shutil
import struct
import subprocess
import sys
import threading
import time

import numpy as np
import pyarrow as pa
import pyarrow.ipc as ipc
import pyarrow.parquet as pq

PQT_MAGIC = b"PQT0"
PQTZ_MAGIC = b"PQTZ"
PQTZ_VERSION = 1
MODE_COLUMNAR = 0
MODE_FASTQ = 1
MODE_SAM = 2
T_STRING = 0
T_INT64 = 1
T_DOUBLE = 2
T_BOOL = 3
T_BINARY = 4
SAM_COLS = ["qname", "flag", "rname", "pos", "mapq", "cigar",
            "rnext", "pnext", "tlen", "seq", "qual", "aux"]
FASTQ_COLS = ["name", "seq", "qual"]


def find_ontzip(arg=None):
    if arg:
        return arg
    env = os.environ.get("ONTZIP")
    if env:
        return env
    here = os.path.dirname(os.path.abspath(__file__))
    cand = os.path.join(os.path.dirname(here), "build", "ontzip")
    if os.path.exists(cand):
        return cand
    w = shutil.which("ontzip")
    if w:
        return w
    raise SystemExit("ontzip binary not found; pass --ontzip")


def find_samtools():
    env = os.environ.get("SAMTOOLS")
    if env:
        return env
    w = shutil.which("samtools")
    if w:
        return w
    cand = os.path.expanduser("~/.homebrew/bin/samtools")
    if os.path.exists(cand):
        return cand
    raise SystemExit("samtools not found; needed for SAM-shaped tables")


def pq_type_to_pqt(t):
    if pa.types.is_string(t) or pa.types.is_large_string(t):
        return T_STRING
    if pa.types.is_binary(t) or pa.types.is_large_binary(t):
        return T_BINARY
    if pa.types.is_integer(t):
        return T_INT64
    if pa.types.is_floating(t):
        return T_DOUBLE
    if pa.types.is_boolean(t):
        return T_BOOL
    raise ValueError("unsupported Parquet column type for PQT0: %s" % t)


def serialize_column(col, typ):
    out = bytearray()
    if typ in (T_STRING, T_BINARY):
        for ch in col.chunks:
            if ch.null_count:
                raise ValueError("null values are not supported in PQT0 string/binary columns")
            bufs = ch.buffers()
            offs_buf = bufs[1]
            data_buf = bufs[2]
            large = pa.types.is_large_string(ch.type) or pa.types.is_large_binary(ch.type)
            offs = np.frombuffer(bytes(offs_buf), dtype="<i8" if large else "<i4")
            data = bytes(data_buf) if data_buf is not None else b""
            base = ch.offset
            for i in range(len(ch)):
                s = int(offs[base + i])
                e = int(offs[base + i + 1])
                if e - s > 0xFFFFFFFF:
                    raise ValueError("string row exceeds u32 length")
                out += struct.pack("<I", e - s)
                out += data[s:e]
        return bytes(out)
    arr = col.combine_chunks()
    if arr.null_count:
        raise ValueError("null values are not supported in PQT0 columns")
    if typ == T_INT64:
        if pa.types.is_uint64(arr.type):
            vals = arr.to_numpy(zero_copy_only=False)
            if vals.size and int(vals.max()) > (1 << 63) - 1:
                raise ValueError("uint64 value exceeds int64 range")
        arr64 = arr.cast(pa.int64())
        return arr64.to_numpy(zero_copy_only=False).astype("<i8", copy=False).tobytes()
    if typ == T_DOUBLE:
        arr64 = arr.cast(pa.float64())
        return arr64.to_numpy(zero_copy_only=False).astype("<f8", copy=False).tobytes()
    if typ == T_BOOL:
        vals = arr.to_numpy(zero_copy_only=False)
        return vals.astype(np.uint8).tobytes()
    raise ValueError("bad pqt type")


def build_pqt(table):
    schema = table.schema
    n_rows = table.num_rows
    cols = []
    for name in schema.names:
        field = schema.field(name)
        typ = pq_type_to_pqt(field.type)
        payload = serialize_column(table[name], typ)
        cols.append((name, typ, payload))
    b = bytearray(PQT_MAGIC + struct.pack("<QI", n_rows, len(cols)))
    for name, typ, _ in cols:
        nb = name.encode("utf-8")
        b += struct.pack("<H", len(nb)) + nb + bytes([typ])
    for _, _, payload in cols:
        b += struct.pack("<Q", len(payload)) + payload
    return bytes(b)


def parse_pqt(data):
    if data[:4] != PQT_MAGIC:
        raise ValueError("bad PQT0 magic")
    n_rows, n_cols = struct.unpack_from("<QI", data, 4)
    pos = 16
    schema = []
    for _ in range(n_cols):
        nl = struct.unpack_from("<H", data, pos)[0]
        pos += 2
        name = data[pos:pos + nl].decode("utf-8")
        pos += nl
        typ = data[pos]
        pos += 1
        schema.append((name, typ))
    cols = []
    for name, typ in schema:
        pl = struct.unpack_from("<Q", data, pos)[0]
        pos += 8
        pay = data[pos:pos + pl]
        pos += pl
        cols.append((name, typ, pay))
    if pos != len(data):
        raise ValueError("PQT0 trailing bytes")
    return n_rows, cols


def str_payload_to_array(pay, n_rows, field_type):
    large = pa.types.is_large_string(field_type) or pa.types.is_large_binary(field_type)
    offs = np.zeros(n_rows + 1, dtype="<i8" if large else "<i4")
    data = bytearray()
    pos = 0
    for i in range(n_rows):
        l = struct.unpack_from("<I", pay, pos)[0]
        pos += 4
        data += pay[pos:pos + l]
        pos += l
        offs[i + 1] = len(data)
    if pos != len(pay):
        raise ValueError("string payload trailing bytes")
    if not large and len(data) > 0x7FFFFFFF:
        raise ValueError("string column exceeds 2 GiB; use large_string")
    bufs = [None, pa.py_buffer(offs.tobytes()), pa.py_buffer(bytes(data))]
    return pa.Array.from_buffers(field_type, n_rows, bufs)


def columns_to_table(schema, n_rows, cols):
    arrays = []
    for field, (name, typ, pay) in zip(schema, cols):
        if field.name != name:
            raise ValueError("schema/column name mismatch: %s vs %s" % (field.name, name))
        t = field.type
        if typ in (T_STRING, T_BINARY):
            arrays.append(str_payload_to_array(pay, n_rows, t))
        elif typ == T_INT64:
            vals = np.frombuffer(pay, dtype="<i8")
            if vals.size != n_rows:
                raise ValueError("int column length mismatch")
            if pa.types.is_uint64(t):
                if vals.size and int(vals.min()) < 0:
                    raise ValueError("negative value in uint64 column")
                arrays.append(pa.array(vals.astype(np.uint64), type=t))
            else:
                arrays.append(pa.array(vals, type=pa.int64()).cast(t))
        elif typ == T_DOUBLE:
            vals = np.frombuffer(pay, dtype="<f8")
            if vals.size != n_rows:
                raise ValueError("double column length mismatch")
            arrays.append(pa.array(vals, type=pa.float64()).cast(t))
        elif typ == T_BOOL:
            if len(pay) != n_rows:
                raise ValueError("bool column length mismatch")
            vals = np.frombuffer(pay, dtype=np.uint8).astype(bool)
            arrays.append(pa.array(vals, type=pa.bool_()))
        else:
            raise ValueError("bad column type")
    return pa.Table.from_arrays(arrays, schema=schema)


def canonical_hash(table):
    t = table.combine_chunks()
    h = hashlib.sha256()
    h.update(t.schema.serialize().to_pybytes())
    h.update(struct.pack("<Q", t.num_rows))
    for name in t.schema.names:
        col = t[name]
        h.update(name.encode("utf-8"))
        h.update(str(col.type).encode("ascii"))
        h.update(struct.pack("<Q", col.null_count))
        for ch in col.chunks:
            bufs = ch.buffers()
            if col.null_count:
                h.update(ch.is_null().to_numpy(zero_copy_only=False).tobytes())
            if pa.types.is_string(ch.type) or pa.types.is_binary(ch.type) or \
               pa.types.is_large_string(ch.type) or pa.types.is_large_binary(ch.type):
                for b in bufs[1:]:
                    if b is None:
                        h.update(struct.pack("<Q", 0))
                    else:
                        h.update(struct.pack("<Q", b.size))
                        h.update(bytes(b))
            else:
                b = bufs[1]
                if b is None:
                    h.update(struct.pack("<Q", 0))
                else:
                    h.update(struct.pack("<Q", b.size))
                    h.update(bytes(b))
    return h.hexdigest()


def run_ontzip_table(ontzip, sub, mode, data):
    cmd = [ontzip, "table", sub]
    if mode:
        cmd += ["--mode", mode]
    cmd += ["-", "-"]
    p = subprocess.run(cmd, input=data, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if p.returncode != 0:
        raise RuntimeError("ontzip table %s failed: %s" % (sub, p.stderr.decode("utf-8", "replace").strip()))
    return p.stdout, p.stderr.decode("utf-8", "replace").strip()


def is_fastq_schema(schema):
    if len(schema.names) != 3 or set(schema.names) != set(FASTQ_COLS):
        return False
    return all(pa.types.is_string(schema.field(c).type) or pa.types.is_large_string(schema.field(c).type)
               for c in FASTQ_COLS)


def is_sam_schema(schema):
    if len(schema.names) != len(SAM_COLS) or set(schema.names) != set(SAM_COLS):
        return False
    for c in SAM_COLS:
        t = schema.field(c).type
        if c in ("flag", "pos", "mapq", "pnext", "tlen"):
            if not pa.types.is_integer(t):
                return False
        else:
            if not (pa.types.is_string(t) or pa.types.is_large_string(t)):
                return False
    return True


def ref_contig_lengths(path):
    lens = {}
    name = None
    n = 0
    with open(path, "rb") as f:
        for line in f:
            if line.startswith(b">"):
                if name is not None:
                    lens[name] = n
                name = line[1:].split()[0].decode("utf-8", "replace")
                n = 0
            else:
                n += len(line.strip())
    if name is not None:
        lens[name] = n
    return lens


def sam_enc(table, ontzip, samtools, ref, threads):
    schema = table.schema
    cols = {c: table[c].combine_chunks() for c in SAM_COLS}
    n = table.num_rows
    ref_lens = ref_contig_lengths(ref) if ref else {}
    # synthesize header: @SQ for each distinct rname in first-appearance order
    rnames = []
    seen = set()
    max_pos = {}
    rname_vals = cols["rname"].to_pylist()
    pos_vals = cols["pos"].to_pylist()
    for rn, ps in zip(rname_vals, pos_vals):
        if rn == "*":
            continue
        if rn not in seen:
            seen.add(rn)
            rnames.append(rn)
            max_pos[rn] = int(ps)
        elif int(ps) > max_pos[rn]:
            max_pos[rn] = int(ps)
    header = ["@HD\tVN:1.6\tSO:unknown"]
    for rn in rnames:
        if rn in ref_lens:
            ln = ref_lens[rn]
        else:
            ln = max_pos[rn] + 1_000_000
            if ln > 2_000_000_000:
                ln = 2_000_000_000
        header.append("@SQ\tSN:%s\tLN:%d" % (rn, ln))
    header_bytes = ("\n".join(header) + "\n").encode("utf-8")

    p_sam = subprocess.Popen([samtools, "view", "-b", "-"], stdin=subprocess.PIPE,
                             stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    enc_cmd = [ontzip, "enc", "--codec", "bam", "--threads", str(threads)]
    if ref:
        enc_cmd += ["--ref", ref]
    enc_cmd += ["-", "-"]
    p_enc = subprocess.Popen(enc_cmd, stdin=p_sam.stdout, stdout=subprocess.PIPE,
                             stderr=subprocess.PIPE)
    p_sam.stdout.close()

    qn = cols["qname"].to_pylist()
    fl = cols["flag"].to_pylist()
    rn_l = rname_vals
    ps_l = pos_vals
    mq = cols["mapq"].to_pylist()
    cig = cols["cigar"].to_pylist()
    rnext = cols["rnext"].to_pylist()
    pnext = cols["pnext"].to_pylist()
    tlen = cols["tlen"].to_pylist()
    seq = cols["seq"].to_pylist()
    qual = cols["qual"].to_pylist()
    aux = cols["aux"].to_pylist()

    def write_sam():
        buf = bytearray(header_bytes)
        try:
            for i in range(n):
                line = "%s\t%d\t%s\t%d\t%d\t%s\t%s\t%d\t%d\t%s\t%s" % (
                    qn[i], int(fl[i]), rn_l[i], int(ps_l[i]), int(mq[i]), cig[i],
                    rnext[i], int(pnext[i]), int(tlen[i]), seq[i], qual[i])
                if aux[i]:
                    line += "\t" + aux[i]
                buf += line.encode("utf-8")
                buf += b"\n"
                if len(buf) >= (4 << 20):
                    p_sam.stdin.write(buf)
                    buf.clear()
            if buf:
                p_sam.stdin.write(buf)
                buf.clear()
            p_sam.stdin.close()
        except BrokenPipeError:
            pass

    wt = threading.Thread(target=write_sam)
    wt.start()
    container = p_enc.stdout.read()
    wt.join()
    err_enc = p_enc.stderr.read().decode("utf-8", "replace")
    rc_enc = p_enc.wait()
    err_sam = p_sam.stderr.read().decode("utf-8", "replace")
    rc_sam = p_sam.wait()
    if rc_sam != 0:
        raise RuntimeError("samtools view -b failed: %s" % err_sam.strip())
    if rc_enc != 0:
        raise RuntimeError("ontzip enc --codec bam failed: %s" % err_enc.strip())
    return container


def sam_dec(container, schema, ontzip, samtools, ref, threads):
    dec_cmd = [ontzip, "dec", "--threads", str(threads)]
    if ref:
        dec_cmd += ["--ref", ref]
    dec_cmd += ["-", "-"]
    p_dec = subprocess.Popen(dec_cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                             stderr=subprocess.PIPE)
    p_sam = subprocess.Popen([samtools, "view", "-"], stdin=p_dec.stdout,
                             stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    p_dec.stdout.close()

    def write_container():
        try:
            p_dec.stdin.write(container)
            p_dec.stdin.close()
        except BrokenPipeError:
            pass

    wt = threading.Thread(target=write_container)
    wt.start()
    cols = {c: [] for c in SAM_COLS}
    n = 0
    for raw in p_sam.stdout:
        line = raw.rstrip(b"\n")
        f = line.split(b"\t")
        if len(f) < 11:
            raise RuntimeError("unexpected SAM field count %d" % len(f))
        aux = b"\t".join(f[11:]) if len(f) > 11 else b""
        cols["qname"].append(f[0].decode("utf-8"))
        cols["flag"].append(int(f[1]))
        cols["rname"].append(f[2].decode("utf-8"))
        cols["pos"].append(int(f[3]))
        cols["mapq"].append(int(f[4]))
        cols["cigar"].append(f[5].decode("utf-8"))
        cols["rnext"].append(f[6].decode("utf-8"))
        cols["pnext"].append(int(f[7]))
        cols["tlen"].append(int(f[8]))
        cols["seq"].append(f[9].decode("utf-8"))
        cols["qual"].append(f[10].decode("utf-8"))
        cols["aux"].append(aux.decode("utf-8"))
        n += 1
    wt.join()
    err_sam = p_sam.stderr.read().decode("utf-8", "replace")
    rc_sam = p_sam.wait()
    err_dec = p_dec.stderr.read().decode("utf-8", "replace")
    rc_dec = p_dec.wait()
    if rc_dec != 0:
        raise RuntimeError("ontzip dec failed: %s" % err_dec.strip())
    if rc_sam != 0:
        raise RuntimeError("samtools view failed: %s" % err_sam.strip())
    arrays = []
    for field in schema:
        vals = cols[field.name]
        arrays.append(pa.array(vals, type=field.type))
    return pa.Table.from_arrays(arrays, schema=schema)


def write_archive(path, mode, flags, schema, core):
    schema_ipc = schema.serialize().to_pybytes()
    with open(path, "wb") as f:
        f.write(PQTZ_MAGIC)
        f.write(bytes([PQTZ_VERSION, mode, flags, 0]))
        f.write(struct.pack("<I", len(schema_ipc)))
        f.write(schema_ipc)
        f.write(struct.pack("<Q", len(core)))
        f.write(core)


def read_archive(path):
    with open(path, "rb") as f:
        data = f.read()
    if data[:4] != PQTZ_MAGIC:
        raise ValueError("bad PQTZ magic")
    ver, mode, flags, _ = data[4], data[5], data[6], data[7]
    if ver != PQTZ_VERSION:
        raise ValueError("unsupported PQTZ version %d" % ver)
    slen = struct.unpack_from("<I", data, 8)[0]
    schema_ipc = data[12:12 + slen]
    schema = ipc.read_schema(pa.py_buffer(schema_ipc))
    pos = 12 + slen
    clen = struct.unpack_from("<Q", data, pos)[0]
    pos += 8
    core = data[pos:pos + clen]
    if pos + clen != len(data):
        raise ValueError("PQTZ trailing bytes")
    return mode, flags, schema, core


def cmd_generic_enc(args):
    ontzip = find_ontzip(args.ontzip)
    t0 = time.perf_counter()
    p = subprocess.run([ontzip, "enc", "--codec", "auto", args.input, args.output],
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    dt = time.perf_counter() - t0
    if p.returncode != 0:
        raise SystemExit(p.stderr.decode("utf-8", "replace"))
    print(json.dumps({"input": args.input, "output": args.output,
                      "input_bytes": os.path.getsize(args.input),
                      "output_bytes": os.path.getsize(args.output),
                      "wall_s": round(dt, 3),
                      "ontzip_stderr": p.stderr.decode("utf-8", "replace").strip()}))


def cmd_generic_dec(args):
    ontzip = find_ontzip(args.ontzip)
    t0 = time.perf_counter()
    p = subprocess.run([ontzip, "dec", args.input, args.output],
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    dt = time.perf_counter() - t0
    if p.returncode != 0:
        raise SystemExit(p.stderr.decode("utf-8", "replace"))
    print(json.dumps({"input": args.input, "output": args.output,
                      "input_bytes": os.path.getsize(args.input),
                      "output_bytes": os.path.getsize(args.output),
                      "wall_s": round(dt, 3),
                      "ontzip_stderr": p.stderr.decode("utf-8", "replace").strip()}))


def cmd_table_enc(args):
    ontzip = find_ontzip(args.ontzip)
    t0 = time.perf_counter()
    pf = pq.ParquetFile(args.input)
    schema = pf.schema_arrow
    table = pf.read()
    t_read = time.perf_counter() - t0
    mode = args.mode
    if mode == "auto":
        if is_fastq_schema(schema):
            mode = "fastq"
        elif is_sam_schema(schema):
            mode = "sam"
        else:
            mode = "columnar"
    flags = 0
    t1 = time.perf_counter()
    if mode == "sam":
        samtools = find_samtools()
        core = sam_enc(table, ontzip, samtools, args.ref, args.threads)
        mode_code = MODE_SAM
        if args.ref:
            flags |= 1
        detail = "sam->bam->ontzip bam codec"
        t_enc = time.perf_counter() - t1
    else:
        pqt = build_pqt(table)
        t2 = time.perf_counter()
        core, estderr = run_ontzip_table(ontzip, "enc", mode, pqt)
        mode_code = MODE_FASTQ if mode == "fastq" else MODE_COLUMNAR
        detail = estderr
        t_enc = time.perf_counter() - t2
    write_archive(args.output, mode_code, flags, schema, core)
    t_total = time.perf_counter() - t0
    print(json.dumps({
        "input": args.input, "output": args.output, "mode": mode,
        "rows": table.num_rows, "cols": table.num_columns,
        "input_bytes": os.path.getsize(args.input),
        "archive_bytes": os.path.getsize(args.output),
        "core_bytes": len(core),
        "read_s": round(t_read, 3), "encode_s": round(t_enc, 3),
        "total_s": round(t_total, 3), "detail": detail,
        "rss_self_kb": resource.getrusage(resource.RUSAGE_SELF).ru_maxrss,
        "rss_children_kb": resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss,
    }))


def cmd_table_dec(args):
    ontzip = find_ontzip(args.ontzip)
    t0 = time.perf_counter()
    mode, flags, schema, core = read_archive(args.input)
    t1 = time.perf_counter()
    if mode == MODE_SAM:
        samtools = find_samtools()
        table = sam_dec(core, schema, ontzip, samtools, args.ref, args.threads)
        detail = "ontzip bam codec->bam->sam"
    else:
        pqt, estderr = run_ontzip_table(ontzip, "dec", None, core)
        n_rows, cols = parse_pqt(pqt)
        table = columns_to_table(schema, n_rows, cols)
        detail = estderr
    t_dec = time.perf_counter() - t1
    pq.write_table(table, args.output, compression="zstd", compression_level=3)
    t_total = time.perf_counter() - t0
    print(json.dumps({
        "input": args.input, "output": args.output, "mode": mode,
        "rows": table.num_rows, "cols": table.num_columns,
        "archive_bytes": os.path.getsize(args.input),
        "output_bytes": os.path.getsize(args.output),
        "decode_s": round(t_dec, 3), "total_s": round(t_total, 3),
        "detail": detail,
        "rss_self_kb": resource.getrusage(resource.RUSAGE_SELF).ru_maxrss,
        "rss_children_kb": resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss,
    }))


def cmd_verify(args):
    ta = pq.read_table(args.a)
    tb = pq.read_table(args.b)
    ha = canonical_hash(ta)
    hb = canonical_hash(tb)
    out = {
        "a": args.a, "b": args.b,
        "rows_a": ta.num_rows, "rows_b": tb.num_rows,
        "cols_a": ta.num_columns, "cols_b": tb.num_columns,
        "schema_equal": bool(ta.schema.equals(tb.schema)),
        "table_equal": bool(ta.equals(tb)),
        "canonical_hash_a": ha, "canonical_hash_b": hb,
        "canonical_match": ha == hb,
    }
    print(json.dumps(out))
    if not (out["schema_equal"] and out["table_equal"] and out["canonical_match"]):
        raise SystemExit(1)


def cmd_info(args):
    mode, flags, schema, core = read_archive(args.input)
    names = {MODE_COLUMNAR: "columnar", MODE_FASTQ: "fastq", MODE_SAM: "sam"}
    print(json.dumps({
        "input": args.input, "mode": names.get(mode, str(mode)),
        "flags": flags, "core_bytes": len(core),
        "rows": None, "schema": [{"name": f.name, "type": str(f.type)} for f in schema],
    }))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("generic-enc")
    p.add_argument("input")
    p.add_argument("output")
    p.add_argument("--ontzip", default=None)
    p.set_defaults(func=cmd_generic_enc)
    p = sub.add_parser("generic-dec")
    p.add_argument("input")
    p.add_argument("output")
    p.add_argument("--ontzip", default=None)
    p.set_defaults(func=cmd_generic_dec)
    p = sub.add_parser("table-enc")
    p.add_argument("input")
    p.add_argument("output")
    p.add_argument("--mode", choices=["auto", "columnar", "fastq", "sam"], default="auto")
    p.add_argument("--ref", default=None)
    p.add_argument("--ontzip", default=None)
    p.add_argument("--threads", type=int, default=4)
    p.set_defaults(func=cmd_table_enc)
    p = sub.add_parser("table-dec")
    p.add_argument("input")
    p.add_argument("output")
    p.add_argument("--ref", default=None)
    p.add_argument("--ontzip", default=None)
    p.add_argument("--threads", type=int, default=4)
    p.set_defaults(func=cmd_table_dec)
    p = sub.add_parser("verify")
    p.add_argument("a")
    p.add_argument("b")
    p.set_defaults(func=cmd_verify)
    p = sub.add_parser("info")
    p.add_argument("input")
    p.set_defaults(func=cmd_info)
    args = ap.parse_args()
    args.func(args)


if __name__ == "__main__":
    main()
