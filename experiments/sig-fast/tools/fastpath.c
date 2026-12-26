// Fast-path simulation: frozen-predictor 16-sample runs + 1-state soft predictor.
// Build: clang -O3 -o experiments/sig-fast/tools/fastpath experiments/sig-fast/tools/fastpath.c -lm
#include "ontr.h"
#include <math.h>

#define MAXV 65536
static inline int32_t zz(int32_t x) { return x >= 0 ? x * 2 : -x * 2 - 1; }
static inline int clampi(int x, int lo, int hi) { return x < lo ? lo : (x > hi ? hi : x); }

static const uint16_t WTAB[64] = {
    2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 4, 4, 5, 5, 6,
    7, 8, 9, 11, 13, 16, 19, 23, 29, 35, 43, 53, 64, 78, 94, 112,
    130, 150, 169, 186, 202, 215, 226, 234, 241, 245, 249, 251, 253, 254, 255, 255,
    255, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256
};

typedef struct { int32_t level, slope, act, age; } P1;

static inline int32_t p1_round(const P1 *p) { return (p->level + 128) >> 8; }
static inline int32_t p1_update(P1 *p, int32_t x) {
    int32_t pred = p->level;
    int32_t ri = x - ((pred + 128) >> 8);
    int32_t r = (x << 8) - pred;
    int a = ri < 0 ? -ri : ri;
    int w = WTAB[a < 63 ? a : 63];
    int g = 96 + ((w * 160) >> 8);
    p->level = pred + (int32_t)(((int64_t)r * g) >> 8);
    p->act += ((a << 4) - p->act) >> 3;
    if (w > 128) p->age = 0; else if (p->age < 65535) p->age++;
    return ri;
}

static double entropy_hist(const uint32_t *cnt, size_t n, int nbins) {
    double h = 0.0;
    for (int i = 0; i < nbins; i++) if (cnt[i]) { double p = (double)cnt[i] / (double)n; h -= p * log2(p); }
    return h;
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "corpora/signal_subset.ontr";
    Ontr o = ontr_load(path);
    size_t N = o.total_samples;
    int32_t *res = malloc(sizeof(int32_t) * N);
    uint8_t *inrun = calloc(N, 1);
    // pass 1: normal residuals for H0
    size_t k = 0;
    for (uint64_t r = 0; r < o.n_reads; r++) {
        const int16_t *s = o.reads[r].samples;
        uint32_t n = o.reads[r].n;
        P1 p = { (int32_t)s[0] << 8, 0, 256, 100 };
        for (uint32_t i = 0; i < n; i++) res[k + i] = p1_update(&p, s[i]);
        k += n;
    }
    uint32_t *gh = calloc(MAXV, sizeof(uint32_t));
    for (size_t i = 0; i < N; i++) gh[clampi(res[i], -32768, 32767) + 32768]++;
    printf("1-state soft H0=%.4f\n", entropy_hist(gh, N, MAXV));
    free(gh);

    // pass 2: greedy 16-sample frozen runs with k bits (k=5,6,7,8)
    for (int kk = 5; kk <= 8; kk++) {
        size_t runs = 0, run_samples = 0, normal_samples = 0;
        double run_bits = 0, normal_bits = 0;
        size_t kk_idx = 0;
        for (uint64_t r = 0; r < o.n_reads; r++) {
            const int16_t *s = o.reads[r].samples;
            uint32_t n = o.reads[r].n;
            P1 p = { (int32_t)s[0] << 8, 0, 256, 100 };
            uint32_t i = 0;
            while (i < n) {
                if (i + 16 <= n) {
                    int32_t pr = p1_round(&p);
                    int ok = 1;
                    for (int j = 0; j < 16; j++) {
                        int32_t ri = (int32_t)s[i + j] - pr;
                        uint32_t u = (uint32_t)zz(ri);
                        if (u >= (1u << kk)) { ok = 0; break; }
                    }
                    if (ok) {
                        runs++;
                        run_samples += 16;
                        run_bits += 3.0 + 16.0 * kk;
                        i += 16;
                        continue;
                    }
                }
                // normal sample: update predictor, code with oracle-ish Rice k=5 (approx)
                int32_t ri = p1_update(&p, s[i]);
                uint32_t u = (uint32_t)zz(ri);
                uint32_t q = u >> 5;
                normal_bits += q >= 32 ? 50.0 : (double)(q + 1 + 5);
                normal_samples++;
                i++;
            }
        }
        double total = run_bits + normal_bits;
        printf("run k=%d: runs=%zu (%.4f of samples) run_bits=%.4f normal_bits=%.4f total=%.4f bits/sample\n",
               kk, runs, (double)run_samples / (double)N, run_bits / (double)N, normal_bits / (double)N, total / (double)N);
    }
    free(res); free(inrun);
    ontr_free(&o);
    return 0;
}
