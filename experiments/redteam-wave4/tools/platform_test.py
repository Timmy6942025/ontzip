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
    for key in ("schema_version", "container", "footer"):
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
    sub = {"extract": "get-block", "corpus_ontc": "corpus"}.get(name, name)
    r = cli.run([sub, "--help"], timeout=10)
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
        re_ = cli.run(["get-block", good_path, "0", out_p], timeout=20)
        ve, de = common.classify(re_)
        if ve in ("trap", "crash", "timeout"):
            serious.append(("valid", ve, de))
        elif ve != "ok" or not os.path.exists(out_p) or os.path.getsize(out_p) == 0:
            serious.append(("valid", "wrong_roundtrip", de or "get-block produced no output"))
    elif name == "corpus_ontc":
        rs = cli.run(["corpus", "selftest"], timeout=30)
        vs, ds = common.classify(rs)
        if vs != "ok" or b"corpus selftest: OK" not in rs["stdout"]:
            serious.append(("selftest", "wrong_roundtrip", ds or rs["stdout"][-120:].decode()))
        a_p = os.path.join(tmpdir, "corpus_a.txt")
        b_p = os.path.join(tmpdir, "corpus_b.bin")
        common.write_file(a_p, b"hello corpus\n")
        common.write_file(b_p, bytes((i * 37 + 11) % 256 for i in range(1000)))
        arc = os.path.join(tmpdir, "tiny.ontc")
        rc = cli.run(["corpus", "create", a_p, b_p, arc, "--threads", "2"], timeout=60)
        vc, dc = common.classify(rc)
        if vc != "ok" or not os.path.exists(arc):
            serious.append(("create", "wrong_roundtrip", dc))
        else:
            for subcmd in ("info", "list"):
                rq = cli.run(["corpus", subcmd, arc], timeout=20)
                vq, dq = common.classify(rq)
                if vq != "ok":
                    serious.append((subcmd, "wrong_roundtrip", dq))
            rv = cli.run(["corpus", "verify", arc, "--threads", "2"], timeout=60)
            vv, dv = common.classify(rv)
            if vv != "ok" or b"verify: OK" not in rv["stdout"]:
                serious.append(("verify", "wrong_roundtrip", dv or rv["stdout"][-120:].decode()))
            out_a = os.path.join(tmpdir, "corpus_a.out")
            rx = cli.run(["corpus", "extract", arc, a_p, out_a, "--threads", "2"], timeout=30)
            vx, dx = common.classify(rx)
            if vx != "ok" or not os.path.exists(out_a) or common.read_file(out_a) != b"hello corpus\n":
                serious.append(("extract", "silent_corruption", dx or "extract mismatch"))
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



