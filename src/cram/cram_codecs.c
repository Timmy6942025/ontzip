/*
 * CRAM v3.1 block codecs.
 *
 * rANS Nx16 (CRAM method 5) format and frequency-table layout follow the
 * CRAM v3.1 / htscodecs specification.  The rANS Nx16 implementation here is
 * a clean C implementation of the documented format (order-0/order-1,
 * 4-way and 32-way states, pack/RLE/stripe transforms); it does not link
 * htslib or htscodecs.
 */
#include "cram_codecs.h"
#include "cram_gzip.h"
#if defined(__APPLE__)
#include <bzlib.h>
extern int lzma_stream_buffer_decode(uint64_t *memlimit, uint32_t flags, const void *allocator,
                                     const uint8_t *in, size_t *in_pos, size_t in_size,
                                     uint8_t *out, size_t *out_pos, size_t out_size);
#endif
#include <math.h>
#include <limits.h>

/* ------------------------------------------------------------------ */
/* rANS Nx16 primitives                                               */
/* ------------------------------------------------------------------ */

#define RANS_BYTE_L (1u << 15)
#define TF_SHIFT 12
#define TOTFREQ (1 << TF_SHIFT)
#define TF_SHIFT_O1 12
#define TF_SHIFT_O1_FAST 10
#define TOTFREQ_O1 (1 << TF_SHIFT_O1)
#define TOTFREQ_O1_FAST (1 << TF_SHIFT_O1_FAST)

#define X_PACK   0x80
#define X_RLE    0x40
#define X_CAT    0x20
#define X_NOSZ   0x10
#define X_STRIPE 0x08
#define X_32     0x04

typedef uint32_t RansState;

typedef struct {
    uint32_t x_max;
    uint32_t rcp_freq;
    uint32_t bias;
    uint16_t cmpl_freq;
    uint16_t rcp_shift;
} RansEncSymbol;

typedef struct {
    uint16_t f;
    uint16_t b;
} fb_t;

static inline uint32_t round2_u32(uint32_t v) {
    v--;
    v |= v >> 1; v |= v >> 2; v |= v >> 4; v |= v >> 8; v |= v >> 16;
    return v + 1;
}

static int normalise_freq(uint32_t *F, int size, uint32_t tot) {
    int m, M, j, loop = 0;
    uint64_t tr;
    if (!size) return 0;
again:
    tr = ((uint64_t)tot << 31) / (uint64_t)size + (1u << 30) / (uint64_t)size;
    for (size = m = M = j = 0; j < 256; j++) {
        if (!F[j]) continue;
        if (m < (int)F[j]) { m = (int)F[j]; M = j; }
        F[j] = (uint32_t)(((uint64_t)F[j] * tr) >> 31);
        if (F[j] == 0) F[j] = 1;
        size += (int)F[j];
    }
    int adjust = (int)tot - size;
    if (adjust > 0) {
        F[M] += (uint32_t)adjust;
    } else if (adjust < 0) {
        if ((int)F[M] > -adjust && (loop == 1 || (int)(F[M] / 2) >= -adjust)) {
            F[M] += (uint32_t)adjust;
        } else {
            if (loop < 1) { loop++; goto again; }
            adjust += (int)F[M] - 1;
            F[M] = 1;
            for (j = 0; adjust && j < 256; j++) {
                if (F[j] < 2) continue;
                int d = (int)F[j] > -adjust;
                int mm = d ? adjust : 1 - (int)F[j];
                F[j] += (uint32_t)mm;
                adjust -= mm;
            }
        }
    }
    return F[M] > 0 ? 0 : -1;
}

static inline void normalise_freq_shift(uint32_t *F, uint32_t size, uint32_t max_tot) {
    if (size == 0 || size == max_tot) return;
    int shift = 0;
    while (size < max_tot) { size *= 2; shift++; }
    for (int i = 0; i < 256; i++) F[i] <<= shift;
}

static inline void RansEncInit(RansState *r) { *r = RANS_BYTE_L; }

static inline void RansEncSymbolInit(RansEncSymbol *s, uint32_t start, uint32_t freq, uint32_t scale_bits) {
    s->x_max = ((RANS_BYTE_L >> scale_bits) << 16) * freq - 1;
    s->cmpl_freq = (uint16_t)((1u << scale_bits) - freq);
    if (freq < 2) {
        s->rcp_freq = ~0u;
        s->rcp_shift = 0;
        s->bias = start + (1u << scale_bits) - 1;
    } else {
        uint32_t shift = 0;
        while (freq > (1u << shift)) shift++;
        s->rcp_freq = (uint32_t)(((1ull << (shift + 31)) + freq - 1) / freq);
        s->rcp_shift = (uint16_t)(shift - 1);
        s->bias = start;
    }
    s->rcp_shift += 32;
}

static inline void RansEncPutSymbol(RansState *r, uint8_t **pptr, const RansEncSymbol *sym) {
    uint32_t x = *r;
    if (x > sym->x_max) {
        uint8_t *ptr = *pptr;
        ptr -= 2;
        ptr[0] = (uint8_t)(x & 0xff);
        ptr[1] = (uint8_t)((x >> 8) & 0xff);
        x >>= 16;
        *pptr = ptr;
    }
    uint32_t q = (uint32_t)(((uint64_t)x * sym->rcp_freq) >> sym->rcp_shift);
    *r = x + sym->bias + q * sym->cmpl_freq;
}

static inline void RansEncFlush(RansState *r, uint8_t **pptr) {
    uint32_t x = *r;
    uint8_t *ptr = *pptr - 4;
    ptr[0] = (uint8_t)(x >> 0);
    ptr[1] = (uint8_t)(x >> 8);
    ptr[2] = (uint8_t)(x >> 16);
    ptr[3] = (uint8_t)(x >> 24);
    *pptr = ptr;
}

static inline int RansDecInit(RansState *r, const uint8_t **pptr, const uint8_t *end) {
    const uint8_t *p = *pptr;
    if (p + 4 > end) return -1;
    uint32_t x = (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    *pptr = p + 4;
    *r = x;
    return x >= RANS_BYTE_L ? 0 : -1;
}

static inline int RansDecRenorm(RansState *r, const uint8_t **pptr, const uint8_t *end) {
    uint32_t x = *r;
    if (x < RANS_BYTE_L) {
        const uint8_t *p = *pptr;
        if (p + 2 > end) return -1;
        uint32_t y = (uint32_t)p[0] | ((uint32_t)p[1] << 8);
        x = (x << 16) | y;
        *pptr = p + 2;
    }
    *r = x;
    return 0;
}

/* Branchless renorm; requires at least 2 readable padding bytes after the
   logical end of the compressed stream. */
static inline void RansDecRenormFast(RansState *r, const uint8_t **pptr) {
    uint32_t x = *r;
    const uint8_t *p = *pptr;
    uint32_t mask = (uint32_t)(-(int32_t)(x < RANS_BYTE_L));
    uint32_t y = (uint32_t)p[0] | ((uint32_t)p[1] << 8);
    x = (x << (16 & mask)) | (y & mask);
    *pptr = p + (2 & mask);
    *r = x;
}

#define RANS_RENORM_FAST(r, cp) do { \
    uint32_t _x = (r); \
    uint32_t _mask = (uint32_t)(-(int32_t)(_x < RANS_BYTE_L)); \
    uint32_t _y = (uint32_t)(cp)[0] | ((uint32_t)(cp)[1] << 8); \
    (r) = (_x << (16 & _mask)) | (_y & _mask); \
    (cp) += (2 & _mask); \
} while (0)

