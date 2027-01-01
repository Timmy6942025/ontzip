"""Python wrapper for the ontzip Oxford Nanopore compression engine.

The package is pure standard library. It can run through the native
``libontzip`` shared library loaded in-process with :mod:`ctypes` (the
default when the library is discoverable) and falls back to the compiled
``ontzip`` command-line executable via :mod:`subprocess` for CLI-only
features. See ``docs/PYTHON_API.md`` in the repository for usage, API
reference, backends, discovery, exit codes, and limitations.
"""

from ._cli import (
    EncodeResult,
    Ontzip,
    OntzipError,
    OntzipLibraryError,
    OntzipNotFoundError,
    OntzipTimeoutError,
    OntzipUnsupportedError,
    VerifyResult,
    decode,
    encode,
    find_binary,
    find_library,
    get_block,
    get_record,
    get_region,
    index_build,
    info,
    run,
    verify,
)

__version__ = "1.0.1"

__all__ = [
    "EncodeResult",
    "Ontzip",
    "OntzipError",
    "OntzipLibraryError",
    "OntzipNotFoundError",
    "OntzipTimeoutError",
    "OntzipUnsupportedError",
    "VerifyResult",
    "__version__",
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
