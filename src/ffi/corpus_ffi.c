// ONTZ Corpus C FFI: SHA-256, zlib/libdeflate raw deflate, streaming gzip, popen.
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>
#include <zlib.h>
#include "libdeflate.h"

// ---------------- SHA-256 ----------------
typedef struct {
    uint32_t state[8];
    uint64_t bitlen;
    uint8_t data[64];
    size_t datalen;
} sha256_ctx;

static const uint32_t sha256_k[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

static inline uint32_t rotr32(uint32_t x, uint32_t n) { return (x >> n) | (x << (32 - n)); }

static void sha256_transform(sha256_ctx *ctx, const uint8_t data[64]) {
    uint32_t m[64];
    for (int i = 0; i < 16; i++) {
        m[i] = ((uint32_t)data[i * 4] << 24) | ((uint32_t)data[i * 4 + 1] << 16) |
               ((uint32_t)data[i * 4 + 2] << 8) | (uint32_t)data[i * 4 + 3];
    }
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = rotr32(m[i - 15], 7) ^ rotr32(m[i - 15], 18) ^ (m[i - 15] >> 3);
        uint32_t s1 = rotr32(m[i - 2], 17) ^ rotr32(m[i - 2], 19) ^ (m[i - 2] >> 10);
        m[i] = m[i - 16] + s0 + m[i - 7] + s1;
    }
    uint32_t a = ctx->state[0], b = ctx->state[1], c = ctx->state[2], d = ctx->state[3];
    uint32_t e = ctx->state[4], f = ctx->state[5], g = ctx->state[6], h = ctx->state[7];
    for (int i = 0; i < 64; i++) {
        uint32_t S1 = rotr32(e, 6) ^ rotr32(e, 11) ^ rotr32(e, 25);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t t1 = h + S1 + ch + sha256_k[i] + m[i];
        uint32_t S0 = rotr32(a, 2) ^ rotr32(a, 13) ^ rotr32(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = S0 + maj;
        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    ctx->state[0] += a; ctx->state[1] += b; ctx->state[2] += c; ctx->state[3] += d;
    ctx->state[4] += e; ctx->state[5] += f; ctx->state[6] += g; ctx->state[7] += h;
}

static void sha256_init(sha256_ctx *ctx) {
    ctx->datalen = 0;
    ctx->bitlen = 0;
    ctx->state[0] = 0x6a09e667u; ctx->state[1] = 0xbb67ae85u;
    ctx->state[2] = 0x3c6ef372u; ctx->state[3] = 0xa54ff53au;
    ctx->state[4] = 0x510e527fu; ctx->state[5] = 0x9b05688cu;
    ctx->state[6] = 0x1f83d9abu; ctx->state[7] = 0x5be0cd19u;
}

static void sha256_update(sha256_ctx *ctx, const uint8_t *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        ctx->data[ctx->datalen++] = data[i];
        if (ctx->datalen == 64) {
            sha256_transform(ctx, ctx->data);
            ctx->bitlen += 512;
            ctx->datalen = 0;
        }
    }
}

static void sha256_final(sha256_ctx *ctx, uint8_t *out) {
    size_t i = ctx->datalen;
    if (ctx->datalen < 56) {
        ctx->data[i++] = 0x80;
        while (i < 56) ctx->data[i++] = 0x00;
    } else {
        ctx->data[i++] = 0x80;
        while (i < 64) ctx->data[i++] = 0x00;
        sha256_transform(ctx, ctx->data);
        memset(ctx->data, 0, 56);
    }
    ctx->bitlen += (uint64_t)ctx->datalen * 8u;
    for (int j = 0; j < 8; j++) ctx->data[63 - j] = (uint8_t)(ctx->bitlen >> (8 * j));
    sha256_transform(ctx, ctx->data);
    for (int j = 0; j < 4; j++) {
        out[j] = (uint8_t)(ctx->state[0] >> (24 - j * 8));
        out[4 + j] = (uint8_t)(ctx->state[1] >> (24 - j * 8));
        out[8 + j] = (uint8_t)(ctx->state[2] >> (24 - j * 8));
        out[12 + j] = (uint8_t)(ctx->state[3] >> (24 - j * 8));
        out[16 + j] = (uint8_t)(ctx->state[4] >> (24 - j * 8));
        out[20 + j] = (uint8_t)(ctx->state[5] >> (24 - j * 8));
        out[24 + j] = (uint8_t)(ctx->state[6] >> (24 - j * 8));
        out[28 + j] = (uint8_t)(ctx->state[7] >> (24 - j * 8));
    }
}

uint64_t corpus_sha256_new(void) {
    sha256_ctx *c = (sha256_ctx *)malloc(sizeof(sha256_ctx));
    if (!c) return 0;
    sha256_init(c);
    return (uint64_t)(uintptr_t)c;
}

void corpus_sha256_update(uint64_t h, const uint8_t *data, size_t len) {
    if (!h) return;
    sha256_update((sha256_ctx *)(uintptr_t)h, data, len);
}

void corpus_sha256_final(uint64_t h, uint8_t *out, size_t out_len) {
    if (!h || out_len < 32) return;
    sha256_ctx *c = (sha256_ctx *)(uintptr_t)h;
    sha256_final(c, out);
    free(c);
}

void corpus_sha256_oneshot(const uint8_t *data, size_t len, uint8_t *out, size_t out_len) {
    if (out_len < 32) return;
    sha256_ctx c;
    sha256_init(&c);
    sha256_update(&c, data, len);
    sha256_final(&c, out);
}

// ---------------- zlib raw deflate/inflate ----------------
int64_t corpus_inflate_raw(const uint8_t *src, size_t n, uint8_t *dst, size_t cap) {
    z_stream zs;
    memset(&zs, 0, sizeof(zs));
    if (inflateInit2(&zs, -15) != Z_OK) return -1;
    zs.next_in = (Bytef *)src;
    zs.avail_in = (uInt)n;
    zs.next_out = dst;
    zs.avail_out = (uInt)cap;
    int r = inflate(&zs, Z_FINISH);
    int64_t out = (int64_t)zs.total_out;
    inflateEnd(&zs);
    if (r != Z_STREAM_END) return -1;
    return out;
}

int64_t corpus_deflate_raw_zlib(int32_t level, const uint8_t *src, size_t n, uint8_t *dst, size_t cap) {
    z_stream zs;
    memset(&zs, 0, sizeof(zs));
    if (deflateInit2(&zs, (int)level, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY) != Z_OK) return -1;
    zs.next_in = (Bytef *)src;
    zs.avail_in = (uInt)n;
    zs.next_out = dst;
    zs.avail_out = (uInt)cap;
    int r = deflate(&zs, Z_FINISH);
    int64_t out = (int64_t)zs.total_out;
    deflateEnd(&zs);
    if (r != Z_STREAM_END) return -1;
    return out;
}

static struct libdeflate_compressor *ld_cache[13];

int64_t corpus_deflate_raw_ld(int32_t level, const uint8_t *src, size_t n, uint8_t *dst, size_t cap) {
    if (level < 1) level = 1;
    if (level > 12) level = 12;
    if (n == 0) {
        if (cap < 2) return -1;
        dst[0] = 0x03;
        dst[1] = 0x00;
        return 2;
    }
    if (!ld_cache[level]) {
        ld_cache[level] = libdeflate_alloc_compressor((int)level);
        if (!ld_cache[level]) return -1;
    }
    size_t bound = libdeflate_deflate_compress_bound(ld_cache[level], n);
    if (cap < bound) return -1;
    size_t r = libdeflate_deflate_compress(ld_cache[level], src, n, dst, cap);
    if (r == 0) return -1;
    return (int64_t)r;
}

uint32_t corpus_crc32(uint32_t crc, const uint8_t *data, size_t n) {
    return (uint32_t)crc32((uLong)crc, data, (uInt)n);
}

// ---------------- streaming gzip inflate ----------------
typedef struct {
    z_stream zs;
    const uint8_t *in;
    size_t in_len;
    size_t in_pos;
    int done;
} gz_inf_ctx;

uint64_t corpus_gz_inflate_open(const uint8_t *src, size_t n) {
    gz_inf_ctx *c = (gz_inf_ctx *)malloc(sizeof(gz_inf_ctx));
    if (!c) return 0;
    memset(c, 0, sizeof(*c));
    if (inflateInit2(&c->zs, 15 + 32) != Z_OK) { free(c); return 0; }
    c->in = src;
    c->in_len = n;
    c->in_pos = 0;
    c->done = 0;
    return (uint64_t)(uintptr_t)c;
}

int64_t corpus_gz_inflate_next(uint64_t h, uint8_t *out, size_t cap) {
    if (!h) return -1;
    gz_inf_ctx *c = (gz_inf_ctx *)(uintptr_t)h;
    if (c->done) return 0;
    if (cap == 0) return 0;
    z_stream *zs = &c->zs;
    zs->next_out = out;
    zs->avail_out = (uInt)cap;
    while (zs->avail_out > 0) {
        if (zs->avail_in == 0) {
            if (c->in_pos >= c->in_len) return -1;
            size_t chunk = c->in_len - c->in_pos;
            if (chunk > (1u << 30)) chunk = (1u << 30);
            zs->next_in = (Bytef *)(c->in + c->in_pos);
            zs->avail_in = (uInt)chunk;
            c->in_pos += chunk;
        }
        int r = inflate(zs, Z_NO_FLUSH);
        if (r == Z_STREAM_END) {
            if (zs->avail_in > 0 || c->in_pos < c->in_len) {
                c->in_pos -= zs->avail_in;
                zs->avail_in = 0;
                if (inflateReset2(zs, 15 + 32) != Z_OK) return -1;
                continue;
            }
            c->done = 1;
            break;
        }
        if (r == Z_BUF_ERROR) {
            if (zs->avail_in == 0 && c->in_pos >= c->in_len) return -1;
            continue;
        }
        if (r != Z_OK) return -1;
    }
    return (int64_t)(cap - zs->avail_out);
}

void corpus_gz_inflate_close(uint64_t h) {
    if (!h) return;
    gz_inf_ctx *c = (gz_inf_ctx *)(uintptr_t)h;
    inflateEnd(&c->zs);
    free(c);
}

// ---------------- streaming raw deflate (zlib) ----------------
typedef struct {
    z_stream zs;
    const uint8_t *pin;
    size_t pin_len;
    int done;
} zdeflate_ctx;

uint64_t corpus_zdeflate_open(int32_t level) {
    zdeflate_ctx *c = (zdeflate_ctx *)malloc(sizeof(zdeflate_ctx));
    if (!c) return 0;
    memset(c, 0, sizeof(*c));
    if (deflateInit2(&c->zs, (int)level, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY) != Z_OK) { free(c); return 0; }
    return (uint64_t)(uintptr_t)c;
}

int64_t corpus_zdeflate_write(uint64_t h, const uint8_t *in, size_t n, uint8_t *out, size_t cap) {
    if (!h) return -1;
    zdeflate_ctx *c = (zdeflate_ctx *)(uintptr_t)h;
    if (c->pin_len == 0) {
        c->pin = in;
        c->pin_len = n;
    } else if (n > 0) {
        return -1;
    }
    z_stream *zs = &c->zs;
    zs->next_out = out;
    zs->avail_out = (uInt)cap;
    while (c->pin_len > 0 && zs->avail_out > 0) {
        zs->next_in = (Bytef *)c->pin;
        zs->avail_in = (uInt)c->pin_len;
        int r = deflate(zs, Z_NO_FLUSH);
        if (r != Z_OK && r != Z_BUF_ERROR) return -1;
        size_t used = c->pin_len - zs->avail_in;
        c->pin += used;
        c->pin_len -= used;
        if (used == 0 && zs->avail_out > 0) break;
    }
    return (int64_t)(cap - zs->avail_out);
}

int64_t corpus_zdeflate_finish(uint64_t h, uint8_t *out, size_t cap) {
    if (!h) return -1;
    zdeflate_ctx *c = (zdeflate_ctx *)(uintptr_t)h;
    if (c->done) return 0;
    z_stream *zs = &c->zs;
    zs->next_in = (Bytef *)c->pin;
    zs->avail_in = (uInt)c->pin_len;
    zs->next_out = out;
    zs->avail_out = (uInt)cap;
    int r = deflate(zs, Z_FINISH);
    if (r == Z_STREAM_END) {
        c->done = 1;
        c->pin_len = 0;
        return (int64_t)(cap - zs->avail_out);
    }
    if (r == Z_OK || r == Z_BUF_ERROR) {
        c->pin_len = zs->avail_in;
        c->pin = zs->next_in;
        return (int64_t)(cap - zs->avail_out);
    }
    return -1;
}

void corpus_zdeflate_close(uint64_t h) {
    if (!h) return;
    zdeflate_ctx *c = (zdeflate_ctx *)(uintptr_t)h;
    deflateEnd(&c->zs);
    free(c);
}

// ---------------- gzip whole-stream recompression check ----------------
int32_t corpus_gzip_recompress_match(const uint8_t *src, size_t n, int32_t level) {
    if (n < 18 || src[0] != 0x1f || src[1] != 0x8b || src[2] != 8) return -1;
    uint8_t flg = src[3];
    size_t pos = 10;
    if (flg & 4) {
        if (pos + 2 > n) return -1;
        uint16_t xlen = (uint16_t)(src[pos] | (src[pos + 1] << 8));
        pos += 2 + xlen;
    }
    if (flg & 8) { while (pos < n && src[pos] != 0) pos++; pos++; }
    if (flg & 16) { while (pos < n && src[pos] != 0) pos++; pos++; }
    if (flg & 2) pos += 2;
    if (pos + 8 > n) return -1;
    size_t body_len = n - 8 - pos;
    const uint8_t *body = src + pos;
    const uint8_t *trailer = src + n - 8;

    z_stream inf, def;
    memset(&inf, 0, sizeof(inf));
    memset(&def, 0, sizeof(def));
    if (inflateInit2(&inf, -15) != Z_OK) return -1;
    if (deflateInit2(&def, (int)level, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY) != Z_OK) { inflateEnd(&inf); return -1; }
    inf.next_in = (Bytef *)body;
    inf.avail_in = (uInt)body_len;

    uint8_t raw[65536];
    uint8_t cmp[65536 + 1024];
    size_t cmp_pos = 0;
    uint32_t crc = (uint32_t)crc32(0L, Z_NULL, 0);
    uint64_t total = 0;
    int result = 0;
    int inf_done = 0;
    while (!inf_done) {
        inf.next_out = raw;
        inf.avail_out = (uInt)sizeof(raw);
        int r = inflate(&inf, Z_NO_FLUSH);
        if (r != Z_OK && r != Z_STREAM_END) { result = -1; goto done; }
        size_t got = sizeof(raw) - inf.avail_out;
        if (got > 0) {
            crc = (uint32_t)crc32(crc, raw, (uInt)got);
            total += got;
            def.next_in = raw;
            def.avail_in = (uInt)got;
            while (def.avail_in > 0) {
                def.next_out = cmp;
                def.avail_out = (uInt)sizeof(cmp);
                int dr = deflate(&def, Z_NO_FLUSH);
                if (dr != Z_OK && dr != Z_BUF_ERROR) { result = -1; goto done; }
                size_t cgot = sizeof(cmp) - def.avail_out;
                if (cgot > 0) {
                    if (cmp_pos + cgot > body_len || memcmp(body + cmp_pos, cmp, cgot) != 0) { result = 0; goto done; }
                    cmp_pos += cgot;
                }
                if (cgot == 0 && def.avail_in > 0) { result = -1; goto done; }
            }
        }
        if (r == Z_STREAM_END) inf_done = 1;
        if (got == 0 && r == Z_OK && inf.avail_in == 0) { result = -1; goto done; }
    }
    for (;;) {
        def.next_out = cmp;
        def.avail_out = (uInt)sizeof(cmp);
        int dr = deflate(&def, Z_FINISH);
        if (dr != Z_OK && dr != Z_STREAM_END && dr != Z_BUF_ERROR) { result = -1; goto done; }
        size_t cgot = sizeof(cmp) - def.avail_out;
        if (cgot > 0) {
            if (cmp_pos + cgot > body_len || memcmp(body + cmp_pos, cmp, cgot) != 0) { result = 0; goto done; }
            cmp_pos += cgot;
        }
        if (dr == Z_STREAM_END) break;
        if (cgot == 0) { result = -1; goto done; }
    }
    if (cmp_pos != body_len) { result = 0; goto done; }
    uint32_t tcrc = (uint32_t)trailer[0] | ((uint32_t)trailer[1] << 8) | ((uint32_t)trailer[2] << 16) | ((uint32_t)trailer[3] << 24);
    uint32_t tsize = (uint32_t)trailer[4] | ((uint32_t)trailer[5] << 8) | ((uint32_t)trailer[6] << 16) | ((uint32_t)trailer[7] << 24);
    if (tcrc != crc || (uint64_t)tsize != (total & 0xffffffffu)) { result = 0; goto done; }
    result = 1;
done:
    inflateEnd(&inf);
    deflateEnd(&def);
    return result;
}

// ---------------- ONTC block LZMA (vendored LZMA SDK, LZMA_Alone format) ----------------
int sf_lzma_alone_compress_ex(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_cap, size_t *out_len,
                              uint32_t dict_size, int lc, int lp, int pb, int fb, int bt_mode, int mc);
int sf_lzma_alone_decompress(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_len);

int64_t corpus_lzma_block_compress(const uint8_t *src, size_t n, uint8_t *dst, size_t cap) {
    if (!src || !dst || n == 0 || cap < 16) return -1;
    uint32_t dict = 4096;
    while ((uint64_t)dict < (uint64_t)n && dict < (1u << 24)) dict <<= 1;
    size_t out = 0;
    if (sf_lzma_alone_compress_ex(src, n, dst, cap, &out, dict, 3, 0, 2, 273, 1, 0) != 0) return -1;
    return (int64_t)out;
}

int64_t corpus_lzma_block_decompress(const uint8_t *src, size_t n, uint8_t *dst, size_t out_n) {
    if (!src || !dst || n < 13 || out_n == 0) return -1;
    if (sf_lzma_alone_decompress(src, n, dst, out_n) != 0) return -1;
    return (int64_t)out_n;
}

// ---------------- process helpers ----------------
int32_t corpus_system(const uint8_t *cmd, size_t n) {
    char *s = (char *)malloc(n + 1);
    if (!s) return -1;
    memcpy(s, cmd, n);
    s[n] = 0;
    int r = system(s);
    free(s);
    if (r == -1) return -1;
    if (WIFEXITED(r)) return WEXITSTATUS(r);
    return -1;
}

uint64_t corpus_popen(const uint8_t *cmd, size_t n) {
    char *s = (char *)malloc(n + 1);
    if (!s) return 0;
    memcpy(s, cmd, n);
    s[n] = 0;
    FILE *f = popen(s, "r");
    free(s);
    return (uint64_t)(uintptr_t)f;
}

int64_t corpus_pread(uint64_t h, uint8_t *buf, size_t cap) {
    if (!h) return -1;
    FILE *f = (FILE *)(uintptr_t)h;
    size_t r = fread(buf, 1, cap, f);
    if (r == 0 && ferror(f)) return -1;
    return (int64_t)r;
}

int32_t corpus_pclose(uint64_t h) {
    if (!h) return -1;
    FILE *f = (FILE *)(uintptr_t)h;
    int st = pclose(f);
    if (st == -1) return -1;
    if (WIFEXITED(st)) return WEXITSTATUS(st);
    return -1;
}

int32_t corpus_pid(void) { return (int32_t)getpid(); }
