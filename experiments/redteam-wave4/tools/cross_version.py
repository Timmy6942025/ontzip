#!/usr/bin/env python3
"""Cross-version compatibility checks.

Decodes every fixture in golden/manifest.json with the current build and verifies:
  - fixture container SHA-256 matches the manifest
  - the independent reference parser accepts it (strict legacy max_codec=7 for
    codec IDs 0..7, Wave 4 max_codec=15 for new IDs)
  - `dec --threads 1` and `--threads 4` produce the exact raw SHA-256 recorded
    when the fixture was captured (old containers decode with the new build)
  - `info` succeeds and reports a valid footer for file-mode fixtures
  - legacy fixtures (SKAL decode-only, FQZ1, STORE, ...) still decode

Usage: cross_version.py [--bin PATH] [--out results.json]
"""
import argparse
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import common
import formats
import ref


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default=common.DEFAULT_BIN)
    ap.add_argument("--manifest", default=os.path.join(common.GOLDEN_DIR, "manifest.json"))
    ap.add_argument("--out", default=os.path.join(common.PKG, "results", "cross_version.json"))
    ap.add_argument("--verbose", action="store_true")
    args = ap.parse_args()
    cli = common.Cli(args.bin, timeout=60)
    sink = common.Sink(verbose=args.verbose)
    if not os.path.exists(args.manifest):
        print(f"error: manifest not found: {args.manifest} (run gen_golden.py first)", file=sys.stderr)
        return 2
    manifest = json.load(open(args.manifest))
    gdir = os.path.dirname(args.manifest)
    results = []
    for fx in manifest["fixtures"]:
        name = fx["name"]
        path = os.path.join(gdir, fx["file"])
        serious = []
        if not os.path.exists(path):
            sink.add("cross_version", name, "fixture", "wrong_roundtrip", "fixture file missing")
            results.append(dict(name=name, status="fail", reason="missing"))
            continue
        container = common.read_file(path)
        if common.sha256(container) != fx["container_sha256"]:
            serious.append(("fixture_sha", "determinism_mismatch", "fixture bytes changed"))
        # reference parser: strict legacy view for old codec IDs, Wave 4 view otherwise
        try:
            max_codec = 7 if fx["codec_id"] <= 7 else 15
            p = ref.parse_container(container, max_codec=max_codec)
            blocks = len(p["blocks"])
        except Exception as e:
            serious.append(("ref_parse", "spec_mismatch", f"ref parser rejects: {e}"))
            blocks = None
        # decode at 1T and 4T
        entry = {"ref": "fasta"} if fx.get("ref_required") else {}
        tmpdir = common.tmpdir("rt4-xver-")
        try:
            ref_path = None
            if fx.get("ref_required"):
                if fx.get("ref_file"):
                    ref_path = os.path.join(gdir, fx["ref_file"])
                else:
                    ref_path = os.path.join(tmpdir, "ref.fa")
                    common.write_file(ref_path, formats.bam_ref_fasta(1000))
            for th in (1, 4):
                r = common.decode_entry(cli, entry, container, tmpdir, ref_path=ref_path,
                                        timeout=60, threads=th)
                v, d = common.classify(r)
                if v != "ok":
                    serious.append((f"dec_{th}t", "wrong_roundtrip", d))
                elif common.sha256(r["stdout"]) != fx["raw_sha256"]:
                    serious.append((f"dec_{th}t", "silent_corruption",
                                    f"decoded sha {common.sha256(r['stdout'])[:12]} != {fx['raw_sha256'][:12]}"))
        finally:
            common.cleanup(tmpdir)
        # info
        ri = cli.run(["info", path], timeout=30)
        vi, di = common.classify(ri)
        if vi != "ok":
            serious.append(("info", "wrong_roundtrip", di))
        elif not fx.get("stream_mode") and fx["codec_id"] != 13 and b"footer: valid" not in ri["stdout"] and blocks:
            serious.append(("info_footer", "spec_mismatch", "footer not reported valid"))
        for step, verdict, detail in serious:
            sink.add("cross_version", name, step, verdict, detail)
        status = "pass" if not serious else "fail"
        sink.add("cross_version", name, "decode",
                 "ok" if status == "pass" else "wrong_roundtrip",
                 f"codec={fx['codec_alias']} id={fx['codec_id']} magic={fx['payload_magic']} "
                 f"blocks={blocks} legacy={fx['legacy']} stream={fx['stream_mode']} "
                 f"raw={fx['raw_bytes']}B")
        results.append(dict(name=name, status=status, codec_alias=fx["codec_alias"],
                            codec_id=fx["codec_id"], payload_magic=fx["payload_magic"],
                            legacy=fx["legacy"], stream_mode=fx["stream_mode"],
                            blocks=blocks, raw_bytes=fx["raw_bytes"],
                            serious=[dict(step=s, verdict=v, detail=d) for s, v, d in serious]))
        print(f"cross_version {name}: {status} ({fx['codec_alias']} magic={fx['payload_magic']} blocks={blocks})")

    out = dict(bin=args.bin, manifest=args.manifest, summary=sink.summary(), results=results)
    common.write_json(args.out, out)
    print("summary:", json.dumps(sink.summary(), sort_keys=True))
    print("wrote", args.out)
    return 1 if sink.serious() else 0


if __name__ == "__main__":
    sys.exit(main())
