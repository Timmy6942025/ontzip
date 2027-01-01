# ONTZ Wave 4 red-team report

Generated: 2027-01-01T01:42:55Z
Binary: `build/ontzip` sha256 `bf2b6537f9116c0985a4b9da35fd5ff8ff1132f2b1c5e15314f2e4a9f7f3a432` size 11533043 B

## Summary

| Suite | rc | total | serious | counts |
|---|---:|---:|---:|---|
| corrupt | 0 | 16 | 0 | `{"ok": 16}` |
| fuzz | 0 | 21 | 0 | `{"ok": 21}` |
| stream | 0 | 22 | 0 | `{"ok": 22}` |
| cross_version | 0 | 47 | 0 | `{"ok": 47}` |
| platform | 0 | 35 | 0 | `{"ok": 35}` |
| audit | 0 | 41 | 0 | `{"info": 1, "ok": 40}` |

## Per-codec results

### corrupt

| Codec / fixture | status | detail |
|---|---|---|
| store | pass | counts={'clean_fail': 3892} container=432B |
| signal | pass | counts={'clean_fail': 1178} container=745B |
| signal-fst2 | pass | counts={'clean_fail': 1179} container=7246B |
| fastq | pass | counts={'clean_fail': 1179} container=19440B |
| delta | pass | counts={'clean_fail': 3901} container=433B |
| pod5 | pass | counts={'clean_fail': 1179} container=15075B |
| bam | pass | counts={'clean_fail': 1179} container=33325B |
| vcf | pass | counts={'clean_fail': 4486} container=498B |
| bam2 | pass | counts={'clean_fail': 1129, 'accepted_invalid': 50} container=765B |
| fast5 | pass | counts={'clean_fail': 1179} container=1079B |
| slow5 | pass | counts={'clean_fail': 1178} container=579B |
| bed | pass | counts={'clean_fail': 2191} container=243B |
| cram | pass | counts={'clean_fail': 1179} container=1392B |
| fastq-nn | pass | counts={'clean_fail': 1179} container=360168B |
| fastq-nn-v2 | pass | counts={'clean_fail': 1179} container=360286B |
| signal-sf | pass | counts={'clean_fail': 1179} container=38572B |

### fuzz

| Codec / fixture | status | detail |
|---|---|---|
| store | pass | file={'accepted_invalid': 64} payload={'clean_fail': 24} |
| signal | pass | file={'accepted_invalid': 32, 'clean_fail': 32} payload={'clean_fail': 24} |
| signal-fst2 | pass | file={'accepted_invalid': 32, 'clean_fail': 32} payload={'clean_fail': 24} |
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
| fastq-nn-v2 | pass | file={'accepted_invalid': 13, 'clean_fail': 51} payload={'clean_fail': 56} |
| signal-sf | pass | file={'accepted_invalid': 29, 'clean_fail': 35} payload={'clean_fail': 24} |
| fast5-sf | pass | file={'accepted_invalid': 47, 'clean_fail': 17} payload={'clean_fail': 24} |
| slow5-sf | pass | file={'accepted_invalid': 62, 'clean_fail': 2} payload={'clean_fail': 24} |
| blow5 | pass | file={'accepted_invalid': 34, 'clean_fail': 30} payload={'clean_fail': 24} |
| blow5-sf | pass | file={'accepted_invalid': 34, 'clean_fail': 30} payload={'clean_fail': 24} |

### stream

