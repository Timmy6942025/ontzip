#pragma STDC FP_CONTRACT OFF
// Signal frontier neural codec prototype: SCM3 predictor + int8 MLP (NEON SDOT) + range coder.
#include "sf_feat.h"
#include <pthread.h>
#include <time.h>
#include <sys/resource.h>
#ifdef __ARM_NEON
#include <arm_neon.h>
#endif

#ifdef SF_PROFILE
#include <time.h>
static inline double prof_now(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec + ts.tv_nsec * 1e-9; }
static _Thread_local double p_mlp_logits, p_mlp_ad_fwd, p_mlp_rank, p_mlp_soft;
static _Thread_local double p_feat, p_mlp_call, p_tree, p_bias, p_eb_state;
static _Thread_local uint64_t p_n, p_nnz;
#endif
#define TOT 16384
#define MAX_THREADS 16
static float g_lr = 0.0f;
static uint16_t g_eb_tab[144][8];
static int g_eb_use = 0;
static float g_decay = 0.0f;
static int g_bias_mode = 0;
static int g_ngroups = 1;
static float g_ad_lr_w = 0.0f;
static int g_ad_group_mode = -1;
static inline int bias_group_pre(int mode, uint32_t ctx, uint32_t lvb, uint32_t pab, uint32_t pv, uint32_t s2, uint32_t psym) {
    uint32_t agb = ctx / 60;
    uint32_t age4 = agb < 2 ? 0 : (agb < 4 ? 1 : (agb < 6 ? 2 : 3));
    uint32_t age6 = agb < 1 ? 0 : (agb < 2 ? 1 : (agb < 4 ? 2 : (agb < 6 ? 3 : (agb < 8 ? 4 : 5))));
    uint32_t psb = psym < 7 ? 0 : (psym < 31 ? 1 : (psym < 63 ? 2 : 3));
    switch (mode) {
        case 0: return 0;
        case 1: return (int)lvb;
        case 2: return (int)agb;
        case 3: return (int)(agb * 6 + lvb);
        case 4: return (int)psym;
        case 5: return (int)(lvb * 144 + psym);
        case 6: return (int)((pab * 2 + pv) * 2 + s2);
        case 7: return (int)((agb * 6 + lvb) * 144 + psym);
        case 8: return (int)(lvb * 2 + pv);
        case 9: return (int)(lvb * 2 + s2);
        case 10: return (int)(lvb * 5 + pab);
        case 11: return (int)((lvb * 2 + pv) * 2 + s2);
        case 12: return (int)(lvb * 3 + (agb < 4 ? 0 : (agb < 6 ? 1 : 2)));
        case 13: return (int)(lvb * 5 + pab) * 2 + pv;
        case 14: return (int)(lvb * 4 + age4);
        case 15: return (int)((lvb * 4 + age4) * 2 + pv);
        case 16: return (int)(lvb * 6 + age6);
        case 17: return (int)(((lvb * 4 + age4) * 2 + pv) * 2 + s2);
        case 18: return (int)(((lvb * 4 + age4) * 2 + pv) * 5 + pab);
        case 19: return (int)((lvb * 6 + age6) * 2 + pv);
        case 20: return (int)(((lvb * 4 + age4) * 2 + pv) * 2 + (pab < 2 ? 0 : 1));
        case 21: return (int)(((lvb * 4 + age4) * 2 + pv) * 4 + psb);
        case 22: return (int)(((lvb * 4 + age4) * 2 + pv) * 2 + (pab < 1 ? 0 : 1));
        case 23: return (int)((((lvb * 4 + age4) * 2 + pv) * 2 + s2) * 2 + (pab < 2 ? 0 : 1));
        default: return 0;
    }
}
static int bias_ngroups_of(int mode) {
    switch (mode) {
        case 0: return 1; case 1: return 6; case 2: return 9;
        case 3: return 54; case 4: return 144; case 5: return 864;
        case 6: return 20; case 7: return 7776; case 8: return 12;
        case 9: return 12; case 10: return 30; case 11: return 24;
        case 12: return 18; case 13: return 60; case 14: return 24;
        case 15: return 48; case 16: return 36; case 17: return 96;
        case 18: return 240; case 19: return 72; case 20: return 96;
        case 21: return 192; case 22: return 96; case 23: return 192;
        default: return 1;
    }
}
void sf_set_bias_mode(int mode) {
    g_bias_mode = mode;
    g_ngroups = bias_ngroups_of(mode);
}
void sf_set_adapter_lr_w(double lr_w) { g_ad_lr_w = (float)lr_w; }
void sf_set_adapter_group_mode(int mode) { g_ad_group_mode = mode; }

// ---------------- range coder (LZMA-style) ----------------
typedef struct { uint64_t low; uint32_t range; uint8_t cache; uint64_t cache_size; uint8_t *out; size_t len, cap; } RCEnc;
static void rc_grow(RCEnc *rc) {
    size_t nc = rc->cap ? rc->cap * 2 : (1 << 20);
    while (nc <= rc->len) nc *= 2;
    rc->cap = nc;
    rc->out = realloc(rc->out, nc);
}
static inline void rc_put(RCEnc *rc, uint8_t b) {
    if (__builtin_expect(rc->len >= rc->cap, 0)) rc_grow(rc);
    rc->out[rc->len++] = b;
}
static void rc_shift_low(RCEnc *rc) {
    if ((uint32_t)(rc->low >> 32) != 0 || (uint32_t)rc->low < 0xFF000000U) {
        uint8_t temp = rc->cache;
        do { rc_put(rc, (uint8_t)(temp + (uint8_t)(rc->low >> 32))); temp = 0xFF; } while (--rc->cache_size != 0);
        rc->cache = (uint8_t)((uint32_t)rc->low >> 24);
    }
    rc->cache_size++;
    rc->low = (uint32_t)rc->low << 8;
}
static void rc_enc_init(RCEnc *rc) { rc->low = 0; rc->range = 0xFFFFFFFFU; rc->cache = 0; rc->cache_size = 1; rc->out = NULL; rc->len = 0; rc->cap = 0; }
static inline void rc_enc_sym(RCEnc *rc, uint32_t cum, uint32_t freq) {
    rc->range /= TOT;
    rc->low += (uint64_t)cum * rc->range;
    rc->range *= freq;
    while (rc->range < (1U << 24)) { rc->range <<= 8; rc_shift_low(rc); }
}
static void rc_enc_flush(RCEnc *rc) { for (int i = 0; i < 5; i++) rc_shift_low(rc); }

typedef struct { const uint8_t *in; size_t len, pos; uint32_t range, code; } RCDec;
static inline uint8_t rc_get(RCDec *rc) { return rc->pos < rc->len ? rc->in[rc->pos++] : 0; }
static void rc_dec_init(RCDec *rc, const uint8_t *in, size_t len) {
    rc->in = in; rc->len = len; rc->pos = 0; rc->range = 0xFFFFFFFFU; rc->code = 0;
    for (int i = 0; i < 5; i++) rc->code = (rc->code << 8) | rc_get(rc);
}
static inline uint32_t rc_dec_getfreq(RCDec *rc) { rc->range /= TOT; return rc->code / rc->range; }
static inline void rc_dec_update(RCDec *rc, uint32_t cum, uint32_t freq) {
    rc->code -= cum * rc->range;
    rc->range *= freq;
    while (rc->range < (1U << 24)) { rc->code = (rc->code << 8) | rc_get(rc); rc->range <<= 8; }
}
static inline void rc_enc_bit(RCEnc *rc, uint32_t p0, uint32_t bit) {
    uint32_t bound = (rc->range >> 12) * p0;
    if (bit == 0) rc->range = bound;
    else { rc->low += bound; rc->range -= bound; }
    while (rc->range < (1U << 24)) { rc->range <<= 8; rc_shift_low(rc); }
}
static inline uint32_t rc_dec_bit(RCDec *rc, uint32_t p0) {
    uint32_t bound = (rc->range >> 12) * p0;
    uint32_t bit;
    if (rc->code < bound) { rc->range = bound; bit = 0; }
    else { rc->code -= bound; rc->range -= bound; bit = 1; }
    while (rc->range < (1U << 24)) { rc->code = (rc->code << 8) | rc_get(rc); rc->range <<= 8; }
    return bit;
}

// ---------------- bit writer/reader for extra bits ----------------
typedef struct { uint64_t acc; int n; uint8_t *out; size_t len, cap; } BitW;
static void bw_put(BitW *w, uint32_t val, int bits) {
    w->acc |= ((uint64_t)val & ((1ULL << bits) - 1)) << w->n;
    w->n += bits;
    while (w->n >= 8) {
        if (w->len >= w->cap) { w->cap = w->cap ? w->cap * 2 : (1 << 20); w->out = realloc(w->out, w->cap); }
        w->out[w->len++] = (uint8_t)(w->acc & 255);
        w->acc >>= 8; w->n -= 8;
    }
}
static void bw_flush(BitW *w) { if (w->n > 0) { if (w->len >= w->cap) { w->cap = w->cap ? w->cap * 2 : (1 << 20); w->out = realloc(w->out, w->cap); } w->out[w->len++] = (uint8_t)(w->acc & 255); w->acc = 0; w->n = 0; } }
typedef struct { const uint8_t *in; size_t len, pos; uint64_t acc; int n; } BitR;
static inline uint32_t br_get(BitR *r, int bits) {
    while (r->n < bits) { r->acc |= (uint64_t)(r->pos < r->len ? r->in[r->pos++] : 0) << r->n; r->n += 8; }
    uint32_t v = (uint32_t)(r->acc & ((1ULL << bits) - 1));
    r->acc >>= bits; r->n -= bits;
    return v;
}

// ---------------- model ----------------
typedef struct {
    uint32_t nf, edim, pdim, rdim, h1, h2, h3, nsym, nctx, nrid, rank, nin, nin_pad, h1_pad, h2_pad, h3_pad, hlast_pad;
    int8_t *W1q; int64_t *mult1, *bias1; float *sw1, *sb1;
    int8_t *W2q; int64_t *mult2, *bias2; float *sw2, *sb2;
    int8_t *W3q; int64_t *mult3, *bias3; float *sw3, *sb3;
    int8_t *Woutq; float *sw_out, *b_out;
    int8_t *W1b, *W2b, *W3b, *Woutb;
    int8_t *Eq, *Pq, *Rq;
    float *s_in; float *inv_s_in;
    int8_t *Vq, *Uq, *cq;
    float *s_ad, *sc;
    uint8_t *raw; size_t raw_len;
    int8_t *W1p, *W2p, *W3p, *Wop;
    int sme_ok;
} Model;
#include "sf_sme.h"

static int8_t *pack_blocked(const int8_t *W, uint32_t rows, uint32_t cols_pad) {
    uint32_t n16 = cols_pad / 16;
    uint32_t ng = (rows + 15) / 16;
    int8_t *b = calloc((size_t)ng * n16 * 256, 1);
    if (!b) return NULL;
    for (uint32_t r = 0; r < rows; r++) {
        for (uint32_t jb = 0; jb < n16; jb++) {
            int8_t *dst = b + ((size_t)(r / 16) * n16 + jb) * 256 + (size_t)(r % 16) * 16;
            memcpy(dst, W + (size_t)r * cols_pad + (size_t)jb * 16, 16);
        }
    }
    return b;
}

