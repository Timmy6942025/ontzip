// Soft Bayesian step filter (2-hypothesis moment-matched) vs hard-reset Kalman-LLT.
#include "common.h"

static double read_sigma(const int16_t *s, uint32_t n) {
    static uint32_t hist[1024]; memset(hist, 0, sizeof(hist));
    size_t tot = 0;
    for (uint32_t i = 1; i < n; i++) { int d = (int)s[i] - (int)s[i-1]; if (d < 0) d = -d; if (d < 1023) { hist[d]++; tot++; } }
    size_t acc = 0, target = tot / 2; int med = 0;
    for (int i = 0; i < 1023; i++) { acc += hist[i]; if (acc >= target) { med = i; break; } }
    double sig = med / 0.6745 / sqrt(2.0); if (sig < 3.0) sig = 3.0; return sig;
}
static int32_t *res, *ctx128, *ctx1024;
static size_t gk;
static inline int sb_of(double s) { return s < 8 ? 0 : s < 10 ? 1 : s < 12 ? 2 : s < 14 ? 3 : s < 17 ? 4 : s < 21 ? 5 : s < 27 ? 6 : 7; }
static inline int pb_of(int a) { return a < 3 ? 0 : a < 6 ? 1 : a < 10 ? 2 : a < 16 ? 3 : a < 24 ? 4 : a < 40 ? 5 : a < 70 ? 6 : 7; }

// soft filter: state level, slope, P, Ps (double); at each sample:
// S_noise = P_pred + R; S_step = S_step_var; w = p*N(e;0,S_step) / ((1-p)*N(e;0,S_noise) + p*N(e;0,S_step))
// level = pred + ((1-w)*K_noise + w*1)*e ; slope = (1-w)*(slope + Ks*e) ; P = (1-w)*P_upd + w*R ; Ps = (1-w)*Ps_upd
static void run_soft(const Corpus *c, const double *sigmas, double ql, double qs, double R, double p_step, double S_step, double *out_H0, double *out_Hc128, double *out_Hc1024) {
    gk = 0;
    for (uint64_t r = 0; r < c->n_reads; r++) {
        const int16_t *s = c->sigs[r]; uint32_t n = c->lens[r];
        double sig_est = sigmas[r];
        double level = s[0], slope = 0, P = R, Ps = 0.01;
        int32_t prev_r = 0;
        for (uint32_t i = 0; i < n; i++) {
            double x = s[i];
            double pred = level + slope;
            int32_t e = (int32_t)llround(x - pred);
            res[gk] = e;
            int sb = sb_of(sig_est), pb = pb_of(prev_r < 0 ? -prev_r : prev_r), sgn = prev_r < 0 ? 0 : 1;
            int lvb = pred < 500 ? 0 : pred < 650 ? 1 : pred < 750 ? 2 : pred < 850 ? 3 : pred < 950 ? 4 : pred < 1100 ? 5 : 6;
            ctx128[gk] = sb * 16 + pb * 2 + sgn;
            ctx1024[gk] = sb * 128 + pb * 16 + sgn * 8 + lvb;
            gk++;
            double Pp = P + 2*Ps + Ps + ql, Psp = Ps + qs;
            double S = Pp + R;
            double K = Pp / S, Ks = Psp / S;
            double ee = x - pred;
            double lw = log(p_step) - 0.5*log(S_step) - 0.5*ee*ee/S_step;
            double ln = log(1 - p_step) - 0.5*log(S) - 0.5*ee*ee/S;
            double w;
            if (lw > ln + 30) w = 1.0; else if (ln > lw + 30) w = 0.0; else w = 1.0 / (1.0 + exp(ln - lw));
            level = pred + ((1-w)*K + w) * ee;
            slope = (1-w) * (slope + Ks * ee);
            P = (1-w) * (1-K) * Pp + w * R;
            Ps = (1-w) * (1-K) * Psp + w * 0.01;
            sig_est = 0.95 * sig_est + 0.05 * fabs(ee) * 1.25;
            if (sig_est < 4) sig_est = 4;
            prev_r = e;
        }
    }
    *out_H0 = entropy_i32(res, gk);
    *out_Hc128 = cond_entropy_i32(res, ctx128, gk, 128);
    *out_Hc1024 = cond_entropy_i32(res, ctx1024, gk, 1024);
}

int main() {
    Corpus c = load_corpus("/Users/Timothy/ontzip/corpora/signal_subset.ontr");
    double *sigmas = malloc(sizeof(double) * c.n_reads);
    for (uint64_t r = 0; r < c.n_reads; r++) sigmas[r] = read_sigma(c.sigs[r], c.lens[r]);
    size_t N = c.total + 16;
    res = malloc(sizeof(int32_t) * N); ctx128 = malloc(sizeof(int32_t) * N); ctx1024 = malloc(sizeof(int32_t) * N);
    struct { const char *name; double ql, qs, R, p, Sstep; } tests[] = {
        {"soft ql=16 qs=.1 R=49 p=.05 S=10000", 16, 0.1, 49, 0.05, 10000},
        {"soft ql=16 qs=.1 R=49 p=.08 S=10000", 16, 0.1, 49, 0.08, 10000},
        {"soft ql=16 qs=.1 R=49 p=.08 S=40000", 16, 0.1, 49, 0.08, 40000},
        {"soft ql=16 qs=.1 R=49 p=.10 S=40000", 16, 0.1, 49, 0.10, 40000},
        {"soft ql=16 qs=.1 R=49 p=.12 S=40000", 16, 0.1, 49, 0.12, 40000},
        {"soft ql=16 qs=.1 R=49 p=.15 S=40000", 16, 0.1, 49, 0.15, 40000},
        {"soft ql=16 qs=.1 R=49 p=.08 S=20000", 16, 0.1, 49, 0.08, 20000},
        {"soft ql=16 qs=.1 R=49 p=.08 S=60000", 16, 0.1, 49, 0.08, 60000},
        {"soft ql=8 qs=.05 R=49 p=.08 S=40000", 8, 0.05, 49, 0.08, 40000},
        {"soft ql=32 qs=.1 R=49 p=.08 S=40000", 32, 0.1, 49, 0.08, 40000},
        {"soft ql=16 qs=.05 R=36 p=.08 S=40000", 16, 0.05, 36, 0.08, 40000},
        {"soft ql=16 qs=.1 R=64 p=.08 S=40000", 16, 0.1, 64, 0.08, 40000},
    };
    int nt = sizeof(tests)/sizeof(tests[0]);
    for (int t = 0; t < nt; t++) {
        double h0, h128, h1024;
        run_soft(&c, sigmas, tests[t].ql, tests[t].qs, tests[t].R, tests[t].p, tests[t].Sstep, &h0, &h128, &h1024);
        printf("%-42s H0=%.4f Hc128=%.4f Hc1024=%.4f\n", tests[t].name, h0, h128, h1024);
        fflush(stdout);
    }
    return 0;
}
