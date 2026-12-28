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

#define MODEL_MAX_FEAT 192
#define MODEL_MAX_LAYERS 4
#define MODEL_MAX_FIDX 160
#define MODEL_MAX_DIM 4096
#define MODEL_MAX_EMBED_BYTES (64u * 1024u * 1024u)

typedef struct {
    int nfeat, D, nlayers, nout;
    int H[MODEL_MAX_LAYERS], Hpad[MODEL_MAX_LAYERS];
    int Dpad;
    int card[MODEL_MAX_FEAT], dim[MODEL_MAX_FEAT];
    uint16_t fidx[MODEL_MAX_FEAT];
    float *E_scale;
    int8_t *E_buf;
    size_t *E_off;
    float *s_h[MODEL_MAX_LAYERS], *inv_h[MODEL_MAX_LAYERS];
    int8_t *W[MODEL_MAX_LAYERS];
    float *sW[MODEL_MAX_LAYERS], *b[MODEL_MAX_LAYERS];
    int8_t *Wout; float *s_Wout, *bout;
    float *gmean5, *gmean7;
    int g5len, g7len;
    uint8_t alphabet[256];
    int has_alphabet;
    int scratch_size;
    // precomputed xbuf build lists
    int n8, n4, no;
    int off8[MODEL_MAX_FEAT], eo8[MODEL_MAX_FEAT], fi8[MODEL_MAX_FEAT];
    int off4[MODEL_MAX_FEAT], eo4[MODEL_MAX_FEAT], fi4[MODEL_MAX_FEAT];
    int offo[MODEL_MAX_FEAT], eoo[MODEL_MAX_FEAT], fio[MODEL_MAX_FEAT], doo[MODEL_MAX_FEAT];
    int xoff_end;
} Model;

