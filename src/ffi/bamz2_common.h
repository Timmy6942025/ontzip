// BAMZ v2 common: buffers, varints, zstd, range coders, model, features
#ifndef BAMZ2_COMMON_H
#define BAMZ2_COMMON_H
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <zstd.h>
#ifdef __ARM_NEON
#include <arm_neon.h>
#endif
#if defined(__aarch64__)
#include <arm_sme.h>
#endif
#if defined(__APPLE__)
#include <sys/sysctl.h>
#elif defined(__linux__)
#include <sys/auxv.h>
#ifndef HWCAP2_SME
#define HWCAP2_SME (1UL << 23)
#endif
#endif

typedef struct { uint8_t *p; size_t len, cap; int fixed; } Buf;
static inline void buf_init(Buf *b, size_t cap) { size_t c = cap ? cap : 16; b->p = (uint8_t*)malloc(c); if (!b->p) c = 0; b->len = 0; b->cap = c; b->fixed = 0; }
static inline void buf_free(Buf *b) { free(b->p); b->p = NULL; b->len = b->cap = 0; b->fixed = 0; }
static inline void buf_reserve(Buf *b, size_t need) {
    if (b->fixed) { if (b->len > b->cap || need > b->cap - b->len) b->len = b->cap + 1; return; }
    if (need > b->cap - b->len) {
        size_t want = b->len + need;
        size_t nc = b->cap ? b->cap * 2 : 16;
        while (nc < want) { if (nc > ((size_t)-1) / 2) { nc = want; break; } nc *= 2; }
        uint8_t *np = (uint8_t*)realloc(b->p, nc);
        if (!np) { free(b->p); b->p = NULL; b->len = 0; b->cap = 0; return; }
        b->p = np; b->cap = nc;
    }
}
static inline void buf_put(Buf *b, uint8_t v) { buf_reserve(b, 1); if (b->len >= b->cap) { b->len = b->cap + 1; return; } b->p[b->len++] = v; }
static inline void buf_putn(Buf *b, const void *src, size_t n) { if (!n) return; buf_reserve(b, n); if (b->len > b->cap || n > b->cap - b->len) { b->len = b->cap + 1; return; } memcpy(b->p + b->len, src, n); b->len += n; }
static inline void buf_put_u16(Buf *b, uint16_t v) { buf_put(b, v & 255); buf_put(b, v >> 8); }
static inline void buf_put_u32(Buf *b, uint32_t v) { buf_put(b, v & 255); buf_put(b, (v >> 8) & 255); buf_put(b, (v >> 16) & 255); buf_put(b, (v >> 24) & 255); }
static inline void buf_put_u64(Buf *b, uint64_t v) { buf_put_u32(b, (uint32_t)v); buf_put_u32(b, (uint32_t)(v >> 32)); }
static inline void buf_put_varint(Buf *b, uint64_t v) { while (v >= 128) { buf_put(b, (uint8_t)((v & 127) | 128)); v >>= 7; } buf_put(b, (uint8_t)v); }
static inline uint64_t zigzag64(int64_t v) { return ((uint64_t)v << 1) ^ (uint64_t)(v >> 63); }
static inline int64_t unzigzag64(uint64_t u) { return (int64_t)((u >> 1) ^ (~(u & 1) + 1)); }
static inline uint32_t rd_u16(const uint8_t *d, size_t at) { return d[at] | (d[at+1] << 8); }
static inline uint32_t rd_u32(const uint8_t *d, size_t at) { return d[at] | (d[at+1] << 8) | (d[at+2] << 16) | ((uint32_t)d[at+3] << 24); }
static inline uint64_t rd_u64(const uint8_t *d, size_t at) { return (uint64_t)rd_u32(d, at) | ((uint64_t)rd_u32(d, at + 4) << 32); }
static inline int32_t rd_i32(const uint8_t *d, size_t at) { return (int32_t)rd_u32(d, at); }

typedef struct { const uint8_t *d; size_t len, pos; int err; } Rd;
static inline uint64_t rd_varint(Rd *r) {
    uint64_t v = 0; int sh = 0;
    while (r->pos < r->len) {
        uint8_t b = r->d[r->pos++];
        v |= (uint64_t)(b & 127) << sh;
        if (!(b & 128)) return v;
        sh += 7; if (sh > 63) { r->err = 1; return 0; }
    }
    r->err = 1; return 0;
}

// zstd helpers
static inline int zstd_comp(const uint8_t *src, size_t n, Buf *out, int level) {
    size_t bound = ZSTD_compressBound(n);
    out->len = 0; buf_reserve(out, bound);
    size_t r = ZSTD_compress(out->p, out->cap, src, n, level);
    if (ZSTD_isError(r)) return -1;
    out->len = r; return 0;
}
static inline int zstd_decomp(const uint8_t *src, size_t n, uint8_t *dst, size_t raw_len) {
    size_t r = ZSTD_decompress(dst, raw_len, src, n);
    if (ZSTD_isError(r) || r != raw_len) return -1;
    return 0;
}

// ---------- binary adaptive range coder (same as v1 rans.blood) ----------
typedef struct { uint64_t low; uint32_t range; uint8_t cache; uint64_t cache_size; Buf *out; } BEnc;
static inline void benc_init(BEnc *e, Buf *out) { e->low = 0; e->range = 0xFFFFFFFFu; e->cache = 0; e->cache_size = 1; e->out = out; }
static inline void benc_shift(BEnc *e) {
    if ((e->low & 0xFFFFFFFFu) < 0xFF000000u || (e->low >> 32) != 0) {
        uint8_t carry = (uint8_t)(e->low >> 32);
        uint8_t temp = e->cache;
        do { buf_put(e->out, (uint8_t)(temp + carry)); temp = 0xFF; e->cache_size--; } while (e->cache_size != 0);
        e->cache = (uint8_t)((e->low >> 24) & 0xFF);
    }
    e->cache_size++;
    e->low = (e->low & 0x00FFFFFFu) << 8;
}
static inline void benc_bit(BEnc *e, uint32_t prob, uint8_t bit) {
    uint32_t bound = (e->range >> 12) * prob;
    if (bit == 0) e->range = bound; else { e->low += bound; e->range -= bound; }
    while (e->range < 0x01000000u) { e->range <<= 8; benc_shift(e); }
}
static inline void benc_raw_bits(BEnc *e, uint64_t value, int nbits) {
    for (int i = nbits - 1; i >= 0; i--) benc_bit(e, 2048, (uint8_t)((value >> i) & 1));
}
static inline void benc_finish(BEnc *e) { for (int i = 0; i < 5; i++) benc_shift(e); }

