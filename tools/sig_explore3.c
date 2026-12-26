// Signal exploration 3: Kalman with tuned R, causal contexts, Potts-like dwell segmentation stats.
// Build: clang -O3 -o tools/sig_explore3 tools/sig_explore3.c -lm
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

static uint8_t *read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(n); if (fread(b, 1, n, f) != (size_t)n) exit(1);
    fclose(f); *out_len = n; return b;
}
#define MAXV 65536
static double entropy_i32(const int32_t *v, size_t n) {
    static uint32_t cnt[MAXV]; memset(cnt, 0, sizeof(cnt));
    for (size_t i = 0; i < n; i++) { int32_t x = v[i] + 32768; if (x < 0) x = 0; if (x >= MAXV) x = MAXV - 1; cnt[x]++; }
    double h = 0;
    for (int i = 0; i < MAXV; i++) if (cnt[i]) { double p = (double)cnt[i] / n; h -= p * log2(p); }
    return h;
}
static double cond_entropy(const int32_t *v, const int32_t *ctx, size_t n, int nctx) {
    static uint32_t cnt[128][MAXV]; static uint32_t tot[128];
    memset(cnt, 0, sizeof(cnt)); memset(tot, 0, sizeof(tot));
    for (size_t i = 0; i < n; i++) {
        int c = ctx[i]; if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        int32_t x = v[i] + 32768; if (x < 0) x = 0; if (x >= MAXV) x = MAXV - 1;
        cnt[c][x]++; tot[c]++;
    }
    double h = 0;
    for (int c = 0; c < nctx; c++) if (tot[c]) {
        double hc = 0;
        for (int i = 0; i < MAXV; i++) if (cnt[c][i]) { double p = (double)cnt[c][i] / tot[c]; hc -= p * log2(p); }
        h += hc * tot[c];
    }
    return h / n;
}

// Kalman local-level with step reset; causal context: dwell bucket (8) * prev-activity bucket (4) = 32.
static size_t pred_kalman(const int16_t *s, size_t n, int32_t *res, int32_t *ctx, double Q, double R, double step_k) {
    double level = s[0], P = R;
    size_t steps = 0; int dwell = 0; int prev_ab = 0;
    for (size_t i = 0; i < n; i++) {
        double x = s[i];
        P += Q;
        double S = P + R;
        double r = x - level;
        double sd = sqrt(S);
        int32_t ri = (int32_t)llround(r);
        res[i] = ri;
        int db = dwell < 1 ? 0 : dwell < 2 ? 1 : dwell < 4 ? 2 : dwell < 8 ? 3 : dwell < 16 ? 4 : dwell < 32 ? 5 : dwell < 64 ? 6 : 7;
        ctx[i] = db * 4 + prev_ab;
        int ab = ri < 0 ? -ri : ri; ab = ab < 6 ? 0 : ab < 12 ? 1 : ab < 24 ? 2 : 3;
        prev_ab = ab;
        if (fabs(r) > step_k * sd) { steps++; level = x; P = R; dwell = 0; }
        else { double K = P / S; level += K * r; P = (1.0 - K) * P; dwell++; }
    }
    return steps;
}

