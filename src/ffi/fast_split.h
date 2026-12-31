#ifndef FAST_SPLIT_H
#define FAST_SPLIT_H
#include "model.h"
#include "featstate_split.h"

// Split FQZ9 model: layer-0 columns are partitioned into sequence-only and
// quality-dependent halves so a helper thread can compute the sequence half
// (seq features + W0_seq dot product) ahead of the quality-dependent path.
// Column order is permuted by feature width so build_x writes 16-byte chunks
// and the layer kernels store 16-byte vectors (avoids store-forwarding stalls).
// Integer dot products are order-independent, so outputs are bit-identical to
// model_forward.

typedef struct {
    uint8_t kind; // 0:4xd4 1:2xd8 2:1xd16 3:d8+2xd4 4:generic 5:2xd4+zero 6:d8+zero 7:d2+zero
    uint8_t n;
    int eo[4];
    int fi[4];
    uint8_t len[4];
    uint8_t off[4];
} XChunk;

typedef struct {
    int fast;
    int split;
    int t_ok;
    int D_seq, D_qual, D_seq_pad, D_qual_pad;
    int8_t *W0_seq, *W0_seq_t, *W0_qual, *W0_qual_t, *W1_t;
    int ncs, ncq;
    XChunk cs[64], cq[64];
} FastModel;

static inline int fs_is_q_feature(int f) {
    return (f < 40) || (f == 58) || (f >= 61 && f <= 67) || (f >= 99 && f <= 108) ||
           (f >= 114 && f <= 116) || (f >= 122 && f <= 123) || (f >= 126 && f <= 131) ||
           (f >= 137 && f <= 146) || (f == 157);
}

#if defined(__ARM_NEON)
#define FAST_SPLIT_AVAILABLE 1

static inline void fast_model_free(FastModel *f) {
    free(f->W0_seq); free(f->W0_seq_t); free(f->W0_qual); free(f->W0_qual_t); free(f->W1_t);
    memset(f, 0, sizeof(*f));
}

static inline int build_chunks(XChunk *chunks, int maxc, const int *eo, const int *fi, const int *dim, int n, int *dst_by_fi) {
    int nc = 0, i = 0;
    while (i < n) {
        if (nc >= maxc) return -1;
        XChunk *c = &chunks[nc];
        memset(c, 0, sizeof(*c));
        int d0 = dim[i];
        if (d0 == 16) {
            c->kind = 2; c->eo[0] = eo[i]; c->fi[0] = fi[i]; i++;
        } else if (d0 == 8) {
            if (i + 1 < n && dim[i+1] == 8) {
                c->kind = 1; c->eo[0] = eo[i]; c->fi[0] = fi[i]; c->eo[1] = eo[i+1]; c->fi[1] = fi[i+1]; i += 2;
            } else if (i + 2 < n && dim[i+1] == 4 && dim[i+2] == 4) {
                c->kind = 3; c->eo[0] = eo[i]; c->fi[0] = fi[i]; c->eo[1] = eo[i+1]; c->fi[1] = fi[i+1]; c->eo[2] = eo[i+2]; c->fi[2] = fi[i+2]; i += 3;
            } else {
                c->kind = 6; c->eo[0] = eo[i]; c->fi[0] = fi[i]; i++;
            }
        } else if (d0 == 4) {
            if (i + 3 < n && dim[i+1] == 4 && dim[i+2] == 4 && dim[i+3] == 4) {
                c->kind = 0;
                for (int k = 0; k < 4; k++) { c->eo[k] = eo[i+k]; c->fi[k] = fi[i+k]; }
                i += 4;
            } else if (i + 1 < n && dim[i+1] == 4) {
                c->kind = 5; c->eo[0] = eo[i]; c->fi[0] = fi[i]; c->eo[1] = eo[i+1]; c->fi[1] = fi[i+1]; i += 2;
            } else {
                c->kind = 4; c->n = 1; c->eo[0] = eo[i]; c->fi[0] = fi[i]; c->len[0] = 4; c->off[0] = 0; i++;
            }
        } else {
            c->kind = 4; int used = 0;
            while (i < n && used + dim[i] <= 16) {
                int k = c->n++;
                c->eo[k] = eo[i]; c->fi[k] = fi[i]; c->len[k] = (uint8_t)dim[i]; c->off[k] = (uint8_t)used;
                used += dim[i]; i++;
            }
            if (c->n == 0) return -1;
        }
        if (c->kind == 0) { for (int k = 0; k < 4; k++) dst_by_fi[c->fi[k]] = nc * 16 + k * 4; }
        else if (c->kind == 1) { dst_by_fi[c->fi[0]] = nc * 16; dst_by_fi[c->fi[1]] = nc * 16 + 8; }
        else if (c->kind == 2) { dst_by_fi[c->fi[0]] = nc * 16; }
        else if (c->kind == 3) { dst_by_fi[c->fi[0]] = nc * 16; dst_by_fi[c->fi[1]] = nc * 16 + 8; dst_by_fi[c->fi[2]] = nc * 16 + 12; }
        else if (c->kind == 5) { dst_by_fi[c->fi[0]] = nc * 16; dst_by_fi[c->fi[1]] = nc * 16 + 4; }
        else if (c->kind == 6) { dst_by_fi[c->fi[0]] = nc * 16; }
        else if (c->kind == 7) { dst_by_fi[c->fi[0]] = nc * 16; }
        else { for (int k = 0; k < c->n; k++) dst_by_fi[c->fi[k]] = nc * 16 + c->off[k]; }
        nc++;
    }
    return nc;
}

