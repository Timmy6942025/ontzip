#ifndef CRAM_COMMON_H
#define CRAM_COMMON_H

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint8_t *data;
    size_t len;
    size_t cap;
} Buf;

static inline void buf_init(Buf *b) { b->data = NULL; b->len = 0; b->cap = 0; }
static inline void buf_free(Buf *b) { free(b->data); b->data = NULL; b->len = b->cap = 0; }

static inline int buf_reserve(Buf *b, size_t need) {
    if (b->len + need <= b->cap) return 0;
    size_t nc = b->cap ? b->cap : 256;
    while (nc < b->len + need) nc = nc + (nc >> 1) + 64;
    uint8_t *p = (uint8_t *)realloc(b->data, nc);
    if (!p) return -1;
    b->data = p;
    b->cap = nc;
    return 0;
}

static inline int buf_put(Buf *b, const void *p, size_t n) {
    if (buf_reserve(b, n) < 0) return -1;
    if (n) memcpy(b->data + b->len, p, n);
    b->len += n;
    return 0;
}

static inline int buf_putc(Buf *b, uint8_t c) {
    if (buf_reserve(b, 1) < 0) return -1;
    b->data[b->len++] = c;
    return 0;
}

static inline int buf_put_u32le(Buf *b, uint32_t v) {
    uint8_t x[4] = { (uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24) };
    return buf_put(b, x, 4);
}

static inline int buf_put_u64le(Buf *b, uint64_t v) {
    uint8_t x[8];
    for (int i = 0; i < 8; i++) x[i] = (uint8_t)(v >> (8 * i));
    return buf_put(b, x, 8);
}

