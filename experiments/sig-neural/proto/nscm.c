// Neural SCM codec prototype: quantized MLP over SCM1 features + 72-symbol range coder.
#include "scm_pred.h"
#include <time.h>
#include <sys/resource.h>

#define NSYM 72
#define TOT 16384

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
    uint32_t n_in, h1, h2, n_out, emb_dim, n_ctx, Sx, Sh, shift1, shift2;
    float sE;
    int8_t *W1q; int32_t *mult1, *b1q; float *s1;
    int8_t *W2q; int32_t *mult2, *b2q; float *s2;
    int8_t *W3q; float *s3, *b3;
    int8_t *Eq;
    int16_t *emb_q; // n_ctx * emb_dim precomputed int16
    size_t raw_len;
    uint8_t *raw;
} Model;

static void model_load(Model *m, const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    m->raw = malloc(n); m->raw_len = n;
    if (fread(m->raw, 1, n, f) != (size_t)n) exit(1);
    fclose(f);
    uint8_t *p = m->raw;
    if (memcmp(p, "NSM1", 4) != 0) { fprintf(stderr, "bad model magic\n"); exit(1); }
    p += 4;
    memcpy(&m->n_in, p, 4); p += 4; memcpy(&m->h1, p, 4); p += 4; memcpy(&m->h2, p, 4); p += 4;
    memcpy(&m->n_out, p, 4); p += 4; memcpy(&m->emb_dim, p, 4); p += 4; memcpy(&m->n_ctx, p, 4); p += 4;
    memcpy(&m->Sx, p, 4); p += 4; memcpy(&m->Sh, p, 4); p += 4; memcpy(&m->shift1, p, 4); p += 4; memcpy(&m->shift2, p, 4); p += 4;
    memcpy(&m->sE, p, 4); p += 4;
    m->W1q = (int8_t *)p; p += (size_t)m->n_in * m->h1;
    m->mult1 = (int32_t *)p; p += 4 * m->h1;
    m->b1q = (int32_t *)p; p += 4 * m->h1;
    m->s1 = (float *)p; p += 4 * m->h1;
    m->W2q = (int8_t *)p; p += (size_t)m->h1 * m->h2;
    m->mult2 = (int32_t *)p; p += 4 * m->h2;
    m->b2q = (int32_t *)p; p += 4 * m->h2;
    m->s2 = (float *)p; p += 4 * m->h2;
    m->W3q = (int8_t *)p; p += (size_t)m->h2 * m->n_out;
    m->s3 = (float *)p; p += 4 * m->n_out;
    m->b3 = (float *)p; p += 4 * m->n_out;
    m->Eq = (int8_t *)p; p += (size_t)m->n_ctx * m->emb_dim;
    if (getenv("NSCM_DEBUG3")) {
        fprintf(stderr, "C model: n_in=%u h1=%u h2=%u n_out=%u sE=%.6f W1q[0..3]=%d %d %d %d mult1[0..3]=%d %d %d %d b1q[0..3]=%d %d %d %d s1[0..3]=%.4f %.4f %.4f %.4f\n",
            m->n_in, m->h1, m->h2, m->n_out, m->sE, m->W1q[0], m->W1q[1], m->W1q[2], m->W1q[3],
            m->mult1[0], m->mult1[1], m->mult1[2], m->mult1[3], m->b1q[0], m->b1q[1], m->b1q[2], m->b1q[3],
            m->s1[0], m->s1[1], m->s1[2], m->s1[3]);
    }
    // precompute embedding int16 table
    m->emb_q = malloc(sizeof(int16_t) * m->n_ctx * m->emb_dim);
    double sc = (double)m->sE * m->Sx / 127.0;
    for (size_t i = 0; i < (size_t)m->n_ctx * m->emb_dim; i++) {
        int v = (int)llround(m->Eq[i] * sc);
        if (v < -32768) v = -32768; if (v > 32767) v = 32767;
        m->emb_q[i] = (int16_t)v;
    }
}

