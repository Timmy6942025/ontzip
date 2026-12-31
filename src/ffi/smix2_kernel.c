// SMix2 sequence coder (FQZ10 / FQZ9 SMIX2) C kernel for ontzip.
// Bit-exact scalar port of the Blood reference in src/fastq/cons_smix.blood:
// 19-context logistic mixer, count limit 28, Laplace-1 prior, mixer update
// shift 12, APM update shift 6, blend 3:1, 32-bit range coder (12-bit probs).
// Tables (stretch/squash) are generated from the Blood formulas and stored
// verbatim so the arithmetic matches on every target. Scalar C only; no
// architecture-specific intrinsics.
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "smix2_tables.h"

#define SM2_N 19
#define SM2_LIMIT 28u
#define SM2_WSHIFT 12
#define SM2_TOP 0x01000000u

static const uint32_t SM2_OFFS[SM2_N] = {
    0u, 1024u, 17408u, 279552u, 1328128u, 5522432u, 72631296u, 139740160u,
    206849024u, 206853120u, 206918656u, 223695872u, 290804736u, 290804820u,
    290804840u, 290805864u, 290806120u, 290806184u, 290806200u
};
#define SM2_TOTAL 290806268u

typedef struct {
    uint16_t *counts;
    int32_t *w;
    uint16_t *apm;
    uint8_t *hist;
    uint32_t hist_len;
    uint32_t *table;
    uint32_t *table2;
    uint32_t *table3;
    uint64_t mpos, mlen, hctx, rlen;
    uint64_t mpos2, mlen2;
    uint64_t mpos3, mlen3;
    uint64_t rpos;
} Smix2State;

typedef struct {
    uint8_t *p;
    size_t len;
    size_t cap;
} Smix2Buf;

static inline void sm2_reset_read(Smix2State *m) {
    m->mpos = 0;
    m->mlen = 0;
    m->hctx = 0;
    m->rlen = 0;
    m->mpos2 = 0;
    m->mlen2 = 0;
    m->mpos3 = 0;
    m->mlen3 = 0;
    m->rpos = 0;
}

static Smix2State *sm2_new(uint64_t total) {
    Smix2State *m = (Smix2State *)calloc(1, sizeof(Smix2State));
    if (!m) return NULL;
    m->counts = (uint16_t *)calloc(SM2_TOTAL, sizeof(uint16_t));
    m->w = (int32_t *)malloc(4u * 4u * 5u * SM2_N * sizeof(int32_t));
    m->apm = (uint16_t *)malloc(4u * 4u * 5u * 33u * sizeof(uint16_t));
    m->table = (uint32_t *)calloc((size_t)1u << 26, sizeof(uint32_t));
    m->table2 = (uint32_t *)calloc((size_t)1u << 24, sizeof(uint32_t));
    m->table3 = (uint32_t *)calloc((size_t)1u << 22, sizeof(uint32_t));
    m->hist = (uint8_t *)malloc(total ? (size_t)total : 1);
    if (!m->counts || !m->w || !m->apm || !m->table || !m->table2 || !m->table3 || !m->hist) {
        free(m->counts); free(m->w); free(m->apm); free(m->hist);
        free(m->table); free(m->table2); free(m->table3); free(m);
        return NULL;
    }
    for (uint32_t i = 0; i < 4u * 4u * 5u * SM2_N; i++) m->w[i] = 65536 / SM2_N;
    for (uint32_t i = 0; i < 4u * 4u * 5u * 33u; i++) {
        int32_t v = (int32_t)((i % 33u) * 128u);
        if (v < 1) v = 1;
        if (v > 4095) v = 4095;
        m->apm[i] = (uint16_t)v;
    }
    return m;
}

static void sm2_free(Smix2State *m) {
    if (!m) return;
    free(m->counts); free(m->w); free(m->apm); free(m->hist);
    free(m->table); free(m->table2); free(m->table3); free(m);
}

static inline uint32_t sm2_mbucket(const Smix2State *m) {
    uint64_t ml = m->mlen;
    if (ml >= 16) {
        if (ml <= 20) return 1;
        if (ml <= 32) return 2;
        if (ml <= 64) return 3;
        return 4;
    }
    return 0;
}

