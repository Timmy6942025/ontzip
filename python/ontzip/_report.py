"""CLI-report and input-format reconstruction for the libontzip backend.

The C ABI (``libontzip`` ABI v1) returns status codes, decoded bytes, and the
``ontzip.info.v1`` JSON document, but it does not return the CLI's JSON
reports for ``enc --json`` and ``verify --json``. This module reconstructs
those reports from the container, the input file, and the measured elapsed
time so the Python wrapper can return CLI-identical results from the in-process
backend. It mirrors the logic in ``src/codec.blood``,
``src/platform/api.blood``, ``src/io.blood``, and ``src/signal/sf/`` at
Blood v0.0.28.

Nothing here calls libontzip or spawns subprocesses; it only reads files.
"""

from __future__ import annotations

import json
import os
import re
import zlib

__all__ = [
    "CODEC_AUTO",
    "CODEC_FAST5",
    "CODEC_FASTQ",
    "CODEC_FASTQ_NN",
    "CODEC_SIGNAL",
    "CODEC_SIGNAL_SF",
    "CODEC_SLOW5",
    "ReportUnavailable",
    "detect_input_format",
    "fq9_raw_len",
    "is_pod5_magic",
    "parse_codec_spec",
    "parse_verify_error",
    "sf_breakdown",
    "synthesize_encode_report",
    "verify_json_text",
    "verify_ok_fields",
    "zstd_available",
]

# Codec / signal-mode / format ids (src/codec.blood)
CODEC_STORE = 0
CODEC_SIGNAL = 1
CODEC_FASTQ = 2
CODEC_DELTA = 3
CODEC_POD5 = 4
CODEC_BAM = 5
CODEC_VCF = 6
CODEC_BAM2 = 7
CODEC_FAST5 = 8
CODEC_SLOW5 = 9
CODEC_BED = 10
CODEC_CRAM = 11
CODEC_FASTQ_NN = 12
CODEC_SIGNAL_SF = 13
CODEC_AUTO = 255

SIGNAL_MODE_MAX = 0
SIGNAL_MODE_FAST = 1
SIGNAL_MODE_RICE = 2
SIGNAL_MODE_LEVELS = 3
SIGNAL_MODE_SPEED = 4
SIGNAL_MODE_SPEED_RICE = 5
SIGNAL_MODE_EDGE = 6
SIGNAL_MODE_SCM2 = 7
SIGNAL_MODE_SCM3 = 8
SIGNAL_MODE_FST2 = 9
FASTQ_MODE_CONS = 200
FAST5_MODE_SF = 201
SLOW5_MODE_SF = 202

FORMAT_GENERIC = 0
FORMAT_ONTR = 1
FORMAT_FASTQ = 2
FORMAT_POD5 = 3
FORMAT_BAM = 4
FORMAT_VCF = 5
FORMAT_BED = 8
FORMAT_CRAM = 9
FORMAT_FAST5 = 10
FORMAT_SLOW5 = 11
FORMAT_PARQUET = 12
FORMAT_PQT0 = 13

_FORMAT_NAMES = {
    FORMAT_GENERIC: "generic",
    FORMAT_ONTR: "ontr",
    FORMAT_FASTQ: "fastq",
    FORMAT_POD5: "pod5",
    FORMAT_BAM: "bam",
    FORMAT_VCF: "vcf",
    FORMAT_BED: "bed",
    FORMAT_CRAM: "cram",
    FORMAT_FAST5: "fast5",
    FORMAT_SLOW5: "slow5",
    FORMAT_PARQUET: "parquet",
    FORMAT_PQT0: "pqt0",
}

_CODEC_NAMES = {
    CODEC_STORE: "store",
    CODEC_SIGNAL: "signal",
    CODEC_FASTQ: "fastq",
    CODEC_DELTA: "delta",
    CODEC_POD5: "pod5",
    CODEC_BAM: "bam",
    CODEC_VCF: "vcf",
    CODEC_BAM2: "bam2",
    CODEC_FAST5: "fast5",
    CODEC_SLOW5: "slow5",
    CODEC_BED: "bed",
    CODEC_CRAM: "cram",
    CODEC_FASTQ_NN: "fastq-nn",
    CODEC_SIGNAL_SF: "signal-sf",
    CODEC_AUTO: "auto",
}

