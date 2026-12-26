// Predictor tuning + context + Rice/rANS model analysis (Track D).
// Build: clang -O3 -o experiments/sig-fast/tools/predict2 experiments/sig-fast/tools/predict2.c -lm
#include "ontr.h"
#include <math.h>

#define MAXV 65536
#define NCTX 128

static double entropy_hist(const uint32_t *cnt, size_t n, int nbins) {
    double h = 0.0;
    for (int i = 0; i < nbins; i++) {
        if (cnt[i]) {
            double p = (double)cnt[i] / (double)n;
            h -= p * log2(p);
        }
    }
    return h;
}

static inline int32_t zz(int32_t x) { return x >= 0 ? x * 2 : -x * 2 - 1; }
static inline int clampi(int x, int lo, int hi) { return x < lo ? lo : (x > hi ? hi : x); }

typedef struct {
    int32_t res;
    uint8_t wq;      // step posterior * 255
    uint16_t age;    // samples since step (capped 65535)
    uint16_t act;    // EWMA |r| * 16
    uint16_t sig;    // EWMA r^2, sqrt * 16
    int8_t prev_sign;
    uint16_t prev_abs;
} Sample;

// Soft Bayesian Kalman local-linear-trend; stores per-sample state.
static size_t pred_soft(const int16_t *s, uint32_t n, Sample *out,
                        double ql, double qs, double R, double pstep, double qstep, double damp, int robust) {
    double L = s[0], S = 0.0;
    double p00 = R, p01 = 0.0, p11 = qs;
    int age = 100;
    double act = 16.0, var = 16.0 * 16.0;
    int prev_sign = 0, prev_abs = 16;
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
        double l0, l1;
        if (robust) {
            // Student-t with nu=4: (1 + r^2/(nu*S))^(-(nu+1)/2) / sqrt(S)
            double a0 = 1.0 + r * r / (4.0 * Sinnov);
            double a1 = 1.0 + r * r / (4.0 * (Sinnov + qstep));
            l0 = (1.0 - pstep) / (sqrt(Sinnov) * a0 * a0 * sqrt(a0));
            l1 = pstep / (sqrt(Sinnov + qstep) * a1 * a1 * sqrt(a1));
        } else {
            l0 = (1.0 - pstep) * exp(-0.5 * r * r / Sinnov) / sqrt(Sinnov);
            l1 = pstep * exp(-0.5 * r * r / (Sinnov + qstep)) / sqrt(Sinnov + qstep);
        }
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
        // state for contexts
        out[i].res = ri;
        out[i].wq = (uint8_t)clampi((int)(w * 255.0 + 0.5), 0, 255);
        out[i].age = (uint16_t)(age > 65535 ? 65535 : age);
        out[i].act = (uint16_t)clampi((int)(act * 16.0 + 0.5), 0, 65535);
        out[i].sig = (uint16_t)clampi((int)(sqrt(var) * 16.0 + 0.5), 0, 65535);
        out[i].prev_sign = (int8_t)prev_sign;
        out[i].prev_abs = (uint16_t)clampi(prev_abs, 0, 65535);
        int a = ri < 0 ? -ri : ri;
        act += ((double)a - act) * 0.125;
        var += ((double)ri * (double)ri - var) * 0.0625;
        if (st) age = 0; else if (age < 65535) age++;
        prev_sign = ri < 0 ? -1 : (ri > 0 ? 1 : 0);
        prev_abs = a;
    }
    return steps;
}

