#!/usr/bin/env python3
"""Cross-check spine's CRC32C and XXH64 against the Python reference across many lengths.

Encodes deterministic payloads with STORE (so raw == comp and the block header carries
raw_crc32c, comp_crc32c and raw_xxh64), then parses the container with ref.parse_container,
which recomputes CRC32C and XXH64 independently and rejects any mismatch.
"""
import os
import random
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, HERE)
import ref

BIN = os.path.join(ROOT, "build", "ontzip")


def main():
    rng = random.Random(2026)
    lengths = list(range(0, 130)) + [255, 256, 257, 511, 512, 513, 1000, 1023, 1024, 1025,
                                     4095, 4096, 4097, 65535, 65536, 65537, 100000, 1_000_000]
    tmp = tempfile.mkdtemp(prefix="ontzip-cksum-")
    fails = 0
    for n in lengths:
        data = bytes(rng.randrange(256) for _ in range(n))
        rawp = os.path.join(tmp, "raw.bin")
        outp = os.path.join(tmp, "out.ontz")
        open(rawp, "wb").write(data)
        p = subprocess.run([BIN, "enc", "--codec", "store", rawp, outp],
                           capture_output=True, timeout=30)
        if p.returncode != 0:
            print(f"FAIL len={n}: enc rc={p.returncode} {p.stderr.decode()[:120]}")
            fails += 1
            continue
        try:
            parsed = ref.parse_container(open(outp, "rb").read())
            if n == 0:
                if len(parsed["blocks"]) != 0:
                    raise ValueError("empty input produced blocks")
            else:
                b = parsed["blocks"][0]
                if b["raw_len"] != n or b["comp_len"] != n:
                    raise ValueError(f"lengths {b['raw_len']}/{b['comp_len']} != {n}")
                if b["raw_crc32c"] != ref.crc32c(data):
                    raise ValueError("raw crc mismatch")
                if b["raw_xxh64"] != ref.xxh64(data):
                    raise ValueError("raw xxh64 mismatch")
        except Exception as e:
            print(f"FAIL len={n}: {e}")
            fails += 1
    print(f"checked {len(lengths)} lengths, fails {fails}")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