// ---------------- symbolization (72 symbols) ----------------
static inline uint32_t sym72_of(int32_t r, int *eb, uint32_t *ev) {
    int32_t a = r < 0 ? -r : r;
    uint32_t neg = r < 0 ? 1 : 0;
    if (a <= 3) { *eb = 0; *ev = 0; if (a == 0) return 0; return 1 + (uint32_t)(a - 1) * 2 + neg; }
    if (a >= 2044) { *eb = 16; *ev = (uint32_t)r & 0xFFFF; return 71; }
    for (int k = 0; k < 8; k++) {
        int32_t lo = 4 * ((1 << (k + 1)) - 1), w = 2 << k, hi = lo + 4 * w;
        if (a >= lo && a < hi) {
            uint32_t d = (uint32_t)(a - lo);
            *eb = k + 1; *ev = d & (uint32_t)(w - 1);
            return 7 + 8 * k + (d / (uint32_t)w) * 2 + neg;
        }
    }
    *eb = 16; *ev = (uint32_t)r & 0xFFFF; return 71;
}
static inline int32_t unsym72(uint32_t sym, uint32_t ev) {
    if (sym == 0) return 0;
    if (sym < 7) { int32_t a = (int32_t)((sym - 1) / 2) + 1; return ((sym - 1) & 1) ? -a : a; }
    if (sym == 71) return (int16_t)(ev & 0xFFFF);
    uint32_t k = (sym - 7) / 8, idx = (sym - 7) % 8;
    uint32_t neg = idx & 1, bucket = idx >> 1;
    int32_t lo = 4 * ((1 << (k + 1)) - 1), w = 2 << k;
    int32_t a = lo + (int32_t)(bucket * w + ev);
    return neg ? -a : a;
}

// ---------------- features (44) ----------------
typedef struct {
    int32_t r1, r2, r3, r4, r5, r6, r7, r8;
    int32_t x1, x2, x3, x4, x5, x6, x7, x8;
    int32_t vq, vf, vs, since, runlen, lastsign;
    double ema_slow;
} Hist;

static inline float clipf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float age_log_tab[64], since_log_tab[1001];
static void init_tabs(void) {
    for (int i = 0; i < 64; i++) age_log_tab[i] = (float)(log2(i + 1.0) / 6.0);
    for (int i = 0; i <= 1000; i++) since_log_tab[i] = (float)(log2(i + 1.0) / 6.0);
}
static inline float fast_exp(float x) {
    if (x < -87.0f) return 0.0f;
    float y = x * 1.44269504f;
    int i = (int)y;
    float f = y - (float)i;
    float p = 1.0f + f * (0.6931472f + f * (0.2402265f + f * 0.0555041f));
    union { uint32_t u; float f; } v;
    v.u = (uint32_t)(i + 127) << 23;
    return p * v.f;
}

static inline void compute_feat(const SPred *p, const Hist *h, int32_t sq, int32_t stdq, int32_t mean, float *f) {
    int32_t pred = pred_round(p);
    double lvl = (double)(p->level >> 8);
    double dn = ((lvl - p->mean) * 16.0 * p->inv_std) / 1048576.0;
    f[0] = clipf((float)((lvl - p->mean) / 64.0), -8, 8);
    f[1] = clipf(h->r1 / 64.0f, -8, 8);
    f[2] = clipf(h->r2 / 64.0f, -8, 8);
    f[3] = clipf(h->r3 / 64.0f, -8, 8);
    f[4] = clipf(h->r4 / 64.0f, -8, 8);
    f[5] = clipf(h->r5 / 64.0f, -8, 8);
    f[6] = clipf(h->r6 / 64.0f, -8, 8);
    f[7] = clipf(h->r7 / 64.0f, -8, 8);
    f[8] = clipf(h->r8 / 64.0f, -8, 8);
    f[9] = age_log_tab[p->age < 63 ? p->age : 63];
    f[10] = sq / 64.0f;
    f[11] = stdq / 128.0f;
    f[12] = clipf(h->vq / 64.0f, 0, 8);
    f[13] = clipf(h->vf / 64.0f, 0, 8);
    f[14] = clipf(h->vs / 64.0f, 0, 8);
    f[15] = clipf((h->r1 < 0 ? -h->r1 : h->r1) / 64.0f, 0, 8);
    f[16] = h->r1 < 0 ? 1.0f : 0.0f;
    f[17] = clipf((h->r1 - h->r2) / 64.0f, -8, 8);
    f[18] = clipf((h->x1 - pred) / 64.0f, -8, 8);
    f[19] = clipf((h->x2 - pred) / 64.0f, -8, 8);
    f[20] = clipf((h->x3 - pred) / 64.0f, -8, 8);
    f[21] = clipf((h->x4 - pred) / 64.0f, -8, 8);
    f[22] = clipf((h->x5 - pred) / 64.0f, -8, 8);
    f[23] = clipf((h->x6 - pred) / 64.0f, -8, 8);
    f[24] = clipf((h->x7 - pred) / 64.0f, -8, 8);
    f[25] = clipf((h->x8 - pred) / 64.0f, -8, 8);
    f[26] = clipf((h->r1 + h->r2 + h->r3 + h->r4) / 256.0f, -8, 8);
    int32_t m4 = 0; int32_t arr[4] = {h->r1, h->r2, h->r3, h->r4};
    for (int k = 0; k < 4; k++) { int32_t a = arr[k] < 0 ? -arr[k] : arr[k]; if (a > m4) m4 = a; }
    f[27] = clipf(m4 / 64.0f, 0, 8);
    double ms = 0; int32_t arr8[8] = {h->r1, h->r2, h->r3, h->r4, h->r5, h->r6, h->r7, h->r8};
    for (int k = 0; k < 8; k++) ms += (double)arr8[k] * arr8[k];
    f[28] = clipf((float)(sqrt(ms / 8.0) / 64.0), 0, 8);
    f[29] = since_log_tab[h->since > 1000 ? 1000 : h->since];
    f[30] = h->runlen / 8.0f;
    f[31] = clipf((float)(dn / 32.0), -2, 2);
    f[32] = p->T / 64.0f;
    f[33] = p->ramp / 32.0f;
    f[34] = p->kmult / 256.0f;
    f[35] = clipf((h->x1 - (float)h->ema_slow) / 64.0f, -8, 8);
    f[36] = clipf((h->x2 - (float)h->ema_slow) / 64.0f, -8, 8);
    f[37] = clipf((h->x3 - (float)h->ema_slow) / 64.0f, -8, 8);
    f[38] = clipf((h->x4 - (float)h->ema_slow) / 64.0f, -8, 8);
    f[39] = clipf(((float)h->ema_slow - p->mean) / 64.0f, -8, 8);
    f[40] = clipf((h->r1 * h->r2) / 4096.0f, -8, 8);
    f[41] = clipf((float)((h->x1 - h->x2) / 64.0), -8, 8);
    f[42] = clipf((float)((h->x1 - 2 * h->x2 + h->x3) / 64.0), -8, 8);
    f[43] = (p->age == 0) ? 1.0f : 0.0f;
    (void)mean;
}