_VERIFY_FAIL_RE = re.compile(
    r"^verification failed: (\d+) of (\d+) blocks failed(?: \((.*)\))?$"
)


class ReportUnavailable(Exception):
    """Internal: the CLI report could not be reconstructed from the ABI data."""


def parse_codec_spec(s: str) -> tuple[int, int | None] | None:
    """Mirror ``ontzip.io.parse_codec_spec``; ``None`` for unknown names."""
    if s == "signal-fast":
        return CODEC_SIGNAL, SIGNAL_MODE_FAST
    if s == "signal-rice":
        return CODEC_SIGNAL, SIGNAL_MODE_RICE
    if s == "signal-levels":
        return CODEC_SIGNAL, SIGNAL_MODE_LEVELS
    if s == "signal-speed":
        return CODEC_SIGNAL, SIGNAL_MODE_SPEED
    if s == "signal-speed-rice":
        return CODEC_SIGNAL, SIGNAL_MODE_SPEED_RICE
    if s == "signal-edge":
        return CODEC_SIGNAL, SIGNAL_MODE_EDGE
    if s == "signal-scm2":
        return CODEC_SIGNAL, SIGNAL_MODE_SCM2
    if s == "signal-scm3":
        return CODEC_SIGNAL, SIGNAL_MODE_SCM3
    if s == "signal-fst2":
        return CODEC_SIGNAL, SIGNAL_MODE_FST2
    if s in ("signal-scm", "signal-kalman", "signal-max", "signal"):
        return CODEC_SIGNAL, SIGNAL_MODE_MAX
    if s == "pod5":
        return CODEC_POD5, SIGNAL_MODE_MAX
    if s in ("fastq-cons", "fqz5"):
        return CODEC_FASTQ, FASTQ_MODE_CONS
    if s == "fqz9":
        return CODEC_FASTQ_NN, None
    if s == "fast5":
        return CODEC_FAST5, SIGNAL_MODE_MAX
    if s == "fast5-sf":
        return CODEC_FAST5, FAST5_MODE_SF
    if s in ("slow5", "blow5"):
        return CODEC_SLOW5, SIGNAL_MODE_MAX
    if s in ("slow5-sf", "blow5-sf"):
        return CODEC_SLOW5, SLOW5_MODE_SF
    if s in ("auto", "store", "fastq", "delta", "bam", "vcf", "bam2", "bed", "cram", "fastq-nn"):
        return {
            "auto": CODEC_AUTO,
            "store": CODEC_STORE,
            "fastq": CODEC_FASTQ,
            "delta": CODEC_DELTA,
            "bam": CODEC_BAM,
            "vcf": CODEC_VCF,
            "bam2": CODEC_BAM2,
            "bed": CODEC_BED,
            "cram": CODEC_CRAM,
            "fastq-nn": CODEC_FASTQ_NN,
        }[s], None
    if s in ("signal-sf", "sf"):
        return CODEC_SIGNAL_SF, None
    return None


def signal_mode_name(mode: int) -> str:
    if mode == SIGNAL_MODE_FAST:
        return "fast"
    if mode == SIGNAL_MODE_RICE:
        return "rice"
    if mode == SIGNAL_MODE_LEVELS:
        return "levels"
    if mode == SIGNAL_MODE_SPEED:
        return "speed"
    if mode == SIGNAL_MODE_SPEED_RICE:
        return "speed-rice"
    if mode == SIGNAL_MODE_EDGE:
        return "edge"
    if mode == SIGNAL_MODE_SCM2:
        return "scm2"
    if mode == SIGNAL_MODE_SCM3:
        return "scm3"
    if mode == SIGNAL_MODE_FST2:
        return "fst2"
    if mode == FAST5_MODE_SF:
        return "fast5-sf"
    if mode == SLOW5_MODE_SF:
        return "slow5-sf"
    return "max"