static inline int fast_model_init(FastModel *f, const Model *m) {
    memset(f, 0, sizeof(*f));
    if (m->nlayers != 2) return 1;
    if (m->H[0] != 192 || m->H[1] != 192) return 1;
    if (m->Hpad[0] != 192 || m->Hpad[1] != 192) return 1;
    if (m->nout < 1 || m->nout > 96) return 1;
    if (m->nfeat > 192) return 1;
    int orig_off[192];
    int off = 0;
    for (int i = 0; i < m->nfeat; i++) { orig_off[i] = off; off += m->dim[i]; }
    int ds = 0, dq = 0;
    for (int i = 0; i < m->nfeat; i++) {
        int fi = m->fidx[i], d = m->dim[i];
        if (fs_is_q_feature(fi)) dq += d; else ds += d;
    }
    int seo[192], sfi[192], sdim[192], soo[192], sn = 0;
    int qeo[192], qfi[192], qdim[192], qoo[192], qn = 0;
    static const int order[5] = {8, 4, 16, 2, 0};
    for (int pass = 0; pass < 5; pass++) {
        for (int i = 0; i < m->nfeat; i++) {
            int fi = m->fidx[i], d = m->dim[i];
            int want = (pass == 4) ? (d != 8 && d != 4 && d != 16 && d != 2) : (d == order[pass]);
            if (!want) continue;
            if (fs_is_q_feature(fi)) {
                qeo[qn] = (int)m->E_off[i]; qfi[qn] = fi; qdim[qn] = d; qoo[qn] = orig_off[i]; qn++;
            } else {
                seo[sn] = (int)m->E_off[i]; sfi[sn] = fi; sdim[sn] = d; soo[sn] = orig_off[i]; sn++;
            }
        }
    }
    int dst_s[256], dst_q[256];
    for (int i = 0; i < 256; i++) { dst_s[i] = -1; dst_q[i] = -1; }
    f->ncs = build_chunks(f->cs, 64, seo, sfi, sdim, sn, dst_s);
    f->ncq = build_chunks(f->cq, 64, qeo, qfi, qdim, qn, dst_q);
    if (f->ncs < 0 || f->ncq < 0) return 1;
    int dsp = (f->ncs * 16 + 31) & ~31, dqp = (f->ncq * 16 + 31) & ~31;
    if (!((dsp == 256 || dsp == 288 || dsp == 320) && (dqp == 256 || dqp == 288 || dqp == 320))) return 1;
    f->D_seq = ds; f->D_qual = dq; f->D_seq_pad = dsp; f->D_qual_pad = dqp;
    f->W0_seq = (int8_t*)calloc((size_t)192 * dsp, 1);
    f->W0_qual = (int8_t*)calloc((size_t)192 * dqp, 1);
    if (!f->W0_seq || !f->W0_qual) { fast_model_free(f); return 0; }
    for (int k = 0; k < sn; k++) {
        int fi = sfi[k], d = sdim[k], dst = dst_s[fi];
        for (int j = 0; j < 192; j++)
            memcpy(f->W0_seq + (size_t)j * dsp + dst, m->W[0] + (size_t)j * m->Dpad + soo[k], (size_t)d);
    }
    for (int k = 0; k < qn; k++) {
        int fi = qfi[k], d = qdim[k], dst = dst_q[fi];
        for (int j = 0; j < 192; j++)
            memcpy(f->W0_qual + (size_t)j * dqp + dst, m->W[0] + (size_t)j * m->Dpad + qoo[k], (size_t)d);
    }
    // 4-row-group transposed copies for the by-element SDOT kernels.
    f->W0_qual_t = (int8_t*)calloc((size_t)192 * dqp, 1);
    f->W0_seq_t = (int8_t*)calloc((size_t)192 * dsp, 1);
    f->W1_t = (int8_t*)calloc((size_t)192 * 192, 1);
    if (!f->W0_qual_t || !f->W0_seq_t || !f->W1_t) { fast_model_free(f); return 0; }
    for (int g = 0; g < 48; g++) {
        for (int c = 0; c < dqp / 4; c++) {
            int8_t *dst = f->W0_qual_t + ((size_t)g * (dqp / 4) + c) * 16;
            for (int r = 0; r < 4; r++)
                memcpy(dst + r * 4, f->W0_qual + (size_t)(g * 4 + r) * dqp + c * 4, 4);
        }
        for (int c = 0; c < dsp / 4; c++) {
            int8_t *dst = f->W0_seq_t + ((size_t)g * (dsp / 4) + c) * 16;
            for (int r = 0; r < 4; r++)
                memcpy(dst + r * 4, f->W0_seq + (size_t)(g * 4 + r) * dsp + c * 4, 4);
        }
        for (int c = 0; c < 48; c++) {
            int8_t *dst = f->W1_t + ((size_t)g * 48 + c) * 16;
            for (int r = 0; r < 4; r++)
                memcpy(dst + r * 4, m->W[1] + (size_t)(g * 4 + r) * m->Hpad[0] + c * 4, 4);
        }
    }
    f->t_ok = 1;
    f->fast = 1;
    f->split = 1;
    return 1;
}

