// Fixed-point table-driven Kalman-LLT predictor + context entropy + alphabet analysis.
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
        // prediction step (level += slope)
        double Pp = P + 2*Ps + Ps + ql;
        double Psp = Ps + qs;
        double S = Pp + R;
        double K = Pp / S, Ks = Psp / S;
        K_tab[age] = (int64_t)llround(K * 65536.0);
        Ks_tab[age] = (int64_t)llround(Ks * 65536.0);
        thresh_tab[age] = (int64_t)floor(k * k * S);
        P = (1 - K) * Pp; Ps = (1 - K) * Psp;
    }
}

static int32_t *res, *ctx_sig, *ctx_prev, *ctx_age, *ctx_comb, *ctx_comb2, *ctx_comb3, *ctx_comb4;
static size_t gk;
static inline void push_res(int32_t r, double sig_est, int prev_ab, int age) {
    res[gk] = r;
    int sb = sig_est < 8 ? 0 : sig_est < 10 ? 1 : sig_est < 12 ? 2 : sig_est < 14 ? 3 : sig_est < 17 ? 4 : sig_est < 21 ? 5 : sig_est < 27 ? 6 : 7;
    int pb = prev_ab < 3 ? 0 : prev_ab < 6 ? 1 : prev_ab < 10 ? 2 : prev_ab < 16 ? 3 : prev_ab < 24 ? 4 : prev_ab < 40 ? 5 : prev_ab < 70 ? 6 : 7;
    int ab = age < 1 ? 0 : age < 2 ? 1 : age < 4 ? 2 : age < 8 ? 3 : age < 16 ? 4 : age < 32 ? 5 : age < 64 ? 6 : 7;
    ctx_sig[gk] = sb; ctx_prev[gk] = pb; ctx_age[gk] = ab;
    ctx_comb[gk] = sb * 8 + pb; // 64
    ctx_comb2[gk] = (sb >> 1) * 16 + (pb >> 1) * 4 + (ab >> 1); // 64
    ctx_comb3[gk] = sb * 16 + (pb >> 1) * 4 + (ab >> 1); // 128
    ctx_comb4[gk] = sb * 32 + (pb >> 1) * 8 + (ab >> 1); // 256
    gk++;
}

static void run_fixed(const Corpus *c, const double *sigmas, double ql, double qs, double R, double k, double ewma_alpha, double ewma_mult) {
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
            int32_t e = (int32_t)(x - pred);
            push_res(e, sig_est, prev_r < 0 ? -prev_r : prev_r, age);
            int64_t e2 = (int64_t)e * e;
            if (e2 > thresh_tab[age]) {
                level = x << 8; slope = 0; age = 0;
            } else {
                level = pred_q + ((K_tab[age] * e) >> 8);
                slope = slope + ((Ks_tab[age] * e) >> 8);
                if (age < MAXAGE) age++;
            }
            sig_est = (1.0 - ewma_alpha) * sig_est + ewma_alpha * fabs((double)e) * ewma_mult;
            if (sig_est < 4) sig_est = 4;
            prev_r = e;
        }
    }
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c = load_corpus(path);
    printf("reads=%llu samples=%zu\n", (unsigned long long)c.n_reads, c.total); fflush(stdout);
    double *sigmas = malloc(sizeof(double) * c.n_reads);
    for (uint64_t r = 0; r < c.n_reads; r++) sigmas[r] = read_sigma(c.sigs[r], c.lens[r]);
    size_t N = c.total + 16;
    res = malloc(sizeof(int32_t) * N); ctx_sig = malloc(sizeof(int32_t) * N); ctx_prev = malloc(sizeof(int32_t) * N);
    ctx_age = malloc(sizeof(int32_t) * N); ctx_comb = malloc(sizeof(int32_t) * N); ctx_comb2 = malloc(sizeof(int32_t) * N);
    ctx_comb3 = malloc(sizeof(int32_t) * N); ctx_comb4 = malloc(sizeof(int32_t) * N);
    struct { const char *name; double ql, qs, R, k, alpha, mult; } tests[] = {
        {"ql=16 qs=.1 R=49 k=4", 16, 0.1, 49, 4, 0.05, 1.25},
        {"ql=16 qs=.1 R=49 k=3.5", 16, 0.1, 49, 3.5, 0.05, 1.25},
        {"ql=32 qs=.1 R=49 k=4", 32, 0.1, 49, 4, 0.05, 1.25},
        {"ql=32 qs=.05 R=49 k=4", 32, 0.05, 49, 4, 0.05, 1.25},
        {"ql=64 qs=.1 R=49 k=4", 64, 0.1, 49, 4, 0.05, 1.25},
        {"ql=32 qs=.1 R=36 k=4", 32, 0.1, 36, 4, 0.05, 1.25},
        {"ql=32 qs=.1 R=64 k=4", 32, 0.1, 64, 4, 0.05, 1.25},
        {"ql=32 qs=.1 R=49 k=4.5", 32, 0.1, 49, 4.5, 0.05, 1.25},
        {"ql=32 qs=.1 R=49 k=4 a=.02", 32, 0.1, 49, 4, 0.02, 1.25},
        {"ql=32 qs=.1 R=49 k=4 a=.10", 32, 0.1, 49, 4, 0.10, 1.25},
        {"ql=32 qs=.1 R=49 k=4 m=1.0", 32, 0.1, 49, 4, 0.05, 1.0},
        {"ql=32 qs=.1 R=49 k=4 m=1.5", 32, 0.1, 49, 4, 0.05, 1.5},
    };
    int nt = sizeof(tests)/sizeof(tests[0]);
    for (int t = 0; t < nt; t++) {
        run_fixed(&c, sigmas, tests[t].ql, tests[t].qs, tests[t].R, tests[t].k, tests[t].alpha, tests[t].mult);
        double H0 = entropy_i32(res, gk);
        double Hcomb = cond_entropy_i32(res, ctx_comb, gk, 64);
        double Hcomb2 = cond_entropy_i32(res, ctx_comb2, gk, 64);
        double Hcomb3 = cond_entropy_i32(res, ctx_comb3, gk, 128);
        double Hcomb4 = cond_entropy_i32(res, ctx_comb4, gk, 256);
        // alphabet analysis: 256 symbols (zigzag < 255 else escape) + tail raw bits
        size_t tail = 0; double tail_bits = 0;
        // count tail bits: for |e| >= 128, escape symbol + 16 bits raw (or 17 bits for zigzag)
        for (size_t i = 0; i < gk; i++) { int32_t e = res[i]; int az = e >= 0 ? 2*e : -2*e - 1; if (az >= 255) { tail++; tail_bits += 17; } }
        printf("%-28s H0=%.4f Hc64=%.4f Hc64b=%.4f Hc128=%.4f Hc256=%.4f tail=%.4f%%\n", tests[t].name, H0, Hcomb, Hcomb2, Hcomb3, Hcomb4, 100.0*tail/gk);
        fflush(stdout);
    }
    return 0;
}
