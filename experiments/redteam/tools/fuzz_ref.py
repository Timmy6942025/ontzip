#!/usr/bin/env python3
"""Fuzz the reference-guided FASTQ mode (`--ref`): FASTQ mutations, reference
mutations, decode-side reference mismatches, and FQZR container payload mutations.

Usage:
  fuzz_ref.py [--bin PATH] [--fastq FILE] [--ref FILE] [--random N] [--timeout SEC]
              [--out results.json] [--seed N] [--quick] [--limit N]

File-level: mutates the FASTQ payload and the reference FASTA independently and runs
`enc --codec fastq --ref <ref>` (+ `dec --ref <ref>` if enc succeeds). Any trap, crash,
timeout, or silent corruption is recorded with a repro file.

Decode-side: encodes a valid pair, then decodes with mutated/wrong/missing references;
dec must fail cleanly or round-trip byte-exactly.

Container-level: mutates FQZR payloads wrapped in valid container framing (block header
CRC + comp_crc32c valid, raw CRCs zero) and runs `dec --ref` + `info`.
"""
import argparse
import json
import os
import random
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, HERE)
import ref
from run_redteam import run_cmd, classify

SERIOUS = ("trap", "crash", "timeout", "silent_corruption")


def default_pair():
    rng = random.Random(7)
    table = bytes(b"ACGT"[b & 3] for b in range(256))
    ref_seq = rng.randbytes(4096).translate(table)
    ref_fa = b">chr20\n" + b"\n".join(ref_seq[i:i + 60] for i in range(0, len(ref_seq), 60)) + b"\n"
    reads = []
    for i in range(20):
        start = 100 + i * 150
        s = ref_seq[start:start + 150]
        reads.append(f"@r{i}\n{s.decode()}\n+\n{'I' * 150}\n".encode())
    return b"".join(reads), ref_fa


