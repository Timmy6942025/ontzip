#!/usr/bin/env python3
"""Independent verification harness for ONTZ benchmark claims.

Reads claim manifests (JSON) and re-runs each claim's exact command(s),
comparing compressed bytes, round-trip SHA-256 and (optionally) tool output
against the claimed values. Also cross-checks claims against recorded Wave 4
results and can verify a file's size/SHA-256 or a Blood-native BLAKE3/XXH64/
CRC32C hash.

Claim kinds:
  pipe      stdin/stdout encoder + decoder on a corpus (raw bytes from memory/file)
  stream    file-based encoder/decoder with {input} {comp} {threads} placeholders
  ontz_pod5 native POD5 container encode/decode (byte-identical POD5 round-trip)
  file      check a file's size and SHA-256
  hash      run the Blood bench4 hash tool on a file and compare BLAKE3/XXH64/CRC32C
  reuse     cross-check expected bytes against a recorded wave4_results.json entry

Usage:
  verify_claims.py [--claims DIR_OR_FILE ...] [--only REGEX] [--reuse-only]
                   [--out results/verification.json]
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import bench_wave4 as bw  # noqa: E402


def check_bytes(actual: int, expected: int, tol: int = 0) -> tuple[bool, int]:
    delta = actual - expected
    return abs(delta) <= tol, delta


def verify_pipe(claim: dict) -> dict:
    corpus = claim["corpus"]
    raw, raw_path, raw_bytes, raw_sha = bw.raw_input(corpus)
    th = int(claim.get("threads", 1))
    enc_argv = bw.fmt_argv(claim["enc"], th)
    dec_argv = bw.fmt_argv(claim["dec"], th)
    bw.TMP.mkdir(parents=True, exist_ok=True)
    comp = bw.TMP / f"verify_{re.sub(r'[^A-Za-z0-9_.-]+', '_', claim['id'])}.comp"
    if raw_path is not None:
        enc = bw.run_proc(enc_argv, stdin_path=raw_path, stdout_path=str(comp), timeout=claim.get("timeout", 3600))
    else:
        enc = bw.run_proc(enc_argv, stdin_bytes=raw, stdout_path=str(comp), timeout=claim.get("timeout", 3600))
    comp_bytes = comp.stat().st_size if comp.exists() else 0
    dec = bw.run_proc(dec_argv, stdin_path=str(comp), stdout_hash=True, timeout=claim.get("timeout", 3600))
    try:
        comp.unlink()
    except FileNotFoundError:
        pass
    exp = claim.get("expected", {})
    ok_bytes, delta = check_bytes(comp_bytes, exp.get("bytes", comp_bytes), int(exp.get("tolerance", 0)))
    rt_ok = bool(dec["rc"] == 0 and dec["stdout_sha256"] == raw_sha and dec["stdout_bytes"] == raw_bytes)
    ok = bool(enc["rc"] == 0 and dec["rc"] == 0 and ok_bytes and (rt_ok if exp.get("roundtrip", True) else True))
    return {
        "id": claim["id"], "kind": "pipe", "source": claim.get("source", ""),
        "expected_bytes": exp.get("bytes"), "actual_bytes": comp_bytes, "delta": delta,
        "bytes_ok": ok_bytes, "roundtrip_ok": rt_ok, "ok": ok,
        "enc_wall_s": enc["wall_s"], "dec_wall_s": dec["wall_s"],
        "raw_sha256": raw_sha, "dec_sha256": dec["stdout_sha256"],
        "argv": enc_argv + ["|", "dec"] + dec_argv,
    }


def verify_stream(claim: dict) -> dict:
    corpus = claim["corpus"]
    meta = bw.CORPORA[corpus]
    th = int(claim.get("threads", 1))
    bw.TMP.mkdir(parents=True, exist_ok=True)
    comp = bw.TMP / f"verify_{re.sub(r'[^A-Za-z0-9_.-]+', '_', claim['id'])}{claim.get('comp_ext', '.comp')}"
    input_path = str(bw.ROOT / meta["path"])
    subst = dict(claim.get("subst", {}))
    if "ref" in subst:
        subst["ref"] = str(bw.ROOT / subst["ref"])
    enc_argv = bw.fmt_argv(claim["enc"], th, input=input_path, comp=str(comp), **subst)
    enc = bw.run_proc(enc_argv, timeout=claim.get("timeout", 3600))
    comp_bytes = comp.stat().st_size if comp.exists() else 0
    exp = claim.get("expected", {})
    ok_bytes, delta = check_bytes(comp_bytes, exp.get("bytes", comp_bytes), int(exp.get("tolerance", 0)))
    verify = claim.get("verify", "sha256")
    rt_ok = True
    detail = {}
    if verify == "sha256":
        dec_argv = bw.fmt_argv(claim["dec"], th, input=input_path, comp=str(comp), **subst)
        dec = bw.run_proc(dec_argv, stdout_hash=True, timeout=claim.get("timeout", 3600))
        rt_ok = bool(dec["rc"] == 0 and dec["stdout_sha256"] == meta["sha256"] and dec["stdout_bytes"] == meta["raw_bytes"])
        detail = {"dec_sha256": dec["stdout_sha256"], "dec_bytes": dec["stdout_bytes"]}
    elif verify == "sam":
        ref = str(bw.ROOT / meta["ref"])
        canon_ref = bw.sam_canonical_sha256(["samtools", "view", input_path])
        dec_argv = bw.fmt_argv(claim["dec"], th, input=input_path, comp=str(comp), ref=ref)
        dec = bw.sam_canonical_sha256(dec_argv)
        qc = bw.run_proc(["samtools", "quickcheck", str(comp)], timeout=120)
        rt_ok = bool(dec["rc"] == 0 and dec["sha256"] == canon_ref["sha256"] and dec["bytes"] == canon_ref["bytes"] and qc["rc"] == 0)
        detail = {"sam_canonical_sha256": canon_ref["sha256"], "dec_sha256": dec["sha256"], "quickcheck_rc": qc["rc"]}
    elif verify == "fast5_signal":
        out_f5 = bw.TMP / f"verify_{re.sub(r'[^A-Za-z0-9_.-]+', '_', claim['id'])}_rt.fast5"
        s2f = bw.run_proc(bw.fmt_argv(claim["dec"], th, input=input_path, comp=str(comp), out=str(out_f5), **subst), timeout=claim.get("timeout", 3600))
        v = bw.fast5_hash(out_f5) if out_f5.exists() else {}
        qc = bw.run_proc([bw.SLOW5TOOLS, "quickcheck", str(comp)], timeout=120)
        rt_ok = bool(s2f["rc"] == 0 and qc["rc"] == 0 and v.get("signal_sha256") == meta["sha256"] and v.get("reads") == meta.get("reads"))
        detail = {"signal_sha256": v.get("signal_sha256"), "reads": v.get("reads"), "quickcheck_rc": qc["rc"]}
        try:
            out_f5.unlink()
        except FileNotFoundError:
            pass
    elif verify == "none":
        rt_ok = True
    try:
        comp.unlink()
    except FileNotFoundError:
        pass
    ok = bool(enc["rc"] == 0 and ok_bytes and (rt_ok if exp.get("roundtrip", True) else True))
    return {
        "id": claim["id"], "kind": "stream", "source": claim.get("source", ""),
        "expected_bytes": exp.get("bytes"), "actual_bytes": comp_bytes, "delta": delta,
        "bytes_ok": ok_bytes, "roundtrip_ok": rt_ok, "ok": ok,
        "enc_wall_s": enc["wall_s"], "argv": enc_argv, **detail,
    }


def verify_ontz_pod5(claim: dict) -> dict:
    corpus = claim["corpus"]
    meta = bw.CORPORA[corpus]
    th = int(claim.get("threads", 4))
    bw.TMP.mkdir(parents=True, exist_ok=True)
    comp = bw.TMP / f"verify_{re.sub(r'[^A-Za-z0-9_.-]+', '_', claim['id'])}.ontz"
    input_path = str(bw.ROOT / meta["path"])
    enc_argv = bw.fmt_argv(claim["enc"], th, input=input_path, comp=str(comp))
    enc = bw.run_proc(enc_argv, timeout=claim.get("timeout", 3600))
    comp_bytes = comp.stat().st_size if comp.exists() else 0
    dec_argv = bw.fmt_argv(claim["dec"], th, comp=str(comp))
    dec = bw.run_proc(dec_argv, stdout_hash=True, timeout=claim.get("timeout", 3600))
    try:
        comp.unlink()
    except FileNotFoundError:
        pass
    exp = claim.get("expected", {})
    ok_bytes, delta = check_bytes(comp_bytes, exp.get("bytes", comp_bytes), int(exp.get("tolerance", 0)))
    rt_ok = bool(dec["rc"] == 0 and dec["stdout_sha256"] == meta["file_sha256"] and dec["stdout_bytes"] == meta["file_bytes"])
    ok = bool(enc["rc"] == 0 and dec["rc"] == 0 and ok_bytes and rt_ok)
    return {
        "id": claim["id"], "kind": "ontz_pod5", "source": claim.get("source", ""),
        "expected_bytes": exp.get("bytes"), "actual_bytes": comp_bytes, "delta": delta,
        "bytes_ok": ok_bytes, "roundtrip_ok": rt_ok, "ok": ok,
        "enc_wall_s": enc["wall_s"], "dec_wall_s": dec["wall_s"], "argv": enc_argv,
    }


def verify_vbz(claim: dict) -> dict:
    corpus = claim["corpus"]
    meta = bw.CORPORA[corpus]
    r = bw.run_proc([bw.PY, str(bw.SCRIPTS / "vbz_bench.py"), str(bw.ROOT / meta["path"])], timeout=1800)
    try:
        v = json.loads(r["stdout"].decode())
    except Exception:
        v = {"error": r["stderr"][-300:]}
    exp = claim.get("expected", {})
    ok_bytes, delta = check_bytes(v.get("comp_bytes", 0), exp.get("bytes", 0), int(exp.get("tolerance", 0)))
    rt_ok = bool(v.get("roundtrip"))
    return {
        "id": claim["id"], "kind": "vbz", "source": claim.get("source", ""),
        "expected_bytes": exp.get("bytes"), "actual_bytes": v.get("comp_bytes"), "delta": delta,
        "bytes_ok": ok_bytes, "roundtrip_ok": rt_ok, "ok": bool(ok_bytes and rt_ok),
        "enc_wall_s": v.get("enc_wall_s"), "dec_wall_s": v.get("dec_wall_s"),
    }


def verify_fast5_signal(claim: dict) -> dict:
    path = bw.ROOT / claim["path"] if not claim["path"].startswith("/") else Path(claim["path"])
    r = bw.run_proc([bw.PY, str(bw.SCRIPTS / "fast5_signal_hash.py"), str(path)], timeout=1800)
    try:
        v = json.loads(r["stdout"].decode())
    except Exception:
        v = {"error": r["stderr"][-300:]}
    exp = claim.get("expected", {})
    ok = bool(r["rc"] == 0 and v.get("signal_sha256") == exp.get("signal_sha256")
              and (exp.get("reads") is None or v.get("reads") == exp["reads"])
              and (exp.get("samples") is None or v.get("samples") == exp["samples"]))
    return {"id": claim["id"], "kind": "fast5_signal", "source": claim.get("source", ""),
            "expected_sha256": exp.get("signal_sha256"), "actual_sha256": v.get("signal_sha256"),
            "reads": v.get("reads"), "samples": v.get("samples"), "ok": ok}


def verify_slow5_signal(claim: dict) -> dict:
    path = bw.ROOT / claim["path"] if not claim["path"].startswith("/") else Path(claim["path"])
    py = str(bw.TOOLS / "venv-fast5" / "bin" / "python")
    r = bw.run_proc([py, str(bw.SCRIPTS / "slow5_signal_hash.py"), str(path)], timeout=1800)
    try:
        v = json.loads(r["stdout"].decode())
    except Exception:
        v = {"error": r["stderr"][-300:]}
    exp = claim.get("expected", {})
    ok = bool(r["rc"] == 0 and v.get("signal_sha256") == exp.get("signal_sha256")
              and (exp.get("reads") is None or v.get("reads") == exp["reads"])
              and (exp.get("samples") is None or v.get("samples") == exp["samples"]))
    return {"id": claim["id"], "kind": "slow5_signal", "source": claim.get("source", ""),
            "expected_sha256": exp.get("signal_sha256"), "actual_sha256": v.get("signal_sha256"),
            "reads": v.get("reads"), "samples": v.get("samples"), "ok": ok}


def verify_cmd_size(claim: dict) -> dict:
    bw.TMP.mkdir(parents=True, exist_ok=True)
    comp = bw.TMP / f"verify_{re.sub(r'[^A-Za-z0-9_.-]+', '_', claim['id'])}{claim.get('comp_ext', '.out')}"
    argv = bw.fmt_argv(claim["cmd"], int(claim.get("threads", 1)), comp=str(comp), **claim.get("subst", {}))
    r = bw.run_proc(argv, timeout=claim.get("timeout", 1800))
    comp_bytes = comp.stat().st_size if comp.exists() else 0
    exp = claim.get("expected", {})
    ok_bytes, delta = check_bytes(comp_bytes, exp.get("bytes", comp_bytes), int(exp.get("tolerance", 0)))
    rt_ok = True
    detail = {}
    if claim.get("dec"):
        dargv = bw.fmt_argv(claim["dec"], int(claim.get("threads", 1)), comp=str(comp), **claim.get("subst", {}))
        d = bw.run_proc(dargv, stdout_hash=True, timeout=claim.get("timeout", 1800))
        rt_ok = bool(d["rc"] == 0 and (exp.get("sha256") is None or d["stdout_sha256"] == exp["sha256"]))
        detail = {"dec_sha256": d["stdout_sha256"], "dec_bytes": d["stdout_bytes"]}
    try:
        comp.unlink()
    except FileNotFoundError:
        pass
    return {"id": claim["id"], "kind": "cmd_size", "source": claim.get("source", ""),
            "expected_bytes": exp.get("bytes"), "actual_bytes": comp_bytes, "delta": delta,
            "bytes_ok": ok_bytes, "roundtrip_ok": rt_ok, "ok": bool(r["rc"] == 0 and ok_bytes and rt_ok),
            "argv": argv, **detail}


def verify_file_roundtrip(claim: dict) -> dict:
    bw.TMP.mkdir(parents=True, exist_ok=True)
    slug = re.sub(r'[^A-Za-z0-9_.-]+', '_', claim['id'])
    comp = bw.TMP / f"verify_{slug}{claim.get('comp_ext', '.comp')}"
    out = bw.TMP / f"verify_{slug}_rt{claim.get('out_ext', '.out')}"
    inp = claim["input"] if claim["input"].startswith("/") else str(bw.ROOT / claim["input"])
    th = int(claim.get("threads", 1))
    enc_argv = bw.fmt_argv(claim["enc"], th, input=inp, comp=str(comp), out=str(out))
    enc = bw.run_proc(enc_argv, timeout=claim.get("timeout", 1800))
    comp_bytes = comp.stat().st_size if comp.exists() else 0
    dec_argv = bw.fmt_argv(claim["dec"], th, input=inp, comp=str(comp), out=str(out))
    dec = bw.run_proc(dec_argv, timeout=claim.get("timeout", 1800))
    exp = claim.get("expected", {})
    ok_bytes, delta = check_bytes(comp_bytes, exp.get("bytes", comp_bytes), int(exp.get("tolerance", 0)))
    exp_sha = exp.get("sha256") or bw.sha256_file(Path(inp))
    act_sha = bw.sha256_file(out) if out.exists() else None
    rt_ok = bool(dec["rc"] == 0 and act_sha == exp_sha)
    for p in (comp, out):
        try:
            p.unlink()
        except FileNotFoundError:
            pass
    return {"id": claim["id"], "kind": "file_roundtrip", "source": claim.get("source", ""),
            "expected_bytes": exp.get("bytes"), "actual_bytes": comp_bytes, "delta": delta,
            "bytes_ok": ok_bytes, "roundtrip_ok": rt_ok, "ok": bool(enc["rc"] == 0 and ok_bytes and rt_ok),
            "expected_sha256": exp_sha, "actual_sha256": act_sha,
            "enc_wall_s": enc["wall_s"], "dec_wall_s": dec["wall_s"], "argv": enc_argv}


def verify_cmd_rc(claim: dict) -> dict:
    argv = bw.fmt_argv(claim["cmd"], int(claim.get("threads", 1)), **claim.get("subst", {}))
    r = bw.run_proc(argv, timeout=claim.get("timeout", 600))
    exp = claim.get("expected", {})
    if exp.get("rc") is not None:
        ok = r["rc"] == exp["rc"]
    else:
        ok = r["rc"] != 0 if exp.get("nonzero", True) else r["rc"] == 0
    return {"id": claim["id"], "kind": "cmd_rc", "source": claim.get("source", ""),
            "expected_rc": exp.get("rc", "nonzero" if exp.get("nonzero", True) else 0),
            "actual_rc": r["rc"], "ok": ok, "argv": argv,
            "stderr_tail": (r["stderr"] if isinstance(r["stderr"], str) else r["stderr"].decode(errors="replace"))[-300:]}


def verify_fast5_out_signal(claim: dict) -> dict:
    bw.TMP.mkdir(parents=True, exist_ok=True)
    slug = re.sub(r'[^A-Za-z0-9_.-]+', '_', claim['id'])
    comp = bw.TMP / f"verify_{slug}{claim.get('comp_ext', '.fast5')}"
    inp = claim["input"] if claim["input"].startswith("/") else str(bw.ROOT / claim["input"])
    argv = bw.fmt_argv(claim["cmd"], int(claim.get("threads", 1)), input=inp, comp=str(comp))
    enc = bw.run_proc(argv, timeout=claim.get("timeout", 1800))
    comp_bytes = comp.stat().st_size if comp.exists() else 0
    v = bw.fast5_hash(comp) if comp.exists() else {}
    exp = claim.get("expected", {})
    ok_bytes, delta = check_bytes(comp_bytes, exp.get("bytes", comp_bytes), int(exp.get("tolerance", 0)))
    sig_ok = (v.get("signal_sha256") == exp.get("signal_sha256")) or (exp.get("set_sha256") is not None and v.get("set_sha256") == exp.get("set_sha256"))
    rt_ok = bool(sig_ok and (exp.get("reads") is None or v.get("reads") == exp["reads"]))
    try:
        comp.unlink()
    except FileNotFoundError:
        pass
    return {"id": claim["id"], "kind": "fast5_out_signal", "source": claim.get("source", ""),
            "expected_bytes": exp.get("bytes"), "actual_bytes": comp_bytes, "delta": delta,
            "bytes_ok": ok_bytes, "roundtrip_ok": rt_ok, "ok": bool(enc["rc"] == 0 and ok_bytes and rt_ok),
            "signal_sha256": v.get("signal_sha256"), "set_sha256": v.get("set_sha256"), "reads": v.get("reads"), "argv": argv}


def verify_slow5_out_signal(claim: dict) -> dict:
    bw.TMP.mkdir(parents=True, exist_ok=True)
    slug = re.sub(r'[^A-Za-z0-9_.-]+', '_', claim['id'])
    comp = bw.TMP / f"verify_{slug}{claim.get('comp_ext', '.blow5')}"
    inp = claim["input"] if claim["input"].startswith("/") else str(bw.ROOT / claim["input"])
    argv = bw.fmt_argv(claim["cmd"], int(claim.get("threads", 1)), input=inp, comp=str(comp))
    enc = bw.run_proc(argv, timeout=claim.get("timeout", 1800))
    comp_bytes = comp.stat().st_size if comp.exists() else 0
    # pyslow5 in venv-fast5 lacks zstd support; verify via slow5tools s2f -> FAST5 -> h5py signal hash
    out_f5 = bw.TMP / f"verify_{slug}_rt.fast5"
    s2f = bw.run_proc([bw.SLOW5TOOLS, "s2f", str(comp), "-o", str(out_f5)], timeout=1800) if comp.exists() else {"rc": 1}
    v = bw.fast5_hash(out_f5) if out_f5.exists() else {}
    qc = bw.run_proc([bw.SLOW5TOOLS, "quickcheck", str(comp)], timeout=120) if comp.exists() else {"rc": 1}
    exp = claim.get("expected", {})
    ok_bytes, delta = check_bytes(comp_bytes, exp.get("bytes", comp_bytes), int(exp.get("tolerance", 0)))
    sig_ok = (v.get("signal_sha256") == exp.get("signal_sha256")) or (exp.get("set_sha256") is not None and v.get("set_sha256") == exp.get("set_sha256"))
    rt_ok = bool(s2f["rc"] == 0 and qc["rc"] == 0 and sig_ok and (exp.get("reads") is None or v.get("reads") == exp["reads"]))
    for p in (comp, out_f5):
        try:
            p.unlink()
        except FileNotFoundError:
            pass
    return {"id": claim["id"], "kind": "slow5_out_signal", "source": claim.get("source", ""),
            "expected_bytes": exp.get("bytes"), "actual_bytes": comp_bytes, "delta": delta,
            "bytes_ok": ok_bytes, "roundtrip_ok": rt_ok, "ok": bool(enc["rc"] == 0 and ok_bytes and rt_ok),
            "signal_sha256": v.get("signal_sha256"), "set_sha256": v.get("set_sha256"), "reads": v.get("reads"), "argv": argv}


def verify_cmd_roundtrip(claim: dict) -> dict:
    bw.TMP.mkdir(parents=True, exist_ok=True)
    slug = re.sub(r'[^A-Za-z0-9_.-]+', '_', claim['id'])
    comp = bw.TMP / f"verify_{slug}{claim.get('comp_ext', '.comp')}"
    inp = claim["input"] if claim["input"].startswith("/") else str(bw.ROOT / claim["input"])
    th = int(claim.get("threads", 1))
    enc_argv = bw.fmt_argv(claim["enc"], th, input=inp, comp=str(comp))
    enc = bw.run_proc(enc_argv, timeout=claim.get("timeout", 3600))
    comp_bytes = comp.stat().st_size if comp.exists() else 0
    dec_argv = bw.fmt_argv(claim["dec"], th, input=inp, comp=str(comp))
    dec = bw.run_proc(dec_argv, stdout_hash=True, timeout=claim.get("timeout", 3600))
    exp = claim.get("expected", {})
    ok_bytes, delta = check_bytes(comp_bytes, exp.get("bytes", comp_bytes), int(exp.get("tolerance", 0)))
    exp_sha = exp.get("sha256") or bw.sha256_file(Path(inp))
    rt_ok = bool(dec["rc"] == 0 and dec["stdout_sha256"] == exp_sha
                 and (exp.get("raw_bytes") is None or dec["stdout_bytes"] == exp["raw_bytes"]))
    try:
        comp.unlink()
    except FileNotFoundError:
        pass
    return {"id": claim["id"], "kind": "cmd_roundtrip", "source": claim.get("source", ""),
            "expected_bytes": exp.get("bytes"), "actual_bytes": comp_bytes, "delta": delta,
            "bytes_ok": ok_bytes, "roundtrip_ok": rt_ok, "ok": bool(enc["rc"] == 0 and ok_bytes and rt_ok),
            "expected_sha256": exp_sha, "actual_sha256": dec["stdout_sha256"], "dec_bytes": dec["stdout_bytes"],
            "enc_wall_s": enc["wall_s"], "dec_wall_s": dec["wall_s"], "argv": enc_argv}


def verify_file(claim: dict) -> dict:
    path = bw.ROOT / claim["path"] if not claim["path"].startswith("/") else Path(claim["path"])
    exp = claim.get("expected", {})
    actual_bytes = path.stat().st_size if path.exists() else -1
    actual_sha = bw.sha256_file(path) if path.exists() else None
    ok_bytes = actual_bytes == exp.get("bytes")
    ok_sha = (exp.get("sha256") is None) or (actual_sha == exp["sha256"])
    return {
        "id": claim["id"], "kind": "file", "source": claim.get("source", ""),
        "expected_bytes": exp.get("bytes"), "actual_bytes": actual_bytes, "delta": actual_bytes - (exp.get("bytes") or 0),
        "bytes_ok": ok_bytes, "sha256_ok": ok_sha, "ok": bool(ok_bytes and ok_sha),
        "sha256": actual_sha,
    }


def verify_hash(claim: dict) -> dict:
    path = bw.ROOT / claim["path"] if not claim["path"].startswith("/") else Path(claim["path"])
    r = bw.run_proc([bw.BENCH4, "hash", str(path)], timeout=600)
    try:
        v = json.loads(r["stdout"].decode())
    except Exception:
        v = {"error": r["stderr"][-300:]}
    exp = claim.get("expected", {})
    ok = bool(r["rc"] == 0 and v.get("bytes") == exp.get("bytes") and
              (exp.get("blake3") is None or v.get("blake3") == exp["blake3"]) and
              (exp.get("xxh64") is None or v.get("xxh64") == exp["xxh64"]) and
              (exp.get("crc32c") is None or v.get("crc32c") == exp["crc32c"]))
    return {
        "id": claim["id"], "kind": "hash", "source": claim.get("source", ""),
        "expected_bytes": exp.get("bytes"), "actual_bytes": v.get("bytes"),
        "blake3": v.get("blake3"), "xxh64": v.get("xxh64"), "crc32c": v.get("crc32c"),
        "ok": ok, "argv": r["argv"],
    }


def verify_reuse(claim: dict, results: dict) -> dict:
    exp = claim.get("expected", {})
    target = claim.get("entry", {})
    found = None
    for e in results.get("entries", []):
        if (e["name"] == target.get("name") and e["corpus"] == target.get("corpus")
                and e["threads"] == target.get("threads", 1)):
            found = e
            break
    if found is None:
        return {"id": claim["id"], "kind": "reuse", "source": claim.get("source", ""),
                "expected_bytes": exp.get("bytes"), "actual_bytes": None, "ok": False,
                "error": "recorded entry not found"}
    ok_bytes, delta = check_bytes(found["comp_bytes"], exp.get("bytes", found["comp_bytes"]), int(exp.get("tolerance", 0)))
    ok = bool(ok_bytes and (found["roundtrip"].get("ok") if exp.get("roundtrip", True) else True))
    return {
        "id": claim["id"], "kind": "reuse", "source": claim.get("source", ""),
        "expected_bytes": exp.get("bytes"), "actual_bytes": found["comp_bytes"], "delta": delta,
        "bytes_ok": ok_bytes, "roundtrip_ok": found["roundtrip"].get("ok"), "ok": ok,
        "entry": found["name"], "corpus": found["corpus"], "threads": found["threads"],
    }


def load_claims(paths: list[str]) -> list[dict]:
    claims = []
    for p in paths:
        pp = Path(p)
        files = sorted(pp.glob("*.json")) if pp.is_dir() else [pp]
        for f in files:
            data = json.loads(f.read_text())
            if isinstance(data, dict):
                data = data.get("claims", [])
            for c in data:
                c["_file"] = str(f)
                claims.append(c)
    return claims


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--claims", nargs="*", default=[str(HERE / "claims")])
    ap.add_argument("--only", default=None)
    ap.add_argument("--reuse-only", action="store_true")
    ap.add_argument("--merge", action="store_true", help="replace matching ids in an existing --out file instead of overwriting it")
    ap.add_argument("--out", default=str(bw.RESULTS_DIR / "verification.json"))
    args = ap.parse_args()
    claims = load_claims(args.claims)
    if args.only:
        claims = [c for c in claims if re.search(args.only, c["id"])]
    results = bw.load_results()
    out = []
    for c in claims:
        kind = c.get("kind", "pipe")
        t0 = time.perf_counter()
        try:
            if kind == "pipe":
                r = verify_pipe(c)
            elif kind == "stream":
                r = verify_stream(c)
            elif kind == "ontz_pod5":
                r = verify_ontz_pod5(c)
            elif kind == "vbz":
                r = verify_vbz(c)
            elif kind == "file":
                r = verify_file(c)
            elif kind == "fast5_signal":
                r = verify_fast5_signal(c)
            elif kind == "slow5_signal":
                r = verify_slow5_signal(c)
            elif kind == "cmd_size":
                r = verify_cmd_size(c)
            elif kind == "file_roundtrip":
                r = verify_file_roundtrip(c)
            elif kind == "cmd_rc":
                r = verify_cmd_rc(c)
            elif kind == "fast5_out_signal":
                r = verify_fast5_out_signal(c)
            elif kind == "slow5_out_signal":
                r = verify_slow5_out_signal(c)
            elif kind == "cmd_roundtrip":
                r = verify_cmd_roundtrip(c)
            elif kind == "hash":
                r = verify_hash(c)
            elif kind == "reuse":
                r = verify_reuse(c, results)
            else:
                r = {"id": c["id"], "ok": False, "error": f"unknown kind {kind}"}
        except Exception as e:  # noqa: BLE001
            r = {"id": c["id"], "kind": kind, "ok": False, "error": repr(e)}
        r["elapsed_s"] = round(time.perf_counter() - t0, 2)
        r["claim_file"] = c.get("_file", "")
        out.append(r)
        status = "PASS" if r.get("ok") else "FAIL"
        print(f"{status} {r['id']:<44} exp {str(r.get('expected_bytes')):>12}  act {str(r.get('actual_bytes')):>12}  delta {str(r.get('delta')):>8}  {r.get('elapsed_s')}s", flush=True)
    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    if args.merge and Path(args.out).exists():
        prev = json.loads(Path(args.out).read_text())
        merged = {r["id"]: r for r in prev.get("claims", [])}
        order = [r["id"] for r in prev.get("claims", [])]
        for r in out:
            if r["id"] not in merged:
                order.append(r["id"])
            merged[r["id"]] = r
        out = [merged[i] for i in order]
        Path(args.out).write_text(json.dumps({"generated_at": bw.now_iso(), "claims": out}, indent=1))
        n_ok = sum(1 for r in out if r.get("ok"))
        print(f"\nmerged {len(out)} claims total, {n_ok} PASS; wrote {args.out}")
        return 0
    Path(args.out).write_text(json.dumps({"generated_at": bw.now_iso(), "claims": out}, indent=1))
    n_ok = sum(1 for r in out if r.get("ok"))
    print(f"\n{n_ok}/{len(out)} claims PASS; wrote {args.out}")
    return 0 if n_ok == len(out) else 1


if __name__ == "__main__":
    raise SystemExit(main())
