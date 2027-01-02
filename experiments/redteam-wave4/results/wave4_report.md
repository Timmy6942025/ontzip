# ONTZ Wave 4 red-team report

Generated: 2027-01-02T09:47:16Z
Binary: `build/ontzip` sha256 `36f2971395984dd69923bf89773ddffb3e762b020ce139ae5e174db5d0138237` size 11931395 B

## Summary

| Suite | rc | total | serious | counts |
|---|---:|---:|---:|---|
| corrupt | 0 | 16 | 0 | `{"ok": 16}` |
| fuzz | 0 | 21 | 0 | `{"ok": 21}` |
| stream | 0 | 22 | 0 | `{"ok": 22}` |
| cross_version | 0 | 47 | 0 | `{"ok": 47}` |
| platform | 0 | 43 | 0 | `{"ok": 43}` |
| audit | 0 | 48 | 0 | `{"info": 1, "ok": 47}` |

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
| fastq-nn | pass | file={'accepted_invalid': 14, 'clean_fail': 50} payload={'clean_fail': 56} |
| fastq-nn-v2 | pass | file={'accepted_invalid': 14, 'clean_fail': 50} payload={'clean_fail': 56} |
| signal-sf | pass | file={'accepted_invalid': 29, 'clean_fail': 35} payload={'clean_fail': 24} |
| fast5-sf | pass | file={'accepted_invalid': 47, 'clean_fail': 17} payload={'clean_fail': 24} |
| slow5-sf | pass | file={'accepted_invalid': 62, 'clean_fail': 2} payload={'clean_fail': 24} |
| blow5 | pass | file={'accepted_invalid': 34, 'clean_fail': 30} payload={'clean_fail': 24} |
| blow5-sf | pass | file={'accepted_invalid': 34, 'clean_fail': 30} payload={'clean_fail': 24} |

### stream

