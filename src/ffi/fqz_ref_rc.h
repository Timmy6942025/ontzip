// Reference-relative FASTQ sequence codec (FQZ9 v3, B10): 32-bit range coder
// (LZMA-style low/cache) and small adaptive models. Internal to fqz_ref.c.
#ifndef FQZ_REF_RC_H
#define FQZ_REF_RC_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint8_t *buf;
    size_t len, cap;
    uint64_t low;
    uint32_t range;
    uint8_t cache;
    uint64_t cache_size;
} RCEnc;

static void rc_enc_init(RCEnc *e, size_t cap) {
    if (cap < 4096) cap = 4096;
    e->buf = (uint8_t *)malloc(cap);
    e->len = 0;
    e->cap = e->buf ? cap : 0;
    e->low = 0;
    e->range = 0xFFFFFFFFu;
    e->cache = 0;
    e->cache_size = 1;
}

static inline void rc_put(RCEnc *e, uint8_t b) {
    if (!e->buf) return;
    if (e->len == e->cap) {
        size_t ncap = e->cap * 2;
        uint8_t *nb = (uint8_t *)realloc(e->buf, ncap);
        if (!nb) return;
        e->buf = nb;
        e->cap = ncap;
    }
    e->buf[e->len++] = b;
}

static inline void rc_shift_low(RCEnc *e) {
    if ((uint32_t)e->low < 0xFF000000u || (e->low >> 32) != 0) {
        uint8_t temp = e->cache;
        do {
            rc_put(e, (uint8_t)(temp + (uint8_t)(e->low >> 32)));
            temp = 0xFF;
        } while (--e->cache_size);
        e->cache = (uint8_t)((uint32_t)e->low >> 24);
    }
    e->cache_size++;
    e->low = (uint64_t)((uint32_t)e->low << 8);
}

static inline void rc_enc_norm(RCEnc *e) {
    while (e->range < (1u << 24)) {
        e->range <<= 8;
        rc_shift_low(e);
    }
}

static inline void rc_enc_bit(RCEnc *e, uint16_t *prob, int bit) {
    uint32_t bound = (e->range >> 11) * (uint32_t)(*prob);
    if (!bit) {
        e->range = bound;
        *prob = (uint16_t)(*prob + ((2048 - *prob) >> 5));
    } else {
        e->low += bound;
        e->range -= bound;
        *prob = (uint16_t)(*prob - (*prob >> 5));
    }
    rc_enc_norm(e);
}

static inline void rc_enc_direct(RCEnc *e, uint32_t v, int nbits) {
    for (int i = nbits - 1; i >= 0; i--) {
        e->range >>= 1;
        if ((v >> i) & 1u) e->low += e->range;
        rc_enc_norm(e);
    }
}

static inline void rc_enc_freq(RCEnc *e, uint32_t cum, uint32_t freq, uint32_t tot) {
    if (tot == 0 || freq == 0 || cum > tot - freq) {
        e->range = 1;
        rc_enc_norm(e);
        return;
    }
    e->range /= tot;
    e->low += (uint64_t)e->range * cum;
    e->range *= freq;
    rc_enc_norm(e);
}

static inline void rc_enc_flush(RCEnc *e) {
    for (int i = 0; i < 5; i++) rc_shift_low(e);
}

typedef struct {
    const uint8_t *buf;
    size_t len, pos;
    uint32_t range, code;
    uint64_t over;
} RCDec;

static inline uint8_t rc_get(RCDec *d) {
    if (d->pos < d->len) return d->buf[d->pos++];
    d->over++;
    return 0;
}

static void rc_dec_init(RCDec *d, const uint8_t *buf, size_t len) {
    d->buf = buf;
    d->len = len;
    d->pos = 0;
    d->range = 0xFFFFFFFFu;
    d->code = 0;
    d->over = 0;
    for (int i = 0; i < 5; i++) d->code = (d->code << 8) | rc_get(d);
}

static inline void rc_dec_norm(RCDec *d) {
    while (d->range < (1u << 24)) {
        d->range <<= 8;
        d->code = (d->code << 8) | rc_get(d);
    }
}

static inline int rc_dec_bit(RCDec *d, uint16_t *prob) {
    uint32_t bound = (d->range >> 11) * (uint32_t)(*prob);
    int bit;
    if (d->code < bound) {
        d->range = bound;
        *prob = (uint16_t)(*prob + ((2048 - *prob) >> 5));
        bit = 0;
    } else {
        d->code -= bound;
        d->range -= bound;
        *prob = (uint16_t)(*prob - (*prob >> 5));
        bit = 1;
    }
    rc_dec_norm(d);
    return bit;
}

static inline uint32_t rc_dec_direct(RCDec *d, int nbits) {
    uint32_t v = 0;
    for (int i = 0; i < nbits; i++) {
        d->range >>= 1;
        if (d->code >= d->range) {
            d->code -= d->range;
            v = (v << 1) | 1u;
        } else {
            v <<= 1;
        }
        rc_dec_norm(d);
    }
    return v;
}

static inline uint32_t rc_dec_freq_get(RCDec *d, uint32_t tot) {
    d->range /= tot;
    uint32_t v = d->code / d->range;
    return v < tot ? v : tot - 1;
}

static inline void rc_dec_freq_update(RCDec *d, uint32_t cum, uint32_t freq) {
    d->code -= d->range * cum;
    d->range *= freq;
    rc_dec_norm(d);
}

