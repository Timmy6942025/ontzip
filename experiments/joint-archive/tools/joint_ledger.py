#!/usr/bin/env python3
"""Build the Track R1 joint-vs-separate ledger from joint_probe.py JSONs.

All baseline byte counts are measured on the exact plasmid pair:
  signal: corpora/wave2/plasmid_556.pod5 (556,222,416 B, 208 reads, 654,130,945 samples)
  basecalls: corpora/wave2/plasmid_basecalls.fastq (15,383,355 B, 203 records, 7,672,494 bases)
"""
import argparse
import json

TOTAL_SAMPLES = 654_130_945
TOTAL_BASES = 7_672_494
TARGET_FRACTION = 0.10

SIGNAL = {
    "pod5_native_verified": {
        "bytes": 514_970_977,
        "bits_per_sample": 514_970_977 * 8 / TOTAL_SAMPLES,
        "sha256_roundtrip": "342d303bcd05ecb794398d12e3645e1386cddf1a7d2a2610a72da28c542af533",
        "verified": True,
        "note": "ontzip enc --codec pod5 (native .pod5 container); dec SHA-256 == input",
    },
    "vbz_verified": {
        "bytes": 553_997_927,
        "bits_per_sample": 553_997_927 * 8 / TOTAL_SAMPLES,
        "verified": True,
        "note": "pod5.vbz_compress_signal sum (bench wave2_baselines.md)",
    },
    "flac8_verified": {
        "bytes": 553_602_435,
        "bits_per_sample": 553_602_435 * 8 / TOTAL_SAMPLES,
        "verified": True,
        "note": "FLAC -8 on raw int16 samples (bench wave2_baselines.md)",
    },
    "scm1_8m_nominal_unverified": {
        "bytes": 512_189_761,
        "bits_per_sample": 512_189_761 * 8 / TOTAL_SAMPLES,
        "verified": False,
        "note": "ontzip enc --codec signal-scm on ONTR; decode fails raw length exceeds block size (root ONTR block overshoot bug)",
    },
    "scm1_64m_nominal_unverified": {
        "bytes": 514_868_147,
        "bits_per_sample": 514_868_147 * 8 / TOTAL_SAMPLES,
        "verified": False,
        "note": "ontzip enc --codec signal-scm --block-size 64M on ONTR; decode fails raw length exceeds block size",
    },
}

