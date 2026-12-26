#!/usr/bin/env python3
"""Cross-check the Blood reference (build/redteam-ref) against the Python reference
on every generated case. Both are independent implementations of docs/SPEC.md."""
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import ref

ROOT = os.path.normpath(os.path.join(HERE, ".."))
CASES = os.path.join(ROOT, "build", "cases")
BIN = os.path.join(ROOT, "build", "redteam-ref")


def py_verdict(group, data):
    try:
        if group == "signal":
            s = ref.parse_ontr(data)
            return f"OK ontr reads={s['n_reads']} samples={s['total_samples']} bytes={len(data)}"
        if group == "container":
            s = ref.parse_container(data)
            return (f"OK ontz blocks={len(s['blocks'])} index={'true' if s['has_index'] else 'false'} "
                    f"comp={sum(b['comp_len'] for b in s['blocks'])} "
                    f"raw={sum(b['raw_len'] for b in s['blocks'])}")
    except Exception as e:
        return f"ERR {e}"
    return "SKIP"


def blood_verdict(path):
    r = subprocess.run([BIN, path], capture_output=True, text=True, timeout=30)
    return r.stdout.strip() or f"<no output rc={r.returncode} stderr={r.stderr.strip()[:200]}>"


def main():
    manifest = json.load(open(os.path.join(CASES, "manifest.json")))
    mismatches = 0
    checked = 0
    for c in manifest:
        if c["group"] == "fastq":
            continue
        data = open(c["path"], "rb").read()
        pv = py_verdict(c["group"], data)
        bv = blood_verdict(c["path"])
        checked += 1
        # Compare only OK/ERR prefix + counts; error names differ.
        pok = pv.startswith("OK")
        bok = bv.startswith("OK")
        if pok != bok or (pok and pv != bv):
            mismatches += 1
            print(f"MISMATCH {c['name']}: py={pv!r} blood={bv!r}")
    print(f"checked {checked} cases, mismatches {mismatches}")
    return 1 if mismatches else 0


if __name__ == "__main__":
    sys.exit(main())
