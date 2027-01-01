#!/usr/bin/env python3
"""Tests for the in-process libontzip (ctypes) backend and CLI fallback.

Run from the repository root::

    python3 -m unittest discover -s python/tests -v

Lib-backend tests skip cleanly when ``build/libontzip.dylib`` (macOS) /
``build/libontzip.so`` (Linux) is absent; build it with ``make lib``. Parity
tests also need the ``ontzip`` CLI (``build/ontzip`` or ``ONTZIP_BIN``).
"""

from __future__ import annotations

import gzip
import hashlib
import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import ontzip  # noqa: E402
from ontzip import (  # noqa: E402
    EncodeResult,
    Ontzip,
    OntzipError,
    OntzipLibraryError,
    OntzipNotFoundError,
    OntzipUnsupportedError,
    VerifyResult,
    find_binary,
    find_library,
)

REPO = Path(__file__).resolve().parents[2]
RAW_FIXTURES = REPO / "tests" / "fixtures" / "legacy" / "raw"
LEGACY_FIXTURES = REPO / "tests" / "fixtures" / "legacy"
MODELS = REPO / "models"

try:
    BINARY = find_binary()
except OntzipNotFoundError:
    BINARY = None

try:
    LIB_PATH = find_library()
except (OntzipLibraryError, OntzipNotFoundError):
    LIB_PATH = None


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def strip_timing(report: dict) -> dict:
    out = dict(report)
    for key in ("encode_ms", "encode_mbps", "elapsed_ms"):
        out.pop(key, None)
    return out


class BackendUnitTests(unittest.TestCase):
    """Backend selection and discovery errors (no library or binary needed)."""

    def test_unknown_backend_raises_value_error(self) -> None:
        with self.assertRaises(ValueError):
            Ontzip(backend="nope")
        with self.assertRaises(ValueError):
            ontzip.encode("in", "out", backend="nope")
        with self.assertRaises(ValueError):
            ontzip.decode("in", backend="nope")
        with self.assertRaises(ValueError):
            ontzip.verify("in", backend="nope")
        with self.assertRaises(ValueError):
            ontzip.info("in", backend="nope")
        with self.assertRaises(ValueError):
            ontzip.run("selftest", backend="nope")

    def test_missing_library_backend_lib_raises(self) -> None:
        env = {k: v for k, v in os.environ.items() if k != "ONTZIP_LIB"}
        with mock.patch.dict(os.environ, env, clear=True):
            with mock.patch.object(
                ontzip._lib, "discover_library", return_value=None
            ):
                with self.assertRaises(OntzipLibraryError) as cm:
                    Ontzip(backend="lib")
                self.assertIsInstance(cm.exception, OntzipError)
                self.assertIsNone(cm.exception.returncode)
                self.assertIn("ONTZIP_LIB", str(cm.exception))
                self.assertIn("make lib", str(cm.exception))
                for call in (
                    lambda: ontzip.encode("in", "out", backend="lib"),
                    lambda: ontzip.decode("in", backend="lib"),
                    lambda: ontzip.verify("in", backend="lib"),
                    lambda: ontzip.info("in", backend="lib"),
                    lambda: find_library(),
                ):
                    with self.assertRaises(OntzipLibraryError):
                        call()

    def test_invalid_env_lib_raises(self) -> None:
        missing = "/nonexistent/libontzip.dylib"
        with mock.patch.dict(os.environ, {"ONTZIP_LIB": missing}):
            with self.assertRaises(OntzipLibraryError) as cm:
                find_library()
            self.assertIn("ONTZIP_LIB", str(cm.exception))
            self.assertIn(missing, str(cm.exception))
            with self.assertRaises(OntzipLibraryError):
                Ontzip()
            with self.assertRaises(OntzipLibraryError):
                Ontzip(backend="auto")
            with self.assertRaises(OntzipLibraryError):
                ontzip.info("whatever.ontz", backend="lib")

    def test_auto_without_binary_or_library_raises(self) -> None:
        env = {
            k: v
            for k, v in os.environ.items()
            if k not in ("ONTZIP_BIN", "ONTZIP_LIB")
        }
        with mock.patch.dict(os.environ, env, clear=True):
            with mock.patch.object(
                ontzip._cli,
                "find_binary",
                side_effect=OntzipNotFoundError(
                    "ontzip binary not found", command=()
                ),
            ):
                with mock.patch.object(
                    ontzip._lib, "discover_library", return_value=None
                ):
                    with self.assertRaises(OntzipNotFoundError):
                        Ontzip()
                    with self.assertRaises(OntzipNotFoundError):
                        ontzip.info("whatever.ontz")
                    with self.assertRaises(OntzipLibraryError):
                        find_library()

    def test_explicit_cli_backend_requires_binary(self) -> None:
        missing = str(REPO / "no-such-ontzip-binary")
        with self.assertRaises(OntzipNotFoundError):
            Ontzip(missing, backend="cli")
        with mock.patch.dict(os.environ, {"ONTZIP_BIN": "/nonexistent/ontzip"}):
            with self.assertRaises(OntzipNotFoundError):
                Ontzip(backend="cli")
            with self.assertRaises(OntzipNotFoundError):
                ontzip.encode("in", "out", backend="cli")


