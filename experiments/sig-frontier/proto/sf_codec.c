// Signal frontier neural codec prototype: SCM3 predictor + int8 MLP (NEON SDOT) + range coder.
#include "feat.h"
#include <pthread.h>
#include <time.h>
#include <sys/resource.h>
#ifdef __ARM_NEON
#include <arm_neon.h>
#endif

#define TOT 16384
#define MAX_THREADS 16
static float g_lr = 0.0f;
static float g_decay = 0.0f;

// ---------------- range coder (LZMA-style) ----------------
typedef struct { uint64_t low; uint32_t range; uint8_t cache; uint64_t cache_size; uint8_t *out; size_t len, cap; } RCEnc;
static void rc_put(RCEnc *rc, uint8_t b) {
    if (rc->len >= rc->cap) { rc->cap = rc->cap ? rc->cap * 2 : (1 << 20); rc->out = realloc(rc->out, rc->cap); }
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
    uint32_t nf, edim, pdim, rdim, h1, h2, nsym, nctx, nrid, nin, nin_pad, h1_pad, h2_pad;
    int8_t *W1q; int64_t *mult1, *bias1;
    int8_t *W2q; int64_t *mult2, *bias2;
    int8_t *W3q; float *sw3, *b3;
    int8_t *Eq, *Pq, *Rq;
    float *s_in;
    uint8_t *raw; size_t raw_len;
} Model;

