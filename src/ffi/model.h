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
    if (r->pos > r->len || n > r->len - r->pos) return 0;
    memcpy(dst, r->p + r->pos, n); r->pos += n; return 1;
}
static inline void *m_alloc(size_t n) {
    if (n == 0) n = 1;
    return malloc(n);
}
static inline int8_t *m_alloc_read(MemReader *r, size_t n) {
    int8_t *p = (int8_t*)m_alloc(n);
    if (!p) return NULL;
    if (!mr_read(r, p, n)) { free(p); return NULL; }
    return p;
}
static inline float *m_alloc_read_f32(MemReader *r, size_t n) {
    if (n > (size_t)-1 / 4) return NULL;
    float *p = (float*)m_alloc(n * 4);
    if (!p) return NULL;
    if (!mr_read(r, p, n * 4)) { free(p); return NULL; }
    return p;
}
static inline void model_free(Model *m) {
    free(m->E_scale); free(m->E_buf); free(m->E_off);
    free(m->W0); free(m->s_W0); free(m->b0);
    free(m->W1); free(m->s_W1); free(m->b1);
    free(m->Wout); free(m->s_Wout); free(m->bout);
    free(m->gmean5); free(m->gmean7);
    memset(m, 0, sizeof(*m));
}

#define MODEL_MAX_EMBED (16u * 1024u * 1024u)
#define MODEL_MAX_WEIGHT (16u * 1024u * 1024u)

