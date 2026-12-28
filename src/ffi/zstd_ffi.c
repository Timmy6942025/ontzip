#include <stddef.h>
#include <stdint.h>
#include "zstd160_api.h"

size_t ontzip_zstd_bound(size_t n) { return ZSTD_compressBound(n); }

int64_t ontzip_zstd_compress(const uint8_t *src, size_t n, uint8_t *dst, size_t cap, int32_t level) {
    if (n > 0 && (!src || !dst)) return -1;
    if (!dst) return -1;
    const void *p = n > 0 ? (const void *)src : (const void *)"";
    size_t r = ZSTD_compress(dst, cap, p, n, (int)level);
    if (ZSTD_isError(r)) return -1;
    return (int64_t)r;
}

int64_t ontzip_zstd_decompress(const uint8_t *src, size_t n, uint8_t *dst, size_t cap) {
    if (n == 0 || !src || !dst) return -1;
    size_t r = ZSTD_decompress(dst, cap, src, n);
    if (ZSTD_isError(r)) return -1;
    return (int64_t)r;
}