static int model_load_mem(Model *m, const uint8_t *data, size_t n) {
    memset(m, 0, sizeof(*m));
    m->raw = malloc(n); m->raw_len = n;
    memcpy(m->raw, data, n);
    uint8_t *p = m->raw;
    if (n < 40 || memcmp(p, "SFM1", 4) != 0) return -1;
    p += 4;
    uint32_t hdr[9];
    memcpy(hdr, p, 36); p += 36;
    m->nf = hdr[0]; m->edim = hdr[1]; m->pdim = hdr[2]; m->rdim = hdr[3];
    m->h1 = hdr[4]; m->h2 = hdr[5]; m->nsym = hdr[6]; m->nctx = hdr[7]; m->nrid = hdr[8];
    m->nin = m->nf + m->edim + m->pdim + m->rdim;
    m->nin_pad = (m->nin + 15) & ~15u;
    m->h1_pad = (m->h1 + 15) & ~15u;
    m->h2_pad = (m->h2 + 15) & ~15u;
    // read raw arrays
    int8_t *W1r = (int8_t *)p; p += (size_t)m->h1 * m->nin;
    int64_t *mult1r = (int64_t *)p; p += 8 * m->h1;
    int64_t *bias1r = (int64_t *)p; p += 8 * m->h1;
    int8_t *W2r = (int8_t *)p; p += (size_t)m->h2 * m->h1;
    int64_t *mult2r = (int64_t *)p; p += 8 * m->h2;
    int64_t *bias2r = (int64_t *)p; p += 8 * m->h2;
    int8_t *W3r = (int8_t *)p; p += (size_t)m->nsym * m->h2;
    float *sw3r = (float *)p; p += 4 * m->nsym;
    float *b3r = (float *)p; p += 4 * m->nsym;
    int8_t *Er = (int8_t *)p; p += (size_t)m->nctx * m->edim;
    int8_t *Pr = (int8_t *)p; p += (size_t)m->nsym * m->pdim;
    int8_t *Rr = (int8_t *)p; p += (size_t)m->nrid * m->rdim;
    float *sinr = (float *)p; p += 4 * m->nin;
    // pad weights
    m->W1q = calloc((size_t)m->h1 * m->nin_pad, 1);
    for (uint32_t r = 0; r < m->h1; r++) memcpy(m->W1q + (size_t)r * m->nin_pad, W1r + (size_t)r * m->nin, m->nin);
    m->W2q = calloc((size_t)m->h2 * m->h1_pad, 1);
    for (uint32_t r = 0; r < m->h2; r++) memcpy(m->W2q + (size_t)r * m->h1_pad, W2r + (size_t)r * m->h1, m->h1);
    m->W3q = calloc((size_t)m->nsym * m->h2_pad, 1);
    for (uint32_t r = 0; r < m->nsym; r++) memcpy(m->W3q + (size_t)r * m->h2_pad, W3r + (size_t)r * m->h2, m->h2);
    m->mult1 = malloc(8 * m->h1); memcpy(m->mult1, mult1r, 8 * m->h1);
    m->bias1 = malloc(8 * m->h1); memcpy(m->bias1, bias1r, 8 * m->h1);
    m->mult2 = malloc(8 * m->h2); memcpy(m->mult2, mult2r, 8 * m->h2);
    m->bias2 = malloc(8 * m->h2); memcpy(m->bias2, bias2r, 8 * m->h2);
    m->sw3 = malloc(4 * m->nsym); memcpy(m->sw3, sw3r, 4 * m->nsym);
    m->b3 = malloc(4 * m->nsym); memcpy(m->b3, b3r, 4 * m->nsym);
    m->Eq = malloc((size_t)m->nctx * m->edim); memcpy(m->Eq, Er, (size_t)m->nctx * m->edim);
    m->Pq = malloc((size_t)m->nsym * m->pdim); memcpy(m->Pq, Pr, (size_t)m->nsym * m->pdim);
    m->Rq = malloc((size_t)m->nrid * m->rdim); memcpy(m->Rq, Rr, (size_t)m->nrid * m->rdim);
    m->s_in = malloc(4 * m->nin); memcpy(m->s_in, sinr, 4 * m->nin);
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

static inline void mlp_probs(const Model *m, const float *f, uint32_t ctx, uint32_t psym, uint32_t rid, uint32_t *pref, const float *bias) {
    int8_t xq[256];
    for (uint32_t j = 0; j < m->nf; j++) {
        int v = (int)lrintf(f[j] * 16.0f);
        if (v < -127) v = -127; if (v > 127) v = 127;
        xq[j] = (int8_t)v;
    }
    const int8_t *eq = m->Eq + (size_t)ctx * m->edim;
    for (uint32_t d = 0; d < m->edim; d++) xq[m->nf + d] = eq[d];
    const int8_t *pq = m->Pq + (size_t)psym * m->pdim;
    for (uint32_t d = 0; d < m->pdim; d++) xq[m->nf + m->edim + d] = pq[d];
    const int8_t *rq = m->Rq + (size_t)rid * m->rdim;
    for (uint32_t d = 0; d < m->rdim; d++) xq[m->nf + m->edim + m->pdim + d] = rq[d];
    for (uint32_t j = m->nin; j < m->nin_pad; j++) xq[j] = 0;
    int8_t h1q[256], h2q[256];
    for (uint32_t r = 0; r < m->h1; r++) {
        int32_t acc = dot_i8(xq, m->W1q + (size_t)r * m->nin_pad, (int)m->nin_pad);
        int64_t v = ((int64_t)acc * m->mult1[r] + m->bias1[r] + 32768) >> 16;
        if (v < 0) v = 0; if (v > 127) v = 127;
        h1q[r] = (int8_t)v;
    }
    for (uint32_t j = m->h1; j < m->h1_pad; j++) h1q[j] = 0;
    for (uint32_t r = 0; r < m->h2; r++) {
        int32_t acc = dot_i8(h1q, m->W2q + (size_t)r * m->h1_pad, (int)m->h1_pad);
        int64_t v = ((int64_t)acc * m->mult2[r] + m->bias2[r] + 32768) >> 16;
        if (v < 0) v = 0; if (v > 127) v = 127;
        h2q[r] = (int8_t)v;
    }
    for (uint32_t j = m->h2; j < m->h2_pad; j++) h2q[j] = 0;
    float logits[256];
    float mx = -1e30f;
    for (uint32_t r = 0; r < m->nsym; r++) {
        int32_t acc = dot_i8(h2q, m->W3q + (size_t)r * m->h2_pad, (int)m->h2_pad);
        float lg = (float)acc * m->sw3[r] + m->b3[r] + (bias ? bias[r] : 0.0f);
        logits[r] = lg;
        if (lg > mx) mx = lg;
    }
    float e[256]; float sum = 0;
    for (uint32_t r = 0; r < m->nsym; r++) { float ev = fast_exp_neg(mx - logits[r]); e[r] = ev; sum += ev; }
    float scale = 1048576.0f / sum;
    uint32_t acc = 0;
    pref[0] = 0;
    for (uint32_t s = 0; s < m->nsym; s++) {
        uint32_t q = (uint32_t)(e[s] * scale + 0.5f);
        if (q < 1) q = 1;
        acc += q;
        pref[s + 1] = acc;
    }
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
    uint8_t **outs; uint32_t *lens; int nreads; int next; pthread_mutex_t mu;
} DecCtx;

static void encode_read(const Corpus *c, const Model *m, const ReadSigma *rs, uint8_t cfg, uint64_t r, uint32_t rid, ReadOut *out) {
    const int16_t *s = c->sigs[r]; uint32_t n = c->lens[r];
    RCEnc rc; rc_enc_init(&rc);
    BitW bw; memset(&bw, 0, sizeof(bw));
    size_t nchunks = (n + CHUNK - 1) / CHUNK;
    uint8_t *x0buf = malloc(nchunks * 2 + 2); size_t x0pos = 0;
    uint32_t pref[257];
    float bias[256]; memset(bias, 0, sizeof(bias));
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
            int32_t ri = x - pred_round(&p);
            int32_t ri_sym = p.ar1 ? ri - ((p.prev_ri * p.ar1) >> 8) : ri;
            int e; uint32_t sym = sym_of(ri_sym, &e);
            float f[NF];
            feat_compute(&st, &p, cfg, *rs, i, f);
            uint32_t ctx = ctx_of(&p);
            mlp_probs(m, f, ctx, st.prev_sym, rid, pref, g_lr != 0.0f ? bias : NULL);
            tree_encode(&rc, pref, sym, m->nsym);
            if (g_lr != 0.0f) {
                float lr = g_lr / (1.0f + g_decay * (float)bcount);
                bcount++;
                float inv = 1.0f / (float)pref[m->nsym];
                for (uint32_t s = 0; s < m->nsym; s++) {
                    float ps = (float)(pref[s + 1] - pref[s]) * inv;
                    bias[s] -= lr * (ps - (s == sym ? 1.0f : 0.0f));
                }
            }
            if (e > 0) {
                uint32_t ev;
                if (sym == 143) ev = (uint32_t)ri_sym;
                else { int32_t a = ri_sym < 0 ? -ri_sym : ri_sym; ev = (uint32_t)(a - S2_BASE[sym]); }
                bw_put(&bw, ev, e);
            }
            pred_update(&p, x, ri);
            fstate_update(&st, x, ri, e, sym);
        }
        cstart += cn;
    }
    rc_enc_flush(&rc);
    bw_flush(&bw);
    out->rc = rc.out; out->rc_len = rc.len;
    out->eb = bw.out; out->eb_len = bw.len;
    out->x0 = x0buf; out->x0_len = x0pos;
}

