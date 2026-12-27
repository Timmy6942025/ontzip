#!/usr/bin/env python3
"""ONTZ-style columnar VCF prototype (lossless over VCF text).

Splits a VCF into typed column streams, then compresses each stream with zstd
(or an order-3 rANS coder for pure-ACGT REF/ALT DNA streams):

  header            verbatim # lines
  chrom_dict/idx    chromosome dictionary + per-record index
  pos_delta         zigzag varint delta (reset per chromosome)
  id/qual/filter    generic string columns (raw / dictionary / int varint)
  ref_* / alt_*     allele streams: 2-bit packed ACGT DNA or raw escape;
                    DNA stream coded with zstd, 2-bit+zstd, or order-3 rANS
  info_patterns/idx INFO key-order patterns + per-key typed value columns
  format_patterns/idx FORMAT patterns + per-(sample,subfield) typed columns
  fmt_count_<s>     number of ':'-separated values per sample (handles short samples)

Modes: encode, decode, verify, stats.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

import zstandard as zstd

MAGIC = b"VCZ1"
INT_RE = re.compile(r"^-?[0-9]+$")
NUM_RE = re.compile(r"^-?(0|[1-9][0-9]*)(\.[0-9]+)?$")
UUID_RE = re.compile(r"^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$")
HERE = os.path.dirname(os.path.abspath(__file__))
DNA_RANS = os.environ.get("DNA_RANS", os.path.join(HERE, "dna_rans"))


def parse_num(v):
    """Return (unscaled_int, ndec) for a canonical decimal string, else None."""
    if not NUM_RE.match(v):
        return None
    neg = v.startswith("-")
    s = v[1:] if neg else v
    if "." in s:
        ip, fp = s.split(".", 1)
        nd = len(fp)
        if nd > 6:
            return None
        val = int(ip) * (10 ** nd) + int(fp)
    else:
        nd = 0
        val = int(s)
    if neg:
        if val == 0:
            return None
        val = -val
    return val, nd


def fmt_num(val, nd):
    neg = val < 0
    a = -val if neg else val
    if nd == 0:
        s = str(a)
    else:
        p = 10 ** nd
        s = "%d.%0*d" % (a // p, nd, a % p)
    return ("-" + s) if neg else s


def dedup_ann(v, ref_s, alts):
    """Replace REF/ALT sequence occurrences in ANN with \\x01 markers (lossless)."""
    if "\x01" in v:
        v = v.replace("\x01", "\x01\x00")
    pats = []
    if len(ref_s) >= 10:
        pats.append((ref_s, "\x01R"))
    for i, a in enumerate(alts):
        if i < 26 and len(a) >= 10:
            pats.append((a, "\x01" + chr(65 + i)))
    pats.sort(key=lambda x: -len(x[0]))
    for seq, mark in pats:
        if seq in v:
            v = v.replace(seq, mark)
    return v


def restore_ann(v, ref_s, alts):
    if "\x01" not in v:
        return v
    for i, a in enumerate(alts):
        if i < 26:
            mark = "\x01" + chr(65 + i)
            if mark in v:
                v = v.replace(mark, a)
    if "\x01R" in v:
        v = v.replace("\x01R", ref_s)
    if "\x01\x00" in v:
        v = v.replace("\x01\x00", "\x01")
    return v


def put_varint(buf, v):
    while v >= 0x80:
        buf.append((v & 0x7F) | 0x80)
        v >>= 7
    buf.append(v)


def get_varint(data, pos):
    shift = 0
    val = 0
    while True:
        b = data[pos]
        pos += 1
        val |= (b & 0x7F) << shift
        if b < 0x80:
            return val, pos
        shift += 7


def zigzag(v):
    return (v << 1) ^ (v >> 63)


def unzigzag(u):
    return (u >> 1) ^ -(u & 1)


def put_bytes(buf, b):
    put_varint(buf, len(b))
    buf += b


def get_bytes(data, pos):
    n, pos = get_varint(data, pos)
    return data[pos:pos + n], pos + n


def encode_str_col(values):
    """Generic string column: mode 0=raw, 1=dict, 2=int varint, 3=numeric+special."""
    n = len(values)
    buf = bytearray()
    if n == 0:
        buf.append(0)
        put_varint(buf, 0)
        return bytes(buf)
    uniq = {}
    all_int = True
    num_ok = 0
    specials = {}
    for v in values:
        if v not in uniq:
            uniq[v] = len(uniq)
        if all_int and not INT_RE.match(v):
            all_int = False
        pn = parse_num(v)
        if pn is not None:
            num_ok += 1
        elif v not in specials and len(specials) <= 4096:
            specials[v] = len(specials)
    nu = len(uniq)
    if all_int and nu > 4096:
        buf.append(2)
        put_varint(buf, n)
        for v in values:
            put_varint(buf, zigzag(int(v)))
        return bytes(buf)
    if num_ok * 2 >= n and len(specials) <= 4096 and num_ok > 0:
        buf.append(3)
        put_varint(buf, n)
        put_varint(buf, len(specials))
        for s in specials:
            put_bytes(buf, s.encode("utf-8"))
        for v in values:
            pn = parse_num(v)
            if pn is None:
                buf.append(0)
                put_varint(buf, specials[v])
            else:
                val, nd = pn
                buf.append(nd + 1)
                put_varint(buf, zigzag(val))
        return bytes(buf)
    if nu <= 4096 and (nu * 2 <= n or n <= 64):
        buf.append(1)
        put_varint(buf, n)
        put_varint(buf, nu)
        for s in uniq:
            put_bytes(buf, s.encode("utf-8"))
        for v in values:
            put_varint(buf, uniq[v])
        return bytes(buf)
    buf.append(0)
    put_varint(buf, n)
    for v in values:
        put_bytes(buf, v.encode("utf-8"))
    return bytes(buf)


def decode_str_col(data):
    mode = data[0]
    pos = 1
    n, pos = get_varint(data, pos)
    out = []
    if mode == 0:
        for _ in range(n):
            b, pos = get_bytes(data, pos)
            out.append(b.decode("utf-8"))
    elif mode == 1:
        nu, pos = get_varint(data, pos)
        uniq = []
        for _ in range(nu):
            b, pos = get_bytes(data, pos)
            uniq.append(b.decode("utf-8"))
        for _ in range(n):
            idx, pos = get_varint(data, pos)
            out.append(uniq[idx])
    elif mode == 2:
        for _ in range(n):
            u, pos = get_varint(data, pos)
            out.append(str(unzigzag(u)))
    elif mode == 3:
        ns, pos = get_varint(data, pos)
        specials = []
        for _ in range(ns):
            b, pos = get_bytes(data, pos)
            specials.append(b.decode("utf-8"))
        for _ in range(n):
            tag = data[pos]
            pos += 1
            if tag == 0:
                idx, pos = get_varint(data, pos)
                out.append(specials[idx])
            else:
                u, pos = get_varint(data, pos)
                out.append(fmt_num(unzigzag(u), tag - 1))
    else:
        raise ValueError("bad str col mode %d" % mode)
    return out


def pack2bit(s):
    out = bytearray((len(s) + 3) // 4)
    m = {"A": 0, "C": 1, "G": 2, "T": 3}
    for i, ch in enumerate(s):
        out[i >> 2] |= m[ch] << ((i & 3) * 2)
    return bytes(out)


def unpack2bit(data, n):
    b = "ACGT"
    out = []
    for i in range(n):
        out.append(b[(data[i >> 2] >> ((i & 3) * 2)) & 3])
    return "".join(out)


def encode_allele(s, meta, dna, raw):
    if s and all(c in "ACGT" for c in s):
        meta.append(0)
        put_varint(meta, len(s))
        dna.append(s)
    else:
        meta.append(1)
        put_varint(meta, len(s))
        raw.extend(s.encode("utf-8"))


def decode_alleles(meta, dna, raw, pos_dna, pos_raw, n_alleles):
    out = []
    for _ in range(n_alleles):
        flag = meta[0]
        meta = meta[1:]
        ln, meta = get_varint(meta, 0)
        if flag == 0:
            out.append(dna[pos_dna:pos_dna + ln])
            pos_dna += ln
        else:
            b = raw[pos_raw:pos_raw + ln]
            pos_raw += ln
            out.append(b.decode("utf-8"))
    return out, meta, pos_dna, pos_raw


def compress_stream(raw, level, codec=0):
    if codec == 1:
        with tempfile.TemporaryDirectory() as td:
            fi = os.path.join(td, "in")
            fo = os.path.join(td, "out")
            with open(fi, "wb") as f:
                f.write(raw)
            subprocess.run([DNA_RANS, "enc", fi, fo], check=True, stderr=subprocess.DEVNULL)
            with open(fo, "rb") as f:
                return f.read()
    return zstd.ZstdCompressor(level=level).compress(raw)


def decompress_stream(comp, codec=0):
    if codec == 1:
        with tempfile.TemporaryDirectory() as td:
            fi = os.path.join(td, "in")
            fo = os.path.join(td, "out")
            with open(fi, "wb") as f:
                f.write(comp)
            subprocess.run([DNA_RANS, "dec", fi, fo], check=True, stderr=subprocess.DEVNULL)
            with open(fo, "rb") as f:
                return f.read()
    return zstd.ZstdDecompressor().decompress(comp)


def open_vcf(path):
    if path.endswith(".gz") or path.endswith(".bgz"):
        return subprocess.Popen(["/Users/Timothy/.homebrew/bin/bgzip", "-dc", path],
                                stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    return None


def encode_vcf(path, out_path, level=19, dna_mode="rans", limit=None):
    t0 = time.perf_counter()
    proc = open_vcf(path)
    f = proc.stdout if proc else open(path, "rb")
    header = bytearray()
    samples = []
    streams = {}          # name -> list of values (str) or bytearray
    chroms = {}
    chrom_idx = bytearray()
    pos_delta = bytearray()
    prev_chrom = None
    prev_pos = 0
    id_vals = []
    qual_vals = []
    filter_vals = []
    ref_meta = bytearray()
    ref_dna = []
    ref_raw = bytearray()
    alt_meta = bytearray()
    alt_dna = []
    alt_raw = bytearray()
    info_patterns = {}
    info_pattern_idx = bytearray()
    info_vals = {}
    bs_pos = []
    fmt_patterns = {}
    fmt_pattern_idx = bytearray()
    fmt_vals = {}
    fmt_counts = []
    n = 0
    stopped = False
    while True:
        line = f.readline()
        if not line:
            break
        if line.startswith(b"##"):
            header += line
            continue
        if line.startswith(b"#CHROM"):
            header += line
            fields = line.rstrip(b"\n").split(b"\t")
            samples = [x.decode("utf-8") for x in fields[9:]]
            fmt_counts = [bytearray() for _ in samples]
            continue
        fields = line.rstrip(b"\n").split(b"\t")
        if len(fields) != 9 + len(samples):
            raise ValueError("bad field count %d at record %d" % (len(fields), n))
        chrom = fields[0].decode("utf-8")
        if chrom not in chroms:
            chroms[chrom] = len(chroms)
        ci = chroms[chrom]
        put_varint(chrom_idx, ci)
        pos = int(fields[1])
        if chrom == prev_chrom:
            put_varint(pos_delta, zigzag(pos - prev_pos))
        else:
            put_varint(pos_delta, zigzag(pos))
        prev_chrom = chrom
        prev_pos = pos
        id_vals.append(fields[2].decode("utf-8"))
        ref_str = fields[3].decode("utf-8")
        encode_allele(ref_str, ref_meta, ref_dna, ref_raw)
        alts = fields[4].decode("utf-8").split(",")
        put_varint(alt_meta, len(alts))
        for a in alts:
            encode_allele(a, alt_meta, alt_dna, alt_raw)
        qual_vals.append(fields[5].decode("utf-8"))
        filter_vals.append(fields[6].decode("utf-8"))
        info = fields[7].decode("utf-8")
        if info == ".":
            pat = ()
        else:
            toks = []
            for tok in info.split(";"):
                if "=" in tok:
                    k, v = tok.split("=", 1)
                    toks.append(k + "=")
                    if k == "ANN":
                        v = dedup_ann(v, ref_str, alts)
                    if k == "BS":
                        bs_pos.append(pos)
                    info_vals.setdefault(k, []).append(v)
                else:
                    toks.append(tok)
            pat = tuple(toks)
        if pat not in info_patterns:
            info_patterns[pat] = len(info_patterns)
        put_varint(info_pattern_idx, info_patterns[pat])
        fmt = fields[8].decode("utf-8")
        if fmt not in fmt_patterns:
            fmt_patterns[fmt] = len(fmt_patterns)
        put_varint(fmt_pattern_idx, fmt_patterns[fmt])
        keys = fmt.split(":")
        for si, s in enumerate(samples):
            sv = fields[9 + si].decode("utf-8")
            vals = sv.split(":")
            if len(vals) > len(keys):
                raise ValueError("sample has more values than FORMAT keys at record %d" % n)
            put_varint(fmt_counts[si], len(vals))
            for i, v in enumerate(vals):
                fmt_vals.setdefault((si, keys[i]), []).append(v)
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
    parse_s = time.perf_counter() - t0

    # ---- build raw streams ----
    raw_streams = {}
    raw_streams["header"] = bytes(header)
    b = bytearray()
    put_varint(b, len(chroms))
    for c in chroms:
        put_bytes(b, c.encode("utf-8"))
    raw_streams["chrom_dict"] = bytes(b)
    raw_streams["chrom_idx"] = bytes(chrom_idx)
    raw_streams["pos_delta"] = bytes(pos_delta)
    raw_streams["id"] = encode_str_col(id_vals)
    raw_streams["qual"] = encode_str_col(qual_vals)
    raw_streams["filter"] = encode_str_col(filter_vals)
    raw_streams["ref_meta"] = bytes(ref_meta)
    raw_streams["ref_raw"] = bytes(ref_raw)
    raw_streams["alt_meta"] = bytes(alt_meta)
    raw_streams["alt_raw"] = bytes(alt_raw)
    raw_streams["dna_mode"] = dna_mode.encode("ascii")
    ref_dna_s = "".join(ref_dna)
    alt_dna_s = "".join(alt_dna)
    b = bytearray()
    put_varint(b, len(info_patterns))
    for pat in info_patterns:
        put_bytes(b, ",".join(pat).encode("utf-8"))
    raw_streams["info_patterns"] = bytes(b)
    raw_streams["info_pattern_idx"] = bytes(info_pattern_idx)
    # BS = base position: encode as delta from POS when every token is an integer
    if "BS" in info_vals:
        vals = info_vals["BS"]
        ok = True
        for v in vals:
            for t in v.split(","):
                if not INT_RE.match(t):
                    ok = False
                    break
            if not ok:
                break
        if ok and len(bs_pos) == len(vals):
            b = bytearray()
            for v, p in zip(vals, bs_pos):
                ts = v.split(",")
                put_varint(b, len(ts))
                for t in ts:
                    put_varint(b, zigzag(int(t) - p))
            raw_streams["info_BS_delta"] = bytes(b)
            del info_vals["BS"]
    # RNAMES = comma-separated canonical UUIDs: encode as 16-byte binary tokens
    if "RNAMES" in info_vals:
        vals = info_vals["RNAMES"]
        ok = True
        for v in vals:
            for t in v.split(","):
                if not UUID_RE.match(t):
                    ok = False
                    break
            if not ok:
                break
        if ok:
            b = bytearray()
            for v in vals:
                ts = v.split(",")
                put_varint(b, len(ts))
                for t in ts:
                    b += bytes.fromhex(t.replace("-", ""))
            raw_streams["info_RNAMES_uuid"] = bytes(b)
            del info_vals["RNAMES"]
    for k, vals in info_vals.items():
        raw_streams["info_" + k] = encode_str_col(vals)
    b = bytearray()
    put_varint(b, len(fmt_patterns))
    for pat in fmt_patterns:
        put_bytes(b, pat.encode("utf-8"))
    raw_streams["format_patterns"] = bytes(b)
    raw_streams["format_pattern_idx"] = bytes(fmt_pattern_idx)
    for si in range(len(samples)):
        raw_streams["fmt_count_%d" % si] = bytes(fmt_counts[si])
    for (si, k), vals in fmt_vals.items():
        raw_streams["fmt_%d_%s" % (si, k)] = encode_str_col(vals)

    # ---- compress streams ----
    t_c = time.perf_counter()
    comp_streams = {}
    dna_codec = 0
    if dna_mode == "rans":
        dna_codec = 1
    for name, raw in raw_streams.items():
        comp_streams[name] = (0, len(raw), compress_stream(raw, level, 0))
    if dna_mode == "2bit":
        for name, s in (("ref_dna", ref_dna_s), ("alt_dna", alt_dna_s)):
            packed = pack2bit(s)
            comp_streams[name] = (0, len(packed), compress_stream(packed, level, 0))
    elif dna_mode == "rans":
        for name, s in (("ref_dna", ref_dna_s), ("alt_dna", alt_dna_s)):
            raw = s.encode("ascii")
            comp_streams[name] = (1, len(raw), compress_stream(raw, level, 1))
    else:  # zstd on ASCII DNA
        for name, s in (("ref_dna", ref_dna_s), ("alt_dna", alt_dna_s)):
            raw = s.encode("ascii")
            comp_streams[name] = (0, len(raw), compress_stream(raw, level, 0))
    compress_s = time.perf_counter() - t_c

    with open(out_path, "wb") as o:
        o.write(MAGIC)
        o.write(len(comp_streams).to_bytes(4, "little"))
        for name, (codec, raw_len, comp) in comp_streams.items():
            nb = name.encode("utf-8")
            o.write(len(nb).to_bytes(2, "little"))
            o.write(nb)
            o.write(bytes([codec]))
            o.write(raw_len.to_bytes(8, "little"))
            o.write(len(comp).to_bytes(8, "little"))
            o.write(comp)
    total_s = time.perf_counter() - t0
    return {"vcf": path, "out": out_path, "records": n, "bytes": os.path.getsize(out_path),
            "zstd_level": level, "dna_mode": dna_mode, "parse_s": round(parse_s, 3),
            "compress_s": round(compress_s, 3), "wall_s": round(total_s, 3),
            "streams": len(comp_streams)}


def read_container(path):
    with open(path, "rb") as f:
        data = f.read()
    if data[:4] != MAGIC:
        raise ValueError("bad magic")
    pos = 4
    ns = int.from_bytes(data[pos:pos + 4], "little")
    pos += 4
    streams = {}
    for _ in range(ns):
        nl = int.from_bytes(data[pos:pos + 2], "little")
        pos += 2
        name = data[pos:pos + nl].decode("utf-8")
        pos += nl
        codec = data[pos]
        pos += 1
        raw_len = int.from_bytes(data[pos:pos + 8], "little")
        pos += 8
        comp_len = int.from_bytes(data[pos:pos + 8], "little")
        pos += 8
        comp = data[pos:pos + comp_len]
        pos += comp_len
        streams[name] = (codec, raw_len, comp)
    return streams


def decode_vcf(in_path, out_path):
    t0 = time.perf_counter()
    streams = read_container(in_path)
    raw = {}
    for name, (codec, raw_len, comp) in streams.items():
        raw[name] = decompress_stream(comp, codec)
    header = raw["header"]
    # chrom dict
    b = raw["chrom_dict"]
    pos = 0
    nc, pos = get_varint(b, pos)
    chroms = []
    for _ in range(nc):
        s, pos = get_bytes(b, pos)
        chroms.append(s.decode("utf-8"))
    chrom_idx = raw["chrom_idx"]
    pos_delta = raw["pos_delta"]
    ids = decode_str_col(raw["id"])
    quals = decode_str_col(raw["qual"])
    filters = decode_str_col(raw["filter"])
    # info patterns
    b = raw["info_patterns"]
    pos = 0
    np_, pos = get_varint(b, pos)
    info_pats = []
    for _ in range(np_):
        s, pos = get_bytes(b, pos)
        info_pats.append(tuple(s.decode("utf-8").split(",")) if s else ())
    info_pidx = raw["info_pattern_idx"]
    info_cols = {}
    for name in raw:
        if name.startswith("info_") and name not in ("info_patterns", "info_pattern_idx",
                                                      "info_BS_delta", "info_RNAMES_uuid"):
            info_cols[name[5:]] = decode_str_col(raw[name])
    info_pos = {k: 0 for k in info_cols}
    bs_delta = raw.get("info_BS_delta")
    bs_cpos = 0
    rn_uuid = raw.get("info_RNAMES_uuid")
    rn_cpos = 0
    # format patterns
    b = raw["format_patterns"]
    pos = 0
    nf, pos = get_varint(b, pos)
    fmt_pats = []
    for _ in range(nf):
        s, pos = get_bytes(b, pos)
        fmt_pats.append(s.decode("utf-8"))
    fmt_pidx = raw["format_pattern_idx"]
    nsamples = 0
    while ("fmt_count_%d" % nsamples) in raw:
        nsamples += 1
    fmt_cols = {}
    for name in raw:
        if name.startswith("fmt_") and not name.startswith("fmt_count_"):
            rest = name[4:]
            si_s, key = rest.split("_", 1)
            fmt_cols[(int(si_s), key)] = decode_str_col(raw[name])
    fmt_pos = {k: 0 for k in fmt_cols}
    fmt_counts = [raw["fmt_count_%d" % si] for si in range(nsamples)]
    fmt_cpos = [0] * nsamples
    # allele streams
    ref_meta = raw["ref_meta"]
    ref_raw = raw["ref_raw"]
    alt_meta = raw["alt_meta"]
    alt_raw = raw["alt_raw"]
    dna_mode = raw.get("dna_mode", b"zstd").decode("ascii")
    if dna_mode == "2bit":
        n_ref = 0
        p = 0
        while p < len(ref_meta):
            flag = ref_meta[p]; p += 1
            ln, p = get_varint(ref_meta, p)
            if flag == 0:
                n_ref += ln
        n_alt = 0
        p = 0
        while p < len(alt_meta):
            na, p = get_varint(alt_meta, p)
            for _ in range(na):
                flag = alt_meta[p]; p += 1
                ln, p = get_varint(alt_meta, p)
                if flag == 0:
                    n_alt += ln
        ref_dna = unpack2bit(raw["ref_dna"], n_ref)
        alt_dna = unpack2bit(raw["alt_dna"], n_alt)
    else:
        ref_dna = raw["ref_dna"].decode("ascii")
        alt_dna = raw["alt_dna"].decode("ascii")
    ref_dpos = 0
    alt_dpos = 0
    ref_rpos = 0
    alt_rpos = 0
    ref_mpos = 0
    alt_mpos = 0
    ci_pos = 0
    pd_pos = 0
    ip_pos = 0
    fp_pos = 0
    prev_chrom = None
    prev_pos = 0
    n = len(ids)
    with open(out_path, "wb") as o:
        o.write(header)
        for i in range(n):
            ci, ci_pos = get_varint(chrom_idx, ci_pos)
            chrom = chroms[ci]
            d, pd_pos = get_varint(pos_delta, pd_pos)
            d = unzigzag(d)
            if chrom == prev_chrom:
                posv = prev_pos + d
            else:
                posv = d
            prev_chrom = chrom
            prev_pos = posv
            # ref
            flag = ref_meta[ref_mpos]; ref_mpos += 1
            ln, ref_mpos = get_varint(ref_meta, ref_mpos)
            if flag == 0:
                ref_s = ref_dna[ref_dpos:ref_dpos + ln]; ref_dpos += ln
            else:
                ref_s = ref_raw[ref_rpos:ref_rpos + ln].decode("utf-8"); ref_rpos += ln
            # alt
            na, alt_mpos = get_varint(alt_meta, alt_mpos)
            alts = []
            for _ in range(na):
                flag = alt_meta[alt_mpos]; alt_mpos += 1
                ln, alt_mpos = get_varint(alt_meta, alt_mpos)
                if flag == 0:
                    alts.append(alt_dna[alt_dpos:alt_dpos + ln]); alt_dpos += ln
                else:
                    alts.append(alt_raw[alt_rpos:alt_rpos + ln].decode("utf-8")); alt_rpos += ln
            ipat_i, ip_pos = get_varint(info_pidx, ip_pos)
            pat = info_pats[ipat_i]
            if not pat:
                info_s = "."
            else:
                toks = []
                for tok in pat:
                    if tok.endswith("="):
                        k = tok[:-1]
                        if k == "BS" and bs_delta is not None:
                            cnt, bs_cpos = get_varint(bs_delta, bs_cpos)
                            ts = []
                            for _ in range(cnt):
                                u, bs_cpos = get_varint(bs_delta, bs_cpos)
                                ts.append(str(posv + unzigzag(u)))
                            v = ",".join(ts)
                        elif k == "RNAMES" and rn_uuid is not None:
                            cnt, rn_cpos = get_varint(rn_uuid, rn_cpos)
                            ts = []
                            for _ in range(cnt):
                                hx = rn_uuid[rn_cpos:rn_cpos + 16].hex()
                                rn_cpos += 16
                                ts.append(hx[0:8] + "-" + hx[8:12] + "-" + hx[12:16] +
                                          "-" + hx[16:20] + "-" + hx[20:32])
                            v = ",".join(ts)
                        else:
                            v = info_cols[k][info_pos[k]]
                            info_pos[k] += 1
                        if k == "ANN":
                            v = restore_ann(v, ref_s, alts)
                        toks.append(k + "=" + v)
                    else:
                        toks.append(tok)
                info_s = ";".join(toks)
            fpat_i, fp_pos = get_varint(fmt_pidx, fp_pos)
            fmt_s = fmt_pats[fpat_i]
            keys = fmt_s.split(":")
            sample_strs = []
            for si in range(nsamples):
                cnt, fmt_cpos[si] = get_varint(fmt_counts[si], fmt_cpos[si])
                vals = []
                for j in range(cnt):
                    key = keys[j]
                    v = fmt_cols[(si, key)][fmt_pos[(si, key)]]
                    fmt_pos[(si, key)] += 1
                    vals.append(v)
                sample_strs.append(":".join(vals))
            parts = [chrom, str(posv), ids[i], ref_s, ",".join(alts), quals[i],
                     filters[i], info_s, fmt_s] + sample_strs
            o.write(("\t".join(parts) + "\n").encode("utf-8"))
    return {"in": in_path, "out": out_path, "records": n, "decode_s": round(time.perf_counter() - t0, 3)}


def cmd_stats(args):
    streams = read_container(args.vcz)
    rows = []
    for name, (codec, raw_len, comp) in streams.items():
        rows.append((len(comp), name, codec, raw_len))
    rows.sort(reverse=True)
    total = sum(r[0] for r in rows)
    print(json.dumps({"vcz": args.vcz, "bytes": os.path.getsize(args.vcz),
                      "streams": len(rows),
                      "top": [{"stream": r[1], "comp": r[0], "codec": r[2], "raw": r[3]}
                              for r in rows[:25]]}, indent=1))


def cmd_verify(args):
    with tempfile.TemporaryDirectory() as td:
        out = os.path.join(td, "dec.vcf")
        info = decode_vcf(args.vcz, out)
        h = hashlib.sha256()
        nbytes = 0
        with open(out, "rb") as f:
            for chunk in iter(lambda: f.read(1 << 20), b""):
                h.update(chunk)
                nbytes += len(chunk)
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
    stats = {"vcz": args.vcz, "vcf": args.vcf, "records": info["records"],
             "vcf_bytes": nbytes, "decode_s": info["decode_s"],
             "sha256_decoded": h.hexdigest(), "sha256_vcf": ref.hexdigest(),
             "match": h.hexdigest() == ref.hexdigest() and nbytes == ref_bytes}
    print(json.dumps(stats))
    if not stats["match"]:
        sys.exit(1)


def main():
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("encode")
    p.add_argument("vcf")
    p.add_argument("out")
    p.add_argument("--zstd-level", type=int, default=19)
    p.add_argument("--dna-mode", choices=["zstd", "2bit", "rans"], default="rans")
    p.add_argument("--limit", type=int, default=None)
    p = sub.add_parser("decode")
    p.add_argument("vcz")
    p.add_argument("out")
    p = sub.add_parser("verify")
    p.add_argument("vcz")
    p.add_argument("vcf")
    p = sub.add_parser("stats")
    p.add_argument("vcz")
    args = ap.parse_args()
    if args.cmd == "encode":
        print(json.dumps(encode_vcf(args.vcf, args.out, args.zstd_level, args.dna_mode, args.limit)))
    elif args.cmd == "decode":
        print(json.dumps(decode_vcf(args.vcz, args.out)))
    elif args.cmd == "verify":
        cmd_verify(args)
    elif args.cmd == "stats":
        cmd_stats(args)


if __name__ == "__main__":
    main()