def plan_codec_name(codec: int, mode: int) -> str:
    if codec == CODEC_SIGNAL:
        if mode == SIGNAL_MODE_SPEED:
            return "signal-speed"
        if mode == SIGNAL_MODE_SCM3:
            return "signal-scm3"
        if mode == SIGNAL_MODE_SCM2:
            return "signal-scm2"
        if mode == SIGNAL_MODE_FST2:
            return "signal-fst2"
        return "signal"
    if codec == CODEC_FASTQ:
        return "fastq-cons" if mode == FASTQ_MODE_CONS else "fastq"
    if codec == CODEC_FASTQ_NN:
        return "fastq-nn"
    if codec == CODEC_FAST5:
        return "fast5-sf" if mode == FAST5_MODE_SF else "fast5"
    if codec == CODEC_SLOW5:
        return "slow5-sf" if mode == SLOW5_MODE_SF else "slow5"
    if codec == CODEC_AUTO:
        return "auto"
    return _CODEC_NAMES.get(codec, "unknown")


# ---------------------------------------------------------------------------
# Format detection (mirrors src/platform/api.blood detect_format)
# ---------------------------------------------------------------------------

PEEK_BYTES = 262_144
FASTQ_PEEK_MAX = 4_194_304
_POD5_MAGIC = bytes([0x8B, 0x50, 0x4F, 0x44, 0x0D, 0x0A, 0x1A, 0x0A])


def _u16(d: bytes, at: int) -> int:
    return d[at] | (d[at + 1] << 8)


def _u32(d: bytes, at: int) -> int:
    return d[at] | (d[at + 1] << 8) | (d[at + 2] << 16) | (d[at + 3] << 24)


def _u64(d: bytes, at: int) -> int:
    return int.from_bytes(d[at:at + 8], "little")


def is_pod5_magic(d: bytes) -> bool:
    return len(d) >= 8 and d[:8] == _POD5_MAGIC


def _looks_like_fast5(d: bytes) -> bool:
    return len(d) >= 8 and d[:8] == b"\x89HDF\r\n\x1a\n"


def _looks_like_slow5(d: bytes) -> bool:
    n = len(d)
    if n == 0:
        return False
    if n >= 6 and d[:6] == b"BLOW5\x01":
        return True
    if n >= 14 and d[:14] == b"#slow5_version":
        return True
    if d[0] not in (ord("#"), ord("@")):
        return False
    pos = 0
    lines = 0
    saw_at_tab = False
    while pos < n and lines < 64:
        nl = d.find(b"\n", pos)
        le = nl if nl != -1 else n
        line = d[pos:le]
        if len(line) == 0:
            break
        if line[0] == ord("#"):
            if len(line) >= 14 and line[:14] == b"#slow5_version":
                return True
        elif line[0] == ord("@"):
            if b"\t" in line:
                saw_at_tab = True
            else:
                break
        else:
            if line.count(b"\t") >= 7:
                return saw_at_tab
            break
        if nl == -1:
            break
        pos = nl + 1
        lines += 1
    return False


def _is_gzip(d: bytes) -> bool:
    return len(d) >= 2 and d[0] == 0x1F and d[1] == 0x8B


def _bgzf_member_size(d: bytes, at: int = 0) -> int | None:
    n = len(d)
    if at + 12 > n:
        return None
    if d[at] != 0x1F or d[at + 1] != 0x8B or d[at + 2] != 8:
        return None
    if (d[at + 3] & 4) == 0:
        return None
    xlen = _u16(d, at + 10)
    if at + 12 + xlen > n:
        return None
    p = at + 12
    end = at + 12 + xlen
    while p + 4 <= end:
        si1, si2 = d[p], d[p + 1]
        slen = _u16(d, p + 2)
        if si1 == ord("B") and si2 == ord("C") and slen == 2 and p + 6 <= end:
            total = _u16(d, p + 4) + 1
            if total < 12 + xlen + 8:
                return None
            return total
        p += 4 + slen
    return None


def _inflate_bgzf_member(d: bytes, at: int, total: int) -> bytes | None:
    if at + total > len(d) or total < 26:
        return None
    xlen = _u16(d, at + 10)
    cs = at + 12 + xlen
    ce = at + total - 8
    if ce < cs:
        return None
    try:
        out = zlib.decompressobj(-15).decompress(d[cs:ce], 65536)
    except zlib.error:
        return None
    if _u32(d, at + total - 4) != len(out):
        return None
    if _u32(d, at + total - 8) != (zlib.crc32(out) & 0xFFFFFFFF):
        return None
    return out


