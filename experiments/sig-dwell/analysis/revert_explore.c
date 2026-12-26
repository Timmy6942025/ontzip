// Test mean-reversion predictor term and level-dependent reset.
#include "common.h"

static double read_sigma(const int16_t *s, uint32_t n) {
    static uint32_t hist[1024]; memset(hist, 0, sizeof(hist));
    size_t tot = 0;
    for (uint32_t i = 1; i < n; i++) { int d = (int)s[i] - (int)s[i-1]; if (d < 0) d = -d; if (d < 1023) { hist[d]++; tot++; } }
    size_t acc = 0, target = tot / 2; int med = 0;
    for (int i = 0; i < 1023; i++) { acc += hist[i]; if (acc >= target) { med = i; break; } }
    double sig = med / 0.6745 / sqrt(2.0); if (sig < 3.0) sig = 3.0; return sig;
}
#define MAXAGE 512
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
static int32_t *res, *ctx128, *ctx1024;
static size_t gk;
static inline int sb_of(double s) { return s < 8 ? 0 : s < 10 ? 1 : s < 12 ? 2 : s < 14 ? 3 : s < 17 ? 4 : s < 21 ? 5 : s < 27 ? 6 : 7; }
static inline int pb_of(int a) { return a < 3 ? 0 : a < 6 ? 1 : a < 10 ? 2 : a < 16 ? 3 : a < 24 ? 4 : a < 40 ? 5 : a < 70 ? 6 : 7; }

static void run(const Corpus *c, const double *sigmas, double beta, double gamma, double mean_lv, double ql, double qs, double R, double k) {
    build_tables(ql, qs, R, k);
    gk = 0;
    for (uint64_t r = 0; r < c->n_reads; r++) {
        const int16_t *s = c->sigs[r]; uint32_t n = c->lens[r];
        double sig_est = sigmas[r];
        int64_t level = (int64_t)s[0] << 8, slope = 0;
        int age = 0; int32_t prev_r = 0;
        for (uint32_t i = 0; i < n; i++) {
            int64_t x = s[i];
            int64_t pred_q = level + slope;
            int64_t pred = (pred_q + 128) >> 8;
            // mean reversion: pred += beta * (mean_lv - pred)
            int64_t pred2 = pred + (int64_t)llround(beta * (mean_lv - (double)pred));
            int32_t e = (int32_t)(x - pred2);
            res[gk] = e;
            int sb = sb_of(sig_est), pb = pb_of(prev_r < 0 ? -prev_r : prev_r), sgn = prev_r < 0 ? 0 : 1;
            int lvb = pred < 500 ? 0 : pred < 650 ? 1 : pred < 750 ? 2 : pred < 850 ? 3 : pred < 950 ? 4 : pred < 1100 ? 5 : 6;
            ctx128[gk] = sb * 16 + pb * 2 + sgn;
            ctx1024[gk] = sb * 128 + pb * 16 + sgn * 8 + lvb;
            gk++;
            int64_t e2 = (int64_t)e * e;
            if (e2 > thresh_tab[age]) {
                int64_t nx = x + (int64_t)llround(gamma * (mean_lv - (double)x));
                level = nx << 8; slope = 0; age = 0;
            } else {
                level = pred_q + ((K_tab[age] * e) >> 8);
                slope = slope + ((Ks_tab[age] * e) >> 8);
                if (age < MAXAGE) age++;
            }
            sig_est = 0.95 * sig_est + 0.05 * fabs((double)e) * 1.25;
            if (sig_est < 4) sig_est = 4;
            prev_r = e;
        }
    }
}

int main() {
    Corpus c = load_corpus("/Users/Timothy/ontzip/corpora/signal_subset.ontr");
    double *sigmas = malloc(sizeof(double) * c.n_reads);
    for (uint64_t r = 0; r < c.n_reads; r++) sigmas[r] = read_sigma(c.sigs[r], c.lens[r]);
    size_t N = c.total + 16;
    res = malloc(sizeof(int32_t) * N); ctx128 = malloc(sizeof(int32_t) * N); ctx1024 = malloc(sizeof(int32_t) * N);
    struct { const char *name; double beta, gamma; } tests[] = {
        {"beta=0 gamma=0", 0, 0},
        {"beta=.01 gamma=0", 0.01, 0},
        {"beta=.02 gamma=0", 0.02, 0},
        {"beta=.03 gamma=0", 0.03, 0},
        {"beta=.05 gamma=0", 0.05, 0},
        {"beta=.08 gamma=0", 0.08, 0},
        {"beta=.03 gamma=.03", 0.03, 0.03},
        {"beta=.03 gamma=.06", 0.03, 0.06},
        {"beta=.05 gamma=.05", 0.05, 0.05},
        {"beta=.05 gamma=.10", 0.05, 0.10},
    };
    int nt = sizeof(tests)/sizeof(tests[0]);
    for (int t = 0; t < nt; t++) {
        run(&c, sigmas, tests[t].beta, tests[t].gamma, 794.0, 16, 0.1, 49, 4);
        printf("%-24s H0=%.4f Hc128=%.4f Hc1024=%.4f\n", tests[t].name, entropy_i32(res, gk), cond_entropy_i32(res, ctx128, gk, 128), cond_entropy_i32(res, ctx1024, gk, 1024));
        fflush(stdout);
    }
    return 0;
}
