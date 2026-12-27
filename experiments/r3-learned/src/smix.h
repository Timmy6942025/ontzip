#ifndef SMIX_H
#define SMIX_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "rc.h"

#define SM_N 9
#define SM_QLIMIT 16384
#define SM_OFF4 0ULL
#define SM_OFF6 (256ULL*4)
#define SM_OFF8 (SM_OFF6 + 4096ULL*4)
#define SM_OFF9 (SM_OFF8 + 65536ULL*4)
#define SM_OFF10 (SM_OFF9 + 262144ULL*4)
#define SM_OFF12 (SM_OFF10 + 1048576ULL*4)
#define SM_OFF14 (SM_OFF12 + 1048576ULL*4)
#define SM_OFF16 (SM_OFF14 + 1048576ULL*4)
#define SM_OFFM (SM_OFF16 + 1048576ULL*4)
#define SM_TOTAL (SM_OFFM + 21ULL*4)
static const uint64_t SM_OFFS[9] = {SM_OFF4, SM_OFF6, SM_OFF8, SM_OFF9, SM_OFF10, SM_OFF12, SM_OFF14, SM_OFF16, SM_OFFM};

typedef struct {
    uint32_t *counts;
    int32_t *w;
    uint32_t *recip;
    int32_t *stretch;
    uint32_t *squash;
    uint16_t *apm;
    uint8_t *hist;
    uint32_t *table;
    uint64_t hist_len, hist_cap;
    uint64_t mpos, mlen, hctx, rlen;
    uint16_t *prob_out; size_t prob_pos;
} SMix;

