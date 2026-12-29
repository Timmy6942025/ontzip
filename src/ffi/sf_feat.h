#ifndef FRONTIER_FEAT_H
#define FRONTIER_FEAT_H
#include "sf_pred.h"
#ifdef __ARM_NEON
#include <arm_neon.h>
#endif

#ifndef NF
#define NF 128
#endif
static inline float clipf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

typedef struct {
    int32_t r1h,r2h,r3h,r4h,r5h,r6h,r7h,r8h;
    int32_t r9h,r10h,r11h,r12h;
    int32_t x1h,x2h,x3h,x4h,x5h,x6h,x7h,x8h;
    int32_t x9h,x10h,x11h,x12h;
    int32_t last_age, prev_age, since100, big48_64;
    int32_t vq,vf,vs;
    int32_t since, runlen, lastsign;
    int64_t ema_fast, ema_slow;
    int32_t sumabs8, sumabs32, cnt32, big16, big48, sumsign8, max16;
    int32_t absbuf[16]; int abi;
    uint8_t prev_sym; int prev_eb;
    uint8_t prev2_sym, prev3_sym, prev4_sym; int prev2_eb, prev3_eb;
    int32_t sring[8]; int sp;
    int32_t absbuf64[64]; int abi64; int32_t sumabs64, big64;
    int32_t rbuf64[64]; int rbi64; int32_t rsum64;
    int32_t rbuf16[16]; int rbi16; int32_t rsum16;
    int32_t quiet_run;
    int32_t xring[16]; int xri; int32_t x16h;
} FState;

static inline void fstate_init(FState *st, int32_t x0) {
    memset(st, 0, sizeof(*st));
    st->x1h = st->x2h = st->x3h = st->x4h = st->x5h = st->x6h = st->x7h = st->x8h = x0;
    st->x9h = st->x10h = st->x11h = st->x12h = x0;
    st->since100 = 1000;
    st->since = 1000;
    st->ema_fast = (int64_t)x0 << 8;
    st->ema_slow = (int64_t)x0 << 8;
    for (int j = 0; j < 16; j++) st->xring[j] = x0;
    st->x16h = x0;
}