static inline void sm2_ctxs(const Smix2State *m, uint64_t hist, uint32_t ctx[SM2_N]) {
    uint64_t hl = (uint64_t)m->hist_len;
    ctx[0] = (uint32_t)(hist & 0xFF);
    ctx[1] = (uint32_t)(hist & 0xFFF);
    ctx[2] = (uint32_t)(hist & 0xFFFF);
    ctx[3] = (uint32_t)(hist & 0x3FFFF);
    ctx[4] = (uint32_t)(hist & 0xFFFFF);
    ctx[5] = (uint32_t)(hist & 0xFFFFFF);
    ctx[6] = (uint32_t)(((hist & 0xFFFFFFFFULL) * 0xC2B2AE3D27D4EB4FULL) >> 40) & 0xFFFFFFu;
    ctx[7] = (uint32_t)(((hist ^ (hist >> 21)) * 0x165667B19E3779F9ULL) >> 40) & 0xFFFFFFu;
    ctx[8] = (uint32_t)(hist & 0x3FF);
    ctx[9] = (uint32_t)(hist & 0x3FFF);
    ctx[10] = (uint32_t)(hist & 0x3FFFFF);
    ctx[11] = (uint32_t)(((hist & 0x3FFFFFFULL) * 0xD6E8FEB86659FD93ULL) >> 40) & 0xFFFFFFu;
    uint32_t cm = 0;
    if (m->mlen >= 16 && m->mpos < hl) {
        uint64_t psym = m->hist[m->mpos];
        uint64_t b = (m->mlen <= 16) ? 0 : (m->mlen <= 20) ? 1 : (m->mlen <= 32) ? 2 : (m->mlen <= 64) ? 3 : 4;
        cm = (uint32_t)(1 + b * 4 + psym);
    }
    ctx[12] = cm;
    ctx[13] = (m->mlen2 >= 12 && m->mpos2 < hl) ? (uint32_t)(1 + m->hist[m->mpos2]) : 0u;
    uint64_t rp0 = m->rpos > 63 ? 63 : m->rpos;
    ctx[14] = (uint32_t)((rp0 << 2) | (hist & 3));
    ctx[15] = (uint32_t)(hist & 0x3F);
    ctx[16] = (uint32_t)(hist & 0xF);
    ctx[17] = (uint32_t)(hist & 0x3);
    uint32_t cm3 = 0;
    if (m->mlen3 >= 6 && m->mpos3 < hl) {
        uint64_t psym = m->hist[m->mpos3];
        uint64_t b = (m->mlen3 <= 10) ? 0 : (m->mlen3 <= 18) ? 1 : (m->mlen3 <= 30) ? 2 : 3;
        cm3 = (uint32_t)(1 + b * 4 + psym);
    }
    ctx[18] = cm3;
}

static inline void sm2_prefetch_line(const void *p) {
    __builtin_prefetch(p, 0, 3);
}

// Prefetch the 16 histogram-derived context count lines for the next base
// (c4..c13h, c3, c2, c1); match contexts (12, 13, 18) are prefetched after
// the update step.
static inline void sm2_prefetch_hist(const uint16_t *counts, uint64_t hist, uint64_t rpos,
                                     uint32_t base_idx[SM2_N]) {
    uint32_t ctx[16];
    ctx[0] = (uint32_t)(hist & 0xFF);
    ctx[1] = (uint32_t)(hist & 0xFFF);
    ctx[2] = (uint32_t)(hist & 0xFFFF);
    ctx[3] = (uint32_t)(hist & 0x3FFFF);
    ctx[4] = (uint32_t)(hist & 0xFFFFF);
    ctx[5] = (uint32_t)(hist & 0xFFFFFF);
    ctx[6] = (uint32_t)(((hist & 0xFFFFFFFFULL) * 0xC2B2AE3D27D4EB4FULL) >> 40) & 0xFFFFFFu;
    ctx[7] = (uint32_t)(((hist ^ (hist >> 21)) * 0x165667B19E3779F9ULL) >> 40) & 0xFFFFFFu;
    ctx[8] = (uint32_t)(hist & 0x3FF);
    ctx[9] = (uint32_t)(hist & 0x3FFF);
    ctx[10] = (uint32_t)(hist & 0x3FFFFF);
    ctx[11] = (uint32_t)(((hist & 0x3FFFFFFULL) * 0xD6E8FEB86659FD93ULL) >> 40) & 0xFFFFFFu;
    uint64_t rp0 = rpos > 63 ? 63 : rpos;
    ctx[12] = (uint32_t)((rp0 << 2) | (hist & 3));
    ctx[13] = (uint32_t)(hist & 0x3F);
    ctx[14] = (uint32_t)(hist & 0xF);
    ctx[15] = (uint32_t)(hist & 0x3);
    static const uint32_t slot[16] = {0,1,2,3,4,5,6,7,8,9,10,11,14,15,16,17};
    for (uint32_t i = 0; i < 16; i++) {
        uint32_t k = slot[i];
        base_idx[k] = SM2_OFFS[k] + ctx[i] * 4u;
        sm2_prefetch_line(counts + base_idx[k]);
    }
}

