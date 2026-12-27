#!/usr/bin/env python3
"""Audit-finding regression probes (Captain routing audit, 2026-12-27).

Exercises every reliability/robustness item routed from the Stage A audit against
the current build and records whether it is a real defect, with a copy-pasteable
repro command and the observed output.

Usage: audit_probe.py [--bin PATH] [--out results/audit_probe.json] [--quick]
"""
import argparse
import gzip
import io
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import common
import formats
import ref

try:
    import numpy as np
except Exception:
    np = None


def rec(name, category, status, detail, repro, output=""):
    return dict(name=name, category=category, status=status, detail=detail,
                repro=repro, output=output[:600])


def run(cli, args, stdin=None, timeout=60, measure_rss=False):
    return cli.run(args, stdin_data=stdin, timeout=timeout, measure_rss=measure_rss)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default=common.DEFAULT_BIN)
    ap.add_argument("--out", default=os.path.join(common.PKG, "results", "audit_probe.json"))
    ap.add_argument("--quick", action="store_true")
    args = ap.parse_args()
    cli = common.Cli(args.bin, timeout=60)
    tmp = common.tmpdir("rt4-audit-")
    results = []
    try:
        # fixtures
        fastq = formats.fastq_bytes(4, 64, seed=3)
        fastq_gz = formats.gzip_bytes(fastq)
        vcf = formats.vcf_bytes(5, seed=3)
        vcf_gz = formats.gzip_bytes(vcf)
        bam = formats.bam_bytes(3, seed=3)
        pqt = formats.pqt0_bytes(16)
        pod5 = formats.pod5_bytes()
        ontr_small = formats.ontr_bytes(2, 16, seed=3)
        for nm, data in [("tiny.fastq", fastq), ("tiny.fastq.gz", fastq_gz),
                         ("tiny.vcf", vcf), ("tiny.vcf.gz", vcf_gz), ("tiny.bam", bam),
                         ("tiny.pqt0", pqt), ("tiny.pod5", pod5), ("tiny.ontr", ontr_small)]:
            common.write_file(os.path.join(tmp, nm), data)

        # ---- 1. table CLI ignores --threads / --ref; --mode sam silently auto
        out_t = os.path.join(tmp, "t.ontz")
        r = run(cli, ["table", "enc", "--mode", "auto", "--threads", "4",
                      os.path.join(tmp, "tiny.pqt0"), out_t])
        v, d = common.classify(r)
        results.append(rec(
            "table_cli_threads_flag", "cli_contract",
            "defect" if v != "ok" else "ok",
            f"table enc --mode auto --threads 4 -> {v}: {d}",
            f"{args.bin} table enc --mode auto --threads 4 tiny.pqt0 out.ontz",
            (r["stdout"] + r["stderr"]).decode("utf-8", "replace")))
        r = run(cli, ["table", "enc", "--mode", "auto", "--ref", os.path.join(tmp, "tiny.fastq"),
                      os.path.join(tmp, "tiny.pqt0"), out_t])
        v, d = common.classify(r)
        results.append(rec(
            "table_cli_ref_flag", "cli_contract",
            "defect" if v != "ok" else "ok",
            f"table enc --ref -> {v}: {d}",
            f"{args.bin} table enc --mode auto --ref ref.fa tiny.pqt0 out.ontz",
            (r["stdout"] + r["stderr"]).decode("utf-8", "replace")))
        r = run(cli, ["table", "enc", "--mode", "sam", os.path.join(tmp, "tiny.pqt0"),
                      os.path.join(tmp, "t_sam.ontz")])
        v, d = common.classify(r)
        results.append(rec(
            "table_cli_unknown_mode", "cli_contract",
            "defect" if v == "ok" else "ok",
            f"table enc --mode sam -> {v} (unknown mode silently accepted as auto?)",
            f"{args.bin} table enc --mode sam tiny.pqt0 out.ontz",
            (r["stdout"] + r["stderr"]).decode("utf-8", "replace")))

        # ---- 2. bench stdin for bam / vcf / bam2 / fastq-cons
        for codec, data, nm in [("bam", bam, "tiny.bam"), ("vcf", vcf, "tiny.vcf"),
                                ("bam2", bam, "tiny.bam"), ("fastq-cons", fastq, "tiny.fastq")]:
            r = run(cli, ["bench", "--codec", codec, "-"], stdin=data, timeout=60)
            v, d = common.classify(r)
            results.append(rec(
                f"bench_stdin_{codec}", "cli_contract",
                "defect" if v != "ok" else "ok",
                f"bench --codec {codec} - (stdin) -> {v}: {d}",
                f"cat {nm} | {args.bin} bench --codec {codec} -",
                (r["stdout"] + r["stderr"]).decode("utf-8", "replace")))
        # bench --breakdown on bam/vcf/pod5
        for codec, nm in [("store", "tiny.fastq"), ("bam", "tiny.bam"), ("vcf", "tiny.vcf"),
                          ("pod5", "tiny.pod5")]:
            r = run(cli, ["bench", "--codec", codec, "--breakdown", os.path.join(tmp, nm)],
                    timeout=60)
            v, d = common.classify(r)
            has_breakdown = b"breakdown" in r["stdout"].lower() or b"stage" in r["stdout"].lower()
            results.append(rec(
                f"bench_breakdown_{codec}", "cli_contract",
                "defect" if (v != "ok" or (codec != "store" and not has_breakdown)) else "ok",
                f"bench --codec {codec} --breakdown -> {v}, breakdown_output={has_breakdown}: {d}",
                f"{args.bin} bench --codec {codec} --breakdown {nm}",
                (r["stdout"] + r["stderr"]).decode("utf-8", "replace")))

        # ---- 3. pod5-to-ontr dispatch
        p5 = os.path.join(tmp, "tiny.pod5")
        ontr_out = os.path.join(tmp, "from_pod5.ontr")
        r = run(cli, ["pod5-to-ontr", p5, ontr_out, "--stride", "2", "--limit", "1"])
        v, d = common.classify(r)
        ok_ontr = False
        if v == "ok" and os.path.exists(ontr_out):
            try:
                ref.parse_ontr(common.read_file(ontr_out))
                ok_ontr = True
            except Exception:
                pass
        results.append(rec(
            "pod5_to_ontr_dispatch", "cli_contract",
            "ok" if ok_ontr else "defect",
            f"pod5-to-ontr --stride 2 --limit 1 -> {v}, valid_ontr={ok_ontr}: {d}",
            f"{args.bin} pod5-to-ontr tiny.pod5 out.ontr --stride 2 --limit 1",
            (r["stdout"] + r["stderr"]).decode("utf-8", "replace")))
        r = run(cli, ["pod5-to-ontr", p5, p5])
        v, d = common.classify(r)
        results.append(rec(
            "pod5_to_ontr_samefile", "cli_contract",
            "ok" if v != "ok" else "defect",
            f"pod5-to-ontr same-file -> {v}: {d}",
            f"{args.bin} pod5-to-ontr tiny.pod5 tiny.pod5",
            (r["stdout"] + r["stderr"]).decode("utf-8", "replace")))

        # ---- 4. auto on VCF (plain + gzip)
        for nm in ("tiny.vcf", "tiny.vcf.gz"):
            r = run(cli, ["enc", "--codec", "auto", os.path.join(tmp, nm), "-"])
            v, d = common.classify(r)
            magic = r["stdout"][56:60] if len(r["stdout"]) > 60 else b""
            ok = v == "ok" and magic in (b"VCF1", b"VCFR")
            results.append(rec(
                f"auto_vcf_{nm.replace('.', '_')}", "cli_contract",
                "ok" if ok else "defect",
                f"enc --codec auto {nm} -> {v}, payload_magic={magic!r}",
                f"{args.bin} enc --codec auto {nm} - | head -c 64",
                (r["stdout"][:64] + r["stderr"]).decode("utf-8", "replace")))

        # ---- 5. SCM1 CLI reachability (64M block on >=25MB ONTR)
        if np is not None and not args.quick:
            # 64 reads x 400k samples = 25.6M samples (51.2 MB raw): 8M blocks stay
            # below SCM_MIN_BLOCK (25,165,824), 64M block is above it.
            rng = np.random.default_rng(5)
            reads = []
            for r in range(64):
                vals = np.clip(np.cumsum(rng.integers(-8, 9, size=400_000, dtype=np.int64)),
                               -32768, 32767).astype("<i2")
                reads.append(ref.ontr_read(read_id=bytes([r % 256]) * 16, channel=r + 1,
                                           samples=vals.tobytes()))
            big_ontr = ref.ontr_file(reads)
            big_path = os.path.join(tmp, "big.ontr")
            common.write_file(big_path, big_ontr)
            for codec in ("signal-scm", "signal-scm2", "signal-scm3"):
                r = run(cli, ["enc", "--codec", codec, "--block-size", "64M",
                              "--threads", "1", big_path, "-"], timeout=180)
                v, d = common.classify(r)
                magic = r["stdout"][56:60] if len(r["stdout"]) > 60 else b""
                expected = {"signal-scm": b"SCM1", "signal-scm2": b"SCM2",
                            "signal-scm3": b"SCM3"}[codec]
                results.append(rec(
                    f"scm1_cli_{codec}", "cli_contract",
                    "ok" if (v == "ok" and magic == expected) else "defect",
                    f"enc --codec {codec} --block-size 64M on 26MB ONTR -> {v}, "
                    f"magic={magic!r} (expected {expected!r})",
                    f"{args.bin} enc --codec {codec} --block-size 64M big.ontr - | head -c 64",
                    (r["stdout"][:64] + r["stderr"]).decode("utf-8", "replace")))
            # signal-scm at 8M -> SEDG (documented)
            r = run(cli, ["enc", "--codec", "signal-scm", "--block-size", "8M",
                          "--threads", "1", big_path, "-"], timeout=180)
            v, d = common.classify(r)
            magic = r["stdout"][56:60] if len(r["stdout"]) > 60 else b""
            results.append(rec(
                "scm1_cli_signal_scm_8m", "cli_contract",
                "ok" if (v == "ok" and magic == b"SEDG") else "defect",
                f"enc --codec signal-scm --block-size 8M -> {v}, magic={magic!r} (expected SEDG)",
                f"{args.bin} enc --codec signal-scm --block-size 8M big.ontr - | head -c 64",
                (r["stdout"][:64] + r["stderr"]).decode("utf-8", "replace")))

        # ---- 6. gzip FASTQ handling
        r = run(cli, ["enc", "--codec", "fastq", os.path.join(tmp, "tiny.fastq.gz"), "-"])
        v, d = common.classify(r)
        results.append(rec(
            "gzip_fastq_codec_fastq", "cli_contract",
            "defect" if v != "ok" else "ok",
            f"enc --codec fastq tiny.fastq.gz -> {v}: {d}",
            f"{args.bin} enc --codec fastq tiny.fastq.gz out.ontz",
            (r["stdout"] + r["stderr"]).decode("utf-8", "replace")))
        r = run(cli, ["enc", "--codec", "fastq-cons", os.path.join(tmp, "tiny.fastq.gz"), "-"])
        v, d = common.classify(r)
        results.append(rec(
            "gzip_fastq_codec_fastq_cons", "cli_contract",
            "defect" if v != "ok" else "ok",
            f"enc --codec fastq-cons tiny.fastq.gz -> {v}: {d}",
            f"{args.bin} enc --codec fastq-cons tiny.fastq.gz out.ontz",
            (r["stdout"] + r["stderr"]).decode("utf-8", "replace")))
        r = run(cli, ["enc", "--codec", "auto", os.path.join(tmp, "tiny.fastq.gz"), "-"])
        v, d = common.classify(r)
        magic = r["stdout"][56:60] if len(r["stdout"]) > 60 else b""
        results.append(rec(
            "gzip_fastq_auto", "cli_contract",
            "defect" if (v == "ok" and magic not in (b"FQZ1", b"FQZ3", b"FQZ4", b"FQZ5")) else "ok",
            f"enc --codec auto tiny.fastq.gz -> {v}, payload_magic={magic!r} "
            f"(store/delta fallback, not FASTQ)",
            f"{args.bin} enc --codec auto tiny.fastq.gz - | head -c 64",
            (r["stdout"][:64] + r["stderr"]).decode("utf-8", "replace")))

        # ---- 7. auto on Parquet (PQT0)
        r = run(cli, ["enc", "--codec", "auto", os.path.join(tmp, "tiny.pqt0"), "-"])
        v, d = common.classify(r)
        magic = r["stdout"][56:60] if len(r["stdout"]) > 60 else b""
        results.append(rec(
            "auto_parquet", "cli_contract",
            "defect" if (v == "ok" and magic not in (b"PQT1", b"PQTZ")) else "ok",
            f"enc --codec auto tiny.pqt0 -> {v}, payload_magic={magic!r} (store fallback)",
            f"{args.bin} enc --codec auto tiny.pqt0 - | head -c 64",
            (r["stdout"][:64] + r["stderr"]).decode("utf-8", "replace")))

        # ---- 8. failed enc leaves partial output (truncated ONTR after many reads)
        reads = [ref.ontr_read(read_id=bytes([i % 256]) * 16, channel=1,
                               samples=formats._i16([i % 100] * 1000)) for i in range(200)]
        trunc_ontr = ref.ontr_file(reads)[:-500]
        trunc_path = os.path.join(tmp, "trunc.ontr")
        common.write_file(trunc_path, trunc_ontr)
        part = os.path.join(tmp, "partial.ontz")
        r = run(cli, ["enc", "--codec", "signal", "--block-size", "64K", trunc_path, part],
                timeout=60)
        v, d = common.classify(r)
        partial_size = os.path.getsize(part) if os.path.exists(part) else 0
        results.append(rec(
            "failed_enc_partial_output", "robustness",
            "defect" if (v != "ok" and partial_size > 0) else "ok",
            f"failed enc (truncated ONTR {len(trunc_ontr)} B) -> {v}; output file "
            f"exists={os.path.exists(part)} size={partial_size} B",
            f"{args.bin} enc --codec signal --block-size 64K trunc.ontr partial.ontz; "
            f"ls -l partial.ontz",
            (r["stdout"] + r["stderr"]).decode("utf-8", "replace")))

        # ---- 9. POD5 header codec ID
        r = run(cli, ["enc", "--codec", "pod5", os.path.join(tmp, "tiny.pod5"), "-"])
        v, d = common.classify(r)
        hdr_codec = r["stdout"][5] if len(r["stdout"]) > 5 else None
        results.append(rec(
            "pod5_header_codec_id", "spec",
            "defect" if (v == "ok" and hdr_codec != 4) else "ok",
            f"enc --codec pod5 container header codec byte={hdr_codec} (CODEC_POD5=4; "
            f"1=SIGNAL)",
            f"{args.bin} enc --codec pod5 tiny.pod5 - | xxd -l 16",
            (r["stdout"][:16] + r["stderr"]).decode("utf-8", "replace")))

        # ---- 10. oversized BAM record: encode then decode fails?
        if not args.quick:
            # BAM record with 5 MB aux blob -> raw record > block_size + 4 MiB at 1 KiB blocks
            blob = b"\x00" * 5_000_000
            aux = b"ZZ" + b"B" + b"C" + struct.pack("<I", len(blob)) + blob
            text = b"@HD\tVN:1.6\n@SQ\tSN:chr1\tLN:1000\n"
            big_bam = formats.bam_header(text, [(b"chr1", 1000)]) + formats.bam_record(
                0, 10, 60, 0, -1, -1, 0, b"bigrec", [(4, 0)], b"ACGT", b"IIII", aux=aux)
            bam_path = os.path.join(tmp, "oversized.bam")
            common.write_file(bam_path, big_bam)
            enc_p = os.path.join(tmp, "oversized_bam.ontz")
            r = run(cli, ["enc", "--codec", "bam", "--block-size", "1024", bam_path, enc_p],
                    timeout=120)
            v, d = common.classify(r)
            dec_v, dec_d = "not_run", ""
            if v == "ok" and os.path.exists(enc_p):
                rd = run(cli, ["dec", enc_p, os.path.join(tmp, "oversized_bam.out")], timeout=120)
                dec_v, dec_d = common.classify(rd)
            results.append(rec(
                "oversized_bam_record", "robustness",
                "defect" if (v == "ok" and dec_v != "ok") else "ok",
                f"enc oversized BAM (5MB aux) -> {v}; dec -> {dec_v}: {dec_d}",
                f"{args.bin} enc --codec bam --block-size 1024 oversized.bam o.ontz && "
                f"{args.bin} dec o.ontz out.bam",
                (r["stderr"] + rd["stderr"] if v == "ok" else r["stderr"]).decode("utf-8", "replace")))

            # VCF single line > block_size + 4 MiB
            hdr = (b"##fileformat=VCFv4.2\n##contig=<ID=chr1,length=1000>\n"
                   b"##INFO=<ID=DP,Number=1,Type=Integer,Description=\"Depth\">\n"
                   b"#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\n")
            big_info = b"DP=" + b"9" * 5_000_000
            big_vcf = hdr + b"chr1\t10\t.\tA\tG\t50\tPASS\t" + big_info + b"\n"
            vcf_path = os.path.join(tmp, "oversized.vcf")
            common.write_file(vcf_path, big_vcf)
            enc_p = os.path.join(tmp, "oversized_vcf.ontz")
            r = run(cli, ["enc", "--codec", "vcf", "--block-size", "1024", vcf_path, enc_p],
                    timeout=120)
            v, d = common.classify(r)
            dec_v, dec_d = "not_run", ""
            if v == "ok" and os.path.exists(enc_p):
                rd = run(cli, ["dec", enc_p, os.path.join(tmp, "oversized_vcf.out")], timeout=120)
                dec_v, dec_d = common.classify(rd)
            results.append(rec(
                "oversized_vcf_record", "robustness",
                "defect" if (v == "ok" and dec_v != "ok") else "ok",
                f"enc oversized VCF line (5MB INFO) -> {v}; dec -> {dec_v}: {dec_d}",
                f"{args.bin} enc --codec vcf --block-size 1024 oversized.vcf o.ontz && "
                f"{args.bin} dec o.ontz out.vcf",
                (r["stderr"] + rd["stderr"] if v == "ok" else r["stderr"]).decode("utf-8", "replace")))

        # ---- 11. POD5 single read > ~33.5M samples
        if np is not None and not args.quick:
            n = 34_000_000
            rng = np.random.default_rng(6)
            vals = np.clip(np.cumsum(rng.integers(-8, 9, size=n, dtype=np.int64)),
                           -2048, 2047).astype(np.int16)
            try:
                p5_big = formats.pod5_bytes([vals.tolist()])
                p5_path = os.path.join(tmp, "big_read.pod5")
                common.write_file(p5_path, p5_big)
                r = run(cli, ["enc", "--codec", "pod5", p5_path, os.path.join(tmp, "big.pod5.ontz")],
                        timeout=180)
                v, d = common.classify(r)
                results.append(rec(
                    "pod5_single_read_34m", "robustness",
                    "defect" if v != "ok" else "ok",
                    f"enc --codec pod5 single read 34M samples -> {v}: {d}",
                    f"{args.bin} enc --codec pod5 big_read.pod5 out.ontz",
                    (r["stdout"] + r["stderr"]).decode("utf-8", "replace")))
            except Exception as e:
                results.append(rec("pod5_single_read_34m", "robustness", "skipped",
                                   f"could not build 34M-sample POD5: {e}", ""))

        # ---- 12. encode batch memory scales with --threads (BAM/VCF)
        if np is not None and not args.quick:
            # 16 MB BAM -> 16 blocks at 1M; compare RSS at threads 4 vs 64
            bam_big = bytearray(formats.bam_header(b"@HD\tVN:1.6\n@SQ\tSN:chr1\tLN:1000000\n",
                                                   [(b"chr1", 1_000_000)]))
            rng = __import__("random").Random(31)
            i = 0
            while len(bam_big) < 16_000_000:
                seq = bytes(rng.choice(b"ACGT") for _ in range(150))
                qual = bytes(rng.randint(20, 40) for _ in range(150))
                bam_big += formats.bam_record(0, (i * 37) % 900_000, 60, 0, -1, -1, 0,
                                              b"r%d" % i, [(150, 0)], seq, qual)
                i += 1
            bam_big_path = os.path.join(tmp, "big16.bam")
            common.write_file(bam_big_path, bytes(bam_big))
            rss = {}
            for th in (4, 64):
                r = run(cli, ["enc", "--codec", "bam", "--block-size", "1M", "--threads", str(th),
                              bam_big_path, os.path.join(tmp, f"big16_t{th}.ontz")],
                        timeout=180, measure_rss=True)
                v, d = common.classify(r)
                rss[th] = (v, round((r["rss_bytes"] or 0) / 1e6, 1))
            results.append(rec(
                "bam_encode_batch_threads_rss", "robustness",
                "defect" if (rss[64][0] == "ok" and rss[64][1] > rss[4][1] * 1.5) else "ok",
                f"16MB BAM 1M blocks: enc RSS threads=4 -> {rss[4]}, threads=64 -> {rss[64]}",
                f"{args.bin} enc --codec bam --block-size 1M --threads 64 big16.bam out.ontz",
                ""))
            # VCF 16 MB -> 16 blocks at 1M
            vcf_big = bytearray(b"##fileformat=VCFv4.2\n##contig=<ID=chr1,length=1000000>\n"
                                b"##INFO=<ID=DP,Number=1,Type=Integer,Description=\"Depth\">\n"
                                b"#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\n")
            pos = 0
            while len(vcf_big) < 16_000_000:
                pos += 3
                vcf_big += b"chr1\t%d\t.\tA\tG\t50\tPASS\tDP=20\n" % pos
            vcf_big_path = os.path.join(tmp, "big16.vcf")
            common.write_file(vcf_big_path, bytes(vcf_big))
            rss = {}
            for th in (4, 64):
                r = run(cli, ["enc", "--codec", "vcf", "--block-size", "1M", "--threads", str(th),
                              vcf_big_path, os.path.join(tmp, f"big16v_t{th}.ontz")],
                        timeout=180, measure_rss=True)
                v, d = common.classify(r)
                rss[th] = (v, round((r["rss_bytes"] or 0) / 1e6, 1))
            results.append(rec(
                "vcf_encode_batch_threads_rss", "robustness",
                "defect" if (rss[64][0] == "ok" and rss[64][1] > rss[4][1] * 1.5) else "ok",
                f"16MB VCF 1M blocks: enc RSS threads=4 -> {rss[4]}, threads=64 -> {rss[64]}",
                f"{args.bin} enc --codec vcf --block-size 1M --threads 64 big16.vcf out.ontz",
                ""))

        # ---- 13. table / bench read whole input (RSS vs input size)
        if not args.quick:
            # 32 MB PQT0 table
            n_rows = 1_000_000
            name_pay = bytearray()
            for i in range(n_rows):
                s = b"row%d" % i
                name_pay += struct.pack("<I", len(s)) + s
            val_pay = b"".join(struct.pack("<q", i) for i in range(n_rows))
            cols = [("name", 0, bytes(name_pay)), ("value", 1, val_pay)]
            tb = bytearray(b"PQT0" + struct.pack("<QI", n_rows, len(cols)))
            for name, typ, _ in cols:
                nb = name.encode()
                tb += struct.pack("<H", len(nb)) + nb + bytes([typ])
            for _, _, pay in cols:
                tb += struct.pack("<Q", len(pay)) + pay
            tb_path = os.path.join(tmp, "big.pqt0")
            common.write_file(tb_path, bytes(tb))
            r = run(cli, ["table", "enc", "--mode", "columnar", tb_path,
                          os.path.join(tmp, "big.pqtz")], timeout=120, measure_rss=True)
            v, d = common.classify(r)
            rss_t = round((r["rss_bytes"] or 0) / 1e6, 1)
            results.append(rec(
                "table_reads_whole_input", "robustness",
                "defect" if (v == "ok" and rss_t > len(tb) / 1e6 * 0.8) else "ok",
                f"table enc columnar on {len(tb)/1e6:.1f} MB PQT0 -> {v}, RSS={rss_t} MB "
                f"(reads whole input into memory)",
                f"{args.bin} table enc --mode columnar big.pqt0 out.ontz",
                (r["stdout"] + r["stderr"]).decode("utf-8", "replace")))
            raw32 = os.path.join(tmp, "big32.bin")
            common.write_file(raw32, (b"bench memory test payload " * 1_500_000)[:32_000_000])
            r = run(cli, ["bench", "--codec", "store", raw32], timeout=120, measure_rss=True)
            v, d = common.classify(r)
            rss_b = round((r["rss_bytes"] or 0) / 1e6, 1)
            results.append(rec(
                "bench_reads_whole_input", "robustness",
                "defect" if (v == "ok" and rss_b > 32 * 0.8) else "ok",
                f"bench --codec store on 32 MB file -> {v}, RSS={rss_b} MB (reads whole input)",
                f"{args.bin} bench --codec store big32.bin",
                (r["stdout"] + r["stderr"]).decode("utf-8", "replace")))

        # ---- 14. auto on tiny FASTQ emits DELTA/STORE (documented behavior?)
        tiny_fq = formats.fastq_bytes(1, 32, seed=4)
        r = run(cli, ["enc", "--codec", "auto", "-", "-"], stdin=tiny_fq)
        v, d = common.classify(r)
        magic = r["stdout"][56:60] if len(r["stdout"]) > 60 else b""
        results.append(rec(
            "auto_tiny_fastq", "info",
            "info",
            f"enc --codec auto tiny FASTQ ({len(tiny_fq)} B) -> {v}, magic={magic!r}",
            f"printf '@r\\nACGT\\n+\\nIIII\\n' | {args.bin} enc --codec auto - - | head -c 64",
            (r["stdout"][:64] + r["stderr"]).decode("utf-8", "replace")))

    finally:
        common.cleanup(tmp)

    counts = {}
    for x in results:
        counts[x["status"]] = counts.get(x["status"], 0) + 1
    out = dict(bin=args.bin, counts=counts, results=results)
    common.write_json(args.out, out)
    for x in results:
        print(f"[{x['status']}] {x['name']}: {x['detail'][:180]}")
    print("counts:", json.dumps(counts, sort_keys=True))
    print("wrote", args.out)
    return 1 if counts.get("defect", 0) else 0


if __name__ == "__main__":
    sys.exit(main())
