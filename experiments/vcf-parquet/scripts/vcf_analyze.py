#!/usr/bin/env python3
"""Stream a bgzip/gzip VCF and report per-column / per-key byte breakdown."""
import collections
import json
import subprocess
import sys


def analyze(path, bgzip="/Users/Timothy/.homebrew/bin/bgzip"):
    p = subprocess.Popen([bgzip, "-dc", path], stdout=subprocess.PIPE)
    col_bytes = collections.Counter()
    info_key_bytes = collections.Counter()
    info_key_count = collections.Counter()
    fmt_bytes = collections.Counter()
    fmt_count = collections.Counter()
    ref_len = collections.Counter()
    alt_len = collections.Counter()
    n = 0
    raw = 0
    hdr = 0
    samples = 0
    chroms = collections.Counter()
    ref_bases = 0
    alt_bases = 0
    for line in p.stdout:
        raw += len(line)
        if line.startswith(b"##"):
            hdr += 1
            continue
        if line.startswith(b"#CHROM"):
            samples = len(line.rstrip(b"\n").split(b"\t")) - 9
            continue
        n += 1
        f = line.rstrip(b"\n").split(b"\t")
        chroms[f[0]] += 1
        for i, name in enumerate(["CHROM", "POS", "ID", "REF", "ALT", "QUAL", "FILTER", "INFO"]):
            col_bytes[name] += len(f[i]) + 1
        col_bytes["FORMAT"] += len(f[8]) + 1
        for s in f[9:]:
            col_bytes["SAMPLE"] += len(s) + 1
        ref_len[min(len(f[3]), 20)] += 1
        alt_len[min(len(f[4]), 20)] += 1
        ref_bases += len(f[3])
        alt_bases += len(f[4])
        for kv in f[7].split(b";"):
            if not kv:
                continue
            k = kv.split(b"=")[0]
            info_key_bytes[k] += len(kv) + 1
            info_key_count[k] += 1
        if len(f) > 8:
            keys = f[8].split(b":")
            for s in f[9:]:
                vals = s.split(b":")
                for i, k in enumerate(keys):
                    v = vals[i] if i < len(vals) else b""
                    fmt_bytes[k] += len(v) + 1
                    fmt_count[k] += 1
    p.wait()
    return {
        "path": path, "records": n, "raw_bytes": raw, "header_lines": hdr,
        "samples": samples, "ref_bases": ref_bases, "alt_bases": alt_bases,
        "col_bytes": dict(col_bytes.most_common()),
        "info_key_bytes_top": [(k.decode(), v) for k, v in info_key_bytes.most_common(20)],
        "info_key_count_top": [(k.decode(), v) for k, v in info_key_count.most_common(20)],
        "fmt_bytes": [(k.decode(), v) for k, v in fmt_bytes.most_common(20)],
        "fmt_count": [(k.decode(), v) for k, v in fmt_count.most_common(20)],
        "ref_len_hist": dict(sorted(ref_len.items())),
        "alt_len_hist": dict(sorted(alt_len.items())),
        "chroms": len(chroms),
    }


if __name__ == "__main__":
    for path in sys.argv[1:]:
        print(json.dumps(analyze(path)))