static inline void sm2_prefetch_match(const Smix2State *m, const uint16_t *counts,
                                      uint64_t hist, uint32_t base_idx[SM2_N]) {
    uint64_t hl = (uint64_t)m->hist_len;
    uint32_t cm = 0;
    if (m->mlen >= 16 && m->mpos < hl) {
        uint64_t psym = m->hist[m->mpos];
        uint64_t b = (m->mlen <= 16) ? 0 : (m->mlen <= 20) ? 1 : (m->mlen <= 32) ? 2 : (m->mlen <= 64) ? 3 : 4;
        cm = (uint32_t)(1 + b * 4 + psym);
    }
    uint32_t cm2 = (m->mlen2 >= 12 && m->mpos2 < hl) ? (uint32_t)(1 + m->hist[m->mpos2]) : 0u;
    uint32_t cm3 = 0;
    if (m->mlen3 >= 6 && m->mpos3 < hl) {
        uint64_t psym = m->hist[m->mpos3];
        uint64_t b = (m->mlen3 <= 10) ? 0 : (m->mlen3 <= 18) ? 1 : (m->mlen3 <= 30) ? 2 : 3;
        cm3 = (uint32_t)(1 + b * 4 + psym);
    }
    (void)hist;
    base_idx[12] = SM2_OFFS[12] + cm * 4u;
    base_idx[13] = SM2_OFFS[13] + cm2 * 4u;
    base_idx[18] = SM2_OFFS[18] + cm3 * 4u;
    sm2_prefetch_line(counts + base_idx[12]);
    sm2_prefetch_line(counts + base_idx[13]);
    sm2_prefetch_line(counts + base_idx[18]);
}

static inline void sm2_prefetch_tables(const Smix2State *m, uint64_t sym) {
    uint64_t hctx = ((m->hctx << 2) | sym) & 0xFFFFFFFFULL;
    uint32_t h = (uint32_t)(((hctx * 2654435761ULL) >> 32) & 0x3FFFFFFULL);
    uint32_t h2 = (uint32_t)((((hctx & 0xFFFFFFULL) * 0x9E3779B97F4A7C15ULL) >> 40) & 0xFFFFFFULL);
    uint32_t h3 = (uint32_t)((((hctx & 0xFFFULL) * 0x9E3779B97F4A7C15ULL) >> 42) & 0x3FFFFFULL);
    sm2_prefetch_line(m->table + h);
    sm2_prefetch_line(m->table2 + h2);
    sm2_prefetch_line(m->table3 + h3);
}

static inline void sm2_prefetch_large_hist(const uint16_t *counts, uint64_t hist) {
    uint32_t c9 = (uint32_t)(hist & 0x3FFFF);
    uint32_t c10 = (uint32_t)(hist & 0xFFFFF);
    uint32_t c12 = (uint32_t)(hist & 0xFFFFFF);
    uint32_t c14 = (uint32_t)(((hist & 0xFFFFFFFFULL) * 0xC2B2AE3D27D4EB4FULL) >> 40) & 0xFFFFFFu;
    uint32_t c16 = (uint32_t)(((hist ^ (hist >> 21)) * 0x165667B19E3779F9ULL) >> 40) & 0xFFFFFFu;
    uint32_t c11 = (uint32_t)(hist & 0x3FFFFF);
    uint32_t c13h = (uint32_t)(((hist & 0x3FFFFFFULL) * 0xD6E8FEB86659FD93ULL) >> 40) & 0xFFFFFFu;
    sm2_prefetch_line(counts + SM2_OFFS[3] + c9 * 4u);
    sm2_prefetch_line(counts + SM2_OFFS[4] + c10 * 4u);
    sm2_prefetch_line(counts + SM2_OFFS[5] + c12 * 4u);
    sm2_prefetch_line(counts + SM2_OFFS[6] + c14 * 4u);
    sm2_prefetch_line(counts + SM2_OFFS[7] + c16 * 4u);
    sm2_prefetch_line(counts + SM2_OFFS[10] + c11 * 4u);
    sm2_prefetch_line(counts + SM2_OFFS[11] + c13h * 4u);
}

