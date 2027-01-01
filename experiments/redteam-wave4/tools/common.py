#!/usr/bin/env python3
"""Shared helpers for the Wave 4 red-team harness."""
import hashlib
import json
import os
import re
import resource
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
PKG = os.path.dirname(HERE)
ROOT = os.path.normpath(os.path.join(PKG, "..", ".."))
DEFAULT_BIN = os.path.join(ROOT, "build", "ontzip")
BLOOD_BIN = os.path.join(PKG, "build", "redteam-wave4")
REGISTRY_PATH = os.path.join(PKG, "spec", "registry.json")
GOLDEN_DIR = os.path.join(PKG, "golden")

import formats

TRAP_MARKERS = [
    "blood trap", "blood failure: trap", "Segmentation fault", "Bus error",
    "Illegal instruction", "Trace/BPT trap", "Abort trap", "panic:",
    "fatal error:", "stack overflow", "AddressSanitizer", "UndefinedBehaviorSanitizer",
]

SERIOUS = ("trap", "crash", "timeout", "silent_corruption", "wrong_roundtrip",
           "spec_mismatch", "determinism_mismatch", "rss_exceeded", "unexpected_accept")


def sha256(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()


def load_registry() -> dict:
    with open(REGISTRY_PATH) as f:
        return json.load(f)


def run_cmd(cmd, stdin_data=None, timeout=30.0, cwd=None, measure_rss=False, env=None):
    """Run a command; return dict(rc, stdout, stderr, timed_out, signal, rss_bytes)."""
    rss_bytes = None
    if measure_rss:
        time_bin = "/usr/bin/time" if os.path.exists("/usr/bin/time") else None
        if time_bin:
            if sys.platform == "darwin":
                cmd = [time_bin, "-l"] + list(cmd)
            else:
                cmd = [time_bin, "-v"] + list(cmd)
    t0 = time.monotonic()
    try:
        p = subprocess.run(cmd, input=stdin_data, capture_output=True, timeout=timeout, cwd=cwd,
                           env=(dict(os.environ, **env) if env else None))
        rc, out, err, timed_out = p.returncode, p.stdout, p.stderr, False
    except subprocess.TimeoutExpired as e:
        rc, out, err, timed_out = None, e.stdout or b"", e.stderr or b"", True
    elapsed = time.monotonic() - t0
    if measure_rss:
        text = err.decode("utf-8", "replace")
        m = re.search(r"(\d+)\s+maximum resident set size", text)
        if m:
            rss_bytes = int(m.group(1))
        else:
            m = re.search(r"Maximum resident set size \(kbytes\):\s*(\d+)", text)
            if m:
                rss_bytes = int(m.group(1)) * 1024
    sig = None
    if rc is not None and rc < 0:
        sig = -rc
    return dict(rc=rc, stdout=out, stderr=err, timed_out=timed_out, signal=sig,
                elapsed=elapsed, rss_bytes=rss_bytes)


def classify(r):
    """Return (verdict, detail)."""
    if r["timed_out"]:
        return "timeout", "exceeded timeout"
    if r["signal"] is not None:
        return "crash", f"killed by signal {r['signal']}"
    err = r["stderr"].decode("utf-8", "replace")
    out = r["stdout"].decode("utf-8", "replace")
    both = err + "\n" + out
    for m in TRAP_MARKERS:
        if m in both:
            return "trap", f"marker {m!r}: {both.strip()[:300]}"
    if r["rc"] == 101:
        return "trap", f"exit 101: {both.strip()[:300]}"
    if r["rc"] == 0:
        return "ok", ""
    return "clean_fail", f"rc={r['rc']} stderr={err.strip()[:200]}"


class Sink:
    """Collects test records and prints a compact summary."""

    def __init__(self, verbose=False):
        self.records = []
        self.verbose = verbose

    def add(self, suite, case, step, verdict, detail="", **extra):
        rec = dict(suite=suite, case=case, step=step, verdict=verdict, detail=detail)
        rec.update(extra)
        self.records.append(rec)
        if self.verbose or verdict not in ("ok", "clean_fail", "accepted_invalid", "skipped"):
            print(f"[{verdict}] {suite}/{case} :: {step} :: {detail[:220]}")
        return rec

    def counts(self):
        c = {}
        for r in self.records:
            c[r["verdict"]] = c.get(r["verdict"], 0) + 1
        return dict(sorted(c.items()))

    def serious(self):
        return [r for r in self.records if r["verdict"] in SERIOUS]

    def summary(self):
        return dict(counts=self.counts(), serious=len(self.serious()),
                    total=len(self.records))


class Cli:
    """Thin wrapper around the ontzip binary with codec/flag probing."""

    def __init__(self, bin_path=DEFAULT_BIN, timeout=30.0):
        self.bin = bin_path
        self.timeout = timeout
        self._codec_cache = {}
        self._flag_cache = {}
        self._help = None

    def run(self, args, stdin_data=None, timeout=None, measure_rss=False, env=None):
        return run_cmd([self.bin] + list(args), stdin_data=stdin_data,
                       timeout=timeout or self.timeout, measure_rss=measure_rss, env=env)

    def help_text(self):
        if self._help is None:
            r = run_cmd([self.bin], timeout=5)
            self._help = (r["stdout"] + r["stderr"]).decode("utf-8", "replace")
        return self._help

    def codec_supported(self, alias: str) -> bool:
        if alias in self._codec_cache:
            return self._codec_cache[alias]
        r = self.run(["enc", "--codec", alias, "-", "-"], stdin_data=b"", timeout=10)
        err = r["stderr"].decode("utf-8", "replace")
        ok = "unknown codec" not in err and not (r["rc"] == 2 and "unknown option" in err)
        self._codec_cache[alias] = ok
        return ok

    def flag_supported(self, flag: str) -> bool:
        if flag in self._flag_cache:
            return self._flag_cache[flag]
        r = self.run(["enc", "--codec", "store", flag, "-", "-"], stdin_data=b"", timeout=10)
        err = r["stderr"].decode("utf-8", "replace")
        ok = "unknown option" not in err and "unknown flag" not in err and r["rc"] != 2
        self._flag_cache[flag] = ok
        return ok

    def subcommand_supported(self, sub: str) -> bool:
        r = self.run([sub, "--help"], timeout=5)
        err = r["stderr"].decode("utf-8", "replace")
        return "unknown command" not in err and "unknown subcommand" not in err


def discover_codecs(cli: Cli, registry: dict):
    """Return list of dicts: {entry, alias, supported} for every registry codec alias."""
    out = []
    for entry in registry["codecs"]:
        for alias in entry["cli"]:
            out.append(dict(entry=entry, alias=alias, supported=cli.codec_supported(alias)))
    return out


def discover_formats(cli: Cli, registry: dict):
    """Return list of dicts: {entry, alias, supported} for every planned format codec."""
    out = []
    for entry in registry["formats"]:
        for alias in entry["cli"]:
            out.append(dict(entry=entry, alias=alias, supported=cli.codec_supported(alias)))
    return out


def tmpdir(prefix="rt4-"):
    return tempfile.mkdtemp(prefix=prefix)


def cleanup(path):
    shutil.rmtree(path, ignore_errors=True)


def write_json(path, obj):
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path, "w") as f:
        json.dump(obj, f, indent=1)


