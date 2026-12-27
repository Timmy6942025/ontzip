#!/usr/bin/env python3
"""Wave 4 red-team orchestrator.

Runs the Wave 4 suites (corruption matrix, deterministic fuzzer, streaming /
determinism, cross-version golden fixtures, platform probes), optionally the
legacy red-team suite, and writes a combined JSON + Markdown report.

Usage:
  run_wave4.py [--bin PATH] [--suites corrupt,fuzz,stream,cross_version,platform]
               [--quick] [--with-legacy] [--out-dir results/]
"""
import argparse
import datetime
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import common

SUITES = {
    "corrupt": "corrupt.py",
    "fuzz": "fuzz_wave4.py",
    "stream": "stream_test.py",
    "cross_version": "cross_version.py",
    "platform": "platform_test.py",
    "audit": "audit_probe.py",
}


def run_suite(name, script, args, out_path):
    cmd = [sys.executable, os.path.join(HERE, script), "--bin", args.bin, "--out", out_path]
    if args.quick and name in ("corrupt", "fuzz", "stream", "audit"):
        cmd.append("--quick")
    if args.codecs and name in ("corrupt", "fuzz", "stream"):
        cmd += ["--codecs", args.codecs]
    print(f"\n=== suite {name}: {' '.join(cmd)}")
    p = subprocess.run(cmd, capture_output=False)
    data = None
    if os.path.exists(out_path):
        try:
            data = json.load(open(out_path))
        except Exception:
            data = None
    return dict(suite=name, rc=p.returncode, out=out_path, data=data)


def run_legacy_redteam(args, out_path):
    script = os.path.join(common.ROOT, "experiments", "redteam", "tools", "run_redteam.py")
    cases = os.path.join(common.ROOT, "experiments", "redteam", "build", "cases")
    if not os.path.exists(script) or not os.path.exists(cases):
        return dict(suite="legacy_redteam", rc=2, out=out_path, data=None,
                    error="legacy redteam harness or cases missing")
    cmd = [sys.executable, script, "--bin", args.bin, "--cases", cases, "--group", "all",
           "--out", out_path]
    print(f"\n=== suite legacy_redteam: {' '.join(cmd)}")
    p = subprocess.run(cmd, capture_output=False)
    data = None
    if os.path.exists(out_path):
        try:
            data = json.load(open(out_path))
        except Exception:
            data = None
    return dict(suite="legacy_redteam", rc=p.returncode, out=out_path, data=data)


def summarize_suite(res):
    d = res.get("data") or {}
    if res["suite"] == "legacy_redteam":
        counts = d.get("counts", {})
        serious = sum(v for k, v in counts.items()
                      if k in ("trap", "crash", "timeout", "silent_corruption",
                               "wrong_roundtrip", "spec_mismatch"))
        return dict(suite=res["suite"], rc=res["rc"], counts=counts, serious=serious,
                    total=sum(counts.values()))
    if res["suite"] == "audit":
        counts = d.get("counts", {})
        return dict(suite=res["suite"], rc=res["rc"], counts=counts,
                    serious=counts.get("defect", 0), total=sum(counts.values()))
    s = d.get("summary", {})
    return dict(suite=res["suite"], rc=res["rc"], counts=s.get("counts", {}),
                serious=s.get("serious", 0), total=s.get("total", 0))


