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
                ok = j.get("version") == 2 and j.get("format") == "bam" and j.get("n_records") == 4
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
            ok = j.get("version") == 2 and j.get("format") == "fastq" and j.get("n_records") == 4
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
                ok = j.get("version") == 2 and j.get("format") == "slow5" and j.get("n_records") == 2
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
                meta_bytes("block_codec", layout["bt_off"] + 16, b"\x03")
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
    finally:
        common.cleanup(tmpdir)
    out = dict(bin=args.bin, summary=sink.summary(), results=results)
    common.write_json(args.out, out)
    print("summary:", json.dumps(sink.summary(), sort_keys=True))
    print("wrote", args.out)
    return 1 if sink.serious() else 0


if __name__ == "__main__":
    sys.exit(main())
