# ONTZ Wave 4 red-team report

Generated: 2026-12-27T21:06:33Z
Binary: `<repo>/build/ontzip` sha256 `e61bf6089e748ae6a92ab0f089e9b2e8fd1f5efa332f4e426919b4890813a1ca` size 3271315 B

## Summary

| Suite | rc | total | serious | counts |
|---|---:|---:|---:|---|
| corrupt | 0 | 8 | 0 | `{"ok": 8}` |
| fuzz | 0 | 9 | 0 | `{"ok": 9}` |
| stream | 0 | 10 | 0 | `{"ok": 9, "skipped": 1}` |
| cross_version | 0 | 20 | 0 | `{"ok": 20}` |
| platform | 0 | 12 | 0 | `{"ok": 6, "skipped": 6}` |
| audit | 1 | 22 | 15 | `{"defect": 15, "info": 1, "ok": 6}` |

## Per-codec results

### corrupt

| Codec / fixture | status | detail |
|---|---|---|
| store | pass | counts={'clean_fail': 3890} container=432B |
| signal | pass | counts={'clean_fail': 303} container=745B |
| fastq | pass | counts={'clean_fail': 303} container=19440B |
| delta | pass | counts={'clean_fail': 3899} container=433B |
| pod5 | pass | counts={'clean_fail': 303} container=15075B |
| bam | pass | counts={'clean_fail': 303} container=33325B |
| vcf | pass | counts={'clean_fail': 3386} container=376B |
| bam2 | pass | counts={'clean_fail': 303} container=695B |

### fuzz

| Codec / fixture | status | detail |
|---|---|---|
| store | pass | file={'accepted_invalid': 24} payload={'clean_fail': 16} |
| signal | pass | file={'accepted_invalid': 10, 'clean_fail': 14} payload={'clean_fail': 16} |
| fastq | pass | file={'accepted_invalid': 15, 'clean_fail': 9} payload={'clean_fail': 16} |
| delta | pass | file={'accepted_invalid': 24} payload={'clean_fail': 16} |
| pod5 | pass | file={'accepted_invalid': 11, 'clean_fail': 13} payload={'clean_fail': 24} |
| bam | pass | file={'accepted_invalid': 10, 'clean_fail': 14} payload={'clean_fail': 16} |
| vcf | pass | file={'accepted_invalid': 24} payload={'clean_fail': 16} |
| bam2 | pass | file={'accepted_invalid': 11, 'clean_fail': 13} payload={'clean_fail': 16} |

### stream

