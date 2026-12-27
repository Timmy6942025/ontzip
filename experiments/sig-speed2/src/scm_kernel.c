// SCM3/SCM2 decode kernels (C/NEON) for experiments/sig-speed2.
// Mirrors src/signal/scm3.blood decode_group4 / decode_scalar_range bit-exactly.
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <arm_neon.h>
#include <stdio.h>

typedef struct {
    int16_t x0;
    uint32_t state;
    uint32_t stream_len;
    uint32_t extra_len;
    uint64_t rans_off;
    uint64_t extra_off;
    uint64_t out_off;
    uint32_t n;
    uint32_t read_idx;
} ScmChunk;

typedef struct {
    int16_t first;
    uint8_t sq;
    int16_t mean;
    uint16_t stdq;
} ScmParams;

typedef struct {
    uint64_t pbp;
    uint64_t at;
    uint64_t rem;
    uint32_t st;
    uint32_t age;
    int32_t level;
    int32_t prev;
    int32_t prev_ri;
    int32_t pad;
} ScmLaneState;

typedef struct {
    int32_t T, ramp, inv_ramp, km, k0m, ar1, rst, inv_std, sq, mean, s2c;
    uint64_t rans_end, eend, out_off, n;
} LaneCfg;

static const int32_t CFG_TM[16] = {352, 352, 352, 288, 320, 384, 416, 352, 352, 352, 352, 352, 352, 352, 352, 320};
static const int32_t CFG_RM[16] = {256, 256, 256, 256, 256, 256, 256, 224, 288, 256, 256, 256, 256, 256, 256, 256};
static const int32_t CFG_BETA[16] = {2, 2, 2, 2, 2, 2, 2, 2, 2, 0, 4, 2, 2, 2, 2, 2};
static const int32_t CFG_RST[16] = {32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 24, 48, 32, 32, 32};
static const int32_t CFG_K0M[16] = {232, 232, 232, 232, 232, 232, 232, 232, 232, 232, 232, 232, 232, 200, 264, 232};
static const int32_t CFG_AR1[16] = {0, 16, 32, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 16};
static const int32_t GLO[64] = {35716, 27935, 25193, 24134, 23715, 23552, 23493, 23477, 23478, 23486, 23497, 23509, 23521, 23534, 23546, 23558, 23570, 23582, 23594, 23606, 23617, 23628, 23640, 23651, 23662, 23672, 23683, 23693, 23703, 23714, 23723, 23733, 23743, 23752, 23761, 23770, 23779, 23788, 23796, 23804, 23812, 23820, 23828, 23836, 23843, 23850, 23857, 23864, 23871, 23877, 23884, 23890, 23896, 23902, 23908, 23913, 23919, 23924, 23929, 23934, 23939, 23944, 23948, 23953};
static const uint8_t GLO_LO[64] = {132, 31, 105, 70, 163, 0, 197, 181, 182, 190, 201, 213, 225, 238, 250, 6, 18, 30, 42, 54, 65, 76, 88, 99, 110, 120, 131, 141, 151, 162, 171, 181, 191, 200, 209, 218, 227, 236, 244, 252, 4, 12, 20, 28, 35, 42, 49, 56, 63, 69, 76, 82, 88, 94, 100, 105, 111, 116, 121, 126, 131, 136, 140, 145};
static const uint8_t GLO_HI[64] = {139, 109, 98, 94, 92, 92, 91, 91, 91, 91, 91, 91, 91, 91, 91, 92, 92, 92, 92, 92, 92, 92, 92, 92, 92, 92, 92, 92, 92, 92, 92, 92, 92, 92, 92, 92, 92, 92, 92, 92, 93, 93, 93, 93, 93, 93, 93, 93, 93, 93, 93, 93, 93, 93, 93, 93, 93, 93, 93, 93, 93, 93, 93, 93};
static const uint32_t SCM_MASK[64] = {0u, 1u, 3u, 7u, 15u, 31u, 63u, 127u, 255u, 511u, 1023u, 2047u, 4095u, 8191u, 16383u, 32767u, 65535u, 131071u, 262143u, 524287u, 1048575u, 2097151u, 4194303u, 8388607u, 16777215u, 33554431u, 67108863u, 134217727u, 268435455u, 536870911u, 1073741823u, 2147483647u, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
static const uint8_t LV_TAB[64] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5};

static inline void store16(uint8_t *p, int32_t x) {
    uint16_t u = (uint16_t)x;
    memcpy(p, &u, 2);
}

static inline uint64_t load64(const uint8_t *p) {
    uint64_t w;
    memcpy(&w, p, 8);
    return w;
}

static inline uint32_t load16(const uint8_t *p) {
    uint16_t w;
    memcpy(&w, p, 2);
    return w;
}
static inline int32x4_t vcmp_ge(int32x4_t a, int32x4_t b) {
    return vreinterpretq_s32_u32(vcgeq_s32(a, b));
}
static inline int32x4_t v4i(int32_t a, int32_t b, int32_t c, int32_t d) {
    int32_t arr[4] = {a, b, c, d};
    return vld1q_s32(arr);
}

static inline void lane_cfg(const ScmChunk *ch, const ScmParams *params, const uint8_t *cfgs, LaneCfg *cf) {
    uint32_t r = ch->read_idx;
    const ScmParams *pr = &params[r];
    uint32_t cfg = cfgs[r];
    int32_t sq = pr->sq;
    int32_t tm = CFG_TM[cfg], rm = CFG_RM[cfg], beta = CFG_BETA[cfg];
    int32_t t0 = (sq * 99 + 80) / 160;
    cf->T = (t0 * tm + 128) >> 8;
    int32_t r0 = (sq * 3 + 5) / 10;
    int32_t r1 = (r0 * rm + 128) >> 8;
    int32_t ramp = r1 < 1 ? 1 : r1;
    cf->ramp = ramp;
    cf->inv_ramp = 32768 / ramp;
    int32_t km0 = 256 + beta * (sq - 48);
    cf->km = km0 < 128 ? 128 : (km0 > 512 ? 512 : km0);
    cf->k0m = CFG_K0M[cfg];
    cf->ar1 = CFG_AR1[cfg];
    cf->rst = CFG_RST[cfg];
    cf->inv_std = 1048576 / (int32_t)pr->stdq;
    cf->sq = sq;
    cf->mean = pr->mean;
    cf->s2c = sq < 54 ? 0 : 1;
    cf->rans_end = ch->rans_off + ch->stream_len;
    cf->eend = ch->extra_off + ch->extra_len;
    cf->out_off = ch->out_off;
    cf->n = ch->n;
}

static inline void build_k0b(int32_t *tab, int32_t km, int32_t k0m) {
    for (int a = 0; a < 64; a++) {
        int32_t g = GLO[a];
        int32_t k0 = (int32_t)(((int64_t)g * km) >> 8);
        tab[a] = (int32_t)(((int64_t)k0 * k0m) >> 8);
    }
}

static inline uint32_t ctx_mode_scalar(uint32_t mode, uint32_t ag, int32_t dc0, uint32_t ap, uint32_t pv, uint32_t s2c) {
    uint32_t lvb = LV_TAB[(dc0 + 32) & 63];
    uint32_t a9 = ag < 1 ? 0 : ag < 2 ? 1 : ag < 3 ? 2 : ag < 4 ? 3 : ag < 8 ? 4 : ag < 16 ? 5 : ag < 32 ? 6 : ag < 64 ? 7 : 8;
    uint32_t a5 = a9 < 4 ? a9 : 4;
    uint32_t pab5 = ap < 6 ? 0 : ap < 12 ? 1 : ap < 24 ? 2 : ap < 48 ? 3 : 4;
    uint32_t pab3 = ap < 8 ? 0 : ap < 24 ? 1 : 2;
    uint32_t lvb4 = lvb < 2 ? 0 : lvb < 4 ? 1 : lvb < 5 ? 2 : 3;
    if (mode == 0) return ((((a9 * 6 + lvb) * 5 + pab5) * 2 + pv) * 2 + s2c);
    if (mode == 1) return ((((a5 * 6 + lvb) * 3 + pab3) * 2 + pv) * 2 + s2c);
    if (mode == 2) return ((((a5 * 4 + lvb4) * 3 + pab3) * 2 + pv) * 2 + s2c);
    if (mode == 3) return ((((a5 * 4 + lvb4) * 3 + pab3) * 2 + pv));
    if (mode == 4) return ((((a9 * 6 + lvb) * 5 + pab5) * 2 + pv));
    return ((((a5 * 6 + lvb) * 5 + pab5) * 2 + pv) * 2 + s2c);
}

// Scalar range decoder for one chunk from start_i to n-1.
static int scm3_scalar_range(const uint8_t *restrict comp, uint64_t comp_len,
                             const uint64_t *restrict fc, const uint8_t *restrict clut, const uint8_t *restrict nxt,
                             const LaneCfg *cf, uint32_t ctx_mode,
                             uint32_t st, uint64_t p, uint64_t bp, int32_t level, int32_t prev, uint32_t age, int32_t prev_ri,
                             uint64_t start_i, uint8_t *restrict dst, uint64_t dst_len) {
    uint64_t n = cf->n;
    if (start_i >= n) return 0;
    int32_t k0b_tab[64];
    build_k0b(k0b_tab, cf->km, cf->k0m);
    if (comp_len < 8) return 1;
    uint64_t clen8 = comp_len - 8;
    uint64_t out_off = cf->out_off;
    uint64_t rans_end = cf->rans_end;
    uint64_t eend = cf->eend;
    int32_t T = cf->T, ramp = cf->ramp, inv_ramp = cf->inv_ramp, inv_std = cf->inv_std, mean = cf->mean;
    int32_t ar1 = cf->ar1, rst = cf->rst;
    uint32_t s2c = (uint32_t)cf->s2c;
    for (uint64_t i = start_i; i < n; i++) {
        int64_t d = (int64_t)((level >> 8) - mean);
        int64_t dn = (d * (int64_t)inv_std) >> 16;
        int32_t dc0 = dn < -32 ? -32 : (dn > 31 ? 31 : (int32_t)dn);
        uint32_t ag = age < 64 ? age : 64;
        int32_t a = prev < 0 ? -prev : prev;
        uint32_t ap = a < 63 ? (uint32_t)a : 63;
        uint32_t pv = prev < 0 ? 1 : 0;
        uint32_t ctx = ctx_mode_scalar(ctx_mode, ag, dc0, ap, pv, s2c);
        uint32_t slot = st & 8191;
        uint32_t sym = clut[ctx * 2048 + (slot >> 2)];
        uint64_t idx = ctx * 144 + sym;
        uint64_t v = fc[idx];
        uint32_t f = (uint32_t)(v & 65535);
        uint32_t c = (uint32_t)((v >> 16) & 65535);
        uint32_t guard = 0;
        while (slot >= c + f) {
            sym = nxt[idx];
            if (sym >= 144) return 12;
            idx = ctx * 144 + sym;
            v = fc[idx];
            f = (uint32_t)(v & 65535);
            c = (uint32_t)((v >> 16) & 65535);
            guard++;
            if (guard > 144) return 1;
        }
        if (f == 0) return 1;
        st = f * (st >> 13) + slot - c;
        if (st < 8388608u) {
            if (p >= rans_end) return 1;
            st = (st << 8) | comp[p];
            p++;
            if (st < 8388608u) {
                if (p >= rans_end) return 1;
                st = (st << 8) | comp[p];
                p++;
            }
        }
        uint32_t eb = (uint32_t)((v >> 32) & 255);
        uint32_t ev = 0;
        if (eb > 0) {
            if (eb > 32) return 1;
            uint64_t by = bp >> 3;
            uint32_t sh = (uint32_t)(bp & 7);
            if (by > clen8) return 1;
            uint64_t w = load64(comp + by);
            ev = (uint32_t)((w >> sh) & ((1ULL << eb) - 1));
            bp += eb;
        }
        int32_t base = (int32_t)(v >> 48);
        int32_t ris = base + (int32_t)ev;
        int32_t ri0 = ((v >> 40) & 1) ? -ris : ris;
        int32_t ri = ar1 != 0 ? ri0 + ((prev_ri * ar1) >> 8) : ri0;
        int32_t q = level >> 8;
        int32_t fr = level & 255;
        int32_t x = q + (fr > 128 ? 1 : 0) + ri;
        if (out_off + i * 2 + 2 > dst_len) return 1;
        store16(dst + out_off + i * 2, x);
        int32_t aa = ri < 0 ? -ri : ri;
        int32_t t_lo = T - ramp;
        int32_t t_hi = T + ramp;
        int32_t w0 = (int32_t)(((int64_t)(aa - t_lo) * inv_ramp) >> 8);
        int32_t w1 = aa <= t_lo ? 0 : w0;
        int32_t w = aa >= t_hi ? 256 : w1;
        uint32_t ag2 = age < 63 ? age : 63;
        int32_t k0b = k0b_tab[ag2];
        int32_t lvl_u = level + (int32_t)(((int64_t)ri * k0b) >> 8);
        int32_t level2 = lvl_u + (int32_t)(((int64_t)w * (((int64_t)x << 8) - lvl_u)) >> 8);
        level = level2;
        prev = ri;
        prev_ri = ri;
        age = w > rst ? 0 : age + 1;
    }
    if (p > rans_end + 2) return 1;
    if (bp > eend * 8) return 1;
    return 0;
}

// Build merged table: merged[ctx*1024 + b] = fc[ctx*144 + clut[ctx*2048 + 2*b]] with sym packed
// into bits 38 (high bit) and 41..47 (low 7 bits).
void scm_build_merged_b(uint64_t *restrict merged, size_t merged_len, const uint64_t *restrict fc, size_t fc_len, const uint8_t *restrict clut, size_t clut_len, uint64_t nctx, uint32_t bshift) {
    (void)merged_len; (void)fc_len; (void)clut_len;
    uint64_t nb = 8192u >> bshift;
    uint64_t cshift = bshift - 2;
    for (uint64_t ctx = 0; ctx < nctx; ctx++) {
        const uint8_t *cl = clut + ctx * 2048;
        const uint64_t *fcp = fc + ctx * 144;
        uint64_t *mp = merged + ctx * nb;
        for (uint64_t b = 0; b < nb; b++) {
            uint32_t sym = cl[b << cshift];
            uint64_t v = fcp[sym];
            v |= ((uint64_t)(sym & 0x7f) << 41) | ((uint64_t)(sym >> 7) << 38);
            mp[b] = v;
        }
    }
}
void scm_build_merged(uint64_t *restrict merged, size_t merged_len, const uint64_t *restrict fc, size_t fc_len, const uint8_t *restrict clut, size_t clut_len, uint64_t nctx) {
    scm_build_merged_b(merged, merged_len, fc, fc_len, clut, clut_len, nctx, 3);
}
void scm_build_packed(uint8_t *restrict packed, size_t packed_len, const uint64_t *restrict fc, size_t fc_len, const uint8_t *restrict clut, size_t clut_len, uint64_t nctx, uint32_t bshift) {
    (void)packed_len; (void)fc_len; (void)clut_len;
    uint64_t nb = 8192u >> bshift;
    uint64_t cshift = bshift - 2;
    for (uint64_t ctx = 0; ctx < nctx; ctx++) {
        const uint8_t *cl = clut + ctx * 2048;
        const uint64_t *fcp = fc + ctx * 144;
        uint8_t *mp = packed + ctx * nb * 6;
        for (uint64_t b = 0; b < nb; b++) {
            uint32_t sym = cl[b << cshift];
            uint64_t v = fcp[sym];
            uint32_t f = (uint32_t)(v & 0xffff);
            uint32_t c = (uint32_t)((v >> 16) & 0xffff);
            uint32_t eb = (uint32_t)((v >> 32) & 63);
            uint32_t neg = (uint32_t)((v >> 40) & 1);
            uint32_t base = (uint32_t)((v >> 48) & 0xfff);
            uint64_t e = (uint64_t)(f - 1) | ((uint64_t)c << 13) | ((uint64_t)eb << 26) | ((uint64_t)base << 32) | ((uint64_t)neg << 44);
            memcpy(mp + b * 6, &e, 6);
        }
    }
}

typedef struct { uint64_t v; uint32_t f, c; } FcV;
__attribute__((noinline, preserve_all))
static int slow_walk(FcV *x, uint32_t ctx, uint32_t slot, uint32_t sym, const uint64_t *restrict fc, const uint8_t *restrict nxt) {
    uint64_t v = x->v; uint32_t f = x->f, c = x->c;
    if (slot < c || f == 0) return 1;
    uint32_t guard = 0;
    while (slot >= c + f) {
        sym = nxt[(uint64_t)ctx * 144 + sym];
        if (sym >= 144) return 1;
        uint64_t vv = fc[(uint64_t)ctx * 144 + sym];
        v = vv; f = (uint32_t)(vv & 65535); c = (uint32_t)((vv >> 16) & 65535);
        if (f == 0) return 1;
        if (++guard > 144) return 1;
    }
    x->v = v; x->f = f; x->c = c;
    return 0;
}

#define LANE_LOOKUP(MERGED, BSHIFT, CTX, SLOT, V, F, C, SYM) \
    uint64_t V; uint32_t F, C, SYM; \
    if (MERGED) { \
        V = merged[(CTX) * (8192 >> BSHIFT) + ((SLOT) >> BSHIFT)]; \
        SYM = (uint32_t)(((V) >> 41) & 0x7f) | (uint32_t)(((V) >> 31) & 0x80); \
    } else { \
        SYM = clut[(CTX) * 2048 + ((SLOT) >> 2)]; \
        V = fc[(uint64_t)(CTX) * 144 + SYM]; \
    } \
    F = (uint32_t)(V & 65535); C = (uint32_t)((V >> 16) & 65535); \
    if (__builtin_expect((SLOT) - C >= F, 0)) { \
        FcV x_; x_.v = V; x_.f = F; x_.c = C; \
        if (slow_walk(&x_, (CTX), (SLOT), SYM, fc, nxt)) return 11; \
        V = x_.v; F = x_.f; C = x_.c; \
    }

#define DEFINE_G4(NAME, MODE, MERGED, BSHIFT, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4) \
static int NAME(const uint8_t *restrict comp, uint64_t comp_len, \
                const uint64_t *restrict fc, const uint8_t *restrict clut, const uint8_t *restrict nxt, \
                const uint64_t *restrict merged, \
                const ScmChunk *restrict chunks, const ScmParams *restrict params, const uint8_t *restrict cfgs, \
                uint8_t *restrict dst, uint64_t dst_len, \
                uint32_t ci0, uint32_t ci1, uint32_t ci2, uint32_t ci3, uint32_t nctx) { \
    const ScmChunk *ch0 = &chunks[ci0], *ch1 = &chunks[ci1], *ch2 = &chunks[ci2], *ch3 = &chunks[ci3]; \
    LaneCfg cf0, cf1, cf2, cf3; \
    lane_cfg(ch0, params, cfgs, &cf0); \
    lane_cfg(ch1, params, cfgs, &cf1); \
    lane_cfg(ch2, params, cfgs, &cf2); \
    lane_cfg(ch3, params, cfgs, &cf3); \
    if (ch0->out_off + 2 > dst_len || ch1->out_off + 2 > dst_len || ch2->out_off + 2 > dst_len || ch3->out_off + 2 > dst_len) return 1; \
    store16(dst + ch0->out_off, ch0->x0); \
    store16(dst + ch1->out_off, ch1->x0); \
    store16(dst + ch2->out_off, ch2->x0); \
    store16(dst + ch3->out_off, ch3->x0); \
    uint64_t n0 = cf0.n, n1 = cf1.n, n2 = cf2.n, n3 = cf3.n; \
    uint64_t m = n0; if (n1 < m) m = n1; if (n2 < m) m = n2; if (n3 < m) m = n3; \
    if (m > 1) { \
        uint32_t st0 = ch0->state, st1 = ch1->state, st2 = ch2->state, st3 = ch3->state; \
        uint64_t pbp0 = ((ch0->extra_off * 8) << 32) | (uint32_t)ch0->rans_off; \
        uint64_t pbp1 = ((ch1->extra_off * 8) << 32) | (uint32_t)ch1->rans_off; \
        uint64_t pbp2 = ((ch2->extra_off * 8) << 32) | (uint32_t)ch2->rans_off; \
        uint64_t pbp3 = ((ch3->extra_off * 8) << 32) | (uint32_t)ch3->rans_off; \
        uint64_t at0 = cf0.out_off + 2, at1 = cf1.out_off + 2, at2 = cf2.out_off + 2, at3 = cf3.out_off + 2; \
        if (comp_len < 8 || comp_len > 0x7FFFFFFFu) return 1; \
        uint64_t clen2 = comp_len - 2, clen8 = comp_len - 8; \
        const int32x4_t T_v = v4i(cf0.T, cf1.T, cf2.T, cf3.T); \
        const int32x4_t ramp_v = v4i(cf0.ramp, cf1.ramp, cf2.ramp, cf3.ramp); \
        const int32x4_t inv_ramp_v = v4i(cf0.inv_ramp, cf1.inv_ramp, cf2.inv_ramp, cf3.inv_ramp); \
        const int32x4_t ar1_v = v4i(cf0.ar1, cf1.ar1, cf2.ar1, cf3.ar1); \
        const int32x4_t rst_v = v4i(cf0.rst, cf1.rst, cf2.rst, cf3.rst); \
        const int32x4_t inv_std_v = v4i(cf0.inv_std, cf1.inv_std, cf2.inv_std, cf3.inv_std); \
        const int32x4_t mean_v = v4i(cf0.mean, cf1.mean, cf2.mean, cf3.mean); \
        const int32x4_t s2c_v = v4i(cf0.s2c, cf1.s2c, cf2.s2c, cf3.s2c); \
        const int32x4_t t_lo_v = vsubq_s32(T_v, ramp_v); \
        const int32x4_t t_hi_v = vaddq_s32(T_v, ramp_v); \
        const int32x4_t lvb_t1 = vdupq_n_s32(LVB_T1); \
        const int32x4_t lvb_t2 = vdupq_n_s32(LVB_T2); \
        const int32x4_t lvb_t3 = vdupq_n_s32(LVB_T3); \
        const int32x4_t lvb_t4 = vdupq_n_s32(LVB_T4); \
        const int32x4_t lvb_t5 = vdupq_n_s32(LVB_T5); \
        const int32x4_t pab_t1 = vdupq_n_s32(PAB_T1); \
        const int32x4_t pab_t2 = vdupq_n_s32(PAB_T2); \
        const int32x4_t pab_t3 = vdupq_n_s32(PAB_T3); \
        const int32x4_t pab_t4 = vdupq_n_s32(PAB_T4); \
        const int32x4_t agb_max_v = vdupq_n_s32(AGB_MAX); \
        const int32x4_t agb_m_v = vdupq_n_s32(AGB_M); \
        const int32x4_t lvb_m_v = vdupq_n_s32(LVB_M); \
        const int32x4_t pab_m_v = vdupq_n_s32(PAB_M); \
        const int32x4_t pv_m_v = vdupq_n_s32(PV_M); \
        const int32x4_t s2_m_v = vdupq_n_s32(S2_M); \
        const int32x4_t zero_v = vdupq_n_s32(0); \
        const int32x4_t c127_v = vdupq_n_s32(127); \
        const int32x4_t c255_v = vdupq_n_s32(255); \
        const int32x4_t c256_v = vdupq_n_s32(256); \
        const int32x4_t c63_v = vdupq_n_s32(63); \
        const int32x4_t c8_v = vdupq_n_s32(8); \
        const int32x4_t c4_v = vdupq_n_s32(4); \
        const int32x4_t c1_v = vdupq_n_s32(1); \
        int32x4_t level_v = v4i(ch0->x0 << 8, ch1->x0 << 8, ch2->x0 << 8, ch3->x0 << 8); \
        int32x4_t prev_v = zero_v; \
        int32x4_t age_v = zero_v; \
        int32x4_t agb_v = zero_v; \
        int32x4_t thr_v = c1_v; \
        int32x4_t prev_ri_v = zero_v; \
        int32x4_t ctx_base_v = vmulq_s32(s2c_v, s2_m_v); \
        int32_t k0b_tab[256]; \
        build_k0b(k0b_tab, cf0.km, cf0.k0m); \
        build_k0b(k0b_tab + 64, cf1.km, cf1.k0m); \
        build_k0b(k0b_tab + 128, cf2.km, cf2.k0m); \
        build_k0b(k0b_tab + 192, cf3.km, cf3.k0m); \
        uint64_t i = 1; \
        while (i < m) { \
            uint32_t p0 = (uint32_t)pbp0, p1 = (uint32_t)pbp1, p2 = (uint32_t)pbp2, p3 = (uint32_t)pbp3; \
            uint64_t by0 = pbp0 >> 35, by1 = pbp1 >> 35, by2 = pbp2 >> 35, by3 = pbp3 >> 35; \
            if (p0 > clen2 || p1 > clen2 || p2 > clen2 || p3 > clen2 || by0 > clen8 || by1 > clen8 || by2 > clen8 || by3 > clen8) return 16; \
            uint64_t safe = m - i; \
            uint64_t lim; \
            lim = ((clen2 - p0) >> 1) + 1; if (lim < safe) safe = lim; \
            lim = ((clen2 - p1) >> 1) + 1; if (lim < safe) safe = lim; \
            lim = ((clen2 - p2) >> 1) + 1; if (lim < safe) safe = lim; \
            lim = ((clen2 - p3) >> 1) + 1; if (lim < safe) safe = lim; \
            lim = ((clen8 - by0) >> 3) + 1; if (lim < safe) safe = lim; \
            lim = ((clen8 - by1) >> 3) + 1; if (lim < safe) safe = lim; \
            lim = ((clen8 - by2) >> 3) + 1; if (lim < safe) safe = lim; \
            lim = ((clen8 - by3) >> 3) + 1; if (lim < safe) safe = lim; \
            uint64_t i_end = i + safe; \
            while (i < i_end) { \
                int32x4_t d_v = vsubq_s32(vshrq_n_s32(level_v, 8), mean_v); \
                int32x4_t dn = vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(d_v), vget_low_s32(inv_std_v)), 16), \
                                            vshrn_n_s64(vmull_s32(vget_high_s32(d_v), vget_high_s32(inv_std_v)), 16)); \
                int32x4_t lvb5 = zero_v; \
                if (LVB_T1 != 2147483647) lvb5 = vsubq_s32(lvb5, vcmp_ge(dn, lvb_t1)); \
                if (LVB_T2 != 2147483647) lvb5 = vsubq_s32(lvb5, vcmp_ge(dn, lvb_t2)); \
                if (LVB_T3 != 2147483647) lvb5 = vsubq_s32(lvb5, vcmp_ge(dn, lvb_t3)); \
                if (LVB_T4 != 2147483647) lvb5 = vsubq_s32(lvb5, vcmp_ge(dn, lvb_t4)); \
                if (LVB_T5 != 2147483647) lvb5 = vsubq_s32(lvb5, vcmp_ge(dn, lvb_t5)); \
                int32x4_t ctx_v = vmlaq_s32(ctx_base_v, lvb5, lvb_m_v); \
                int32_t ctx0 = vgetq_lane_s32(ctx_v, 0); \
                int32_t ctx1 = vgetq_lane_s32(ctx_v, 1); \
                int32_t ctx2 = vgetq_lane_s32(ctx_v, 2); \
                int32_t ctx3 = vgetq_lane_s32(ctx_v, 3); \
                uint32_t slot0 = st0 & 8191; \
                LANE_LOOKUP(MERGED, BSHIFT, ctx0, slot0, v0, f0, c0, sym0) \
                uint32_t stv0 = f0 * (st0 >> 13) + slot0 - c0; \
                uint32_t wb0 = load16(comp + (uint32_t)pbp0); \
                uint32_t st1_0 = (stv0 << 8) | (wb0 & 0xff); \
                uint32_t st2_0 = (st1_0 << 8) | (wb0 >> 8); \
                uint32_t st12_0 = stv0 < 32768u ? st2_0 : st1_0; \
                st0 = stv0 < 8388608u ? st12_0 : stv0; \
                uint32_t eb0 = (uint32_t)((v0 >> 32) & 63); \
                uint64_t w0 = load64(comp + (pbp0 >> 35)); \
                uint32_t ev0 = (uint32_t)((w0 >> ((pbp0 >> 32) & 7)) & ((1ULL << eb0) - 1)); \
                pbp0 += (uint64_t)((stv0 < 8388608u) + (stv0 < 32768u)) + ((uint64_t)eb0 << 32); \
                int32_t ris0 = (int32_t)(v0 >> 48) + (int32_t)ev0; \
                int32_t ri0_0 = ((v0 >> 40) & 1) ? -ris0 : ris0; \
                uint32_t slot1 = st1 & 8191; \
                LANE_LOOKUP(MERGED, BSHIFT, ctx1, slot1, v1, f1, c1, sym1) \
                uint32_t stv1 = f1 * (st1 >> 13) + slot1 - c1; \
                uint32_t wb1 = load16(comp + (uint32_t)pbp1); \
                uint32_t st1_1 = (stv1 << 8) | (wb1 & 0xff); \
                uint32_t st2_1 = (st1_1 << 8) | (wb1 >> 8); \
                uint32_t st12_1 = stv1 < 32768u ? st2_1 : st1_1; \
                st1 = stv1 < 8388608u ? st12_1 : stv1; \
                uint32_t eb1 = (uint32_t)((v1 >> 32) & 63); \
                uint64_t w1 = load64(comp + (pbp1 >> 35)); \
                uint32_t ev1 = (uint32_t)((w1 >> ((pbp1 >> 32) & 7)) & ((1ULL << eb1) - 1)); \
                pbp1 += (uint64_t)((stv1 < 8388608u) + (stv1 < 32768u)) + ((uint64_t)eb1 << 32); \
                int32_t ris1 = (int32_t)(v1 >> 48) + (int32_t)ev1; \
                int32_t ri0_1 = ((v1 >> 40) & 1) ? -ris1 : ris1; \
                uint32_t slot2 = st2 & 8191; \
                LANE_LOOKUP(MERGED, BSHIFT, ctx2, slot2, v2, f2, c2, sym2) \
                uint32_t stv2 = f2 * (st2 >> 13) + slot2 - c2; \
                uint32_t wb2 = load16(comp + (uint32_t)pbp2); \
                uint32_t st1_2 = (stv2 << 8) | (wb2 & 0xff); \
                uint32_t st2_2 = (st1_2 << 8) | (wb2 >> 8); \
                uint32_t st12_2 = stv2 < 32768u ? st2_2 : st1_2; \
                st2 = stv2 < 8388608u ? st12_2 : stv2; \
                uint32_t eb2 = (uint32_t)((v2 >> 32) & 63); \
                uint64_t w2 = load64(comp + (pbp2 >> 35)); \
                uint32_t ev2 = (uint32_t)((w2 >> ((pbp2 >> 32) & 7)) & ((1ULL << eb2) - 1)); \
                pbp2 += (uint64_t)((stv2 < 8388608u) + (stv2 < 32768u)) + ((uint64_t)eb2 << 32); \
                int32_t ris2 = (int32_t)(v2 >> 48) + (int32_t)ev2; \
                int32_t ri0_2 = ((v2 >> 40) & 1) ? -ris2 : ris2; \
                uint32_t slot3 = st3 & 8191; \
                LANE_LOOKUP(MERGED, BSHIFT, ctx3, slot3, v3, f3, c3, sym3) \
                uint32_t stv3 = f3 * (st3 >> 13) + slot3 - c3; \
                uint32_t wb3 = load16(comp + (uint32_t)pbp3); \
                uint32_t st1_3 = (stv3 << 8) | (wb3 & 0xff); \
                uint32_t st2_3 = (st1_3 << 8) | (wb3 >> 8); \
                uint32_t st12_3 = stv3 < 32768u ? st2_3 : st1_3; \
                st3 = stv3 < 8388608u ? st12_3 : stv3; \
                uint32_t eb3 = (uint32_t)((v3 >> 32) & 63); \
                uint64_t w3 = load64(comp + (pbp3 >> 35)); \
                uint32_t ev3 = (uint32_t)((w3 >> ((pbp3 >> 32) & 7)) & ((1ULL << eb3) - 1)); \
                pbp3 += (uint64_t)((stv3 < 8388608u) + (stv3 < 32768u)) + ((uint64_t)eb3 << 32); \
                int32_t ris3 = (int32_t)(v3 >> 48) + (int32_t)ev3; \
                int32_t ri0_3 = ((v3 >> 40) & 1) ? -ris3 : ris3; \
                int32x4_t ri0_v = vsetq_lane_s32(ri0_0, vsetq_lane_s32(ri0_1, vsetq_lane_s32(ri0_2, vsetq_lane_s32(ri0_3, zero_v, 3), 2), 1), 0); \
                int32x4_t ri_v = vaddq_s32(ri0_v, vshrq_n_s32(vmulq_s32(prev_ri_v, ar1_v), 8)); \
                int32x4_t round_v = vshrq_n_s32(vaddq_s32(level_v, c127_v), 8); \
                int32x4_t x_v = vaddq_s32(round_v, ri_v); \
                store16(dst + at0, vgetq_lane_s32(x_v, 0)); \
                store16(dst + at1, vgetq_lane_s32(x_v, 1)); \
                store16(dst + at2, vgetq_lane_s32(x_v, 2)); \
                store16(dst + at3, vgetq_lane_s32(x_v, 3)); \
                at0 += 2; at1 += 2; at2 += 2; at3 += 2; \
                int32x4_t a_v = vabsq_s32(ri_v); \
                int32x4_t w0_v = vshrq_n_s32(vmulq_s32(vsubq_s32(a_v, t_lo_v), inv_ramp_v), 8); \
                int32x4_t w_v = vbslq_s32(vreinterpretq_u32_s32(vcgeq_s32(a_v, t_hi_v)), c256_v, vmaxq_s32(w0_v, zero_v)); \
                int32x4_t agc = vminq_s32(age_v, c63_v); \
                int32x4_t k0b_v = v4i(k0b_tab[vgetq_lane_s32(agc, 0) & 63], k0b_tab[64 + (vgetq_lane_s32(agc, 1) & 63)], k0b_tab[128 + (vgetq_lane_s32(agc, 2) & 63)], k0b_tab[192 + (vgetq_lane_s32(agc, 3) & 63)]); \
                int32x4_t lvl_u = vaddq_s32(level_v, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(ri_v), vget_low_s32(k0b_v)), 8), vshrn_n_s64(vmull_high_s32(ri_v, k0b_v), 8))); \
                int32x4_t diff = vsubq_s32(vshlq_n_s32(x_v, 8), lvl_u); \
                int32x4_t level_new = vaddq_s32(lvl_u, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(w_v), vget_low_s32(diff)), 8), vshrn_n_s64(vmull_high_s32(w_v, diff), 8))); \
                uint32x4_t reset = vcgtq_s32(w_v, rst_v); \
                int32x4_t age_new = vbslq_s32(reset, zero_v, vaddq_s32(age_v, c1_v)); \
                uint32x4_t hit = vcgeq_s32(age_new, thr_v); \
                int32x4_t agb_inc = vminq_s32(vbslq_s32(hit, vaddq_s32(agb_v, c1_v), agb_v), c8_v); \
                int32x4_t thr_next = vbslq_s32(vcltq_s32(thr_v, c4_v), vaddq_s32(thr_v, c1_v), vshlq_n_s32(thr_v, 1)); \
                int32x4_t thr_upd = vbslq_s32(hit, thr_next, thr_v); \
                agb_v = vbslq_s32(reset, zero_v, agb_inc); \
                thr_v = vbslq_s32(reset, c1_v, thr_upd); \
                age_v = age_new; \
                prev_v = ri_v; \
                prev_ri_v = ri_v; \
                level_v = level_new; \
                int32x4_t agb_c = vminq_s32(agb_v, agb_max_v); \
                int32x4_t ap_v = vabsq_s32(ri_v); \
                int32x4_t pab_v = vsubq_s32(zero_v, vcmp_ge(ap_v, pab_t1)); \
                pab_v = vsubq_s32(pab_v, vcmp_ge(ap_v, pab_t2)); \
                if (PAB_T3 != 2147483647) pab_v = vsubq_s32(pab_v, vcmp_ge(ap_v, pab_t3)); \
                if (PAB_T4 != 2147483647) pab_v = vsubq_s32(pab_v, vcmp_ge(ap_v, pab_t4)); \
                int32x4_t pv_v = vsubq_s32(zero_v, vcgtq_s32(zero_v, ri_v)); \
                ctx_base_v = vaddq_s32(vaddq_s32(vmulq_s32(agb_c, agb_m_v), vmulq_s32(pab_v, pab_m_v)), vaddq_s32(vmulq_s32(pv_v, pv_m_v), vmulq_s32(s2c_v, s2_m_v))); \
                i++; \
            } \
        } \
        uint32_t p0 = (uint32_t)pbp0, p1 = (uint32_t)pbp1, p2 = (uint32_t)pbp2, p3 = (uint32_t)pbp3; \
        uint64_t bp0 = pbp0 >> 32, bp1 = pbp1 >> 32, bp2 = pbp2 >> 32, bp3 = pbp3 >> 32; \
        if (p0 > cf0.rans_end + 2 || bp0 > cf0.eend * 8 || p1 > cf1.rans_end + 2 || bp1 > cf1.eend * 8 || p2 > cf2.rans_end + 2 || bp2 > cf2.eend * 8 || p3 > cf3.rans_end + 2 || bp3 > cf3.eend * 8) return 17; \
        int32_t level_arr[4], prev_arr[4], age_arr[4], pri_arr[4]; \
        vst1q_s32(level_arr, level_v); vst1q_s32(prev_arr, prev_v); vst1q_s32(age_arr, age_v); vst1q_s32(pri_arr, prev_ri_v); \
        if (n0 > m) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf0, MODE, st0, p0, bp0, level_arr[0], prev_arr[0], (uint32_t)age_arr[0], pri_arr[0], m, dst, dst_len)) return 1; } \
        if (n1 > m) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf1, MODE, st1, p1, bp1, level_arr[1], prev_arr[1], (uint32_t)age_arr[1], pri_arr[1], m, dst, dst_len)) return 1; } \
        if (n2 > m) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf2, MODE, st2, p2, bp2, level_arr[2], prev_arr[2], (uint32_t)age_arr[2], pri_arr[2], m, dst, dst_len)) return 1; } \
        if (n3 > m) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf3, MODE, st3, p3, bp3, level_arr[3], prev_arr[3], (uint32_t)age_arr[3], pri_arr[3], m, dst, dst_len)) return 1; } \
    } else { \
        if (n0 > 1) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf0, MODE, ch0->state, ch0->rans_off, ch0->extra_off * 8, ch0->x0 << 8, 0, 0, 0, 1, dst, dst_len)) return 1; } \
        if (n1 > 1) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf1, MODE, ch1->state, ch1->rans_off, ch1->extra_off * 8, ch1->x0 << 8, 0, 0, 0, 1, dst, dst_len)) return 1; } \
        if (n2 > 1) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf2, MODE, ch2->state, ch2->rans_off, ch2->extra_off * 8, ch2->x0 << 8, 0, 0, 0, 1, dst, dst_len)) return 1; } \
        if (n3 > 1) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf3, MODE, ch3->state, ch3->rans_off, ch3->extra_off * 8, ch3->x0 << 8, 0, 0, 0, 1, dst, dst_len)) return 1; } \
    } \
    return 0; \
}

#define DEFINE_G8(NAME, MODE, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4) \
    DEFINE_G8_BODY(NAME, MODE, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4)
#define DEFINE_G8_BODY(NAME, MODE, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4) \
static int NAME(const uint8_t *restrict comp, uint64_t comp_len, \
                const uint64_t *restrict fc, const uint8_t *restrict clut, const uint8_t *restrict nxt, \
                const ScmChunk *restrict chunks, const ScmParams *restrict params, const uint8_t *restrict cfgs, \
                uint8_t *restrict dst, uint64_t dst_len, \
                uint32_t ci0, uint32_t ci1, uint32_t ci2, uint32_t ci3, uint32_t ci4, uint32_t ci5, uint32_t ci6, uint32_t ci7, uint32_t nctx) { \
    const uint64_t *restrict merged = 0; (void)merged; \
    const ScmChunk *ch0 = &chunks[ci0], *ch1 = &chunks[ci1], *ch2 = &chunks[ci2], *ch3 = &chunks[ci3]; \
    const ScmChunk *ch4 = &chunks[ci4], *ch5 = &chunks[ci5], *ch6 = &chunks[ci6], *ch7 = &chunks[ci7]; \
    LaneCfg cf0, cf1, cf2, cf3, cf4, cf5, cf6, cf7; \
    lane_cfg(ch0, params, cfgs, &cf0); \
    lane_cfg(ch1, params, cfgs, &cf1); \
    lane_cfg(ch2, params, cfgs, &cf2); \
    lane_cfg(ch3, params, cfgs, &cf3); \
    lane_cfg(ch4, params, cfgs, &cf4); \
    lane_cfg(ch5, params, cfgs, &cf5); \
    lane_cfg(ch6, params, cfgs, &cf6); \
    lane_cfg(ch7, params, cfgs, &cf7); \
    if (ch0->out_off + 2 > dst_len || ch1->out_off + 2 > dst_len || ch2->out_off + 2 > dst_len || ch3->out_off + 2 > dst_len || ch4->out_off + 2 > dst_len || ch5->out_off + 2 > dst_len || ch6->out_off + 2 > dst_len || ch7->out_off + 2 > dst_len) return 1; \
    store16(dst + ch0->out_off, ch0->x0); \
    store16(dst + ch1->out_off, ch1->x0); \
    store16(dst + ch2->out_off, ch2->x0); \
    store16(dst + ch3->out_off, ch3->x0); \
    store16(dst + ch4->out_off, ch4->x0); \
    store16(dst + ch5->out_off, ch5->x0); \
    store16(dst + ch6->out_off, ch6->x0); \
    store16(dst + ch7->out_off, ch7->x0); \
    uint64_t n0 = cf0.n, n1 = cf1.n, n2 = cf2.n, n3 = cf3.n, n4 = cf4.n, n5 = cf5.n, n6 = cf6.n, n7 = cf7.n; \
    uint64_t m = n0; if (n1 < m) m = n1; if (n2 < m) m = n2; if (n3 < m) m = n3; if (n4 < m) m = n4; if (n5 < m) m = n5; if (n6 < m) m = n6; if (n7 < m) m = n7; \
    if (m > 1) { \
        uint32_t st0 = ch0->state, st1 = ch1->state, st2 = ch2->state, st3 = ch3->state, st4 = ch4->state, st5 = ch5->state, st6 = ch6->state, st7 = ch7->state; \
        uint64_t pbp0 = ((ch0->extra_off * 8) << 32) | (uint32_t)ch0->rans_off; \
        uint64_t pbp1 = ((ch1->extra_off * 8) << 32) | (uint32_t)ch1->rans_off; \
        uint64_t pbp2 = ((ch2->extra_off * 8) << 32) | (uint32_t)ch2->rans_off; \
        uint64_t pbp3 = ((ch3->extra_off * 8) << 32) | (uint32_t)ch3->rans_off; \
        uint64_t pbp4 = ((ch4->extra_off * 8) << 32) | (uint32_t)ch4->rans_off; \
        uint64_t pbp5 = ((ch5->extra_off * 8) << 32) | (uint32_t)ch5->rans_off; \
        uint64_t pbp6 = ((ch6->extra_off * 8) << 32) | (uint32_t)ch6->rans_off; \
        uint64_t pbp7 = ((ch7->extra_off * 8) << 32) | (uint32_t)ch7->rans_off; \
        uint64_t at0 = cf0.out_off + 2; \
        uint64_t at1 = cf1.out_off + 2; \
        uint64_t at2 = cf2.out_off + 2; \
        uint64_t at3 = cf3.out_off + 2; \
        uint64_t at4 = cf4.out_off + 2; \
        uint64_t at5 = cf5.out_off + 2; \
        uint64_t at6 = cf6.out_off + 2; \
        uint64_t at7 = cf7.out_off + 2; \
        if (comp_len < 8 || comp_len > 0x7FFFFFFFu) return 1; \
        uint64_t clen2 = comp_len - 2, clen8 = comp_len - 8; \
        const int32x4_t T_a = v4i(cf0.T, cf1.T, cf2.T, cf3.T); \
        const int32x4_t ramp_a = v4i(cf0.ramp, cf1.ramp, cf2.ramp, cf3.ramp); \
        const int32x4_t inv_ramp_a = v4i(cf0.inv_ramp, cf1.inv_ramp, cf2.inv_ramp, cf3.inv_ramp); \
        const int32x4_t ar1_a = v4i(cf0.ar1, cf1.ar1, cf2.ar1, cf3.ar1); \
        const int32x4_t rst_a = v4i(cf0.rst, cf1.rst, cf2.rst, cf3.rst); \
        const int32x4_t inv_std_a = v4i(cf0.inv_std, cf1.inv_std, cf2.inv_std, cf3.inv_std); \
        const int32x4_t mean_a = v4i(cf0.mean, cf1.mean, cf2.mean, cf3.mean); \
        const int32x4_t s2c_a = v4i(cf0.s2c, cf1.s2c, cf2.s2c, cf3.s2c); \
        const int32x4_t T_b = v4i(cf4.T, cf5.T, cf6.T, cf7.T); \
        const int32x4_t ramp_b = v4i(cf4.ramp, cf5.ramp, cf6.ramp, cf7.ramp); \
        const int32x4_t inv_ramp_b = v4i(cf4.inv_ramp, cf5.inv_ramp, cf6.inv_ramp, cf7.inv_ramp); \
        const int32x4_t ar1_b = v4i(cf4.ar1, cf5.ar1, cf6.ar1, cf7.ar1); \
        const int32x4_t rst_b = v4i(cf4.rst, cf5.rst, cf6.rst, cf7.rst); \
        const int32x4_t inv_std_b = v4i(cf4.inv_std, cf5.inv_std, cf6.inv_std, cf7.inv_std); \
        const int32x4_t mean_b = v4i(cf4.mean, cf5.mean, cf6.mean, cf7.mean); \
        const int32x4_t s2c_b = v4i(cf4.s2c, cf5.s2c, cf6.s2c, cf7.s2c); \
        const int32x4_t t_lo_a = vsubq_s32(T_a, ramp_a); \
        const int32x4_t t_hi_a = vaddq_s32(T_a, ramp_a); \
        const int32x4_t t_lo_b = vsubq_s32(T_b, ramp_b); \
        const int32x4_t t_hi_b = vaddq_s32(T_b, ramp_b); \
        const int32x4_t lvb_t1 = vdupq_n_s32(LVB_T1); \
        const int32x4_t lvb_t2 = vdupq_n_s32(LVB_T2); \
        const int32x4_t lvb_t3 = vdupq_n_s32(LVB_T3); \
        const int32x4_t lvb_t4 = vdupq_n_s32(LVB_T4); \
        const int32x4_t lvb_t5 = vdupq_n_s32(LVB_T5); \
        const int32x4_t pab_t1 = vdupq_n_s32(PAB_T1); \
        const int32x4_t pab_t2 = vdupq_n_s32(PAB_T2); \
        const int32x4_t pab_t3 = vdupq_n_s32(PAB_T3); \
        const int32x4_t pab_t4 = vdupq_n_s32(PAB_T4); \
        const int32x4_t agb_max_v = vdupq_n_s32(AGB_MAX); \
        const int32x4_t agb_m_v = vdupq_n_s32(AGB_M); \
        const int32x4_t lvb_m_v = vdupq_n_s32(LVB_M); \
        const int32x4_t pab_m_v = vdupq_n_s32(PAB_M); \
        const int32x4_t pv_m_v = vdupq_n_s32(PV_M); \
        const int32x4_t s2_m_v = vdupq_n_s32(S2_M); \
        const int32x4_t zero_v = vdupq_n_s32(0); \
        const int32x4_t c127_v = vdupq_n_s32(127); \
        const int32x4_t c255_v = vdupq_n_s32(255); \
        const int32x4_t c256_v = vdupq_n_s32(256); \
        const int32x4_t c63_v = vdupq_n_s32(63); \
        const int32x4_t c8_v = vdupq_n_s32(8); \
        const int32x4_t c4_v = vdupq_n_s32(4); \
        const int32x4_t c1_v = vdupq_n_s32(1); \
        int32x4_t level_a = v4i(ch0->x0 << 8, ch1->x0 << 8, ch2->x0 << 8, ch3->x0 << 8); \
        int32x4_t level_b = v4i(ch4->x0 << 8, ch5->x0 << 8, ch6->x0 << 8, ch7->x0 << 8); \
        int32x4_t prev_a = zero_v, prev_b = zero_v; \
        int32x4_t age_a = zero_v, age_b = zero_v; \
        int32x4_t agb_a = zero_v, agb_b = zero_v; \
        int32x4_t thr_a = c1_v, thr_b = c1_v; \
        int32x4_t prev_ri_a = zero_v, prev_ri_b = zero_v; \
        int32x4_t ctx_base_a = vmulq_s32(s2c_a, s2_m_v); \
        int32x4_t ctx_base_b = vmulq_s32(s2c_b, s2_m_v); \
        int32_t k0b_tab[512]; \
        build_k0b(k0b_tab + 0, cf0.km, cf0.k0m); \
        build_k0b(k0b_tab + 64, cf1.km, cf1.k0m); \
        build_k0b(k0b_tab + 128, cf2.km, cf2.k0m); \
        build_k0b(k0b_tab + 192, cf3.km, cf3.k0m); \
        build_k0b(k0b_tab + 256, cf4.km, cf4.k0m); \
        build_k0b(k0b_tab + 320, cf5.km, cf5.k0m); \
        build_k0b(k0b_tab + 384, cf6.km, cf6.k0m); \
        build_k0b(k0b_tab + 448, cf7.km, cf7.k0m); \
        uint64_t i = 1; \
        while (i < m) { \
            uint32_t p0 = (uint32_t)pbp0; \
            uint32_t p1 = (uint32_t)pbp1; \
            uint32_t p2 = (uint32_t)pbp2; \
            uint32_t p3 = (uint32_t)pbp3; \
            uint32_t p4 = (uint32_t)pbp4; \
            uint32_t p5 = (uint32_t)pbp5; \
            uint32_t p6 = (uint32_t)pbp6; \
            uint32_t p7 = (uint32_t)pbp7; \
            uint64_t by0 = pbp0 >> 35; \
            uint64_t by1 = pbp1 >> 35; \
            uint64_t by2 = pbp2 >> 35; \
            uint64_t by3 = pbp3 >> 35; \
            uint64_t by4 = pbp4 >> 35; \
            uint64_t by5 = pbp5 >> 35; \
            uint64_t by6 = pbp6 >> 35; \
            uint64_t by7 = pbp7 >> 35; \
            if (p0 > clen2 || p1 > clen2 || p2 > clen2 || p3 > clen2 || p4 > clen2 || p5 > clen2 || p6 > clen2 || p7 > clen2 || by0 > clen8 || by1 > clen8 || by2 > clen8 || by3 > clen8 || by4 > clen8 || by5 > clen8 || by6 > clen8 || by7 > clen8) return 16; \
            uint64_t safe = m - i; \
            uint64_t lim; \
            lim = ((clen2 - p0) >> 1) + 1; if (lim < safe) safe = lim; \
            lim = ((clen2 - p1) >> 1) + 1; if (lim < safe) safe = lim; \
            lim = ((clen2 - p2) >> 1) + 1; if (lim < safe) safe = lim; \
            lim = ((clen2 - p3) >> 1) + 1; if (lim < safe) safe = lim; \
            lim = ((clen2 - p4) >> 1) + 1; if (lim < safe) safe = lim; \
            lim = ((clen2 - p5) >> 1) + 1; if (lim < safe) safe = lim; \
            lim = ((clen2 - p6) >> 1) + 1; if (lim < safe) safe = lim; \
            lim = ((clen2 - p7) >> 1) + 1; if (lim < safe) safe = lim; \
            lim = ((clen8 - by0) >> 3) + 1; if (lim < safe) safe = lim; \
            lim = ((clen8 - by1) >> 3) + 1; if (lim < safe) safe = lim; \
            lim = ((clen8 - by2) >> 3) + 1; if (lim < safe) safe = lim; \
            lim = ((clen8 - by3) >> 3) + 1; if (lim < safe) safe = lim; \
            lim = ((clen8 - by4) >> 3) + 1; if (lim < safe) safe = lim; \
            lim = ((clen8 - by5) >> 3) + 1; if (lim < safe) safe = lim; \
            lim = ((clen8 - by6) >> 3) + 1; if (lim < safe) safe = lim; \
            lim = ((clen8 - by7) >> 3) + 1; if (lim < safe) safe = lim; \
            uint64_t i_end = i + safe; \
            while (i < i_end) { \
                int32x4_t d_v_a = vsubq_s32(vshrq_n_s32(level_a, 8), mean_a); \
                int32x4_t dn_a = vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(d_v_a), vget_low_s32(inv_std_a)), 16), vshrn_n_s64(vmull_s32(vget_high_s32(d_v_a), vget_high_s32(inv_std_a)), 16)); \
                int32x4_t lvb5_a = zero_v; \
                if (LVB_T1 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t1)); \
                if (LVB_T2 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t2)); \
                if (LVB_T3 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t3)); \
                if (LVB_T4 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t4)); \
                if (LVB_T5 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t5)); \
                int32x4_t ctx_v_a = vmlaq_s32(ctx_base_a, lvb5_a, lvb_m_v); \
                int32_t ctx0 = vgetq_lane_s32(ctx_v_a, 0); \
                int32_t ctx1 = vgetq_lane_s32(ctx_v_a, 1); \
                int32_t ctx2 = vgetq_lane_s32(ctx_v_a, 2); \
                int32_t ctx3 = vgetq_lane_s32(ctx_v_a, 3); \
                uint32_t slot0 = st0 & 8191; \
                LANE_LOOKUP(0, 3, ctx0, slot0, v0, f0, c0, sym0) \
                uint32_t stv0 = f0 * (st0 >> 13) + slot0 - c0; \
                uint32_t wb0 = load16(comp + (uint32_t)pbp0); \
                uint32_t st1_0 = (stv0 << 8) | (wb0 & 0xff); \
                uint32_t st2_0 = (st1_0 << 8) | (wb0 >> 8); \
                uint32_t st12_0 = stv0 < 32768u ? st2_0 : st1_0; \
                st0 = stv0 < 8388608u ? st12_0 : stv0; \
                uint32_t eb0 = (uint32_t)((v0 >> 32) & 63); \
                uint64_t w0 = load64(comp + (pbp0 >> 35)); \
                uint32_t ev0 = (uint32_t)((w0 >> ((pbp0 >> 32) & 7)) & ((1ULL << eb0) - 1)); \
                pbp0 += (uint64_t)((stv0 < 8388608u) + (stv0 < 32768u)) + ((uint64_t)eb0 << 32); \
                int32_t ris0 = (int32_t)(v0 >> 48) + (int32_t)ev0; \
                int32_t ri0_0 = ((v0 >> 40) & 1) ? -ris0 : ris0; \
                uint32_t slot1 = st1 & 8191; \
                LANE_LOOKUP(0, 3, ctx1, slot1, v1, f1, c1, sym1) \
                uint32_t stv1 = f1 * (st1 >> 13) + slot1 - c1; \
                uint32_t wb1 = load16(comp + (uint32_t)pbp1); \
                uint32_t st1_1 = (stv1 << 8) | (wb1 & 0xff); \
                uint32_t st2_1 = (st1_1 << 8) | (wb1 >> 8); \
                uint32_t st12_1 = stv1 < 32768u ? st2_1 : st1_1; \
                st1 = stv1 < 8388608u ? st12_1 : stv1; \
                uint32_t eb1 = (uint32_t)((v1 >> 32) & 63); \
                uint64_t w1 = load64(comp + (pbp1 >> 35)); \
                uint32_t ev1 = (uint32_t)((w1 >> ((pbp1 >> 32) & 7)) & ((1ULL << eb1) - 1)); \
                pbp1 += (uint64_t)((stv1 < 8388608u) + (stv1 < 32768u)) + ((uint64_t)eb1 << 32); \
                int32_t ris1 = (int32_t)(v1 >> 48) + (int32_t)ev1; \
                int32_t ri0_1 = ((v1 >> 40) & 1) ? -ris1 : ris1; \
                uint32_t slot2 = st2 & 8191; \
                LANE_LOOKUP(0, 3, ctx2, slot2, v2, f2, c2, sym2) \
                uint32_t stv2 = f2 * (st2 >> 13) + slot2 - c2; \
                uint32_t wb2 = load16(comp + (uint32_t)pbp2); \
                uint32_t st1_2 = (stv2 << 8) | (wb2 & 0xff); \
                uint32_t st2_2 = (st1_2 << 8) | (wb2 >> 8); \
                uint32_t st12_2 = stv2 < 32768u ? st2_2 : st1_2; \
                st2 = stv2 < 8388608u ? st12_2 : stv2; \
                uint32_t eb2 = (uint32_t)((v2 >> 32) & 63); \
                uint64_t w2 = load64(comp + (pbp2 >> 35)); \
                uint32_t ev2 = (uint32_t)((w2 >> ((pbp2 >> 32) & 7)) & ((1ULL << eb2) - 1)); \
                pbp2 += (uint64_t)((stv2 < 8388608u) + (stv2 < 32768u)) + ((uint64_t)eb2 << 32); \
                int32_t ris2 = (int32_t)(v2 >> 48) + (int32_t)ev2; \
                int32_t ri0_2 = ((v2 >> 40) & 1) ? -ris2 : ris2; \
                uint32_t slot3 = st3 & 8191; \
                LANE_LOOKUP(0, 3, ctx3, slot3, v3, f3, c3, sym3) \
                uint32_t stv3 = f3 * (st3 >> 13) + slot3 - c3; \
                uint32_t wb3 = load16(comp + (uint32_t)pbp3); \
                uint32_t st1_3 = (stv3 << 8) | (wb3 & 0xff); \
                uint32_t st2_3 = (st1_3 << 8) | (wb3 >> 8); \
                uint32_t st12_3 = stv3 < 32768u ? st2_3 : st1_3; \
                st3 = stv3 < 8388608u ? st12_3 : stv3; \
                uint32_t eb3 = (uint32_t)((v3 >> 32) & 63); \
                uint64_t w3 = load64(comp + (pbp3 >> 35)); \
                uint32_t ev3 = (uint32_t)((w3 >> ((pbp3 >> 32) & 7)) & ((1ULL << eb3) - 1)); \
                pbp3 += (uint64_t)((stv3 < 8388608u) + (stv3 < 32768u)) + ((uint64_t)eb3 << 32); \
                int32_t ris3 = (int32_t)(v3 >> 48) + (int32_t)ev3; \
                int32_t ri0_3 = ((v3 >> 40) & 1) ? -ris3 : ris3; \
                int32x4_t ri0_v_a = vsetq_lane_s32(ri0_0, vsetq_lane_s32(ri0_1, vsetq_lane_s32(ri0_2, vsetq_lane_s32(ri0_3, zero_v, 3), 2), 1), 0); \
                int32x4_t ri_v_a = vaddq_s32(ri0_v_a, vshrq_n_s32(vmulq_s32(prev_ri_a, ar1_a), 8)); \
                int32x4_t round_v_a = vshrq_n_s32(vaddq_s32(level_a, c127_v), 8); \
                int32x4_t x_v_a = vaddq_s32(round_v_a, ri_v_a); \
                store16(dst + at0, vgetq_lane_s32(x_v_a, 0)); \
                store16(dst + at1, vgetq_lane_s32(x_v_a, 1)); \
                store16(dst + at2, vgetq_lane_s32(x_v_a, 2)); \
                store16(dst + at3, vgetq_lane_s32(x_v_a, 3)); \
                at0 += 2; \
                at1 += 2; \
                at2 += 2; \
                at3 += 2; \
                int32x4_t a_v_a = vabsq_s32(ri_v_a); \
                int32x4_t w0_v_a = vshrq_n_s32(vmulq_s32(vsubq_s32(a_v_a, t_lo_a), inv_ramp_a), 8); \
                int32x4_t w_v_a = vbslq_s32(vreinterpretq_u32_s32(vcgeq_s32(a_v_a, t_hi_a)), c256_v, vmaxq_s32(w0_v_a, zero_v)); \
                int32x4_t agc_a = vminq_s32(age_a, c63_v); \
                int32x4_t k0b_v_a = v4i(k0b_tab[0*64 + (vgetq_lane_s32(agc_a, 0) & 63)], k0b_tab[1*64 + (vgetq_lane_s32(agc_a, 1) & 63)], k0b_tab[2*64 + (vgetq_lane_s32(agc_a, 2) & 63)], k0b_tab[3*64 + (vgetq_lane_s32(agc_a, 3) & 63)]); \
                int32x4_t lvl_u_a = vaddq_s32(level_a, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(ri_v_a), vget_low_s32(k0b_v_a)), 8), vshrn_n_s64(vmull_high_s32(ri_v_a, k0b_v_a), 8))); \
                int32x4_t diff_a = vsubq_s32(vshlq_n_s32(x_v_a, 8), lvl_u_a); \
                int32x4_t level_new_a = vaddq_s32(lvl_u_a, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(w_v_a), vget_low_s32(diff_a)), 8), vshrn_n_s64(vmull_high_s32(w_v_a, diff_a), 8))); \
                uint32x4_t reset_a = vcgtq_s32(w_v_a, rst_a); \
                int32x4_t age_new_a = vbslq_s32(reset_a, zero_v, vaddq_s32(age_a, c1_v)); \
                uint32x4_t hit_a = vcgeq_s32(age_new_a, thr_a); \
                int32x4_t agb_inc_a = vminq_s32(vbslq_s32(hit_a, vaddq_s32(agb_a, c1_v), agb_a), c8_v); \
                int32x4_t thr_next_a = vbslq_s32(vcltq_s32(thr_a, c4_v), vaddq_s32(thr_a, c1_v), vshlq_n_s32(thr_a, 1)); \
                int32x4_t thr_upd_a = vbslq_s32(hit_a, thr_next_a, thr_a); \
                agb_a = vbslq_s32(reset_a, zero_v, agb_inc_a); \
                thr_a = vbslq_s32(reset_a, c1_v, thr_upd_a); \
                age_a = age_new_a; \
                prev_a = ri_v_a; \
                prev_ri_a = ri_v_a; \
                level_a = level_new_a; \
                int32x4_t agb_c_a = vminq_s32(agb_a, agb_max_v); \
                int32x4_t ap_v_a = vabsq_s32(ri_v_a); \
                int32x4_t pab_v_a = vsubq_s32(zero_v, vcmp_ge(ap_v_a, pab_t1)); \
                pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t2)); \
                if (PAB_T3 != 2147483647) pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t3)); \
                if (PAB_T4 != 2147483647) pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t4)); \
                int32x4_t pv_v_a = vsubq_s32(zero_v, vcgtq_s32(zero_v, ri_v_a)); \
                ctx_base_a = vaddq_s32(vaddq_s32(vmulq_s32(agb_c_a, agb_m_v), vmulq_s32(pab_v_a, pab_m_v)), vaddq_s32(vmulq_s32(pv_v_a, pv_m_v), vmulq_s32(s2c_a, s2_m_v))); \
                int32x4_t d_v_b = vsubq_s32(vshrq_n_s32(level_b, 8), mean_b); \
                int32x4_t dn_b = vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(d_v_b), vget_low_s32(inv_std_b)), 16), vshrn_n_s64(vmull_s32(vget_high_s32(d_v_b), vget_high_s32(inv_std_b)), 16)); \
                int32x4_t lvb5_b = zero_v; \
                if (LVB_T1 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t1)); \
                if (LVB_T2 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t2)); \
                if (LVB_T3 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t3)); \
                if (LVB_T4 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t4)); \
                if (LVB_T5 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t5)); \
                int32x4_t ctx_v_b = vmlaq_s32(ctx_base_b, lvb5_b, lvb_m_v); \
                int32_t ctx4 = vgetq_lane_s32(ctx_v_b, 0); \
                int32_t ctx5 = vgetq_lane_s32(ctx_v_b, 1); \
                int32_t ctx6 = vgetq_lane_s32(ctx_v_b, 2); \
                int32_t ctx7 = vgetq_lane_s32(ctx_v_b, 3); \
                uint32_t slot4 = st4 & 8191; \
                LANE_LOOKUP(0, 3, ctx4, slot4, v4, f4, c4, sym4) \
                uint32_t stv4 = f4 * (st4 >> 13) + slot4 - c4; \
                uint32_t wb4 = load16(comp + (uint32_t)pbp4); \
                uint32_t st1_4 = (stv4 << 8) | (wb4 & 0xff); \
                uint32_t st2_4 = (st1_4 << 8) | (wb4 >> 8); \
                uint32_t st12_4 = stv4 < 32768u ? st2_4 : st1_4; \
                st4 = stv4 < 8388608u ? st12_4 : stv4; \
                uint32_t eb4 = (uint32_t)((v4 >> 32) & 63); \
                uint64_t w4 = load64(comp + (pbp4 >> 35)); \
                uint32_t ev4 = (uint32_t)((w4 >> ((pbp4 >> 32) & 7)) & ((1ULL << eb4) - 1)); \
                pbp4 += (uint64_t)((stv4 < 8388608u) + (stv4 < 32768u)) + ((uint64_t)eb4 << 32); \
                int32_t ris4 = (int32_t)(v4 >> 48) + (int32_t)ev4; \
                int32_t ri0_4 = ((v4 >> 40) & 1) ? -ris4 : ris4; \
                uint32_t slot5 = st5 & 8191; \
                LANE_LOOKUP(0, 3, ctx5, slot5, v5, f5, c5, sym5) \
                uint32_t stv5 = f5 * (st5 >> 13) + slot5 - c5; \
                uint32_t wb5 = load16(comp + (uint32_t)pbp5); \
                uint32_t st1_5 = (stv5 << 8) | (wb5 & 0xff); \
                uint32_t st2_5 = (st1_5 << 8) | (wb5 >> 8); \
                uint32_t st12_5 = stv5 < 32768u ? st2_5 : st1_5; \
                st5 = stv5 < 8388608u ? st12_5 : stv5; \
                uint32_t eb5 = (uint32_t)((v5 >> 32) & 63); \
                uint64_t w5 = load64(comp + (pbp5 >> 35)); \
                uint32_t ev5 = (uint32_t)((w5 >> ((pbp5 >> 32) & 7)) & ((1ULL << eb5) - 1)); \
                pbp5 += (uint64_t)((stv5 < 8388608u) + (stv5 < 32768u)) + ((uint64_t)eb5 << 32); \
                int32_t ris5 = (int32_t)(v5 >> 48) + (int32_t)ev5; \
                int32_t ri0_5 = ((v5 >> 40) & 1) ? -ris5 : ris5; \
                uint32_t slot6 = st6 & 8191; \
                LANE_LOOKUP(0, 3, ctx6, slot6, v6, f6, c6, sym6) \
                uint32_t stv6 = f6 * (st6 >> 13) + slot6 - c6; \
                uint32_t wb6 = load16(comp + (uint32_t)pbp6); \
                uint32_t st1_6 = (stv6 << 8) | (wb6 & 0xff); \
                uint32_t st2_6 = (st1_6 << 8) | (wb6 >> 8); \
                uint32_t st12_6 = stv6 < 32768u ? st2_6 : st1_6; \
                st6 = stv6 < 8388608u ? st12_6 : stv6; \
                uint32_t eb6 = (uint32_t)((v6 >> 32) & 63); \
                uint64_t w6 = load64(comp + (pbp6 >> 35)); \
                uint32_t ev6 = (uint32_t)((w6 >> ((pbp6 >> 32) & 7)) & ((1ULL << eb6) - 1)); \
                pbp6 += (uint64_t)((stv6 < 8388608u) + (stv6 < 32768u)) + ((uint64_t)eb6 << 32); \
                int32_t ris6 = (int32_t)(v6 >> 48) + (int32_t)ev6; \
                int32_t ri0_6 = ((v6 >> 40) & 1) ? -ris6 : ris6; \
                uint32_t slot7 = st7 & 8191; \
                LANE_LOOKUP(0, 3, ctx7, slot7, v7, f7, c7, sym7) \
                uint32_t stv7 = f7 * (st7 >> 13) + slot7 - c7; \
                uint32_t wb7 = load16(comp + (uint32_t)pbp7); \
                uint32_t st1_7 = (stv7 << 8) | (wb7 & 0xff); \
                uint32_t st2_7 = (st1_7 << 8) | (wb7 >> 8); \
                uint32_t st12_7 = stv7 < 32768u ? st2_7 : st1_7; \
                st7 = stv7 < 8388608u ? st12_7 : stv7; \
                uint32_t eb7 = (uint32_t)((v7 >> 32) & 63); \
                uint64_t w7 = load64(comp + (pbp7 >> 35)); \
                uint32_t ev7 = (uint32_t)((w7 >> ((pbp7 >> 32) & 7)) & ((1ULL << eb7) - 1)); \
                pbp7 += (uint64_t)((stv7 < 8388608u) + (stv7 < 32768u)) + ((uint64_t)eb7 << 32); \
                int32_t ris7 = (int32_t)(v7 >> 48) + (int32_t)ev7; \
                int32_t ri0_7 = ((v7 >> 40) & 1) ? -ris7 : ris7; \
                int32x4_t ri0_v_b = vsetq_lane_s32(ri0_4, vsetq_lane_s32(ri0_5, vsetq_lane_s32(ri0_6, vsetq_lane_s32(ri0_7, zero_v, 3), 2), 1), 0); \
                int32x4_t ri_v_b = vaddq_s32(ri0_v_b, vshrq_n_s32(vmulq_s32(prev_ri_b, ar1_b), 8)); \
                int32x4_t round_v_b = vshrq_n_s32(vaddq_s32(level_b, c127_v), 8); \
                int32x4_t x_v_b = vaddq_s32(round_v_b, ri_v_b); \
                store16(dst + at4, vgetq_lane_s32(x_v_b, 0)); \
                store16(dst + at5, vgetq_lane_s32(x_v_b, 1)); \
                store16(dst + at6, vgetq_lane_s32(x_v_b, 2)); \
                store16(dst + at7, vgetq_lane_s32(x_v_b, 3)); \
                at4 += 2; \
                at5 += 2; \
                at6 += 2; \
                at7 += 2; \
                int32x4_t a_v_b = vabsq_s32(ri_v_b); \
                int32x4_t w0_v_b = vshrq_n_s32(vmulq_s32(vsubq_s32(a_v_b, t_lo_b), inv_ramp_b), 8); \
                int32x4_t w_v_b = vbslq_s32(vreinterpretq_u32_s32(vcgeq_s32(a_v_b, t_hi_b)), c256_v, vmaxq_s32(w0_v_b, zero_v)); \
                int32x4_t agc_b = vminq_s32(age_b, c63_v); \
                int32x4_t k0b_v_b = v4i(k0b_tab[4*64 + (vgetq_lane_s32(agc_b, 0) & 63)], k0b_tab[5*64 + (vgetq_lane_s32(agc_b, 1) & 63)], k0b_tab[6*64 + (vgetq_lane_s32(agc_b, 2) & 63)], k0b_tab[7*64 + (vgetq_lane_s32(agc_b, 3) & 63)]); \
                int32x4_t lvl_u_b = vaddq_s32(level_b, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(ri_v_b), vget_low_s32(k0b_v_b)), 8), vshrn_n_s64(vmull_high_s32(ri_v_b, k0b_v_b), 8))); \
                int32x4_t diff_b = vsubq_s32(vshlq_n_s32(x_v_b, 8), lvl_u_b); \
                int32x4_t level_new_b = vaddq_s32(lvl_u_b, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(w_v_b), vget_low_s32(diff_b)), 8), vshrn_n_s64(vmull_high_s32(w_v_b, diff_b), 8))); \
                uint32x4_t reset_b = vcgtq_s32(w_v_b, rst_b); \
                int32x4_t age_new_b = vbslq_s32(reset_b, zero_v, vaddq_s32(age_b, c1_v)); \
                uint32x4_t hit_b = vcgeq_s32(age_new_b, thr_b); \
                int32x4_t agb_inc_b = vminq_s32(vbslq_s32(hit_b, vaddq_s32(agb_b, c1_v), agb_b), c8_v); \
                int32x4_t thr_next_b = vbslq_s32(vcltq_s32(thr_b, c4_v), vaddq_s32(thr_b, c1_v), vshlq_n_s32(thr_b, 1)); \
                int32x4_t thr_upd_b = vbslq_s32(hit_b, thr_next_b, thr_b); \
                agb_b = vbslq_s32(reset_b, zero_v, agb_inc_b); \
                thr_b = vbslq_s32(reset_b, c1_v, thr_upd_b); \
                age_b = age_new_b; \
                prev_b = ri_v_b; \
                prev_ri_b = ri_v_b; \
                level_b = level_new_b; \
                int32x4_t agb_c_b = vminq_s32(agb_b, agb_max_v); \
                int32x4_t ap_v_b = vabsq_s32(ri_v_b); \
                int32x4_t pab_v_b = vsubq_s32(zero_v, vcmp_ge(ap_v_b, pab_t1)); \
                pab_v_b = vsubq_s32(pab_v_b, vcmp_ge(ap_v_b, pab_t2)); \
                if (PAB_T3 != 2147483647) pab_v_b = vsubq_s32(pab_v_b, vcmp_ge(ap_v_b, pab_t3)); \
                if (PAB_T4 != 2147483647) pab_v_b = vsubq_s32(pab_v_b, vcmp_ge(ap_v_b, pab_t4)); \
                int32x4_t pv_v_b = vsubq_s32(zero_v, vcgtq_s32(zero_v, ri_v_b)); \
                ctx_base_b = vaddq_s32(vaddq_s32(vmulq_s32(agb_c_b, agb_m_v), vmulq_s32(pab_v_b, pab_m_v)), vaddq_s32(vmulq_s32(pv_v_b, pv_m_v), vmulq_s32(s2c_b, s2_m_v))); \
                i++; \
            } \
        } \
        uint32_t p0 = (uint32_t)pbp0, p1 = (uint32_t)pbp1, p2 = (uint32_t)pbp2, p3 = (uint32_t)pbp3, p4 = (uint32_t)pbp4, p5 = (uint32_t)pbp5, p6 = (uint32_t)pbp6, p7 = (uint32_t)pbp7; \
        uint64_t bp0 = pbp0 >> 32, bp1 = pbp1 >> 32, bp2 = pbp2 >> 32, bp3 = pbp3 >> 32, bp4 = pbp4 >> 32, bp5 = pbp5 >> 32, bp6 = pbp6 >> 32, bp7 = pbp7 >> 32; \
        if (p0 > cf0.rans_end + 2 || bp0 > cf0.eend * 8 || p1 > cf1.rans_end + 2 || bp1 > cf1.eend * 8 || p2 > cf2.rans_end + 2 || bp2 > cf2.eend * 8 || p3 > cf3.rans_end + 2 || bp3 > cf3.eend * 8 || p4 > cf4.rans_end + 2 || bp4 > cf4.eend * 8 || p5 > cf5.rans_end + 2 || bp5 > cf5.eend * 8 || p6 > cf6.rans_end + 2 || bp6 > cf6.eend * 8 || p7 > cf7.rans_end + 2 || bp7 > cf7.eend * 8) return 17; \
        int32_t level_arr[8], prev_arr[8], age_arr[8], pri_arr[8]; \
        vst1q_s32(level_arr, level_a); vst1q_s32(level_arr + 4, level_b); \
        vst1q_s32(prev_arr, prev_a); vst1q_s32(prev_arr + 4, prev_b); \
        vst1q_s32(age_arr, age_a); vst1q_s32(age_arr + 4, age_b); \
        vst1q_s32(pri_arr, prev_ri_a); vst1q_s32(pri_arr + 4, prev_ri_b); \
        if (n0 > m) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf0, MODE, st0, p0, bp0, level_arr[0], prev_arr[0], (uint32_t)age_arr[0], pri_arr[0], m, dst, dst_len)) return 1; } \
        if (n1 > m) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf1, MODE, st1, p1, bp1, level_arr[1], prev_arr[1], (uint32_t)age_arr[1], pri_arr[1], m, dst, dst_len)) return 1; } \
        if (n2 > m) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf2, MODE, st2, p2, bp2, level_arr[2], prev_arr[2], (uint32_t)age_arr[2], pri_arr[2], m, dst, dst_len)) return 1; } \
        if (n3 > m) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf3, MODE, st3, p3, bp3, level_arr[3], prev_arr[3], (uint32_t)age_arr[3], pri_arr[3], m, dst, dst_len)) return 1; } \
        if (n4 > m) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf4, MODE, st4, p4, bp4, level_arr[4], prev_arr[4], (uint32_t)age_arr[4], pri_arr[4], m, dst, dst_len)) return 1; } \
        if (n5 > m) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf5, MODE, st5, p5, bp5, level_arr[5], prev_arr[5], (uint32_t)age_arr[5], pri_arr[5], m, dst, dst_len)) return 1; } \
        if (n6 > m) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf6, MODE, st6, p6, bp6, level_arr[6], prev_arr[6], (uint32_t)age_arr[6], pri_arr[6], m, dst, dst_len)) return 1; } \
        if (n7 > m) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf7, MODE, st7, p7, bp7, level_arr[7], prev_arr[7], (uint32_t)age_arr[7], pri_arr[7], m, dst, dst_len)) return 1; } \
    } else { \
        if (n0 > 1) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf0, MODE, ch0->state, ch0->rans_off, ch0->extra_off * 8, ch0->x0 << 8, 0, 0, 0, 1, dst, dst_len)) return 1; } \
        if (n1 > 1) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf1, MODE, ch1->state, ch1->rans_off, ch1->extra_off * 8, ch1->x0 << 8, 0, 0, 0, 1, dst, dst_len)) return 1; } \
        if (n2 > 1) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf2, MODE, ch2->state, ch2->rans_off, ch2->extra_off * 8, ch2->x0 << 8, 0, 0, 0, 1, dst, dst_len)) return 1; } \
        if (n3 > 1) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf3, MODE, ch3->state, ch3->rans_off, ch3->extra_off * 8, ch3->x0 << 8, 0, 0, 0, 1, dst, dst_len)) return 1; } \
        if (n4 > 1) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf4, MODE, ch4->state, ch4->rans_off, ch4->extra_off * 8, ch4->x0 << 8, 0, 0, 0, 1, dst, dst_len)) return 1; } \
        if (n5 > 1) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf5, MODE, ch5->state, ch5->rans_off, ch5->extra_off * 8, ch5->x0 << 8, 0, 0, 0, 1, dst, dst_len)) return 1; } \
        if (n6 > 1) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf6, MODE, ch6->state, ch6->rans_off, ch6->extra_off * 8, ch6->x0 << 8, 0, 0, 0, 1, dst, dst_len)) return 1; } \
        if (n7 > 1) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf7, MODE, ch7->state, ch7->rans_off, ch7->extra_off * 8, ch7->x0 << 8, 0, 0, 0, 1, dst, dst_len)) return 1; } \
    } \
    return 0; \
}

DEFINE_G8(g8c_mode0, 0, 8, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G8(g8c_mode1, 1, 4, 72, 12, 4, 2, 1, -16, -6, 0, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G8(g8c_mode2, 2, 4, 48, 12, 4, 2, 1, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G8(g8c_mode3, 3, 4, 24, 6, 2, 1, 0, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G8(g8c_mode4, 4, 8, 60, 10, 2, 1, 0, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G8(g8c_mode5, 5, 4, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)



#define DEFINE_G8S_BODY(NAME, MODE, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4) \
static int NAME(const uint8_t *restrict comp, uint64_t comp_len, \
                const uint64_t *restrict fc, const uint8_t *restrict clut, const uint8_t *restrict nxt, \
                const ScmChunk *restrict chunks, const ScmParams *restrict params, const uint8_t *restrict cfgs, \
                uint8_t *restrict dst, uint64_t dst_len, \
                uint32_t ci0, uint32_t ci1, uint32_t ci2, uint32_t ci3, uint32_t ci4, uint32_t ci5, uint32_t ci6, uint32_t ci7, uint32_t nctx, ScmLaneState *restrict states) { \
    const uint64_t *restrict merged = 0; (void)merged; (void)nctx; \
    const ScmChunk *ch0 = &chunks[ci0]; \
    const ScmChunk *ch1 = &chunks[ci1]; \
    const ScmChunk *ch2 = &chunks[ci2]; \
    const ScmChunk *ch3 = &chunks[ci3]; \
    const ScmChunk *ch4 = &chunks[ci4]; \
    const ScmChunk *ch5 = &chunks[ci5]; \
    const ScmChunk *ch6 = &chunks[ci6]; \
    const ScmChunk *ch7 = &chunks[ci7]; \
    LaneCfg cf0, cf1, cf2, cf3, cf4, cf5, cf6, cf7; \
    lane_cfg(ch0, params, cfgs, &cf0); \
    lane_cfg(ch1, params, cfgs, &cf1); \
    lane_cfg(ch2, params, cfgs, &cf2); \
    lane_cfg(ch3, params, cfgs, &cf3); \
    lane_cfg(ch4, params, cfgs, &cf4); \
    lane_cfg(ch5, params, cfgs, &cf5); \
    lane_cfg(ch6, params, cfgs, &cf6); \
    lane_cfg(ch7, params, cfgs, &cf7); \
    uint64_t m = states[ci0].rem; \
    if (states[ci1].rem < m) m = states[ci1].rem; \
    if (states[ci2].rem < m) m = states[ci2].rem; \
    if (states[ci3].rem < m) m = states[ci3].rem; \
    if (states[ci4].rem < m) m = states[ci4].rem; \
    if (states[ci5].rem < m) m = states[ci5].rem; \
    if (states[ci6].rem < m) m = states[ci6].rem; \
    if (states[ci7].rem < m) m = states[ci7].rem; \
    if (m == 0) return 0; \
    uint64_t rem0 = states[ci0].rem; \
    uint64_t rem1 = states[ci1].rem; \
    uint64_t rem2 = states[ci2].rem; \
    uint64_t rem3 = states[ci3].rem; \
    uint64_t rem4 = states[ci4].rem; \
    uint64_t rem5 = states[ci5].rem; \
    uint64_t rem6 = states[ci6].rem; \
    uint64_t rem7 = states[ci7].rem; \
    if (states[ci0].at + 2 * m > dst_len || states[ci1].at + 2 * m > dst_len || states[ci2].at + 2 * m > dst_len || states[ci3].at + 2 * m > dst_len || states[ci4].at + 2 * m > dst_len || states[ci5].at + 2 * m > dst_len || states[ci6].at + 2 * m > dst_len || states[ci7].at + 2 * m > dst_len) return 1; \
    uint32_t st0 = states[ci0].st; \
    uint32_t st1 = states[ci1].st; \
    uint32_t st2 = states[ci2].st; \
    uint32_t st3 = states[ci3].st; \
    uint32_t st4 = states[ci4].st; \
    uint32_t st5 = states[ci5].st; \
    uint32_t st6 = states[ci6].st; \
    uint32_t st7 = states[ci7].st; \
    uint64_t pbp0 = states[ci0].pbp; \
    uint64_t pbp1 = states[ci1].pbp; \
    uint64_t pbp2 = states[ci2].pbp; \
    uint64_t pbp3 = states[ci3].pbp; \
    uint64_t pbp4 = states[ci4].pbp; \
    uint64_t pbp5 = states[ci5].pbp; \
    uint64_t pbp6 = states[ci6].pbp; \
    uint64_t pbp7 = states[ci7].pbp; \
    uint64_t at0 = states[ci0].at; \
    uint64_t at1 = states[ci1].at; \
    uint64_t at2 = states[ci2].at; \
    uint64_t at3 = states[ci3].at; \
    uint64_t at4 = states[ci4].at; \
    uint64_t at5 = states[ci5].at; \
    uint64_t at6 = states[ci6].at; \
    uint64_t at7 = states[ci7].at; \
    if (comp_len < 8 || comp_len > 0x7FFFFFFFu) return 1; \
    uint64_t clen2 = comp_len - 2, clen8 = comp_len - 8; \
    const int32x4_t T_a = v4i(cf0.T, cf1.T, cf2.T, cf3.T); \
    const int32x4_t ramp_a = v4i(cf0.ramp, cf1.ramp, cf2.ramp, cf3.ramp); \
    const int32x4_t inv_ramp_a = v4i(cf0.inv_ramp, cf1.inv_ramp, cf2.inv_ramp, cf3.inv_ramp); \
    const int32x4_t ar1_a = v4i(cf0.ar1, cf1.ar1, cf2.ar1, cf3.ar1); \
    const int32x4_t rst_a = v4i(cf0.rst, cf1.rst, cf2.rst, cf3.rst); \
    const int32x4_t inv_std_a = v4i(cf0.inv_std, cf1.inv_std, cf2.inv_std, cf3.inv_std); \
    const int32x4_t mean_a = v4i(cf0.mean, cf1.mean, cf2.mean, cf3.mean); \
    const int32x4_t s2c_a = v4i(cf0.s2c, cf1.s2c, cf2.s2c, cf3.s2c); \
    const int32x4_t T_b = v4i(cf4.T, cf5.T, cf6.T, cf7.T); \
    const int32x4_t ramp_b = v4i(cf4.ramp, cf5.ramp, cf6.ramp, cf7.ramp); \
    const int32x4_t inv_ramp_b = v4i(cf4.inv_ramp, cf5.inv_ramp, cf6.inv_ramp, cf7.inv_ramp); \
    const int32x4_t ar1_b = v4i(cf4.ar1, cf5.ar1, cf6.ar1, cf7.ar1); \
    const int32x4_t rst_b = v4i(cf4.rst, cf5.rst, cf6.rst, cf7.rst); \
    const int32x4_t inv_std_b = v4i(cf4.inv_std, cf5.inv_std, cf6.inv_std, cf7.inv_std); \
    const int32x4_t mean_b = v4i(cf4.mean, cf5.mean, cf6.mean, cf7.mean); \
    const int32x4_t s2c_b = v4i(cf4.s2c, cf5.s2c, cf6.s2c, cf7.s2c); \
    const int32x4_t lvb_t1 = vdupq_n_s32(LVB_T1); \
    const int32x4_t lvb_t2 = vdupq_n_s32(LVB_T2); \
    const int32x4_t lvb_t3 = vdupq_n_s32(LVB_T3); \
    const int32x4_t lvb_t4 = vdupq_n_s32(LVB_T4); \
    const int32x4_t lvb_t5 = vdupq_n_s32(LVB_T5); \
    const int32x4_t pab_t1 = vdupq_n_s32(PAB_T1); \
    const int32x4_t pab_t2 = vdupq_n_s32(PAB_T2); \
    const int32x4_t pab_t3 = vdupq_n_s32(PAB_T3); \
    const int32x4_t pab_t4 = vdupq_n_s32(PAB_T4); \
    const int32x4_t agb_max_v = vdupq_n_s32(AGB_MAX); \
    const int32x4_t agb_m_v = vdupq_n_s32(AGB_M); \
    const int32x4_t lvb_m_v = vdupq_n_s32(LVB_M); \
    const int32x4_t pab_m_v = vdupq_n_s32(PAB_M); \
    const int32x4_t pv_m_v = vdupq_n_s32(PV_M); \
    const int32x4_t s2_m_v = vdupq_n_s32(S2_M); \
    const int32x4_t zero_v = vdupq_n_s32(0); \
    const int32x4_t c127_v = vdupq_n_s32(127); \
    const int32x4_t c255_v = vdupq_n_s32(255); \
    const int32x4_t c256_v = vdupq_n_s32(256); \
    const int32x4_t c63_v = vdupq_n_s32(63); \
    const int32x4_t c8_v = vdupq_n_s32(8); \
    const int32x4_t c4_v = vdupq_n_s32(4); \
    const int32x4_t c1_v = vdupq_n_s32(1); \
    int32x4_t level_a = v4i(states[ci0].level, states[ci1].level, states[ci2].level, states[ci3].level); \
    int32x4_t prev_a = v4i(states[ci0].prev, states[ci1].prev, states[ci2].prev, states[ci3].prev); \
    int32x4_t age_a = v4i((int32_t)states[ci0].age, (int32_t)states[ci1].age, (int32_t)states[ci2].age, (int32_t)states[ci3].age); \
    int32x4_t prev_ri_a = v4i(states[ci0].prev_ri, states[ci1].prev_ri, states[ci2].prev_ri, states[ci3].prev_ri); \
    int32x4_t agb_a = zero_v; \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(1))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(2))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(3))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(4))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(8))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(16))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(32))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(64))); \
    agb_a = vminq_s32(agb_a, c8_v); \
    int32x4_t thr_a = vdupq_n_s32(128); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(64)), vdupq_n_s32(64), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(32)), vdupq_n_s32(32), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(16)), vdupq_n_s32(16), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(8)), vdupq_n_s32(8), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(4)), vdupq_n_s32(4), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(3)), vdupq_n_s32(3), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(2)), vdupq_n_s32(2), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(1)), vdupq_n_s32(1), thr_a); \
    int32x4_t agb_c0_a = vminq_s32(agb_a, agb_max_v); \
    int32x4_t ap0_a = vabsq_s32(prev_a); \
    int32x4_t pab0_a = vsubq_s32(zero_v, vcmp_ge(ap0_a, pab_t1)); \
    pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t2)); \
    if (PAB_T3 != 2147483647) pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t3)); \
    if (PAB_T4 != 2147483647) pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t4)); \
    int32x4_t pv0_a = vsubq_s32(zero_v, vcgtq_s32(zero_v, prev_a)); \
    int32x4_t ctx_base_a = vaddq_s32(vaddq_s32(vmulq_s32(agb_c0_a, agb_m_v), vmulq_s32(pab0_a, pab_m_v)), vaddq_s32(vmulq_s32(pv0_a, pv_m_v), vmulq_s32(s2c_a, s2_m_v))); \
    int32x4_t level_b = v4i(states[ci4].level, states[ci5].level, states[ci6].level, states[ci7].level); \
    int32x4_t prev_b = v4i(states[ci4].prev, states[ci5].prev, states[ci6].prev, states[ci7].prev); \
    int32x4_t age_b = v4i((int32_t)states[ci4].age, (int32_t)states[ci5].age, (int32_t)states[ci6].age, (int32_t)states[ci7].age); \
    int32x4_t prev_ri_b = v4i(states[ci4].prev_ri, states[ci5].prev_ri, states[ci6].prev_ri, states[ci7].prev_ri); \
    int32x4_t agb_b = zero_v; \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(1))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(2))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(3))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(4))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(8))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(16))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(32))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(64))); \
    agb_b = vminq_s32(agb_b, c8_v); \
    int32x4_t thr_b = vdupq_n_s32(128); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(64)), vdupq_n_s32(64), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(32)), vdupq_n_s32(32), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(16)), vdupq_n_s32(16), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(8)), vdupq_n_s32(8), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(4)), vdupq_n_s32(4), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(3)), vdupq_n_s32(3), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(2)), vdupq_n_s32(2), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(1)), vdupq_n_s32(1), thr_b); \
    int32x4_t agb_c0_b = vminq_s32(agb_b, agb_max_v); \
    int32x4_t ap0_b = vabsq_s32(prev_b); \
    int32x4_t pab0_b = vsubq_s32(zero_v, vcmp_ge(ap0_b, pab_t1)); \
    pab0_b = vsubq_s32(pab0_b, vcmp_ge(ap0_b, pab_t2)); \
    if (PAB_T3 != 2147483647) pab0_b = vsubq_s32(pab0_b, vcmp_ge(ap0_b, pab_t3)); \
    if (PAB_T4 != 2147483647) pab0_b = vsubq_s32(pab0_b, vcmp_ge(ap0_b, pab_t4)); \
    int32x4_t pv0_b = vsubq_s32(zero_v, vcgtq_s32(zero_v, prev_b)); \
    int32x4_t ctx_base_b = vaddq_s32(vaddq_s32(vmulq_s32(agb_c0_b, agb_m_v), vmulq_s32(pab0_b, pab_m_v)), vaddq_s32(vmulq_s32(pv0_b, pv_m_v), vmulq_s32(s2c_b, s2_m_v))); \
    int32_t k0b_tab[512]; \
    build_k0b(k0b_tab + 0, cf0.km, cf0.k0m); \
    build_k0b(k0b_tab + 64, cf1.km, cf1.k0m); \
    build_k0b(k0b_tab + 128, cf2.km, cf2.k0m); \
    build_k0b(k0b_tab + 192, cf3.km, cf3.k0m); \
    build_k0b(k0b_tab + 256, cf4.km, cf4.k0m); \
    build_k0b(k0b_tab + 320, cf5.km, cf5.k0m); \
    build_k0b(k0b_tab + 384, cf6.km, cf6.k0m); \
    build_k0b(k0b_tab + 448, cf7.km, cf7.k0m); \
    uint64_t i = 0; \
    while (i < m) { \
        uint32_t p0 = (uint32_t)pbp0; \
        uint32_t p1 = (uint32_t)pbp1; \
        uint32_t p2 = (uint32_t)pbp2; \
        uint32_t p3 = (uint32_t)pbp3; \
        uint32_t p4 = (uint32_t)pbp4; \
        uint32_t p5 = (uint32_t)pbp5; \
        uint32_t p6 = (uint32_t)pbp6; \
        uint32_t p7 = (uint32_t)pbp7; \
        uint64_t by0 = pbp0 >> 35; \
        uint64_t by1 = pbp1 >> 35; \
        uint64_t by2 = pbp2 >> 35; \
        uint64_t by3 = pbp3 >> 35; \
        uint64_t by4 = pbp4 >> 35; \
        uint64_t by5 = pbp5 >> 35; \
        uint64_t by6 = pbp6 >> 35; \
        uint64_t by7 = pbp7 >> 35; \
        if (p0 > clen2 || p1 > clen2 || p2 > clen2 || p3 > clen2 || p4 > clen2 || p5 > clen2 || p6 > clen2 || p7 > clen2 || by0 > clen8 || by1 > clen8 || by2 > clen8 || by3 > clen8 || by4 > clen8 || by5 > clen8 || by6 > clen8 || by7 > clen8) return 16; \
        uint64_t safe = m - i; \
        uint64_t lim; \
        lim = ((clen2 - p0) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p1) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p2) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p3) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p4) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p5) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p6) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p7) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by0) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by1) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by2) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by3) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by4) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by5) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by6) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by7) >> 3) + 1; if (lim < safe) safe = lim; \
        uint64_t i_end = i + safe; \
        while (i < i_end) { \
                int32x4_t d_v_a = vsubq_s32(vshrq_n_s32(level_a, 8), mean_a); \
                int32x4_t dn_a = vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(d_v_a), vget_low_s32(inv_std_a)), 16), vshrn_n_s64(vmull_s32(vget_high_s32(d_v_a), vget_high_s32(inv_std_a)), 16)); \
                int32x4_t lvb5_a = zero_v; \
                if (LVB_T1 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t1)); \
                if (LVB_T2 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t2)); \
                if (LVB_T3 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t3)); \
                if (LVB_T4 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t4)); \
                if (LVB_T5 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t5)); \
                int32x4_t ctx_v_a = vmlaq_s32(ctx_base_a, lvb5_a, lvb_m_v); \
                int32_t ctx0 = vgetq_lane_s32(ctx_v_a, 0); \
                int32_t ctx1 = vgetq_lane_s32(ctx_v_a, 1); \
                int32_t ctx2 = vgetq_lane_s32(ctx_v_a, 2); \
                int32_t ctx3 = vgetq_lane_s32(ctx_v_a, 3); \
                uint32_t slot0 = st0 & 8191; \
                uint32_t sym0 = clut[(uint64_t)ctx0 * 2048 + (slot0 >> 2)]; \
                uint64_t v0 = fc[(uint64_t)ctx0 * 144 + sym0]; \
                uint32_t f0 = (uint32_t)(v0 & 65535); \
                uint32_t c0 = (uint32_t)((v0 >> 16) & 65535); \
                if (__builtin_expect(slot0 - c0 >= f0, 0)) { \
                    uint32_t s2_0 = nxt[(uint64_t)ctx0 * 144 + sym0]; \
                    uint64_t v2_0 = fc[(uint64_t)ctx0 * 144 + s2_0]; \
                    uint32_t f2_0 = (uint32_t)(v2_0 & 65535), c2_0 = (uint32_t)((v2_0 >> 16) & 65535); \
                    if (slot0 - c2_0 < f2_0) { v0 = v2_0; f0 = f2_0; c0 = c2_0; } \
                    else { FcV x_; x_.v = v2_0; x_.f = f2_0; x_.c = c2_0; if (slow_walk(&x_, ctx0, slot0, s2_0, fc, nxt)) return 11; v0 = x_.v; f0 = x_.f; c0 = x_.c; } \
                } \
                uint32_t stv0 = f0 * (st0 >> 13) + slot0 - c0; \
                uint32_t wb0 = load16(comp + (uint32_t)pbp0); \
                uint32_t st1_0 = (stv0 << 8) | (wb0 & 0xff); \
                uint32_t st2_0 = (st1_0 << 8) | (wb0 >> 8); \
                uint32_t st12_0 = stv0 < 32768u ? st2_0 : st1_0; \
                st0 = stv0 < 8388608u ? st12_0 : stv0; \
                uint32_t eb0 = (uint32_t)((v0 >> 32) & 63); \
                uint64_t w0 = load64(comp + (pbp0 >> 35)); \
                uint32_t ev0 = (uint32_t)((w0 >> ((pbp0 >> 32) & 7)) & ((1ULL << eb0) - 1)); \
                pbp0 += (uint64_t)((stv0 < 8388608u) + (stv0 < 32768u)) + ((uint64_t)eb0 << 32); \
                int32_t ris0 = (int32_t)(v0 >> 48) + (int32_t)ev0; \
                int32_t ri0_0 = ((v0 >> 40) & 1) ? -ris0 : ris0; \
                uint32_t slot1 = st1 & 8191; \
                uint32_t sym1 = clut[(uint64_t)ctx1 * 2048 + (slot1 >> 2)]; \
                uint64_t v1 = fc[(uint64_t)ctx1 * 144 + sym1]; \
                uint32_t f1 = (uint32_t)(v1 & 65535); \
                uint32_t c1 = (uint32_t)((v1 >> 16) & 65535); \
                if (__builtin_expect(slot1 - c1 >= f1, 0)) { \
                    uint32_t s2_1 = nxt[(uint64_t)ctx1 * 144 + sym1]; \
                    uint64_t v2_1 = fc[(uint64_t)ctx1 * 144 + s2_1]; \
                    uint32_t f2_1 = (uint32_t)(v2_1 & 65535), c2_1 = (uint32_t)((v2_1 >> 16) & 65535); \
                    if (slot1 - c2_1 < f2_1) { v1 = v2_1; f1 = f2_1; c1 = c2_1; } \
                    else { FcV x_; x_.v = v2_1; x_.f = f2_1; x_.c = c2_1; if (slow_walk(&x_, ctx1, slot1, s2_1, fc, nxt)) return 11; v1 = x_.v; f1 = x_.f; c1 = x_.c; } \
                } \
                uint32_t stv1 = f1 * (st1 >> 13) + slot1 - c1; \
                uint32_t wb1 = load16(comp + (uint32_t)pbp1); \
                uint32_t st1_1 = (stv1 << 8) | (wb1 & 0xff); \
                uint32_t st2_1 = (st1_1 << 8) | (wb1 >> 8); \
                uint32_t st12_1 = stv1 < 32768u ? st2_1 : st1_1; \
                st1 = stv1 < 8388608u ? st12_1 : stv1; \
                uint32_t eb1 = (uint32_t)((v1 >> 32) & 63); \
                uint64_t w1 = load64(comp + (pbp1 >> 35)); \
                uint32_t ev1 = (uint32_t)((w1 >> ((pbp1 >> 32) & 7)) & ((1ULL << eb1) - 1)); \
                pbp1 += (uint64_t)((stv1 < 8388608u) + (stv1 < 32768u)) + ((uint64_t)eb1 << 32); \
                int32_t ris1 = (int32_t)(v1 >> 48) + (int32_t)ev1; \
                int32_t ri0_1 = ((v1 >> 40) & 1) ? -ris1 : ris1; \
                uint32_t slot2 = st2 & 8191; \
                uint32_t sym2 = clut[(uint64_t)ctx2 * 2048 + (slot2 >> 2)]; \
                uint64_t v2 = fc[(uint64_t)ctx2 * 144 + sym2]; \
                uint32_t f2 = (uint32_t)(v2 & 65535); \
                uint32_t c2 = (uint32_t)((v2 >> 16) & 65535); \
                if (__builtin_expect(slot2 - c2 >= f2, 0)) { \
                    uint32_t s2_2 = nxt[(uint64_t)ctx2 * 144 + sym2]; \
                    uint64_t v2_2 = fc[(uint64_t)ctx2 * 144 + s2_2]; \
                    uint32_t f2_2 = (uint32_t)(v2_2 & 65535), c2_2 = (uint32_t)((v2_2 >> 16) & 65535); \
                    if (slot2 - c2_2 < f2_2) { v2 = v2_2; f2 = f2_2; c2 = c2_2; } \
                    else { FcV x_; x_.v = v2_2; x_.f = f2_2; x_.c = c2_2; if (slow_walk(&x_, ctx2, slot2, s2_2, fc, nxt)) return 11; v2 = x_.v; f2 = x_.f; c2 = x_.c; } \
                } \
                uint32_t stv2 = f2 * (st2 >> 13) + slot2 - c2; \
                uint32_t wb2 = load16(comp + (uint32_t)pbp2); \
                uint32_t st1_2 = (stv2 << 8) | (wb2 & 0xff); \
                uint32_t st2_2 = (st1_2 << 8) | (wb2 >> 8); \
                uint32_t st12_2 = stv2 < 32768u ? st2_2 : st1_2; \
                st2 = stv2 < 8388608u ? st12_2 : stv2; \
                uint32_t eb2 = (uint32_t)((v2 >> 32) & 63); \
                uint64_t w2 = load64(comp + (pbp2 >> 35)); \
                uint32_t ev2 = (uint32_t)((w2 >> ((pbp2 >> 32) & 7)) & ((1ULL << eb2) - 1)); \
                pbp2 += (uint64_t)((stv2 < 8388608u) + (stv2 < 32768u)) + ((uint64_t)eb2 << 32); \
                int32_t ris2 = (int32_t)(v2 >> 48) + (int32_t)ev2; \
                int32_t ri0_2 = ((v2 >> 40) & 1) ? -ris2 : ris2; \
                uint32_t slot3 = st3 & 8191; \
                uint32_t sym3 = clut[(uint64_t)ctx3 * 2048 + (slot3 >> 2)]; \
                uint64_t v3 = fc[(uint64_t)ctx3 * 144 + sym3]; \
                uint32_t f3 = (uint32_t)(v3 & 65535); \
                uint32_t c3 = (uint32_t)((v3 >> 16) & 65535); \
                if (__builtin_expect(slot3 - c3 >= f3, 0)) { \
                    uint32_t s2_3 = nxt[(uint64_t)ctx3 * 144 + sym3]; \
                    uint64_t v2_3 = fc[(uint64_t)ctx3 * 144 + s2_3]; \
                    uint32_t f2_3 = (uint32_t)(v2_3 & 65535), c2_3 = (uint32_t)((v2_3 >> 16) & 65535); \
                    if (slot3 - c2_3 < f2_3) { v3 = v2_3; f3 = f2_3; c3 = c2_3; } \
                    else { FcV x_; x_.v = v2_3; x_.f = f2_3; x_.c = c2_3; if (slow_walk(&x_, ctx3, slot3, s2_3, fc, nxt)) return 11; v3 = x_.v; f3 = x_.f; c3 = x_.c; } \
                } \
                uint32_t stv3 = f3 * (st3 >> 13) + slot3 - c3; \
                uint32_t wb3 = load16(comp + (uint32_t)pbp3); \
                uint32_t st1_3 = (stv3 << 8) | (wb3 & 0xff); \
                uint32_t st2_3 = (st1_3 << 8) | (wb3 >> 8); \
                uint32_t st12_3 = stv3 < 32768u ? st2_3 : st1_3; \
                st3 = stv3 < 8388608u ? st12_3 : stv3; \
                uint32_t eb3 = (uint32_t)((v3 >> 32) & 63); \
                uint64_t w3 = load64(comp + (pbp3 >> 35)); \
                uint32_t ev3 = (uint32_t)((w3 >> ((pbp3 >> 32) & 7)) & ((1ULL << eb3) - 1)); \
                pbp3 += (uint64_t)((stv3 < 8388608u) + (stv3 < 32768u)) + ((uint64_t)eb3 << 32); \
                int32_t ris3 = (int32_t)(v3 >> 48) + (int32_t)ev3; \
                int32_t ri0_3 = ((v3 >> 40) & 1) ? -ris3 : ris3; \
                int32x4_t ri0_v_a = vsetq_lane_s32(ri0_0, vsetq_lane_s32(ri0_1, vsetq_lane_s32(ri0_2, vsetq_lane_s32(ri0_3, zero_v, 3), 2), 1), 0); \
                int32x4_t ri_v_a = vaddq_s32(ri0_v_a, vshrq_n_s32(vmulq_s32(prev_ri_a, ar1_a), 8)); \
                int32x4_t round_v_a = vshrq_n_s32(vaddq_s32(level_a, c127_v), 8); \
                int32x4_t x_v_a = vaddq_s32(round_v_a, ri_v_a); \
                store16(dst + at0, vgetq_lane_s32(x_v_a, 0)); \
                store16(dst + at1, vgetq_lane_s32(x_v_a, 1)); \
                store16(dst + at2, vgetq_lane_s32(x_v_a, 2)); \
                store16(dst + at3, vgetq_lane_s32(x_v_a, 3)); \
                at0 += 2; \
                at1 += 2; \
                at2 += 2; \
                at3 += 2; \
                int32x4_t a_v_a = vabsq_s32(ri_v_a); \
                int32x4_t w0_v_a = vshrq_n_s32(vmulq_s32(vsubq_s32(a_v_a, vsubq_s32(T_a, ramp_a)), inv_ramp_a), 8); \
                int32x4_t w_v_a = vbslq_s32(vreinterpretq_u32_s32(vcgeq_s32(a_v_a, vaddq_s32(T_a, ramp_a))), c256_v, vmaxq_s32(w0_v_a, zero_v)); \
                int32x4_t agc_a = vminq_s32(age_a, c63_v); \
                int32x4_t k0b_v_a = v4i(k0b_tab[0*64 + (vgetq_lane_s32(agc_a, 0) & 63)], k0b_tab[1*64 + (vgetq_lane_s32(agc_a, 1) & 63)], k0b_tab[2*64 + (vgetq_lane_s32(agc_a, 2) & 63)], k0b_tab[3*64 + (vgetq_lane_s32(agc_a, 3) & 63)]); \
                int32x4_t lvl_u_a = vaddq_s32(level_a, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(ri_v_a), vget_low_s32(k0b_v_a)), 8), vshrn_n_s64(vmull_high_s32(ri_v_a, k0b_v_a), 8))); \
                int32x4_t diff_a = vsubq_s32(vshlq_n_s32(x_v_a, 8), lvl_u_a); \
                int32x4_t level_new_a = vaddq_s32(lvl_u_a, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(w_v_a), vget_low_s32(diff_a)), 8), vshrn_n_s64(vmull_high_s32(w_v_a, diff_a), 8))); \
                uint32x4_t reset_a = vcgtq_s32(w_v_a, rst_a); \
                int32x4_t age_new_a = vbslq_s32(reset_a, zero_v, vaddq_s32(age_a, c1_v)); \
                uint32x4_t hit_a = vcgeq_s32(age_new_a, thr_a); \
                int32x4_t agb_inc_a = vminq_s32(vbslq_s32(hit_a, vaddq_s32(agb_a, c1_v), agb_a), c8_v); \
                int32x4_t thr_next_a = vbslq_s32(vcltq_s32(thr_a, c4_v), vaddq_s32(thr_a, c1_v), vshlq_n_s32(thr_a, 1)); \
                int32x4_t thr_upd_a = vbslq_s32(hit_a, thr_next_a, thr_a); \
                agb_a = vbslq_s32(reset_a, zero_v, agb_inc_a); \
                thr_a = vbslq_s32(reset_a, c1_v, thr_upd_a); \
                age_a = age_new_a; \
                prev_a = ri_v_a; \
                prev_ri_a = ri_v_a; \
                level_a = level_new_a; \
                int32x4_t agb_c_a = vminq_s32(agb_a, agb_max_v); \
                int32x4_t ap_v_a = vabsq_s32(ri_v_a); \
                int32x4_t pab_v_a = vsubq_s32(zero_v, vcmp_ge(ap_v_a, pab_t1)); \
                pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t2)); \
                if (PAB_T3 != 2147483647) pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t3)); \
                if (PAB_T4 != 2147483647) pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t4)); \
                int32x4_t pv_v_a = vsubq_s32(zero_v, vcgtq_s32(zero_v, ri_v_a)); \
                ctx_base_a = vaddq_s32(vaddq_s32(vmulq_s32(agb_c_a, agb_m_v), vmulq_s32(pab_v_a, pab_m_v)), vaddq_s32(vmulq_s32(pv_v_a, pv_m_v), vmulq_s32(s2c_a, s2_m_v))); \
                int32x4_t d_v_b = vsubq_s32(vshrq_n_s32(level_b, 8), mean_b); \
                int32x4_t dn_b = vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(d_v_b), vget_low_s32(inv_std_b)), 16), vshrn_n_s64(vmull_s32(vget_high_s32(d_v_b), vget_high_s32(inv_std_b)), 16)); \
                int32x4_t lvb5_b = zero_v; \
                if (LVB_T1 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t1)); \
                if (LVB_T2 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t2)); \
                if (LVB_T3 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t3)); \
                if (LVB_T4 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t4)); \
                if (LVB_T5 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t5)); \
                int32x4_t ctx_v_b = vmlaq_s32(ctx_base_b, lvb5_b, lvb_m_v); \
                int32_t ctx4 = vgetq_lane_s32(ctx_v_b, 0); \
                int32_t ctx5 = vgetq_lane_s32(ctx_v_b, 1); \
                int32_t ctx6 = vgetq_lane_s32(ctx_v_b, 2); \
                int32_t ctx7 = vgetq_lane_s32(ctx_v_b, 3); \
                uint32_t slot4 = st4 & 8191; \
                uint32_t sym4 = clut[(uint64_t)ctx4 * 2048 + (slot4 >> 2)]; \
                uint64_t v4 = fc[(uint64_t)ctx4 * 144 + sym4]; \
                uint32_t f4 = (uint32_t)(v4 & 65535); \
                uint32_t c4 = (uint32_t)((v4 >> 16) & 65535); \
                if (__builtin_expect(slot4 - c4 >= f4, 0)) { \
                    uint32_t s2_4 = nxt[(uint64_t)ctx4 * 144 + sym4]; \
                    uint64_t v2_4 = fc[(uint64_t)ctx4 * 144 + s2_4]; \
                    uint32_t f2_4 = (uint32_t)(v2_4 & 65535), c2_4 = (uint32_t)((v2_4 >> 16) & 65535); \
                    if (slot4 - c2_4 < f2_4) { v4 = v2_4; f4 = f2_4; c4 = c2_4; } \
                    else { FcV x_; x_.v = v2_4; x_.f = f2_4; x_.c = c2_4; if (slow_walk(&x_, ctx4, slot4, s2_4, fc, nxt)) return 11; v4 = x_.v; f4 = x_.f; c4 = x_.c; } \
                } \
                uint32_t stv4 = f4 * (st4 >> 13) + slot4 - c4; \
                uint32_t wb4 = load16(comp + (uint32_t)pbp4); \
                uint32_t st1_4 = (stv4 << 8) | (wb4 & 0xff); \
                uint32_t st2_4 = (st1_4 << 8) | (wb4 >> 8); \
                uint32_t st12_4 = stv4 < 32768u ? st2_4 : st1_4; \
                st4 = stv4 < 8388608u ? st12_4 : stv4; \
                uint32_t eb4 = (uint32_t)((v4 >> 32) & 63); \
                uint64_t w4 = load64(comp + (pbp4 >> 35)); \
                uint32_t ev4 = (uint32_t)((w4 >> ((pbp4 >> 32) & 7)) & ((1ULL << eb4) - 1)); \
                pbp4 += (uint64_t)((stv4 < 8388608u) + (stv4 < 32768u)) + ((uint64_t)eb4 << 32); \
                int32_t ris4 = (int32_t)(v4 >> 48) + (int32_t)ev4; \
                int32_t ri0_4 = ((v4 >> 40) & 1) ? -ris4 : ris4; \
                uint32_t slot5 = st5 & 8191; \
                uint32_t sym5 = clut[(uint64_t)ctx5 * 2048 + (slot5 >> 2)]; \
                uint64_t v5 = fc[(uint64_t)ctx5 * 144 + sym5]; \
                uint32_t f5 = (uint32_t)(v5 & 65535); \
                uint32_t c5 = (uint32_t)((v5 >> 16) & 65535); \
                if (__builtin_expect(slot5 - c5 >= f5, 0)) { \
                    uint32_t s2_5 = nxt[(uint64_t)ctx5 * 144 + sym5]; \
                    uint64_t v2_5 = fc[(uint64_t)ctx5 * 144 + s2_5]; \
                    uint32_t f2_5 = (uint32_t)(v2_5 & 65535), c2_5 = (uint32_t)((v2_5 >> 16) & 65535); \
                    if (slot5 - c2_5 < f2_5) { v5 = v2_5; f5 = f2_5; c5 = c2_5; } \
                    else { FcV x_; x_.v = v2_5; x_.f = f2_5; x_.c = c2_5; if (slow_walk(&x_, ctx5, slot5, s2_5, fc, nxt)) return 11; v5 = x_.v; f5 = x_.f; c5 = x_.c; } \
                } \
                uint32_t stv5 = f5 * (st5 >> 13) + slot5 - c5; \
                uint32_t wb5 = load16(comp + (uint32_t)pbp5); \
                uint32_t st1_5 = (stv5 << 8) | (wb5 & 0xff); \
                uint32_t st2_5 = (st1_5 << 8) | (wb5 >> 8); \
                uint32_t st12_5 = stv5 < 32768u ? st2_5 : st1_5; \
                st5 = stv5 < 8388608u ? st12_5 : stv5; \
                uint32_t eb5 = (uint32_t)((v5 >> 32) & 63); \
                uint64_t w5 = load64(comp + (pbp5 >> 35)); \
                uint32_t ev5 = (uint32_t)((w5 >> ((pbp5 >> 32) & 7)) & ((1ULL << eb5) - 1)); \
                pbp5 += (uint64_t)((stv5 < 8388608u) + (stv5 < 32768u)) + ((uint64_t)eb5 << 32); \
                int32_t ris5 = (int32_t)(v5 >> 48) + (int32_t)ev5; \
                int32_t ri0_5 = ((v5 >> 40) & 1) ? -ris5 : ris5; \
                uint32_t slot6 = st6 & 8191; \
                uint32_t sym6 = clut[(uint64_t)ctx6 * 2048 + (slot6 >> 2)]; \
                uint64_t v6 = fc[(uint64_t)ctx6 * 144 + sym6]; \
                uint32_t f6 = (uint32_t)(v6 & 65535); \
                uint32_t c6 = (uint32_t)((v6 >> 16) & 65535); \
                if (__builtin_expect(slot6 - c6 >= f6, 0)) { \
                    uint32_t s2_6 = nxt[(uint64_t)ctx6 * 144 + sym6]; \
                    uint64_t v2_6 = fc[(uint64_t)ctx6 * 144 + s2_6]; \
                    uint32_t f2_6 = (uint32_t)(v2_6 & 65535), c2_6 = (uint32_t)((v2_6 >> 16) & 65535); \
                    if (slot6 - c2_6 < f2_6) { v6 = v2_6; f6 = f2_6; c6 = c2_6; } \
                    else { FcV x_; x_.v = v2_6; x_.f = f2_6; x_.c = c2_6; if (slow_walk(&x_, ctx6, slot6, s2_6, fc, nxt)) return 11; v6 = x_.v; f6 = x_.f; c6 = x_.c; } \
                } \
                uint32_t stv6 = f6 * (st6 >> 13) + slot6 - c6; \
                uint32_t wb6 = load16(comp + (uint32_t)pbp6); \
                uint32_t st1_6 = (stv6 << 8) | (wb6 & 0xff); \
                uint32_t st2_6 = (st1_6 << 8) | (wb6 >> 8); \
                uint32_t st12_6 = stv6 < 32768u ? st2_6 : st1_6; \
                st6 = stv6 < 8388608u ? st12_6 : stv6; \
                uint32_t eb6 = (uint32_t)((v6 >> 32) & 63); \
                uint64_t w6 = load64(comp + (pbp6 >> 35)); \
                uint32_t ev6 = (uint32_t)((w6 >> ((pbp6 >> 32) & 7)) & ((1ULL << eb6) - 1)); \
                pbp6 += (uint64_t)((stv6 < 8388608u) + (stv6 < 32768u)) + ((uint64_t)eb6 << 32); \
                int32_t ris6 = (int32_t)(v6 >> 48) + (int32_t)ev6; \
                int32_t ri0_6 = ((v6 >> 40) & 1) ? -ris6 : ris6; \
                uint32_t slot7 = st7 & 8191; \
                uint32_t sym7 = clut[(uint64_t)ctx7 * 2048 + (slot7 >> 2)]; \
                uint64_t v7 = fc[(uint64_t)ctx7 * 144 + sym7]; \
                uint32_t f7 = (uint32_t)(v7 & 65535); \
                uint32_t c7 = (uint32_t)((v7 >> 16) & 65535); \
                if (__builtin_expect(slot7 - c7 >= f7, 0)) { \
                    uint32_t s2_7 = nxt[(uint64_t)ctx7 * 144 + sym7]; \
                    uint64_t v2_7 = fc[(uint64_t)ctx7 * 144 + s2_7]; \
                    uint32_t f2_7 = (uint32_t)(v2_7 & 65535), c2_7 = (uint32_t)((v2_7 >> 16) & 65535); \
                    if (slot7 - c2_7 < f2_7) { v7 = v2_7; f7 = f2_7; c7 = c2_7; } \
                    else { FcV x_; x_.v = v2_7; x_.f = f2_7; x_.c = c2_7; if (slow_walk(&x_, ctx7, slot7, s2_7, fc, nxt)) return 11; v7 = x_.v; f7 = x_.f; c7 = x_.c; } \
                } \
                uint32_t stv7 = f7 * (st7 >> 13) + slot7 - c7; \
                uint32_t wb7 = load16(comp + (uint32_t)pbp7); \
                uint32_t st1_7 = (stv7 << 8) | (wb7 & 0xff); \
                uint32_t st2_7 = (st1_7 << 8) | (wb7 >> 8); \
                uint32_t st12_7 = stv7 < 32768u ? st2_7 : st1_7; \
                st7 = stv7 < 8388608u ? st12_7 : stv7; \
                uint32_t eb7 = (uint32_t)((v7 >> 32) & 63); \
                uint64_t w7 = load64(comp + (pbp7 >> 35)); \
                uint32_t ev7 = (uint32_t)((w7 >> ((pbp7 >> 32) & 7)) & ((1ULL << eb7) - 1)); \
                pbp7 += (uint64_t)((stv7 < 8388608u) + (stv7 < 32768u)) + ((uint64_t)eb7 << 32); \
                int32_t ris7 = (int32_t)(v7 >> 48) + (int32_t)ev7; \
                int32_t ri0_7 = ((v7 >> 40) & 1) ? -ris7 : ris7; \
                int32x4_t ri0_v_b = vsetq_lane_s32(ri0_4, vsetq_lane_s32(ri0_5, vsetq_lane_s32(ri0_6, vsetq_lane_s32(ri0_7, zero_v, 3), 2), 1), 0); \
                int32x4_t ri_v_b = vaddq_s32(ri0_v_b, vshrq_n_s32(vmulq_s32(prev_ri_b, ar1_b), 8)); \
                int32x4_t round_v_b = vshrq_n_s32(vaddq_s32(level_b, c127_v), 8); \
                int32x4_t x_v_b = vaddq_s32(round_v_b, ri_v_b); \
                store16(dst + at4, vgetq_lane_s32(x_v_b, 0)); \
                store16(dst + at5, vgetq_lane_s32(x_v_b, 1)); \
                store16(dst + at6, vgetq_lane_s32(x_v_b, 2)); \
                store16(dst + at7, vgetq_lane_s32(x_v_b, 3)); \
                at4 += 2; \
                at5 += 2; \
                at6 += 2; \
                at7 += 2; \
                int32x4_t a_v_b = vabsq_s32(ri_v_b); \
                int32x4_t w0_v_b = vshrq_n_s32(vmulq_s32(vsubq_s32(a_v_b, vsubq_s32(T_b, ramp_b)), inv_ramp_b), 8); \
                int32x4_t w_v_b = vbslq_s32(vreinterpretq_u32_s32(vcgeq_s32(a_v_b, vaddq_s32(T_b, ramp_b))), c256_v, vmaxq_s32(w0_v_b, zero_v)); \
                int32x4_t agc_b = vminq_s32(age_b, c63_v); \
                int32x4_t k0b_v_b = v4i(k0b_tab[4*64 + (vgetq_lane_s32(agc_b, 0) & 63)], k0b_tab[5*64 + (vgetq_lane_s32(agc_b, 1) & 63)], k0b_tab[6*64 + (vgetq_lane_s32(agc_b, 2) & 63)], k0b_tab[7*64 + (vgetq_lane_s32(agc_b, 3) & 63)]); \
                int32x4_t lvl_u_b = vaddq_s32(level_b, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(ri_v_b), vget_low_s32(k0b_v_b)), 8), vshrn_n_s64(vmull_high_s32(ri_v_b, k0b_v_b), 8))); \
                int32x4_t diff_b = vsubq_s32(vshlq_n_s32(x_v_b, 8), lvl_u_b); \
                int32x4_t level_new_b = vaddq_s32(lvl_u_b, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(w_v_b), vget_low_s32(diff_b)), 8), vshrn_n_s64(vmull_high_s32(w_v_b, diff_b), 8))); \
                uint32x4_t reset_b = vcgtq_s32(w_v_b, rst_b); \
                int32x4_t age_new_b = vbslq_s32(reset_b, zero_v, vaddq_s32(age_b, c1_v)); \
                uint32x4_t hit_b = vcgeq_s32(age_new_b, thr_b); \
                int32x4_t agb_inc_b = vminq_s32(vbslq_s32(hit_b, vaddq_s32(agb_b, c1_v), agb_b), c8_v); \
                int32x4_t thr_next_b = vbslq_s32(vcltq_s32(thr_b, c4_v), vaddq_s32(thr_b, c1_v), vshlq_n_s32(thr_b, 1)); \
                int32x4_t thr_upd_b = vbslq_s32(hit_b, thr_next_b, thr_b); \
                agb_b = vbslq_s32(reset_b, zero_v, agb_inc_b); \
                thr_b = vbslq_s32(reset_b, c1_v, thr_upd_b); \
                age_b = age_new_b; \
                prev_b = ri_v_b; \
                prev_ri_b = ri_v_b; \
                level_b = level_new_b; \
                int32x4_t agb_c_b = vminq_s32(agb_b, agb_max_v); \
                int32x4_t ap_v_b = vabsq_s32(ri_v_b); \
                int32x4_t pab_v_b = vsubq_s32(zero_v, vcmp_ge(ap_v_b, pab_t1)); \
                pab_v_b = vsubq_s32(pab_v_b, vcmp_ge(ap_v_b, pab_t2)); \
                if (PAB_T3 != 2147483647) pab_v_b = vsubq_s32(pab_v_b, vcmp_ge(ap_v_b, pab_t3)); \
                if (PAB_T4 != 2147483647) pab_v_b = vsubq_s32(pab_v_b, vcmp_ge(ap_v_b, pab_t4)); \
                int32x4_t pv_v_b = vsubq_s32(zero_v, vcgtq_s32(zero_v, ri_v_b)); \
                ctx_base_b = vaddq_s32(vaddq_s32(vmulq_s32(agb_c_b, agb_m_v), vmulq_s32(pab_v_b, pab_m_v)), vaddq_s32(vmulq_s32(pv_v_b, pv_m_v), vmulq_s32(s2c_b, s2_m_v))); \
            i++; \
        } \
    } \
    int32_t level_arr[8], prev_arr[8], age_arr[8], pri_arr[8]; \
    vst1q_s32(level_arr + 0, level_a); vst1q_s32(prev_arr + 0, prev_a); vst1q_s32(age_arr + 0, age_a); vst1q_s32(pri_arr + 0, prev_ri_a); \
    vst1q_s32(level_arr + 4, level_b); vst1q_s32(prev_arr + 4, prev_b); vst1q_s32(age_arr + 4, age_b); vst1q_s32(pri_arr + 4, prev_ri_b); \
    { ScmLaneState *s_ = &states[ci0]; s_->st = st0; s_->pbp = pbp0; s_->at = at0; s_->rem = rem0 - m; s_->level = level_arr[0]; s_->prev = prev_arr[0]; s_->age = (uint32_t)age_arr[0]; s_->prev_ri = pri_arr[0]; } \
    { ScmLaneState *s_ = &states[ci1]; s_->st = st1; s_->pbp = pbp1; s_->at = at1; s_->rem = rem1 - m; s_->level = level_arr[1]; s_->prev = prev_arr[1]; s_->age = (uint32_t)age_arr[1]; s_->prev_ri = pri_arr[1]; } \
    { ScmLaneState *s_ = &states[ci2]; s_->st = st2; s_->pbp = pbp2; s_->at = at2; s_->rem = rem2 - m; s_->level = level_arr[2]; s_->prev = prev_arr[2]; s_->age = (uint32_t)age_arr[2]; s_->prev_ri = pri_arr[2]; } \
    { ScmLaneState *s_ = &states[ci3]; s_->st = st3; s_->pbp = pbp3; s_->at = at3; s_->rem = rem3 - m; s_->level = level_arr[3]; s_->prev = prev_arr[3]; s_->age = (uint32_t)age_arr[3]; s_->prev_ri = pri_arr[3]; } \
    { ScmLaneState *s_ = &states[ci4]; s_->st = st4; s_->pbp = pbp4; s_->at = at4; s_->rem = rem4 - m; s_->level = level_arr[4]; s_->prev = prev_arr[4]; s_->age = (uint32_t)age_arr[4]; s_->prev_ri = pri_arr[4]; } \
    { ScmLaneState *s_ = &states[ci5]; s_->st = st5; s_->pbp = pbp5; s_->at = at5; s_->rem = rem5 - m; s_->level = level_arr[5]; s_->prev = prev_arr[5]; s_->age = (uint32_t)age_arr[5]; s_->prev_ri = pri_arr[5]; } \
    { ScmLaneState *s_ = &states[ci6]; s_->st = st6; s_->pbp = pbp6; s_->at = at6; s_->rem = rem6 - m; s_->level = level_arr[6]; s_->prev = prev_arr[6]; s_->age = (uint32_t)age_arr[6]; s_->prev_ri = pri_arr[6]; } \
    { ScmLaneState *s_ = &states[ci7]; s_->st = st7; s_->pbp = pbp7; s_->at = at7; s_->rem = rem7 - m; s_->level = level_arr[7]; s_->prev = prev_arr[7]; s_->age = (uint32_t)age_arr[7]; s_->prev_ri = pri_arr[7]; } \
    return 0; \
}

#define DEFINE_G8S(NAME, MODE, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4) \
    DEFINE_G8S_BODY(NAME, MODE, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4)

#define DEFINE_G4S_BODY(NAME, MODE, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4) \
static int NAME(const uint8_t *restrict comp, uint64_t comp_len, \
                const uint64_t *restrict fc, const uint8_t *restrict clut, const uint8_t *restrict nxt, \
                const ScmChunk *restrict chunks, const ScmParams *restrict params, const uint8_t *restrict cfgs, \
                uint8_t *restrict dst, uint64_t dst_len, \
                uint32_t ci0, uint32_t ci1, uint32_t ci2, uint32_t ci3, uint32_t nctx, ScmLaneState *restrict states) { \
    const uint64_t *restrict merged = 0; (void)merged; (void)nctx; \
    const ScmChunk *ch0 = &chunks[ci0]; \
    const ScmChunk *ch1 = &chunks[ci1]; \
    const ScmChunk *ch2 = &chunks[ci2]; \
    const ScmChunk *ch3 = &chunks[ci3]; \
    LaneCfg cf0, cf1, cf2, cf3; \
    lane_cfg(ch0, params, cfgs, &cf0); \
    lane_cfg(ch1, params, cfgs, &cf1); \
    lane_cfg(ch2, params, cfgs, &cf2); \
    lane_cfg(ch3, params, cfgs, &cf3); \
    uint64_t m = states[ci0].rem; \
    if (states[ci1].rem < m) m = states[ci1].rem; \
    if (states[ci2].rem < m) m = states[ci2].rem; \
    if (states[ci3].rem < m) m = states[ci3].rem; \
    if (m == 0) return 0; \
    uint64_t rem0 = states[ci0].rem; \
    uint64_t rem1 = states[ci1].rem; \
    uint64_t rem2 = states[ci2].rem; \
    uint64_t rem3 = states[ci3].rem; \
    if (states[ci0].at + 2 * m > dst_len || states[ci1].at + 2 * m > dst_len || states[ci2].at + 2 * m > dst_len || states[ci3].at + 2 * m > dst_len) return 1; \
    uint32_t st0 = states[ci0].st; \
    uint32_t st1 = states[ci1].st; \
    uint32_t st2 = states[ci2].st; \
    uint32_t st3 = states[ci3].st; \
    uint64_t pbp0 = states[ci0].pbp; \
    uint64_t pbp1 = states[ci1].pbp; \
    uint64_t pbp2 = states[ci2].pbp; \
    uint64_t pbp3 = states[ci3].pbp; \
    uint64_t at0 = states[ci0].at; \
    uint64_t at1 = states[ci1].at; \
    uint64_t at2 = states[ci2].at; \
    uint64_t at3 = states[ci3].at; \
    if (comp_len < 8 || comp_len > 0x7FFFFFFFu) return 1; \
    uint64_t clen2 = comp_len - 2, clen8 = comp_len - 8; \
    const int32x4_t T_a = v4i(cf0.T, cf1.T, cf2.T, cf3.T); \
    const int32x4_t ramp_a = v4i(cf0.ramp, cf1.ramp, cf2.ramp, cf3.ramp); \
    const int32x4_t inv_ramp_a = v4i(cf0.inv_ramp, cf1.inv_ramp, cf2.inv_ramp, cf3.inv_ramp); \
    const int32x4_t ar1_a = v4i(cf0.ar1, cf1.ar1, cf2.ar1, cf3.ar1); \
    const int32x4_t rst_a = v4i(cf0.rst, cf1.rst, cf2.rst, cf3.rst); \
    const int32x4_t inv_std_a = v4i(cf0.inv_std, cf1.inv_std, cf2.inv_std, cf3.inv_std); \
    const int32x4_t mean_a = v4i(cf0.mean, cf1.mean, cf2.mean, cf3.mean); \
    const int32x4_t s2c_a = v4i(cf0.s2c, cf1.s2c, cf2.s2c, cf3.s2c); \
    const int32x4_t lvb_t1 = vdupq_n_s32(LVB_T1); \
    const int32x4_t lvb_t2 = vdupq_n_s32(LVB_T2); \
    const int32x4_t lvb_t3 = vdupq_n_s32(LVB_T3); \
    const int32x4_t lvb_t4 = vdupq_n_s32(LVB_T4); \
    const int32x4_t lvb_t5 = vdupq_n_s32(LVB_T5); \
    const int32x4_t pab_t1 = vdupq_n_s32(PAB_T1); \
    const int32x4_t pab_t2 = vdupq_n_s32(PAB_T2); \
    const int32x4_t pab_t3 = vdupq_n_s32(PAB_T3); \
    const int32x4_t pab_t4 = vdupq_n_s32(PAB_T4); \
    const int32x4_t agb_max_v = vdupq_n_s32(AGB_MAX); \
    const int32x4_t agb_m_v = vdupq_n_s32(AGB_M); \
    const int32x4_t lvb_m_v = vdupq_n_s32(LVB_M); \
    const int32x4_t pab_m_v = vdupq_n_s32(PAB_M); \
    const int32x4_t pv_m_v = vdupq_n_s32(PV_M); \
    const int32x4_t s2_m_v = vdupq_n_s32(S2_M); \
    const int32x4_t zero_v = vdupq_n_s32(0); \
    const int32x4_t c127_v = vdupq_n_s32(127); \
    const int32x4_t c255_v = vdupq_n_s32(255); \
    const int32x4_t c256_v = vdupq_n_s32(256); \
    const int32x4_t c63_v = vdupq_n_s32(63); \
    const int32x4_t c8_v = vdupq_n_s32(8); \
    const int32x4_t c4_v = vdupq_n_s32(4); \
    const int32x4_t c1_v = vdupq_n_s32(1); \
    int32x4_t level_a = v4i(states[ci0].level, states[ci1].level, states[ci2].level, states[ci3].level); \
    int32x4_t prev_a = v4i(states[ci0].prev, states[ci1].prev, states[ci2].prev, states[ci3].prev); \
    int32x4_t age_a = v4i((int32_t)states[ci0].age, (int32_t)states[ci1].age, (int32_t)states[ci2].age, (int32_t)states[ci3].age); \
    int32x4_t prev_ri_a = v4i(states[ci0].prev_ri, states[ci1].prev_ri, states[ci2].prev_ri, states[ci3].prev_ri); \
    int32x4_t agb_a = zero_v; \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(1))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(2))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(3))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(4))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(8))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(16))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(32))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(64))); \
    agb_a = vminq_s32(agb_a, c8_v); \
    int32x4_t thr_a = vdupq_n_s32(128); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(64)), vdupq_n_s32(64), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(32)), vdupq_n_s32(32), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(16)), vdupq_n_s32(16), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(8)), vdupq_n_s32(8), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(4)), vdupq_n_s32(4), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(3)), vdupq_n_s32(3), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(2)), vdupq_n_s32(2), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(1)), vdupq_n_s32(1), thr_a); \
    int32x4_t agb_c0_a = vminq_s32(agb_a, agb_max_v); \
    int32x4_t ap0_a = vabsq_s32(prev_a); \
    int32x4_t pab0_a = vsubq_s32(zero_v, vcmp_ge(ap0_a, pab_t1)); \
    pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t2)); \
    if (PAB_T3 != 2147483647) pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t3)); \
    if (PAB_T4 != 2147483647) pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t4)); \
    int32x4_t pv0_a = vsubq_s32(zero_v, vcgtq_s32(zero_v, prev_a)); \
    int32x4_t ctx_base_a = vaddq_s32(vaddq_s32(vmulq_s32(agb_c0_a, agb_m_v), vmulq_s32(pab0_a, pab_m_v)), vaddq_s32(vmulq_s32(pv0_a, pv_m_v), vmulq_s32(s2c_a, s2_m_v))); \
    int32_t k0b_tab[256]; \
    build_k0b(k0b_tab + 0, cf0.km, cf0.k0m); \
    build_k0b(k0b_tab + 64, cf1.km, cf1.k0m); \
    build_k0b(k0b_tab + 128, cf2.km, cf2.k0m); \
    build_k0b(k0b_tab + 192, cf3.km, cf3.k0m); \
    uint64_t i = 0; \
    while (i < m) { \
        uint32_t p0 = (uint32_t)pbp0; \
        uint32_t p1 = (uint32_t)pbp1; \
        uint32_t p2 = (uint32_t)pbp2; \
        uint32_t p3 = (uint32_t)pbp3; \
        uint64_t by0 = pbp0 >> 35; \
        uint64_t by1 = pbp1 >> 35; \
        uint64_t by2 = pbp2 >> 35; \
        uint64_t by3 = pbp3 >> 35; \
        if (p0 > clen2 || p1 > clen2 || p2 > clen2 || p3 > clen2 || by0 > clen8 || by1 > clen8 || by2 > clen8 || by3 > clen8) return 16; \
        uint64_t safe = m - i; \
        uint64_t lim; \
        lim = ((clen2 - p0) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p1) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p2) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p3) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by0) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by1) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by2) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by3) >> 3) + 1; if (lim < safe) safe = lim; \
        uint64_t i_end = i + safe; \
        while (i < i_end) { \
                int32x4_t d_v_a = vsubq_s32(vshrq_n_s32(level_a, 8), mean_a); \
                int32x4_t dn_a = vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(d_v_a), vget_low_s32(inv_std_a)), 16), vshrn_n_s64(vmull_s32(vget_high_s32(d_v_a), vget_high_s32(inv_std_a)), 16)); \
                int32x4_t lvb5_a = zero_v; \
                if (LVB_T1 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t1)); \
                if (LVB_T2 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t2)); \
                if (LVB_T3 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t3)); \
                if (LVB_T4 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t4)); \
                if (LVB_T5 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t5)); \
                int32x4_t ctx_v_a = vmlaq_s32(ctx_base_a, lvb5_a, lvb_m_v); \
                int32_t ctx0 = vgetq_lane_s32(ctx_v_a, 0); \
                int32_t ctx1 = vgetq_lane_s32(ctx_v_a, 1); \
                int32_t ctx2 = vgetq_lane_s32(ctx_v_a, 2); \
                int32_t ctx3 = vgetq_lane_s32(ctx_v_a, 3); \
                uint32_t slot0 = st0 & 8191; \
                uint32_t sym0 = clut[(uint64_t)ctx0 * 2048 + (slot0 >> 2)]; \
                uint64_t v0 = fc[(uint64_t)ctx0 * 144 + sym0]; \
                uint32_t f0 = (uint32_t)(v0 & 65535); \
                uint32_t c0 = (uint32_t)((v0 >> 16) & 65535); \
                if (__builtin_expect(slot0 - c0 >= f0, 0)) { \
                    uint32_t s2_0 = nxt[(uint64_t)ctx0 * 144 + sym0]; \
                    uint64_t v2_0 = fc[(uint64_t)ctx0 * 144 + s2_0]; \
                    uint32_t f2_0 = (uint32_t)(v2_0 & 65535), c2_0 = (uint32_t)((v2_0 >> 16) & 65535); \
                    if (slot0 - c2_0 < f2_0) { v0 = v2_0; f0 = f2_0; c0 = c2_0; } \
                    else { FcV x_; x_.v = v2_0; x_.f = f2_0; x_.c = c2_0; if (slow_walk(&x_, ctx0, slot0, s2_0, fc, nxt)) return 11; v0 = x_.v; f0 = x_.f; c0 = x_.c; } \
                } \
                uint32_t stv0 = f0 * (st0 >> 13) + slot0 - c0; \
                uint32_t wb0 = load16(comp + (uint32_t)pbp0); \
                uint32_t st1_0 = (stv0 << 8) | (wb0 & 0xff); \
                uint32_t st2_0 = (st1_0 << 8) | (wb0 >> 8); \
                uint32_t st12_0 = stv0 < 32768u ? st2_0 : st1_0; \
                st0 = stv0 < 8388608u ? st12_0 : stv0; \
                uint32_t eb0 = (uint32_t)((v0 >> 32) & 63); \
                uint64_t w0 = load64(comp + (pbp0 >> 35)); \
                uint32_t ev0 = (uint32_t)((w0 >> ((pbp0 >> 32) & 7)) & ((1ULL << eb0) - 1)); \
                pbp0 += (uint64_t)((stv0 < 8388608u) + (stv0 < 32768u)) + ((uint64_t)eb0 << 32); \
                int32_t ris0 = (int32_t)(v0 >> 48) + (int32_t)ev0; \
                int32_t ri0_0 = ((v0 >> 40) & 1) ? -ris0 : ris0; \
                uint32_t slot1 = st1 & 8191; \
                uint32_t sym1 = clut[(uint64_t)ctx1 * 2048 + (slot1 >> 2)]; \
                uint64_t v1 = fc[(uint64_t)ctx1 * 144 + sym1]; \
                uint32_t f1 = (uint32_t)(v1 & 65535); \
                uint32_t c1 = (uint32_t)((v1 >> 16) & 65535); \
                if (__builtin_expect(slot1 - c1 >= f1, 0)) { \
                    uint32_t s2_1 = nxt[(uint64_t)ctx1 * 144 + sym1]; \
                    uint64_t v2_1 = fc[(uint64_t)ctx1 * 144 + s2_1]; \
                    uint32_t f2_1 = (uint32_t)(v2_1 & 65535), c2_1 = (uint32_t)((v2_1 >> 16) & 65535); \
                    if (slot1 - c2_1 < f2_1) { v1 = v2_1; f1 = f2_1; c1 = c2_1; } \
                    else { FcV x_; x_.v = v2_1; x_.f = f2_1; x_.c = c2_1; if (slow_walk(&x_, ctx1, slot1, s2_1, fc, nxt)) return 11; v1 = x_.v; f1 = x_.f; c1 = x_.c; } \
                } \
                uint32_t stv1 = f1 * (st1 >> 13) + slot1 - c1; \
                uint32_t wb1 = load16(comp + (uint32_t)pbp1); \
                uint32_t st1_1 = (stv1 << 8) | (wb1 & 0xff); \
                uint32_t st2_1 = (st1_1 << 8) | (wb1 >> 8); \
                uint32_t st12_1 = stv1 < 32768u ? st2_1 : st1_1; \
                st1 = stv1 < 8388608u ? st12_1 : stv1; \
                uint32_t eb1 = (uint32_t)((v1 >> 32) & 63); \
                uint64_t w1 = load64(comp + (pbp1 >> 35)); \
                uint32_t ev1 = (uint32_t)((w1 >> ((pbp1 >> 32) & 7)) & ((1ULL << eb1) - 1)); \
                pbp1 += (uint64_t)((stv1 < 8388608u) + (stv1 < 32768u)) + ((uint64_t)eb1 << 32); \
                int32_t ris1 = (int32_t)(v1 >> 48) + (int32_t)ev1; \
                int32_t ri0_1 = ((v1 >> 40) & 1) ? -ris1 : ris1; \
                uint32_t slot2 = st2 & 8191; \
                uint32_t sym2 = clut[(uint64_t)ctx2 * 2048 + (slot2 >> 2)]; \
                uint64_t v2 = fc[(uint64_t)ctx2 * 144 + sym2]; \
                uint32_t f2 = (uint32_t)(v2 & 65535); \
                uint32_t c2 = (uint32_t)((v2 >> 16) & 65535); \
                if (__builtin_expect(slot2 - c2 >= f2, 0)) { \
                    uint32_t s2_2 = nxt[(uint64_t)ctx2 * 144 + sym2]; \
                    uint64_t v2_2 = fc[(uint64_t)ctx2 * 144 + s2_2]; \
                    uint32_t f2_2 = (uint32_t)(v2_2 & 65535), c2_2 = (uint32_t)((v2_2 >> 16) & 65535); \
                    if (slot2 - c2_2 < f2_2) { v2 = v2_2; f2 = f2_2; c2 = c2_2; } \
                    else { FcV x_; x_.v = v2_2; x_.f = f2_2; x_.c = c2_2; if (slow_walk(&x_, ctx2, slot2, s2_2, fc, nxt)) return 11; v2 = x_.v; f2 = x_.f; c2 = x_.c; } \
                } \
                uint32_t stv2 = f2 * (st2 >> 13) + slot2 - c2; \
                uint32_t wb2 = load16(comp + (uint32_t)pbp2); \
                uint32_t st1_2 = (stv2 << 8) | (wb2 & 0xff); \
                uint32_t st2_2 = (st1_2 << 8) | (wb2 >> 8); \
                uint32_t st12_2 = stv2 < 32768u ? st2_2 : st1_2; \
                st2 = stv2 < 8388608u ? st12_2 : stv2; \
                uint32_t eb2 = (uint32_t)((v2 >> 32) & 63); \
                uint64_t w2 = load64(comp + (pbp2 >> 35)); \
                uint32_t ev2 = (uint32_t)((w2 >> ((pbp2 >> 32) & 7)) & ((1ULL << eb2) - 1)); \
                pbp2 += (uint64_t)((stv2 < 8388608u) + (stv2 < 32768u)) + ((uint64_t)eb2 << 32); \
                int32_t ris2 = (int32_t)(v2 >> 48) + (int32_t)ev2; \
                int32_t ri0_2 = ((v2 >> 40) & 1) ? -ris2 : ris2; \
                uint32_t slot3 = st3 & 8191; \
                uint32_t sym3 = clut[(uint64_t)ctx3 * 2048 + (slot3 >> 2)]; \
                uint64_t v3 = fc[(uint64_t)ctx3 * 144 + sym3]; \
                uint32_t f3 = (uint32_t)(v3 & 65535); \
                uint32_t c3 = (uint32_t)((v3 >> 16) & 65535); \
                if (__builtin_expect(slot3 - c3 >= f3, 0)) { \
                    uint32_t s2_3 = nxt[(uint64_t)ctx3 * 144 + sym3]; \
                    uint64_t v2_3 = fc[(uint64_t)ctx3 * 144 + s2_3]; \
                    uint32_t f2_3 = (uint32_t)(v2_3 & 65535), c2_3 = (uint32_t)((v2_3 >> 16) & 65535); \
                    if (slot3 - c2_3 < f2_3) { v3 = v2_3; f3 = f2_3; c3 = c2_3; } \
                    else { FcV x_; x_.v = v2_3; x_.f = f2_3; x_.c = c2_3; if (slow_walk(&x_, ctx3, slot3, s2_3, fc, nxt)) return 11; v3 = x_.v; f3 = x_.f; c3 = x_.c; } \
                } \
                uint32_t stv3 = f3 * (st3 >> 13) + slot3 - c3; \
                uint32_t wb3 = load16(comp + (uint32_t)pbp3); \
                uint32_t st1_3 = (stv3 << 8) | (wb3 & 0xff); \
                uint32_t st2_3 = (st1_3 << 8) | (wb3 >> 8); \
                uint32_t st12_3 = stv3 < 32768u ? st2_3 : st1_3; \
                st3 = stv3 < 8388608u ? st12_3 : stv3; \
                uint32_t eb3 = (uint32_t)((v3 >> 32) & 63); \
                uint64_t w3 = load64(comp + (pbp3 >> 35)); \
                uint32_t ev3 = (uint32_t)((w3 >> ((pbp3 >> 32) & 7)) & ((1ULL << eb3) - 1)); \
                pbp3 += (uint64_t)((stv3 < 8388608u) + (stv3 < 32768u)) + ((uint64_t)eb3 << 32); \
                int32_t ris3 = (int32_t)(v3 >> 48) + (int32_t)ev3; \
                int32_t ri0_3 = ((v3 >> 40) & 1) ? -ris3 : ris3; \
                int32x4_t ri0_v_a = vsetq_lane_s32(ri0_0, vsetq_lane_s32(ri0_1, vsetq_lane_s32(ri0_2, vsetq_lane_s32(ri0_3, zero_v, 3), 2), 1), 0); \
                int32x4_t ri_v_a = vaddq_s32(ri0_v_a, vshrq_n_s32(vmulq_s32(prev_ri_a, ar1_a), 8)); \
                int32x4_t round_v_a = vshrq_n_s32(vaddq_s32(level_a, c127_v), 8); \
                int32x4_t x_v_a = vaddq_s32(round_v_a, ri_v_a); \
                store16(dst + at0, vgetq_lane_s32(x_v_a, 0)); \
                store16(dst + at1, vgetq_lane_s32(x_v_a, 1)); \
                store16(dst + at2, vgetq_lane_s32(x_v_a, 2)); \
                store16(dst + at3, vgetq_lane_s32(x_v_a, 3)); \
                at0 += 2; \
                at1 += 2; \
                at2 += 2; \
                at3 += 2; \
                int32x4_t a_v_a = vabsq_s32(ri_v_a); \
                int32x4_t w0_v_a = vshrq_n_s32(vmulq_s32(vsubq_s32(a_v_a, vsubq_s32(T_a, ramp_a)), inv_ramp_a), 8); \
                int32x4_t w_v_a = vbslq_s32(vreinterpretq_u32_s32(vcgeq_s32(a_v_a, vaddq_s32(T_a, ramp_a))), c256_v, vmaxq_s32(w0_v_a, zero_v)); \
                int32x4_t agc_a = vminq_s32(age_a, c63_v); \
                int32x4_t k0b_v_a = v4i(k0b_tab[0*64 + (vgetq_lane_s32(agc_a, 0) & 63)], k0b_tab[1*64 + (vgetq_lane_s32(agc_a, 1) & 63)], k0b_tab[2*64 + (vgetq_lane_s32(agc_a, 2) & 63)], k0b_tab[3*64 + (vgetq_lane_s32(agc_a, 3) & 63)]); \
                int32x4_t lvl_u_a = vaddq_s32(level_a, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(ri_v_a), vget_low_s32(k0b_v_a)), 8), vshrn_n_s64(vmull_high_s32(ri_v_a, k0b_v_a), 8))); \
                int32x4_t diff_a = vsubq_s32(vshlq_n_s32(x_v_a, 8), lvl_u_a); \
                int32x4_t level_new_a = vaddq_s32(lvl_u_a, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(w_v_a), vget_low_s32(diff_a)), 8), vshrn_n_s64(vmull_high_s32(w_v_a, diff_a), 8))); \
                uint32x4_t reset_a = vcgtq_s32(w_v_a, rst_a); \
                int32x4_t age_new_a = vbslq_s32(reset_a, zero_v, vaddq_s32(age_a, c1_v)); \
                uint32x4_t hit_a = vcgeq_s32(age_new_a, thr_a); \
                int32x4_t agb_inc_a = vminq_s32(vbslq_s32(hit_a, vaddq_s32(agb_a, c1_v), agb_a), c8_v); \
                int32x4_t thr_next_a = vbslq_s32(vcltq_s32(thr_a, c4_v), vaddq_s32(thr_a, c1_v), vshlq_n_s32(thr_a, 1)); \
                int32x4_t thr_upd_a = vbslq_s32(hit_a, thr_next_a, thr_a); \
                agb_a = vbslq_s32(reset_a, zero_v, agb_inc_a); \
                thr_a = vbslq_s32(reset_a, c1_v, thr_upd_a); \
                age_a = age_new_a; \
                prev_a = ri_v_a; \
                prev_ri_a = ri_v_a; \
                level_a = level_new_a; \
                int32x4_t agb_c_a = vminq_s32(agb_a, agb_max_v); \
                int32x4_t ap_v_a = vabsq_s32(ri_v_a); \
                int32x4_t pab_v_a = vsubq_s32(zero_v, vcmp_ge(ap_v_a, pab_t1)); \
                pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t2)); \
                if (PAB_T3 != 2147483647) pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t3)); \
                if (PAB_T4 != 2147483647) pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t4)); \
                int32x4_t pv_v_a = vsubq_s32(zero_v, vcgtq_s32(zero_v, ri_v_a)); \
                ctx_base_a = vaddq_s32(vaddq_s32(vmulq_s32(agb_c_a, agb_m_v), vmulq_s32(pab_v_a, pab_m_v)), vaddq_s32(vmulq_s32(pv_v_a, pv_m_v), vmulq_s32(s2c_a, s2_m_v))); \
            i++; \
        } \
    } \
    int32_t level_arr[4], prev_arr[4], age_arr[4], pri_arr[4]; \
    vst1q_s32(level_arr + 0, level_a); vst1q_s32(prev_arr + 0, prev_a); vst1q_s32(age_arr + 0, age_a); vst1q_s32(pri_arr + 0, prev_ri_a); \
    { ScmLaneState *s_ = &states[ci0]; s_->st = st0; s_->pbp = pbp0; s_->at = at0; s_->rem = rem0 - m; s_->level = level_arr[0]; s_->prev = prev_arr[0]; s_->age = (uint32_t)age_arr[0]; s_->prev_ri = pri_arr[0]; } \
    { ScmLaneState *s_ = &states[ci1]; s_->st = st1; s_->pbp = pbp1; s_->at = at1; s_->rem = rem1 - m; s_->level = level_arr[1]; s_->prev = prev_arr[1]; s_->age = (uint32_t)age_arr[1]; s_->prev_ri = pri_arr[1]; } \
    { ScmLaneState *s_ = &states[ci2]; s_->st = st2; s_->pbp = pbp2; s_->at = at2; s_->rem = rem2 - m; s_->level = level_arr[2]; s_->prev = prev_arr[2]; s_->age = (uint32_t)age_arr[2]; s_->prev_ri = pri_arr[2]; } \
    { ScmLaneState *s_ = &states[ci3]; s_->st = st3; s_->pbp = pbp3; s_->at = at3; s_->rem = rem3 - m; s_->level = level_arr[3]; s_->prev = prev_arr[3]; s_->age = (uint32_t)age_arr[3]; s_->prev_ri = pri_arr[3]; } \
    return 0; \
}

#define DEFINE_G4S(NAME, MODE, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4) \
    DEFINE_G4S_BODY(NAME, MODE, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4)

DEFINE_G8S(g8s_mode0, 0, 8, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4S(g4s_mode0, 0, 8, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G8S(g8s_mode1, 1, 4, 72, 12, 4, 2, 1, -16, -6, 0, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4S(g4s_mode1, 1, 4, 72, 12, 4, 2, 1, -16, -6, 0, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G8S(g8s_mode2, 2, 4, 48, 12, 4, 2, 1, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4S(g4s_mode2, 2, 4, 48, 12, 4, 2, 1, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G8S(g8s_mode3, 3, 4, 24, 6, 2, 1, 0, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4S(g4s_mode3, 3, 4, 24, 6, 2, 1, 0, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G8S(g8s_mode4, 4, 8, 60, 10, 2, 1, 0, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4S(g4s_mode4, 4, 8, 60, 10, 2, 1, 0, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G8S(g8s_mode5, 5, 4, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4S(g4s_mode5, 5, 4, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)

#define DEFINE_G8SM_BODY(NAME, MODE, BSHIFT, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4) \
static int NAME(const uint8_t *restrict comp, uint64_t comp_len, \
                const uint64_t *restrict fc, const uint8_t *restrict clut, const uint8_t *restrict nxt, const uint64_t *restrict merged, \
                const ScmChunk *restrict chunks, const ScmParams *restrict params, const uint8_t *restrict cfgs, \
                uint8_t *restrict dst, uint64_t dst_len, \
                uint32_t ci0, uint32_t ci1, uint32_t ci2, uint32_t ci3, uint32_t ci4, uint32_t ci5, uint32_t ci6, uint32_t ci7, uint32_t nctx, ScmLaneState *restrict states) { \
    (void)clut; (void)nctx; \
    const ScmChunk *ch0 = &chunks[ci0]; \
    const ScmChunk *ch1 = &chunks[ci1]; \
    const ScmChunk *ch2 = &chunks[ci2]; \
    const ScmChunk *ch3 = &chunks[ci3]; \
    const ScmChunk *ch4 = &chunks[ci4]; \
    const ScmChunk *ch5 = &chunks[ci5]; \
    const ScmChunk *ch6 = &chunks[ci6]; \
    const ScmChunk *ch7 = &chunks[ci7]; \
    LaneCfg cf0, cf1, cf2, cf3, cf4, cf5, cf6, cf7; \
    lane_cfg(ch0, params, cfgs, &cf0); \
    lane_cfg(ch1, params, cfgs, &cf1); \
    lane_cfg(ch2, params, cfgs, &cf2); \
    lane_cfg(ch3, params, cfgs, &cf3); \
    lane_cfg(ch4, params, cfgs, &cf4); \
    lane_cfg(ch5, params, cfgs, &cf5); \
    lane_cfg(ch6, params, cfgs, &cf6); \
    lane_cfg(ch7, params, cfgs, &cf7); \
    uint64_t m = states[ci0].rem; \
    if (states[ci1].rem < m) m = states[ci1].rem; \
    if (states[ci2].rem < m) m = states[ci2].rem; \
    if (states[ci3].rem < m) m = states[ci3].rem; \
    if (states[ci4].rem < m) m = states[ci4].rem; \
    if (states[ci5].rem < m) m = states[ci5].rem; \
    if (states[ci6].rem < m) m = states[ci6].rem; \
    if (states[ci7].rem < m) m = states[ci7].rem; \
    if (m == 0) return 0; \
    uint64_t rem0 = states[ci0].rem; \
    uint64_t rem1 = states[ci1].rem; \
    uint64_t rem2 = states[ci2].rem; \
    uint64_t rem3 = states[ci3].rem; \
    uint64_t rem4 = states[ci4].rem; \
    uint64_t rem5 = states[ci5].rem; \
    uint64_t rem6 = states[ci6].rem; \
    uint64_t rem7 = states[ci7].rem; \
    if (states[ci0].at + 2 * m > dst_len || states[ci1].at + 2 * m > dst_len || states[ci2].at + 2 * m > dst_len || states[ci3].at + 2 * m > dst_len || states[ci4].at + 2 * m > dst_len || states[ci5].at + 2 * m > dst_len || states[ci6].at + 2 * m > dst_len || states[ci7].at + 2 * m > dst_len) return 1; \
    uint32_t st0 = states[ci0].st; \
    uint32_t st1 = states[ci1].st; \
    uint32_t st2 = states[ci2].st; \
    uint32_t st3 = states[ci3].st; \
    uint32_t st4 = states[ci4].st; \
    uint32_t st5 = states[ci5].st; \
    uint32_t st6 = states[ci6].st; \
    uint32_t st7 = states[ci7].st; \
    uint64_t pbp0 = states[ci0].pbp; \
    uint64_t pbp1 = states[ci1].pbp; \
    uint64_t pbp2 = states[ci2].pbp; \
    uint64_t pbp3 = states[ci3].pbp; \
    uint64_t pbp4 = states[ci4].pbp; \
    uint64_t pbp5 = states[ci5].pbp; \
    uint64_t pbp6 = states[ci6].pbp; \
    uint64_t pbp7 = states[ci7].pbp; \
    uint64_t at0 = states[ci0].at; \
    uint64_t at1 = states[ci1].at; \
    uint64_t at2 = states[ci2].at; \
    uint64_t at3 = states[ci3].at; \
    uint64_t at4 = states[ci4].at; \
    uint64_t at5 = states[ci5].at; \
    uint64_t at6 = states[ci6].at; \
    uint64_t at7 = states[ci7].at; \
    if (comp_len < 8 || comp_len > 0x7FFFFFFFu) return 1; \
    uint64_t clen2 = comp_len - 2, clen8 = comp_len - 8; \
    const int32x4_t T_a = v4i(cf0.T, cf1.T, cf2.T, cf3.T); \
    const int32x4_t ramp_a = v4i(cf0.ramp, cf1.ramp, cf2.ramp, cf3.ramp); \
    const int32x4_t inv_ramp_a = v4i(cf0.inv_ramp, cf1.inv_ramp, cf2.inv_ramp, cf3.inv_ramp); \
    const int32x4_t ar1_a = v4i(cf0.ar1, cf1.ar1, cf2.ar1, cf3.ar1); \
    const int32x4_t rst_a = v4i(cf0.rst, cf1.rst, cf2.rst, cf3.rst); \
    const int32x4_t inv_std_a = v4i(cf0.inv_std, cf1.inv_std, cf2.inv_std, cf3.inv_std); \
    const int32x4_t mean_a = v4i(cf0.mean, cf1.mean, cf2.mean, cf3.mean); \
    const int32x4_t s2c_a = v4i(cf0.s2c, cf1.s2c, cf2.s2c, cf3.s2c); \
    const int32x4_t T_b = v4i(cf4.T, cf5.T, cf6.T, cf7.T); \
    const int32x4_t ramp_b = v4i(cf4.ramp, cf5.ramp, cf6.ramp, cf7.ramp); \
    const int32x4_t inv_ramp_b = v4i(cf4.inv_ramp, cf5.inv_ramp, cf6.inv_ramp, cf7.inv_ramp); \
    const int32x4_t ar1_b = v4i(cf4.ar1, cf5.ar1, cf6.ar1, cf7.ar1); \
    const int32x4_t rst_b = v4i(cf4.rst, cf5.rst, cf6.rst, cf7.rst); \
    const int32x4_t inv_std_b = v4i(cf4.inv_std, cf5.inv_std, cf6.inv_std, cf7.inv_std); \
    const int32x4_t mean_b = v4i(cf4.mean, cf5.mean, cf6.mean, cf7.mean); \
    const int32x4_t s2c_b = v4i(cf4.s2c, cf5.s2c, cf6.s2c, cf7.s2c); \
    const int32x4_t lvb_t1 = vdupq_n_s32(LVB_T1); \
    const int32x4_t lvb_t2 = vdupq_n_s32(LVB_T2); \
    const int32x4_t lvb_t3 = vdupq_n_s32(LVB_T3); \
    const int32x4_t lvb_t4 = vdupq_n_s32(LVB_T4); \
    const int32x4_t lvb_t5 = vdupq_n_s32(LVB_T5); \
    const int32x4_t pab_t1 = vdupq_n_s32(PAB_T1); \
    const int32x4_t pab_t2 = vdupq_n_s32(PAB_T2); \
    const int32x4_t pab_t3 = vdupq_n_s32(PAB_T3); \
    const int32x4_t pab_t4 = vdupq_n_s32(PAB_T4); \
    const int32x4_t agb_max_v = vdupq_n_s32(AGB_MAX); \
    const int32x4_t agb_m_v = vdupq_n_s32(AGB_M); \
    const int32x4_t lvb_m_v = vdupq_n_s32(LVB_M); \
    const int32x4_t pab_m_v = vdupq_n_s32(PAB_M); \
    const int32x4_t pv_m_v = vdupq_n_s32(PV_M); \
    const int32x4_t s2_m_v = vdupq_n_s32(S2_M); \
    const int32x4_t zero_v = vdupq_n_s32(0); \
    const int32x4_t c127_v = vdupq_n_s32(127); \
    const int32x4_t c255_v = vdupq_n_s32(255); \
    const int32x4_t c256_v = vdupq_n_s32(256); \
    const int32x4_t c63_v = vdupq_n_s32(63); \
    const int32x4_t c8_v = vdupq_n_s32(8); \
    const int32x4_t c4_v = vdupq_n_s32(4); \
    const int32x4_t c1_v = vdupq_n_s32(1); \
    int32x4_t level_a = v4i(states[ci0].level, states[ci1].level, states[ci2].level, states[ci3].level); \
    int32x4_t prev_a = v4i(states[ci0].prev, states[ci1].prev, states[ci2].prev, states[ci3].prev); \
    int32x4_t age_a = v4i((int32_t)states[ci0].age, (int32_t)states[ci1].age, (int32_t)states[ci2].age, (int32_t)states[ci3].age); \
    int32x4_t prev_ri_a = v4i(states[ci0].prev_ri, states[ci1].prev_ri, states[ci2].prev_ri, states[ci3].prev_ri); \
    int32x4_t agb_a = zero_v; \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(1))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(2))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(3))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(4))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(8))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(16))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(32))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(64))); \
    agb_a = vminq_s32(agb_a, c8_v); \
    int32x4_t thr_a = vdupq_n_s32(128); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(64)), vdupq_n_s32(64), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(32)), vdupq_n_s32(32), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(16)), vdupq_n_s32(16), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(8)), vdupq_n_s32(8), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(4)), vdupq_n_s32(4), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(3)), vdupq_n_s32(3), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(2)), vdupq_n_s32(2), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(1)), vdupq_n_s32(1), thr_a); \
    int32x4_t agb_c0_a = vminq_s32(agb_a, agb_max_v); \
    int32x4_t ap0_a = vabsq_s32(prev_a); \
    int32x4_t pab0_a = vsubq_s32(zero_v, vcmp_ge(ap0_a, pab_t1)); \
    pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t2)); \
    if (PAB_T3 != 2147483647) pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t3)); \
    if (PAB_T4 != 2147483647) pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t4)); \
    int32x4_t pv0_a = vsubq_s32(zero_v, vcgtq_s32(zero_v, prev_a)); \
    int32x4_t ctx_base_a = vaddq_s32(vaddq_s32(vmulq_s32(agb_c0_a, agb_m_v), vmulq_s32(pab0_a, pab_m_v)), vaddq_s32(vmulq_s32(pv0_a, pv_m_v), vmulq_s32(s2c_a, s2_m_v))); \
    int32x4_t level_b = v4i(states[ci4].level, states[ci5].level, states[ci6].level, states[ci7].level); \
    int32x4_t prev_b = v4i(states[ci4].prev, states[ci5].prev, states[ci6].prev, states[ci7].prev); \
    int32x4_t age_b = v4i((int32_t)states[ci4].age, (int32_t)states[ci5].age, (int32_t)states[ci6].age, (int32_t)states[ci7].age); \
    int32x4_t prev_ri_b = v4i(states[ci4].prev_ri, states[ci5].prev_ri, states[ci6].prev_ri, states[ci7].prev_ri); \
    int32x4_t agb_b = zero_v; \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(1))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(2))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(3))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(4))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(8))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(16))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(32))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(64))); \
    agb_b = vminq_s32(agb_b, c8_v); \
    int32x4_t thr_b = vdupq_n_s32(128); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(64)), vdupq_n_s32(64), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(32)), vdupq_n_s32(32), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(16)), vdupq_n_s32(16), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(8)), vdupq_n_s32(8), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(4)), vdupq_n_s32(4), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(3)), vdupq_n_s32(3), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(2)), vdupq_n_s32(2), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(1)), vdupq_n_s32(1), thr_b); \
    int32x4_t agb_c0_b = vminq_s32(agb_b, agb_max_v); \
    int32x4_t ap0_b = vabsq_s32(prev_b); \
    int32x4_t pab0_b = vsubq_s32(zero_v, vcmp_ge(ap0_b, pab_t1)); \
    pab0_b = vsubq_s32(pab0_b, vcmp_ge(ap0_b, pab_t2)); \
    if (PAB_T3 != 2147483647) pab0_b = vsubq_s32(pab0_b, vcmp_ge(ap0_b, pab_t3)); \
    if (PAB_T4 != 2147483647) pab0_b = vsubq_s32(pab0_b, vcmp_ge(ap0_b, pab_t4)); \
    int32x4_t pv0_b = vsubq_s32(zero_v, vcgtq_s32(zero_v, prev_b)); \
    int32x4_t ctx_base_b = vaddq_s32(vaddq_s32(vmulq_s32(agb_c0_b, agb_m_v), vmulq_s32(pab0_b, pab_m_v)), vaddq_s32(vmulq_s32(pv0_b, pv_m_v), vmulq_s32(s2c_b, s2_m_v))); \
    int32_t k0b_tab[512]; \
    build_k0b(k0b_tab + 0, cf0.km, cf0.k0m); \
    build_k0b(k0b_tab + 64, cf1.km, cf1.k0m); \
    build_k0b(k0b_tab + 128, cf2.km, cf2.k0m); \
    build_k0b(k0b_tab + 192, cf3.km, cf3.k0m); \
    build_k0b(k0b_tab + 256, cf4.km, cf4.k0m); \
    build_k0b(k0b_tab + 320, cf5.km, cf5.k0m); \
    build_k0b(k0b_tab + 384, cf6.km, cf6.k0m); \
    build_k0b(k0b_tab + 448, cf7.km, cf7.k0m); \
    uint64_t i = 0; \
    while (i < m) { \
        uint32_t p0 = (uint32_t)pbp0; \
        uint32_t p1 = (uint32_t)pbp1; \
        uint32_t p2 = (uint32_t)pbp2; \
        uint32_t p3 = (uint32_t)pbp3; \
        uint32_t p4 = (uint32_t)pbp4; \
        uint32_t p5 = (uint32_t)pbp5; \
        uint32_t p6 = (uint32_t)pbp6; \
        uint32_t p7 = (uint32_t)pbp7; \
        uint64_t by0 = pbp0 >> 35; \
        uint64_t by1 = pbp1 >> 35; \
        uint64_t by2 = pbp2 >> 35; \
        uint64_t by3 = pbp3 >> 35; \
        uint64_t by4 = pbp4 >> 35; \
        uint64_t by5 = pbp5 >> 35; \
        uint64_t by6 = pbp6 >> 35; \
        uint64_t by7 = pbp7 >> 35; \
        if (p0 > clen2 || p1 > clen2 || p2 > clen2 || p3 > clen2 || p4 > clen2 || p5 > clen2 || p6 > clen2 || p7 > clen2 || by0 > clen8 || by1 > clen8 || by2 > clen8 || by3 > clen8 || by4 > clen8 || by5 > clen8 || by6 > clen8 || by7 > clen8) return 16; \
        uint64_t safe = m - i; \
        uint64_t lim; \
        lim = ((clen2 - p0) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p1) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p2) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p3) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p4) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p5) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p6) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p7) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by0) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by1) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by2) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by3) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by4) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by5) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by6) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by7) >> 3) + 1; if (lim < safe) safe = lim; \
        uint64_t i_end = i + safe; \
        while (i < i_end) { \
                int32x4_t d_v_a = vsubq_s32(vshrq_n_s32(level_a, 8), mean_a); \
                int32x4_t dn_a = vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(d_v_a), vget_low_s32(inv_std_a)), 16), vshrn_n_s64(vmull_s32(vget_high_s32(d_v_a), vget_high_s32(inv_std_a)), 16)); \
                int32x4_t lvb5_a = zero_v; \
                if (LVB_T1 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t1)); \
                if (LVB_T2 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t2)); \
                if (LVB_T3 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t3)); \
                if (LVB_T4 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t4)); \
                if (LVB_T5 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t5)); \
                int32x4_t ctx_v_a = vmlaq_s32(ctx_base_a, lvb5_a, lvb_m_v); \
                int32_t ctx0 = vgetq_lane_s32(ctx_v_a, 0); \
                int32_t ctx1 = vgetq_lane_s32(ctx_v_a, 1); \
                int32_t ctx2 = vgetq_lane_s32(ctx_v_a, 2); \
                int32_t ctx3 = vgetq_lane_s32(ctx_v_a, 3); \
                uint32_t slot0 = st0 & 8191; \
                uint64_t v0 = merged[(uint64_t)ctx0 * (8192 >> BSHIFT) + (slot0 >> BSHIFT)]; \
                uint32_t sym0 = (uint32_t)(((v0) >> 41) & 0x7f) | (uint32_t)(((v0) >> 31) & 0x80); \
                uint32_t f0 = (uint32_t)(v0 & 65535); \
                uint32_t c0 = (uint32_t)((v0 >> 16) & 65535); \
                if (__builtin_expect(slot0 - c0 >= f0, 0)) { \
                    uint32_t s2_0 = nxt[(uint64_t)ctx0 * 144 + sym0]; \
                    uint64_t v2_0 = fc[(uint64_t)ctx0 * 144 + s2_0]; \
                    uint32_t f2_0 = (uint32_t)(v2_0 & 65535), c2_0 = (uint32_t)((v2_0 >> 16) & 65535); \
                    if (slot0 - c2_0 < f2_0) { v0 = v2_0; f0 = f2_0; c0 = c2_0; } \
                    else { FcV x_; x_.v = v2_0; x_.f = f2_0; x_.c = c2_0; if (slow_walk(&x_, ctx0, slot0, s2_0, fc, nxt)) return 11; v0 = x_.v; f0 = x_.f; c0 = x_.c; } \
                } \
                uint32_t stv0 = f0 * (st0 >> 13) + slot0 - c0; \
                uint32_t wb0 = load16(comp + (uint32_t)pbp0); \
                uint32_t st1_0 = (stv0 << 8) | (wb0 & 0xff); \
                uint32_t st2_0 = (st1_0 << 8) | (wb0 >> 8); \
                uint32_t st12_0 = stv0 < 32768u ? st2_0 : st1_0; \
                st0 = stv0 < 8388608u ? st12_0 : stv0; \
                uint32_t eb0 = (uint32_t)((v0 >> 32) & 63); \
                uint64_t w0 = load64(comp + (pbp0 >> 35)); \
                uint32_t ev0 = (uint32_t)((w0 >> ((pbp0 >> 32) & 7)) & ((1ULL << eb0) - 1)); \
                pbp0 += (uint64_t)((stv0 < 8388608u) + (stv0 < 32768u)) + ((uint64_t)eb0 << 32); \
                int32_t ris0 = (int32_t)(v0 >> 48) + (int32_t)ev0; \
                int32_t ri0_0 = ((v0 >> 40) & 1) ? -ris0 : ris0; \
                uint32_t slot1 = st1 & 8191; \
                uint64_t v1 = merged[(uint64_t)ctx1 * (8192 >> BSHIFT) + (slot1 >> BSHIFT)]; \
                uint32_t sym1 = (uint32_t)(((v1) >> 41) & 0x7f) | (uint32_t)(((v1) >> 31) & 0x80); \
                uint32_t f1 = (uint32_t)(v1 & 65535); \
                uint32_t c1 = (uint32_t)((v1 >> 16) & 65535); \
                if (__builtin_expect(slot1 - c1 >= f1, 0)) { \
                    uint32_t s2_1 = nxt[(uint64_t)ctx1 * 144 + sym1]; \
                    uint64_t v2_1 = fc[(uint64_t)ctx1 * 144 + s2_1]; \
                    uint32_t f2_1 = (uint32_t)(v2_1 & 65535), c2_1 = (uint32_t)((v2_1 >> 16) & 65535); \
                    if (slot1 - c2_1 < f2_1) { v1 = v2_1; f1 = f2_1; c1 = c2_1; } \
                    else { FcV x_; x_.v = v2_1; x_.f = f2_1; x_.c = c2_1; if (slow_walk(&x_, ctx1, slot1, s2_1, fc, nxt)) return 11; v1 = x_.v; f1 = x_.f; c1 = x_.c; } \
                } \
                uint32_t stv1 = f1 * (st1 >> 13) + slot1 - c1; \
                uint32_t wb1 = load16(comp + (uint32_t)pbp1); \
                uint32_t st1_1 = (stv1 << 8) | (wb1 & 0xff); \
                uint32_t st2_1 = (st1_1 << 8) | (wb1 >> 8); \
                uint32_t st12_1 = stv1 < 32768u ? st2_1 : st1_1; \
                st1 = stv1 < 8388608u ? st12_1 : stv1; \
                uint32_t eb1 = (uint32_t)((v1 >> 32) & 63); \
                uint64_t w1 = load64(comp + (pbp1 >> 35)); \
                uint32_t ev1 = (uint32_t)((w1 >> ((pbp1 >> 32) & 7)) & ((1ULL << eb1) - 1)); \
                pbp1 += (uint64_t)((stv1 < 8388608u) + (stv1 < 32768u)) + ((uint64_t)eb1 << 32); \
                int32_t ris1 = (int32_t)(v1 >> 48) + (int32_t)ev1; \
                int32_t ri0_1 = ((v1 >> 40) & 1) ? -ris1 : ris1; \
                uint32_t slot2 = st2 & 8191; \
                uint64_t v2 = merged[(uint64_t)ctx2 * (8192 >> BSHIFT) + (slot2 >> BSHIFT)]; \
                uint32_t sym2 = (uint32_t)(((v2) >> 41) & 0x7f) | (uint32_t)(((v2) >> 31) & 0x80); \
                uint32_t f2 = (uint32_t)(v2 & 65535); \
                uint32_t c2 = (uint32_t)((v2 >> 16) & 65535); \
                if (__builtin_expect(slot2 - c2 >= f2, 0)) { \
                    uint32_t s2_2 = nxt[(uint64_t)ctx2 * 144 + sym2]; \
                    uint64_t v2_2 = fc[(uint64_t)ctx2 * 144 + s2_2]; \
                    uint32_t f2_2 = (uint32_t)(v2_2 & 65535), c2_2 = (uint32_t)((v2_2 >> 16) & 65535); \
                    if (slot2 - c2_2 < f2_2) { v2 = v2_2; f2 = f2_2; c2 = c2_2; } \
                    else { FcV x_; x_.v = v2_2; x_.f = f2_2; x_.c = c2_2; if (slow_walk(&x_, ctx2, slot2, s2_2, fc, nxt)) return 11; v2 = x_.v; f2 = x_.f; c2 = x_.c; } \
                } \
                uint32_t stv2 = f2 * (st2 >> 13) + slot2 - c2; \
                uint32_t wb2 = load16(comp + (uint32_t)pbp2); \
                uint32_t st1_2 = (stv2 << 8) | (wb2 & 0xff); \
                uint32_t st2_2 = (st1_2 << 8) | (wb2 >> 8); \
                uint32_t st12_2 = stv2 < 32768u ? st2_2 : st1_2; \
                st2 = stv2 < 8388608u ? st12_2 : stv2; \
                uint32_t eb2 = (uint32_t)((v2 >> 32) & 63); \
                uint64_t w2 = load64(comp + (pbp2 >> 35)); \
                uint32_t ev2 = (uint32_t)((w2 >> ((pbp2 >> 32) & 7)) & ((1ULL << eb2) - 1)); \
                pbp2 += (uint64_t)((stv2 < 8388608u) + (stv2 < 32768u)) + ((uint64_t)eb2 << 32); \
                int32_t ris2 = (int32_t)(v2 >> 48) + (int32_t)ev2; \
                int32_t ri0_2 = ((v2 >> 40) & 1) ? -ris2 : ris2; \
                uint32_t slot3 = st3 & 8191; \
                uint64_t v3 = merged[(uint64_t)ctx3 * (8192 >> BSHIFT) + (slot3 >> BSHIFT)]; \
                uint32_t sym3 = (uint32_t)(((v3) >> 41) & 0x7f) | (uint32_t)(((v3) >> 31) & 0x80); \
                uint32_t f3 = (uint32_t)(v3 & 65535); \
                uint32_t c3 = (uint32_t)((v3 >> 16) & 65535); \
                if (__builtin_expect(slot3 - c3 >= f3, 0)) { \
                    uint32_t s2_3 = nxt[(uint64_t)ctx3 * 144 + sym3]; \
                    uint64_t v2_3 = fc[(uint64_t)ctx3 * 144 + s2_3]; \
                    uint32_t f2_3 = (uint32_t)(v2_3 & 65535), c2_3 = (uint32_t)((v2_3 >> 16) & 65535); \
                    if (slot3 - c2_3 < f2_3) { v3 = v2_3; f3 = f2_3; c3 = c2_3; } \
                    else { FcV x_; x_.v = v2_3; x_.f = f2_3; x_.c = c2_3; if (slow_walk(&x_, ctx3, slot3, s2_3, fc, nxt)) return 11; v3 = x_.v; f3 = x_.f; c3 = x_.c; } \
                } \
                uint32_t stv3 = f3 * (st3 >> 13) + slot3 - c3; \
                uint32_t wb3 = load16(comp + (uint32_t)pbp3); \
                uint32_t st1_3 = (stv3 << 8) | (wb3 & 0xff); \
                uint32_t st2_3 = (st1_3 << 8) | (wb3 >> 8); \
                uint32_t st12_3 = stv3 < 32768u ? st2_3 : st1_3; \
                st3 = stv3 < 8388608u ? st12_3 : stv3; \
                uint32_t eb3 = (uint32_t)((v3 >> 32) & 63); \
                uint64_t w3 = load64(comp + (pbp3 >> 35)); \
                uint32_t ev3 = (uint32_t)((w3 >> ((pbp3 >> 32) & 7)) & ((1ULL << eb3) - 1)); \
                pbp3 += (uint64_t)((stv3 < 8388608u) + (stv3 < 32768u)) + ((uint64_t)eb3 << 32); \
                int32_t ris3 = (int32_t)(v3 >> 48) + (int32_t)ev3; \
                int32_t ri0_3 = ((v3 >> 40) & 1) ? -ris3 : ris3; \
                int32x4_t ri0_v_a = vsetq_lane_s32(ri0_0, vsetq_lane_s32(ri0_1, vsetq_lane_s32(ri0_2, vsetq_lane_s32(ri0_3, zero_v, 3), 2), 1), 0); \
                int32x4_t ri_v_a = vaddq_s32(ri0_v_a, vshrq_n_s32(vmulq_s32(prev_ri_a, ar1_a), 8)); \
                int32x4_t round_v_a = vshrq_n_s32(vaddq_s32(level_a, c127_v), 8); \
                int32x4_t x_v_a = vaddq_s32(round_v_a, ri_v_a); \
                store16(dst + at0, vgetq_lane_s32(x_v_a, 0)); \
                store16(dst + at1, vgetq_lane_s32(x_v_a, 1)); \
                store16(dst + at2, vgetq_lane_s32(x_v_a, 2)); \
                store16(dst + at3, vgetq_lane_s32(x_v_a, 3)); \
                at0 += 2; \
                at1 += 2; \
                at2 += 2; \
                at3 += 2; \
                int32x4_t a_v_a = vabsq_s32(ri_v_a); \
                int32x4_t w0_v_a = vshrq_n_s32(vmulq_s32(vsubq_s32(a_v_a, vsubq_s32(T_a, ramp_a)), inv_ramp_a), 8); \
                int32x4_t w_v_a = vbslq_s32(vreinterpretq_u32_s32(vcgeq_s32(a_v_a, vaddq_s32(T_a, ramp_a))), c256_v, vmaxq_s32(w0_v_a, zero_v)); \
                int32x4_t agc_a = vminq_s32(age_a, c63_v); \
                int32x4_t k0b_v_a = v4i(k0b_tab[0*64 + (vgetq_lane_s32(agc_a, 0) & 63)], k0b_tab[1*64 + (vgetq_lane_s32(agc_a, 1) & 63)], k0b_tab[2*64 + (vgetq_lane_s32(agc_a, 2) & 63)], k0b_tab[3*64 + (vgetq_lane_s32(agc_a, 3) & 63)]); \
                int32x4_t lvl_u_a = vaddq_s32(level_a, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(ri_v_a), vget_low_s32(k0b_v_a)), 8), vshrn_n_s64(vmull_high_s32(ri_v_a, k0b_v_a), 8))); \
                int32x4_t diff_a = vsubq_s32(vshlq_n_s32(x_v_a, 8), lvl_u_a); \
                int32x4_t level_new_a = vaddq_s32(lvl_u_a, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(w_v_a), vget_low_s32(diff_a)), 8), vshrn_n_s64(vmull_high_s32(w_v_a, diff_a), 8))); \
                uint32x4_t reset_a = vcgtq_s32(w_v_a, rst_a); \
                int32x4_t age_new_a = vbslq_s32(reset_a, zero_v, vaddq_s32(age_a, c1_v)); \
                uint32x4_t hit_a = vcgeq_s32(age_new_a, thr_a); \
                int32x4_t agb_inc_a = vminq_s32(vbslq_s32(hit_a, vaddq_s32(agb_a, c1_v), agb_a), c8_v); \
                int32x4_t thr_next_a = vbslq_s32(vcltq_s32(thr_a, c4_v), vaddq_s32(thr_a, c1_v), vshlq_n_s32(thr_a, 1)); \
                int32x4_t thr_upd_a = vbslq_s32(hit_a, thr_next_a, thr_a); \
                agb_a = vbslq_s32(reset_a, zero_v, agb_inc_a); \
                thr_a = vbslq_s32(reset_a, c1_v, thr_upd_a); \
                age_a = age_new_a; \
                prev_a = ri_v_a; \
                prev_ri_a = ri_v_a; \
                level_a = level_new_a; \
                int32x4_t agb_c_a = vminq_s32(agb_a, agb_max_v); \
                int32x4_t ap_v_a = vabsq_s32(ri_v_a); \
                int32x4_t pab_v_a = vsubq_s32(zero_v, vcmp_ge(ap_v_a, pab_t1)); \
                pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t2)); \
                if (PAB_T3 != 2147483647) pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t3)); \
                if (PAB_T4 != 2147483647) pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t4)); \
                int32x4_t pv_v_a = vsubq_s32(zero_v, vcgtq_s32(zero_v, ri_v_a)); \
                ctx_base_a = vaddq_s32(vaddq_s32(vmulq_s32(agb_c_a, agb_m_v), vmulq_s32(pab_v_a, pab_m_v)), vaddq_s32(vmulq_s32(pv_v_a, pv_m_v), vmulq_s32(s2c_a, s2_m_v))); \
                int32x4_t d_v_b = vsubq_s32(vshrq_n_s32(level_b, 8), mean_b); \
                int32x4_t dn_b = vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(d_v_b), vget_low_s32(inv_std_b)), 16), vshrn_n_s64(vmull_s32(vget_high_s32(d_v_b), vget_high_s32(inv_std_b)), 16)); \
                int32x4_t lvb5_b = zero_v; \
                if (LVB_T1 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t1)); \
                if (LVB_T2 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t2)); \
                if (LVB_T3 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t3)); \
                if (LVB_T4 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t4)); \
                if (LVB_T5 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t5)); \
                int32x4_t ctx_v_b = vmlaq_s32(ctx_base_b, lvb5_b, lvb_m_v); \
                int32_t ctx4 = vgetq_lane_s32(ctx_v_b, 0); \
                int32_t ctx5 = vgetq_lane_s32(ctx_v_b, 1); \
                int32_t ctx6 = vgetq_lane_s32(ctx_v_b, 2); \
                int32_t ctx7 = vgetq_lane_s32(ctx_v_b, 3); \
                uint32_t slot4 = st4 & 8191; \
                uint64_t v4 = merged[(uint64_t)ctx4 * (8192 >> BSHIFT) + (slot4 >> BSHIFT)]; \
                uint32_t sym4 = (uint32_t)(((v4) >> 41) & 0x7f) | (uint32_t)(((v4) >> 31) & 0x80); \
                uint32_t f4 = (uint32_t)(v4 & 65535); \
                uint32_t c4 = (uint32_t)((v4 >> 16) & 65535); \
                if (__builtin_expect(slot4 - c4 >= f4, 0)) { \
                    uint32_t s2_4 = nxt[(uint64_t)ctx4 * 144 + sym4]; \
                    uint64_t v2_4 = fc[(uint64_t)ctx4 * 144 + s2_4]; \
                    uint32_t f2_4 = (uint32_t)(v2_4 & 65535), c2_4 = (uint32_t)((v2_4 >> 16) & 65535); \
                    if (slot4 - c2_4 < f2_4) { v4 = v2_4; f4 = f2_4; c4 = c2_4; } \
                    else { FcV x_; x_.v = v2_4; x_.f = f2_4; x_.c = c2_4; if (slow_walk(&x_, ctx4, slot4, s2_4, fc, nxt)) return 11; v4 = x_.v; f4 = x_.f; c4 = x_.c; } \
                } \
                uint32_t stv4 = f4 * (st4 >> 13) + slot4 - c4; \
                uint32_t wb4 = load16(comp + (uint32_t)pbp4); \
                uint32_t st1_4 = (stv4 << 8) | (wb4 & 0xff); \
                uint32_t st2_4 = (st1_4 << 8) | (wb4 >> 8); \
                uint32_t st12_4 = stv4 < 32768u ? st2_4 : st1_4; \
                st4 = stv4 < 8388608u ? st12_4 : stv4; \
                uint32_t eb4 = (uint32_t)((v4 >> 32) & 63); \
                uint64_t w4 = load64(comp + (pbp4 >> 35)); \
                uint32_t ev4 = (uint32_t)((w4 >> ((pbp4 >> 32) & 7)) & ((1ULL << eb4) - 1)); \
                pbp4 += (uint64_t)((stv4 < 8388608u) + (stv4 < 32768u)) + ((uint64_t)eb4 << 32); \
                int32_t ris4 = (int32_t)(v4 >> 48) + (int32_t)ev4; \
                int32_t ri0_4 = ((v4 >> 40) & 1) ? -ris4 : ris4; \
                uint32_t slot5 = st5 & 8191; \
                uint64_t v5 = merged[(uint64_t)ctx5 * (8192 >> BSHIFT) + (slot5 >> BSHIFT)]; \
                uint32_t sym5 = (uint32_t)(((v5) >> 41) & 0x7f) | (uint32_t)(((v5) >> 31) & 0x80); \
                uint32_t f5 = (uint32_t)(v5 & 65535); \
                uint32_t c5 = (uint32_t)((v5 >> 16) & 65535); \
                if (__builtin_expect(slot5 - c5 >= f5, 0)) { \
                    uint32_t s2_5 = nxt[(uint64_t)ctx5 * 144 + sym5]; \
                    uint64_t v2_5 = fc[(uint64_t)ctx5 * 144 + s2_5]; \
                    uint32_t f2_5 = (uint32_t)(v2_5 & 65535), c2_5 = (uint32_t)((v2_5 >> 16) & 65535); \
                    if (slot5 - c2_5 < f2_5) { v5 = v2_5; f5 = f2_5; c5 = c2_5; } \
                    else { FcV x_; x_.v = v2_5; x_.f = f2_5; x_.c = c2_5; if (slow_walk(&x_, ctx5, slot5, s2_5, fc, nxt)) return 11; v5 = x_.v; f5 = x_.f; c5 = x_.c; } \
                } \
                uint32_t stv5 = f5 * (st5 >> 13) + slot5 - c5; \
                uint32_t wb5 = load16(comp + (uint32_t)pbp5); \
                uint32_t st1_5 = (stv5 << 8) | (wb5 & 0xff); \
                uint32_t st2_5 = (st1_5 << 8) | (wb5 >> 8); \
                uint32_t st12_5 = stv5 < 32768u ? st2_5 : st1_5; \
                st5 = stv5 < 8388608u ? st12_5 : stv5; \
                uint32_t eb5 = (uint32_t)((v5 >> 32) & 63); \
                uint64_t w5 = load64(comp + (pbp5 >> 35)); \
                uint32_t ev5 = (uint32_t)((w5 >> ((pbp5 >> 32) & 7)) & ((1ULL << eb5) - 1)); \
                pbp5 += (uint64_t)((stv5 < 8388608u) + (stv5 < 32768u)) + ((uint64_t)eb5 << 32); \
                int32_t ris5 = (int32_t)(v5 >> 48) + (int32_t)ev5; \
                int32_t ri0_5 = ((v5 >> 40) & 1) ? -ris5 : ris5; \
                uint32_t slot6 = st6 & 8191; \
                uint64_t v6 = merged[(uint64_t)ctx6 * (8192 >> BSHIFT) + (slot6 >> BSHIFT)]; \
                uint32_t sym6 = (uint32_t)(((v6) >> 41) & 0x7f) | (uint32_t)(((v6) >> 31) & 0x80); \
                uint32_t f6 = (uint32_t)(v6 & 65535); \
                uint32_t c6 = (uint32_t)((v6 >> 16) & 65535); \
                if (__builtin_expect(slot6 - c6 >= f6, 0)) { \
                    uint32_t s2_6 = nxt[(uint64_t)ctx6 * 144 + sym6]; \
                    uint64_t v2_6 = fc[(uint64_t)ctx6 * 144 + s2_6]; \
                    uint32_t f2_6 = (uint32_t)(v2_6 & 65535), c2_6 = (uint32_t)((v2_6 >> 16) & 65535); \
                    if (slot6 - c2_6 < f2_6) { v6 = v2_6; f6 = f2_6; c6 = c2_6; } \
                    else { FcV x_; x_.v = v2_6; x_.f = f2_6; x_.c = c2_6; if (slow_walk(&x_, ctx6, slot6, s2_6, fc, nxt)) return 11; v6 = x_.v; f6 = x_.f; c6 = x_.c; } \
                } \
                uint32_t stv6 = f6 * (st6 >> 13) + slot6 - c6; \
                uint32_t wb6 = load16(comp + (uint32_t)pbp6); \
                uint32_t st1_6 = (stv6 << 8) | (wb6 & 0xff); \
                uint32_t st2_6 = (st1_6 << 8) | (wb6 >> 8); \
                uint32_t st12_6 = stv6 < 32768u ? st2_6 : st1_6; \
                st6 = stv6 < 8388608u ? st12_6 : stv6; \
                uint32_t eb6 = (uint32_t)((v6 >> 32) & 63); \
                uint64_t w6 = load64(comp + (pbp6 >> 35)); \
                uint32_t ev6 = (uint32_t)((w6 >> ((pbp6 >> 32) & 7)) & ((1ULL << eb6) - 1)); \
                pbp6 += (uint64_t)((stv6 < 8388608u) + (stv6 < 32768u)) + ((uint64_t)eb6 << 32); \
                int32_t ris6 = (int32_t)(v6 >> 48) + (int32_t)ev6; \
                int32_t ri0_6 = ((v6 >> 40) & 1) ? -ris6 : ris6; \
                uint32_t slot7 = st7 & 8191; \
                uint64_t v7 = merged[(uint64_t)ctx7 * (8192 >> BSHIFT) + (slot7 >> BSHIFT)]; \
                uint32_t sym7 = (uint32_t)(((v7) >> 41) & 0x7f) | (uint32_t)(((v7) >> 31) & 0x80); \
                uint32_t f7 = (uint32_t)(v7 & 65535); \
                uint32_t c7 = (uint32_t)((v7 >> 16) & 65535); \
                if (__builtin_expect(slot7 - c7 >= f7, 0)) { \
                    uint32_t s2_7 = nxt[(uint64_t)ctx7 * 144 + sym7]; \
                    uint64_t v2_7 = fc[(uint64_t)ctx7 * 144 + s2_7]; \
                    uint32_t f2_7 = (uint32_t)(v2_7 & 65535), c2_7 = (uint32_t)((v2_7 >> 16) & 65535); \
                    if (slot7 - c2_7 < f2_7) { v7 = v2_7; f7 = f2_7; c7 = c2_7; } \
                    else { FcV x_; x_.v = v2_7; x_.f = f2_7; x_.c = c2_7; if (slow_walk(&x_, ctx7, slot7, s2_7, fc, nxt)) return 11; v7 = x_.v; f7 = x_.f; c7 = x_.c; } \
                } \
                uint32_t stv7 = f7 * (st7 >> 13) + slot7 - c7; \
                uint32_t wb7 = load16(comp + (uint32_t)pbp7); \
                uint32_t st1_7 = (stv7 << 8) | (wb7 & 0xff); \
                uint32_t st2_7 = (st1_7 << 8) | (wb7 >> 8); \
                uint32_t st12_7 = stv7 < 32768u ? st2_7 : st1_7; \
                st7 = stv7 < 8388608u ? st12_7 : stv7; \
                uint32_t eb7 = (uint32_t)((v7 >> 32) & 63); \
                uint64_t w7 = load64(comp + (pbp7 >> 35)); \
                uint32_t ev7 = (uint32_t)((w7 >> ((pbp7 >> 32) & 7)) & ((1ULL << eb7) - 1)); \
                pbp7 += (uint64_t)((stv7 < 8388608u) + (stv7 < 32768u)) + ((uint64_t)eb7 << 32); \
                int32_t ris7 = (int32_t)(v7 >> 48) + (int32_t)ev7; \
                int32_t ri0_7 = ((v7 >> 40) & 1) ? -ris7 : ris7; \
                int32x4_t ri0_v_b = vsetq_lane_s32(ri0_4, vsetq_lane_s32(ri0_5, vsetq_lane_s32(ri0_6, vsetq_lane_s32(ri0_7, zero_v, 3), 2), 1), 0); \
                int32x4_t ri_v_b = vaddq_s32(ri0_v_b, vshrq_n_s32(vmulq_s32(prev_ri_b, ar1_b), 8)); \
                int32x4_t round_v_b = vshrq_n_s32(vaddq_s32(level_b, c127_v), 8); \
                int32x4_t x_v_b = vaddq_s32(round_v_b, ri_v_b); \
                store16(dst + at4, vgetq_lane_s32(x_v_b, 0)); \
                store16(dst + at5, vgetq_lane_s32(x_v_b, 1)); \
                store16(dst + at6, vgetq_lane_s32(x_v_b, 2)); \
                store16(dst + at7, vgetq_lane_s32(x_v_b, 3)); \
                at4 += 2; \
                at5 += 2; \
                at6 += 2; \
                at7 += 2; \
                int32x4_t a_v_b = vabsq_s32(ri_v_b); \
                int32x4_t w0_v_b = vshrq_n_s32(vmulq_s32(vsubq_s32(a_v_b, vsubq_s32(T_b, ramp_b)), inv_ramp_b), 8); \
                int32x4_t w_v_b = vbslq_s32(vreinterpretq_u32_s32(vcgeq_s32(a_v_b, vaddq_s32(T_b, ramp_b))), c256_v, vmaxq_s32(w0_v_b, zero_v)); \
                int32x4_t agc_b = vminq_s32(age_b, c63_v); \
                int32x4_t k0b_v_b = v4i(k0b_tab[4*64 + (vgetq_lane_s32(agc_b, 0) & 63)], k0b_tab[5*64 + (vgetq_lane_s32(agc_b, 1) & 63)], k0b_tab[6*64 + (vgetq_lane_s32(agc_b, 2) & 63)], k0b_tab[7*64 + (vgetq_lane_s32(agc_b, 3) & 63)]); \
                int32x4_t lvl_u_b = vaddq_s32(level_b, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(ri_v_b), vget_low_s32(k0b_v_b)), 8), vshrn_n_s64(vmull_high_s32(ri_v_b, k0b_v_b), 8))); \
                int32x4_t diff_b = vsubq_s32(vshlq_n_s32(x_v_b, 8), lvl_u_b); \
                int32x4_t level_new_b = vaddq_s32(lvl_u_b, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(w_v_b), vget_low_s32(diff_b)), 8), vshrn_n_s64(vmull_high_s32(w_v_b, diff_b), 8))); \
                uint32x4_t reset_b = vcgtq_s32(w_v_b, rst_b); \
                int32x4_t age_new_b = vbslq_s32(reset_b, zero_v, vaddq_s32(age_b, c1_v)); \
                uint32x4_t hit_b = vcgeq_s32(age_new_b, thr_b); \
                int32x4_t agb_inc_b = vminq_s32(vbslq_s32(hit_b, vaddq_s32(agb_b, c1_v), agb_b), c8_v); \
                int32x4_t thr_next_b = vbslq_s32(vcltq_s32(thr_b, c4_v), vaddq_s32(thr_b, c1_v), vshlq_n_s32(thr_b, 1)); \
                int32x4_t thr_upd_b = vbslq_s32(hit_b, thr_next_b, thr_b); \
                agb_b = vbslq_s32(reset_b, zero_v, agb_inc_b); \
                thr_b = vbslq_s32(reset_b, c1_v, thr_upd_b); \
                age_b = age_new_b; \
                prev_b = ri_v_b; \
                prev_ri_b = ri_v_b; \
                level_b = level_new_b; \
                int32x4_t agb_c_b = vminq_s32(agb_b, agb_max_v); \
                int32x4_t ap_v_b = vabsq_s32(ri_v_b); \
                int32x4_t pab_v_b = vsubq_s32(zero_v, vcmp_ge(ap_v_b, pab_t1)); \
                pab_v_b = vsubq_s32(pab_v_b, vcmp_ge(ap_v_b, pab_t2)); \
                if (PAB_T3 != 2147483647) pab_v_b = vsubq_s32(pab_v_b, vcmp_ge(ap_v_b, pab_t3)); \
                if (PAB_T4 != 2147483647) pab_v_b = vsubq_s32(pab_v_b, vcmp_ge(ap_v_b, pab_t4)); \
                int32x4_t pv_v_b = vsubq_s32(zero_v, vcgtq_s32(zero_v, ri_v_b)); \
                ctx_base_b = vaddq_s32(vaddq_s32(vmulq_s32(agb_c_b, agb_m_v), vmulq_s32(pab_v_b, pab_m_v)), vaddq_s32(vmulq_s32(pv_v_b, pv_m_v), vmulq_s32(s2c_b, s2_m_v))); \
            i++; \
        } \
    } \
    int32_t level_arr[8], prev_arr[8], age_arr[8], pri_arr[8]; \
    vst1q_s32(level_arr + 0, level_a); vst1q_s32(prev_arr + 0, prev_a); vst1q_s32(age_arr + 0, age_a); vst1q_s32(pri_arr + 0, prev_ri_a); \
    vst1q_s32(level_arr + 4, level_b); vst1q_s32(prev_arr + 4, prev_b); vst1q_s32(age_arr + 4, age_b); vst1q_s32(pri_arr + 4, prev_ri_b); \
    { ScmLaneState *s_ = &states[ci0]; s_->st = st0; s_->pbp = pbp0; s_->at = at0; s_->rem = rem0 - m; s_->level = level_arr[0]; s_->prev = prev_arr[0]; s_->age = (uint32_t)age_arr[0]; s_->prev_ri = pri_arr[0]; } \
    { ScmLaneState *s_ = &states[ci1]; s_->st = st1; s_->pbp = pbp1; s_->at = at1; s_->rem = rem1 - m; s_->level = level_arr[1]; s_->prev = prev_arr[1]; s_->age = (uint32_t)age_arr[1]; s_->prev_ri = pri_arr[1]; } \
    { ScmLaneState *s_ = &states[ci2]; s_->st = st2; s_->pbp = pbp2; s_->at = at2; s_->rem = rem2 - m; s_->level = level_arr[2]; s_->prev = prev_arr[2]; s_->age = (uint32_t)age_arr[2]; s_->prev_ri = pri_arr[2]; } \
    { ScmLaneState *s_ = &states[ci3]; s_->st = st3; s_->pbp = pbp3; s_->at = at3; s_->rem = rem3 - m; s_->level = level_arr[3]; s_->prev = prev_arr[3]; s_->age = (uint32_t)age_arr[3]; s_->prev_ri = pri_arr[3]; } \
    { ScmLaneState *s_ = &states[ci4]; s_->st = st4; s_->pbp = pbp4; s_->at = at4; s_->rem = rem4 - m; s_->level = level_arr[4]; s_->prev = prev_arr[4]; s_->age = (uint32_t)age_arr[4]; s_->prev_ri = pri_arr[4]; } \
    { ScmLaneState *s_ = &states[ci5]; s_->st = st5; s_->pbp = pbp5; s_->at = at5; s_->rem = rem5 - m; s_->level = level_arr[5]; s_->prev = prev_arr[5]; s_->age = (uint32_t)age_arr[5]; s_->prev_ri = pri_arr[5]; } \
    { ScmLaneState *s_ = &states[ci6]; s_->st = st6; s_->pbp = pbp6; s_->at = at6; s_->rem = rem6 - m; s_->level = level_arr[6]; s_->prev = prev_arr[6]; s_->age = (uint32_t)age_arr[6]; s_->prev_ri = pri_arr[6]; } \
    { ScmLaneState *s_ = &states[ci7]; s_->st = st7; s_->pbp = pbp7; s_->at = at7; s_->rem = rem7 - m; s_->level = level_arr[7]; s_->prev = prev_arr[7]; s_->age = (uint32_t)age_arr[7]; s_->prev_ri = pri_arr[7]; } \
    return 0; \
}

#define DEFINE_G8SM(NAME, MODE, BSHIFT, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4) \
    DEFINE_G8SM_BODY(NAME, MODE, BSHIFT, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4)

#define DEFINE_G4SM_BODY(NAME, MODE, BSHIFT, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4) \
static int NAME(const uint8_t *restrict comp, uint64_t comp_len, \
                const uint64_t *restrict fc, const uint8_t *restrict clut, const uint8_t *restrict nxt, const uint64_t *restrict merged, \
                const ScmChunk *restrict chunks, const ScmParams *restrict params, const uint8_t *restrict cfgs, \
                uint8_t *restrict dst, uint64_t dst_len, \
                uint32_t ci0, uint32_t ci1, uint32_t ci2, uint32_t ci3, uint32_t nctx, ScmLaneState *restrict states) { \
    (void)clut; (void)nctx; \
    const ScmChunk *ch0 = &chunks[ci0]; \
    const ScmChunk *ch1 = &chunks[ci1]; \
    const ScmChunk *ch2 = &chunks[ci2]; \
    const ScmChunk *ch3 = &chunks[ci3]; \
    LaneCfg cf0, cf1, cf2, cf3; \
    lane_cfg(ch0, params, cfgs, &cf0); \
    lane_cfg(ch1, params, cfgs, &cf1); \
    lane_cfg(ch2, params, cfgs, &cf2); \
    lane_cfg(ch3, params, cfgs, &cf3); \
    uint64_t m = states[ci0].rem; \
    if (states[ci1].rem < m) m = states[ci1].rem; \
    if (states[ci2].rem < m) m = states[ci2].rem; \
    if (states[ci3].rem < m) m = states[ci3].rem; \
    if (m == 0) return 0; \
    uint64_t rem0 = states[ci0].rem; \
    uint64_t rem1 = states[ci1].rem; \
    uint64_t rem2 = states[ci2].rem; \
    uint64_t rem3 = states[ci3].rem; \
    if (states[ci0].at + 2 * m > dst_len || states[ci1].at + 2 * m > dst_len || states[ci2].at + 2 * m > dst_len || states[ci3].at + 2 * m > dst_len) return 1; \
    uint32_t st0 = states[ci0].st; \
    uint32_t st1 = states[ci1].st; \
    uint32_t st2 = states[ci2].st; \
    uint32_t st3 = states[ci3].st; \
    uint64_t pbp0 = states[ci0].pbp; \
    uint64_t pbp1 = states[ci1].pbp; \
    uint64_t pbp2 = states[ci2].pbp; \
    uint64_t pbp3 = states[ci3].pbp; \
    uint64_t at0 = states[ci0].at; \
    uint64_t at1 = states[ci1].at; \
    uint64_t at2 = states[ci2].at; \
    uint64_t at3 = states[ci3].at; \
    if (comp_len < 8 || comp_len > 0x7FFFFFFFu) return 1; \
    uint64_t clen2 = comp_len - 2, clen8 = comp_len - 8; \
    const int32x4_t T_a = v4i(cf0.T, cf1.T, cf2.T, cf3.T); \
    const int32x4_t ramp_a = v4i(cf0.ramp, cf1.ramp, cf2.ramp, cf3.ramp); \
    const int32x4_t inv_ramp_a = v4i(cf0.inv_ramp, cf1.inv_ramp, cf2.inv_ramp, cf3.inv_ramp); \
    const int32x4_t ar1_a = v4i(cf0.ar1, cf1.ar1, cf2.ar1, cf3.ar1); \
    const int32x4_t rst_a = v4i(cf0.rst, cf1.rst, cf2.rst, cf3.rst); \
    const int32x4_t inv_std_a = v4i(cf0.inv_std, cf1.inv_std, cf2.inv_std, cf3.inv_std); \
    const int32x4_t mean_a = v4i(cf0.mean, cf1.mean, cf2.mean, cf3.mean); \
    const int32x4_t s2c_a = v4i(cf0.s2c, cf1.s2c, cf2.s2c, cf3.s2c); \
    const int32x4_t lvb_t1 = vdupq_n_s32(LVB_T1); \
    const int32x4_t lvb_t2 = vdupq_n_s32(LVB_T2); \
    const int32x4_t lvb_t3 = vdupq_n_s32(LVB_T3); \
    const int32x4_t lvb_t4 = vdupq_n_s32(LVB_T4); \
    const int32x4_t lvb_t5 = vdupq_n_s32(LVB_T5); \
    const int32x4_t pab_t1 = vdupq_n_s32(PAB_T1); \
    const int32x4_t pab_t2 = vdupq_n_s32(PAB_T2); \
    const int32x4_t pab_t3 = vdupq_n_s32(PAB_T3); \
    const int32x4_t pab_t4 = vdupq_n_s32(PAB_T4); \
    const int32x4_t agb_max_v = vdupq_n_s32(AGB_MAX); \
    const int32x4_t agb_m_v = vdupq_n_s32(AGB_M); \
    const int32x4_t lvb_m_v = vdupq_n_s32(LVB_M); \
    const int32x4_t pab_m_v = vdupq_n_s32(PAB_M); \
    const int32x4_t pv_m_v = vdupq_n_s32(PV_M); \
    const int32x4_t s2_m_v = vdupq_n_s32(S2_M); \
    const int32x4_t zero_v = vdupq_n_s32(0); \
    const int32x4_t c127_v = vdupq_n_s32(127); \
    const int32x4_t c255_v = vdupq_n_s32(255); \
    const int32x4_t c256_v = vdupq_n_s32(256); \
    const int32x4_t c63_v = vdupq_n_s32(63); \
    const int32x4_t c8_v = vdupq_n_s32(8); \
    const int32x4_t c4_v = vdupq_n_s32(4); \
    const int32x4_t c1_v = vdupq_n_s32(1); \
    int32x4_t level_a = v4i(states[ci0].level, states[ci1].level, states[ci2].level, states[ci3].level); \
    int32x4_t prev_a = v4i(states[ci0].prev, states[ci1].prev, states[ci2].prev, states[ci3].prev); \
    int32x4_t age_a = v4i((int32_t)states[ci0].age, (int32_t)states[ci1].age, (int32_t)states[ci2].age, (int32_t)states[ci3].age); \
    int32x4_t prev_ri_a = v4i(states[ci0].prev_ri, states[ci1].prev_ri, states[ci2].prev_ri, states[ci3].prev_ri); \
    int32x4_t agb_a = zero_v; \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(1))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(2))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(3))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(4))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(8))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(16))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(32))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(64))); \
    agb_a = vminq_s32(agb_a, c8_v); \
    int32x4_t thr_a = vdupq_n_s32(128); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(64)), vdupq_n_s32(64), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(32)), vdupq_n_s32(32), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(16)), vdupq_n_s32(16), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(8)), vdupq_n_s32(8), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(4)), vdupq_n_s32(4), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(3)), vdupq_n_s32(3), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(2)), vdupq_n_s32(2), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(1)), vdupq_n_s32(1), thr_a); \
    int32x4_t agb_c0_a = vminq_s32(agb_a, agb_max_v); \
    int32x4_t ap0_a = vabsq_s32(prev_a); \
    int32x4_t pab0_a = vsubq_s32(zero_v, vcmp_ge(ap0_a, pab_t1)); \
    pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t2)); \
    if (PAB_T3 != 2147483647) pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t3)); \
    if (PAB_T4 != 2147483647) pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t4)); \
    int32x4_t pv0_a = vsubq_s32(zero_v, vcgtq_s32(zero_v, prev_a)); \
    int32x4_t ctx_base_a = vaddq_s32(vaddq_s32(vmulq_s32(agb_c0_a, agb_m_v), vmulq_s32(pab0_a, pab_m_v)), vaddq_s32(vmulq_s32(pv0_a, pv_m_v), vmulq_s32(s2c_a, s2_m_v))); \
    int32_t k0b_tab[256]; \
    build_k0b(k0b_tab + 0, cf0.km, cf0.k0m); \
    build_k0b(k0b_tab + 64, cf1.km, cf1.k0m); \
    build_k0b(k0b_tab + 128, cf2.km, cf2.k0m); \
    build_k0b(k0b_tab + 192, cf3.km, cf3.k0m); \
    uint64_t i = 0; \
    while (i < m) { \
        uint32_t p0 = (uint32_t)pbp0; \
        uint32_t p1 = (uint32_t)pbp1; \
        uint32_t p2 = (uint32_t)pbp2; \
        uint32_t p3 = (uint32_t)pbp3; \
        uint64_t by0 = pbp0 >> 35; \
        uint64_t by1 = pbp1 >> 35; \
        uint64_t by2 = pbp2 >> 35; \
        uint64_t by3 = pbp3 >> 35; \
        if (p0 > clen2 || p1 > clen2 || p2 > clen2 || p3 > clen2 || by0 > clen8 || by1 > clen8 || by2 > clen8 || by3 > clen8) return 16; \
        uint64_t safe = m - i; \
        uint64_t lim; \
        lim = ((clen2 - p0) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p1) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p2) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p3) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by0) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by1) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by2) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by3) >> 3) + 1; if (lim < safe) safe = lim; \
        uint64_t i_end = i + safe; \
        while (i < i_end) { \
                int32x4_t d_v_a = vsubq_s32(vshrq_n_s32(level_a, 8), mean_a); \
                int32x4_t dn_a = vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(d_v_a), vget_low_s32(inv_std_a)), 16), vshrn_n_s64(vmull_s32(vget_high_s32(d_v_a), vget_high_s32(inv_std_a)), 16)); \
                int32x4_t lvb5_a = zero_v; \
                if (LVB_T1 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t1)); \
                if (LVB_T2 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t2)); \
                if (LVB_T3 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t3)); \
                if (LVB_T4 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t4)); \
                if (LVB_T5 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t5)); \
                int32x4_t ctx_v_a = vmlaq_s32(ctx_base_a, lvb5_a, lvb_m_v); \
                int32_t ctx0 = vgetq_lane_s32(ctx_v_a, 0); \
                int32_t ctx1 = vgetq_lane_s32(ctx_v_a, 1); \
                int32_t ctx2 = vgetq_lane_s32(ctx_v_a, 2); \
                int32_t ctx3 = vgetq_lane_s32(ctx_v_a, 3); \
                uint32_t slot0 = st0 & 8191; \
                uint64_t v0 = merged[(uint64_t)ctx0 * (8192 >> BSHIFT) + (slot0 >> BSHIFT)]; \
                uint32_t sym0 = (uint32_t)(((v0) >> 41) & 0x7f) | (uint32_t)(((v0) >> 31) & 0x80); \
                uint32_t f0 = (uint32_t)(v0 & 65535); \
                uint32_t c0 = (uint32_t)((v0 >> 16) & 65535); \
                if (__builtin_expect(slot0 - c0 >= f0, 0)) { \
                    uint32_t s2_0 = nxt[(uint64_t)ctx0 * 144 + sym0]; \
                    uint64_t v2_0 = fc[(uint64_t)ctx0 * 144 + s2_0]; \
                    uint32_t f2_0 = (uint32_t)(v2_0 & 65535), c2_0 = (uint32_t)((v2_0 >> 16) & 65535); \
                    if (slot0 - c2_0 < f2_0) { v0 = v2_0; f0 = f2_0; c0 = c2_0; } \
                    else { FcV x_; x_.v = v2_0; x_.f = f2_0; x_.c = c2_0; if (slow_walk(&x_, ctx0, slot0, s2_0, fc, nxt)) return 11; v0 = x_.v; f0 = x_.f; c0 = x_.c; } \
                } \
                uint32_t stv0 = f0 * (st0 >> 13) + slot0 - c0; \
                uint32_t wb0 = load16(comp + (uint32_t)pbp0); \
                uint32_t st1_0 = (stv0 << 8) | (wb0 & 0xff); \
                uint32_t st2_0 = (st1_0 << 8) | (wb0 >> 8); \
                uint32_t st12_0 = stv0 < 32768u ? st2_0 : st1_0; \
                st0 = stv0 < 8388608u ? st12_0 : stv0; \
                uint32_t eb0 = (uint32_t)((v0 >> 32) & 63); \
                uint64_t w0 = load64(comp + (pbp0 >> 35)); \
                uint32_t ev0 = (uint32_t)((w0 >> ((pbp0 >> 32) & 7)) & ((1ULL << eb0) - 1)); \
                pbp0 += (uint64_t)((stv0 < 8388608u) + (stv0 < 32768u)) + ((uint64_t)eb0 << 32); \
                int32_t ris0 = (int32_t)(v0 >> 48) + (int32_t)ev0; \
                int32_t ri0_0 = ((v0 >> 40) & 1) ? -ris0 : ris0; \
                uint32_t slot1 = st1 & 8191; \
                uint64_t v1 = merged[(uint64_t)ctx1 * (8192 >> BSHIFT) + (slot1 >> BSHIFT)]; \
                uint32_t sym1 = (uint32_t)(((v1) >> 41) & 0x7f) | (uint32_t)(((v1) >> 31) & 0x80); \
                uint32_t f1 = (uint32_t)(v1 & 65535); \
                uint32_t c1 = (uint32_t)((v1 >> 16) & 65535); \
                if (__builtin_expect(slot1 - c1 >= f1, 0)) { \
                    uint32_t s2_1 = nxt[(uint64_t)ctx1 * 144 + sym1]; \
                    uint64_t v2_1 = fc[(uint64_t)ctx1 * 144 + s2_1]; \
                    uint32_t f2_1 = (uint32_t)(v2_1 & 65535), c2_1 = (uint32_t)((v2_1 >> 16) & 65535); \
                    if (slot1 - c2_1 < f2_1) { v1 = v2_1; f1 = f2_1; c1 = c2_1; } \
                    else { FcV x_; x_.v = v2_1; x_.f = f2_1; x_.c = c2_1; if (slow_walk(&x_, ctx1, slot1, s2_1, fc, nxt)) return 11; v1 = x_.v; f1 = x_.f; c1 = x_.c; } \
                } \
                uint32_t stv1 = f1 * (st1 >> 13) + slot1 - c1; \
                uint32_t wb1 = load16(comp + (uint32_t)pbp1); \
                uint32_t st1_1 = (stv1 << 8) | (wb1 & 0xff); \
                uint32_t st2_1 = (st1_1 << 8) | (wb1 >> 8); \
                uint32_t st12_1 = stv1 < 32768u ? st2_1 : st1_1; \
                st1 = stv1 < 8388608u ? st12_1 : stv1; \
                uint32_t eb1 = (uint32_t)((v1 >> 32) & 63); \
                uint64_t w1 = load64(comp + (pbp1 >> 35)); \
                uint32_t ev1 = (uint32_t)((w1 >> ((pbp1 >> 32) & 7)) & ((1ULL << eb1) - 1)); \
                pbp1 += (uint64_t)((stv1 < 8388608u) + (stv1 < 32768u)) + ((uint64_t)eb1 << 32); \
                int32_t ris1 = (int32_t)(v1 >> 48) + (int32_t)ev1; \
                int32_t ri0_1 = ((v1 >> 40) & 1) ? -ris1 : ris1; \
                uint32_t slot2 = st2 & 8191; \
                uint64_t v2 = merged[(uint64_t)ctx2 * (8192 >> BSHIFT) + (slot2 >> BSHIFT)]; \
                uint32_t sym2 = (uint32_t)(((v2) >> 41) & 0x7f) | (uint32_t)(((v2) >> 31) & 0x80); \
                uint32_t f2 = (uint32_t)(v2 & 65535); \
                uint32_t c2 = (uint32_t)((v2 >> 16) & 65535); \
                if (__builtin_expect(slot2 - c2 >= f2, 0)) { \
                    uint32_t s2_2 = nxt[(uint64_t)ctx2 * 144 + sym2]; \
                    uint64_t v2_2 = fc[(uint64_t)ctx2 * 144 + s2_2]; \
                    uint32_t f2_2 = (uint32_t)(v2_2 & 65535), c2_2 = (uint32_t)((v2_2 >> 16) & 65535); \
                    if (slot2 - c2_2 < f2_2) { v2 = v2_2; f2 = f2_2; c2 = c2_2; } \
                    else { FcV x_; x_.v = v2_2; x_.f = f2_2; x_.c = c2_2; if (slow_walk(&x_, ctx2, slot2, s2_2, fc, nxt)) return 11; v2 = x_.v; f2 = x_.f; c2 = x_.c; } \
                } \
                uint32_t stv2 = f2 * (st2 >> 13) + slot2 - c2; \
                uint32_t wb2 = load16(comp + (uint32_t)pbp2); \
                uint32_t st1_2 = (stv2 << 8) | (wb2 & 0xff); \
                uint32_t st2_2 = (st1_2 << 8) | (wb2 >> 8); \
                uint32_t st12_2 = stv2 < 32768u ? st2_2 : st1_2; \
                st2 = stv2 < 8388608u ? st12_2 : stv2; \
                uint32_t eb2 = (uint32_t)((v2 >> 32) & 63); \
                uint64_t w2 = load64(comp + (pbp2 >> 35)); \
                uint32_t ev2 = (uint32_t)((w2 >> ((pbp2 >> 32) & 7)) & ((1ULL << eb2) - 1)); \
                pbp2 += (uint64_t)((stv2 < 8388608u) + (stv2 < 32768u)) + ((uint64_t)eb2 << 32); \
                int32_t ris2 = (int32_t)(v2 >> 48) + (int32_t)ev2; \
                int32_t ri0_2 = ((v2 >> 40) & 1) ? -ris2 : ris2; \
                uint32_t slot3 = st3 & 8191; \
                uint64_t v3 = merged[(uint64_t)ctx3 * (8192 >> BSHIFT) + (slot3 >> BSHIFT)]; \
                uint32_t sym3 = (uint32_t)(((v3) >> 41) & 0x7f) | (uint32_t)(((v3) >> 31) & 0x80); \
                uint32_t f3 = (uint32_t)(v3 & 65535); \
                uint32_t c3 = (uint32_t)((v3 >> 16) & 65535); \
                if (__builtin_expect(slot3 - c3 >= f3, 0)) { \
                    uint32_t s2_3 = nxt[(uint64_t)ctx3 * 144 + sym3]; \
                    uint64_t v2_3 = fc[(uint64_t)ctx3 * 144 + s2_3]; \
                    uint32_t f2_3 = (uint32_t)(v2_3 & 65535), c2_3 = (uint32_t)((v2_3 >> 16) & 65535); \
                    if (slot3 - c2_3 < f2_3) { v3 = v2_3; f3 = f2_3; c3 = c2_3; } \
                    else { FcV x_; x_.v = v2_3; x_.f = f2_3; x_.c = c2_3; if (slow_walk(&x_, ctx3, slot3, s2_3, fc, nxt)) return 11; v3 = x_.v; f3 = x_.f; c3 = x_.c; } \
                } \
                uint32_t stv3 = f3 * (st3 >> 13) + slot3 - c3; \
                uint32_t wb3 = load16(comp + (uint32_t)pbp3); \
                uint32_t st1_3 = (stv3 << 8) | (wb3 & 0xff); \
                uint32_t st2_3 = (st1_3 << 8) | (wb3 >> 8); \
                uint32_t st12_3 = stv3 < 32768u ? st2_3 : st1_3; \
                st3 = stv3 < 8388608u ? st12_3 : stv3; \
                uint32_t eb3 = (uint32_t)((v3 >> 32) & 63); \
                uint64_t w3 = load64(comp + (pbp3 >> 35)); \
                uint32_t ev3 = (uint32_t)((w3 >> ((pbp3 >> 32) & 7)) & ((1ULL << eb3) - 1)); \
                pbp3 += (uint64_t)((stv3 < 8388608u) + (stv3 < 32768u)) + ((uint64_t)eb3 << 32); \
                int32_t ris3 = (int32_t)(v3 >> 48) + (int32_t)ev3; \
                int32_t ri0_3 = ((v3 >> 40) & 1) ? -ris3 : ris3; \
                int32x4_t ri0_v_a = vsetq_lane_s32(ri0_0, vsetq_lane_s32(ri0_1, vsetq_lane_s32(ri0_2, vsetq_lane_s32(ri0_3, zero_v, 3), 2), 1), 0); \
                int32x4_t ri_v_a = vaddq_s32(ri0_v_a, vshrq_n_s32(vmulq_s32(prev_ri_a, ar1_a), 8)); \
                int32x4_t round_v_a = vshrq_n_s32(vaddq_s32(level_a, c127_v), 8); \
                int32x4_t x_v_a = vaddq_s32(round_v_a, ri_v_a); \
                store16(dst + at0, vgetq_lane_s32(x_v_a, 0)); \
                store16(dst + at1, vgetq_lane_s32(x_v_a, 1)); \
                store16(dst + at2, vgetq_lane_s32(x_v_a, 2)); \
                store16(dst + at3, vgetq_lane_s32(x_v_a, 3)); \
                at0 += 2; \
                at1 += 2; \
                at2 += 2; \
                at3 += 2; \
                int32x4_t a_v_a = vabsq_s32(ri_v_a); \
                int32x4_t w0_v_a = vshrq_n_s32(vmulq_s32(vsubq_s32(a_v_a, vsubq_s32(T_a, ramp_a)), inv_ramp_a), 8); \
                int32x4_t w_v_a = vbslq_s32(vreinterpretq_u32_s32(vcgeq_s32(a_v_a, vaddq_s32(T_a, ramp_a))), c256_v, vmaxq_s32(w0_v_a, zero_v)); \
                int32x4_t agc_a = vminq_s32(age_a, c63_v); \
                int32x4_t k0b_v_a = v4i(k0b_tab[0*64 + (vgetq_lane_s32(agc_a, 0) & 63)], k0b_tab[1*64 + (vgetq_lane_s32(agc_a, 1) & 63)], k0b_tab[2*64 + (vgetq_lane_s32(agc_a, 2) & 63)], k0b_tab[3*64 + (vgetq_lane_s32(agc_a, 3) & 63)]); \
                int32x4_t lvl_u_a = vaddq_s32(level_a, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(ri_v_a), vget_low_s32(k0b_v_a)), 8), vshrn_n_s64(vmull_high_s32(ri_v_a, k0b_v_a), 8))); \
                int32x4_t diff_a = vsubq_s32(vshlq_n_s32(x_v_a, 8), lvl_u_a); \
                int32x4_t level_new_a = vaddq_s32(lvl_u_a, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(w_v_a), vget_low_s32(diff_a)), 8), vshrn_n_s64(vmull_high_s32(w_v_a, diff_a), 8))); \
                uint32x4_t reset_a = vcgtq_s32(w_v_a, rst_a); \
                int32x4_t age_new_a = vbslq_s32(reset_a, zero_v, vaddq_s32(age_a, c1_v)); \
                uint32x4_t hit_a = vcgeq_s32(age_new_a, thr_a); \
                int32x4_t agb_inc_a = vminq_s32(vbslq_s32(hit_a, vaddq_s32(agb_a, c1_v), agb_a), c8_v); \
                int32x4_t thr_next_a = vbslq_s32(vcltq_s32(thr_a, c4_v), vaddq_s32(thr_a, c1_v), vshlq_n_s32(thr_a, 1)); \
                int32x4_t thr_upd_a = vbslq_s32(hit_a, thr_next_a, thr_a); \
                agb_a = vbslq_s32(reset_a, zero_v, agb_inc_a); \
                thr_a = vbslq_s32(reset_a, c1_v, thr_upd_a); \
                age_a = age_new_a; \
                prev_a = ri_v_a; \
                prev_ri_a = ri_v_a; \
                level_a = level_new_a; \
                int32x4_t agb_c_a = vminq_s32(agb_a, agb_max_v); \
                int32x4_t ap_v_a = vabsq_s32(ri_v_a); \
                int32x4_t pab_v_a = vsubq_s32(zero_v, vcmp_ge(ap_v_a, pab_t1)); \
                pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t2)); \
                if (PAB_T3 != 2147483647) pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t3)); \
                if (PAB_T4 != 2147483647) pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t4)); \
                int32x4_t pv_v_a = vsubq_s32(zero_v, vcgtq_s32(zero_v, ri_v_a)); \
                ctx_base_a = vaddq_s32(vaddq_s32(vmulq_s32(agb_c_a, agb_m_v), vmulq_s32(pab_v_a, pab_m_v)), vaddq_s32(vmulq_s32(pv_v_a, pv_m_v), vmulq_s32(s2c_a, s2_m_v))); \
            i++; \
        } \
    } \
    int32_t level_arr[4], prev_arr[4], age_arr[4], pri_arr[4]; \
    vst1q_s32(level_arr + 0, level_a); vst1q_s32(prev_arr + 0, prev_a); vst1q_s32(age_arr + 0, age_a); vst1q_s32(pri_arr + 0, prev_ri_a); \
    { ScmLaneState *s_ = &states[ci0]; s_->st = st0; s_->pbp = pbp0; s_->at = at0; s_->rem = rem0 - m; s_->level = level_arr[0]; s_->prev = prev_arr[0]; s_->age = (uint32_t)age_arr[0]; s_->prev_ri = pri_arr[0]; } \
    { ScmLaneState *s_ = &states[ci1]; s_->st = st1; s_->pbp = pbp1; s_->at = at1; s_->rem = rem1 - m; s_->level = level_arr[1]; s_->prev = prev_arr[1]; s_->age = (uint32_t)age_arr[1]; s_->prev_ri = pri_arr[1]; } \
    { ScmLaneState *s_ = &states[ci2]; s_->st = st2; s_->pbp = pbp2; s_->at = at2; s_->rem = rem2 - m; s_->level = level_arr[2]; s_->prev = prev_arr[2]; s_->age = (uint32_t)age_arr[2]; s_->prev_ri = pri_arr[2]; } \
    { ScmLaneState *s_ = &states[ci3]; s_->st = st3; s_->pbp = pbp3; s_->at = at3; s_->rem = rem3 - m; s_->level = level_arr[3]; s_->prev = prev_arr[3]; s_->age = (uint32_t)age_arr[3]; s_->prev_ri = pri_arr[3]; } \
    return 0; \
}

#define DEFINE_G4SM(NAME, MODE, BSHIFT, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4) \
    DEFINE_G4SM_BODY(NAME, MODE, BSHIFT, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4)

DEFINE_G8SM(g8sm4_mode0, 0, 2, 8, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4SM(g4sm4_mode0, 0, 2, 8, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G8SM(g8sm8_mode0, 0, 3, 8, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4SM(g4sm8_mode0, 0, 3, 8, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G8SM(g8sm16_mode0, 0, 4, 8, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4SM(g4sm16_mode0, 0, 4, 8, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G8SM(g8sm4_mode1, 1, 2, 4, 72, 12, 4, 2, 1, -16, -6, 0, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4SM(g4sm4_mode1, 1, 2, 4, 72, 12, 4, 2, 1, -16, -6, 0, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G8SM(g8sm8_mode1, 1, 3, 4, 72, 12, 4, 2, 1, -16, -6, 0, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4SM(g4sm8_mode1, 1, 3, 4, 72, 12, 4, 2, 1, -16, -6, 0, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G8SM(g8sm16_mode1, 1, 4, 4, 72, 12, 4, 2, 1, -16, -6, 0, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4SM(g4sm16_mode1, 1, 4, 4, 72, 12, 4, 2, 1, -16, -6, 0, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G8SM(g8sm4_mode2, 2, 2, 4, 48, 12, 4, 2, 1, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4SM(g4sm4_mode2, 2, 2, 4, 48, 12, 4, 2, 1, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G8SM(g8sm8_mode2, 2, 3, 4, 48, 12, 4, 2, 1, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4SM(g4sm8_mode2, 2, 3, 4, 48, 12, 4, 2, 1, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G8SM(g8sm16_mode2, 2, 4, 4, 48, 12, 4, 2, 1, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4SM(g4sm16_mode2, 2, 4, 4, 48, 12, 4, 2, 1, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G8SM(g8sm4_mode3, 3, 2, 4, 24, 6, 2, 1, 0, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4SM(g4sm4_mode3, 3, 2, 4, 24, 6, 2, 1, 0, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G8SM(g8sm8_mode3, 3, 3, 4, 24, 6, 2, 1, 0, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4SM(g4sm8_mode3, 3, 3, 4, 24, 6, 2, 1, 0, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G8SM(g8sm16_mode3, 3, 4, 4, 24, 6, 2, 1, 0, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4SM(g4sm16_mode3, 3, 4, 4, 24, 6, 2, 1, 0, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G8SM(g8sm4_mode4, 4, 2, 8, 60, 10, 2, 1, 0, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4SM(g4sm4_mode4, 4, 2, 8, 60, 10, 2, 1, 0, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G8SM(g8sm8_mode4, 4, 3, 8, 60, 10, 2, 1, 0, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4SM(g4sm8_mode4, 4, 3, 8, 60, 10, 2, 1, 0, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G8SM(g8sm16_mode4, 4, 4, 8, 60, 10, 2, 1, 0, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4SM(g4sm16_mode4, 4, 4, 8, 60, 10, 2, 1, 0, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G8SM(g8sm4_mode5, 5, 2, 4, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4SM(g4sm4_mode5, 5, 2, 4, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G8SM(g8sm8_mode5, 5, 3, 4, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4SM(g4sm8_mode5, 5, 3, 4, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G8SM(g8sm16_mode5, 5, 4, 4, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4SM(g4sm16_mode5, 5, 4, 4, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)

#define DEFINE_G8V_BODY(NAME, MODE, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4) \
static int NAME(const uint8_t *restrict comp, uint64_t comp_len, \
                const uint64_t *restrict fc, const uint8_t *restrict clut, const uint8_t *restrict nxt, \
                const ScmChunk *restrict chunks, const ScmParams *restrict params, const uint8_t *restrict cfgs, \
                uint8_t *restrict dst, uint64_t dst_len, \
                uint32_t ci0, uint32_t ci1, uint32_t ci2, uint32_t ci3, uint32_t ci4, uint32_t ci5, uint32_t ci6, uint32_t ci7, uint32_t nctx, ScmLaneState *restrict states) { \
    const uint64_t *restrict merged = 0; (void)merged; (void)nctx; \
    const ScmChunk *ch0 = &chunks[ci0]; \
    const ScmChunk *ch1 = &chunks[ci1]; \
    const ScmChunk *ch2 = &chunks[ci2]; \
    const ScmChunk *ch3 = &chunks[ci3]; \
    const ScmChunk *ch4 = &chunks[ci4]; \
    const ScmChunk *ch5 = &chunks[ci5]; \
    const ScmChunk *ch6 = &chunks[ci6]; \
    const ScmChunk *ch7 = &chunks[ci7]; \
    LaneCfg cf0, cf1, cf2, cf3, cf4, cf5, cf6, cf7; \
    lane_cfg(ch0, params, cfgs, &cf0); \
    lane_cfg(ch1, params, cfgs, &cf1); \
    lane_cfg(ch2, params, cfgs, &cf2); \
    lane_cfg(ch3, params, cfgs, &cf3); \
    lane_cfg(ch4, params, cfgs, &cf4); \
    lane_cfg(ch5, params, cfgs, &cf5); \
    lane_cfg(ch6, params, cfgs, &cf6); \
    lane_cfg(ch7, params, cfgs, &cf7); \
    uint64_t m = states[ci0].rem; \
    if (states[ci1].rem < m) m = states[ci1].rem; \
    if (states[ci2].rem < m) m = states[ci2].rem; \
    if (states[ci3].rem < m) m = states[ci3].rem; \
    if (states[ci4].rem < m) m = states[ci4].rem; \
    if (states[ci5].rem < m) m = states[ci5].rem; \
    if (states[ci6].rem < m) m = states[ci6].rem; \
    if (states[ci7].rem < m) m = states[ci7].rem; \
    if (m == 0) return 0; \
    uint64_t rem0 = states[ci0].rem; \
    uint64_t rem1 = states[ci1].rem; \
    uint64_t rem2 = states[ci2].rem; \
    uint64_t rem3 = states[ci3].rem; \
    uint64_t rem4 = states[ci4].rem; \
    uint64_t rem5 = states[ci5].rem; \
    uint64_t rem6 = states[ci6].rem; \
    uint64_t rem7 = states[ci7].rem; \
    if (states[ci0].at + 2 * m > dst_len || states[ci1].at + 2 * m > dst_len || states[ci2].at + 2 * m > dst_len || states[ci3].at + 2 * m > dst_len || states[ci4].at + 2 * m > dst_len || states[ci5].at + 2 * m > dst_len || states[ci6].at + 2 * m > dst_len || states[ci7].at + 2 * m > dst_len) return 1; \
    uint32_t bp0 = (uint32_t)(states[ci0].pbp >> 32); \
    uint32_t bp1 = (uint32_t)(states[ci1].pbp >> 32); \
    uint32_t bp2 = (uint32_t)(states[ci2].pbp >> 32); \
    uint32_t bp3 = (uint32_t)(states[ci3].pbp >> 32); \
    uint32_t bp4 = (uint32_t)(states[ci4].pbp >> 32); \
    uint32_t bp5 = (uint32_t)(states[ci5].pbp >> 32); \
    uint32_t bp6 = (uint32_t)(states[ci6].pbp >> 32); \
    uint32_t bp7 = (uint32_t)(states[ci7].pbp >> 32); \
    uint64_t at0 = states[ci0].at; \
    uint64_t at1 = states[ci1].at; \
    uint64_t at2 = states[ci2].at; \
    uint64_t at3 = states[ci3].at; \
    uint64_t at4 = states[ci4].at; \
    uint64_t at5 = states[ci5].at; \
    uint64_t at6 = states[ci6].at; \
    uint64_t at7 = states[ci7].at; \
    if (comp_len < 8 || comp_len > 0x7FFFFFFFu) return 1; \
    uint64_t clen2 = comp_len - 2, clen8 = comp_len - 8; \
    const int32x4_t T_a = v4i(cf0.T, cf1.T, cf2.T, cf3.T); \
    const int32x4_t ramp_a = v4i(cf0.ramp, cf1.ramp, cf2.ramp, cf3.ramp); \
    const int32x4_t inv_ramp_a = v4i(cf0.inv_ramp, cf1.inv_ramp, cf2.inv_ramp, cf3.inv_ramp); \
    const int32x4_t ar1_a = v4i(cf0.ar1, cf1.ar1, cf2.ar1, cf3.ar1); \
    const int32x4_t rst_a = v4i(cf0.rst, cf1.rst, cf2.rst, cf3.rst); \
    const int32x4_t inv_std_a = v4i(cf0.inv_std, cf1.inv_std, cf2.inv_std, cf3.inv_std); \
    const int32x4_t mean_a = v4i(cf0.mean, cf1.mean, cf2.mean, cf3.mean); \
    const int32x4_t s2c_a = v4i(cf0.s2c, cf1.s2c, cf2.s2c, cf3.s2c); \
    const int32x4_t T_b = v4i(cf4.T, cf5.T, cf6.T, cf7.T); \
    const int32x4_t ramp_b = v4i(cf4.ramp, cf5.ramp, cf6.ramp, cf7.ramp); \
    const int32x4_t inv_ramp_b = v4i(cf4.inv_ramp, cf5.inv_ramp, cf6.inv_ramp, cf7.inv_ramp); \
    const int32x4_t ar1_b = v4i(cf4.ar1, cf5.ar1, cf6.ar1, cf7.ar1); \
    const int32x4_t rst_b = v4i(cf4.rst, cf5.rst, cf6.rst, cf7.rst); \
    const int32x4_t inv_std_b = v4i(cf4.inv_std, cf5.inv_std, cf6.inv_std, cf7.inv_std); \
    const int32x4_t mean_b = v4i(cf4.mean, cf5.mean, cf6.mean, cf7.mean); \
    const int32x4_t s2c_b = v4i(cf4.s2c, cf5.s2c, cf6.s2c, cf7.s2c); \
    const int32x4_t lvb_t1 = vdupq_n_s32(LVB_T1); \
    const int32x4_t lvb_t2 = vdupq_n_s32(LVB_T2); \
    const int32x4_t lvb_t3 = vdupq_n_s32(LVB_T3); \
    const int32x4_t lvb_t4 = vdupq_n_s32(LVB_T4); \
    const int32x4_t lvb_t5 = vdupq_n_s32(LVB_T5); \
    const int32x4_t pab_t1 = vdupq_n_s32(PAB_T1); \
    const int32x4_t pab_t2 = vdupq_n_s32(PAB_T2); \
    const int32x4_t pab_t3 = vdupq_n_s32(PAB_T3); \
    const int32x4_t pab_t4 = vdupq_n_s32(PAB_T4); \
    const int32x4_t agb_max_v = vdupq_n_s32(AGB_MAX); \
    const int32x4_t agb_m_v = vdupq_n_s32(AGB_M); \
    const int32x4_t lvb_m_v = vdupq_n_s32(LVB_M); \
    const int32x4_t pab_m_v = vdupq_n_s32(PAB_M); \
    const int32x4_t pv_m_v = vdupq_n_s32(PV_M); \
    const int32x4_t s2_m_v = vdupq_n_s32(S2_M); \
    const int32x4_t zero_v = vdupq_n_s32(0); \
    const int32x4_t c127_v = vdupq_n_s32(127); \
    const int32x4_t c255_v = vdupq_n_s32(255); \
    const int32x4_t c256_v = vdupq_n_s32(256); \
    const int32x4_t c63_v = vdupq_n_s32(63); \
    const int32x4_t c8_v = vdupq_n_s32(8); \
    const int32x4_t c4_v = vdupq_n_s32(4); \
    const int32x4_t c1_v = vdupq_n_s32(1); \
    uint32x4_t st_v_a = v4i((int32_t)states[ci0].st, (int32_t)states[ci1].st, (int32_t)states[ci2].st, (int32_t)states[ci3].st); \
    uint32x4_t p_v_a = v4i((int32_t)(uint32_t)states[ci0].pbp, (int32_t)(uint32_t)states[ci1].pbp, (int32_t)(uint32_t)states[ci2].pbp, (int32_t)(uint32_t)states[ci3].pbp); \
    int32x4_t level_a = v4i(states[ci0].level, states[ci1].level, states[ci2].level, states[ci3].level); \
    int32x4_t prev_a = v4i(states[ci0].prev, states[ci1].prev, states[ci2].prev, states[ci3].prev); \
    int32x4_t age_a = v4i((int32_t)states[ci0].age, (int32_t)states[ci1].age, (int32_t)states[ci2].age, (int32_t)states[ci3].age); \
    int32x4_t prev_ri_a = v4i(states[ci0].prev_ri, states[ci1].prev_ri, states[ci2].prev_ri, states[ci3].prev_ri); \
    int32x4_t agb_a = zero_v; \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(1))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(2))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(3))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(4))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(8))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(16))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(32))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(64))); \
    agb_a = vminq_s32(agb_a, c8_v); \
    int32x4_t thr_a = vdupq_n_s32(128); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(64)), vdupq_n_s32(64), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(32)), vdupq_n_s32(32), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(16)), vdupq_n_s32(16), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(8)), vdupq_n_s32(8), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(4)), vdupq_n_s32(4), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(3)), vdupq_n_s32(3), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(2)), vdupq_n_s32(2), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(1)), vdupq_n_s32(1), thr_a); \
    int32x4_t agb_c0_a = vminq_s32(agb_a, agb_max_v); \
    int32x4_t ap0_a = vabsq_s32(prev_a); \
    int32x4_t pab0_a = vsubq_s32(zero_v, vcmp_ge(ap0_a, pab_t1)); \
    pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t2)); \
    if (PAB_T3 != 2147483647) pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t3)); \
    if (PAB_T4 != 2147483647) pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t4)); \
    int32x4_t pv0_a = vsubq_s32(zero_v, vcgtq_s32(zero_v, prev_a)); \
    int32x4_t ctx_base_a = vaddq_s32(vaddq_s32(vmulq_s32(agb_c0_a, agb_m_v), vmulq_s32(pab0_a, pab_m_v)), vaddq_s32(vmulq_s32(pv0_a, pv_m_v), vmulq_s32(s2c_a, s2_m_v))); \
    uint32x4_t st_v_b = v4i((int32_t)states[ci4].st, (int32_t)states[ci5].st, (int32_t)states[ci6].st, (int32_t)states[ci7].st); \
    uint32x4_t p_v_b = v4i((int32_t)(uint32_t)states[ci4].pbp, (int32_t)(uint32_t)states[ci5].pbp, (int32_t)(uint32_t)states[ci6].pbp, (int32_t)(uint32_t)states[ci7].pbp); \
    int32x4_t level_b = v4i(states[ci4].level, states[ci5].level, states[ci6].level, states[ci7].level); \
    int32x4_t prev_b = v4i(states[ci4].prev, states[ci5].prev, states[ci6].prev, states[ci7].prev); \
    int32x4_t age_b = v4i((int32_t)states[ci4].age, (int32_t)states[ci5].age, (int32_t)states[ci6].age, (int32_t)states[ci7].age); \
    int32x4_t prev_ri_b = v4i(states[ci4].prev_ri, states[ci5].prev_ri, states[ci6].prev_ri, states[ci7].prev_ri); \
    int32x4_t agb_b = zero_v; \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(1))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(2))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(3))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(4))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(8))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(16))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(32))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(64))); \
    agb_b = vminq_s32(agb_b, c8_v); \
    int32x4_t thr_b = vdupq_n_s32(128); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(64)), vdupq_n_s32(64), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(32)), vdupq_n_s32(32), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(16)), vdupq_n_s32(16), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(8)), vdupq_n_s32(8), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(4)), vdupq_n_s32(4), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(3)), vdupq_n_s32(3), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(2)), vdupq_n_s32(2), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(1)), vdupq_n_s32(1), thr_b); \
    int32x4_t agb_c0_b = vminq_s32(agb_b, agb_max_v); \
    int32x4_t ap0_b = vabsq_s32(prev_b); \
    int32x4_t pab0_b = vsubq_s32(zero_v, vcmp_ge(ap0_b, pab_t1)); \
    pab0_b = vsubq_s32(pab0_b, vcmp_ge(ap0_b, pab_t2)); \
    if (PAB_T3 != 2147483647) pab0_b = vsubq_s32(pab0_b, vcmp_ge(ap0_b, pab_t3)); \
    if (PAB_T4 != 2147483647) pab0_b = vsubq_s32(pab0_b, vcmp_ge(ap0_b, pab_t4)); \
    int32x4_t pv0_b = vsubq_s32(zero_v, vcgtq_s32(zero_v, prev_b)); \
    int32x4_t ctx_base_b = vaddq_s32(vaddq_s32(vmulq_s32(agb_c0_b, agb_m_v), vmulq_s32(pab0_b, pab_m_v)), vaddq_s32(vmulq_s32(pv0_b, pv_m_v), vmulq_s32(s2c_b, s2_m_v))); \
    int32_t k0b_tab[512]; \
    build_k0b(k0b_tab + 0, cf0.km, cf0.k0m); \
    build_k0b(k0b_tab + 64, cf1.km, cf1.k0m); \
    build_k0b(k0b_tab + 128, cf2.km, cf2.k0m); \
    build_k0b(k0b_tab + 192, cf3.km, cf3.k0m); \
    build_k0b(k0b_tab + 256, cf4.km, cf4.k0m); \
    build_k0b(k0b_tab + 320, cf5.km, cf5.k0m); \
    build_k0b(k0b_tab + 384, cf6.km, cf6.k0m); \
    build_k0b(k0b_tab + 448, cf7.km, cf7.k0m); \
    uint64_t i = 0; \
    while (i < m) { \
        uint32_t p0 = vgetq_lane_u32(p_v_a, 0); \
        uint32_t p1 = vgetq_lane_u32(p_v_a, 1); \
        uint32_t p2 = vgetq_lane_u32(p_v_a, 2); \
        uint32_t p3 = vgetq_lane_u32(p_v_a, 3); \
        uint32_t p4 = vgetq_lane_u32(p_v_b, 0); \
        uint32_t p5 = vgetq_lane_u32(p_v_b, 1); \
        uint32_t p6 = vgetq_lane_u32(p_v_b, 2); \
        uint32_t p7 = vgetq_lane_u32(p_v_b, 3); \
        uint64_t by0 = (uint64_t)(bp0 >> 3); \
        uint64_t by1 = (uint64_t)(bp1 >> 3); \
        uint64_t by2 = (uint64_t)(bp2 >> 3); \
        uint64_t by3 = (uint64_t)(bp3 >> 3); \
        uint64_t by4 = (uint64_t)(bp4 >> 3); \
        uint64_t by5 = (uint64_t)(bp5 >> 3); \
        uint64_t by6 = (uint64_t)(bp6 >> 3); \
        uint64_t by7 = (uint64_t)(bp7 >> 3); \
        if (p0 > clen2 || p1 > clen2 || p2 > clen2 || p3 > clen2 || p4 > clen2 || p5 > clen2 || p6 > clen2 || p7 > clen2 || by0 > clen8 || by1 > clen8 || by2 > clen8 || by3 > clen8 || by4 > clen8 || by5 > clen8 || by6 > clen8 || by7 > clen8) return 16; \
        uint64_t safe = m - i; \
        uint64_t lim; \
        lim = ((clen2 - p0) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p1) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p2) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p3) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p4) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p5) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p6) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p7) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by0) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by1) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by2) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by3) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by4) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by5) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by6) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by7) >> 3) + 1; if (lim < safe) safe = lim; \
        uint64_t i_end = i + safe; \
        while (i < i_end) { \
                int32x4_t d_v_a = vsubq_s32(vshrq_n_s32(level_a, 8), mean_a); \
                int32x4_t dn_a = vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(d_v_a), vget_low_s32(inv_std_a)), 16), vshrn_n_s64(vmull_s32(vget_high_s32(d_v_a), vget_high_s32(inv_std_a)), 16)); \
                int32x4_t lvb5_a = zero_v; \
                if (LVB_T1 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t1)); \
                if (LVB_T2 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t2)); \
                if (LVB_T3 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t3)); \
                if (LVB_T4 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t4)); \
                if (LVB_T5 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t5)); \
                int32x4_t ctx_v_a = vmlaq_s32(ctx_base_a, lvb5_a, lvb_m_v); \
                int32_t ctx0 = vgetq_lane_s32(ctx_v_a, 0); \
                int32_t ctx1 = vgetq_lane_s32(ctx_v_a, 1); \
                int32_t ctx2 = vgetq_lane_s32(ctx_v_a, 2); \
                int32_t ctx3 = vgetq_lane_s32(ctx_v_a, 3); \
                uint32x4_t slot_v_a = vandq_u32(st_v_a, vdupq_n_u32(8191)); \
                uint32_t slot0 = vgetq_lane_u32(slot_v_a, 0); \
                uint32_t slot1 = vgetq_lane_u32(slot_v_a, 1); \
                uint32_t slot2 = vgetq_lane_u32(slot_v_a, 2); \
                uint32_t slot3 = vgetq_lane_u32(slot_v_a, 3); \
                LANE_LOOKUP(0, 3, ctx0, slot0, v0, f0, c0, sym0) \
                LANE_LOOKUP(0, 3, ctx1, slot1, v1, f1, c1, sym1) \
                LANE_LOOKUP(0, 3, ctx2, slot2, v2, f2, c2, sym2) \
                LANE_LOOKUP(0, 3, ctx3, slot3, v3, f3, c3, sym3) \
                int32x4_t lo_v_a = v4i((int32_t)v0, (int32_t)v1, (int32_t)v2, (int32_t)v3); \
                uint32x4_t f_v_a = vandq_u32(vreinterpretq_u32_s32(lo_v_a), vdupq_n_u32(65535)); \
                uint32x4_t c_v_a = vshrq_n_u32(vreinterpretq_u32_s32(lo_v_a), 16); \
                uint32x4_t stv_v_a = vsubq_u32(vaddq_u32(vmulq_u32(f_v_a, vshrq_n_u32(st_v_a, 13)), slot_v_a), c_v_a); \
                uint32_t p0 = vgetq_lane_u32(p_v_a, 0); \
                uint32_t p1 = vgetq_lane_u32(p_v_a, 1); \
                uint32_t p2 = vgetq_lane_u32(p_v_a, 2); \
                uint32_t p3 = vgetq_lane_u32(p_v_a, 3); \
                uint32_t wb0 = load16(comp + p0); \
                uint32_t wb1 = load16(comp + p1); \
                uint32_t wb2 = load16(comp + p2); \
                uint32_t wb3 = load16(comp + p3); \
                uint32x4_t wb_v_a = v4i((int32_t)wb0, (int32_t)wb1, (int32_t)wb2, (int32_t)wb3); \
                uint32x4_t b0_v_a = vandq_u32(wb_v_a, vdupq_n_u32(255)); \
                uint32x4_t b1_v_a = vshrq_n_u32(wb_v_a, 8); \
                uint32x4_t st1_v_a = vorrq_u32(vshlq_n_u32(stv_v_a, 8), b0_v_a); \
                uint32x4_t st2_v_a = vorrq_u32(vshlq_n_u32(st1_v_a, 8), b1_v_a); \
                uint32x4_t m1_a = vcgtq_u32(vdupq_n_u32(32768), stv_v_a); \
                uint32x4_t m2_a = vcgtq_u32(vdupq_n_u32(8388608), stv_v_a); \
                uint32x4_t st12_a = vbslq_u32(m1_a, st2_v_a, st1_v_a); \
                st_v_a = vbslq_u32(m2_a, st12_a, stv_v_a); \
                uint32x4_t inc_v_a = vaddq_u32(vandq_u32(m2_a, vdupq_n_u32(1)), vandq_u32(m1_a, vdupq_n_u32(1))); \
                p_v_a = vaddq_u32(p_v_a, inc_v_a); \
                uint32_t eb0 = (uint32_t)((v0 >> 32) & 63); \
                uint64_t w0 = load64(comp + (bp0 >> 3)); \
                uint32_t ev0 = (uint32_t)((w0 >> (bp0 & 7)) & ((1ULL << eb0) - 1)); \
                bp0 += eb0; \
                int32_t ris0 = (int32_t)(v0 >> 48) + (int32_t)ev0; \
                int32_t ri0_0 = ((v0 >> 40) & 1) ? -ris0 : ris0; \
                uint32_t eb1 = (uint32_t)((v1 >> 32) & 63); \
                uint64_t w1 = load64(comp + (bp1 >> 3)); \
                uint32_t ev1 = (uint32_t)((w1 >> (bp1 & 7)) & ((1ULL << eb1) - 1)); \
                bp1 += eb1; \
                int32_t ris1 = (int32_t)(v1 >> 48) + (int32_t)ev1; \
                int32_t ri0_1 = ((v1 >> 40) & 1) ? -ris1 : ris1; \
                uint32_t eb2 = (uint32_t)((v2 >> 32) & 63); \
                uint64_t w2 = load64(comp + (bp2 >> 3)); \
                uint32_t ev2 = (uint32_t)((w2 >> (bp2 & 7)) & ((1ULL << eb2) - 1)); \
                bp2 += eb2; \
                int32_t ris2 = (int32_t)(v2 >> 48) + (int32_t)ev2; \
                int32_t ri0_2 = ((v2 >> 40) & 1) ? -ris2 : ris2; \
                uint32_t eb3 = (uint32_t)((v3 >> 32) & 63); \
                uint64_t w3 = load64(comp + (bp3 >> 3)); \
                uint32_t ev3 = (uint32_t)((w3 >> (bp3 & 7)) & ((1ULL << eb3) - 1)); \
                bp3 += eb3; \
                int32_t ris3 = (int32_t)(v3 >> 48) + (int32_t)ev3; \
                int32_t ri0_3 = ((v3 >> 40) & 1) ? -ris3 : ris3; \
                int32x4_t ri0_v_a = v4i(ri0_0, ri0_1, ri0_2, ri0_3); \
                int32x4_t ri_v_a = vaddq_s32(ri0_v_a, vshrq_n_s32(vmulq_s32(prev_ri_a, ar1_a), 8)); \
                int32x4_t round_v_a = vshrq_n_s32(vaddq_s32(level_a, c127_v), 8); \
                int32x4_t x_v_a = vaddq_s32(round_v_a, ri_v_a); \
                store16(dst + at0, vgetq_lane_s32(x_v_a, 0)); \
                store16(dst + at1, vgetq_lane_s32(x_v_a, 1)); \
                store16(dst + at2, vgetq_lane_s32(x_v_a, 2)); \
                store16(dst + at3, vgetq_lane_s32(x_v_a, 3)); \
                at0 += 2; \
                at1 += 2; \
                at2 += 2; \
                at3 += 2; \
                int32x4_t a_v_a = vabsq_s32(ri_v_a); \
                int32x4_t w0_v_a = vshrq_n_s32(vmulq_s32(vsubq_s32(a_v_a, vsubq_s32(T_a, ramp_a)), inv_ramp_a), 8); \
                int32x4_t w_v_a = vbslq_s32(vreinterpretq_u32_s32(vcgeq_s32(a_v_a, vaddq_s32(T_a, ramp_a))), c256_v, vmaxq_s32(w0_v_a, zero_v)); \
                int32x4_t agc_a = vminq_s32(age_a, c63_v); \
                int32x4_t k0b_v_a = v4i(k0b_tab[0*64 + (vgetq_lane_s32(agc_a, 0) & 63)], k0b_tab[1*64 + (vgetq_lane_s32(agc_a, 1) & 63)], k0b_tab[2*64 + (vgetq_lane_s32(agc_a, 2) & 63)], k0b_tab[3*64 + (vgetq_lane_s32(agc_a, 3) & 63)]); \
                int32x4_t lvl_u_a = vaddq_s32(level_a, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(ri_v_a), vget_low_s32(k0b_v_a)), 8), vshrn_n_s64(vmull_high_s32(ri_v_a, k0b_v_a), 8))); \
                int32x4_t diff_a = vsubq_s32(vshlq_n_s32(x_v_a, 8), lvl_u_a); \
                int32x4_t level_new_a = vaddq_s32(lvl_u_a, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(w_v_a), vget_low_s32(diff_a)), 8), vshrn_n_s64(vmull_high_s32(w_v_a, diff_a), 8))); \
                uint32x4_t reset_a = vcgtq_s32(w_v_a, rst_a); \
                int32x4_t age_new_a = vbslq_s32(reset_a, zero_v, vaddq_s32(age_a, c1_v)); \
                uint32x4_t hit_a = vcgeq_s32(age_new_a, thr_a); \
                int32x4_t agb_inc_a = vminq_s32(vbslq_s32(hit_a, vaddq_s32(agb_a, c1_v), agb_a), c8_v); \
                int32x4_t thr_next_a = vbslq_s32(vcltq_s32(thr_a, c4_v), vaddq_s32(thr_a, c1_v), vshlq_n_s32(thr_a, 1)); \
                int32x4_t thr_upd_a = vbslq_s32(hit_a, thr_next_a, thr_a); \
                agb_a = vbslq_s32(reset_a, zero_v, agb_inc_a); \
                thr_a = vbslq_s32(reset_a, c1_v, thr_upd_a); \
                age_a = age_new_a; \
                prev_a = ri_v_a; \
                prev_ri_a = ri_v_a; \
                level_a = level_new_a; \
                int32x4_t agb_c_a = vminq_s32(agb_a, agb_max_v); \
                int32x4_t ap_v_a = vabsq_s32(ri_v_a); \
                int32x4_t pab_v_a = vsubq_s32(zero_v, vcmp_ge(ap_v_a, pab_t1)); \
                pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t2)); \
                if (PAB_T3 != 2147483647) pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t3)); \
                if (PAB_T4 != 2147483647) pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t4)); \
                int32x4_t pv_v_a = vsubq_s32(zero_v, vcgtq_s32(zero_v, ri_v_a)); \
                ctx_base_a = vaddq_s32(vaddq_s32(vmulq_s32(agb_c_a, agb_m_v), vmulq_s32(pab_v_a, pab_m_v)), vaddq_s32(vmulq_s32(pv_v_a, pv_m_v), vmulq_s32(s2c_a, s2_m_v))); \
                int32x4_t d_v_b = vsubq_s32(vshrq_n_s32(level_b, 8), mean_b); \
                int32x4_t dn_b = vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(d_v_b), vget_low_s32(inv_std_b)), 16), vshrn_n_s64(vmull_s32(vget_high_s32(d_v_b), vget_high_s32(inv_std_b)), 16)); \
                int32x4_t lvb5_b = zero_v; \
                if (LVB_T1 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t1)); \
                if (LVB_T2 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t2)); \
                if (LVB_T3 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t3)); \
                if (LVB_T4 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t4)); \
                if (LVB_T5 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t5)); \
                int32x4_t ctx_v_b = vmlaq_s32(ctx_base_b, lvb5_b, lvb_m_v); \
                int32_t ctx4 = vgetq_lane_s32(ctx_v_b, 0); \
                int32_t ctx5 = vgetq_lane_s32(ctx_v_b, 1); \
                int32_t ctx6 = vgetq_lane_s32(ctx_v_b, 2); \
                int32_t ctx7 = vgetq_lane_s32(ctx_v_b, 3); \
                uint32x4_t slot_v_b = vandq_u32(st_v_b, vdupq_n_u32(8191)); \
                uint32_t slot4 = vgetq_lane_u32(slot_v_b, 0); \
                uint32_t slot5 = vgetq_lane_u32(slot_v_b, 1); \
                uint32_t slot6 = vgetq_lane_u32(slot_v_b, 2); \
                uint32_t slot7 = vgetq_lane_u32(slot_v_b, 3); \
                LANE_LOOKUP(0, 3, ctx4, slot4, v4, f4, c4, sym4) \
                LANE_LOOKUP(0, 3, ctx5, slot5, v5, f5, c5, sym5) \
                LANE_LOOKUP(0, 3, ctx6, slot6, v6, f6, c6, sym6) \
                LANE_LOOKUP(0, 3, ctx7, slot7, v7, f7, c7, sym7) \
                int32x4_t lo_v_b = v4i((int32_t)v4, (int32_t)v5, (int32_t)v6, (int32_t)v7); \
                uint32x4_t f_v_b = vandq_u32(vreinterpretq_u32_s32(lo_v_b), vdupq_n_u32(65535)); \
                uint32x4_t c_v_b = vshrq_n_u32(vreinterpretq_u32_s32(lo_v_b), 16); \
                uint32x4_t stv_v_b = vsubq_u32(vaddq_u32(vmulq_u32(f_v_b, vshrq_n_u32(st_v_b, 13)), slot_v_b), c_v_b); \
                uint32_t p4 = vgetq_lane_u32(p_v_b, 0); \
                uint32_t p5 = vgetq_lane_u32(p_v_b, 1); \
                uint32_t p6 = vgetq_lane_u32(p_v_b, 2); \
                uint32_t p7 = vgetq_lane_u32(p_v_b, 3); \
                uint32_t wb4 = load16(comp + p4); \
                uint32_t wb5 = load16(comp + p5); \
                uint32_t wb6 = load16(comp + p6); \
                uint32_t wb7 = load16(comp + p7); \
                uint32x4_t wb_v_b = v4i((int32_t)wb4, (int32_t)wb5, (int32_t)wb6, (int32_t)wb7); \
                uint32x4_t b0_v_b = vandq_u32(wb_v_b, vdupq_n_u32(255)); \
                uint32x4_t b1_v_b = vshrq_n_u32(wb_v_b, 8); \
                uint32x4_t st1_v_b = vorrq_u32(vshlq_n_u32(stv_v_b, 8), b0_v_b); \
                uint32x4_t st2_v_b = vorrq_u32(vshlq_n_u32(st1_v_b, 8), b1_v_b); \
                uint32x4_t m1_b = vcgtq_u32(vdupq_n_u32(32768), stv_v_b); \
                uint32x4_t m2_b = vcgtq_u32(vdupq_n_u32(8388608), stv_v_b); \
                uint32x4_t st12_b = vbslq_u32(m1_b, st2_v_b, st1_v_b); \
                st_v_b = vbslq_u32(m2_b, st12_b, stv_v_b); \
                uint32x4_t inc_v_b = vaddq_u32(vandq_u32(m2_b, vdupq_n_u32(1)), vandq_u32(m1_b, vdupq_n_u32(1))); \
                p_v_b = vaddq_u32(p_v_b, inc_v_b); \
                uint32_t eb4 = (uint32_t)((v4 >> 32) & 63); \
                uint64_t w4 = load64(comp + (bp4 >> 3)); \
                uint32_t ev4 = (uint32_t)((w4 >> (bp4 & 7)) & ((1ULL << eb4) - 1)); \
                bp4 += eb4; \
                int32_t ris4 = (int32_t)(v4 >> 48) + (int32_t)ev4; \
                int32_t ri0_4 = ((v4 >> 40) & 1) ? -ris4 : ris4; \
                uint32_t eb5 = (uint32_t)((v5 >> 32) & 63); \
                uint64_t w5 = load64(comp + (bp5 >> 3)); \
                uint32_t ev5 = (uint32_t)((w5 >> (bp5 & 7)) & ((1ULL << eb5) - 1)); \
                bp5 += eb5; \
                int32_t ris5 = (int32_t)(v5 >> 48) + (int32_t)ev5; \
                int32_t ri0_5 = ((v5 >> 40) & 1) ? -ris5 : ris5; \
                uint32_t eb6 = (uint32_t)((v6 >> 32) & 63); \
                uint64_t w6 = load64(comp + (bp6 >> 3)); \
                uint32_t ev6 = (uint32_t)((w6 >> (bp6 & 7)) & ((1ULL << eb6) - 1)); \
                bp6 += eb6; \
                int32_t ris6 = (int32_t)(v6 >> 48) + (int32_t)ev6; \
                int32_t ri0_6 = ((v6 >> 40) & 1) ? -ris6 : ris6; \
                uint32_t eb7 = (uint32_t)((v7 >> 32) & 63); \
                uint64_t w7 = load64(comp + (bp7 >> 3)); \
                uint32_t ev7 = (uint32_t)((w7 >> (bp7 & 7)) & ((1ULL << eb7) - 1)); \
                bp7 += eb7; \
                int32_t ris7 = (int32_t)(v7 >> 48) + (int32_t)ev7; \
                int32_t ri0_7 = ((v7 >> 40) & 1) ? -ris7 : ris7; \
                int32x4_t ri0_v_b = v4i(ri0_4, ri0_5, ri0_6, ri0_7); \
                int32x4_t ri_v_b = vaddq_s32(ri0_v_b, vshrq_n_s32(vmulq_s32(prev_ri_b, ar1_b), 8)); \
                int32x4_t round_v_b = vshrq_n_s32(vaddq_s32(level_b, c127_v), 8); \
                int32x4_t x_v_b = vaddq_s32(round_v_b, ri_v_b); \
                store16(dst + at4, vgetq_lane_s32(x_v_b, 0)); \
                store16(dst + at5, vgetq_lane_s32(x_v_b, 1)); \
                store16(dst + at6, vgetq_lane_s32(x_v_b, 2)); \
                store16(dst + at7, vgetq_lane_s32(x_v_b, 3)); \
                at4 += 2; \
                at5 += 2; \
                at6 += 2; \
                at7 += 2; \
                int32x4_t a_v_b = vabsq_s32(ri_v_b); \
                int32x4_t w0_v_b = vshrq_n_s32(vmulq_s32(vsubq_s32(a_v_b, vsubq_s32(T_b, ramp_b)), inv_ramp_b), 8); \
                int32x4_t w_v_b = vbslq_s32(vreinterpretq_u32_s32(vcgeq_s32(a_v_b, vaddq_s32(T_b, ramp_b))), c256_v, vmaxq_s32(w0_v_b, zero_v)); \
                int32x4_t agc_b = vminq_s32(age_b, c63_v); \
                int32x4_t k0b_v_b = v4i(k0b_tab[4*64 + (vgetq_lane_s32(agc_b, 0) & 63)], k0b_tab[5*64 + (vgetq_lane_s32(agc_b, 1) & 63)], k0b_tab[6*64 + (vgetq_lane_s32(agc_b, 2) & 63)], k0b_tab[7*64 + (vgetq_lane_s32(agc_b, 3) & 63)]); \
                int32x4_t lvl_u_b = vaddq_s32(level_b, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(ri_v_b), vget_low_s32(k0b_v_b)), 8), vshrn_n_s64(vmull_high_s32(ri_v_b, k0b_v_b), 8))); \
                int32x4_t diff_b = vsubq_s32(vshlq_n_s32(x_v_b, 8), lvl_u_b); \
                int32x4_t level_new_b = vaddq_s32(lvl_u_b, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(w_v_b), vget_low_s32(diff_b)), 8), vshrn_n_s64(vmull_high_s32(w_v_b, diff_b), 8))); \
                uint32x4_t reset_b = vcgtq_s32(w_v_b, rst_b); \
                int32x4_t age_new_b = vbslq_s32(reset_b, zero_v, vaddq_s32(age_b, c1_v)); \
                uint32x4_t hit_b = vcgeq_s32(age_new_b, thr_b); \
                int32x4_t agb_inc_b = vminq_s32(vbslq_s32(hit_b, vaddq_s32(agb_b, c1_v), agb_b), c8_v); \
                int32x4_t thr_next_b = vbslq_s32(vcltq_s32(thr_b, c4_v), vaddq_s32(thr_b, c1_v), vshlq_n_s32(thr_b, 1)); \
                int32x4_t thr_upd_b = vbslq_s32(hit_b, thr_next_b, thr_b); \
                agb_b = vbslq_s32(reset_b, zero_v, agb_inc_b); \
                thr_b = vbslq_s32(reset_b, c1_v, thr_upd_b); \
                age_b = age_new_b; \
                prev_b = ri_v_b; \
                prev_ri_b = ri_v_b; \
                level_b = level_new_b; \
                int32x4_t agb_c_b = vminq_s32(agb_b, agb_max_v); \
                int32x4_t ap_v_b = vabsq_s32(ri_v_b); \
                int32x4_t pab_v_b = vsubq_s32(zero_v, vcmp_ge(ap_v_b, pab_t1)); \
                pab_v_b = vsubq_s32(pab_v_b, vcmp_ge(ap_v_b, pab_t2)); \
                if (PAB_T3 != 2147483647) pab_v_b = vsubq_s32(pab_v_b, vcmp_ge(ap_v_b, pab_t3)); \
                if (PAB_T4 != 2147483647) pab_v_b = vsubq_s32(pab_v_b, vcmp_ge(ap_v_b, pab_t4)); \
                int32x4_t pv_v_b = vsubq_s32(zero_v, vcgtq_s32(zero_v, ri_v_b)); \
                ctx_base_b = vaddq_s32(vaddq_s32(vmulq_s32(agb_c_b, agb_m_v), vmulq_s32(pab_v_b, pab_m_v)), vaddq_s32(vmulq_s32(pv_v_b, pv_m_v), vmulq_s32(s2c_b, s2_m_v))); \
            i++; \
        } \
    } \
    int32_t level_arr[8], prev_arr[8], age_arr[8], pri_arr[8]; \
    vst1q_s32(level_arr + 0, level_a); vst1q_s32(prev_arr + 0, prev_a); vst1q_s32(age_arr + 0, age_a); vst1q_s32(pri_arr + 0, prev_ri_a); \
    vst1q_s32(level_arr + 4, level_b); vst1q_s32(prev_arr + 4, prev_b); vst1q_s32(age_arr + 4, age_b); vst1q_s32(pri_arr + 4, prev_ri_b); \
    { ScmLaneState *s_ = &states[ci0]; s_->st = vgetq_lane_u32(st_v_a, 0); s_->pbp = ((uint64_t)bp0 << 32) | vgetq_lane_u32(p_v_a, 0); s_->at = at0; s_->rem = rem0 - m; s_->level = level_arr[0]; s_->prev = prev_arr[0]; s_->age = (uint32_t)age_arr[0]; s_->prev_ri = pri_arr[0]; } \
    { ScmLaneState *s_ = &states[ci1]; s_->st = vgetq_lane_u32(st_v_a, 1); s_->pbp = ((uint64_t)bp1 << 32) | vgetq_lane_u32(p_v_a, 1); s_->at = at1; s_->rem = rem1 - m; s_->level = level_arr[1]; s_->prev = prev_arr[1]; s_->age = (uint32_t)age_arr[1]; s_->prev_ri = pri_arr[1]; } \
    { ScmLaneState *s_ = &states[ci2]; s_->st = vgetq_lane_u32(st_v_a, 2); s_->pbp = ((uint64_t)bp2 << 32) | vgetq_lane_u32(p_v_a, 2); s_->at = at2; s_->rem = rem2 - m; s_->level = level_arr[2]; s_->prev = prev_arr[2]; s_->age = (uint32_t)age_arr[2]; s_->prev_ri = pri_arr[2]; } \
    { ScmLaneState *s_ = &states[ci3]; s_->st = vgetq_lane_u32(st_v_a, 3); s_->pbp = ((uint64_t)bp3 << 32) | vgetq_lane_u32(p_v_a, 3); s_->at = at3; s_->rem = rem3 - m; s_->level = level_arr[3]; s_->prev = prev_arr[3]; s_->age = (uint32_t)age_arr[3]; s_->prev_ri = pri_arr[3]; } \
    { ScmLaneState *s_ = &states[ci4]; s_->st = vgetq_lane_u32(st_v_b, 0); s_->pbp = ((uint64_t)bp4 << 32) | vgetq_lane_u32(p_v_b, 0); s_->at = at4; s_->rem = rem4 - m; s_->level = level_arr[4]; s_->prev = prev_arr[4]; s_->age = (uint32_t)age_arr[4]; s_->prev_ri = pri_arr[4]; } \
    { ScmLaneState *s_ = &states[ci5]; s_->st = vgetq_lane_u32(st_v_b, 1); s_->pbp = ((uint64_t)bp5 << 32) | vgetq_lane_u32(p_v_b, 1); s_->at = at5; s_->rem = rem5 - m; s_->level = level_arr[5]; s_->prev = prev_arr[5]; s_->age = (uint32_t)age_arr[5]; s_->prev_ri = pri_arr[5]; } \
    { ScmLaneState *s_ = &states[ci6]; s_->st = vgetq_lane_u32(st_v_b, 2); s_->pbp = ((uint64_t)bp6 << 32) | vgetq_lane_u32(p_v_b, 2); s_->at = at6; s_->rem = rem6 - m; s_->level = level_arr[6]; s_->prev = prev_arr[6]; s_->age = (uint32_t)age_arr[6]; s_->prev_ri = pri_arr[6]; } \
    { ScmLaneState *s_ = &states[ci7]; s_->st = vgetq_lane_u32(st_v_b, 3); s_->pbp = ((uint64_t)bp7 << 32) | vgetq_lane_u32(p_v_b, 3); s_->at = at7; s_->rem = rem7 - m; s_->level = level_arr[7]; s_->prev = prev_arr[7]; s_->age = (uint32_t)age_arr[7]; s_->prev_ri = pri_arr[7]; } \
    return 0; \
}

#define DEFINE_G8V(NAME, MODE, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4) \
    DEFINE_G8V_BODY(NAME, MODE, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4)

#define DEFINE_G4V_BODY(NAME, MODE, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4) \
static int NAME(const uint8_t *restrict comp, uint64_t comp_len, \
                const uint64_t *restrict fc, const uint8_t *restrict clut, const uint8_t *restrict nxt, \
                const ScmChunk *restrict chunks, const ScmParams *restrict params, const uint8_t *restrict cfgs, \
                uint8_t *restrict dst, uint64_t dst_len, \
                uint32_t ci0, uint32_t ci1, uint32_t ci2, uint32_t ci3, uint32_t nctx, ScmLaneState *restrict states) { \
    const uint64_t *restrict merged = 0; (void)merged; (void)nctx; \
    const ScmChunk *ch0 = &chunks[ci0]; \
    const ScmChunk *ch1 = &chunks[ci1]; \
    const ScmChunk *ch2 = &chunks[ci2]; \
    const ScmChunk *ch3 = &chunks[ci3]; \
    LaneCfg cf0, cf1, cf2, cf3; \
    lane_cfg(ch0, params, cfgs, &cf0); \
    lane_cfg(ch1, params, cfgs, &cf1); \
    lane_cfg(ch2, params, cfgs, &cf2); \
    lane_cfg(ch3, params, cfgs, &cf3); \
    uint64_t m = states[ci0].rem; \
    if (states[ci1].rem < m) m = states[ci1].rem; \
    if (states[ci2].rem < m) m = states[ci2].rem; \
    if (states[ci3].rem < m) m = states[ci3].rem; \
    if (m == 0) return 0; \
    uint64_t rem0 = states[ci0].rem; \
    uint64_t rem1 = states[ci1].rem; \
    uint64_t rem2 = states[ci2].rem; \
    uint64_t rem3 = states[ci3].rem; \
    if (states[ci0].at + 2 * m > dst_len || states[ci1].at + 2 * m > dst_len || states[ci2].at + 2 * m > dst_len || states[ci3].at + 2 * m > dst_len) return 1; \
    uint32_t bp0 = (uint32_t)(states[ci0].pbp >> 32); \
    uint32_t bp1 = (uint32_t)(states[ci1].pbp >> 32); \
    uint32_t bp2 = (uint32_t)(states[ci2].pbp >> 32); \
    uint32_t bp3 = (uint32_t)(states[ci3].pbp >> 32); \
    uint64_t at0 = states[ci0].at; \
    uint64_t at1 = states[ci1].at; \
    uint64_t at2 = states[ci2].at; \
    uint64_t at3 = states[ci3].at; \
    if (comp_len < 8 || comp_len > 0x7FFFFFFFu) return 1; \
    uint64_t clen2 = comp_len - 2, clen8 = comp_len - 8; \
    const int32x4_t T_a = v4i(cf0.T, cf1.T, cf2.T, cf3.T); \
    const int32x4_t ramp_a = v4i(cf0.ramp, cf1.ramp, cf2.ramp, cf3.ramp); \
    const int32x4_t inv_ramp_a = v4i(cf0.inv_ramp, cf1.inv_ramp, cf2.inv_ramp, cf3.inv_ramp); \
    const int32x4_t ar1_a = v4i(cf0.ar1, cf1.ar1, cf2.ar1, cf3.ar1); \
    const int32x4_t rst_a = v4i(cf0.rst, cf1.rst, cf2.rst, cf3.rst); \
    const int32x4_t inv_std_a = v4i(cf0.inv_std, cf1.inv_std, cf2.inv_std, cf3.inv_std); \
    const int32x4_t mean_a = v4i(cf0.mean, cf1.mean, cf2.mean, cf3.mean); \
    const int32x4_t s2c_a = v4i(cf0.s2c, cf1.s2c, cf2.s2c, cf3.s2c); \
    const int32x4_t lvb_t1 = vdupq_n_s32(LVB_T1); \
    const int32x4_t lvb_t2 = vdupq_n_s32(LVB_T2); \
    const int32x4_t lvb_t3 = vdupq_n_s32(LVB_T3); \
    const int32x4_t lvb_t4 = vdupq_n_s32(LVB_T4); \
    const int32x4_t lvb_t5 = vdupq_n_s32(LVB_T5); \
    const int32x4_t pab_t1 = vdupq_n_s32(PAB_T1); \
    const int32x4_t pab_t2 = vdupq_n_s32(PAB_T2); \
    const int32x4_t pab_t3 = vdupq_n_s32(PAB_T3); \
    const int32x4_t pab_t4 = vdupq_n_s32(PAB_T4); \
    const int32x4_t agb_max_v = vdupq_n_s32(AGB_MAX); \
    const int32x4_t agb_m_v = vdupq_n_s32(AGB_M); \
    const int32x4_t lvb_m_v = vdupq_n_s32(LVB_M); \
    const int32x4_t pab_m_v = vdupq_n_s32(PAB_M); \
    const int32x4_t pv_m_v = vdupq_n_s32(PV_M); \
    const int32x4_t s2_m_v = vdupq_n_s32(S2_M); \
    const int32x4_t zero_v = vdupq_n_s32(0); \
    const int32x4_t c127_v = vdupq_n_s32(127); \
    const int32x4_t c255_v = vdupq_n_s32(255); \
    const int32x4_t c256_v = vdupq_n_s32(256); \
    const int32x4_t c63_v = vdupq_n_s32(63); \
    const int32x4_t c8_v = vdupq_n_s32(8); \
    const int32x4_t c4_v = vdupq_n_s32(4); \
    const int32x4_t c1_v = vdupq_n_s32(1); \
    uint32x4_t st_v_a = v4i((int32_t)states[ci0].st, (int32_t)states[ci1].st, (int32_t)states[ci2].st, (int32_t)states[ci3].st); \
    uint32x4_t p_v_a = v4i((int32_t)(uint32_t)states[ci0].pbp, (int32_t)(uint32_t)states[ci1].pbp, (int32_t)(uint32_t)states[ci2].pbp, (int32_t)(uint32_t)states[ci3].pbp); \
    int32x4_t level_a = v4i(states[ci0].level, states[ci1].level, states[ci2].level, states[ci3].level); \
    int32x4_t prev_a = v4i(states[ci0].prev, states[ci1].prev, states[ci2].prev, states[ci3].prev); \
    int32x4_t age_a = v4i((int32_t)states[ci0].age, (int32_t)states[ci1].age, (int32_t)states[ci2].age, (int32_t)states[ci3].age); \
    int32x4_t prev_ri_a = v4i(states[ci0].prev_ri, states[ci1].prev_ri, states[ci2].prev_ri, states[ci3].prev_ri); \
    int32x4_t agb_a = zero_v; \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(1))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(2))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(3))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(4))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(8))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(16))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(32))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(64))); \
    agb_a = vminq_s32(agb_a, c8_v); \
    int32x4_t thr_a = vdupq_n_s32(128); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(64)), vdupq_n_s32(64), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(32)), vdupq_n_s32(32), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(16)), vdupq_n_s32(16), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(8)), vdupq_n_s32(8), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(4)), vdupq_n_s32(4), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(3)), vdupq_n_s32(3), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(2)), vdupq_n_s32(2), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(1)), vdupq_n_s32(1), thr_a); \
    int32x4_t agb_c0_a = vminq_s32(agb_a, agb_max_v); \
    int32x4_t ap0_a = vabsq_s32(prev_a); \
    int32x4_t pab0_a = vsubq_s32(zero_v, vcmp_ge(ap0_a, pab_t1)); \
    pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t2)); \
    if (PAB_T3 != 2147483647) pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t3)); \
    if (PAB_T4 != 2147483647) pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t4)); \
    int32x4_t pv0_a = vsubq_s32(zero_v, vcgtq_s32(zero_v, prev_a)); \
    int32x4_t ctx_base_a = vaddq_s32(vaddq_s32(vmulq_s32(agb_c0_a, agb_m_v), vmulq_s32(pab0_a, pab_m_v)), vaddq_s32(vmulq_s32(pv0_a, pv_m_v), vmulq_s32(s2c_a, s2_m_v))); \
    int32_t k0b_tab[256]; \
    build_k0b(k0b_tab + 0, cf0.km, cf0.k0m); \
    build_k0b(k0b_tab + 64, cf1.km, cf1.k0m); \
    build_k0b(k0b_tab + 128, cf2.km, cf2.k0m); \
    build_k0b(k0b_tab + 192, cf3.km, cf3.k0m); \
    uint64_t i = 0; \
    while (i < m) { \
        uint32_t p0 = vgetq_lane_u32(p_v_a, 0); \
        uint32_t p1 = vgetq_lane_u32(p_v_a, 1); \
        uint32_t p2 = vgetq_lane_u32(p_v_a, 2); \
        uint32_t p3 = vgetq_lane_u32(p_v_a, 3); \
        uint64_t by0 = (uint64_t)(bp0 >> 3); \
        uint64_t by1 = (uint64_t)(bp1 >> 3); \
        uint64_t by2 = (uint64_t)(bp2 >> 3); \
        uint64_t by3 = (uint64_t)(bp3 >> 3); \
        if (p0 > clen2 || p1 > clen2 || p2 > clen2 || p3 > clen2 || by0 > clen8 || by1 > clen8 || by2 > clen8 || by3 > clen8) return 16; \
        uint64_t safe = m - i; \
        uint64_t lim; \
        lim = ((clen2 - p0) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p1) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p2) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p3) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by0) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by1) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by2) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by3) >> 3) + 1; if (lim < safe) safe = lim; \
        uint64_t i_end = i + safe; \
        while (i < i_end) { \
                int32x4_t d_v_a = vsubq_s32(vshrq_n_s32(level_a, 8), mean_a); \
                int32x4_t dn_a = vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(d_v_a), vget_low_s32(inv_std_a)), 16), vshrn_n_s64(vmull_s32(vget_high_s32(d_v_a), vget_high_s32(inv_std_a)), 16)); \
                int32x4_t lvb5_a = zero_v; \
                if (LVB_T1 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t1)); \
                if (LVB_T2 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t2)); \
                if (LVB_T3 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t3)); \
                if (LVB_T4 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t4)); \
                if (LVB_T5 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t5)); \
                int32x4_t ctx_v_a = vmlaq_s32(ctx_base_a, lvb5_a, lvb_m_v); \
                int32_t ctx0 = vgetq_lane_s32(ctx_v_a, 0); \
                int32_t ctx1 = vgetq_lane_s32(ctx_v_a, 1); \
                int32_t ctx2 = vgetq_lane_s32(ctx_v_a, 2); \
                int32_t ctx3 = vgetq_lane_s32(ctx_v_a, 3); \
                uint32x4_t slot_v_a = vandq_u32(st_v_a, vdupq_n_u32(8191)); \
                uint32_t slot0 = vgetq_lane_u32(slot_v_a, 0); \
                uint32_t slot1 = vgetq_lane_u32(slot_v_a, 1); \
                uint32_t slot2 = vgetq_lane_u32(slot_v_a, 2); \
                uint32_t slot3 = vgetq_lane_u32(slot_v_a, 3); \
                LANE_LOOKUP(0, 3, ctx0, slot0, v0, f0, c0, sym0) \
                LANE_LOOKUP(0, 3, ctx1, slot1, v1, f1, c1, sym1) \
                LANE_LOOKUP(0, 3, ctx2, slot2, v2, f2, c2, sym2) \
                LANE_LOOKUP(0, 3, ctx3, slot3, v3, f3, c3, sym3) \
                int32x4_t lo_v_a = v4i((int32_t)v0, (int32_t)v1, (int32_t)v2, (int32_t)v3); \
                uint32x4_t f_v_a = vandq_u32(vreinterpretq_u32_s32(lo_v_a), vdupq_n_u32(65535)); \
                uint32x4_t c_v_a = vshrq_n_u32(vreinterpretq_u32_s32(lo_v_a), 16); \
                uint32x4_t stv_v_a = vsubq_u32(vaddq_u32(vmulq_u32(f_v_a, vshrq_n_u32(st_v_a, 13)), slot_v_a), c_v_a); \
                uint32_t p0 = vgetq_lane_u32(p_v_a, 0); \
                uint32_t p1 = vgetq_lane_u32(p_v_a, 1); \
                uint32_t p2 = vgetq_lane_u32(p_v_a, 2); \
                uint32_t p3 = vgetq_lane_u32(p_v_a, 3); \
                uint32_t wb0 = load16(comp + p0); \
                uint32_t wb1 = load16(comp + p1); \
                uint32_t wb2 = load16(comp + p2); \
                uint32_t wb3 = load16(comp + p3); \
                uint32x4_t wb_v_a = v4i((int32_t)wb0, (int32_t)wb1, (int32_t)wb2, (int32_t)wb3); \
                uint32x4_t b0_v_a = vandq_u32(wb_v_a, vdupq_n_u32(255)); \
                uint32x4_t b1_v_a = vshrq_n_u32(wb_v_a, 8); \
                uint32x4_t st1_v_a = vorrq_u32(vshlq_n_u32(stv_v_a, 8), b0_v_a); \
                uint32x4_t st2_v_a = vorrq_u32(vshlq_n_u32(st1_v_a, 8), b1_v_a); \
                uint32x4_t m1_a = vcgtq_u32(vdupq_n_u32(32768), stv_v_a); \
                uint32x4_t m2_a = vcgtq_u32(vdupq_n_u32(8388608), stv_v_a); \
                uint32x4_t st12_a = vbslq_u32(m1_a, st2_v_a, st1_v_a); \
                st_v_a = vbslq_u32(m2_a, st12_a, stv_v_a); \
                uint32x4_t inc_v_a = vaddq_u32(vandq_u32(m2_a, vdupq_n_u32(1)), vandq_u32(m1_a, vdupq_n_u32(1))); \
                p_v_a = vaddq_u32(p_v_a, inc_v_a); \
                uint32_t eb0 = (uint32_t)((v0 >> 32) & 63); \
                uint64_t w0 = load64(comp + (bp0 >> 3)); \
                uint32_t ev0 = (uint32_t)((w0 >> (bp0 & 7)) & ((1ULL << eb0) - 1)); \
                bp0 += eb0; \
                int32_t ris0 = (int32_t)(v0 >> 48) + (int32_t)ev0; \
                int32_t ri0_0 = ((v0 >> 40) & 1) ? -ris0 : ris0; \
                uint32_t eb1 = (uint32_t)((v1 >> 32) & 63); \
                uint64_t w1 = load64(comp + (bp1 >> 3)); \
                uint32_t ev1 = (uint32_t)((w1 >> (bp1 & 7)) & ((1ULL << eb1) - 1)); \
                bp1 += eb1; \
                int32_t ris1 = (int32_t)(v1 >> 48) + (int32_t)ev1; \
                int32_t ri0_1 = ((v1 >> 40) & 1) ? -ris1 : ris1; \
                uint32_t eb2 = (uint32_t)((v2 >> 32) & 63); \
                uint64_t w2 = load64(comp + (bp2 >> 3)); \
                uint32_t ev2 = (uint32_t)((w2 >> (bp2 & 7)) & ((1ULL << eb2) - 1)); \
                bp2 += eb2; \
                int32_t ris2 = (int32_t)(v2 >> 48) + (int32_t)ev2; \
                int32_t ri0_2 = ((v2 >> 40) & 1) ? -ris2 : ris2; \
                uint32_t eb3 = (uint32_t)((v3 >> 32) & 63); \
                uint64_t w3 = load64(comp + (bp3 >> 3)); \
                uint32_t ev3 = (uint32_t)((w3 >> (bp3 & 7)) & ((1ULL << eb3) - 1)); \
                bp3 += eb3; \
                int32_t ris3 = (int32_t)(v3 >> 48) + (int32_t)ev3; \
                int32_t ri0_3 = ((v3 >> 40) & 1) ? -ris3 : ris3; \
                int32x4_t ri0_v_a = v4i(ri0_0, ri0_1, ri0_2, ri0_3); \
                int32x4_t ri_v_a = vaddq_s32(ri0_v_a, vshrq_n_s32(vmulq_s32(prev_ri_a, ar1_a), 8)); \
                int32x4_t round_v_a = vshrq_n_s32(vaddq_s32(level_a, c127_v), 8); \
                int32x4_t x_v_a = vaddq_s32(round_v_a, ri_v_a); \
                store16(dst + at0, vgetq_lane_s32(x_v_a, 0)); \
                store16(dst + at1, vgetq_lane_s32(x_v_a, 1)); \
                store16(dst + at2, vgetq_lane_s32(x_v_a, 2)); \
                store16(dst + at3, vgetq_lane_s32(x_v_a, 3)); \
                at0 += 2; \
                at1 += 2; \
                at2 += 2; \
                at3 += 2; \
                int32x4_t a_v_a = vabsq_s32(ri_v_a); \
                int32x4_t w0_v_a = vshrq_n_s32(vmulq_s32(vsubq_s32(a_v_a, vsubq_s32(T_a, ramp_a)), inv_ramp_a), 8); \
                int32x4_t w_v_a = vbslq_s32(vreinterpretq_u32_s32(vcgeq_s32(a_v_a, vaddq_s32(T_a, ramp_a))), c256_v, vmaxq_s32(w0_v_a, zero_v)); \
                int32x4_t agc_a = vminq_s32(age_a, c63_v); \
                int32x4_t k0b_v_a = v4i(k0b_tab[0*64 + (vgetq_lane_s32(agc_a, 0) & 63)], k0b_tab[1*64 + (vgetq_lane_s32(agc_a, 1) & 63)], k0b_tab[2*64 + (vgetq_lane_s32(agc_a, 2) & 63)], k0b_tab[3*64 + (vgetq_lane_s32(agc_a, 3) & 63)]); \
                int32x4_t lvl_u_a = vaddq_s32(level_a, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(ri_v_a), vget_low_s32(k0b_v_a)), 8), vshrn_n_s64(vmull_high_s32(ri_v_a, k0b_v_a), 8))); \
                int32x4_t diff_a = vsubq_s32(vshlq_n_s32(x_v_a, 8), lvl_u_a); \
                int32x4_t level_new_a = vaddq_s32(lvl_u_a, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(w_v_a), vget_low_s32(diff_a)), 8), vshrn_n_s64(vmull_high_s32(w_v_a, diff_a), 8))); \
                uint32x4_t reset_a = vcgtq_s32(w_v_a, rst_a); \
                int32x4_t age_new_a = vbslq_s32(reset_a, zero_v, vaddq_s32(age_a, c1_v)); \
                uint32x4_t hit_a = vcgeq_s32(age_new_a, thr_a); \
                int32x4_t agb_inc_a = vminq_s32(vbslq_s32(hit_a, vaddq_s32(agb_a, c1_v), agb_a), c8_v); \
                int32x4_t thr_next_a = vbslq_s32(vcltq_s32(thr_a, c4_v), vaddq_s32(thr_a, c1_v), vshlq_n_s32(thr_a, 1)); \
                int32x4_t thr_upd_a = vbslq_s32(hit_a, thr_next_a, thr_a); \
                agb_a = vbslq_s32(reset_a, zero_v, agb_inc_a); \
                thr_a = vbslq_s32(reset_a, c1_v, thr_upd_a); \
                age_a = age_new_a; \
                prev_a = ri_v_a; \
                prev_ri_a = ri_v_a; \
                level_a = level_new_a; \
                int32x4_t agb_c_a = vminq_s32(agb_a, agb_max_v); \
                int32x4_t ap_v_a = vabsq_s32(ri_v_a); \
                int32x4_t pab_v_a = vsubq_s32(zero_v, vcmp_ge(ap_v_a, pab_t1)); \
                pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t2)); \
                if (PAB_T3 != 2147483647) pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t3)); \
                if (PAB_T4 != 2147483647) pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t4)); \
                int32x4_t pv_v_a = vsubq_s32(zero_v, vcgtq_s32(zero_v, ri_v_a)); \
                ctx_base_a = vaddq_s32(vaddq_s32(vmulq_s32(agb_c_a, agb_m_v), vmulq_s32(pab_v_a, pab_m_v)), vaddq_s32(vmulq_s32(pv_v_a, pv_m_v), vmulq_s32(s2c_a, s2_m_v))); \
            i++; \
        } \
    } \
    int32_t level_arr[4], prev_arr[4], age_arr[4], pri_arr[4]; \
    vst1q_s32(level_arr + 0, level_a); vst1q_s32(prev_arr + 0, prev_a); vst1q_s32(age_arr + 0, age_a); vst1q_s32(pri_arr + 0, prev_ri_a); \
    { ScmLaneState *s_ = &states[ci0]; s_->st = vgetq_lane_u32(st_v_a, 0); s_->pbp = ((uint64_t)bp0 << 32) | vgetq_lane_u32(p_v_a, 0); s_->at = at0; s_->rem = rem0 - m; s_->level = level_arr[0]; s_->prev = prev_arr[0]; s_->age = (uint32_t)age_arr[0]; s_->prev_ri = pri_arr[0]; } \
    { ScmLaneState *s_ = &states[ci1]; s_->st = vgetq_lane_u32(st_v_a, 1); s_->pbp = ((uint64_t)bp1 << 32) | vgetq_lane_u32(p_v_a, 1); s_->at = at1; s_->rem = rem1 - m; s_->level = level_arr[1]; s_->prev = prev_arr[1]; s_->age = (uint32_t)age_arr[1]; s_->prev_ri = pri_arr[1]; } \
    { ScmLaneState *s_ = &states[ci2]; s_->st = vgetq_lane_u32(st_v_a, 2); s_->pbp = ((uint64_t)bp2 << 32) | vgetq_lane_u32(p_v_a, 2); s_->at = at2; s_->rem = rem2 - m; s_->level = level_arr[2]; s_->prev = prev_arr[2]; s_->age = (uint32_t)age_arr[2]; s_->prev_ri = pri_arr[2]; } \
    { ScmLaneState *s_ = &states[ci3]; s_->st = vgetq_lane_u32(st_v_a, 3); s_->pbp = ((uint64_t)bp3 << 32) | vgetq_lane_u32(p_v_a, 3); s_->at = at3; s_->rem = rem3 - m; s_->level = level_arr[3]; s_->prev = prev_arr[3]; s_->age = (uint32_t)age_arr[3]; s_->prev_ri = pri_arr[3]; } \
    return 0; \
}

#define DEFINE_G4V(NAME, MODE, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4) \
    DEFINE_G4V_BODY(NAME, MODE, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4)

DEFINE_G8V(g8v_mode0, 0, 8, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4V(g4v_mode0, 0, 8, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G8V(g8v_mode1, 1, 4, 72, 12, 4, 2, 1, -16, -6, 0, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4V(g4v_mode1, 1, 4, 72, 12, 4, 2, 1, -16, -6, 0, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G8V(g8v_mode2, 2, 4, 48, 12, 4, 2, 1, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4V(g4v_mode2, 2, 4, 48, 12, 4, 2, 1, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G8V(g8v_mode3, 3, 4, 24, 6, 2, 1, 0, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4V(g4v_mode3, 3, 4, 24, 6, 2, 1, 0, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G8V(g8v_mode4, 4, 8, 60, 10, 2, 1, 0, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4V(g4v_mode4, 4, 8, 60, 10, 2, 1, 0, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G8V(g8v_mode5, 5, 4, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4V(g4v_mode5, 5, 4, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)

#define DEFINE_G8V2_BODY(NAME, MODE, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4) \
static int NAME(const uint8_t *restrict comp, uint64_t comp_len, \
                const uint64_t *restrict fc, const uint8_t *restrict clut, const uint8_t *restrict nxt, \
                const ScmChunk *restrict chunks, const ScmParams *restrict params, const uint8_t *restrict cfgs, \
                uint8_t *restrict dst, uint64_t dst_len, \
                uint32_t ci0, uint32_t ci1, uint32_t ci2, uint32_t ci3, uint32_t ci4, uint32_t ci5, uint32_t ci6, uint32_t ci7, uint32_t nctx, ScmLaneState *restrict states) { \
    const uint64_t *restrict merged = 0; (void)merged; (void)nctx; \
    const ScmChunk *ch0 = &chunks[ci0]; \
    const ScmChunk *ch1 = &chunks[ci1]; \
    const ScmChunk *ch2 = &chunks[ci2]; \
    const ScmChunk *ch3 = &chunks[ci3]; \
    const ScmChunk *ch4 = &chunks[ci4]; \
    const ScmChunk *ch5 = &chunks[ci5]; \
    const ScmChunk *ch6 = &chunks[ci6]; \
    const ScmChunk *ch7 = &chunks[ci7]; \
    LaneCfg cf0, cf1, cf2, cf3, cf4, cf5, cf6, cf7; \
    lane_cfg(ch0, params, cfgs, &cf0); \
    lane_cfg(ch1, params, cfgs, &cf1); \
    lane_cfg(ch2, params, cfgs, &cf2); \
    lane_cfg(ch3, params, cfgs, &cf3); \
    lane_cfg(ch4, params, cfgs, &cf4); \
    lane_cfg(ch5, params, cfgs, &cf5); \
    lane_cfg(ch6, params, cfgs, &cf6); \
    lane_cfg(ch7, params, cfgs, &cf7); \
    uint64_t m = states[ci0].rem; \
    if (states[ci1].rem < m) m = states[ci1].rem; \
    if (states[ci2].rem < m) m = states[ci2].rem; \
    if (states[ci3].rem < m) m = states[ci3].rem; \
    if (states[ci4].rem < m) m = states[ci4].rem; \
    if (states[ci5].rem < m) m = states[ci5].rem; \
    if (states[ci6].rem < m) m = states[ci6].rem; \
    if (states[ci7].rem < m) m = states[ci7].rem; \
    if (m == 0) return 0; \
    uint64_t rem0 = states[ci0].rem; \
    uint64_t rem1 = states[ci1].rem; \
    uint64_t rem2 = states[ci2].rem; \
    uint64_t rem3 = states[ci3].rem; \
    uint64_t rem4 = states[ci4].rem; \
    uint64_t rem5 = states[ci5].rem; \
    uint64_t rem6 = states[ci6].rem; \
    uint64_t rem7 = states[ci7].rem; \
    if (states[ci0].at + 2 * m > dst_len || states[ci1].at + 2 * m > dst_len || states[ci2].at + 2 * m > dst_len || states[ci3].at + 2 * m > dst_len || states[ci4].at + 2 * m > dst_len || states[ci5].at + 2 * m > dst_len || states[ci6].at + 2 * m > dst_len || states[ci7].at + 2 * m > dst_len) return 1; \
    uint32_t bp0 = (uint32_t)(states[ci0].pbp >> 32); \
    uint32_t bp1 = (uint32_t)(states[ci1].pbp >> 32); \
    uint32_t bp2 = (uint32_t)(states[ci2].pbp >> 32); \
    uint32_t bp3 = (uint32_t)(states[ci3].pbp >> 32); \
    uint32_t bp4 = (uint32_t)(states[ci4].pbp >> 32); \
    uint32_t bp5 = (uint32_t)(states[ci5].pbp >> 32); \
    uint32_t bp6 = (uint32_t)(states[ci6].pbp >> 32); \
    uint32_t bp7 = (uint32_t)(states[ci7].pbp >> 32); \
    uint64_t at0 = states[ci0].at; \
    uint64_t at1 = states[ci1].at; \
    uint64_t at2 = states[ci2].at; \
    uint64_t at3 = states[ci3].at; \
    uint64_t at4 = states[ci4].at; \
    uint64_t at5 = states[ci5].at; \
    uint64_t at6 = states[ci6].at; \
    uint64_t at7 = states[ci7].at; \
    if (comp_len < 8 || comp_len > 0x7FFFFFFFu) return 1; \
    uint64_t clen2 = comp_len - 2, clen8 = comp_len - 8; \
    const int32x4_t T_a = v4i(cf0.T, cf1.T, cf2.T, cf3.T); \
    const int32x4_t ramp_a = v4i(cf0.ramp, cf1.ramp, cf2.ramp, cf3.ramp); \
    const int32x4_t inv_ramp_a = v4i(cf0.inv_ramp, cf1.inv_ramp, cf2.inv_ramp, cf3.inv_ramp); \
    const int32x4_t ar1_a = v4i(cf0.ar1, cf1.ar1, cf2.ar1, cf3.ar1); \
    const int32x4_t rst_a = v4i(cf0.rst, cf1.rst, cf2.rst, cf3.rst); \
    const int32x4_t inv_std_a = v4i((cf0.inv_std << 15), (cf1.inv_std << 15), (cf2.inv_std << 15), (cf3.inv_std << 15)); \
    const int32x4_t mean_a = v4i(cf0.mean, cf1.mean, cf2.mean, cf3.mean); \
    const int32x4_t s2c_a = v4i((cf0.s2c * S2_M), (cf1.s2c * S2_M), (cf2.s2c * S2_M), (cf3.s2c * S2_M)); \
    const int32x4_t T_b = v4i(cf4.T, cf5.T, cf6.T, cf7.T); \
    const int32x4_t ramp_b = v4i(cf4.ramp, cf5.ramp, cf6.ramp, cf7.ramp); \
    const int32x4_t inv_ramp_b = v4i(cf4.inv_ramp, cf5.inv_ramp, cf6.inv_ramp, cf7.inv_ramp); \
    const int32x4_t ar1_b = v4i(cf4.ar1, cf5.ar1, cf6.ar1, cf7.ar1); \
    const int32x4_t rst_b = v4i(cf4.rst, cf5.rst, cf6.rst, cf7.rst); \
    const int32x4_t inv_std_b = v4i((cf4.inv_std << 15), (cf5.inv_std << 15), (cf6.inv_std << 15), (cf7.inv_std << 15)); \
    const int32x4_t mean_b = v4i(cf4.mean, cf5.mean, cf6.mean, cf7.mean); \
    const int32x4_t s2c_b = v4i((cf4.s2c * S2_M), (cf5.s2c * S2_M), (cf6.s2c * S2_M), (cf7.s2c * S2_M)); \
    const int32x4_t lvb_t1 = vdupq_n_s32(LVB_T1); \
    const int32x4_t lvb_t2 = vdupq_n_s32(LVB_T2); \
    const int32x4_t lvb_t3 = vdupq_n_s32(LVB_T3); \
    const int32x4_t lvb_t4 = vdupq_n_s32(LVB_T4); \
    const int32x4_t lvb_t5 = vdupq_n_s32(LVB_T5); \
    const int32x4_t pab_t1 = vdupq_n_s32(PAB_T1); \
    const int32x4_t pab_t2 = vdupq_n_s32(PAB_T2); \
    const int32x4_t pab_t3 = vdupq_n_s32(PAB_T3); \
    const int32x4_t pab_t4 = vdupq_n_s32(PAB_T4); \
    const int32x4_t agb_max_v = vdupq_n_s32(AGB_MAX); \
    const int32x4_t agb_m_v = vdupq_n_s32(AGB_M); \
    const int32x4_t lvb_m_v = vdupq_n_s32(LVB_M); \
    const int32x4_t zero_v = vdupq_n_s32(0); \
    const int32x4_t c127_v = vdupq_n_s32(127); \
    const int32x4_t c256_v = vdupq_n_s32(256); \
    const int32x4_t c63_v = vdupq_n_s32(63); \
    const int32x4_t c8_v = vdupq_n_s32(8); \
    const int32x4_t c4_v = vdupq_n_s32(4); \
    const int32x4_t c1_v = vdupq_n_s32(1); \
    uint32x4_t st_v_a = v4i((int32_t)states[ci0].st, (int32_t)states[ci1].st, (int32_t)states[ci2].st, (int32_t)states[ci3].st); \
    uint32x4_t p_v_a = v4i((int32_t)(uint32_t)states[ci0].pbp, (int32_t)(uint32_t)states[ci1].pbp, (int32_t)(uint32_t)states[ci2].pbp, (int32_t)(uint32_t)states[ci3].pbp); \
    int32x4_t level_a = v4i(states[ci0].level, states[ci1].level, states[ci2].level, states[ci3].level); \
    int32x4_t age_a = v4i((int32_t)states[ci0].age, (int32_t)states[ci1].age, (int32_t)states[ci2].age, (int32_t)states[ci3].age); \
    int32x4_t prev_ri_a = v4i(states[ci0].prev_ri, states[ci1].prev_ri, states[ci2].prev_ri, states[ci3].prev_ri); \
    int32x4_t agb_a = zero_v; \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(1))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(2))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(3))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(4))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(8))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(16))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(32))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(64))); \
    agb_a = vminq_s32(agb_a, c8_v); \
    int32x4_t thr_a = vdupq_n_s32(128); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(64)), vdupq_n_s32(64), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(32)), vdupq_n_s32(32), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(16)), vdupq_n_s32(16), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(8)), vdupq_n_s32(8), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(4)), vdupq_n_s32(4), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(3)), vdupq_n_s32(3), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(2)), vdupq_n_s32(2), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(1)), vdupq_n_s32(1), thr_a); \
    int32x4_t agb_c0_a = vminq_s32(agb_a, agb_max_v); \
    int32x4_t ap0_a = vabsq_s32(prev_ri_a); \
    int32x4_t pab0_a = vsubq_s32(zero_v, vcmp_ge(ap0_a, pab_t1)); \
    pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t2)); \
    if (PAB_T3 != 2147483647) pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t3)); \
    if (PAB_T4 != 2147483647) pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t4)); \
    int32x4_t pv0_a = vsubq_s32(zero_v, vcgtq_s32(zero_v, prev_ri_a)); \
    int32x4_t ctx_base_a = vaddq_s32(vaddq_s32(vmulq_s32(agb_c0_a, agb_m_v), vshlq_n_s32(vaddq_s32(vshlq_n_s32(pab0_a, 1), pv0_a), S2_M)), s2c_a); \
    uint32x4_t st_v_b = v4i((int32_t)states[ci4].st, (int32_t)states[ci5].st, (int32_t)states[ci6].st, (int32_t)states[ci7].st); \
    uint32x4_t p_v_b = v4i((int32_t)(uint32_t)states[ci4].pbp, (int32_t)(uint32_t)states[ci5].pbp, (int32_t)(uint32_t)states[ci6].pbp, (int32_t)(uint32_t)states[ci7].pbp); \
    int32x4_t level_b = v4i(states[ci4].level, states[ci5].level, states[ci6].level, states[ci7].level); \
    int32x4_t age_b = v4i((int32_t)states[ci4].age, (int32_t)states[ci5].age, (int32_t)states[ci6].age, (int32_t)states[ci7].age); \
    int32x4_t prev_ri_b = v4i(states[ci4].prev_ri, states[ci5].prev_ri, states[ci6].prev_ri, states[ci7].prev_ri); \
    int32x4_t agb_b = zero_v; \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(1))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(2))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(3))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(4))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(8))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(16))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(32))); \
    agb_b = vsubq_s32(agb_b, vcmp_ge(age_b, vdupq_n_s32(64))); \
    agb_b = vminq_s32(agb_b, c8_v); \
    int32x4_t thr_b = vdupq_n_s32(128); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(64)), vdupq_n_s32(64), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(32)), vdupq_n_s32(32), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(16)), vdupq_n_s32(16), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(8)), vdupq_n_s32(8), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(4)), vdupq_n_s32(4), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(3)), vdupq_n_s32(3), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(2)), vdupq_n_s32(2), thr_b); \
    thr_b = vbslq_s32(vcltq_s32(age_b, vdupq_n_s32(1)), vdupq_n_s32(1), thr_b); \
    int32x4_t agb_c0_b = vminq_s32(agb_b, agb_max_v); \
    int32x4_t ap0_b = vabsq_s32(prev_ri_b); \
    int32x4_t pab0_b = vsubq_s32(zero_v, vcmp_ge(ap0_b, pab_t1)); \
    pab0_b = vsubq_s32(pab0_b, vcmp_ge(ap0_b, pab_t2)); \
    if (PAB_T3 != 2147483647) pab0_b = vsubq_s32(pab0_b, vcmp_ge(ap0_b, pab_t3)); \
    if (PAB_T4 != 2147483647) pab0_b = vsubq_s32(pab0_b, vcmp_ge(ap0_b, pab_t4)); \
    int32x4_t pv0_b = vsubq_s32(zero_v, vcgtq_s32(zero_v, prev_ri_b)); \
    int32x4_t ctx_base_b = vaddq_s32(vaddq_s32(vmulq_s32(agb_c0_b, agb_m_v), vshlq_n_s32(vaddq_s32(vshlq_n_s32(pab0_b, 1), pv0_b), S2_M)), s2c_b); \
    int32_t k0b_tab[512]; \
    build_k0b(k0b_tab + 0, cf0.km, cf0.k0m); \
    build_k0b(k0b_tab + 64, cf1.km, cf1.k0m); \
    build_k0b(k0b_tab + 128, cf2.km, cf2.k0m); \
    build_k0b(k0b_tab + 192, cf3.km, cf3.k0m); \
    build_k0b(k0b_tab + 256, cf4.km, cf4.k0m); \
    build_k0b(k0b_tab + 320, cf5.km, cf5.k0m); \
    build_k0b(k0b_tab + 384, cf6.km, cf6.k0m); \
    build_k0b(k0b_tab + 448, cf7.km, cf7.k0m); \
    for (int q = 0; q < 512; q++) k0b_tab[q] <<= 8; \
    uint64_t i = 0; \
    while (i < m) { \
        uint32_t p0 = vgetq_lane_u32(p_v_a, 0); \
        uint32_t p1 = vgetq_lane_u32(p_v_a, 1); \
        uint32_t p2 = vgetq_lane_u32(p_v_a, 2); \
        uint32_t p3 = vgetq_lane_u32(p_v_a, 3); \
        uint32_t p4 = vgetq_lane_u32(p_v_b, 0); \
        uint32_t p5 = vgetq_lane_u32(p_v_b, 1); \
        uint32_t p6 = vgetq_lane_u32(p_v_b, 2); \
        uint32_t p7 = vgetq_lane_u32(p_v_b, 3); \
        uint64_t by0 = (uint64_t)(bp0 >> 3); \
        uint64_t by1 = (uint64_t)(bp1 >> 3); \
        uint64_t by2 = (uint64_t)(bp2 >> 3); \
        uint64_t by3 = (uint64_t)(bp3 >> 3); \
        uint64_t by4 = (uint64_t)(bp4 >> 3); \
        uint64_t by5 = (uint64_t)(bp5 >> 3); \
        uint64_t by6 = (uint64_t)(bp6 >> 3); \
        uint64_t by7 = (uint64_t)(bp7 >> 3); \
        if (p0 > clen2 || p1 > clen2 || p2 > clen2 || p3 > clen2 || p4 > clen2 || p5 > clen2 || p6 > clen2 || p7 > clen2 || by0 > clen8 || by1 > clen8 || by2 > clen8 || by3 > clen8 || by4 > clen8 || by5 > clen8 || by6 > clen8 || by7 > clen8) return 16; \
        uint64_t safe = m - i; \
        uint64_t lim; \
        lim = ((clen2 - p0) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p1) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p2) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p3) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p4) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p5) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p6) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p7) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by0) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by1) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by2) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by3) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by4) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by5) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by6) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by7) >> 3) + 1; if (lim < safe) safe = lim; \
        uint64_t i_end = i + safe; \
        while (i < i_end) { \
                int32x4_t d_v_a = vsubq_s32(vshrq_n_s32(level_a, 8), mean_a); \
                int32x4_t dn_a = vqdmulhq_s32(d_v_a, inv_std_a); \
                int32x4_t lvb5_a = zero_v; \
                if (LVB_T1 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t1)); \
                if (LVB_T2 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t2)); \
                if (LVB_T3 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t3)); \
                if (LVB_T4 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t4)); \
                if (LVB_T5 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t5)); \
                int32x4_t ctx_v_a = vmlaq_s32(ctx_base_a, lvb5_a, lvb_m_v); \
                int32_t ctx0 = vgetq_lane_s32(ctx_v_a, 0); \
                int32_t ctx1 = vgetq_lane_s32(ctx_v_a, 1); \
                int32_t ctx2 = vgetq_lane_s32(ctx_v_a, 2); \
                int32_t ctx3 = vgetq_lane_s32(ctx_v_a, 3); \
                uint32x4_t slot_v_a = vandq_u32(st_v_a, vdupq_n_u32(8191)); \
                uint32_t slot0 = vgetq_lane_u32(slot_v_a, 0); \
                uint32_t slot1 = vgetq_lane_u32(slot_v_a, 1); \
                uint32_t slot2 = vgetq_lane_u32(slot_v_a, 2); \
                uint32_t slot3 = vgetq_lane_u32(slot_v_a, 3); \
                uint32_t sym0 = clut[(uint64_t)ctx0 * 2048 + (slot0 >> 2)]; \
                uint64_t v0 = fc[(uint64_t)ctx0 * 144 + sym0]; \
                uint32_t sym1 = clut[(uint64_t)ctx1 * 2048 + (slot1 >> 2)]; \
                uint64_t v1 = fc[(uint64_t)ctx1 * 144 + sym1]; \
                uint32_t sym2 = clut[(uint64_t)ctx2 * 2048 + (slot2 >> 2)]; \
                uint64_t v2 = fc[(uint64_t)ctx2 * 144 + sym2]; \
                uint32_t sym3 = clut[(uint64_t)ctx3 * 2048 + (slot3 >> 2)]; \
                uint64_t v3 = fc[(uint64_t)ctx3 * 144 + sym3]; \
                int32x4_t lo_v_a = v4i((int32_t)v0, (int32_t)v1, (int32_t)v2, (int32_t)v3); \
                uint32x4_t f_v_a = vandq_u32(vreinterpretq_u32_s32(lo_v_a), vdupq_n_u32(65535)); \
                uint32x4_t c_v_a = vshrq_n_u32(vreinterpretq_u32_s32(lo_v_a), 16); \
                uint32x4_t bad_v_a = vcgeq_u32(vsubq_u32(slot_v_a, c_v_a), f_v_a); \
                if (__builtin_expect(vmaxvq_u32(bad_v_a) != 0, 0)) { \
                    if (vgetq_lane_u32(bad_v_a, 0)) { FcV x_; x_.v = v0; x_.f = (uint32_t)(v0 & 65535); x_.c = (uint32_t)((v0 >> 16) & 65535); if (slow_walk(&x_, ctx0, slot0, sym0, fc, nxt)) return 11; v0 = x_.v; } \
                    if (vgetq_lane_u32(bad_v_a, 1)) { FcV x_; x_.v = v1; x_.f = (uint32_t)(v1 & 65535); x_.c = (uint32_t)((v1 >> 16) & 65535); if (slow_walk(&x_, ctx1, slot1, sym1, fc, nxt)) return 11; v1 = x_.v; } \
                    if (vgetq_lane_u32(bad_v_a, 2)) { FcV x_; x_.v = v2; x_.f = (uint32_t)(v2 & 65535); x_.c = (uint32_t)((v2 >> 16) & 65535); if (slow_walk(&x_, ctx2, slot2, sym2, fc, nxt)) return 11; v2 = x_.v; } \
                    if (vgetq_lane_u32(bad_v_a, 3)) { FcV x_; x_.v = v3; x_.f = (uint32_t)(v3 & 65535); x_.c = (uint32_t)((v3 >> 16) & 65535); if (slow_walk(&x_, ctx3, slot3, sym3, fc, nxt)) return 11; v3 = x_.v; } \
                    lo_v_a = v4i((int32_t)v0, (int32_t)v1, (int32_t)v2, (int32_t)v3); \
                    f_v_a = vandq_u32(vreinterpretq_u32_s32(lo_v_a), vdupq_n_u32(65535)); \
                    c_v_a = vshrq_n_u32(vreinterpretq_u32_s32(lo_v_a), 16); \
                } \
                uint32x4_t stv_v_a = vsubq_u32(vaddq_u32(vmulq_u32(f_v_a, vshrq_n_u32(st_v_a, 13)), slot_v_a), c_v_a); \
                uint32_t p0 = vgetq_lane_u32(p_v_a, 0); \
                uint32_t p1 = vgetq_lane_u32(p_v_a, 1); \
                uint32_t p2 = vgetq_lane_u32(p_v_a, 2); \
                uint32_t p3 = vgetq_lane_u32(p_v_a, 3); \
                uint32_t wb0 = load16(comp + p0); \
                uint32_t wb1 = load16(comp + p1); \
                uint32_t wb2 = load16(comp + p2); \
                uint32_t wb3 = load16(comp + p3); \
                uint32x4_t wb_v_a = v4i((int32_t)wb0, (int32_t)wb1, (int32_t)wb2, (int32_t)wb3); \
                uint32x4_t b0_v_a = vandq_u32(wb_v_a, vdupq_n_u32(255)); \
                uint32x4_t b1_v_a = vshrq_n_u32(wb_v_a, 8); \
                uint32x4_t st1_v_a = vorrq_u32(vshlq_n_u32(stv_v_a, 8), b0_v_a); \
                uint32x4_t st2_v_a = vorrq_u32(vshlq_n_u32(st1_v_a, 8), b1_v_a); \
                uint32x4_t m1_a = vcgtq_u32(vdupq_n_u32(32768), stv_v_a); \
                uint32x4_t m2_a = vcgtq_u32(vdupq_n_u32(8388608), stv_v_a); \
                uint32x4_t st12_a = vbslq_u32(m1_a, st2_v_a, st1_v_a); \
                st_v_a = vbslq_u32(m2_a, st12_a, stv_v_a); \
                uint32x4_t inc_v_a = vaddq_u32(vandq_u32(m2_a, vdupq_n_u32(1)), vandq_u32(m1_a, vdupq_n_u32(1))); \
                p_v_a = vaddq_u32(p_v_a, inc_v_a); \
                uint32_t eb0 = (uint32_t)((v0 >> 32) & 63); \
                uint64_t w0 = load64(comp + (bp0 >> 3)); \
                uint32_t ev0 = (uint32_t)((w0 >> (bp0 & 7)) & SCM_MASK[eb0]); \
                bp0 += eb0; \
                int32_t ris0 = (int32_t)(v0 >> 48) + (int32_t)ev0; \
                int32_t ri0_0 = ((v0 >> 40) & 1) ? -ris0 : ris0; \
                uint32_t eb1 = (uint32_t)((v1 >> 32) & 63); \
                uint64_t w1 = load64(comp + (bp1 >> 3)); \
                uint32_t ev1 = (uint32_t)((w1 >> (bp1 & 7)) & SCM_MASK[eb1]); \
                bp1 += eb1; \
                int32_t ris1 = (int32_t)(v1 >> 48) + (int32_t)ev1; \
                int32_t ri0_1 = ((v1 >> 40) & 1) ? -ris1 : ris1; \
                uint32_t eb2 = (uint32_t)((v2 >> 32) & 63); \
                uint64_t w2 = load64(comp + (bp2 >> 3)); \
                uint32_t ev2 = (uint32_t)((w2 >> (bp2 & 7)) & SCM_MASK[eb2]); \
                bp2 += eb2; \
                int32_t ris2 = (int32_t)(v2 >> 48) + (int32_t)ev2; \
                int32_t ri0_2 = ((v2 >> 40) & 1) ? -ris2 : ris2; \
                uint32_t eb3 = (uint32_t)((v3 >> 32) & 63); \
                uint64_t w3 = load64(comp + (bp3 >> 3)); \
                uint32_t ev3 = (uint32_t)((w3 >> (bp3 & 7)) & SCM_MASK[eb3]); \
                bp3 += eb3; \
                int32_t ris3 = (int32_t)(v3 >> 48) + (int32_t)ev3; \
                int32_t ri0_3 = ((v3 >> 40) & 1) ? -ris3 : ris3; \
                int32x4_t ri0_v_a = v4i(ri0_0, ri0_1, ri0_2, ri0_3); \
                int32x4_t ri_v_a = vaddq_s32(ri0_v_a, vshrq_n_s32(vmulq_s32(prev_ri_a, ar1_a), 8)); \
                int32x4_t round_v_a = vshrq_n_s32(vaddq_s32(level_a, c127_v), 8); \
                int32x4_t x_v_a = vaddq_s32(round_v_a, ri_v_a); \
                store16(dst + at0, vgetq_lane_s32(x_v_a, 0)); \
                store16(dst + at1, vgetq_lane_s32(x_v_a, 1)); \
                store16(dst + at2, vgetq_lane_s32(x_v_a, 2)); \
                store16(dst + at3, vgetq_lane_s32(x_v_a, 3)); \
                at0 += 2; \
                at1 += 2; \
                at2 += 2; \
                at3 += 2; \
                int32x4_t a_v_a = vabsq_s32(ri_v_a); \
                int32x4_t w0_v_a = vshrq_n_s32(vmulq_s32(vsubq_s32(a_v_a, vsubq_s32(T_a, ramp_a)), inv_ramp_a), 8); \
                int32x4_t w_v_a = vbslq_s32(vreinterpretq_u32_s32(vcgeq_s32(a_v_a, vaddq_s32(T_a, ramp_a))), c256_v, vmaxq_s32(w0_v_a, zero_v)); \
                int32x4_t agc_a = vminq_s32(age_a, c63_v); \
                int32x4_t k0b_v_a = v4i(k0b_tab[0*64 + (vgetq_lane_s32(agc_a, 0) & 63)], k0b_tab[1*64 + (vgetq_lane_s32(agc_a, 1) & 63)], k0b_tab[2*64 + (vgetq_lane_s32(agc_a, 2) & 63)], k0b_tab[3*64 + (vgetq_lane_s32(agc_a, 3) & 63)]); \
                int32x4_t lvl_u_a = vaddq_s32(level_a, vqdmulhq_s32(vshlq_n_s32(ri_v_a, 15), k0b_v_a)); \
                int32x4_t diff_a = vsubq_s32(vshlq_n_s32(x_v_a, 8), lvl_u_a); \
                int32x4_t level_new_a = vaddq_s32(lvl_u_a, vqdmulhq_s32(vshlq_n_s32(w_v_a, 22), vshlq_n_s32(diff_a, 1))); \
                uint32x4_t reset_a = vcgtq_s32(w_v_a, rst_a); \
                int32x4_t age_new_a = vbslq_s32(reset_a, zero_v, vaddq_s32(age_a, c1_v)); \
                uint32x4_t hit_a = vcgeq_s32(age_new_a, thr_a); \
                int32x4_t agb_inc_a = vminq_s32(vbslq_s32(hit_a, vaddq_s32(agb_a, c1_v), agb_a), c8_v); \
                int32x4_t thr_next_a = vbslq_s32(vcltq_s32(thr_a, c4_v), vaddq_s32(thr_a, c1_v), vshlq_n_s32(thr_a, 1)); \
                int32x4_t thr_upd_a = vbslq_s32(hit_a, thr_next_a, thr_a); \
                agb_a = vbslq_s32(reset_a, zero_v, agb_inc_a); \
                thr_a = vbslq_s32(reset_a, c1_v, thr_upd_a); \
                age_a = age_new_a; \
                prev_ri_a = ri_v_a; \
                level_a = level_new_a; \
                int32x4_t agb_c_a = vminq_s32(agb_a, agb_max_v); \
                int32x4_t ap_v_a = vabsq_s32(ri_v_a); \
                int32x4_t pab_v_a = vsubq_s32(zero_v, vcmp_ge(ap_v_a, pab_t1)); \
                pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t2)); \
                if (PAB_T3 != 2147483647) pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t3)); \
                if (PAB_T4 != 2147483647) pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t4)); \
                int32x4_t pv_v_a = vsubq_s32(zero_v, vcgtq_s32(zero_v, ri_v_a)); \
                ctx_base_a = vaddq_s32(vaddq_s32(vmulq_s32(agb_c_a, agb_m_v), vshlq_n_s32(vaddq_s32(vshlq_n_s32(pab_v_a, 1), pv_v_a), S2_M)), s2c_a); \
                int32x4_t d_v_b = vsubq_s32(vshrq_n_s32(level_b, 8), mean_b); \
                int32x4_t dn_b = vqdmulhq_s32(d_v_b, inv_std_b); \
                int32x4_t lvb5_b = zero_v; \
                if (LVB_T1 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t1)); \
                if (LVB_T2 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t2)); \
                if (LVB_T3 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t3)); \
                if (LVB_T4 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t4)); \
                if (LVB_T5 != 2147483647) lvb5_b = vsubq_s32(lvb5_b, vcmp_ge(dn_b, lvb_t5)); \
                int32x4_t ctx_v_b = vmlaq_s32(ctx_base_b, lvb5_b, lvb_m_v); \
                int32_t ctx4 = vgetq_lane_s32(ctx_v_b, 0); \
                int32_t ctx5 = vgetq_lane_s32(ctx_v_b, 1); \
                int32_t ctx6 = vgetq_lane_s32(ctx_v_b, 2); \
                int32_t ctx7 = vgetq_lane_s32(ctx_v_b, 3); \
                uint32x4_t slot_v_b = vandq_u32(st_v_b, vdupq_n_u32(8191)); \
                uint32_t slot4 = vgetq_lane_u32(slot_v_b, 0); \
                uint32_t slot5 = vgetq_lane_u32(slot_v_b, 1); \
                uint32_t slot6 = vgetq_lane_u32(slot_v_b, 2); \
                uint32_t slot7 = vgetq_lane_u32(slot_v_b, 3); \
                uint32_t sym4 = clut[(uint64_t)ctx4 * 2048 + (slot4 >> 2)]; \
                uint64_t v4 = fc[(uint64_t)ctx4 * 144 + sym4]; \
                uint32_t sym5 = clut[(uint64_t)ctx5 * 2048 + (slot5 >> 2)]; \
                uint64_t v5 = fc[(uint64_t)ctx5 * 144 + sym5]; \
                uint32_t sym6 = clut[(uint64_t)ctx6 * 2048 + (slot6 >> 2)]; \
                uint64_t v6 = fc[(uint64_t)ctx6 * 144 + sym6]; \
                uint32_t sym7 = clut[(uint64_t)ctx7 * 2048 + (slot7 >> 2)]; \
                uint64_t v7 = fc[(uint64_t)ctx7 * 144 + sym7]; \
                int32x4_t lo_v_b = v4i((int32_t)v4, (int32_t)v5, (int32_t)v6, (int32_t)v7); \
                uint32x4_t f_v_b = vandq_u32(vreinterpretq_u32_s32(lo_v_b), vdupq_n_u32(65535)); \
                uint32x4_t c_v_b = vshrq_n_u32(vreinterpretq_u32_s32(lo_v_b), 16); \
                uint32x4_t bad_v_b = vcgeq_u32(vsubq_u32(slot_v_b, c_v_b), f_v_b); \
                if (__builtin_expect(vmaxvq_u32(bad_v_b) != 0, 0)) { \
                    if (vgetq_lane_u32(bad_v_b, 0)) { FcV x_; x_.v = v4; x_.f = (uint32_t)(v4 & 65535); x_.c = (uint32_t)((v4 >> 16) & 65535); if (slow_walk(&x_, ctx4, slot4, sym4, fc, nxt)) return 11; v4 = x_.v; } \
                    if (vgetq_lane_u32(bad_v_b, 1)) { FcV x_; x_.v = v5; x_.f = (uint32_t)(v5 & 65535); x_.c = (uint32_t)((v5 >> 16) & 65535); if (slow_walk(&x_, ctx5, slot5, sym5, fc, nxt)) return 11; v5 = x_.v; } \
                    if (vgetq_lane_u32(bad_v_b, 2)) { FcV x_; x_.v = v6; x_.f = (uint32_t)(v6 & 65535); x_.c = (uint32_t)((v6 >> 16) & 65535); if (slow_walk(&x_, ctx6, slot6, sym6, fc, nxt)) return 11; v6 = x_.v; } \
                    if (vgetq_lane_u32(bad_v_b, 3)) { FcV x_; x_.v = v7; x_.f = (uint32_t)(v7 & 65535); x_.c = (uint32_t)((v7 >> 16) & 65535); if (slow_walk(&x_, ctx7, slot7, sym7, fc, nxt)) return 11; v7 = x_.v; } \
                    lo_v_b = v4i((int32_t)v4, (int32_t)v5, (int32_t)v6, (int32_t)v7); \
                    f_v_b = vandq_u32(vreinterpretq_u32_s32(lo_v_b), vdupq_n_u32(65535)); \
                    c_v_b = vshrq_n_u32(vreinterpretq_u32_s32(lo_v_b), 16); \
                } \
                uint32x4_t stv_v_b = vsubq_u32(vaddq_u32(vmulq_u32(f_v_b, vshrq_n_u32(st_v_b, 13)), slot_v_b), c_v_b); \
                uint32_t p4 = vgetq_lane_u32(p_v_b, 0); \
                uint32_t p5 = vgetq_lane_u32(p_v_b, 1); \
                uint32_t p6 = vgetq_lane_u32(p_v_b, 2); \
                uint32_t p7 = vgetq_lane_u32(p_v_b, 3); \
                uint32_t wb4 = load16(comp + p4); \
                uint32_t wb5 = load16(comp + p5); \
                uint32_t wb6 = load16(comp + p6); \
                uint32_t wb7 = load16(comp + p7); \
                uint32x4_t wb_v_b = v4i((int32_t)wb4, (int32_t)wb5, (int32_t)wb6, (int32_t)wb7); \
                uint32x4_t b0_v_b = vandq_u32(wb_v_b, vdupq_n_u32(255)); \
                uint32x4_t b1_v_b = vshrq_n_u32(wb_v_b, 8); \
                uint32x4_t st1_v_b = vorrq_u32(vshlq_n_u32(stv_v_b, 8), b0_v_b); \
                uint32x4_t st2_v_b = vorrq_u32(vshlq_n_u32(st1_v_b, 8), b1_v_b); \
                uint32x4_t m1_b = vcgtq_u32(vdupq_n_u32(32768), stv_v_b); \
                uint32x4_t m2_b = vcgtq_u32(vdupq_n_u32(8388608), stv_v_b); \
                uint32x4_t st12_b = vbslq_u32(m1_b, st2_v_b, st1_v_b); \
                st_v_b = vbslq_u32(m2_b, st12_b, stv_v_b); \
                uint32x4_t inc_v_b = vaddq_u32(vandq_u32(m2_b, vdupq_n_u32(1)), vandq_u32(m1_b, vdupq_n_u32(1))); \
                p_v_b = vaddq_u32(p_v_b, inc_v_b); \
                uint32_t eb4 = (uint32_t)((v4 >> 32) & 63); \
                uint64_t w4 = load64(comp + (bp4 >> 3)); \
                uint32_t ev4 = (uint32_t)((w4 >> (bp4 & 7)) & SCM_MASK[eb4]); \
                bp4 += eb4; \
                int32_t ris4 = (int32_t)(v4 >> 48) + (int32_t)ev4; \
                int32_t ri0_4 = ((v4 >> 40) & 1) ? -ris4 : ris4; \
                uint32_t eb5 = (uint32_t)((v5 >> 32) & 63); \
                uint64_t w5 = load64(comp + (bp5 >> 3)); \
                uint32_t ev5 = (uint32_t)((w5 >> (bp5 & 7)) & SCM_MASK[eb5]); \
                bp5 += eb5; \
                int32_t ris5 = (int32_t)(v5 >> 48) + (int32_t)ev5; \
                int32_t ri0_5 = ((v5 >> 40) & 1) ? -ris5 : ris5; \
                uint32_t eb6 = (uint32_t)((v6 >> 32) & 63); \
                uint64_t w6 = load64(comp + (bp6 >> 3)); \
                uint32_t ev6 = (uint32_t)((w6 >> (bp6 & 7)) & SCM_MASK[eb6]); \
                bp6 += eb6; \
                int32_t ris6 = (int32_t)(v6 >> 48) + (int32_t)ev6; \
                int32_t ri0_6 = ((v6 >> 40) & 1) ? -ris6 : ris6; \
                uint32_t eb7 = (uint32_t)((v7 >> 32) & 63); \
                uint64_t w7 = load64(comp + (bp7 >> 3)); \
                uint32_t ev7 = (uint32_t)((w7 >> (bp7 & 7)) & SCM_MASK[eb7]); \
                bp7 += eb7; \
                int32_t ris7 = (int32_t)(v7 >> 48) + (int32_t)ev7; \
                int32_t ri0_7 = ((v7 >> 40) & 1) ? -ris7 : ris7; \
                int32x4_t ri0_v_b = v4i(ri0_4, ri0_5, ri0_6, ri0_7); \
                int32x4_t ri_v_b = vaddq_s32(ri0_v_b, vshrq_n_s32(vmulq_s32(prev_ri_b, ar1_b), 8)); \
                int32x4_t round_v_b = vshrq_n_s32(vaddq_s32(level_b, c127_v), 8); \
                int32x4_t x_v_b = vaddq_s32(round_v_b, ri_v_b); \
                store16(dst + at4, vgetq_lane_s32(x_v_b, 0)); \
                store16(dst + at5, vgetq_lane_s32(x_v_b, 1)); \
                store16(dst + at6, vgetq_lane_s32(x_v_b, 2)); \
                store16(dst + at7, vgetq_lane_s32(x_v_b, 3)); \
                at4 += 2; \
                at5 += 2; \
                at6 += 2; \
                at7 += 2; \
                int32x4_t a_v_b = vabsq_s32(ri_v_b); \
                int32x4_t w0_v_b = vshrq_n_s32(vmulq_s32(vsubq_s32(a_v_b, vsubq_s32(T_b, ramp_b)), inv_ramp_b), 8); \
                int32x4_t w_v_b = vbslq_s32(vreinterpretq_u32_s32(vcgeq_s32(a_v_b, vaddq_s32(T_b, ramp_b))), c256_v, vmaxq_s32(w0_v_b, zero_v)); \
                int32x4_t agc_b = vminq_s32(age_b, c63_v); \
                int32x4_t k0b_v_b = v4i(k0b_tab[4*64 + (vgetq_lane_s32(agc_b, 0) & 63)], k0b_tab[5*64 + (vgetq_lane_s32(agc_b, 1) & 63)], k0b_tab[6*64 + (vgetq_lane_s32(agc_b, 2) & 63)], k0b_tab[7*64 + (vgetq_lane_s32(agc_b, 3) & 63)]); \
                int32x4_t lvl_u_b = vaddq_s32(level_b, vqdmulhq_s32(vshlq_n_s32(ri_v_b, 15), k0b_v_b)); \
                int32x4_t diff_b = vsubq_s32(vshlq_n_s32(x_v_b, 8), lvl_u_b); \
                int32x4_t level_new_b = vaddq_s32(lvl_u_b, vqdmulhq_s32(vshlq_n_s32(w_v_b, 22), vshlq_n_s32(diff_b, 1))); \
                uint32x4_t reset_b = vcgtq_s32(w_v_b, rst_b); \
                int32x4_t age_new_b = vbslq_s32(reset_b, zero_v, vaddq_s32(age_b, c1_v)); \
                uint32x4_t hit_b = vcgeq_s32(age_new_b, thr_b); \
                int32x4_t agb_inc_b = vminq_s32(vbslq_s32(hit_b, vaddq_s32(agb_b, c1_v), agb_b), c8_v); \
                int32x4_t thr_next_b = vbslq_s32(vcltq_s32(thr_b, c4_v), vaddq_s32(thr_b, c1_v), vshlq_n_s32(thr_b, 1)); \
                int32x4_t thr_upd_b = vbslq_s32(hit_b, thr_next_b, thr_b); \
                agb_b = vbslq_s32(reset_b, zero_v, agb_inc_b); \
                thr_b = vbslq_s32(reset_b, c1_v, thr_upd_b); \
                age_b = age_new_b; \
                prev_ri_b = ri_v_b; \
                level_b = level_new_b; \
                int32x4_t agb_c_b = vminq_s32(agb_b, agb_max_v); \
                int32x4_t ap_v_b = vabsq_s32(ri_v_b); \
                int32x4_t pab_v_b = vsubq_s32(zero_v, vcmp_ge(ap_v_b, pab_t1)); \
                pab_v_b = vsubq_s32(pab_v_b, vcmp_ge(ap_v_b, pab_t2)); \
                if (PAB_T3 != 2147483647) pab_v_b = vsubq_s32(pab_v_b, vcmp_ge(ap_v_b, pab_t3)); \
                if (PAB_T4 != 2147483647) pab_v_b = vsubq_s32(pab_v_b, vcmp_ge(ap_v_b, pab_t4)); \
                int32x4_t pv_v_b = vsubq_s32(zero_v, vcgtq_s32(zero_v, ri_v_b)); \
                ctx_base_b = vaddq_s32(vaddq_s32(vmulq_s32(agb_c_b, agb_m_v), vshlq_n_s32(vaddq_s32(vshlq_n_s32(pab_v_b, 1), pv_v_b), S2_M)), s2c_b); \
            i++; \
        } \
    } \
    int32_t level_arr[8], age_arr[8], pri_arr[8]; \
    vst1q_s32(level_arr + 0, level_a); vst1q_s32(age_arr + 0, age_a); vst1q_s32(pri_arr + 0, prev_ri_a); \
    vst1q_s32(level_arr + 4, level_b); vst1q_s32(age_arr + 4, age_b); vst1q_s32(pri_arr + 4, prev_ri_b); \
    { ScmLaneState *s_ = &states[ci0]; s_->st = vgetq_lane_u32(st_v_a, 0); s_->pbp = ((uint64_t)bp0 << 32) | vgetq_lane_u32(p_v_a, 0); s_->at = at0; s_->rem = rem0 - m; s_->level = level_arr[0]; s_->prev = pri_arr[0]; s_->age = (uint32_t)age_arr[0]; s_->prev_ri = pri_arr[0]; } \
    { ScmLaneState *s_ = &states[ci1]; s_->st = vgetq_lane_u32(st_v_a, 1); s_->pbp = ((uint64_t)bp1 << 32) | vgetq_lane_u32(p_v_a, 1); s_->at = at1; s_->rem = rem1 - m; s_->level = level_arr[1]; s_->prev = pri_arr[1]; s_->age = (uint32_t)age_arr[1]; s_->prev_ri = pri_arr[1]; } \
    { ScmLaneState *s_ = &states[ci2]; s_->st = vgetq_lane_u32(st_v_a, 2); s_->pbp = ((uint64_t)bp2 << 32) | vgetq_lane_u32(p_v_a, 2); s_->at = at2; s_->rem = rem2 - m; s_->level = level_arr[2]; s_->prev = pri_arr[2]; s_->age = (uint32_t)age_arr[2]; s_->prev_ri = pri_arr[2]; } \
    { ScmLaneState *s_ = &states[ci3]; s_->st = vgetq_lane_u32(st_v_a, 3); s_->pbp = ((uint64_t)bp3 << 32) | vgetq_lane_u32(p_v_a, 3); s_->at = at3; s_->rem = rem3 - m; s_->level = level_arr[3]; s_->prev = pri_arr[3]; s_->age = (uint32_t)age_arr[3]; s_->prev_ri = pri_arr[3]; } \
    { ScmLaneState *s_ = &states[ci4]; s_->st = vgetq_lane_u32(st_v_b, 0); s_->pbp = ((uint64_t)bp4 << 32) | vgetq_lane_u32(p_v_b, 0); s_->at = at4; s_->rem = rem4 - m; s_->level = level_arr[4]; s_->prev = pri_arr[4]; s_->age = (uint32_t)age_arr[4]; s_->prev_ri = pri_arr[4]; } \
    { ScmLaneState *s_ = &states[ci5]; s_->st = vgetq_lane_u32(st_v_b, 1); s_->pbp = ((uint64_t)bp5 << 32) | vgetq_lane_u32(p_v_b, 1); s_->at = at5; s_->rem = rem5 - m; s_->level = level_arr[5]; s_->prev = pri_arr[5]; s_->age = (uint32_t)age_arr[5]; s_->prev_ri = pri_arr[5]; } \
    { ScmLaneState *s_ = &states[ci6]; s_->st = vgetq_lane_u32(st_v_b, 2); s_->pbp = ((uint64_t)bp6 << 32) | vgetq_lane_u32(p_v_b, 2); s_->at = at6; s_->rem = rem6 - m; s_->level = level_arr[6]; s_->prev = pri_arr[6]; s_->age = (uint32_t)age_arr[6]; s_->prev_ri = pri_arr[6]; } \
    { ScmLaneState *s_ = &states[ci7]; s_->st = vgetq_lane_u32(st_v_b, 3); s_->pbp = ((uint64_t)bp7 << 32) | vgetq_lane_u32(p_v_b, 3); s_->at = at7; s_->rem = rem7 - m; s_->level = level_arr[7]; s_->prev = pri_arr[7]; s_->age = (uint32_t)age_arr[7]; s_->prev_ri = pri_arr[7]; } \
    return 0; \
}

#define DEFINE_G8V2(NAME, MODE, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4) \
    DEFINE_G8V2_BODY(NAME, MODE, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4)

#define DEFINE_G4V2_BODY(NAME, MODE, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4) \
static int NAME(const uint8_t *restrict comp, uint64_t comp_len, \
                const uint64_t *restrict fc, const uint8_t *restrict clut, const uint8_t *restrict nxt, \
                const ScmChunk *restrict chunks, const ScmParams *restrict params, const uint8_t *restrict cfgs, \
                uint8_t *restrict dst, uint64_t dst_len, \
                uint32_t ci0, uint32_t ci1, uint32_t ci2, uint32_t ci3, uint32_t nctx, ScmLaneState *restrict states) { \
    const uint64_t *restrict merged = 0; (void)merged; (void)nctx; \
    const ScmChunk *ch0 = &chunks[ci0]; \
    const ScmChunk *ch1 = &chunks[ci1]; \
    const ScmChunk *ch2 = &chunks[ci2]; \
    const ScmChunk *ch3 = &chunks[ci3]; \
    LaneCfg cf0, cf1, cf2, cf3; \
    lane_cfg(ch0, params, cfgs, &cf0); \
    lane_cfg(ch1, params, cfgs, &cf1); \
    lane_cfg(ch2, params, cfgs, &cf2); \
    lane_cfg(ch3, params, cfgs, &cf3); \
    uint64_t m = states[ci0].rem; \
    if (states[ci1].rem < m) m = states[ci1].rem; \
    if (states[ci2].rem < m) m = states[ci2].rem; \
    if (states[ci3].rem < m) m = states[ci3].rem; \
    if (m == 0) return 0; \
    uint64_t rem0 = states[ci0].rem; \
    uint64_t rem1 = states[ci1].rem; \
    uint64_t rem2 = states[ci2].rem; \
    uint64_t rem3 = states[ci3].rem; \
    if (states[ci0].at + 2 * m > dst_len || states[ci1].at + 2 * m > dst_len || states[ci2].at + 2 * m > dst_len || states[ci3].at + 2 * m > dst_len) return 1; \
    uint32_t bp0 = (uint32_t)(states[ci0].pbp >> 32); \
    uint32_t bp1 = (uint32_t)(states[ci1].pbp >> 32); \
    uint32_t bp2 = (uint32_t)(states[ci2].pbp >> 32); \
    uint32_t bp3 = (uint32_t)(states[ci3].pbp >> 32); \
    uint64_t at0 = states[ci0].at; \
    uint64_t at1 = states[ci1].at; \
    uint64_t at2 = states[ci2].at; \
    uint64_t at3 = states[ci3].at; \
    if (comp_len < 8 || comp_len > 0x7FFFFFFFu) return 1; \
    uint64_t clen2 = comp_len - 2, clen8 = comp_len - 8; \
    const int32x4_t T_a = v4i(cf0.T, cf1.T, cf2.T, cf3.T); \
    const int32x4_t ramp_a = v4i(cf0.ramp, cf1.ramp, cf2.ramp, cf3.ramp); \
    const int32x4_t inv_ramp_a = v4i(cf0.inv_ramp, cf1.inv_ramp, cf2.inv_ramp, cf3.inv_ramp); \
    const int32x4_t ar1_a = v4i(cf0.ar1, cf1.ar1, cf2.ar1, cf3.ar1); \
    const int32x4_t rst_a = v4i(cf0.rst, cf1.rst, cf2.rst, cf3.rst); \
    const int32x4_t inv_std_a = v4i((cf0.inv_std << 15), (cf1.inv_std << 15), (cf2.inv_std << 15), (cf3.inv_std << 15)); \
    const int32x4_t mean_a = v4i(cf0.mean, cf1.mean, cf2.mean, cf3.mean); \
    const int32x4_t s2c_a = v4i((cf0.s2c * S2_M), (cf1.s2c * S2_M), (cf2.s2c * S2_M), (cf3.s2c * S2_M)); \
    const int32x4_t lvb_t1 = vdupq_n_s32(LVB_T1); \
    const int32x4_t lvb_t2 = vdupq_n_s32(LVB_T2); \
    const int32x4_t lvb_t3 = vdupq_n_s32(LVB_T3); \
    const int32x4_t lvb_t4 = vdupq_n_s32(LVB_T4); \
    const int32x4_t lvb_t5 = vdupq_n_s32(LVB_T5); \
    const int32x4_t pab_t1 = vdupq_n_s32(PAB_T1); \
    const int32x4_t pab_t2 = vdupq_n_s32(PAB_T2); \
    const int32x4_t pab_t3 = vdupq_n_s32(PAB_T3); \
    const int32x4_t pab_t4 = vdupq_n_s32(PAB_T4); \
    const int32x4_t agb_max_v = vdupq_n_s32(AGB_MAX); \
    const int32x4_t agb_m_v = vdupq_n_s32(AGB_M); \
    const int32x4_t lvb_m_v = vdupq_n_s32(LVB_M); \
    const int32x4_t zero_v = vdupq_n_s32(0); \
    const int32x4_t c127_v = vdupq_n_s32(127); \
    const int32x4_t c256_v = vdupq_n_s32(256); \
    const int32x4_t c63_v = vdupq_n_s32(63); \
    const int32x4_t c8_v = vdupq_n_s32(8); \
    const int32x4_t c4_v = vdupq_n_s32(4); \
    const int32x4_t c1_v = vdupq_n_s32(1); \
    uint32x4_t st_v_a = v4i((int32_t)states[ci0].st, (int32_t)states[ci1].st, (int32_t)states[ci2].st, (int32_t)states[ci3].st); \
    uint32x4_t p_v_a = v4i((int32_t)(uint32_t)states[ci0].pbp, (int32_t)(uint32_t)states[ci1].pbp, (int32_t)(uint32_t)states[ci2].pbp, (int32_t)(uint32_t)states[ci3].pbp); \
    int32x4_t level_a = v4i(states[ci0].level, states[ci1].level, states[ci2].level, states[ci3].level); \
    int32x4_t age_a = v4i((int32_t)states[ci0].age, (int32_t)states[ci1].age, (int32_t)states[ci2].age, (int32_t)states[ci3].age); \
    int32x4_t prev_ri_a = v4i(states[ci0].prev_ri, states[ci1].prev_ri, states[ci2].prev_ri, states[ci3].prev_ri); \
    int32x4_t agb_a = zero_v; \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(1))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(2))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(3))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(4))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(8))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(16))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(32))); \
    agb_a = vsubq_s32(agb_a, vcmp_ge(age_a, vdupq_n_s32(64))); \
    agb_a = vminq_s32(agb_a, c8_v); \
    int32x4_t thr_a = vdupq_n_s32(128); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(64)), vdupq_n_s32(64), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(32)), vdupq_n_s32(32), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(16)), vdupq_n_s32(16), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(8)), vdupq_n_s32(8), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(4)), vdupq_n_s32(4), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(3)), vdupq_n_s32(3), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(2)), vdupq_n_s32(2), thr_a); \
    thr_a = vbslq_s32(vcltq_s32(age_a, vdupq_n_s32(1)), vdupq_n_s32(1), thr_a); \
    int32x4_t agb_c0_a = vminq_s32(agb_a, agb_max_v); \
    int32x4_t ap0_a = vabsq_s32(prev_ri_a); \
    int32x4_t pab0_a = vsubq_s32(zero_v, vcmp_ge(ap0_a, pab_t1)); \
    pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t2)); \
    if (PAB_T3 != 2147483647) pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t3)); \
    if (PAB_T4 != 2147483647) pab0_a = vsubq_s32(pab0_a, vcmp_ge(ap0_a, pab_t4)); \
    int32x4_t pv0_a = vsubq_s32(zero_v, vcgtq_s32(zero_v, prev_ri_a)); \
    int32x4_t ctx_base_a = vaddq_s32(vaddq_s32(vmulq_s32(agb_c0_a, agb_m_v), vshlq_n_s32(vaddq_s32(vshlq_n_s32(pab0_a, 1), pv0_a), S2_M)), s2c_a); \
    int32_t k0b_tab[256]; \
    build_k0b(k0b_tab + 0, cf0.km, cf0.k0m); \
    build_k0b(k0b_tab + 64, cf1.km, cf1.k0m); \
    build_k0b(k0b_tab + 128, cf2.km, cf2.k0m); \
    build_k0b(k0b_tab + 192, cf3.km, cf3.k0m); \
    for (int q = 0; q < 256; q++) k0b_tab[q] <<= 8; \
    uint64_t i = 0; \
    while (i < m) { \
        uint32_t p0 = vgetq_lane_u32(p_v_a, 0); \
        uint32_t p1 = vgetq_lane_u32(p_v_a, 1); \
        uint32_t p2 = vgetq_lane_u32(p_v_a, 2); \
        uint32_t p3 = vgetq_lane_u32(p_v_a, 3); \
        uint64_t by0 = (uint64_t)(bp0 >> 3); \
        uint64_t by1 = (uint64_t)(bp1 >> 3); \
        uint64_t by2 = (uint64_t)(bp2 >> 3); \
        uint64_t by3 = (uint64_t)(bp3 >> 3); \
        if (p0 > clen2 || p1 > clen2 || p2 > clen2 || p3 > clen2 || by0 > clen8 || by1 > clen8 || by2 > clen8 || by3 > clen8) return 16; \
        uint64_t safe = m - i; \
        uint64_t lim; \
        lim = ((clen2 - p0) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p1) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p2) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen2 - p3) >> 1) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by0) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by1) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by2) >> 3) + 1; if (lim < safe) safe = lim; \
        lim = ((clen8 - by3) >> 3) + 1; if (lim < safe) safe = lim; \
        uint64_t i_end = i + safe; \
        while (i < i_end) { \
                int32x4_t d_v_a = vsubq_s32(vshrq_n_s32(level_a, 8), mean_a); \
                int32x4_t dn_a = vqdmulhq_s32(d_v_a, inv_std_a); \
                int32x4_t lvb5_a = zero_v; \
                if (LVB_T1 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t1)); \
                if (LVB_T2 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t2)); \
                if (LVB_T3 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t3)); \
                if (LVB_T4 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t4)); \
                if (LVB_T5 != 2147483647) lvb5_a = vsubq_s32(lvb5_a, vcmp_ge(dn_a, lvb_t5)); \
                int32x4_t ctx_v_a = vmlaq_s32(ctx_base_a, lvb5_a, lvb_m_v); \
                int32_t ctx0 = vgetq_lane_s32(ctx_v_a, 0); \
                int32_t ctx1 = vgetq_lane_s32(ctx_v_a, 1); \
                int32_t ctx2 = vgetq_lane_s32(ctx_v_a, 2); \
                int32_t ctx3 = vgetq_lane_s32(ctx_v_a, 3); \
                uint32x4_t slot_v_a = vandq_u32(st_v_a, vdupq_n_u32(8191)); \
                uint32_t slot0 = vgetq_lane_u32(slot_v_a, 0); \
                uint32_t slot1 = vgetq_lane_u32(slot_v_a, 1); \
                uint32_t slot2 = vgetq_lane_u32(slot_v_a, 2); \
                uint32_t slot3 = vgetq_lane_u32(slot_v_a, 3); \
                uint32_t sym0 = clut[(uint64_t)ctx0 * 2048 + (slot0 >> 2)]; \
                uint64_t v0 = fc[(uint64_t)ctx0 * 144 + sym0]; \
                uint32_t sym1 = clut[(uint64_t)ctx1 * 2048 + (slot1 >> 2)]; \
                uint64_t v1 = fc[(uint64_t)ctx1 * 144 + sym1]; \
                uint32_t sym2 = clut[(uint64_t)ctx2 * 2048 + (slot2 >> 2)]; \
                uint64_t v2 = fc[(uint64_t)ctx2 * 144 + sym2]; \
                uint32_t sym3 = clut[(uint64_t)ctx3 * 2048 + (slot3 >> 2)]; \
                uint64_t v3 = fc[(uint64_t)ctx3 * 144 + sym3]; \
                int32x4_t lo_v_a = v4i((int32_t)v0, (int32_t)v1, (int32_t)v2, (int32_t)v3); \
                uint32x4_t f_v_a = vandq_u32(vreinterpretq_u32_s32(lo_v_a), vdupq_n_u32(65535)); \
                uint32x4_t c_v_a = vshrq_n_u32(vreinterpretq_u32_s32(lo_v_a), 16); \
                uint32x4_t bad_v_a = vcgeq_u32(vsubq_u32(slot_v_a, c_v_a), f_v_a); \
                if (__builtin_expect(vmaxvq_u32(bad_v_a) != 0, 0)) { \
                    if (vgetq_lane_u32(bad_v_a, 0)) { FcV x_; x_.v = v0; x_.f = (uint32_t)(v0 & 65535); x_.c = (uint32_t)((v0 >> 16) & 65535); if (slow_walk(&x_, ctx0, slot0, sym0, fc, nxt)) return 11; v0 = x_.v; } \
                    if (vgetq_lane_u32(bad_v_a, 1)) { FcV x_; x_.v = v1; x_.f = (uint32_t)(v1 & 65535); x_.c = (uint32_t)((v1 >> 16) & 65535); if (slow_walk(&x_, ctx1, slot1, sym1, fc, nxt)) return 11; v1 = x_.v; } \
                    if (vgetq_lane_u32(bad_v_a, 2)) { FcV x_; x_.v = v2; x_.f = (uint32_t)(v2 & 65535); x_.c = (uint32_t)((v2 >> 16) & 65535); if (slow_walk(&x_, ctx2, slot2, sym2, fc, nxt)) return 11; v2 = x_.v; } \
                    if (vgetq_lane_u32(bad_v_a, 3)) { FcV x_; x_.v = v3; x_.f = (uint32_t)(v3 & 65535); x_.c = (uint32_t)((v3 >> 16) & 65535); if (slow_walk(&x_, ctx3, slot3, sym3, fc, nxt)) return 11; v3 = x_.v; } \
                    lo_v_a = v4i((int32_t)v0, (int32_t)v1, (int32_t)v2, (int32_t)v3); \
                    f_v_a = vandq_u32(vreinterpretq_u32_s32(lo_v_a), vdupq_n_u32(65535)); \
                    c_v_a = vshrq_n_u32(vreinterpretq_u32_s32(lo_v_a), 16); \
                } \
                uint32x4_t stv_v_a = vsubq_u32(vaddq_u32(vmulq_u32(f_v_a, vshrq_n_u32(st_v_a, 13)), slot_v_a), c_v_a); \
                uint32_t p0 = vgetq_lane_u32(p_v_a, 0); \
                uint32_t p1 = vgetq_lane_u32(p_v_a, 1); \
                uint32_t p2 = vgetq_lane_u32(p_v_a, 2); \
                uint32_t p3 = vgetq_lane_u32(p_v_a, 3); \
                uint32_t wb0 = load16(comp + p0); \
                uint32_t wb1 = load16(comp + p1); \
                uint32_t wb2 = load16(comp + p2); \
                uint32_t wb3 = load16(comp + p3); \
                uint32x4_t wb_v_a = v4i((int32_t)wb0, (int32_t)wb1, (int32_t)wb2, (int32_t)wb3); \
                uint32x4_t b0_v_a = vandq_u32(wb_v_a, vdupq_n_u32(255)); \
                uint32x4_t b1_v_a = vshrq_n_u32(wb_v_a, 8); \
                uint32x4_t st1_v_a = vorrq_u32(vshlq_n_u32(stv_v_a, 8), b0_v_a); \
                uint32x4_t st2_v_a = vorrq_u32(vshlq_n_u32(st1_v_a, 8), b1_v_a); \
                uint32x4_t m1_a = vcgtq_u32(vdupq_n_u32(32768), stv_v_a); \
                uint32x4_t m2_a = vcgtq_u32(vdupq_n_u32(8388608), stv_v_a); \
                uint32x4_t st12_a = vbslq_u32(m1_a, st2_v_a, st1_v_a); \
                st_v_a = vbslq_u32(m2_a, st12_a, stv_v_a); \
                uint32x4_t inc_v_a = vaddq_u32(vandq_u32(m2_a, vdupq_n_u32(1)), vandq_u32(m1_a, vdupq_n_u32(1))); \
                p_v_a = vaddq_u32(p_v_a, inc_v_a); \
                uint32_t eb0 = (uint32_t)((v0 >> 32) & 63); \
                uint64_t w0 = load64(comp + (bp0 >> 3)); \
                uint32_t ev0 = (uint32_t)((w0 >> (bp0 & 7)) & SCM_MASK[eb0]); \
                bp0 += eb0; \
                int32_t ris0 = (int32_t)(v0 >> 48) + (int32_t)ev0; \
                int32_t ri0_0 = ((v0 >> 40) & 1) ? -ris0 : ris0; \
                uint32_t eb1 = (uint32_t)((v1 >> 32) & 63); \
                uint64_t w1 = load64(comp + (bp1 >> 3)); \
                uint32_t ev1 = (uint32_t)((w1 >> (bp1 & 7)) & SCM_MASK[eb1]); \
                bp1 += eb1; \
                int32_t ris1 = (int32_t)(v1 >> 48) + (int32_t)ev1; \
                int32_t ri0_1 = ((v1 >> 40) & 1) ? -ris1 : ris1; \
                uint32_t eb2 = (uint32_t)((v2 >> 32) & 63); \
                uint64_t w2 = load64(comp + (bp2 >> 3)); \
                uint32_t ev2 = (uint32_t)((w2 >> (bp2 & 7)) & SCM_MASK[eb2]); \
                bp2 += eb2; \
                int32_t ris2 = (int32_t)(v2 >> 48) + (int32_t)ev2; \
                int32_t ri0_2 = ((v2 >> 40) & 1) ? -ris2 : ris2; \
                uint32_t eb3 = (uint32_t)((v3 >> 32) & 63); \
                uint64_t w3 = load64(comp + (bp3 >> 3)); \
                uint32_t ev3 = (uint32_t)((w3 >> (bp3 & 7)) & SCM_MASK[eb3]); \
                bp3 += eb3; \
                int32_t ris3 = (int32_t)(v3 >> 48) + (int32_t)ev3; \
                int32_t ri0_3 = ((v3 >> 40) & 1) ? -ris3 : ris3; \
                int32x4_t ri0_v_a = v4i(ri0_0, ri0_1, ri0_2, ri0_3); \
                int32x4_t ri_v_a = vaddq_s32(ri0_v_a, vshrq_n_s32(vmulq_s32(prev_ri_a, ar1_a), 8)); \
                int32x4_t round_v_a = vshrq_n_s32(vaddq_s32(level_a, c127_v), 8); \
                int32x4_t x_v_a = vaddq_s32(round_v_a, ri_v_a); \
                store16(dst + at0, vgetq_lane_s32(x_v_a, 0)); \
                store16(dst + at1, vgetq_lane_s32(x_v_a, 1)); \
                store16(dst + at2, vgetq_lane_s32(x_v_a, 2)); \
                store16(dst + at3, vgetq_lane_s32(x_v_a, 3)); \
                at0 += 2; \
                at1 += 2; \
                at2 += 2; \
                at3 += 2; \
                int32x4_t a_v_a = vabsq_s32(ri_v_a); \
                int32x4_t w0_v_a = vshrq_n_s32(vmulq_s32(vsubq_s32(a_v_a, vsubq_s32(T_a, ramp_a)), inv_ramp_a), 8); \
                int32x4_t w_v_a = vbslq_s32(vreinterpretq_u32_s32(vcgeq_s32(a_v_a, vaddq_s32(T_a, ramp_a))), c256_v, vmaxq_s32(w0_v_a, zero_v)); \
                int32x4_t agc_a = vminq_s32(age_a, c63_v); \
                int32x4_t k0b_v_a = v4i(k0b_tab[0*64 + (vgetq_lane_s32(agc_a, 0) & 63)], k0b_tab[1*64 + (vgetq_lane_s32(agc_a, 1) & 63)], k0b_tab[2*64 + (vgetq_lane_s32(agc_a, 2) & 63)], k0b_tab[3*64 + (vgetq_lane_s32(agc_a, 3) & 63)]); \
                int32x4_t lvl_u_a = vaddq_s32(level_a, vqdmulhq_s32(vshlq_n_s32(ri_v_a, 15), k0b_v_a)); \
                int32x4_t diff_a = vsubq_s32(vshlq_n_s32(x_v_a, 8), lvl_u_a); \
                int32x4_t level_new_a = vaddq_s32(lvl_u_a, vqdmulhq_s32(vshlq_n_s32(w_v_a, 22), vshlq_n_s32(diff_a, 1))); \
                uint32x4_t reset_a = vcgtq_s32(w_v_a, rst_a); \
                int32x4_t age_new_a = vbslq_s32(reset_a, zero_v, vaddq_s32(age_a, c1_v)); \
                uint32x4_t hit_a = vcgeq_s32(age_new_a, thr_a); \
                int32x4_t agb_inc_a = vminq_s32(vbslq_s32(hit_a, vaddq_s32(agb_a, c1_v), agb_a), c8_v); \
                int32x4_t thr_next_a = vbslq_s32(vcltq_s32(thr_a, c4_v), vaddq_s32(thr_a, c1_v), vshlq_n_s32(thr_a, 1)); \
                int32x4_t thr_upd_a = vbslq_s32(hit_a, thr_next_a, thr_a); \
                agb_a = vbslq_s32(reset_a, zero_v, agb_inc_a); \
                thr_a = vbslq_s32(reset_a, c1_v, thr_upd_a); \
                age_a = age_new_a; \
                prev_ri_a = ri_v_a; \
                level_a = level_new_a; \
                int32x4_t agb_c_a = vminq_s32(agb_a, agb_max_v); \
                int32x4_t ap_v_a = vabsq_s32(ri_v_a); \
                int32x4_t pab_v_a = vsubq_s32(zero_v, vcmp_ge(ap_v_a, pab_t1)); \
                pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t2)); \
                if (PAB_T3 != 2147483647) pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t3)); \
                if (PAB_T4 != 2147483647) pab_v_a = vsubq_s32(pab_v_a, vcmp_ge(ap_v_a, pab_t4)); \
                int32x4_t pv_v_a = vsubq_s32(zero_v, vcgtq_s32(zero_v, ri_v_a)); \
                ctx_base_a = vaddq_s32(vaddq_s32(vmulq_s32(agb_c_a, agb_m_v), vshlq_n_s32(vaddq_s32(vshlq_n_s32(pab_v_a, 1), pv_v_a), S2_M)), s2c_a); \
            i++; \
        } \
    } \
    int32_t level_arr[4], age_arr[4], pri_arr[4]; \
    vst1q_s32(level_arr + 0, level_a); vst1q_s32(age_arr + 0, age_a); vst1q_s32(pri_arr + 0, prev_ri_a); \
    { ScmLaneState *s_ = &states[ci0]; s_->st = vgetq_lane_u32(st_v_a, 0); s_->pbp = ((uint64_t)bp0 << 32) | vgetq_lane_u32(p_v_a, 0); s_->at = at0; s_->rem = rem0 - m; s_->level = level_arr[0]; s_->prev = pri_arr[0]; s_->age = (uint32_t)age_arr[0]; s_->prev_ri = pri_arr[0]; } \
    { ScmLaneState *s_ = &states[ci1]; s_->st = vgetq_lane_u32(st_v_a, 1); s_->pbp = ((uint64_t)bp1 << 32) | vgetq_lane_u32(p_v_a, 1); s_->at = at1; s_->rem = rem1 - m; s_->level = level_arr[1]; s_->prev = pri_arr[1]; s_->age = (uint32_t)age_arr[1]; s_->prev_ri = pri_arr[1]; } \
    { ScmLaneState *s_ = &states[ci2]; s_->st = vgetq_lane_u32(st_v_a, 2); s_->pbp = ((uint64_t)bp2 << 32) | vgetq_lane_u32(p_v_a, 2); s_->at = at2; s_->rem = rem2 - m; s_->level = level_arr[2]; s_->prev = pri_arr[2]; s_->age = (uint32_t)age_arr[2]; s_->prev_ri = pri_arr[2]; } \
    { ScmLaneState *s_ = &states[ci3]; s_->st = vgetq_lane_u32(st_v_a, 3); s_->pbp = ((uint64_t)bp3 << 32) | vgetq_lane_u32(p_v_a, 3); s_->at = at3; s_->rem = rem3 - m; s_->level = level_arr[3]; s_->prev = pri_arr[3]; s_->age = (uint32_t)age_arr[3]; s_->prev_ri = pri_arr[3]; } \
    return 0; \
}

#define DEFINE_G4V2(NAME, MODE, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4) \
    DEFINE_G4V2_BODY(NAME, MODE, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4)

DEFINE_G8V2(g8v2_mode0, 0, 8, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4V2(g4v2_mode0, 0, 8, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G8V2(g8v2_mode1, 1, 4, 72, 12, 4, 2, 1, -16, -6, 0, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4V2(g4v2_mode1, 1, 4, 72, 12, 4, 2, 1, -16, -6, 0, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G8V2(g8v2_mode2, 2, 4, 48, 12, 4, 2, 1, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4V2(g4v2_mode2, 2, 4, 48, 12, 4, 2, 1, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G8V2(g8v2_mode3, 3, 4, 24, 6, 2, 1, 0, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4V2(g4v2_mode3, 3, 4, 24, 6, 2, 1, 0, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G8V2(g8v2_mode4, 4, 8, 60, 10, 2, 1, 0, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4V2(g4v2_mode4, 4, 8, 60, 10, 2, 1, 0, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G8V2(g8v2_mode5, 5, 4, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4V2(g4v2_mode5, 5, 4, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)

#define LANE_LOOKUP_P(BSHIFT, CTX, SLOT, V, F, C, SYM, EB, BASE, NEG) \
    uint64_t V = load64(packed + ((uint64_t)(CTX) * (8192 >> BSHIFT) + ((SLOT) >> BSHIFT)) * 6); \
    uint32_t F = (uint32_t)(V & 0x1fff) + 1; \
    uint32_t C = (uint32_t)((V >> 13) & 0x1fff); \
    uint32_t EB = (uint32_t)((V >> 26) & 63); \
    int32_t BASE = (int32_t)((V >> 32) & 0xfff); \
    uint32_t NEG = (uint32_t)((V >> 44) & 1); \
    uint32_t SYM = 0; \
    if (__builtin_expect((SLOT) - C >= F, 0)) { \
        SYM = clut[(CTX) * 2048 + ((SLOT) >> 2)]; \
        FcV x_; x_.v = fc[(uint64_t)(CTX) * 144 + SYM]; x_.f = (uint32_t)(x_.v & 65535); x_.c = (uint32_t)((x_.v >> 16) & 65535); \
        if (slow_walk(&x_, (CTX), (SLOT), SYM, fc, nxt)) return 11; \
        uint64_t vv = x_.v; \
        F = x_.f; C = x_.c; \
        EB = (uint32_t)((vv >> 32) & 63); \
        BASE = (int32_t)((vv >> 48) & 0xffff); \
        NEG = (uint32_t)((vv >> 40) & 1); \
    }

#define DEFINE_G4P(NAME, MODE, MERGED, BSHIFT, AGB_MAX, AGB_M, LVB_M, PAB_M, PV_M, S2_M, LVB_T1, LVB_T2, LVB_T3, LVB_T4, LVB_T5, PAB_T1, PAB_T2, PAB_T3, PAB_T4) \
static int NAME(const uint8_t *restrict comp, uint64_t comp_len, \
                const uint64_t *restrict fc, const uint8_t *restrict clut, const uint8_t *restrict nxt, \
                const uint64_t *restrict merged, const uint8_t *restrict packed, \
                const ScmChunk *restrict chunks, const ScmParams *restrict params, const uint8_t *restrict cfgs, \
                uint8_t *restrict dst, uint64_t dst_len, \
                uint32_t ci0, uint32_t ci1, uint32_t ci2, uint32_t ci3, uint32_t nctx) { \
    const ScmChunk *ch0 = &chunks[ci0], *ch1 = &chunks[ci1], *ch2 = &chunks[ci2], *ch3 = &chunks[ci3]; \
    LaneCfg cf0, cf1, cf2, cf3; \
    lane_cfg(ch0, params, cfgs, &cf0); \
    lane_cfg(ch1, params, cfgs, &cf1); \
    lane_cfg(ch2, params, cfgs, &cf2); \
    lane_cfg(ch3, params, cfgs, &cf3); \
    if (ch0->out_off + 2 > dst_len || ch1->out_off + 2 > dst_len || ch2->out_off + 2 > dst_len || ch3->out_off + 2 > dst_len) return 1; \
    store16(dst + ch0->out_off, ch0->x0); \
    store16(dst + ch1->out_off, ch1->x0); \
    store16(dst + ch2->out_off, ch2->x0); \
    store16(dst + ch3->out_off, ch3->x0); \
    uint64_t n0 = cf0.n, n1 = cf1.n, n2 = cf2.n, n3 = cf3.n; \
    uint64_t m = n0; if (n1 < m) m = n1; if (n2 < m) m = n2; if (n3 < m) m = n3; \
    if (m > 1) { \
        uint32_t st0 = ch0->state, st1 = ch1->state, st2 = ch2->state, st3 = ch3->state; \
        uint64_t pbp0 = ((ch0->extra_off * 8) << 32) | (uint32_t)ch0->rans_off; \
        uint64_t pbp1 = ((ch1->extra_off * 8) << 32) | (uint32_t)ch1->rans_off; \
        uint64_t pbp2 = ((ch2->extra_off * 8) << 32) | (uint32_t)ch2->rans_off; \
        uint64_t pbp3 = ((ch3->extra_off * 8) << 32) | (uint32_t)ch3->rans_off; \
        uint64_t at0 = cf0.out_off + 2, at1 = cf1.out_off + 2, at2 = cf2.out_off + 2, at3 = cf3.out_off + 2; \
        if (comp_len < 8 || comp_len > 0x7FFFFFFFu) return 1; \
        uint64_t clen2 = comp_len - 2, clen8 = comp_len - 8; \
        const int32x4_t T_v = v4i(cf0.T, cf1.T, cf2.T, cf3.T); \
        const int32x4_t ramp_v = v4i(cf0.ramp, cf1.ramp, cf2.ramp, cf3.ramp); \
        const int32x4_t inv_ramp_v = v4i(cf0.inv_ramp, cf1.inv_ramp, cf2.inv_ramp, cf3.inv_ramp); \
        const int32x4_t ar1_v = v4i(cf0.ar1, cf1.ar1, cf2.ar1, cf3.ar1); \
        const int32x4_t rst_v = v4i(cf0.rst, cf1.rst, cf2.rst, cf3.rst); \
        const int32x4_t inv_std_v = v4i(cf0.inv_std, cf1.inv_std, cf2.inv_std, cf3.inv_std); \
        const int32x4_t mean_v = v4i(cf0.mean, cf1.mean, cf2.mean, cf3.mean); \
        const int32x4_t s2c_v = v4i(cf0.s2c, cf1.s2c, cf2.s2c, cf3.s2c); \
        const int32x4_t t_lo_v = vsubq_s32(T_v, ramp_v); \
        const int32x4_t t_hi_v = vaddq_s32(T_v, ramp_v); \
        const int32x4_t lvb_t1 = vdupq_n_s32(LVB_T1); \
        const int32x4_t lvb_t2 = vdupq_n_s32(LVB_T2); \
        const int32x4_t lvb_t3 = vdupq_n_s32(LVB_T3); \
        const int32x4_t lvb_t4 = vdupq_n_s32(LVB_T4); \
        const int32x4_t lvb_t5 = vdupq_n_s32(LVB_T5); \
        const int32x4_t pab_t1 = vdupq_n_s32(PAB_T1); \
        const int32x4_t pab_t2 = vdupq_n_s32(PAB_T2); \
        const int32x4_t pab_t3 = vdupq_n_s32(PAB_T3); \
        const int32x4_t pab_t4 = vdupq_n_s32(PAB_T4); \
        const int32x4_t agb_max_v = vdupq_n_s32(AGB_MAX); \
        const int32x4_t agb_m_v = vdupq_n_s32(AGB_M); \
        const int32x4_t lvb_m_v = vdupq_n_s32(LVB_M); \
        const int32x4_t pab_m_v = vdupq_n_s32(PAB_M); \
        const int32x4_t pv_m_v = vdupq_n_s32(PV_M); \
        const int32x4_t s2_m_v = vdupq_n_s32(S2_M); \
        const int32x4_t zero_v = vdupq_n_s32(0); \
        const int32x4_t c127_v = vdupq_n_s32(127); \
        const int32x4_t c255_v = vdupq_n_s32(255); \
        const int32x4_t c256_v = vdupq_n_s32(256); \
        const int32x4_t c63_v = vdupq_n_s32(63); \
        const int32x4_t c8_v = vdupq_n_s32(8); \
        const int32x4_t c4_v = vdupq_n_s32(4); \
        const int32x4_t c1_v = vdupq_n_s32(1); \
        int32x4_t level_v = v4i(ch0->x0 << 8, ch1->x0 << 8, ch2->x0 << 8, ch3->x0 << 8); \
        int32x4_t prev_v = zero_v; \
        int32x4_t age_v = zero_v; \
        int32x4_t agb_v = zero_v; \
        int32x4_t thr_v = c1_v; \
        int32x4_t prev_ri_v = zero_v; \
        int32x4_t ctx_base_v = vmulq_s32(s2c_v, s2_m_v); \
        int32_t k0b_tab[256]; \
        build_k0b(k0b_tab, cf0.km, cf0.k0m); \
        build_k0b(k0b_tab + 64, cf1.km, cf1.k0m); \
        build_k0b(k0b_tab + 128, cf2.km, cf2.k0m); \
        build_k0b(k0b_tab + 192, cf3.km, cf3.k0m); \
        uint64_t i = 1; \
        while (i < m) { \
            uint32_t p0 = (uint32_t)pbp0, p1 = (uint32_t)pbp1, p2 = (uint32_t)pbp2, p3 = (uint32_t)pbp3; \
            uint64_t by0 = pbp0 >> 35, by1 = pbp1 >> 35, by2 = pbp2 >> 35, by3 = pbp3 >> 35; \
            if (p0 > clen2 || p1 > clen2 || p2 > clen2 || p3 > clen2 || by0 > clen8 || by1 > clen8 || by2 > clen8 || by3 > clen8) return 16; \
            uint64_t safe = m - i; \
            uint64_t lim; \
            lim = ((clen2 - p0) >> 1) + 1; if (lim < safe) safe = lim; \
            lim = ((clen2 - p1) >> 1) + 1; if (lim < safe) safe = lim; \
            lim = ((clen2 - p2) >> 1) + 1; if (lim < safe) safe = lim; \
            lim = ((clen2 - p3) >> 1) + 1; if (lim < safe) safe = lim; \
            lim = ((clen8 - by0) >> 3) + 1; if (lim < safe) safe = lim; \
            lim = ((clen8 - by1) >> 3) + 1; if (lim < safe) safe = lim; \
            lim = ((clen8 - by2) >> 3) + 1; if (lim < safe) safe = lim; \
            lim = ((clen8 - by3) >> 3) + 1; if (lim < safe) safe = lim; \
            uint64_t i_end = i + safe; \
            while (i < i_end) { \
                int32x4_t d_v = vsubq_s32(vshrq_n_s32(level_v, 8), mean_v); \
                int32x4_t dn = vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(d_v), vget_low_s32(inv_std_v)), 16), \
                                            vshrn_n_s64(vmull_s32(vget_high_s32(d_v), vget_high_s32(inv_std_v)), 16)); \
                int32x4_t lvb5 = zero_v; \
                if (LVB_T1 != 2147483647) lvb5 = vsubq_s32(lvb5, vcmp_ge(dn, lvb_t1)); \
                if (LVB_T2 != 2147483647) lvb5 = vsubq_s32(lvb5, vcmp_ge(dn, lvb_t2)); \
                if (LVB_T3 != 2147483647) lvb5 = vsubq_s32(lvb5, vcmp_ge(dn, lvb_t3)); \
                if (LVB_T4 != 2147483647) lvb5 = vsubq_s32(lvb5, vcmp_ge(dn, lvb_t4)); \
                if (LVB_T5 != 2147483647) lvb5 = vsubq_s32(lvb5, vcmp_ge(dn, lvb_t5)); \
                int32x4_t ctx_v = vmlaq_s32(ctx_base_v, lvb5, lvb_m_v); \
                int32_t ctx0 = vgetq_lane_s32(ctx_v, 0); \
                int32_t ctx1 = vgetq_lane_s32(ctx_v, 1); \
                int32_t ctx2 = vgetq_lane_s32(ctx_v, 2); \
                int32_t ctx3 = vgetq_lane_s32(ctx_v, 3); \
                uint32_t slot0 = st0 & 8191; \
                LANE_LOOKUP_P(BSHIFT, ctx0, slot0, v0, f0, c0, sym0, eb0, base0, neg0) \
                uint32_t stv0 = f0 * (st0 >> 13) + slot0 - c0; \
                uint32_t b0_0 = comp[(uint32_t)pbp0], b1_0 = comp[(uint32_t)pbp0 + 1]; \
                uint32_t st1_0 = (stv0 << 8) | b0_0; \
                uint32_t st2_0 = (st1_0 << 8) | b1_0; \
                uint32_t st12_0 = stv0 < 32768u ? st2_0 : st1_0; \
                st0 = stv0 < 8388608u ? st12_0 : stv0; \
                uint64_t w0 = load64(comp + (pbp0 >> 35)); \
                uint32_t ev0 = (uint32_t)((w0 >> ((pbp0 >> 32) & 7)) & ((1ULL << eb0) - 1)); \
                pbp0 += (uint64_t)((stv0 < 8388608u) + (stv0 < 32768u)) + ((uint64_t)eb0 << 32); \
                int32_t ris0 = base0 + (int32_t)ev0; \
                int32_t ri0_0 = neg0 ? -ris0 : ris0; \
                uint32_t slot1 = st1 & 8191; \
                LANE_LOOKUP_P(BSHIFT, ctx1, slot1, v1, f1, c1, sym1, eb1, base1, neg1) \
                uint32_t stv1 = f1 * (st1 >> 13) + slot1 - c1; \
                uint32_t b0_1 = comp[(uint32_t)pbp1], b1_1 = comp[(uint32_t)pbp1 + 1]; \
                uint32_t st1_1 = (stv1 << 8) | b0_1; \
                uint32_t st2_1 = (st1_1 << 8) | b1_1; \
                uint32_t st12_1 = stv1 < 32768u ? st2_1 : st1_1; \
                st1 = stv1 < 8388608u ? st12_1 : stv1; \
                uint64_t w1 = load64(comp + (pbp1 >> 35)); \
                uint32_t ev1 = (uint32_t)((w1 >> ((pbp1 >> 32) & 7)) & ((1ULL << eb1) - 1)); \
                pbp1 += (uint64_t)((stv1 < 8388608u) + (stv1 < 32768u)) + ((uint64_t)eb1 << 32); \
                int32_t ris1 = base1 + (int32_t)ev1; \
                int32_t ri0_1 = neg1 ? -ris1 : ris1; \
                uint32_t slot2 = st2 & 8191; \
                LANE_LOOKUP_P(BSHIFT, ctx2, slot2, v2, f2, c2, sym2, eb2, base2, neg2) \
                uint32_t stv2 = f2 * (st2 >> 13) + slot2 - c2; \
                uint32_t b0_2 = comp[(uint32_t)pbp2], b1_2 = comp[(uint32_t)pbp2 + 1]; \
                uint32_t st1_2 = (stv2 << 8) | b0_2; \
                uint32_t st2_2 = (st1_2 << 8) | b1_2; \
                uint32_t st12_2 = stv2 < 32768u ? st2_2 : st1_2; \
                st2 = stv2 < 8388608u ? st12_2 : stv2; \
                uint64_t w2 = load64(comp + (pbp2 >> 35)); \
                uint32_t ev2 = (uint32_t)((w2 >> ((pbp2 >> 32) & 7)) & ((1ULL << eb2) - 1)); \
                pbp2 += (uint64_t)((stv2 < 8388608u) + (stv2 < 32768u)) + ((uint64_t)eb2 << 32); \
                int32_t ris2 = base2 + (int32_t)ev2; \
                int32_t ri0_2 = neg2 ? -ris2 : ris2; \
                uint32_t slot3 = st3 & 8191; \
                LANE_LOOKUP_P(BSHIFT, ctx3, slot3, v3, f3, c3, sym3, eb3, base3, neg3) \
                uint32_t stv3 = f3 * (st3 >> 13) + slot3 - c3; \
                uint32_t b0_3 = comp[(uint32_t)pbp3], b1_3 = comp[(uint32_t)pbp3 + 1]; \
                uint32_t st1_3 = (stv3 << 8) | b0_3; \
                uint32_t st2_3 = (st1_3 << 8) | b1_3; \
                uint32_t st12_3 = stv3 < 32768u ? st2_3 : st1_3; \
                st3 = stv3 < 8388608u ? st12_3 : stv3; \
                uint64_t w3 = load64(comp + (pbp3 >> 35)); \
                uint32_t ev3 = (uint32_t)((w3 >> ((pbp3 >> 32) & 7)) & ((1ULL << eb3) - 1)); \
                pbp3 += (uint64_t)((stv3 < 8388608u) + (stv3 < 32768u)) + ((uint64_t)eb3 << 32); \
                int32_t ris3 = base3 + (int32_t)ev3; \
                int32_t ri0_3 = neg3 ? -ris3 : ris3; \
                int32x4_t ri0_v = vsetq_lane_s32(ri0_0, vsetq_lane_s32(ri0_1, vsetq_lane_s32(ri0_2, vsetq_lane_s32(ri0_3, zero_v, 3), 2), 1), 0); \
                int32x4_t ri_v = vaddq_s32(ri0_v, vshrq_n_s32(vmulq_s32(prev_ri_v, ar1_v), 8)); \
                int32x4_t round_v = vshrq_n_s32(vaddq_s32(level_v, c127_v), 8); \
                int32x4_t x_v = vaddq_s32(round_v, ri_v); \
                store16(dst + at0, vgetq_lane_s32(x_v, 0)); \
                store16(dst + at1, vgetq_lane_s32(x_v, 1)); \
                store16(dst + at2, vgetq_lane_s32(x_v, 2)); \
                store16(dst + at3, vgetq_lane_s32(x_v, 3)); \
                at0 += 2; at1 += 2; at2 += 2; at3 += 2; \
                int32x4_t a_v = vabsq_s32(ri_v); \
                int32x4_t w0_v = vshrq_n_s32(vmulq_s32(vsubq_s32(a_v, t_lo_v), inv_ramp_v), 8); \
                int32x4_t w_v = vbslq_s32(vreinterpretq_u32_s32(vcgeq_s32(a_v, t_hi_v)), c256_v, vmaxq_s32(w0_v, zero_v)); \
                int32x4_t agc = vminq_s32(age_v, c63_v); \
                int32x4_t k0b_v = v4i(k0b_tab[vgetq_lane_s32(agc, 0) & 63], k0b_tab[64 + (vgetq_lane_s32(agc, 1) & 63)], k0b_tab[128 + (vgetq_lane_s32(agc, 2) & 63)], k0b_tab[192 + (vgetq_lane_s32(agc, 3) & 63)]); \
                int32x4_t lvl_u = vaddq_s32(level_v, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(ri_v), vget_low_s32(k0b_v)), 8), vshrn_n_s64(vmull_high_s32(ri_v, k0b_v), 8))); \
                int32x4_t diff = vsubq_s32(vshlq_n_s32(x_v, 8), lvl_u); \
                int32x4_t level_new = vaddq_s32(lvl_u, vcombine_s32(vshrn_n_s64(vmull_s32(vget_low_s32(w_v), vget_low_s32(diff)), 8), vshrn_n_s64(vmull_high_s32(w_v, diff), 8))); \
                uint32x4_t reset = vcgtq_s32(w_v, rst_v); \
                int32x4_t age_new = vbslq_s32(reset, zero_v, vaddq_s32(age_v, c1_v)); \
                uint32x4_t hit = vcgeq_s32(age_new, thr_v); \
                int32x4_t agb_inc = vminq_s32(vbslq_s32(hit, vaddq_s32(agb_v, c1_v), agb_v), c8_v); \
                int32x4_t thr_next = vbslq_s32(vcltq_s32(thr_v, c4_v), vaddq_s32(thr_v, c1_v), vshlq_n_s32(thr_v, 1)); \
                int32x4_t thr_upd = vbslq_s32(hit, thr_next, thr_v); \
                agb_v = vbslq_s32(reset, zero_v, agb_inc); \
                thr_v = vbslq_s32(reset, c1_v, thr_upd); \
                age_v = age_new; \
                prev_v = ri_v; \
                prev_ri_v = ri_v; \
                level_v = level_new; \
                int32x4_t agb_c = vminq_s32(agb_v, agb_max_v); \
                int32x4_t ap_v = vabsq_s32(ri_v); \
                int32x4_t pab_v = vsubq_s32(zero_v, vcmp_ge(ap_v, pab_t1)); \
                pab_v = vsubq_s32(pab_v, vcmp_ge(ap_v, pab_t2)); \
                if (PAB_T3 != 2147483647) pab_v = vsubq_s32(pab_v, vcmp_ge(ap_v, pab_t3)); \
                if (PAB_T4 != 2147483647) pab_v = vsubq_s32(pab_v, vcmp_ge(ap_v, pab_t4)); \
                int32x4_t pv_v = vsubq_s32(zero_v, vcgtq_s32(zero_v, ri_v)); \
                ctx_base_v = vaddq_s32(vaddq_s32(vmulq_s32(agb_c, agb_m_v), vmulq_s32(pab_v, pab_m_v)), vaddq_s32(vmulq_s32(pv_v, pv_m_v), vmulq_s32(s2c_v, s2_m_v))); \
                i++; \
            } \
        } \
        uint32_t p0 = (uint32_t)pbp0, p1 = (uint32_t)pbp1, p2 = (uint32_t)pbp2, p3 = (uint32_t)pbp3; \
        uint64_t bp0 = pbp0 >> 32, bp1 = pbp1 >> 32, bp2 = pbp2 >> 32, bp3 = pbp3 >> 32; \
        if (p0 > cf0.rans_end + 2 || bp0 > cf0.eend * 8 || p1 > cf1.rans_end + 2 || bp1 > cf1.eend * 8 || p2 > cf2.rans_end + 2 || bp2 > cf2.eend * 8 || p3 > cf3.rans_end + 2 || bp3 > cf3.eend * 8) return 17; \
        int32_t level_arr[4], prev_arr[4], age_arr[4], pri_arr[4]; \
        vst1q_s32(level_arr, level_v); vst1q_s32(prev_arr, prev_v); vst1q_s32(age_arr, age_v); vst1q_s32(pri_arr, prev_ri_v); \
        if (n0 > m) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf0, MODE, st0, p0, bp0, level_arr[0], prev_arr[0], (uint32_t)age_arr[0], pri_arr[0], m, dst, dst_len)) return 1; } \
        if (n1 > m) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf1, MODE, st1, p1, bp1, level_arr[1], prev_arr[1], (uint32_t)age_arr[1], pri_arr[1], m, dst, dst_len)) return 1; } \
        if (n2 > m) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf2, MODE, st2, p2, bp2, level_arr[2], prev_arr[2], (uint32_t)age_arr[2], pri_arr[2], m, dst, dst_len)) return 1; } \
        if (n3 > m) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf3, MODE, st3, p3, bp3, level_arr[3], prev_arr[3], (uint32_t)age_arr[3], pri_arr[3], m, dst, dst_len)) return 1; } \
    } else { \
        if (n0 > 1) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf0, MODE, ch0->state, ch0->rans_off, ch0->extra_off * 8, ch0->x0 << 8, 0, 0, 0, 1, dst, dst_len)) return 1; } \
        if (n1 > 1) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf1, MODE, ch1->state, ch1->rans_off, ch1->extra_off * 8, ch1->x0 << 8, 0, 0, 0, 1, dst, dst_len)) return 1; } \
        if (n2 > 1) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf2, MODE, ch2->state, ch2->rans_off, ch2->extra_off * 8, ch2->x0 << 8, 0, 0, 0, 1, dst, dst_len)) return 1; } \
        if (n3 > 1) { if (scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf3, MODE, ch3->state, ch3->rans_off, ch3->extra_off * 8, ch3->x0 << 8, 0, 0, 0, 1, dst, dst_len)) return 1; } \
    } \
    return 0; \
}

DEFINE_G4(g4m_mode0, 0, 1, 3, 8, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4P(g4p_mode0, 0, 1, 3, 8, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4P(g4p16_mode0, 0, 1, 4, 8, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4(g4m16_mode0, 0, 1, 4, 8, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4(g4m32_mode0, 0, 1, 5, 8, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4(g4m_mode1, 1, 1, 3, 4, 72, 12, 4, 2, 1, -16, -6, 0, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4P(g4p_mode1, 1, 1, 3, 4, 72, 12, 4, 2, 1, -16, -6, 0, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4P(g4p16_mode1, 1, 1, 4, 4, 72, 12, 4, 2, 1, -16, -6, 0, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4(g4m16_mode1, 1, 1, 4, 4, 72, 12, 4, 2, 1, -16, -6, 0, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4(g4m32_mode1, 1, 1, 5, 4, 72, 12, 4, 2, 1, -16, -6, 0, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4(g4m_mode2, 2, 1, 3, 4, 48, 12, 4, 2, 1, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4P(g4p_mode2, 2, 1, 3, 4, 48, 12, 4, 2, 1, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4P(g4p16_mode2, 2, 1, 4, 4, 48, 12, 4, 2, 1, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4(g4m16_mode2, 2, 1, 4, 4, 48, 12, 4, 2, 1, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4(g4m32_mode2, 2, 1, 5, 4, 48, 12, 4, 2, 1, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4(g4m_mode3, 3, 1, 3, 4, 24, 6, 2, 1, 0, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4P(g4p_mode3, 3, 1, 3, 4, 24, 6, 2, 1, 0, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4P(g4p16_mode3, 3, 1, 4, 4, 24, 6, 2, 1, 0, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4(g4m16_mode3, 3, 1, 4, 4, 24, 6, 2, 1, 0, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4(g4m32_mode3, 3, 1, 5, 4, 24, 6, 2, 1, 0, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4(g4m_mode4, 4, 1, 3, 8, 60, 10, 2, 1, 0, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4P(g4p_mode4, 4, 1, 3, 8, 60, 10, 2, 1, 0, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4P(g4p16_mode4, 4, 1, 4, 8, 60, 10, 2, 1, 0, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4(g4m16_mode4, 4, 1, 4, 8, 60, 10, 2, 1, 0, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4(g4m32_mode4, 4, 1, 5, 8, 60, 10, 2, 1, 0, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4(g4m_mode5, 5, 1, 3, 4, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4P(g4p_mode5, 5, 1, 3, 4, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4P(g4p16_mode5, 5, 1, 4, 4, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4(g4m16_mode5, 5, 1, 4, 4, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4(g4m32_mode5, 5, 1, 5, 4, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4(g4c_mode0, 0, 0, 3, 8, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4(g4c_mode1, 1, 0, 3, 4, 72, 12, 4, 2, 1, -16, -6, 0, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4(g4c_mode2, 2, 0, 3, 4, 48, 12, 4, 2, 1, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4(g4c_mode3, 3, 0, 3, 4, 24, 6, 2, 1, 0, 2147483647, -6, 2147483647, 6, 16, 8, 24, 2147483647, 2147483647)
DEFINE_G4(g4c_mode4, 4, 0, 3, 8, 60, 10, 2, 1, 0, -16, -6, 0, 6, 16, 6, 12, 24, 48)
DEFINE_G4(g4c_mode5, 5, 0, 3, 4, 120, 20, 4, 2, 1, -16, -6, 0, 6, 16, 6, 12, 24, 48)

int scm3_decode_group4_c(const uint8_t *comp, size_t comp_len,
                         const uint64_t *fc, size_t fc_len, const uint8_t *clut, size_t clut_len, const uint8_t *nxt, size_t nxt_len,
                         const uint64_t *merged, size_t merged_len,
                         const uint8_t *packed, size_t packed_len,
                         const ScmChunk *chunks, size_t n_chunks, const ScmParams *params, size_t n_params, const uint8_t *cfgs, size_t n_cfgs,
                         uint8_t *dst, size_t dst_len,
                         uint32_t ctx_mode, uint32_t ci0, uint32_t ci1, uint32_t ci2, uint32_t ci3, uint32_t nctx, uint32_t merged_shift, uint32_t packed_shift) {
    (void)fc_len; (void)clut_len; (void)nxt_len; (void)merged_len; (void)packed_len; (void)n_chunks; (void)n_params; (void)n_cfgs;
    int rc = 0;
    if (packed_shift != 0) {
        if (packed_shift == 4) {
            switch (ctx_mode) {
                case 0: rc = g4p16_mode0(comp, comp_len, fc, clut, nxt, merged, packed, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                case 1: rc = g4p16_mode1(comp, comp_len, fc, clut, nxt, merged, packed, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                case 2: rc = g4p16_mode2(comp, comp_len, fc, clut, nxt, merged, packed, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                case 3: rc = g4p16_mode3(comp, comp_len, fc, clut, nxt, merged, packed, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                case 4: rc = g4p16_mode4(comp, comp_len, fc, clut, nxt, merged, packed, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                default: rc = g4p16_mode5(comp, comp_len, fc, clut, nxt, merged, packed, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
            }
        } else {
            switch (ctx_mode) {
                case 0: rc = g4p_mode0(comp, comp_len, fc, clut, nxt, merged, packed, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                case 1: rc = g4p_mode1(comp, comp_len, fc, clut, nxt, merged, packed, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                case 2: rc = g4p_mode2(comp, comp_len, fc, clut, nxt, merged, packed, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                case 3: rc = g4p_mode3(comp, comp_len, fc, clut, nxt, merged, packed, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                case 4: rc = g4p_mode4(comp, comp_len, fc, clut, nxt, merged, packed, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                default: rc = g4p_mode5(comp, comp_len, fc, clut, nxt, merged, packed, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
            }
        }
    } else if (merged_len != 0) {
        if (merged_shift == 4) {
            switch (ctx_mode) {
                case 0: rc = g4m16_mode0(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                case 1: rc = g4m16_mode1(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                case 2: rc = g4m16_mode2(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                case 3: rc = g4m16_mode3(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                case 4: rc = g4m16_mode4(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                default: rc = g4m16_mode5(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
            }
        } else if (merged_shift == 5) {
            switch (ctx_mode) {
                case 0: rc = g4m32_mode0(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                case 1: rc = g4m32_mode1(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                case 2: rc = g4m32_mode2(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                case 3: rc = g4m32_mode3(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                case 4: rc = g4m32_mode4(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                default: rc = g4m32_mode5(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
            }
        } else {
            switch (ctx_mode) {
                case 0: rc = g4m_mode0(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                case 1: rc = g4m_mode1(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                case 2: rc = g4m_mode2(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                case 3: rc = g4m_mode3(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                case 4: rc = g4m_mode4(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
                default: rc = g4m_mode5(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
            }
        }
    } else {
        switch (ctx_mode) {
            case 0: rc = g4c_mode0(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
            case 1: rc = g4c_mode1(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
            case 2: rc = g4c_mode2(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
            case 3: rc = g4c_mode3(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
            case 4: rc = g4c_mode4(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
            default: rc = g4c_mode5(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx); break;
        }
    }
    return rc;
}

int scm3_decode_group8_c(const uint8_t *comp, size_t comp_len,
                         const uint64_t *fc, size_t fc_len, const uint8_t *clut, size_t clut_len, const uint8_t *nxt, size_t nxt_len,
                         const ScmChunk *chunks, size_t n_chunks, const ScmParams *params, size_t n_params, const uint8_t *cfgs, size_t n_cfgs,
                         uint8_t *dst, size_t dst_len,
                         uint32_t ctx_mode, uint32_t ci0, uint32_t ci1, uint32_t ci2, uint32_t ci3,
                         uint32_t ci4, uint32_t ci5, uint32_t ci6, uint32_t ci7, uint32_t nctx) {
    (void)fc_len; (void)clut_len; (void)nxt_len; (void)n_chunks; (void)n_params; (void)n_cfgs;
    switch (ctx_mode) {
        case 0: return g8c_mode0(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx);
        case 1: return g8c_mode1(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx);
        case 2: return g8c_mode2(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx);
        case 3: return g8c_mode3(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx);
        case 4: return g8c_mode4(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx);
        default: return g8c_mode5(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx);
    }
}

int scm3_decode_group8_state_c(const uint8_t *comp, size_t comp_len,
                         const uint64_t *fc, size_t fc_len, const uint8_t *clut, size_t clut_len, const uint8_t *nxt, size_t nxt_len,
                         const ScmChunk *chunks, size_t n_chunks, const ScmParams *params, size_t n_params, const uint8_t *cfgs, size_t n_cfgs,
                         uint8_t *dst, size_t dst_len,
                         uint32_t ctx_mode, uint32_t ci0, uint32_t ci1, uint32_t ci2, uint32_t ci3,
                         uint32_t ci4, uint32_t ci5, uint32_t ci6, uint32_t ci7, uint32_t nctx,
                         ScmLaneState *states, size_t states_len) {
    (void)fc_len; (void)clut_len; (void)nxt_len; (void)n_chunks; (void)n_params; (void)n_cfgs; (void)states_len;
    switch (ctx_mode) {
        case 0: return g8s_mode0(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
        case 1: return g8s_mode1(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
        case 2: return g8s_mode2(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
        case 3: return g8s_mode3(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
        case 4: return g8s_mode4(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
        default: return g8s_mode5(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
    }
}

int scm3_decode_group4_state_c(const uint8_t *comp, size_t comp_len,
                         const uint64_t *fc, size_t fc_len, const uint8_t *clut, size_t clut_len, const uint8_t *nxt, size_t nxt_len,
                         const ScmChunk *chunks, size_t n_chunks, const ScmParams *params, size_t n_params, const uint8_t *cfgs, size_t n_cfgs,
                         uint8_t *dst, size_t dst_len,
                         uint32_t ctx_mode, uint32_t ci0, uint32_t ci1, uint32_t ci2, uint32_t ci3, uint32_t nctx,
                         ScmLaneState *states, size_t states_len) {
    (void)fc_len; (void)clut_len; (void)nxt_len; (void)n_chunks; (void)n_params; (void)n_cfgs; (void)states_len;
    switch (ctx_mode) {
        case 0: return g4s_mode0(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
        case 1: return g4s_mode1(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
        case 2: return g4s_mode2(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
        case 3: return g4s_mode3(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
        case 4: return g4s_mode4(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
        default: return g4s_mode5(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
    }
}

int scm3_decode_group8_state_m_c(const uint8_t *comp, size_t comp_len,
                         const uint64_t *fc, size_t fc_len, const uint8_t *clut, size_t clut_len, const uint8_t *nxt, size_t nxt_len,
                         const uint64_t *merged, size_t merged_len,
                         const ScmChunk *chunks, size_t n_chunks, const ScmParams *params, size_t n_params, const uint8_t *cfgs, size_t n_cfgs,
                         uint8_t *dst, size_t dst_len,
                         uint32_t ctx_mode, uint32_t ci0, uint32_t ci1, uint32_t ci2, uint32_t ci3,
                         uint32_t ci4, uint32_t ci5, uint32_t ci6, uint32_t ci7, uint32_t nctx, uint32_t bshift,
                         ScmLaneState *states, size_t states_len) {
    (void)fc_len; (void)clut_len; (void)nxt_len; (void)merged_len; (void)n_chunks; (void)n_params; (void)n_cfgs; (void)states_len;
    if (bshift == 2) {
        switch (ctx_mode) {
            case 0: return g8sm4_mode0(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
            case 1: return g8sm4_mode1(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
            case 2: return g8sm4_mode2(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
            case 3: return g8sm4_mode3(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
            case 4: return g8sm4_mode4(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
            default: return g8sm4_mode5(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
        }
    } else if (bshift == 4) {
        switch (ctx_mode) {
            case 0: return g8sm16_mode0(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
            case 1: return g8sm16_mode1(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
            case 2: return g8sm16_mode2(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
            case 3: return g8sm16_mode3(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
            case 4: return g8sm16_mode4(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
            default: return g8sm16_mode5(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
        }
    } else {
        switch (ctx_mode) {
            case 0: return g8sm8_mode0(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
            case 1: return g8sm8_mode1(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
            case 2: return g8sm8_mode2(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
            case 3: return g8sm8_mode3(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
            case 4: return g8sm8_mode4(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
            default: return g8sm8_mode5(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
        }
    }
}

int scm3_decode_group4_state_m_c(const uint8_t *comp, size_t comp_len,
                         const uint64_t *fc, size_t fc_len, const uint8_t *clut, size_t clut_len, const uint8_t *nxt, size_t nxt_len,
                         const uint64_t *merged, size_t merged_len,
                         const ScmChunk *chunks, size_t n_chunks, const ScmParams *params, size_t n_params, const uint8_t *cfgs, size_t n_cfgs,
                         uint8_t *dst, size_t dst_len,
                         uint32_t ctx_mode, uint32_t ci0, uint32_t ci1, uint32_t ci2, uint32_t ci3, uint32_t nctx, uint32_t bshift,
                         ScmLaneState *states, size_t states_len) {
    (void)fc_len; (void)clut_len; (void)nxt_len; (void)merged_len; (void)n_chunks; (void)n_params; (void)n_cfgs; (void)states_len;
    if (bshift == 2) {
        switch (ctx_mode) {
            case 0: return g4sm4_mode0(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
            case 1: return g4sm4_mode1(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
            case 2: return g4sm4_mode2(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
            case 3: return g4sm4_mode3(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
            case 4: return g4sm4_mode4(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
            default: return g4sm4_mode5(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
        }
    } else if (bshift == 4) {
        switch (ctx_mode) {
            case 0: return g4sm16_mode0(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
            case 1: return g4sm16_mode1(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
            case 2: return g4sm16_mode2(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
            case 3: return g4sm16_mode3(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
            case 4: return g4sm16_mode4(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
            default: return g4sm16_mode5(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
        }
    } else {
        switch (ctx_mode) {
            case 0: return g4sm8_mode0(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
            case 1: return g4sm8_mode1(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
            case 2: return g4sm8_mode2(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
            case 3: return g4sm8_mode3(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
            case 4: return g4sm8_mode4(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
            default: return g4sm8_mode5(comp, comp_len, fc, clut, nxt, merged, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
        }
    }
}

int scm3_decode_group8_state_v_c(const uint8_t *comp, size_t comp_len,
                         const uint64_t *fc, size_t fc_len, const uint8_t *clut, size_t clut_len, const uint8_t *nxt, size_t nxt_len,
                         const ScmChunk *chunks, size_t n_chunks, const ScmParams *params, size_t n_params, const uint8_t *cfgs, size_t n_cfgs,
                         uint8_t *dst, size_t dst_len,
                         uint32_t ctx_mode, uint32_t ci0, uint32_t ci1, uint32_t ci2, uint32_t ci3,
                         uint32_t ci4, uint32_t ci5, uint32_t ci6, uint32_t ci7, uint32_t nctx,
                         ScmLaneState *states, size_t states_len) {
    (void)fc_len; (void)clut_len; (void)nxt_len; (void)n_chunks; (void)n_params; (void)n_cfgs; (void)states_len;
    switch (ctx_mode) {
        case 0: return g8v_mode0(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
        case 1: return g8v_mode1(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
        case 2: return g8v_mode2(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
        case 3: return g8v_mode3(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
        case 4: return g8v_mode4(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
        default: return g8v_mode5(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
    }
}

int scm3_decode_group4_state_v_c(const uint8_t *comp, size_t comp_len,
                         const uint64_t *fc, size_t fc_len, const uint8_t *clut, size_t clut_len, const uint8_t *nxt, size_t nxt_len,
                         const ScmChunk *chunks, size_t n_chunks, const ScmParams *params, size_t n_params, const uint8_t *cfgs, size_t n_cfgs,
                         uint8_t *dst, size_t dst_len,
                         uint32_t ctx_mode, uint32_t ci0, uint32_t ci1, uint32_t ci2, uint32_t ci3, uint32_t nctx,
                         ScmLaneState *states, size_t states_len) {
    (void)fc_len; (void)clut_len; (void)nxt_len; (void)n_chunks; (void)n_params; (void)n_cfgs; (void)states_len;
    switch (ctx_mode) {
        case 0: return g4v_mode0(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
        case 1: return g4v_mode1(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
        case 2: return g4v_mode2(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
        case 3: return g4v_mode3(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
        case 4: return g4v_mode4(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
        default: return g4v_mode5(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
    }
}

int scm3_decode_group8_state_v2_c(const uint8_t *comp, size_t comp_len,
                         const uint64_t *fc, size_t fc_len, const uint8_t *clut, size_t clut_len, const uint8_t *nxt, size_t nxt_len,
                         const ScmChunk *chunks, size_t n_chunks, const ScmParams *params, size_t n_params, const uint8_t *cfgs, size_t n_cfgs,
                         uint8_t *dst, size_t dst_len,
                         uint32_t ctx_mode, uint32_t ci0, uint32_t ci1, uint32_t ci2, uint32_t ci3,
                         uint32_t ci4, uint32_t ci5, uint32_t ci6, uint32_t ci7, uint32_t nctx,
                         ScmLaneState *states, size_t states_len) {
    (void)fc_len; (void)clut_len; (void)nxt_len; (void)n_chunks; (void)n_params; (void)n_cfgs; (void)states_len;
    switch (ctx_mode) {
        case 0: return g8v2_mode0(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
        case 1: return g8v2_mode1(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
        case 2: return g8v2_mode2(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
        case 3: return g8v2_mode3(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
        case 4: return g8v2_mode4(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
        default: return g8v2_mode5(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, ci4, ci5, ci6, ci7, nctx, states);
    }
}

int scm3_decode_group4_state_v2_c(const uint8_t *comp, size_t comp_len,
                         const uint64_t *fc, size_t fc_len, const uint8_t *clut, size_t clut_len, const uint8_t *nxt, size_t nxt_len,
                         const ScmChunk *chunks, size_t n_chunks, const ScmParams *params, size_t n_params, const uint8_t *cfgs, size_t n_cfgs,
                         uint8_t *dst, size_t dst_len,
                         uint32_t ctx_mode, uint32_t ci0, uint32_t ci1, uint32_t ci2, uint32_t ci3, uint32_t nctx,
                         ScmLaneState *states, size_t states_len) {
    (void)fc_len; (void)clut_len; (void)nxt_len; (void)n_chunks; (void)n_params; (void)n_cfgs; (void)states_len;
    switch (ctx_mode) {
        case 0: return g4v2_mode0(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
        case 1: return g4v2_mode1(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
        case 2: return g4v2_mode2(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
        case 3: return g4v2_mode3(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
        case 4: return g4v2_mode4(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
        default: return g4v2_mode5(comp, comp_len, fc, clut, nxt, chunks, params, cfgs, dst, dst_len, ci0, ci1, ci2, ci3, nctx, states);
    }
}

// Single chunk decode (scalar range for the whole chunk).
int scm3_decode_chunk_c(const uint8_t *comp, size_t comp_len,
                        const uint64_t *fc, size_t fc_len, const uint8_t *clut, size_t clut_len, const uint8_t *nxt, size_t nxt_len,
                        const ScmChunk *chunks, size_t n_chunks, const ScmParams *params, size_t n_params, const uint8_t *cfgs, size_t n_cfgs,
                        uint8_t *dst, size_t dst_len,
                        uint32_t ctx_mode, uint32_t ci) {
    (void)fc_len; (void)clut_len; (void)nxt_len; (void)n_chunks; (void)n_params; (void)n_cfgs;
    const ScmChunk *ch = &chunks[ci];
    LaneCfg cf;
    lane_cfg(ch, params, cfgs, &cf);
    if (ch->out_off + 2 > dst_len) return 1;
    store16(dst + ch->out_off, ch->x0);
    if (ch->n <= 1) return 0;
    return scm3_scalar_range(comp, comp_len, fc, clut, nxt, &cf, ctx_mode, ch->state, ch->rans_off, ch->extra_off * 8, ch->x0 << 8, 0, 0, 0, 1, dst, dst_len);
}
