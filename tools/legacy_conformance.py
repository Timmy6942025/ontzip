#!/usr/bin/env python3
"""Legacy ONTZ payload compatibility conformance runner.

Reads tests/fixtures/legacy/manifest.json and verifies every golden fixture with
the current build:
  - container and expected raw SHA-256 / size match the manifest
  - `dec --threads 1` and `dec --threads 4` (with `--ref` when required) produce
    the exact expected raw bytes
  - `info --json` reports the expected payload magic/version (or SF metadata)
  - `verify` succeeds
  - `codecs --json` registers the payload magic/version with the expected
    legacy-decode vs current status

Writes docs/conformance/legacy_fixtures.json and legacy_fixtures.md.
"""
import argparse
import datetime
import hashlib
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def run(cmd, timeout=120):
    p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=timeout)
    return p.returncode, p.stdout, p.stderr


def main(argv=None):
    ap = argparse.ArgumentParser(description="ONTZ legacy payload compatibility conformance")
    ap.add_argument("--project", default=str(Path(__file__).resolve().parent.parent))
    ap.add_argument("--bin", default="build/ontzip")
    ap.add_argument("--manifest", default="tests/fixtures/legacy/manifest.json")
    ap.add_argument("--out-dir", default="docs/conformance")
    ap.add_argument("--quiet", action="store_true")
    args = ap.parse_args(argv)

    project = Path(args.project).resolve()
    os.chdir(project)
    bin_path = Path(args.bin)
    if not bin_path.is_absolute():
        bin_path = project / bin_path
    manifest_path = Path(args.manifest)
    if not manifest_path.is_absolute():
        manifest_path = project / manifest_path
    out_dir = Path(args.out_dir)
    if not out_dir.is_absolute():
        out_dir = project / out_dir
    out_dir.mkdir(parents=True, exist_ok=True)

    manifest = json.loads(manifest_path.read_text())
    fixtures = manifest["fixtures"]
    base = manifest_path.parent

    rc, out, err = run([str(bin_path), "codecs", "--json"])
    if rc != 0:
        print(f"error: codecs --json failed: {err.decode(errors='replace')}", file=sys.stderr)
        return 2
    registry = json.loads(out)
    magic_defs = registry.get("magics", [])
    codec_ids = {c.get("id") for c in registry.get("codecs", [])}

    entries = []
    failures = 0
    tmpdir = tempfile.mkdtemp(prefix="ontz-legacy-conf-")
    for fx in fixtures:
        name = fx["name"]
        fx_path = base / fx["file"]
        raw_path = base / fx["raw_file"]
        ref_path = base / fx["ref_file"] if fx.get("ref_required") and fx.get("ref_file") else None
        entry = {
            "name": name,
            "file": fx["file"],
            "codec_id": fx["codec_id"],
            "container_codec_id": fx.get("container_codec_id", fx["codec_id"]),
            "codec": fx["codec"],
            "payload_magic": fx["payload_magic"],
            "payload_version": fx["payload_version"],
            "legacy": fx["legacy"],
            "decode_only": fx["decode_only"],
            "expected_compat": fx["expected_compat"],
            "ref_required": fx["ref_required"],
            "source_commit": fx["source_commit"],
            "checks": {},
            "status": "pass",
            "error": "",
        }
        errors = []

        def check(key, ok, detail=""):
            entry["checks"][key] = {"status": "pass" if ok else "fail", "detail": detail}
            if not ok:
                errors.append(f"{key}: {detail}")

        if not fx_path.is_file():
            check("fixture_file", False, "missing")
            entry["status"] = "fail"
            entry["error"] = "; ".join(errors)
            failures += 1
            entries.append(entry)
            continue
        container = fx_path.read_bytes()
        check("container_sha256", sha256(container) == fx["container_sha256"] and len(container) == fx["container_bytes"],
              f"{len(container)} B sha256 {sha256(container)[:16]}…")
        if not raw_path.is_file():
            check("raw_file", False, "missing")
        else:
            raw = raw_path.read_bytes()
            check("raw_sha256", sha256(raw) == fx["raw_sha256"] and len(raw) == fx["raw_bytes"],
                  f"{len(raw)} B sha256 {sha256(raw)[:16]}…")
            for th in (1, 4):
                outp = os.path.join(tmpdir, f"{name}.{th}.out")
                cmd = [str(bin_path), "dec", "--threads", str(th)]
                if ref_path is not None:
                    cmd += ["--ref", str(ref_path)]
                cmd += [str(fx_path), outp]
                rc, out, err = run(cmd)
                if rc != 0 or not os.path.exists(outp):
                    check(f"dec_{th}t", False, f"rc={rc} {err.decode(errors='replace').strip()[:120]}")
                else:
                    dec = Path(outp).read_bytes()
                    check(f"dec_{th}t", sha256(dec) == fx["raw_sha256"] and len(dec) == fx["raw_bytes"],
                          f"{len(dec)} B sha256 {sha256(dec)[:16]}…")
                    os.unlink(outp)

        rc, out, err = run([str(bin_path), "info", "--json", str(fx_path)])
        if rc != 0:
            check("info", False, f"rc={rc} {err.decode(errors='replace').strip()[:120]}")
        else:
            try:
                info = json.loads(out)
            except json.JSONDecodeError as e:
                info = None
                check("info", False, f"bad json: {e}")
            if info is not None:
                if fx["codec_id"] == 13:
                    ok = (info.get("codec") == "signal-sf" and info.get("file_bytes") == fx["container_bytes"]
                          and info.get("blocks", 0) > 0)
                    check("info", ok, f"codec={info.get('codec')} blocks={info.get('blocks')} file_bytes={info.get('file_bytes')}")
                else:
                    fmt = info.get("format", {})
                    blocks = info.get("blocks", [])
                    cont = info.get("container", {})
                    want_cid = fx.get("container_codec_id", fx["codec_id"])
                    ok = (fmt.get("payload_magic") == fx["payload_magic"]
                          and len(blocks) > 0 and blocks[0].get("payload_version") == fx["payload_version"]
                          and cont.get("codec_id") == want_cid)
                    check("info", ok,
                          f"magic={fmt.get('payload_magic')} ver={blocks[0].get('payload_version') if blocks else None} codec_id={cont.get('codec_id')}")

        vcmd = [str(bin_path), "verify"]
        if ref_path is not None:
            vcmd += ["--ref", str(ref_path)]
        vcmd += [str(fx_path)]
        rc, out, err = run(vcmd)
        check("verify", rc == 0, f"rc={rc} {err.decode(errors='replace').strip()[:120]}")

        matches = [m for m in magic_defs
                   if m.get("magic") == fx["payload_magic"] and m.get("codec_id") == fx["codec_id"]
                   and m.get("version") == fx["payload_version"]]
        if not matches:
            check("registry", False, "magic/version not registered")
        else:
            status = matches[0].get("status")
            compat = "legacy" if status == "legacy-decode" else "ok"
            ok = (compat == fx["expected_compat"] and fx["codec_id"] in codec_ids)
            check("registry", ok, f"status={status} compat={compat} codec_present={fx['codec_id'] in codec_ids}")

        if errors:
            entry["status"] = "fail"
            entry["error"] = "; ".join(errors)
            failures += 1
        entries.append(entry)
        if not args.quiet:
            print(f"[{'PASS' if entry['status'] == 'pass' else 'FAIL'}] {name}: "
                  f"codec={fx['codec_id']} magic={fx['payload_magic']} v{fx['payload_version']} "
                  f"legacy={fx['legacy']} {entry['error']}")

    try:
        os.rmdir(tmpdir)
    except OSError:
        pass

    build_path = bin_path
    build_info = {}
    if build_path.is_file():
        build_info = {
            "path": str(build_path.relative_to(project)) if build_path.is_relative_to(project) else str(build_path),
            "sha256": sha256(build_path.read_bytes()),
            "size": build_path.stat().st_size,
        }
    doc = {
        "schema": 1,
        "updated_at": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "project": ".",
        "manifest": str(manifest_path.relative_to(project)) if manifest_path.is_relative_to(project) else str(manifest_path),
        "build": build_info,
        "summary": {
            "total": len(entries),
            "passed": len(entries) - failures,
            "failed": failures,
            "legacy": sum(1 for e in entries if e["legacy"]),
            "current": sum(1 for e in entries if not e["legacy"]),
        },
        "entries": entries,
    }
    (out_dir / "legacy_fixtures.json").write_text(json.dumps(doc, indent=2) + "\n")

    lines = []
    lines.append("# ONTZ legacy payload compatibility conformance")
    lines.append("")
    lines.append(f"Generated: {doc['updated_at']}  ")
    if build_info:
        lines.append(f"Build: `{build_info['path']}` sha256 `{build_info['sha256'][:16]}…` ({build_info['size']:,} B)  ")
    lines.append(f"Manifest: `{doc['manifest']}`  ")
    lines.append(f"Fixtures: {doc['summary']['total']} ({doc['summary']['legacy']} legacy decode-only, {doc['summary']['current']} current) — "
                 f"{doc['summary']['passed']} passed, {doc['summary']['failed']} failed  ")
    lines.append("")
    lines.append("Every fixture is checked for container/raw SHA-256, byte-exact decode at 1T and 4T, "
                 "`info` payload magic/version, `verify`, and registry compatibility status.")
    lines.append("")
    lines.append("| Fixture | Codec | Magic | Ver | Legacy | 1T | 4T | Info | Verify | Registry | Status |")
    lines.append("|---|---|---|---:|---|---|---|---|---|---|---|")
    for e in entries:
        c = e["checks"]
        def cell(k):
            v = c.get(k)
            if not v:
                return "—"
            return "PASS" if v["status"] == "pass" else "FAIL"
        cid_txt = f"{e['codec_id']}" if e['container_codec_id'] == e['codec_id'] else f"{e['codec_id']}; container {e['container_codec_id']}"
        lines.append(f"| `{e['name']}` | {e['codec']} ({cid_txt}) | `{e['payload_magic']}` | {e['payload_version']} | "
                     f"{'yes' if e['legacy'] else 'no'} | {cell('dec_1t')} | {cell('dec_4t')} | {cell('info')} | "
                     f"{cell('verify')} | {cell('registry')} | {e['status'].upper()} |")
    lines.append("")
    if failures:
        lines.append("## Failures")
        lines.append("")
        for e in entries:
            if e["status"] != "pass":
                lines.append(f"- `{e['name']}`: {e['error']}")
        lines.append("")
    else:
        lines.append("_No failures._")
        lines.append("")
    (out_dir / "legacy_fixtures.md").write_text("\n".join(lines) + "\n")

    if not args.quiet:
        print(f"summary: {json.dumps(doc['summary'], sort_keys=True)}")
        print(f"wrote {out_dir / 'legacy_fixtures.json'}")
        print(f"wrote {out_dir / 'legacy_fixtures.md'}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