static inline int ctx_act_age(const Sample *s) {
    int ab = s->act >> 4;
    int b = ab < 4 ? 0 : ab < 8 ? 1 : ab < 12 ? 2 : ab < 16 ? 3 : ab < 24 ? 4 : ab < 32 ? 5 : ab < 48 ? 6 : 7;
    int ageb = s->age < 1 ? 0 : s->age < 2 ? 1 : s->age < 4 ? 2 : s->age < 8 ? 3 : s->age < 16 ? 4 : s->age < 32 ? 5 : 6;
    return b * 7 + ageb;
}
static inline int ctx_w_age(const Sample *s) {
    int wb = s->wq >> 5; // 0..7
    int ageb = s->age < 1 ? 0 : s->age < 2 ? 1 : s->age < 4 ? 2 : s->age < 8 ? 3 : s->age < 16 ? 4 : s->age < 32 ? 5 : 6;
    return wb * 7 + ageb;
}
static inline int ctx_sig_age(const Sample *s) {
    int sg = s->sig >> 4;
    int b = sg < 6 ? 0 : sg < 8 ? 1 : sg < 10 ? 2 : sg < 12 ? 3 : sg < 15 ? 4 : sg < 20 ? 5 : sg < 30 ? 6 : 7;
    int ageb = s->age < 1 ? 0 : s->age < 2 ? 1 : s->age < 4 ? 2 : s->age < 8 ? 3 : s->age < 16 ? 4 : s->age < 32 ? 5 : 6;
    return b * 7 + ageb;
}
static inline int ctx_prev_sign_age(const Sample *s) {
    int ab = s->prev_abs;
    int b = ab < 4 ? 0 : ab < 8 ? 1 : ab < 12 ? 2 : ab < 16 ? 3 : ab < 24 ? 4 : ab < 32 ? 5 : ab < 48 ? 6 : 7;
    int sb = s->prev_sign < 0 ? 0 : s->prev_sign > 0 ? 1 : 2;
    int ageb = s->age < 1 ? 0 : s->age < 2 ? 1 : s->age < 4 ? 2 : s->age < 8 ? 3 : 4;
    return (b * 3 + sb) * 5 + ageb; // 120 contexts
}
static inline int ctx_w_sig(const Sample *s) {
    int wb = s->wq >> 5;
    int sg = s->sig >> 4;
    int b = sg < 6 ? 0 : sg < 8 ? 1 : sg < 10 ? 2 : sg < 12 ? 3 : sg < 15 ? 4 : sg < 20 ? 5 : sg < 30 ? 6 : 7;
    return wb * 8 + b; // 64
}
static inline int ctx_act_sign(const Sample *s) {
    int ab = s->act >> 4;
    int b = ab < 4 ? 0 : ab < 8 ? 1 : ab < 12 ? 2 : ab < 16 ? 3 : ab < 24 ? 4 : ab < 32 ? 5 : ab < 48 ? 6 : 7;
    int sb = s->prev_sign < 0 ? 0 : s->prev_sign > 0 ? 1 : 2;
    return b * 3 + sb; // 24
}

typedef int (*CtxFn)(const Sample *);

