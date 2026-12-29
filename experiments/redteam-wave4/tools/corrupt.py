#!/usr/bin/env python3
"""Systematic corruption matrix for ONTZ v1 containers.

For every supported codec:
  1. encode a synthetic valid input to a container (file mode, small blocks)
  2. validate the container with the independent Python reference + Blood oracle
  3. exhaustive single-bit flip sweep over the container (or structural + sampled
     payload when the container is large): every flip MUST be rejected cleanly
  4. truncation sweep + trailing-garbage sweep: every case MUST be rejected cleanly
  5. cross-check the Blood oracle's verdict on valid + mutated containers

Usage:
  corrupt.py [--bin PATH] [--codecs a,b,c] [--out results.json] [--jobs N]
             [--exhaustive-bytes N] [--quick]
"""
import argparse
import concurrent.futures
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import common
import formats
import ref

BLOOD = common.BLOOD_BIN


def encode_container(cli, alias, entry, data, tmpdir, block_size="1024", extra_args=None):
    return common.encode_entry(cli, alias, entry, data, tmpdir, block_size=block_size,
                               timeout=120, extra_args=extra_args)


def decode_stdin(cli, entry, container, tmpdir, ref_path=None, timeout=20):
    return common.decode_entry(cli, entry, container, tmpdir, ref_path=ref_path, timeout=timeout)


def flip_positions(container_len, exhaustive_limit, quick=False):
    """Return list of (offset, bit) to test."""
    if container_len <= exhaustive_limit:
        return [(off, bit) for off in range(container_len) for bit in range(8)]
    # structural: file header (16), first block header (40), footer (last 56)
    offs = set(range(0, min(16, container_len)))
    offs.update(range(16, min(56, container_len)))
    offs.update(range(max(0, container_len - 56), container_len))
    # sampled payload offsets: first/mid/last 8 bytes of payload region
    if container_len > 56:
        mid = container_len // 2
        for base in (56, mid, max(56, container_len - 64)):
            for k in range(8):
                if base + k < container_len:
                    offs.add(base + k)
    if quick:
        offs = sorted(offs)[::4]
    return [(off, bit) for off in sorted(offs) for bit in range(8)]


