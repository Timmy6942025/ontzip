#!/usr/bin/env python3
"""Call SNVs from a BAM using `samtools mpileup` + a simple pileup caller; emit VCFv4.2.

This is a deliberately simple, transparent caller (NOT a production variant caller):
  - SNVs only (indels in the pileup are skipped)
  - call when depth >= --min-dp, alt count >= --min-alt, alt fraction >= --min-af
  - QUAL is a heuristic LOD-scaled score, not a calibrated caller quality
  - single sample, no normal subtraction, no left-alignment/normalization needed for SNVs
The point is to produce a real VCF on the *same* BAM used for the BAM/Parquet comparison,
so the lossy nature of VCF can be measured on identical input data.
"""
import argparse
import math
import subprocess
import sys


def parse_bases(s):
    ref = 0
    alt = {"A": 0, "C": 0, "G": 0, "T": 0, "N": 0}
    dels = 0
    i = 0
    n = len(s)
    while i < n:
        c = s[i]
        if c == "^":
            i += 2
            continue
        if c == "$":
            i += 1
            continue
        if c == "+" or c == "-":
            i += 1
            j = i
            while j < n and s[j].isdigit():
                j += 1
            ln = int(s[i:j]) if j > i else 0
            i = j + ln
            continue
        if c == "." or c == ",":
            ref += 1
        elif c == "*":
            dels += 1
        elif c in "ACGTNacgtn":
            alt[c.upper()] += 1
        i += 1
    return ref, alt, dels


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("bam")
    ap.add_argument("ref")
    ap.add_argument("out")
    ap.add_argument("--sample", default="demo_tumor")
    ap.add_argument("--min-dp", type=int, default=8)
    ap.add_argument("--min-alt", type=int, default=3)
    ap.add_argument("--min-af", type=float, default=0.25)
    ap.add_argument("--min-mapq", type=int, default=20)
    ap.add_argument("--min-baseq", type=int, default=13)
    ap.add_argument("--max-depth", type=int, default=10000)
    args = ap.parse_args()

    cmd = ["samtools", "mpileup", "-f", args.ref, "-q", str(args.min_mapq),
           "-Q", str(args.min_baseq), "-d", str(args.max_depth), args.bam]
    proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    n_sites = 0
    n_calls = 0
    with open(args.out, "w") as out:
        out.write("##fileformat=VCFv4.2\n")
        out.write("##source=make_vcf_from_bam.py (samtools mpileup + simple pileup SNV caller)\n")
        out.write("##contig=<ID=chr20,length=64444167>\n")
        out.write('##INFO=<ID=DP,Number=1,Type=Integer,Description="Raw read depth">\n')
        out.write('##INFO=<ID=AF,Number=A,Type=Float,Description="Alt allele fraction">\n')
        out.write('##INFO=<ID=AD,Number=R,Type=Integer,Description="Ref,alt allele depths">\n')
        out.write('##FILTER=<ID=PASS,Description="All filters passed">\n')
        out.write('##FORMAT=<ID=GT,Number=1,Type=String,Description="Genotype">\n')
        out.write('##FORMAT=<ID=DP,Number=1,Type=Integer,Description="Read depth">\n')
        out.write('##FORMAT=<ID=AD,Number=R,Type=Integer,Description="Ref,alt allele depths">\n')
        out.write("#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\t%s\n" % args.sample)
        for line in proc.stdout:
            n_sites += 1
            f = line.rstrip(b"\n").split(b"\t")
            if len(f) < 5:
                continue
            chrom = f[0].decode()
            pos = int(f[1])
            refbase = f[2].decode().upper()
            depth = int(f[3])
            if depth < args.min_dp or refbase not in "ACGT":
                continue
            refc, alt, dels = parse_bases(f[4].decode())
            best = max(("A", "C", "G", "T"), key=lambda b: alt[b])
            if best == refbase:
                continue
            ac = alt[best]
            if ac < args.min_alt:
                continue
            af = ac / float(depth)
            if af < args.min_af:
                continue
            lod = ac * math.log10(af / 0.01) + refc * math.log10((1 - af) / 0.99)
            qual = min(60, max(0, int(round(10 * lod))))
            gt = "1/1" if af >= 0.8 else "0/1"
            out.write("%s\t%d\t.\t%s\t%s\t%d\tPASS\tDP=%d;AF=%.3f;AD=%d,%d\tGT:DP:AD\t%s:%d:%d,%d\n" % (
                chrom, pos, refbase, best, qual, depth, af, refc, ac, gt, depth, refc, ac))
            n_calls += 1
    proc.wait()
    print("sites=%d calls=%d out=%s" % (n_sites, n_calls, args.out))


if __name__ == "__main__":
    main()
