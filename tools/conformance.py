#!/usr/bin/env python3
"""ONTZ codec conformance + leaderboard runner.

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
        {"kind": "signal"|"fastq"|"both", "bench": "bench/bench",
         "encode_args": ["encode"], "decode_args": ["decode"], "name": "..."}

The runner encodes the corpus in memory, decodes it, verifies byte-exact SHA-256,
measures bytes / bits-per-unit / enc+dec MB/s / peak RSS, and runs the edge-case
suite (empty input, 1 record, 1 sample/base, max int16, all-zero, N bases,
lowercase bases, CRLF, missing trailing newline, 1M-sample/base read).
"""

from __future__ import annotations

import argparse
import array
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

SCHEMA = 1
DEFAULT_OUT_DIR = Path.home() / ".capy/artifacts/captain-ontzip/handoffs/conformance"
DEFAULT_WORK_DIR = Path.home() / ".capy/work/conformance"
BLOOD_BIN = Path.home() / ".blood/bin"
SIGNAL_CORPUS = "corpora/signal_subset.ontr"
FASTQ_CORPUS = "corpora/gm24631_271.fastq.gz"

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
        env["PATH"] = f"{BLOOD_BIN}:{env.get('PATH', '')}"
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


def parse_fastq_stats(data: bytes) -> dict:
    lines = data.split(b"\n")
    if lines and lines[-1] == b"":
        lines.pop()
    n_records = 0
    n_bases = 0
    i = 0
    while i < len(lines):
        if i + 3 >= len(lines):
            raise ValueError(f"incomplete FASTQ record at line {i + 1}")
        hdr, seq, plus, qual = lines[i], lines[i + 1], lines[i + 2], lines[i + 3]
        if not hdr.startswith(b"@"):
            raise ValueError(f"record {n_records + 1}: header does not start with @")
        if not plus.startswith(b"+"):
            raise ValueError(f"record {n_records + 1}: plus line does not start with +")
        if len(seq) != len(qual):
            raise ValueError(f"record {n_records + 1}: seq/qual length mismatch")
        n_records += 1
        n_bases += len(seq)
        i += 4
    return {"n_records": n_records, "n_bases": n_bases}


def load_corpus(project: Path, kind: str) -> tuple[bytes, dict]:
    if kind == "signal":
        path = project / SIGNAL_CORPUS
        data = path.read_bytes()
        info = parse_ontr(data)
        info.update({
            "path": str(path),
            "raw_bytes": len(data),
            "sha256": sha256_hex(data),
        })
        return data, info
    if kind == "fastq":
        path = project / FASTQ_CORPUS
        p = subprocess.run(["gzip", "-dc", str(path)], capture_output=True)
        if p.returncode != 0:
            raise RuntimeError(f"gzip -dc failed: {p.stderr.decode(errors='replace')[:300]}")
        data = p.stdout
        info = parse_fastq_stats(data)
        info.update({
            "path": str(path),
            "raw_bytes": len(data),
            "sha256": sha256_hex(data),
        })
        return data, info
    raise ValueError(f"unknown kind {kind!r}")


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
        {"name": "very_long_read_1m", "data": fastq_record(b"r1", long_seq, long_qual),
         "allow_reject": False, "desc": "1 record, 1,048,576 bases"},
    ]
    return cases


def edge_cases_for(kind: str) -> list[dict]:
    return signal_edge_cases() if kind == "signal" else fastq_edge_cases()


# ---------------------------------------------------------------------------
# experiment discovery / adapters
# ---------------------------------------------------------------------------