def probe_platform_v2(cli, raw, good_path, tmpdir, sink):
    """Platform v2 probes: .oidx v2, get-region/get-record/get-read, streaming
    recover/bam2sam/bench, PQT0 routing, streaming table, SF verify/stdin."""
    results = []

    def record(feature, ok, detail):
        sink.add("platform", feature, "suite", "ok" if ok else "wrong_roundtrip", detail)
        results.append(dict(feature=feature, status="pass" if ok else "fail", detail=detail))

    # ---- .oidx v2 + get-record/get-region/bam2sam on a BAM container
    bam = formats.bam_bytes(4, seed=3)
    bam_in = os.path.join(tmpdir, "v2.bam")
    common.write_file(bam_in, bam)
    bam_c = os.path.join(tmpdir, "v2_bam.ontz")
    r = cli.run(["enc", "--codec", "bam", "--block-size", "1024", bam_in, bam_c], timeout=30)
    v, d = common.classify(r)
    if v != "ok":
        record("oidx_v2", False, f"bam enc failed: {d}")
    else:
        idx = bam_c + ".oidx"
        ri = cli.run(["index", "build", bam_c, idx, "--index", "full"], timeout=30)
        vi, di = common.classify(ri)
        ok = vi == "ok" and os.path.exists(idx)
        detail = f"index build {vi}"
        if ok:
            rs = cli.run(["index", "show", idx, "--json"], timeout=20)
            try:
                j = json.loads(rs["stdout"].decode())
                ok = j.get("version") == 3 and j.get("format") == "bam" and j.get("n_records") == 4
                detail = f"version={j.get('version')} format={j.get('format')} records={j.get('n_records')} chroms={j.get('chroms')}"
            except Exception as e:
                ok = False
                detail = f"index show json: {e}"
        record("oidx_v2", ok, detail)

        rec_p = os.path.join(tmpdir, "v2_rec.bin")
        rr = cli.run(["get-record", bam_c, "0", rec_p], timeout=20)
        vr, dr = common.classify(rr)
        record("get_record", vr == "ok" and os.path.exists(rec_p) and os.path.getsize(rec_p) > 0,
               f"get-record rc={rr['rc']} bytes={os.path.getsize(rec_p) if os.path.exists(rec_p) else 0}")

        reg_p = os.path.join(tmpdir, "v2_reg.bin")
        rg = cli.run(["get-region", bam_c, "chr1", "0", "1000", reg_p], timeout=20)
        vg, dg = common.classify(rg)
        record("get_region", vg == "ok" and os.path.exists(reg_p) and os.path.getsize(reg_p) > 0,
               f"get-region rc={rg['rc']} bytes={os.path.getsize(reg_p) if os.path.exists(reg_p) else 0}")

        rb = cli.run(["bam2sam", bam_c, "-"], timeout=20)
        vb, db = common.classify(rb)
        ok = vb == "ok" and rb["stdout"].startswith(b"@HD")
        detail = f"bam2sam rc={rb['rc']} bytes={len(rb['stdout'])}"
        if ok:
            ref_p = os.path.join(tmpdir, "v2_ref.fa")
            common.write_file(ref_p, formats.bam_ref_fasta(1000))
            exp = common.expected_sam_for_bam(bam_in, ref_p)
            if exp is not None:
                ok = common.normalize_sam(rb["stdout"]) == exp
                detail += f" sam_match={ok}"
        record("bam2sam", ok, detail)

    # ---- POD5 get-read
    pod5 = formats.pod5_bytes()
    p5_in = os.path.join(tmpdir, "v2.pod5")
    common.write_file(p5_in, pod5)
    p5_c = os.path.join(tmpdir, "v2_p5.ontz")
    r = cli.run(["enc", "--codec", "pod5", p5_in, p5_c], timeout=30)
    v, d = common.classify(r)
    if v != "ok":
        record("get_read", False, f"pod5 enc failed: {d}")
    else:
        ri = cli.run(["index", "build", p5_c, p5_c + ".oidx"], timeout=30)
        vi, di = common.classify(ri)
        read_p = os.path.join(tmpdir, "v2_read.bin")
        rr = cli.run(["get-read", p5_c, "00000000-0000-0000-0000-000000004000", read_p], timeout=20)
        vr, dr = common.classify(rr)
        record("get_read", vi == "ok" and vr == "ok" and os.path.exists(read_p) and os.path.getsize(read_p) > 0,
               f"index={vi} get-read rc={rr['rc']} bytes={os.path.getsize(read_p) if os.path.exists(read_p) else 0}")

    # ---- PQT0 routing + streaming table
    pqt = formats.pqt0_bytes(16)
    pqt_in = os.path.join(tmpdir, "v2.pqt0")
    common.write_file(pqt_in, pqt)
    ra = cli.run(["enc", "--codec", "auto", pqt_in, "-"], timeout=30)
    va, da = common.classify(ra)
    ok = va == "ok" and ra["stdout"][:4] == b"PQTZ"
    detail = f"auto magic={ra['stdout'][:4]!r}"
    if ok:
        rd = cli.run(["dec", "-", "-"], stdin_data=ra["stdout"], timeout=30)
        ok = rd["rc"] == 0 and rd["stdout"] == pqt
        detail += f" roundtrip={ok}"
    record("pqt0_routing", ok, detail)

    pqt_out = os.path.join(tmpdir, "v2.pqtz")
    pqt_dec = os.path.join(tmpdir, "v2.dec.pqt0")
    rt = cli.run(["table", "enc", "--mode", "columnar", pqt_in, pqt_out], timeout=30)
    vt, dt = common.classify(rt)
    ok = vt == "ok" and os.path.exists(pqt_out)
    if ok:
        rtd = cli.run(["table", "dec", pqt_out, pqt_dec], timeout=30)
        ok = rtd["rc"] == 0 and os.path.exists(pqt_dec) and common.read_file(pqt_dec) == pqt
    record("table_stream", ok, f"table enc={vt} file roundtrip={ok}")

    # ---- streaming bench + breakdown
    rb = cli.run(["bench", "--codec", "store", "--breakdown", good_path], timeout=30)
    vb, db = common.classify(rb)
    has_bd = b"breakdown" in rb["stdout"].lower() or b"stage" in rb["stdout"].lower()
    record("bench_stream", vb == "ok" and has_bd, f"bench --breakdown rc={rb['rc']} breakdown={has_bd}")

    # ---- streaming recover (valid + corrupt) + rebuild
    rec_g = os.path.join(tmpdir, "v2_rec_good.bin")
    rg = cli.run(["recover", good_path, rec_g], timeout=20)
    vg, dg = common.classify(rg)
    ok = vg == "ok" and os.path.exists(rec_g) and common.read_file(rec_g) == raw
    bad = bytearray(common.read_file(good_path))
    bad[len(bad) // 2] ^= 0x01
    bad_p = os.path.join(tmpdir, "v2_bad.ontz")
    common.write_file(bad_p, bytes(bad))
    rj = cli.run(["recover", "--json", bad_p, os.path.join(tmpdir, "v2_rec_bad.bin")], timeout=20)
    try:
        j = json.loads(rj["stdout"].decode())
        ok = ok and j.get("schema") == "ontzip.recovery.v1"
        detail = f"valid={vg} corrupt_json_schema={j.get('schema')} recovered={j.get('blocks_recovered')}"
    except Exception as e:
        ok = False
        detail = f"valid={vg} corrupt json: {e}"
    record("streaming_recover", ok, detail)

    # ---- SF verify / stdin decode / ONTR recover
    ontr = formats.ontr_bytes(2, 16, seed=3)
    ontr_in = os.path.join(tmpdir, "v2.ontr")
    common.write_file(ontr_in, ontr)
    model = os.path.join(common.ROOT, "src", "signal", "sf", "models", "model_fast64.sfm")
    sf_c = os.path.join(tmpdir, "v2_sf.ontz")
    r = cli.run(["enc", "--codec", "signal-sf", "--model", model, ontr_in, sf_c], timeout=60)
    v, d = common.classify(r)
    ok = v == "ok"
    detail = f"sf enc={v}"
    if ok:
        rv = cli.run(["verify", sf_c], timeout=30)
        ok = rv["rc"] == 0 and b"ok: true" in rv["stdout"]
        rd = cli.run(["dec", "-", "-"], stdin_data=common.read_file(sf_c), timeout=30)
        ok = ok and rd["rc"] == 0 and rd["stdout"] == ontr
        rec_sf = os.path.join(tmpdir, "v2_sf_rec.bin")
        rr = cli.run(["recover", sf_c, rec_sf], timeout=30)
        ok = ok and rr["rc"] == 0 and os.path.exists(rec_sf) and common.read_file(rec_sf) == ontr
        detail += f" verify={rv['rc']} stdin_dec={rd['rc']} recover={rr['rc']}"
    record("signal_sf_verify", ok, detail)

    # ---- POD5 SF verify + stdin decode
    sf_p5 = os.path.join(tmpdir, "v2_sf_p5.ontz")
    r = cli.run(["enc", "--codec", "signal-sf", "--model", model, p5_in, sf_p5], timeout=60)
    v, d = common.classify(r)
    ok = v == "ok"
    detail = f"pod5 sf enc={v}"
    if ok:
        rv = cli.run(["verify", sf_p5], timeout=30)
        rd = cli.run(["dec", "-", "-"], stdin_data=common.read_file(sf_p5), timeout=30)
        ok = rv["rc"] == 0 and rd["rc"] == 0 and rd["stdout"] == pod5
        detail += f" verify={rv['rc']} stdin_dec={rd['rc']}"
    record("signal_sf_pod5_stdin", ok, detail)

    return results

def probe_random_access(cli, tmpdir, sink):
    """Wave 4B random access: FQZ9 v2, FAST5, SLOW5, BLOW5 get-record/get-read."""
    results = []

    def record(feature, ok, detail):
        sink.add("platform", feature, "suite", "ok" if ok else "wrong_roundtrip", detail)
        results.append(dict(feature=feature, status="pass" if ok else "fail", detail=detail))

    # ---- FQZ9 v2 chunked archive + sidecar + get-record/get-read
    fq = formats.fastq_nn_bytes(4, 64, seed=1)
    fq_lines = fq.split(b"\n")
    fq_recs = [b"\n".join(fq_lines[i * 4:(i + 1) * 4]) + b"\n" for i in range(4)]
    fq_in = os.path.join(tmpdir, "ra.fastq")
    fq_c = os.path.join(tmpdir, "ra_fq.ontz")
    common.write_file(fq_in, fq)
    r = cli.run(["enc", "--codec", "fastq-nn", "--random-access", "--index",
                 "--threads", "2", fq_in, fq_c], timeout=60)
    v, d = common.classify(r)
    ok = v == "ok" and os.path.exists(fq_c + ".oidx")
    detail = f"enc={v} sidecar={os.path.exists(fq_c + '.oidx')}"
    if ok:
        rs = cli.run(["index", "show", fq_c + ".oidx", "--json"], timeout=20)
        try:
            j = json.loads(rs["stdout"].decode())
            ok = j.get("version") == 3 and j.get("format") == "fastq" and j.get("n_records") == 4
            detail += f" version={j.get('version')} records={j.get('n_records')}"
        except Exception as e:
            ok = False
            detail += f" index json: {e}"
        rr = cli.run(["get-record", fq_c, "1", "-"], timeout=20)
        ok = ok and rr["rc"] == 0 and rr["stdout"] == fq_recs[1]
        detail += f" get-record={rr['rc']}/{len(rr['stdout'])}B"
        rd = cli.run(["get-read", fq_c, "00000000-0000-0000-0000-000000000002", "-"], timeout=20)
        ok = ok and rd["rc"] == 0 and rd["stdout"] == fq_recs[1]
        detail += f" get-read={rd['rc']}/{len(rd['stdout'])}B"
        rf = cli.run(["dec", "--threads", "2", fq_c, "-"], timeout=30)
        ok = ok and rf["rc"] == 0 and rf["stdout"] == fq
        detail += f" full_dec={rf['rc']}"
    record("fqz9_v2_random_access", ok, detail)

    # ---- FAST5 --index + get-record/get-read (raw Signal bytes)
    f5 = formats.fast5_bytes(n_reads=2, n_samples=16, seed=1)
    f5_in = os.path.join(tmpdir, "ra.fast5")
    f5_c = os.path.join(tmpdir, "ra_f5.ontz")
    common.write_file(f5_in, f5)
    r = cli.run(["enc", "--codec", "fast5", "--index", f5_in, f5_c], timeout=60)
    v, d = common.classify(r)
    ok = v == "ok" and os.path.exists(f5_c + ".oidx")
    detail = f"enc={v} sidecar={os.path.exists(f5_c + '.oidx')}"
    if ok:
        try:
            import h5py
            with h5py.File(f5_in, "r") as hf:
                keys = sorted(k for k in hf.keys() if k.startswith("read_"))
                sigs = [hf[k]["Raw/Signal"][:].tobytes() for k in keys]
            for i, (k, sig) in enumerate(zip(keys, sigs)):
                rr = cli.run(["get-record", f5_c, str(i), "-"], timeout=20)
                rd = cli.run(["get-read", f5_c, k[5:], "-"], timeout=20)
                ok = ok and rr["rc"] == 0 and rr["stdout"] == sig
                ok = ok and rd["rc"] == 0 and rd["stdout"] == sig
            detail += f" records={len(sigs)}"
        except Exception as e:
            ok = False
            detail += f" h5py: {e}"
        rf = cli.run(["dec", f5_c, "-"], timeout=30)
        ok = ok and rf["rc"] == 0 and rf["stdout"] == f5
        detail += f" full_dec={rf['rc']}"
    record("fast5_random_access", ok, detail)

    # ---- SLOW5 --index + get-record/get-read (original record bytes)
    s5 = formats.slow5_bytes(n_reads=2, n_samples=16, seed=1)
    s5_in = os.path.join(tmpdir, "ra.slow5")
    s5_c = os.path.join(tmpdir, "ra_s5.ontz")
    common.write_file(s5_in, s5)
    r = cli.run(["enc", "--codec", "slow5", "--index", s5_in, s5_c], timeout=60)
    v, d = common.classify(r)
    ok = v == "ok" and os.path.exists(s5_c + ".oidx")
    detail = f"enc={v} sidecar={os.path.exists(s5_c + '.oidx')}"
    if ok:
        recs = [ln for ln in s5.split(b"\n")
                if ln and not ln.startswith(b"#") and not ln.startswith(b"@")]
        for i, ln in enumerate(recs):
            rid = ln.split(b"\t")[0].decode()
            rr = cli.run(["get-record", s5_c, str(i), "-"], timeout=20)
            rd = cli.run(["get-read", s5_c, rid, "-"], timeout=20)
            ok = ok and rr["rc"] == 0 and rr["stdout"] == ln + b"\n"
            ok = ok and rd["rc"] == 0 and rd["stdout"] == ln + b"\n"
        detail += f" records={len(recs)}"
        rf = cli.run(["dec", s5_c, "-"], timeout=30)
        ok = ok and rf["rc"] == 0 and rf["stdout"] == s5
        detail += f" full_dec={rf['rc']}"
    record("slow5_random_access", ok, detail)

    # ---- BLOW5 --index + get-record/get-read
    b5 = formats.blow5_bytes(n_reads=2, n_samples=16, seed=1)
    if b5 is None:
        record("blow5_random_access", True, "skipped: slow5tools unavailable")
    else:
        b5_in = os.path.join(tmpdir, "ra.blow5")
        b5_c = os.path.join(tmpdir, "ra_b5.ontz")
        common.write_file(b5_in, b5)
        r = cli.run(["enc", "--codec", "blow5", "--index", b5_in, b5_c], timeout=60)
        v, d = common.classify(r)
        ok = v == "ok" and os.path.exists(b5_c + ".oidx")
        detail = f"enc={v} sidecar={os.path.exists(b5_c + '.oidx')}"
        if ok:
            rs = cli.run(["index", "show", b5_c + ".oidx", "--json"], timeout=20)
            try:
                j = json.loads(rs["stdout"].decode())
                ok = j.get("version") == 3 and j.get("format") == "slow5" and j.get("n_records") == 2
                detail += f" version={j.get('version')} records={j.get('n_records')}"
            except Exception as e:
                ok = False
                detail += f" index json: {e}"
            rr = cli.run(["get-record", b5_c, "0", "-"], timeout=20)
            ok = ok and rr["rc"] == 0 and len(rr["stdout"]) > 0
            detail += f" get-record={rr['rc']}/{len(rr['stdout'])}B"
            rf = cli.run(["dec", b5_c, "-"], timeout=30)
            ok = ok and rf["rc"] == 0 and rf["stdout"] == b5
            detail += f" full_dec={rf['rc']}"
        record("blow5_random_access", ok, detail)
    return results


def probe_sf_v3(cli, tmpdir, sink):
    """SF v3 payload blocks: SF01 v2 (ONTR), P5MD v2 + SFMD v3 + SFEB v1 + P5SG v2 (POD5)."""
    results = []
    model = os.path.join(common.ROOT, "src", "signal", "sf", "models", "model_fast64.sfm")

    def record(feature, ok, detail):
        sink.add("platform", feature, "suite", "ok" if ok else "wrong_roundtrip", detail)
        results.append(dict(feature=feature, status="pass" if ok else "fail", detail=detail))

    ontr = formats.ontr_bytes(2, 16, seed=3)
    ontr_in = os.path.join(tmpdir, "v3.ontr")
    ontr_c = os.path.join(tmpdir, "v3_sf.ontz")
    common.write_file(ontr_in, ontr)
    r = cli.run(["enc", "--codec", "signal-sf", "--model", model, "--block-size", "1024",
                 ontr_in, ontr_c], timeout=60)
    v, d = common.classify(r)
    ok = v == "ok"
    detail = f"ontr enc={v}"
    if ok:
        p = ref.parse_container(common.read_file(ontr_c))
        blk = p["blocks"][0]["comp"]
        ok = blk[:4] == b"SF01" and blk[4] == 2
        detail += f" SF01 v{blk[4]}"
        rd = cli.run(["dec", "-", "-"], stdin_data=common.read_file(ontr_c), timeout=30)
        ok = ok and rd["rc"] == 0 and rd["stdout"] == ontr
        detail += f" dec={rd['rc']}"
    record("signal_sf_v3_ontr", ok, detail)

    p5 = formats.pod5_bytes(
        [[((i * 7 + r * 13) % 400) - 200 for i in range(1024)] for r in range(8)])
    p5_in = os.path.join(tmpdir, "v3.pod5")
    p5_c = os.path.join(tmpdir, "v3_sf_p5.ontz")
    common.write_file(p5_in, p5)
    r = cli.run(["enc", "--codec", "signal-sf", "--model", model, "--block-size", "8M",
                 p5_in, p5_c], timeout=60)
    v, d = common.classify(r)
    ok = v == "ok"
    detail = f"pod5 enc={v}"
    if ok:
        p = ref.parse_container(common.read_file(p5_c))
        got = [(blk["comp"][:4].decode("latin1"), blk["comp"][4]) for blk in p["blocks"]]
        for want in (("P5MD", 2), ("SFMD", 3), ("SFEB", 1), ("P5SG", 2)):
            ok = ok and want in got
        detail += f" blocks={got[:4]}"
        rd = cli.run(["dec", "-", "-"], stdin_data=common.read_file(p5_c), timeout=30)
        ok = ok and rd["rc"] == 0 and rd["stdout"] == p5
        rv = cli.run(["verify", p5_c], timeout=30)
        ok = ok and rv["rc"] == 0
        detail += f" dec={rd['rc']} verify={rv['rc']}"
    record("signal_sf_v3_pod5", ok, detail)
    return results


def probe_legacy_decode(cli, sink):
    """Wave 4A legacy decode-only payload paths from tests/fixtures/legacy."""
    results = []
    lm_path = os.path.join(common.ROOT, "tests", "fixtures", "legacy", "manifest.json")
    if not os.path.exists(lm_path):
        sink.add("platform", "legacy_decode_paths", "suite", "skipped", "legacy manifest missing")
        return [dict(feature="legacy_decode_paths", status="skipped")]
    lm = json.load(open(lm_path))
    base = os.path.dirname(lm_path)
    names = [f["name"] for f in lm["fixtures"] if f["legacy"]]
    names += [n for n in ("sf2_pod5", "sf2_pod5_fb", "sf2_pod5_v1") if n not in names]
    by_name = {f["name"]: f for f in lm["fixtures"]}
    bad = []
    for name in names:
        fx = by_name.get(name)
        if not fx:
            continue
        path = os.path.join(base, fx["file"])
        container = common.read_file(path)
        ref_path = None
        if fx.get("ref_required") and fx.get("ref_file"):
            ref_path = os.path.join(base, fx["ref_file"])
        for th in (1, 4):
            args = ["dec", "--threads", str(th)]
            if ref_path:
                args += ["--ref", ref_path]
            args += ["-", "-"]
            r = cli.run(args, stdin_data=container, timeout=60)
            if r["rc"] != 0 or common.sha256(r["stdout"]) != fx["raw_sha256"]:
                bad.append(f"{name}@{th}t")
        vargs = ["verify"]
        if ref_path:
            vargs += ["--ref", ref_path]
        vargs += [path]
        rv = cli.run(vargs, timeout=30)
        if rv["rc"] != 0:
            bad.append(f"{name}:verify")
    ok = not bad
    detail = f"{len(names)} legacy fixtures, bad={bad[:5]}"
    sink.add("platform", "legacy_decode_paths", "suite", "ok" if ok else "wrong_roundtrip", detail)
    results.append(dict(feature="legacy_decode_paths", status="pass" if ok else "fail",
                        detail=detail))
    return results


def _ontc_header_meta(data):
    """Parse an ONTC v1/v2 header + zstd/lzma metadata; returns dict or None."""
    import struct
    if len(data) < 96 or data[:4] != b"ONTC" or data[4] not in (1, 2):
        return None
    version = data[4]
    meta_codec = data[6] if version >= 2 else 0
    hdr_crc, meta_crc = struct.unpack_from("<2I", data, 80)
    if ref.crc32c(data[:80]) != hdr_crc:
        return None
    meta_off, meta_comp_len, meta_raw_len, data_off = struct.unpack_from("<4Q", data, 40)
    comp = data[meta_off:meta_off + meta_comp_len]
    try:
        if meta_codec == 1:
            import lzma
            mraw = lzma.decompress(comp, format=lzma.FORMAT_ALONE)
        elif meta_codec == 0:
            import zstandard
            mraw = zstandard.ZstdDecompressor().decompress(
                comp, max_output_size=meta_raw_len)
        else:
            return None
    except Exception:
        return None
    if len(mraw) != meta_raw_len or ref.crc32c(mraw) != meta_crc:
        return None
    return dict(version=version, meta_codec=meta_codec, meta_off=meta_off,
                meta_comp_len=meta_comp_len, meta_raw_len=meta_raw_len,
                data_off=data_off, mraw=mraw)


def _ontc_layout(mraw, version=2):
    """Walk ONTC metadata and return counts, member/ref field offsets and table offsets."""
    import struct
    pos = 0
    nm, nr, nc, nb = struct.unpack_from("<4I", mraw, pos)
    pos += 16
    members = []
    for _ in range(nm):
        path_len_pos = pos
        slen, = struct.unpack_from("<H", mraw, pos)
        pos += 2
        path = mraw[pos:pos + slen]
        pos += slen
        kind, content_codec, outer_recipe, flags = struct.unpack_from("<4B", mraw, pos)
        pos += 4
        raw_size, content_size, logical_size = struct.unpack_from("<3Q", mraw, pos)
        pos += 24 + 96
        nch_pos = pos
        nch, = struct.unpack_from("<I", mraw, pos)
        pos += 4
        cids = []
        if version == 1:
            cids = list(struct.unpack_from(f"<{nch}I", mraw, pos)) if nch else []
            pos += 4 * nch
        else:
            prev = 0
            for _ in range(nch):
                val = 0
                shift = 0
                while True:
                    b = mraw[pos]
                    pos += 1
                    val |= (b & 0x7F) << shift
                    if not (b & 0x80):
                        break
                    shift += 7
                delta = (val >> 1) ^ -(val & 1)
                prev += delta
                cids.append(prev)
        rlen_pos = pos
        rlen, = struct.unpack_from("<I", mraw, pos)
        pos += 4
        rstart = pos
        recipe = mraw[pos:pos + rlen]
        pos += rlen
        codec_len_pos = pos
        clen, = struct.unpack_from("<H", mraw, pos)
        pos += 2 + clen
        ref_len_pos = pos
        rnlen, = struct.unpack_from("<H", mraw, pos)
        pos += 2 + rnlen
        nnc_pos = pos
        nnc, = struct.unpack_from("<H", mraw, pos)
        pos += 2
        nc_str_pos = []
        for _ in range(nnc):
            nc_str_pos.append(pos)
            nl, = struct.unpack_from("<H", mraw, pos)
            pos += 2 + nl
        members.append(dict(path=path, path_len_pos=path_len_pos, kind=kind, outer_recipe=outer_recipe,
                            nch_pos=nch_pos, chunk_ids=cids, rlen_pos=rlen_pos, rstart=rstart,
                            rlen=rlen, recipe=recipe, codec_len_pos=codec_len_pos,
                            ref_len_pos=ref_len_pos, nnc_pos=nnc_pos, nc_str_pos=nc_str_pos,
                            raw_size=raw_size, content_size=content_size, logical_size=logical_size))
    refs = []
    for _ in range(nr):
        name_len_pos = pos
        slen, = struct.unpack_from("<H", mraw, pos)
        pos += 2
        name = mraw[pos:pos + slen]
        pos += slen
        pos += 32
        size, = struct.unpack_from("<Q", mraw, pos)
        pos += 8
        mi_pos = pos
        member_index, = struct.unpack_from("<I", mraw, pos)
        pos += 4
        ncont_pos = pos
        ncont, = struct.unpack_from("<I", mraw, pos)
        pos += 4
        contigs = []
        for _ in range(ncont):
            cn_len_pos = pos
            nl, = struct.unpack_from("<H", mraw, pos)
            pos += 2 + nl
            cl, = struct.unpack_from("<Q", mraw, pos)
            pos += 8 + 32
            off_pos = pos
            co, cfl = struct.unpack_from("<2Q", mraw, pos)
            pos += 16
            contigs.append(dict(name_len_pos=cn_len_pos, off_pos=off_pos, len_pos=off_pos + 8,
                                off=co, flen=cfl))
        refs.append(dict(name=name, name_len_pos=name_len_pos, member_index=member_index,
                         mi_pos=mi_pos, ncont_pos=ncont_pos, contigs=contigs))
    ct_off = pos
    pos += (32 if version == 1 else 4) * nc
    bt_off = pos
    pos += 24 * nb
    if pos != len(mraw):
        raise ValueError(f"ONTC metadata layout mismatch {pos} != {len(mraw)}")
    return dict(version=version, nm=nm, nr=nr, nc=nc, nb=nb, members=members, refs=refs,
                ct_off=ct_off, bt_off=bt_off)


def _ontc_members(mraw, version=2):
    """Locate member records (path/kind/recipe span) in ONTC metadata."""
    return _ontc_layout(mraw, version)["members"]


def _ontc_rebuild(orig, meta, new_mraw, hdr_counts=None):
    """Re-encode ONTC metadata with valid header CRC and metadata CRC."""
    import struct
    import zstandard
    comp = zstandard.ZstdCompressor(level=19).compress(new_mraw)
    out = bytearray(orig[:meta["meta_off"]])
    out += comp
    hdr = bytearray(out[:96])
    hdr[6] = 0
    if hdr_counts is not None:
        struct.pack_into("<4I", hdr, 20, *hdr_counts)
    struct.pack_into("<Q", hdr, 48, len(comp))
    struct.pack_into("<Q", hdr, 56, len(new_mraw))
    struct.pack_into("<I", hdr, 80, ref.crc32c(bytes(hdr[:80])))
    struct.pack_into("<I", hdr, 84, ref.crc32c(new_mraw))
    out[:96] = hdr
    return bytes(out)


def _ontc_bad_header(arc, off, fmt, val):
    """Patch one ONTC header field and recompute the header CRC."""
    import struct
    b = bytearray(arc)
    struct.pack_into(fmt, b, off, val)
    struct.pack_into("<I", b, 80, ref.crc32c(bytes(b[:80])))
    return bytes(b)


def probe_ontc_cram_recipe(cli, tmpdir, sink):
    """Wave 7C ONTC kind 7 / outer recipe 5 (CRAM recipe): round-trip + corruption."""
    import struct
    name = "ontc_cram_recipe"
    fx = os.path.join(common.ROOT, "tests", "fixtures", "cram")
    files = ("ref.fa", "sample.bam", "sample_default.cram")
    if not all(os.path.exists(os.path.join(fx, f)) for f in files):
        sink.add("platform", name, "suite", "skipped", "cram fixture files missing")
        return dict(feature=name, status="skipped")
    serious = []
    counts = {}
    wd = os.path.join(tmpdir, "cramrec")
    os.makedirs(wd, exist_ok=True)
    for f in files:
        common.write_file(os.path.join(wd, f), common.read_file(os.path.join(fx, f)))
    ref_p = os.path.join(wd, "ref.fa")
    bam_p = os.path.join(wd, "sample.bam")
    cram_p = os.path.join(wd, "sample_default.cram")
    cram_orig = common.read_file(cram_p)
    spec_p = os.path.join(wd, "spec.tsv")
    common.write_file(spec_p, (f"{ref_p}\tref\tref.fa\t\t-\n"
                               f"{bam_p}\tbest\tref.fa\t\t-\n"
                               f"{cram_p}\tbest\tref.fa\t\t-\n").encode())
    arc_p = os.path.join(wd, "cram.ontc")
    r = cli.run(["corpus", "create", spec_p, arc_p, "--threads", "1"], timeout=120)
    v, d = common.classify(r)
    if v != "ok" or not os.path.exists(arc_p):
        sink.add("platform", name, "create", "wrong_roundtrip", d)
        sink.add("platform", name, "suite", "wrong_roundtrip", d)
        return dict(feature=name, status="fail", detail=d)
    arc = common.read_file(arc_p)
    rl = cli.run(["corpus", "list", arc_p], timeout=30)
    rinfo = cli.run(["corpus", "info", arc_p], timeout=30)
    list_txt = rl["stdout"].decode("utf-8", "replace")
    info_txt = rinfo["stdout"].decode("utf-8", "replace")
    if rl["rc"] != 0 or cram_p not in list_txt:
        serious.append(("list", "wrong_roundtrip", f"CRAM member missing: {list_txt[:160]!r}"))
    if rinfo["rc"] != 0 or "kind=cram-recipe" not in info_txt or "recipe=5" not in info_txt:
        serious.append(("info", "spec_mismatch", f"cram-recipe missing: {info_txt[:160]!r}"))
    rv = cli.run(["corpus", "verify", arc_p, "--threads", "1"], timeout=60)
    vv, dv = common.classify(rv)
    if vv != "ok" or b"verify: OK (3 members)" not in rv["stdout"]:
        serious.append(("verify", "wrong_roundtrip", dv or rv["stdout"][-120:].decode()))
    out_p = os.path.join(wd, "out.cram")
    rx = cli.run(["corpus", "extract", arc_p, cram_p, out_p, "--threads", "1"], timeout=60)
    vx, dx = common.classify(rx)
    if vx != "ok" or not os.path.exists(out_p) or common.read_file(out_p) != cram_orig:
        serious.append(("extract", "silent_corruption", dx or "extracted CRAM mismatch"))
    rng_p = os.path.join(wd, "range.bin")
    rr = cli.run(["corpus", "range", arc_p, cram_p, "0", "16", rng_p], timeout=30)
    vr, dr = common.classify(rr)
    if vr == "ok":
        serious.append(("range", "unexpected_accept", "range accepted for CRAM recipe"))
    elif vr in ("trap", "crash", "timeout"):
        serious.append(("range", vr, dr))

    meta = _ontc_header_meta(arc)
    members = []
    if meta is None:
        serious.append(("meta", "wrong_roundtrip", "cannot parse ONTC header/metadata"))
    else:
        members = _ontc_members(meta["mraw"], meta["version"])
    cram_m = next((m for m in members if m["kind"] == 7 and m["outer_recipe"] == 5), None)
    if cram_m is None:
        serious.append(("recipe", "spec_mismatch", "no kind=7 recipe=5 member in metadata"))

    def check_mutated(label, data):
        p = os.path.join(wd, f"mut_{label}.ontc")
        common.write_file(p, data)
        rv2 = cli.run(["corpus", "verify", p, "--threads", "1"], timeout=30)
        v2, d2 = common.classify(rv2)
        counts["corrupt"] = counts.get("corrupt", 0) + 1
        if v2 in ("trap", "crash", "timeout"):
            serious.append((f"corrupt:{label}", v2, d2))
            return
        out2 = os.path.join(wd, f"mut_{label}.cram")
        rx2 = cli.run(["corpus", "extract", p, cram_p, out2, "--threads", "1"], timeout=30)
        vx2, dx2 = common.classify(rx2)
        if vx2 in ("trap", "crash", "timeout"):
            serious.append((f"extract:{label}", vx2, dx2))
            return
        if v2 == "ok":
            if vx2 != "ok" or not os.path.exists(out2) or common.read_file(out2) != cram_orig:
                serious.append((f"corrupt:{label}", "silent_corruption",
                                f"verify ok but extract {vx2}"))
            else:
                counts["accepted_valid"] = counts.get("accepted_valid", 0) + 1
        elif v2 == "clean_fail":
            counts["clean_fail"] = counts.get("clean_fail", 0) + 1
            if vx2 == "ok" and (not os.path.exists(out2) or common.read_file(out2) != cram_orig):
                serious.append((f"extract:{label}", "silent_corruption", "extract ok with wrong bytes"))
        else:
            serious.append((f"corrupt:{label}", v2, d2))

    def check_oob(label, data, member_path=None, open_fail=True):
        """Crafted ONTC metadata OOB length field: must clean-fail, never trap."""
        mp = member_path or cram_p
        p = os.path.join(wd, f"oob_{label}.ontc")
        common.write_file(p, data)
        counts["oob"] = counts.get("oob", 0) + 1
        for step, args in (("verify", ["corpus", "verify", p, "--threads", "1"]),
                           ("info", ["corpus", "info", p]),
                           ("extract", ["corpus", "extract", p, mp,
                                        os.path.join(wd, "oob_out.bin"), "--threads", "1"])):
            rr = cli.run(args, timeout=30)
            vv, dd = common.classify(rr)
            if vv in ("trap", "crash", "timeout"):
                serious.append((f"oob:{label}:{step}", vv, dd))
                return
            if vv == "ok":
                if step == "info" and not open_fail:
                    continue
                serious.append((f"oob:{label}:{step}", "unexpected_accept",
                                "crafted OOB archive accepted"))
                return
            if vv != "clean_fail":
                serious.append((f"oob:{label}:{step}", vv, dd))
                return
        counts["oob_clean_fail"] = counts.get("oob_clean_fail", 0) + 1

    offs = {0, 4, 8, 20, 40, 48, 56, 64, 80, 84, 88, 95, 96, min(len(arc) - 1, 500),
            len(arc) - 1}
    if meta is not None:
        offs.add(meta["meta_off"])
        offs.add(meta["meta_off"] + meta["meta_comp_len"] // 2)
        offs.add(meta["meta_off"] + meta["meta_comp_len"] - 1)
    for off in sorted(o for o in offs if 0 <= o < len(arc)):
        b = bytearray(arc)
        b[off] ^= 0x01
        check_mutated(f"flip{off}", bytes(b))
    for n in (0, 1, 16, 95, 96, 100, len(arc) // 2, len(arc) - 1):
        check_mutated(f"trunc{n}", arc[:n])
    for extra in (1, 64):
        check_mutated(f"append{extra}", arc + b"\x00" * extra)

    recipe_cases = 0
    if cram_m is not None and meta is not None:
        try:
            import zstandard  # noqa: F401
            rbytes = cram_m["recipe"]

            def with_recipe(new_recipe):
                mraw = bytearray(meta["mraw"][:cram_m["rstart"]] + new_recipe
                                 + meta["mraw"][cram_m["rstart"] + cram_m["rlen"]:])
                struct.pack_into("<I", mraw, cram_m["rlen_pos"], len(new_recipe))
                return _ontc_rebuild(arc, meta, bytes(mraw))

            crafted = {}
            for n in (0, 4, 7, 8, 20, 128):
                crafted[f"recipe_trunc{n}"] = with_recipe(bytes(rbytes[:n]))
            rb = bytearray(rbytes)
            rb[4:8] = b"XXXX"
            crafted["bad_magic"] = with_recipe(bytes(rb))
            for mi in (0, 2, 99):
                rb = bytearray(rbytes)
                struct.pack_into("<I", rb, 0, mi)
                crafted[f"bam_mi{mi}"] = with_recipe(bytes(rb))
            for off in (4, 12, 100, 400, 800, 1200):
                rb = bytearray(rbytes)
                if off < len(rb):
                    rb[off] ^= 0x01
                    crafted[f"recipe_flip{off}"] = with_recipe(bytes(rb))
            crafted["recipe_zero"] = with_recipe(bytes(len(rbytes)))
            for label, data in crafted.items():
                recipe_cases += 1
                check_mutated(f"craft_{label}", data)
            counts["crafted_recipe"] = recipe_cases
        except ImportError:
            counts["crafted_recipe_skipped"] = "zstandard unavailable"

    # D26: crafted ONTC metadata out-of-bounds length fields (recomputed CRCs).
    if meta is not None:
        try:
            layout = _ontc_layout(meta["mraw"], meta["version"])
        except Exception as e:  # noqa: BLE001
            layout = None
            serious.append(("oob_layout", "wrong_roundtrip", str(e)))
        if layout is not None:
            def meta_u16(label, pos, val):
                m = bytearray(meta["mraw"])
                struct.pack_into("<H", m, pos, val)
                check_oob(label, _ontc_rebuild(arc, meta, bytes(m)))

            def meta_u32(label, pos, val, hdr_counts=None):
                m = bytearray(meta["mraw"])
                struct.pack_into("<I", m, pos, val)
                check_oob(label, _ontc_rebuild(arc, meta, bytes(m), hdr_counts))

            def meta_u64(label, pos, val):
                m = bytearray(meta["mraw"])
                struct.pack_into("<Q", m, pos, val)
                check_oob(label, _ontc_rebuild(arc, meta, bytes(m)))

            def meta_bytes(label, pos, bs):
                m = bytearray(meta["mraw"])
                m[pos:pos + len(bs)] = bs
                check_oob(label, _ontc_rebuild(arc, meta, bytes(m)))

            lm = layout["members"]
            cram_i = next(i for i, mm in enumerate(lm)
                          if mm["kind"] == 7 and mm["outer_recipe"] == 5)
            cm = lm[cram_i]
            for val in (100000, 0x7FFFFFFF, 0xFFFFFFFF):
                meta_u32(f"rlen_k7_{val}", cm["rlen_pos"], val)
            for i, mm in enumerate(lm):
                if i != cram_i:
                    meta_u32(f"rlen_m{i}_100000", mm["rlen_pos"], 100000)
            meta_u16("pathlen", lm[0]["path_len_pos"], 0xFFFF)
            meta_u16("codeclen", cm["codec_len_pos"], 0xFFFF)
            meta_u16("reflen", cm["ref_len_pos"], 0xFFFF)
            meta_u16("nnc", cm["nnc_pos"], 0xFFFF)
            if cm["nc_str_pos"]:
                meta_u16("ncstrlen", cm["nc_str_pos"][0], 0xFFFF)
            ch_i = next((i for i, mm in enumerate(lm) if mm["chunk_ids"]), None)
            if ch_i is not None:
                meta_u32("nch", lm[ch_i]["nch_pos"], 0xFFFFFFFF)
                if meta["version"] == 1:
                    meta_u32("cid_oob", lm[ch_i]["nch_pos"] + 4, layout["nc"] + 5)
                else:
                    meta_bytes("cid_oob", lm[ch_i]["nch_pos"] + 4,
                               b"\xff\xff\xff\xff\x7f")
            for r in layout["refs"]:
                meta_u16("refname_len", r["name_len_pos"], 0xFFFF)
                meta_u32("ncont", r["ncont_pos"], 0xFFFFFFFF)
                meta_u32("ref_mi_oob", r["mi_pos"], 0xFFFFFFFF)
                for c in r["contigs"][:1]:
                    meta_u16("contigname_len", c["name_len_pos"], 0xFFFF)
                    meta_u64("ref_off_oob", c["off_pos"], 0xFFFFFFFFFFFFFFFF)
                    meta_u64("ref_len_oob", c["len_pos"], 0xFFFFFFFFFFFFFFFF)
            base_counts = [layout["nm"], layout["nr"], layout["nc"], layout["nb"]]
            for cname, moff, hidx in (("nm", 0, 0), ("nr", 4, 1), ("nc", 8, 2), ("nb", 12, 3)):
                hc = list(base_counts)
                hc[hidx] = 0xFFFFFFFF
                meta_u32(f"{cname}_huge", moff, 0xFFFFFFFF, hdr_counts=tuple(hc))
            meta_u32("nm_mismatch", 0, 0xFFFFFFFF)
            cuts = sorted(set([0, 4, 8, 12, 15, 16, lm[0]["path_len_pos"],
                               lm[0]["path_len_pos"] + 1, lm[0]["nch_pos"],
                               cm["rlen_pos"], cm["rlen_pos"] + 1, cm["codec_len_pos"],
                               cm["ref_len_pos"], cm["nnc_pos"], layout["ct_off"],
                               layout["ct_off"] + 1, layout["ct_off"] + 4,
                               layout["ct_off"] + 32, layout["bt_off"],
                               layout["bt_off"] + 1, len(meta["mraw"]) - 1]))
            for cut in cuts:
                if 0 <= cut < len(meta["mraw"]):
                    check_oob(f"trunc{cut}", _ontc_rebuild(arc, meta, meta["mraw"][:cut]))
            if layout["nc"] > 0:
                if meta["version"] == 1:
                    meta_u32("chunk_block_oob", layout["ct_off"] + 20, 0xFFFFFFFF)
                    meta_u32("chunk_rawlen", layout["ct_off"] + 16, 0xFFFFFFFF)
                else:
                    meta_u32("chunk_len_huge", layout["ct_off"], 0xFFFFFFFF)
                    meta_u32("chunk_len_zero", layout["ct_off"], 0)
                    if layout["nc"] > 1:
                        meta_u32("chunk_len2_huge", layout["ct_off"] + 4, 0xFFFFFFFF)
            if layout["nb"] > 0:
                meta_u32("block_rawlen", layout["bt_off"] + 12, 0xFFFFFFFF)
                meta_u32("block_complen", layout["bt_off"] + 8, 0xFFFFFFFF)
                meta_bytes("block_codec", layout["bt_off"] + 16, b"\x05")
            m0 = lm[0]
            m0_plen, = struct.unpack_from("<H", meta["mraw"], m0["path_len_pos"])
            meta_u64("content_size", m0["path_len_pos"] + 2 + m0_plen + 4 + 8, 0)
            for label, off, fmt, val in (("meta_off0", 40, "<Q", 0),
                                         ("meta_offhuge", 40, "<Q", 0xFFFFFFFFFFFFFFF0),
                                         ("meta_comphuge", 48, "<Q", 0x7FFFFFFFFFFFFFFF),
                                         ("meta_rawhuge", 56, "<Q", 0x7FFFFFFFFFFFFFFF)):
                check_oob(label, _ontc_bad_header(arc, off, fmt, val))

    # Legacy v1 fixture metadata OOB coverage.
    v1p = os.path.join(common.ROOT, "tests", "fixtures", "ontc", "legacy_v1.ontc")
    if os.path.exists(v1p):
        v1arc = common.read_file(v1p)
        v1meta = _ontc_header_meta(v1arc)
        if v1meta is None or v1meta["version"] != 1:
            serious.append(("oob_v1", "wrong_roundtrip", "cannot parse legacy v1 fixture"))
        else:
            try:
                l1 = _ontc_layout(v1meta["mraw"], 1)
            except Exception as e:  # noqa: BLE001
                l1 = None
                serious.append(("oob_v1_layout", "wrong_roundtrip", str(e)))
            if l1 is not None and l1["nm"] > 0:
                m1p = l1["members"][0]["path"].decode()

                def v1_patch(label, pos, fmt, val):
                    m = bytearray(v1meta["mraw"])
                    struct.pack_into(fmt, m, pos, val)
                    check_oob(label, _ontc_rebuild(v1arc, v1meta, bytes(m)), m1p)

                m0 = l1["members"][0]
                v1_patch("v1_rlen_100000", m0["rlen_pos"], "<I", 100000)
                v1_patch("v1_rlen_max", m0["rlen_pos"], "<I", 0x7FFFFFFF)
                v1_patch("v1_pathlen", m0["path_len_pos"], "<H", 0xFFFF)
                v1_patch("v1_codeclen", m0["codec_len_pos"], "<H", 0xFFFF)
                v1_patch("v1_nnc", m0["nnc_pos"], "<H", 0xFFFF)
                v1_patch("v1_nch", m0["nch_pos"], "<I", 0xFFFFFFFF)
                if l1["nc"] > 0:
                    v1_patch("v1_chunk_block", l1["ct_off"] + 20, "<I", 0xFFFFFFFF)
                    v1_patch("v1_chunk_rawlen", l1["ct_off"] + 16, "<I", 0xFFFFFFFF)
                if l1["nb"] > 0:
                    v1_patch("v1_block_rawlen", l1["bt_off"] + 12, "<I", 0xFFFFFFFF)
                    v1_patch("v1_block_complen", l1["bt_off"] + 8, "<I", 0xFFFFFFFF)
                m0_plen, = struct.unpack_from("<H", v1meta["mraw"], m0["path_len_pos"])
                v1_patch("v1_content_size", m0["path_len_pos"] + 2 + m0_plen + 4 + 8, "<Q", 12345)
                check_oob("v1_meta_off0", _ontc_bad_header(v1arc, 40, "<Q", 0), m1p)
                check_oob("v1_meta_comphuge",
                          _ontc_bad_header(v1arc, 48, "<Q", 0x7FFFFFFFFFFFFFFF), m1p)
                check_oob("v1_meta_rawhuge",
                          _ontc_bad_header(v1arc, 56, "<Q", 0x7FFFFFFFFFFFFFFF), m1p)

    # Wave 7A kind 6 / recipe 4 (BFQ1) tiny archive + recipe length OOB coverage.
    wd6 = os.path.join(tmpdir, "bfqrec")
    os.makedirs(wd6, exist_ok=True)
    for f in ("ref.fa", "sample.bam"):
        common.write_file(os.path.join(wd6, f), common.read_file(os.path.join(fx, f)))
    fq_bytes = b"@r1\nACGT\n+\nIIII\n"
    fq_p = os.path.join(wd6, "tiny.fastq")
    common.write_file(fq_p, fq_bytes)
    ref6 = os.path.join(wd6, "ref.fa")
    bam6 = os.path.join(wd6, "sample.bam")
    spec6 = os.path.join(wd6, "spec.tsv")
    common.write_file(spec6, (f"{ref6}\tref\tref.fa\t\t-\n"
                              f"{bam6}\tontz+recipe\tref.fa\tbam2\t-\n"
                              f"{fq_p}\tbam-fastq\t{bam6}\t\t-\n").encode())
    arc6_p = os.path.join(wd6, "bfq.ontc")
    r6 = cli.run(["corpus", "create", spec6, arc6_p, "--threads", "1"], timeout=120)
    v6, d6 = common.classify(r6)
    if v6 != "ok" or not os.path.exists(arc6_p):
        serious.append(("bfq_create", "wrong_roundtrip", d6))
    else:
        arc6 = common.read_file(arc6_p)
        rinfo6 = cli.run(["corpus", "info", arc6_p], timeout=30)
        info6 = rinfo6["stdout"].decode("utf-8", "replace")
        if rinfo6["rc"] != 0 or "kind=bam-fastq" not in info6 or "recipe=4" not in info6:
            serious.append(("bfq_info", "spec_mismatch", info6[:160]))
        rv6 = cli.run(["corpus", "verify", arc6_p, "--threads", "1"], timeout=60)
        vv6, dv6 = common.classify(rv6)
        if vv6 != "ok" or b"verify: OK (3 members)" not in rv6["stdout"]:
            serious.append(("bfq_verify", "wrong_roundtrip",
                            dv6 or rv6["stdout"][-120:].decode()))
        out_fq = os.path.join(wd6, "out.fastq")
        rx6 = cli.run(["corpus", "extract", arc6_p, fq_p, out_fq, "--threads", "1"],
                      timeout=60)
        vx6, dx6 = common.classify(rx6)
        if vx6 != "ok" or not os.path.exists(out_fq) or common.read_file(out_fq) != fq_bytes:
            serious.append(("bfq_extract", "silent_corruption", dx6 or "extracted FASTQ mismatch"))
        meta6 = _ontc_header_meta(arc6)
        if meta6 is None:
            serious.append(("bfq_meta", "wrong_roundtrip", "cannot parse ONTC header/metadata"))
        else:
            lay6 = _ontc_layout(meta6["mraw"], meta6["version"])
            m6 = next((mm for mm in lay6["members"]
                       if mm["kind"] == 6 and mm["outer_recipe"] == 4), None)
            if m6 is None:
                serious.append(("bfq_member", "spec_mismatch", "no kind=6 recipe=4 member"))
            else:
                for val in (100000, 0x7FFFFFFF, 0xFFFFFFFF):
                    mm = bytearray(meta6["mraw"])
                    struct.pack_into("<I", mm, m6["rlen_pos"], val)
                    check_oob(f"k6_rlen_{val}", _ontc_rebuild(arc6, meta6, bytes(mm)), fq_p)
                check_oob("k6_trunc_rlen",
                          _ontc_rebuild(arc6, meta6, meta6["mraw"][:m6["rlen_pos"]]), fq_p)
                fr6 = m6["rstart"]
                for label, off, fmt, val in (("bfq_rawlen", 16, "<Q", 1 << 60),
                                             ("bfq_order", 24, "<I", 0xFFFFFFFF)):
                    mm = bytearray(meta6["mraw"])
                    struct.pack_into(fmt, mm, fr6 + off, val)
                    check_oob(label, _ontc_rebuild(arc6, meta6, bytes(mm)), fq_p, open_fail=False)

    for step, verdict, detail in serious:
        sink.add("platform", name, step, verdict, detail)
    detail = (f"archive={len(arc)}B recipe={cram_m['rlen'] if cram_m else 0}B "
              f"corrupt={counts.get('corrupt', 0)} clean_fail={counts.get('clean_fail', 0)} "
              f"accepted_valid={counts.get('accepted_valid', 0)} crafted={recipe_cases} "
              f"oob={counts.get('oob', 0)}")
    sink.add("platform", name, "suite", "ok" if not serious else "wrong_roundtrip", detail)
    return dict(feature=name, status="pass" if not serious else "fail",
                counts=counts, detail=detail,
                serious=[dict(step=s, verdict=v, detail=d) for s, v, d in serious])


def _mm_bam_fixture():
    """Tiny BAM with MM/ML tags exercising BAMZ v6 MM6 kind-0/1/2 tokens."""
    import struct

    def aux_z(tag, val):
        return tag + b"Z" + val + b"\x00"

    def aux_B(tag, subtype, vals):
        return tag + b"B" + subtype + struct.pack("<I", len(vals)) + bytes(vals)

    text = b"@HD\tVN:1.6\tSO:coordinate\n@SQ\tSN:chr1\tLN:1000\n"
    out = bytearray(formats.bam_header(text, [(b"chr1", 1000)]))
    mm_ok = b"C+m?,0,0;C+h?,0,0;"
    ml = [10, 11, 12, 13]
    out += formats.bam_record(0, 0, 60, 0, -1, -1, 0, b"mmread", [(8, 0)], b"ACGCGTAC",
                              bytes([30] * 8), aux=aux_z(b"MM", mm_ok) + aux_B(b"ML", b"C", ml))
    for i in range(8):
        seq = b"ACGT" * 30
        out += formats.bam_record(0, 100 + i * 130, 60, 0, -1, -1, 0, b"fill%d" % i,
                                  [(120, 0)], seq, bytes([30] * 120))
    out += formats.bam_record(0, 0, 60, 2048, -1, -1, 0, b"mmread",
                              [(4, 5), (4, 0), (4, 5)], b"", b"",
                              aux=aux_z(b"MM", mm_ok) + aux_B(b"ML", b"C", ml))
    out += formats.bam_record(0, 2000, 60, 0, -1, -1, 0, b"excread", [(4, 0)], b"ACGT",
                              bytes([30] * 4),
                              aux=aux_z(b"MM", b"C+m?,5;") + aux_B(b"ML", b"C", [7]))
    return bytes(out)


def probe_bamz6_mm6(cli, tmpdir, sink):
    """Wave 8C BAMZ v6 AUX_MM (MM6) round-trip + valid-CRC payload/AUX-blob corruption."""
    import struct
    name = "bamz6_mm6"
    serious = []
    counts = {}
    wd = os.path.join(tmpdir, "bamz6mm6")
    os.makedirs(wd, exist_ok=True)
    raw = _mm_bam_fixture()
    raw_p = os.path.join(wd, "mm.bam")
    common.write_file(raw_p, raw)

    def enc(block_size, threads=1):
        out_p = os.path.join(wd, "mm_%s_%s.ontz" % (block_size, threads))
        r = cli.run(["enc", "--codec", "bam2", "--block-size", str(block_size),
                     "--threads", str(threads), raw_p, out_p], timeout=120)
        v, d = common.classify(r)
        if v != "ok" or not os.path.exists(out_p):
            return None, d or r["stderr"].decode("utf-8", "replace")[:160]
        return common.read_file(out_p), None

    cont_multi, err = enc(1024, 1)
    if err:
        serious.append(("enc_multi", "wrong_roundtrip", err))
    cont_single, err2 = enc(100000, 1)
    if err2:
        serious.append(("enc_single", "wrong_roundtrip", err2))
    if cont_multi is None or cont_single is None:
        sink.add("platform", name, "suite", "wrong_roundtrip",
                 err or err2 or "encode failed")
        return dict(feature=name, status="fail", detail=err or err2 or "encode failed",
                    serious=[dict(step=s, verdict=v, detail=d) for s, v, d in serious])

    for label, cont in (("multi", cont_multi), ("single", cont_single)):
        try:
            pc = ref.parse_container(cont)
        except Exception as e:  # noqa: BLE001
            serious.append(("parse_" + label, "spec_mismatch", str(e)))
            continue
        counts[label + "_blocks"] = len(pc["blocks"])
        for b in pc["blocks"]:
            if b["comp"][:4] != b"BAMZ" or b["comp"][4] != 6:
                serious.append(("payload_" + label, "spec_mismatch",
                                "block %d payload %r (expected BAMZ v6)" % (b["seq"], b["comp"][:5])))
                break
        for th in (1, 4):
            rd = cli.run(["dec", "--threads", str(th), "-", "-"], stdin_data=cont, timeout=120)
            vd, dd = common.classify(rd)
            if vd != "ok":
                serious.append(("dec_%s_%dt" % (label, th), "wrong_roundtrip", dd))
            elif rd["stdout"] != raw:
                serious.append(("dec_%s_%dt" % (label, th), "silent_corruption",
                                "decoded %d != expected %d" % (len(rd["stdout"]), len(raw))))
    multi_p = os.path.join(wd, "multi.ontz")
    common.write_file(multi_p, cont_multi)
    ri = cli.run(["info", multi_p], timeout=30)
    info_txt = ri["stdout"].decode("utf-8", "replace")
    if ri["rc"] != 0 or "ver=6" not in info_txt:
        serious.append(("info", "spec_mismatch", info_txt[:160]))

    def mutate(cont, blk, off, xor=0x5A):
        b = bytearray(cont)
        start = blk["offset"]
        cstart = start + 40
        b[cstart + off] ^= xor
        comp = bytes(b[cstart:cstart + blk["comp_len"]])
        struct.pack_into("<I", b, start + 24, ref.crc32c(comp))
        struct.pack_into("<I", b, start + 36, ref.crc32c(bytes(b[start:start + 36])))
        return bytes(b)

    def aux_blob_offsets(comp):
        """Offsets of the compressed global AUX blob (carries MM6) inside a payload."""
        if len(comp) < 21:
            return []
        pflags = comp[5]
        pos = 20
        if pflags & 1:
            if pos + 8 > len(comp):
                return []
            hc = struct.unpack_from("<I", comp, pos + 4)[0]
            pos += 9 + hc
        if pflags & 2:
            if pos + 12 > len(comp):
                return []
            nm = struct.unpack_from("<I", comp, pos + 8)[0]
            pos += 12 + nm * 2
        if not (pflags & 8) or pos + 12 > len(comp):
            return []
        pos += 4
        gs_off = pos
        if gs_off + 12 > len(comp):
            return []
        clen = struct.unpack_from("<I", comp, gs_off + 8)[0]
        base = gs_off + 13
        if clen == 0 or base + clen > len(comp):
            return []
        return [base, base + clen // 2, base + clen - 1]

    def check_crafted(label, data):
        p = os.path.join(wd, "mut_%s.ontz" % label)
        common.write_file(p, data)
        out_p = os.path.join(wd, "mut_%s.out" % label)
        if os.path.exists(out_p):
            os.remove(out_p)
        counts["crafted"] = counts.get("crafted", 0) + 1
        rd = cli.run(["dec", "--threads", "1", p, out_p], timeout=60)
        vd, dd = common.classify(rd)
        if vd in ("trap", "crash", "timeout"):
            serious.append(("corrupt:" + label, vd, dd))
            return
        rv = cli.run(["verify", p], timeout=60)
        vv, dv = common.classify(rv)
        if vv in ("trap", "crash", "timeout"):
            serious.append(("verify:" + label, vv, dv))
            return
        if vd == "ok":
            if not os.path.exists(out_p) or common.read_file(out_p) != raw:
                serious.append(("corrupt:" + label, "silent_corruption",
                                "dec accepted mutated MM6 container with wrong output"))
            elif vv == "ok":
                counts["accepted_valid"] = counts.get("accepted_valid", 0) + 1
            else:
                serious.append(("verify:" + label, "spec_mismatch",
                                "dec ok but verify failed on the same container"))
        else:
            counts["clean_fail"] = counts.get("clean_fail", 0) + 1
            if vv == "ok":
                serious.append(("verify:" + label, "unexpected_accept",
                                "verify ok while dec rejected the mutated container"))

    for label, cont in (("multi", cont_multi), ("single", cont_single)):
        try:
            pc = ref.parse_container(cont)
        except Exception:  # noqa: BLE001
            continue
        for b in pc["blocks"]:
            comp = b["comp"]
            offs = set(aux_blob_offsets(comp))
            for frac in (0.25, 0.5, 0.75):
                offs.add(int(len(comp) * frac))
            offs.update([0, 1, 4, 5, 20, len(comp) - 1])
            for off in sorted(o for o in offs if 0 <= o < len(comp)):
                check_crafted("%s_b%d_off%d" % (label, b["seq"], off), mutate(cont, b, off))

    for step, verdict, detail in serious:
        sink.add("platform", name, step, verdict, detail)
    detail = ("blocks=%s/%s crafted=%d clean_fail=%d accepted_valid=%d" % (
        counts.get("multi_blocks"), counts.get("single_blocks"),
        counts.get("crafted", 0), counts.get("clean_fail", 0),
        counts.get("accepted_valid", 0)))
    sink.add("platform", name, "suite", "ok" if not serious else "wrong_roundtrip", detail)
    return dict(feature=name, status="pass" if not serious else "fail",
                counts=counts, detail=detail,
                serious=[dict(step=s, verdict=v, detail=d) for s, v, d in serious])


def _ontc_bgzf_block_sizes(recipe):
    """Return (tlen, n_blocks, [(raw_len, comp_len, comp_id, level)]) from a BGZF recipe."""
    import struct
    if len(recipe) < 6:
        return None
    tlen = struct.unpack_from("<H", recipe, 0)[0]
    if len(recipe) < 2 + tlen + 4:
        return None
    nb = struct.unpack_from("<I", recipe, 2 + tlen)[0]
    pos = 2 + tlen + 4
    blocks = []
    for _ in range(nb):
        if pos + 12 > len(recipe):
            return None
        raw_len, comp_len = struct.unpack_from("<II", recipe, pos)
        cid = recipe[pos + 8]
        lvl = recipe[pos + 9]
        pos += 12
        if cid == 2:
            pos += comp_len
        blocks.append((raw_len, comp_len, cid, lvl))
    return tlen, nb, blocks


def probe_wave10_ontc_range(cli, tmpdir, sink):
    """Wave 10C ONTC v2 streaming VCF/BED range decode: byte-exact slices + corrupt metadata/offsets."""
    import struct
    name = "ontc_stream_range"
    serious = []
    counts = {}
    wd = os.path.join(tmpdir, "ontcrange")
    os.makedirs(wd, exist_ok=True)
    vcf = formats.vcf_bytes(40000, seed=7)
    bed = formats.bed_bytes(12000, seed=8)
    vgz = formats.bgzf_bytes(vcf, 65280)
    bgz = formats.bgzf_bytes(bed, 65280)
    vp = os.path.join(wd, "big.vcf.gz")
    bp = os.path.join(wd, "big.bed.gz")
    common.write_file(vp, vgz)
    common.write_file(bp, bgz)
    spec = os.path.join(wd, "spec.tsv")
    common.write_file(spec, (f"{vp}\tontz+recipe\t-\tvcf\t-\n"
                             f"{bp}\tontz+recipe\t-\tbed\t-\n").encode())
    arc_p = os.path.join(wd, "range.ontc")
    r = cli.run(["corpus", "create", spec, arc_p, "--threads", "1",
                 "--codec-block-size", "262144", "--block-size", "16384"], timeout=180)
    v, d = common.classify(r)
    if v != "ok" or not os.path.exists(arc_p):
        sink.add("platform", name, "create", "wrong_roundtrip", d)
        sink.add("platform", name, "suite", "wrong_roundtrip", d)
        return dict(feature=name, status="fail", detail=d)
    arc = common.read_file(arc_p)
    rinfo = cli.run(["corpus", "info", arc_p], timeout=30)
    info_txt = rinfo["stdout"].decode("utf-8", "replace")
    if (rinfo["rc"] != 0 or "archive: ONTC v2" not in info_txt
            or "codec=vcf" not in info_txt or "codec=bed" not in info_txt):
        serious.append(("info", "spec_mismatch", info_txt[:160]))
    meta = _ontc_header_meta(arc)
    layout = None
    if meta is None:
        serious.append(("meta", "wrong_roundtrip", "cannot parse ONTC header/metadata"))
    else:
        try:
            layout = _ontc_layout(meta["mraw"], meta["version"])
        except Exception as e:  # noqa: BLE001
            serious.append(("layout", "wrong_roundtrip", str(e)))
    vcf_m = bed_m = None
    if layout is not None:
        for mm in layout["members"]:
            if mm["kind"] == 3 and mm["outer_recipe"] == 2:
                if mm["path"] == vp.encode():
                    vcf_m = mm
                elif mm["path"] == bp.encode():
                    bed_m = mm
        if vcf_m is None or bed_m is None:
            serious.append(("members", "spec_mismatch", "routed VCF/BED members missing"))
    counts["blocks"] = layout["nb"] if layout else 0
    counts["chunks"] = layout["nc"] if layout else 0

    for label, mp, orig in (("vcf", vp, vgz), ("bed", bp, bgz)):
        out_p = os.path.join(wd, f"full_{label}.gz")
        re_ = cli.run(["corpus", "extract", arc_p, mp, out_p, "--threads", "1"], timeout=120)
        ve, de = common.classify(re_)
        if ve != "ok" or not os.path.exists(out_p) or common.read_file(out_p) != orig:
            serious.append((f"extract_{label}", "silent_corruption", de or "full extract mismatch"))
    rv = cli.run(["corpus", "verify", arc_p, "--threads", "1"], timeout=120)
    vv, dv = common.classify(rv)
    if vv != "ok" or b"verify: OK (2 members)" not in rv["stdout"]:
        serious.append(("verify", "wrong_roundtrip", dv or rv["stdout"][-120:].decode()))

    ranges = {
        vp: [(0, 100), (1000, 8192), (len(vgz) // 4, 65536), (len(vgz) // 2, 3000),
             (len(vgz) - 200, 200), (len(vgz), 0), (len(vgz) - 100, 100000), (0, 0),
             (len(vgz) // 2, 0)],
        bp: [(0, 50), (500, 3000), (len(bgz) // 2, 500), (len(bgz) - 100, 100),
             (len(bgz), 0), (len(bgz) // 4, 65536), (0, 0)],
    }
    origins = {vp: vgz, bp: bgz}
    for mp, mm in ((vp, vcf_m), (bp, bed_m)):
        if mm is not None:
            parsed = _ontc_bgzf_block_sizes(mm["recipe"])
            if parsed is not None and len(parsed[2]) > 1:
                b0_size = parsed[2][0][1] + 26
                olen = len(origins[mp])
                if 0 < b0_size < olen:
                    ranges[mp].append((b0_size, min(65536, olen - b0_size)))
                    ranges[mp].append((b0_size + 100, 2000))
    for mp, rlist in ranges.items():
        orig = origins[mp]
        for k, (off, ln) in enumerate(rlist):
            if off < 0 or off > len(orig):
                continue
            out_p = os.path.join(wd, f"rng_{os.path.basename(mp)}_{k}.bin")
            if os.path.exists(out_p):
                os.remove(out_p)
            rr = cli.run(["corpus", "range", arc_p, mp, str(off), str(ln), out_p], timeout=120)
            vr, dr = common.classify(rr)
            exp = orig[off:min(off + ln, len(orig))]
            counts["range_ok"] = counts.get("range_ok", 0) + 1
            if vr != "ok":
                serious.append((f"range:{os.path.basename(mp)}:{off}+{ln}", "wrong_roundtrip", dr))
                continue
            if not os.path.exists(out_p) or common.read_file(out_p) != exp:
                serious.append((f"range:{os.path.basename(mp)}:{off}+{ln}", "silent_corruption",
                                "range output differs from original slice"))
        off, ln = (len(orig) // 3, 4096)
        rs = cli.run(["corpus", "range", arc_p, mp, str(off), str(ln), "-"], timeout=120)
        if rs["rc"] != 0 or rs["stdout"] != orig[off:off + ln]:
            serious.append((f"range_stdout:{os.path.basename(mp)}", "silent_corruption",
                            "stdout range mismatch"))

    for label, args in (
        ("start_oob", ["corpus", "range", arc_p, vp, str(len(vgz) + 1), "0", os.path.join(wd, "x.bin")]),
        ("len_oob_start", ["corpus", "range", arc_p, vp, str(len(vgz) + 10), "5", os.path.join(wd, "x.bin")]),
        ("missing_member", ["corpus", "range", arc_p, os.path.join(wd, "nope.bin"), "0", "16", os.path.join(wd, "x.bin")]),
    ):
        rr = cli.run(args, timeout=30)
        vr, dr = common.classify(rr)
        counts["bad_request"] = counts.get("bad_request", 0) + 1
        if vr in ("trap", "crash", "timeout"):
            serious.append((f"badreq:{label}", vr, dr))
        elif vr == "ok":
            serious.append((f"badreq:{label}", "unexpected_accept", "invalid range accepted"))
        else:
            counts["bad_request_clean_fail"] = counts.get("bad_request_clean_fail", 0) + 1

    counts["crafted"] = 0
    counts["clean_fail"] = 0
    counts["accepted_valid"] = 0
    vcf_off, vcf_len = len(vgz) // 4, 8192
    vcf_exp = vgz[vcf_off:vcf_off + vcf_len]

    def check(label, data):
        counts["crafted"] += 1
        p = os.path.join(wd, f"mut_{label}.ontc")
        common.write_file(p, data)
        out_p = os.path.join(wd, "mut_out.bin")
        if os.path.exists(out_p):
            os.remove(out_p)
        rr = cli.run(["corpus", "range", p, vp, str(vcf_off), str(vcf_len), out_p], timeout=30)
        vr, dr = common.classify(rr)
        if vr in ("trap", "crash", "timeout"):
            serious.append((f"mut:{label}:range", vr, dr))
            return
        rv2 = cli.run(["corpus", "verify", p, "--threads", "1"], timeout=30)
        vv2, dv2 = common.classify(rv2)
        if vv2 in ("trap", "crash", "timeout"):
            serious.append((f"mut:{label}:verify", vv2, dv2))
            return
        if vr == "ok":
            if not os.path.exists(out_p) or common.read_file(out_p) != vcf_exp:
                serious.append((f"mut:{label}", "silent_corruption",
                                "range accepted mutated archive with wrong bytes"))
            else:
                counts["accepted_valid"] += 1
        else:
            counts["clean_fail"] += 1
            if vv2 == "ok":
                serious.append((f"mut:{label}", "unexpected_accept",
                                "verify ok while range rejected mutated archive"))

    if meta is not None and layout is not None and vcf_m is not None:
        mraw = meta["mraw"]

        def rebuild(new_mraw, hdr_counts=None):
            return _ontc_rebuild(arc, meta, bytes(new_mraw), hdr_counts)

        def patch_m(label, pos, fmt, val):
            m = bytearray(mraw)
            struct.pack_into(fmt, m, pos, val)
            check(label, rebuild(m))

        def patch_m_bytes(label, pos, bs):
            m = bytearray(mraw)
            m[pos:pos + len(bs)] = bs
            check(label, rebuild(m))

        for bi in sorted(set([0, layout["nb"] - 1])):
            base = layout["bt_off"] + bi * 24
            for lbl, rel, fmt, val in (
                ("off0", 0, "<Q", 0),
                ("offhuge", 0, "<Q", 0xFFFFFFFFFFFFFFF0),
                ("offpast", 0, "<Q", len(arc) + 100),
                ("complen0", 8, "<I", 0),
                ("complenhuge", 8, "<I", 0xFFFFFFFF),
                ("rawlen0", 12, "<I", 0),
                ("rawlenhuge", 12, "<I", 0xFFFFFFFF),
                ("codec4", 16, "<B", 4),
                ("rawcrc", 20, "<I", 0xDEADBEEF),
            ):
                if layout["nb"] > 0:
                    patch_m(f"b{bi}_{lbl}", base + rel, fmt, val)
        for ci in sorted(set([0, layout["nc"] // 2, layout["nc"] - 1])):
            if layout["nc"] > 0:
                base = layout["ct_off"] + ci * 4
                for lbl, val in (("chunklen0", 0), ("chunklenhuge", 0xFFFFFFFF)):
                    patch_m(f"c{ci}_{lbl}", base, "<I", val)
        p0 = vcf_m["path_len_pos"]
        slen = struct.unpack_from("<H", mraw, p0)[0]
        fbase = p0 + 2 + slen
        for lbl, rel, fmt, val in (
            ("rawsize0", 4, "<Q", 0), ("rawsizehuge", 4, "<Q", 1 << 60),
            ("contentsize0", 12, "<Q", 0), ("contentsizehuge", 12, "<Q", 1 << 60),
            ("logical0", 20, "<Q", 0), ("logicalhuge", 20, "<Q", 1 << 60),
        ):
            patch_m(lbl, fbase + rel, fmt, val)
        for lbl, rel in (("sha_flip", 28), ("chunk_sha_flip", 60), ("logical_sha_flip", 92)):
            m = bytearray(mraw)
            m[fbase + rel] ^= 0x01
            check(lbl, rebuild(m))
        patch_m("nch_huge", vcf_m["nch_pos"], "<I", 0xFFFFFFFF)
        patch_m("nch_zero", vcf_m["nch_pos"], "<I", 0)
        patch_m_bytes("cid_varint_oob", vcf_m["nch_pos"] + 4, b"\xff\xff\xff\xff\x7f")
        patch_m("rlen_huge", vcf_m["rlen_pos"], "<I", 100000)
        patch_m("rlen_zero", vcf_m["rlen_pos"], "<I", 0)
        rs = vcf_m["rstart"]
        patch_m("recipe_tlen0", rs, "<H", 0)
        patch_m("recipe_tlen_big", rs, "<H", 0xFFFF)
        patch_m("recipe_nblocks_huge", rs + 2 + 16, "<I", 0xFFFFFFFF)
        patch_m("recipe_nblocks0", rs + 2 + 16, "<I", 0)
        b0 = rs + 2 + 16 + 4
        patch_m("recipe_b0_rawlen_huge", b0, "<I", 0xFFFFFFFF)
        patch_m("recipe_b0_complen_huge", b0 + 4, "<I", 0xFFFFFFFF)
        if len(mraw) >= b0 + 12:
            c0 = struct.unpack_from("<I", mraw, b0 + 4)[0]
            if c0 > 8:
                patch_m("recipe_b0_complen_minus8", b0 + 4, "<I", c0 - 8)
        patch_m("recipe_b0_compid_99", b0 + 8, "<B", 99)
        for lbl, off, fmt, val in (
            ("hdr_meta_off0", 40, "<Q", 0),
            ("hdr_meta_offhuge", 40, "<Q", 0xFFFFFFFFFFFFFFF0),
            ("hdr_meta_comphuge", 48, "<Q", 0x7FFFFFFFFFFFFFFF),
            ("hdr_meta_rawhuge", 56, "<Q", 0x7FFFFFFFFFFFFFFF),
            ("hdr_data_off0", 64, "<Q", 0),
            ("hdr_data_offhuge", 64, "<Q", 0xFFFFFFFFFFFFFFF0),
            ("hdr_version1", 4, "<B", 1),
            ("hdr_version3", 4, "<B", 3),
            ("hdr_meta_codec9", 6, "<B", 9),
        ):
            check(lbl, _ontc_bad_header(arc, off, fmt, val))
        base_counts = [layout["nm"], layout["nr"], layout["nc"], layout["nb"]]
        for lbl, idx in (("hdr_nm_huge", 0), ("hdr_nr_huge", 1), ("hdr_nc_huge", 2), ("hdr_nb_huge", 3)):
            hc = list(base_counts)
            hc[idx] = 0xFFFFFFFF
            check(lbl, _ontc_rebuild(arc, meta, bytes(mraw), tuple(hc)))
    if meta is not None:
        offs = {0, 4, 6, 20, 40, 48, 56, 64, 80, 84, 88, 95, 96, len(arc) // 2, len(arc) - 1,
                meta["meta_off"], meta["meta_off"] + meta["meta_comp_len"] // 2,
                meta["meta_off"] + meta["meta_comp_len"] - 1}
        for off in sorted(o for o in offs if 0 <= o < len(arc)):
            b = bytearray(arc)
            b[off] ^= 0x01
            check(f"flip{off}", bytes(b))
        cuts = {0, 1, 16, 40, 64, 95, 96, meta["meta_off"],
                meta["meta_off"] + meta["meta_comp_len"] // 2,
                meta["meta_off"] + meta["meta_comp_len"] - 1, len(arc) // 2, len(arc) - 1}
        for n in sorted(c for c in cuts if 0 <= c < len(arc)):
            check(f"trunc{n}", arc[:n])
        for extra in (1, 64):
            check(f"append{extra}", arc + b"\x00" * extra)

    for step, verdict, detail in serious:
        sink.add("platform", name, step, verdict, detail)
    detail = (f"blocks={counts.get('blocks')} chunks={counts.get('chunks')} "
              f"ranges={counts.get('range_ok', 0)} crafted={counts.get('crafted', 0)} "
              f"clean_fail={counts.get('clean_fail', 0)} accepted_valid={counts.get('accepted_valid', 0)}")
    sink.add("platform", name, "suite", "ok" if not serious else "wrong_roundtrip", detail)
    return dict(feature=name, status="pass" if not serious else "fail", counts=counts,
                detail=detail, serious=[dict(step=s, verdict=v, detail=d) for s, v, d in serious])


def probe_wave10_bamz_ra(cli, tmpdir, sink):
    """Wave 10D BAMZ multi-block random access: byte-exact outputs + bad indices/truncated containers."""
    import re
    import struct
    name = "bamz_random_access"
    serious = []
    counts = {}
    wd = os.path.join(tmpdir, "bamzra")
    os.makedirs(wd, exist_ok=True)
    raw = _mm_bam_fixture()
    raw_p = os.path.join(wd, "mm.bam")
    common.write_file(raw_p, raw)
    l_text = struct.unpack_from("<I", raw, 4)[0]
    off = 8 + l_text
    n_ref = struct.unpack_from("<I", raw, off)[0]
    off += 4
    ref_names = []
    for _ in range(n_ref):
        l_name = struct.unpack_from("<I", raw, off)[0]
        off += 4
        ref_names.append(raw[off:off + l_name - 1].decode("utf-8", "replace"))
        off += l_name + 4
    recs = []
    while off + 4 <= len(raw):
        bs = struct.unpack_from("<I", raw, off)[0]
        if off + 4 + bs > len(raw):
            break
        rec = raw[off:off + 4 + bs]
        ref_id, pos, lrn, mapq, bin_, ncig, flag, lseq = struct.unpack_from("<iiBBHHHi", rec, 4)
        rl = 0
        coff = 36 + lrn
        for k in range(ncig):
            c = struct.unpack_from("<I", rec, coff + 4 * k)[0]
            if (c & 0xF) in (0, 2, 3, 7, 8):
                rl += c >> 4
        recs.append(dict(bytes=rec, ref=ref_id, pos=pos, flag=flag, rlen=max(rl, 1)))
        off += 4 + bs
    cont_p = os.path.join(wd, "mm.ontz")
    r = cli.run(["enc", "--codec", "bam2", "--block-size", "1024", "--threads", "1", raw_p, cont_p], timeout=120)
    v, d = common.classify(r)
    if v != "ok" or not os.path.exists(cont_p):
        sink.add("platform", name, "enc", "wrong_roundtrip", d)
        sink.add("platform", name, "suite", "wrong_roundtrip", d)
        return dict(feature=name, status="fail", detail=d)
    cont = common.read_file(cont_p)
    rd = cli.run(["dec", "--threads", "1", cont_p, "-"], timeout=60)
    if rd["rc"] != 0 or rd["stdout"] != raw:
        serious.append(("dec_full", "silent_corruption", "full dec mismatch"))
    ri = cli.run(["info", cont_p], timeout=30)
    info_txt = ri["stdout"].decode("utf-8", "replace")
    m = re.search(r"blocks:\s*(\d+)", info_txt)
    n_blocks = int(m.group(1)) if m else 0
    counts["blocks"] = n_blocks
    counts["records"] = len(recs)
    if n_blocks < 2:
        serious.append(("multiblock", "spec_mismatch", f"expected >=2 blocks, got {n_blocks}"))
    block_bytes = []
    for bi in range(n_blocks):
        rb = cli.run(["get-block", cont_p, str(bi), "-", "--threads", "1"], timeout=60)
        vb, db = common.classify(rb)
        if vb != "ok":
            serious.append((f"get_block_{bi}", "wrong_roundtrip", db))
            block_bytes.append(b"")
        else:
            block_bytes.append(rb["stdout"])
    if n_blocks and b"".join(block_bytes) != raw:
        serious.append(("get_block_concat", "silent_corruption",
                        "get-block outputs do not concatenate to raw BAM"))
    rb2 = cli.run(["get-block", cont_p, "0", "-", "--threads", "2"], timeout=60)
    if n_blocks and (rb2["rc"] != 0 or rb2["stdout"] != block_bytes[0]):
        serious.append(("get_block_threads", "silent_corruption", "get-block --threads 2 mismatch"))
    out_blk = os.path.join(wd, "blk0.bin")
    rbo = cli.run(["get-block", cont_p, "0", out_blk, "--threads", "1"], timeout=60)
    if n_blocks and (rbo["rc"] != 0 or not os.path.exists(out_blk)
                     or common.read_file(out_blk) != block_bytes[0]):
        serious.append(("get_block_outfile", "silent_corruption", "get-block file output mismatch"))

    side_p = cont_p + ".oidx"
    ridx = cli.run(["index", "build", cont_p, "--threads", "1", "--json"], timeout=60)
    vi, di = common.classify(ridx)
    if vi != "ok" or not os.path.exists(side_p):
        serious.append(("index_build", "wrong_roundtrip", di))
    else:
        try:
            j = json.loads(ridx["stdout"].decode())
            if (j.get("version") != 3 or j.get("format") != "bam"
                    or j.get("n_blocks") != n_blocks or j.get("n_records") != len(recs)):
                serious.append(("index_json", "spec_mismatch",
                                f"index json {j.get('version')}/{j.get('format')}/"
                                f"{j.get('n_blocks')}/{j.get('n_records')}"))
        except Exception as e:  # noqa: BLE001
            serious.append(("index_json", "wrong_roundtrip", str(e)))
    good_side = common.read_file(side_p) if os.path.exists(side_p) else b""

    def region_expected(start, end, chrom="chr1"):
        if chrom not in ref_names:
            return b""
        ref_id = ref_names.index(chrom)
        return b"".join(rc["bytes"] for rc in recs
                        if rc["ref"] == ref_id and rc["pos"] < end
                        and rc["pos"] + rc["rlen"] > start)

    for idx in sorted(set([0, len(recs) // 2, len(recs) - 1])):
        rr = cli.run(["get-record", cont_p, str(idx), "-", "--threads", "1"], timeout=60)
        vr, dr = common.classify(rr)
        if vr != "ok" or rr["stdout"] != recs[idx]["bytes"]:
            serious.append((f"get_record_{idx}", "silent_corruption", dr or "record bytes mismatch"))
    rr2 = cli.run(["get-record", cont_p, str(len(recs) // 2), "-", "--threads", "2"], timeout=60)
    if rr2["rc"] != 0 or rr2["stdout"] != recs[len(recs) // 2]["bytes"]:
        serious.append(("get_record_threads", "silent_corruption", "get-record --threads 2 mismatch"))

    regions = [(0, 1000), (100, 300), (1900, 3000), (0, 1), (2500, 2600)]
    for start, end in regions:
        exp = region_expected(start, end)
        rg = cli.run(["get-region", cont_p, "chr1", str(start), str(end), "-", "--threads", "1"], timeout=60)
        vg, dg = common.classify(rg)
        if vg != "ok" or rg["stdout"] != exp:
            serious.append((f"get_region_{start}_{end}", "silent_corruption",
                            dg or f"region bytes mismatch {len(rg['stdout'])} != {len(exp)}"))
    rg2 = cli.run(["get-region", cont_p, "chr1", "0", "1000", "-", "--threads", "2"], timeout=60)
    if rg2["rc"] != 0 or rg2["stdout"] != region_expected(0, 1000):
        serious.append(("get_region_threads", "silent_corruption", "get-region --threads 2 mismatch"))

    for start, length in [(0, 100), (len(raw) // 2, 500), (len(raw) - 50, 50)]:
        rg = cli.run(["get-range", cont_p, str(start), str(length), "-", "--threads", "1"], timeout=60)
        vg, dg = common.classify(rg)
        if vg != "ok" or rg["stdout"] != raw[start:start + length]:
            serious.append((f"get_range_{start}_{length}", "silent_corruption", dg or "range bytes mismatch"))

    sam_exp = None
    st = formats.find_tool("samtools")
    if st:
        rs = common.run_cmd([st, "view", "-h", "--no-PG", raw_p], timeout=30)
        if rs["rc"] == 0:
            sam_exp = rs["stdout"]
    if sam_exp is None:
        rb = cli.run(["bam2sam", raw_p, "-"], timeout=30)
        if rb["rc"] == 0:
            sam_exp = rb["stdout"]
    rbs = cli.run(["bam2sam", cont_p, "-", "--threads", "1"], timeout=60)
    if rbs["rc"] != 0 or (sam_exp is not None and rbs["stdout"] != sam_exp):
        serious.append(("bam2sam", "silent_corruption", "bam2sam mismatch vs samtools"))
    rbs2 = cli.run(["bam2sam", cont_p, "-", "--threads", "2"], timeout=60)
    if rbs2["rc"] != 0 or (sam_exp is not None and rbs2["stdout"] != sam_exp):
        serious.append(("bam2sam_threads", "silent_corruption", "bam2sam --threads 2 mismatch"))

    def bad_case(label, args, expect_ok_check):
        counts["bad"] = counts.get("bad", 0) + 1
        rr = cli.run(args, timeout=30)
        vr, dr = common.classify(rr)
        if vr in ("trap", "crash", "timeout"):
            serious.append((label, vr, dr))
            return
        if vr == "ok":
            ok = expect_ok_check(rr["stdout"])
            if ok:
                counts["bad_accepted_valid"] = counts.get("bad_accepted_valid", 0) + 1
            else:
                serious.append((label, "silent_corruption", "accepted bad input with wrong output"))
        else:
            counts["bad_clean_fail"] = counts.get("bad_clean_fail", 0) + 1

    bad_case("blk_oob", ["get-block", cont_p, str(n_blocks), "-"], lambda b: False)
    bad_case("blk_oob2", ["get-block", cont_p, "999999", "-"], lambda b: False)
    bad_case("blk_nonnum", ["get-block", cont_p, "abc", "-"], lambda b: False)
    bad_case("rec_oob", ["get-record", cont_p, str(len(recs)), "-"], lambda b: False)
    bad_case("rec_oob2", ["get-record", cont_p, "999999", "-"], lambda b: False)
    bad_case("range_oob", ["get-range", cont_p, str(len(raw) + 1), "10", "-"], lambda b: False)
    bad_case("range_tail", ["get-range", cont_p, str(len(raw) - 10), "1000", "-"],
             lambda b: b == raw[-10:])
    bad_case("region_missing_chrom", ["get-region", cont_p, "chrMissing", "0", "100", "-"],
             lambda b: b == b"")
    bad_case("region_start_gt_end", ["get-region", cont_p, "chr1", "500", "100", "-"],
             lambda b: b == b"")
    bad_case("block_threads_999", ["get-block", cont_p, "0", "-", "--threads", "999"],
             lambda b: b == block_bytes[0] if block_bytes else False)

    other_raw = formats.bam_bytes(3, seed=99)
    other_p = os.path.join(wd, "other.bam")
    common.write_file(other_p, other_raw)
    other_c = os.path.join(wd, "other.ontz")
    ro = cli.run(["enc", "--codec", "bam2", "--block-size", "1024", "--threads", "1",
                  other_p, other_c], timeout=60)
    vo, do = common.classify(ro)
    if vo != "ok" or not os.path.exists(other_c):
        serious.append(("sidecar_other_enc", "wrong_roundtrip", do))
    else:
        other_s = other_c + ".oidx"
        rbo = cli.run(["index", "build", other_c, "--threads", "1", "--json"], timeout=60)
        vbo, dbo = common.classify(rbo)
        if vbo != "ok" or not os.path.exists(other_s):
            serious.append(("sidecar_other_index", "wrong_roundtrip", dbo))
        else:
            counts["sidecar_bind"] = 2
            bad_case("sidecar_other_record",
                     ["get-record", cont_p, "0", "-", "--index", other_s], lambda b: False)
            bad_case("sidecar_other_region",
                     ["get-region", cont_p, "chr1", "0", "1000", "-", "--index", other_s],
                     lambda b: False)

    if good_side:
        side_cases = []
        for n in sorted(set([0, 4, 8, 16, len(good_side) // 2, len(good_side) - 1])):
            if 0 <= n < len(good_side):
                side_cases.append((f"side_trunc{n}", good_side[:n]))
        for off in sorted(set([0, 4, 8, 12, 16, 24, len(good_side) // 2, len(good_side) - 1])):
            if 0 <= off < len(good_side):
                b = bytearray(good_side)
                b[off] ^= 0x01
                side_cases.append((f"side_flip{off}", bytes(b)))
        side_cases.append(("side_zeros", b"\x00" * len(good_side)))
        if len(good_side) > 128 + 20:
            b = bytearray(good_side)
            b[96] ^= 1
            body_len = len(b) - 20
            struct.pack_into("<I", b, body_len, ref.crc32c(bytes(b[:body_len])))
            side_cases.append(("side_sha_flip_resealed", bytes(b)))
            v2 = bytearray(good_side[:96]) + bytearray(good_side[128:len(good_side) - 20])
            v2[5] = 2
            v2_len = len(v2)
            v2 += struct.pack("<I", ref.crc32c(bytes(v2)))
            v2 += struct.pack("<Q", v2_len + 20)
            v2 += b"ONTZIEND"
            side_cases.append(("side_legacy_v2", bytes(v2)))
        for lbl, sb in side_cases:
            sp = os.path.join(wd, f"{lbl}.oidx")
            common.write_file(sp, sb)
            counts["sidecar"] = counts.get("sidecar", 0) + 1
            for cname, args, exp in (
                ("record0", ["get-record", cont_p, "0", "-", "--index", sp], recs[0]["bytes"]),
                ("region", ["get-region", cont_p, "chr1", "0", "1000", "-", "--index", sp],
                 region_expected(0, 1000)),
            ):
                rr = cli.run(args, timeout=30)
                vr, dr = common.classify(rr)
                if vr in ("trap", "crash", "timeout"):
                    serious.append((f"{lbl}:{cname}", vr, dr))
                elif vr == "ok":
                    if rr["stdout"] == exp:
                        counts["sidecar_ok"] = counts.get("sidecar_ok", 0) + 1
                    else:
                        serious.append((f"{lbl}:{cname}", "silent_corruption",
                                        "bad sidecar accepted with wrong output"))
                else:
                    counts["sidecar_clean_fail"] = counts.get("sidecar_clean_fail", 0) + 1

    cuts = sorted(set([0, 1, 8, 16, 40, 64, len(cont) // 2, len(cont) - 1]))
    for cut in cuts:
        if cut >= len(cont):
            continue
        cp = os.path.join(wd, f"cut_{cut}.ontz")
        common.write_file(cp, cont[:cut])
        counts["trunc_cases"] = counts.get("trunc_cases", 0) + 1
        exp_region = region_expected(0, 1000)
        for cname, args, exp in (
            ("dec", ["dec", "--threads", "1", cp, "-"], raw),
            ("get_block0", ["get-block", cp, "0", "-", "--threads", "1"], block_bytes[0] if block_bytes else b""),
            ("get_record0", ["get-record", cp, "0", "-"], recs[0]["bytes"]),
            ("get_region", ["get-region", cp, "chr1", "0", "1000", "-"], exp_region),
            ("get_range", ["get-range", cp, "0", "100", "-"], raw[:100]),
            ("bam2sam", ["bam2sam", cp, "-"], sam_exp if sam_exp is not None else b""),
        ):
            rr = cli.run(args, timeout=30)
            vr, dr = common.classify(rr)
            if vr in ("trap", "crash", "timeout"):
                serious.append((f"trunc{cut}:{cname}", vr, dr))
            elif vr == "ok":
                if rr["stdout"] == exp:
                    counts["trunc_ok"] = counts.get("trunc_ok", 0) + 1
                else:
                    serious.append((f"trunc{cut}:{cname}", "silent_corruption",
                                    "truncated container accepted with wrong output"))
            else:
                counts["trunc_clean_fail"] = counts.get("trunc_clean_fail", 0) + 1

    flips = sorted(set([0, 4, 8, 16, 24, 32, 40, 48, 56, 64, 100, len(cont) // 2, len(cont) - 5, len(cont) - 1]))
    for off in flips:
        if not (0 <= off < len(cont)):
            continue
        b = bytearray(cont)
        b[off] ^= 0x01
        fp = os.path.join(wd, f"flip_{off}.ontz")
        common.write_file(fp, bytes(b))
        counts["flip_cases"] = counts.get("flip_cases", 0) + 1
        exp_region = region_expected(0, 1000)
        for cname, args, exp in (
            ("get_block0", ["get-block", fp, "0", "-", "--threads", "1"], block_bytes[0] if block_bytes else b""),
            ("get_record0", ["get-record", fp, "0", "-"], recs[0]["bytes"]),
            ("get_region", ["get-region", fp, "chr1", "0", "1000", "-"], exp_region),
            ("bam2sam", ["bam2sam", fp, "-"], sam_exp if sam_exp is not None else b""),
        ):
            rr = cli.run(args, timeout=30)
            vr, dr = common.classify(rr)
            if vr in ("trap", "crash", "timeout"):
                serious.append((f"flip{off}:{cname}", vr, dr))
            elif vr == "ok":
                if rr["stdout"] == exp:
                    counts["flip_ok"] = counts.get("flip_ok", 0) + 1
                else:
                    serious.append((f"flip{off}:{cname}", "silent_corruption",
                                    "mutated container accepted with wrong output"))
            else:
                counts["flip_clean_fail"] = counts.get("flip_clean_fail", 0) + 1

    for step, verdict, detail in serious:
        sink.add("platform", name, step, verdict, detail)
    detail = (f"blocks={counts.get('blocks')} records={counts.get('records')} "
              f"bad={counts.get('bad', 0)} sidecar={counts.get('sidecar', 0)} "
              f"trunc={counts.get('trunc_cases', 0)} flips={counts.get('flip_cases', 0)}")
    sink.add("platform", name, "suite", "ok" if not serious else "wrong_roundtrip", detail)
    return dict(feature=name, status="pass" if not serious else "fail", counts=counts,
                detail=detail, serious=[dict(step=s, verdict=v, detail=d) for s, v, d in serious])


def _ontc_block_entries(mraw, layout):
    """Return ONTC v2 block-table entries with file offsets and field offsets."""
    import struct
    out = []
    for bi in range(layout["nb"]):
        base = layout["bt_off"] + bi * 24
        off, cl, rl, codec = struct.unpack_from("<QIIB", mraw, base)
        crc = struct.unpack_from("<I", mraw, base + 20)[0]
        out.append(dict(off=off, comp_len=cl, raw_len=rl, codec=codec, raw_crc=crc, base=base))
    return out


def _ontc_patch_block_entry(mraw, layout, bi, off=None, comp_len=None, raw_len=None,
                            codec=None, raw_crc=None):
    import struct
    m = bytearray(mraw)
    base = layout["bt_off"] + bi * 24
    if off is not None:
        struct.pack_into("<Q", m, base, off)
    if comp_len is not None:
        struct.pack_into("<I", m, base + 8, comp_len)
    if raw_len is not None:
        struct.pack_into("<I", m, base + 12, raw_len)
    if codec is not None:
        m[base + 16] = codec
    if raw_crc is not None:
        struct.pack_into("<I", m, base + 20, raw_crc)
    return bytes(m)


def _ontc_codec_hist(entries):
    names = {0: "raw", 1: "zstd", 2: "lzma", 3: "dna_cm"}
    h = {}
    for e in entries:
        k = names.get(e["codec"], f"codec{e['codec']}")
        h[k] = h.get(k, 0) + 1
    return h


def probe_wave12_ontc_dna_cm(cli, tmpdir, sink):
    """Wave 12A ONTC DNA-CM block codec: roundtrip/range, payload/metadata corruption, --no-dna-cm."""
    import random
    import struct
    name = "ontc_dna_cm"
    serious = []
    counts = {}
    wd = os.path.join(tmpdir, "ontcdna")
    os.makedirs(wd, exist_ok=True)
    rng = random.Random(42)
    dna = bytes(rng.choice(b"ACGT") for _ in range(196608))
    raw_p = os.path.join(wd, "dna.raw")
    common.write_file(raw_p, dna)
    arc_p = os.path.join(wd, "dna.ontc")
    r = cli.run(["corpus", "create", raw_p, arc_p, "--block-size", "65536",
                 "--threads", "1"], timeout=180)
    v, d = common.classify(r)
    if v != "ok" or not os.path.exists(arc_p):
        sink.add("platform", name, "create", "wrong_roundtrip", d)
        sink.add("platform", name, "suite", "wrong_roundtrip", d)
        return dict(feature=name, status="fail", detail=d)
    arc = common.read_file(arc_p)
    ri = cli.run(["corpus", "info", arc_p], timeout=30)
    info = ri["stdout"].decode("utf-8", "replace")
    if ri["rc"] != 0 or "archive: ONTC v2" not in info or "blocks=3" not in info:
        serious.append(("info", "spec_mismatch", info[:160]))
    meta = _ontc_header_meta(arc)
    layout = None
    if meta is None:
        serious.append(("meta", "wrong_roundtrip", "cannot parse ONTC header/metadata"))
    else:
        try:
            layout = _ontc_layout(meta["mraw"], meta["version"])
        except Exception as e:  # noqa: BLE001
            serious.append(("layout", "wrong_roundtrip", str(e)))
    entries = _ontc_block_entries(meta["mraw"], layout) if (meta is not None and layout is not None) else []
    dna_blocks = [bi for bi, e in enumerate(entries) if e["codec"] == 3]
    hist = _ontc_codec_hist(entries)
    counts["blocks"] = len(entries)
    counts["dna_cm_blocks"] = len(dna_blocks)
    counts["raw_blocks"] = hist.get("raw", 0)
    counts["zstd_blocks"] = hist.get("zstd", 0)
    counts["lzma_blocks"] = hist.get("lzma", 0)
    if len(entries) < 1 or len(dna_blocks) == 0:
        serious.append(("codec_hist", "spec_mismatch",
                        f"expected DNA-CM blocks, got {hist}"))

    def run_valid(label, path):
        rv = cli.run(["corpus", "verify", path, "--threads", "1"], timeout=120)
        vv, dv = common.classify(rv)
        if vv != "ok" or b"verify: OK (1 members)" not in rv["stdout"]:
            serious.append((f"verify_{label}", "wrong_roundtrip",
                            dv or rv["stdout"][-120:].decode("utf-8", "replace")))
        re_ = cli.run(["corpus", "extract", path, raw_p, "-"], timeout=120)
        ve, de = common.classify(re_)
        if ve != "ok" or re_["stdout"] != dna:
            serious.append((f"extract_{label}", "silent_corruption",
                            de or f"extract mismatch {len(re_['stdout'])} vs {len(dna)}"))

    run_valid("dna_cm", arc_p)
    for k, (off, ln) in enumerate([(0, 100), (100000, 50000), (len(dna) - 1000, 2000),
                                   (0, 0), (len(dna) - 10, 100), (len(dna), 0), (70000, 100)]):
        out_p = os.path.join(wd, f"valid_range_{k}.bin")
        if os.path.exists(out_p):
            os.remove(out_p)
        rr = cli.run(["corpus", "range", arc_p, raw_p, str(off), str(ln), out_p], timeout=120)
        vr, dr = common.classify(rr)
        exp = dna[off:min(off + ln, len(dna))]
        if vr != "ok" or not os.path.exists(out_p) or common.read_file(out_p) != exp:
            serious.append((f"range_{off}+{ln}", "silent_corruption",
                            dr or "valid DNA-CM range mismatch"))
        else:
            counts["range_ok"] = counts.get("range_ok", 0) + 1

    opt_p = os.path.join(wd, "dna_opt.ontc")
    ro = cli.run(["corpus", "create", raw_p, opt_p, "--block-size", "65536",
                  "--threads", "1", "--no-dna-cm"], timeout=180)
    vo, do = common.classify(ro)
    if vo != "ok" or not os.path.exists(opt_p):
        serious.append(("opt_out_create", "wrong_roundtrip", do))
    else:
        opt_arc = common.read_file(opt_p)
        ometa = _ontc_header_meta(opt_arc)
        olay = _ontc_layout(ometa["mraw"], ometa["version"]) if ometa is not None else None
        oent = _ontc_block_entries(ometa["mraw"], olay) if (ometa is not None and olay is not None) else []
        ohist = _ontc_codec_hist(oent)
        counts["opt_out_blocks"] = len(oent)
        counts["opt_out_dna_cm"] = ohist.get("dna_cm", 0)
        counts["opt_out_zstd"] = ohist.get("zstd", 0)
        counts["opt_out_lzma"] = ohist.get("lzma", 0)
        counts["opt_out_raw"] = ohist.get("raw", 0)
        counts["dna_cm_bytes"] = len(arc)
        counts["opt_out_bytes"] = len(opt_arc)
        if len(oent) == 0 or counts["opt_out_dna_cm"] != 0:
            serious.append(("opt_out_codecs", "spec_mismatch",
                            f"--no-dna-cm archive codecs {ohist}"))
        if any(e["codec"] not in (0, 1, 2) for e in oent):
            serious.append(("opt_out_unknown_codec", "spec_mismatch",
                            f"--no-dna-cm archive has unknown codec {ohist}"))
        run_valid("opt_out", opt_p)

    counts["crafted"] = 0
    counts["clean_fail"] = 0
    counts["accepted_valid"] = 0
    counts["cmd_ok"] = 0
    counts["cmd_clean_fail"] = 0
    blk_starts = []
    acc = 0
    for e in entries:
        blk_starts.append(acc)
        acc += e["raw_len"]

    def check(label, data, bi=0):
        counts["crafted"] += 1
        p = os.path.join(wd, f"mut_{label}.ontc")
        common.write_file(p, data)
        out_p = os.path.join(wd, "mut_range.bin")
        if os.path.exists(out_p):
            os.remove(out_p)
        if 0 <= bi < len(entries) and entries[bi]["raw_len"] > 0:
            rl = entries[bi]["raw_len"]
            delta = min(64, rl - 1)
            roff = blk_starts[bi] + delta
            rlen = min(2048, rl - delta)
        else:
            roff, rlen = 100000, 50000
        exp_rng = dna[roff:roff + rlen]
        statuses = {}
        rv = cli.run(["corpus", "verify", p, "--threads", "1"], timeout=60)
        re_ = cli.run(["corpus", "extract", p, raw_p, "-"], timeout=60)
        rr = cli.run(["corpus", "range", p, raw_p, str(roff), str(rlen), out_p], timeout=60)
        for cname, res, exp_stdout in (("verify", rv, None), ("extract", re_, dna), ("range", rr, None)):
            vv, dv = common.classify(res)
            if vv in ("trap", "crash", "timeout"):
                serious.append((f"mut:{label}:{cname}", vv, dv))
                statuses[cname] = "serious"
                continue
            if vv == "ok":
                if cname == "verify":
                    ok = b"verify: OK" in res["stdout"]
                elif cname == "extract":
                    ok = res["stdout"] == exp_stdout
                else:
                    ok = os.path.exists(out_p) and common.read_file(out_p) == exp_rng
                if ok:
                    statuses[cname] = "ok"
                    counts["cmd_ok"] += 1
                else:
                    statuses[cname] = "wrong"
                    counts["cmd_ok"] += 1
                    serious.append((f"mut:{label}:{cname}", "silent_corruption",
                                    "accepted mutated archive with wrong output"))
            else:
                statuses[cname] = "fail"
                counts["cmd_clean_fail"] += 1
        if any(s in ("serious", "wrong") for s in statuses.values()):
            return
        if statuses.get("verify") == "ok" and statuses.get("extract") != "ok":
            serious.append((f"mut:{label}", "unexpected_accept", "verify ok while extract failed"))
            return
        if statuses.get("extract") == "ok" and statuses.get("verify") != "ok":
            serious.append((f"mut:{label}", "unexpected_accept", "extract ok while verify failed"))
            return
        if all(s == "fail" for s in statuses.values()):
            counts["clean_fail"] += 1
        else:
            counts["accepted_valid"] += 1

    for bi in sorted(set(dna_blocks)):
        e = entries[bi]
        off, cl, rl = e["off"], e["comp_len"], e["raw_len"]
        for tag, rel in (("p0", 0), ("p8", 8), ("p12", 12), ("pmid", cl // 2), ("plast", cl - 1)):
            if 0 <= rel < cl:
                b = bytearray(arc)
                b[off + rel] ^= 0x01
                check(f"b{bi}_{tag}", bytes(b), bi)

        def payload_mut(label, fn):
            b = bytearray(arc)
            fn(b, off)
            check(f"b{bi}_{label}", bytes(b), bi)

        payload_mut("rawlen_plus1", lambda b, o: struct.pack_into("<Q", b, o, rl + 1))
        payload_mut("rawlen_zero", lambda b, o: struct.pack_into("<Q", b, o, 0))
        payload_mut("rawlen_huge", lambda b, o: struct.pack_into("<Q", b, o, 0xFFFFFFFFFFFFFFFF))

        def _run_count(v):
            def fn(b, o):
                struct.pack_into("<I", b, o + 8, v)
            return fn

        payload_mut("runcount_huge", _run_count(0xFFFFFFFF))
        payload_mut("runcount_big", _run_count(rl + 1))

        def _mask_zero(b, o):
            struct.pack_into("<I", b, o + 8, 1)
            b[o + 12:o + 16] = b"\x00\x01\x00\x00"
        payload_mut("mask_zero", _mask_zero)

        def _bad_varint(b, o):
            struct.pack_into("<I", b, o + 8, 1)
            b[o + 12:o + 18] = b"\xff\xff\xff\xff\xff\xff"
        payload_mut("bad_varint", _bad_varint)

        def _run_oob(b, o):
            struct.pack_into("<I", b, o + 8, 1)
            b[o + 12:o + 17] = b"\xc0\x84\x3d\x01\x41"
        payload_mut("run_oob", _run_oob)

    if meta is not None and layout is not None:
        mraw = meta["mraw"]

        def rebuild(new_mraw):
            return _ontc_rebuild(arc, meta, bytes(new_mraw))

        for bi in sorted(set(dna_blocks)):
            e = entries[bi]
            off, cl, rl, crc = e["off"], e["comp_len"], e["raw_len"], e["raw_crc"]
            for lbl, kw in (
                ("codec0", dict(codec=0)),
                ("codec1", dict(codec=1)),
                ("codec2", dict(codec=2)),
                ("codec4", dict(codec=4)),
                ("codec255", dict(codec=255)),
                ("rawlen0", dict(raw_len=0)),
                ("rawlen_p1", dict(raw_len=rl + 1)),
                ("rawlen_m1", dict(raw_len=rl - 1)),
                ("rawlen_huge", dict(raw_len=0xFFFFFFFF)),
                ("complen0", dict(comp_len=0)),
                ("complen_m1", dict(comp_len=cl - 1)),
                ("complen_p1", dict(comp_len=cl + 1)),
                ("complen_huge", dict(comp_len=0xFFFFFFFF)),
                ("off0", dict(off=0)),
                ("off_past", dict(off=len(arc) + 100)),
                ("off_shift", dict(off=off + 1)),
                ("rawcrc_flip", dict(raw_crc=crc ^ 1)),
            ):
                check(f"b{bi}_meta_{lbl}",
                      rebuild(_ontc_patch_block_entry(mraw, layout, bi, **kw)), bi)
        for lbl, off_, fmt, val in (
            ("hdr_version1", 4, "<B", 1),
            ("hdr_version3", 4, "<B", 3),
            ("hdr_meta_codec9", 6, "<B", 9),
            ("hdr_nb_huge", 32, "<I", 0xFFFFFFFF),
            ("hdr_meta_off_huge", 40, "<Q", 0xFFFFFFFFFFFFFFF0),
            ("hdr_meta_comp_huge", 48, "<Q", 0x7FFFFFFFFFFFFFFF),
            ("hdr_meta_raw_huge", 56, "<Q", 0x7FFFFFFFFFFFFFFF),
            ("hdr_data_off_huge", 64, "<Q", 0xFFFFFFFFFFFFFFF0),
        ):
            check(lbl, _ontc_bad_header(arc, off_, fmt, val), 0)
        b = bytearray(mraw)
        b[0] ^= 0x01
        check("meta_raw_flip", rebuild(b), 0)

    cuts = {0, 1, 16, 40, 80, 95, 96, 128, len(arc) // 2, len(arc) - 1}
    if entries:
        cuts.add(entries[0]["off"] + entries[0]["comp_len"] // 2)
        cuts.add(entries[-1]["off"] + entries[-1]["comp_len"] // 2)
        cuts.add(entries[-1]["off"] + entries[-1]["comp_len"])
    for cut in sorted(c for c in cuts if 0 <= c < len(arc)):
        check(f"trunc{cut}", arc[:cut], 0)
    for extra in (1, 64):
        check(f"append{extra}", arc + b"\x00" * extra, 0)
    flips = {0, 4, 6, 20, 28, 32, 40, 48, 56, 64, 80, 84, 88, 95, len(arc) - 1}
    if meta is not None:
        flips.add(meta["meta_off"])
        flips.add(meta["meta_off"] + meta["meta_comp_len"] // 2)
    for off_ in sorted(f for f in flips if 0 <= f < len(arc)):
        b = bytearray(arc)
        b[off_] ^= 0x01
        check(f"flip{off_}", bytes(b), 0)

    for step, verdict, detail in serious:
        sink.add("platform", name, step, verdict, detail)
    detail = (f"blocks={counts.get('blocks')} dna_cm={counts.get('dna_cm_blocks')} "
              f"hist={hist} opt_out_blocks={counts.get('opt_out_blocks')} "
              f"opt_out_dna_cm={counts.get('opt_out_dna_cm')} "
              f"dna_cm_bytes={counts.get('dna_cm_bytes')} opt_out_bytes={counts.get('opt_out_bytes')} "
              f"crafted={counts.get('crafted', 0)} clean_fail={counts.get('clean_fail', 0)} "
              f"accepted_valid={counts.get('accepted_valid', 0)}")
    sink.add("platform", name, "suite", "ok" if not serious else "wrong_roundtrip", detail)
    return dict(feature=name, status="pass" if not serious else "fail", counts=counts,
                detail=detail, serious=[dict(step=s, verdict=v, detail=d) for s, v, d in serious])


def _vcf4_parse(comp):
    """Parse a VCF4 block payload header/side table; returns dict or None."""
    import struct
    if len(comp) < 20 or comp[:4] != b"VCF4" or comp[4] != 1:
        return None
    flags = comp[5]
    global_ = bool(flags & 32)
    hdr_comp_len = struct.unpack_from("<I", comp, 16)[0]
    hdr_off = 20
    gside_len = 0
    gsides = []
    if global_:
        if len(comp) < 24:
            return None
        gside_len = struct.unpack_from("<I", comp, 20)[0]
        if gside_len < 4 or 24 + gside_len > len(comp):
            return None
        gend = 24 + gside_len
        p = 24
        if p + 4 > gend:
            return None
        n_entries = struct.unpack_from("<I", comp, p)[0]
        p += 4
        if n_entries > 1000000:
            return None
        for _ in range(n_entries):
            if p + 2 > gend:
                return None
            name_len_off = p
            nl = struct.unpack_from("<H", comp, p)[0]
            p += 2
            name = comp[p:p + nl]
            p += nl
            if p + 17 > gend:
                return None
            method_off = p
            method = comp[p]
            p += 1
            rawlen_off = p
            raw_len = struct.unpack_from("<Q", comp, p)[0]
            p += 8
            complen_off = p
            comp_len = struct.unpack_from("<Q", comp, p)[0]
            p += 8
            data_off = p
            if data_off + comp_len > gend:
                return None
            p += comp_len
            gsides.append(dict(name=name, name_len_off=name_len_off, method_off=method_off,
                               method=method, rawlen_off=rawlen_off, raw_len=raw_len,
                               complen_off=complen_off, comp_len=comp_len, data_off=data_off))
        if p != gend:
            return None
        hdr_off = 24 + gside_len
    if hdr_off + hdr_comp_len + 4 > len(comp):
        return None
    rc_len_off = hdr_off + hdr_comp_len
    rc_len = struct.unpack_from("<I", comp, rc_len_off)[0]
    rc_off = rc_len_off + 4
    if rc_off + rc_len + 4 > len(comp):
        return None
    side_off = rc_off + rc_len
    n_side = struct.unpack_from("<I", comp, side_off)[0]
    if n_side > 1000000:
        return None
    p = side_off + 4
    sides = []
    for _ in range(n_side):
        if p + 2 > len(comp):
            return None
        name_len_off = p
        nl = struct.unpack_from("<H", comp, p)[0]
        p += 2
        name = comp[p:p + nl]
        p += nl
        if p + 17 > len(comp):
            return None
        method_off = p
        method = comp[p]
        p += 1
        rawlen_off = p
        raw_len = struct.unpack_from("<Q", comp, p)[0]
        p += 8
        complen_off = p
        comp_len = struct.unpack_from("<Q", comp, p)[0]
        p += 8
        data_off = p
        if method != 4:
            if data_off + comp_len > len(comp):
                return None
            p += comp_len
        sides.append(dict(name=name, name_len_off=name_len_off, method_off=method_off,
                          method=method, rawlen_off=rawlen_off, raw_len=raw_len,
                          complen_off=complen_off, comp_len=comp_len, data_off=data_off))
    return dict(flags=flags, global_=global_, gside_len=gside_len, gsides=gsides,
                hdr_off=hdr_off, hdr_comp_len=hdr_comp_len, rc_len_off=rc_len_off,
                rc_len=rc_len, rc_off=rc_off, side_off=side_off, n_side=n_side,
                sides=sides, end=p)


def _ontz_rebuild_container(parsed, raw_blocks, new_comps):
    """Rebuild an ONTZ v1 container from parsed blocks, preserving per-block flags."""
    import struct
    out = bytearray(ref.file_header(codec=parsed["codec"], flags=parsed["flags"],
                                    block_size=parsed["block_size"], version=parsed["version"]))
    entries = []
    for seq, (raw, comp, b) in enumerate(zip(raw_blocks, new_comps, parsed["blocks"])):
        off = len(out)
        out += ref.make_block(raw, comp, codec=b["codec"], seq=seq, flags=b["flags"])
        entries.append(dict(offset=off, comp_len=len(comp), raw_len=len(raw),
                            raw_crc32c=ref.crc32c(raw), codec=b["codec"],
                            flags=b["flags"], reserved=0))
    if parsed["has_index"]:
        out += ref.make_index(entries, total_len=len(out) + 32 + ref.INDEX_ENTRY * len(entries))
    return bytes(out)


def probe_wave12_vcf4_sides(cli, tmpdir, sink):
    """Wave 12B VCF4 side-stream method 2 (LZMA1) and method 4 (FLAG_GLOBAL_SIDES) corruption/truncation."""
    import random
    import struct
    name = "vcf4_side_streams"
    serious = []
    counts = {}
    wd = os.path.join(tmpdir, "vcf4sides")
    os.makedirs(wd, exist_ok=True)

    def hdr():
        return (b"##fileformat=VCFv4.2\n"
                b"##contig=<ID=chr1,length=10000000>\n"
                b"##INFO=<ID=DP,Number=1,Type=Integer,Description=\"Depth\">\n"
                b"##FORMAT=<ID=GT,Number=1,Type=String,Description=\"Genotype\">\n"
                b"#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\tSAMPLE1\n")

    base_rng = random.Random(11)
    base = bytes(base_rng.choice(b"ACGT") for _ in range(64))

    def long_allele(n, seed):
        r = random.Random(seed)
        parts = []
        for _ in range(n // 64):
            if r.random() < 0.5:
                parts.append(base)
            else:
                b = bytearray(base)
                b[r.randrange(64)] = r.choice(b"ACGT")
                parts.append(bytes(b))
        return b"".join(parts)[:n]

    def make_vcf(n_records, rl, al, seed=0):
        out = bytearray(hdr())
        pos = 100
        for i in range(n_records):
            pos += 10
            out += b"chr1\t%d\t.\t%s\t%s\t50\tPASS\tDP=20\tGT\t0/1\n" % (
                pos, long_allele(rl, seed + i), long_allele(al, seed + i + 100))
        return bytes(out)

    per_vcf = make_vcf(4, 16000, 16000, seed=0)
    glob_vcf = make_vcf(200, 500, 500, seed=500)
    per_p = os.path.join(wd, "per.vcf")
    glob_p = os.path.join(wd, "glob.vcf")
    common.write_file(per_p, per_vcf)
    common.write_file(glob_p, glob_vcf)

    def enc_case(label, vcf_path, vcf, block_size):
        cont_p = os.path.join(wd, f"{label}.ontz")
        r = cli.run(["enc", "--codec", "vcf", "--block-size", block_size, "--threads", "1",
                     vcf_path, cont_p], timeout=180)
        v, d = common.classify(r)
        if v != "ok" or not os.path.exists(cont_p):
            serious.append((f"enc_{label}", "wrong_roundtrip", d))
            return None
        data = common.read_file(cont_p)
        try:
            parsed = ref.parse_container(data)
        except Exception as e:  # noqa: BLE001
            serious.append((f"parse_{label}", "wrong_roundtrip", str(e)))
            return None
        raw_blocks = []
        for bi in range(len(parsed["blocks"])):
            rb = cli.run(["get-block", cont_p, str(bi), "-", "--threads", "1"], timeout=120)
            vb, db = common.classify(rb)
            if vb != "ok":
                serious.append((f"get_block_{label}_{bi}", "wrong_roundtrip", db))
                return None
            raw_blocks.append(rb["stdout"])
        if b"".join(raw_blocks) != vcf:
            serious.append((f"blocks_{label}", "silent_corruption",
                            "get-block outputs do not concatenate to raw VCF"))
        rd = cli.run(["dec", "--threads", "1", cont_p, "-"], timeout=120)
        vd, dd = common.classify(rd)
        if vd != "ok" or rd["stdout"] != vcf:
            serious.append((f"dec_{label}", "silent_corruption", dd or "dec mismatch"))
        rv = cli.run(["verify", cont_p], timeout=120)
        vv, dv = common.classify(rv)
        if vv != "ok" or b"ok: true" not in rv["stdout"]:
            serious.append((f"verify_{label}", "wrong_roundtrip", dv or "verify failed"))
        rg = cli.run(["get-range", cont_p, "0", "256", "-"], timeout=120)
        vg, dg = common.classify(rg)
        if vg != "ok" or rg["stdout"] != vcf[:256]:
            serious.append((f"get_range_{label}", "silent_corruption", dg or "get-range mismatch"))
        lays = []
        for bi, b in enumerate(parsed["blocks"]):
            lay = _vcf4_parse(b["comp"])
            if lay is None:
                serious.append((f"layout_{label}_{bi}", "wrong_roundtrip",
                                "cannot parse VCF4 payload layout"))
            lays.append(lay)
        return dict(label=label, path=cont_p, data=data, parsed=parsed, raw_blocks=raw_blocks,
                    lays=lays, vcf=vcf)

    per = enc_case("per", per_p, per_vcf, "32M")
    glob = enc_case("glob", glob_p, glob_vcf, "65536")

    for case, want_global in ((per, False), (glob, True)):
        if case is None:
            continue
        lbl = case["label"]
        parsed = case["parsed"]
        lays = case["lays"]
        counts[f"{lbl}_blocks"] = len(parsed["blocks"])
        if not lays or any(x is None for x in lays):
            continue
        if want_global:
            g0 = lays[0]
            if not g0["global_"] or (g0["flags"] & 32) == 0:
                serious.append((f"{lbl}_global_flag", "spec_mismatch",
                                f"expected FLAG_GLOBAL_SIDES on block 0, flags={g0['flags']}"))
            gs_m2 = sum(1 for x in g0["gsides"] if x["method"] == 2)
            b_m4 = sum(1 for lay in lays for s in lay["sides"] if s["method"] == 4)
            counts["gside_method2"] = counts.get("gside_method2", 0) + gs_m2
            counts["side_method4"] = counts.get("side_method4", 0) + b_m4
            counts["global_blocks"] = counts.get("global_blocks", 0) + len(lays)
            if gs_m2 == 0:
                serious.append((f"{lbl}_gside_method2", "spec_mismatch",
                                f"no global LZMA side entry: {[x['method'] for x in g0['gsides']]}"))
            if b_m4 == 0:
                serious.append((f"{lbl}_side_method4", "spec_mismatch",
                                "no method 4 block side entry"))
        else:
            b_m2 = sum(1 for lay in lays for s in lay["sides"] if s["method"] == 2)
            counts["block_method2"] = counts.get("block_method2", 0) + b_m2
            if any(lay["global_"] for lay in lays):
                serious.append((f"{lbl}_unexpected_global", "spec_mismatch",
                                "single-block container unexpectedly has FLAG_GLOBAL_SIDES"))
            if b_m2 == 0:
                serious.append((f"{lbl}_side_method2", "spec_mismatch",
                                "no per-block LZMA side entry"))

        counts["crafted"] = counts.get("crafted", 0)
        counts["clean_fail"] = counts.get("clean_fail", 0)
        counts["accepted_valid"] = counts.get("accepted_valid", 0)
        counts["cmd_ok"] = counts.get("cmd_ok", 0)
        counts["cmd_clean_fail"] = counts.get("cmd_clean_fail", 0)
        vcf = case["vcf"]

        def check(clabel, data, bi):
            counts["crafted"] += 1
            p = os.path.join(wd, f"mut_{lbl}_{clabel}.ontz")
            common.write_file(p, data)
            rdec = cli.run(["dec", "--threads", "1", p, "-"], timeout=120)
            rver = cli.run(["verify", p], timeout=120)
            rgb = cli.run(["get-block", p, str(bi), "-", "--threads", "1"], timeout=120)
            rgr = cli.run(["get-range", p, "0", "256", "-"], timeout=120)
            statuses = {}
            for cname, res in (("dec", rdec), ("verify", rver), ("get-block", rgb), ("get-range", rgr)):
                vv, dv = common.classify(res)
                if vv in ("trap", "crash", "timeout"):
                    serious.append((f"mut:{lbl}:{clabel}:{cname}", vv, dv))
                    statuses[cname] = "serious"
                    continue
                if vv == "ok":
                    if cname == "dec":
                        ok = res["stdout"] == vcf
                    elif cname == "verify":
                        ok = b"ok: true" in res["stdout"]
                    elif cname == "get-block":
                        ok = res["stdout"] == case["raw_blocks"][bi]
                    else:
                        ok = res["stdout"] == vcf[:256]
                    if ok:
                        statuses[cname] = "ok"
                        counts["cmd_ok"] += 1
                    else:
                        statuses[cname] = "wrong"
                        counts["cmd_ok"] += 1
                        serious.append((f"mut:{lbl}:{clabel}:{cname}", "silent_corruption",
                                        "accepted mutated VCF4 container with wrong output"))
                else:
                    statuses[cname] = "fail"
                    counts["cmd_clean_fail"] += 1
            if any(s in ("serious", "wrong") for s in statuses.values()):
                return
            if statuses.get("verify") == "ok" and statuses.get("dec") != "ok":
                serious.append((f"mut:{lbl}:{clabel}", "unexpected_accept",
                                "verify ok while dec failed"))
                return
            if statuses.get("dec") == "ok" and statuses.get("verify") != "ok":
                serious.append((f"mut:{lbl}:{clabel}", "unexpected_accept",
                                "dec ok while verify failed"))
                return
            if all(s == "fail" for s in statuses.values()):
                counts["clean_fail"] += 1
            else:
                counts["accepted_valid"] += 1

        def rebuild_comp(bi, new_comp):
            comps = [b["comp"] for b in parsed["blocks"]]
            comps[bi] = new_comp
            return _ontz_rebuild_container(parsed, case["raw_blocks"], comps)

        def patch_comp(bi, pos, fmt, val):
            comp = bytearray(parsed["blocks"][bi]["comp"])
            struct.pack_into(fmt, comp, pos, val)
            return rebuild_comp(bi, bytes(comp))

        def flip_comp(bi, pos):
            comp = bytearray(parsed["blocks"][bi]["comp"])
            comp[pos] ^= 0x01
            return rebuild_comp(bi, bytes(comp))

        # container-level flips/truncations/appends
        data = case["data"]
        cuts = sorted(set([0, 1, 16, 40, 64, len(data) // 2, len(data) - 1]))
        for cut in cuts:
            if 0 <= cut < len(data):
                check(f"trunc{cut}", data[:cut], 0)
        for extra in (1, 64):
            check(f"append{extra}", data + b"\x00" * extra, 0)
        for off_ in sorted(set([0, 4, 8, 12, 16, 24, 32, 40, 48, 56, len(data) - 1])):
            if 0 <= off_ < len(data):
                b = bytearray(data)
                b[off_] ^= 0x01
                check(f"flip{off_}", bytes(b), 0)

        if not want_global:
            bi = 0
            lay = lays[0]
            comp = parsed["blocks"][0]["comp"]
            s2 = next((s for s in lay["sides"] if s["method"] == 2), None)
            if s2 is not None:
                counts["per_method2_raw"] = s2["raw_len"]
                counts["per_method2_comp"] = s2["comp_len"]
                for lbl_m, val in (("m2_to_0", 0), ("m2_to_1", 1), ("m2_to_3", 3),
                                   ("m2_to_4", 4), ("m2_to_9", 9), ("m2_to_255", 255)):
                    check(lbl_m, patch_comp(bi, s2["method_off"], "<B", val), bi)
                for lbl_v, val in (("rawlen0", 0), ("rawlen_p1", s2["raw_len"] + 1),
                                   ("rawlen_m1", s2["raw_len"] - 1),
                                   ("rawlen_huge", 1 << 40)):
                    check(f"m2_{lbl_v}", patch_comp(bi, s2["rawlen_off"], "<Q", val), bi)
                for lbl_v, val in (("complen0", 0), ("complen1", 1),
                                   ("complen_p1", s2["comp_len"] + 1),
                                   ("complen_m1", s2["comp_len"] - 1),
                                   ("complen_huge", 1 << 32)):
                    check(f"m2_{lbl_v}", patch_comp(bi, s2["complen_off"], "<Q", val), bi)
                for rel in sorted(set([0, 1, 8, 12, s2["comp_len"] // 2, s2["comp_len"] - 1])):
                    if 0 <= rel < s2["comp_len"]:
                        check(f"m2_data{rel}", flip_comp(bi, s2["data_off"] + rel), bi)
            for lbl_f, val in (("ver2", 2), ("flags_set32", lay["flags"] | 32),
                               ("flags_255", 255),
                               ("flags_clear_hdr", lay["flags"] & ~1),
                               ("flags_clear_hdrz", lay["flags"] & ~2),
                               ("flags_clear_nl", lay["flags"] & ~4),
                               ("flags_clear_sparse", lay["flags"] & ~16)):
                pos = 4 if lbl_f == "ver2" else 5
                check(lbl_f, patch_comp(bi, pos, "<B", val), bi)
            for lbl_v, pos, fmt, val in (
                ("ncols0", 6, "<H", 0), ("ncols_huge", 6, "<H", 0xFFFF),
                ("nrec0", 8, "<I", 0), ("nrec_huge", 8, "<I", 0xFFFFFFFF),
                ("hdrlen_huge", 16, "<I", 0xFFFFFFFF),
                ("rclen_huge", lay["rc_len_off"], "<I", 0xFFFFFFFF),
                ("nside0", lay["side_off"], "<I", 0),
                ("nside_huge", lay["side_off"], "<I", 0xFFFFFFFF),
            ):
                if 0 <= pos + 4 <= len(comp) or fmt == "<H":
                    try:
                        check(lbl_v, patch_comp(bi, pos, fmt, val), bi)
                    except Exception:  # noqa: BLE001
                        pass
            for rel in sorted(set([0, 1, 2, 4, lay["hdr_off"], lay["rc_off"],
                                   lay["rc_off"] + lay["rc_len"] // 2, lay["side_off"],
                                   len(comp) - 1, len(comp) - 8])):
                if 0 <= rel < len(comp):
                    check(f"flip{rel}", flip_comp(bi, rel), bi)
            for cut in sorted(set([1, 4, 8, 19, 20, 24, lay["hdr_off"], lay["rc_len_off"],
                                   lay["rc_off"], lay["side_off"], len(comp) - 1,
                                   len(comp) - 8])):
                if 0 < cut < len(comp):
                    check(f"trunc{cut}", rebuild_comp(bi, comp[:cut]), bi)
            for cut in sorted(set([1, 8, 20, len(comp) // 2])):
                if 0 < cut < len(comp):
                    c = bytearray(comp[:cut])
                    check(f"cut_zero{cut}", rebuild_comp(bi, bytes(c)), bi)
        else:
            g0 = lays[0]
            gs2 = next((g for g in g0["gsides"] if g["method"] == 2), None)
            comp0 = parsed["blocks"][0]["comp"]
            if gs2 is not None:
                counts["gside_method2_raw"] = gs2["raw_len"]
                counts["gside_method2_comp"] = gs2["comp_len"]
                for lbl_m, val in (("gm2_to_0", 0), ("gm2_to_1", 1), ("gm2_to_3", 3),
                                   ("gm2_to_4", 4), ("gm2_to_9", 9), ("gm2_to_255", 255)):
                    check(lbl_m, patch_comp(0, gs2["method_off"], "<B", val), 0)
                for lbl_v, val in (("grawlen0", 0), ("grawlen_p1", gs2["raw_len"] + 1),
                                   ("grawlen_m1", gs2["raw_len"] - 1),
                                   ("grawlen_huge", 1 << 40)):
                    check(f"gm2_{lbl_v}", patch_comp(0, gs2["rawlen_off"], "<Q", val), 0)
                for lbl_v, val in (("gcomplen0", 0), ("gcomplen_p1", gs2["comp_len"] + 1),
                                   ("gcomplen_m1", gs2["comp_len"] - 1),
                                   ("gcomplen_huge", 1 << 32)):
                    check(f"gm2_{lbl_v}", patch_comp(0, gs2["complen_off"], "<Q", val), 0)
                for rel in sorted(set([0, 1, 8, 12, gs2["comp_len"] // 2, gs2["comp_len"] - 1])):
                    if 0 <= rel < gs2["comp_len"]:
                        check(f"gm2_data{rel}", flip_comp(0, gs2["data_off"] + rel), 0)
            for lbl_v, pos, fmt, val in (
                ("flags_clear_global", 5, "<B", g0["flags"] & ~32),
                ("flags_clear_hdr", 5, "<B", g0["flags"] & ~1),
                ("flags_clear_hdrz", 5, "<B", g0["flags"] & ~2),
                ("flags_clear_nl", 5, "<B", g0["flags"] & ~4),
                ("flags_255", 5, "<B", 255),
                ("gside_len0", 20, "<I", 0),
                ("gside_len_p1", 20, "<I", g0["gside_len"] + 1),
                ("gside_len_m1", 20, "<I", g0["gside_len"] - 1),
                ("gside_len_huge", 20, "<I", 0xFFFFFFFF),
                ("gside_n0", 24, "<I", 0),
                ("gside_n_huge", 24, "<I", 0xFFFFFFFF),
                ("gside_n_p1", 24, "<I", len(g0["gsides"]) + 1),
            ):
                check(lbl_v, patch_comp(0, pos, fmt, val), 0)
            for gi, g in enumerate(g0["gsides"]):
                check(f"g{gi}_namelen0", patch_comp(0, g["name_len_off"], "<H", 0), 0)
                check(f"g{gi}_namelen_huge", patch_comp(0, g["name_len_off"], "<H", 0xFFFF), 0)
            for bi in range(len(lays)):
                lay = lays[bi]
                for si, s in enumerate(lay["sides"]):
                    if s["method"] == 4:
                        for lbl_m, val in (("m4_to_0", 0), ("m4_to_1", 1), ("m4_to_2", 2),
                                           ("m4_to_3", 3), ("m4_to_9", 9)):
                            check(f"b{bi}s{si}_{lbl_m}",
                                  patch_comp(bi, s["method_off"], "<B", val), bi)
                        for lbl_v, val in (("rawlen0", 0), ("rawlen_p1", s["raw_len"] + 1),
                                           ("rawlen_huge", 1 << 40)):
                            check(f"b{bi}s{si}_{lbl_v}",
                                  patch_comp(bi, s["rawlen_off"], "<Q", val), bi)
                        for lbl_v, val in (("off_huge", 1 << 40),
                                           ("off_plus1", s["comp_len"] + 1)):
                            check(f"b{bi}s{si}_{lbl_v}",
                                  patch_comp(bi, s["complen_off"], "<Q", val), bi)
                for rel in sorted(set([0, 1, 2, 4, lay["hdr_off"], lay["rc_off"],
                                       lay["rc_off"] + lay["rc_len"] // 2, lay["side_off"],
                                       len(parsed["blocks"][bi]["comp"]) - 1])):
                    if 0 <= rel < len(parsed["blocks"][bi]["comp"]):
                        check(f"b{bi}_flip{rel}", flip_comp(bi, rel), bi)
                cbi = parsed["blocks"][bi]["comp"]
                for cut in sorted(set([1, 8, 20, lay["hdr_off"], lay["rc_off"],
                                       lay["side_off"], len(cbi) - 1, len(cbi) - 8])):
                    if 0 < cut < len(cbi):
                        check(f"b{bi}_trunc{cut}", rebuild_comp(bi, cbi[:cut]), bi)
                if bi > 0:
                    check(f"b{bi}_flags_set_global", patch_comp(bi, 5, "<B",
                          lays[bi]["flags"] | 32), bi)

    for step, verdict, detail in serious:
        sink.add("platform", name, step, verdict, detail)
    detail = (f"per_blocks={counts.get('per_blocks', 0)} glob_blocks={counts.get('glob_blocks', 0)} "
              f"block_method2={counts.get('block_method2', 0)} "
              f"gside_method2={counts.get('gside_method2', 0)} "
              f"side_method4={counts.get('side_method4', 0)} "
              f"crafted={counts.get('crafted', 0)} clean_fail={counts.get('clean_fail', 0)} "
              f"accepted_valid={counts.get('accepted_valid', 0)}")
    sink.add("platform", name, "suite", "ok" if not serious else "wrong_roundtrip", detail)
    return dict(feature=name, status="pass" if not serious else "fail", counts=counts,
                detail=detail, serious=[dict(step=s, verdict=v, detail=d) for s, v, d in serious])


def probe_wave11_bam_range(cli, tmpdir, sink):
    """Wave 11B ONTC range on BAM/BAM2 ONTZ+BGZF members: byte-exact slices + bad inputs/corrupted archives."""
    import struct
    name = "ontc_bam_range"
    serious = []
    counts = {}
    wd = os.path.join(tmpdir, "bamrange")
    os.makedirs(wd, exist_ok=True)
    ref_p = os.path.join(common.ROOT, "tests", "fixtures", "cram", "ref.fa")
    bam_p = os.path.join(common.ROOT, "tests", "fixtures", "cram", "sample.bam")
    bam = common.read_file(bam_p)
    blen = len(bam)
    valid_ranges = [(0, 1), (0, 100), (100, 600), (blen // 2, blen // 2 + 1),
                    (blen // 2, blen // 2), (600, 664), (blen - 10, blen),
                    (blen - 10, blen + 100), (0, blen), (blen, blen)]
    counts["crafted"] = 0
    counts["clean_fail"] = 0
    counts["accepted_valid"] = 0
    counts["bad_requests"] = 0
    counts["bad_clean_fail"] = 0

    def classify_cmd(label, res, out_p, exp):
        vv, dv = common.classify(res)
        if vv in ("trap", "crash", "timeout"):
            serious.append((label, vv, dv))
            return "serious"
        if vv == "ok":
            if out_p is not None:
                ok = os.path.exists(out_p) and common.read_file(out_p) == exp
            else:
                ok = res["stdout"] == exp
            if not ok:
                serious.append((label, "silent_corruption", "accepted with wrong bytes"))
                return "wrong"
            return "ok"
        return "fail"

    archives = {}
    for codec in ("bam2", "bam"):
        spec = os.path.join(wd, f"spec_{codec}.tsv")
        common.write_file(spec, (f"{ref_p}\tref\tref.fa\t\t-\n"
                                 f"{bam_p}\tontz+recipe\tref.fa\t{codec}\t-\n").encode())
        arc_p = os.path.join(wd, f"bam_{codec}.ontc")
        r = cli.run(["corpus", "create", spec, arc_p, "--block-size", "16384",
                     "--min-chunk", "512", "--max-chunk", "4096", "--codec-block-size", "1024",
                     "--threads", "1"], timeout=120)
        v, d = common.classify(r)
        if v != "ok" or not os.path.exists(arc_p):
            serious.append((f"create_{codec}", "wrong_roundtrip", d))
            continue
        arc = common.read_file(arc_p)
        ri = cli.run(["corpus", "info", arc_p], timeout=30)
        info = ri["stdout"].decode("utf-8", "replace")
        if (ri["rc"] != 0 or f"codec={codec}" not in info or "recipe=2" not in info):
            serious.append((f"info_{codec}", "spec_mismatch", info[:200]))
        rv = cli.run(["corpus", "verify", arc_p, "--threads", "1"], timeout=120)
        vv, dv = common.classify(rv)
        if vv != "ok" or b"verify: OK (2 members)" not in rv["stdout"]:
            serious.append((f"verify_{codec}", "wrong_roundtrip", dv or "verify failed"))
        re_ = cli.run(["corpus", "extract", arc_p, bam_p, "-"], timeout=120)
        ve, de = common.classify(re_)
        if ve != "ok" or re_["stdout"] != bam:
            serious.append((f"extract_{codec}", "silent_corruption", de or "extract mismatch"))
        for k, (off, ln) in enumerate(valid_ranges):
            out_p = os.path.join(wd, f"r_{codec}_{k}.bin")
            if os.path.exists(out_p):
                os.remove(out_p)
            rr = cli.run(["corpus", "range", arc_p, bam_p, str(off), str(ln), out_p], timeout=120)
            exp = bam[off:min(off + ln, blen)]
            st = classify_cmd(f"range_{codec}_{off}+{ln}", rr, out_p, exp)
            if st == "ok":
                counts["accepted_valid"] += 1
        # bad offset/length requests on the valid archive
        bad_args = [
            ("size_plus1_0", str(blen + 1), "0"),
            ("size_plus10_5", str(blen + 10), "5"),
            ("neg_off", "-1", "10"),
            ("neg_len", "10", "-1"),
            ("nonnum_off", "abc", "10"),
            ("nonnum_len", "10", "abc"),
            ("off_2p63", str(1 << 63), "10"),
            ("off_max_0", str((1 << 64) - 1), "0"),
        ]
        for lbl_b, so, sl in bad_args:
            counts["bad_requests"] += 1
            out_p = os.path.join(wd, "bad_out.bin")
            if os.path.exists(out_p):
                os.remove(out_p)
            rr = cli.run(["corpus", "range", arc_p, bam_p, so, sl, out_p], timeout=30)
            vv, dv = common.classify(rr)
            if vv in ("trap", "crash", "timeout"):
                serious.append((f"badreq_{codec}_{lbl_b}", vv, dv))
            elif vv == "ok":
                exp = bam
                if out_p is not None and os.path.exists(out_p) and common.read_file(out_p) == exp:
                    counts["bad_clean_fail"] += 1
                else:
                    serious.append((f"badreq_{codec}_{lbl_b}", "unexpected_accept",
                                    "bad request accepted with wrong output"))
            else:
                counts["bad_clean_fail"] += 1
        # missing member
        counts["bad_requests"] += 1
        rr = cli.run(["corpus", "range", arc_p, os.path.join(wd, "nope.bam"), "0", "10",
                      os.path.join(wd, "bad_out.bin")], timeout=30)
        vv, dv = common.classify(rr)
        if vv == "ok":
            serious.append((f"badreq_{codec}_missing_member", "unexpected_accept",
                            "missing member accepted"))
        elif vv in ("trap", "crash", "timeout"):
            serious.append((f"badreq_{codec}_missing_member", vv, dv))
        else:
            counts["bad_clean_fail"] += 1
        archives[codec] = dict(path=arc_p, data=arc, info=info)

    # Wave 13A: BAM header subset (chr2 only) against the two-contig ref: full extract and
    # range must materialize all ref contigs in ref order (BAM2 ref_hash binds the full ref).
    sub_bam_p = os.path.join(common.ROOT, "tests", "fixtures", "cram", "sample_chr2.bam")
    sub_bam = common.read_file(sub_bam_p)
    sblen = len(sub_bam)
    spec_sub = os.path.join(wd, "spec_subset.tsv")
    common.write_file(spec_sub, (f"{ref_p}\tref\tref.fa\t\t-\n"
                                 f"{sub_bam_p}\tontz+recipe\tref.fa\tbam2\t-\n").encode())
    arc_sub = os.path.join(wd, "bam_subset.ontc")
    rs = cli.run(["corpus", "create", spec_sub, arc_sub, "--block-size", "16384",
                  "--min-chunk", "512", "--max-chunk", "4096", "--codec-block-size", "1024",
                  "--threads", "1"], timeout=120)
    vs, ds = common.classify(rs)
    if vs != "ok" or not os.path.exists(arc_sub):
        serious.append(("subset_create", "wrong_roundtrip", ds))
    else:
        re_ = cli.run(["corpus", "extract", arc_sub, sub_bam_p, "-"], timeout=120)
        ve, de = common.classify(re_)
        if ve != "ok" or re_["stdout"] != sub_bam:
            serious.append(("subset_extract", "silent_corruption", de or "extract mismatch"))
        sub_ranges = [(0, 100), (100, 300), (sblen // 2, sblen // 2),
                      (sblen - 10, sblen), (sblen - 10, sblen + 100), (sblen, sblen)]
        for th in ("1", "2", "4"):
            for k, (off, ln) in enumerate(sub_ranges):
                out_p = os.path.join(wd, f"r_subset_{th}_{k}.bin")
                if os.path.exists(out_p):
                    os.remove(out_p)
                rr = cli.run(["corpus", "range", arc_sub, sub_bam_p, str(off), str(ln),
                              out_p, "--threads", th], timeout=120)
                exp = sub_bam[off:min(off + ln, sblen)]
                st = classify_cmd(f"range_subset_t{th}_{off}+{ln}", rr, out_p, exp)
                if st == "ok":
                    counts["accepted_valid"] += 1
        counts["bad_requests"] += 1
        rr = cli.run(["corpus", "range", arc_sub, sub_bam_p, "0", "10",
                      os.path.join(wd, "sub_badopt.bin"), "--bogus"], timeout=30)
        vv, dv = common.classify(rr)
        if vv == "ok":
            serious.append(("range_unknown_option", "unexpected_accept", "unknown option accepted"))
        elif vv in ("trap", "crash", "timeout"):
            serious.append(("range_unknown_option", vv, dv))
        else:
            counts["bad_clean_fail"] += 1

    # ONTZ BAM2 member without BGZF recipe must reject range cleanly
    spec_nr = os.path.join(wd, "spec_nr.tsv")
    common.write_file(spec_nr, f"{bam_p}\tontz\t-\tbam2\t-\n".encode())
    arc_nr = os.path.join(wd, "bam_nr.ontc")
    rn = cli.run(["corpus", "create", spec_nr, arc_nr, "--block-size", "16384",
                  "--codec-block-size", "1024", "--threads", "1"], timeout=120)
    vn, dn = common.classify(rn)
    counts["bad_requests"] += 1
    if vn != "ok" or not os.path.exists(arc_nr):
        serious.append(("create_norecipe", "wrong_roundtrip", dn))
    else:
        rr = cli.run(["corpus", "range", arc_nr, bam_p, "0", "10",
                      os.path.join(wd, "nr_out.bin")], timeout=30)
        vv, dv = common.classify(rr)
        if vv in ("trap", "crash", "timeout"):
            serious.append(("badreq_norecipe", vv, dv))
        elif vv == "ok":
            serious.append(("badreq_norecipe", "unexpected_accept",
                            "range on ONTZ member without BGZF recipe accepted"))
        else:
            counts["bad_clean_fail"] += 1

    # corrupted archives (BAM2 member): metadata/recipe/payload/truncation/flips
    if "bam2" in archives:
        arc = archives["bam2"]["data"]
        meta = _ontc_header_meta(arc)
        layout = None
        if meta is not None:
            try:
                layout = _ontc_layout(meta["mraw"], meta["version"])
            except Exception as e:  # noqa: BLE001
                serious.append(("layout_bam2", "wrong_roundtrip", str(e)))
        bam_m = None
        ref_m = None
        if layout is not None:
            for mm in layout["members"]:
                if mm["path"] == bam_p.encode():
                    bam_m = mm
                elif mm["path"] == ref_p.encode():
                    ref_m = mm
            if bam_m is None:
                serious.append(("member_bam2", "spec_mismatch", "BAM member missing"))

        def check(label, data, off=100, ln=600, bi_member="bam2"):
            counts["crafted"] += 1
            p = os.path.join(wd, f"mut_{label}.ontc")
            common.write_file(p, data)
            out_p = os.path.join(wd, "mut_range.bin")
            if os.path.exists(out_p):
                os.remove(out_p)
            exp = bam[off:min(off + ln, blen)]
            rr = cli.run(["corpus", "range", p, bam_p, str(off), str(ln), out_p], timeout=60)
            st_r = classify_cmd(f"mut:{label}:range", rr, out_p, exp)
            rv = cli.run(["corpus", "verify", p, "--threads", "1"], timeout=60)
            vv, dv = common.classify(rv)
            st_v = "serious" if vv in ("trap", "crash", "timeout") else ("ok" if vv == "ok" else "fail")
            if vv in ("trap", "crash", "timeout"):
                serious.append((f"mut:{label}:verify", vv, dv))
            elif vv == "ok":
                re_ = cli.run(["corpus", "extract", p, bam_p, "-"], timeout=60)
                ve, de = common.classify(re_)
                if ve == "ok" and re_["stdout"] != bam:
                    serious.append((f"mut:{label}:extract", "silent_corruption",
                                    "extract accepted with wrong bytes"))
                    st_v = "wrong"
                elif ve in ("trap", "crash", "timeout"):
                    serious.append((f"mut:{label}:extract", ve, de))
                    st_v = "serious"
                elif ve != "ok":
                    serious.append((f"mut:{label}:verify", "unexpected_accept",
                                    "verify ok while extract failed"))
                    st_v = "wrong"
            if "serious" in (st_r, st_v) or "wrong" in (st_r, st_v):
                return
            if st_r == "ok" or st_v == "ok":
                counts["accepted_valid"] += 1
            else:
                counts["clean_fail"] += 1

        if meta is not None and layout is not None and bam_m is not None:
            mraw = meta["mraw"]

            def rebuild(new_mraw):
                return _ontc_rebuild(arc, meta, bytes(new_mraw))

            p0 = bam_m["path_len_pos"]
            slen = struct.unpack_from("<H", mraw, p0)[0]
            fbase = p0 + 2 + slen
            for lbl, rel in (("sha_flip", 28), ("chunk_sha_flip", 60),
                             ("logical_sha_flip", 92)):
                m = bytearray(mraw)
                m[fbase + rel] ^= 0x01
                check(f"bam_{lbl}", rebuild(m))
            for lbl, rel, fmt, val in (
                ("rawsize0", 4, "<Q", 0), ("rawsize_p1", 4, "<Q", blen + 1),
                ("rawsize_huge", 4, "<Q", 1 << 60),
                ("contentsize0", 12, "<Q", 0), ("contentsize_huge", 12, "<Q", 1 << 60),
                ("logical0", 20, "<Q", 0), ("logical_huge", 20, "<Q", 1 << 60),
                ("kind0", 0, "<B", 0), ("kind255", 0, "<B", 255),
                ("recipe0", 2, "<B", 0), ("recipe255", 2, "<B", 255),
            ):
                m = bytearray(mraw)
                struct.pack_into(fmt, m, fbase + rel, val)
                check(f"bam_{lbl}", rebuild(m))
            for lbl, pos, fmt, val in (
                ("nch0", bam_m["nch_pos"], "<I", 0),
                ("nch_huge", bam_m["nch_pos"], "<I", 0xFFFFFFFF),
                ("rlen0", bam_m["rlen_pos"], "<I", 0),
                ("rlen_huge", bam_m["rlen_pos"], "<I", 100000),
            ):
                m = bytearray(mraw)
                struct.pack_into(fmt, m, pos, val)
                check(f"bam_{lbl}", rebuild(m))
            rs = bam_m["rstart"]
            for lbl, pos, fmt, val in (
                ("recipe_tlen0", rs, "<H", 0),
                ("recipe_tlen_big", rs, "<H", 0xFFFF),
                ("recipe_nblocks_huge", rs + 2 + 16, "<I", 0xFFFFFFFF),
                ("recipe_nblocks0", rs + 2 + 16, "<I", 0),
                ("recipe_nblocks_m1", rs + 2 + 16, "<I", 0),
            ):
                m = bytearray(mraw)
                struct.pack_into(fmt, m, pos, val)
                check(f"bam_{lbl}", rebuild(m))
            b0 = rs + 2 + 16 + 4
            for lbl, pos, fmt, val in (
                ("recipe_b0_rawlen_huge", b0, "<I", 0xFFFFFFFF),
                ("recipe_b0_complen_huge", b0 + 4, "<I", 0xFFFFFFFF),
            ):
                m = bytearray(mraw)
                struct.pack_into(fmt, m, pos, val)
                check(f"bam_{lbl}", rebuild(m))
            if len(mraw) >= b0 + 12:
                c0 = struct.unpack_from("<I", mraw, b0 + 4)[0]
                if c0 > 8:
                    m = bytearray(mraw)
                    struct.pack_into("<I", m, b0 + 4, c0 - 8)
                    check("bam_recipe_b0_complen_minus8", rebuild(m))
                m = bytearray(mraw)
                m[b0 + 8] = 99
                check("bam_recipe_b0_compid_99", rebuild(m))
            if ref_m is not None:
                m = bytearray(mraw)
                m[ref_m["rstart"]] ^= 0x01
                check("ref_recipe_flip", rebuild(m))
                m = bytearray(mraw)
                m[ref_m["path_len_pos"] + 2] ^= 0x01
                check("ref_path_flip", rebuild(m))
            m = bytearray(mraw)
            m[0] ^= 0x01
            check("meta_raw_flip", rebuild(m))
        if meta is not None:
            for lbl, off_, fmt, val in (
                ("hdr_version3", 4, "<B", 3),
                ("hdr_meta_codec9", 6, "<B", 9),
                ("hdr_nb_huge", 32, "<I", 0xFFFFFFFF),
                ("hdr_meta_off_huge", 40, "<Q", 0xFFFFFFFFFFFFFFF0),
                ("hdr_meta_comp_huge", 48, "<Q", 0x7FFFFFFFFFFFFFFF),
                ("hdr_meta_raw_huge", 56, "<Q", 0x7FFFFFFFFFFFFFFF),
                ("hdr_data_off_huge", 64, "<Q", 0xFFFFFFFFFFFFFFF0),
            ):
                check(lbl, _ontc_bad_header(arc, off_, fmt, val))
            offs = {0, 4, 6, 20, 40, 48, 56, 64, 80, 84, 88, 95, len(arc) // 2, len(arc) - 1,
                    meta["meta_off"], meta["meta_off"] + meta["meta_comp_len"] // 2}
            for off_ in sorted(o for o in offs if 0 <= o < len(arc)):
                b = bytearray(arc)
                b[off_] ^= 0x01
                check(f"flip{off_}", bytes(b))
            cuts = {0, 1, 16, 40, 64, 95, 96, meta["meta_off"],
                    meta["meta_off"] + meta["meta_comp_len"] // 2,
                    meta["meta_off"] + meta["meta_comp_len"] - 1, len(arc) // 2, len(arc) - 1}
            for cut in sorted(c for c in cuts if 0 <= c < len(arc)):
                check(f"trunc{cut}", arc[:cut])
            for extra in (1, 64):
                check(f"append{extra}", arc + b"\x00" * extra)

    for step, verdict, detail in serious:
        sink.add("platform", name, step, verdict, detail)
    detail = (f"archives={len(archives)} crafted={counts.get('crafted', 0)} "
              f"clean_fail={counts.get('clean_fail', 0)} "
              f"accepted_valid={counts.get('accepted_valid', 0)} "
              f"bad_requests={counts.get('bad_requests', 0)} "
              f"bad_clean_fail={counts.get('bad_clean_fail', 0)}")
    sink.add("platform", name, "suite", "ok" if not serious else "wrong_roundtrip", detail)
    return dict(feature=name, status="pass" if not serious else "fail", counts=counts,
                detail=detail, serious=[dict(step=s, verdict=v, detail=d) for s, v, d in serious])


def _fqz9_qual_info(comp):
    """Return (T, T_offset, K) for an FQZ9/FQZ10 v1 payload, or None."""
    if len(comp) < 8 or comp[:4] != b"FQZ9" or comp[4] != 1:
        return None
    pos = 5

    def rv():
        nonlocal pos
        x = 0
        shift = 0
        while True:
            if pos >= len(comp):
                raise ValueError("truncated varint")
            b = comp[pos]
            pos += 1
            x |= (b & 127) << shift
            if not (b & 128):
                return x
            shift += 7
            if shift >= 64:
                raise ValueError("bad varint")

    try:
        rv()
        rv()
        rv()
        hdr_len = rv()
        seq_len = rv()
        qual_len = rv()
        rv()
    except ValueError:
        return None
    qoff = pos + hdr_len + seq_len
    if qual_len < 2 or qoff + qual_len > len(comp):
        return None
    K = comp[qoff]
    t_off = qoff + 1 + K
    if t_off >= len(comp):
        return None
    return comp[t_off], t_off, K


def _patch_block_comp(cont, blk, new_comp):
    """Replace a block's compressed payload and refresh block CRC32C fields."""
    import struct
    b = bytearray(cont)
    start = blk["offset"]
    cstart = start + 40
    if len(new_comp) != blk["comp_len"]:
        raise ValueError("comp length changed")
    b[cstart:cstart + len(new_comp)] = new_comp
    struct.pack_into("<I", b, start + 24, ref.crc32c(new_comp))
    struct.pack_into("<I", b, start + 36, ref.crc32c(bytes(b[start:start + 36])))
    return bytes(b)


def probe_wave14_fqz10_sme(cli, tmpdir, sink):
    """Wave 14A FQZ10 SME batch-16 quality path: T counts, fallbacks, crafted mutations."""
    name = "fqz10_sme_batch"
    serious = []
    counts = {}
    wd = os.path.join(tmpdir, "fqz10sme")
    os.makedirs(wd, exist_ok=True)
    raw = formats.fastq_nn_bytes(192, 2048, seed=7)
    raw_p = os.path.join(wd, "in.fastq")
    common.write_file(raw_p, raw)

    def enc(label, threads=4, env=None):
        out_p = os.path.join(wd, label + ".ontz")
        r = cli.run(["enc", "--codec", "fastq-nn", "--threads", str(threads), raw_p, out_p],
                    timeout=300, env=env)
        v, d = common.classify(r)
        if v != "ok" or not os.path.exists(out_p):
            return None, None, f"{v}: {d}"
        cont = common.read_file(out_p)
        try:
            pc = ref.parse_container(cont)
        except Exception as e:  # noqa: BLE001
            return cont, None, f"parse: {e}"
        ts = []
        for b in pc["blocks"]:
            qi = _fqz9_qual_info(b["comp"])
            if qi is None:
                return cont, None, "payload not FQZ9/FQZ10 v1"
            ts.append(qi[0])
        return cont, ts, None

    def rt(label, cont):
        rd = cli.run(["dec", "--threads", "4", "-", "-"], stdin_data=cont, timeout=300)
        vd, dd = common.classify(rd)
        if vd != "ok":
            return f"{label}: dec {vd}: {dd}"
        if rd["stdout"] != raw:
            return f"{label}: decoded {len(rd['stdout'])} != raw {len(raw)}"
        return None

    cont_def, ts_def, err = enc("default")
    if err:
        serious.append(("enc_default", "wrong_roundtrip", err))
    else:
        t_def = ts_def[0]
        counts["default_T"] = t_def
        if any(t != t_def for t in ts_def):
            serious.append(("default_T", "spec_mismatch", f"mixed T {ts_def}"))
        if t_def not in (4, 128):
            serious.append(("default_T", "spec_mismatch", f"unexpected T={t_def}"))
        e = rt("default", cont_def)
        if e:
            serious.append(("dec_default", "wrong_roundtrip", e))

    cont_off, ts_off, err = enc("sme_off", env={"ONTZIP_SME": "0"})
    if err:
        serious.append(("enc_sme_off", "wrong_roundtrip", err))
    else:
        t_off = ts_off[0]
        counts["sme_off_T"] = t_off
        if t_off != 4:
            serious.append(("sme_off_T", "spec_mismatch", f"T={t_off} expected 4"))
        e = rt("sme_off", cont_off)
        if e:
            serious.append(("dec_sme_off", "wrong_roundtrip", e))

    if not err and counts.get("default_T") == 128:
        cont_t16, ts_t16, err16 = enc("sme_t16", env={"ONTZIP_SME_T": "16"})
        cont_c16, ts_c16, errc16 = enc("canon_t16", threads=16, env={"ONTZIP_SME": "0"})
        if err16 or errc16:
            serious.append(("t16", "wrong_roundtrip", err16 or errc16))
        else:
            counts["sme_t16_T"] = ts_t16[0]
            counts["canon_t16_T"] = ts_c16[0]
            if ts_t16[0] != 16 or ts_c16[0] != 16:
                serious.append(("t16_T", "spec_mismatch",
                                f"sme={ts_t16[0]} canon={ts_c16[0]}"))
            if cont_t16 != cont_c16:
                serious.append(("t16_bytes", "spec_mismatch",
                                "SME T=16 container differs from canonical T=16"))
            e = rt("sme_t16", cont_t16)
            if e:
                serious.append(("dec_sme_t16", "wrong_roundtrip", e))
        cont_t192, ts_t192, err192 = enc("sme_t255", env={"ONTZIP_SME_T": "255"})
        if err192:
            serious.append(("enc_sme_t255", "wrong_roundtrip", err192))
        else:
            counts["sme_t255_T"] = ts_t192[0]
            if ts_t192[0] != 192:
                serious.append(("sme_t255_T", "spec_mismatch", f"T={ts_t192[0]} expected 192"))
            e = rt("sme_t255", cont_t192)
            if e:
                serious.append(("dec_sme_t255", "wrong_roundtrip", e))

    if cont_def is not None:
        try:
            pc = ref.parse_container(cont_def)
            blk = pc["blocks"][0]
            qi = _fqz9_qual_info(blk["comp"])
            t_off = qi[1]
            comp = blk["comp"]
        except Exception:  # noqa: BLE001
            pc, blk, t_off, comp = None, None, None, None
        if pc is not None:
            def check_crafted(label, data):
                p = os.path.join(wd, "mut_%s.ontz" % label)
                common.write_file(p, data)
                out_p = os.path.join(wd, "mut_%s.out" % label)
                if os.path.exists(out_p):
                    os.remove(out_p)
                counts["crafted"] = counts.get("crafted", 0) + 1
                rd = cli.run(["dec", "--threads", "1", p, out_p], timeout=120)
                vd, dd = common.classify(rd)
                if vd in ("trap", "crash", "timeout"):
                    serious.append(("corrupt:" + label, vd, dd))
                    return
                rv = cli.run(["verify", p], timeout=120)
                vv, dv = common.classify(rv)
                if vv in ("trap", "crash", "timeout"):
                    serious.append(("verify:" + label, vv, dv))
                    return
                if vd == "ok":
                    if not os.path.exists(out_p) or common.read_file(out_p) != raw:
                        serious.append(("corrupt:" + label, "silent_corruption",
                                        "dec accepted mutated FQZ10 container with wrong output"))
                    elif vv == "ok":
                        counts["accepted_valid"] = counts.get("accepted_valid", 0) + 1
                    else:
                        serious.append(("verify:" + label, "spec_mismatch",
                                        "dec ok but verify failed on the same container"))
                else:
                    counts["clean_fail"] = counts.get("clean_fail", 0) + 1
                    if vv == "ok":
                        serious.append(("verify:" + label, "unexpected_accept",
                                        "verify ok while dec rejected the mutated container"))

            def set_t(val):
                c = bytearray(comp)
                c[t_off] = val
                return _patch_block_comp(cont_def, blk, bytes(c))

            def flip(off, xor=0x5A):
                c = bytearray(comp)
                c[off] ^= xor
                return _patch_block_comp(cont_def, blk, bytes(c))

            for val in (0, 17, 255):
                data = set_t(val)
                p = os.path.join(wd, "mut_T%d.ontz" % val)
                common.write_file(p, data)
                out_p = os.path.join(wd, "mut_T%d.out" % val)
                if os.path.exists(out_p):
                    os.remove(out_p)
                counts["crafted"] = counts.get("crafted", 0) + 1
                rd = cli.run(["dec", "--threads", "1", p, out_p], timeout=120)
                vd, dd = common.classify(rd)
                rv = cli.run(["verify", p], timeout=120)
                vv, dv = common.classify(rv)
                if vd in ("trap", "crash", "timeout"):
                    serious.append(("corrupt:T%d" % val, vd, dd))
                elif vv in ("trap", "crash", "timeout"):
                    serious.append(("verify:T%d" % val, vv, dv))
                elif vd == "ok":
                    okout = os.path.exists(out_p) and common.read_file(out_p) == raw
                    if not okout:
                        serious.append(("corrupt:T%d" % val, "silent_corruption",
                                        "dec accepted mutated T with wrong output"))
                    elif vv == "ok":
                        counts["accepted_valid"] = counts.get("accepted_valid", 0) + 1
                    else:
                        serious.append(("verify:T%d" % val, "spec_mismatch",
                                        "dec ok but verify failed"))
                else:
                    counts["clean_fail"] = counts.get("clean_fail", 0) + 1
                    if vv == "ok":
                        serious.append(("verify:T%d" % val, "unexpected_accept",
                                        "verify ok while dec rejected"))
                if val == 0 and vd == "ok":
                    serious.append(("corrupt:T0", "unexpected_accept",
                                    "T=0 accepted by decoder"))

            offs = sorted(set([0, 1, 4, 5, t_off - 1, t_off + 1, len(comp) // 2,
                               len(comp) - 2, len(comp) - 1]))
            for off in offs:
                if 0 <= off < len(comp):
                    check_crafted("flip%d" % off, flip(off))
            for cut in sorted(set([12, len(cont_def) // 4, len(cont_def) // 2,
                                   len(cont_def) - 1])):
                if 0 <= cut < len(cont_def):
                    check_crafted("trunc%d" % cut, cont_def[:cut])
            for extra in (1, 64):
                check_crafted("append%d" % extra, cont_def + b"\x00" * extra)

    for step, verdict, detail in serious:
        sink.add("platform", name, step, verdict, detail)
    detail = ("default_T=%s sme_off_T=%s sme_t16_T=%s canon_t16_T=%s sme_t255_T=%s "
              "crafted=%d clean_fail=%d accepted_valid=%d" % (
                  counts.get("default_T"), counts.get("sme_off_T"), counts.get("sme_t16_T"),
                  counts.get("canon_t16_T"), counts.get("sme_t255_T"),
                  counts.get("crafted", 0), counts.get("clean_fail", 0),
                  counts.get("accepted_valid", 0)))
    sink.add("platform", name, "suite", "ok" if not serious else "wrong_roundtrip", detail)
    return dict(feature=name, status="pass" if not serious else "fail", counts=counts,
                detail=detail, serious=[dict(step=s, verdict=v, detail=d) for s, v, d in serious])


def probe_wave14_bamz6_default(cli, tmpdir, sink):
    """Wave 14B BAMZ v6 6 MiB default block size, explicit override, profile and legacy defaults."""
    name = "bamz6_default_block"
    serious = []
    counts = {}
    wd = os.path.join(tmpdir, "bamz6default")
    os.makedirs(wd, exist_ok=True)
    raw = formats.bam_bytes(3, seed=11)
    raw_p = os.path.join(wd, "in.bam")
    common.write_file(raw_p, raw)
    cases = [
        ("bam2_default", ["--codec", "bam2"], 6291456, b"BAMZ"),
        ("bam2_explicit_8m", ["--codec", "bam2", "--block-size", "8M"], 8388608, b"BAMZ"),
        ("bam2_explicit_32m", ["--codec", "bam2", "--block-size", "32M"], 33554432, b"BAMZ"),
        ("bam2_profile_max", ["--codec", "bam2", "--profile", "max"], 33554432, b"BAMZ"),
        ("bam2_profile_archive", ["--codec", "bam2", "--profile", "archive"], 33554432, b"BAMZ"),
        ("auto_profile_max", ["--profile", "max"], 33554432, b"BAMZ"),
        ("bam_v1_default", ["--codec", "bam"], 33554432, b"BAMZ"),
    ]
    for label, flags, want_bs, want_magic in cases:
        out_p = os.path.join(wd, label + ".ontz")
        r = cli.run(["enc"] + flags + ["--threads", "1", raw_p, out_p], timeout=120)
        v, d = common.classify(r)
        if v != "ok" or not os.path.exists(out_p):
            serious.append((label, "wrong_roundtrip", f"{v}: {d}"))
            continue
        cont = common.read_file(out_p)
        try:
            pc = ref.parse_container(cont)
        except Exception as e:  # noqa: BLE001
            serious.append((label, "spec_mismatch", f"parse: {e}"))
            continue
        counts[label + "_block_size"] = pc["block_size"]
        if pc["block_size"] != want_bs:
            serious.append((label, "spec_mismatch",
                            f"block_size {pc['block_size']} != {want_bs}"))
        if pc["first_magic"] != want_magic:
            serious.append((label, "spec_mismatch",
                            f"magic {pc['first_magic']!r} != {want_magic!r}"))
        rd = cli.run(["dec", "--threads", "1", "-", "-"], stdin_data=cont, timeout=120)
        vd, dd = common.classify(rd)
        if vd != "ok":
            serious.append((label + "_dec", "wrong_roundtrip", dd))
        elif rd["stdout"] != raw:
            serious.append((label + "_dec", "silent_corruption",
                            f"decoded {len(rd['stdout'])} != raw {len(raw)}"))
    for step, verdict, detail in serious:
        sink.add("platform", name, step, verdict, detail)
    detail = " ".join("%s=%s" % (k, counts[k]) for k in sorted(counts))
    sink.add("platform", name, "suite", "ok" if not serious else "wrong_roundtrip", detail)
    return dict(feature=name, status="pass" if not serious else "fail", counts=counts,
                detail=detail, serious=[dict(step=s, verdict=v, detail=d) for s, v, d in serious])


def probe_wave15_fqz9_v3_paf(cli, tmpdir, sink):
    """Wave 15A FQZ9 v3 --ref/--paf: round-trip/verify/index/get-*, reference validation,
    corrupt/truncated containers (incl. crafted archive mutations with valid CRCs),
    malformed PAF rejection (false matches, same-base mismatches, missing tags/fields),
    flag rejection, and optional old-binary rejection via ONTZIP_OLD_BIN."""
    name = "fqz9_v3_paf"
    serious = []
    counts = {}
    wd = os.path.join(tmpdir, "fqz9v3paf")
    os.makedirs(wd, exist_ok=True)
    bases = "ACGT"
    state = 123456789
    ref_chars = []
    for _ in range(120):
        state = (state * 6364136223846793005 + 1442695040888963407) & ((1 << 64) - 1)
        ref_chars.append(bases[(state >> 33) & 3])
    ref_seq = "".join(ref_chars)
    read_chars = list(ref_seq[:60])
    read_chars[10] = "C" if read_chars[10] != "C" else "A"
    read_seq = "".join(read_chars)
    ref10 = ref_seq[10]
    qb10 = read_seq[10]
    wrong_ref = next(b for b in bases if b != ref10 and b != qb10)
    apos = ref_seq[:60].index("A")
    ref_p = os.path.join(wd, "ref.fa")
    fq_p = os.path.join(wd, "reads.fastq")
    common.write_file(ref_p, (">chrA\n" + ref_seq + "\n").encode())
    raw = ("@r1\n" + read_seq + "\n+\n" + "I" * 60 + "\n").encode()
    common.write_file(fq_p, raw)

    def paf_line(cs):
        return ("r1\t60\t0\t60\t+\tchrA\t120\t0\t60\t60\t60\t60\tcs:Z:%s\ttp:A:P\n"
                % cs).encode()

    def write_paf(label, cs):
        p = os.path.join(wd, label + ".paf")
        common.write_file(p, paf_line(cs))
        return p

    def expect_clean_fail(label, args, needle, out_path=None, want_rc=None, timeout=20):
        if out_path and os.path.exists(out_path):
            os.remove(out_path)
        r = cli.run(args, timeout=timeout)
        v, d = common.classify(r)
        counts[label] = v if want_rc is None else ("rc%d" % r["rc"] if r["rc"] is not None else v)
        if v in ("timeout", "trap", "crash"):
            serious.append((label, v, d))
        elif v == "ok":
            serious.append((label, "unexpected_accept", d or "accepted invalid input"))
        else:
            err = (r["stderr"] + r["stdout"]).decode("utf-8", "replace")
            if want_rc is not None and r["rc"] != want_rc:
                serious.append((label, "wrong_error", "rc=%s expected %s: %s" % (r["rc"], want_rc, err[:140])))
            elif needle not in err:
                serious.append((label, "wrong_error", err[:160]))
            elif out_path and os.path.exists(out_path):
                serious.append((label, "wrong_roundtrip", "output left after failed command"))
        return r

    good_paf = write_paf("good", ":10*%s%s:49" % (ref10.lower(), qb10.lower()))
    bad_cases = [
        ("false_match", ":60"),
        ("wrong_ref_base", ":10*%s%s:49" % (wrong_ref.lower(), qb10.lower())),
        ("same_AA", ":%d*AA:%d" % (apos, 59 - apos)),
        ("same_aa", ":%d*aa:%d" % (apos, 59 - apos)),
        ("trunc_star", ":%d*A" % apos),
    ]

    good_out = os.path.join(wd, "good.ontz")
    r = cli.run(["enc", "--codec", "fastq-nn", "--ref", ref_p, "--paf", good_paf,
                 "--threads", "1", fq_p, good_out], timeout=30)
    v, d = common.classify(r)
    counts["good_enc"] = v
    if v != "ok":
        serious.append(("good_enc", "wrong_roundtrip", d))
    else:
        dec_out = os.path.join(wd, "good.fastq")
        rd = cli.run(["dec", "--ref", ref_p, good_out, dec_out], timeout=30)
        vd, dd = common.classify(rd)
        counts["good_dec"] = vd
        if vd != "ok":
            serious.append(("good_dec", "wrong_roundtrip", dd))
        elif not os.path.exists(dec_out) or common.read_file(dec_out) != raw:
            serious.append(("good_dec", "silent_corruption", "decoded bytes differ from input"))

        rv = cli.run(["verify", "--ref", ref_p, good_out], timeout=30)
        vv, dv = common.classify(rv)
        counts["good_verify"] = vv
        if vv != "ok":
            serious.append(("good_verify", "wrong_roundtrip", dv))
        ri = cli.run(["info", "--deep", "--ref", ref_p, good_out], timeout=30)
        vi, di = common.classify(ri)
        itxt = ri["stdout"].decode("utf-8", "replace")
        if vi != "ok" or "ver=3" not in itxt or "access=sequential" not in itxt or "payloads_verified=true" not in itxt:
            serious.append(("good_info", "spec_mismatch", "info --deep missing ver=3/sequential/verified: " + itxt[:160]))
        else:
            counts["good_info"] = "ok"
        oidx = os.path.join(wd, "good.oidx")
        rx = cli.run(["index", "build", good_out, oidx, "--ref", ref_p], timeout=30)
        vx, dx = common.classify(rx)
        counts["index_build"] = vx
        if vx != "ok" or not os.path.exists(oidx):
            serious.append(("index_build", "wrong_roundtrip", dx))
        else:
            rr = cli.run(["get-record", good_out, "0", "--index", oidx, "--ref", ref_p], timeout=30)
            vr, dr = common.classify(rr)
            if vr != "ok" or not rr["stdout"].startswith(b"@r1\n"):
                serious.append(("get_record", "wrong_roundtrip", dr or rr["stdout"][:80].decode("utf-8", "replace")))
            else:
                counts["get_record"] = "ok"
            rg = cli.run(["get-range", good_out, "0", "10", "--index", oidx, "--ref", ref_p], timeout=30)
            vg, dg = common.classify(rg)
            if vg != "ok" or rg["stdout"] != raw[:10]:
                serious.append(("get_range", "wrong_roundtrip", dg))
            else:
                counts["get_range"] = "ok"

        fai_p = ref_p + ".fai"
        common.write_file(fai_p, ("chrA\t120\t6\t120\t121\n").encode())
        dfai = os.path.join(wd, "good_fai.fastq")
        rf = cli.run(["dec", "--ref", ref_p, good_out, dfai], timeout=30)
        vf, df = common.classify(rf)
        if vf != "ok" or not os.path.exists(dfai) or common.read_file(dfai) != raw:
            serious.append(("dec_fai", "wrong_roundtrip", df))
        else:
            counts["dec_fai"] = "ok"
        os.remove(fai_p)

        # reference validation at decode/verify
        wrong_sha_seq = list(ref_seq)
        wrong_sha_seq[110] = "C" if wrong_sha_seq[110] != "C" else "A"
        wrong_sha = os.path.join(wd, "wrong_sha.fa")
        common.write_file(wrong_sha, (">chrA\n" + "".join(wrong_sha_seq) + "\n").encode())
        wrong_contig = os.path.join(wd, "wrong_contig.fa")
        common.write_file(wrong_contig, (">chrB\n" + ref_seq + "\n").encode())
        wrong_len = os.path.join(wd, "wrong_len.fa")
        common.write_file(wrong_len, (">chrA\n" + ref_seq[:119] + "\n").encode())
        expect_clean_fail("dec_no_ref", ["dec", good_out, os.path.join(wd, "x1.fastq")],
                          "fastq-nn reference required", os.path.join(wd, "x1.fastq"))
        expect_clean_fail("dec_missing_ref", ["dec", "--ref", os.path.join(wd, "nope.fa"), good_out,
                          os.path.join(wd, "x2.fastq")], "fastq-nn reference open", os.path.join(wd, "x2.fastq"))
        expect_clean_fail("dec_wrong_sha", ["dec", "--ref", wrong_sha, good_out, os.path.join(wd, "x3.fastq")],
                          "fastq-nn reference SHA-256 mismatch", os.path.join(wd, "x3.fastq"))
        expect_clean_fail("dec_wrong_contig", ["dec", "--ref", wrong_contig, good_out, os.path.join(wd, "x4.fastq")],
                          "fastq-nn reference contig table mismatch", os.path.join(wd, "x4.fastq"))
        expect_clean_fail("dec_wrong_len", ["dec", "--ref", wrong_len, good_out, os.path.join(wd, "x5.fastq")],
                          "fastq-nn reference contig table mismatch", os.path.join(wd, "x5.fastq"))
        rvw = cli.run(["verify", "--ref", wrong_sha, good_out], timeout=30)
        vvw, dvw = common.classify(rvw)
        counts["verify_wrong_sha"] = vvw
        if vvw != "clean_fail" or "fastq-nn reference SHA-256 mismatch" not in (rvw["stdout"] + rvw["stderr"]).decode("utf-8", "replace"):
            serious.append(("verify_wrong_sha", "spec_mismatch", dvw[:160]))

        # corrupt/truncated v3 containers (container-level)
        cont = common.read_file(good_out)
        mid = 16 + 40 + max(0, (len(cont) - 16 - 40) // 2)
        corrupt_cases = [
            ("corrupt_hdr", cont[:1] + bytes([cont[1] ^ 0xFF]) + cont[2:]),
            ("corrupt_blkhdr", cont[:16] + bytes([cont[16] ^ 0xFF]) + cont[17:]),
            ("corrupt_payload", cont[:mid] + bytes([cont[mid] ^ 0x5A]) + cont[mid + 1:]),
            ("trunc_10", cont[:10]),
            ("trunc_half", cont[: len(cont) // 2]),
            ("trunc_last1", cont[:-1]),
            ("append_1", cont + b"\x00"),
        ]
        for label, data in corrupt_cases:
            cp = os.path.join(wd, label + ".ontz")
            common.write_file(cp, data)
            op = os.path.join(wd, label + ".out")
            expect_clean_fail(label, ["dec", "--ref", ref_p, cp, op], "", op)
            if label in ("corrupt_payload", "trunc_half"):
                expect_clean_fail("verify_" + label, ["verify", "--ref", ref_p, cp], "", None)

        # archive-level mutations inside a valid container (refreshed CRCs)
        try:
            pc = ref.parse_container(cont)
            arch = pc["blocks"][0]["comp"]
            rebuilt = ref.make_container([(arch, arch, 0)], codec=12, flags=ref.FLAG_INDEX, block_size=8388608)
            rp = os.path.join(wd, "rebuilt.ontz")
            common.write_file(rp, rebuilt)
            rr2 = cli.run(["dec", "--ref", ref_p, rp, os.path.join(wd, "rebuilt.fastq")], timeout=30)
            if common.classify(rr2)[0] != "ok" or common.read_file(os.path.join(wd, "rebuilt.fastq")) != raw:
                serious.append(("archive_rebuild", "wrong_roundtrip", "rebuilt container did not decode identically"))
            pos = 5
            for _ in range(8):
                while arch[pos] & 0x80:
                    pos += 1
                pos += 1
            meta_off = pos + 2
            arch_cases = [
                ("arch_version", bytes(arch[:4]) + bytes([arch[4] ^ 0x03]) + arch[5:]),
                ("arch_rawlen", arch[:5] + bytes([arch[5] ^ 0x01]) + arch[6:]),
                ("arch_meta", arch[:meta_off] + bytes([arch[meta_off] ^ 0xFF]) + arch[meta_off + 1:]),
                ("arch_trunc_half", arch[: len(arch) // 2]),
                ("arch_trunc_last1", arch[:-1]),
            ]
            for label, a in arch_cases:
                cp = os.path.join(wd, label + ".ontz")
                common.write_file(cp, ref.make_container([(a, a, 0)], codec=12, flags=ref.FLAG_INDEX, block_size=8388608))
                op = os.path.join(wd, label + ".out")
                expect_clean_fail(label, ["dec", "--ref", ref_p, cp, op], "", op)
        except Exception as e:  # noqa: BLE001
            serious.append(("archive_setup", "wrong_roundtrip", "crafted archive setup failed: %s" % e))

    # malformed PAF rejection
    for label, cs in bad_cases:
        paf_p = write_paf(label, cs)
        out_p = os.path.join(wd, label + ".ontz")
        expect_clean_fail(label, ["enc", "--codec", "fastq-nn", "--ref", ref_p, "--paf", paf_p,
                          "--threads", "1", fq_p, out_p], "fastq-nn reference alignment PAF", out_p, timeout=15)
    no_cs = os.path.join(wd, "no_cs.paf")
    common.write_file(no_cs, b"r1\t60\t0\t60\t+\tchrA\t120\t0\t60\t60\t60\t60\ttp:A:P\n")
    expect_clean_fail("paf_no_cs", ["enc", "--codec", "fastq-nn", "--ref", ref_p, "--paf", no_cs,
                      "--threads", "1", fq_p, os.path.join(wd, "no_cs.ontz")],
                      "fastq-nn reference alignment PAF", os.path.join(wd, "no_cs.ontz"), timeout=15)
    garbage = os.path.join(wd, "garbage.paf")
    common.write_file(garbage, b"garbage line\n")
    expect_clean_fail("paf_garbage", ["enc", "--codec", "fastq-nn", "--ref", ref_p, "--paf", garbage,
                      "--threads", "1", fq_p, os.path.join(wd, "garbage.ontz")],
                      "fastq-nn reference alignment PAF", os.path.join(wd, "garbage.ontz"), timeout=15)
    unk = os.path.join(wd, "unknown_q.paf")
    common.write_file(unk, ("other\t60\t0\t60\t+\tchrA\t120\t0\t60\t60\t60\t60\tcs:Z::60\ttp:A:P\n").encode())
    expect_clean_fail("paf_unknown_qname", ["enc", "--codec", "fastq-nn", "--ref", ref_p, "--paf", unk,
                      "--threads", "1", fq_p, os.path.join(wd, "unknown_q.ontz")],
                      "fastq-nn reference alignment PAF", os.path.join(wd, "unknown_q.ontz"), timeout=15)
    tend_bad = os.path.join(wd, "tend.paf")
    common.write_file(tend_bad, ("r1\t60\t0\t60\t+\tchrA\t120\t0\t59\t60\t60\t60\tcs:Z::60\ttp:A:P\n").encode())
    expect_clean_fail("paf_tend_mismatch", ["enc", "--codec", "fastq-nn", "--ref", ref_p, "--paf", tend_bad,
                      "--threads", "1", fq_p, os.path.join(wd, "tend.ontz")],
                      "fastq-nn reference alignment PAF", os.path.join(wd, "tend.ontz"), timeout=15)
    expect_clean_fail("paf_missing_file", ["enc", "--codec", "fastq-nn", "--ref", ref_p, "--paf",
                      os.path.join(wd, "missing.paf"), "--threads", "1", fq_p, os.path.join(wd, "missing_paf.ontz")],
                      "fastq-nn reference open", os.path.join(wd, "missing_paf.ontz"), timeout=15)
    fq_n = os.path.join(wd, "reads_N.fastq")
    common.write_file(fq_n, ("@r1\n" + read_seq[:10] + "N" + read_seq[11:] + "\n+\n" + "I" * 60 + "\n").encode())
    expect_clean_fail("non_acgt_read", ["enc", "--codec", "fastq-nn", "--ref", ref_p, "--paf", good_paf,
                      "--threads", "1", fq_n, os.path.join(wd, "readN.ontz")],
                      "fastq-nn reference non-ACGT base", os.path.join(wd, "readN.ontz"), timeout=15)

    # option/flag rejection
    out_x = os.path.join(wd, "flag.ontz")
    expect_clean_fail("flag_bogus", ["enc", "--codec", "fastq-nn", "--ref", ref_p, "--paf", good_paf,
                      "--bogus", "--threads", "1", fq_p, out_x], "unknown option: --bogus", out_x, want_rc=2)
    expect_clean_fail("flag_paf_non_nn", ["enc", "--codec", "fastq", "--ref", ref_p, "--paf", good_paf,
                      fq_p, out_x], "--paf requires --codec fastq-nn", out_x, want_rc=2)
    expect_clean_fail("flag_paf_no_ref", ["enc", "--codec", "fastq-nn", "--paf", good_paf,
                      fq_p, out_x], "--paf requires --ref <ref.fa>", out_x, want_rc=2)
    expect_clean_fail("flag_ref_no_paf", ["enc", "--codec", "fastq-nn", "--ref", ref_p,
                      fq_p, out_x], "--ref with fastq-nn requires --paf <reads.paf>", out_x, want_rc=2)
    expect_clean_fail("flag_random_access", ["enc", "--codec", "fastq-nn", "--ref", ref_p, "--paf", good_paf,
                      "--random-access", fq_p, out_x],
                      "--ref with fastq-nn does not support --random-access or --chunk-bases", out_x, want_rc=2)
    expect_clean_fail("flag_chunk_bases", ["enc", "--codec", "fastq-nn", "--ref", ref_p, "--paf", good_paf,
                      "--chunk-bases", "4096", fq_p, out_x],
                      "--ref with fastq-nn does not support --random-access or --chunk-bases", out_x, want_rc=2)
    expect_clean_fail("flag_index_ref", ["enc", "--codec", "fastq-nn", "--ref", ref_p, "--paf", good_paf,
                      "--index", fq_p, out_x],
                      "--ref with fastq-nn does not support --random-access or --chunk-bases", out_x)

    # optional old-binary rejection (set ONTZIP_OLD_BIN to a pre-v3 binary)
    old_bin = os.environ.get("ONTZIP_OLD_BIN_PRE15A") or os.environ.get("ONTZIP_OLD_BIN", "")
    if old_bin and os.path.exists(old_bin) and os.path.exists(good_out):
        def old_run(args, timeout=30):
            return common.run_cmd([old_bin] + list(args), timeout=timeout)
        old_out = os.path.join(wd, "old.out")
        if os.path.exists(old_out):
            os.remove(old_out)
        ro = old_run(["dec", "--ref", ref_p, good_out, old_out])
        vo, do = common.classify(ro)
        counts["old_dec"] = vo
        if vo in ("timeout", "trap", "crash") or vo == "ok" or os.path.exists(old_out):
            serious.append(("old_dec", vo if vo != "ok" else "unexpected_accept",
                            "old binary accepted v3 or crashed: " + (do or ro["stderr"].decode("utf-8", "replace")[:120])))
        elif "BadVersion" not in (ro["stderr"] + ro["stdout"]).decode("utf-8", "replace"):
            serious.append(("old_dec", "wrong_error", ro["stderr"].decode("utf-8", "replace")[:120]))
        rv_old = old_run(["verify", "--ref", ref_p, good_out])
        vv_old, dv_old = common.classify(rv_old)
        counts["old_verify"] = vv_old
        if vv_old == "ok" or "bad_version" not in (rv_old["stdout"] + rv_old["stderr"]).decode("utf-8", "replace"):
            serious.append(("old_verify", "unexpected_accept" if vv_old == "ok" else "spec_mismatch",
                            (rv_old["stdout"] + rv_old["stderr"]).decode("utf-8", "replace")[:140]))
        ro_enc = old_run(["enc", "--codec", "fastq-nn", "--ref", ref_p, "--paf", good_paf, fq_p,
                          os.path.join(wd, "old_enc.ontz")])
        counts["old_enc"] = common.classify(ro_enc)[0]
        if ro_enc["rc"] != 2 or "unknown option: --paf" not in (ro_enc["stderr"] + ro_enc["stdout"]).decode("utf-8", "replace"):
            serious.append(("old_enc", "wrong_error", (ro_enc["stderr"] + ro_enc["stdout"]).decode("utf-8", "replace")[:140]))
    else:
        counts["old_binary"] = "skipped"

    for step, verdict, detail in serious:
        sink.add("platform", name, step, verdict, detail)
    detail = " ".join("%s=%s" % (k, counts[k]) for k in sorted(counts))
    sink.add("platform", name, "suite", "ok" if not serious else "wrong_roundtrip", detail)
    return dict(feature=name, status="pass" if not serious else "fail", counts=counts,
                detail=detail, serious=[dict(step=s, verdict=v, detail=d) for s, v, d in serious])

def probe_wave15_ontc_dna_cm2(cli, tmpdir, sink):
    """Wave 15B ONTC DNA-CM2 block codec (codec 4): selection, mixed archive, corruption, old reader."""
    import random
    name = "ontc_dna_cm2"
    serious = []
    counts = {}
    wd = os.path.join(tmpdir, "ontcdna2")
    os.makedirs(wd, exist_ok=True)
    rng = random.Random(1502)
    dna = bytes(rng.choice(b"ACGT") for _ in range(1048576 + 524288))
    raw_p = os.path.join(wd, "dna15.raw")
    common.write_file(raw_p, dna)
    arc_p = os.path.join(wd, "dna15.ontc")
    r = cli.run(["corpus", "create", raw_p, arc_p, "--block-size", "1048576", "--threads", "1"], timeout=300)
    v, d = common.classify(r)
    if v != "ok" or not os.path.exists(arc_p):
        sink.add("platform", name, "create", "wrong_roundtrip", d)
        sink.add("platform", name, "suite", "wrong_roundtrip", d)
        return dict(feature=name, status="fail", detail=d)
    arc = common.read_file(arc_p)
    ri = cli.run(["corpus", "info", arc_p], timeout=30)
    info = ri["stdout"].decode("utf-8", "replace")
    meta = _ontc_header_meta(arc)
    layout = _ontc_layout(meta["mraw"], meta["version"]) if meta else None
    entries = _ontc_block_entries(meta["mraw"], layout) if (meta is not None and layout is not None) else []
    c4 = [bi for bi, e in enumerate(entries) if e["codec"] == 4]
    c3 = [bi for bi, e in enumerate(entries) if e["codec"] == 3]
    hist = _ontc_codec_hist(entries)
    counts["blocks"] = len(entries)
    counts["codec4_blocks"] = len(c4)
    counts["codec3_blocks"] = len(c3)
    counts["archive_bytes"] = len(arc)
    if len(entries) != 2 or len(c4) < 1 or len(c3) < 1:
        serious.append(("selection", "spec_mismatch", f"expected codec-4 + codec-3 blocks, got {hist}"))
    for bi, e in enumerate(entries):
        want_c = 4 if e["raw_len"] >= 1048576 else 3
        if e["codec"] != want_c:
            serious.append((f"selection_b{bi}", "spec_mismatch",
                            f"raw_len={e['raw_len']} expected codec {want_c}, got {e['codec']}"))
    if ri["rc"] != 0 or "archive: ONTC v2" not in info or "blocks=2" not in info:
        serious.append(("info", "spec_mismatch", info[:160]))

    def run_valid(label, path, raw_path, want):
        rv = cli.run(["corpus", "verify", path, "--threads", "1"], timeout=180)
        vv, dv = common.classify(rv)
        if vv != "ok" or b"verify: OK (1 members)" not in rv["stdout"]:
            serious.append((f"verify_{label}", "wrong_roundtrip", dv or rv["stdout"][-120:].decode("utf-8", "replace")))
        re_ = cli.run(["corpus", "extract", path, raw_path, "-"], timeout=180)
        ve, de = common.classify(re_)
        if ve != "ok" or re_["stdout"] != want:
            serious.append((f"extract_{label}", "silent_corruption", de or f"extract mismatch {len(re_['stdout'])} vs {len(want)}"))

    run_valid("mixed", arc_p, raw_p, dna)
    for k, (off, ln) in enumerate([(0, 100), (1048000, 1000), (len(dna) - 1000, 2000),
                                   (1048576, 4096), (700000, 800000), (0, 0), (len(dna), 0)]):
        out_p = os.path.join(wd, f"range_{k}.bin")
        if os.path.exists(out_p):
            os.remove(out_p)
        rr = cli.run(["corpus", "range", arc_p, raw_p, str(off), str(ln), out_p], timeout=180)
        vr, dr = common.classify(rr)
        exp = dna[off:min(off + ln, len(dna))]
        if vr != "ok" or not os.path.exists(out_p) or common.read_file(out_p) != exp:
            serious.append((f"range_{off}+{ln}", "silent_corruption", dr or "valid range mismatch"))
        else:
            counts["range_ok"] = counts.get("range_ok", 0) + 1

    dna2 = bytes(rng.choice(b"ACGT") for _ in range(4194304))
    raw2_p = os.path.join(wd, "dna15b.raw")
    common.write_file(raw2_p, dna2)
    arc2_p = os.path.join(wd, "dna15b.ontc")
    r2 = cli.run(["corpus", "create", raw2_p, arc2_p, "--block-size", "2097152", "--threads", "1"], timeout=300)
    v2, d2 = common.classify(r2)
    arc2 = common.read_file(arc2_p) if os.path.exists(arc2_p) else b""
    meta2 = _ontc_header_meta(arc2) if arc2 else None
    lay2 = _ontc_layout(meta2["mraw"], meta2["version"]) if meta2 else None
    ent2 = _ontc_block_entries(meta2["mraw"], lay2) if (meta2 is not None and lay2 is not None) else []
    c4b = [bi for bi, e in enumerate(ent2) if e["codec"] == 4]
    counts["pure_blocks"] = len(ent2)
    counts["pure_codec4"] = len(c4b)
    counts["pure_archive_bytes"] = len(arc2)
    starts2 = []
    acc = 0
    for e in ent2:
        starts2.append(acc)
        acc += e["raw_len"]
    if v2 != "ok" or len(ent2) != 2 or len(c4b) != 2 or any(e["raw_len"] < 1048576 for e in ent2):
        serious.append(("pure_codec4", "spec_mismatch",
                        f"expected 2 codec-4 blocks >=1MiB, got {_ontc_codec_hist(ent2)} raw={[e['raw_len'] for e in ent2]}"))
    else:
        run_valid("pure", arc2_p, raw2_p, dna2)

    dna3 = bytes(rng.choice(b"ACGT") for _ in range(196608))
    raw3_p = os.path.join(wd, "dna15c.raw")
    common.write_file(raw3_p, dna3)
    arc3_p = os.path.join(wd, "dna15c.ontc")
    r3 = cli.run(["corpus", "create", raw3_p, arc3_p, "--block-size", "65536", "--threads", "1"], timeout=180)
    arc3 = common.read_file(arc3_p) if os.path.exists(arc3_p) else b""
    meta3 = _ontc_header_meta(arc3) if arc3 else None
    lay3 = _ontc_layout(meta3["mraw"], meta3["version"]) if meta3 else None
    ent3 = _ontc_block_entries(meta3["mraw"], lay3) if (meta3 is not None and lay3 is not None) else []
    counts["small_blocks"] = len(ent3)
    counts["small_codec3"] = sum(1 for e in ent3 if e["codec"] == 3)
    counts["small_codec4"] = sum(1 for e in ent3 if e["codec"] == 4)
    if r3["rc"] != 0 or len(ent3) != 3 or counts["small_codec3"] != 3 or counts["small_codec4"] != 0:
        serious.append(("small_codec3", "spec_mismatch", f"small DNA archive codecs {_ontc_codec_hist(ent3)}"))
    else:
        run_valid("small", arc3_p, raw3_p, dna3)

    opt_p = os.path.join(wd, "dna15_opt.ontc")
    ro = cli.run(["corpus", "create", raw2_p, opt_p, "--block-size", "2097152", "--threads", "1", "--no-dna-cm"], timeout=300)
    opt_arc = common.read_file(opt_p) if os.path.exists(opt_p) else b""
    ometa = _ontc_header_meta(opt_arc) if opt_arc else None
    olay = _ontc_layout(ometa["mraw"], ometa["version"]) if ometa else None
    oent = _ontc_block_entries(ometa["mraw"], olay) if (ometa is not None and olay is not None) else []
    counts["opt_out_blocks"] = len(oent)
    counts["opt_out_codec34"] = sum(1 for e in oent if e["codec"] in (3, 4))
    counts["opt_out_bytes"] = len(opt_arc)
    if ro["rc"] != 0 or len(oent) == 0 or counts["opt_out_codec34"] != 0:
        serious.append(("opt_out", "spec_mismatch", f"--no-dna-cm codecs {_ontc_codec_hist(oent)}"))
    else:
        run_valid("opt_out", opt_p, raw2_p, dna2)

    counts["crafted"] = 0
    counts["clean_fail"] = 0
    counts["accepted_valid"] = 0
    counts["accepted_mixed"] = 0

    def check(label, data, want, raw_path, roff=100, rlen=4096):
        counts["crafted"] += 1
        p = os.path.join(wd, f"mut_{label}.ontc")
        common.write_file(p, data)
        rv = cli.run(["corpus", "verify", p, "--threads", "1"], timeout=120)
        re_ = cli.run(["corpus", "extract", p, raw_path, "-"], timeout=120)
        rng_p = os.path.join(wd, "mut_range.bin")
        if os.path.exists(rng_p):
            os.remove(rng_p)
        rr = cli.run(["corpus", "range", p, raw_path, str(roff), str(rlen), rng_p], timeout=120)
        exp_rng = want[roff:roff + rlen]
        bad = []
        outcomes = {}
        for cname, res in (("verify", rv), ("extract", re_), ("range", rr)):
            vv, dv = common.classify(res)
            outcomes[cname] = vv
            if vv in ("trap", "crash", "timeout"):
                bad.append((cname, vv, dv))
            elif vv == "ok":
                if cname == "verify":
                    if b"verify: OK" not in res["stdout"]:
                        bad.append((cname, "silent_corruption", "verify rc 0 without OK output"))
                elif cname == "extract":
                    if res["stdout"] != want:
                        bad.append((cname, "silent_corruption", "extract accepted mutated archive with wrong output"))
                else:
                    if not os.path.exists(rng_p) or common.read_file(rng_p) != exp_rng:
                        bad.append((cname, "silent_corruption", "range accepted mutated archive with wrong output"))
        for b_ in bad:
            serious.append((f"mut:{label}:{b_[0]}", b_[1], b_[2]))
        if bad:
            return
        vals = list(outcomes.values())
        if all(x == "clean_fail" for x in vals):
            counts["clean_fail"] += 1
        elif all(x == "ok" for x in vals):
            counts["accepted_valid"] += 1
            counts.setdefault("valid_labels", []).append(label)
        else:
            counts["accepted_mixed"] += 1
            counts.setdefault("mixed_labels", []).append(label + ":" + "/".join(f"{k}={v}" for k, v in sorted(outcomes.items())))

    last_off = starts2[-1] + 100 if starts2 else 100
    for bi in c4b:
        e = ent2[bi]
        off, cl = e["off"], e["comp_len"]
        roff = starts2[bi] + 100
        rlen = min(4096, e["raw_len"] - 100)
        for tag, rel in (("p0", 0), ("p4", 4), ("p8", 8), ("p12", 12), ("pmid", cl // 2), ("plast", cl - 1)):
            if 0 <= rel < cl:
                b = bytearray(arc2)
                b[off + rel] ^= 0x01
                check(f"b{bi}_{tag}", bytes(b), dna2, raw2_p, roff, rlen)
    for tag, cut in (("trunc_half", len(arc2) // 2), ("trunc_last1", len(arc2) - 1),
                     ("trunc_10", len(arc2) - 10), ("trunc_hdr", 80)):
        check(tag, arc2[:cut], dna2, raw2_p, last_off, 4096)
    check("append_1", arc2 + b"\x00", dna2, raw2_p, last_off, 4096)
    if meta2 is not None and lay2 is not None and c4b:
        mraw = meta2["mraw"]
        for bi in c4b:
            e = ent2[bi]
            roff = starts2[bi] + 100
            rlen = min(4096, e["raw_len"] - 100)
            for lbl, kw in (
                ("codec5", dict(codec=5)),
                ("codec3", dict(codec=3)),
                ("codec0", dict(codec=0)),
                ("codec1", dict(codec=1)),
                ("codec255", dict(codec=255)),
                ("rawlen_p1", dict(raw_len=e["raw_len"] + 1)),
                ("rawlen_m1", dict(raw_len=e["raw_len"] - 1)),
                ("rawlen_huge", dict(raw_len=0xFFFFFFFF)),
                ("complen_p1", dict(comp_len=e["comp_len"] + 1)),
                ("complen_m1", dict(comp_len=e["comp_len"] - 1)),
                ("off_p1", dict(off=e["off"] + 1)),
                ("rawcrc_flip", dict(raw_crc=e["raw_crc"] ^ 1)),
            ):
                new_mraw = _ontc_patch_block_entry(mraw, lay2, bi, **kw)
                check(f"b{bi}_meta_{lbl}", _ontc_rebuild(arc2, meta2, new_mraw), dna2, raw2_p, roff, rlen)
    if meta is not None and layout is not None and c3 and c4:
        starts1 = []
        acc = 0
        for e in entries:
            starts1.append(acc)
            acc += e["raw_len"]
        bi = c3[0]
        new_mraw = _ontc_patch_block_entry(meta["mraw"], layout, bi, codec=4)
        check("c3_as_c4", _ontc_rebuild(arc, meta, new_mraw), dna, raw_p,
              starts1[bi] + 100, min(4096, entries[bi]["raw_len"] - 100))
        bi = c4[0]
        new_mraw = _ontc_patch_block_entry(meta["mraw"], layout, bi, codec=3)
        check("c4_as_c3", _ontc_rebuild(arc, meta, new_mraw), dna, raw_p,
              starts1[bi] + 100, min(4096, entries[bi]["raw_len"] - 100))

    old_bin = os.environ.get("ONTZIP_OLD_BIN_PRE15B") or os.environ.get("ONTZIP_OLD_BIN", "")
    if old_bin and os.path.exists(old_bin):
        def old_run(args, timeout=180):
            return common.run_cmd([old_bin] + list(args), timeout=timeout)
        out_p = os.path.join(wd, "old_extract.raw")
        if os.path.exists(out_p):
            os.remove(out_p)
        ro_ = old_run(["corpus", "extract", arc2_p, raw2_p, out_p, "--threads", "1"])
        vo, _ = common.classify(ro_)
        counts["old_extract_codec4"] = vo
        if vo in ("trap", "crash", "timeout") or vo == "ok" or (os.path.exists(out_p) and os.path.getsize(out_p) > 0):
            serious.append(("old_extract_codec4", "unexpected_accept" if vo == "ok" else vo,
                            "old binary accepted codec-4 archive or crashed: " + ro_["stderr"].decode("utf-8", "replace")[:120]))
        ri_ = old_run(["corpus", "info", arc2_p])
        vi, _ = common.classify(ri_)
        counts["old_info_codec4"] = vi
        if vi in ("trap", "crash", "timeout") or vi == "ok":
            serious.append(("old_info_codec4", "unexpected_accept" if vi == "ok" else vi,
                            "old binary accepted codec-4 archive info"))
        out3 = os.path.join(wd, "old_extract3.raw")
        if os.path.exists(out3):
            os.remove(out3)
        ro3 = old_run(["corpus", "extract", arc3_p, raw3_p, out3, "--threads", "1"])
        v3, d3 = common.classify(ro3)
        counts["old_extract_codec3"] = v3
        if v3 != "ok" or not os.path.exists(out3) or common.read_file(out3) != dna3:
            serious.append(("old_extract_codec3", "wrong_roundtrip", d3 or "old binary failed codec-3 archive"))
        old_arc_p = os.path.join(wd, "old_codec3.ontc")
        if os.path.exists(old_arc_p):
            os.remove(old_arc_p)
        rc_ = old_run(["corpus", "create", raw3_p, old_arc_p, "--block-size", "65536", "--threads", "1"])
        vc, dc = common.classify(rc_)
        counts["old_create_codec3"] = vc
        if vc != "ok" or not os.path.exists(old_arc_p):
            serious.append(("old_create_codec3", "wrong_roundtrip", dc))
        else:
            oarc = common.read_file(old_arc_p)
            om = _ontc_header_meta(oarc)
            ol = _ontc_layout(om["mraw"], om["version"]) if om else None
            oe = _ontc_block_entries(om["mraw"], ol) if (om is not None and ol is not None) else []
            counts["old_archive_codec3"] = sum(1 for e in oe if e["codec"] == 3)
            rn = cli.run(["corpus", "extract", old_arc_p, raw3_p, "-"], timeout=120)
            vn, dn = common.classify(rn)
            counts["new_extract_old_codec3"] = vn
            if vn != "ok" or rn["stdout"] != dna3:
                serious.append(("new_extract_old_codec3", "silent_corruption", dn or "new binary failed old codec-3 archive"))
    else:
        counts["old_bin"] = "not-set"
    status = "pass" if not serious else "fail"
    detail = " ".join(f"{k}={v}" for k, v in sorted(counts.items()) if not isinstance(v, list))
    for tag, kind, d_ in serious:
        sink.add("platform", name, tag, kind, d_)
    if serious:
        sink.add("platform", name, "suite", serious[0][1], serious[0][2])
    return dict(feature=name, status=status, counts=counts, detail=detail, serious=serious)


def _wave15d_varint(b, off):
    v = 0
    sh = 0
    while True:
        x = b[off]
        off += 1
        v |= (x & 0x7f) << sh
        if not (x & 0x80):
            return v, off
        sh += 7


def probe_wave15_fqz10_structured(cli, tmpdir, sink):
    """Wave 15D FQZ10/FQZ9 header section: structured typed-column (flag bit 2),
    raw-zstd UUID-header fallback (bit 3), legacy tokenized decode (bit 1), v3
    structured header, crafted flag/version/truncation mutations, old-binary rejection."""
    import struct
    name = "fqz10_structured"
    serious = []
    counts = {}
    wd = os.path.join(tmpdir, "fqz10struct")
    os.makedirs(wd, exist_ok=True)

    def uuid4(i):
        return "00000000-0000-4000-8000-%012x" % i

    seq = "ACGT" * 15
    qual = "I" * 60
    lines = []
    for i in range(200):
        lines += ["@%s runid=run1 read=%d ch=%d" % (uuid4(i), i, 10 + i % 3), seq, "+", qual]
    fq = ("\n".join(lines) + "\n").encode()
    fq_p = os.path.join(wd, "syn.fastq")
    common.write_file(fq_p, fq)
    out_p = os.path.join(wd, "syn.fqz")
    r = cli.run(["enc", "--codec", "fastq-nn", "--threads", "1", fq_p, out_p], timeout=60)
    v, d = common.classify(r)
    if v != "ok" or not os.path.exists(out_p):
        sink.add("platform", name, "enc", "wrong_roundtrip", d)
        sink.add("platform", name, "suite", "wrong_roundtrip", d)
        return dict(feature=name, status="fail", detail=d)
    cont = common.read_file(out_p)
    pc = ref.parse_container(cont)
    payload = pc["blocks"][0]["comp"]
    off = 5
    for _ in range(7):
        _, off = _wave15d_varint(payload, off)
    flags_off = off
    counts["structured_flags"] = payload[flags_off]
    counts["structured_bytes"] = len(cont)
    if payload[:4] != b"FQZ9" or payload[4] != 1 or counts["structured_flags"] != 5:
        serious.append(("structured_flags", "spec_mismatch",
                        "expected FQZ9 v1 flags 5 (all-plus+structured), got %r flags=%d"
                        % (payload[:5], counts["structured_flags"])))
    rd = cli.run(["dec", out_p, "-"], timeout=60)
    vd, dd = common.classify(rd)
    counts["structured_dec"] = vd
    if vd != "ok" or rd["stdout"] != fq:
        serious.append(("structured_dec", "silent_corruption", dd or "decoded bytes differ"))
    rv = cli.run(["verify", out_p], timeout=60)
    vv, dv = common.classify(rv)
    if vv != "ok" or b"ok: true" not in rv["stdout"]:
        serious.append(("structured_verify", "wrong_roundtrip", dv or rv["stdout"][:120].decode("utf-8", "replace")))

    def wrap(arch, codec=12):
        return ref.make_container([(arch, arch, 0)], codec=codec, flags=ref.FLAG_INDEX, block_size=8388608)

    def check_mut(label, data, want, args=(), needle=""):
        counts["crafted"] = counts.get("crafted", 0) + 1
        p = os.path.join(wd, "mut_%s.ontz" % label)
        common.write_file(p, data)
        out_m = os.path.join(wd, "mut_%s.out" % label)
        if os.path.exists(out_m):
            os.remove(out_m)
        rd_ = cli.run(["dec"] + list(args) + [p, out_m], timeout=30)
        v_, d_ = common.classify(rd_)
        if v_ in ("timeout", "trap", "crash"):
            serious.append((label + ":dec", v_, d_))
        elif v_ == "ok":
            if os.path.exists(out_m) and common.read_file(out_m) == want:
                counts["accepted_valid"] = counts.get("accepted_valid", 0) + 1
            else:
                serious.append((label + ":dec", "silent_corruption", "accepted mutation with wrong output"))
        else:
            err = (rd_["stderr"] + rd_["stdout"]).decode("utf-8", "replace")
            if needle and needle not in err:
                serious.append((label + ":dec", "wrong_error", err[:160]))
            elif os.path.exists(out_m):
                serious.append((label + ":dec", "wrong_roundtrip", "output left after failed dec"))
            else:
                counts["clean_fail"] = counts.get("clean_fail", 0) + 1
        rv_ = cli.run(["verify"] + list(args) + [p], timeout=30)
        vv_, dv_ = common.classify(rv_)
        if vv_ in ("timeout", "trap", "crash"):
            serious.append((label + ":verify", vv_, dv_))
        elif vv_ == "ok":
            serious.append((label + ":verify", "unexpected_accept", "verify rc 0 on invalid mutation"))

    rp = os.path.join(wd, "rebuilt.ontz")
    common.write_file(rp, wrap(payload))
    rd = cli.run(["dec", rp, "-"], timeout=30)
    if common.classify(rd)[0] != "ok" or rd["stdout"] != fq:
        serious.append(("rebuilt_dec", "silent_corruption", "rebuilt structured container decode mismatch"))
    else:
        counts["rebuilt"] = "ok"

    muts = []
    for lbl, fl in (("flags_bit4", 0x15), ("flags_bit5", 0x25), ("flags_two", 0x07),
                    ("flags_none", 0x01), ("flags_zero", 0x00)):
        b_ = bytearray(payload)
        b_[flags_off] = fl
        muts.append((lbl, wrap(bytes(b_)), "fastq header"))
    for lbl, rel, nd in (("hdr_nreads", 1, "fastq header"), ("hdr_nkeys", 3, "fastq header"),
                         ("hdr_keylen", 4, "Truncated")):
        b_ = bytearray(payload)
        b_[flags_off + rel] ^= 0x01
        muts.append((lbl, wrap(bytes(b_)), nd))
    muts += [
        ("trunc_hdr", wrap(payload[:flags_off + 4]), "fastq"),
        ("trunc_half", wrap(payload[:len(payload) // 2]), "fastq"),
        ("trunc_last1", wrap(payload[:-1]), "fastq"),
        ("trailing", wrap(payload + b"\x00"), "fastq"),
    ]
    b_ = bytearray(payload)
    b_[4] = 2
    muts.append(("ver2", wrap(bytes(b_)), "fastq-nn"))
    b_ = bytearray(payload)
    b_[4] = 9
    muts.append(("ver9", wrap(bytes(b_)), "BadVersion"))
    for lbl, data, needle in muts:
        check_mut(lbl, data, fq, needle=needle)

    mid = 16 + 40 + 100
    cont_cases = [
        ("c_corrupt_hdr", cont[:1] + bytes([cont[1] ^ 0xFF]) + cont[2:]),
        ("c_corrupt_blkhdr", cont[:16] + bytes([cont[16] ^ 0xFF]) + cont[17:]),
        ("c_corrupt_payload", cont[:mid] + bytes([cont[mid] ^ 0x5A]) + cont[mid + 1:]),
        ("c_trunc_10", cont[:10]),
        ("c_trunc_half", cont[:len(cont) // 2]),
        ("c_trunc_last1", cont[:-1]),
        ("c_append_1", cont + b"\x00"),
    ]
    for lbl, data in cont_cases:
        check_mut(lbl, data, fq)

    hl = []
    for i in range(4):
        if i % 2 == 0:
            hdr = "%s runid=r%d read=%d" % (uuid4(i), i, i)
        else:
            hdr = "%s ch=%d start_time=2020-01-01T00:00:00Z" % (uuid4(i), 10 + i)
        hl += ["@" + hdr, seq, "+", qual]
    hfq = ("\n".join(hl) + "\n").encode()
    hfq_p = os.path.join(wd, "het.fastq")
    common.write_file(hfq_p, hfq)
    hout = os.path.join(wd, "het.fqz")
    r = cli.run(["enc", "--codec", "fastq-nn", "--threads", "1", hfq_p, hout], timeout=60)
    v, d = common.classify(r)
    if v != "ok" or not os.path.exists(hout):
        serious.append(("rawzstd_enc", "wrong_roundtrip", d))
    else:
        hcont = common.read_file(hout)
        hpc = ref.parse_container(hcont)
        hpay = hpc["blocks"][0]["comp"]
        hoff = 5
        for _ in range(7):
            _, hoff = _wave15d_varint(hpay, hoff)
        counts["rawzstd_flags"] = hpay[hoff]
        counts["rawzstd_bytes"] = len(hcont)
        if hpay[:4] != b"FQZ9" or counts["rawzstd_flags"] != 9:
            serious.append(("rawzstd_flags", "spec_mismatch",
                            "expected FQZ9 flags 9 (all-plus+raw-zstd), got %d" % counts["rawzstd_flags"]))
        rd = cli.run(["dec", hout, "-"], timeout=30)
        vd, dd = common.classify(rd)
        counts["rawzstd_dec"] = vd
        if vd != "ok" or rd["stdout"] != hfq:
            serious.append(("rawzstd_dec", "silent_corruption", dd or "decoded bytes differ"))
        rv = cli.run(["verify", hout], timeout=30)
        if common.classify(rv)[0] != "ok" or b"ok: true" not in rv["stdout"]:
            serious.append(("rawzstd_verify", "wrong_roundtrip", "verify failed"))
        hrp = os.path.join(wd, "het_rebuilt.ontz")
        common.write_file(hrp, wrap(hpay))
        rd = cli.run(["dec", hrp, "-"], timeout=30)
        if common.classify(rd)[0] != "ok" or rd["stdout"] != hfq:
            serious.append(("het_rebuilt_dec", "silent_corruption", "rebuilt raw-zstd container decode mismatch"))
        hmuts = []
        for lbl, fl in (("het_flags_structured", 5), ("het_flags_two", 11), ("het_flags_none", 1)):
            b_ = bytearray(hpay)
            b_[hoff] = fl
            hmuts.append((lbl, wrap(bytes(b_)), "fastq header"))
        hmuts += [
            ("het_trunc_half", wrap(hpay[:len(hpay) // 2]), "fastq"),
            ("het_trailing", wrap(hpay + b"\x00"), "fastq"),
            ("het_corrupt_raw", wrap(hpay[:hoff + 10] + bytes([hpay[hoff + 10] ^ 0xFF]) + hpay[hoff + 11:]), "fastq header"),
        ]
        for lbl, data, needle in hmuts:
            check_mut(lbl, data, hfq, needle=needle)

    nu_p = os.path.join(wd, "nonuuid.fastq")
    common.write_file(nu_p, ("@r1\n" + seq + "\n+\n" + qual + "\n").encode())
    nu_out = os.path.join(wd, "nonuuid.fqz")
    if os.path.exists(nu_out):
        os.remove(nu_out)
    r = cli.run(["enc", "--codec", "fastq-nn", "--threads", "1", nu_p, nu_out], timeout=30)
    v, d = common.classify(r)
    err = (r["stderr"] + r["stdout"]).decode("utf-8", "replace")
    counts["non_uuid_enc"] = v
    if v in ("timeout", "trap", "crash") or v == "ok" or "fastq-nn header" not in err or os.path.exists(nu_out):
        serious.append(("non_uuid_enc", v if v != "ok" else "unexpected_accept", err[:160]))

    import random
    rng = random.Random(15)
    ref_seq = "".join(rng.choice("ACGT") for _ in range(120))
    ref_p = os.path.join(wd, "v3ref.fa")
    common.write_file(ref_p, (">chrA\n" + ref_seq + "\n").encode())
    v3l = []
    pafl = []
    for i in range(64):
        u = uuid4(i)
        v3l += ["@%s runid=run1 read=%d ch=10" % (u, i), ref_seq[:60], "+", qual]
        pafl.append("%s\t60\t0\t60\t+\tchrA\t120\t0\t60\t60\t60\t60\tcs:Z::60\ttp:A:P" % u)
    fq3 = ("\n".join(v3l) + "\n").encode()
    fq3_p = os.path.join(wd, "v3.fastq")
    paf_p = os.path.join(wd, "v3.paf")
    common.write_file(fq3_p, fq3)
    common.write_file(paf_p, ("\n".join(pafl) + "\n").encode())
    v3out = os.path.join(wd, "v3.fqz")
    r = cli.run(["enc", "--codec", "fastq-nn", "--ref", ref_p, "--paf", paf_p,
                 "--threads", "1", fq3_p, v3out], timeout=60)
    v, d = common.classify(r)
    if v != "ok" or not os.path.exists(v3out):
        serious.append(("v3_enc", "wrong_roundtrip", d))
    else:
        v3cont = common.read_file(v3out)
        v3pc = ref.parse_container(v3cont)
        v3pay = v3pc["blocks"][0]["comp"]
        pos = 5
        for _ in range(8):
            _, pos = _wave15d_varint(v3pay, pos)
        ok_order = v3pay[pos]
        hmode = v3pay[pos + 1]
        p2 = pos + 2
        v3flags = None
        hdr_off = None
        if v3pay[:4] == b"FQZ9" and v3pay[4] == 3 and v3pay[p2:p2 + 4] == b"FRF1":
            p2 += 4 + 32
            nc, = struct.unpack_from("<I", v3pay, p2)
            p2 += 4
            for _ in range(nc):
                nl, = struct.unpack_from("<I", v3pay, p2)
                p2 += 4 + nl + 8
            if p2 < len(v3pay):
                hdr_off = p2
                v3flags = v3pay[hdr_off]
        counts["v3_flags"] = v3flags
        counts["v3_header_mode"] = hmode
        if v3pay[:4] != b"FQZ9" or v3pay[4] != 3 or ok_order != 12 or hmode != 0 or v3flags != 5:
            serious.append(("v3_flags", "spec_mismatch",
                            "expected v3 mode 0 structured header flags 5, got ver=%r ok=%r hmode=%r flags=%r"
                            % (v3pay[:5], ok_order, hmode, v3flags)))
        rd = cli.run(["dec", "--ref", ref_p, v3out, "-"], timeout=60)
        vd, dd = common.classify(rd)
        counts["v3_dec"] = vd
        if vd != "ok" or rd["stdout"] != fq3:
            serious.append(("v3_dec", "silent_corruption", dd or "decoded bytes differ"))
        rv = cli.run(["verify", "--ref", ref_p, v3out], timeout=60)
        if common.classify(rv)[0] != "ok" or b"ok: true" not in rv["stdout"]:
            serious.append(("v3_verify", "wrong_roundtrip", "verify --ref failed"))
        v3muts = []
        if hdr_off is not None:
            for lbl, fl in (("v3_flags_two", 0x07), ("v3_flags_bit4", 0x15)):
                b_ = bytearray(v3pay)
                b_[hdr_off] = fl
                v3muts.append((lbl, wrap(bytes(b_)), "fastq header"))
            b_ = bytearray(v3pay)
            b_[hdr_off + 1] ^= 0x01
            v3muts.append(("v3_hdr_nreads", wrap(bytes(b_)), "fastq header"))
        b_ = bytearray(v3pay)
        b_[pos + 1] = 2
        v3muts.append(("v3_hmode2", wrap(bytes(b_)), "fastq-nn"))
        b_ = bytearray(v3pay)
        b_[4] = 9
        v3muts.append(("v3_ver9", wrap(bytes(b_)), "BadVersion"))
        v3muts += [
            ("v3_trunc_half", wrap(v3pay[:len(v3pay) // 2]), "Truncated"),
            ("v3_trailing", wrap(v3pay + b"\x00"), "fastq"),
        ]
        for lbl, data, needle in v3muts:
            check_mut(lbl, data, fq3, args=("--ref", ref_p), needle=needle)

    old_bin = os.environ.get("ONTZIP_OLD_BIN", "")
    if old_bin and os.path.exists(old_bin):
        def old_run(args, timeout=60):
            return common.run_cmd([old_bin] + list(args), timeout=timeout)

        def old_reject(label, args, out_path=None):
            if out_path and os.path.exists(out_path):
                os.remove(out_path)
            ro = old_run(args)
            vo, do = common.classify(ro)
            err = (ro["stderr"] + ro["stdout"]).decode("utf-8", "replace")
            if vo in ("timeout", "trap", "crash"):
                serious.append((label, vo, do))
            elif vo == "ok":
                serious.append((label, "unexpected_accept", "old binary accepted new format"))
            elif out_path and os.path.exists(out_path):
                serious.append((label, "wrong_roundtrip", "old binary left output"))
            else:
                counts[label] = "clean_fail"
            return ro, err

        out_o = os.path.join(wd, "old_struct.out")
        ro, err = old_reject("old_structured_dec", ["dec", out_p, out_o], out_o)
        if "fastq" not in err:
            serious.append(("old_structured_dec", "wrong_error", err[:140]))
        out_h = os.path.join(wd, "old_het.out")
        ro, err = old_reject("old_rawzstd_dec", ["dec", hout, out_h], out_h)
        if "fastq" not in err:
            serious.append(("old_rawzstd_dec", "wrong_error", err[:140]))
        rv_o = old_run(["verify", out_p])
        counts["old_structured_verify"] = common.classify(rv_o)[0]
        if rv_o["rc"] == 0 or b"ok: true" in rv_o["stdout"]:
            serious.append(("old_structured_verify", "unexpected_accept", "old verify accepted structured container"))
        if v3out and os.path.exists(v3out):
            out_v = os.path.join(wd, "old_v3.out")
            ro, err = old_reject("old_v3_dec", ["dec", "--ref", ref_p, v3out, out_v], out_v)
            if "fastq" not in err:
                serious.append(("old_v3_dec", "wrong_error", err[:140]))
            rv_o = old_run(["verify", "--ref", ref_p, v3out])
            counts["old_v3_verify"] = common.classify(rv_o)[0]
            if rv_o["rc"] == 0 or b"ok: true" in rv_o["stdout"]:
                serious.append(("old_v3_verify", "unexpected_accept", "old verify accepted v3 structured"))
        old_syn = os.path.join(wd, "old_syn.fqz")
        if os.path.exists(old_syn):
            os.remove(old_syn)
        ro = old_run(["enc", "--codec", "fastq-nn", "--threads", "1", fq_p, old_syn])
        vo, do = common.classify(ro)
        counts["old_syn_enc"] = vo
        if vo != "ok" or not os.path.exists(old_syn):
            serious.append(("old_syn_enc", "wrong_roundtrip", do))
        else:
            opay = ref.parse_container(common.read_file(old_syn))["blocks"][0]["comp"]
            ooff = 5
            for _ in range(7):
                _, ooff = _wave15d_varint(opay, ooff)
            counts["old_syn_flags"] = opay[ooff]
            if (opay[ooff] & 0x06) != 0x02:
                serious.append(("old_syn_flags", "spec_mismatch",
                                "old FQZ10 container not tokenized: flags %d" % opay[ooff]))
            rn = cli.run(["dec", old_syn, "-"], timeout=60)
            vn, dn = common.classify(rn)
            counts["new_dec_old_syn"] = vn
            if vn != "ok" or rn["stdout"] != fq:
                serious.append(("new_dec_old_syn", "silent_corruption", dn or "new reader failed old tokenized container"))
        old_v3 = os.path.join(wd, "old_v3.fqz")
        if os.path.exists(old_v3):
            os.remove(old_v3)
        ro = old_run(["enc", "--codec", "fastq-nn", "--ref", ref_p, "--paf", paf_p,
                      "--threads", "1", fq3_p, old_v3])
        vo, do = common.classify(ro)
        counts["old_v3_enc"] = vo
        if vo != "ok" or not os.path.exists(old_v3):
            serious.append(("old_v3_enc", "wrong_roundtrip", do))
        else:
            rn = cli.run(["dec", "--ref", ref_p, old_v3, "-"], timeout=60)
            vn, dn = common.classify(rn)
            counts["new_dec_old_v3"] = vn
            if vn != "ok" or rn["stdout"] != fq3:
                serious.append(("new_dec_old_v3", "silent_corruption", dn or "new reader failed old v3 container"))
    else:
        counts["old_bin"] = "not-set"

    status = "pass" if not serious else "fail"
    detail = " ".join("%s=%s" % (k, v) for k, v in sorted(counts.items()) if not isinstance(v, list))
    for tag, kind, d_ in serious:
        sink.add("platform", name, tag, kind, d_)
    sink.add("platform", name, "suite", "ok" if not serious else serious[0][1], detail)
    return dict(feature=name, status=status, counts=counts, detail=detail, serious=serious)


def probe_wave15_blow5_meta_v4(cli, tmpdir, sink):
    """Wave 15D structured BLOW5 metadata (B5Z2/B5Z3 inner version 4): structured
    encode/decode, v2 fallback byte-identity, crafted metadata/version mutations,
    container corruption/truncation, old-binary rejection and old-container decode."""
    import struct
    name = "blow5_meta_v4"
    serious = []
    counts = {}
    wd = os.path.join(tmpdir, "blow5v4")
    os.makedirs(wd, exist_ok=True)

    def lcg(s):
        return (s * 6364136223846793005 + 1442695040888963407) & ((1 << 64) - 1)

    def uuid4(seed):
        b = bytearray(16)
        s = seed
        for i in range(16):
            s = lcg(s)
            b[i] = (s >> 32) & 255
        b[6] = (b[6] & 0x0f) | (4 << 4)
        b[8] = (b[8] & 0x3f) | (2 << 6)
        h = b.hex()
        return "%s-%s-%s-%s-%s" % (h[0:8], h[8:12], h[12:16], h[16:20], h[20:32])

    def make_blow5(records, vary_rg=False, non_uuid=False, bad_ch=False, seed=7):
        out = bytearray(b"BLOW5\x01\x00\x02" + b"\x00" * 56 + struct.pack("<I", 0))
        for r in range(records):
            rid = "zzzzzzzz-zzzz-zzzz-zzzz-zzzzzzzzzzzz" if non_uuid else uuid4(seed + r * 17)
            rg = (r % 2) if vary_rg else 0
            ch = ("0" + str(1 + (r % 400))) if bad_ch else str(1 + (r % 400))
            er = (2, 3, 5, 6)[r % 4]
            ns = 100 + (r % 50)
            rec = bytearray()
            rec += struct.pack("<H", 36) + rid.encode() + struct.pack("<I", rg)
            rec += struct.pack("<dddd", 2.0, -256.0 + (r % 97) * 0.01, 4.0, 4000.0)
            rec += struct.pack("<Q", ns)
            for s in range(ns):
                v = (r - 2000) if s == 0 else (s * 3 - 50 + (r % 7))
                u = (65536 + v) if v < 0 else v
                rec += struct.pack("<H", u & 0xffff)
            rec += struct.pack("<B", er) + struct.pack("<Q", len(ch)) + ch.encode()
            rec += struct.pack("<d", 100.0 + ((r * 13) % 1000) * 0.001)
            rec += struct.pack("<I", 1 + r * 3) + struct.pack("<B", 1 + (r % 4)) + struct.pack("<Q", 1000000000 + r * 7)
            out += struct.pack("<Q", len(rec)) + rec
        out += b"5WOLB"
        return bytes(out)

    def wrap_inner(inner, codec=9):
        return ref.make_container([(inner, inner, 0)], codec=codec, flags=ref.FLAG_INDEX, block_size=8388608)

    def fix_hcrc(b):
        b = bytearray(b)
        struct.pack_into("<I", b, 76, ref.crc32c(bytes(b[:76])))
        return bytes(b)

    def inner_from_container(cont):
        pc = ref.parse_container(cont)
        return b"".join(b_["comp"] for b_ in pc["blocks"])

    def inner_info(b):
        return dict(magic=b[:4], ver=b[4], flags=b[5], recm=b[6], sigm=b[7],
                    hdr_len=struct.unpack_from("<Q", b, 16)[0],
                    hdr_comp=struct.unpack_from("<Q", b, 24)[0],
                    n_records=struct.unpack_from("<I", b, 32)[0],
                    meta_raw=struct.unpack_from("<Q", b, 40)[0],
                    meta_comp=struct.unpack_from("<Q", b, 48)[0],
                    model_len=struct.unpack_from("<I", b, 72)[0])

    def check_mut(label, data, want, needle=""):
        counts["crafted"] = counts.get("crafted", 0) + 1
        p = os.path.join(wd, "mut_%s.ontz" % label)
        common.write_file(p, data)
        out_m = os.path.join(wd, "mut_%s.out" % label)
        if os.path.exists(out_m):
            os.remove(out_m)
        rd_ = cli.run(["dec", p, out_m], timeout=30)
        v_, d_ = common.classify(rd_)
        if v_ in ("timeout", "trap", "crash"):
            serious.append((label + ":dec", v_, d_))
        elif v_ == "ok":
            if os.path.exists(out_m) and common.read_file(out_m) == want:
                counts["accepted_valid"] = counts.get("accepted_valid", 0) + 1
            else:
                serious.append((label + ":dec", "silent_corruption", "accepted mutation with wrong output"))
        else:
            err = (rd_["stderr"] + rd_["stdout"]).decode("utf-8", "replace")
            if needle and needle not in err:
                serious.append((label + ":dec", "wrong_error", err[:160]))
            elif os.path.exists(out_m):
                serious.append((label + ":dec", "wrong_roundtrip", "output left after failed dec"))
            else:
                counts["clean_fail"] = counts.get("clean_fail", 0) + 1
        rv_ = cli.run(["verify", p], timeout=30)
        vv_, dv_ = common.classify(rv_)
        if vv_ in ("timeout", "trap", "crash"):
            serious.append((label + ":verify", vv_, dv_))
        elif vv_ == "ok":
            serious.append((label + ":verify", "unexpected_accept", "verify rc 0 on invalid mutation"))

    data = make_blow5(300)
    bp = os.path.join(wd, "schema.blow5")
    common.write_file(bp, data)
    op = os.path.join(wd, "schema.ontz")
    r = cli.run(["enc", "--codec", "blow5", "--threads", "1", bp, op], timeout=60)
    v, d = common.classify(r)
    if v != "ok" or not os.path.exists(op):
        sink.add("platform", name, "enc", "wrong_roundtrip", d)
        sink.add("platform", name, "suite", "wrong_roundtrip", d)
        return dict(feature=name, status="fail", detail=d)
    cont = common.read_file(op)
    inner = inner_from_container(cont)
    ii = inner_info(inner)
    mo = 80 + ii["model_len"] + ii["hdr_comp"]
    mc = ii["meta_comp"]
    counts["structured_bytes"] = len(cont)
    counts["meta_raw"] = ii["meta_raw"]
    counts["meta_comp"] = mc
    counts["fmt"] = inner[mo] if mo < len(inner) else None
    if ii["magic"] != b"B5Z2" or ii["ver"] != 4 or counts["fmt"] != 1 or mc >= ii["meta_raw"]:
        serious.append(("structured_header", "spec_mismatch",
                        "expected B5Z2 v4 structured meta fmt 1 < raw, got %r v%d fmt=%r %d/%d"
                        % (ii["magic"], ii["ver"], counts["fmt"], mc, ii["meta_raw"])))
    rd = cli.run(["dec", op, "-"], timeout=60)
    vd, dd = common.classify(rd)
    counts["structured_dec"] = vd
    if vd != "ok" or rd["stdout"] != data:
        serious.append(("structured_dec", "silent_corruption", dd or "decoded bytes differ"))
    rv = cli.run(["verify", op], timeout=60)
    if common.classify(rv)[0] != "ok" or b"ok: true" not in rv["stdout"]:
        serious.append(("structured_verify", "wrong_roundtrip", "verify failed"))
    rp = os.path.join(wd, "rebuilt.ontz")
    common.write_file(rp, wrap_inner(inner))
    rd = cli.run(["dec", rp, "-"], timeout=30)
    if common.classify(rd)[0] != "ok" or rd["stdout"] != data:
        serious.append(("rebuilt_dec", "silent_corruption", "rebuilt v4 container decode mismatch"))
    else:
        counts["rebuilt"] = "ok"

    model_p = os.path.join(common.ROOT, "models", "model_uhr_fast64.sfm")
    b3_p = os.path.join(wd, "schema_b5z3.ontz")
    b3_inner = None
    b3_ii = None
    b3_mo = None
    if not os.path.exists(model_p):
        serious.append(("b5z3_model", "wrong_roundtrip", "model missing: " + model_p))
    else:
        r = cli.run(["enc", "--codec", "blow5-sf", "--model", model_p, "--sf-lr", "0.003",
                     "--sf-bias-mode", "15", "--threads", "1", bp, b3_p], timeout=120)
        v, d = common.classify(r)
        if v != "ok" or not os.path.exists(b3_p):
            serious.append(("b5z3_enc", "wrong_roundtrip", d))
        else:
            b3_cont = common.read_file(b3_p)
            b3_inner = inner_from_container(b3_cont)
            b3_ii = inner_info(b3_inner)
            b3_mo = 80 + b3_ii["model_len"] + b3_ii["hdr_comp"]
            counts["b5z3_bytes"] = len(b3_cont)
            counts["b5z3_fmt"] = b3_inner[b3_mo] if b3_mo < len(b3_inner) else None
            if b3_ii["magic"] != b"B5Z3" or b3_ii["ver"] != 4 or counts["b5z3_fmt"] != 1:
                serious.append(("b5z3_header", "spec_mismatch",
                                "expected B5Z3 v4 structured meta fmt 1, got %r v%d fmt=%r"
                                % (b3_ii["magic"], b3_ii["ver"], counts["b5z3_fmt"])))
            rd = cli.run(["dec", b3_p, "-"], timeout=120)
            vd, dd = common.classify(rd)
            counts["b5z3_dec"] = vd
            if vd != "ok" or rd["stdout"] != data:
                serious.append(("b5z3_dec", "silent_corruption", dd or "decoded bytes differ"))
            rv = cli.run(["verify", b3_p], timeout=120)
            if common.classify(rv)[0] != "ok" or b"ok: true" not in rv["stdout"]:
                serious.append(("b5z3_verify", "wrong_roundtrip", "verify failed"))

    def mut_inner(ver=None, xor=None, at=None, meta_cut=None, meta_append=b"",
                  meta_raw_delta=0, meta_comp_delta=0, hcrc_bad=False, flags_xor=None,
                  recm_xor=None, sigm_xor=None, nrec_xor=None, hdrlen_xor=None):
        b = bytearray(inner)
        if ver is not None:
            b[4] = ver
        if xor is not None:
            b[at] ^= xor
        if flags_xor:
            b[5] ^= flags_xor
        if recm_xor:
            b[6] ^= recm_xor
        if sigm_xor:
            b[7] ^= sigm_xor
        if hdrlen_xor:
            struct.pack_into("<Q", b, 16, ii["hdr_len"] ^ hdrlen_xor)
        if nrec_xor:
            struct.pack_into("<I", b, 32, ii["n_records"] ^ nrec_xor)
        if meta_raw_delta:
            struct.pack_into("<Q", b, 40, ii["meta_raw"] + meta_raw_delta)
        if meta_comp_delta:
            struct.pack_into("<Q", b, 48, ii["meta_comp"] + meta_comp_delta)
        if meta_cut is not None:
            b = bytearray(bytes(b[:mo + meta_cut]) + bytes(b[mo + mc:]))
            struct.pack_into("<Q", b, 48, meta_cut)
        elif meta_append:
            b = bytearray(bytes(b[:mo + mc]) + meta_append + bytes(b[mo + mc:]))
            struct.pack_into("<Q", b, 48, mc + len(meta_append))
        if hcrc_bad:
            struct.pack_into("<I", b, 76, 0)
        else:
            struct.pack_into("<I", b, 76, ref.crc32c(bytes(b[:76])))
        return bytes(b)

    muts = [
        ("b5_ver5", wrap_inner(mut_inner(ver=5)), "bad version"),
        ("b5_ver1", wrap_inner(mut_inner(ver=1)), "bad version"),
        ("b5_ver2", wrap_inner(mut_inner(ver=2)), "Unknown frame descriptor"),
        ("b5_fmt2", wrap_inner(mut_inner(xor=0x03, at=mo)), ""),
        ("b5_corrupt_meta", wrap_inner(mut_inner(xor=0x55, at=mo + mc // 2)), ""),
        ("b5_meta_trunc", wrap_inner(mut_inner(meta_cut=mc - 3)), "bad slow5 metadata"),
        ("b5_meta_append", wrap_inner(mut_inner(meta_append=b"\x00")), "bad slow5 metadata"),
        ("b5_meta_raw_plus", wrap_inner(mut_inner(meta_raw_delta=100)), "bad slow5 metadata"),
        ("b5_meta_comp_minus", wrap_inner(mut_inner(meta_comp_delta=-5)), "bad slow5 metadata"),
        ("b5_hcrc_bad", wrap_inner(mut_inner(hcrc_bad=True)), "header crc mismatch"),
        ("b5_flags_xor", wrap_inner(mut_inner(flags_xor=1)), "output size mismatch"),
        ("b5_recm_xor", wrap_inner(mut_inner(recm_xor=1)), "output size mismatch"),
        ("b5_sigm_xor", wrap_inner(mut_inner(sigm_xor=1)), "output size mismatch"),
        ("b5_nrec_xor", wrap_inner(mut_inner(nrec_xor=1)), "meta overrun"),
        ("b5_hdrlen_xor", wrap_inner(mut_inner(hdrlen_xor=1)), "zstd length mismatch"),
    ]
    if b3_inner is not None:
        def mut3(ver=None, xor=None, at=None, meta_cut=None):
            b = bytearray(b3_inner)
            if ver is not None:
                b[4] = ver
            if xor is not None:
                b[at] ^= xor
            mc3 = b3_ii["meta_comp"]
            if meta_cut is not None:
                b = bytearray(bytes(b[:b3_mo + meta_cut]) + bytes(b[b3_mo + mc3:]))
                struct.pack_into("<Q", b, 48, meta_cut)
            return wrap_inner(fix_hcrc(bytes(b)))
        muts += [
            ("b5z3_ver5", mut3(ver=5), "bad version"),
            ("b5z3_ver3", mut3(ver=3), "Unknown frame descriptor"),
            ("b5z3_fmt2", mut3(xor=0x03, at=b3_mo), ""),
            ("b5z3_meta_trunc", mut3(meta_cut=b3_ii["meta_comp"] - 3), "bad slow5 metadata"),
        ]

    fallbacks = {"vary_rg": dict(vary_rg=True), "non_uuid": dict(non_uuid=True),
                 "bad_ch": dict(bad_ch=True), "tiny": dict(records=2)}
    old_bin = os.environ.get("ONTZIP_OLD_BIN", "")
    old_ok = bool(old_bin and os.path.exists(old_bin))

    def old_run(args, timeout=60):
        return common.run_cmd([old_bin] + list(args), timeout=timeout)

    fb_ok = 0
    fb_same = 0
    fb_containers = {}
    for lbl, kw in fallbacks.items():
        kw = dict(kw)
        recs = kw.pop("records", 300)
        fdata = make_blow5(recs, **kw)
        fbp = os.path.join(wd, "fb_%s.blow5" % lbl)
        common.write_file(fbp, fdata)
        fop = os.path.join(wd, "fb_%s.ontz" % lbl)
        r = cli.run(["enc", "--codec", "blow5", "--threads", "1", fbp, fop], timeout=60)
        v, d = common.classify(r)
        if v != "ok" or not os.path.exists(fop):
            serious.append(("fallback_%s_enc" % lbl, "wrong_roundtrip", d))
            continue
        ic = common.read_file(fop)
        fb_containers[lbl] = ic
        fii = inner_info(inner_from_container(ic))
        if fii["magic"] != b"B5Z2" or fii["ver"] != 2:
            serious.append(("fallback_%s_ver" % lbl, "spec_mismatch",
                            "expected B5Z2 v2 fallback, got %r v%d" % (fii["magic"], fii["ver"])))
        rd = cli.run(["dec", fop, "-"], timeout=60)
        if common.classify(rd)[0] != "ok" or rd["stdout"] != fdata:
            serious.append(("fallback_%s_dec" % lbl, "silent_corruption", "fallback decode mismatch"))
        else:
            fb_ok += 1
        if old_ok:
            oo = os.path.join(wd, "fb_%s_old.ontz" % lbl)
            if os.path.exists(oo):
                os.remove(oo)
            ro = old_run(["enc", "--codec", "blow5", "--threads", "1", fbp, oo])
            if common.classify(ro)[0] != "ok" or not os.path.exists(oo):
                serious.append(("fallback_%s_old_enc" % lbl, "wrong_roundtrip", "old binary enc failed"))
            else:
                od = common.read_file(oo)
                if od == ic:
                    fb_same += 1
                else:
                    serious.append(("fallback_%s_identity" % lbl, "spec_mismatch",
                                    "fallback container differs from old binary (%d vs %d bytes)" % (len(ic), len(od))))
                rn = cli.run(["dec", oo, "-"], timeout=60)
                if common.classify(rn)[0] != "ok" or rn["stdout"] != fdata:
                    serious.append(("fallback_%s_new_dec_old" % lbl, "silent_corruption", "new reader failed old v2 container"))
                out_o = os.path.join(wd, "fb_%s_oldout" % lbl)
                if os.path.exists(out_o):
                    os.remove(out_o)
                ro2 = old_run(["dec", fop, out_o])
                if common.classify(ro2)[0] != "ok" or not os.path.exists(out_o) or common.read_file(out_o) != fdata:
                    serious.append(("fallback_%s_old_dec_new" % lbl, "wrong_roundtrip", "old binary failed fallback v2 container"))
    counts["fallback_ok"] = fb_ok
    counts["fallback_identical"] = fb_same
    if "vary_rg" in fb_containers:
        fb_in = inner_from_container(fb_containers["vary_rg"])
        b = bytearray(fb_in)
        b[4] = 4
        muts.append(("b5_v2_as_v4", wrap_inner(fix_hcrc(bytes(b))), "bad slow5 metadata"))

    mid = 16 + 40 + 100
    cont_cases = [
        ("c_corrupt_hdr", cont[:1] + bytes([cont[1] ^ 0xFF]) + cont[2:]),
        ("c_corrupt_blkhdr", cont[:16] + bytes([cont[16] ^ 0xFF]) + cont[17:]),
        ("c_corrupt_payload", cont[:mid] + bytes([cont[mid] ^ 0x5A]) + cont[mid + 1:]),
        ("c_trunc_10", cont[:10]),
        ("c_trunc_half", cont[:len(cont) // 2]),
        ("c_trunc_last1", cont[:-1]),
        ("c_append_1", cont + b"\x00"),
    ]
    for lbl, data_, needle in muts:
        check_mut(lbl, data_, data, needle=needle)
    for lbl, data_ in cont_cases:
        check_mut(lbl, data_, data)

    if old_ok:
        out_o = os.path.join(wd, "old_v4.out")
        if os.path.exists(out_o):
            os.remove(out_o)
        ro = old_run(["dec", op, out_o])
        vo, do = common.classify(ro)
        err = (ro["stderr"] + ro["stdout"]).decode("utf-8", "replace")
        counts["old_v4_dec"] = vo
        if vo in ("timeout", "trap", "crash"):
            serious.append(("old_v4_dec", vo, do))
        elif vo == "ok" or os.path.exists(out_o):
            serious.append(("old_v4_dec", "unexpected_accept", "old binary accepted B5Z2 v4 or left output"))
        elif "frame descriptor" not in err:
            serious.append(("old_v4_dec", "wrong_error", err[:140]))
        rv_o = old_run(["verify", op])
        counts["old_v4_verify"] = common.classify(rv_o)[0]
        if rv_o["rc"] == 0 or b"ok: true" in rv_o["stdout"]:
            serious.append(("old_v4_verify", "unexpected_accept", "old verify accepted B5Z2 v4"))
        if b3_p and os.path.exists(b3_p):
            out_b3 = os.path.join(wd, "old_b5z3.out")
            if os.path.exists(out_b3):
                os.remove(out_b3)
            ro = old_run(["dec", b3_p, out_b3])
            vo, do = common.classify(ro)
            err = (ro["stderr"] + ro["stdout"]).decode("utf-8", "replace")
            counts["old_b5z3_dec"] = vo
            if vo in ("timeout", "trap", "crash"):
                serious.append(("old_b5z3_dec", vo, do))
            elif vo == "ok" or os.path.exists(out_b3):
                serious.append(("old_b5z3_dec", "unexpected_accept", "old binary accepted B5Z3 v4 or left output"))
            elif "frame descriptor" not in err:
                serious.append(("old_b5z3_dec", "wrong_error", err[:140]))
            rv_o = old_run(["verify", b3_p])
            counts["old_b5z3_verify"] = common.classify(rv_o)[0]
            if rv_o["rc"] == 0 or b"ok: true" in rv_o["stdout"]:
                serious.append(("old_b5z3_verify", "unexpected_accept", "old verify accepted B5Z3 v4"))
        old_schema = os.path.join(wd, "old_schema.ontz")
        if os.path.exists(old_schema):
            os.remove(old_schema)
        ro = old_run(["enc", "--codec", "blow5", "--threads", "1", bp, old_schema])
        vo, do = common.classify(ro)
        counts["old_schema_enc"] = vo
        if vo != "ok" or not os.path.exists(old_schema):
            serious.append(("old_schema_enc", "wrong_roundtrip", do))
        else:
            osi = inner_info(inner_from_container(common.read_file(old_schema)))
            counts["old_schema_ver"] = osi["ver"]
            if osi["magic"] != b"B5Z2" or osi["ver"] != 2:
                serious.append(("old_schema_ver", "spec_mismatch",
                                "expected old B5Z2 v2 container, got %r v%d" % (osi["magic"], osi["ver"])))
            rn = cli.run(["dec", old_schema, "-"], timeout=60)
            vn, dn = common.classify(rn)
            counts["new_dec_old_schema"] = vn
            if vn != "ok" or rn["stdout"] != data:
                serious.append(("new_dec_old_schema", "silent_corruption", dn or "new reader failed old B5Z2 v2 container"))
    else:
        counts["old_bin"] = "not-set"

    status = "pass" if not serious else "fail"
    detail = " ".join("%s=%s" % (k, v) for k, v in sorted(counts.items()) if not isinstance(v, list))
    for tag, kind, d_ in serious:
        sink.add("platform", name, tag, kind, d_)
    sink.add("platform", name, "suite", "ok" if not serious else serious[0][1], detail)
    return dict(feature=name, status=status, counts=counts, detail=detail, serious=serious)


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
        v2_names = {"oidx_v2", "get_region", "get_record", "get_read", "streaming_recover",
                    "bam2sam", "bench_stream", "pqt0_routing", "table_stream",
                    "signal_sf_verify", "signal_sf_pod5_stdin"}
        for feat in reg.get("platform_features", []):
            name = feat["name"]
            if name in ("info_json", "profile") or name in v2_names:
                continue
            results.append(probe_subcommand(cli, name, raw, good_path, bad_path, tmpdir, sink))
        results += probe_platform_v2(cli, raw, good_path, tmpdir, sink)
        results += probe_random_access(cli, tmpdir, sink)
        results += probe_sf_v3(cli, tmpdir, sink)
        results += probe_legacy_decode(cli, sink)
        results += probe_existing(cli, raw, good_path, bad_path, tmpdir, sink)
        results.append(probe_ontc_cram_recipe(cli, tmpdir, sink))
        results.append(probe_bamz6_mm6(cli, tmpdir, sink))
        results.append(probe_wave10_ontc_range(cli, tmpdir, sink))
        results.append(probe_wave10_bamz_ra(cli, tmpdir, sink))
        results.append(probe_wave12_ontc_dna_cm(cli, tmpdir, sink))
        results.append(probe_wave12_vcf4_sides(cli, tmpdir, sink))
        results.append(probe_wave11_bam_range(cli, tmpdir, sink))
        results.append(probe_wave14_fqz10_sme(cli, tmpdir, sink))
        results.append(probe_wave14_bamz6_default(cli, tmpdir, sink))
        results.append(probe_wave15_fqz9_v3_paf(cli, tmpdir, sink))
        results.append(probe_wave15_ontc_dna_cm2(cli, tmpdir, sink))
        results.append(probe_wave15_fqz10_structured(cli, tmpdir, sink))
        results.append(probe_wave15_blow5_meta_v4(cli, tmpdir, sink))
    finally:
        common.cleanup(tmpdir)
    out = dict(bin=args.bin, summary=sink.summary(), results=results)
    common.write_json(args.out, out)
    print("summary:", json.dumps(sink.summary(), sort_keys=True))
    print("wrote", args.out)
    return 1 if sink.serious() else 0


if __name__ == "__main__":
    sys.exit(main())
