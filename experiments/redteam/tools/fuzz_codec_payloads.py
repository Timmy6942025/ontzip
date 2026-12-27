#!/usr/bin/env python3
"""Fuzz a block codec's decoder with arbitrary payloads wrapped in valid container framing.

The block header CRC and comp_crc32c are always valid, so the container layer accepts
the frame and hands the payload to the codec decoder. raw_crc32c/raw_xxh64 are zero,
so a successful codec decode still fails the raw checksum (unless it matches by chance);
the point is to exercise decode_into on adversarial bytes and raw_len values.

Usage:
  fuzz_codec_payloads.py --codec delta|signal|fastq [--bin PATH] [--raw FILE]
                         [--block-size N] [--random N] [--out results.json]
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

CODEC_IDS = {"store": 0, "signal": 1, "fastq": 2, "delta": 3,
             "pod5": 1, "bam": 5, "bam2": 7, "fastq-cons": 2, "vcf": 6}
# CLI codec aliases that all map to container codec id 1 (signal) but select a specific signal codec.
SIGNAL_ALIASES = ["signal-fast", "signal-rice", "signal-levels", "signal-speed",
                  "signal-speed-rice", "signal-edge", "signal-scm", "signal-scm2",
                  "signal-kalman", "signal-max"]
for _a in SIGNAL_ALIASES:
    CODEC_IDS[_a] = 1
RAW_LENS = [1, 2, 3, 4, 7, 8, 15, 16, 31, 32, 63, 64, 127, 128, 255, 256, 1023, 1024,
            65535, 65536, 1 << 20, 268435456]


def payload_mutations(payload, rng, random_n):
    n = len(payload)
    # truncations
    truncs = list(range(n + 1)) if n <= 256 else sorted(set(list(range(64)) + [n] +
                       [rng.randrange(n + 1) for _ in range(128)]))
    for L in truncs:
        yield f"trunc@{L}", payload[:L]
    # single-byte flips
    offs = list(range(n)) if n <= 256 else sorted(set(list(range(64)) + list(range(max(0, n - 64), n)) +
                   [rng.randrange(n) for _ in range(128)]))
    for off in offs:
        m = bytearray(payload)
        m[off] ^= 0xFF
        yield f"flip@{off}", bytes(m)
    # structured payloads
    for L in [0, 1, 2, 3, 4, 7, 8, 15, 16, 31, 32, 63, 64, 127, 128, 255, 256, 1024]:
        yield f"zeros_{L}", b"\x00" * L
        yield f"ff_{L}", b"\xff" * L
        yield f"80_{L}", b"\x80" * L
        yield f"rand_{L}", bytes(rng.randrange(256) for _ in range(L))
    # every possible first byte (mode) with a few bodies
    for mode in range(256):
        yield f"mode{mode}_empty", bytes([mode])
        yield f"mode{mode}_body", bytes([mode]) + bytes(rng.randrange(256) for _ in range(16))
    # varint boundary sequences
    for seq in [b"\x80\x00", b"\x80\x80\x00", b"\x80\x80\x80\x00", b"\xff\x7f", b"\xff\xff\x7f",
                b"\xff\xff\xff\x7f", b"\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x00"]:
        yield "varint_" + seq.hex(), b"\x01" + seq
        yield "varint2_" + seq.hex(), b"\x02" + seq
    # random payloads
    for i in range(random_n):
        L = rng.choice([0, 1, 2, 3, 4, 8, 16, 32, 64, 128, 256, 512])
        yield f"rnd{i}_{L}", bytes(rng.randrange(256) for _ in range(L))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default=os.path.join(ROOT, "build", "ontzip"))
    ap.add_argument("--codec", default="delta", choices=list(CODEC_IDS))
    ap.add_argument("--raw", default=None)
    ap.add_argument("--block-size", type=int, default=None)
    ap.add_argument("--random", type=int, default=200)
    ap.add_argument("--timeout", type=float, default=10.0)
    ap.add_argument("--out", default=os.path.join(HERE, "..", "build", "codec_fuzz_results.json"))
    ap.add_argument("--seed", type=int, default=424242)
    args = ap.parse_args()
    cid = CODEC_IDS[args.codec]
    tmp = tempfile.mkdtemp(prefix="ontzip-codecfuzz-")
    repro_dir = os.path.join(HERE, "..", "build", "fuzz_repro")
    os.makedirs(repro_dir, exist_ok=True)
    try:
        if args.raw is None:
            raw_path = os.path.join(tmp, "raw.bin")
            rng0 = random.Random(7)
            # realistic-ish signal-ish and text-ish payloads
            if args.codec == "delta":
                payload = bytes((i * 3 + (i // 17) * 5) % 256 for i in range(4096))
            else:
                payload = bytes(rng0.randrange(256) for _ in range(4096))
            open(raw_path, "wb").write(payload)
        else:
            raw_path = args.raw
        base_path = os.path.join(tmp, "base.ontz")
        cmd = [args.bin, "enc", "--codec", args.codec]
        if args.block_size:
            cmd += ["--block-size", str(args.block_size)]
        cmd += [raw_path, base_path]
        r = run_cmd(cmd, timeout=30)
        v, d = classify(r)
        if v != "ok":
            raise SystemExit(f"base encode failed: {v} {d}")
        base = open(base_path, "rb").read()
        parsed = ref.parse_container(base)
        blocks = parsed["blocks"]
        print(f"base: {len(base)} bytes, {len(blocks)} blocks, codec={args.codec}")
        rng = random.Random(args.seed)
        counts = {}
        findings = []
        total = 0
        # focus on first block payload (and last block if multi-block)
        payloads = [blocks[0]["comp"]]
        if len(blocks) > 1:
            payloads.append(blocks[-1]["comp"])
        for bi, payload in enumerate(payloads):
            orig_raw_len = blocks[bi]["raw_len"]
            for label, mut in payload_mutations(payload, rng, args.random):
                # vary raw_len: original plus boundary values
                raw_lens = [orig_raw_len]
                if total % 7 == 0:
                    raw_lens = [orig_raw_len, rng.choice(RAW_LENS)]
                for rl in raw_lens:
                    total += 1
                    hdr = ref.block_header(cid, rl, len(mut), 0, ref.crc32c(mut), 0, seq=0)
                    data = ref.file_header(codec=cid, flags=0) + hdr + mut
                    mpath = os.path.join(tmp, "mut.ontz")
                    dpath = os.path.join(tmp, "mut.dec")
                    open(mpath, "wb").write(data)
                    if os.path.exists(dpath):
                        os.unlink(dpath)
                    rr = run_cmd([args.bin, "dec", mpath, dpath], timeout=args.timeout)
                    vv, dd = classify(rr)
                    if vv in ("trap", "crash", "timeout"):
                        verdict = vv
                    elif vv == "ok":
                        verdict = "accepted"
                    else:
                        verdict = "clean_fail"
                    ri = run_cmd([args.bin, "info", mpath], timeout=args.timeout)
                    vi, di = classify(ri)
                    if vi in ("trap", "crash", "timeout"):
                        verdict = vi
                        dd = "info: " + di
                    counts[verdict] = counts.get(verdict, 0) + 1
                    if verdict in ("trap", "crash", "timeout"):
                        rid = f"{len(findings):04d}"
                        rpath = os.path.join(repro_dir, f"{args.codec}_{rid}_{label.replace('/', '_').replace(':', '_')}_rl{rl}.ontz")
                        open(rpath, "wb").write(data)
                        findings.append(dict(id=rid, label=label, raw_len=rl, verdict=verdict,
                                             detail=dd, repro=rpath, size=len(data)))
                        print(f"[{verdict}] {label} raw_len={rl}: {dd} -> {rpath}")
                    if total % 2000 == 0:
                        print(f"  ... {total} cases, counts={counts}")
        print(f"total {total} cases, counts={json.dumps(counts, sort_keys=True)}")
        os.makedirs(os.path.dirname(args.out), exist_ok=True)
        with open(args.out, "w") as f:
            json.dump(dict(codec=args.codec, base_size=len(base), total=total,
                           counts=counts, findings=findings), f, indent=1)
        print("wrote", args.out)
        return 1 if findings else 0
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