| Codec / fixture | status | detail |
|---|---|---|
| store | pass | stream={'enc_rss_mb': 6.0, 'dec_rss_mb': 8.7, 'enc_s': 0.07, 'dec_s': 0.07, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=15191', '4096': 'ok blocks=3798', '65536': 'ok blocks=238', '1M': 'ok blocks=15'} |
| signal | pass | stream={'enc_rss_mb': 8.6, 'dec_rss_mb': 9.6, 'enc_s': 0.23, 'dec_s': 0.13, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=32', '4096': 'ok blocks=32', '65536': 'ok blocks=32', '1M': 'ok blocks=11'} |
| signal-fst2 | pass | stream={'enc_rss_mb': 8.0, 'dec_rss_mb': 7.2, 'enc_s': 0.17, 'dec_s': 0.08, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=32', '4096': 'ok blocks=32', '65536': 'ok blocks=32', '1M': 'ok blocks=11'} |
| fastq | pass | stream={'enc_rss_mb': 11.6, 'dec_rss_mb': 10.8, 'enc_s': 0.15, 'dec_s': 0.06, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=12204', '4096': 'ok blocks=3755', '65536': 'ok blocks=244', '1M': 'ok blocks=16'} |
| delta | pass | stream={'enc_rss_mb': 8.6, 'dec_rss_mb': 8.7, 'enc_s': 0.08, 'dec_s': 0.07, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=15191', '4096': 'ok blocks=3798', '65536': 'ok blocks=238', '1M': 'ok blocks=15'} |
| pod5 | pass | stream={'enc_rss_mb': 19.2, 'dec_rss_mb': 21.2, 'enc_s': 0.38, 'dec_s': 0.04, 'rss_limit_mb': 128.0} bs={'65536': 'ok blocks=17', '1M': 'ok blocks=7'} |
| bam | pass | stream={'enc_rss_mb': 37.5, 'dec_rss_mb': 13.5, 'enc_s': 0.6, 'dec_s': 0.07, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=14556', '4096': 'ok blocks=3878', '65536': 'ok blocks=244', '1M': 'ok blocks=16'} |
| vcf | pass | stream={'enc_rss_mb': 44.9, 'dec_rss_mb': 14.4, 'enc_s': 0.5, 'dec_s': 0.17, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=15272', '4096': 'ok blocks=3884', '65536': 'ok blocks=245', '1M': 'ok blocks=16'} |
| bam2 | pass | stream={'enc_rss_mb': 25.4, 'dec_rss_mb': 10.9, 'enc_s': 0.98, 'dec_s': 5.17, 'rss_limit_mb': 1024} bs={'1M': 'ok blocks=1'} |
| fast5 | pass | stream={'enc_rss_mb': 160.7, 'dec_rss_mb': 52.1, 'enc_s': 1.0, 'dec_s': 0.18, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=150', '1M': 'ok blocks=10'} |
| slow5 | pass | stream={'enc_rss_mb': 85.8, 'dec_rss_mb': 19.9, 'enc_s': 0.41, 'dec_s': 0.12, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=38', '1M': 'ok blocks=3'} |
| bed | pass | stream={'enc_rss_mb': 36.6, 'dec_rss_mb': 7.4, 'enc_s': 0.38, 'dec_s': 0.29, 'rss_limit_mb': 128.0} bs={'1024': 'ok blocks=15164', '4096': 'ok blocks=3879', '65536': 'ok blocks=245', '1M': 'ok blocks=16'} |
| cram | pass | stream={'enc_rss_mb': 21.9, 'dec_rss_mb': 23.4, 'enc_s': 0.18, 'dec_s': 0.11, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=55', '1M': 'ok blocks=4'} |
| fastq-nn | pass | stream={'enc_rss_mb': 965.5, 'dec_rss_mb': 943.5, 'enc_s': 0.55, 'dec_s': 0.51, 'rss_limit_mb': 1024} bs={'1M': 'ok blocks=1'} |
| fastq-nn-v2 | pass | stream={'enc_rss_mb': 946.9, 'dec_rss_mb': 945.0, 'enc_s': 0.53, 'dec_s': 0.51, 'rss_limit_mb': 1024} bs={'1M': 'ok blocks=1'} |
| signal-sf | pass | stream={'enc_rss_mb': 16.3, 'dec_rss_mb': 11.7, 'enc_s': 0.9, 'dec_s': 0.72, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=32', '1M': 'ok blocks=4'} |
| fast5-sf | pass | stream={'enc_rss_mb': 177.5, 'dec_rss_mb': 52.1, 'enc_s': 3.84, 'dec_s': 0.18, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=150', '1M': 'ok blocks=10'} |
| slow5-sf | pass | stream={'enc_rss_mb': 100.8, 'dec_rss_mb': 19.9, 'enc_s': 1.17, 'dec_s': 0.12, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=38', '1M': 'ok blocks=3'} |
| blow5 | pass | stream={'enc_rss_mb': 190.7, 'dec_rss_mb': 69.4, 'enc_s': 1.57, 'dec_s': 0.69, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=150', '1M': 'ok blocks=10'} |
| blow5-sf | pass | stream={'enc_rss_mb': 193.5, 'dec_rss_mb': 69.4, 'enc_s': 4.37, 'dec_s': 0.69, 'rss_limit_mb': 1024} bs={'65536': 'ok blocks=150', '1M': 'ok blocks=10'} |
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
| oidx_v2 | pass | version=3 format=bam records=4 chroms=1 |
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
| fqz9_v2_random_access | pass | enc=ok sidecar=True version=3 records=4 get-record=0/180B get-read=0/180B full_dec=0 |
| fast5_random_access | pass | enc=ok sidecar=True records=2 full_dec=0 |
| slow5_random_access | pass | enc=ok sidecar=True records=2 full_dec=0 |
| blow5_random_access | pass | enc=ok sidecar=True version=3 records=2 get-record=0/83B full_dec=0 |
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
| ontc_stream_range | pass | counts={'blocks': 8, 'chunks': 18, 'range_ok': 20, 'bad_request': 3, 'bad_request_clean_fail': 3, 'crafted': 89, 'clean_fail': 78, 'accepted_valid': 11} container=NoneB |
| bamz_random_access | pass | counts={'blocks': 3, 'records': 11, 'bad': 12, 'bad_clean_fail': 9, 'bad_accepted_valid': 3, 'sidecar_bind': 2, 'sidecar': 17, 'sidecar_clean_fail': 32, 'sidecar_ok': 2, 'trunc_cases': 8, 'trunc_clean_fail': 48, 'flip_cases': 14, 'flip_clean_fail': 55, 'flip_ok': 1} container=NoneB |
| ontc_dna_cm | pass | counts={'blocks': 3, 'dna_cm_blocks': 3, 'raw_blocks': 0, 'zstd_blocks': 0, 'lzma_blocks': 0, 'range_ok': 7, 'opt_out_blocks': 3, 'opt_out_dna_cm': 0, 'opt_out_zstd': 3, 'opt_out_lzma': 0, 'opt_out_raw': 0, 'dna_cm_bytes': 49669, 'opt_out_bytes': 50008, 'crafted': 131, 'clean_fail': 123, 'accepted_valid': 8, 'cmd_ok': 24, 'cmd_clean_fail': 369} container=NoneB |
| vcf4_side_streams | pass | counts={'per_blocks': 1, 'block_method2': 2, 'crafted': 312, 'clean_fail': 186, 'accepted_valid': 126, 'cmd_ok': 183, 'cmd_clean_fail': 1065, 'per_method2_raw': 64000, 'per_method2_comp': 914, 'glob_blocks': 3, 'gside_method2': 2, 'side_method4': 12, 'global_blocks': 3, 'gside_method2_raw': 89600, 'gside_method2_comp': 1202} container=NoneB |
| ontc_bam_range | pass | counts={'crafted': 66, 'clean_fail': 55, 'accepted_valid': 49, 'bad_requests': 20, 'bad_clean_fail': 20} container=NoneB |
| fqz10_sme_batch | pass | counts={'default_T': 128, 'sme_off_T': 4, 'sme_t16_T': 16, 'canon_t16_T': 16, 'sme_t255_T': 192, 'crafted': 18, 'clean_fail': 18} container=NoneB |
| bamz6_default_block | pass | counts={'bam2_default_block_size': 6291456, 'bam2_explicit_8m_block_size': 8388608, 'bam2_explicit_32m_block_size': 33554432, 'bam2_profile_max_block_size': 33554432, 'bam2_profile_archive_block_size': 33554432, 'auto_profile_max_block_size': 33554432, 'bam_v1_default_block_size': 33554432} container=NoneB |
| fqz9_v3_paf | pass | counts={'good_enc': 'ok', 'good_dec': 'ok', 'good_verify': 'ok', 'good_info': 'ok', 'index_build': 'ok', 'get_record': 'ok', 'get_range': 'ok', 'dec_fai': 'ok', 'dec_no_ref': 'clean_fail', 'dec_missing_ref': 'clean_fail', 'dec_wrong_sha': 'clean_fail', 'dec_wrong_contig': 'clean_fail', 'dec_wrong_len': 'clean_fail', 'verify_wrong_sha': 'clean_fail', 'corrupt_hdr': 'clean_fail', 'corrupt_blkhdr': 'clean_fail', 'corrupt_payload': 'clean_fail', 'verify_corrupt_payload': 'clean_fail', 'trunc_10': 'clean_fail', 'trunc_half': 'clean_fail', 'verify_trunc_half': 'clean_fail', 'trunc_last1': 'clean_fail', 'append_1': 'clean_fail', 'arch_version': 'clean_fail', 'arch_rawlen': 'clean_fail', 'arch_meta': 'clean_fail', 'arch_trunc_half': 'clean_fail', 'arch_trunc_last1': 'clean_fail', 'false_match': 'clean_fail', 'wrong_ref_base': 'clean_fail', 'same_AA': 'clean_fail', 'same_aa': 'clean_fail', 'trunc_star': 'clean_fail', 'paf_no_cs': 'clean_fail', 'paf_garbage': 'clean_fail', 'paf_unknown_qname': 'clean_fail', 'paf_tend_mismatch': 'clean_fail', 'paf_missing_file': 'clean_fail', 'non_acgt_read': 'clean_fail', 'flag_bogus': 'rc2', 'flag_paf_non_nn': 'rc2', 'flag_paf_no_ref': 'rc2', 'flag_ref_no_paf': 'rc2', 'flag_random_access': 'rc2', 'flag_chunk_bases': 'rc2', 'flag_index_ref': 'clean_fail', 'old_dec': 'clean_fail', 'old_verify': 'clean_fail', 'old_enc': 'clean_fail'} container=NoneB |
| ontc_dna_cm2 | pass | counts={'blocks': 2, 'codec4_blocks': 1, 'codec3_blocks': 1, 'archive_bytes': 394631, 'range_ok': 7, 'pure_blocks': 2, 'pure_codec4': 2, 'pure_archive_bytes': 1051087, 'small_blocks': 3, 'small_codec3': 3, 'small_codec4': 0, 'opt_out_blocks': 2, 'opt_out_codec34': 0, 'opt_out_bytes': 1056017, 'crafted': 43, 'clean_fail': 38, 'accepted_valid': 5, 'accepted_mixed': 0, 'valid_labels': ['b0_plast', 'b1_plast', 'append_1', 'b0_meta_complen_p1', 'b1_meta_complen_m1'], 'old_extract_codec4': 'clean_fail', 'old_info_codec4': 'clean_fail', 'old_extract_codec3': 'ok', 'old_create_codec3': 'ok', 'old_archive_codec3': 3, 'new_extract_old_codec3': 'ok'} container=NoneB |
| fqz10_structured | pass | counts={'structured_flags': 5, 'structured_bytes': 347479, 'structured_dec': 'ok', 'rebuilt': 'ok', 'crafted': 34, 'clean_fail': 34, 'rawzstd_flags': 9, 'rawzstd_bytes': 338788, 'rawzstd_dec': 'ok', 'non_uuid_enc': 'clean_fail', 'v3_flags': 5, 'v3_header_mode': 0, 'v3_dec': 'ok', 'old_structured_dec': 'clean_fail', 'old_rawzstd_dec': 'clean_fail', 'old_structured_verify': 'clean_fail', 'old_v3_dec': 'clean_fail', 'old_v3_verify': 'clean_fail', 'old_syn_enc': 'ok', 'old_syn_flags': 3, 'new_dec_old_syn': 'ok', 'old_v3_enc': 'ok', 'new_dec_old_v3': 'ok'} container=NoneB |
| blow5_meta_v4 | pass | counts={'structured_bytes': 7879, 'meta_raw': 35292, 'meta_comp': 5982, 'fmt': 1, 'structured_dec': 'ok', 'rebuilt': 'ok', 'b5z3_bytes': 7879, 'b5z3_fmt': 1, 'b5z3_dec': 'ok', 'fallback_ok': 4, 'fallback_identical': 4, 'crafted': 27, 'clean_fail': 27, 'old_v4_dec': 'clean_fail', 'old_v4_verify': 'clean_fail', 'old_b5z3_dec': 'clean_fail', 'old_b5z3_verify': 'clean_fail', 'old_schema_enc': 'ok', 'old_schema_ver': 2, 'new_dec_old_schema': 'ok'} container=NoneB |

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
| pod5_to_ontr_samefile | ok | pod5-to-ontr same-file -> clean_fail: rc=2 stderr=ontzip: input and output are the same file: /var/folders/r8/w9xds5z127d19n169ppk8n880000gr/T/rt4-audit-dcq1lbb7/tiny.pod5 |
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
| bam_encode_batch_threads_rss | ok | 16MB BAM 1M blocks: enc RSS threads=4 -> ('ok', 70.6), threads=64 -> ('ok', 72.7) |
| vcf_encode_batch_threads_rss | ok | 16MB VCF 1M blocks: enc RSS threads=4 -> ('ok', 45.2), threads=64 -> ('ok', 44.6) |
| table_reads_whole_input | ok | table enc columnar: 2-col 20.9 MB RSS=134.5 MB; 20-col 32.0 MB RSS=48.4 MB (streams one column at a time; RSS bounded by largest column) |
| bench_reads_whole_input | ok | bench --codec store: 32 MB RSS=160.7 MB; 64 MB RSS=163.8 MB (bounded in-flight buffers, not linear in input) |
| signal_sf_stdin_pod5 | ok | dec - - on POD5 signal-sf container -> rc=0 bytes=14664 (expected 14664) |
| signal_sf_stdin_ontr | ok | dec - - on ONTR signal-sf container -> rc=0 bytes=188 (expected 188) |
| signal_sf_verify | ok | verify ONTR SF rc=0 POD5 SF rc=0 |
| signal_sf_recover_ontr | ok | recover ONTR SF rc=0 roundtrip=True |
| signal_sf_recover_pod5 | ok | recover POD5 SF rc=0 roundtrip=True |
| signal_sf_multiblock_stdin_recover | ok | multi-block ONTR SF (160232 B): stdin dec rc=0 recover rc=0 roundtrip=True |
| auto_tiny_fastq | info | enc --codec auto tiny FASTQ (85 B) -> ok, magic=b'@rea' |
| version_command | ok | version/--version/-V rc=0/0/0 text=True/True/True help_lists_version=True |
| help_threads_flags | ok | help lists --threads N on 7/7 commands |
| vcf_gzip_prefix_block_size | ok | gz=67151B raw=378629B block=16384 dec=ok match_raw=True match_gz=False |
| help_no_dna_cm | ok | top-level --help lists --no-dna-cm=True --no-lzma=True; `corpus` usage lists --no-dna-cm=True --no-lzma=True; docs/USAGE.md+docs/PLATFORM.md document both=True (Wave 13A: top-level --help corpus create line now lists both flags) |
| dna_cm_opt_out | ok | on={'dna_cm': 1} off={'zstd': 1} on_bytes=16717 off_bytes=16828 roundtrip=True |
| corpus_range_overflow | ok | corpus range offset=1 length=2^64-1 -> clean_fail: rc=2 stderr=corpus: range overflow: offset + length exceeds u64 (Wave 13A: offset+length overflow rejected with exit 2 before any trap; pre-existing trap on bf2b6537/86315f12/2d1052a7/4afd26f9) |
| bam2_default_block_size | ok | bam2_default=6291456 bam2_8M=8388608 bam2_profile_max=33554432 bam_v1_default=33554432 docs_6MiB=True roundtrip_ok=True |
| fqz10_sme_roundtrip | ok | sme_host=True default_T=128 sme0_T=4 sme_T16_T=16 canonical_T16_T=16 sme_T255_T=192 T16_bytes_equal=True roundtrip_ok=True |
| libontzip_error_paths | ok | 11/11 libontzip checks pass |

## Serious findings

None.
