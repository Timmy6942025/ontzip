#ifndef MODEL_H
#define MODEL_H
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#ifdef __ARM_NEON
#include <arm_neon.h>
#endif

typedef struct {
    int nfeat, D, H1, H2, nout;
    int Dpad, H1pad, H2pad;
    int card[128], dim[128];
    float *E_scale;
    int8_t *E_buf;
    size_t *E_off;
    float s_h1, s_h2;
    int8_t *W0; float *s_W0, *b0;
    int8_t *W1; float *s_W1, *b1;
    int8_t *Wout; float *s_Wout, *bout;
    float *gmean5, *gmean7;
    int g5len, g7len;
    uint8_t alphabet[256];
    int has_alphabet;
} Model;

typedef struct { const uint8_t *p; size_t len, pos; } MemReader;
static inline int mr_read(MemReader *r, void *dst, size_t n) {
    if (r->pos + n > r->len) return 0;
    memcpy(dst, r->p + r->pos, n); r->pos += n; return 1;
}
static inline int8_t *m_alloc_read(MemReader *r, size_t n) {
    int8_t *p = (int8_t*)malloc(n);
    if (!mr_read(r, p, n)) { fprintf(stderr, "model read fail\n"); exit(1); }
    return p;
}
static inline float *m_alloc_read_f32(MemReader *r, size_t n) {
    float *p = (float*)malloc(n * 4);
    if (!mr_read(r, p, n * 4)) { fprintf(stderr, "model read fail\n"); exit(1); }
    return p;
}
static inline int model_load_buf(Model *m, const uint8_t *buf, size_t len) {
    MemReader r = { buf, len, 0 };
    char magic[4];
    if (!mr_read(&r, magic, 4) || memcmp(magic, "R3MQ", 4) != 0) { fprintf(stderr, "bad model magic\n"); return 0; }
    uint32_t hdr[5];
    if (!mr_read(&r, hdr, 20)) return 0;
    m->nfeat = hdr[0]; m->D = hdr[1]; m->H1 = hdr[2]; m->H2 = hdr[3]; m->nout = hdr[4];
    m->Dpad = (m->D + 15) & ~15;
    m->H1pad = (m->H1 + 15) & ~15;
    m->H2pad = (m->H2 + 15) & ~15;
    m->E_scale = (float*)malloc(sizeof(float) * m->nfeat);
    m->E_off = (size_t*)malloc(sizeof(size_t) * m->nfeat);
    size_t total = 0;
    for (int i = 0; i < m->nfeat; i++) {
        uint32_t cd[2]; float sc;
        if (!mr_read(&r, cd, 8) || !mr_read(&r, &sc, 4)) return 0;
        m->card[i] = cd[0]; m->dim[i] = cd[1]; m->E_scale[i] = sc;
        m->E_off[i] = total;
        total += (size_t)cd[0] * cd[1];
    }
    m->E_buf = m_alloc_read(&r, total);
    if (!mr_read(&r, &m->s_h1, 4) || !mr_read(&r, &m->s_h2, 4)) return 0;
    uint32_t lh[2];
    if (!mr_read(&r, lh, 8)) return 0;
    if ((int)lh[0] != m->H1 || (int)lh[1] != m->Dpad) { fprintf(stderr, "W0 shape mismatch\n"); return 0; }
    m->W0 = m_alloc_read(&r, (size_t)m->H1 * m->Dpad);
    m->s_W0 = m_alloc_read_f32(&r, m->H1);
    m->b0 = m_alloc_read_f32(&r, m->H1);
    if (m->H2 > 0) {
        if (!mr_read(&r, lh, 8)) return 0;
        if ((int)lh[0] != m->H2 || (int)lh[1] != m->H1pad) { fprintf(stderr, "W1 shape mismatch\n"); return 0; }
        m->W1 = m_alloc_read(&r, (size_t)m->H2 * m->H1pad);
        m->s_W1 = m_alloc_read_f32(&r, m->H2);
        m->b1 = m_alloc_read_f32(&r, m->H2);
    }
    if (!mr_read(&r, lh, 8)) return 0;
    int hlastpad = m->H2 > 0 ? m->H2pad : m->H1pad;
    if ((int)lh[0] != m->nout || (int)lh[1] != hlastpad) { fprintf(stderr, "Wout shape mismatch\n"); return 0; }
    m->Wout = m_alloc_read(&r, (size_t)m->nout * hlastpad);
    m->s_Wout = m_alloc_read_f32(&r, m->nout);
    m->bout = m_alloc_read_f32(&r, m->nout);
    uint32_t gl;
    if (!mr_read(&r, &gl, 4)) return 0;
    m->g5len = gl; m->gmean5 = m_alloc_read_f32(&r, gl);
    if (!mr_read(&r, &gl, 4)) return 0;
    m->g7len = gl; m->gmean7 = m_alloc_read_f32(&r, gl);
    m->has_alphabet = 0;
    if (r.pos + 4 <= r.len) {
        uint32_t ak = 0;
        if (mr_read(&r, &ak, 4) && (int)ak == m->nout && r.pos + ak <= r.len) {
            if (mr_read(&r, m->alphabet, ak)) m->has_alphabet = 1;
        }
    }
    return 1;
}