typedef struct { uint32_t code, range; const uint8_t *src; size_t len, pos; int over; } BDec;
static inline uint8_t bdec_next(BDec *d) { if (d->pos < d->len) return d->src[d->pos++]; d->over = 1; return 0; }
static inline void bdec_init(BDec *d, const uint8_t *src, size_t len) {
    d->code = 0; d->range = 0xFFFFFFFFu; d->src = src; d->len = len; d->pos = 0; d->over = 0;
    for (int i = 0; i < 5; i++) d->code = (d->code << 8) | bdec_next(d);
}
static inline uint8_t bdec_bit(BDec *d, uint32_t prob) {
    uint32_t bound = (d->range >> 12) * prob;
    uint8_t bit = 0;
    if (d->code < bound) d->range = bound; else { d->code -= bound; d->range -= bound; bit = 1; }
    while (d->range < 0x01000000u) { d->range <<= 8; d->code = (d->code << 8) | bdec_next(d); }
    return bit;
}
static inline uint64_t bdec_raw_bits(BDec *d, int nbits) {
    uint64_t v = 0; for (int i = 0; i < nbits; i++) v = (v << 1) | bdec_bit(d, 2048); return v;
}

// adaptive count model: counts[idx] = n0 | (n1<<16), limit 4096
static inline uint32_t model_prob(const uint32_t *counts, uint64_t idx, const uint32_t *recip) {
    uint32_t c = counts[idx]; uint32_t n0 = c & 0xFFFF, n1 = c >> 16; uint32_t n = n0 + n1;
    uint32_t p1 = (uint32_t)((((uint64_t)(2 * n1 + 1) * recip[n]) >> 12));
    uint32_t p0 = 4096 - p1;
    if (p0 < 1) return 1; if (p0 > 4095) return 4095; return p0;
}
static inline void model_update(uint32_t *counts, uint64_t idx, uint8_t bit, uint32_t limit) {
    uint32_t c = counts[idx]; uint32_t n0 = c & 0xFFFF, n1 = c >> 16;
    uint32_t a = bit == 0 ? n0 + 1 : n0, b = bit == 1 ? n1 + 1 : n1;
    if (a + b >= limit) counts[idx] = ((a + 1) >> 1) | (((b + 1) >> 1) << 16);
    else counts[idx] = a | (b << 16);
}
static inline void benc_tree(BEnc *e, uint32_t *counts, uint64_t base, int nbits, uint32_t sym, const uint32_t *recip, uint32_t limit) {
    uint64_t m = 1;
    for (int i = nbits - 1; i >= 0; i--) {
        uint8_t bit = (sym >> i) & 1; uint64_t idx = base + m;
        uint32_t p = model_prob(counts, idx, recip); benc_bit(e, p, bit); model_update(counts, idx, bit, limit);
        m = (m << 1) | bit;
    }
}
static inline uint32_t bdec_tree(BDec *d, uint32_t *counts, uint64_t base, int nbits, const uint32_t *recip, uint32_t limit) {
    uint64_t m = 1;
    for (int i = 0; i < nbits; i++) {
        uint64_t idx = base + m; uint32_t p = model_prob(counts, idx, recip); uint8_t bit = bdec_bit(d, p);
        model_update(counts, idx, bit, limit); m = (m << 1) | bit;
    }
    return (uint32_t)(m - (1u << nbits));
}

// ---------- frequency range coder (R3 rc.h) ----------
typedef struct { uint64_t low; uint32_t range; uint8_t cache; uint64_t cache_size; Buf *out; } FEnc;
static inline void fenc_init(FEnc *e, Buf *out) { e->low = 0; e->range = 0xFFFFFFFFu; e->cache = 0; e->cache_size = 1; e->out = out; }
static inline void fenc_shift(FEnc *e) {
    if (e->low < 0xFF000000ULL || e->low > 0xFFFFFFFFULL) {
        uint8_t temp = e->cache;
        do { buf_put(e->out, (uint8_t)(temp + (e->low >> 32))); temp = 0xFF; e->cache_size--; } while (e->cache_size != 0);
        e->cache = (uint8_t)((e->low >> 24) & 0xFF);
    }
    e->cache_size++;
    e->low = (e->low << 8) & 0xFFFFFFFFULL;
}
static inline void fenc_freq(FEnc *e, uint32_t cum, uint32_t freq, uint32_t total) {
    uint32_t r = e->range / total;
    e->low += (uint64_t)r * cum;
    e->range = r * freq;
    while (e->range < 0x01000000u) { e->range <<= 8; fenc_shift(e); }
}
static inline void fenc_finish(FEnc *e) { for (int i = 0; i < 5; i++) fenc_shift(e); }