/* Alphabet RLE coding used by rANS frequency tables */
static int encode_alphabet(Buf *b, const uint32_t *F) {
    int rle = 0;
    for (int j = 0; j < 256; j++) {
        if (!F[j]) continue;
        if (rle) {
            rle--;
        } else {
            if (buf_putc(b, (uint8_t)j) < 0) return -1;
            if (!rle && j && F[j - 1]) {
                int r;
                for (r = j + 1; r < 256 && F[r]; r++) {}
                rle = r - j - 1;
                if (buf_putc(b, (uint8_t)rle) < 0) return -1;
            }
        }
    }
    return buf_putc(b, 0);
}

static int decode_alphabet(const uint8_t **pp, const uint8_t *end, uint32_t *F) {
    const uint8_t *cp = *pp;
    if (cp >= end) return 0;
    const uint8_t *op = cp;
    int rle = 0;
    int j = *cp++;
    if (cp + 2 >= end) goto carefully;
    do {
        F[j] = 1;
        if (!rle && j + 1 == *cp) {
            j = *cp++;
            rle = *cp++;
        } else if (rle) {
            rle--;
            j++;
            if (j > 255) return 0;
        } else {
            j = *cp++;
        }
    } while (j && cp + 2 < end);
carefully:
    if (j) {
        do {
            F[j] = 1;
            if (cp >= end) return 0;
            if (!rle && j + 1 == *cp) {
                if (cp + 1 >= end) return 0;
                j = *cp++;
                rle = *cp++;
            } else if (rle) {
                rle--;
                j++;
                if (j > 255) return 0;
            } else {
                if (cp >= end) return 0;
                j = *cp++;
            }
        } while (j && cp < end);
    }
    *pp = cp;
    return (int)(cp - op);
}

static int encode_freq(Buf *b, const uint32_t *F) {
    if (encode_alphabet(b, F) < 0) return -1;
    for (int j = 0; j < 256; j++) {
        if (F[j] && hts_var_put_u32(b, F[j]) < 0) return -1;
    }
    return 0;
}

static int decode_freq(const uint8_t **pp, const uint8_t *end, uint32_t *F, uint32_t *fsum) {
    const uint8_t *cp = *pp;
    if (cp >= end) return 0;
    const uint8_t *op = cp;
    int fsz = decode_alphabet(&cp, end, F);
    if (!fsz) return 0;
    uint32_t tot = 0;
    for (int j = 0; j < 256; j++) {
        if (F[j]) {
            uint32_t v;
            int n = hts_var_get_u32(&cp, end, &v);
            if (n < 0) return 0;
            F[j] = v;
            tot += v;
        }
    }
    *fsum = tot;
    *pp = cp;
    return (int)(cp - op);
}

static int encode_freq_d(Buf *b, const uint32_t *F0, const uint32_t *F) {
    int dz = 0;
    for (int j = 0; j < 256; j++) {
        if (!F0[j]) continue;
        if (F[j] != 0) {
            if (dz) {
                /* replace dz zero bytes with zero + (dz-1) run length */
                b->len -= (size_t)(dz - 1);
                if (buf_putc(b, (uint8_t)(dz - 1)) < 0) return -1;
                dz = 0;
            }
            if (hts_var_put_u32(b, F[j]) < 0) return -1;
        } else {
            dz++;
            if (buf_putc(b, 0) < 0) return -1;
        }
    }
    if (dz) {
        b->len -= (size_t)(dz - 1);
        if (buf_putc(b, (uint8_t)(dz - 1)) < 0) return -1;
    }
    return 0;
}

static int decode_freq_d(const uint8_t **pp, const uint8_t *end, const uint32_t *F0,
                         uint32_t *F, uint32_t *total) {
    const uint8_t *cp = *pp;
    if (cp >= end) return 0;
    const uint8_t *op = cp;
    int dz = 0;
    uint32_t T = 0;
    for (int j = 0; j < 256 && cp < end; j++) {
        if (!F0[j]) continue;
        uint32_t f;
        if (dz) {
            f = 0;
            dz--;
        } else {
            if (cp >= end) return 0;
            int n = hts_var_get_u32(&cp, end, &f);
            if (n < 0) return 0;
            if (f == 0) {
                if (cp >= end) return 0;
                dz = *cp++;
            }
        }
        F[j] = f;
        T += f;
    }
    if (total) *total = T;
    *pp = cp;
    return (int)(cp - op);
}

/* ------------------------------------------------------------------ */
/* Raw rANS 4x16 / 32x16 (no order byte, no size varint)              */
/* ------------------------------------------------------------------ */

static int rans_enc_o0_4x16(const uint8_t *in, size_t n, Buf *out) {
    uint32_t F[256] = {0};
    for (size_t i = 0; i < n; i++) F[in[i]]++;
    uint32_t fsum = (uint32_t)n;
    uint32_t max_val = round2_u32(fsum);
    if (max_val > TOTFREQ) max_val = TOTFREQ;
    if (normalise_freq(F, (int)fsum, max_val) < 0) return -1;
    fsum = max_val;
    if (encode_freq(out, F) < 0) return -1;
    if (normalise_freq(F, (int)fsum, TOTFREQ) < 0) return -1;

    RansEncSymbol syms[256];
    uint32_t x = 0;
    for (int j = 0; j < 256; j++) {
        if (F[j]) {
            RansEncSymbolInit(&syms[j], x, F[j], TF_SHIFT);
            x += F[j];
        }
    }
    if (x != TOTFREQ) return -1;

    size_t bound = (size_t)(n * 1.1) + 4096;
    uint8_t *tmp = (uint8_t *)malloc(bound);
    if (!tmp) return -1;
    uint8_t *ptr = tmp + bound;
    RansState r[4];
    for (int i = 0; i < 4; i++) RansEncInit(&r[i]);

    size_t rem = n & 3;
    if (rem == 3) RansEncPutSymbol(&r[2], &ptr, &syms[in[n - 1]]);
    if (rem >= 2) RansEncPutSymbol(&r[1], &ptr, &syms[in[n - rem + 1]]);
    if (rem >= 1) RansEncPutSymbol(&r[0], &ptr, &syms[in[n - rem]]);
    for (size_t i = n & ~(size_t)3; i > 0; i -= 4) {
        RansEncPutSymbol(&r[3], &ptr, &syms[in[i - 1]]);
        RansEncPutSymbol(&r[2], &ptr, &syms[in[i - 2]]);
        RansEncPutSymbol(&r[1], &ptr, &syms[in[i - 3]]);
        RansEncPutSymbol(&r[0], &ptr, &syms[in[i - 4]]);
    }
    RansEncFlush(&r[3], &ptr);
    RansEncFlush(&r[2], &ptr);
    RansEncFlush(&r[1], &ptr);
    RansEncFlush(&r[0], &ptr);
    int rc = buf_put(out, ptr, (size_t)(tmp + bound - ptr));
    free(tmp);
    return rc;
}

