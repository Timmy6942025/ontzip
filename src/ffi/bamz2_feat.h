// BAMZ v2 quality feature state — must match bamfeats.c / manifest order exactly
#ifndef BAMZ2_FEAT_H
#define BAMZ2_FEAT_H
#include "bamz2_common.h"

typedef struct {
    int L, t;
    const uint8_t *s;
    uint8_t *refb, *aligned, *indel, *clip, *refhpv, *match;
    int flagb, mapqb, lenb, lenb2, rmean_b, rstd_b;
    uint8_t qh[12];
    uint8_t qbuf[1024];
    uint8_t dhist[16];
    uint8_t c90h[64], c50h[64];
    int qrun, last90, last50, lastdip;
    int64_t sum[8];
    int64_t sq8, sq32, rsum, f64sum; int f64cnt;
    int64_t sum512, sum1024, rsq;
    int64_t sum64, sq64, sum256, sq256;
    int lo64c, hi64c, rlo_cnt, rhi_cnt;
    float e8, e32, e128;
    int rmn, rmx;
    float as5[1025], as7[16385], as3[65], asbh[64*14];
    int32_t ac5[1025], ac7[16385], ac3[65], acbh[64*14];
    int hp_run, hp_prev, hp_prev2;
    const float *gmean5, *gmean7, *gm3, *gmbh;
} QState;

static inline int b2_bucket_hp(int hp) {
    if (hp <= 8) return hp; if (hp <= 12) return 9; if (hp <= 20) return 10; if (hp <= 40) return 11; if (hp <= 80) return 12; return 13;
}
static inline int b2_ilog2i(int v) { int r = 0; while (v > 1) { v >>= 1; r++; } return r; }

static void qstate_init(QState *st, int L, const uint8_t *s, const Model *m, int flagb, int mapqb, int rmean_b, int rstd_b) {
    st->L = L; st->t = 0; st->s = s;
    st->flagb = flagb; st->mapqb = mapqb; st->rmean_b = rmean_b; st->rstd_b = rstd_b;
    st->lenb = b2_ilog2i(L); if (st->lenb > 20) st->lenb = 20;
    st->lenb2 = L >> 10; if (st->lenb2 > 31) st->lenb2 = 31;
    memset(st->qh, 127, sizeof(st->qh));
    memset(st->qbuf, 0, sizeof(st->qbuf));
    memset(st->dhist, 0, sizeof(st->dhist));
    memset(st->c90h, 0, sizeof(st->c90h));
    memset(st->c50h, 0, sizeof(st->c50h));
    st->qrun = 0; st->last90 = -1000000; st->last50 = -1000000; st->lastdip = -1000000;
    memset(st->sum, 0, sizeof(st->sum));
    st->sq8 = 0; st->sq32 = 0; st->rsum = 0; st->f64sum = 0; st->f64cnt = 0;
    st->sum512 = 0; st->sum1024 = 0; st->rsq = 0;
    st->sum64 = 0; st->sq64 = 0; st->sum256 = 0; st->sq256 = 0;
    st->lo64c = 0; st->hi64c = 0; st->rlo_cnt = 0; st->rhi_cnt = 0;
    st->e8 = 30.0f; st->e32 = 30.0f; st->e128 = 30.0f;
    st->rmn = 255; st->rmx = -1;
    memset(st->as5, 0, sizeof(st->as5)); memset(st->ac5, 0, sizeof(st->ac5));
    memset(st->as7, 0, sizeof(st->as7)); memset(st->ac7, 0, sizeof(st->ac7));
    memset(st->as3, 0, sizeof(st->as3)); memset(st->ac3, 0, sizeof(st->ac3));
    memset(st->asbh, 0, sizeof(st->asbh)); memset(st->acbh, 0, sizeof(st->acbh));
    st->hp_run = 1; st->hp_prev = 0; st->hp_prev2 = 0;
    st->gmean5 = m->gmean5; st->gmean7 = m->gmean7; st->gm3 = m->gm3; st->gmbh = m->gmbh;
}

