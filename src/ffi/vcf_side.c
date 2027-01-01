// VCF4 side-stream compressors: LZMA_Alone (vendored LZMA SDK, deterministic
// across platforms) and DNA context-mixing (VCF REF/ALT streams).
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

int sf_lzma_alone_compress_ex(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_cap, size_t *out_len,
                              uint32_t dict_size, int lc, int lp, int pb, int fb, int bt_mode, int mc);
int sf_lzma_alone_decompress(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_len);

int64_t vcf_lzma_side_compress(const uint8_t *src, size_t n, uint8_t *dst, size_t cap, uint32_t dict_size) {
    if (!src || !dst || n == 0 || cap < 13) return -1;
    if (dict_size < 4096) dict_size = 4096;
    size_t out = 0;
    if (sf_lzma_alone_compress_ex(src, n, dst, cap, &out, dict_size, 3, 0, 2, 273, 1, 0) != 0) return -1;
    return (int64_t)out;
}

int64_t vcf_lzma_side_decompress(const uint8_t *src, size_t n, uint8_t *dst, size_t out_n) {
    if (!src || !dst || n < 13 || out_n == 0) return -1;
    if (sf_lzma_alone_decompress(src, n, dst, out_n) != 0) return -1;
    return (int64_t)out_n;
}
