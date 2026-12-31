#ifndef SF_SME_H
#define SF_SME_H
#if defined(__aarch64__)
#include <arm_sme.h>
#include <arm_sve.h>
#include <sys/sysctl.h>
#endif

static int sf_sme_available(void) {
    static int cached = -1;
    if (cached >= 0) return cached;
    int ok = 0;
#if defined(__aarch64__)
    int v = 0; size_t sz = sizeof(v);
    if (sysctlbyname("hw.optional.arm.FEAT_SME", &v, &sz, NULL, 0) == 0 && v != 0) ok = 1;
#endif
    if (getenv("SF_NO_SME")) ok = 0;
    cached = ok;
    return cached;
}

#if defined(__aarch64__)
static int8_t *sme_pack_w(const int8_t *W, int H, int Kpad) {
    int R = (H + 15) / 16, KB = Kpad / 4;
    int8_t *p = (int8_t *)calloc((size_t)R * KB * 64, 1);
    if (!p) return NULL;
    for (int r = 0; r < H; r++) for (int kb = 0; kb < KB; kb++) {
        int8_t *d = p + ((size_t)(r / 16) * KB + kb) * 64 + (size_t)(r % 16) * 4;
        memcpy(d, W + (size_t)r * Kpad + kb * 4, 4);
    }
    return p;
}

static void sme_pack_x16(const int8_t *Xbase, int stride, int Kpad, int8_t *p) {
    int KB = Kpad / 4;
    for (int kb = 0; kb < KB; kb++) for (int s = 0; s < 16; s++)
        memcpy(p + (size_t)kb * 64 + s * 4, Xbase + (size_t)s * stride + kb * 4, 4);
}

__attribute__((target("sme"))) __arm_new("za") __attribute__((noinline))
static void sme_relu_stream(const int8_t *Wp, const int8_t *Xp, int H, int Kpad, const float *sw, const float *sb, int8_t *out, int out_stride) __arm_streaming {
    svbool_t pg8 = svptrue_b8(), pg32 = svptrue_b32(), pg16 = svptrue_pat_b8(SV_VL16);
    int R = (H + 15) / 16, KB = Kpad / 4;
    svfloat32_t zero = svdup_f32(0.0f);
    svint32_t v127 = svdup_s32(127);
    for (int rb4 = 0; rb4 < R; rb4 += 4) {
        svzero_za();
        int nrb = (R - rb4 < 4) ? (R - rb4) : 4;
        if (nrb == 4) {
            const int8_t *p0 = Wp + (size_t)(rb4 + 0) * KB * 64;
            const int8_t *p1 = Wp + (size_t)(rb4 + 1) * KB * 64;
            const int8_t *p2 = Wp + (size_t)(rb4 + 2) * KB * 64;
            const int8_t *p3 = Wp + (size_t)(rb4 + 3) * KB * 64;
            const int8_t *xp = Xp;
            for (int kb = 0; kb < KB; kb++) {
                svint8_t bv = svld1_s8(pg8, xp); xp += 64;
                svint8_t a0 = svld1_s8(pg8, p0); p0 += 64;
                svint8_t a1 = svld1_s8(pg8, p1); p1 += 64;
                svint8_t a2 = svld1_s8(pg8, p2); p2 += 64;
                svint8_t a3 = svld1_s8(pg8, p3); p3 += 64;
                svmopa_za32_s8_m(0, pg8, pg8, a0, bv);
                svmopa_za32_s8_m(1, pg8, pg8, a1, bv);
                svmopa_za32_s8_m(2, pg8, pg8, a2, bv);
                svmopa_za32_s8_m(3, pg8, pg8, a3, bv);
            }
        } else {
            for (int kb = 0; kb < KB; kb++) {
                svint8_t bv = svld1_s8(pg8, Xp + (size_t)kb * 64);
                for (int t = 0; t < nrb; t++) {
                    svint8_t av = svld1_s8(pg8, Wp + ((size_t)(rb4 + t) * KB + kb) * 64);
                    switch (t) { case 0: svmopa_za32_s8_m(0, pg8, pg8, av, bv); break; case 1: svmopa_za32_s8_m(1, pg8, pg8, av, bv); break; case 2: svmopa_za32_s8_m(2, pg8, pg8, av, bv); break; default: svmopa_za32_s8_m(3, pg8, pg8, av, bv); break; }
                }
            }
        }
        for (int t = 0; t < nrb; t++) {
            int row0 = (rb4 + t) * 16;
            svfloat32_t swv = svld1_f32(pg32, sw + row0), bb = svld1_f32(pg32, sb + row0);
            for (int s = 0; s < 16; s++) {
                svint32_t acc;
                switch (t) { case 0: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 0, s); break; case 1: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 1, s); break; case 2: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 2, s); break; default: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 3, s); break; }
                svfloat32_t z = svadd_f32_x(pg32, svmul_f32_x(pg32, svcvt_f32_s32_x(pg32, acc), swv), bb);
                z = svmax_f32_x(pg32, z, zero);
                svint32_t qi = svcvt_s32_f32_x(pg32, svrintn_f32_x(pg32, z));
                qi = svmin_s32_x(pg32, qi, v127);
                svint16_t h16 = svqxtnb_s32(qi);
                svint8_t h8 = svqxtnb_s16(h16);
                h8 = svuzp1_s8(h8, h8); h8 = svuzp1_s8(h8, h8);
                svst1_s8(pg16, out + (size_t)s * out_stride + row0, h8);
            }
        }
    }
}