static int model_load_mem(Model *m, const uint8_t *data, size_t n) {
    memset(m, 0, sizeof(*m));
    m->raw = malloc(n); m->raw_len = n;
    memcpy(m->raw, data, n);
    uint8_t *p = m->raw;
    if (n < 40) return -1;
    int ver = 0;
    if (memcmp(p, "SFM3", 4) == 0) ver = 3;
    else if (memcmp(p, "SFM2", 4) == 0) ver = 2;
    else if (memcmp(p, "SFM1", 4) == 0) ver = 1;
    else return -1;
    p += 4;
    uint32_t hdr[11];
    if (ver == 3) { memcpy(hdr, p, 44); p += 44; }
    else if (ver == 2) { memcpy(hdr, p, 40); p += 40; }
    else { memcpy(hdr, p, 36); p += 36; }
    if (ver >= 2) {
        m->nf = hdr[0]; m->edim = hdr[1]; m->pdim = hdr[2]; m->rdim = hdr[3];
        m->h1 = hdr[4]; m->h2 = hdr[5]; m->h3 = hdr[6];
        m->nsym = hdr[7]; m->nctx = hdr[8]; m->nrid = hdr[9];
        m->rank = ver == 3 ? hdr[10] : 0;
    } else {
        m->nf = hdr[0]; m->edim = hdr[1]; m->pdim = hdr[2]; m->rdim = hdr[3];
        m->h1 = hdr[4]; m->h2 = hdr[5]; m->h3 = 0;
        m->nsym = hdr[6]; m->nctx = hdr[7]; m->nrid = hdr[8];
        m->rank = 0;
    }
    m->nin = m->nf + m->edim + m->pdim + m->rdim;
    m->nin_pad = (m->nin + 15) & ~15u;
    m->h1_pad = (m->h1 + 15) & ~15u;
    m->h2_pad = (m->h2 + 15) & ~15u;
    m->h3_pad = (m->h3 + 15) & ~15u;
    m->hlast_pad = m->h3 > 0 ? m->h3_pad : m->h2_pad;
    int8_t *W1r = (int8_t *)p; p += (size_t)m->h1 * m->nin;
    int64_t *mult1r = (int64_t *)p; p += 8 * m->h1;
    int64_t *bias1r = (int64_t *)p; p += 8 * m->h1;
    int8_t *W2r = (int8_t *)p; p += (size_t)m->h2 * m->h1;
    int64_t *mult2r = (int64_t *)p; p += 8 * m->h2;
    int64_t *bias2r = (int64_t *)p; p += 8 * m->h2;
    int8_t *W3r = NULL; int64_t *mult3r = NULL, *bias3r = NULL;
    if (m->h3 > 0) {
        W3r = (int8_t *)p; p += (size_t)m->h3 * m->h2;
        mult3r = (int64_t *)p; p += 8 * m->h3;
        bias3r = (int64_t *)p; p += 8 * m->h3;
    }
    uint32_t hlast = m->h3 > 0 ? m->h3 : m->h2;
    int8_t *Woutr = (int8_t *)p; p += (size_t)m->nsym * hlast;
    float *swr = (float *)p; p += 4 * m->nsym;
    float *br = (float *)p; p += 4 * m->nsym;
    int8_t *Er = (int8_t *)p; p += (size_t)m->nctx * m->edim;
    int8_t *Pr = (int8_t *)p; p += (size_t)m->nsym * m->pdim;
    int8_t *Rr = (int8_t *)p; p += (size_t)m->nrid * m->rdim;
    float *sinr = (float *)p; p += 4 * m->nin;
    m->W1q = calloc((size_t)m->h1 * m->nin_pad, 1);
    for (uint32_t r = 0; r < m->h1; r++) memcpy(m->W1q + (size_t)r * m->nin_pad, W1r + (size_t)r * m->nin, m->nin);
    m->W2q = calloc((size_t)m->h2 * m->h1_pad, 1);
    for (uint32_t r = 0; r < m->h2; r++) memcpy(m->W2q + (size_t)r * m->h1_pad, W2r + (size_t)r * m->h1, m->h1);
    if (m->h3 > 0) {
        m->W3q = calloc((size_t)m->h3 * m->h2_pad, 1);
        for (uint32_t r = 0; r < m->h3; r++) memcpy(m->W3q + (size_t)r * m->h2_pad, W3r + (size_t)r * m->h2, m->h2);
        m->mult3 = malloc(8 * m->h3); memcpy(m->mult3, mult3r, 8 * m->h3);
        m->bias3 = malloc(8 * m->h3); memcpy(m->bias3, bias3r, 8 * m->h3);
    }
    m->Woutq = calloc((size_t)m->nsym * (hlast + 15 & ~15u), 1);
    uint32_t hlast_pad = (hlast + 15) & ~15u;
    for (uint32_t r = 0; r < m->nsym; r++) memcpy(m->Woutq + (size_t)r * hlast_pad, Woutr + (size_t)r * hlast, hlast);
    m->W1b = pack_blocked(m->W1q, m->h1, m->nin_pad);
    m->W2b = pack_blocked(m->W2q, m->h2, m->h1_pad);
    if (m->h3 > 0) m->W3b = pack_blocked(m->W3q, m->h3, m->h2_pad);
    m->Woutb = pack_blocked(m->Woutq, m->nsym, hlast_pad);
    if (!m->W1b || !m->W2b || (m->h3 > 0 && !m->W3b) || !m->Woutb) return -1;
    if (sf_sme_available() && (m->h1 % 16) == 0 && (m->h2 % 16) == 0 && (m->h3 == 0 || (m->h3 % 16) == 0) && (m->nsym % 16) == 0) {
        m->W1p = sme_pack_w(m->W1q, (int)m->h1, (int)m->nin_pad);
        m->W2p = sme_pack_w(m->W2q, (int)m->h2, (int)m->h1_pad);
        if (m->h3 > 0) m->W3p = sme_pack_w(m->W3q, (int)m->h3, (int)m->h2_pad);
        m->Wop = sme_pack_w(m->Woutq, (int)m->nsym, (int)m->hlast_pad);
        if (m->W1p && m->W2p && (m->h3 == 0 || m->W3p) && m->Wop) m->sme_ok = 1;
        else { free(m->W1p); free(m->W2p); free(m->W3p); free(m->Wop); m->W1p = m->W2p = m->W3p = m->Wop = NULL; }
    }
    m->mult1 = malloc(8 * m->h1); memcpy(m->mult1, mult1r, 8 * m->h1);
    m->bias1 = malloc(8 * m->h1); memcpy(m->bias1, bias1r, 8 * m->h1);
    m->mult2 = malloc(8 * m->h2); memcpy(m->mult2, mult2r, 8 * m->h2);
    m->bias2 = malloc(8 * m->h2); memcpy(m->bias2, bias2r, 8 * m->h2);
    m->sw1 = malloc(4 * m->h1); m->sb1 = malloc(4 * m->h1);
    for (uint32_t r = 0; r < m->h1; r++) { m->sw1[r] = (float)m->mult1[r] / 65536.0f; m->sb1[r] = (float)m->bias1[r] / 65536.0f; }
    m->sw2 = malloc(4 * m->h2); m->sb2 = malloc(4 * m->h2);
    for (uint32_t r = 0; r < m->h2; r++) { m->sw2[r] = (float)m->mult2[r] / 65536.0f; m->sb2[r] = (float)m->bias2[r] / 65536.0f; }
    if (m->h3 > 0) {
        m->sw3 = malloc(4 * m->h3); m->sb3 = malloc(4 * m->h3);
        for (uint32_t r = 0; r < m->h3; r++) { m->sw3[r] = (float)m->mult3[r] / 65536.0f; m->sb3[r] = (float)m->bias3[r] / 65536.0f; }
    }
    m->sw_out = malloc(4 * m->nsym); memcpy(m->sw_out, swr, 4 * m->nsym);
    m->b_out = malloc(4 * m->nsym); memcpy(m->b_out, br, 4 * m->nsym);
    m->Eq = malloc((size_t)m->nctx * m->edim); memcpy(m->Eq, Er, (size_t)m->nctx * m->edim);
    m->Pq = malloc((size_t)m->nsym * m->pdim); memcpy(m->Pq, Pr, (size_t)m->nsym * m->pdim);
    m->Rq = malloc((size_t)m->nrid * m->rdim); memcpy(m->Rq, Rr, (size_t)m->nrid * m->rdim);
    m->s_in = malloc(4 * m->nin); memcpy(m->s_in, sinr, 4 * m->nin);
    m->inv_s_in = malloc(4 * m->nin);
    {
        int per_feat = 0;
        for (uint32_t j = 0; j < m->nf; j++) { float d = m->s_in[j] - 0.0625f; if (d > 1e-6f || d < -1e-6f) { per_feat = 1; break; } }
        if (per_feat) { for (uint32_t j = 0; j < m->nin; j++) m->inv_s_in[j] = 1.0f / m->s_in[j]; }
        else { for (uint32_t j = 0; j < m->nin; j++) m->inv_s_in[j] = 16.0f; }
    }
    if (m->rank > 0) {
        uint32_t rk = m->rank, hl = m->hlast_pad;
        int8_t *Vr = (int8_t *)p; p += (size_t)m->nrid * rk * hl;
        int8_t *Ur = (int8_t *)p; p += (size_t)m->nrid * rk * m->nsym;
        int8_t *cr = (int8_t *)p; p += (size_t)m->nrid * m->nsym;
        float *sadr = (float *)p; p += 4 * (size_t)m->nrid * rk;
        float *scr = (float *)p; p += 4 * (size_t)m->nrid;
        m->Vq = malloc((size_t)m->nrid * rk * hl); memcpy(m->Vq, Vr, (size_t)m->nrid * rk * hl);
        m->Uq = malloc((size_t)m->nrid * rk * m->nsym); memcpy(m->Uq, Ur, (size_t)m->nrid * rk * m->nsym);
        m->cq = malloc((size_t)m->nrid * m->nsym); memcpy(m->cq, cr, (size_t)m->nrid * m->nsym);
        m->s_ad = malloc(4 * (size_t)m->nrid * rk); memcpy(m->s_ad, sadr, 4 * (size_t)m->nrid * rk);
        m->sc = malloc(4 * (size_t)m->nrid); memcpy(m->sc, scr, 4 * (size_t)m->nrid);
    }
    return 0;
}
static int model_load(Model *m, const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) return -1;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n <= 0) { fclose(f); return -1; }
    uint8_t *buf = malloc((size_t)n);
    if (fread(buf, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(buf); return -1; }
    fclose(f);
    int rc = model_load_mem(m, buf, (size_t)n);
    free(buf);
    return rc;
}
static void model_free(Model *m) {
    free(m->W1q); free(m->mult1); free(m->bias1); free(m->sw1); free(m->sb1);
    free(m->W2q); free(m->mult2); free(m->bias2); free(m->sw2); free(m->sb2);
    free(m->W3q); free(m->mult3); free(m->bias3); free(m->sw3); free(m->sb3);
    free(m->Woutq); free(m->sw_out); free(m->b_out);
    free(m->W1b); free(m->W2b); free(m->W3b); free(m->Woutb);
    free(m->W1p); free(m->W2p); free(m->W3p); free(m->Wop);
    free(m->Eq); free(m->Pq); free(m->Rq); free(m->s_in); free(m->inv_s_in);
    free(m->Vq); free(m->Uq); free(m->cq); free(m->s_ad); free(m->sc);
    free(m->raw);
    memset(m, 0, sizeof(*m));
}

static inline int32_t dot_i8(const int8_t *a, const int8_t *b, int n) {
#ifdef __ARM_NEON
    int32x4_t a0 = vdupq_n_s32(0), a1 = vdupq_n_s32(0), a2 = vdupq_n_s32(0), a3 = vdupq_n_s32(0);
    int j = 0;
    for (; j + 64 <= n; j += 64) {
        a0 = vdotq_s32(a0, vld1q_s8(a + j), vld1q_s8(b + j));
        a1 = vdotq_s32(a1, vld1q_s8(a + j + 16), vld1q_s8(b + j + 16));
        a2 = vdotq_s32(a2, vld1q_s8(a + j + 32), vld1q_s8(b + j + 32));
        a3 = vdotq_s32(a3, vld1q_s8(a + j + 48), vld1q_s8(b + j + 48));
    }
    for (; j < n; j += 16) a0 = vdotq_s32(a0, vld1q_s8(a + j), vld1q_s8(b + j));
    a0 = vaddq_s32(vaddq_s32(a0, a1), vaddq_s32(a2, a3));
    return vaddvq_s32(a0);
#else
    int32_t acc = 0;
    for (int j = 0; j < n; j++) acc += (int32_t)a[j] * (int32_t)b[j];
    return acc;
#endif
}

static inline void dot4_i8(const int8_t *a, const int8_t *b0, const int8_t *b1, const int8_t *b2, const int8_t *b3, int n, int32_t *out) {
#ifdef __ARM_NEON
    int32x4_t s0 = vdupq_n_s32(0), s1 = vdupq_n_s32(0), s2 = vdupq_n_s32(0), s3 = vdupq_n_s32(0);
    int j = 0;
    for (; j + 16 <= n; j += 16) {
        int8x16_t va = vld1q_s8(a + j);
        s0 = vdotq_s32(s0, va, vld1q_s8(b0 + j));
        s1 = vdotq_s32(s1, va, vld1q_s8(b1 + j));
        s2 = vdotq_s32(s2, va, vld1q_s8(b2 + j));
        s3 = vdotq_s32(s3, va, vld1q_s8(b3 + j));
    }
    out[0] = vaddvq_s32(s0); out[1] = vaddvq_s32(s1); out[2] = vaddvq_s32(s2); out[3] = vaddvq_s32(s3);
#else
    out[0] = dot_i8(a, b0, n); out[1] = dot_i8(a, b1, n); out[2] = dot_i8(a, b2, n); out[3] = dot_i8(a, b3, n);
#endif
}

static inline void dot8_i8(const int8_t *a, const int8_t *b0, const int8_t *b1, const int8_t *b2, const int8_t *b3,
                           const int8_t *b4, const int8_t *b5, const int8_t *b6, const int8_t *b7, int n, int32_t *out) {
#ifdef __ARM_NEON
    int32x4_t s0 = vdupq_n_s32(0), s1 = vdupq_n_s32(0), s2 = vdupq_n_s32(0), s3 = vdupq_n_s32(0);
    int32x4_t s4 = vdupq_n_s32(0), s5 = vdupq_n_s32(0), s6 = vdupq_n_s32(0), s7 = vdupq_n_s32(0);
    int j = 0;
    for (; j + 16 <= n; j += 16) {
        int8x16_t va = vld1q_s8(a + j);
        s0 = vdotq_s32(s0, va, vld1q_s8(b0 + j));
        s1 = vdotq_s32(s1, va, vld1q_s8(b1 + j));
        s2 = vdotq_s32(s2, va, vld1q_s8(b2 + j));
        s3 = vdotq_s32(s3, va, vld1q_s8(b3 + j));
        s4 = vdotq_s32(s4, va, vld1q_s8(b4 + j));
        s5 = vdotq_s32(s5, va, vld1q_s8(b5 + j));
        s6 = vdotq_s32(s6, va, vld1q_s8(b6 + j));
        s7 = vdotq_s32(s7, va, vld1q_s8(b7 + j));
    }
    out[0] = vaddvq_s32(s0); out[1] = vaddvq_s32(s1); out[2] = vaddvq_s32(s2); out[3] = vaddvq_s32(s3);
    out[4] = vaddvq_s32(s4); out[5] = vaddvq_s32(s5); out[6] = vaddvq_s32(s6); out[7] = vaddvq_s32(s7);
#else
    out[0] = dot_i8(a, b0, n); out[1] = dot_i8(a, b1, n); out[2] = dot_i8(a, b2, n); out[3] = dot_i8(a, b3, n);
    out[4] = dot_i8(a, b4, n); out[5] = dot_i8(a, b5, n); out[6] = dot_i8(a, b6, n); out[7] = dot_i8(a, b7, n);
#endif
}

