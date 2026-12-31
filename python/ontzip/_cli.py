"""Subprocess-backed implementation of the :mod:`ontzip` Python package.

The package wraps the compiled ``ontzip`` command-line executable. Every
public function is a thin, typed layer over one CLI invocation; no third-party
dependencies are used.
"""

from __future__ import annotations

import json as _json
import os
import shutil
import subprocess
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Literal, Sequence, Union, overload

StrPath = Union[str, bytes, os.PathLike]

__all__ = [
    "EncodeResult",
    "Ontzip",
    "OntzipError",
    "OntzipNotFoundError",
    "OntzipTimeoutError",
    "VerifyResult",
    "decode",
    "encode",
    "find_binary",
    "get_block",
    "get_record",
    "get_region",
    "index_build",
    "info",
    "run",
    "verify",
]

_ENV_BIN = "ONTZIP_BIN"


class OntzipError(RuntimeError):
    """Raised when an ``ontzip`` invocation fails.

    Attributes:
        returncode: Process exit status, or ``None`` when the process could not
            be started or timed out. ``1`` is a runtime/I/O/container/codec
            error, ``2`` is a usage error, ``101`` is an internal trap.
        stderr: Decoded standard-error text from the CLI (possibly empty).
        command: The argument vector that was executed, including the binary.
    """

    def __init__(
        self,
        message: str,
        *,
        returncode: int | None = None,
        stderr: str = "",
        command: Sequence[str] = (),
    ) -> None:
        super().__init__(message)
        self.returncode = returncode
        self.stderr = stderr
        self.command = tuple(command)


class OntzipNotFoundError(OntzipError):
    """Raised when no usable ``ontzip`` executable can be found or started."""


class OntzipTimeoutError(OntzipError):
    """Raised when an ``ontzip`` invocation exceeds its timeout."""


