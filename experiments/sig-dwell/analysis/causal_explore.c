// Causal predictor exploration with valid causal contexts (no leakage).
#include "common.h"

static double read_sigma(const int16_t *s, uint32_t n) {
    static uint32_t hist[1024]; memset(hist, 0, sizeof(hist));
    size_t tot = 0;
    for (uint32_t i = 1; i < n; i++) { int d = (int)s[i] - (int)s[i-1]; if (d < 0) d = -d; if (d < 1023) { hist[d]++; tot++; } }
    size_t acc = 0, target = tot / 2; int med = 0;
    for (int i = 0; i < 1023; i++) { acc += hist[i]; if (acc >= target) { med = i; break; } }
    double sig = med / 0.6745 / sqrt(2.0); if (sig < 3.0) sig = 3.0; return sig;
}

static int32_t *res, *ctx_sig, *ctx_prev, *ctx_age, *ctx_comb, *ctx_comb2, *ctx_comb3;
static size_t gk;

static inline void push_res(int32_t r, double sig_est, int prev_ab, int age) {
    res[gk] = r;
    int sb = sig_est < 8 ? 0 : sig_est < 10 ? 1 : sig_est < 12 ? 2 : sig_est < 14 ? 3 : sig_est < 17 ? 4 : sig_est < 21 ? 5 : sig_est < 27 ? 6 : 7;
    int pb = prev_ab < 3 ? 0 : prev_ab < 6 ? 1 : prev_ab < 10 ? 2 : prev_ab < 16 ? 3 : prev_ab < 24 ? 4 : prev_ab < 40 ? 5 : prev_ab < 70 ? 6 : 7;
    int ab = age < 1 ? 0 : age < 2 ? 1 : age < 4 ? 2 : age < 8 ? 3 : age < 16 ? 4 : age < 32 ? 5 : age < 64 ? 6 : 7;
    ctx_sig[gk] = sb; ctx_prev[gk] = pb; ctx_age[gk] = ab;
    ctx_comb[gk] = sb * 8 + pb;
    ctx_comb2[gk] = (sb >> 1) * 16 + (pb >> 1) * 4 + (ab >> 1);
    ctx_comb3[gk] = sb * 16 + (pb >> 1) * 4 + (ab >> 1);
    gk++;
}

