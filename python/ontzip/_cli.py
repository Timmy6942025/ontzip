"""Backend dispatch and public API for the :mod:`ontzip` Python package.

The package can run through two backends:

* ``lib`` — the native ``libontzip`` shared library loaded in-process with
  :mod:`ctypes` (``build/libontzip.dylib`` on macOS, ``build/libontzip.so`` on
  Linux). Encode, decode, verify, and JSON info use the C ABI directly without
  spawning a process.
* ``cli`` — the compiled ``ontzip`` command-line executable via
  :mod:`subprocess` (the original Wave 9D backend; also covers random access,
  stdin/stdout streaming, and raw CLI commands).

``backend="auto"`` (the default) prefers the shared library when it is
discoverable and falls back to the CLI for calls that need CLI-only features
(see ``docs/PYTHON_API.md``). No third-party dependencies are used.
"""

from __future__ import annotations

import json as _json
import os
import shutil
import subprocess
import time
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Literal, Sequence, Union, overload

from . import _lib, _report
from ._errors import (
    OntzipError,
    OntzipLibraryError,
    OntzipNotFoundError,
    OntzipTimeoutError,
    OntzipUnsupportedError,
)

StrPath = Union[str, bytes, os.PathLike]

__all__ = [
    "EncodeResult",
    "Ontzip",
    "OntzipError",
    "OntzipLibraryError",
    "OntzipNotFoundError",
    "OntzipTimeoutError",
    "OntzipUnsupportedError",
    "VerifyResult",
    "decode",
    "encode",
    "find_binary",
    "find_library",
    "get_block",
    "get_record",
    "get_region",
    "index_build",
    "info",
    "run",
    "verify",
]

_ENV_BIN = "ONTZIP_BIN"
_ENV_LIB = "ONTZIP_LIB"
_BACKENDS = ("auto", "cli", "lib")


@dataclass(frozen=True)
class EncodeResult:
    """Result of :func:`encode`.

    Attributes:
        bytes_in: Raw input size reported by the CLI (``raw_bytes``).
        bytes_out: Container size reported by the CLI (``comp_bytes``).
        ratio: Compression ratio ``bytes_in / bytes_out`` (``> 1`` is smaller).
        seconds: Encoder time in seconds (``encode_ms`` divided by 1000;
            excludes process startup and Python overhead).
        stdout: Raw JSON encode report text (``ontzip`` ``EncodeReport``
            schema). It comes from the CLI's stdout for file output, or from
            stderr when ``output="-"``; the lib backend synthesizes the same
            report from the container and measured time.
    """

    bytes_in: int
    bytes_out: int
    ratio: float
    seconds: float
    stdout: str


@dataclass(frozen=True)
class VerifyResult:
    """Result of :func:`verify`.

    A container that fails verification still returns a result with
    ``ok=False`` because ``ontzip verify --json`` emits a structured report and
    exits 1. Errors without a report (missing file, bad arguments) raise
    :class:`OntzipError`.
    """

    ok: bool
    blocks: int
    blocks_ok: int
    blocks_failed: int
    raw_bytes: int
    first_error: str = ""
    elapsed_ms: int = 0
    stdout: str = ""


def _path(value: StrPath) -> str:
    """Return ``value`` as a ``str`` path via :func:`os.fspath`."""
    return os.fsdecode(os.fspath(value))


def _arg(value: object) -> str:
    """Convert one CLI argument to ``str`` (paths via :func:`os.fspath`)."""
    if isinstance(value, (str, bytes, os.PathLike)):
        return os.fsdecode(os.fspath(value))
    return str(value)


def _is_executable_file(path: str) -> bool:
    return os.path.isfile(path) and os.access(path, os.X_OK)


def _decode(data: bytes | None) -> str:
    if not data:
        return ""
    return data.decode("utf-8", errors="replace")


def find_binary() -> str:
    """Locate the ``ontzip`` executable.

    Discovery order:

    1. The ``ONTZIP_BIN`` environment variable, if set. When set, it must point
       to an executable file; otherwise :class:`OntzipNotFoundError` is raised
       (there is no silent fallback).
    2. ``ontzip`` on ``PATH`` (via :func:`shutil.which`).
    3. ``build/ontzip`` in the repository checkout that contains this package
       (``python/ontzip/_cli.py`` -> repository root).

    Returns:
        Absolute or PATH-resolved path to the executable.

    Raises:
        OntzipNotFoundError: No usable executable was found.
    """
    env = os.environ.get(_ENV_BIN)
    if env:
        candidate = os.fsdecode(env)
        if _is_executable_file(candidate):
            return candidate
        raise OntzipNotFoundError(
            f"{_ENV_BIN} is set to {candidate!r}, which is not an executable file",
            command=(candidate,),
        )
    found = shutil.which("ontzip")
    if found:
        return found
    repo_build = Path(__file__).resolve().parents[2] / "build" / "ontzip"
    if repo_build.is_file() and os.access(repo_build, os.X_OK):
        return str(repo_build)
    raise OntzipNotFoundError(
        "ontzip binary not found: set ONTZIP_BIN, put ontzip on PATH, "
        f"or build {repo_build}"
    )


def find_library() -> str:
    """Locate the ``libontzip`` shared library.

    Discovery order (see :func:`ontzip._lib.discover_library`):

    1. The ``ONTZIP_LIB`` environment variable, if set. When set, it must point
       to a file; otherwise :class:`OntzipLibraryError` is raised.
    2. ``build/libontzip.dylib`` (macOS) or ``build/libontzip.so`` (Linux) in
       the repository checkout that contains this package.
    3. The platform library filename next to the ``ontzip`` executable found
       by :func:`find_binary`, when one is available.

    Returns:
        Path to the shared library.

    Raises:
        OntzipLibraryError: No usable shared library was found.
    """
    try:
        binary: str | None = find_binary()
    except OntzipNotFoundError:
        binary = None
    return _lib.find_library(binary)


def _invoke(
    binary: str,
    args: Sequence[str],
    *,
    timeout: float | None,
    input: bytes | None = None,
    stdout: Any = subprocess.PIPE,
) -> subprocess.CompletedProcess[bytes]:
    cmd = [binary, *args]
    try:
        return subprocess.run(
            cmd,
            input=input,
            stdout=stdout,
            stderr=subprocess.PIPE,
            timeout=timeout,
            check=False,
        )
    except FileNotFoundError as exc:
        raise OntzipNotFoundError(
            f"ontzip binary not found: {binary}", command=cmd
        ) from exc
    except PermissionError as exc:
        raise OntzipNotFoundError(
            f"ontzip binary is not executable: {binary}", command=cmd
        ) from exc
    except subprocess.TimeoutExpired as exc:
        raise OntzipTimeoutError(
            f"ontzip timed out after {timeout} s: {' '.join(cmd)}",
            stderr=_decode(exc.stderr if isinstance(exc.stderr, bytes) else None),
            command=cmd,
        ) from exc


