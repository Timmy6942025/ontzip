// Predictor: double soft reference vs integer variants; parametric rANS model cross-entropy.
// Build: clang -O3 -o experiments/sig-fast/tools/predict4 experiments/sig-fast/tools/predict4.c -lm
#include "ontr.h"
#include <math.h>

#define MAXV 65536
#define NCTX 128

static double entropy_hist(const uint32_t *cnt, size_t n, int nbins) {
    double h = 0.0;
    for (int i = 0; i < nbins; i++) {
        if (cnt[i]) { double p = (double)cnt[i] / (double)n; h -= p * log2(p); }
    }
    return h;
}
static inline int32_t zz(int32_t x) { return x >= 0 ? x * 2 : -x * 2 - 1; }
static inline int clampi(int x, int lo, int hi) { return x < lo ? lo : (x > hi ? hi : x); }

typedef struct {
    int32_t res;
    uint16_t age;
    uint16_t act;
    int8_t prev_sign;
    uint16_t prev_abs;
    uint8_t wprev;
} Sample;

// Double soft reference; also accumulates average internals.
static size_t pred_soft_d(const int16_t *s, uint32_t n, Sample *out, double *stats) {
    double ql = 8, qs = 0.05, R = 64, pstep = 0.05, qstep = 4000, damp = 0.98;
    double L = s[0], S = 0.0;
    double p00 = R, p01 = 0.0, p11 = qs;
    int age = 100, act = 16 << 4, prev_sign = 0, prev_abs = 16;
    uint8_t wprev = 0;
    size_t steps = 0;
    for (uint32_t i = 0; i < n; i++) {
        double x = (double)s[i];
        L = L + S;
        S = S * damp;
        double np00 = p00 + 2.0 * p01 + p11 + ql;
        double np01 = p01 + p11;
        double np11 = p11 + qs;
        p00 = np00; p01 = np01; p11 = np11;
        double r = x - L;
        int32_t ri = (int32_t)llround(r);
        double Sinnov = p00 + R;
        double l0 = (1.0 - pstep) * exp(-0.5 * r * r / Sinnov) / sqrt(Sinnov);
        double l1 = pstep * exp(-0.5 * r * r / (Sinnov + qstep)) / sqrt(Sinnov + qstep);
        double w = l1 / (l0 + l1 + 1e-300);
        int st = w > 0.5;
        if (st) steps++;
        double K0 = p00 / Sinnov;
        double K1 = p01 / Sinnov;
        double Lk = L + K0 * r;
        double Sk = S + K1 * r;
        L = (1.0 - w) * Lk + w * x;
        S = (1.0 - w) * Sk;
        double a00 = p00 - K0 * p00;
        double a01 = p01 - K0 * p01;
        double a11 = p11 - K1 * p01;
        p00 = (1.0 - w) * a00 + w * R;
        p01 = (1.0 - w) * a01;
        p11 = (1.0 - w) * a11 + w * qs;
        out[i].res = ri;
        out[i].age = (uint16_t)(age > 65535 ? 65535 : age);
        out[i].act = (uint16_t)clampi(act, 0, 65535);
        out[i].prev_sign = (int8_t)prev_sign;
        out[i].prev_abs = (uint16_t)clampi(prev_abs, 0, 65535);
        out[i].wprev = wprev;
        int a = ri < 0 ? -ri : ri;
        act += ((a << 4) - act) >> 3;
        if (st) age = 0; else if (age < 65535) age++;
        prev_sign = ri < 0 ? -1 : (ri > 0 ? 1 : 0);
        prev_abs = a;
        wprev = (uint8_t)(w * 255.0 + 0.5);
        if (stats) {
            stats[0] += K0; stats[1] += K1; stats[2] += p00; stats[3] += p01; stats[4] += p11;
            stats[5] += w; stats[6] += Sinnov; stats[7] += fabs(r);
        }
    }
    return steps;
}