def read_file(path):
    with open(path, "rb") as f:
        return f.read()


def normalize_sam(sam: bytes) -> bytes:
    """Strip MD/NM/RG optional tags so CRAM regenerated tags compare equal."""
    out = []
    for line in sam.splitlines():
        if line.startswith(b"@"):
            out.append(line)
            continue
        fields = line.split(b"\t")
        kept = [f for f in fields if not (len(f) >= 3 and f[:2] in (b"MD", b"NM", b"RG") and f[2:3] == b":")]
        out.append(b"\t".join(kept))
    return b"\n".join(out) + (b"\n" if out else b"")


def entry_kind(entry: dict) -> str:
    return entry.get("input_format") or entry.get("kind") or "raw"


def entry_variants(entry: dict) -> list[dict]:
    return list(entry.get("variants") or [])


def entry_model(entry: dict):
    m = entry.get("model")
    if m and not os.path.isabs(m):
        m = os.path.join(ROOT, m)
    return m


def encode_entry(cli, alias, entry, data, tmpdir, block_size="1024", threads=None,
                 timeout=120, extra_args=None, measure_rss=False):
    """Encode data with codec alias honoring file_input/model/ref metadata.
    Returns (container_bytes, err, meta)."""
    extra = list(extra_args or [])
    if threads is not None:
        extra += ["--threads", str(threads)]
    model = entry_model(entry)
    if model:
        extra += ["--model", model]
    ref_path = None
    if entry.get("ref") == "fasta":
        ref_path = os.path.join(tmpdir, "ref.fa")
        if not os.path.exists(ref_path):
            write_file(ref_path, formats.bam_ref_fasta(1000))
        extra += ["--ref", ref_path]
    if entry.get("file_input") or entry.get("ref"):
        inp = os.path.join(tmpdir, "in_" + alias.replace("-", "_") + ".bin")
        out = os.path.join(tmpdir, "out_" + alias.replace("-", "_") + ".ontz")
        write_file(inp, data)
        r = cli.run(["enc", "--codec", alias, "--block-size", str(block_size)] + extra + [inp, out],
                    timeout=timeout, measure_rss=measure_rss)
        v, d = classify(r)
        if v != "ok":
            return None, f"enc {v}: {d}", dict(ref_path=ref_path, input_path=inp, result=r)
        return read_file(out), None, dict(ref_path=ref_path, input_path=inp, result=r)
    r = cli.run(["enc", "--codec", alias, "--block-size", str(block_size)] + extra + ["-", "-"],
                stdin_data=data, timeout=timeout, measure_rss=measure_rss)
    v, d = classify(r)
    if v != "ok":
        return None, f"enc {v}: {d}", dict(ref_path=ref_path, result=r)
    return r["stdout"], None, dict(ref_path=ref_path, result=r)


def decode_entry(cli, entry, container, tmpdir, ref_path=None, timeout=20, threads=None,
                 measure_rss=False):
    args = ["dec"]
    if threads is not None:
        args += ["--threads", str(threads)]
    if entry.get("ref") == "fasta":
        if ref_path is None:
            ref_path = os.path.join(tmpdir, "ref.fa")
            if not os.path.exists(ref_path):
                write_file(ref_path, formats.bam_ref_fasta(1000))
        args += ["--ref", ref_path]
    args += ["-", "-"]
    return cli.run(args, stdin_data=container, timeout=timeout, measure_rss=measure_rss)


def expected_sam_for_bam(bam_path, ref_path, timeout=60):
    tool = formats.find_tool("samtools")
    if not tool:
        return None
    p = subprocess.run([tool, "view", "-h", "--no-PG", "-T", ref_path, bam_path],
                       capture_output=True, timeout=timeout)
    if p.returncode != 0:
        return None
    return normalize_sam(p.stdout)


def write_file(path, data):
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)
