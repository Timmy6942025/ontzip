#include <stdint.h>
#include <stddef.h>
#include <string.h>

#if defined(__aarch64__)
#include <arm_neon.h>
__attribute__((target("crypto")))
static void clmul64(uint64_t a, uint64_t b, uint64_t *lo, uint64_t *hi) {
    unsigned __int128 r = (unsigned __int128)vmull_p64((poly64_t)a, (poly64_t)b);
    *lo = (uint64_t)r;
    *hi = (uint64_t)(r >> 64);
}
#elif defined(__x86_64__)
#include <wmmintrin.h>
#include <emmintrin.h>
__attribute__((target("pclmul,sse2")))
static void clmul64(uint64_t a, uint64_t b, uint64_t *lo, uint64_t *hi) {
    __m128i va = _mm_set_epi64x(0, (long long)a);
    __m128i vb = _mm_set_epi64x(0, (long long)b);
    __m128i r = _mm_clmulepi64_si128(va, vb, 0x00);
    *lo = (uint64_t)_mm_cvtsi128_si64(r);
    *hi = (uint64_t)_mm_cvtsi128_si64(_mm_srli_si128(r, 8));
}
#else
static void clmul64(uint64_t a, uint64_t b, uint64_t *lo, uint64_t *hi) {
    unsigned __int128 r = 0;
    for (int i = 0; i < 64; i++) {
        if ((b >> i) & 1) r ^= (unsigned __int128)a << i;
    }
    *lo = (uint64_t)r;
    *hi = (uint64_t)(r >> 64);
}
#endif

typedef struct { uint64_t lo, hi; } u128;

static inline u128 xor128(u128 a, u128 b) {
    u128 r = {a.lo ^ b.lo, a.hi ^ b.hi};
    return r;
}
static inline u128 shr32(u128 a) {
    u128 r = {(a.lo >> 32) | (a.hi << 32), a.hi >> 32};
    return r;
}
static inline u128 shr64(u128 a) {
    u128 r = {a.hi, 0};
    return r;
}
static inline uint32_t low32(u128 a) { return (uint32_t)a.lo; }
static inline u128 cmul(uint64_t a, uint64_t b) {
    u128 r;
    clmul64(a, b, &r.lo, &r.hi);
    return r;
}
static inline u128 load128(const uint8_t *p) {
    u128 r;
    memcpy(&r.lo, p, 8);
    memcpy(&r.hi, p + 8, 8);
    return r;
}
static inline u128 fold128(u128 x, u128 k) {
    return xor128(cmul(x.lo, k.lo), cmul(x.hi, k.hi));
}

static const u128 K1 = {0xf20c0dfeULL, 0x14cd00bd6ULL};
static const u128 K2 = {0x1384aa63aULL, 0xba4fc28eULL};
static const u128 K3 = {0x1c291d04ULL, 0x1d82c63daULL};
static const u128 K4 = {0x740eef02ULL, 0x9e4addf8ULL};
static const u128 K7 = {0xdd45aab8ULL, 0xdea713f1ULL};
static const u128 K8 = {0x105ec76f1ULL, 0};

static inline uint32_t reduce96(u128 x0) {
    x0 = xor128(cmul(low32(x0), K7.lo), shr32(x0));
    u128 x2 = cmul(low32(x0), K7.hi);
    x2 = cmul(low32(x2), K8.lo);
    u128 r = xor128(x0, x2);
    return (uint32_t)(r.lo >> 32);
}
static inline uint32_t reduce128(u128 x0) {
    return reduce96(xor128(cmul(x0.lo, K1.hi), shr64(x0)));
}

static uint32_t crc32c_sw(uint32_t crc, const uint8_t *p, size_t n) {
    crc = ~crc;
    while (n--) {
        crc ^= *p++;
        for (int i = 0; i < 8; i++) {
            crc = (crc >> 1) ^ (0x82f63b78U & (0U - (crc & 1)));
        }
    }
    return ~crc;
}

