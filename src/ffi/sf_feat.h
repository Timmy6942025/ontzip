#ifndef FRONTIER_FEAT_H
#define FRONTIER_FEAT_H
#include "sf_pred.h"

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

static inline void feat_compute(FState *st, const Pred *p, int cfg, ReadSigma rsv, uint32_t i, uint32_t pos, uint32_t n, float *f) {
    int k = 0;
    double lvl = (double)(p->level >> 8);
    double dn = ((lvl - p->mean) * 16.0 * p->inv_std) / 1048576.0;
    f[k++] = clipf((float)((lvl - p->mean) / 64.0), -8, 8);
    f[k++] = clipf(p->prev / 64.0f, -8, 8);
    f[k++] = (float)(log2(p->age + 1.0) / 6.0);
    f[k++] = clipf(p->prev_ri / 64.0f, -8, 8);
    f[k++] = p->T / 64.0f;
    f[k++] = p->ramp / 32.0f;
    f[k++] = p->km / 256.0f;
    f[k++] = p->inv_std / 16384.0f;
    f[k++] = p->sq / 64.0f;
    f[k++] = rsv.stdq / 128.0f;
    f[k++] = p->mean / 512.0f;
    f[k++] = cfg / 16.0f;
    f[k++] = p->ar1 / 32.0f;
    f[k++] = clipf((float)(dn / 32.0), -2, 2);
    f[k++] = (p->age == 0) ? 1.0f : 0.0f;
    f[k++] = clipf(st->r1h / 64.0f, -8, 8);
    f[k++] = clipf(st->r2h / 64.0f, -8, 8);
    f[k++] = clipf(st->r3h / 64.0f, -8, 8);
    f[k++] = clipf(st->r4h / 64.0f, -8, 8);
    f[k++] = clipf(st->r5h / 64.0f, -8, 8);
    f[k++] = clipf(st->r6h / 64.0f, -8, 8);
    f[k++] = clipf(st->r7h / 64.0f, -8, 8);
    f[k++] = clipf(st->r8h / 64.0f, -8, 8);
    f[k++] = clipf((st->x1h - pred_round(p)) / 64.0f, -8, 8);
    f[k++] = clipf((st->x2h - pred_round(p)) / 64.0f, -8, 8);
    f[k++] = clipf((st->x3h - pred_round(p)) / 64.0f, -8, 8);
    f[k++] = clipf((st->x4h - pred_round(p)) / 64.0f, -8, 8);
    f[k++] = clipf((st->x5h - pred_round(p)) / 64.0f, -8, 8);
    f[k++] = clipf((st->x6h - pred_round(p)) / 64.0f, -8, 8);
    f[k++] = clipf((st->x7h - pred_round(p)) / 64.0f, -8, 8);
    f[k++] = clipf((st->x8h - pred_round(p)) / 64.0f, -8, 8);
    f[k++] = clipf(st->vq / 64.0f, 0, 8);
    f[k++] = clipf(st->vf / 64.0f, 0, 8);
    f[k++] = clipf(st->vs / 64.0f, 0, 8);
    f[k++] = clipf((float)st->vq / (p->sq + 1), 0, 4);
    f[k++] = clipf((float)st->vf / (p->sq + 1), 0, 4);
    f[k++] = clipf((float)st->vs / (p->sq + 1), 0, 4);
    int32_t m4 = 0; int32_t arr4[4] = {st->r1h,st->r2h,st->r3h,st->r4h};
    for (int j=0;j<4;j++){int32_t aa=arr4[j]<0?-arr4[j]:arr4[j]; if(aa>m4)m4=aa;}
    f[k++] = clipf(m4 / 64.0f, 0, 8);
    double ms = 0; int32_t arr8[8] = {st->r1h,st->r2h,st->r3h,st->r4h,st->r5h,st->r6h,st->r7h,st->r8h};
    for (int j=0;j<8;j++) ms += (double)arr8[j]*arr8[j];
    f[k++] = clipf((float)(sqrt(ms/8.0)/64.0), 0, 8);
    f[k++] = clipf((st->r1h<0?-st->r1h:st->r1h) / 64.0f, 0, 8);
    f[k++] = clipf((st->r1h-st->r2h) / 64.0f, -8, 8);
    f[k++] = clipf((st->r1h*st->r2h) / 4096.0f, -8, 8);
    f[k++] = clipf((st->r1h+st->r2h+st->r3h+st->r4h) / 256.0f, -8, 8);
    f[k++] = st->runlen / 8.0f;
    f[k++] = (float)(log2(st->since + 1.0) / 6.0);
    f[k++] = st->lastsign < 0 ? 1.0f : 0.0f;
    f[k++] = clipf(((float)(st->ema_fast >> 8) - pred_round(p)) / 64.0f, -8, 8);
    f[k++] = clipf(((float)(st->ema_slow >> 8) - pred_round(p)) / 64.0f, -8, 8);
    f[k++] = clipf(((float)((st->ema_fast - st->ema_slow) >> 8)) / 64.0f, -8, 8);
    f[k++] = clipf(((float)((st->ema_slow >> 8) - p->mean)) / 64.0f, -8, 8);
    f[k++] = clipf((st->x1h - st->x2h) / 64.0f, -8, 8);
    f[k++] = clipf((st->x1h - 2*st->x2h + st->x3h) / 64.0f, -8, 8);
    f[k++] = clipf((st->x1h - st->x2h - st->x3h + st->x4h) / 64.0f, -8, 8);
    f[k++] = clipf((st->x1h - (float)(st->ema_slow >> 8)) / 64.0f, -8, 8);
    int64_t d = (int64_t)(p->level >> 8) - p->mean; int64_t dn2 = (d * 16 * p->inv_std) >> 20;
    int64_t dc = dn2 < -32 ? -32 : dn2 > 31 ? 31 : dn2;
    uint32_t lvb = S2_LV_TAB[(dc + 32) & 63];
    uint32_t agb = p->age<1?0:p->age<2?1:p->age<3?2:p->age<4?3:p->age<8?4:p->age<16?5:p->age<32?6:p->age<64?7:8;
    int32_t ap = p->prev<0?-p->prev:p->prev; uint32_t pab = ap<6?0:ap<12?1:ap<24?2:ap<48?3:4;
    f[k++] = lvb / 6.0f;
    f[k++] = agb / 9.0f;
    f[k++] = pab / 5.0f;
    f[k++] = p->prev < 0 ? 1.0f : 0.0f;
    f[k++] = p->sq < 54 ? 1.0f : 0.0f;
    f[k++] = (i & 3) == 0 ? 1.0f : 0.0f;
    f[k++] = (i & 3) == 1 ? 1.0f : 0.0f;
    f[k++] = (i & 3) == 2 ? 1.0f : 0.0f;
    f[k++] = (i & 3) == 3 ? 1.0f : 0.0f;
    f[k++] = clipf(st->sumabs8 / 512.0f, 0, 8);
    f[k++] = clipf((st->cnt32 ? (float)st->sumabs32 / st->cnt32 : 0.0f) / 64.0f, 0, 8);
    f[k++] = st->big16 / 16.0f;
    f[k++] = st->big48 / 16.0f;
    f[k++] = st->sumsign8 / 8.0f;
    f[k++] = clipf(st->max16 / 128.0f, 0, 8);
    double ms16 = 0; for (int j=0;j<16;j++) ms16 += (double)st->absbuf[j]*st->absbuf[j];
    f[k++] = clipf((float)(sqrt(ms16/16.0)/64.0), 0, 8);
    f[k++] = clipf((float)(sqrt(ms16/16.0)/(p->sq+1)), 0, 4);
    f[k++] = st->prev_sym / 144.0f;
    f[k++] = st->prev_eb / 8.0f;
    f[k++] = clipf((st->r1h<0?-st->r1h:st->r1h) / 128.0f, 0, 8);
    f[k++] = clipf((st->r2h<0?-st->r2h:st->r2h) / 128.0f, 0, 8);
    f[k++] = clipf((st->r3h<0?-st->r3h:st->r3h) / 128.0f, 0, 8);
    f[k++] = clipf((st->r4h<0?-st->r4h:st->r4h) / 128.0f, 0, 8);
    f[k++] = clipf((st->r1h + st->r2h) / 128.0f, -8, 8);
    f[k++] = clipf((st->x1h - st->x2h + st->x3h - st->x4h) / 64.0f, -8, 8);
    f[k++] = clipf(((st->x1h + st->x2h + st->x3h + st->x4h + st->x5h + st->x6h + st->x7h + st->x8h) / 8.0f - pred_round(p)) / 64.0f, -8, 8);
    f[k++] = st->prev2_sym / 144.0f;
    f[k++] = st->prev3_sym / 144.0f;
    f[k++] = st->prev4_sym / 144.0f;
    f[k++] = st->prev2_eb / 8.0f;
    f[k++] = st->prev3_eb / 8.0f;
    f[k++] = clipf(st->sumabs64 / 4096.0f, 0, 8);
    f[k++] = st->big64 / 64.0f;
    f[k++] = clipf(st->rsum16 / 1024.0f, -8, 8);
    f[k++] = clipf(st->rsum64 / 4096.0f, -8, 8);
    f[k++] = clipf((float)st->vq / (st->vs + 1), 0, 4);
    f[k++] = clipf((float)st->vf / (st->vs + 1), 0, 4);
    f[k++] = clipf((st->x1h - st->x8h) / 64.0f, -8, 8);
    f[k++] = clipf((st->x1h - st->x16h) / 64.0f, -8, 8);
    f[k++] = (p->level & 255) / 256.0f;
    f[k++] = st->quiet_run / 16.0f;
    f[k++] = (i & 7) == 0 ? 1.0f : 0.0f;
    f[k++] = (i & 7) == 1 ? 1.0f : 0.0f;
    f[k++] = (i & 7) == 2 ? 1.0f : 0.0f;
    f[k++] = (i & 7) == 3 ? 1.0f : 0.0f;
    f[k++] = (i & 7) == 4 ? 1.0f : 0.0f;
    f[k++] = (i & 7) == 5 ? 1.0f : 0.0f;
    f[k++] = (i & 7) == 6 ? 1.0f : 0.0f;
    f[k++] = (i & 7) == 7 ? 1.0f : 0.0f;
    f[k++] = clipf((float)(st->vq - st->vf) / 64.0f, -8, 8);
#if NF > 104
    // ---- v3 features (104..127) ----
    int32_t pr = pred_round(p);
    f[k++] = clipf(st->r9h / 64.0f, -8, 8);
    f[k++] = clipf(st->r10h / 64.0f, -8, 8);
    f[k++] = clipf(st->r11h / 64.0f, -8, 8);
    f[k++] = clipf(st->r12h / 64.0f, -8, 8);
    f[k++] = clipf((st->x9h - pr) / 64.0f, -8, 8);
    f[k++] = clipf((st->x10h - pr) / 64.0f, -8, 8);
    f[k++] = clipf((st->x11h - pr) / 64.0f, -8, 8);
    f[k++] = clipf((st->x12h - pr) / 64.0f, -8, 8);
    float sd = (float)(rsv.stdq ? rsv.stdq : 1);
    f[k++] = clipf(st->r1h / sd, -8, 8);
    f[k++] = clipf(st->r2h / sd, -8, 8);
    f[k++] = clipf(st->r3h / sd, -8, 8);
    f[k++] = clipf(st->r4h / sd, -8, 8);
    f[k++] = (float)pos / (float)(n ? n : 1);
    f[k++] = (float)(log2((double)pos + 1.0) / 24.0);
    if (p->age == 0) { if (st->last_age > 0) st->prev_age = st->last_age; st->last_age = 0; }
    else st->last_age = (int32_t)p->age;
    f[k++] = clipf(st->prev_age / 64.0f, 0, 8);
    f[k++] = (float)(log2(st->since100 + 1.0) / 6.0);
    int32_t mn = st->xring[0], mxv = st->xring[0];
    for (int j = 1; j < 16; j++) { int32_t v = st->xring[j]; if (v < mn) mn = v; if (v > mxv) mxv = v; }
    f[k++] = clipf((float)((p->level >> 8) - mn) / 64.0f, 0, 8);
    f[k++] = clipf((float)(mxv - (p->level >> 8)) / 64.0f, 0, 8);
    f[k++] = clipf((float)(mxv - mn) / 64.0f, 0, 8);
    f[k++] = clipf((st->r1h - 2 * st->r2h + st->r3h) / 64.0f, -8, 8);
    f[k++] = clipf((st->r1h - st->r3h) / 64.0f, -8, 8);
    f[k++] = clipf(st->sumabs64 / sd, 0, 8);
    f[k++] = clipf((float)(sqrt(ms16 / 16.0) / sd), 0, 4);
    f[k++] = st->big48_64 / 64.0f;
#endif
    (void)k;
}

