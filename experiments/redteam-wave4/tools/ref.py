"""Independent Python reference for ONTZ v1 / ONTR v1 (from docs/SPEC.md) plus
Wave 4 format sniffing and payload-magic registry.

Used by the Wave 4 red-team generators to synthesize structurally valid containers
and by the checker to validate encoder output independently. Mirrors
src/ref.blood + src/spec.blood in this package.
"""
import struct

# ---------------------------------------------------------------- checksums

def _make_crc32c_table():
    poly = 0x82F63B78
    tab = []
    for i in range(256):
        c = i
        for _ in range(8):
            c = (c >> 1) ^ poly if (c & 1) else (c >> 1)
        tab.append(c)
    return tab

_CRC32C_TAB = _make_crc32c_table()

def crc32c(data: bytes, crc: int = 0) -> int:
    c = crc ^ 0xFFFFFFFF
    tab = _CRC32C_TAB
    for b in data:
        c = tab[(c ^ b) & 0xFF] ^ (c >> 8)
    return c ^ 0xFFFFFFFF

_M64 = 0xFFFFFFFFFFFFFFFF
_P1 = 11400714785074694791
_P2 = 14029467366897019727
_P3 = 1609587929392839161
_P4 = 9650029242287828579
_P5 = 2870177450012600261

def _rotl64(x, r):
    return ((x << r) | (x >> (64 - r))) & _M64

def _xxh_round(acc, inp):
    acc = (acc + inp * _P2) & _M64
    acc = _rotl64(acc, 31)
    return (acc * _P1) & _M64

def _xxh_merge(acc, val):
    val = _xxh_round(0, val)
    acc ^= val
    return (acc * _P1 + _P4) & _M64

def xxh64(data: bytes, seed: int = 0) -> int:
    n = len(data)
    p = 0
    if n >= 32:
        v1 = (seed + _P1 + _P2) & _M64
        v2 = (seed + _P2) & _M64
        v3 = seed & _M64
        v4 = (seed - _P1) & _M64
        limit = n - 32
        while p <= limit:
            k1, k2, k3, k4 = struct.unpack_from("<4Q", data, p)
            v1 = _xxh_round(v1, k1)
            v2 = _xxh_round(v2, k2)
            v3 = _xxh_round(v3, k3)
            v4 = _xxh_round(v4, k4)
            p += 32
        h = (_rotl64(v1, 1) + _rotl64(v2, 7) + _rotl64(v3, 12) + _rotl64(v4, 18)) & _M64
        h = _xxh_merge(h, v1)
        h = _xxh_merge(h, v2)
        h = _xxh_merge(h, v3)
        h = _xxh_merge(h, v4)
    else:
        h = (seed + _P5) & _M64
    h = (h + n) & _M64
    while p + 8 <= n:
        k1 = struct.unpack_from("<Q", data, p)[0]
        k1 = _xxh_round(0, k1)
        h ^= k1
        h = (_rotl64(h, 27) * _P1 + _P4) & _M64
        p += 8
    if p + 4 <= n:
        k1 = struct.unpack_from("<I", data, p)[0]
        h ^= (k1 * _P1) & _M64
        h = (_rotl64(h, 23) * _P2 + _P3) & _M64
        p += 4
    while p < n:
        h ^= (data[p] * _P5) & _M64
        h = (_rotl64(h, 11) * _P1) & _M64
        p += 1
    h ^= h >> 33
    h = (h * _P2) & _M64
    h ^= h >> 29
    h = (h * _P3) & _M64
    h ^= h >> 32
    return h

# ---------------------------------------------------------------- ONTR v1

ONTR_MAGIC = b"ONTR"
ONTR_HEADER = 16
# SPEC prose says "50 bytes (16 + 34)" but the field list sums to 54 including
# n_samples (4B); corpus size confirms 54: 138208120 - 16 - 138195036 = 242 * 54.
ONTR_META = 54

def ontr_header(n_reads: int, version: int = 1) -> bytes:
    return ONTR_MAGIC + struct.pack("<IQ", version, n_reads)