| Codec / fixture | status | detail |
|---|---|---|
| store | pass | stream={'enc_rss_mb': 4.9, 'dec_rss_mb': 9.2, 'enc_s': 0.04, 'dec_s': 0.07, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=3798', '1M': 'ok blocks=4'} |
| signal | pass | stream={'enc_rss_mb': 7.6, 'dec_rss_mb': 8.7, 'enc_s': 0.09, 'dec_s': 0.07, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=32', '1M': 'ok blocks=4'} |
| fastq | pass | stream={'enc_rss_mb': 11.5, 'dec_rss_mb': 10.8, 'enc_s': 0.06, 'dec_s': 0.04, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=3058', '1M': 'ok blocks=4'} |
| delta | pass | stream={'enc_rss_mb': 8.0, 'dec_rss_mb': 9.2, 'enc_s': 0.04, 'dec_s': 0.04, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=3798', '1M': 'ok blocks=4'} |
| pod5 | pass | stream={'enc_rss_mb': 13.1, 'dec_rss_mb': 9.5, 'enc_s': 0.26, 'dec_s': 0.02, 'rss_limit_mb': 128.0} bs={'1M': 'ok blocks=3'} |
| bam | pass | stream={'enc_rss_mb': 33.9, 'dec_rss_mb': 13.8, 'enc_s': 0.52, 'dec_s': 0.04, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=3647', '1M': 'ok blocks=4'} |
| vcf | pass | stream={'enc_rss_mb': 8.7, 'dec_rss_mb': 5.5, 'enc_s': 0.07, 'dec_s': 0.05, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=3953', '1M': 'ok blocks=4'} |
| bam2 | pass | stream={'enc_rss_mb': 31.7, 'dec_rss_mb': 21.9, 'enc_s': 12.35, 'dec_s': 13.91, 'rss_limit_mb': 1024} bs={'1M': 'ok blocks=4'} |
| large_single_record | pass |  |
| large_stream | skip | quick mode |

### cross_version

| Codec / fixture | status | detail |
|---|---|---|
| golden_store | pass | magic=unknown blocks=2 legacy=False |
| golden_signal | pass | magic=signal:edge blocks=1 legacy=False |
| golden_fastq | pass | magic=fastq:fqz1 blocks=1 legacy=False |
| golden_delta | pass | magic=unknown blocks=2 legacy=False |
| golden_pod5 | pass | magic=pod5:meta blocks=2 legacy=False |
| golden_bam | pass | magic=bam:bamz blocks=1 legacy=False |
| golden_vcf | pass | magic=vcf:vcf1 blocks=1 legacy=False |
| golden_bam2 | pass | magic=bam:bamz blocks=1 legacy=False |
| golden_store_stream | pass | magic=unknown blocks=2 legacy=False |
| golden_fastq_stream | pass | magic=fastq:fqz1 blocks=1 legacy=False |
| golden_bam_stream | pass | magic=bam:bamz blocks=1 legacy=False |
| golden_vcf_stream | pass | magic=vcf:vcf1 blocks=1 legacy=False |
| legacy_skal | pass | magic=signal:kalman-legacy blocks=13 legacy=True |
| legacy_sedg | pass | magic=signal:edge blocks=13 legacy=True |
| legacy_sdw1 | pass | magic=signal:dwell blocks=13 legacy=True |
| legacy_slvl | pass | magic=signal:levels blocks=13 legacy=True |
| legacy_sfsh | pass | magic=signal:speed blocks=13 legacy=True |
| legacy_sfsh_rice | pass | magic=signal:speed blocks=13 legacy=True |
| legacy_fqz1 | pass | magic=fastq:fqz1 blocks=3 legacy=True |
| legacy_store_3blocks | pass | magic=unknown blocks=3 legacy=True |

### platform

| Codec / fixture | status | detail |
|---|---|---|
| info_json | skipped |  |
| profile | skipped |  |
| index | skipped |  |
| recover | skipped |  |
| verify | skipped |  |
| extract | skipped |  |
| info_text | pass |  |
| selftest | pass |  |
| bench | pass |  |
| pod5_to_ontr | pass |  |
| table | pass |  |

### audit

| Codec / fixture | status | detail |
|---|---|---|
| table_cli_threads_flag | defect | table enc --mode auto --threads 4 -> clean_fail: rc=1 stderr=ontzip: I/O error |
| table_cli_ref_flag | defect | table enc --ref -> clean_fail: rc=1 stderr=ontzip: I/O error |
| table_cli_unknown_mode | defect | table enc --mode sam -> ok (unknown mode silently accepted as auto?) |
| bench_stdin_bam | defect | bench --codec bam - (stdin) -> clean_fail: rc=1 stderr=ontzip: I/O error |
| bench_stdin_vcf | defect | bench --codec vcf - (stdin) -> clean_fail: rc=1 stderr=ontzip: I/O error |
| bench_stdin_bam2 | defect | bench --codec bam2 - (stdin) -> clean_fail: rc=1 stderr=ontzip: I/O error |
| bench_stdin_fastq-cons | ok | bench --codec fastq-cons - (stdin) -> ok:  |
| bench_breakdown_store | ok | bench --codec store --breakdown -> ok, breakdown_output=True:  |
| bench_breakdown_bam | defect | bench --codec bam --breakdown -> ok, breakdown_output=False:  |
| bench_breakdown_vcf | defect | bench --codec vcf --breakdown -> ok, breakdown_output=False:  |
| bench_breakdown_pod5 | defect | bench --codec pod5 --breakdown -> ok, breakdown_output=False:  |
| pod5_to_ontr_dispatch | ok | pod5-to-ontr --stride 2 --limit 1 -> ok, valid_ontr=True:  |
| pod5_to_ontr_samefile | ok | pod5-to-ontr same-file -> clean_fail: rc=2 stderr=ontzip: input and output are the same file: /var/folders/r8/w9xds5z127d19n169ppk8n880000gr/T/rt4-audit-a11pji7z/tiny.pod5 |
| auto_vcf_tiny_vcf | ok | enc --codec auto tiny.vcf -> ok, payload_magic=b'VCF1' |
| auto_vcf_tiny_vcf_gz | ok | enc --codec auto tiny.vcf.gz -> ok, payload_magic=b'VCF1' |
| gzip_fastq_codec_fastq | defect | enc --codec fastq tiny.fastq.gz -> clean_fail: rc=1 stderr=ontzip: codec error: CodecError.Invalid { reason: truncated FASTQ record } |
| gzip_fastq_codec_fastq_cons | defect | enc --codec fastq-cons tiny.fastq.gz -> clean_fail: rc=1 stderr=ontzip: codec error: CodecError.Invalid { reason: truncated FASTQ record } |
| gzip_fastq_auto | defect | enc --codec auto tiny.fastq.gz -> ok, payload_magic=b'\x1f\x8b\x08\x00' (store/delta fallback, not FASTQ) |
| auto_parquet | defect | enc --codec auto tiny.pqt0 -> ok, payload_magic=b'PQT0' (store fallback) |
| failed_enc_partial_output | defect | failed enc (truncated ONTR 410316 B) -> clean_fail; output file exists=True size=13622 B |
| pod5_header_codec_id | defect | enc --codec pod5 container header codec byte=1 (CODEC_POD5=4; 1=SIGNAL) |
| auto_tiny_fastq | info | enc --codec auto tiny FASTQ (85 B) -> ok, magic=b'@rea' |

## Serious findings

None.