// Integer soft with damp before predict, fixed K0/K1, wtab.
static size_t pred_int_soft(const int16_t *s, uint32_t n, Sample *out,
                            int K0, int K1, int damp, const uint16_t *wtab, int wmax) {
    int32_t level = (int32_t)s[0] << 8, slope = 0;
    int age = 100, act = 16 << 4, prev_sign = 0, prev_abs = 16;
    uint8_t wprev = 0;
    size_t steps = 0;
    for (uint32_t i = 0; i < n; i++) {
        int32_t x = (int32_t)s[i] << 8;
        int32_t pred = level + slope;
        int32_t r = x - pred;
        int32_t ri = (r + (r >= 0 ? 128 : -128)) >> 8;
        int a = ri < 0 ? -ri : ri;
        int wi = a < wmax ? a : wmax;
        int w = wtab[wi];
        int32_t g = K0 + ((w * (256 - K0)) >> 8);
        level = pred + ((r * g) >> 8);
        int32_t sk = slope + ((r * K1) >> 8);
        slope = (sk * (256 - w)) >> 8;
        // damp before next predict
        slope -= (slope * damp) >> 8;
        out[i].res = ri;
        out[i].age = (uint16_t)(age > 65535 ? 65535 : age);
        out[i].act = (uint16_t)clampi(act, 0, 65535);
        out[i].prev_sign = (int8_t)prev_sign;
        out[i].prev_abs = (uint16_t)clampi(prev_abs, 0, 65535);
        out[i].wprev = wprev;
        int st = w > 128;
        if (st) steps++;
        act += ((a << 4) - act) >> 3;
        if (st) age = 0; else if (age < 65535) age++;
        prev_sign = ri < 0 ? -1 : (ri > 0 ? 1 : 0);
        prev_abs = a;
        wprev = (uint8_t)(w > 255 ? 255 : w);
    }
    return steps;
}

// Integer soft with adaptive scalar P (Q8), fixed K1, wtab.
static size_t pred_int_soft_p(const int16_t *s, uint32_t n, Sample *out,
                              int ql, int R, int K1, int damp, const uint16_t *wtab, int wmax) {
    int32_t level = (int32_t)s[0] << 8, slope = 0;
    int32_t p00 = R << 8;
    int age = 100, act = 16 << 4, prev_sign = 0, prev_abs = 16;
    uint8_t wprev = 0;
    size_t steps = 0;
    for (uint32_t i = 0; i < n; i++) {
        int32_t x = (int32_t)s[i] << 8;
        int32_t pred = level + slope;
        int32_t r = x - pred;
        int32_t ri = (r + (r >= 0 ? 128 : -128)) >> 8;
        int a = ri < 0 ? -ri : ri;
        int wi = a < wmax ? a : wmax;
        int w = wtab[wi];
        p00 += ql << 8;
        int32_t S = p00 + (R << 8);
        int32_t K0 = (int32_t)(((int64_t)p00 << 8) / S);
        int32_t g = K0 + ((w * (256 - K0)) >> 8);
        level = pred + ((r * g) >> 8);
        int32_t sk = slope + ((r * K1) >> 8);
        slope = (sk * (256 - w)) >> 8;
        slope -= (slope * damp) >> 8;
        int32_t a00 = p00 - ((K0 * p00) >> 8);
        p00 = (((256 - w) * a00) >> 8) + ((w * (R << 8)) >> 8);
        out[i].res = ri;
        out[i].age = (uint16_t)(age > 65535 ? 65535 : age);
        out[i].act = (uint16_t)clampi(act, 0, 65535);
        out[i].prev_sign = (int8_t)prev_sign;
        out[i].prev_abs = (uint16_t)clampi(prev_abs, 0, 65535);
        out[i].wprev = wprev;
        int st = w > 128;
        if (st) steps++;
        act += ((a << 4) - act) >> 3;
        if (st) age = 0; else if (age < 65535) age++;
        prev_sign = ri < 0 ? -1 : (ri > 0 ? 1 : 0);
        prev_abs = a;
        wprev = (uint8_t)(w > 255 ? 255 : w);
    }
    return steps;
}