@dataclass(frozen=True)
class EncodeResult:
    """Result of :func:`encode`.

    Attributes:
        bytes_in: Raw input size reported by the CLI (``raw_bytes``).
        bytes_out: Container size reported by the CLI (``comp_bytes``).
        ratio: Compression ratio ``bytes_in / bytes_out`` (``> 1`` is smaller).
        seconds: Encoder time reported by the CLI in seconds (``encode_ms``
            divided by 1000; excludes process startup and Python overhead).
        stdout: Raw JSON encode report text. It comes from the CLI's stdout for
            file output, or from stderr when ``output="-"`` (the container
            itself is then written to stdout).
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


def _encode(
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


def _decode_call(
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


def _verify(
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


def _info(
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
) -> EncodeResult:
    """Compress ``input`` into an ONTZ container at ``output``.

    Runs ``ontzip enc --codec <codec> --json ... <input> <output>``. Paths may
    be ``str``, ``bytes``, or path-like. ``output="-"`` streams the container
    to the current process's stdout and parses the JSON report from stderr;
    use :func:`run` if you need the container bytes in Python.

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
        timeout: Seconds before the subprocess is killed.

    Returns:
        An :class:`EncodeResult` with sizes, ratio, encoder seconds, and the
        raw JSON report text.

    Raises:
        OntzipError: The CLI exited non-zero (``returncode`` 1 or 2) or could
            not be started.
        OntzipTimeoutError: The invocation exceeded ``timeout``.
    """
    return _encode(
        find_binary(),
        timeout,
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
    input: StrPath,
    output: StrPath | None = None,
    threads: int | None = None,
    ref: StrPath | None = None,
    *,
    timeout: float | None = None,
) -> bytes | str:
    """Decompress an ONTZ container.

    Args:
        input: Container path, or ``"-"`` to read stdin.
        output: Output file path. When ``None`` (or ``"-"``) the CLI streams
            the decoded bytes to stdout and they are returned as ``bytes``;
            otherwise the output file is written and its path is returned.
        threads: Worker thread count (CLI default 4 when ``None``).
        ref: Reference FASTA path for reference-guided codecs (BAM, CRAM).
        timeout: Seconds before the subprocess is killed.

    Returns:
        Decoded ``bytes`` when ``output`` is ``None``/``"-"``, else the output
        path as ``str``.

    Raises:
        OntzipError: The CLI exited non-zero or could not be started.
        OntzipTimeoutError: The invocation exceeded ``timeout``.
    """
    return _decode_call(find_binary(), timeout, input, output, threads, ref)


def verify(
    path: StrPath,
    ref: StrPath | None = None,
    *,
    timeout: float | None = None,
) -> VerifyResult:
    """Decode every block of a container and verify its checksums.

    Args:
        path: Container file path.
        ref: Reference FASTA path for reference-guided codecs.
        timeout: Seconds before the subprocess is killed.

    Returns:
        A :class:`VerifyResult`. Verification failures are reported with
        ``ok=False`` rather than raised.

    Raises:
        OntzipError: The CLI failed without emitting a JSON report (for
            example a missing file, ``returncode`` 1) or could not be started.
        OntzipTimeoutError: The invocation exceeded ``timeout``.
    """
    return _verify(find_binary(), timeout, path, ref)


@overload
def info(
    path: StrPath,
    json: Literal[True] = True,
    *,
    timeout: float | None = None,
) -> dict[str, Any]: ...


@overload
def info(
    path: StrPath,
    json: Literal[False],
    *,
    timeout: float | None = None,
) -> str: ...


def info(
    path: StrPath,
    json: bool = True,
    *,
    timeout: float | None = None,
) -> dict[str, Any] | str:
    """Inspect container metadata and its block table.

    Args:
        path: Container file path.
        json: When ``True`` (default) pass ``--json`` and return the parsed
            ``ontzip.info.v1`` dictionary; when ``False`` return the CLI's
            plain-text report.
        timeout: Seconds before the subprocess is killed.

    Returns:
        Parsed JSON object or report text.

    Raises:
        OntzipError: The CLI exited non-zero or could not be started.
        OntzipTimeoutError: The invocation exceeded ``timeout``.
    """
    return _info(find_binary(), timeout, path, json)


def index_build(
    container: StrPath,
    sidecar: StrPath | None = None,
    ref: StrPath | None = None,
    *,
    timeout: float | None = None,
) -> dict[str, Any]:
    """Build a sidecar ``.oidx`` record index for a container.

    Args:
        container: Container file path (must be seekable).
        sidecar: Output index path; ``None`` uses the CLI default
            ``<container>.oidx``.
        ref: Reference FASTA path for reference-guided codecs.
        timeout: Seconds before the subprocess is killed.

    Returns:
        Parsed JSON report from ``ontzip index build --json``.

    Raises:
        OntzipError: The CLI exited non-zero or could not be started.
        OntzipTimeoutError: The invocation exceeded ``timeout``.
    """
    return _index_build(find_binary(), timeout, container, sidecar, ref)


def get_record(
    container: StrPath,
    ordinal: int,
    output: StrPath | None = None,
    *,
    index: StrPath | None = None,
    ref: StrPath | None = None,
    timeout: float | None = None,
) -> bytes | str:
    """Extract one record (by ordinal) from an indexed container.

    Args:
        container: Container file path.
        ordinal: Zero-based record ordinal.
        output: Output file path; ``None``/``"-"`` returns the record bytes.
        index: Explicit sidecar path; ``None`` auto-detects
            ``<container>.oidx``.
        ref: Reference FASTA path for reference-guided codecs.
        timeout: Seconds before the subprocess is killed.

    Returns:
        Record ``bytes`` when ``output`` is ``None``/``"-"``, else the output
        path as ``str``.

    Raises:
        OntzipError: The CLI exited non-zero (for example a missing index) or
            could not be started.
        OntzipTimeoutError: The invocation exceeded ``timeout``.
    """
    args = ["get-record", _path(container), str(int(ordinal))]
    if index is not None:
        args += ["--index", _path(index)]
    if ref is not None:
        args += ["--ref", _path(ref)]
    return _extract(find_binary(), timeout, args, output)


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
) -> bytes | str:
    """Extract records overlapping ``chrom:start-end`` from an indexed container.

    Requires a region index in the sidecar (for example a VCF container built
    with ``--index``). Formats without region records fail cleanly with exit 1
    and ``OntzipError``.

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

    Returns:
        Region ``bytes`` when ``output`` is ``None``/``"-"``, else the output
        path as ``str``.

    Raises:
        OntzipError: The CLI exited non-zero or could not be started.
        OntzipTimeoutError: The invocation exceeded ``timeout``.
    """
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
    return _extract(find_binary(), timeout, args, output)


def get_block(
    container: StrPath,
    seq: int,
    output: StrPath | None = None,
    *,
    index: StrPath | None = None,
    ref: StrPath | None = None,
    timeout: float | None = None,
) -> bytes | str:
    """Decode one block (by sequence number) from a container.

    Args:
        container: Container file path.
        seq: Zero-based block sequence number.
        output: Output file path; ``None``/``"-"`` returns the block bytes.
        index: Optional sidecar path passed as ``--index``.
        ref: Reference FASTA path for reference-guided codecs.
        timeout: Seconds before the subprocess is killed.

    Returns:
        Block ``bytes`` when ``output`` is ``None``/``"-"``, else the output
        path as ``str``.

    Raises:
        OntzipError: The CLI exited non-zero or could not be started.
        OntzipTimeoutError: The invocation exceeded ``timeout``.
    """
    args = ["get-block", _path(container), str(int(seq))]
    if index is not None:
        args += ["--index", _path(index)]
    if ref is not None:
        args += ["--ref", _path(ref)]
    return _extract(find_binary(), timeout, args, output)


def run(
    *args: object,
    timeout: float | None = None,
    input: bytes | str | None = None,
    check: bool = True,
) -> subprocess.CompletedProcess[bytes]:
    """Run an arbitrary ``ontzip`` command (raw escape hatch).

    Args:
        *args: CLI arguments, for example ``("codecs", "--json")``. Path-like
            and ``bytes`` arguments are converted with :func:`os.fspath` /
            :func:`os.fsdecode`.
        timeout: Seconds before the subprocess is killed.
        input: Optional bytes (or text, encoded as UTF-8) fed to the CLI's
            stdin; when ``None`` the parent's stdin is inherited.
        check: When ``True`` (default), raise :class:`OntzipError` on a
            non-zero exit status; when ``False`` return the completed process.

    Returns:
        ``subprocess.CompletedProcess`` with ``stdout``/``stderr`` as ``bytes``.

    Raises:
        OntzipError: ``check=True`` and the CLI exited non-zero, or the binary
            could not be started.
        OntzipTimeoutError: The invocation exceeded ``timeout``.
    """
    return _run(find_binary(), args, timeout=timeout, input=input, check=check)


class Ontzip:
    """Client bound to one ``ontzip`` executable.

    Args:
        bin_path: Path to the executable. ``None`` resolves it with
            :func:`find_binary`; an explicit path must be an executable file.
        timeout: Default timeout in seconds applied to every method call that
            does not pass its own ``timeout``.

    Raises:
        OntzipNotFoundError: The binary cannot be found or is not executable.
    """

    def __init__(
        self,
        bin_path: StrPath | None = None,
        *,
        timeout: float | None = None,
    ) -> None:
        if bin_path is None:
            resolved = find_binary()
        else:
            resolved = _path(bin_path)
            if not _is_executable_file(resolved):
                raise OntzipNotFoundError(
                    f"ontzip binary not found or not executable: {resolved}",
                    command=(resolved,),
                )
        self.bin_path = resolved
        self.timeout = timeout

    def __repr__(self) -> str:
        return f"Ontzip(bin_path={self.bin_path!r}, timeout={self.timeout!r})"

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
        return _run(
            self.bin_path,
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
        return _encode(
            self.bin_path,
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
        return _decode_call(
            self.bin_path,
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
        return _verify(self.bin_path, self._timeout(timeout), path, ref)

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
        return _info(self.bin_path, self._timeout(timeout), path, json)

    def index_build(
        self,
        container: StrPath,
        sidecar: StrPath | None = None,
        ref: StrPath | None = None,
        *,
        timeout: float | None = None,
    ) -> dict[str, Any]:
        """Build a sidecar record index; see :func:`index_build`."""
        return _index_build(
            self.bin_path, self._timeout(timeout), container, sidecar, ref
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
        args = ["get-record", _path(container), str(int(ordinal))]
        if index is not None:
            args += ["--index", _path(index)]
        if ref is not None:
            args += ["--ref", _path(ref)]
        return _extract(self.bin_path, self._timeout(timeout), args, output)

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
        return _extract(self.bin_path, self._timeout(timeout), args, output)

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
        args = ["get-block", _path(container), str(int(seq))]
        if index is not None:
            args += ["--index", _path(index)]
        if ref is not None:
            args += ["--ref", _path(ref)]
        return _extract(self.bin_path, self._timeout(timeout), args, output)
