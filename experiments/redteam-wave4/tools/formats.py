#!/usr/bin/env python3
"""Synthetic valid + malformed inputs for every Wave 4 format.

Self-contained builders (no corpus files, no decompressed multi-hundred-MB files):
  ontr, fastq, bam, vcf, bed, pod5, fast5, slow5, blow5, cram, table (PQT0)

External tools are optional and looked up on PATH plus the crew tool dirs:
  h5py (FAST5), slow5tools (BLOW5), samtools (CRAM), pod5 (POD5).
"""
import array
import gzip
import io
import os
import random
import shutil
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import ref

TOOL_DIRS = [os.path.expanduser("~/.local/ontzip-tools/bin"), os.path.expanduser("~/.homebrew/bin")]


def find_tool(name: str):
    p = shutil.which(name)
    if p:
        return p
    for d in TOOL_DIRS:
        cand = os.path.join(d, name)
        if os.path.isfile(cand) and os.access(cand, os.X_OK):
            return cand
    return None


def _i16(vals) -> bytes:
    a = array.array("h", vals)
    if sys.byteorder != "little":
        a.byteswap()
    return a.tobytes()


# ---------------------------------------------------------------- ONTR / signal
def ontr_bytes(n_reads: int = 2, n_samples: int = 16, seed: int = 1) -> bytes:
    rng = random.Random(seed)
    reads = []
    for r in range(n_reads):
        cur = rng.randint(-200, 200)
        vals = []
        for _ in range(n_samples):
            cur += rng.randint(-8, 8)
            cur = max(-32768, min(32767, cur))
            vals.append(cur)
        reads.append(ref.ontr_read(read_id=bytes([r + 1]) * 16, channel=r + 1, well=1,
                                   samples=_i16(vals)))
    return ref.ontr_file(reads)


# ---------------------------------------------------------------- FASTQ
def fastq_record(name: bytes, seq: bytes, qual: bytes | None = None,
                 plus: bytes | None = None, eol: bytes = b"\n", trailing: bool = True) -> bytes:
    if qual is None:
        qual = b"I" * len(seq)
    if plus is None:
        plus = b"+"
    rec = b"@" + name + eol + seq + eol + plus + eol + qual
    if trailing:
        rec += eol
    return rec


def fastq_bytes(n_records: int = 4, seq_len: int = 64, seed: int = 1) -> bytes:
    rng = random.Random(seed)
    out = bytearray()
    for i in range(n_records):
        seq = bytes(rng.choice(b"ACGT") for _ in range(seq_len))
        qual = bytes(rng.randint(33, 40) for _ in range(seq_len))
        out += fastq_record(b"read%d runid=abc" % i, seq, qual)
    return bytes(out)


def fastq_nn_bytes(n_records: int = 4, seq_len: int = 64, seed: int = 1) -> bytes:
    """4-line FASTQ with lowercase UUID headers, plus line exactly '+', and
    quality bytes inside the FQZ6 gm model alphabet (35..74)."""
    rng = random.Random(seed)
    out = bytearray()
    for i in range(n_records):
        seq = bytes(rng.choice(b"ACGT") for _ in range(seq_len))
        qual = bytes(rng.randint(35, 74) for _ in range(seq_len))
        uid = ("00000000-0000-0000-0000-%012x" % (i + 1)).encode()
        out += b"@" + uid + b" runid=rt4\n" + seq + b"\n+\n" + qual + b"\n"
    return bytes(out)


# ---------------------------------------------------------------- BAM
_BAM_BASE = b"=ACMGRSVTWYHKDBN"