static inline void hist_update(Hist *h, int32_t x, int32_t ri) {
    int32_t a = ri < 0 ? -ri : ri;
    h->vq = (h->vq * 9 + a * 4 + 5) / 10;
    h->vf = (h->vf * 3 + a + 2) / 4;
    h->vs = (h->vs * 31 + a + 16) / 32;
    if (a > 48) h->since = 0; else if (h->since < 1000) h->since++;
    int32_t sg = ri < 0 ? -1 : 1;
    if (sg == h->lastsign) h->runlen++; else { h->runlen = 1; h->lastsign = sg; }
    h->r8 = h->r7; h->r7 = h->r6; h->r6 = h->r5; h->r5 = h->r4; h->r4 = h->r3; h->r3 = h->r2; h->r2 = h->r1; h->r1 = ri;
    h->x8 = h->x7; h->x7 = h->x6; h->x6 = h->x5; h->x5 = h->x4; h->x4 = h->x3; h->x3 = h->x2; h->x2 = h->x1; h->x1 = x;
    h->ema_slow = h->ema_slow * 0.98 + x * 0.02;
}

// ---------------- MLP inference ----------------
static inline void mlp_probs(const Model *m, const float *f, uint32_t ctx, double *probs) {
    int16_t xq[128];
    for (uint32_t j = 0; j < 44; j++) {
        int v = (int)(f[j] * (double)m->Sx + (f[j] >= 0 ? 0.5 : -0.5));
        if (v < -32768) v = -32768; if (v > 32767) v = 32767;
        xq[j] = (int16_t)v;
    }
    const int16_t *eq = &m->emb_q[ctx * m->emb_dim];
    for (uint32_t d = 0; d < m->emb_dim; d++) xq[44 + d] = eq[d];
    int16_t h1q[256], h2q[256];
    for (uint32_t r = 0; r < m->h1; r++) {
        int32_t acc = 0;
        const int8_t *w = &m->W1q[(size_t)r * m->n_in];
        for (uint32_t j = 0; j < m->n_in; j++) acc += (int32_t)xq[j] * (int32_t)w[j];
        int64_t v = ((int64_t)acc * m->mult1[r] + (1LL << (m->shift1 - 1))) >> m->shift1;
        v += m->b1q[r];
        if (v < 0) v = 0; if (v > 32767) v = 32767;
        h1q[r] = (int16_t)v;
    }
    for (uint32_t r = 0; r < m->h2; r++) {
        int32_t acc = 0;
        const int8_t *w = &m->W2q[(size_t)r * m->h1];
        for (uint32_t j = 0; j < m->h1; j++) acc += (int32_t)h1q[j] * (int32_t)w[j];
        int64_t v = ((int64_t)acc * m->mult2[r] + (1LL << (m->shift2 - 1))) >> m->shift2;
        v += m->b2q[r];
        if (v < 0) v = 0; if (v > 32767) v = 32767;
        h2q[r] = (int16_t)v;
    }
    static int dbgcnt = 0;
    if (getenv("NSCM_DEBUG2") && dbgcnt < 2) {
        fprintf(stderr, "C xq[0..3]=%d %d %d %d emb=%d %d %d %d h1q[0..3]=%d %d %d %d\n", xq[0], xq[1], xq[2], xq[3], xq[44], xq[45], xq[46], xq[47], h1q[0], h1q[1], h1q[2], h1q[3]);
    }
    double logits[NSYM];
    double mx = -1e300;
    for (uint32_t r = 0; r < m->n_out; r++) {
        int32_t acc = 0;
        const int8_t *w = &m->W3q[(size_t)r * m->h2];
        for (uint32_t j = 0; j < m->h2; j++) acc += (int32_t)h2q[j] * (int32_t)w[j];
        double lg = (double)acc * ((double)m->s3[r] / (127.0 * (double)m->Sh)) + (double)m->b3[r];
        logits[r] = lg;
        if (lg > mx) mx = lg;
    }
    if (getenv("NSCM_DEBUG2") && dbgcnt < 2) {
        fprintf(stderr, "C h2q[0..3]=%d %d %d %d logits[0..3]=%.4f %.4f %.4f %.4f\n", h2q[0], h2q[1], h2q[2], h2q[3], logits[0], logits[1], logits[2], logits[3]);
        dbgcnt++;
    }
    double sum = 0;
    for (uint32_t r = 0; r < m->n_out; r++) { double e = fast_exp((float)(logits[r] - mx)); probs[r] = e; sum += e; }
    for (uint32_t r = 0; r < m->n_out; r++) probs[r] /= sum;
}

