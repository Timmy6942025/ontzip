#!/usr/bin/env python3
"""Build the Wave 4 golden fixture set for cross-version compatibility.

Writes small containers (< 100 KB each) into golden/ plus golden/manifest.json:
  - one golden container per supported codec alias (encoded by the current build)
  - curated legacy containers copied from experiments/redteam/build (SKAL, SEDG,
    SDW1, SLVL, SFSH, FQZ1, STORE) with their decoded raw SHA-256
  - stream-mode (flags=0, no index) variants of a few golden containers

Usage: gen_golden.py [--bin PATH] [--force]
"""
import argparse
import datetime
import json
import os
import shutil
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
    now = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")

    def add_fixture(name, container, alias, codec_id, input_kind, raw, legacy=False,
                    stream_mode=False, source=None, note="", ref_required=False,
                    decode_output=""):
        path = os.path.join(gdir, name + ".ontz")
        common.write_file(path, container)
        entries.append(dict(
            name=name, file=name + ".ontz", codec_alias=alias, codec_id=codec_id,
            payload_magic=ref.payload_magic_name(container[56:60]) if len(container) >= 60 else "none",
            input_kind=input_kind, raw_bytes=len(raw), raw_sha256=common.sha256(raw),
            container_bytes=len(container), container_sha256=common.sha256(container),
            legacy=legacy, stream_mode=stream_mode, source=source, note=note,
            ref_required=ref_required, decode_output=decode_output,
            build_sha256=build_sha, created=now,
        ))

    # 1. golden containers from the current build (one per supported codec alias)
    seen = set()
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
            kind = common.entry_kind(entry)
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
            name = "golden_" + alias.replace("-", "_")
            if name in seen:
                continue
            seen.add(name)
            add_fixture(name, container, alias, container[5], kind, decoded,
                        note=f"blocks={len(p['blocks'])} magic={p['first_magic_name']}",
                        ref_required=(entry.get("ref") == "fasta"),
                        decode_output=entry.get("decode_output", ""))
            print(f"golden {alias}: {len(container)} B blocks={len(p['blocks'])} magic={p['first_magic_name']} raw={len(decoded)}")
    finally:
        common.cleanup(tmpdir)

    # 2. stream-mode variants
    for alias in STREAM_VARIANTS:
        name = "golden_" + alias.replace("-", "_")
        if name not in seen:
            continue
        container = common.read_file(os.path.join(gdir, name + ".ontz"))
        stream = strip_footer_to_stream(container)
        raw = None
        r = cli.run(["dec", "-", "-"], stdin_data=container, timeout=30)
        if r["rc"] == 0:
            raw = r["stdout"]
        add_fixture(name + "_stream", stream, alias, stream[5], "stream", raw or b"",
                    stream_mode=True, note="flags=0 no-index stream-mode container")
        print(f"golden {alias} stream: {len(stream)} B")

    # 3. legacy containers copied from experiments/redteam/build
    for name, rel, note in LEGACY_SOURCES:
        src = os.path.join(common.ROOT, rel)
        if not os.path.exists(src):
            existing = os.path.join(gdir, name + ".ontz")
            if os.path.exists(existing) and name in old_manifest:
                entries.append(old_manifest[name])
                print(f"keep legacy {name}: source missing, reusing existing fixture")
            else:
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

    manifest = dict(schema=1, updated=now, build_sha256=build_sha, fixtures=entries)
    common.write_json(manifest_path, manifest)
    print(f"wrote {manifest_path} ({len(entries)} fixtures)")


if __name__ == "__main__":
    main()