// Integer soft with adaptive 2x2 covariance in fixed point (Q8 for P, Q16 for gains).
static size_t pred_int_kalman(const int16_t *s, uint32_t n, Sample *out,
                              int ql, int qs, int R, const uint16_t *wtab, int wmax, int damp) {
    int32_t level = (int32_t)s[0] << 8, slope = 0;
    // P entries in Q8 (units of variance * 256)
    int32_t p00 = R << 8, p01 = 0, p11 = qs << 8;
    int age = 100, act = 16 << 4, prev_sign = 0, prev_abs = 16;
    uint8_t wprev = 0;
    size_t steps = 0;
    for (uint32_t i = 0; i < n; i++) {
        int32_t x = (int32_t)s[i] << 8;
        int32_t pred = level + slope;
        int32_t r = x - pred;
        int32_t ri = (r + (r >= 0 ? 128 : -128)) >> 8;
        int a = ri < 0 ? -ri : ri;
        int wi = a < wmax ? a : wmax;
        int w = wtab[wi];
        // predict covariance
        int32_t np00 = p00 + 2 * p01 + p11 + (ql << 8);
        int32_t np01 = p01 + p11;
        int32_t np11 = p11 + (qs << 8);
        p00 = np00; p01 = np01; p11 = np11;
        int32_t S = p00 + (R << 8);
        // K0 = p00/S in Q8, K1 = p01/S in Q8
        int32_t K0 = (int32_t)(((int64_t)p00 << 8) / S);
        int32_t K1 = (int32_t)(((int64_t)p01 << 8) / S);
        int32_t g = K0 + ((w * (256 - K0)) >> 8);
        level = pred + ((r * g) >> 8);
        int32_t sk = slope + ((r * K1) >> 8);
        slope = (sk * (256 - w)) >> 8;
        slope -= (slope * damp) >> 8;
        // covariance update
        int32_t a00 = p00 - ((K0 * p00) >> 8);
        int32_t a01 = p01 - ((K0 * p01) >> 8);
        int32_t a11 = p11 - ((K1 * p01) >> 8);
        p00 = ((256 - w) * a00 >> 8) + ((w * (R << 8)) >> 8);
        p01 = ((256 - w) * a01) >> 8;
        p11 = ((256 - w) * a11 >> 8) + ((w * (qs << 8)) >> 8);
        out[i].res = ri;
        out[i].age = (uint16_t)(age > 65535 ? 65535 : age);
        out[i].act = (uint16_t)clampi(act, 0, 65535);
        out[i].prev_sign = (int8_t)prev_sign;
        out[i].prev_abs = (uint16_t)clampi(prev_abs, 0, 65535);
        out[i].wprev = wprev;
        int st = w > 128;
        if (st) steps++;
        act += ((a << 4) - act) >> 3;
        if (st) age = 0; else if (age < 65535) age++;
        prev_sign = ri < 0 ? -1 : (ri > 0 ? 1 : 0);
        prev_abs = a;
        wprev = (uint8_t)(w > 255 ? 255 : w);
    }
    return steps;
}

static void make_wtab(uint16_t *wtab, int wmax, double S, double qstep, double pstep) {
    for (int i = 0; i <= wmax; i++) {
        double r = (double)i;
        double l0 = (1.0 - pstep) * exp(-0.5 * r * r / S) / sqrt(S);
        double l1 = pstep * exp(-0.5 * r * r / (S + qstep)) / sqrt(S + qstep);
        double w = l1 / (l0 + l1 + 1e-300);
        wtab[i] = (uint16_t)clampi((int)(w * 256.0 + 0.5), 0, 256);
    }
}

static inline int ctx_act_sign(const Sample *s) {
    int ab = s->act >> 4;
    int b = ab < 4 ? 0 : ab < 8 ? 1 : ab < 12 ? 2 : ab < 16 ? 3 : ab < 24 ? 4 : ab < 32 ? 5 : ab < 48 ? 6 : 7;
    int sb = s->prev_sign < 0 ? 0 : s->prev_sign > 0 ? 1 : 2;
    return b * 3 + sb;
}
static inline int ctx_act_age(const Sample *s) {
    int ab = s->act >> 4;
    int b = ab < 4 ? 0 : ab < 8 ? 1 : ab < 12 ? 2 : ab < 16 ? 3 : ab < 24 ? 4 : ab < 32 ? 5 : ab < 48 ? 6 : 7;
    int ageb = s->age < 1 ? 0 : s->age < 2 ? 1 : s->age < 4 ? 2 : s->age < 8 ? 3 : s->age < 16 ? 4 : s->age < 32 ? 5 : 6;
    return b * 7 + ageb;
}
static inline int ctx_prevsign_age(const Sample *s) {
    int ab = s->prev_abs;
    int b = ab < 4 ? 0 : ab < 8 ? 1 : ab < 12 ? 2 : ab < 16 ? 3 : ab < 24 ? 4 : ab < 32 ? 5 : ab < 48 ? 6 : 7;
    int sb = s->prev_sign < 0 ? 0 : s->prev_sign > 0 ? 1 : 2;
    int ageb = s->age < 1 ? 0 : s->age < 2 ? 1 : s->age < 4 ? 2 : s->age < 8 ? 3 : 4;
    return (b * 3 + sb) * 5 + ageb;
}
typedef int (*CtxFn)(const Sample *);