def byte_mutations(data, rng, random_n, quick, tag):
    n = len(data)
    if not quick and n <= 4096:
        truncs = list(range(n))
    else:
        truncs = sorted(set(list(range(min(n, 128))) + list(range(max(0, n - 128), n)) +
                            [rng.randrange(n) for _ in range(128)]))
    for L in truncs:
        yield f"{tag}:trunc@{L}", data[:L]
    if not quick and n <= 4096:
        offs = list(range(n))
    else:
        offs = sorted(set(list(range(min(n, 128))) + list(range(max(0, n - 128), n)) +
                          rng.sample(range(n), min(n, 256))))
    for off in offs:
        m = bytearray(data)
        m[off] ^= 0xFF
        yield f"{tag}:xor_ff@{off}", bytes(m)
    for off in offs[:48]:
        for bit in (0, 7):
            m = bytearray(data)
            m[off] ^= (1 << bit)
            yield f"{tag}:bit{bit}@{off}", bytes(m)
    for extra in (b"\x00", b"\xff", b"garbage!", b"\x00" * 16):
        yield f"{tag}:append_{len(extra)}", data + extra
    for i in range(random_n):
        m = bytearray(data)
        k = rng.randint(1, min(8, max(1, n)))
        desc = []
        for _ in range(k):
            off = rng.randrange(n)
            val = rng.randrange(256)
            m[off] = val
            desc.append(f"{off}:{val}")
        yield f"{tag}:rand_" + ",".join(desc[:4]), bytes(m)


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
    ap.add_argument("--fastq", default=None)
    ap.add_argument("--ref", default=None)
    ap.add_argument("--random", type=int, default=100)
    ap.add_argument("--timeout", type=float, default=10.0)
    ap.add_argument("--out", default=os.path.join(HERE, "..", "build", "fuzz_ref.json"))
    ap.add_argument("--seed", type=int, default=20261226)
    ap.add_argument("--quick", action="store_true")
    ap.add_argument("--limit", type=int, default=0)
    args = ap.parse_args()
    tmp = tempfile.mkdtemp(prefix="ontzip-fuzz-ref-")
    repro_dir = os.path.join(HERE, "..", "build", "fuzz_repro")
    os.makedirs(repro_dir, exist_ok=True)
    try:
        if args.fastq and args.ref:
            fastq = open(args.fastq, "rb").read()
            ref_fa = open(args.ref, "rb").read()
        else:
            fastq, ref_fa = default_pair()
        print(f"base FASTQ: {len(fastq)} bytes, ref: {len(ref_fa)} bytes")
        rng = random.Random(args.seed)
        counts = {}
        findings = []
        total = 0

        def note(verdict, label, detail, repro_bytes=None, suffix=".fastq"):
            counts[verdict] = counts.get(verdict, 0) + 1
            if verdict in SERIOUS:
                rid = f"{len(findings):04d}"
                rpath = os.path.join(repro_dir, f"ref_{rid}_{label.replace('/', '_').replace(':', '_').replace('@', '_')}{suffix}")
                if repro_bytes is not None:
                    open(rpath, "wb").write(repro_bytes)
                findings.append(dict(id=rid, label=label, verdict=verdict, detail=detail,
                                     repro=rpath))
                print(f"[{verdict}] {label}: {detail[:160]} -> {rpath}")

        ref_path = os.path.join(tmp, "ref.fa")
        open(ref_path, "wb").write(ref_fa)
        fq_path = os.path.join(tmp, "mut.fastq")
        enc_path = os.path.join(tmp, "mut.ontz")
        dec_path = os.path.join(tmp, "mut.dec")

        def try_pair(label, fq_bytes, ref_bytes, repro_bytes):
            nonlocal total
            total += 1
            open(fq_path, "wb").write(fq_bytes)
            open(ref_path, "wb").write(ref_bytes)
            for p in (enc_path, dec_path):
                if os.path.exists(p):
                    os.unlink(p)
            r = run_cmd([args.bin, "enc", "--codec", "fastq", "--ref", ref_path, fq_path, enc_path],
                        timeout=args.timeout)
            v, d = classify(r)
            if v in ("trap", "crash", "timeout"):
                note(v, label, "enc: " + d, repro_bytes)
                return
            if v == "clean_fail":
                note("clean_fail", label, d)
                return
            if not os.path.exists(enc_path):
                note("silent_corruption", label, "enc exit 0 but no output file", repro_bytes)
                return
            r2 = run_cmd([args.bin, "dec", "--ref", ref_path, enc_path, dec_path],
                         timeout=args.timeout)
            v2, d2 = classify(r2)
            if v2 in ("trap", "crash", "timeout"):
                note(v2, label, "dec: " + d2, repro_bytes)
                return
            if v2 != "ok":
                note("accepted_invalid", label, "enc ok, dec clean fail: " + d2)
                return
            out = open(dec_path, "rb").read() if os.path.exists(dec_path) else None
            if out == fq_bytes:
                note("accepted_same", label, "round-tripped")
            else:
                note("silent_corruption", label,
                     f"decoded {len(out) if out is not None else 'missing'} != input {len(fq_bytes)}",
                     repro_bytes)
            ri = run_cmd([args.bin, "info", enc_path], timeout=args.timeout)
            vi, di = classify(ri)
            if vi in ("trap", "crash", "timeout"):
                note(vi, label, "info: " + di, repro_bytes)

        # ---- FASTQ mutations (valid ref) ----
        for label, mut in byte_mutations(fastq, rng, args.random, args.quick, "fq"):
            if args.limit and total >= args.limit:
                break
            try_pair(label, mut, ref_fa, mut)
            if total % 500 == 0:
                print(f"  ... {total} mutations, counts={counts}")

        # ---- reference mutations (valid FASTQ) ----
        for label, mut in byte_mutations(ref_fa, rng, args.random, args.quick, "ref"):
            if args.limit and total >= args.limit:
                break
            try_pair(label, fastq, mut, fastq)

        # ---- decode-side reference mismatches ----
        base_ontz = os.path.join(tmp, "base.ontz")
        base_fq = os.path.join(tmp, "base.fastq")
        base_ref = os.path.join(tmp, "base.fa")
        open(base_fq, "wb").write(fastq)
        open(base_ref, "wb").write(ref_fa)
        r = run_cmd([args.bin, "enc", "--codec", "fastq", "--ref", base_ref, base_fq, base_ontz],
                    timeout=30)
        v, d = classify(r)
        if v != "ok":
            raise SystemExit(f"base ref encode failed: {v} {d}")
        base = open(base_ontz, "rb").read()
        print(f"base container: {len(base)} bytes")
        dec_ref = os.path.join(tmp, "dec_ref.fa")
        dec_out = os.path.join(tmp, "dec.out")
        wrong_refs = [
            ("wrong_ref_acgt", b">chr20\n" + b"ACGT" * 1024 + b"\n"),
            ("wrong_ref_empty", b""),
            ("wrong_ref_header", b">chr20\n"),
            ("wrong_ref_random", b">chr20\n" + bytes((i * 37 + 11) % 256 for i in range(4096))),
        ]
        for i in range(60):
            m = bytearray(ref_fa)
            off = rng.randrange(len(m))
            m[off] ^= 0xFF
            wrong_refs.append((f"wrong_ref_flip@{off}", bytes(m)))
        for label, rbytes in wrong_refs:
            open(dec_ref, "wb").write(rbytes)
            if os.path.exists(dec_out):
                os.unlink(dec_out)
            rr = run_cmd([args.bin, "dec", "--ref", dec_ref, base_ontz, dec_out],
                         timeout=args.timeout)
            vv, dd = classify(rr)
            if vv in ("trap", "crash", "timeout"):
                note(vv, label, "dec: " + dd, rbytes, ".fa")
            elif vv == "ok":
                out = open(dec_out, "rb").read() if os.path.exists(dec_out) else None
                if out == fastq:
                    note("accepted_same", label, "round-tripped (fallback)")
                else:
                    note("silent_corruption", label,
                         f"decoded {len(out) if out is not None else 'missing'} != {len(fastq)}",
                         rbytes, ".fa")
            else:
                note("clean_fail", label, dd)
        # decode without --ref
        if os.path.exists(dec_out):
            os.unlink(dec_out)
        rr = run_cmd([args.bin, "dec", base_ontz, dec_out], timeout=args.timeout)
        vv, dd = classify(rr)
        if vv in ("trap", "crash", "timeout"):
            note(vv, "dec_no_ref", dd, base, ".ontz")
        elif vv == "ok":
            out = open(dec_out, "rb").read() if os.path.exists(dec_out) else None
            if out == fastq:
                note("accepted_same", "dec_no_ref", "round-tripped (fallback)")
            else:
                note("silent_corruption", "dec_no_ref", "decoded without ref mismatch", base, ".ontz")
        else:
            note("clean_fail", "dec_no_ref", dd)

        # ---- container payload mutations ----
        parsed = ref.parse_container(base)
        file_codec = base[5]
        blocks = parsed["blocks"]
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
                rr = run_cmd([args.bin, "dec", "--ref", base_ref, cpath, dpath],
                             timeout=args.timeout)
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

        print(f"total {total} pair + {ctotal} payload mutations, counts={json.dumps(counts, sort_keys=True)}")
        os.makedirs(os.path.dirname(args.out), exist_ok=True)
        with open(args.out, "w") as f:
            json.dump(dict(fastq_size=len(fastq), ref_size=len(ref_fa),
                           pair_mutations=total, payload_mutations=ctotal,
                           counts=counts, findings=findings), f, indent=1)
        print("wrote", args.out)
        return 1 if findings else 0
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
