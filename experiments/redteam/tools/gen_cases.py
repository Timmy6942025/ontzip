#!/usr/bin/env python3
"""Generate adversarial + edge-case inputs for ontzip red teaming.

Usage: gen_cases.py [OUTDIR]
Writes files + manifest.json into OUTDIR (default: experiments/redteam/build/cases).
Never writes decompressed corpus files; all cases are small synthetic inputs.
"""
import json
import os
import random
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ref

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_OUT = os.path.normpath(os.path.join(HERE, "..", "build", "cases"))

I16_MIN = -32768
I16_MAX = 32767


def i16s(vals):
    return struct.pack("<%dh" % len(vals), *vals)


def gen_signal(outdir):
    cases = []

    def add(name, data, kind, note, codec="signal"):
        path = os.path.join(outdir, "signal", name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(data)
        cases.append(dict(name=name, group="signal", path=path, kind=kind, note=note,
                          codec=codec, size=len(data)))

    # ---- valid ONTR files (must round-trip byte-exactly) ----
    add("ontr_0reads.ontr", ref.ontr_file([]), "valid", "0 reads")
    add("ontr_1read_1sample.ontr",
        ref.ontr_file([ref.ontr_read(samples=i16s([0]))]), "valid", "1 read, 1 sample")
    add("ontr_1read_0samples.ontr",
        ref.ontr_file([ref.ontr_read(samples=b"", n_samples=0)]), "valid", "1 read, 0 samples")
    add("ontr_minmax.ontr",
        ref.ontr_file([ref.ontr_read(samples=i16s([I16_MIN, I16_MAX, 0, -1, 1] * 100))]),
        "valid", "int16 min/max/-1/0/1")
    add("ontr_constant.ontr",
        ref.ontr_file([ref.ontr_read(samples=i16s([1234] * 4096))]),
        "valid", "constant signal 4096 samples")
    add("ontr_constant_min.ontr",
        ref.ontr_file([ref.ontr_read(samples=i16s([I16_MIN] * 4096))]),
        "valid", "constant int16 min")
    add("ontr_constant_max.ontr",
        ref.ontr_file([ref.ontr_read(samples=i16s([I16_MAX] * 4096))]),
        "valid", "constant int16 max")
    add("ontr_alternating.ontr",
        ref.ontr_file([ref.ontr_read(samples=i16s([-32767, 32767] * 2048))]),
        "valid", "alternating +-32767")
    add("ontr_alternating_minmax.ontr",
        ref.ontr_file([ref.ontr_read(samples=i16s([I16_MIN, I16_MAX] * 2048))]),
        "valid", "alternating min/max (max delta)")
    rng = random.Random(1234)
    noise = [rng.randint(I16_MIN, I16_MAX) for _ in range(65536)]
    add("ontr_noise.ontr", ref.ontr_file([ref.ontr_read(samples=i16s(noise))]),
        "valid", "uniform random int16 noise 65536 samples")
    # all step sizes: cumulative walk hitting every delta magnitude
    steps = [0, 1, -1, 2, -2, 3, -3, 4, -4, 7, -7, 8, -8, 15, -15, 16, -16, 31, -31, 32, -32,
             63, -63, 64, -64, 127, -127, 128, -128, 255, -255, 256, -256, 511, -511, 512, -512,
             1023, -1023, 1024, -1024, 2047, -2047, 2048, -2048, 4095, -4095, 4096, -4096,
             8191, -8191, 8192, -8192, 16383, -16383, 16384, -16384, 32767, -32767]
    vals = []
    cur = 0
    for s in steps:
        nxt = max(I16_MIN, min(I16_MAX, cur + s))
        vals.append(nxt)
        cur = nxt
    add("ontr_allsteps.ontr", ref.ontr_file([ref.ontr_read(samples=i16s(vals * 4))]),
        "valid", "all step magnitudes 0..32767")
    # random walk (realistic-ish)
    rw = []
    cur = 0
    for _ in range(65536):
        cur = max(I16_MIN, min(I16_MAX, cur + rng.randint(-200, 200)))
        rw.append(cur)
    add("ontr_randomwalk.ontr", ref.ontr_file([ref.ontr_read(samples=i16s(rw))]),
        "valid", "bounded random walk 65536 samples")
    # very long read: 1M samples
    long_rw = []
    cur = 0
    for _ in range(1_000_000):
        cur = max(I16_MIN, min(I16_MAX, cur + rng.randint(-100, 100)))
        long_rw.append(cur)
    add("ontr_long_1m.ontr", ref.ontr_file([ref.ontr_read(samples=i16s(long_rw))]),
        "valid", "1,000,000-sample read")
    # many reads with varied lengths
    reads = []
    for i in range(100):
        n = [0, 1, 2, 3, 7, 16, 100, 1000][i % 8]
        smp = i16s([((i * 37 + j * 13) % 65536) - 32768 for j in range(n)])
        reads.append(ref.ontr_read(read_id=bytes([i]) * 16, channel=i, well=i % 256,
                                   pore_type=i % 256, end_reason=i % 256, forced=i % 2,
                                   read_number=i, start_sample=i * 1000,
                                   offset=float(i), scale=1.0 + i, median_before=-i * 0.5,
                                   reserved=0.0, samples=smp))
    add("ontr_many_reads.ontr", ref.ontr_file(reads), "valid", "100 reads varied lengths")
    # metadata extremes incl. NaN/Inf floats
    meta_reads = [
        ref.ontr_read(read_id=b"\xff" * 16, channel=65535, well=255, pore_type=255,
                      end_reason=255, forced=255, read_number=-2147483648,
                      start_sample=-9223372036854775808, offset=float("nan"),
                      scale=float("inf"), median_before=float("-inf"), reserved=-0.0,
                      samples=i16s([1, 2, 3])),
        ref.ontr_read(read_id=b"\x00" * 16, channel=0, well=0, pore_type=0, end_reason=0,
                      forced=0, read_number=2147483647, start_sample=9223372036854775807,
                      offset=-0.0, scale=1e-45, median_before=3.4028235e38,
                      reserved=-3.4028235e38, samples=i16s([-1])),
    ]
    add("ontr_meta_extremes.ontr", ref.ontr_file(meta_reads), "valid",
        "metadata extremes, NaN/Inf floats, i32/i64 min/max")

    # ---- invalid ONTR files (must fail cleanly, never trap) ----
    add("ontr_empty.ontr", b"", "invalid", "0-byte file")
    add("ontr_1byte.ontr", b"O", "invalid", "1-byte file")
    add("ontr_short_header.ontr", b"ONTR\x01\x00\x00\x00", "invalid", "8-byte header")
    add("ontr_15byte_header.ontr", ref.ontr_header(0)[:15], "invalid", "15-byte header")
    add("ontr_bad_magic.ontr", b"ONTX" + ref.ontr_header(0)[4:], "invalid", "bad magic")
    add("ontr_version_0.ontr", ref.ontr_header(0, version=0), "invalid", "version 0")
    add("ontr_version_255.ontr", ref.ontr_header(0, version=255), "invalid", "version 255")
    add("ontr_truncated_meta.ontr", ref.ontr_header(1) + b"\x00" * 20, "invalid",
        "header + 20 bytes of metadata")
    add("ontr_truncated_samples.ontr",
        ref.ontr_header(1) + ref.ontr_read(samples=i16s([1, 2, 3]), n_samples=100),
        "invalid", "claims 100 samples, has 3")
    add("ontr_n_samples_huge.ontr",
        ref.ontr_header(1) + ref.ontr_read(samples=b"", n_samples=0xFFFFFFFF),
        "invalid", "n_samples=0xFFFFFFFF, no samples")
    add("ontr_n_samples_2g.ontr",
        ref.ontr_header(1) + ref.ontr_read(samples=b"", n_samples=0x80000000),
        "invalid", "n_samples=2^31 (u32 *2 overflow)")
    add("ontr_n_samples_2g_minus1.ontr",
        ref.ontr_header(1) + ref.ontr_read(samples=b"", n_samples=0x7FFFFFFF),
        "invalid", "n_samples=2^31-1")
    add("ontr_n_reads_huge.ontr", ref.ontr_header(0xFFFFFFFFFFFFFFFF), "invalid",
        "n_reads=u64 max, no reads")
    add("ontr_n_reads_more.ontr",
        ref.ontr_header(2) + ref.ontr_read(samples=i16s([1])), "invalid",
        "header says 2 reads, has 1")
    add("ontr_n_reads_less.ontr",
        ref.ontr_header(1) + ref.ontr_read(samples=i16s([1])) + ref.ontr_read(samples=i16s([2])),
        "invalid", "header says 1 read, has 2 (trailing)")
    add("ontr_trailing_garbage.ontr",
        ref.ontr_file([ref.ontr_read(samples=i16s([1, 2]))]) + b"\x00", "invalid",
        "valid + 1 trailing byte")
    add("ontr_concatenated.ontr",
        ref.ontr_file([ref.ontr_read(samples=i16s([1]))]) * 2, "invalid",
        "two ONTR streams concatenated")
    add("ontr_0reads_trailing.ontr", ref.ontr_header(0) + b"\x00" * 50, "invalid",
        "n_reads=0 with 50 trailing bytes")
    add("ontr_random.ontr", bytes(random.Random(7).randrange(256) for _ in range(1024)),
        "invalid", "1024 random bytes")
    # read_id that begins with "ONTR" + version bytes: headerless blocks (seq>0) start
    # directly with read metadata, so magic-sniffing parse_block can misdetect a header.
    for ver in (0, 1, 2):
        r1 = ref.ontr_read(read_id=b"\x11" * 16, samples=i16s([100] * 600))
        r2 = ref.ontr_read(read_id=b"ONTR" + struct.pack("<I", ver) + b"\x22" * 8,
                           samples=i16s([200] * 600))
        add(f"ontr_readid_ontr_v{ver}.ontr", ref.ontr_file([r1, r2]), "valid",
            f"2nd read_id starts with ONTR + version {ver}; fails when it starts block 1")
    # read_id starting with ONTR but only 4 bytes match (no version match)
    r1 = ref.ontr_read(read_id=b"\x11" * 16, samples=i16s([100] * 600))
    r2 = ref.ontr_read(read_id=b"ONTR" + b"\xff" * 12, samples=i16s([200] * 600))
    add("ontr_readid_ontr_ff.ontr", ref.ontr_file([r1, r2]), "valid",
        "2nd read_id starts with ONTR + 0xffffffff version; fails when it starts block 1")
    return cases



def gen_fastq(outdir):
    cases = []

    def add(name, data, kind, note):
        path = os.path.join(outdir, "fastq", name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(data)
        cases.append(dict(name=name, group="fastq", path=path, kind=kind, note=note,
                          codec="fastq", size=len(data)))

    def rec(h, s, p="+", q=None):
        if q is None:
            q = "I" * len(s)
        return f"{h}\n{s}\n{p}\n{q}\n".encode()

    add("fq_empty.fastq", b"", "valid", "empty file")
    add("fq_1record.fastq", rec("@r1", "ACGTACGTAC", "+", "IIIIIIIIII"), "valid", "1 record")
    add("fq_no_final_newline.fastq", rec("@r1", "ACGT", "+", "IIII")[:-1], "valid",
        "1 record, no trailing newline")
    add("fq_crlf.fastq", rec("@r1", "ACGTACGT", "+", "IIIIIIII").replace(b"\n", b"\r\n"),
        "valid", "CRLF line endings")
    add("fq_lowercase.fastq", rec("@r1", "acgtacgtn", "+", "IIIIIIIII"), "valid",
        "lowercase bases")
    add("fq_iupac.fastq", rec("@r1", "RYSWKMBDHVNryswkmbdhvn", "+", "I" * 22), "valid",
        "IUPAC + N bases")
    q_all = bytes(range(33, 127))
    add("fq_qual_range.fastq", rec("@r1", "A" * len(q_all), "+", q_all.decode("ascii")),
        "valid", "quality chars 33..126 all present")
    add("fq_plus_desc.fastq", rec("@r1", "ACGT", "+r1 extra description", "IIII"), "valid",
        "plus line has description")
    add("fq_zero_len_seq.fastq", rec("@r1", "", "+", ""), "valid", "zero-length sequence")
    add("fq_zero_len_seq_no_nl.fastq", b"@r1\n\n+\n", "valid",
        "zero-length sequence, no final newline")
    add("fq_at_plus_in_qual.fastq",
        rec("@r1", "ACGTACGT", "+", "@@@@++++") + rec("@r2", "TTTT", "+", "@+@+"),
        "valid", "quality lines starting with @ and +")
    add("fq_long_header.fastq", rec("@" + "h" * 100_000, "ACGT", "+", "IIII"), "valid",
        "100KB header")
    rng = random.Random(42)
    seq = "".join(rng.choice("ACGT") for _ in range(100_000))
    qual = "".join(chr(rng.randint(33, 126)) for _ in range(100_000))
    add("fq_long_seq.fastq", rec("@r1", seq, "+", qual), "valid", "100KB seq+qual")
    seq1m = "".join(rng.choice("ACGTN") for _ in range(1_000_000))
    qual1m = "".join(chr(rng.randint(33, 126)) for _ in range(1_000_000))
    add("fq_1m_seq.fastq", rec("@r1", seq1m, "+", qual1m), "valid", "1M-base seq+qual")
    many = b"".join(rec(f"@read{i}", "ACGT" * (i % 17 + 1), "+",
                        "".join(chr(33 + (i + j) % 60) for j in range(4 * (i % 17 + 1))))
                    for i in range(1000))
    add("fq_many_records.fastq", many, "valid", "1000 records")
    add("fq_utf8_header.fastq", rec("@r\u00e9ad\u2603", "ACGT", "+", "IIII"), "valid",
        "non-ASCII UTF-8 header")

    # high-coverage / overlap / consensus cases (FQZ5 and overlap codecs)
    base = "ACGT" * 37 + "AC"
    add("fq_identical_32.fastq", rec("@dup", base, "+", "I" * len(base)) * 32, "valid",
        "32 identical 150-base reads")
    near = []
    for i in range(32):
        s = list(base)
        s[(i * 7) % len(s)] = "T" if s[(i * 7) % len(s)] != "T" else "A"
        if i % 3 == 0:
            s[(i * 11 + 5) % len(s)] = "G"
        near.append(rec(f"@near{i}", "".join(s), "+", "I" * len(s)))
    add("fq_near_identical_32.fastq", b"".join(near), "valid",
        "32 reads with 1-2 SNPs")
    shared = "ACGTACGTAC" * 20
    cov = []
    for i in range(100):
        tail = "".join("ACGT"[(i * 13 + j * 7) % 4] for j in range(100))
        cov.append(rec(f"@cov{i}", shared + tail, "+", "I" * 300))
    add("fq_highcov_100.fastq", b"".join(cov), "valid",
        "100 reads of 300 bases sharing a 200-base prefix")
    add("fq_identical_1000.fastq", rec("@dup", base, "+", "I" * len(base)) * 1000, "valid",
        "1000 identical 150-base reads")
    add("fq_homopolymer_500.fastq", rec("@hp", "A" * 500 + "C" * 500, "+", "I" * 1000),
        "valid", "500 A + 500 C homopolymer")
    add("fq_qual_extremes.fastq", rec("@qe", "ACGT" * 32, "+", "\x21\x7e" * 64), "valid",
        "quality chars 33 and 126 alternating")
    add("fq_dup_headers.fastq", rec("@same", "ACGT", "+", "IIII") * 4, "valid",
        "4 records with identical header")
    add("fq_long_n_run.fastq", rec("@nr", "A" * 100 + "N" * 5000 + "T" * 100, "+", "I" * 5200),
        "valid", "5000-base N run")

    # ambiguous / invalid FASTQ (must fail cleanly or round-trip; never trap)
    add("fq_multiline_seq.fastq",
        b"@r1\nACGT\nACGT\n+\nIIII\nIIII\n", "reject_or_roundtrip",
        "multi-line sequence (invalid 4-line FASTQ)")
    add("fq_qual_low_0.fastq", rec("@r1", "ACGT", "+", "\x00\x00\x00\x00"),
        "reject_or_roundtrip", "quality char 0x00 (<33)")
    add("fq_qual_low_space.fastq", rec("@r1", "ACGT", "+", "    "),
        "reject_or_roundtrip", "quality char 0x20 (<33)")
    add("fq_qual_high_127.fastq", rec("@r1", "ACGT", "+", "\x7f\x7f\x7f\x7f"),
        "reject_or_roundtrip", "quality char 0x7f (>126)")
    add("fq_qual_high_ff.fastq", rec("@r1", "ACGT", "+", "\xff\xff\xff\xff"),
        "reject_or_roundtrip", "quality char 0xff (>126, invalid UTF-8)")
    add("fq_header_no_at.fastq", rec("r1", "ACGT", "+", "IIII"), "invalid",
        "header missing @")
    add("fq_plus_not_plus.fastq", b"@r1\nACGT\n-\nIIII\n", "invalid",
        "third line is '-' not '+'")
    add("fq_qual_short.fastq", rec("@r1", "ACGTACGT", "+", "IIII"), "invalid",
        "quality shorter than sequence")
    add("fq_qual_long.fastq", rec("@r1", "ACGT", "+", "IIIIIIII"), "invalid",
        "quality longer than sequence")
    add("fq_only_header.fastq", b"@r1\n", "invalid", "only header line")
    add("fq_3lines.fastq", b"@r1\nACGT\n+\n", "invalid", "3 lines, missing quality")
    add("fq_truncated_mid.fastq", rec("@r1", "ACGT", "+", "IIII") + b"@r2\nACGT\n+\n",
        "invalid", "second record truncated")
    add("fq_blank_lines.fastq", b"\n\n" + rec("@r1", "ACGT", "+", "IIII"), "invalid",
        "leading blank lines")
    add("fq_trailing_blank.fastq", rec("@r1", "ACGT", "+", "IIII") + b"\n", "invalid",
        "trailing blank line")
    add("fq_binary.fastq", bytes(random.Random(9).randrange(256) for _ in range(4096)),
        "invalid", "4096 random bytes")
    add("fq_nul_in_seq.fastq", rec("@r1", "AC\x00GT", "+", "IIIII"), "invalid",
        "NUL byte in sequence")
    add("fq_space_in_seq.fastq", rec("@r1", "AC GT", "+", "IIIII"), "invalid",
        "space in sequence")
    return cases


def gen_bam(outdir):
    """BAM / BGZF cases (raw uncompressed BAM streams + BGZF-wrapped .bam files)."""
    import gzip as _gzip
    import bam_build as B
    cases = []

    def add(name, data, kind, note, expect=None):
        path = os.path.join(outdir, "bam", name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(data)
        entry = dict(name=name, group="bam", path=path, kind=kind, note=note,
                     codec="bam", size=len(data))
        if expect is not None:
            ep = os.path.join(outdir, "bam", name + ".expect")
            with open(ep, "wb") as f:
                f.write(expect)
            entry["expect_path"] = ep
        cases.append(entry)

    hdr = B.ref_header()
    empty_hdr = B.bam_header(b"", [])
    one = hdr + B.bam_record(0, 1000, 60, 0, -1, -1, 0, b"read1", [(8, 0)],
                             b"ACGTACGT", qual=bytes([30] * 8))
    unmapped = hdr + B.bam_record(-1, -1, 0, 4, -1, -1, 0, b"unmapped1", [], b"ACGTN",
                                  qual=None)
    aux = hdr + B.bam_record(0, 2000, 60, 0, -1, -1, 0, b"aux1", [(12, 0)],
                             b"ACGTACGTACGT", qual=bytes([40] * 12), aux=B.rich_aux())
    multi = hdr + b"".join([
        B.bam_record(0, 100, 60, 0, -1, -1, 0, b"m1", [(50, 0)], b"ACGT" * 12 + b"AC",
                     qual=bytes([35] * 50)),
        B.bam_record(-1, -1, 0, 4, -1, -1, 0, b"u1", [], b"ACGTN", qual=None),
        B.bam_record(0, 200, 20, 0x100, 0, 200, 0, b"s1", [(30, 4), (20, 0)],
                     b"ACGT" * 12 + b"AC", qual=bytes([20] * 50)),
        B.bam_record(0, 300, 30, 0x800, 0, 300, 0, b"sup1",
                     [(10, 5), (25, 0), (2, 1), (3, 2), (5, 3), (10, 0)],
                     b"ACGT" * 12 + b"AC", qual=bytes([25] * 50)),
        B.bam_record(0, 400, 60, 0x400, -1, -1, 0, b"dup1", [(8, 0)], b"ACGTACGT",
                     qual=bytes([30] * 8)),
        B.bam_record(0, 500, 60, 0, -1, -1, 0, b"eqx", [(4, 7), (4, 8)], b"ACGTACGT",
                     qual=bytes([30] * 8)),
    ])
    long_read = hdr + B.bam_record(0, 1000, 60, 0, -1, -1, 0, b"long100k", [(100_000, 0)],
                                   b"ACGT" * 25000, qual=bytes([30]) * 100_000)
    zero_seq = hdr + B.bam_record(-1, -1, 0, 4, -1, -1, 0, b"zero", [], b"", qual=b"")
    valid_bam = B.make_valid_bam(3, True)
    many = B.make_valid_bam(1000, True)
    add("bam_empty_header.bam", empty_hdr, "valid", "valid BAM: empty header, 0 refs, 0 records")
    add("bam_header_only.bam", hdr, "valid", "valid BAM: header only")
    add("bam_one_record.bam", one, "valid", "valid BAM: 1 mapped read")
    add("bam_unmapped.bam", unmapped, "valid", "valid BAM: unmapped read")
    add("bam_aux_tags.bam", aux, "valid", "valid BAM: all aux tag types")
    add("bam_multi_record.bam", multi, "valid", "valid BAM: mixed flags/CIGARs")
    add("bam_long_100k.bam", long_read, "valid", "valid BAM: 100k-base read")
    add("bam_zero_seq.bam", zero_seq, "valid", "valid BAM: l_seq=0 unmapped read")
    add("bam_3records.bam", valid_bam, "valid", "valid BAM: 3 records with rich aux")
    add("bam_1000records.bam", many, "valid", "valid BAM: 1000 records")
    add("bam_qual_missing.bam", hdr + B.bam_record(0, 1000, 60, 0, -1, -1, 0, b"r",
        [(4, 0)], b"ACGT", qual=None), "valid", "valid BAM: qual=0xFF (missing)")
    bgzf_one = B.bgzf_compress(one)
    bgzf_valid = B.bgzf_compress(valid_bam)
    add("bam_bgzf_one.bam", bgzf_one, "valid", "BGZF BAM: 1 record", expect=one)
    add("bam_bgzf_header_only.bam", B.bgzf_compress(hdr), "valid", "BGZF BAM: header only",
        expect=hdr)
    add("bam_bgzf_3records.bam", bgzf_valid, "valid", "BGZF BAM: 3 records", expect=valid_bam)
    add("bam_bgzf_multimember.bam", B.bgzf_compress(valid_bam, block_size=64), "valid",
        "BGZF BAM: multi-member (64-byte blocks)", expect=valid_bam)
    add("bam_bgzf_no_eof.bam", bgzf_one[:-28], "reject_or_roundtrip",
        "BGZF BAM without EOF marker", expect=one)
    add("bam_empty.bam", b"", "invalid", "0-byte file")
    add("bam_1byte.bam", b"B", "invalid", "1-byte file")
    add("bam_bad_magic.bam", b"BAM\x02" + one[4:], "invalid", "bad BAM magic")
    add("bam_trunc_header.bam", one[:10], "invalid", "truncated header")
    add("bam_trunc_record.bam", one[:-5], "invalid", "truncated record")
    add("bam_trunc_half.bam", valid_bam[:len(valid_bam) // 2], "invalid",
        "truncated mid-record")
    add("bam_huge_block_size.bam", hdr + struct.pack("<i", 0x7FFFFFFF) + b"\x00" * 32,
        "invalid", "block_size=0x7FFFFFFF")
    add("bam_neg_block_size.bam", hdr + struct.pack("<i", -1) + b"\x00" * 32,
        "invalid", "block_size=-1")
    add("bam_zero_block_size.bam", hdr + struct.pack("<i", 0), "invalid", "block_size=0")
    add("bam_small_block_size.bam", hdr + struct.pack("<i", 31) + b"\x00" * 31,
        "invalid", "block_size=31 (<32)")
    add("bam_l_read_name_0.bam",
        hdr + struct.pack("<i", 32) + struct.pack("<iiBBHHHiiii", 0, 0, 0, 60, 4680, 0, 0, 0, -1, -1, 0),
        "invalid", "l_read_name=0")
    add("bam_l_seq_neg.bam",
        hdr + struct.pack("<i", 33) + struct.pack("<iiBBHHHiiii", 0, 0, 1, 60, 4680, 0, 0, -1, -1, -1, 0) + b"\x00",
        "invalid", "l_seq=-1")
    add("bam_l_seq_huge.bam",
        hdr + struct.pack("<i", 40) + struct.pack("<iiBBHHHiiii", 0, 0, 1, 60, 4680, 0, 0, 0x7FFFFFFF, -1, -1, 0) + b"\x00" * 8,
        "invalid", "l_seq=0x7FFFFFFF")
    add("bam_n_cigar_huge.bam",
        hdr + struct.pack("<i", 40) + struct.pack("<iiBBHHHiiii", 0, 0, 1, 60, 4680, 0xFFFF, 0, 0, -1, -1, 0) + b"\x00" * 8,
        "invalid", "n_cigar_op=0xFFFF")
    add("bam_l_text_neg.bam", b"BAM\x01" + struct.pack("<i", -1) + b"\x00" * 8,
        "invalid", "l_text=-1")
    add("bam_l_text_huge.bam", b"BAM\x01" + struct.pack("<i", 0x7FFFFFFF) + b"\x00" * 8,
        "invalid", "l_text=0x7FFFFFFF")
    add("bam_n_ref_neg.bam", b"BAM\x01" + struct.pack("<i", 0) + struct.pack("<i", -1),
        "invalid", "n_ref=-1")
    add("bam_n_ref_huge.bam", b"BAM\x01" + struct.pack("<i", 0) + struct.pack("<i", 0x7FFFFFFF),
        "invalid", "n_ref=0x7FFFFFFF")
    add("bam_ref_l_name_0.bam",
        b"BAM\x01" + struct.pack("<i", 0) + struct.pack("<i", 1) + struct.pack("<i", 0) + struct.pack("<i", 100),
        "invalid", "ref l_name=0")
    add("bam_ref_l_name_huge.bam",
        b"BAM\x01" + struct.pack("<i", 0) + struct.pack("<i", 1) + struct.pack("<i", 0x7FFFFFFF),
        "invalid", "ref l_name=0x7FFFFFFF")
    add("bam_ref_l_ref_neg.bam",
        b"BAM\x01" + struct.pack("<i", 0) + struct.pack("<i", 1) + struct.pack("<i", 2) + b"c\x00" + struct.pack("<i", -5),
        "invalid", "ref l_ref=-5")
    add("bam_trailing_garbage.bam", one + b"\x00" * 4, "invalid", "valid + 4 trailing bytes")
    add("bam_concatenated.bam", one + one, "invalid", "two BAM streams concatenated")
    add("bam_random.bam", bytes((i * 37 + 11) % 256 for i in range(4096)), "invalid",
        "4096 pseudo-random bytes")
    add("bam_bgzf_trunc.bam", bgzf_valid[:len(bgzf_valid) // 2], "invalid", "truncated BGZF")
    bg = bytearray(bgzf_one)
    bg[len(bg) // 2] ^= 0xFF
    add("bam_bgzf_corrupt.bam", bytes(bg), "invalid", "corrupt BGZF payload")
    add("bam_gzip_plain.bam", _gzip.compress(one), "reject_or_roundtrip",
        "plain gzip (not BGZF) BAM", expect=one)
    add("bam_aux_trunc.bam",
        hdr + B.bam_record(0, 1000, 60, 0, -1, -1, 0, b"r", [(4, 0)], b"ACGT",
                           qual=bytes([30] * 4), aux=b"NM"), "invalid", "truncated aux tag")
    add("bam_aux_bad_type.bam",
        hdr + B.bam_record(0, 1000, 60, 0, -1, -1, 0, b"r", [(4, 0)], b"ACGT",
                           qual=bytes([30] * 4), aux=b"NM\x00\x00\x00\x00"),
        "invalid", "invalid aux type 0x00")
    add("bam_aux_z_unterminated.bam",
        hdr + B.bam_record(0, 1000, 60, 0, -1, -1, 0, b"r", [(4, 0)], b"ACGT",
                           qual=bytes([30] * 4), aux=b"RGZabc"),
        "invalid", "unterminated Z aux string")
    add("bam_aux_b_huge_count.bam",
        hdr + B.bam_record(0, 1000, 60, 0, -1, -1, 0, b"r", [(4, 0)], b"ACGT",
                           qual=bytes([30] * 4), aux=b"BBC" + struct.pack("<I", 0xFFFFFFFF)),
        "invalid", "B array count=0xFFFFFFFF")
    add("bam_refid_out_of_range.bam",
        hdr + B.bam_record(5, 1000, 60, 0, -1, -1, 0, b"r", [(4, 0)], b"ACGT",
                           qual=bytes([30] * 4)), "reject_or_roundtrip",
        "refID=5 with n_ref=1")
    add("bam_pos_neg2.bam",
        hdr + B.bam_record(0, -2, 60, 0, -1, -1, 0, b"r", [(4, 0)], b"ACGT",
                           qual=bytes([30] * 4)), "reject_or_roundtrip", "pos=-2")
    return cases


def gen_ref(outdir):
    """Reference-guided FASTQ (--ref) cases: FASTQ + reference FASTA pairs."""
    import random as _random
    cases = []

    def add(name, fastq, ref_fa, kind, note):
        d = os.path.join(outdir, "ref")
        os.makedirs(d, exist_ok=True)
        fp = os.path.join(d, name + ".fastq")
        rp = os.path.join(d, name + ".fa")
        with open(fp, "wb") as f:
            f.write(fastq)
        with open(rp, "wb") as f:
            f.write(ref_fa)
        cases.append(dict(name=name, group="ref", path=fp, ref_path=rp, kind=kind,
                          note=note, codec="fastq-ref", size=len(fastq), ref_size=len(ref_fa)))

    def rec(h, s, q=None):
        if isinstance(h, str):
            h = h.encode()
        if isinstance(s, str):
            s = s.encode()
        if q is None:
            q = b"I" * len(s)
        elif isinstance(q, str):
            q = q.encode()
        return h + b"\n" + s + b"\n+\n" + q + b"\n"

    def fasta(name, seq, width=60):
        out = [b">" + name]
        for i in range(0, len(seq), width):
            out.append(seq[i:i + width])
        return b"\n".join(out) + b"\n"

    rng = _random.Random(7)
    table = bytes(b"ACGT"[b & 3] for b in range(256))
    ref_seq = rng.randbytes(4000).translate(table)
    ref_fa = fasta(b"chr20", ref_seq)
    read150 = ref_seq[100:250]
    lower_ref = ref_seq[:1000].lower() + b"N" * 50 + ref_seq[1050:2000]
    rc = ref_seq[100:250].translate(bytes.maketrans(b"ACGT", b"TGCA"))[::-1]
    add("ref_one_match", rec("@r1", read150), ref_fa, "valid", "1 read matching ref")
    add("ref_one_base", rec("@r1", "A"), ref_fa, "valid", "1-base read")
    add("ref_mismatch",
        rec("@mm1", rng.randbytes(150).translate(table)) + rec("@mm2", rng.randbytes(200).translate(table)),
        ref_fa, "valid", "reads unrelated to ref")
    add("ref_lowercase_n", rec("@r1", lower_ref[100:250]), fasta(b"chr20", lower_ref),
        "valid", "lowercase + N ref")
    add("ref_short", rec("@r1", ref_seq[:100] + rng.randbytes(400).translate(table)),
        fasta(b"chr20", ref_seq[:100]), "valid", "read longer than 100-base ref")
    add("ref_crlf", rec("@r1", read150),
        fasta(b"chr20", ref_seq[:1000]).replace(b"\n", b"\r\n"), "valid", "CRLF ref")
    add("ref_desc_header", rec("@r1", read150),
        b">chr20 description here\n" + fasta(b"x", ref_seq[:1000])[3:], "valid",
        "ref header with description")
    add("ref_revcomp", rec("@rc", rc), ref_fa, "valid", "reverse-complement read")
    add("ref_multi",
        rec("@r1", read150) + rec("@r2", read150[:50] + b"A" + read150[51:]) +
        rec("@r3", ref_seq[500:650]), ref_fa, "valid", "3 reads")
    add("ref_crlf_fastq", rec("@r1", read150).replace(b"\n", b"\r\n"), ref_fa, "valid",
        "CRLF FASTQ")
    add("ref_no_final_nl", rec("@r1", read150)[:-1], ref_fa, "valid", "no trailing newline")
    add("ref_empty_fastq", b"", ref_fa, "valid", "empty FASTQ")
    add("ref_zero_len_seq", rec("@r1", ""), ref_fa, "valid", "zero-length seq")
    add("ref_iupac_reads", rec("@r1", "RYSWKMBDHVN" * 10), ref_fa, "valid", "IUPAC reads")
    add("ref_long_256k", rec("@r1", ref_seq * 64), fasta(b"chr20", ref_seq * 64), "valid",
        "262,144-base read/ref")
    add("ref_empty_ref", rec("@r1", read150), b"", "reject_or_roundtrip", "empty ref")
    add("ref_header_only_ref", rec("@r1", read150), b">chr20\n", "reject_or_roundtrip",
        "header-only ref")
    add("ref_binary_ref", rec("@r1", read150),
        bytes((i * 37 + 11) % 256 for i in range(4096)), "reject_or_roundtrip", "binary ref")
    add("ref_trunc_fastq", rec("@r1", read150) + b"@r2\nACGT\n+\n", ref_fa, "invalid",
        "truncated FASTQ")
    add("ref_bad_fastq", rec("r1", read150), ref_fa, "invalid", "header missing @")
    add("ref_qual_mismatch", rec("@r1", "ACGT", "III"), ref_fa, "invalid",
        "qual shorter than seq")
    add("ref_nul_ref", rec("@r1", read150), b">chr20\nACGT\x00ACGT\n", "reject_or_roundtrip",
        "NUL byte in ref")
    return cases


def gen_vcf(outdir):
    """File-level VCF cases: valid VCF text, BGZF-wrapped VCF, long fields, malformed."""
    import bam_build as B
    cases = []
    d = os.path.join(outdir, "vcf")
    os.makedirs(d, exist_ok=True)

    def add(name, data, kind, note, expect=None):
        fp = os.path.join(d, name + ".vcf")
        with open(fp, "wb") as f:
            f.write(data)
        ep = None
        if expect is not None:
            ep = fp + ".expect"
            with open(ep, "wb") as f:
                f.write(expect)
        cases.append(dict(name=name + ".vcf", group="vcf", path=fp, kind=kind, note=note,
                          codec="vcf", size=len(data), expect_path=ep))

    hdr = (b"##fileformat=VCFv4.2\n"
           b"##contig=<ID=chr20,length=64444167>\n"
           b"#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\tS1\n")
    rec1 = b"chr20\t100\t.\tA\tG\t50\tPASS\tDP=10\tGT:GQ\t0/1:40\n"
    rec2 = b"chr20\t200\trs1\tACGT\tA\t60\tPASS\tDP=20;AF=0.5\tGT:GQ:DP\t1/1:60:20\n"
    rec3 = b"chr20\t300\t.\tT\t<DEL>\t30\tq10\tSVTYPE=DEL;END=400\tGT\t0/1\n"
    one = hdr + rec1
    multi = hdr + rec1 + rec2 + rec3
    add("vcf_header_only", hdr, "valid", "header only, 0 records")
    add("vcf_one_record", one, "valid", "1 SNV record")
    add("vcf_multi_record", multi, "valid", "SNV + indel + symbolic <DEL>")
    add("vcf_no_header", rec1 + rec2, "valid", "records without header")
    add("vcf_crlf", (hdr + rec1 + rec2).replace(b"\n", b"\r\n"), "valid", "CRLF line endings")
    add("vcf_no_final_nl", one[:-1], "valid", "no trailing newline")
    add("vcf_long_info_64k", hdr + b"chr20\t100\t.\tA\tG\t50\tPASS\tANN=" + b"X" * 65535 + b"\tGT\t0/1\n",
        "valid", "INFO value 65,535 bytes")
    add("vcf_long_info_100k", hdr + b"chr20\t100\t.\tA\tG\t50\tPASS\tANN=" + b"X" * 100000 + b"\tGT\t0/1\n",
        "valid", "INFO value 100,000 bytes")
    add("vcf_long_id_70k", hdr + b"chr20\t100\t" + b"I" * 70000 + b"\tA\tG\t50\tPASS\tDP=1\tGT\t0/1\n",
        "valid", "ID 70,000 bytes")
    add("vcf_long_sample_70k", hdr + b"chr20\t100\t.\tA\tG\t50\tPASS\tDP=1\tGT\t" + b"0/1" * 23334 + b"\n",
        "valid", "sample value 70,002 bytes")
    add("vcf_lowercase", hdr + b"chr20\t100\t.\ta\tg\t50\tPASS\tDP=1\tGT\t0/1\n",
        "valid", "lowercase REF/ALT")
    add("vcf_symbolic", hdr + rec3, "valid", "symbolic ALT <DEL>")
    add("vcf_two_samples",
        b"##fileformat=VCFv4.2\n#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\tS1\tS2\n"
        b"chr20\t100\t.\tA\tG\t50\tPASS\tDP=10\tGT:GQ\t0/1:40\t1/1:50\n",
        "valid", "2 sample columns")
    add("vcf_utf8_header", b"##fileformat=VCFv4.2\n##note=caf\xc3\xa9 \xe2\x98\x83\n" + hdr[18:] + rec1,
        "valid", "UTF-8 header comment")
    bgzf_one = B.bgzf_compress(one)
    bgzf_multi = B.bgzf_compress(multi)
    add("vcf_bgzf_one", bgzf_one, "valid", "BGZF-wrapped VCF, 1 record", expect=one)
    add("vcf_bgzf_multi", bgzf_multi, "valid", "BGZF-wrapped VCF, 3 records", expect=multi)
    add("vcf_empty", b"", "reject_or_roundtrip", "0-byte input")
    add("vcf_truncated_record", hdr + rec1 + b"chr20\t200\trs1\tAC", "reject_or_roundtrip",
        "truncated final record")
    add("vcf_binary_garbage", bytes(range(256)) * 4, "reject_or_roundtrip", "binary garbage")
    add("vcf_bgzf_truncated", bgzf_one[:len(bgzf_one) // 2], "reject_or_roundtrip",
        "truncated BGZF VCF", expect=one)
    bad = bytearray(bgzf_one)
    bad[len(bad) // 2] ^= 0xFF
    add("vcf_bgzf_corrupt", bytes(bad), "reject_or_roundtrip", "corrupt BGZF VCF payload", expect=one)
    add("vcf_bgzf_no_eof", bgzf_one[:-28], "reject_or_roundtrip", "BGZF VCF without EOF marker", expect=one)
    return cases


def gen_pod5(outdir):
    """Tiny valid + corrupt .pod5 cases (delegated to the pod5-enabled venv python)."""
    import subprocess
    venv = os.path.expanduser("~/.local/ontzip-venv/bin/python")
    helper = os.path.join(HERE, "gen_pod5_cases.py")
    py = venv if os.path.exists(venv) else sys.executable
    p = subprocess.run([py, helper, outdir], capture_output=True, text=True)
    if p.returncode != 0:
        print(f"warning: pod5 case generation failed: {p.stderr.strip()[:300]}", file=sys.stderr)
        return []
    return json.loads(p.stdout)


def gen_container(outdir):
    """Synthetic containers built directly from SPEC (no encoder needed)."""
    cases = []

    def add(name, data, kind, note, expect_raw=None):
        path = os.path.join(outdir, "container", name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(data)
        entry = dict(name=name, group="container", path=path, kind=kind, note=note,
                     size=len(data))
        if expect_raw is not None:
            entry["expect_raw_hex"] = expect_raw.hex()
        cases.append(entry)

    raw1 = b"hello ontzip store block 1\n" * 10
    raw2 = b"second block payload\n" * 7
    raw3 = b"third block\n"

    # valid STORE containers
    c1 = ref.make_container([(raw1, raw1, ref.CODEC_STORE)], codec=ref.CODEC_STORE)
    add("ctr_store_1block.ontz", c1, "valid", "1 STORE block + index", expect_raw=raw1)
    c2 = ref.make_container([(raw1, raw1, ref.CODEC_STORE), (raw2, raw2, ref.CODEC_STORE),
                             (raw3, raw3, ref.CODEC_STORE)], codec=ref.CODEC_STORE)
    add("ctr_store_3blocks.ontz", c2, "valid", "3 STORE blocks + index", expect_raw=raw1 + raw2 + raw3)
    c_noindex = ref.make_container([(raw1, raw1, ref.CODEC_STORE)], codec=ref.CODEC_STORE,
                                   with_index=False)
    add("ctr_store_noindex.ontz", c_noindex, "valid", "1 STORE block, no index footer", expect_raw=raw1)
    c_empty = ref.make_container([], codec=ref.CODEC_STORE)
    add("ctr_store_0blocks.ontz", c_empty, "valid", "header + empty index, 0 blocks", expect_raw=b"")
    c_zero = ref.file_header(codec=0, flags=0) + ref.make_block(b"", b"", codec=0, seq=0)
    add("ctr_store_zerolen_block.ontz", c_zero, "invalid",
        "1 STORE block raw_len=0 comp_len=0 (RawLen/CompLen reject)")

    # structural invalid
    add("ctr_empty.ontz", b"", "invalid", "0-byte file")
    add("ctr_1byte.ontz", b"O", "invalid", "1-byte file")
    add("ctr_short_header.ontz", ref.file_header()[:15], "invalid", "15-byte header")
    add("ctr_bad_magic.ontz", b"ONTX" + c1[4:], "invalid", "bad file magic")
    add("ctr_version_0.ontz", ref.file_header(version=0) + c1[16:], "invalid", "version 0")
    add("ctr_version_255.ontz", ref.file_header(version=255) + c1[16:], "invalid",
        "version 255")
    add("ctr_header_only_noindex.ontz", ref.file_header(flags=0), "valid",
        "16-byte header only, flags=0 (empty stream, no index)", expect_raw=b"")
    add("ctr_header_only_indexflag.ontz", ref.file_header(flags=1), "invalid",
        "16-byte header only, FLAG_INDEX set but no footer")
    add("ctr_header_only_index.ontz",
        ref.file_header() + ref.make_index([], total_len=16 + 32), "valid",
        "header + empty index footer", expect_raw=b"")
    add("ctr_bad_block_magic.ontz", c1[:16] + b"OBLX" + c1[20:], "invalid",
        "bad block magic")
    add("ctr_hdr_len_0.ontz", c1[:16] + ref.block_header(0, len(raw1), len(raw1),
        ref.crc32c(raw1), ref.crc32c(raw1), ref.xxh64(raw1), hdr_len=0) + raw1 + c1[16 + 40 + len(raw1):],
        "invalid", "hdr_len=0")
    add("ctr_hdr_len_39.ontz", c1[:16] + ref.block_header(0, len(raw1), len(raw1),
        ref.crc32c(raw1), ref.crc32c(raw1), ref.xxh64(raw1), hdr_len=39) + raw1 + c1[16 + 40 + len(raw1):],
        "invalid", "hdr_len=39")
    add("ctr_hdr_len_41.ontz", c1[:16] + ref.block_header(0, len(raw1), len(raw1),
        ref.crc32c(raw1), ref.crc32c(raw1), ref.xxh64(raw1), hdr_len=41) + raw1 + c1[16 + 40 + len(raw1):],
        "invalid", "hdr_len=41")
    add("ctr_hdr_len_65535.ontz", c1[:16] + ref.block_header(0, len(raw1), len(raw1),
        ref.crc32c(raw1), ref.crc32c(raw1), ref.xxh64(raw1), hdr_len=65535) + raw1 + c1[16 + 40 + len(raw1):],
        "invalid", "hdr_len=65535")
    add("ctr_raw_len_huge.ontz", c1[:16] + ref.block_header(0, 0xFFFFFFFF, len(raw1),
        ref.crc32c(raw1), ref.crc32c(raw1), ref.xxh64(raw1)) + raw1 + c1[16 + 40 + len(raw1):],
        "invalid", "raw_len=0xFFFFFFFF")
    add("ctr_comp_len_huge.ontz", c1[:16] + ref.block_header(0, len(raw1), 0xFFFFFFFF,
        ref.crc32c(raw1), ref.crc32c(raw1), ref.xxh64(raw1)) + raw1 + c1[16 + 40 + len(raw1):],
        "invalid", "comp_len=0xFFFFFFFF")
    add("ctr_comp_len_gt_file.ontz", c1[:16] + ref.block_header(0, len(raw1), len(c1) + 100,
        ref.crc32c(raw1), ref.crc32c(raw1), ref.xxh64(raw1)) + raw1 + c1[16 + 40 + len(raw1):],
        "invalid", "comp_len = file_len + 100")
    add("ctr_comp_len_0_raw_gt0.ontz", c1[:16] + ref.block_header(0, len(raw1), 0,
        ref.crc32c(raw1), ref.crc32c(b""), ref.xxh64(raw1)) + c1[16 + 40 + len(raw1):],
        "invalid", "comp_len=0, raw_len>0")
    add("ctr_raw_len_gt_blocksize.ontz",
        ref.file_header(codec=0, block_size=1024) + ref.block_header(0, len(raw1), len(raw1),
        ref.crc32c(raw1), ref.crc32c(raw1), ref.xxh64(raw1)) + raw1 + ref.make_index(
        [dict(offset=16, comp_len=len(raw1), raw_len=len(raw1), raw_crc32c=ref.crc32c(raw1),
              codec=0, flags=0, reserved=0)], total_len=16 + 40 + len(raw1) + 32 + 24),
        "reject_or_roundtrip", "raw_len > block_size (1024)")
    add("ctr_seq_ffffffff.ontz", c1[:16] + ref.block_header(0, len(raw1), len(raw1),
        ref.crc32c(raw1), ref.crc32c(raw1), ref.xxh64(raw1), seq=0xFFFFFFFF) + raw1 + c1[16 + 40 + len(raw1):],
        "invalid", "seq=0xFFFFFFFF")
    # seq reorder / duplicate / gap with 2 blocks
    def two_blocks(seq_a, seq_b):
        b1 = ref.make_block(raw1, raw1, codec=0, seq=seq_a)
        b2 = ref.make_block(raw2, raw2, codec=0, seq=seq_b)
        return ref.file_header(codec=0) + b1 + b2
    add("ctr_seq_reorder.ontz", two_blocks(1, 0), "invalid", "seq 1 then 0")
    add("ctr_seq_duplicate.ontz", two_blocks(0, 0), "invalid", "seq 0 then 0")
    add("ctr_seq_gap.ontz", two_blocks(0, 2), "invalid", "seq 0 then 2")
    add("ctr_seq_start1.ontz", two_blocks(1, 2), "invalid", "seq starts at 1")
    # CRC / XXH flips
    add("ctr_raw_crc_bad.ontz", c1[:16] + ref.block_header(0, len(raw1), len(raw1),
        ref.crc32c(raw1) ^ 1, ref.crc32c(raw1), ref.xxh64(raw1)) + raw1 + c1[16 + 40 + len(raw1):],
        "invalid", "raw_crc32c flipped")
    add("ctr_comp_crc_bad.ontz", c1[:16] + ref.block_header(0, len(raw1), len(raw1),
        ref.crc32c(raw1), ref.crc32c(raw1) ^ 1, ref.xxh64(raw1)) + raw1 + c1[16 + 40 + len(raw1):],
        "invalid", "comp_crc32c flipped")
    add("ctr_xxh_bad.ontz", c1[:16] + ref.block_header(0, len(raw1), len(raw1),
        ref.crc32c(raw1), ref.crc32c(raw1), ref.xxh64(raw1) ^ 1) + raw1 + c1[16 + 40 + len(raw1):],
        "invalid", "raw_xxh64 flipped")
    payload_flip = bytearray(c1)
    payload_flip[16 + 40 + 5] ^= 0x01
    add("ctr_payload_flip.ontz", bytes(payload_flip), "invalid", "payload byte flipped")
    hdr_flip = bytearray(c1)
    hdr_flip[4] ^= 0x01
    add("ctr_header_version_flip.ontz", bytes(hdr_flip), "invalid", "file header version byte flipped")
    hdr_flip2 = bytearray(c1)
    hdr_flip2[5] ^= 0x01
    add("ctr_header_codec_flip.ontz", bytes(hdr_flip2), "invalid", "file header codec byte flipped")
    hdr_flip2b = bytearray(c1)
    hdr_flip2b[6] ^= 0x01
    add("ctr_header_flags_flip.ontz", bytes(hdr_flip2b), "invalid", "file header flags byte flipped (FLAG_INDEX cleared)")
    hdr_flip3 = bytearray(c1)
    hdr_flip3[8] ^= 0xFF
    add("ctr_header_blocksize_flip.ontz", bytes(hdr_flip3), "invalid", "file header block_size byte flipped")
    # footer attacks
    fstart = len(c1) - (32 + 24)
    f = bytearray(c1)
    f[fstart + 4 + 8 + 24 + 4 + 8 + 8 - 1] ^= 1  # end magic last byte
    add("ctr_footer_endmagic_flip.ontz", bytes(f), "invalid", "ONTZEND1 last byte flipped")
    f = bytearray(c1)
    f[fstart + 4 + 8 + 24] ^= 1  # footer crc
    add("ctr_footer_crc_flip.ontz", bytes(f), "invalid", "footer_crc32c flipped")
    f = bytearray(c1)
    f[fstart + 12] ^= 1  # first entry offset
    add("ctr_footer_entry_offset_flip.ontz", bytes(f), "invalid", "index entry offset flipped")
    f = bytearray(c1)
    f[fstart + 12 + 8] ^= 1  # first entry comp_len
    add("ctr_footer_entry_complen_flip.ontz", bytes(f), "invalid", "index entry comp_len flipped")
    f = bytearray(c1)
    f[fstart + 12 + 12] ^= 1  # first entry raw_len
    add("ctr_footer_entry_rawlen_flip.ontz", bytes(f), "invalid", "index entry raw_len flipped")
    f = bytearray(c1)
    f[fstart + 12 + 16] ^= 1  # first entry raw_crc
    add("ctr_footer_entry_rawcrc_flip.ontz", bytes(f), "invalid", "index entry raw_crc flipped")
    f = bytearray(c1)
    f[fstart + 12 + 20] = 255  # entry codec
    add("ctr_footer_entry_codec_255.ontz", bytes(f), "invalid", "index entry codec=255")
    # footer n_blocks mismatch (recompute footer crc so only semantic check catches it)
    def rebuild_footer(base, entries, n_blocks=None, total_len=None, footer_crc=None,
                       end_magic=ref.ONTZ_END):
        fstart = len(base) - (32 + 24 * len(entries))
        body = ref.OIDX_MAGIC + struct.pack("<Q", len(entries) if n_blocks is None else n_blocks)
        for e in entries:
            body += struct.pack("<QIII", e["offset"], e["comp_len"], e["raw_len"], e["raw_crc32c"])
            body += struct.pack("<BBH", e.get("codec", 0), e.get("flags", 0), e.get("reserved", 0))
        if footer_crc is None:
            footer_crc = ref.crc32c(body)
        if total_len is None:
            total_len = len(base)
        return base[:fstart] + body + struct.pack("<I", footer_crc) + struct.pack("<Q", total_len) + end_magic
    entry1 = dict(offset=16, comp_len=len(raw1), raw_len=len(raw1), raw_crc32c=ref.crc32c(raw1),
                  codec=0, flags=0, reserved=0)
    add("ctr_footer_nblocks_2.ontz", rebuild_footer(c1, [entry1], n_blocks=2), "invalid",
        "index n_blocks=2 but 1 entry/block")
    add("ctr_footer_nblocks_0.ontz", rebuild_footer(c1, [entry1], n_blocks=0), "invalid",
        "index n_blocks=0 but 1 block")
    add("ctr_footer_total_len_bad.ontz", rebuild_footer(c1, [entry1], total_len=len(c1) + 1),
        "invalid", "footer total_len off by 1")
    add("ctr_footer_total_len_huge.ontz",
        rebuild_footer(c1, [entry1], total_len=0xFFFFFFFFFFFFFFFF), "invalid",
        "footer total_len=u64 max")
    # index entry offset wrong but footer CRC recomputed
    e_bad = dict(entry1)
    e_bad["offset"] = 17
    add("ctr_footer_offset_wrong_crcok.ontz", rebuild_footer(c1, [e_bad]), "invalid",
        "index offset wrong, footer CRC valid")
    e_bad2 = dict(entry1)
    e_bad2["comp_len"] = len(raw1) + 1
    add("ctr_footer_complen_wrong_crcok.ontz", rebuild_footer(c1, [e_bad2]), "invalid",
        "index comp_len wrong, footer CRC valid")
    # trailing garbage / concatenation / truncation
    add("ctr_trailing_garbage.ontz", c1 + b"\x00", "invalid", "valid container + 1 byte")
    add("ctr_trailing_garbage_16.ontz", c1 + b"garbagegarbage!!", "invalid",
        "valid container + 16 bytes")
    add("ctr_concatenated.ontz", c1 + c1, "invalid", "two containers concatenated")
    add("ctr_truncated_mid_payload.ontz", c1[:16 + 40 + len(raw1) // 2], "invalid",
        "truncated mid payload")
    add("ctr_truncated_mid_header.ontz", c1[:16 + 20], "invalid", "truncated mid block header")
    add("ctr_truncated_footer.ontz", c1[:-10], "invalid", "truncated footer")
    add("ctr_truncated_footer_endmagic.ontz", c1[:-4], "invalid", "footer end magic truncated")
    # codec ids
    add("ctr_file_codec_255.ontz", ref.file_header(codec=255) + c1[16:], "reject_or_roundtrip",
        "file header codec=255 (auto), block codec=0", expect_raw=raw1)
    add("ctr_block_codec_255.ontz", c1[:16] + ref.block_header(255, len(raw1), len(raw1),
        ref.crc32c(raw1), ref.crc32c(raw1), ref.xxh64(raw1)) + raw1 + c1[16 + 40 + len(raw1):],
        "invalid", "block codec=255")
    add("ctr_block_codec_mismatch.ontz", c1[:16] + ref.block_header(1, len(raw1), len(raw1),
        ref.crc32c(raw1), ref.crc32c(raw1), ref.xxh64(raw1)) + raw1 + c1[16 + 40 + len(raw1):],
        "invalid", "file codec=0, block codec=1")
    # STORE with raw_len != comp_len
    add("ctr_store_rawlen_mismatch.ontz", ref.file_header(codec=0) + ref.block_header(0, len(raw1) + 1,
        len(raw1), ref.crc32c(raw1), ref.crc32c(raw1), ref.xxh64(raw1)) + raw1 + ref.make_index(
        [dict(offset=16, comp_len=len(raw1), raw_len=len(raw1) + 1, raw_crc32c=ref.crc32c(raw1),
              codec=0, flags=0, reserved=0)], total_len=16 + 40 + len(raw1) + 32 + 24),
        "invalid", "STORE raw_len != comp_len")
    # valid CRCs over garbage payload for each codec
    for cid, cname in [(1, "signal"), (2, "fastq"), (3, "delta")]:
        garbage = bytes([0xDE, 0xAD, 0xBE, 0xEF] * 16)
        add(f"ctr_{cname}_garbage_payload.ontz",
            ref.make_container([(garbage, garbage, cid)], codec=cid), "invalid",
            f"{cname} codec with garbage payload (valid CRCs)")
        add(f"ctr_{cname}_empty_payload.ontz",
            ref.make_container([(b"", b"", cid)], codec=cid), "invalid",
            f"{cname} codec with empty payload")
        add(f"ctr_{cname}_truncated_payload.ontz",
            ref.make_container([(garbage, garbage[:7], cid)], codec=cid), "invalid",
            f"{cname} codec with 7-byte payload")
    # valid STORE with random binary payload (all byte values)
    allbytes = bytes(range(256)) * 4
    add("ctr_store_allbytes.ontz", ref.make_container([(allbytes, allbytes, 0)], codec=0),
        "valid", "STORE block with all 256 byte values", expect_raw=allbytes)

    # ---- DELTA codec adversarial payloads (valid CRCs, codec=3) ----
    def delta_case(name, payload, raw_len, note, raw_crc=None, raw_xxh=None):
        raw = b"\x00" * raw_len if raw_len <= 64 else b""
        rc = ref.crc32c(raw) if raw_crc is None else raw_crc
        rx = ref.xxh64(raw) if raw_xxh is None else raw_xxh
        add(name, ref.make_container([(raw, payload, ref.CODEC_DELTA)], codec=ref.CODEC_DELTA),
            "invalid", note)
    delta_case("ctr_delta_mode0_len_mismatch.ontz", b"\x00abc", 10,
               "delta mode 0 body len 3 != raw_len 10")
    delta_case("ctr_delta_mode1_trunc_varint.ontz", b"\x01\x80", 4,
               "delta mode 1 truncated varint")
    delta_case("ctr_delta_mode1_overlong_varint.ontz", b"\x01\x80\x80\x80\x80\x00", 4,
               "delta mode 1 overlong varint")
    delta_case("ctr_delta_mode1_varint_gt255.ontz", b"\x01\xff\x03", 4,
               "delta mode 1 varint 511 > 255")
    delta_case("ctr_delta_mode1_trailing.ontz", b"\x01\x00\x00\x00\x00\x00", 4,
               "delta mode 1 trailing bytes")
    delta_case("ctr_delta_mode1_short_body.ontz", b"\x01\x00\x00", 4,
               "delta mode 1 body shorter than raw_len")
    delta_case("ctr_delta_mode2_odd_missing_tail.ontz", b"\x02\x00", 3,
               "delta mode 2 odd raw_len missing trailing byte")
    delta_case("ctr_delta_mode2_trailing.ontz", b"\x02\x00\x00\x00", 2,
               "delta mode 2 trailing bytes")
    delta_case("ctr_delta_mode2_short_body.ontz", b"\x02\x00", 8,
               "delta mode 2 body shorter than raw_len")
    delta_case("ctr_delta_mode255.ontz", b"\xff\x00\x00", 2,
               "delta unknown mode 255")
    delta_case("ctr_delta_mode1_huge_rawlen.ontz", b"\x01\x00", 268435456,
               "delta mode 1 raw_len=MAX_RAW_LEN, 1-byte body")
    delta_case("ctr_delta_mode2_huge_rawlen.ontz", b"\x02\x00", 268435456,
               "delta mode 2 raw_len=MAX_RAW_LEN, 1-byte body")
    delta_case("ctr_delta_mode0_huge_rawlen.ontz", b"\x00", 268435456,
               "delta mode 0 raw_len=MAX_RAW_LEN, empty body")
    # raw_len = MAX_RAW_LEN with STORE codec: comp_len must equal raw_len, so comp_len > MAX_COMP? no, 256MB <= 512MB; file truncated -> Truncated
    add("ctr_store_huge_rawlen_truncated.ontz",
        ref.file_header(codec=0, flags=0) + ref.block_header(0, 268435456, 268435456,
        ref.crc32c(b"x"), ref.crc32c(b"x"), ref.xxh64(b"x")) + b"x",
        "invalid", "STORE raw_len=comp_len=256MB but file has 1 payload byte")
    # cmd_info file-path footer length overflow: footer_offset + flen overflows u64
    n_over = (0xFFFFFFFFFFFFFFFF - 32) // 24
    add("ctr_info_footer_overflow.ontz",
        ref.file_header(flags=1) + b"OIDX" + struct.pack("<Q", n_over) + b"\x00" * 12,
        "invalid", "info: n_blocks=max, footer_offset+flen overflows u64 (trap)")
    return cases

    # raw_len=MAX_RAW_LEN with delta mode 0: allocates 256MB before failing length check
    add("ctr_delta_alloc_amplification.ontz",
        ref.make_container([(b"", b"\x00", ref.CODEC_DELTA)], codec=ref.CODEC_DELTA),
        "invalid", "delta mode 0, raw_len=0 (header RawLen reject)") if False else None
    return cases




def gen_raw(outdir):
    """Generic raw payloads for STORE / DELTA / AUTO round-trip and bench tests."""
    cases = []

    def add(name, data, note):
        path = os.path.join(outdir, "raw", name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(data)
        cases.append(dict(name=name, group="raw", path=path, kind="valid", note=note,
                          codec="raw", size=len(data)))

    rng = random.Random(99)
    add("raw_empty.bin", b"", "empty input")
    add("raw_1byte_00.bin", b"\x00", "1 byte 0x00")
    add("raw_1byte_ff.bin", b"\xff", "1 byte 0xff")
    add("raw_allbytes.bin", bytes(range(256)) * 16, "all byte values x16")
    add("raw_zeros_64k.bin", b"\x00" * 65536, "64KB zeros")
    add("raw_repeat_64k.bin", (b"ontzip redteam pattern 0123456789\n" * 2048)[:65536],
        "64KB repeating text")
    add("raw_random_64k.bin", bytes(rng.randrange(256) for _ in range(65536)),
        "64KB random")
    add("raw_ramp_64k.bin", bytes((i * 7 + (i // 251)) % 256 for i in range(65536)),
        "64KB ramp")
    add("raw_text.bin", ("hello ontzip\n" * 1000).encode(), "text 14KB")
    add("raw_1m.bin", bytes(rng.randrange(256) for _ in range(1_000_000)), "1MB random")
    return cases

def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else DEFAULT_OUT
    os.makedirs(outdir, exist_ok=True)
    cases = []
    cases += gen_signal(outdir)
    cases += gen_fastq(outdir)
    cases += gen_bam(outdir)
    cases += gen_ref(outdir)
    cases += gen_vcf(outdir)
    cases += gen_pod5(outdir)
    cases += gen_container(outdir)
    cases += gen_raw(outdir)
    manifest = os.path.join(outdir, "manifest.json")
    with open(manifest, "w") as f:
        json.dump(cases, f, indent=1)
    by_group = {}
    for c in cases:
        by_group.setdefault(c["group"], []).append(c)
    for g, cs in by_group.items():
        kinds = {}
        for c in cs:
            kinds[c["kind"]] = kinds.get(c["kind"], 0) + 1
        print(f"{g}: {len(cs)} cases {kinds} total {sum(c['size'] for c in cs)} bytes")
    print(f"manifest: {manifest}")


if __name__ == "__main__":
    main()
