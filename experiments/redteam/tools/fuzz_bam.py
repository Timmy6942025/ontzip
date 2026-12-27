#!/usr/bin/env python3
"""Fuzz the native BAM codec: raw BAM + BGZF mutations + container payload mutations.

Usage:
  fuzz_bam.py [--bin PATH] [--bam FILE] [--random N] [--timeout SEC]
              [--out results.json] [--seed N] [--quick] [--limit N]

File-level: mutates a valid uncompressed BAM stream and a BGZF-wrapped .bam
(truncations, byte/bit flips, appends, random multi-byte edits, targeted header/record
field mutations) and runs `enc --codec bam` (+ `dec` if enc succeeds). Any trap, crash,
timeout, or silent corruption is recorded with a repro file.

Container-level: encodes the valid BAM, keeps block 0 valid, mutates block 1+ payloads
wrapped in valid container framing (block header CRC + comp_crc32c valid, raw CRCs zero)
and runs `dec` + `info`.
"""
import argparse
import gzip
import json
import os
import random
import shutil
import struct
import sys
import tempfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, HERE)
import ref
import bam_build as B
from run_redteam import run_cmd, classify

SERIOUS = ("trap", "crash", "timeout", "silent_corruption")


def bgzf_decompress_prefix(data):
    """Decompress as many complete BGZF members as possible (gzip ignores trailing garbage)."""
    out = b""
    rest = data
    while rest:
        d = zlib.decompressobj(16 + zlib.MAX_WBITS)
        try:
            out += d.decompress(rest)
            out += d.flush()
        except Exception:
            break
        if not d.eof:
            break
        rest = d.unused_data
    return out


def file_mutations(data, rng, random_n, quick, is_bgzf=False):
    n = len(data)
    if not quick and n <= 4096:
        truncs = list(range(n))
    else:
        truncs = sorted(set(list(range(min(n, 128))) + list(range(max(0, n - 128), n)) +
                            [rng.randrange(n) for _ in range(128)]))
    for L in truncs:
        yield f"trunc@{L}", data[:L]
    if not quick and n <= 4096:
        offs = list(range(n))
    else:
        offs = sorted(set(list(range(min(n, 128))) + list(range(max(0, n - 128), n)) +
                          rng.sample(range(n), min(n, 256))))
    for off in offs:
        m = bytearray(data)
        m[off] ^= 0xFF
        yield f"xor_ff@{off}", bytes(m)
    for off in offs[:64]:
        for bit in (0, 7):
            m = bytearray(data)
            m[off] ^= (1 << bit)
            yield f"bit{bit}@{off}", bytes(m)
    for extra in (b"\x00", b"\xff", b"garbage!", b"\x00" * 16):
        yield f"append_{len(extra)}", data + extra
    if not is_bgzf:
        # targeted BAM header / record field mutations
        if len(data) >= 12:
            for off, width, name, vals in [
                (4, 4, "l_text", [0, 1, -1, 0x7FFFFFFF]),
                (8, 4, "n_ref", [0, 1, -1, 0x7FFFFFFF]),
            ]:
                for val in vals:
                    m = bytearray(data)
                    m[off:off + width] = struct.pack("<i", val)
                    yield f"{name}={val}", bytes(m)
        # record fields after header
        try:
            l_text = struct.unpack_from("<i", data, 4)[0]
            n_ref = struct.unpack_from("<i", data, 8 + l_text)[0]
            off = 12 + l_text
            for _ in range(max(0, n_ref)):
                l_name = struct.unpack_from("<i", data, off)[0]
                off += 4 + l_name + 4
            if off + 4 <= len(data):
                for roff, width, name, vals in [
                    (off, 4, "rec_block_size", [0, 1, 31, 32, -1, 0x7FFFFFFF]),
                    (off + 4, 4, "rec_refid", [-1, 0, 1, 5, 0x7FFFFFFF]),
                    (off + 8, 4, "rec_pos", [-1, -2, 0, 0x7FFFFFFF]),
                    (off + 12, 1, "rec_l_read_name", [0, 1, 255]),
                    (off + 16, 2, "rec_n_cigar", [0, 1, 0xFFFF]),
                    (off + 18, 2, "rec_flag", [0, 4, 0x100, 0x800, 0xFFFF]),
                    (off + 20, 4, "rec_l_seq", [0, 1, -1, 0x7FFFFFFF]),
                ]:
                    for val in vals:
                        m = bytearray(data)
                        if width == 1:
                            m[roff] = val & 0xFF
                        elif width == 2:
                            m[roff:roff + 2] = struct.pack("<H", val & 0xFFFF)
                        else:
                            m[roff:roff + 4] = struct.pack("<i", val)
                        yield f"{name}={val}", bytes(m)
        except Exception:
            pass
    else:
        # BGZF-specific: strip EOF marker, corrupt CRC/ISIZE, alter BSIZE
        if len(data) >= 28:
            yield "bgzf_strip_eof", data[:-28]
        for off, width, name, vals in [
            (len(data) - 8, 4, "bgzf_isize", [0, 1, 0xFFFFFFFF]),
            (len(data) - 12, 4, "bgzf_crc", [0, 1, 0xFFFFFFFF]),
        ]:
            for val in vals:
                m = bytearray(data)
                m[off:off + width] = struct.pack("<I", val)
                yield f"{name}={val}", bytes(m)
    for i in range(random_n):
        m = bytearray(data)
        k = rng.randint(1, min(8, max(1, n)))
        desc = []
        for _ in range(k):
            off = rng.randrange(n)
            val = rng.randrange(256)
            m[off] = val
            desc.append(f"{off}:{val}")
        yield "rand_" + ",".join(desc[:4]), bytes(m)