static inline void probs_to_freq(const double *probs, uint32_t *freq, uint32_t *cum) {
    int sum = 0; int best = 0; uint32_t bestf = 0;
    for (int s = 0; s < NSYM; s++) {
        int f = (int)(probs[s] * TOT + 0.5);
        if (f < 1) f = 1;
        freq[s] = (uint32_t)f; sum += f;
        if (freq[s] > bestf) { bestf = freq[s]; best = s; }
    }
    int diff = TOT - sum;
    if (diff != 0) {
        int nf = (int)freq[best] + diff;
        if (nf < 1) { // fallback: distribute
            freq[best] = 1; diff = TOT - (sum - (int)bestf + 1);
            for (int s = 0; s < NSYM && diff != 0; s++) {
                if (s == best) continue;
                int add = diff > 0 ? (diff < 1 ? diff : 1) : (diff > -1 ? diff : -1);
                if ((int)freq[s] + add >= 1) { freq[s] += add; diff -= add; }
            }
        } else freq[best] = (uint32_t)nf;
    }
    uint32_t c = 0;
    for (int s = 0; s < NSYM; s++) { cum[s] = c; c += freq[s]; }
    cum[NSYM] = c;
}

// ---------------- encode / decode ----------------
typedef struct {
    uint8_t *ontr_meta; size_t meta_len; // ONTR header + per-read metadata (raw)
    uint32_t n_reads;
    uint8_t *params; // per-read: first i16, sq u8, mean i16, stdq u16 (7 bytes)
    uint8_t *model; size_t model_len;
    uint8_t *rc; size_t rc_len;
    uint8_t *eb; size_t eb_len;
} Stream;

