#!/usr/bin/env python3
"""Wave 2 add-on baselines: Parquet+zstd (pyarrow 22.0.0) and VCF (lossy variant summary).

Modes:
  fastq_parquet  - gm24631_271.fastq.gz (full, 3,886 records) name/seq/qual -> Parquet zstd
  bam_parquet    - demo_tumor.bam (full, 14,990 records) SAM columns -> Parquet zstd
  vcf            - call variants from demo_tumor.bam via samtools mpileup + small caller -> VCF.gz
"""
import gzip
import hashlib
import json
import os
import resource
import subprocess
import sys
import time
from pathlib import Path

import pyarrow as pa
import pyarrow.parquet as pq

ROOT = Path("~/ontzip")
OUT = Path("/tmp/e2test/parquet_vcf")
OUT.mkdir(parents=True, exist_ok=True)
SAMTOOLS = os.path.expanduser("~/.homebrew/bin/samtools")
BGZIP = os.path.expanduser("~/.homebrew/bin/bgzip")
GZIP = "/usr/bin/gzip"


def rss_mib():
    return resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / (1024 * 1024)


def write_variant(table, name, path, **kw):
    t0 = time.perf_counter()
    pq.write_table(table, path, **kw)
    dt = time.perf_counter() - t0
    size = os.path.getsize(path)
    return {"name": name, "bytes": size, "write_s": round(dt, 3), "options": {k: str(v) for k, v in kw.items()}}


def read_verify(path, expected_sha, reconstruct):
    t0 = time.perf_counter()
    t = pq.read_table(path)
    dt = time.perf_counter() - t0
    h = hashlib.sha256()
    for row in reconstruct(t):
        h.update(row)
    return {"read_s": round(dt, 3), "sha256": h.hexdigest(), "match": h.hexdigest() == expected_sha}


def mode_fastq_parquet():
    src = ROOT / "corpora" / "gm24631_271.fastq.gz"
    names, seqs, quals = [], [], []
    raw = 0
    bases = 0
    t0 = time.perf_counter()
    with gzip.open(src, "rb") as f:
        while True:
            h = f.readline()
            if not h:
                break
            s = f.readline()
            p = f.readline()
            q = f.readline()
            raw += len(h) + len(s) + len(p) + len(q)
            names.append(h[:-1].decode())
            seqs.append(s[:-1].decode())
            quals.append(q[:-1].decode())
            bases += len(s) - 1
    parse_s = time.perf_counter() - t0
    print(f"parsed {len(names)} records, {bases} bases, {raw} raw bytes in {parse_s:.2f}s", flush=True)
    table = pa.table({"name": pa.array(names, pa.string()), "seq": pa.array(seqs, pa.string()), "qual": pa.array(quals, pa.string())})
    variants = [
        ("parquet-zstd-default", dict(compression="zstd")),
        ("parquet-zstd-l19", dict(compression="zstd", compression_level=19)),
        ("parquet-zstd-l19-nodict", dict(compression="zstd", compression_level=19, use_dictionary=["name"])),
        ("parquet-zstd-default-nodict", dict(compression="zstd", use_dictionary=["name"])),
    ]
    results = []
    for name, kw in variants:
        path = OUT / f"gm24631_271.{name}.parquet"
        r = write_variant(table, name, path, **kw)
        r["bits_per_base"] = r["bytes"] * 8 / bases
        r["ratio"] = raw / r["bytes"]
        results.append(r)
        print(name, r["bytes"], f"{r['bits_per_base']:.4f} b/base", f"{r['write_s']}s", flush=True)
    # verify the default variant round-trips to the exact FASTQ bytes
    expected = hashlib.sha256()
    with gzip.open(src, "rb") as f:
        while True:
            b = f.read(1 << 20)
            if not b:
                break
            expected.update(b)
    def recon(t):
        n = t.column("name").to_pylist()
        s = t.column("seq").to_pylist()
        q = t.column("qual").to_pylist()
        for i in range(len(n)):
            yield (n[i] + "\n" + s[i] + "\n+\n" + q[i] + "\n").encode()
    ver = read_verify(OUT / "gm24631_271.parquet-zstd-default.parquet", expected.hexdigest(), recon)
    out = {
        "mode": "fastq_parquet", "corpus": "gm24631_271.fastq.gz", "records": len(names),
        "bases": bases, "raw_bytes": raw, "sha256_raw": expected.hexdigest(),
        "variants": results, "verify_default": ver, "peak_rss_mib": round(rss_mib(), 1),
    }
    (OUT / "fastq_parquet.json").write_text(json.dumps(out, indent=2))
    print(json.dumps(out, indent=2))