| Codec / fixture | status | detail |
|---|---|---|
| store | pass | stream={'enc_rss_mb': 6.0, 'dec_rss_mb': 8.7, 'enc_s': 0.36, 'dec_s': 0.34, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=15191', '4096': 'ok blocks=3798', '65536': 'ok blocks=238', '1M': 'ok blocks=15'} |
| signal | pass | stream={'enc_rss_mb': 9.9, 'dec_rss_mb': 10.3, 'enc_s': 0.99, 'dec_s': 0.45, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=32', '4096': 'ok blocks=32', '65536': 'ok blocks=32', '1M': 'ok blocks=11'} |
| signal-fst2 | pass | stream={'enc_rss_mb': 9.0, 'dec_rss_mb': 8.1, 'enc_s': 0.47, 'dec_s': 0.2, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=32', '4096': 'ok blocks=32', '65536': 'ok blocks=32', '1M': 'ok blocks=11'} |
| fastq | pass | stream={'enc_rss_mb': 11.8, 'dec_rss_mb': 10.7, 'enc_s': 0.35, 'dec_s': 0.17, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=12204', '4096': 'ok blocks=3755', '65536': 'ok blocks=244', '1M': 'ok blocks=16'} |
| delta | pass | stream={'enc_rss_mb': 8.6, 'dec_rss_mb': 8.7, 'enc_s': 0.42, 'dec_s': 0.28, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=15191', '4096': 'ok blocks=3798', '65536': 'ok blocks=238', '1M': 'ok blocks=15'} |
| pod5 | pass | stream={'enc_rss_mb': 20.8, 'dec_rss_mb': 21.2, 'enc_s': 1.2, 'dec_s': 0.1, 'rss_limit_mb': 128.0} bs={'65536': 'ok blocks=17', '1M': 'ok blocks=7'} |
| bam | pass | stream={'enc_rss_mb': 38.4, 'dec_rss_mb': 13.6, 'enc_s': 2.93, 'dec_s': 0.17, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=14556', '4096': 'ok blocks=3878', '65536': 'ok blocks=244', '1M': 'ok blocks=16'} |
| vcf | pass | stream={'enc_rss_mb': 27.4, 'dec_rss_mb': 13.2, 'enc_s': 0.83, 'dec_s': 0.29, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=15272', '4096': 'ok blocks=3884', '65536': 'ok blocks=245', '1M': 'ok blocks=16'} |
| bam2 | pass | stream={'enc_rss_mb': 25.3, 'dec_rss_mb': 10.8, 'enc_s': 2.86, 'dec_s': 18.51, 'rss_limit_mb': 1024} bs={'1M': 'ok blocks=1'} |
| fast5 | pass | stream={'enc_rss_mb': 163.4, 'dec_rss_mb': 52.5, 'enc_s': 1.77, 'dec_s': 0.34, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=150', '1M': 'ok blocks=10'} |
| slow5 | pass | stream={'enc_rss_mb': 90.7, 'dec_rss_mb': 22.0, 'enc_s': 0.77, 'dec_s': 0.2, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=38', '1M': 'ok blocks=3'} |
| bed | pass | stream={'enc_rss_mb': 38.7, 'dec_rss_mb': 8.9, 'enc_s': 0.76, 'dec_s': 0.55, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=15164', '4096': 'ok blocks=3879', '65536': 'ok blocks=245', '1M': 'ok blocks=16'} |
| cram | pass | stream={'enc_rss_mb': 25.6, 'dec_rss_mb': 25.1, 'enc_s': 0.23, 'dec_s': 0.22, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=55', '1M': 'ok blocks=4'} |
| fastq-nn | pass | stream={'enc_rss_mb': 964.0, 'dec_rss_mb': 942.9, 'enc_s': 2.87, 'dec_s': 2.89, 'rss_limit_mb': 1024} bs={'1M': 'ok blocks=1'} |
| fastq-nn-v2 | pass | stream={'enc_rss_mb': 947.2, 'dec_rss_mb': 945.0, 'enc_s': 3.49, 'dec_s': 3.42, 'rss_limit_mb': 1024} bs={'1M': 'ok blocks=1'} |
| signal-sf | pass | stream={'enc_rss_mb': 17.3, 'dec_rss_mb': 13.5, 'enc_s': 2.71, 'dec_s': 2.62, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=32', '1M': 'ok blocks=4'} |
| fast5-sf | pass | stream={'enc_rss_mb': 167.5, 'dec_rss_mb': 52.1, 'enc_s': 14.75, 'dec_s': 0.43, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=150', '1M': 'ok blocks=10'} |
| slow5-sf | pass | stream={'enc_rss_mb': 88.3, 'dec_rss_mb': 19.9, 'enc_s': 4.25, 'dec_s': 0.26, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=38', '1M': 'ok blocks=3'} |
| blow5 | pass | stream={'enc_rss_mb': 191.8, 'dec_rss_mb': 69.4, 'enc_s': 1.67, 'dec_s': 0.72, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=150', '1M': 'ok blocks=10'} |
| blow5-sf | pass | stream={'enc_rss_mb': 191.6, 'dec_rss_mb': 69.4, 'enc_s': 4.53, 'dec_s': 0.72, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=150', '1M': 'ok blocks=10'} |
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
| golden_fastq_nn | pass | magic=fastq:fqz9 blocks=335 legacy=False |
| golden_fast5_sf | pass | magic=fast5:f5z3 blocks=1 legacy=False |
| golden_slow5_sf | pass | magic=slow5:b5z3 blocks=1 legacy=False |
| golden_blow5 | pass | magic=slow5:b5z2 blocks=1 legacy=False |
| golden_blow5_sf | pass | magic=slow5:b5z3 blocks=1 legacy=False |
| golden_signal_sf | pass | magic=signal:sf01 blocks=1 legacy=True |
| golden_signal_sf3 | pass | magic=signal:sf01 blocks=1 legacy=False |
| golden_signal_sf3_pod5 | pass | magic=pod5:meta blocks=4 legacy=False |
| golden_fastq_nn_v2 | pass | magic=fastq:fqz9 blocks=338 legacy=False |
| legacy_fqz2 | pass | magic=fastq:fqz2-legacy blocks=1 legacy=True |
| legacy_fqz4v1 | pass | magic=fastq:fqz4 blocks=1 legacy=True |
| legacy_fqz6 | pass | magic=fastq:fqz6 blocks=1 legacy=True |
| legacy_vcf1 | pass | magic=vcf:vcf1 blocks=1 legacy=True |
| legacy_vcf2 | pass | magic=vcf:vcf1 blocks=1 legacy=True |
| legacy_bedz1 | pass | magic=bed:bedz blocks=1 legacy=True |
| legacy_bedz1_18 | pass | magic=bed:bedz blocks=1 legacy=True |
| legacy_bamz2 | pass | magic=bam:bamz blocks=1 legacy=True |
| legacy_bamz3 | pass | magic=bam:bamz blocks=1 legacy=True |
| legacy_bamz2_ref | pass | magic=bam:bamz blocks=1 legacy=True |
| legacy_bamz3_ref | pass | magic=bam:bamz blocks=1 legacy=True |
| legacy_sf2 | pass | magic=signal:sf01 blocks=1 legacy=True |
| legacy_sf2_pod5 | pass | magic=pod5:meta blocks=3 legacy=False |
| legacy_sf2_pod5_fb | pass | magic=pod5:meta blocks=4 legacy=False |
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
| fqz9_v2_random_access | pass | enc=ok sidecar=True version=2 records=4 get-record=0/180B get-read=0/180B full_dec=0 |
| fast5_random_access | pass | enc=ok sidecar=True records=2 full_dec=0 |
| slow5_random_access | pass | enc=ok sidecar=True records=2 full_dec=0 |
| blow5_random_access | pass | enc=ok sidecar=True version=2 records=2 get-record=0/83B full_dec=0 |
| signal_sf_v3_ontr | pass | ontr enc=ok SF01 v2 dec=0 |
| signal_sf_v3_pod5 | pass | pod5 enc=ok blocks=[('P5MD', 2), ('SFMD', 3), ('SFEB', 1), ('P5SG', 2)] dec=0 verify=0 |
| legacy_decode_paths | pass | 19 legacy fixtures, bad=[] |
| info_text | pass |  |
| selftest | pass |  |
| bench | pass |  |
| pod5_to_ontr | pass |  |
| table | pass |  |
| ontc_cram_recipe | pass | counts={'corrupt': 44, 'clean_fail': 40, 'accepted_valid': 4, 'crafted_recipe': 17, 'oob': 74, 'oob_clean_fail': 74} container=NoneB |
| bamz6_mm6 | pass | counts={'multi_blocks': 3, 'single_blocks': 1, 'crafted': 42, 'clean_fail': 41, 'accepted_valid': 1} container=NoneB |
| ontc_stream_range | pass | counts={'blocks': 7, 'chunks': 19, 'range_ok': 20, 'bad_request': 3, 'bad_request_clean_fail': 3, 'crafted': 87, 'clean_fail': 74, 'accepted_valid': 13} container=NoneB |
| bamz_random_access | pass | counts={'blocks': 3, 'records': 11, 'bad': 10, 'bad_clean_fail': 7, 'bad_accepted_valid': 3, 'sidecar': 15, 'sidecar_clean_fail': 30, 'trunc_cases': 8, 'trunc_clean_fail': 48, 'flip_cases': 14, 'flip_clean_fail': 55, 'flip_ok': 1} container=NoneB |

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
| pod5_to_ontr_samefile | ok | pod5-to-ontr same-file -> clean_fail: rc=2 stderr=ontzip: input and output are the same file: /var/folders/r8/w9xds5z127d19n169ppk8n880000gr/T/rt4-audit-r15bj6hu/tiny.pod5 |
| auto_vcf_tiny_vcf | ok | enc --codec auto tiny.vcf -> ok, payload_magic=b'VCF4' |
| auto_vcf_tiny_vcf_gz | ok | enc --codec auto tiny.vcf.gz -> ok, payload_magic=b'VCF4' |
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
| bam_encode_batch_threads_rss | ok | 16MB BAM 1M blocks: enc RSS threads=4 -> ('ok', 77.6), threads=64 -> ('ok', 77.0) |
| vcf_encode_batch_threads_rss | ok | 16MB VCF 1M blocks: enc RSS threads=4 -> ('ok', 30.2), threads=64 -> ('ok', 29.7) |
| table_reads_whole_input | ok | table enc columnar: 2-col 20.9 MB RSS=135.0 MB; 20-col 32.0 MB RSS=51.8 MB (streams one column at a time; RSS bounded by largest column) |
| bench_reads_whole_input | ok | bench --codec store: 32 MB RSS=160.8 MB; 64 MB RSS=163.9 MB (bounded in-flight buffers, not linear in input) |
| signal_sf_stdin_pod5 | ok | dec - - on POD5 signal-sf container -> rc=0 bytes=14664 (expected 14664) |
| signal_sf_stdin_ontr | ok | dec - - on ONTR signal-sf container -> rc=0 bytes=188 (expected 188) |
| signal_sf_verify | ok | verify ONTR SF rc=0 POD5 SF rc=0 |
| signal_sf_recover_ontr | ok | recover ONTR SF rc=0 roundtrip=True |
| signal_sf_recover_pod5 | ok | recover POD5 SF rc=0 roundtrip=True |
| signal_sf_multiblock_stdin_recover | ok | multi-block ONTR SF (160232 B): stdin dec rc=0 recover rc=0 roundtrip=True |
| auto_tiny_fastq | info | enc --codec auto tiny FASTQ (85 B) -> ok, magic=b'@rea' |
| version_command | ok | version/--version/-V rc=0/0/0 text=True/True/True help_lists_version=True |
| libontzip_error_paths | ok | 11/11 libontzip checks pass |

## Serious findings

None.