def _raise_for_status(
    proc: subprocess.CompletedProcess[bytes], cmd: Sequence[str]
) -> None:
    if proc.returncode == 0:
        return
    stderr = _decode(proc.stderr)
    detail = stderr.strip() or "(no stderr output)"
    raise OntzipError(
        f"ontzip exited with status {proc.returncode}: {detail} "
        f"(command: {' '.join(cmd)})",
        returncode=proc.returncode,
        stderr=stderr,
        command=cmd,
    )


def _parse_report(
    text: str,
    *,
    what: str,
    cmd: Sequence[str],
    returncode: int,
    stderr: str,
) -> dict[str, Any]:
    try:
        value = _json.loads(text)
    except _json.JSONDecodeError as exc:
        raise OntzipError(
            f"could not parse {what} JSON report from ontzip: {exc}",
            returncode=returncode,
            stderr=stderr,
            command=cmd,
        ) from exc
    if not isinstance(value, dict):
        raise OntzipError(
            f"expected a JSON object for the {what} report, got {type(value).__name__}",
            returncode=returncode,
            stderr=stderr,
            command=cmd,
        )
    return value


# ---------------------------------------------------------------------------
# CLI backend implementations
# ---------------------------------------------------------------------------


def _encode_cli(
    binary: str,
    timeout: float | None,
    input: StrPath,
    output: StrPath,
    codec: str,
    threads: int | None,
    ref: StrPath | None,
    model: StrPath | None,
    block_size: int | str | None,
    extra_args: Sequence[str],
) -> EncodeResult:
    input_path = _path(input)
    output_path = _path(output)
    args = ["enc", "--codec", str(codec), "--json"]
    if threads is not None:
        args += ["--threads", str(int(threads))]
    if ref is not None:
        args += ["--ref", _path(ref)]
    if model is not None:
        args += ["--model", _path(model)]
    if block_size is not None:
        args += ["--block-size", str(block_size)]
    args += [str(a) for a in extra_args]
    args += [input_path, output_path]
    cmd = [binary, *args]
    stream_to_stdout = output_path == "-"
    proc = _invoke(
        binary,
        args,
        timeout=timeout,
        stdout=None if stream_to_stdout else subprocess.PIPE,
    )
    _raise_for_status(proc, cmd)
    report_text = _decode(proc.stderr if stream_to_stdout else proc.stdout)
    report = _parse_report(
        report_text,
        what="enc",
        cmd=cmd,
        returncode=proc.returncode,
        stderr=_decode(proc.stderr),
    )
    return EncodeResult(
        bytes_in=int(report["raw_bytes"]),
        bytes_out=int(report["comp_bytes"]),
        ratio=float(report["ratio"]),
        seconds=int(report.get("encode_ms", 0)) / 1000.0,
        stdout=report_text,
    )


def _decode_cli(
    binary: str,
    timeout: float | None,
    input: StrPath,
    output: StrPath | None,
    threads: int | None,
    ref: StrPath | None,
) -> bytes | str:
    args = ["dec"]
    if threads is not None:
        args += ["--threads", str(int(threads))]
    if ref is not None:
        args += ["--ref", _path(ref)]
    args.append(_path(input))
    output_path: str | None = None
    if output is not None:
        output_path = _path(output)
        if output_path != "-":
            args.append(output_path)
    cmd = [binary, *args]
    proc = _invoke(binary, args, timeout=timeout)
    _raise_for_status(proc, cmd)
    if output_path is None or output_path == "-":
        return proc.stdout
    return output_path


def _verify_cli(
    binary: str,
    timeout: float | None,
    path: StrPath,
    ref: StrPath | None,
) -> VerifyResult:
    args = ["verify", "--json"]
    if ref is not None:
        args += ["--ref", _path(ref)]
    args.append(_path(path))
    cmd = [binary, *args]
    proc = _invoke(binary, args, timeout=timeout)
    text = _decode(proc.stdout)
    stderr = _decode(proc.stderr)
    report: dict[str, Any] | None = None
    if text.strip():
        try:
            parsed = _json.loads(text)
        except _json.JSONDecodeError:
            parsed = None
        if isinstance(parsed, dict):
            report = parsed
    if report is None:
        _raise_for_status(proc, cmd)
        raise OntzipError(
            "ontzip verify returned no JSON report: "
            + (text.strip() or "(empty stdout)"),
            returncode=proc.returncode,
            stderr=stderr,
            command=cmd,
        )
    return VerifyResult(
        ok=bool(report.get("ok", False)),
        blocks=int(report.get("blocks", 0)),
        blocks_ok=int(report.get("blocks_ok", 0)),
        blocks_failed=int(report.get("blocks_failed", 0)),
        raw_bytes=int(report.get("raw_bytes", 0)),
        first_error=str(report.get("first_error", "")),
        elapsed_ms=int(report.get("elapsed_ms", 0)),
        stdout=text,
    )


def _info_cli(
    binary: str,
    timeout: float | None,
    path: StrPath,
    as_json: bool,
) -> dict[str, Any] | str:
    args = ["info"]
    if as_json:
        args.append("--json")
    args.append(_path(path))
    cmd = [binary, *args]
    proc = _invoke(binary, args, timeout=timeout)
    _raise_for_status(proc, cmd)
    text = _decode(proc.stdout)
    if not as_json:
        return text
    return _parse_report(
        text,
        what="info",
        cmd=cmd,
        returncode=proc.returncode,
        stderr=_decode(proc.stderr),
    )


def _index_build(
    binary: str,
    timeout: float | None,
    container: StrPath,
    sidecar: StrPath | None,
    ref: StrPath | None,
) -> dict[str, Any]:
    args = ["index", "build", _path(container)]
    if sidecar is not None:
        args.append(_path(sidecar))
    if ref is not None:
        args += ["--ref", _path(ref)]
    args.append("--json")
    cmd = [binary, *args]
    proc = _invoke(binary, args, timeout=timeout)
    _raise_for_status(proc, cmd)
    return _parse_report(
        _decode(proc.stdout),
        what="index build",
        cmd=cmd,
        returncode=proc.returncode,
        stderr=_decode(proc.stderr),
    )


