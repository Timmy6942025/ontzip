#include "cram_common.h"

static const uint32_t K[64] = {
    0xd76aa478,0xe8c7b756,0x242070db,0xc1bdceee,0xf57c0faf,0x4787c62a,0xa8304613,0xfd469501,
    0x698098d8,0x8b44f7af,0xffff5bb1,0x895cd7be,0x6b901122,0xfd987193,0xa679438e,0x49b40821,
    0xf61e2562,0xc040b340,0x265e5a51,0xe9b6c7aa,0xd62f105d,0x02441453,0xd8a1e681,0xe7d3fbc8,
    0x21e1cde6,0xc33707d6,0xf4d50d87,0x455a14ed,0xa9e3e905,0xfcefa3f8,0x676f02d9,0x8d2a4c8a,
    0xfffa3942,0x8771f681,0x6d9d6122,0xfde5380c,0xa4beea44,0x4bdecfa9,0xf6bb4b60,0xbebfbc70,
    0x289b7ec6,0xeaa127fa,0xd4ef3085,0x04881d05,0xd9d4d039,0xe6db99e5,0x1fa27cf8,0xc4ac5665,
    0xf4292244,0x432aff97,0xab9423a7,0xfc93a039,0x655b59c3,0x8f0ccc92,0xffeff47d,0x85845dd1,
    0x6fa87e4f,0xfe2ce6e0,0xa3014314,0x4e0811a1,0xf7537e82,0xbd3af235,0x2ad7d2bb,0xeb86d391
};
static const uint32_t S[64] = {
    7,12,17,22,7,12,17,22,7,12,17,22,7,12,17,22,
    5,9,14,20,5,9,14,20,5,9,14,20,5,9,14,20,
    4,11,16,23,4,11,16,23,4,11,16,23,4,11,16,23,
    6,10,15,21,6,10,15,21,6,10,15,21,6,10,15,21
};

static inline uint32_t rotl32(uint32_t x, int c) { return (x << c) | (x >> (32 - c)); }

#define MD5_F(x,y,z) (((x) & (y)) | (~(x) & (z)))
#define MD5_G(x,y,z) (((x) & (z)) | ((y) & ~(z)))
#define MD5_H(x,y,z) ((x) ^ (y) ^ (z))
#define MD5_I(x,y,z) ((y) ^ ((x) | ~(z)))
#define MD5_STEP(f,a,b,c,d,x,t,s) do { \
    (a) += f((b),(c),(d)) + (x) + (t); \
    (a) = rotl32((a),(s)); \
    (a) += (b); \
} while (0)

