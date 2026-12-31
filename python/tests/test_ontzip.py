"""Unit tests for the ontzip Python package.

Run from the repository root::

    python3 -m unittest discover -s python/tests -v

or::

    PYTHONPATH=python python3 -m unittest discover -s python/tests -v

Binary-backed tests use the tiny fixtures under ``tests/fixtures`` and the
repository build at ``build/ontzip`` (or ``$ONTZIP_BIN`` / ``ontzip`` on
``PATH``). They skip cleanly when no executable can be found.
"""

from __future__ import annotations

import json
import os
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
    OntzipNotFoundError,
    OntzipTimeoutError,
    VerifyResult,
    find_binary,
)

REPO = Path(__file__).resolve().parents[2]
RAW_FIXTURES = REPO / "tests" / "fixtures" / "legacy" / "raw"
POD5_FIXTURES = REPO / "tests" / "fixtures" / "pod5"

try:
    BINARY = find_binary()
except OntzipNotFoundError:
    BINARY = None


class DiscoveryTests(unittest.TestCase):
    """Binary discovery and error types (no binary required)."""

    def test_explicit_missing_binary_raises(self) -> None:
        missing = str(REPO / "no-such-ontzip-binary")
        with self.assertRaises(OntzipNotFoundError) as cm:
            Ontzip(missing)
        self.assertIsInstance(cm.exception, OntzipError)
        self.assertIsNone(cm.exception.returncode)
        self.assertIn(missing, str(cm.exception))

    def test_env_missing_binary_raises(self) -> None:
        with mock.patch.dict(os.environ, {"ONTZIP_BIN": "/nonexistent/ontzip"}):
            with self.assertRaises(OntzipNotFoundError) as cm:
                find_binary()
            self.assertIsInstance(cm.exception, OntzipError)
            self.assertIsNone(cm.exception.returncode)
            self.assertIn("ONTZIP_BIN", str(cm.exception))
            with self.assertRaises(OntzipError):
                ontzip.info("whatever.ontz")
            with self.assertRaises(OntzipError):
                Ontzip()

    def test_no_binary_anywhere_raises(self) -> None:
        env = {k: v for k, v in os.environ.items() if k != "ONTZIP_BIN"}
        with mock.patch.dict(os.environ, env, clear=True):
            with mock.patch.object(ontzip._cli.shutil, "which", return_value=None):
                with mock.patch.object(
                    ontzip._cli, "__file__", "/nonexistent/python/ontzip/_cli.py"
                ):
                    with self.assertRaises(OntzipNotFoundError) as cm:
                        find_binary()
        self.assertIn("not found", str(cm.exception))

    @unittest.skipIf(BINARY is None, "ontzip binary not found")
    def test_env_override_used(self) -> None:
        with mock.patch.dict(os.environ, {"ONTZIP_BIN": BINARY}):
            self.assertEqual(find_binary(), BINARY)
            client = Ontzip()
            self.assertEqual(client.bin_path, BINARY)
            self.assertIn(BINARY, repr(client))