FASTQ = {
    "fqz4_verified": {
        "bytes": 3_350_809,
        "bits_per_base": 3_350_809 * 8 / TOTAL_BASES,
        "sha256_roundtrip": "bc95750529491dad0d55ff81e83704d37ae8a801695df429776702d26d69499b",
        "verified": True,
        "note": "experiments/fq-cm/fq_cm (FQZ4 prototype); dec SHA-256 == input",
    },
    "spring_verified": {
        "bytes": 3_636_224,
        "bits_per_base": 3_636_224 * 8 / TOTAL_BASES,
        "verified": True,
        "note": "spring-arm64 -c -l; round-trip SHA-256 matches",
    },
    "ontz_fqz1_verified": {
        "bytes": 3_658_610,
        "bits_per_base": 3_658_610 * 8 / TOTAL_BASES,
        "verified": True,
        "note": "ontzip enc --codec fastq --block-size 16M; round-trip SHA-256 matches",
    },
    "zstd19_verified": {
        "bytes": 4_103_445,
        "bits_per_base": 4_103_445 * 8 / TOTAL_BASES,
        "verified": True,
        "note": "zstd -19 -T1; round-trip SHA-256 matches",
    },
    "gzip9_verified": {
        "bytes": 4_542_395,
        "bits_per_base": 4_542_395 * 8 / TOTAL_BASES,
        "verified": True,
        "note": "gzip -9; round-trip SHA-256 matches",
    },
    "colord_failed": {
        "bytes": None,
        "verified": False,
        "note": "CoLoRd 1.2.1 segfaulted (exit 139, 0-byte output) on this 15 MB FASTQ",
    },
}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--probe-4k", required=True)
    ap.add_argument("--probe-full", required=True)
    ap.add_argument("--out", required=True)
    args = ap.parse_args()
    p4 = json.load(open(args.probe_4k))
    pf = json.load(open(args.probe_full))
    q = p4["quality"]
    q_gain_bits_per_base = q["gain_prevQ_to_prevQ_sigchunk_mean"]
    q_gain_bytes = q_gain_bits_per_base * TOTAL_BASES / 8.0

    best_sig = SIGNAL["pod5_native_verified"]["bytes"]
    best_fq = FASTQ["fqz4_verified"]["bytes"]
    separate_best = best_sig + best_fq
    target = separate_best * (1.0 - TARGET_FRACTION)

    projections = {}
    for name, probe in (("first_4k_bases", p4), ("full_prefix", pf)):
        k = probe["kmer"]
        emp_gain = k["empirical_H_y_bits"] - k["empirical_H_resid_bits"]
        gauss_gain = k["gauss_bits_per_sample"]
        emp_bytes_extrap = emp_gain * TOTAL_SAMPLES / 8.0
        gauss_bytes_extrap = gauss_gain * TOTAL_SAMPLES / 8.0
        emp_bytes_covered = emp_gain * k["covered_samples"] / 8.0
        gauss_bytes_covered = gauss_gain * k["covered_samples"] / 8.0
        joint_emp = separate_best - q_gain_bytes - emp_bytes_extrap
        joint_gauss = separate_best - q_gain_bytes - gauss_bytes_extrap
        projections[name] = {
            "heldout_R2": k["heldout_R2"],
            "covered_bases": k["covered_bases"],
            "covered_samples": k["covered_samples"],
            "empirical_H_y_bits": k["empirical_H_y_bits"],
            "empirical_H_resid_bits": k["empirical_H_resid_bits"],
            "empirical_gain_bits_per_sample": emp_gain,
            "gauss_gain_bits_per_sample": gauss_gain,
            "empirical_gain_bytes_on_covered": emp_bytes_covered,
            "gauss_gain_bytes_on_covered": gauss_bytes_covered,
            "empirical_gain_bytes_extrapolated_654M": emp_bytes_extrap,
            "gauss_gain_bytes_extrapolated_654M": gauss_bytes_extrap,
            "joint_projected_bytes_empirical": joint_emp,
            "joint_projected_bytes_gauss": joint_gauss,
            "joint_vs_separate_pct_below_empirical": (separate_best - joint_emp) / separate_best * 100.0,
            "joint_vs_separate_pct_below_gauss": (separate_best - joint_gauss) / separate_best * 100.0,
            "gap_to_10pct_target_bytes_empirical": joint_emp - target,
        }

    ledger = {
        "corpus": {
            "pod5_bytes": 556_222_416,
            "pod5_reads": 208,
            "pod5_samples": TOTAL_SAMPLES,
            "fastq_bytes": 15_383_355,
            "fastq_records": 203,
            "fastq_bases": TOTAL_BASES,
            "fastq_sha256": "bc95750529491dad0d55ff81e83704d37ae8a801695df429776702d26d69499b",
        },
        "signal_baselines": SIGNAL,
        "fastq_baselines": FASTQ,
        "quality": {
            "H_Q": q["H_Q"],
            "H_Q_given_prevQ": q["H_Q_given_prevQ"],
            "MI_Q_base": q["MI_Q_base"],
            "MI_Q_runlen": q["MI_Q_runlen"],
            "MI_Q_sigchunk_mean_q8": q["MI_Q_sigchunk_mean_q8"],
            "MI_Q_sigchunk_std_q8": q["MI_Q_sigchunk_std_q8"],
            "MI_Q_sigchunk_noise_q8": q["MI_Q_sigchunk_noise_q8"],
            "H_Q_given_prevQ_sigchunk_mean_q8": q["H_Q_given_prevQ_sigchunk_mean_q8"],
            "gain_prevQ_to_prevQ_sigchunk_mean_bits_per_base": q_gain_bits_per_base,
            "gain_prevQ_to_prevQ_sigchunk_mean_bytes_total": q_gain_bytes,
        },
        "separate_best": {
            "signal_codec": "pod5_native_verified",
            "fastq_codec": "fqz4_verified",
            "bytes": separate_best,
            "target_10pct_below_bytes": target,
        },
        "joint_projections": projections,
        "verdict": (
            "Joint conditioning does not beat the best separate codecs by 10% on this pair. "
            "Best separate sum is 518,321,786 B (native pod5 514,970,977 + FQZ4 3,350,809). "
            "Quality conditioning on signal chunk features saves ~5,976 B total; "
            "signal conditioning on basecall k-mers saves ~0.77 MB (first 4k bases) to "
            "~2.52 MB (full prefix) extrapolated empirically, i.e. 0.15-0.49% of the archive, "
            "versus the 51.8 MB needed for a 10% win. The matched basecalls are also not "
            "base-level aligned to the pod5 signal (single-read held-out R2 negative; "
            "empirical residual entropy ~= y entropy)."
        ),
    }
    with open(args.out, "w") as f:
        json.dump(ledger, f, indent=2)
    print(json.dumps(ledger, indent=2))


if __name__ == "__main__":
    main()