typedef struct { const uint8_t *p; size_t len, pos; } MemReader;
static inline int mr_read(MemReader *r, void *dst, size_t n) {
    if (r->pos + n > r->len) return 0;
    memcpy(dst, r->p + r->pos, n); r->pos += n; return 1;
}
static inline int8_t *m_alloc_read(MemReader *r, size_t n) {
    int8_t *p = (int8_t*)malloc(n ? n : 1);
    if (!mr_read(r, p, n)) { fprintf(stderr, "model read fail\n"); return NULL; }
    return p;
}
static inline float *m_alloc_read_f32(MemReader *r, size_t n) {
    float *p = (float*)malloc((n ? n : 1) * 4);
    if (!mr_read(r, p, n * 4)) { fprintf(stderr, "model read fail\n"); return NULL; }
    return p;
}
static inline void model_free(Model *m) {
    free(m->E_scale); free(m->E_buf); free(m->E_off);
    for (int l = 0; l < MODEL_MAX_LAYERS; l++) {
        free(m->s_h[l]); free(m->inv_h[l]); free(m->W[l]); free(m->sW[l]); free(m->b[l]);
    }
    free(m->Wout); free(m->s_Wout); free(m->bout);
    free(m->gmean5); free(m->gmean7);
    memset(m, 0, sizeof(*m));
}
static inline int model_load_buf(Model *m, const uint8_t *buf, size_t len) {
    memset(m, 0, sizeof(*m));
    MemReader r = { buf, len, 0 };
    char magic[4];
    if (!mr_read(&r, magic, 4)) goto bad;
    int newfmt = 0;
    if (memcmp(magic, "FQ8M", 4) == 0 || memcmp(magic, "FQ7M", 4) == 0) newfmt = 1;
    else if (memcmp(magic, "R3MQ", 4) != 0) { fprintf(stderr, "bad model magic\n"); goto bad; }
    if (newfmt) {
        uint32_t hdr[4];
        if (!mr_read(&r, hdr, 16)) goto bad;
        m->nfeat = hdr[0]; m->D = hdr[1]; m->nlayers = hdr[2]; m->nout = hdr[3];
        if (m->nlayers < 1 || m->nlayers > MODEL_MAX_LAYERS) goto bad;
        uint32_t hs[MODEL_MAX_LAYERS];
        if (!mr_read(&r, hs, 16)) goto bad;
        for (int l = 0; l < MODEL_MAX_LAYERS; l++) m->H[l] = (int)hs[l];
    } else {
        uint32_t hdr[5];
        if (!mr_read(&r, hdr, 20)) goto bad;
        m->nfeat = hdr[0]; m->D = hdr[1]; m->nout = hdr[4];
        m->H[0] = hdr[2]; m->H[1] = hdr[3];
        m->nlayers = m->H[1] > 0 ? 2 : 1;
        for (int l = 2; l < MODEL_MAX_LAYERS; l++) m->H[l] = 0;
    }
    if (m->nfeat <= 0 || m->nfeat > MODEL_MAX_FEAT) goto bad;
    if (m->D < 1 || m->D > MODEL_MAX_DIM) goto bad;
    if (m->nout < 1 || m->nout > 255) goto bad;
    for (int l = 0; l < m->nlayers; l++) if (m->H[l] < 1 || m->H[l] > MODEL_MAX_DIM) goto bad;
    m->E_scale = (float*)malloc(sizeof(float) * m->nfeat);
    m->E_off = (size_t*)malloc(sizeof(size_t) * m->nfeat);
    if (!m->E_scale || !m->E_off) goto bad;
    size_t total = 0;
    for (int i = 0; i < m->nfeat; i++) {
        uint32_t cd[2]; float sc;
        if (!mr_read(&r, cd, 8) || !mr_read(&r, &sc, 4)) goto bad;
        if (cd[0] < 1 || cd[0] > 65536 || cd[1] < 1 || cd[1] > 64) goto bad;
        m->card[i] = cd[0]; m->dim[i] = cd[1]; m->E_scale[i] = sc;
        if (newfmt) {
            uint32_t fi = 0;
            if (!mr_read(&r, &fi, 4)) goto bad;
            if (fi >= MODEL_MAX_FIDX) goto bad;
            m->fidx[i] = (uint16_t)fi;
        } else {
            m->fidx[i] = (uint16_t)i;
        }
        m->E_off[i] = total;
        total += (size_t)cd[0] * cd[1];
        if (total > MODEL_MAX_EMBED_BYTES) goto bad;
    }
    m->E_buf = m_alloc_read(&r, total);
    if (!m->E_buf) goto bad;
    if (newfmt) {
        for (int l = 0; l < m->nlayers; l++) {
            m->s_h[l] = m_alloc_read_f32(&r, m->H[l]);
            if (!m->s_h[l]) goto bad;
            m->inv_h[l] = (float*)malloc(sizeof(float) * m->H[l]);
            if (!m->inv_h[l]) goto bad;
            for (int j = 0; j < m->H[l]; j++) m->inv_h[l][j] = m->s_h[l][j] > 0 ? 1.0f / m->s_h[l][j] : 1.0f;
        }
    } else {
        float sh[2];
        if (!mr_read(&r, sh, 8)) goto bad;
        for (int l = 0; l < m->nlayers; l++) {
            float sc = sh[l];
            m->s_h[l] = (float*)malloc(sizeof(float) * m->H[l]);
            m->inv_h[l] = (float*)malloc(sizeof(float) * m->H[l]);
            if (!m->s_h[l] || !m->inv_h[l]) goto bad;
            for (int j = 0; j < m->H[l]; j++) { m->s_h[l][j] = sc; m->inv_h[l][j] = sc > 0 ? 1.0f / sc : 1.0f; }
        }
    }
    for (int l = m->nlayers; l < MODEL_MAX_LAYERS; l++) { m->s_h[l] = NULL; m->inv_h[l] = NULL; }
    for (int l = 0; l < m->nlayers; l++) {
        uint32_t lh[2];
        if (!mr_read(&r, lh, 8)) goto bad;
        if ((int)lh[0] != m->H[l]) { fprintf(stderr, "W%d shape mismatch\n", l); goto bad; }
        int inpad = (int)lh[1];
        if (inpad < 1 || inpad > MODEL_MAX_DIM) goto bad;
        if (l == 0) m->Dpad = inpad; else m->Hpad[l - 1] = inpad;
        m->W[l] = m_alloc_read(&r, (size_t)m->H[l] * inpad);
        m->sW[l] = m_alloc_read_f32(&r, m->H[l]);
        m->b[l] = m_alloc_read_f32(&r, m->H[l]);
        if (!m->W[l] || !m->sW[l] || !m->b[l]) goto bad;
    }
    for (int l = m->nlayers; l < MODEL_MAX_LAYERS; l++) { m->Hpad[l] = 0; m->W[l] = NULL; m->sW[l] = NULL; m->b[l] = NULL; }
    uint32_t lh[2];
    if (!mr_read(&r, lh, 8)) goto bad;
    if ((int)lh[0] != m->nout) { fprintf(stderr, "Wout shape mismatch\n"); goto bad; }
    int hlastpad = (int)lh[1];
    if (hlastpad < 1 || hlastpad > MODEL_MAX_DIM) goto bad;
    m->Hpad[m->nlayers - 1] = hlastpad;
    m->Wout = m_alloc_read(&r, (size_t)m->nout * hlastpad);
    m->s_Wout = m_alloc_read_f32(&r, m->nout);
    m->bout = m_alloc_read_f32(&r, m->nout);
    if (!m->Wout || !m->s_Wout || !m->bout) goto bad;
    uint32_t gl;
    if (!mr_read(&r, &gl, 4)) goto bad;
    if (gl < 1 || gl > 65536) goto bad;
    m->g5len = gl; m->gmean5 = m_alloc_read_f32(&r, gl);
    if (!m->gmean5) goto bad;
    if (!mr_read(&r, &gl, 4)) goto bad;
    if (gl < 1 || gl > 65536) goto bad;
    m->g7len = gl; m->gmean7 = m_alloc_read_f32(&r, gl);
    if (!m->gmean7) goto bad;
    m->has_alphabet = 0;
    if (r.pos + 4 <= r.len) {
        uint32_t ak = 0;
        if (mr_read(&r, &ak, 4) && (int)ak == m->nout && r.pos + ak <= r.len) {
            if (mr_read(&r, m->alphabet, ak)) m->has_alphabet = 1;
        }
    }
    // scratch layout: xbuf (Dpad) + sum Hpad[l]
    int ss = m->Dpad;
    for (int l = 0; l < m->nlayers; l++) ss += m->Hpad[l];
    m->scratch_size = ss;
    // precompute xbuf build lists
    m->n8 = m->n4 = m->no = 0;
    int off = 0;
    for (int i = 0; i < m->nfeat; i++) {
        int d = m->dim[i];
        if (d == 8) {
            m->off8[m->n8] = off; m->eo8[m->n8] = (int)m->E_off[i]; m->fi8[m->n8] = m->fidx[i]; m->n8++;
        } else if (d == 4) {
            m->off4[m->n4] = off; m->eo4[m->n4] = (int)m->E_off[i]; m->fi4[m->n4] = m->fidx[i]; m->n4++;
        } else {
            m->offo[m->no] = off; m->eoo[m->no] = (int)m->E_off[i]; m->fio[m->no] = m->fidx[i]; m->doo[m->no] = d; m->no++;
        }
        off += d;
    }
    if (off > m->Dpad) goto bad;
    m->xoff_end = off;
    return 1;
bad:
    model_free(m);
    return 0;
}