typedef struct { const char *name; int kind; double p0, p1, p2, p3, p4; } Test;
// kind 0: kalman-ll: p0=Q, p1=R, p2=k, p3=rho
// kind 1: kalman-llt: p0=ql, p1=qs, p2=R, p3=k, p4=rho
// kind 2: ewma: p0=alpha, p1=sigma, p2=k, p3=rho
// kind 3: soft-llt: p0=ql, p1=qs, p2=R, p3=k, p4=blend

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c = load_corpus(path);
    printf("reads=%llu samples=%zu\n", (unsigned long long)c.n_reads, c.total); fflush(stdout);
    double *sigmas = malloc(sizeof(double) * c.n_reads);
    for (uint64_t r = 0; r < c.n_reads; r++) sigmas[r] = read_sigma(c.sigs[r], c.lens[r]);
    size_t N = c.total + 16;
    res = malloc(sizeof(int32_t) * N); ctx_sig = malloc(sizeof(int32_t) * N); ctx_prev = malloc(sizeof(int32_t) * N);
    ctx_age = malloc(sizeof(int32_t) * N); ctx_comb = malloc(sizeof(int32_t) * N); ctx_comb2 = malloc(sizeof(int32_t) * N);
    ctx_comb3 = malloc(sizeof(int32_t) * N);
    Test tests[] = {
        {"kalman-ll Q=1 R=64 k=3.5", 0, 1, 64, 3.5, 0, 0},
        {"kalman-ll Q=4 R=64 k=3.5", 0, 4, 64, 3.5, 0, 0},
        {"kalman-ll Q=4 R=64 k=4", 0, 4, 64, 4, 0, 0},
        {"kalman-ll Q=4 R=64 k=3.5 rho=.15", 0, 4, 64, 3.5, 0.15, 0},
        {"kalman-llt ql=4 qs=.05 R=64 k=3.5", 1, 4, 0.05, 64, 3.5, 0},
        {"kalman-llt ql=8 qs=.05 R=64 k=3.5", 1, 8, 0.05, 64, 3.5, 0},
        {"kalman-llt ql=16 qs=.1 R=64 k=4", 1, 16, 0.1, 64, 4, 0},
        {"kalman-llt ql=16 qs=.1 R=64 k=4 rho=.15", 1, 16, 0.1, 64, 4, 0.15},
        {"kalman-llt ql=32 qs=.1 R=64 k=4", 1, 32, 0.1, 64, 4, 0},
        {"kalman-llt ql=16 qs=.2 R=64 k=4", 1, 16, 0.2, 64, 4, 0},
        {"kalman-llt ql=16 qs=.1 R=81 k=4", 1, 16, 0.1, 81, 4, 0},
        {"kalman-llt ql=16 qs=.1 R=49 k=4", 1, 16, 0.1, 49, 4, 0},
        {"kalman-llt ql=16 qs=.1 R=64 k=3.5", 1, 16, 0.1, 64, 3.5, 0},
        {"kalman-llt ql=16 qs=.1 R=64 k=4.5", 1, 16, 0.1, 64, 4.5, 0},
        {"ewma a=.20 k=3.5", 2, 0.20, 11.5, 3.5, 0, 0},
        {"soft-llt ql=16 qs=.1 R=64 k=4 b=.7", 3, 16, 0.1, 64, 4, 0.7},
        {"soft-llt ql=16 qs=.1 R=64 k=4 b=.5", 3, 16, 0.1, 64, 4, 0.5},
    };
    int nt = sizeof(tests)/sizeof(tests[0]);
    for (int t = 0; t < nt; t++) {
        gk = 0;
        for (uint64_t r = 0; r < c.n_reads; r++) {
            int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
            double sigma = sigmas[r];
            double level = s[0], slope = 0, P = tests[t].p1, Ps = 0.01;
            double sig_est = sigma;
            int age = 0; int32_t prev_r = 0;
            for (uint32_t i = 0; i < n; i++) {
                double x = s[i];
                double pred = (tests[t].kind == 0 || tests[t].kind == 2) ? level : level + slope;
                if (tests[t].kind == 0 || tests[t].kind == 1) pred += tests[t].p4 * prev_r;
                int32_t ri = (int32_t)llround(x - pred);
                push_res(ri, sig_est, prev_r < 0 ? -prev_r : prev_r, age);
                double e = x - pred;
                if (tests[t].kind == 0) {
                    double Q = tests[t].p0, R = tests[t].p1, k = tests[t].p2;
                    double sd = sqrt(P + R);
                    if (fabs(e) > k * sd) { level = x; P = R; age = 0; }
                    else { double S = P + R; double K = P / S; level += K * e; P = (1 - K) * P + Q; age++; }
                } else if (tests[t].kind == 1 || tests[t].kind == 3) {
                    double ql = tests[t].p0, qs = tests[t].p1, R = tests[t].p2, k = tests[t].p3;
                    double sd = sqrt(P + R);
                    if (fabs(e) > k * sd) {
                        if (tests[t].kind == 3) level = x * tests[t].p4 + (level + slope) * (1 - tests[t].p4);
                        else level = x;
                        slope = 0; P = R; Ps = 0.01; age = 0;
                    } else {
                        level += slope;
                        P = P + 2*Ps + Ps + ql; Ps = Ps + qs;
                        double S = P + R; double K = P / S; double Ks = Ps / S;
                        level += K * e; slope += Ks * e;
                        P = (1 - K) * P; Ps = (1 - K) * Ps;
                        age++;
                    }
                } else {
                    double alpha = tests[t].p0, k = tests[t].p2;
                    if (fabs(e) > k * tests[t].p1) { level = x; age = 0; }
                    else { level += alpha * e; age++; }
                }
                sig_est = 0.95 * sig_est + 0.05 * fabs(e) * 1.25;
                if (sig_est < 4) sig_est = 4;
                prev_r = ri;
            }
        }
        double H0 = entropy_i32(res, gk);
        double Hsig = cond_entropy_i32(res, ctx_sig, gk, 8);
        double Hprev = cond_entropy_i32(res, ctx_prev, gk, 8);
        double Hage = cond_entropy_i32(res, ctx_age, gk, 8);
        double Hcomb = cond_entropy_i32(res, ctx_comb, gk, 64);
        double Hcomb2 = cond_entropy_i32(res, ctx_comb2, gk, 64);
        double Hcomb3 = cond_entropy_i32(res, ctx_comb3, gk, 128);
        printf("%-38s H0=%.4f Hsig=%.4f Hprev=%.4f Hage=%.4f Hcomb=%.4f Hcomb2=%.4f Hcomb3=%.4f\n", tests[t].name, H0, Hsig, Hprev, Hage, Hcomb, Hcomb2, Hcomb3);
        fflush(stdout);
    }
    return 0;
}
