#!/usr/bin/env python3
"""ONTZ Wave 4 benchmark harness: competitors, scaling, random access, integrity.

Measures compressed size, ratio, bits/unit, encode/decode wall time, CPU time,
CPU utilization, peak RSS (wait4 ru_maxrss), multithread scaling, random-access
latency and byte-exact round-trip (SHA-256) on the project corpora.

Every entry records the exact argv and the host load average. No decompressed
corpus is written to disk: pipe tools receive raw bytes on stdin and write
compressed bytes to a temp file; decoders stream to /dev/null (timing) or to a
SHA-256 hasher (verification). Temp files are deleted after each entry.

Usage:
  bench_wave4.py list
  bench_wave4.py run --suite signal|fastq|bam|vcf-bed|fast5-slow5|scaling|all [--only REGEX]
  bench_wave4.py random-access
  bench_wave4.py render
"""
from __future__ import annotations

import argparse
import gzip
import hashlib
import json
import os
import platform
import re
import shlex
import shutil
import struct
import subprocess
import sys
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
TOOLS = Path.home() / ".local" / "ontzip-tools"
TMP = Path("/tmp/ontzip-tools/bench-tmp")
RESULTS_DIR = HERE / "results"
TABLES_DIR = HERE / "tables"
RESULTS_PATH = RESULTS_DIR / "wave4_results.json"
RA_PATH = RESULTS_DIR / "random_access.json"
PY = str(Path.home() / ".local" / "ontzip-venv" / "bin" / "python")
ONTZIP = str(ROOT / "build" / "ontzip")
BENCH4 = str(HERE / "build" / "bench4")
SCRIPTS = HERE / "scripts"
SLOW5TOOLS = str(TOOLS / "bin" / "slow5tools")
SPRING = str(TOOLS / "bin" / "spring-arm64")
SPRING_DEC = str(TOOLS / "bin" / "spring-dec")
COLORD = str(TOOLS / "bin" / "colord-arm64")
COLORD_DEC = str(TOOLS / "bin" / "colord-dec")
H5REPACK = str(TOOLS / "hdf5" / "hdf5" / "2.3.1" / "bin" / "h5repack")
VBZ_PLUGIN = "/tmp/ontzip-tools/vbzplug"
FAST5_DIR = Path("/tmp/ontzip-tools/fast5-chrom")
BLOW5_DIR = Path("/tmp/ontzip-tools/blow5")
BED_DIR = ROOT / "corpora" / "wave4" / "bed"

BASE_ENV = dict(os.environ)
BASE_ENV["PATH"] = f"{TOOLS / 'bin'}:{Path.home() / '.homebrew' / 'bin'}:{Path.home() / '.local' / 'bin'}:{BASE_ENV.get('PATH', '')}"
BASE_ENV["HDF5_PLUGIN_PATH"] = VBZ_PLUGIN

CORPORA = {
    "signal_raw": {
        "path": "corpora/signal_subset.ontr", "kind": "ontr_raw",
        "raw_bytes": 138195036, "sha256": "af9c243542625103cd5b18e42ed7dceef671927d3b948b16b3525f00e2483589",
        "units": 69097518, "unit": "sample", "label": "signal_subset raw int16 samples",
    },
    "signal_ontr": {
        "path": "corpora/signal_subset.ontr", "kind": "file",
        "raw_bytes": 138208120, "sha256": "b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d",
        "units": 69097518, "unit": "sample", "label": "signal_subset.ontr (ONTR v1)",
    },
    "fastq_gm": {
        "path": "corpora/gm24631_271.fastq.gz", "kind": "fastq_gz",
        "raw_bytes": 246637171, "sha256": "417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74",
        "units": 123012560, "unit": "base", "label": "gm24631_271 FASTQ (3,886 reads)",
    },
    "fastq_zymo": {
        "path": "corpora/wave2/zymo_gut_200k.fastq.gz", "kind": "fastq_gz",
        "raw_bytes": 711760223, "sha256": "4fb5bda6856852b4e374a010e70461509ef4538851c3b6bceb1c488453f8a7e2",
        "units": 317695885, "unit": "base", "label": "zymo_gut_200k FASTQ (200,000 reads)",
    },
    "fastq_16s": {
        "path": "corpora/wave2/bact_16s_barcode05.fastq", "kind": "file",
        "raw_bytes": 1039248644, "sha256": "d8ea3349fd58143fa0d6f8047847685d837f7418d6124c0d1c16841558aabffd",
        "units": 512598331, "unit": "base", "label": "bact_16s_barcode05 FASTQ (334,571 reads)",
    },
    "pod5_chrom": {
        "path": "corpora/chrom_acc_576.pod5", "kind": "pod5",
        "raw_bytes": 565506140, "sha256": "ddc86c29a4a31679bd7178f73f19cb4eb2dde220701848f06ee48a431e71d60a",
        "units": 282753070, "unit": "sample", "label": "chrom_acc_576.pod5 (966 reads)",
        "file_bytes": 245311232, "file_sha256": "98e2130ddf9476f6c7971c3d2d65126388ed2badfa30f4742dbd4da739a8992d",
    },
    "pod5_plasmid": {
        "path": "corpora/wave2/plasmid_556.pod5", "kind": "pod5",
        "raw_bytes": 1308261890, "sha256": "96a8c5797b0a4737d1b7dfd0ef5279b4567b6091e75329f379c235b19e0ef2fe",
        "units": 654130945, "unit": "sample", "label": "plasmid_556.pod5 (208 reads)",
        "file_bytes": 556222416, "file_sha256": "342d303bcd05ecb794398d12e3645e1386cddf1a7d2a2610a72da28c542af533",
    },
    "bam_tumor": {
        "path": "corpora/wave2/demo_tumor.bam", "kind": "bam",
        "raw_bytes": 382070490, "sha256": "a125889076873e9a212d0188724067cdbbc0581a9ea3b191a9a7712e0445981c",
        "sam_sha256": "6dfe71de", "units": 224492945, "unit": "base",
        "ref": "corpora/wave2/chr20.fna", "file_bytes": 207601904, "label": "demo_tumor.bam (14,990 records)",
    },
    "bam_normal": {
        "path": "corpora/wave2/demo_normal.bam", "kind": "bam",
        "raw_bytes": 163501549, "sha256": "656f95f8b735be02e3cde957315a507e4e01a3d51252fdadece0f1e3d87d8a62",
        "sam_sha256": "7c707cf8", "units": 97084611, "unit": "base",
        "ref": "corpora/wave2/chr20.fna", "file_bytes": 90012452, "label": "demo_normal.bam (7,642 records)",
    },
    "bam_demo": {
        "path": "corpora/wave2/demo.bam", "kind": "bam",
        "raw_bytes": 128498002, "sha256": "cdb6ed56e3f7e98b164c572d06103036eb871c8daadd26eef07bd553fc2c81d1",
        "sam_sha256": "557f9e54", "units": 71426197, "unit": "base",
        "ref": "corpora/wave2/demo.fasta", "file_bytes": 69977139, "label": "demo.bam (6,632 records)",
    },
    "vcf_giab": {
        "path": "corpora/wave2/giab_hg001_happy.vcf.gz", "kind": "vcf_gz",
        "raw_bytes": 1160380574, "sha256": "de5edef1693fb800cd87286d5a2b36cabc8eaf3e3a6319be2d01566f08a428db",
        "units": 5856769, "unit": "record", "file_bytes": 102304634, "label": "GIAB HG001 happy VCF (5,856,769 records)",
    },
    "bed_giab": {
        "path": "corpora/wave4/bed/giab_hg001_happy.bed", "kind": "file",
        "raw_bytes": 166794900, "sha256": "8ec49d7aaec8f668ad3a9e36fe2cb5ccbdded93ad207b6b7c7f3912cdc23a227",
        "units": 5856769, "unit": "record", "label": "GIAB happy variant intervals BED5 (derived from VCF)",
    },
    "bed_trf": {
        "path": "corpora/wave4/bed/human_GRCh38_trf.bed", "kind": "file",
        "raw_bytes": 7594623, "sha256": "729cbb38bff84534070033db1ae004b6368f6856eef12dd7ce93e8ee55f37407",
        "units": 318457, "unit": "record", "label": "GRCh38 tandem-repeat BED3 (ONT Open Data)",
    },
    "fast5_real": {
        "path": "corpora/wave4/fast5/PAF27096_pass_d9de0dac_0.fast5", "kind": "fast5",
        "raw_bytes": 290184188, "sha256": "663fb134f40f251ff3312034450361da3983d5d7727c87673f8d76af1448e43e",
        "units": 145092094, "unit": "sample", "file_bytes": 149411680, "reads": 4000,
        "label": "PAF27096 multi-read FAST5 v2.2 (4000 reads, VBZ)",
    },
    "fast5_chrom": {
        "path": str(FAST5_DIR / "chrom_vbz.fast5"), "kind": "fast5",
        "raw_bytes": 565506140, "sha256": "e788da6413b17a5021596277ca6f95d813e7e983afee34820bbf2fb72e3795a7",
        "units": 282753070, "unit": "sample", "file_bytes": 264721243, "reads": 966,
        "label": "chrom_acc_576 derived multi-read FAST5 (966 reads, VBZ)",
    },
    "bed_pileup": {
        "path": "corpora/wave4/corpus/chrom_acc_pba15156_pileup_A0.bed.gz", "kind": "bed_gz",
        "raw_bytes": 417539127, "sha256": "acff2922d6800980a51d68353fdd941042df7af10d75cb776f39b64e6c3fec1b",
        "units": 5237433, "unit": "record", "file_bytes": 55948955,
        "label": "ONT pileup BED.gz PBA15156 (5,237,433 lines, 18 cols)",
    },
    "bed_hg002": {
        "path": "corpora/wave4/corpus/hg002_benchmark_v4.2.1.bed", "kind": "file",
        "raw_bytes": 11494021, "sha256": "fba9a57c36ec88e5d14ea3e259c8866c7935f4998d3ec0fa2d6c3962da5b5575",
        "units": 481622, "unit": "record", "label": "GIAB HG002 v4.2.1 benchmark BED3 (481,622 regions)",
    },
    "cram_v30": {
        "path": "corpora/wave4/corpus/demo_haplotagged_v30.cram", "kind": "cram",
        "raw_bytes": 163370985, "sha256": "e4a8179cb3974c6f9bc706b634c9ca5f6f7f01c3213b7cf54cb3461c2e0dbcc9",
        "units": 5318, "unit": "record", "ref": "corpora/wave2/demo.fasta", "file_bytes": 37771468,
        "label": "genuine ONT CRAM v3.0 demo_haplotagged (5,318 records)",
    },
    "cram_v31_tumor": {
        "path": "corpora/wave4/corpus/demo_tumor.v31.cram", "kind": "cram",
        "raw_bytes": 502302551, "sha256": "6dfe71de4d8c7c15c70e22bbfe58ede9fed0b8a2a08c7b410902da2196e6ad94",
        "units": 14990, "unit": "record", "ref": "corpora/wave2/chr20.fna", "file_bytes": 110193369,
        "label": "derived CRAM v3.1 demo_tumor (14,990 records)",
    },
    "bam_tb": {
        "path": "corpora/wave4/corpus/tb_sample_1.bam", "kind": "bam",
        "raw_bytes": 230053654, "sha256": "d41a9f97ea826e4fac0a2c4edb4972affb8fba24140e13003467a11f19c80372",
        "sam_sha256": "a7afab4fe1238d7eeaff718b8eff981e3afed10a876c2b8946581aed03113118",
        "units": 123929839, "unit": "base", "ref": "corpora/wave4/corpus/tb_nc000962.3.fasta",
        "file_bytes": 116939029, "label": "ONT M. tuberculosis aligned BAM (119,861 records)",
    },
    "pod5_hg002": {
        "path": "corpora/wave4/corpus/hg002_paw71238_10.pod5", "kind": "pod5",
        "raw_bytes": 1107300586, "sha256": "17b0221d100d798a444ae32bdf6a1caf0b7c831ea8c730ef505e6114d7841a13",
        "units": 553650293, "unit": "sample", "file_bytes": 479362680,
        "file_sha256": "cf1ea546411b14b5cc06e7e4ad1876c615a00c7921c8bdc84b43fa89492f8db1",
        "label": "HG002 R10.4.1 SUP POD5 (2,027 reads)",
    },
    "blow5_uhr": {
        "path": "corpora/wave4/corpus/uhr_rna004_20k.blow5", "kind": "blow5",
        "raw_bytes": 1544959616, "sha256": None,
        "units": 772479808, "unit": "sample", "file_bytes": 719411836,
        "label": "UHR RNA004 BLOW5 v0.2.0 (20,000 reads, zlib+svb-zd)",
    },
}

_RAW_CACHE: dict[str, bytes] = {}


def now_iso() -> str:
    return time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())


def loadavg() -> list[float]:
    return [round(x, 2) for x in os.getloadavg()]


