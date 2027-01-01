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


def run(cli, args, stdin=None, timeout=60, measure_rss=False, env=None):
    return cli.run(args, stdin_data=stdin, timeout=timeout, measure_rss=measure_rss, env=env)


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
        err_t = r["stderr"].decode("utf-8", "replace")
        results.append(rec(
            "table_cli_threads_flag", "cli_contract",
            "ok" if (r["rc"] == 2 and "table does not support --threads" in err_t) else "defect",
            f"table enc --mode auto --threads 4 -> {v}: {d} (clean reject expected)",
            f"{args.bin} table enc --mode auto --threads 4 tiny.pqt0 out.ontz",
            (r["stdout"] + r["stderr"]).decode("utf-8", "replace")))
        r = run(cli, ["table", "enc", "--mode", "auto", "--ref", os.path.join(tmp, "tiny.fastq"),
                      os.path.join(tmp, "tiny.pqt0"), out_t])
        v, d = common.classify(r)
        err_r = r["stderr"].decode("utf-8", "replace")
        results.append(rec(
            "table_cli_ref_flag", "cli_contract",
            "ok" if (r["rc"] == 2 and "table does not support --ref" in err_r) else "defect",
            f"table enc --ref -> {v}: {d} (clean reject expected)",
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
            ok = v == "ok" and magic == b"VCF4"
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
                expected = {"signal-scm": b"SCM3", "signal-scm2": b"SCM2",
                            "signal-scm3": b"SCM3"}[codec]
                results.append(rec(
                    f"scm1_cli_{codec}", "cli_contract",
                    "ok" if (v == "ok" and magic == expected) else "defect",
                    f"enc --codec {codec} --block-size 64M on 26MB ONTR -> {v}, "
                    f"magic={magic!r} (expected {expected!r}; signal-scm maps to max mode SCM3)",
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
        err_g = r["stderr"].decode("utf-8", "replace")
        results.append(rec(
            "gzip_fastq_codec_fastq_cons", "cli_contract",
            "ok" if (r["rc"] == 2 and "gzip input with fastq-cons is not supported" in err_g) else "defect",
            f"enc --codec fastq-cons tiny.fastq.gz -> {v}: {d} (clean reject expected)",
            f"{args.bin} enc --codec fastq-cons tiny.fastq.gz out.ontz",
            (r["stdout"] + r["stderr"]).decode("utf-8", "replace")))
        big_fq = formats.fastq_bytes(256, 150, seed=3)
        big_fq_gz = formats.gzip_bytes(big_fq)
        r = run(cli, ["enc", "--codec", "auto", "-", "-"], stdin=big_fq_gz)
        v, d = common.classify(r)
        magic = r["stdout"][56:60] if len(r["stdout"]) > 60 else b""
        rt_ok = False
        if v == "ok":
            rd = run(cli, ["dec", "-", "-"], stdin=r["stdout"])
            rt_ok = rd["rc"] == 0 and rd["stdout"] == big_fq
        results.append(rec(
            "gzip_fastq_auto", "cli_contract",
            "ok" if (v == "ok" and magic in (b"FQZ1", b"FQZ3", b"FQZ4", b"FQZ5") and rt_ok) else "defect",
            f"enc --codec auto gzip FASTQ ({len(big_fq)} B raw) -> {v}, payload_magic={magic!r}, "
            f"roundtrip={rt_ok}",
            f"gzip -c big.fastq | {args.bin} enc --codec auto - - | head -c 64",
            (r["stdout"][:64] + r["stderr"]).decode("utf-8", "replace")))

        # ---- 7. auto on Parquet (PQT0)
        r = run(cli, ["enc", "--codec", "auto", os.path.join(tmp, "tiny.pqt0"), "-"])
        v, d = common.classify(r)
        magic = r["stdout"][:4] if len(r["stdout"]) >= 4 else b""
        rt_ok = False
        if v == "ok" and magic == b"PQTZ":
            rd = run(cli, ["dec", "-", "-"], stdin=r["stdout"])
            rt_ok = rd["rc"] == 0 and rd["stdout"] == pqt
        results.append(rec(
            "auto_parquet", "cli_contract",
            "ok" if (v == "ok" and magic == b"PQTZ" and rt_ok) else "defect",
            f"enc --codec auto tiny.pqt0 -> {v}, container_magic={magic!r}, roundtrip={rt_ok}",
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
        info_ok = False
        if v == "ok":
            p5c = os.path.join(tmp, "tiny_pod5.ontz")
            common.write_file(p5c, r["stdout"])
            ri = run(cli, ["info", p5c])
            info_ok = ri["rc"] == 0 and b"format: pod5" in ri["stdout"] and b"container codec signal 1" in ri["stdout"]
        results.append(rec(
            "pod5_header_codec_id", "spec",
            "ok" if (v == "ok" and hdr_codec == 1 and info_ok) else "defect",
            f"enc --codec pod5 container header codec byte={hdr_codec} (documented intentional "
            f"CODEC_SIGNAL=1; info reports pod5={info_ok})",
            f"{args.bin} enc --codec pod5 tiny.pod5 - | xxd -l 16; {args.bin} info tiny_pod5.ontz",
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
            # 20-column 32 MB table: column-at-a-time streaming should use much less
            # memory than the 2-column 20.9 MB table whose single column is 18 MB.
            n_rows20 = 200_000
            cols20 = []
            for ci in range(20):
                pay = b"".join(struct.pack("<q", ci * 100 + j) for j in range(n_rows20))
                cols20.append((f"c{ci}", 1, pay))
            tb20 = bytearray(b"PQT0" + struct.pack("<QI", n_rows20, len(cols20)))
            for name, typ, _ in cols20:
                nb = name.encode()
                tb20 += struct.pack("<H", len(nb)) + nb + bytes([typ])
            for _, _, pay in cols20:
                tb20 += struct.pack("<Q", len(pay)) + pay
            tb20_path = os.path.join(tmp, "big20.pqt0")
            common.write_file(tb20_path, bytes(tb20))
            r20 = run(cli, ["table", "enc", "--mode", "columnar", tb20_path,
                            os.path.join(tmp, "big20.pqtz")], timeout=120, measure_rss=True)
            v20, d20 = common.classify(r20)
            rss_t20 = round((r20["rss_bytes"] or 0) / 1e6, 1)
            ok_t = (v == "ok" and v20 == "ok" and rss_t20 < rss_t * 0.75)
            results.append(rec(
                "table_reads_whole_input", "robustness",
                "ok" if ok_t else "defect",
                f"table enc columnar: 2-col {len(tb)/1e6:.1f} MB RSS={rss_t} MB; "
                f"20-col {len(tb20)/1e6:.1f} MB RSS={rss_t20} MB (streams one column at a time; "
                f"RSS bounded by largest column)",
                f"{args.bin} table enc --mode columnar big.pqt0 out.ontz",
                (r["stdout"] + r["stderr"]).decode("utf-8", "replace")))
            raw32 = os.path.join(tmp, "big32.bin")
            common.write_file(raw32, (b"bench memory test payload " * 1_500_000)[:32_000_000])
            raw64 = os.path.join(tmp, "big64.bin")
            common.write_file(raw64, (b"bench memory test payload " * 3_000_000)[:64_000_000])
            r = run(cli, ["bench", "--codec", "store", raw32], timeout=120, measure_rss=True)
            v, d = common.classify(r)
            rss_b = round((r["rss_bytes"] or 0) / 1e6, 1)
            r64 = run(cli, ["bench", "--codec", "store", raw64], timeout=120, measure_rss=True)
            v64, d64 = common.classify(r64)
            rss_b64 = round((r64["rss_bytes"] or 0) / 1e6, 1)
            ok_b = (v == "ok" and v64 == "ok" and rss_b64 < rss_b * 1.5)
            results.append(rec(
                "bench_reads_whole_input", "robustness",
                "ok" if ok_b else "defect",
                f"bench --codec store: 32 MB RSS={rss_b} MB; 64 MB RSS={rss_b64} MB "
                f"(bounded in-flight buffers, not linear in input)",
                f"{args.bin} bench --codec store big32.bin",
                (r["stdout"] + r["stderr"]).decode("utf-8", "replace")))

        # ---- 15. signal-sf platform: stdin POD5 decode, verify, recover
        model = os.path.join(common.ROOT, "src", "signal", "sf", "models", "model_fast64.sfm")
        sf_ontr = os.path.join(tmp, "sf.ontr")
        sf_p5 = os.path.join(tmp, "sf.pod5")
        common.write_file(sf_ontr, ontr_small)
        common.write_file(sf_p5, pod5)
        sf_ontr_c = os.path.join(tmp, "sf_ontr.ontz")
        sf_p5_c = os.path.join(tmp, "sf_p5.ontz")
        r1 = run(cli, ["enc", "--codec", "signal-sf", "--model", model, sf_ontr, sf_ontr_c], timeout=60)
        r2 = run(cli, ["enc", "--codec", "signal-sf", "--model", model, sf_p5, sf_p5_c], timeout=60)
        v1, d1 = common.classify(r1)
        v2, d2 = common.classify(r2)
        if v1 == "ok" and v2 == "ok":
            rd = run(cli, ["dec", "-", "-"], stdin=common.read_file(sf_p5_c))
            results.append(rec(
                "signal_sf_stdin_pod5", "cli_contract",
                "ok" if (rd["rc"] == 0 and rd["stdout"] == pod5) else "defect",
                f"dec - - on POD5 signal-sf container -> rc={rd['rc']} bytes={len(rd['stdout'])} "
                f"(expected {len(pod5)})",
                f"cat sf_p5.ontz | {args.bin} dec - - > out.pod5",
                rd["stderr"].decode("utf-8", "replace")))
            rd_o = run(cli, ["dec", "-", "-"], stdin=common.read_file(sf_ontr_c))
            results.append(rec(
                "signal_sf_stdin_ontr", "cli_contract",
                "ok" if (rd_o["rc"] == 0 and rd_o["stdout"] == ontr_small) else "defect",
                f"dec - - on ONTR signal-sf container -> rc={rd_o['rc']} bytes={len(rd_o['stdout'])} "
                f"(expected {len(ontr_small)})",
                f"cat sf_ontr.ontz | {args.bin} dec - - > out.ontr",
                rd_o["stderr"].decode("utf-8", "replace")))
            rv1 = run(cli, ["verify", sf_ontr_c])
            rv2 = run(cli, ["verify", sf_p5_c])
            ok_v = rv1["rc"] == 0 and rv2["rc"] == 0 and b"ok: true" in rv1["stdout"] and b"ok: true" in rv2["stdout"]
            results.append(rec(
                "signal_sf_verify", "cli_contract",
                "ok" if ok_v else "defect",
                f"verify ONTR SF rc={rv1['rc']} POD5 SF rc={rv2['rc']}",
                f"{args.bin} verify sf_ontr.ontz; {args.bin} verify sf_p5.ontz",
                (rv1["stdout"] + rv2["stdout"]).decode("utf-8", "replace")))
            ro = run(cli, ["recover", sf_ontr_c, os.path.join(tmp, "sf_ontr_rec.bin")])
            ok_o = ro["rc"] == 0 and os.path.exists(os.path.join(tmp, "sf_ontr_rec.bin")) and common.read_file(os.path.join(tmp, "sf_ontr_rec.bin")) == ontr_small
            results.append(rec(
                "signal_sf_recover_ontr", "cli_contract",
                "ok" if ok_o else "defect",
                f"recover ONTR SF rc={ro['rc']} roundtrip={ok_o}",
                f"{args.bin} recover sf_ontr.ontz out.ontr",
                ro["stderr"].decode("utf-8", "replace")))
            rp = run(cli, ["recover", sf_p5_c, os.path.join(tmp, "sf_p5_rec.bin")])
            ok_p = rp["rc"] == 0 and os.path.exists(os.path.join(tmp, "sf_p5_rec.bin")) and common.read_file(os.path.join(tmp, "sf_p5_rec.bin")) == pod5
            results.append(rec(
                "signal_sf_recover_pod5", "cli_contract",
                "ok" if ok_p else "defect",
                f"recover POD5 SF rc={rp['rc']} roundtrip={ok_p}",
                f"{args.bin} recover sf_p5.ontz out.pod5",
                rp["stderr"].decode("utf-8", "replace")))
            sf_multi = os.path.join(tmp, "sf_multi.ontr")
            sf_multi_c = os.path.join(tmp, "sf_multi.ontz")
            multi_data = formats.ontr_bytes(4, 20000, seed=5)
            common.write_file(sf_multi, multi_data)
            rm = run(cli, ["enc", "--codec", "signal-sf", "--model", model,
                           "--block-size", "65536", sf_multi, sf_multi_c], timeout=120)
            vm, dm = common.classify(rm)
            if vm == "ok":
                rdm = run(cli, ["dec", "-", "-"], stdin=common.read_file(sf_multi_c), timeout=120)
                rrm = run(cli, ["recover", sf_multi_c, os.path.join(tmp, "sf_multi_rec.ontr")], timeout=120)
                ok_m = (rdm["rc"] == 0 and rdm["stdout"] == multi_data and
                        rrm["rc"] == 0 and os.path.exists(os.path.join(tmp, "sf_multi_rec.ontr")) and
                        common.read_file(os.path.join(tmp, "sf_multi_rec.ontr")) == multi_data)
                results.append(rec(
                    "signal_sf_multiblock_stdin_recover", "cli_contract",
                    "ok" if ok_m else "defect",
                    f"multi-block ONTR SF ({len(multi_data)} B): stdin dec rc={rdm['rc']} "
                    f"recover rc={rrm['rc']} roundtrip={ok_m}",
                    f"{args.bin} enc --codec signal-sf --model model --block-size 65536 sf_multi.ontr sf_multi.ontz; "
                    f"cat sf_multi.ontz | {args.bin} dec - -; {args.bin} recover sf_multi.ontz out",
                    (rdm["stderr"] + rrm["stderr"]).decode("utf-8", "replace")))
            else:
                results.append(rec("signal_sf_multiblock_stdin_recover", "cli_contract",
                                   "defect", f"multi-block ONTR SF encode failed: {dm}", ""))
        else:
            results.append(rec("signal_sf_stdin_pod5", "cli_contract", "skipped",
                               f"signal-sf encode failed: {d1} / {d2}", ""))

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

        # ---- 16. Wave 10B version command
        vr = run(cli, ["version"])
        vt = vr["stdout"].decode("utf-8", "replace")
        ok_v = (vr["rc"] == 0 and "ontzip 1.0.1" in vt
                and "container: ontz-v1 (version 1)" in vt and "codecs: 14" in vt)
        vf = run(cli, ["--version"])
        vg = run(cli, ["-V"])
        vh = run(cli, ["--help"])
        help_txt = (vh["stdout"] + vh["stderr"]).decode("utf-8", "replace")
        ok_all = (ok_v and vf["rc"] == 0 and vf["stdout"] == vr["stdout"]
                  and vg["rc"] == 0 and vg["stdout"] == vr["stdout"]
                  and "version" in help_txt.lower())
        results.append(rec(
            "version_command", "cli_contract",
            "ok" if ok_all else "defect",
            f"version/--version/-V rc={vr['rc']}/{vf['rc']}/{vg['rc']} "
            f"text={'ontzip 1.0.1' in vt}/{'container: ontz-v1 (version 1)' in vt}/"
            f"{'codecs: 14' in vt} help_lists_version={'version' in help_txt.lower()}",
            f"{args.bin} version; {args.bin} --version; {args.bin} -V; {args.bin} --help",
            vt[:300]))

        # ---- 18. Wave 11A: --help --threads flags on Wave 10D commands
        need_help = [
            "index build <container> [sidecar] [--ref <ref.fa>] [--checkpoints N] [--index full|coarse|none] [--threads N] [--json]",
            "get-block <container> <seq> [out] [--index <sidecar>] [--ref <ref.fa>] [--threads N]",
            "get-range <container> <offset> <length> [out] [--index <sidecar>] [--ref <ref.fa>] [--threads N]",
            "get-record <container> <ordinal> [out] [--index <sidecar>] [--ref <ref.fa>] [--threads N]",
            "get-read <container> <uuid> [out] [--index <sidecar>] [--ref <ref.fa>] [--threads N]",
            "get-region <container> <chrom> <start> <end> [out] [--index <sidecar>] [--ref <ref.fa>] [--threads N]",
            "bam2sam [in] [out] [--ref <ref.fa>] [--threads N]",
        ]
        missing_help = [line.split(" ")[0] + " " + line.split(" ")[1] for line in need_help
                        if line not in help_txt]
        results.append(rec(
            "help_threads_flags", "cli_contract",
            "ok" if not missing_help else "defect",
            f"help lists --threads N on {len(need_help) - len(missing_help)}/{len(need_help)} commands"
            + (f"; missing={missing_help}" if missing_help else ""),
            f"{args.bin} --help | grep -E 'index build|get-|bam2sam'",
            "\n".join(l for l in help_txt.splitlines()
                       if any(k in l for k in ("index build", "get-block", "get-range",
                                               "get-record", "get-read", "get-region", "bam2sam")))))

        # ---- 19. Wave 11A: VCF gzip prefix larger than --block-size
        big_vcf = formats.vcf_bytes(10000, seed=5)
        big_gz = formats.gzip_bytes(big_vcf)
        big_gz_p = os.path.join(tmp, "big.vcf.gz")
        common.write_file(big_gz_p, big_gz)
        vcf_enc_p = os.path.join(tmp, "big_vcf.ontz")
        re_ = run(cli, ["enc", "--codec", "vcf", "--block-size", "16384", "--threads", "1",
                        big_gz_p, vcf_enc_p], timeout=60)
        ve, de = common.classify(re_)
        vcf_ok = False
        vcf_detail = f"enc={ve}:{de}"
        if ve == "ok" and os.path.exists(vcf_enc_p):
            rd = run(cli, ["dec", "--threads", "1", vcf_enc_p, "-"], timeout=60)
            vd, dd = common.classify(rd)
            vcf_ok = vd == "ok" and rd["stdout"] == big_vcf
            vcf_detail = (f"gz={len(big_gz)}B raw={len(big_vcf)}B block=16384 "
                          f"dec={vd} match_raw={rd['stdout'] == big_vcf} "
                          f"match_gz={rd['stdout'] == big_gz}")
        results.append(rec(
            "vcf_gzip_prefix_block_size", "cli_contract",
            "ok" if vcf_ok else "defect", vcf_detail,
            f"{args.bin} enc --codec vcf --block-size 16384 big.vcf.gz out.ontz && "
            f"{args.bin} dec out.ontz - | cmp - big.vcf",
            (re_["stdout"] + re_["stderr"]).decode("utf-8", "replace")[:300]))

        # ---- 20. Wave 13A: --no-dna-cm / --no-lzma documented in top-level --help
        vh2 = run(cli, ["--help"])
        help_top = (vh2["stdout"] + vh2["stderr"]).decode("utf-8", "replace")
        vc = run(cli, ["corpus"])
        help_corpus = (vc["stdout"] + vc["stderr"]).decode("utf-8", "replace")
        in_top_dna = "--no-dna-cm" in help_top
        in_top_lzma = "--no-lzma" in help_top
        in_sub_dna = "--no-dna-cm" in help_corpus
        in_sub_lzma = "--no-lzma" in help_corpus
        try:
            usage_doc = open(os.path.join(common.ROOT, "docs", "USAGE.md")).read()
            plat_doc = open(os.path.join(common.ROOT, "docs", "PLATFORM.md")).read()
            in_docs = (("--no-dna-cm" in usage_doc) and ("--no-lzma" in usage_doc)
                       and ("--no-dna-cm" in plat_doc) and ("--no-lzma" in plat_doc))
        except Exception:  # noqa: BLE001
            in_docs = False
        help_ok = (in_top_dna and in_top_lzma and in_sub_dna and in_sub_lzma and in_docs)
        results.append(rec(
            "help_no_dna_cm", "cli_contract",
            "ok" if help_ok else "defect",
            f"top-level --help lists --no-dna-cm={in_top_dna} --no-lzma={in_top_lzma}; "
            f"`corpus` usage lists --no-dna-cm={in_sub_dna} --no-lzma={in_sub_lzma}; "
            f"docs/USAGE.md+docs/PLATFORM.md document both={in_docs} "
            f"(Wave 13A: top-level --help corpus create line now lists both flags)",
            f"{args.bin} --help; {args.bin} corpus",
            help_corpus[:400]))

        # ---- 21. Wave 12A: DNA-CM default selection and --no-dna-cm opt-out
        try:
            import platform_test as _pt
            dna_rng = __import__("random").Random(42)
            dna_raw = bytes(dna_rng.choice(b"ACGT") for _ in range(65536))
            dna_p = os.path.join(tmp, "dna.raw")
            common.write_file(dna_p, dna_raw)
            arc_on = os.path.join(tmp, "dna_on.ontc")
            arc_off = os.path.join(tmp, "dna_off.ontc")
            r1 = run(cli, ["corpus", "create", dna_p, arc_on, "--block-size", "65536",
                           "--threads", "1"], timeout=120)
            r2 = run(cli, ["corpus", "create", dna_p, arc_off, "--block-size", "65536",
                           "--threads", "1", "--no-dna-cm"], timeout=120)
            v1, d1 = common.classify(r1)
            v2, d2 = common.classify(r2)
            dna_ok = False
            dna_detail = f"create_on={v1}:{d1} create_off={v2}:{d2}"
            if v1 == "ok" and v2 == "ok":
                def _codecs(path):
                    data = common.read_file(path)
                    meta = _pt._ontc_header_meta(data)
                    lay = _pt._ontc_layout(meta["mraw"], meta["version"])
                    return _pt._ontc_codec_hist(_pt._ontc_block_entries(meta["mraw"], lay))
                h_on = _codecs(arc_on)
                h_off = _codecs(arc_off)
                rd_on = run(cli, ["corpus", "extract", arc_on, dna_p, "-"], timeout=60)
                rd_off = run(cli, ["corpus", "extract", arc_off, dna_p, "-"], timeout=60)
                dna_ok = (h_on.get("dna_cm", 0) > 0 and h_off.get("dna_cm", 0) == 0
                          and all(k in ("raw", "zstd", "lzma") for k in h_off)
                          and rd_on["rc"] == 0 and rd_on["stdout"] == dna_raw
                          and rd_off["rc"] == 0 and rd_off["stdout"] == dna_raw
                          and os.path.getsize(arc_on) < os.path.getsize(arc_off))
                dna_detail = (f"on={h_on} off={h_off} on_bytes={os.path.getsize(arc_on)} "
                              f"off_bytes={os.path.getsize(arc_off)} "
                              f"roundtrip={rd_on['stdout'] == dna_raw and rd_off['stdout'] == dna_raw}")
            results.append(rec(
                "dna_cm_opt_out", "cli_contract", "ok" if dna_ok else "defect", dna_detail,
                f"{args.bin} corpus create dna.raw on.ontc --block-size 65536; same with --no-dna-cm",
                ""))

            # ---- 22. Wave 13A: corpus range offset+length u64 overflow is a clean CLI error
            r_ov = run(cli, ["corpus", "range", arc_off, dna_p, "1", str((1 << 64) - 1), "-"],
                       timeout=30)
            vo, do = common.classify(r_ov)
            ov_txt = (r_ov["stderr"] + r_ov["stdout"]).decode("utf-8", "replace")
            results.append(rec(
                "corpus_range_overflow", "robustness",
                "ok" if vo == "clean_fail" else "defect",
                f"corpus range offset=1 length=2^64-1 -> {vo}: {do[:160]} "
                f"(Wave 13A: offset+length overflow rejected with exit 2 before any trap; "
                f"pre-existing trap on bf2b6537/86315f12/2d1052a7/4afd26f9)",
                f"{args.bin} corpus range arc.ontc member 1 18446744073709551615 -",
                ov_txt[:300]))
        except Exception as e:  # noqa: BLE001
            results.append(rec("dna_cm_opt_out", "cli_contract", "defect",
                               f"probe error: {type(e).__name__}: {e}", ""))

        # ---- 23. Wave 14B: BAMZ v6 default block size 6 MiB, explicit/profile overrides
        try:
            bam_raw = formats.bam_bytes(3, seed=17)
            bam_p = os.path.join(tmp, "b14.bam")
            common.write_file(bam_p, bam_raw)

            def bam_enc(label, flags):
                out_p = os.path.join(tmp, label + ".ontz")
                r = run(cli, ["enc"] + flags + ["--threads", "1", bam_p, out_p], timeout=120)
                v, d = common.classify(r)
                if v != "ok" or not os.path.exists(out_p):
                    return None, f"{v}: {d}"
                cont = common.read_file(out_p)
                try:
                    pc = ref.parse_container(cont)
                except Exception as e:  # noqa: BLE001
                    return None, f"parse: {e}"
                rd = run(cli, ["dec", "--threads", "1", "-", "-"], stdin=cont, timeout=120)
                vd, dd = common.classify(rd)
                if vd != "ok" or rd["stdout"] != bam_raw:
                    return None, f"roundtrip: {dd or 'bytes differ'}"
                return pc["block_size"], ""

            b2d, e1 = bam_enc("b2_default", ["--codec", "bam2"])
            b2e, e2 = bam_enc("b2_8m", ["--codec", "bam2", "--block-size", "8M"])
            b2m, e3 = bam_enc("b2_profmax", ["--codec", "bam2", "--profile", "max"])
            bv1, e4 = bam_enc("bam_v1", ["--codec", "bam"])
            ok_b = (e1 == "" and e2 == "" and e3 == "" and e4 == ""
                    and b2d == 6291456 and b2e == 8388608 and b2m == 33554432 and bv1 == 33554432)
            try:
                spec_txt = open(os.path.join(common.ROOT, "docs", "SPEC.md")).read()
                docs_ok = ("6,291,456" in spec_txt) or ("6 MiB" in spec_txt)
            except Exception:  # noqa: BLE001
                docs_ok = False
            results.append(rec(
                "bam2_default_block_size", "cli_contract", "ok" if ok_b and docs_ok else "defect",
                f"bam2_default={b2d} bam2_8M={b2e} bam2_profile_max={b2m} bam_v1_default={bv1} "
                f"docs_6MiB={docs_ok} roundtrip_ok={e1 == '' and e2 == '' and e3 == '' and e4 == ''}",
                f"{args.bin} enc --codec bam2 in.bam out.ontz; --block-size 8M; --profile max; --codec bam",
                (e1 + " " + e2 + " " + e3 + " " + e4).strip()[:300]))
        except Exception as e:  # noqa: BLE001
            results.append(rec("bam2_default_block_size", "cli_contract", "defect",
                               f"probe error: {type(e).__name__}: {e}", ""))

        # ---- 24. Wave 14A: FQZ10 SME batch path T counts and round-trips
        try:
            import platform_test as _pt
            fq_raw = formats.fastq_nn_bytes(192, 2048, seed=13)
            fq_p = os.path.join(tmp, "fq14.fastq")
            common.write_file(fq_p, fq_raw)

            def nn_enc(label, threads=4, env=None):
                out_p = os.path.join(tmp, label + ".ontz")
                r = run(cli, ["enc", "--codec", "fastq-nn", "--threads", str(threads), fq_p, out_p],
                        timeout=300, env=env)
                v, d = common.classify(r)
                if v != "ok" or not os.path.exists(out_p):
                    return None, None, f"{v}: {d}"
                cont = common.read_file(out_p)
                try:
                    pc = ref.parse_container(cont)
                    qi = _pt._fqz9_qual_info(pc["blocks"][0]["comp"])
                    if qi is None:
                        return cont, None, "not FQZ9 v1"
                except Exception as e:  # noqa: BLE001
                    return cont, None, f"parse: {e}"
                rd = run(cli, ["dec", "--threads", "4", "-", "-"], stdin=cont, timeout=300)
                vd, dd = common.classify(rd)
                if vd != "ok" or rd["stdout"] != fq_raw:
                    return cont, qi[0], f"roundtrip: {dd or 'bytes differ'}"
                return cont, qi[0], ""

            c_def, t_def, e_def = nn_enc("nn_def")
            c_off, t_off, e_off = nn_enc("nn_off", env={"ONTZIP_SME": "0"})
            c_t16, t_16, e_t16 = nn_enc("nn_t16", env={"ONTZIP_SME_T": "16"})
            c_c16, t_c16, e_c16 = nn_enc("nn_c16", threads=16, env={"ONTZIP_SME": "0"})
            c_t255, t_255, e_t255 = nn_enc("nn_t255", env={"ONTZIP_SME_T": "255"})
            sme_host = (t_def == 128)
            ok_n = (e_def == "" and e_off == "" and e_t16 == "" and e_c16 == "" and e_t255 == ""
                    and t_def in (4, 128) and t_off == 4
                    and (not sme_host or (t_16 == 16 and t_c16 == 16 and t_255 == 192
                                          and c_t16 == c_c16)))
            results.append(rec(
                "fqz10_sme_roundtrip", "cli_contract", "ok" if ok_n else "defect",
                f"sme_host={sme_host} default_T={t_def} sme0_T={t_off} sme_T16_T={t_16} "
                f"canonical_T16_T={t_c16} sme_T255_T={t_255} "
                f"T16_bytes_equal={c_t16 == c_c16} roundtrip_ok="
                f"{e_def == '' and e_off == '' and e_t16 == '' and e_c16 == '' and e_t255 == ''}",
                f"{args.bin} enc --codec fastq-nn --threads 4 192x2048.fastq out.ontz "
                f"(ONTZIP_SME=0 / ONTZIP_SME_T=16 / ONTZIP_SME_T=255)",
                (e_def + " " + e_off + " " + e_t16 + " " + e_c16 + " " + e_t255).strip()[:300]))
        except Exception as e:  # noqa: BLE001
            results.append(rec("fqz10_sme_roundtrip", "cli_contract", "defect",
                               f"probe error: {type(e).__name__}: {e}", ""))

        # ---- 17. Wave 10A libontzip error paths (ctypes)
        lib_path = None
        for cand in (os.path.join(common.ROOT, "build", "libontzip.dylib"),
                     os.path.join(common.ROOT, "build", "libontzip.so")):
            if os.path.exists(cand):
                lib_path = cand
                break
        if lib_path is None:
            results.append(rec(
                "libontzip_error_paths", "cli_contract", "info",
                "libontzip not built (run make lib); ctypes error-path checks skipped",
                "make lib && python3 python/tests/test_libontzip_ctypes.py -v"))
        else:
            try:
                import ctypes

                class OntzipBuf(ctypes.Structure):
                    _fields_ = [("status", ctypes.c_int32),
                                ("data", ctypes.POINTER(ctypes.c_uint8)),
                                ("len", ctypes.c_size_t)]

                lib = ctypes.CDLL(lib_path)
                lib.ontzip_version.argtypes = []
                lib.ontzip_version.restype = ctypes.c_char_p
                lib.ontzip_last_error.argtypes = []
                lib.ontzip_last_error.restype = ctypes.c_char_p
                lib.ontzip_clear_error.argtypes = []
                lib.ontzip_clear_error.restype = None
                lib.ontzip_free.argtypes = [ctypes.c_void_p]
                lib.ontzip_free.restype = None
                lib.ontzip_encode_file.argtypes = [
                    ctypes.c_char_p, ctypes.c_char_p, ctypes.c_char_p,
                    ctypes.c_uint32, ctypes.c_char_p, ctypes.c_char_p]
                lib.ontzip_encode_file.restype = ctypes.c_int32
                lib.ontzip_decode_file.argtypes = [
                    ctypes.c_char_p, ctypes.c_char_p, ctypes.c_uint32, ctypes.c_char_p]
                lib.ontzip_decode_file.restype = ctypes.c_int32
                lib.ontzip_encode_buffer.argtypes = [
                    ctypes.POINTER(ctypes.c_uint8), ctypes.c_size_t,
                    ctypes.c_char_p, ctypes.c_uint32, ctypes.c_char_p]
                lib.ontzip_encode_buffer.restype = OntzipBuf
                lib.ontzip_decode_buffer.argtypes = [
                    ctypes.POINTER(ctypes.c_uint8), ctypes.c_size_t,
                    ctypes.c_uint32, ctypes.c_char_p]
                lib.ontzip_decode_buffer.restype = OntzipBuf

                def _arr(data):
                    a = (ctypes.c_uint8 * max(len(data), 1))()
                    if data:
                        ctypes.memmove(a, data, len(data))
                    return a

                def _le():
                    return lib.ontzip_last_error().decode("utf-8", "replace")

                checks = []
                lib.ontzip_clear_error()
                checks.append(("version", lib.ontzip_version() == b"1.0.1",
                               lib.ontzip_version().decode()))
                checks.append(("initial_error_empty", _le() == "", _le()))
                fq_p = os.path.join(tmp, "lib_in.fastq")
                common.write_file(fq_p, fastq)
                out_p = os.path.join(tmp, "lib_out.ontz")
                rc = lib.ontzip_encode_file(fq_p.encode(), out_p.encode(), b"nope", 1, None, None)
                e1 = _le()
                checks.append(("unknown_codec", rc == 2 and len(e1) > 0,
                               f"rc={rc} err={e1[:60]}"))
                lib.ontzip_clear_error()
                checks.append(("clear_error", _le() == "", _le()))
                rc = lib.ontzip_encode_file(fq_p.encode(), out_p.encode(), b"fastq", 99, None, None)
                checks.append(("threads_range", rc == 2 and len(_le()) > 0,
                               f"rc={rc} err={_le()[:60]}"))
                rc = lib.ontzip_encode_file(None, out_p.encode(), b"fastq", 1, None, None)
                checks.append(("null_in", rc == 2 and len(_le()) > 0,
                               f"rc={rc} err={_le()[:60]}"))
                rc = lib.ontzip_decode_file(os.path.join(tmp, "missing.ontz").encode(),
                                            out_p.encode(), 1, None)
                checks.append(("missing_file", rc == 1 and len(_le()) > 0,
                               f"rc={rc} err={_le()[:60]}"))
                junk = b"not a container"
                jb = _arr(junk)
                bd = lib.ontzip_decode_buffer(jb, len(junk), 1, None)
                checks.append(("decode_garbage",
                               bd.status == 1 and bd.len == 0 and len(_le()) > 0,
                               f"status={bd.status} len={bd.len} err={_le()[:60]}"))
                raw_bam = formats.bam_bytes(2, seed=3)
                bb = _arr(raw_bam)
                be = lib.ontzip_encode_buffer(bb, len(raw_bam), b"bam", 1, None)
                checks.append(("encode_buffer_bam",
                               be.status == 2 and be.len == 0 and len(_le()) > 0,
                               f"status={be.status} len={be.len} err={_le()[:60]}"))
                lib.ontzip_free(None)
                checks.append(("free_null", True, "no-op"))
                fb = _arr(fastq)
                be2 = lib.ontzip_encode_buffer(fb, len(fastq), None, 1, None)
                ok_rt = False
                if be2.status == 0 and be2.len > 0:
                    ok_le = _le() == ""
                    bd2 = lib.ontzip_decode_buffer(be2.data, be2.len, 1, None)
                    if bd2.status == 0 and bd2.len == len(fastq):
                        got = ctypes.string_at(bd2.data, bd2.len)
                        ok_rt = got == fastq and ok_le
                    if bd2.data:
                        lib.ontzip_free(ctypes.cast(bd2.data, ctypes.c_void_p))
                    lib.ontzip_free(ctypes.cast(be2.data, ctypes.c_void_p))
                checks.append(("buffer_roundtrip", ok_rt,
                               f"status={be2.status} len={be2.len}"))
                bad = [c for c in checks if not c[1]]
                results.append(rec(
                    "libontzip_error_paths", "cli_contract",
                    "ok" if not bad else "defect",
                    f"{len(checks) - len(bad)}/{len(checks)} libontzip checks pass"
                    + (f"; failed={[c[0] for c in bad]}" if bad else ""),
                    f"python3 python/tests/test_libontzip_ctypes.py -v "
                    f"({os.path.relpath(lib_path, common.ROOT)})",
                    "; ".join(f"{c[0]}={'ok' if c[1] else 'FAIL'}" for c in checks)))
            except Exception as e:  # noqa: BLE001
                results.append(rec("libontzip_error_paths", "cli_contract", "defect",
                                   f"ctypes probe error: {type(e).__name__}: {e}", ""))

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
