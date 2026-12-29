// LZMA_Alone model-section compression for FQZ10 (fastq-nn).
// macOS links system liblzma; non-Apple/static builds use the vendored LZMA SDK
// wrappers in src/ffi/sf_lzma.c (same LZMA_Alone bitstream format).
#include <stdint.h>
#include <stddef.h>

#ifdef __APPLE__
#include <lzma.h>

int64_t fqz10_lzma_compress(const uint8_t *src, size_t n, uint8_t *dst, size_t cap) {
    if (!src || !dst || cap < 32) return -1;
    lzma_stream strm = LZMA_STREAM_INIT;
    lzma_options_lzma opts;
    if (lzma_lzma_preset(&opts, 6)) return -1;
    if (lzma_alone_encoder(&strm, &opts) != LZMA_OK) return -1;
    strm.next_in = src;
    strm.avail_in = n;
    strm.next_out = dst;
    strm.avail_out = cap;
    lzma_ret r = lzma_code(&strm, LZMA_FINISH);
    int64_t out = (r == LZMA_STREAM_END) ? (int64_t)strm.total_out : -1;
    lzma_end(&strm);
    return out;
}

int fqz10_lzma_decompress(const uint8_t *src, size_t n, uint8_t *dst, size_t out_n) {
    if (!src || !dst || n < 13) return -1;
    lzma_stream strm = LZMA_STREAM_INIT;
    if (lzma_alone_decoder(&strm, UINT64_MAX) != LZMA_OK) return -1;
    strm.next_in = src;
    strm.avail_in = n;
    strm.next_out = dst;
    strm.avail_out = out_n;
    lzma_ret r = lzma_code(&strm, LZMA_FINISH);
    int ok = (r == LZMA_STREAM_END && strm.total_out == out_n && strm.avail_in == 0);
    lzma_end(&strm);
    return ok ? 0 : -1;
}
#else
int sf_lzma_alone_compress(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_cap, size_t *out_len);
int sf_lzma_alone_decompress(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_len);

int64_t fqz10_lzma_compress(const uint8_t *src, size_t n, uint8_t *dst, size_t cap) {
    size_t out = 0;
    if (sf_lzma_alone_compress(src, n, dst, cap, &out) != 0) return -1;
    return (int64_t)out;
}

int fqz10_lzma_decompress(const uint8_t *src, size_t n, uint8_t *dst, size_t out_n) {
    return sf_lzma_alone_decompress(src, n, dst, out_n);
}
#endif
