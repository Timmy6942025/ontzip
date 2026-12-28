#ifndef FEATSTATE_H
#define FEATSTATE_H
#include <stdint.h>
#include <string.h>
#include <math.h>

// FQZ7 feature set: first 87 features are bit-identical to FQZ6 FEAT_SEQ3;
// features 87..117 are new candidates (sequence context, homopolymer, quality
// history, position, channel, adaptive confidence, match model).
#define NFEAT 160

typedef struct {
    int L, t, ch, K;
    const uint8_t *s;
    uint8_t qh[16];
    uint8_t qbuf[256];
    uint8_t dhist[16];
    uint8_t c88hist[128];
    int c88_32, c88_128;
    int qrun;
    int last88;
    int64_t sum[8]; // K = 2,4,8,16,32,64,128,256
    int64_t sq8, sq32, sq64;
    int64_t rsum;
    int64_t f64sum; int f64cnt;
    double e8, e32, e128;
    double rsum_d, rsq_d;
    int hp_run;
    int hp_prev, hp_prev2;
    int prev_hp_base;
    int gc2, gc4, gc8, gc16, gc32;
    int gc_p8, gc_p16;
    int32_t asum5[1025], acnt5[1025];
    int32_t asum5l[1025], acnt5l[1025];
    int32_t asum7[4097], acnt7[4097];
    int32_t asum3[65], acnt3[65];
    int32_t asum4l[257], acnt4l[257];
    int32_t mpos[4096];
    const float *gmean5, *gmean7;
    // cached codes computed in fs_compute, used by fs_update
    int k3c, k5c, k7c, k9c, k11c, k13c, k5lc, k5rc, k3lc, k3rc;
    int k6lc, k7lc, k9lc, k11lc, k4lc;
} FeatState;

static inline int fs_bucket_hp(int hp) {
    if (hp <= 8) return hp;
    if (hp <= 12) return 9;
    if (hp <= 20) return 10;
    if (hp <= 40) return 11;
    if (hp <= 80) return 12;
    return 13;
}

static inline int fs_log2i(int x) {
    return x > 0 ? (31 - __builtin_clz((unsigned)x)) : 0;
}

static inline int fs_is_gc(int b) { return b == 1 || b == 2; }

static inline void fs_init(FeatState *st, const uint8_t *s, int L, int ch, const float *g5, const float *g7, int last88_init, int K) {
    st->L = L; st->t = 0; st->ch = ch; st->K = K; st->s = s;
    memset(st->qh, K, sizeof(st->qh));
    memset(st->qbuf, 0, sizeof(st->qbuf));
    memset(st->dhist, 0, sizeof(st->dhist));
    memset(st->c88hist, 0, sizeof(st->c88hist));
    st->c88_32 = 0; st->c88_128 = 0;
    st->qrun = 0; st->last88 = last88_init;
    memset(st->sum, 0, sizeof(st->sum));
    st->sq8 = 0; st->sq32 = 0; st->sq64 = 0; st->rsum = 0;
    st->f64sum = 0; st->f64cnt = 0;
    st->e8 = 30.0; st->e32 = 30.0; st->e128 = 30.0;
    st->rsum_d = 0.0; st->rsq_d = 0.0;
    st->hp_run = 1; st->hp_prev = 0; st->hp_prev2 = 0; st->prev_hp_base = 4;
    memset(st->asum5, 0, sizeof(st->asum5)); memset(st->acnt5, 0, sizeof(st->acnt5));
    memset(st->asum5l, 0, sizeof(st->asum5l)); memset(st->acnt5l, 0, sizeof(st->acnt5l));
    memset(st->asum7, 0, sizeof(st->asum7)); memset(st->acnt7, 0, sizeof(st->acnt7));
    memset(st->mpos, 0, sizeof(st->mpos));
    memset(st->asum3, 0, sizeof(st->asum3)); memset(st->acnt3, 0, sizeof(st->acnt3));
    memset(st->asum4l, 0, sizeof(st->asum4l)); memset(st->acnt4l, 0, sizeof(st->acnt4l));
    st->gmean5 = g5; st->gmean7 = g7;
    // initial GC counts for window [max(-R,0), min(R,L))
    int c2 = 0, c4 = 0, c8 = 0, c16 = 0, c32 = 0;
    for (int j = 0; j < L; j++) {
        if (fs_is_gc(s[j])) {
            if (j < 2) c2++;
            if (j < 4) c4++;
            if (j < 8) c8++;
            if (j < 16) c16++;
            if (j < 32) c32++;
        }
        if (j >= 32) break;
    }
    st->gc2 = c2; st->gc4 = c4; st->gc8 = c8; st->gc16 = c16; st->gc32 = c32;
    st->gc_p8 = 0; st->gc_p16 = 0;
    st->k3c = st->k5c = st->k7c = st->k9c = st->k11c = st->k13c = 0;
    st->k5lc = st->k5rc = st->k3lc = st->k3rc = 0;
    st->k6lc = st->k7lc = st->k9lc = st->k11lc = 0; st->k4lc = 256;
}