def ontr_read(read_id: bytes = b"\x00" * 16, channel: int = 1, well: int = 1,
              pore_type: int = 0, end_reason: int = 0, forced: int = 0,
              read_number: int = 0, start_sample: int = 0,
              offset: float = 0.0, scale: float = 1.0, median_before: float = 0.0,
              reserved: float = 0.0, samples: bytes = b"", n_samples=None) -> bytes:
    if len(read_id) != 16:
        raise ValueError("read_id must be 16 bytes")
    if n_samples is None:
        n_samples = len(samples) // 2
    meta = read_id + struct.pack("<HBBBBi", channel, well, pore_type, end_reason,
                                 forced, read_number)
    meta += struct.pack("<qffff", start_sample, offset, scale, median_before, reserved)
    meta += struct.pack("<I", n_samples)
    assert len(meta) == ONTR_META, len(meta)
    return meta + samples

def ontr_file(reads, n_reads=None, version: int = 1) -> bytes:
    if n_reads is None:
        n_reads = len(reads)
    return ontr_header(n_reads, version) + b"".join(reads)

def parse_ontr(data: bytes):
    """Strict ONTR v1 parser. Returns dict; raises ValueError on malformed."""
    if len(data) < ONTR_HEADER:
        raise ValueError("short header")
    if data[:4] != ONTR_MAGIC:
        raise ValueError("bad magic")
    version, n_reads = struct.unpack_from("<IQ", data, 4)
    if version != 1:
        raise ValueError(f"bad version {version}")
    at = ONTR_HEADER
    total_samples = 0
    reads = []
    for i in range(n_reads):
        if at + ONTR_META > len(data):
            raise ValueError(f"truncated meta at read {i}")
        read_id = data[at:at + 16]
        channel, well, pore_type, end_reason, forced, read_number = struct.unpack_from("<HBBBBi", data, at + 16)
        start_sample, offset, scale, median_before, reserved = struct.unpack_from("<qffff", data, at + 26)
        n_samples = struct.unpack_from("<I", data, at + 50)[0]
        at += ONTR_META
        need = n_samples * 2
        if at + need > len(data):
            raise ValueError(f"truncated samples at read {i}: need {need}, have {len(data) - at}")
        reads.append(dict(read_id=read_id, channel=channel, well=well, pore_type=pore_type,
                          end_reason=end_reason, forced=forced, read_number=read_number,
                          start_sample=start_sample, offset=offset, scale=scale,
                          median_before=median_before, reserved=reserved,
                          n_samples=n_samples, samples=data[at:at + need]))
        at += need
        total_samples += n_samples
    if at != len(data):
        raise ValueError(f"trailing bytes: {len(data) - at}")
    return dict(version=version, n_reads=n_reads, total_samples=total_samples, reads=reads)

# ---------------------------------------------------------------- ONTZ v1 (spine impl, 2026-12-25)

ONTZ_MAGIC = b"ONTZ"
OBLK_MAGIC = b"OBLK"
OIDX_MAGIC = b"OIDX"
ONTZ_END = b"ONTZEND1"
FILE_HEADER = 16
BLOCK_HEADER = 40
INDEX_ENTRY = 24
FOOTER_TRAILER = 20

VERSION = 1
FLAG_INDEX = 1
BLOCK_FLAG_RECORD_ALIGNED = 1
MIN_BLOCK_SIZE = 1024
MAX_BLOCK_SIZE = 67_108_864
DEFAULT_BLOCK_SIZE = 8_388_608
MAX_RAW_LEN = 268_435_456
MAX_COMP_LEN = 536_870_912

CODEC_STORE = 0
CODEC_SIGNAL = 1
CODEC_FASTQ = 2
CODEC_DELTA = 3
CODEC_POD5 = 4
CODEC_BAM = 5
CODEC_VCF = 6
CODEC_BAM2 = 7
CODEC_AUTO = 255
# Wave 4 reserves 8..15 for new container codecs (FAST5, SLOW5/BLOW5, CRAM, BED,
# VCF v2, BAMZ v3, ...). Legacy strict checks pass max_codec=7.
MAX_CODEC_ID = 15

