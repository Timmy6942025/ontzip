#!/usr/bin/env python3
"""Red-team runner for ontzip CLI.

Usage:
  run_redteam.py [--bin PATH] [--cases DIR] [--group signal|fastq|container|cli|all]
                 [--timeout SEC] [--out results.json] [--verbose]

Classifies every invocation:
  ok / clean_fail / accepted_invalid / silent_corruption / trap / crash / timeout / wrong_roundtrip
"""
import argparse
import hashlib
import json
import os
import resource
import shutil
import signal
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, HERE)
import ref

TRAP_MARKERS = [
    "blood trap", "blood failure: trap", "Segmentation fault", "Bus error",
    "Illegal instruction", "Trace/BPT trap", "Abort trap", "panic:",
    "fatal error:", "stack overflow", "AddressSanitizer", "UndefinedBehaviorSanitizer",
]


def limit_mem():
    try:
        lim = 4 * 1024 * 1024 * 1024
        resource.setrlimit(resource.RLIMIT_AS, (lim, lim))
    except Exception:
        pass


def run_cmd(cmd, timeout=20, stdin_data=None, cwd=None):
    """Run a command; return dict(rc, stdout, stderr, timed_out, signal)."""
    try:
        p = subprocess.run(cmd, input=stdin_data, capture_output=True, timeout=timeout,
                           cwd=cwd, preexec_fn=limit_mem)
        rc = p.returncode
        out = p.stdout
        err = p.stderr
        timed_out = False
    except subprocess.TimeoutExpired as e:
        rc = None
        out = e.stdout or b""
        err = e.stderr or b""
        timed_out = True
    sig = None
    if rc is not None and rc < 0:
        sig = -rc
    return dict(rc=rc, stdout=out, stderr=err, timed_out=timed_out, signal=sig)


def classify(r, expect_zero=False):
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


def sha(b):
    return hashlib.sha256(b).hexdigest()