static void decode_read(const DecCtx *dc, uint64_t r, uint32_t rid) {
    const Model *m = dc->m;
    const uint8_t *params = dc->params + r * 8;
    uint8_t cfg = params[0]; uint8_t sq = params[1]; int32_t mean; uint16_t stdq;
    memcpy(&mean, params + 2, 4); memcpy(&stdq, params + 6, 2);
    ReadSigma rs = { sq, mean, stdq };
    uint32_t n; memcpy(&n, dc->meta + r * 54 + 50, 4);
    int16_t *out = malloc((size_t)n * 2 + 2);
    const uint8_t *rcbuf = dc->stream + dc->rc_offs[r];
    const uint8_t *ebbuf = dc->stream + dc->eb_offs[r];
    RCDec rc; rc_dec_init(&rc, rcbuf, dc->rc_lens[r]);
    BitR br; memset(&br, 0, sizeof(br)); br.in = ebbuf; br.len = dc->eb_lens[r];
    uint32_t pref[257];
    float bias[256]; memset(bias, 0, sizeof(bias));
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
            float f[NF];
            feat_compute(&st, &p, cfg, rs, i, f);
            uint32_t ctx = ctx_of(&p);
            mlp_probs(m, f, ctx, st.prev_sym, rid, pref, g_lr != 0.0f ? bias : NULL);
            uint32_t sym = tree_decode(&rc, pref, m->nsym);
            if (g_lr != 0.0f) {
                float lr = g_lr / (1.0f + g_decay * (float)bcount);
                bcount++;
                float inv = 1.0f / (float)pref[m->nsym];
                for (uint32_t s = 0; s < m->nsym; s++) {
                    float ps = (float)(pref[s + 1] - pref[s]) * inv;
                    bias[s] -= lr * (ps - (s == sym ? 1.0f : 0.0f));
                }
            }
            int e = S2_EB[sym];
            uint32_t ev = 0;
            if (e > 0) ev = br_get(&br, e);
            int32_t ri_sym;
            if (sym == 143) ri_sym = (int32_t)ev;
            else { ri_sym = S2_BASE[sym] + (int32_t)ev; if (S2_NEG[sym]) ri_sym = -ri_sym; }
            int32_t ri = p.ar1 ? ri_sym + ((p.prev_ri * p.ar1) >> 8) : ri_sym;
            int32_t x = pred_round(&p) + ri;
            out[cstart + i] = (int16_t)x;
            pred_update(&p, x, ri);
            fstate_update(&st, x, ri, e, sym);
        }
        cstart += cn;
    }
    dc->outs[r] = (uint8_t *)out; dc->lens[r] = n;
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
        decode_read(dc, (uint64_t)r, (uint32_t)r);
    }
    return NULL;
}

#include "sf_api_impl.c"