static inline void qstate_compute(const QState *st, uint16_t *out) {
    const int t = st->t, L = st->L;
    const uint8_t *s = st->s;
    int f = 0;
    for (int k = 0; k < 8; k++) out[f++] = st->qh[k];
    int d1 = (int)st->qh[0] - (int)st->qh[1] + 8; if (d1 < 0) d1 = 0; if (d1 > 16) d1 = 16;
    int d2 = (int)st->qh[1] - (int)st->qh[2] + 8; if (d2 < 0) d2 = 0; if (d2 > 16) d2 = 16;
    int d3 = (int)st->qh[2] - (int)st->qh[3] + 8; if (d3 < 0) d3 = 0; if (d3 > 16) d3 = 16;
    out[f++] = d1; out[f++] = d2; out[f++] = d3;
    static const int Ks[8] = {2,4,8,16,32,64,128,256};
    static const float invKs[8] = {0.5f,0.25f,0.125f,0.0625f,0.03125f,0.015625f,0.0078125f,0.00390625f};
    float invt = t > 0 ? 1.0f / (float)t : 1.0f;
    float mf[8];
    for (int i = 0; i < 8; i++) {
        int K = Ks[i];
        float inv = t < K ? invt : invKs[i];
        float mean = (float)st->sum[i] * inv; mf[i] = mean;
        int b = (int)(mean * 0.5f); if (b > 44) b = 44; if (b < 0) b = 0;
        out[f++] = b;
    }
    {
        float inv8 = t < 8 ? invt : 0.125f;
        float var8 = (float)st->sq8 * inv8 - mf[2]*mf[2]; if (var8 < 0) var8 = 0;
        int b8 = (int)(sqrtf(var8) * 0.5f); if (b8 > 15) b8 = 15; out[f++] = b8;
        float inv32 = t < 32 ? invt : 0.03125f;
        float var32 = (float)st->sq32 * inv32 - mf[4]*mf[4]; if (var32 < 0) var32 = 0;
        int b32 = (int)(sqrtf(var32) * 0.5f); if (b32 > 15) b32 = 15; out[f++] = b32;
    }
    { float rm = (t > 0) ? (float)st->rsum * invt : 30.0f; int b = (int)(rm * 0.5f); if (b > 44) b = 44; if (b < 0) b = 0; out[f++] = b; }
    {
        static const int MK[3] = {8,16,32};
        for (int mi = 0; mi < 3; mi++) {
            int K = MK[mi]; int mn = 255, mx = -1;
            for (int k = 1; k <= K; k++) { int v = (t >= k) ? st->qbuf[(t - k) & 1023] : 127; if (v < mn) mn = v; if (v > mx) mx = v; }
            out[f++] = mn; out[f++] = mx;
        }
    }
    {
        int s8 = 0, s16 = 0;
        for (int k = 0; k < 16; k++) { int v = st->dhist[k]; s16 += v; if (k < 8) s8 += v; }
        int v8 = s8 / 8; if (v8 > 15) v8 = 15; int v16 = s16 / 16; if (v16 > 15) v16 = 15;
        out[f++] = v8; out[f++] = v16;
    }
    {
        int c16 = 0, c64 = 0; for (int k = 0; k < 64; k++) { int v = st->c90h[k]; c64 += v; if (k < 16) c16 += v; }
        if (c16 > 15) c16 = 15; if (c64 > 15) c64 = 15;
        out[f++] = c16; out[f++] = c64;
        int dist = t - st->last90; if (dist > 15 || dist < 1) dist = 15; out[f++] = dist;
        c16 = 0; c64 = 0; for (int k = 0; k < 64; k++) { int v = st->c50h[k]; c64 += v; if (k < 16) c16 += v; }
        if (c16 > 15) c16 = 15; if (c64 > 15) c64 = 15;
        out[f++] = c16; out[f++] = c64;
        dist = t - st->last50; if (dist > 15 || dist < 1) dist = 15; out[f++] = dist;
    }
    {
        float a, b, v;
        a = mf[0]; b = mf[2]; v = (a-b)*0.5f+8.0f; if (v<0) v=0; if (v>16) v=16; out[f++] = (int)v;
        a = mf[1]; b = mf[3]; v = (a-b)*0.5f+8.0f; if (v<0) v=0; if (v>16) v=16; out[f++] = (int)v;
        a = mf[3]; b = mf[5]; v = (a-b)*0.5f+8.0f; if (v<0) v=0; if (v>16) v=16; out[f++] = (int)v;
        a = mf[5]; b = mf[7]; v = (a-b)*0.5f+8.0f; if (v<0) v=0; if (v>16) v=16; out[f++] = (int)v;
        a = mf[4]; b = mf[6]; v = (a-b)*0.5f+8.0f; if (v<0) v=0; if (v>16) v=16; out[f++] = (int)v;
    }
    out[f++] = st->qrun;
    {
        int b8 = (int)(st->e8*0.5f); if (b8>44) b8=44; if (b8<0) b8=0;
        int b32 = (int)(st->e32*0.5f); if (b32>44) b32=44; if (b32<0) b32=0;
        int b128 = (int)(st->e128*0.5f); if (b128>44) b128=44; if (b128<0) b128=0;
        out[f++] = b8; out[f++] = b32; out[f++] = b128;
    }
    {
        int b = 0;
        if (t > 0) { float mean = (float)st->rsum * invt; float var = (float)st->rsq * invt - mean*mean; if (var < 0) var = 0; b = (int)(sqrtf(var)*0.5f); if (b > 15) b = 15; }
        out[f++] = b;
    }
    { int cnt64 = t < 64 ? t : 64; float f64 = (cnt64 > 0) ? (float)st->f64sum * (t < 64 ? invt : 0.015625f) : 30.0f; int b = (int)(f64*0.5f); if (b>44) b=44; if (b<0) b=0; out[f++] = b; }
    for (int mi = 0; mi < 2; mi++) {
        int K = mi == 0 ? 8 : 16; int n = t < K ? t : K;
        uint8_t tmp[16]; for (int j = 0; j < n; j++) tmp[j] = st->qbuf[(t-1-j) & 1023];
        for (int x = 1; x < n; x++) { uint8_t v = tmp[x]; int y = x-1; while (y >= 0 && tmp[y] > v) { tmp[y+1] = tmp[y]; y--; } tmp[y+1] = v; }
        int med = (n == 0) ? 127 : ((n & 1) ? tmp[n/2] : (tmp[n/2-1] + tmp[n/2]) / 2);
        out[f++] = med;
    }
    {
        int n512 = t < 512 ? t : 512;
        float mean = n512 > 0 ? (float)st->sum512 * (t < 512 ? invt : 0.001953125f) : 0.0f;
        int b = (int)(mean*0.5f); if (b>44) b=44; if (b<0) b=0; out[f++] = b;
        int n1024 = t < 1024 ? t : 1024;
        mean = n1024 > 0 ? (float)st->sum1024 * (t < 1024 ? invt : 0.0009765625f) : 0.0f;
        b = (int)(mean*0.5f); if (b>44) b=44; if (b<0) b=0; out[f++] = b;
    }
    out[f++] = (t == 0) ? 127 : st->rmn; out[f++] = (t == 0) ? 127 : st->rmx;
    { int dd = t - st->lastdip; if (dd > 15) dd = 15; if (dd < 1) dd = 15; out[f++] = dd; }
    {
        int cl = 0, ch = 0; for (int k = 1; k <= 16; k++) if (t >= k) { int v = st->qbuf[(t-k) & 1023]; if (v < 10) cl++; if (v > 40) ch++; }
        out[f++] = cl > 15 ? 15 : cl; out[f++] = ch > 15 ? 15 : ch;
    }
    int sp1 = t>=1?s[t-1]:4, sn1 = t+1<L?s[t+1]:4, sp2 = t>=2?s[t-2]:4, sn2 = t+2<L?s[t+2]:4;
    int sp3 = t>=3?s[t-3]:4, sn3 = t+3<L?s[t+3]:4, sp4 = t>=4?s[t-4]:4, sn4 = t+4<L?s[t+4]:4;
    int sp5 = t>=5?s[t-5]:4, sn5 = t+5<L?s[t+5]:4, sp6 = t>=6?s[t-6]:4, sn6 = t+6<L?s[t+6]:4;
    int sp7 = t>=7?s[t-7]:4, sn7 = t+7<L?s[t+7]:4;
    int base = s[t];
    out[f++] = base; out[f++] = sp1; out[f++] = sn1; out[f++] = sp2; out[f++] = sn2; out[f++] = sp3; out[f++] = sn3;
    out[f++] = sp4; out[f++] = sn4; out[f++] = sp5; out[f++] = sn5; out[f++] = sp6; out[f++] = sn6; out[f++] = sp7; out[f++] = sn7;
    int hp = st->hp_run; if (hp > 9) hp = 9;
    int hpn = 0; if (t+1 < L && s[t+1] == base) { int j = t+2; while (j < L && s[j] == base && hpn < 9) { hpn++; j++; } }
    out[f++] = hp; out[f++] = hpn;
    int hpl = b2_bucket_hp(st->hp_run);
    int hpn_mk = 0; if (t+1 < L && s[t+1] == base) { int j = t+1; while (j < L && s[j] == base) { hpn_mk++; j++; } }
    int hpnl = b2_bucket_hp(hpn_mk);
    out[f++] = hpl; out[f++] = hpnl; out[f++] = st->hp_prev; out[f++] = st->hp_prev2;
    int k3 = (sp1<4&&sn1<4) ? ((sp1*4+base)*4+sn1) : 64;
    int k5 = (sp2<4&&sp1<4&&sn1<4&&sn2<4) ? ((((sp2*4+sp1)*4+base)*4+sn1)*4+sn2) : 1024;
#ifdef KMER_V3
#ifdef KMER_V3
    int k7 = 16384;
    if (sp3<4&&sp2<4&&sp1<4&&sn1<4&&sn2<4&&sn3<4) {
        uint64_t code = sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base; code = code*4+sn1; code = code*4+sn2; code = code*4+sn3;
        k7 = (int)code;
    }
#else
    int k7 = 4096;
    if (sp3<4&&sp2<4&&sp1<4&&sn1<4&&sn2<4&&sn3<4) {
        uint64_t code = sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base; code = code*4+sn1; code = code*4+sn2; code = code*4+sn3;
        k7 = (int)(((code * 2654435761ULL) >> 16) & 4095);
    }
#endif
    int k9 = 65536;
    if (sp4<4&&sp3<4&&sp2<4&&sp1<4&&sn1<4&&sn2<4&&sn3<4&&sn4<4) {
        uint64_t code = sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base; code = code*4+sn1; code = code*4+sn2; code = code*4+sn3; code = code*4+sn4;
        k9 = (int)(((code * 2654435761ULL) >> 16) & 65535);
    }
    int k11 = 65536;
    if (sp5<4&&sp4<4&&sp3<4&&sp2<4&&sp1<4&&sn1<4&&sn2<4&&sn3<4&&sn4<4&&sn5<4) {
        uint64_t code = sp5; code = code*4+sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base; code = code*4+sn1; code = code*4+sn2; code = code*4+sn3; code = code*4+sn4; code = code*4+sn5;
        k11 = (int)(((code * 2654435761ULL) >> 16) & 65535);
    }
    int k13 = 65536;
    if (sp6<4&&sp5<4&&sp4<4&&sp3<4&&sp2<4&&sp1<4&&sn1<4&&sn2<4&&sn3<4&&sn4<4&&sn5<4&&sn6<4) {
        uint64_t code = sp6; code = code*4+sp5; code = code*4+sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base; code = code*4+sn1; code = code*4+sn2; code = code*4+sn3; code = code*4+sn4; code = code*4+sn5; code = code*4+sn6;
        k13 = (int)(((code * 2654435761ULL) >> 16) & 65535);
    }
#else
    int k7 = 4096;
    if (sp3<4&&sp2<4&&sp1<4&&sn1<4&&sn2<4&&sn3<4) {
        uint64_t code = sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base; code = code*4+sn1; code = code*4+sn2; code = code*4+sn3;
        k7 = (int)(((code * 2654435761ULL) >> 16) & 4095);
    }
    int k9 = 16384;
    if (sp4<4&&sp3<4&&sp2<4&&sp1<4&&sn1<4&&sn2<4&&sn3<4&&sn4<4) {
        uint64_t code = sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base; code = code*4+sn1; code = code*4+sn2; code = code*4+sn3; code = code*4+sn4;
        k9 = (int)(((code * 2654435761ULL) >> 16) & 16383);
    }
    int k11 = 16384;
    if (sp5<4&&sp4<4&&sp3<4&&sp2<4&&sp1<4&&sn1<4&&sn2<4&&sn3<4&&sn4<4&&sn5<4) {
        uint64_t code = sp5; code = code*4+sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base; code = code*4+sn1; code = code*4+sn2; code = code*4+sn3; code = code*4+sn4; code = code*4+sn5;
        k11 = (int)(((code * 2654435761ULL) >> 16) & 16383);
    }
    int k13 = 16384;
    if (sp6<4&&sp5<4&&sp4<4&&sp3<4&&sp2<4&&sp1<4&&sn1<4&&sn2<4&&sn3<4&&sn4<4&&sn5<4&&sn6<4) {
        uint64_t code = sp6; code = code*4+sp5; code = code*4+sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base; code = code*4+sn1; code = code*4+sn2; code = code*4+sn3; code = code*4+sn4; code = code*4+sn5; code = code*4+sn6;
        k13 = (int)(((code * 2654435761ULL) >> 16) & 16383);
    }
#endif
    out[f++] = k3; out[f++] = k5; out[f++] = k7; out[f++] = k9; out[f++] = k11; out[f++] = k13;
    {
        int gc = 0; int lo = t-2; if (lo<0) lo=0; int hi = t+2; if (hi>L) hi=L;
        for (int j = lo; j < hi; j++) { int b = s[j]; if (b==1||b==2) gc++; } out[f++] = gc;
        gc = 0; lo = t-4; if (lo<0) lo=0; hi = t+4; if (hi>L) hi=L;
        for (int j = lo; j < hi; j++) { int b = s[j]; if (b==1||b==2) gc++; } out[f++] = gc;
        gc = 0; lo = t-8; if (lo<0) lo=0; hi = t+8; if (hi>L) hi=L;
        for (int j = lo; j < hi; j++) { int b = s[j]; if (b==1||b==2) gc++; } out[f++] = gc;
        gc = 0; lo = t-16; if (lo<0) lo=0; hi = t+16; if (hi>L) hi=L;
        for (int j = lo; j < hi; j++) { int b = s[j]; if (b==1||b==2) gc++; } out[f++] = gc;
    }
    {
        float v5 = (st->as5[k5] + st->gmean5[k5]*4.0f) / (float)(st->ac5[k5] + 4);
        float v7 = (st->as7[k7] + st->gmean7[k7]*4.0f) / (float)(st->ac7[k7] + 4);
        int b5 = (int)(v5*0.5f); if (b5>44) b5=44; if (b5<0) b5=0;
        int b7 = (int)(v7*0.5f); if (b7>44) b7=44; if (b7<0) b7=0;
        int g5 = (int)(st->gmean5[k5]*0.5f); if (g5>44) g5=44; if (g5<0) g5=0;
        int g7 = (int)(st->gmean7[k7]*0.5f); if (g7>44) g7=44; if (g7<0) g7=0;
        out[f++] = b5; out[f++] = b7; out[f++] = g5; out[f++] = g7;
        int hb = b2_bucket_hp(st->hp_run); int bh = base*14 + hb;
        float v3 = (st->as3[k3] + st->gm3[k3]*4.0f) / (float)(st->ac3[k3] + 4);
        float vbh = (st->asbh[bh] + st->gmbh[bh]*4.0f) / (float)(st->acbh[bh] + 4);
        int b3 = (int)(v3*0.5f); if (b3>44) b3=44; if (b3<0) b3=0;
        int bbh = (int)(vbh*0.5f); if (bbh>44) bbh=44; if (bbh<0) bbh=0;
        out[f++] = b3; out[f++] = bbh;
    }
    {
        int endpos = L - 1 - t;
        int posb = (t < 16) ? t : 16 + (b2_ilog2i(t) < 24 ? b2_ilog2i(t) : 24);
        int endb = (endpos < 16) ? endpos : 16 + (b2_ilog2i(endpos) < 24 ? b2_ilog2i(endpos) : 24);
        int posb2 = (t < 32) ? t : 32 + (b2_ilog2i(t) < 8 ? b2_ilog2i(t) : 8);
        int endb2 = (endpos < 32) ? endpos : 32 + (b2_ilog2i(endpos) < 8 ? b2_ilog2i(endpos) : 8);
        int relb = (int)((int64_t)t * 10 / L); if (relb > 9) relb = 9;
        out[f++] = posb; out[f++] = endb; out[f++] = posb2; out[f++] = endb2; out[f++] = relb; out[f++] = st->lenb; out[f++] = st->lenb2;
        out[f++] = st->flagb; out[f++] = st->mapqb; out[f++] = st->rmean_b; out[f++] = st->rstd_b;
    }
    {
        int m = st->match[t];
        int mp = t > 0 ? st->match[t-1] : 2;
        int mn = t + 1 < L ? st->match[t+1] : 2;
        out[f++] = m; out[f++] = mp; out[f++] = mn;
        out[f++] = st->indel[t]; out[f++] = st->refhpv[t]; out[f++] = st->refb[t]; out[f++] = st->clip[t];
    }
#ifdef FEAT_V4
    {
        out[f++] = t >= 16 ? st->qbuf[(t-16) & 1023] : 127;
        out[f++] = t >= 32 ? st->qbuf[(t-32) & 1023] : 127;
        out[f++] = t >= 64 ? st->qbuf[(t-64) & 1023] : 127;
        int c8 = 0, c32 = 0;
        for (int k = 1; k <= 32; k++) if (t >= k && st->match[t-k] == 1) { c32++; if (k <= 8) c8++; }
        out[f++] = c8; out[f++] = c32;
        int md = 15;
        for (int k = 1; k <= 15; k++) {
            if (t >= k && st->match[t-k] == 1) { md = k; break; }
            if (t + k < L && st->match[t+k] == 1) { md = k; break; }
        }
        out[f++] = md;
        int i8 = 0, i32 = 0;
        for (int k = 1; k <= 32; k++) if (t >= k && st->indel[t-k] == 0) { i32++; if (k <= 8) i8++; }
        out[f++] = i8; out[f++] = i32;
        int n64 = t < 64 ? t : 64; if (n64 < 1) n64 = 1;
        double m64 = (double)st->sum64 / n64; double var64 = (double)st->sq64 / n64 - m64*m64; if (var64 < 0) var64 = 0;
        int b64 = (int)(sqrt(var64)*0.5); if (b64 > 15) b64 = 15; out[f++] = b64;
        int n256 = t < 256 ? t : 256; if (n256 < 1) n256 = 1;
        double m256 = (double)st->sum256 / n256; double var256 = (double)st->sq256 / n256 - m256*m256; if (var256 < 0) var256 = 0;
        int b256 = (int)(sqrt(var256)*0.5); if (b256 > 15) b256 = 15; out[f++] = b256;
        out[f++] = st->lo64c > 16 ? 16 : st->lo64c; out[f++] = st->hi64c > 16 ? 16 : st->hi64c;
        int rl = t > 0 ? (int)((int64_t)st->rlo_cnt * 15 / t) : 0; if (rl > 15) rl = 15;
        int rh = t > 0 ? (int)((int64_t)st->rhi_cnt * 15 / t) : 0; if (rh > 15) rh = 15;
        out[f++] = rl; out[f++] = rh;
    }
#endif
}