static inline void build_x_chunks(const Model *m, const XChunk *chunks, int nc, const uint16_t *fv, int8_t *x) {
    for (int c = 0; c < nc; c++) {
        const XChunk *ch = &chunks[c];
        int8_t *dst = x + c * 16;
        switch (ch->kind) {
        case 0: {
            uint32_t v0, v1, v2, v3;
            memcpy(&v0, m->E_buf + ch->eo[0] + (size_t)fv[ch->fi[0]] * 4, 4);
            memcpy(&v1, m->E_buf + ch->eo[1] + (size_t)fv[ch->fi[1]] * 4, 4);
            memcpy(&v2, m->E_buf + ch->eo[2] + (size_t)fv[ch->fi[2]] * 4, 4);
            memcpy(&v3, m->E_buf + ch->eo[3] + (size_t)fv[ch->fi[3]] * 4, 4);
            uint32x4_t v = vcombine_u32(vcreate_u32((uint64_t)v0 | ((uint64_t)v1 << 32)), vcreate_u32((uint64_t)v2 | ((uint64_t)v3 << 32)));
            vst1q_u8((uint8_t*)dst, vreinterpretq_u8_u32(v));
            break;
        }
        case 1: {
            uint64_t v0, v1;
            memcpy(&v0, m->E_buf + ch->eo[0] + (size_t)fv[ch->fi[0]] * 8, 8);
            memcpy(&v1, m->E_buf + ch->eo[1] + (size_t)fv[ch->fi[1]] * 8, 8);
            uint8x16_t v = vcombine_u8(vreinterpret_u8_u64(vcreate_u64(v0)), vreinterpret_u8_u64(vcreate_u64(v1)));
            vst1q_u8((uint8_t*)dst, v);
            break;
        }
        case 2: {
            uint8x16_t v = vld1q_u8((const uint8_t*)(m->E_buf + ch->eo[0] + (size_t)fv[ch->fi[0]] * 16));
            vst1q_u8((uint8_t*)dst, v);
            break;
        }
        case 3: {
            uint64_t v0; uint32_t v1, v2;
            memcpy(&v0, m->E_buf + ch->eo[0] + (size_t)fv[ch->fi[0]] * 8, 8);
            memcpy(&v1, m->E_buf + ch->eo[1] + (size_t)fv[ch->fi[1]] * 4, 4);
            memcpy(&v2, m->E_buf + ch->eo[2] + (size_t)fv[ch->fi[2]] * 4, 4);
            uint8x16_t v = vcombine_u8(vreinterpret_u8_u64(vcreate_u64(v0)), vreinterpret_u8_u32(vcreate_u32((uint64_t)v1 | ((uint64_t)v2 << 32))));
            vst1q_u8((uint8_t*)dst, v);
            break;
        }
        case 5: {
            uint32_t v0, v1;
            memcpy(&v0, m->E_buf + ch->eo[0] + (size_t)fv[ch->fi[0]] * 4, 4);
            memcpy(&v1, m->E_buf + ch->eo[1] + (size_t)fv[ch->fi[1]] * 4, 4);
            uint8x16_t v = vcombine_u8(vreinterpret_u8_u32(vcreate_u32((uint64_t)v0 | ((uint64_t)v1 << 32))), vdup_n_u8(0));
            vst1q_u8((uint8_t*)dst, v);
            break;
        }
        case 6: {
            uint64_t v0;
            memcpy(&v0, m->E_buf + ch->eo[0] + (size_t)fv[ch->fi[0]] * 8, 8);
            uint8x16_t v = vcombine_u8(vreinterpret_u8_u64(vcreate_u64(v0)), vdup_n_u8(0));
            vst1q_u8((uint8_t*)dst, v);
            break;
        }
        case 7: {
            uint16_t v0;
            memcpy(&v0, m->E_buf + ch->eo[0] + (size_t)fv[ch->fi[0]] * 2, 2);
            uint8x16_t v = vreinterpretq_u8_u16(vsetq_lane_u16(v0, vdupq_n_u16(0), 0));
            vst1q_u8((uint8_t*)dst, v);
            break;
        }
        default: {
            int8_t tmp[16] = {0};
            for (int k = 0; k < ch->n; k++)
                memcpy(tmp + ch->off[k], m->E_buf + ch->eo[k] + (size_t)fv[ch->fi[k]] * ch->len[k], ch->len[k]);
            vst1q_u8((uint8_t*)dst, vld1q_u8((const uint8_t*)tmp));
            break;
        }
        }
    }
}
static inline void build_x_seq(const Model *m, const FastModel *f, const uint16_t *fv, int8_t *x) {
    build_x_chunks(m, f->cs, f->ncs, fv, x);
}
static inline void build_x_qual(const Model *m, const FastModel *f, const uint16_t *fv, int8_t *x) {
    build_x_chunks(m, f->cq, f->ncq, fv, x);
}

#define DEF_L0_SEQ(NAME, N) \
static inline void NAME(const int8_t *W, const int8_t *x, int32_t *out) { \
    for (int j = 0; j < 192; j += 8) { \
        const int8_t *w0 = W + (size_t)(j+0)*(N), *w1 = W + (size_t)(j+1)*(N), *w2 = W + (size_t)(j+2)*(N), *w3 = W + (size_t)(j+3)*(N); \
        const int8_t *w4 = W + (size_t)(j+4)*(N), *w5 = W + (size_t)(j+5)*(N), *w6 = W + (size_t)(j+6)*(N), *w7 = W + (size_t)(j+7)*(N); \
        int32x4_t a0=vdupq_n_s32(0),a1=a0,b0=a0,b1=a0,c0=a0,c1=a0,d0=a0,d1=a0,e0=a0,e1=a0,f0=a0,f1=a0,g0=a0,g1=a0,h0=a0,h1=a0; \
        for (int i = 0; i < (N); i += 32) { \
            int8x16_t x0 = vld1q_s8(x + i), x1 = vld1q_s8(x + i + 16); \
            a0 = vdotq_s32(a0, vld1q_s8(w0 + i), x0); a1 = vdotq_s32(a1, vld1q_s8(w0 + i + 16), x1); \
            b0 = vdotq_s32(b0, vld1q_s8(w1 + i), x0); b1 = vdotq_s32(b1, vld1q_s8(w1 + i + 16), x1); \
            c0 = vdotq_s32(c0, vld1q_s8(w2 + i), x0); c1 = vdotq_s32(c1, vld1q_s8(w2 + i + 16), x1); \
            d0 = vdotq_s32(d0, vld1q_s8(w3 + i), x0); d1 = vdotq_s32(d1, vld1q_s8(w3 + i + 16), x1); \
            e0 = vdotq_s32(e0, vld1q_s8(w4 + i), x0); e1 = vdotq_s32(e1, vld1q_s8(w4 + i + 16), x1); \
            f0 = vdotq_s32(f0, vld1q_s8(w5 + i), x0); f1 = vdotq_s32(f1, vld1q_s8(w5 + i + 16), x1); \
            g0 = vdotq_s32(g0, vld1q_s8(w6 + i), x0); g1 = vdotq_s32(g1, vld1q_s8(w6 + i + 16), x1); \
            h0 = vdotq_s32(h0, vld1q_s8(w7 + i), x0); h1 = vdotq_s32(h1, vld1q_s8(w7 + i + 16), x1); \
        } \
        int32_t a[8]; \
        a[0] = vaddvq_s32(vaddq_s32(a0, a1)); a[1] = vaddvq_s32(vaddq_s32(b0, b1)); \
        a[2] = vaddvq_s32(vaddq_s32(c0, c1)); a[3] = vaddvq_s32(vaddq_s32(d0, d1)); \
        a[4] = vaddvq_s32(vaddq_s32(e0, e1)); a[5] = vaddvq_s32(vaddq_s32(f0, f1)); \
        a[6] = vaddvq_s32(vaddq_s32(g0, g1)); a[7] = vaddvq_s32(vaddq_s32(h0, h1)); \
        vst1q_s32(out + j, vld1q_s32(a)); vst1q_s32(out + j + 4, vld1q_s32(a + 4)); \
    } \
}
DEF_L0_SEQ(l0_seq_256, 256)
DEF_L0_SEQ(l0_seq_288, 288)
DEF_L0_SEQ(l0_seq_320, 320)

