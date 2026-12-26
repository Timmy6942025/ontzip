// IMM (interacting multiple model) Bayesian change-point filter: measure predictive cross-entropy.
#include "common.h"

static double read_sigma(const int16_t *s, uint32_t n) {
    static uint32_t hist[1024]; memset(hist, 0, sizeof(hist));
    size_t tot = 0;
    for (uint32_t i = 1; i < n; i++) { int d = (int)s[i] - (int)s[i-1]; if (d < 0) d = -d; if (d < 1023) { hist[d]++; tot++; } }
    size_t acc = 0, target = tot / 2; int med = 0;
    for (int i = 0; i < 1023; i++) { acc += hist[i]; if (acc >= target) { med = i; break; } }
    double sig = med / 0.6745 / sqrt(2.0); if (sig < 3.0) sig = 3.0; return sig;
}

// 2-model IMM: model 0 = local linear trend (small ql, qs), model 1 = step (large ql, slope reset)
// State: level, slope, Pll, Pls, Pss. R measurement noise variance.
static double run_imm(const int16_t *s, uint32_t n, double sigma,
                      double ql0, double qs0, double ql1, double qs1, double R,
                      double p_step, double p_return, double *out_bits, size_t *out_n) {
    double R_eff = R * (sigma * sigma) / (12.0 * 12.0); // scale R with read sigma (R given at sigma=12)
    if (R_eff < 4.0) R_eff = 4.0;
    double mu0 = 0.99, mu1 = 0.01;
    double l0 = s[0], sl0 = 0, Pll0 = R_eff, Pls0 = 0, Pss0 = 0.01;
    double l1 = s[0], sl1 = 0, Pll1 = R_eff * 4, Pls1 = 0, Pss1 = 0.01;
    double bits = 0;
    for (uint32_t i = 0; i < n; i++) {
        double x = s[i];
        // mixing
        double c0 = mu0 * (1 - p_step) + mu1 * p_return;
        double c1 = mu0 * p_step + mu1 * (1 - p_return);
        double w00 = mu0 * (1 - p_step) / c0, w10 = mu1 * p_return / c0;
        double w01 = mu0 * p_step / c1, w11 = mu1 * (1 - p_return) / c1;
        double ml0 = w00 * l0 + w10 * l1, msl0 = w00 * sl0 + w10 * sl1;
        double ml1 = w01 * l0 + w11 * l1, msl1 = w01 * sl0 + w11 * sl1;
        // mixed covariances (approx: weighted average of covariances + spread)
        double mPll0 = w00 * Pll0 + w10 * Pll1, mPls0 = w00 * Pls0 + w10 * Pls1, mPss0 = w00 * Pss0 + w10 * Pss1;
        double mPll1 = w01 * Pll0 + w11 * Pll1, mPls1 = w01 * Pls0 + w11 * Pls1, mPss1 = w01 * Pss0 + w11 * Pss1;
        // model 0 prediction (local linear trend)
        double pl0 = ml0 + msl0;
        double Pll0p = mPll0 + 2*mPls0 + mPss0 + ql0;
        double Pls0p = mPls0 + mPss0;
        double Pss0p = mPss0 + qs0;
        // model 1 prediction (step: level random walk with large ql1, slope reset to 0 with small variance)
        double pl1 = ml1;
        double Pll1p = mPll1 + ql1;
        double Pls1p = 0;
        double Pss1p = qs1;
        // innovations
        double e0 = x - pl0, S0 = Pll0p + R_eff;
        double e1 = x - pl1, S1 = Pll1p + R_eff;
        double L0 = exp(-0.5 * e0 * e0 / S0) / sqrt(S0);
        double L1 = exp(-0.5 * e1 * e1 / S1) / sqrt(S1);
        double p0 = c0 * L0, p1 = c1 * L1;
        double psum = p0 + p1;
        if (psum < 1e-300) psum = 1e-300;
        double px = psum / 2.5066282746310002; // 1/sqrt(2pi)
        bits += -log2(px);
        mu0 = p0 / psum; mu1 = p1 / psum;
        // Kalman updates
        double K0 = Pll0p / S0;
        double Ks0 = Pls0p / S0;
        l0 = pl0 + K0 * e0; sl0 = msl0 + Ks0 * e0;
        Pll0 = (1 - K0) * Pll0p; Pls0 = (1 - K0) * Pls0p; Pss0 = Pss0p - Ks0 * Pls0p;
        if (Pss0 < 1e-6) Pss0 = 1e-6;
        double K1 = Pll1p / S1;
        l1 = pl1 + K1 * e1; sl1 = 0;
        Pll1 = (1 - K1) * Pll1p; Pls1 = 0; Pss1 = Pss1p;
    }
    *out_bits = bits; *out_n = n;
    return bits / n;
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c = load_corpus(path);
    printf("reads=%llu samples=%zu\n", (unsigned long long)c.n_reads, c.total); fflush(stdout);
    double *sigmas = malloc(sizeof(double) * c.n_reads);
    for (uint64_t r = 0; r < c.n_reads; r++) sigmas[r] = read_sigma(c.sigs[r], c.lens[r]);
    struct { const char *name; double ql0, qs0, ql1, qs1, R, p_step, p_return; } tests[] = {
        {"imm ql0=1 qs0=.05 ql1=400 qs1=1 R=100 p=.05 pr=.5", 1, 0.05, 400, 1, 100, 0.05, 0.5},
        {"imm ql0=2 qs0=.05 ql1=400 qs1=1 R=100 p=.05 pr=.5", 2, 0.05, 400, 1, 100, 0.05, 0.5},
        {"imm ql0=4 qs0=.05 ql1=400 qs1=1 R=100 p=.05 pr=.5", 4, 0.05, 400, 1, 100, 0.05, 0.5},
        {"imm ql0=2 qs0=.1 ql1=400 qs1=1 R=100 p=.05 pr=.5", 2, 0.1, 400, 1, 100, 0.05, 0.5},
        {"imm ql0=2 qs0=.05 ql1=1000 qs1=1 R=100 p=.05 pr=.5", 2, 0.05, 1000, 1, 100, 0.05, 0.5},
        {"imm ql0=2 qs0=.05 ql1=400 qs1=1 R=100 p=.08 pr=.5", 2, 0.05, 400, 1, 100, 0.08, 0.5},
        {"imm ql0=2 qs0=.05 ql1=400 qs1=1 R=100 p=.08 pr=.3", 2, 0.05, 400, 1, 100, 0.08, 0.3},
        {"imm ql0=2 qs0=.05 ql1=400 qs1=1 R=100 p=.08 pr=.7", 2, 0.05, 400, 1, 100, 0.08, 0.7},
        {"imm ql0=2 qs0=.05 ql1=400 qs1=1 R=64 p=.08 pr=.5", 2, 0.05, 400, 1, 64, 0.08, 0.5},
        {"imm ql0=2 qs0=.05 ql1=400 qs1=1 R=144 p=.08 pr=.5", 2, 0.05, 400, 1, 144, 0.08, 0.5},
        {"imm ql0=1 qs0=.02 ql1=400 qs1=1 R=100 p=.08 pr=.5", 1, 0.02, 400, 1, 100, 0.08, 0.5},
        {"imm ql0=4 qs0=.02 ql1=400 qs1=1 R=100 p=.08 pr=.5", 4, 0.02, 400, 1, 100, 0.08, 0.5},
    };
    int nt = sizeof(tests)/sizeof(tests[0]);
    for (int t = 0; t < nt; t++) {
        double bits = 0; size_t nn = 0;
        for (uint64_t r = 0; r < c.n_reads; r++) {
            double b; size_t n;
            run_imm(c.sigs[r], c.lens[r], sigmas[r], tests[t].ql0, tests[t].qs0, tests[t].ql1, tests[t].qs1, tests[t].R, tests[t].p_step, tests[t].p_return, &b, &n);
            bits += b; nn += n;
        }
        printf("%-52s bits/sample=%.4f  B/sample=%.4f\n", tests[t].name, bits/nn, bits/nn/8.0);
        fflush(stdout);
    }
    return 0;
}
