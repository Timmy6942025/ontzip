# ONTZ Wave 4 red-team report

Generated: 2026-12-28T11:20:58Z
Binary: `build/ontzip` sha256 `caa7a77bae80554eee2bc11f51a2d17fb0a096dd09353a051da9d9d7a9245cbc` size 8405591 B

## Summary

| Suite | rc | total | serious | counts |
|---|---:|---:|---:|---|
| corrupt | 0 | 14 | 0 | `{"ok": 14}` |
| fuzz | 0 | 19 | 0 | `{"ok": 19}` |
| stream | 0 | 20 | 0 | `{"ok": 20}` |
| cross_version | 0 | 30 | 0 | `{"ok": 30}` |
| platform | 0 | 24 | 0 | `{"ok": 24}` |
| audit | 0 | 39 | 0 | `{"info": 1, "ok": 38}` |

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
| vcf | pass | counts={'clean_fail': 4495} container=499B |
| bam2 | pass | counts={'clean_fail': 1160, 'accepted_invalid': 18} container=759B |
| fast5 | pass | counts={'clean_fail': 1179} container=1079B |
| slow5 | pass | counts={'clean_fail': 1178} container=579B |
| bed | pass | counts={'clean_fail': 2191} container=243B |
| cram | pass | counts={'clean_fail': 1179} container=1392B |
| fastq-nn | pass | counts={'clean_fail': 1179} container=426105B |
| signal-sf | pass | counts={'clean_fail': 1179} container=37998B |

### fuzz

| Codec / fixture | status | detail |
|---|---|---|
| store | pass | file={'accepted_invalid': 64} payload={'clean_fail': 24} |
| signal | pass | file={'accepted_invalid': 32, 'clean_fail': 32} payload={'clean_fail': 24} |
| fastq | pass | file={'accepted_invalid': 42, 'clean_fail': 22} payload={'clean_fail': 24} |
| delta | pass | file={'accepted_invalid': 64} payload={'clean_fail': 24} |
| pod5 | pass | file={'accepted_invalid': 34, 'clean_fail': 30} payload={'clean_fail': 40} |
| bam | pass | file={'accepted_invalid': 25, 'clean_fail': 39} payload={'clean_fail': 24} |
| vcf | pass | file={'accepted_invalid': 62, 'clean_fail': 2} payload={'clean_fail': 24} |
| bam2 | pass | file={'accepted_invalid': 27, 'clean_fail': 37} payload={'clean_fail': 24} |
| fast5 | pass | file={'accepted_invalid': 47, 'clean_fail': 17} payload={'clean_fail': 24} |
| slow5 | pass | file={'accepted_invalid': 62, 'clean_fail': 2} payload={'clean_fail': 24} |
| bed | pass | file={'accepted_invalid': 64} payload={'clean_fail': 24} |
| cram | pass | file={'accepted_invalid': 21, 'clean_fail': 43} payload={'clean_fail': 40} |
| fastq-nn | pass | file={'accepted_invalid': 13, 'clean_fail': 51} payload={'clean_fail': 56} |
| signal-sf | pass | file={'accepted_invalid': 29, 'clean_fail': 35} payload={'clean_fail': 24} |
| fast5-sf | pass | file={'accepted_invalid': 47, 'clean_fail': 17} payload={'clean_fail': 24} |
| slow5-sf | pass | file={'accepted_invalid': 62, 'clean_fail': 2} payload={'clean_fail': 24} |
| blow5 | pass | file={'accepted_invalid': 34, 'clean_fail': 30} payload={'clean_fail': 24} |
| blow5-sf | pass | file={'accepted_invalid': 34, 'clean_fail': 30} payload={'clean_fail': 24} |

### stream

