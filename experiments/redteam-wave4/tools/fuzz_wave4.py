#!/usr/bin/env python3
"""Deterministic Wave 4 mutation fuzzer.

Covers every supported codec/format alias in spec/registry.json:
  - file-level mutations (flip/set/trunc/append/zero) using the xorshift64*
    schedule shared with src/mutate.blood (descriptors cross-checked against the
    Blood binary so both implementations stay in lockstep)
  - container payload mutations with valid block-header CRC + comp_crc32c, so
    the container hands adversarial bytes to the codec decoder (block 0 and
    later blocks; raw_len boundary values)
  - decode-side reference mismatch for --ref codecs (if --ref supported)

Usage:
  fuzz_wave4.py [--bin PATH] [--codecs a,b] [--formats fast5,slow5,...]
                [--random N] [--out results.json] [--seed N] [--quick]
"""
import argparse
import concurrent.futures
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import common
import formats
import ref

M64 = (1 << 64) - 1
MUT_FLIP, MUT_SET, MUT_TRUNC, MUT_APPEND, MUT_ZERO = 0, 1, 2, 3, 4
KIND_NAMES = {0: "flip", 1: "set", 2: "trunc", 3: "append", 4: "zero"}


class Rng:
    def __init__(self, seed):
        self.state = 0x9E3779B97F4A7C15 if seed == 0 else seed & M64

    def next(self):
        x = self.state
        x ^= (x >> 12)
        x ^= (x << 25) & M64
        x ^= (x >> 27)
        self.state = x & M64
        return (x * 0x2545F4914F6CDD1D) & M64

    def below(self, n):
        return 0 if n == 0 else self.next() % n


def plan(length, seed, count):
    out = []
    r = Rng(seed)
    for _ in range(count):
        kind = r.next() % 5
        if length == 0:
            kind = MUT_APPEND
        if kind == MUT_FLIP:
            off = r.below(length)
            bit = r.below(8)
            out.append((MUT_FLIP, off, 1 << bit, 1))
        elif kind == MUT_SET:
            off = r.below(length)
            v = r.next() & 0xFF
            out.append((MUT_SET, off, v, 1))
        elif kind == MUT_TRUNC:
            off = r.below(length + 1)
            out.append((MUT_TRUNC, off, 0, 0))
        elif kind == MUT_APPEND:
            n = 1 + r.below(8)
            v = r.next() & 0xFF
            out.append((MUT_APPEND, length, v, n))
        else:
            off = r.below(length)
            avail = length - off
            maxn = min(avail, 16)
            n = 1 + r.below(maxn)
            out.append((MUT_ZERO, off, 0, n))
    return out


def describe(m):
    return f"{KIND_NAMES[m[0]]} {m[1]} {m[2]} {m[3]}"


def apply_mutation(data, m):
    kind, off, val, ln = m
    if kind == MUT_APPEND:
        return data + bytes([val]) * ln
    if kind == MUT_TRUNC:
        return data[:min(off, len(data))]
    b = bytearray(data)
    if kind == MUT_FLIP:
        if off < len(b):
            b[off] ^= val
    elif kind == MUT_SET:
        if off < len(b):
            b[off] = val
    elif kind == MUT_ZERO:
        end = min(len(b), off + ln)
        for i in range(off, end):
            b[i] = 0
    return bytes(b)


def check_blood_determinism(cli, base_path, seed, count):
    """Cross-check Python plan() against `redteam-wave4 mutate` output."""
    if not os.path.exists(common.BLOOD_BIN):
        return None
    r = common.run_cmd([common.BLOOD_BIN, "mutate", base_path, str(seed), str(count)], timeout=20)
    if r["rc"] != 0:
        return False
    lines = r["stdout"].decode().strip().splitlines()
    data = common.read_file(base_path)
    py = plan(len(data), seed, count)
    if len(lines) != len(py):
        return False
    for i, line in enumerate(lines):
        parts = line.split()
        if len(parts) != 5 or int(parts[0]) != i:
            return False
        if parts[1:] != describe(py[i]).split():
            return False
    return True