def detect_kind(exp_dir: Path) -> str | None:
    name = exp_dir.name.lower()
    if "fastq" in name or name.startswith("fq") or "-fq" in name or name.endswith("fq"):
        return "fastq"
    if "signal" in name or name.startswith("sig") or "-sig" in name or name.endswith("sig"):
        return "signal"
    # fall back to source hints
    hints = {"signal": 0, "fastq": 0}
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
    if hints["signal"] > hints["fastq"]:
        return "signal"
    if hints["fastq"] > hints["signal"]:
        return "fastq"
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
        for line in text.splitlines():
            m = re.match(r"^\s*namespace\s+([A-Za-z_][A-Za-z0-9_.]*)", line)
            if m:
                ns = m.group(1)
                continue
            m = re.match(r"^\s*pub\s+fn\s+encode_into\s*\(", line)
            if m and ns and _fn_arity(line) == 2:
                encs.append({"ns": ns, "file": str(p), "rel": str(rel)})
            m = re.match(r"^\s*pub\s+fn\s+decode_into\s*\(", line)
            if m and ns and _fn_arity(line) == 3:
                decs.append({"ns": ns, "file": str(p), "rel": str(rel)})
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
            if "signal" in ns_l or "signal" in rel_l:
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
        if item.name in EXCLUDED_DIRS:
            continue
        if item.is_dir():
            if item.name in ("src", "ffi", "c", "include", "lib"):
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
    # strip caps restrictions and unloaded globs in the scratch copy
    text = re.sub(r"\n\s*caps\s*:\s*\[[^\]]*\]", "", text)
    text = re.sub(r"\n\s*unloaded\s*:\s*\[[^\]]*\]", "", text)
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
        {ENC_NS}.encode_into(input, mut out) catch {{
            _ => {{
                std.sys.Stdio.write_err_bytes("encode failed\\n")?
                return 1
            }}
        }}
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
        {DEC_NS}.decode_into(payload, raw_len, mut out) catch {{
            _ => {{
                std.sys.Stdio.write_err_bytes("decode failed\\n")?
                return 1
            }}
        }}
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
        code = HARNESS_TEMPLATE.format(
            ENC_NS=fns["encode"]["ns"], DEC_NS=fns["decode"]["ns"],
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
                 notes: str = "", label: str | None = None):
        self.exp_dir = exp_dir
        self.kind = kind
        self.bench = bench
        self.encode_args = encode_args
        self.decode_args = decode_args
        self.source = source
        self.name = name or exp_dir.name
        self.notes = notes
        self.label = label or (Path(str(bench)).name if source == "binary" else "blood-harness")

    def encode_cmd(self) -> list[str]:
        return [str(self.bench)] + list(self.encode_args)

    def decode_cmd(self) -> list[str]:
        return [str(self.bench)] + list(self.decode_args)

    def to_json(self) -> dict:
        return {
            "type": self.source,
            "label": self.label,
            "path": str(self.exp_dir),
            "bench": str(self.bench),
            "encode_args": self.encode_args,
            "decode_args": self.decode_args,
            "notes": self.notes,
        }


def probe_inputs(kind: str) -> list[bytes]:
    """Small valid inputs of increasing realism for protocol probing."""
    if kind == "signal":
        return [
            ontr_build([_i16_bytes([100, 101, 99, 100])]),
            ontr_build([_i16_bytes([(i * 7) % 200 - 100 for i in range(64)])]),
            ontr_build([_i16_bytes([(i * 13) % 400 - 200 for i in range(1024)])]),
        ]
    realistic_hdr = (
        b"1f1fbda5-083f-448a-bb26-8cb2b54cf5c7 runid=ead1d58e0a7e595450e7473c2050bae604c8b722"
        b" sampleid=no_sample read=7117 ch=1688 start_time=2021-07-28T18:21:20Z"
    )
    return [
        fastq_record(b"probe", b"ACGT", b"IIII"),
        fastq_record(b"probe", b"ACGT" * 16, b"I" * 64),
        fastq_record(realistic_hdr, b"ACGT" * 16, b"I" * 64),
        fastq_record(realistic_hdr, b"ACGT" * 256, b"I" * 1024),
    ]


def probe_protocol(adapter: Adapter, timeout: float = 30.0) -> tuple[bool, str]:
    """Verify encode/decode round-trips a small valid input.

    Tries inputs of increasing size/realism so a codec bug on tiny or minimal
    headers does not hide the rest of the conformance run (the edge-case suite
    reports those separately).
    """
    first_error = None
    for probe in probe_inputs(adapter.kind):
        e = run_child(adapter.encode_cmd(), probe, timeout=timeout)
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
        d = run_child(adapter.decode_cmd(), e.stdout, timeout=timeout)
        if d.returncode != 0:
            if first_error is None:
                first_error = (
                    f"probe decode exit {d.returncode}"
                    + (" (timeout)" if d.timed_out else "")
                    + f": {d.stderr.decode(errors='replace').strip()[:300]}"
                )
            continue
        if d.stdout != probe:
            if first_error is None:
                first_error = f"probe round-trip mismatch ({len(d.stdout)} vs {len(probe)} bytes)"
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
        kind = item.get("kind") or item.get("corpus") or base_kind
        label = item.get("label") or item.get("name")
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
            })
    return specs