def mode_bam_parquet():
    src = ROOT / "corpora" / "wave2" / "demo_tumor.bam"
    cols = {k: [] for k in ["qname", "flag", "rname", "pos", "mapq", "cigar", "rnext", "pnext", "tlen", "seq", "qual", "aux"]}
    raw_sam = 0
    bases = 0
    t0 = time.perf_counter()
    p = subprocess.Popen([SAMTOOLS, "view", str(src)], stdout=subprocess.PIPE)
    for line in p.stdout:
        raw_sam += len(line)
        f = line.rstrip(b"\n").split(b"\t")
        cols["qname"].append(f[0].decode())
        cols["flag"].append(int(f[1]))
        cols["rname"].append(f[2].decode())
        cols["pos"].append(int(f[3]))
        cols["mapq"].append(int(f[4]))
        cols["cigar"].append(f[5].decode())
        cols["rnext"].append(f[6].decode())
        cols["pnext"].append(int(f[7]))
        cols["tlen"].append(int(f[8]))
        cols["seq"].append(f[9].decode())
        cols["qual"].append(f[10].decode())
        cols["aux"].append("\t".join(x.decode() for x in f[11:]))
        bases += len(f[9])
    p.wait()
    parse_s = time.perf_counter() - t0
    print(f"parsed {len(cols['qname'])} records, {bases} bases, {raw_sam} SAM bytes in {parse_s:.2f}s", flush=True)
    table = pa.table({
        "qname": pa.array(cols["qname"], pa.string()),
        "flag": pa.array(cols["flag"], pa.int32()),
        "rname": pa.array(cols["rname"], pa.string()),
        "pos": pa.array(cols["pos"], pa.int32()),
        "mapq": pa.array(cols["mapq"], pa.int32()),
        "cigar": pa.array(cols["cigar"], pa.string()),
        "rnext": pa.array(cols["rnext"], pa.string()),
        "pnext": pa.array(cols["pnext"], pa.int32()),
        "tlen": pa.array(cols["tlen"], pa.int32()),
        "seq": pa.array(cols["seq"], pa.string()),
        "qual": pa.array(cols["qual"], pa.string()),
        "aux": pa.array(cols["aux"], pa.string()),
    })
    variants = [
        ("parquet-zstd-default", dict(compression="zstd")),
        ("parquet-zstd-l19", dict(compression="zstd", compression_level=19)),
        ("parquet-zstd-default-nodict", dict(compression="zstd", use_dictionary=["qname", "rname", "cigar", "rnext", "aux"])),
    ]
    results = []
    for name, kw in variants:
        path = OUT / f"demo_tumor.{name}.parquet"
        r = write_variant(table, name, path, **kw)
        r["bits_per_base"] = r["bytes"] * 8 / bases
        r["ratio_vs_bam"] = os.path.getsize(src) / r["bytes"]
        results.append(r)
        print(name, r["bytes"], f"{r['bits_per_base']:.4f} b/base", f"{r['write_s']}s", flush=True)
    # verify default variant reconstructs the exact SAM text
    expected = hashlib.sha256()
    p = subprocess.Popen([SAMTOOLS, "view", str(src)], stdout=subprocess.PIPE)
    for chunk in iter(lambda: p.stdout.read(1 << 20), b""):
        expected.update(chunk)
    p.wait()
    def recon(t):
        c = {k: t.column(k).to_pylist() for k in cols}
        for i in range(len(c["qname"])):
            fields = [c["qname"][i], str(c["flag"][i]), c["rname"][i], str(c["pos"][i]), str(c["mapq"][i]),
                      c["cigar"][i], c["rnext"][i], str(c["pnext"][i]), str(c["tlen"][i]), c["seq"][i], c["qual"][i]]
            if c["aux"][i]:
                fields.append(c["aux"][i])
            yield ("\t".join(fields) + "\n").encode()
    ver = read_verify(OUT / "demo_tumor.parquet-zstd-default.parquet", expected.hexdigest(), recon)
    out = {
        "mode": "bam_parquet", "corpus": "demo_tumor.bam", "records": len(cols["qname"]),
        "bases": bases, "sam_bytes": raw_sam, "bam_bytes": os.path.getsize(src),
        "sha256_sam": expected.hexdigest(), "variants": results, "verify_default": ver,
        "peak_rss_mib": round(rss_mib(), 1),
    }
    (OUT / "bam_parquet.json").write_text(json.dumps(out, indent=2))
    print(json.dumps(out, indent=2))


def parse_pileup_bases(s):
    """Return counts of A/C/G/T (upper) from an mpileup bases string."""
    counts = {"A": 0, "C": 0, "G": 0, "T": 0}
    i = 0
    n = len(s)
    while i < n:
        ch = s[i]
        if ch == "^":
            i += 2
            continue
        if ch == "$":
            i += 1
            continue
        if ch in "+-":
            i += 1
            j = i
            while j < n and s[j].isdigit():
                j += 1
            ln = int(s[i:j]) if j > i else 0
            i = j + ln
            continue
        if ch in "ACGTNacgtn":
            u = ch.upper()
            if u in counts:
                counts[u] += 1
        i += 1
    return counts