#ifdef __ARM_NEON
#define AI __attribute__((always_inline)) static inline
AI int32_t dot_i8_gen(const int8_t *a, const int8_t *b, int n) {
    int32x4_t s0 = vdupq_n_s32(0), s1 = vdupq_n_s32(0), s2 = vdupq_n_s32(0), s3 = vdupq_n_s32(0);
    int i = 0;
    for (; i + 64 <= n; i += 64) {
        s0 = vdotq_s32(s0, vld1q_s8(a + i), vld1q_s8(b + i));
        s1 = vdotq_s32(s1, vld1q_s8(a + i + 16), vld1q_s8(b + i + 16));
        s2 = vdotq_s32(s2, vld1q_s8(a + i + 32), vld1q_s8(b + i + 32));
        s3 = vdotq_s32(s3, vld1q_s8(a + i + 48), vld1q_s8(b + i + 48));
    }
    for (; i + 16 <= n; i += 16) s0 = vdotq_s32(s0, vld1q_s8(a + i), vld1q_s8(b + i));
    int32_t acc = vaddvq_s32(vaddq_s32(vaddq_s32(s0, s1), vaddq_s32(s2, s3)));
    for (; i < n; i++) acc += (int32_t)a[i] * (int32_t)b[i];
    return acc;
}
#define DEF_DOT4(NAME, N) \
AI int32_t NAME(const int8_t *a, const int8_t *b) { \
    int32x4_t s0 = vdupq_n_s32(0), s1 = vdupq_n_s32(0), s2 = vdupq_n_s32(0), s3 = vdupq_n_s32(0); \
    for (int i = 0; i < (N); i += 64) { \
        s0 = vdotq_s32(s0, vld1q_s8(a + i), vld1q_s8(b + i)); \
        s1 = vdotq_s32(s1, vld1q_s8(a + i + 16), vld1q_s8(b + i + 16)); \
        s2 = vdotq_s32(s2, vld1q_s8(a + i + 32), vld1q_s8(b + i + 32)); \
        s3 = vdotq_s32(s3, vld1q_s8(a + i + 48), vld1q_s8(b + i + 48)); \
    } \
    return vaddvq_s32(vaddq_s32(vaddq_s32(s0, s1), vaddq_s32(s2, s3))); \
}
DEF_DOT4(dot4_64, 64)
DEF_DOT4(dot4_128, 128)
DEF_DOT4(dot4_192, 192)
DEF_DOT4(dot4_256, 256)
DEF_DOT4(dot4_320, 320)
DEF_DOT4(dot4_384, 384)
DEF_DOT4(dot4_448, 448)
DEF_DOT4(dot4_512, 512)
DEF_DOT4(dot4_576, 576)
DEF_DOT4(dot4_640, 640)
AI int32_t dot_disp(const int8_t *a, const int8_t *b, int n) {
    switch (n) {
        case 64: return dot4_64(a, b);
        case 128: return dot4_128(a, b);
        case 192: return dot4_192(a, b);
        case 256: return dot4_256(a, b);
        case 320: return dot4_320(a, b);
        case 384: return dot4_384(a, b);
        case 448: return dot4_448(a, b);
        case 512: return dot4_512(a, b);
        case 576: return dot4_576(a, b);
        case 640: return dot4_640(a, b);
        default: return dot_i8_gen(a, b, n);
    }
}
AI void relu_quant8(const int32_t *acc, const float *sw, const float *b, const float *inv_h, int8_t *out) {
    int32x4_t a0 = vld1q_s32(acc), a1 = vld1q_s32(acc + 4);
    float32x4_t z0 = vmulq_f32(vcvtq_f32_s32(a0), vld1q_f32(sw));
    float32x4_t z1 = vmulq_f32(vcvtq_f32_s32(a1), vld1q_f32(sw + 4));
    z0 = vaddq_f32(z0, vld1q_f32(b)); z1 = vaddq_f32(z1, vld1q_f32(b + 4));
    z0 = vmaxq_f32(z0, vdupq_n_f32(0.0f)); z1 = vmaxq_f32(z1, vdupq_n_f32(0.0f));
    z0 = vmulq_f32(z0, vld1q_f32(inv_h)); z1 = vmulq_f32(z1, vld1q_f32(inv_h + 4));
    int32x4_t q0 = vcvtnq_s32_f32(z0), q1 = vcvtnq_s32_f32(z1);
    q0 = vminq_s32(q0, vdupq_n_s32(127)); q1 = vminq_s32(q1, vdupq_n_s32(127));
    int16x8_t h = vcombine_s16(vqmovn_s32(q0), vqmovn_s32(q1));
    vst1_s8(out, vqmovn_s16(h));
}
#else
static inline int32_t dot_i8_gen(const int8_t *a, const int8_t *b, int n) {
    int32_t acc = 0;
    for (int i = 0; i < n; i++) acc += (int32_t)a[i] * (int32_t)b[i];
    return acc;
}
#define DEF_DOT4(NAME, N) \
static inline int32_t NAME(const int8_t *a, const int8_t *b) { return dot_i8_gen(a, b, N); }
DEF_DOT4(dot4_64, 64)
DEF_DOT4(dot4_128, 128)
DEF_DOT4(dot4_192, 192)
DEF_DOT4(dot4_256, 256)
DEF_DOT4(dot4_320, 320)
DEF_DOT4(dot4_384, 384)
DEF_DOT4(dot4_448, 448)
DEF_DOT4(dot4_512, 512)
DEF_DOT4(dot4_576, 576)
DEF_DOT4(dot4_640, 640)
static inline int32_t dot_disp(const int8_t *a, const int8_t *b, int n) { return dot_i8_gen(a, b, n); }
static inline void relu_quant8(const int32_t *acc, const float *sw, const float *b, const float *inv_h, int8_t *out) {
    for (int k = 0; k < 8; k++) {
        float z = (float)acc[k] * sw[k] + b[k];
        if (z < 0) z = 0;
        int v = (int)(z * inv_h[k] + 0.5f);
        if (v > 127) v = 127;
        out[k] = (int8_t)v;
    }
}
#endif