static inline int model_load_buf(Model *m, const uint8_t *buf, size_t len) {
    memset(m, 0, sizeof(*m));
    MemReader r = { buf, len, 0 };
    char magic[4];
    if (!mr_read(&r, magic, 4) || memcmp(magic, "R3MQ", 4) != 0) return 0;
    uint32_t hdr[5];
    if (!mr_read(&r, hdr, 20)) return 0;
    m->nfeat = (int)hdr[0]; m->D = (int)hdr[1]; m->H1 = (int)hdr[2]; m->H2 = (int)hdr[3]; m->nout = (int)hdr[4];
    if (m->nfeat < 1 || m->nfeat > 128) goto bad;
    if (m->D < 1 || m->D > 4096) goto bad;
    if (m->H1 < 1 || m->H1 > 4096) goto bad;
    if (m->H2 < 0 || m->H2 > 4096) goto bad;
    if (m->nout < 1 || m->nout > 255) goto bad;
    m->Dpad = (m->D + 15) & ~15;
    m->H1pad = (m->H1 + 15) & ~15;
    m->H2pad = (m->H2 + 15) & ~15;
    m->E_scale = (float*)m_alloc(sizeof(float) * (size_t)m->nfeat);
    m->E_off = (size_t*)m_alloc(sizeof(size_t) * (size_t)m->nfeat);
    if (!m->E_scale || !m->E_off) goto bad;
    size_t total = 0;
    for (int i = 0; i < m->nfeat; i++) {
        uint32_t cd[2]; float sc;
        if (!mr_read(&r, cd, 8) || !mr_read(&r, &sc, 4)) goto bad;
        if (cd[0] < 1 || cd[0] > 65536 || cd[1] < 1 || cd[1] > 4096) goto bad;
        if (!isfinite(sc)) goto bad;
        m->card[i] = (int)cd[0]; m->dim[i] = (int)cd[1]; m->E_scale[i] = sc;
        m->E_off[i] = total;
        size_t add = (size_t)cd[0] * (size_t)cd[1];
        if (add > MODEL_MAX_EMBED || total > MODEL_MAX_EMBED - add) goto bad;
        total += add;
    }
    m->E_buf = m_alloc_read(&r, total);
    if (!m->E_buf) goto bad;
    if (!mr_read(&r, &m->s_h1, 4) || !mr_read(&r, &m->s_h2, 4)) goto bad;
    if (!isfinite(m->s_h1) || m->s_h1 <= 0.0f) goto bad;
    if (m->H2 > 0 && (!isfinite(m->s_h2) || m->s_h2 <= 0.0f)) goto bad;
    uint32_t lh[2];
    if (!mr_read(&r, lh, 8)) goto bad;
    if ((int)lh[0] != m->H1 || (int)lh[1] != m->Dpad) goto bad;
    if ((size_t)m->H1 * (size_t)m->Dpad > MODEL_MAX_WEIGHT) goto bad;
    m->W0 = m_alloc_read(&r, (size_t)m->H1 * (size_t)m->Dpad);
    m->s_W0 = m_alloc_read_f32(&r, (size_t)m->H1);
    m->b0 = m_alloc_read_f32(&r, (size_t)m->H1);
    if (!m->W0 || !m->s_W0 || !m->b0) goto bad;
    if (m->H2 > 0) {
        if (!mr_read(&r, lh, 8)) goto bad;
        if ((int)lh[0] != m->H2 || (int)lh[1] != m->H1pad) goto bad;
        if ((size_t)m->H2 * (size_t)m->H1pad > MODEL_MAX_WEIGHT) goto bad;
        m->W1 = m_alloc_read(&r, (size_t)m->H2 * (size_t)m->H1pad);
        m->s_W1 = m_alloc_read_f32(&r, (size_t)m->H2);
        m->b1 = m_alloc_read_f32(&r, (size_t)m->H2);
        if (!m->W1 || !m->s_W1 || !m->b1) goto bad;
    }
    if (!mr_read(&r, lh, 8)) goto bad;
    int hlastpad = m->H2 > 0 ? m->H2pad : m->H1pad;
    if ((int)lh[0] != m->nout || (int)lh[1] != hlastpad) goto bad;
    if ((size_t)m->nout * (size_t)hlastpad > MODEL_MAX_WEIGHT) goto bad;
    m->Wout = m_alloc_read(&r, (size_t)m->nout * (size_t)hlastpad);
    m->s_Wout = m_alloc_read_f32(&r, (size_t)m->nout);
    m->bout = m_alloc_read_f32(&r, (size_t)m->nout);
    if (!m->Wout || !m->s_Wout || !m->bout) goto bad;
    uint32_t gl;
    if (!mr_read(&r, &gl, 4)) goto bad;
    if (gl < 1025 || gl > 65536) goto bad;
    m->g5len = (int)gl; m->gmean5 = m_alloc_read_f32(&r, (size_t)gl);
    if (!m->gmean5) goto bad;
    if (!mr_read(&r, &gl, 4)) goto bad;
    if (gl < 4097 || gl > 65536) goto bad;
    m->g7len = (int)gl; m->gmean7 = m_alloc_read_f32(&r, (size_t)gl);
    if (!m->gmean7) goto bad;
    m->has_alphabet = 0;
    if (r.pos + 4 <= r.len) {
        uint32_t ak = 0;
        if (mr_read(&r, &ak, 4) && (int)ak == m->nout && r.pos + ak <= r.len) {
            if (mr_read(&r, m->alphabet, ak)) {
                uint8_t seen[256];
                memset(seen, 0, sizeof(seen));
                int ok = 1;
                for (int i = 0; i < m->nout; i++) {
                    if (seen[m->alphabet[i]]) { ok = 0; break; }
                    seen[m->alphabet[i]] = 1;
                }
                if (ok) m->has_alphabet = 1;
            }
        }
    }
    return 1;
bad:
    model_free(m);
    return 0;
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
    int off = 0;
    for (int f = 0; f < m->nfeat; f++) {
        int d = m->dim[f];
        int idx = (int)fv[f];
        if (idx < 0) idx = 0;
        if (idx >= m->card[f]) idx = m->card[f] - 1;
        const int8_t *src = m->E_buf + m->E_off[f] + (size_t)idx * (size_t)d;
        memcpy(xbuf + off, src, (size_t)d);
        off += d;
    }
    for (int i = off; i < m->Dpad; i++) xbuf[i] = 0;
    float inv_h1 = 1.0f / m->s_h1;
    for (int j = 0; j < m->H1; j++) {
        int32_t acc = dot_i8(m->W0 + (size_t)j * (size_t)m->Dpad, xbuf, m->Dpad);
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
            int32_t acc = dot_i8(m->W1 + (size_t)j * (size_t)m->H1pad, h1buf, m->H1pad);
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
        int32_t acc = dot_i8(m->Wout + (size_t)k * (size_t)hlastpad, hlast, hlastpad);
        logits[k] = (float)acc * m->s_Wout[k] + m->bout[k];
    }
}
#endif
