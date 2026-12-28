#include "fast5_v2.h"
#include "svb_zd.h"
#include "hash128.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/resource.h>
#include <zlib.h>
#include <zstd.h>

extern size_t vbz145_compress(const void *src, size_t n, void *dst, size_t cap, int level);
extern size_t vbz148_compress(const void *src, size_t n, void *dst, size_t cap, int level);

static void set_err(char *err, size_t cap, const char *msg) {
    if (err && cap) snprintf(err, cap, "%s", msg);
}

int64_t f5_chunk_raw(const uint8_t *stored, size_t stored_len, uint32_t filter_id,
                     uint32_t filter_mask, uint32_t cd0, uint32_t cd1, uint32_t cd2,
                     uint32_t cd3, uint32_t cd_n, uint32_t raw_len, uint8_t *out,
                     size_t out_cap, char *err, size_t err_cap) {
    (void)cd0; (void)cd1; (void)cd2; (void)cd3; (void)cd_n;
    if (!stored || !out || out_cap < raw_len) {
        set_err(err, err_cap, "bad raw buffer");
        return -1;
    }
    if (filter_mask != 0 || filter_id == 0) {
        if (stored_len > raw_len) {
            set_err(err, err_cap, "unfiltered chunk length mismatch");
            return -1;
        }
        memcpy(out, stored, stored_len);
        return (int64_t)stored_len;
    }
    if (filter_id == 1) {
        uLongf dl = (uLongf)raw_len;
        int zr = uncompress(out, &dl, stored, (uLong)stored_len);
        if (zr != Z_OK || dl > raw_len) {
            set_err(err, err_cap, "deflate inflate failed");
            return -1;
        }
        return (int64_t)dl;
    }
    if (filter_id == 32020) {
        if (stored_len < 4) {
            set_err(err, err_cap, "vbz chunk too small");
            return -1;
        }
        uint32_t vbz_raw_len = 0;
        memcpy(&vbz_raw_len, stored, 4);
        if (vbz_raw_len > raw_len || (vbz_raw_len & 1) != 0) {
            set_err(err, err_cap, "vbz raw length mismatch");
            return -1;
        }
        const uint8_t *frame = stored + 4;
        size_t frame_len = stored_len - 4;
        unsigned long long fcs = ZSTD_getFrameContentSize(frame, frame_len);
        size_t svb_len = 0;
        uint8_t *svb_buf = NULL;
        if (fcs != ZSTD_CONTENTSIZE_UNKNOWN && fcs != ZSTD_CONTENTSIZE_ERROR && fcs <= (1ULL << 30)) {
            svb_len = (size_t)fcs;
            svb_buf = (uint8_t *)malloc(svb_len ? svb_len : 1);
        } else {
            svb_len = (size_t)raw_len * 3 + 1024;
            svb_buf = (uint8_t *)malloc(svb_len);
        }
        if (!svb_buf) {
            set_err(err, err_cap, "out of memory");
            return -1;
        }
        size_t dr = ZSTD_decompress(svb_buf, svb_len, frame, frame_len);
        if (ZSTD_isError(dr)) {
            free(svb_buf);
            set_err(err, err_cap, "vbz zstd decompress failed");
            return -1;
        }
        svb_len = dr;
        uint8_t *pref = (uint8_t *)malloc(svb_len + 4);
        if (!pref) {
            free(svb_buf);
            set_err(err, err_cap, "out of memory");
            return -1;
        }
        uint32_t ns = vbz_raw_len / 2;
        memcpy(pref, &ns, 4);
        memcpy(pref + 4, svb_buf, svb_len);
        free(svb_buf);
        int64_t r = svb_zd_decode_buf(pref, svb_len + 4, out, out_cap);
        free(pref);
        if (r != (int64_t)vbz_raw_len) {
            set_err(err, err_cap, "vbz svb decode failed");
            return -1;
        }
        return r;
    }
    set_err(err, err_cap, "unsupported filter");
    return -1;
}

