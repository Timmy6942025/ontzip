#!/usr/bin/env python3
"""ONTZ codec conformance + leaderboard runner (Wave 1 + Wave 2).

Standard bench protocol (stdio-v1):
    <bench> encode    stdin: raw bytes   -> stdout: self-describing compressed blob
    <bench> decode    stdin: compressed  -> stdout: exact raw bytes
Exit 0 on success; nonzero with a message on stderr on failure.
Optional stderr timing line (used for codec-only MB/s; wall time is used otherwise):
    ontz-bench encode_ns=<u64>   /   ontz-bench decode_ns=<u64>

An experiment directory may provide:
  * a built bench binary (bench/bench, bench/*, build/*bench*, ./bench*), or
  * a Blood package exposing free functions encode_into(raw, mut out) and
    decode_into(comp, raw_len, mut out) (a harness is generated and built), or
  * conformance.json / bench.json:
        {"kind": "signal"|"fastq"|"pod5"|"bam"|"ref"|"both", "bench": "bench/bench",
         "encode_args": ["encode"], "decode_args": ["decode"], "name": "...",
         "corpus": "fastq_zymo", "corpora": ["fastq", "fastq_zymo"],
         "ref": "corpora/wave2/chr20.fna"}

Corpora (Wave 1 + Wave 2):
  signal       corpora/signal_subset.ontr (ONTR v1)
  fastq        corpora/gm24631_271.fastq.gz (gzip FASTQ, decompressed in memory)
  fastq_zymo   corpora/wave2/zymo_gut_200k.fastq.gz (high-coverage mock community)
  fastq_16s    corpora/wave2/bact_16s_barcode05.fastq (16S amplicon, extreme coverage)
  pod5         corpora/wave2/plasmid_556.pod5 (native .pod5)
  pod5_wave1   corpora/chrom_acc_576.pod5 (native .pod5)
  bam          corpora/wave2/demo_tumor.bam (real ONT chr20 aligned BAM)
  bam_normal   corpora/wave2/demo_normal.bam
  bam_demo     corpora/wave2/demo.bam
  ref          demo_tumor primary reads as FASTQ + corpora/wave2/chr20.fna (--ref mode)
  ref_normal   demo_normal primary reads + chr20.fna
  ref_demo     demo primary reads + chr20.fna (~58% unmapped)
  ref_gm       gm24631_271.fastq.gz + chr20.fna (mostly-unmapped fallback)

For `bam` the encoder input is the uncompressed BAM stream (`samtools view -u`), so
decoded bytes must match it byte-exactly; the original BGZF .bam file is also encoded
and its decoded output checked against the same uncompressed stream. Ratio is reported
against the original BGZF .bam size (the BGZF baseline). For `ref` the FASTQ bytes are
the round-trip payload and the reference FASTA is passed through `{ref}` in the
encode/decode args (e.g. `--ref {ref}`).

The runner encodes the corpus in memory, decodes it, verifies byte-exact SHA-256,
measures bytes / bits-per-unit / enc+dec MB/s / peak RSS, and runs the edge-case
suite for the corpus kind (signal, fastq, pod5, bam, ref).
"""

from __future__ import annotations

import argparse
import array
import gzip
import hashlib
import json
import os
import re
import shlex
import shutil
import signal
import struct
import subprocess
import sys
import threading
import time
from datetime import datetime, timezone
from pathlib import Path

SCHEMA = 2
DEFAULT_OUT_DIR = Path.home() / ".ontzip" / "conformance"
DEFAULT_WORK_DIR = Path.home() / ".ontzip" / "work" / "conformance"
BLOOD_BIN = Path.home() / ".blood/bin"
HOMEBREW_BIN = Path.home() / ".homebrew/bin"
SIGNAL_CORPUS = "corpora/signal_subset.ontr"
FASTQ_CORPUS = "corpora/gm24631_271.fastq.gz"

CORPORA = {
    "signal": {
        "kind": "signal", "path": SIGNAL_CORPUS, "loader": "ontr",
        "unit": "sample", "wave": 1,
        "desc": "ONTR v1 signal subset (242 reads, 69,097,518 samples)",
    },
    "fastq": {
        "kind": "fastq", "path": FASTQ_CORPUS, "loader": "fastq_gz",
        "unit": "base", "wave": 1,
        "desc": "FASTQ gzip baseline (3,886 reads, 123,012,560 bases)",
    },
    "fastq_zymo": {
        "kind": "fastq", "path": "corpora/wave2/zymo_gut_200k.fastq.gz", "loader": "fastq_gz",
        "unit": "base", "wave": 2,
        "desc": "Zymo gut mock community (200,000 reads, 317,695,885 bases, 8 bacteria ~20x+)",
    },
    "fastq_16s": {
        "kind": "fastq", "path": "corpora/wave2/bact_16s_barcode05.fastq", "loader": "fastq",
        "unit": "base", "wave": 2,
        "desc": "16S amplicon barcode05 (334,571 reads, 512,598,331 bases, extreme coverage)",
    },
    "pod5": {
        "kind": "pod5", "path": "corpora/wave2/plasmid_556.pod5", "loader": "pod5",
        "unit": "sample", "wave": 2,
        "desc": "Native POD5 (208 reads, 654,130,945 samples, 556,222,416 B)",
    },
    "pod5_wave1": {
        "kind": "pod5", "path": "corpora/chrom_acc_576.pod5", "loader": "pod5",
        "unit": "sample", "wave": 1,
        "desc": "POD5/VBZ baseline file (966 reads, 282,753,070 samples, 245,311,232 B)",
    },
    "bam": {
        "kind": "bam", "path": "corpora/wave2/demo_tumor.bam", "loader": "bam",
        "unit": "base", "wave": 2, "ref": "corpora/wave2/chr20.fna",
        "desc": "Real ONT chr20 aligned BAM (14,990 records, 224,492,945 bases, 207,601,904 B BGZF)",
    },
    "bam_normal": {
        "kind": "bam", "path": "corpora/wave2/demo_normal.bam", "loader": "bam",
        "unit": "base", "wave": 2, "ref": "corpora/wave2/chr20.fna",
        "desc": "Real ONT aligned BAM (7,642 records, 97,084,611 bases, 90,012,452 B BGZF)",
    },
    "bam_demo": {
        "kind": "bam", "path": "corpora/wave2/demo.bam", "loader": "bam",
        "unit": "base", "wave": 2, "ref": "corpora/wave2/demo.fasta",
        "desc": "Real ONT aligned BAM (6,632 records, 71,426,197 bases, 69,977,139 B BGZF)",
    },
    "vcf": {
        "kind": "vcf", "path": "corpora/wave2/giab_hg001_happy.vcf.gz", "loader": "vcf_gz",
        "unit": "record", "wave": 2,
        "desc": "Real ONT happy small-variant VCF (HG002 HAC, 5,856,769 records, 1.16 GB raw, 102.3 MB BGZF)",
    },
    "table": {
        "kind": "table", "path": "corpora/wave2/happy_200k.pqt0", "loader": "pqt0",
        "unit": "row", "wave": 2,
        "desc": "Parquet-shaped table: happy VCF first 200,000 records (11 columns, 46.3 MB PQT0)",
    },
    "ref": {
        "kind": "ref", "path": "corpora/wave2/demo_tumor.bam", "loader": "bam_fastq",
        "unit": "base", "wave": 2, "ref": "corpora/wave2/chr20.fna",
        "desc": "Reference-guided FASTQ: demo_tumor primary reads (13,525 reads, 221,451,311 bases) + chr20.fna",
    },
    "ref_normal": {
        "kind": "ref", "path": "corpora/wave2/demo_normal.bam", "loader": "bam_fastq",
        "unit": "base", "wave": 2, "ref": "corpora/wave2/chr20.fna",
        "desc": "Reference-guided FASTQ: demo_normal primary reads (7,154 reads, 94,737,381 bases) + chr20.fna",
    },
    "ref_demo": {
        "kind": "ref", "path": "corpora/wave2/demo.bam", "loader": "bam_fastq",
        "unit": "base", "wave": 2, "ref": "corpora/wave2/chr20.fna",
        "desc": "Reference-guided FASTQ: demo primary reads (3,781 reads, 60,558,067 bases; ~58% unmapped vs chr20) + chr20.fna",
    },
    "ref_gm": {
        "kind": "ref", "path": FASTQ_CORPUS, "loader": "fastq_gz",
        "unit": "base", "wave": 1, "ref": "corpora/wave2/chr20.fna",
        "desc": "Reference-guided FASTQ fallback: gm24631_271 (3,886 reads, 123,012,560 bases; mostly unmapped) + chr20.fna",
    },
    "vcf_tier1": {
        "kind": "vcf", "path": "corpora/wave4/corpus/hg002_sv_tier1_v0.6.vcf.gz", "loader": "vcf_gz",
        "unit": "record", "wave": 4,
        "desc": "GIAB HG002 SV Tier1 v0.6 VCF (74,012 records, 154.8 MB raw, 25.7 MB BGZF)",
    },
    "vcf_sup": {
        "kind": "vcf", "path": "corpora/wave4/corpus/hg002_sup_wf_sv.vcf.gz", "loader": "vcf_gz",
        "unit": "record", "wave": 4,
        "desc": "GIAB HG002 SUP WF SV VCF (35,807 records, 546.0 MB raw, 44.0 MB BGZF)",
    },
    "bed_giab": {
        "kind": "bed", "path": "corpora/wave4/bed/giab_hg001_happy.bed", "loader": "bed",
        "unit": "line", "wave": 4,
        "desc": "GIAB HG001 happy BED5 (5,856,769 lines, 166.8 MB)",
    },
    "bed_pileup": {
        "kind": "bed", "path": "corpora/wave4/corpus/chrom_acc_pba15156_pileup_A0.bed.gz", "loader": "bed_gz",
        "unit": "line", "wave": 4,
        "desc": "Pileup BED18 gzip (5,237,433 lines, 417.5 MB raw, 55.9 MB BGZF)",
    },
    "cram": {
        "kind": "cram", "path": "corpora/wave2/demo_tumor.bam", "loader": "bam_file",
        "unit": "base", "wave": 4, "ref": "corpora/wave2/chr20.fna",
        "desc": "CRAM v3.1 v2: demo_tumor BAM (207.6 MB BGZF, 382.1 MB raw BAM) + chr20.fna; decoded SAM compared to samtools",
    },
    "fast5_paf": {
        "kind": "fast5", "path": "corpora/wave4/fast5/PAF27096_pass_d9de0dac_0.fast5", "loader": "raw",
        "unit": "byte", "wave": 4,
        "desc": "Native FAST5 PAF27096 (149.4 MB)",
    },
    "fast5_ssm1": {
        "kind": "fast5", "path": "corpora/wave4/fast5/ssm1.fast5", "loader": "raw",
        "unit": "byte", "wave": 4,
        "desc": "Native FAST5 ssm1 fixture (265,252 B)",
    },
    "slow5_test1": {
        "kind": "slow5", "path": "corpora/wave4/slow5/test1.slow5", "loader": "raw",
        "unit": "byte", "wave": 4,
        "desc": "SLOW5 ASCII test1 (20.3 MB)",
    },
    "blow5_uhr": {
        "kind": "slow5", "path": "corpora/wave4/corpus/uhr_rna004_20k.blow5", "loader": "raw",
        "unit": "byte", "wave": 4,
        "desc": "BLOW5 UHR RNA004 20k (719.4 MB)",
    },
    "blow5_paf": {
        "kind": "slow5", "path": "corpora/wave4/slow5/paf_zstd_svb.blow5", "loader": "raw",
        "unit": "byte", "wave": 4,
        "desc": "BLOW5 PAF zstd svb (97.5 MB)",
    },
}
DEFAULT_CORPUS_FOR_KIND = {
    "signal": "signal",
    "fastq": "fastq",
    "pod5": "pod5",
    "bam": "bam",
    "vcf": "vcf",
    "table": "table",
    "ref": "ref",
    "bed": "bed_giab",
    "cram": "cram",
    "fast5": "fast5_paf",
    "slow5": "slow5_test1",
}
CORPUS_ORDER = [
    "signal", "fastq", "fastq_zymo", "fastq_16s",
    "pod5", "pod5_wave1",
    "bam", "bam_normal", "bam_demo",
    "vcf", "vcf_tier1", "vcf_sup", "table",
    "bed_giab", "bed_pileup",
    "cram",
    "fast5_paf", "fast5_ssm1",
    "slow5_test1", "blow5_uhr", "blow5_paf",
    "ref", "ref_normal", "ref_demo", "ref_gm",
]
KINDS = ("signal", "fastq", "fastq_nn", "pod5", "bam", "vcf", "table", "ref", "bed", "cram", "fast5", "slow5")

# Baselines from docs/BENCHMARKS.md (measured on the same host).
SIGNAL_BASELINES = [
    {"name": "POD5 VBZ (sum)", "bytes": 59_830_803},
    {"name": "Delta+zigzag H0 bound", "bytes": None, "bytes_per_sample": 0.8371, "bits_per_sample": 6.697},
]
FASTQ_BASELINES = [
    {"name": "gzip (original .fastq.gz)", "bytes": 111_565_984, "note": "2.21x"},
    {"name": "gzip -9", "bytes": 111_431_629, "note": "2.21x"},
    {"name": "zstd -1", "bytes": 117_798_039, "note": "2.09x"},
    {"name": "zstd -3", "bytes": 113_685_781, "note": "2.17x"},
    {"name": "zstd -19", "bytes": 98_851_859, "note": "2.49x"},
    {"name": "zstd --ultra -22", "bytes": 96_890_094, "note": "2.55x"},
]
# Wave 2 baselines are filled from E2's measurements (docs/benchmarks) as they land;
# the original file size is always a valid reference point.
CORPUS_BASELINES = {
    "signal": SIGNAL_BASELINES,
    "fastq": FASTQ_BASELINES,
    "fastq_zymo": [
        {"name": "CoLoRd 1.2.1 -q org -p memory (4t)", "bytes": 183_765_606, "note": "4.6275 bits/base, PASS"},
        {"name": "SPRING arm64 -c -l -g (1t)", "bytes": 207_489_536, "note": "FAIL round-trip (header @ corruption)"},
        {"name": "zstd 1.6.0 --ultra -22 -T1", "bytes": 209_193_546, "note": "5.2680 bits/base, PASS"},
        {"name": "gzip -9", "bytes": 273_403_797, "note": "6.8847 bits/base, PASS"},
        {"name": "BGZF -l 9", "bytes": 282_121_447, "note": "7.1042 bits/base, PASS"},
        {"name": "gzip (original .fastq.gz)", "bytes": 284_634_034, "note": "2.50x vs raw"},
    ],
    "fastq_16s": [
        {"name": "CoLoRd 1.2.1 -q org -p memory (4t)", "bytes": 310_677_652, "note": "4.8487 bits/base, PASS"},
        {"name": "SPRING arm64 -c -l (1t)", "bytes": 348_765_696, "note": "5.4431 bits/base, PASS"},
        {"name": "BGZF -l 9", "bytes": 492_040_937, "note": "7.6792 bits/base, PASS"},
        {"name": "gzip -9", "bytes": 503_139_806, "note": "7.8524 bits/base, PASS"},
        {"name": "raw FASTQ (uncompressed)", "bytes": 1_039_248_644, "note": "1.00x"},
    ],
    "pod5": [
        {"name": "FLAC 1.5.0 -8", "bytes": 553_602_435, "note": "6.7705 bits/sample, PASS"},
        {"name": "POD5 VBZ (sum)", "bytes": 553_997_927, "note": "6.7754 bits/sample, PASS"},
        {"name": "POD5 VBZ (original .pod5)", "bytes": 556_222_416, "note": "0.8503 B/sample"},
    ],
    "pod5_wave1": [
        {"name": "FLAC 1.5.0 -8", "bytes": 242_558_776, "note": "6.8628 bits/sample, PASS"},
        {"name": "POD5 VBZ (sum)", "bytes": 244_780_185, "note": "6.9256 bits/sample, PASS"},
        {"name": "POD5 VBZ (original .pod5)", "bytes": 245_311_232, "note": "0.8676 B/sample"},
        {"name": "zstd 1.6.0 --ultra -22 -T1", "bytes": 288_690_528, "note": "8.1680 bits/sample, PASS"},
    ],
    "bam": [
        {"name": "CRAM v3.1 level 9 (samtools 1.25)", "bytes": 109_816_467, "note": "3.913 bits/base, PASS"},
        {"name": "CRAM v3.1 default", "bytes": 110_211_169, "note": "3.927 bits/base, PASS"},
        {"name": "BGZF level 9 (samtools view -b -O bam,level=9)", "bytes": 197_811_852, "note": "7.049 bits/base, PASS"},
        {"name": "BGZF default (samtools view -b)", "bytes": 207_540_478, "note": "7.396 bits/base, PASS"},
        {"name": "BGZF (original .bam)", "bytes": 207_601_904, "note": "1.00x vs BGZF"},
    ],
    "bam_normal": [
        {"name": "CRAM v3.1 level 9 (samtools 1.25)", "bytes": 48_047_252, "note": "3.959 bits/base, PASS"},
        {"name": "CRAM v3.1 default", "bytes": 48_205_626, "note": "3.972 bits/base, PASS"},
        {"name": "BGZF level 9", "bytes": 85_915_615, "note": "7.080 bits/base, PASS"},
        {"name": "BGZF default", "bytes": 90_013_463, "note": "7.417 bits/base, PASS"},
        {"name": "BGZF (original .bam)", "bytes": 90_012_452, "note": "1.00x vs BGZF"},
    ],
    "bam_demo": [
        {"name": "CRAM v3.1 level 9 (samtools 1.25)", "bytes": 53_724_957, "note": "6.017 bits/base, PASS"},
        {"name": "CRAM v3.1 default", "bytes": 53_936_768, "note": "6.041 bits/base, PASS"},
        {"name": "BGZF level 9", "bytes": 66_487_515, "note": "7.447 bits/base, PASS"},
        {"name": "BGZF default", "bytes": 69_978_547, "note": "7.838 bits/base, PASS"},
        {"name": "BGZF (original .bam)", "bytes": 69_977_139, "note": "1.00x vs BGZF"},
    ],
    "vcf": [
        {"name": "zstd -9 -T1", "bytes": 88_352_255, "note": "120.7 bits/record, PASS"},
        {"name": "gzip -9", "bytes": 92_187_037, "note": "125.9 bits/record, PASS"},
        {"name": "BGZF (original .vcf.gz)", "bytes": 102_304_634, "note": "139.7 bits/record"},
        {"name": "zstd -3 -T1", "bytes": 106_025_109, "note": "144.8 bits/record, PASS"},
    ],
    "table": [
        {"name": "Parquet zstd L3 tuned (same 200k rows)", "bytes": 3_789_747, "note": "151.6 bits/row, 11 cols"},
        {"name": "raw PQT0 (uncompressed)", "bytes": 46_308_825, "note": "1.00x"},
    ],
    "ref": [
        {"name": "gzip -9 (of samtools fastq -T '*' stream)", "bytes": 206_484_804, "note": "7.459 bits/base, no ref"},
        {"name": "raw FASTQ (uncompressed)", "bytes": 480_143_295, "note": "1.00x"},
    ],
    "ref_normal": [
        {"name": "gzip -9 (of samtools fastq -T '*' stream)", "bytes": 89_243_093, "note": "7.536 bits/base, no ref"},
        {"name": "raw FASTQ (uncompressed)", "bytes": 205_247_791, "note": "1.00x"},
    ],
    "ref_demo": [
        {"name": "gzip -9 (of samtools fastq -T '*' stream)", "bytes": 59_081_048, "note": "7.805 bits/base, no ref"},
        {"name": "raw FASTQ (uncompressed)", "bytes": 132_838_968, "note": "1.00x"},
    ],
    "ref_gm": [
        {"name": "gzip -9", "bytes": 111_431_629, "note": "7.247 bits/base, no ref"},
        {"name": "gzip (original .fastq.gz)", "bytes": 111_565_984, "note": "2.21x vs raw"},
    ],
}

EXCLUDED_SUFFIXES = (
    ".blood", ".c", ".h", ".cc", ".cpp", ".md", ".txt", ".json", ".lock",
    ".o", ".out", ".ll", ".py", ".sh", ".zig", ".rs", ".log", ".pyc", ".toml",
    ".yaml", ".yml", ".csv", ".tsv", ".dat", ".bin",
)
EXCLUDED_DIRS = {
    "build", ".blood", ".blood-store", "bench", "tests", "tools", "analysis",
    "proto", "target", "zig-out", ".zig-cache", "__pycache__", ".git",
    "experiments", "third_party", "docs", "corpora",
}


# ---------------------------------------------------------------------------
# small helpers
# ---------------------------------------------------------------------------