CODEC_NAMES = {0: "store", 1: "signal", 2: "fastq", 3: "delta", 4: "pod5",
               5: "bam", 6: "vcf", 7: "bam2", 8: "fast5", 9: "slow5",
               10: "bed", 11: "cram", 12: "fastq-nn", 13: "signal-sf", 255: "auto"}

PAYLOAD_MAGICS = {
    b"SEDG": "signal:edge", b"SCM1": "signal:scm1", b"SCM2": "signal:scm2",
    b"SCM3": "signal:scm3", b"SCM4": "signal:scm4", b"SLVL": "signal:levels",
    b"SFSH": "signal:speed", b"SDW1": "signal:dwell", b"SFST": "signal:rice", b"FST2": "signal:fst2",
    b"SKAL": "signal:kalman-legacy",
    b"FQZ1": "fastq:fqz1", b"FQZ2": "fastq:fqz2-legacy", b"FQZ3": "fastq:fqz3",
    b"FQZ4": "fastq:fqz4", b"FQZ5": "fastq:fqz5", b"FQZ6": "fastq:fqz6",
    b"FQZ9": "fastq:fqz9", b"FQZR": "fastq:fqzr-ref",
    b"P5MD": "pod5:meta", b"P5SG": "pod5:signal", b"P5FB": "pod5:fallback",
    b"BAMZ": "bam:bamz", b"BAM3": "bam:bamz3",
    b"VCF1": "vcf:vcf1", b"VCF2": "vcf:vcf2", b"VCFR": "vcf:vcfr-raw",
    b"PQT1": "table:pqt1", b"PQTZ": "table:pqtz",
    b"F5Z1": "fast5:f5z1", b"SLW5": "slow5:slw5", b"BLW5": "blow5:blw5",
    b"CRM1": "cram:crm1", b"BED1": "bed:bed1",
    b"VCF3": "vcf:vcf3", b"BEDZ": "bed:bedz",
    b"F5Z2": "fast5:f5z2", b"F5Z3": "fast5:f5z3",
    b"B5Z2": "slow5:b5z2", b"B5Z3": "slow5:b5z3",
    b"SF01": "signal:sf01", b"SFMD": "signal:sfmd", b"SFEB": "signal:sfeb",
    b"CRAM": "cram:cram",
}

def payload_magic_name(m: bytes) -> str:
    return PAYLOAD_MAGICS.get(bytes(m[:4]), "unknown")

def payload_magic_known(m: bytes) -> bool:
    return bytes(m[:4]) in PAYLOAD_MAGICS

def codec_name(cid: int) -> str:
    return CODEC_NAMES.get(cid, f"reserved{cid}" if 8 <= cid <= 15 else "unknown")

def _starts(d: bytes, s: bytes) -> bool:
    return d.startswith(s)

def _looks_like_bed(d: bytes) -> bool:
    for line in d[:4096].split(b"\n"):
        if not line or line[:1] in (b"#", b"@"):
            continue
        if line.startswith(b"track ") or line.startswith(b"browser "):
            continue
        f = line.split(b"\t")
        if len(f) >= 3 and f[1].isdigit() and f[2].isdigit():
            return True
        return False
    return False

def sniff(d: bytes) -> str:
    """Format sniff matching src/spec.blood sniff()."""
    if _starts(d, b"ONTZ"):
        return "ontz"
    if _starts(d, b"ONTR"):
        return "ontr"
    if _starts(d, bytes([0x8b]) + b"POD\r\n\x1a\n"):
        return "pod5"
    if _starts(d, bytes([0x89]) + b"HDF\r\n\x1a\n"):
        return "fast5"
    if len(d) >= 6 and d[:4] == b"BLOW" and d[4] == ord("5") and d[5] == 1:
        return "blow5"
    if _starts(d, b"CRAM"):
        return "cram"
    if _starts(d, b"PQT0") or _starts(d, b"PQTZ"):
        return "table"
    if _starts(d, b"BAM\x01"):
        return "bam"
    if len(d) >= 2 and d[0] == 0x1f and d[1] == 0x8b:
        return "gzip"
    if _starts(d, b"#slow5_version") or _starts(d, b"@slow5_version"):
        return "slow5"
    if _starts(d, b"##fileformat=VCF"):
        return "vcf"
    if len(d) >= 4 and d[:1] == b"@" and b"\n+\n" in d:
        return "fastq"
    if _looks_like_bed(d):
        return "bed"
    return "unknown"