def fuzz_file_level(cli, alias, entry, data, args, tmpdir, extra_args=None, name=None):
    """Mutate a valid input file and run enc (+ dec if enc succeeds)."""
    display = name or alias
    counts = {}
    serious = []
    base_path = os.path.join(tmpdir, "base.bin")
    common.write_file(base_path, data)
    muts = plan(len(data), args.seed, args.random)
    for i, m in enumerate(muts):
        mutated = apply_mutation(data, m)
        container, err, meta = common.encode_entry(cli, alias, entry, mutated, tmpdir,
                                                   block_size="1024", timeout=args.timeout,
                                                   extra_args=extra_args)
        if err:
            if err.startswith("enc clean_fail"):
                counts["clean_fail"] = counts.get("clean_fail", 0) + 1
            else:
                counts["trap"] = counts.get("trap", 0) + 1
                serious.append(dict(step="enc", mutation=describe(m), verdict="trap", detail=err))
                _save_repro(display, i, m, mutated)
            continue
        # enc accepted: decode and compare
        r2 = common.decode_entry(cli, entry, container, tmpdir, ref_path=meta.get("ref_path"),
                                 timeout=args.timeout)
        v2, d2 = common.classify(r2)
        if v2 in ("trap", "crash", "timeout"):
            counts[v2] = counts.get(v2, 0) + 1
            serious.append(dict(step="dec", mutation=describe(m), verdict=v2, detail=d2))
            _save_repro(display, i, m, mutated)
        elif v2 == "clean_fail":
            counts["accepted_invalid"] = counts.get("accepted_invalid", 0) + 1
        else:
            out = r2["stdout"]
            expected = mutated
            if entry.get("decode_output") == "sam":
                out = common.normalize_sam(out)
                expected = common.expected_sam_for_bam(meta["input_path"], meta["ref_path"])
            if expected is None or out == expected:
                counts["accepted_invalid"] = counts.get("accepted_invalid", 0) + 1
            else:
                counts["silent_corruption"] = counts.get("silent_corruption", 0) + 1
                serious.append(dict(step="roundtrip", mutation=describe(m), verdict="silent_corruption",
                                    detail=f"decoded {len(out)} != {len(expected)}"))
                _save_repro(display, i, m, mutated)
    return counts, serious


def _save_repro(alias, idx, m, data):
    fdir = os.path.join(common.PKG, "findings")
    os.makedirs(fdir, exist_ok=True)
    name = f"fuzz_{alias}_{idx}_{KIND_NAMES[m[0]]}_{m[1]}.bin"
    common.write_file(os.path.join(fdir, name), data)


def wrap_payload(payload, codec_id, raw_len, raw=b"", raw_crc=None, raw_xxh=None,
                 seq=0, flags=0, block_size=1024):
    """Build a one-block ONTZ container with valid header/comp CRCs around payload."""
    if raw_crc is None:
        raw_crc = ref.crc32c(raw) if raw else 0
    if raw_xxh is None:
        raw_xxh = ref.xxh64(raw) if raw else 0
    return ref.make_container([(raw, payload, codec_id)], codec=codec_id,
                              block_size=block_size, with_index=False)