static inline int8x8_t relu_quant8_vec(const int32_t *acc, const float *sw, const float *b, const float *inv_h) {
    int32x4_t a0 = vld1q_s32(acc), a1 = vld1q_s32(acc + 4);
    float32x4_t z0 = vmulq_f32(vcvtq_f32_s32(a0), vld1q_f32(sw));
    float32x4_t z1 = vmulq_f32(vcvtq_f32_s32(a1), vld1q_f32(sw + 4));
    z0 = vaddq_f32(z0, vld1q_f32(b)); z1 = vaddq_f32(z1, vld1q_f32(b + 4));
    z0 = vmaxq_f32(z0, vdupq_n_f32(0.0f)); z1 = vmaxq_f32(z1, vdupq_n_f32(0.0f));
    z0 = vmulq_f32(z0, vld1q_f32(inv_h)); z1 = vmulq_f32(z1, vld1q_f32(inv_h + 4));
    int32x4_t q0 = vcvtnq_s32_f32(z0), q1 = vcvtnq_s32_f32(z1);
    q0 = vminq_s32(q0, vdupq_n_s32(127)); q1 = vminq_s32(q1, vdupq_n_s32(127));
    int16x8_t h = vcombine_s16(vqmovn_s32(q0), vqmovn_s32(q1));
    return vqmovn_s16(h);
}

#define L0_QUAL_8V(N, J, RES) do { \
    const int8_t *w0 = W + (size_t)((J)+0)*(N), *w1 = W + (size_t)((J)+1)*(N), *w2 = W + (size_t)((J)+2)*(N), *w3 = W + (size_t)((J)+3)*(N); \
    const int8_t *w4 = W + (size_t)((J)+4)*(N), *w5 = W + (size_t)((J)+5)*(N), *w6 = W + (size_t)((J)+6)*(N), *w7 = W + (size_t)((J)+7)*(N); \
    int32x4_t a0=vdupq_n_s32(0),a1=a0,b0=a0,b1=a0,c0=a0,c1=a0,d0=a0,d1=a0,e0=a0,e1=a0,f0=a0,f1=a0,g0=a0,g1=a0,h0=a0,h1=a0; \
    _Pragma("clang loop unroll(disable)") \
    for (int i = 0; i < (N); i += 32) { \
        int8x16_t x0 = vld1q_s8(x + i), x1 = vld1q_s8(x + i + 16); \
        a0 = vdotq_s32(a0, vld1q_s8(w0 + i), x0); a1 = vdotq_s32(a1, vld1q_s8(w0 + i + 16), x1); \
        b0 = vdotq_s32(b0, vld1q_s8(w1 + i), x0); b1 = vdotq_s32(b1, vld1q_s8(w1 + i + 16), x1); \
        c0 = vdotq_s32(c0, vld1q_s8(w2 + i), x0); c1 = vdotq_s32(c1, vld1q_s8(w2 + i + 16), x1); \
        d0 = vdotq_s32(d0, vld1q_s8(w3 + i), x0); d1 = vdotq_s32(d1, vld1q_s8(w3 + i + 16), x1); \
        e0 = vdotq_s32(e0, vld1q_s8(w4 + i), x0); e1 = vdotq_s32(e1, vld1q_s8(w4 + i + 16), x1); \
        f0 = vdotq_s32(f0, vld1q_s8(w5 + i), x0); f1 = vdotq_s32(f1, vld1q_s8(w5 + i + 16), x1); \
        g0 = vdotq_s32(g0, vld1q_s8(w6 + i), x0); g1 = vdotq_s32(g1, vld1q_s8(w6 + i + 16), x1); \
        h0 = vdotq_s32(h0, vld1q_s8(w7 + i), x0); h1 = vdotq_s32(h1, vld1q_s8(w7 + i + 16), x1); \
    } \
    int32_t acc[8]; \
    acc[0] = vaddvq_s32(vaddq_s32(a0, a1)); acc[1] = vaddvq_s32(vaddq_s32(b0, b1)); \
    acc[2] = vaddvq_s32(vaddq_s32(c0, c1)); acc[3] = vaddvq_s32(vaddq_s32(d0, d1)); \
    acc[4] = vaddvq_s32(vaddq_s32(e0, e1)); acc[5] = vaddvq_s32(vaddq_s32(f0, f1)); \
    acc[6] = vaddvq_s32(vaddq_s32(g0, g1)); acc[7] = vaddvq_s32(vaddq_s32(h0, h1)); \
    int32x4_t s0 = vaddq_s32(vld1q_s32(acc), vld1q_s32(acc_seq + (J))); \
    int32x4_t s1 = vaddq_s32(vld1q_s32(acc + 4), vld1q_s32(acc_seq + (J) + 4)); \
    vst1q_s32(acc, s0); vst1q_s32(acc + 4, s1); \
    RES = relu_quant8_vec(acc, sW + (J), b + (J), inv_h + (J)); \
} while (0)