def file_header(codec: int = 0, flags: int = FLAG_INDEX, block_size: int = DEFAULT_BLOCK_SIZE,
                version: int = 1, magic: bytes = ONTZ_MAGIC, crc=None) -> bytes:
    body = magic + struct.pack("<BBHI", version, codec, flags, block_size)
    if crc is None:
        crc = crc32c(body)
    return body + struct.pack("<I", crc)

def block_header(codec: int, raw_len: int, comp_len: int, raw_crc: int, comp_crc: int,
                 raw_xxh: int, seq: int = 0, flags: int = 0, hdr_len: int = 40,
                 magic: bytes = OBLK_MAGIC, crc=None) -> bytes:
    body = magic + struct.pack("<BBHIIIIIQ", codec, flags, hdr_len, seq, raw_len,
                               comp_len, raw_crc, comp_crc, raw_xxh)
    assert len(body) == 36, len(body)
    if crc is None:
        crc = crc32c(body)
    return body + struct.pack("<I", crc)

def make_block(raw: bytes, comp: bytes, codec: int = 0, seq: int = 0, flags: int = 0,
               raw_len=None, comp_len=None, raw_crc=None, comp_crc=None, raw_xxh=None,
               hdr_len: int = 40, magic: bytes = OBLK_MAGIC, hdr_crc=None) -> bytes:
    if raw_len is None:
        raw_len = len(raw)
    if comp_len is None:
        comp_len = len(comp)
    if raw_crc is None:
        raw_crc = crc32c(raw)
    if comp_crc is None:
        comp_crc = crc32c(comp)
    if raw_xxh is None:
        raw_xxh = xxh64(raw)
    return block_header(codec, raw_len, comp_len, raw_crc, comp_crc, raw_xxh, seq=seq,
                        flags=flags, hdr_len=hdr_len, magic=magic, crc=hdr_crc) + comp

def make_index(entries, footer_crc=None, total_len=None, magic: bytes = OIDX_MAGIC,
               end_magic: bytes = ONTZ_END):
    body = OIDX_MAGIC + struct.pack("<Q", len(entries))
    for e in entries:
        body += struct.pack("<QIII", e["offset"], e["comp_len"], e["raw_len"], e["raw_crc32c"])
        body += struct.pack("<BBH", e.get("codec", 0), e.get("flags", 0), e.get("reserved", 0))
    if footer_crc is None:
        footer_crc = crc32c(body)
    if total_len is None:
        total_len = len(body) + 4 + 8 + 8
    return body + struct.pack("<I", footer_crc) + struct.pack("<Q", total_len) + end_magic

def make_container(blocks, codec: int = 0, flags: int = None, block_size: int = DEFAULT_BLOCK_SIZE,
                   with_index: bool = True, version: int = 1) -> bytes:
    """blocks: list of (raw, comp, codec) tuples. Builds a container matching spine's impl."""
    if flags is None:
        flags = FLAG_INDEX if with_index else 0
    out = bytearray(file_header(codec=codec, flags=flags, block_size=block_size, version=version))
    entries = []
    for seq, (raw, comp, bcodec) in enumerate(blocks):
        off = len(out)
        out += make_block(raw, comp, codec=bcodec, seq=seq)
        entries.append(dict(offset=off, comp_len=len(comp), raw_len=len(raw),
                            raw_crc32c=crc32c(raw), codec=bcodec, flags=0, reserved=0))
    if with_index:
        out += make_index(entries, total_len=len(out) + 32 + INDEX_ENTRY * len(entries))
    return bytes(out)

