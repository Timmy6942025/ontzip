#!/usr/bin/env python3
"""Build the Wave 4 golden fixture set for cross-version compatibility.

Writes small containers into golden/ plus golden/manifest.json:
  - one golden container per supported codec alias (encoded by the current build)
  - SF v3 (SF01 v2 / SFMD v3 / SFEB / P5SG v2) and FQZ9 v2 fixtures
  - curated legacy containers copied from experiments/redteam/build (SKAL, SEDG,
    SDW1, SLVL, SFSH, FQZ1, STORE) and Wave 4A legacy fixtures from
    tests/fixtures/legacy (FQZ2, FQZ4 v1, FQZ6, VCF1/VCF2, BEDZ v1, BAMZ v2/v3,
    SF v2)
  - stream-mode (flags=0, no index) variants of a few golden containers

Existing fixtures are preserved unless --force is given.

Usage: gen_golden.py [--bin PATH] [--force]
"""
import argparse
import datetime
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import common
import formats
import ref

LEGACY_SOURCES = [
    ("legacy_skal", "experiments/redteam/build/sig_base_mb.ontz", "SKAL decode-only legacy signal"),
    ("legacy_sedg", "experiments/redteam/build/sig_edge_mb.ontz", "SEDG edge-aware Kalman"),
    ("legacy_sdw1", "experiments/redteam/build/sig_fast_mb.ontz", "SDW1 dwell"),
    ("legacy_slvl", "experiments/redteam/build/sig_levels_mb.ontz", "SLVL levels"),
    ("legacy_sfsh", "experiments/redteam/build/sig_speed_mb.ontz", "SFSH rANS speed"),
    ("legacy_sfsh_rice", "experiments/redteam/build/sig_speed_rice_mb.ontz", "SFSH Rice speed"),
    ("legacy_fqz1", "experiments/redteam/build/fq_base_3b.ontz", "FQZ1 columnar FASTQ"),
    ("legacy_store_3blocks", "experiments/redteam/build/cases/container/ctr_store_3blocks.ontz",
     "STORE 3 blocks"),
]

LEGACY_4A = [
    "fqz2", "fqz4v1", "fqz6", "vcf1", "vcf2", "bedz1", "bedz1_18",
    "bamz2", "bamz3", "bamz2_ref", "bamz3_ref", "sf2", "sf2_pod5", "sf2_pod5_fb",
]

STREAM_VARIANTS = ["store", "signal-fast", "fastq", "bam", "vcf"]