static int rans_dec_o0_4x16(const uint8_t *in, size_t n, uint8_t *out, size_t out_sz) {
    const uint8_t *cp = in, *end = in + n;
    uint32_t F[256] = {0}, fsum = 0;
    int fsz = decode_freq(&cp, end, F, &fsum);
    if (!fsz) return -1;
    normalise_freq_shift(F, fsum, TOTFREQ);
    uint8_t ssym[TOTFREQ];
    uint16_t sfreq[TOTFREQ], sbase[TOTFREQ];
    uint32_t x = 0;
    for (int j = 0; j < 256; j++) {
        if (!F[j]) continue;
        if (F[j] > TOTFREQ - x) return -1;
        for (uint32_t y = 0; y < F[j]; y++) {
            ssym[x + y] = (uint8_t)j;
            sfreq[x + y] = (uint16_t)F[j];
            sbase[x + y] = (uint16_t)y;
        }
        x += F[j];
    }
    if (x != TOTFREQ) return -1;
    RansState R[4];
    for (int i = 0; i < 4; i++) if (RansDecInit(&R[i], &cp, end) < 0) return -1;
    uint32_t r0 = R[0], r1 = R[1], r2 = R[2], r3 = R[3];
    size_t i = 0;
    for (; i + 8 <= out_sz; i += 8) {
        uint32_t m0 = r0 & (TOTFREQ - 1);
        out[i + 0] = ssym[m0];
        r0 = (uint32_t)sfreq[m0] * (r0 >> TF_SHIFT) + sbase[m0];
        RANS_RENORM_FAST(r0, cp);
        uint32_t m1 = r1 & (TOTFREQ - 1);
        out[i + 1] = ssym[m1];
        r1 = (uint32_t)sfreq[m1] * (r1 >> TF_SHIFT) + sbase[m1];
        RANS_RENORM_FAST(r1, cp);
        uint32_t m2 = r2 & (TOTFREQ - 1);
        out[i + 2] = ssym[m2];
        r2 = (uint32_t)sfreq[m2] * (r2 >> TF_SHIFT) + sbase[m2];
        RANS_RENORM_FAST(r2, cp);
        uint32_t m3 = r3 & (TOTFREQ - 1);
        out[i + 3] = ssym[m3];
        r3 = (uint32_t)sfreq[m3] * (r3 >> TF_SHIFT) + sbase[m3];
        RANS_RENORM_FAST(r3, cp);
        uint32_t m4 = r0 & (TOTFREQ - 1);
        out[i + 4] = ssym[m4];
        r0 = (uint32_t)sfreq[m4] * (r0 >> TF_SHIFT) + sbase[m4];
        RANS_RENORM_FAST(r0, cp);
        uint32_t m5 = r1 & (TOTFREQ - 1);
        out[i + 5] = ssym[m5];
        r1 = (uint32_t)sfreq[m5] * (r1 >> TF_SHIFT) + sbase[m5];
        RANS_RENORM_FAST(r1, cp);
        uint32_t m6 = r2 & (TOTFREQ - 1);
        out[i + 6] = ssym[m6];
        r2 = (uint32_t)sfreq[m6] * (r2 >> TF_SHIFT) + sbase[m6];
        RANS_RENORM_FAST(r2, cp);
        uint32_t m7 = r3 & (TOTFREQ - 1);
        out[i + 7] = ssym[m7];
        r3 = (uint32_t)sfreq[m7] * (r3 >> TF_SHIFT) + sbase[m7];
        RANS_RENORM_FAST(r3, cp);
    }
    for (; i < out_sz; i++) {
        uint32_t m = r0 & (TOTFREQ - 1);
        out[i] = ssym[m];
        r0 = (uint32_t)sfreq[m] * (r0 >> TF_SHIFT) + sbase[m];
        RANS_RENORM_FAST(r0, cp);
        uint32_t t = r0; r0 = r1; r1 = r2; r2 = r3; r3 = t;
    }
    if (cp > end) return -1;
    return 0;
}

static int rans_enc_o1_4x16(const uint8_t *in, size_t n, Buf *out) {
    if (n < 8) return -1;
    uint32_t (*F)[256] = (uint32_t (*)[256])calloc(256, sizeof(*F));
    uint32_t T[256] = {0};
    if (!F) return -1;
    size_t isz4 = n / 4;
    /* htscodecs O1 histogram: transitions across the whole input, plus
       the last symbol as a context, plus context-0 starts for regions 1..3.
       This guarantees every symbol present in the input has T[symbol] > 0,
       which the frequency-table encoding relies on. */
    {
        uint8_t prev = 0;
        for (size_t i = 0; i < n; i++) {
            uint8_t c = in[i];
            F[prev][c]++;
            T[prev]++;
            prev = c;
        }
        T[prev]++;
        for (int z = 1; z < 4; z++) {
            F[0][in[(size_t)z * isz4]]++;
            T[0]++;
        }
    }
    if (T[0] == 0) T[0] = 1;
    if (buf_putc(out, (uint8_t)(TF_SHIFT_O1 << 4)) < 0) { free(F); return -1; }
    uint32_t T_alpha[256];
    memcpy(T_alpha, T, sizeof(T));
    if (encode_alphabet(out, T_alpha) < 0) { free(F); return -1; }
    for (int i = 0; i < 256; i++) {
        if (!T[i]) continue;
        uint32_t orig = T[i];
        if (normalise_freq(F[i], (int)orig, TOTFREQ_O1) < 0) { free(F); return -1; }
        if (encode_freq_d(out, T_alpha, F[i]) < 0) { free(F); return -1; }
        T[i] = TOTFREQ_O1;
    }
    RansEncSymbol (*syms)[256] = (RansEncSymbol (*)[256])calloc(256, sizeof(*syms));
    if (!syms) { free(F); return -1; }
    for (int i = 0; i < 256; i++) {
        if (!T[i]) continue;
        uint32_t x = 0;
        for (int j = 0; j < 256; j++) {
            if (F[i][j]) {
                RansEncSymbolInit(&syms[i][j], x, F[i][j], TF_SHIFT_O1);
                x += F[i][j];
            }
        }
        if (x != TOTFREQ_O1) { free(syms); free(F); return -1; }
    }
    free(F);

    size_t bound = (size_t)(n * 1.1) + 4096;
    uint8_t *tmp = (uint8_t *)malloc(bound);
    if (!tmp) { free(syms); return -1; }
    uint8_t *ptr = tmp + bound;
    RansState r[4];
    for (int i = 0; i < 4; i++) RansEncInit(&r[i]);

    /* State 3 extra symbols beyond the 4-way main loop. */
    for (size_t idx = n - 1; idx >= 4 * isz4; idx--) {
        uint8_t sym = in[idx];
        uint8_t ctx = in[idx - 1];
        RansEncPutSymbol(&r[3], &ptr, &syms[ctx][sym]);
        if (idx == 4 * isz4) break;
    }
    /* Main interleaved loop: states 3,2,1,0. */
    for (size_t ii = isz4 - 2 + 1; ii-- > 0; ) {
        for (int z = 3; z >= 0; z--) {
            size_t base = (size_t)z * isz4;
            uint8_t ctx = in[base + ii];
            uint8_t sym = in[base + ii + 1];
            RansEncPutSymbol(&r[z], &ptr, &syms[ctx][sym]);
        }
    }
    /* First symbol of each region uses context 0. */
    for (int z = 3; z >= 0; z--) {
        uint8_t sym = in[(size_t)z * isz4];
        RansEncPutSymbol(&r[z], &ptr, &syms[0][sym]);
    }
    RansEncFlush(&r[3], &ptr);
    RansEncFlush(&r[2], &ptr);
    RansEncFlush(&r[1], &ptr);
    RansEncFlush(&r[0], &ptr);
    int rc = buf_put(out, ptr, (size_t)(tmp + bound - ptr));
    free(tmp);
    free(syms);
    return rc;
}