static inline void fstate_update(FState *st, int32_t x, int32_t ri, int e, uint32_t sy) {
    int32_t a = ri < 0 ? -ri : ri;
    st->vq = (st->vq * 9 + a * 4 + 5) / 10;
    st->vf = (st->vf * 3 + a + 2) / 4;
    st->vs = (st->vs * 31 + a + 16) / 32;
    if (a > 48) st->since = 0; else if (st->since < 1000) st->since++;
    if (a > 100) st->since100 = 0; else if (st->since100 < 1000) st->since100++;
    int32_t sg = ri < 0 ? -1 : 1;
    if (sg == st->lastsign) st->runlen++; else { st->runlen = 1; st->lastsign = sg; }
    st->r12h=st->r11h; st->r11h=st->r10h; st->r10h=st->r9h; st->r9h=st->r8h;
    st->r8h=st->r7h; st->r7h=st->r6h; st->r6h=st->r5h; st->r5h=st->r4h; st->r4h=st->r3h; st->r3h=st->r2h; st->r2h=st->r1h; st->r1h=ri;
    st->x12h=st->x11h; st->x11h=st->x10h; st->x10h=st->x9h; st->x9h=st->x8h;
    st->x8h=st->x7h; st->x7h=st->x6h; st->x6h=st->x5h; st->x5h=st->x4h; st->x4h=st->x3h; st->x3h=st->x2h; st->x2h=st->x1h; st->x1h=x;
    st->ema_fast += (((int64_t)x<<8) - st->ema_fast) >> 2;
    st->ema_slow += (((int64_t)x<<8) - st->ema_slow) >> 6;
    st->absbuf[st->abi] = a; st->abi = (st->abi + 1) & 15;
    int32_t s8=0; for (int j=0;j<8;j++){ int idx=(st->abi-1-j)&15; s8+=st->absbuf[idx]; }
    st->sumabs8=s8;
    int32_t s32=0; for (int j=0;j<16;j++) s32+=st->absbuf[j];
    st->sumabs32 = s32; st->cnt32 = 16;
    int32_t b16=0,b48=0,mx=0; for (int j=0;j<16;j++){int32_t v=st->absbuf[j]; if(v>24)b16++; if(v>48)b48++; if(v>mx)mx=v;}
    st->big16=b16; st->big48=b48; st->max16=mx;
    st->sring[st->sp] = ri < 0 ? -1 : 1; st->sp = (st->sp + 1) & 7;
    int32_t ss=0; for (int j=0;j<8;j++) ss += st->sring[j];
    st->sumsign8 = ss;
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