def trunc_positions(container_len, exhaustive_limit, quick=False):
    if container_len <= exhaustive_limit:
        return list(range(container_len))
    pts = set(range(0, min(16, container_len)))
    pts.update(range(max(0, container_len - 56), container_len))
    step = max(1, container_len // 16)
    pts.update(range(0, container_len, step))
    if quick:
        pts = set(sorted(pts)[::3])
    return sorted(pts)


def run_case(cli, entry, container, raw, mutated, kind, off, bit=None, tmpdir=None, ref_path=None):
    r = decode_stdin(cli, entry, mutated, tmpdir, ref_path=ref_path)
    v, d = common.classify(r)
    if v == "ok":
        out = r["stdout"]
        if entry.get("decode_output") == "sam":
            out = common.normalize_sam(out)
        if out == raw:
            return "accepted_invalid", f"{kind}@{off} accepted and round-tripped"
        return "silent_corruption", f"{kind}@{off} accepted with wrong output ({len(out)} vs {len(raw)})"
    if v == "clean_fail":
        return "clean_fail", d
    return v, d


def test_codec(cli, alias, entry, args, extra_args=None, name=None):
    display = name or alias
    kind = common.entry_kind(entry)
    if kind == "raw":
        data = b"redteam-wave4 corruption matrix payload " * 8
    else:
        data, err = formats.generate(kind)
        if err:
            return dict(alias=display, codec=entry["name"], status="skip", reason=err)
    tmpdir = common.tmpdir("rt4-corrupt-")
    try:
        container, err, meta = encode_container(cli, alias, entry, data, tmpdir,
                                                extra_args=extra_args)
        if err:
            return dict(alias=display, codec=entry["name"], status="fail", reason=err)
        expected = data
        if entry.get("decode_output") == "sam":
            sam = common.expected_sam_for_bam(meta["input_path"], meta["ref_path"])
            if sam is None:
                return dict(alias=display, codec=entry["name"], status="skip",
                            reason="samtools unavailable for CRAM SAM reference")
            expected = sam
        try:
            parsed = ref.parse_container(container)
        except Exception as e:
            return dict(alias=display, codec=entry["name"], status="fail",
                        reason=f"reference parser rejects encoder output: {e}")
        return _test_codec_body(cli, display, entry, args, data, expected, container, parsed,
                                tmpdir, meta)
    finally:
        common.cleanup(tmpdir)


def _test_codec_body(cli, alias, entry, args, data, expected, container, parsed, tmpdir, meta):
    # Blood oracle on the valid container
    oracle_ok = None
    if os.path.exists(BLOOD):
        tmp = os.path.join(common.tmpdir("rt4-oracle-"), "c.ontz")
        common.write_file(tmp, container)
        r = common.run_cmd([BLOOD, "verify", tmp], timeout=20)
        oracle_ok = r["rc"] == 0 and b"OK ontz" in r["stdout"]
        common.cleanup(os.path.dirname(tmp))

    flips = flip_positions(len(container), args.exhaustive_bytes, args.quick)
    truncs = trunc_positions(len(container), args.exhaustive_bytes, args.quick)
    appends = [b"\x00", b"\xff", b"\x00\x00\x00\x00", b"garbage!"]
    if args.quick:
        appends = appends[:2]

    jobs = []
    for off, bit in flips:
        b = bytearray(container)
        b[off] ^= (1 << bit)
        jobs.append(("flip", off, bit, bytes(b)))
    for n in truncs:
        jobs.append(("trunc", n, None, container[:n]))
    for i, extra in enumerate(appends):
        jobs.append(("append", i, None, container + extra))

    counts = {}
    serious = []
    oracle_mismatch = 0

    def work(job):
        kind_, off, bit, mutated = job
        v, d = run_case(cli, entry, container, expected, mutated, kind_, off, bit,
                        tmpdir=tmpdir, ref_path=meta.get("ref_path"))
        return job, v, d

    workers = max(1, args.jobs)
    with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as ex:
        for job, v, d in ex.map(work, jobs):
            counts[v] = counts.get(v, 0) + 1
            if v in common.SERIOUS:
                serious.append(dict(kind=job[0], offset=job[1], bit=job[2], verdict=v, detail=d))
                # save repro
                fdir = os.path.join(common.PKG, "findings")
                os.makedirs(fdir, exist_ok=True)
                name = f"{alias}_{job[0]}_{job[1]}_{job[2]}.bin"
                common.write_file(os.path.join(fdir, name), job[3])

    # oracle cross-check on a sample of mutated containers
    if os.path.exists(BLOOD) and oracle_ok is not None:
        sample = jobs[: min(8, len(jobs))]
        tmpdir = common.tmpdir("rt4-oracle-")
        try:
            for i, job in enumerate(sample):
                p = os.path.join(tmpdir, f"m{i}.ontz")
                common.write_file(p, job[3])
                r = common.run_cmd([BLOOD, "verify", p], timeout=20)
                if r["rc"] == 0:
                    oracle_mismatch += 1
        finally:
            common.cleanup(tmpdir)

    status = "pass" if not serious and oracle_ok is not False and oracle_mismatch == 0 else "fail"
    return dict(alias=alias, codec=entry["name"], status=status,
                container_bytes=len(container), raw_bytes=len(data),
                blocks=len(parsed["blocks"]), payload_magic=parsed["first_magic_name"],
                oracle_valid=oracle_ok, oracle_mismatch=oracle_mismatch,
                counts=counts, serious=serious[:20], serious_total=len(serious))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default=common.DEFAULT_BIN)
    ap.add_argument("--codecs", default="", help="comma-separated CLI aliases (default: all supported)")
    ap.add_argument("--out", default=os.path.join(common.PKG, "results", "corrupt.json"))
    ap.add_argument("--jobs", type=int, default=4)
    ap.add_argument("--exhaustive-bytes", type=int, default=512)
    ap.add_argument("--quick", action="store_true")
    ap.add_argument("--verbose", action="store_true")
    args = ap.parse_args()

    cli = common.Cli(args.bin)
    reg = common.load_registry()
    sink = common.Sink(verbose=args.verbose)
    wanted = [x.strip() for x in args.codecs.split(",") if x.strip()]
    results = []

    def report(res, alias):
        results.append(res)
        if res["status"] == "skip":
            sink.add("corrupt", alias, "encode", "skipped", res["reason"])
        elif res["status"] == "fail" and "reason" in res:
            sink.add("corrupt", alias, "encode", "wrong_roundtrip", res["reason"])
        else:
            for s in res.get("serious", []):
                sink.add("corrupt", alias, f"{s['kind']}@{s['offset']}", s["verdict"], s["detail"])
            sink.add("corrupt", alias, "matrix",
                     "ok" if res["status"] == "pass" else "wrong_roundtrip",
                     f"container={res['container_bytes']}B counts={res['counts']} "
                     f"oracle_valid={res['oracle_valid']} oracle_mismatch={res['oracle_mismatch']}",
                     counts=res["counts"])
        print(f"corrupt {alias}: {res['status']} {res.get('counts', res.get('reason', ''))}")

    for entry in reg["codecs"]:
        aliases = [a for a in entry["cli"] if cli.codec_supported(a)]
        variants = common.entry_variants(entry)
        if wanted:
            aliases = [a for a in aliases if a in wanted]
            variants = [v for v in variants if v["name"] in wanted or v["alias"] in wanted]
        if not aliases and not variants:
            continue
        # test the primary alias (first supported) to keep the matrix bounded
        if aliases:
            alias = aliases[0]
            report(test_codec(cli, alias, entry, args), alias)
        for v in variants:
            if not cli.codec_supported(v["alias"]):
                continue
            report(test_codec(cli, v["alias"], entry, args,
                              extra_args=v.get("extra_args"), name=v["name"]), v["name"])

    out = dict(bin=args.bin, summary=sink.summary(), results=results)
    common.write_json(args.out, out)
    print("summary:", json.dumps(sink.summary(), sort_keys=True))
    print("wrote", args.out)
    return 1 if sink.serious() else 0


if __name__ == "__main__":
    sys.exit(main())