// Potts-ish iterative segmentation: returns per-sample residual vs dwell mean, fills dwell stats.
static size_t pred_potts(const int16_t *s, size_t n, int32_t *res, double sigma, double k, int m, double *out_dwell_sigma, size_t *out_dwells) {
    // pass 1: greedy segmentation
    size_t cap = n / 2 + 16;
    int32_t *means = malloc(sizeof(int32_t) * cap);
    size_t nd = 0; size_t start = 0; int out = 0; double sum = s[0]; size_t cnt = 1;
    for (size_t i = 1; i < n; i++) {
        double mean = sum / cnt;
        if (fabs((double)s[i] - mean) > k * sigma) {
            out++;
            if (out >= m) {
                size_t ns = i - out + 1;
                means[nd++] = (int32_t)llround(sum / cnt);
                start = ns; sum = 0; cnt = 0;
                for (size_t j = ns; j <= i; j++) { sum += s[j]; cnt++; }
                out = 0;
            }
        } else { out = 0; sum += s[i]; cnt++; }
    }
    means[nd++] = (int32_t)llround(sum / cnt);
    // pass 2: reassign each sample to nearest dwell mean (respecting order: monotone assignment via Viterbi-lite)
    // simple: for each sample, find nearest mean among current and next dwell (greedy with dwell order)
    size_t di = 0; size_t dwell_start = 0;
    // recompute boundaries from means: assign each sample to nearest mean with monotone constraint
    // Use DP? Too heavy; instead do a simple forward pass: stay in current dwell unless next mean is closer for m consecutive.
    int out2 = 0;
    for (size_t i = 0; i < n; i++) {
        int32_t cur = means[di];
        int32_t nxt = di + 1 < nd ? means[di + 1] : cur;
        if (di + 1 < nd && abs((int)s[i] - nxt) < abs((int)s[i] - cur)) {
            out2++;
            if (out2 >= m) { di++; out2 = 0; }
        } else out2 = 0;
        res[i] = (int32_t)s[i] - means[di];
    }
    // dwell sigma stats
    double ssum = 0, ssq = 0; size_t sc = 0; size_t dcount = 0; size_t i = 0; size_t d = 0;
    while (i < n) {
        size_t j = i;
        // find run of same assigned mean index: recompute assignment quickly
        // (we didn't store di; recompute by matching res + means is messy) -- skip per-dwell sigma for now
        break;
    }
    free(means);
    *out_dwells = nd;
    *out_dwell_sigma = 0;
    return nd;
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "corpora/signal_subset.ontr";
    size_t len; uint8_t *buf = read_file(path, &len);
    uint64_t n_reads; memcpy(&n_reads, buf + 8, 8);
    size_t pos = 16;
    int16_t **sigs = malloc(sizeof(void*) * n_reads); uint32_t *lens = malloc(sizeof(uint32_t) * n_reads);
    size_t total = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        pos += 16 + 34;
        uint32_t ns; memcpy(&ns, buf + pos, 4); pos += 4;
        sigs[r] = (int16_t *)(buf + pos); lens[r] = ns; pos += (size_t)ns * 2; total += ns;
    }
    printf("reads=%llu samples=%zu\n", (unsigned long long)n_reads, total);
    int32_t *res = malloc(sizeof(int32_t) * (total + 16));
    int32_t *ctx = malloc(sizeof(int32_t) * (total + 16));
    struct { const char *name; double Q, R, k; } tests[] = {
        {"kalman Q=0.25 R=64 k=3", 0.25, 64, 3},
        {"kalman Q=0.5 R=64 k=3", 0.5, 64, 3},
        {"kalman Q=1 R=64 k=3", 1, 64, 3},
        {"kalman Q=2 R=64 k=3", 2, 64, 3},
        {"kalman Q=4 R=64 k=3", 4, 64, 3},
        {"kalman Q=1 R=64 k=3.5", 1, 64, 3.5},
        {"kalman Q=2 R=64 k=3.5", 2, 64, 3.5},
        {"kalman Q=2 R=64 k=4", 2, 64, 4},
        {"kalman Q=4 R=64 k=3.5", 4, 64, 3.5},
        {"kalman Q=4 R=64 k=4", 4, 64, 4},
        {"kalman Q=8 R=64 k=4", 8, 64, 4},
        {"kalman Q=1 R=49 k=3.5", 1, 49, 3.5},
        {"kalman Q=2 R=49 k=3.5", 2, 49, 3.5},
        {"kalman Q=4 R=49 k=3.5", 4, 49, 3.5},
        {"kalman Q=2 R=81 k=3.5", 2, 81, 3.5},
        {"kalman Q=4 R=81 k=3.5", 4, 81, 3.5},
    };
    int nt = sizeof(tests)/sizeof(tests[0]);
    for (int t = 0; t < nt; t++) {
        size_t steps = 0; size_t k = 0;
        for (uint64_t r = 0; r < n_reads; r++) {
            int16_t *s = sigs[r]; uint32_t n = lens[r];
            steps += pred_kalman(s, n, res + k, ctx + k, tests[t].Q, tests[t].R, tests[t].k);
            k += n;
        }
        printf("%-26s H0=%.3f  H(ctx)=%.3f  steps=%.4f\n", tests[t].name, entropy_i32(res, total), cond_entropy(res, ctx, total, 32), (double)steps/total);
    }
    // Potts segmentation stats
    for (int oi = 0; oi < 4; oi++) {
        double ks[4] = {2.5, 3.0, 3.5, 4.0};
        size_t k = 0; size_t nd = 0;
        for (uint64_t r = 0; r < n_reads; r++) {
            int16_t *s = sigs[r]; uint32_t n = lens[r];
            double ds; size_t d;
            nd += pred_potts(s, n, res + k, 8.0, ks[oi], 2, &ds, &d);
            k += n;
        }
        printf("potts k=%.1f  H0=%.3f  dwells=%zu (%.4f/sample)\n", ks[oi], entropy_i32(res, total), nd, (double)nd/total);
    }
    return 0;
}