def now_iso() -> str:
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def sha256_hex(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def human_bytes(n: int | None) -> str:
    if n is None:
        return "-"
    if n >= 1_000_000_000:
        return f"{n / 1e9:.2f} GB"
    if n >= 1_000_000:
        return f"{n / 1e6:.1f} MB"
    if n >= 1_000:
        return f"{n / 1e3:.1f} KB"
    return f"{n} B"


def fmt(x: float | None, digits: int = 3) -> str:
    if x is None:
        return "-"
    return f"{x:.{digits}f}"


def is_executable_file(p: Path) -> bool:
    try:
        if not p.is_file() or not os.access(p, os.X_OK):
            return False
        with open(p, "rb") as f:
            magic = f.read(4)
        return (
            magic[:4] == b"\xcf\xfa\xed\xfe"  # Mach-O 64 LE
            or magic[:4] == b"\xce\xfa\xed\xfe"  # Mach-O 32 LE
            or magic[:4] == b"\xca\xfe\xba\xbe"  # Mach-O fat
            or magic[:4] == b"\x7fELF"
            or magic[:2] == b"#!"
        )
    except OSError:
        return False


# ---------------------------------------------------------------------------
# child process runner with per-child rusage
# ---------------------------------------------------------------------------

class ChildResult:
    __slots__ = ("returncode", "stdout", "stderr", "seconds", "cpu_seconds",
                 "maxrss_bytes", "timed_out", "spawn_error")

    def __init__(self):
        self.returncode = None
        self.stdout = b""
        self.stderr = b""
        self.seconds = 0.0
        self.cpu_seconds = 0.0
        self.maxrss_bytes = 0
        self.timed_out = False
        self.spawn_error = None


def run_child(argv: list[str], input_bytes: bytes, timeout: float = 600.0,
              cwd: str | None = None, env: dict | None = None) -> ChildResult:
    """Run argv with input on stdin, capture stdout/stderr, wall time and peak RSS."""
    res = ChildResult()
    if env is None:
        env = os.environ.copy()
        env["PATH"] = f"{BLOOD_BIN}:{HOMEBREW_BIN}:{env.get('PATH', '')}"
    start = time.perf_counter()
    try:
        p = subprocess.Popen(
            argv, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            stderr=subprocess.PIPE, cwd=cwd, env=env, bufsize=0,
        )
    except OSError as e:
        res.spawn_error = f"{type(e).__name__}: {e}"
        res.returncode = 127
        res.seconds = time.perf_counter() - start
        return res

    out_chunks: list[bytes] = []
    err_chunks: list[bytes] = []

    def writer():
        try:
            view = memoryview(input_bytes)
            off = 0
            chunk = 1 << 20
            while off < len(view):
                n = p.stdin.write(view[off:off + chunk])
                if not n:
                    break
                off += n
            try:
                p.stdin.close()
            except OSError:
                pass
        except (BrokenPipeError, OSError):
            try:
                p.stdin.close()
            except OSError:
                pass

    def reader(stream, chunks):
        try:
            while True:
                b = stream.read(1 << 20)
                if not b:
                    break
                chunks.append(b)
        except (OSError, ValueError):
            pass

    tw = threading.Thread(target=writer, daemon=True)
    to = threading.Thread(target=reader, args=(p.stdout, out_chunks), daemon=True)
    te = threading.Thread(target=reader, args=(p.stderr, err_chunks), daemon=True)
    tw.start()
    to.start()
    te.start()

    wait_box: dict = {}

    def waiter():
        try:
            pid, status, ru = os.wait4(p.pid, 0)
            wait_box["status"] = status
            wait_box["ru"] = ru
        except ChildProcessError as e:
            wait_box["error"] = str(e)

    wt = threading.Thread(target=waiter, daemon=True)
    wt.start()
    wt.join(timeout)
    if wt.is_alive():
        res.timed_out = True
        try:
            p.kill()
        except OSError:
            pass
        wt.join(10.0)
    end = time.perf_counter()
    res.seconds = end - start

    tw.join(timeout=10.0)
    to.join(timeout=10.0)
    te.join(timeout=10.0)
    for stream in (p.stdout, p.stderr):
        try:
            stream.close()
        except OSError:
            pass

    status = wait_box.get("status")
    if status is None:
        res.returncode = -999
        res.spawn_error = wait_box.get("error", "wait4 failed")
    else:
        try:
            res.returncode = os.waitstatus_to_exitcode(status)
        except ValueError:
            res.returncode = -1
        p.returncode = res.returncode
        ru = wait_box.get("ru")
        if ru is not None:
            res.cpu_seconds = float(ru.ru_utime + ru.ru_stime)
            rss = int(ru.ru_maxrss)
            if sys.platform != "darwin":
                rss *= 1024
            res.maxrss_bytes = rss
    res.stdout = b"".join(out_chunks)
    res.stderr = b"".join(err_chunks)
    return res


def parse_internal_timing(stderr: bytes) -> dict:
    """Parse optional `ontz-bench encode_ns=<u64>` / `decode_ns=` lines."""
    out: dict = {}
    text = stderr.decode(errors="replace")
    for m in re.finditer(r"ontz-bench\s+(encode|decode)_ns=(\d+)", text):
        out[m.group(1) + "_seconds"] = int(m.group(2)) / 1e9
    for m in re.finditer(r"ontz-bench\s+(encode|decode)_seconds=([0-9.eE+-]+)", text):
        try:
            out[m.group(1) + "_seconds"] = float(m.group(2))
        except ValueError:
            pass
    return out


def clean_reject(r: ChildResult) -> bool:
    """True when a child failed cleanly (no signal, no Blood trap)."""
    if r.timed_out or r.spawn_error:
        return False
    if r.returncode is None or r.returncode <= 0:
        return False
    if r.returncode == 101:
        return False
    if b"blood trap" in r.stderr or b"trap:" in r.stderr:
        return False
    return True


# ---------------------------------------------------------------------------
# corpus loading and parsing
# ---------------------------------------------------------------------------

def parse_ontr(data: bytes) -> dict:
    if len(data) < 16 or data[:4] != b"ONTR":
        raise ValueError("not an ONTR v1 file (bad magic/header)")
    version, n_reads = struct.unpack_from("<IQ", data, 4)
    if version != 1:
        raise ValueError(f"unsupported ONTR version {version}")
    off = 16
    n_samples = 0
    for i in range(n_reads):
        if off + 54 > len(data):
            raise ValueError(f"truncated read metadata at read {i}")
        n = struct.unpack_from("<I", data, off + 50)[0]
        off += 54 + n * 2
        if off > len(data):
            raise ValueError(f"truncated samples at read {i}")
        n_samples += n
    if off != len(data):
        raise ValueError(f"trailing bytes: parsed {off}, file {len(data)}")
    return {
        "version": version,
        "n_reads": n_reads,
        "n_samples": n_samples,
        "raw_signal_bytes": n_samples * 2,
    }


def parse_vcf_stats(raw: bytes) -> dict:
    """Count VCF records, header lines and samples in raw VCF text (O(n) C-level scans)."""
    n = len(raw)
    pos = 0
    n_header = 0
    n_samples = 0
    while pos < n:
        nl = raw.find(b"\n", pos)
        end = n if nl < 0 else nl
        line = raw[pos:end]
        if not line.startswith(b"#"):
            break
        n_header += 1
        if line.startswith(b"#CHROM"):
            cols = line.rstrip(b"\r").split(b"\t")
            n_samples = max(0, len(cols) - 9)
        pos = end + 1 if nl >= 0 else n
    rest = raw[pos:]
    if not rest:
        n_records = 0
    else:
        n_records = rest.count(b"\n")
        if not rest.endswith(b"\n"):
            n_records += 1
    return {"n_records": n_records, "n_header_lines": n_header, "n_samples": n_samples}


def parse_pqt_stats(raw: bytes) -> dict:
    """Parse the PQT0 columnar interchange header (magic, n_rows, n_cols, schema)."""
    if len(raw) < 16 or raw[:4] != b"PQT0":
        raise ValueError("not a PQT0 table (bad magic)")
    n_rows, n_cols = struct.unpack_from("<QI", raw, 4)
    pos = 16
    names = []
    for _ in range(n_cols):
        if pos + 2 > len(raw):
            raise ValueError("truncated PQT0 schema")
        nl = struct.unpack_from("<H", raw, pos)[0]
        pos += 2
        if pos + nl + 1 > len(raw):
            raise ValueError("truncated PQT0 column name")
        names.append(raw[pos:pos + nl].decode(errors="replace"))
        pos += nl + 1
    for _ in range(n_cols):
        if pos + 8 > len(raw):
            raise ValueError("truncated PQT0 column length")
        pl = struct.unpack_from("<Q", raw, pos)[0]
        pos += 8 + pl
        if pos > len(raw):
            raise ValueError("truncated PQT0 column payload")
    if pos != len(raw):
        raise ValueError("PQT0 trailing bytes")
    return {"n_rows": n_rows, "n_cols": n_cols, "col_names": names}


def parse_bed_stats(raw: bytes) -> dict:
    n_records = 0
    n_header = 0
    n_cols = 0
    for line in raw.split(b"\n"):
        if not line:
            continue
        if line.startswith(b"#") or line.startswith(b"track ") or line.startswith(b"browser "):
            n_header += 1
            continue
        n_records += 1
        cols = line.count(b"\t") + 1
        if cols > n_cols:
            n_cols = cols
    return {"n_records": n_records, "n_header_lines": n_header, "n_cols": n_cols,
            "n_lines": n_records + n_header}


def normalize_sam(sam: bytes) -> bytes:
    out = []
    for line in sam.splitlines():
        if line.startswith(b"@"):
            out.append(line)
            continue
        fields = line.split(b"\t")
        if len(fields) <= 11:
            out.append(b"\t".join(fields))
            continue
        mandatory = fields[:11]
        aux = [f for f in fields[11:]
               if not (len(f) >= 3 and f[:2] in (b"MD", b"NM") and f[2:3] == b":")]
        aux.sort()
        out.append(b"\t".join(mandatory + aux))
    return b"\n".join(out) + (b"\n" if out else b"")


def samtools_sam(bam_bytes: bytes, ref_bytes: bytes | None = None) -> bytes | None:
    tool = shutil.which("samtools") or str(HOMEBREW_BIN / "samtools")
    if not os.path.exists(tool):
        return None
    import tempfile
    with tempfile.TemporaryDirectory(prefix="ontz-conf-sam-") as td:
        bp = Path(td) / "in.bam"
        bp.write_bytes(bam_bytes)
        args = [tool, "view", "-h", "--no-PG"]
        if ref_bytes is not None:
            rp = Path(td) / "ref.fa"
            rp.write_bytes(ref_bytes)
            args += ["-T", str(rp)]
        args.append(str(bp))
        p = subprocess.run(args, capture_output=True)
        if p.returncode != 0:
            return None
        return p.stdout


def pqt0_build(n_rows: int, cols: list[tuple[str, int, bytes]]) -> bytes:
    b = bytearray(b"PQT0" + struct.pack("<QI", n_rows, len(cols)))
    for name, typ, _ in cols:
        nb = name.encode()
        b += struct.pack("<H", len(nb)) + nb + bytes([typ])
    for _, _, payload in cols:
        b += struct.pack("<Q", len(payload)) + payload
    return bytes(b)


def _pqt_str_col(vals: list[bytes]) -> bytes:
    out = bytearray()
    for v in vals:
        out += struct.pack("<I", len(v)) + v
    return bytes(out)


def parse_fastq_stats(data: bytes) -> dict:
    """Streaming FASTQ stats (no per-line list; handles 1 GB+ corpora in memory)."""
    n_records = 0
    n_bases = 0
    pos = 0
    n = len(data)
    while pos < n:
        nl = data.find(b"\n", pos)
        if nl < 0:
            raise ValueError(f"incomplete FASTQ record at byte {pos}")
        if data[pos:pos + 1] != b"@":
            raise ValueError(f"record {n_records + 1}: header does not start with @")
        seq_start = nl + 1
        nl2 = data.find(b"\n", seq_start)
        if nl2 < 0:
            raise ValueError(f"record {n_records + 1}: incomplete sequence line")
        seq_len = nl2 - seq_start
        plus_start = nl2 + 1
        nl3 = data.find(b"\n", plus_start)
        if nl3 < 0:
            raise ValueError(f"record {n_records + 1}: incomplete plus line")
        if data[plus_start:plus_start + 1] != b"+":
            raise ValueError(f"record {n_records + 1}: plus line does not start with +")
        qual_start = nl3 + 1
        nl4 = data.find(b"\n", qual_start)
        if nl4 < 0:
            qual_len = n - qual_start
            pos = n
        else:
            qual_len = nl4 - qual_start
            pos = nl4 + 1
        if qual_len != seq_len:
            raise ValueError(
                f"record {n_records + 1}: seq/qual length mismatch ({seq_len} vs {qual_len})"
            )
        n_records += 1
        n_bases += seq_len
    return {"n_records": n_records, "n_bases": n_bases}


def fasta_stats(data: bytes) -> dict:
    n_records = 0
    n_bases = 0
    n_acgt = 0
    n_n = 0
    names: list[str] = []
    for line in data.split(b"\n"):
        if line.startswith(b">"):
            n_records += 1
            if len(names) < 8:
                names.append(line[1:].split()[0].decode(errors="replace") if line[1:].strip() else "")
            continue
        s = line.strip()
        if not s:
            continue
        n_bases += len(s)
        up = s.upper()
        n_acgt += up.count(b"A") + up.count(b"C") + up.count(b"G") + up.count(b"T")
        n_n += up.count(b"N")
    return {"n_records": n_records, "n_bases": n_bases, "n_acgt": n_acgt, "n_n": n_n,
            "names": names}


def parse_bam_stats(raw: bytes) -> dict:
    """Parse an uncompressed BAM stream (`BAM\\1` + header + records)."""
    if len(raw) < 12 or raw[:4] != b"BAM\x01":
        raise ValueError("not an uncompressed BAM stream (bad magic)")
    l_text = struct.unpack_from("<i", raw, 4)[0]
    if l_text < 0 or 8 + l_text + 4 > len(raw):
        raise ValueError("truncated BAM header text")
    off = 8 + l_text
    n_ref = struct.unpack_from("<i", raw, off)[0]
    off += 4
    if n_ref < 0:
        raise ValueError("negative BAM n_ref")
    refs = []
    for _ in range(n_ref):
        if off + 4 > len(raw):
            raise ValueError("truncated BAM reference table")
        l_name = struct.unpack_from("<i", raw, off)[0]
        off += 4
        if l_name < 1 or off + l_name + 4 > len(raw):
            raise ValueError("truncated BAM reference name")
        name = raw[off:off + l_name - 1].decode(errors="replace")
        off += l_name
        l_ref = struct.unpack_from("<i", raw, off)[0]
        off += 4
        refs.append((name, l_ref))
    n_records = 0
    n_bases = 0
    n_mapped = 0
    n_unmapped = 0
    n_aux = 0
    max_len = 0
    while off < len(raw):
        if off + 4 > len(raw):
            raise ValueError(f"truncated BAM record size at {off}")
        block_size = struct.unpack_from("<i", raw, off)[0]
        off += 4
        if block_size < 32 or off + block_size > len(raw):
            raise ValueError(f"bad BAM record block_size {block_size} at {off - 4}")
        rec = raw[off:off + block_size]
        ref_id, pos, l_read_name, mapq, bin_, n_cigar, flag, l_seq, nref, npos, tlen = \
            struct.unpack_from("<iiBBHHHiiii", rec, 0)
        if l_read_name < 1 or l_seq < 0:
            raise ValueError("bad BAM record fields")
        fixed = 32 + l_read_name + 4 * n_cigar + (l_seq + 1) // 2 + l_seq
        if fixed > block_size:
            raise ValueError("BAM record fields exceed block_size")
        n_records += 1
        n_bases += l_seq
        if l_seq > max_len:
            max_len = l_seq
        if flag & 4:
            n_unmapped += 1
        else:
            n_mapped += 1
        if block_size > fixed:
            n_aux += 1
        off += block_size
    return {
        "n_records": n_records, "n_bases": n_bases, "n_mapped": n_mapped,
        "n_unmapped": n_unmapped, "n_aux": n_aux, "max_len": max_len,
        "n_ref": n_ref, "refs": [r[0] for r in refs[:8]], "header_text_len": l_text,
    }


def _pod5_import():
    try:
        import pod5  # type: ignore
        return pod5
    except Exception:
        return None


def _venv_python() -> str:
    p = Path.home() / ".local/ontzip-venv/bin/python"
    return str(p) if p.is_file() else sys.executable


def pod5_stats(path: Path) -> dict:
    pod5 = _pod5_import()
    if pod5 is not None:
        n_reads = 0
        n_samples = 0
        with pod5.Reader(str(path)) as r:
            for rec in r.reads():
                n_reads += 1
                n_samples += len(rec.signal)
        return {"n_reads": n_reads, "n_samples": n_samples,
                "raw_signal_bytes": n_samples * 2}
    code = (
        "import pod5, sys, json\n"
        "n = 0; s = 0\n"
        "with pod5.Reader(sys.argv[1]) as r:\n"
        "    for rec in r.reads():\n"
        "        n += 1; s += len(rec.signal)\n"
        "print(json.dumps({'n_reads': n, 'n_samples': s, 'raw_signal_bytes': s * 2}))\n"
    )
    p = subprocess.run([_venv_python(), "-c", code, str(path)],
                       capture_output=True, text=True)
    if p.returncode != 0:
        raise RuntimeError(f"pod5 stats failed: {p.stderr.strip()[:300]}")
    return json.loads(p.stdout.strip().splitlines()[-1])


def load_corpus(project: Path, corpus_key: str) -> tuple[bytes, dict]:
    if corpus_key not in CORPORA:
        raise ValueError(f"unknown corpus {corpus_key!r}")
    spec = CORPORA[corpus_key]
    path = project / spec["path"]
    loader = spec["loader"]
    info: dict = {"corpus": corpus_key, "kind": spec["kind"], "desc": spec["desc"],
                  "path": str(path), "source_bytes": path.stat().st_size}
    if loader == "ontr":
        data = path.read_bytes()
        info.update(parse_ontr(data))
        info["sha256"] = sha256_hex(data)
    elif loader == "fastq_gz":
        p = subprocess.run(["gzip", "-dc", str(path)], capture_output=True)
        if p.returncode != 0:
            raise RuntimeError(f"gzip -dc failed: {p.stderr.decode(errors='replace')[:300]}")
        data = p.stdout
        info.update(parse_fastq_stats(data))
        info["sha256"] = sha256_hex(data)
    elif loader == "fastq":
        data = path.read_bytes()
        info.update(parse_fastq_stats(data))
        info["sha256"] = sha256_hex(data)
    elif loader == "pod5":
        data = path.read_bytes()
        info.update(pod5_stats(path))
        info["sha256"] = sha256_hex(data)
    elif loader == "bam":
        # dec emits raw uncompressed BAM bytes = gzip -dc of the BGZF .bam file
        data = gzip.decompress(path.read_bytes())
        info.update(parse_bam_stats(data))
        info["sha256"] = sha256_hex(data)
        info["sha256_source"] = sha256_file(path)
    elif loader == "bam_file":
        data = path.read_bytes()
        raw_bam = gzip.decompress(data)
        info.update(parse_bam_stats(raw_bam))
        info["sha256"] = sha256_hex(data)
        info["sha256_bam_raw"] = sha256_hex(raw_bam)
        info["sha256_source"] = sha256_hex(data)
    elif loader == "vcf_gz":
        data = gzip.decompress(path.read_bytes())
        info.update(parse_vcf_stats(data))
        info["sha256"] = sha256_hex(data)
        info["sha256_source"] = sha256_file(path)
    elif loader == "vcf":
        data = path.read_bytes()
        info.update(parse_vcf_stats(data))
        info["sha256"] = sha256_hex(data)
    elif loader == "pqt0":
        data = path.read_bytes()
        info.update(parse_pqt_stats(data))
        info["sha256"] = sha256_hex(data)
    elif loader == "bed":
        data = path.read_bytes()
        info.update(parse_bed_stats(data))
        info["sha256"] = sha256_hex(data)
    elif loader == "bed_gz":
        data = gzip.decompress(path.read_bytes())
        info.update(parse_bed_stats(data))
        info["sha256"] = sha256_hex(data)
        info["sha256_source"] = sha256_file(path)
    elif loader == "raw":
        data = path.read_bytes()
        info["sha256"] = sha256_hex(data)
    elif loader == "bam_fastq":
        p = subprocess.run(["samtools", "fastq", "-T", "*", str(path)], capture_output=True)
        if p.returncode != 0:
            raise RuntimeError(f"samtools fastq failed: {p.stderr.decode(errors='replace')[:300]}")
        data = p.stdout
        info.update(parse_fastq_stats(data))
        info["sha256"] = sha256_hex(data)
        info["sha256_source"] = sha256_file(path)
    else:
        raise ValueError(f"unknown loader {loader!r}")
    if spec.get("ref"):
        ref_path = project / spec["ref"]
        ref_bytes = ref_path.read_bytes()
        rinfo = fasta_stats(ref_bytes)
        info.update({
            "ref_path": str(ref_path),
            "ref_bytes": len(ref_bytes),
            "ref_bases": rinfo["n_bases"],
            "ref_acgt": rinfo["n_acgt"],
            "ref_n": rinfo["n_n"],
            "ref_records": rinfo["n_records"],
            "ref_names": rinfo["names"],
            "ref_sha256": sha256_hex(ref_bytes),
        })
    info["raw_bytes"] = len(data)
    info["unit"] = spec["unit"]
    info["wave"] = spec["wave"]
    return data, info


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while True:
            b = f.read(1 << 20)
            if not b:
                break
            h.update(b)
    return h.hexdigest()


_BUILD_SHA_CACHE: dict = {}


def current_build_sha(project: Path) -> str | None:
    """sha256 of build/ontzip right now (cached by mtime/size so rebuilds are seen)."""
    p = project / "build" / "ontzip"
    try:
        st = p.stat()
    except OSError:
        return None
    key = (str(p), st.st_mtime_ns, st.st_size)
    if key not in _BUILD_SHA_CACHE:
        _BUILD_SHA_CACHE.clear()
        _BUILD_SHA_CACHE[key] = sha256_file(p)
    return _BUILD_SHA_CACHE[key]


# ---------------------------------------------------------------------------
# tiny valid pod5 / BAM / BGZF builders (probe inputs + edge cases)
# ---------------------------------------------------------------------------

_POD5_CACHE: dict[str, bytes] = {}


def make_tiny_pod5(reads: list[list[int]], key: str | None = None) -> bytes:
    """Build a tiny valid .pod5 (VBZ signal) with the given int16 sample lists."""
    if key and key in _POD5_CACHE:
        return _POD5_CACHE[key]
    pod5 = _pod5_import()
    if pod5 is not None:
        import datetime
        import tempfile
        import uuid
        import numpy as np
        ri = pod5.RunInfo(
            acquisition_id="conformance", acquisition_start_time=datetime.datetime(2026, 1, 1),
            adc_max=2047, adc_min=-2048, context_tags={}, experiment_name="conformance",
            flow_cell_id="FLOW1", flow_cell_product_code="FLO-PRO114M", protocol_name="proto",
            protocol_run_id="run1", protocol_start_time=datetime.datetime(2026, 1, 1),
            sample_id="sample1", sample_rate=5000, sequencing_kit="SQK-RAD004",
            sequencer_position="1", sequencer_position_type="", software="conformance",
            system_name="test", system_type="test", tracking_id={},
        )
        pore = pod5.Pore(channel=1, well=1, pore_type="not_set")
        cal = pod5.Calibration(offset=0.0, scale=1.0)
        er = pod5.EndReason(reason=pod5.EndReasonEnum.UNKNOWN, forced=False)
        tmpdir = tempfile.mkdtemp(prefix="conf-pod5-")
        tmp = os.path.join(tmpdir, "tiny.pod5")
        try:
            with pod5.Writer(tmp) as w:
                for i, samples in enumerate(reads):
                    arr = np.asarray(samples, dtype=np.int16)
                    r = pod5.Read(
                        read_id=uuid.UUID(int=0x1000 + i), pore=pore, calibration=cal,
                        read_number=i + 1, start_sample=0, median_before=100.0,
                        end_reason=er, run_info=ri, signal=arr,
                    )
                    w.add_read(r)
            data = Path(tmp).read_bytes()
        finally:
            shutil.rmtree(tmpdir, ignore_errors=True)
    else:
        import tempfile
        tmpdir = tempfile.mkdtemp(prefix="conf-pod5-")
        tmp = os.path.join(tmpdir, "tiny.pod5")
        code = (
            "import pod5, numpy as np, uuid, datetime, json, sys\n"
            "reads = json.load(sys.stdin)\n"
            "ri = pod5.RunInfo(acquisition_id='conformance', acquisition_start_time=datetime.datetime(2026,1,1),"
            " adc_max=2047, adc_min=-2048, context_tags={}, experiment_name='conformance', flow_cell_id='FLOW1',"
            " flow_cell_product_code='FLO-PRO114M', protocol_name='proto', protocol_run_id='run1',"
            " protocol_start_time=datetime.datetime(2026,1,1), sample_id='sample1', sample_rate=5000,"
            " sequencing_kit='SQK-RAD004', sequencer_position='1', sequencer_position_type='',"
            " software='conformance', system_name='test', system_type='test', tracking_id={})\n"
            "pore = pod5.Pore(channel=1, well=1, pore_type='not_set')\n"
            "cal = pod5.Calibration(offset=0.0, scale=1.0)\n"
            "er = pod5.EndReason(reason=pod5.EndReasonEnum.UNKNOWN, forced=False)\n"
            "with pod5.Writer(sys.argv[1]) as w:\n"
            "    for i, samples in enumerate(reads):\n"
            "        r = pod5.Read(read_id=uuid.UUID(int=0x1000+i), pore=pore, calibration=cal,"
            " read_number=i+1, start_sample=0, median_before=100.0, end_reason=er, run_info=ri,"
            " signal=np.asarray(samples, dtype=np.int16))\n"
            "        w.add_read(r)\n"
        )
        try:
            p = subprocess.run([_venv_python(), "-c", code, tmp], input=json.dumps(reads),
                               capture_output=True, text=True)
            if p.returncode != 0:
                raise RuntimeError(f"tiny pod5 build failed: {p.stderr.strip()[:300]}")
            data = Path(tmp).read_bytes()
        finally:
            shutil.rmtree(tmpdir, ignore_errors=True)
    if key:
        _POD5_CACHE[key] = data
    return data


_BAM_BASE = b"=ACMGRSVTWYHKDBN"
_BAM_CIGAR_OPS = "MIDNSHP=X"


def _bam_seq_encode(seq: bytes) -> bytes:
    out = bytearray((len(seq) + 1) // 2)
    for i, ch in enumerate(seq.upper()):
        code = _BAM_BASE.find(bytes([ch]))
        if code < 0:
            code = 15
        if i & 1:
            out[i >> 1] |= code
        else:
            out[i >> 1] |= code << 4
    return bytes(out)


def _reg2bin(beg: int, end: int) -> int:
    end -= 1
    if beg >> 14 == end >> 14:
        return ((1 << 15) - 1) // 7 + (beg >> 14)
    if beg >> 17 == end >> 17:
        return ((1 << 12) - 1) // 7 + (beg >> 17)
    if beg >> 20 == end >> 20:
        return ((1 << 9) - 1) // 7 + (beg >> 20)
    if beg >> 23 == end >> 23:
        return ((1 << 6) - 1) // 7 + (beg >> 23)
    if beg >> 26 == end >> 26:
        return ((1 << 3) - 1) // 7 + (beg >> 26)
    return 0


def bam_header(text: bytes, refs: list[tuple[bytes, int]]) -> bytes:
    out = bytearray(b"BAM\x01")
    out += struct.pack("<i", len(text))
    out += text
    out += struct.pack("<i", len(refs))
    for name, l_ref in refs:
        out += struct.pack("<i", len(name) + 1) + name + b"\x00" + struct.pack("<i", l_ref)
    return bytes(out)


def bam_record(ref_id: int, pos: int, mapq: int, flag: int, next_ref_id: int,
               next_pos: int, tlen: int, read_name: bytes, cigar: list[tuple[int, int]],
               seq: bytes, qual: bytes | None = None, aux: bytes = b"",
               bin_: int | None = None) -> bytes:
    """Build one uncompressed BAM record. cigar ops: (len, op_code) with M=0..X=8."""
    name_z = read_name + b"\x00"
    l_seq = len(seq)
    cigar_bytes = b"".join(struct.pack("<I", (ln << 4) | op) for ln, op in cigar)
    if qual is None:
        qual_bytes = b"\xff" * l_seq
    else:
        if len(qual) != l_seq:
            raise ValueError("qual length mismatch")
        qual_bytes = qual
    if bin_ is None:
        if ref_id < 0 or not cigar:
            bin_ = 4680
        else:
            ref_len = sum(ln for ln, op in cigar if op in (0, 2, 3, 7, 8))
            bin_ = _reg2bin(pos, pos + max(1, ref_len))
    body = struct.pack(
        "<iiBBHHHiiii", ref_id, pos, len(name_z), mapq, bin_, len(cigar), flag,
        l_seq, next_ref_id, next_pos, tlen,
    )
    body += name_z + cigar_bytes + _bam_seq_encode(seq) + qual_bytes + aux
    return struct.pack("<i", len(body)) + body


def aux_i(tag: bytes, val: int) -> bytes:
    return tag + b"i" + struct.pack("<i", val)


def aux_z(tag: bytes, s: bytes) -> bytes:
    return tag + b"Z" + s + b"\x00"


def aux_a(tag: bytes, c: bytes) -> bytes:
    return tag + b"A" + c


def aux_f(tag: bytes, val: float) -> bytes:
    return tag + b"f" + struct.pack("<f", val)


def aux_h(tag: bytes, hexs: bytes) -> bytes:
    return tag + b"H" + hexs + b"\x00"


def aux_b(tag: bytes, subtype: bytes, vals: list[int]) -> bytes:
    fmt = {b"c": "b", b"C": "B", b"s": "h", b"S": "H", b"i": "i", b"I": "I", b"f": "f"}[subtype]
    return tag + b"B" + subtype + struct.pack("<I", len(vals)) + \
        struct.pack(f"<{len(vals)}{fmt}", *vals)


def bgzf_compress(data: bytes, block_size: int = 65280) -> bytes:
    """Minimal BGZF writer (valid gzip members with BC extra subfield + EOF marker)."""
    import zlib
    out = bytearray()
    for i in range(0, len(data), block_size):
        chunk = data[i:i + block_size]
        co = zlib.compressobj(6, zlib.DEFLATED, -15)
        cdata = co.compress(chunk) + co.flush()
        bsize = 18 + len(cdata) + 8 - 1
        hdr = (b"\x1f\x8b\x08\x04" + b"\x00\x00\x00\x00" + b"\x00\xff" +
               struct.pack("<H", 6) + b"BC" + struct.pack("<HH", 2, bsize))
        crc = zlib.crc32(chunk) & 0xFFFFFFFF
        out += hdr + cdata + struct.pack("<II", crc, len(chunk))
    out += bytes.fromhex("1f8b08040000000000ff0600424302001b0003000000000000000000")
    return bytes(out)


# ---------------------------------------------------------------------------
# edge-case generation
# ---------------------------------------------------------------------------

def _i16_bytes(samples) -> bytes:
    a = array.array("h", samples)
    if sys.byteorder != "little":
        a.byteswap()
    return a.tobytes()


def ontr_build(reads: list[bytes]) -> bytes:
    """reads: list of little-endian int16 sample byte strings."""
    out = bytearray()
    out += b"ONTR" + struct.pack("<IQ", 1, len(reads))
    for samples in reads:
        n = len(samples) // 2
        meta = struct.pack(
            "<16sHBBBBiqffffI",
            b"\x01" * 16, 1, 0, 0, 0, 0, 0, 0, 0.0, 1.0, 0.0, 0.0, n,
        )
        assert len(meta) == 54
        out += meta
        out += samples
    return bytes(out)


def signal_edge_cases() -> list[dict]:
    long_n = 1_048_576
    long_samples = array.array(
        "h",
        ((((i // 32) % 200) * 10 - 1000) + ((i * 7) % 11) - 5 for i in range(long_n)),
    )
    if sys.byteorder != "little":
        long_samples.byteswap()
    cases = [
        {"name": "empty_input", "data": b"", "allow_reject": True,
         "desc": "0-byte input (invalid ONTR; round-trip or clean reject)"},
        {"name": "empty_ontr", "data": ontr_build([]), "allow_reject": False,
         "desc": "valid ONTR header with 0 reads"},
        {"name": "zero_sample_record", "data": ontr_build([b""]), "allow_reject": True,
         "desc": "1 read with 0 samples (round-trip or clean reject)"},
        {"name": "one_record", "data": ontr_build([_i16_bytes([100, 101, 99, 100, 102, 98, 100, 100])]),
         "allow_reject": False, "desc": "1 read, 8 samples"},
        {"name": "one_sample", "data": ontr_build([_i16_bytes([1234])]),
         "allow_reject": False, "desc": "1 read, 1 sample"},
        {"name": "max_int16", "data": ontr_build([_i16_bytes([32767, -32768, 32767, -32768, 0, -1, 1, -32768, 32767, 32767, -32768])]),
         "allow_reject": False, "desc": "int16 min/max values"},
        {"name": "all_zero_signal", "data": ontr_build([_i16_bytes([0] * 4096)]),
         "allow_reject": False, "desc": "1 read, 4096 zero samples"},
        {"name": "multi_record", "data": ontr_build([
            _i16_bytes([5]),
            _i16_bytes([i * 3 - 20 for i in range(17)]),
            _i16_bytes([(i % 50) - 25 for i in range(300)]),
        ]), "allow_reject": False, "desc": "3 reads of lengths 1/17/300"},
        {"name": "very_long_read_1m", "data": ontr_build([long_samples.tobytes()]),
         "allow_reject": False, "desc": "1 read, 1,048,576 samples (2 MiB raw)"},
    ]
    return cases


def fastq_record(name: bytes, seq: bytes, qual: bytes | None = None,
                 plus: bytes | None = None, eol: bytes = b"\n",
                 trailing: bool = True) -> bytes:
    if qual is None:
        qual = b"I" * len(seq)
    if plus is None:
        plus = b"+"
    rec = b"@" + name + eol + seq + eol + plus + eol + qual
    if trailing:
        rec += eol
    return rec


def fastq_edge_cases() -> list[dict]:
    long_n = 1_048_576
    long_seq = (b"ACGT" * (long_n // 4 + 1))[:long_n]
    long_qual = (bytes(range(33, 74)) * (long_n // 41 + 1))[:long_n]
    base_read = b"ACGT" * 37 + b"AC"
    ident = fastq_record(b"dup", base_read, b"I" * len(base_read))
    near = b""
    for i in range(32):
        s = bytearray(base_read)
        s[(i * 7) % len(s)] = ord("T") if s[(i * 7) % len(s)] != ord("T") else ord("A")
        if i % 3 == 0:
            s[(i * 11 + 5) % len(s)] = ord("G")
        near += fastq_record(b"near%d" % i, bytes(s), b"I" * len(s))
    shared = b"ACGTACGTAC" * 20
    cov = b"".join(
        fastq_record(b"cov%d" % i, shared + bytes(((i * 13 + j * 7) % 4 for j in range(100))).translate(
            bytes.maketrans(bytes(range(4)), b"ACGT")), b"I" * 300)
        for i in range(100)
    )
    cases = [
        {"name": "empty_input", "data": b"", "allow_reject": True,
         "desc": "0-byte input (0 records; round-trip or clean reject)"},
        {"name": "one_record", "data": fastq_record(b"r1", b"ACGT", b"IIII"),
         "allow_reject": False, "desc": "1 record, 4 bases"},
        {"name": "one_base", "data": fastq_record(b"r1", b"A", b"I"),
         "allow_reject": False, "desc": "1 record, 1 base"},
        {"name": "n_bases", "data": fastq_record(b"r1", b"ACGT" + b"N" * 16 + b"ACGT", b"I" * 24),
         "allow_reject": False, "desc": "N bases in sequence"},
        {"name": "lowercase_bases", "data": fastq_record(b"r1", b"acgtacgtacgt", b"I" * 12),
         "allow_reject": False, "desc": "lowercase acgt bases"},
        {"name": "crlf", "data": fastq_record(b"r1", b"ACGTACGT", b"IIIIIIII", eol=b"\r\n"),
         "allow_reject": False, "desc": "CRLF line endings"},
        {"name": "missing_trailing_newline", "data": fastq_record(b"r1", b"ACGTACGT", b"IIIIIIII", trailing=False),
         "allow_reject": False, "desc": "no newline after final quality line"},
        {"name": "plus_line_with_id", "data": fastq_record(b"r1", b"ACGTACGT", b"IIIIIIII", plus=b"+r1"),
         "allow_reject": False, "desc": "plus line repeats read id"},
        {"name": "qual_starts_with_at_plus", "data": fastq_record(b"r1", b"ACGTACGT", b"@+@+@+@+"),
         "allow_reject": False, "desc": "quality line starts with @ and +"},
        {"name": "header_with_description", "data": fastq_record(b"r1 runid=abc123 ch=42", b"ACGT", b"IIII"),
         "allow_reject": False, "desc": "header has description after read id"},
        {"name": "multi_record", "data": (
            fastq_record(b"r1", b"A", b"I")
            + fastq_record(b"r2", b"ACGTACGTACGT", b"IIIIIIIIIIII")
            + fastq_record(b"r3", b"ACGT" * 75, b"I" * 300)
        ), "allow_reject": False, "desc": "3 records of lengths 1/12/300"},
        {"name": "identical_reads", "data": ident * 32,
         "allow_reject": False, "desc": "32 identical 150-base reads (overlap/consensus)"},
        {"name": "near_identical_reads", "data": near,
         "allow_reject": False, "desc": "32 reads with 1-2 SNPs (high-coverage consensus)"},
        {"name": "high_coverage_shared_prefix", "data": cov,
         "allow_reject": False, "desc": "100 reads of 300 bases sharing a 200-base prefix"},
        {"name": "homopolymer_long", "data": fastq_record(b"hp", b"A" * 500 + b"C" * 500, b"I" * 1000),
         "allow_reject": False, "desc": "500 A + 500 C homopolymer read"},
        {"name": "qual_extremes", "data": fastq_record(
            b"qe", b"ACGT" * 32, bytes([33, 126] * 64)),
         "allow_reject": False, "desc": "quality values at ASCII 33 and 126"},
        {"name": "zero_length_seq", "data": fastq_record(b"r1", b"", b""),
         "allow_reject": True, "desc": "record with 0-length sequence/quality (round-trip or clean reject)"},
        {"name": "very_long_read_1m", "data": fastq_record(b"r1", long_seq, long_qual),
         "allow_reject": False, "desc": "1 record, 1,048,576 bases"},
    ]
    return cases


def pod5_edge_cases() -> list[dict]:
    one = make_tiny_pod5([[100, 101, 99, 100, 102, 98, 100, 100]], key="one8")
    one1 = make_tiny_pod5([[1234]], key="one1")
    two = make_tiny_pod5([
        [i * 3 - 20 for i in range(17)],
        [(i % 50) - 25 for i in range(300)],
    ], key="two")
    multi = make_tiny_pod5([
        [(i * 7 + r * 13) % 200 - 100 for i in range(40 + r * 7)] for r in range(16)
    ], key="multi16")
    long_read = make_tiny_pod5([
        [((((i // 32) % 200) * 10 - 1000) + ((i * 7) % 11) - 5) for i in range(100_000)]
    ], key="long100k")
    many_reads = make_tiny_pod5([[(i * 7) % 200 - 100] for i in range(100_000)], key="many100k")
    maxv = make_tiny_pod5([[32767, -32768, 32767, -32768, 0, -1, 1, -32768, 32767, 32767, -32768]],
                          key="max")
    zeros = make_tiny_pod5([[0] * 4096], key="zeros")
    corrupt_mid = (one[:len(one) // 2] +
                   bytes(b ^ 0xFF for b in one[len(one) // 2:len(one) // 2 + 16]) +
                   one[len(one) // 2 + 16:])
    cases = [
        {"name": "empty_input", "data": b"", "allow_reject": True,
         "desc": "0-byte input (round-trip or clean reject)"},
        {"name": "one_read_8", "data": one, "allow_reject": False,
         "desc": "valid tiny .pod5: 1 read, 8 samples"},
        {"name": "one_read_1", "data": one1, "allow_reject": False,
         "desc": "valid tiny .pod5: 1 read, 1 sample"},
        {"name": "two_reads", "data": two, "allow_reject": False,
         "desc": "valid tiny .pod5: 2 reads of 17/300 samples"},
        {"name": "multi_read_16", "data": multi, "allow_reject": False,
         "desc": "valid tiny .pod5: 16 reads"},
        {"name": "long_read_100k", "data": long_read, "allow_reject": False,
         "desc": "valid tiny .pod5: 1 read, 100,000 samples"},
        {"name": "many_reads_100k", "data": many_reads, "allow_reject": False,
         "desc": "valid .pod5: 100,000 reads (skeleton 16.9 MB > 8 MiB block size)"},
        {"name": "max_int16", "data": maxv, "allow_reject": False,
         "desc": "valid tiny .pod5: int16 min/max samples"},
        {"name": "all_zero_signal", "data": zeros, "allow_reject": False,
         "desc": "valid tiny .pod5: 4096 zero samples"},
        {"name": "truncated_header", "data": one[:32], "allow_reject": True,
         "desc": "truncated .pod5 (32 bytes; round-trip or clean reject)"},
        {"name": "truncated_half", "data": one[:len(one) // 2], "allow_reject": True,
         "desc": "truncated .pod5 (half; round-trip or clean reject)"},
        {"name": "truncated_footer", "data": one[:-16], "allow_reject": True,
         "desc": "truncated .pod5 (footer cut; round-trip or clean reject)"},
        {"name": "bad_magic", "data": b"\x00" * 8 + one[8:], "allow_reject": True,
         "desc": "corrupt .pod5 magic (round-trip or clean reject)"},
        {"name": "corrupt_footer", "data": one[:-64] + bytes(b ^ 0xFF for b in one[-64:]),
         "allow_reject": True, "desc": "corrupt .pod5 footer bytes (round-trip or clean reject)"},
        {"name": "corrupt_middle", "data": corrupt_mid, "allow_reject": True,
         "desc": "corrupt .pod5 middle bytes (round-trip or clean reject)"},
    ]
    return cases


def _bam_ref_header() -> bytes:
    return bam_header(
        b"@HD\tVN:1.6\tSO:coordinate\n@SQ\tSN:chr20\tLN:64444167\n",
        [(b"chr20", 64444167)],
    )


def bam_edge_cases() -> list[dict]:
    hdr = _bam_ref_header()
    empty_hdr = bam_header(b"", [])
    one = hdr + bam_record(0, 1000, 60, 0, -1, -1, 0, b"read1", [(8, 0)],
                           b"ACGTACGT", qual=bytes([30] * 8))
    unmapped = hdr + bam_record(-1, -1, 0, 4, -1, -1, 0, b"unmapped1", [], b"ACGTN",
                                qual=None)
    aux = hdr + bam_record(
        0, 2000, 60, 0, -1, -1, 0, b"aux1", [(12, 0)], b"ACGTACGTACGT",
        qual=bytes([40] * 12),
        aux=(aux_i(b"NM", 1) + aux_i(b"AS", 12) + aux_i(b"XS", 5) +
             aux_z(b"MD", b"4A7") + aux_z(b"RG", b"rg1") +
             aux_z(b"SA", b"chr20,3000,+,12M,60,0;") +
             aux_b(b"XB", b"C", [1, 2, 3, 255]) + aux_h(b"XH", b"1AE301") +
             aux_f(b"Xf", 1.5) + aux_a(b"XA", b"X")),
    )
    multi = hdr + b"".join([
        bam_record(0, 100, 60, 0, -1, -1, 0, b"m1", [(50, 0)], b"ACGT" * 12 + b"AC",
                   qual=bytes([35] * 50)),
        bam_record(-1, -1, 0, 4, -1, -1, 0, b"u1", [], b"ACGTN", qual=None),
        bam_record(0, 200, 20, 0x100, 0, 200, 0, b"s1", [(30, 4), (20, 0)],
                   b"ACGT" * 12 + b"AC", qual=bytes([20] * 50)),
        bam_record(0, 300, 30, 0x800, 0, 300, 0, b"sup1",
                   [(10, 5), (25, 0), (2, 1), (3, 2), (5, 3), (23, 0)],
                   b"ACGT" * 12 + b"AC", qual=bytes([25] * 50)),
        bam_record(0, 400, 60, 0x400, -1, -1, 0, b"dup1", [(8, 0)], b"ACGTACGT",
                   qual=bytes([30] * 8)),
        bam_record(0, 500, 60, 0, -1, -1, 0, b"eqx", [(4, 7), (4, 8)], b"ACGTACGT",
                   qual=bytes([30] * 8)),
    ])
    long_read = hdr + bam_record(0, 1000, 60, 0, -1, -1, 0, b"long100k", [(100_000, 0)],
                                 b"ACGT" * 25000, qual=bytes([30]) * 100_000)
    zero_seq = hdr + bam_record(-1, -1, 0, 4, -1, -1, 0, b"zero", [], b"", qual=b"")
    truncated = one[:len(one) // 2]
    bad_magic = b"BAM\x02" + one[4:]
    trunc_rec = one[:-5]
    huge_bs = hdr + struct.pack("<i", 0x7FFFFFFF) + b"\x00" * 32
    bgzf_one = bgzf_compress(one)
    bgzf_hdr = bgzf_compress(hdr)
    bgzf_trunc = bgzf_one[:len(bgzf_one) // 2]
    bgzf_corrupt_b = bytearray(bgzf_one)
    bgzf_corrupt_b[len(bgzf_corrupt_b) // 2] ^= 0xFF
    bgzf_corrupt = bytes(bgzf_corrupt_b)
    cases = [
        {"name": "empty_input", "data": b"", "allow_reject": True,
         "desc": "0-byte input (round-trip or clean reject)"},
        {"name": "minimal_empty_header", "data": empty_hdr, "allow_reject": False,
         "desc": "valid BAM: empty header, 0 references, 0 records"},
        {"name": "header_only", "data": hdr, "allow_reject": False,
         "desc": "valid BAM: header with chr20, 0 records"},
        {"name": "one_record", "data": one, "allow_reject": False,
         "desc": "valid BAM: 1 mapped read, 8 bases"},
        {"name": "unmapped_read", "data": unmapped, "allow_reject": False,
         "desc": "valid BAM: unmapped read (flag 4, refID=-1, pos=-1, qual 0xFF)"},
        {"name": "aux_tags", "data": aux, "allow_reject": False,
         "desc": "valid BAM: read with NM/AS/XS/MD/RG/SA/B:C/H/f/A aux tags"},
        {"name": "multi_record", "data": multi, "allow_reject": False,
         "desc": "valid BAM: mapped/unmapped/secondary/supplementary/duplicate/=X reads"},
        {"name": "long_read_100k", "data": long_read, "allow_reject": False,
         "desc": "valid BAM: 1 read, 100,000 bases"},
        {"name": "zero_seq_read", "data": zero_seq, "allow_reject": False,
         "desc": "valid BAM: unmapped read with l_seq=0"},
        {"name": "truncated_bam", "data": truncated, "allow_reject": True,
         "desc": "truncated BAM record (round-trip or clean reject)"},
        {"name": "bad_magic", "data": bad_magic, "allow_reject": True,
         "desc": "corrupt BAM magic (round-trip or clean reject)"},
        {"name": "truncated_record", "data": trunc_rec, "allow_reject": True,
         "desc": "BAM record cut short (round-trip or clean reject)"},
        {"name": "huge_block_size", "data": huge_bs, "allow_reject": True,
         "desc": "BAM record block_size=0x7FFFFFFF (round-trip or clean reject)"},
        {"name": "bgzf_one_record", "data": bgzf_one, "allow_reject": False, "expect": one,
         "desc": "BGZF-compressed BAM with 1 record (decodes to uncompressed BAM)"},
        {"name": "bgzf_header_only", "data": bgzf_hdr, "allow_reject": False, "expect": hdr,
         "desc": "BGZF-compressed header-only BAM (decodes to uncompressed BAM)"},
        {"name": "bgzf_truncated", "data": bgzf_trunc, "allow_reject": True, "expect": one,
         "desc": "truncated BGZF BAM (round-trip or clean reject)"},
        {"name": "bgzf_corrupt", "data": bgzf_corrupt, "allow_reject": True, "expect": one,
         "desc": "corrupt BGZF BAM payload (round-trip or clean reject)"},
    ]
    return cases


def _ref_seq(n: int, seed: int = 7) -> bytes:
    import random
    rng = random.Random(seed)
    table = bytes(b"ACGT"[b & 3] for b in range(256))
    return rng.randbytes(n).translate(table)


def _fasta_wrap(name: bytes, seq: bytes, width: int = 60, eol: bytes = b"\n") -> bytes:
    out = bytearray(b">" + name + eol)
    for i in range(0, len(seq), width):
        out += seq[i:i + width] + eol
    return bytes(out)


def _revcomp(seq: bytes) -> bytes:
    return seq.translate(bytes.maketrans(b"ACGTacgt", b"TGCAtgca"))[::-1]


def ref_edge_cases() -> list[dict]:
    ref_seq = _ref_seq(4000, 7)
    ref_fa = _fasta_wrap(b"chr20", ref_seq)
    read150 = ref_seq[100:250]
    read150_snp = bytearray(read150)
    read150_snp[50] = ord("A") if read150_snp[50] != ord("A") else ord("C")
    read150_snp = bytes(read150_snp)
    lower_ref = ref_seq[:1000].lower() + b"N" * 50 + ref_seq[1050:2000]
    lower_fa = _fasta_wrap(b"chr20", lower_ref)
    short_ref = ref_seq[:100]
    short_fa = _fasta_wrap(b"chr20", short_ref)
    long_ref = _ref_seq(262_144, 11)
    long_fa = _fasta_wrap(b"chr20", long_ref)
    crlf_fa = _fasta_wrap(b"chr20", ref_seq[:1000], eol=b"\r\n")
    desc_fa = b">chr20 description here\n" + _fasta_wrap(b"x", ref_seq[:1000])[3:]
    mismatch_reads = fastq_record(b"mm1", _ref_seq(150, 99), b"I" * 150) + \
        fastq_record(b"mm2", _ref_seq(200, 123), b"I" * 200)
    cases = [
        {"name": "empty_input", "data": b"", "ref_data": ref_fa, "allow_reject": True,
         "desc": "0-byte FASTQ with valid reference (round-trip or clean reject)"},
        {"name": "one_record_match", "data": fastq_record(b"r1", read150, b"I" * 150),
         "ref_data": ref_fa, "allow_reject": False,
         "desc": "1 read matching the reference (150 bases)"},
        {"name": "one_base", "data": fastq_record(b"r1", b"A", b"I"),
         "ref_data": ref_fa, "allow_reject": False, "desc": "1 record, 1 base"},
        {"name": "ref_mismatch", "data": mismatch_reads, "ref_data": ref_fa,
         "allow_reject": False, "desc": "reads unrelated to the reference (must round-trip)"},
        {"name": "empty_ref", "data": fastq_record(b"r1", read150, b"I" * 150),
         "ref_data": b"", "allow_reject": True,
         "desc": "empty reference (round-trip or clean reject)"},
        {"name": "ref_header_only", "data": fastq_record(b"r1", read150, b"I" * 150),
         "ref_data": b">chr20\n", "allow_reject": True,
         "desc": "reference with header but no sequence (round-trip or clean reject)"},
        {"name": "ref_lowercase_n", "data": fastq_record(b"r1", lower_ref[100:250], b"I" * 150),
         "ref_data": lower_fa, "allow_reject": False,
         "desc": "reference with lowercase bases and an N run"},
        {"name": "ref_shorter_than_read", "data": fastq_record(b"r1", short_ref + _ref_seq(400, 5), b"I" * 500),
         "ref_data": short_fa, "allow_reject": False,
         "desc": "read longer than the 100-base reference"},
        {"name": "ref_crlf", "data": fastq_record(b"r1", read150, b"I" * 150),
         "ref_data": crlf_fa, "allow_reject": False, "desc": "reference with CRLF line endings"},
        {"name": "ref_with_description", "data": fastq_record(b"r1", ref_seq[100:250], b"I" * 150),
         "ref_data": desc_fa, "allow_reject": False,
         "desc": "reference header with description text"},
        {"name": "reverse_complement", "data": fastq_record(b"rc1", _revcomp(read150), b"I" * 150),
         "ref_data": ref_fa, "allow_reject": False,
         "desc": "read is the reverse complement of a reference slice"},
        {"name": "reads_with_n_lowercase", "data": fastq_record(
            b"nl1", b"acgt" + b"N" * 20 + read150[24:], b"I" * 150),
         "ref_data": ref_fa, "allow_reject": False,
         "desc": "read with lowercase bases and N run"},
        {"name": "multi_record", "data": (
            fastq_record(b"r1", read150, b"I" * 150)
            + fastq_record(b"r2", read150_snp, b"I" * 150)
            + fastq_record(b"r3", _revcomp(ref_seq[500:650]), b"I" * 150)
        ), "ref_data": ref_fa, "allow_reject": False,
         "desc": "3 reads: exact match, 1 SNP, reverse complement"},
        {"name": "crlf_fastq", "data": fastq_record(b"r1", read150, b"I" * 150, eol=b"\r\n"),
         "ref_data": ref_fa, "allow_reject": False, "desc": "CRLF FASTQ line endings"},
        {"name": "missing_trailing_newline", "data": fastq_record(
            b"r1", read150, b"I" * 150, trailing=False),
         "ref_data": ref_fa, "allow_reject": False,
         "desc": "no newline after final quality line"},
        {"name": "long_read_256k", "data": fastq_record(b"r1", long_ref, b"I" * len(long_ref)),
         "ref_data": long_fa, "allow_reject": False,
         "desc": "1 read of 262,144 bases matching a 262,144-base reference"},
    ]
    return cases


def vcf_edge_cases() -> list[dict]:
    hdr = (b"##fileformat=VCFv4.2\n"
           b"##contig=<ID=chr20,length=64444167>\n"
           b"#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\tS1\n")
    rec1 = b"chr20\t100\t.\tA\tG\t50\tPASS\tDP=10\tGT:GQ\t0/1:40\n"
    rec2 = b"chr20\t200\trs1\tACGT\tA\t60\tPASS\tDP=20;AF=0.5\tGT:GQ:DP\t1/1:60:20\n"
    rec3 = b"chr20\t300\t.\tT\t<DEL>\t30\tq10\tSVTYPE=DEL;END=400\tGT\t0/1\n"
    one = hdr + rec1
    multi = hdr + rec1 + rec2 + rec3
    two_samples = (b"##fileformat=VCFv4.2\n"
                   b"#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\tS1\tS2\n"
                   b"chr20\t100\t.\tA\tG\t50\tPASS\tDP=10\tGT:GQ\t0/1:40\t1/1:50\n")
    long_info_64k = hdr + b"chr20\t100\t.\tA\tG\t50\tPASS\tANN=" + b"X" * 65535 + b"\tGT\t0/1\n"
    long_info_100k = hdr + b"chr20\t100\t.\tA\tG\t50\tPASS\tANN=" + b"X" * 100000 + b"\tGT\t0/1\n"
    long_id_70k = hdr + b"chr20\t100\t" + b"I" * 70000 + b"\tA\tG\t50\tPASS\tDP=1\tGT\t0/1\n"
    long_sample_70k = hdr + b"chr20\t100\t.\tA\tG\t50\tPASS\tDP=1\tGT\t" + b"0/1" * 23334 + b"\n"
    bgzf_one = bgzf_compress(one)
    bgzf_trunc = bgzf_one[:len(bgzf_one) // 2]
    bgzf_corrupt_b = bytearray(bgzf_one)
    bgzf_corrupt_b[len(bgzf_corrupt_b) // 2] ^= 0xFF
    bgzf_corrupt = bytes(bgzf_corrupt_b)
    return [
        {"name": "empty_input", "data": b"", "allow_reject": True,
         "desc": "0-byte input (round-trip or clean reject)"},
        {"name": "header_only", "data": hdr, "allow_reject": False,
         "desc": "valid VCF header, 0 records"},
        {"name": "one_record", "data": one, "allow_reject": False,
         "desc": "valid VCF: 1 SNV record with FORMAT/GT:GQ"},
        {"name": "multi_record", "data": multi, "allow_reject": False,
         "desc": "valid VCF: SNV + indel + symbolic <DEL> records"},
        {"name": "no_header", "data": rec1 + rec2, "allow_reject": False,
         "desc": "records without ##/#CHROM header"},
        {"name": "crlf", "data": (hdr + rec1 + rec2).replace(b"\n", b"\r\n"),
         "allow_reject": False, "desc": "CRLF line endings"},
        {"name": "no_final_newline", "data": one[:-1], "allow_reject": False,
         "desc": "last record without trailing newline"},
        {"name": "long_info_64k", "data": long_info_64k, "allow_reject": False,
         "desc": "INFO value of 65,535 bytes (u16 boundary)"},
        {"name": "long_info_100k", "data": long_info_100k, "allow_reject": False,
         "desc": "INFO value of 100,000 bytes (>64 KB)"},
        {"name": "long_id_70k", "data": long_id_70k, "allow_reject": False,
         "desc": "ID field of 70,000 bytes (>64 KB)"},
        {"name": "long_sample_70k", "data": long_sample_70k, "allow_reject": False,
         "desc": "sample value of 70,002 bytes (>64 KB)"},
        {"name": "lowercase_bases", "data": hdr + b"chr20\t100\t.\ta\tg\t50\tPASS\tDP=1\tGT\t0/1\n",
         "allow_reject": False, "desc": "lowercase REF/ALT bases"},
        {"name": "symbolic_alt", "data": hdr + rec3, "allow_reject": False,
         "desc": "symbolic ALT <DEL> with SVTYPE/END INFO"},
        {"name": "two_samples", "data": two_samples, "allow_reject": False,
         "desc": "2 sample columns with GT:GQ"},
        {"name": "truncated_record", "data": hdr + rec1 + b"chr20\t200\trs1\tAC",
         "allow_reject": True, "desc": "truncated final record line (round-trip or clean reject)"},
        {"name": "binary_garbage", "data": bytes(range(256)) * 4, "allow_reject": True,
         "desc": "binary garbage (round-trip or clean reject)"},
        {"name": "bgzf_one_record", "data": bgzf_one, "allow_reject": False, "expect": one,
         "desc": "BGZF-compressed VCF with 1 record (decodes to raw VCF text)"},
        {"name": "bgzf_truncated", "data": bgzf_trunc, "allow_reject": True, "expect": one,
         "desc": "truncated BGZF VCF (round-trip or clean reject)"},
        {"name": "bgzf_corrupt", "data": bgzf_corrupt, "allow_reject": True, "expect": one,
         "desc": "corrupt BGZF VCF payload (round-trip or clean reject)"},
    ]


def table_edge_cases() -> list[dict]:
    T_STRING, T_INT64, T_DOUBLE, T_BOOL, T_BINARY = 0, 1, 2, 3, 4
    one_row = pqt0_build(1, [("name", T_STRING, _pqt_str_col([b"r1"])),
                             ("seq", T_STRING, _pqt_str_col([b"ACGT"]))])
    zero_rows = pqt0_build(0, [("name", T_STRING, b""), ("pos", T_INT64, b"")])
    mixed = pqt0_build(4, [
        ("name", T_STRING, _pqt_str_col([b"a", b"bb", b"ccc", b"dddd"])),
        ("pos", T_INT64, b"".join(struct.pack("<q", v) for v in (1, -2, 3, 2 ** 40))),
        ("val", T_DOUBLE, b"".join(struct.pack("<d", v) for v in (1.5, -0.0, 1e300, float("nan")))),
        ("flag", T_BOOL, bytes([1, 0, 1, 1])),
    ])
    binary = pqt0_build(2, [("blob", T_BINARY, _pqt_str_col([b"\x00\x01\xff", b"xyz"]))])
    many = pqt0_build(1000, [
        ("name", T_STRING, _pqt_str_col([f"r{i}".encode() for i in range(1000)])),
        ("pos", T_INT64, b"".join(struct.pack("<q", i) for i in range(1000))),
    ])
    long_str = pqt0_build(1, [("name", T_STRING, _pqt_str_col([b"x" * 100000]))])
    zero_cols = pqt0_build(0, [])
    bad_magic = b"PQT1" + one_row[4:]
    truncated = pqt0_build(2, [("name", T_STRING, _pqt_str_col([b"abc", b"def"]))])[:-3]
    trailing = one_row + b"GARBAGE"
    return [
        {"name": "empty_input", "data": b"", "allow_reject": True,
         "desc": "0-byte input (round-trip or clean reject)"},
        {"name": "zero_rows", "data": zero_rows, "allow_reject": False,
         "desc": "valid PQT0: 2 columns, 0 rows"},
        {"name": "one_row", "data": one_row, "allow_reject": False,
         "desc": "valid PQT0: 1 row, 2 string columns"},
        {"name": "mixed_types", "data": mixed, "allow_reject": False,
         "desc": "valid PQT0: string/int64/double(NaN,-0.0,1e300)/bool columns"},
        {"name": "binary_col", "data": binary, "allow_reject": False,
         "desc": "valid PQT0: binary column with NUL/0xFF bytes"},
        {"name": "many_rows", "data": many, "allow_reject": False,
         "desc": "valid PQT0: 1000 rows, string + int64 columns"},
        {"name": "long_string_100k", "data": long_str, "allow_reject": False,
         "desc": "valid PQT0: 1 row with a 100,000-byte string"},
        {"name": "zero_cols", "data": zero_cols, "allow_reject": False,
         "desc": "valid PQT0: 0 rows, 0 columns"},
        {"name": "bad_magic", "data": bad_magic, "allow_reject": True,
         "desc": "corrupt PQT0 magic (round-trip or clean reject)"},
        {"name": "truncated", "data": truncated, "allow_reject": True,
         "desc": "truncated PQT0 payload (round-trip or clean reject)"},
        {"name": "trailing_garbage", "data": trailing, "allow_reject": True,
         "desc": "PQT0 with trailing bytes (round-trip or clean reject)"},
    ]


def bed_edge_cases() -> list[dict]:
    one = b"chr1\t10\t20\n"
    bed6 = b"chr1\t10\t20\tfeat1\t100\t+\nchr1\t30\t40\tfeat2\t200\t-\n"
    bed12 = (b"chr1\t10\t100\tgene1\t500\t+\t10\t100\t0\t2\t20,30\t0,60\n")
    bed18 = (b"chr1\t10\t100\tgene1\t500\t+\t10\t100\t0\t2\t20,30\t0,60\t"
             b"1\t2\t3\t4\t5\t6\n")
    gz = gzip.compress(one + bed6)
    bgzf = bgzf_compress(one + bed6)
    return [
        {"name": "empty_input", "data": b"", "allow_reject": True,
         "desc": "0-byte input (round-trip or clean reject)"},
        {"name": "header_only", "data": b"track name=x\n#comment\n", "allow_reject": True,
         "desc": "header/comment-only BED (round-trip or clean reject)"},
        {"name": "bed3", "data": one, "allow_reject": False, "desc": "valid BED3 line"},
        {"name": "bed6", "data": bed6, "allow_reject": False, "desc": "valid BED6 lines"},
        {"name": "bed12", "data": bed12, "allow_reject": False, "desc": "valid BED12 line"},
        {"name": "bed18", "data": bed18, "allow_reject": False, "desc": "valid BED18 line"},
        {"name": "crlf", "data": one.replace(b"\n", b"\r\n"), "allow_reject": False,
         "desc": "CRLF line endings"},
        {"name": "no_final_newline", "data": one[:-1], "allow_reject": False,
         "desc": "last line without trailing newline"},
        {"name": "malformed_fields", "data": b"chr1\tabc\t20\n", "allow_reject": True,
         "desc": "non-integer start field (round-trip or clean reject)"},
        {"name": "binary_garbage", "data": bytes(range(256)) * 4, "allow_reject": True,
         "desc": "binary garbage (round-trip or clean reject)"},
        {"name": "gzip_bed", "data": gz, "allow_reject": False, "expect": one + bed6,
         "desc": "gzip-compressed BED (decodes to plain BED)"},
        {"name": "bgzf_bed", "data": bgzf, "allow_reject": False, "expect": one + bed6,
         "desc": "BGZF-compressed BED (decodes to plain BED)"},
    ]


def cram_edge_cases() -> list[dict]:
    ref_seq = _ref_seq(200_000, 7)
    ref = _fasta_wrap(b"chr1", ref_seq)
    hdr = bam_header(b"@HD\tVN:1.6\tSO:coordinate\n@SQ\tSN:chr1\tLN:200000\n",
                     [(b"chr1", 200_000)])
    empty_hdr = bam_header(b"", [])
    one = hdr + bam_record(0, 1000, 60, 0, -1, -1, 0, b"read1", [(8, 0)],
                           b"ACGTACGT", qual=bytes([30] * 8))
    unmapped = hdr + bam_record(-1, -1, 0, 4, -1, -1, 0, b"unmapped1", [], b"ACGTN",
                                qual=None)
    aux = hdr + bam_record(
        0, 2000, 60, 0, -1, -1, 0, b"aux1", [(12, 0)], b"ACGTACGTACGT",
        qual=bytes([40] * 12),
        aux=(aux_i(b"NM", 1) + aux_i(b"AS", 12) + aux_z(b"MD", b"4A7") +
             aux_z(b"RG", b"rg1") + aux_b(b"XB", b"C", [1, 2, 3, 255]) +
             aux_f(b"Xf", 1.5) + aux_a(b"XA", b"X")),
    )
    multi = hdr + b"".join([
        bam_record(0, 100, 60, 0, -1, -1, 0, b"m1", [(50, 0)], b"ACGT" * 12 + b"AC",
                   qual=bytes([35] * 50)),
        bam_record(-1, -1, 0, 4, -1, -1, 0, b"u1", [], b"ACGTN", qual=None),
        bam_record(0, 200, 20, 0x100, 0, 200, 0, b"s1", [(30, 4), (20, 0)],
                   b"ACGT" * 12 + b"AC", qual=bytes([20] * 50)),
        bam_record(0, 300, 30, 0x800, 0, 300, 0, b"sup1",
                   [(10, 5), (25, 0), (2, 1), (3, 2), (5, 3), (23, 0)],
                   b"ACGT" * 12 + b"AC", qual=bytes([25] * 50)),
        bam_record(0, 400, 60, 0x400, -1, -1, 0, b"dup1", [(8, 0)], b"ACGTACGT",
                   qual=bytes([30] * 8)),
    ])
    long_read = hdr + bam_record(0, 1000, 60, 0, -1, -1, 0, b"long100k", [(100_000, 0)],
                                 b"ACGT" * 25000, qual=bytes([30]) * 100_000)
    zero_seq = hdr + bam_record(-1, -1, 0, 4, -1, -1, 0, b"zero", [], b"", qual=b"")
    bgzf_one = bgzf_compress(one)
    bgzf_hdr = bgzf_compress(hdr)
    bgzf_trunc = bgzf_one[:len(bgzf_one) // 2]
    bgzf_corrupt_b = bytearray(bgzf_one)
    bgzf_corrupt_b[len(bgzf_corrupt_b) // 2] ^= 0xFF
    bgzf_corrupt = bytes(bgzf_corrupt_b)
    raw_cases = [
        ("empty_input", b"", True, "0-byte input (round-trip or clean reject)"),
        ("minimal_empty_header", empty_hdr, False, "valid BAM: empty header, 0 refs, 0 records"),
        ("header_only", hdr, False, "valid BAM: header with chr1, 0 records"),
        ("one_record", one, False, "valid BAM: 1 mapped read, 8 bases"),
        ("unmapped_read", unmapped, False, "valid BAM: unmapped read"),
        ("aux_tags", aux, False, "valid BAM: read with aux tags"),
        ("multi_record", multi, False, "valid BAM: mapped/unmapped/secondary/supplementary/duplicate reads"),
        ("long_read_100k", long_read, False, "valid BAM: 1 read, 100,000 bases"),
        ("zero_seq_read", zero_seq, False, "valid BAM: unmapped read with l_seq=0"),
        ("truncated_bam", one[:len(one) // 2], True, "truncated BAM record (round-trip or clean reject)"),
        ("bad_magic", b"BAM\x02" + one[4:], True, "corrupt BAM magic (round-trip or clean reject)"),
        ("truncated_record", one[:-5], True, "BAM record cut short (round-trip or clean reject)"),
        ("huge_block_size", hdr + struct.pack("<i", 0x7FFFFFFF) + b"\x00" * 32, True,
         "BAM record block_size=0x7FFFFFFF (round-trip or clean reject)"),
        ("bgzf_one_record", bgzf_one, False, "BGZF-compressed BAM with 1 record"),
        ("bgzf_header_only", bgzf_hdr, False, "BGZF-compressed header-only BAM"),
        ("bgzf_truncated", bgzf_trunc, True, "truncated BGZF BAM (round-trip or clean reject)"),
        ("bgzf_corrupt", bgzf_corrupt, True, "corrupt BGZF BAM payload (round-trip or clean reject)"),
    ]
    cases = []
    for name, data, allow_reject, desc in raw_cases:
        sam = samtools_sam(data, ref)
        if sam is None:
            allow_reject = True
        cases.append({"name": name, "data": data, "allow_reject": allow_reject,
                      "expect": sam, "ref_data": ref, "desc": desc})
    return cases


def fastq_nn_edge_cases() -> list[dict]:
    def rec(uid=b"00000000-0000-0000-0000-000000000001", seq=b"ACGT" * 16,
            qual=bytes([40] * 64), plus=b"+", eol=b"\n"):
        return b"@" + uid + b" runid=x" + eol + seq + eol + plus + eol + qual + eol
    one = rec()
    multi = rec() + rec(b"00000000-0000-0000-0000-000000000002")
    return [
        {"name": "empty_input", "data": b"", "allow_reject": True,
         "desc": "0-byte input (round-trip or clean reject)"},
        {"name": "one_read", "data": one, "allow_reject": False,
         "desc": "valid UUID FASTQ: 1 read, 64 bases"},
        {"name": "multi_read", "data": multi, "allow_reject": False,
         "desc": "valid UUID FASTQ: 2 reads"},
        {"name": "qual_low", "data": rec(qual=bytes([35] * 64)), "allow_reject": False,
         "desc": "valid UUID FASTQ: quality byte 35 (model alphabet low)"},
        {"name": "qual_high", "data": rec(qual=bytes([74] * 64)), "allow_reject": False,
         "desc": "valid UUID FASTQ: quality byte 74 (model alphabet high)"},
        {"name": "non_uuid_header", "data": b"@read1 runid=x\n" + b"ACGT" * 16 + b"\n+\n" + bytes([40] * 64) + b"\n",
         "allow_reject": True, "desc": "non-UUID read header (round-trip or clean reject)"},
        {"name": "uppercase_uuid", "data": rec(uid=b"00000000-0000-0000-0000-00000000000A"),
         "allow_reject": True, "desc": "uppercase hex UUID (round-trip or clean reject)"},
        {"name": "plus_text", "data": rec(plus=b"+read1"), "allow_reject": True,
         "desc": "plus line with text (round-trip or clean reject)"},
        {"name": "qual_outside_alphabet", "data": rec(qual=bytes([33] * 64)),
         "allow_reject": True, "desc": "quality byte 33 outside model alphabet (round-trip or clean reject)"},
        {"name": "crlf", "data": rec(eol=b"\r\n"), "allow_reject": True,
         "desc": "CRLF line endings (round-trip or clean reject)"},
        {"name": "gzip_input", "data": gzip.compress(one), "allow_reject": True,
         "desc": "gzip FASTQ input (round-trip or clean reject)"},
        {"name": "truncated", "data": one[:len(one) // 2], "allow_reject": True,
         "desc": "truncated FASTQ (round-trip or clean reject)"},
        {"name": "binary_garbage", "data": bytes(range(256)) * 4, "allow_reject": True,
         "desc": "binary garbage (round-trip or clean reject)"},
    ]


def fast5_edge_cases() -> list[dict]:
    base = (Path(__file__).resolve().parent.parent / "tests/fixtures/fast5/ssm1.fast5").read_bytes()
    return [
        {"name": "base_fast5", "data": base, "allow_reject": False,
         "desc": "valid FAST5 fixture (ssm1.fast5, 265,252 B)"},
        {"name": "empty_input", "data": b"", "allow_reject": True,
         "desc": "0-byte input (round-trip or clean reject)"},
        {"name": "truncated_half", "data": base[:len(base) // 2], "allow_reject": True,
         "desc": "truncated FAST5 (round-trip or clean reject)"},
        {"name": "bad_magic", "data": b"XXXX" + base[4:], "allow_reject": True,
         "desc": "corrupt HDF5 magic (round-trip or clean reject)"},
        {"name": "trailing_garbage", "data": base + b"GARBAGE", "allow_reject": True,
         "desc": "FAST5 with trailing bytes (round-trip or clean reject)"},
        {"name": "flip_first_byte", "data": bytes([base[0] ^ 1]) + base[1:], "allow_reject": True,
         "desc": "bit flip in HDF5 magic (round-trip or clean reject)"},
    ]


def slow5_edge_cases() -> list[dict]:
    base = (Path(__file__).resolve().parent.parent / "tests/fixtures/slow5/exp_1_lossless.slow5").read_bytes()
    return [
        {"name": "base_slow5", "data": base, "allow_reject": False,
         "desc": "valid SLOW5 fixture (exp_1_lossless.slow5, 240,153 B)"},
        {"name": "empty_input", "data": b"", "allow_reject": True,
         "desc": "0-byte input (round-trip or clean reject)"},
        {"name": "truncated_half", "data": base[:len(base) // 2], "allow_reject": True,
         "desc": "truncated SLOW5 (round-trip or clean reject)"},
        {"name": "bad_magic", "data": b"XXXX" + base[4:], "allow_reject": True,
         "desc": "corrupt SLOW5 header (round-trip or clean reject)"},
        {"name": "trailing_garbage", "data": base + b"GARBAGE", "allow_reject": True,
         "desc": "SLOW5 with trailing bytes (round-trip or clean reject)"},
        {"name": "flip_first_byte", "data": bytes([base[0] ^ 1]) + base[1:], "allow_reject": True,
         "desc": "bit flip in SLOW5 header (round-trip or clean reject)"},
    ]


def edge_cases_for(kind: str) -> list[dict]:
    if kind == "signal":
        return signal_edge_cases()
    if kind == "fastq":
        return fastq_edge_cases()
    if kind == "pod5":
        return pod5_edge_cases()
    if kind == "bam":
        return bam_edge_cases()
    if kind == "vcf":
        return vcf_edge_cases()
    if kind == "table":
        return table_edge_cases()
    if kind == "ref":
        return ref_edge_cases()
    if kind == "bed":
        return bed_edge_cases()
    if kind == "cram":
        return cram_edge_cases()
    if kind == "fastq_nn":
        return fastq_nn_edge_cases()
    if kind == "fast5":
        return fast5_edge_cases()
    if kind == "slow5":
        return slow5_edge_cases()
    raise ValueError(f"unknown kind {kind!r}")


# ---------------------------------------------------------------------------
# experiment discovery / adapters
# ---------------------------------------------------------------------------

def detect_kind(exp_dir: Path) -> str | None:
    name = exp_dir.name.lower()
    if "pod5" in name:
        return "pod5"
    if "vcf" in name:
        return "vcf"
    if "table" in name or "parquet" in name or "pqtz" in name:
        return "table"
    if (name.startswith("bam") or "-bam" in name or "bam-" in name or name.endswith("bam")
            or name.startswith("sam") or "-sam" in name or name.endswith("sam")):
        return "bam"
    if "fastq" in name or name.startswith("fq") or "-fq" in name or name.endswith("fq"):
        if "ref" in name:
            return "ref"
        return "fastq"
    if "signal" in name or name.startswith("sig") or "-sig" in name or name.endswith("sig"):
        return "signal"
    # fall back to source hints
    hints = {"signal": 0, "fastq": 0, "pod5": 0, "bam": 0, "vcf": 0, "table": 0, "ref": 0}
    for p in exp_dir.rglob("*.blood"):
        if any(part in EXCLUDED_DIRS for part in p.parts):
            continue
        try:
            txt = p.read_text(errors="replace").lower()
        except OSError:
            continue
        if "ontr" in txt or "int16" in txt or "sample" in txt:
            hints["signal"] += 1
        if "fastq" in txt or "quality" in txt or "base" in txt:
            hints["fastq"] += 1
        if "pod5" in txt:
            hints["pod5"] += 1
        if "bam" in txt or "bgzf" in txt:
            hints["bam"] += 1
        if "vcf" in txt:
            hints["vcf"] += 1
        if "pqt0" in txt or "pqtz" in txt or "parquet" in txt:
            hints["table"] += 1
        if "--ref" in txt or "reference" in txt:
            hints["ref"] += 1
    best = max(hints, key=lambda k: hints[k])
    if hints[best] > 0 and list(hints.values()).count(hints[best]) == 1:
        return best
    return None


def load_manifest(exp_dir: Path) -> dict:
    for name in ("conformance.json", "bench.json"):
        p = exp_dir / name
        if p.is_file():
            try:
                data = json.loads(p.read_text())
            except (OSError, json.JSONDecodeError) as e:
                return {"_error": f"bad {name}: {e}"}
            if not isinstance(data, dict):
                return {"_error": f"{name}: not a JSON object"}
            data["_file"] = name
            return data
    return {}


def discover_benches(exp_dir: Path) -> list[Path]:
    cands: list[tuple[int, Path]] = []
    seen: set[Path] = set()
    exp_norm = re.sub(r"[^a-z0-9]", "", exp_dir.name.lower())
    is_codec_exp = (
        exp_dir.name.lower().startswith(("sig", "fq"))
        or "signal" in exp_dir.name.lower()
        or "fastq" in exp_dir.name.lower()
    )

    def name_matches(p: Path) -> bool:
        nm = p.name.lower()
        if "bench" in nm:
            return True
        if is_codec_exp:
            pn = re.sub(r"[^a-z0-9]", "", nm)
            if pn and (pn == exp_norm or pn.startswith(exp_norm)
                       or (len(pn) >= 3 and exp_norm.startswith(pn))):
                return True
        return False

    def consider(p: Path, base_rank: int):
        if p in seen:
            return
        if not is_executable_file(p):
            return
        if p.name.startswith("."):
            return
        if p.suffix.lower() in EXCLUDED_SUFFIXES:
            return
        seen.add(p)
        rank = base_rank
        nm = p.name.lower()
        if nm == "bench" or nm.startswith("bench-") or nm.startswith("bench_"):
            rank -= 10
        elif "bench" in nm:
            rank -= 5
        elif is_codec_exp:
            rank -= 3
        cands.append((rank, p))

    # bench/ directory (any executable inside)
    bdir = exp_dir / "bench"
    if bdir.is_file():
        consider(bdir, 0)
    elif bdir.is_dir():
        for p in sorted(bdir.iterdir()):
            consider(p, 0)
    # build/, bin/, top-level: bench-named or experiment-named executables
    for sub, base_rank in (("build", 5), ("bin", 5), (".", 5)):
        d = exp_dir / sub
        if sub == ".":
            entries = sorted(exp_dir.iterdir())
        elif d.is_dir():
            entries = sorted(d.iterdir())
        else:
            continue
        for p in entries:
            if p.is_file() and name_matches(p):
                consider(p, base_rank)
    cands.sort(key=lambda t: (t[0], str(t[1])))
    return [p for _, p in cands]


def _fn_arity(line: str) -> int | None:
    start = line.find("(")
    if start < 0:
        return None
    depth = 0
    end = -1
    for i in range(start, len(line)):
        ch = line[i]
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
            if depth == 0:
                end = i
                break
    if end < 0:
        return None
    inner = line[start + 1:end].strip()
    if not inner:
        return 0
    depth = 0
    count = 1
    for ch in inner:
        if ch in "([{<":
            depth += 1
        elif ch in ")]}>":
            depth -= 1
        elif ch == "," and depth == 0:
            count += 1
    return count


def _fn_signature(lines: list[str], start: int) -> str:
    """Join lines from a `pub fn` declaration up to the opening brace."""
    parts: list[str] = []
    for j in range(start, min(len(lines), start + 6)):
        parts.append(lines[j])
        if "{" in lines[j]:
            break
    return " ".join(parts)


def _fn_needs(sig: str) -> list[str]:
    """Extract the service names from a `needs { A, B }` clause."""
    m = re.search(r"\bneeds\s*\{([^}]*)\}", sig)
    if not m:
        return []
    return [x.strip() for x in m.group(1).split(",") if x.strip()]


def find_codec_pairs(exp_dir: Path) -> list[dict]:
    """Find free functions encode_into(raw, out) / decode_into(comp, raw_len, out)."""
    encs: list[dict] = []
    decs: list[dict] = []
    for p in sorted(exp_dir.rglob("*.blood")):
        rel = p.relative_to(exp_dir)
        if any(part in EXCLUDED_DIRS for part in rel.parts):
            continue
        try:
            text = p.read_text(errors="replace")
        except OSError:
            continue
        ns = None
        lines = text.splitlines()
        for i, line in enumerate(lines):
            m = re.match(r"^\s*namespace\s+([A-Za-z_][A-Za-z0-9_.]*)", line)
            if m:
                ns = m.group(1)
                continue
            m = re.match(r"^\s*pub\s+fn\s+encode_into\s*\(", line)
            if m and ns and _fn_arity(line) == 2:
                sig = _fn_signature(lines, i)
                encs.append({"ns": ns, "file": str(p), "rel": str(rel),
                             "fails": bool(re.search(r"\bfails\b", sig)),
                             "needs": _fn_needs(sig)})
            m = re.match(r"^\s*pub\s+fn\s+decode_into\s*\(", line)
            if m and ns and _fn_arity(line) == 3:
                sig = _fn_signature(lines, i)
                decs.append({"ns": ns, "file": str(p), "rel": str(rel),
                             "fails": bool(re.search(r"\bfails\b", sig)),
                             "needs": _fn_needs(sig)})
    pairs: list[dict] = []
    seen: set[str] = set()
    for e in encs:
        for d in decs:
            if e["ns"] != d["ns"] or e["ns"] in seen:
                continue
            seen.add(e["ns"])
            ns_l = e["ns"].lower()
            rel_l = (e["rel"] + " " + d["rel"]).lower()
            kind_hint = None
            if "pod5" in ns_l or "pod5" in rel_l:
                kind_hint = "pod5"
            elif "bam" in ns_l or "bam" in rel_l or "bgzf" in rel_l:
                kind_hint = "bam"
            elif "signal" in ns_l or "signal" in rel_l:
                kind_hint = "signal"
            elif "fastq" in ns_l or "fastq" in rel_l:
                kind_hint = "fastq"
            score = 0
            if kind_hint:
                score += 10
            if "codec" in ns_l:
                score += 2
            if ns_l.endswith(".codec"):
                score += 1
            pairs.append({"encode": e, "decode": d, "ns": e["ns"],
                          "kind_hint": kind_hint, "score": score})
    pairs.sort(key=lambda x: (-x["score"], x["ns"]))
    return pairs


def find_codec_functions(exp_dir: Path) -> dict | None:
    pairs = find_codec_pairs(exp_dir)
    return pairs[0] if pairs else None


def package_name(exp_dir: Path) -> str | None:
    p = exp_dir / "package.blood"
    if not p.is_file():
        return None
    try:
        text = p.read_text(errors="replace")
    except OSError:
        return None
    m = re.search(r'name\s*:\s*"([^"]+)"', text)
    return m.group(1) if m else None


def _copy_package_for_harness(exp_dir: Path, dest: Path) -> None:
    if dest.exists():
        shutil.rmtree(dest)
    dest.mkdir(parents=True, exist_ok=True)
    for item in exp_dir.iterdir():
        if item.name in EXCLUDED_DIRS and item.name != "third_party":
            continue
        if item.is_dir():
            if item.name in ("src", "ffi", "c", "include", "lib", "third_party"):
                shutil.copytree(item, dest / item.name)
            else:
                # copy small source dirs only (skip caches / artifacts)
                total = 0
                for f in item.rglob("*"):
                    if f.is_file():
                        total += f.stat().st_size
                        if total > 20_000_000:
                            break
                if total <= 20_000_000 and item.name not in ("bench", "build"):
                    shutil.copytree(item, dest / item.name)
        elif item.is_file():
            if item.suffix.lower() in (".o", ".out", ".ll", ".pyc"):
                continue
            if item.stat().st_size > 20_000_000:
                continue
            shutil.copy2(item, dest / item.name)


def _rewrite_manifest_for_harness(dest: Path) -> str:
    """Rewrite package.blood entry to the harness main; return src dir name."""
    p = dest / "package.blood"
    text = p.read_text()
    src_dir = "src"
    m = re.search(r'src\s*:\s*"([^"]+)"', text)
    if m:
        src_dir = m.group(1)
    # strip caps restrictions in the scratch copy; keep unloaded globs that
    # match files present in the copy so repo-only modules (e.g. lib/capi.blood)
    # stay out of the harness build, and drop globs for dirs not copied
    text = re.sub(r"\n\s*caps\s*:\s*\[[^\]]*\]", "", text)

    def _keep_unloaded(m: re.Match) -> str:
        globs = re.findall(r'"([^"]+)"', m.group(1))
        keep = [g for g in globs if (dest / g.split("*")[0].rstrip("/")).exists()]
        if not keep:
            return ""
        return "\n    unloaded: [" + ", ".join(f'"{g}"' for g in keep) + "]"

    text = re.sub(r"\n\s*unloaded\s*:\s*\[([^\]]*)\]", _keep_unloaded, text)
    if re.search(r'entry\s*:\s*"[^"]*"', text):
        text = re.sub(r'entry\s*:\s*"[^"]*"', 'entry: "conf_harness.bench.main"', text, count=1)
    else:
        idx = text.rfind("}")
        if idx < 0:
            raise ValueError("malformed package.blood (no closing brace)")
        text = text[:idx] + '    entry: "conf_harness.bench.main"\n' + text[idx:]
    p.write_text(text)
    return src_dir


HARNESS_TEMPLATE = """namespace conf_harness.bench

pub fn main() -> u8 needs {{ std.sys.Stdio, std.sys.Env }} fails {{ std.sys.IoError }} {{
    let args = std.os.args()
    if args.len() < 1 {{
        std.sys.Stdio.write_err_bytes("usage: bench encode|decode\\n")?
        return 2
    }}
    let cmd = args[0]
    let input = std.sys.Stdio.read_all_bytes(std.u64.MAX)?
    let out = std.bytes.Bytes.new()
    if cmd == "encode" {{
        let t0 = std.perf.now_ns()
        {ENC_CALL}
        let t1 = std.perf.now_ns()
        let hdr = std.bytes.Bytes.with_capacity(8)
        hdr.push_u64_le(input.len())
        std.sys.Stdio.write_out(hdr.view_of())?
        std.sys.Stdio.write_out(out.view_of())?
        let msg = std.text.join(["ontz-bench encode_ns=", std.text.show(t1 - t0), "\\n"], "")
        std.sys.Stdio.write_err_bytes(msg)?
        return 0
    }}
    if cmd == "decode" {{
        if input.len() < 8 {{
            std.sys.Stdio.write_err_bytes("decode: short input\\n")?
            return 1
        }}
        let r = std.bytes.Reader.new(input)
        let raw_len = r.u64_le() ?? 0
        let rem = r.remaining()
        let .Some(payload) = r.take(rem) else {{
            std.sys.Stdio.write_err_bytes("decode: truncated\\n")?
            return 1
        }}
        let t0 = std.perf.now_ns()
        {DEC_CALL}
        let t1 = std.perf.now_ns()
        std.sys.Stdio.write_out(out.view_of())?
        let msg = std.text.join(["ontz-bench decode_ns=", std.text.show(t1 - t0), "\\n"], "")
        std.sys.Stdio.write_err_bytes(msg)?
        return 0
    }}
    std.sys.Stdio.write_err_bytes("unknown command\\n")?
    2
}}
"""


def _source_stamp(exp_dir: Path) -> str:
    h = hashlib.sha256()
    for p in sorted(exp_dir.rglob("*")):
        rel = p.relative_to(exp_dir)
        if any(part in EXCLUDED_DIRS for part in rel.parts):
            continue
        if not p.is_file():
            continue
        if p.suffix.lower() in (".o", ".out", ".ll", ".pyc"):
            continue
        try:
            st = p.stat()
        except OSError:
            continue
        h.update(str(rel).encode())
        h.update(str(st.st_size).encode())
        h.update(str(int(st.st_mtime_ns)).encode())
    return h.hexdigest()[:16]


def build_blood_harness(exp_dir: Path, work_dir: Path, timeout: float = 300.0,
                        fns: dict | None = None, name: str | None = None) -> tuple[Path | None, str]:
    fns = fns or find_codec_functions(exp_dir)
    if not fns:
        return None, "no encode_into/decode_into found"
    stamp = _source_stamp(exp_dir) + ":" + fns["encode"]["ns"] + ":" + fns["decode"]["ns"]
    hdir = work_dir / "harness" / (name or exp_dir.name)
    binary = hdir / "bench"
    stamp_file = hdir / ".stamp"
    if binary.is_file() and stamp_file.is_file() and stamp_file.read_text().strip() == stamp:
        return binary, "cached"
    try:
        _copy_package_for_harness(exp_dir, hdir)
        src_dir = _rewrite_manifest_for_harness(hdir)
        src_path = hdir / src_dir
        src_path.mkdir(parents=True, exist_ok=True)
        enc_ns = fns["encode"]["ns"]
        dec_ns = fns["decode"]["ns"]
        if fns["encode"].get("fails", True):
            enc_call = (f"{enc_ns}.encode_into(input, mut out) catch {{\n"
                        "            _ => {\n"
                        "                std.sys.Stdio.write_err_bytes(\"encode failed\\n\")?\n"
                        "                return 1\n"
                        "            }\n"
                        "        }")
        else:
            enc_call = f"{enc_ns}.encode_into(input, mut out)"
        if fns["decode"].get("fails", True):
            dec_call = (f"{dec_ns}.decode_into(payload, raw_len, mut out) catch {{\n"
                        "            _ => {\n"
                        "                std.sys.Stdio.write_err_bytes(\"decode failed\\n\")?\n"
                        "                return 1\n"
                        "            }\n"
                        "        }")
        else:
            dec_call = f"{dec_ns}.decode_into(payload, raw_len, mut out)"
        if fns["decode"].get("needs"):
            dec_needs = [n if "." in n else f"{dec_ns}.{n}" for n in fns["decode"]["needs"]]
            dec_call = ("provide { " + ", ".join(dec_needs) + " } {\n"
                        "            " + dec_call + "\n"
                        "        }")
        if fns["encode"].get("needs"):
            enc_needs = [n if "." in n else f"{enc_ns}.{n}" for n in fns["encode"]["needs"]]
            enc_call = ("provide { " + ", ".join(enc_needs) + " } {\n"
                        "            " + enc_call + "\n"
                        "        }")
        code = HARNESS_TEMPLATE.format(
            ENC_NS=enc_ns, DEC_NS=dec_ns, ENC_CALL=enc_call, DEC_CALL=dec_call,
        )
        (src_path / "zz_conformance_bench.blood").write_text(code)
    except Exception as e:  # noqa: BLE001
        return None, f"harness setup failed: {type(e).__name__}: {e}"
    env = os.environ.copy()
    env["PATH"] = f"{BLOOD_BIN}:{env.get('PATH', '')}"
    try:
        p = subprocess.run(
            ["blood", "build", "--release", "-o", "bench"],
            cwd=str(hdir), env=env, capture_output=True, text=True, timeout=timeout,
        )
    except subprocess.TimeoutExpired:
        return None, f"blood build timed out after {timeout}s"
    except OSError as e:
        return None, f"blood build spawn failed: {e}"
    if p.returncode != 0 or not binary.is_file():
        tail = (p.stdout + "\n" + p.stderr).strip()[-2000:]
        return None, f"blood build failed (exit {p.returncode}): {tail}"
    stamp_file.write_text(stamp)
    return binary, "built"


class Adapter:
    def __init__(self, exp_dir: Path, kind: str, bench: Path, encode_args: list[str],
                 decode_args: list[str], source: str, name: str | None = None,
                 notes: str = "", label: str | None = None,
                 corpora: list[str] | None = None, ref_path: str | None = None,
                 timeout: float | None = None, file_input: bool = False,
                 decode_output: str = "raw", expected_bytes: int | None = None,
                 expected_magic: str | None = None):
        self.exp_dir = exp_dir
        self.kind = kind
        self.bench = bench
        self.encode_args = list(encode_args)
        self.decode_args = list(decode_args)
        self.source = source
        self.name = name or exp_dir.name
        self.notes = notes
        self.label = label or (Path(str(bench)).name if source == "binary" else "blood-harness")
        self.corpora = list(corpora) if corpora else [DEFAULT_CORPUS_FOR_KIND.get(kind, kind)]
        self.ref_path = ref_path
        self.timeout = timeout
        self.file_input = file_input
        self.decode_output = decode_output
        self.expected_bytes = expected_bytes
        self.expected_magic = expected_magic

    def _subst(self, args: list[str], ref_path: str | None = None) -> list[str]:
        rp = ref_path if ref_path is not None else (self.ref_path or "")
        return [str(a).replace("{ref}", rp) for a in args]

    def encode_cmd(self, ref_path: str | None = None,
                   input_path: str | None = None) -> list[str]:
        args = self._subst(self.encode_args, ref_path)
        if self.file_input:
            if input_path is None:
                raise ValueError(f"{self.name}: file_input adapter needs input_path")
            args = args + [input_path]
        return [str(self.bench)] + args

    def decode_cmd(self, ref_path: str | None = None) -> list[str]:
        return [str(self.bench)] + self._subst(self.decode_args, ref_path)

    def decode_cmd_no_ref(self) -> list[str]:
        args: list[str] = []
        skip = False
        for a in self.decode_args:
            if skip:
                skip = False
                continue
            if a == "--ref":
                skip = True
                continue
            if str(a).startswith("--ref="):
                continue
            args.append(a)
        return [str(self.bench)] + self._subst(args, "")

    def to_json(self) -> dict:
        return {
            "type": self.source,
            "label": self.label,
            "path": str(self.exp_dir),
            "bench": str(self.bench),
            "encode_args": self.encode_args,
            "decode_args": self.decode_args,
            "corpora": self.corpora,
            "ref_path": self.ref_path,
            "notes": self.notes,
            "timeout": self.timeout,
            "file_input": self.file_input,
            "decode_output": self.decode_output,
            "expected_bytes": self.expected_bytes,
            "expected_magic": self.expected_magic,
        }


def probe_inputs(kind: str) -> list[dict]:
    """Small valid inputs of increasing realism for protocol probing.

    Each probe is {"data": bytes, "ref": bytes|None}; `ref` is written to a temp
    file and substituted for `{ref}` in the encode/decode args (ref mode).
    """
    if kind == "signal":
        return [
            {"data": ontr_build([_i16_bytes([100, 101, 99, 100])])},
            {"data": ontr_build([_i16_bytes([(i * 7) % 200 - 100 for i in range(64)])])},
            {"data": ontr_build([_i16_bytes([(i * 13) % 400 - 200 for i in range(1024)])])},
        ]
    if kind == "fastq":
        realistic_hdr = (
            b"1f1fbda5-083f-448a-bb26-8cb2b54cf5c7 runid=ead1d58e0a7e595450e7473c2050bae604c8b722"
            b" sampleid=no_sample read=7117 ch=1688 start_time=2021-07-28T18:21:20Z"
        )
        return [
            {"data": fastq_record(b"probe", b"ACGT", b"IIII")},
            {"data": fastq_record(b"probe", b"ACGT" * 16, b"I" * 64)},
            {"data": fastq_record(realistic_hdr, b"ACGT" * 16, b"I" * 64)},
            {"data": fastq_record(realistic_hdr, b"ACGT" * 256, b"I" * 1024)},
            {"data": fastq_record(realistic_hdr, b"ACGT" * 16, b"(" * 64)},
        ]
    if kind == "pod5":
        return [
            {"data": make_tiny_pod5([[100, 101, 99, 100]], key="probe1")},
            {"data": make_tiny_pod5([[(i * 7) % 200 - 100 for i in range(64)]], key="probe2")},
            {"data": make_tiny_pod5([[(i * 13) % 400 - 200 for i in range(1024)]], key="probe3")},
        ]
    if kind == "bam":
        hdr = _bam_ref_header()
        return [
            {"data": hdr + bam_record(0, 1000, 60, 0, -1, -1, 0, b"probe", [(4, 0)],
                                      b"ACGT", qual=bytes([30] * 4))},
            {"data": hdr + bam_record(0, 1000, 60, 0, -1, -1, 0, b"probe", [(64, 0)],
                                      b"ACGT" * 16, qual=bytes([30] * 64))},
            {"data": hdr + bam_record(0, 1000, 60, 0, -1, -1, 0, b"probe", [(1024, 0)],
                                      b"ACGT" * 256, qual=bytes([30] * 1024),
                                      aux=aux_i(b"NM", 0))},
        ]
    if kind == "vcf":
        hdr = (b"##fileformat=VCFv4.2\n"
               b"#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\tS1\n")
        return [
            {"data": hdr + b"chr20\t100\t.\tA\tG\t50\tPASS\tDP=10\tGT\t0/1\n"},
            {"data": hdr + b"chr20\t100\t.\tA\tG\t50\tPASS\tDP=10\tGT:GQ\t0/1:40\n"
                     + b"chr20\t200\trs1\tACGT\tA\t60\tPASS\tDP=20;AF=0.5\tGT:GQ:DP\t1/1:60:20\n"},
            {"data": hdr + b"chr20\t300\t.\tT\t<DEL>\t30\tq10\tSVTYPE=DEL;END=400\tGT\t0/1\n"},
        ]
    if kind == "table":
        T_STRING, T_INT64 = 0, 1
        return [
            {"data": pqt0_build(1, [("name", T_STRING, _pqt_str_col([b"r1"])),
                                    ("seq", T_STRING, _pqt_str_col([b"ACGT"]))])},
            {"data": pqt0_build(4, [("name", T_STRING, _pqt_str_col([b"a", b"bb", b"ccc", b"dddd"])),
                                    ("pos", T_INT64, b"".join(struct.pack("<q", v) for v in (1, -2, 3, 4)))])},
        ]
    if kind == "ref":
        ref_seq = _ref_seq(4096, 7)
        ref = _fasta_wrap(b"chr20", ref_seq)
        return [
            {"data": fastq_record(b"probe", ref_seq[100:104], b"IIII"), "ref": ref},
            {"data": fastq_record(b"probe", ref_seq[100:164], b"I" * 64), "ref": ref},
            {"data": fastq_record(b"probe", ref_seq[100:356], b"I" * 256), "ref": ref},
        ]
    if kind == "bed":
        return [
            {"data": b"chr1\t10\t20\n"},
            {"data": b"chr1\t10\t20\tfeat1\t100\t+\nchr1\t30\t40\tfeat2\t200\t-\n"},
            {"data": b"chr1\t10\t100\tgene1\t500\t+\t10\t100\t0\t2\t20,30\t0,60\n"},
            {"data": b"chr1\t10\t100\tgene1\t500\t+\t10\t100\t0\t2\t20,30\t0,60\t1\t2\t3\t4\t5\t6\n"},
        ]
    if kind == "cram":
        ref_seq = _ref_seq(4096, 7)
        ref = _fasta_wrap(b"chr20", ref_seq)
        hdr = bam_header(b"@HD\tVN:1.6\tSO:coordinate\n@SQ\tSN:chr20\tLN:4096\n",
                         [(b"chr20", 4096)])
        return [
            {"data": hdr + bam_record(0, 100, 60, 0, -1, -1, 0, b"probe", [(4, 0)],
                                      ref_seq[100:104], qual=bytes([30] * 4)), "ref": ref},
            {"data": hdr + bam_record(0, 100, 60, 0, -1, -1, 0, b"probe", [(64, 0)],
                                      ref_seq[100:164], qual=bytes([30] * 64)), "ref": ref},
            {"data": hdr + bam_record(0, 100, 60, 0, -1, -1, 0, b"probe", [(256, 0)],
                                      ref_seq[100:356], qual=bytes([30] * 256)), "ref": ref},
        ]
    if kind == "fastq_nn":
        uid = b"1f1fbda5-083f-448a-bb26-8cb2b54cf5c7 runid=ead1d58e0a7e595450e7473c2050bae604c8b722 sampleid=no_sample"
        return [
            {"data": fastq_record(uid, b"ACGT" * 16, b"(" * 64)},
            {"data": fastq_record(uid, b"ACGT" * 64, b"(" * 256)},
            {"data": fastq_record(uid, b"ACGT" * 256, b"(" * 1024)},
        ]
    if kind == "fast5":
        base = (Path(__file__).resolve().parent.parent / "tests/fixtures/fast5/ssm1.fast5").read_bytes()
        return [{"data": base}]
    if kind == "slow5":
        root = Path(__file__).resolve().parent.parent
        return [
            {"data": (root / "tests/fixtures/slow5/exp_1_lossless.slow5").read_bytes()},
            {"data": (root / "tests/fixtures/slow5/exp_1_lossless_zstd_svb_v0.2.0.blow5").read_bytes()},
        ]
    raise ValueError(f"unknown kind {kind!r}")


def _write_temp_input(work_dir: Path | None, name: str, data: bytes) -> str:
    base = work_dir if work_dir is not None else Path.home() / ".ontzip" / "work" / "conformance"
    d = base / "inputs"
    d.mkdir(parents=True, exist_ok=True)
    p = d / name
    p.write_bytes(data)
    return str(p)


def _write_temp_ref(work_dir: Path | None, name: str, data: bytes) -> str:
    base = work_dir if work_dir is not None else Path.home() / ".ontzip" / "work" / "conformance"
    d = base / "refs"
    d.mkdir(parents=True, exist_ok=True)
    p = d / name
    p.write_bytes(data)
    return str(p)


def probe_protocol(adapter: Adapter, timeout: float = 30.0,
                   work_dir: Path | None = None) -> tuple[bool, str]:
    """Verify encode/decode round-trips a small valid input.

    Tries inputs of increasing size/realism so a codec bug on tiny or minimal
    headers does not hide the rest of the conformance run (the edge-case suite
    reports those separately).
    """
    first_error = None
    for i, probe in enumerate(probe_inputs(adapter.kind)):
        data = probe["data"]
        ref_path = None
        ref_bytes = probe.get("ref")
        if ref_bytes is not None:
            ref_path = _write_temp_ref(work_dir, f"probe_{adapter.name}_{i}.fa", ref_bytes)
        input_path = None
        if adapter.file_input:
            input_path = _write_temp_input(work_dir, f"probe_{adapter.name}_{i}.bin", data)
        e = run_child(adapter.encode_cmd(ref_path, input_path),
                      b"" if adapter.file_input else data, timeout=timeout)
        if e.returncode != 0:
            if first_error is None:
                first_error = (
                    f"probe encode exit {e.returncode}"
                    + (" (timeout)" if e.timed_out else "")
                    + f": {e.stderr.decode(errors='replace').strip()[:300]}"
                )
            continue
        if not e.stdout:
            if first_error is None:
                first_error = "probe encode produced empty output"
            continue
        d = run_child(adapter.decode_cmd(ref_path), e.stdout, timeout=timeout)
        if d.returncode != 0:
            if first_error is None:
                first_error = (
                    f"probe decode exit {d.returncode}"
                    + (" (timeout)" if d.timed_out else "")
                    + f": {d.stderr.decode(errors='replace').strip()[:300]}"
                )
            continue
        if adapter.decode_output == "sam":
            expected = samtools_sam(data, ref_bytes)
            if expected is None:
                if first_error is None:
                    first_error = "samtools could not produce expected SAM for probe"
                continue
            if normalize_sam(d.stdout) != normalize_sam(expected):
                if first_error is None:
                    first_error = (f"probe SAM mismatch ({len(d.stdout)} vs {len(expected)} bytes, "
                                   f"sha256 {sha256_hex(normalize_sam(d.stdout))[:16]} vs "
                                   f"{sha256_hex(normalize_sam(expected))[:16]})")
                continue
        elif d.stdout != data:
            if first_error is None:
                first_error = f"probe round-trip mismatch ({len(d.stdout)} vs {len(data)} bytes)"
            continue
        return True, "ok"
    return False, first_error or "protocol probe failed"


def _resolve_prog(tok: str, exp_dir: Path) -> str:
    p = Path(tok)
    if p.is_absolute():
        return str(p)
    cand = exp_dir / tok
    if cand.exists() or "/" in tok:
        return str(cand.resolve())
    return tok


def _manifest_specs(exp_dir: Path, manifest: dict, base_kind: str) -> list[dict]:
    """Normalize conformance.json and bench.json (bench-harness schema) into specs."""
    items = manifest.get("codecs") if isinstance(manifest.get("codecs"), list) else [manifest]
    specs: list[dict] = []
    for item in items:
        if not isinstance(item, dict):
            continue
        kind = item.get("kind") or base_kind
        label = item.get("label") or item.get("name")
        corpora = item.get("corpora")
        if corpora is None and item.get("corpus"):
            corpora = [item.get("corpus")]
        if isinstance(corpora, str):
            corpora = [corpora]
        ref = item.get("ref")
        if item.get("enc") and item.get("dec"):
            mode = item.get("mode") or "pipe"
            if mode != "pipe":
                continue
            try:
                enc_toks = shlex.split(str(item["enc"]))
                dec_toks = shlex.split(str(item["dec"]))
            except ValueError:
                continue
            if not enc_toks or not dec_toks:
                continue

            def subst(toks):
                return [t.replace("{threads}", "1").replace("{corpus}", str(kind or "")) for t in toks]

            enc_toks = subst(enc_toks)
            dec_toks = subst(dec_toks)
            if any("{input}" in t for t in enc_toks + dec_toks):
                continue
            specs.append({
                "kind": kind,
                "label": label,
                "bench": _resolve_prog(enc_toks[0], exp_dir),
                "encode_args": enc_toks[1:],
                "decode_args": dec_toks[1:],
                "explicit_args": True,
                "corpora": corpora,
                "ref": ref,
            })
        elif item.get("bench") or item.get("encode_args") or item.get("decode_args"):
            bench = item.get("bench")
            if bench:
                bp = Path(bench)
                if not bp.is_absolute():
                    bp = (exp_dir / bp).resolve()
                bench = str(bp)
            specs.append({
                "kind": kind,
                "label": label,
                "bench": bench,
                "encode_args": item.get("encode_args") or ["encode"],
                "decode_args": item.get("decode_args") or ["decode"],
                "explicit_args": bool(item.get("encode_args")),
                "corpora": corpora,
                "ref": ref,
            })
        elif item.get("cmd"):
            # native self-bench command only; fall through to auto-discovery
            continue
        else:
            specs.append({
                "kind": kind,
                "label": label,
                "bench": None,
                "encode_args": ["encode"],
                "decode_args": ["decode"],
                "explicit_args": False,
                "corpora": corpora,
                "ref": ref,
            })
    return specs


def _resolve_spec(exp_dir: Path, spec: dict, candidates: list, source: str,
                  notes: str, timeout: float,
                  work_dir: Path | None = None) -> tuple[list[Adapter], dict | None]:
    kind = spec.get("kind") or "signal"
    if kind in CORPORA:
        kind = CORPORA[kind]["kind"]
    kinds = ["signal", "fastq"] if kind == "both" else [kind]
    for k in kinds:
        if k not in KINDS:
            return [], {"kind": str(kind), "bench": str(candidates[0]) if candidates else "",
                        "tried": [str(c) for c in candidates], "error": f"invalid kind {k!r}"}
    enc_args = spec.get("encode_args") or ["encode"]
    dec_args = spec.get("decode_args") or ["decode"]
    if not isinstance(enc_args, list) or not isinstance(dec_args, list):
        return [], {"kind": kind, "bench": str(candidates[0]) if candidates else "",
                    "tried": [str(c) for c in candidates],
                    "error": "manifest encode_args/decode_args must be lists"}
    spec_corpora = spec.get("corpora")
    if spec_corpora is not None:
        if isinstance(spec_corpora, str):
            spec_corpora = [spec_corpora]
        bad = [c for c in spec_corpora if c not in CORPORA]
        if bad:
            return [], {"kind": kind, "bench": str(candidates[0]) if candidates else "",
                        "tried": [str(c) for c in candidates],
                        "error": f"unknown corpus {bad!r}"}
    ref_path = None
    if spec.get("ref"):
        rp = Path(spec["ref"])
        if not rp.is_absolute():
            cand = exp_dir / rp
            if not cand.exists():
                cand = exp_dir.parent.parent / rp
            rp = cand
        ref_path = str(rp.resolve())
    alias_pairs = [(enc_args, dec_args)]
    if not spec.get("explicit_args"):
        alias_pairs += [
            (["enc"], ["dec"]), (["e"], ["d"]),
            (["--encode"], ["--decode"]), (["-e"], ["-d"]),
            (["encode", "--stdin", "--stdout"], ["decode", "--stdin", "--stdout"]),
        ]
    first_error = None
    first_cmd = None
    for bench in candidates:
        for enc_a, dec_a in alias_pairs:
            adapters: list[Adapter] = []
            ok_all = True
            for k in kinds:
                if spec_corpora is not None:
                    ad_corpora = [c for c in spec_corpora if CORPORA[c]["kind"] == k]
                    if not ad_corpora:
                        continue
                else:
                    ad_corpora = [DEFAULT_CORPUS_FOR_KIND.get(k, k)]
                ad = Adapter(exp_dir, k, bench, enc_a, dec_a, source,
                             name=exp_dir.name, notes=notes, label=spec.get("label"),
                             corpora=ad_corpora, ref_path=ref_path)
                ok, why = probe_protocol(ad, timeout=min(timeout, 60.0), work_dir=work_dir)
                if not ok:
                    ok_all = False
                    if first_error is None:
                        first_error = f"protocol probe failed for {Path(str(bench)).name} ({k}): {why}"
                        first_cmd = [str(bench)] + list(enc_a)
                    break
                adapters.append(ad)
            if ok_all and adapters:
                return adapters, None
    return [], {
        "kind": kind,
        "bench": str(candidates[0]) if candidates else "",
        "tried": [str(c) for c in candidates],
        "cmd": first_cmd,
        "error": first_error or "protocol probe failed",
    }


def _binary_ignores_stdin(candidates: list, specs: list[dict], timeout: float) -> bool:
    """True when a candidate binary exits 0 but produces identical output for different inputs."""
    if not candidates:
        return False
    enc_args = specs[0].get("encode_args") or ["encode"] if specs else ["encode"]
    cmd = [str(candidates[0])] + list(enc_args)
    outs = []
    for data in (b"probe-one\n" * 64, b"probe-two-different\n" * 128):
        r = run_child(cmd, data, timeout=min(timeout, 20.0))
        if r.returncode != 0 or not r.stdout:
            return False
        outs.append(r.stdout)
    return outs[0] == outs[1]


def resolve_adapter(exp_dir: Path, kind_override: str | None, bench_override: str | None,
                    work_dir: Path, timeout: float) -> tuple[list[Adapter], str | None, dict | None]:
    """Return (adapters, skip_reason, probe_failure)."""
    manifest = load_manifest(exp_dir)
    if "_error" in manifest:
        return [], manifest["_error"], None
    base_kind = kind_override or manifest.get("kind") or manifest.get("corpus")
    if base_kind is None and isinstance(manifest.get("codecs"), list):
        for it in manifest["codecs"]:
            if isinstance(it, dict) and (it.get("kind") or it.get("corpus")):
                base_kind = it.get("kind") or it.get("corpus")
                break
    if base_kind is None:
        base_kind = detect_kind(exp_dir)
    if base_kind is None:
        return [], "unknown kind (name has no sig/fq/pod5/bam/ref hint; add conformance.json or --kind)", None
    if base_kind in CORPORA:
        base_kind = CORPORA[base_kind]["kind"]
    if base_kind not in ("signal", "fastq", "pod5", "bam", "vcf", "table", "ref", "both"):
        return [], f"invalid kind {base_kind!r}", None

    specs = _manifest_specs(exp_dir, manifest, base_kind)
    if not specs:
        specs = [{"kind": base_kind, "label": None, "bench": None,
                  "encode_args": ["encode"], "decode_args": ["decode"],
                  "explicit_args": False}]

    default_candidates: list = []
    default_source = "binary"
    default_notes = ""
    if bench_override:
        bench = Path(bench_override)
        if not bench.is_absolute():
            bench = (exp_dir / bench).resolve()
        if not is_executable_file(bench):
            return [], f"bench override is not an executable: {bench}", None
        default_candidates = [bench]
    elif manifest.get("bench"):
        bench = Path(manifest["bench"])
        if not bench.is_absolute():
            bench = (exp_dir / bench).resolve()
        if not is_executable_file(bench):
            return [], f"manifest bench is not an executable: {bench}", None
        default_candidates = [bench]
    else:
        default_candidates = discover_benches(exp_dir)

    need_default = any(not spec.get("bench") for spec in specs)
    if need_default and not default_candidates:
        if (exp_dir / "package.blood").is_file() and find_codec_functions(exp_dir):
            bench, note = build_blood_harness(exp_dir, work_dir, timeout=min(timeout, 600.0))
            if bench is None:
                return [], f"blood harness: {note}", None
            default_source = "blood-harness"
            default_notes = note
            default_candidates = [bench]
        else:
            return [], "no bench binary and no Blood encode_into/decode_into", None

    explicit_cfg = bool(manifest.get("bench")) or any(
        sp.get("bench") or sp.get("explicit_args") for sp in specs)
    if (default_candidates and default_source == "binary" and not explicit_cfg
            and not any("bench" in Path(str(c)).name.lower() for c in default_candidates)):
        enc_args0 = (specs[0].get("encode_args") if specs else None) or ["encode"]
        r0 = run_child([str(default_candidates[0])] + list(enc_args0), b"probe\n" * 16, timeout=8.0)
        if r0.timed_out:
            return [], "binary did not respond to stdin within 8s (not a stdio-v1 bench)", None

    adapters: list[Adapter] = []
    probe_fail = None
    for spec in specs:
        if spec.get("bench"):
            candidates = [spec["bench"]]
            source = "binary"
            notes = ""
        else:
            candidates = default_candidates
            source = default_source
            notes = default_notes
        ads, pf = _resolve_spec(exp_dir, spec, candidates, source, notes, timeout, work_dir)
        if pf and probe_fail is None:
            probe_fail = pf
        adapters.extend(ads)
    if adapters:
        return adapters, None, None
    # A bench binary that does not speak stdio-v1 may still sit beside a Blood
    # package exposing encode_into/decode_into; try the generated harness.
    if default_source != "blood-harness" and (exp_dir / "package.blood").is_file() and find_codec_functions(exp_dir):
        bench, note = build_blood_harness(exp_dir, work_dir, timeout=min(timeout, 600.0))
        if bench is not None:
            harness_spec = {"kind": base_kind, "label": None, "encode_args": ["encode"],
                            "decode_args": ["decode"], "explicit_args": False}
            ads, pf2 = _resolve_spec(exp_dir, harness_spec, [bench], "blood-harness", note,
                                     timeout, work_dir)
            if ads:
                return ads, None, None
            if pf2 and probe_fail is None:
                probe_fail = pf2
    if probe_fail and "probe round-trip mismatch" in str(probe_fail.get("error", "")):
        explicit = bool(manifest.get("bench")) or any(
            sp.get("bench") or sp.get("explicit_args") for sp in specs)
        bench_named = any("bench" in Path(str(c)).name.lower() for c in default_candidates)
        if not explicit and not bench_named and _binary_ignores_stdin(default_candidates, specs, timeout):
            return [], "binary ignores stdin (not a stdio-v1 bench; add conformance.json encode_args/decode_args)", None
    return [], None, probe_fail or {
        "kind": base_kind, "bench": str(default_candidates[0]) if default_candidates else "",
        "tried": [str(c) for c in default_candidates], "error": "protocol probe failed",
    }


def is_codec_candidate(exp_dir: Path) -> bool:
    name = exp_dir.name.lower()
    if any(t in name for t in ("sig", "fq", "fastq", "signal", "pod5", "bam", "vcf", "table", "parquet", "ref")):
        return True
    if (exp_dir / "conformance.json").is_file() or (exp_dir / "bench.json").is_file():
        return True
    if (exp_dir / "package.blood").is_file() and find_codec_functions(exp_dir):
        return True
    return False


def discover_experiments(project: Path) -> list[Path]:
    exp_root = project / "experiments"
    if not exp_root.is_dir():
        return []
    out = []
    for d in sorted(exp_root.iterdir()):
        if not d.is_dir():
            continue
        if d.name.startswith("."):
            continue
        if d.name == "conformance":
            continue
        out.append(d)
    return out


# ---------------------------------------------------------------------------
# conformance execution
# ---------------------------------------------------------------------------

def run_edge_cases(adapter: Adapter, timeout: float, ref_path: str | None = None,
                   work_dir: Path | None = None) -> list[dict]:
    results = []
    for case in edge_cases_for(adapter.kind):
        name = case["name"]
        data = case["data"]
        expect = case.get("expect")
        allow_reject = case["allow_reject"]
        case_ref = ref_path
        case_ref_bytes = case.get("ref_data")
        if case_ref_bytes is not None:
            case_ref = _write_temp_ref(work_dir, f"edge_{adapter.name}_{name}.fa", case_ref_bytes)
        entry = {
            "name": name,
            "desc": case["desc"],
            "raw_bytes": len(data),
            "status": "fail",
            "mode": None,
            "detail": "",
            "comp_bytes": None,
            "enc_seconds": None,
            "dec_seconds": None,
        }
        input_path = None
        if adapter.file_input:
            input_path = _write_temp_input(work_dir, f"edge_{adapter.name}_{name}.bin", data)
        e = run_child(adapter.encode_cmd(case_ref, input_path),
                      b"" if adapter.file_input else data, timeout=timeout)
        entry["enc_seconds"] = round(e.seconds, 6)
        if e.returncode != 0:
            if allow_reject and clean_reject(e):
                entry["status"] = "pass"
                entry["mode"] = "clean-reject"
                entry["detail"] = f"encode exit {e.returncode}: {e.stderr.decode(errors='replace').strip()[:160]}"
            else:
                entry["detail"] = (
                    f"encode exit {e.returncode}"
                    + (" (timeout)" if e.timed_out else "")
                    + (f" (signal {-e.returncode})" if e.returncode < 0 else "")
                    + f": {e.stderr.decode(errors='replace').strip()[:200]}"
                )
            results.append(entry)
            continue
        comp = e.stdout
        entry["comp_bytes"] = len(comp)
        d = run_child(adapter.decode_cmd(case_ref), comp, timeout=timeout)
        entry["dec_seconds"] = round(d.seconds, 6)
        if d.returncode != 0:
            if allow_reject and clean_reject(d):
                entry["status"] = "pass"
                entry["mode"] = "clean-reject-dec"
                entry["detail"] = f"decode exit {d.returncode}: {d.stderr.decode(errors='replace').strip()[:160]}"
            else:
                entry["detail"] = (
                    f"decode exit {d.returncode}"
                    + (" (timeout)" if d.timed_out else "")
                    + (f" (signal {-d.returncode})" if d.returncode < 0 else "")
                    + f": {d.stderr.decode(errors='replace').strip()[:200]}"
                )
            results.append(entry)
            continue
        if adapter.decode_output == "sam":
            if expect is None:
                entry["detail"] = "samtools could not decode input but codec accepted it"
                results.append(entry)
                continue
            ok = normalize_sam(d.stdout) == normalize_sam(expect)
            mode = "sam-match"
            target = expect
        else:
            target = expect if expect is not None else data
            ok = d.stdout == target
            mode = "roundtrip"
            if not ok and allow_reject and expect is not None and d.stdout == data:
                ok = True
                mode = "roundtrip-raw"
        if not ok:
            entry["detail"] = (
                f"round-trip mismatch: decoded {len(d.stdout)} bytes, expected {len(target)}; "
                f"sha256 {sha256_hex(d.stdout)[:16]} vs {sha256_hex(target)[:16]}"
            )
            results.append(entry)
            continue
        entry["status"] = "pass"
        entry["mode"] = mode
        results.append(entry)
    return results


def test_adapter(adapter: Adapter, project: Path, corpus_cache: dict, timeout: float,
                 repeat: int, run_edges: bool, run_corpus: bool,
                 corpus_key: str | None = None, work_dir: Path | None = None,
                 run_bgzf: bool = True) -> dict:
    corpus_key = corpus_key or adapter.corpora[0]
    tmo = adapter.timeout or timeout
    entry = {
        "experiment": adapter.name,
        "kind": adapter.kind,
        "corpus_key": corpus_key,
        "adapter": adapter.to_json(),
        "status": "error",
        "error": None,
        "corpus": None,
        "edge_cases": [],
        "extra_checks": [],
        "tested_at": now_iso(),
        "build_sha256": current_build_sha(project),
    }
    ref_path = None
    if run_corpus:
        try:
            if corpus_key not in corpus_cache:
                corpus_cache[corpus_key] = load_corpus(project, corpus_key)
            raw, info = corpus_cache[corpus_key]
        except Exception as e:  # noqa: BLE001
            entry["error"] = f"corpus load failed: {type(e).__name__}: {e}"
            return entry
        uses_ref = any("{ref}" in str(a) for a in adapter.encode_args + adapter.decode_args)
        if uses_ref:
            ref_path = info.get("ref_path")
        ref_bytes = None
        if ref_path:
            try:
                ref_bytes = Path(ref_path).read_bytes()
            except OSError:
                ref_bytes = None
        input_path = None
        if adapter.file_input:
            if adapter.kind in ("cram", "signal", "pod5") and info.get("path"):
                input_path = info["path"]
            else:
                input_path = _write_temp_input(work_dir, f"corpus_{adapter.name}_{corpus_key}.bin", raw)
        expected_sam = None
        if adapter.decode_output == "sam":
            expected_sam = samtools_sam(raw, ref_bytes)
            if expected_sam is None:
                entry["error"] = "samtools could not produce expected SAM for corpus"
                entry["corpus"] = {"raw_bytes": len(raw), "sha256_raw": info["sha256"]}
                return entry
        raw_sha = info["sha256"]
        enc_runs = []
        dec_runs = []
        comp = None
        decoded = None
        for _ in range(max(1, repeat)):
            e = run_child(adapter.encode_cmd(ref_path, input_path),
                          b"" if adapter.file_input else raw, timeout=tmo)
            enc_runs.append((e, parse_internal_timing(e.stderr)))
            if e.returncode != 0:
                entry["error"] = (
                    f"corpus encode failed: exit {e.returncode}"
                    + (" (timeout)" if e.timed_out else "")
                    + (f" (signal {-e.returncode})" if e.returncode < 0 else "")
                    + f": {e.stderr.decode(errors='replace').strip()[:400]}"
                )
                entry["corpus"] = {"raw_bytes": len(raw), "sha256_raw": raw_sha}
                break
            comp = e.stdout
            d = run_child(adapter.decode_cmd(ref_path), comp, timeout=tmo)
            dec_runs.append((d, parse_internal_timing(d.stderr)))
            if d.returncode != 0:
                entry["error"] = (
                    f"corpus decode failed: exit {d.returncode}"
                    + (" (timeout)" if d.timed_out else "")
                    + (f" (signal {-d.returncode})" if d.returncode < 0 else "")
                    + f": {d.stderr.decode(errors='replace').strip()[:400]}"
                )
                entry["corpus"] = {
                    "raw_bytes": len(raw), "comp_bytes": len(comp),
                    "sha256_raw": raw_sha,
                }
                break
            decoded = d.stdout
        if entry["error"] is None and comp is not None and decoded is not None:
            def pick(runs, op):
                def key(pair):
                    r, t = pair
                    return t.get(op + "_seconds", r.seconds)
                return min(runs, key=key)

            best_enc, best_enc_t = pick(enc_runs, "encode")
            best_dec, best_dec_t = pick(dec_runs, "decode")
            enc_internal = best_enc_t.get("encode_seconds")
            dec_internal = best_dec_t.get("decode_seconds")
            enc_seconds = enc_internal if enc_internal is not None else best_enc.seconds
            dec_seconds = dec_internal if dec_internal is not None else best_dec.seconds
            dec_sha = sha256_hex(decoded)
            byte_exact = decoded == raw
            sam_match = None
            if adapter.decode_output == "sam":
                decoded_norm = normalize_sam(decoded)
                expected_norm = normalize_sam(expected_sam)
                sam_match = decoded_norm == expected_norm
                roundtrip_ok = sam_match
            else:
                roundtrip_ok = byte_exact and raw_sha == dec_sha
            raw_bytes = len(raw)
            source_bytes = info.get("source_bytes") or raw_bytes
            comp_bytes = len(comp)
            if adapter.kind in ("signal", "pod5"):
                units = info["n_samples"]
                unit_name = "sample"
            elif adapter.kind == "vcf":
                units = info["n_records"]
                unit_name = "record"
            elif adapter.kind == "table":
                units = info["n_rows"]
                unit_name = "row"
            elif adapter.kind == "bed":
                units = info["n_records"]
                unit_name = "line"
            elif adapter.kind in ("fast5", "slow5"):
                units = raw_bytes
                unit_name = "byte"
            else:
                units = info["n_bases"]
                unit_name = "base"
            bits_per_unit = (comp_bytes * 8.0 / units) if units else None
            ratio_basis = source_bytes if adapter.kind in ("bam", "vcf", "cram") else raw_bytes
            corpus = {
                "corpus": corpus_key,
                "raw_bytes": raw_bytes,
                "source_bytes": source_bytes,
                "comp_bytes": comp_bytes,
                "ratio": (ratio_basis / comp_bytes) if comp_bytes else None,
                "ratio_vs_raw": (raw_bytes / comp_bytes) if comp_bytes else None,
                "ratio_vs_source": (source_bytes / comp_bytes) if comp_bytes else None,
                "units": units,
                "unit_name": unit_name,
                "bits_per_unit": bits_per_unit,
                "bytes_per_unit": (comp_bytes / units) if units else None,
                "sha256_raw": raw_sha,
                "sha256_decoded": dec_sha,
                "byte_exact": byte_exact,
                "roundtrip_ok": roundtrip_ok,
                "decode_output": adapter.decode_output,
                "runs": len(enc_runs),
                "enc_timing": "internal" if enc_internal is not None else "wall",
                "dec_timing": "internal" if dec_internal is not None else "wall",
                "enc_seconds": round(enc_seconds, 6),
                "enc_mb_s": (raw_bytes / enc_seconds / 1e6) if enc_seconds > 0 else None,
                "enc_wall_seconds": round(best_enc.seconds, 6),
                "enc_wall_mb_s": (raw_bytes / best_enc.seconds / 1e6) if best_enc.seconds > 0 else None,
                "enc_cpu_seconds": round(best_enc.cpu_seconds, 6),
                "enc_cpu_mb_s": (raw_bytes / best_enc.cpu_seconds / 1e6) if best_enc.cpu_seconds > 0 else None,
                "enc_rss_bytes": best_enc.maxrss_bytes,
                "dec_seconds": round(dec_seconds, 6),
                "dec_mb_s": (raw_bytes / dec_seconds / 1e6) if dec_seconds > 0 else None,
                "dec_wall_seconds": round(best_dec.seconds, 6),
                "dec_wall_mb_s": (raw_bytes / best_dec.seconds / 1e6) if best_dec.seconds > 0 else None,
                "dec_cpu_seconds": round(best_dec.cpu_seconds, 6),
                "dec_cpu_mb_s": (raw_bytes / best_dec.cpu_seconds / 1e6) if best_dec.cpu_seconds > 0 else None,
                "dec_rss_bytes": best_dec.maxrss_bytes,
                "peak_rss_bytes": max(best_enc.maxrss_bytes, best_dec.maxrss_bytes),
                "enc_runs_seconds": [round(r.seconds, 6) for r, _ in enc_runs],
                "dec_runs_seconds": [round(r.seconds, 6) for r, _ in dec_runs],
            }
            if adapter.decode_output == "sam":
                corpus["sam_match"] = sam_match
                corpus["sha256_expected_sam"] = sha256_hex(expected_sam)
                corpus["sha256_decoded_sam_norm"] = sha256_hex(normalize_sam(decoded))
                corpus["sha256_expected_sam_norm"] = sha256_hex(normalize_sam(expected_sam))
            if adapter.kind == "ref":
                for k in ("ref_path", "ref_bytes", "ref_bases", "ref_acgt", "ref_n",
                          "ref_records", "ref_sha256"):
                    if k in info:
                        corpus[k] = info[k]
            if adapter.expected_magic or adapter.expected_bytes is not None:
                checks = list(entry.get("extra_checks", []))
                if adapter.expected_magic:
                    got_magic = comp[56:60].decode("latin1") if len(comp) >= 60 else ""
                    ok_magic = got_magic == adapter.expected_magic
                    checks.append({
                        "name": "payload_magic",
                        "status": "pass" if ok_magic else "fail",
                        "detail": f"payload magic {got_magic!r} (expected {adapter.expected_magic!r})",
                    })
                if adapter.expected_bytes is not None:
                    ok_bytes = comp_bytes == adapter.expected_bytes
                    checks.append({
                        "name": "expected_bytes",
                        "status": "pass" if ok_bytes else "fail",
                        "detail": f"comp_bytes {comp_bytes:,} (expected {adapter.expected_bytes:,})",
                    })
                entry["extra_checks"] = checks
            entry["corpus"] = corpus
            if not roundtrip_ok:
                if adapter.decode_output == "sam":
                    entry["error"] = (
                        f"corpus SAM mismatch: decoded {len(decoded)} bytes, expected {len(expected_sam)}; "
                        f"normalized sha256 {corpus['sha256_decoded_sam_norm'][:16]} vs "
                        f"{corpus['sha256_expected_sam_norm'][:16]}"
                    )
                else:
                    entry["error"] = (
                        f"corpus round-trip mismatch: decoded {len(decoded)} bytes, expected {raw_bytes}; "
                        f"sha256 {dec_sha} vs {raw_sha}"
                    )
            # BAM/VCF/BED.gz: also encode the original BGZF file; dec must emit the same raw bytes
            bgzf_kind = (adapter.kind in ("bam", "vcf") or
                         (adapter.kind == "bed" and CORPORA.get(corpus_key, {}).get("loader") == "bed_gz"))
            if bgzf_kind and run_bgzf and entry["error"] is None:
                src_path = Path(info["path"])
                src = src_path.read_bytes()
                src_label = (".bam" if adapter.kind == "bam" else
                             ".vcf.gz" if adapter.kind == "vcf" else ".bed.gz")
                be = run_child(adapter.encode_cmd(), src, timeout=tmo)
                if be.returncode != 0:
                    corpus["bgzf_roundtrip_ok"] = False
                    entry["error"] = (
                        f"BGZF {src_label} encode failed: exit {be.returncode}"
                        + (" (timeout)" if be.timed_out else "")
                        + f": {be.stderr.decode(errors='replace').strip()[:300]}"
                    )
                else:
                    bd = run_child(adapter.decode_cmd(), be.stdout, timeout=tmo)
                    bgzf_ok = bd.returncode == 0 and bd.stdout == raw
                    corpus["bgzf_roundtrip_ok"] = bgzf_ok
                    corpus["bgzf_comp_bytes"] = len(be.stdout)
                    corpus["bgzf_enc_seconds"] = round(be.seconds, 6)
                    corpus["bgzf_dec_seconds"] = round(bd.seconds, 6)
                    corpus["bgzf_enc_mb_s"] = (source_bytes / be.seconds / 1e6) if be.seconds > 0 else None
                    corpus["bgzf_dec_mb_s"] = (source_bytes / bd.seconds / 1e6) if bd.seconds > 0 else None
                    if not bgzf_ok:
                        entry["error"] = (
                            f"BGZF {src_label} input round-trip failed: dec exit {bd.returncode}, "
                            f"decoded {len(bd.stdout)} vs raw {raw_bytes}"
                        )
            # ref modes: decode without --ref and with a wrong reference must fail cleanly
            if uses_ref and ref_path and entry["error"] is None:
                checks = []
                def matches_expected(out: bytes) -> bool:
                    if adapter.decode_output == "sam":
                        return normalize_sam(out) == normalize_sam(expected_sam)
                    return out == raw
                d0 = run_child(adapter.decode_cmd_no_ref(), comp, timeout=tmo)
                if d0.returncode == 0:
                    ok0 = matches_expected(d0.stdout)
                    checks.append({
                        "name": "decode_without_ref",
                        "status": "pass" if ok0 else "fail",
                        "detail": ("decoded without --ref: round-trip ok (raw fallback)"
                                   if ok0 else "decoded without --ref: silent mismatch"),
                    })
                else:
                    ok0 = clean_reject(d0)
                    checks.append({
                        "name": "decode_without_ref",
                        "status": "pass" if ok0 else "fail",
                        "detail": (f"clean fail exit {d0.returncode}: "
                                   f"{d0.stderr.decode(errors='replace').strip()[:160]}"
                                   if ok0 else
                                   f"bad fail exit {d0.returncode}: "
                                   f"{d0.stderr.decode(errors='replace').strip()[:160]}"),
                    })
                wrong_ref = _write_temp_ref(
                    work_dir, f"wrong_ref_{adapter.name}_{corpus_key}.fa",
                    _fasta_wrap(b"chr20", _ref_seq(4096, 12345)))
                d1 = run_child(adapter.decode_cmd(wrong_ref), comp, timeout=tmo)
                if d1.returncode == 0:
                    ok1 = matches_expected(d1.stdout)
                    checks.append({
                        "name": "decode_wrong_ref",
                        "status": "pass" if ok1 else "fail",
                        "detail": ("decoded with wrong ref: round-trip ok (raw fallback)"
                                   if ok1 else "decoded with wrong ref: silent mismatch"),
                    })
                else:
                    ok1 = clean_reject(d1)
                    checks.append({
                        "name": "decode_wrong_ref",
                        "status": "pass" if ok1 else "fail",
                        "detail": (f"clean fail exit {d1.returncode}: "
                                   f"{d1.stderr.decode(errors='replace').strip()[:160]}"
                                   if ok1 else
                                   f"bad fail exit {d1.returncode}: "
                                   f"{d1.stderr.decode(errors='replace').strip()[:160]}"),
                    })
                entry["extra_checks"] = checks
    if run_edges:
        entry["edge_cases"] = run_edge_cases(adapter, tmo, ref_path=ref_path, work_dir=work_dir)

    edges_ok = all(c["status"] == "pass" for c in entry["edge_cases"]) if run_edges else True
    extras_ok = all(c["status"] == "pass" for c in entry.get("extra_checks", []))
    corpus_ok = True
    if run_corpus:
        corpus_ok = entry["corpus"] is not None and entry["corpus"].get("roundtrip_ok", False)
        bgzf_kind = (adapter.kind in ("bam", "vcf") or
                     (adapter.kind == "bed" and CORPORA.get(corpus_key, {}).get("loader") == "bed_gz"))
        if bgzf_kind and run_bgzf and entry["corpus"] is not None:
            corpus_ok = corpus_ok and entry["corpus"].get("bgzf_roundtrip_ok", False)
    if entry["error"] is None and corpus_ok and edges_ok and extras_ok:
        entry["status"] = "pass"
    elif entry["error"] is not None:
        entry["status"] = "fail"
    else:
        entry["status"] = "fail"
        if not corpus_ok and run_corpus:
            entry["error"] = "corpus round-trip failed"
        elif not edges_ok:
            failed = [c["name"] for c in entry["edge_cases"] if c["status"] != "pass"]
            entry["error"] = "edge cases failed: " + ", ".join(failed)
        elif not extras_ok:
            failed = [c["name"] for c in entry.get("extra_checks", []) if c["status"] != "pass"]
            entry["error"] = "extra checks failed: " + ", ".join(failed)
    return entry


# ---------------------------------------------------------------------------
# leaderboard rendering
# ---------------------------------------------------------------------------

def _bits_base_from_bytes(n: int, n_bases: int) -> float:
    return n * 8.0 / n_bases


def _entry_corpus_key(e: dict) -> str:
    key = e.get("corpus_key")
    if key:
        return key
    return DEFAULT_CORPUS_FOR_KIND.get(e.get("kind", ""), e.get("kind", ""))


def _edge_summary(e: dict) -> str:
    edges = e.get("edge_cases", [])
    if edges:
        n_ok = sum(1 for x in edges if x["status"] == "pass")
        s = f"{n_ok}/{len(edges)}"
    else:
        s = "skipped"
    extras = e.get("extra_checks", [])
    if extras:
        n_ok = sum(1 for x in extras if x["status"] == "pass")
        s += f" +{n_ok}/{len(extras)}"
    return s


def _repro_lines(ad: dict, corpus_key: str, project: Path) -> list[str]:
    spec = CORPORA.get(corpus_key, {})
    path = spec.get("path", "")
    bench = ad.get("bench", "?")
    enc_args = " ".join(ad.get("encode_args", ["encode"]))
    dec_args = " ".join(ad.get("decode_args", ["decode"]))
    kind = spec.get("kind", "signal")
    lines = ["# corpus round-trip"]
    if ad.get("file_input") and kind != "cram":
        lines.append(f"{bench} {enc_args} {path} > /tmp/ontz.comp && {bench} {dec_args} < /tmp/ontz.comp | shasum -a 256")
        lines.append(f"shasum -a 256 {path}")
        return lines
    if kind == "signal":
        lines.append(f"{bench} {enc_args} < {path} > /tmp/ontz.comp && {bench} {dec_args} < /tmp/ontz.comp | shasum -a 256")
        lines.append(f"shasum -a 256 {path}")
    elif kind == "fastq":
        if spec.get("loader") == "fastq_gz":
            lines.append(f"gzip -dc {path} | {bench} {enc_args} > /tmp/ontz.comp && {bench} {dec_args} < /tmp/ontz.comp | shasum -a 256")
            lines.append(f"gzip -dc {path} | shasum -a 256")
        else:
            lines.append(f"{bench} {enc_args} < {path} > /tmp/ontz.comp && {bench} {dec_args} < /tmp/ontz.comp | shasum -a 256")
            lines.append(f"shasum -a 256 {path}")
    elif kind == "pod5":
        lines.append(f"{bench} {enc_args} < {path} > /tmp/ontz.comp && {bench} {dec_args} < /tmp/ontz.comp | shasum -a 256")
        lines.append(f"shasum -a 256 {path}")
    elif kind == "bam":
        lines.append(f"gzip -dc {path} | {bench} {enc_args} > /tmp/ontz.comp && {bench} {dec_args} < /tmp/ontz.comp | shasum -a 256")
        lines.append(f"gzip -dc {path} | shasum -a 256")
        lines.append(f"# BGZF .bam input: {bench} {enc_args} < {path} > /tmp/ontz.bgz.comp && {bench} {dec_args} < /tmp/ontz.bgz.comp | shasum -a 256")
    elif kind == "vcf":
        lines.append(f"gzip -dc {path} | {bench} {enc_args} > /tmp/ontz.comp && {bench} {dec_args} < /tmp/ontz.comp | shasum -a 256")
        lines.append(f"gzip -dc {path} | shasum -a 256")
        lines.append(f"# BGZF .vcf.gz input: {bench} {enc_args} < {path} > /tmp/ontz.vcf.comp && {bench} {dec_args} < /tmp/ontz.vcf.comp | shasum -a 256")
    elif kind == "table":
        lines.append(f"{bench} {enc_args} < {path} > /tmp/ontz.comp && {bench} {dec_args} < /tmp/ontz.comp | shasum -a 256")
        lines.append(f"shasum -a 256 {path}")
    elif kind == "ref":
        ref = spec.get("ref", "")
        if spec.get("loader") == "fastq_gz":
            lines.append(f"gzip -dc {path} | {bench} {enc_args} > /tmp/ontz.comp && {bench} {dec_args} < /tmp/ontz.comp | shasum -a 256")
            lines.append(f"gzip -dc {path} | shasum -a 256")
        elif spec.get("loader") == "bam_fastq":
            lines.append(f"samtools fastq -T '*' {path} | {bench} {enc_args} > /tmp/ontz.comp && {bench} {dec_args} < /tmp/ontz.comp | shasum -a 256")
            lines.append(f"samtools fastq -T '*' {path} | shasum -a 256")
        lines.append(f"# reference: {ref}")
    elif kind == "bed":
        if spec.get("loader") == "bed_gz":
            lines.append(f"gzip -dc {path} | {bench} {enc_args} > /tmp/ontz.comp && {bench} {dec_args} < /tmp/ontz.comp | shasum -a 256")
            lines.append(f"gzip -dc {path} | shasum -a 256")
            lines.append(f"# BGZF .bed.gz input: {bench} {enc_args} < {path} > /tmp/ontz.bed.comp && {bench} {dec_args} < /tmp/ontz.bed.comp | shasum -a 256")
        else:
            lines.append(f"{bench} {enc_args} < {path} > /tmp/ontz.comp && {bench} {dec_args} < /tmp/ontz.comp | shasum -a 256")
            lines.append(f"shasum -a 256 {path}")
    elif kind == "cram":
        ref = spec.get("ref", "")
        lines.append(f"{bench} {enc_args} {path} > /tmp/ontz.comp && {bench} {dec_args} < /tmp/ontz.comp > /tmp/ontz.sam")
        lines.append(f"samtools view -h --no-PG -T {ref} {path} > /tmp/expected.sam")
        lines.append(f"# compare normalized SAM (MD/NM tags regenerated on decode)")
    elif kind in ("fast5", "slow5"):
        lines.append(f"{bench} {enc_args} < {path} > /tmp/ontz.comp && {bench} {dec_args} < /tmp/ontz.comp | shasum -a 256")
        lines.append(f"shasum -a 256 {path}")
    return lines


def render_leaderboard(results: dict, out_dir: Path) -> str:
    corpora = results.get("corpora", {})
    entries = []
    for exp in results.get("experiments", {}).values():
        entries.extend(exp.get("entries", []))
    for e in entries:
        e["corpus_key"] = _entry_corpus_key(e)

    lines: list[str] = []
    lines.append("# ONTZ codec conformance leaderboard")
    lines.append("")
    lines.append(f"Generated: {results.get('updated_at', now_iso())}  ")
    lines.append("Host: macOS arm64 (Apple M4 Pro), Blood v0.0.28  ")
    lines.append("Runner: `tools/conformance.sh` (`tools/conformance.py`) — stdio-v1 bench protocol  ")
    binfo = results.get("build")
    if not binfo:
        bpath = Path(results.get("project", ".")) / "build" / "ontzip"
        if bpath.is_file():
            import datetime as _dt
            mt = _dt.datetime.fromtimestamp(bpath.stat().st_mtime, _dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
            binfo = {"path": "build/ontzip", "sha256": sha256_file(bpath),
                     "size": bpath.stat().st_size, "mtime": mt}
    if binfo:
        lines.append(f"Build: `{binfo.get('path', 'build/ontzip')}` sha256 `{binfo.get('sha256', '')[:16]}…` ({binfo.get('size', 0):,} B, mtime {binfo.get('mtime', '?')})  ")
        cur_sha = binfo.get("sha256")
        other: dict[str, list[str]] = {}
        for e in entries:
            es = e.get("build_sha256")
            if es and cur_sha and es != cur_sha:
                other.setdefault(es, []).append(f"{e.get('experiment')}/{_entry_corpus_key(e)}")
        for es, names in sorted(other.items()):
            by_grp: dict[str, int] = {}
            for nm in names:
                exp = nm.split("/")[0]
                grp = exp
                for pre in ("integrated-cli-fastq-cons-", "integrated-cli-signal-",
                            "integrated-cli-fastq-", "integrated-cli-", "integrated-",
                            "fq-", "sig-"):
                    if exp.startswith(pre):
                        grp = pre + "*"
                        break
                by_grp[grp] = by_grp.get(grp, 0) + 1
            parts = [f"{grp} ({cnt})" for grp, cnt in by_grp.items()]
            lines.append(f"Entries measured on another build (`{es[:16]}…`, {len(names)} entries): {', '.join(parts)}  ")
    lines.append("")
    lines.append("## Method")
    lines.append("")
    lines.append("- Corpora are loaded in memory (ONTR read directly; gzip FASTQ via `gzip -dc`; plain FASTQ read; POD5 read; BAM via `gzip -dc` of the BGZF file = raw uncompressed BAM stream; VCF via `gzip -dc` of the BGZF `.vcf.gz` = raw VCF text; BED plain or `gzip -dc` of `.bed.gz`; CRAM input = the BGZF `.bam` file path + `--ref`, decoded SAM compared to `samtools view -h --no-PG -T ref`; FAST5/SLOW5/BLOW5 read as whole files; table = PQT0 columnar interchange file; `--ref` FASTQ via `samtools fastq -T '*'` of the BAM) and piped to the codec's `encode` and `decode` over stdin/stdout (CRAM and signal-sf encode take a file path). No decompressed corpus is written to disk.")
    lines.append("- `MB/s = raw input bytes / seconds` (single process). `*` = codec-only time reported by the bench binary on stderr (`ontz-bench encode_ns=<u64>` / `decode_ns=<u64>`, measured around `encode_into`/`decode_into`); unmarked = end-to-end wall time including pipe I/O. Peak RSS is the child's `ru_maxrss` from `wait4` (max of encode and decode).")
    lines.append("- Round-trip = decoded bytes are byte-identical to the expected raw bytes and SHA-256 matches. For `bam`, raw = uncompressed BAM stream (`BAM\\1` + header + records); the original BGZF `.bam` is also encoded and its decoded output checked against the same raw stream (`BGZF` column/check). For `vcf`, raw = raw VCF text (`gzip -dc` of the BGZF `.vcf.gz`); the original BGZF `.vcf.gz` is also encoded and its decoded output checked against the same raw text. For `bed`, raw = plain BED; `.bed.gz`/BGZF input is also encoded and must decode to the same plain BED. For `cram`, the input is the BGZF `.bam` file + `--ref`; decoded SAM is compared to `samtools view -h --no-PG -T ref` after stripping regenerated MD/NM tags and sorting optional tags. Ratio for `bam`/`vcf`/`cram` is vs the original BGZF file size; for other corpora ratio is vs raw bytes.")
    lines.append("- For `ref`, the FASTQ bytes are the round-trip payload and the reference FASTA is passed via `--ref {ref}` to both encode and decode. Extra checks: decode without `--ref` and decode with a wrong reference must fail cleanly (or round-trip via raw fallback).")
    lines.append("- Per-adapter timeout: `fastq-cons` (FQZ5) uses 7200 s per process at 1 thread and 5400 s at 4 threads (consensus encoding on high-coverage corpora is slow); `bam2` 7200 s; `fastq-nn` (FQZ9) 5400 s (7200 s for 16S); `signal-sf` 3600–21600 s (`plasmid_v3` 8t 21600 s; `plasmid`/`chrom` 5400 s); `cram` 5400 s; `blow5` 5400 s; `blow5-sf` 2400–7200 s; `fast5`/`fast5-sf`/`slow5` 1800 s; `bed` 1200 s; every other adapter uses the runner timeout (default 600 s).")
    lines.append("- Timings were measured on a shared machine with concurrent benchmark load; compressed sizes, ratios, round-trip checks and edge cases are deterministic and unaffected, while MB/s and RSS numbers are pessimistic.")
    lines.append("- Edge cases: signal (9), FASTQ (18: adds identical/near-identical/high-coverage reads, homopolymer, quality extremes, zero-length seq), POD5 (15: valid tiny .pod5 files incl. 100k-read skeleton + empty/truncated/corrupt), BAM (17: header-only, unmapped, aux tags, multi-record, zero-seq, truncated/corrupt, BGZF-wrapped), VCF (19: header-only, SNV/indel/symbolic records, no-header, CRLF, no-final-newline, 64 KB/100 KB INFO, 70 KB ID/sample, lowercase, 2 samples, truncated, garbage, BGZF-wrapped/truncated/corrupt), table (11: zero rows/cols, mixed string/int64/double/bool/binary columns, 1000 rows, 100 KB string, bad magic, truncated, trailing garbage), ref (16: mismatch, empty/header-only/lowercase-N/short/CRLF refs, reverse complement, long read), BED (12: BED3/6/12/18, CRLF, no final newline, header-only, malformed, binary, gzip/BGZF), CRAM (17: empty/header-only/one/multi-record, unmapped, aux tags, 100k read, zero-seq, truncated/corrupt BAM, BGZF-wrapped/truncated/corrupt), FASTQ-NN (13: FQZ9 UUID FASTQ, quality alphabet bounds, non-UUID/uppercase UUID, plus text, CRLF, gzip, truncated, garbage), FAST5 (6: valid fixture, empty/truncated/bad magic/trailing/flip), SLOW5 (6: valid fixture, empty/truncated/bad magic/trailing/flip). `allow_reject` cases pass on byte-exact round-trip or a clean rejection (no signal/trap).")
    lines.append("")
    for key in CORPUS_ORDER:
        if key not in corpora:
            continue
        c = corpora[key]
        spec = CORPORA.get(key, {})
        kind = spec.get("kind", key)
        if kind == "signal":
            lines.append(f"Signal corpus `{key}`: {c['raw_bytes']:,} B, {c.get('n_reads', '?')} reads, {c.get('n_samples', 0):,} samples, sha256 `{c.get('sha256', '')[:16]}…`  ")
        elif kind == "fastq":
            lines.append(f"FASTQ corpus `{key}`: {c['raw_bytes']:,} B raw ({c.get('source_bytes', 0):,} B source), {c.get('n_records', 0):,} records, {c.get('n_bases', 0):,} bases, sha256 `{c.get('sha256', '')[:16]}…`  ")
        elif kind == "pod5":
            lines.append(f"POD5 corpus `{key}`: {c['raw_bytes']:,} B, {c.get('n_reads', 0)} reads, {c.get('n_samples', 0):,} samples, sha256 `{c.get('sha256', '')[:16]}…`  ")
        elif kind == "bam":
            lines.append(f"BAM corpus `{key}`: {c.get('source_bytes', 0):,} B BGZF ({c['raw_bytes']:,} B raw BAM), {c.get('n_records', 0):,} records, {c.get('n_bases', 0):,} bases, {c.get('n_mapped', 0):,} mapped / {c.get('n_unmapped', 0):,} unmapped, sha256 raw `{c.get('sha256', '')[:16]}…`  ")
        elif kind == "vcf":
            lines.append(f"VCF corpus `{key}`: {c.get('source_bytes', 0):,} B BGZF ({c['raw_bytes']:,} B raw VCF), {c.get('n_records', 0):,} records, {c.get('n_header_lines', 0)} header lines, {c.get('n_samples', 0)} samples, sha256 raw `{c.get('sha256', '')[:16]}…`  ")
        elif kind == "table":
            lines.append(f"TABLE corpus `{key}`: {c['raw_bytes']:,} B PQT0, {c.get('n_rows', 0):,} rows, {c.get('n_cols', 0)} columns, sha256 `{c.get('sha256', '')[:16]}…`  ")
        elif kind == "ref":
            lines.append(f"REF corpus `{key}`: {c['raw_bytes']:,} B FASTQ, {c.get('n_records', 0):,} records, {c.get('n_bases', 0):,} bases, sha256 `{c.get('sha256', '')[:16]}…`; ref `{spec.get('ref', '')}` {c.get('ref_bytes', 0):,} B, {c.get('ref_bases', 0):,} bases, sha256 `{c.get('ref_sha256', '')[:16]}…`  ")
        elif kind == "bed":
            lines.append(f"BED corpus `{key}`: {c.get('source_bytes', 0):,} B source ({c['raw_bytes']:,} B raw BED), {c.get('n_records', 0):,} lines, {c.get('n_header_lines', 0)} header lines, max {c.get('n_cols', 0)} columns, sha256 raw `{c.get('sha256', '')[:16]}…`  ")
        elif kind == "cram":
            lines.append(f"CRAM corpus `{key}`: {c.get('source_bytes', 0):,} B BGZF BAM input, {c.get('n_records', 0):,} records, {c.get('n_bases', 0):,} bases, sha256 input `{c.get('sha256', '')[:16]}…`; ref `{spec.get('ref', '')}` {c.get('ref_bytes', 0):,} B, sha256 `{c.get('ref_sha256', '')[:16]}…`; decoded SAM compared to samtools  ")
        elif kind in ("fast5", "slow5"):
            lines.append(f"{kind.upper()} corpus `{key}`: {c['raw_bytes']:,} B, sha256 `{c.get('sha256', '')[:16]}…`  ")
    lines.append("")

    def table_for(corpus_key: str):
        spec = CORPORA.get(corpus_key, {})
        kind = spec.get("kind", corpus_key)
        unit = spec.get("unit", "base")
        unit_label = ("bits/sample" if unit == "sample"
                      else "bits/record" if unit == "record"
                      else "bits/row" if unit == "row"
                      else "bits/line" if unit == "line"
                      else "bits/byte" if unit == "byte" else "bits/base")
        baselines = CORPUS_BASELINES.get(corpus_key, [])
        corpus_info = corpora.get(corpus_key)
        rows = [e for e in entries if e.get("corpus_key") == corpus_key]
        passed = [e for e in rows if e.get("status") == "pass"]
        failed = [e for e in rows if e.get("status") != "pass"]
        passed.sort(key=lambda e: ((e.get("corpus") or {}).get("bits_per_unit") or 1e9, e["experiment"]))
        failed.sort(key=lambda e: e["experiment"])
        title = f"## {kind.upper()} — `{corpus_key}`"
        if spec.get("desc"):
            title += f" ({spec['desc']})"
        lines.append(title)
        lines.append("")
        if not rows:
            lines.append("_No codecs tested on this corpus yet._")
            lines.append("")
            return
        hdr = (
            f"| Rank | Experiment | Codec | Compressed B | Ratio | {unit_label} | "
            "Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |"
        )
        sep = "|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|"
        lines.append(hdr)
        lines.append(sep)
        if corpus_info:
            if unit == "sample":
                units = corpus_info.get("n_samples")
            elif unit == "record":
                units = corpus_info.get("n_records")
            elif unit == "row":
                units = corpus_info.get("n_rows")
            elif unit == "line":
                units = corpus_info.get("n_records")
            elif unit == "byte":
                units = corpus_info.get("raw_bytes")
            else:
                units = corpus_info.get("n_bases")
            raw_basis = (corpus_info.get("source_bytes") if kind in ("bam", "vcf", "cram")
                         else corpus_info.get("raw_bytes"))
            for b in baselines:
                if b["bytes"] is None:
                    bps = b.get("bytes_per_sample")
                    bits = b.get("bits_per_sample")
                    ratio = (2.0 / bps) if bps else None
                    lines.append(
                        f"| — | _baseline_ | {b['name']} | — (bound) | {fmt(ratio, 2)}x | "
                        f"{fmt(bits, 3)} | — | — | — | — | — | baseline |"
                    )
                else:
                    bits = _bits_base_from_bytes(b["bytes"], units) if units else None
                    ratio = raw_basis / b["bytes"] if raw_basis else None
                    lines.append(
                        f"| — | _baseline_ | {b['name']} | {b['bytes']:,} | {fmt(ratio, 2)}x | "
                        f"{fmt(bits, 3)} | — | — | — | — | — | baseline |"
                    )
        rank = 0
        for e in passed:
            rank += 1
            c = e.get("corpus") or {}
            edge_s = _edge_summary(e)
            codec = e.get("adapter", {}).get("label") or e.get("adapter", {}).get("type", "?")
            enc_mark = "*" if c.get("enc_timing") == "internal" else ""
            dec_mark = "*" if c.get("dec_timing") == "internal" else ""
            comp_s = f"{c['comp_bytes']:,}" if c.get("comp_bytes") is not None else "—"
            ratio_s = f"{fmt(c.get('ratio'), 2)}x" if c.get("ratio") else "—"
            bits_s = fmt(c.get("bits_per_unit"), 3) if c.get("bits_per_unit") is not None else "—"
            rt_ok = c.get("roundtrip_ok")
            if kind in ("bam", "vcf"):
                rt_ok = rt_ok and c.get("bgzf_roundtrip_ok", False)
            elif kind == "bed" and CORPORA.get(corpus_key, {}).get("loader") == "bed_gz":
                rt_ok = rt_ok and c.get("bgzf_roundtrip_ok", False)
            rt_s = ("PASS" if rt_ok else "FAIL") if c else "—"
            lines.append(
                f"| {rank} | {e['experiment']} | {codec} | {comp_s} | "
                f"{ratio_s} | {bits_s} | "
                f"{fmt(c.get('enc_mb_s'), 1)}{enc_mark} | {fmt(c.get('dec_mb_s'), 1)}{dec_mark} | "
                f"{human_bytes(c.get('peak_rss_bytes')) if c.get('peak_rss_bytes') else '—'} | "
                f"{rt_s} | {edge_s} | PASS |"
            )
        for e in failed:
            c = e.get("corpus") or {}
            edge_s = _edge_summary(e)
            codec = e.get("adapter", {}).get("label") or e.get("adapter", {}).get("type", "?")
            comp_s = f"{c['comp_bytes']:,}" if c.get("comp_bytes") is not None else "—"
            ratio_s = f"{fmt(c.get('ratio'), 2)}x" if c.get("ratio") else "—"
            bits_s = fmt(c.get("bits_per_unit"), 3) if c.get("bits_per_unit") is not None else "—"
            enc_mark = "*" if c.get("enc_timing") == "internal" else ""
            dec_mark = "*" if c.get("dec_timing") == "internal" else ""
            lines.append(
                f"| — | {e['experiment']} | {codec} | {comp_s} | {ratio_s} | {bits_s} | "
                f"{fmt(c.get('enc_mb_s'), 1)}{enc_mark} | {fmt(c.get('dec_mb_s'), 1)}{dec_mark} | "
                f"{human_bytes(c.get('peak_rss_bytes')) if c.get('peak_rss_bytes') else '—'} | "
                f"{'PASS' if c.get('roundtrip_ok') else 'FAIL'} | {edge_s} | FAIL |"
            )
        lines.append("")

    for key in CORPUS_ORDER:
        if any(e.get("corpus_key") == key for e in entries) or key in corpora:
            table_for(key)

    # Edge case matrix per kind
    lines.append("## Edge-case matrix")
    lines.append("")
    any_matrix = False
    for kind in KINDS:
        kind_entries = [e for e in entries if e.get("kind") == kind and e.get("edge_cases")]
        if not kind_entries:
            continue
        any_matrix = True
        case_names: list[str] = []
        for e in kind_entries:
            for c in e["edge_cases"]:
                if c["name"] not in case_names:
                    case_names.append(c["name"])
        lines.append(f"### {kind.upper()} edge cases")
        lines.append("")
        lines.append("| Experiment | Corpus | " + " | ".join(case_names) + " |")
        lines.append("|---|---|" + "|".join(["---"] * len(case_names)) + "|")
        for e in sorted(kind_entries, key=lambda x: (x.get("corpus_key", ""), x["experiment"])):
            by_name = {c["name"]: c for c in e["edge_cases"]}
            cells = []
            for cn in case_names:
                c = by_name.get(cn)
                if c is None:
                    cells.append("—")
                elif c["status"] == "pass":
                    cells.append("PASS" if c.get("mode") in ("roundtrip", "sam-match") else "PASS(reject)")
                else:
                    cells.append("FAIL")
            lines.append(f"| {e['experiment']} | {e.get('corpus_key', '?')} | " + " | ".join(cells) + " |")
        lines.append("")
    if not any_matrix:
        lines.append("_No edge-case results yet._")
        lines.append("")

    # Failures and repro
    lines.append("## Failures and repro commands")
    lines.append("")
    any_fail = False
    project = Path(results.get("project", "."))
    for e in sorted(entries, key=lambda x: (x.get("corpus_key", ""), x["experiment"])):
        if e.get("status") == "pass":
            continue
        any_fail = True
        ad = e.get("adapter", {})
        ck = e.get("corpus_key", "?")
        lines.append(f"### {e['experiment']} ({e.get('kind', '?')} / `{ck}`) — {e.get('status', '?')}")
        lines.append("")
        if e.get("error"):
            lines.append(f"- Error: {e['error']}")
        for c in e.get("edge_cases", []):
            if c["status"] != "pass":
                lines.append(f"- Edge case `{c['name']}`: {c.get('detail', 'failed')}")
        for c in e.get("extra_checks", []):
            if c["status"] != "pass":
                lines.append(f"- Extra check `{c['name']}`: {c.get('detail', 'failed')}")
        lines.append("")
        lines.append("```sh")
        lines.extend(_repro_lines(ad, ck, project))
        exp_path = ad.get("path", "")
        if e["experiment"].startswith("integrated"):
            exp_arg = e["experiment"]
        else:
            try:
                rel = str(Path(exp_path).resolve().relative_to((project / "experiments").resolve()))
                exp_arg = rel
            except (ValueError, OSError):
                exp_arg = exp_path or e["experiment"]
        lines.append(f"# full conformance for this experiment")
        lines.append(f"tools/conformance.sh --experiment {exp_arg} --corpus {ck}")
        lines.append("```")
        lines.append("")
    for name, pf in sorted(results.get("probe_failures", {}).items()):
        any_fail = True
        lines.append(f"### {name} ({pf.get('kind', '?')}) — protocol probe failed")
        lines.append("")
        lines.append(f"- Error: {pf.get('error')}")
        lines.append(f"- Bench: `{pf.get('bench')}`")
        lines.append("")
        lines.append("```sh")
        cmd = pf.get("cmd")
        if cmd:
            shown = []
            for i, tok in enumerate(cmd):
                if i == 0:
                    try:
                        tok = "./" + str(Path(tok).resolve().relative_to(project.resolve()))
                    except (ValueError, OSError):
                        pass
                shown.append(tok)
            kind = pf.get("kind")
            if kind == "fastq":
                lines.append(f"gzip -dc corpora/gm24631_271.fastq.gz | {' '.join(shown)} > /dev/null")
            elif kind == "pod5":
                lines.append(f"{' '.join(shown)} < corpora/wave2/plasmid_556.pod5 > /dev/null")
            elif kind == "bam":
                lines.append(f"gzip -dc corpora/wave2/demo_tumor.bam | {' '.join(shown)} > /dev/null")
            elif kind == "ref":
                lines.append(f"samtools fastq -T '*' corpora/wave2/demo_tumor.bam | {' '.join(shown)} > /dev/null")
            else:
                lines.append(f"{' '.join(shown)} < corpora/signal_subset.ontr > /dev/null")
        lines.append(f"tools/conformance.sh --experiment {name} --list")
        if not cmd:
            lines.append("# bench must implement: <bench> encode / <bench> decode over stdin/stdout (stdio-v1)")
        lines.append("```")
        lines.append("")
    if not any_fail:
        lines.append("_No failures._")
        lines.append("")

    # Skipped / not-yet-conformant experiments
    skipped = results.get("skipped", {})
    if skipped:
        lines.append("## Skipped experiments")
        lines.append("")
        lines.append("| Experiment | Reason |")
        lines.append("|---|---|")
        for name, reason in sorted(skipped.items()):
            lines.append(f"| {name} | {reason} |")
        lines.append("")

    lines.append("## Notes")
    lines.append("")
    lines.append("- `*` MB/s values are codec-only times reported by the bench binary (`ontz-bench encode_ns=<u64>` / `decode_ns=<u64>` on stderr, measured around `encode_into`/`decode_into`). Unmarked values are end-to-end wall time including pipe I/O. `results.json` also records wall and child-CPU times for every run.")
    lines.append("- `bits/sample = compressed_bytes * 8 / samples`; `bits/base = compressed_bytes * 8 / bases` (per-corpus unit counts are in the corpus summary lines above and in `results.json`).")
    lines.append("- Baseline numbers are from `docs/BENCHMARKS.md` and E2's Wave 2 baseline measurements (same host).")
    lines.append("- Full structured results: `results.json` in this directory.")
    lines.append("")
    return "\n".join(lines)


# ---------------------------------------------------------------------------
# main
# ---------------------------------------------------------------------------

def cli_codec_supported(cli: Path, codec: str) -> bool:
    r = run_child([str(cli), "enc", "--codec", codec, "-", "-"], b"", timeout=15.0)
    err = r.stderr.decode(errors="replace")
    if "unknown codec" in err:
        return False
    if r.returncode == 2 and ("unknown option" in err or "unknown flag" in err):
        return False
    return True


def cli_flag_supported(cli: Path, flag: str) -> bool:
    r = run_child([str(cli), "enc", "--codec", "fastq", flag, "/nonexistent-ontzip-probe", "-", "-"],
                  b"", timeout=15.0)
    err = r.stderr.decode(errors="replace")
    return not ("unknown option" in err or "unknown flag" in err)


def discover_integrated(project: Path, work_dir: Path, timeout: float,
                        kind_filter: str | None = None,
                        wave2: bool = False) -> list[tuple[str, Path, list[Adapter], str | None, dict | None]]:
    """Integrated root src/<kind> modules and build/ontzip CLI (Wave 1 + Wave 2)."""
    out: list[tuple[str, Path, list[Adapter], str | None, dict | None]] = []
    if kind_filter in KINDS:
        kinds = [kind_filter]
    elif kind_filter == "both":
        kinds = ["signal", "fastq"]
    else:
        kinds = list(KINDS)

    def corpora_for(kind: str) -> list[str]:
        c = [DEFAULT_CORPUS_FOR_KIND[kind]]
        for k, v in CORPORA.items():
            if v["kind"] != kind or k in c:
                continue
            if kind in ("pod5", "ref") or v["wave"] >= 4 or (wave2 and v["wave"] >= 2):
                c.append(k)
        return c

    pairs = find_codec_pairs(project)
    for kind in kinds:
        if kind == "ref":
            continue  # ref mode is CLI-only (needs --ref side input)
        name = f"integrated-{kind}"
        src_file = project / "src" / kind / "codec.blood"
        if not src_file.is_file():
            if kind in ("signal", "fastq"):
                out.append((name, project, [], f"src/{kind}/codec.blood not present", None))
            continue
        pair = None
        for pr in pairs:
            if pr["kind_hint"] == kind and pr["ns"] == f"ontzip.{kind}.codec":
                pair = pr
                break
        if pair is None:
            for pr in pairs:
                if pr["kind_hint"] == kind:
                    pair = pr
                    break
        if pair is None:
            out.append((name, project, [], f"src/{kind}/codec.blood has no encode_into/decode_into pair", None))
            continue
        bench, note = build_blood_harness(project, work_dir / "integrated", timeout=min(timeout, 600.0),
                                          fns=pair, name=name)
        if bench is None:
            out.append((name, project, [], f"blood harness: {note}", None))
            continue
        ad = Adapter(project, kind, bench, ["encode"], ["decode"], "blood-harness",
                     name=name, label=f"src/{kind}", notes=note, corpora=corpora_for(kind))
        ok, why = probe_protocol(ad, timeout=min(timeout, 60.0), work_dir=work_dir)
        if not ok:
            out.append((name, project, [], None, {
                "kind": kind, "bench": str(bench), "tried": [str(bench)],
                "cmd": [str(bench), "encode"],
                "error": f"protocol probe failed: {why}",
            }))
            continue
        out.append((name, project, [ad], None, None))

    cli = project / "build" / "ontzip"
    if is_executable_file(cli):
        def add_cli(name: str, kind: str, enc_args: list[str], dec_args: list[str],
                    label: str, notes: str, corpora: list[str] | None = None,
                    record_probe_fail: bool = True, ad_timeout: float | None = None,
                    file_input: bool = False, decode_output: str = "raw",
                    expected_bytes: int | None = None, expected_magic: str | None = None):
            ad = Adapter(project, kind, cli, enc_args, dec_args, "binary",
                         name=name, label=label, notes=notes,
                         corpora=corpora or corpora_for(kind), timeout=ad_timeout,
                         file_input=file_input, decode_output=decode_output,
                         expected_bytes=expected_bytes, expected_magic=expected_magic)
            ok, why = probe_protocol(ad, timeout=min(timeout, 60.0), work_dir=work_dir)
            if not ok:
                if record_probe_fail:
                    out.append((name, project, [], None, {
                        "kind": kind, "bench": str(cli), "tried": [str(cli)],
                        "cmd": [str(cli)] + list(enc_args),
                        "error": f"protocol probe failed: {why}",
                    }))
            else:
                out.append((name, project, [ad], None, None))

        if "signal" in kinds:
            sig_codecs = ["signal-scm", "signal-edge", "signal-fast", "signal-levels",
                          "signal-rice", "signal-speed", "signal-speed-rice",
                          "signal-scm2", "signal-simd", "signal-cluster"]
            for codec in sig_codecs:
                if not cli_codec_supported(cli, codec):
                    continue
                threads = (1, 4) if codec == "signal-scm" else (4,)
                for t in threads:
                    if codec == "signal-scm":
                        name = f"integrated-cli-signal-{t}t"
                    else:
                        name = f"integrated-cli-{codec}-{t}t"
                    add_cli(name, "signal",
                            ["enc", "--codec", codec, "--threads", str(t)],
                            ["dec", "--threads", str(t)],
                            f"ontzip-cli {codec} {t}t",
                            f"build/ontzip container, --codec {codec}, --threads {t}",
                            corpora_for("signal"))
        if "fastq" in kinds and (project / "src" / "fastq" / "codec.blood").is_file():
            for t in (1, 4):
                name = f"integrated-cli-fastq-{t}t"
                add_cli(name, "fastq",
                        ["enc", "--codec", "fastq", "--threads", str(t)],
                        ["dec", "--threads", str(t)],
                        f"ontzip-cli fastq {t}t",
                        f"build/ontzip container, --codec fastq, --threads {t}",
                        corpora_for("fastq"))
            for bs, t in (("32M", 1), ("32M", 4), ("16M", 4), ("64M", 4)):
                name = f"integrated-cli-fastq-{t}t-{bs.lower()}"
                add_cli(name, "fastq",
                        ["enc", "--codec", "fastq", "--block-size", bs, "--threads", str(t)],
                        ["dec", "--threads", str(t)],
                        f"ontzip-cli fastq {bs} {t}t",
                        f"build/ontzip container, --block-size {bs}, --threads {t}",
                        corpora_for("fastq"))
            for codec in ("fastq-cons", "fqz5"):
                if not cli_codec_supported(cli, codec):
                    continue
                for t in (1, 4):
                    name = f"integrated-cli-{codec}-{t}t"
                    add_cli(name, "fastq",
                            ["enc", "--codec", codec, "--threads", str(t)],
                            ["dec", "--threads", str(t)],
                            f"ontzip-cli {codec} {t}t",
                            f"build/ontzip container, --codec {codec}, --threads {t}",
                            corpora_for("fastq"),
                            ad_timeout=7200.0 if t == 1 else 5400.0)
                break
        if "pod5" in kinds:
            for codec in ("pod5", "pod5-native"):
                if not cli_codec_supported(cli, codec):
                    continue
                for t in (1, 4):
                    name = f"integrated-cli-{codec}-{t}t"
                    add_cli(name, "pod5",
                            ["enc", "--codec", codec, "--threads", str(t)],
                            ["dec", "--threads", str(t)],
                            f"ontzip-cli {codec} {t}t",
                            f"build/ontzip container, --codec {codec}, --threads {t}",
                            corpora_for("pod5"))
                break
        if "bam" in kinds:
            for codec in ("bam", "sam"):
                if not cli_codec_supported(cli, codec):
                    continue
                for t in (1, 4):
                    name = f"integrated-cli-{codec}-{t}t"
                    add_cli(name, "bam",
                            ["enc", "--codec", codec, "--threads", str(t)],
                            ["dec", "--threads", str(t)],
                            f"ontzip-cli {codec} {t}t",
                            f"build/ontzip container, --codec {codec}, --threads {t}",
                            corpora_for("bam"))
                if cli_flag_supported(cli, "--ref"):
                    for t in (1, 4):
                        name = f"integrated-cli-{codec}-ref-{t}t"
                        add_cli(name, "bam",
                                ["enc", "--codec", codec, "--ref", "{ref}", "--threads", str(t)],
                                ["dec", "--ref", "{ref}", "--threads", str(t)],
                                f"ontzip-cli {codec} --ref {t}t",
                                f"build/ontzip container, --codec {codec} --ref, --threads {t}",
                                corpora_for("bam"))
                break
            if cli_codec_supported(cli, "bam2"):
                for t in (1, 4):
                    name = f"integrated-cli-bam2-{t}t"
                    add_cli(name, "bam",
                            ["enc", "--codec", "bam2", "--threads", str(t)],
                            ["dec", "--threads", str(t)],
                            f"ontzip-cli bam2 {t}t",
                            f"build/ontzip container, --codec bam2, --threads {t}",
                            corpora_for("bam"),
                            ad_timeout=7200.0)
                if cli_flag_supported(cli, "--ref"):
                    for t in (1, 4):
                        name = f"integrated-cli-bam2-ref-{t}t"
                        add_cli(name, "bam",
                                ["enc", "--codec", "bam2", "--ref", "{ref}", "--threads", str(t)],
                                ["dec", "--ref", "{ref}", "--threads", str(t)],
                                f"ontzip-cli bam2 --ref {t}t",
                                f"build/ontzip container, --codec bam2 --ref, --threads {t}",
                                corpora_for("bam"),
                                ad_timeout=7200.0)
        if "vcf" in kinds:
            for codec in ("vcf",):
                if not cli_codec_supported(cli, codec):
                    continue
                for t in (1, 4):
                    name = f"integrated-cli-{codec}-{t}t"
                    add_cli(name, "vcf",
                            ["enc", "--codec", codec, "--threads", str(t)],
                            ["dec", "--threads", str(t)],
                            f"ontzip-cli {codec} {t}t",
                            f"build/ontzip container, --codec {codec}, --threads {t}",
                            corpora_for("vcf"))
        if "bed" in kinds and cli_codec_supported(cli, "bed"):
            add_cli("integrated-cli-bed-4t", "bed",
                    ["enc", "--codec", "bed", "--threads", "4"],
                    ["dec", "--threads", "4"],
                    "ontzip-cli bed 4t",
                    "build/ontzip container, --codec bed (BEDZ v2), --threads 4",
                    corpora_for("bed"), ad_timeout=1200.0)
        if "cram" in kinds and cli_codec_supported(cli, "cram"):
            add_cli("integrated-cli-cram-4t", "cram",
                    ["enc", "--codec", "cram", "--ref", "{ref}", "--threads", "4"],
                    ["dec", "--ref", "{ref}", "--threads", "4"],
                    "ontzip-cli cram 4t",
                    "build/ontzip container, --codec cram (CRAM v3.1 v2), --ref, --threads 4",
                    corpora_for("cram"), ad_timeout=5400.0, file_input=True,
                    decode_output="sam")
        if "signal" in kinds and cli_codec_supported(cli, "signal-sf"):
            add_cli("integrated-cli-signal-sf-ss-4t", "signal",
                    ["enc", "--codec", "signal-sf", "--model",
                     "src/signal/sf/models/model_ss_128.sfm", "--sf-lr", "0.003",
                     "--threads", "4"],
                    ["dec", "--threads", "4"],
                    "ontzip-cli signal-sf ss_128 4t",
                    "build/ontzip container, --codec signal-sf (SF v3), model_ss_128.sfm, --sf-lr 0.003",
                    ["signal"], ad_timeout=3600.0, file_input=True,
                    expected_bytes=55_669_815, expected_magic="SF01")
        if "pod5" in kinds and cli_codec_supported(cli, "signal-sf"):
            add_cli("integrated-cli-signal-sf-plasmid-4t", "pod5",
                    ["enc", "--codec", "signal-sf", "--model",
                     "src/signal/sf/models/model_fast64.sfm", "--threads", "4"],
                    ["dec", "--threads", "4"],
                    "ontzip-cli signal-sf fast64 4t",
                    "build/ontzip container, --codec signal-sf (SF v3), model_fast64.sfm (POD5)",
                    ["pod5"], ad_timeout=5400.0, file_input=True,
                    expected_bytes=502_486_508, expected_magic="P5MD")
            add_cli("integrated-cli-signal-sf-plasmid-v3-8t", "pod5",
                    ["enc", "--codec", "signal-sf", "--model",
                     "src/signal/sf/models/model_plasmid_v3.sfm",
                     "--sf-ad-lr-w", "0.000001", "--sf-ad-group-mode", "1",
                     "--threads", "8"],
                    ["dec", "--threads", "8"],
                    "ontzip-cli signal-sf plasmid_v3 8t",
                    "build/ontzip container, --codec signal-sf (SF v3), model_plasmid_v3.sfm, "
                    "--sf-ad-lr-w 1e-6 --sf-ad-group-mode 1 (POD5)",
                    ["pod5"], ad_timeout=21600.0, file_input=True,
                    expected_bytes=498_773_529, expected_magic="P5MD")
            add_cli("integrated-cli-signal-sf-chrom-4t", "pod5",
                    ["enc", "--codec", "signal-sf", "--model",
                     "src/signal/sf/models/model_chrom_128.sfm", "--sf-lr", "0.003",
                     "--threads", "4"],
                    ["dec", "--threads", "4"],
                    "ontzip-cli signal-sf chrom_128 4t",
                    "build/ontzip container, --codec signal-sf (SF v3), model_chrom_128.sfm, --sf-lr 0.003",
                    ["pod5_wave1"], ad_timeout=5400.0, file_input=True,
                    expected_bytes=226_750_552, expected_magic="P5MD")
        if "signal" in kinds and cli_codec_supported(cli, "signal-fst2"):
            add_cli("integrated-cli-signal-fst2-4t", "signal",
                    ["enc", "--codec", "signal-fst2", "--block-size", "8M", "--threads", "4"],
                    ["dec", "--threads", "4"],
                    "ontzip-cli signal-fst2 8M 4t",
                    "build/ontzip container, --codec signal-fst2 (FST2, codec ID 1), --block-size 8M, "
                    "--threads 4",
                    ["signal"], ad_timeout=3600.0, file_input=True,
                    expected_bytes=56_578_012, expected_magic="FST2")
        if "pod5" in kinds and cli_codec_supported(cli, "signal-fst2"):
            add_cli("integrated-cli-pod5-fst2-plasmid-4t", "pod5",
                    ["enc", "--codec", "pod5", "--signal-mode", "fst2", "--block-size", "8M",
                     "--threads", "4"],
                    ["dec", "--threads", "4"],
                    "ontzip-cli pod5 fst2 8M 4t",
                    "build/ontzip container, --codec pod5 --signal-mode fst2 (FST2 blocks), "
                    "--block-size 8M, --threads 4 (POD5)",
                    ["pod5"], ad_timeout=5400.0, file_input=True,
                    expected_bytes=516_167_464, expected_magic="P5MD")
            add_cli("integrated-cli-pod5-fst2-chrom-4t", "pod5",
                    ["enc", "--codec", "pod5", "--signal-mode", "fst2", "--block-size", "8M",
                     "--threads", "4"],
                    ["dec", "--threads", "4"],
                    "ontzip-cli pod5 fst2 8M 4t",
                    "build/ontzip container, --codec pod5 --signal-mode fst2 (FST2 blocks), "
                    "--block-size 8M, --threads 4 (POD5 wave1)",
                    ["pod5_wave1"], ad_timeout=5400.0, file_input=True,
                    expected_bytes=231_325_124, expected_magic="P5MD")
        if "fastq" in kinds and cli_codec_supported(cli, "fastq-nn"):
            # Wave 14A: expected_bytes are for Apple SME hosts (default --threads 4 -> T=128).
            # Non-SME hosts and ONTZIP_SME=0 write the canonical T=4 containers
            # (gm 76_417_107, zymo 155_009_073, 16s 270_169_721; v2 gm unchanged 77_933_887).
            add_cli("integrated-cli-fastq-nn-gm-4t", "fastq_nn",
                    ["enc", "--codec", "fastq-nn", "--threads", "4"],
                    ["dec", "--threads", "4"],
                    "ontzip-cli fastq-nn gm 4t",
                    "build/ontzip container, --codec fastq-nn (FQZ10, FQZ9 magic), built-in gm model "
                    "(gm_fast2_dim2n_h192_all)",
                    ["fastq"], ad_timeout=5400.0,
                    expected_bytes=76_418_655, expected_magic="FQZ9")
            add_cli("integrated-cli-fastq-nn-zymo-4t", "fastq_nn",
                    ["enc", "--codec", "fastq-nn", "--model",
                     "models/zymo_fast2_dim2n_h192_all.bin", "--threads", "4"],
                    ["dec", "--threads", "4"],
                    "ontzip-cli fastq-nn zymo 4t",
                    "build/ontzip container, --codec fastq-nn (FQZ10, FQZ9 magic), "
                    "models/zymo_fast2_dim2n_h192_all.bin",
                    ["fastq_zymo"], ad_timeout=5400.0,
                    expected_bytes=155_010_632, expected_magic="FQZ9")
            add_cli("integrated-cli-fastq-nn-16s-4t", "fastq_nn",
                    ["enc", "--codec", "fastq-nn", "--model",
                     "models/16s_fast2x2_h192_all.bin", "--threads", "4"],
                    ["dec", "--threads", "4"],
                    "ontzip-cli fastq-nn 16s 4t",
                    "build/ontzip container, --codec fastq-nn (FQZ10, FQZ9 magic), "
                    "models/16s_fast2x2_h192_all.bin",
                    ["fastq_16s"], ad_timeout=7200.0,
                    expected_bytes=270_171_281, expected_magic="FQZ9")
            add_cli("integrated-cli-fastq-nn-v2-gm-4t", "fastq_nn",
                    ["enc", "--codec", "fastq-nn", "--random-access", "--threads", "4"],
                    ["dec", "--threads", "4"],
                    "ontzip-cli fastq-nn v2 gm 4t",
                    "build/ontzip container, --codec fastq-nn --random-access (FQZ10 v2, FQZ9 magic), "
                    "built-in gm model (gm_fast2_dim2n_h192_all)",
                    ["fastq"], ad_timeout=5400.0,
                    expected_bytes=77_933_887, expected_magic="FQZ9")
        if "fast5" in kinds and cli_codec_supported(cli, "fast5"):
            add_cli("integrated-cli-fast5-4t", "fast5",
                    ["enc", "--codec", "fast5", "--threads", "4"],
                    ["dec", "--threads", "4"],
                    "ontzip-cli fast5 4t",
                    "build/ontzip container, --codec fast5 (F5Z2), --threads 4",
                    corpora_for("fast5"), ad_timeout=1800.0)
            if cli_codec_supported(cli, "fast5-sf"):
                add_cli("integrated-cli-fast5-sf-4t", "fast5",
                        ["enc", "--codec", "fast5-sf", "--model",
                         "models/model_paf_fast5_fast64.sfm", "--threads", "4"],
                        ["dec", "--threads", "4"],
                        "ontzip-cli fast5-sf 4t",
                        "build/ontzip container, --codec fast5-sf (F5Z3), model_paf_fast5_fast64.sfm",
                        ["fast5_paf"], ad_timeout=1800.0)
        if "slow5" in kinds and cli_codec_supported(cli, "slow5"):
            add_cli("integrated-cli-slow5-4t", "slow5",
                    ["enc", "--codec", "slow5", "--threads", "4"],
                    ["dec", "--threads", "4"],
                    "ontzip-cli slow5 4t",
                    "build/ontzip container, --codec slow5 (B5Z2), --threads 4",
                    ["slow5_test1"], ad_timeout=1800.0)
            if cli_codec_supported(cli, "blow5"):
                add_cli("integrated-cli-blow5-4t", "slow5",
                        ["enc", "--codec", "blow5", "--threads", "4"],
                        ["dec", "--threads", "4"],
                        "ontzip-cli blow5 4t",
                        "build/ontzip container, --codec blow5 (B5Z2), --threads 4",
                        ["blow5_uhr", "blow5_paf"], ad_timeout=5400.0)
            if cli_codec_supported(cli, "blow5-sf"):
                add_cli("integrated-cli-blow5-sf-uhr-4t", "slow5",
                        ["enc", "--codec", "blow5-sf", "--model",
                         "models/model_uhr_fast64.sfm", "--sf-lr", "0.003",
                         "--sf-bias-mode", "15", "--threads", "4"],
                        ["dec", "--threads", "4"],
                        "ontzip-cli blow5-sf uhr 4t",
                        "build/ontzip container, --codec blow5-sf (B5Z3), model_uhr_fast64.sfm",
                        ["blow5_uhr"], ad_timeout=7200.0)
                add_cli("integrated-cli-blow5-sf-paf-4t", "slow5",
                        ["enc", "--codec", "blow5-sf", "--model",
                         "models/model_paf_blow5_fast64.sfm", "--threads", "4"],
                        ["dec", "--threads", "4"],
                        "ontzip-cli blow5-sf paf 4t",
                        "build/ontzip container, --codec blow5-sf (B5Z3), model_paf_blow5_fast64.sfm",
                        ["blow5_paf"], ad_timeout=2400.0)
        if "table" in kinds:
            r = run_child([str(cli), "table", "enc", "--mode", "auto", "-", "-"], b"", timeout=15.0)
            if "unknown command" not in r.stderr.decode(errors="replace"):
                for mode in ("auto", "columnar"):
                    name = f"integrated-cli-table-{mode}-4t"
                    add_cli(name, "table",
                            ["table", "enc", "--mode", mode],
                            ["table", "dec"],
                            f"ontzip-cli table {mode} 4t",
                            f"build/ontzip table enc --mode {mode} / table dec (PQTZ)",
                            corpora_for("table"))
        if "ref" in kinds and (project / "src" / "fastq" / "codec.blood").is_file():
            if cli_flag_supported(cli, "--ref"):
                for codec, threads in (("fastq", (1, 4)), ("auto", (4,))):
                    for t in threads:
                        name = f"integrated-cli-ref-{codec}-{t}t"
                        add_cli(name, "ref",
                                ["enc", "--codec", codec, "--ref", "{ref}", "--threads", str(t)],
                                ["dec", "--ref", "{ref}", "--threads", str(t)],
                                f"ontzip-cli {codec} --ref {t}t",
                                f"build/ontzip container, --codec {codec} --ref, --threads {t}",
                                corpora_for("ref"))
        name = "integrated-cli-auto-4t"
        ads: list[Adapter] = []
        pf = None
        for kind in kinds:
            if kind not in ("signal", "fastq", "pod5", "bam", "vcf", "bed"):
                continue
            if kind == "fastq" and not (project / "src" / "fastq" / "codec.blood").is_file():
                continue
            if kind == "pod5" and not cli_codec_supported(cli, "pod5"):
                continue
            if kind == "bam" and not cli_codec_supported(cli, "bam"):
                continue
            if kind == "bed" and not cli_codec_supported(cli, "bed"):
                continue
            ad = Adapter(project, kind, cli,
                         ["enc", "--codec", "auto", "--threads", "4"],
                         ["dec", "--threads", "4"], "binary",
                         name=name, label="ontzip-cli auto 4t",
                         notes="build/ontzip container, --codec auto, --threads 4",
                         corpora=corpora_for(kind))
            ok, why = probe_protocol(ad, timeout=min(timeout, 60.0), work_dir=work_dir)
            if ok:
                ads.append(ad)
            elif kind in ("signal", "fastq") and pf is None:
                pf = {"kind": kind, "bench": str(cli), "tried": [str(cli)],
                      "cmd": [str(cli)] + list(ad.encode_args),
                      "error": f"protocol probe failed: {why}"}
        if ads:
            out.append((name, project, ads, None, None))
        elif pf:
            out.append((name, project, [], None, pf))
    return out


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="ONTZ codec conformance + leaderboard runner")
    ap.add_argument("--project", default=str(Path(__file__).resolve().parent.parent))
    ap.add_argument("--experiment", action="append", default=[],
                    help="experiment name or path (repeatable; default: all)")
    ap.add_argument("--all", action="store_true", help="test all experiments (default)")
    ap.add_argument("--kind", choices=["signal", "fastq", "fastq_nn", "pod5", "bam", "vcf", "table", "ref",
                                        "bed", "cram", "fast5", "slow5", "both"], default=None)
    ap.add_argument("--corpus", action="append", default=[],
                    help="corpus key(s) to run (repeatable or comma-separated; e.g. fastq_zymo, pod5, bam)")
    ap.add_argument("--wave2", action="store_true",
                    help="also run integrated codecs on all Wave 2 corpora of their kind")
    ap.add_argument("--bench", default=None, help="explicit bench binary for a single experiment")
    ap.add_argument("--no-edge", action="store_true", help="skip edge cases")
    ap.add_argument("--no-corpus", action="store_true", help="skip corpus run (edge cases only)")
    ap.add_argument("--no-bgzf-check", action="store_true",
                    help="skip the BGZF .bam input round-trip check for bam corpora")
    ap.add_argument("--timeout", type=float, default=600.0, help="per-process timeout seconds")
    ap.add_argument("--repeat", type=int, default=1, help="corpus runs (best wall time reported)")
    ap.add_argument("--out-dir", default=str(DEFAULT_OUT_DIR))
    ap.add_argument("--work-dir", default=str(DEFAULT_WORK_DIR))
    ap.add_argument("--json", action="store_true", help="print JSON summary to stdout")
    ap.add_argument("--reset", action="store_true", help="clear previous results")
    ap.add_argument("--list", action="store_true", help="list discovered experiments and exit")
    ap.add_argument("--quiet", action="store_true")
    ap.add_argument("--selftest", action="store_true", help="run runner self-tests")
    ap.add_argument("--no-integrated", action="store_true",
                    help="skip integrated src/signal, src/fastq and build/ontzip CLI")
    args = ap.parse_args(argv)

    project = Path(args.project).resolve()
    out_dir = Path(args.out_dir).expanduser().resolve()
    work_dir = Path(args.work_dir).expanduser().resolve()
    out_dir.mkdir(parents=True, exist_ok=True)
    work_dir.mkdir(parents=True, exist_ok=True)
    try:
        os.chdir(project)
    except OSError:
        pass

    if args.selftest:
        return run_selftest(project, out_dir, work_dir, args)

    # select experiments (integrated-* names select root src/ modules / CLI)
    exp_specs = [s for s in args.experiment if not (s == "integrated" or s.startswith("integrated-"))]
    integrated_specs = [s for s in args.experiment if s == "integrated" or s.startswith("integrated-")]
    if args.experiment and not exp_specs and not integrated_specs:
        exp_specs = list(args.experiment)
    if exp_specs:
        exp_dirs = []
        for spec in exp_specs:
            p = Path(spec)
            if not p.is_absolute():
                cand = project / "experiments" / spec
                if cand.is_dir():
                    p = cand
                else:
                    p = project / spec
            p = p.resolve()
            if not p.is_dir():
                print(f"error: experiment not found: {spec}", file=sys.stderr)
                return 2
            exp_dirs.append(p)
    elif not args.experiment:
        exp_dirs = discover_experiments(project)
    else:
        exp_dirs = []

    if args.bench and len(exp_dirs) != 1:
        print("error: --bench requires exactly one --experiment", file=sys.stderr)
        return 2

    # resolve adapters
    resolved: list[tuple[str, Path, list[Adapter], str | None, dict | None]] = []
    for d in exp_dirs:
        adapters, skip, probe_fail = resolve_adapter(d, args.kind, args.bench, work_dir, args.timeout)
        resolved.append((d.name, d, adapters, skip, probe_fail))

    if not args.no_integrated and (not args.experiment or integrated_specs):
        integrated = discover_integrated(project, work_dir, args.timeout, args.kind,
                                         wave2=args.wave2)
        if integrated_specs:
            for entry in integrated:
                if entry[0] in integrated_specs or "integrated" in integrated_specs:
                    resolved.append(entry)
        else:
            resolved.extend(integrated)

    requested_corpora: list[str] = []
    for c in args.corpus:
        requested_corpora.extend([x.strip() for x in c.split(",") if x.strip()])
    for c in requested_corpora:
        if c not in CORPORA:
            print(f"error: unknown corpus {c!r} (known: {', '.join(CORPUS_ORDER)})", file=sys.stderr)
            return 2
    if requested_corpora:
        filtered = []
        for key, d, adapters, skip, probe_fail in resolved:
            if probe_fail or skip:
                filtered.append((key, d, adapters, skip, probe_fail))
                continue
            kept = []
            for ad in adapters:
                ad.corpora = [c for c in requested_corpora
                              if CORPORA[c]["kind"] == ad.kind
                              or (ad.kind == "fastq_nn" and CORPORA[c]["kind"] == "fastq")]
                if ad.corpora:
                    kept.append(ad)
            if kept:
                filtered.append((key, d, kept, None, None))
        resolved = filtered

    if args.list:
        for key, d, adapters, skip, probe_fail in resolved:
            if probe_fail:
                print(f"{key}: PROBE FAIL ({probe_fail['error']})")
            elif skip:
                print(f"{key}: SKIP ({skip})")
            else:
                for ad in adapters:
                    print(f"{key}: {ad.kind} corpora={ad.corpora} via {ad.source} {ad.bench} "
                          f"encode={ad.encode_args} decode={ad.decode_args}")
        return 0

    results_path = out_dir / "results.json"
    if args.reset and results_path.exists():
        results_path.unlink()
    results = {
        "schema": SCHEMA,
        "updated_at": now_iso(),
        "project": str(project),
        "corpora": {},
        "experiments": {},
        "skipped": {},
        "probe_failures": {},
    }
    if results_path.is_file():
        try:
            old = json.loads(results_path.read_text())
            if old.get("schema") == SCHEMA:
                results = old
                results["project"] = str(project)
        except (OSError, json.JSONDecodeError):
            pass
    results.setdefault("corpora", {})
    results.setdefault("experiments", {})
    results.setdefault("skipped", {})
    results.setdefault("probe_failures", {})
    _bpath = project / "build" / "ontzip"
    if _bpath.is_file():
        import datetime as _dt
        results["build"] = {
            "path": "build/ontzip",
            "sha256": sha256_file(_bpath),
            "size": _bpath.stat().st_size,
            "mtime": _dt.datetime.fromtimestamp(_bpath.stat().st_mtime, _dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        }
    if not args.experiment:
        # full scan: drop stale entries for experiments that no longer exist
        results["experiments"] = {}
        results["skipped"] = {}
        results["probe_failures"] = {}

    corpus_cache: dict = {}
    any_fail = False
    tested = 0
    for key, d, adapters, skip, probe_fail in resolved:
        if probe_fail:
            results["probe_failures"][key] = probe_fail
            results["skipped"].pop(key, None)
            any_fail = True
            if not args.quiet:
                print(f"[FAIL] {key}: {probe_fail['error']}")
            continue
        if skip:
            results["probe_failures"].pop(key, None)
            if is_codec_candidate(d) or key.startswith("integrated"):
                results["skipped"][key] = skip
                if not args.quiet:
                    print(f"[skip] {key}: {skip}")
            else:
                results["skipped"].pop(key, None)
            continue
        results["skipped"].pop(key, None)
        results["probe_failures"].pop(key, None)
        exp_entries = []
        for ad in adapters:
            first_entry = None
            for ck in ad.corpora:
                if not args.quiet:
                    print(f"[run ] {key} ({ad.kind}/{ck}) via {ad.source}: {ad.bench} "
                          f"{' '.join(ad.encode_args)}", flush=True)
                run_edges_here = (not args.no_edge) and (first_entry is None)
                entry = test_adapter(ad, project, corpus_cache, args.timeout, args.repeat,
                                     run_edges_here, not args.no_corpus, corpus_key=ck,
                                     work_dir=work_dir, run_bgzf=not args.no_bgzf_check)
                if first_entry is not None and not args.no_edge:
                    entry["edge_cases"] = [dict(c) for c in first_entry.get("edge_cases", [])]
                    if entry["status"] == "pass" and any(
                            c["status"] != "pass" for c in entry["edge_cases"]):
                        entry["status"] = "fail"
                        entry["error"] = "edge cases failed: " + ", ".join(
                            c["name"] for c in entry["edge_cases"] if c["status"] != "pass")
                if first_entry is None:
                    first_entry = entry
                exp_entries.append(entry)
                tested += 1
                if entry["status"] != "pass":
                    any_fail = True
                if not args.quiet:
                    c = entry.get("corpus")
                    if c and c.get("roundtrip_ok"):
                        print(
                            f"       {c['comp_bytes']:,} B  ratio {fmt(c.get('ratio'), 2)}x  "
                            f"{fmt(c.get('bits_per_unit'), 3)} bits/{c['unit_name']}  "
                            f"enc {fmt(c.get('enc_mb_s'), 1)} MB/s  dec {fmt(c.get('dec_mb_s'), 1)} MB/s  "
                            f"rss {human_bytes(c.get('peak_rss_bytes'))}  "
                            f"edges {sum(1 for x in entry['edge_cases'] if x['status'] == 'pass')}/{len(entry['edge_cases'])}"
                        )
                    if entry["status"] != "pass":
                        print(f"       FAIL: {entry.get('error')}", flush=True)
                        for ec in entry.get("edge_cases", []):
                            if ec["status"] != "pass":
                                print(f"       edge {ec['name']}: {ec['detail']}", flush=True)
                        for ec in entry.get("extra_checks", []):
                            if ec["status"] != "pass":
                                print(f"       extra {ec['name']}: {ec['detail']}", flush=True)
        if args.experiment:
            old_entries = results["experiments"].get(key, {}).get("entries", [])
            by_ck = {_entry_corpus_key(e): e for e in old_entries}
            for e in exp_entries:
                by_ck[_entry_corpus_key(e)] = e
            merged = []
            seen = set()
            for e in old_entries:
                ck = _entry_corpus_key(e)
                merged.append(by_ck[ck])
                seen.add(ck)
            for e in exp_entries:
                ck = _entry_corpus_key(e)
                if ck not in seen:
                    merged.append(e)
                    seen.add(ck)
            results["experiments"][key] = {"experiment": key, "entries": merged}
        else:
            results["experiments"][key] = {
                "experiment": key,
                "entries": exp_entries,
            }

    # record corpus info for kinds that were loaded
    for kind, (raw, info) in corpus_cache.items():
        results["corpora"][kind] = info

    results["updated_at"] = now_iso()
    results_path.write_text(json.dumps(results, indent=2, sort_keys=False) + "\n")
    leaderboard = render_leaderboard(results, out_dir)
    (out_dir / "leaderboard.md").write_text(leaderboard)

    if args.json:
        print(json.dumps({
            "tested": tested,
            "failed": any_fail,
            "results": str(results_path),
            "leaderboard": str(out_dir / "leaderboard.md"),
            "experiments": {
                k: [{"kind": e["kind"], "status": e["status"], "error": e.get("error"),
                     "corpus": e.get("corpus")} for e in v["entries"]]
                for k, v in results["experiments"].items()
            },
            "probe_failures": results.get("probe_failures", {}),
        }, indent=2))
    elif not args.quiet:
        print(f"\nresults: {results_path}")
        print(f"leaderboard: {out_dir / 'leaderboard.md'}")
        print(f"tested {tested} codec(s); {'FAILURES present' if any_fail else 'all passed'}")
    return 1 if any_fail else 0


# ---------------------------------------------------------------------------
# self-test
# ---------------------------------------------------------------------------

def run_selftest(project: Path, out_dir: Path, work_dir: Path, args) -> int:
    print("== conformance runner self-test ==")
    failures = []

    # 1. corpus parsing sanity (Wave 1 + Wave 2)
    corpus_checks = [
        ("signal", {"n_reads": 242, "n_samples": 69_097_518, "raw_bytes": 138_208_120}),
        ("fastq", {"n_records": 3_886, "n_bases": 123_012_560, "raw_bytes": 246_637_171}),
        ("fastq_zymo", {"n_records": 200_000, "n_bases": 317_695_885, "raw_bytes": 711_760_223}),
        ("fastq_16s", {"n_records": 334_571, "n_bases": 512_598_331, "raw_bytes": 1_039_248_644}),
        ("pod5", {"n_reads": 208, "n_samples": 654_130_945, "raw_bytes": 556_222_416}),
        ("pod5_wave1", {"n_reads": 966, "n_samples": 282_753_070, "raw_bytes": 245_311_232}),
        ("bam", {"n_records": 14_990, "n_bases": 224_492_945, "raw_bytes": 382_070_490,
                 "source_bytes": 207_601_904}),
        ("bam_normal", {"n_records": 7_642, "n_bases": 97_084_611, "raw_bytes": 163_501_549,
                        "source_bytes": 90_012_452}),
        ("bam_demo", {"n_records": 6_632, "n_bases": 71_426_197, "raw_bytes": 128_498_002,
                      "source_bytes": 69_977_139}),
        ("vcf", {"n_records": 5_856_769, "raw_bytes": 1_160_380_574,
                 "source_bytes": 102_304_634, "n_samples": 2, "n_header_lines": 212}),
        ("table", {"n_rows": 200_000, "n_cols": 11, "raw_bytes": 46_308_825}),
        ("ref", {"n_records": 13_525, "n_bases": 221_451_311, "raw_bytes": 480_143_295,
                 "ref_bases": 64_444_167}),
        ("ref_normal", {"n_records": 7_154, "n_bases": 94_737_381, "raw_bytes": 205_247_791}),
        ("ref_demo", {"n_records": 3_781, "n_bases": 60_558_067, "raw_bytes": 132_838_968}),
        ("ref_gm", {"n_records": 3_886, "n_bases": 123_012_560, "raw_bytes": 246_637_171}),
    ]
    for key, expect in corpus_checks:
        try:
            raw, info = load_corpus(project, key)
            for k, v in expect.items():
                assert info.get(k) == v, f"{key}.{k}: {info.get(k)} != {v}"
            print(f"[ok] corpus {key}: raw {info['raw_bytes']:,} B, "
                  f"sha256 {info['sha256'][:16]}…")
            del raw
        except Exception as e:  # noqa: BLE001
            failures.append(f"corpus {key}: {e}")
            print(f"[FAIL] corpus {key}: {e}")

    # 2. edge case generation sanity for all kinds
    try:
        required_names = {
            "signal": ("empty_input", "one_record", "very_long_read_1m"),
            "fastq": ("empty_input", "one_record", "very_long_read_1m"),
            "pod5": ("empty_input", "one_read_8", "long_read_100k"),
            "bam": ("empty_input", "one_record", "bgzf_one_record"),
            "vcf": ("empty_input", "one_record", "bgzf_one_record", "long_info_100k"),
            "table": ("empty_input", "one_row", "mixed_types", "long_string_100k"),
            "ref": ("empty_input", "one_record_match", "ref_mismatch"),
            "bed": ("empty_input", "bed3", "bed6", "bed12", "bed18", "gzip_bed", "bgzf_bed"),
            "cram": ("empty_input", "one_record", "multi_record", "bgzf_one_record"),
            "fastq_nn": ("empty_input", "one_read", "multi_read", "qual_low", "qual_high"),
            "fast5": ("base_fast5", "empty_input", "truncated_half"),
            "slow5": ("base_slow5", "empty_input", "truncated_half"),
        }
        for kind in KINDS:
            cases = edge_cases_for(kind)
            names = [c["name"] for c in cases]
            for required in required_names[kind]:
                assert required in names, (kind, required, names)
            for c in cases:
                data = c["data"]
                if not data:
                    continue
                if kind == "signal":
                    parse_ontr(data)
                elif kind == "fastq":
                    parse_fastq_stats(data)
                elif kind == "pod5":
                    if not c["allow_reject"]:
                        tmpdir = work_dir / "selftest_pod5"
                        tmpdir.mkdir(parents=True, exist_ok=True)
                        p = tmpdir / f"{c['name']}.pod5"
                        p.write_bytes(data)
                        st = pod5_stats(p)
                        assert st["n_reads"] >= 1 and st["n_samples"] >= 1, (c["name"], st)
                elif kind == "bam":
                    if c.get("expect") is not None and not c["allow_reject"]:
                        assert gzip.decompress(data) == c["expect"], c["name"]
                    elif not c["allow_reject"]:
                        st = parse_bam_stats(data)
                        assert st["n_records"] >= 0, c["name"]
                elif kind == "vcf":
                    if c.get("expect") is not None and not c["allow_reject"]:
                        assert gzip.decompress(data) == c["expect"], c["name"]
                    elif not c["allow_reject"]:
                        st = parse_vcf_stats(data)
                        assert st["n_records"] >= 0, c["name"]
                elif kind == "table":
                    if not c["allow_reject"]:
                        st = parse_pqt_stats(data)
                        assert st["n_cols"] >= 0, c["name"]
                elif kind == "ref":
                    parse_fastq_stats(data)
                    if c.get("ref_data"):
                        fasta_stats(c["ref_data"])
                elif kind == "bed":
                    if not c["allow_reject"]:
                        st = parse_bed_stats(data)
                        assert st["n_records"] >= 0, c["name"]
                elif kind == "cram":
                    if not c["allow_reject"]:
                        st = parse_bam_stats(gzip.decompress(data) if data[:2] == b"\x1f\x8b" else data)
                        assert st["n_records"] >= 0, c["name"]
                elif kind == "fastq_nn":
                    if not c["allow_reject"]:
                        st = parse_fastq_stats(data)
                        assert st["n_records"] >= 1, c["name"]
                elif kind in ("fast5", "slow5"):
                    if not c["allow_reject"]:
                        assert len(data) > 0, c["name"]
        print("[ok] edge cases parse cleanly for all kinds: " + ", ".join(
            f"{k}={len(edge_cases_for(k))}" for k in KINDS))
    except Exception as e:  # noqa: BLE001
        failures.append(f"edge cases: {e}")
        print(f"[FAIL] edge cases: {type(e).__name__}: {e}")

    # 3. reference codec binary path (experiments/conformance)
    ref_dir = project / "experiments" / "conformance"
    ref_bench = ref_dir / "bench"
    if not ref_bench.is_file():
        env = os.environ.copy()
        env["PATH"] = f"{BLOOD_BIN}:{env.get('PATH', '')}"
        p = subprocess.run(["blood", "build", "--release", "-o", "bench"], cwd=str(ref_dir),
                           env=env, capture_output=True, text=True)
        if p.returncode != 0:
            failures.append(f"reference build: {p.stderr[-500:]}")
            print(f"[FAIL] reference build: {p.stderr[-500:]}")
    if ref_bench.is_file():
        ad = Adapter(ref_dir, "signal", ref_bench, ["encode"], ["decode"], "binary")
        ok, why = probe_protocol(ad)
        if not ok:
            failures.append(f"reference probe: {why}")
            print(f"[FAIL] reference probe: {why}")
        else:
            # small corpus run is too big for selftest; run edge cases + a tiny corpus check
            edges = run_edge_cases(ad, 60.0)
            bad = [c for c in edges if c["status"] != "pass"]
            if bad:
                failures.append(f"reference edges: {bad}")
                print(f"[FAIL] reference edges: {bad}")
            else:
                print(f"[ok] reference binary: probe + {len(edges)} edge cases pass")
            # full corpus once
            raw, info = load_corpus(project, "signal")
            e = run_child(ad.encode_cmd(), raw, timeout=120)
            d = run_child(ad.decode_cmd(), e.stdout, timeout=120) if e.returncode == 0 else None
            if e.returncode != 0 or d is None or d.returncode != 0 or d.stdout != raw:
                failures.append("reference corpus round-trip failed")
                print("[FAIL] reference corpus round-trip failed")
            else:
                print(f"[ok] reference corpus round-trip: {len(e.stdout):,} B, "
                      f"enc {len(raw)/e.seconds/1e6:.1f} MB/s, dec {len(raw)/d.seconds/1e6:.1f} MB/s")

    # 4. Blood package harness path: copy reference package without bench binary
    try:
        pkg_copy = work_dir / "selftest_pkg"
        if pkg_copy.exists():
            shutil.rmtree(pkg_copy)
        pkg_copy.mkdir(parents=True)
        shutil.copy2(ref_dir / "package.blood", pkg_copy / "package.blood")
        shutil.copytree(ref_dir / "src", pkg_copy / "src")
        # remove any prebuilt bench
        if (pkg_copy / "bench").exists():
            (pkg_copy / "bench").unlink()
        bench, note = build_blood_harness(pkg_copy, work_dir / "selftest_harness")
        if bench is None:
            failures.append(f"blood harness: {note}")
            print(f"[FAIL] blood harness: {note}")
        else:
            ad = Adapter(pkg_copy, "signal", bench, ["encode"], ["decode"], "blood-harness")
            ok, why = probe_protocol(ad)
            edges = run_edge_cases(ad, 60.0) if ok else []
            bad = [c for c in edges if c["status"] != "pass"]
            if not ok or bad:
                failures.append(f"blood harness probe/edges: {why} {bad}")
                print(f"[FAIL] blood harness: {why} {bad}")
            else:
                print(f"[ok] blood harness ({note}): probe + {len(edges)} edge cases pass")
    except Exception as e:  # noqa: BLE001
        failures.append(f"blood harness: {e}")
        print(f"[FAIL] blood harness: {type(e).__name__}: {e}")

    # 5. broken codec detection (python script corrupting output)
    try:
        broken_dir = work_dir / "selftest_broken"
        if broken_dir.exists():
            shutil.rmtree(broken_dir)
        (broken_dir / "bench").mkdir(parents=True)
        script = broken_dir / "bench" / "bench"
        script.write_text(
            "#!/usr/bin/env python3\n"
            "import sys\n"
            "cmd = sys.argv[1] if len(sys.argv) > 1 else ''\n"
            "data = sys.stdin.buffer.read()\n"
            "if cmd == 'encode':\n"
            "    sys.stdout.buffer.write(b'X' + data)\n"
            "elif cmd == 'decode':\n"
            "    body = data[1:] if data[:1] == b'X' else b''\n"
            "    if body:\n"
            "        body = body[:-1] + bytes([body[-1] ^ 1])\n"
            "    sys.stdout.buffer.write(body)\n"
            "else:\n"
            "    sys.exit(2)\n"
        )
        script.chmod(0o755)
        (broken_dir / "conformance.json").write_text(json.dumps({"kind": "signal"}))
        ad = Adapter(broken_dir, "signal", script, ["encode"], ["decode"], "binary")
        ok, why = probe_protocol(ad)
        if ok:
            failures.append("broken codec probe unexpectedly passed")
            print("[FAIL] broken codec probe unexpectedly passed")
        else:
            print(f"[ok] broken codec rejected by probe: {why[:80]}")
        # also test a codec that passes probe but fails an edge case (corrupts long reads)
        broken2 = work_dir / "selftest_broken2"
        if broken2.exists():
            shutil.rmtree(broken2)
        (broken2 / "bench").mkdir(parents=True)
        script2 = broken2 / "bench" / "bench"
        script2.write_text(
            "#!/usr/bin/env python3\n"
            "import sys\n"
            "cmd = sys.argv[1] if len(sys.argv) > 1 else ''\n"
            "data = sys.stdin.buffer.read()\n"
            "if cmd == 'encode':\n"
            "    sys.stdout.buffer.write(data)\n"
            "elif cmd == 'decode':\n"
            "    if len(data) > 100000:\n"
            "        data = data[:-1] + bytes([data[-1] ^ 1])\n"
            "    sys.stdout.buffer.write(data)\n"
            "else:\n"
            "    sys.exit(2)\n"
        )
        script2.chmod(0o755)
        ad2 = Adapter(broken2, "signal", script2, ["encode"], ["decode"], "binary")
        ok2, why2 = probe_protocol(ad2)
        edges = run_edge_cases(ad2, 60.0) if ok2 else []
        bad = [c["name"] for c in edges if c["status"] != "pass"]
        if ok2 and "very_long_read_1m" in bad:
            print(f"[ok] edge-case detector caught corruption: {bad}")
        else:
            failures.append(f"edge-case detector missed corruption: ok={ok2} bad={bad}")
            print(f"[FAIL] edge-case detector: ok={ok2} bad={bad}")
    except Exception as e:  # noqa: BLE001
        failures.append(f"broken codec test: {e}")
        print(f"[FAIL] broken codec test: {type(e).__name__}: {e}")

    # 6. identity bench on pod5 / bam / ref edge cases (validates the new kinds' machinery)
    try:
        ident_dir = work_dir / "selftest_identity"
        if ident_dir.exists():
            shutil.rmtree(ident_dir)
        (ident_dir / "bench").mkdir(parents=True)
        script = ident_dir / "bench" / "bench"
        script.write_text(
            "#!/usr/bin/env python3\n"
            "import sys, gzip\n"
            "cmd = sys.argv[1] if len(sys.argv) > 1 else ''\n"
            "data = sys.stdin.buffer.read()\n"
            "if cmd == 'encode':\n"
            "    sys.stdout.buffer.write(b'ID' + data)\n"
            "elif cmd == 'decode':\n"
            "    body = data[2:] if data[:2] == b'ID' else b''\n"
            "    if body[:2] == b'\\x1f\\x8b':\n"
            "        if '--no-gzip' in sys.argv:\n"
            "            sys.exit(1)\n"
            "        try:\n"
            "            body = gzip.decompress(body)\n"
            "        except Exception:\n"
            "            sys.exit(1)\n"
            "    sys.stdout.buffer.write(body)\n"
            "else:\n"
            "    sys.exit(2)\n"
        )
        script.chmod(0o755)
        for kind, enc_args, dec_args in [
            ("pod5", ["encode"], ["decode"]),
            ("bam", ["encode"], ["decode"]),
            ("vcf", ["encode"], ["decode"]),
            ("table", ["encode"], ["decode"]),
            ("ref", ["encode", "--ref", "{ref}"], ["decode", "--ref", "{ref}"]),
            ("bed", ["encode"], ["decode"]),
            ("fastq_nn", ["encode", "--no-gzip"], ["decode", "--no-gzip"]),
            ("fast5", ["encode"], ["decode"]),
            ("slow5", ["encode"], ["decode"]),
        ]:
            ad = Adapter(ident_dir, kind, script, enc_args, dec_args, "binary",
                         name=f"ident-{kind}")
            ok, why = probe_protocol(ad, work_dir=work_dir)
            edges = run_edge_cases(ad, 60.0, work_dir=work_dir) if ok else []
            bad = [c["name"] for c in edges if c["status"] != "pass"]
            if not ok or bad:
                failures.append(f"identity {kind}: probe={ok} {why} bad={bad}")
                print(f"[FAIL] identity {kind}: probe={ok} {why} bad={bad}")
            else:
                print(f"[ok] identity bench {kind}: probe + {len(edges)} edge cases pass")
    except Exception as e:  # noqa: BLE001
        failures.append(f"identity bench: {e}")
        print(f"[FAIL] identity bench: {type(e).__name__}: {e}")

    if failures:
        print(f"\nSELFTEST FAILED ({len(failures)}):")
        for f in failures:
            print(f"  - {f}")
        return 1
    print("\nSELFTEST PASSED")
    return 0


if __name__ == "__main__":
    sys.exit(main())
