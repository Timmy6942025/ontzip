#include "common.h"
static double read_sigma(const int16_t *s, uint32_t n) {
    static uint32_t hist[1024]; memset(hist, 0, sizeof(hist));
    size_t tot = 0;
    for (uint32_t i = 1; i < n; i++) { int d = (int)s[i] - (int)s[i-1]; if (d < 0) d = -d; if (d < 1023) { hist[d]++; tot++; } }
    size_t acc = 0, target = tot / 2; int med = 0;
    for (int i = 0; i < 1023; i++) { acc += hist[i]; if (acc >= target) { med = i; break; } }
    double sig = med / 0.6745 / sqrt(2.0); if (sig < 3.0) sig = 3.0; return sig;
}
#define MAXAGE 256
static int64_t K_tab[MAXAGE+1], Ks_tab[MAXAGE+1], thresh_tab[MAXAGE+1];
static void build_tables(double ql, double qs, double R, double k) {
    double P = R, Ps = 0.01;
    for (int age = 0; age <= MAXAGE; age++) {
        double Pp = P + 2*Ps + Ps + ql, Psp = Ps + qs, S = Pp + R;
        double K = Pp / S, Ks = Psp / S;
        K_tab[age] = (int64_t)llround(K * 65536.0); Ks_tab[age] = (int64_t)llround(Ks * 65536.0);
        thresh_tab[age] = (int64_t)floor(k * k * S);
        P = (1 - K) * Pp; Ps = (1 - K) * Psp;
    }
}
static int32_t *res, *ctx[10];
static size_t gk;
static inline int sb_of(int s) { return s < 8 ? 0 : s < 10 ? 1 : s < 12 ? 2 : s < 14 ? 3 : s < 17 ? 4 : s < 21 ? 5 : s < 27 ? 6 : 7; }
static inline int pb_of(int a) { return a < 3 ? 0 : a < 6 ? 1 : a < 10 ? 2 : a < 16 ? 3 : a < 24 ? 4 : a < 40 ? 5 : a < 70 ? 6 : 7; }
int main() {
    Corpus c = load_corpus("/Users/Timothy/ontzip/corpora/signal_subset.ontr");
    double *sigmas = malloc(sizeof(double) * c.n_reads);
    for (uint64_t r = 0; r < c.n_reads; r++) sigmas[r] = read_sigma(c.sigs[r], c.lens[r]);
    size_t N = c.total + 16;
    res = malloc(sizeof(int32_t) * N);
    for (int i = 0; i < 10; i++) ctx[i] = malloc(sizeof(int32_t) * N);
    build_tables(16, 0.1, 49, 4);
    gk = 0;
    for (uint64_t r = 0; r < c.n_reads; r++) {
        const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
        int32_t sig_q = (int32_t)(sigmas[r] * 256.0);
        int64_t level = (int64_t)s[0] << 8, slope = 0;
        int age = 0; int32_t prev_r = 0;
        for (uint32_t i = 0; i < n; i++) {
            int64_t x = s[i];
            int64_t pred_q = level + slope;
            int64_t pred = (pred_q + 128) >> 8;
            int32_t e = (int32_t)(x - pred);
            res[gk] = e;
            int sigi = sig_q >> 8; if (sigi < 0) sigi = 0; if (sigi > 63) sigi = 63;
            int sb = sb_of(sigi), pb = pb_of(prev_r < 0 ? -prev_r : prev_r), sgn = prev_r < 0 ? 0 : 1;
            int lvb = pred < 500 ? 0 : pred < 650 ? 1 : pred < 750 ? 2 : pred < 850 ? 3 : pred < 950 ? 4 : pred < 1100 ? 5 : 6;
            int lv2 = pred < 800 ? 0 : 1;
            int ab = age < 1 ? 0 : age < 2 ? 1 : age < 4 ? 2 : age < 8 ? 3 : age < 16 ? 4 : age < 32 ? 5 : age < 64 ? 6 : 7;
            ctx[0][gk] = sb * 4 + (pb >> 1); // 32
            ctx[1][gk] = (sb >> 1) * 8 + pb; // 32
            ctx[2][gk] = sb * 8 + (pb >> 1) * 2 + sgn; // 64
            ctx[3][gk] = sb * 8 + pb; // 64
            ctx[4][gk] = sb * 8 + (pb >> 1) * 2 + lv2; // 64
            ctx[5][gk] = sb * 16 + (pb >> 1) * 4 + (lvb >> 1); // 128
            ctx[6][gk] = sb * 16 + pb * 2 + sgn; // 128
            ctx[7][gk] = sb * 8 + (pb >> 1) * 2 + (ab >= 4 ? 1 : 0); // 64
            ctx[8][gk] = sb * 4 + (pb >> 1) * 2 + sgn; // 64? sb8*4=32*2=64
            ctx[9][gk] = (sb >> 1) * 8 + (pb >> 1) * 2 + sgn; // 32
            gk++;
            int64_t e2 = (int64_t)e * e;
            if (e2 > thresh_tab[age]) { level = x << 8; slope = 0; age = 0; }
            else { level = pred_q + ((K_tab[age] * e) >> 8); slope = slope + ((Ks_tab[age] * e) >> 8); if (age < MAXAGE) age++; }
            int32_t ae = e < 0 ? -e : e;
            sig_q += ((ae * 320) - sig_q) >> 4;
            if (sig_q < 1024) sig_q = 1024;
            prev_r = e;
        }
    }
    const char *names[10] = {"sb8*pb4=32", "sb4*pb8=32", "sb8*pb4*sign=64", "sb8*pb8=64", "sb8*pb4*lv2=64", "sb8*pb4*lv4=128", "sb8*pb8*sign=128", "sb8*pb4*age2=64", "sb8*pb4*sign=64b", "sb4*pb4*sign=32"};
    int nctxs[10] = {32, 32, 64, 64, 64, 128, 128, 64, 64, 32};
    for (int i = 0; i < 10; i++) printf("%-22s H=%.4f\n", names[i], cond_entropy_i32(res, ctx[i], gk, nctxs[i]));
    return 0;
}