def _inflate_plain_gzip(d: bytes) -> bytes | None:
    try:
        return zlib.decompressobj(31).decompress(d, FASTQ_PEEK_MAX)
    except zlib.error:
        return None


def _looks_like_bam(d: bytes) -> bool:
    if len(d) >= 4 and d[:4] == b"BAM\x01":
        return True
    if not _is_gzip(d):
        return False
    total = _bgzf_member_size(d, 0)
    if total is None or total > len(d):
        return False
    out = _inflate_bgzf_member(d, 0, total)
    return out is not None and len(out) >= 4 and out[:4] == b"BAM\x01"


def _vcf_all_digits(f: bytes) -> bool:
    return len(f) > 0 and all(ord("0") <= c <= ord("9") for c in f)


def _vcf_ref_ok(f: bytes) -> bool:
    return len(f) > 0 and all(c in b"ACGTNacgtn" for c in f)


def _vcf_alt_ok(f: bytes) -> bool:
    if len(f) == 0 or _vcf_all_digits(f):
        return False
    for c in f:
        if not (
            ord("A") <= c <= ord("Z")
            or ord("a") <= c <= ord("z")
            or ord("0") <= c <= ord("9")
            or c in b"*.,<>[]:"
        ):
            return False
    return True


def _vcf_qual_ok(f: bytes) -> bool:
    if len(f) == 0:
        return False
    if len(f) == 1 and f[0] == ord("."):
        return True
    if not (ord("0") <= f[0] <= ord("9") or f[0] == ord(".")):
        return False
    return all(ord("0") <= c <= ord("9") or c in b".eE+-" for c in f)


def _looks_like_vcf_record(d: bytes) -> bool:
    n = len(d)
    if n < 16:
        return False
    nl = d.find(b"\n")
    re_ = nl if nl != -1 else n
    cols = 0
    start = 0
    pos_ok = ref_ok = alt_ok = qual_ok = False
    i = 0
    while i <= re_:
        if i == re_ or d[i] == ord("\t"):
            f = d[start:i]
            if cols == 1:
                pos_ok = _vcf_all_digits(f)
            elif cols == 3:
                ref_ok = _vcf_ref_ok(f)
            elif cols == 4:
                alt_ok = _vcf_alt_ok(f)
            elif cols == 5:
                qual_ok = _vcf_qual_ok(f)
            cols += 1
            start = i + 1
        i += 1
    return cols >= 8 and pos_ok and ref_ok and alt_ok and qual_ok


def _vcf_prefix_ok(v: bytes) -> bool:
    return v[:14] == b"##fileformat=V" or v[:7] == b"#CHROM\t" or _looks_like_vcf_record(v)


def _looks_like_vcf(d: bytes) -> bool:
    if _vcf_prefix_ok(d):
        return True
    if _is_gzip(d):
        total = _bgzf_member_size(d, 0)
        if total is not None and total <= len(d):
            part = _inflate_bgzf_member(d, 0, total)
            if part is not None and _vcf_prefix_ok(part):
                return True
    return False


def _path_is_vcf(path: str) -> bool:
    return path.endswith((".vcf", ".vcf.gz", ".vcf.bgz", ".vcf.GZ"))


def _path_is_bed(path: str) -> bool:
    return path.endswith((".bed", ".bed.gz", ".bed.bgz", ".bed.BGZF", ".bed.GZ", ".bed.bgzf"))


def _is_header_line(line: bytes) -> bool:
    if len(line) == 0:
        return False
    if line[0] == ord("#"):
        return True
    if len(line) >= 5 and line[:5] == b"track":
        if len(line) == 5 or line[5] in (ord(" "), ord("\t")):
            return True
    if len(line) >= 7 and line[:7] == b"browser":
        if len(line) == 7 or line[7] in (ord(" "), ord("\t")):
            return True
    return False


def _parse_i64(s: bytes) -> int | None:
    n = len(s)
    if n == 0:
        return None
    neg = s[0] == ord("-")
    start = 1 if neg else 0
    if start >= n:
        return None
    v = 0
    for c in s[start:]:
        if not (ord("0") <= c <= ord("9")):
            return None
        if v > 922_337_203_685_477_580:
            return None
        v = v * 10 + (c - ord("0"))
    return -v if neg else v