static inline int fs_base(const FeatState *st, int j) {
    return (j >= 0 && j < st->L) ? st->s[j] : 4;
}

static inline int fs_median(const FeatState *st, int K) {
    int cnt = st->t < K ? st->t : K;
    if (cnt <= 0) return st->K;
    int v[32];
    for (int j = 0; j < cnt; j++) v[j] = st->qbuf[(st->t - 1 - j) & 255];
    for (int i = 1; i < cnt; i++) {
        int x = v[i], j = i - 1;
        while (j >= 0 && v[j] > x) { v[j + 1] = v[j]; j--; }
        v[j + 1] = x;
    }
    return v[cnt / 2];
}

static inline int fs_nchg(const FeatState *st, int K) {
    int cnt = st->t < K ? st->t : K;
    int ch = 0;
    for (int j = 0; j + 1 < cnt; j++) {
        int a = st->qbuf[(st->t - 1 - j) & 255];
        int b = st->qbuf[(st->t - 2 - j) & 255];
        if (a != b) ch++;
    }
    return ch;
}

static inline void fs_compute(FeatState *st, uint16_t *out) {
    const int t = st->t, L = st->L;
    const uint8_t *s = st->s;
    int f = 0;
    // q1..q12
    for (int k = 0; k < 12; k++) out[f++] = st->qh[k];
    // d1,d2,d3
    int d1 = (int)st->qh[0] - (int)st->qh[1] + 8; if (d1 < 0) d1 = 0; if (d1 > 16) d1 = 16;
    int d2 = (int)st->qh[1] - (int)st->qh[2] + 8; if (d2 < 0) d2 = 0; if (d2 > 16) d2 = 16;
    int d3 = (int)st->qh[2] - (int)st->qh[3] + 8; if (d3 < 0) d3 = 0; if (d3 > 16) d3 = 16;
    out[f++] = d1; out[f++] = d2; out[f++] = d3;
    // m2..m256
    static const int Ks[8] = {2,4,8,16,32,64,128,256};
    double mf[8];
    for (int i = 0; i < 8; i++) {
        int K = Ks[i];
        int cnt = t < K ? t : K; if (cnt < 1) cnt = 1;
        double mean = (double)st->sum[i] / cnt;
        mf[i] = mean;
        int b = (int)(mean * 0.5); if (b > 44) b = 44; if (b < 0) b = 0;
        out[f++] = b;
    }
    // s8, s32
    {
        int cnt8 = t < 8 ? t : 8; if (cnt8 < 1) cnt8 = 1;
        float m8f = (float)((double)st->sum[2] / cnt8);
        double var8 = (double)st->sq8 / cnt8 - (double)m8f * (double)m8f;
        if (var8 < 0) var8 = 0;
        int b8 = (int)(sqrt(var8) * 0.5); if (b8 > 15) b8 = 15;
        out[f++] = b8;
        int cnt32 = t < 32 ? t : 32; if (cnt32 < 1) cnt32 = 1;
        float m32f = (float)((double)st->sum[4] / cnt32);
        double var32 = (double)st->sq32 / cnt32 - (double)m32f * (double)m32f;
        if (var32 < 0) var32 = 0;
        int b32 = (int)(sqrt(var32) * 0.5); if (b32 > 15) b32 = 15;
        out[f++] = b32;
    }
    // rm
    {
        double rm = (t > 0) ? (double)st->rsum / t : 30.0;
        int b = (int)(rm * 0.5); if (b > 44) b = 44; if (b < 0) b = 0;
        out[f++] = b;
    }
    // min/max over last 8,16,32 (with K sentinel for missing)
    {
        static const int MK[3] = {8,16,32};
        for (int mi = 0; mi < 3; mi++) {
            int K = MK[mi];
            int mn = 255, mx = -1;
            for (int k = 1; k <= K; k++) {
                int v = (t >= k) ? st->qbuf[(t - k) & 255] : st->K;
                if (v < mn) mn = v;
                if (v > mx) mx = v;
            }
            out[f++] = mn; out[f++] = mx;
        }
    }
    // vol8, vol16
    {
        int s8 = 0, s16 = 0;
        for (int k = 0; k < 16; k++) {
            int v = st->dhist[k];
            s16 += v;
            if (k < 8) s8 += v;
        }
        int v8 = s8 / 8; if (v8 > 15) v8 = 15;
        int v16 = s16 / 16; if (v16 > 15) v16 = 15;
        out[f++] = v8; out[f++] = v16;
    }
    // c88_16, c88_64, d88
    {
        int c16 = 0, c64 = 0;
        for (int k = 0; k < 64; k++) {
            int v = st->c88hist[k];
            c64 += v;
            if (k < 16) c16 += v;
        }
        if (c16 > 15) c16 = 15;
        if (c64 > 15) c64 = 15;
        out[f++] = c16; out[f++] = c64;
        int dist = t - st->last88;
        if (dist > 15 || dist < 1) dist = 15;
        out[f++] = dist;
    }
    // tr1,tr2,tr3: m4-m16, m16-m64, m64-m256
    {
        float a = (float)mf[1], b = (float)mf[3];
        float v = (a - b) * 0.5f + 8.0f; if (v < 0) v = 0; if (v > 16) v = 16; out[f++] = (int)v;
        a = (float)mf[3]; b = (float)mf[5];
        v = (a - b) * 0.5f + 8.0f; if (v < 0) v = 0; if (v > 16) v = 16; out[f++] = (int)v;
        a = (float)mf[5]; b = (float)mf[7];
        v = (a - b) * 0.5f + 8.0f; if (v < 0) v = 0; if (v > 16) v = 16; out[f++] = (int)v;
    }
    // sequence features
    int sp1 = fs_base(st, t-1), sn1 = fs_base(st, t+1), sp2 = fs_base(st, t-2), sn2 = fs_base(st, t+2);
    int sp3 = fs_base(st, t-3), sn3 = fs_base(st, t+3), sp4 = fs_base(st, t-4), sn4 = fs_base(st, t+4);
    int base = s[t];
    out[f++] = base; out[f++] = sp1; out[f++] = sn1; out[f++] = sp2; out[f++] = sn2;
    // hp, hpn
    int hp = st->hp_run; if (hp > 9) hp = 9;
    int hpn = 0;
    if (t + 1 < L && s[t+1] == base) {
        int j = t + 2;
        while (j < L && s[j] == base && hpn < 9) { hpn++; j++; }
    }
    out[f++] = hp; out[f++] = hpn;
    // k3, k5, k7
    int k3 = (sp1 < 4 && sn1 < 4) ? ((sp1*4 + base)*4 + sn1) : 64;
    int k5 = (sp2 < 4 && sp1 < 4 && sn1 < 4 && sn2 < 4) ? ((((sp2*4+sp1)*4+base)*4+sn1)*4+sn2) : 1024;
    int k7 = 4096;
    if (sp3 < 4 && sp2 < 4 && sp1 < 4 && sn1 < 4 && sn2 < 4 && sn3 < 4) {
        uint64_t code = sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base;
        code = code*4+sn1; code = code*4+sn2; code = code*4+sn3;
        k7 = (int)(((code * 2654435761ULL) >> 16) & 4095);
    }
    out[f++] = k3; out[f++] = k5; out[f++] = k7;
    // gc16 (window +-8)
    out[f++] = st->gc8;
    // posb, endb, posb2, endb2, relb, lenb, lenb2
    int endpos = L - 1 - t;
    int l2t = fs_log2i(t), l2e = fs_log2i(endpos);
    int posb = (t < 16) ? t : 16 + (l2t < 24 ? l2t : 24);
    int endb = (endpos < 16) ? endpos : 16 + (l2e < 24 ? l2e : 24);
    int posb2 = (t < 32) ? t : 32 + (l2t < 8 ? l2t : 8);
    int endb2 = (endpos < 32) ? endpos : 32 + (l2e < 8 ? l2e : 8);
    int relb = (int)((int64_t)t * 10 / L); if (relb > 9) relb = 9;
    int lenb = fs_log2i(L); if (lenb > 20) lenb = 20;
    int lenb2 = L >> 10; if (lenb2 > 31) lenb2 = 31;
    out[f++] = posb; out[f++] = endb; out[f++] = posb2; out[f++] = endb2;
    out[f++] = relb; out[f++] = lenb; out[f++] = lenb2;
    // qrun
    out[f++] = st->qrun;
    // chb, chb2
    int chb = st->ch >> 5; if (chb > 15) chb = 15;
    int cx = st->ch + 1;
    int cxk = fs_log2i(cx);
    int chb2 = (cx * cx >= (1 << (2 * cxk + 1))) ? (2 * cxk + 1) : (2 * cxk);
    if (chb2 > 31) chb2 = 31;
    out[f++] = chb; out[f++] = chb2;
    // f64
    {
        int cnt64 = t < 64 ? t : 64;
        double f64 = (cnt64 > 0) ? (double)st->rsum / cnt64 : 30.0;
        int b = (int)(f64 * 0.5); if (b > 44) b = 44; if (b < 0) b = 0;
        out[f++] = b;
    }
    // ema8, ema32, ema128
    {
        int b8 = (int)(st->e8 * 0.5); if (b8 > 44) b8 = 44;
        int b32 = (int)(st->e32 * 0.5); if (b32 > 44) b32 = 44;
        int b128 = (int)(st->e128 * 0.5); if (b128 > 44) b128 = 44;
        out[f++] = b8; out[f++] = b32; out[f++] = b128;
    }
    // rstd
    {
        int b = 0;
        if (t > 0) {
            double mean = st->rsum_d / t;
            double var = st->rsq_d / t - mean * mean;
            if (var < 0) var = 0;
            b = (int)(sqrt(var) * 0.5); if (b > 15) b = 15;
        }
        out[f++] = b;
    }
    // k5a, k7a, k5g, k7g
    {
        double v5 = ((double)st->asum5[k5] + (double)st->gmean5[k5] * 4.0) / ((double)st->acnt5[k5] + 4.0);
        double v7 = ((double)st->asum7[k7] + (double)st->gmean7[k7] * 4.0) / ((double)st->acnt7[k7] + 4.0);
        int b5 = (int)(v5 * 0.5); if (b5 > 44) b5 = 44; if (b5 < 0) b5 = 0;
        int b7 = (int)(v7 * 0.5); if (b7 > 44) b7 = 44; if (b7 < 0) b7 = 0;
        int g5 = (int)(st->gmean5[k5] * 0.5); if (g5 > 44) g5 = 44;
        int g7 = (int)(st->gmean7[k7] * 0.5); if (g7 > 44) g7 = 44;
        out[f++] = b5; out[f++] = b7; out[f++] = g5; out[f++] = g7;
    }
    // k9
    int k9 = 16384;
    if (sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4 && sn1 < 4 && sn2 < 4 && sn3 < 4 && sn4 < 4) {
        uint64_t code = sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base;
        code = code*4+sn1; code = code*4+sn2; code = code*4+sn3; code = code*4+sn4;
        k9 = (int)(((code * 2654435761ULL) >> 16) & 16383);
    }
    out[f++] = k9;
    // hpl, hpnl
    {
        int hpl = fs_bucket_hp(st->hp_run);
        int hpn_mk = 0;
        if (t + 1 < L && s[t+1] == base) {
            int j = t + 1;
            while (j < L && s[j] == base) { hpn_mk++; j++; }
        }
        int hpnl = fs_bucket_hp(hpn_mk);
        out[f++] = hpl; out[f++] = hpnl;
    }
    // seq3 features
    int sp5 = fs_base(st, t-5), sn5 = fs_base(st, t+5);
    int sp6 = fs_base(st, t-6), sn6 = fs_base(st, t+6);
    int sp7 = fs_base(st, t-7), sn7 = fs_base(st, t+7);
    out[f++] = sp3; out[f++] = sn3; out[f++] = sp4; out[f++] = sn4;
    out[f++] = sp5; out[f++] = sn5;
    out[f++] = st->hp_prev;
    out[f++] = st->gc4;
    out[f++] = sp6; out[f++] = sn6; out[f++] = sp7; out[f++] = sn7;
    out[f++] = st->hp_prev2;
    out[f++] = st->gc2;

    // ===== FQZ7 new features (87..117) =====
    // k11 (t-5..t+5), k13 (t-6..t+6), k9b (second hash of k9)
    int k11 = 16384, k13 = 16384, k9b = 16384;
    if (sp5 < 4 && sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4 && sn1 < 4 && sn2 < 4 && sn3 < 4 && sn4 < 4 && sn5 < 4) {
        uint64_t code = sp5; code = code*4+sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base;
        code = code*4+sn1; code = code*4+sn2; code = code*4+sn3; code = code*4+sn4; code = code*4+sn5;
        k11 = (int)(((code * 0x9E3779B97F4A7C15ULL) >> 48) & 16383);
    }
    if (sp6 < 4 && sp5 < 4 && sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4 && sn1 < 4 && sn2 < 4 && sn3 < 4 && sn4 < 4 && sn5 < 4 && sn6 < 4) {
        uint64_t code = sp6; code = code*4+sp5; code = code*4+sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base;
        code = code*4+sn1; code = code*4+sn2; code = code*4+sn3; code = code*4+sn4; code = code*4+sn5; code = code*4+sn6;
        k13 = (int)(((code * 0x9E3779B97F4A7C15ULL) >> 48) & 16383);
    }
    if (sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4 && sn1 < 4 && sn2 < 4 && sn3 < 4 && sn4 < 4) {
        uint64_t code = sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base;
        code = code*4+sn1; code = code*4+sn2; code = code*4+sn3; code = code*4+sn4;
        k9b = (int)(((code * 0x9E3779B97F4A7C15ULL) >> 48) & 16383);
    }
    out[f++] = k11; out[f++] = k13; out[f++] = k9b;
    // k5l (t-5..t-1), k5r (t+1..t+5)
    int k5l = 1024, k5r = 1024;
    if (sp5 < 4 && sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4) {
        k5l = ((((sp5*4+sp4)*4+sp3)*4+sp2)*4+sp1);
    }
    if (sn1 < 4 && sn2 < 4 && sn3 < 4 && sn4 < 4 && sn5 < 4) {
        k5r = ((((sn1*4+sn2)*4+sn3)*4+sn4)*4+sn5);
    }
    out[f++] = k5l; out[f++] = k5r;
    // k3l (t-3..t-1), k3r (t+1..t+3)
    int k3l = (sp3 < 4 && sp2 < 4 && sp1 < 4) ? ((sp3*4+sp2)*4+sp1) : 64;
    int k3r = (sn1 < 4 && sn2 < 4 && sn3 < 4) ? ((sn1*4+sn2)*4+sn3) : 64;
    out[f++] = k3l; out[f++] = k3r;
    // gc32 (+-16), gc64 (+-32)
    out[f++] = st->gc16; out[f++] = st->gc32;
    // next_hp_len, next_hp_base, prev_hp_base
    {
        int j = t + 1;
        int lim = t + 82;
        while (j < L && j < lim && s[j] == base) j++;
        int nhl = 0, nhb = 4;
        if (j < L && j < lim) {
            nhb = s[j];
            int k = j;
            while (k < L && s[k] == nhb && (k - j) < 82) k++;
            nhl = fs_bucket_hp(k - j);
        }
        out[f++] = nhl; out[f++] = nhb; out[f++] = st->prev_hp_base;
    }
    // q13..q16
    out[f++] = st->qh[12]; out[f++] = st->qh[13]; out[f++] = st->qh[14]; out[f++] = st->qh[15];
    // med8, med16
    out[f++] = fs_median(st, 8); out[f++] = fs_median(st, 16);
    // nchg8, nchg16
    out[f++] = fs_nchg(st, 8); out[f++] = fs_nchg(st, 16);
    // s64
    {
        int cnt = t < 64 ? t : 64; if (cnt < 1) cnt = 1;
        double mean = (double)st->sum[5] / cnt;
        double var = (double)st->sq64 / cnt - mean * mean;
        if (var < 0) var = 0;
        int b = (int)(sqrt(var) * 0.5); if (b > 15) b = 15;
        out[f++] = b;
    }
    // c88_8
    {
        int c8 = 0;
        for (int k = 0; k < 8; k++) c8 += st->c88hist[k];
        if (c8 > 8) c8 = 8;
        out[f++] = c8;
    }
    // posb3, endb3, relb2, ch_exact, lenb3
    {
        int p3 = (t < 64) ? t : 64 + ((l2t - 6) < 8 ? (l2t - 6) : 8);
        int e3 = (endpos < 64) ? endpos : 64 + ((l2e - 6) < 8 ? (l2e - 6) : 8);
        int rel2 = (int)((int64_t)t * 20 / L); if (rel2 > 19) rel2 = 19;
        int chex = st->ch; if (chex > 512) chex = 512;
        int lb3 = L >> 8; if (lb3 > 255) lb3 = 255;
        out[f++] = p3; out[f++] = e3; out[f++] = rel2; out[f++] = chex; out[f++] = lb3;
    }
    // k5c, k7c (adaptive count confidence)
    {
        int c5 = st->acnt5[k5], c7 = st->acnt7[k7];
        int b5 = c5 == 0 ? 0 : 1 + fs_log2i(c5); if (b5 > 15) b5 = 15;
        int b7 = c7 == 0 ? 0 : 1 + fs_log2i(c7); if (b7 > 15) b7 = 15;
        out[f++] = b5; out[f++] = b7;
    }
    // match7_q, match7_d
    {
        int mq = st->K, md = 15;
        if (k7 < 4096) {
            int p = st->mpos[k7];
            if (p > 0) {
                int prev_t = p - 1;
                int dist = t - prev_t;
                if (dist >= 1 && dist < 256) {
                    mq = st->qbuf[prev_t & 255];
                    md = dist < 15 ? dist : 15;
                }
            }
        }
        out[f++] = mq; out[f++] = md;
    }
    // ===== FQZ7b past-context features (118..125) =====
    int k6l = 4096, k7l = 4096, k9l = 4096, k11l = 4096;
    if (sp6 < 4 && sp5 < 4 && sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4) {
        k6l = (((((sp6*4+sp5)*4+sp4)*4+sp3)*4+sp2)*4+sp1);
    }
    if (sp7 < 4 && sp6 < 4 && sp5 < 4 && sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4) {
        uint64_t code = sp7; code = code*4+sp6; code = code*4+sp5; code = code*4+sp4;
        code = code*4+sp3; code = code*4+sp2; code = code*4+sp1;
        k7l = (int)(((code * 2654435761ULL) >> 16) & 4095);
    }
    int sp8 = fs_base(st, t-8), sp9 = fs_base(st, t-9);
    if (sp9 < 4 && sp8 < 4 && sp7 < 4 && sp6 < 4 && sp5 < 4 && sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4) {
        uint64_t code = sp9; code = code*4+sp8; code = code*4+sp7; code = code*4+sp6; code = code*4+sp5;
        code = code*4+sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1;
        k9l = (int)(((code * 0x9E3779B97F4A7C15ULL) >> 48) & 4095);
    }
    int sp10 = fs_base(st, t-10), sp11 = fs_base(st, t-11);
    if (sp11 < 4 && sp10 < 4 && sp9 < 4 && sp8 < 4 && sp7 < 4 && sp6 < 4 && sp5 < 4 && sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4) {
        uint64_t code = sp11; code = code*4+sp10; code = code*4+sp9; code = code*4+sp8; code = code*4+sp7; code = code*4+sp6;
        code = code*4+sp5; code = code*4+sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1;
        k11l = (int)(((code * 0x9E3779B97F4A7C15ULL) >> 48) & 4095);
    }
    out[f++] = k6l; out[f++] = k7l; out[f++] = k9l; out[f++] = k11l;
    {
        double v = ((double)st->asum5l[k5l] + 30.0 * 4.0) / ((double)st->acnt5l[k5l] + 4.0);
        int b = (int)(v * 0.5); if (b > 44) b = 44; if (b < 0) b = 0;
        int c = st->acnt5l[k5l];
        int bc = c == 0 ? 0 : 1 + fs_log2i(c); if (bc > 15) bc = 15;
        out[f++] = b; out[f++] = bc;
    }
    out[f++] = st->gc_p8; out[f++] = st->gc_p16;
    // ===== FQZ7c joint features (126..133) =====
    {
        int q1v = st->qh[0];
        out[f++] = q1v * 4 + base;
        int q1q2 = 4096;
        if (q1v < st->K && st->qh[1] < st->K) {
            uint64_t code = (uint64_t)q1v * (uint64_t)(st->K + 1) + (uint64_t)st->qh[1];
            q1q2 = (int)(((code * 2654435761ULL) >> 16) & 4095);
        }
        out[f++] = q1q2;
        out[f++] = q1v * 10 + hp;
        out[f++] = d1 * 4 + base;
        out[f++] = q1v * 5 + sp1;
        out[f++] = q1v * 5 + sn1;
        int k4l = 256;
        if (sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4) {
            k4l = ((sp4*4+sp3)*4+sp2)*4+sp1;
        }
        out[f++] = k4l;
        out[f++] = base * 14 + fs_bucket_hp(st->hp_run);
    }
    // ===== FQZ8 new features (134..156) =====
    int k11h = 65535, k13h = 65535, k9bh = 65535;
    if (sp5 < 4 && sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4 && sn1 < 4 && sn2 < 4 && sn3 < 4 && sn4 < 4 && sn5 < 4) {
        uint64_t code = sp5; code = code*4+sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base;
        code = code*4+sn1; code = code*4+sn2; code = code*4+sn3; code = code*4+sn4; code = code*4+sn5;
        k11h = (int)(((code * 0x9E3779B97F4A7C15ULL) >> 48) & 65535);
    }
    if (sp6 < 4 && sp5 < 4 && sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4 && sn1 < 4 && sn2 < 4 && sn3 < 4 && sn4 < 4 && sn5 < 4 && sn6 < 4) {
        uint64_t code = sp6; code = code*4+sp5; code = code*4+sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base;
        code = code*4+sn1; code = code*4+sn2; code = code*4+sn3; code = code*4+sn4; code = code*4+sn5; code = code*4+sn6;
        k13h = (int)(((code * 0x9E3779B97F4A7C15ULL) >> 48) & 65535);
    }
    if (sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4 && sn1 < 4 && sn2 < 4 && sn3 < 4 && sn4 < 4) {
        uint64_t code = sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base;
        code = code*4+sn1; code = code*4+sn2; code = code*4+sn3; code = code*4+sn4;
        k9bh = (int)(((code * 0x9E3779B97F4A7C15ULL) >> 48) & 65535);
    }
    out[f++] = k11h; out[f++] = k13h; out[f++] = k9bh;
    {
        int cnt = st->hp_run - 1; if (cnt > 32) cnt = 32;
        int qm = 45, qmin = 45, qstart = st->K;
        if (cnt > 0) {
            int sum = 0, mn = 255;
            for (int j = 0; j < cnt; j++) {
                int v = st->qbuf[(t - 1 - j) & 255];
                sum += v; if (v < mn) mn = v;
            }
            qm = (int)((double)sum / cnt * 0.5); if (qm > 44) qm = 44; if (qm < 0) qm = 0;
            qmin = (int)(mn * 0.5); if (qmin > 44) qmin = 44;
            qstart = st->qbuf[(t - st->hp_run + 1) & 255];
        }
        out[f++] = qm; out[f++] = qmin; out[f++] = qstart;
    }
    {
        double v3 = ((double)st->asum3[k3] + 30.0 * 4.0) / ((double)st->acnt3[k3] + 4.0);
        int b3 = (int)(v3 * 0.5); if (b3 > 44) b3 = 44; if (b3 < 0) b3 = 0;
        out[f++] = b3;
        int k4l2 = 256;
        if (sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4) k4l2 = ((sp4*4+sp3)*4+sp2)*4+sp1;
        st->k4lc = k4l2;
        double v4 = ((double)st->asum4l[k4l2] + 30.0 * 4.0) / ((double)st->acnt4l[k4l2] + 4.0);
        int b4 = (int)(v4 * 0.5); if (b4 > 44) b4 = 44; if (b4 < 0) b4 = 0;
        out[f++] = b4;
    }
    {
        int c32 = st->c88_32; if (c32 > 32) c32 = 32;
        int c128 = st->c88_128 >> 3; if (c128 > 16) c128 = 16;
        out[f++] = c32; out[f++] = c128;
    }
    {
        int q1v = st->qh[0], q2v = st->qh[1];
        out[f++] = q2v * 4 + base;
        out[f++] = q1v * 5 + sp2;
        out[f++] = q1v * 5 + sn2;
    }
    {
        int sp8 = fs_base(st, t-8), sn8 = fs_base(st, t+8);
        int sp9 = fs_base(st, t-9), sn9 = fs_base(st, t+9);
        int sp10 = fs_base(st, t-10), sn10 = fs_base(st, t+10);
        int sp11 = fs_base(st, t-11), sn11 = fs_base(st, t+11);
        int sp12 = fs_base(st, t-12), sn12 = fs_base(st, t+12);
        out[f++] = sp8; out[f++] = sn8; out[f++] = sp9; out[f++] = sn9;
        out[f++] = sp10; out[f++] = sn10; out[f++] = sp11; out[f++] = sn11;
        out[f++] = sp12; out[f++] = sn12;
    }
    // ===== FQZ8b replacement features (157..159) =====
    {
        int q1v = st->qh[0], q2v = st->qh[1];
        out[f++] = q1v * (st->K + 1) + q2v;
        int k9h = 65535;
        if (sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4 && sn1 < 4 && sn2 < 4 && sn3 < 4 && sn4 < 4) {
            uint64_t code = sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base;
            code = code*4+sn1; code = code*4+sn2; code = code*4+sn3; code = code*4+sn4;
            k9h = (int)(((code * 2654435761ULL) >> 16) & 65535);
        }
        out[f++] = k9h;
        int k7e = 16384;
        if (sp3 < 4 && sp2 < 4 && sp1 < 4 && sn1 < 4 && sn2 < 4 && sn3 < 4) {
            k7e = ((((((sp3*4+sp2)*4+sp1)*4+base)*4+sn1)*4+sn2)*4+sn3);
        }
        out[f++] = k7e;
    }
    // cache codes for fs_update
    st->k3c = k3; st->k5c = k5; st->k7c = k7; st->k9c = k9;
    st->k11c = k11; st->k13c = k13; st->k5lc = k5l; st->k5rc = k5r;
    st->k3lc = k3l; st->k3rc = k3r;
    st->k6lc = k6l; st->k7lc = k7l; st->k9lc = k9l; st->k11lc = k11l;
}