def fuzz_payload_level(cli, alias, entry, codec_id, container, args, tmpdir):
    """Mutate block payloads with valid container framing; run dec + info."""
    counts = {}
    serious = []
    try:
        parsed = ref.parse_container(container)
    except Exception as e:
        return counts, [dict(step="parse", verdict="spec_mismatch", detail=str(e))]
    blocks = parsed["blocks"]
    for bi, blk in enumerate(blocks[:3]):
        payload = blk["comp"]
        raw_len = blk["raw_len"]
        muts = plan(len(payload), args.seed + 1000 + bi, max(8, args.random // 4))
        for i, m in enumerate(muts):
            mut_payload = apply_mutation(payload, m)
            # keep container framing valid: recompute comp crc + block header crc
            raw = b"\x00" * 0  # raw CRCs zero so decode success still fails raw check
            c = ref.make_container([(raw, mut_payload, blk["codec"])],
                                   codec=parsed["codec"], block_size=parsed["block_size"],
                                   with_index=False)
            # fix raw_len to the original block raw_len (exercises decoder bounds)
            c = _patch_raw_len(c, raw_len)
            r = common.decode_entry(cli, entry, c, tmpdir, timeout=args.timeout)
            v, d = common.classify(r)
            if v in ("trap", "crash", "timeout"):
                counts[v] = counts.get(v, 0) + 1
                serious.append(dict(step=f"payload_block{bi}", mutation=describe(m),
                                    verdict=v, detail=d))
                _save_repro(f"payload_{alias}_b{bi}", i, m, c)
            elif v == "ok":
                counts["accepted_invalid"] = counts.get("accepted_invalid", 0) + 1
            else:
                counts["clean_fail"] = counts.get("clean_fail", 0) + 1
            # info must never trap
            ri = cli.run(["info", "-"], stdin_data=c, timeout=args.timeout)
            vi, di = common.classify(ri)
            if vi in ("trap", "crash", "timeout"):
                counts[vi] = counts.get(vi, 0) + 1
                serious.append(dict(step=f"info_block{bi}", mutation=describe(m),
                                    verdict=vi, detail=di))
    # raw_len boundary values with valid framing
    for rl in (0, 1, 2, 1024, 1025, 67_108_864, 67_108_864 + 4_194_304, 0xFFFFFFFF):
        c = ref.make_container([(b"", b"XXXX" + b"\x00" * 12, blocks[0]["codec"])],
                               codec=parsed["codec"], block_size=parsed["block_size"],
                               with_index=False)
        c = _patch_raw_len(c, rl)
        r = common.decode_entry(cli, entry, c, tmpdir, timeout=args.timeout)
        v, d = common.classify(r)
        if v in ("trap", "crash", "timeout"):
            counts[v] = counts.get(v, 0) + 1
            serious.append(dict(step="raw_len_boundary", mutation=f"raw_len={rl}",
                                verdict=v, detail=d))
        elif v == "ok":
            counts["accepted_invalid"] = counts.get("accepted_invalid", 0) + 1
        else:
            counts["clean_fail"] = counts.get("clean_fail", 0) + 1
    return counts, serious


def _patch_raw_len(container, raw_len):
    """Rewrite block 0 raw_len and recompute its header CRC (comp CRC unchanged)."""
    b = bytearray(container)
    struct.pack_into("<I", b, 16 + 12, raw_len & 0xFFFFFFFF)
    crc = ref.crc32c(bytes(b[16:16 + 36]))
    struct.pack_into("<I", b, 16 + 36, crc)
    return bytes(b)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default=common.DEFAULT_BIN)
    ap.add_argument("--codecs", default="", help="comma-separated CLI aliases")
    ap.add_argument("--formats", default="", help="comma-separated format kinds")
    ap.add_argument("--random", type=int, default=64)
    ap.add_argument("--seed", type=int, default=20261227)
    ap.add_argument("--timeout", type=float, default=20.0)
    ap.add_argument("--out", default=os.path.join(common.PKG, "results", "fuzz_wave4.json"))
    ap.add_argument("--quick", action="store_true")
    ap.add_argument("--jobs", type=int, default=4)
    args = ap.parse_args()
    if args.quick:
        args.random = min(args.random, 24)

    cli = common.Cli(args.bin, timeout=args.timeout)
    reg = common.load_registry()
    sink = common.Sink()
    results = []
    tmpdir = common.tmpdir("rt4-fuzz-")
    try:
        # 1. determinism cross-check of the mutation schedule
        det_base = os.path.join(tmpdir, "det.bin")
        common.write_file(det_base, b"determinism check payload " * 20)
        det_ok = check_blood_determinism(cli, det_base, args.seed, 64)
        sink.add("fuzz", "mutation_schedule", "blood_crosscheck",
                 "ok" if det_ok is not False else "determinism_mismatch",
                 f"blood_match={det_ok}")

        # 2. codec aliases (stable + planned formats)
        targets = []
        wanted_codecs = [x.strip() for x in args.codecs.split(",") if x.strip()]
        wanted_formats = [x.strip() for x in args.formats.split(",") if x.strip()]
        for entry in reg["codecs"]:
            for alias in entry["cli"]:
                if not cli.codec_supported(alias):
                    continue
                if wanted_codecs and alias not in wanted_codecs:
                    continue
                targets.append(dict(name=alias, alias=alias, entry=entry, extra_args=[]))
                break
            for v in common.entry_variants(entry):
                if not cli.codec_supported(v["alias"]):
                    continue
                if wanted_codecs and v["name"] not in wanted_codecs and v["alias"] not in wanted_codecs:
                    continue
                targets.append(dict(name=v["name"], alias=v["alias"], entry=entry,
                                    extra_args=v.get("extra_args") or []))
        for entry in reg["formats"]:
            for alias in entry["cli"]:
                if not cli.codec_supported(alias):
                    continue
                if (wanted_codecs or wanted_formats) and alias not in wanted_codecs and entry["kind"] not in wanted_formats:
                    continue
                targets.append(dict(name=alias, alias=alias, entry=entry, extra_args=[]))
                break

        for t in targets:
            name, alias, entry, extra_args = t["name"], t["alias"], t["entry"], t["extra_args"]
            kind = common.entry_kind(entry)
            if kind == "raw":
                data = b"wave4 fuzz payload " * 16
            else:
                data, err = formats.generate(kind)
                if err:
                    sink.add("fuzz", name, "generate", "skipped", err)
                    results.append(dict(alias=name, status="skip", reason=err))
                    continue
            # file-level fuzz
            counts, serious = fuzz_file_level(cli, alias, entry, data, args, tmpdir,
                                              extra_args=extra_args, name=name)
            # payload-level fuzz on a valid container
            container, err, meta = common.encode_entry(cli, alias, entry, data, tmpdir,
                                                       block_size="1024", timeout=60,
                                                       extra_args=extra_args)
            pcounts, pserious = {}, []
            if err is None:
                codec_id = container[5] if len(container) > 5 else 0
                pcounts, pserious = fuzz_payload_level(cli, name, entry, codec_id, container,
                                                       args, tmpdir)
            else:
                serious.append(dict(step="enc_valid", verdict="wrong_roundtrip",
                                    detail=f"valid synthetic input rejected: {err}"))
            all_counts = dict(counts)
            for k, val in pcounts.items():
                all_counts[k] = all_counts.get(k, 0) + val
            serious += pserious
            for s in serious:
                sink.add("fuzz", name, s["step"], s["verdict"], s.get("detail", ""))
            status = "pass" if not serious else "fail"
            sink.add("fuzz", name, "file+payload", "ok" if status == "pass" else "wrong_roundtrip",
                     f"file={counts} payload={pcounts} serious={len(serious)}")
            results.append(dict(alias=name, codec=entry["name"], status=status,
                                input_kind=kind, input_bytes=len(data),
                                file_counts=counts, payload_counts=pcounts,
                                serious=serious[:20], serious_total=len(serious)))
            print(f"fuzz {alias}: {status} file={counts} payload={pcounts} serious={len(serious)}")
    finally:
        common.cleanup(tmpdir)

    out = dict(bin=args.bin, seed=args.seed, random=args.random,
               summary=sink.summary(), results=results)
    common.write_json(args.out, out)
    print("summary:", json.dumps(sink.summary(), sort_keys=True))
    print("wrote", args.out)
    return 1 if sink.serious() else 0


if __name__ == "__main__":
    sys.exit(main())