def _looks_like_bed_text(d: bytes) -> bool:
    n = len(d)
    if n == 0:
        return False
    pos = 0
    while pos < n:
        nl = d.find(b"\n", pos)
        le = nl if nl != -1 else n
        l2 = le - 1 if le > pos and d[le - 1] == ord("\r") else le
        line = d[pos:l2]
        if len(line) > 0:
            if _is_header_line(line):
                if nl == -1:
                    return False
                pos = nl + 1
                continue
            cols = line.split(b"\t")
            if len(cols) < 3:
                return False
            if len(cols[0]) == 0:
                return False
            if _parse_i64(cols[1]) is None or _parse_i64(cols[2]) is None:
                return False
            return True
        if nl == -1:
            break
        pos = nl + 1
    return False


def _looks_like_bed(d: bytes) -> bool:
    if _is_gzip(d):
        total = _bgzf_member_size(d, 0)
        if total is not None and total <= len(d):
            part = _inflate_bgzf_member(d, 0, total)
            if part is not None:
                return _looks_like_bed_text(part)
        part = _inflate_plain_gzip(d)
        if part is not None:
            return _looks_like_bed_text(part)
        return False
    return _looks_like_bed_text(d)


def _looks_like_fastq(d: bytes) -> bool:
    n = len(d)
    if n < 4 or d[0] != ord("@"):
        return False
    nl1 = d.find(b"\n")
    if nl1 == -1:
        return False
    s2 = nl1 + 1
    nl2 = d.find(b"\n", s2)
    if nl2 == -1:
        return False
    s3 = nl2 + 1
    nl3 = d.find(b"\n", s3)
    if nl3 == -1:
        return False
    s4 = nl3 + 1
    if s3 >= n or d[s3] != ord("+"):
        return False
    seq_len = nl2 - s2
    nl4 = d.find(b"\n", s4)
    qual_len = (nl4 - s4) if nl4 != -1 else (n - s4)
    if seq_len == 0:
        return qual_len == 0
    return seq_len == qual_len


def _ontr_prefix_valid(d: bytes, eof: bool) -> bool:
    n = len(d)
    if n < 16:
        return False
    if d[:4] != b"ONTR":
        return False
    if _u32(d, 4) != 1:
        return False
    pos = 16
    while True:
        if pos == n:
            return True
        if n - pos < 54:
            return not eof
        n_samples = _u32(d, pos + 50)
        rec_len = 54 + n_samples * 2
        if rec_len > n - pos:
            return not eof
        pos += rec_len


def _detect_format(path: str, peek: bytes, eof: bool) -> int:
    if is_pod5_magic(peek):
        return FORMAT_POD5
    if len(peek) >= 4 and peek[:4] == b"CRAM":
        return FORMAT_CRAM
    if _looks_like_fast5(peek):
        return FORMAT_FAST5
    if _looks_like_slow5(peek):
        return FORMAT_SLOW5
    if _looks_like_bam(peek):
        return FORMAT_BAM
    if _looks_like_vcf(peek) or _path_is_vcf(path):
        return FORMAT_VCF
    if _looks_like_bed(peek) or _path_is_bed(path):
        return FORMAT_BED
    if len(peek) >= 4 and peek[:4] == b"PAR1":
        return FORMAT_PARQUET
    if len(peek) >= 4 and peek[:4] == b"PQT0":
        return FORMAT_PQT0
    if len(peek) >= 16 and peek[:4] == b"ONTR" and _u32(peek, 4) == 1:
        return FORMAT_ONTR if _ontr_prefix_valid(peek, eof) else FORMAT_GENERIC
    if _looks_like_fastq(peek):
        return FORMAT_FASTQ
    return FORMAT_GENERIC