typedef struct { uint32_t code, range; const uint8_t *src; size_t len, pos; uint64_t over; } FDec;
static inline uint32_t fdec_next(FDec *d) { if (d->pos < d->len) return d->src[d->pos++]; d->over++; return 0; }
static inline void fdec_init(FDec *d, const uint8_t *src, size_t len) {
    d->code = 0; d->range = 0xFFFFFFFFu; d->src = src; d->len = len; d->pos = 0; d->over = 0;
    for (int i = 0; i < 5; i++) d->code = (d->code << 8) | fdec_next(d);
}
static inline uint32_t fdec_freq(FDec *d, uint32_t total, const uint32_t *cum, const uint32_t *freq, int n) {
    uint32_t r = d->range / total;
    uint32_t v = d->code / r;
    int lo = 0, hi = n - 1;
    while (lo < hi) { int mid = (lo + hi + 1) >> 1; if (cum[mid] <= v) lo = mid; else hi = mid - 1; }
    int s = lo;
    d->code -= r * cum[s];
    d->range = r * freq[s];
    while (d->range < 0x01000000u) { d->range <<= 8; d->code = (d->code << 8) | fdec_next(d); }
    return (uint32_t)s;
}

// ---------- neural model (BAMQ) ----------
#define BAMQ_NFEAT 111
#define BAMQ_NFEAT_MAX 128
#define BAMQ_NOUT 91
typedef struct {
    int nfeat, D, H1, H2, nout, Dpad, H1pad, H2pad;
    int card[BAMQ_NFEAT_MAX], dim[BAMQ_NFEAT_MAX];
    float *E_scale; int8_t *E_buf; size_t E_off[BAMQ_NFEAT_MAX];
    float s_h1, s_h2;
    int8_t *W0; float *s_W0, *b0;
    int8_t *W1; float *s_W1, *b1;
    int8_t *Wout; float *s_Wout, *bout;
    float *gmean5, *gmean7, *gm3, *gmbh;
    int g5len, g7len, gm3len, gmbhlen;
    uint32_t exp_table[4096];
    int8_t *W0_sme, *W1_sme, *Wout_sme;
    int sme_ok;
} Model;

static int bamz2_has_sme(void) {
    static int cached = -1;
    if (cached >= 0) return cached;
    int v = 0;
#if defined(__aarch64__) && defined(__APPLE__)
    int val = 0; size_t len = sizeof(val);
    if (sysctlbyname("hw.optional.arm.FEAT_SME", &val, &len, NULL, 0) == 0 && val != 0) v = 1;
#elif defined(__aarch64__) && defined(__linux__)
    unsigned long hw = getauxval(AT_HWCAP2);
#ifdef HWCAP2_SME
    if (hw & HWCAP2_SME) v = 1;
#endif
#endif
    cached = v;
    return v;
}

static void repack_sme(const int8_t *W, int H, int K, int8_t *out) {
    int R = (H + 15) / 16;
    int KB = K / 4;
    for (int rb = 0; rb < R; rb++) {
        for (int kb = 0; kb < KB; kb++) {
            int8_t *dst = out + ((size_t)rb * KB + kb) * 64;
            for (int i = 0; i < 16; i++) {
                int row = rb * 16 + i;
                if (row < H) memcpy(dst + i * 4, W + (size_t)row * K + kb * 4, 4);
                else memset(dst + i * 4, 0, 4);
            }
        }
    }
}