#ifdef __ARM_NEON
static inline void reduce8_i32(int32x4_t s0, int32x4_t s1, int32x4_t s2, int32x4_t s3,
                               int32x4_t s4, int32x4_t s5, int32x4_t s6, int32x4_t s7,
                               int32x4_t *lo, int32x4_t *hi) {
    int32x4_t p01 = vpaddq_s32(s0, s1);
    int32x4_t p23 = vpaddq_s32(s2, s3);
    int32x4_t p45 = vpaddq_s32(s4, s5);
    int32x4_t p67 = vpaddq_s32(s6, s7);
    *lo = vpaddq_s32(p01, p23);
    *hi = vpaddq_s32(p45, p67);
}
static inline void dot8_blocked(const int8_t *x, const int8_t *Wb, uint32_t n16, int32_t *out8) {
    int32x4_t s0 = vdupq_n_s32(0), s1 = s0, s2 = s0, s3 = s0, s4 = s0, s5 = s0, s6 = s0, s7 = s0;
    const int8_t *wp = Wb;
    for (uint32_t jb = 0; jb < n16; jb++) {
        int8x16_t va = vld1q_s8(x + (size_t)jb * 16);
        s0 = vdotq_s32(s0, va, vld1q_s8(wp + 0));
        s1 = vdotq_s32(s1, va, vld1q_s8(wp + 16));
        s2 = vdotq_s32(s2, va, vld1q_s8(wp + 32));
        s3 = vdotq_s32(s3, va, vld1q_s8(wp + 48));
        s4 = vdotq_s32(s4, va, vld1q_s8(wp + 64));
        s5 = vdotq_s32(s5, va, vld1q_s8(wp + 80));
        s6 = vdotq_s32(s6, va, vld1q_s8(wp + 96));
        s7 = vdotq_s32(s7, va, vld1q_s8(wp + 112));
        wp += 128;
    }
    int32x4_t lo, hi;
    reduce8_i32(s0, s1, s2, s3, s4, s5, s6, s7, &lo, &hi);
    vst1q_s32(out8, lo); vst1q_s32(out8 + 4, hi);
}
static inline void dot8_blocked_dual(const int8_t *xh, const int8_t *xl, const int8_t *Wb, uint32_t n16, int32_t *outh, int32_t *outl) {
    int32x4_t h0 = vdupq_n_s32(0), h1 = h0, h2 = h0, h3 = h0, h4 = h0, h5 = h0, h6 = h0, h7 = h0;
    int32x4_t l0 = h0, l1 = h0, l2 = h0, l3 = h0, l4 = h0, l5 = h0, l6 = h0, l7 = h0;
    const int8_t *wp = Wb;
    for (uint32_t jb = 0; jb < n16; jb++) {
        int8x16_t vh = vld1q_s8(xh + (size_t)jb * 16);
        int8x16_t vl = vld1q_s8(xl + (size_t)jb * 16);
        int8x16_t w0 = vld1q_s8(wp + 0), w1 = vld1q_s8(wp + 16), w2 = vld1q_s8(wp + 32), w3 = vld1q_s8(wp + 48);
        int8x16_t w4 = vld1q_s8(wp + 64), w5 = vld1q_s8(wp + 80), w6 = vld1q_s8(wp + 96), w7 = vld1q_s8(wp + 112);
        h0 = vdotq_s32(h0, vh, w0); l0 = vdotq_s32(l0, vl, w0);
        h1 = vdotq_s32(h1, vh, w1); l1 = vdotq_s32(l1, vl, w1);
        h2 = vdotq_s32(h2, vh, w2); l2 = vdotq_s32(l2, vl, w2);
        h3 = vdotq_s32(h3, vh, w3); l3 = vdotq_s32(l3, vl, w3);
        h4 = vdotq_s32(h4, vh, w4); l4 = vdotq_s32(l4, vl, w4);
        h5 = vdotq_s32(h5, vh, w5); l5 = vdotq_s32(l5, vl, w5);
        h6 = vdotq_s32(h6, vh, w6); l6 = vdotq_s32(l6, vl, w6);
        h7 = vdotq_s32(h7, vh, w7); l7 = vdotq_s32(l7, vl, w7);
        wp += 256;
    }
    int32x4_t lo, hi;
    reduce8_i32(h0, h1, h2, h3, h4, h5, h6, h7, &lo, &hi);
    vst1q_s32(outh, lo); vst1q_s32(outh + 4, hi);
    reduce8_i32(l0, l1, l2, l3, l4, l5, l6, l7, &lo, &hi);
    vst1q_s32(outl, lo); vst1q_s32(outl + 4, hi);
}
static inline void act8_relu(const int32_t *a, const float *sw, const float *sb, int8_t *out) {
    const float32x4_t vzero = vdupq_n_f32(0.0f);
    const int32x4_t v127 = vdupq_n_s32(127);
    float32x4_t v0 = vaddq_f32(vmulq_f32(vcvtq_f32_s32(vld1q_s32(a)), vld1q_f32(sw)), vld1q_f32(sb));
    v0 = vmaxq_f32(vzero, v0);
    int32x4_t i0 = vminq_s32(v127, vcvtnq_s32_f32(v0));
    float32x4_t v1 = vaddq_f32(vmulq_f32(vcvtq_f32_s32(vld1q_s32(a + 4)), vld1q_f32(sw + 4)), vld1q_f32(sb + 4));
    v1 = vmaxq_f32(vzero, v1);
    int32x4_t i1 = vminq_s32(v127, vcvtnq_s32_f32(v1));
    vst1_s8(out, vmovn_s16(vcombine_s16(vmovn_s32(i0), vmovn_s32(i1))));
}
static inline void act8_h3(const int32_t *a, const float *sw, const float *sb, int8_t *hi_out, int8_t *lo_out) {
    const float32x4_t vzero = vdupq_n_f32(0.0f);
    const float32x4_t v64f = vdupq_n_f32(64.0f);
    const int32x4_t v16256 = vdupq_n_s32(16256), v64 = vdupq_n_s32(64);
    float32x4_t v0 = vaddq_f32(vmulq_f32(vcvtq_f32_s32(vld1q_s32(a)), vld1q_f32(sw)), vld1q_f32(sb));
    v0 = vmaxq_f32(vzero, v0);
    int32x4_t t0 = vminq_s32(v16256, vcvtnq_s32_f32(vmulq_f32(v0, v64f)));
    int32x4_t hi0 = vshrq_n_s32(vaddq_s32(t0, v64), 7);
    int32x4_t lo0 = vsubq_s32(t0, vshlq_n_s32(hi0, 7));
    float32x4_t v1 = vaddq_f32(vmulq_f32(vcvtq_f32_s32(vld1q_s32(a + 4)), vld1q_f32(sw + 4)), vld1q_f32(sb + 4));
    v1 = vmaxq_f32(vzero, v1);
    int32x4_t t1 = vminq_s32(v16256, vcvtnq_s32_f32(vmulq_f32(v1, v64f)));
    int32x4_t hi1 = vshrq_n_s32(vaddq_s32(t1, v64), 7);
    int32x4_t lo1 = vsubq_s32(t1, vshlq_n_s32(hi1, 7));
    vst1_s8(hi_out, vmovn_s16(vcombine_s16(vmovn_s32(hi0), vmovn_s32(hi1))));
    vst1_s8(lo_out, vmovn_s16(vcombine_s16(vmovn_s32(lo0), vmovn_s32(lo1))));
}
static inline void dot16_blocked(const int8_t *x, const int8_t *Wb, uint32_t n16, int32x4_t out[4]) {
    int32x4_t s[16];
    for (int k = 0; k < 16; k++) s[k] = vdupq_n_s32(0);
    const int8_t *wp = Wb;
    uint32_t jb = 0;
    for (; jb + 2 <= n16; jb += 2) {
        int8x16_t x0 = vld1q_s8(x + (size_t)jb * 16);
        int8x16_t x1 = vld1q_s8(x + (size_t)jb * 16 + 16);
        for (int k = 0; k < 16; k++) s[k] = vdotq_s32(s[k], x0, vld1q_s8(wp + 16 * k));
        for (int k = 0; k < 16; k++) s[k] = vdotq_s32(s[k], x1, vld1q_s8(wp + 256 + 16 * k));
        wp += 512;
    }
    if (jb < n16) {
        int8x16_t x0 = vld1q_s8(x + (size_t)jb * 16);
        for (int k = 0; k < 16; k++) s[k] = vdotq_s32(s[k], x0, vld1q_s8(wp + 16 * k));
    }
    int32x4_t p[8];
    for (int k = 0; k < 8; k++) p[k] = vpaddq_s32(s[2 * k], s[2 * k + 1]);
    for (int k = 0; k < 4; k++) out[k] = vpaddq_s32(p[2 * k], p[2 * k + 1]);
}
static inline void act16_relu(const int32x4_t q[4], const float *sw, const float *sb, int8_t *out) {
    const float32x4_t vzero = vdupq_n_f32(0.0f);
    const int32x4_t v127 = vdupq_n_s32(127);
    int32x4_t i[4];
    for (int h = 0; h < 4; h++) {
        float32x4_t v = vaddq_f32(vmulq_f32(vcvtq_f32_s32(q[h]), vld1q_f32(sw + 4 * h)), vld1q_f32(sb + 4 * h));
        v = vmaxq_f32(vzero, v);
        i[h] = vminq_s32(v127, vcvtnq_s32_f32(v));
    }
    int16x8_t lo16 = vcombine_s16(vmovn_s32(i[0]), vmovn_s32(i[1]));
    int16x8_t hi16 = vcombine_s16(vmovn_s32(i[2]), vmovn_s32(i[3]));
    vst1q_s8(out, vcombine_s8(vmovn_s16(lo16), vmovn_s16(hi16)));
}
static inline void act16_h3(const int32x4_t q[4], const float *sw, const float *sb, int8_t *hi_out, int8_t *lo_out) {
    const float32x4_t vzero = vdupq_n_f32(0.0f);
    const float32x4_t v64f = vdupq_n_f32(64.0f);
    const int32x4_t v16256 = vdupq_n_s32(16256), v64 = vdupq_n_s32(64);
    int32x4_t hi[4], lo[4];
    for (int h = 0; h < 4; h++) {
        float32x4_t v = vaddq_f32(vmulq_f32(vcvtq_f32_s32(q[h]), vld1q_f32(sw + 4 * h)), vld1q_f32(sb + 4 * h));
        v = vmaxq_f32(vzero, v);
        int32x4_t t = vminq_s32(v16256, vcvtnq_s32_f32(vmulq_f32(v, v64f)));
        hi[h] = vshrq_n_s32(vaddq_s32(t, v64), 7);
        lo[h] = vsubq_s32(t, vshlq_n_s32(hi[h], 7));
    }
    int16x8_t hlo = vcombine_s16(vmovn_s32(hi[0]), vmovn_s32(hi[1]));
    int16x8_t hhi = vcombine_s16(vmovn_s32(hi[2]), vmovn_s32(hi[3]));
    vst1q_s8(hi_out, vcombine_s8(vmovn_s16(hlo), vmovn_s16(hhi)));
    int16x8_t llo = vcombine_s16(vmovn_s32(lo[0]), vmovn_s32(lo[1]));
    int16x8_t lhi = vcombine_s16(vmovn_s32(lo[2]), vmovn_s32(lo[3]));
    vst1q_s8(lo_out, vcombine_s8(vmovn_s16(llo), vmovn_s16(lhi)));
}
#endif

static inline float fast_exp_neg(float x) {
    if (x > 16.0f) return 0.0f;
    float y = x * 1.4426950408889634f;
    int i = (int)y;
    float f = y - (float)i;
    static float tab[65]; static int init = 0;
    if (!init) { for (int k = 0; k <= 64; k++) tab[k] = exp2f(-(float)k / 64.0f); init = 1; }
    float fi = f * 64.0f; int j = (int)fi; float fr = fi - (float)j;
    float p = tab[j] + fr * (tab[j + 1] - tab[j]);
    uint32_t bits = (uint32_t)(127 - i) << 23;
    float scale; memcpy(&scale, &bits, 4);
    return p * scale;
}

typedef struct {
    int nsym; int ngroups;
    float *W; int wdim;
    int nsym_pad;
    float hf[512];
    uint32_t nz[512];
    int nnz;
} AdaptState;

static inline void mlp_prep_input(const Model *m, const float *f, uint32_t ctx, uint32_t psym, uint32_t rid, int8_t *xq) {
#ifdef __ARM_NEON
    vst1q_s8(xq + m->nin_pad - 16, vdupq_n_s8(0));
#else
    for (uint32_t j2 = m->nin; j2 < m->nin_pad; j2++) xq[j2] = 0;
#endif
    uint32_t j = 0;
#ifdef __ARM_NEON
    {
        const int32x4_t vlo = vdupq_n_s32(-127), vhi = vdupq_n_s32(127);
        for (; j + 4 <= m->nf; j += 4) {
            int32x4_t vi = vcvtnq_s32_f32(vmulq_f32(vld1q_f32(f + j), vld1q_f32(m->inv_s_in + j)));
            vi = vmaxq_s32(vlo, vminq_s32(vhi, vi));
            int16x4_t v16s = vmovn_s32(vi);
            int8x8_t v8 = vmovn_s16(vcombine_s16(v16s, v16s));
            vst1_lane_s32((int32_t *)(xq + j), vreinterpret_s32_s8(v8), 0);
        }
    }
#endif
    for (; j < m->nf; j++) {
        int v = (int)lrintf(f[j] * m->inv_s_in[j]);
        if (v < -127) v = -127; if (v > 127) v = 127;
        xq[j] = (int8_t)v;
    }
    const int8_t *eq = m->Eq + (size_t)ctx * m->edim;
    for (uint32_t d = 0; d < m->edim; d++) xq[m->nf + d] = eq[d];
    const int8_t *pq = m->Pq + (size_t)psym * m->pdim;
    for (uint32_t d = 0; d < m->pdim; d++) xq[m->nf + m->edim + d] = pq[d];
    const int8_t *rq = m->Rq + (size_t)rid * m->rdim;
    for (uint32_t d = 0; d < m->rdim; d++) xq[m->nf + m->edim + m->pdim + d] = rq[d];
}