def payload_mutations(payload, rng, random_n):
    n = len(payload)
    if n <= 256:
        truncs = list(range(n + 1))
    else:
        truncs = sorted(set(list(range(64)) + [n] + [rng.randrange(n + 1) for _ in range(128)]))
    for L in truncs:
        yield f"trunc@{L}", payload[:L]
    if n <= 256:
        offs = list(range(n))
    else:
        offs = sorted(set(list(range(64)) + list(range(max(0, n - 64), n)) +
                          [rng.randrange(n) for _ in range(128)]))
    for off in offs:
        m = bytearray(payload)
        m[off] ^= 0xFF
        yield f"flip@{off}", bytes(m)
    for L in [0, 1, 2, 3, 4, 7, 8, 15, 16, 31, 32, 63, 64, 127, 128, 255, 256, 1024]:
        yield f"zeros_{L}", b"\x00" * L
        yield f"ff_{L}", b"\xff" * L
        yield f"rand_{L}", bytes(rng.randrange(256) for _ in range(L))
    for i in range(random_n):
        L = rng.choice([0, 1, 2, 4, 8, 16, 32, 64, 128, 256])
        yield f"rnd{i}_{L}", bytes(rng.randrange(256) for _ in range(L))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default=os.path.join(ROOT, "build", "ontzip"))
    ap.add_argument("--codec", default="bam", choices=["bam", "bam2"])
    ap.add_argument("--bam", default=None)
    ap.add_argument("--random", type=int, default=200)
    ap.add_argument("--timeout", type=float, default=10.0)
    ap.add_argument("--out", default=os.path.join(HERE, "..", "build", "fuzz_bam.json"))
    ap.add_argument("--seed", type=int, default=20261226)
    ap.add_argument("--quick", action="store_true")
    ap.add_argument("--limit", type=int, default=0)
    args = ap.parse_args()
    tmp = tempfile.mkdtemp(prefix="ontzip-fuzz-bam-")
    repro_dir = os.path.join(HERE, "..", "build", "fuzz_repro")
    os.makedirs(repro_dir, exist_ok=True)
    try:
        raw_bam = open(args.bam, "rb").read() if args.bam else B.make_valid_bam(3, True)
        bgzf_bam = B.bgzf_compress(raw_bam)
        print(f"base BAM: {len(raw_bam)} bytes raw, {len(bgzf_bam)} bytes BGZF")
        rng = random.Random(args.seed)
        counts = {}
        findings = []
        total = 0

        def note(verdict, label, detail, repro_bytes=None, suffix=".bam"):
            counts[verdict] = counts.get(verdict, 0) + 1
            if verdict in SERIOUS:
                rid = f"{len(findings):04d}"
                rpath = os.path.join(repro_dir, f"bam_{rid}_{label.replace('/', '_').replace(':', '_').replace('@', '_')}{suffix}")
                if repro_bytes is not None:
                    open(rpath, "wb").write(repro_bytes)
                findings.append(dict(id=rid, label=label, verdict=verdict, detail=detail,
                                     repro=rpath))
                print(f"[{verdict}] {label}: {detail[:160]} -> {rpath}")

        mut_path = os.path.join(tmp, "mut.bam")
        enc_path = os.path.join(tmp, "mut.ontz")
        dec_path = os.path.join(tmp, "mut.dec")
        for is_bgzf, base in ((False, raw_bam), (True, bgzf_bam)):
            tag = "bgzf" if is_bgzf else "raw"
            for label, mut in file_mutations(base, rng, args.random, args.quick, is_bgzf):
                if args.limit and total >= args.limit:
                    break
                total += 1
                open(mut_path, "wb").write(mut)
                for p in (enc_path, dec_path):
                    if os.path.exists(p):
                        os.unlink(p)
                r = run_cmd([args.bin, "enc", "--codec", args.codec, mut_path, enc_path],
                            timeout=args.timeout)
                v, d = classify(r)
                if v in ("trap", "crash", "timeout"):
                    note(v, f"{tag}:{label}", "enc: " + d, mut)
                    continue
                if v == "clean_fail":
                    note("clean_fail", f"{tag}:{label}", d)
                    continue
                if not os.path.exists(enc_path):
                    note("silent_corruption", f"{tag}:{label}", "enc exit 0 but no output file", mut)
                    continue
                r2 = run_cmd([args.bin, "dec", enc_path, dec_path], timeout=args.timeout)
                v2, d2 = classify(r2)
                if v2 in ("trap", "crash", "timeout"):
                    note(v2, f"{tag}:{label}", "dec: " + d2, mut)
                    continue
                if v2 != "ok":
                    note("accepted_invalid", f"{tag}:{label}", "enc ok, dec clean fail: " + d2)
                    continue
                out = open(dec_path, "rb").read() if os.path.exists(dec_path) else None
                expected = mut
                if is_bgzf:
                    try:
                        expected = gzip.decompress(mut)
                    except Exception:
                        expected = bgzf_decompress_prefix(mut) or None
                if out == mut or (expected is not None and out == expected):
                    note("accepted_same", f"{tag}:{label}", "round-tripped")
                else:
                    note("silent_corruption", f"{tag}:{label}",
                         f"decoded {len(out) if out is not None else 'missing'} != input {len(mut)}",
                         mut)
                ri = run_cmd([args.bin, "info", enc_path], timeout=args.timeout)
                vi, di = classify(ri)
                if vi in ("trap", "crash", "timeout"):
                    note(vi, f"{tag}:{label}", "info: " + di, mut)
                if total % 500 == 0:
                    print(f"  ... {total} file mutations, counts={counts}")

        # ---- container payload mutations ----
        base_bam = os.path.join(tmp, "base.bam")
        base_ontz = os.path.join(tmp, "base.ontz")
        open(base_bam, "wb").write(raw_bam)
        r = run_cmd([args.bin, "enc", "--codec", args.codec, base_bam, base_ontz], timeout=30)
        v, d = classify(r)
        if v != "ok":
            raise SystemExit(f"base bam encode failed: {v} {d}")
        base = open(base_ontz, "rb").read()
        parsed = ref.parse_container(base)
        file_codec = base[5]
        blocks = parsed["blocks"]
        print(f"base container: {len(base)} bytes, {len(blocks)} blocks, file_codec={file_codec}")
        b0 = blocks[0]
        frame0 = base[b0["offset"]:b0["offset"] + 40 + b0["comp_len"]]
        targets = [(0, b0)]
        for b in blocks[1:3]:
            targets.append((b["seq"], b))
        ctotal = 0
        for seq, blk in targets:
            payload = blk["comp"]
            for label, mut in payload_mutations(payload, rng, max(20, args.random // 4)):
                ctotal += 1
                hdr = ref.block_header(blk["codec"], blk["raw_len"], len(mut), 0,
                                       ref.crc32c(mut), 0, seq=seq)
                if seq == 0:
                    cdata = ref.file_header(codec=file_codec, flags=0) + hdr + mut
                else:
                    cdata = ref.file_header(codec=file_codec, flags=0) + frame0 + hdr + mut
                cpath = os.path.join(tmp, "cmut.ontz")
                dpath = os.path.join(tmp, "cmut.dec")
                open(cpath, "wb").write(cdata)
                if os.path.exists(dpath):
                    os.unlink(dpath)
                rr = run_cmd([args.bin, "dec", cpath, dpath], timeout=args.timeout)
                vv, dd = classify(rr)
                if vv in ("trap", "crash", "timeout"):
                    note(vv, f"blk{seq}:{label}", "dec: " + dd, cdata, ".ontz")
                elif vv == "ok":
                    note("accepted", f"blk{seq}:{label}", "dec accepted")
                else:
                    note("clean_fail", f"blk{seq}:{label}", dd)
                ri = run_cmd([args.bin, "info", cpath], timeout=args.timeout)
                vi, di = classify(ri)
                if vi in ("trap", "crash", "timeout"):
                    note(vi, f"blk{seq}:{label}", "info: " + di, cdata, ".ontz")
                if ctotal % 500 == 0:
                    print(f"  ... {ctotal} payload mutations, counts={counts}")

        print(f"total {total} file + {ctotal} payload mutations, counts={json.dumps(counts, sort_keys=True)}")
        os.makedirs(os.path.dirname(args.out), exist_ok=True)
        with open(args.out, "w") as f:
            json.dump(dict(raw_size=len(raw_bam), bgzf_size=len(bgzf_bam),
                           file_mutations=total, payload_mutations=ctotal,
                           counts=counts, findings=findings), f, indent=1)
        print("wrote", args.out)
        return 1 if findings else 0
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