static void encode_corpus(const Corpus *c, const Model *m, Stream *st) {
    st->n_reads = (uint32_t)c->n_reads;
    // raw metadata: rebuild ONTR header + per-read metadata from the original buffer
    // We assume the ONTR buffer layout: header 16B, then per read 54B meta + samples.
    // Extract metadata by walking the original buffer.
    size_t meta_cap = 16 + c->n_reads * 54;
    st->ontr_meta = malloc(meta_cap); st->meta_len = 0;
    memcpy(st->ontr_meta, c->buf, 16); st->meta_len = 16;
    size_t pos = 16;
    for (uint64_t r = 0; r < c->n_reads; r++) {
        memcpy(st->ontr_meta + st->meta_len, c->buf + pos, 54); st->meta_len += 54;
        pos += 54 + (size_t)c->lens[r] * 2;
    }
    st->params = malloc(c->n_reads * 7);
    st->model = m->raw; st->model_len = m->raw_len;
    RCEnc rc; rc_enc_init(&rc);
    BitW bw; memset(&bw, 0, sizeof(bw));
    uint32_t freq[NSYM], cum[NSYM + 1];
    double probs[NSYM];
    float f[44];
    for (uint64_t r = 0; r < c->n_reads; r++) {
        const int16_t *s = c->sigs[r]; uint32_t n = c->lens[r];
        ReadSigma rs = read_sigma(s, n);
        uint8_t *pp = &st->params[r * 7];
        int16_t first = n > 0 ? s[0] : 0;
        int16_t mean16 = (int16_t)rs.mean;
        memcpy(pp, &first, 2); pp[2] = rs.sq; memcpy(pp + 3, &mean16, 2); memcpy(pp + 5, &rs.stdq, 2);
        if (n <= 1) continue;
        SPred p = pred_init(s[0], rs.sq, rs.mean, rs.stdq);
        Hist h; memset(&h, 0, sizeof(h)); h.since = 1000;
        for (int k = 0; k < 8; k++) { h.x1 = h.x2 = h.x3 = h.x4 = h.x5 = h.x6 = h.x7 = h.x8 = s[0]; }
        h.ema_slow = s[0];
        for (uint32_t i = 1; i < n; i++) {
            int32_t x = s[i];
            int32_t ri = x - pred_round(&p);
            uint32_t ctx = ctx_of(&p);
            compute_feat(&p, &h, rs.sq, rs.stdq, rs.mean, f);
            mlp_probs(m, f, ctx, probs);
            probs_to_freq(probs, freq, cum);
            int eb; uint32_t ev;
            uint32_t sy = sym72_of(ri, &eb, &ev);
            if (getenv("NSCM_DEBUG4") && r == 0 && i == 1) {
                fprintf(stderr, "FEAT");
                for (int q = 0; q < 44; q++) fprintf(stderr, " %.6f", f[q]);
                fprintf(stderr, "\n");
            }
            if (getenv("NSCM_DEBUG") && r == 0 && i <= 3) {
                int best = 0; for (int s2 = 1; s2 < NSYM; s2++) if (probs[s2] > probs[best]) best = s2;
                fprintf(stderr, "dbg r=%llu i=%u f0=%.4f f1=%.4f f9=%.4f f10=%.4f f11=%.4f ctx=%u sym=%u ptrue=%.5f best=%d pbest=%.5f\n",
                    (unsigned long long)r, i, f[0], f[1], f[9], f[10], f[11], ctx, sy, probs[sy], best, probs[best]);
            }
            rc_enc_sym(&rc, cum[sy], freq[sy]);
            if (eb > 0) bw_put(&bw, ev, eb);
            pred_update(&p, x, ri);
            hist_update(&h, x, ri);
        }
    }
    rc_enc_flush(&rc);
    bw_flush(&bw);
    st->rc = rc.out; st->rc_len = rc.len;
    st->eb = bw.out; st->eb_len = bw.len;
}

