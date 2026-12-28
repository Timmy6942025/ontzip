#ifndef F5V2_SVB_ZD_H
#define F5V2_SVB_ZD_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>

static inline uint32_t svb_zigzag_enc(int32_t v) {
    return ((uint32_t)v << 1) ^ (uint32_t)(v >> 31);
}

static inline int32_t svb_zigzag_dec(uint32_t v) {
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

/* Encode raw int16 LE bytes into slow5 svb-zd format: u32 nsamples + StreamVByte(zigzag(delta)).
   Returns encoded length, or -1 on error. */
static int64_t svb_zd_encode_buf(const uint8_t *raw, size_t raw_len, uint8_t *out, size_t out_cap) {
    if ((raw_len & 1) != 0) return -1;
    uint32_t ns = (uint32_t)(raw_len / 2);
    if (out_cap < 4) return -1;
    if (ns == 0) {
        memset(out, 0, 4);
        return 4;
    }
    uint32_t *diff = (uint32_t *)malloc((size_t)ns * sizeof(uint32_t));
    if (!diff) return -1;
    const int16_t *src = (const int16_t *)raw;
    int32_t prev = 0;
    for (uint32_t i = 0; i < ns; i++) {
        int32_t cur = src[i];
        diff[i] = svb_zigzag_enc(cur - prev);
        prev = cur;
    }
    memcpy(out, &ns, 4);
    size_t used = svb_encode_scalar(diff, ns, out + 4);
    free(diff);
    if (4 + used > out_cap) return -1;
    return (int64_t)(4 + used);
}

/* Decode slow5 svb-zd format (u32 nsamples + StreamVByte) into raw int16 LE bytes.
   Returns decoded byte length, or -1 on error. */
static int64_t svb_zd_decode_buf(const uint8_t *src, size_t n, uint8_t *out, size_t out_cap) {
    if (n < 4) return -1;
    uint32_t ns;
    memcpy(&ns, src, 4);
    if ((uint64_t)ns * 2 > out_cap) return -1;
    if (ns == 0) return 0;
    uint32_t *diff = (uint32_t *)malloc((size_t)ns * sizeof(uint32_t));
    if (!diff) return -1;
    size_t used = svb_decode_scalar(src + 4, diff, ns);
    if (used != n - 4) {
        free(diff);
        return -1;
    }
    int16_t *dst = (int16_t *)out;
    int32_t prev = 0;
    for (uint32_t i = 0; i < ns; i++) {
        int32_t val = svb_zigzag_dec(diff[i]);
        int32_t cur = val + prev;
        dst[i] = (int16_t)cur;
        prev = cur;
    }
    free(diff);
    return (int64_t)ns * 2;
}

#endif