static inline void feat_compute(FState *st, const Pred *p, int cfg, ReadSigma rsv, uint32_t i, uint32_t pos, uint32_t n, float *f, uint32_t nf, int32_t pr) {
    int k = 0;
    int32_t lvl_i = p->level >> 8;
    double lvl = (double)lvl_i;
    double dn = ((lvl - p->mean) * 16.0 * p->inv_std) * (1.0 / 1048576.0);
    f[k++] = clipf((float)((lvl - p->mean) * (1.0 / 64.0)), -8, 8);
    f[k++] = clipf((float)p->prev * (1.0f / 64.0f), -8, 8);
    f[k++] = (p->age < 65536) ? g_log2_age[p->age] : (float)(log2(p->age + 1.0) / 6.0);
    f[k++] = clipf((float)p->prev_ri * (1.0f / 64.0f), -8, 8);
    f[k++] = (float)p->T * (1.0f / 64.0f);
    f[k++] = (float)p->ramp * (1.0f / 32.0f);
    f[k++] = (float)p->km * (1.0f / 256.0f);
    f[k++] = (float)p->inv_std * (1.0f / 16384.0f);
    f[k++] = (float)p->sq * (1.0f / 64.0f);
    f[k++] = (float)rsv.stdq * (1.0f / 128.0f);
    f[k++] = (float)p->mean * (1.0f / 512.0f);
    f[k++] = (float)cfg * (1.0f / 16.0f);
    f[k++] = (float)p->ar1 * (1.0f / 32.0f);
    f[k++] = clipf((float)(dn * (1.0 / 32.0)), -2, 2);
    f[k++] = (p->age == 0) ? 1.0f : 0.0f;
    f[k++] = clipf((float)st->r1h * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)st->r2h * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)st->r3h * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)st->r4h * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)st->r5h * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)st->r6h * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)st->r7h * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)st->r8h * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)(st->x1h - pr) * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)(st->x2h - pr) * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)(st->x3h - pr) * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)(st->x4h - pr) * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)(st->x5h - pr) * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)(st->x6h - pr) * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)(st->x7h - pr) * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)(st->x8h - pr) * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)st->vq * (1.0f / 64.0f), 0, 8);
    f[k++] = clipf((float)st->vf * (1.0f / 64.0f), 0, 8);
    f[k++] = clipf((float)st->vs * (1.0f / 64.0f), 0, 8);
    f[k++] = clipf((float)st->vq / (float)(p->sq + 1), 0, 4);
    f[k++] = clipf((float)st->vf / (float)(p->sq + 1), 0, 4);
    f[k++] = clipf((float)st->vs / (float)(p->sq + 1), 0, 4);
    int32_t a1 = st->r1h < 0 ? -st->r1h : st->r1h;
    int32_t a2 = st->r2h < 0 ? -st->r2h : st->r2h;
    int32_t a3 = st->r3h < 0 ? -st->r3h : st->r3h;
    int32_t a4 = st->r4h < 0 ? -st->r4h : st->r4h;
    int32_t m4 = a1 > a2 ? a1 : a2; if (a3 > m4) m4 = a3; if (a4 > m4) m4 = a4;
    f[k++] = clipf((float)m4 * (1.0f / 64.0f), 0, 8);
    int64_t ms0 = (int64_t)st->r1h * st->r1h + (int64_t)st->r2h * st->r2h;
    int64_t ms1 = (int64_t)st->r3h * st->r3h + (int64_t)st->r4h * st->r4h;
    int64_t ms2 = (int64_t)st->r5h * st->r5h + (int64_t)st->r6h * st->r6h;
    int64_t ms3 = (int64_t)st->r7h * st->r7h + (int64_t)st->r8h * st->r8h;
    int64_t ms = (ms0 + ms1) + (ms2 + ms3);
    f[k++] = clipf((float)(sqrt((double)ms * 0.125) * (1.0 / 64.0)), 0, 8);
    f[k++] = clipf((float)a1 * (1.0f / 64.0f), 0, 8);
    f[k++] = clipf((float)(st->r1h - st->r2h) * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)(st->r1h * st->r2h) * (1.0f / 4096.0f), -8, 8);
    f[k++] = clipf((float)(st->r1h + st->r2h + st->r3h + st->r4h) * (1.0f / 256.0f), -8, 8);
    f[k++] = (float)st->runlen * (1.0f / 8.0f);
    f[k++] = g_log2_since[st->since];
    f[k++] = st->lastsign < 0 ? 1.0f : 0.0f;
    f[k++] = clipf(((float)(st->ema_fast >> 8) - (float)pr) * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf(((float)(st->ema_slow >> 8) - (float)pr) * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)((st->ema_fast - st->ema_slow) >> 8) * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)((st->ema_slow >> 8) - p->mean) * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)(st->x1h - st->x2h) * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)(st->x1h - 2*st->x2h + st->x3h) * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)(st->x1h - st->x2h - st->x3h + st->x4h) * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf(((float)st->x1h - (float)(st->ema_slow >> 8)) * (1.0f / 64.0f), -8, 8);
    int64_t d = (int64_t)lvl_i - p->mean; int64_t dn2 = (d * 16 * p->inv_std) >> 20;
    int64_t dc = dn2 < -32 ? -32 : dn2 > 31 ? 31 : dn2;
    uint32_t lvb = S2_LV_TAB[(dc + 32) & 63];
    uint32_t agb = p->age < 64 ? g_ag_tab[p->age] : 8;
    int32_t ap = p->prev < 0 ? -p->prev : p->prev; uint32_t pab = ap < 48 ? g_pab_tab[ap] : 4;
    f[k++] = (float)lvb / 6.0f;
    f[k++] = (float)agb / 9.0f;
    f[k++] = (float)pab / 5.0f;
    f[k++] = p->prev < 0 ? 1.0f : 0.0f;
    f[k++] = p->sq < 54 ? 1.0f : 0.0f;
    f[k++] = (i & 3) == 0 ? 1.0f : 0.0f;
    f[k++] = (i & 3) == 1 ? 1.0f : 0.0f;
    f[k++] = (i & 3) == 2 ? 1.0f : 0.0f;
    f[k++] = (i & 3) == 3 ? 1.0f : 0.0f;
    f[k++] = clipf((float)st->sumabs8 * (1.0f / 512.0f), 0, 8);
    f[k++] = clipf((st->cnt32 ? (float)st->sumabs32 / (float)st->cnt32 : 0.0f) * (1.0f / 64.0f), 0, 8);
    f[k++] = (float)st->big16 * (1.0f / 16.0f);
    f[k++] = (float)st->big48 * (1.0f / 16.0f);
    f[k++] = (float)st->sumsign8 * (1.0f / 8.0f);
    f[k++] = clipf((float)st->max16 * (1.0f / 128.0f), 0, 8);
    int64_t m0 = 0, m1 = 0, m2 = 0, m3 = 0;
    for (int j = 0; j < 16; j += 4) {
        int64_t v0 = st->absbuf[j], v1 = st->absbuf[j + 1], v2 = st->absbuf[j + 2], v3 = st->absbuf[j + 3];
        m0 += v0 * v0; m1 += v1 * v1; m2 += v2 * v2; m3 += v3 * v3;
    }
    int64_t ms16 = (m0 + m1) + (m2 + m3);
    double s16 = sqrt((double)ms16 * 0.0625);
    f[k++] = clipf((float)(s16 * (1.0 / 64.0)), 0, 8);
    f[k++] = clipf((float)(s16 / (double)(p->sq + 1)), 0, 4);
    f[k++] = (float)st->prev_sym / 144.0f;
    f[k++] = (float)st->prev_eb * (1.0f / 8.0f);
    f[k++] = clipf((float)a1 * (1.0f / 128.0f), 0, 8);
    f[k++] = clipf((float)a2 * (1.0f / 128.0f), 0, 8);
    f[k++] = clipf((float)a3 * (1.0f / 128.0f), 0, 8);
    f[k++] = clipf((float)a4 * (1.0f / 128.0f), 0, 8);
    f[k++] = clipf((float)(st->r1h + st->r2h) * (1.0f / 128.0f), -8, 8);
    f[k++] = clipf((float)(st->x1h - st->x2h + st->x3h - st->x4h) * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf(((float)(st->x1h + st->x2h + st->x3h + st->x4h + st->x5h + st->x6h + st->x7h + st->x8h) * (1.0f / 8.0f) - (float)pr) * (1.0f / 64.0f), -8, 8);
    f[k++] = (float)st->prev2_sym / 144.0f;
    f[k++] = (float)st->prev3_sym / 144.0f;
    f[k++] = (float)st->prev4_sym / 144.0f;
    f[k++] = (float)st->prev2_eb * (1.0f / 8.0f);
    f[k++] = (float)st->prev3_eb * (1.0f / 8.0f);
    f[k++] = clipf((float)st->sumabs64 * (1.0f / 4096.0f), 0, 8);
    f[k++] = (float)st->big64 * (1.0f / 64.0f);
    f[k++] = clipf((float)st->rsum16 * (1.0f / 1024.0f), -8, 8);
    f[k++] = clipf((float)st->rsum64 * (1.0f / 4096.0f), -8, 8);
    f[k++] = clipf((float)st->vq / (float)(st->vs + 1), 0, 4);
    f[k++] = clipf((float)st->vf / (float)(st->vs + 1), 0, 4);
    f[k++] = clipf((float)(st->x1h - st->x8h) * (1.0f / 64.0f), -8, 8);
    f[k++] = clipf((float)(st->x1h - st->x16h) * (1.0f / 64.0f), -8, 8);
    f[k++] = (float)(p->level & 255) * (1.0f / 256.0f);
    f[k++] = (float)st->quiet_run * (1.0f / 16.0f);
    f[k++] = (i & 7) == 0 ? 1.0f : 0.0f;
    f[k++] = (i & 7) == 1 ? 1.0f : 0.0f;
    f[k++] = (i & 7) == 2 ? 1.0f : 0.0f;
    f[k++] = (i & 7) == 3 ? 1.0f : 0.0f;
    f[k++] = (i & 7) == 4 ? 1.0f : 0.0f;
    f[k++] = (i & 7) == 5 ? 1.0f : 0.0f;
    f[k++] = (i & 7) == 6 ? 1.0f : 0.0f;
    f[k++] = (i & 7) == 7 ? 1.0f : 0.0f;
    f[k++] = clipf((float)(st->vq - st->vf) * (1.0f / 64.0f), -8, 8);
    if (nf > 104) {
        f[k++] = clipf((float)st->r9h * (1.0f / 64.0f), -8, 8);
        f[k++] = clipf((float)st->r10h * (1.0f / 64.0f), -8, 8);
        f[k++] = clipf((float)st->r11h * (1.0f / 64.0f), -8, 8);
        f[k++] = clipf((float)st->r12h * (1.0f / 64.0f), -8, 8);
        f[k++] = clipf((float)(st->x9h - pr) * (1.0f / 64.0f), -8, 8);
        f[k++] = clipf((float)(st->x10h - pr) * (1.0f / 64.0f), -8, 8);
        f[k++] = clipf((float)(st->x11h - pr) * (1.0f / 64.0f), -8, 8);
        f[k++] = clipf((float)(st->x12h - pr) * (1.0f / 64.0f), -8, 8);
        float sd = (float)(rsv.stdq ? rsv.stdq : 1);
        f[k++] = clipf((float)st->r1h / sd, -8, 8);
        f[k++] = clipf((float)st->r2h / sd, -8, 8);
        f[k++] = clipf((float)st->r3h / sd, -8, 8);
        f[k++] = clipf((float)st->r4h / sd, -8, 8);
        f[k++] = (float)pos / (float)(n ? n : 1);
        f[k++] = (float)(log2((double)pos + 1.0) / 24.0);
        if (p->age == 0) { if (st->last_age > 0) st->prev_age = st->last_age; st->last_age = 0; }
        else st->last_age = (int32_t)p->age;
        f[k++] = clipf((float)st->prev_age * (1.0f / 64.0f), 0, 8);
        f[k++] = g_log2_since[st->since100];
        int32_t mn = st->xring[0], mxv = st->xring[0];
        for (int j = 1; j < 16; j++) { int32_t v = st->xring[j]; if (v < mn) mn = v; if (v > mxv) mxv = v; }
        f[k++] = clipf((float)(lvl_i - mn) * (1.0f / 64.0f), 0, 8);
        f[k++] = clipf((float)(mxv - lvl_i) * (1.0f / 64.0f), 0, 8);
        f[k++] = clipf((float)(mxv - mn) * (1.0f / 64.0f), 0, 8);
        f[k++] = clipf((float)(st->r1h - 2 * st->r2h + st->r3h) * (1.0f / 64.0f), -8, 8);
        f[k++] = clipf((float)(st->r1h - st->r3h) * (1.0f / 64.0f), -8, 8);
        f[k++] = clipf((float)st->sumabs64 / sd, 0, 8);
        f[k++] = clipf((float)(s16 / (double)sd), 0, 4);
        f[k++] = (float)st->big48_64 * (1.0f / 64.0f);
    }
    (void)k;
}