class Runner:
    def __init__(self, bin_path, cases_dir, timeout=20, verbose=False):
        self.bin = bin_path
        self.cases_dir = cases_dir
        self.timeout = timeout
        self.verbose = verbose
        self.results = []
        self.tmp = tempfile.mkdtemp(prefix="ontzip-redteam-")
        self.bin_version = self._probe_bin()
        self._codec_support = {}

    def _supports_codec(self, codec):
        if codec in self._codec_support:
            return self._codec_support[codec]
        r = self.cli(["enc", "--codec", codec, "-", "-"], stdin_data=b"")
        err = r["stderr"].decode("utf-8", "replace")
        ok = "unknown codec" not in err and not (r["rc"] == 2 and "unknown option" in err)
        self._codec_support[codec] = ok
        return ok

    def _probe_bin(self):
        r = run_cmd([self.bin], timeout=5)
        return (r["stdout"] + r["stderr"]).decode("utf-8", "replace").strip()[:200]

    def record(self, case, step, verdict, detail, extra=None):
        rec = dict(case=case, step=step, verdict=verdict, detail=detail)
        if extra:
            rec.update(extra)
        self.results.append(rec)
        if self.verbose or verdict not in ("ok", "clean_fail"):
            print(f"[{verdict}] {case} :: {step} :: {detail[:200]}")
        return rec

    def cli(self, args, stdin_data=None, timeout=None):
        return run_cmd([self.bin] + args, timeout=timeout or self.timeout, stdin_data=stdin_data)

    def cleanup(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    # ------------------------------------------------------------ cases
    def run_signal_or_fastq_case(self, c):
        name = c["name"]
        group = c["group"]
        codec = c["codec"]
        data = open(c["path"], "rb").read()
        if group == "fastq" and self._supports_codec("fastq-cons"):
            if c["kind"] == "valid":
                self.run_valid_codec(name + ":fastq-cons", "fastq-cons", c["path"], data,
                                     group, c["kind"], c["note"], do_auto=False,
                                     do_bench=False, do_info=False, do_stdio=True)
            else:
                self.run_invalid_codec(name + ":fastq-cons", "fastq-cons", c["path"], data,
                                       group, c["kind"], c["note"])
        if group == "signal" and self._supports_codec("signal-scm2"):
            if c["kind"] == "valid":
                self.run_valid_codec(name + ":signal-scm2", "signal-scm2", c["path"], data,
                                     group, c["kind"], c["note"], do_auto=False,
                                     do_bench=False, do_info=False, do_stdio=True)
            else:
                self.run_invalid_codec(name + ":signal-scm2", "signal-scm2", c["path"], data,
                                       group, c["kind"], c["note"])
        enc_path = os.path.join(self.tmp, name + ".ontz")
        dec_path = os.path.join(self.tmp, name + ".out")
        for p in (enc_path, dec_path):
            if os.path.exists(p):
                os.unlink(p)
        # encode
        r = self.cli(["enc", "--codec", codec, c["path"], enc_path])
        v, d = classify(r)
        if v in ("trap", "crash", "timeout"):
            self.record(name, "enc", v, d, dict(group=group, kind=c["kind"], note=c["note"]))
            return
        if c["kind"] == "valid":
            if v != "ok":
                self.record(name, "enc", "wrong_roundtrip" if v == "clean_fail" else v,
                            f"valid input rejected: {d}", dict(group=group, kind=c["kind"]))
                return
            if not os.path.exists(enc_path):
                self.record(name, "enc", "wrong_roundtrip", "exit 0 but no output file",
                            dict(group=group, kind=c["kind"]))
                return
            # validate container structure with independent ref
            enc_bytes = open(enc_path, "rb").read()
            try:
                parsed = ref.parse_container(enc_bytes)
                self.record(name, "enc_container_spec", "ok",
                            f"blocks={len(parsed['blocks'])} index={parsed['has_index']}",
                            dict(group=group, kind=c["kind"], size=len(enc_bytes)))
            except Exception as e:
                self.record(name, "enc_container_spec", "spec_mismatch",
                            f"ref parser rejects encoder output: {e}",
                            dict(group=group, kind=c["kind"], size=len(enc_bytes)))
            # decode
            r2 = self.cli(["dec", enc_path, dec_path])
            v2, d2 = classify(r2)
            if v2 in ("trap", "crash", "timeout"):
                self.record(name, "dec", v2, d2, dict(group=group, kind=c["kind"]))
                return
            if v2 != "ok":
                self.record(name, "dec", "wrong_roundtrip", f"decode failed: {d2}",
                            dict(group=group, kind=c["kind"]))
                return
            if not os.path.exists(dec_path):
                self.record(name, "dec", "wrong_roundtrip", "exit 0 but no output file",
                            dict(group=group, kind=c["kind"]))
                return
            out = open(dec_path, "rb").read()
            if out != data:
                self.record(name, "roundtrip", "silent_corruption",
                            f"decoded {len(out)} bytes != input {len(data)} bytes "
                            f"(sha {sha(out)[:12]} vs {sha(data)[:12]})",
                            dict(group=group, kind=c["kind"]))
            else:
                self.record(name, "roundtrip", "ok", f"{len(data)} bytes exact",
                            dict(group=group, kind=c["kind"], size=len(data)))
            # multi-block encode with small block size (exercises headerless signal blocks /
            # record-aligned FASTQ splits) for inputs larger than one 1024-byte block
            if len(data) > 1024:
                mb_enc = os.path.join(self.tmp, name + ".mb.ontz")
                mb_dec = os.path.join(self.tmp, name + ".mb.out")
                for p in (mb_enc, mb_dec):
                    if os.path.exists(p):
                        os.unlink(p)
                rm = self.cli(["enc", "--codec", codec, "--block-size", "1024", "--threads", "2",
                               c["path"], mb_enc])
                vm, dm = classify(rm)
                if vm in ("trap", "crash", "timeout"):
                    self.record(name, "enc_multiblock", vm, dm, dict(group=group, kind=c["kind"]))
                elif vm != "ok":
                    self.record(name, "enc_multiblock", "wrong_roundtrip",
                                f"multiblock enc failed: {dm}", dict(group=group, kind=c["kind"]))
                else:
                    mb_bytes = open(mb_enc, "rb").read()
                    try:
                        mp = ref.parse_container(mb_bytes)
                        self.record(name, "enc_multiblock_spec", "ok",
                                    f"blocks={len(mp['blocks'])}",
                                    dict(group=group, kind=c["kind"], size=len(mb_bytes)))
                    except Exception as e:
                        self.record(name, "enc_multiblock_spec", "spec_mismatch",
                                    f"ref parser rejects multiblock output: {e}",
                                    dict(group=group, kind=c["kind"], size=len(mb_bytes)))
                    rmd = self.cli(["dec", "--threads", "2", mb_enc, mb_dec])
                    vmd, dmd = classify(rmd)
                    if vmd in ("trap", "crash", "timeout"):
                        self.record(name, "dec_multiblock", vmd, dmd, dict(group=group, kind=c["kind"]))
                    elif vmd != "ok":
                        self.record(name, "dec_multiblock", "wrong_roundtrip",
                                    f"multiblock dec failed: {dmd}", dict(group=group, kind=c["kind"]))
                    else:
                        mout = open(mb_dec, "rb").read() if os.path.exists(mb_dec) else None
                        if mout != data:
                            self.record(name, "multiblock_roundtrip", "silent_corruption",
                                        f"multiblock decoded {len(mout) if mout is not None else 'missing'} != {len(data)}",
                                        dict(group=group, kind=c["kind"]))
                        else:
                            self.record(name, "multiblock_roundtrip", "ok", f"{len(data)} bytes",
                                        dict(group=group, kind=c["kind"]))
            # auto codec round-trip (detect_format -> signal/fastq/delta)
            auto_enc = os.path.join(self.tmp, name + ".auto.ontz")
            auto_dec = os.path.join(self.tmp, name + ".auto.out")
            for p in (auto_enc, auto_dec):
                if os.path.exists(p):
                    os.unlink(p)
            ra = self.cli(["enc", "--codec", "auto", c["path"], auto_enc])
            va, da = classify(ra)
            if va in ("trap", "crash", "timeout"):
                self.record(name, "enc_auto", va, da, dict(group=group, kind=c["kind"]))
            elif va != "ok":
                self.record(name, "enc_auto", "wrong_roundtrip", f"auto enc failed: {da}",
                            dict(group=group, kind=c["kind"]))
            else:
                rad = self.cli(["dec", auto_enc, auto_dec])
                vad, dad = classify(rad)
                if vad in ("trap", "crash", "timeout"):
                    self.record(name, "dec_auto", vad, dad, dict(group=group, kind=c["kind"]))
                elif vad != "ok":
                    self.record(name, "dec_auto", "wrong_roundtrip", f"auto dec failed: {dad}",
                                dict(group=group, kind=c["kind"]))
                else:
                    aout = open(auto_dec, "rb").read() if os.path.exists(auto_dec) else None
                    if aout != data:
                        self.record(name, "auto_roundtrip", "silent_corruption",
                                    f"auto decoded {len(aout) if aout is not None else 'missing'} != {len(data)}",
                                    dict(group=group, kind=c["kind"]))
                    else:
                        self.record(name, "auto_roundtrip", "ok", f"{len(data)} bytes",
                                    dict(group=group, kind=c["kind"]))
            # bench on valid inputs
            if len(data) <= 2_000_000:
                rb = self.cli(["bench", "--codec", codec, "--block-size", "1024", "--threads", "2",
                               c["path"]], timeout=max(self.timeout, 30))
                vb, db = classify(rb)
                if vb in ("trap", "crash", "timeout"):
                    self.record(name, "bench", vb, db, dict(group=group, kind=c["kind"]))
                elif vb != "ok":
                    self.record(name, "bench", "wrong_roundtrip", f"bench failed: {db}",
                                dict(group=group, kind=c["kind"]))
                elif b"round_trip: OK" not in rb["stdout"]:
                    self.record(name, "bench", "wrong_roundtrip",
                                f"bench round_trip not OK: {rb['stdout'][-160:]!r}",
                                dict(group=group, kind=c["kind"]))
                else:
                    self.record(name, "bench", "ok", "", dict(group=group, kind=c["kind"]))
            # info on encoded file
            r3 = self.cli(["info", enc_path])
            v3, d3 = classify(r3)
            if v3 in ("trap", "crash", "timeout"):
                self.record(name, "info", v3, d3, dict(group=group, kind=c["kind"]))
            elif v3 != "ok":
                self.record(name, "info", "clean_fail", d3, dict(group=group, kind=c["kind"]))
            else:
                self.record(name, "info", "ok", "", dict(group=group, kind=c["kind"]))
            # stdin/stdout round-trip for a subset (small cases)
            if len(data) <= 200_000:
                r4 = self.cli(["enc", "--codec", codec, "-", "-"], stdin_data=data)
                v4, d4 = classify(r4)
                if v4 in ("trap", "crash", "timeout"):
                    self.record(name, "enc_stdio", v4, d4, dict(group=group, kind=c["kind"]))
                elif v4 != "ok":
                    self.record(name, "enc_stdio", "wrong_roundtrip", f"stdio enc failed: {d4}",
                                dict(group=group, kind=c["kind"]))
                else:
                    r5 = self.cli(["dec", "-", "-"], stdin_data=r4["stdout"])
                    v5, d5 = classify(r5)
                    if v5 in ("trap", "crash", "timeout"):
                        self.record(name, "dec_stdio", v5, d5, dict(group=group, kind=c["kind"]))
                    elif v5 != "ok":
                        self.record(name, "dec_stdio", "wrong_roundtrip", f"stdio dec failed: {d5}",
                                    dict(group=group, kind=c["kind"]))
                    elif r5["stdout"] != data:
                        self.record(name, "dec_stdio", "silent_corruption",
                                    "stdio round-trip mismatch", dict(group=group, kind=c["kind"]))
                    else:
                        self.record(name, "stdio_roundtrip", "ok", "", dict(group=group, kind=c["kind"]))
            return
        # ---- invalid / reject_or_roundtrip ----
        if v == "clean_fail":
            self.record(name, "enc", "clean_fail", d, dict(group=group, kind=c["kind"], note=c["note"]))
            return
        # enc succeeded on invalid input: check what dec does
        if not os.path.exists(enc_path):
            self.record(name, "enc", "clean_fail", "exit 0 but no output file",
                        dict(group=group, kind=c["kind"], note=c["note"]))
            return
        r2 = self.cli(["dec", enc_path, dec_path])
        v2, d2 = classify(r2)
        if v2 in ("trap", "crash", "timeout"):
            self.record(name, "dec", v2, d2, dict(group=group, kind=c["kind"], note=c["note"]))
            return
        if v2 != "ok":
            self.record(name, "enc+dec", "accepted_invalid",
                        f"enc accepted, dec failed cleanly: {d2}",
                        dict(group=group, kind=c["kind"], note=c["note"]))
            return
        out = open(dec_path, "rb").read() if os.path.exists(dec_path) else b""
        if out == data:
            self.record(name, "enc+dec", "accepted_invalid",
                        "accepted and round-tripped losslessly",
                        dict(group=group, kind=c["kind"], note=c["note"]))
        else:
            self.record(name, "enc+dec", "silent_corruption",
                        f"accepted invalid input, decoded {len(out)} != {len(data)} bytes",
                        dict(group=group, kind=c["kind"], note=c["note"]))

    # ------------------------------------------------------------ Wave 2 codecs
    def run_valid_codec(self, name, codec, path, data, group, kind, note, expect=None,
                        extra_args=None, multiblock_size="1024", bench_codec=None,
                        do_auto=True, do_bench=True, do_info=True, do_stdio=True):
        extra_args = extra_args or []
        expect = data if expect is None else expect
        enc_path = os.path.join(self.tmp, name + ".ontz")
        dec_path = os.path.join(self.tmp, name + ".out")
        for p in (enc_path, dec_path):
            if os.path.exists(p):
                os.unlink(p)
        r = self.cli(["enc", "--codec", codec] + extra_args + [path, enc_path])
        v, d = classify(r)
        if v in ("trap", "crash", "timeout"):
            self.record(name, "enc", v, d, dict(group=group, kind=kind, note=note))
            return
        if v != "ok":
            self.record(name, "enc", "wrong_roundtrip", f"valid input rejected: {d}",
                        dict(group=group, kind=kind))
            return
        if not os.path.exists(enc_path):
            self.record(name, "enc", "wrong_roundtrip", "exit 0 but no output file",
                        dict(group=group, kind=kind))
            return
        enc_bytes = open(enc_path, "rb").read()
        try:
            parsed = ref.parse_container(enc_bytes)
            self.record(name, "enc_container_spec", "ok",
                        f"blocks={len(parsed['blocks'])} index={parsed['has_index']}",
                        dict(group=group, kind=kind, size=len(enc_bytes)))
        except Exception as e:
            self.record(name, "enc_container_spec", "spec_mismatch",
                        f"ref parser rejects encoder output: {e}",
                        dict(group=group, kind=kind, size=len(enc_bytes)))
        r2 = self.cli(["dec"] + extra_args + [enc_path, dec_path])
        v2, d2 = classify(r2)
        if v2 in ("trap", "crash", "timeout"):
            self.record(name, "dec", v2, d2, dict(group=group, kind=kind))
            return
        if v2 != "ok":
            self.record(name, "dec", "wrong_roundtrip", f"decode failed: {d2}",
                        dict(group=group, kind=kind))
            return
        out = open(dec_path, "rb").read() if os.path.exists(dec_path) else None
        if out != expect:
            self.record(name, "roundtrip", "silent_corruption",
                        f"decoded {len(out) if out is not None else 'missing'} != expected {len(expect)}",
                        dict(group=group, kind=kind))
        else:
            self.record(name, "roundtrip", "ok", f"{len(expect)} bytes exact",
                        dict(group=group, kind=kind, size=len(expect)))
        if multiblock_size and len(data) > 1024:
            mb_enc = os.path.join(self.tmp, name + ".mb.ontz")
            mb_dec = os.path.join(self.tmp, name + ".mb.out")
            for p in (mb_enc, mb_dec):
                if os.path.exists(p):
                    os.unlink(p)
            rm = self.cli(["enc", "--codec", codec] + extra_args +
                          ["--block-size", str(multiblock_size), "--threads", "2", path, mb_enc])
            vm, dm = classify(rm)
            if vm in ("trap", "crash", "timeout"):
                self.record(name, "enc_multiblock", vm, dm, dict(group=group, kind=kind))
            elif vm != "ok":
                self.record(name, "enc_multiblock", "wrong_roundtrip",
                            f"multiblock enc failed: {dm}", dict(group=group, kind=kind))
            else:
                mb_bytes = open(mb_enc, "rb").read()
                try:
                    mp = ref.parse_container(mb_bytes)
                    self.record(name, "enc_multiblock_spec", "ok",
                                f"blocks={len(mp['blocks'])}",
                                dict(group=group, kind=kind, size=len(mb_bytes)))
                except Exception as e:
                    self.record(name, "enc_multiblock_spec", "spec_mismatch",
                                f"ref parser rejects multiblock output: {e}",
                                dict(group=group, kind=kind, size=len(mb_bytes)))
                rmd = self.cli(["dec"] + extra_args + ["--threads", "2", mb_enc, mb_dec])
                vmd, dmd = classify(rmd)
                if vmd in ("trap", "crash", "timeout"):
                    self.record(name, "dec_multiblock", vmd, dmd, dict(group=group, kind=kind))
                elif vmd != "ok":
                    self.record(name, "dec_multiblock", "wrong_roundtrip",
                                f"multiblock dec failed: {dmd}", dict(group=group, kind=kind))
                else:
                    mout = open(mb_dec, "rb").read() if os.path.exists(mb_dec) else None
                    if mout != expect:
                        self.record(name, "multiblock_roundtrip", "silent_corruption",
                                    f"multiblock decoded {len(mout) if mout is not None else 'missing'} != {len(expect)}",
                                    dict(group=group, kind=kind))
                    else:
                        self.record(name, "multiblock_roundtrip", "ok", f"{len(expect)} bytes",
                                    dict(group=group, kind=kind))
        if do_auto:
            auto_enc = os.path.join(self.tmp, name + ".auto.ontz")
            auto_dec = os.path.join(self.tmp, name + ".auto.out")
            for p in (auto_enc, auto_dec):
                if os.path.exists(p):
                    os.unlink(p)
            auto_args = []
            if "--ref" in extra_args:
                auto_args = ["--ref", extra_args[extra_args.index("--ref") + 1]]
            ra = self.cli(["enc", "--codec", "auto"] + auto_args + [path, auto_enc])
            va, da = classify(ra)
            if va in ("trap", "crash", "timeout"):
                self.record(name, "enc_auto", va, da, dict(group=group, kind=kind))
            elif va != "ok":
                self.record(name, "enc_auto", "wrong_roundtrip", f"auto enc failed: {da}",
                            dict(group=group, kind=kind))
            else:
                rad = self.cli(["dec"] + auto_args + [auto_enc, auto_dec])
                vad, dad = classify(rad)
                if vad in ("trap", "crash", "timeout"):
                    self.record(name, "dec_auto", vad, dad, dict(group=group, kind=kind))
                elif vad != "ok":
                    self.record(name, "dec_auto", "wrong_roundtrip", f"auto dec failed: {dad}",
                                dict(group=group, kind=kind))
                else:
                    aout = open(auto_dec, "rb").read() if os.path.exists(auto_dec) else None
                    if aout != expect:
                        self.record(name, "auto_roundtrip", "silent_corruption",
                                    f"auto decoded {len(aout) if aout is not None else 'missing'} != {len(expect)}",
                                    dict(group=group, kind=kind))
                    else:
                        self.record(name, "auto_roundtrip", "ok", f"{len(expect)} bytes",
                                    dict(group=group, kind=kind))
        if do_bench and len(data) <= 2_000_000:
            bench_args = ["bench", "--codec", bench_codec or codec] + extra_args
            if multiblock_size:
                bench_args += ["--block-size", str(multiblock_size)]
            bench_args += ["--threads", "2", path]
            rb = self.cli(bench_args, timeout=max(self.timeout, 30))
            vb, db = classify(rb)
            if vb in ("trap", "crash", "timeout"):
                self.record(name, "bench", vb, db, dict(group=group, kind=kind))
            elif vb != "ok":
                self.record(name, "bench", "wrong_roundtrip", f"bench failed: {db}",
                            dict(group=group, kind=kind))
            elif b"round_trip: OK" not in rb["stdout"]:
                self.record(name, "bench", "wrong_roundtrip",
                            f"bench round_trip not OK: {rb['stdout'][-160:]!r}",
                            dict(group=group, kind=kind))
            else:
                self.record(name, "bench", "ok", "", dict(group=group, kind=kind))
        if do_info:
            r3 = self.cli(["info", enc_path])
            v3, d3 = classify(r3)
            if v3 in ("trap", "crash", "timeout"):
                self.record(name, "info", v3, d3, dict(group=group, kind=kind))
            elif v3 != "ok":
                self.record(name, "info", "clean_fail", d3, dict(group=group, kind=kind))
            else:
                self.record(name, "info", "ok", "", dict(group=group, kind=kind))
        if do_stdio and len(data) <= 200_000:
            r4 = self.cli(["enc", "--codec", codec] + extra_args + ["-", "-"], stdin_data=data)
            v4, d4 = classify(r4)
            if v4 in ("trap", "crash", "timeout"):
                self.record(name, "enc_stdio", v4, d4, dict(group=group, kind=kind))
            elif v4 != "ok":
                self.record(name, "enc_stdio", "wrong_roundtrip", f"stdio enc failed: {d4}",
                            dict(group=group, kind=kind))
            else:
                r5 = self.cli(["dec"] + extra_args + ["-", "-"], stdin_data=r4["stdout"])
                v5, d5 = classify(r5)
                if v5 in ("trap", "crash", "timeout"):
                    self.record(name, "dec_stdio", v5, d5, dict(group=group, kind=kind))
                elif v5 != "ok":
                    self.record(name, "dec_stdio", "wrong_roundtrip", f"stdio dec failed: {d5}",
                                dict(group=group, kind=kind))
                elif r5["stdout"] != expect:
                    self.record(name, "dec_stdio", "silent_corruption", "stdio round-trip mismatch",
                                dict(group=group, kind=kind))
                else:
                    self.record(name, "stdio_roundtrip", "ok", "", dict(group=group, kind=kind))

    def run_invalid_codec(self, name, codec, path, data, group, kind, note,
                          extra_args=None, expect=None):
        extra_args = extra_args or []
        enc_path = os.path.join(self.tmp, name + ".ontz")
        dec_path = os.path.join(self.tmp, name + ".out")
        for p in (enc_path, dec_path):
            if os.path.exists(p):
                os.unlink(p)
        r = self.cli(["enc", "--codec", codec] + extra_args + [path, enc_path])
        v, d = classify(r)
        if v in ("trap", "crash", "timeout"):
            self.record(name, "enc", v, d, dict(group=group, kind=kind, note=note))
            return
        if v == "clean_fail":
            self.record(name, "enc", "clean_fail", d, dict(group=group, kind=kind, note=note))
            return
        if not os.path.exists(enc_path):
            self.record(name, "enc", "clean_fail", "exit 0 but no output file",
                        dict(group=group, kind=kind, note=note))
            return
        r2 = self.cli(["dec"] + extra_args + [enc_path, dec_path])
        v2, d2 = classify(r2)
        if v2 in ("trap", "crash", "timeout"):
            self.record(name, "dec", v2, d2, dict(group=group, kind=kind, note=note))
            return
        if v2 != "ok":
            self.record(name, "enc+dec", "accepted_invalid",
                        f"enc accepted, dec failed cleanly: {d2}",
                        dict(group=group, kind=kind, note=note))
            return
        out = open(dec_path, "rb").read() if os.path.exists(dec_path) else b""
        ok = (out == data) or (expect is not None and out == expect)
        if ok:
            self.record(name, "enc+dec", "accepted_invalid",
                        "accepted and round-tripped losslessly",
                        dict(group=group, kind=kind, note=note))
        else:
            self.record(name, "enc+dec", "silent_corruption",
                        f"accepted invalid input, decoded {len(out)} != {len(data)} bytes",
                        dict(group=group, kind=kind, note=note))

    def run_pod5_case(self, c):
        name = c["name"]
        data = open(c["path"], "rb").read()
        if c["kind"] == "valid":
            self.run_valid_codec(name, "pod5", c["path"], data, "pod5", c["kind"], c["note"],
                                 multiblock_size=None)
        else:
            self.run_invalid_codec(name, "pod5", c["path"], data, "pod5", c["kind"], c["note"])

    def run_bam_case(self, c):
        name = c["name"]
        data = open(c["path"], "rb").read()
        expect = open(c["expect_path"], "rb").read() if c.get("expect_path") else data
        if self._supports_codec("bam2"):
            if c["kind"] == "valid":
                self.run_valid_codec(name + ":bam2", "bam2", c["path"], data, "bam", c["kind"],
                                     c["note"], expect=expect, multiblock_size="65536",
                                     do_auto=False, do_info=False, do_stdio=True)
            else:
                self.run_invalid_codec(name + ":bam2", "bam2", c["path"], data, "bam", c["kind"],
                                       c["note"], expect=expect)
        if c["kind"] == "valid":
            self.run_valid_codec(name, "bam", c["path"], data, "bam", c["kind"], c["note"],
                                 expect=expect, multiblock_size="65536")
        else:
            self.run_invalid_codec(name, "bam", c["path"], data, "bam", c["kind"], c["note"],
                                   expect=expect)

    def run_vcf_case(self, c):
        name = c["name"]
        data = open(c["path"], "rb").read()
        expect = open(c["expect_path"], "rb").read() if c.get("expect_path") else data
        if c["kind"] == "valid":
            self.run_valid_codec(name, "vcf", c["path"], data, "vcf", c["kind"], c["note"],
                                 expect=expect, multiblock_size="65536")
        else:
            self.run_invalid_codec(name, "vcf", c["path"], data, "vcf", c["kind"], c["note"],
                                   expect=expect)

    def run_ref_case(self, c):
        name = c["name"]
        data = open(c["path"], "rb").read()
        ref_path = c["ref_path"]
        extra = ["--ref", ref_path]
        if c["kind"] == "valid":
            self.run_valid_codec(name, "fastq", c["path"], data, "ref", c["kind"], c["note"],
                                 extra_args=extra, multiblock_size="1024")
            enc_path = os.path.join(self.tmp, name + ".ontz")
            if os.path.exists(enc_path):
                wrong_ref = os.path.join(self.tmp, name + ".wrong.fa")
                open(wrong_ref, "wb").write(b">chr20\n" + (b"ACGT" * 1000) + b"\n")
                for label, args in [
                    ("dec_wrong_ref", ["dec", "--ref", wrong_ref, enc_path,
                                       os.path.join(self.tmp, name + ".wr.out")]),
                    ("dec_no_ref", ["dec", enc_path, os.path.join(self.tmp, name + ".nr.out")]),
                ]:
                    out_p = args[-1]
                    if os.path.exists(out_p):
                        os.unlink(out_p)
                    rr = self.cli(args)
                    vv, dd = classify(rr)
                    if vv in ("trap", "crash", "timeout"):
                        self.record(name, label, vv, dd, dict(group="ref", kind=c["kind"]))
                    elif vv == "ok":
                        out = open(out_p, "rb").read() if os.path.exists(out_p) else None
                        if out == data:
                            self.record(name, label, "ok", "round-trip ok (raw fallback)",
                                        dict(group="ref", kind=c["kind"]))
                        else:
                            self.record(name, label, "silent_corruption",
                                        f"decoded {len(out) if out is not None else 'missing'} != {len(data)}",
                                        dict(group="ref", kind=c["kind"]))
                    else:
                        self.record(name, label, "clean_fail", dd, dict(group="ref", kind=c["kind"]))
        else:
            self.run_invalid_codec(name, "fastq", c["path"], data, "ref", c["kind"], c["note"],
                                   extra_args=extra)

    def run_container_case(self, c):
        name = c["name"]
        data = open(c["path"], "rb").read()
        dec_path = os.path.join(self.tmp, name + ".out")
        if os.path.exists(dec_path):
            os.unlink(dec_path)
        r = self.cli(["dec", c["path"], dec_path])
        v, d = classify(r)
        if v in ("trap", "crash", "timeout"):
            self.record(name, "dec", v, d, dict(group="container", kind=c["kind"], note=c["note"]))
            return
        if c["kind"] == "valid":
            if v != "ok":
                self.record(name, "dec", "wrong_roundtrip", f"valid container rejected: {d}",
                            dict(group="container", kind=c["kind"], note=c["note"]))
                return
            out = open(dec_path, "rb").read() if os.path.exists(dec_path) else None
            exp = bytes.fromhex(c["expect_raw_hex"]) if "expect_raw_hex" in c else None
            if out is None:
                self.record(name, "dec", "wrong_roundtrip", "exit 0 but no output file",
                            dict(group="container", kind=c["kind"]))
            elif exp is not None and out != exp:
                self.record(name, "dec", "silent_corruption",
                            f"decoded {len(out)} bytes != expected {len(exp)} bytes",
                            dict(group="container", kind=c["kind"]))
            else:
                self.record(name, "dec", "ok", f"{len(out)} bytes", dict(group="container", kind=c["kind"]))
        else:
            if v == "clean_fail":
                self.record(name, "dec", "clean_fail", d, dict(group="container", kind=c["kind"], note=c["note"]))
            elif v == "ok":
                out = open(dec_path, "rb").read() if os.path.exists(dec_path) else b""
                exp = bytes.fromhex(c["expect_raw_hex"]) if "expect_raw_hex" in c else None
                if exp is not None and out != exp:
                    self.record(name, "dec", "silent_corruption",
                                f"accepted invalid container and produced wrong output "
                                f"({len(out)} vs {len(exp)} bytes)",
                                dict(group="container", kind=c["kind"], note=c["note"]))
                else:
                    self.record(name, "dec", "accepted_invalid",
                                f"accepted invalid container, output {len(out)} bytes",
                                dict(group="container", kind=c["kind"], note=c["note"]))
        # info must never trap/crash
        r2 = self.cli(["info", c["path"]])
        v2, d2 = classify(r2)
        if v2 in ("trap", "crash", "timeout"):
            self.record(name, "info", v2, d2, dict(group="container", kind=c["kind"], note=c["note"]))
        elif v2 == "ok" and c["kind"] == "invalid":
            self.record(name, "info", "accepted_invalid", "info exited 0 on invalid container",
                        dict(group="container", kind=c["kind"], note=c["note"]))
        else:
            self.record(name, "info", v2, d2, dict(group="container", kind=c["kind"], note=c["note"]))


    def run_raw_case(self, c):
        name = c["name"]
        data = open(c["path"], "rb").read()
        for codec in ("store", "delta", "auto"):
            tag = f"{name}:{codec}"
            enc_path = os.path.join(self.tmp, f"{name}.{codec}.ontz")
            dec_path = os.path.join(self.tmp, f"{name}.{codec}.out")
            for p in (enc_path, dec_path):
                if os.path.exists(p):
                    os.unlink(p)
            r = self.cli(["enc", "--codec", codec, "--block-size", "1024", "--threads", "2",
                          c["path"], enc_path])
            v, d = classify(r)
            if v in ("trap", "crash", "timeout"):
                self.record(tag, "enc", v, d, dict(group="raw", kind="valid", note=c["note"]))
                continue
            if v != "ok":
                self.record(tag, "enc", "wrong_roundtrip", f"valid input rejected: {d}",
                            dict(group="raw", kind="valid", note=c["note"]))
                continue
            enc_bytes = open(enc_path, "rb").read()
            try:
                parsed = ref.parse_container(enc_bytes)
                self.record(tag, "enc_container_spec", "ok",
                            f"blocks={len(parsed['blocks'])} index={parsed['has_index']}",
                            dict(group="raw", kind="valid", size=len(enc_bytes)))
            except Exception as e:
                self.record(tag, "enc_container_spec", "spec_mismatch",
                            f"ref parser rejects encoder output: {e}",
                            dict(group="raw", kind="valid", size=len(enc_bytes)))
            r2 = self.cli(["dec", "--threads", "2", enc_path, dec_path])
            v2, d2 = classify(r2)
            if v2 in ("trap", "crash", "timeout"):
                self.record(tag, "dec", v2, d2, dict(group="raw", kind="valid"))
                continue
            if v2 != "ok":
                self.record(tag, "dec", "wrong_roundtrip", f"decode failed: {d2}",
                            dict(group="raw", kind="valid"))
                continue
            out = open(dec_path, "rb").read() if os.path.exists(dec_path) else None
            if out != data:
                self.record(tag, "roundtrip", "silent_corruption",
                            f"decoded {len(out) if out is not None else 'missing'} != {len(data)} bytes",
                            dict(group="raw", kind="valid"))
            else:
                self.record(tag, "roundtrip", "ok", f"{len(data)} bytes", dict(group="raw", kind="valid"))
            # info
            r3 = self.cli(["info", enc_path])
            v3, d3 = classify(r3)
            if v3 in ("trap", "crash", "timeout"):
                self.record(tag, "info", v3, d3, dict(group="raw", kind="valid"))
            elif v3 != "ok":
                self.record(tag, "info", "clean_fail", d3, dict(group="raw", kind="valid"))
            else:
                self.record(tag, "info", "ok", "", dict(group="raw", kind="valid"))
            # bench
            rb = self.cli(["bench", "--codec", codec, "--block-size", "1024", "--threads", "2",
                           c["path"]], timeout=max(self.timeout, 30))
            vb, db = classify(rb)
            if vb in ("trap", "crash", "timeout"):
                self.record(tag, "bench", vb, db, dict(group="raw", kind="valid"))
            elif vb != "ok":
                self.record(tag, "bench", "wrong_roundtrip", f"bench failed: {db}",
                            dict(group="raw", kind="valid"))
            elif b"round_trip: OK" not in rb["stdout"]:
                self.record(tag, "bench", "wrong_roundtrip",
                            f"bench round_trip not OK: {rb['stdout'][-200:]!r}",
                            dict(group="raw", kind="valid"))
            else:
                self.record(tag, "bench", "ok", "", dict(group="raw", kind="valid"))
            # stdio round-trip for small inputs
            if len(data) <= 200_000:
                r4 = self.cli(["enc", "--codec", codec, "-", "-"], stdin_data=data)
                v4, d4 = classify(r4)
                if v4 in ("trap", "crash", "timeout"):
                    self.record(tag, "enc_stdio", v4, d4, dict(group="raw", kind="valid"))
                elif v4 != "ok":
                    self.record(tag, "enc_stdio", "wrong_roundtrip", f"stdio enc failed: {d4}",
                                dict(group="raw", kind="valid"))
                else:
                    r5 = self.cli(["dec", "-", "-"], stdin_data=r4["stdout"])
                    v5, d5 = classify(r5)
                    if v5 in ("trap", "crash", "timeout"):
                        self.record(tag, "dec_stdio", v5, d5, dict(group="raw", kind="valid"))
                    elif v5 != "ok":
                        self.record(tag, "dec_stdio", "wrong_roundtrip", f"stdio dec failed: {d5}",
                                    dict(group="raw", kind="valid"))
                    elif r5["stdout"] != data:
                        self.record(tag, "dec_stdio", "silent_corruption", "stdio mismatch",
                                    dict(group="raw", kind="valid"))
                    else:
                        self.record(tag, "stdio_roundtrip", "ok", "", dict(group="raw", kind="valid"))

    def run_cli_cases(self):
        """CLI misuse, pipes, broken pipe, extreme flags."""
        # nonexistent input
        r = self.cli(["dec", os.path.join(self.tmp, "does-not-exist.ontz"), os.path.join(self.tmp, "x")])
        v, d = classify(r)
        self.record("cli_nonexistent_input", "dec", "clean_fail" if v == "clean_fail" else v, d)
        r = self.cli(["enc", "--codec", "store", os.path.join(self.tmp, "nope"), os.path.join(self.tmp, "x")])
        v, d = classify(r)
        self.record("cli_nonexistent_input", "enc", "clean_fail" if v == "clean_fail" else v, d)
        # directory as input
        r = self.cli(["dec", self.tmp, os.path.join(self.tmp, "x")])
        v, d = classify(r)
        self.record("cli_directory_input", "dec", "clean_fail" if v == "clean_fail" else v, d)
        # unknown codec
        raw = os.path.join(self.tmp, "raw.bin")
        open(raw, "wb").write(b"hello world" * 10)
        r = self.cli(["enc", "--codec", "bogus", raw, os.path.join(self.tmp, "x.ontz")])
        v, d = classify(r)
        self.record("cli_unknown_codec", "enc", "clean_fail" if v == "clean_fail" else v, d)
        # extreme block sizes
        for bs in ["0", "1", "2", "3", "7", "15", "16", "17", "64", "4294967295", "99999999999999999999"]:
            out = os.path.join(self.tmp, f"bs_{bs}.ontz")
            r = self.cli(["enc", "--codec", "store", "--block-size", bs, raw, out])
            v, d = classify(r)
            if v in ("trap", "crash", "timeout"):
                self.record(f"cli_block_size_{bs}", "enc", v, d)
            elif v == "ok":
                r2 = self.cli(["dec", out, out + ".dec"])
                v2, d2 = classify(r2)
                if v2 in ("trap", "crash", "timeout"):
                    self.record(f"cli_block_size_{bs}", "dec", v2, d2)
                elif v2 == "ok" and open(out + ".dec", "rb").read() != open(raw, "rb").read():
                    self.record(f"cli_block_size_{bs}", "roundtrip", "silent_corruption", "mismatch")
                else:
                    self.record(f"cli_block_size_{bs}", "enc+dec", v2 if v2 != "ok" else "ok", d2)
            else:
                self.record(f"cli_block_size_{bs}", "enc", "clean_fail", d)
        # extreme threads
        for th in ["0", "1", "2", "1000", "99999999999999999999", "-1", "abc"]:
            out = os.path.join(self.tmp, f"th_{th}.ontz")
            r = self.cli(["enc", "--codec", "store", "--threads", th, raw, out])
            v, d = classify(r)
            if v in ("trap", "crash", "timeout"):
                self.record(f"cli_threads_{th}", "enc", v, d)
            elif v == "ok":
                r2 = self.cli(["dec", out, out + ".dec"])
                v2, d2 = classify(r2)
                if v2 in ("trap", "crash", "timeout"):
                    self.record(f"cli_threads_{th}", "dec", v2, d2)
                elif v2 == "ok" and open(out + ".dec", "rb").read() != open(raw, "rb").read():
                    self.record(f"cli_threads_{th}", "roundtrip", "silent_corruption", "mismatch")
                else:
                    self.record(f"cli_threads_{th}", "enc+dec", v2 if v2 != "ok" else "ok", d2)
            else:
                self.record(f"cli_threads_{th}", "enc", "clean_fail", d)
        # missing args / unknown subcommand
        for args, label in [([], "no_args"), (["bogus"], "unknown_subcommand"),
                            (["enc"], "enc_no_args"), (["dec"], "dec_no_args"),
                            (["info"], "info_no_args"), (["enc", "--codec"], "enc_missing_codec_value")]:
            r = self.cli(args, stdin_data=b"")
            v, d = classify(r)
            self.record(f"cli_{label}", "run", v if v in ("trap", "crash", "timeout") else
                        ("clean_fail" if v == "clean_fail" else "ok"), d)
        # broken pipe: dec a valid container to stdout, close reader after 1 byte
        base = os.path.join(self.tmp, "pipe_base.ontz")
        r = self.cli(["enc", "--codec", "store", raw, base])
        if r["rc"] == 0 and os.path.exists(base):
            for cmd_label, cmd in [
                ("dec_pipe_head", f"{self.bin} dec {base} - | head -c 1 >/dev/null"),
                ("enc_pipe_head", f"{self.bin} enc --codec store {raw} - | head -c 1 >/dev/null"),
            ]:
                p = subprocess.run(["bash", "-c", cmd], capture_output=True, timeout=self.timeout)
                err = p.stderr.decode("utf-8", "replace")
                # bash pipeline exit code is head's (0); check stderr for trap markers
                if any(m in err for m in TRAP_MARKERS):
                    self.record(cmd_label, "pipe", "trap", err.strip()[:300])
                else:
                    self.record(cmd_label, "pipe", "ok", f"pipeline rc={p.returncode} stderr={err.strip()[:120]}")
        # selftest
        r = self.cli(["selftest"])
        v, d = classify(r)
        self.record("cli_selftest", "selftest", v if v in ("trap", "crash", "timeout") else
                    ("ok" if v == "ok" else "clean_fail"), d)

    def run_group(self, group):
        manifest = json.load(open(os.path.join(self.cases_dir, "manifest.json")))
        for c in manifest:
            if group != "all" and c["group"] != group:
                continue
            if c["group"] in ("signal", "fastq"):
                self.run_signal_or_fastq_case(c)
            elif c["group"] == "pod5":
                self.run_pod5_case(c)
            elif c["group"] == "bam":
                self.run_bam_case(c)
            elif c["group"] == "vcf":
                self.run_vcf_case(c)
            elif c["group"] == "ref":
                self.run_ref_case(c)
            elif c["group"] == "container":
                self.run_container_case(c)
            elif c["group"] == "raw":
                self.run_raw_case(c)
        if group in ("cli", "all"):
            self.run_cli_cases()


def summarize(results):
    counts = {}
    for r in results:
        counts[r["verdict"]] = counts.get(r["verdict"], 0) + 1
    return counts


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default=os.path.join(ROOT, "build", "ontzip"))
    ap.add_argument("--cases", default=os.path.join(HERE, "..", "build", "cases"))
    ap.add_argument("--group", default="all",
                    choices=["signal", "fastq", "pod5", "bam", "vcf", "ref", "container", "raw", "cli", "all"])
    ap.add_argument("--timeout", type=float, default=20.0)
    ap.add_argument("--out", default=os.path.join(HERE, "..", "build", "results.json"))
    ap.add_argument("--verbose", action="store_true")
    args = ap.parse_args()
    runner = Runner(args.bin, args.cases, timeout=args.timeout, verbose=args.verbose)
    print(f"bin: {args.bin} -> {runner.bin_version!r}")
    try:
        runner.run_group(args.group)
    finally:
        runner.cleanup()
    counts = summarize(runner.results)
    print("summary:", json.dumps(counts, sort_keys=True))
    os.makedirs(os.path.dirname(args.out), exist_ok=True)
    with open(args.out, "w") as f:
        json.dump(dict(bin=args.bin, bin_version=runner.bin_version, counts=counts,
                       results=runner.results), f, indent=1)
    print("wrote", args.out)
    bad = [r for r in runner.results if r["verdict"] in
           ("trap", "crash", "timeout", "silent_corruption", "wrong_roundtrip", "spec_mismatch")]
    if bad:
        print(f"\n{len(bad)} serious findings:")
        for r in bad[:80]:
            print(f"  [{r['verdict']}] {r['case']} :: {r['step']} :: {r['detail'][:160]}")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
