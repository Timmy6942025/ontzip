/* Unity build of vendored zstd 1.5.0 compression library with all exported
 * symbols prefixed zstd150_ so it can coexist with the system libzstd (1.6.0).
 * Only the compression side (lib/common + lib/compress) is built. */
#include "zstd150_prefix.h"
#define ZSTD_createThreadPool zstd150_ZSTD_createThreadPool
#define ZSTD_freeThreadPool zstd150_ZSTD_freeThreadPool

#include "common/debug.c"
#include "common/entropy_common.c"
#include "common/error_private.c"
#include "common/fse_decompress.c"
#include "common/pool.c"
#include "common/threading.c"
#include "common/xxhash.c"
#include "zstd150_common.c"
#include "compress/fse_compress.c"
#include "compress/hist.c"
#include "compress/huf_compress.c"
#include "compress/zstd_compress.c"
#include "compress/zstd_compress_literals.c"
#include "compress/zstd_compress_sequences.c"
#include "compress/zstd_compress_superblock.c"
#include "compress/zstd_double_fast.c"
#include "compress/zstd_fast.c"
#include "compress/zstd_lazy.c"
#include "compress/zstd_ldm.c"
#include "compress/zstd_opt.c"
#include "compress/zstdmt_compress.c"

#include <stddef.h>

size_t vbz_zstd150_compress(const void *src, size_t src_size, void *dst,
                            size_t dst_cap, int level) {
    return ZSTD_compress(dst, dst_cap, src, src_size, level);
}

size_t vbz_zstd150_bound(size_t src_size) {
    return ZSTD_compressBound(src_size);
}

unsigned vbz_zstd150_is_error(size_t code) {
    return ZSTD_isError(code);
}

const char *vbz_zstd150_version(void) {
    return ZSTD_versionString();
}