__attribute__((target("sme"))) __arm_new("za") __attribute__((noinline))
static void sme_h3_stream(const int8_t *Wp, const int8_t *Xp, int H, int Kpad, const float *sw, const float *sb, int8_t *hi_out, int8_t *lo_out, int out_stride) __arm_streaming {
    svbool_t pg8 = svptrue_b8(), pg32 = svptrue_b32(), pg16 = svptrue_pat_b8(SV_VL16);
    int R = (H + 15) / 16, KB = Kpad / 4;
    svfloat32_t zero = svdup_f32(0.0f), v64f = svdup_f32(64.0f);
    svint32_t v16256 = svdup_s32(16256), v64 = svdup_s32(64);
    for (int rb4 = 0; rb4 < R; rb4 += 4) {
        svzero_za();
        int nrb = (R - rb4 < 4) ? (R - rb4) : 4;
        if (nrb == 4) {
            const int8_t *p0 = Wp + (size_t)(rb4 + 0) * KB * 64;
            const int8_t *p1 = Wp + (size_t)(rb4 + 1) * KB * 64;
            const int8_t *p2 = Wp + (size_t)(rb4 + 2) * KB * 64;
            const int8_t *p3 = Wp + (size_t)(rb4 + 3) * KB * 64;
            const int8_t *xp = Xp;
            for (int kb = 0; kb < KB; kb++) {
                svint8_t bv = svld1_s8(pg8, xp); xp += 64;
                svint8_t a0 = svld1_s8(pg8, p0); p0 += 64;
                svint8_t a1 = svld1_s8(pg8, p1); p1 += 64;
                svint8_t a2 = svld1_s8(pg8, p2); p2 += 64;
                svint8_t a3 = svld1_s8(pg8, p3); p3 += 64;
                svmopa_za32_s8_m(0, pg8, pg8, a0, bv);
                svmopa_za32_s8_m(1, pg8, pg8, a1, bv);
                svmopa_za32_s8_m(2, pg8, pg8, a2, bv);
                svmopa_za32_s8_m(3, pg8, pg8, a3, bv);
            }
        } else {
            for (int kb = 0; kb < KB; kb++) {
                svint8_t bv = svld1_s8(pg8, Xp + (size_t)kb * 64);
                for (int t = 0; t < nrb; t++) {
                    svint8_t av = svld1_s8(pg8, Wp + ((size_t)(rb4 + t) * KB + kb) * 64);
                    switch (t) { case 0: svmopa_za32_s8_m(0, pg8, pg8, av, bv); break; case 1: svmopa_za32_s8_m(1, pg8, pg8, av, bv); break; case 2: svmopa_za32_s8_m(2, pg8, pg8, av, bv); break; default: svmopa_za32_s8_m(3, pg8, pg8, av, bv); break; }
                }
            }
        }
        for (int t = 0; t < nrb; t++) {
            int row0 = (rb4 + t) * 16;
            svfloat32_t swv = svld1_f32(pg32, sw + row0), bb = svld1_f32(pg32, sb + row0);
            for (int s = 0; s < 16; s++) {
                svint32_t acc;
                switch (t) { case 0: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 0, s); break; case 1: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 1, s); break; case 2: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 2, s); break; default: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 3, s); break; }
                svfloat32_t z = svadd_f32_x(pg32, svmul_f32_x(pg32, svcvt_f32_s32_x(pg32, acc), swv), bb);
                z = svmax_f32_x(pg32, z, zero);
                svint32_t ti = svcvt_s32_f32_x(pg32, svrintn_f32_x(pg32, svmul_f32_x(pg32, z, v64f)));
                ti = svmin_s32_x(pg32, ti, v16256);
                svint32_t hi = svasr_n_s32_x(pg32, svadd_s32_x(pg32, ti, v64), 7);
                svint32_t lo = svsub_s32_x(pg32, ti, svlsl_n_s32_x(pg32, hi, 7));
                svint16_t h16 = svqxtnb_s32(hi); svint8_t h8 = svqxtnb_s16(h16); h8 = svuzp1_s8(h8, h8); h8 = svuzp1_s8(h8, h8);
                svst1_s8(pg16, hi_out + (size_t)s * out_stride + row0, h8);
                svint16_t l16 = svqxtnb_s32(lo); svint8_t l8 = svqxtnb_s16(l16); l8 = svuzp1_s8(l8, l8); l8 = svuzp1_s8(l8, l8);
                svst1_s8(pg16, lo_out + (size_t)s * out_stride + row0, l8);
            }
        }
    }
}