@unittest.skipIf(BINARY is None, "ontzip binary not found")
class BinaryTests(unittest.TestCase):
    """End-to-end tests against the built ontzip executable and tiny fixtures."""

    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory(prefix="ontzip-py-test-")
        self.addCleanup(self._tmp.cleanup)
        self.tmp = Path(self._tmp.name)
        self.raw_fastq = (RAW_FIXTURES / "small.fastq").read_bytes()

    def _encode_fastq(self, name: str = "small.fastq.ontz", **kwargs) -> tuple[Path, EncodeResult]:
        out = self.tmp / name
        result = ontzip.encode(RAW_FIXTURES / "small.fastq", out, codec="fastq", **kwargs)
        return out, result

    def test_encode_result_and_fastq_roundtrip(self) -> None:
        out, result = self._encode_fastq()
        self.assertIsInstance(result, EncodeResult)
        self.assertEqual(result.bytes_in, len(self.raw_fastq))
        self.assertEqual(result.bytes_out, out.stat().st_size)
        self.assertAlmostEqual(
            result.ratio, result.bytes_in / result.bytes_out, places=6
        )
        self.assertGreaterEqual(result.seconds, 0.0)
        report = json.loads(result.stdout)
        self.assertEqual(report["codec"], "fastq")
        self.assertEqual(report["raw_bytes"], len(self.raw_fastq))
        self.assertEqual(report["comp_bytes"], result.bytes_out)

        decoded_path = ontzip.decode(out, self.tmp / "decoded.fastq")
        self.assertEqual(decoded_path, str(self.tmp / "decoded.fastq"))
        self.assertEqual(Path(decoded_path).read_bytes(), self.raw_fastq)

        decoded_bytes = ontzip.decode(out)
        self.assertIsInstance(decoded_bytes, bytes)
        self.assertEqual(decoded_bytes, self.raw_fastq)
        self.assertEqual(ontzip.decode(out, "-"), self.raw_fastq)

    def test_roundtrip_formats(self) -> None:
        ref = RAW_FIXTURES / "ref.fa"
        cases = [
            ("small.ontr", "auto", {}, {}),
            ("small.vcf", "vcf", {}, {}),
            ("small.bed", "bed", {}, {}),
            ("tiny_vbz.pod5", "pod5", {}, {}),
            ("sample.raw.bam", "bam", {"ref": ref}, {"ref": ref}),
        ]
        for name, codec, enc_kwargs, dec_kwargs in cases:
            with self.subTest(fixture=name, codec=codec):
                if name == "tiny_vbz.pod5":
                    src = POD5_FIXTURES / name
                else:
                    src = RAW_FIXTURES / name
                raw = src.read_bytes()
                container = self.tmp / f"{name}.ontz"
                result = ontzip.encode(src, container, codec=codec, **enc_kwargs)
                self.assertEqual(result.bytes_in, len(raw))
                self.assertEqual(result.bytes_out, container.stat().st_size)
                decoded = ontzip.decode(container, **dec_kwargs)
                self.assertEqual(decoded, raw)
                self.assertTrue(ontzip.verify(container, ref=dec_kwargs.get("ref")).ok)

    def test_stdin_stdout_paths(self) -> None:
        container = self.tmp / "stdin.ontz"
        proc = ontzip.run(
            "enc", "--codec", "fastq", "--json", "-", str(container),
            input=self.raw_fastq,
        )
        self.assertEqual(proc.returncode, 0)
        report = json.loads(proc.stdout)
        self.assertEqual(report["raw_bytes"], len(self.raw_fastq))
        self.assertEqual(ontzip.decode(container), self.raw_fastq)

        proc2 = ontzip.run(
            "enc", "--codec", "fastq", "--json", str(RAW_FIXTURES / "small.fastq"), "-"
        )
        self.assertEqual(proc2.returncode, 0)
        report2 = json.loads(proc2.stderr.decode())
        self.assertEqual(report2["comp_bytes"], len(proc2.stdout))
        container2 = self.tmp / "stdout.ontz"
        container2.write_bytes(proc2.stdout)
        self.assertEqual(ontzip.decode(container2), self.raw_fastq)

        decoded_file = self.tmp / "from_stdin.fastq"
        proc3 = ontzip.run("dec", "-", str(decoded_file), input=proc2.stdout)
        self.assertEqual(proc3.returncode, 0)
        self.assertEqual(decoded_file.read_bytes(), self.raw_fastq)

    def test_verify_ok_corrupt_and_missing(self) -> None:
        container, _ = self._encode_fastq()
        result = ontzip.verify(container)
        self.assertIsInstance(result, VerifyResult)
        self.assertTrue(result.ok)
        self.assertEqual(result.blocks, 1)
        self.assertEqual(result.blocks_ok, 1)
        self.assertEqual(result.blocks_failed, 0)
        self.assertEqual(result.raw_bytes, len(self.raw_fastq))
        self.assertEqual(result.first_error, "")
        self.assertGreaterEqual(result.elapsed_ms, 0)
        self.assertTrue(json.loads(result.stdout)["ok"])

        corrupt = self.tmp / "corrupt.ontz"
        data = bytearray(container.read_bytes())
        data[100] ^= 0xFF
        corrupt.write_bytes(bytes(data))
        bad = ontzip.verify(corrupt)
        self.assertFalse(bad.ok)
        self.assertEqual(bad.blocks_failed, 1)
        self.assertEqual(bad.first_error, "checksum_mismatch")

        with self.assertRaises(OntzipError) as cm:
            ontzip.verify(self.tmp / "missing.ontz")
        self.assertEqual(cm.exception.returncode, 1)
        self.assertIn("I/O error", cm.exception.stderr)

    def test_info_json_and_text(self) -> None:
        container, _ = self._encode_fastq()
        data = ontzip.info(container)
        self.assertIsInstance(data, dict)
        self.assertEqual(data["schema"], "ontzip.info.v1")
        self.assertEqual(data["container"]["codec"], "fastq")
        self.assertEqual(data["block_count"], 1)
        self.assertEqual(data["raw_bytes"], len(self.raw_fastq))
        self.assertEqual(data["file"], str(container))

        text = ontzip.info(container, json=False)
        self.assertIsInstance(text, str)
        self.assertIn("schema: ontzip.info.v1", text)
        self.assertIn("codec: fastq (2)", text)

    def test_index_build_get_record_get_block(self) -> None:
        container, _ = self._encode_fastq()
        sidecar = self.tmp / "explicit.oidx"
        report = ontzip.index_build(container, sidecar)
        self.assertIsInstance(report, dict)
        self.assertEqual(report["sidecar"], str(sidecar))
        self.assertEqual(report["format"], "fastq")
        self.assertEqual(report["n_records"], 2)
        self.assertTrue(sidecar.is_file())

        rec0 = ontzip.get_record(container, 0, index=sidecar)
        self.assertIsInstance(rec0, bytes)
        self.assertTrue(rec0.startswith(b"@"))
        self.assertTrue(self.raw_fastq.startswith(rec0))

        rec1_path = ontzip.get_record(
            container, 1, self.tmp / "rec1.fastq", index=sidecar
        )
        self.assertEqual(rec1_path, str(self.tmp / "rec1.fastq"))
        self.assertTrue(self.raw_fastq.endswith(Path(rec1_path).read_bytes()))

        default_report = ontzip.index_build(container)
        self.assertTrue(Path(default_report["sidecar"]).is_file())
        self.assertEqual(ontzip.get_record(container, 0), rec0)

        block = ontzip.get_block(container, 0)
        self.assertEqual(block, self.raw_fastq)
        block_path = ontzip.get_block(container, 0, self.tmp / "block0.bin")
        self.assertEqual(block_path, str(self.tmp / "block0.bin"))
        self.assertEqual(Path(block_path).read_bytes(), self.raw_fastq)

    def test_get_record_missing_index_raises(self) -> None:
        container, _ = self._encode_fastq()
        with self.assertRaises(OntzipError) as cm:
            ontzip.get_record(container, 0)
        self.assertEqual(cm.exception.returncode, 1)
        self.assertIn("record index", cm.exception.stderr)

    def test_get_region_vcf(self) -> None:
        container = self.tmp / "small.vcf.ontz"
        ontzip.encode(
            RAW_FIXTURES / "small.vcf", container, codec="vcf",
            extra_args=("--index",),
        )
        region = ontzip.get_region(container, "chr1", 0, 1000)
        self.assertIsInstance(region, bytes)
        lines = region.splitlines()
        self.assertEqual(len(lines), 40)
        self.assertTrue(all(line.startswith(b"chr1\t") for line in lines))

        out_path = ontzip.get_region(container, "chr1", 0, 1000, self.tmp / "reg.vcf")
        self.assertEqual(out_path, str(self.tmp / "reg.vcf"))
        self.assertEqual(Path(out_path).read_bytes(), region)

        fastq_container, _ = self._encode_fastq()
        ontzip.index_build(fastq_container)
        with self.assertRaises(OntzipError) as cm:
            ontzip.get_region(fastq_container, "chr1", 0, 100)
        self.assertEqual(cm.exception.returncode, 1)
        self.assertIn("region index not available", cm.exception.stderr)

    def test_error_mapping(self) -> None:
        out = self.tmp / "bad.ontz"
        with self.assertRaises(OntzipError) as cm:
            ontzip.encode(RAW_FIXTURES / "small.fastq", out, codec="nope")
        exc = cm.exception
        self.assertEqual(exc.returncode, 2)
        self.assertIn("unknown codec: nope", exc.stderr)
        self.assertIn("nope", str(exc))
        self.assertEqual(exc.command[0], BINARY)
        self.assertFalse(out.exists())

        with self.assertRaises(OntzipError) as cm:
            ontzip.encode(RAW_FIXTURES / "small.fastq", out, codec="fastq", block_size=100)
        self.assertEqual(cm.exception.returncode, 2)
        self.assertIn("block size out of range", cm.exception.stderr)

        with self.assertRaises(OntzipError) as cm:
            ontzip.decode(self.tmp / "missing.ontz")
        self.assertEqual(cm.exception.returncode, 1)
        self.assertIn("I/O error", cm.exception.stderr)

    def test_run_escape_hatch(self) -> None:
        proc = ontzip.run("selftest")
        self.assertEqual(proc.returncode, 0)
        self.assertIn(b"selftest: 34/34 passed", proc.stderr)

        proc = ontzip.run("codecs", "--json")
        self.assertEqual(proc.returncode, 0)
        self.assertEqual(json.loads(proc.stdout)["schema"], "ontzip.registry.v1")

        proc = ontzip.run(
            "enc", "--codec", "nope", str(RAW_FIXTURES / "small.fastq"),
            str(self.tmp / "x.ontz"), check=False,
        )
        self.assertEqual(proc.returncode, 2)
        self.assertIn(b"unknown codec", proc.stderr)

    def test_ontzip_class_and_path_types(self) -> None:
        client = Ontzip(BINARY)
        out = self.tmp / "class.ontz"
        result = client.encode(
            RAW_FIXTURES / "small.fastq", out, codec="fastq", threads=1,
            block_size=65536, extra_args=("--verify",),
        )
        report = json.loads(result.stdout)
        self.assertEqual(report["threads"], 1)
        self.assertEqual(report["block_size"], 65536)
        self.assertTrue(report["verified"])
        self.assertEqual(client.decode(out), self.raw_fastq)
        self.assertTrue(client.verify(out).ok)
        self.assertEqual(client.info(out)["schema"], "ontzip.info.v1")
        self.assertEqual(client.run("selftest").returncode, 0)

        out_bytes = self.tmp / "bytes-path.ontz"
        result2 = ontzip.encode(
            os.fsencode(RAW_FIXTURES / "small.fastq"), os.fsencode(out_bytes),
            codec="fastq",
        )
        self.assertEqual(result2.bytes_in, len(self.raw_fastq))
        decoded = ontzip.decode(
            os.fsencode(out_bytes), os.fsencode(self.tmp / "bytes-path.fastq")
        )
        self.assertEqual(decoded, str(self.tmp / "bytes-path.fastq"))
        self.assertEqual(Path(decoded).read_bytes(), self.raw_fastq)

    def test_timeout(self) -> None:
        with self.assertRaises(OntzipTimeoutError) as cm:
            Ontzip(BINARY, timeout=0.01).run("selftest")
        self.assertIsInstance(cm.exception, OntzipError)
        self.assertIsNone(cm.exception.returncode)

        with self.assertRaises(OntzipTimeoutError):
            ontzip.run("selftest", timeout=0.01)


if __name__ == "__main__":
    unittest.main()