def parse_container(data: bytes, check_index: bool = True, max_codec: int = MAX_CODEC_ID):
    """Strict parser matching container.blood. Raises ValueError on malformed."""
    if len(data) < FILE_HEADER:
        raise ValueError("short file header")
    if data[:4] != ONTZ_MAGIC:
        raise ValueError("bad file magic")
    version, codec, flags, block_size = struct.unpack_from("<BBHI", data, 4)
    if version != 1:
        raise ValueError(f"bad version {version}")
    if not (codec <= max_codec or codec == 255):
        raise ValueError(f"bad file codec {codec}")
    if flags & ~FLAG_INDEX:
        raise ValueError(f"bad file flags {flags}")
    if not (MIN_BLOCK_SIZE <= block_size <= MAX_BLOCK_SIZE):
        raise ValueError(f"bad block size {block_size}")
    stored_crc = struct.unpack_from("<I", data, 12)[0]
    if crc32c(data[:12]) != stored_crc:
        raise ValueError("file header crc mismatch")
    at = FILE_HEADER
    blocks = []
    seq_expected = 0
    footer = None
    while True:
        if at == len(data) and not (flags & FLAG_INDEX):
            break
        if at + 4 > len(data):
            raise ValueError("truncated before block/footer")
        if data[at:at + 4] == OIDX_MAGIC:
            footer = at
            break
        if data[at:at + 4] != OBLK_MAGIC:
            raise ValueError(f"bad block magic at {at}")
        if at + BLOCK_HEADER > len(data):
            raise ValueError(f"truncated block header at {at}")
        bcodec, bflags, hdr_len, seq, raw_len, comp_len, raw_crc, comp_crc, raw_xxh = \
            struct.unpack_from("<BBHIIIIIQ", data, at + 4)
        if bcodec > max_codec:
            raise ValueError(f"bad block codec {bcodec}")
        if bflags & ~BLOCK_FLAG_RECORD_ALIGNED:
            raise ValueError(f"bad block flags {bflags}")
        if hdr_len != BLOCK_HEADER:
            raise ValueError(f"bad hdr_len {hdr_len}")
        if not (1 <= raw_len <= MAX_RAW_LEN):
            raise ValueError(f"bad raw_len {raw_len}")
        if not (1 <= comp_len <= MAX_COMP_LEN):
            raise ValueError(f"bad comp_len {comp_len}")
        stored = struct.unpack_from("<I", data, at + 36)[0]
        if crc32c(data[at:at + 36]) != stored:
            raise ValueError(f"block header crc mismatch at {at}")
        if seq != seq_expected:
            raise ValueError(f"seq {seq} != expected {seq_expected}")
        seq_expected += 1
        pstart = at + hdr_len
        if pstart + comp_len > len(data):
            raise ValueError(f"comp_len {comp_len} exceeds file at block {seq}")
        comp = data[pstart:pstart + comp_len]
        if crc32c(comp) != comp_crc:
            raise ValueError(f"comp crc mismatch block {seq}")
        if bcodec == CODEC_STORE:
            if comp_len != raw_len:
                raise ValueError(f"store raw_len != comp_len block {seq}")
            if raw_crc != comp_crc:
                raise ValueError(f"store raw crc != comp crc block {seq}")
            if xxh64(comp) != raw_xxh:
                raise ValueError(f"store xxh mismatch block {seq}")
        blocks.append(dict(offset=at, codec=bcodec, flags=bflags, seq=seq, raw_len=raw_len,
                           comp_len=comp_len, raw_crc32c=raw_crc, comp_crc32c=comp_crc,
                           raw_xxh64=raw_xxh, comp=comp))
        at = pstart + comp_len
    has_index = bool(flags & FLAG_INDEX)
    if has_index:
        if footer is None:
            raise ValueError("missing index footer")
        if footer + 12 > len(data):
            raise ValueError("truncated footer")
        n_blocks = struct.unpack_from("<Q", data, footer + 4)[0]
        if n_blocks > (0xFFFFFFFFFFFFFFFF - 32) // INDEX_ENTRY:
            raise ValueError("footer block count overflow")
        want_len = 32 + INDEX_ENTRY * n_blocks
        if len(data) - footer != want_len:
            raise ValueError(f"footer length mismatch: {len(data) - footer} != {want_len}")
        if data[-8:] != ONTZ_END:
            raise ValueError("bad footer end magic")
        body_end = len(data) - FOOTER_TRAILER
        stored_crc = struct.unpack_from("<I", data, body_end)[0]
        if crc32c(data[footer:body_end]) != stored_crc:
            raise ValueError("footer crc mismatch")
        total_len = struct.unpack_from("<Q", data, body_end + 4)[0]
        if total_len != len(data):
            raise ValueError(f"total_len {total_len} != file len {len(data)}")
        if n_blocks != len(blocks):
            raise ValueError(f"index n_blocks {n_blocks} != {len(blocks)}")
        for i in range(n_blocks):
            eo = footer + 12 + i * INDEX_ENTRY
            off, clen, rlen, rcrc = struct.unpack_from("<QIII", data, eo)
            ecodec, eflags, eres = struct.unpack_from("<BBH", data, eo + 20)
            if eres != 0:
                raise ValueError(f"index entry {i} reserved != 0")
            if ecodec > max_codec:
                raise ValueError(f"index entry {i} codec {ecodec}")
            if eflags & ~BLOCK_FLAG_RECORD_ALIGNED:
                raise ValueError(f"index entry {i} flags {eflags}")
            if not (1 <= rlen <= MAX_RAW_LEN) or not (1 <= clen <= MAX_COMP_LEN):
                raise ValueError(f"index entry {i} length out of range")
            b = blocks[i]
            if (off, clen, rlen, rcrc, ecodec, eflags) != (b["offset"], b["comp_len"], b["raw_len"],
                                                           b["raw_crc32c"], b["codec"], b["flags"]):
                raise ValueError(f"index entry {i} mismatch")
    else:
        if footer is not None:
            raise ValueError("unexpected footer")
        if at != len(data):
            raise ValueError("trailing bytes")
    first_magic = blocks[0]["comp"][:4] if blocks else b""
    return dict(version=version, codec=codec, flags=flags, block_size=block_size,
                blocks=blocks, has_index=has_index, first_magic=first_magic,
                first_magic_name=payload_magic_name(first_magic) if len(first_magic) == 4 else "none")