#define DEF_L0_QUAL(NAME, N) \
static inline void NAME(const int8_t *W, const int8_t *x, const int32_t *acc_seq, const float *sW, const float *b, const float *inv_h, int8_t *out) { \
    for (int j = 0; j < 192; j += 16) { \
        int8x8_t o0, o1; \
        L0_QUAL_8V(N, j, o0); \
        L0_QUAL_8V(N, j + 8, o1); \
        vst1q_s8(out + j, vcombine_s8(o0, o1)); \
    } \
}
DEF_L0_QUAL(l0_qual_256, 256)
DEF_L0_QUAL(l0_qual_288, 288)
DEF_L0_QUAL(l0_qual_320, 320)

static inline void l0_seq_dispatch(const FastModel *f, const int8_t *x, int32_t *out) {
    if (f->D_seq_pad == 320) l0_seq_320(f->W0_seq, x, out);
    else if (f->D_seq_pad == 288) l0_seq_288(f->W0_seq, x, out);
    else l0_seq_256(f->W0_seq, x, out);
}
#define L0S_T_PASS(N, J, Wp, x, out) do { \
    int32x4_t a[16]; for (int g = 0; g < 16; g++) a[g] = vdupq_n_s32(0); \
    for (int i = 0; i < (N); i += 16) { \
        int8x16_t xv = vld1q_s8((x) + i); \
        _Pragma("clang loop unroll(full)") \
        for (int g = 0; g < 16; g++) { \
            const int8_t *wg = (Wp) + (size_t)g * ((N) / 4) * 16 + (size_t)(i / 4) * 16; \
            a[g] = vdotq_laneq_s32(a[g], vld1q_s8(wg + 0), xv, 0); \
            a[g] = vdotq_laneq_s32(a[g], vld1q_s8(wg + 16), xv, 1); \
            a[g] = vdotq_laneq_s32(a[g], vld1q_s8(wg + 32), xv, 2); \
            a[g] = vdotq_laneq_s32(a[g], vld1q_s8(wg + 48), xv, 3); \
        } \
    } \
    for (int g = 0; g < 16; g++) vst1q_s32((out) + (J) + g * 4, a[g]); \
} while (0)
#define DEF_L0_SEQ_T(NAME, N) \
static inline void NAME(const int8_t *Wt, const int8_t *x, int32_t *out) { \
    L0S_T_PASS(N, 0, Wt, x, out); \
    L0S_T_PASS(N, 64, Wt + (size_t)64 * (N), x, out); \
    L0S_T_PASS(N, 128, Wt + (size_t)128 * (N), x, out); \
}
DEF_L0_SEQ_T(l0_seq_t_256, 256)
DEF_L0_SEQ_T(l0_seq_t_288, 288)
DEF_L0_SEQ_T(l0_seq_t_320, 320)
static inline void l0_seq_t_dispatch(const FastModel *f, const int8_t *x, int32_t *out) {
    if (f->D_seq_pad == 320) l0_seq_t_320(f->W0_seq_t, x, out);
    else if (f->D_seq_pad == 288) l0_seq_t_288(f->W0_seq_t, x, out);
    else l0_seq_t_256(f->W0_seq_t, x, out);
}
static inline void l0_qual_dispatch(const FastModel *f, const int8_t *x, const int32_t *acc_seq, const float *sW, const float *b, const float *inv_h, int8_t *out) {
    if (f->D_qual_pad == 320) l0_qual_320(f->W0_qual, x, acc_seq, sW, b, inv_h, out);
    else if (f->D_qual_pad == 288) l0_qual_288(f->W0_qual, x, acc_seq, sW, b, inv_h, out);
    else l0_qual_256(f->W0_qual, x, acc_seq, sW, b, inv_h, out);
}

// Transposed 4-row-group kernels: each 16-byte weight vector holds 4 rows x
// 4 K values, and SDOT by element broadcasts a 4-byte x chunk across the 4
// row lanes.  The final accumulator vector already holds 4 row sums, so the
// epilogue needs no horizontal reductions.
static inline int8x8_t relu_quant8_vecs(int32x4_t a0, int32x4_t a1, const float *sw, const float *b, const float *inv_h) {
    float32x4_t z0 = vmulq_f32(vcvtq_f32_s32(a0), vld1q_f32(sw));
    float32x4_t z1 = vmulq_f32(vcvtq_f32_s32(a1), vld1q_f32(sw + 4));
    z0 = vaddq_f32(z0, vld1q_f32(b)); z1 = vaddq_f32(z1, vld1q_f32(b + 4));
    z0 = vmaxq_f32(z0, vdupq_n_f32(0.0f)); z1 = vmaxq_f32(z1, vdupq_n_f32(0.0f));
    z0 = vmulq_f32(z0, vld1q_f32(inv_h)); z1 = vmulq_f32(z1, vld1q_f32(inv_h + 4));
    int32x4_t q0 = vcvtnq_s32_f32(z0), q1 = vcvtnq_s32_f32(z1);
    q0 = vminq_s32(q0, vdupq_n_s32(127)); q1 = vminq_s32(q1, vdupq_n_s32(127));
    int16x8_t h = vcombine_s16(vqmovn_s32(q0), vqmovn_s32(q1));
    return vqmovn_s16(h);
}