static inline void mlp_logits_xq(const Model *m, const int8_t *xq, float *logits, int8_t *hlast_out, uint32_t *hlast_pad_out) {
    int8_t h1q[512], h2q[512], h3q[512], h3lo[512];
    const int8_t *hlast = NULL; uint32_t hlast_pad = 0;
#ifdef __ARM_NEON
    {
        const float32x4_t vzero = vdupq_n_f32(0.0f);
        uint32_t r = 0;
        const uint32_t n16_1 = m->nin_pad / 16;
        const size_t gs1 = (size_t)n16_1 * 256;
        vst1q_s8(h1q + m->h1_pad - 16, vdupq_n_s8(0));
        for (; r + 16 <= m->h1; r += 16) {
            int32x4_t q[4];
            dot16_blocked(xq, m->W1b + (size_t)(r / 16) * gs1, n16_1, q);
            act16_relu(q, m->sw1 + r, m->sb1 + r, h1q + r);
        }
        for (; r + 4 <= m->h1; r += 4) {
            int32_t a[4];
            dot4_i8(xq, m->W1q + (size_t)(r + 0) * m->nin_pad, m->W1q + (size_t)(r + 1) * m->nin_pad,
                    m->W1q + (size_t)(r + 2) * m->nin_pad, m->W1q + (size_t)(r + 3) * m->nin_pad, (int)m->nin_pad, a);
            float32x4_t vv = vaddq_f32(vmulq_f32(vcvtq_f32_s32(vld1q_s32(a)), vld1q_f32(m->sw1 + r)), vld1q_f32(m->sb1 + r));
            vv = vmaxq_f32(vzero, vv);
            int32x4_t vi = vminq_s32(vdupq_n_s32(127), vcvtnq_s32_f32(vv));
            int16x4_t v16 = vmovn_s32(vi);
            int8x8_t v8 = vmovn_s16(vcombine_s16(v16, v16));
            vst1_lane_s32((int32_t *)(h1q + r), vreinterpret_s32_s8(v8), 0);
        }
        for (; r < m->h1; r++) {
            int32_t acc = dot_i8(xq, m->W1q + (size_t)r * m->nin_pad, (int)m->nin_pad);
            float v = (float)acc * m->sw1[r] + m->sb1[r];
            int iv = (int)lrintf(v); if (iv < 0) iv = 0; if (iv > 127) iv = 127;
            h1q[r] = (int8_t)iv;
        }
        r = 0;
        const uint32_t n16_2 = m->h1_pad / 16;
        const size_t gs2 = (size_t)n16_2 * 256;
        vst1q_s8(h2q + m->h2_pad - 16, vdupq_n_s8(0));
        for (; r + 16 <= m->h2; r += 16) {
            int32x4_t q[4];
            dot16_blocked(h1q, m->W2b + (size_t)(r / 16) * gs2, n16_2, q);
            act16_relu(q, m->sw2 + r, m->sb2 + r, h2q + r);
        }
        for (; r + 4 <= m->h2; r += 4) {
            int32_t a[4];
            dot4_i8(h1q, m->W2q + (size_t)(r + 0) * m->h1_pad, m->W2q + (size_t)(r + 1) * m->h1_pad,
                    m->W2q + (size_t)(r + 2) * m->h1_pad, m->W2q + (size_t)(r + 3) * m->h1_pad, (int)m->h1_pad, a);
            float32x4_t vv = vaddq_f32(vmulq_f32(vcvtq_f32_s32(vld1q_s32(a)), vld1q_f32(m->sw2 + r)), vld1q_f32(m->sb2 + r));
            vv = vmaxq_f32(vzero, vv);
            int32x4_t vi = vminq_s32(vdupq_n_s32(127), vcvtnq_s32_f32(vv));
            int16x4_t v16 = vmovn_s32(vi);
            int8x8_t v8 = vmovn_s16(vcombine_s16(v16, v16));
            vst1_lane_s32((int32_t *)(h2q + r), vreinterpret_s32_s8(v8), 0);
        }
        for (; r < m->h2; r++) {
            int32_t acc = dot_i8(h1q, m->W2q + (size_t)r * m->h1_pad, (int)m->h1_pad);
            float v = (float)acc * m->sw2[r] + m->sb2[r];
            int iv = (int)lrintf(v); if (iv < 0) iv = 0; if (iv > 127) iv = 127;
            h2q[r] = (int8_t)iv;
        }
        hlast = h2q; hlast_pad = m->h2_pad;
        if (m->h3 > 0) {
            r = 0;
            const uint32_t n16_3 = m->h2_pad / 16;
            const size_t gs3 = (size_t)n16_3 * 256;
            vst1q_s8(h3q + m->h3_pad - 16, vdupq_n_s8(0));
            vst1q_s8(h3lo + m->h3_pad - 16, vdupq_n_s8(0));
            for (; r + 16 <= m->h3; r += 16) {
                int32x4_t q[4];
                dot16_blocked(h2q, m->W3b + (size_t)(r / 16) * gs3, n16_3, q);
                act16_h3(q, m->sw3 + r, m->sb3 + r, h3q + r, h3lo + r);
            }
            for (; r + 4 <= m->h3; r += 4) {
                int32_t a[4];
                dot4_i8(h2q, m->W3q + (size_t)(r + 0) * m->h2_pad, m->W3q + (size_t)(r + 1) * m->h2_pad,
                        m->W3q + (size_t)(r + 2) * m->h2_pad, m->W3q + (size_t)(r + 3) * m->h2_pad, (int)m->h2_pad, a);
                float32x4_t vv = vaddq_f32(vmulq_f32(vcvtq_f32_s32(vld1q_s32(a)), vld1q_f32(m->sw3 + r)), vld1q_f32(m->sb3 + r));
                vv = vmaxq_f32(vzero, vv);
                int32x4_t v16 = vminq_s32(vdupq_n_s32(16256), vcvtnq_s32_f32(vmulq_f32(vv, vdupq_n_f32(64.0f))));
                int32x4_t vhi = vshrq_n_s32(vaddq_s32(v16, vdupq_n_s32(64)), 7);
                int32x4_t vlo = vsubq_s32(v16, vshlq_n_s32(vhi, 7));
                int16x4_t h16 = vmovn_s32(vhi);
                int8x8_t h8 = vmovn_s16(vcombine_s16(h16, h16));
                vst1_lane_s32((int32_t *)(h3q + r), vreinterpret_s32_s8(h8), 0);
                int16x4_t l16 = vmovn_s32(vlo);
                int8x8_t l8 = vmovn_s16(vcombine_s16(l16, l16));
                vst1_lane_s32((int32_t *)(h3lo + r), vreinterpret_s32_s8(l8), 0);
            }
            for (; r < m->h3; r++) {
                int32_t acc = dot_i8(h2q, m->W3q + (size_t)r * m->h2_pad, (int)m->h2_pad);
                float v = (float)acc * m->sw3[r] + m->sb3[r];
                if (v < 0.0f) v = 0.0f;
                int iv = (int)lrintf(v * 64.0f); if (iv > 16256) iv = 16256;
                int hi = (iv + 64) >> 7; int lo = iv - 128 * hi;
                h3q[r] = (int8_t)hi; h3lo[r] = (int8_t)lo;
            }
            hlast = h3q; hlast_pad = m->h3_pad;
        }
        const int use_lo = (m->h3 > 0);
        const float32x4_t v128inv = vdupq_n_f32(1.0f / 128.0f);
        const uint32_t n16_o = hlast_pad / 16;
        const size_t gs_o = (size_t)n16_o * 256;
        r = 0;
        if (use_lo) {
            for (; r + 8 <= m->nsym; r += 8) {
                int32_t a[8], al[8];
                const int8_t *wb = m->Woutb + (size_t)(r / 16) * gs_o + (size_t)(r % 16) * 16;
                dot8_blocked_dual(hlast, h3lo, wb, n16_o, a, al);
                for (int h = 0; h < 8; h += 4) {
                    float32x4_t vsw = vld1q_f32(m->sw_out + r + h);
                    float32x4_t vsw2 = vaddq_f32(vsw, vsw);
                    float32x4_t vl = vaddq_f32(vmulq_f32(vcvtq_f32_s32(vld1q_s32(a + h)), vsw2), vld1q_f32(m->b_out + r + h));
                    vl = vaddq_f32(vl, vmulq_f32(vcvtq_f32_s32(vld1q_s32(al + h)), vmulq_f32(vsw2, v128inv)));
                    vst1q_f32(logits + r + h, vl);
                }
            }
        } else {
            for (; r + 16 <= m->nsym; r += 16) {
                int32x4_t q[4];
                dot16_blocked(hlast, m->Woutb + (size_t)(r / 16) * gs_o, n16_o, q);
                for (int h = 0; h < 4; h++) {
                    float32x4_t vsw = vld1q_f32(m->sw_out + r + 4 * h);
                    float32x4_t vl = vaddq_f32(vmulq_f32(vcvtq_f32_s32(q[h]), vsw), vld1q_f32(m->b_out + r + 4 * h));
                    vst1q_f32(logits + r + 4 * h, vl);
                }
            }
        }
        for (; r + 4 <= m->nsym; r += 4) {
            int32_t a[4];
            dot4_i8(hlast, m->Woutq + (size_t)(r + 0) * hlast_pad, m->Woutq + (size_t)(r + 1) * hlast_pad,
                    m->Woutq + (size_t)(r + 2) * hlast_pad, m->Woutq + (size_t)(r + 3) * hlast_pad, (int)hlast_pad, a);
            int32_t al[4];
            if (use_lo) dot4_i8(h3lo, m->Woutq + (size_t)(r + 0) * hlast_pad, m->Woutq + (size_t)(r + 1) * hlast_pad,
                    m->Woutq + (size_t)(r + 2) * hlast_pad, m->Woutq + (size_t)(r + 3) * hlast_pad, (int)hlast_pad, al);
            float32x4_t vsw = vld1q_f32(m->sw_out + r);
            float32x4_t vsw2 = use_lo ? vaddq_f32(vsw, vsw) : vsw;
            float32x4_t vl = vaddq_f32(vmulq_f32(vcvtq_f32_s32(vld1q_s32(a)), vsw2), vld1q_f32(m->b_out + r));
            if (use_lo) vl = vaddq_f32(vl, vmulq_f32(vcvtq_f32_s32(vld1q_s32(al)), vmulq_f32(vsw2, v128inv)));
            vst1q_f32(logits + r, vl);
        }
        for (; r < m->nsym; r++) {
            int32_t acc = dot_i8(hlast, m->Woutq + (size_t)r * hlast_pad, (int)hlast_pad);
            float sw2 = use_lo ? m->sw_out[r] * 2.0f : m->sw_out[r];
            float lv = (float)acc * sw2 + m->b_out[r];
            if (use_lo) { int32_t acl = dot_i8(h3lo, m->Woutq + (size_t)r * hlast_pad, (int)hlast_pad); lv += (float)acl * (sw2 * (1.0f / 128.0f)); }
            logits[r] = lv;
        }
        goto after_logits;
    }
#endif
    for (uint32_t r = 0; r < m->h1; r++) {
        int32_t acc = dot_i8(xq, m->W1q + (size_t)r * m->nin_pad, (int)m->nin_pad);
        float v = (float)acc * m->sw1[r] + m->sb1[r];
        int iv = (int)lrintf(v); if (iv < 0) iv = 0; if (iv > 127) iv = 127;
        h1q[r] = (int8_t)iv;
    }
    for (uint32_t j2 = m->h1; j2 < m->h1_pad; j2++) h1q[j2] = 0;
    for (uint32_t r = 0; r < m->h2; r++) {
        int32_t acc = dot_i8(h1q, m->W2q + (size_t)r * m->h1_pad, (int)m->h1_pad);
        float v = (float)acc * m->sw2[r] + m->sb2[r];
        int iv = (int)lrintf(v); if (iv < 0) iv = 0; if (iv > 127) iv = 127;
        h2q[r] = (int8_t)iv;
    }
    for (uint32_t j2 = m->h2; j2 < m->h2_pad; j2++) h2q[j2] = 0;
    hlast = h2q; hlast_pad = m->h2_pad;
    if (m->h3 > 0) {
        for (uint32_t r = 0; r < m->h3; r++) {
            int32_t acc = dot_i8(h2q, m->W3q + (size_t)r * m->h2_pad, (int)m->h2_pad);
            float v = (float)acc * m->sw3[r] + m->sb3[r];
            if (v < 0.0f) v = 0.0f;
            int iv = (int)lrintf(v * 64.0f); if (iv > 16256) iv = 16256;
            int hi = (iv + 64) >> 7; int lo = iv - 128 * hi;
            h3q[r] = (int8_t)hi; h3lo[r] = (int8_t)lo;
        }
        for (uint32_t j2 = m->h3; j2 < m->h3_pad; j2++) { h3q[j2] = 0; h3lo[j2] = 0; }
        hlast = h3q; hlast_pad = m->h3_pad;
    }
    for (uint32_t r = 0; r < m->nsym; r++) {
        int32_t acc = dot_i8(hlast, m->Woutq + (size_t)r * hlast_pad, (int)hlast_pad);
        int ulo = (m->h3 > 0);
        float sw2 = ulo ? m->sw_out[r] * 2.0f : m->sw_out[r];
        float lv = (float)acc * sw2 + m->b_out[r];
        if (ulo) { int32_t acl = dot_i8(h3lo, m->Woutq + (size_t)r * hlast_pad, (int)hlast_pad); lv += (float)acl * (sw2 * (1.0f / 128.0f)); }
        logits[r] = lv;
    }
after_logits:;
    memcpy(hlast_out, hlast, hlast_pad);
    *hlast_pad_out = hlast_pad;
}

static inline void mlp_logits(const Model *m, const float *f, uint32_t ctx, uint32_t psym, uint32_t rid, float *logits, int8_t *hlast_out, uint32_t *hlast_pad_out) {
    int8_t xq[256];
    mlp_prep_input(m, f, ctx, psym, rid, xq);
    mlp_logits_xq(m, xq, logits, hlast_out, hlast_pad_out);
}

