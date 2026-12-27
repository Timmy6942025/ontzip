#!/usr/bin/env python3
"""ONTZ reproducible benchmark harness.

Measures compressed bytes, ratio, bits/sample or bits/base, encode/decode MB/s
(single-thread and multi-thread), peak RSS, SHA-256 round-trip status, and wall
time for any codec command.  Decompression verification is done in memory: raw
corpora are never written to disk.

Modes
-----
  baselines    Run/verify reference baselines (signal VBZ, FASTQ zstd/gzip/columnar)
  run          Run a codec command pair in pipe mode (stdin -> stdout) on a corpus
  stream       Measure streaming throughput/RSS with file stdin and /dev/null stdout
  native       Run a binary's own `bench` subcommand and parse its metrics
  scan         Discover and run bench commands in experiments/*/
  leaderboard  Render tools/leaderboard.md from the results JSON
  verify       Check recorded baseline bytes against reference numbers
  selftest     Run harness self-tests with synthetic codecs

Examples
--------
  tools/bench.sh baselines --verify
  tools/bench.sh run --name my-codec --corpus signal \
      --enc 'build/mycodec enc -t {threads}' --dec 'build/mycodec dec -t {threads}'
  tools/bench.sh native --name ontzip-signal --corpus signal \
      --cmd 'build/ontzip bench --codec signal --threads {threads} {input}'
  tools/bench.sh scan --run
  tools/bench.sh leaderboard

Conventions
-----------
* Pipe mode feeds the corpus to the encoder's stdin and the encoder's stdout to
  the decoder's stdin.  `{threads}` is replaced by the thread count; `{input}`
  is the corpus path (for native/file-based commands); `{corpus}` is
  `signal` or `fastq`.
* Native bench commands should print either a JSON object or `key=value` lines.
  Recognized keys include: bytes/compressed_bytes, ratio, enc_mb_s, dec_mb_s,
  enc_s, dec_s, peak_rss_mib/peak_rss_bytes, roundtrip/sha256_ok/verified,
  bits_per_sample/bits_per_base, wall_s.  If round-trip is not reported, the
  leaderboard says "not reported" rather than claiming verification.
* Experiments can expose a bench command either by placing a `bench.json`
  manifest in `experiments/<name>/` (see README in leaderboard) or by building
  an executable that answers `bench --help` / `--help` mentioning `bench`.
"""

from __future__ import annotations

import argparse
import datetime
import gzip
import hashlib
import json
import os
import platform
import re
import resource
import shlex
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

SCHEMA = 1
CHUNK = 1 << 20
MIB = 1024 * 1024
GIB = 1024 * MIB

# ---------------------------------------------------------------------------
# Corpus metadata (verified by `baselines`; see docs/SPEC.md section 3)
# ---------------------------------------------------------------------------

CORPORA = {
    "signal": {
        "path": "corpora/signal_subset.ontr",
        "kind": "signal",
        "file_bytes": 138208120,
        "raw_bytes": 138195036,
        "unit_count": 69097518,
        "unit_name": "sample",
        "reads": 242,
        "sha256_file": "b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d",
        "sha256_samples": "af9c243542625103cd5b18e42ed7dceef671927d3b948b16b3525f00e2483589",
    },
    "signal_raw": {
        "path": "corpora/signal_subset.ontr",
        "kind": "signal_raw",
        "raw_bytes": 138195036,
        "unit_count": 69097518,
        "unit_name": "sample",
        "reads": 242,
        "sha256_samples": "af9c243542625103cd5b18e42ed7dceef671927d3b948b16b3525f00e2483589",
        "source": "signal",
    },
    "fastq": {
        "path": "corpora/gm24631_271.fastq.gz",
        "kind": "fastq",
        "gzip_bytes": 111565984,
        "raw_bytes": 246637171,
        "unit_count": 123012560,
        "unit_name": "base",
        "records": 3886,
        "sha256_raw": "417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74",
    },
    # --- Wave 2 corpora (corpora/wave2/, verified 2026-12-26) ---
    "fastq_zymo": {
        "path": "corpora/wave2/zymo_gut_200k.fastq.gz",
        "kind": "fastq",
        "gzip_bytes": 284634034,
        "raw_bytes": 711760223,
        "unit_count": 317695885,
        "unit_name": "base",
        "records": 200000,
        "sha256_raw": "4fb5bda6856852b4e374a010e70461509ef4538851c3b6bceb1c488453f8a7e2",
        "sha256_file": "4dd14919744a6efbf4dc7243edce9cf39c19730ebb89a7263c52a1ceced9124d",
    },
    "fastq_16s": {
        "path": "corpora/wave2/bact_16s_barcode05.fastq",
        "kind": "fastq",
        "raw_bytes": 1039248644,
        "unit_count": 512598331,
        "unit_name": "base",
        "records": 334571,
        "sha256_raw": "d8ea3349fd58143fa0d6f8047847685d837f7418d6124c0d1c16841558aabffd",
        "sha256_file": "d8ea3349fd58143fa0d6f8047847685d837f7418d6124c0d1c16841558aabffd",
    },
    "bam_tumor": {
        "path": "corpora/wave2/demo_tumor.bam",
        "kind": "bam",
        "file_bytes": 207601904,
        "raw_bytes": 207601904,
        "unit_count": 224493646,
        "unit_name": "base",
        "records": 14990,
        "bases": 224493646,
        "sam_bytes": 502302551,
        "sha256_file": "3d11695b9c7b6110fafeec787c983dc30e62bc02eabfebc86b8280167c3cc485",
        "sha256_sam": "6dfe71de4d8c7c15c70e22bbfe58ede9fed0b8a2a08c7b410902da2196e6ad94",
        "ref": "corpora/wave2/chr20.fna",
        "ref_sha256": "0ff3eab72be69fad01973c2261b965e1e4bd6bc49b77bb858d603ffbe11456d7",
    },
    "bam_normal": {
        "path": "corpora/wave2/demo_normal.bam",
        "kind": "bam",
        "file_bytes": 90012452,
        "raw_bytes": 90012452,
        "unit_count": 97084654,
        "unit_name": "base",
        "records": 7642,
        "bases": 97084654,
        "sam_bytes": 214747664,
        "sha256_file": "c3d7f3c5e82732e0ade5c1524c17a03561397915f8ed410da2372443f162869e",
        "sha256_sam": "7c707cf837530f4f73b021a9307a7a1133304711a381ab8da0bf0952989f800c",
        "ref": "corpora/wave2/chr20.fna",
        "ref_sha256": "0ff3eab72be69fad01973c2261b965e1e4bd6bc49b77bb858d603ffbe11456d7",
    },
    "bam_demo": {
        "path": "corpora/wave2/demo.bam",
        "kind": "bam",
        "file_bytes": 69977139,
        "raw_bytes": 69977139,
        "unit_count": 71428107,
        "unit_name": "base",
        "records": 6632,
        "bases": 71428107,
        "sam_bytes": 168655732,
        "sha256_file": "c48afe5d794c781582dc9e0be11d4e68e4373903f1c5f15ce8beca11643b303c",
        "sha256_sam": "557f9e5473d4186d401e3a62ff552caf531a8e1202e5c31f99ebd8de59c3bc6c",
        "ref": "corpora/wave2/demo.fasta",
        "ref_sha256": "50c15bd3c4bf5a3ee288db8f48bed59801c5d522bac6ab4188a6c452fc331995",
    },
    "pod5_plasmid": {
        "path": "corpora/wave2/plasmid_556.pod5",
        "kind": "pod5",
        "file_bytes": 556222416,
        "raw_bytes": 1308261890,
        "unit_count": 654130945,
        "unit_name": "sample",
        "reads": 208,
        "sha256_file": "342d303bcd05ecb794398d12e3645e1386cddf1a7d2a2610a72da28c542af533",
        "sha256_samples": "96a8c5797b0a4737d1b7dfd0ef5279b4567b6091e75329f379c235b19e0ef2fe",
    },
    "pod5_chrom": {
        "path": "corpora/chrom_acc_576.pod5",
        "kind": "pod5",
        "file_bytes": 245311232,
        "raw_bytes": 565506140,
        "unit_count": 282753070,
        "unit_name": "sample",
        "reads": 966,
        "sha256_file": "98e2130ddf9476f6c7971c3d2d65126388ed2badfa30f4742dbd4da739a8992d",
        "sha256_samples": "ddc86c29a4a31679bd7178f73f19cb4eb2dde220701848f06ee48a431e71d60a",
    },
}

# Reference numbers from the brief / docs/BENCHMARKS.md (measured 2026-12-25).
REFERENCE = {
    "signal": {
        "vbz": {
            "bytes": 59830803,
            "b_per_sample": 0.8659,
            "bits_per_sample": 6.927,
            "ratio": 2.31,
        },
    },
    "fastq": {
        "zstd-1": {"bytes": 117798039, "enc_s": 0.42},
        "zstd-3": {"bytes": 113685781, "enc_s": 0.91},
        "zstd-19": {"bytes": 98851859, "enc_s": 142.4, "rss_mib": 235.3},
        "zstd-22": {"bytes": 96890094, "enc_s": 244.0, "rss_mib": 1034.0, "rss_text": "1.01 GB"},
        "gzip-9": {"bytes": 111431629, "enc_s": 47.4, "rss_mib": 1.5},
        "columnar-zstd-19": {
            "bytes": 94117881,
            "columns": {"seq": 28704894, "qual": 65304597, "hdr": 108390},
        },
    },
    "fastq_zymo": {
        "colord-ont-lossless": {"bytes": 183765606},
        "spring-long-lossless": {"bytes": 207489536},
        "zstd-22": {"bytes": 209193546},
        "gzip-9": {"bytes": 273403797},
        "bgzf-9": {"bytes": 282121447},
    },
    "fastq_16s": {
        "colord-ont-lossless": {"bytes": 310677652},
        "spring-long-lossless": {"bytes": 348765696},
        "zstd-22": {"bytes": 357919190},
        "bgzf-9": {"bytes": 492040937},
        "gzip-9": {"bytes": 503139806},
    },
    "bam_tumor": {
        "bam-orig": {"bytes": 207601904},
        "bam-bgzf": {"bytes": 207540478},
        "bam-bgzf9": {"bytes": 197811852},
        "bam-cram31": {"bytes": 110211169},
        "bam-cram31-l9": {"bytes": 109816467},
    },
    "bam_normal": {
        "bam-orig": {"bytes": 90012452},
        "bam-bgzf": {"bytes": 90013463},
        "bam-bgzf9": {"bytes": 85915615},
        "bam-cram31": {"bytes": 48205626},
        "bam-cram31-l9": {"bytes": 48047252},
    },
    "bam_demo": {
        "bam-orig": {"bytes": 69977139},
        "bam-bgzf": {"bytes": 69978547},
        "bam-bgzf9": {"bytes": 66487515},
        "bam-cram31": {"bytes": 53936768},
        "bam-cram31-l9": {"bytes": 53724957},
    },
    "pod5_plasmid": {
        "vbz": {"bytes": 553997927},
        "flac-8": {"bytes": 553602435},
        "zstd-22": {"bytes": 608477607},
    },
    "pod5_chrom": {
        "vbz": {"bytes": 244780185},
        "flac-8": {"bytes": 242558776},
        "zstd-22": {"bytes": 288690528},
    },
}

WAVE2_CORPORA = (
    "fastq_zymo",
    "fastq_16s",
    "bam_tumor",
    "bam_normal",
    "bam_demo",
    "pod5_plasmid",
    "pod5_chrom",
)

_CORPUS_CACHE: dict[str, dict] = {}


# ---------------------------------------------------------------------------
# Small utilities
# ---------------------------------------------------------------------------


def now_iso() -> str:
    return datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def loadavg() -> list[float]:
    try:
        return [round(x, 2) for x in os.getloadavg()]
    except OSError:
        return []


def host_info() -> dict:
    cpu = None
    try:
        out = subprocess.run(
            ["sysctl", "-n", "machdep.cpu.brand_string"],
            capture_output=True,
            text=True,
            timeout=2,
        )
        if out.returncode == 0:
            cpu = out.stdout.strip()
    except Exception:
        pass
    return {
        "platform": platform.platform(),
        "machine": platform.machine(),
        "cpu": cpu or platform.processor() or "unknown",
        "cpu_count": os.cpu_count(),
        "loadavg": loadavg(),
        "python": sys.version.split()[0],
        "timestamp": now_iso(),
    }


def clear_corpus_cache() -> None:
    _CORPUS_CACHE.clear()


def load_corpus(root: Path, name: str) -> dict:
    """Load a corpus into memory and verify its SHA-256. Never writes to disk."""
    if name in _CORPUS_CACHE:
        return _CORPUS_CACHE[name]
    meta = CORPORA[name]
    path = root / meta["path"]
    kind = meta.get("kind")
    if name == "fastq" or (kind == "fastq" and str(path).endswith(".gz")):
        with gzip.open(path, "rb") as f:
            data = f.read()
        expected = meta["sha256_raw"]
    elif kind == "fastq":
        data = path.read_bytes()
        expected = meta["sha256_raw"]
    elif name == "signal_raw":
        src = load_corpus(root, "signal")
        version, reads = parse_ontr(src["data"])
        data = b"".join(samples for ns, samples in reads)
        expected = meta["sha256_samples"]
    elif kind == "pod5":
        import numpy as np
        import pod5
        chunks = []
        reader = pod5.Reader(str(path))
        for rec in reader.reads():
            chunks.append(np.asarray(rec.signal, dtype="<i2").tobytes())
        data = b"".join(chunks)
        expected = meta["sha256_samples"]
    else:
        data = path.read_bytes()
        expected = meta["sha256_file"]
    sha = hashlib.sha256(data).hexdigest()
    entry = {
        "name": name,
        "path": str(path),
        "data": data,
        "bytes": len(data),
        "sha256": sha,
        "expected_sha256": expected,
        "verified": sha == expected,
        "meta": meta,
    }
    _CORPUS_CACHE[name] = entry
    return entry


def parse_ontr(data: bytes) -> tuple[int, list[tuple[int, bytes]]]:
    """Parse ONTR v1 into (version, [(n_samples, samples_bytes), ...])."""
    if data[:4] != b"ONTR":
        raise ValueError("not an ONTR file")
    version, n_reads = struct.unpack_from("<IQ", data, 4)
    pos = 16
    reads: list[tuple[int, bytes]] = []
    for _ in range(n_reads):
        # read_id 16 + channel u16 + well/pore/end_reason/forced u8*4
        # + read_number i32 + start_sample i64 + 4*f32 + n_samples u32 = 54 B
        pos += 50
        ns = struct.unpack_from("<I", data, pos)[0]
        pos += 4
        samples = data[pos : pos + ns * 2]
        pos += ns * 2
        reads.append((ns, samples))
    if pos != len(data):
        raise ValueError(f"ONTR parse ended at {pos}, file is {len(data)}")
    return version, reads


def compute_unit_metrics(corpus_name: str, comp_bytes: int | None) -> dict:
    meta = CORPORA[corpus_name]
    if not comp_bytes:
        return {"ratio": None, "b_per_unit": None, "bits_per_unit": None}
    raw = meta["raw_bytes"]
    units = meta["unit_count"]
    return {
        "ratio": raw / comp_bytes,
        "b_per_unit": comp_bytes / units,
        "bits_per_unit": comp_bytes * 8 / units,
    }


def format_argv(template, threads: int, input_path: Path, corpus_name: str, extra: dict | None = None) -> list[str]:
    if isinstance(template, str):
        argv = shlex.split(template)
    else:
        argv = [str(x) for x in template]
    out = []
    for a in argv:
        s = (
            a.replace("{threads}", str(threads))
            .replace("{input}", str(input_path))
            .replace("{corpus}", corpus_name)
        )
        if extra:
            for k, v in extra.items():
                s = s.replace("{" + k + "}", str(v))
        out.append(s)
    return out


def binary_info(cmd0: str, root: Path) -> dict:
    """Identify the executable behind a command (path, SHA-256, mtime) when possible."""
    p = Path(cmd0)
    if not p.is_absolute():
        cand = root / p
        if cand.is_file():
            p = cand
        else:
            w = shutil.which(cmd0)
            if not w:
                return {}
            p = Path(w)
    if not p.is_file():
        return {}
    try:
        st = p.stat()
        return {
            "binary_path": str(p),
            "binary_sha256": hashlib.sha256(p.read_bytes()).hexdigest(),
            "binary_mtime": datetime.datetime.fromtimestamp(
                st.st_mtime, datetime.timezone.utc
            ).strftime("%Y-%m-%dT%H:%M:%SZ"),
        }
    except Exception:
        return {}


def parse_threads(spec: str) -> list[int]:
    out = []
    for part in str(spec).split(","):
        part = part.strip()
        if not part:
            continue
        n = int(part)
        if n not in out:
            out.append(n)
    return sorted(out) or [1]


# ---------------------------------------------------------------------------
# Process runner: in-memory stdin/stdout, wall + CPU time, peak RSS via wait4
# ---------------------------------------------------------------------------


def run_process(
    argv: list[str],
    input_bytes: bytes | None = None,
    timeout: float | None = None,
    cwd: str | None = None,
    env: dict | None = None,
) -> dict:
    """Run argv, optionally feeding input_bytes to stdin, capturing stdout/stderr.

    Returns rc, stdout, stderr, wall_s, cpu_s (user+sys of the child), and
    maxrss_bytes (from wait4; macOS reports bytes, Linux KiB).
    """
    t0 = time.perf_counter()
    proc = subprocess.Popen(
        argv,
        stdin=subprocess.PIPE if input_bytes is not None else subprocess.DEVNULL,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        cwd=cwd,
        env=env,
        bufsize=CHUNK,
    )
    out_chunks: list[bytes] = []
    err_chunks: list[bytes] = []

    def read_stream(stream, chunks):
        try:
            while True:
                b = stream.read(CHUNK)
                if not b:
                    break
                chunks.append(b)
        except (ValueError, OSError):
            pass
        finally:
            try:
                stream.close()
            except Exception:
                pass

    def write_input():
        try:
            mv = memoryview(input_bytes)
            for i in range(0, len(mv), CHUNK):
                proc.stdin.write(mv[i : i + CHUNK])
            proc.stdin.flush()
        except (BrokenPipeError, OSError, ValueError):
            pass
        finally:
            try:
                proc.stdin.close()
            except Exception:
                pass

    threads = []
    if input_bytes is not None:
        tw = threading.Thread(target=write_input, daemon=True)
        tw.start()
        threads.append(tw)
    to = threading.Thread(target=read_stream, args=(proc.stdout, out_chunks), daemon=True)
    to.start()
    threads.append(to)
    te = threading.Thread(target=read_stream, args=(proc.stderr, err_chunks), daemon=True)
    te.start()
    threads.append(te)

    wait_result: dict = {}

    def waiter():
        try:
            pid, status, ru = os.wait4(proc.pid, 0)
            wait_result["status"] = status
            wait_result["ru"] = ru
        except (ChildProcessError, OSError) as e:
            wait_result["error"] = e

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
        t.join(5.0)
    wall = time.perf_counter() - t0

    if "status" in wait_result:
        status = wait_result["status"]
        rc = os.waitstatus_to_exitcode(status)
        ru = wait_result["ru"]
        cpu = ru.ru_utime + ru.ru_stime
        maxrss = ru.ru_maxrss if sys.platform == "darwin" else ru.ru_maxrss * 1024
    else:
        rc = -9 if timed_out else -1
        cpu = 0.0
        maxrss = 0
    proc.returncode = rc
    return {
        "argv": argv,
        "rc": rc,
        "stdout": b"".join(out_chunks),
        "stderr": b"".join(err_chunks),
        "wall_s": wall,
        "cpu_s": cpu,
        "maxrss_bytes": maxrss,
        "timed_out": timed_out,
    }


