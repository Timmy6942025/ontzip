#ifndef CRAM_NATIVE_H
#define CRAM_NATIVE_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Encode BAM -> CRAM v3.1. level: gzip level (6/9). mode: 0 auto, 1 gzip, 2 rans.
   max_records/max_bases control slice chunking (0 = defaults). Returns 0 on success. */
int cram_encode_file(const char *bam_path, const char *ref_path, const char *out_path,
                     int level, int mode, int max_records, int max_bases);

/* Decode CRAM v3.1 -> SAM (out_bam=0) or BAM (out_bam=1). ref_path may be NULL
   for embedded-reference CRAMs. Returns 0 on success. */
int cram_decode_file(const char *cram_path, const char *ref_path, const char *out_path,
                     int out_bam);

/* Like cram_decode_file, but controls whether the SAM header is emitted. */
int cram_decode_file_ex(const char *cram_path, const char *ref_path, const char *out_path,
                        int out_bam, int include_header);

/* Round-trip self test: encode BAM to CRAM, decode CRAM to SAM, compare to
   samtools-independent BAM->SAM rendering? This only checks our own decode
   matches our own encode; external interop is verified with samtools. */
int cram_selftest(const char *bam_path, const char *ref_path, const char *tmp_cram,
                  const char *tmp_sam);

/* Last operation stats (for Blood wrapper / reporting). */
int64_t cram_last_records(void);
int64_t cram_last_bases(void);
int64_t cram_last_bytes(void);
int64_t cram_last_containers(void);
int64_t cram_last_blocks(void);
int64_t cram_last_ms(void);

#ifdef __cplusplus
}
#endif

#endif