static inline void sm2_prefetch_tables_sym(const Smix2State *m, uint32_t sym) {
    uint64_t hctx = ((m->hctx << 2) | (uint64_t)sym) & 0xFFFFFFFFULL;
    uint32_t h = (uint32_t)(((hctx * 2654435761ULL) >> 32) & 0x3FFFFFFULL);
    uint32_t h2 = (uint32_t)((((hctx & 0xFFFFFFULL) * 0x9E3779B97F4A7C15ULL) >> 40) & 0xFFFFFFULL);
    uint32_t h3 = (uint32_t)((((hctx & 0xFFFULL) * 0x9E3779B97F4A7C15ULL) >> 42) & 0x3FFFFFULL);
    sm2_prefetch_line(m->table + h);
    sm2_prefetch_line(m->table2 + h2);
    sm2_prefetch_line(m->table3 + h3);
}

static inline uint32_t sm2_upd_val(uint32_t v, uint32_t bit) {
    uint32_t n0 = v & 0xFFu;
    uint32_t n1 = v >> 8;
    if (bit) n1++; else n0++;
    if (n0 + n1 >= SM2_LIMIT) {
        n0 = (n0 + 1) >> 1;
        n1 = (n1 + 1) >> 1;
    }
    return n0 | (n1 << 8);
}

static inline void sm2_update(Smix2State *m, uint32_t sym) {
    uint8_t *hist = m->hist;
    uint32_t hl = m->hist_len;
    if (m->mlen >= 16) {
        if (hist[m->mpos] == (uint8_t)sym) { m->mpos += 1; m->mlen += 1; }
        else { m->mlen = 0; m->mpos = 0; }
    }
    if (m->mlen2 >= 12) {
        if (hist[m->mpos2] == (uint8_t)sym) { m->mpos2 += 1; m->mlen2 += 1; }
        else { m->mlen2 = 0; m->mpos2 = 0; }
    }
    if (m->mlen3 >= 6) {
        if (hist[m->mpos3] == (uint8_t)sym) { m->mpos3 += 1; m->mlen3 += 1; }
        else { m->mlen3 = 0; m->mpos3 = 0; }
    }
    hist[hl] = (uint8_t)sym;
    uint32_t nhl = hl + 1;
    m->hist_len = nhl;
    m->hctx = ((m->hctx << 2) | (uint64_t)sym) & 0xFFFFFFFFULL;
    m->rlen += 1;
    m->rpos += 1;
    uint32_t h = (uint32_t)(((m->hctx * 2654435761ULL) >> 32) & 0x3FFFFFFULL);
    uint32_t p = m->table[h];
    if (m->mlen < 16 && m->rlen >= 16 && p >= 16 && p < nhl) {
        if (memcmp(hist + p - 16, hist + nhl - 16, 16) == 0) { m->mpos = p; m->mlen = 16; }
    }
    m->table[h] = nhl;
    uint32_t h2 = (uint32_t)((((m->hctx & 0xFFFFFFULL) * 0x9E3779B97F4A7C15ULL) >> 40) & 0xFFFFFFULL);
    uint32_t p2 = m->table2[h2];
    if (m->mlen2 < 12 && m->rlen >= 12 && p2 >= 12 && p2 < nhl) {
        if (memcmp(hist + p2 - 12, hist + nhl - 12, 12) == 0) { m->mpos2 = p2; m->mlen2 = 12; }
    }
    m->table2[h2] = nhl;
    uint32_t h3 = (uint32_t)((((m->hctx & 0xFFFULL) * 0x9E3779B97F4A7C15ULL) >> 42) & 0x3FFFFFULL);
    uint32_t p3 = m->table3[h3];
    if (m->mlen3 < 6 && m->rlen >= 6 && p3 >= 6 && p3 < nhl) {
        if (memcmp(hist + p3 - 6, hist + nhl - 6, 6) == 0) { m->mpos3 = p3; m->mlen3 = 6; }
    }
    m->table3[h3] = nhl;
}

