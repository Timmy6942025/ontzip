#ifndef FEATSTATE_H
#define FEATSTATE_H
#include <stdint.h>
#include <string.h>
#include <math.h>

#define NFEAT 87

typedef struct {
    int L, t, ch, K;
    const uint8_t *s;
    uint8_t qh[12];
    uint8_t qbuf[256];
    uint8_t dhist[16];
    uint8_t c88hist[64];
    int qrun;
    int last88;
    int64_t sum[8]; // K = 2,4,8,16,32,64,128,256
    int64_t sq8, sq32;
    int64_t rsum;
    int64_t f64sum; int f64cnt;
    double e8, e32, e128;
    double rsum_d, rsq_d;
    int hp_run;
    int hp_prev, hp_prev2;
    int32_t asum5[1025], acnt5[1025];
    int32_t asum7[4097], acnt7[4097];
    const float *gmean5, *gmean7;
} FeatState;

static inline int fs_bucket_hp(int hp) {
    if (hp <= 8) return hp;
    if (hp <= 12) return 9;
    if (hp <= 20) return 10;
    if (hp <= 40) return 11;
    if (hp <= 80) return 12;
    return 13;
}

static inline void fs_init(FeatState *st, const uint8_t *s, int L, int ch, const float *g5, const float *g7, int last88_init, int K) {
    st->L = L; st->t = 0; st->ch = ch; st->K = K; st->s = s;
    memset(st->qh, K, sizeof(st->qh));
    memset(st->qbuf, 0, sizeof(st->qbuf));
    memset(st->dhist, 0, sizeof(st->dhist));
    memset(st->c88hist, 0, sizeof(st->c88hist));
    st->qrun = 0; st->last88 = last88_init;
    memset(st->sum, 0, sizeof(st->sum));
    st->sq8 = 0; st->sq32 = 0; st->rsum = 0;
    st->f64sum = 0; st->f64cnt = 0;
    st->e8 = 30.0; st->e32 = 30.0; st->e128 = 30.0;
    st->rsum_d = 0.0; st->rsq_d = 0.0;
    st->hp_run = 1; st->hp_prev = 0; st->hp_prev2 = 0;
    memset(st->asum5, 0, sizeof(st->asum5)); memset(st->acnt5, 0, sizeof(st->acnt5));
    memset(st->asum7, 0, sizeof(st->asum7)); memset(st->acnt7, 0, sizeof(st->acnt7));
    st->gmean5 = g5; st->gmean7 = g7;
}

static inline int fs_base(const FeatState *st, int j) {
    return (j >= 0 && j < st->L) ? st->s[j] : 4;
}

static inline void fs_compute(const FeatState *st, uint16_t *out) {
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
    // min/max over last 8,16,32 (with 89 sentinel for missing)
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
    // hp, hpn (Python definitions)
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
    // gc16: s[max(t-8,0)..min(t+8,L)-1]
    int gc = 0;
    {
        int lo = t - 8; if (lo < 0) lo = 0;
        int hi = t + 8; if (hi > L) hi = L;
        for (int j = lo; j < hi; j++) { int b = s[j]; if (b == 1 || b == 2) gc++; }
    }
    out[f++] = gc;
    // posb, endb, posb2, endb2, relb, lenb, lenb2
    int endpos = L - 1 - t;
    int posb = (t < 16) ? t : 16 + ((int)log2((double)t) < 24 ? (int)log2((double)t) : 24);
    int endb = (endpos < 16) ? endpos : 16 + ((int)log2((double)endpos) < 24 ? (int)log2((double)endpos) : 24);
    int posb2 = (t < 32) ? t : 32 + ((int)log2((double)t) < 8 ? (int)log2((double)t) : 8);
    int endb2 = (endpos < 32) ? endpos : 32 + ((int)log2((double)endpos) < 8 ? (int)log2((double)endpos) : 8);
    int relb = (int)((int64_t)t * 10 / L); if (relb > 9) relb = 9;
    int lenb = (int)log2((double)L); if (lenb > 20) lenb = 20;
    int lenb2 = L >> 10; if (lenb2 > 31) lenb2 = 31;
    out[f++] = posb; out[f++] = endb; out[f++] = posb2; out[f++] = endb2;
    out[f++] = relb; out[f++] = lenb; out[f++] = lenb2;
    // qrun
    out[f++] = st->qrun;
    // chb, chb2
    int chb = st->ch >> 5; if (chb > 15) chb = 15;
    int chb2 = (int)(log2((double)(st->ch + 1)) * 2.0); if (chb2 > 31) chb2 = 31;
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
    {
        int k9 = 16384;
        if (sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4 && sn1 < 4 && sn2 < 4 && sn3 < 4 && sn4 < 4) {
            uint64_t code = sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base;
            code = code*4+sn1; code = code*4+sn2; code = code*4+sn3; code = code*4+sn4;
            k9 = (int)(((code * 2654435761ULL) >> 16) & 16383);
        }
        out[f++] = k9;
    }
    // hpl, hpnl (mkfeats.c definitions)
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
    {
        int gc8 = 0;
        int lo = t - 4; if (lo < 0) lo = 0;
        int hi = t + 4; if (hi > L) hi = L;
        for (int j = lo; j < hi; j++) { int b = s[j]; if (b == 1 || b == 2) gc8++; }
        out[f++] = gc8;
    }
    out[f++] = sp6; out[f++] = sn6; out[f++] = sp7; out[f++] = sn7;
    out[f++] = st->hp_prev2;
    {
        int gc4 = 0;
        int lo = t - 2; if (lo < 0) lo = 0;
        int hi = t + 2; if (hi > L) hi = L;
        for (int j = lo; j < hi; j++) { int b = s[j]; if (b == 1 || b == 2) gc4++; }
        out[f++] = gc4;
    }
}

