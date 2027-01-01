"""ctypes binding to the native ``libontzip`` C ABI (ABI v1).

The shared library is built by ``make lib`` (``build/libontzip.dylib`` on
macOS, ``build/libontzip.so`` on Linux) from ``lib/capi.blood`` and
``include/libontzip.h``. This module only wraps the ABI entry points; it does
not reimplement any codec and does not spawn subprocesses.
"""

from __future__ import annotations

import ctypes
import os
import sys
from typing import NoReturn

from ._errors import OntzipError, OntzipLibraryError

__all__ = [
    "Libontzip",
    "OntzipBuf",
    "discover_library",
    "find_library",
    "library_filename",
    "load_library",
    "map_lib_stderr",
]

_ENV_LIB = "ONTZIP_LIB"


def library_filename() -> str:
    """Return the platform's libontzip shared-library filename."""
    if sys.platform == "darwin":
        return "libontzip.dylib"
    if sys.platform.startswith("linux"):
        return "libontzip.so"
    return "libontzip.dylib"


def _repo_build_candidate() -> str:
    return str(
        os.path.join(
            os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))),
            "build",
            library_filename(),
        )
    )


def _alongside_candidates(bin_path: str | None) -> list[str]:
    if not bin_path:
        return []
    name = library_filename()
    out: list[str] = []
    parent = os.path.dirname(os.path.abspath(bin_path))
    out.append(os.path.join(parent, name))
    try:
        real_parent = os.path.dirname(os.path.realpath(bin_path))
    except OSError:
        real_parent = parent
    if real_parent != parent:
        out.append(os.path.join(real_parent, name))
    return out


def _candidate_paths(bin_path: str | None) -> list[str]:
    out = [_repo_build_candidate()]
    for cand in _alongside_candidates(bin_path):
        if cand not in out:
            out.append(cand)
    return out


def discover_library(bin_path: str | None = None) -> str | None:
    """Return the libontzip shared-library path, or ``None`` when not found.

    Discovery order:

    1. The ``ONTZIP_LIB`` environment variable, if set. When set it must point
       to a file; otherwise :class:`OntzipLibraryError` is raised (there is no
       silent fallback).
    2. ``build/libontzip.dylib`` (macOS) or ``build/libontzip.so`` (Linux) in
       the repository checkout that contains this package.
    3. The platform library filename next to ``bin_path`` (the ``ontzip``
       executable), when a binary path is known.

    Raises:
        OntzipLibraryError: ``ONTZIP_LIB`` is set but does not name a file.
    """
    env = os.environ.get(_ENV_LIB)
    if env:
        candidate = os.fsdecode(env)
        if os.path.isfile(candidate):
            return candidate
        raise OntzipLibraryError(
            f"{_ENV_LIB} is set to {candidate!r}, which is not a file",
            command=(candidate,),
        )
    if sys.platform not in ("darwin",) and not sys.platform.startswith("linux"):
        return None
    for cand in _candidate_paths(bin_path):
        if os.path.isfile(cand):
            return cand
    return None


def find_library(bin_path: str | None = None) -> str:
    """Locate the libontzip shared library; raise if it is missing.

    Raises:
        OntzipLibraryError: No library was found (or ``ONTZIP_LIB`` is invalid).
    """
    if sys.platform != "darwin" and not sys.platform.startswith("linux"):
        raise OntzipLibraryError(
            f"libontzip is not supported on this platform ({sys.platform}); "
            "use the CLI backend",
            command=(),
        )
    path = discover_library(bin_path)
    if path is not None:
        return path
    looked = ", ".join(_candidate_paths(bin_path))
    raise OntzipLibraryError(
        "libontzip shared library not found: set ONTZIP_LIB, run `make lib`, "
        f"or place {library_filename()} next to the ontzip executable "
        f"(looked in: {looked})",
        command=(),
    )


class OntzipBuf(ctypes.Structure):
    """``ontzip_buf`` from include/libontzip.h (24 bytes on 64-bit)."""

    _fields_ = [
        ("status", ctypes.c_int32),
        ("data", ctypes.POINTER(ctypes.c_uint8)),
        ("len", ctypes.c_size_t),
    ]


def map_lib_stderr(rc: int, msg: str) -> str:
    """Map a libontzip status + last_error to the CLI's stderr wording."""
    text = msg.strip()
    if rc == 2:
        return f"ontzip: {text}" if text else "ontzip: usage error"
    if text == "I/O error" or text.startswith("I/O error:"):
        return "ontzip: I/O error"
    if text:
        return f"ontzip: {text}"
    return "ontzip: error"


