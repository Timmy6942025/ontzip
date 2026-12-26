#include "common.h"
static double read_sigma(const int16_t *s, uint32_t n) {
    static uint32_t hist[1024]; memset(hist, 0, sizeof(hist));
    size_t tot = 0;
    for (uint32_t i = 1; i < n; i++) { int d = (int)s[i] - (int)s[i-1]; if (d < 0) d = -d; if (d < 1023) { hist[d]++; tot++; } }
    size_t acc = 0, target = tot / 2; int med = 0;
    for (int i = 0; i < 1023; i++) { acc += hist[i]; if (acc >= target) { med = i; break; } }
    double sig = med / 0.6745 / sqrt(2.0); if (sig < 3.0) sig = 3.0; return sig;
}
#define MAXAGE 63
static int64_t K_tab[MAXAGE+1], thresh_tab[MAXAGE+1];
static void build_ll(double Q, double R, double k) {
    double P = R;
    for (int age = 0; age <= MAXAGE; age++) {
        double Pp = P + Q, S = Pp + R;
        double K = Pp / S;
        K_tab[age] = (int64_t)llround(K * 65536.0);
        thresh_tab[age] = (int64_t)floor(k * k * S);
        P = (1 - K) * Pp;
    }
}
static int32_t *res, *ctx32, *ctx16, *ctx64;
static size_t gk;
static inline int sb_of(int s) { return s < 8 ? 0 : s < 10 ? 1 : s < 12 ? 2 : s < 14 ? 3 : s < 17 ? 4 : s < 21 ? 5 : s < 27 ? 6 : 7; }
static inline int pb_of(int a) { return a < 3 ? 0 : a < 6 ? 1 : a < 10 ? 2 : a < 16 ? 3 : a < 24 ? 4 : a < 40 ? 5 : a < 70 ? 6 : 7; }
int main() {
    Corpus c = load_corpus("/Users/Timothy/ontzip/corpora/signal_subset.ontr");
    double *sigmas = malloc(sizeof(double) * c.n_reads);
    for (uint64_t r = 0; r < c.n_reads; r++) sigmas[r] = read_sigma(c.sigs[r], c.lens[r]);
    size_t N = c.total + 16;
    res = malloc(sizeof(int32_t) * N); ctx32 = malloc(sizeof(int32_t) * N); ctx16 = malloc(sizeof(int32_t) * N); ctx64 = malloc(sizeof(int32_t) * N);
    double qs[4] = {4, 8, 16, 32};
    for (int qi = 0; qi < 4; qi++) {
        build_ll(qs[qi], 49, 4);
        gk = 0;
        for (uint64_t r = 0; r < c.n_reads; r++) {
            const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
            int32_t sig_q = (int32_t)(sigmas[r] * 256.0);
            int64_t level = (int64_t)s[0] << 8;
            int age = 0; int32_t prev_r = 0;
            for (uint32_t i = 0; i < n; i++) {
                int64_t x = s[i];
                int64_t pred = (level + 128) >> 8;
                int32_t e = (int32_t)(x - pred);
                res[gk] = e;
                int sigi = sig_q >> 8; if (sigi < 0) sigi = 0; if (sigi > 63) sigi = 63;
                int sb = sb_of(sigi), pb = pb_of(prev_r < 0 ? -prev_r : prev_r), sgn = prev_r < 0 ? 0 : 1;
                ctx16[gk] = (sb >> 1) * 4 + (pb >> 1);
                ctx32[gk] = (sb >> 1) * 8 + (pb >> 1) * 2 + sgn;
                ctx64[gk] = sb * 8 + (pb >> 1) * 2 + sgn;
                gk++;
                int64_t e2 = (int64_t)e * e;
                if (e2 > thresh_tab[age]) { level = x << 8; age = 0; }
                else { level = level + ((K_tab[age] * e) >> 8); if (age < MAXAGE) age++; }
                int32_t ae = e < 0 ? -e : e;
                sig_q += ((ae * 320) - sig_q) >> 4;
                if (sig_q < 1024) sig_q = 1024;
                prev_r = e;
            }
        }
        printf("LL Q=%.0f: H0=%.4f Hc16=%.4f Hc32=%.4f Hc64=%.4f\n", qs[qi], entropy_i32(res, gk),
               cond_entropy_i32(res, ctx16, gk, 16), cond_entropy_i32(res, ctx32, gk, 32), cond_entropy_i32(res, ctx64, gk, 64));
    }
    return 0;
}