#if defined(__aarch64__) || defined(__x86_64__)
__attribute__((target("crypto")))
static uint32_t crc32c_fold(uint32_t crc, const uint8_t *buf, size_t len) {
    if (len < 16) return crc32c_sw(crc, buf, len);
    const uint8_t *p = buf;
    u128 x0 = load128(p);
    x0.lo ^= (uint32_t)~crc;
    p += 16;
    size_t rem = len - 16;
    if (rem >= 48) {
        u128 x1 = load128(p);
        u128 x2 = load128(p + 16);
        u128 x3 = load128(p + 32);
        p += 48;
        rem -= 48;
        while (rem >= 64) {
            x0 = xor128(fold128(x0, K4), load128(p));
            x1 = xor128(fold128(x1, K4), load128(p + 16));
            x2 = xor128(fold128(x2, K4), load128(p + 32));
            x3 = xor128(fold128(x3, K4), load128(p + 48));
            p += 64;
            rem -= 64;
        }
        x0 = xor128(xor128(fold128(x0, K3), fold128(x1, K2)), xor128(fold128(x2, K1), x3));
    }
    while (rem >= 16) {
        x0 = xor128(fold128(x0, K1), load128(p));
        p += 16;
        rem -= 16;
    }
    uint32_t c = reduce128(x0) ^ 0xffffffffU;
    if (rem) c = crc32c_sw(c, p, rem);
    return c;
}
#endif

uint32_t perf_crc32c_pmull(uint32_t crc, const uint8_t *buf, size_t len) {
#if defined(__aarch64__)
#if defined(__linux__)
    extern unsigned long getauxval(unsigned long);
    if (!(getauxval(6) & (1UL << 4))) return crc32c_sw(crc, buf, len);
#endif
    return crc32c_fold(crc, buf, len);
#elif defined(__x86_64__)
    if (!__builtin_cpu_supports("pclmul")) return crc32c_sw(crc, buf, len);
    return crc32c_fold(crc, buf, len);
#else
    return crc32c_sw(crc, buf, len);
#endif
}

