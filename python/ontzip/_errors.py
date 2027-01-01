"""Exception hierarchy for the :mod:`ontzip` Python package."""

from __future__ import annotations

from typing import Sequence

__all__ = [
    "OntzipError",
    "OntzipLibraryError",
    "OntzipNotFoundError",
    "OntzipTimeoutError",
    "OntzipUnsupportedError",
]


class OntzipError(RuntimeError):
    """Raised when an ``ontzip`` operation fails.

    Attributes:
        returncode: CLI exit status or C ABI status: ``1`` is a runtime/I/O/
            container/codec error, ``2`` is a usage error, ``101`` is a CLI
            internal trap. ``None`` when the process could not be started, the
            invocation timed out, or the error is a wrapper-level backend error
            (:class:`OntzipNotFoundError`, :class:`OntzipLibraryError`,
            :class:`OntzipUnsupportedError`).
        stderr: Diagnostic text (CLI stderr, or the mapped libontzip error).
        command: Identifying tuple. For the CLI backend it is the executed
            argument vector starting with the binary; for the libontzip backend
            it is ``(library_path, "ontzip_<function>")``.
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


class OntzipLibraryError(OntzipError):
    """Raised when the ``libontzip`` shared library is missing or unloadable."""


class OntzipUnsupportedError(OntzipError):
    """Raised when the selected backend cannot perform the requested call.

    Examples: ``backend="lib"`` with a CLI-only option (``block_size``,
    ``extra_args``, ``timeout``, stdin/stdout ``"-"``), a CLI-only function
    (``index_build``, ``get_record``, ``get_region``, ``get_block``, ``run``),
    ``info(json=False)``, or in-memory ``decode`` of a container type the
    buffer ABI does not decode (BAM/BAM2/POD5/CRAM/signal-sf POD5/table).
    Under ``backend="auto"`` the same calls fall back to the CLI instead.
    """