static inline uint32_t sm2_qpred(uint32_t v) {
    return SM2_QTAB[(v & 0xFFu) * 32u + (v >> 8)];
}

static inline void sm2_bit_model(const Smix2State *m, uint32_t mb, uint32_t prevb,
                                 uint32_t node, const uint64_t quads[SM2_N],
                                 int32_t sts_out[SM2_N], uint32_t *pfin_out, uint32_t *apm_off_out,
                                 uint32_t *pmix_out) {
    uint32_t wb = ((node * 4u + prevb) * 5u + mb) * SM2_N;
    int64_t d0 = 0, d1 = 0, d2 = 0, d3 = 0;
    const int32_t *w = m->w + wb;
    uint32_t shift = 16u * node;
#define SM2_DOT_STEP(K, ACC) do { \
        uint32_t v = (uint32_t)((quads[K] >> shift) & 0xFFFFu); \
        int32_t st = SM2_STRETCH[sm2_qpred(v)]; \
        sts_out[K] = st; \
        ACC += (int64_t)w[K] * (int64_t)st; \
    } while (0)
    SM2_DOT_STEP(0, d0); SM2_DOT_STEP(1, d1); SM2_DOT_STEP(2, d2); SM2_DOT_STEP(3, d3);
    SM2_DOT_STEP(4, d0); SM2_DOT_STEP(5, d1); SM2_DOT_STEP(6, d2); SM2_DOT_STEP(7, d3);
    SM2_DOT_STEP(8, d0); SM2_DOT_STEP(9, d1); SM2_DOT_STEP(10, d2); SM2_DOT_STEP(11, d3);
    SM2_DOT_STEP(12, d0); SM2_DOT_STEP(13, d1); SM2_DOT_STEP(14, d2); SM2_DOT_STEP(15, d3);
    SM2_DOT_STEP(16, d0); SM2_DOT_STEP(17, d1); SM2_DOT_STEP(18, d2);
#undef SM2_DOT_STEP
    int64_t dot = d0 + d1 + d2 + d3;
    int32_t logit = (int32_t)(dot >> 16);
    if (logit < -2047) logit = -2047;
    else if (logit > 2047) logit = 2047;
    uint32_t pmix = SM2_SQUASH[(uint32_t)(logit + 2048)];
    uint32_t abase = ((node * 4u + prevb) * 5u + mb) * 33u;
    uint32_t bin = pmix >> 7;
    uint32_t frac = pmix & 127u;
    uint32_t t0 = m->apm[abase + bin];
    uint32_t t1 = m->apm[abase + bin + 1];
    uint32_t papm = (t0 * (128u - frac) + t1 * frac) >> 7;
    int32_t pfin = (int32_t)((3u * pmix + papm) >> 2);
    if (pfin < 1) pfin = 1;
    else if (pfin > 4095) pfin = 4095;
    *pfin_out = (uint32_t)pfin;
    *apm_off_out = abase + bin;
    *pmix_out = pmix;
}

