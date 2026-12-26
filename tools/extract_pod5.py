#!/usr/bin/env python3
"""Extract raw ONT signal reads from a .pod5 file into ONTR v1 (lossless interchange).

ONTR v1 layout (little-endian):
  magic   "ONTR" (4 bytes)
  version u32 = 1
  n_reads u64
  per read:
    read_id      16 bytes (UUID raw)
    channel      u16
    well         u8
    pore_type    u8   (0 = "not_set", 1 = other)
    end_reason   u8   (pod5 EndReasonEnum value)
    forced       u8   (0/1)
    read_number  i32
    start_sample i64
    offset       f32  (calibration offset)
    scale        f32  (calibration scale)
    median_before f32
    reserved     f32
    n_samples    u32
    samples      n_samples * i16 LE

Usage: extract_pod5.py <in.pod5> <out.ontr> [--limit N]
"""
import sys, struct, time
import numpy as np
import pod5


def main():
    src = sys.argv[1]
    dst = sys.argv[2]
    limit = None
    if "--limit" in sys.argv:
        limit = int(sys.argv[sys.argv.index("--limit") + 1])

    t0 = time.time()
    n = 0
    total_samples = 0
    with pod5.Reader(src) as r, open(dst, "wb") as f:
        f.write(b"ONTR")
        f.write(struct.pack("<IQ", 1, 0))  # n_reads patched at end
        for i, rd in enumerate(r.reads()):
            if limit is not None and i >= limit:
                break
            sig = np.asarray(rd.signal, dtype="<i2")
            rid = rd.read_id.bytes
            pore_type = 0 if rd.pore.pore_type == "not_set" else 1
            er = rd.end_reason
            reason = int(er.reason.value) if hasattr(er, "reason") else 0
            forced = 1 if getattr(er, "forced", False) else 0
            c = rd.calibration
            f.write(rid)
            f.write(struct.pack(
                "<HBBBBiqffffI",
                int(rd.pore.channel), int(rd.pore.well), pore_type, reason, forced,
                int(rd.read_number), int(rd.start_sample),
                float(c.offset), float(c.scale), float(rd.median_before), 0.0,
                int(rd.num_samples),
            ))
            f.write(sig.tobytes())
            n += 1
            total_samples += int(rd.num_samples)
        f.seek(4)
        f.write(struct.pack("<IQ", 1, n))
    print(f"reads={n} samples={total_samples} raw_bytes={total_samples*2} ({time.time()-t0:.1f}s)", flush=True)


if __name__ == "__main__":
    main()