#define L0Q_T_PASS(N, J, Wp, x, acc_seq, sW, b, inv_h, out) do { \
    int32x4_t a[16]; for (int g = 0; g < 16; g++) a[g] = vdupq_n_s32(0); \
    for (int i = 0; i < (N); i += 16) { \
        int8x16_t xv = vld1q_s8((x) + i); \
        _Pragma("clang loop unroll(full)") \
        for (int g = 0; g < 16; g++) { \
            const int8_t *wg = (Wp) + (size_t)g * ((N) / 4) * 16 + (size_t)(i / 4) * 16; \
            a[g] = vdotq_laneq_s32(a[g], vld1q_s8(wg + 0), xv, 0); \
            a[g] = vdotq_laneq_s32(a[g], vld1q_s8(wg + 16), xv, 1); \
            a[g] = vdotq_laneq_s32(a[g], vld1q_s8(wg + 32), xv, 2); \
            a[g] = vdotq_laneq_s32(a[g], vld1q_s8(wg + 48), xv, 3); \
        } \
    } \
    for (int p = 0; p < 8; p++) { \
        int j = (J) + p * 8; \
        int32x4_t s0 = vaddq_s32(a[2 * p], vld1q_s32((acc_seq) + j)); \
        int32x4_t s1 = vaddq_s32(a[2 * p + 1], vld1q_s32((acc_seq) + j + 4)); \
        int8x8_t o = relu_quant8_vecs(s0, s1, (sW) + j, (b) + j, (inv_h) + j); \
        vst1_s8((out) + j, o); \
    } \
} while (0)

static inline void l0_qual_t_288(const int8_t *Wt, const int8_t *x, const int32_t *acc_seq, const float *sW, const float *b, const float *inv_h, int8_t *out) {
    for (int jb = 0; jb < 192; jb += 64) {
        const int8_t *Wp = Wt + (size_t)jb * 288;
        L0Q_T_PASS(288, jb, Wp, x, acc_seq, sW, b, inv_h, out);
    }
}
static inline void l0_qual_t_256(const int8_t *Wt, const int8_t *x, const int32_t *acc_seq, const float *sW, const float *b, const float *inv_h, int8_t *out) {
    for (int jb = 0; jb < 192; jb += 64) {
        const int8_t *Wp = Wt + (size_t)jb * 256;
        L0Q_T_PASS(256, jb, Wp, x, acc_seq, sW, b, inv_h, out);
    }
}
static inline void l0_qual_t_320(const int8_t *Wt, const int8_t *x, const int32_t *acc_seq, const float *sW, const float *b, const float *inv_h, int8_t *out) {
    for (int jb = 0; jb < 192; jb += 64) {
        const int8_t *Wp = Wt + (size_t)jb * 320;
        L0Q_T_PASS(320, jb, Wp, x, acc_seq, sW, b, inv_h, out);
    }
}
static inline void l0_qual_t_dispatch(const FastModel *f, const int8_t *x, const int32_t *acc_seq, const float *sW, const float *b, const float *inv_h, int8_t *out) {
    if (f->D_qual_pad == 288) l0_qual_t_288(f->W0_qual_t, x, acc_seq, sW, b, inv_h, out);
    else if (f->D_qual_pad == 320) l0_qual_t_320(f->W0_qual_t, x, acc_seq, sW, b, inv_h, out);
    else l0_qual_t_256(f->W0_qual_t, x, acc_seq, sW, b, inv_h, out);
}

// Main-thread 128 rows (rows 0..127) and helper-thread 64 rows (rows
// 128..191) of layer-0 quality for the two-thread split.  Main has enough
// work to hide the helper's handoff latency; the helper keeps ~30% slack
// for its sequence-feature work and slower-core scheduling.
#define DEF_L0_QUAL_MAIN128(NAME, N) \
static inline void NAME(const int8_t *Wt, const int8_t *x, const int32_t *acc_seq, const float *sW, const float *b, const float *inv_h, int8_t *out) { \
    L0Q_T_PASS(N, 0, Wt, x, acc_seq, sW, b, inv_h, out); \
    L0Q_T_PASS(N, 64, Wt + (size_t)64 * (N), x, acc_seq, sW, b, inv_h, out); \
}
DEF_L0_QUAL_MAIN128(l0_qual_t_main128_256, 256)
DEF_L0_QUAL_MAIN128(l0_qual_t_main128_288, 288)
DEF_L0_QUAL_MAIN128(l0_qual_t_main128_320, 320)
static inline void l0_qual_t_main128_dispatch(const FastModel *f, const int8_t *x, const int32_t *acc_seq, const float *sW, const float *b, const float *inv_h, int8_t *out) {
    if (f->D_qual_pad == 288) l0_qual_t_main128_288(f->W0_qual_t, x, acc_seq, sW, b, inv_h, out);
    else if (f->D_qual_pad == 320) l0_qual_t_main128_320(f->W0_qual_t, x, acc_seq, sW, b, inv_h, out);
    else l0_qual_t_main128_256(f->W0_qual_t, x, acc_seq, sW, b, inv_h, out);
}
#define L0Q_T_TAIL64_PASS(N, J0, Wt, x, acc_seq, sW, b, inv_h, out) do { \
    const int8_t *Wp = (Wt) + (size_t)(J0) * (N); \
    int32x4_t a[16]; for (int g = 0; g < 16; g++) a[g] = vdupq_n_s32(0); \
    for (int i = 0; i < (N); i += 16) { \
        int8x16_t xv = vld1q_s8((x) + i); \
        _Pragma("clang loop unroll(full)") \
        for (int g = 0; g < 16; g++) { \
            const int8_t *wg = Wp + (size_t)g * ((N) / 4) * 16 + (size_t)(i / 4) * 16; \
            a[g] = vdotq_laneq_s32(a[g], vld1q_s8(wg + 0), xv, 0); \
            a[g] = vdotq_laneq_s32(a[g], vld1q_s8(wg + 16), xv, 1); \
            a[g] = vdotq_laneq_s32(a[g], vld1q_s8(wg + 32), xv, 2); \
            a[g] = vdotq_laneq_s32(a[g], vld1q_s8(wg + 48), xv, 3); \
        } \
    } \
    for (int p = 0; p < 8; p++) { \
        int ja = (J0) + p * 8; \
        int jo = p * 8; \
        int32x4_t s0 = vaddq_s32(a[2 * p], vld1q_s32((acc_seq) + ja)); \
        int32x4_t s1 = vaddq_s32(a[2 * p + 1], vld1q_s32((acc_seq) + ja + 4)); \
        int8x8_t o = relu_quant8_vecs(s0, s1, (sW) + ja, (b) + ja, (inv_h) + ja); \
        vst1_s8((out) + jo, o); \
    } \
} while (0)
#define DEF_L0_QUAL_TAIL64(NAME, N) \
static inline void NAME(const int8_t *Wt, const int8_t *x, const int32_t *acc_seq, const float *sW, const float *b, const float *inv_h, int8_t *out) { \
    L0Q_T_TAIL64_PASS(N, 128, Wt, x, acc_seq, sW, b, inv_h, out); \
}
DEF_L0_QUAL_TAIL64(l0_qual_t_tail64_256, 256)
DEF_L0_QUAL_TAIL64(l0_qual_t_tail64_288, 288)
DEF_L0_QUAL_TAIL64(l0_qual_t_tail64_320, 320)
static inline void l0_qual_t_tail64_dispatch(const FastModel *f, const int8_t *x, const int32_t *acc_seq, const float *sW, const float *b, const float *inv_h, int8_t *out) {
    if (f->D_qual_pad == 288) l0_qual_t_tail64_288(f->W0_qual_t, x, acc_seq, sW, b, inv_h, out);
    else if (f->D_qual_pad == 320) l0_qual_t_tail64_320(f->W0_qual_t, x, acc_seq, sW, b, inv_h, out);
    else l0_qual_t_tail64_256(f->W0_qual_t, x, acc_seq, sW, b, inv_h, out);
}