__attribute__((target("sme"))) __arm_new("za") __attribute__((noinline))
static void sme_out_single_stream(const int8_t *Wp, const int8_t *Xp, int H, int Kpad, const float *sw_out, const float *b_out, float *out, int out_stride) __arm_streaming {
    svbool_t pg8 = svptrue_b8(), pg32 = svptrue_b32();
    int R = (H + 15) / 16, KB = Kpad / 4;
    for (int rb4 = 0; rb4 < R; rb4 += 4) {
        svzero_za();
        int nrb = (R - rb4 < 4) ? (R - rb4) : 4;
        if (nrb == 4) {
            const int8_t *p0 = Wp + (size_t)(rb4 + 0) * KB * 64;
            const int8_t *p1 = Wp + (size_t)(rb4 + 1) * KB * 64;
            const int8_t *p2 = Wp + (size_t)(rb4 + 2) * KB * 64;
            const int8_t *p3 = Wp + (size_t)(rb4 + 3) * KB * 64;
            const int8_t *xp = Xp;
            for (int kb = 0; kb < KB; kb++) {
                svint8_t bv = svld1_s8(pg8, xp); xp += 64;
                svint8_t a0 = svld1_s8(pg8, p0); p0 += 64;
                svint8_t a1 = svld1_s8(pg8, p1); p1 += 64;
                svint8_t a2 = svld1_s8(pg8, p2); p2 += 64;
                svint8_t a3 = svld1_s8(pg8, p3); p3 += 64;
                svmopa_za32_s8_m(0, pg8, pg8, a0, bv);
                svmopa_za32_s8_m(1, pg8, pg8, a1, bv);
                svmopa_za32_s8_m(2, pg8, pg8, a2, bv);
                svmopa_za32_s8_m(3, pg8, pg8, a3, bv);
            }
        } else {
            for (int kb = 0; kb < KB; kb++) {
                svint8_t bv = svld1_s8(pg8, Xp + (size_t)kb * 64);
                for (int t = 0; t < nrb; t++) {
                    svint8_t av = svld1_s8(pg8, Wp + ((size_t)(rb4 + t) * KB + kb) * 64);
                    switch (t) { case 0: svmopa_za32_s8_m(0, pg8, pg8, av, bv); break; case 1: svmopa_za32_s8_m(1, pg8, pg8, av, bv); break; case 2: svmopa_za32_s8_m(2, pg8, pg8, av, bv); break; default: svmopa_za32_s8_m(3, pg8, pg8, av, bv); break; }
                }
            }
        }
        for (int t = 0; t < nrb; t++) {
            int row0 = (rb4 + t) * 16;
            svfloat32_t swv = svld1_f32(pg32, sw_out + row0), bb = svld1_f32(pg32, b_out + row0);
            for (int s = 0; s < 16; s++) {
                svint32_t acc;
                switch (t) { case 0: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 0, s); break; case 1: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 1, s); break; case 2: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 2, s); break; default: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 3, s); break; }
                svfloat32_t v = svadd_f32_x(pg32, svmul_f32_x(pg32, svcvt_f32_s32_x(pg32, acc), swv), bb);
                svst1_f32(pg32, out + (size_t)s * out_stride + row0, v);
            }
        }
    }
}