static inline void mlp_post(const Model *m, float *logits, const int8_t *hlast, const float *bias, AdaptState *ad, uint32_t ad_group, uint32_t rid, uint32_t *pref) {
#ifdef SF_PROFILE
    double _pt1 = prof_now();
#endif
    if (ad && ad->W) {
        const int wdim = ad->wdim;
        int nnz = 0;
        for (int k = 0; k < wdim; k++) {
            int8_t hv = hlast[k];
            ad->hf[k] = (float)hv;
            ad->nz[nnz] = (uint32_t)k;
            nnz += (hv != 0);
        }
        ad->nnz = nnz;
        const int nsp = ad->nsym_pad;
        const float *Wg = ad->W + (size_t)ad_group * (size_t)wdim * (size_t)nsp;
        const uint32_t *nz = ad->nz;
        const float *hf = ad->hf;
        uint32_t r = 0;
#ifdef __ARM_NEON
        for (; r + 32 <= m->nsym; r += 32) {
            float32x4_t a0 = vdupq_n_f32(0.0f), a1 = a0, a2 = a0, a3 = a0, a4 = a0, a5 = a0, a6 = a0, a7 = a0;
            for (int i = 0; i < nnz; i++) {
                uint32_t k = nz[i];
                float32x4_t vh = vdupq_n_f32(hf[k]);
                const float *wp = Wg + (size_t)k * (size_t)nsp + r;
                a0 = vaddq_f32(a0, vmulq_f32(vld1q_f32(wp + 0), vh));
                a1 = vaddq_f32(a1, vmulq_f32(vld1q_f32(wp + 4), vh));
                a2 = vaddq_f32(a2, vmulq_f32(vld1q_f32(wp + 8), vh));
                a3 = vaddq_f32(a3, vmulq_f32(vld1q_f32(wp + 12), vh));
                a4 = vaddq_f32(a4, vmulq_f32(vld1q_f32(wp + 16), vh));
                a5 = vaddq_f32(a5, vmulq_f32(vld1q_f32(wp + 20), vh));
                a6 = vaddq_f32(a6, vmulq_f32(vld1q_f32(wp + 24), vh));
                a7 = vaddq_f32(a7, vmulq_f32(vld1q_f32(wp + 28), vh));
            }
            vst1q_f32(logits + r + 0, vaddq_f32(vld1q_f32(logits + r + 0), a0));
            vst1q_f32(logits + r + 4, vaddq_f32(vld1q_f32(logits + r + 4), a1));
            vst1q_f32(logits + r + 8, vaddq_f32(vld1q_f32(logits + r + 8), a2));
            vst1q_f32(logits + r + 12, vaddq_f32(vld1q_f32(logits + r + 12), a3));
            vst1q_f32(logits + r + 16, vaddq_f32(vld1q_f32(logits + r + 16), a4));
            vst1q_f32(logits + r + 20, vaddq_f32(vld1q_f32(logits + r + 20), a5));
            vst1q_f32(logits + r + 24, vaddq_f32(vld1q_f32(logits + r + 24), a6));
            vst1q_f32(logits + r + 28, vaddq_f32(vld1q_f32(logits + r + 28), a7));
        }
        for (; r + 16 <= m->nsym; r += 16) {
            float32x4_t a0 = vdupq_n_f32(0.0f), a1 = a0, a2 = a0, a3 = a0;
            for (int i = 0; i < nnz; i++) {
                uint32_t k = nz[i];
                float32x4_t vh = vdupq_n_f32(hf[k]);
                const float *wp = Wg + (size_t)k * (size_t)nsp + r;
                a0 = vaddq_f32(a0, vmulq_f32(vld1q_f32(wp + 0), vh));
                a1 = vaddq_f32(a1, vmulq_f32(vld1q_f32(wp + 4), vh));
                a2 = vaddq_f32(a2, vmulq_f32(vld1q_f32(wp + 8), vh));
                a3 = vaddq_f32(a3, vmulq_f32(vld1q_f32(wp + 12), vh));
            }
            vst1q_f32(logits + r + 0, vaddq_f32(vld1q_f32(logits + r + 0), a0));
            vst1q_f32(logits + r + 4, vaddq_f32(vld1q_f32(logits + r + 4), a1));
            vst1q_f32(logits + r + 8, vaddq_f32(vld1q_f32(logits + r + 8), a2));
            vst1q_f32(logits + r + 12, vaddq_f32(vld1q_f32(logits + r + 12), a3));
        }
        for (; r + 4 <= m->nsym; r += 4) {
            float32x4_t a0 = vdupq_n_f32(0.0f);
            for (int i = 0; i < nnz; i++) {
                uint32_t k = nz[i];
                float32x4_t vh = vdupq_n_f32(hf[k]);
                const float *wp = Wg + (size_t)k * (size_t)nsp + r;
                a0 = vaddq_f32(a0, vmulq_f32(vld1q_f32(wp), vh));
            }
            vst1q_f32(logits + r, vaddq_f32(vld1q_f32(logits + r), a0));
        }
#endif
        for (; r < m->nsym; r++) {
            float d = 0.0f;
            for (int i = 0; i < nnz; i++) { uint32_t k = nz[i]; d += Wg[(size_t)k * (size_t)nsp + r] * hf[k]; }
            logits[r] += d;
        }
    }
#ifdef SF_PROFILE
    double _pt2 = prof_now(); p_mlp_ad_fwd += _pt2 - _pt1;
#endif
    if (m->rank > 0) {
        int32_t zq[32];
        const int8_t *Vr = m->Vq + (size_t)rid * m->rank * m->hlast_pad;
        for (uint32_t k = 0; k < m->rank; k++) zq[k] = dot_i8(hlast, Vr + (size_t)k * m->hlast_pad, (int)m->hlast_pad);
        float zf[32];
        for (uint32_t k = 0; k < m->rank; k++) zf[k] = (float)zq[k] * m->s_ad[(size_t)rid * m->rank + k];
        const int8_t *Ur = m->Uq + (size_t)rid * m->rank * m->nsym;
        const int8_t *cr = m->cq + (size_t)rid * m->nsym;
        float cs = m->sc[rid];
        for (uint32_t r = 0; r < m->nsym; r++) {
            float d = (float)cr[r] * cs;
            for (uint32_t k = 0; k < m->rank; k++) d += zf[k] * (float)Ur[(size_t)k * m->nsym + r];
            logits[r] += d;
        }
    }
#ifdef SF_PROFILE
    double _pt3 = prof_now(); p_mlp_rank += _pt3 - _pt2;
#endif
    float mx = -1e30f;
    uint32_t r = 0;
#ifdef __ARM_NEON
    {
        float32x4_t vmx0 = vdupq_n_f32(-1e30f), vmx1 = vmx0, vmx2 = vmx0, vmx3 = vmx0;
        if (bias) {
            for (; r + 16 <= m->nsym; r += 16) {
                float32x4_t v0 = vaddq_f32(vld1q_f32(logits + r), vld1q_f32(bias + r));
                float32x4_t v1 = vaddq_f32(vld1q_f32(logits + r + 4), vld1q_f32(bias + r + 4));
                float32x4_t v2 = vaddq_f32(vld1q_f32(logits + r + 8), vld1q_f32(bias + r + 8));
                float32x4_t v3 = vaddq_f32(vld1q_f32(logits + r + 12), vld1q_f32(bias + r + 12));
                vst1q_f32(logits + r, v0); vst1q_f32(logits + r + 4, v1);
                vst1q_f32(logits + r + 8, v2); vst1q_f32(logits + r + 12, v3);
                vmx0 = vmaxq_f32(vmx0, v0); vmx1 = vmaxq_f32(vmx1, v1);
                vmx2 = vmaxq_f32(vmx2, v2); vmx3 = vmaxq_f32(vmx3, v3);
            }
            for (; r + 4 <= m->nsym; r += 4) {
                float32x4_t vl = vaddq_f32(vld1q_f32(logits + r), vld1q_f32(bias + r));
                vst1q_f32(logits + r, vl);
                vmx0 = vmaxq_f32(vmx0, vl);
            }
        } else {
            for (; r + 16 <= m->nsym; r += 16) {
                vmx0 = vmaxq_f32(vmx0, vld1q_f32(logits + r));
                vmx1 = vmaxq_f32(vmx1, vld1q_f32(logits + r + 4));
                vmx2 = vmaxq_f32(vmx2, vld1q_f32(logits + r + 8));
                vmx3 = vmaxq_f32(vmx3, vld1q_f32(logits + r + 12));
            }
            for (; r + 4 <= m->nsym; r += 4) vmx0 = vmaxq_f32(vmx0, vld1q_f32(logits + r));
        }
        vmx0 = vmaxq_f32(vmaxq_f32(vmx0, vmx1), vmaxq_f32(vmx2, vmx3));
        mx = vmaxvq_f32(vmx0);
    }
#endif
    if (bias) { for (; r < m->nsym; r++) { logits[r] += bias[r]; if (logits[r] > mx) mx = logits[r]; } }
    else { for (; r < m->nsym; r++) if (logits[r] > mx) mx = logits[r]; }
    float sum = 0;
#ifdef __ARM_NEON
    {
        const float32x4_t vmxv = vdupq_n_f32(mx);
        const float32x4_t vlog2e = vdupq_n_f32(1.4426950408889634f);
        const float32x4_t vzero = vdupq_n_f32(0.0f), v16f = vdupq_n_f32(16.0f);
        const float32x4_t c0 = vdupq_n_f32(1.0f), c1 = vdupq_n_f32(-0.6931471805599453f);
        const float32x4_t c2 = vdupq_n_f32(0.2402265069591007f), c3 = vdupq_n_f32(-0.05550410866482158f);
        const float32x4_t c4 = vdupq_n_f32(0.009618129107628477f);
        const int32x4_t v127 = vdupq_n_s32(127);
        float32x4_t vsum = vdupq_n_f32(0.0f);
        r = 0;
        for (; r + 8 <= m->nsym; r += 8) {
            float32x4_t vx0 = vmulq_f32(vsubq_f32(vmxv, vld1q_f32(logits + r)), vlog2e);
            float32x4_t vx1 = vmulq_f32(vsubq_f32(vmxv, vld1q_f32(logits + r + 4)), vlog2e);
            vx0 = vminq_f32(v16f, vx0);
            vx1 = vminq_f32(v16f, vx1);
            int32x4_t vi0 = vcvtq_s32_f32(vx0), vi1 = vcvtq_s32_f32(vx1);
            float32x4_t vf0 = vsubq_f32(vx0, vcvtq_f32_s32(vi0));
            float32x4_t vf1 = vsubq_f32(vx1, vcvtq_f32_s32(vi1));
            float32x4_t vp0 = vaddq_f32(c3, vmulq_f32(vf0, c4));
            float32x4_t vp1 = vaddq_f32(c3, vmulq_f32(vf1, c4));
            vp0 = vaddq_f32(c2, vmulq_f32(vf0, vp0));
            vp1 = vaddq_f32(c2, vmulq_f32(vf1, vp1));
            vp0 = vaddq_f32(c1, vmulq_f32(vf0, vp0));
            vp1 = vaddq_f32(c1, vmulq_f32(vf1, vp1));
            vp0 = vaddq_f32(c0, vmulq_f32(vf0, vp0));
            vp1 = vaddq_f32(c0, vmulq_f32(vf1, vp1));
            float32x4_t vsc0 = vreinterpretq_f32_s32(vshlq_n_s32(vsubq_s32(v127, vi0), 23));
            float32x4_t vsc1 = vreinterpretq_f32_s32(vshlq_n_s32(vsubq_s32(v127, vi1), 23));
            float32x4_t ve0 = vmulq_f32(vp0, vsc0);
            float32x4_t ve1 = vmulq_f32(vp1, vsc1);
            vst1q_f32(logits + r, ve0);
            vst1q_f32(logits + r + 4, ve1);
            vsum = vaddq_f32(vsum, ve0);
            vsum = vaddq_f32(vsum, ve1);
        }
        for (; r + 4 <= m->nsym; r += 4) {
            float32x4_t vx = vmulq_f32(vsubq_f32(vmxv, vld1q_f32(logits + r)), vlog2e);
            vx = vminq_f32(v16f, vx);
            int32x4_t vi = vcvtq_s32_f32(vx);
            float32x4_t vf = vsubq_f32(vx, vcvtq_f32_s32(vi));
            float32x4_t vp = vaddq_f32(c3, vmulq_f32(vf, c4));
            vp = vaddq_f32(c2, vmulq_f32(vf, vp));
            vp = vaddq_f32(c1, vmulq_f32(vf, vp));
            vp = vaddq_f32(c0, vmulq_f32(vf, vp));
            float32x4_t vsc = vreinterpretq_f32_s32(vshlq_n_s32(vsubq_s32(v127, vi), 23));
            float32x4_t ve = vmulq_f32(vp, vsc);
            vst1q_f32(logits + r, ve);
            vsum = vaddq_f32(vsum, ve);
        }
        sum = vaddvq_f32(vsum);
    }
#endif
    for (; r < m->nsym; r++) {
        float x = (mx - logits[r]) * 1.4426950408889634f;
        if (x < 0) x = 0; if (x > 16) x = 16;
        int i = (int)x; float fr = x - (float)i;
        float p = 1.0f + fr * (-0.6931471805599453f + fr * (0.2402265069591007f + fr * (-0.05550410866482158f + fr * 0.009618129107628477f)));
        uint32_t bits = (uint32_t)(127 - i) << 23;
        float sc; memcpy(&sc, &bits, 4);
        float ev = p * sc;
        logits[r] = ev; sum += ev;
    }
    float scale = 1048576.0f / sum;
    uint32_t acc = 0;
    pref[0] = 0;
    r = 0;
#ifdef __ARM_NEON
    {
        const float32x4_t vscale = vdupq_n_f32(scale), vhalf = vdupq_n_f32(0.5f);
        const uint32x4_t vone = vdupq_n_u32(1);
        const uint32x4_t vzero = vdupq_n_u32(0);
        uint32_t off = 0;
        for (; r + 16 <= m->nsym; r += 16) {
            uint32x4_t vq0 = vcvtq_u32_f32(vaddq_f32(vmulq_f32(vld1q_f32(logits + r + 0), vscale), vhalf));
            uint32x4_t vq1 = vcvtq_u32_f32(vaddq_f32(vmulq_f32(vld1q_f32(logits + r + 4), vscale), vhalf));
            uint32x4_t vq2 = vcvtq_u32_f32(vaddq_f32(vmulq_f32(vld1q_f32(logits + r + 8), vscale), vhalf));
            uint32x4_t vq3 = vcvtq_u32_f32(vaddq_f32(vmulq_f32(vld1q_f32(logits + r + 12), vscale), vhalf));
            vq0 = vmaxq_u32(vq0, vone); vq1 = vmaxq_u32(vq1, vone);
            vq2 = vmaxq_u32(vq2, vone); vq3 = vmaxq_u32(vq3, vone);
            uint32x4_t t0 = vaddq_u32(vq0, vextq_u32(vzero, vq0, 3));
            uint32x4_t t1 = vaddq_u32(vq1, vextq_u32(vzero, vq1, 3));
            uint32x4_t t2 = vaddq_u32(vq2, vextq_u32(vzero, vq2, 3));
            uint32x4_t t3 = vaddq_u32(vq3, vextq_u32(vzero, vq3, 3));
            t0 = vaddq_u32(t0, vextq_u32(vzero, t0, 2));
            t1 = vaddq_u32(t1, vextq_u32(vzero, t1, 2));
            t2 = vaddq_u32(t2, vextq_u32(vzero, t2, 2));
            t3 = vaddq_u32(t3, vextq_u32(vzero, t3, 2));
            uint32_t o0 = off;
            uint32_t o1 = o0 + vgetq_lane_u32(t0, 3);
            uint32_t o2 = o1 + vgetq_lane_u32(t1, 3);
            uint32_t o3 = o2 + vgetq_lane_u32(t2, 3);
            off = o3 + vgetq_lane_u32(t3, 3);
            vst1q_u32(pref + r + 0, vaddq_u32(vextq_u32(vzero, t0, 3), vdupq_n_u32(o0)));
            vst1q_u32(pref + r + 4, vaddq_u32(vextq_u32(vzero, t1, 3), vdupq_n_u32(o1)));
            vst1q_u32(pref + r + 8, vaddq_u32(vextq_u32(vzero, t2, 3), vdupq_n_u32(o2)));
            vst1q_u32(pref + r + 12, vaddq_u32(vextq_u32(vzero, t3, 3), vdupq_n_u32(o3)));
        }
        for (; r + 4 <= m->nsym; r += 4) {
            uint32x4_t vq = vcvtq_u32_f32(vaddq_f32(vmulq_f32(vld1q_f32(logits + r), vscale), vhalf));
            vq = vmaxq_u32(vq, vone);
            uint32x4_t t = vaddq_u32(vq, vextq_u32(vzero, vq, 3));
            t = vaddq_u32(t, vextq_u32(vzero, t, 2));
            uint32_t o = off;
            off = o + vgetq_lane_u32(t, 3);
            vst1q_u32(pref + r, vaddq_u32(vextq_u32(vzero, t, 3), vdupq_n_u32(o)));
        }
        acc = off;
        pref[r] = acc;
    }
#endif
    for (; r < m->nsym; r++) {
        uint32_t v = (uint32_t)(logits[r] * scale + 0.5f); if (v < 1) v = 1;
        acc += v; pref[r + 1] = acc;
    }
#ifdef SF_PROFILE
    p_mlp_soft += prof_now() - _pt3;
#endif
}