static inline int32_t dot_i8(const int8_t *a, const int8_t *b, int n) {
    int32_t acc = 0;
#ifdef __ARM_NEON
    int32x4_t s0 = vdupq_n_s32(0), s1 = vdupq_n_s32(0);
    int i = 0;
    for (; i + 32 <= n; i += 32) {
        int8x16_t a0 = vld1q_s8(a + i), b0 = vld1q_s8(b + i);
        int8x16_t a1 = vld1q_s8(a + i + 16), b1 = vld1q_s8(b + i + 16);
        s0 = vdotq_s32(s0, a0, b0);
        s1 = vdotq_s32(s1, a1, b1);
    }
    for (; i + 16 <= n; i += 16) {
        s0 = vdotq_s32(s0, vld1q_s8(a + i), vld1q_s8(b + i));
    }
    acc = vaddvq_s32(vaddq_s32(s0, s1));
    for (; i < n; i++) acc += (int32_t)a[i] * (int32_t)b[i];
#else
    for (int i = 0; i < n; i++) acc += (int32_t)a[i] * (int32_t)b[i];
#endif
    return acc;
}

static inline void model_forward(const Model *m, const uint16_t *fv, float *logits, int8_t *xbuf, int8_t *h1buf, int8_t *h2buf) {
    // build x
    int off = 0;
    for (int f = 0; f < m->nfeat; f++) {
        int d = m->dim[f];
        const int8_t *src = m->E_buf + m->E_off[f] + (size_t)fv[f] * d;
        memcpy(xbuf + off, src, d);
        off += d;
    }
    for (int i = off; i < m->Dpad; i++) xbuf[i] = 0;
    // layer 0
    float inv_h1 = 1.0f / m->s_h1;
    for (int j = 0; j < m->H1; j++) {
        int32_t acc = dot_i8(m->W0 + (size_t)j * m->Dpad, xbuf, m->Dpad);
        float z = (float)acc * m->s_W0[j] + m->b0[j];
        if (z < 0) z = 0;
        int v = (int)(z * inv_h1 + 0.5f);
        if (v > 127) v = 127;
        h1buf[j] = (int8_t)v;
    }
    for (int j = m->H1; j < m->H1pad; j++) h1buf[j] = 0;
    const int8_t *hlast = h1buf;
    int hlastpad = m->H1pad;
    if (m->H2 > 0) {
        float inv_h2 = 1.0f / m->s_h2;
        for (int j = 0; j < m->H2; j++) {
            int32_t acc = dot_i8(m->W1 + (size_t)j * m->H1pad, h1buf, m->H1pad);
            float z = (float)acc * m->s_W1[j] + m->b1[j];
            if (z < 0) z = 0;
            int v = (int)(z * inv_h2 + 0.5f);
            if (v > 127) v = 127;
            h2buf[j] = (int8_t)v;
        }
        for (int j = m->H2; j < m->H2pad; j++) h2buf[j] = 0;
        hlast = h2buf; hlastpad = m->H2pad;
    }
    for (int k = 0; k < m->nout; k++) {
        int32_t acc = dot_i8(m->Wout + (size_t)k * hlastpad, hlast, hlastpad);
        logits[k] = (float)acc * m->s_Wout[k] + m->bout[k];
    }
}
#endif