def detect_input_format(path: str) -> int:
    """Return the format id the CLI reports for encoding ``path``."""
    with open(path, "rb") as fh:
        peek = fh.read(PEEK_BYTES)
    eof = len(peek) < PEEK_BYTES
    fmt = _detect_format(path, peek, eof)
    if fmt == FORMAT_GENERIC and peek[:1] == b"@" and not eof:
        with open(path, "rb") as fh:
            data = fh.read(FASTQ_PEEK_MAX)
        if len(data) > len(peek):
            fmt = _detect_format(path, data, len(data) < FASTQ_PEEK_MAX)
    if _is_gzip(peek) and fmt not in (
        FORMAT_BAM,
        FORMAT_VCF,
        FORMAT_POD5,
        FORMAT_BED,
        FORMAT_FAST5,
        FORMAT_SLOW5,
    ):
        part = _inflate_plain_gzip(peek)
        if part is not None:
            fmt = _detect_format(path, part, False)
    return fmt


# ---------------------------------------------------------------------------
# Container inspection helpers (ONTZ v1 file/block headers)
# ---------------------------------------------------------------------------

_BLOCK_MAGIC = b"OBLK"


def first_block_payload_head(path: str, n: int) -> bytes:
    try:
        with open(path, "rb") as fh:
            head = fh.read(16)
            if len(head) < 16 or head[:4] != b"ONTZ":
                return b""
            hdr = fh.read(40)
            if len(hdr) < 40 or hdr[:4] != _BLOCK_MAGIC:
                return b""
            comp_len = _u32(hdr, 16)
            return fh.read(min(comp_len, n))
    except OSError:
        return b""


def fq9_raw_len(archive: bytes) -> int | None:
    """Parse the original FASTQ size from an FQZ9/FQZ6 archive header."""
    if len(archive) < 6 or archive[:4] not in (b"FQZ9", b"FQZ6"):
        return None
    pos = 5
    x = 0
    shift = 0
    while True:
        if pos >= len(archive):
            return None
        b = archive[pos]
        pos += 1
        x |= (b & 127) << shift
        if (b & 128) == 0:
            break
        shift += 7
        if shift >= 64:
            return None
    return x if 0 < x <= 0xFFFFFFFF else None


_ZSTD = None
_ZSTD_PROBED = False


def zstd_available() -> bool:
    """True when the stdlib ``compression.zstd`` module is importable."""
    global _ZSTD, _ZSTD_PROBED
    if not _ZSTD_PROBED:
        _ZSTD_PROBED = True
        try:
            from compression import zstd  # type: ignore[attr-defined]
        except Exception:
            _ZSTD = None
        else:
            _ZSTD = zstd
    return _ZSTD is not None


def _zstd_decompress(data: bytes, expected: int | None) -> bytes | None:
    if not zstd_available():
        return None
    try:
        out = _ZSTD.decompress(data)
    except Exception:
        return None
    if expected is not None and len(out) != expected:
        return None
    return out