static inline void build_x(const Model *m, const uint16_t *fv, int8_t *xbuf) {
    for (int i = 0; i < m->n8; i++) {
        uint64_t v;
        memcpy(&v, m->E_buf + m->eo8[i] + (size_t)fv[m->fi8[i]] * 8, 8);
        memcpy(xbuf + m->off8[i], &v, 8);
    }
    for (int i = 0; i < m->n4; i++) {
        uint32_t v;
        memcpy(&v, m->E_buf + m->eo4[i] + (size_t)fv[m->fi4[i]] * 4, 4);
        memcpy(xbuf + m->off4[i], &v, 4);
    }
    for (int i = 0; i < m->no; i++) {
        int d = m->doo[i];
        memcpy(xbuf + m->offo[i], m->E_buf + m->eoo[i] + (size_t)fv[m->fio[i]] * d, (size_t)d);
    }
    for (int i = m->xoff_end; i < m->Dpad; i++) xbuf[i] = 0;
}

#define DEF_LAYER(NAME, N) \
static inline void NAME(const int8_t *W, const int8_t *x, int H, const float *sW, const float *b, const float *inv_h, int8_t *out) { \
    int32_t acc[8]; \
    int j = 0; \
    for (; j + 8 <= H; j += 8) { \
        for (int k = 0; k < 8; k++) acc[k] = dot4_##N(W + (size_t)(j + k) * (N), x); \
        relu_quant8(acc, sW + j, b + j, inv_h + j, out + j); \
    } \
    for (; j < H; j++) { \
        int32_t a = dot4_##N(W + (size_t)j * (N), x); \
        float z = (float)a * sW[j] + b[j]; \
        if (z < 0) z = 0; \
        int v = (int)(z * inv_h[j] + 0.5f); \
        if (v > 127) v = 127; \
        out[j] = (int8_t)v; \
    } \
}
DEF_LAYER(layer_64, 64)
DEF_LAYER(layer_128, 128)
DEF_LAYER(layer_192, 192)
DEF_LAYER(layer_256, 256)
DEF_LAYER(layer_320, 320)
DEF_LAYER(layer_384, 384)
DEF_LAYER(layer_448, 448)
DEF_LAYER(layer_512, 512)
DEF_LAYER(layer_576, 576)
DEF_LAYER(layer_640, 640)
static inline void layer_forward(const int8_t *W, const int8_t *x, int H, int N,
                                 const float *sW, const float *b, const float *inv_h, int8_t *out) {
    switch (N) {
        case 64: layer_64(W, x, H, sW, b, inv_h, out); return;
        case 128: layer_128(W, x, H, sW, b, inv_h, out); return;
        case 192: layer_192(W, x, H, sW, b, inv_h, out); return;
        case 256: layer_256(W, x, H, sW, b, inv_h, out); return;
        case 320: layer_320(W, x, H, sW, b, inv_h, out); return;
        case 384: layer_384(W, x, H, sW, b, inv_h, out); return;
        case 448: layer_448(W, x, H, sW, b, inv_h, out); return;
        case 512: layer_512(W, x, H, sW, b, inv_h, out); return;
        case 576: layer_576(W, x, H, sW, b, inv_h, out); return;
        case 640: layer_640(W, x, H, sW, b, inv_h, out); return;
        default: {
            int32_t acc[8];
            int j = 0;
            for (; j + 8 <= H; j += 8) {
                for (int k = 0; k < 8; k++) acc[k] = dot_i8_gen(W + (size_t)(j + k) * N, x, N);
                relu_quant8(acc, sW + j, b + j, inv_h + j, out + j);
            }
            for (; j < H; j++) {
                int32_t a = dot_i8_gen(W + (size_t)j * N, x, N);
                float z = (float)a * sW[j] + b[j];
                if (z < 0) z = 0;
                int v = (int)(z * inv_h[j] + 0.5f);
                if (v > 127) v = 127;
                out[j] = (int8_t)v;
            }
        }
    }
}