__attribute__((target("sme"))) __arm_new("za") __attribute__((noinline))
static void sme_out_dual_stream(const int8_t *Wp, const int8_t *Xhi, const int8_t *Xlo, int H, int Kpad, const float *sw_out, const float *b_out, float *out, int out_stride) __arm_streaming {
    svbool_t pg8 = svptrue_b8(), pg32 = svptrue_b32();
    int R = (H + 15) / 16, KB = Kpad / 4;
    svfloat32_t v128inv = svdup_f32(1.0f / 128.0f);
    for (int rb2 = 0; rb2 < R; rb2 += 2) {
        svzero_za();
        int nrb = (R - rb2 < 2) ? (R - rb2) : 2;
        if (nrb == 2) {
            const int8_t *p0 = Wp + (size_t)(rb2 + 0) * KB * 64;
            const int8_t *p1 = Wp + (size_t)(rb2 + 1) * KB * 64;
            const int8_t *xh = Xhi, *xl = Xlo;
            for (int kb = 0; kb < KB; kb++) {
                svint8_t a0 = svld1_s8(pg8, p0); p0 += 64;
                svint8_t a1 = svld1_s8(pg8, p1); p1 += 64;
                svint8_t bh = svld1_s8(pg8, xh); xh += 64;
                svint8_t bl = svld1_s8(pg8, xl); xl += 64;
                svmopa_za32_s8_m(0, pg8, pg8, a0, bh);
                svmopa_za32_s8_m(1, pg8, pg8, a0, bl);
                svmopa_za32_s8_m(2, pg8, pg8, a1, bh);
                svmopa_za32_s8_m(3, pg8, pg8, a1, bl);
            }
        } else {
            const int8_t *p0 = Wp + (size_t)rb2 * KB * 64;
            const int8_t *xh = Xhi, *xl = Xlo;
            for (int kb = 0; kb < KB; kb++) {
                svint8_t a0 = svld1_s8(pg8, p0); p0 += 64;
                svint8_t bh = svld1_s8(pg8, xh); xh += 64;
                svint8_t bl = svld1_s8(pg8, xl); xl += 64;
                svmopa_za32_s8_m(0, pg8, pg8, a0, bh);
                svmopa_za32_s8_m(1, pg8, pg8, a0, bl);
            }
        }
        for (int t = 0; t < nrb; t++) {
            int row0 = (rb2 + t) * 16;
            svfloat32_t swv = svld1_f32(pg32, sw_out + row0), bb = svld1_f32(pg32, b_out + row0);
            svfloat32_t sw2 = svadd_f32_x(pg32, swv, swv);
            svfloat32_t sw2l = svmul_f32_x(pg32, sw2, v128inv);
            for (int s = 0; s < 16; s++) {
                svint32_t ah, al;
                if (t == 0) { ah = svread_ver_za32_s32_m(svdup_s32(0), pg32, 0, s); al = svread_ver_za32_s32_m(svdup_s32(0), pg32, 1, s); }
                else { ah = svread_ver_za32_s32_m(svdup_s32(0), pg32, 2, s); al = svread_ver_za32_s32_m(svdup_s32(0), pg32, 3, s); }
                svfloat32_t v = svadd_f32_x(pg32, svmul_f32_x(pg32, svcvt_f32_s32_x(pg32, ah), sw2), bb);
                v = svadd_f32_x(pg32, v, svmul_f32_x(pg32, svcvt_f32_s32_x(pg32, al), sw2l));
                svst1_f32(pg32, out + (size_t)s * out_stride + row0, v);
            }
        }
    }
}