@unittest.skipIf(LIB_PATH is None, "libontzip not built (run `make lib`)")
class LibBackendTests(unittest.TestCase):
    """In-process libontzip backend behaviour (no CLI binary required)."""

    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory(prefix="ontzip-lib-backend-")
        self.addCleanup(self._tmp.cleanup)
        self.tmp = Path(self._tmp.name)
        self.fastq = RAW_FIXTURES / "small.fastq"
        self.raw = self.fastq.read_bytes()

    def test_find_library_and_attributes(self) -> None:
        self.assertEqual(find_library(), LIB_PATH)
        client = Ontzip(backend="lib")
        self.assertEqual(client.backend, "lib")
        self.assertEqual(client.lib_path, LIB_PATH)
        self.assertEqual(client.bin_path, BINARY)
        self.assertIn(LIB_PATH, repr(client))
        with mock.patch.dict(os.environ, {"ONTZIP_LIB": LIB_PATH}):
            self.assertEqual(find_library(), LIB_PATH)
            auto = Ontzip()
            self.assertEqual(auto.backend, "auto")
            self.assertEqual(auto.lib_path, LIB_PATH)

    def test_lib_encode_decode_verify_info_in_process(self) -> None:
        client = Ontzip(backend="lib")
        out = self.tmp / "small.fastq.ontz"
        dec = self.tmp / "decoded.fastq"
        with mock.patch(
            "subprocess.run", side_effect=AssertionError("subprocess spawned")
        ):
            result = client.encode(self.fastq, out, codec="fastq", threads=2)
            self.assertIsInstance(result, EncodeResult)
            self.assertEqual(result.bytes_in, len(self.raw))
            self.assertEqual(result.bytes_out, out.stat().st_size)
            self.assertAlmostEqual(
                result.ratio, result.bytes_in / result.bytes_out, places=12
            )
            self.assertGreaterEqual(result.seconds, 0.0)
            report = json.loads(result.stdout)
            self.assertEqual(report["input"], str(self.fastq))
            self.assertEqual(report["output"], str(out))
            self.assertEqual(report["profile"], "default")
            self.assertEqual(report["format"], "fastq")
            self.assertEqual(report["codec"], "fastq")
            self.assertEqual(report["signal_mode"], "fast")
            self.assertEqual(report["block_size"], 8388608)
            self.assertEqual(report["threads"], 2)
            self.assertEqual(report["raw_bytes"], len(self.raw))
            self.assertEqual(report["comp_bytes"], result.bytes_out)
            self.assertEqual(report["blocks"], 1)
            self.assertEqual(report["ratio"], result.ratio)
            self.assertFalse(report["verified"])
            self.assertEqual(report["index_path"], "")
            self.assertEqual(report["index_records"], 0)
            self.assertEqual(report["index_bytes"], 0)

            decoded_path = client.decode(out, dec)
            self.assertEqual(decoded_path, str(dec))
            self.assertEqual(dec.read_bytes(), self.raw)
            self.assertEqual(client.decode(out), self.raw)
            self.assertEqual(client.decode(out, "-"), self.raw)

            v = client.verify(out)
            self.assertIsInstance(v, VerifyResult)
            self.assertTrue(v.ok)
            self.assertEqual(v.blocks, 1)
            self.assertEqual(v.blocks_ok, 1)
            self.assertEqual(v.blocks_failed, 0)
            self.assertEqual(v.raw_bytes, len(self.raw))
            self.assertEqual(v.first_error, "")
            vdoc = json.loads(v.stdout)
            self.assertTrue(vdoc["ok"])
            self.assertEqual(vdoc["file"], str(out))
            self.assertEqual(vdoc["blocks"], 1)
            self.assertEqual(vdoc["raw_bytes"], len(self.raw))

            meta = client.info(out)
            self.assertEqual(meta["schema"], "ontzip.info.v1")
            self.assertEqual(meta["container"]["codec"], "fastq")
            self.assertEqual(meta["block_count"], 1)
            self.assertEqual(meta["raw_bytes"], len(self.raw))
            self.assertEqual(meta["file"], str(out))

    def test_auto_uses_lib_when_available(self) -> None:
        client = Ontzip()
        self.assertEqual(client.backend, "auto")
        self.assertEqual(client.lib_path, LIB_PATH)
        out = self.tmp / "auto.ontz"
        with mock.patch(
            "subprocess.run", side_effect=AssertionError("subprocess spawned")
        ):
            result = ontzip.encode(self.fastq, out, codec="fastq")
            self.assertEqual(result.bytes_in, len(self.raw))
            self.assertEqual(ontzip.decode(out), self.raw)
            self.assertTrue(ontzip.verify(out).ok)
            self.assertEqual(ontzip.info(out)["schema"], "ontzip.info.v1")
            self.assertEqual(client.decode(out), self.raw)

    def test_auto_falls_back_when_library_absent(self) -> None:
        env = {k: v for k, v in os.environ.items() if k != "ONTZIP_LIB"}
        with mock.patch.dict(os.environ, env, clear=True):
            with mock.patch.object(
                ontzip._lib, "discover_library", return_value=None
            ):
                target = ontzip._cli._resolve_target("auto")
                self.assertIsNone(target.lib)
                if BINARY is None:
                    with self.assertRaises(OntzipNotFoundError):
                        Ontzip()
                    return
                client = Ontzip()
                self.assertEqual(client.backend, "auto")
                self.assertIsNone(client.lib_path)
                self.assertEqual(client.bin_path, BINARY)
                out = self.tmp / "cli-fallback.ontz"
                result = ontzip.encode(self.fastq, out, codec="fastq")
                self.assertEqual(result.bytes_in, len(self.raw))
                self.assertEqual(ontzip.decode(out), self.raw)
                self.assertTrue(ontzip.verify(out).ok)
                self.assertEqual(ontzip.info(out)["schema"], "ontzip.info.v1")

    def test_lib_backend_rejects_cli_only_features(self) -> None:
        client = Ontzip(backend="lib")
        out = self.tmp / "x.ontz"
        cases = [
            lambda: client.encode(self.fastq, out, block_size=65536),
            lambda: client.encode(self.fastq, out, extra_args=("--verify",)),
            lambda: client.encode(self.fastq, "-"),
            lambda: client.encode("-", out),
            lambda: client.encode(self.fastq, out, timeout=5.0),
            lambda: client.decode(self.fastq, timeout=5.0),
            lambda: client.verify(self.fastq, timeout=5.0),
            lambda: client.info(self.fastq, timeout=5.0),
            lambda: client.info(self.fastq, json=False),
            lambda: client.index_build(self.fastq),
            lambda: client.get_record(self.fastq, 0),
            lambda: client.get_region(self.fastq, "chr1", 0, 10),
            lambda: client.get_block(self.fastq, 0),
            lambda: client.run("selftest"),
            lambda: client.verify("-"),
            lambda: ontzip.run("selftest", backend="lib"),
            lambda: ontzip.index_build(str(self.fastq), backend="lib"),
            lambda: ontzip.get_block(str(self.fastq), 0, backend="lib"),
        ]
        for call in cases:
            with self.assertRaises(OntzipUnsupportedError):
                call()

        for legacy in ("bam1.ontz", "pod5_fb.ontz", "sf3_pod5.ontz"):
            path = LEGACY_FIXTURES / legacy
            if path.is_file():
                with self.subTest(legacy=legacy):
                    with self.assertRaises(OntzipUnsupportedError):
                        client.decode(path)

    def test_lib_backend_errors(self) -> None:
        client = Ontzip(backend="lib")
        out = self.tmp / "err.ontz"
        with self.assertRaises(OntzipError) as cm:
            client.encode(self.fastq, out, codec="nope")
        self.assertEqual(cm.exception.returncode, 2)
        self.assertIn("unknown codec: nope", cm.exception.stderr)
        self.assertIn("nope", str(cm.exception))
        self.assertEqual(cm.exception.command[0], LIB_PATH)
        self.assertFalse(out.exists())

        with self.assertRaises(OntzipError) as cm:
            client.encode(self.tmp / "missing.fastq", out, codec="fastq")
        self.assertEqual(cm.exception.returncode, 1)
        self.assertEqual(cm.exception.stderr, "ontzip: I/O error")
        self.assertFalse(out.exists())

        copy = self.tmp / "copy.fastq"
        copy.write_bytes(self.raw)
        with self.assertRaises(OntzipError) as cm:
            client.encode(copy, copy, codec="fastq")
        self.assertEqual(cm.exception.returncode, 2)
        self.assertIn("input and output are the same file", cm.exception.stderr)
        self.assertEqual(copy.read_bytes(), self.raw)

        for bad in (0, 999):
            with self.assertRaises(OntzipError) as cm:
                client.encode(self.fastq, out, codec="fastq", threads=bad)
            self.assertEqual(cm.exception.returncode, 2)
            self.assertIn(f"threads out of range (1..64): {bad}", cm.exception.stderr)

        with self.assertRaises(OntzipError) as cm:
            client.decode(self.tmp / "missing.ontz", self.tmp / "x.out")
        self.assertEqual(cm.exception.returncode, 1)
        self.assertIn("I/O error", cm.exception.stderr)
        with self.assertRaises(OntzipError) as cm:
            client.decode(self.tmp / "missing.ontz")
        self.assertEqual(cm.exception.returncode, 1)
        self.assertIn("I/O error", cm.exception.stderr)

        with self.assertRaises(OntzipError) as cm:
            client.verify(self.tmp / "missing.ontz")
        self.assertEqual(cm.exception.returncode, 1)
        self.assertIn("I/O error", cm.exception.stderr)
        with self.assertRaises(OntzipError) as cm:
            client.info(self.tmp / "missing.ontz")
        self.assertEqual(cm.exception.returncode, 1)
        self.assertIn("I/O error", cm.exception.stderr)

        garbage = self.tmp / "garbage.ontz"
        garbage.write_bytes(b"not an ontz container" * 8)
        for call in (
            lambda: client.decode(garbage),
            lambda: client.decode(garbage, self.tmp / "g.out"),
            lambda: client.verify(garbage),
            lambda: client.info(garbage),
        ):
            with self.assertRaises(OntzipError) as cm:
                call()
            self.assertEqual(cm.exception.returncode, 1)
            self.assertIn("codec error", cm.exception.stderr)

        good = self.tmp / "good.ontz"
        client.encode(self.fastq, good, codec="fastq")
        corrupt = self.tmp / "corrupt.ontz"
        data = bytearray(good.read_bytes())
        data[100] ^= 0xFF
        corrupt.write_bytes(bytes(data))
        v = client.verify(corrupt)
        self.assertFalse(v.ok)
        self.assertEqual(v.blocks, 1)
        self.assertEqual(v.blocks_ok, 0)
        self.assertEqual(v.blocks_failed, 1)
        self.assertEqual(v.raw_bytes, 0)
        self.assertEqual(v.first_error, "checksum_mismatch")
        vdoc = json.loads(v.stdout)
        self.assertFalse(vdoc["ok"])
        self.assertEqual(vdoc["first_error"], "checksum_mismatch")
        with self.assertRaises(OntzipError) as cm:
            client.decode(corrupt)
        self.assertEqual(cm.exception.returncode, 1)
        self.assertIn("codec error", cm.exception.stderr)

    def test_lib_backend_without_binary(self) -> None:
        missing_bin = OntzipNotFoundError("ontzip binary not found", command=())
        with mock.patch.dict(os.environ, {"ONTZIP_LIB": LIB_PATH}):
            with mock.patch.object(
                ontzip._cli, "find_binary", side_effect=missing_bin
            ):
                client = Ontzip(backend="lib")
                self.assertIsNone(client.bin_path)
                self.assertEqual(client.lib_path, LIB_PATH)
                out = self.tmp / "nobin.ontz"
                with mock.patch(
                    "subprocess.run",
                    side_effect=AssertionError("subprocess spawned"),
                ):
                    client.encode(self.fastq, out, codec="fastq")
                    self.assertEqual(client.decode(out), self.raw)
                    self.assertTrue(client.verify(out).ok)
                    self.assertEqual(
                        client.info(out)["schema"], "ontzip.info.v1"
                    )
                    auto = Ontzip()
                    self.assertIsNone(auto.bin_path)
                    self.assertEqual(auto.lib_path, LIB_PATH)
                    auto_out = self.tmp / "nobin-auto.ontz"
                    ontzip.encode(self.fastq, auto_out, codec="fastq")
                    self.assertEqual(ontzip.decode(auto_out), self.raw)
                with self.assertRaises(OntzipUnsupportedError):
                    client.run("selftest")
                with self.assertRaises(OntzipNotFoundError):
                    ontzip.run("selftest", backend="auto")