def run_process_io(
    argv: list[str],
    input_bytes: bytes | None = None,
    stdin_path: str | None = None,
    stdout_path: str | None = None,
    stdout_devnull: bool = False,
    timeout: float | None = None,
    cwd: str | None = None,
) -> dict:
    """Run argv with file/bytes stdin and file/devnull/pipe stdout; measure wall, CPU, RSS."""
    t0 = time.perf_counter()
    stdin_f = None
    stdout_f = None
    if stdin_path is not None:
        stdin_f = open(stdin_path, "rb")
        stdin_arg = stdin_f
    elif input_bytes is not None:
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
        cwd=cwd, bufsize=CHUNK,
    )
    out_chunks: list[bytes] = []
    err_chunks: list[bytes] = []

    def read_stream(stream, chunks):
        try:
            while True:
                b = stream.read(CHUNK)
                if not b:
                    break
                chunks.append(b)
        except (ValueError, OSError):
            pass
        finally:
            try:
                stream.close()
            except Exception:
                pass

    def write_input():
        try:
            mv = memoryview(input_bytes)
            for i in range(0, len(mv), CHUNK):
                proc.stdin.write(mv[i : i + CHUNK])
            proc.stdin.flush()
        except (BrokenPipeError, OSError, ValueError):
            pass
        finally:
            try:
                proc.stdin.close()
            except Exception:
                pass

    threads = []
    if stdin_path is None and input_bytes is not None:
        tw = threading.Thread(target=write_input, daemon=True)
        tw.start()
        threads.append(tw)
    if stdout_path is None and not stdout_devnull:
        to = threading.Thread(target=read_stream, args=(proc.stdout, out_chunks), daemon=True)
        to.start()
        threads.append(to)
    te = threading.Thread(target=read_stream, args=(proc.stderr, err_chunks), daemon=True)
    te.start()
    threads.append(te)

    wait_result: dict = {}

    def waiter():
        try:
            pid, status, ru = os.wait4(proc.pid, 0)
            wait_result["status"] = status
            wait_result["ru"] = ru
        except (ChildProcessError, OSError) as e:
            wait_result["error"] = e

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
        t.join(5.0)
    wall = time.perf_counter() - t0
    if "status" in wait_result:
        rc = os.waitstatus_to_exitcode(wait_result["status"])
        ru = wait_result["ru"]
        cpu = ru.ru_utime + ru.ru_stime
        maxrss = ru.ru_maxrss if sys.platform == "darwin" else ru.ru_maxrss * 1024
    else:
        rc = -9 if timed_out else -1
        cpu = 0.0
        maxrss = 0
    proc.returncode = rc
    if stdin_f is not None:
        try:
            stdin_f.close()
        except Exception:
            pass
    if stdout_f is not None:
        try:
            stdout_f.close()
        except Exception:
            pass
    return {
        "argv": argv,
        "rc": rc,
        "stdout": b"".join(out_chunks),
        "stderr": b"".join(err_chunks),
        "wall_s": wall,
        "cpu_s": cpu,
        "maxrss_bytes": maxrss,
        "timed_out": timed_out,
    }


def bench_stream(
    root: Path,
    name: str,
    corpus_name: str,
    enc_template,
    dec_template,
    threads_list: list[int],
    category: str = "ontz",
    note: str = "",
    timeout: float | None = None,
) -> dict:
    """Streaming throughput/RSS: enc stdin=corpus file (signal) or in-memory feed (fastq),
    enc stdout=compressed temp file in /tmp (removed), dec stdin=compressed file,
    dec stdout=/dev/null; round-trip verified by a separate dec pass hashing stdout."""
    corpus = load_corpus(root, corpus_name)
    raw_sha = corpus["sha256"]
    expected_len = corpus["bytes"]
    meta = CORPORA[corpus_name]
    raw_bytes = meta["raw_bytes"]
    input_path = root / meta["path"]
    runs = []
    enc_str = enc_template if isinstance(enc_template, str) else " ".join(enc_template)
    dec_str = dec_template if isinstance(dec_template, str) else " ".join(dec_template)
    enc_uses_paths = ("{comp}" in enc_str) or ("{out}" in enc_str)
    dec_uses_paths = ("{comp}" in dec_str) or ("{out}" in dec_str)
    for threads in threads_list:
        tmp = tempfile.NamedTemporaryFile(prefix="ontzip-bench-", suffix=".ontz", delete=False)
        tmp_path = tmp.name
        tmp.close()
        extra = {"comp": tmp_path, "out": "/dev/null"}
        enc_argv = format_argv(enc_template, threads, input_path, corpus_name, extra=extra)
        dec_argv = format_argv(dec_template, threads, input_path, corpus_name, extra=extra)
        binfo_enc = binary_info(enc_argv[0], root)
        binfo_dec = binary_info(dec_argv[0], root)
        try:
            load_start = loadavg()
            if enc_uses_paths:
                enc = run_process_io(enc_argv, stdout_devnull=True, timeout=timeout)
            elif corpus_name == "signal":
                enc = run_process_io(
                    enc_argv, stdin_path=str(input_path), stdout_path=tmp_path, timeout=timeout
                )
            else:
                enc = run_process_io(
                    enc_argv, input_bytes=corpus["data"], stdout_path=tmp_path, timeout=timeout
                )
            enc_ok = enc["rc"] == 0 and not enc.get("timed_out")
            comp_bytes = os.path.getsize(tmp_path) if enc_ok else None
            if enc_ok:
                if dec_uses_paths:
                    dec = run_process_io(dec_argv, stdout_devnull=True, timeout=timeout)
                else:
                    dec = run_process_io(
                        dec_argv, stdin_path=tmp_path, stdout_devnull=True, timeout=timeout
                    )
                if dec_uses_paths:
                    ver_argv = format_argv(
                        dec_template, threads, input_path, corpus_name,
                        extra={"comp": tmp_path, "out": "-"},
                    )
                    ver = run_process_io(ver_argv, timeout=timeout)
                else:
                    ver = run_process_io(dec_argv, stdin_path=tmp_path, timeout=timeout)
            else:
                dec = {"rc": None, "wall_s": None, "cpu_s": None, "maxrss_bytes": 0, "stderr": b"", "timed_out": False}
                ver = {"rc": None, "stdout": b"", "stderr": b""}
            ver_sha = hashlib.sha256(ver["stdout"]).hexdigest() if ver.get("rc") == 0 else None
            roundtrip = bool(
                enc_ok
                and dec.get("rc") == 0
                and ver.get("rc") == 0
                and ver_sha == raw_sha
                and len(ver["stdout"]) == expected_len
            )
            enc_wall = enc["wall_s"]
            dec_wall = dec.get("wall_s")
            enc_rss = enc["maxrss_bytes"] / MIB if enc["maxrss_bytes"] else None
            dec_rss = dec["maxrss_bytes"] / MIB if dec.get("maxrss_bytes") else None
            unit = compute_unit_metrics(corpus_name, comp_bytes)
            run = {
                "threads": threads,
                "bytes": comp_bytes,
                "ratio": unit["ratio"],
                "b_per_unit": unit["b_per_unit"],
                "bits_per_unit": unit["bits_per_unit"],
                "enc_wall_s": enc_wall,
                "enc_cpu_s": enc["cpu_s"],
                "enc_mb_s": raw_bytes / enc_wall / 1e6 if enc_wall > 0 else None,
                "enc_cpu_mb_s": raw_bytes / enc["cpu_s"] / 1e6 if enc["cpu_s"] > 0 else None,
                "enc_rss_mib": enc_rss,
                "dec_wall_s": dec_wall,
                "dec_cpu_s": dec.get("cpu_s"),
                "dec_mb_s": raw_bytes / dec_wall / 1e6 if dec_wall and dec_wall > 0 else None,
                "dec_cpu_mb_s": raw_bytes / dec["cpu_s"] / 1e6 if dec.get("cpu_s") and dec["cpu_s"] > 0 else None,
                "dec_rss_mib": dec_rss,
                "peak_rss_mib": max([x for x in (enc_rss, dec_rss) if x is not None], default=None),
                "roundtrip": roundtrip if enc_ok else None,
                "roundtrip_source": "harness-stream-verify" if enc_ok else None,
                "sha256_raw": raw_sha,
                "sha256_comp": None,
                "sha256_decoded": ver_sha,
                "enc_rc": enc["rc"],
                "dec_rc": dec.get("rc"),
                "ver_rc": ver.get("rc"),
                "enc_timed_out": enc.get("timed_out", False),
                "dec_timed_out": dec.get("timed_out", False),
                "enc_stderr_tail": enc["stderr"].decode(errors="replace")[-500:],
                "dec_stderr_tail": dec.get("stderr", b"").decode(errors="replace")[-500:],
                "command_enc": " ".join(shlex.quote(a) for a in enc_argv),
                "command_dec": " ".join(shlex.quote(a) for a in dec_argv),
                "binary_path": binfo_enc.get("binary_path"),
                "binary_sha256": binfo_enc.get("binary_sha256"),
                "binary_mtime": binfo_enc.get("binary_mtime"),
                "dec_binary_path": binfo_dec.get("binary_path"),
                "dec_binary_sha256": binfo_dec.get("binary_sha256"),
                "stream_mode": (
                    "file-paths" if (enc_uses_paths or dec_uses_paths)
                    else ("file" if corpus_name == "signal" else "memory-feed")
                ),
                "wall_s": (enc_wall + dec_wall) if dec_wall is not None else enc_wall,
                "loadavg_start": load_start,
                "loadavg_end": loadavg(),
                "timestamp": now_iso(),
            }
        finally:
            try:
                os.unlink(tmp_path)
            except OSError:
                pass
        runs.append(run)
    return {
        "name": name,
        "corpus": corpus_name,
        "category": category,
        "mode": "stream",
        "source": "harness",
        "enc_template": enc_template if isinstance(enc_template, str) else " ".join(enc_template),
        "dec_template": dec_template if isinstance(dec_template, str) else " ".join(dec_template),
        "note": note or (
            "streaming throughput/RSS: enc stdin=corpus file (signal) or in-memory feed (fastq), "
            "enc stdout=compressed temp file in /tmp (removed); dec stdin=compressed file, "
            "dec stdout=/dev/null; round-trip verified by separate dec pass hashing stdout; "
            "no decompressed corpus written to disk"
        ),
        "corpus_verified": corpus["verified"],
        "runs": runs,
        "timestamp": now_iso(),
    }


# ---------------------------------------------------------------------------
# Pipe-mode codec benchmark
# ---------------------------------------------------------------------------


def bench_pipe(
    root: Path,
    name: str,
    corpus_name: str,
    enc_template,
    dec_template,
    threads_list: list[int],
    category: str = "experiment",
    note: str = "",
    timeout: float | None = None,
    enc_mt: bool | None = None,
    dec_mt: bool | None = None,
    source: str = "harness",
) -> dict:
    corpus = load_corpus(root, corpus_name)
    raw = corpus["data"]
    raw_sha = corpus["sha256"]
    meta = CORPORA[corpus_name]
    raw_bytes = meta["raw_bytes"]
    input_path = root / meta["path"]
    enc_has_threads = "{threads}" in (enc_template if isinstance(enc_template, str) else " ".join(enc_template))
    dec_has_threads = "{threads}" in (dec_template if isinstance(dec_template, str) else " ".join(dec_template))
    if enc_mt is None:
        enc_mt = enc_has_threads
    if dec_mt is None:
        dec_mt = dec_has_threads

    runs = []
    st_comp = None
    st_enc_run = None
    for threads in threads_list:
        if threads != 1 and not enc_mt and not dec_mt:
            continue
        load_start = loadavg()
        enc_argv = format_argv(enc_template, threads, input_path, corpus_name)
        binfo_enc = binary_info(enc_argv[0], root)
        if threads != 1 and not enc_mt and st_comp is not None:
            comp = st_comp
            enc = {
                "rc": 0,
                "wall_s": st_enc_run["enc_wall_s"],
                "cpu_s": st_enc_run["enc_cpu_s"] or 0.0,
                "maxrss_bytes": (st_enc_run["enc_rss_mib"] or 0) * MIB,
                "stderr": b"",
                "timed_out": False,
                "reused": True,
            }
        else:
            enc = run_process(enc_argv, input_bytes=raw, timeout=timeout)
            comp = enc["stdout"]
        comp_sha = hashlib.sha256(comp).hexdigest() if enc["rc"] == 0 else None
        if threads == 1 and enc["rc"] == 0:
            st_comp = comp
        enc_ok = enc["rc"] == 0 and not enc.get("timed_out")
        enc_wall = enc["wall_s"]
        enc_cpu = enc["cpu_s"]
        enc_rss_mib = enc["maxrss_bytes"] / MIB if enc["maxrss_bytes"] else None
        comp_bytes = len(comp) if enc_ok else None
        unit = compute_unit_metrics(corpus_name, comp_bytes)

        dec = None
        dec_skipped = False
        binfo_dec = {}
        if not enc_ok:
            dec_skipped = True
        elif threads != 1 and not dec_mt:
            dec_skipped = True
        else:
            dec_argv = format_argv(dec_template, threads, input_path, corpus_name)
            binfo_dec = binary_info(dec_argv[0], root)
            dec = run_process(dec_argv, input_bytes=comp, timeout=timeout)

        if dec is not None:
            dec_out = dec["stdout"]
            dec_sha = hashlib.sha256(dec_out).hexdigest()
            dec_ok = dec["rc"] == 0 and not dec.get("timed_out")
            roundtrip = bool(
                enc_ok
                and dec_ok
                and dec_sha == raw_sha
                and len(dec_out) == len(raw)
                and dec_out == raw
            )
            dec_wall = dec["wall_s"]
            dec_cpu = dec["cpu_s"]
            dec_rss_mib = dec["maxrss_bytes"] / MIB if dec["maxrss_bytes"] else None
            dec_rc = dec["rc"]
            dec_stderr = dec["stderr"].decode(errors="replace")[-500:]
            dec_timed_out = dec.get("timed_out", False)
            dec_cmd = " ".join(shlex.quote(a) for a in dec["argv"])
            dec_mb_s = raw_bytes / dec_wall / 1e6 if dec_wall > 0 else None
            dec_cpu_mb_s = raw_bytes / dec_cpu / 1e6 if dec_cpu and dec_cpu > 0 else None
            del dec_out
        else:
            dec_sha = None
            roundtrip = None
            dec_wall = None
            dec_cpu = None
            dec_rss_mib = None
            dec_rc = None
            dec_stderr = ""
            dec_timed_out = False
            dec_cmd = ""
            dec_mb_s = None
            dec_cpu_mb_s = None

        enc_mb_s = raw_bytes / enc_wall / 1e6 if enc_wall > 0 else None
        enc_cpu_mb_s = raw_bytes / enc_cpu / 1e6 if enc_cpu and enc_cpu > 0 else None
        peak_rss = max([x for x in (enc_rss_mib, dec_rss_mib) if x is not None], default=None)
        run = {
            "threads": threads,
            "bytes": comp_bytes,
            "ratio": unit["ratio"],
            "b_per_unit": unit["b_per_unit"],
            "bits_per_unit": unit["bits_per_unit"],
            "enc_wall_s": enc_wall,
            "enc_cpu_s": enc_cpu,
            "enc_mb_s": enc_mb_s,
            "enc_cpu_mb_s": enc_cpu_mb_s,
            "enc_rss_mib": enc_rss_mib,
            "dec_wall_s": dec_wall,
            "dec_cpu_s": dec_cpu,
            "dec_mb_s": dec_mb_s,
            "dec_cpu_mb_s": dec_cpu_mb_s,
            "dec_rss_mib": dec_rss_mib,
            "peak_rss_mib": peak_rss,
            "roundtrip": roundtrip,
            "roundtrip_source": "harness" if roundtrip is not None else None,
            "sha256_raw": raw_sha,
            "sha256_comp": comp_sha,
            "sha256_decoded": dec_sha,
            "enc_rc": enc["rc"],
            "dec_rc": dec_rc,
            "enc_timed_out": enc.get("timed_out", False),
            "dec_timed_out": dec_timed_out,
            "enc_reused": bool(enc.get("reused", False)),
            "dec_skipped": dec_skipped,
            "dec_note": "single-threaded decode; see ST run" if dec_skipped and enc_ok else "",
            "enc_stderr_tail": enc["stderr"].decode(errors="replace")[-500:],
            "dec_stderr_tail": dec_stderr,
            "command_enc": " ".join(shlex.quote(a) for a in enc_argv),
            "command_dec": dec_cmd,
            "binary_path": binfo_enc.get("binary_path"),
            "binary_sha256": binfo_enc.get("binary_sha256"),
            "binary_mtime": binfo_enc.get("binary_mtime"),
            "dec_binary_path": binfo_dec.get("binary_path"),
            "dec_binary_sha256": binfo_dec.get("binary_sha256"),
            "loadavg_start": load_start,
            "loadavg_end": loadavg(),
            "timestamp": now_iso(),
        }
        runs.append(run)
        if threads == 1:
            st_enc_run = run

    return {
        "name": name,
        "corpus": corpus_name,
        "category": category,
        "mode": "pipe",
        "source": source,
        "enc_template": enc_template if isinstance(enc_template, str) else " ".join(enc_template),
        "dec_template": dec_template if isinstance(dec_template, str) else " ".join(dec_template),
        "enc_mt": enc_mt,
        "dec_mt": dec_mt,
        "note": note,
        "corpus_verified": corpus["verified"],
        "runs": runs,
        "timestamp": now_iso(),
    }


# ---------------------------------------------------------------------------
# Native bench output parsing
# ---------------------------------------------------------------------------


def _norm_key(k: str) -> str:
    return re.sub(r"[^a-z0-9]+", "_", str(k).strip().lower()).strip("_")


def _to_float(v) -> float | None:
    if isinstance(v, bool):
        return None
    if isinstance(v, (int, float)):
        return float(v)
    try:
        return float(str(v).strip())
    except (TypeError, ValueError):
        return None


def _to_int(v) -> int | None:
    f = _to_float(v)
    if f is None:
        return None
    try:
        return int(round(f))
    except (ValueError, OverflowError):
        return None


def _to_bool(v) -> bool | None:
    if isinstance(v, bool):
        return v
    s = str(v).strip().lower()
    head = re.split(r"[\s(,;:]", s, maxsplit=1)[0] if s else ""
    for cand in (s, head):
        if cand in ("true", "1", "yes", "ok", "pass", "passed", "match", "matched", "verified", "lossless"):
            return True
        if cand in ("false", "0", "no", "fail", "failed", "mismatch", "mismatched", "corrupt", "error"):
            return False
    return None


def _pick(metrics: dict, names: list[str]):
    for n in names:
        if n in metrics and metrics[n] not in (None, ""):
            return metrics[n]
    return None