def _extract(
    binary: str,
    timeout: float | None,
    args: list[str],
    output: StrPath | None,
) -> bytes | str:
    output_path: str | None = None
    if output is not None:
        output_path = _path(output)
        if output_path != "-":
            args = [*args, output_path]
    cmd = [binary, *args]
    proc = _invoke(binary, args, timeout=timeout)
    _raise_for_status(proc, cmd)
    if output_path is None or output_path == "-":
        return proc.stdout
    return output_path


def _run(
    binary: str,
    args: Sequence[object],
    *,
    timeout: float | None,
    input: bytes | str | None,
    check: bool,
) -> subprocess.CompletedProcess[bytes]:
    cli_args = [_arg(a) for a in args]
    cmd = [binary, *cli_args]
    stdin_data: bytes | None
    if isinstance(input, str):
        stdin_data = input.encode()
    else:
        stdin_data = input
    proc = _invoke(binary, cli_args, timeout=timeout, input=stdin_data)
    if check:
        _raise_for_status(proc, cmd)
    return proc


# ---------------------------------------------------------------------------
# Backend selection and libontzip implementations
# ---------------------------------------------------------------------------


class _Target:
    __slots__ = ("backend", "bin_path", "lib", "lib_path")

    def __init__(
        self,
        backend: str,
        bin_path: str | None,
        lib: _lib.Libontzip | None,
        lib_path: str | None,
    ) -> None:
        self.backend = backend
        self.bin_path = bin_path
        self.lib = lib
        self.lib_path = lib_path


def _best_effort_binary() -> str | None:
    try:
        return find_binary()
    except OntzipNotFoundError:
        return None


def _resolve_explicit_bin(bin_path: StrPath) -> str:
    resolved = _path(bin_path)
    if not _is_executable_file(resolved):
        raise OntzipNotFoundError(
            f"ontzip binary not found or not executable: {resolved}",
            command=(resolved,),
        )
    return resolved


def _auto_library(bin_path: str | None) -> tuple[_lib.Libontzip | None, str | None]:
    if os.environ.get(_ENV_LIB):
        path = _lib.find_library(bin_path)
        return _lib.load_library(path), path
    path = _lib.discover_library(bin_path)
    if path is None:
        return None, None
    try:
        return _lib.load_library(path), path
    except OntzipLibraryError:
        return None, None


def _resolve_target(backend: str, bin_path: StrPath | None = None) -> _Target:
    if backend not in _BACKENDS:
        raise ValueError(
            f"unknown backend {backend!r} (expected 'auto', 'cli', or 'lib')"
        )
    if backend == "cli":
        resolved = (
            _resolve_explicit_bin(bin_path) if bin_path is not None else find_binary()
        )
        return _Target("cli", resolved, None, None)
    if backend == "lib":
        if bin_path is not None:
            resolved = _resolve_explicit_bin(bin_path)
        else:
            resolved = _best_effort_binary()
        lib_path = _lib.find_library(resolved)
        lib = _lib.load_library(lib_path)
        return _Target("lib", resolved, lib, lib_path)
    if bin_path is not None:
        resolved = _resolve_explicit_bin(bin_path)
        lib, lib_path = _auto_library(resolved)
        return _Target("auto", resolved, lib, lib_path)
    if os.environ.get(_ENV_BIN):
        resolved = find_binary()
        lib, lib_path = _auto_library(resolved)
        return _Target("auto", resolved, lib, lib_path)
    resolved = _best_effort_binary()
    lib, lib_path = _auto_library(resolved)
    if lib is None and resolved is None:
        find_binary()
    return _Target("auto", resolved, lib, lib_path)


def _require_binary(target: _Target, what: str) -> str:
    if target.bin_path is not None:
        return target.bin_path
    try:
        return find_binary()
    except OntzipNotFoundError as exc:
        raise OntzipNotFoundError(
            f"ontzip binary not found: {what} needs the CLI backend; "
            "set ONTZIP_BIN, put ontzip on PATH, or build the binary",
            command=(),
        ) from exc


def _cli_only(target: _Target, what: str) -> str:
    if target.backend == "lib":
        raise OntzipUnsupportedError(
            f"{what} is not supported by the lib backend; use backend='auto' or 'cli'",
            command=(target.lib_path,) if target.lib_path else (),
        )
    return _require_binary(target, what)


def _reject_lib_timeout(target: _Target, timeout: float | None) -> None:
    if timeout is not None and target.backend == "lib":
        raise OntzipUnsupportedError(
            "timeout is not supported by the lib backend (C ABI calls are "
            "synchronous); pass timeout=None or use backend='auto' or 'cli'",
            command=(target.lib_path,) if target.lib_path else (),
        )


def _utf8_bytes(value: StrPath) -> bytes | None:
    text = _path(value)
    try:
        return text.encode("utf-8")
    except UnicodeEncodeError:
        return None


def _lib_encode_eligible(
    target: _Target,
    timeout: float | None,
    input: StrPath,
    output: StrPath,
    codec: str,
    threads: int | None,
    ref: StrPath | None,
    model: StrPath | None,
    block_size: int | str | None,
    extra_args: Sequence[str],
) -> tuple[bool, str]:
    if target.lib is None:
        return False, "libontzip not available"
    if timeout is not None:
        return False, "timeout is not supported by the lib backend"
    if block_size is not None:
        return False, "block_size is not supported by the lib backend"
    if extra_args:
        return False, "extra_args are not supported by the lib backend"
    in_path = _path(input)
    out_path = _path(output)
    if in_path == "-" or out_path == "-":
        return False, "stdin/stdout ('-') is not supported by the lib backend"
    if _utf8_bytes(input) is None or _utf8_bytes(output) is None:
        return False, "non-UTF-8 paths are not supported by the lib backend"
    if ref is not None and _utf8_bytes(ref) is None:
        return False, "non-UTF-8 ref paths are not supported by the lib backend"
    if model is not None and _utf8_bytes(model) is None:
        return False, "non-UTF-8 model paths are not supported by the lib backend"
    codec_str = str(codec)
    spec = _report.parse_codec_spec(codec_str)
    if spec is None:
        return False, f"unknown codec: {codec_str}"
    if threads is not None and not (1 <= threads <= 64):
        return False, f"threads out of range (1..64): {threads}"
    if spec[0] == _report.CODEC_AUTO:
        try:
            with open(in_path, "rb") as fh:
                magic4 = fh.read(4)
        except OSError:
            magic4 = b""
        if magic4 == b"PQT0":
            return False, (
                "table/PQT0 inputs with codec 'auto' are not supported by the "
                "lib backend"
            )
    if spec[0] == _report.CODEC_SIGNAL_SF:
        try:
            with open(in_path, "rb") as fh:
                head = fh.read(8)
        except OSError:
            head = b""
        if _report.is_pod5_magic(head) and not _report.zstd_available():
            return False, (
                "signal-sf encode on POD5 input needs Python's compression.zstd "
                "to reconstruct the CLI report"
            )
    return True, ""


