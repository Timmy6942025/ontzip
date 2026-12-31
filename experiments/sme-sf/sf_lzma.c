// Vendored public-domain LZMA SDK wrapper for SF model compression (codec 2).
// LZMA_Alone format: 5-byte props + 8-byte uncompressed size (LE) + LZMA stream.
// Single-threaded (Z7_ST) with fixed encoder props so archives are deterministic
// across platforms. The SDK sources live in third_party/lzma-sdk/ and all their
// global symbols are prefixed via lzma_prefix.h.
#include "../../third_party/lzma-sdk/lzma_prefix.h"
#define Z7_ST 1
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmacro-redefined"
#include "../../third_party/lzma-sdk/CpuArch.c"
#include "../../third_party/lzma-sdk/LzFind.c"
#include "../../third_party/lzma-sdk/LzmaDec.c"
#include "../../third_party/lzma-sdk/LzmaEnc.c"
#pragma clang diagnostic pop
#include <stdlib.h>
#include <string.h>

static void *sf_lzma_alloc(ISzAllocPtr p, size_t size) { (void)p; return malloc(size); }
static void sf_lzma_free(ISzAllocPtr p, void *addr) { (void)p; free(addr); }
static const ISzAlloc g_sf_lzma_alloc = { sf_lzma_alloc, sf_lzma_free };

int sf_lzma_alone_compress(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_cap, size_t *out_len) {
    if (!src || !dst || !out_len || dst_cap < 13) return -1;
    CLzmaEncProps props;
    LzmaEncProps_Init(&props);
    props.level = 9;
    props.dictSize = 10240;
    props.lc = 0;
    props.lp = 0;
    props.pb = 2;
    props.algo = 1;
    props.fb = 48;
    props.btMode = 0;
    props.numHashBytes = 5;
    props.mc = 0;
    props.writeEndMark = 0;
    props.numThreads = 1;
    LzmaEncProps_Normalize(&props);
    uint8_t props_enc[LZMA_PROPS_SIZE];
    SizeT props_size = LZMA_PROPS_SIZE;
    SizeT dest_len = dst_cap - 13;
    SRes res = LzmaEncode(dst + 13, &dest_len, src, src_len, &props, props_enc, &props_size, 0, NULL, &g_sf_lzma_alloc, &g_sf_lzma_alloc);
    if (res != SZ_OK || props_size != LZMA_PROPS_SIZE) return -1;
    memcpy(dst, props_enc, 5);
    uint64_t n = (uint64_t)src_len;
    for (int i = 0; i < 8; i++) dst[5 + i] = (uint8_t)(n >> (8 * i));
    *out_len = 13 + (size_t)dest_len;
    return 0;
}

int sf_lzma_alone_decompress(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_len) {
    if (!src || !dst || src_len < 13) return -1;
    uint64_t n = 0;
    for (int i = 0; i < 8; i++) n |= (uint64_t)src[5 + i] << (8 * i);
    if (n != (uint64_t)dst_len) return -1;
    SizeT dec_len = dst_len;
    SizeT in_len = src_len - 13;
    ELzmaStatus status = LZMA_STATUS_NOT_SPECIFIED;
    SRes res = LzmaDecode(dst, &dec_len, src + 13, &in_len, src, 5, LZMA_FINISH_END, &status, &g_sf_lzma_alloc);
    if (res != SZ_OK || dec_len != dst_len) return -1;
    if (status != LZMA_STATUS_MAYBE_FINISHED_WITHOUT_MARK && status != LZMA_STATUS_FINISHED_WITH_MARK) return -1;
    return 0;
}

int sf_lzma_alone_compress_ex(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_cap, size_t *out_len,
                              uint32_t dict_size, int lc, int lp, int pb, int fb, int bt_mode, int mc) {
    if (!src || !dst || !out_len || dst_cap < 13) return -1;
    CLzmaEncProps props;
    LzmaEncProps_Init(&props);
    props.level = 9;
    props.dictSize = dict_size;
    props.lc = lc;
    props.lp = lp;
    props.pb = pb;
    props.algo = 1;
    props.fb = fb;
    props.btMode = bt_mode;
    props.numHashBytes = 4;
    props.mc = mc;
    props.writeEndMark = 0;
    props.numThreads = 1;
    LzmaEncProps_Normalize(&props);
    uint8_t props_enc[LZMA_PROPS_SIZE];
    SizeT props_size = LZMA_PROPS_SIZE;
    SizeT dest_len = dst_cap - 13;
    SRes res = LzmaEncode(dst + 13, &dest_len, src, src_len, &props, props_enc, &props_size, 0, NULL, &g_sf_lzma_alloc, &g_sf_lzma_alloc);
    if (res != SZ_OK || props_size != LZMA_PROPS_SIZE) return -1;
    memcpy(dst, props_enc, 5);
    uint64_t n = (uint64_t)src_len;
    for (int i = 0; i < 8; i++) dst[5 + i] = (uint8_t)(n >> (8 * i));
    *out_len = 13 + (size_t)dest_len;
    return 0;
}