def parse_native_output(text: str) -> dict:
    """Parse JSON or key=value / key: value metrics from native bench output."""
    metrics: dict = {}
    candidates = [text.strip()]
    if "{" in text and "}" in text:
        candidates.append(text[text.find("{") : text.rfind("}") + 1].strip())
    candidates += [ln.strip() for ln in reversed(text.splitlines()) if ln.strip().startswith("{")]
    for cand in candidates:
        if not cand:
            continue
        try:
            obj = json.loads(cand)
        except Exception:
            continue
        if isinstance(obj, dict):
            for k, v in obj.items():
                metrics[_norm_key(k)] = v
            break
    kv_re = re.compile(
        r"(?m)^\s*([A-Za-z][A-Za-z0-9 _\-]*?)\s*[:=]\s*"
        r"([-+]?\d+(?:\.\d+)?(?:[eE][-+]?\d+)?|true|false|yes|no|ok|pass|fail|match|mismatch)\s*$",
        re.IGNORECASE,
    )
    for m in kv_re.finditer(text):
        k = _norm_key(m.group(1))
        if k not in metrics:
            metrics[k] = m.group(2).strip()
    # Multiple key=value pairs on one line (fq-columnar, fq-compete, etc.).
    for m in re.finditer(r"(?<![A-Za-z0-9_])([A-Za-z_][A-Za-z0-9_]*)=([^\s,]+)", text):
        k = _norm_key(m.group(1))
        if k not in metrics:
            metrics[k] = m.group(2).strip()
    # ontzip bench output lines.
    m = re.search(r"(?m)^\s*single_thread:\s*enc\s*([0-9.]+)\s*MB/s,\s*dec\s*([0-9.]+)\s*MB/s", text)
    if m:
        metrics.setdefault("enc_mb_s", float(m.group(1)))
        metrics.setdefault("dec_mb_s", float(m.group(2)))
    m = re.search(r"(?m)^\s*multi_thread\s*\((\d+)\):\s*enc\s*([0-9.]+)\s*MB/s,\s*dec\s*([0-9.]+)\s*MB/s", text)
    if m:
        metrics.setdefault("mt_threads", int(m.group(1)))
        metrics.setdefault("enc_mb_s_mt", float(m.group(2)))
        metrics.setdefault("dec_mb_s_mt", float(m.group(3)))
    m = re.search(r"(?m)^\s*peak_rss:\s*([0-9.]+)\s*MB", text)
    if m:
        metrics.setdefault("peak_rss_mib", float(m.group(1)))
    m = re.search(r"(?m)^\s*ratio:\s*([0-9.]+)x", text)
    if m:
        metrics.setdefault("ratio", float(m.group(1)))
    m = re.search(r"(?m)^\s*round_trip:\s*([A-Za-z]+)", text)
    if m:
        metrics.setdefault("round_trip", m.group(1))
    m = re.search(r"(\d+\.\d+)\s+real", text)
    if m and "wall_s" not in metrics:
        metrics["wall_s"] = float(m.group(1))
    m = re.search(r"(\d+)\s+maximum resident set size", text)
    if m and "maxrss_bytes" not in metrics:
        metrics["maxrss_bytes"] = int(m.group(1))
    return metrics


def parse_rss_mib(metrics: dict, prefix: str = "") -> float | None:
    keys = [
        "peak_rss_mib", "peak_rss_mb", "peak_rss_bytes", "peak_rss",
        "rss_mib", "rss_mb", "rss_bytes", "rss",
        "max_rss_mib", "max_rss_bytes", "maxrss_bytes", "maxrss",
    ]
    for base in keys:
        k = prefix + base
        if k in metrics:
            v = _to_float(metrics[k])
            if v is None:
                continue
            if k.endswith("_mib"):
                return v
            if k.endswith("_mb"):
                return v * 1e6 / MIB
            if k.endswith("_bytes") or k.endswith("maxrss_bytes"):
                return v / MIB
            if v > 1e6:
                return v / MIB
            if v > 1000:
                return v / 1024.0
            return v
    return None


def parse_roundtrip(metrics: dict) -> bool | None:
    for k in [
        "roundtrip", "round_trip", "sha256_ok", "sha256_match", "sha256_verified",
        "verified", "lossless", "lossless_ok", "roundtrip_ok", "roundtrip_status",
        "exact", "exact_match", "hash_ok", "blake3_ok",
    ]:
        if k in metrics:
            b = _to_bool(metrics[k])
            if b is not None:
                return b
    for a, b in (
        ("blake3_raw", "blake3_dec"),
        ("sha256_raw", "sha256_dec"),
        ("hash_raw", "hash_dec"),
    ):
        if a in metrics and b in metrics:
            va, vb = str(metrics[a]).strip(), str(metrics[b]).strip()
            if va and vb:
                return va == vb
    for k in ("status", "result"):
        if k in metrics:
            b = _to_bool(metrics[k])
            if b is not None:
                return b
    return None


def bench_native(
    root: Path,
    name: str,
    corpus_name: str,
    cmd_template,
    threads_list: list[int],
    category: str = "experiment",
    note: str = "",
    timeout: float | None = None,
    source: str = "native",
    feed_stdin: bool = False,
) -> dict:
    corpus = load_corpus(root, corpus_name)
    meta = CORPORA[corpus_name]
    raw_bytes = meta["raw_bytes"]
    input_path = root / meta["path"]
    runs = []
    for threads in threads_list:
        argv = format_argv(cmd_template, threads, input_path, corpus_name)
        res = run_process(
            argv,
            input_bytes=corpus["data"] if feed_stdin else None,
            timeout=timeout,
        )
        text = res["stdout"].decode(errors="replace")
        err_text = res["stderr"].decode(errors="replace")
        parsed = parse_native_output(text + "\n" + err_text)
        bytes_v = _to_int(_pick(parsed, ["bytes", "compressed_bytes", "comp_bytes", "container_bytes", "size", "out_bytes", "compressed"]))
        unit = compute_unit_metrics(corpus_name, bytes_v)
        enc_mb_s_st = _to_float(_pick(parsed, [
            "enc_mb_s", "encode_mb_s", "enc_mbps", "encode_mbps",
            "enc_mbs", "encode_mbs", "enc_speed_mb_s", "encode_speed_mb_s",
        ]))
        dec_mb_s_st = _to_float(_pick(parsed, [
            "dec_mb_s", "decode_mb_s", "dec_mbps", "decode_mbps",
            "dec_mbs", "decode_mbs", "dec_speed_mb_s", "decode_speed_mb_s",
        ]))
        enc_mb_s_mt = _to_float(_pick(parsed, ["enc_mb_s_mt", "enc_mbps_mt", "encode_mb_s_mt", "encode_mbps_mt"]))
        dec_mb_s_mt = _to_float(_pick(parsed, ["dec_mb_s_mt", "dec_mbps_mt", "decode_mb_s_mt", "decode_mbps_mt"]))
        mt_threads = _to_int(_pick(parsed, ["mt_threads", "multi_threads", "threads_mt"]))
        enc_wall_s_st = _to_float(_pick(parsed, [
            "enc_wall_s", "enc_s", "encode_s", "encode_time_s", "enc_time_s", "encode_seconds",
        ]))
        dec_wall_s_st = _to_float(_pick(parsed, [
            "dec_wall_s", "dec_s", "decode_s", "decode_time_s", "dec_time_s", "decode_seconds",
        ]))
        enc_ns = _to_float(_pick(parsed, ["enc_ns", "encode_ns"]))
        dec_ns = _to_float(_pick(parsed, ["dec_ns", "decode_ns"]))
        if enc_wall_s_st is None and enc_ns is not None:
            enc_wall_s_st = enc_ns / 1e9
        if dec_wall_s_st is None and dec_ns is not None:
            dec_wall_s_st = dec_ns / 1e9
        wall_s = _to_float(_pick(parsed, [
            "wall_s", "wall_time", "wall_time_s", "seconds", "time_s", "elapsed_s", "total_s",
        ]))
        if wall_s is None:
            wall_s = res["wall_s"]
        peak_rss = parse_rss_mib(parsed)
        rss_source = "native" if peak_rss is not None else None
        if peak_rss is None and res["maxrss_bytes"]:
            peak_rss = res["maxrss_bytes"] / MIB
            rss_source = "process"
        enc_rss = parse_rss_mib(parsed, prefix="enc_")
        dec_rss = parse_rss_mib(parsed, prefix="dec_")
        roundtrip = parse_roundtrip(parsed)
        load_start = loadavg()
        load_end = loadavg()
        cmd_str = " ".join(shlex.quote(a) for a in argv)
        binfo = binary_info(argv[0], root)

        def derive(enc_mb, dec_mb, enc_w, dec_w):
            if enc_w is None and enc_mb:
                enc_w = raw_bytes / (enc_mb * 1e6)
            if enc_mb is None and enc_w:
                enc_mb = raw_bytes / enc_w / 1e6
            if dec_w is None and dec_mb:
                dec_w = raw_bytes / (dec_mb * 1e6)
            if dec_mb is None and dec_w:
                dec_mb = raw_bytes / dec_w / 1e6
            return enc_mb, dec_mb, enc_w, dec_w

        variants = []
        if len(threads_list) == 1 and (enc_mb_s_mt is not None or dec_mb_s_mt is not None) and mt_threads:
            e, d, ew, dw = derive(enc_mb_s_st, dec_mb_s_st, enc_wall_s_st, dec_wall_s_st)
            variants.append((1, e, d, ew, dw))
            e2, d2, ew2, dw2 = derive(enc_mb_s_mt, dec_mb_s_mt, None, None)
            variants.append((mt_threads, e2, d2, ew2, dw2))
        else:
            for t in threads_list:
                if t == 1:
                    e, d, ew, dw = derive(enc_mb_s_st, dec_mb_s_st, enc_wall_s_st, dec_wall_s_st)
                else:
                    e, d, ew, dw = derive(
                        enc_mb_s_mt if enc_mb_s_mt is not None else enc_mb_s_st,
                        dec_mb_s_mt if dec_mb_s_mt is not None else dec_mb_s_st,
                        None,
                        None,
                    )
                variants.append((t, e, d, ew, dw))
        for t, enc_mb_s, dec_mb_s, enc_wall_s, dec_wall_s in variants:
            variant_wall = wall_s
            if enc_wall_s is not None and dec_wall_s is not None:
                variant_wall = enc_wall_s + dec_wall_s
            run = {
                "threads": t,
                "bytes": bytes_v,
                "ratio": unit["ratio"],
                "b_per_unit": unit["b_per_unit"],
                "bits_per_unit": unit["bits_per_unit"],
                "enc_wall_s": enc_wall_s,
                "enc_cpu_s": None,
                "enc_mb_s": enc_mb_s,
                "enc_cpu_mb_s": None,
                "enc_rss_mib": enc_rss,
                "dec_wall_s": dec_wall_s,
                "dec_cpu_s": None,
                "dec_mb_s": dec_mb_s,
                "dec_cpu_mb_s": None,
                "dec_rss_mib": dec_rss,
                "peak_rss_mib": peak_rss,
                "rss_source": rss_source,
                "roundtrip": roundtrip,
                "roundtrip_source": "native" if roundtrip is not None else None,
                "sha256_raw": corpus["sha256"],
                "sha256_comp": None,
                "sha256_decoded": None,
                "rc": res["rc"],
                "timed_out": res.get("timed_out", False),
                "process_wall_s": res["wall_s"],
                "process_cpu_s": res["cpu_s"],
                "process_rss_mib": res["maxrss_bytes"] / MIB if res["maxrss_bytes"] else None,
                "wall_s": variant_wall,
                "stdout_tail": text[-1000:],
                "stderr_tail": err_text[-1000:],
                "parsed_metrics": parsed,
                "command": cmd_str,
                "binary_path": binfo.get("binary_path"),
                "binary_sha256": binfo.get("binary_sha256"),
                "binary_mtime": binfo.get("binary_mtime"),
                "loadavg_start": load_start,
                "loadavg_end": load_end,
                "timestamp": now_iso(),
            }
            runs.append(run)
    return {
        "name": name,
        "corpus": corpus_name,
        "category": category,
        "mode": "native",
        "source": source,
        "cmd_template": cmd_template if isinstance(cmd_template, str) else " ".join(cmd_template),
        "feed_stdin": feed_stdin,
        "note": note,
        "corpus_verified": corpus["verified"],
        "runs": runs,
        "timestamp": now_iso(),
    }


# ---------------------------------------------------------------------------
# Baselines
# ---------------------------------------------------------------------------


def bench_vbz(root: Path) -> dict:
    corpus = load_corpus(root, "signal")
    data = corpus["data"]
    version, reads = parse_ontr(data)
    h = hashlib.sha256()
    total_samples = 0
    for ns, samples in reads:
        h.update(samples)
        total_samples += ns
    samples_sha = h.hexdigest()
    meta = CORPORA["signal"]
    samples_ok = (
        version == 1
        and len(reads) == meta["reads"]
        and total_samples == meta["unit_count"]
        and samples_sha == meta["sha256_samples"]
    )
    try:
        import numpy as np
        import pod5
    except Exception as e:  # pragma: no cover - depends on interpreter
        return {
            "name": "vbz",
            "corpus": "signal",
            "category": "baseline",
            "mode": "in-process",
            "source": "pod5-python",
            "note": "pod5/numpy unavailable in this interpreter; run via tools/bench.sh (venv python)",
            "error": str(e),
            "corpus_verified": corpus["verified"] and samples_ok,
            "runs": [],
            "timestamp": now_iso(),
        }
    # Warm up library / allocator on the first read so timings measure codec work.
    ns0, s0 = reads[0]
    c0 = pod5.vbz_compress_signal(np.frombuffer(s0, dtype="<i2"))
    _ = pod5.vbz_decompress_signal(c0, ns0)
    del c0

    load_start = loadavg()
    t0 = time.perf_counter()
    tc0 = time.process_time()
    comps = []
    for ns, samples in reads:
        comps.append(pod5.vbz_compress_signal(np.frombuffer(samples, dtype="<i2")))
    enc_wall = time.perf_counter() - t0
    enc_cpu = time.process_time() - tc0
    comp_bytes = sum(len(c) for c in comps)

    t0 = time.perf_counter()
    tc0 = time.process_time()
    ok = True
    for (ns, samples), c in zip(reads, comps):
        dec = pod5.vbz_decompress_signal(c, ns)
        if dec.tobytes() != samples:
            ok = False
            break
    dec_wall = time.perf_counter() - t0
    dec_cpu = time.process_time() - tc0
    load_end = loadavg()
    rss_bytes = resource.getrusage(resource.RUSAGE_SELF).ru_maxrss
    if sys.platform != "darwin":
        rss_bytes *= 1024
    raw_bytes = meta["raw_bytes"]
    unit = compute_unit_metrics("signal", comp_bytes)
    run = {
        "threads": 1,
        "bytes": comp_bytes,
        "ratio": unit["ratio"],
        "b_per_unit": unit["b_per_unit"],
        "bits_per_unit": unit["bits_per_unit"],
        "enc_wall_s": enc_wall,
        "enc_cpu_s": enc_cpu,
        "enc_mb_s": raw_bytes / enc_wall / 1e6,
        "enc_cpu_mb_s": raw_bytes / enc_cpu / 1e6 if enc_cpu > 0 else None,
        "enc_rss_mib": rss_bytes / MIB,
        "dec_wall_s": dec_wall,
        "dec_cpu_s": dec_cpu,
        "dec_mb_s": raw_bytes / dec_wall / 1e6,
        "dec_cpu_mb_s": raw_bytes / dec_cpu / 1e6 if dec_cpu > 0 else None,
        "dec_rss_mib": rss_bytes / MIB,
        "peak_rss_mib": rss_bytes / MIB,
        "rss_scope": "python-process (includes numpy+pod5)",
        "roundtrip": bool(ok),
        "roundtrip_source": "harness",
        "sha256_raw": samples_sha,
        "sha256_decoded": samples_sha if ok else None,
        "enc_rc": 0,
        "dec_rc": 0,
        "command": "pod5.vbz_compress_signal / pod5.vbz_decompress_signal per ONTR read",
        "loadavg_start": load_start,
        "loadavg_end": load_end,
        "timestamp": now_iso(),
        "samples_verified": samples_ok,
    }
    return {
        "name": "vbz",
        "corpus": "signal",
        "category": "baseline",
        "mode": "in-process",
        "source": "pod5-python",
        "note": (
            "POD5 VBZ sum over 242 ONTR reads; Python binding, single-threaded "
            "(ThreadPoolExecutor 4/8 workers slower); RSS includes Python+numpy+pod5"
        ),
        "corpus_verified": corpus["verified"] and samples_ok,
        "runs": [run],
        "timestamp": now_iso(),
    }


def bench_columnar(
    root: Path,
    name: str,
    corpus_name: str,
    threads_list: list[int],
    timeout: float | None = None,
) -> dict:
    corpus = load_corpus(root, corpus_name)
    raw = corpus["data"]
    lines = raw.splitlines(keepends=True)
    if len(lines) % 4 != 0:
        raise ValueError(f"FASTQ line count {len(lines)} not divisible by 4")
    n = len(lines) // 4
    hdrs = b"".join(lines[0::4])
    seqs = b"".join(lines[1::4])
    plus = lines[2::4]
    quals = b"".join(lines[3::4])
    plus_ok = all(p == b"+\n" for p in plus)
    del lines, plus
    cols = [("hdr", hdrs), ("seq", seqs), ("qual", quals)]
    raw_bytes = CORPORA[corpus_name]["raw_bytes"]
    runs = []
    for threads in threads_list:
        load_start = loadavg()
        comp_cols: dict[str, bytes] = {}
        enc_times: dict[str, float] = {}
        enc_cpus: dict[str, float] = {}
        enc_rss = 0
        enc_ok = True
        err = ""
        for cname, cdata in cols:
            argv = ["zstd", "-19", f"-T{threads}", "-c"]
            res = run_process(argv, input_bytes=cdata, timeout=timeout)
            if res["rc"] != 0 or res.get("timed_out"):
                enc_ok = False
                err = res["stderr"].decode(errors="replace")[-500:]
                break
            comp_cols[cname] = res["stdout"]
            enc_times[cname] = res["wall_s"]
            enc_cpus[cname] = res["cpu_s"]
            enc_rss = max(enc_rss, res["maxrss_bytes"])
        if not enc_ok:
            runs.append({
                "threads": threads, "bytes": None, "enc_rc": 1, "dec_rc": None,
                "roundtrip": None, "error": err, "loadavg_start": load_start,
                "loadavg_end": loadavg(), "timestamp": now_iso(),
            })
            continue
        comp_bytes = sum(len(v) for v in comp_cols.values())
        dec_cols: dict[str, bytes] = {}
        dec_times: dict[str, float] = {}
        dec_cpus: dict[str, float] = {}
        dec_rss = 0
        dec_ok = True
        for cname, _ in cols:
            argv = ["zstd", "-d", "-c"]
            res = run_process(argv, input_bytes=comp_cols[cname], timeout=timeout)
            if res["rc"] != 0 or res.get("timed_out"):
                dec_ok = False
                err = res["stderr"].decode(errors="replace")[-500:]
                break
            dec_cols[cname] = res["stdout"]
            dec_times[cname] = res["wall_s"]
            dec_cpus[cname] = res["cpu_s"]
            dec_rss = max(dec_rss, res["maxrss_bytes"])
        roundtrip = False
        if dec_ok:
            h_lines = dec_cols["hdr"].splitlines(keepends=True)
            s_lines = dec_cols["seq"].splitlines(keepends=True)
            q_lines = dec_cols["qual"].splitlines(keepends=True)
            if len(h_lines) == len(s_lines) == len(q_lines) == n:
                out = bytearray()
                for h, s, q in zip(h_lines, s_lines, q_lines):
                    out += h
                    out += s
                    out += b"+\n"
                    out += q
                roundtrip = bytes(out) == raw
                del out
            del dec_cols
        enc_wall = sum(enc_times.values())
        dec_wall = sum(dec_times.values()) if dec_ok else None
        enc_cpu = sum(enc_cpus.values())
        dec_cpu = sum(dec_cpus.values()) if dec_ok else None
        unit = compute_unit_metrics(corpus_name, comp_bytes)
        run = {
            "threads": threads,
            "bytes": comp_bytes,
            "ratio": unit["ratio"],
            "b_per_unit": unit["b_per_unit"],
            "bits_per_unit": unit["bits_per_unit"],
            "enc_wall_s": enc_wall,
            "enc_cpu_s": enc_cpu,
            "enc_mb_s": raw_bytes / enc_wall / 1e6 if enc_wall > 0 else None,
            "enc_cpu_mb_s": raw_bytes / enc_cpu / 1e6 if enc_cpu > 0 else None,
            "enc_rss_mib": enc_rss / MIB,
            "dec_wall_s": dec_wall,
            "dec_cpu_s": dec_cpu,
            "dec_mb_s": raw_bytes / dec_wall / 1e6 if dec_wall else None,
            "dec_cpu_mb_s": raw_bytes / dec_cpu / 1e6 if dec_cpu else None,
            "dec_rss_mib": dec_rss / MIB,
            "peak_rss_mib": max(enc_rss, dec_rss) / MIB,
            "roundtrip": roundtrip,
            "roundtrip_source": "harness",
            "sha256_raw": corpus["sha256"],
            "sha256_comp": None,
            "sha256_decoded": None,
            "enc_rc": 0,
            "dec_rc": 0 if dec_ok else 1,
            "columns": {
                c: {
                    "bytes": len(comp_cols[c]),
                    "enc_wall_s": enc_times[c],
                    "dec_wall_s": dec_times.get(c),
                }
                for c, _ in cols
            },
            "plus_lines_constant": plus_ok,
            "command": f"zstd -19 -T{threads} -c per column (hdr/seq/qual, newline-terminated); sum",
            "loadavg_start": load_start,
            "loadavg_end": loadavg(),
            "timestamp": now_iso(),
        }
        runs.append(run)
    return {
        "name": name,
        "corpus": corpus_name,
        "category": "baseline",
        "mode": "columnar",
        "source": "harness",
        "note": (
            "columnar baseline: headers, sequences, qualities concatenated with newlines, "
            "each zstd -19; '+' lines constant; bytes = sum of 3 columns"
        ),
        "corpus_verified": corpus["verified"],
        "runs": runs,
        "timestamp": now_iso(),
    }