static inline void qstate_update(QState *st, uint8_t q) {
    const int t = st->t, L = st->L;
    const uint8_t *s = st->s;
    static const int Ks[8] = {2,4,8,16,32,64,128,256};
    for (int i = 0; i < 8; i++) {
        int K = Ks[i]; st->sum[i] += q;
        if (t + 1 > K) { int old = st->qbuf[(t + 1 - K - 1) & 1023]; st->sum[i] -= old; }
    }
    st->sq8 += (int64_t)q*q; if (t + 1 > 8) { int old = st->qbuf[(t + 1 - 8 - 1) & 1023]; st->sq8 -= (int64_t)old*old; }
    st->sq32 += (int64_t)q*q; if (t + 1 > 32) { int old = st->qbuf[(t + 1 - 32 - 1) & 1023]; st->sq32 -= (int64_t)old*old; }
    st->sum512 += q; if (t + 1 > 512) st->sum512 -= st->qbuf[(t + 1 - 512 - 1) & 1023];
    st->sum1024 += q; if (t + 1 > 1024) st->sum1024 -= st->qbuf[(t + 1 - 1024 - 1) & 1023];
    st->sum64 += q; st->sq64 += (int64_t)q*q; if (t + 1 > 64) { int old = st->qbuf[(t + 1 - 64 - 1) & 1023]; st->sum64 -= old; st->sq64 -= (int64_t)old*old; }
    st->sum256 += q; st->sq256 += (int64_t)q*q; if (t + 1 > 256) { int old = st->qbuf[(t + 1 - 256 - 1) & 1023]; st->sum256 -= old; st->sq256 -= (int64_t)old*old; }
    st->lo64c += (q < 10); st->hi64c += (q > 40);
    if (t + 1 > 64) { int old = st->qbuf[(t + 1 - 64 - 1) & 1023]; st->lo64c -= (old < 10); st->hi64c -= (old > 40); }
    st->rlo_cnt += (q < 10); st->rhi_cnt += (q > 40);
    st->rsq += (int64_t)q*q;
    st->rsum += q;
    if (st->f64cnt < 64) { st->f64sum += q; st->f64cnt++; }
    int dd = 0; if (t > 0) { int prev = st->qbuf[(t-1) & 1023]; dd = (int)q - prev; if (dd < 0) dd = -dd; }
    for (int k = 15; k >= 1; k--) st->dhist[k] = st->dhist[k-1]; st->dhist[0] = (uint8_t)dd;
    for (int k = 63; k >= 1; k--) { st->c90h[k] = st->c90h[k-1]; st->c50h[k] = st->c50h[k-1]; }
    st->c90h[0] = (q == 90) ? 1 : 0; st->c50h[0] = (q == 50) ? 1 : 0;
    if (q == 90) st->last90 = t; if (q == 50) st->last50 = t; if (q < 10) st->lastdip = t;
    if (t > 0 && q == st->qbuf[(t-1) & 1023]) { st->qrun++; if (st->qrun > 9) st->qrun = 9; } else st->qrun = 1;
    for (int k = 11; k >= 1; k--) st->qh[k] = st->qh[k-1]; st->qh[0] = q;
    st->qbuf[t & 1023] = q;
    st->e8 += ((float)q - st->e8) * 0.125f; st->e32 += ((float)q - st->e32) * 0.03125f; st->e128 += ((float)q - st->e128) * 0.0078125f;
    if (q < st->rmn) st->rmn = q; if (q > st->rmx) st->rmx = q;
    int sp2 = t>=2?s[t-2]:4, sp1 = t>=1?s[t-1]:4, sn1 = t+1<L?s[t+1]:4, sn2 = t+2<L?s[t+2]:4;
    int base = s[t];
    int k5 = (sp2<4&&sp1<4&&sn1<4&&sn2<4) ? ((((sp2*4+sp1)*4+base)*4+sn1)*4+sn2) : 1024;
    int sp3 = t>=3?s[t-3]:4, sn3 = t+3<L?s[t+3]:4;
    int k7 = 4096;
    if (sp3<4&&sp2<4&&sp1<4&&sn1<4&&sn2<4&&sn3<4) {
        uint64_t code = sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base; code = code*4+sn1; code = code*4+sn2; code = code*4+sn3;
        k7 = (int)(((code * 2654435761ULL) >> 16) & 4095);
    }
    int k3 = (sp1<4&&sn1<4) ? ((sp1*4+base)*4+sn1) : 64;
    st->as5[k5] += q; st->ac5[k5]++; st->as7[k7] += q; st->ac7[k7]++;
    { int hb = b2_bucket_hp(st->hp_run); int bh = base*14 + hb; st->as3[k3] += q; st->ac3[k3]++; st->asbh[bh] += q; st->acbh[bh]++; }
    st->hp_prev2 = st->hp_prev; st->hp_prev = st->hp_run; if (st->hp_prev > 9) st->hp_prev = 9;
    if (t + 1 < L && s[t+1] == base) st->hp_run++; else st->hp_run = (t + 1 < L) ? 1 : 0;
    st->t = t + 1;
}
#endif
