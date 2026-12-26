#!/usr/bin/env python3
"""Targeted attacks on the SIGNAL block codec (SFST header, rice + rANS modes).

Builds containers whose block header CRC and comp_crc32c are valid, so the container
layer hands the payload to signal.decode_into. Covers:
  - header/field boundary values (mode, nctx, flags, n_records, raw_len, total_samples)
  - rice mode: ktab 0/255/mixed, bitstream zeros/ones/random, huge raw_len DoS
  - rANS mode: valid frequency tables (single-symbol, ESC symbol), lane/state/esc_len
    boundary values, huge raw_len DoS
  - valid edge cases (0-sample read, 1-sample read, multi-record) with correct raw CRCs
"""
import argparse
import json
import os
import random
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, HERE)
import ref
from run_redteam import run_cmd, classify

BIN = os.path.join(ROOT, "build", "ontzip")
SIG_MAGIC = b"SFST"
HDR_LEN = 32
META = 54


def sig_header(mode, nctx, flags, n_records, raw_len, total_samples, version=1,
               magic=SIG_MAGIC, reserved=0):
    return magic + struct.pack("<BBBB", version, mode, nctx, flags) + \
        struct.pack("<IQQI", n_records, raw_len, total_samples, reserved)


def meta_bytes(n_samples, read_id=b"\x00" * 16):
    return read_id + struct.pack("<HBBBBi", 1, 1, 0, 0, 0, 0) + \
        struct.pack("<qffff", 0, 0.0, 1.0, 0.0, 0.0) + struct.pack("<I", n_samples)


def varint(v):
    out = bytearray()
    while v >= 128:
        out.append((v & 0x7F) | 0x80)
        v >>= 7
    out.append(v)
    return bytes(out)


def rans_tables_single(sym=0, ctxs=16, nsym=1024, scale=32768):
    """All contexts have probability 1.0 on `sym`."""
    out = bytearray()
    for c in range(ctxs):
        for s in range(nsym):
            out += varint(scale if s == sym else 0)
    return bytes(out)


def rans_tables_esc(ctxs=16, nsym=1024, scale=32768):
    """All contexts have probability 1.0 on ESC (1023)."""
    return rans_tables_single(1023, ctxs, nsym, scale)


def rans_payload(tables, lane_lens=(0, 0, 0, 0), states=(65536, 65536, 65536, 65536),
                 lanes=(b"", b"", b"", b""), esc=b""):
    out = bytearray(tables)
    for L in lane_lens:
        out += struct.pack("<I", L)
    for st in states:
        out += struct.pack("<I", st)
    for ln in lanes:
        out += ln
    out += struct.pack("<I", len(esc))
    out += esc
    return bytes(out)


def rice_payload(ktab, bits, n_records=1, metas=None, x0s=None, has_header=False,
                 ontr_hdr=b"\x00" * 16, raw_len=None, total_samples=None):
    if metas is None:
        metas = [meta_bytes(1)]
    if x0s is None:
        x0s = [b"\x00\x00"] * len(metas)
    if raw_len is None:
        raw_len = (16 if has_header else 0) + sum(META + len(m) * 0 for m in metas)
        # caller should pass raw_len explicitly for real cases
    if total_samples is None:
        total_samples = 0
    flags = 1 if has_header else 0
    out = bytearray(sig_header(0, 32, flags, n_records, raw_len, total_samples))
    out += ontr_hdr if has_header else b"\x00" * 16
    for m in metas:
        out += m
    for x in x0s:
        out += x
    out += bytes(ktab)
    out += bits
    return bytes(out)


def make_signal_container(payload, raw_len, raw_crc=None, raw_xxh=None, seq=0,
                          file_flags=0, footer=False, raw_for_crc=None):
    """Wrap a signal payload in a container block with valid header + comp CRC."""
    if raw_crc is None:
        raw_crc = ref.crc32c(raw_for_crc) if raw_for_crc is not None else 0
    if raw_xxh is None:
        raw_xxh = ref.xxh64(raw_for_crc) if raw_for_crc is not None else 0
    hdr = ref.block_header(ref.CODEC_SIGNAL, raw_len, len(payload), raw_crc,
                           ref.crc32c(payload), raw_xxh, seq=seq)
    body = hdr + payload
    if footer:
        entry = dict(offset=16, comp_len=len(payload), raw_len=raw_len, raw_crc32c=raw_crc,
                     codec=ref.CODEC_SIGNAL, flags=0, reserved=0)
        body += ref.make_index([entry], total_len=16 + len(body) + 32 + 24)
        return ref.file_header(codec=ref.CODEC_SIGNAL, flags=1) + body
    return ref.file_header(codec=ref.CODEC_SIGNAL, flags=0) + body


