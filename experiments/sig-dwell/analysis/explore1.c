// Explore noise distribution, autocorrelation, and simple causal segmentation stats.
#include "common.h"

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c = load_corpus(path);
    printf("reads=%llu samples=%zu\n", (unsigned long long)c.n_reads, c.total);
    // 1) Quiet-region noise stats: samples where |diff| <= 30 for 8 consecutive diffs
    double sum = 0, sum2 = 0, sum4 = 0; size_t nq = 0;
    double ac_num[5] = {0}, ac_den = 0;
    int32_t *res = malloc(sizeof(int32_t) * (c.total + 16));
    int32_t *ctx = malloc(sizeof(int32_t) * (c.total + 16));
    // simple causal running-mean dwell predictor: reset when |x - mean| > k*sigma for m consecutive
    for (int mode = 0; mode < 4; mode++) {
        double k = mode == 0 ? 2.5 : mode == 1 ? 3.0 : mode == 2 ? 3.5 : 4.0;
        double sigma = 11.5; int m = 2;
        size_t kk = 0, nd = 0;
        for (uint64_t r = 0; r < c.n_reads; r++) {
            int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
            double lvl = s[0]; double sumd = s[0]; int cnt = 1; int out = 0; int dwell = 0;
            for (uint32_t i = 0; i < n; i++) {
                double x = s[i];
                double mean = sumd / cnt;
                int32_t ri = (int32_t)llround(x - mean);
                res[kk] = ri;
                int db = dwell < 2 ? 0 : dwell < 4 ? 1 : dwell < 8 ? 2 : dwell < 16 ? 3 : dwell < 32 ? 4 : dwell < 64 ? 5 : 6;
                int ab = ri < 0 ? -ri : ri; ab = ab < 6 ? 0 : ab < 12 ? 1 : ab < 24 ? 2 : 3;
                ctx[kk] = db * 4 + ab;
                kk++;
                if (fabs(x - mean) > k * sigma) {
                    out++;
                    if (out >= m) {
                        // start new dwell at i-out+1
                        size_t ns = i - out + 1;
                        // recompute sum for [ns..i]
                        sumd = 0; cnt = 0;
                        for (size_t j = ns; j <= i; j++) { sumd += s[j]; cnt++; }
                        out = 0; dwell = 0; nd++;
                        continue;
                    }
                } else out = 0;
                sumd += x; cnt++; dwell++;
            }
        }
        printf("causal running-mean k=%.1f: H0=%.4f H(ctx)=%.4f dwells/sample=%.4f\n", k, entropy_i32(res, c.total), cond_entropy_i32(res, ctx, c.total, 28), (double)nd / c.total);
    }
    // 2) quiet region stats using causal k=3.0 segmentation: collect residuals of samples in dwells age>=8
    {
        double k = 3.0, sigma = 11.5; int m = 2;
        size_t kk = 0;
        double qsum = 0, qsum2 = 0, qsum4 = 0; size_t nq = 0;
        double ac1 = 0, ac2 = 0, ac0 = 0;
        int32_t *qres = malloc(sizeof(int32_t) * (c.total + 16));
        for (uint64_t r = 0; r < c.n_reads; r++) {
            int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
            double sumd = s[0]; int cnt = 1; int out = 0; int dwell = 0;
            int32_t prev = 0;
            for (uint32_t i = 0; i < n; i++) {
                double x = s[i]; double mean = sumd / cnt;
                int32_t ri = (int32_t)llround(x - mean);
                if (dwell >= 8) {
                    qres[nq++] = ri;
                    double v = ri; qsum += v; qsum2 += v*v; qsum4 += v*v*v*v;
                    if (dwell >= 9) { ac1 += v * prev; ac0 += v*v; }
                }
                prev = ri;
                if (fabs(x - mean) > k * sigma) {
                    out++;
                    if (out >= m) {
                        size_t ns = i - out + 1; sumd = 0; cnt = 0;
                        for (size_t j = ns; j <= i; j++) { sumd += s[j]; cnt++; }
                        out = 0; dwell = 0; continue;
                    }
                } else out = 0;
                sumd += x; cnt++; dwell++;
            }
        }
        double mean = qsum / nq, var = qsum2 / nq - mean*mean;
        double kurt = (qsum4 / nq) / (var*var);
        printf("quiet (dwell>=8) n=%zu mean=%.3f std=%.3f kurt=%.3f ac1=%.4f H0=%.4f\n", nq, mean, sqrt(var), kurt, ac1/ac0, entropy_i32(qres, nq));
        free(qres);
    }
    free(res); free(ctx);
    return 0;
}
