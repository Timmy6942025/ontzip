# ONTZ Wave 4 red-team report

Generated: 2026-12-27T21:20:20Z
Binary: `<repo>/build/ontzip` sha256 `e61bf6089e748ae6a92ab0f089e9b2e8fd1f5efa332f4e426919b4890813a1ca` size 3271315 B

## Summary

| Suite | rc | total | serious | counts |
|---|---:|---:|---:|---|
| corrupt | 0 | 8 | 0 | `{"ok": 8}` |
| fuzz | 0 | 9 | 0 | `{"ok": 9}` |
| stream | 0 | 10 | 0 | `{"ok": 10}` |
| cross_version | 0 | 20 | 0 | `{"ok": 20}` |
| platform | 0 | 12 | 0 | `{"ok": 6, "skipped": 6}` |
| audit | 1 | 33 | 22 | `{"defect": 22, "info": 1, "ok": 10}` |

## Per-codec results

### corrupt

| Codec / fixture | status | detail |
|---|---|---|
| store | pass | counts={'clean_fail': 3892} container=432B |
| signal | pass | counts={'clean_fail': 1178} container=745B |
| fastq | pass | counts={'clean_fail': 1179} container=19440B |
| delta | pass | counts={'clean_fail': 3901} container=433B |
| pod5 | pass | counts={'clean_fail': 1179} container=15075B |
| bam | pass | counts={'clean_fail': 1179} container=33325B |
| vcf | pass | counts={'clean_fail': 3388} container=376B |
| bam2 | pass | counts={'clean_fail': 1178} container=695B |

### fuzz

| Codec / fixture | status | detail |
|---|---|---|
| store | pass | file={'accepted_invalid': 64} payload={'clean_fail': 24} |
| signal | pass | file={'accepted_invalid': 32, 'clean_fail': 32} payload={'clean_fail': 24} |
| fastq | pass | file={'accepted_invalid': 42, 'clean_fail': 22} payload={'clean_fail': 24} |
| delta | pass | file={'accepted_invalid': 64} payload={'clean_fail': 24} |
| pod5 | pass | file={'accepted_invalid': 34, 'clean_fail': 30} payload={'clean_fail': 40} |
| bam | pass | file={'accepted_invalid': 25, 'clean_fail': 39} payload={'clean_fail': 24} |
| vcf | pass | file={'accepted_invalid': 64} payload={'clean_fail': 24} |
| bam2 | pass | file={'accepted_invalid': 27, 'clean_fail': 37} payload={'clean_fail': 24} |

### stream