static inline int mr_read(const uint8_t **p, size_t *left, void *dst, size_t n) {
    if (*left < n) return 0; memcpy(dst, *p, n); *p += n; *left -= n; return 1;
}
static int model_load(Model *m, const uint8_t *buf, size_t len) {
    memset(m, 0, sizeof(*m));
    const uint8_t *p = buf; size_t left = len;
    char magic[4];
    if (!mr_read(&p, &left, magic, 4) || memcmp(magic, "BAMQ", 4) != 0) return 0;
    uint32_t hdr[5];
    if (!mr_read(&p, &left, hdr, 20)) return 0;
    m->nfeat = hdr[0]; m->D = hdr[1]; m->H1 = hdr[2]; m->H2 = hdr[3]; m->nout = hdr[4];
    if (m->nfeat > BAMQ_NFEAT_MAX || m->nout != BAMQ_NOUT) return 0;
    m->Dpad = (m->D + 15) & ~15; m->H1pad = (m->H1 + 15) & ~15; m->H2pad = (m->H2 + 15) & ~15;
    m->E_scale = (float*)malloc(sizeof(float) * m->nfeat);
    size_t total = 0;
    for (int i = 0; i < m->nfeat; i++) {
        uint32_t cd[2]; float sc;
        if (!mr_read(&p, &left, cd, 8) || !mr_read(&p, &left, &sc, 4)) return 0;
        m->card[i] = cd[0]; m->dim[i] = cd[1]; m->E_scale[i] = sc;
        m->E_off[i] = total; total += (size_t)cd[0] * cd[1];
    }
    m->E_buf = (int8_t*)malloc((total ? total : 1) + 16);
    if (!mr_read(&p, &left, m->E_buf, total)) return 0;
    if (!mr_read(&p, &left, &m->s_h1, 4) || !mr_read(&p, &left, &m->s_h2, 4)) return 0;
    uint32_t lh[2];
    if (!mr_read(&p, &left, lh, 8) || (int)lh[0] != m->H1 || (int)lh[1] != m->Dpad) return 0;
    m->W0 = (int8_t*)malloc((size_t)m->H1 * m->Dpad);
    m->s_W0 = (float*)calloc((size_t)m->H1pad + 16, 4); m->b0 = (float*)calloc((size_t)m->H1pad + 16, 4);
    if (!mr_read(&p, &left, m->W0, (size_t)m->H1 * m->Dpad) || !mr_read(&p, &left, m->s_W0, 4 * m->H1) || !mr_read(&p, &left, m->b0, 4 * m->H1)) return 0;
    if (m->H2 > 0) {
        if (!mr_read(&p, &left, lh, 8) || (int)lh[0] != m->H2 || (int)lh[1] != m->H1pad) return 0;
        m->W1 = (int8_t*)malloc((size_t)m->H2 * m->H1pad);
        m->s_W1 = (float*)calloc((size_t)m->H2pad + 16, 4); m->b1 = (float*)calloc((size_t)m->H2pad + 16, 4);
        if (!mr_read(&p, &left, m->W1, (size_t)m->H2 * m->H1pad) || !mr_read(&p, &left, m->s_W1, 4 * m->H2) || !mr_read(&p, &left, m->b1, 4 * m->H2)) return 0;
    }
    if (!mr_read(&p, &left, lh, 8)) return 0;
    int hlastpad = m->H2 > 0 ? m->H2pad : m->H1pad;
    if ((int)lh[0] != m->nout || (int)lh[1] != hlastpad) return 0;
    m->Wout = (int8_t*)malloc((size_t)m->nout * hlastpad);
    m->s_Wout = (float*)calloc((size_t)m->nout + 16, 4); m->bout = (float*)calloc((size_t)m->nout + 16, 4);
    if (!mr_read(&p, &left, m->Wout, (size_t)m->nout * hlastpad) || !mr_read(&p, &left, m->s_Wout, 4 * m->nout) || !mr_read(&p, &left, m->bout, 4 * m->nout)) return 0;
    uint32_t gl;
    if (!mr_read(&p, &left, &gl, 4)) return 0; m->g5len = gl; m->gmean5 = (float*)malloc(4 * gl); if (!mr_read(&p, &left, m->gmean5, 4 * gl)) return 0;
    if (!mr_read(&p, &left, &gl, 4)) return 0; m->g7len = gl; m->gmean7 = (float*)malloc(4 * gl); if (!mr_read(&p, &left, m->gmean7, 4 * gl)) return 0;
    if (!mr_read(&p, &left, &gl, 4)) return 0; m->gm3len = gl; m->gm3 = (float*)malloc(4 * gl); if (!mr_read(&p, &left, m->gm3, 4 * gl)) return 0;
    if (!mr_read(&p, &left, &gl, 4)) return 0; m->gmbhlen = gl; m->gmbh = (float*)malloc(4 * gl); if (!mr_read(&p, &left, m->gmbh, 4 * gl)) return 0;
    for (int d = 0; d < 4096; d++) { double v = exp(-(double)d / 256.0) * 65536.0; m->exp_table[d] = (uint32_t)(v + 0.5); }
    m->W0_sme = NULL; m->W1_sme = NULL; m->Wout_sme = NULL; m->sme_ok = 0;
    if (bamz2_has_sme()) {
        int wout_rows = (m->nout + 15) & ~15;
        m->W0_sme = (int8_t*)malloc((size_t)m->H1pad * m->Dpad);
        m->W1_sme = (int8_t*)malloc((size_t)m->H2pad * m->H1pad);
        m->Wout_sme = (int8_t*)malloc((size_t)wout_rows * hlastpad);
        if (m->W0_sme && m->W1_sme && m->Wout_sme) {
            repack_sme(m->W0, m->H1, m->Dpad, m->W0_sme);
            repack_sme(m->W1, m->H2, m->H1pad, m->W1_sme);
            repack_sme(m->Wout, m->nout, hlastpad, m->Wout_sme);
            m->sme_ok = 1;
        } else {
            free(m->W0_sme); free(m->W1_sme); free(m->Wout_sme);
            m->W0_sme = NULL; m->W1_sme = NULL; m->Wout_sme = NULL;
        }
    }
    return 1;
}
static void model_free(Model *m) {
    free(m->E_scale); free(m->E_buf); free(m->W0); free(m->s_W0); free(m->b0);
    free(m->W1); free(m->s_W1); free(m->b1); free(m->Wout); free(m->s_Wout); free(m->bout);
    free(m->gmean5); free(m->gmean7); free(m->gm3); free(m->gmbh);
    free(m->W0_sme); free(m->W1_sme); free(m->Wout_sme);
}

static inline int32_t dot_i8(const int8_t *a, const int8_t *b, int n) {
    int32_t acc = 0;
#ifdef __ARM_NEON
    int32x4_t s0 = vdupq_n_s32(0), s1 = vdupq_n_s32(0);
    int i = 0;
    for (; i + 32 <= n; i += 32) {
        s0 = vdotq_s32(s0, vld1q_s8(a + i), vld1q_s8(b + i));
        s1 = vdotq_s32(s1, vld1q_s8(a + i + 16), vld1q_s8(b + i + 16));
    }
    for (; i + 16 <= n; i += 16) s0 = vdotq_s32(s0, vld1q_s8(a + i), vld1q_s8(b + i));
    acc = vaddvq_s32(vaddq_s32(s0, s1));
    for (; i < n; i++) acc += (int32_t)a[i] * (int32_t)b[i];
#else
    for (int i = 0; i < n; i++) acc += (int32_t)a[i] * (int32_t)b[i];
#endif
    return acc;
}

typedef struct { int8_t *xbuf, *h1buf, *h2buf; float logits[BAMQ_NOUT]; uint32_t freq[BAMQ_NOUT], cum[BAMQ_NOUT]; } QWork;
static void qwork_init(QWork *w, const Model *m) {
    w->xbuf = (int8_t*)malloc(m->Dpad + 16); w->h1buf = (int8_t*)malloc(m->H1pad); w->h2buf = (int8_t*)malloc(m->H2pad > 0 ? m->H2pad : 16);
}
static void qwork_free(QWork *w) { free(w->xbuf); free(w->h1buf); free(w->h2buf); }