def _resolve_spec(exp_dir: Path, spec: dict, candidates: list, source: str,
                  notes: str, timeout: float) -> tuple[list[Adapter], dict | None]:
    kind = spec.get("kind") or "signal"
    kinds = ["signal", "fastq"] if kind == "both" else [kind]
    for k in kinds:
        if k not in ("signal", "fastq"):
            return [], {"kind": str(kind), "bench": str(candidates[0]) if candidates else "",
                        "tried": [str(c) for c in candidates], "error": f"invalid kind {k!r}"}
    enc_args = spec.get("encode_args") or ["encode"]
    dec_args = spec.get("decode_args") or ["decode"]
    if not isinstance(enc_args, list) or not isinstance(dec_args, list):
        return [], {"kind": kind, "bench": str(candidates[0]) if candidates else "",
                    "tried": [str(c) for c in candidates],
                    "error": "manifest encode_args/decode_args must be lists"}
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
                ad = Adapter(exp_dir, k, bench, enc_a, dec_a, source,
                             name=exp_dir.name, notes=notes, label=spec.get("label"))
                ok, why = probe_protocol(ad, timeout=min(timeout, 60.0))
                if not ok:
                    ok_all = False
                    if first_error is None:
                        first_error = f"protocol probe failed for {Path(str(bench)).name} ({k}): {why}"
                        first_cmd = [str(bench)] + list(enc_a)
                    break
                adapters.append(ad)
            if ok_all:
                return adapters, None
    return [], {
        "kind": kind,
        "bench": str(candidates[0]) if candidates else "",
        "tried": [str(c) for c in candidates],
        "cmd": first_cmd,
        "error": first_error or "protocol probe failed",
    }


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
        return [], "unknown kind (name has no sig/fq hint; add conformance.json or --kind)", None
    if base_kind not in ("signal", "fastq", "both"):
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
            bench, note = build_blood_harness(exp_dir, work_dir, timeout=min(timeout, 300.0))
            if bench is None:
                return [], f"blood harness: {note}", None
            default_source = "blood-harness"
            default_notes = note
            default_candidates = [bench]
        else:
            return [], "no bench binary and no Blood encode_into/decode_into", None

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
        ads, pf = _resolve_spec(exp_dir, spec, candidates, source, notes, timeout)
        if pf and probe_fail is None:
            probe_fail = pf
        adapters.extend(ads)
    if adapters:
        return adapters, None, None
    # A bench binary that does not speak stdio-v1 may still sit beside a Blood
    # package exposing encode_into/decode_into; try the generated harness.
    if default_source != "blood-harness" and (exp_dir / "package.blood").is_file() and find_codec_functions(exp_dir):
        bench, note = build_blood_harness(exp_dir, work_dir, timeout=min(timeout, 300.0))
        if bench is not None:
            harness_spec = {"kind": base_kind, "label": None, "encode_args": ["encode"],
                            "decode_args": ["decode"], "explicit_args": False}
            ads, pf2 = _resolve_spec(exp_dir, harness_spec, [bench], "blood-harness", note, timeout)
            if ads:
                return ads, None, None
            if pf2 and probe_fail is None:
                probe_fail = pf2
    return [], None, probe_fail or {
        "kind": base_kind, "bench": str(default_candidates[0]) if default_candidates else "",
        "tried": [str(c) for c in default_candidates], "error": "protocol probe failed",
    }


def is_codec_candidate(exp_dir: Path) -> bool:
    name = exp_dir.name.lower()
    if "sig" in name or "fq" in name or "fastq" in name or "signal" in name:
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

def run_edge_cases(adapter: Adapter, timeout: float) -> list[dict]:
    results = []
    for case in edge_cases_for(adapter.kind):
        name = case["name"]
        data = case["data"]
        allow_reject = case["allow_reject"]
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
        e = run_child(adapter.encode_cmd(), data, timeout=timeout)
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
        d = run_child(adapter.decode_cmd(), comp, timeout=timeout)
        entry["dec_seconds"] = round(d.seconds, 6)
        if d.returncode != 0:
            entry["detail"] = (
                f"decode exit {d.returncode}"
                + (" (timeout)" if d.timed_out else "")
                + (f" (signal {-d.returncode})" if d.returncode < 0 else "")
                + f": {d.stderr.decode(errors='replace').strip()[:200]}"
            )
            results.append(entry)
            continue
        if d.stdout != data:
            entry["detail"] = (
                f"round-trip mismatch: decoded {len(d.stdout)} bytes, expected {len(data)}; "
                f"sha256 {sha256_hex(d.stdout)[:16]} vs {sha256_hex(data)[:16]}"
            )
            results.append(entry)
            continue
        entry["status"] = "pass"
        entry["mode"] = "roundtrip"
        results.append(entry)
    return results