def _lib_encode(
    target: _Target,
    input: StrPath,
    output: StrPath,
    codec: str,
    threads: int | None,
    ref: StrPath | None,
    model: StrPath | None,
) -> EncodeResult:
    lib = target.lib
    assert lib is not None
    in_path = _path(input)
    out_path = _path(output)
    codec_str = str(codec)
    ref_path = None if ref is None else _path(ref)
    model_path = None if model is None else _path(model)
    t0 = time.perf_counter_ns()
    lib.encode_file(in_path, out_path, codec_str, threads or 0, ref_path, model_path)
    elapsed_ms = (time.perf_counter_ns() - t0) // 1_000_000
    try:
        info = _json.loads(lib.info_json(out_path, None).decode("utf-8"))
        report_text, report = _report.synthesize_encode_report(
            in_path, out_path, codec_str, threads, info, elapsed_ms
        )
    except (OntzipError, _report.ReportUnavailable, UnicodeDecodeError, ValueError) as exc:
        if target.backend == "auto" and target.bin_path is not None:
            return _encode_cli(
                target.bin_path, None, input, output, codec, threads, ref, model,
                None, (),
            )
        if isinstance(exc, OntzipError):
            raise
        raise OntzipUnsupportedError(
            "encode: could not reconstruct the CLI report from libontzip "
            f"({exc}); use backend='auto' or 'cli'",
            command=(lib.path, "ontzip_encode_file"),
        ) from exc
    return EncodeResult(
        bytes_in=int(report["raw_bytes"]),
        bytes_out=int(report["comp_bytes"]),
        ratio=float(report["ratio"]),
        seconds=int(report["encode_ms"]) / 1000.0,
        stdout=report_text,
    )


def _encode_dispatch(
    target: _Target,
    timeout: float | None,
    input: StrPath,
    output: StrPath,
    codec: str,
    threads: int | None,
    ref: StrPath | None,
    model: StrPath | None,
    block_size: int | str | None,
    extra_args: Sequence[str],
) -> EncodeResult:
    threads_int = None if threads is None else int(threads)
    ok, reason = _lib_encode_eligible(
        target, timeout, input, output, codec, threads_int, ref, model,
        block_size, extra_args,
    )
    if ok:
        return _lib_encode(target, input, output, codec, threads_int, ref, model)
    if target.backend == "lib":
        _reject_lib_timeout(target, timeout)
        if reason.startswith("unknown codec: ") or reason.startswith("threads out of range"):
            raise OntzipError(
                f"libontzip ontzip_encode_file failed with status 2: {reason} "
                f"(library: {target.lib_path})",
                returncode=2,
                stderr=f"ontzip: {reason}",
                command=(target.lib_path, "ontzip_encode_file"),
            )
        raise OntzipUnsupportedError(
            f"encode: {reason}; use backend='auto' or 'cli'",
            command=(target.lib_path,) if target.lib_path else (),
        )
    binary = _require_binary(target, "encode")
    return _encode_cli(
        binary, timeout, input, output, codec, threads_int, ref, model,
        block_size, extra_args,
    )


def _buffer_decode_supported(path: str) -> bool:
    try:
        with open(path, "rb") as fh:
            head = fh.read(64)
    except OSError:
        return True
    if head[:4] == b"PQTZ" or head[:4] == b"CRAM":
        return False
    if head[:4] == b"ONTZ" and len(head) >= 60:
        codec = head[5]
        if codec in (
            _report.CODEC_POD5,
            _report.CODEC_BAM,
            _report.CODEC_BAM2,
            _report.CODEC_CRAM,
        ):
            return False
        if head[56:60] in (b"P5MD", b"P5FB", b"P5SG", b"SFMD"):
            return False
    return True


def _lib_decode_eligible(
    target: _Target,
    timeout: float | None,
    input: StrPath,
    output: StrPath | None,
    in_path: str,
    want_bytes: bool,
    threads: int | None,
    ref: StrPath | None,
) -> tuple[bool, str]:
    if target.lib is None:
        return False, "libontzip not available"
    if timeout is not None:
        return False, "timeout is not supported by the lib backend"
    if in_path == "-":
        return False, "stdin ('-') is not supported by the lib backend"
    if _utf8_bytes(input) is None:
        return False, "non-UTF-8 paths are not supported by the lib backend"
    if not want_bytes and _utf8_bytes(output) is None:  # type: ignore[arg-type]
        return False, "non-UTF-8 output paths are not supported by the lib backend"
    if ref is not None and _utf8_bytes(ref) is None:
        return False, "non-UTF-8 ref paths are not supported by the lib backend"
    if threads is not None and not (1 <= threads <= 64):
        return False, f"threads out of range (1..64): {threads}"
    if want_bytes and not _buffer_decode_supported(in_path):
        return False, (
            "in-memory decode (output=None or '-') of this container type is "
            "not supported by the lib backend buffer API; pass an output path "
            "or use the CLI"
        )
    return True, ""


def _lib_decode(
    target: _Target,
    in_path: str,
    out_path: str | None,
    want_bytes: bool,
    threads: int | None,
    ref: StrPath | None,
) -> bytes | str:
    lib = target.lib
    assert lib is not None
    ref_path = None if ref is None else _path(ref)
    if want_bytes:
        try:
            with open(in_path, "rb") as fh:
                container = fh.read()
        except OSError as exc:
            raise OntzipError(
                f"libontzip ontzip_decode_buffer failed with status 1: "
                f"I/O error: {in_path} (library: {lib.path})",
                returncode=1,
                stderr="ontzip: I/O error",
                command=(lib.path, "ontzip_decode_buffer"),
            ) from exc
        return lib.decode_buffer(container, threads or 0, ref_path)
    assert out_path is not None
    lib.decode_file(in_path, out_path, threads or 0, ref_path)
    return out_path