static inline int8x8_t l0_192_8v(const int8_t *W, const int8_t *x, int j, const float *sW, const float *b, const float *inv_h) {
    const int8_t *w0 = W + (size_t)(j+0)*192, *w1 = W + (size_t)(j+1)*192, *w2 = W + (size_t)(j+2)*192, *w3 = W + (size_t)(j+3)*192;
    const int8_t *w4 = W + (size_t)(j+4)*192, *w5 = W + (size_t)(j+5)*192, *w6 = W + (size_t)(j+6)*192, *w7 = W + (size_t)(j+7)*192;
    int32x4_t a0=vdupq_n_s32(0),a1=a0,b0=a0,b1=a0,c0=a0,c1=a0,d0=a0,d1=a0,e0=a0,e1=a0,f0=a0,f1=a0,g0=a0,g1=a0,h0=a0,h1=a0;
    _Pragma("clang loop unroll(disable)")
    for (int i = 0; i < 192; i += 32) {
        int8x16_t x0 = vld1q_s8(x + i), x1 = vld1q_s8(x + i + 16);
        a0 = vdotq_s32(a0, vld1q_s8(w0 + i), x0); a1 = vdotq_s32(a1, vld1q_s8(w0 + i + 16), x1);
        b0 = vdotq_s32(b0, vld1q_s8(w1 + i), x0); b1 = vdotq_s32(b1, vld1q_s8(w1 + i + 16), x1);
        c0 = vdotq_s32(c0, vld1q_s8(w2 + i), x0); c1 = vdotq_s32(c1, vld1q_s8(w2 + i + 16), x1);
        d0 = vdotq_s32(d0, vld1q_s8(w3 + i), x0); d1 = vdotq_s32(d1, vld1q_s8(w3 + i + 16), x1);
        e0 = vdotq_s32(e0, vld1q_s8(w4 + i), x0); e1 = vdotq_s32(e1, vld1q_s8(w4 + i + 16), x1);
        f0 = vdotq_s32(f0, vld1q_s8(w5 + i), x0); f1 = vdotq_s32(f1, vld1q_s8(w5 + i + 16), x1);
        g0 = vdotq_s32(g0, vld1q_s8(w6 + i), x0); g1 = vdotq_s32(g1, vld1q_s8(w6 + i + 16), x1);
        h0 = vdotq_s32(h0, vld1q_s8(w7 + i), x0); h1 = vdotq_s32(h1, vld1q_s8(w7 + i + 16), x1);
    }
    int32_t acc[8];
    acc[0] = vaddvq_s32(vaddq_s32(a0, a1)); acc[1] = vaddvq_s32(vaddq_s32(b0, b1));
    acc[2] = vaddvq_s32(vaddq_s32(c0, c1)); acc[3] = vaddvq_s32(vaddq_s32(d0, d1));
    acc[4] = vaddvq_s32(vaddq_s32(e0, e1)); acc[5] = vaddvq_s32(vaddq_s32(f0, f1));
    acc[6] = vaddvq_s32(vaddq_s32(g0, g1)); acc[7] = vaddvq_s32(vaddq_s32(h0, h1));
    return relu_quant8_vec(acc, sW + j, b + j, inv_h + j);
}
static inline void l0_192(const int8_t *W, const int8_t *x, int H, const float *sW, const float *b, const float *inv_h, int8_t *out) {
    (void)H;
    for (int j = 0; j < 192; j += 16) {
        int8x8_t o0 = l0_192_8v(W, x, j, sW, b, inv_h);
        int8x8_t o1 = l0_192_8v(W, x, j + 8, sW, b, inv_h);
        vst1q_s8(out + j, vcombine_s8(o0, o1));
    }
}
#define L1_T_PASS(J, Wp, x, sW, b, inv_h, out) do { \
    int32x4_t a[16]; for (int g = 0; g < 16; g++) a[g] = vdupq_n_s32(0); \
    for (int i = 0; i < 192; i += 16) { \
        int8x16_t xv = vld1q_s8((x) + i); \
        _Pragma("clang loop unroll(full)") \
        for (int g = 0; g < 16; g++) { \
            const int8_t *wg = (Wp) + (size_t)g * 48 * 16 + (size_t)(i / 4) * 16; \
            a[g] = vdotq_laneq_s32(a[g], vld1q_s8(wg + 0), xv, 0); \
            a[g] = vdotq_laneq_s32(a[g], vld1q_s8(wg + 16), xv, 1); \
            a[g] = vdotq_laneq_s32(a[g], vld1q_s8(wg + 32), xv, 2); \
            a[g] = vdotq_laneq_s32(a[g], vld1q_s8(wg + 48), xv, 3); \
        } \
    } \
    for (int p = 0; p < 8; p++) { \
        int j = (J) + p * 8; \
        int8x8_t o = relu_quant8_vecs(a[2 * p], a[2 * p + 1], (sW) + j, (b) + j, (inv_h) + j); \
        vst1_s8((out) + j, o); \
    } \
} while (0)
static inline void l0_192_t(const int8_t *Wt, const int8_t *x, const float *sW, const float *b, const float *inv_h, int8_t *out) {
    for (int jb = 0; jb < 192; jb += 64) {
        const int8_t *Wp = Wt + (size_t)jb * 192;
        L1_T_PASS(jb, Wp, x, sW, b, inv_h, out);
    }
}