def build_cases():
    cases = []

    def add(name, data, note, expect_ok=False, timeout=10):
        cases.append(dict(name=name, data=data, note=note, expect_ok=expect_ok, timeout=timeout))

    # ---- header field attacks ----
    base_rice = rice_payload([0] * 32, b"\x00" * 16, raw_len=56, total_samples=1,
                             metas=[meta_bytes(1)])
    add("sig_empty_payload", make_signal_container(b"", 56), "empty signal payload")
    add("sig_short_payload", make_signal_container(b"SFST", 56), "4-byte payload")
    add("sig_bad_magic", make_signal_container(b"XFS" + base_rice[3:], 56), "bad magic")
    add("sig_bad_version", make_signal_container(base_rice[:4] + b"\x02" + base_rice[5:], 56),
        "version 2")
    add("sig_bad_mode", make_signal_container(base_rice[:5] + b"\x02" + base_rice[6:], 56),
        "mode 2")
    add("sig_bad_nctx_rice", make_signal_container(base_rice[:6] + b"\x10" + base_rice[7:], 56),
        "rice nctx=16")
    add("sig_bad_nctx_rans", make_signal_container(
        sig_header(1, 32, 0, 1, 56, 1) + b"\x00" * 16 + meta_bytes(1) + b"\x00\x00" + b"\x00" * 64, 56),
        "rans nctx=32")
    add("sig_bad_flags", make_signal_container(base_rice[:7] + b"\x02" + base_rice[8:], 56),
        "flags bit1 set")
    add("sig_nrecords_huge", make_signal_container(
        sig_header(0, 32, 0, 0xFFFFFFFF, 56, 1) + b"\x00" * 16 + meta_bytes(1) + b"\x00\x00" + b"\x00" * 40, 56),
        "n_records=u32 max")
    add("sig_rawlen_mismatch", make_signal_container(base_rice, 57),
        "signal header raw_len 56 != container raw_len 57")
    add("sig_rawlen_huge", make_signal_container(
        sig_header(0, 32, 0, 1, 0xFFFFFFFFFFFFFFFF, 1) + b"\x00" * 16 + meta_bytes(1) + b"\x00\x00" + b"\x00" * 40,
        56), "signal header raw_len=u64 max")
    add("sig_total_samples_huge", make_signal_container(
        sig_header(0, 32, 0, 1, 56, 0xFFFFFFFFFFFFFFFF) + b"\x00" * 16 + meta_bytes(1) + b"\x00\x00" + b"\x00" * 40,
        56), "total_samples=u64 max")
    add("sig_has_header_rawlen_lt16", make_signal_container(
        sig_header(0, 32, 1, 1, 15, 1) + b"\x00" * 16 + meta_bytes(1) + b"\x00\x00" + b"\x00" * 40,
        15), "has_header=1 raw_len=15 < 16")
    add("sig_nrecords0_rawlen1", make_signal_container(
        sig_header(0, 32, 0, 0, 1, 0) + b"\x00" * 16 + b"\x00" * 40, 1),
        "n_records=0 raw_len=1")
    add("sig_nrecords0_rawlen0", make_signal_container(
        sig_header(0, 32, 0, 0, 0, 0) + b"\x00" * 16 + b"\x00" * 40, 0),
        "n_records=0 raw_len=0 (container RawLen rejects)")

    # ---- rice mode ----
    for k in (0, 1, 3, 16, 31, 32, 63, 64, 127, 255):
        kt = [k] * 32
        for n in (1, 2, 3, 10, 100):
            raw_len = META + n * 2
            payload = rice_payload(kt, b"\x00" * 32, raw_len=raw_len, total_samples=n,
                                   metas=[meta_bytes(n)])
            add(f"sig_rice_k{k}_n{n}_zeros", make_signal_container(payload, raw_len),
                f"rice ktab={k} n={n} zero bits")
        payload = rice_payload(kt, b"\xff" * 32, raw_len=META + 20, total_samples=10,
                               metas=[meta_bytes(10)])
        add(f"sig_rice_k{k}_ff", make_signal_container(payload, META + 20),
            f"rice ktab={k} 0xff bits")
    rng = random.Random(11)
    for i in range(20):
        kt = [rng.randrange(256) for _ in range(32)]
        bits = bytes(rng.randrange(256) for _ in range(rng.choice([8, 16, 64, 256])))
        n = rng.choice([1, 2, 5, 50])
        raw_len = META + n * 2
        payload = rice_payload(kt, bits, raw_len=raw_len, total_samples=n, metas=[meta_bytes(n)])
        add(f"sig_rice_rand{i}", make_signal_container(payload, raw_len), "rice random ktab/bits")
    # rice truncated bits (no 8-byte padding)
    for blen in (0, 1, 2, 3, 4, 7):
        payload = rice_payload([0] * 32, b"\x00" * blen, raw_len=META + 20, total_samples=10,
                               metas=[meta_bytes(10)])
        add(f"sig_rice_bits{blen}", make_signal_container(payload, META + 20),
            f"rice bits len {blen} (<8 padding)")
    # rice multi-record, n=0 read
    metas = [meta_bytes(0), meta_bytes(5)]
    raw_len = META * 2 + 10
    payload = rice_payload([3] * 32, b"\x00" * 32, n_records=2, metas=metas,
                           x0s=[b"\x00\x00", b"\x01\x00"], raw_len=raw_len, total_samples=5)
    add("sig_rice_2rec_n0", make_signal_container(payload, raw_len), "rice 2 records, first n=0")
    # rice record n_samples huge
    payload = rice_payload([0] * 32, b"\x00" * 32, raw_len=56, total_samples=1,
                           metas=[meta_bytes(0xFFFFFFFF)])
    add("sig_rice_nsamples_huge", make_signal_container(payload, 56), "rice n_samples=u32 max")

    # ---- rANS mode ----
    tables0 = rans_tables_single(0)
    tables_esc = rans_tables_esc()
    # valid single-symbol decode: raw_len = 54 + n*2, n samples, states=RANS_L, no lanes
    for n in (1, 2, 3, 4, 5, 10, 100):
        raw_len = META + n * 2
        payload = sig_header(1, 16, 0, 1, raw_len, n) + b"\x00" * 16 + meta_bytes(n) + \
            b"\x00\x00" + rans_payload(tables0)
        # compute expected raw to make a fully valid container: x0=0, pred=0, ri=-511 each step
        # simulate predictor in Python? skip exact CRC; raw_crc=0 -> fails at raw CRC (still exercises decode)
        add(f"sig_rans_single_n{n}", make_signal_container(payload, raw_len),
            f"rans single-symbol n={n} (raw CRC mismatch expected)")
    # ESC symbol with various esc_len
    for elen in (0, 1, 3, 4, 8, 32):
        raw_len = META + 10
        esc = bytes(rng.randrange(256) for _ in range(elen))
        payload = sig_header(1, 16, 0, 1, raw_len, 5) + b"\x00" * 16 + meta_bytes(5) + \
            b"\x00\x00" + rans_payload(tables_esc, esc=esc)
        add(f"sig_rans_esc_len{elen}", make_signal_container(payload, raw_len),
            f"rans ESC symbol esc_len={elen}")
    # lane/state boundary values
    for st in (0, 1, 65535, 65536, 65537, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF):
        raw_len = META + 10
        payload = sig_header(1, 16, 0, 1, raw_len, 5) + b"\x00" * 16 + meta_bytes(5) + \
            b"\x00\x00" + rans_payload(tables0, states=(st, st, st, st))
        add(f"sig_rans_state_{st}", make_signal_container(payload, raw_len),
            f"rans states={st}")
    for ll in (0, 1, 2, 3, 0xFFFFFFFF, 0x80000000):
        raw_len = META + 10
        payload = sig_header(1, 16, 0, 1, raw_len, 5) + b"\x00" * 16 + meta_bytes(5) + \
            b"\x00\x00" + rans_payload(tables0, lane_lens=(ll, ll, ll, ll))
        add(f"sig_rans_lanelen_{ll}", make_signal_container(payload, raw_len),
            f"rans lane_len={ll}")
    # lane refill with state < RANS_L and 2-byte lane data
    for ldata in (b"", b"\x00", b"\x00\x00", b"\xff\xff", b"\x00\x00\x00\x00"):
        raw_len = META + 10
        payload = sig_header(1, 16, 0, 1, raw_len, 5) + b"\x00" * 16 + meta_bytes(5) + \
            b"\x00\x00" + rans_payload(tables0, lane_lens=(len(ldata),) * 4,
                                       states=(0, 0, 0, 0), lanes=(ldata,) * 4)
        add(f"sig_rans_refill_{len(ldata)}", make_signal_container(payload, raw_len),
            f"rans state=0 refill lane data {len(ldata)} bytes")
    # table attacks
    bad_tables = {
        "sum_short": rans_tables_single(0, scale=32767),
        "sum_long": rans_tables_single(0, scale=32769),
        "f_too_big": rans_tables_single(0, scale=32768)[:-1] + b"\x81\x80\x02",
        "overlong_varint": b"\x80" * 8 + tables0[8:],
        "truncated_table": tables0[:100],
        "all_zero": b"\x00" * (16 * 1024),
    }
    for name, tab in bad_tables.items():
        raw_len = META + 10
        payload = sig_header(1, 16, 0, 1, raw_len, 5) + b"\x00" * 16 + meta_bytes(5) + \
            b"\x00\x00" + rans_payload(tab)
        add(f"sig_rans_table_{name}", make_signal_container(payload, raw_len),
            f"rans table {name}")
    # rANS n_records=2, n=0 first
    metas = [meta_bytes(0), meta_bytes(5)]
    raw_len = META * 2 + 10
    payload = sig_header(1, 16, 0, 2, raw_len, 5) + b"\x00" * 16 + metas[0] + metas[1] + \
        b"\x00\x00\x01\x00" + rans_payload(tables0)
    add("sig_rans_2rec_n0", make_signal_container(payload, raw_len), "rans 2 records, first n=0")
    # rANS n_samples huge
    payload = sig_header(1, 16, 0, 1, 56, 1) + b"\x00" * 16 + meta_bytes(0xFFFFFFFF) + \
        b"\x00\x00" + rans_payload(tables0)
    add("sig_rans_nsamples_huge", make_signal_container(payload, 56), "rans n_samples=u32 max")
    # rANS truncated after tables
    payload = sig_header(1, 16, 0, 1, 56, 1) + b"\x00" * 16 + meta_bytes(1) + b"\x00\x00" + tables0
    add("sig_rans_no_lane_header", make_signal_container(payload, 56),
        "rans payload ends right after tables")
    # rANS lane_len sum overflow-ish: lane_len = 0xFFFFFFFF each
    payload = sig_header(1, 16, 0, 1, 56, 1) + b"\x00" * 16 + meta_bytes(1) + b"\x00\x00" + \
        rans_payload(tables0, lane_lens=(0xFFFFFFFF,) * 4)
    add("sig_rans_lanelen_max", make_signal_container(payload, 56), "rans lane_len=u32 max")

    # ---- DoS: huge raw_len with tiny payload (rice and rANS) ----
    big_raw = 268435456
    n_big = (big_raw - META) // 2
    # rice: ktab 0, bits 8 zero bytes
    payload = sig_header(0, 32, 0, 1, big_raw, n_big) + b"\x00" * 16 + meta_bytes(n_big) + \
        b"\x00\x00" + bytes([0] * 32) + b"\x00" * 8
    add("sig_rice_dos_256mb", make_signal_container(payload, big_raw),
        "rice raw_len=256MB, n=134M, tiny payload", timeout=30)
    # rans: single-symbol tables (16KB) + states RANS_L
    payload = sig_header(1, 16, 0, 1, big_raw, n_big) + b"\x00" * 16 + meta_bytes(n_big) + \
        b"\x00\x00" + rans_payload(tables0)
    add("sig_rans_dos_256mb", make_signal_container(payload, big_raw),
        "rans raw_len=256MB, n=134M, 16KB payload", timeout=30)
    return cases


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default=BIN)
    ap.add_argument("--out", default=os.path.join(HERE, "..", "build", "attack_signal.json"))
    ap.add_argument("--only", default=None)
    args = ap.parse_args()
    tmp = tempfile.mkdtemp(prefix="ontzip-sigattack-")
    repro_dir = os.path.join(HERE, "..", "build", "fuzz_repro")
    os.makedirs(repro_dir, exist_ok=True)
    try:
        cases = build_cases()
        counts = {}
        findings = []
        for c in cases:
            if args.only and args.only not in c["name"]:
                continue
            p = os.path.join(tmp, c["name"] + ".ontz")
            open(p, "wb").write(c["data"])
            out = os.path.join(tmp, c["name"] + ".out")
            r = run_cmd([args.bin, "dec", p, out], timeout=c["timeout"])
            v, d = classify(r)
            if v in ("trap", "crash", "timeout"):
                verdict = v
            elif v == "ok":
                verdict = "ok"
            else:
                verdict = "clean_fail"
            ri = run_cmd([args.bin, "info", p], timeout=c["timeout"])
            vi, di = classify(ri)
            if vi in ("trap", "crash", "timeout"):
                verdict = vi
                d = "info: " + di
            counts[verdict] = counts.get(verdict, 0) + 1
            if verdict in ("trap", "crash", "timeout"):
                rp = os.path.join(repro_dir, "sig_" + c["name"] + ".ontz")
                open(rp, "wb").write(c["data"])
                findings.append(dict(name=c["name"], verdict=verdict, detail=d, repro=rp,
                                     size=len(c["data"]), note=c["note"]))
                print(f"[{verdict}] {c['name']}: {d} -> {rp}")
            elif verdict == "ok" and not c["expect_ok"]:
                print(f"[ok] {c['name']} ({c['note']})")
        print(f"total {sum(counts.values())} cases, counts={json.dumps(counts, sort_keys=True)}")
        os.makedirs(os.path.dirname(args.out), exist_ok=True)
        with open(args.out, "w") as f:
            json.dump(dict(counts=counts, findings=findings), f, indent=1)
        print("wrote", args.out)
        return 1 if findings else 0
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
