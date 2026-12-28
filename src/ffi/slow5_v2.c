#include "slow5_v2.h"
#include "svb_zd.h"
#include "hash128.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <zlib.h>
#include <zstd.h>

static void set_err(char *err, size_t cap, const char *msg) {
    if (err && cap) snprintf(err, cap, "%s", msg);
}

size_t s5_zstd_bound(size_t n) { return ZSTD_compressBound(n); }

int64_t s5_zstd_compress(const uint8_t *src, size_t n, uint8_t *out,
                         size_t out_cap, int level, char *err, size_t err_cap) {
    size_t r = ZSTD_compress(out, out_cap, src, n, level);
    if (ZSTD_isError(r)) {
        set_err(err, err_cap, ZSTD_getErrorName(r));
        return -1;
    }
    return (int64_t)r;
}

int64_t s5_zstd_decompress(const uint8_t *src, size_t n, uint8_t *out,
                           size_t out_cap, char *err, size_t err_cap) {
    size_t r = ZSTD_decompress(out, out_cap, src, n);
    if (ZSTD_isError(r)) {
        set_err(err, err_cap, ZSTD_getErrorName(r));
        return -1;
    }
    return (int64_t)r;
}

int64_t s5_zstd_frame_size(const uint8_t *src, size_t n) {
    unsigned long long sz = ZSTD_getFrameContentSize(src, n);
    if (sz == ZSTD_CONTENTSIZE_UNKNOWN || sz == ZSTD_CONTENTSIZE_ERROR) return -1;
    return (int64_t)sz;
}

int64_t s5_zlib_compress(const uint8_t *src, size_t n, uint8_t *out,
                         size_t out_cap, int level, char *err, size_t err_cap) {
    uLongf cl = (uLongf)out_cap;
    int zr = compress2(out, &cl, src, (uLong)n, level);
    if (zr != Z_OK) {
        set_err(err, err_cap, "zlib compress failed");
        return -1;
    }
    return (int64_t)cl;
}

int64_t s5_zlib_decompress(const uint8_t *src, size_t n, uint8_t *out,
                           size_t out_cap, char *err, size_t err_cap) {
    uLongf dl = (uLongf)out_cap;
    int zr = uncompress(out, &dl, src, (uLong)n);
    if (zr != Z_OK) {
        set_err(err, err_cap, "zlib decompress failed");
        return -1;
    }
    return (int64_t)dl;
}

int64_t s5_zlib_uncompressed_size(const uint8_t *src, size_t n) {
    z_stream strm;
    memset(&strm, 0, sizeof(strm));
    if (inflateInit(&strm) != Z_OK) return -1;
    strm.next_in = (Bytef *)src;
    strm.avail_in = (uInt)n;
    uint8_t buf[65536];
    int ret = Z_OK;
    while (ret == Z_OK) {
        strm.next_out = buf;
        strm.avail_out = sizeof(buf);
        ret = inflate(&strm, Z_NO_FLUSH);
        if (ret != Z_OK && ret != Z_STREAM_END) {
            inflateEnd(&strm);
            return -1;
        }
    }
    uint64_t total = strm.total_out;
    inflateEnd(&strm);
    if (ret != Z_STREAM_END) return -1;
    return (int64_t)total;
}

int64_t s5_svb_zd_decode(const uint8_t *src, size_t n, uint8_t *out,
                         size_t out_cap, char *err, size_t err_cap) {
    int64_t r = svb_zd_decode_buf(src, n, out, out_cap);
    if (r < 0) {
        set_err(err, err_cap, "svb-zd decode failed");
        return -1;
    }
    return r;
}

int64_t s5_svb_zd_encode(const uint8_t *raw, size_t raw_len, uint8_t *out,
                         size_t out_cap, char *err, size_t err_cap) {
    int64_t r = svb_zd_encode_buf(raw, raw_len, out, out_cap);
    if (r < 0) {
        set_err(err, err_cap, "svb-zd encode failed");
        return -1;
    }
    return r;
}

int64_t s5_format_i16_csv(const uint8_t *raw, size_t raw_len, size_t n_samples,
                          uint8_t *out, size_t out_cap, char *err,
                          size_t err_cap) {
    if (raw_len < n_samples * 2) {
        set_err(err, err_cap, "raw buffer too small");
        return -1;
    }
    const int16_t *s = (const int16_t *)raw;
    size_t pos = 0;
    char tmp[16];
    for (size_t i = 0; i < n_samples; i++) {
        int len = snprintf(tmp, sizeof(tmp), "%d", (int)s[i]);
        if (pos + (size_t)len + (i + 1 < n_samples ? 1 : 0) > out_cap) {
            set_err(err, err_cap, "csv output too small");
            return -1;
        }
        memcpy(out + pos, tmp, (size_t)len);
        pos += (size_t)len;
        if (i + 1 < n_samples) out[pos++] = ',';
    }
    return (int64_t)pos;
}

int64_t s5_parse_i16_csv(const uint8_t *text, size_t len, uint8_t *out,
                         size_t out_cap, char *err, size_t err_cap) {
    if (len == 0) {
        return 0;
    }
    int16_t *dst = (int16_t *)out;
    size_t max_samples = out_cap / 2;
    size_t ns = 0;
    size_t i = 0;
    while (i < len) {
        int neg = 0;
        if (text[i] == '-') {
            neg = 1;
            i++;
        }
        if (i >= len || text[i] < '0' || text[i] > '9') {
            set_err(err, err_cap, "bad csv number");
            return -1;
        }
        int32_t v = 0;
        while (i < len && text[i] >= '0' && text[i] <= '9') {
            v = v * 10 + (text[i] - '0');
            if (v > 40000) {
                set_err(err, err_cap, "csv number out of range");
                return -1;
            }
            i++;
        }
        if (neg) v = -v;
        if (v < -32768 || v > 32767) {
            set_err(err, err_cap, "csv int16 out of range");
            return -1;
        }
        if (ns >= max_samples) {
            set_err(err, err_cap, "csv output too small");
            return -1;
        }
        dst[ns++] = (int16_t)v;
        if (i < len) {
            if (text[i] != ',') {
                set_err(err, err_cap, "bad csv separator");
                return -1;
            }
            i++;
            if (i == len) {
                set_err(err, err_cap, "trailing comma");
                return -1;
            }
        }
    }
    return (int64_t)(((uint64_t)ns << 32) | (uint64_t)(ns * 2));
}

static uint32_t crc32c_table[256];
static int crc32c_init_done = 0;

static void crc32c_init(void) {
    if (crc32c_init_done) return;
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t c = i;
        for (int k = 0; k < 8; k++) c = (c & 1) ? (0x82F63B78u ^ (c >> 1)) : (c >> 1);
        crc32c_table[i] = c;
    }
    crc32c_init_done = 1;
}

uint32_t s5_crc32c(const uint8_t *data, size_t n) {
    crc32c_init();
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) c = crc32c_table[(c ^ data[i]) & 0xFFu] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

void s5_hash128(const uint8_t *data, size_t n, uint8_t *out16, size_t out_cap) {
    if (out_cap < 16) return;
    f5v2_hash128(data, n, out16);
}

uint64_t s5_peak_rss_kb(void) {
    struct rusage ru;
    if (getrusage(RUSAGE_SELF, &ru) != 0) return 0;
#ifdef __APPLE__
    return (uint64_t)ru.ru_maxrss / 1024;
#else
    return (uint64_t)ru.ru_maxrss;
#endif
}