def mode_vcf():
    ref = ROOT / "corpora" / "wave2" / "chr20.fna"
    bam = ROOT / "corpora" / "wave2" / "demo_tumor.bam"
    vcf_path = OUT / "demo_tumor.vcf"
    t0 = time.perf_counter()
    p = subprocess.Popen(
        [SAMTOOLS, "mpileup", "-B", "-f", str(ref), "-Q", "13", "-q", "0", str(bam)],
        stdout=subprocess.PIPE, stderr=subprocess.PIPE,
    )
    n_pos = 0
    n_var = 0
    n_snp = 0
    n_indel = 0
    with open(vcf_path, "w") as out:
        out.write("##fileformat=VCFv4.2\n")
        out.write("##source=ontzip-wave2-vcf-baseline (samtools mpileup 1.25 + majority-allele caller)\n")
        out.write("##reference=chr20.fna\n")
        out.write("##contig=<ID=chr20,length=65518244>\n")
        out.write("##INFO=<ID=DP,Number=1,Type=Integer,Description=\"Total Depth\">\n")
        out.write("##INFO=<ID=AF,Number=A,Type=Float,Description=\"Allele Frequency\">\n")
        out.write("##FORMAT=<ID=GT,Number=1,Type=String,Description=\"Genotype\">\n")
        out.write("##FORMAT=<ID=DP,Number=1,Type=Integer,Description=\"Read Depth\">\n")
        out.write("##FORMAT=<ID=AD,Number=R,Type=Integer,Description=\"Allelic depths for the ref and alt alleles\">\n")
        out.write("#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\tdemo_tumor\n")
        for line in p.stdout:
            f = line.rstrip(b"\n").split(b"\t")
            if len(f) < 6:
                continue
            n_pos += 1
            chrom = f[0].decode()
            pos = int(f[1])
            refb = f[2].decode().upper()
            depth = int(f[3])
            bases = f[4].decode()
            counts = parse_pileup_bases(bases)
            refc = counts.get(refb, 0)
            alt = max(counts, key=lambda k: counts[k])
            altc = counts[alt]
            if depth >= 3 and alt != refb and altc >= 2 and altc / max(1, depth) >= 0.5:
                n_var += 1
                n_snp += 1
                af = altc / depth
                out.write(
                    f"{chrom}\t{pos}\t.\t{refb}\t{alt}\t.\tPASS\tDP={depth};AF={af:.3f}\t"
                    f"GT:DP:AD\t1/1:{depth}:{refc},{altc}\n"
                )
    err = p.stderr.read().decode()
    p.wait()
    mpileup_s = time.perf_counter() - t0
    raw_bytes = os.path.getsize(vcf_path)
    gz_path = OUT / "demo_tumor.vcf.gz"
    bgz_path = OUT / "demo_tumor.vcf.bgz"
    t1 = time.perf_counter()
    with open(vcf_path, "rb") as fi, open(gz_path, "wb") as fo:
        subprocess.run([GZIP, "-9", "-c"], stdin=fi, stdout=fo, check=True)
    gzip_s = time.perf_counter() - t1
    t2 = time.perf_counter()
    with open(vcf_path, "rb") as fi, open(bgz_path, "wb") as fo:
        subprocess.run([BGZIP, "-l", "9", "-c"], stdin=fi, stdout=fo, check=True)
    bgzip_s = time.perf_counter() - t2
    gz_bytes = os.path.getsize(gz_path)
    bgz_bytes = os.path.getsize(bgz_path)
    out = {
        "mode": "vcf", "corpus": "demo_tumor.bam", "reference": "chr20.fna",
        "pileup_positions": n_pos, "variants": n_var, "snps": n_snp, "indels": n_indel,
        "raw_vcf_bytes": raw_bytes, "gzip9_bytes": gz_bytes, "bgzf9_bytes": bgz_bytes,
        "bits_per_variant_gzip9": gz_bytes * 8 / max(1, n_var),
        "bits_per_variant_bgzf9": bgz_bytes * 8 / max(1, n_var),
        "mpileup_s": round(mpileup_s, 2), "gzip_s": round(gzip_s, 2), "bgzip_s": round(bgzip_s, 2),
        "stderr_tail": err[-300:], "peak_rss_mib": round(rss_mib(), 1),
    }
    (OUT / "vcf.json").write_text(json.dumps(out, indent=2))
    print(json.dumps(out, indent=2))


if __name__ == "__main__":
    mode = sys.argv[1]
    if mode == "fastq_parquet":
        mode_fastq_parquet()
    elif mode == "bam_parquet":
        mode_bam_parquet()
    elif mode == "vcf":
        mode_vcf()
    else:
        raise SystemExit("unknown mode " + mode)