def _decode_dispatch(
    target: _Target,
    timeout: float | None,
    input: StrPath,
    output: StrPath | None,
    threads: int | None,
    ref: StrPath | None,
) -> bytes | str:
    threads_int = None if threads is None else int(threads)
    in_path = _path(input)
    out_path = None if output is None else _path(output)
    want_bytes = out_path is None or out_path == "-"
    ok, reason = _lib_decode_eligible(
        target, timeout, input, output, in_path, want_bytes, threads_int, ref
    )
    if ok:
        return _lib_decode(target, in_path, out_path, want_bytes, threads_int, ref)
    if target.backend == "lib":
        _reject_lib_timeout(target, timeout)
        if reason.startswith("threads out of range"):
            raise OntzipError(
                f"libontzip ontzip_decode_file failed with status 2: {reason} "
                f"(library: {target.lib_path})",
                returncode=2,
                stderr=f"ontzip: {reason}",
                command=(target.lib_path, "ontzip_decode_file"),
            )
        raise OntzipUnsupportedError(
            f"decode: {reason}; use backend='auto' or 'cli'",
            command=(target.lib_path,) if target.lib_path else (),
        )
    binary = _require_binary(target, "decode")
    return _decode_cli(binary, timeout, input, output, threads_int, ref)


def _lib_verify_eligible(
    target: _Target,
    timeout: float | None,
    path: StrPath,
    path_str: str,
    ref: StrPath | None,
) -> tuple[bool, str]:
    if target.lib is None:
        return False, "libontzip not available"
    if timeout is not None:
        return False, "timeout is not supported by the lib backend"
    if path_str == "-":
        return False, "stdin ('-') is not supported by the lib backend"
    if _utf8_bytes(path) is None:
        return False, "non-UTF-8 paths are not supported by the lib backend"
    if ref is not None and _utf8_bytes(ref) is None:
        return False, "non-UTF-8 ref paths are not supported by the lib backend"
    return True, ""


def _lib_verify(target: _Target, path_str: str, ref: StrPath | None) -> VerifyResult:
    lib = target.lib
    assert lib is not None
    ref_path = None if ref is None else _path(ref)
    t0 = time.perf_counter_ns()
    rc, msg = lib.verify_file(path_str, ref_path)
    elapsed_ms = (time.perf_counter_ns() - t0) // 1_000_000
    if rc == 0:
        try:
            info = _json.loads(lib.info_json(path_str, None).decode("utf-8"))
            blocks, raw_bytes = _report.verify_ok_fields(path_str, info)
        except (OntzipError, UnicodeDecodeError, ValueError) as exc:
            if target.backend == "auto" and target.bin_path is not None:
                return _verify_cli(target.bin_path, None, path_str, ref)
            if isinstance(exc, OntzipError):
                raise
            raise OntzipUnsupportedError(
                "verify: could not reconstruct the CLI report from libontzip "
                f"({exc}); use backend='auto' or 'cli'",
                command=(lib.path, "ontzip_verify_file"),
            ) from exc
        stdout = _report.verify_json_text(
            path_str, blocks, blocks, 0, raw_bytes, True, "", elapsed_ms
        )
        return VerifyResult(
            ok=True,
            blocks=blocks,
            blocks_ok=blocks,
            blocks_failed=0,
            raw_bytes=raw_bytes,
            first_error="",
            elapsed_ms=elapsed_ms,
            stdout=stdout,
        )
    parsed = _report.parse_verify_error(msg)
    if parsed is None:
        lib.raise_error(rc, msg, "ontzip_verify_file")
    failed, total, tag = parsed
    blocks_ok = total - failed
    if blocks_ok > 0 and target.backend == "auto" and target.bin_path is not None:
        return _verify_cli(target.bin_path, None, path_str, ref)
    stdout = _report.verify_json_text(
        path_str, total, blocks_ok, failed, 0, False, tag, elapsed_ms
    )
    return VerifyResult(
        ok=False,
        blocks=total,
        blocks_ok=blocks_ok,
        blocks_failed=failed,
        raw_bytes=0,
        first_error=tag,
        elapsed_ms=elapsed_ms,
        stdout=stdout,
    )


def _verify_dispatch(
    target: _Target,
    timeout: float | None,
    path: StrPath,
    ref: StrPath | None,
) -> VerifyResult:
    path_str = _path(path)
    ok, reason = _lib_verify_eligible(target, timeout, path, path_str, ref)
    if ok:
        return _lib_verify(target, path_str, ref)
    if target.backend == "lib":
        _reject_lib_timeout(target, timeout)
        raise OntzipUnsupportedError(
            f"verify: {reason}; use backend='auto' or 'cli'",
            command=(target.lib_path,) if target.lib_path else (),
        )
    binary = _require_binary(target, "verify")
    return _verify_cli(binary, timeout, path, ref)


def _lib_info_eligible(
    target: _Target,
    timeout: float | None,
    path: StrPath,
    path_str: str,
    as_json: bool,
) -> tuple[bool, str]:
    if target.lib is None:
        return False, "libontzip not available"
    if timeout is not None:
        return False, "timeout is not supported by the lib backend"
    if not as_json:
        return False, "info(json=False) returns the CLI text report and is not supported by the lib backend"
    if path_str == "-":
        return False, "stdin ('-') is not supported by the lib backend"
    if _utf8_bytes(path) is None:
        return False, "non-UTF-8 paths are not supported by the lib backend"
    return True, ""


def _lib_info(target: _Target, path_str: str) -> dict[str, Any]:
    lib = target.lib
    assert lib is not None
    raw = lib.info_json(path_str, None)
    try:
        text = raw.decode("utf-8")
        value = _json.loads(text)
    except (UnicodeDecodeError, _json.JSONDecodeError) as exc:
        raise OntzipError(
            f"could not parse info JSON report from libontzip: {exc}",
            returncode=0,
            stderr="",
            command=(lib.path, "ontzip_info_json"),
        ) from exc
    if not isinstance(value, dict):
        raise OntzipError(
            f"expected a JSON object for the info report, got {type(value).__name__}",
            returncode=0,
            stderr="",
            command=(lib.path, "ontzip_info_json"),
        )
    return value


def _info_dispatch(
    target: _Target,
    timeout: float | None,
    path: StrPath,
    as_json: bool,
) -> dict[str, Any] | str:
    path_str = _path(path)
    ok, reason = _lib_info_eligible(target, timeout, path, path_str, as_json)
    if ok:
        return _lib_info(target, path_str)
    if target.backend == "lib":
        _reject_lib_timeout(target, timeout)
        raise OntzipUnsupportedError(
            f"info: {reason}; use backend='auto' or 'cli'",
            command=(target.lib_path,) if target.lib_path else (),
        )
    binary = _require_binary(target, "info")
    return _info_cli(binary, timeout, path, as_json)


# ---------------------------------------------------------------------------
# Public module-level functions
# ---------------------------------------------------------------------------