// ---- small adaptive frequency model (n <= 256) ----
typedef struct {
    uint16_t freq[256];
    uint32_t total;
    int n;
    uint32_t limit;
} FM;

static void fm_init(FM *m, int n, const uint16_t *initfreq, uint32_t limit) {
    m->n = n;
    m->limit = limit;
    m->total = 0;
    for (int i = 0; i < n; i++) {
        m->freq[i] = initfreq ? initfreq[i] : 1;
        m->total += m->freq[i];
    }
}

static inline void fm_update(FM *m, int s) {
    m->freq[s]++;
    m->total++;
    if (m->total >= m->limit) {
        uint32_t t = 0;
        for (int i = 0; i < m->n; i++) {
            uint16_t v = (uint16_t)((m->freq[i] + 1) >> 1);
            if (!v) v = 1;
            m->freq[i] = v;
            t += v;
        }
        m->total = t;
    }
}

static inline int fm_enc(RCEnc *e, FM *m, int s) {
    if (s < 0 || s >= m->n || m->freq[s] == 0) return -1;
    uint32_t cum = 0;
    for (int i = 0; i < s; i++) cum += m->freq[i];
    if (m->total == 0 || cum > m->total || m->freq[s] > m->total - cum) return -1;
    rc_enc_freq(e, cum, m->freq[s], m->total);
    fm_update(m, s);
    return 0;
}

static inline int fm_dec(RCDec *d, FM *m) {
    uint32_t v = rc_dec_freq_get(d, m->total);
    uint32_t cum = 0;
    int s = 0;
    while (s < m->n - 1 && cum + m->freq[s] <= v) {
        cum += m->freq[s];
        s++;
    }
    rc_dec_freq_update(d, cum, m->freq[s]);
    fm_update(m, s);
    return s;
}

// ---- adaptive exp-Golomb-ish unsigned integer model ----
typedef struct {
    uint16_t unary[33];
    uint16_t mant[33][32];
} UM;

static void um_init(UM *m) {
    for (int i = 0; i < 33; i++) {
        m->unary[i] = 1024;
        for (int j = 0; j < 32; j++) m->mant[i][j] = 1024;
    }
}

static inline void um_enc(RCEnc *e, UM *m, uint32_t v) {
    int b = 0;
    uint32_t x = v;
    while (x) { b++; x >>= 1; }
    for (int i = 0; i < b; i++) rc_enc_bit(e, &m->unary[i], 1);
    rc_enc_bit(e, &m->unary[b < 32 ? b : 32], 0);
    for (int j = b - 2; j >= 0; j--) rc_enc_bit(e, &m->mant[b][j], (int)((v >> j) & 1u));
}

static inline uint32_t um_dec(RCDec *d, UM *m) {
    int b = 0;
    for (;;) {
        int idx = b < 32 ? b : 32;
        int bit = rc_dec_bit(d, &m->unary[idx]);
        if (!bit) break;
        b++;
        if (b > 32) break;
    }
    if (b == 0) return 0;
    if (b > 31) return 0xFFFFFFFFu;
    uint32_t v = 1;
    for (int j = b - 2; j >= 0; j--) v = (v << 1) | (uint32_t)rc_dec_bit(d, &m->mant[b][j]);
    return v;
}

// ---- order-k context model for ACGT (adaptive counts) ----
typedef struct {
    uint16_t *cnt;
    uint32_t mask;
    int k;
    uint32_t limit;
} OKModel;

static int ok_init(OKModel *m, int k) {
    if (k < 0 || k > 12) return -1;
    m->k = k;
    size_t nctx = (size_t)1 << (2 * k);
    m->cnt = (uint16_t *)malloc(nctx * 4 * sizeof(uint16_t));
    if (!m->cnt) return -1;
    for (size_t i = 0; i < nctx * 4; i++) m->cnt[i] = 1;
    m->mask = (uint32_t)(nctx - 1);
    m->limit = 4096;
    return 0;
}

static void ok_free(OKModel *m) { free(m->cnt); m->cnt = NULL; }

static inline void ok_enc(RCEnc *e, OKModel *m, uint64_t *hist, int base) {
    uint32_t ctx = (uint32_t)(*hist & m->mask);
    uint16_t *c = m->cnt + (size_t)ctx * 4;
    uint32_t tot = (uint32_t)c[0] + c[1] + c[2] + c[3];
    uint32_t cum = 0;
    for (int i = 0; i < base; i++) cum += c[i];
    rc_enc_freq(e, cum, c[base], tot);
    c[base]++;
    if (tot + 1 >= m->limit) {
        for (int i = 0; i < 4; i++) c[i] = (uint16_t)((c[i] + 1) >> 1);
    }
    *hist = (*hist << 2) | (uint64_t)base;
}

static inline int ok_dec(RCDec *d, OKModel *m, uint64_t *hist) {
    uint32_t ctx = (uint32_t)(*hist & m->mask);
    uint16_t *c = m->cnt + (size_t)ctx * 4;
    uint32_t tot = (uint32_t)c[0] + c[1] + c[2] + c[3];
    uint32_t v = rc_dec_freq_get(d, tot);
    uint32_t cum = 0;
    int s = 0;
    while (s < 3 && cum + c[s] <= v) { cum += c[s]; s++; }
    rc_dec_freq_update(d, cum, c[s]);
    c[s]++;
    if (tot + 1 >= m->limit) {
        for (int i = 0; i < 4; i++) c[i] = (uint16_t)((c[i] + 1) >> 1);
    }
    *hist = (*hist << 2) | (uint64_t)s;
    return s;
}

#endif
