#ifndef ONTZIP_ZSTD145_API_H
#define ONTZIP_ZSTD145_API_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

size_t zstd145_ZSTD_compress(void *dst, size_t dstCapacity, const void *src,
                             size_t srcSize, int compressionLevel);
unsigned zstd145_ZSTD_isError(size_t code);
size_t zstd145_ZSTD_compressBound(size_t srcSize);

#ifdef __cplusplus
}
#endif

#endif