static void md5_block(MD5Ctx *ctx, const uint8_t block[64]) {
    uint32_t M[16];
    for (int i = 0; i < 16; i++) {
        M[i] = (uint32_t)block[4*i] | ((uint32_t)block[4*i+1] << 8) |
               ((uint32_t)block[4*i+2] << 16) | ((uint32_t)block[4*i+3] << 24);
    }
    uint32_t A = ctx->a, B = ctx->b, C = ctx->c, D = ctx->d;
    MD5_STEP(MD5_F, A, B, C, D, M[0], K[0], S[0]);
    MD5_STEP(MD5_F, D, A, B, C, M[1], K[1], S[1]);
    MD5_STEP(MD5_F, C, D, A, B, M[2], K[2], S[2]);
    MD5_STEP(MD5_F, B, C, D, A, M[3], K[3], S[3]);
    MD5_STEP(MD5_F, A, B, C, D, M[4], K[4], S[4]);
    MD5_STEP(MD5_F, D, A, B, C, M[5], K[5], S[5]);
    MD5_STEP(MD5_F, C, D, A, B, M[6], K[6], S[6]);
    MD5_STEP(MD5_F, B, C, D, A, M[7], K[7], S[7]);
    MD5_STEP(MD5_F, A, B, C, D, M[8], K[8], S[8]);
    MD5_STEP(MD5_F, D, A, B, C, M[9], K[9], S[9]);
    MD5_STEP(MD5_F, C, D, A, B, M[10], K[10], S[10]);
    MD5_STEP(MD5_F, B, C, D, A, M[11], K[11], S[11]);
    MD5_STEP(MD5_F, A, B, C, D, M[12], K[12], S[12]);
    MD5_STEP(MD5_F, D, A, B, C, M[13], K[13], S[13]);
    MD5_STEP(MD5_F, C, D, A, B, M[14], K[14], S[14]);
    MD5_STEP(MD5_F, B, C, D, A, M[15], K[15], S[15]);
    MD5_STEP(MD5_G, A, B, C, D, M[1], K[16], S[16]);
    MD5_STEP(MD5_G, D, A, B, C, M[6], K[17], S[17]);
    MD5_STEP(MD5_G, C, D, A, B, M[11], K[18], S[18]);
    MD5_STEP(MD5_G, B, C, D, A, M[0], K[19], S[19]);
    MD5_STEP(MD5_G, A, B, C, D, M[5], K[20], S[20]);
    MD5_STEP(MD5_G, D, A, B, C, M[10], K[21], S[21]);
    MD5_STEP(MD5_G, C, D, A, B, M[15], K[22], S[22]);
    MD5_STEP(MD5_G, B, C, D, A, M[4], K[23], S[23]);
    MD5_STEP(MD5_G, A, B, C, D, M[9], K[24], S[24]);
    MD5_STEP(MD5_G, D, A, B, C, M[14], K[25], S[25]);
    MD5_STEP(MD5_G, C, D, A, B, M[3], K[26], S[26]);
    MD5_STEP(MD5_G, B, C, D, A, M[8], K[27], S[27]);
    MD5_STEP(MD5_G, A, B, C, D, M[13], K[28], S[28]);
    MD5_STEP(MD5_G, D, A, B, C, M[2], K[29], S[29]);
    MD5_STEP(MD5_G, C, D, A, B, M[7], K[30], S[30]);
    MD5_STEP(MD5_G, B, C, D, A, M[12], K[31], S[31]);
    MD5_STEP(MD5_H, A, B, C, D, M[5], K[32], S[32]);
    MD5_STEP(MD5_H, D, A, B, C, M[8], K[33], S[33]);
    MD5_STEP(MD5_H, C, D, A, B, M[11], K[34], S[34]);
    MD5_STEP(MD5_H, B, C, D, A, M[14], K[35], S[35]);
    MD5_STEP(MD5_H, A, B, C, D, M[1], K[36], S[36]);
    MD5_STEP(MD5_H, D, A, B, C, M[4], K[37], S[37]);
    MD5_STEP(MD5_H, C, D, A, B, M[7], K[38], S[38]);
    MD5_STEP(MD5_H, B, C, D, A, M[10], K[39], S[39]);
    MD5_STEP(MD5_H, A, B, C, D, M[13], K[40], S[40]);
    MD5_STEP(MD5_H, D, A, B, C, M[0], K[41], S[41]);
    MD5_STEP(MD5_H, C, D, A, B, M[3], K[42], S[42]);
    MD5_STEP(MD5_H, B, C, D, A, M[6], K[43], S[43]);
    MD5_STEP(MD5_H, A, B, C, D, M[9], K[44], S[44]);
    MD5_STEP(MD5_H, D, A, B, C, M[12], K[45], S[45]);
    MD5_STEP(MD5_H, C, D, A, B, M[15], K[46], S[46]);
    MD5_STEP(MD5_H, B, C, D, A, M[2], K[47], S[47]);
    MD5_STEP(MD5_I, A, B, C, D, M[0], K[48], S[48]);
    MD5_STEP(MD5_I, D, A, B, C, M[7], K[49], S[49]);
    MD5_STEP(MD5_I, C, D, A, B, M[14], K[50], S[50]);
    MD5_STEP(MD5_I, B, C, D, A, M[5], K[51], S[51]);
    MD5_STEP(MD5_I, A, B, C, D, M[12], K[52], S[52]);
    MD5_STEP(MD5_I, D, A, B, C, M[3], K[53], S[53]);
    MD5_STEP(MD5_I, C, D, A, B, M[10], K[54], S[54]);
    MD5_STEP(MD5_I, B, C, D, A, M[1], K[55], S[55]);
    MD5_STEP(MD5_I, A, B, C, D, M[8], K[56], S[56]);
    MD5_STEP(MD5_I, D, A, B, C, M[15], K[57], S[57]);
    MD5_STEP(MD5_I, C, D, A, B, M[6], K[58], S[58]);
    MD5_STEP(MD5_I, B, C, D, A, M[13], K[59], S[59]);
    MD5_STEP(MD5_I, A, B, C, D, M[4], K[60], S[60]);
    MD5_STEP(MD5_I, D, A, B, C, M[11], K[61], S[61]);
    MD5_STEP(MD5_I, C, D, A, B, M[2], K[62], S[62]);
    MD5_STEP(MD5_I, B, C, D, A, M[9], K[63], S[63]);
    ctx->a += A; ctx->b += B; ctx->c += C; ctx->d += D;
}

void md5_init(MD5Ctx *ctx) {
    ctx->a = 0x67452301; ctx->b = 0xefcdab89; ctx->c = 0x98badcfe; ctx->d = 0x10325476;
    ctx->len = 0; ctx->n = 0;
}

void md5_update(MD5Ctx *ctx, const void *data, size_t len) {
    const uint8_t *p = (const uint8_t *)data;
    ctx->len += len;
    if (ctx->n) {
        size_t take = 64 - ctx->n;
        if (take > len) take = len;
        memcpy(ctx->buf + ctx->n, p, take);
        ctx->n += take; p += take; len -= take;
        if (ctx->n == 64) { md5_block(ctx, ctx->buf); ctx->n = 0; }
    }
    while (len >= 64) { md5_block(ctx, p); p += 64; len -= 64; }
    if (len) { memcpy(ctx->buf, p, len); ctx->n = (int)len; }
}

void md5_final(MD5Ctx *ctx, uint8_t out[16]) {
    uint64_t bits = ctx->len * 8;
    uint8_t pad = 0x80;
    md5_update(ctx, &pad, 1);
    uint8_t zero = 0;
    while (ctx->n != 56) md5_update(ctx, &zero, 1);
    uint8_t lenb[8];
    for (int i = 0; i < 8; i++) lenb[i] = (uint8_t)(bits >> (8*i));
    md5_update(ctx, lenb, 8);
    uint32_t v[4] = { ctx->a, ctx->b, ctx->c, ctx->d };
    for (int i = 0; i < 4; i++) {
        out[4*i+0] = (uint8_t)(v[i] >> 0);
        out[4*i+1] = (uint8_t)(v[i] >> 8);
        out[4*i+2] = (uint8_t)(v[i] >> 16);
        out[4*i+3] = (uint8_t)(v[i] >> 24);
    }
}

void md5_hex(const uint8_t digest[16], char out[33]) {
    static const char *hex = "0123456789abcdef";
    for (int i = 0; i < 16; i++) {
        out[2*i] = hex[digest[i] >> 4];
        out[2*i+1] = hex[digest[i] & 15];
    }
    out[32] = 0;
}