static inline void fstate_update(FState *st, int32_t x, int32_t ri, int e, uint32_t sy, int need_v3) {
    int32_t a = ri < 0 ? -ri : ri;
    st->vq = (st->vq * 9 + a * 4 + 5) / 10;
    st->vf = (st->vf * 3 + a + 2) / 4;
    st->vs = (st->vs * 31 + a + 16) / 32;
    if (a > 48) st->since = 0; else if (st->since < 1000) st->since++;
    if (need_v3) { if (a > 100) st->since100 = 0; else if (st->since100 < 1000) st->since100++; }
    int32_t sg = ri < 0 ? -1 : 1;
    if (sg == st->lastsign) st->runlen++; else { st->runlen = 1; st->lastsign = sg; }
    if (need_v3) {
        st->r12h=st->r11h; st->r11h=st->r10h; st->r10h=st->r9h; st->r9h=st->r8h;
    }
    st->r8h=st->r7h; st->r7h=st->r6h; st->r6h=st->r5h; st->r5h=st->r4h; st->r4h=st->r3h; st->r3h=st->r2h; st->r2h=st->r1h; st->r1h=ri;
    if (need_v3) {
        st->x12h=st->x11h; st->x11h=st->x10h; st->x10h=st->x9h; st->x9h=st->x8h;
    }
    st->x8h=st->x7h; st->x7h=st->x6h; st->x6h=st->x5h; st->x5h=st->x4h; st->x4h=st->x3h; st->x3h=st->x2h; st->x2h=st->x1h; st->x1h=x;
    st->ema_fast += (((int64_t)x<<8) - st->ema_fast) >> 2;
    st->ema_slow += (((int64_t)x<<8) - st->ema_slow) >> 6;
    int32_t old = st->absbuf[st->abi];
    st->sumabs8 += a - st->absbuf[(st->abi + 8) & 15];
    st->sumabs32 += a - old;
    st->big16 += (a > 24 ? 1 : 0) - (old > 24 ? 1 : 0);
    st->big48 += (a > 48 ? 1 : 0) - (old > 48 ? 1 : 0);
    st->absbuf[st->abi] = a; st->abi = (st->abi + 1) & 15;
    st->cnt32 = 16;
#ifdef __ARM_NEON
    int32x4_t m0 = vld1q_s32(st->absbuf), m1 = vld1q_s32(st->absbuf + 4);
    int32x4_t m2 = vld1q_s32(st->absbuf + 8), m3 = vld1q_s32(st->absbuf + 12);
    m0 = vmaxq_s32(vmaxq_s32(m0, m1), vmaxq_s32(m2, m3));
    st->max16 = vmaxvq_s32(m0);
#else
    int32_t mx = 0;
    for (int j = 0; j < 16; j++) { int32_t v = st->absbuf[j]; if (v > mx) mx = v; }
    st->max16 = mx;
#endif
    int32_t oldsg = st->sring[st->sp];
    st->sring[st->sp] = ri < 0 ? -1 : 1; st->sp = (st->sp + 1) & 7;
    st->sumsign8 += (ri < 0 ? -1 : 1) - oldsg;
    st->prev4_sym = st->prev3_sym; st->prev3_sym = st->prev2_sym; st->prev2_sym = st->prev_sym; st->prev_sym = (uint8_t)sy;
    st->prev3_eb = st->prev2_eb; st->prev2_eb = st->prev_eb; st->prev_eb = e;
    int32_t old64 = st->absbuf64[st->abi64];
    st->sumabs64 += a - old64;
    st->big64 += (a > 24 ? 1 : 0) - (old64 > 24 ? 1 : 0);
    st->big48_64 += (a > 48 ? 1 : 0) - (old64 > 48 ? 1 : 0);
    st->absbuf64[st->abi64] = a; st->abi64 = (st->abi64 + 1) & 63;
    int32_t oldr64 = st->rbuf64[st->rbi64];
    st->rsum64 += ri - oldr64;
    st->rbuf64[st->rbi64] = ri; st->rbi64 = (st->rbi64 + 1) & 63;
    int32_t oldr16 = st->rbuf16[st->rbi16];
    st->rsum16 += ri - oldr16;
    st->rbuf16[st->rbi16] = ri; st->rbi16 = (st->rbi16 + 1) & 15;
    if (a > 12) st->quiet_run = 0; else if (st->quiet_run < 1000) st->quiet_run++;
    st->xring[st->xri] = x; st->xri = (st->xri + 1) & 15;
    st->x16h = st->xring[st->xri];
}
#endif