static void decode_corpus(const Stream *st, const Model *m, uint8_t **out_buf, size_t *out_len) {
    // parse metadata to get read lengths and sample offsets
    uint64_t n_reads = st->n_reads;
    uint32_t *lens = malloc(sizeof(uint32_t) * n_reads);
    size_t pos = 16;
    for (uint64_t r = 0; r < n_reads; r++) {
        memcpy(&lens[r], st->ontr_meta + pos + 50, 4);
        pos += 54;
    }
    size_t total_samples = 0;
    for (uint64_t r = 0; r < n_reads; r++) total_samples += lens[r];
    size_t raw_len = 16 + n_reads * 54 + total_samples * 2;
    uint8_t *out = malloc(raw_len);
    memcpy(out, st->ontr_meta, 16 + n_reads * 54);
    size_t opos = 16 + n_reads * 54;
    RCDec rd; rc_dec_init(&rd, st->rc, st->rc_len);
    BitR br; memset(&br, 0, sizeof(br)); br.in = st->eb; br.len = st->eb_len;
    uint32_t freq[NSYM], cum[NSYM + 1];
    double probs[NSYM];
    float f[44];
    for (uint64_t r = 0; r < n_reads; r++) {
        uint32_t n = lens[r];
        const uint8_t *pp = &st->params[r * 7];
        int16_t first; memcpy(&first, pp, 2);
        int32_t sq = pp[2];
        int16_t mean16; memcpy(&mean16, pp + 3, 2);
        uint16_t stdq; memcpy(&stdq, pp + 5, 2);
        int16_t *dst = (int16_t *)(out + opos);
        if (n > 0) dst[0] = first;
        if (n > 1) {
            SPred p = pred_init(first, sq, mean16, stdq);
            Hist h; memset(&h, 0, sizeof(h)); h.since = 1000;
            for (int k = 0; k < 8; k++) { h.x1 = h.x2 = h.x3 = h.x4 = h.x5 = h.x6 = h.x7 = h.x8 = first; }
            h.ema_slow = first;
            for (uint32_t i = 1; i < n; i++) {
                uint32_t ctx = ctx_of(&p);
                compute_feat(&p, &h, sq, stdq, mean16, f);
                mlp_probs(m, f, ctx, probs);
                probs_to_freq(probs, freq, cum);
                uint32_t target = rc_dec_getfreq(&rd);
                int sy = 0;
                while (sy < NSYM - 1 && cum[sy + 1] <= target) sy++;
                rc_dec_update(&rd, cum[sy], freq[sy]);
                int eb = 0; uint32_t ev = 0;
                if (sy == 71) { eb = 16; ev = br_get(&br, 16); }
                else if (sy >= 7) { uint32_t k = (sy - 7) / 8; eb = k + 1; ev = br_get(&br, eb); }
                int32_t ri = unsym72((uint32_t)sy, ev);
                int32_t x = pred_round(&p) + ri;
                if (x < -32768) x = -32768; if (x > 32767) x = 32767;
                dst[i] = (int16_t)x;
                pred_update(&p, x, ri);
                hist_update(&h, x, ri);
            }
        }
        opos += (size_t)n * 2;
    }
    *out_buf = out; *out_len = raw_len;
    free(lens);
}

static double now_sec(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec + ts.tv_nsec * 1e-9; }
static long peak_rss_kb(void) {
    struct rusage ru; getrusage(RUSAGE_SELF, &ru); return ru.ru_maxrss / 1024;
}

int main(int argc, char **argv) {
    const char *ontr = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    const char *model_path = argc > 2 ? argv[2] : "/tmp/sig_neural/model72.bin";
    init_tabs();
    Corpus c = load_corpus(ontr);
    Model m; model_load(&m, model_path);
    printf("corpus reads=%llu samples=%zu raw=%zu model=%zu B\n", (unsigned long long)c.n_reads, c.total, c.total * 2, m.raw_len);
    Stream st; memset(&st, 0, sizeof(st));
    double t0 = now_sec();
    encode_corpus(&c, &m, &st);
    double t1 = now_sec();
    size_t total = st.meta_len + c.n_reads * 7 + st.model_len + c.n_reads * 8 + st.rc_len + st.eb_len + 64;
    printf("encoded: meta=%zu params=%zu model=%zu rc=%zu eb=%zu total=%zu B = %.4f bits/sample (%.4f B/sample) enc=%.2f MB/s\n",
           st.meta_len, (size_t)c.n_reads * 7, st.model_len, st.rc_len, st.eb_len, total,
           total * 8.0 / c.total, (double)total / c.total, (c.total * 2.0 / 1e6) / (t1 - t0));
    uint8_t *dec = NULL; size_t dec_len = 0;
    double t2 = now_sec();
    decode_corpus(&st, &m, &dec, &dec_len);
    double t3 = now_sec();
    printf("decoded: %zu B in %.3fs = %.2f MB/s\n", dec_len, t3 - t2, (c.total * 2.0 / 1e6) / (t3 - t2));
    // verify samples byte-exact
    int ok = (dec_len == 16 + c.n_reads * 54 + c.total * 2);
    if (ok) {
        size_t pos = 16 + c.n_reads * 54;
        for (uint64_t r = 0; r < c.n_reads && ok; r++) {
            if (memcmp(dec + pos, c.sigs[r], (size_t)c.lens[r] * 2) != 0) ok = 0;
            pos += (size_t)c.lens[r] * 2;
        }
    }
    printf("roundtrip samples: %s\n", ok ? "OK" : "FAIL");
    printf("peak RSS: %ld MB\n", peak_rss_kb());
    return ok ? 0 : 1;
}