/* 2x unrolled XXH64 (64 bytes per iteration) for comparison with std.hash. */
static inline uint64_t xxh_round(uint64_t acc, uint64_t v) {
    acc += v * 0xC2B2AE3D27D4EB4FULL;
    acc = (acc << 31) | (acc >> 33);
    return acc * 0x9E3779B185EBCA87ULL;
}
static inline uint64_t xxh_read64(const uint8_t *p) {
    uint64_t v;
    memcpy(&v, p, 8);
    return v;
}
uint64_t perf_xxh64_u2(const uint8_t *p, size_t len, uint64_t seed) {
    const uint64_t P1 = 0x9E3779B185EBCA87ULL, P2 = 0xC2B2AE3D27D4EB4FULL;
    const uint64_t P3 = 0x165667B19E3779F9ULL, P4 = 0x85EBCA77C2B2AE63ULL, P5 = 0x27D4EB2F165667C5ULL;
    uint64_t a = seed + P1 + P2, b = seed + P2, c = seed, d = seed - P1;
    size_t i = 0;
    if (len < 32) {
        uint64_t h = seed + P5 + len;
        while (i + 8 <= len) {
            uint64_t r = xxh_round(0, xxh_read64(p + i));
            h = ((h ^ r) << 27 | (h ^ r) >> 37) * P1 + P4;
            i += 8;
        }
        if (i + 4 <= len) {
            uint32_t v; memcpy(&v, p + i, 4);
            h ^= (uint64_t)v * P1;
            h = ((h << 23) | (h >> 41)) * P2 + P3;
            i += 4;
        }
        while (i < len) {
            h ^= (uint64_t)p[i] * P5;
            h = ((h << 11) | (h >> 53)) * P1;
            i++;
        }
        h ^= h >> 33; h *= P2; h ^= h >> 29; h *= P3; h ^= h >> 32;
        return h;
    }
    while (i + 64 <= len) {
        a = xxh_round(a, xxh_read64(p + i));
        b = xxh_round(b, xxh_read64(p + i + 8));
        c = xxh_round(c, xxh_read64(p + i + 16));
        d = xxh_round(d, xxh_read64(p + i + 24));
        a = xxh_round(a, xxh_read64(p + i + 32));
        b = xxh_round(b, xxh_read64(p + i + 40));
        c = xxh_round(c, xxh_read64(p + i + 48));
        d = xxh_round(d, xxh_read64(p + i + 56));
        i += 64;
    }
    while (i + 32 <= len) {
        a = xxh_round(a, xxh_read64(p + i));
        b = xxh_round(b, xxh_read64(p + i + 8));
        c = xxh_round(c, xxh_read64(p + i + 16));
        d = xxh_round(d, xxh_read64(p + i + 24));
        i += 32;
    }
    uint64_t h = ((a << 1) | (a >> 63)) + ((b << 7) | (b >> 57)) + ((c << 12) | (c >> 52)) + ((d << 18) | (d >> 46));
    h = (h ^ xxh_round(0, a)) * P1 + P4;
    h = (h ^ xxh_round(0, b)) * P1 + P4;
    h = (h ^ xxh_round(0, c)) * P1 + P4;
    h = (h ^ xxh_round(0, d)) * P1 + P4;
    h += len;
    while (i + 8 <= len) {
        uint64_t r = xxh_round(0, xxh_read64(p + i));
        h = ((h ^ r) << 27 | (h ^ r) >> 37) * P1 + P4;
        i += 8;
    }
    if (i + 4 <= len) {
        uint32_t v;
        memcpy(&v, p + i, 4);
        h ^= (uint64_t)v * P1;
        h = ((h << 23) | (h >> 41)) * P2 + P3;
        i += 4;
    }
    while (i < len) {
        h ^= (uint64_t)p[i] * P5;
        h = ((h << 11) | (h >> 53)) * P1;
        i++;
    }
    h ^= h >> 33; h *= P2; h ^= h >> 29; h *= P3; h ^= h >> 32;
    return h;
}
uint64_t perf_xxh64_u4(const uint8_t *p, size_t len, uint64_t seed) {
    const uint64_t P1 = 0x9E3779B185EBCA87ULL, P2 = 0xC2B2AE3D27D4EB4FULL;
    const uint64_t P3 = 0x165667B19E3779F9ULL, P4 = 0x85EBCA77C2B2AE63ULL, P5 = 0x27D4EB2F165667C5ULL;
    uint64_t a = seed + P1 + P2, b = seed + P2, c = seed, d = seed - P1;
    size_t i = 0;
    if (len < 32) {
        uint64_t h = seed + P5 + len;
        while (i + 8 <= len) {
            uint64_t r = xxh_round(0, xxh_read64(p + i));
            h = ((h ^ r) << 27 | (h ^ r) >> 37) * P1 + P4;
            i += 8;
        }
        if (i + 4 <= len) {
            uint32_t v; memcpy(&v, p + i, 4);
            h ^= (uint64_t)v * P1;
            h = ((h << 23) | (h >> 41)) * P2 + P3;
            i += 4;
        }
        while (i < len) {
            h ^= (uint64_t)p[i] * P5;
            h = ((h << 11) | (h >> 53)) * P1;
            i++;
        }
        h ^= h >> 33; h *= P2; h ^= h >> 29; h *= P3; h ^= h >> 32;
        return h;
    }
    while (i + 128 <= len) {
        for (int k = 0; k < 4; k++) {
            a = xxh_round(a, xxh_read64(p + i + k * 32));
            b = xxh_round(b, xxh_read64(p + i + k * 32 + 8));
            c = xxh_round(c, xxh_read64(p + i + k * 32 + 16));
            d = xxh_round(d, xxh_read64(p + i + k * 32 + 24));
        }
        i += 128;
    }
    while (i + 32 <= len) {
        a = xxh_round(a, xxh_read64(p + i));
        b = xxh_round(b, xxh_read64(p + i + 8));
        c = xxh_round(c, xxh_read64(p + i + 16));
        d = xxh_round(d, xxh_read64(p + i + 24));
        i += 32;
    }
    uint64_t h = ((a << 1) | (a >> 63)) + ((b << 7) | (b >> 57)) + ((c << 12) | (c >> 52)) + ((d << 18) | (d >> 46));
    h = (h ^ xxh_round(0, a)) * P1 + P4;
    h = (h ^ xxh_round(0, b)) * P1 + P4;
    h = (h ^ xxh_round(0, c)) * P1 + P4;
    h = (h ^ xxh_round(0, d)) * P1 + P4;
    h += len;
    while (i + 8 <= len) {
        uint64_t r = xxh_round(0, xxh_read64(p + i));
        h = ((h ^ r) << 27 | (h ^ r) >> 37) * P1 + P4;
        i += 8;
    }
    if (i + 4 <= len) {
        uint32_t v;
        memcpy(&v, p + i, 4);
        h ^= (uint64_t)v * P1;
        h = ((h << 23) | (h >> 41)) * P2 + P3;
        i += 4;
    }
    while (i < len) {
        h ^= (uint64_t)p[i] * P5;
        h = ((h << 11) | (h >> 53)) * P1;
        i++;
    }
    h ^= h >> 33; h *= P2; h ^= h >> 29; h *= P3; h ^= h >> 32;
    return h;
}
