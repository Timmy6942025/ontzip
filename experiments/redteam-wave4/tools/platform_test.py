#!/usr/bin/env python3
"""Platform-feature probes for Wave 4.

Probes the CLI for the platform features tracked in spec/registry.json
(info --json, profiles, index, recover, verify, extract) and exercises each one
when present; records `skipped` with a reason when the feature has not landed yet.
Also checks the platform-adjacent features that exist today: info text, selftest,
bench round-trip, pod5-to-ontr, table enc/dec.

Usage: platform_test.py [--bin PATH] [--out results.json]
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


def make_containers(cli, tmpdir):
    raw = b"platform feature test payload " * 200  # ~6 KB -> 3 blocks at 2 KB
    r = cli.run(["enc", "--codec", "store", "--block-size", "2048", "--threads", "2", "-", "-"],
                stdin_data=raw, timeout=30)
    v, d = common.classify(r)
    if v != "ok":
        return None, None, None, f"enc failed: {d}"
    good = r["stdout"]
    p = ref.parse_container(good)
    # corrupt block 1 payload (keep container framing valid: flip payload byte only)
    bad = bytearray(good)
    if len(p["blocks"]) > 1:
        off = p["blocks"][1]["offset"] + 40
        bad[off] ^= 0x01
    else:
        bad[-10] ^= 0x01
    good_path = os.path.join(tmpdir, "good.ontz")
    bad_path = os.path.join(tmpdir, "bad.ontz")
    common.write_file(good_path, good)
    common.write_file(bad_path, bytes(bad))
    return raw, good_path, bad_path, None


def probe_info_json(cli, raw, good_path, bad_path, sink):
    r = cli.run(["info", "--json", good_path], timeout=20)
    out = r["stdout"].decode("utf-8", "replace").strip()
    supported = r["rc"] == 0 and out.startswith("{")
    if not supported:
        sink.add("platform", "info_json", "probe", "skipped",
                 f"info --json not present (rc={r['rc']} stderr={r['stderr'].decode()[:80]!r})")
        return dict(feature="info_json", status="skipped")
    serious = []
    try:
        j = json.loads(out)
    except Exception as e:
        serious.append(("parse", "wrong_roundtrip", f"invalid JSON: {e}"))
        j = {}
    for key in ("schema_version", "header", "footer"):
        if key not in j:
            serious.append(("schema", "spec_mismatch", f"missing key {key}"))
    # corrupted container: must not trap; either JSON with valid=false or clean fail
    rb = cli.run(["info", "--json", bad_path], timeout=20)
    vb, db = common.classify(rb)
    if vb in ("trap", "crash", "timeout"):
        serious.append(("corrupt", vb, db))
    elif vb == "ok":
        try:
            jb = json.loads(rb["stdout"].decode())
            if jb == j:
                serious.append(("corrupt", "unexpected_accept", "corrupt container reported identical JSON"))
        except Exception:
            serious.append(("corrupt", "wrong_roundtrip", "info --json emitted invalid JSON on corrupt input"))
    for step, verdict, detail in serious:
        sink.add("platform", "info_json", step, verdict, detail)
    sink.add("platform", "info_json", "suite", "ok" if not serious else "wrong_roundtrip",
             f"keys={sorted(j.keys())[:8]}")
    return dict(feature="info_json", status="pass" if not serious else "fail",
                serious=[dict(step=s, verdict=v, detail=d) for s, v, d in serious])


def probe_profile(cli, raw, sink):
    r = cli.run(["enc", "--codec", "store", "--profile", "balanced", "-", "-"],
                stdin_data=raw[:1000], timeout=20)
    if r["rc"] != 0:
        sink.add("platform", "profile", "probe", "skipped",
                 f"--profile not present (rc={r['rc']} stderr={r['stderr'].decode()[:80]!r})")
        return dict(feature="profile", status="skipped")
    serious = []
    for prof in ("fast", "balanced", "max", "archive"):
        re_ = cli.run(["enc", "--codec", "store", "--profile", prof, "-", "-"],
                      stdin_data=raw[:1000], timeout=20)
        ve, de = common.classify(re_)
        if ve != "ok":
            serious.append((f"enc_{prof}", "wrong_roundtrip", de))
            continue
        rd = cli.run(["dec", "-", "-"], stdin_data=re_["stdout"], timeout=20)
        vd, dd = common.classify(rd)
        if vd != "ok" or rd["stdout"] != raw[:1000]:
            serious.append((f"dec_{prof}", "silent_corruption", dd or "round-trip mismatch"))
    # invalid profile must fail cleanly
    ri = cli.run(["enc", "--codec", "store", "--profile", "bogus", "-", "-"],
                 stdin_data=raw[:100], timeout=20)
    vi, di = common.classify(ri)
    if vi in ("trap", "crash", "timeout"):
        serious.append(("invalid_profile", vi, di))
    for step, verdict, detail in serious:
        sink.add("platform", "profile", step, verdict, detail)
    sink.add("platform", "profile", "suite", "ok" if not serious else "wrong_roundtrip",
             "profiles fast/balanced/max/archive round-trip")
    return dict(feature="profile", status="pass" if not serious else "fail",
                serious=[dict(step=s, verdict=v, detail=d) for s, v, d in serious])


def probe_subcommand(cli, name, raw, good_path, bad_path, tmpdir, sink):
    r = cli.run([name, "--help"], timeout=10)
    err = r["stderr"].decode("utf-8", "replace")
    if "unknown command" in err:
        sink.add("platform", name, "probe", "skipped",
                 f"subcommand `{name}` not present (planned Wave 4 platform feature)")
        return dict(feature=name, status="skipped")
    serious = []
    if name == "verify":
        rv = cli.run(["verify", good_path], timeout=20)
        vv, dv = common.classify(rv)
        if vv != "ok":
            serious.append(("valid", "wrong_roundtrip", dv))
        rb = cli.run(["verify", bad_path], timeout=20)
        vb, db = common.classify(rb)
        if vb in ("trap", "crash", "timeout"):
            serious.append(("corrupt", vb, db))
        elif vb == "ok":
            serious.append(("corrupt", "unexpected_accept", "verify accepted corrupt container"))
    elif name == "recover":
        out_p = os.path.join(tmpdir, "recovered.bin")
        rr = cli.run(["recover", bad_path, out_p], timeout=20)
        vr, dr = common.classify(rr)
        if vr in ("trap", "crash", "timeout"):
            serious.append(("corrupt", vr, dr))
        elif vr == "ok":
            if not os.path.exists(out_p):
                serious.append(("output", "wrong_roundtrip", "recover exited 0 without output"))
            else:
                rec = common.read_file(out_p)
                if len(rec) == 0:
                    serious.append(("output", "wrong_roundtrip", "recover produced empty output"))
        # valid container recover must round-trip
        out_g = os.path.join(tmpdir, "recovered_good.bin")
        rg = cli.run(["recover", good_path, out_g], timeout=20)
        vg, dg = common.classify(rg)
        if vg == "ok" and os.path.exists(out_g) and common.read_file(out_g) != raw:
            serious.append(("valid", "silent_corruption", "recover on valid container mismatch"))
    elif name == "index":
        idx_p = os.path.join(tmpdir, "good.ontzi")
        ri = cli.run(["index", good_path, idx_p], timeout=20)
        vi, di = common.classify(ri)
        if vi in ("trap", "crash", "timeout"):
            serious.append(("build", vi, di))
        elif vi == "ok":
            if not os.path.exists(idx_p):
                serious.append(("build", "wrong_roundtrip", "index exited 0 without output"))
            else:
                ib = common.read_file(idx_p)
                if not ib.startswith(b"ONTZI"):
                    serious.append(("magic", "spec_mismatch", f"index magic {ib[:8]!r}"))
        # corrupt container index must not trap
        ri2 = cli.run(["index", bad_path, idx_p + ".bad"], timeout=20)
        vi2, di2 = common.classify(ri2)
        if vi2 in ("trap", "crash", "timeout"):
            serious.append(("corrupt", vi2, di2))
    elif name == "extract":
        out_p = os.path.join(tmpdir, "extract.bin")
        re_ = cli.run(["extract", good_path, out_p], timeout=20)
        ve, de = common.classify(re_)
        if ve in ("trap", "crash", "timeout"):
            serious.append(("valid", ve, de))
    for step, verdict, detail in serious:
        sink.add("platform", name, step, verdict, detail)
    sink.add("platform", name, "suite", "ok" if not serious else "wrong_roundtrip",
             f"subcommand {name} present and exercised")
    return dict(feature=name, status="pass" if not serious else "fail",
                serious=[dict(step=s, verdict=v, detail=d) for s, v, d in serious])


def probe_existing(cli, raw, good_path, bad_path, tmpdir, sink):
    results = []
    # info text on valid + corrupt
    r = cli.run(["info", good_path], timeout=20)
    v, d = common.classify(r)
    if v != "ok" or b"footer: valid" not in r["stdout"]:
        sink.add("platform", "info_text", "valid", "wrong_roundtrip", d or "footer not valid")
        results.append(dict(feature="info_text", status="fail"))
    else:
        sink.add("platform", "info_text", "valid", "ok", "footer valid")
        results.append(dict(feature="info_text", status="pass"))
    rb = cli.run(["info", bad_path], timeout=20)
    vb, db = common.classify(rb)
    if vb in ("trap", "crash", "timeout"):
        sink.add("platform", "info_text", "corrupt", vb, db)
    elif vb == "ok" and b"footer: valid" in rb["stdout"]:
        # info does not read payloads by design; footer is still valid because we flipped payload only
        sink.add("platform", "info_text", "corrupt", "ok", "info does not read payloads (footer valid)")
    else:
        sink.add("platform", "info_text", "corrupt", "ok", "clean fail or footer invalid")
    # selftest
    rs = cli.run(["selftest"], timeout=60)
    vs, ds = common.classify(rs)
    stext = (rs["stdout"] + rs["stderr"]).decode("utf-8", "replace")
    if vs != "ok" or "selftest:" not in stext:
        sink.add("platform", "selftest", "run", "wrong_roundtrip", ds or stext[-120:])
        results.append(dict(feature="selftest", status="fail"))
    else:
        sink.add("platform", "selftest", "run", "ok", stext.strip().splitlines()[-1])
        results.append(dict(feature="selftest", status="pass"))
    # bench round-trip
    rb2 = cli.run(["bench", "--codec", "store", "--block-size", "2048", "--threads", "2", good_path],
                  timeout=30)
    vb2, db2 = common.classify(rb2)
    if vb2 != "ok" or b"round_trip: OK" not in rb2["stdout"]:
        sink.add("platform", "bench", "roundtrip", "wrong_roundtrip", db2 or rb2["stdout"][-120:].decode())
        results.append(dict(feature="bench", status="fail"))
    else:
        sink.add("platform", "bench", "roundtrip", "ok", "")
        results.append(dict(feature="bench", status="pass"))
    # pod5-to-ontr
    pod5, err = formats.generate("pod5")
    if not err:
        p5 = os.path.join(tmpdir, "tiny.pod5")
        ontr = os.path.join(tmpdir, "tiny.ontr")
        common.write_file(p5, pod5)
        rp = cli.run(["pod5-to-ontr", p5, ontr], timeout=30)
        vp, dp = common.classify(rp)
        if vp != "ok" or not os.path.exists(ontr):
            sink.add("platform", "pod5_to_ontr", "convert", "wrong_roundtrip", dp)
            results.append(dict(feature="pod5_to_ontr", status="fail"))
        else:
            try:
                ref.parse_ontr(common.read_file(ontr))
                sink.add("platform", "pod5_to_ontr", "convert", "ok", "valid ONTR output")
                results.append(dict(feature="pod5_to_ontr", status="pass"))
            except Exception as e:
                sink.add("platform", "pod5_to_ontr", "convert", "spec_mismatch", str(e))
                results.append(dict(feature="pod5_to_ontr", status="fail"))
    # table enc/dec
    pqt = formats.pqt0_bytes(16)
    rt = cli.run(["table", "enc", "--mode", "columnar", "-", "-"], stdin_data=pqt, timeout=30)
    vt, dt = common.classify(rt)
    if vt != "ok":
        sink.add("platform", "table", "enc", "wrong_roundtrip", dt)
        results.append(dict(feature="table", status="fail"))
    else:
        rtd = cli.run(["table", "dec", "-", "-"], stdin_data=rt["stdout"], timeout=30)
        vtd, dtd = common.classify(rtd)
        if vtd != "ok" or rtd["stdout"] != pqt:
            sink.add("platform", "table", "dec", "silent_corruption", dtd or "round-trip mismatch")
            results.append(dict(feature="table", status="fail"))
        else:
            sink.add("platform", "table", "roundtrip", "ok", f"{len(pqt)} B PQT0")
            results.append(dict(feature="table", status="pass"))
    return results


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default=common.DEFAULT_BIN)
    ap.add_argument("--out", default=os.path.join(common.PKG, "results", "platform.json"))
    args = ap.parse_args()
    cli = common.Cli(args.bin, timeout=30)
    reg = common.load_registry()
    sink = common.Sink()
    tmpdir = common.tmpdir("rt4-platform-")
    results = []
    try:
        raw, good_path, bad_path, err = make_containers(cli, tmpdir)
        if err:
            sink.add("platform", "setup", "encode", "wrong_roundtrip", err)
            print("setup failed:", err)
            return 1
        results.append(probe_info_json(cli, raw, good_path, bad_path, sink))
        results.append(probe_profile(cli, raw, sink))
        for feat in reg.get("platform_features", []):
            name = feat["name"]
            if name in ("info_json", "profile"):
                continue
            results.append(probe_subcommand(cli, name, raw, good_path, bad_path, tmpdir, sink))
        results += probe_existing(cli, raw, good_path, bad_path, tmpdir, sink)
    finally:
        common.cleanup(tmpdir)
    out = dict(bin=args.bin, summary=sink.summary(), results=results)
    common.write_json(args.out, out)
    print("summary:", json.dumps(sink.summary(), sort_keys=True))
    print("wrote", args.out)
    return 1 if sink.serious() else 0


if __name__ == "__main__":
    sys.exit(main())