__attribute__((target("sme"))) __attribute__((noinline))
static void sme_relu_call(const int8_t *Wp, const int8_t *Xp, int H, int Kpad, const float *sw, const float *sb, int8_t *out, int out_stride) { sme_relu_stream(Wp, Xp, H, Kpad, sw, sb, out, out_stride); }
__attribute__((target("sme"))) __attribute__((noinline))
static void sme_h3_call(const int8_t *Wp, const int8_t *Xp, int H, int Kpad, const float *sw, const float *sb, int8_t *hi, int8_t *lo, int out_stride) { sme_h3_stream(Wp, Xp, H, Kpad, sw, sb, hi, lo, out_stride); }
__attribute__((target("sme"))) __attribute__((noinline))
static void sme_out_call(const int8_t *Wp, const int8_t *Xp, int H, int Kpad, const float *sw, const float *b, float *out, int out_stride) { sme_out_single_stream(Wp, Xp, H, Kpad, sw, b, out, out_stride); }
__attribute__((target("sme"))) __attribute__((noinline))
static void sme_out_dual_call(const int8_t *Wp, const int8_t *Xh, const int8_t *Xl, int H, int Kpad, const float *sw, const float *b, float *out, int out_stride) { sme_out_dual_stream(Wp, Xh, Xl, H, Kpad, sw, b, out, out_stride); }

typedef struct {
    int8_t *xqp, *h1p, *h2p, *hip, *lop;
    int8_t *h1, *h2, *hi, *lo;
} SmeWork;

static void sme_work_free(SmeWork *w) {
    free(w->xqp); free(w->h1p); free(w->h2p); free(w->hip); free(w->lop);
    free(w->h1); free(w->h2); free(w->hi); free(w->lo);
    memset(w, 0, sizeof(*w));
}

static int sme_work_alloc(const Model *m, SmeWork *w) {
    uint32_t nin_pad = m->nin_pad, h1_pad = m->h1_pad, h2_pad = m->h2_pad, h3_pad = m->h3_pad;
    memset(w, 0, sizeof(*w));
    w->xqp = (int8_t *)calloc((size_t)(nin_pad / 4) * 64, 1);
    w->h1p = (int8_t *)calloc((size_t)(h1_pad / 4) * 64, 1);
    w->h2p = (int8_t *)calloc((size_t)(h2_pad / 4) * 64, 1);
    w->h1 = (int8_t *)calloc((size_t)16 * h1_pad, 1);
    w->h2 = (int8_t *)calloc((size_t)16 * h2_pad, 1);
    if (h3_pad) {
        w->hip = (int8_t *)calloc((size_t)(h3_pad / 4) * 64, 1);
        w->lop = (int8_t *)calloc((size_t)(h3_pad / 4) * 64, 1);
        w->hi = (int8_t *)calloc((size_t)16 * h3_pad, 1);
        w->lo = (int8_t *)calloc((size_t)16 * h3_pad, 1);
    }
    if (!w->xqp || !w->h1p || !w->h2p || !w->h1 || !w->h2 || (h3_pad && (!w->hip || !w->lop || !w->hi || !w->lo))) { sme_work_free(w); return -1; }
    return 0;
}

static void sme_mlp16(const Model *m, SmeWork *w, const int8_t *xq16, int xq_stride, float *logits16, int logit_stride) {
    sme_pack_x16(xq16, xq_stride, (int)m->nin_pad, w->xqp);
    sme_relu_call(m->W1p, w->xqp, (int)m->h1, (int)m->nin_pad, m->sw1, m->sb1, w->h1, (int)m->h1_pad);
    sme_pack_x16(w->h1, (int)m->h1_pad, (int)m->h1_pad, w->h1p);
    sme_relu_call(m->W2p, w->h1p, (int)m->h2, (int)m->h1_pad, m->sw2, m->sb2, w->h2, (int)m->h2_pad);
    if (m->h3 > 0) {
        sme_pack_x16(w->h2, (int)m->h2_pad, (int)m->h2_pad, w->h2p);
        sme_h3_call(m->W3p, w->h2p, (int)m->h3, (int)m->h2_pad, m->sw3, m->sb3, w->hi, w->lo, (int)m->h3_pad);
        sme_pack_x16(w->hi, (int)m->h3_pad, (int)m->h3_pad, w->hip);
        sme_pack_x16(w->lo, (int)m->h3_pad, (int)m->h3_pad, w->lop);
        sme_out_dual_call(m->Wop, w->hip, w->lop, (int)m->nsym, (int)m->h3_pad, m->sw_out, m->b_out, logits16, logit_stride);
    } else {
        sme_pack_x16(w->h2, (int)m->h2_pad, (int)m->h2_pad, w->h2p);
        sme_out_call(m->Wop, w->h2p, (int)m->nsym, (int)m->h2_pad, m->sw_out, m->b_out, logits16, logit_stride);
    }
}
#endif
#endif
