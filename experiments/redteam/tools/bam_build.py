"""Pure-Python BAM / BGZF builders for red-team case generation and fuzzing.

Builds uncompressed BAM streams (BAM\\1 + header + records) and BGZF-wrapped
.bam files (valid gzip members with BC extra subfield + EOF marker) without
samtools or htslib.
"""
import struct
import zlib

BAM_BASE = b"=ACMGRSVTWYHKDBN"
CIGAR_OPS = "MIDNSHP=X"


def seq_encode(seq: bytes) -> bytes:
    out = bytearray((len(seq) + 1) // 2)
    for i, ch in enumerate(seq.upper()):
        code = BAM_BASE.find(bytes([ch]))
        if code < 0:
            code = 15
        if i & 1:
            out[i >> 1] |= code
        else:
            out[i >> 1] |= code << 4
    return bytes(out)


def reg2bin(beg: int, end: int) -> int:
    end -= 1
    if beg >> 14 == end >> 14:
        return ((1 << 15) - 1) // 7 + (beg >> 14)
    if beg >> 17 == end >> 17:
        return ((1 << 12) - 1) // 7 + (beg >> 17)
    if beg >> 20 == end >> 20:
        return ((1 << 9) - 1) // 7 + (beg >> 20)
    if beg >> 23 == end >> 23:
        return ((1 << 6) - 1) // 7 + (beg >> 23)
    if beg >> 26 == end >> 26:
        return ((1 << 3) - 1) // 7 + (beg >> 26)
    return 0


def bam_header(text: bytes, refs: list[tuple[bytes, int]]) -> bytes:
    out = bytearray(b"BAM\x01")
    out += struct.pack("<i", len(text))
    out += text
    out += struct.pack("<i", len(refs))
    for name, l_ref in refs:
        out += struct.pack("<i", len(name) + 1) + name + b"\x00" + struct.pack("<i", l_ref)
    return bytes(out)


def bam_record(ref_id: int, pos: int, mapq: int, flag: int, next_ref_id: int,
               next_pos: int, tlen: int, read_name: bytes, cigar: list[tuple[int, int]],
               seq: bytes, qual: bytes | None = None, aux: bytes = b"",
               bin_: int | None = None) -> bytes:
    name_z = read_name + b"\x00"
    l_seq = len(seq)
    cigar_bytes = b"".join(struct.pack("<I", (ln << 4) | op) for ln, op in cigar)
    if qual is None:
        qual_bytes = b"\xff" * l_seq
    else:
        if len(qual) != l_seq:
            raise ValueError("qual length mismatch")
        qual_bytes = qual
    if bin_ is None:
        if ref_id < 0 or not cigar:
            bin_ = 4680
        else:
            ref_len = sum(ln for ln, op in cigar if op in (0, 2, 3, 7, 8))
            bin_ = reg2bin(pos, pos + max(1, ref_len))
    body = struct.pack(
        "<iiBBHHHiiii", ref_id, pos, len(name_z), mapq, bin_, len(cigar), flag,
        l_seq, next_ref_id, next_pos, tlen,
    )
    body += name_z + cigar_bytes + seq_encode(seq) + qual_bytes + aux
    return struct.pack("<i", len(body)) + body


def aux_i(tag: bytes, val: int) -> bytes:
    return tag + b"i" + struct.pack("<i", val)


def aux_c(tag: bytes, val: int) -> bytes:
    return tag + b"c" + struct.pack("<b", val)


def aux_C(tag: bytes, val: int) -> bytes:
    return tag + b"C" + struct.pack("<B", val)


def aux_s(tag: bytes, val: int) -> bytes:
    return tag + b"s" + struct.pack("<h", val)


def aux_S(tag: bytes, val: int) -> bytes:
    return tag + b"S" + struct.pack("<H", val)


def aux_I(tag: bytes, val: int) -> bytes:
    return tag + b"I" + struct.pack("<I", val)


def aux_z(tag: bytes, s: bytes) -> bytes:
    return tag + b"Z" + s + b"\x00"


def aux_a(tag: bytes, c: bytes) -> bytes:
    return tag + b"A" + c


def aux_f(tag: bytes, val: float) -> bytes:
    return tag + b"f" + struct.pack("<f", val)


def aux_h(tag: bytes, hexs: bytes) -> bytes:
    return tag + b"H" + hexs + b"\x00"


def aux_b(tag: bytes, subtype: bytes, vals: list[int]) -> bytes:
    fmt = {b"c": "b", b"C": "B", b"s": "h", b"S": "H", b"i": "i", b"I": "I", b"f": "f"}[subtype]
    return tag + b"B" + subtype + struct.pack("<I", len(vals)) + \
        struct.pack(f"<{len(vals)}{fmt}", *vals)


def bgzf_compress(data: bytes, block_size: int = 65280) -> bytes:
    """Minimal BGZF writer: gzip members with BC extra subfield + EOF marker."""
    out = bytearray()
    for i in range(0, len(data), block_size):
        chunk = data[i:i + block_size]
        co = zlib.compressobj(6, zlib.DEFLATED, -15)
        cdata = co.compress(chunk) + co.flush()
        bsize = 18 + len(cdata) + 8 - 1
        hdr = (b"\x1f\x8b\x08\x04" + b"\x00\x00\x00\x00" + b"\x00\xff" +
               struct.pack("<H", 6) + b"BC" + struct.pack("<HH", 2, bsize))
        crc = zlib.crc32(chunk) & 0xFFFFFFFF
        out += hdr + cdata + struct.pack("<II", crc, len(chunk))
    out += bytes.fromhex("1f8b08040000000000ff0600424302001b0003000000000000000000")
    return bytes(out)


def ref_header() -> bytes:
    return bam_header(
        b"@HD\tVN:1.6\tSO:coordinate\n@SQ\tSN:chr20\tLN:64444167\n",
        [(b"chr20", 64444167)],
    )


def rich_aux() -> bytes:
    return (aux_i(b"NM", 1) + aux_i(b"AS", 12) + aux_i(b"XS", 5) +
            aux_c(b"c1", -5) + aux_C(b"C1", 250) + aux_s(b"s1", -300) +
            aux_S(b"S1", 60000) + aux_I(b"I1", 4000000000) +
            aux_z(b"MD", b"4A7") + aux_z(b"RG", b"rg1") +
            aux_z(b"SA", b"chr20,3000,+,12M,60,0;") +
            aux_b(b"XB", b"C", [1, 2, 3, 255]) + aux_b(b"Xb", b"i", [-1, 0, 7]) +
            aux_h(b"XH", b"1AE301") + aux_f(b"Xf", 1.5) + aux_a(b"XA", b"X"))


def make_valid_bam(n_records: int = 3, with_aux: bool = True) -> bytes:
    hdr = ref_header()
    recs = []
    for i in range(n_records):
        seq = (b"ACGT" * 25)[:100]
        recs.append(bam_record(
            0, 1000 + i * 200, 60, 0, -1, -1, 0, b"read%d" % i, [(100, 0)], seq,
            qual=bytes([30] * 100), aux=rich_aux() if with_aux else b"",
        ))
    return hdr + b"".join(recs)