def sf_breakdown(path: str) -> tuple[int, int, int] | None:
    """Sum rc/eb/x0 stream bytes over signal-sf blocks (SF01 / P5SG).

    Returns ``(rc_bytes, eb_bytes, x0_bytes)`` or ``None`` when the container
    is not a parseable signal-sf container (for example P5SG v2 without
    stdlib zstd support).
    """
    rc = eb = x0 = 0
    found = False
    try:
        with open(path, "rb") as fh:
            fh.seek(0, os.SEEK_END)
            size = fh.tell()
            fh.seek(0)
            head = fh.read(16)
            if len(head) < 16 or head[:4] != b"ONTZ":
                return None
            pos = 16
            while pos + 4 <= size:
                fh.seek(pos)
                magic = fh.read(4)
                if magic != _BLOCK_MAGIC:
                    break
                fh.seek(pos)
                bh = fh.read(40)
                if len(bh) < 40:
                    return None
                comp_len = _u32(bh, 16)
                if pos + 40 + comp_len > size:
                    return None
                poff = pos + 40
                fh.seek(poff)
                pm = fh.read(4)
                if pm == b"SF01":
                    found = True
                    hdr = fh.read(32)
                    if len(hdr) < 24:
                        return None
                    ver = hdr[0]
                    flg = hdr[1]
                    if ver not in (1, 2):
                        return None
                    n = _u32(hdr, 4)
                    model_len = _u32(hdr, 8)
                    off = 36 if ver == 2 else 28
                    if flg & 1:
                        off += model_len
                    if flg & 4:
                        off += 144 * 8 * 2
                    if flg & 2:
                        off += 16
                    off += 54 * n + 8 * n
                    if off + 12 * n > comp_len:
                        return None
                    fh.seek(poff + off)
                    lens = fh.read(12 * n)
                    if len(lens) < 12 * n:
                        return None
                    for i in range(n):
                        rc += _u32(lens, 4 * i)
                        eb += _u32(lens, 4 * n + 4 * i)
                        x0 += _u32(lens, 8 * n + 4 * i)
                elif pm == b"P5SG":
                    found = True
                    hdr = fh.read(12)
                    if len(hdr) < 4:
                        return None
                    ver = hdr[0]
                    if ver == 1:
                        fh.seek(poff + 8)
                        pre = fh.read(8)
                        if len(pre) < 8 or pre[:4] != b"SFB1":
                            return None
                        n = _u32(pre, 4)
                        if 16 + 28 * n > comp_len:
                            return None
                        recs = fh.read(28 * n)
                        if len(recs) < 28 * n:
                            return None
                        for j in range(n):
                            base = 28 * j
                            rc += _u32(recs, base + 16)
                            eb += _u32(recs, base + 20)
                            x0 += _u32(recs, base + 24)
                    elif ver == 2:
                        hdr_len = _u32(hdr, 0)
                        hc_len = _u32(hdr, 4)
                        if 16 + hc_len > comp_len:
                            return None
                        fh.seek(poff + 16)
                        comp = fh.read(hc_len)
                        if len(comp) < hc_len:
                            return None
                        sfb = _zstd_decompress(comp, hdr_len)
                        if sfb is None or len(sfb) < 8 or sfb[:4] != b"SFB1":
                            return None
                        n = _u32(sfb, 4)
                        if 8 + 28 * n > len(sfb):
                            return None
                        for j in range(n):
                            base = 8 + 28 * j
                            rc += _u32(sfb, base + 16)
                            eb += _u32(sfb, base + 20)
                            x0 += _u32(sfb, base + 24)
                    else:
                        return None
                pos += 40 + comp_len
    except OSError:
        return None
    if not found:
        return None
    return rc, eb, x0


def verify_ok_fields(path: str, info: dict) -> tuple[int, int]:
    """Return ``(blocks, raw_bytes)`` matching ``ontzip verify --json``."""
    if info.get("schema") == "ontzip.info.v1":
        blocks = int(info.get("block_count", 0))
        raw = int(info.get("raw_bytes", 0))
        container = info.get("container") or {}
        codec_id = int(container.get("codec_id", -1))
        if codec_id in (CODEC_FAST5, CODEC_SLOW5):
            head = first_block_payload_head(path, 16)
            if len(head) >= 16 and head[:4] in (b"F5Z2", b"F5Z3", b"B5Z2", b"B5Z3"):
                size = _u64(head, 8)
                if size:
                    raw = size
        elif codec_id == CODEC_FASTQ_NN:
            head = first_block_payload_head(path, 64)
            size = fq9_raw_len(head)
            if size is not None:
                raw = size
        return blocks, raw
    return int(info.get("blocks", 0)), int(info.get("raw_bytes", 0))


def parse_verify_error(msg: str) -> tuple[int, int, str] | None:
    """Parse ``verification failed: N of M blocks failed (tag)``."""
    m = _VERIFY_FAIL_RE.match(msg)
    if not m:
        return None
    return int(m.group(1)), int(m.group(2)), m.group(3) or ""


def compact_json(obj: dict) -> str:
    return json.dumps(obj, separators=(",", ":"), ensure_ascii=False)


def verify_json_text(
    path: str,
    blocks: int,
    blocks_ok: int,
    blocks_failed: int,
    raw_bytes: int,
    ok: bool,
    first_error: str,
    elapsed_ms: int,
) -> str:
    """Synthesize the CLI ``verify --json`` report text (including newline)."""
    report = {
        "file": path,
        "blocks": blocks,
        "blocks_ok": blocks_ok,
        "blocks_failed": blocks_failed,
        "raw_bytes": raw_bytes,
        "ok": ok,
        "first_error": first_error,
        "elapsed_ms": elapsed_ms,
    }
    return compact_json(report) + "\n"