static inline void fs_update(FeatState *st, uint8_t q) {
    const int t = st->t, L = st->L;
    const uint8_t *s = st->s;
    static const int Ks[8] = {2,4,8,16,32,64,128,256};
    for (int i = 0; i < 8; i++) {
        int K = Ks[i];
        st->sum[i] += q;
        if (t + 1 > K) {
            int old = st->qbuf[(t + 1 - K - 1) & 255];
            st->sum[i] -= old;
        }
    }
    st->sq8 += (int64_t)q * q;
    if (t + 1 > 8) { int old = st->qbuf[(t + 1 - 8 - 1) & 255]; st->sq8 -= (int64_t)old * old; }
    st->sq32 += (int64_t)q * q;
    if (t + 1 > 32) { int old = st->qbuf[(t + 1 - 32 - 1) & 255]; st->sq32 -= (int64_t)old * old; }
    st->sq64 += (int64_t)q * q;
    if (t + 1 > 64) { int old = st->qbuf[(t + 1 - 64 - 1) & 255]; st->sq64 -= (int64_t)old * old; }
    st->rsum += q;
    if (st->f64cnt < 64) { st->f64sum += q; st->f64cnt++; }
    int d = 0;
    if (t > 0) { int prev = st->qbuf[(t - 1) & 255]; d = (int)q - prev; if (d < 0) d = -d; }
    for (int k = 15; k >= 1; k--) st->dhist[k] = st->dhist[k-1];
    st->dhist[0] = (uint8_t)d;
    int out32 = st->c88hist[31], out128 = st->c88hist[127];
    for (int k = 127; k >= 1; k--) st->c88hist[k] = st->c88hist[k-1];
    int ismax = (q == st->K - 1) ? 1 : 0;
    st->c88hist[0] = (uint8_t)ismax;
    st->c88_32 += ismax - out32;
    st->c88_128 += ismax - out128;
    if (q == st->K - 1) st->last88 = t;
    if (t > 0 && q == st->qbuf[(t - 1) & 255]) {
        st->qrun = st->qrun + 1; if (st->qrun > 9) st->qrun = 9;
    } else {
        st->qrun = 1;
    }
    for (int k = 15; k >= 1; k--) st->qh[k] = st->qh[k-1];
    st->qh[0] = q;
    st->qbuf[t & 255] = q;
    st->e8 += ((double)q - st->e8) / 8.0;
    st->e32 += ((double)q - st->e32) / 32.0;
    st->e128 += ((double)q - st->e128) / 128.0;
    st->rsum_d += q; st->rsq_d += (double)q * q;
    // adaptive tables using cached codes
    int k5 = st->k5c, k7 = st->k7c;
    st->asum5[k5] += q; st->acnt5[k5]++;
    st->asum7[k7] += q; st->acnt7[k7]++;
    st->asum5l[st->k5lc] += q; st->acnt5l[st->k5lc]++;
    st->asum3[st->k3c] += q; st->acnt3[st->k3c]++;
    st->asum4l[st->k4lc] += q; st->acnt4l[st->k4lc]++;
    if (k7 < 4096) st->mpos[k7] = t + 1;
    if (fs_is_gc(s[t])) { st->gc_p8++; st->gc_p16++; }
    if (t - 8 >= 0 && fs_is_gc(s[t-8])) st->gc_p8--;
    if (t - 16 >= 0 && fs_is_gc(s[t-16])) st->gc_p16--;
    // GC sliding windows: [t-R, t+R) -> [t+1-R, t+1+R)
    int base = s[t];
    if (t - 2 >= 0 && fs_is_gc(s[t-2])) st->gc2--;
    if (t + 2 < L && fs_is_gc(s[t+2])) st->gc2++;
    if (t - 4 >= 0 && fs_is_gc(s[t-4])) st->gc4--;
    if (t + 4 < L && fs_is_gc(s[t+4])) st->gc4++;
    if (t - 8 >= 0 && fs_is_gc(s[t-8])) st->gc8--;
    if (t + 8 < L && fs_is_gc(s[t+8])) st->gc8++;
    if (t - 16 >= 0 && fs_is_gc(s[t-16])) st->gc16--;
    if (t + 16 < L && fs_is_gc(s[t+16])) st->gc16++;
    if (t - 32 >= 0 && fs_is_gc(s[t-32])) st->gc32--;
    if (t + 32 < L && fs_is_gc(s[t+32])) st->gc32++;
    // hp_prev/hp_prev2 and prev_hp_base
    st->hp_prev2 = st->hp_prev;
    st->hp_prev = st->hp_run; if (st->hp_prev > 9) st->hp_prev = 9;
    if (t + 1 < L && s[t+1] == base) {
        st->hp_run = st->hp_run + 1;
    } else {
        if (t + 1 < L) st->prev_hp_base = base;
        st->hp_run = (t + 1 < L) ? 1 : 0;
    }
    st->t = t + 1;
}
#endif