def encode(
    input: StrPath,
    output: StrPath,
    codec: str = "auto",
    threads: int | None = None,
    ref: StrPath | None = None,
    model: StrPath | None = None,
    block_size: int | str | None = None,
    extra_args: Sequence[str] = (),
    *,
    timeout: float | None = None,
    backend: str = "auto",
) -> EncodeResult:
    """Compress ``input`` into an ONTZ container at ``output``.

    Runs ``ontzip enc --codec <codec> --json ... <input> <output>`` through the
    selected backend. Paths may be ``str``, ``bytes``, or path-like.
    ``output="-"`` streams the container to the current process's stdout and
    parses the JSON report from stderr; use :func:`run` if you need the
    container bytes in Python.

    Args:
        input: Input file path, or ``"-"`` to read stdin.
        output: Container file path, or ``"-"`` to write to stdout.
        codec: Codec name accepted by ``ontzip enc --codec`` (default
            ``"auto"``).
        threads: Worker thread count (CLI default 4 when ``None``).
        ref: Reference FASTA path for reference-guided codecs.
        model: Model file path (``fastq-nn`` / ``*-sf`` codecs).
        block_size: Raw block size in bytes or with a ``K``/``M``/``G`` suffix.
        extra_args: Additional CLI flags appended before the positional paths
            (for example ``("--verify", "--index")`` or ``("--profile", "max")``).
        timeout: Seconds before the subprocess is killed (CLI backend only; a
            non-``None`` timeout selects the CLI under ``backend="auto"`` and
            raises :class:`OntzipUnsupportedError` with ``backend="lib"``).
        backend: ``"auto"`` (default; libontzip when available with CLI
            fallback), ``"cli"``, or ``"lib"`` (requires the shared library).

    Returns:
        An :class:`EncodeResult` with sizes, ratio, encoder seconds, and the
        raw JSON report text.

    Raises:
        OntzipError: The backend exited non-zero / returned an error status
            (``returncode`` 1 or 2) or could not be started.
        OntzipTimeoutError: The invocation exceeded ``timeout``.
        OntzipLibraryError: ``backend="lib"`` and the shared library is missing
            or cannot be loaded.
        OntzipUnsupportedError: ``backend="lib"`` with an option the C ABI
            does not support (``block_size``, ``extra_args``, ``timeout``,
            stdin/stdout, non-UTF-8 paths, PQT0 table inputs).
    """
    target = _resolve_target(backend)
    return _encode_dispatch(
        target, timeout, input, output, codec, threads, ref, model, block_size,
        extra_args,
    )


def decode(
    input: StrPath,
    output: StrPath | None = None,
    threads: int | None = None,
    ref: StrPath | None = None,
    *,
    timeout: float | None = None,
    backend: str = "auto",
) -> bytes | str:
    """Decompress an ONTZ container.

    Args:
        input: Container path, or ``"-"`` to read stdin.
        output: Output file path. When ``None`` (or ``"-"``) the decoded bytes
            are returned as ``bytes``; otherwise the output file is written and
            its path is returned.
        threads: Worker thread count (CLI default 4 when ``None``).
        ref: Reference FASTA path for reference-guided codecs (BAM, CRAM).
        timeout: Seconds before the subprocess is killed (CLI backend only).
        backend: ``"auto"`` (default), ``"cli"``, or ``"lib"``.

    Returns:
        Decoded ``bytes`` when ``output`` is ``None``/``"-"``, else the output
        path as ``str``.

    Raises:
        OntzipError: The backend exited non-zero or could not be started.
        OntzipTimeoutError: The invocation exceeded ``timeout``.
        OntzipLibraryError: ``backend="lib"`` and the shared library is missing.
        OntzipUnsupportedError: ``backend="lib"`` with a CLI-only feature
            (stdin, non-UTF-8 paths, timeout, or in-memory decode of a
            BAM/BAM2/POD5/CRAM/signal-sf POD5/table container).
    """
    target = _resolve_target(backend)
    return _decode_dispatch(target, timeout, input, output, threads, ref)


def verify(
    path: StrPath,
    ref: StrPath | None = None,
    *,
    timeout: float | None = None,
    backend: str = "auto",
) -> VerifyResult:
    """Decode every block of a container and verify its checksums.

    Args:
        path: Container file path.
        ref: Reference FASTA path for reference-guided codecs.
        timeout: Seconds before the subprocess is killed (CLI backend only).
        backend: ``"auto"`` (default), ``"cli"``, or ``"lib"``.

    Returns:
        A :class:`VerifyResult`. Verification failures are reported with
        ``ok=False`` rather than raised.

    Raises:
        OntzipError: The backend failed without a verification report (for
            example a missing file, ``returncode`` 1) or could not be started.
        OntzipTimeoutError: The invocation exceeded ``timeout``.
        OntzipLibraryError: ``backend="lib"`` and the shared library is missing.
        OntzipUnsupportedError: ``backend="lib"`` with stdin, a non-UTF-8 path,
            or a timeout.
    """
    target = _resolve_target(backend)
    return _verify_dispatch(target, timeout, path, ref)


@overload
def info(
    path: StrPath,
    json: Literal[True] = True,
    *,
    timeout: float | None = None,
    backend: str = "auto",
) -> dict[str, Any]: ...


@overload
def info(
    path: StrPath,
    json: Literal[False],
    *,
    timeout: float | None = None,
    backend: str = "auto",
) -> str: ...


def info(
    path: StrPath,
    json: bool = True,
    *,
    timeout: float | None = None,
    backend: str = "auto",
) -> dict[str, Any] | str:
    """Inspect container metadata and its block table.

    Args:
        path: Container file path.
        json: When ``True`` (default) return the parsed ``ontzip.info.v1``
            dictionary (or signal-sf info JSON); when ``False`` return the
            CLI's plain-text report (CLI backend only).
        timeout: Seconds before the subprocess is killed (CLI backend only).
        backend: ``"auto"`` (default), ``"cli"``, or ``"lib"``.

    Returns:
        Parsed JSON object or report text.

    Raises:
        OntzipError: The backend exited non-zero or could not be started.
        OntzipTimeoutError: The invocation exceeded ``timeout``.
        OntzipLibraryError: ``backend="lib"`` and the shared library is missing.
        OntzipUnsupportedError: ``backend="lib"`` with ``json=False``, stdin,
            a non-UTF-8 path, or a timeout.
    """
    target = _resolve_target(backend)
    return _info_dispatch(target, timeout, path, json)