| Codec / fixture | status | detail |
|---|---|---|
| store | pass | stream={'enc_rss_mb': 5.9, 'dec_rss_mb': 8.5, 'enc_s': 0.08, 'dec_s': 0.08, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=15191', '4096': 'ok blocks=3798', '65536': 'ok blocks=238', '1M': 'ok blocks=15'} |
| signal | pass | stream={'enc_rss_mb': 10.0, 'dec_rss_mb': 10.2, 'enc_s': 0.25, 'dec_s': 0.16, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=32', '4096': 'ok blocks=32', '65536': 'ok blocks=32', '1M': 'ok blocks=11'} |
| fastq | pass | stream={'enc_rss_mb': 11.8, 'dec_rss_mb': 10.6, 'enc_s': 0.21, 'dec_s': 0.24, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=12204', '4096': 'ok blocks=3755', '65536': 'ok blocks=244', '1M': 'ok blocks=16'} |
| delta | pass | stream={'enc_rss_mb': 8.4, 'dec_rss_mb': 8.6, 'enc_s': 0.12, 'dec_s': 0.12, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=15191', '4096': 'ok blocks=3798', '65536': 'ok blocks=238', '1M': 'ok blocks=15'} |
| pod5 | pass | stream={'enc_rss_mb': 19.2, 'dec_rss_mb': 21.2, 'enc_s': 0.42, 'dec_s': 0.04, 'rss_limit_mb': 128.0} bs={'65536': 'ok blocks=17', '1M': 'ok blocks=7'} |
| bam | pass | stream={'enc_rss_mb': 44.1, 'dec_rss_mb': 13.5, 'enc_s': 0.9, 'dec_s': 0.23, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=14556', '4096': 'ok blocks=3878', '65536': 'ok blocks=244', '1M': 'ok blocks=16'} |
| vcf | pass | stream={'enc_rss_mb': 22.9, 'dec_rss_mb': 7.7, 'enc_s': 0.92, 'dec_s': 0.25, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=15272', '4096': 'ok blocks=3884', '65536': 'ok blocks=245', '1M': 'ok blocks=16'} |
| bam2 | pass | stream={'enc_rss_mb': 25.6, 'dec_rss_mb': 13.2, 'enc_s': 13.16, 'dec_s': 12.55, 'rss_limit_mb': 1024} bs={'1M': 'ok blocks=1'} |
| fast5 | pass | stream={'enc_rss_mb': 191.4, 'dec_rss_mb': 74.6, 'enc_s': 2.31, 'dec_s': 0.31, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=150', '1M': 'ok blocks=10'} |
| slow5 | pass | stream={'enc_rss_mb': 91.7, 'dec_rss_mb': 29.6, 'enc_s': 0.63, 'dec_s': 0.18, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=38', '1M': 'ok blocks=3'} |
| bed | pass | stream={'enc_rss_mb': 38.8, 'dec_rss_mb': 8.4, 'enc_s': 0.56, 'dec_s': 0.39, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=15164', '4096': 'ok blocks=3879', '65536': 'ok blocks=245', '1M': 'ok blocks=16'} |
| cram | pass | stream={'enc_rss_mb': 25.7, 'dec_rss_mb': 23.4, 'enc_s': 0.21, 'dec_s': 0.32, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=55', '1M': 'ok blocks=4'} |
| fastq-nn | pass | stream={'enc_rss_mb': 101.1, 'dec_rss_mb': 99.5, 'enc_s': 3.56, 'dec_s': 3.55, 'rss_limit_mb': 1024} bs={'1M': 'ok blocks=1'} |
| signal-sf | pass | stream={'enc_rss_mb': 17.0, 'dec_rss_mb': 12.4, 'enc_s': 2.53, 'dec_s': 1.83, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=32', '1M': 'ok blocks=4'} |
| fast5-sf | pass | stream={'enc_rss_mb': 209.5, 'dec_rss_mb': 74.6, 'enc_s': 12.39, 'dec_s': 0.33, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=150', '1M': 'ok blocks=10'} |
| slow5-sf | pass | stream={'enc_rss_mb': 100.6, 'dec_rss_mb': 29.6, 'enc_s': 2.97, 'dec_s': 0.18, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=38', '1M': 'ok blocks=3'} |
| blow5 | pass | stream={'enc_rss_mb': 220.8, 'dec_rss_mb': 90.2, 'enc_s': 3.41, 'dec_s': 1.43, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=150', '1M': 'ok blocks=10'} |
| blow5-sf | pass | stream={'enc_rss_mb': 225.4, 'dec_rss_mb': 89.9, 'enc_s': 9.09, 'dec_s': 1.06, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=150', '1M': 'ok blocks=10'} |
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
| golden_vcf | pass | magic=vcf:vcf3 blocks=1 legacy=False |
| golden_bam2 | pass | magic=bam:bamz blocks=1 legacy=False |
| golden_fast5 | pass | magic=fast5:f5z2 blocks=1 legacy=False |
| golden_slow5 | pass | magic=slow5:b5z2 blocks=1 legacy=False |
| golden_bed | pass | magic=bed:bedz blocks=1 legacy=False |
| golden_cram | pass | magic=cram:cram blocks=2 legacy=False |
| golden_fastq_nn | pass | magic=fastq:fqz6 blocks=392 legacy=False |
| golden_signal_sf | pass | magic=signal:sf01 blocks=1 legacy=False |
| golden_fast5_sf | pass | magic=fast5:f5z3 blocks=1 legacy=False |
| golden_slow5_sf | pass | magic=slow5:b5z3 blocks=1 legacy=False |
| golden_blow5 | pass | magic=slow5:b5z2 blocks=1 legacy=False |
| golden_blow5_sf | pass | magic=slow5:b5z3 blocks=1 legacy=False |
| golden_store_stream | pass | magic=unknown blocks=2 legacy=False |
| golden_fastq_stream | pass | magic=fastq:fqz1 blocks=1 legacy=False |
| golden_bam_stream | pass | magic=bam:bamz blocks=1 legacy=False |
| golden_vcf_stream | pass | magic=vcf:vcf3 blocks=1 legacy=False |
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
| info_json | pass |  |
| profile | pass |  |
| index | pass |  |
| recover | pass |  |
| verify | pass |  |
| extract | pass |  |
| corpus_ontc | pass |  |
| oidx_v2 | pass | version=2 format=bam records=4 chroms=1 |
| get_record | pass | get-record rc=0 bytes=101 |
| get_region | pass | get-region rc=0 bytes=202 |
| bam2sam | pass | bam2sam rc=0 bytes=425 sam_match=True |
| get_read | pass | index=ok get-read rc=0 bytes=70 |
| pqt0_routing | pass | auto magic=b'PQTZ' roundtrip=True |
| table_stream | pass | table enc=ok file roundtrip=True |
| bench_stream | pass | bench --breakdown rc=0 breakdown=True |
| streaming_recover | pass | valid=ok corrupt_json_schema=ontzip.recovery.v1 recovered=2 |
| signal_sf_verify | pass | sf enc=ok verify=0 stdin_dec=0 recover=0 |
| signal_sf_pod5_stdin | pass | pod5 sf enc=ok verify=0 stdin_dec=0 |
| info_text | pass |  |
| selftest | pass |  |
| bench | pass |  |
| pod5_to_ontr | pass |  |
| table | pass |  |

### audit

| Codec / fixture | status | detail |
|---|---|---|
| table_cli_threads_flag | ok | table enc --mode auto --threads 4 -> clean_fail: rc=2 stderr=ontzip: table does not support --threads (clean reject expected) |
| table_cli_ref_flag | ok | table enc --ref -> clean_fail: rc=2 stderr=ontzip: table does not support --ref (clean reject expected) |
| table_cli_unknown_mode | ok | table enc --mode sam -> clean_fail (unknown mode silently accepted as auto?) |
| bench_stdin_bam | ok | bench --codec bam - (stdin) -> ok:  |
| bench_stdin_vcf | ok | bench --codec vcf - (stdin) -> ok:  |
| bench_stdin_bam2 | ok | bench --codec bam2 - (stdin) -> ok:  |
| bench_stdin_fastq-cons | ok | bench --codec fastq-cons - (stdin) -> ok:  |
| bench_breakdown_store | ok | bench --codec store --breakdown -> ok, breakdown_output=True:  |
| bench_breakdown_bam | ok | bench --codec bam --breakdown -> ok, breakdown_output=True:  |
| bench_breakdown_vcf | ok | bench --codec vcf --breakdown -> ok, breakdown_output=True:  |
| bench_breakdown_pod5 | ok | bench --codec pod5 --breakdown -> ok, breakdown_output=True:  |
| pod5_to_ontr_dispatch | ok | pod5-to-ontr --stride 2 --limit 1 -> ok, valid_ontr=True:  |
| pod5_to_ontr_samefile | ok | pod5-to-ontr same-file -> clean_fail: rc=2 stderr=ontzip: input and output are the same file: /var/folders/r8/w9xds5z127d19n169ppk8n880000gr/T/rt4-audit-64_57an1/tiny.pod5 |
| auto_vcf_tiny_vcf | ok | enc --codec auto tiny.vcf -> ok, payload_magic=b'VCF3' |
| auto_vcf_tiny_vcf_gz | ok | enc --codec auto tiny.vcf.gz -> ok, payload_magic=b'VCF3' |
| scm1_cli_signal-scm | ok | enc --codec signal-scm --block-size 64M on 26MB ONTR -> ok, magic=b'SCM3' (expected b'SCM3'; signal-scm maps to max mode SCM3) |
| scm1_cli_signal-scm2 | ok | enc --codec signal-scm2 --block-size 64M on 26MB ONTR -> ok, magic=b'SCM2' (expected b'SCM2'; signal-scm maps to max mode SCM3) |
| scm1_cli_signal-scm3 | ok | enc --codec signal-scm3 --block-size 64M on 26MB ONTR -> ok, magic=b'SCM3' (expected b'SCM3'; signal-scm maps to max mode SCM3) |
| scm1_cli_signal_scm_8m | ok | enc --codec signal-scm --block-size 8M -> ok, magic=b'SEDG' (expected SEDG) |
| gzip_fastq_codec_fastq | ok | enc --codec fastq tiny.fastq.gz -> ok:  |
| gzip_fastq_codec_fastq_cons | ok | enc --codec fastq-cons tiny.fastq.gz -> clean_fail: rc=2 stderr=ontzip: gzip input with fastq-cons is not supported; use: gzip -dc input.fastq.gz | ontzip enc --codec fastq-cons - out (clean reject expected) |
| gzip_fastq_auto | ok | enc --codec auto gzip FASTQ (82578 B raw) -> ok, payload_magic=b'FQZ1', roundtrip=True |
| auto_parquet | ok | enc --codec auto tiny.pqt0 -> ok, container_magic=b'PQTZ', roundtrip=True |
| failed_enc_partial_output | ok | failed enc (truncated ONTR 410316 B) -> clean_fail; output file exists=False size=0 B |
| pod5_header_codec_id | ok | enc --codec pod5 container header codec byte=1 (documented intentional CODEC_SIGNAL=1; info reports pod5=True) |
| oversized_bam_record | ok | enc oversized BAM (5MB aux) -> clean_fail; dec -> not_run:  |
| oversized_vcf_record | ok | enc oversized VCF line (5MB INFO) -> clean_fail; dec -> not_run:  |
| pod5_single_read_34m | ok | enc --codec pod5 single read 34M samples -> ok:  |
| bam_encode_batch_threads_rss | ok | 16MB BAM 1M blocks: enc RSS threads=4 -> ('ok', 77.1), threads=64 -> ('ok', 77.3) |
| vcf_encode_batch_threads_rss | ok | 16MB VCF 1M blocks: enc RSS threads=4 -> ('ok', 29.8), threads=64 -> ('ok', 31.5) |
| table_reads_whole_input | ok | table enc columnar: 2-col 20.9 MB RSS=134.4 MB; 20-col 32.0 MB RSS=51.8 MB (streams one column at a time; RSS bounded by largest column) |
| bench_reads_whole_input | ok | bench --codec store: 32 MB RSS=160.6 MB; 64 MB RSS=163.7 MB (bounded in-flight buffers, not linear in input) |
| signal_sf_stdin_pod5 | ok | dec - - on POD5 signal-sf container -> rc=0 bytes=14664 (expected 14664) |
| signal_sf_stdin_ontr | ok | dec - - on ONTR signal-sf container -> rc=0 bytes=188 (expected 188) |
| signal_sf_verify | ok | verify ONTR SF rc=0 POD5 SF rc=0 |
| signal_sf_recover_ontr | ok | recover ONTR SF rc=0 roundtrip=True |
| signal_sf_recover_pod5 | ok | recover POD5 SF rc=0 roundtrip=True |
| signal_sf_multiblock_stdin_recover | ok | multi-block ONTR SF (160232 B): stdin dec rc=0 recover rc=0 roundtrip=True |
| auto_tiny_fastq | info | enc --codec auto tiny FASTQ (85 B) -> ok, magic=b'@rea' |

## Serious findings

None.