static inline void mlp_probs(const Model *m, const float *f, uint32_t ctx, uint32_t psym, uint32_t rid, uint32_t *pref, const float *bias, AdaptState *ad, uint32_t ad_group) {
    float logits[256];
    int8_t hlast[512]; uint32_t hlast_pad = 0;
#ifdef SF_PROFILE
    double _pt0 = prof_now();
#endif
    mlp_logits(m, f, ctx, psym, rid, logits, hlast, &hlast_pad);
#ifdef SF_PROFILE
    p_mlp_logits += prof_now() - _pt0;
#endif
    mlp_post(m, logits, hlast, bias, ad, ad_group, rid, pref);
}

static inline void tree_encode(RCEnc *rc, const uint32_t *pref, uint32_t sym, uint32_t nsym) {
    uint32_t lo = 0, hi = nsym;
    while (hi - lo > 1) {
        uint32_t mid = (lo + hi) >> 1;
        uint32_t total = pref[hi] - pref[lo];
        uint32_t right = pref[hi] - pref[mid];
        uint32_t p1 = (uint32_t)(((uint64_t)right << 12) / total);
        if (p1 < 1) p1 = 1; if (p1 > 4095) p1 = 4095;
        uint32_t bit = (sym >= mid) ? 1 : 0;
        rc_enc_bit(rc, 4096 - p1, bit);
        if (bit) lo = mid; else hi = mid;
    }
}
static inline uint32_t tree_decode(RCDec *rc, const uint32_t *pref, uint32_t nsym) {
    uint32_t lo = 0, hi = nsym;
    if (nsym == 144) {
        for (int d = 0; d < 7; d++) {
            uint32_t mid = (lo + hi) >> 1;
            uint32_t total = pref[hi] - pref[lo];
            uint32_t right = pref[hi] - pref[mid];
            uint32_t p1 = (uint32_t)(((uint64_t)right << 12) / total);
            if (p1 < 1) p1 = 1; if (p1 > 4095) p1 = 4095;
            uint32_t bit = rc_dec_bit(rc, 4096 - p1);
            lo = bit ? mid : lo;
            hi = bit ? hi : mid;
        }
        if (hi - lo > 1) {
            uint32_t mid = (lo + hi) >> 1;
            uint32_t total = pref[hi] - pref[lo];
            uint32_t right = pref[hi] - pref[mid];
            uint32_t p1 = (uint32_t)(((uint64_t)right << 12) / total);
            if (p1 < 1) p1 = 1; if (p1 > 4095) p1 = 4095;
            uint32_t bit = rc_dec_bit(rc, 4096 - p1);
            lo = bit ? mid : lo;
            hi = bit ? hi : mid;
        }
        return lo;
    }
    while (hi - lo > 1) {
        uint32_t mid = (lo + hi) >> 1;
        uint32_t total = pref[hi] - pref[lo];
        uint32_t right = pref[hi] - pref[mid];
        uint32_t p1 = (uint32_t)(((uint64_t)right << 12) / total);
        if (p1 < 1) p1 = 1; if (p1 > 4095) p1 = 4095;
        uint32_t bit = rc_dec_bit(rc, 4096 - p1);
        if (bit) lo = mid; else hi = mid;
    }
    return lo;
}

// ---------------- encode / decode ----------------
typedef struct { uint8_t *rc; size_t rc_len; uint8_t *eb; size_t eb_len; uint8_t *x0; size_t x0_len; } ReadOut;
typedef struct {
    const Corpus *c; const Model *m; const ReadSigma *rs; const uint8_t *cfgs;
    ReadOut *outs; int next; pthread_mutex_t mu;
} EncCtx;
typedef struct {
    const Model *m; const uint8_t *stream; size_t stream_len;
    const uint8_t *meta; const uint8_t *params; // per read: cfg(1), sq(1), mean(4), stdq(2)
    const uint32_t *rc_lens; const uint32_t *eb_lens; const uint64_t *rc_offs; const uint64_t *eb_offs; const uint8_t *x0; const uint64_t *x0_offs;
    uint8_t **outs; uint32_t *lens; int nreads; int next; pthread_mutex_t mu; uint32_t rid_base;
} DecCtx;

__attribute__((noinline)) static void bias_update(float *b, const uint32_t *pref, uint32_t nsym, uint32_t sym, float lr) {
    float inv = 1.0f / (float)pref[nsym];
    for (uint32_t s = 0; s < nsym; s++) {
        float ps = (float)(pref[s + 1] - pref[s]) * inv;
        b[s] -= lr * (ps - (s == sym ? 1.0f : 0.0f));
    }
}

__attribute__((noinline)) static void adapt_update(AdaptState *ad, uint32_t g, const uint32_t *pref, uint32_t nsym, uint32_t sym, float lr_w) {
    float inv = 1.0f / (float)pref[nsym];
    if (ad->W && lr_w > 0.0f) {
        const int nsp = ad->nsym_pad;
        float *Wg = ad->W + (size_t)g * (size_t)ad->wdim * (size_t)nsp;
        float lrg[256];
        for (uint32_t s = 0; s < nsym; s++) {
            float ps = (float)(pref[s + 1] - pref[s]) * inv;
            float gr = ps - (s == sym ? 1.0f : 0.0f);
            lrg[s] = lr_w * gr;
        }
        for (uint32_t s = nsym; s < (uint32_t)nsp; s++) lrg[s] = 0.0f;
        const int nnz = ad->nnz;
        const uint32_t *nz = ad->nz;
        const float *hf = ad->hf;
        for (int i = 0; i < nnz; i++) {
            uint32_t k = nz[i];
            float *Wk = Wg + (size_t)k * (size_t)nsp;
            float h = hf[k];
#ifdef __ARM_NEON
            float32x4_t vh = vdupq_n_f32(h);
            uint32_t s = 0;
            for (; s + 8 <= (uint32_t)nsp; s += 8) {
                float32x4_t w0 = vld1q_f32(Wk + s), w1 = vld1q_f32(Wk + s + 4);
                float32x4_t l0 = vld1q_f32(lrg + s), l1 = vld1q_f32(lrg + s + 4);
                vst1q_f32(Wk + s, vsubq_f32(w0, vmulq_f32(l0, vh)));
                vst1q_f32(Wk + s + 4, vsubq_f32(w1, vmulq_f32(l1, vh)));
            }
            for (; s + 4 <= (uint32_t)nsp; s += 4) {
                float32x4_t w0 = vld1q_f32(Wk + s);
                float32x4_t l0 = vld1q_f32(lrg + s);
                vst1q_f32(Wk + s, vsubq_f32(w0, vmulq_f32(l0, vh)));
            }
            for (; s < (uint32_t)nsp; s++) Wk[s] -= lrg[s] * h;
#else
            for (uint32_t s = 0; s < (uint32_t)nsp; s++) Wk[s] -= lrg[s] * h;
#endif
        }
    }
}

void sf_eb_table_set(const uint16_t *tab) { memcpy(g_eb_tab, tab, sizeof(g_eb_tab)); g_eb_use = 1; }
void sf_eb_table_clear(void) { g_eb_use = 0; }
void sf_eb_train(const Corpus *c, const ReadSigma *rs, const uint8_t *cfgs, uint16_t *tab) {
    sf_tables_init();
    static uint64_t c0[144][8], c1[144][8];
    memset(c0, 0, sizeof(c0)); memset(c1, 0, sizeof(c1));
    for (uint64_t r = 0; r < c->n_reads; r++) {
        const int16_t *s = c->sigs[r]; uint32_t n = c->lens[r];
        ReadSigma rsv = rs[r]; uint8_t cfg = cfgs[r];
        uint32_t cstart = 0;
        while (cstart < n) {
            uint32_t cn = (n - cstart < CHUNK) ? (n - cstart) : CHUNK;
            int16_t x0 = s[cstart];
            Pred p = pred_init(x0, rsv.sq, rsv.mean, rsv.stdq, cfg);
            for (uint32_t i = 1; i < cn; i++) {
                int32_t x = s[cstart + i];
                int32_t ri = x - pred_round(&p);
                int32_t ri_sym = p.ar1 ? ri - ((p.prev_ri * p.ar1) >> 8) : ri;
                int e; uint32_t sym = sym_of(ri_sym, &e);
                if (e > 0 && e <= 8) {
                    int32_t a = ri_sym < 0 ? -ri_sym : ri_sym;
                    uint32_t ev = (uint32_t)(a - S2_BASE[sym]);
                    for (int b = e - 1; b >= 0; b--) { if ((ev >> b) & 1) c1[sym][b]++; else c0[sym][b]++; }
                }
                pred_update(&p, x, ri);
            }
            cstart += cn;
        }
    }
    for (int sym = 0; sym < 144; sym++) for (int b = 0; b < 8; b++) {
        double p0 = (c0[sym][b] + 0.5) / (double)(c0[sym][b] + c1[sym][b] + 1.0);
        int v = (int)(p0 * 4096.0 + 0.5);
        if (v < 1) v = 1; if (v > 4095) v = 4095;
        tab[sym * 8 + b] = (uint16_t)v;
    }
}

static void encode_read(const Corpus *c, const Model *m, const ReadSigma *rs, uint8_t cfg, uint64_t r, uint32_t rid, ReadOut *out) {
    sf_tables_init();
    const int16_t *s = c->sigs[r]; uint32_t n = c->lens[r];
    const uint32_t nf = m->nf;
    const int need_v3 = nf > 104;
    const int use_bias = g_lr != 0.0f;
    const int use_ad = g_ad_lr_w > 0.0f;
    const int use_eb = g_eb_use;
    const int ad_mode = g_ad_group_mode >= 0 ? g_ad_group_mode : g_bias_mode;
    RCEnc rc; rc_enc_init(&rc);
    RCEnc ebrc; rc_enc_init(&ebrc);
    rc.cap = (size_t)n + (size_t)n / 2 + 1024;
    rc.out = malloc(rc.cap);
    if (!rc.out) rc.cap = 0;
    ebrc.cap = (size_t)n / 2 + 1024;
    ebrc.out = malloc(ebrc.cap);
    if (!ebrc.out) ebrc.cap = 0;
    BitW bw; memset(&bw, 0, sizeof(bw));
    size_t nchunks = (n + CHUNK - 1) / CHUNK;
    uint8_t *x0buf = malloc(nchunks * 2 + 2); size_t x0pos = 0;
    uint32_t pref[260] __attribute__((aligned(16)));
    float *bias = calloc((size_t)g_ngroups * m->nsym, sizeof(float));
    AdaptState ad; memset(&ad, 0, sizeof(ad));
    if (g_ad_lr_w > 0.0f) {
        int ad_ng = bias_ngroups_of(g_ad_group_mode >= 0 ? g_ad_group_mode : g_bias_mode);
        ad.nsym = (int)m->nsym; ad.ngroups = ad_ng; ad.wdim = (int)m->hlast_pad;
        ad.nsym_pad = (int)((m->nsym + 15) & ~15u);
        ad.W = calloc((size_t)ad_ng * m->hlast_pad * (size_t)ad.nsym_pad, sizeof(float));
    }
    uint32_t bcount = 0;
    uint32_t cstart = 0;
    while (cstart < n) {
        uint32_t cn = (n - cstart < CHUNK) ? (n - cstart) : CHUNK;
        int16_t x0 = s[cstart];
        x0buf[x0pos++] = (uint8_t)(x0 & 255); x0buf[x0pos++] = (uint8_t)((uint16_t)x0 >> 8);
        Pred p = pred_init(x0, rs->sq, rs->mean, rs->stdq, cfg);
        FState st; fstate_init(&st, x0);
        for (uint32_t i = 1; i < cn; i++) {
            int32_t x = s[cstart + i];
            int32_t pr = pred_round(&p);
            int32_t ri = x - pr;
            int32_t ri_sym = p.ar1 ? ri - ((p.prev_ri * p.ar1) >> 8) : ri;
            int e; uint32_t sym = sym_of(ri_sym, &e);
            float f[NF];
            feat_compute(&st, &p, cfg, *rs, i, cstart + i, n, f, nf, pr);
            CtxInfo ci = ctx_info(&p);
            uint32_t ctx = ci.ctx;
            uint32_t g = (g_bias_mode == 0) ? 0u : (uint32_t)bias_group_pre(g_bias_mode, ctx, ci.lvb, ci.pab, ci.pv, ci.s2, st.prev_sym);
            float *b = bias + (size_t)g * m->nsym;
            uint32_t ag = (ad_mode == 1) ? ci.lvb : (ad_mode == 0 ? 0u : (uint32_t)bias_group_pre(ad_mode, ctx, ci.lvb, ci.pab, ci.pv, ci.s2, st.prev_sym));
            mlp_probs(m, f, ctx, st.prev_sym, rid, pref, use_bias ? b : NULL, use_ad ? &ad : NULL, ag);
            tree_encode(&rc, pref, sym, m->nsym);
            if (use_bias) {
                float lr = g_decay == 0.0f ? g_lr : (g_lr / (1.0f + g_decay * (float)bcount));
                bcount++;
                bias_update(b, pref, m->nsym, sym, lr);
            }
            if (use_ad) adapt_update(&ad, ag, pref, m->nsym, sym, g_ad_lr_w);
            if (e > 0) {
                uint32_t ev;
                if (sym == 143) ev = (uint32_t)ri_sym;
                else { int32_t a = ri_sym < 0 ? -ri_sym : ri_sym; ev = (uint32_t)(a - S2_BASE[sym]); }
                if (use_eb) {
                    if (e <= 8) { for (int b = e - 1; b >= 0; b--) rc_enc_bit(&ebrc, g_eb_tab[sym][b], (ev >> b) & 1); }
                    else { for (int b = e - 1; b >= 0; b--) rc_enc_bit(&ebrc, 2048, (ev >> b) & 1); }
                } else bw_put(&bw, ev, e);
            }
            pred_update(&p, x, ri);
            fstate_update(&st, x, ri, e, sym, need_v3);
        }
        cstart += cn;
    }
    rc_enc_flush(&rc);
    out->rc = rc.out; out->rc_len = rc.len;
    if (g_eb_use) { rc_enc_flush(&ebrc); out->eb = ebrc.out; out->eb_len = ebrc.len; }
    else { bw_flush(&bw); out->eb = bw.out; out->eb_len = bw.len; }
    out->x0 = x0buf; out->x0_len = x0pos;
    free(bias);
    free(ad.W);
}