// Parametric Gaussian model cross-entropy: per context, estimate sigma from E[r^2], build
// discretized Gaussian over [-255,255] + escape, normalize to 4096, compute -log2 p.
static void eval_gauss_model(const Sample *samples, size_t N, CtxFn fn, int nctx, const char *name) {
    double *sum2 = calloc(nctx, sizeof(double));
    uint32_t *tot = calloc(nctx, sizeof(uint32_t));
    for (size_t i = 0; i < N; i++) {
        int c = fn(&samples[i]); if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        double r = samples[i].res;
        sum2[c] += r * r; tot[c]++;
    }
    // build tables
    double *bits = calloc(nctx, sizeof(double));
    uint32_t *esc_cnt = calloc(nctx, sizeof(uint32_t));
    for (size_t i = 0; i < N; i++) {
        int c = fn(&samples[i]); if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        int r = samples[i].res;
        if (r < -255 || r > 255) { esc_cnt[c]++; continue; }
        double sigma = sqrt(sum2[c] / (double)tot[c]);
        if (sigma < 1.0) sigma = 1.0;
        // probability of symbol r under discretized Gaussian (bin width 1)
        double p = exp(-0.5 * (double)r * (double)r / (sigma * sigma)) / (sqrt(2.0 * M_PI) * sigma);
        bits[c] += -log2(p);
    }
    // escape: assume 17 raw bits + symbol prob (use 1/4096)
    double total_bits = 0;
    for (int c = 0; c < nctx; c++) {
        total_bits += bits[c] + (double)esc_cnt[c] * (17.0 + 12.0);
    }
    printf("  gauss_model %-14s n=%3d cross-entropy=%.4f (esc=%.4f)\n", name, nctx, total_bits / (double)N, (double)esc_cnt[0] / (double)N);
    free(sum2); free(tot); free(bits); free(esc_cnt);
}


