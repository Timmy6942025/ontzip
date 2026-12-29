#ifndef FEATSTATE_SPLIT_H
#define FEATSTATE_SPLIT_H
#include <stdint.h>
#include <string.h>
#include <math.h>
#ifdef __ARM_NEON
#include <arm_neon.h>
#endif

// Split FQZ9 feature state: sequence-only features (SeqState) and
// quality-dependent features (QualState).  Every feature value is bit-identical
// to the combined FeatState in featstate.h.

#define FS_NFEAT 160

static inline int fs_is_gc_s(int b) { return b == 1 || b == 2; }
static inline int fs_log2i_s(int x) { return x > 0 ? (31 - __builtin_clz((unsigned)x)) : 0; }
static inline int fs_bucket_hp_s(int hp) {
    if (hp <= 8) return hp;
    if (hp <= 12) return 9;
    if (hp <= 20) return 10;
    if (hp <= 40) return 11;
    if (hp <= 80) return 12;
    return 13;
}

typedef struct {
    int L, t, ch, K;
    const uint8_t *s; // padded: s[-16..L+15], sentinel 4
    int hp_run, hp_prev, hp_prev2, prev_hp_base;
    int gc2, gc4, gc8, gc16, gc32, gc_p8, gc_p16;
    int32_t mpos[4096];
    const float *gmean5, *gmean7;
} SeqState;