static void decode_read(const DecCtx *dc, uint64_t r, uint32_t rid) {
    sf_tables_init();
    const Model *m = dc->m;
    const uint32_t nf = m->nf;
    const int need_v3 = nf > 104;
    const int use_bias = g_lr != 0.0f;
    const int use_ad = g_ad_lr_w > 0.0f;
    const int use_eb = g_eb_use;
    const int ad_mode = g_ad_group_mode >= 0 ? g_ad_group_mode : g_bias_mode;
    const uint8_t *params = dc->params + r * 8;
    uint8_t cfg = params[0]; uint8_t sq = params[1]; int32_t mean; uint16_t stdq;
    memcpy(&mean, params + 2, 4); memcpy(&stdq, params + 6, 2);
    ReadSigma rs = { sq, mean, stdq };
    uint32_t n; memcpy(&n, dc->meta + r * 54 + 50, 4);
    int16_t *out = malloc((size_t)n * 2 + 2);
    const uint8_t *rcbuf = dc->stream + dc->rc_offs[r];
    const uint8_t *ebbuf = dc->stream + dc->eb_offs[r];
    RCDec rc; rc_dec_init(&rc, rcbuf, dc->rc_lens[r]);
    RCDec ebrc; rc_dec_init(&ebrc, ebbuf, dc->eb_lens[r]);
    BitR br; memset(&br, 0, sizeof(br)); br.in = ebbuf; br.len = dc->eb_lens[r];
    uint32_t pref[260] __attribute__((aligned(16)));
    float *bias = calloc((size_t)g_ngroups * m->nsym, sizeof(float));
    AdaptState ad; memset(&ad, 0, sizeof(ad));
    if (g_ad_lr_w > 0.0f) {
        int ad_ng = bias_ngroups_of(g_ad_group_mode >= 0 ? g_ad_group_mode : g_bias_mode);
        ad.nsym = (int)m->nsym; ad.ngroups = ad_ng; ad.wdim = (int)m->hlast_pad;
        ad.nsym_pad = (int)((m->nsym + 15) & ~15u);
        ad.W = calloc((size_t)ad_ng * m->hlast_pad * (size_t)ad.nsym_pad, sizeof(float));
    }
    uint32_t bcount = 0;
    uint32_t cstart = 0; size_t chunk_idx = 0;
    while (cstart < n) {
        uint32_t cn = (n - cstart < CHUNK) ? (n - cstart) : CHUNK;
        const uint8_t *xp = dc->x0 + dc->x0_offs[r] + chunk_idx * 2;
        int16_t x0 = (int16_t)(xp[0] | (xp[1] << 8)); chunk_idx++;
        out[cstart] = x0;
        Pred p = pred_init(x0, rs.sq, rs.mean, rs.stdq, cfg);
        FState st; fstate_init(&st, x0);
        for (uint32_t i = 1; i < cn; i++) {
            int32_t pr = pred_round(&p);
#ifdef SF_PROFILE
            double _dt0 = prof_now();
#endif
            float f[NF];
            feat_compute(&st, &p, cfg, rs, i, cstart + i, n, f, nf, pr);
            CtxInfo ci = ctx_info(&p);
            uint32_t ctx = ci.ctx;
            uint32_t g = (g_bias_mode == 0) ? 0u : (uint32_t)bias_group_pre(g_bias_mode, ctx, ci.lvb, ci.pab, ci.pv, ci.s2, st.prev_sym);
            float *b = bias + (size_t)g * m->nsym;
            uint32_t ag = (ad_mode == 1) ? ci.lvb : (ad_mode == 0 ? 0u : (uint32_t)bias_group_pre(ad_mode, ctx, ci.lvb, ci.pab, ci.pv, ci.s2, st.prev_sym));
#ifdef SF_PROFILE
            double _dt1 = prof_now(); p_feat += _dt1 - _dt0;
#endif
            mlp_probs(m, f, ctx, st.prev_sym, rid, pref, use_bias ? b : NULL, use_ad ? &ad : NULL, ag);
#ifdef SF_PROFILE
            double _dt2 = prof_now(); p_mlp_call += _dt2 - _dt1;
#endif
            uint32_t sym = tree_decode(&rc, pref, m->nsym);
#ifdef SF_PROFILE
            double _dt3 = prof_now(); p_tree += _dt3 - _dt2;
#endif
            if (use_bias) {
                float lr = g_decay == 0.0f ? g_lr : (g_lr / (1.0f + g_decay * (float)bcount));
                bcount++;
                bias_update(b, pref, m->nsym, sym, lr);
            }
            if (use_ad) adapt_update(&ad, ag, pref, m->nsym, sym, g_ad_lr_w);
#ifdef SF_PROFILE
            double _dt4 = prof_now(); p_bias += _dt4 - _dt3;
#endif
            int e = S2_EB[sym];
            uint32_t ev = 0;
            if (e > 0) {
                if (use_eb) {
                    if (e <= 8) { for (int b = e - 1; b >= 0; b--) ev = (ev << 1) | rc_dec_bit(&ebrc, g_eb_tab[sym][b]); }
                    else { for (int b = 0; b < e; b++) ev = (ev << 1) | rc_dec_bit(&ebrc, 2048); }
                } else ev = br_get(&br, e);
            }
            int32_t ri_sym;
            if (sym == 143) ri_sym = (int32_t)ev;
            else { ri_sym = S2_BASE[sym] + (int32_t)ev; if (S2_NEG[sym]) ri_sym = -ri_sym; }
            int32_t ri = p.ar1 ? ri_sym + ((p.prev_ri * p.ar1) >> 8) : ri_sym;
            int32_t x = pr + ri;
            out[cstart + i] = (int16_t)x;
            pred_update(&p, x, ri);
            fstate_update(&st, x, ri, e, sym, need_v3);
#ifdef SF_PROFILE
            p_eb_state += prof_now() - _dt4;
            p_n++; if (use_ad) p_nnz += (uint64_t)ad.nnz;
#endif
        }
        cstart += cn;
    }
    dc->outs[r] = (uint8_t *)out; dc->lens[r] = n;
#ifdef SF_PROFILE
    if (getenv("SF_PROF") && p_n > 0) {
        double inv = 1.0 / (double)p_n;
        fprintf(stderr, "PROF read=%llu n=%llu feat=%.0f mlp=%.0f(logits=%.0f adfwd=%.0f rank=%.0f soft=%.0f) tree=%.0f bias/adapt=%.0f eb/state=%.0f total=%.0f nnz=%.1f\n",
                (unsigned long long)r, (unsigned long long)p_n,
                p_feat*1e9*inv, p_mlp_call*1e9*inv, p_mlp_logits*1e9*inv, p_mlp_ad_fwd*1e9*inv, p_mlp_rank*1e9*inv, p_mlp_soft*1e9*inv,
                p_tree*1e9*inv, p_bias*1e9*inv, p_eb_state*1e9*inv,
                (p_feat+p_mlp_call+p_tree+p_bias+p_eb_state)*1e9*inv,
                use_ad ? (double)p_nnz*inv : 0.0);
        p_mlp_logits = p_mlp_ad_fwd = p_mlp_rank = p_mlp_soft = 0;
        p_feat = p_mlp_call = p_tree = p_bias = p_eb_state = 0;
        p_n = 0; p_nnz = 0;
    }
#endif
    free(bias);
    free(ad.W);
}


// ---------------- SME batched decode ----------------
typedef struct {
    const DecCtx *dc;
    const Model *m;
    uint64_t r;
    uint32_t rid;
    uint8_t cfg, sq; int32_t mean; uint16_t stdq; ReadSigma rs;
    uint32_t n;
    int16_t *out; int owns_out;
    RCDec rc, ebrc; BitR br;
    uint32_t pref[260] __attribute__((aligned(16)));
    float *bias;
    AdaptState ad;
    uint32_t bcount;
    uint32_t cstart, cn, i, chunk_idx;
    Pred p; FState st;
    int32_t pr;
    uint32_t ctx, g, ag;
    float *b;
    float f[NF];
    int8_t *xq;
    int active;
} DecLane;

static void lane_open_chunk(DecLane *L) {
    uint32_t rem = L->n - L->cstart;
    L->cn = rem < CHUNK ? rem : CHUNK;
    const uint8_t *xp = L->dc->x0 + L->dc->x0_offs[L->r] + (size_t)L->chunk_idx * 2;
    int16_t x0 = (int16_t)(xp[0] | (xp[1] << 8));
    L->chunk_idx++;
    L->out[L->cstart] = x0;
    L->p = pred_init(x0, L->rs.sq, L->rs.mean, L->rs.stdq, L->cfg);
    fstate_init(&L->st, x0);
    L->i = 1;
    if (L->i >= L->cn) {
        L->cstart += L->cn;
        if (L->cstart < L->n) lane_open_chunk(L);
        else L->active = 0;
    }
}

static int lane_init(DecLane *L, const DecCtx *dc, const Model *m, uint64_t r, uint32_t rid, int16_t *out_dst) {
    sf_tables_init();
    memset(L, 0, sizeof(*L));
    L->dc = dc; L->m = m; L->r = r; L->rid = rid;
    const uint8_t *params = dc->params + r * 8;
    L->cfg = params[0]; L->sq = params[1];
    memcpy(&L->mean, params + 2, 4); memcpy(&L->stdq, params + 6, 2);
    L->rs.sq = L->sq; L->rs.mean = L->mean; L->rs.stdq = L->stdq;
    uint32_t n; memcpy(&n, dc->meta + r * 54 + 50, 4);
    L->n = n;
    if (out_dst) { L->out = out_dst; L->owns_out = 0; }
    else { L->out = (int16_t *)malloc((size_t)n * 2 + 2); L->owns_out = 1; }
    const uint8_t *rcbuf = dc->stream + dc->rc_offs[r];
    const uint8_t *ebbuf = dc->stream + dc->eb_offs[r];
    rc_dec_init(&L->rc, rcbuf, dc->rc_lens[r]);
    rc_dec_init(&L->ebrc, ebbuf, dc->eb_lens[r]);
    memset(&L->br, 0, sizeof(L->br)); L->br.in = ebbuf; L->br.len = dc->eb_lens[r];
    L->bias = (float *)calloc((size_t)g_ngroups * m->nsym, sizeof(float));
    memset(&L->ad, 0, sizeof(L->ad));
    if (g_ad_lr_w > 0.0f) {
        int ad_ng = bias_ngroups_of(g_ad_group_mode >= 0 ? g_ad_group_mode : g_bias_mode);
        L->ad.nsym = (int)m->nsym; L->ad.ngroups = ad_ng; L->ad.wdim = (int)m->hlast_pad;
        L->ad.nsym_pad = (int)((m->nsym + 15) & ~15u);
        L->ad.W = (float *)calloc((size_t)ad_ng * m->hlast_pad * (size_t)L->ad.nsym_pad, sizeof(float));
    }
    L->bcount = 0; L->cstart = 0; L->chunk_idx = 0; L->active = 1;
    if (n == 0) { L->active = 0; return 0; }
    lane_open_chunk(L);
    return L->active;
}

static void lane_finalize(DecLane *L) {
    if (L->owns_out) { L->dc->outs[L->r] = (uint8_t *)L->out; L->out = NULL; }
    L->dc->lens[L->r] = L->n;
    free(L->bias); L->bias = NULL;
    free(L->ad.W); L->ad.W = NULL;
    L->active = 0;
}

static inline void lane_prep(DecLane *L) {
    const Model *m = L->m;
    L->pr = pred_round(&L->p);
    feat_compute(&L->st, &L->p, L->cfg, L->rs, L->i, L->cstart + L->i, L->n, L->f, m->nf, L->pr);
    CtxInfo ci = ctx_info(&L->p);
    uint32_t ctx = ci.ctx;
    L->ctx = ctx;
    L->g = (g_bias_mode == 0) ? 0u : (uint32_t)bias_group_pre(g_bias_mode, ctx, ci.lvb, ci.pab, ci.pv, ci.s2, L->st.prev_sym);
    L->b = L->bias + (size_t)L->g * m->nsym;
    const int ad_mode = g_ad_group_mode >= 0 ? g_ad_group_mode : g_bias_mode;
    L->ag = (ad_mode == 1) ? ci.lvb : (ad_mode == 0 ? 0u : (uint32_t)bias_group_pre(ad_mode, ctx, ci.lvb, ci.pab, ci.pv, ci.s2, L->st.prev_sym));
    mlp_prep_input(m, L->f, ctx, L->st.prev_sym, L->rid, L->xq);
}

