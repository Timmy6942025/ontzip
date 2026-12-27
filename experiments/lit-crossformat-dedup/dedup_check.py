#!/usr/bin/env python3
"""Cross-file dedup measurement: chr20.fna vs demo.fasta (content-defined chunking)."""
import hashlib

ROOT = "<repo>"

def read_fasta(path):
    seqs = {}; name = None; buf = []
    with open(path, "rb") as f:
        for line in f:
            if line.startswith(b">"):
                if name: seqs[name] = b"".join(buf)
                name = line[1:].strip().split()[0].decode(); buf = []
            else:
                buf.append(line.strip().upper())
        if name: seqs[name] = b"".join(buf)
    return seqs

def chunks(data, avg=8192):
    mask = (1 << 13) - 1; h = 0; out = []; start = 0
    for i, b in enumerate(data):
        h = ((h << 1) + b * 0x9E3779B1) & 0xFFFFFFFF
        if (h & mask) == 0 and i - start >= 2048:
            out.append(data[start:i+1]); start = i + 1
    if start < len(data): out.append(data[start:])
    return out

def main():
    c = read_fasta(f"{ROOT}/corpora/wave2/chr20.fna")
    d = read_fasta(f"{ROOT}/corpora/wave2/demo.fasta")
    for k, v in c.items():
        for k2, v2 in d.items():
            if v == v2: print(f"EXACT MATCH {k} == {k2} ({len(v)} bases)")
    allc = {}
    for name, seqs in [("chr20", c), ("demo", d)]:
        for k, v in seqs.items():
            for ch in chunks(v):
                h = hashlib.blake2b(ch, digest_size=16).digest()
                e = allc.setdefault(h, [0, len(ch), set()])
                e[0] += 1; e[2].add(name)
    tot = sum(v[1] for v in allc.values()); uniq = sum(v[1] for v in allc.values() if v[0] == 1)
    shared = sum(v[1] * (v[0] - 1) for v in allc.values())
    shared_demo = sum(v[1] * (v[0] - 1) for v in allc.values() if "demo" in v[2] and "chr20" in v[2])
    print(f"chunks {len(allc)} total_bytes {tot} unique_bytes {uniq} dedup_saved {shared} shared_demo_chr20 {shared_demo}")

if __name__ == "__main__":
    main()
