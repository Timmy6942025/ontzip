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
    """Parse an ONTC v1 header + zstd metadata; returns dict or None."""
    import struct
    if len(data) < 96 or data[:4] != b"ONTC" or data[4] != 1:
        return None
    hdr_crc, meta_crc = struct.unpack_from("<2I", data, 80)
    if ref.crc32c(data[:80]) != hdr_crc:
        return None
    meta_off, meta_comp_len, meta_raw_len, data_off = struct.unpack_from("<4Q", data, 40)
    try:
        import zstandard
        mraw = zstandard.ZstdDecompressor().decompress(
            data[meta_off:meta_off + meta_comp_len], max_output_size=meta_raw_len)
    except Exception:
        return None
    if len(mraw) != meta_raw_len or ref.crc32c(mraw) != meta_crc:
        return None
    return dict(meta_off=meta_off, meta_comp_len=meta_comp_len, meta_raw_len=meta_raw_len,
                data_off=data_off, mraw=mraw)


def _ontc_members(mraw):
    """Locate member records (path/kind/recipe span) in ONTC metadata."""
    import struct
    pos = 0
    nm, _nr, _nc, _nb = struct.unpack_from("<4I", mraw, pos)
    pos += 16
    out = []
    for _ in range(nm):
        slen, = struct.unpack_from("<H", mraw, pos)
        pos += 2
        path = mraw[pos:pos + slen]
        pos += slen
        kind, content_codec, outer_recipe, flags = struct.unpack_from("<4B", mraw, pos)
        pos += 4
        raw_size, content_size, logical_size = struct.unpack_from("<3Q", mraw, pos)
        pos += 24 + 96
        nch, = struct.unpack_from("<I", mraw, pos)
        pos += 4 + 4 * nch
        rlen_pos = pos
        rlen, = struct.unpack_from("<I", mraw, pos)
        pos += 4
        rstart = pos
        recipe = mraw[pos:pos + rlen]
        pos += rlen
        out.append(dict(path=path, kind=kind, outer_recipe=outer_recipe, rlen_pos=rlen_pos,
                        rstart=rstart, rlen=rlen, recipe=recipe))
        clen, = struct.unpack_from("<H", mraw, pos)
        pos += 2 + clen
        rnlen, = struct.unpack_from("<H", mraw, pos)
        pos += 2 + rnlen
        nnc, = struct.unpack_from("<H", mraw, pos)
        pos += 2
        for _ in range(nnc):
            nl, = struct.unpack_from("<H", mraw, pos)
            pos += 2 + nl
    return out


def _ontc_rebuild(orig, meta, new_mraw):
    """Re-encode ONTC metadata with valid header CRC and metadata CRC."""
    import struct
    import zstandard
    comp = zstandard.ZstdCompressor(level=19).compress(new_mraw)
    out = bytearray(orig[:meta["meta_off"]])
    out += comp
    hdr = bytearray(out[:96])
    struct.pack_into("<Q", hdr, 48, len(comp))
    struct.pack_into("<Q", hdr, 56, len(new_mraw))
    struct.pack_into("<I", hdr, 80, ref.crc32c(bytes(hdr[:80])))
    struct.pack_into("<I", hdr, 84, ref.crc32c(new_mraw))
    out[:96] = hdr
    return bytes(out)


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
        members = _ontc_members(meta["mraw"])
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
    for step, verdict, detail in serious:
        sink.add("platform", name, step, verdict, detail)
    detail = (f"archive={len(arc)}B recipe={cram_m['rlen'] if cram_m else 0}B "
              f"corrupt={counts.get('corrupt', 0)} clean_fail={counts.get('clean_fail', 0)} "
              f"accepted_valid={counts.get('accepted_valid', 0)} crafted={recipe_cases}")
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
    finally:
        common.cleanup(tmpdir)
    out = dict(bin=args.bin, summary=sink.summary(), results=results)
    common.write_json(args.out, out)
    print("summary:", json.dumps(sink.summary(), sort_keys=True))
    print("wrote", args.out)
    return 1 if sink.serious() else 0


if __name__ == "__main__":
    sys.exit(main())
