// Overall empirical highpass noise entropy (all samples) and flat-window check.
#include "common.h"
int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c = load_corpus(path);
    int32_t *h2 = malloc(sizeof(int32_t) * c.total);
    size_t nh = 0;
    double s2 = 0, s4 = 0;
    for (uint64_t r = 0; r < c.n_reads; r++) {
        const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
        for (uint32_t i = 1; i + 1 < n; i++) {
            int v = 2 * (int)s[i] - (int)s[i-1] - (int)s[i+1];
            h2[nh++] = v;
            double d = v; s2 += d * d; s4 += d * d * d * d;
        }
    }
    double var = s2 / nh, kurt = (s4 / nh) / (var * var);
    // entropy over range -600..600
    uint32_t *cnt = calloc(1201, sizeof(uint32_t));
    size_t out = 0;
    for (size_t i = 0; i < nh; i++) { int v = h2[i]; if (v >= -600 && v <= 600) { cnt[v + 600]++; out++; } }
    double H = 0;
    for (int i = 0; i < 1201; i++) if (cnt[i]) { double p = (double)cnt[i] / out; H -= p * log2(p); }
    double sigma = sqrt(var / 6.0);
    printf("ALL samples: n=%zu var(h2)=%.3f sigma=%.3f kurtosis=%.3f\n", nh, var, sigma, kurt);
    printf("ALL empirical H(h2)=%.4f bits (in-range %.6f) -> H_noise=%.4f bits/sample; Gaussian at sigma: %.4f\n",
           H, (double)out / nh, H - 1.0 - 0.5 * log2(1.5), 2.0471 + log2(sigma));
    return 0;
}