def index_build(
    container: StrPath,
    sidecar: StrPath | None = None,
    ref: StrPath | None = None,
    *,
    timeout: float | None = None,
    backend: str = "auto",
) -> dict[str, Any]:
    """Build a sidecar ``.oidx`` record index for a container.

    Requires the CLI backend (the C ABI does not cover random access).

    Args:
        container: Container file path (must be seekable).
        sidecar: Output index path; ``None`` uses the CLI default
            ``<container>.oidx``.
        ref: Reference FASTA path for reference-guided codecs.
        timeout: Seconds before the subprocess is killed.
        backend: ``"auto"`` (default), ``"cli"``, or ``"lib"`` (raises
            :class:`OntzipUnsupportedError`).

    Returns:
        Parsed JSON report from ``ontzip index build --json``.

    Raises:
        OntzipError: The CLI exited non-zero or could not be started.
        OntzipTimeoutError: The invocation exceeded ``timeout``.
        OntzipUnsupportedError: ``backend="lib"``.
    """
    target = _resolve_target(backend)
    binary = _cli_only(target, "index_build")
    return _index_build(binary, timeout, container, sidecar, ref)


def get_record(
    container: StrPath,
    ordinal: int,
    output: StrPath | None = None,
    *,
    index: StrPath | None = None,
    ref: StrPath | None = None,
    timeout: float | None = None,
    backend: str = "auto",
) -> bytes | str:
    """Extract one record (by ordinal) from an indexed container.

    Requires the CLI backend (the C ABI does not cover random access).

    Args:
        container: Container file path.
        ordinal: Zero-based record ordinal.
        output: Output file path; ``None``/``"-"`` returns the record bytes.
        index: Explicit sidecar path; ``None`` auto-detects
            ``<container>.oidx``.
        ref: Reference FASTA path for reference-guided codecs.
        timeout: Seconds before the subprocess is killed.
        backend: ``"auto"`` (default), ``"cli"``, or ``"lib"`` (raises
            :class:`OntzipUnsupportedError`).

    Returns:
        Record ``bytes`` when ``output`` is ``None``/``"-"``, else the output
        path as ``str``.

    Raises:
        OntzipError: The CLI exited non-zero (for example a missing index) or
            could not be started.
        OntzipTimeoutError: The invocation exceeded ``timeout``.
        OntzipUnsupportedError: ``backend="lib"``.
    """
    target = _resolve_target(backend)
    binary = _cli_only(target, "get_record")
    args = ["get-record", _path(container), str(int(ordinal))]
    if index is not None:
        args += ["--index", _path(index)]
    if ref is not None:
        args += ["--ref", _path(ref)]
    return _extract(binary, timeout, args, output)


def get_region(
    container: StrPath,
    chrom: str,
    start: int,
    end: int,
    output: StrPath | None = None,
    *,
    index: StrPath | None = None,
    ref: StrPath | None = None,
    timeout: float | None = None,
    backend: str = "auto",
) -> bytes | str:
    """Extract records overlapping ``chrom:start-end`` from an indexed container.

    Requires a region index in the sidecar (for example a VCF container built
    with ``--index``). Formats without region records fail cleanly with exit 1
    and ``OntzipError``. Requires the CLI backend.

    Args:
        container: Container file path.
        chrom: Contig/chromosome name.
        start: Zero-based start coordinate.
        end: End coordinate.
        output: Output file path; ``None``/``"-"`` returns the region bytes.
        index: Explicit sidecar path; ``None`` auto-detects
            ``<container>.oidx``.
        ref: Reference FASTA path for reference-guided codecs.
        timeout: Seconds before the subprocess is killed.
        backend: ``"auto"`` (default), ``"cli"``, or ``"lib"`` (raises
            :class:`OntzipUnsupportedError`).

    Returns:
        Region ``bytes`` when ``output`` is ``None``/``"-"``, else the output
        path as ``str``.

    Raises:
        OntzipError: The CLI exited non-zero or could not be started.
        OntzipTimeoutError: The invocation exceeded ``timeout``.
        OntzipUnsupportedError: ``backend="lib"``.
    """
    target = _resolve_target(backend)
    binary = _cli_only(target, "get_region")
    args = [
        "get-region",
        _path(container),
        str(chrom),
        str(int(start)),
        str(int(end)),
    ]
    if index is not None:
        args += ["--index", _path(index)]
    if ref is not None:
        args += ["--ref", _path(ref)]
    return _extract(binary, timeout, args, output)


def get_block(
    container: StrPath,
    seq: int,
    output: StrPath | None = None,
    *,
    index: StrPath | None = None,
    ref: StrPath | None = None,
    timeout: float | None = None,
    backend: str = "auto",
) -> bytes | str:
    """Decode one block (by sequence number) from a container.

    Requires the CLI backend (the C ABI does not cover random access).

    Args:
        container: Container file path.
        seq: Zero-based block sequence number.
        output: Output file path; ``None``/``"-"`` returns the block bytes.
        index: Optional sidecar path passed as ``--index``.
        ref: Reference FASTA path for reference-guided codecs.
        timeout: Seconds before the subprocess is killed.
        backend: ``"auto"`` (default), ``"cli"``, or ``"lib"`` (raises
            :class:`OntzipUnsupportedError`).

    Returns:
        Block ``bytes`` when ``output`` is ``None``/``"-"``, else the output
        path as ``str``.

    Raises:
        OntzipError: The CLI exited non-zero or could not be started.
        OntzipTimeoutError: The invocation exceeded ``timeout``.
        OntzipUnsupportedError: ``backend="lib"``.
    """
    target = _resolve_target(backend)
    binary = _cli_only(target, "get_block")
    args = ["get-block", _path(container), str(int(seq))]
    if index is not None:
        args += ["--index", _path(index)]
    if ref is not None:
        args += ["--ref", _path(ref)]
    return _extract(binary, timeout, args, output)


def run(
    *args: object,
    timeout: float | None = None,
    input: bytes | str | None = None,
    check: bool = True,
    backend: str = "auto",
) -> subprocess.CompletedProcess[bytes]:
    """Run an arbitrary ``ontzip`` command (raw escape hatch, CLI only).

    Args:
        *args: CLI arguments, for example ``("codecs", "--json")``. Path-like
            and ``bytes`` arguments are converted with :func:`os.fspath` /
            :func:`os.fsdecode`.
        timeout: Seconds before the subprocess is killed.
        input: Optional bytes (or text, encoded as UTF-8) fed to the CLI's
            stdin; when ``None`` the parent's stdin is inherited.
        check: When ``True`` (default), raise :class:`OntzipError` on a
            non-zero exit status; when ``False`` return the completed process.
        backend: ``"auto"`` (default), ``"cli"``, or ``"lib"`` (raises
            :class:`OntzipUnsupportedError`).

    Returns:
        ``subprocess.CompletedProcess`` with ``stdout``/``stderr`` as ``bytes``.

    Raises:
        OntzipError: ``check=True`` and the CLI exited non-zero, or the binary
            could not be started.
        OntzipTimeoutError: The invocation exceeded ``timeout``.
        OntzipUnsupportedError: ``backend="lib"``.
    """
    target = _resolve_target(backend)
    binary = _cli_only(target, "run")
    return _run(binary, args, timeout=timeout, input=input, check=check)