#ifdef __ARM_NEON
static inline void gemm_relu_8(const int8_t *W, int rows, int cols, const int8_t *x, const float *sW, const float *b, float inv_h, int8_t *out) {
    float32x4_t zero = vdupq_n_f32(0.0f), half = vdupq_n_f32(0.5f), invv = vdupq_n_f32(inv_h);
    int32x4_t v127 = vdupq_n_s32(127);
    int j = 0;
    for (; j + 8 <= rows; j += 8) {
        const int8_t *w0 = W + (size_t)j * cols, *w1 = w0 + cols, *w2 = w1 + cols, *w3 = w2 + cols;
        const int8_t *w4 = w3 + cols, *w5 = w4 + cols, *w6 = w5 + cols, *w7 = w6 + cols;
        int32x4_t a0 = vdupq_n_s32(0), a1 = vdupq_n_s32(0), a2 = vdupq_n_s32(0), a3 = vdupq_n_s32(0);
        int32x4_t a4 = vdupq_n_s32(0), a5 = vdupq_n_s32(0), a6 = vdupq_n_s32(0), a7 = vdupq_n_s32(0);
        for (int i = 0; i < cols; i += 16) {
            int8x16_t xv = vld1q_s8(x + i);
            a0 = vdotq_s32(a0, vld1q_s8(w0 + i), xv);
            a1 = vdotq_s32(a1, vld1q_s8(w1 + i), xv);
            a2 = vdotq_s32(a2, vld1q_s8(w2 + i), xv);
            a3 = vdotq_s32(a3, vld1q_s8(w3 + i), xv);
            a4 = vdotq_s32(a4, vld1q_s8(w4 + i), xv);
            a5 = vdotq_s32(a5, vld1q_s8(w5 + i), xv);
            a6 = vdotq_s32(a6, vld1q_s8(w6 + i), xv);
            a7 = vdotq_s32(a7, vld1q_s8(w7 + i), xv);
        }
        float32x4_t acc0 = (float32x4_t){ (float)vaddvq_s32(a0), (float)vaddvq_s32(a1), (float)vaddvq_s32(a2), (float)vaddvq_s32(a3) };
        float32x4_t acc1 = (float32x4_t){ (float)vaddvq_s32(a4), (float)vaddvq_s32(a5), (float)vaddvq_s32(a6), (float)vaddvq_s32(a7) };
        float32x4_t z0 = vmaxq_f32(vfmaq_f32(vld1q_f32(b + j), acc0, vld1q_f32(sW + j)), zero);
        float32x4_t z1 = vmaxq_f32(vfmaq_f32(vld1q_f32(b + j + 4), acc1, vld1q_f32(sW + j + 4)), zero);
        int32x4_t q0 = vminq_s32(vcvtq_s32_f32(vaddq_f32(vmulq_f32(z0, invv), half)), v127);
        int32x4_t q1 = vminq_s32(vcvtq_s32_f32(vaddq_f32(vmulq_f32(z1, invv), half)), v127);
        int16x4_t h0 = vmovn_s32(q0), h1 = vmovn_s32(q1);
        int8x8_t q8 = vmovn_s16(vcombine_s16(h0, h1));
        vst1_s8(out + j, q8);
    }
    for (; j < rows; j++) {
        int32_t acc = dot_i8(W + (size_t)j * cols, x, cols);
        float z = (float)acc * sW[j] + b[j]; if (z < 0) z = 0;
        int v = (int)(z * inv_h + 0.5f); if (v > 127) v = 127; out[j] = (int8_t)v;
    }
}
static inline void gemm_out_8(const int8_t *W, int rows, int cols, const int8_t *x, const float *sW, const float *b, float *out) {
    int j = 0;
    for (; j + 8 <= rows; j += 8) {
        const int8_t *w0 = W + (size_t)j * cols, *w1 = w0 + cols, *w2 = w1 + cols, *w3 = w2 + cols;
        const int8_t *w4 = w3 + cols, *w5 = w4 + cols, *w6 = w5 + cols, *w7 = w6 + cols;
        int32x4_t a0 = vdupq_n_s32(0), a1 = vdupq_n_s32(0), a2 = vdupq_n_s32(0), a3 = vdupq_n_s32(0);
        int32x4_t a4 = vdupq_n_s32(0), a5 = vdupq_n_s32(0), a6 = vdupq_n_s32(0), a7 = vdupq_n_s32(0);
        for (int i = 0; i < cols; i += 16) {
            int8x16_t xv = vld1q_s8(x + i);
            a0 = vdotq_s32(a0, vld1q_s8(w0 + i), xv);
            a1 = vdotq_s32(a1, vld1q_s8(w1 + i), xv);
            a2 = vdotq_s32(a2, vld1q_s8(w2 + i), xv);
            a3 = vdotq_s32(a3, vld1q_s8(w3 + i), xv);
            a4 = vdotq_s32(a4, vld1q_s8(w4 + i), xv);
            a5 = vdotq_s32(a5, vld1q_s8(w5 + i), xv);
            a6 = vdotq_s32(a6, vld1q_s8(w6 + i), xv);
            a7 = vdotq_s32(a7, vld1q_s8(w7 + i), xv);
        }
        float32x4_t acc0 = (float32x4_t){ (float)vaddvq_s32(a0), (float)vaddvq_s32(a1), (float)vaddvq_s32(a2), (float)vaddvq_s32(a3) };
        float32x4_t acc1 = (float32x4_t){ (float)vaddvq_s32(a4), (float)vaddvq_s32(a5), (float)vaddvq_s32(a6), (float)vaddvq_s32(a7) };
        float32x4_t z0 = vfmaq_f32(vld1q_f32(b + j), acc0, vld1q_f32(sW + j));
        float32x4_t z1 = vfmaq_f32(vld1q_f32(b + j + 4), acc1, vld1q_f32(sW + j + 4));
        vst1q_f32(out + j, z0); vst1q_f32(out + j + 4, z1);
    }
    for (; j < rows; j++) {
        int32_t acc = dot_i8(W + (size_t)j * cols, x, cols);
        out[j] = (float)acc * sW[j] + b[j];
    }
}
#endif
static inline void model_forward(const Model *m, const uint16_t *fv, float *logits, QWork *w) {
    int8_t *x = w->xbuf;
    for (int f = 0; f < m->nfeat; f++) {
        const int8_t *src = m->E_buf + m->E_off[f] + (size_t)fv[f] * m->dim[f];
        uint64_t v; memcpy(&v, src, 8); memcpy(x, &v, 8);
        x += m->dim[f];
    }
    int off = (int)(x - w->xbuf);
    for (int i = off; i < m->Dpad; i++) w->xbuf[i] = 0;
    float inv_h1 = 1.0f / m->s_h1;
#ifdef __ARM_NEON
    gemm_relu_8(m->W0, m->H1, m->Dpad, w->xbuf, m->s_W0, m->b0, inv_h1, w->h1buf);
#else
    for (int j = 0; j < m->H1; j++) {
        int32_t acc = dot_i8(m->W0 + (size_t)j * m->Dpad, w->xbuf, m->Dpad);
        float z = (float)acc * m->s_W0[j] + m->b0[j];
        if (z < 0) z = 0;
        int v = (int)(z * inv_h1 + 0.5f); if (v > 127) v = 127;
        w->h1buf[j] = (int8_t)v;
    }
#endif
    for (int j = m->H1; j < m->H1pad; j++) w->h1buf[j] = 0;
    const int8_t *hlast = w->h1buf; int hlastpad = m->H1pad;
    if (m->H2 > 0) {
        float inv_h2 = 1.0f / m->s_h2;
#ifdef __ARM_NEON
        gemm_relu_8(m->W1, m->H2, m->H1pad, w->h1buf, m->s_W1, m->b1, inv_h2, w->h2buf);
#else
        for (int j = 0; j < m->H2; j++) {
            int32_t acc = dot_i8(m->W1 + (size_t)j * m->H1pad, w->h1buf, m->H1pad);
            float z = (float)acc * m->s_W1[j] + m->b1[j];
            if (z < 0) z = 0;
            int v = (int)(z * inv_h2 + 0.5f); if (v > 127) v = 127;
            w->h2buf[j] = (int8_t)v;
        }
#endif
        for (int j = m->H2; j < m->H2pad; j++) w->h2buf[j] = 0;
        hlast = w->h2buf; hlastpad = m->H2pad;
    }
#ifdef __ARM_NEON
    gemm_out_8(m->Wout, m->nout, hlastpad, hlast, m->s_Wout, m->bout, logits);
#else
    for (int k = 0; k < m->nout; k++) {
        int32_t acc = dot_i8(m->Wout + (size_t)k * hlastpad, hlast, hlastpad);
        logits[k] = (float)acc * m->s_Wout[k] + m->bout[k];
    }
#endif
}
static inline void logits_to_freq(const Model *m, const float *logits, uint32_t *freq, uint32_t *cum) {
    int n = m->nout;
    float mx = logits[0]; for (int k = 1; k < n; k++) if (logits[k] > mx) mx = logits[k];
    uint64_t W = 0; uint32_t w[BAMQ_NOUT];
    for (int k = 0; k < n; k++) {
        float d = (mx - logits[k]) * 256.0f; int di = (int)d; if (di < 0) di = 0; if (di > 4095) di = 4095;
        w[k] = m->exp_table[di]; if (w[k] == 0) w[k] = 1; W += w[k];
    }
    uint64_t invW = (1ULL << 32) / W;
    uint32_t sum = 0; int kmax = 0; uint32_t fmax = 0;
    for (int k = 0; k < n; k++) {
        uint32_t f = (uint32_t)(((uint64_t)w[k] * invW) >> 16);
        if (f < 1) f = 1;
        freq[k] = f; sum += f; if (f > fmax) { fmax = f; kmax = k; }
    }
    if (sum < 65536) freq[kmax] += 65536 - sum;
    else if (sum > 65536) {
        uint32_t excess = sum - 65536;
        if (freq[kmax] > excess + 1) freq[kmax] -= excess;
        else {
            for (int k = 0; k < n && excess > 0; k++) if (k != kmax && freq[k] > 1) {
                uint32_t d = freq[k] - 1; if (d > excess) d = excess; freq[k] -= d; excess -= d;
            }
        }
    }
    uint32_t c = 0; for (int k = 0; k < n; k++) { cum[k] = c; c += freq[k]; }
}

