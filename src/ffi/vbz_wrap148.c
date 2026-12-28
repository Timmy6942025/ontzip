#include "zstd148_api.h"

size_t vbz148_compress(const void *src, size_t n, void *dst, size_t cap, int level) {
    size_t r = zstd148_ZSTD_compress(dst, cap, src, n, level);
    if (zstd148_ZSTD_isError(r)) return (size_t)-1;
    return r;
}