static inline void sm2_bit_finish(Smix2State *m, uint32_t bit, uint32_t node,
                                  const int32_t sts[SM2_N], uint32_t apm_off,
                                  uint32_t pmix, uint32_t mb, uint32_t prevb,
                                  uint64_t quads[SM2_N]) {
    uint32_t wb = ((node * 4u + prevb) * 5u + mb) * SM2_N;
    uint16_t *apm = m->apm;
    uint32_t t0 = apm[apm_off];
    uint32_t t1 = apm[apm_off + 1];
    int32_t target = (int32_t)(bit << 12);
    int32_t nv0 = (int32_t)t0 + ((target - (int32_t)t0) >> 6);
    if (nv0 < 1) nv0 = 1; else if (nv0 > 4095) nv0 = 4095;
    apm[apm_off] = (uint16_t)nv0;
    int32_t nv1 = (int32_t)t1 + ((target - (int32_t)t1) >> 6);
    if (nv1 < 1) nv1 = 1; else if (nv1 > 4095) nv1 = 4095;
    apm[apm_off + 1] = (uint16_t)nv1;
    int64_t err = (int64_t)target - (int64_t)pmix;
    int32_t *w = m->w + wb;
    uint32_t shift = 16u * node;
    uint64_t mask = ~(0xFFFFULL << shift);
    for (uint32_t k = 0; k < SM2_N; k++) {
        int32_t nw = w[k] + (int32_t)((err * (int64_t)sts[k]) >> SM2_WSHIFT);
        if (nw < -262144) nw = -262144; else if (nw > 262144) nw = 262144;
        w[k] = nw;
        uint32_t v = (uint32_t)((quads[k] >> shift) & 0xFFFFu);
        uint32_t nv = sm2_upd_val(v, bit);
        quads[k] = (quads[k] & mask) | ((uint64_t)nv << shift);
    }
}

// ---- range encoder ----

typedef struct {
    uint64_t low;
    uint32_t range;
    uint8_t cache;
    uint64_t cache_size;
    Smix2Buf *buf;
    int err;
} Smix2Enc;

static inline void sm2_enc_put(Smix2Buf *b, uint8_t v) {
    if (b->len == (size_t)-1) return;
    if (b->len == b->cap) {
        size_t nc = b->cap ? b->cap * 2 : (1u << 16);
        uint8_t *np = (uint8_t *)realloc(b->p, nc);
        if (!np) { b->len = (size_t)-1; return; }
        b->p = np;
        b->cap = nc;
    }
    b->p[b->len++] = v;
}

static inline void sm2_enc_shift_low(Smix2Enc *e) {
    if (e->buf->len == (size_t)-1) return;
    if (e->low < 0xFF000000ULL || e->low > 0xFFFFFFFFULL) {
        uint8_t temp = e->cache;
        for (;;) {
            sm2_enc_put(e->buf, (uint8_t)((uint32_t)temp + (uint32_t)(e->low >> 32)));
            temp = 0xFF;
            e->cache_size -= 1;
            if (e->cache_size == 0) break;
        }
        e->cache = (uint8_t)((e->low >> 24) & 0xFF);
    }
    e->cache_size += 1;
    e->low = (e->low << 8) & 0xFFFFFFFFULL;
}

static inline void sm2_enc_bit(Smix2Enc *e, uint32_t bit, uint32_t p1) {
    uint32_t bound = (e->range >> 12) * p1;
    if (bit) {
        e->range = bound;
    } else {
        e->low += (uint64_t)bound;
        e->range -= bound;
    }
    while (e->range < SM2_TOP) {
        e->range <<= 8;
        sm2_enc_shift_low(e);
    }
}

static inline void sm2_enc_finish(Smix2Enc *e) {
    for (int i = 0; i < 5; i++) sm2_enc_shift_low(e);
}

// ---- range decoder ----

typedef struct {
    uint32_t code;
    uint32_t range;
    const uint8_t *src;
    size_t len;
    size_t pos;
    uint64_t over;
} Smix2Dec;

static inline uint32_t sm2_dec_next_byte(Smix2Dec *d) {
    if (d->pos < d->len) return d->src[d->pos++];
    d->over += 1;
    return 0;
}

static inline void sm2_dec_init(Smix2Dec *d, const uint8_t *src, size_t len) {
    d->code = 0;
    d->range = 0xFFFFFFFFu;
    d->src = src;
    d->len = len;
    d->pos = 0;
    d->over = 0;
    for (int i = 0; i < 5; i++) d->code = (d->code << 8) | sm2_dec_next_byte(d);
}

static inline uint32_t sm2_dec_bit(Smix2Dec *d, uint32_t p1) {
    uint32_t bound = (d->range >> 12) * p1;
    uint32_t bit;
    if (d->code < bound) {
        d->range = bound;
        bit = 1;
    } else {
        d->code -= bound;
        d->range -= bound;
        bit = 0;
    }
    while (d->range < SM2_TOP) {
        d->range <<= 8;
        d->code = (d->code << 8) | sm2_dec_next_byte(d);
    }
    return bit;
}