| Codec / fixture | status | detail |
|---|---|---|
| store | pass | stream={'enc_rss_mb': 4.9, 'dec_rss_mb': 8.3, 'enc_s': 0.13, 'dec_s': 0.15, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=15191', '4096': 'ok blocks=3798', '65536': 'ok blocks=238', '1M': 'ok blocks=15'} |
| signal | pass | stream={'enc_rss_mb': 10.7, 'dec_rss_mb': 9.5, 'enc_s': 0.56, 'dec_s': 0.41, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=32', '4096': 'ok blocks=32', '65536': 'ok blocks=32', '1M': 'ok blocks=11'} |
| fastq | pass | stream={'enc_rss_mb': 13.5, 'dec_rss_mb': 13.4, 'enc_s': 0.38, 'dec_s': 0.2, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=12204', '4096': 'ok blocks=3755', '65536': 'ok blocks=244', '1M': 'ok blocks=16'} |
| delta | pass | stream={'enc_rss_mb': 8.0, 'dec_rss_mb': 8.3, 'enc_s': 0.2, 'dec_s': 0.14, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=15191', '4096': 'ok blocks=3798', '65536': 'ok blocks=238', '1M': 'ok blocks=15'} |
| pod5 | pass | stream={'enc_rss_mb': 19.7, 'dec_rss_mb': 9.7, 'enc_s': 0.71, 'dec_s': 0.09, 'rss_limit_mb': 128.0} bs={'65536': 'ok blocks=17', '1M': 'ok blocks=7'} |
| bam | pass | stream={'enc_rss_mb': 40.0, 'dec_rss_mb': 17.5, 'enc_s': 1.62, 'dec_s': 0.26, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=14556', '4096': 'ok blocks=3878', '65536': 'ok blocks=244', '1M': 'ok blocks=16'} |
| vcf | pass | stream={'enc_rss_mb': 10.5, 'dec_rss_mb': 10.0, 'enc_s': 0.35, 'dec_s': 0.3, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=15863', '4096': 'ok blocks=3921', '65536': 'ok blocks=245', '1M': 'ok blocks=16'} |
| bam2 | pass | stream={'enc_rss_mb': 48.9, 'dec_rss_mb': 23.4, 'enc_s': 54.9, 'dec_s': 43.14, 'rss_limit_mb': 1024} bs={'1M': 'ok blocks=16'} |
| large_single_record | pass |  |
| large_stream | pass |  |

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
| pod5_to_ontr_samefile | ok | pod5-to-ontr same-file -> clean_fail: rc=2 stderr=ontzip: input and output are the same file: /var/folders/r8/w9xds5z127d19n169ppk8n880000gr/T/rt4-audit-f8ugzvdj/tiny.pod5 |
| auto_vcf_tiny_vcf | ok | enc --codec auto tiny.vcf -> ok, payload_magic=b'VCF1' |
| auto_vcf_tiny_vcf_gz | ok | enc --codec auto tiny.vcf.gz -> ok, payload_magic=b'VCF1' |
| scm1_cli_signal-scm | defect | enc --codec signal-scm --block-size 64M on 26MB ONTR -> ok, magic=b'SCM3' (expected b'SCM1') |
| scm1_cli_signal-scm2 | ok | enc --codec signal-scm2 --block-size 64M on 26MB ONTR -> ok, magic=b'SCM2' (expected b'SCM2') |
| scm1_cli_signal-scm3 | ok | enc --codec signal-scm3 --block-size 64M on 26MB ONTR -> ok, magic=b'SCM3' (expected b'SCM3') |
| scm1_cli_signal_scm_8m | ok | enc --codec signal-scm --block-size 8M -> ok, magic=b'SEDG' (expected SEDG) |
| gzip_fastq_codec_fastq | defect | enc --codec fastq tiny.fastq.gz -> clean_fail: rc=1 stderr=ontzip: codec error: CodecError.Invalid { reason: truncated FASTQ record } |
| gzip_fastq_codec_fastq_cons | defect | enc --codec fastq-cons tiny.fastq.gz -> clean_fail: rc=1 stderr=ontzip: codec error: CodecError.Invalid { reason: truncated FASTQ record } |
| gzip_fastq_auto | defect | enc --codec auto tiny.fastq.gz -> ok, payload_magic=b'\x1f\x8b\x08\x00' (store/delta fallback, not FASTQ) |
| auto_parquet | defect | enc --codec auto tiny.pqt0 -> ok, payload_magic=b'PQT0' (store fallback) |
| failed_enc_partial_output | defect | failed enc (truncated ONTR 410316 B) -> clean_fail; output file exists=True size=13622 B |
| pod5_header_codec_id | defect | enc --codec pod5 container header codec byte=1 (CODEC_POD5=4; 1=SIGNAL) |
| oversized_bam_record | defect | enc oversized BAM (5MB aux) -> ok; dec -> clean_fail: rc=1 stderr=ontzip: codec error: CodecError.Invalid { reason: raw length exceeds block size } |
| oversized_vcf_record | defect | enc oversized VCF line (5MB INFO) -> ok; dec -> clean_fail: rc=1 stderr=ontzip: codec error: CodecError.Invalid { reason: raw length exceeds block size } |
| pod5_single_read_34m | defect | enc --codec pod5 single read 34M samples -> clean_fail: rc=1 stderr=ontzip: codec error: CodecError.TooLarge |
| bam_encode_batch_threads_rss | defect | 16MB BAM 1M blocks: enc RSS threads=4 -> ('ok', 74.4), threads=64 -> ('ok', 175.9) |
| vcf_encode_batch_threads_rss | ok | 16MB VCF 1M blocks: enc RSS threads=4 -> ('ok', 19.4), threads=64 -> ('ok', 23.3) |
| table_reads_whole_input | defect | table enc columnar on 20.9 MB PQT0 -> ok, RSS=142.4 MB (reads whole input into memory) |
| bench_reads_whole_input | defect | bench --codec store on 32 MB file -> ok, RSS=165.0 MB (reads whole input) |
| auto_tiny_fastq | info | enc --codec auto tiny FASTQ (85 B) -> ok, magic=b'@rea' |

## Serious findings

None.