static inline uint32_t rd_u32le(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline uint64_t rd_u64le(const uint8_t *p) {
    uint64_t v = 0;
    for (int i = 0; i < 8; i++) v |= (uint64_t)p[i] << (8 * i);
    return v;
}

/* CRAM ITF8 (32-bit, two's complement for negatives) */
static inline int itf8_put(Buf *b, int32_t val) {
    uint8_t x[5];
    uint32_t v = (uint32_t)val;
    if (!(v & ~0x7fu)) { x[0] = (uint8_t)v; return buf_put(b, x, 1); }
    if (!(v & ~0x3fffu)) { x[0] = (uint8_t)((v >> 8) | 0x80); x[1] = (uint8_t)v; return buf_put(b, x, 2); }
    if (!(v & ~0x1fffffu)) { x[0] = (uint8_t)((v >> 16) | 0xc0); x[1] = (uint8_t)(v >> 8); x[2] = (uint8_t)v; return buf_put(b, x, 3); }
    if (!(v & ~0x0fffffffu)) { x[0] = (uint8_t)((v >> 24) | 0xe0); x[1] = (uint8_t)(v >> 16); x[2] = (uint8_t)(v >> 8); x[3] = (uint8_t)v; return buf_put(b, x, 4); }
    x[0] = (uint8_t)(0xf0 | ((v >> 28) & 0x0f));
    x[1] = (uint8_t)(v >> 20);
    x[2] = (uint8_t)(v >> 12);
    x[3] = (uint8_t)(v >> 4);
    x[4] = (uint8_t)(v & 0x0f);
    return buf_put(b, x, 5);
}

static inline int itf8_get(const uint8_t **pp, const uint8_t *end, int32_t *out) {
    const uint8_t *p = *pp;
    if (p >= end) return -1;
    uint8_t c = *p;
    if (c < 0x80) { *out = c; *pp = p + 1; return 0; }
    if (c < 0xc0) { if (p + 2 > end) return -1; *out = ((c & 0x3f) << 8) | p[1]; *pp = p + 2; return 0; }
    if (c < 0xe0) { if (p + 3 > end) return -1; *out = ((c & 0x1f) << 16) | (p[1] << 8) | p[2]; *pp = p + 3; return 0; }
    if (c < 0xf0) { if (p + 4 > end) return -1; uint32_t v = ((uint32_t)(c & 0x0f) << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; *out = (int32_t)v; *pp = p + 4; return 0; }
    if (p + 5 > end) return -1;
    uint32_t v = ((uint32_t)(c & 0x0f) << 28) | ((uint32_t)p[1] << 20) | ((uint32_t)p[2] << 12) | ((uint32_t)p[3] << 4) | (p[4] & 0x0f);
    *out = (int32_t)v;
    *pp = p + 5;
    return 0;
}

static inline int ltf8_put(Buf *b, int64_t val) {
    uint8_t x[9];
    uint64_t v = (uint64_t)val;
    if (!(v & ~((1ULL << 7) - 1))) { x[0] = (uint8_t)v; return buf_put(b, x, 1); }
    if (!(v & ~((1ULL << 14) - 1))) { x[0] = (uint8_t)((v >> 8) | 0x80); x[1] = (uint8_t)v; return buf_put(b, x, 2); }
    if (!(v & ~((1ULL << 21) - 1))) { x[0] = (uint8_t)((v >> 16) | 0xc0); x[1] = (uint8_t)(v >> 8); x[2] = (uint8_t)v; return buf_put(b, x, 3); }
    if (!(v & ~((1ULL << 28) - 1))) { x[0] = (uint8_t)((v >> 24) | 0xe0); x[1] = (uint8_t)(v >> 16); x[2] = (uint8_t)(v >> 8); x[3] = (uint8_t)v; return buf_put(b, x, 4); }
    if (!(v & ~((1ULL << 35) - 1))) { x[0] = (uint8_t)((v >> 32) | 0xf0); x[1] = (uint8_t)(v >> 24); x[2] = (uint8_t)(v >> 16); x[3] = (uint8_t)(v >> 8); x[4] = (uint8_t)v; return buf_put(b, x, 5); }
    if (!(v & ~((1ULL << 42) - 1))) { x[0] = (uint8_t)((v >> 40) | 0xf8); x[1] = (uint8_t)(v >> 32); x[2] = (uint8_t)(v >> 24); x[3] = (uint8_t)(v >> 16); x[4] = (uint8_t)(v >> 8); x[5] = (uint8_t)v; return buf_put(b, x, 6); }
    if (!(v & ~((1ULL << 49) - 1))) { x[0] = (uint8_t)((v >> 48) | 0xfc); x[1] = (uint8_t)(v >> 40); x[2] = (uint8_t)(v >> 32); x[3] = (uint8_t)(v >> 24); x[4] = (uint8_t)(v >> 16); x[5] = (uint8_t)(v >> 8); x[6] = (uint8_t)v; return buf_put(b, x, 7); }
    if (!(v & ~((1ULL << 56) - 1))) { x[0] = (uint8_t)((v >> 56) | 0xfe); x[1] = (uint8_t)(v >> 48); x[2] = (uint8_t)(v >> 40); x[3] = (uint8_t)(v >> 32); x[4] = (uint8_t)(v >> 24); x[5] = (uint8_t)(v >> 16); x[6] = (uint8_t)(v >> 8); x[7] = (uint8_t)v; return buf_put(b, x, 8); }
    x[0] = 0xff;
    for (int i = 0; i < 8; i++) x[1 + i] = (uint8_t)(v >> (56 - 8 * i));
    return buf_put(b, x, 9);
}

static inline int ltf8_get(const uint8_t **pp, const uint8_t *end, int64_t *out) {
    const uint8_t *p = *pp;
    if (p >= end) return -1;
    uint8_t c = *p;
    int n;
    if (c < 0x80) n = 1;
    else if (c < 0xc0) n = 2;
    else if (c < 0xe0) n = 3;
    else if (c < 0xf0) n = 4;
    else if (c < 0xf8) n = 5;
    else if (c < 0xfc) n = 6;
    else if (c < 0xfe) n = 7;
    else if (c < 0xff) n = 8;
    else n = 9;
    if (p + n > end) return -1;
    uint64_t v;
    if (n == 1) v = c;
    else if (n == 2) v = ((uint64_t)(c & 0x3f) << 8) | p[1];
    else if (n == 3) v = ((uint64_t)(c & 0x1f) << 16) | ((uint64_t)p[1] << 8) | p[2];
    else if (n == 4) v = ((uint64_t)(c & 0x0f) << 24) | ((uint64_t)p[1] << 16) | ((uint64_t)p[2] << 8) | p[3];
    else if (n == 5) v = ((uint64_t)(c & 0x07) << 32) | ((uint64_t)p[1] << 24) | ((uint64_t)p[2] << 16) | ((uint64_t)p[3] << 8) | p[4];
    else if (n == 6) v = ((uint64_t)(c & 0x03) << 40) | ((uint64_t)p[1] << 32) | ((uint64_t)p[2] << 24) | ((uint64_t)p[3] << 16) | ((uint64_t)p[4] << 8) | p[5];
    else if (n == 7) v = ((uint64_t)(c & 0x01) << 48) | ((uint64_t)p[1] << 40) | ((uint64_t)p[2] << 32) | ((uint64_t)p[3] << 24) | ((uint64_t)p[4] << 16) | ((uint64_t)p[5] << 8) | p[6];
    else if (n == 8) v = ((uint64_t)p[1] << 48) | ((uint64_t)p[2] << 40) | ((uint64_t)p[3] << 32) | ((uint64_t)p[4] << 24) | ((uint64_t)p[5] << 16) | ((uint64_t)p[6] << 8) | p[7];
    else v = ((uint64_t)p[1] << 56) | ((uint64_t)p[2] << 48) | ((uint64_t)p[3] << 40) | ((uint64_t)p[4] << 32) | ((uint64_t)p[5] << 24) | ((uint64_t)p[6] << 16) | ((uint64_t)p[7] << 8) | p[8];
    *out = (int64_t)v;
    *pp = p + n;
    return 0;
}

/* htscodecs big-endian 7-bit varint (used inside rANS frequency tables) */
static inline int hts_var_put_u32(Buf *b, uint32_t i) {
    uint8_t x[5];
    int n = 0;
    uint32_t v = i;
    do { x[n++] = (uint8_t)(v & 0x7f); v >>= 7; } while (v);
    for (int j = 0; j < n; j++) {
        uint8_t c = x[n - 1 - j];
        if (j + 1 < n) c |= 0x80;
        if (buf_putc(b, c) < 0) return -1;
    }
    return n;
}

static inline int hts_var_get_u32(const uint8_t **pp, const uint8_t *end, uint32_t *out) {
    const uint8_t *p = *pp;
    uint32_t v = 0;
    int n = 0;
    while (p < end && n < 5) {
        uint8_t c = *p++;
        v = (v << 7) | (c & 0x7f);
        n++;
        if (!(c & 0x80)) { *pp = p; *out = v; return n; }
    }
    return -1;
}

/* MD5 */
typedef struct {
    uint32_t a, b, c, d;
    uint64_t len;
    uint8_t buf[64];
    size_t n;
} MD5Ctx;

void md5_init(MD5Ctx *ctx);
void md5_update(MD5Ctx *ctx, const void *data, size_t len);
void md5_final(MD5Ctx *ctx, uint8_t out[16]);
void md5_hex(const uint8_t digest[16], char out[33]);

#endif
