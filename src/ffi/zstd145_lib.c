/* Unity build of vendored zstd 1.4.5 compression side with all exported
 * symbols prefixed zstd145_ so it can coexist with the system libzstd and the
 * other vendored zstd versions. Used only to reproduce VBZ 1.4.5 frames. */
#undef XXH_NAMESPACE
#include "zstd145_prefix.h"
#define ZSTD_createThreadPool zstd145_ZSTD_createThreadPool
#define ZSTD_freeThreadPool zstd145_ZSTD_freeThreadPool

#include "zstd-1.4.5/common/debug.c"
#include "zstd-1.4.5/common/entropy_common.c"
#include "zstd-1.4.5/common/error_private.c"
#include "zstd-1.4.5/common/fse_decompress.c"
#include "zstd-1.4.5/common/pool.c"
#include "zstd-1.4.5/common/threading.c"
#include "zstd-1.4.5/common/xxhash.c"
#include "zstd-1.4.5/common/zstd_common_patched.c"
#include "zstd-1.4.5/compress/fse_compress.c"
#include "zstd-1.4.5/compress/hist.c"
#include "zstd-1.4.5/compress/huf_compress.c"
#include "zstd-1.4.5/compress/zstd_compress.c"
#include "zstd-1.4.5/compress/zstd_compress_literals.c"
#include "zstd-1.4.5/compress/zstd_compress_sequences.c"
#include "zstd-1.4.5/compress/zstd_compress_superblock.c"
#include "zstd-1.4.5/compress/zstd_double_fast.c"
#include "zstd-1.4.5/compress/zstd_fast.c"
#include "zstd-1.4.5/compress/zstd_lazy.c"
#include "zstd-1.4.5/compress/zstd_ldm.c"
#include "zstd-1.4.5/compress/zstd_opt.c"
#include "zstd-1.4.5/compress/zstdmt_compress.c"