class Libontzip:
    """Loaded ``libontzip`` shared library (ABI v1)."""

    def __init__(self, path: str) -> None:
        self.path = path
        try:
            lib = ctypes.CDLL(path)
        except OSError as exc:
            raise OntzipLibraryError(
                f"could not load libontzip shared library {path!r}: {exc}",
                command=(path,),
            ) from exc
        try:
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
            lib.ontzip_info_json.argtypes = [ctypes.c_char_p, ctypes.c_char_p]
            lib.ontzip_info_json.restype = OntzipBuf
            lib.ontzip_decode_buffer.argtypes = [
                ctypes.POINTER(ctypes.c_uint8),
                ctypes.c_size_t,
                ctypes.c_uint32,
                ctypes.c_char_p,
            ]
            lib.ontzip_decode_buffer.restype = OntzipBuf
        except AttributeError as exc:
            raise OntzipLibraryError(
                f"libontzip at {path!r} does not export the ABI v1 symbols: {exc}",
                command=(path,),
            ) from exc
        self._lib = lib

    def version(self) -> str:
        raw = self._lib.ontzip_version()
        return raw.decode("utf-8", "replace") if raw else ""

    def last_error(self) -> str:
        raw = self._lib.ontzip_last_error()
        return raw.decode("utf-8", "replace") if raw else ""

    def raise_error(self, rc: int, msg: str, fn: str) -> NoReturn:
        stderr = map_lib_stderr(rc, msg)
        detail = msg.strip() or stderr
        raise OntzipError(
            f"libontzip {fn} failed with status {rc}: {detail} "
            f"(library: {self.path})",
            returncode=rc,
            stderr=stderr,
            command=(self.path, fn),
        )

    def encode_file(
        self,
        in_path: str,
        out_path: str,
        codec: str,
        threads: int,
        ref_path: str | None,
        model_path: str | None,
    ) -> None:
        rc = self._lib.ontzip_encode_file(
            in_path.encode("utf-8"),
            out_path.encode("utf-8"),
            codec.encode("utf-8"),
            threads,
            ref_path.encode("utf-8") if ref_path else None,
            model_path.encode("utf-8") if model_path else None,
        )
        if rc != 0:
            self.raise_error(rc, self.last_error(), "ontzip_encode_file")

    def decode_file(
        self,
        in_path: str,
        out_path: str,
        threads: int,
        ref_path: str | None,
    ) -> None:
        rc = self._lib.ontzip_decode_file(
            in_path.encode("utf-8"),
            out_path.encode("utf-8"),
            threads,
            ref_path.encode("utf-8") if ref_path else None,
        )
        if rc != 0:
            self.raise_error(rc, self.last_error(), "ontzip_decode_file")

    def verify_file(self, in_path: str, ref_path: str | None) -> tuple[int, str]:
        rc = self._lib.ontzip_verify_file(
            in_path.encode("utf-8"),
            ref_path.encode("utf-8") if ref_path else None,
        )
        if rc == 0:
            return 0, ""
        return rc, self.last_error()

    def info_json(self, in_path: str, ref_path: str | None) -> bytes:
        buf = self._lib.ontzip_info_json(
            in_path.encode("utf-8"),
            ref_path.encode("utf-8") if ref_path else None,
        )
        try:
            if buf.status != 0:
                self.raise_error(buf.status, self.last_error(), "ontzip_info_json")
            if not buf.data or buf.len == 0:
                return b""
            return ctypes.string_at(buf.data, buf.len)
        finally:
            if buf.data:
                self._lib.ontzip_free(ctypes.cast(buf.data, ctypes.c_void_p))

    def decode_buffer(
        self, container: bytes, threads: int, ref_path: str | None
    ) -> bytes:
        n = len(container)
        arr = (ctypes.c_uint8 * max(n, 1))()
        if n:
            ctypes.memmove(arr, container, n)
        buf = self._lib.ontzip_decode_buffer(
            arr,
            n,
            threads,
            ref_path.encode("utf-8") if ref_path else None,
        )
        try:
            if buf.status != 0:
                self.raise_error(buf.status, self.last_error(), "ontzip_decode_buffer")
            if not buf.data or buf.len == 0:
                return b""
            return ctypes.string_at(buf.data, buf.len)
        finally:
            if buf.data:
                self._lib.ontzip_free(ctypes.cast(buf.data, ctypes.c_void_p))


_LOAD_CACHE: dict[tuple[str, int, int], Libontzip] = {}


def load_library(path: str) -> Libontzip:
    """Load (and cache) the libontzip shared library at ``path``."""
    real = os.path.realpath(path)
    try:
        st = os.stat(real)
        key = (real, st.st_mtime_ns, st.st_size)
    except OSError:
        key = (real, 0, 0)
    cached = _LOAD_CACHE.get(key)
    if cached is not None:
        return cached
    lib = Libontzip(path)
    _LOAD_CACHE[key] = lib
    return lib
