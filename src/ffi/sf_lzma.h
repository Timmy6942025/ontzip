#ifndef SF_LZMA_H
#define SF_LZMA_H
#include <stdint.h>
#include <stddef.h>

int sf_lzma_alone_compress(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_cap, size_t *out_len);
int sf_lzma_alone_decompress(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_len);
#endif
