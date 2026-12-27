#!/usr/bin/env python3
"""Fuzz the native .pod5 codec: file-level mutations + container payload mutations.

Usage:
  fuzz_pod5.py [--bin PATH] [--pod5 FILE] [--random N] [--timeout SEC]
               [--out results.json] [--seed N] [--quick] [--limit N]

File-level: mutates a valid tiny .pod5 (truncations, byte/bit flips, appends, random
multi-byte edits) and runs `enc --codec pod5` (+ `dec` if enc succeeds). Any trap,
crash, timeout, or silent corruption is recorded with a repro file.

Container-level: encodes the valid .pod5, keeps block 0 valid, mutates block 1+
payloads (P5SG/P5FB/P5MD) wrapped in valid container framing (block header CRC and
comp_crc32c valid, raw CRCs zero) and runs `dec` + `info`.
"""
import argparse
import json
import os
import random
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, HERE)
import ref
from run_redteam import run_cmd, classify

SERIOUS = ("trap", "crash", "timeout", "silent_corruption")


def default_pod5(tmp):
    cand = os.path.join(HERE, "..", "build", "cases", "pod5", "pod5_one_read_8.pod5")
    if os.path.exists(cand):
        return open(cand, "rb").read()
    venv = os.path.expanduser("~/.local/ontzip-venv/bin/python")
    helper = os.path.join(HERE, "gen_pod5_cases.py")
    outdir = os.path.join(tmp, "gen")
    p = subprocess.run([venv if os.path.exists(venv) else sys.executable, helper, outdir],
                       capture_output=True, text=True)
    if p.returncode != 0:
        raise SystemExit(f"pod5 case generation failed: {p.stderr[:300]}")
    return open(os.path.join(outdir, "pod5", "pod5_one_read_8.pod5"), "rb").read()


def file_mutations(data, rng, random_n, quick):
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
    ap.add_argument("--pod5", default=None)
    ap.add_argument("--random", type=int, default=200)
    ap.add_argument("--timeout", type=float, default=10.0)
    ap.add_argument("--out", default=os.path.join(HERE, "..", "build", "fuzz_pod5.json"))
    ap.add_argument("--seed", type=int, default=20261226)
    ap.add_argument("--quick", action="store_true")
    ap.add_argument("--limit", type=int, default=0)
    args = ap.parse_args()
    tmp = tempfile.mkdtemp(prefix="ontzip-fuzz-pod5-")
    repro_dir = os.path.join(HERE, "..", "build", "fuzz_repro")
    os.makedirs(repro_dir, exist_ok=True)
    try:
        data = open(args.pod5, "rb").read() if args.pod5 else default_pod5(tmp)
        print(f"base pod5: {len(data)} bytes")
        rng = random.Random(args.seed)
        counts = {}
        findings = []
        total = 0

        def note(verdict, label, detail, repro_bytes=None, suffix=".pod5"):
            counts[verdict] = counts.get(verdict, 0) + 1
            if verdict in SERIOUS:
                rid = f"{len(findings):04d}"
                rpath = os.path.join(repro_dir, f"pod5_{rid}_{label.replace('/', '_').replace(':', '_').replace('@', '_')}{suffix}")
                if repro_bytes is not None:
                    open(rpath, "wb").write(repro_bytes)
                findings.append(dict(id=rid, label=label, verdict=verdict, detail=detail,
                                     repro=rpath))
                print(f"[{verdict}] {label}: {detail[:160]} -> {rpath}")

        # ---- file-level mutations ----
        mut_path = os.path.join(tmp, "mut.pod5")
        enc_path = os.path.join(tmp, "mut.ontz")
        dec_path = os.path.join(tmp, "mut.dec")
        for label, mut in file_mutations(data, rng, args.random, args.quick):
            if args.limit and total >= args.limit:
                break
            total += 1
            open(mut_path, "wb").write(mut)
            for p in (enc_path, dec_path):
                if os.path.exists(p):
                    os.unlink(p)
            r = run_cmd([args.bin, "enc", "--codec", "pod5", mut_path, enc_path],
                        timeout=args.timeout)
            v, d = classify(r)
            if v in ("trap", "crash", "timeout"):
                note(v, label, "enc: " + d, mut)
                continue
            if v == "clean_fail":
                note("clean_fail", label, d)
                continue
            if not os.path.exists(enc_path):
                note("silent_corruption", label, "enc exit 0 but no output file", mut)
                continue
            r2 = run_cmd([args.bin, "dec", enc_path, dec_path], timeout=args.timeout)
            v2, d2 = classify(r2)
            if v2 in ("trap", "crash", "timeout"):
                note(v2, label, "dec: " + d2, mut)
                continue
            if v2 != "ok":
                note("accepted_invalid", label, "enc ok, dec clean fail: " + d2)
                continue
            out = open(dec_path, "rb").read() if os.path.exists(dec_path) else None
            if out == mut:
                note("accepted_same", label, "round-tripped")
            else:
                note("silent_corruption", label,
                     f"decoded {len(out) if out is not None else 'missing'} != mutated {len(mut)}",
                     mut)
            ri = run_cmd([args.bin, "info", enc_path], timeout=args.timeout)
            vi, di = classify(ri)
            if vi in ("trap", "crash", "timeout"):
                note(vi, label, "info: " + di, mut)
            if total % 500 == 0:
                print(f"  ... {total} file mutations, counts={counts}")

        # ---- container payload mutations ----
        base_pod5 = os.path.join(tmp, "base.pod5")
        base_ontz = os.path.join(tmp, "base.ontz")
        open(base_pod5, "wb").write(data)
        r = run_cmd([args.bin, "enc", "--codec", "pod5", base_pod5, base_ontz], timeout=30)
        v, d = classify(r)
        if v != "ok":
            raise SystemExit(f"base pod5 encode failed: {v} {d}")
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
            json.dump(dict(base_size=len(data), file_mutations=total,
                           payload_mutations=ctotal, counts=counts, findings=findings),
                      f, indent=1)
        print("wrote", args.out)
        return 1 if findings else 0
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
