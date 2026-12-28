#ifndef ONTZIP_SLOW5_V2_H
#define ONTZIP_SLOW5_V2_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

size_t s5_zstd_bound(size_t n);
int64_t s5_zstd_compress(const uint8_t *src, size_t n, uint8_t *out,
                         size_t out_cap, int level, char *err, size_t err_cap);
int64_t s5_zstd_decompress(const uint8_t *src, size_t n, uint8_t *out,
                           size_t out_cap, char *err, size_t err_cap);
int64_t s5_zstd_frame_size(const uint8_t *src, size_t n);
int64_t s5_zlib_compress(const uint8_t *src, size_t n, uint8_t *out,
                         size_t out_cap, int level, char *err, size_t err_cap);
int64_t s5_zlib_decompress(const uint8_t *src, size_t n, uint8_t *out,
                           size_t out_cap, char *err, size_t err_cap);
int64_t s5_zlib_uncompressed_size(const uint8_t *src, size_t n);
int64_t s5_svb_zd_decode(const uint8_t *src, size_t n, uint8_t *out,
                         size_t out_cap, char *err, size_t err_cap);
int64_t s5_svb_zd_encode(const uint8_t *raw, size_t raw_len, uint8_t *out,
                         size_t out_cap, char *err, size_t err_cap);
int64_t s5_format_i16_csv(const uint8_t *raw, size_t raw_len, size_t n_samples,
                          uint8_t *out, size_t out_cap, char *err,
                          size_t err_cap);
int64_t s5_parse_i16_csv(const uint8_t *text, size_t len, uint8_t *out,
                         size_t out_cap, char *err, size_t err_cap);
uint32_t s5_crc32c(const uint8_t *data, size_t n);
void s5_hash128(const uint8_t *data, size_t n, uint8_t *out16, size_t out_cap);
uint64_t s5_peak_rss_kb(void);

#ifdef __cplusplus
}
#endif

#endif