static inline void seq_init(SeqState *st, const uint8_t *s, int L, int ch, const float *g5, const float *g7, int K) {
    st->L = L; st->t = 0; st->ch = ch; st->K = K; st->s = s;
    st->hp_run = 1; st->hp_prev = 0; st->hp_prev2 = 0; st->prev_hp_base = 4;
    int c2 = 0, c4 = 0, c8 = 0, c16 = 0, c32 = 0;
    for (int j = 0; j < L; j++) {
        if (fs_is_gc_s(s[j])) {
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
    memset(st->mpos, 0, sizeof(st->mpos));
    st->gmean5 = g5; st->gmean7 = g7;
}

static inline void seq_compute(SeqState *st, uint16_t *out, int *match_prev_t) {
    const int t = st->t, L = st->L;
    const uint8_t *s = st->s;
    int base = s[t];
    int sp1 = s[t-1], sn1 = s[t+1], sp2 = s[t-2], sn2 = s[t+2];
    int sp3 = s[t-3], sn3 = s[t+3], sp4 = s[t-4], sn4 = s[t+4];
    int sp5 = s[t-5], sn5 = s[t+5], sp6 = s[t-6], sn6 = s[t+6];
    int sp7 = s[t-7], sn7 = s[t+7];
    int sp8 = s[t-8], sn8 = s[t+8], sp9 = s[t-9], sn9 = s[t+9];
    int sp10 = s[t-10], sn10 = s[t+10], sp11 = s[t-11], sn11 = s[t+11];
    int sp12 = s[t-12], sn12 = s[t+12];
    // f40..44
    out[40] = base; out[41] = sp1; out[42] = sn1; out[43] = sp2; out[44] = sn2;
    // f45 hp, f46 hpn
    int hp = st->hp_run; if (hp > 9) hp = 9;
    int hpn = 0;
    if (s[t+1] == base) {
        int j = t + 2;
        while (s[j] == base && hpn < 9) { hpn++; j++; }
    }
    out[45] = hp; out[46] = hpn;
    // f47 k3, f48 k5, f49 k7
    int k3 = (sp1 < 4 && sn1 < 4) ? ((sp1*4 + base)*4 + sn1) : 64;
    int k5 = (sp2 < 4 && sp1 < 4 && sn1 < 4 && sn2 < 4) ? ((((sp2*4+sp1)*4+base)*4+sn1)*4+sn2) : 1024;
    int k7 = 4096;
    if (sp3 < 4 && sp2 < 4 && sp1 < 4 && sn1 < 4 && sn2 < 4 && sn3 < 4) {
        uint64_t code = sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base;
        code = code*4+sn1; code = code*4+sn2; code = code*4+sn3;
        k7 = (int)(((code * 2654435761ULL) >> 16) & 4095);
    }
    out[47] = k3; out[48] = k5; out[49] = k7;
    // f50 gc8
    out[50] = st->gc8;
    // f51..57 pos/end/rel/len
    int endpos = L - 1 - t;
    int l2t = fs_log2i_s(t), l2e = fs_log2i_s(endpos);
    int posb = (t < 16) ? t : 16 + (l2t < 24 ? l2t : 24);
    int endb = (endpos < 16) ? endpos : 16 + (l2e < 24 ? l2e : 24);
    int posb2 = (t < 32) ? t : 32 + (l2t < 8 ? l2t : 8);
    int endb2 = (endpos < 32) ? endpos : 32 + (l2e < 8 ? l2e : 8);
    int relb = (int)((int64_t)t * 10 / L); if (relb > 9) relb = 9;
    int lenb = fs_log2i_s(L); if (lenb > 20) lenb = 20;
    int lenb2 = L >> 10; if (lenb2 > 31) lenb2 = 31;
    out[51] = posb; out[52] = endb; out[53] = posb2; out[54] = endb2;
    out[55] = relb; out[56] = lenb; out[57] = lenb2;
    // f59 chb, f60 chb2
    int chb = st->ch >> 5; if (chb > 15) chb = 15;
    int cx = st->ch + 1;
    int cxk = fs_log2i_s(cx);
    int chb2 = (cx * cx >= (1 << (2 * cxk + 1))) ? (2 * cxk + 1) : (2 * cxk);
    if (chb2 > 31) chb2 = 31;
    out[59] = chb; out[60] = chb2;
    // f68 k5g, f69 k7g
    {
        int g5 = (int)(st->gmean5[k5] * 0.5); if (g5 > 44) g5 = 44;
        int g7 = (int)(st->gmean7[k7] * 0.5); if (g7 > 44) g7 = 44;
        out[68] = g5; out[69] = g7;
    }
    // f70 k9
    int k9 = 16384;
    if (sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4 && sn1 < 4 && sn2 < 4 && sn3 < 4 && sn4 < 4) {
        uint64_t code = sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base;
        code = code*4+sn1; code = code*4+sn2; code = code*4+sn3; code = code*4+sn4;
        k9 = (int)(((code * 2654435761ULL) >> 16) & 16383);
    }
    out[70] = k9;
    // f71 hpl, f72 hpnl
    {
        int hpl = fs_bucket_hp_s(st->hp_run);
        int hpn_mk = 0;
        if (s[t+1] == base) {
            int j = t + 1;
            while (s[j] == base) { hpn_mk++; j++; }
        }
        int hpnl = fs_bucket_hp_s(hpn_mk);
        out[71] = hpl; out[72] = hpnl;
    }
    // f73..86
    out[73] = sp3; out[74] = sn3; out[75] = sp4; out[76] = sn4;
    out[77] = sp5; out[78] = sn5;
    out[79] = st->hp_prev;
    out[80] = st->gc4;
    out[81] = sp6; out[82] = sn6; out[83] = sp7; out[84] = sn7;
    out[85] = st->hp_prev2;
    out[86] = st->gc2;
    // f87 k11, f88 k13, f89 k9b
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
    out[87] = k11; out[88] = k13; out[89] = k9b;
    // f90 k5l, f91 k5r
    int k5l = 1024, k5r = 1024;
    if (sp5 < 4 && sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4) k5l = ((((sp5*4+sp4)*4+sp3)*4+sp2)*4+sp1);
    if (sn1 < 4 && sn2 < 4 && sn3 < 4 && sn4 < 4 && sn5 < 4) k5r = ((((sn1*4+sn2)*4+sn3)*4+sn4)*4+sn5);
    out[90] = k5l; out[91] = k5r;
    // f92 k3l, f93 k3r
    int k3l = (sp3 < 4 && sp2 < 4 && sp1 < 4) ? ((sp3*4+sp2)*4+sp1) : 64;
    int k3r = (sn1 < 4 && sn2 < 4 && sn3 < 4) ? ((sn1*4+sn2)*4+sn3) : 64;
    out[92] = k3l; out[93] = k3r;
    // f94 gc16, f95 gc32
    out[94] = st->gc16; out[95] = st->gc32;
    // f96 nhl, f97 nhb, f98 prev_hp_base
    {
        int j = t + 1;
        int lim = t + 82;
        while (s[j] == base && j < lim) j++;
        int nhl = 0, nhb = 4;
        if (j < lim && s[j] != 4) {
            nhb = s[j];
            int k = j;
            while (s[k] == nhb && (k - j) < 82) k++;
            nhl = fs_bucket_hp_s(k - j);
        }
        out[96] = nhl; out[97] = nhb; out[98] = st->prev_hp_base;
    }
    // f109 p3, f110 e3, f111 rel2, f112 chex, f113 lb3
    {
        int p3 = (t < 64) ? t : 64 + ((l2t - 6) < 8 ? (l2t - 6) : 8);
        int e3 = (endpos < 64) ? endpos : 64 + ((l2e - 6) < 8 ? (l2e - 6) : 8);
        int rel2 = (int)((int64_t)t * 20 / L); if (rel2 > 19) rel2 = 19;
        int chex = st->ch; if (chex > 512) chex = 512;
        int lb3 = L >> 8; if (lb3 > 255) lb3 = 255;
        out[109] = p3; out[110] = e3; out[111] = rel2; out[112] = chex; out[113] = lb3;
    }
    // f117 match7_d (and match_prev_t for quality feature 116)
    {
        int md = 15;
        int mpt = -1;
        if (k7 < 4096) {
            int p = st->mpos[k7];
            if (p > 0) {
                int prev_t = p - 1;
                int dist = t - prev_t;
                if (dist >= 1 && dist < 256) {
                    md = dist < 15 ? dist : 15;
                    mpt = prev_t;
                }
            }
        }
        out[117] = md;
        *match_prev_t = mpt;
    }
    // f118..121 k6l, k7l, k9l, k11l
    int k6l = 4096, k7l = 4096, k9l = 4096, k11l = 4096;
    if (sp6 < 4 && sp5 < 4 && sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4) k6l = (((((sp6*4+sp5)*4+sp4)*4+sp3)*4+sp2)*4+sp1);
    if (sp7 < 4 && sp6 < 4 && sp5 < 4 && sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4) {
        uint64_t code = sp7; code = code*4+sp6; code = code*4+sp5; code = code*4+sp4;
        code = code*4+sp3; code = code*4+sp2; code = code*4+sp1;
        k7l = (int)(((code * 2654435761ULL) >> 16) & 4095);
    }
    if (sp9 < 4 && sp8 < 4 && sp7 < 4 && sp6 < 4 && sp5 < 4 && sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4) {
        uint64_t code = sp9; code = code*4+sp8; code = code*4+sp7; code = code*4+sp6; code = code*4+sp5;
        code = code*4+sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1;
        k9l = (int)(((code * 0x9E3779B97F4A7C15ULL) >> 48) & 4095);
    }
    if (sp11 < 4 && sp10 < 4 && sp9 < 4 && sp8 < 4 && sp7 < 4 && sp6 < 4 && sp5 < 4 && sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4) {
        uint64_t code = sp11; code = code*4+sp10; code = code*4+sp9; code = code*4+sp8; code = code*4+sp7; code = code*4+sp6;
        code = code*4+sp5; code = code*4+sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1;
        k11l = (int)(((code * 0x9E3779B97F4A7C15ULL) >> 48) & 4095);
    }
    out[118] = k6l; out[119] = k7l; out[120] = k9l; out[121] = k11l;
    // f124 gc_p8, f125 gc_p16
    out[124] = st->gc_p8; out[125] = st->gc_p16;
    // f132 k4l
    int k4l = 256;
    if (sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4) k4l = ((sp4*4+sp3)*4+sp2)*4+sp1;
    out[132] = k4l;
    // f133 base*14 + bucket_hp(hp_run)
    out[133] = base * 14 + fs_bucket_hp_s(st->hp_run);
    // f134..136 k11h, k13h, k9bh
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
    out[134] = k11h; out[135] = k13h; out[136] = k9bh;
    // f147..156 sp8..sn12
    out[147] = sp8; out[148] = sn8; out[149] = sp9; out[150] = sn9;
    out[151] = sp10; out[152] = sn10; out[153] = sp11; out[154] = sn11;
    out[155] = sp12; out[156] = sn12;
    // f158 k9h, f159 k7e
    {
        int k9h = 65535;
        if (sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4 && sn1 < 4 && sn2 < 4 && sn3 < 4 && sn4 < 4) {
            uint64_t code = sp4; code = code*4+sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base;
            code = code*4+sn1; code = code*4+sn2; code = code*4+sn3; code = code*4+sn4;
            k9h = (int)(((code * 2654435761ULL) >> 16) & 65535);
        }
        out[158] = k9h;
        int k7e = 16384;
        if (sp3 < 4 && sp2 < 4 && sp1 < 4 && sn1 < 4 && sn2 < 4 && sn3 < 4) {
            k7e = ((((((sp3*4+sp2)*4+sp1)*4+base)*4+sn1)*4+sn2)*4+sn3);
        }
        out[159] = k7e;
    }
}

static inline void seq_update(SeqState *st) {
    const int t = st->t, L = st->L;
    const uint8_t *s = st->s;
    // mpos update uses k7 computed at this base
    int sp1 = s[t-1], sn1 = s[t+1], sp2 = s[t-2], sn2 = s[t+2], sp3 = s[t-3], sn3 = s[t+3];
    int base = s[t];
    int k7 = 4096;
    if (sp3 < 4 && sp2 < 4 && sp1 < 4 && sn1 < 4 && sn2 < 4 && sn3 < 4) {
        uint64_t code = sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base;
        code = code*4+sn1; code = code*4+sn2; code = code*4+sn3;
        k7 = (int)(((code * 2654435761ULL) >> 16) & 4095);
    }
    if (k7 < 4096) st->mpos[k7] = t + 1;
    if (fs_is_gc_s(s[t])) { st->gc_p8++; st->gc_p16++; }
    if (t - 8 >= 0 && fs_is_gc_s(s[t-8])) st->gc_p8--;
    if (t - 16 >= 0 && fs_is_gc_s(s[t-16])) st->gc_p16--;
    if (t - 2 >= 0 && fs_is_gc_s(s[t-2])) st->gc2--;
    if (t + 2 < L && fs_is_gc_s(s[t+2])) st->gc2++;
    if (t - 4 >= 0 && fs_is_gc_s(s[t-4])) st->gc4--;
    if (t + 4 < L && fs_is_gc_s(s[t+4])) st->gc4++;
    if (t - 8 >= 0 && fs_is_gc_s(s[t-8])) st->gc8--;
    if (t + 8 < L && fs_is_gc_s(s[t+8])) st->gc8++;
    if (t - 16 >= 0 && fs_is_gc_s(s[t-16])) st->gc16--;
    if (t + 16 < L && fs_is_gc_s(s[t+16])) st->gc16++;
    if (t - 32 >= 0 && fs_is_gc_s(s[t-32])) st->gc32--;
    if (t + 32 < L && fs_is_gc_s(s[t+32])) st->gc32++;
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

// ---------------- quality-dependent state ----------------
typedef struct {
    int L, t, K;
    const uint8_t *s; // padded
    uint8_t qh[16];
    uint8_t qbuf[512];
    uint8_t dring[16];
    uint8_t c88ring[128];
    int vol8, vol16;
    int c88_8, c88_16, c88_32, c88_64, c88_128;
    int qrun, last88;
    int hp_run;
    int64_t sum[8];
    int64_t sq8, sq32, sq64, rsum;
    int64_t f64sum; int f64cnt;
    double e8, e32, e128;
    double rsum_d, rsq_d;
    int32_t asum5[1025], acnt5[1025];
    int32_t asum5l[1025], acnt5l[1025];
    int32_t asum7[4097], acnt7[4097];
    int32_t asum3[65], acnt3[65];
    int32_t asum4l[257], acnt4l[257];
    uint8_t med8[8], med16[16];
    int nchg8, nchg16;
    const float *gmean5, *gmean7;
    int k3c, k5c, k7c, k5lc, k4lc;
} QualState;

static inline void qual_init(QualState *st, const uint8_t *s, int L, int K, int last88_init, const float *g5, const float *g7) {
    st->L = L; st->t = 0; st->K = K; st->s = s;
    memset(st->qh, K, sizeof(st->qh));
    memset(st->qbuf, 0, sizeof(st->qbuf));
    memset(st->dring, 0, sizeof(st->dring));
    memset(st->c88ring, 0, sizeof(st->c88ring));
    st->vol8 = 0; st->vol16 = 0;
    st->c88_8 = st->c88_16 = st->c88_32 = st->c88_64 = st->c88_128 = 0;
    st->qrun = 0; st->last88 = last88_init;
    st->hp_run = 1;
    memset(st->sum, 0, sizeof(st->sum));
    st->sq8 = 0; st->sq32 = 0; st->sq64 = 0; st->rsum = 0;
    st->f64sum = 0; st->f64cnt = 0;
    st->e8 = 30.0; st->e32 = 30.0; st->e128 = 30.0;
    st->rsum_d = 0.0; st->rsq_d = 0.0;
    memset(st->asum5, 0, sizeof(st->asum5)); memset(st->acnt5, 0, sizeof(st->acnt5));
    memset(st->asum5l, 0, sizeof(st->asum5l)); memset(st->acnt5l, 0, sizeof(st->acnt5l));
    memset(st->asum7, 0, sizeof(st->asum7)); memset(st->acnt7, 0, sizeof(st->acnt7));
    memset(st->asum3, 0, sizeof(st->asum3)); memset(st->acnt3, 0, sizeof(st->acnt3));
    memset(st->asum4l, 0, sizeof(st->asum4l)); memset(st->acnt4l, 0, sizeof(st->acnt4l));
    memset(st->med8, 0, sizeof(st->med8)); memset(st->med16, 0, sizeof(st->med16));
    st->nchg8 = 0; st->nchg16 = 0;
    st->gmean5 = g5; st->gmean7 = g7;
    st->k3c = st->k5c = st->k7c = st->k5lc = st->k4lc = 0;
}

static inline void qual_compute(QualState *st, uint16_t *out, int match_prev_t) {
    const int t = st->t;
    const uint8_t *s = st->s;
    int base = s[t];
    int sp1 = s[t-1], sn1 = s[t+1], sp2 = s[t-2], sn2 = s[t+2];
    int sp3 = s[t-3], sn3 = s[t+3], sp4 = s[t-4];
    // f0..11 q1..q12
    for (int k = 0; k < 12; k++) out[k] = st->qh[k];
    // f12..14 d1..d3
    int d1 = (int)st->qh[0] - (int)st->qh[1] + 8; if (d1 < 0) d1 = 0; if (d1 > 16) d1 = 16;
    int d2 = (int)st->qh[1] - (int)st->qh[2] + 8; if (d2 < 0) d2 = 0; if (d2 > 16) d2 = 16;
    int d3 = (int)st->qh[2] - (int)st->qh[3] + 8; if (d3 < 0) d3 = 0; if (d3 > 16) d3 = 16;
    out[12] = d1; out[13] = d2; out[14] = d3;
    // f15..22 m2..m256
    static const int Ks[8] = {2,4,8,16,32,64,128,256};
    double mf[8];
    for (int i = 0; i < 8; i++) {
        int K = Ks[i];
        int cnt = t < K ? t : K; if (cnt < 1) cnt = 1;
        double mean = (double)st->sum[i] / cnt;
        mf[i] = mean;
        int b = (int)(mean * 0.5); if (b > 44) b = 44; if (b < 0) b = 0;
        out[15 + i] = b;
    }
    // f23 s8, f24 s32
    {
        int cnt8 = t < 8 ? t : 8; if (cnt8 < 1) cnt8 = 1;
        float m8f = (float)((double)st->sum[2] / cnt8);
        double var8 = (double)st->sq8 / cnt8 - (double)m8f * (double)m8f;
        if (var8 < 0) var8 = 0;
        int b8 = (int)(sqrt(var8) * 0.5); if (b8 > 15) b8 = 15;
        out[23] = b8;
        int cnt32 = t < 32 ? t : 32; if (cnt32 < 1) cnt32 = 1;
        float m32f = (float)((double)st->sum[4] / cnt32);
        double var32 = (double)st->sq32 / cnt32 - (double)m32f * (double)m32f;
        if (var32 < 0) var32 = 0;
        int b32 = (int)(sqrt(var32) * 0.5); if (b32 > 15) b32 = 15;
        out[24] = b32;
    }
    // f25 rm
    {
        double rm = (t > 0) ? (double)st->rsum / t : 30.0;
        int b = (int)(rm * 0.5); if (b > 44) b = 44; if (b < 0) b = 0;
        out[25] = b;
    }
    // f26..31 min/max over last 8,16,32
    {
        static const int MK[3] = {8,16,32};
        if (t >= 32) {
            for (int mi = 0; mi < 3; mi++) {
                int K = MK[mi];
                const uint8_t *p = st->qbuf + ((t - K) & 255);
                int mn, mx;
#ifdef __ARM_NEON
                if (K == 8) {
                    uint8x8_t v = vld1_u8(p);
                    mn = vminv_u8(v); mx = vmaxv_u8(v);
                } else if (K == 16) {
                    uint8x16_t v = vld1q_u8(p);
                    mn = vminvq_u8(v); mx = vmaxvq_u8(v);
                } else {
                    uint8x16_t v0 = vld1q_u8(p), v1 = vld1q_u8(p + 16);
                    uint8x16_t v = vminq_u8(v0, v1), w = vmaxq_u8(v0, v1);
                    mn = vminvq_u8(v); mx = vmaxvq_u8(w);
                }
#else
                mn = 255; mx = 0;
                for (int k = 0; k < K; k++) { int v = p[k]; if (v < mn) mn = v; if (v > mx) mx = v; }
#endif
                out[26 + mi*2] = mn; out[27 + mi*2] = mx;
            }
        } else {
            for (int mi = 0; mi < 3; mi++) {
                int K = MK[mi];
                int mn = 255, mx = -1;
                for (int k = 1; k <= K; k++) {
                    int v = (t >= k) ? st->qbuf[(t - k) & 255] : st->K;
                    if (v < mn) mn = v;
                    if (v > mx) mx = v;
                }
                out[26 + mi*2] = mn; out[27 + mi*2] = mx;
            }
        }
    }
    // f32 vol8, f33 vol16
    {
        int v8 = st->vol8 / 8; if (v8 > 15) v8 = 15;
        int v16 = st->vol16 / 16; if (v16 > 15) v16 = 15;
        out[32] = v8; out[33] = v16;
    }
    // f34 c88_16, f35 c88_64, f36 d88
    {
        int c16 = st->c88_16; if (c16 > 15) c16 = 15;
        int c64 = st->c88_64; if (c64 > 15) c64 = 15;
        out[34] = c16; out[35] = c64;
        int dist = t - st->last88;
        if (dist > 15 || dist < 1) dist = 15;
        out[36] = dist;
    }
    // f37..39 tr1..tr3
    {
        float a = (float)mf[1], b = (float)mf[3];
        float v = (a - b) * 0.5f + 8.0f; if (v < 0) v = 0; if (v > 16) v = 16; out[37] = (int)v;
        a = (float)mf[3]; b = (float)mf[5];
        v = (a - b) * 0.5f + 8.0f; if (v < 0) v = 0; if (v > 16) v = 16; out[38] = (int)v;
        a = (float)mf[5]; b = (float)mf[7];
        v = (a - b) * 0.5f + 8.0f; if (v < 0) v = 0; if (v > 16) v = 16; out[39] = (int)v;
    }
    // f58 qrun
    out[58] = st->qrun;
    // f61 f64
    {
        int cnt64 = t < 64 ? t : 64;
        double f64 = (cnt64 > 0) ? (double)st->rsum / cnt64 : 30.0;
        int b = (int)(f64 * 0.5); if (b > 44) b = 44; if (b < 0) b = 0;
        out[61] = b;
    }
    // f62..64 ema8, ema32, ema128
    {
        int b8 = (int)(st->e8 * 0.5); if (b8 > 44) b8 = 44;
        int b32 = (int)(st->e32 * 0.5); if (b32 > 44) b32 = 44;
        int b128 = (int)(st->e128 * 0.5); if (b128 > 44) b128 = 44;
        out[62] = b8; out[63] = b32; out[64] = b128;
    }
    // f65 rstd
    {
        int b = 0;
        if (t > 0) {
            double mean = st->rsum_d / t;
            double var = st->rsq_d / t - mean * mean;
            if (var < 0) var = 0;
            b = (int)(sqrt(var) * 0.5); if (b > 15) b = 15;
        }
        out[65] = b;
    }
    // sequence codes needed by quality features
    int k3 = (sp1 < 4 && sn1 < 4) ? ((sp1*4 + base)*4 + sn1) : 64;
    int k5 = (sp2 < 4 && sp1 < 4 && sn1 < 4 && sn2 < 4) ? ((((sp2*4+sp1)*4+base)*4+sn1)*4+sn2) : 1024;
    int k7 = 4096;
    if (sp3 < 4 && sp2 < 4 && sp1 < 4 && sn1 < 4 && sn2 < 4 && sn3 < 4) {
        uint64_t code = sp3; code = code*4+sp2; code = code*4+sp1; code = code*4+base;
        code = code*4+sn1; code = code*4+sn2; code = code*4+sn3;
        k7 = (int)(((code * 2654435761ULL) >> 16) & 4095);
    }
    int sp5 = s[t-5];
    int k5l = 1024;
    if (sp5 < 4 && sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4) k5l = ((((sp5*4+sp4)*4+sp3)*4+sp2)*4+sp1);
    int k4l = 256;
    if (sp4 < 4 && sp3 < 4 && sp2 < 4 && sp1 < 4) k4l = ((sp4*4+sp3)*4+sp2)*4+sp1;
    st->k3c = k3; st->k5c = k5; st->k7c = k7; st->k5lc = k5l; st->k4lc = k4l;
    // f66 k5a, f67 k7a
    {
        double v5 = ((double)st->asum5[k5] + (double)st->gmean5[k5] * 4.0) / ((double)st->acnt5[k5] + 4.0);
        double v7 = ((double)st->asum7[k7] + (double)st->gmean7[k7] * 4.0) / ((double)st->acnt7[k7] + 4.0);
        int b5 = (int)(v5 * 0.5); if (b5 > 44) b5 = 44; if (b5 < 0) b5 = 0;
        int b7 = (int)(v7 * 0.5); if (b7 > 44) b7 = 44; if (b7 < 0) b7 = 0;
        out[66] = b5; out[67] = b7;
    }
    // f99..102 q13..q16
    out[99] = st->qh[12]; out[100] = st->qh[13]; out[101] = st->qh[14]; out[102] = st->qh[15];
    // f103 med8, f104 med16
    {
        int c8 = t < 8 ? t : 8;
        int c16 = t < 16 ? t : 16;
        out[103] = c8 > 0 ? st->med8[c8 / 2] : st->K;
        out[104] = c16 > 0 ? st->med16[c16 / 2] : st->K;
    }
    // f105 nchg8, f106 nchg16
    out[105] = st->nchg8; out[106] = st->nchg16;
    // f107 s64
    {
        int cnt = t < 64 ? t : 64; if (cnt < 1) cnt = 1;
        double mean = (double)st->sum[5] / cnt;
        double var = (double)st->sq64 / cnt - mean * mean;
        if (var < 0) var = 0;
        int b = (int)(sqrt(var) * 0.5); if (b > 15) b = 15;
        out[107] = b;
    }
    // f108 c88_8
    {
        int c8 = st->c88_8; if (c8 > 8) c8 = 8;
        out[108] = c8;
    }
    // f114 k5c, f115 k7c
    {
        int c5 = st->acnt5[k5], c7 = st->acnt7[k7];
        int b5 = c5 == 0 ? 0 : 1 + fs_log2i_s(c5); if (b5 > 15) b5 = 15;
        int b7 = c7 == 0 ? 0 : 1 + fs_log2i_s(c7); if (b7 > 15) b7 = 15;
        out[114] = b5; out[115] = b7;
    }
    // f116 match7_q
    {
        int mq = st->K;
        if (match_prev_t >= 0) mq = st->qbuf[match_prev_t & 255];
        out[116] = mq;
    }
    // f122 k5l mean, f123 k5l count
    {
        double v = ((double)st->asum5l[k5l] + 30.0 * 4.0) / ((double)st->acnt5l[k5l] + 4.0);
        int b = (int)(v * 0.5); if (b > 44) b = 44; if (b < 0) b = 0;
        int c = st->acnt5l[k5l];
        int bc = c == 0 ? 0 : 1 + fs_log2i_s(c); if (bc > 15) bc = 15;
        out[122] = b; out[123] = bc;
    }
    // f126..131 joint
    {
        int q1v = st->qh[0];
        out[126] = q1v * 4 + base;
        int q1q2 = 4096;
        if (q1v < st->K && st->qh[1] < st->K) {
            uint64_t code = (uint64_t)q1v * (uint64_t)(st->K + 1) + (uint64_t)st->qh[1];
            q1q2 = (int)(((code * 2654435761ULL) >> 16) & 4095);
        }
        out[127] = q1q2;
        int hp = st->hp_run; if (hp > 9) hp = 9;
        out[128] = q1v * 10 + hp;
        out[129] = d1 * 4 + base;
        out[130] = q1v * 5 + sp1;
        out[131] = q1v * 5 + sn1;
    }
    // f137 qm, f138 qmin, f139 qstart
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
        out[137] = qm; out[138] = qmin; out[139] = qstart;
    }
    // f140 b3, f141 b4
    {
        double v3 = ((double)st->asum3[k3] + 30.0 * 4.0) / ((double)st->acnt3[k3] + 4.0);
        int b3 = (int)(v3 * 0.5); if (b3 > 44) b3 = 44; if (b3 < 0) b3 = 0;
        out[140] = b3;
        double v4 = ((double)st->asum4l[k4l] + 30.0 * 4.0) / ((double)st->acnt4l[k4l] + 4.0);
        int b4 = (int)(v4 * 0.5); if (b4 > 44) b4 = 44; if (b4 < 0) b4 = 0;
        out[141] = b4;
    }
    // f142 c32, f143 c128
    {
        int c32 = st->c88_32; if (c32 > 32) c32 = 32;
        int c128 = st->c88_128 >> 3; if (c128 > 16) c128 = 16;
        out[142] = c32; out[143] = c128;
    }
    // f144..146
    {
        int q1v = st->qh[0], q2v = st->qh[1];
        out[144] = q2v * 4 + base;
        out[145] = q1v * 5 + sp2;
        out[146] = q1v * 5 + sn2;
    }
    // f157 q1v*(K+1)+q2v
    {
        int q1v = st->qh[0], q2v = st->qh[1];
        out[157] = q1v * (st->K + 1) + q2v;
    }
}

static inline void qual_update(QualState *st, uint8_t q) {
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
    st->vol8 += d - st->dring[(t - 8) & 15];
    st->vol16 += d - st->dring[(t - 16) & 15];
    st->dring[t & 15] = (uint8_t)d;
    int ismax = (q == st->K - 1) ? 1 : 0;
    st->c88_8 += ismax - st->c88ring[(t - 8) & 127];
    st->c88_16 += ismax - st->c88ring[(t - 16) & 127];
    st->c88_32 += ismax - st->c88ring[(t - 32) & 127];
    st->c88_64 += ismax - st->c88ring[(t - 64) & 127];
    st->c88_128 += ismax - st->c88ring[(t - 128) & 127];
    st->c88ring[t & 127] = (uint8_t)ismax;
    if (q == st->K - 1) st->last88 = t;
    if (t > 0 && q == st->qbuf[(t - 1) & 255]) {
        st->qrun = st->qrun + 1; if (st->qrun > 9) st->qrun = 9;
    } else {
        st->qrun = 1;
    }
    // medians (incremental sorted arrays)
    {
        if (t >= 8) {
            int old = st->qbuf[(t - 8) & 255];
            int pos = 0; while (pos < 8 && st->med8[pos] != old) pos++;
            for (int i = pos; i + 1 < 8; i++) st->med8[i] = st->med8[i + 1];
            int ins = 7;
            while (ins > 0 && st->med8[ins - 1] > q) { st->med8[ins] = st->med8[ins - 1]; ins--; }
            st->med8[ins] = q;
        } else {
            int ins = t;
            while (ins > 0 && st->med8[ins - 1] > q) { st->med8[ins] = st->med8[ins - 1]; ins--; }
            st->med8[ins] = q;
        }
        if (t >= 16) {
            int old = st->qbuf[(t - 16) & 255];
            int pos = 0; while (pos < 16 && st->med16[pos] != old) pos++;
            for (int i = pos; i + 1 < 16; i++) st->med16[i] = st->med16[i + 1];
            int ins = 15;
            while (ins > 0 && st->med16[ins - 1] > q) { st->med16[ins] = st->med16[ins - 1]; ins--; }
            st->med16[ins] = q;
        } else {
            int ins = t;
            while (ins > 0 && st->med16[ins - 1] > q) { st->med16[ins] = st->med16[ins - 1]; ins--; }
            st->med16[ins] = q;
        }
    }
    // nchg
    if (t > 0) {
        int prev = st->qbuf[(t - 1) & 255];
        int add = (q != prev) ? 1 : 0;
        if (t < 8) st->nchg8 += add;
        else {
            int old0 = st->qbuf[(t - 8) & 255], old1 = st->qbuf[(t - 7) & 255];
            st->nchg8 += add - (old0 != old1 ? 1 : 0);
        }
        if (t < 16) st->nchg16 += add;
        else {
            int old0 = st->qbuf[(t - 16) & 255], old1 = st->qbuf[(t - 15) & 255];
            st->nchg16 += add - (old0 != old1 ? 1 : 0);
        }
    }
    for (int k = 15; k >= 1; k--) st->qh[k] = st->qh[k-1];
    st->qh[0] = q;
    st->qbuf[t & 255] = q;
    st->qbuf[(t & 255) + 256] = q;
    st->e8 += ((double)q - st->e8) / 8.0;
    st->e32 += ((double)q - st->e32) / 32.0;
    st->e128 += ((double)q - st->e128) / 128.0;
    st->rsum_d += q; st->rsq_d += (double)q * q;
    int k5 = st->k5c, k7 = st->k7c;
    st->asum5[k5] += q; st->acnt5[k5]++;
    st->asum7[k7] += q; st->acnt7[k7]++;
    st->asum5l[st->k5lc] += q; st->acnt5l[st->k5lc]++;
    st->asum3[st->k3c] += q; st->acnt3[st->k3c]++;
    st->asum4l[st->k4lc] += q; st->acnt4l[st->k4lc]++;
    // hp_run (for quality features at next base)
    int base = s[t];
    if (t + 1 < L && s[t+1] == base) st->hp_run = st->hp_run + 1;
    else st->hp_run = (t + 1 < L) ? 1 : 0;
    st->t = t + 1;
}
#endif