#ifdef __ARM_NEON
#define VEC_OUT4(ACC, SW, B, OUT) do { \
    float32x4_t z_ = vmulq_f32(vcvtq_f32_s32(vld1q_s32(ACC)), vld1q_f32(SW)); \
    z_ = vaddq_f32(z_, vld1q_f32(B)); \
    vst1q_f32(OUT, z_); \
} while (0)
#else
#define VEC_OUT4(ACC, SW, B, OUT) do { for (int q_ = 0; q_ < 4; q_++) (OUT)[q_] = (float)(ACC)[q_] * (SW)[q_] + (B)[q_]; } while (0)
#endif
#define DEF_OUT(NAME, N) \
static inline void NAME(const int8_t *W, const int8_t *x, int K, const float *sW, const float *b, float *logits) { \
    int32_t acc[4]; \
    int k = 0; \
    for (; k + 4 <= K; k += 4) { \
        for (int q = 0; q < 4; q++) acc[q] = dot4_##N(W + (size_t)(k + q) * (N), x); \
        VEC_OUT4(acc, sW + k, b + k, logits + k); \
    } \
    for (; k < K; k++) logits[k] = (float)dot4_##N(W + (size_t)k * (N), x) * sW[k] + b[k]; \
}
DEF_OUT(out_64, 64)
DEF_OUT(out_128, 128)
DEF_OUT(out_192, 192)
DEF_OUT(out_256, 256)
DEF_OUT(out_320, 320)
DEF_OUT(out_384, 384)
DEF_OUT(out_448, 448)
DEF_OUT(out_512, 512)
DEF_OUT(out_576, 576)
DEF_OUT(out_640, 640)
static inline void out_layer(const int8_t *W, const int8_t *x, int K, int N, const float *sW, const float *b, float *logits) {
    switch (N) {
        case 64: out_64(W, x, K, sW, b, logits); return;
        case 128: out_128(W, x, K, sW, b, logits); return;
        case 192: out_192(W, x, K, sW, b, logits); return;
        case 256: out_256(W, x, K, sW, b, logits); return;
        case 320: out_320(W, x, K, sW, b, logits); return;
        case 384: out_384(W, x, K, sW, b, logits); return;
        case 448: out_448(W, x, K, sW, b, logits); return;
        case 512: out_512(W, x, K, sW, b, logits); return;
        case 576: out_576(W, x, K, sW, b, logits); return;
        case 640: out_640(W, x, K, sW, b, logits); return;
        default: {
            for (int k = 0; k < K; k++) logits[k] = (float)dot_i8_gen(W + (size_t)k * N, x, N) * sW[k] + b[k];
        }
    }
}
static inline void model_forward(const Model *m, const uint16_t *fv, float *logits, int8_t *scratch) {
    int8_t *xbuf = scratch;
    build_x(m, fv, xbuf);
    int8_t *hbuf[MODEL_MAX_LAYERS];
    int off = m->Dpad;
    for (int l = 0; l < m->nlayers; l++) { hbuf[l] = scratch + off; off += m->Hpad[l]; }
    const int8_t *x = xbuf;
    int xpad = m->Dpad;
    for (int l = 0; l < m->nlayers; l++) {
        layer_forward(m->W[l], x, m->H[l], xpad, m->sW[l], m->b[l], m->inv_h[l], hbuf[l]);
        for (int j = m->H[l]; j < m->Hpad[l]; j++) hbuf[l][j] = 0;
        x = hbuf[l]; xpad = m->Hpad[l];
    }
    int K = m->nout;
    out_layer(m->Wout, x, K, xpad, m->s_Wout, m->bout, logits);
}
#endif
