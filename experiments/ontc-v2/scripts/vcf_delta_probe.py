#!/usr/bin/env python3
"""Streaming cross-member overlap probe for the two HG002 SV VCFs.
Reads gzip/BGZF streams without writing decompressed data to disk."""
import gzip
import hashlib
import sys


def scan(path):
    n_hdr = 0
    n_rec = 0
    raw_bytes = 0
    keys = {}
    pos_keys = set()
    line_hashes = {}
    with gzip.open(path, "rb") as f:
        for line in f:
            raw_bytes += len(line)
            if line.startswith(b"#"):
                n_hdr += 1
                continue
            n_rec += 1
            fields = line.rstrip(b"\n").split(b"\t")
            if len(fields) >= 5:
                key = (fields[0], fields[1], fields[3], fields[4])
                keys[key] = keys.get(key, 0) + 1
                pos_keys.add((fields[0], fields[1]))
            h = hashlib.blake2b(line, digest_size=16).digest()
            line_hashes[h] = len(line)
    return {
        "path": path, "n_hdr": n_hdr, "n_rec": n_rec, "raw_bytes": raw_bytes,
        "n_keys": len(keys), "keys": keys, "pos_keys": pos_keys, "line_hashes": line_hashes,
    }


def main():
    if len(sys.argv) < 3:
        raise SystemExit("usage: vcf_delta_probe.py <sup.vcf.gz> <tier1.vcf.gz>")
    a = scan(sys.argv[1])
    b = scan(sys.argv[2])
    common_keys = set(a["keys"]) & set(b["keys"])
    common_pos = a["pos_keys"] & b["pos_keys"]
    common_lines = set(a["line_hashes"]) & set(b["line_hashes"])
    common_line_bytes = sum(b["line_hashes"][h] for h in common_lines)
    common_key_bytes_b = sum(b["line_hashes"].get(h, 0) for h in [])
    print(f"A {a['path']}: hdr={a['n_hdr']} rec={a['n_rec']} raw={a['raw_bytes']} unique_var_keys={a['n_keys']}")
    print(f"B {b['path']}: hdr={b['n_hdr']} rec={b['n_rec']} raw={b['raw_bytes']} unique_var_keys={b['n_keys']}")
    print(f"shared (CHROM,POS,REF,ALT) keys: {len(common_keys)} (A {100.0*len(common_keys)/max(1,a['n_keys']):.2f}%, B {100.0*len(common_keys)/max(1,b['n_keys']):.2f}%)")
    print(f"shared (CHROM,POS) positions: {len(common_pos)} (B {100.0*len(common_pos)/max(1,len(b['pos_keys'])):.2f}%)")
    print(f"identical lines: {len(common_lines)} ({common_line_bytes} B of B raw {100.0*common_line_bytes/max(1,b['raw_bytes']):.3f}%)")


if __name__ == "__main__":
    main()