static inline uint32_t raw_base_sym(uint8_t c) {
    if (c == 'A') return 0;
    if (c == 'C') return 1;
    if (c == 'G') return 2;
    if (c == 'T') return 3;
    return 0;
}

static inline void sm2_load_quads(const uint16_t *counts, const uint32_t base_idx[SM2_N],
                                  uint64_t quads[SM2_N]) {
    for (uint32_t k = 0; k < SM2_N; k++) {
        memcpy(&quads[k], counts + base_idx[k], sizeof(uint64_t));
    }
}

static inline void sm2_store_quads(uint16_t *counts, const uint32_t base_idx[SM2_N],
                                   const uint64_t quads[SM2_N]) {
    for (uint32_t k = 0; k < SM2_N; k++) {
        memcpy(counts + base_idx[k], &quads[k], sizeof(uint64_t));
    }
}

int64_t smix2_encode_raw_c(const uint8_t *seqs, size_t seqs_len,
                           const uint64_t *offs, size_t offs_len,
                           const uint64_t *lens, size_t lens_len,
                           uint64_t nreads) {
    if (!seqs || !offs || !lens || nreads > offs_len || nreads > lens_len) return -1;
    uint64_t total = 0;
    for (uint64_t r = 0; r < nreads; r++) {
        uint64_t L = lens[r];
        if (L > seqs_len || offs[r] > seqs_len - L) return -2;
        total += L;
        if (total > (uint64_t)(size_t)-1) return -1;
    }
    Smix2State *m = sm2_new(total);
    if (!m) return -1;
    Smix2Buf *buf = (Smix2Buf *)calloc(1, sizeof(Smix2Buf));
    if (!buf) { sm2_free(m); return -1; }
    size_t init_cap = (size_t)(total / 4 + 65536);
    buf->p = (uint8_t *)malloc(init_cap);
    if (!buf->p) { free(buf); sm2_free(m); return -1; }
    buf->cap = init_cap;
    buf->len = 0;
    Smix2Enc e;
    e.low = 0;
    e.range = 0xFFFFFFFFu;
    e.cache = 0;
    e.cache_size = 1;
    e.buf = buf;
    e.err = 0;
    uint16_t *counts = m->counts;
    for (uint64_t r = 0; r < nreads; r++) {
        uint64_t L = lens[r];
        uint64_t ro = offs[r];
        sm2_reset_read(m);
        uint64_t hist = 0;
        uint64_t prevb = 0;
        for (uint64_t i = 0; i < L; i++) {
            uint32_t sym = raw_base_sym(seqs[ro + i]);
            uint32_t ctx[SM2_N];
            uint32_t base_idx[SM2_N];
            uint32_t next_idx[SM2_N];
            uint64_t quads[SM2_N];
            sm2_ctxs(m, hist, ctx);
            for (uint32_t k = 0; k < SM2_N; k++) base_idx[k] = SM2_OFFS[k] + ctx[k] * 4u;
            sm2_load_quads(counts, base_idx, quads);
            uint64_t hist_next = ((hist << 2) | (uint64_t)sym) & 0xFFFFFFFFFFULL;
            int has_next = (i + 1 < L);
            if (has_next) {
                sm2_prefetch_hist(counts, hist_next, m->rpos + 1, next_idx);
                sm2_prefetch_tables(m, sym);
            }
            uint32_t mb = sm2_mbucket(m);
            uint32_t b0 = sym >> 1;
            uint32_t pfin0, pfin1, apm0, apm1, pmix0, pmix1;
            int32_t sts0[SM2_N], sts1[SM2_N];
            sm2_bit_model(m, mb, (uint32_t)prevb, 1u, quads, sts0, &pfin0, &apm0, &pmix0);
            sm2_enc_bit(&e, b0, pfin0);
            sm2_bit_finish(m, b0, 1u, sts0, apm0, pmix0, mb, (uint32_t)prevb, quads);
            uint32_t node1 = 2u + b0;
            sm2_bit_model(m, mb, (uint32_t)prevb, node1, quads, sts1, &pfin1, &apm1, &pmix1);
            sm2_enc_bit(&e, sym & 1u, pfin1);
            sm2_bit_finish(m, sym & 1u, node1, sts1, apm1, pmix1, mb, (uint32_t)prevb, quads);
            sm2_store_quads(counts, base_idx, quads);
            sm2_update(m, sym);
            if (has_next) sm2_prefetch_match(m, counts, hist_next, next_idx);
            hist = hist_next;
            prevb = sym;
        }
    }
    sm2_enc_finish(&e);
    sm2_free(m);
    if (buf->len == (size_t)-1) { free(buf->p); free(buf); return -1; }
    return (int64_t)(intptr_t)buf;
}