#if defined(__aarch64__)
__attribute__((target("sme"))) __arm_new("za") __attribute__((noinline))
static void sme_gemm_relu_stream(const int8_t *Wp, const int8_t *B, int H, int K, int C,
                                 const float *sW, const float *b, float inv_h, int8_t *out, int out_stride) __arm_streaming {
    svbool_t pg8 = svptrue_b8();
    svbool_t pg32 = svptrue_b32();
    svbool_t pg16 = svptrue_pat_b8(SV_VL16);
    int R = (H + 15) / 16, KB = K / 4;
    svfloat32_t zero = svdup_f32(0.0f), half = svdup_f32(0.5f), invv = svdup_f32(inv_h);
    svint32_t v127 = svdup_s32(127);
    for (int rb4 = 0; rb4 < R; rb4 += 4) {
        svzero_za();
        int nrb = (R - rb4 < 4) ? (R - rb4) : 4;
        if (nrb == 4) {
            const int8_t *p0 = Wp + (size_t)(rb4 + 0) * KB * 64;
            const int8_t *p1 = Wp + (size_t)(rb4 + 1) * KB * 64;
            const int8_t *p2 = Wp + (size_t)(rb4 + 2) * KB * 64;
            const int8_t *p3 = Wp + (size_t)(rb4 + 3) * KB * 64;
            const int8_t *pb = B;
            for (int kb = 0; kb < KB; kb++) {
                svint8_t bv = svld1_s8(pg8, pb); pb += 64;
                svint8_t a0 = svld1_s8(pg8, p0); p0 += 64;
                svint8_t a1 = svld1_s8(pg8, p1); p1 += 64;
                svint8_t a2 = svld1_s8(pg8, p2); p2 += 64;
                svint8_t a3 = svld1_s8(pg8, p3); p3 += 64;
                svmopa_za32_s8_m(0, pg8, pg8, a0, bv);
                svmopa_za32_s8_m(1, pg8, pg8, a1, bv);
                svmopa_za32_s8_m(2, pg8, pg8, a2, bv);
                svmopa_za32_s8_m(3, pg8, pg8, a3, bv);
            }
        } else {
            for (int kb = 0; kb < KB; kb++) {
                svint8_t bv = svld1_s8(pg8, B + (size_t)kb * 64);
                for (int t = 0; t < nrb; t++) {
                    svint8_t av = svld1_s8(pg8, Wp + ((size_t)(rb4 + t) * KB + kb) * 64);
                    switch (t) {
                        case 0: svmopa_za32_s8_m(0, pg8, pg8, av, bv); break;
                        case 1: svmopa_za32_s8_m(1, pg8, pg8, av, bv); break;
                        case 2: svmopa_za32_s8_m(2, pg8, pg8, av, bv); break;
                        default: svmopa_za32_s8_m(3, pg8, pg8, av, bv); break;
                    }
                }
            }
        }
        for (int t = 0; t < nrb; t++) {
            int row0 = (rb4 + t) * 16;
            svfloat32_t sw = svld1_f32(pg32, sW + row0);
            svfloat32_t bb = svld1_f32(pg32, b + row0);
            for (int c = 0; c < C; c++) {
                svint32_t acc;
                switch (t) {
                    case 0: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 0, c); break;
                    case 1: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 1, c); break;
                    case 2: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 2, c); break;
                    default: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 3, c); break;
                }
                svfloat32_t f = svcvt_f32_s32_x(pg32, acc);
                svfloat32_t z = svmla_f32_x(pg32, bb, f, sw);
                z = svmax_f32_x(pg32, z, zero);
                svfloat32_t q = svadd_f32_x(pg32, svmul_f32_x(pg32, z, invv), half);
                svint32_t qi = svcvt_s32_f32_x(pg32, q);
                qi = svmin_s32_x(pg32, qi, v127);
                svint16_t h16 = svqxtnb_s32(qi);
                svint8_t h8 = svqxtnb_s16(h16);
                h8 = svuzp1_s8(h8, h8);
                h8 = svuzp1_s8(h8, h8);
                svst1_s8(pg16, out + (size_t)c * out_stride + row0, h8);
            }
        }
    }
}