def sha256_file(path: str | Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while True:
            b = f.read(4 << 20)
            if not b:
                break
            h.update(b)
    return h.hexdigest()


def parse_ontr(data: bytes) -> list[bytes]:
    if data[:4] != b"ONTR":
        raise ValueError("not an ONTR file")
    _ver, n_reads = struct.unpack_from("<IQ", data, 4)
    pos = 16
    out = []
    for _ in range(n_reads):
        pos += 50
        ns = struct.unpack_from("<I", data, pos)[0]
        pos += 4
        out.append(data[pos : pos + ns * 2])
        pos += ns * 2
    return out


def load_raw(corpus: str) -> bytes:
    if corpus in _RAW_CACHE:
        return _RAW_CACHE[corpus]
    meta = CORPORA[corpus]
    path = ROOT / meta["path"]
    kind = meta["kind"]
    if kind == "ontr_raw":
        data = b"".join(parse_ontr(path.read_bytes()))
    elif kind == "fastq_gz":
        with gzip.open(path, "rb") as f:
            data = f.read()
    elif kind == "pod5":
        import numpy as np
        import pod5
        chunks = []
        for rec in pod5.Reader(str(path)).reads():
            chunks.append(np.asarray(rec.signal, dtype="<i2").tobytes())
        data = b"".join(chunks)
    elif kind in ("vcf_gz", "bed_gz"):
        with gzip.open(path, "rb") as f:
            data = f.read()
    elif kind == "bam":
        with gzip.open(path, "rb") as f:
            data = f.read()
    else:
        data = path.read_bytes()
    if len(data) != meta["raw_bytes"]:
        raise ValueError(f"{corpus}: raw length {len(data)} != {meta['raw_bytes']}")
    sha = hashlib.sha256(data).hexdigest()
    if sha != meta["sha256"]:
        raise ValueError(f"{corpus}: raw sha256 {sha} != {meta['sha256']}")
    _RAW_CACHE[corpus] = data
    return data


def raw_input(corpus: str):
    """Return (bytes_or_None, path_or_None, raw_bytes, sha256)."""
    meta = CORPORA[corpus]
    path = ROOT / meta["path"]
    if meta["kind"] == "file":
        return None, str(path), meta["raw_bytes"], meta["sha256"]
    return load_raw(corpus), None, meta["raw_bytes"], meta["sha256"]


def run_proc(
    argv: list[str],
    stdin_bytes: bytes | None = None,
    stdin_path: str | None = None,
    stdout_path: str | None = None,
    stdout_devnull: bool = False,
    stdout_hash: bool = False,
    timeout: float = 3600.0,
    env: dict | None = None,
    cwd: str | None = None,
) -> dict:
    t0 = time.perf_counter()
    stdin_f = None
    stdout_f = None
    if stdin_path is not None:
        stdin_f = open(stdin_path, "rb")
        stdin_arg = stdin_f
    elif stdin_bytes is not None:
        stdin_arg = subprocess.PIPE
    else:
        stdin_arg = subprocess.DEVNULL
    if stdout_path is not None:
        stdout_f = open(stdout_path, "wb")
        stdout_arg = stdout_f
    elif stdout_devnull:
        stdout_arg = subprocess.DEVNULL
    else:
        stdout_arg = subprocess.PIPE
    proc = subprocess.Popen(
        argv, stdin=stdin_arg, stdout=stdout_arg, stderr=subprocess.PIPE,
        env=env or BASE_ENV, cwd=cwd, bufsize=1 << 20,
    )
    out_hash = hashlib.sha256()
    out_bytes = 0
    out_chunks: list[bytes] = []
    err_chunks: list[bytes] = []
    threads: list[threading.Thread] = []

    def read_out():
        nonlocal out_bytes
        try:
            while True:
                b = proc.stdout.read(1 << 20)
                if not b:
                    break
                out_bytes += len(b)
                if stdout_hash:
                    out_hash.update(b)
                else:
                    out_chunks.append(b)
        except (ValueError, OSError):
            pass
        finally:
            try:
                proc.stdout.close()
            except Exception:
                pass

    def read_err():
        try:
            while True:
                b = proc.stderr.read(65536)
                if not b:
                    break
                err_chunks.append(b)
                if sum(len(x) for x in err_chunks) > 65536:
                    del err_chunks[:-8]
        except (ValueError, OSError):
            pass
        finally:
            try:
                proc.stderr.close()
            except Exception:
                pass

    def write_in():
        try:
            mv = memoryview(stdin_bytes)
            for i in range(0, len(mv), 1 << 20):
                proc.stdin.write(mv[i : i + (1 << 20)])
            proc.stdin.flush()
        except (BrokenPipeError, OSError, ValueError):
            pass
        finally:
            try:
                proc.stdin.close()
            except Exception:
                pass

    if stdin_bytes is not None:
        tw = threading.Thread(target=write_in, daemon=True)
        tw.start()
        threads.append(tw)
    if stdout_path is None and not stdout_devnull:
        to = threading.Thread(target=read_out, daemon=True)
        to.start()
        threads.append(to)
    te = threading.Thread(target=read_err, daemon=True)
    te.start()
    threads.append(te)

    wait_res: dict = {}

    def waiter():
        try:
            pid, status, ru = os.wait4(proc.pid, 0)
            wait_res["status"] = status
            wait_res["ru"] = ru
        except (ChildProcessError, OSError) as e:
            wait_res["error"] = e

    twait = threading.Thread(target=waiter, daemon=True)
    twait.start()
    twait.join(timeout)
    timed_out = False
    if twait.is_alive():
        timed_out = True
        try:
            proc.kill()
        except Exception:
            pass
        twait.join(5.0)
    for t in threads:
        t.join(10.0)
    wall = time.perf_counter() - t0
    if "status" in wait_res:
        rc = os.waitstatus_to_exitcode(wait_res["status"])
        ru = wait_res["ru"]
        cpu = ru.ru_utime + ru.ru_stime
        maxrss = ru.ru_maxrss if sys.platform == "darwin" else ru.ru_maxrss * 1024
    else:
        rc = -9 if timed_out else -1
        cpu = 0.0
        maxrss = 0
    proc.returncode = rc
    for f in (stdin_f, stdout_f):
        if f is not None:
            try:
                f.close()
            except Exception:
                pass
    return {
        "argv": argv,
        "rc": rc,
        "wall_s": wall,
        "cpu_s": cpu,
        "maxrss_bytes": maxrss,
        "stdout_sha256": out_hash.hexdigest() if stdout_hash else None,
        "stdout_bytes": out_bytes if (stdout_hash or (stdout_path is None and not stdout_devnull)) else None,
        "stdout": b"".join(out_chunks) if (stdout_path is None and not stdout_devnull and not stdout_hash) else None,
        "stderr": b"".join(err_chunks)[-4000:].decode("utf-8", "replace"),
        "timed_out": timed_out,
    }


def fmt_argv(template, threads: int = 1, **kw) -> list[str]:
    if isinstance(template, str):
        argv = shlex.split(template)
    else:
        argv = [str(x) for x in template]
    repl = {"threads": str(threads), "samtools_threads": str(max(0, threads - 1))}
    repl.update({k: str(v) for k, v in kw.items()})
    out = []
    for a in argv:
        for k, v in repl.items():
            a = a.replace("{" + k + "}", v)
        a = a.replace("<repo>", str(ROOT))
        if a == "~" or a.startswith("~/"):
            a = str(Path.home()) + a[1:]
        out.append(a)
    return out


def slugify(s: str) -> str:
    return re.sub(r"[^A-Za-z0-9_.-]+", "_", s)[:120]


def build_entry(
    name: str, suite: str, corpus: str, category: str, tool: str, threads: int,
    mode: str, raw_bytes: int, comp_bytes: int, enc: dict, dec: dict,
    roundtrip: dict, note: str = "", extra: dict | None = None,
) -> dict:
    meta = CORPORA[corpus]
    units = meta["units"]
    ratio = raw_bytes / comp_bytes if comp_bytes else None
    e = {
        "name": name, "suite": suite, "corpus": corpus, "category": category,
        "tool": tool, "threads": threads, "mode": mode,
        "raw_bytes": raw_bytes, "comp_bytes": comp_bytes,
        "ratio": ratio,
        "b_per_unit": comp_bytes / units if units else None,
        "bits_per_unit": comp_bytes * 8 / units if units else None,
        "unit": meta["unit"],
        "enc": {
            "wall_s": enc["wall_s"], "cpu_s": enc["cpu_s"],
            "cpu_util": enc["cpu_s"] / enc["wall_s"] if enc["wall_s"] > 0 else None,
            "peak_rss_bytes": enc["maxrss_bytes"],
            "mb_s": raw_bytes / enc["wall_s"] / 1e6 if enc["wall_s"] > 0 else None,
            "rc": enc["rc"], "argv": enc["argv"],
        },
        "dec": {
            "wall_s": dec["wall_s"], "cpu_s": dec["cpu_s"],
            "cpu_util": dec["cpu_s"] / dec["wall_s"] if dec["wall_s"] > 0 else None,
            "peak_rss_bytes": dec["maxrss_bytes"],
            "mb_s": raw_bytes / dec["wall_s"] / 1e6 if dec["wall_s"] > 0 else None,
            "rc": dec["rc"], "argv": dec["argv"],
        },
        "roundtrip": roundtrip,
        "note": note,
        "loadavg": loadavg(),
        "timestamp": now_iso(),
    }
    if extra:
        e.update(extra)
    return e


def measure_pipe(
    suite: str, name: str, corpus: str, category: str, tool: str, threads: int,
    enc_tpl, dec_tpl, note: str = "", verify: bool = True, timeout: float = 3600.0,
    extra: dict | None = None,
) -> dict:
    raw, raw_path, raw_bytes, raw_sha = raw_input(corpus)
    TMP.mkdir(parents=True, exist_ok=True)
    comp_path = TMP / f"{slugify(name)}.comp"
    enc_argv = fmt_argv(enc_tpl, threads)
    dec_argv = fmt_argv(dec_tpl, threads)
    if raw_path is not None:
        enc = run_proc(enc_argv, stdin_path=raw_path, stdout_path=str(comp_path), timeout=timeout)
    else:
        enc = run_proc(enc_argv, stdin_bytes=raw, stdout_path=str(comp_path), timeout=timeout)
    comp_bytes = comp_path.stat().st_size if comp_path.exists() else 0
    dec_t = run_proc(dec_argv, stdin_path=str(comp_path), stdout_devnull=True, timeout=timeout)
    rt = {"ok": False, "method": "sha256"}
    if verify:
        dec_v = run_proc(dec_argv, stdin_path=str(comp_path), stdout_hash=True, timeout=timeout)
        rt = {
            "ok": bool(dec_v["rc"] == 0 and dec_v["stdout_sha256"] == raw_sha and dec_v["stdout_bytes"] == raw_bytes),
            "method": "sha256",
            "raw_sha256": raw_sha,
            "dec_sha256": dec_v["stdout_sha256"],
            "dec_bytes": dec_v["stdout_bytes"],
            "dec_rc": dec_v["rc"],
        }
        if not rt["ok"] and dec_v["stderr"]:
            rt["stderr_tail"] = dec_v["stderr"][-500:]
    try:
        comp_path.unlink()
    except FileNotFoundError:
        pass
    return build_entry(name, suite, corpus, category, tool, threads, "pipe", raw_bytes, comp_bytes, enc, dec_t, rt, note, extra)


def measure_stream(
    suite: str, name: str, corpus: str, category: str, tool: str, threads: int,
    enc_tpl, dec_timing_tpl, dec_verify_tpl=None, verify_fn=None,
    note: str = "", timeout: float = 3600.0, extra: dict | None = None,
    comp_ext: str = ".comp", raw_bytes_override: int | None = None,
    subst: dict | None = None,
) -> dict:
    meta = CORPORA[corpus]
    raw_bytes = raw_bytes_override if raw_bytes_override is not None else meta["raw_bytes"]
    TMP.mkdir(parents=True, exist_ok=True)
    comp_path = TMP / f"{slugify(name)}{comp_ext}"
    input_path = str(ROOT / meta["path"])
    kw = dict(subst or {})
    enc_argv = fmt_argv(enc_tpl, threads, input=input_path, comp=str(comp_path), **kw)
    enc = run_proc(enc_argv, timeout=timeout)
    comp_bytes = comp_path.stat().st_size if comp_path.exists() else 0
    dec_t_argv = fmt_argv(dec_timing_tpl, threads, input=input_path, comp=str(comp_path), **kw)
    dec_t = run_proc(dec_t_argv, stdout_devnull=True, timeout=timeout)
    rt = {"ok": False, "method": "custom"}
    if verify_fn is not None:
        rt = verify_fn(comp_path, threads)
    elif dec_verify_tpl is not None:
        dec_v_argv = fmt_argv(dec_verify_tpl, threads, input=input_path, comp=str(comp_path), **kw)
        dec_v = run_proc(dec_v_argv, stdout_hash=True, timeout=timeout)
        rt = {
            "ok": bool(dec_v["rc"] == 0 and dec_v["stdout_sha256"] == meta["sha256"] and dec_v["stdout_bytes"] == meta["raw_bytes"]),
            "method": "sha256",
            "raw_sha256": meta["sha256"],
            "dec_sha256": dec_v["stdout_sha256"],
            "dec_bytes": dec_v["stdout_bytes"],
            "dec_rc": dec_v["rc"],
        }
    try:
        comp_path.unlink()
    except FileNotFoundError:
        pass
    return build_entry(name, suite, corpus, category, tool, threads, "stream", raw_bytes, comp_bytes, enc, dec_t, rt, note, extra)


# ---------------------------------------------------------------------------
# Results store
# ---------------------------------------------------------------------------

def load_results() -> dict:
    if RESULTS_PATH.exists():
        return json.loads(RESULTS_PATH.read_text())
    return {"schema": 1, "entries": [], "random_access": []}


def save_results(res: dict) -> None:
    RESULTS_DIR.mkdir(parents=True, exist_ok=True)
    res["generated_at"] = now_iso()
    res["host"] = {
        "platform": platform.platform(),
        "machine": platform.machine(),
        "cpu_count": os.cpu_count(),
        "python": sys.version.split()[0],
    }
    RESULTS_PATH.write_text(json.dumps(res, indent=1))


def upsert(res: dict, entry: dict) -> None:
    key = (entry["name"], entry["corpus"], entry["threads"])
    for i, e in enumerate(res["entries"]):
        if (e["name"], e["corpus"], e["threads"]) == key:
            res["entries"][i] = entry
            return
    res["entries"].append(entry)


def entry_key(e: dict) -> tuple:
    return (e["suite"], e["corpus"], e["name"], e["threads"])


# ---------------------------------------------------------------------------
# Suites
# ---------------------------------------------------------------------------

def suite_signal(only: str | None) -> list[dict]:
    out = []
    def want(name: str) -> bool:
        return only is None or re.search(only, name) is not None

    # raw int16 signal (signal_subset.ontr samples)
    specs = [
        ("flac-8", "FLAC 1.5.0 -8", 1,
         "flac -8 --force-raw-format --endian=little --sign=signed --channels=1 --bps=16 --sample-rate=5000 -c -",
         "flac -d --force-raw-format --endian=little --sign=signed -c -"),
        ("zstd-3", "zstd 1.6.0 -3 -T1", 1, "zstd -3 -T1 -c -", "zstd -d -c -"),
        ("zstd-19", "zstd 1.6.0 -19 -T1", 1, "zstd -19 -T1 -c -", "zstd -d -c -"),
        ("zstd-22", "zstd 1.6.0 --ultra -22 -T1", 1, "zstd --ultra -22 -T1 -c -", "zstd -d -c -"),
        ("zstd-19-t4", "zstd 1.6.0 -19 -T4", 4, "zstd -19 -T4 -c -", "zstd -d -c -"),
        ("gzip-9", "gzip 487.40.2 -9", 1, "gzip -9 -c", "gzip -d -c"),
        ("bgzip-9", "bgzip 1.25 -l 9", 1, "bgzip -l 9 -c", "bgzip -d -c"),
        ("bgzip-9-t4", "bgzip 1.25 -@ 4 -l 9", 4, "bgzip -@ 4 -l 9 -c", "bgzip -d -c"),
    ]
    for name, tool, th, enc, dec in specs:
        if want(name):
            yield (measure_pipe("signal", name, "signal_raw", "competitor", tool, th, enc, dec))
    # ONTZ on ONTR container (raw_bytes = ONTR file bytes)
    ontz_specs = [
        ("ontz-signal-8m-t1", "ONTZ signal (SEDG) 8M 1T", 1, "signal", "8M"),
        ("ontz-signal-8m-t4", "ONTZ signal (SEDG) 8M 4T", 4, "signal", "8M"),
        ("ontz-signal-64m-t1", "ONTZ signal (SCM1/3) 64M 1T", 1, "signal", "64M"),
        ("ontz-signal-64m-t4", "ONTZ signal (SCM1/3) 64M 4T", 4, "signal", "64M"),
        ("ontz-auto-8m-t1", "ONTZ auto (SDW1) 8M 1T", 1, "auto", "8M"),
        ("ontz-auto-8m-t4", "ONTZ auto (SDW1) 8M 4T", 4, "auto", "8M"),
        ("ontz-speed-2m-t1", "ONTZ signal-speed (SFSH) 2M 1T", 1, "signal-speed", "2M"),
        ("ontz-speed-2m-t4", "ONTZ signal-speed (SFSH) 2M 4T", 4, "signal-speed", "2M"),
        ("ontz-speed-2m-t8", "ONTZ signal-speed (SFSH) 2M 8T", 8, "signal-speed", "2M"),
        ("ontz-scm3-64m-t1", "ONTZ signal-scm3 64M 1T", 1, "signal-scm3", "64M"),
        ("ontz-scm3-64m-t4", "ONTZ signal-scm3 64M 4T", 4, "signal-scm3", "64M"),
        ("ontz-scm2-64m-t4", "ONTZ signal-scm2 64M 4T", 4, "signal-scm2", "64M"),
    ]
    for name, tool, th, codec, bs in ontz_specs:
        if want(name):
            enc = f"{ONTZIP} enc --codec {codec} --block-size {bs} --threads {{threads}} - -"
            dec = f"{ONTZIP} dec --threads {{threads}} - -"
            yield (measure_pipe("signal", name, "signal_ontr", "ontz", tool, th, enc, dec))


def suite_pod5(only: str | None) -> list[dict]:
    out = []
    def want(name: str) -> bool:
        return only is None or re.search(only, name) is not None

    for corpus, tag in (("pod5_chrom", "chrom"), ("pod5_plasmid", "plasmid")):
        meta = CORPORA[corpus]
        # VBZ (in-process pod5-python)
        if want(f"vbz-{tag}"):
            r = run_proc([PY, str(SCRIPTS / "vbz_bench.py"), str(ROOT / meta["path"])], timeout=1800)
            try:
                v = json.loads(r["stdout"].decode())
            except Exception:
                v = {"error": r["stderr"][-500:], "roundtrip": False}
            enc = {"wall_s": v.get("enc_wall_s", 0), "cpu_s": v.get("enc_cpu_s", 0), "maxrss_bytes": v.get("peak_rss_bytes", 0), "rc": r["rc"], "argv": r["argv"]}
            dec = {"wall_s": v.get("dec_wall_s", 0), "cpu_s": v.get("dec_cpu_s", 0), "maxrss_bytes": v.get("peak_rss_bytes", 0), "rc": r["rc"], "argv": r["argv"]}
            rt = {"ok": bool(v.get("roundtrip")), "method": "sha256", "raw_sha256": v.get("samples_sha256"), "dec_sha256": v.get("decoded_sha256"), "dec_bytes": meta["raw_bytes"]}
            yield (build_entry(f"vbz-{tag}", "pod5", corpus, "competitor", "POD5 VBZ (pod5-python 0.3.49)", 1, "in-process", meta["raw_bytes"], v.get("comp_bytes", 0), enc, dec, rt, note="in-process Python; RSS includes numpy+pod5+mmap"))
        # FLAC -8 on raw samples streamed from pod5 (in memory)
        if want(f"flac-8-{tag}"):
            yield (measure_pipe("pod5", f"flac-8-{tag}", corpus, "competitor", "FLAC 1.5.0 -8", 1,
                "flac -8 --force-raw-format --endian=little --sign=signed --channels=1 --bps=16 --sample-rate=5000 -c -",
                "flac -d --force-raw-format --endian=little --sign=signed -c -",
                note="raw int16 samples streamed from POD5 in memory"))
        if want(f"gzip-9-{tag}"):
            yield (measure_pipe("pod5", f"gzip-9-{tag}", corpus, "competitor", "gzip 487.40.2 -9", 1, "gzip -9 -c", "gzip -d -c"))
        if want(f"bgzip-9-{tag}"):
            yield (measure_pipe("pod5", f"bgzip-9-{tag}", corpus, "competitor", "bgzip 1.25 -l 9", 1, "bgzip -l 9 -c", "bgzip -d -c"))
        if want(f"zstd-19-{tag}") and tag == "chrom":
            yield (measure_pipe("pod5", f"zstd-19-{tag}", corpus, "competitor", "zstd 1.6.0 -19 -T1", 1, "zstd -19 -T1 -c -", "zstd -d -c -"))
        # ONTZ native pod5
        for name, tool, th, bs in (
            (f"ontz-pod5-scm3-8m-t4-{tag}", "ONTZ pod5 (SCM3) 8M 4T", 4, "8M"),
            (f"ontz-pod5-scm3-64m-t4-{tag}", "ONTZ pod5 (SCM3) 64M 4T", 4, "64M"),
            (f"ontz-pod5-scm3-8m-t1-{tag}", "ONTZ pod5 (SCM3) 8M 1T", 1, "8M"),
        ):
            if not want(name):
                continue
            TMP.mkdir(parents=True, exist_ok=True)
            comp = TMP / f"{slugify(name)}.ontz"
            enc_argv = fmt_argv(f"{ONTZIP} enc --codec pod5 --block-size {bs} --threads {{threads}} {{input}} {{comp}}", th, input=str(ROOT / meta["path"]), comp=str(comp))
            enc = run_proc(enc_argv, timeout=1800)
            comp_bytes = comp.stat().st_size if comp.exists() else 0
            dec_argv = fmt_argv(f"{ONTZIP} dec --threads {{threads}} {{comp}} -", th, comp=str(comp))
            dec_t = run_proc(dec_argv, stdout_devnull=True, timeout=1800)
            dec_v = run_proc(dec_argv, stdout_hash=True, timeout=1800)
            rt = {"ok": bool(dec_v["rc"] == 0 and dec_v["stdout_sha256"] == meta["file_sha256"] and dec_v["stdout_bytes"] == meta["file_bytes"]),
                  "method": "sha256", "raw_sha256": meta["file_sha256"], "dec_sha256": dec_v["stdout_sha256"], "dec_bytes": dec_v["stdout_bytes"]}
            try:
                comp.unlink()
            except FileNotFoundError:
                pass
            yield (build_entry(name, "pod5", corpus, "ontz", tool, th, "file", meta["raw_bytes"], comp_bytes, enc, dec_t, rt,
                                   note=f"native POD5 container; input POD5 file {meta['file_bytes']} B; round-trip byte-identical POD5",
                                   extra={"container_input_bytes": meta["file_bytes"]}))


def suite_fastq(only: str | None) -> list[dict]:
    out = []
    def want(name: str) -> bool:
        return only is None or re.search(only, name) is not None

    for corpus, tag, gz in (("fastq_gm", "gm", True), ("fastq_zymo", "zymo", True), ("fastq_16s", "16s", False)):
        meta = CORPORA[corpus]
        input_path = str(ROOT / meta["path"])
        if want(f"gzip-9-{tag}"):
            yield (measure_pipe("fastq", f"gzip-9-{tag}", corpus, "competitor", "gzip 487.40.2 -9", 1, "gzip -9 -c", "gzip -d -c"))
        if want(f"bgzip-9-{tag}"):
            yield (measure_pipe("fastq", f"bgzip-9-{tag}", corpus, "competitor", "bgzip 1.25 -l 9", 1, "bgzip -l 9 -c", "bgzip -d -c"))
        if want(f"bgzip-9-t4-{tag}"):
            yield (measure_pipe("fastq", f"bgzip-9-t4-{tag}", corpus, "competitor", "bgzip 1.25 -@ 4 -l 9", 4, "bgzip -@ 4 -l 9 -c", "bgzip -d -c"))
        if want(f"zstd-19-{tag}") and tag == "gm":
            yield (measure_pipe("fastq", f"zstd-19-{tag}", corpus, "competitor", "zstd 1.6.0 -19 -T1", 1, "zstd -19 -T1 -c -", "zstd -d -c -"))
        if want(f"zstd-22-{tag}") and tag == "gm":
            yield (measure_pipe("fastq", f"zstd-22-{tag}", corpus, "competitor", "zstd 1.6.0 --ultra -22 -T1", 1, "zstd --ultra -22 -T1 -c -", "zstd -d -c -"))
        if want(f"zstd-19-t4-{tag}") and tag == "gm":
            yield (measure_pipe("fastq", f"zstd-19-t4-{tag}", corpus, "competitor", "zstd 1.6.0 -19 -T4", 4, "zstd -19 -T4 -c -", "zstd -d -c -"))
        if want(f"spring-1t-{tag}"):
            gzflag = "-g " if gz else ""
            enc = f"{SPRING} -c -i {{input}} -o {{comp}} {gzflag}-l -t 1 -w {TOOLS / 'spring-work'}"
            yield (measure_stream("fastq", f"spring-1t-{tag}", corpus, "competitor", "SPRING arm64 -c -l", 1,
                enc, f"{SPRING_DEC} {{comp}} /dev/null", f"{SPRING_DEC} {{comp}} -",
                note="SPRING lossless long-read mode; -g for gz input" + ("; known header corruption on zymo" if tag == "zymo" else ""),
                timeout=3600, comp_ext=".spring"))
        if want(f"colord-4t-{tag}"):
            enc = f"{COLORD} compress-ont -q org -p memory -t {{threads}} {{input}} {{comp}}"
            yield (measure_stream("fastq", f"colord-4t-{tag}", corpus, "competitor", "CoLoRd 1.2.1 -q org -p memory", 4,
                enc, f"{COLORD_DEC} {{comp}} /dev/null", f"{COLORD_DEC} {{comp}} -",
                note="CoLoRd lossless quality -q org; uses multiple threads internally", timeout=3600, comp_ext=".colord"))
        if want(f"ontz-fqz1-8m-t1-{tag}"):
            yield (measure_pipe("fastq", f"ontz-fqz1-8m-t1-{tag}", corpus, "ontz", "ONTZ fastq (FQZ1) 8M 1T", 1,
                f"{ONTZIP} enc --codec fastq --block-size 8M --threads {{threads}} - -",
                f"{ONTZIP} dec --threads {{threads}} - -"))
        if want(f"ontz-fqz1-8m-t4-{tag}"):
            yield (measure_pipe("fastq", f"ontz-fqz1-8m-t4-{tag}", corpus, "ontz", "ONTZ fastq (FQZ1) 8M 4T", 4,
                f"{ONTZIP} enc --codec fastq --block-size 8M --threads {{threads}} - -",
                f"{ONTZIP} dec --threads {{threads}} - -"))
        if want(f"ontz-fqz4-64m-t4-{tag}") and tag == "gm":
            yield (measure_pipe("fastq", f"ontz-fqz4-64m-t4-{tag}", corpus, "ontz", "ONTZ fastq (FQZ4) 64M 4T", 4,
                f"{ONTZIP} enc --codec fastq --block-size 64M --threads {{threads}} - -",
                f"{ONTZIP} dec --threads {{threads}} - -", timeout=1800))
        if want(f"ontz-fqz5-64m-t4-{tag}") and tag in ("zymo", "16s"):
            yield (measure_pipe("fastq", f"ontz-fqz5-64m-t4-{tag}", corpus, "ontz", "ONTZ fastq-cons (FQZ5) 64M 4T", 4,
                f"{ONTZIP} enc --codec fastq-cons --block-size 64M --threads {{threads}} - -",
                f"{ONTZIP} dec --threads {{threads}} - -", timeout=3600))


def sam_sha256(bam_path: str) -> tuple[str, int]:
    r = run_proc(["samtools", "view", bam_path], stdout_hash=True, timeout=1800)
    return r["stdout_sha256"], r["stdout_bytes"]


def sam_canonical_sha256(argv: list[str], timeout: float = 1800.0) -> dict:
    """Hash SAM output with optional tags sorted per record (CRAM decode may reorder tags)."""
    import subprocess
    t0 = time.perf_counter()
    proc = subprocess.Popen(argv, stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=BASE_ENV, bufsize=1 << 20)
    h = hashlib.sha256()
    nbytes = 0
    nlines = 0
    for line in proc.stdout:
        nbytes += len(line)
        nlines += 1
        if line.startswith(b"@"):
            h.update(line)
            continue
        parts = line.rstrip(b"\n").split(b"\t")
        if len(parts) > 11:
            canon = b"\t".join(parts[:11] + sorted(parts[11:])) + b"\n"
        else:
            canon = line
        h.update(canon)
    err = proc.stderr.read()
    rc = proc.wait(timeout=timeout)
    return {"rc": rc, "sha256": h.hexdigest(), "bytes": nbytes, "lines": nlines,
            "wall_s": time.perf_counter() - t0, "stderr": err.decode(errors="replace")[-300:]}


def suite_bam(only: str | None) -> list[dict]:
    out = []
    def want(name: str) -> bool:
        return only is None or re.search(only, name) is not None

    for corpus, tag in (("bam_tumor", "tumor"), ("bam_normal", "normal"), ("bam_demo", "demo")):
        meta = CORPORA[corpus]
        bam_path = str(ROOT / meta["path"])
        ref_path = str(ROOT / meta["ref"])
        sam_sha, sam_bytes = sam_sha256(bam_path)

        def verify_sam(comp_path: Path, threads: int) -> dict:
            argv = fmt_argv("samtools view -T {ref} -@ {samtools_threads} {comp}", threads, ref=ref_path, comp=str(comp_path))
            r = run_proc(argv, stdout_hash=True, timeout=1800)
            qc = run_proc(["samtools", "quickcheck", str(comp_path)], timeout=120)
            return {
                "ok": bool(r["rc"] == 0 and r["stdout_sha256"] == sam_sha and r["stdout_bytes"] == sam_bytes and qc["rc"] == 0),
                "method": "sam_sha256+quickcheck", "raw_sha256": sam_sha, "dec_sha256": r["stdout_sha256"],
                "dec_bytes": r["stdout_bytes"], "quickcheck_rc": qc["rc"],
            }

        cram_variants = [
            (f"cram31-l9-t1-{tag}", "CRAM v3.1 level 9 1T", 1, "version=3.1,level=9"),
            (f"cram31-default-t1-{tag}", "CRAM v3.1 default 1T", 1, "version=3.1"),
            (f"cram31-l1-t1-{tag}", "CRAM v3.1 level 1 1T", 1, "version=3.1,level=1"),
            (f"cram30-l9-t1-{tag}", "CRAM v3.0 level 9 1T", 1, "version=3.0,level=9"),
            (f"cram31-l9-noref-t1-{tag}", "CRAM v3.1 level 9 no_ref 1T", 1, "version=3.1,level=9,no_ref=1"),
            (f"cram31-l9-embedref-t1-{tag}", "CRAM v3.1 level 9 embed_ref 1T", 1, "version=3.1,level=9,embed_ref=1"),
        ]
        for name, tool, th, opt in cram_variants:
            if not want(name):
                continue
            enc = f"samtools view -C -T {{ref}} -O cram,{opt} -@ {{samtools_threads}} -o {{comp}} {{input}}"
            dec_t = "samtools view -T {ref} -@ {samtools_threads} {comp}"
            yield (measure_stream("bam", name, corpus, "competitor", f"samtools 1.25 {tool}", th,
                enc, dec_t, verify_fn=verify_sam, comp_ext=".cram", subst={"ref": ref_path},
                note=f"CRAM option {opt}; round-trip = SAM SHA-256 + samtools quickcheck"))
        for th in (2, 4, 8):
            name = f"cram31-l9-t{th}-{tag}"
            if want(name):
                enc = "samtools view -C -T {ref} -O cram,version=3.1,level=9 -@ {samtools_threads} -o {comp} {input}"
                dec_t = "samtools view -T {ref} -@ {samtools_threads} {comp}"
                yield (measure_stream("bam", name, corpus, "competitor", f"samtools 1.25 CRAM v3.1 level 9 {th}T", th,
                    enc, dec_t, verify_fn=verify_sam, comp_ext=".cram", subst={"ref": ref_path}))
        for name, tool, th, opt in (
            (f"bgzf-l9-t1-{tag}", "BGZF level 9 1T", 1, "bam,level=9"),
            (f"bgzf-default-t1-{tag}", "BGZF default 1T", 1, "bam"),
        ):
            if not want(name):
                continue
            enc = f"samtools view -b -O {opt} -@ {{samtools_threads}} -o {{comp}} {{input}}"
            dec_t = "samtools view -@ {samtools_threads} {comp}"
            yield (measure_stream("bam", name, corpus, "competitor", f"samtools 1.25 {tool}", th,
                enc, dec_t, verify_fn=verify_sam, comp_ext=".bam", subst={"ref": ref_path}))
        # ONTZ BAM codecs (pipe raw BAM bytes)
        for name, tool, th, codec in (
            (f"ontz-bam-ref-t1-{tag}", "ONTZ bam (BAMZ v1 rANS) --ref 1T", 1, "bam"),
            (f"ontz-bam-ref-t4-{tag}", "ONTZ bam (BAMZ v1 rANS) --ref 4T", 4, "bam"),
            (f"ontz-bam-noref-t4-{tag}", "ONTZ bam (BAMZ v1 rANS) no-ref 4T", 4, "bam"),
            (f"ontz-bam2-ref-t4-{tag}", "ONTZ bam2 (BAMZ v2) --ref 4T", 4, "bam2"),
        ):
            if not want(name):
                continue
            if "bam2" in name and tag != "demo":
                continue
            refarg = "" if "noref" in name else f"--ref {ref_path} "
            enc = f"{ONTZIP} enc --codec {codec} {refarg}--threads {{threads}} - -"
            dec = f"{ONTZIP} dec {refarg}--threads {{threads}} - -"
            yield (measure_pipe("bam", name, corpus, "ontz", tool, th, enc, dec,
                                    note="raw BAM bytes on stdin; round-trip = raw BAM SHA-256", timeout=3600))
        # generic compressors on raw BAM (tumor only)
        if tag == "tumor":
            if want("zstd-19-tumor"):
                yield (measure_pipe("bam", "zstd-19-tumor", corpus, "competitor", "zstd 1.6.0 -19 -T1", 1, "zstd -19 -T1 -c -", "zstd -d -c -", timeout=1800))
            if want("gzip-9-tumor"):
                yield (measure_pipe("bam", "gzip-9-tumor", corpus, "competitor", "gzip 487.40.2 -9", 1, "gzip -9 -c", "gzip -d -c", timeout=1800))


def suite_vcf_bed(only: str | None) -> list[dict]:
    out = []
    def want(name: str) -> bool:
        return only is None or re.search(only, name) is not None

    # VCF
    vcf = CORPORA["vcf_giab"]
    if want("vcf-bgzf-distributed"):
        # reference row: as-distributed BGZF file, no re-encode
        yield (build_entry("vcf-bgzf-distributed", "vcf-bed", "vcf_giab", "competitor", "BGZF as distributed", 1, "file",
            vcf["raw_bytes"], vcf["file_bytes"],
            {"wall_s": 0.0, "cpu_s": 0.0, "maxrss_bytes": 0, "rc": 0, "argv": []},
            {"wall_s": 0.0, "cpu_s": 0.0, "maxrss_bytes": 0, "rc": 0, "argv": []},
            {"ok": True, "method": "reference-file"}, note="as-distributed file size; no timing"))
    if want("vcf-bgzip-9"):
        yield (measure_pipe("vcf-bed", "vcf-bgzip-9", "vcf_giab", "competitor", "bgzip 1.25 -l 9", 1, "bgzip -l 9 -c", "bgzip -d -c", timeout=3600))
    if want("vcf-gzip-9"):
        yield (measure_pipe("vcf-bed", "vcf-gzip-9", "vcf_giab", "competitor", "gzip 487.40.2 -9", 1, "gzip -9 -c", "gzip -d -c", timeout=3600))
    if want("vcf-zstd-19-t4"):
        yield (measure_pipe("vcf-bed", "vcf-zstd-19-t4", "vcf_giab", "competitor", "zstd 1.6.0 -19 -T4", 4, "zstd -19 -T4 -c -", "zstd -d -c -", timeout=3600))
    for name, tool, th in (("vcf-ontz-t1", "ONTZ vcf (VCF1) 1T", 1), ("vcf-ontz-t4", "ONTZ vcf (VCF1) 4T", 4)):
        if want(name):
            yield (measure_pipe("vcf-bed", name, "vcf_giab", "ontz", tool, th,
                f"{ONTZIP} enc --codec vcf --threads {{threads}} - -",
                f"{ONTZIP} dec --threads {{threads}} - -", timeout=1800))

    # BED
    for corpus, tag in (("bed_giab", "giab"), ("bed_trf", "trf")):
        meta = CORPORA[corpus]
        if want(f"bed-gzip-9-{tag}"):
            yield (measure_pipe("vcf-bed", f"bed-gzip-9-{tag}", corpus, "competitor", "gzip 487.40.2 -9", 1, "gzip -9 -c", "gzip -d -c"))
        if want(f"bed-zstd-19-{tag}"):
            yield (measure_pipe("vcf-bed", f"bed-zstd-19-{tag}", corpus, "competitor", "zstd 1.6.0 -19 -T1", 1, "zstd -19 -T1 -c -", "zstd -d -c -", timeout=1800))
        if want(f"bed-zstd-22-{tag}") and tag == "trf":
            yield (measure_pipe("vcf-bed", f"bed-zstd-22-{tag}", corpus, "competitor", "zstd 1.6.0 --ultra -22 -T1", 1, "zstd --ultra -22 -T1 -c -", "zstd -d -c -", timeout=1800))
        if want(f"bed-bgzip-9-{tag}"):
            yield (measure_pipe("vcf-bed", f"bed-bgzip-9-{tag}", corpus, "competitor", "bgzip 1.25 -l 9", 1, "bgzip -l 9 -c", "bgzip -d -c"))
        if want(f"bed-bgzip-9-t4-{tag}"):
            yield (measure_pipe("vcf-bed", f"bed-bgzip-9-t4-{tag}", corpus, "competitor", "bgzip 1.25 -@ 4 -l 9", 4, "bgzip -@ 4 -l 9 -c", "bgzip -d -c"))
        if want(f"bed-zstd-19-t4-{tag}") and tag == "giab":
            yield (measure_pipe("vcf-bed", f"bed-zstd-19-t4-{tag}", corpus, "competitor", "zstd 1.6.0 -19 -T4", 4, "zstd -19 -T4 -c -", "zstd -d -c -", timeout=1800))
        # bedtools sort / merge
        if want(f"bedtools-sort-{tag}"):
            TMP.mkdir(parents=True, exist_ok=True)
            sorted_path = TMP / f"bed_sorted_{tag}.bed"
            argv = ["bedtools", "sort", "-i", str(ROOT / meta["path"])]
            enc = run_proc(argv, stdout_path=str(sorted_path), timeout=1800)
            # verify: line count and multiset hash (sort output lines)
            import gzip as _gzip
            src_path = ROOT / meta["path"]
            opener = (lambda: _gzip.open(src_path, "rb")) if str(src_path).endswith(".gz") else (lambda: open(src_path, "rb"))
            with opener() as fh:
                in_lines = sum(1 for _ in fh)
            out_lines = sum(1 for _ in open(sorted_path, "rb"))
            h_in = hashlib.sha256()
            with opener() as fh:
                for line in sorted(fh):
                    h_in.update(line)
            h_out = hashlib.sha256()
            for line in sorted(open(sorted_path, "rb")):
                h_out.update(line)
            rt = {"ok": bool(enc["rc"] == 0 and in_lines == out_lines and h_in.hexdigest() == h_out.hexdigest()),
                  "method": "line-multiset-sha256", "lines": out_lines}
            yield (build_entry(f"bedtools-sort-{tag}", "vcf-bed", corpus, "competitor", "bedtools 2.31.1 sort", 1, "stream",
                meta["raw_bytes"], sorted_path.stat().st_size if sorted_path.exists() else 0, enc,
                {"wall_s": 0.0, "cpu_s": 0.0, "maxrss_bytes": 0, "rc": 0, "argv": []}, rt,
                note="bedtools sort writes sorted BED (same bytes, reordered); dec not applicable"))
            if want(f"bedtools-merge-{tag}"):
                m_argv = ["bedtools", "merge", "-i", str(sorted_path)]
                m = run_proc(m_argv, stdout_hash=True, timeout=1800)
                yield (build_entry(f"bedtools-merge-{tag}", "vcf-bed", corpus, "competitor", "bedtools 2.31.1 merge", 1, "stream",
                    meta["raw_bytes"], m["stdout_bytes"] or 0, m,
                    {"wall_s": 0.0, "cpu_s": 0.0, "maxrss_bytes": 0, "rc": 0, "argv": []},
                    {"ok": m["rc"] == 0, "method": "exit-code", "merged_bytes": m["stdout_bytes"], "merged_sha256": m["stdout_sha256"]},
                    note="merge of sorted BED; output is merged intervals"))
            try:
                sorted_path.unlink()
            except FileNotFoundError:
                pass


def fast5_hash(path: str | Path) -> dict:
    r = run_proc([PY, str(SCRIPTS / "fast5_signal_hash.py"), str(path)], timeout=1800)
    try:
        v = json.loads(r["stdout"].decode())
    except Exception:
        v = {"error": r["stderr"][-500:], "rc": r["rc"]}
    v["_wall_s"] = r["wall_s"]
    v["_cpu_s"] = r["cpu_s"]
    v["_maxrss_bytes"] = r["maxrss_bytes"]
    v["_rc"] = r["rc"]
    return v


def suite_fast5_slow5(only: str | None) -> list[dict]:
    out = []
    def want(name: str) -> bool:
        return only is None or re.search(only, name) is not None

    for corpus, tag in (("fast5_real", "real"), ("fast5_chrom", "chrom")):
        meta = CORPORA[corpus]
        f5 = str(ROOT / meta["path"]) if not meta["path"].startswith("/") else meta["path"]
        if not Path(f5).exists():
            continue
        # h5py read (decode) baseline
        if want(f"fast5-h5py-read-{tag}"):
            r = run_proc([PY, str(SCRIPTS / "fast5_signal_hash.py"), f5], timeout=1800)
            v = json.loads(r["stdout"].decode()) if r["rc"] == 0 else {}
            rt = {"ok": bool(v.get("signal_sha256") == meta["sha256"]), "method": "signal-sha256",
                  "raw_sha256": meta["sha256"], "dec_sha256": v.get("signal_sha256"), "dec_bytes": v.get("raw_signal_bytes")}
            enc = {"wall_s": 0.0, "cpu_s": 0.0, "maxrss_bytes": 0, "rc": 0, "argv": []}
            dec = {"wall_s": r["wall_s"], "cpu_s": r["cpu_s"], "maxrss_bytes": r["maxrss_bytes"], "rc": r["rc"], "argv": r["argv"]}
            yield (build_entry(f"fast5-h5py-read-{tag}", "fast5-slow5", corpus, "competitor", "h5py 3.16.0 (HDF5 VBZ plugin)", 1, "file",
                meta["raw_bytes"], meta["file_bytes"], enc, dec, rt, note="decode = read all Signal datasets and hash raw int16 bytes; comp_bytes = FAST5 file size"))
        # h5repack variants on raw FAST5 (chrom only; raw FAST5 is generated)
        if tag == "chrom":
            raw_f5 = FAST5_DIR / "chrom_raw.fast5"
            if raw_f5.exists():
                for name, tool, flags in (
                    (f"fast5-h5repack-gzip9-{tag}", "h5repack 2.3.1 GZIP=9", ["-f", "GZIP=9"]),
                    (f"fast5-h5repack-shuf-gzip9-{tag}", "h5repack 2.3.1 SHUF+GZIP=9", ["-f", "SHUF", "-f", "GZIP=9"]),
                ):
                    if not want(name):
                        continue
                    TMP.mkdir(parents=True, exist_ok=True)
                    comp = TMP / f"{slugify(name)}.fast5"
                    enc_argv = [H5REPACK] + flags + [str(raw_f5), str(comp)]
                    enc = run_proc(enc_argv, timeout=1800)
                    comp_bytes = comp.stat().st_size if comp.exists() else 0
                    v = fast5_hash(comp)
                    rt = {"ok": bool(v.get("signal_sha256") == meta["sha256"]), "method": "signal-sha256",
                          "raw_sha256": meta["sha256"], "dec_sha256": v.get("signal_sha256"), "dec_bytes": v.get("raw_signal_bytes")}
                    dec = {"wall_s": v.get("_wall_s", 0.0), "cpu_s": v.get("_cpu_s", 0.0), "maxrss_bytes": v.get("_maxrss_bytes", 0), "rc": v.get("_rc", 0), "argv": ["fast5_signal_hash.py", str(comp)]}
                    yield (build_entry(name, "fast5-slow5", corpus, "competitor", tool, 1, "stream",
                        meta["raw_bytes"], comp_bytes, enc, dec, rt,
                        note="input = chrom_raw.fast5 (uncompressed HDF5 copy of chrom VBZ FAST5); comp_bytes = repacked FAST5 size; dec = h5py read of repacked file"))
                    try:
                        comp.unlink()
                    except FileNotFoundError:
                        pass
        # slow5tools f2s variants
        for name, tool, rec, sig, th in (
            (f"slow5-f2s-zstd-svbzd-t4-{tag}", "slow5tools 1.5.0 f2s zstd+svb-zd 4p", "zstd", "svb-zd", 4),
            (f"slow5-f2s-zstd-exzd-t4-{tag}", "slow5tools 1.5.0 f2s zstd+ex-zd 4p", "zstd", "ex-zd", 4),
            (f"slow5-f2s-zlib-svbzd-t4-{tag}", "slow5tools 1.5.0 f2s zlib+svb-zd 4p", "zlib", "svb-zd", 4),
            (f"slow5-f2s-zstd-svbzd-t1-{tag}", "slow5tools 1.5.0 f2s zstd+svb-zd 1p", "zstd", "svb-zd", 1),
        ):
            if not want(name):
                continue
            TMP.mkdir(parents=True, exist_ok=True)
            comp = TMP / f"{slugify(name)}.blow5"
            enc_argv = [SLOW5TOOLS, "f2s", f5, "-o", str(comp), "-c", rec, "-s", sig, "-p", str(th)]
            enc = run_proc(enc_argv, timeout=1800)
            comp_bytes = comp.stat().st_size if comp.exists() else 0
            # decode timing: view to /dev/null (SLOW5 ASCII formatting)
            dec_t_argv = [SLOW5TOOLS, "view", str(comp), "-t", str(th)]
            dec_t = run_proc(dec_t_argv, stdout_devnull=True, timeout=1800)
            # verify: s2f -> FAST5, hash signal bytes
            out_f5 = TMP / f"{slugify(name)}_rt.fast5"
            s2f = run_proc([SLOW5TOOLS, "s2f", str(comp), "-o", str(out_f5)], timeout=1800)
            v = fast5_hash(out_f5) if out_f5.exists() else {}
            qc = run_proc([SLOW5TOOLS, "quickcheck", str(comp)], timeout=120)
            rt = {"ok": bool(s2f["rc"] == 0 and qc["rc"] == 0 and v.get("signal_sha256") == meta["sha256"] and v.get("reads") == meta.get("reads")),
                  "method": "s2f+signal-sha256+quickcheck", "raw_sha256": meta["sha256"], "dec_sha256": v.get("signal_sha256"),
                  "dec_bytes": v.get("raw_signal_bytes"), "quickcheck_rc": qc["rc"], "s2f_rc": s2f["rc"]}
            s2f_extra = {"wall_s": s2f["wall_s"], "cpu_s": s2f["cpu_s"], "maxrss_bytes": s2f["maxrss_bytes"],
                         "mb_s": meta["raw_bytes"] / s2f["wall_s"] / 1e6 if s2f["wall_s"] > 0 else None,
                         "fast5_out_bytes": out_f5.stat().st_size if out_f5.exists() else 0}
            for p in (comp, out_f5):
                try:
                    p.unlink()
                except FileNotFoundError:
                    pass
            yield (build_entry(name, "fast5-slow5", corpus, "competitor", tool, th, "stream",
                meta["raw_bytes"], comp_bytes, enc, dec_t, rt,
                note="f2s FAST5->BLOW5; dec timing = slow5tools view to /dev/null; round-trip = s2f->FAST5 signal SHA-256 + quickcheck",
                extra={"s2f": s2f_extra}))
        # slow5tools view scaling (decode) on a temp BLOW5
        if want(f"slow5-view-t1-{tag}") or want(f"slow5-view-t4-{tag}") or want(f"slow5-view-t8-{tag}"):
            TMP.mkdir(parents=True, exist_ok=True)
            comp = TMP / f"slow5_view_{tag}.blow5"
            if not comp.exists():
                run_proc([SLOW5TOOLS, "f2s", f5, "-o", str(comp), "-c", "zstd", "-s", "svb-zd", "-p", "4"], timeout=1800)
            for th in (1, 4, 8):
                name = f"slow5-view-t{th}-{tag}"
                if not want(name):
                    continue
                dec_t = run_proc([SLOW5TOOLS, "view", str(comp), "-t", str(th)], stdout_devnull=True, timeout=1800)
                enc = {"wall_s": 0.0, "cpu_s": 0.0, "maxrss_bytes": 0, "rc": 0, "argv": []}
                yield (build_entry(name, "fast5-slow5", corpus, "competitor", f"slow5tools 1.5.0 view zstd+svb-zd {th}T", th, "stream",
                    meta["raw_bytes"], comp.stat().st_size, enc, dec_t,
                    {"ok": True, "method": "see slow5-f2s row"}, note="decode-only scaling: slow5tools view BLOW5 -> SLOW5 ASCII to /dev/null"))
            try:
                comp.unlink()
            except FileNotFoundError:
                pass


def suite_wave4(only: str | None) -> list[dict]:
    """Wave 4 corpus expansion: HG002 POD5, TB BAM, genuine CRAM v3.0, real BED,
    real BLOW5 (uhr_rna004_20k), and ont_fast5_api FAST5 tools."""
    out = []
    def want(name: str) -> bool:
        return only is None or re.search(only, name) is not None

    # --- HG002 POD5 ---
    corpus = "pod5_hg002"
    meta = CORPORA[corpus]
    if want("vbz-hg002"):
        r = run_proc([PY, str(SCRIPTS / "vbz_bench.py"), str(ROOT / meta["path"])], timeout=1800)
        try:
            v = json.loads(r["stdout"].decode())
        except Exception:
            v = {"error": r["stderr"][-500:], "roundtrip": False}
        enc = {"wall_s": v.get("enc_wall_s", 0), "cpu_s": v.get("enc_cpu_s", 0), "maxrss_bytes": v.get("peak_rss_bytes", 0), "rc": r["rc"], "argv": r["argv"]}
        dec = {"wall_s": v.get("dec_wall_s", 0), "cpu_s": v.get("dec_cpu_s", 0), "maxrss_bytes": v.get("peak_rss_bytes", 0), "rc": r["rc"], "argv": r["argv"]}
        rt = {"ok": bool(v.get("roundtrip")), "method": "sha256", "raw_sha256": v.get("samples_sha256"), "dec_sha256": v.get("decoded_sha256"), "dec_bytes": meta["raw_bytes"]}
        yield (build_entry("vbz-hg002", "wave4", corpus, "competitor", "POD5 VBZ (pod5-python 0.3.49)", 1, "in-process", meta["raw_bytes"], v.get("comp_bytes", 0), enc, dec, rt, note="in-process Python; RSS includes numpy+pod5+mmap"))
    if want("flac-8-hg002"):
        yield (measure_pipe("wave4", "flac-8-hg002", corpus, "competitor", "FLAC 1.5.0 -8", 1,
            "flac -8 --force-raw-format --endian=little --sign=signed --channels=1 --bps=16 --sample-rate=5000 -c -",
            "flac -d --force-raw-format --endian=little --sign=signed -c -", timeout=1800))
    for name, tool, th, bs in (
        ("ontz-pod5-scm3-8m-t4-hg002", "ONTZ pod5 (SCM3) 8M 4T", 4, "8M"),
        ("ontz-pod5-scm3-64m-t4-hg002", "ONTZ pod5 (SCM3) 64M 4T", 4, "64M"),
    ):
        if not want(name):
            continue
        TMP.mkdir(parents=True, exist_ok=True)
        comp = TMP / f"{slugify(name)}.ontz"
        enc_argv = fmt_argv(f"{ONTZIP} enc --codec pod5 --block-size {bs} --threads {{threads}} {{input}} {{comp}}", th, input=str(ROOT / meta["path"]), comp=str(comp))
        enc = run_proc(enc_argv, timeout=1800)
        comp_bytes = comp.stat().st_size if comp.exists() else 0
        dec_argv = fmt_argv(f"{ONTZIP} dec --threads {{threads}} {{comp}} -", th, comp=str(comp))
        dec_t = run_proc(dec_argv, stdout_devnull=True, timeout=1800)
        dec_v = run_proc(dec_argv, stdout_hash=True, timeout=1800)
        rt = {"ok": bool(dec_v["rc"] == 0 and dec_v["stdout_sha256"] == meta["file_sha256"] and dec_v["stdout_bytes"] == meta["file_bytes"]),
              "method": "sha256", "raw_sha256": meta["file_sha256"], "dec_sha256": dec_v["stdout_sha256"], "dec_bytes": dec_v["stdout_bytes"]}
        try:
            comp.unlink()
        except FileNotFoundError:
            pass
        yield (build_entry(name, "wave4", corpus, "ontz", tool, th, "file", meta["raw_bytes"], comp_bytes, enc, dec_t, rt,
                               note=f"native POD5 container; input POD5 file {meta['file_bytes']} B; round-trip byte-identical POD5",
                               extra={"container_input_bytes": meta["file_bytes"]}))

    # --- TB BAM (119,861 records) ---
    corpus = "bam_tb"
    meta = CORPORA[corpus]
    bam_path = str(ROOT / meta["path"])
    ref_path = str(ROOT / meta["ref"])
    sam_sha, sam_bytes = sam_sha256(bam_path)

    canon_ref = sam_canonical_sha256(["samtools", "view", bam_path])

    def verify_sam_tb(comp_path: Path, threads: int) -> dict:
        argv = fmt_argv("samtools view -T {ref} -@ {samtools_threads} {comp}", threads, ref=ref_path, comp=str(comp_path))
        r = sam_canonical_sha256(argv)
        qc = run_proc(["samtools", "quickcheck", str(comp_path)], timeout=120)
        return {"ok": bool(r["rc"] == 0 and r["sha256"] == canon_ref["sha256"] and r["bytes"] == canon_ref["bytes"] and qc["rc"] == 0),
                "method": "sam_canonical_sha256(tags sorted)+quickcheck", "raw_sha256": canon_ref["sha256"],
                "dec_sha256": r["sha256"], "dec_bytes": r["bytes"], "quickcheck_rc": qc["rc"],
                "raw_sam_sha256": sam_sha, "dec_sam_sha256": None}

    for name, tool, th, opt in (
        ("cram31-l9-t1-tb", "CRAM v3.1 level 9 1T", 1, "version=3.1,level=9"),
        ("cram31-l9-t4-tb", "CRAM v3.1 level 9 4T", 4, "version=3.1,level=9"),
        ("cram31-default-t1-tb", "CRAM v3.1 default 1T", 1, "version=3.1"),
    ):
        if want(name):
            enc = f"samtools view -C -T {{ref}} -O cram,{opt} -@ {{samtools_threads}} -o {{comp}} {{input}}"
            yield (measure_stream("wave4", name, corpus, "competitor", f"samtools 1.25 {tool}", th,
                enc, "samtools view -T {ref} -@ {samtools_threads} {comp}", verify_fn=verify_sam_tb,
                comp_ext=".cram", subst={"ref": ref_path}))
    if want("bgzf-l9-t1-tb"):
        yield (measure_stream("wave4", "bgzf-l9-t1-tb", corpus, "competitor", "samtools 1.25 BGZF level 9 1T", 1,
            "samtools view -b -O bam,level=9 -@ {samtools_threads} -o {comp} {input}",
            "samtools view -@ {samtools_threads} {comp}", verify_fn=verify_sam_tb, comp_ext=".bam"))
    for name, tool, th, codec in (
        ("ontz-bam-ref-t1-tb", "ONTZ bam (BAMZ v1 rANS) --ref 1T", 1, "bam"),
        ("ontz-bam-ref-t4-tb", "ONTZ bam (BAMZ v1 rANS) --ref 4T", 4, "bam"),
        ("ontz-bam-noref-t4-tb", "ONTZ bam (BAMZ v1 rANS) no-ref 4T", 4, "bam"),
    ):
        if want(name):
            refarg = "" if "noref" in name else f"--ref {ref_path} "
            yield (measure_pipe("wave4", name, corpus, "ontz", tool, th,
                f"{ONTZIP} enc --codec {codec} {refarg}--threads {{threads}} - -",
                f"{ONTZIP} dec {refarg}--threads {{threads}} - -", timeout=1800))
    if want("zstd-19-tb"):
        yield (measure_pipe("wave4", "zstd-19-tb", corpus, "competitor", "zstd 1.6.0 -19 -T1", 1, "zstd -19 -T1 -c -", "zstd -d -c -", timeout=1800))
    if want("gzip-9-tb"):
        yield (measure_pipe("wave4", "gzip-9-tb", corpus, "competitor", "gzip 487.40.2 -9", 1, "gzip -9 -c", "gzip -d -c", timeout=1800))

    # --- genuine ONT CRAM v3.0 decode + re-encode to v3.1 L9 ---
    for corpus, tag in (("cram_v30", "v30"), ("cram_v31_tumor", "v31tumor")):
        meta = CORPORA[corpus]
        cram_path = str(ROOT / meta["path"])
        ref_path = str(ROOT / meta["ref"])
        if want(f"cram-decode-{tag}"):
            dec_t = run_proc(["samtools", "view", "-T", ref_path, "-@", "0", cram_path], stdout_devnull=True, timeout=1800)
            dec_v = run_proc(["samtools", "view", "-T", ref_path, "-@", "0", cram_path], stdout_hash=True, timeout=1800)
            qc = run_proc(["samtools", "quickcheck", cram_path], timeout=120)
            rt = {"ok": bool(dec_v["rc"] == 0 and qc["rc"] == 0 and dec_v["stdout_sha256"] == meta["sha256"] and dec_v["stdout_bytes"] == meta["raw_bytes"]),
                  "method": "sam_sha256+quickcheck", "raw_sha256": meta["sha256"], "dec_sha256": dec_v["stdout_sha256"],
                  "dec_bytes": dec_v["stdout_bytes"], "quickcheck_rc": qc["rc"]}
            enc = {"wall_s": 0.0, "cpu_s": 0.0, "maxrss_bytes": 0, "rc": 0, "argv": []}
            yield (build_entry(f"cram-decode-{tag}", "wave4", corpus, "competitor", f"CRAM as-distributed ({tag}) decode 1T", 1, "file",
                meta["raw_bytes"], meta["file_bytes"], enc, dec_t, rt,
                note="decode-only benchmark of the as-distributed CRAM file; comp_bytes = CRAM file size"))
        if tag == "v30" and want("cram-v30-to-v31-l9"):
            TMP.mkdir(parents=True, exist_ok=True)
            tmp_bam = TMP / "cram_v30_decoded.bam"
            tmp_cram = TMP / "cram_v30_reencoded.cram"
            dec = run_proc(["samtools", "view", "-b", "-T", ref_path, "-@", "0", "-o", str(tmp_bam), cram_path], timeout=1800)
            enc = run_proc(["samtools", "view", "-C", "-T", ref_path, "-O", "cram,version=3.1,level=9", "-@", "0", "-o", str(tmp_cram), str(tmp_bam)], timeout=1800)
            comp_bytes = tmp_cram.stat().st_size if tmp_cram.exists() else 0
            dec_v = run_proc(["samtools", "view", "-T", ref_path, "-@", "0", str(tmp_cram)], stdout_hash=True, timeout=1800)
            rt = {"ok": bool(dec_v["rc"] == 0 and dec_v["stdout_sha256"] == meta["sha256"] and dec_v["stdout_bytes"] == meta["raw_bytes"]),
                  "method": "sam_sha256", "raw_sha256": meta["sha256"], "dec_sha256": dec_v["stdout_sha256"], "dec_bytes": dec_v["stdout_bytes"]}
            for p in (tmp_bam, tmp_cram):
                try:
                    p.unlink()
                except FileNotFoundError:
                    pass
            yield (build_entry("cram-v30-to-v31-l9", "wave4", corpus, "competitor", "CRAM v3.0 -> BAM -> CRAM v3.1 L9 1T", 1, "stream",
                meta["raw_bytes"], comp_bytes, enc, dec, rt,
                note="dec = decode CRAM v3.0 to BAM; enc = encode BAM to CRAM v3.1 level 9; comp_bytes = v3.1 size"))

    # --- real BED corpora ---
    for corpus, tag in (("bed_pileup", "pileup"), ("bed_hg002", "hg002")):
        meta = CORPORA[corpus]
        if want(f"bed-gzip-9-{tag}"):
            yield (measure_pipe("wave4", f"bed-gzip-9-{tag}", corpus, "competitor", "gzip 487.40.2 -9", 1, "gzip -9 -c", "gzip -d -c", timeout=1800))
        if want(f"bed-zstd-19-{tag}"):
            yield (measure_pipe("wave4", f"bed-zstd-19-{tag}", corpus, "competitor", "zstd 1.6.0 -19 -T1", 1, "zstd -19 -T1 -c -", "zstd -d -c -", timeout=1800))
        if want(f"bed-bgzip-9-{tag}"):
            yield (measure_pipe("wave4", f"bed-bgzip-9-{tag}", corpus, "competitor", "bgzip 1.25 -l 9", 1, "bgzip -l 9 -c", "bgzip -d -c", timeout=1800))
        if want(f"bed-bgzip-9-t4-{tag}"):
            yield (measure_pipe("wave4", f"bed-bgzip-9-t4-{tag}", corpus, "competitor", "bgzip 1.25 -@ 4 -l 9", 4, "bgzip -@ 4 -l 9 -c", "bgzip -d -c", timeout=1800))
        if want(f"bedtools-sort-{tag}"):
            TMP.mkdir(parents=True, exist_ok=True)
            sorted_path = TMP / f"bed_sorted_{tag}.bed"
            enc = run_proc(["bedtools", "sort", "-i", str(ROOT / meta["path"])], stdout_path=str(sorted_path), timeout=1800)
            import gzip as _gzip
            src_path = ROOT / meta["path"]
            opener = (lambda: _gzip.open(src_path, "rb")) if str(src_path).endswith(".gz") else (lambda: open(src_path, "rb"))
            with opener() as fh:
                in_lines = sum(1 for _ in fh)
            out_lines = sum(1 for _ in open(sorted_path, "rb"))
            h_in = hashlib.sha256()
            with opener() as fh:
                for line in sorted(fh):
                    h_in.update(line)
            h_out = hashlib.sha256()
            for line in sorted(open(sorted_path, "rb")):
                h_out.update(line)
            rt = {"ok": bool(enc["rc"] == 0 and in_lines == out_lines and h_in.hexdigest() == h_out.hexdigest()),
                  "method": "line-multiset-sha256", "lines": out_lines}
            yield (build_entry(f"bedtools-sort-{tag}", "wave4", corpus, "competitor", "bedtools 2.31.1 sort", 1, "stream",
                meta["raw_bytes"], sorted_path.stat().st_size if sorted_path.exists() else 0, enc,
                {"wall_s": 0.0, "cpu_s": 0.0, "maxrss_bytes": 0, "rc": 0, "argv": []}, rt,
                note="bedtools sort writes sorted BED (same lines, reordered); dec not applicable"))
            if want(f"bedtools-merge-{tag}"):
                m = run_proc(["bedtools", "merge", "-i", str(sorted_path)], stdout_hash=True, timeout=1800)
                yield (build_entry(f"bedtools-merge-{tag}", "wave4", corpus, "competitor", "bedtools 2.31.1 merge", 1, "stream",
                    meta["raw_bytes"], m["stdout_bytes"] or 0, m,
                    {"wall_s": 0.0, "cpu_s": 0.0, "maxrss_bytes": 0, "rc": 0, "argv": []},
                    {"ok": m["rc"] == 0, "method": "exit-code", "merged_bytes": m["stdout_bytes"], "merged_sha256": m["stdout_sha256"]},
                    note="merge of sorted BED; output is merged intervals"))
            try:
                sorted_path.unlink()
            except FileNotFoundError:
                pass

    # --- real BLOW5 (uhr_rna004_20k.blow5) ---
    corpus = "blow5_uhr"
    meta = CORPORA[corpus]
    blow5 = str(ROOT / meta["path"])
    pyslow5_py = str(TOOLS / "venv-fast5" / "bin" / "python")
    hash_json = RESULTS_DIR / "uhr_blow5_hash.json"
    if hash_json.exists():
        hj = json.loads(hash_json.read_text())
        expected_sig = hj["signal_sha256"]
        expected_set = hj.get("set_sha256")
    else:
        r = run_proc([pyslow5_py, str(SCRIPTS / "slow5_signal_hash.py"), blow5], timeout=1800)
        hj = json.loads(r["stdout"].decode())
        expected_sig = hj["signal_sha256"]
        expected_set = hj.get("set_sha256")
    for th in (1, 4, 8):
        name = f"slow5-uhr-view-t{th}"
        if want(name):
            dec_t = run_proc([SLOW5TOOLS, "view", blow5, "-t", str(th)], stdout_devnull=True, timeout=1800)
            enc = {"wall_s": 0.0, "cpu_s": 0.0, "maxrss_bytes": 0, "rc": 0, "argv": []}
            yield (build_entry(name, "wave4", corpus, "competitor", f"slow5tools 1.5.0 view zlib+svb-zd {th}T", th, "stream",
                meta["raw_bytes"], meta["file_bytes"], enc, dec_t,
                {"ok": True, "method": "see slow5-uhr-s2f"}, note="decode-only scaling: slow5tools view BLOW5 -> SLOW5 ASCII to /dev/null"))
    if want("slow5-uhr-s2f"):
        TMP.mkdir(parents=True, exist_ok=True)
        out_f5 = TMP / "uhr_rt.fast5"
        s2f = run_proc([SLOW5TOOLS, "s2f", blow5, "-o", str(out_f5)], timeout=1800)
        v = fast5_hash(out_f5) if out_f5.exists() else {}
        qc = run_proc([SLOW5TOOLS, "quickcheck", blow5], timeout=120)
        rt = {"ok": bool(s2f["rc"] == 0 and qc["rc"] == 0 and v.get("reads") == 20000
                           and (v.get("signal_sha256") == expected_sig or (expected_set is not None and v.get("set_sha256") == expected_set))),
              "method": "s2f+per-read-signal-sha256-set(pyslow5 ref)+quickcheck", "raw_sha256": expected_sig,
              "raw_set_sha256": expected_set, "dec_sha256": v.get("signal_sha256"), "dec_set_sha256": v.get("set_sha256"),
              "dec_bytes": v.get("raw_signal_bytes"), "quickcheck_rc": qc["rc"], "s2f_rc": s2f["rc"]}
        enc = {"wall_s": 0.0, "cpu_s": 0.0, "maxrss_bytes": 0, "rc": 0, "argv": []}
        yield (build_entry("slow5-uhr-s2f", "wave4", corpus, "competitor", "slow5tools 1.5.0 s2f BLOW5->FAST5 1T", 1, "stream",
            meta["raw_bytes"], meta["file_bytes"], enc, s2f, rt,
            note="decode+FAST5 encode: slow5tools s2f on real BLOW5; round-trip verified against pyslow5 signal SHA-256"))
        try:
            out_f5.unlink()
        except FileNotFoundError:
            pass
    for name, tool, rec, sig in (
        ("slow5-uhr-recompress-zstd-exzd", "slow5tools 1.5.0 view BLOW5->BLOW5 zstd+ex-zd 4T", "zstd", "ex-zd"),
        ("slow5-uhr-recompress-zstd-svbzd", "slow5tools 1.5.0 view BLOW5->BLOW5 zstd+svb-zd 4T", "zstd", "svb-zd"),
    ):
        if not want(name):
            continue
        TMP.mkdir(parents=True, exist_ok=True)
        comp = TMP / f"{slugify(name)}.blow5"
        enc_argv = [SLOW5TOOLS, "view", blow5, "-o", str(comp), "-c", rec, "-s", sig, "-t", "4"]
        enc = run_proc(enc_argv, timeout=1800)
        comp_bytes = comp.stat().st_size if comp.exists() else 0
        dec_t = run_proc([SLOW5TOOLS, "view", str(comp), "-t", "4"], stdout_devnull=True, timeout=1800)
        # pyslow5 in venv-fast5 is built without zstd support, so verify via slow5tools s2f -> FAST5 -> h5py signal hash
        out_f5 = TMP / f"{slugify(name)}_rt.fast5"
        s2f = run_proc([SLOW5TOOLS, "s2f", str(comp), "-o", str(out_f5)], timeout=1800)
        v = fast5_hash(out_f5) if out_f5.exists() else {}
        qc = run_proc([SLOW5TOOLS, "quickcheck", str(comp)], timeout=120)
        rt = {"ok": bool(enc["rc"] == 0 and s2f["rc"] == 0 and qc["rc"] == 0 and v.get("reads") == 20000
                         and (v.get("signal_sha256") == expected_sig or (expected_set is not None and v.get("set_sha256") == expected_set))),
              "method": "s2f+per-read-signal-sha256-set+quickcheck", "raw_sha256": expected_sig,
              "raw_set_sha256": expected_set, "dec_sha256": v.get("signal_sha256"), "dec_set_sha256": v.get("set_sha256"),
              "dec_bytes": v.get("raw_signal_bytes"), "quickcheck_rc": qc["rc"], "s2f_rc": s2f["rc"]}
        for p in (comp, out_f5):
            try:
                p.unlink()
            except FileNotFoundError:
                pass
        yield (build_entry(name, "wave4", corpus, "competitor", tool, 4, "stream",
            meta["raw_bytes"], comp_bytes, enc, dec_t, rt,
            note="recompress real BLOW5 (zlib+svb-zd) to zstd+signal codec; round-trip verified via slow5tools s2f -> FAST5 per-read signal SHA-256 set + quickcheck"))

    # --- ont_fast5_api FAST5 tools on real FAST5 ---
    corpus = "fast5_real"
    meta = CORPORA[corpus]
    f5 = str(ROOT / meta["path"])
    venv_bin = str(TOOLS / "venv-fast5" / "bin")
    if want("fast5-multi-to-single-real"):
        TMP.mkdir(parents=True, exist_ok=True)
        outdir = TMP / "f5_single"
        if outdir.exists():
            shutil.rmtree(outdir)
        outdir.mkdir()
        enc = run_proc([f"{venv_bin}/multi_to_single_fast5", "-i", f5, "-s", str(outdir), "-t", "4"], timeout=1800)
        total = sum(p.stat().st_size for p in outdir.rglob("*.fast5"))
        nfiles = sum(1 for _ in outdir.rglob("*.fast5"))
        eq = run_proc([PY, str(SCRIPTS / "fast5_equiv.py"), f5, str(outdir)], timeout=1800)
        try:
            ev = json.loads(eq["stdout"].decode())
        except Exception:
            ev = {"ok": False}
        rt = {"ok": bool(enc["rc"] == 0 and ev.get("ok")), "method": "per-read-signal-sha256", "files": nfiles, "equiv": ev}
        yield (build_entry("fast5-multi-to-single-real", "wave4", corpus, "competitor", "ont_fast5_api 4.1.3 multi_to_single_fast5 4T", 4, "stream",
            meta["raw_bytes"], total, enc, {"wall_s": 0.0, "cpu_s": 0.0, "maxrss_bytes": 0, "rc": 0, "argv": []}, rt,
            note=f"multi-read FAST5 -> {nfiles} single-read FAST5 files; comp_bytes = sum of output files"))
        if want("fast5-single-to-multi-real"):
            outmulti = TMP / "f5_multi_rt"
            if outmulti.exists():
                shutil.rmtree(outmulti, ignore_errors=True)
            outmulti.mkdir(parents=True, exist_ok=True)
            enc2 = run_proc([f"{venv_bin}/single_to_multi_fast5", "-i", str(outdir), "-s", str(outmulti), "-t", "4", "--recursive"], timeout=1800)
            multi_files = sorted(outmulti.rglob("*.fast5"))
            multi_bytes = sum(p.stat().st_size for p in multi_files)
            eq2 = run_proc([PY, str(SCRIPTS / "fast5_equiv.py"), f5, str(outmulti)], timeout=1800)
            try:
                ev2 = json.loads(eq2["stdout"].decode())
            except Exception:
                ev2 = {"ok": False}
            rt2 = {"ok": bool(enc2["rc"] == 0 and ev2.get("ok")), "method": "per-read-signal-sha256", "files": len(multi_files), "equiv": ev2}
            yield (build_entry("fast5-single-to-multi-real", "wave4", corpus, "competitor", "ont_fast5_api 4.1.3 single_to_multi_fast5 4T", 4, "stream",
                meta["raw_bytes"], multi_bytes, enc2,
                {"wall_s": 0.0, "cpu_s": 0.0, "maxrss_bytes": 0, "rc": 0, "argv": []}, rt2,
                note=f"single-read FAST5 dir -> {len(multi_files)} multi-read FAST5 file(s); comp_bytes = sum of output files"))
            shutil.rmtree(outmulti, ignore_errors=True)
        shutil.rmtree(outdir, ignore_errors=True)
    if want("fast5-subset-real"):
        TMP.mkdir(parents=True, exist_ok=True)
        f5dir = TMP / "f5_dir"
        f5dir.mkdir(exist_ok=True)
        link = f5dir / "real.fast5"
        if not link.exists():
            link.symlink_to(f5)
        import h5py
        with h5py.File(f5, "r") as f:
            keys = list(f.keys())
        ids = [k.replace("read_", "") for k in keys]
        sel = [ids[i] for i in (0, 500, 1000, 2000, 3000, 3999)]
        ids_file = TMP / "f5_ids6.txt"
        ids_file.write_text("\n".join(sel) + "\n")
        outdir = TMP / "f5_subset"
        if outdir.exists():
            shutil.rmtree(outdir)
        outdir.mkdir()
        enc = run_proc([f"{venv_bin}/fast5_subset", "-i", str(f5dir), "-s", str(outdir), "-l", str(ids_file), "-t", "4"], timeout=1800)
        sub = outdir / "batch0.fast5"
        eq = run_proc([PY, str(SCRIPTS / "fast5_equiv.py"), f5, str(sub), "--allow-subset"], timeout=1800)
        try:
            ev = json.loads(eq["stdout"].decode())
        except Exception:
            ev = {"ok": False}
        rt = {"ok": bool(enc["rc"] == 0 and ev.get("ok") and ev.get("common") == 6), "method": "per-read-signal-sha256-subset", "equiv": ev}
        yield (build_entry("fast5-subset-real", "wave4", corpus, "competitor", "ont_fast5_api 4.1.3 fast5_subset 4T (6 reads)", 4, "stream",
            meta["raw_bytes"], sub.stat().st_size if sub.exists() else 0, enc,
            {"wall_s": 0.0, "cpu_s": 0.0, "maxrss_bytes": 0, "rc": 0, "argv": []}, rt,
            note="random-access subset of 6 reads from 4000-read multi-FAST5; comp_bytes = output subset size"))
        shutil.rmtree(outdir, ignore_errors=True)


# ---------------------------------------------------------------------------
# Random access
# ---------------------------------------------------------------------------

def time_cmd(argv: list[str], stdout_devnull: bool = False, timeout: float = 600.0) -> dict:
    r = run_proc(argv, stdout_devnull=stdout_devnull, timeout=timeout)
    return {"argv": argv, "rc": r["rc"], "wall_s": r["wall_s"], "cpu_s": r["cpu_s"], "maxrss_bytes": r["maxrss_bytes"],
            "stdout_bytes": r["stdout_bytes"], "stdout_sha256": r["stdout_sha256"]}


def run_random_access() -> list[dict]:
    out = []
    TMP.mkdir(parents=True, exist_ok=True)
    # --- CRAM vs BAM region queries ---
    for corpus, tag, regions in (
        ("bam_tumor", "tumor", ["chr20:1000000-2000000", "chr20:10000000-11000000", "chr20:30000000-31000000"]),
        ("bam_normal", "normal", ["chr20:1000000-2000000", "chr20:10000000-11000000"]),
        ("bam_demo", "demo", ["chr20:1000000-2000000", "chr6:1000000-2000000"]),
    ):
        meta = CORPORA[corpus]
        bam = str(ROOT / meta["path"])
        ref = str(ROOT / meta["ref"])
        cram = TMP / f"ra_{tag}.cram"
        if not cram.exists():
            run_proc(["samtools", "view", "-C", "-T", ref, "-O", "cram,version=3.1,level=9", "-@", "3", "-o", str(cram), bam], timeout=1800)
        run_proc(["samtools", "index", str(cram)], timeout=600)
        # full scan counts
        full_cram = time_cmd(["samtools", "view", "-T", ref, "-c", str(cram)], timeout=600)
        full_bam = time_cmd(["samtools", "view", "-c", bam], timeout=600)
        for reg in regions:
            q_cram = time_cmd(["samtools", "view", "-T", ref, "-c", str(cram), reg], timeout=600)
            q_bam = time_cmd(["samtools", "view", "-c", bam, reg], timeout=600)
            out.append({
                "kind": "cram-vs-bam", "corpus": corpus, "region": reg,
                "cram": {"bytes": cram.stat().st_size, "query": q_cram, "full_scan": full_cram,
                         "speedup_vs_full": full_cram["wall_s"] / q_cram["wall_s"] if q_cram["wall_s"] > 0 else None},
                "bam": {"bytes": meta["file_bytes"], "query": q_bam, "full_scan": full_bam,
                        "speedup_vs_full": full_bam["wall_s"] / q_bam["wall_s"] if q_bam["wall_s"] > 0 else None},
                "reads": None, "timestamp": now_iso(),
            })
        try:
            cram.unlink()
            Path(str(cram) + ".crai").unlink()
        except FileNotFoundError:
            pass
    # --- BLOW5 index + get ---
    f5 = str(ROOT / CORPORA["fast5_chrom"]["path"]) if not CORPORA["fast5_chrom"]["path"].startswith("/") else CORPORA["fast5_chrom"]["path"]
    if Path(f5).exists():
        blow5 = TMP / "ra_chrom.blow5"
        if not blow5.exists():
            run_proc([SLOW5TOOLS, "f2s", f5, "-o", str(blow5), "-c", "zstd", "-s", "svb-zd", "-p", "4"], timeout=1800)
        # read ids from FAST5 keys
        import h5py
        with h5py.File(f5, "r") as f:
            keys = list(f.keys())
        ids = [k.replace("read_", "") for k in keys]
        sample_ids = [ids[i] for i in (0, len(ids) // 8, len(ids) // 4, len(ids) // 2, (3 * len(ids)) // 4, len(ids) - 1)]
        ids_file = TMP / "ra_ids.txt"
        ids_file.write_text("\n".join(sample_ids) + "\n")
        idx = run_proc([SLOW5TOOLS, "index", str(blow5)], timeout=600)
        idx_path = Path(str(blow5) + ".idx")
        get_idx = time_cmd([SLOW5TOOLS, "get", str(blow5), "-l", str(ids_file), "-o", "/dev/null"], timeout=600)
        full_view = time_cmd([SLOW5TOOLS, "view", str(blow5), "-t", "1"], stdout_devnull=True, timeout=600)
        # without index: move idx aside
        moved = False
        if idx_path.exists():
            idx_path.rename(str(idx_path) + ".bak")
            moved = True
        get_noidx = time_cmd([SLOW5TOOLS, "get", str(blow5), "-l", str(ids_file), "-o", "/dev/null"], timeout=600)
        if moved:
            Path(str(idx_path) + ".bak").rename(idx_path)
        out.append({
            "kind": "blow5-index-get", "corpus": "fast5_chrom", "file": str(blow5), "file_bytes": blow5.stat().st_size,
            "index_bytes": idx_path.stat().st_size if idx_path.exists() else 0,
            "index_rc": idx["rc"], "n_ids": len(sample_ids), "ids": sample_ids,
            "get_with_index": get_idx, "get_without_index": get_noidx, "full_view": full_view,
            "speedup_vs_full": full_view["wall_s"] / get_idx["wall_s"] if get_idx["wall_s"] > 0 else None,
            "speedup_vs_noidx": get_noidx["wall_s"] / get_idx["wall_s"] if get_idx["wall_s"] > 0 else None,
            "timestamp": now_iso(),
        })
        for p in (blow5, idx_path):
            try:
                p.unlink()
            except FileNotFoundError:
                pass
    # --- BED.gz + tabix ---
    for corpus, tag, regions in (
        ("bed_giab", "giab", ["chr20:1000000-2000000", "chr1:1000000-2000000"]),
        ("bed_trf", "trf", ["chr1:1000000-2000000", "chr20:1000000-2000000"]),
    ):
        meta = CORPORA[corpus]
        src = str(ROOT / meta["path"])
        gz = TMP / f"ra_{tag}.bed.gz"
        if not gz.exists():
            with open(gz, "wb") as fo:
                r = run_proc(["bgzip", "-l", "9", "-c", src], stdout_path=str(gz), timeout=1800)
        tbi = Path(str(gz) + ".tbi")
        if not tbi.exists():
            run_proc(["tabix", "-p", "bed", str(gz)], timeout=600)
        full = time_cmd(["bgzip", "-dc", str(gz)], stdout_devnull=True, timeout=600)
        for reg in regions:
            q = time_cmd(["tabix", str(gz), reg], timeout=600)
            out.append({
                "kind": "bed-tabix", "corpus": corpus, "region": reg,
                "gz_bytes": gz.stat().st_size, "tbi_bytes": tbi.stat().st_size if tbi.exists() else 0,
                "query": q, "full_scan": full,
                "speedup_vs_full": full["wall_s"] / q["wall_s"] if q["wall_s"] > 0 else None,
                "timestamp": now_iso(),
            })
        for p in (gz, tbi):
            try:
                p.unlink()
            except FileNotFoundError:
                pass
    # --- VCF.gz + tabix ---
    vcf = ROOT / CORPORA["vcf_giab"]["path"]
    tbi = Path(str(vcf) + ".tbi")
    if not tbi.exists():
        run_proc(["tabix", "-p", "vcf", str(vcf)], timeout=600)
    full = time_cmd(["bgzip", "-dc", str(vcf)], stdout_devnull=True, timeout=600)
    for reg in ["chr20:1000000-2000000", "chr1:1000000-2000000"]:
        q = time_cmd(["tabix", str(vcf), reg], timeout=600)
        out.append({
            "kind": "vcf-tabix", "corpus": "vcf_giab", "region": reg,
            "gz_bytes": vcf.stat().st_size, "tbi_bytes": tbi.stat().st_size if tbi.exists() else 0,
            "query": q, "full_scan": full,
            "speedup_vs_full": full["wall_s"] / q["wall_s"] if q["wall_s"] > 0 else None,
            "timestamp": now_iso(),
        })
    return out


# ---------------------------------------------------------------------------
# Rendering
# ---------------------------------------------------------------------------

def fmt_int(x) -> str:
    return f"{int(x):,}" if x is not None else "-"


def fmt_f(x, nd=2) -> str:
    return f"{x:.{nd}f}" if x is not None else "-"


def fmt_mib(x) -> str:
    return f"{x / (1024 * 1024):.1f}" if x else "-"


def render_table(entries: list[dict], title: str) -> str:
    lines = [f"### {title}", "",
             "| Codec | Threads | Bytes | Ratio | bits/unit | Enc MB/s | Enc CPU s | Enc RSS MiB | Dec MB/s | Dec CPU s | Dec RSS MiB | Round-trip |",
             "|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|"]
    for e in sorted(entries, key=lambda x: (x["comp_bytes"] or 1 << 62)):
        rt = e["roundtrip"]
        rt_s = "PASS" if rt.get("ok") else "FAIL"
        if rt.get("method"):
            rt_s += f" ({rt['method']})"
        lines.append(
            f"| {e['tool']} | {e['threads']} | {fmt_int(e['comp_bytes'])} | {fmt_f(e['ratio'], 3)}x | "
            f"{fmt_f(e['bits_per_unit'], 4)} | {fmt_f(e['enc']['mb_s'], 1)} | {fmt_f(e['enc']['cpu_s'], 2)} | "
            f"{fmt_mib(e['enc']['peak_rss_bytes'])} | {fmt_f(e['dec']['mb_s'], 1)} | {fmt_f(e['dec']['cpu_s'], 2)} | "
            f"{fmt_mib(e['dec']['peak_rss_bytes'])} | {rt_s} |"
        )
    lines.append("")
    return "\n".join(lines)


def render() -> None:
    res = load_results()
    TABLES_DIR.mkdir(parents=True, exist_ok=True)
    entries = res["entries"]
    by_suite: dict[str, list[dict]] = {}
    for e in entries:
        by_suite.setdefault(e["suite"], []).append(e)
    md = ["# ONTZ Wave 4 benchmark tables (generated by bench_wave4.py render)", ""]
    for suite in ("signal", "pod5", "fastq", "bam", "vcf-bed", "fast5-slow5", "wave4"):
        if suite in by_suite:
            by_corpus: dict[str, list[dict]] = {}
            for e in by_suite[suite]:
                by_corpus.setdefault(e["corpus"], []).append(e)
            for corpus, es in by_corpus.items():
                label = CORPORA.get(corpus, {}).get("label", corpus)
                md.append(render_table(es, f"{suite} — {corpus}: {label}"))
    ra = res.get("random_access") or []
    if ra:
        md += ["## Random access", "",
               "| Kind | Corpus | Region / query | Tool | Wall ms | CPU ms | RSS MiB | Output bytes | Speedup vs full |",
               "|---|---|---|---|---:|---:|---:|---:|---:|"]
        for r in ra:
            kind = r.get("kind")
            if kind == "cram-vs-bam":
                for tool in ("cram", "bam"):
                    q = r[tool]["query"]
                    md.append(f"| cram-vs-bam | {r['corpus']} | {r['region']} | {tool} ({r[tool]['bytes']:,} B) | {q['wall_s']*1000:.1f} | {q['cpu_s']*1000:.1f} | {fmt_mib(q['maxrss_bytes'])} | {q['stdout_bytes']} | {fmt_f(r[tool]['speedup_vs_full'], 1)}x |")
            elif kind == "blow5-index-get":
                for label, key in (("get (indexed)", "get_with_index"), ("get (no index)", "get_without_index"), ("view full", "full_view")):
                    q = r[key]
                    md.append(f"| blow5-index-get | {r['corpus']} | {r['n_ids']} read ids | {label} | {q['wall_s']*1000:.1f} | {q['cpu_s']*1000:.1f} | {fmt_mib(q['maxrss_bytes'])} | {q['stdout_bytes']} | {fmt_f(r.get('speedup_vs_full'), 1)}x |")
            elif kind in ("bed-tabix", "vcf-tabix"):
                q = r["query"]
                md.append(f"| {kind} | {r['corpus']} | {r['region']} | tabix ({r['gz_bytes']:,} B gz, {r['tbi_bytes']:,} B tbi) | {q['wall_s']*1000:.1f} | {q['cpu_s']*1000:.1f} | {fmt_mib(q['maxrss_bytes'])} | {q['stdout_bytes']} | {fmt_f(r.get('speedup_vs_full'), 1)}x |")
            else:
                q = r.get("query", {})
                md.append(f"| {kind} | {r.get('corpus', '')} | {r.get('region', '')} | {r.get('tool', kind)} | {q.get('wall_s', 0)*1000:.1f} | {q.get('cpu_s', 0)*1000:.1f} | {fmt_mib(q.get('maxrss_bytes', 0))} | {q.get('stdout_bytes', 0)} | {fmt_f(r.get('speedup_vs_full'), 1)}x |")
        md.append("")
    (TABLES_DIR / "wave4_tables.md").write_text("\n".join(md))
    print("\n".join(md))


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------

def main() -> int:
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("list")
    rp = sub.add_parser("run")
    rp.add_argument("--suite", required=True)
    rp.add_argument("--only", default=None)
    sub.add_parser("random-access")
    sub.add_parser("render")
    args = ap.parse_args()

    if args.cmd == "list":
        print("suites: signal, pod5, fastq, bam, vcf-bed, fast5-slow5, random-access")
        return 0
    if args.cmd == "render":
        render()
        return 0
    if args.cmd == "random-access":
        res = load_results()
        ra = run_random_access()
        res["random_access"] = ra
        save_results(res)
        print(json.dumps(ra, indent=1))
        return 0
    if args.cmd == "run":
        res = load_results()
        suite = args.suite
        if suite == "all":
            suites = ["signal", "pod5", "fastq", "bam", "vcf-bed", "fast5-slow5", "wave4"]
        else:
            suites = [suite]
        for s in suites:
            fn = {
                "signal": suite_signal, "pod5": suite_pod5, "fastq": suite_fastq,
                "bam": suite_bam, "vcf-bed": suite_vcf_bed, "fast5-slow5": suite_fast5_slow5,
                "wave4": suite_wave4,
            }.get(s)
            if fn is None:
                print(f"unknown suite {s}", file=sys.stderr)
                return 2
            print(f"== suite {s} ==", flush=True)
            entries = fn(args.only)
            for e in entries:
                upsert(res, e)
                save_results(res)
                rt = "PASS" if e["roundtrip"].get("ok") else "FAIL"
                print(f"{e['name']:<36} {e['corpus']:<12} {e['comp_bytes']:>12,} B  enc {fmt_f(e['enc']['mb_s'],1):>7} MB/s  dec {fmt_f(e['dec']['mb_s'],1):>7} MB/s  {rt}", flush=True)
        return 0
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
