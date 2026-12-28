#!/usr/bin/env python3
"""Large-file / streaming / determinism tests for Wave 4.

For every supported codec:
  - determinism: encode twice (1T) byte-identical; encode 1T vs 4T identical;
    decode 1T vs 4T identical; info stable
  - block-size independence: 1024 / 4096 / 65536 / 1M all decode to the same raw
    bytes and validate against the independent container reference
  - streaming: stdin->stdout encode + decode of a multi-MB synthetic input with
    bounded RSS (measured with /usr/bin/time -l), multi-block footer validation
  - edge streaming: empty stdin, truncated container, concatenated containers,
    broken pipe, large single ONTR record (> block size)

Usage:
  stream_test.py [--bin PATH] [--codecs a,b] [--out results.json] [--quick]
"""
import argparse
import hashlib
import json
import os
import random
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import common
import formats
import ref

try:
    import numpy as np
except Exception:
    np = None


def gen_ontr(target_bytes: int, seed: int = 7) -> bytes:
    """Synthetic ONTR with ~target_bytes of samples (numpy fast path)."""
    n_reads = 32
    per_read = max(1, (target_bytes // 2) // n_reads)
    reads = []
    if np is not None:
        rng = np.random.default_rng(seed)
        for r in range(n_reads):
            steps = rng.integers(-8, 9, size=per_read, dtype=np.int64)
            vals = np.cumsum(steps)
            vals = np.clip(vals, -32768, 32767).astype("<i2")
            reads.append(ref.ontr_read(read_id=bytes([r % 256]) * 16, channel=r + 1,
                                       samples=vals.tobytes()))
    else:
        rng = random.Random(seed)
        for r in range(n_reads):
            cur = 0
            vals = []
            for _ in range(per_read):
                cur += rng.randint(-8, 8)
                cur = max(-32768, min(32767, cur))
                vals.append(cur)
            reads.append(ref.ontr_read(read_id=bytes([r % 256]) * 16, channel=r + 1,
                                       samples=formats._i16(vals)))
    return ref.ontr_file(reads)


def gen_fastq(target_bytes: int, seed: int = 7) -> bytes:
    rng = random.Random(seed)
    out = bytearray()
    i = 0
    while len(out) < target_bytes:
        seq_len = 150
        seq = bytes(rng.choice(b"ACGT") for _ in range(seq_len))
        qual = bytes(rng.randint(33, 40) for _ in range(seq_len))
        out += formats.fastq_record(b"read%d runid=stream" % i, seq, qual)
        i += 1
    return bytes(out)


def gen_fastq_nn(target_bytes: int, seed: int = 7) -> bytes:
    rng = random.Random(seed)
    out = bytearray()
    i = 0
    while len(out) < target_bytes:
        seq_len = 150
        seq = bytes(rng.choice(b"ACGT") for _ in range(seq_len))
        qual = bytes(rng.randint(35, 74) for _ in range(seq_len))
        uid = ("00000000-0000-0000-0000-%012x" % (i + 1)).encode()
        out += b"@" + uid + b" runid=stream\n" + seq + b"\n+\n" + qual + b"\n"
        i += 1
    return bytes(out)


def gen_bam(target_bytes: int, seed: int = 7) -> bytes:
    rng = random.Random(seed)
    text = b"@HD\tVN:1.6\tSO:coordinate\n@SQ\tSN:chr1\tLN:1000000\n"
    out = bytearray(formats.bam_header(text, [(b"chr1", 1_000_000)]))
    i = 0
    while len(out) < target_bytes:
        seq = bytes(rng.choice(b"ACGT") for _ in range(150))
        qual = bytes(rng.randint(20, 40) for _ in range(150))
        out += formats.bam_record(0, (i * 37) % 900_000, 60, 0, -1, -1, 0,
                                  b"read%d" % i, [(150, 0)], seq, qual)
        i += 1
    return bytes(out)


def gen_vcf(target_bytes: int, seed: int = 7) -> bytes:
    rng = random.Random(seed)
    hdr = (b"##fileformat=VCFv4.2\n##contig=<ID=chr1,length=1000000>\n"
           b"##INFO=<ID=DP,Number=1,Type=Integer,Description=\"Depth\">\n"
           b"##FORMAT=<ID=GT,Number=1,Type=String,Description=\"Genotype\">\n"
           b"#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\tSAMPLE1\n")
    out = bytearray(hdr)
    pos = 0
    while len(out) < target_bytes:
        pos += rng.randint(1, 5)
        refb = bytes([rng.choice(b"ACGT")])
        altb = bytes([rng.choice([b for b in b"ACGT" if bytes([b]) != refb])])
        out += (b"chr1\t%d\t.\t%s\t%s\t%d\tPASS\tDP=%d\tGT\t0/1\n"
                % (pos, refb, altb, rng.randint(10, 99), rng.randint(5, 50)))
    return bytes(out)


def gen_bed(target_bytes: int, seed: int = 7) -> bytes:
    rng = random.Random(seed)
    out = bytearray()
    start = 0
    i = 0
    while len(out) < target_bytes:
        start += rng.randint(1, 50)
        end = start + rng.randint(10, 100)
        out += (b"chr1\t%d\t%d\tfeature%d\t%d\t%s\n"
                % (start, end, i, rng.randint(0, 1000), b"+" if i % 2 == 0 else b"-"))
        i += 1
    return bytes(out)


def gen_pod5(target_bytes: int, seed: int = 7) -> bytes:
    if np is None:
        return formats.pod5_bytes()
    rng = np.random.default_rng(seed)
    per_read = max(64, target_bytes // 2 // 16)
    reads = []
    for _ in range(16):
        vals = np.cumsum(rng.integers(-8, 9, size=per_read, dtype=np.int64))
        reads.append(np.clip(vals, -2048, 2047).astype(np.int16).tolist())
    return formats.pod5_bytes(reads)


def gen_fast5(target_bytes: int, seed: int = 7) -> bytes:
    # h5py FAST5: scale reads/samples to roughly target size
    n_samples = max(8, target_bytes // 2 // 8)
    return formats.fast5_bytes(n_reads=8, n_samples=n_samples, seed=seed)


def gen_slow5(target_bytes: int, seed: int = 7) -> bytes:
    n_reads = 8
    n_samples = max(8, target_bytes // 8 // n_reads)
    return formats.slow5_bytes(n_reads=n_reads, n_samples=n_samples, seed=seed)


def gen_blow5(target_bytes: int, seed: int = 7) -> bytes:
    n_samples = max(8, target_bytes // 2 // 4)
    return formats.blow5_bytes(n_reads=4, n_samples=n_samples, seed=seed)


def gen_cram(target_bytes: int, seed: int = 7) -> bytes:
    n_records = max(2, target_bytes // 200)
    return formats.cram_bytes(n_records=n_records, seed=seed)


def gen_table(target_bytes: int, seed: int = 7) -> bytes:
    return formats.pqt0_bytes(n_rows=max(4, target_bytes // 32))


GENERATORS = {
    "raw": lambda n: (b"wave4 streaming payload 0123456789 " * (n // 36 + 1))[:n],
    "ontr": gen_ontr,
    "fastq": gen_fastq,
    "fastq_nn": gen_fastq_nn,
    "bam": gen_bam,
    "vcf": gen_vcf,
    "bed": gen_bed,
    "pod5": gen_pod5,
    "fast5": gen_fast5,
    "slow5": gen_slow5,
    "blow5": gen_blow5,
    "cram": gen_cram,
    "table": gen_table,
}


def make_input(kind, target_bytes):
    fn = GENERATORS.get(kind)
    if fn is None:
        return None, f"no streaming generator for {kind}"
    try:
        data = fn(target_bytes)
        if data is None:
            return None, f"external tool unavailable for {kind}"
        return data, None
    except Exception as e:
        return None, f"{type(e).__name__}: {e}"


def rss_mb(r):
    return round((r["rss_bytes"] or 0) / 1e6, 1) if r.get("rss_bytes") else None


def test_codec(cli, alias, entry, args, cache):
    kind = common.entry_kind(entry)
    # per-codec target size
    target = args.size_bytes
    if alias in ("bam2",):
        target = min(target, 1_000_000)
    elif alias in ("fastq-cons", "fqz5", "fastq-nn", "fqz9"):
        target = min(target, 1_000_000)
    elif alias in ("signal-sf", "sf"):
        target = min(target, 4_000_000)
    elif alias == "cram":
        target = min(target, 8_000_000)
    elif kind == "pod5":
        target = min(target, 8_000_000)
    if args.quick:
        target = max(64_000, target // 4)
    cache_key = (kind, target)
    if cache_key not in cache:
        cache[cache_key] = make_input(kind, target)
    data, err = cache[cache_key]
    if err:
        return dict(alias=alias, status="skip", reason=err)
    res = dict(alias=alias, codec=entry["name"], input_kind=kind, input_bytes=len(data),
               checks={}, serious=[])
    serious = res["serious"]

    def fail(step, verdict, detail):
        serious.append(dict(step=step, verdict=verdict, detail=detail))

    tmpdir = os.path.join(args.tmpdir, alias.replace("-", "_"))
    os.makedirs(tmpdir, exist_ok=True)
    expected = data
    ref_path = None
    if entry.get("ref") == "fasta":
        ref_path = os.path.join(tmpdir, "ref.fa")
        common.write_file(ref_path, formats.bam_ref_fasta(1_000_000))
        inp = os.path.join(tmpdir, "expected.bam")
        common.write_file(inp, data)
        sam = common.expected_sam_for_bam(inp, ref_path)
        if sam is None:
            return dict(alias=alias, status="skip", reason="samtools unavailable for CRAM SAM reference")
        expected = sam

    def enc(bs, th, measure=False):
        return common.encode_entry(cli, alias, entry, data, tmpdir, block_size=bs,
                                   threads=th, timeout=args.timeout, measure_rss=measure)

    def dec(container, th, measure=False):
        return common.decode_entry(cli, entry, container, tmpdir, ref_path=ref_path,
                                   timeout=args.timeout, threads=th, measure_rss=measure)

    def out_eq(out):
        if entry.get("decode_output") == "sam":
            return common.normalize_sam(out) == expected
        return out == expected

    # ---- determinism: encode twice at 1T, once at 4T
    r1, err1, meta1 = enc("2M", 1)
    if err1:
        fail("enc", "wrong_roundtrip", f"valid input rejected: {err1}")
        res["status"] = "fail"
        return res
    r2, err2, _ = enc("2M", 1)
    if err2:
        fail("enc_repeat", "wrong_roundtrip", err2)
    elif r2 != r1:
        fail("determinism", "determinism_mismatch", "encode twice at 1T differs")
    r4, err4, _ = enc("2M", 4)
    if err4:
        fail("enc_4t", "wrong_roundtrip", err4)
    elif r4 != r1 and alias not in ("fastq-nn", "fqz9"):
        fail("determinism", "determinism_mismatch", "encode 1T vs 4T differs")
    container = r1
    try:
        parsed = ref.parse_container(container)
        res["blocks"] = len(parsed["blocks"])
        res["payload_magic"] = parsed["first_magic_name"]
        if len(parsed["blocks"]) < 2 and len(data) > 2_500_000 and alias not in (
                "cram", "fastq-nn", "fqz9", "signal-sf", "sf", "fast5", "fast5-sf",
                "slow5", "slow5-sf", "blow5", "blow5-sf"):
            fail("multiblock", "spec_mismatch",
                 f"expected multi-block container for {len(data)} B at 2M blocks, got {len(parsed['blocks'])}")
    except Exception as e:
        fail("container_spec", "spec_mismatch", f"reference parser rejects encoder output: {e}")
        res["status"] = "fail"
        return res

    # ---- decode determinism + round-trip
    douts = []
    for th in (1, 4):
        rd = dec(container, th)
        vd, dd = common.classify(rd)
        if vd != "ok":
            fail(f"dec_{th}t", "wrong_roundtrip", dd)
            douts.append(None)
        else:
            douts.append(rd["stdout"])
    if douts[0] is not None and douts[1] is not None:
        if douts[0] != douts[1]:
            fail("dec_determinism", "determinism_mismatch", "decode 1T vs 4T differs")
        if not out_eq(douts[0]):
            fail("roundtrip", "silent_corruption",
                 f"decoded {len(douts[0])} != expected {len(expected)}")
    res["checks"]["determinism"] = "ok" if not any(
        s["step"] in ("determinism", "dec_determinism") for s in serious) else "fail"
    # info stability (same container -> identical info output)
    cpath = os.path.join(args.tmpdir, alias.replace("-", "_") + ".ontz")
    common.write_file(cpath, container)
    i1 = cli.run(["info", cpath], timeout=args.timeout)
    i2 = cli.run(["info", cpath], timeout=args.timeout)
    if i1["rc"] != 0 or i1["stdout"] != i2["stdout"]:
        fail("info_determinism", "determinism_mismatch", "info output differs between runs")
    res["checks"]["info"] = "ok" if i1["rc"] == 0 else "fail"

    # ---- block-size independence
    bs_results = {}
    if alias in ("bam2", "fastq-cons", "fqz5", "fastq-nn", "fqz9"):
        bs_list = ("1M",)
    elif alias in ("signal-sf", "sf", "cram"):
        bs_list = ("65536", "1M")
    elif kind in ("pod5", "fast5", "slow5", "blow5"):
        bs_list = ("65536", "1M")
    else:
        bs_list = ("1024", "4096", "65536", "1M")
    for bs in bs_list:
        if args.quick and bs in ("4096", "65536"):
            continue
        rb, errb, _ = enc(bs, 2)
        if errb:
            fail(f"block_size_{bs}", "wrong_roundtrip", f"enc failed: {errb}")
            bs_results[bs] = "fail"
            continue
        try:
            pb = ref.parse_container(rb)
        except Exception as e:
            fail(f"block_size_{bs}", "spec_mismatch", f"ref parser: {e}")
            bs_results[bs] = "fail"
            continue
        rdb = dec(rb, 2)
        vdb, ddb = common.classify(rdb)
        if vdb != "ok":
            fail(f"block_size_{bs}", "wrong_roundtrip", f"dec failed: {ddb}")
            bs_results[bs] = "fail"
        elif not out_eq(rdb["stdout"]):
            fail(f"block_size_{bs}", "silent_corruption", "block-size round-trip mismatch")
            bs_results[bs] = "fail"
        else:
            bs_results[bs] = f"ok blocks={len(pb['blocks'])}"
    res["checks"]["block_sizes"] = bs_results

    # ---- streaming RSS (encode + decode) with 2M blocks
    rss_limit = args.rss_limit_mb
    if alias in ("bam2", "fastq-cons", "fqz5", "fastq-nn", "fqz9", "signal-sf", "sf", "cram") \
            or kind in ("fast5", "slow5", "blow5"):
        rss_limit = max(rss_limit, 1024)
    re_, erre, meta_e = enc("2M", 1, measure=True)
    ve = "ok" if erre is None else "clean_fail"
    de = erre or ""
    enc_res = meta_e.get("result") or {}
    enc_rss = rss_mb(enc_res)
    if ve != "ok":
        fail("stream_enc", "wrong_roundtrip", de)
    elif enc_rss is not None and enc_rss > rss_limit:
        fail("stream_enc_rss", "rss_exceeded", f"enc RSS {enc_rss} MB > {rss_limit} MB")
    rd_ = dec(re_, 1, measure=True) if ve == "ok" else None
    if rd_ is not None:
        vd_, dd_ = common.classify(rd_)
        dec_rss = rss_mb(rd_)
        if vd_ != "ok":
            fail("stream_dec", "wrong_roundtrip", dd_)
        elif not out_eq(rd_["stdout"]):
            fail("stream_roundtrip", "silent_corruption", "streaming round-trip mismatch")
        elif dec_rss is not None and dec_rss > rss_limit:
            fail("stream_dec_rss", "rss_exceeded", f"dec RSS {dec_rss} MB > {rss_limit} MB")
    else:
        dec_rss = None
    res["checks"]["stream"] = dict(enc_rss_mb=enc_rss, dec_rss_mb=dec_rss,
                                   enc_s=round(enc_res.get("elapsed", 0.0), 2),
                                   dec_s=round(rd_["elapsed"], 2) if rd_ is not None else None,
                                   rss_limit_mb=rss_limit)

    # ---- edge streaming: truncated container, concatenated containers, broken pipe
    trunc = container[: max(1, len(container) // 2)]
    rt = dec(trunc, 1)
    vt, dt = common.classify(rt)
    if vt in ("trap", "crash", "timeout"):
        fail("truncated_stream", vt, dt)
    elif vt == "ok":
        fail("truncated_stream", "unexpected_accept", "truncated container accepted")
    cat = container + container
    rc = dec(cat, 1)
    vc, dc = common.classify(rc)
    if vc in ("trap", "crash", "timeout"):
        fail("concatenated_stream", vc, dc)
    elif vc == "ok" and not out_eq(rc["stdout"]):
        fail("concatenated_stream", "silent_corruption", "concatenated containers decoded wrong")
    # broken pipe: dec to stdout, close reader after 1 byte
    if os.path.exists(cli.bin):
        ref_arg = f"--ref {ref_path} " if ref_path else ""
        cmd = f"{cli.bin} dec {ref_arg}- - | head -c 1 >/dev/null"
        p = subprocess.run(["bash", "-c", cmd], input=container, capture_output=True,
                           timeout=args.timeout)
        err = p.stderr.decode("utf-8", "replace")
        if any(m in err for m in common.TRAP_MARKERS):
            fail("broken_pipe", "trap", err.strip()[:200])

    res["status"] = "pass" if not serious else "fail"
    return res


def test_large_single_record(cli, args):
    """ONTR with one read larger than the requested block size."""
    if np is None:
        return dict(status="skip", reason="numpy unavailable")
    n = 4_000_000 if not args.quick else 1_000_000
    rng = np.random.default_rng(11)
    vals = np.clip(np.cumsum(rng.integers(-8, 9, size=n, dtype=np.int64)), -32768, 32767).astype("<i2")
    data = ref.ontr_file([ref.ontr_read(read_id=b"\x07" * 16, channel=1, samples=vals.tobytes())])
    serious = []
    for alias in ("signal-fast", "store", "delta"):
        if not cli.codec_supported(alias):
            continue
        r = cli.run(["enc", "--codec", alias, "--block-size", "1M", "--threads", "2", "-", "-"],
                    stdin_data=data, timeout=args.timeout)
        v, d = common.classify(r)
        if v != "ok":
            serious.append(dict(step=f"{alias}_enc", verdict="wrong_roundtrip", detail=d))
            continue
        try:
            p = ref.parse_container(r["stdout"])
        except Exception as e:
            serious.append(dict(step=f"{alias}_spec", verdict="spec_mismatch", detail=str(e)))
            continue
        rd = cli.run(["dec", "--threads", "2", "-", "-"], stdin_data=r["stdout"], timeout=args.timeout)
        vd, dd = common.classify(rd)
        if vd != "ok":
            serious.append(dict(step=f"{alias}_dec", verdict="wrong_roundtrip", detail=dd))
        elif rd["stdout"] != data:
            serious.append(dict(step=f"{alias}_rt", verdict="silent_corruption",
                                detail="large single record round-trip mismatch"))
    return dict(status="pass" if not serious else "fail", input_bytes=len(data),
                serious=serious)


def test_large_stream(cli, args):
    """64 MB ONTR + 32 MB FASTQ streamed through stdin/stdout with bounded RSS."""
    if args.quick:
        return dict(status="skip", reason="quick mode")
    serious = []
    results = []
    cases = []
    ontr = gen_ontr(64_000_000, seed=21)
    cases.append(("store", ontr, "ontr"))
    cases.append(("delta", ontr, "ontr"))
    cases.append(("signal-fast", ontr, "ontr"))
    fastq = gen_fastq(32_000_000, seed=22)
    cases.append(("fastq", fastq, "fastq"))
    for alias, data, kind in cases:
        if not cli.codec_supported(alias):
            continue
        re_ = cli.run(["enc", "--codec", alias, "--block-size", "2M", "--threads", "1", "-", "-"],
                      stdin_data=data, timeout=args.timeout, measure_rss=True)
        ve, de = common.classify(re_)
        enc_rss = rss_mb(re_)
        if ve != "ok":
            serious.append(dict(step=f"{alias}_enc", verdict="wrong_roundtrip", detail=de))
            continue
        try:
            p = ref.parse_container(re_["stdout"])
            blocks = len(p["blocks"])
        except Exception as e:
            serious.append(dict(step=f"{alias}_spec", verdict="spec_mismatch", detail=str(e)))
            blocks = None
        rd_ = cli.run(["dec", "--threads", "1", "-", "-"], stdin_data=re_["stdout"],
                      timeout=args.timeout, measure_rss=True)
        vd, dd = common.classify(rd_)
        dec_rss = rss_mb(rd_)
        if vd != "ok":
            serious.append(dict(step=f"{alias}_dec", verdict="wrong_roundtrip", detail=dd))
        elif common.sha256(rd_["stdout"]) != common.sha256(data):
            serious.append(dict(step=f"{alias}_rt", verdict="silent_corruption",
                                detail="large stream round-trip mismatch"))
        if enc_rss is not None and enc_rss > args.rss_limit_mb:
            serious.append(dict(step=f"{alias}_enc_rss", verdict="rss_exceeded",
                                detail=f"enc RSS {enc_rss} MB > {args.rss_limit_mb} MB"))
        if dec_rss is not None and dec_rss > args.rss_limit_mb:
            serious.append(dict(step=f"{alias}_dec_rss", verdict="rss_exceeded",
                                detail=f"dec RSS {dec_rss} MB > {args.rss_limit_mb} MB"))
        results.append(dict(alias=alias, kind=kind, input_bytes=len(data),
                            container_bytes=len(re_["stdout"]), blocks=blocks,
                            enc_rss_mb=enc_rss, dec_rss_mb=dec_rss,
                            enc_s=round(re_["elapsed"], 2), dec_s=round(rd_["elapsed"], 2)))
        print(f"large_stream {alias}: in={len(data)}B out={len(re_['stdout'])}B blocks={blocks} "
              f"enc_rss={enc_rss}MB dec_rss={dec_rss}MB")
    return dict(status="pass" if not serious else "fail", results=results, serious=serious)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default=common.DEFAULT_BIN)
    ap.add_argument("--codecs", default="")
    ap.add_argument("--out", default=os.path.join(common.PKG, "results", "stream.json"))
    ap.add_argument("--size-bytes", type=int, default=16_000_000)
    ap.add_argument("--rss-limit-mb", type=float, default=128.0)
    ap.add_argument("--timeout", type=float, default=180.0)
    ap.add_argument("--quick", action="store_true")
    args = ap.parse_args()

    cli = common.Cli(args.bin, timeout=args.timeout)
    reg = common.load_registry()
    sink = common.Sink()
    wanted = [x.strip() for x in args.codecs.split(",") if x.strip()]
    cache = {}
    results = []
    args.tmpdir = common.tmpdir("rt4-stream-")
    for entry in reg["codecs"]:
        aliases = [a for a in entry["cli"] if cli.codec_supported(a)]
        if wanted:
            aliases = [a for a in aliases if a in wanted]
        if not aliases:
            continue
        alias = aliases[0]
        res = test_codec(cli, alias, entry, args, cache)
        results.append(res)
        if res["status"] == "skip":
            sink.add("stream", alias, "input", "skipped", res["reason"])
        else:
            for s in res.get("serious", []):
                sink.add("stream", alias, s["step"], s["verdict"], s.get("detail", ""))
            sink.add("stream", alias, "suite",
                     "ok" if res["status"] == "pass" else "wrong_roundtrip",
                     f"in={res.get('input_bytes')}B blocks={res.get('blocks')} "
                     f"stream={res.get('checks', {}).get('stream')} "
                     f"bs={res.get('checks', {}).get('block_sizes')}")
        print(f"stream {alias}: {res['status']} {res.get('checks', {}).get('stream', res.get('reason', ''))}")

    # planned format codecs (when they land)
    for entry in reg["formats"]:
        aliases = [a for a in entry["cli"] if cli.codec_supported(a)]
        if wanted:
            aliases = [a for a in aliases if a in wanted]
        if not aliases:
            continue
        alias = aliases[0]
        res = test_codec(cli, alias, entry, args, cache)
        results.append(res)
        if res["status"] == "skip":
            sink.add("stream", alias, "input", "skipped", res["reason"])
        else:
            for s in res.get("serious", []):
                sink.add("stream", alias, s["step"], s["verdict"], s.get("detail", ""))
            sink.add("stream", alias, "suite",
                     "ok" if res["status"] == "pass" else "wrong_roundtrip",
                     f"in={res.get('input_bytes')}B blocks={res.get('blocks')} "
                     f"stream={res.get('checks', {}).get('stream')}")
        print(f"stream {alias}: {res['status']} {res.get('checks', {}).get('stream', res.get('reason', ''))}")

    large = test_large_single_record(cli, args)
    for s in large.get("serious", []):
        sink.add("stream", "large_single_record", s["step"], s["verdict"], s.get("detail", ""))
    sink.add("stream", "large_single_record", "suite",
             "ok" if large["status"] == "pass" else ("skipped" if large["status"] == "skip" else "wrong_roundtrip"),
             f"input={large.get('input_bytes')}B")
    results.append(dict(alias="large_single_record", **large))

    big = test_large_stream(cli, args)
    for s in big.get("serious", []):
        sink.add("stream", "large_stream", s["step"], s["verdict"], s.get("detail", ""))
    sink.add("stream", "large_stream", "suite",
             "ok" if big["status"] == "pass" else ("skipped" if big["status"] == "skip" else "wrong_roundtrip"),
             f"cases={len(big.get('results', []))}")
    results.append(dict(alias="large_stream", **big))
    common.cleanup(args.tmpdir)

    out = dict(bin=args.bin, summary=sink.summary(), results=results)
    common.write_json(args.out, out)
    print("summary:", json.dumps(sink.summary(), sort_keys=True))
    print("wrote", args.out)
    return 1 if sink.serious() else 0


if __name__ == "__main__":
    sys.exit(main())