def run_process_hash_stdout(
    argv: list[str],
    stdin_path: str | None = None,
    timeout: float | None = None,
    cwd: str | None = None,
) -> dict:
    """Run argv with optional file stdin; hash stdout streaming (no buffering); measure wall/CPU/RSS."""
    t0 = time.perf_counter()
    stdin_f = open(stdin_path, "rb") if stdin_path is not None else None
    proc = subprocess.Popen(
        argv,
        stdin=stdin_f if stdin_f is not None else subprocess.DEVNULL,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        cwd=cwd,
        bufsize=CHUNK,
    )
    h = hashlib.sha256()
    nbytes = 0
    err_chunks: list[bytes] = []

    def read_out():
        nonlocal nbytes
        try:
            while True:
                b = proc.stdout.read(CHUNK)
                if not b:
                    break
                h.update(b)
                nbytes += len(b)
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
                b = proc.stderr.read(CHUNK)
                if not b:
                    break
                err_chunks.append(b)
        except (ValueError, OSError):
            pass
        finally:
            try:
                proc.stderr.close()
            except Exception:
                pass

    threads = [
        threading.Thread(target=read_out, daemon=True),
        threading.Thread(target=read_err, daemon=True),
    ]
    for t in threads:
        t.start()
    wait_result: dict = {}

    def waiter():
        try:
            pid, status, ru = os.wait4(proc.pid, 0)
            wait_result["status"] = status
            wait_result["ru"] = ru
        except (ChildProcessError, OSError) as e:
            wait_result["error"] = e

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
    if "status" in wait_result:
        rc = os.waitstatus_to_exitcode(wait_result["status"])
        ru = wait_result["ru"]
        cpu = ru.ru_utime + ru.ru_stime
        maxrss = ru.ru_maxrss if sys.platform == "darwin" else ru.ru_maxrss * 1024
    else:
        rc = -9 if timed_out else -1
        cpu = 0.0
        maxrss = 0
    proc.returncode = rc
    if stdin_f is not None:
        try:
            stdin_f.close()
        except Exception:
            pass
    return {
        "argv": argv,
        "rc": rc,
        "sha256": h.hexdigest(),
        "nbytes": nbytes,
        "stderr": b"".join(err_chunks),
        "wall_s": wall,
        "cpu_s": cpu,
        "maxrss_bytes": maxrss,
        "timed_out": timed_out,
    }


def bench_vbz_pod5(root: Path, corpus_name: str) -> dict:
    """POD5 VBZ sum over all reads of a native .pod5 corpus (in-process pod5-python)."""
    meta = CORPORA[corpus_name]
    path = root / meta["path"]
    try:
        import numpy as np
        import pod5
    except Exception as e:  # pragma: no cover - depends on interpreter
        return {
            "name": "vbz",
            "corpus": corpus_name,
            "category": "baseline",
            "mode": "in-process",
            "source": "pod5-python",
            "note": "pod5/numpy unavailable in this interpreter; run via tools/bench.sh (venv python)",
            "error": str(e),
            "corpus_verified": False,
            "runs": [],
            "timestamp": now_iso(),
        }
    h = hashlib.sha256()
    n_reads = 0
    n_samples = 0
    reader = pod5.Reader(str(path))
    for rec in reader.reads():
        b = np.asarray(rec.signal, dtype="<i2").tobytes()
        h.update(b)
        n_reads += 1
        n_samples += len(b) // 2
    samples_sha = h.hexdigest()
    samples_ok = (
        n_reads == meta["reads"]
        and n_samples == meta["unit_count"]
        and samples_sha == meta["sha256_samples"]
    )
    reader = pod5.Reader(str(path))
    first = next(reader.reads())
    c0 = pod5.vbz_compress_signal(np.asarray(first.signal, dtype="<i2"))
    _ = pod5.vbz_decompress_signal(c0, first.num_samples)
    del c0, first
    load_start = loadavg()
    t0 = time.perf_counter()
    tc0 = time.process_time()
    comps = []
    reader = pod5.Reader(str(path))
    for rec in reader.reads():
        comps.append(pod5.vbz_compress_signal(np.asarray(rec.signal, dtype="<i2")))
    enc_wall = time.perf_counter() - t0
    enc_cpu = time.process_time() - tc0
    comp_bytes = sum(len(c) for c in comps)
    t0 = time.perf_counter()
    tc0 = time.process_time()
    ok = True
    reader = pod5.Reader(str(path))
    for rec, c in zip(reader.reads(), comps):
        dec = pod5.vbz_decompress_signal(c, rec.num_samples)
        if dec.tobytes() != np.asarray(rec.signal, dtype="<i2").tobytes():
            ok = False
            break
    dec_wall = time.perf_counter() - t0
    dec_cpu = time.process_time() - tc0
    load_end = loadavg()
    rss_bytes = resource.getrusage(resource.RUSAGE_SELF).ru_maxrss
    if sys.platform != "darwin":
        rss_bytes *= 1024
    raw_bytes = meta["raw_bytes"]
    unit = compute_unit_metrics(corpus_name, comp_bytes)
    run = {
        "threads": 1,
        "bytes": comp_bytes,
        "ratio": unit["ratio"],
        "b_per_unit": unit["b_per_unit"],
        "bits_per_unit": unit["bits_per_unit"],
        "enc_wall_s": enc_wall,
        "enc_cpu_s": enc_cpu,
        "enc_mb_s": raw_bytes / enc_wall / 1e6,
        "enc_cpu_mb_s": raw_bytes / enc_cpu / 1e6 if enc_cpu > 0 else None,
        "enc_rss_mib": rss_bytes / MIB,
        "dec_wall_s": dec_wall,
        "dec_cpu_s": dec_cpu,
        "dec_mb_s": raw_bytes / dec_wall / 1e6,
        "dec_cpu_mb_s": raw_bytes / dec_cpu / 1e6 if dec_cpu > 0 else None,
        "dec_rss_mib": rss_bytes / MIB,
        "peak_rss_mib": rss_bytes / MIB,
        "rss_scope": "python-process (includes numpy+pod5)",
        "roundtrip": bool(ok and samples_ok),
        "roundtrip_source": "harness",
        "sha256_raw": samples_sha,
        "sha256_decoded": samples_sha if ok else None,
        "enc_rc": 0,
        "dec_rc": 0,
        "command": "pod5.vbz_compress_signal / pod5.vbz_decompress_signal per POD5 read",
        "loadavg_start": load_start,
        "loadavg_end": load_end,
        "timestamp": now_iso(),
        "samples_verified": samples_ok,
    }
    return {
        "name": "vbz",
        "corpus": corpus_name,
        "category": "baseline",
        "mode": "in-process",
        "source": "pod5-python",
        "note": (
            f"POD5 VBZ sum over {n_reads} reads ({n_samples:,} samples); Python binding, single-threaded; "
            "RSS is the Python process peak (includes numpy+pod5 and mmap of the .pod5 file)"
        ),
        "corpus_verified": samples_ok,
        "runs": [run],
        "timestamp": now_iso(),
    }


def bench_pod5_raw(
    root: Path,
    name: str,
    corpus_name: str,
    enc_template,
    dec_template,
    threads_list: list[int],
    category: str = "specialized",
    note: str = "",
    timeout: float | None = 7200,
) -> dict:
    """Stream raw int16 samples from a native .pod5 into an encoder (stdin -> temp file),
    then decode the temp file (stdin -> stdout hashed streaming). No raw corpus on disk."""
    meta = CORPORA[corpus_name]
    input_path = root / meta["path"]
    raw_bytes = meta["raw_bytes"]
    expected_sha = meta["sha256_samples"]
    enc_str = enc_template if isinstance(enc_template, str) else " ".join(enc_template)
    dec_str = dec_template if isinstance(dec_template, str) else " ".join(dec_template)
    runs = []
    for threads in threads_list:
        tmp = tempfile.NamedTemporaryFile(prefix="ontzip-bench-", suffix=".ontz", delete=False)
        tmp_path = tmp.name
        tmp.close()
        extra = {"comp": tmp_path, "out": "/dev/null"}
        enc_argv = format_argv(enc_template, threads, input_path, corpus_name, extra=extra)
        dec_argv = format_argv(dec_template, threads, input_path, corpus_name, extra=extra)
        binfo_enc = binary_info(enc_argv[0], root)
        binfo_dec = binary_info(dec_argv[0], root)
        try:
            load_start = loadavg()
            t0 = time.perf_counter()
            out_f = open(tmp_path, "wb")
            proc = subprocess.Popen(
                enc_argv, stdin=subprocess.PIPE, stdout=out_f, stderr=subprocess.PIPE, bufsize=CHUNK
            )
            h_raw = hashlib.sha256()
            raw_written = 0

            def feed():
                nonlocal raw_written
                try:
                    import numpy as np
                    import pod5
                    reader = pod5.Reader(str(input_path))
                    for rec in reader.reads():
                        b = np.asarray(rec.signal, dtype="<i2").tobytes()
                        h_raw.update(b)
                        raw_written += len(b)
                        proc.stdin.write(b)
                    proc.stdin.flush()
                except (BrokenPipeError, OSError, ValueError):
                    pass
                finally:
                    try:
                        proc.stdin.close()
                    except Exception:
                        pass

            err_chunks: list[bytes] = []

            def read_err():
                try:
                    while True:
                        b = proc.stderr.read(CHUNK)
                        if not b:
                            break
                        err_chunks.append(b)
                except (ValueError, OSError):
                    pass
                finally:
                    try:
                        proc.stderr.close()
                    except Exception:
                        pass

            tw = threading.Thread(target=feed, daemon=True)
            tw.start()
            te = threading.Thread(target=read_err, daemon=True)
            te.start()
            wait_result: dict = {}

            def waiter():
                try:
                    pid, status, ru = os.wait4(proc.pid, 0)
                    wait_result["status"] = status
                    wait_result["ru"] = ru
                except (ChildProcessError, OSError) as e:
                    wait_result["error"] = e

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
            tw.join(10.0)
            te.join(10.0)
            enc_wall = time.perf_counter() - t0
            out_f.close()
            if "status" in wait_result:
                enc_rc = os.waitstatus_to_exitcode(wait_result["status"])
                ru = wait_result["ru"]
                enc_cpu = ru.ru_utime + ru.ru_stime
                enc_rss = ru.ru_maxrss if sys.platform == "darwin" else ru.ru_maxrss * 1024
            else:
                enc_rc = -9 if timed_out else -1
                enc_cpu = 0.0
                enc_rss = 0
            enc_ok = enc_rc == 0 and not timed_out
            raw_sha = h_raw.hexdigest()
            raw_ok = raw_written == raw_bytes and raw_sha == expected_sha
            comp_bytes = os.path.getsize(tmp_path) if enc_ok else None
            if enc_ok:
                dec = run_process_hash_stdout(dec_argv, stdin_path=tmp_path, timeout=timeout)
                dec_ok = dec["rc"] == 0 and not dec.get("timed_out")
                roundtrip = bool(
                    dec_ok and raw_ok and dec["sha256"] == raw_sha and dec["nbytes"] == raw_bytes
                )
            else:
                dec = {
                    "rc": None, "wall_s": None, "cpu_s": None, "maxrss_bytes": 0,
                    "stderr": b"", "timed_out": False, "sha256": None, "nbytes": 0,
                }
                dec_ok = False
                roundtrip = None
            enc_wall_s = enc_wall
            dec_wall = dec.get("wall_s")
            enc_rss_mib = enc_rss / MIB if enc_rss else None
            dec_rss_mib = dec["maxrss_bytes"] / MIB if dec.get("maxrss_bytes") else None
            unit = compute_unit_metrics(corpus_name, comp_bytes)
            run = {
                "threads": threads,
                "bytes": comp_bytes,
                "ratio": unit["ratio"],
                "b_per_unit": unit["b_per_unit"],
                "bits_per_unit": unit["bits_per_unit"],
                "enc_wall_s": enc_wall_s,
                "enc_cpu_s": enc_cpu,
                "enc_mb_s": raw_bytes / enc_wall_s / 1e6 if enc_wall_s > 0 else None,
                "enc_cpu_mb_s": raw_bytes / enc_cpu / 1e6 if enc_cpu > 0 else None,
                "enc_rss_mib": enc_rss_mib,
                "dec_wall_s": dec_wall,
                "dec_cpu_s": dec.get("cpu_s"),
                "dec_mb_s": raw_bytes / dec_wall / 1e6 if dec_wall and dec_wall > 0 else None,
                "dec_cpu_mb_s": raw_bytes / dec["cpu_s"] / 1e6 if dec.get("cpu_s") and dec["cpu_s"] > 0 else None,
                "dec_rss_mib": dec_rss_mib,
                "peak_rss_mib": max([x for x in (enc_rss_mib, dec_rss_mib) if x is not None], default=None),
                "roundtrip": roundtrip,
                "roundtrip_source": "harness-stream-verify" if enc_ok else None,
                "sha256_raw": raw_sha,
                "sha256_comp": None,
                "sha256_decoded": dec.get("sha256") if dec_ok else None,
                "enc_rc": enc_rc,
                "dec_rc": dec.get("rc"),
                "enc_timed_out": timed_out,
                "dec_timed_out": dec.get("timed_out", False),
                "enc_stderr_tail": b"".join(err_chunks).decode(errors="replace")[-500:],
                "dec_stderr_tail": dec.get("stderr", b"").decode(errors="replace")[-500:],
                "command_enc": " ".join(shlex.quote(a) for a in enc_argv),
                "command_dec": " ".join(shlex.quote(a) for a in dec_argv),
                "binary_path": binfo_enc.get("binary_path"),
                "binary_sha256": binfo_enc.get("binary_sha256"),
                "binary_mtime": binfo_enc.get("binary_mtime"),
                "dec_binary_path": binfo_dec.get("binary_path"),
                "dec_binary_sha256": binfo_dec.get("binary_sha256"),
                "stream_mode": "pod5-raw-stream",
                "wall_s": (enc_wall_s + dec_wall) if dec_wall is not None else enc_wall_s,
                "loadavg_start": load_start,
                "loadavg_end": loadavg(),
                "timestamp": now_iso(),
            }
        finally:
            try:
                os.unlink(tmp_path)
            except OSError:
                pass
        runs.append(run)
    return {
        "name": name,
        "corpus": corpus_name,
        "category": category,
        "mode": "stream",
        "source": "harness",
        "enc_template": enc_str,
        "dec_template": dec_str,
        "note": note or (
            "streaming raw int16 from native .pod5: enc stdin=pod5 samples (in-memory feed), "
            "enc stdout=compressed temp file in /tmp (removed); dec stdin=compressed file, "
            "dec stdout hashed streaming; no raw corpus written to disk"
        ),
        "corpus_verified": True,
        "runs": runs,
        "timestamp": now_iso(),
    }


def bench_bam(
    root: Path,
    name: str,
    corpus_name: str,
    kind: str,
    threads_list: list[int],
    category: str = "specialized",
    note: str = "",
    timeout: float | None = 3600,
) -> dict:
    """Aligned BAM/CRAM baselines via samtools: orig (as-distributed BGZF BAM),
    bgzf (samtools view -b, level 6), bgzf9 (level 9), cram31 (CRAM v3.1), cram31-l9."""
    meta = CORPORA[corpus_name]
    input_path = root / meta["path"]
    ref_path = root / meta["ref"]
    expected_sam_sha = meta["sha256_sam"]
    expected_sam_bytes = meta["sam_bytes"]
    raw_bytes = meta["raw_bytes"]
    runs = []
    for threads in threads_list:
        load_start = loadavg()
        if kind == "orig":
            ver = run_process_hash_stdout(["samtools", "view", str(input_path)], timeout=timeout)
            ok = (
                ver["rc"] == 0
                and ver["sha256"] == expected_sam_sha
                and ver["nbytes"] == expected_sam_bytes
            )
            unit = compute_unit_metrics(corpus_name, meta["file_bytes"])
            run = {
                "threads": threads,
                "bytes": meta["file_bytes"],
                "ratio": unit["ratio"],
                "b_per_unit": unit["b_per_unit"],
                "bits_per_unit": unit["bits_per_unit"],
                "enc_wall_s": None,
                "enc_cpu_s": None,
                "enc_mb_s": None,
                "enc_cpu_mb_s": None,
                "enc_rss_mib": None,
                "dec_wall_s": None,
                "dec_cpu_s": None,
                "dec_mb_s": None,
                "dec_cpu_mb_s": None,
                "dec_rss_mib": None,
                "peak_rss_mib": None,
                "roundtrip": bool(ok),
                "roundtrip_source": "harness",
                "sha256_raw": expected_sam_sha,
                "sha256_comp": None,
                "sha256_decoded": ver["sha256"] if ok else None,
                "enc_rc": 0,
                "dec_rc": 0 if ok else 1,
                "command_enc": "original BAM (BGZF, as distributed)",
                "command_dec": "samtools view <bam> | sha256",
                "loadavg_start": load_start,
                "loadavg_end": loadavg(),
                "timestamp": now_iso(),
            }
            runs.append(run)
            continue
        suffix = ".bam" if kind.startswith("bgzf") else ".cram"
        tmp = tempfile.NamedTemporaryFile(prefix="ontzip-bench-", suffix=suffix, delete=False)
        tmp_path = tmp.name
        tmp.close()
        extra_threads = max(0, threads - 1)
        if kind == "bgzf":
            enc_argv = ["samtools", "view", "-b", "-@", str(extra_threads), "-o", tmp_path, str(input_path)]
            dec_argv = ["samtools", "view", tmp_path]
        elif kind == "bgzf9":
            enc_argv = [
                "samtools", "view", "-b", "-O", "bam,level=9", "-@", str(extra_threads),
                "-o", tmp_path, str(input_path),
            ]
            dec_argv = ["samtools", "view", tmp_path]
        elif kind == "cram31":
            enc_argv = [
                "samtools", "view", "-C", "-T", str(ref_path), "-O", "cram,version=3.1",
                "-@", str(extra_threads), "-o", tmp_path, str(input_path),
            ]
            dec_argv = ["samtools", "view", "-T", str(ref_path), tmp_path]
        elif kind == "cram31-l9":
            enc_argv = [
                "samtools", "view", "-C", "-T", str(ref_path), "-O", "cram,version=3.1,level=9",
                "-@", str(extra_threads), "-o", tmp_path, str(input_path),
            ]
            dec_argv = ["samtools", "view", "-T", str(ref_path), tmp_path]
        else:
            raise ValueError(f"unknown bam baseline kind {kind}")
        binfo_enc = binary_info(enc_argv[0], root)
        try:
            enc = run_process_io(enc_argv, stdout_devnull=True, timeout=timeout)
            enc_ok = enc["rc"] == 0 and not enc.get("timed_out")
            comp_bytes = os.path.getsize(tmp_path) if enc_ok else None
            if enc_ok:
                dec = run_process_hash_stdout(dec_argv, timeout=timeout)
                dec_ok = dec["rc"] == 0 and not dec.get("timed_out")
                roundtrip = bool(
                    dec_ok
                    and dec["sha256"] == expected_sam_sha
                    and dec["nbytes"] == expected_sam_bytes
                )
            else:
                dec = {
                    "rc": None, "wall_s": None, "cpu_s": None, "maxrss_bytes": 0,
                    "stderr": b"", "timed_out": False, "sha256": None, "nbytes": 0,
                }
                dec_ok = False
                roundtrip = None
            unit = compute_unit_metrics(corpus_name, comp_bytes)
            enc_wall = enc["wall_s"]
            dec_wall = dec.get("wall_s")
            enc_rss = enc["maxrss_bytes"] / MIB if enc["maxrss_bytes"] else None
            dec_rss = dec["maxrss_bytes"] / MIB if dec.get("maxrss_bytes") else None
            run = {
                "threads": threads,
                "bytes": comp_bytes,
                "ratio": unit["ratio"],
                "b_per_unit": unit["b_per_unit"],
                "bits_per_unit": unit["bits_per_unit"],
                "enc_wall_s": enc_wall,
                "enc_cpu_s": enc["cpu_s"],
                "enc_mb_s": raw_bytes / enc_wall / 1e6 if enc_wall > 0 else None,
                "enc_cpu_mb_s": raw_bytes / enc["cpu_s"] / 1e6 if enc["cpu_s"] > 0 else None,
                "enc_rss_mib": enc_rss,
                "dec_wall_s": dec_wall,
                "dec_cpu_s": dec.get("cpu_s"),
                "dec_mb_s": raw_bytes / dec_wall / 1e6 if dec_wall and dec_wall > 0 else None,
                "dec_cpu_mb_s": raw_bytes / dec["cpu_s"] / 1e6 if dec.get("cpu_s") and dec["cpu_s"] > 0 else None,
                "dec_rss_mib": dec_rss,
                "peak_rss_mib": max([x for x in (enc_rss, dec_rss) if x is not None], default=None),
                "roundtrip": roundtrip,
                "roundtrip_source": "harness" if roundtrip is not None else None,
                "sha256_raw": expected_sam_sha,
                "sha256_comp": None,
                "sha256_decoded": dec.get("sha256") if dec_ok else None,
                "enc_rc": enc["rc"],
                "dec_rc": dec.get("rc"),
                "enc_timed_out": enc.get("timed_out", False),
                "dec_timed_out": dec.get("timed_out", False),
                "enc_stderr_tail": enc["stderr"].decode(errors="replace")[-500:],
                "dec_stderr_tail": dec.get("stderr", b"").decode(errors="replace")[-500:],
                "command_enc": " ".join(shlex.quote(a) for a in enc_argv),
                "command_dec": " ".join(shlex.quote(a) for a in dec_argv),
                "binary_path": binfo_enc.get("binary_path"),
                "binary_sha256": binfo_enc.get("binary_sha256"),
                "binary_mtime": binfo_enc.get("binary_mtime"),
                "loadavg_start": load_start,
                "loadavg_end": loadavg(),
                "timestamp": now_iso(),
            }
        finally:
            try:
                os.unlink(tmp_path)
            except OSError:
                pass
        runs.append(run)
    return {
        "name": name,
        "corpus": corpus_name,
        "category": category,
        "mode": "bam",
        "source": "harness",
        "enc_template": kind,
        "dec_template": kind,
        "note": note,
        "corpus_verified": True,
        "runs": runs,
        "timestamp": now_iso(),
    }