// Two-component Gaussian mixture model per context: fit (p, s0, s1) from empirical data,
// compute cross-entropy over symbols [-255,255] + escape (17 raw bits).
static void eval_mixture_model(const Sample *samples, size_t N, CtxFn fn, int nctx, const char *name) {
    double *s0 = calloc(nctx, sizeof(double)), *s1 = calloc(nctx, sizeof(double));
    double *p1 = calloc(nctx, sizeof(double));
    uint32_t *tot = calloc(nctx, sizeof(uint32_t));
    uint32_t *big = calloc(nctx, sizeof(uint32_t));
    double *sum_small = calloc(nctx, sizeof(double)), *sum_big = calloc(nctx, sizeof(double));
    for (size_t i = 0; i < N; i++) {
        int c = fn(&samples[i]); if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        double r = samples[i].res;
        tot[c]++;
        if (r > 64 || r < -64) { big[c]++; sum_big[c] += r * r; }
        else sum_small[c] += r * r;
    }
    for (int c = 0; c < nctx; c++) {
        if (!tot[c]) { s0[c] = 12; s1[c] = 100; p1[c] = 0.1; continue; }
        uint32_t small = tot[c] - big[c];
        s0[c] = small ? sqrt(sum_small[c] / (double)small) : 12.0;
        if (s0[c] < 2.0) s0[c] = 2.0;
        s1[c] = big[c] ? sqrt(sum_big[c] / (double)big[c]) : 100.0;
        if (s1[c] < s0[c] * 1.5) s1[c] = s0[c] * 1.5;
        p1[c] = (double)big[c] / (double)tot[c];
        if (p1[c] < 0.005) p1[c] = 0.005;
        if (p1[c] > 0.5) p1[c] = 0.5;
    }
    double bits = 0.0;
    size_t esc = 0;
    for (size_t i = 0; i < N; i++) {
        int c = fn(&samples[i]); if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        int r = samples[i].res;
        if (r < -255 || r > 255) { esc++; bits += 17.0 + 12.0; continue; }
        double x = (double)r;
        double q0 = exp(-0.5 * x * x / (s0[c] * s0[c])) / (sqrt(2.0 * M_PI) * s0[c]);
        double q1 = exp(-0.5 * x * x / (s1[c] * s1[c])) / (sqrt(2.0 * M_PI) * s1[c]);
        double p = (1.0 - p1[c]) * q0 + p1[c] * q1;
        if (p < 1e-12) p = 1e-12;
        bits += -log2(p);
    }
    printf("  mixture_model %-14s n=%3d cross-entropy=%.4f esc=%.5f\n", name, nctx, bits / (double)N, (double)esc / (double)N);
    free(s0); free(s1); free(p1); free(tot); free(big); free(sum_small); free(sum_big);
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "corpora/signal_subset.ontr";
    Ontr o = ontr_load(path);
    size_t N = o.total_samples;
    Sample *samples = malloc(sizeof(Sample) * N);
    double stats[8] = {0};
    size_t k = 0, steps = 0;
    for (uint64_t r = 0; r < o.n_reads; r++) {
        steps += pred_soft_d(o.reads[r].samples, o.reads[r].n, samples + k, stats);
        k += o.reads[r].n;
    }
    printf("double soft: H0 stats K0=%.4f K1=%.4f p00=%.3f p01=%.3f p11=%.3f w=%.4f Sinnov=%.2f |r|=%.3f steps=%.4f\n",
           stats[0]/N, stats[1]/N, stats[2]/N, stats[3]/N, stats[4]/N, stats[5]/N, stats[6]/N, stats[7]/N, (double)steps/N);
    uint32_t *gh = calloc(MAXV, sizeof(uint32_t));
    for (size_t i = 0; i < N; i++) { int v = clampi(samples[i].res, -32768, 32767); gh[v + 32768]++; }
    printf("double soft H0=%.4f\n", entropy_hist(gh, N, MAXV));
    free(gh);
    eval_gauss_model(samples, N, ctx_act_sign, 24, "act_sign");
    eval_gauss_model(samples, N, ctx_act_age, 56, "act_age");
    eval_gauss_model(samples, N, ctx_prevsign_age, 120, "prevsign_age");
    eval_mixture_model(samples, N, ctx_act_sign, 24, "act_sign");
    eval_mixture_model(samples, N, ctx_act_age, 56, "act_age");
    eval_mixture_model(samples, N, ctx_prevsign_age, 120, "prevsign_age");

    uint16_t wtab[256];
    make_wtab(wtab, 63, 103.5, 4000.0, 0.05);
    typedef struct { const char *name; int kind; int a, b, c, d, e; } T;
    T tests[] = {
        {"int_soft K0=96 K1=2 d=5", 0, 96, 2, 5, 0, 0},
        {"int_soft_p ql=8 R=64 K1=2 d=5", 2, 8, 64, 2, 5, 0},
        {"int_soft_p ql=4 R=64 K1=2 d=5", 2, 4, 64, 2, 5, 0},
        {"int_soft_p ql=16 R=64 K1=2 d=5", 2, 16, 64, 2, 5, 0},
        {"int_soft_p ql=8 R=64 K1=0 d=5", 2, 8, 64, 0, 5, 0},
        {"int_soft_p ql=8 R=49 K1=2 d=5", 2, 8, 49, 2, 5, 0},
        {"int_soft_p ql=8 R=81 K1=2 d=5", 2, 8, 81, 2, 5, 0},
        {"int_soft_p ql=8 R=64 K1=2 d=8", 2, 8, 64, 2, 8, 0},
    };
    int nt = sizeof(tests) / sizeof(tests[0]);
    for (int t = 0; t < nt; t++) {
        size_t kk = 0, st = 0;
        for (uint64_t r = 0; r < o.n_reads; r++) {
            if (tests[t].kind == 0)
                st += pred_int_soft(o.reads[r].samples, o.reads[r].n, samples + kk, tests[t].a, tests[t].b, tests[t].c, wtab, 63);
            else if (tests[t].kind == 2)
                st += pred_int_soft_p(o.reads[r].samples, o.reads[r].n, samples + kk, tests[t].a, tests[t].b, tests[t].c, tests[t].d, wtab, 63);
            else
                st += pred_int_kalman(o.reads[r].samples, o.reads[r].n, samples + kk, tests[t].a, tests[t].b, tests[t].c, wtab, 63, tests[t].d);
            kk += o.reads[r].n;
        }
        uint32_t *h = calloc(MAXV, sizeof(uint32_t));
        for (size_t i = 0; i < N; i++) { int v = clampi(samples[i].res, -32768, 32767); h[v + 32768]++; }
        printf("%-34s H0=%.4f steps=%.4f\n", tests[t].name, entropy_hist(h, N, MAXV), (double)st / (double)N);
        free(h);
        fflush(stdout);
    }
    free(samples);
    ontr_free(&o);
    return 0;
}
