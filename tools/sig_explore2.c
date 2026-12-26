// Deeper signal predictor exploration: Kalman/EWMA with change detection, oracle dwell segmentation,
// conditional entropy by context. Build: clang -O3 -o tools/sig_explore2 tools/sig_explore2.c -lm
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
// conditional entropy with context array ctx[] in [0, nctx)
static double cond_entropy(const int32_t *v, const int32_t *ctx, size_t n, int nctx) {
    static uint32_t cnt[64][MAXV]; static uint32_t tot[64];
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

typedef struct { int32_t *res; int32_t *ctx; size_t n; } Out;

// Kalman local-level filter with innovation-based step reset.
// Q = process noise variance (float), R = measurement noise variance, step_k = threshold in sigmas.
static size_t pred_kalman(const int16_t *s, size_t n, int32_t *res, int32_t *ctx, double Q, double R, double step_k) {
    double level = s[0], P = R;
    size_t steps = 0; int dwell = 0;
    for (size_t i = 0; i < n; i++) {
        double x = s[i];
        P += Q;
        double S = P + R;
        double r = x - level;
        double sd = sqrt(S);
        int32_t ri = (int32_t)llround(r);
        res[i] = ri;
        // context: dwell bucket (0..7) + activity bucket (0..3)
        int db = dwell < 1 ? 0 : dwell < 2 ? 1 : dwell < 4 ? 2 : dwell < 8 ? 3 : dwell < 16 ? 4 : dwell < 32 ? 5 : dwell < 64 ? 6 : 7;
        int ab = ri < 0 ? -ri : ri; ab = ab < 8 ? 0 : ab < 16 ? 1 : ab < 32 ? 2 : 3;
        ctx[i] = db * 4 + ab;
        if (fabs(r) > step_k * sd) {
            steps++; level = x; P = R; dwell = 0;
        } else {
            double K = P / S;
            level += K * r;
            P = (1.0 - K) * P;
            dwell++;
        }
    }
    return steps;
}

// EWMA with step reset: level += alpha*(x-level); if |r| > k*sigma -> reset.
static size_t pred_ewma2(const int16_t *s, size_t n, int32_t *res, int32_t *ctx, double alpha, double sigma, double k) {
    double level = s[0]; size_t steps = 0; int dwell = 0;
    for (size_t i = 0; i < n; i++) {
        double x = s[i]; double r = x - level; int32_t ri = (int32_t)llround(r);
        res[i] = ri;
        int db = dwell < 1 ? 0 : dwell < 2 ? 1 : dwell < 4 ? 2 : dwell < 8 ? 3 : dwell < 16 ? 4 : dwell < 32 ? 5 : dwell < 64 ? 6 : 7;
        int ab = ri < 0 ? -ri : ri; ab = ab < 8 ? 0 : ab < 16 ? 1 : ab < 32 ? 2 : 3;
        ctx[i] = db * 4 + ab;
        if (fabs(r) > k * sigma) { steps++; level = x; dwell = 0; }
        else { level += alpha * r; dwell++; }
    }
    return steps;
}

// Oracle-ish segmentation: detect steps with hysteresis on |x - running_mean| > k*sigma for m consecutive,
// then compute dwell mean; residual = x - round(dwell_mean) (non-causal, lower bound for dwell-mean coding).
static size_t pred_oracle(const int16_t *s, size_t n, int32_t *res, double sigma, double k, int m) {
    // First pass: segment. Use a simple greedy: maintain dwell start; compute mean; if |x-mean|>k*sigma for m samples, close dwell.
    size_t steps = 0; size_t start = 0; int out = 0;
    double sum = s[0]; size_t cnt = 1;
    for (size_t i = 1; i < n; i++) {
        double mean = sum / cnt;
        double r = s[i] - mean;
        if (fabs(r) > k * sigma) {
            out++;
            if (out >= m) {
                // close dwell [start, i-out], start new dwell at i-out+1
                size_t new_start = i - out + 1;
                double dm = sum / cnt;
                int32_t lv = (int32_t)llround(dm);
                for (size_t j = start; j < new_start; j++) res[j] = (int32_t)s[j] - lv;
                steps++;
                start = new_start; sum = 0; cnt = 0;
                for (size_t j = new_start; j <= i; j++) { sum += s[j]; cnt++; }
                out = 0;
            }
        } else { out = 0; sum += s[i]; cnt++; }
    }
    int32_t lv = (int32_t)llround(sum / cnt);
    for (size_t j = start; j < n; j++) res[j] = (int32_t)s[j] - lv;
    return steps;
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
    // per-read sigma from median |diff| (approx): use mean abs diff / 1.128 / sqrt(2) as robust-ish
    double *sigmas = malloc(sizeof(double) * n_reads);
    for (uint64_t r = 0; r < n_reads; r++) {
        int16_t *s = sigs[r]; uint32_t n = lens[r];
        double ad = 0; for (uint32_t i = 1; i < n; i++) ad += fabs((double)s[i] - s[i-1]);
        ad /= (n > 1 ? n - 1 : 1);
        sigmas[r] = ad / 1.128 / sqrt(2.0);
    }
    double smed = 0; { double *tmp = malloc(sizeof(double)*n_reads); memcpy(tmp, sigmas, sizeof(double)*n_reads);
        for (uint64_t i = 0; i < n_reads; i++) for (uint64_t j = i+1; j < n_reads; j++) if (tmp[j] < tmp[i]) { double t=tmp[i]; tmp[i]=tmp[j]; tmp[j]=t; }
        smed = tmp[n_reads/2]; free(tmp); }
    printf("sigma estimate median=%.2f\n", smed);

    // delta baseline
    size_t k = 0;
    for (uint64_t r = 0; r < n_reads; r++) { int16_t *s = sigs[r]; uint32_t n = lens[r];
        for (uint32_t i = 0; i < n; i++) res[k++] = i == 0 ? s[i] : (int32_t)s[i] - (int32_t)s[i-1]; }
    printf("delta H0=%.3f\n", entropy_i32(res, total));

    struct { const char *name; int kind; double a, b, c; } tests[] = {
        {"kalman Q=0.25 R=132 k=4", 0, 0.25, 132, 4},
        {"kalman Q=1 R=132 k=4", 0, 1, 132, 4},
        {"kalman Q=4 R=132 k=4", 0, 4, 132, 4},
        {"kalman Q=16 R=132 k=4", 0, 16, 132, 4},
        {"kalman Q=4 R=132 k=3", 0, 4, 132, 3},
        {"kalman Q=4 R=132 k=5", 0, 4, 132, 5},
        {"kalman Q=9 R=132 k=4", 0, 9, 132, 4},
        {"kalman Q=9 R=132 k=3.5", 0, 9, 132, 3.5},
        {"ewma a=.10 k=4", 1, 0.10, 11.5, 4},
        {"ewma a=.15 k=4", 1, 0.15, 11.5, 4},
        {"ewma a=.20 k=4", 1, 0.20, 11.5, 4},
        {"ewma a=.25 k=4", 1, 0.25, 11.5, 4},
        {"ewma a=.15 k=3.5", 1, 0.15, 11.5, 3.5},
        {"ewma a=.20 k=3.5", 1, 0.20, 11.5, 3.5},
        {"ewma a=.25 k=3.5", 1, 0.25, 11.5, 3.5},
        {"ewma a=.30 k=3.5", 1, 0.30, 11.5, 3.5},
    };
    int nt = sizeof(tests)/sizeof(tests[0]);
    for (int t = 0; t < nt; t++) {
        size_t steps = 0; k = 0;
        for (uint64_t r = 0; r < n_reads; r++) {
            int16_t *s = sigs[r]; uint32_t n = lens[r];
            if (tests[t].kind == 0) steps += pred_kalman(s, n, res + k, ctx + k, tests[t].a, tests[t].b, tests[t].c);
            else steps += pred_ewma2(s, n, res + k, ctx + k, tests[t].a, tests[t].b, tests[t].c);
            k += n;
        }
        printf("%-26s H0=%.3f  H(ctx)=%.3f  steps=%.4f\n", tests[t].name, entropy_i32(res, total), cond_entropy(res, ctx, total, 32), (double)steps/total);
    }
    // oracle segmentation
    for (int oi = 0; oi < 4; oi++) {
        double ks[4] = {3.0, 3.5, 4.0, 4.5}; int ms[4] = {2, 2, 2, 2};
        size_t steps = 0; k = 0;
        for (uint64_t r = 0; r < n_reads; r++) {
            int16_t *s = sigs[r]; uint32_t n = lens[r];
            steps += pred_oracle(s, n, res + k, sigmas[r], ks[oi], ms[oi]);
            k += n;
        }
        printf("oracle dwell-mean k=%.1f m=%d  H0=%.3f  steps=%.4f\n", ks[oi], ms[oi], entropy_i32(res, total), (double)steps/total);
    }
    return 0;
}
