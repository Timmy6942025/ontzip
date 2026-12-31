#!/usr/bin/env python3
"""ctypes smoke test for libontzip (the native C ABI).

Loads build/libontzip.dylib (macOS) or build/libontzip.so (Linux), or the path
in $ONTZIP_LIB, and round-trips ONTZ fixtures through the file and buffer APIs.
Run `make lib` first; the tests skip cleanly when the library is absent.

    python3 python/tests/test_libontzip_ctypes.py -v
"""
import ctypes
import json
import os
import shutil
import subprocess
import sys
import tempfile
import threading
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
FIXTURES = REPO_ROOT / "tests" / "fixtures" / "legacy" / "raw"


def find_library():
    env = os.environ.get("ONTZIP_LIB")
    if env:
        return Path(env)
    candidates = [
        REPO_ROOT / "build" / "libontzip.dylib",
        REPO_ROOT / "build" / "libontzip.so",
    ]
    for p in candidates:
        if p.is_file():
            return p
    return None


LIB_PATH = find_library()


class OntzipBuf(ctypes.Structure):
    _fields_ = [
        ("status", ctypes.c_int32),
        ("data", ctypes.POINTER(ctypes.c_uint8)),
        ("len", ctypes.c_size_t),
    ]


def load_library(path):
    lib = ctypes.CDLL(str(path))
    lib.ontzip_version.argtypes = []
    lib.ontzip_version.restype = ctypes.c_char_p
    lib.ontzip_last_error.argtypes = []
    lib.ontzip_last_error.restype = ctypes.c_char_p
    lib.ontzip_clear_error.argtypes = []
    lib.ontzip_clear_error.restype = None
    lib.ontzip_free.argtypes = [ctypes.c_void_p]
    lib.ontzip_free.restype = None

    lib.ontzip_encode_file.argtypes = [
        ctypes.c_char_p,
        ctypes.c_char_p,
        ctypes.c_char_p,
        ctypes.c_uint32,
        ctypes.c_char_p,
        ctypes.c_char_p,
    ]
    lib.ontzip_encode_file.restype = ctypes.c_int32
    lib.ontzip_decode_file.argtypes = [
        ctypes.c_char_p,
        ctypes.c_char_p,
        ctypes.c_uint32,
        ctypes.c_char_p,
    ]
    lib.ontzip_decode_file.restype = ctypes.c_int32
    lib.ontzip_verify_file.argtypes = [ctypes.c_char_p, ctypes.c_char_p]
    lib.ontzip_verify_file.restype = ctypes.c_int32

    lib.ontzip_encode_buffer.argtypes = [
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_size_t,
        ctypes.c_char_p,
        ctypes.c_uint32,
        ctypes.c_char_p,
    ]
    lib.ontzip_encode_buffer.restype = OntzipBuf
    lib.ontzip_decode_buffer.argtypes = [
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_size_t,
        ctypes.c_uint32,
        ctypes.c_char_p,
    ]
    lib.ontzip_decode_buffer.restype = OntzipBuf
    lib.ontzip_info_json.argtypes = [ctypes.c_char_p, ctypes.c_char_p]
    lib.ontzip_info_json.restype = OntzipBuf
    return lib


def _bytes_arg(data):
    arr = (ctypes.c_uint8 * max(len(data), 1))()
    if data:
        ctypes.memmove(arr, data, len(data))
    return arr


def buf_bytes(lib, buf):
    if not buf.data:
        return b""
    out = ctypes.string_at(buf.data, buf.len)
    return out


def buf_free(lib, buf):
    if buf.data:
        lib.ontzip_free(ctypes.cast(buf.data, ctypes.c_void_p))