def verify_baseline_bytes(entries: list[dict], require_all: bool = False) -> list[str]:
    """Return mismatch descriptions for measured baseline bytes vs REFERENCE."""
    mismatches = []
    by_key = {}
    for e in entries:
        if e.get("category") not in ("baseline", "specialized"):
            continue
        key = (e.get("corpus"), e.get("name"))
        if key not in by_key or e.get("category") == "baseline":
            by_key[key] = e
    for corpus, refs in REFERENCE.items():
        for name, ref in refs.items():
            e = by_key.get((corpus, name))
            st, _ = _st_mt(e) if e else (None, None)
            if not st or st.get("bytes") is None:
                if require_all:
                    mismatches.append(f"{corpus}/{name}: NOT RUN (reference {ref['bytes']:,})")
                continue
            if st["bytes"] != ref["bytes"]:
                mismatches.append(
                    f"{corpus}/{name}: measured {st['bytes']:,} != reference {ref['bytes']:,}"
                )
            if name == "columnar-zstd-19" and st.get("columns"):
                for c, rb in ref.get("columns", {}).items():
                    mb = st["columns"].get(c, {}).get("bytes")
                    if mb is not None and mb != rb:
                        mismatches.append(
                            f"{corpus}/{name}/{c}: measured {mb:,} != reference {rb:,}"
                        )
    return mismatches


def run_wave2_baselines(
    root: Path,
    results: dict,
    only: str = "wave2",
    skip_slow: bool = False,
    threads_list: list[int] | None = None,
    timeout: float | None = 7200,
    do_mt: bool = True,
) -> list[dict]:
    """Wave 2 baselines: zymo/16S FASTQ (zstd -22, gzip -9, BGZF, SPRING, CoLoRd),
    aligned BAM/CRAM v3.1 (samtools), and POD5 signal (VBZ, FLAC -8, zstd -22 raw int16)."""
    entries: list[dict] = []

    def add(entry: dict) -> None:
        upsert_entry(results, entry)
        entries.append(entry)

    tools_bin = os.path.expanduser("~/.local/ontzip-tools/bin")
    spring_work = os.path.expanduser("~/.local/ontzip-tools/spring-work")
    if only in ("wave2", "fastq_zymo", "fastq_16s"):
        for corpus, gz in (("fastq_zymo", True), ("fastq_16s", False)):
            if only not in ("wave2", corpus):
                continue
            if not skip_slow:
                add(bench_pipe(
                    root, "zstd-22", corpus,
                    "zstd --ultra -22 -T{threads} -c", "zstd -d -c", [1],
                    category="baseline",
                    note="zstd CLI --ultra -22 single-thread (canonical bytes)",
                    timeout=timeout, enc_mt=True, dec_mt=False,
                ))
            add(bench_pipe(
                root, "gzip-9", corpus, "gzip -9 -c", "gzip -d -c", [1],
                category="baseline", note="Apple gzip 487.40.2; single-threaded",
                timeout=timeout, enc_mt=False, dec_mt=False,
            ))
            add(bench_pipe(
                root, "bgzf-9", corpus, "bgzip -l 9 -c", "bgzip -d -c", [1],
                category="specialized", note="BGZF/htslib 1.25 bgzip -l 9",
                timeout=timeout, enc_mt=False, dec_mt=False,
            ))
            gzflag = "-g " if gz else ""
            add(bench_stream(
                root, "spring-long-lossless", corpus,
                f"{tools_bin}/spring-arm64 -c -i {{input}} -o {{comp}} {gzflag}-l -t {{threads}} -w {spring_work}",
                f"{tools_bin}/spring-dec {{comp}} {{out}}",
                [1], category="specialized",
                note="SPRING arm64 source build (commit 12a71c1); lossless -l long-read mode"
                + ("; -g gzipped input" if gz else ""),
                timeout=timeout,
            ))
            add(bench_stream(
                root, "colord-ont-lossless", corpus,
                f"{tools_bin}/colord-arm64 compress-ont -q org -p memory -t {{threads}} {{input}} {{comp}}",
                f"{tools_bin}/colord-dec {{comp}} {{out}}",
                [4], category="specialized",
                note="CoLoRd 1.2.1 arm64 source build (commit 25b2860); lossless -q org -p memory",
                timeout=timeout,
            ))
            clear_corpus_cache()
    if only in ("wave2", "bam"):
        for corpus in ("bam_tumor", "bam_normal", "bam_demo"):
            for kind, name, note in (
                ("orig", "bam-orig", "original BAM (BGZF, as distributed)"),
                ("bgzf", "bam-bgzf", "samtools view -b (BGZF, default level 6)"),
                ("bgzf9", "bam-bgzf9", "samtools view -b -O bam,level=9 (BGZF level 9)"),
                ("cram31", "bam-cram31", "samtools view -C -O cram,version=3.1 with reference"),
                ("cram31-l9", "bam-cram31-l9", "samtools view -C -O cram,version=3.1,level=9 with reference"),
            ):
                add(bench_bam(root, name, corpus, kind, [1], category="specialized", note=note, timeout=timeout))
    if only in ("wave2", "pod5", "pod5_plasmid", "pod5_chrom"):
        for corpus in ("pod5_plasmid", "pod5_chrom"):
            if only not in ("wave2", "pod5", corpus):
                continue
            add(bench_vbz_pod5(root, corpus))
            add(bench_pod5_raw(
                root, "flac-8", corpus,
                "flac -8 --force-raw-format --endian=little --sign=signed --channels=1 --bps=16 --sample-rate=5000 -c -",
                "flac -d --force-raw-format --endian=little --sign=signed -c -",
                [1], category="specialized",
                note="FLAC 1.5.0 -8 on raw int16 samples streamed from .pod5 (sample-rate 5000 metadata only)",
                timeout=timeout,
            ))
            if not skip_slow:
                add(bench_pod5_raw(
                    root, "zstd-22", corpus,
                    "zstd --ultra -22 -T1 -c -", "zstd -d -c -",
                    [1], category="specialized",
                    note="zstd 1.6.0 --ultra -22 -T1 on raw int16 samples streamed from .pod5",
                    timeout=timeout,
                ))
            clear_corpus_cache()
    return entries


def run_baselines(
    root: Path,
    results: dict,
    only: str = "all",
    skip_slow: bool = False,
    only_slow: bool = False,
    threads_list: list[int] | None = None,
    timeout: float | None = 3600,
    do_mt: bool = True,
) -> list[dict]:
    threads_list = threads_list or [1, 12]
    mt = max(threads_list)
    entries = []
    if only in ("wave2", "fastq_zymo", "fastq_16s", "bam", "pod5", "pod5_plasmid", "pod5_chrom"):
        entries.extend(run_wave2_baselines(
            root, results, only=only, skip_slow=skip_slow,
            threads_list=threads_list, timeout=timeout, do_mt=do_mt,
        ))
        return entries
    if only in ("all", "signal") and not only_slow:
        entry = bench_vbz(root)
        upsert_entry(results, entry)
        entries.append(entry)
        clear_corpus_cache()
    if only in ("all", "fastq"):
        levels = [] if only_slow else [1, 3]
        if not skip_slow:
            levels += [19, 22]
        for lvl in levels:
            enc = f"zstd --ultra -{lvl} -T{{threads}} -c" if lvl > 19 else f"zstd -{lvl} -T{{threads}} -c"
            dec = "zstd -d -c"
            tlist = [1, mt] if do_mt else [1]
            entry = bench_pipe(
                root, f"zstd-{lvl}", "fastq", enc, dec, tlist,
                category="baseline", note=f"zstd CLI level {lvl}",
                timeout=timeout, enc_mt=True, dec_mt=False,
            )
            upsert_entry(results, entry)
            entries.append(entry)
        if not only_slow:
            entry = bench_pipe(
                root, "gzip-9", "fastq", "gzip -9 -c", "gzip -d -c", [1],
                category="baseline", note="Apple gzip 487.40.2; single-threaded",
                timeout=timeout, enc_mt=False, dec_mt=False,
            )
            upsert_entry(results, entry)
            entries.append(entry)
        if not skip_slow:
            entry = bench_columnar(
                root, "columnar-zstd-19", "fastq",
                [1, mt] if do_mt else [1], timeout=timeout,
            )
            upsert_entry(results, entry)
            entries.append(entry)
        clear_corpus_cache()
    return entries


# ---------------------------------------------------------------------------
# Experiment scanner
# ---------------------------------------------------------------------------


def infer_corpus(name: str, text: str = "") -> str | None:
    s = (name + " " + text).lower()
    if any(t in s for t in ["fastq", "fq-", "fq_", "columnar", "compete", "fq "]) or s.startswith("fq"):
        return "fastq"
    if any(t in s for t in ["signal", "sig-", "sig_", "kalman", "dwell", "vbz", "pod5", "lpc", "golomb", "bitplane"]) or s.startswith("sig"):
        return "signal"
    return None


def discover_experiments(root: Path, scan_dir: str) -> list[dict]:
    base = Path(scan_dir)
    if not base.is_absolute():
        base = root / base
    found: list[dict] = []
    if not base.is_dir():
        return found
    for exp in sorted(base.iterdir()):
        if not exp.is_dir() or exp.name.startswith("."):
            continue
        manifest = exp / "bench.json"
        if manifest.is_file():
            try:
                data = json.loads(manifest.read_text())
                items = data.get("codecs") if isinstance(data, dict) and "codecs" in data else [data]
                for item in items:
                    if not isinstance(item, dict):
                        continue
                    mode = item.get("mode") or ("native" if "cmd" in item else "pipe")
                    entry = {
                        "experiment": exp.name,
                        "name": item.get("name", f"{exp.name}:{mode}"),
                        "corpus": item.get("corpus"),
                        "mode": mode,
                        "cmd": item.get("cmd"),
                        "enc": item.get("enc"),
                        "dec": item.get("dec"),
                        "category": item.get("category", "experiment"),
                        "note": item.get("note", ""),
                        "stdin": bool(item.get("stdin", False)),
                        "manifest": True,
                        "path": str(manifest),
                    }
                    if entry["corpus"] is None:
                        entry["corpus"] = infer_corpus(exp.name + " " + entry["name"])
                    found.append(entry)
                continue
            except Exception as e:
                found.append({
                    "experiment": exp.name, "name": f"{exp.name}:manifest-error",
                    "error": str(e), "manifest": True, "path": str(manifest),
                })
                continue
        candidates: list[tuple[str, Path]] = []
        seen: set[str] = set()

        def add_candidate(kind: str, p: Path):
            rp = str(p.resolve())
            if rp in seen:
                return
            seen.add(rp)
            candidates.append((kind, p))

        for pattern in ["bench.sh", "bench.py", "tools/bench.sh", "tools/bench.py", "bench/*.sh", "bench/*.py"]:
            for p in exp.glob(pattern):
                if p.is_file():
                    add_candidate("script", p)
        for sub in ["build", "bin", "target/release", "target", "."]:
            d = exp / sub
            if not d.is_dir():
                continue
            for p in sorted(d.iterdir()):
                if not p.is_file():
                    continue
                if p.suffix in (".o", ".ll", ".d", ".txt", ".json", ".md", ".log", ".blood", ".py", ".sh", ".c", ".h"):
                    continue
                if os.access(p, os.X_OK):
                    add_candidate("binary", p)
        for kind, p in candidates:
            if kind == "binary":
                def looks_like_bench_help(t: str) -> bool:
                    return "bench" in t.lower() and re.search(r"(?i)\busage\b", t) is not None

                probe = run_process([str(p), "bench", "--help"], timeout=5, cwd=str(exp))
                text = (probe["stdout"] + probe["stderr"]).decode(errors="replace")
                if not looks_like_bench_help(text):
                    probe2 = run_process([str(p), "--help"], timeout=5, cwd=str(exp))
                    text2 = (probe2["stdout"] + probe2["stderr"]).decode(errors="replace")
                    if not looks_like_bench_help(text2):
                        continue
                    text = text2
                corpus = infer_corpus(exp.name + " " + p.name, text)
                cmds = []
                if "--codec" in text:
                    codec = corpus if corpus in ("signal", "fastq") else "auto"
                    cmds.append(f"{p} bench --codec {codec} --threads {{threads}} {{input}}")
                cmds += [
                    f"{p} bench --threads {{threads}} {{input}}",
                    f"{p} bench {{input}} --threads {{threads}}",
                    f"{p} bench {{input}}",
                    f"{p} bench --threads {{threads}}",
                    f"{p} bench",
                ]
                found.append({
                    "experiment": exp.name, "name": f"{exp.name}:{p.name}",
                    "corpus": corpus, "mode": "native", "candidates": cmds,
                    "path": str(p), "help": text[:800],
                })
            else:
                if p.suffix == ".py":
                    runner = [sys.executable, str(p)]
                else:
                    runner = ["bash", str(p)]
                probe = run_process(runner + ["--help"], timeout=5, cwd=str(exp))
                text = (probe["stdout"] + probe["stderr"]).decode(errors="replace")
                corpus = infer_corpus(exp.name + " " + p.name, text)
                q = " ".join(shlex.quote(x) for x in runner)
                cmds = []
                if "--corpus" in text or "--input" in text:
                    cmds.append(f"{q} --corpus {{corpus}} --threads {{threads}} --input {{input}}")
                    cmds.append(f"{q} --corpus {{corpus}} --input {{input}}")
                cmds += [
                    f"{q} --threads {{threads}} {{input}}",
                    f"{q} {{input}}",
                    f"{q}",
                ]
                found.append({
                    "experiment": exp.name, "name": f"{exp.name}:{p.name}",
                    "corpus": corpus, "mode": "native", "candidates": cmds,
                    "path": str(p), "help": text[:800],
                })
    return found


def run_scan(
    root: Path,
    results: dict,
    scan_dir: str,
    threads_list: list[int],
    timeout: float | None,
    do_run: bool,
) -> list[dict]:
    found = discover_experiments(root, scan_dir)
    if not do_run:
        return found
    out = []
    for item in found:
        if "error" in item:
            entry = {
                "name": item.get("name", "manifest-error"), "corpus": item.get("corpus") or "unknown",
                "category": "experiment", "mode": "manifest", "source": "scanner",
                "note": f"manifest error: {item['error']}", "runs": [], "error": item["error"],
                "timestamp": now_iso(),
            }
            upsert_entry(results, entry)
            out.append(entry)
            continue
        if item.get("manifest"):
            corpus = item.get("corpus")
            if corpus not in CORPORA:
                entry = {
                    "name": item["name"], "corpus": corpus or "unknown", "category": item.get("category", "experiment"),
                    "mode": item.get("mode", "native"), "source": "scanner",
                    "note": f"unknown corpus {corpus!r} in manifest {item['path']}", "runs": [],
                    "error": "unknown corpus", "timestamp": now_iso(),
                }
                upsert_entry(results, entry)
                out.append(entry)
                continue
            if item["mode"] == "pipe":
                if not item.get("enc") or not item.get("dec"):
                    entry = {
                        "name": item["name"], "corpus": corpus, "category": item.get("category", "experiment"),
                        "mode": "pipe", "source": "scanner",
                        "note": f"manifest {item['path']} missing enc/dec", "runs": [],
                        "error": "missing enc/dec", "timestamp": now_iso(),
                    }
                    upsert_entry(results, entry)
                    out.append(entry)
                    continue
                enc_t = item["enc"]
                dec_t = item["dec"]
                tlist = threads_list if ("{threads}" in enc_t or "{threads}" in dec_t) else [1]
                entry = bench_pipe(
                    root, item["name"], corpus, enc_t, dec_t, tlist,
                    category=item.get("category", "experiment"), note=item.get("note", ""),
                    timeout=timeout, source="scanner",
                )
            else:
                cmd = item.get("cmd")
                if not cmd:
                    entry = {
                        "name": item["name"], "corpus": corpus, "category": item.get("category", "experiment"),
                        "mode": "native", "source": "scanner",
                        "note": f"manifest {item['path']} missing cmd", "runs": [],
                        "error": "missing cmd", "timestamp": now_iso(),
                    }
                    upsert_entry(results, entry)
                    out.append(entry)
                    continue
                tlist = threads_list if "{threads}" in cmd else [1]
                entry = bench_native(
                    root, item["name"], corpus, cmd, tlist,
                    category=item.get("category", "experiment"), note=item.get("note", ""),
                    timeout=timeout, source="scanner",
                    feed_stdin=bool(item.get("stdin", False)),
                )
            upsert_entry(results, entry)
            out.append(entry)
            continue
        # Auto-discovered binary/script: try candidate commands until one works.
        corpora = [item["corpus"]] if item.get("corpus") in CORPORA else ["signal", "fastq"]
        success = None
        attempts = []
        for corpus in corpora:
            for cand in item.get("candidates", []):
                cmd = cand.replace("{corpus}", corpus)
                tlist = threads_list if "{threads}" in cmd else [1]
                entry = bench_native(
                    root, item["name"], corpus, cmd, tlist,
                    category="experiment",
                    note=f"auto-discovered from {item['path']}",
                    timeout=timeout, source="scanner",
                )
                attempts.append({"corpus": corpus, "cmd": cmd, "runs": entry["runs"]})
                if any(r.get("rc") == 0 and r.get("bytes") for r in entry["runs"]):
                    success = entry
                    break
                if any(r.get("timed_out") for r in entry["runs"]):
                    break
            if success:
                break
        if success is None:
            success = {
                "name": item["name"], "corpus": corpora[0], "category": "experiment",
                "mode": "native", "source": "scanner",
                "note": f"auto-discovered from {item['path']}; no candidate produced metrics",
                "runs": [], "attempts": attempts, "error": "no candidate produced metrics",
                "timestamp": now_iso(),
            }
        upsert_entry(results, success)
        out.append(success)
    return out


