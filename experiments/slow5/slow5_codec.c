#include "slow5_codec.h"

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

static inline uint32_t zigzag_enc(int32_t v) {
    return ((uint32_t)v << 1) ^ (uint32_t)(v >> 31);
}

static inline int32_t zigzag_dec(uint32_t v) {
    return (int32_t)((v >> 1) ^ (uint32_t)(-(int32_t)(v & 1)));
}

static size_t svb_encode_scalar(const uint32_t *in, uint32_t count, uint8_t *out) {
    if (count == 0) return 0;
    uint8_t *keyPtr = out;
    uint32_t keyLen = (count + 3) / 4;
    uint8_t *dataPtr = keyPtr + keyLen;
    uint8_t shift = 0;
    uint8_t key = 0;
    for (uint32_t c = 0; c < count; c++) {
        if (shift == 8) {
            shift = 0;
            *keyPtr++ = key;
            key = 0;
        }
        uint32_t val = in[c];
        uint8_t code;
        if (val < (1u << 8)) {
            *dataPtr++ = (uint8_t)val;
            code = 0;
        } else if (val < (1u << 16)) {
            memcpy(dataPtr, &val, 2);
            dataPtr += 2;
            code = 1;
        } else if (val < (1u << 24)) {
            memcpy(dataPtr, &val, 3);
            dataPtr += 3;
            code = 2;
        } else {
            memcpy(dataPtr, &val, 4);
            dataPtr += 4;
            code = 3;
        }
        key |= (uint8_t)(code << shift);
        shift += 2;
    }
    *keyPtr = key;
    return (size_t)(dataPtr - out);
}

static size_t svb_decode_scalar(const uint8_t *in, uint32_t *out, uint32_t count) {
    if (count == 0) return 0;
    const uint8_t *keyPtr = in;
    uint32_t keyLen = (count + 3) / 4;
    const uint8_t *dataPtr = keyPtr + keyLen;
    uint8_t shift = 0;
    uint32_t key = *keyPtr++;
    for (uint32_t c = 0; c < count; c++) {
        if (shift == 8) {
            shift = 0;
            key = *keyPtr++;
        }
        uint8_t code = (key >> shift) & 0x3;
        uint32_t val = 0;
        if (code == 0) {
            val = *dataPtr++;
        } else if (code == 1) {
            memcpy(&val, dataPtr, 2);
            dataPtr += 2;
        } else if (code == 2) {
            memcpy(&val, dataPtr, 3);
            dataPtr += 3;
        } else {
            memcpy(&val, dataPtr, 4);
            dataPtr += 4;
        }
        out[c] = val;
        shift += 2;
    }
    return (size_t)(dataPtr - in);
}

int64_t s5_svb_zd_decode(const uint8_t *src, size_t n, uint8_t *out,
                         size_t out_cap, char *err, size_t err_cap) {
    if (n < 4) {
        set_err(err, err_cap, "svb-zd truncated");
        return -1;
    }
    uint32_t ns;
    memcpy(&ns, src, 4);
    if ((uint64_t)ns * 2 > out_cap) {
        set_err(err, err_cap, "svb-zd output too small");
        return -1;
    }
    if (ns == 0) return 0;
    uint32_t *diff = (uint32_t *)malloc((size_t)ns * sizeof(uint32_t));
    if (!diff) {
        set_err(err, err_cap, "out of memory");
        return -1;
    }
    size_t used = svb_decode_scalar(src + 4, diff, ns);
    if (used != n - 4) {
        free(diff);
        set_err(err, err_cap, "svb-zd length mismatch");
        return -1;
    }
    int16_t *dst = (int16_t *)out;
    int32_t prev = 0;
    for (uint32_t i = 0; i < ns; i++) {
        int32_t val = zigzag_dec(diff[i]);
        int32_t cur = val + prev;
        dst[i] = (int16_t)cur;
        prev = cur;
    }
    free(diff);
    return (int64_t)ns * 2;
}

int64_t s5_svb_zd_encode(const uint8_t *raw, size_t raw_len, uint8_t *out,
                         size_t out_cap, char *err, size_t err_cap) {
    if ((raw_len & 1) != 0) {
        set_err(err, err_cap, "odd raw signal length");
        return -1;
    }
    uint32_t ns = (uint32_t)(raw_len / 2);
    if (out_cap < 4) {
        set_err(err, err_cap, "svb-zd output too small");
        return -1;
    }
    if (ns == 0) {
        memset(out, 0, 4);
        return 4;
    }
    uint32_t *diff = (uint32_t *)malloc((size_t)ns * sizeof(uint32_t));
    if (!diff) {
        set_err(err, err_cap, "out of memory");
        return -1;
    }
    const int16_t *src = (const int16_t *)raw;
    int32_t prev = 0;
    for (uint32_t i = 0; i < ns; i++) {
        int32_t cur = src[i];
        diff[i] = zigzag_enc(cur - prev);
        prev = cur;
    }
    memcpy(out, &ns, 4);
    size_t used = svb_encode_scalar(diff, ns, out + 4);
    free(diff);
    if (4 + used > out_cap) {
        set_err(err, err_cap, "svb-zd output too small");
        return -1;
    }
    return (int64_t)(4 + used);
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

uint64_t s5_peak_rss_kb(void) {
    struct rusage ru;
    if (getrusage(RUSAGE_SELF, &ru) != 0) return 0;
#ifdef __APPLE__
    return (uint64_t)ru.ru_maxrss / 1024;
#else
    return (uint64_t)ru.ru_maxrss;
#endif
}