def synthesize_encode_report(
    input_path: str,
    output_path: str,
    codec_str: str,
    threads: int | None,
    info: dict,
    elapsed_ms: int,
) -> tuple[str, dict]:
    """Build the CLI ``enc --json`` report text and dict for a lib encode.

    Raises:
        ReportUnavailable: the report cannot be reconstructed from the data
            the C ABI exposes.
    """
    spec = parse_codec_spec(codec_str)
    if spec is None:
        raise ReportUnavailable(f"unknown codec: {codec_str}")
    codec, mode = spec
    if mode is None:
        mode = SIGNAL_MODE_FAST
    threads_n = 4 if threads is None else int(threads)
    comp_bytes = os.path.getsize(output_path)
    if codec == CODEC_SIGNAL_SF:
        fmt = str(info.get("format", "generic"))
        raw_bytes = os.path.getsize(input_path)
        blocks = int(info.get("blocks", 0))
        block_size = int(info.get("block_size", 0))
        breakdown = sf_breakdown(output_path)
        if breakdown is None:
            raise ReportUnavailable("signal-sf model section breakdown unavailable")
        rc_b, eb_b, x0_b = breakdown
        ratio = raw_bytes / comp_bytes if comp_bytes > 0 else 0.0
        enc_mbps = raw_bytes / (elapsed_ms * 1000.0) if elapsed_ms > 0 else 0.0
        report = {
            "input": input_path,
            "output": output_path,
            "format": fmt,
            "codec": "signal-sf",
            "block_size": block_size,
            "threads": threads_n,
            "raw_bytes": raw_bytes,
            "comp_bytes": comp_bytes,
            "blocks": blocks,
            "ratio": ratio,
            "encode_ms": elapsed_ms,
            "encode_mbps": enc_mbps,
            "model_bytes": int(info.get("model_bytes", 0)),
            "rc_bytes": rc_b,
            "eb_bytes": eb_b,
            "x0_bytes": x0_b,
        }
        return compact_json(report) + "\n", report
    fmt_id = detect_input_format(input_path)
    if codec == CODEC_AUTO:
        if fmt_id == FORMAT_FAST5:
            codec = CODEC_FAST5
        elif fmt_id == FORMAT_SLOW5:
            codec = CODEC_SLOW5
    if codec in (CODEC_FAST5, CODEC_SLOW5) and mode not in (FAST5_MODE_SF, SLOW5_MODE_SF):
        mode = SIGNAL_MODE_MAX
    codec_rep = plan_codec_name(codec, mode)
    mode_rep = signal_mode_name(mode)
    with open(input_path, "rb") as fh:
        magic = fh.read(2)
    if magic == b"\x1f\x8b":
        raw_bytes = int(info.get("raw_bytes", 0))
    else:
        raw_bytes = os.path.getsize(input_path)
    if info.get("schema") == "ontzip.info.v1":
        blocks = int(info.get("block_count", 0))
    else:
        blocks = int(info.get("blocks", 0))
    block_size = 8_388_608
    if codec == CODEC_BAM2:
        block_size = 6_291_456
    elif (codec == CODEC_SIGNAL and mode == SIGNAL_MODE_SCM2) or (
        codec == CODEC_FASTQ and mode == FASTQ_MODE_CONS
    ):
        block_size = 67_108_864
    ratio = raw_bytes / comp_bytes if comp_bytes > 0 else 0.0
    enc_mbps = raw_bytes / (elapsed_ms * 1000.0) if elapsed_ms > 0 else 0.0
    report = {
        "input": input_path,
        "output": output_path,
        "profile": "default",
        "format": _FORMAT_NAMES.get(fmt_id, "generic"),
        "codec": codec_rep,
        "signal_mode": mode_rep,
        "block_size": block_size,
        "threads": threads_n,
        "raw_bytes": raw_bytes,
        "comp_bytes": comp_bytes,
        "blocks": blocks,
        "ratio": ratio,
        "encode_ms": elapsed_ms,
        "encode_mbps": enc_mbps,
        "verified": False,
        "index_path": "",
        "index_records": 0,
        "index_bytes": 0,
    }
    return compact_json(report) + "\n", report
