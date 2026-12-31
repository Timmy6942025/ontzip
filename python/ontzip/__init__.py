"""Python wrapper for the ontzip Oxford Nanopore compression CLI.

The package is pure standard library and calls the compiled ``ontzip``
executable via :mod:`subprocess`. See ``docs/PYTHON_API.md`` in the repository
for usage, API reference, exit codes, and limitations.
"""

from ._cli import (
    EncodeResult,
    Ontzip,
    OntzipError,
    OntzipNotFoundError,
    OntzipTimeoutError,
    VerifyResult,
    decode,
    encode,
    find_binary,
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
    "OntzipNotFoundError",
    "OntzipTimeoutError",
    "VerifyResult",
    "__version__",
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