static void eval_context(const Sample *samples, size_t N, CtxFn fn, int nctx, const char *name) {
    uint32_t *hist = calloc((size_t)nctx * MAXV, sizeof(uint32_t));
    uint32_t *tot = calloc((size_t)nctx, sizeof(uint32_t));
    for (size_t i = 0; i < N; i++) {
        int c = fn(&samples[i]);
        if (c < 0) c = 0;
        if (c >= nctx) c = nctx - 1;
        int v = samples[i].res;
        if (v < -32768) v = -32768;
        if (v > 32767) v = 32767;
        hist[(size_t)c * MAXV + (v + 32768)]++;
        tot[c]++;
    }
    double hc = 0.0;
    for (int c = 0; c < nctx; c++) {
        if (tot[c]) hc += entropy_hist(hist + (size_t)c * MAXV, tot[c], MAXV) * (double)tot[c];
    }
    hc /= (double)N;
    // oracle fixed-k Rice per context
    double rice_oracle = 0.0;
    int ksum = 0, kn = 0;
    for (int c = 0; c < nctx; c++) {
        if (!tot[c]) continue;
        double best = 1e30;
        int bestk = 0;
        for (int k = 0; k <= 16; k++) {
            double bits = 0.0;
            for (int v = 0; v < MAXV; v++) {
                uint32_t cnt = hist[(size_t)c * MAXV + v];
                if (!cnt) continue;
                uint32_t u = (uint32_t)zz(v - 32768);
                uint32_t q = u >> k;
                double b = q >= 32 ? (32 + 1 + 17) : (double)(q + 1 + k);
                bits += b * (double)cnt;
            }
            if (bits < best) { best = bits; bestk = k; }
        }
        rice_oracle += best;
        ksum += bestk * (int)tot[c];
        kn += (int)tot[c];
    }
    rice_oracle /= (double)N;
    printf("  ctx %-16s nctx=%3d H(ctx)=%.4f  rice_oracle_k=%.4f (avg k=%.2f)\n", name, nctx, hc, rice_oracle, (double)ksum / (double)kn);
    free(hist); free(tot);
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "corpora/signal_subset.ontr";
    Ontr o = ontr_load(path);
    size_t N = o.total_samples;
    printf("reads=%llu samples=%zu\n", (unsigned long long)o.n_reads, N);
    Sample *samples = malloc(sizeof(Sample) * N);

    typedef struct { const char *name; double ql, qs, R, p, qstep, damp; int robust; } PTest;
    PTest tests[] = {
        {"soft ql=4 qs=.05 R=64 p=.05 q=4000", 4, 0.05, 64, 0.05, 4000, 0.98, 0},
        {"soft ql=8 qs=.05 R=64 p=.05 q=4000", 8, 0.05, 64, 0.05, 4000, 0.98, 0},
        {"soft ql=8 qs=.05 R=64 p=.02 q=4000", 8, 0.05, 64, 0.02, 4000, 0.98, 0},
        {"soft ql=8 qs=.05 R=64 p=.05 q=2000", 8, 0.05, 64, 0.05, 2000, 0.98, 0},
        {"soft ql=8 qs=.05 R=64 p=.05 q=8000", 8, 0.05, 64, 0.05, 8000, 0.98, 0},
        {"soft ql=8 qs=.05 R=64 p=.10 q=4000", 8, 0.05, 64, 0.10, 4000, 0.98, 0},
        {"soft ql=8 qs=.05 R=49 p=.05 q=4000", 8, 0.05, 49, 0.05, 4000, 0.98, 0},
        {"soft ql=8 qs=.05 R=81 p=.05 q=4000", 8, 0.05, 81, 0.05, 4000, 0.98, 0},
        {"soft ql=8 qs=.1 R=64 p=.05 q=4000", 8, 0.1, 64, 0.05, 4000, 0.98, 0},
        {"soft ql=8 qs=.05 R=64 p=.05 q=4000 d=1", 8, 0.05, 64, 0.05, 4000, 1.0, 0},
        {"soft ql=8 qs=.05 R=64 p=.05 q=4000 d=.95", 8, 0.05, 64, 0.05, 4000, 0.95, 0},
        {"robust ql=8 qs=.05 R=64 p=.05 q=4000", 8, 0.05, 64, 0.05, 4000, 0.98, 1},
        {"robust ql=8 qs=.05 R=64 p=.02 q=4000", 8, 0.05, 64, 0.02, 4000, 0.98, 1},
        {"robust ql=8 qs=.05 R=64 p=.05 q=2000", 8, 0.05, 64, 0.05, 2000, 0.98, 1},
        {"robust ql=8 qs=.05 R=64 p=.05 q=8000", 8, 0.05, 64, 0.05, 8000, 0.98, 1},
        {"robust ql=8 qs=.05 R=64 p=.10 q=4000", 8, 0.05, 64, 0.10, 4000, 0.98, 1},
        {"robust ql=4 qs=.05 R=64 p=.05 q=4000", 4, 0.05, 64, 0.05, 4000, 0.98, 1},
        {"robust ql=16 qs=.05 R=64 p=.05 q=4000", 16, 0.05, 64, 0.05, 4000, 0.98, 1},
    };
    int nt = sizeof(tests) / sizeof(tests[0]);
    for (int t = 0; t < nt; t++) {
        size_t k = 0, steps = 0;
        for (uint64_t r = 0; r < o.n_reads; r++) {
            steps += pred_soft(o.reads[r].samples, o.reads[r].n, samples + k,
                               tests[t].ql, tests[t].qs, tests[t].R, tests[t].p, tests[t].qstep, tests[t].damp, tests[t].robust);
            k += o.reads[r].n;
        }
        uint32_t *gh = calloc(MAXV, sizeof(uint32_t));
        for (size_t i = 0; i < N; i++) {
            int v = samples[i].res;
            if (v < -32768) v = -32768;
            if (v > 32767) v = 32767;
            gh[v + 32768]++;
        }
        double h0 = entropy_hist(gh, N, MAXV);
        free(gh);
        printf("%-44s H0=%.4f steps=%.4f\n", tests[t].name, h0, (double)steps / (double)N);
        if (t == 0 || t == 11) {
            eval_context(samples, N, ctx_act_age, 56, "act_age");
            eval_context(samples, N, ctx_w_age, 56, "w_age");
            eval_context(samples, N, ctx_sig_age, 56, "sig_age");
            eval_context(samples, N, ctx_prev_sign_age, 120, "prevsign_age");
            eval_context(samples, N, ctx_w_sig, 64, "w_sig");
            eval_context(samples, N, ctx_act_sign, 24, "act_sign");
        }
        fflush(stdout);
    }
    free(samples);
    ontr_free(&o);
    return 0;
}