int64_t f5_chunk_encode_variant(const uint8_t *raw, size_t raw_len, uint32_t filter_id,
                                uint32_t filter_mask, uint32_t cd0, uint32_t cd1,
                                uint32_t cd2, uint32_t cd3, uint32_t cd_n,
                                uint32_t variant, uint32_t vbz_ver, uint8_t *out,
                                size_t out_cap, char *err, size_t err_cap) {
    (void)cd1; (void)cd2; (void)cd3;
    if (!raw || !out) {
        set_err(err, err_cap, "null buffer");
        return -1;
    }
    if (filter_mask != 0 || filter_id == 0) {
        if (out_cap < raw_len) {
            set_err(err, err_cap, "output buffer too small");
            return -1;
        }
        memcpy(out, raw, raw_len);
        return (int64_t)raw_len;
    }
    if (filter_id == 1) {
        int level = cd_n > 0 ? (int)cd0 : 6;
        if (level < 0 || level > 9) level = 6;
        int strategy = Z_DEFAULT_STRATEGY;
        if (variant == 1) strategy = Z_RLE;
        else if (variant == 2) strategy = Z_FILTERED;
        else if (variant == 3) strategy = Z_HUFFMAN_ONLY;
        else if (variant == 4) strategy = Z_FIXED;
        z_stream strm;
        memset(&strm, 0, sizeof(strm));
        if (deflateInit2(&strm, level, Z_DEFLATED, 15, 8, strategy) != Z_OK) {
            set_err(err, err_cap, "deflate init failed");
            return -1;
        }
        strm.next_in = (Bytef *)raw;
        strm.avail_in = (uInt)raw_len;
        strm.next_out = out;
        strm.avail_out = (uInt)out_cap;
        int zr = deflate(&strm, Z_FINISH);
        size_t total = (size_t)strm.total_out;
        deflateEnd(&strm);
        if (zr != Z_STREAM_END) {
            set_err(err, err_cap, "deflate compress failed");
            return -1;
        }
        return (int64_t)total;
    }
    if (filter_id == 32020) {
        if ((raw_len & 1) != 0) {
            set_err(err, err_cap, "odd raw signal length");
            return -1;
        }
        if (out_cap < 4) {
            set_err(err, err_cap, "output buffer too small");
            return -1;
        }
        size_t svb_cap = raw_len * 3 + 1024;
        uint8_t *svb_buf = (uint8_t *)malloc(svb_cap);
        if (!svb_buf) {
            set_err(err, err_cap, "out of memory");
            return -1;
        }
        int64_t enc_len = svb_zd_encode_buf(raw, raw_len, svb_buf, svb_cap);
        if (enc_len < 4) {
            free(svb_buf);
            set_err(err, err_cap, "svb encode failed");
            return -1;
        }
        const uint8_t *svb_stream = svb_buf + 4;
        size_t svb_stream_len = (size_t)enc_len - 4;
        size_t frame_cap = out_cap - 4;
        size_t frame_len;
        if (vbz_ver == 1) {
            frame_len = vbz145_compress(svb_stream, svb_stream_len, out + 4, frame_cap, 1);
        } else if (vbz_ver == 2) {
            frame_len = vbz148_compress(svb_stream, svb_stream_len, out + 4, frame_cap, 1);
        } else {
            free(svb_buf);
            set_err(err, err_cap, "bad vbz version");
            return -1;
        }
        free(svb_buf);
        if (frame_len == (size_t)-1 || frame_len == 0 || frame_len > frame_cap) {
            set_err(err, err_cap, "vbz zstd compress failed");
            return -1;
        }
        uint32_t rl = (uint32_t)raw_len;
        memcpy(out, &rl, 4);
        return (int64_t)(4 + frame_len);
    }
    set_err(err, err_cap, "unsupported filter");
    return -1;
}

size_t f5_zstd_bound(size_t n) { return ZSTD_compressBound(n); }

int64_t f5_zstd_compress(const uint8_t *src, size_t n, uint8_t *out,
                         size_t out_cap, int level, char *err, size_t err_cap) {
    size_t r = ZSTD_compress(out, out_cap, src, n, level);
    if (ZSTD_isError(r)) {
        set_err(err, err_cap, ZSTD_getErrorName(r));
        return -1;
    }
    return (int64_t)r;
}

int64_t f5_zstd_decompress(const uint8_t *src, size_t n, uint8_t *out,
                           size_t out_cap, char *err, size_t err_cap) {
    size_t r = ZSTD_decompress(out, out_cap, src, n);
    if (ZSTD_isError(r)) {
        set_err(err, err_cap, ZSTD_getErrorName(r));
        return -1;
    }
    return (int64_t)r;
}

static uint32_t crc32c_table[256];
static int crc32c_init_done = 0;

static void crc32c_init(void) {
    if (crc32c_init_done) return;
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t c = i;
        for (int k = 0; k < 8; k++) {
            c = (c & 1) ? (0x82F63B78u ^ (c >> 1)) : (c >> 1);
        }
        crc32c_table[i] = c;
    }
    crc32c_init_done = 1;
}

uint32_t f5_crc32c(const uint8_t *data, size_t n) {
    crc32c_init();
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
        c = crc32c_table[(c ^ data[i]) & 0xFFu] ^ (c >> 8);
    }
    return c ^ 0xFFFFFFFFu;
}

void f5_hash128(const uint8_t *data, size_t n, uint8_t *out16, size_t out_cap) {
    if (out_cap < 16) return;
    f5v2_hash128(data, n, out16);
}

uint64_t f5_peak_rss_kb(void) {
    struct rusage ru;
    if (getrusage(RUSAGE_SELF, &ru) != 0) return 0;
#ifdef __APPLE__
    return (uint64_t)ru.ru_maxrss / 1024;
#else
    return (uint64_t)ru.ru_maxrss;
#endif
}