static int rans_dec_o1(const uint8_t *in, size_t n, uint8_t *out, size_t out_sz, int nx) {
    const uint8_t *cp = in, *end = in + n;
    if (n < 1) return -1;
    uint8_t first = *cp++;
    int shift = first >> 4;
    if (shift != TF_SHIFT_O1 && shift != TF_SHIFT_O1_FAST) return -1;
    uint8_t *c_freq = NULL;
    const uint8_t *c_freq_end = end;
    const uint8_t *tab_end = NULL;
    if (first & 1) {
        uint32_t u_freq_sz, c_freq_sz;
        if (hts_var_get_u32(&cp, end, &u_freq_sz) < 0) return -1;
        if (hts_var_get_u32(&cp, end, &c_freq_sz) < 0) return -1;
        if (c_freq_sz > (size_t)(end - cp)) return -1;
        tab_end = cp + c_freq_sz;
        c_freq = (uint8_t *)malloc(u_freq_sz);
        if (!c_freq) return -1;
        if (rans_dec_o0_4x16(cp, c_freq_sz, c_freq, u_freq_sz) < 0) { free(c_freq); return -1; }
        cp = c_freq;
        c_freq_end = c_freq + u_freq_sz;
    }
    uint32_t F0[256] = {0};
    int fsz = decode_alphabet(&cp, c_freq_end, F0);
    if (!fsz) { free(c_freq); return -1; }
    size_t stride = (size_t)1 << shift;
    uint8_t *sfb = (uint8_t *)malloc(256 * stride);
    fb_t *fb = (fb_t *)malloc(256 * 256 * sizeof(fb_t));
    if (!sfb || !fb) { free(sfb); free(fb); free(c_freq); return -1; }
    for (int i = 0; i < 256; i++) {
        if (!F0[i]) continue;
        uint32_t F[256] = {0}, T = 0;
        fsz = decode_freq_d(&cp, c_freq_end, F0, F, &T);
        if (!fsz) { free(sfb); free(fb); free(c_freq); return -1; }
        if (!T) continue;
        normalise_freq_shift(F, T, (uint32_t)stride);
        uint32_t x = 0;
        for (int j = 0; j < 256; j++) {
            if (!F[j]) continue;
            if (F[j] > stride - x) { free(sfb); free(fb); free(c_freq); return -1; }
            memset(&sfb[(size_t)i * stride + x], j, F[j]);
            fb[(size_t)i * 256 + j].f = (uint16_t)F[j];
            fb[(size_t)i * 256 + j].b = (uint16_t)x;
            x += F[j];
        }
        if (x != stride) { free(sfb); free(fb); free(c_freq); return -1; }
    }
    if (tab_end) cp = tab_end;
    free(c_freq);

    RansState R[32];
    for (int z = 0; z < nx; z++) {
        if (RansDecInit(&R[z], &cp, end) < 0) { free(sfb); free(fb); return -1; }
    }
    size_t isz4 = out_sz / (size_t)nx;
    uint32_t mask = (uint32_t)(stride - 1);
    if (nx == 4) {
        size_t i0 = 0, i1 = isz4, i2 = 2 * isz4, i3 = 3 * isz4;
        const uint8_t *s0 = sfb, *s1 = sfb, *s2 = sfb, *s3 = sfb;
        const fb_t *f0 = fb, *f1 = fb, *f2 = fb, *f3 = fb;
        uint32_t r0 = R[0], r1 = R[1], r2 = R[2], r3 = R[3];
        for (size_t ii = 0; ii < isz4; ii++) {
            uint32_t m0 = r0 & mask; uint8_t c0 = s0[m0]; fb_t e0 = f0[c0];
            r0 = (uint32_t)e0.f * (r0 >> shift) + m0 - e0.b;
            out[i0++] = c0; s0 = sfb + (size_t)c0 * stride; f0 = fb + (size_t)c0 * 256;
            RANS_RENORM_FAST(r0, cp);
            uint32_t m1 = r1 & mask; uint8_t c1 = s1[m1]; fb_t e1 = f1[c1];
            r1 = (uint32_t)e1.f * (r1 >> shift) + m1 - e1.b;
            out[i1++] = c1; s1 = sfb + (size_t)c1 * stride; f1 = fb + (size_t)c1 * 256;
            RANS_RENORM_FAST(r1, cp);
            uint32_t m2 = r2 & mask; uint8_t c2 = s2[m2]; fb_t e2 = f2[c2];
            r2 = (uint32_t)e2.f * (r2 >> shift) + m2 - e2.b;
            out[i2++] = c2; s2 = sfb + (size_t)c2 * stride; f2 = fb + (size_t)c2 * 256;
            RANS_RENORM_FAST(r2, cp);
            uint32_t m3 = r3 & mask; uint8_t c3 = s3[m3]; fb_t e3 = f3[c3];
            r3 = (uint32_t)e3.f * (r3 >> shift) + m3 - e3.b;
            out[i3++] = c3; s3 = sfb + (size_t)c3 * stride; f3 = fb + (size_t)c3 * 256;
            RANS_RENORM_FAST(r3, cp);
        }
        for (size_t pos = 4 * isz4; pos < out_sz; pos++) {
            uint32_t m = r3 & mask; uint8_t c = s3[m]; fb_t e = f3[c];
            r3 = (uint32_t)e.f * (r3 >> shift) + m - e.b;
            out[pos] = c; s3 = sfb + (size_t)c * stride; f3 = fb + (size_t)c * 256;
            RANS_RENORM_FAST(r3, cp);
        }
    } else {
        size_t i4[32];
        const uint8_t *srow[32];
        const fb_t *frow[32];
        for (int z = 0; z < nx; z++) { i4[z] = (size_t)z * isz4; srow[z] = sfb; frow[z] = fb; }
        for (size_t ii = 0; ii < isz4; ii++) {
            for (int z = 0; z < nx; z++) {
                uint32_t m = R[z] & mask;
                uint8_t c = srow[z][m];
                fb_t e = frow[z][c];
                R[z] = (uint32_t)e.f * (R[z] >> shift) + m - e.b;
                out[i4[z]++] = c;
                srow[z] = sfb + (size_t)c * stride;
                frow[z] = fb + (size_t)c * 256;
                RANS_RENORM_FAST(R[z], cp);
            }
        }
        int z = nx - 1;
        for (size_t pos = (size_t)nx * isz4; pos < out_sz; pos++) {
            uint32_t m = R[z] & mask;
            uint8_t c = srow[z][m];
            fb_t e = frow[z][c];
            R[z] = (uint32_t)e.f * (R[z] >> shift) + m - e.b;
            out[pos] = c;
            srow[z] = sfb + (size_t)c * stride;
            frow[z] = fb + (size_t)c * 256;
            RANS_RENORM_FAST(R[z], cp);
        }
    }
    if (cp > end) { free(sfb); free(fb); return -1; }
    free(sfb);
    free(fb);
    return 0;
}