class Ontzip:
    """Client bound to one backend (shared library and/or ``ontzip`` binary).

    Args:
        bin_path: Path to the executable. ``None`` resolves it with
            :func:`find_binary` (optional when the lib backend is available);
            an explicit path must be an executable file.
        timeout: Default timeout in seconds applied to every method call that
            does not pass its own ``timeout``. A non-``None`` timeout selects
            the CLI backend under ``backend="auto"`` and raises
            :class:`OntzipUnsupportedError` with ``backend="lib"`` (the C ABI
            calls are synchronous and cannot be interrupted).
        backend: ``"auto"`` (default; libontzip when discoverable with CLI
            fallback), ``"cli"``, or ``"lib"`` (requires the shared library).

    Raises:
        OntzipNotFoundError: The binary cannot be found or is not executable.
        OntzipLibraryError: ``backend="lib"`` and the shared library is missing
            or cannot be loaded.
        ValueError: ``backend`` is not ``"auto"``, ``"cli"``, or ``"lib"``.
    """

    def __init__(
        self,
        bin_path: StrPath | None = None,
        *,
        timeout: float | None = None,
        backend: str = "auto",
    ) -> None:
        target = _resolve_target(backend, bin_path)
        self._target = target
        self.bin_path = target.bin_path
        self.lib_path = target.lib_path
        self.backend = backend
        self.timeout = timeout

    def __repr__(self) -> str:
        return (
            f"Ontzip(bin_path={self.bin_path!r}, timeout={self.timeout!r}, "
            f"backend={self.backend!r}, lib_path={self.lib_path!r})"
        )

    def _timeout(self, timeout: float | None) -> float | None:
        return self.timeout if timeout is None else timeout

    def run(
        self,
        *args: object,
        timeout: float | None = None,
        input: bytes | str | None = None,
        check: bool = True,
    ) -> subprocess.CompletedProcess[bytes]:
        """Run an arbitrary ``ontzip`` command; see :func:`run`."""
        binary = _cli_only(self._target, "run")
        return _run(
            binary,
            args,
            timeout=self._timeout(timeout),
            input=input,
            check=check,
        )

    def encode(
        self,
        input: StrPath,
        output: StrPath,
        codec: str = "auto",
        threads: int | None = None,
        ref: StrPath | None = None,
        model: StrPath | None = None,
        block_size: int | str | None = None,
        extra_args: Sequence[str] = (),
        *,
        timeout: float | None = None,
    ) -> EncodeResult:
        """Compress ``input`` to ``output``; see :func:`encode`."""
        return _encode_dispatch(
            self._target,
            self._timeout(timeout),
            input,
            output,
            codec,
            threads,
            ref,
            model,
            block_size,
            extra_args,
        )

    def decode(
        self,
        input: StrPath,
        output: StrPath | None = None,
        threads: int | None = None,
        ref: StrPath | None = None,
        *,
        timeout: float | None = None,
    ) -> bytes | str:
        """Decompress ``input``; see :func:`decode`."""
        return _decode_dispatch(
            self._target,
            self._timeout(timeout),
            input,
            output,
            threads,
            ref,
        )

    def verify(
        self,
        path: StrPath,
        ref: StrPath | None = None,
        *,
        timeout: float | None = None,
    ) -> VerifyResult:
        """Verify a container; see :func:`verify`."""
        return _verify_dispatch(self._target, self._timeout(timeout), path, ref)

    @overload
    def info(
        self,
        path: StrPath,
        json: Literal[True] = True,
        *,
        timeout: float | None = None,
    ) -> dict[str, Any]: ...

    @overload
    def info(
        self,
        path: StrPath,
        json: Literal[False],
        *,
        timeout: float | None = None,
    ) -> str: ...

    def info(
        self,
        path: StrPath,
        json: bool = True,
        *,
        timeout: float | None = None,
    ) -> dict[str, Any] | str:
        """Inspect a container; see :func:`info`."""
        return _info_dispatch(self._target, self._timeout(timeout), path, json)

    def index_build(
        self,
        container: StrPath,
        sidecar: StrPath | None = None,
        ref: StrPath | None = None,
        *,
        timeout: float | None = None,
    ) -> dict[str, Any]:
        """Build a sidecar record index; see :func:`index_build`."""
        binary = _cli_only(self._target, "index_build")
        return _index_build(
            binary, self._timeout(timeout), container, sidecar, ref
        )

    def get_record(
        self,
        container: StrPath,
        ordinal: int,
        output: StrPath | None = None,
        *,
        index: StrPath | None = None,
        ref: StrPath | None = None,
        timeout: float | None = None,
    ) -> bytes | str:
        """Extract one record; see :func:`get_record`."""
        binary = _cli_only(self._target, "get_record")
        args = ["get-record", _path(container), str(int(ordinal))]
        if index is not None:
            args += ["--index", _path(index)]
        if ref is not None:
            args += ["--ref", _path(ref)]
        return _extract(binary, self._timeout(timeout), args, output)

    def get_region(
        self,
        container: StrPath,
        chrom: str,
        start: int,
        end: int,
        output: StrPath | None = None,
        *,
        index: StrPath | None = None,
        ref: StrPath | None = None,
        timeout: float | None = None,
    ) -> bytes | str:
        """Extract a region; see :func:`get_region`."""
        binary = _cli_only(self._target, "get_region")
        args = [
            "get-region",
            _path(container),
            str(chrom),
            str(int(start)),
            str(int(end)),
        ]
        if index is not None:
            args += ["--index", _path(index)]
        if ref is not None:
            args += ["--ref", _path(ref)]
        return _extract(binary, self._timeout(timeout), args, output)

    def get_block(
        self,
        container: StrPath,
        seq: int,
        output: StrPath | None = None,
        *,
        index: StrPath | None = None,
        ref: StrPath | None = None,
        timeout: float | None = None,
    ) -> bytes | str:
        """Decode one block; see :func:`get_block`."""
        binary = _cli_only(self._target, "get_block")
        args = ["get-block", _path(container), str(int(seq))]
        if index is not None:
            args += ["--index", _path(index)]
        if ref is not None:
            args += ["--ref", _path(ref)]
        return _extract(binary, self._timeout(timeout), args, output)
