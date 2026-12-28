#ifndef POD5_VBZ_ZSTD160_API_H
#define POD5_VBZ_ZSTD160_API_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* libzstd entry points used by pod5_reader.c and zstd_ffi.c. Declared here so
 * the vendored zstd 1.5.0 headers (prefixed symbols) can live on the include
 * path without shadowing the system zstd.h. */
typedef struct ZSTD_CCtx_s ZSTD_CCtx;
ZSTD_CCtx *ZSTD_createCCtx(void);
size_t ZSTD_compressCCtx(ZSTD_CCtx *cctx, void *dst, size_t dstCapacity,
                         const void *src, size_t srcSize, int compressionLevel);
size_t ZSTD_compress(void *dst, size_t dstCapacity, const void *src,
                     size_t srcSize, int compressionLevel);
size_t ZSTD_decompress(void *dst, size_t dstCapacity, const void *src,
                       size_t compressedSize);
size_t ZSTD_compressBound(size_t srcSize);
unsigned ZSTD_isError(size_t code);
const char *ZSTD_getErrorName(size_t code);

#ifdef __cplusplus
}
#endif

#endif