static int rans_dec_o0_32x16(const uint8_t *in, size_t n, uint8_t *out, size_t out_sz) {
    const uint8_t *cp = in, *end = in + n;
    uint32_t F[256] = {0}, fsum = 0;
    int fsz = decode_freq(&cp, end, F, &fsum);
    if (!fsz) return -1;
    normalise_freq_shift(F, fsum, TOTFREQ);
    uint8_t ssym[TOTFREQ];
    uint16_t sfreq[TOTFREQ], sbase[TOTFREQ];
    uint32_t x = 0;
    for (int j = 0; j < 256; j++) {
        if (!F[j]) continue;
        if (F[j] > TOTFREQ - x) return -1;
        for (uint32_t y = 0; y < F[j]; y++) {
            ssym[x + y] = (uint8_t)j;
            sfreq[x + y] = (uint16_t)F[j];
            sbase[x + y] = (uint16_t)y;
        }
        x += F[j];
    }
    if (x != TOTFREQ) return -1;
    RansState R[32];
    for (int z = 0; z < 32; z++) if (RansDecInit(&R[z], &cp, end) < 0) return -1;
    size_t out_end = out_sz & ~(size_t)31;
    for (size_t i = 0; i < out_end; i += 32) {
        for (int z = 0; z < 32; z++) {
            uint32_t m = R[z] & (TOTFREQ - 1);
            out[i + z] = ssym[m];
            R[z] = (uint32_t)sfreq[m] * (R[z] >> TF_SHIFT) + sbase[m];
            RANS_RENORM_FAST(R[z], cp);
        }
    }
    size_t rem = out_sz & 31;
    for (size_t z = rem; z-- > 0; ) {
        uint32_t m = R[z] & (TOTFREQ - 1);
        out[out_end + z] = ssym[m];
    }
    if (cp > end) return -1;
    return 0;
}

/* ------------------------------------------------------------------ */
/* Pack and RLE transforms                                            */
/* ------------------------------------------------------------------ */

static int pack_encode(const uint8_t *in, size_t n, Buf *meta, Buf *packed) {
    int p[256] = {0};
    for (size_t i = 0; i < n; i++) p[in[i]] = 1;
    int ns = 0;
    uint8_t syms[256];
    for (int i = 0; i < 256; i++) if (p[i]) { p[i] = ns; syms[ns++] = (uint8_t)i; }
    if (ns > 16) return -1;
    if (buf_putc(meta, (uint8_t)(ns & 0xff)) < 0) return -1;
    for (int i = 0; i < ns; i++) if (buf_putc(meta, syms[i]) < 0) return -1;
    int vpb;
    if (ns > 4) vpb = 2;
    else if (ns > 2) vpb = 4;
    else if (ns > 1) vpb = 8;
    else vpb = 0;
    if (vpb == 0) return 0;
    if (vpb == 2) {
        for (size_t i = 0; i + 1 < n; i += 2)
            if (buf_putc(packed, (uint8_t)(p[in[i]] | (p[in[i + 1]] << 4))) < 0) return -1;
        if (n & 1) if (buf_putc(packed, (uint8_t)p[in[n - 1]]) < 0) return -1;
    } else if (vpb == 4) {
        size_t i = 0;
        for (; i + 3 < n; i += 4)
            if (buf_putc(packed, (uint8_t)(p[in[i]] | (p[in[i + 1]] << 2) | (p[in[i + 2]] << 4) | (p[in[i + 3]] << 6))) < 0) return -1;
        if (i < n) {
            uint8_t v = 0;
            int sh = 0;
            for (; i < n; i++, sh += 2) v |= (uint8_t)(p[in[i]] << sh);
            if (buf_putc(packed, v) < 0) return -1;
        }
    } else {
        size_t i = 0;
        for (; i + 7 < n; i += 8) {
            uint8_t v = 0;
            for (int k = 0; k < 8; k++) v |= (uint8_t)(p[in[i + k]] << k);
            if (buf_putc(packed, v) < 0) return -1;
        }
        if (i < n) {
            uint8_t v = 0;
            int sh = 0;
            for (; i < n; i++, sh++) v |= (uint8_t)(p[in[i]] << sh);
            if (buf_putc(packed, v) < 0) return -1;
        }
    }
    return 0;
}

static int pack_decode_meta(const uint8_t **pp, const uint8_t *end, uint8_t map[256], int *nsym) {
    const uint8_t *cp = *pp;
    if (cp >= end) return -1;
    unsigned n = *cp++;
    if (n == 0) n = 256;
    if (n <= 1) *nsym = 0;
    else if (n <= 2) *nsym = 8;
    else if (n <= 4) *nsym = 4;
    else if (n <= 16) *nsym = 2;
    else { *nsym = 1; *pp = cp; return 0; }
    if (cp >= end) return -1;
    unsigned c = 0;
    while (c < n && cp < end) map[c++] = *cp++;
    if (c < n) return -1;
    *pp = cp;
    return 0;
}