def _bam_seq_encode(seq: bytes) -> bytes:
    out = bytearray((len(seq) + 1) // 2)
    for i, ch in enumerate(seq.upper()):
        code = _BAM_BASE.find(bytes([ch]))
        if code < 0:
            code = 15
        if i & 1:
            out[i >> 1] |= code
        else:
            out[i >> 1] |= code << 4
    return bytes(out)


def _reg2bin(beg: int, end: int) -> int:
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


def bam_header(text: bytes, refs) -> bytes:
    out = bytearray(b"BAM\x01")
    out += struct.pack("<i", len(text))
    out += text
    out += struct.pack("<i", len(refs))
    for name, l_ref in refs:
        out += struct.pack("<i", len(name) + 1) + name + b"\x00" + struct.pack("<i", l_ref)
    return bytes(out)


def bam_record(ref_id: int, pos: int, mapq: int, flag: int, next_ref_id: int,
               next_pos: int, tlen: int, read_name: bytes, cigar, seq: bytes,
               qual: bytes | None = None, aux: bytes = b"") -> bytes:
    name_z = read_name + b"\x00"
    l_seq = len(seq)
    cigar_bytes = b"".join(struct.pack("<I", (ln << 4) | op) for ln, op in cigar)
    if qual is None:
        qual_bytes = b"\xff" * l_seq
    else:
        qual_bytes = qual
    if ref_id < 0 or not cigar:
        bin_ = 4680
    else:
        ref_len = sum(ln for ln, op in cigar if op in (0, 2, 3, 7, 8))
        bin_ = _reg2bin(pos, pos + max(1, ref_len))
    body = struct.pack("<iiBBHHHiiii", ref_id, pos, len(name_z), mapq, bin_, len(cigar),
                       flag, l_seq, next_ref_id, next_pos, tlen)
    body += name_z + cigar_bytes + _bam_seq_encode(seq) + qual_bytes + aux
    return struct.pack("<i", len(body)) + body


def bam_bytes(n_records: int = 3, seed: int = 1) -> bytes:
    rng = random.Random(seed)
    text = b"@HD\tVN:1.6\tSO:coordinate\n@SQ\tSN:chr1\tLN:1000\n"
    out = bytearray(bam_header(text, [(b"chr1", 1000)]))
    for i in range(n_records):
        seq = bytes(rng.choice(b"ACGT") for _ in range(32))
        qual = bytes(rng.randint(20, 40) for _ in range(32))
        if i % 2 == 0:
            out += bam_record(0, 10 + i * 20, 60, 0, -1, -1, 0, b"read%d" % i,
                              [(32, 0)], seq, qual, aux=b"NMi" + struct.pack("<i", 0))
        else:
            out += bam_record(-1, -1, 0, 4, -1, -1, 0, b"read%d" % i, [], seq, qual)
    return bytes(out)


def bam_ref_fasta(length: int = 1000) -> bytes:
    seq = (b"ACGT" * (length // 4 + 1))[:length]
    return b">chr1\n" + seq + b"\n"


# ---------------------------------------------------------------- VCF
def vcf_bytes(n_records: int = 5, seed: int = 1) -> bytes:
    rng = random.Random(seed)
    hdr = (b"##fileformat=VCFv4.2\n"
           b"##contig=<ID=chr1,length=1000>\n"
           b"##INFO=<ID=DP,Number=1,Type=Integer,Description=\"Depth\">\n"
           b"##FORMAT=<ID=GT,Number=1,Type=String,Description=\"Genotype\">\n"
           b"#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\tSAMPLE1\n")
    out = bytearray(hdr)
    pos = 10
    for i in range(n_records):
        pos += rng.randint(1, 20)
        refb = bytes([rng.choice(b"ACGT")])
        altb = rng.choice([bytes([b]) for b in b"ACGT" if bytes([b]) != refb])
        out += (b"chr1\t%d\t.\t%s\t%s\t%d\tPASS\tDP=%d\tGT\t0/1\n"
                % (pos, refb, altb, rng.randint(10, 99), rng.randint(5, 50)))
    return bytes(out)


# ---------------------------------------------------------------- BED
def bed_bytes(n_records: int = 5, seed: int = 1) -> bytes:
    rng = random.Random(seed)
    out = bytearray()
    start = 0
    for i in range(n_records):
        start += rng.randint(1, 50)
        end = start + rng.randint(10, 100)
        out += (b"chr1\t%d\t%d\tfeature%d\t%d\t%s\n"
                % (start, end, i, rng.randint(0, 1000), b"+" if i % 2 == 0 else b"-"))
    return bytes(out)


# ---------------------------------------------------------------- POD5
def pod5_bytes(reads=None) -> bytes:
    if reads is None:
        reads = [[100, 101, 99, 100, 102, 98, 100, 100]]
    try:
        import datetime
        import uuid
        import numpy as np
        import pod5
    except Exception as e:
        raise RuntimeError(f"pod5 unavailable: {e}")
    ri = pod5.RunInfo(
        acquisition_id="redteam4", acquisition_start_time=datetime.datetime(2026, 1, 1),
        adc_max=2047, adc_min=-2048, context_tags={}, experiment_name="redteam4",
        flow_cell_id="FLOW1", flow_cell_product_code="FLO-PRO114M", protocol_name="proto",
        protocol_run_id="run1", protocol_start_time=datetime.datetime(2026, 1, 1),
        sample_id="sample1", sample_rate=5000, sequencing_kit="SQK-RAD004",
        sequencer_position="1", sequencer_position_type="", software="redteam4",
        system_name="test", system_type="test", tracking_id={},
    )
    pore = pod5.Pore(channel=1, well=1, pore_type="not_set")
    cal = pod5.Calibration(offset=0.0, scale=1.0)
    er = pod5.EndReason(reason=pod5.EndReasonEnum.UNKNOWN, forced=False)
    tmpdir = tempfile.mkdtemp(prefix="rt4-pod5-")
    tmp = os.path.join(tmpdir, "tiny.pod5")
    try:
        with pod5.Writer(tmp) as w:
            for i, samples in enumerate(reads):
                r = pod5.Read(read_id=uuid.UUID(int=0x4000 + i), pore=pore, calibration=cal,
                              read_number=i + 1, start_sample=0, median_before=100.0,
                              end_reason=er, run_info=ri,
                              signal=np.asarray(samples, dtype=np.int16))
                w.add_read(r)
        with open(tmp, "rb") as f:
            return f.read()
    finally:
        shutil.rmtree(tmpdir, ignore_errors=True)


# ---------------------------------------------------------------- FAST5 (HDF5)
def fast5_bytes(n_reads: int = 1, n_samples: int = 8, seed: int = 1) -> bytes:
    try:
        import h5py
        import numpy as np
    except Exception as e:
        raise RuntimeError(f"h5py unavailable: {e}")
    rng = random.Random(seed)
    tmpdir = tempfile.mkdtemp(prefix="rt4-fast5-")
    tmp = os.path.join(tmpdir, "tiny.fast5")
    try:
        with h5py.File(tmp, "w") as f:
            f.attrs["file_version"] = "5.0.0"
            f.attrs["unique_id"] = "00000000-0000-0000-0000-000000000001"
            f.attrs["run_id"] = "00000000-0000-0000-0000-000000000002"
            for r in range(n_reads):
                rid = "00000000-0000-0000-0000-%012d" % (r + 3)
                g = f.create_group("read_" + rid)
                g.attrs["read_id"] = rid
                g.attrs["run_id"] = "00000000-0000-0000-0000-000000000002"
                vals = [rng.randint(-400, 400) for _ in range(n_samples)]
                g.create_group("Raw").create_dataset("Signal", data=np.array(vals, dtype=np.int16))
                ch = g.create_group("channel_id")
                ch.attrs["channel_number"] = "1"
                ch.attrs["digitisation"] = 8192.0
                ch.attrs["offset"] = 0.0
                ch.attrs["range"] = 10.0
                ch.attrs["sampling_rate"] = 4000.0
                ct = g.create_group("context_tags")
                ct.attrs["experiment_type"] = "dna"
                ct.attrs["sample_frequency"] = 4000.0
                g.create_group("tracking_id").attrs["client_version"] = "redteam4"
        with open(tmp, "rb") as f:
            return f.read()
    finally:
        shutil.rmtree(tmpdir, ignore_errors=True)


# ---------------------------------------------------------------- SLOW5 ASCII
def slow5_bytes(n_reads: int = 2, n_samples: int = 8, seed: int = 1) -> bytes:
    rng = random.Random(seed)
    out = bytearray()
    out += b"#slow5_version\t0.2.0\n#num_read_groups\t1\n"
    out += b"@client_version\tredteam4\n@experiment_type\tdna\n@file_version\t5.0.0\n"
    out += b"@run_id\t00000000-0000-0000-0000-000000000002\n@sample_frequency\t4000.0\n"
    out += b"@unique_id\t00000000-0000-0000-0000-000000000001\n"
    out += b"#char*\tuint32_t\tdouble\tdouble\tdouble\tdouble\tuint64_t\tint16_t*\tchar*\n"
    out += b"#read_id\tread_group\tdigitisation\toffset\trange\tsampling_rate\tlen_raw_signal\traw_signal\tchannel_number\n"
    for r in range(n_reads):
        rid = ("00000000-0000-0000-0000-%012d" % (r + 3)).encode()
        vals = [rng.randint(-400, 400) for _ in range(n_samples)]
        raw = ",".join(str(v) for v in vals).encode()
        out += (rid + b"\t0\t8192\t0\t10\t4000\t%d\t" % n_samples + raw + b"\t1\n")
    return bytes(out)


# ---------------------------------------------------------------- BLOW5
def blow5_bytes(n_reads: int = 1, n_samples: int = 8, seed: int = 1):
    tool = find_tool("slow5tools")
    if not tool:
        return None
    tmpdir = tempfile.mkdtemp(prefix="rt4-blow5-")
    try:
        f5 = os.path.join(tmpdir, "in.fast5")
        out = os.path.join(tmpdir, "out.blow5")
        with open(f5, "wb") as f:
            f.write(fast5_bytes(n_reads=n_reads, n_samples=n_samples, seed=seed))
        p = subprocess.run([tool, "f2s", f5, "-o", out], capture_output=True, timeout=60)
        if p.returncode != 0 or not os.path.exists(out):
            return None
        with open(out, "rb") as f:
            return f.read()
    finally:
        shutil.rmtree(tmpdir, ignore_errors=True)


# ---------------------------------------------------------------- CRAM
def cram_bytes(n_records: int = 2, seed: int = 1):
    tool = find_tool("samtools")
    if not tool:
        return None
    tmpdir = tempfile.mkdtemp(prefix="rt4-cram-")
    try:
        bam = os.path.join(tmpdir, "in.bam")
        fa = os.path.join(tmpdir, "ref.fa")
        cram = os.path.join(tmpdir, "out.cram")
        with open(bam, "wb") as f:
            f.write(bam_bytes(n_records=n_records, seed=seed))
        with open(fa, "wb") as f:
            f.write(bam_ref_fasta(1000))
        subprocess.run([tool, "faidx", fa], capture_output=True, timeout=60)
        p = subprocess.run([tool, "view", "-C", "-T", fa, "-o", cram, bam],
                           capture_output=True, timeout=60)
        if p.returncode != 0 or not os.path.exists(cram):
            return None
        with open(cram, "rb") as f:
            return f.read()
    finally:
        shutil.rmtree(tmpdir, ignore_errors=True)


# ---------------------------------------------------------------- table (PQT0)
def pqt0_bytes(n_rows: int = 4) -> bytes:
    T_STRING, T_INT64 = 0, 1
    name_pay = bytearray()
    for i in range(n_rows):
        s = b"row%d" % i
        name_pay += struct.pack("<I", len(s)) + s
    val_pay = b"".join(struct.pack("<q", i * 100 - 7) for i in range(n_rows))
    cols = [("name", T_STRING, bytes(name_pay)), ("value", T_INT64, val_pay)]
    b = bytearray(b"PQT0" + struct.pack("<QI", n_rows, len(cols)))
    for name, typ, _ in cols:
        nb = name.encode()
        b += struct.pack("<H", len(nb)) + nb + bytes([typ])
    for _, _, pay in cols:
        b += struct.pack("<Q", len(pay)) + pay
    return bytes(b)


# ---------------------------------------------------------------- gzip / bgzf
def gzip_bytes(data: bytes) -> bytes:
    buf = io.BytesIO()
    with gzip.GzipFile(fileobj=buf, mode="wb", mtime=0) as g:
        g.write(data)
    return buf.getvalue()


def bgzf_bytes(data: bytes, block_size: int = 65280) -> bytes:
    import zlib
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


# ---------------------------------------------------------------- generators by kind
GENERATORS = {
    "ontr": lambda: ontr_bytes(),
    "fastq": lambda: fastq_bytes(),
    "fastq_nn": lambda: fastq_nn_bytes(),
    "bam": lambda: bam_bytes(),
    "vcf": lambda: vcf_bytes(),
    "bed": lambda: bed_bytes(),
    "pod5": lambda: pod5_bytes(),
    "fast5": lambda: fast5_bytes(),
    "slow5": lambda: slow5_bytes(),
    "blow5": lambda: blow5_bytes(),
    "cram": lambda: cram_bytes(),
    "table": lambda: pqt0_bytes(),
}


def generate(kind: str):
    """Return (bytes, error_or_None) for a format kind."""
    fn = GENERATORS.get(kind)
    if fn is None:
        return None, f"no generator for {kind}"
    try:
        data = fn()
        if data is None:
            return None, f"external tool unavailable for {kind}"
        return data, None
    except Exception as e:
        return None, f"{type(e).__name__}: {e}"


def edge_cases(kind: str, base: bytes) -> list:
    """Small valid/invalid variants derived from a base input."""
    cases = []
    if base is None:
        return cases
    cases.append(("base", base, "valid", "synthetic base input"))
    cases.append(("empty", b"", "invalid", "0-byte input"))
    cases.append(("one_byte", base[:1], "invalid", "1-byte truncation"))
    cases.append(("trunc_half", base[:max(1, len(base) // 2)], "invalid", "truncated at half"))
    cases.append(("trunc_minus1", base[:-1], "invalid", "truncated by 1 byte"))
    cases.append(("append_garbage", base + b"\xde\xad\xbe\xef", "invalid", "trailing garbage"))
    cases.append(("bad_magic", b"XXXX" + base[4:], "invalid", "first 4 bytes replaced"))
    cases.append(("garbage", bytes((i * 37 + 11) % 256 for i in range(64)), "invalid",
                  "deterministic garbage"))
    # single bit flips in the first 32 bytes and near the end
    for off in (0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 24, max(0, len(base) - 1)):
        if off < len(base):
            b = bytearray(base)
            b[off] ^= 0x01
            cases.append((f"flip_{off}", bytes(b), "invalid", f"bit flip at byte {off}"))
    return cases


if __name__ == "__main__":
    for kind in GENERATORS:
        data, err = generate(kind)
        if err:
            print(f"{kind}: SKIP ({err})")
        else:
            print(f"{kind}: {len(data)} B sniff={ref.sniff(data)} magic={data[:8].hex()}")