def write_markdown(path, summary, build_info, suites):
    lines = []
    lines.append("# ONTZ Wave 4 red-team report")
    lines.append("")
    lines.append(f"Generated: {summary['generated_at']}")
    lines.append(f"Binary: `{summary['bin']}` sha256 `{build_info.get('sha256', '?')}` "
                 f"size {build_info.get('size', '?')} B")
    lines.append("")
    lines.append("## Summary")
    lines.append("")
    lines.append("| Suite | rc | total | serious | counts |")
    lines.append("|---|---:|---:|---:|---|")
    for s in summary["suites"]:
        lines.append(f"| {s['suite']} | {s['rc']} | {s['total']} | {s['serious']} | "
                     f"`{json.dumps(s['counts'], sort_keys=True)}` |")
    lines.append("")
    lines.append("## Per-codec results")
    lines.append("")
    for res in suites:
        d = res.get("data") or {}
        rows = d.get("results") or []
        if not rows:
            continue
        lines.append(f"### {res['suite']}")
        lines.append("")
        lines.append("| Codec / fixture | status | detail |")
        lines.append("|---|---|---|")
        for r in rows:
            name = r.get("alias") or r.get("name") or r.get("feature") or "?"
            status = r.get("status", "?")
            detail = ""
            if "counts" in r:
                detail = f"counts={r['counts']} container={r.get('container_bytes')}B"
            elif "file_counts" in r:
                detail = f"file={r['file_counts']} payload={r.get('payload_counts')}"
            elif "checks" in r:
                detail = f"stream={r['checks'].get('stream')} bs={r['checks'].get('block_sizes')}"
            elif "payload_magic" in r:
                detail = f"magic={r['payload_magic']} blocks={r.get('blocks')} legacy={r.get('legacy')}"
            elif "reason" in r:
                detail = r["reason"]
            elif "detail" in r:
                detail = r["detail"]
            lines.append(f"| {name} | {status} | {detail} |")
        lines.append("")
    lines.append("## Serious findings")
    lines.append("")
    any_serious = False
    for res in suites:
        d = res.get("data") or {}
        for r in d.get("results") or []:
            for s in r.get("serious", []) or []:
                any_serious = True
                lines.append(f"- **{res['suite']} / {r.get('alias') or r.get('name')}**: "
                             f"{s.get('step')} {s.get('verdict')} — {s.get('detail')}")
    if not any_serious:
        lines.append("None.")
    lines.append("")
    with open(path, "w") as f:
        f.write("\n".join(lines))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default=common.DEFAULT_BIN)
    ap.add_argument("--suites", default="corrupt,fuzz,stream,cross_version,platform,audit")
    ap.add_argument("--codecs", default="")
    ap.add_argument("--quick", action="store_true")
    ap.add_argument("--with-legacy", action="store_true")
    ap.add_argument("--out-dir", default=os.path.join(common.PKG, "results"))
    args = ap.parse_args()
    os.makedirs(args.out_dir, exist_ok=True)
    build_info = {}
    if os.path.exists(args.bin):
        b = common.read_file(args.bin)
        build_info = dict(sha256=common.sha256(b), size=len(b))
    suites = []
    for name in [x.strip() for x in args.suites.split(",") if x.strip()]:
        if name not in SUITES:
            print(f"unknown suite: {name}", file=sys.stderr)
            return 2
        out_path = os.path.join(args.out_dir, f"{name}.json")
        suites.append(run_suite(name, SUITES[name], args, out_path))
    if args.with_legacy:
        out_path = os.path.join(args.out_dir, "legacy_redteam.json")
        suites.append(run_legacy_redteam(args, out_path))

    summary = dict(
        generated_at=datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        bin=args.bin, build=build_info, quick=args.quick,
        suites=[summarize_suite(r) for r in suites],
    )
    summary["serious_total"] = sum(s["serious"] for s in summary["suites"])
    common.write_json(os.path.join(args.out_dir, "wave4_summary.json"), summary)
    write_markdown(os.path.join(args.out_dir, "wave4_report.md"), summary, build_info, suites)
    print("\n=== Wave 4 summary ===")
    for s in summary["suites"]:
        print(f"  {s['suite']}: rc={s['rc']} total={s['total']} serious={s['serious']} counts={s['counts']}")
    print(f"  serious_total={summary['serious_total']}")
    print("wrote", os.path.join(args.out_dir, "wave4_summary.json"))
    print("wrote", os.path.join(args.out_dir, "wave4_report.md"))
    return 1 if summary["serious_total"] else 0


if __name__ == "__main__":
    sys.exit(main())