static inline void fs_update(FeatState *st, uint8_t q) {
    const int t = st->t, L = st->L;
    const uint8_t *s = st->s;
    // update sums: add q[t] to windows for next position t+1
    // window for K at next position t+1 is q[max(t+1-K,0)..t]
    static const int Ks[8] = {2,4,8,16,32,64,128,256};
    for (int i = 0; i < 8; i++) {
        int K = Ks[i];
        st->sum[i] += q;
        if (t + 1 > K) {
            int old = st->qbuf[(t + 1 - K - 1) & 255]; // q[t-K]
            st->sum[i] -= old;
        }
    }
    // sq8/sq32: window q[max(t+1-K,0)..t]
    st->sq8 += (int64_t)q * q;
    if (t + 1 > 8) { int old = st->qbuf[(t + 1 - 8 - 1) & 255]; st->sq8 -= (int64_t)old * old; }
    st->sq32 += (int64_t)q * q;
    if (t + 1 > 32) { int old = st->qbuf[(t + 1 - 32 - 1) & 255]; st->sq32 -= (int64_t)old * old; }
    st->rsum += q;
    if (st->f64cnt < 64) { st->f64sum += q; st->f64cnt++; }
    // d = |q - q[t-1]| if t>0 else 0
    int d = 0;
    if (t > 0) { int prev = st->qbuf[(t - 1) & 255]; d = (int)q - prev; if (d < 0) d = -d; }
    // shift dhist: dhist[0] = d[t], dhist[k] = d[t-k]
    for (int k = 15; k >= 1; k--) st->dhist[k] = st->dhist[k-1];
    st->dhist[0] = (uint8_t)d;
    // shift c88hist
    for (int k = 63; k >= 1; k--) st->c88hist[k] = st->c88hist[k-1];
    st->c88hist[0] = (q == st->K - 1) ? 1 : 0;
    if (q == st->K - 1) st->last88 = t;
    // qrun for next position: run length of identical q ending at t, capped 9
    if (t > 0 && q == st->qbuf[(t - 1) & 255]) {
        st->qrun = st->qrun + 1; if (st->qrun > 9) st->qrun = 9;
    } else {
        st->qrun = 1;
    }
    // qh shift
    for (int k = 11; k >= 1; k--) st->qh[k] = st->qh[k-1];
    st->qh[0] = q;
    // qbuf
    st->qbuf[t & 255] = q;
    // ema
    st->e8 += ((double)q - st->e8) / 8.0;
    st->e32 += ((double)q - st->e32) / 32.0;
    st->e128 += ((double)q - st->e128) / 128.0;
    // rstd
    st->rsum_d += q; st->rsq_d += (double)q * q;
    // adaptive tables: need k5/k7 at position t
    int sp2 = fs_base(st, t-2), sp1 = fs_base(st, t-1), sn1 = fs_base(st, t+1), sn2 = fs_base(st, t+2);
    int base = s[t];
    int k5 = (sp2 < 4 && sp1 < 4 && sn1 < 4 && sn2 < 4) ? ((((sp2*4+sp1)*4+base)*4+sn1)*4+sn2) : 1024;
    int sp3 = fs_base(st, t-3), sn3 = fs_base(st, t+3);
    int k7 = 4096;
    if (sp3 < 4 && sp2 < 4 && sp1 < 4 && sn1 < 4 && sn2 < 4 && sn3 < 4) {
        uint64_t code = sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base;
        code = code*4+sn1; code = code*4+sn2; code = code*4+sn3;
        k7 = (int)(((code * 2654435761ULL) >> 16) & 4095);
    }
    st->asum5[k5] += q; st->acnt5[k5]++;
    st->asum7[k7] += q; st->acnt7[k7]++;
    // hp_prev/hp_prev2 for next position
    st->hp_prev2 = st->hp_prev;
    st->hp_prev = st->hp_run; if (st->hp_prev > 9) st->hp_prev = 9;
    // hp_run for next position t+1: run length of same base ending at t+1
    if (t + 1 < L && s[t+1] == base) {
        st->hp_run = st->hp_run + 1;
    } else {
        st->hp_run = (t + 1 < L) ? 1 : 0;
    }
    st->t = t + 1;
}
#endif
