#ifndef CRAM_CODECS_H
#define CRAM_CODECS_H

#include "cram_common.h"

/* Block compression methods from CRAM v3.1 */
#define CRAM_METHOD_RAW     0
#define CRAM_METHOD_GZIP    1
#define CRAM_METHOD_BZIP2   2
#define CRAM_METHOD_LZMA    3
#define CRAM_METHOD_RANS4x8 4
#define CRAM_METHOD_RANS_Nx16 5
#define CRAM_METHOD_ARITH   6
#define CRAM_METHOD_FQZCOMP 7
#define CRAM_METHOD_TOK3    8

/* Compress a block. mode: 0=auto (raw/gzip/rans), 1=gzip only, 2=rans only.
   content_id selects a pruned rANS variant set for known CRAM data series.
   Appends compressed bytes to out (clears out first). Sets *method_out. */
int cram_compress_block(const uint8_t *in, size_t n, int level, int mode, int content_id,
                        Buf *out, int *method_out);

/* Decompress a CRAM block. Returns 0 on success, -1 on error. */
int cram_decompress_block(int method, const uint8_t *in, size_t n, size_t usize,
                          Buf *out);

/* rANS Nx16 top-level (CRAM method 5) */
int rans_nx16_compress(const uint8_t *in, size_t n, int order, int do_rle, int do_pack,
                       Buf *out);
int rans_nx16_decompress(const uint8_t *in, size_t n, Buf *out);

/* rANS 4x8 (CRAM method 4) */
int rans4x8_decompress(const uint8_t *in, size_t n, Buf *out);

/* Archive codecs (method 6/7/8) */
int arith_decompress(const uint8_t *in, size_t n, Buf *out);
int fqzcomp_decompress(const uint8_t *in, size_t n, Buf *out);
int tok3_decompress(const uint8_t *in, size_t n, Buf *out);

#endif