__attribute__((target("sme"))) __arm_new("za") __attribute__((noinline))
static void sme_gemm_out_stream(const int8_t *Wp, const int8_t *B, int H, int K, int C,
                                const float *sW, const float *b, float *out, int out_stride) __arm_streaming {
    svbool_t pg8 = svptrue_b8();
    svbool_t pg32 = svptrue_b32();
    int R = (H + 15) / 16, KB = K / 4;
    for (int rb4 = 0; rb4 < R; rb4 += 4) {
        svzero_za();
        int nrb = (R - rb4 < 4) ? (R - rb4) : 4;
        if (nrb == 4) {
            const int8_t *p0 = Wp + (size_t)(rb4 + 0) * KB * 64;
            const int8_t *p1 = Wp + (size_t)(rb4 + 1) * KB * 64;
            const int8_t *p2 = Wp + (size_t)(rb4 + 2) * KB * 64;
            const int8_t *p3 = Wp + (size_t)(rb4 + 3) * KB * 64;
            const int8_t *pb = B;
            for (int kb = 0; kb < KB; kb++) {
                svint8_t bv = svld1_s8(pg8, pb); pb += 64;
                svint8_t a0 = svld1_s8(pg8, p0); p0 += 64;
                svint8_t a1 = svld1_s8(pg8, p1); p1 += 64;
                svint8_t a2 = svld1_s8(pg8, p2); p2 += 64;
                svint8_t a3 = svld1_s8(pg8, p3); p3 += 64;
                svmopa_za32_s8_m(0, pg8, pg8, a0, bv);
                svmopa_za32_s8_m(1, pg8, pg8, a1, bv);
                svmopa_za32_s8_m(2, pg8, pg8, a2, bv);
                svmopa_za32_s8_m(3, pg8, pg8, a3, bv);
            }
        } else {
            for (int kb = 0; kb < KB; kb++) {
                svint8_t bv = svld1_s8(pg8, B + (size_t)kb * 64);
                for (int t = 0; t < nrb; t++) {
                    svint8_t av = svld1_s8(pg8, Wp + ((size_t)(rb4 + t) * KB + kb) * 64);
                    switch (t) {
                        case 0: svmopa_za32_s8_m(0, pg8, pg8, av, bv); break;
                        case 1: svmopa_za32_s8_m(1, pg8, pg8, av, bv); break;
                        case 2: svmopa_za32_s8_m(2, pg8, pg8, av, bv); break;
                        default: svmopa_za32_s8_m(3, pg8, pg8, av, bv); break;
                    }
                }
            }
        }
        for (int t = 0; t < nrb; t++) {
            int row0 = (rb4 + t) * 16;
            if (row0 >= H) break;
            svfloat32_t sw = svld1_f32(pg32, sW + row0);
            svfloat32_t bb = svld1_f32(pg32, b + row0);
            for (int c = 0; c < C; c++) {
                svint32_t acc;
                switch (t) {
                    case 0: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 0, c); break;
                    case 1: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 1, c); break;
                    case 2: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 2, c); break;
                    default: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 3, c); break;
                }
                svfloat32_t f = svcvt_f32_s32_x(pg32, acc);
                svfloat32_t z = svmla_f32_x(pg32, bb, f, sw);
                svst1_f32(pg32, out + (size_t)c * out_stride + row0, z);
            }
        }
    }
}

__attribute__((target("sme"))) __attribute__((noinline))
static void sme_gemm_relu(const int8_t *Wp, const int8_t *B, int H, int K, int C,
                          const float *sW, const float *b, float inv_h, int8_t *out, int out_stride) {
    sme_gemm_relu_stream(Wp, B, H, K, C, sW, b, inv_h, out, out_stride);
}
__attribute__((target("sme"))) __attribute__((noinline))
static void sme_gemm_out(const int8_t *Wp, const int8_t *B, int H, int K, int C,
                         const float *sW, const float *b, float *out, int out_stride) {
    sme_gemm_out_stream(Wp, B, H, K, C, sW, b, out, out_stride);
}
#endif