static inline void sm_make_recip(uint32_t *r) {
    for (uint64_t n = 0; n < 16384; n++) r[n] = (uint32_t)(65536ULL / (n + 1));
}
static inline void sm_make_stretch(int32_t *t) {
    for (uint64_t p = 0; p < 4096; p++) {
        double pf = (p == 0) ? 0.5 : (p == 4095 ? 4095.5 : (double)p);
        int v = (int)(log(pf / (4096.0 - pf)) * 256.0);
        if (v < -2047) v = -2047; if (v > 2047) v = 2047;
        t[p] = v;
    }
}
static inline void sm_make_squash(uint32_t *t) {
    for (uint64_t x = 0; x < 4096; x++) {
        double xf = ((double)x - 2048.0) / 256.0;
        uint32_t p = (uint32_t)(4096.0 / (1.0 + exp(-xf)));
        if (p < 1) p = 1; if (p > 4095) p = 4095;
        t[x] = p;
    }
}
static inline void sm_make_apm(uint16_t *t, uint64_t n) {
    for (uint64_t i = 0; i < n; i++) {
        uint64_t bin = i % 33;
        int v = (int)(bin * 128);
        if (v < 1) v = 1; if (v > 4095) v = 4095;
        t[i] = (uint16_t)v;
    }
}
static inline void smix_init(SMix *m, uint64_t total) {
    m->counts = (uint32_t*)calloc(SM_TOTAL, 4);
    m->w = (int32_t*)malloc(4*4*SM_N*4);
    for (int i = 0; i < 4*4*SM_N; i++) m->w[i] = 65536 / SM_N;
    m->recip = (uint32_t*)malloc(16384*4); sm_make_recip(m->recip);
    m->stretch = (int32_t*)malloc(4096*4); sm_make_stretch(m->stretch);
    m->squash = (uint32_t*)malloc(4096*4); sm_make_squash(m->squash);
    m->apm = (uint16_t*)malloc(4*4*33*2); sm_make_apm(m->apm, 4*4*33);
    m->hist_cap = total < 268435456ULL ? total : 268435456ULL;
    m->hist = (uint8_t*)malloc(m->hist_cap);
    m->table = (uint32_t*)calloc(1u<<22, 4);
    m->hist_len = 0; m->mpos = 0; m->mlen = 0; m->hctx = 0; m->rlen = 0;
    m->prob_out = NULL; m->prob_pos = 0;
}
static inline void smix_free(SMix *m) {
    free(m->counts); free(m->w); free(m->recip); free(m->stretch); free(m->squash);
    free(m->apm); free(m->hist); free(m->table);
}
static inline void sm_reset_read(SMix *m) { m->mpos = 0; m->mlen = 0; m->hctx = 0; m->rlen = 0; }
static inline uint32_t sm_qpred(const uint32_t *counts, const uint32_t *recip, uint64_t idx) {
    uint32_t v = counts[idx];
    uint32_t n0 = v & 0xFFFF, n1 = v >> 16;
    uint32_t n = n0 + n1;
    uint32_t p = (uint32_t)(((uint64_t)(2*n1 + 1) * recip[n]) >> 5);
    if (p < 1) p = 1; if (p > 4095) p = 4095;
    return p;
}
static inline void sm_upd(uint32_t *counts, uint64_t idx, uint32_t bit) {
    uint32_t v = counts[idx];
    uint32_t n0 = v & 0xFFFF, n1 = v >> 16;
    if (bit) n1++; else n0++;
    if (n0 + n1 >= SM_QLIMIT) { n0 = (n0 + 1) >> 1; n1 = (n1 + 1) >> 1; }
    counts[idx] = n0 | (n1 << 16);
}
static inline uint64_t sm_match_ctx(const SMix *m) {
    if (m->mlen >= 16 && m->mpos < m->hist_len) {
        uint64_t psym = m->hist[m->mpos];
        uint64_t b = (m->mlen <= 16) ? 0 : (m->mlen <= 20) ? 1 : (m->mlen <= 32) ? 2 : (m->mlen <= 64) ? 3 : 4;
        return 1 + b*4 + psym;
    }
    return 0;
}
static inline void sm_ctxs(const SMix *m, uint64_t hist, uint64_t *ctxs) {
    uint64_t c4 = hist & 0xFF;
    uint64_t c6 = hist & 0xFFF;
    uint64_t c8 = hist & 0xFFFF;
    uint64_t c9 = hist & 0x3FFFF;
    uint64_t c10 = hist & 0xFFFFF;
    uint64_t c12 = ((hist & 0xFFFFF) ^ (((hist >> 20) & 0xF) * 0x9E37ULL)) & 0xFFFFF;
    uint64_t c14 = ((hist & 0xFFFFF) ^ (((hist >> 20) & 0xFF) * 0x9E37ULL)) & 0xFFFFF;
    uint64_t c16 = ((hist & 0xFFFFF) ^ (((hist >> 20) & 0xFFF) * 0x9E37ULL)) & 0xFFFFF;
    uint64_t cm = sm_match_ctx(m);
    ctxs[0]=c4; ctxs[1]=c6; ctxs[2]=c8; ctxs[3]=c9; ctxs[4]=c10; ctxs[5]=c12; ctxs[6]=c14; ctxs[7]=c16; ctxs[8]=cm;
}
static inline void smix_bit_enc(RangeEnc *e, SMix *m, const uint64_t *ctxs, uint64_t prevb, uint64_t node, uint32_t bit) {
    uint64_t idxs[SM_N]; int64_t sts[SM_N];
    uint64_t wb = (node * 4 + prevb) * SM_N;
    int64_t dot = 0;
    for (int k = 0; k < SM_N; k++) {
        uint64_t idx = SM_OFFS[k] + ctxs[k]*4 + node;
        idxs[k] = idx;
        int64_t st = m->stretch[sm_qpred(m->counts, m->recip, idx)];
        sts[k] = st;
        dot += (int64_t)m->w[wb + k] * st;
    }
    int32_t logit = (int32_t)(dot >> 16);
    if (logit < -2047) logit = -2047; if (logit > 2047) logit = 2047;
    uint32_t pmix = m->squash[logit + 2048];
    uint64_t abase = (node * 4 + prevb) * 33;
    uint64_t bin = pmix >> 7;
    uint32_t frac = pmix & 127;
    uint32_t t0 = m->apm[abase + bin], t1 = m->apm[abase + bin + 1];
    uint32_t papm = (t0 * (128 - frac) + t1 * frac) >> 7;
    int32_t pfin = (int32_t)((pmix + 3 * papm) >> 2);
    if (pfin < 1) pfin = 1; if (pfin > 4095) pfin = 4095;
    if (m->prob_out) m->prob_out[m->prob_pos++] = (uint16_t)pfin;
    rc_encode_bit(e, bit, (uint32_t)pfin);
    int32_t target = (int32_t)(bit << 12);
    int32_t v0 = (int32_t)t0 + ((target - (int32_t)t0) >> 5);
    int32_t v1 = (int32_t)t1 + ((target - (int32_t)t1) >> 5);
    if (v0 < 1) v0 = 1; if (v0 > 4095) v0 = 4095;
    if (v1 < 1) v1 = 1; if (v1 > 4095) v1 = 4095;
    m->apm[abase + bin] = (uint16_t)v0; m->apm[abase + bin + 1] = (uint16_t)v1;
    int64_t err = (int64_t)target - (int64_t)pmix;
    for (int k = 0; k < SM_N; k++) {
        int32_t nw = m->w[wb + k] + (int32_t)((err * sts[k]) >> 14);
        if (nw < -262144) nw = -262144; if (nw > 262144) nw = 262144;
        m->w[wb + k] = nw;
        sm_upd(m->counts, idxs[k], bit);
    }
}
static inline uint32_t smix_bit_dec(RangeDec *d, SMix *m, const uint64_t *ctxs, uint64_t prevb, uint64_t node) {
    uint64_t idxs[SM_N]; int64_t sts[SM_N];
    uint64_t wb = (node * 4 + prevb) * SM_N;
    int64_t dot = 0;
    for (int k = 0; k < SM_N; k++) {
        uint64_t idx = SM_OFFS[k] + ctxs[k]*4 + node;
        idxs[k] = idx;
        int64_t st = m->stretch[sm_qpred(m->counts, m->recip, idx)];
        sts[k] = st;
        dot += (int64_t)m->w[wb + k] * st;
    }
    int32_t logit = (int32_t)(dot >> 16);
    if (logit < -2047) logit = -2047; if (logit > 2047) logit = 2047;
    uint32_t pmix = m->squash[logit + 2048];
    uint64_t abase = (node * 4 + prevb) * 33;
    uint64_t bin = pmix >> 7;
    uint32_t frac = pmix & 127;
    uint32_t t0 = m->apm[abase + bin], t1 = m->apm[abase + bin + 1];
    uint32_t papm = (t0 * (128 - frac) + t1 * frac) >> 7;
    int32_t pfin = (int32_t)((pmix + 3 * papm) >> 2);
    if (pfin < 1) pfin = 1; if (pfin > 4095) pfin = 4095;
    uint32_t bit = rc_decode_bit(d, (uint32_t)pfin);
    int32_t target = (int32_t)(bit << 12);
    int32_t v0 = (int32_t)t0 + ((target - (int32_t)t0) >> 5);
    int32_t v1 = (int32_t)t1 + ((target - (int32_t)t1) >> 5);
    if (v0 < 1) v0 = 1; if (v0 > 4095) v0 = 4095;
    if (v1 < 1) v1 = 1; if (v1 > 4095) v1 = 4095;
    m->apm[abase + bin] = (uint16_t)v0; m->apm[abase + bin + 1] = (uint16_t)v1;
    int64_t err = (int64_t)target - (int64_t)pmix;
    for (int k = 0; k < SM_N; k++) {
        int32_t nw = m->w[wb + k] + (int32_t)((err * sts[k]) >> 14);
        if (nw < -262144) nw = -262144; if (nw > 262144) nw = 262144;
        m->w[wb + k] = nw;
        sm_upd(m->counts, idxs[k], bit);
    }
    return bit;
}
static inline void sm_update(SMix *m, uint32_t sym) {
    if (m->mlen >= 16) {
        uint8_t pred = m->hist[m->mpos];
        if (pred == (uint8_t)sym) { m->mpos++; m->mlen++; }
        else { m->mlen = 0; m->mpos = 0; }
    }
    m->hist[m->hist_len++] = (uint8_t)sym;
    m->hctx = ((m->hctx << 2) | (uint64_t)sym) & 0xFFFFFFFFULL;
    m->rlen++;
    uint64_t h = ((m->hctx * 2654435761ULL) >> 32) & 0x3FFFFFULL;
    uint64_t p = m->table[h];
    uint64_t hl = m->hist_len;
    if (m->mlen < 16 && m->rlen >= 16 && p >= 16 && p < hl) {
        int ok = 1;
        for (int k = 0; k < 16; k++) if (m->hist[p - 16 + k] != m->hist[hl - 16 + k]) { ok = 0; break; }
        if (ok) { m->mpos = p; m->mlen = 16; }
    }
    m->table[h] = (uint32_t)hl;
}
static inline void smix_enc_base(RangeEnc *e, SMix *m, uint64_t hist, uint64_t prevb, uint32_t sym) {
    uint64_t ctxs[SM_N];
    sm_ctxs(m, hist, ctxs);
    uint32_t b0 = sym >> 1;
    smix_bit_enc(e, m, ctxs, prevb, 1, b0);
    smix_bit_enc(e, m, ctxs, prevb, 2 + b0, sym & 1);
    sm_update(m, sym);
}
static inline uint32_t smix_dec_base(RangeDec *d, SMix *m, uint64_t hist, uint64_t prevb) {
    uint64_t ctxs[SM_N];
    sm_ctxs(m, hist, ctxs);
    uint32_t b0 = smix_bit_dec(d, m, ctxs, prevb, 1);
    uint32_t b1 = smix_bit_dec(d, m, ctxs, prevb, 2 + b0);
    uint32_t sym = (b0 << 1) | b1;
    sm_update(m, sym);
    return sym;
}
#endif