@unittest.skipIf(LIB_PATH is None, "libontzip not built (run `make lib`)")
class LibontzipCtypesTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not (FIXTURES / "small.fastq").is_file():
            raise unittest.SkipTest("fixtures missing")
        cls.lib = load_library(LIB_PATH)
        cls.tmp = tempfile.mkdtemp(prefix="ontzip-ctypes-")

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def setUp(self):
        self.lib.ontzip_clear_error()

    def path(self, name):
        return os.path.join(self.tmp, name)

    def last_error(self):
        return self.lib.ontzip_last_error().decode("utf-8", "replace")

    def test_version_and_error_buffer(self):
        import re
        pkg = (REPO_ROOT / "package.blood").read_text()
        m = re.search(r'version:\s*"([^"]+)"', pkg)
        self.assertIsNotNone(m)
        self.assertEqual(self.lib.ontzip_version().decode(), m.group(1))
        self.assertEqual(self.last_error(), "")
        self.lib.ontzip_clear_error()
        self.assertEqual(self.last_error(), "")

    def test_file_roundtrip_fastq(self):
        fixture = FIXTURES / "small.fastq"
        enc = self.path("small.fastq.ontz")
        dec = self.path("small.fastq.dec")
        rc = self.lib.ontzip_encode_file(
            str(fixture).encode(), enc.encode(), b"fastq", 2, None, None
        )
        self.assertEqual(rc, 0, self.last_error())
        self.assertEqual(self.lib.ontzip_last_error(), b"")
        self.assertEqual(self.lib.ontzip_verify_file(enc.encode(), None), 0, self.last_error())
        self.assertEqual(
            self.lib.ontzip_decode_file(enc.encode(), dec.encode(), 2, None),
            0,
            self.last_error(),
        )
        self.assertEqual(Path(dec).read_bytes(), fixture.read_bytes())

        info = self.lib.ontzip_info_json(enc.encode(), None)
        try:
            self.assertEqual(info.status, 0, self.last_error())
            self.assertTrue(info.data)
            raw = ctypes.string_at(info.data, info.len)
            self.assertEqual(raw[-1:] != b"\x00", True)
            self.assertEqual(len(raw), info.len)
            doc = json.loads(raw.decode())
            self.assertEqual(doc["schema"], "ontzip.info.v1")
            self.assertEqual(doc["block_count"], 1)
        finally:
            buf_free(self.lib, info)

    def test_file_roundtrip_ontr(self):
        fixture = FIXTURES / "small.ontr"
        enc = self.path("small.ontr.ontz")
        dec = self.path("small.ontr.dec")
        rc = self.lib.ontzip_encode_file(
            str(fixture).encode(), enc.encode(), b"signal", 2, None, None
        )
        self.assertEqual(rc, 0, self.last_error())
        self.assertEqual(self.lib.ontzip_verify_file(enc.encode(), None), 0, self.last_error())
        self.assertEqual(
            self.lib.ontzip_decode_file(enc.encode(), dec.encode(), 2, None),
            0,
            self.last_error(),
        )
        self.assertEqual(Path(dec).read_bytes(), fixture.read_bytes())

    def test_buffer_roundtrip(self):
        raw = (FIXTURES / "small.fastq").read_bytes()
        for codec in (b"fastq", b"auto", None):
            with self.subTest(codec=codec):
                eb = self.lib.ontzip_encode_buffer(
                    _bytes_arg(raw), len(raw), codec, 2, None
                )
                self.assertEqual(eb.status, 0, self.last_error())
                self.assertTrue(eb.data)
                self.assertGreater(eb.len, 0)
                try:
                    db = self.lib.ontzip_decode_buffer(eb.data, eb.len, 2, None)
                    self.assertEqual(db.status, 0, self.last_error())
                    try:
                        self.assertEqual(buf_bytes(self.lib, db), raw)
                    finally:
                        buf_free(self.lib, db)
                finally:
                    buf_free(self.lib, eb)

    def test_buffer_roundtrip_ontr(self):
        raw = (FIXTURES / "small.ontr").read_bytes()
        eb = self.lib.ontzip_encode_buffer(_bytes_arg(raw), len(raw), b"signal", 2, None)
        self.assertEqual(eb.status, 0, self.last_error())
        try:
            db = self.lib.ontzip_decode_buffer(eb.data, eb.len, 2, None)
            self.assertEqual(db.status, 0, self.last_error())
            try:
                self.assertEqual(buf_bytes(self.lib, db), raw)
            finally:
                buf_free(self.lib, db)
        finally:
            buf_free(self.lib, eb)

    def test_errors_and_last_error(self):
        fixture = FIXTURES / "small.fastq"
        out = self.path("err.ontz")
        rc = self.lib.ontzip_encode_file(
            str(fixture).encode(), out.encode(), b"definitely-not-a-codec", 2, None, None
        )
        self.assertEqual(rc, 2)
        self.assertIn("unknown codec", self.last_error())

        rc = self.lib.ontzip_encode_file(
            str(fixture).encode(), out.encode(), b"fastq", 999, None, None
        )
        self.assertEqual(rc, 2)
        self.assertIn("threads", self.last_error())

        rc = self.lib.ontzip_encode_file(None, out.encode(), b"fastq", 2, None, None)
        self.assertEqual(rc, 2)
        self.assertIn("NULL", self.last_error())

        missing = self.path("missing.ontz").encode()
        rc = self.lib.ontzip_decode_file(missing, self.path("x").encode(), 2, None)
        self.assertEqual(rc, 1)
        self.assertIn("I/O error", self.last_error())

        rc = self.lib.ontzip_verify_file(missing, None)
        self.assertEqual(rc, 1)
        self.assertTrue(self.last_error())

        info = self.lib.ontzip_info_json(missing, None)
        try:
            self.assertEqual(info.status, 1)
            self.assertFalse(info.data)
            self.assertEqual(info.len, 0)
            self.assertTrue(self.last_error())
        finally:
            buf_free(self.lib, info)

        raw = fixture.read_bytes()
        eb = self.lib.ontzip_encode_buffer(_bytes_arg(raw), len(raw), b"bam", 2, None)
        self.assertEqual(eb.status, 2)
        self.assertIn("ontzip_encode_file", self.last_error())
        buf_free(self.lib, eb)

        garbage = b"\xab" * 32
        db = self.lib.ontzip_decode_buffer(_bytes_arg(garbage), len(garbage), 2, None)
        self.assertEqual(db.status, 1)
        self.assertTrue(self.last_error())
        buf_free(self.lib, db)

        self.lib.ontzip_clear_error()
        self.assertEqual(self.last_error(), "")
        self.lib.ontzip_free(None)

    def test_matches_cli_container(self):
        cli = REPO_ROOT / "build" / "ontzip"
        if not cli.is_file():
            self.skipTest("build/ontzip CLI not built")
        cases = [("small.fastq", b"fastq"), ("small.ontr", b"signal"), ("small.vcf", b"vcf")]
        for name, codec in cases:
            with self.subTest(fixture=name, codec=codec):
                src = FIXTURES / name
                lib_out = self.path(f"ab-lib-{name}.ontz")
                cli_out = self.path(f"ab-cli-{name}.ontz")
                rc = self.lib.ontzip_encode_file(
                    str(src).encode(), lib_out.encode(), codec, 2, None, None
                )
                self.assertEqual(rc, 0, self.last_error())
                subprocess.run(
                    [str(cli), "enc", "--codec", codec.decode(), "--threads", "2", str(src), cli_out],
                    check=True,
                    stdout=subprocess.DEVNULL,
                    stderr=subprocess.DEVNULL,
                )
                self.assertEqual(Path(lib_out).read_bytes(), Path(cli_out).read_bytes())

    def test_auto_file_roundtrip(self):
        fixture = FIXTURES / "small.fastq"
        enc = self.path("auto.fastq.ontz")
        dec = self.path("auto.fastq.dec")
        rc = self.lib.ontzip_encode_file(
            str(fixture).encode(), enc.encode(), None, 0, None, None
        )
        self.assertEqual(rc, 0, self.last_error())
        self.assertEqual(self.lib.ontzip_verify_file(enc.encode(), None), 0, self.last_error())
        self.assertEqual(
            self.lib.ontzip_decode_file(enc.encode(), dec.encode(), 0, None),
            0,
            self.last_error(),
        )
        self.assertEqual(Path(dec).read_bytes(), fixture.read_bytes())
        cli = REPO_ROOT / "build" / "ontzip"
        if cli.is_file():
            cli_out = self.path("auto.cli.ontz")
            subprocess.run(
                [str(cli), "enc", "--threads", "4", str(fixture), cli_out],
                check=True,
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
            )
            self.assertEqual(Path(enc).read_bytes(), Path(cli_out).read_bytes())

    def test_ref_guided_roundtrip(self):
        fastq = FIXTURES / "small_ref.fastq"
        ref = FIXTURES / "ref.fa"
        if not fastq.is_file() or not ref.is_file():
            self.skipTest("reference fixtures missing")
        enc = self.path("ref.ontz")
        dec = self.path("ref.dec")
        rc = self.lib.ontzip_encode_file(
            str(fastq).encode(), enc.encode(), b"fastq", 2, str(ref).encode(), None
        )
        self.assertEqual(rc, 0, self.last_error())
        self.assertEqual(
            self.lib.ontzip_verify_file(enc.encode(), str(ref).encode()), 0, self.last_error()
        )
        self.assertEqual(
            self.lib.ontzip_decode_file(enc.encode(), dec.encode(), 2, str(ref).encode()),
            0,
            self.last_error(),
        )
        self.assertEqual(Path(dec).read_bytes(), fastq.read_bytes())
        container = Path(enc).read_bytes()
        db = self.lib.ontzip_decode_buffer(
            _bytes_arg(container), len(container), 2, str(ref).encode()
        )
        try:
            self.assertEqual(db.status, 0, self.last_error())
            self.assertEqual(buf_bytes(self.lib, db), fastq.read_bytes())
        finally:
            buf_free(self.lib, db)
        cli = REPO_ROOT / "build" / "ontzip"
        if cli.is_file():
            cli_out = self.path("ref.cli.ontz")
            subprocess.run(
                [str(cli), "enc", "--codec", "fastq", "--ref", str(ref), "--threads", "2",
                 str(fastq), cli_out],
                check=True,
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
            )
            self.assertEqual(container, Path(cli_out).read_bytes())

    def test_fastq_nn_roundtrip(self):
        fixture = FIXTURES / "small.fastq"
        enc = self.path("nn.ontz")
        dec = self.path("nn.dec")
        rc = self.lib.ontzip_encode_file(
            str(fixture).encode(), enc.encode(), b"fastq-nn", 2, None, None
        )
        self.assertEqual(rc, 0, self.last_error())
        self.assertEqual(self.lib.ontzip_verify_file(enc.encode(), None), 0, self.last_error())
        self.assertEqual(
            self.lib.ontzip_decode_file(enc.encode(), dec.encode(), 2, None),
            0,
            self.last_error(),
        )
        self.assertEqual(Path(dec).read_bytes(), fixture.read_bytes())
        raw = fixture.read_bytes()
        eb = self.lib.ontzip_encode_buffer(_bytes_arg(raw), len(raw), b"fastq-nn", 2, None)
        self.assertEqual(eb.status, 0, self.last_error())
        try:
            db = self.lib.ontzip_decode_buffer(eb.data, eb.len, 2, None)
            self.assertEqual(db.status, 0, self.last_error())
            try:
                self.assertEqual(buf_bytes(self.lib, db), raw)
            finally:
                buf_free(self.lib, db)
        finally:
            buf_free(self.lib, eb)
        cli = REPO_ROOT / "build" / "ontzip"
        if cli.is_file():
            cli_out = self.path("nn.cli.ontz")
            subprocess.run(
                [str(cli), "enc", "--codec", "fastq-nn", "--threads", "2", str(fixture), cli_out],
                check=True,
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
            )
            self.assertEqual(Path(enc).read_bytes(), Path(cli_out).read_bytes())

    def test_signal_sf_roundtrip(self):
        fixture = FIXTURES / "small.ontr"
        model = REPO_ROOT / "models" / "model_uhr_fast64.sfm"
        if not fixture.is_file() or not model.is_file():
            self.skipTest("signal-sf fixture/model missing")
        enc = self.path("sf.ontz")
        dec = self.path("sf.dec")
        rc = self.lib.ontzip_encode_file(
            str(fixture).encode(), enc.encode(), b"signal-sf", 2, None, str(model).encode()
        )
        self.assertEqual(rc, 0, self.last_error())
        self.assertEqual(self.lib.ontzip_verify_file(enc.encode(), None), 0, self.last_error())
        info = self.lib.ontzip_info_json(enc.encode(), None)
        try:
            self.assertEqual(info.status, 0, self.last_error())
            doc = json.loads(ctypes.string_at(info.data, info.len).decode())
            self.assertEqual(doc["codec"], "signal-sf")
            self.assertEqual(doc["format"], "ontr")
            self.assertEqual(doc["raw_bytes"], fixture.stat().st_size)
        finally:
            buf_free(self.lib, info)
        self.assertEqual(
            self.lib.ontzip_decode_file(enc.encode(), dec.encode(), 2, None),
            0,
            self.last_error(),
        )
        self.assertEqual(Path(dec).read_bytes(), fixture.read_bytes())
        cli = REPO_ROOT / "build" / "ontzip"
        if cli.is_file():
            cli_out = self.path("sf.cli.ontz")
            subprocess.run(
                [str(cli), "enc", "--codec", "signal-sf", "--model", str(model),
                 "--threads", "2", str(fixture), cli_out],
                check=True,
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
            )
            self.assertEqual(Path(enc).read_bytes(), Path(cli_out).read_bytes())
        rc = self.lib.ontzip_encode_file(
            str(fixture).encode(), self.path("sf-nomodel.ontz").encode(), b"signal-sf", 2, None, None
        )
        self.assertEqual(rc, 2)
        self.assertIn("requires model_path", self.last_error())

    def test_verify_corrupt(self):
        fixture = FIXTURES / "small.fastq"
        enc = self.path("corrupt-src.ontz")
        bad = self.path("corrupt.ontz")
        self.assertEqual(
            self.lib.ontzip_encode_file(
                str(fixture).encode(), enc.encode(), b"fastq", 2, None, None
            ),
            0,
            self.last_error(),
        )
        data = bytearray(Path(enc).read_bytes())
        data[len(data) // 2] ^= 0x5A
        Path(bad).write_bytes(bytes(data))
        rc = self.lib.ontzip_verify_file(bad.encode(), None)
        self.assertEqual(rc, 1)
        self.assertIn("verification failed", self.last_error())

    def test_thread_local_error(self):
        results = {}

        def bad_codec():
            rc = self.lib.ontzip_encode_file(
                b"/nonexistent/in.fastq", b"/nonexistent/out.ontz", b"bad-a", 1, None, None
            )
            results["a"] = (rc, self.last_error())

        def missing_file():
            rc = self.lib.ontzip_decode_file(
                b"/nonexistent/missing.ontz", b"/nonexistent/out", 1, None
            )
            results["b"] = (rc, self.last_error())

        t1 = threading.Thread(target=bad_codec)
        t2 = threading.Thread(target=missing_file)
        t1.start()
        t2.start()
        t1.join()
        t2.join()
        self.assertEqual(results["a"][0], 2)
        self.assertIn("unknown codec: bad-a", results["a"][1])
        self.assertEqual(results["b"][0], 1)
        self.assertIn("I/O error", results["b"][1])


if __name__ == "__main__":
    unittest.main(verbosity=2)