static inline void lane_post(DecLane *L, float *logits, const int8_t *hlast) {
    const Model *m = L->m;
    const int use_bias = g_lr != 0.0f;
    const int use_ad = g_ad_lr_w > 0.0f;
    const int use_eb = g_eb_use;
    mlp_post(m, logits, hlast, use_bias ? L->b : NULL, use_ad ? &L->ad : NULL, L->ag, L->rid, L->pref);
    uint32_t sym = tree_decode(&L->rc, L->pref, m->nsym);
    if (use_bias) {
        float lr = g_decay == 0.0f ? g_lr : (g_lr / (1.0f + g_decay * (float)L->bcount));
        L->bcount++;
        bias_update(L->b, L->pref, m->nsym, sym, lr);
    }
    if (use_ad) adapt_update(&L->ad, L->ag, L->pref, m->nsym, sym, g_ad_lr_w);
    int e = S2_EB[sym];
    uint32_t ev = 0;
    if (e > 0) {
        if (use_eb) {
            if (e <= 8) { for (int b = e - 1; b >= 0; b--) ev = (ev << 1) | rc_dec_bit(&L->ebrc, g_eb_tab[sym][b]); }
            else { for (int b = 0; b < e; b++) ev = (ev << 1) | rc_dec_bit(&L->ebrc, 2048); }
        } else ev = br_get(&L->br, e);
    }
    int32_t ri_sym;
    if (sym == 143) ri_sym = (int32_t)ev;
    else { ri_sym = S2_BASE[sym] + (int32_t)ev; if (S2_NEG[sym]) ri_sym = -ri_sym; }
    int32_t ri = L->p.ar1 ? ri_sym + ((L->p.prev_ri * L->p.ar1) >> 8) : ri_sym;
    int32_t x = L->pr + ri;
    L->out[L->cstart + L->i] = (int16_t)x;
    pred_update(&L->p, x, ri);
    fstate_update(&L->st, x, ri, e, sym, m->nf > 104);
    L->i++;
    if (L->i >= L->cn) {
        L->cstart += L->cn;
        if (L->cstart < L->n) lane_open_chunk(L);
        else L->active = 0;
    }
}

typedef struct {
    const DecCtx *dc; uint32_t r; uint32_t rid; int16_t *out_dst;
} TaskRef;

typedef struct {
    uint32_t *ids; int n; int pos;
} LaneList;

typedef struct {
    const TaskRef *tasks; const Model *m;
    LaneList *lists; int lane_base;
    const uint32_t *long_ids; int n_long; int *long_next; pthread_mutex_t *mu;
} BatchArg;

static void *batch_worker(void *arg) {
    BatchArg *ba = (BatchArg *)arg;
    const Model *m = ba->m;
    DecLane *lanes = (DecLane *)calloc(16, sizeof(DecLane));
    int8_t *xq16 = (int8_t *)calloc(16 * 256, 1);
    float *logits16 = (float *)calloc(16 * 256, sizeof(float));
    SmeWork work;
    if (!lanes || !xq16 || !logits16 || sme_work_alloc(m, &work) != 0) return NULL;
    int active = 0;
    for (int s = 0; s < 16; s++) {
        LaneList *ll = &ba->lists[ba->lane_base + s];
        while (ll->pos < ll->n) {
            const TaskRef *tr = &ba->tasks[ll->ids[ll->pos++]];
            if (lane_init(&lanes[s], tr->dc, m, tr->r, tr->rid, tr->out_dst)) { lanes[s].xq = xq16 + s * 256; active++; break; }
            lane_finalize(&lanes[s]);
        }
    }
    while (active > 0) {
        for (int s = 0; s < 16; s++) if (lanes[s].active) lane_prep(&lanes[s]);
        sme_mlp16(m, &work, xq16, 256, logits16, 256);
        const int8_t *hb = (m->h3 > 0 ? work.hi : work.h2);
        for (int s = 0; s < 16; s++) if (lanes[s].active) {
            lane_post(&lanes[s], logits16 + (size_t)s * 256, hb + (size_t)s * m->hlast_pad);
            if (!lanes[s].active) {
                lane_finalize(&lanes[s]);
                active--;
                LaneList *ll = &ba->lists[ba->lane_base + s];
                while (ll->pos < ll->n) {
                    const TaskRef *tr = &ba->tasks[ll->ids[ll->pos++]];
                    if (lane_init(&lanes[s], tr->dc, m, tr->r, tr->rid, tr->out_dst)) { lanes[s].xq = xq16 + s * 256; active++; break; }
                    lane_finalize(&lanes[s]);
                }
            }
        }
    }
    sme_work_free(&work); free(lanes); free(xq16); free(logits16);
    for (;;) {
        pthread_mutex_lock(ba->mu); int idx = (*ba->long_next)++; pthread_mutex_unlock(ba->mu);
        if (idx >= ba->n_long) break;
        const TaskRef *tr = &ba->tasks[ba->long_ids[idx]];
        decode_read(tr->dc, tr->r, tr->rid);
        if (tr->out_dst) {
            uint32_t n; memcpy(&n, tr->dc->meta + (size_t)tr->r * 54 + 50, 4);
            uint8_t *o = tr->dc->outs[tr->r];
            if (o) { memcpy(tr->out_dst, o, (size_t)n * 2); free(o); tr->dc->outs[tr->r] = NULL; }
        }
    }
    return NULL;
}

static int cmp_u64_desc(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return x < y ? 1 : x > y ? -1 : 0;
}

static uint64_t sf_sme_threshold(void) {
    const char *e = getenv("SF_SME_THRESH");
    if (e && *e) return strtoull(e, NULL, 10);
    return 4000000ULL;
}

static int sf_decode_tasks_batch_mt(const TaskRef *tasks, int ntasks, const Model *m, int threads, uint64_t thresh) {
    if (!sf_sme_available() || !m->sme_ok || ntasks <= 0) return 0;
    int nt = threads <= 1 ? 1 : (threads > MAX_THREADS ? MAX_THREADS : threads);
    if (nt < 1) nt = 1;
    int short_n = 0, long_n = 0;
    for (int j = 0; j < ntasks; j++) {
        uint32_t n; memcpy(&n, tasks[j].dc->meta + (size_t)tasks[j].r * 54 + 50, 4);
        if (n <= thresh) short_n++; else long_n++;
    }
    const char *minr = getenv("SF_SME_MIN_READS");
    int min_reads = minr && *minr ? atoi(minr) : 4;
    if (short_n < min_reads) return 0;
    uint64_t *pairs = (uint64_t *)malloc(sizeof(uint64_t) * (size_t)short_n);
    uint32_t *long_ids = (uint32_t *)malloc(sizeof(uint32_t) * (size_t)(long_n ? long_n : 1));
    if (!pairs || !long_ids) { free(pairs); free(long_ids); return 0; }
    int si = 0, li = 0;
    for (int j = 0; j < ntasks; j++) {
        uint32_t n; memcpy(&n, tasks[j].dc->meta + (size_t)tasks[j].r * 54 + 50, 4);
        if (n <= thresh) pairs[si++] = ((uint64_t)n << 32) | (uint32_t)j;
        else long_ids[li++] = (uint32_t)j;
    }
    qsort(pairs, (size_t)short_n, sizeof(uint64_t), cmp_u64_desc);
    int nlanes = nt * 16;
    LaneList *lists = (LaneList *)calloc((size_t)nlanes, sizeof(LaneList));
    uint64_t *lane_sum = (uint64_t *)calloc((size_t)nlanes, sizeof(uint64_t));
    if (!lists || !lane_sum) { free(pairs); free(long_ids); free(lists); free(lane_sum); return 0; }
    int thread_used[MAX_THREADS]; memset(thread_used, 0, sizeof(thread_used));
    for (int i = 0; i < short_n; i++) {
        int best = 0; uint64_t bs = lane_sum[0]; int bt = thread_used[0];
        for (int l = 1; l < nlanes; l++) {
            int tu = thread_used[l / 16];
            if (lane_sum[l] < bs || (lane_sum[l] == bs && tu < bt)) { bs = lane_sum[l]; best = l; bt = tu; }
        }
        lists[best].n++; lane_sum[best] += (pairs[i] >> 32); thread_used[best / 16]++;
    }
    for (int l = 0; l < nlanes; l++) if (lists[l].n) lists[l].ids = (uint32_t *)malloc(sizeof(uint32_t) * (size_t)lists[l].n);
    int *fill = (int *)calloc((size_t)nlanes, sizeof(int));
    memset(lane_sum, 0, sizeof(uint64_t) * (size_t)nlanes);
    memset(thread_used, 0, sizeof(thread_used));
    for (int i = 0; i < short_n; i++) {
        int best = 0; uint64_t bs = lane_sum[0]; int bt = thread_used[0];
        for (int l = 1; l < nlanes; l++) {
            int tu = thread_used[l / 16];
            if (lane_sum[l] < bs || (lane_sum[l] == bs && tu < bt)) { bs = lane_sum[l]; best = l; bt = tu; }
        }
        lane_sum[best] += (pairs[i] >> 32); thread_used[best / 16]++;
        lists[best].ids[fill[best]++] = (uint32_t)(pairs[i] & 0xFFFFFFFFu);
    }
    free(fill); free(lane_sum); free(pairs);
    pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
    int long_next = 0;
    BatchArg args[MAX_THREADS];
    pthread_t th[MAX_THREADS];
    for (int t = 0; t < nt; t++) {
        args[t].tasks = tasks; args[t].m = m; args[t].lists = lists; args[t].lane_base = t * 16;
        args[t].long_ids = long_ids; args[t].n_long = long_n; args[t].long_next = &long_next; args[t].mu = &mu;
    }
    if (nt == 1) batch_worker(&args[0]);
    else {
        for (int t = 0; t < nt; t++) pthread_create(&th[t], NULL, batch_worker, &args[t]);
        for (int t = 0; t < nt; t++) pthread_join(th[t], NULL);
    }
    for (int l = 0; l < nlanes; l++) free(lists[l].ids);
    free(lists); free(long_ids);
    return 1;
}

static void *enc_worker(void *arg) {
    EncCtx *ec = (EncCtx *)arg;
    for (;;) {
        pthread_mutex_lock(&ec->mu); int r = ec->next; if (r < (int)ec->c->n_reads) ec->next++; pthread_mutex_unlock(&ec->mu);
        if (r >= (int)ec->c->n_reads) break;
        encode_read(ec->c, ec->m, &ec->rs[r], ec->cfgs[r], (uint64_t)r, (uint32_t)r, &ec->outs[r]);
    }
    return NULL;
}
static void *dec_worker(void *arg) {
    DecCtx *dc = (DecCtx *)arg;
    for (;;) {
        pthread_mutex_lock(&dc->mu); int r = dc->next; if (r < (int)dc->nreads) dc->next++; pthread_mutex_unlock(&dc->mu);
        if (r >= (int)dc->nreads) break;
        decode_read(dc, (uint64_t)r, dc->rid_base + (uint32_t)r);
    }
    return NULL;
}

int sf_sme_test(const char *model_path, int iters) {
    Model m;
    if (model_load(&m, model_path) != 0) return -1;
    printf("model nf=%u h1=%u h2=%u h3=%u nsym=%u nin=%u nin_pad=%u hlast_pad=%u sme_avail=%d sme_ok=%d\n",
           m.nf, m.h1, m.h2, m.h3, m.nsym, m.nin, m.nin_pad, m.hlast_pad, sf_sme_available(), m.sme_ok);
    if (!m.sme_ok) { model_free(&m); return 0; }
    SmeWork w;
    if (sme_work_alloc(&m, &w) != 0) { model_free(&m); return -1; }
    int8_t *xq16 = calloc(16 * 256, 1);
    float *logits16 = calloc(16 * 256, sizeof(float));
    float logits_ref[256]; int8_t hlast_ref[512]; uint32_t hp_ref = 0;
    uint32_t seed = 12345u;
    long long bad = 0, bad_h = 0;
    float f16[16][NF];
    uint32_t ctx16[16], psym16[16], rid16[16];
    for (int it = 0; it < iters; it++) {
        for (int s = 0; s < 16; s++) {
            for (uint32_t j = 0; j < m.nf; j++) { seed = seed * 1664525u + 1013904223u; f16[s][j] = (float)((int)((seed >> 16) % 2001u) - 1000) * 0.02f; }
            seed = seed * 1664525u + 1013904223u; ctx16[s] = (seed >> 16) % m.nctx;
            seed = seed * 1664525u + 1013904223u; psym16[s] = (seed >> 16) % m.nsym;
            seed = seed * 1664525u + 1013904223u; rid16[s] = (seed >> 16) % m.nrid;
            mlp_prep_input(&m, f16[s], ctx16[s], psym16[s], rid16[s], xq16 + (size_t)s * 256);
        }
        sme_mlp16(&m, &w, xq16, 256, logits16, 256);
        const int8_t *hb = (m.h3 > 0 ? w.hi : w.h2);
        for (int s = 0; s < 16; s++) {
            mlp_logits(&m, f16[s], ctx16[s], psym16[s], rid16[s], logits_ref, hlast_ref, &hp_ref);
            const float *lg = logits16 + (size_t)s * 256;
            for (uint32_t r = 0; r < m.nsym; r++) if (memcmp(&lg[r], &logits_ref[r], 4) != 0) bad++;
            if (memcmp(hb + (size_t)s * m.hlast_pad, hlast_ref, m.hlast_pad) != 0) bad_h++;
        }
    }
    printf("sme_test iters=%d bad_logits=%lld bad_hlast=%lld\n", iters, bad, bad_h);
    free(xq16); free(logits16); sme_work_free(&w); model_free(&m);
    return (bad || bad_h) ? 1 : 0;
}

#include "sf_api_impl.c"