typedef struct {
    int8_t *B;
    int8_t *xbuf;
    int8_t *h1;
    int8_t *h2;
    float *logits;
    int maxC;
    int maxK;
} SmeWork;

static void sme_work_free(SmeWork *w) {
    free(w->B); free(w->xbuf); free(w->h1); free(w->h2); free(w->logits);
    memset(w, 0, sizeof(*w));
}
static int sme_work_init(SmeWork *w, const Model *m, int maxC) {
    memset(w, 0, sizeof(*w));
    w->maxC = maxC;
    int maxK = m->H1pad > m->Dpad ? m->H1pad : m->Dpad;
    w->maxK = maxK;
    size_t bsz = (size_t)(maxK / 4) * 64;
    size_t h1sz = ((size_t)maxC * m->H1pad + 64 + 63) & ~(size_t)63;
    size_t h2sz = ((size_t)maxC * m->H2pad + 64 + 63) & ~(size_t)63;
    size_t lsz = ((size_t)maxC * 96 * sizeof(float) + 64 + 63) & ~(size_t)63;
    w->B = (int8_t*)aligned_alloc(64, bsz ? bsz : 64);
    w->xbuf = (int8_t*)malloc((size_t)m->Dpad + 16);
    w->h1 = (int8_t*)aligned_alloc(64, h1sz);
    w->h2 = (int8_t*)aligned_alloc(64, h2sz);
    w->logits = (float*)aligned_alloc(64, lsz);
    if (!w->B || !w->xbuf || !w->h1 || !w->h2 || !w->logits) { sme_work_free(w); return 0; }
    memset(w->B, 0, bsz);
    return 1;
}

static inline void sme_pack_b(int8_t *B, const int8_t *src, int K, int C, int src_stride) {
    int KB = K / 4;
    if (C == 1) {
        const uint32_t *s0 = (const uint32_t*)src;
        for (int kb = 0; kb < KB; kb++) *(uint32_t*)(B + (size_t)kb * 64) = s0[kb];
    } else if (C == 2) {
        const uint32_t *s0 = (const uint32_t*)src, *s1 = (const uint32_t*)(src + src_stride);
        for (int kb = 0; kb < KB; kb++) *(uint64_t*)(B + (size_t)kb * 64) = (uint64_t)s0[kb] | ((uint64_t)s1[kb] << 32);
    } else if (C == 3) {
        const uint32_t *s0 = (const uint32_t*)src, *s1 = (const uint32_t*)(src + src_stride), *s2 = (const uint32_t*)(src + 2 * src_stride);
        for (int kb = 0; kb < KB; kb++) { uint32_t *d = (uint32_t*)(B + (size_t)kb * 64); d[0] = s0[kb]; d[1] = s1[kb]; d[2] = s2[kb]; }
    } else if (C == 4) {
        const uint32_t *s0 = (const uint32_t*)src, *s1 = (const uint32_t*)(src + src_stride), *s2 = (const uint32_t*)(src + 2 * src_stride), *s3 = (const uint32_t*)(src + 3 * src_stride);
        for (int kb = 0; kb < KB; kb++) { uint64_t *d = (uint64_t*)(B + (size_t)kb * 64); d[0] = (uint64_t)s0[kb] | ((uint64_t)s1[kb] << 32); d[1] = (uint64_t)s2[kb] | ((uint64_t)s3[kb] << 32); }
    } else {
        for (int kb = 0; kb < KB; kb++) {
            int8_t *d = B + (size_t)kb * 64;
            for (int c = 0; c < C; c++) memcpy(d + c * 4, src + (size_t)c * src_stride + kb * 4, 4);
        }
    }
}
static inline void sme_pf_b(int8_t *B, int K) {
    for (int kb = 0; kb < K / 4; kb++) __builtin_prefetch(B + (size_t)kb * 64, 1, 0);
}
static void sme_model_forward_batch(const Model *m, const uint16_t *fv, int C, float *logits, int logits_stride, SmeWork *w) {
#if defined(__aarch64__)
    if (!m->sme_ok) return;
    int hlastpad = m->H2 > 0 ? m->H2pad : m->H1pad;
    for (int c = 0; c < C; c++) {
        const uint16_t *f = fv + (size_t)c * BAMQ_NFEAT_MAX;
        int8_t *x = w->xbuf;
        for (int i = 0; i < m->nfeat; i++) {
            const int8_t *src = m->E_buf + m->E_off[i] + (size_t)f[i] * m->dim[i];
            uint64_t v; memcpy(&v, src, 8); memcpy(x, &v, 8);
            x += m->dim[i];
        }
        int off = (int)(x - w->xbuf);
        for (int i = off; i < m->Dpad; i++) w->xbuf[i] = 0;
        for (int kb = 0; kb < m->Dpad / 4; kb++) {
            memcpy(w->B + (size_t)kb * 64 + c * 4, w->xbuf + kb * 4, 4);
        }
    }
    sme_gemm_relu(m->W0_sme, w->B, m->H1, m->Dpad, C, m->s_W0, m->b0, 1.0f / m->s_h1, w->h1, m->H1pad);
    sme_pf_b(w->B, m->H1pad);
    sme_pack_b(w->B, w->h1, m->H1pad, C, m->H1pad);
    sme_gemm_relu(m->W1_sme, w->B, m->H2, m->H1pad, C, m->s_W1, m->b1, 1.0f / m->s_h2, w->h2, m->H2pad);
    sme_pf_b(w->B, hlastpad);
    sme_pack_b(w->B, w->h2, hlastpad, C, m->H2pad);
    sme_gemm_out(m->Wout_sme, w->B, m->nout, hlastpad, C, m->s_Wout, m->bout, logits, logits_stride);
#else
    (void)m; (void)fv; (void)C; (void)logits; (void)logits_stride; (void)w;
#endif
}
#endif