static int pack_decode(const uint8_t *in, size_t n, uint8_t *out, size_t out_len, int nsym, const uint8_t *map) {
    if (nsym == 1) {
        if (n < out_len) return -1;
        memcpy(out, in, out_len);
        return 0;
    }
    if (nsym == 0) {
        memset(out, map[0], out_len);
        return 0;
    }
    if (nsym == 8) {
        if ((out_len + 7) / 8 > n) return -1;
        size_t i = 0, j = 0;
        for (; i + 8 <= out_len; i += 8) {
            uint8_t c = in[j++];
            for (int k = 0; k < 8; k++) out[i + k] = map[(c >> k) & 1];
        }
        if (i < out_len) {
            uint8_t c = in[j++];
            for (int k = 0; i < out_len; i++, k++) out[i] = map[(c >> k) & 1];
        }
        return 0;
    }
    if (nsym == 4) {
        if ((out_len + 3) / 4 > n) return -1;
        size_t i = 0, j = 0;
        for (; i + 4 <= out_len; i += 4) {
            uint8_t c = in[j++];
            out[i + 0] = map[c & 3];
            out[i + 1] = map[(c >> 2) & 3];
            out[i + 2] = map[(c >> 4) & 3];
            out[i + 3] = map[(c >> 6) & 3];
        }
        if (i < out_len) {
            uint8_t c = in[j++];
            for (int k = 0; i < out_len; i++, k += 2) out[i] = map[(c >> k) & 3];
        }
        return 0;
    }
    if (nsym == 2) {
        if ((out_len + 1) / 2 > n) return -1;
        size_t i = 0, j = 0;
        for (; i + 2 <= out_len; i += 2) {
            uint8_t c = in[j++];
            out[i + 0] = map[c & 15];
            out[i + 1] = map[(c >> 4) & 15];
        }
        if (i < out_len) {
            uint8_t c = in[j++];
            out[i] = map[c & 15];
        }
        return 0;
    }
    return -1;
}

static int rle_encode(const uint8_t *in, size_t n, Buf *meta, Buf *lits) {
    int64_t saved[256] = {0};
    int last = -1;
    for (size_t i = 0; i < n; i++) {
        if ((int)in[i] == last) saved[in[i]]++;
        else { saved[in[i]]--; last = in[i]; }
    }
    uint8_t syms[256];
    int ns = 0;
    for (int i = 0; i < 256; i++) if (saved[i] > 0) syms[ns++] = (uint8_t)i;
    if (ns == 0) return -1;
    if (buf_putc(meta, (uint8_t)(ns & 0xff)) < 0) return -1;
    for (int i = 0; i < ns; i++) if (buf_putc(meta, syms[i]) < 0) return -1;
    uint8_t is_rle[256] = {0};
    for (int i = 0; i < ns; i++) is_rle[syms[i]] = 1;
    for (size_t i = 0; i < n; ) {
        uint8_t b = in[i];
        if (buf_putc(lits, b) < 0) return -1;
        if (is_rle[b]) {
            size_t j = i + 1;
            while (j < n && in[j] == b) j++;
            if (hts_var_put_u32(meta, (uint32_t)(j - i - 1)) < 0) return -1;
            i = j;
        } else {
            i++;
        }
    }
    return 0;
}

static int rle_decode(const uint8_t *lit, size_t lit_len, const uint8_t *meta, size_t meta_len,
                      uint8_t *out, size_t *out_len) {
    if (meta_len < 1) return -1;
    int ns = meta[0] ? meta[0] : 256;
    if (meta_len < (size_t)(1 + ns)) return -1;
    const uint8_t *syms = meta + 1;
    const uint8_t *run = meta + 1 + ns;
    const uint8_t *run_end = meta + meta_len;
    uint8_t is_rle[256] = {0};
    for (int i = 0; i < ns; i++) is_rle[syms[i]] = 1;
    size_t o = 0, cap = *out_len;
    for (size_t i = 0; i < lit_len; i++) {
        uint8_t b = lit[i];
        if (is_rle[b]) {
            uint32_t rlen;
            if (hts_var_get_u32(&run, run_end, &rlen) < 0) return -1;
            if (o + (size_t)rlen + 1 > cap) return -1;
            memset(out + o, b, (size_t)rlen + 1);
            o += (size_t)rlen + 1;
        } else {
            if (o + 1 > cap) return -1;
            out[o++] = b;
        }
    }
    *out_len = o;
    return 0;
}

/* ------------------------------------------------------------------ */
/* rANS Nx16 top-level                                                */
/* ------------------------------------------------------------------ */

static int rans_nx16_decompress_to(const uint8_t *in, size_t n, uint8_t *out, size_t out_cap, size_t *out_len);