int64_t smix2_buf_len(int64_t h) {
    Smix2Buf *b = (Smix2Buf *)(intptr_t)h;
    return b ? (int64_t)b->len : -1;
}

int64_t smix2_buf_copy(int64_t h, uint8_t *dst, size_t cap) {
    Smix2Buf *b = (Smix2Buf *)(intptr_t)h;
    if (!b || !dst || b->len > cap) return -1;
    memcpy(dst, b->p, b->len);
    return (int64_t)b->len;
}

void smix2_buf_free(int64_t h) {
    Smix2Buf *b = (Smix2Buf *)(intptr_t)h;
    if (b) { free(b->p); free(b); }
}

int smix2_decode_raw_c(const uint8_t *stream, size_t stream_len,
                       const uint64_t *lens, size_t lens_len,
                       uint64_t nreads, uint8_t *syms, size_t syms_len,
                       uint64_t *over_out, uint64_t *pos_out) {
    if (!stream || !lens || !syms || nreads > lens_len) return -1;
    uint64_t total = 0;
    for (uint64_t r = 0; r < nreads; r++) total += lens[r];
    if (total != (uint64_t)syms_len) return -1;
    Smix2State *m = sm2_new(total);
    if (!m) return -1;
    Smix2Dec d;
    sm2_dec_init(&d, stream, stream_len);
    uint16_t *counts = m->counts;
    uint64_t out_pos = 0;
    for (uint64_t r = 0; r < nreads; r++) {
        uint64_t L = lens[r];
        sm2_reset_read(m);
        uint64_t hist = 0;
        uint64_t prevb = 0;
        for (uint64_t i = 0; i < L; i++) {
            if (i + 1 < L) {
                for (uint32_t s = 0; s < 4; s++) {
                    uint64_t hist_s = ((hist << 2) | (uint64_t)s) & 0xFFFFFFFFFFULL;
                    sm2_prefetch_large_hist(counts, hist_s);
                    sm2_prefetch_tables_sym(m, s);
                }
            }
            uint32_t ctx[SM2_N];
            uint32_t base_idx[SM2_N];
            uint64_t quads[SM2_N];
            sm2_ctxs(m, hist, ctx);
            for (uint32_t k = 0; k < SM2_N; k++) base_idx[k] = SM2_OFFS[k] + ctx[k] * 4u;
            sm2_load_quads(counts, base_idx, quads);
            uint32_t mb = sm2_mbucket(m);
            uint32_t pfin0, pfin1, apm0, apm1, pmix0, pmix1;
            int32_t sts0[SM2_N], sts1[SM2_N];
            sm2_bit_model(m, mb, (uint32_t)prevb, 1u, quads, sts0, &pfin0, &apm0, &pmix0);
            uint32_t b0 = sm2_dec_bit(&d, pfin0);
            sm2_bit_finish(m, b0, 1u, sts0, apm0, pmix0, mb, (uint32_t)prevb, quads);
            uint32_t node1 = 2u + b0;
            sm2_bit_model(m, mb, (uint32_t)prevb, node1, quads, sts1, &pfin1, &apm1, &pmix1);
            uint32_t b1 = sm2_dec_bit(&d, pfin1);
            sm2_bit_finish(m, b1, node1, sts1, apm1, pmix1, mb, (uint32_t)prevb, quads);
            uint32_t sym = (b0 << 1) | b1;
            syms[out_pos++] = (uint8_t)sym;
            uint64_t hist_next = ((hist << 2) | (uint64_t)sym) & 0xFFFFFFFFFFULL;
            sm2_store_quads(counts, base_idx, quads);
            sm2_update(m, sym);
            hist = hist_next;
            prevb = sym;
        }
    }
    if (over_out) *over_out = d.over;
    if (pos_out) *pos_out = (uint64_t)d.pos;
    sm2_free(m);
    return 0;
}