@unittest.skipIf(
    LIB_PATH is None or BINARY is None,
    "libontzip or ontzip CLI not built",
)
class LibParityTests(unittest.TestCase):
    """Byte-for-byte parity between the lib backend and the CLI."""

    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory(prefix="ontzip-lib-parity-")
        self.addCleanup(self._tmp.cleanup)
        self.tmp = Path(self._tmp.name)
        self.cli = Ontzip(BINARY, backend="cli")
        self.lib = Ontzip(backend="lib")
        self.auto = Ontzip()

    def test_encode_decode_verify_info_parity(self) -> None:
        gz = self.tmp / "small.fastq.gz"
        gz.write_bytes(gzip.compress((RAW_FIXTURES / "small.fastq").read_bytes()))
        cases = [
            ("fastq", "fastq", RAW_FIXTURES / "small.fastq", None, None, 2),
            ("fastq-auto", "auto", RAW_FIXTURES / "small.fastq", None, None, None),
            ("signal", "signal", RAW_FIXTURES / "small.ontr", None, None, 2),
            ("signal-scm2", "signal-scm2", RAW_FIXTURES / "small.ontr", None, None, 2),
            ("vcf", "vcf", RAW_FIXTURES / "small.vcf", None, None, 2),
            ("bed", "bed", RAW_FIXTURES / "small.bed", None, None, 2),
            ("bam", "bam", RAW_FIXTURES / "sample.raw.bam", RAW_FIXTURES / "ref.fa", None, 2),
            ("bam2", "bam2", RAW_FIXTURES / "sample.raw.bam", RAW_FIXTURES / "ref.fa", None, 2),
            ("cram", "cram", RAW_FIXTURES / "sample.raw.bam", RAW_FIXTURES / "ref.fa", None, 2),
            ("pod5", "pod5", RAW_FIXTURES / "tiny_vbz.pod5", None, None, 2),
            ("fast5", "fast5", RAW_FIXTURES / "tiny_fast5.fast5", None, None, 2),
            ("slow5", "slow5", RAW_FIXTURES / "tiny_slow5.slow5", None, None, 2),
            ("fastq-nn", "fastq-nn", RAW_FIXTURES / "tiny_fqz9.fastq", None, None, 2),
            ("fastq-cons", "fastq-cons", RAW_FIXTURES / "tiny_fqz6.fastq", None, None, 2),
            ("store", "store", RAW_FIXTURES / "small.fastq", None, None, 2),
            ("delta", "delta", RAW_FIXTURES / "small.ontr", None, None, 2),
            ("ref-fastq", "fastq", RAW_FIXTURES / "small_ref.fastq", RAW_FIXTURES / "ref.fa", None, 2),
            ("signal-sf", "signal-sf", RAW_FIXTURES / "small.ontr", None, MODELS / "model_uhr_fast64.sfm", 2),
            ("fast5-sf", "fast5-sf", RAW_FIXTURES / "tiny_fast5.fast5", None, MODELS / "model_paf_fast5_fast64.sfm", 2),
            ("slow5-sf", "slow5-sf", RAW_FIXTURES / "tiny_slow5.slow5", None, MODELS / "model_paf_blow5_fast64.sfm", 2),
            ("gz-fastq", "auto", gz, None, None, 2),
        ]
        buffer_unsupported = {"bam", "bam2", "cram", "pod5"}
        for name, codec, src, ref, model, threads in cases:
            with self.subTest(case=name):
                cli_out = self.tmp / f"{name}.cli.ontz"
                lib_out = self.tmp / f"{name}.lib.ontz"
                cli_res = self.cli.encode(
                    src, cli_out, codec=codec, threads=threads, ref=ref, model=model
                )
                lib_res = self.lib.encode(
                    src, lib_out, codec=codec, threads=threads, ref=ref, model=model
                )
                self.assertEqual(sha256_file(lib_out), sha256_file(cli_out))
                self.assertEqual(lib_res.bytes_in, cli_res.bytes_in)
                self.assertEqual(lib_res.bytes_out, cli_res.bytes_out)
                self.assertEqual(lib_res.ratio, cli_res.ratio)
                self.assertGreaterEqual(lib_res.seconds, 0.0)
                lib_rep = strip_timing(json.loads(lib_res.stdout))
                cli_rep = strip_timing(json.loads(cli_res.stdout))
                lib_rep["output"] = cli_rep["output"]
                self.assertEqual(lib_rep, cli_rep)

                lib_v = self.lib.verify(lib_out, ref=ref)
                cli_v = self.cli.verify(cli_out, ref=ref)
                self.assertTrue(lib_v.ok)
                self.assertEqual(
                    (lib_v.ok, lib_v.blocks, lib_v.blocks_ok, lib_v.blocks_failed,
                     lib_v.raw_bytes, lib_v.first_error),
                    (cli_v.ok, cli_v.blocks, cli_v.blocks_ok, cli_v.blocks_failed,
                     cli_v.raw_bytes, cli_v.first_error),
                )
                lib_vdoc = strip_timing(json.loads(lib_v.stdout))
                cli_vdoc = strip_timing(json.loads(cli_v.stdout))
                lib_vdoc["file"] = cli_vdoc["file"]
                self.assertEqual(lib_vdoc, cli_vdoc)

                lib_info = self.lib.info(lib_out)
                cli_info = self.cli.info(cli_out)
                if "file" in lib_info and "file" in cli_info:
                    lib_info["file"] = cli_info["file"]
                self.assertEqual(lib_info, cli_info)

                src_bytes = src.read_bytes()
                expected = (
                    gzip.decompress(src_bytes) if name == "gz-fastq" else src_bytes
                )
                dec = self.tmp / f"{name}.lib.out"
                self.assertEqual(self.lib.decode(lib_out, dec, ref=ref), str(dec))
                cli_dec = self.tmp / f"{name}.cli.out"
                self.assertEqual(self.cli.decode(cli_out, cli_dec, ref=ref), str(cli_dec))
                self.assertEqual(dec.read_bytes(), cli_dec.read_bytes())
                if name != "cram":
                    self.assertEqual(dec.read_bytes(), expected)
                decoded = cli_dec.read_bytes()
                if name in buffer_unsupported:
                    with self.assertRaises(OntzipUnsupportedError):
                        self.lib.decode(lib_out, ref=ref)
                    self.assertEqual(self.auto.decode(lib_out, ref=ref), decoded)
                else:
                    self.assertEqual(self.lib.decode(lib_out, ref=ref), decoded)
                    self.assertEqual(self.lib.decode(lib_out, "-", ref=ref), decoded)

    def test_verify_corrupt_and_missing_parity(self) -> None:
        cli_out = self.tmp / "fastq.cli.ontz"
        lib_out = self.tmp / "fastq.lib.ontz"
        self.cli.encode(RAW_FIXTURES / "small.fastq", cli_out, codec="fastq")
        self.lib.encode(RAW_FIXTURES / "small.fastq", lib_out, codec="fastq")

        for path in (cli_out, lib_out):
            data = bytearray(path.read_bytes())
            data[100] ^= 0xFF
            path.write_bytes(bytes(data))
        lib_v = self.lib.verify(lib_out)
        cli_v = self.cli.verify(cli_out)
        self.assertFalse(lib_v.ok)
        self.assertEqual(
            (lib_v.ok, lib_v.blocks, lib_v.blocks_ok, lib_v.blocks_failed,
             lib_v.raw_bytes, lib_v.first_error),
            (cli_v.ok, cli_v.blocks, cli_v.blocks_ok, cli_v.blocks_failed,
             cli_v.raw_bytes, cli_v.first_error),
        )
        self.assertEqual(lib_v.first_error, "checksum_mismatch")
        lib_vdoc = strip_timing(json.loads(lib_v.stdout))
        cli_vdoc = strip_timing(json.loads(cli_v.stdout))
        lib_vdoc["file"] = cli_vdoc["file"]
        self.assertEqual(lib_vdoc, cli_vdoc)

        pod5_cli = self.tmp / "pod5.cli.ontz"
        pod5_lib = self.tmp / "pod5.lib.ontz"
        self.cli.encode(RAW_FIXTURES / "tiny_vbz.pod5", pod5_cli, codec="pod5")
        self.lib.encode(RAW_FIXTURES / "tiny_vbz.pod5", pod5_lib, codec="pod5")
        for path in (pod5_cli, pod5_lib):
            data = bytearray(path.read_bytes())
            data[len(data) // 2] ^= 0x5A
            path.write_bytes(bytes(data))
        cli_v = self.cli.verify(pod5_cli)
        auto_v = self.auto.verify(pod5_lib)
        self.assertFalse(cli_v.ok)
        self.assertEqual(cli_v.blocks, 2)
        self.assertEqual(cli_v.blocks_ok, 1)
        self.assertEqual(cli_v.blocks_failed, 1)
        self.assertGreater(cli_v.raw_bytes, 0)
        self.assertEqual(
            (auto_v.ok, auto_v.blocks, auto_v.blocks_ok, auto_v.blocks_failed,
             auto_v.raw_bytes, auto_v.first_error),
            (cli_v.ok, cli_v.blocks, cli_v.blocks_ok, cli_v.blocks_failed,
             cli_v.raw_bytes, cli_v.first_error),
        )
        lib_v = self.lib.verify(pod5_lib)
        self.assertFalse(lib_v.ok)
        self.assertEqual(lib_v.blocks, 2)
        self.assertEqual(lib_v.blocks_ok, 1)
        self.assertEqual(lib_v.blocks_failed, 1)
        self.assertEqual(lib_v.raw_bytes, 0)
        self.assertEqual(lib_v.first_error, "checksum_mismatch")

        missing = self.tmp / "missing.ontz"
        for verify in (self.lib.verify, self.cli.verify):
            with self.assertRaises(OntzipError) as cm:
                verify(missing)
            self.assertEqual(cm.exception.returncode, 1)
            self.assertIn("I/O error", cm.exception.stderr)
        garbage = self.tmp / "garbage.ontz"
        garbage.write_bytes(b"garbage garbage garbage" * 4)
        for verify in (self.lib.verify, self.cli.verify):
            with self.assertRaises(OntzipError) as cm:
                verify(garbage)
            self.assertEqual(cm.exception.returncode, 1)
            self.assertIn("codec error", cm.exception.stderr)

        bam_cli = self.tmp / "bam.cli.ontz"
        bam_lib = self.tmp / "bam.lib.ontz"
        ref = RAW_FIXTURES / "ref.fa"
        self.cli.encode(
            RAW_FIXTURES / "sample.raw.bam", bam_cli, codec="bam", ref=ref
        )
        self.lib.encode(
            RAW_FIXTURES / "sample.raw.bam", bam_lib, codec="bam", ref=ref
        )
        lib_v = self.lib.verify(bam_lib)
        cli_v = self.cli.verify(bam_cli)
        self.assertFalse(lib_v.ok)
        self.assertEqual(
            (lib_v.ok, lib_v.blocks, lib_v.blocks_ok, lib_v.blocks_failed,
             lib_v.raw_bytes, lib_v.first_error),
            (cli_v.ok, cli_v.blocks, cli_v.blocks_ok, cli_v.blocks_failed,
             cli_v.raw_bytes, cli_v.first_error),
        )
        self.assertEqual(lib_v.first_error, "invalid: bam ref map")

    def test_auto_fallback_matches_cli(self) -> None:
        src = RAW_FIXTURES / "small.fastq"
        cli_out = self.tmp / "opts.cli.ontz"
        auto_out = self.tmp / "opts.auto.ontz"
        kwargs = dict(
            codec="fastq",
            threads=1,
            block_size=65536,
            extra_args=("--verify",),
        )
        cli_res = self.cli.encode(src, cli_out, **kwargs)
        auto_res = self.auto.encode(src, auto_out, **kwargs)
        self.assertEqual(sha256_file(auto_out), sha256_file(cli_out))
        self.assertEqual(auto_res.bytes_in, cli_res.bytes_in)
        self.assertEqual(auto_res.bytes_out, cli_res.bytes_out)
        self.assertEqual(auto_res.ratio, cli_res.ratio)
        a = strip_timing(json.loads(auto_res.stdout))
        b = strip_timing(json.loads(cli_res.stdout))
        a["output"] = b["output"]
        self.assertEqual(a, b)
        self.assertEqual(a["block_size"], 65536)
        self.assertTrue(a["verified"])

        plain_cli = self.tmp / "plain.cli.ontz"
        self.cli.encode(src, plain_cli, codec="fastq")
        timeout_out = self.tmp / "timeout.auto.ontz"
        auto_res = self.auto.encode(src, timeout_out, codec="fastq", timeout=30.0)
        self.assertEqual(sha256_file(timeout_out), sha256_file(plain_cli))
        self.assertEqual(auto_res.bytes_out, timeout_out.stat().st_size)

        self.assertEqual(
            self.auto.info(cli_out, json=False),
            self.cli.info(cli_out, json=False),
        )
        self.assertEqual(
            self.auto.decode(cli_out, timeout=30.0),
            src.read_bytes(),
        )
        auto_v = self.auto.verify(cli_out, timeout=30.0)
        cli_v = self.cli.verify(cli_out)
        self.assertEqual(
            (auto_v.ok, auto_v.blocks, auto_v.raw_bytes, auto_v.first_error),
            (cli_v.ok, cli_v.blocks, cli_v.raw_bytes, cli_v.first_error),
        )

        for bad in (0, 999):
            with self.assertRaises(OntzipError) as cm:
                self.auto.encode(src, self.tmp / "bad.ontz", codec="fastq", threads=bad)
            self.assertEqual(cm.exception.returncode, 2)
            self.assertIn(f"threads out of range (1..64): {bad}", cm.exception.stderr)

    def test_module_level_backend_keywords(self) -> None:
        src = RAW_FIXTURES / "small.fastq"
        raw = src.read_bytes()
        lib_out = self.tmp / "m.lib.ontz"
        cli_out = self.tmp / "m.cli.ontz"
        r_lib = ontzip.encode(src, lib_out, codec="fastq", backend="lib")
        r_cli = ontzip.encode(src, cli_out, codec="fastq", backend="cli")
        self.assertEqual(sha256_file(lib_out), sha256_file(cli_out))
        self.assertEqual(r_lib.bytes_out, r_cli.bytes_out)
        self.assertEqual(ontzip.decode(lib_out, backend="lib"), raw)
        self.assertEqual(ontzip.decode(cli_out, backend="cli"), raw)
        self.assertTrue(ontzip.verify(lib_out, backend="lib").ok)
        self.assertTrue(ontzip.verify(cli_out, backend="cli").ok)
        lib_info = ontzip.info(lib_out, backend="lib")
        cli_info = ontzip.info(cli_out, backend="cli")
        lib_info["file"] = cli_info["file"]
        self.assertEqual(lib_info, cli_info)
        self.assertEqual(ontzip.run("selftest", backend="cli").returncode, 0)
        with self.assertRaises(OntzipUnsupportedError):
            ontzip.run("selftest", backend="lib")
        with self.assertRaises(OntzipUnsupportedError):
            ontzip.index_build(str(lib_out), backend="lib")

    def test_explicit_cli_backend_uses_subprocess(self) -> None:
        client = Ontzip(BINARY, backend="cli")
        self.assertEqual(client.backend, "cli")
        self.assertIsNone(client.lib_path)
        self.assertEqual(client.bin_path, BINARY)
        out = self.tmp / "explicit-cli.ontz"
        with mock.patch(
            "subprocess.run", wraps=subprocess.run
        ) as run_mock:
            result = client.encode(RAW_FIXTURES / "small.fastq", out, codec="fastq")
            self.assertGreaterEqual(run_mock.call_count, 1)
        self.assertEqual(result.bytes_in, (RAW_FIXTURES / "small.fastq").stat().st_size)
        self.assertEqual(client.decode(out), (RAW_FIXTURES / "small.fastq").read_bytes())
        self.assertTrue(client.verify(out).ok)
        self.assertEqual(client.info(out)["schema"], "ontzip.info.v1")


if __name__ == "__main__":
    unittest.main(verbosity=2)