static int rans_nx16_decompress_to(const uint8_t *in, size_t n, uint8_t *out, size_t out_cap, size_t *out_len) {
    if (n < 1) return -1;
    const uint8_t *cp = in, *end = in + n;
    uint8_t order_byte = *cp++;
    if (order_byte & X_STRIPE) {
        uint32_t ulen;
        if (hts_var_get_u32(&cp, end, &ulen) < 0) return -1;
        if (cp >= end) return -1;
        unsigned N = *cp++;
        if (N < 1 || N > 256) return -1;
        uint32_t clenN[256], ulenN[256], idxN[256];
        for (unsigned i = 0; i < N; i++) {
            ulenN[i] = ulen / N + ((ulen % N) > i);
            idxN[i] = i ? idxN[i - 1] + ulenN[i - 1] : 0;
            if (hts_var_get_u32(&cp, end, &clenN[i]) < 0) return -1;
        }
        if (ulen > out_cap) return -1;
        uint8_t *outN = (uint8_t *)malloc(ulen ? ulen : 1);
        if (!outN) return -1;
        for (unsigned i = 0; i < N; i++) {
            size_t olen = 0;
            if (clenN[i] > (size_t)(end - cp)) { free(outN); return -1; }
            if (rans_nx16_decompress_to(cp, clenN[i], outN + idxN[i], ulenN[i], &olen) < 0 ||
                olen != ulenN[i]) { free(outN); return -1; }
            cp += clenN[i];
        }
        /* unstripe */
        size_t j = 0;
        while (j + N <= ulen) {
            for (unsigned k = 0; k < N; k++) out[j++] = outN[idxN[k]++];
        }
        for (unsigned k = 0; j < ulen; k++) out[j++] = outN[idxN[k]++];
        free(outN);
        *out_len = ulen;
        return 0;
    }
    int do_pack = order_byte & X_PACK;
    int do_rle = order_byte & X_RLE;
    int do_cat = order_byte & X_CAT;
    int no_size = order_byte & X_NOSZ;
    int do_simd = order_byte & X_32;
    int order = order_byte & 1;
    uint32_t osz;
    if (!no_size) {
        if (hts_var_get_u32(&cp, end, &osz) < 0) return -1;
    } else {
        osz = (uint32_t)out_cap;
    }
    if (osz > out_cap) return -1;
    /* CAT is handled after the optional pack/RLE metadata: it means the
       transformed data stream is stored uncompressed. */
    uint8_t map[256] = {0};
    int npacked_sym = 0;
    size_t packed_size = osz;
    if (do_pack) {
        if (pack_decode_meta(&cp, end, map, &npacked_sym) < 0) return -1;
        uint32_t psz;
        if (hts_var_get_u32(&cp, end, &psz) < 0) return -1;
        packed_size = psz;
    }
    uint8_t *meta = NULL;
    size_t meta_len = 0;
    size_t rle_len = 0;
    if (do_rle) {
        uint32_t u_meta_size, rle_len32;
        if (hts_var_get_u32(&cp, end, &u_meta_size) < 0) return -1;
        if (hts_var_get_u32(&cp, end, &rle_len32) < 0) return -1;
        rle_len = rle_len32;
        if (u_meta_size & 1) {
            meta_len = u_meta_size / 2;
            if ((size_t)(end - cp) < meta_len) return -1;
            meta = (uint8_t *)malloc(meta_len ? meta_len : 1);
            if (!meta) return -1;
            memcpy(meta, cp, meta_len);
            cp += meta_len;
        } else {
            uint32_t c_meta_size;
            if (hts_var_get_u32(&cp, end, &c_meta_size) < 0) return -1;
            meta_len = u_meta_size / 2;
            if ((size_t)(end - cp) < c_meta_size) return -1;
            meta = (uint8_t *)malloc(meta_len ? meta_len : 1);
            if (!meta) return -1;
            int mrc = do_simd ? rans_dec_o0_32x16(cp, c_meta_size, meta, meta_len)
                              : rans_dec_o0_4x16(cp, c_meta_size, meta, meta_len);
            if (mrc < 0) { free(meta); return -1; }
            cp += c_meta_size;
        }
    }
    size_t tmp1_size = do_rle ? rle_len : (do_pack ? packed_size : osz);
    uint8_t *tmp1 = (uint8_t *)malloc(tmp1_size ? tmp1_size : 1);
    if (!tmp1) { free(meta); return -1; }
    if (do_cat) {
        if ((size_t)(end - cp) < tmp1_size) { free(tmp1); free(meta); return -1; }
        memcpy(tmp1, cp, tmp1_size);
        cp += tmp1_size;
    } else if (end - cp > 0) {
        int rc;
        if (do_simd) {
            rc = order ? rans_dec_o1(cp, (size_t)(end - cp), tmp1, tmp1_size, 32)
                       : rans_dec_o0_32x16(cp, (size_t)(end - cp), tmp1, tmp1_size);
        } else {
            rc = order ? rans_dec_o1(cp, (size_t)(end - cp), tmp1, tmp1_size, 4)
                       : rans_dec_o0_4x16(cp, (size_t)(end - cp), tmp1, tmp1_size);
        }
        if (rc < 0) { free(tmp1); free(meta); return -1; }
    } else {
        tmp1_size = 0;
    }
    uint8_t *tmp2 = tmp1;
    size_t tmp2_size = tmp1_size;
    uint8_t *rle_out = NULL;
    if (do_rle) {
        rle_out = (uint8_t *)malloc(osz ? osz : 1);
        if (!rle_out) { free(tmp1); free(meta); return -1; }
        size_t unrle = osz;
        if (rle_decode(tmp1, tmp1_size, meta, meta_len, rle_out, &unrle) < 0) {
            free(rle_out); free(tmp1); free(meta); return -1;
        }
        tmp2 = rle_out;
        tmp2_size = unrle;
    }
    free(meta);
    if (do_pack) {
        if (pack_decode(tmp2, tmp2_size, out, osz, npacked_sym, map) < 0) {
            free(rle_out); free(tmp1); return -1;
        }
        *out_len = osz;
    } else {
        if (tmp2 != out) {
            if (tmp2_size > out_cap) { free(rle_out); free(tmp1); return -1; }
            memcpy(out, tmp2, tmp2_size);
        }
        *out_len = tmp2_size;
    }
    free(rle_out);
    free(tmp1);
    return 0;
}

int rans_nx16_decompress(const uint8_t *in, size_t n, Buf *out) {
    /* First pass: determine uncompressed size from header. */
    if (n < 1) return -1;
    const uint8_t *cp = in, *end = in + n;
    uint8_t ob = *cp++;
    size_t ulen = 0;
    if (ob & X_STRIPE) {
        uint32_t u;
        if (hts_var_get_u32(&cp, end, &u) < 0) return -1;
        ulen = u;
    } else if (ob & X_CAT) {
        uint32_t u;
        if (hts_var_get_u32(&cp, end, &u) < 0) return -1;
        ulen = u;
    } else {
        uint32_t u;
        if (hts_var_get_u32(&cp, end, &u) < 0) return -1;
        ulen = u;
    }
    if (buf_reserve(out, ulen + 1) < 0) return -1;
    size_t got = 0;
    if (rans_nx16_decompress_to(in, n, out->data, ulen, &got) < 0) return -1;
    out->len = got;
    return 0;
}

static int rans_nx16_compress_variant(const uint8_t *in, size_t n, int order, int do_rle, int do_pack, Buf *out) {
    Buf pack_meta, packed, rle_meta, lits, comp;
    buf_init(&pack_meta); buf_init(&packed); buf_init(&rle_meta); buf_init(&lits); buf_init(&comp);
    const uint8_t *data = in;
    size_t data_len = n;
    int rc = -1;
    if (do_pack) {
        if (pack_encode(in, n, &pack_meta, &packed) < 0) goto done;
        data = packed.data;
        data_len = packed.len;
    }
    if (do_rle) {
        if (rle_encode(data, data_len, &rle_meta, &lits) < 0) goto done;
        if (lits.len + rle_meta.len >= (size_t)(0.99 * (double)data_len)) goto done;
        data = lits.data;
        data_len = lits.len;
    }
    if (data_len == 0) goto done;
    if (order && data_len < 8) order = 0;
    if (order) {
        if (rans_enc_o1_4x16(data, data_len, &comp) < 0) goto done;
    } else {
        if (rans_enc_o0_4x16(data, data_len, &comp) < 0) goto done;
    }
    int use_cat = 0;
    if (comp.len >= data_len) use_cat = 1;
    uint8_t flags = (uint8_t)((do_pack ? X_PACK : 0) | (do_rle ? X_RLE : 0) |
                              (order ? 1 : 0) | (use_cat ? X_CAT : 0));
    if (buf_putc(out, flags) < 0) goto done;
    if (hts_var_put_u32(out, (uint32_t)n) < 0) goto done;
    if (do_pack) {
        if (buf_put(out, pack_meta.data, pack_meta.len) < 0) goto done;
        if (hts_var_put_u32(out, (uint32_t)packed.len) < 0) goto done;
    }
    if (do_rle) {
        /* Store RLE metadata uncompressed: u_meta_size*2+1 */
        if (hts_var_put_u32(out, (uint32_t)(rle_meta.len * 2 + 1)) < 0) goto done;
        if (hts_var_put_u32(out, (uint32_t)lits.len) < 0) goto done;
        if (buf_put(out, rle_meta.data, rle_meta.len) < 0) goto done;
    }
    if (use_cat) {
        if (buf_put(out, data, data_len) < 0) goto done;
    } else {
        if (buf_put(out, comp.data, comp.len) < 0) goto done;
    }
    rc = 0;
done:
    buf_free(&pack_meta); buf_free(&packed); buf_free(&rle_meta); buf_free(&lits); buf_free(&comp);
    return rc;
}

