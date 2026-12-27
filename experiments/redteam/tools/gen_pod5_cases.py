#!/usr/bin/env python3
"""Generate tiny valid + corrupt .pod5 cases for the red-team suite.

Run with the pod5-enabled venv python:
    ~/.local/ontzip-venv/bin/python gen_pod5_cases.py OUTDIR

Writes files into OUTDIR/pod5/ and prints a JSON list of manifest entries to stdout.
"""
import datetime
import json
import os
import sys
import tempfile
import uuid

import numpy as np
import pod5


def build_pod5(path: str, reads: list[list[int]], compression=None) -> None:
    ri = pod5.RunInfo(
        acquisition_id="redteam", acquisition_start_time=datetime.datetime(2026, 1, 1),
        adc_max=2047, adc_min=-2048, context_tags={}, experiment_name="redteam",
        flow_cell_id="FLOW1", flow_cell_product_code="FLO-PRO114M", protocol_name="proto",
        protocol_run_id="run1", protocol_start_time=datetime.datetime(2026, 1, 1),
        sample_id="sample1", sample_rate=5000, sequencing_kit="SQK-RAD004",
        sequencer_position="1", sequencer_position_type="", software="redteam",
        system_name="test", system_type="test", tracking_id={},
    )
    pore = pod5.Pore(channel=1, well=1, pore_type="not_set")
    cal = pod5.Calibration(offset=0.0, scale=1.0)
    er = pod5.EndReason(reason=pod5.EndReasonEnum.UNKNOWN, forced=False)
    kwargs = {}
    if compression is not None:
        kwargs["signal_compression_type"] = compression
    with pod5.Writer(path, **kwargs) as w:
        for i, samples in enumerate(reads):
            r = pod5.Read(
                read_id=uuid.UUID(int=0x2000 + i), pore=pore, calibration=cal,
                read_number=i + 1, start_sample=0, median_before=100.0,
                end_reason=er, run_info=ri, signal=np.asarray(samples, dtype=np.int16),
            )
            w.add_read(r)


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    d = os.path.join(outdir, "pod5")
    os.makedirs(d, exist_ok=True)
    cases = []

    def add(name, data, kind, note):
        path = os.path.join(d, name)
        with open(path, "wb") as f:
            f.write(data)
        cases.append(dict(name=name, group="pod5", path=path, kind=kind, note=note,
                          codec="pod5", size=len(data)))

    tmpdir = tempfile.mkdtemp(prefix="rt-pod5-")
    try:
        valid = {}
        specs = [
            ("one_read_8", [[100, 101, 99, 100, 102, 98, 100, 100]]),
            ("one_read_1", [[1234]]),
            ("two_reads", [[i * 3 - 20 for i in range(17)], [(i % 50) - 25 for i in range(300)]]),
            ("multi_16", [[(i * 7 + r * 13) % 200 - 100 for i in range(40 + r * 7)]
                          for r in range(16)]),
            ("max_int16", [[32767, -32768, 32767, -32768, 0, -1, 1, -32768, 32767, 32767, -32768]]),
            ("zeros_4096", [[0] * 4096]),
            ("long_100k", [[(((i // 32) % 200) * 10 - 1000) + ((i * 7) % 11) - 5
                            for i in range(100_000)]]),
            ("many_reads_100k", [[(i * 7) % 200 - 100] for i in range(100_000)]),
        ]
        for name, reads in specs:
            p = os.path.join(tmpdir, name + ".pod5")
            build_pod5(p, reads)
            valid[name] = open(p, "rb").read()
        # uncompressed-signal variant (if supported by this pod5 build)
        try:
            p = os.path.join(tmpdir, "uncompressed.pod5")
            build_pod5(p, [[100, 101, 99, 100, 102, 98, 100, 100]],
                       compression=pod5.SignalType.UncompressedSignal)
            valid["uncompressed"] = open(p, "rb").read()
        except Exception:
            pass
    finally:
        import shutil
        shutil.rmtree(tmpdir, ignore_errors=True)

    for name, data in valid.items():
        add(f"pod5_{name}.pod5", data, "valid", f"valid tiny .pod5 ({name})")
    one = valid["one_read_8"]
    add("pod5_empty.pod5", b"", "invalid", "0-byte file")
    add("pod5_1byte.pod5", b"\x8b", "invalid", "1-byte file")
    add("pod5_short_magic.pod5", one[:7], "invalid", "7-byte magic prefix")
    add("pod5_trunc_32.pod5", one[:32], "invalid", "truncated at 32 bytes")
    add("pod5_trunc_half.pod5", one[:len(one) // 2], "invalid", "truncated at half")
    add("pod5_trunc_footer.pod5", one[:-16], "invalid", "footer cut by 16 bytes")
    add("pod5_trunc_1byte.pod5", one[:-1], "invalid", "last byte cut")
    add("pod5_bad_magic.pod5", b"\x00" * 8 + one[8:], "invalid", "bad magic")
    add("pod5_bad_magic_last.pod5", one[:7] + bytes([one[7] ^ 1]) + one[8:], "invalid",
        "last magic byte flipped")
    add("pod5_corrupt_footer.pod5", one[:-64] + bytes(b ^ 0xFF for b in one[-64:]),
        "invalid", "last 64 bytes flipped")
    add("pod5_corrupt_middle.pod5",
        one[:len(one) // 2] + bytes(b ^ 0xFF for b in one[len(one) // 2:len(one) // 2 + 16]) +
        one[len(one) // 2 + 16:], "invalid", "16 middle bytes flipped")
    add("pod5_corrupt_first_payload.pod5",
        one[:64] + bytes(b ^ 0xFF for b in one[64:80]) + one[80:], "invalid",
        "bytes 64..80 flipped")
    add("pod5_append_garbage.pod5", one + b"garbage!", "invalid", "valid + 8 trailing bytes")
    add("pod5_concat.pod5", one + one, "invalid", "two .pod5 files concatenated")
    add("pod5_random.pod5", bytes((i * 37 + 11) % 256 for i in range(4096)), "invalid",
        "4096 pseudo-random bytes")
    add("pod5_magic_only.pod5", one[:8], "invalid", "8-byte magic only")
    print(json.dumps(cases))


if __name__ == "__main__":
    main()