def test_adapter(adapter: Adapter, project: Path, corpus_cache: dict, timeout: float,
                 repeat: int, run_edges: bool, run_corpus: bool) -> dict:
    entry = {
        "experiment": adapter.name,
        "kind": adapter.kind,
        "adapter": adapter.to_json(),
        "status": "error",
        "error": None,
        "corpus": None,
        "edge_cases": [],
        "tested_at": now_iso(),
    }
    if run_corpus:
        try:
            if adapter.kind not in corpus_cache:
                corpus_cache[adapter.kind] = load_corpus(project, adapter.kind)
            raw, info = corpus_cache[adapter.kind]
        except Exception as e:  # noqa: BLE001
            entry["error"] = f"corpus load failed: {type(e).__name__}: {e}"
            return entry
        raw_sha = info["sha256"]
        enc_runs = []
        dec_runs = []
        comp = None
        decoded = None
        for _ in range(max(1, repeat)):
            e = run_child(adapter.encode_cmd(), raw, timeout=timeout)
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
            d = run_child(adapter.decode_cmd(), comp, timeout=timeout)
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
            raw_bytes = len(raw)
            comp_bytes = len(comp)
            if adapter.kind == "signal":
                units = info["n_samples"]
                unit_name = "sample"
            else:
                units = info["n_bases"]
                unit_name = "base"
            bits_per_unit = (comp_bytes * 8.0 / units) if units else None
            corpus = {
                "raw_bytes": raw_bytes,
                "comp_bytes": comp_bytes,
                "ratio": (raw_bytes / comp_bytes) if comp_bytes else None,
                "units": units,
                "unit_name": unit_name,
                "bits_per_unit": bits_per_unit,
                "bytes_per_unit": (comp_bytes / units) if units else None,
                "sha256_raw": raw_sha,
                "sha256_decoded": dec_sha,
                "byte_exact": byte_exact,
                "roundtrip_ok": byte_exact and raw_sha == dec_sha,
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
            entry["corpus"] = corpus
            if not byte_exact:
                entry["error"] = (
                    f"corpus round-trip mismatch: decoded {len(decoded)} bytes, expected {raw_bytes}; "
                    f"sha256 {dec_sha} vs {raw_sha}"
                )
    if run_edges:
        entry["edge_cases"] = run_edge_cases(adapter, timeout)

    edges_ok = all(c["status"] == "pass" for c in entry["edge_cases"]) if run_edges else True
    corpus_ok = True
    if run_corpus:
        corpus_ok = entry["corpus"] is not None and entry["corpus"].get("roundtrip_ok", False)
    if entry["error"] is None and corpus_ok and edges_ok:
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
    return entry


# ---------------------------------------------------------------------------
# leaderboard rendering
# ---------------------------------------------------------------------------

def _bits_base_from_bytes(n: int, n_bases: int) -> float:
    return n * 8.0 / n_bases


def render_leaderboard(results: dict, out_dir: Path) -> str:
    corpora = results.get("corpora", {})
    sig_corpus = corpora.get("signal")
    fq_corpus = corpora.get("fastq")
    entries = []
    for exp in results.get("experiments", {}).values():
        entries.extend(exp.get("entries", []))

    lines: list[str] = []
    lines.append("# ONTZ codec conformance leaderboard")
    lines.append("")
    lines.append(f"Generated: {results.get('updated_at', now_iso())}  ")
    lines.append(f"Host: macOS arm64 (Apple M4 Pro), Blood v0.0.23  ")
    lines.append("Runner: `tools/conformance.sh` (`tools/conformance.py`) — stdio-v1 bench protocol  ")
    lines.append("")
    lines.append("## Method")
    lines.append("")
    lines.append("- Corpus is loaded in memory (signal: `corpora/signal_subset.ontr`; FASTQ: `gzip -dc corpora/gm24631_271.fastq.gz`), piped to the codec's `encode` and `decode` over stdin/stdout. No decompressed corpus is written to disk.")
    lines.append("- `MB/s = raw input bytes / seconds` (single process). `*` = codec-only time reported by the bench binary on stderr (`ontz-bench encode_ns=<u64>` / `decode_ns=<u64>`, measured around `encode_into`/`decode_into`); unmarked = end-to-end wall time including pipe I/O. Peak RSS is the child's `ru_maxrss` from `wait4` (max of encode and decode).")
    lines.append("- Round-trip = decoded bytes are byte-identical to raw and SHA-256 matches.")
    lines.append("- Edge cases (signal): empty input, empty ONTR, 0-sample record, 1 record, 1 sample, max int16, all-zero signal, multi-record, 1M-sample read. (FASTQ): empty input, 1 record, 1 base, N bases, lowercase bases, CRLF, missing trailing newline, plus-line id, quality starting with @/+, header with description, multi-record, 1M-base read. `empty_input` (and `zero_sample_record`) pass on either byte-exact round-trip or a clean rejection (no signal/trap).")
    lines.append("")
    if sig_corpus:
        lines.append(f"Signal corpus: {sig_corpus['raw_bytes']:,} B, {sig_corpus['n_reads']} reads, {sig_corpus['n_samples']:,} samples, sha256 `{sig_corpus['sha256'][:16]}…`  ")
    if fq_corpus:
        lines.append(f"FASTQ corpus: {fq_corpus['raw_bytes']:,} B, {fq_corpus['n_records']:,} records, {fq_corpus['n_bases']:,} bases, sha256 `{fq_corpus['sha256'][:16]}…`  ")
    lines.append("")

    def table_for(kind: str, unit_label: str, baselines: list[dict], corpus_info: dict | None):
        rows = [e for e in entries if e.get("kind") == kind]
        passed = [e for e in rows if e.get("status") == "pass"]
        failed = [e for e in rows if e.get("status") != "pass"]
        passed.sort(key=lambda e: ((e.get("corpus") or {}).get("bits_per_unit") or 1e9, e["experiment"]))
        failed.sort(key=lambda e: e["experiment"])
        lines.append(f"## {kind.upper()} codecs")
        lines.append("")
        if not rows:
            lines.append("_No codecs tested yet._")
            lines.append("")
            return
        hdr = (
            f"| Rank | Experiment | Codec | Compressed B | Ratio | {unit_label} | "
            "Enc MB/s | Dec MB/s | Peak RSS | Round-trip | Edge cases | Status |"
        )
        sep = "|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|---|"
        lines.append(hdr)
        lines.append(sep)
        # baselines first
        if corpus_info:
            units = corpus_info.get("n_samples") if kind == "signal" else corpus_info.get("n_bases")
            raw = corpus_info.get("raw_bytes")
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
                    ratio = raw / b["bytes"] if raw else None
                    lines.append(
                        f"| — | _baseline_ | {b['name']} | {b['bytes']:,} | {fmt(ratio, 2)}x | "
                        f"{fmt(bits, 3)} | — | — | — | — | — | baseline |"
                    )
        rank = 0
        for e in passed:
            rank += 1
            c = e.get("corpus") or {}
            edges = e.get("edge_cases", [])
            if edges:
                n_ok = sum(1 for x in edges if x["status"] == "pass")
                edge_s = f"{n_ok}/{len(edges)}"
            else:
                edge_s = "skipped"
            codec = e.get("adapter", {}).get("label") or e.get("adapter", {}).get("type", "?")
            enc_mark = "*" if c.get("enc_timing") == "internal" else ""
            dec_mark = "*" if c.get("dec_timing") == "internal" else ""
            comp_s = f"{c['comp_bytes']:,}" if c.get("comp_bytes") is not None else "—"
            ratio_s = f"{fmt(c.get('ratio'), 2)}x" if c.get("ratio") else "—"
            bits_s = fmt(c.get("bits_per_unit"), 3) if c.get("bits_per_unit") is not None else "—"
            rt_s = ("PASS" if c.get("roundtrip_ok") else "FAIL") if c else "—"
            lines.append(
                f"| {rank} | {e['experiment']} | {codec} | {comp_s} | "
                f"{ratio_s} | {bits_s} | "
                f"{fmt(c.get('enc_mb_s'), 1)}{enc_mark} | {fmt(c.get('dec_mb_s'), 1)}{dec_mark} | "
                f"{human_bytes(c.get('peak_rss_bytes')) if c.get('peak_rss_bytes') else '—'} | "
                f"{rt_s} | {edge_s} | PASS |"
            )
        for e in failed:
            c = e.get("corpus") or {}
            edges = e.get("edge_cases", [])
            if edges:
                n_ok = sum(1 for x in edges if x["status"] == "pass")
                edge_s = f"{n_ok}/{len(edges)}"
            else:
                edge_s = "skipped"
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

    table_for("signal", "bits/sample", SIGNAL_BASELINES, sig_corpus)
    table_for("fastq", "bits/base", FASTQ_BASELINES, fq_corpus)

    # Edge case matrix
    lines.append("## Edge-case matrix")
    lines.append("")
    if entries:
        case_names: list[str] = []
        for e in entries:
            for c in e.get("edge_cases", []):
                if c["name"] not in case_names:
                    case_names.append(c["name"])
        if case_names:
            lines.append("| Experiment | Kind | " + " | ".join(case_names) + " |")
            lines.append("|---|---|" + "|".join(["---"] * len(case_names)) + "|")
            for e in sorted(entries, key=lambda x: (x.get("kind", ""), x["experiment"])):
                by_name = {c["name"]: c for c in e.get("edge_cases", [])}
                cells = []
                for cn in case_names:
                    c = by_name.get(cn)
                    if c is None:
                        cells.append("—")
                    elif c["status"] == "pass":
                        cells.append("PASS" if c.get("mode") == "roundtrip" else "PASS(reject)")
                    else:
                        cells.append("FAIL")
                lines.append(f"| {e['experiment']} | {e.get('kind', '?')} | " + " | ".join(cells) + " |")
            lines.append("")
        else:
            lines.append("_No edge-case results yet._")
            lines.append("")
    else:
        lines.append("_No codecs tested yet._")
        lines.append("")

    # Failures and repro
    lines.append("## Failures and repro commands")
    lines.append("")
    any_fail = False
    for e in sorted(entries, key=lambda x: (x.get("kind", ""), x["experiment"])):
        if e.get("status") == "pass":
            continue
        any_fail = True
        ad = e.get("adapter", {})
        bench = ad.get("bench", "?")
        enc_args = " ".join(ad.get("encode_args", ["encode"]))
        dec_args = " ".join(ad.get("decode_args", ["decode"]))
        lines.append(f"### {e['experiment']} ({e.get('kind', '?')}) — {e.get('status', '?')}")
        lines.append("")
        if e.get("error"):
            lines.append(f"- Error: {e['error']}")
        for c in e.get("edge_cases", []):
            if c["status"] != "pass":
                lines.append(f"- Edge case `{c['name']}`: {c.get('detail', 'failed')}")
        lines.append("")
        lines.append("```sh")
        if e.get("kind") == "signal":
            lines.append(f"# corpus round-trip")
            lines.append(f"{bench} {enc_args} < corpora/signal_subset.ontr > /tmp/ontz.comp && {bench} {dec_args} < /tmp/ontz.comp | shasum -a 256")
            lines.append(f"shasum -a 256 corpora/signal_subset.ontr")
        else:
            lines.append(f"# corpus round-trip")
            lines.append(f"gzip -dc corpora/gm24631_271.fastq.gz | {bench} {enc_args} > /tmp/ontz.comp && {bench} {dec_args} < /tmp/ontz.comp | shasum -a 256")
            lines.append(f"gzip -dc corpora/gm24631_271.fastq.gz | shasum -a 256")
        exp_path = ad.get("path", "")
        if e["experiment"].startswith("integrated"):
            exp_arg = e["experiment"]
        else:
            try:
                rel = str(Path(exp_path).resolve().relative_to((Path(results.get("project", ".")) / "experiments").resolve()))
                exp_arg = rel
            except (ValueError, OSError):
                exp_arg = exp_path or e["experiment"]
        lines.append(f"# full conformance for this experiment")
        lines.append(f"tools/conformance.sh --experiment {exp_arg}")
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
            project = Path(results.get("project", "."))
            shown = []
            for i, tok in enumerate(cmd):
                if i == 0:
                    try:
                        tok = "./" + str(Path(tok).resolve().relative_to(project.resolve()))
                    except (ValueError, OSError):
                        pass
                shown.append(tok)
            if pf.get("kind") == "fastq":
                lines.append(f"gzip -dc corpora/gm24631_271.fastq.gz | {' '.join(shown)} > /dev/null")
            else:
                lines.append(f"{' '.join(shown)} < corpora/signal_subset.ontr > /dev/null")
        lines.append(f"tools/conformance.sh --experiment {name} --list")
        if not cmd:
            lines.append(f"# bench must implement: <bench> encode / <bench> decode over stdin/stdout (stdio-v1)")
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
    lines.append("- `bits/sample = compressed_bytes * 8 / 69,097,518`; `bits/base = compressed_bytes * 8 / 123,012,560`.")
    lines.append("- Baseline numbers are from `docs/BENCHMARKS.md` (same host).")
    lines.append("- Full structured results: `results.json` in this directory.")
    lines.append("")
    return "\n".join(lines)


# ---------------------------------------------------------------------------
# main
# ---------------------------------------------------------------------------

def discover_integrated(project: Path, work_dir: Path, timeout: float,
                        kind_filter: str | None = None) -> list[tuple[str, Path, list[Adapter], str | None, dict | None]]:
    """Integrated root src/signal, src/fastq modules and build/ontzip CLI."""
    out: list[tuple[str, Path, list[Adapter], str | None, dict | None]] = []
    kinds = ["signal", "fastq"]
    if kind_filter in ("signal", "fastq"):
        kinds = [kind_filter]
    pairs = find_codec_pairs(project)
    for kind in kinds:
        name = f"integrated-{kind}"
        src_file = project / "src" / kind / "codec.blood"
        if not src_file.is_file():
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
        bench, note = build_blood_harness(project, work_dir / "integrated", timeout=min(timeout, 300.0),
                                          fns=pair, name=name)
        if bench is None:
            out.append((name, project, [], f"blood harness: {note}", None))
            continue
        ad = Adapter(project, kind, bench, ["encode"], ["decode"], "blood-harness",
                     name=name, label=f"src/{kind}", notes=note)
        ok, why = probe_protocol(ad, timeout=min(timeout, 60.0))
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
        for kind in kinds:
            if kind == "fastq" and not (project / "src" / "fastq" / "codec.blood").is_file():
                continue
            codec_arg = "signal-scm" if kind == "signal" else kind
            for t in (1, 4):
                name = f"integrated-cli-{kind}-{t}t"
                ad = Adapter(project, kind, cli,
                             ["enc", "--codec", codec_arg, "--threads", str(t)],
                             ["dec", "--threads", str(t)], "binary",
                             name=name, label=f"ontzip-cli {codec_arg} {t}t",
                             notes=f"build/ontzip container, --codec {codec_arg}, --threads {t}")
                ok, why = probe_protocol(ad, timeout=min(timeout, 60.0))
                if not ok:
                    out.append((name, project, [], None, {
                        "kind": kind, "bench": str(cli), "tried": [str(cli)],
                        "cmd": [str(cli)] + list(ad.encode_args),
                        "error": f"protocol probe failed: {why}",
                    }))
                else:
                    out.append((name, project, [ad], None, None))
        if "signal" in kinds:
            for mode in ("signal-edge", "signal-fast", "signal-levels", "signal-rice",
                         "signal-speed", "signal-speed-rice"):
                name = f"integrated-cli-{mode}-4t"
                ad = Adapter(project, "signal", cli,
                             ["enc", "--codec", mode, "--threads", "4"],
                             ["dec", "--threads", "4"], "binary",
                             name=name, label=f"ontzip-cli {mode} 4t",
                             notes=f"build/ontzip container, --codec {mode}, --threads 4")
                ok, why = probe_protocol(ad, timeout=min(timeout, 60.0))
                if not ok:
                    out.append((name, project, [], None, {
                        "kind": "signal", "bench": str(cli), "tried": [str(cli)],
                        "cmd": [str(cli)] + list(ad.encode_args),
                        "error": f"protocol probe failed: {why}",
                    }))
                else:
                    out.append((name, project, [ad], None, None))
        if "fastq" in kinds and (project / "src" / "fastq" / "codec.blood").is_file():
            for bs, t in (("32M", 1), ("32M", 4), ("16M", 4), ("64M", 4)):
                name = f"integrated-cli-fastq-{t}t-{bs.lower()}"
                ad = Adapter(project, "fastq", cli,
                             ["enc", "--codec", "fastq", "--block-size", bs, "--threads", str(t)],
                             ["dec", "--threads", str(t)], "binary",
                             name=name, label=f"ontzip-cli fastq {bs} {t}t",
                             notes=f"build/ontzip container, --block-size {bs}, --threads {t}")
                ok, why = probe_protocol(ad, timeout=min(timeout, 60.0))
                if not ok:
                    out.append((name, project, [], None, {
                        "kind": "fastq", "bench": str(cli), "tried": [str(cli)],
                        "cmd": [str(cli)] + list(ad.encode_args),
                        "error": f"protocol probe failed: {why}",
                    }))
                else:
                    out.append((name, project, [ad], None, None))
        name = "integrated-cli-auto-4t"
        ads: list[Adapter] = []
        pf = None
        for kind in kinds:
            if kind == "fastq" and not (project / "src" / "fastq" / "codec.blood").is_file():
                continue
            ad = Adapter(project, kind, cli,
                         ["enc", "--codec", "auto", "--threads", "4"],
                         ["dec", "--threads", "4"], "binary",
                         name=name, label="ontzip-cli auto 4t",
                         notes="build/ontzip container, --codec auto, --threads 4")
            ok, why = probe_protocol(ad, timeout=min(timeout, 60.0))
            if ok:
                ads.append(ad)
            elif pf is None:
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
    ap.add_argument("--kind", choices=["signal", "fastq", "both"], default=None)
    ap.add_argument("--bench", default=None, help="explicit bench binary for a single experiment")
    ap.add_argument("--no-edge", action="store_true", help="skip edge cases")
    ap.add_argument("--no-corpus", action="store_true", help="skip corpus run (edge cases only)")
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
        integrated = discover_integrated(project, work_dir, args.timeout, args.kind)
        if integrated_specs:
            for entry in integrated:
                if entry[0] in integrated_specs or "integrated" in integrated_specs:
                    resolved.append(entry)
        else:
            resolved.extend(integrated)

    if args.list:
        for key, d, adapters, skip, probe_fail in resolved:
            if probe_fail:
                print(f"{key}: PROBE FAIL ({probe_fail['error']})")
            elif skip:
                print(f"{key}: SKIP ({skip})")
            else:
                for ad in adapters:
                    print(f"{key}: {ad.kind} via {ad.source} {ad.bench} "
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
            if not args.quiet:
                print(f"[run ] {key} ({ad.kind}) via {ad.source}: {ad.bench} {' '.join(ad.encode_args)}", flush=True)
            entry = test_adapter(ad, project, corpus_cache, args.timeout, args.repeat,
                                 not args.no_edge, not args.no_corpus)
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

    # 1. corpus parsing sanity
    try:
        raw, info = load_corpus(project, "signal")
        assert info["n_reads"] == 242, info
        assert info["n_samples"] == 69_097_518, info
        assert info["raw_bytes"] == 138_208_120, info
        print(f"[ok] signal corpus: {info['n_reads']} reads, {info['n_samples']:,} samples, {info['raw_bytes']:,} B")
    except Exception as e:  # noqa: BLE001
        failures.append(f"signal corpus: {e}")
        print(f"[FAIL] signal corpus: {e}")
    try:
        raw, info = load_corpus(project, "fastq")
        assert info["n_records"] == 3_886, info
        assert info["n_bases"] == 123_012_560, info
        assert info["raw_bytes"] == 246_637_171, info
        print(f"[ok] fastq corpus: {info['n_records']} records, {info['n_bases']:,} bases, {info['raw_bytes']:,} B")
    except Exception as e:  # noqa: BLE001
        failures.append(f"fastq corpus: {e}")
        print(f"[FAIL] fastq corpus: {e}")

    # 2. edge case generation sanity
    try:
        for kind in ("signal", "fastq"):
            cases = edge_cases_for(kind)
            names = [c["name"] for c in cases]
            for required in ("empty_input", "one_record", "very_long_read_1m"):
                assert required in names, (kind, names)
            for c in cases:
                if kind == "signal" and c["data"]:
                    parse_ontr(c["data"])
                if kind == "fastq" and c["data"]:
                    parse_fastq_stats(c["data"])
        print("[ok] edge cases parse cleanly for both kinds")
    except Exception as e:  # noqa: BLE001
        failures.append(f"edge cases: {e}")
        print(f"[FAIL] edge cases: {e}")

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

    if failures:
        print(f"\nSELFTEST FAILED ({len(failures)}):")
        for f in failures:
            print(f"  - {f}")
        return 1
    print("\nSELFTEST PASSED")
    return 0


if __name__ == "__main__":
    sys.exit(main())