int rans_nx16_compress(const uint8_t *in, size_t n, int order, int do_rle, int do_pack, Buf *out) {
    return rans_nx16_compress_variant(in, n, order, do_rle, do_pack, out);
}

/* ------------------------------------------------------------------ */
/* gzip / bzip2 / lzma                                                */
/* ------------------------------------------------------------------ */

static int gzip_compress(const uint8_t *in, size_t n, int level, Buf *out) {
    uint8_t *gz = NULL;
    size_t gz_len = 0;
    if (cram_gzip_compress(in, n, level, &gz, &gz_len) != 0) return -1;
    int rc = buf_put(out, gz, gz_len);
    free(gz);
    return rc;
}

static int gzip_decompress(const uint8_t *in, size_t n, size_t usize, Buf *out) {
    if (buf_reserve(out, usize + 1) < 0) return -1;
    int64_t r = cram_gzip_decompress(in, n, out->data, usize);
    if (r < 0 || (size_t)r != usize) return -1;
    out->len = usize;
    return 0;
}

static int bzip2_decompress(const uint8_t *in, size_t n, size_t usize, Buf *out) {
#if defined(__APPLE__)
    if (buf_reserve(out, usize + 1) < 0) return -1;
    unsigned int dest_len = (unsigned int)usize;
    int rc = BZ2_bzBuffToBuffDecompress((char *)out->data, &dest_len, (char *)in, (unsigned int)n, 0, 0);
    if (rc != BZ_OK || dest_len != usize) return -1;
    out->len = usize;
    return 0;
#else
    (void)in; (void)n; (void)usize; (void)out;
    return -2;
#endif
}

static int lzma_decompress(const uint8_t *in, size_t n, size_t usize, Buf *out) {
#if defined(__APPLE__)
    if (buf_reserve(out, usize + 1) < 0) return -1;
    uint64_t memlimit = UINT64_MAX;
    size_t in_pos = 0, out_pos = 0;
    int rc = lzma_stream_buffer_decode(&memlimit, 0, NULL, in, &in_pos, n, out->data, &out_pos, usize);
    if (rc != 0 || out_pos != usize) return -1;
    out->len = usize;
    return 0;
#else
    (void)in; (void)n; (void)usize; (void)out;
    return -2;
#endif
}

/* ------------------------------------------------------------------ */
/* Public dispatch                                                    */
/* ------------------------------------------------------------------ */

int cram_compress_block(const uint8_t *in, size_t n, int level, int mode, int content_id,
                        Buf *out, int *method_out) {
    out->len = 0;
    if (n == 0) {
        *method_out = CRAM_METHOD_RAW;
        return 0;
    }
    Buf best; buf_init(&best);
    int best_method = CRAM_METHOD_RAW;
    if (buf_put(&best, in, n) < 0) return -1;

    if (mode != 2) {
        Buf gz; buf_init(&gz);
        int lvl = level > 0 ? level : 6;
        if (gzip_compress(in, n, lvl, &gz) == 0 && gz.len < best.len) {
            buf_free(&best);
            best = gz;
            best_method = CRAM_METHOD_GZIP;
        } else {
            buf_free(&gz);
        }
    }
    if (mode != 1) {
        /* Try rANS Nx16 variants, pruned per CRAM data series. */
        int has_pack = 0;
        size_t runs = 0;
        {
            uint8_t seen[256] = {0};
            int ns = 0;
            for (size_t i = 0; i < n; i++) {
                if (!seen[in[i]]) { seen[in[i]] = 1; ns++; }
                if (i && in[i] == in[i - 1]) runs++;
            }
            has_pack = ns <= 16;
        }
        int try_order[2] = {0, 1};
        int try_rle[2] = {0, 1};
        int try_pack[2] = {0, has_pack ? 1 : 0};
        int no = 2, nr = 2, np = has_pack ? 2 : 1;
        if (n >= 4096) {
            switch (content_id) {
            case 22: /* QS */ no = 1; try_order[0] = 1; nr = (runs * 2 >= n) ? 2 : 1; np = 1; break;
            case 13: /* FP */ no = 1; try_order[0] = 0; nr = 2; np = 1; break;
            case 24: /* SC */ no = 1; try_order[0] = 1; nr = 2; np = has_pack ? 2 : 1; break;
            case 15: /* IN */ no = 1; try_order[0] = 1; nr = 2; np = has_pack ? 2 : 1; break;
            default: break;
            }
        }
        for (int oi = 0; oi < no; oi++) {
            int order = try_order[oi];
            for (int ri = 0; ri < nr; ri++) {
                int rle = try_rle[ri];
                for (int pi = 0; pi < np; pi++) {
                    int pack = try_pack[pi];
                    if (pack && n < 2) continue;
                    Buf cand; buf_init(&cand);
                    if (rans_nx16_compress_variant(in, n, order, rle, pack, &cand) == 0 &&
                        cand.len < best.len) {
                        buf_free(&best);
                        best = cand;
                        best_method = CRAM_METHOD_RANS_Nx16;
                    } else {
                        buf_free(&cand);
                    }
                }
            }
        }
    }
    *out = best;
    *method_out = best_method;
    return 0;
}

int cram_decompress_block(int method, const uint8_t *in, size_t n, size_t usize, Buf *out) {
    out->len = 0;
    switch (method) {
    case CRAM_METHOD_RAW:
        if (buf_reserve(out, usize + 1) < 0) return -1;
        if (n < usize) return -1;
        memcpy(out->data, in, usize);
        out->len = usize;
        return 0;
    case CRAM_METHOD_GZIP:
        return gzip_decompress(in, n, usize, out);
    case CRAM_METHOD_BZIP2:
        return bzip2_decompress(in, n, usize, out);
    case CRAM_METHOD_LZMA:
        return lzma_decompress(in, n, usize, out);
    case CRAM_METHOD_RANS_Nx16:
        return rans_nx16_decompress(in, n, out);
    case CRAM_METHOD_RANS4x8:
        return -2;
    case CRAM_METHOD_ARITH:
        return -2;
    case CRAM_METHOD_FQZCOMP:
        return -2;
    case CRAM_METHOD_TOK3:
        return tok3_decompress(in, n, out);
    default:
        return -2;
    }
}

/* Placeholders for codecs not yet implemented. */
int rans4x8_decompress(const uint8_t *in, size_t n, Buf *out) { (void)in; (void)n; (void)out; return -1; }
int arith_decompress(const uint8_t *in, size_t n, Buf *out) { (void)in; (void)n; (void)out; return -1; }
int fqzcomp_decompress(const uint8_t *in, size_t n, Buf *out) { (void)in; (void)n; (void)out; return -1; }
