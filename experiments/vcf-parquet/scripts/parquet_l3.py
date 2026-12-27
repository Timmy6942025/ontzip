#!/usr/bin/env python3
"""Measure explicit Parquet zstd level 3 (pyarrow default is level 1) on the same
FASTQ (gm24631_271) and BAM (demo_tumor.bam) tables used in parquet_vcf.py."""
import gzip
import hashlib
import json
import os
import resource
import subprocess
import time
from pathlib import Path

import pyarrow as pa
import pyarrow.parquet as pq

ROOT = Path("~/ontzip")
OUT = Path("/tmp/e2test_l3")
OUT.mkdir(parents=True, exist_ok=True)
SAMTOOLS = os.path.expanduser("~/.homebrew/bin/samtools")


def rss_mib():
    return resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / (1024 * 1024)


def main():
    res = {}
    # FASTQ
    names, seqs, quals = [], [], []
    raw = bases = 0
    with gzip.open(ROOT / "corpora" / "gm24631_271.fastq.gz", "rb") as f:
        while True:
            h = f.readline()
            if not h:
                break
            s = f.readline(); p = f.readline(); q = f.readline()
            raw += len(h) + len(s) + len(p) + len(q)
            names.append(h[:-1].decode()); seqs.append(s[:-1].decode()); quals.append(q[:-1].decode())
            bases += len(s) - 1
    t = pa.table({"name": pa.array(names, pa.string()), "seq": pa.array(seqs, pa.string()), "qual": pa.array(quals, pa.string())})
    for lvl in (1, 3):
        path = OUT / f"gm24631_271.l{lvl}.parquet"
        t0 = time.perf_counter()
        pq.write_table(t, path, compression="zstd", compression_level=lvl)
        dt = time.perf_counter() - t0
        b = os.path.getsize(path)
        res[f"fastq_l{lvl}"] = {"bytes": b, "bits_per_base": b * 8 / bases, "write_s": round(dt, 3)}
        print("fastq", lvl, b, f"{b*8/bases:.4f}", f"{dt:.2f}s", flush=True)
    del names, seqs, quals, t

    # BAM
    cols = {k: [] for k in ["qname", "flag", "rname", "pos", "mapq", "cigar", "rnext", "pnext", "tlen", "seq", "qual", "aux"]}
    bases = 0
    p = subprocess.Popen([SAMTOOLS, "view", str(ROOT / "corpora" / "wave2" / "demo_tumor.bam")], stdout=subprocess.PIPE)
    for line in p.stdout:
        f = line.rstrip(b"\n").split(b"\t")
        cols["qname"].append(f[0].decode()); cols["flag"].append(int(f[1])); cols["rname"].append(f[2].decode())
        cols["pos"].append(int(f[3])); cols["mapq"].append(int(f[4])); cols["cigar"].append(f[5].decode())
        cols["rnext"].append(f[6].decode()); cols["pnext"].append(int(f[7])); cols["tlen"].append(int(f[8]))
        cols["seq"].append(f[9].decode()); cols["qual"].append(f[10].decode())
        cols["aux"].append("\t".join(x.decode() for x in f[11:]))
        bases += len(f[9])
    p.wait()
    t = pa.table({
        "qname": pa.array(cols["qname"], pa.string()), "flag": pa.array(cols["flag"], pa.int32()),
        "rname": pa.array(cols["rname"], pa.string()), "pos": pa.array(cols["pos"], pa.int32()),
        "mapq": pa.array(cols["mapq"], pa.int32()), "cigar": pa.array(cols["cigar"], pa.string()),
        "rnext": pa.array(cols["rnext"], pa.string()), "pnext": pa.array(cols["pnext"], pa.int32()),
        "tlen": pa.array(cols["tlen"], pa.int32()), "seq": pa.array(cols["seq"], pa.string()),
        "qual": pa.array(cols["qual"], pa.string()), "aux": pa.array(cols["aux"], pa.string()),
    })
    for lvl in (1, 3):
        path = OUT / f"demo_tumor.l{lvl}.parquet"
        t0 = time.perf_counter()
        pq.write_table(t, path, compression="zstd", compression_level=lvl)
        dt = time.perf_counter() - t0
        b = os.path.getsize(path)
        res[f"bam_l{lvl}"] = {"bytes": b, "bits_per_base": b * 8 / bases, "write_s": round(dt, 3)}
        print("bam", lvl, b, f"{b*8/bases:.4f}", f"{dt:.2f}s", flush=True)
    res["peak_rss_mib"] = round(rss_mib(), 1)
    (OUT / "l3.json").write_text(json.dumps(res, indent=2))
    print(json.dumps(res, indent=2))


if __name__ == "__main__":
    main()
