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
static int g_alpha = 32, g_beta = 2, g_limit = 2048;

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

static void model_load(Model *m, const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    m->raw = malloc(n); m->raw_len = n;
    if (fread(m->raw, 1, n, f) != (size_t)n) exit(1);
    fclose(f);
    uint8_t *p = m->raw;
    if (memcmp(p, "SFM1", 4) != 0) { fprintf(stderr, "bad model magic\n"); exit(1); }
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

static inline void mlp_probs(const Model *m, const float *f, uint32_t ctx, uint32_t psym, uint32_t rid, uint32_t *pref) {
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
        float lg = (float)acc * m->sw3[r] + m->b3[r];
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


static inline void adapt_pref(const uint32_t *pref, const uint16_t *cnt, uint32_t tot, uint32_t nsym, uint32_t *pref2) {
    uint32_t S = pref[nsym];
    uint32_t den = tot + (uint32_t)g_alpha;
    uint64_t inv = ((uint64_t)1 << 32) / den;
    uint32_t acc = 0; pref2[0] = 0;
    int b = g_beta, a = g_alpha;
    for (uint32_t s = 0; s < nsym; s++) {
        uint32_t pn = pref[s + 1] - pref[s];
        uint32_t pa = (uint32_t)(((uint64_t)cnt[s] * S + (uint64_t)a * pn) * inv >> 32);
        uint32_t pf = (uint32_t)(((16 - b) * pn + b * pa) >> 4);
        if (pf < 1) pf = 1;
        acc += pf; pref2[s + 1] = acc;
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

static void encode_read(const Corpus *c, const Model *m, const ReadSigma *rs, uint8_t cfg, uint64_t r, ReadOut *out) {
    const int16_t *s = c->sigs[r]; uint32_t n = c->lens[r];
    RCEnc rc; rc_enc_init(&rc);
    BitW bw; memset(&bw, 0, sizeof(bw));
    size_t nchunks = (n + CHUNK - 1) / CHUNK;
    uint8_t *x0buf = malloc(nchunks * 2 + 2); size_t x0pos = 0;
    uint32_t pref[257], pref2[257];
    uint16_t *cnt = calloc((size_t)1080 * 144, 2);
    uint32_t *tot = calloc(1080, 4);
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
            mlp_probs(m, f, ctx, st.prev_sym, (uint32_t)r, pref);
            const uint32_t *use = pref;
            if (g_beta > 0) {
                adapt_pref(pref, cnt + (size_t)ctx * 144, tot[ctx], m->nsym, pref2);
                use = pref2;
                uint16_t *c = cnt + (size_t)ctx * 144;
                c[sym]++; uint32_t t = ++tot[ctx];
                if (t >= (uint32_t)g_limit) {
                    uint32_t nt = 0;
                    for (uint32_t s = 0; s < m->nsym; s++) { c[s] = (uint16_t)((c[s] + 1) >> 1); nt += c[s]; }
                    tot[ctx] = nt;
                }
            }
            tree_encode(&rc, use, sym, m->nsym);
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

static void decode_read(const DecCtx *dc, uint64_t r) {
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
    uint32_t pref[257], pref2[257];
    uint16_t *cnt = calloc((size_t)1080 * 144, 2);
    uint32_t *tot = calloc(1080, 4);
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
            mlp_probs(m, f, ctx, st.prev_sym, (uint32_t)r, pref);
            const uint32_t *use = pref;
            if (g_beta > 0) { adapt_pref(pref, cnt + (size_t)ctx * 144, tot[ctx], m->nsym, pref2); use = pref2; }
            uint32_t sym = tree_decode(&rc, use, m->nsym);
            if (g_beta > 0) {
                uint16_t *c = cnt + (size_t)ctx * 144;
                c[sym]++; uint32_t t = ++tot[ctx];
                if (t >= (uint32_t)g_limit) {
                    uint32_t nt = 0;
                    for (uint32_t s = 0; s < m->nsym; s++) { c[s] = (uint16_t)((c[s] + 1) >> 1); nt += c[s]; }
                    tot[ctx] = nt;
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
        encode_read(ec->c, ec->m, &ec->rs[r], ec->cfgs[r], (uint64_t)r, &ec->outs[r]);
    }
    return NULL;
}
static void *dec_worker(void *arg) {
    DecCtx *dc = (DecCtx *)arg;
    for (;;) {
        pthread_mutex_lock(&dc->mu); int r = dc->next; if (r < (int)dc->nreads) dc->next++; pthread_mutex_unlock(&dc->mu);
        if (r >= (int)dc->nreads) break;
        decode_read(dc, (uint64_t)r);
    }
    return NULL;
}

static double now_sec(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec + ts.tv_nsec * 1e-9; }

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: %s enc|dec in out [model] [threads]\n", argv[0]); return 1; }
    const char *e1 = getenv("SF_ALPHA"); if (e1) g_alpha = atoi(e1);
    const char *e2 = getenv("SF_BETA"); if (e2) g_beta = atoi(e2);
    const char *e3 = getenv("SF_LIMIT"); if (e3) g_limit = atoi(e3);
    const char *mode = argv[1];
    const char *in_path = argv[2];
    const char *out_path = argv[3];
    int nthreads = 8;
    if (strcmp(mode, "enc") == 0) {
        const char *model_path = argc > 4 ? argv[4] : "/tmp/sig_frontier/model.sfm";
        if (argc > 5) nthreads = atoi(argv[5]);
        Model m; model_load(&m, model_path);
        Corpus c = load_corpus(in_path);
        ReadSigma *rs = malloc(sizeof(ReadSigma) * c.n_reads);
        uint8_t *cfgs = calloc(c.n_reads, 1);
        uint32_t *counts = calloc((size_t)NCTX * NSYM, sizeof(uint32_t));
        uint16_t *freq = calloc((size_t)NCTX * NSYM, sizeof(uint16_t));
        uint16_t *log2t = calloc(8193, sizeof(uint16_t));
        for (int f = 2; f <= 8192; f++) log2t[f] = log2_fix(f);
        for (uint64_t r = 0; r < c.n_reads; r++) rs[r] = read_sigma(c.sigs[r], c.lens[r]);
        for (uint64_t r = 0; r < c.n_reads; r++) collect(c.sigs[r], c.lens[r], rs[r], 0, counts);
        normalize(counts, NCTX, NSYM, freq);
        for (int it = 0; it < 2; it++) {
            for (uint64_t r = 0; r < c.n_reads; r++) {
                uint32_t n = c.lens[r]; if (n <= 1) continue;
                uint32_t nn = n > SUB ? SUB : n; uint64_t best = ~0ULL; int bc = 0;
                for (int ci = 0; ci < NCFG; ci++) { uint64_t cost = eval_cfg(c.sigs[r], nn, rs[r], ci, freq, log2t); if (cost < best) { best = cost; bc = ci; } }
                cfgs[r] = (uint8_t)bc;
            }
            memset(counts, 0, (size_t)NCTX * NSYM * sizeof(uint32_t));
            for (uint64_t r = 0; r < c.n_reads; r++) collect(c.sigs[r], c.lens[r], rs[r], cfgs[r], counts);
            normalize(counts, NCTX, NSYM, freq);
        }
        free(counts); free(freq); free(log2t);
        ReadOut *outs = calloc(c.n_reads, sizeof(ReadOut));
        EncCtx ec = { &c, &m, rs, cfgs, outs, 0, PTHREAD_MUTEX_INITIALIZER };
        double t0 = now_sec();
        if (nthreads <= 1) { for (uint64_t r = 0; r < c.n_reads; r++) encode_read(&c, &m, &rs[r], cfgs[r], r, &outs[r]); }
        else {
            pthread_t th[MAX_THREADS]; if (nthreads > MAX_THREADS) nthreads = MAX_THREADS;
            for (int t = 0; t < nthreads; t++) pthread_create(&th[t], NULL, enc_worker, &ec);
            for (int t = 0; t < nthreads; t++) pthread_join(th[t], NULL);
        }
        double t1 = now_sec();
        // write stream
        FILE *f = fopen(out_path, "wb"); if (!f) { perror(out_path); return 1; }
        fwrite("SF01", 1, 4, f);
        uint32_t ver = 1; fwrite(&ver, 4, 1, f);
        uint64_t nreads = c.n_reads; fwrite(&nreads, 8, 1, f);
        uint32_t mlen = (uint32_t)m.raw_len; fwrite(&mlen, 4, 1, f);
        fwrite(m.raw, 1, m.raw_len, f);
        // metadata raw 54*nreads
        for (uint64_t r = 0; r < c.n_reads; r++) fwrite((const uint8_t *)c.sigs[r] - 54, 1, 54, f);
        // params: cfg(1), sq(1), mean(4), stdq(2)
        for (uint64_t r = 0; r < c.n_reads; r++) {
            uint8_t p8[8]; p8[0] = cfgs[r]; p8[1] = rs[r].sq; memcpy(p8 + 2, &rs[r].mean, 4); memcpy(p8 + 6, &rs[r].stdq, 2);
            fwrite(p8, 1, 8, f);
        }
        uint64_t total_rc = 0, total_eb = 0, total_x0 = 0;
        for (uint64_t r = 0; r < c.n_reads; r++) { uint32_t l = (uint32_t)outs[r].rc_len; fwrite(&l, 4, 1, f); total_rc += l; }
        for (uint64_t r = 0; r < c.n_reads; r++) { uint32_t l = (uint32_t)outs[r].eb_len; fwrite(&l, 4, 1, f); total_eb += l; }
        for (uint64_t r = 0; r < c.n_reads; r++) { uint32_t l = (uint32_t)outs[r].x0_len; fwrite(&l, 4, 1, f); total_x0 += l; }
        for (uint64_t r = 0; r < c.n_reads; r++) fwrite(outs[r].rc, 1, outs[r].rc_len, f);
        for (uint64_t r = 0; r < c.n_reads; r++) fwrite(outs[r].eb, 1, outs[r].eb_len, f);
        for (uint64_t r = 0; r < c.n_reads; r++) fwrite(outs[r].x0, 1, outs[r].x0_len, f);
        long fsize = ftell(f); fclose(f);
        struct rusage ru; getrusage(RUSAGE_SELF, &ru);
        double raw_bytes = (double)c.total * 2.0;
        printf("enc: %s -> %s bytes=%ld samples=%llu bits/sample=%.5f rc=%llu eb=%llu model=%zu meta=%llu enc_s=%.2f enc_MBps=%.2f rss_MB=%.1f\n",
               in_path, out_path, fsize, (unsigned long long)c.total, fsize * 8.0 / (double)c.total,
               (unsigned long long)total_rc, (unsigned long long)total_eb, m.raw_len, (unsigned long long)(54 * c.n_reads),
               t1 - t0, raw_bytes / 1e6 / (t1 - t0), ru.ru_maxrss / 1048576.0);
        return 0;
    } else if (strcmp(mode, "dec") == 0) {
        if (argc > 4) nthreads = atoi(argv[4]);
        FILE *f = fopen(in_path, "rb"); if (!f) { perror(in_path); return 1; }
        fseek(f, 0, SEEK_END); long flen = ftell(f); fseek(f, 0, SEEK_SET);
        uint8_t *buf = malloc(flen); if (fread(buf, 1, flen, f) != (size_t)flen) return 1; fclose(f);
        uint8_t *p = buf;
        if (memcmp(p, "SF01", 4) != 0) { fprintf(stderr, "bad magic\n"); return 1; }
        p += 4; uint32_t ver; memcpy(&ver, p, 4); p += 4;
        uint64_t nreads; memcpy(&nreads, p, 8); p += 8;
        uint32_t mlen; memcpy(&mlen, p, 4); p += 4;
        // write model to temp? model_load takes path; parse directly by writing temp file
        char tmp_model[256]; snprintf(tmp_model, sizeof(tmp_model), "/tmp/sig_frontier/_model_tmp.sfm");
        FILE *mf = fopen(tmp_model, "wb"); fwrite(p, 1, mlen, mf); fclose(mf);
        Model m; model_load(&m, tmp_model);
        p += mlen;
        const uint8_t *meta = p; p += 54 * nreads;
        const uint8_t *params = p; p += 8 * nreads;
        uint32_t *rc_lens = malloc(4 * nreads); memcpy(rc_lens, p, 4 * nreads); p += 4 * nreads;
        uint32_t *eb_lens = malloc(4 * nreads); memcpy(eb_lens, p, 4 * nreads); p += 4 * nreads;
        uint32_t *x0_lens = malloc(4 * nreads); memcpy(x0_lens, p, 4 * nreads); p += 4 * nreads;
        uint64_t *rc_offs = malloc(8 * nreads), *eb_offs = malloc(8 * nreads), *x0_offs = malloc(8 * nreads);
        uint64_t off = (uint64_t)(p - buf);
        for (uint64_t r = 0; r < nreads; r++) { rc_offs[r] = off; off += rc_lens[r]; }
        for (uint64_t r = 0; r < nreads; r++) { eb_offs[r] = off; off += eb_lens[r]; }
        for (uint64_t r = 0; r < nreads; r++) { x0_offs[r] = off; off += x0_lens[r]; }
        uint8_t **outs = calloc(nreads, sizeof(uint8_t *)); uint32_t *lens = calloc(nreads, 4);
        DecCtx dc; memset(&dc, 0, sizeof(dc));
        dc.m = &m; dc.stream = buf; dc.stream_len = flen; dc.meta = meta; dc.params = params;
        dc.rc_lens = rc_lens; dc.eb_lens = eb_lens; dc.rc_offs = rc_offs; dc.eb_offs = eb_offs; dc.x0 = buf; dc.x0_offs = x0_offs;
        dc.outs = outs; dc.lens = lens; dc.nreads = (int)nreads; pthread_mutex_init(&dc.mu, NULL);
        double t0 = now_sec();
        if (nthreads <= 1) { for (uint64_t r = 0; r < nreads; r++) decode_read(&dc, r); }
        else {
            pthread_t th[MAX_THREADS]; if (nthreads > MAX_THREADS) nthreads = MAX_THREADS;
            for (int t = 0; t < nthreads; t++) pthread_create(&th[t], NULL, dec_worker, &dc);
            for (int t = 0; t < nthreads; t++) pthread_join(th[t], NULL);
        }
        double t1 = now_sec();
        FILE *of = fopen(out_path, "wb"); if (!of) { perror(out_path); return 1; }
        fwrite("ONTR", 1, 4, of); uint32_t v1 = 1; fwrite(&v1, 4, 1, of); fwrite(&nreads, 8, 1, of);
        uint64_t total = 0;
        for (uint64_t r = 0; r < nreads; r++) { fwrite(meta + r * 54, 1, 54, of); fwrite(outs[r], 2, lens[r], of); total += lens[r]; }
        fclose(of);
        struct rusage ru; getrusage(RUSAGE_SELF, &ru);
        printf("dec: %s -> %s samples=%llu dec_s=%.2f dec_MBps=%.2f rss_MB=%.1f\n", in_path, out_path, (unsigned long long)total, t1 - t0, total * 2.0 / 1e6 / (t1 - t0), ru.ru_maxrss / 1048576.0);
        return 0;
    }
    return 1;
}