static inline void out_rows8_192(const int8_t *W, const int8_t *x, int K, const float *sW, const float *b, float *logits) {
    int k = 0;
    for (; k + 8 <= K; k += 8) {
        const int8_t *w0 = W + (size_t)(k+0)*192, *w1 = W + (size_t)(k+1)*192, *w2 = W + (size_t)(k+2)*192, *w3 = W + (size_t)(k+3)*192;
        const int8_t *w4 = W + (size_t)(k+4)*192, *w5 = W + (size_t)(k+5)*192, *w6 = W + (size_t)(k+6)*192, *w7 = W + (size_t)(k+7)*192;
        int32x4_t a0=vdupq_n_s32(0),a1=a0,b0=a0,b1=a0,c0=a0,c1=a0,d0=a0,d1=a0,e0=a0,e1=a0,f0=a0,f1=a0,g0=a0,g1=a0,h0=a0,h1=a0;
        for (int i = 0; i < 192; i += 32) {
            int8x16_t x0 = vld1q_s8(x + i), x1 = vld1q_s8(x + i + 16);
            a0 = vdotq_s32(a0, vld1q_s8(w0 + i), x0); a1 = vdotq_s32(a1, vld1q_s8(w0 + i + 16), x1);
            b0 = vdotq_s32(b0, vld1q_s8(w1 + i), x0); b1 = vdotq_s32(b1, vld1q_s8(w1 + i + 16), x1);
            c0 = vdotq_s32(c0, vld1q_s8(w2 + i), x0); c1 = vdotq_s32(c1, vld1q_s8(w2 + i + 16), x1);
            d0 = vdotq_s32(d0, vld1q_s8(w3 + i), x0); d1 = vdotq_s32(d1, vld1q_s8(w3 + i + 16), x1);
            e0 = vdotq_s32(e0, vld1q_s8(w4 + i), x0); e1 = vdotq_s32(e1, vld1q_s8(w4 + i + 16), x1);
            f0 = vdotq_s32(f0, vld1q_s8(w5 + i), x0); f1 = vdotq_s32(f1, vld1q_s8(w5 + i + 16), x1);
            g0 = vdotq_s32(g0, vld1q_s8(w6 + i), x0); g1 = vdotq_s32(g1, vld1q_s8(w6 + i + 16), x1);
            h0 = vdotq_s32(h0, vld1q_s8(w7 + i), x0); h1 = vdotq_s32(h1, vld1q_s8(w7 + i + 16), x1);
        }
        int32_t acc[8];
        acc[0] = vaddvq_s32(vaddq_s32(a0, a1)); acc[1] = vaddvq_s32(vaddq_s32(b0, b1));
        acc[2] = vaddvq_s32(vaddq_s32(c0, c1)); acc[3] = vaddvq_s32(vaddq_s32(d0, d1));
        acc[4] = vaddvq_s32(vaddq_s32(e0, e1)); acc[5] = vaddvq_s32(vaddq_s32(f0, f1));
        acc[6] = vaddvq_s32(vaddq_s32(g0, g1)); acc[7] = vaddvq_s32(vaddq_s32(h0, h1));
        for (int q = 0; q < 8; q += 4) {
            float32x4_t z = vmulq_f32(vcvtq_f32_s32(vld1q_s32(acc + q)), vld1q_f32(sW + k + q));
            z = vaddq_f32(z, vld1q_f32(b + k + q));
            vst1q_f32(logits + k + q, z);
        }
    }
    for (; k + 4 <= K; k += 4) {
        int32_t acc[4];
        for (int q = 0; q < 4; q++) acc[q] = dot4_192(W + (size_t)(k + q) * 192, x);
        float32x4_t z = vmulq_f32(vcvtq_f32_s32(vld1q_s32(acc)), vld1q_f32(sW + k));
        z = vaddq_f32(z, vld1q_f32(b + k));
        vst1q_f32(logits + k, z);
    }
    for (; k < K; k++) {
        int32_t a = dot4_192(W + (size_t)k * 192, x);
        logits[k] = fmaf((float)a, sW[k], b[k]);
    }
}

#else
#define FAST_SPLIT_AVAILABLE 0
static inline void fast_model_free(FastModel *f) { (void)f; }
static inline int fast_model_init(FastModel *f, const Model *m) { (void)m; memset(f, 0, sizeof(*f)); return 1; }
#endif
#endif