# ---------------------------------------------------------------------------
# Results store and leaderboard rendering
# ---------------------------------------------------------------------------


def default_paths(root: Path, args) -> tuple[Path, Path, Path]:
    results = Path(getattr(args, "results", None) or (root / "experiments" / "bench" / "results.json"))
    leaderboard = Path(getattr(args, "leaderboard", None) or (root / "tools" / "leaderboard.md"))
    handoff = Path(
        getattr(args, "handoff_dir", None)
        or os.path.expanduser("~/.capy/artifacts/captain-ontzip/handoffs/bench")
    )
    return results, leaderboard, handoff


def load_results(path: Path) -> dict:
    if path.is_file():
        try:
            data = json.loads(path.read_text())
            if isinstance(data, dict) and "entries" in data:
                return data
        except Exception:
            pass
    return {"schema": SCHEMA, "entries": [], "reference": REFERENCE, "corpora": CORPORA}


def save_results(path: Path, results: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    results["schema"] = SCHEMA
    results["generated_at"] = now_iso()
    results["host"] = host_info()
    results["reference"] = REFERENCE
    results["corpora"] = CORPORA
    tmp = path.with_suffix(path.suffix + ".tmp")
    tmp.write_text(json.dumps(results, indent=2, sort_keys=False) + "\n")
    tmp.replace(path)


def upsert_entry(results: dict, entry: dict) -> None:
    key = (entry.get("name"), entry.get("corpus"), entry.get("category", "experiment"))
    entries = results.setdefault("entries", [])
    for i, e in enumerate(entries):
        if (e.get("name"), e.get("corpus"), e.get("category", "experiment")) == key:
            entries[i] = entry
            return
    entries.append(entry)


def _fmt_int(n) -> str:
    return f"{n:,}" if isinstance(n, int) else "—"


def _fmt_f(x, nd=2) -> str:
    return "—" if x is None else f"{x:,.{nd}f}"


def _fmt_ratio(x) -> str:
    return "—" if x is None else f"{x:.2f}x"


def _fmt_bits(x) -> str:
    return "—" if x is None else f"{x:.3f}"


def _fmt_mbs(x) -> str:
    return "—" if x is None else f"{x:,.1f}"


def _fmt_rss(x) -> str:
    if x is None:
        return "—"
    if x >= 1024:
        return f"{x / 1024:.2f} GiB"
    return f"{x:.1f} MiB"


def _fmt_wall(enc_s, dec_s) -> str:
    if enc_s is None and dec_s is None:
        return "—"
    a = "—" if enc_s is None else f"{enc_s:.2f}"
    b = "—" if dec_s is None else f"{dec_s:.2f}"
    return f"{a} / {b}"


def _fmt_roundtrip(run) -> str:
    if run is None:
        return "—"
    rt = run.get("roundtrip")
    enc_rc = run.get("enc_rc", run.get("rc"))
    dec_rc = run.get("dec_rc")
    if enc_rc not in (0, None) or dec_rc not in (0, None):
        return f"ERROR (rc {enc_rc}/{dec_rc})"
    if rt is True:
        return "PASS (sha256)" if run.get("roundtrip_source") in ("harness", "harness-stream-verify", "captain-cli-sha256", "reconstructed-sha256", "sam-sha256", "byte-identical-sha256", "sha256") else "PASS (reported)"
    if rt is False:
        return "FAIL"
    return "not reported"


def _st_mt(entry: dict):
    runs = entry.get("runs", [])
    st = next((r for r in runs if r.get("threads") == 1), None)
    if st is None and runs:
        st = runs[0]
    mt = None
    for r in runs:
        if r.get("threads", 1) > 1:
            if mt is None or r["threads"] > mt["threads"]:
                mt = r
    return st, mt


def _entry_sort_key(entry: dict):
    st, _ = _st_mt(entry)
    b = st.get("bytes") if st else None
    return (0 if b is not None else 1, b if b is not None else 0, entry.get("name", ""))


def _table_for_corpus(entries: list[dict], corpus: str, show_threads: bool = False) -> list[str]:
    st_label = "ST" if show_threads else "1T"
    kind = CORPORA.get(corpus, {}).get("kind")
    is_signal = corpus == "signal" or kind in ("signal", "signal_raw", "pod5")
    if is_signal:
        lines = [
            f"| Codec |{' Threads |' if show_threads else ''} Bytes | B/sample | bits/sample | Ratio | Enc MB/s {st_label} | Dec MB/s {st_label} | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |",
            f"|{'---|' if show_threads else ''}---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|",
        ]
    else:
        lines = [
            f"| Codec |{' Threads |' if show_threads else ''} Bytes | Ratio | bits/base | Enc MB/s {st_label} | Dec MB/s {st_label} | Enc MB/s MT | Dec MB/s MT | Peak RSS | Loadavg | Round-trip | Wall s (enc/dec) |",
            f"|{'---|' if show_threads else ''}---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|",
        ]
    for e in sorted(entries, key=_entry_sort_key):
        st, mt = _st_mt(e)
        if st is None:
            continue
        rt = _fmt_roundtrip(st)
        if mt is not None and mt.get("roundtrip") is False and st.get("roundtrip") is not False:
            rt = "FAIL (MT)"
        enc_mt = mt.get("enc_mb_s") if mt else None
        dec_mt = None if (mt is None or mt.get("dec_skipped")) else mt.get("dec_mb_s")
        wall_str = _fmt_wall(st.get("enc_wall_s"), st.get("dec_wall_s"))
        if wall_str == "—" and st.get("wall_s") is not None:
            wall_str = f"{st['wall_s']:.2f} (total)"
        la0 = st.get("loadavg_start") or []
        la1 = st.get("loadavg_end") or []
        if la0 and la1:
            load_str = f"{la0[0]:.1f} → {la1[0]:.1f}"
        else:
            load_str = st.get("loadavg_note") or "—"
        threads_str = f"{st.get('threads', 1)}T" + (f" / {mt.get('threads')}T" if mt else "")
        prefix = f"| {e.get('name')} |" + (f" {threads_str} |" if show_threads else "")
        if is_signal:
            lines.append(
                f"{prefix} {_fmt_int(st.get('bytes'))} | {_fmt_f(st.get('b_per_unit'), 4)} | "
                f"{_fmt_bits(st.get('bits_per_unit'))} | {_fmt_ratio(st.get('ratio'))} | "
                f"{_fmt_mbs(st.get('enc_mb_s'))} | {_fmt_mbs(st.get('dec_mb_s'))} | "
                f"{_fmt_mbs(enc_mt)} | {_fmt_mbs(dec_mt)} | {_fmt_rss(st.get('peak_rss_mib'))} | "
                f"{load_str} | {rt} | {wall_str} |"
            )
        else:
            lines.append(
                f"{prefix} {_fmt_int(st.get('bytes'))} | {_fmt_ratio(st.get('ratio'))} | "
                f"{_fmt_bits(st.get('bits_per_unit'))} | {_fmt_mbs(st.get('enc_mb_s'))} | "
                f"{_fmt_mbs(st.get('dec_mb_s'))} | {_fmt_mbs(enc_mt)} | {_fmt_mbs(dec_mt)} | "
                f"{_fmt_rss(st.get('peak_rss_mib'))} | {load_str} | {rt} | {wall_str} |"
            )
    return lines


def _verification_lines(results: dict) -> list[str]:
    entries = results.get("entries", [])
    lines = [
        "| Corpus | Codec | Reference bytes | Measured bytes | Delta | Status | Ref enc s | Measured enc wall s | Measured enc CPU s | Ref RSS | Measured RSS | Load avg (start → end) |",
        "|---|---|---:|---:|---:|---|---:|---:|---:|---:|---:|---|",
    ]
    for corpus in REFERENCE:
        for name, ref in REFERENCE.get(corpus, {}).items():
            e = next(
                (
                    x for x in entries
                    if x.get("name") == name and x.get("corpus") == corpus
                    and x.get("category") in ("baseline", "specialized")
                ),
                None,
            )
            st, _ = _st_mt(e) if e else (None, None)
            if st is None or st.get("bytes") is None:
                lines.append(
                    f"| {corpus} | {name} | {_fmt_int(ref.get('bytes'))} | — | — | NOT RUN | "
                    f"{_fmt_f(ref.get('enc_s'), 1)} | — | — | {_fmt_rss(ref.get('rss_mib'))} | — | — |"
                )
                continue
            delta = st["bytes"] - ref["bytes"]
            status = "MATCH" if delta == 0 else "DIFF"
            ref_rss = _fmt_rss(ref.get("rss_mib")) if ref.get("rss_mib") is not None else "—"
            if ref.get("rss_text"):
                ref_rss = ref["rss_text"]
            la0 = st.get("loadavg_start") or []
            la1 = st.get("loadavg_end") or []
            la = f"{la0[0]:.1f} → {la1[0]:.1f}" if la0 and la1 else "—"
            lines.append(
                f"| {corpus} | {name} | {_fmt_int(ref.get('bytes'))} | {_fmt_int(st.get('bytes'))} | "
                f"{delta:+,} | {status} | {_fmt_f(ref.get('enc_s'), 1)} | "
                f"{_fmt_f(st.get('enc_wall_s'), 2)} | {_fmt_f(st.get('enc_cpu_s'), 2)} | "
                f"{ref_rss} | {_fmt_rss(st.get('peak_rss_mib'))} | {la} |"
            )
    return lines


def _columnar_lines(results: dict) -> list[str]:
    e = next(
        (x for x in results.get("entries", []) if x.get("name") == "columnar-zstd-19" and x.get("category") == "baseline"),
        None,
    )
    if not e:
        return []
    st, _ = _st_mt(e)
    if not st or not st.get("columns"):
        return []
    ref = REFERENCE["fastq"]["columnar-zstd-19"]["columns"]
    lines = [
        "| Column | Reference bytes | Measured bytes | Delta |",
        "|---|---:|---:|---:|",
    ]
    for c in ("seq", "qual", "hdr"):
        mb = st["columns"].get(c, {}).get("bytes")
        rb = ref.get(c)
        if mb is None or rb is None:
            lines.append(f"| {c} | {_fmt_int(rb)} | — | — |")
        else:
            lines.append(f"| {c} | {_fmt_int(rb)} | {_fmt_int(mb)} | {mb - rb:+,} |")
    return lines


def _headline_lines(results: dict) -> list[str]:
    entries = results.get("entries", [])
    lines = []
    for corpus, refs in (
        ("signal", [("VBZ", REFERENCE["signal"]["vbz"]["bytes"])]),
        ("fastq", [
            ("zstd -19", REFERENCE["fastq"]["zstd-19"]["bytes"]),
            ("gzip -9", REFERENCE["fastq"]["gzip-9"]["bytes"]),
        ]),
    ):
        cand = []
        for e in entries:
            if e.get("corpus") != corpus or e.get("category") in ("baseline", "specialized"):
                continue
            st, mt = _st_mt(e)
            if st and st.get("bytes"):
                cand.append((st["bytes"], e, st, mt))
        cand.sort(key=lambda x: (x[0], 0 if x[1].get("mode") == "pipe" else 1, x[1].get("name", "")))
        for b, e, st, mt in cand:
            if corpus == "signal":
                unit = f"{st['bits_per_unit']:.4f} bits/sample ({st['b_per_unit']:.4f} B/sample)"
            else:
                unit = f"{st['bits_per_unit']:.4f} bits/base"
            deltas = []
            for label, rb in refs:
                pct = (rb - b) / rb * 100.0
                if pct >= 0:
                    deltas.append(f"{pct:.2f}% below {label} ({rb:,} B)")
                else:
                    deltas.append(f"{-pct:.2f}% above {label} ({rb:,} B)")
            mt_txt = ""
            if mt:
                mt_txt = (
                    f"; {mt['threads']}T enc {_fmt_mbs(mt.get('enc_mb_s'))} / "
                    f"dec {_fmt_mbs(None if mt.get('dec_skipped') else mt.get('dec_mb_s'))} MB/s"
                )
            lines.append(
                f"- **{corpus}** `{e['name']}` ({e.get('mode')}): {b:,} B = {unit}; "
                f"{'; '.join(deltas)}; 1T enc {_fmt_mbs(st.get('enc_mb_s'))} / "
                f"dec {_fmt_mbs(st.get('dec_mb_s'))} MB/s{mt_txt}; "
                f"peak RSS {_fmt_rss(st.get('peak_rss_mib'))}; round-trip {_fmt_roundtrip(st)}."
            )
    return lines


def _wave2_headline_lines(results: dict) -> list[str]:
    entries = results.get("entries", [])
    lines = []
    for corpus in WAVE2_CORPORA:
        base = [
            e for e in entries
            if e.get("corpus") == corpus
            and e.get("category") in ("baseline", "specialized")
            and e.get("source") != "addon"
        ]
        exp = [e for e in entries if e.get("corpus") == corpus and e.get("category") not in ("baseline", "specialized")]

        def best(lst):
            cand = []
            for e in lst:
                st, _ = _st_mt(e)
                if st and st.get("bytes"):
                    cand.append((st["bytes"], e, st))
            cand.sort(key=lambda x: (x[0], x[1].get("name", "")))
            return cand[0] if cand else None

        b = best(base)
        x = best(exp)
        if not b and not x:
            continue
        parts = []
        if b:
            parts.append(f"strongest baseline `{b[1]['name']}` {b[0]:,} B")
        if x:
            parts.append(f"best ONTZ/experiment `{x[1]['name']}` {x[0]:,} B")
            if b:
                pct = (b[0] - x[0]) / b[0] * 100.0
                parts.append(f"{pct:+.2f}% vs baseline")
        lines.append(f"- **{corpus}**: " + "; ".join(parts) + ".")
    return lines


def _pipe_rss_lines(results: dict) -> list[str]:
    lines = [
        "| Codec | Corpus | Mode | Threads | Bytes | Enc RSS | Dec RSS | Peak RSS | Enc MB/s | Dec MB/s | Round-trip |",
        "|---|---|---|---:|---:|---:|---:|---:|---:|---:|---|",
    ]
    rows = []
    for e in results.get("entries", []):
        if e.get("mode") not in ("pipe", "stream"):
            continue
        for r in e.get("runs", []):
            rows.append((e.get("corpus", ""), e.get("name", ""), e.get("mode", ""), r.get("threads", 1), r))
    rows.sort(key=lambda x: (x[0], x[1], x[2], x[3]))
    for corpus, name, mode, threads, r in rows:
        lines.append(
            f"| {name} | {corpus} | {mode} | {threads} | {_fmt_int(r.get('bytes'))} | "
            f"{_fmt_rss(r.get('enc_rss_mib'))} | {_fmt_rss(r.get('dec_rss_mib'))} | "
            f"{_fmt_rss(r.get('peak_rss_mib'))} | {_fmt_mbs(r.get('enc_mb_s'))} | "
            f"{_fmt_mbs(None if r.get('dec_skipped') else r.get('dec_mb_s'))} | {_fmt_roundtrip(r)} |"
        )
    return lines


def _build_lines(results: dict) -> list[str]:
    seen = {}
    for e in results.get("entries", []):
        if e.get("category") == "baseline":
            continue
        for r in e.get("runs", []):
            bp = r.get("binary_path")
            bs = r.get("binary_sha256")
            bm = r.get("binary_mtime")
            if bp and bs:
                key = (bp, bs, bm)
                seen.setdefault(key, set()).add(e.get("name", ""))
    if not seen:
        return []
    lines = [
        "| Binary | SHA-256 | mtime (UTC) | Used by |",
        "|---|---|---|---|",
    ]
    for (bp, bs, bm), names in sorted(seen.items(), key=lambda x: (x[0][0], x[0][2] or "")):
        lines.append(f"| `{bp}` | `{bs}` | {bm or '—'} | {', '.join(sorted(names))} |")
    return lines


def render_leaderboard(results: dict) -> str:
    host = results.get("host") or host_info()
    entries = results.get("entries", [])
    baselines = [e for e in entries if e.get("category") == "baseline"]
    specialized = [e for e in entries if e.get("category") == "specialized"]
    experiments = [e for e in entries if e.get("category") not in ("baseline", "specialized")]
    sig_base = [e for e in baselines if e.get("corpus") == "signal"]
    fq_base = [e for e in baselines if e.get("corpus") == "fastq"]
    sig_spec = [e for e in specialized if e.get("corpus") in ("signal", "signal_raw")]
    fq_spec = [e for e in specialized if e.get("corpus") == "fastq" and e.get("source") != "addon"]
    sig_exp = [e for e in experiments if e.get("corpus") == "signal"]
    fq_exp = [e for e in experiments if e.get("corpus") == "fastq"]
    other_exp = [
        e for e in experiments
        if e.get("corpus") not in ("signal", "fastq") and e.get("corpus") not in WAVE2_CORPORA
    ]

    out: list[str] = []
    out.append("# ONTZ benchmark leaderboard")
    out.append("")
    out.append(f"Generated: {results.get('generated_at', now_iso())} by `tools/bench.py`.")
    out.append("")
    out.append(
        f"Host: {host.get('cpu', 'unknown')} ({host.get('cpu_count')} cores, {host.get('machine')}), "
        f"{host.get('platform')}; Python {host.get('python')}; Blood v0.0.23; zstd CLI 1.6.0; Apple gzip 487.40.2."
    )
    out.append("")
    out.append("## Corpus")
    out.append("")
    out.append(
        "- **Signal**: `corpora/signal_subset.ontr` — 242 reads, 69,097,518 samples, "
        "138,195,036 raw sample bytes (ONTR file 138,208,120 B; 54 B per-read header). "
        "SHA-256 file `b647f6ca…`, samples `af9c2435…`."
    )
    out.append(
        "- **FASTQ**: `corpora/gm24631_271.fastq.gz` — 3,886 records, 123,012,560 bases, "
        "246,637,171 raw bytes (111,565,984 gzip bytes). SHA-256 raw `417e1b94…`."
    )
    out.append(
        "- **Wave 2 FASTQ (Zymo gut mock)**: `corpora/wave2/zymo_gut_200k.fastq.gz` — 200,000 records, "
        "317,695,885 bases, 711,760,223 raw bytes (284,634,034 gzip bytes), mean read 1,588.5 bp. "
        "SHA-256 raw `4fb5bda6…`."
    )
    out.append(
        "- **Wave 2 FASTQ (16S amplicon)**: `corpora/wave2/bact_16s_barcode05.fastq` — 334,571 records, "
        "512,598,331 bases, 1,039,248,644 raw bytes, mean read 1,532.1 bp. SHA-256 raw `d8ea3349…`."
    )
    out.append(
        "- **Wave 2 aligned BAM (chr20)**: `demo_tumor.bam` 207,601,904 B (14,990 records, 224,493,646 bases, "
        "SAM 502,302,551 B); `demo_normal.bam` 90,012,452 B (7,642 records, 97,084,654 bases, SAM 214,747,664 B); "
        "`demo.bam` 69,977,139 B (6,632 records, 71,428,107 bases, SAM 168,655,732 B; chr6/chr20/chrM). "
        "References: `chr20.fna` 65,518,244 B (md5 `b18e6c53…`), `demo.fasta` 238,627,688 B."
    )
    out.append(
        "- **Wave 2 POD5**: `plasmid_556.pod5` 556,222,416 B (208 reads, 654,130,945 samples, "
        "1,308,261,890 raw int16 bytes); `chrom_acc_576.pod5` 245,311,232 B (966 reads, 282,753,070 samples, "
        "565,506,140 raw int16 bytes)."
    )
    out.append("")
    out.append("## Methodology")
    out.append("")
    out.append(
        "- Raw corpora are read/decompressed **in memory** (FASTQ via Python `gzip` into RAM); "
        "no decompressed corpus is ever written to disk. Pipe-mode codecs receive raw bytes on stdin "
        "and emit compressed bytes on stdout; the decoder receives those bytes on stdin. "
        "Round-trip `PASS (sha256)` means the harness independently checked "
        "`SHA-256(raw) == SHA-256(decoded)` **and** byte-exact equality."
    )
    out.append(
        "- `MB/s` = raw bytes / wall seconds / 1e6 (decimal MB). Signal uses 138,195,036 raw sample bytes; "
        "FASTQ uses 246,637,171 raw bytes. `bits/sample` and `bits/base` use 69,097,518 samples and "
        "123,012,560 bases respectively."
    )
    out.append(
        "- Peak RSS is the maximum of encoder and decoder child `ru_maxrss` from `wait4` "
        "(macOS bytes → MiB). For the in-process VBZ baseline it is the Python process RSS "
        "(includes numpy + pod5), not a native codec RSS."
    )
    out.append(
        "- Wall times include process spawn and pipe I/O; CPU time (user+sys) is recorded in "
        "`experiments/bench/results.json`. The machine is shared with other crew threads, so "
        "wall times vary with load; each run records `loadavg_start`/`loadavg_end` (shown in the "
        "`Loadavg` column). Rows with loadavg > 50 are load-affected; clean 00:29-run ONTZ rows are "
        "retained and marked `clean 00:29 run`, and FQZ4 rows record their measured loadavg."
    )
    out.append(
        "- MT = 12 threads (`-T12` for zstd; `{threads}` placeholder for codecs). zstd and gzip "
        "decode are single-threaded (zstd CLI warns `decompression does not support multi-threading`), "
        "so their MT decode cells are `—`. `PASS (reported)` means a native bench command claimed "
        "round-trip; the harness did not independently verify it."
    )
    out.append(
        "- Native bench MB/s is codec-only as reported by the binary (in-memory); pipe-mode MB/s is "
        "end-to-end streaming including harness pipe I/O, with child CPU time recorded in "
        "`experiments/bench/results.json`. For fast codecs, pipe wall MB/s is lower than codec-only MB/s."
    )
    out.append(
        "- FASTQ is integrated in `build/ontzip` (`HAS_FASTQ=true`): default 8M blocks use FQZ1 "
        "(87,700,166 B); blocks >=16 MiB use FQZ4 (cm) on the 02:49 build (16M 83,059,897 B, 32M 82,764,716 B, "
        "64M 82,311,743 B measured at low loadavg ~3–10). Earlier FQZ3 rows (16M 86,521,250 B, 64M 85,036,759 B) "
        "are retained and labeled FQZ3 for comparison. Experiment binaries (`fq-overlap`, `fq-compete`, "
        "`fq-cm`) are benchmarked separately; their RSS reflects in-memory experiment binaries. Signal streaming "
        "RSS is measured on `build/ontzip enc/dec --codec signal` (see Streaming pipe RSS table)."
    )
    out.append("")
    out.append("## Headline results")
    out.append("")
    headline = _headline_lines(results)
    if headline:
        out.extend(headline)
    else:
        out.append("_No codec results recorded yet._")
    out.append("")
    out.append("## Phase 1 lock-in (2026-12-25, build 22:19; superseded by current signal build)")
    out.append("")
    out.append("| Result | Bytes | bits/unit | vs baseline | 1T enc/dec MB/s | 4T enc/dec MB/s | RSS | Round-trip |")
    out.append("|---|---:|---|---|---|---|---|---|")
    out.append(
        "| Signal streaming (build 22:19) | 57,007,237 | 6.6002 bits/sample | 4.72% below VBZ | "
        "110.7 / 139.2 | 414.6 / 493.0 | pipe enc 42.4 MB | PASS |"
    )
    out.append(
        "| FASTQ A (`fq-columnar`) | 86,179,820 | 5.6046 bits/base | 12.8% below zstd -19 | "
        "enc 156.6–167.5 / dec 373.5–389.0 | — | 800 MB in-memory bench | PASS |"
    )
    out.append("")
    out.append("## Baseline verification (reference vs measured)")
    out.append("")
    out.extend(_verification_lines(results))
    out.append("")
    col_lines = _columnar_lines(results)
    if col_lines:
        out.append("Columnar zstd -19 breakdown (headers/sequences/qualities concatenated with newlines):")
        out.append("")
        out.extend(col_lines)
        out.append("")
    out.append("## Signal baselines")
    out.append("")
    out.extend(_table_for_corpus(sig_base, "signal"))
    out.append("")
    out.append("## FASTQ baselines")
    out.append("")
    out.extend(_table_for_corpus(fq_base, "fastq"))
    out.append("")
    out.append("## Specialized baselines — signal (raw int16 samples)")
    out.append("")
    if sig_spec:
        out.extend(_table_for_corpus(sig_spec, "signal", show_threads=True))
    else:
        out.append("_No specialized signal baselines recorded yet._")
    out.append("")
    out.append("## Specialized baselines — FASTQ")
    out.append("")
    if fq_spec:
        out.extend(_table_for_corpus(fq_spec, "fastq", show_threads=True))
    else:
        out.append("_No specialized FASTQ baselines recorded yet._")
    out.append("")
    out.append(
        "- **Strongest specialized FASTQ baseline:** SPRING 85,078,528 B (5.5330 bits/base, 2.90x). "
        "ONTZ default 8M FQZ1 87,700,166 B is +3.1% vs SPRING (but 424 MB/s / 26.5 MiB RSS); "
        "FQZ4 (cm) 81,940,062 B CLI (fq-cm experiment 81,940,054 B) is -3.7% vs SPRING; "
        "FQZ3 single-block 84,083,787 B CLI (fq-overlap experiment 84,083,779 B) is -1.2% vs SPRING."
    )
    out.append("")
    out.append("## Wave 2 — FASTQ baselines (Zymo gut 200k, 16S amplicon)")
    out.append("")
    for corpus, label in (
        ("fastq_zymo", "Zymo gut mock (`corpora/wave2/zymo_gut_200k.fastq.gz`)"),
        ("fastq_16s", "16S amplicon (`corpora/wave2/bact_16s_barcode05.fastq`)"),
    ):
        out.append(f"### {label}")
        out.append("")
        ents = [
            e for e in entries
            if e.get("corpus") == corpus
            and e.get("category") in ("baseline", "specialized")
            and e.get("source") != "addon"
        ]
        if ents:
            out.extend(_table_for_corpus(ents, corpus, show_threads=True))
        else:
            out.append("_No Wave 2 FASTQ baselines recorded yet._")
        out.append("")
    out.append("## Wave 2 — aligned BAM / CRAM v3.1 baselines (samtools 1.25)")
    out.append("")
    for corpus, label in (
        ("bam_tumor", "demo_tumor.bam (chr20, 14,990 records, 224,493,646 bases)"),
        ("bam_normal", "demo_normal.bam (chr20, 7,642 records, 97,084,654 bases)"),
        ("bam_demo", "demo.bam (chr6/chr20/chrM, 6,632 records, 71,428,107 bases)"),
    ):
        out.append(f"### {label}")
        out.append("")
        ents = [
            e for e in entries
            if e.get("corpus") == corpus
            and e.get("category") in ("baseline", "specialized")
            and e.get("source") != "addon"
        ]
        if ents:
            out.extend(_table_for_corpus(ents, corpus, show_threads=True))
        else:
            out.append("_No Wave 2 BAM/CRAM baselines recorded yet._")
        out.append("")
    out.append("## Wave 2 — POD5 signal baselines (VBZ, FLAC -8, zstd -22 raw int16)")
    out.append("")
    for corpus, label in (
        ("pod5_plasmid", "plasmid_556.pod5 (208 reads, 654,130,945 samples, 1,308,261,890 raw int16 bytes)"),
        ("pod5_chrom", "chrom_acc_576.pod5 (966 reads, 282,753,070 samples, 565,506,140 raw int16 bytes)"),
    ):
        out.append(f"### {label}")
        out.append("")
        ents = [
            e for e in entries
            if e.get("corpus") == corpus
            and e.get("category") in ("baseline", "specialized")
            and e.get("source") != "addon"
        ]
        if ents:
            out.extend(_table_for_corpus(ents, corpus, show_threads=True))
        else:
            out.append("_No Wave 2 POD5 baselines recorded yet._")
        out.append("")
    out.append("## Wave 2 — Parquet+zstd and VCF add-on baselines")
    out.append("")
    addon = [e for e in entries if e.get("source") == "addon"]
    if addon:
        out.append(
            "| Corpus | Codec | Bytes | bits/unit | Ratio | Write s | Peak RSS | Round-trip | Note |"
        )
        out.append("|---|---|---:|---:|---:|---:|---:|---|---|")
        for e in sorted(addon, key=lambda x: (x.get("corpus", ""), x.get("name", ""))):
            st, _ = _st_mt(e)
            if not st:
                continue
            unit = st.get("unit") or "base"
            out.append(
                f"| {e.get('corpus', '')} | {e.get('name', '')} | {_fmt_int(st.get('bytes'))} | "
                f"{_fmt_bits(st.get('bits_per_unit'))} | {_fmt_ratio(st.get('ratio'))} | "
                f"{_fmt_f(st.get('enc_wall_s'))} | {_fmt_rss(st.get('peak_rss_mib'))} | "
                f"{_fmt_roundtrip(st)} | {e.get('note', '')} |"
            )
    else:
        out.append("_No add-on baselines recorded yet._")
    out.append("")
    out.append("## Wave 2 — ONTZ / experiment results")
    out.append("")
    w2_exp_any = False
    for corpus in WAVE2_CORPORA:
        ents = [e for e in experiments if e.get("corpus") == corpus]
        if not ents:
            continue
        w2_exp_any = True
        out.append(f"### {corpus}")
        out.append("")
        out.extend(_table_for_corpus(ents, corpus, show_threads=True))
        out.append("")
    if not w2_exp_any:
        out.append("_No Wave 2 ONTZ/experiment codec results recorded yet._")
        out.append("")
    w2_head = _wave2_headline_lines(results)
    if w2_head:
        out.append("### Wave 2 headline comparison")
        out.append("")
        out.extend(w2_head)
        out.append("")
    out.append("## ONTZ / experiment results — signal")
    out.append("")
    if sig_exp:
        out.extend(_table_for_corpus(sig_exp, "signal"))
    else:
        out.append("_No signal codec results recorded yet. Run `tools/bench.sh run` / `native` / `scan --run`._")
    out.append("")
    out.append("## ONTZ / experiment results — FASTQ")
    out.append("")
    if fq_exp:
        out.extend(_table_for_corpus(fq_exp, "fastq"))
    else:
        out.append("_No FASTQ codec results recorded yet. Run `tools/bench.sh run` / `native` / `scan --run`._")
    out.append("")
    if other_exp:
        out.append("## Other results")
        out.append("")
        out.extend(_table_for_corpus(other_exp, "fastq"))
        out.append("")
    out.append("## Streaming pipe RSS (enc / dec)")
    out.append("")
    out.extend(_pipe_rss_lines(results))
    out.append("")
    out.append("## Reproduce")
    out.append("")
    out.append("```sh")
    out.append("export PATH=\"$HOME/.blood/bin:$PATH\"")
    out.append("tools/bench.sh baselines --verify            # all Wave 1 baselines (slow: zstd -19/-22 + columnar)")
    out.append("tools/bench.sh baselines --skip-slow         # quick: VBZ, zstd -1/-3, gzip -9")
    out.append("tools/bench.sh baselines --only wave2 --timeout 7200   # Wave 2 baselines (FASTQ/BAM/CRAM/POD5)")
    out.append("tools/bench.sh baselines --only fastq_zymo   # zymo_gut_200k: zstd -22, gzip -9, BGZF, SPRING, CoLoRd")
    out.append("tools/bench.sh baselines --only fastq_16s    # bact_16s_barcode05: zstd -22, gzip -9, BGZF, SPRING, CoLoRd")
    out.append("tools/bench.sh baselines --only bam          # demo_tumor/demo_normal/demo: BGZF + CRAM v3.1 (samtools)")
    out.append("tools/bench.sh baselines --only pod5         # plasmid_556/chrom_acc_576: VBZ, FLAC -8, zstd -22 raw int16")
    out.append("tools/bench.sh run --name my-codec --corpus signal \\")
    out.append("    --enc 'build/mycodec enc -t {threads}' --dec 'build/mycodec dec -t {threads}'")
    out.append("tools/bench.sh stream --name my-codec-stream --corpus signal \\")
    out.append("    --enc 'build/mycodec enc --threads {threads} - -' --dec 'build/mycodec dec --threads {threads} - -' --threads 1,4,8")
    out.append("tools/bench.sh native --name ontzip-signal --corpus signal \\")
    out.append("    --cmd 'build/ontzip bench --codec signal --threads {threads} {input}'")
    out.append("tools/bench.sh scan --run                    # discover experiments/*/ bench commands")
    out.append("tools/bench.sh leaderboard                   # re-render this file")
    out.append("```")
    out.append("")
    out.append("### Exposing a bench command from an experiment")
    out.append("")
    out.append(
        "Preferred: add `experiments/<name>/bench.json` with exact commands, e.g.\n"
        "```json\n"
        "{\"codecs\": [\n"
        "  {\"name\": \"sig-kalman\", \"corpus\": \"signal\", \"mode\": \"native\",\n"
        "   \"cmd\": \"build/sig_kalman bench --threads {threads} {input}\"},\n"
        "  {\"name\": \"fq-columnar\", \"corpus\": \"fastq\", \"mode\": \"pipe\",\n"
        "   \"enc\": \"build/fq_columnar enc -t {threads}\", \"dec\": \"build/fq_columnar dec -t {threads}\"},\n"
        "  {\"name\": \"fq-compete\", \"corpus\": \"fastq\", \"mode\": \"native\", \"stdin\": true,\n"
        "   \"cmd\": \"experiments/fq-compete/fqcompete\"}\n"
        "]}\n"
        "```\n"
        "Native bench commands should print JSON or `key=value` lines with keys such as "
        "`bytes`/`comp_bytes`, `enc_mb_s`/`enc_mbps`, `dec_mb_s`/`dec_mbps`, `peak_rss_mib`/`peak_rss_bytes`, "
        "`roundtrip=true` (or `sha256_ok=true`/`exact=1`). `ontzip bench` output "
        "(`container_bytes`, `single_thread`, `multi_thread (N)`, `peak_rss`, `round_trip`) is parsed too. "
        "Set `\"stdin\": true` for a native bench command that reads the raw corpus from stdin. "
        "Without a manifest, `scan` probes executables under `experiments/<name>/build/`, `bin/`, "
        "`target/`, or the experiment root for a `bench` subcommand, and scripts named "
        "`bench.sh`/`bench.py`."
    )
    out.append("")
    build_lines = _build_lines(results)
    if build_lines:
        out.append("## Builds measured")
        out.append("")
        out.extend(build_lines)
        out.append("")
    out.append("## Notes")
    out.append("")
    out.append(
        "- Reference baseline numbers are from the brief / `docs/BENCHMARKS.md` (measured 2026-12-25). "
        "`MATCH` means measured compressed bytes equal the reference exactly; timing/RSS differences "
        "are expected under concurrent load and are shown alongside load averages."
    )
    out.append(
        "- Signal VBZ baseline is computed per ONTR read via `pod5.vbz_compress_signal`; "
        "the ONTR per-read header is 54 bytes (16 B read_id + 34 B metadata + 4 B n_samples), "
        "not 50 bytes as written in SPEC §3 (16 + 242×54 + 138,195,036 = 138,208,120 B)."
    )
    out.append(
        "- Signal build history: build 22:19 measured 57,007,237 B = 6.6002 bits/sample "
        "(4.72% below VBZ; 1T 110.7/139.2, 4T 414.6/493.0 MB/s; pipe enc RSS 42.4 MB per spine); "
        "the current build (22:29:32, sha256 `003d84f4…`) measures 56,818,260 B = 6.5783 bits/sample "
        "(5.04% below VBZ; 1T ~166-176/381-397, 4T ~668-683/1402-1415 MB/s; pipe RSS ST ~23.6/24.0 MiB, "
        "4T ~39.4-41.3/49.6 MiB enc/dec). The leaderboard rows above reflect the current build."
    )
    out.append("")
    return "\n".join(out)


def write_outputs(results: dict, results_path: Path, leaderboard_path: Path, handoff_dir: Path, write_handoff: bool = True) -> str:
    save_results(results_path, results)
    text = render_leaderboard(results)
    leaderboard_path.parent.mkdir(parents=True, exist_ok=True)
    leaderboard_path.write_text(text)
    if write_handoff:
        handoff_dir.mkdir(parents=True, exist_ok=True)
        (handoff_dir / "leaderboard.md").write_text(text)
        (handoff_dir / "results.json").write_text(json.dumps(results, indent=2) + "\n")
        ver = ["# Baseline verification log", "", f"Generated: {now_iso()}", ""]
        ver.append("## Corpus checks")
        ver.append("")
        ver.append(
            "- signal: `corpora/signal_subset.ontr` — 242 reads, 69,097,518 samples, "
            "138,195,036 raw sample bytes, ONTR file 138,208,120 B; "
            "file SHA-256 `b647f6ca126712cd5409a76a57a4056ae7f3b7298beb2543eb33bb9e531c0a6d`; "
            "samples SHA-256 `af9c243542625103cd5b18e42ed7dceef671927d3b948b16b3525f00e2483589`."
        )
        ver.append(
            "- fastq: `corpora/gm24631_271.fastq.gz` — 3,886 records, 123,012,560 bases, "
            "246,637,171 raw bytes (111,565,984 gzip bytes); raw SHA-256 "
            "`417e1b94156214b5cfd0c888100c3486bb639345e8aeffff40b24aeb4c760a74`."
        )
        ver.append(
            "- fastq_zymo: `corpora/wave2/zymo_gut_200k.fastq.gz` — 200,000 records, 317,695,885 bases, "
            "711,760,223 raw bytes (284,634,034 gzip bytes); raw SHA-256 "
            "`4fb5bda6856852b4e374a010e70461509ef4538851c3b6bceb1c488453f8a7e2`."
        )
        ver.append(
            "- fastq_16s: `corpora/wave2/bact_16s_barcode05.fastq` — 334,571 records, 512,598,331 bases, "
            "1,039,248,644 raw bytes; raw SHA-256 "
            "`d8ea3349fd58143fa0d6f8047847685d837f7418d6124c0d1c16841558aabffd`."
        )
        ver.append(
            "- bam_tumor: `corpora/wave2/demo_tumor.bam` 207,601,904 B, 14,990 records, 224,493,646 bases, "
            "SAM 502,302,551 B SHA-256 `6dfe71de4d8c7c15c70e22bbfe58ede9fed0b8a2a08c7b410902da2196e6ad94`; "
            "ref `chr20.fna` 65,518,244 B."
        )
        ver.append(
            "- bam_normal: `corpora/wave2/demo_normal.bam` 90,012,452 B, 7,642 records, 97,084,654 bases, "
            "SAM 214,747,664 B SHA-256 `7c707cf837530f4f73b021a9307a7a1133304711a381ab8da0bf0952989f800c`; "
            "ref `chr20.fna`."
        )
        ver.append(
            "- bam_demo: `corpora/wave2/demo.bam` 69,977,139 B, 6,632 records, 71,428,107 bases, "
            "SAM 168,655,732 B SHA-256 `557f9e5473d4186d401e3a62ff552caf531a8e1202e5c31f99ebd8de59c3bc6c`; "
            "ref `demo.fasta` 238,627,688 B (chr6/chr20/chrM)."
        )
        ver.append(
            "- pod5_plasmid: `corpora/wave2/plasmid_556.pod5` 556,222,416 B, 208 reads, 654,130,945 samples, "
            "1,308,261,890 raw int16 bytes; samples SHA-256 "
            "`96a8c5797b0a4737d1b7dfd0ef5279b4567b6091e75329f379c235b19e0ef2fe`."
        )
        ver.append(
            "- pod5_chrom: `corpora/chrom_acc_576.pod5` 245,311,232 B, 966 reads, 282,753,070 samples, "
            "565,506,140 raw int16 bytes; samples SHA-256 "
            "`ddc86c29a4a31679bd7178f73f19cb4eb2dde220701848f06ee48a431e71d60a`."
        )
        ver.append("")
        ver.append("## Reference vs measured")
        ver.append("")
        ver.extend(_verification_lines(results))
        ver.append("")
        col = _columnar_lines(results)
        if col:
            ver.extend(col)
            ver.append("")
        ver.append("## Exact commands (from results.json)")
        ver.append("")
        for e in results.get("entries", []):
            if e.get("category") not in ("baseline", "specialized"):
                continue
            st, _ = _st_mt(e)
            if not st:
                continue
            if st.get("command_enc"):
                ver.append(f"- {e['name']} [{e['corpus']}] enc: `{st['command_enc']}`")
            if st.get("command_dec"):
                ver.append(f"- {e['name']} [{e['corpus']}] dec: `{st['command_dec']}`")
            if st.get("command") and not st.get("command_enc"):
                ver.append(f"- {e['name']} [{e['corpus']}]: `{st['command']}`")
        ver.append("")
        ver.append("Harness: `tools/bench.sh baselines --verify` (see tools/bench.py for templates).")
        (handoff_dir / "baseline_verification.txt").write_text("\n".join(ver) + "\n")
    return text


# ---------------------------------------------------------------------------
# Self-test
# ---------------------------------------------------------------------------


def run_selftest() -> int:
    """Exercise pipe mode, round-trip failure, native parsing, and scanner."""
    tmp = Path(tempfile.mkdtemp(prefix="bench-selftest-"))
    root = Path(__file__).resolve().parent.parent
    results_path = tmp / "results.json"
    leaderboard_path = tmp / "leaderboard.md"
    handoff = tmp / "handoff"
    results = load_results(results_path)
    ok = True

    def check(cond: bool, msg: str):
        nonlocal ok
        print(("PASS " if cond else "FAIL ") + msg)
        if not cond:
            ok = False

    try:
        store = tmp / "store_codec.py"
        store.write_text(
            "import sys\n"
            "data = sys.stdin.buffer.read()\n"
            "sys.stdout.buffer.write(data)\n"
        )
        bad = tmp / "bad_codec.py"
        bad.write_text(
            "import sys\n"
            "data = bytearray(sys.stdin.buffer.read())\n"
            "if data: data[0] ^= 0xFF\n"
            "sys.stdout.buffer.write(bytes(data))\n"
        )
        # Pipe mode: store codec on signal (138 MB) -> bytes == raw file bytes, round-trip PASS.
        e = bench_pipe(
            root, "selftest-store", "signal",
            f"{sys.executable} {store}", f"{sys.executable} {store}",
            [1], category="experiment", timeout=120,
        )
        upsert_entry(results, e)
        st, _ = _st_mt(e)
        check(st is not None and st["bytes"] == CORPORA["signal"]["file_bytes"], "pipe store bytes match input")
        check(st is not None and st["roundtrip"] is True, "pipe store round-trip PASS")
        check(st is not None and st["peak_rss_mib"] is not None and st["peak_rss_mib"] > 0, "pipe RSS measured")
        # Corrupting codec must report FAIL.
        e2 = bench_pipe(
            root, "selftest-bad", "signal",
            f"{sys.executable} {bad}", f"{sys.executable} {store}",
            [1], category="experiment", timeout=120,
        )
        upsert_entry(results, e2)
        st2, _ = _st_mt(e2)
        check(st2 is not None and st2["roundtrip"] is False, "corrupt codec round-trip FAIL")
        # Native parser: JSON and key=value.
        m1 = parse_native_output('{"bytes": 12345, "enc_mb_s": 100.5, "dec_mb_s": 200.25, "peak_rss_mib": 12.5, "roundtrip": true}')
        check(m1.get("bytes") == 12345 and m1.get("roundtrip") is True, "native JSON parse")
        m2 = parse_native_output("bytes=12345\nenc_mb_s=100.5\ndec_mb_s=200.25\npeak_rss_mib=12.5\nsha256_ok=true\n")
        check(m2.get("bytes") == "12345" and m2.get("sha256_ok") == "true", "native key=value parse")
        # Native bench script.
        nbench = tmp / "native_bench.py"
        nbench.write_text(
            "import sys\n"
            "print('bytes=138208120')\n"
            "print('enc_mb_s=500.0')\n"
            "print('dec_mb_s=1000.0')\n"
            "print('peak_rss_mib=42.0')\n"
            "print('roundtrip=true')\n"
        )
        e3 = bench_native(
            root, "selftest-native", "signal",
            f"{sys.executable} {nbench} --threads {{threads}} {{input}}",
            [1], category="experiment", timeout=60,
        )
        upsert_entry(results, e3)
        st3, _ = _st_mt(e3)
        check(st3 is not None and st3["bytes"] == 138208120 and st3["roundtrip"] is True, "native bench parse")
        check(st3 is not None and st3["enc_mb_s"] == 500.0 and st3["dec_mb_s"] == 1000.0, "native MB/s parse")
        # Scanner: fake experiment with bench.json + auto-discovered binary.
        scan_root = tmp / "experiments"
        exp1 = scan_root / "sig-fake"
        exp1.mkdir(parents=True)
        (exp1 / "bench.json").write_text(json.dumps({
            "codecs": [{
                "name": "sig-fake-native", "corpus": "signal", "mode": "native",
                "cmd": f"{sys.executable} {nbench} --threads {{threads}} {{input}}",
            }]
        }))
        exp2 = scan_root / "fq-fake"
        (exp2 / "build").mkdir(parents=True)
        fakebin = exp2 / "build" / "fakebench"
        fakebin.write_text(
            "#!/usr/bin/env python3\n"
            "import sys\n"
            "if '--help' in sys.argv:\n"
            "    print('usage: fakebench bench [--threads N] <input>')\n"
            "    sys.exit(0)\n"
            "print('bytes=246637171')\n"
            "print('enc_mb_s=300.0')\n"
            "print('dec_mb_s=600.0')\n"
            "print('peak_rss_mib=10.0')\n"
            "print('roundtrip=true')\n"
        )
        fakebin.chmod(0o755)
        found = discover_experiments(root, str(scan_root))
        check(any(x.get("name") == "sig-fake-native" for x in found), "scanner finds manifest")
        check(any("fakebench" in x.get("name", "") for x in found), "scanner finds binary")
        scanned = run_scan(root, results, str(scan_root), [1], 60, True)
        check(any(x.get("name") == "sig-fake-native" and x.get("runs") for x in scanned), "scanner runs manifest")
        check(any("fakebench" in x.get("name", "") and x.get("runs") and x["runs"][0].get("bytes") == 246637171 for x in scanned), "scanner runs auto binary")
        # Leaderboard render.
        text = write_outputs(results, results_path, leaderboard_path, handoff)
        check("selftest-store" in text and "Baseline verification" in text, "leaderboard render")
        check((handoff / "leaderboard.md").is_file() and (handoff / "results.json").is_file(), "handoff files written")
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print("SELFTEST " + ("PASS" if ok else "FAIL"))
    return 0 if ok else 1


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------


def add_common(p: argparse.ArgumentParser) -> None:
    p.add_argument("--root", default=argparse.SUPPRESS, help="project root (default: parent of tools/)")
    p.add_argument("--results", default=argparse.SUPPRESS, help="results JSON path")
    p.add_argument("--leaderboard", default=argparse.SUPPRESS, help="leaderboard markdown path")
    p.add_argument("--handoff-dir", default=argparse.SUPPRESS, help="handoff directory")
    p.add_argument("--threads", default=argparse.SUPPRESS, help="comma-separated thread counts (default 1,12)")
    p.add_argument("--json", action="store_true", default=argparse.SUPPRESS, help="print JSON")


def build_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(
        description="ONTZ reproducible benchmark harness (in-memory verification, no temp corpora).",
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    add_common(p)
    sub = p.add_subparsers(dest="command", required=True)

    b = sub.add_parser("baselines", help="run/verify reference baselines")
    add_common(b)
    b.add_argument("--only", choices=["all", "signal", "fastq", "wave2", "fastq_zymo", "fastq_16s", "bam", "pod5", "pod5_plasmid", "pod5_chrom"], default="all")
    b.add_argument("--skip-slow", action="store_true", help="skip zstd -19/-22 and columnar zstd -19")
    b.add_argument("--only-slow", action="store_true", help="run only zstd -19/-22 and columnar zstd -19")
    b.add_argument("--no-mt", action="store_true", help="single-thread only")
    b.add_argument("--timeout", type=float, default=7200.0)
    b.add_argument("--verify", action="store_true", help="exit nonzero if measured baseline bytes differ from reference")

    r = sub.add_parser("run", help="run a pipe-mode codec command pair")
    add_common(r)
    r.add_argument("--name", required=True)
    r.add_argument("--corpus", required=True, choices=sorted(CORPORA))
    r.add_argument("--enc", required=True, help="encoder command template (stdin -> stdout)")
    r.add_argument("--dec", required=True, help="decoder command template (stdin -> stdout)")
    r.add_argument("--category", default="experiment")
    r.add_argument("--note", default="")
    r.add_argument("--timeout", type=float, default=3600.0)
    r.add_argument("--no-mt", action="store_true")
    r.add_argument("--no-dec-mt", action="store_true")
    r.add_argument("--no-enc-mt", action="store_true")

    st = sub.add_parser("stream", help="measure streaming throughput/RSS (file stdin/stdout to /dev/null; compressed temp file in /tmp)")
    add_common(st)
    st.add_argument("--name", required=True)
    st.add_argument("--corpus", required=True, choices=sorted(CORPORA))
    st.add_argument("--enc", required=True, help="encoder command template (reads corpus stdin/file, writes compressed stdout)")
    st.add_argument("--dec", required=True, help="decoder command template (reads compressed stdin, writes raw stdout)")
    st.add_argument("--category", default="ontz")
    st.add_argument("--note", default="")
    st.add_argument("--timeout", type=float, default=3600.0)
    st.add_argument("--no-mt", action="store_true")

    n = sub.add_parser("native", help="run a binary's own bench command and parse its output")
    add_common(n)
    n.add_argument("--name", required=True)
    n.add_argument("--corpus", required=True, choices=sorted(CORPORA))
    n.add_argument("--cmd", required=True, help="bench command template with {threads} and {input}")
    n.add_argument("--category", default="experiment")
    n.add_argument("--note", default="")
    n.add_argument("--timeout", type=float, default=3600.0)
    n.add_argument("--no-mt", action="store_true")
    n.add_argument("--stdin", action="store_true", help="feed the raw corpus to the command's stdin")

    s = sub.add_parser("scan", help="discover and run bench commands in experiments/*/")
    add_common(s)
    s.add_argument("--scan-dir", default="experiments")
    s.add_argument("--run", action="store_true", help="execute discovered commands (default: list only)")
    s.add_argument("--timeout", type=float, default=900.0)
    s.add_argument("--no-mt", action="store_true")

    l = sub.add_parser("leaderboard", help="render leaderboard from results JSON")
    add_common(l)
    l.add_argument("--no-handoff", action="store_true")
    l.add_argument("--print", action="store_true", dest="print_text")

    v = sub.add_parser("verify", help="verify recorded baseline bytes against reference")
    add_common(v)

    sub.add_parser("selftest", help="run harness self-tests")
    return p


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    if args.command == "selftest":
        return run_selftest()
    root = Path(getattr(args, "root", None) or Path(__file__).resolve().parent.parent).resolve()
    results_path, leaderboard_path, handoff_dir = default_paths(root, args)
    threads_list = parse_threads(getattr(args, "threads", None) or "1,12")
    results = load_results(results_path)
    as_json = bool(getattr(args, "json", False))

    if args.command == "baselines":
        if args.no_mt:
            threads_list = [1]
        entries = run_baselines(
            root, results, only=args.only, skip_slow=args.skip_slow,
            only_slow=args.only_slow,
            threads_list=threads_list, timeout=args.timeout, do_mt=not args.no_mt,
        )
        write_outputs(results, results_path, leaderboard_path, handoff_dir)
        mismatches = verify_baseline_bytes(entries)
        if as_json:
            print(json.dumps(entries, indent=2))
        else:
            print(f"baselines recorded: {', '.join(e['name'] for e in entries)}")
            print(f"results: {results_path}")
            print(f"leaderboard: {leaderboard_path}")
            print(f"handoff: {handoff_dir / 'leaderboard.md'}")
            for line in _verification_lines(results):
                print(line)
            if args.verify:
                if mismatches:
                    print("VERIFY FAIL:")
                    for m in mismatches:
                        print("  " + m)
                else:
                    print("VERIFY PASS: measured baseline bytes match reference")
        if args.verify and mismatches:
            return 1
        return 0

    if args.command == "run":
        tlist = [1] if args.no_mt else (threads_list if ("{threads}" in args.enc or "{threads}" in args.dec) else [1])
        entry = bench_pipe(
            root, args.name, args.corpus, args.enc, args.dec, tlist,
            category=args.category, note=args.note, timeout=args.timeout,
            enc_mt=False if args.no_enc_mt else None,
            dec_mt=False if args.no_dec_mt else None,
        )
        upsert_entry(results, entry)
        write_outputs(results, results_path, leaderboard_path, handoff_dir)
        if as_json:
            print(json.dumps(entry, indent=2))
        else:
            st, mt = _st_mt(entry)
            print(f"{entry['name']} [{entry['corpus']}]: bytes={_fmt_int(st.get('bytes') if st else None)} "
                  f"ratio={_fmt_ratio(st.get('ratio') if st else None)} "
                  f"bits={_fmt_bits(st.get('bits_per_unit') if st else None)} "
                  f"enc={_fmt_mbs(st.get('enc_mb_s') if st else None)} MB/s "
                  f"dec={_fmt_mbs(st.get('dec_mb_s') if st else None)} MB/s "
                  f"rss={_fmt_rss(st.get('peak_rss_mib') if st else None)} "
                  f"roundtrip={_fmt_roundtrip(st)}")
            if mt:
                print(f"  MT({mt['threads']}T): enc={_fmt_mbs(mt.get('enc_mb_s'))} MB/s "
                      f"dec={_fmt_mbs(None if mt.get('dec_skipped') else mt.get('dec_mb_s'))} MB/s")
            print(f"leaderboard: {leaderboard_path}")
        return 0

    if args.command == "stream":
        tlist = [1] if args.no_mt else (threads_list if ("{threads}" in args.enc or "{threads}" in args.dec) else [1])
        entry = bench_stream(
            root, args.name, args.corpus, args.enc, args.dec, tlist,
            category=args.category, note=args.note, timeout=args.timeout,
        )
        upsert_entry(results, entry)
        write_outputs(results, results_path, leaderboard_path, handoff_dir)
        if as_json:
            print(json.dumps(entry, indent=2))
        else:
            for r in entry["runs"]:
                print(
                    f"{entry['name']} [{entry['corpus']}] {r['threads']}T: bytes={_fmt_int(r.get('bytes'))} "
                    f"enc={_fmt_mbs(r.get('enc_mb_s'))} MB/s (RSS {_fmt_rss(r.get('enc_rss_mib'))}) "
                    f"dec={_fmt_mbs(r.get('dec_mb_s'))} MB/s (RSS {_fmt_rss(r.get('dec_rss_mib'))}) "
                    f"roundtrip={_fmt_roundtrip(r)}"
                )
            print(f"leaderboard: {leaderboard_path}")
        return 0

    if args.command == "native":
        tlist = [1] if args.no_mt else (threads_list if "{threads}" in args.cmd else [1])
        entry = bench_native(
            root, args.name, args.corpus, args.cmd, tlist,
            category=args.category, note=args.note, timeout=args.timeout,
            feed_stdin=args.stdin,
        )
        upsert_entry(results, entry)
        write_outputs(results, results_path, leaderboard_path, handoff_dir)
        if as_json:
            print(json.dumps(entry, indent=2))
        else:
            st, mt = _st_mt(entry)
            print(f"{entry['name']} [{entry['corpus']}]: bytes={_fmt_int(st.get('bytes') if st else None)} "
                  f"ratio={_fmt_ratio(st.get('ratio') if st else None)} "
                  f"bits={_fmt_bits(st.get('bits_per_unit') if st else None)} "
                  f"enc={_fmt_mbs(st.get('enc_mb_s') if st else None)} MB/s "
                  f"dec={_fmt_mbs(st.get('dec_mb_s') if st else None)} MB/s "
                  f"rss={_fmt_rss(st.get('peak_rss_mib') if st else None)} "
                  f"roundtrip={_fmt_roundtrip(st)}")
            print(f"leaderboard: {leaderboard_path}")
        return 0

    if args.command == "scan":
        if args.no_mt:
            threads_list = [1]
        found = run_scan(root, results, args.scan_dir, threads_list, args.timeout, args.run)
        if args.run:
            write_outputs(results, results_path, leaderboard_path, handoff_dir)
        if as_json:
            print(json.dumps(found, indent=2))
        else:
            if not args.run:
                print(f"discovered {len(found)} bench candidate(s) in {args.scan_dir}:")
                for item in found:
                    if "error" in item:
                        print(f"  {item.get('name')}: ERROR {item['error']}")
                    elif item.get("manifest"):
                        print(f"  {item.get('name')} [{item.get('corpus')}] mode={item.get('mode')} (manifest)")
                    else:
                        print(f"  {item.get('name')} [{item.get('corpus') or '?'}] candidates={len(item.get('candidates', []))}")
                print("re-run with --run to execute")
            else:
                print(f"scanned {len(found)} candidate(s):")
                for e in found:
                    st, _ = _st_mt(e)
                    if st and st.get("bytes"):
                        print(f"  {e['name']} [{e['corpus']}]: bytes={_fmt_int(st['bytes'])} "
                              f"ratio={_fmt_ratio(st.get('ratio'))} enc={_fmt_mbs(st.get('enc_mb_s'))} MB/s "
                              f"dec={_fmt_mbs(st.get('dec_mb_s'))} MB/s roundtrip={_fmt_roundtrip(st)}")
                    else:
                        print(f"  {e['name']} [{e.get('corpus')}]: no metrics ({e.get('error', 'failed')})")
                print(f"leaderboard: {leaderboard_path}")
        return 0

    if args.command == "verify":
        entries = [e for e in results.get("entries", []) if e.get("category") in ("baseline", "specialized")]
        mismatches = verify_baseline_bytes(entries, require_all=True)
        if as_json:
            print(json.dumps({"mismatches": mismatches, "entries": entries}, indent=2))
        else:
            for line in _verification_lines(results):
                print(line)
            col = _columnar_lines(results)
            if col:
                print()
                for line in col:
                    print(line)
            if mismatches:
                print("VERIFY FAIL:")
                for m in mismatches:
                    print("  " + m)
            else:
                print("VERIFY PASS: all reference baseline bytes match")
        return 1 if mismatches else 0

    if args.command == "leaderboard":
        text = write_outputs(
            results, results_path, leaderboard_path, handoff_dir,
            write_handoff=not args.no_handoff,
        )
        if args.print_text:
            print(text)
        else:
            print(f"leaderboard: {leaderboard_path}")
            if not args.no_handoff:
                print(f"handoff: {handoff_dir / 'leaderboard.md'}")
        return 0

    parser.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main())