if __name__ == "__main__":
    assert crc32c(b"123456789") == 0xE3069283, hex(crc32c(b"123456789"))
    assert xxh64(b"") == 0xEF46DB3751D8E999, hex(xxh64(b""))
    assert xxh64(b"a") == 0xD24EC4F1A98C6E5B, hex(xxh64(b"a"))
    assert xxh64(b"abc") == 0x44BC2CF5AD770999, hex(xxh64(b"abc"))
    assert sniff(b"ONTZ\x01\x00\x01\x00\x00\x00\x00\x00") == "ontz"
    assert sniff(b"BLOW5\x01rest") == "blow5"
    assert sniff(b"CRAM\x03\x01rest") == "cram"
    assert sniff(bytes([0x89]) + b"HDF\r\n\x1a\n") == "fast5"
    assert sniff(b"#slow5_version\t0.2.0\n") == "slow5"
    assert sniff(b"chr1\t1\t2\n") == "bed"
    assert payload_magic_name(b"SCM4") == "signal:scm4"
    assert payload_magic_name(b"FQZ6") == "fastq:fqz6"
    assert payload_magic_name(b"FQZ9") == "fastq:fqz9"
    assert payload_magic_name(b"VCF2") == "vcf:vcf2"
    assert payload_magic_name(b"VCF3") == "vcf:vcf3"
    assert payload_magic_name(b"BEDZ") == "bed:bedz"
    assert payload_magic_name(b"SF01") == "signal:sf01"
    assert payload_magic_name(b"SFMD") == "signal:sfmd"
    assert payload_magic_name(b"SFEB") == "signal:sfeb"
    assert payload_magic_name(b"FST2") == "signal:fst2"
    assert payload_magic_name(b"CRAM") == "cram:cram"
    print("ref self-test ok")