def strip_footer_to_stream(container: bytes) -> bytes:
    """Convert a file-mode container (flags=1) to stream mode (flags=0, no footer)."""
    p = ref.parse_container(container)
    if not p["blocks"]:
        end = 16
    else:
        last = p["blocks"][-1]
        end = last["offset"] + 40 + last["comp_len"]
    b = bytearray(container[:end])
    struct.pack_into("<H", b, 6, 0)
    struct.pack_into("<I", b, 12, ref.crc32c(bytes(b[:12])))
    return bytes(b)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default=common.DEFAULT_BIN)
    ap.add_argument("--force", action="store_true")
    args = ap.parse_args()
    cli = common.Cli(args.bin)
    reg = common.load_registry()
    gdir = common.GOLDEN_DIR
    os.makedirs(gdir, exist_ok=True)
    manifest_path = os.path.join(gdir, "manifest.json")
    build_sha = common.sha256(common.read_file(args.bin)) if os.path.exists(args.bin) else None
    old_manifest = {}
    if os.path.exists(manifest_path):
        try:
            with open(manifest_path) as f:
                old_manifest = {fx["name"]: fx for fx in json.load(f).get("fixtures", [])}
        except (OSError, json.JSONDecodeError, KeyError):
            old_manifest = {}
    entries = []
    seen = set()
    now = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")

    def add_fixture(name, container, alias, codec_id, input_kind, raw, legacy=False,
                    stream_mode=False, source=None, note="", ref_required=False,
                    decode_output="", payload_version=None, ref_file=None):
        path = os.path.join(gdir, name + ".ontz")
        common.write_file(path, container)
        entry = dict(
            name=name, file=name + ".ontz", codec_alias=alias, codec_id=codec_id,
            payload_magic=ref.payload_magic_name(container[56:60]) if len(container) >= 60 else "none",
            input_kind=input_kind, raw_bytes=len(raw), raw_sha256=common.sha256(raw),
            container_bytes=len(container), container_sha256=common.sha256(container),
            legacy=legacy, stream_mode=stream_mode, source=source, note=note,
            ref_required=ref_required, decode_output=decode_output,
            build_sha256=build_sha, created=now,
        )
        if payload_version is not None:
            entry["payload_version"] = payload_version
        if ref_file is not None:
            entry["ref_file"] = ref_file
        entries.append(entry)
        seen.add(name)

    def keep_existing(name):
        if name in old_manifest and os.path.exists(os.path.join(gdir, old_manifest[name]["file"])):
            entries.append(old_manifest[name])
            seen.add(name)
            return True
        return False

    # 1. golden containers from the current build (one per supported codec alias)
    targets = []
    for entry in reg["codecs"]:
        for alias in entry["cli"]:
            if cli.codec_supported(alias):
                targets.append((alias, entry))
                break
    for entry in reg["formats"]:
        for alias in entry["cli"]:
            if cli.codec_supported(alias):
                targets.append((alias, entry))
                break
    tmpdir = common.tmpdir("rt4-golden-")
    try:
        for alias, entry in targets:
            if alias in ("signal-sf", "sf"):
                continue  # handled explicitly below (SF v2 legacy + SF v3 fixtures)
            kind = common.entry_kind(entry)
            name = "golden_" + alias.replace("-", "_")
            if name in seen:
                continue
            if not args.force and keep_existing(name):
                print(f"keep {name}")
                continue
            if kind == "raw":
                raw = (b"golden wave4 fixture payload " * 80)[:2048]
            else:
                raw, err = formats.generate(kind)
                if err:
                    print(f"skip {alias}: {err}")
                    continue
            container, err, meta = common.encode_entry(cli, alias, entry, raw, tmpdir,
                                                       block_size="1024", threads=2, timeout=60)
            if err:
                print(f"skip {alias}: {err}")
                continue
            try:
                p = ref.parse_container(container)
            except Exception as e:
                print(f"skip {alias}: ref parser rejects: {e}")
                continue
            rd = common.decode_entry(cli, entry, container, tmpdir,
                                     ref_path=meta.get("ref_path"), timeout=60)
            vd, dd = common.classify(rd)
            if vd != "ok":
                print(f"skip {alias}: dec {vd}: {dd}")
                continue
            decoded = rd["stdout"]
            add_fixture(name, container, alias, container[5], kind, decoded,
                        note=f"blocks={len(p['blocks'])} magic={p['first_magic_name']}",
                        ref_required=(entry.get("ref") == "fasta"),
                        decode_output=entry.get("decode_output", ""))
            print(f"golden {alias}: {len(container)} B blocks={len(p['blocks'])} magic={p['first_magic_name']} raw={len(decoded)}")

        # 1b. SF v2 legacy fixture (golden_signal_sf, SF01 v1) is kept as-is
        if "golden_signal_sf" in old_manifest and os.path.exists(
                os.path.join(gdir, old_manifest["golden_signal_sf"]["file"])):
            e = dict(old_manifest["golden_signal_sf"])
            e["legacy"] = True
            e["note"] = "SF v2 ONTR SF01 v1 (decode-only legacy; model embedded)"
            e["payload_version"] = 1
            entries.append(e)
            seen.add("golden_signal_sf")
            print("keep golden_signal_sf (SF v2 legacy)")

        # 1c. explicit SF v3 and FQZ9 v2 fixtures
        by_name = {e["name"]: e for e in reg["codecs"]}
        sf_entry = by_name.get("signal-sf")
        nn_entry = by_name.get("fastq-nn")

        def add_explicit(name, alias, entry, raw, block_size, note, payload_version=None,
                         extra_args=None, legacy=False, check_blocks=None):
            if not args.force and keep_existing(name):
                print(f"keep {name}")
                return
            container, err, meta = common.encode_entry(cli, alias, entry, raw, tmpdir,
                                                       block_size=block_size, threads=2,
                                                       timeout=120, extra_args=extra_args)
            if err:
                print(f"skip {name}: {err}")
                return
            try:
                p = ref.parse_container(container)
            except Exception as e:
                print(f"skip {name}: ref parser rejects: {e}")
                return
            if check_blocks:
                got = [(blk["comp"][:4].decode("latin1"), blk["comp"][4]) for blk in p["blocks"]]
                for want in check_blocks:
                    if want not in got:
                        print(f"skip {name}: missing block {want} in {got[:6]}")
                        return
            rd = common.decode_entry(cli, entry, container, tmpdir,
                                     ref_path=meta.get("ref_path"), timeout=60)
            vd, dd = common.classify(rd)
            if vd != "ok" or rd["stdout"] != raw:
                print(f"skip {name}: dec {vd}: {dd}")
                return
            add_fixture(name, container, alias, container[5], common.entry_kind(entry), raw,
                        legacy=legacy, note=note, payload_version=payload_version)
            print(f"golden {name}: {len(container)} B blocks={len(p['blocks'])} magic={p['first_magic_name']}")

        if sf_entry is not None:
            add_explicit("golden_signal_sf3", "signal-sf", sf_entry,
                         formats.ontr_bytes(2, 16, seed=1), "1024",
                         "SF v3 ONTR SF01 v2 (36-byte header; model embedded)",
                         payload_version=2, check_blocks=[("SF01", 2)])
            pod5_raw = formats.pod5_bytes(
                [[((i * 7 + r * 13) % 400) - 200 for i in range(1024)] for r in range(8)])
            add_explicit("golden_signal_sf3_pod5", "signal-sf", sf_entry, pod5_raw, "8M",
                         "SF v3 POD5 P5MD v2 + SFMD v3 + SFEB v1 + P5SG v2",
                         payload_version=2,
                         check_blocks=[("P5MD", 2), ("SFMD", 3), ("SFEB", 1), ("P5SG", 2)])
        if nn_entry is not None:
            add_explicit("golden_fastq_nn_v2", "fastq-nn", nn_entry,
                         formats.fastq_nn_bytes(8, 256, seed=1), "1024",
                         "FQZ9 v2 chunked archive (--random-access --chunk-bases 1024; 2 chunks)",
                         payload_version=2, extra_args=["--random-access", "--chunk-bases", "1024"],
                         check_blocks=[("FQZ9", 2)])

        # 1d. Wave 4A legacy decode-path fixtures copied from tests/fixtures/legacy
        lm_path = os.path.join(common.ROOT, "tests", "fixtures", "legacy", "manifest.json")
        if os.path.exists(lm_path):
            lm = json.load(open(lm_path))
            lby = {f["name"]: f for f in lm["fixtures"]}
            for lname in LEGACY_4A:
                fx = lby.get(lname)
                if not fx:
                    continue
                name = "legacy_" + lname
                if not args.force and keep_existing(name):
                    print(f"keep {name}")
                    continue
                src = os.path.join(common.ROOT, "tests", "fixtures", "legacy", fx["file"])
                if not os.path.exists(src):
                    print(f"skip {name}: missing {src}")
                    continue
                container = common.read_file(src)
                ref_file = None
                ref_path = None
                if fx.get("ref_required") and fx.get("ref_file"):
                    ref_src = os.path.join(common.ROOT, "tests", "fixtures", "legacy",
                                           fx["ref_file"])
                    ref_file = "legacy_ref.fa"
                    ref_path = os.path.join(gdir, ref_file)
                    common.write_file(ref_path, common.read_file(ref_src))
                dargs = ["dec", "--threads", "2"]
                if ref_path:
                    dargs += ["--ref", ref_path]
                dargs += ["-", "-"]
                r = cli.run(dargs, stdin_data=container, timeout=60)
                v, d = common.classify(r)
                if v != "ok" or common.sha256(r["stdout"]) != fx["raw_sha256"]:
                    print(f"skip {name}: dec {v}: {d}")
                    continue
                add_fixture(name, container, "legacy", fx["codec_id"],
                            fx.get("format", "legacy"), r["stdout"],
                            legacy=fx["legacy"],
                            source=f"tests/fixtures/legacy/{fx['file']}",
                            note=fx.get("notes", ""),
                            ref_required=fx.get("ref_required", False),
                            ref_file=ref_file,
                            payload_version=fx.get("payload_version"))
                print(f"legacy4a {name}: {len(container)} B "
                      f"magic={ref.payload_magic_name(container[56:60])} v{fx.get('payload_version')}")

        # 2. stream-mode variants
        for alias in STREAM_VARIANTS:
            name = "golden_" + alias.replace("-", "_")
            if name not in seen:
                continue
            sname = name + "_stream"
            if not args.force and keep_existing(sname):
                print(f"keep {sname}")
                continue
            container = common.read_file(os.path.join(gdir, name + ".ontz"))
            stream = strip_footer_to_stream(container)
            raw = None
            r = cli.run(["dec", "-", "-"], stdin_data=container, timeout=30)
            if r["rc"] == 0:
                raw = r["stdout"]
            add_fixture(sname, stream, alias, stream[5], "stream", raw or b"",
                        stream_mode=True, note="flags=0 no-index stream-mode container")
            print(f"golden {alias} stream: {len(stream)} B")

        # 3. legacy containers copied from experiments/redteam/build
        for name, rel, note in LEGACY_SOURCES:
            if not args.force and keep_existing(name):
                print(f"keep legacy {name}")
                continue
            src = os.path.join(common.ROOT, rel)
            if not os.path.exists(src):
                print(f"skip legacy {name}: missing {rel}")
                continue
            container = common.read_file(src)
            try:
                p = ref.parse_container(container)
            except Exception as e:
                print(f"skip legacy {name}: ref parser rejects: {e}")
                continue
            r = cli.run(["dec", "--threads", "2", "-", "-"], stdin_data=container, timeout=60)
            v, d = common.classify(r)
            if v != "ok":
                print(f"skip legacy {name}: dec {v}: {d}")
                continue
            add_fixture(name, container, "legacy", p["codec"], "legacy", r["stdout"],
                        legacy=True, source=rel, note=note)
            print(f"legacy {name}: {len(container)} B blocks={len(p['blocks'])} magic={p['first_magic_name']} raw={len(r['stdout'])}")
    finally:
        common.cleanup(tmpdir)

    manifest = dict(schema=1, updated=now, build_sha256=build_sha, fixtures=entries)
    common.write_json(manifest_path, manifest)
    print(f"wrote {manifest_path} ({len(entries)} fixtures)")


if __name__ == "__main__":
    main()
