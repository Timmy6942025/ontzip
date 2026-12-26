// Causal predictor exploration + context-adaptive Rice simulation (Track D).
// Build: clang -O3 -o experiments/sig-fast/tools/predict experiments/sig-fast/tools/predict.c -lm
#include "ontr.h"
#include <math.h>

#define MAXV 65536
#define NCTX 64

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

static inline int32_t zz(int32_t x) {
    return x >= 0 ? x * 2 : -x * 2 - 1;
}

static inline int clampi(int x, int lo, int hi) { return x < lo ? lo : (x > hi ? hi : x); }

// Context from recent activity and dwell age.
typedef struct {
    int32_t prev_abs;   // EWMA of |r| * 16
    int age;            // samples since last detected step
    int prev_sign;
    int prev_r;
} CtxState;

static inline int ctx_of(const CtxState *cs) {
    int ab = cs->prev_abs >> 4; // ~ mean |r|
    int b = ab < 4 ? 0 : ab < 8 ? 1 : ab < 12 ? 2 : ab < 16 ? 3 : ab < 24 ? 4 : ab < 32 ? 5 : ab < 48 ? 6 : 7;
    int ageb = cs->age < 1 ? 0 : cs->age < 2 ? 1 : cs->age < 4 ? 2 : cs->age < 8 ? 3 : cs->age < 16 ? 4 : cs->age < 32 ? 5 : 6;
    return b * 7 + ageb; // 56 contexts
}

static inline void ctx_update(CtxState *cs, int32_t r, int is_step) {
    int a = r < 0 ? -r : r;
    cs->prev_abs += ((a << 4) - cs->prev_abs) >> 2;
    if (is_step) cs->age = 0; else if (cs->age < 1000000) cs->age++;
    cs->prev_sign = r < 0 ? -1 : (r > 0 ? 1 : 0);
    cs->prev_r = r;
}

// ---------- Predictors ----------
// Each fills res[] and ctx[] for a read; returns steps.

static size_t pred_delta(const int16_t *s, uint32_t n, int32_t *res, int32_t *ctx) {
    int32_t prev = 0;
    CtxState cs = {0, 100, 0, 0};
    size_t steps = 0;
    for (uint32_t i = 0; i < n; i++) {
        int32_t x = s[i];
        int32_t r = i == 0 ? x : x - prev;
        res[i] = r;
        ctx[i] = ctx_of(&cs);
        int st = (i > 0 && (r > 40 || r < -40));
        if (st) steps++;
        ctx_update(&cs, r, st);
        prev = x;
    }
    return steps;
}

// EWMA with step reset: level += (x-level) >> alpha_shift; reset if |r| > thresh.
static size_t pred_ewma(const int16_t *s, uint32_t n, int32_t *res, int32_t *ctx, int shift, int thresh) {
    int32_t level = s[0];
    CtxState cs = {0, 100, 0, 0};
    size_t steps = 0;
    for (uint32_t i = 0; i < n; i++) {
        int32_t x = s[i];
        int32_t r = x - level;
        res[i] = r;
        ctx[i] = ctx_of(&cs);
        int st = (r > thresh || r < -thresh);
        if (st) { steps++; level = x; }
        else { level += r >> shift; }
        ctx_update(&cs, r, st);
    }
    return steps;
}

// Plateau with slope: level += slope; slope damped; reset on |r| > thresh.
static size_t pred_plateau_slope(const int16_t *s, uint32_t n, int32_t *res, int32_t *ctx, int shift, int thresh, int slope_shift) {
    int32_t level = s[0], slope = 0;
    CtxState cs = {0, 100, 0, 0};
    size_t steps = 0;
    for (uint32_t i = 0; i < n; i++) {
        int32_t x = s[i];
        int32_t pred = level + slope;
        int32_t r = x - pred;
        res[i] = r;
        ctx[i] = ctx_of(&cs);
        int st = (r > thresh || r < -thresh);
        if (st) { steps++; level = x; slope = 0; }
        else {
            level = pred + (r >> shift);
            slope += ((r >> slope_shift) - slope) >> 3;
        }
        ctx_update(&cs, r, st);
    }
    return steps;
}

// 2-state Kalman local-linear-trend with hard step reset (double).
static size_t pred_kalman2(const int16_t *s, uint32_t n, int32_t *res, int32_t *ctx,
                           double ql, double qs, double R, double kstep, double damp) {
    double L = s[0], S = 0.0;
    double p00 = R, p01 = 0.0, p11 = qs;
    CtxState cs = {0, 100, 0, 0};
    size_t steps = 0;
    for (uint32_t i = 0; i < n; i++) {
        double x = (double)s[i];
        // predict
        L = L + S;
        S = S * damp;
        double np00 = p00 + 2.0 * p01 + p11 + ql;
        double np01 = p01 + p11;
        double np11 = p11 + qs;
        p00 = np00; p01 = np01; p11 = np11;
        double r = x - L;
        int32_t ri = (int32_t)llround(r);
        res[i] = ri;
        ctx[i] = ctx_of(&cs);
        double Sinnov = p00 + R;
        int st = fabs(r) > kstep * sqrt(Sinnov);
        if (st) {
            steps++;
            L = x; S = 0.0;
            p00 = R; p01 = 0.0; p11 = qs;
        } else {
            double K0 = p00 / Sinnov;
            double K1 = p01 / Sinnov;
            L += K0 * r;
            S += K1 * r;
            double a00 = p00 - K0 * p00;
            double a01 = p01 - K0 * p01;
            double a11 = p11 - K1 * p01;
            p00 = a00; p01 = a01; p11 = a11;
        }
        ctx_update(&cs, ri, st);
    }
    return steps;
}

// Integer 2-state Kalman-ish: fixed-point level/slope, adaptive step threshold.
// level, slope in Q8 (1/256 units). P approximated by fixed gains; step reset on |r| > thresh.
static size_t pred_kalman_int(const int16_t *s, uint32_t n, int32_t *res, int32_t *ctx,
                              int k_level, int k_slope, int thresh, int damp_shift) {
    int32_t level = (int32_t)s[0] << 8, slope = 0;
    CtxState cs = {0, 100, 0, 0};
    size_t steps = 0;
    for (uint32_t i = 0; i < n; i++) {
        int32_t x = (int32_t)s[i] << 8;
        int32_t pred = level + slope;
        int32_t r = x - pred;
        int32_t ri = (r + (r >= 0 ? 128 : -128)) >> 8;
        res[i] = ri;
        ctx[i] = ctx_of(&cs);
        int st = (ri > thresh || ri < -thresh);
        if (st) {
            steps++;
            level = x; slope = 0;
        } else {
            level = pred + ((r * k_level) >> 8);
            slope += ((r * k_slope) >> 8) - (slope >> damp_shift);
        }
        ctx_update(&cs, ri, st);
    }
    return steps;
}

// Soft Bayesian step update: Kalman local-linear-trend with innovation-dependent gain.
// Instead of hard reset, gain = K + w*(1-K) where w = posterior step probability from
// a two-component mixture (no-step innovation N(0,S) vs step innovation N(0,S+Qstep)).
static size_t pred_soft(const int16_t *s, uint32_t n, int32_t *res, int32_t *ctx,
                        double ql, double qs, double R, double pstep, double qstep, double damp) {
    double L = s[0], S = 0.0;
    double p00 = R, p01 = 0.0, p11 = qs;
    CtxState cs = {0, 100, 0, 0};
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
        res[i] = ri;
        ctx[i] = ctx_of(&cs);
        double Sinnov = p00 + R;
        // posterior step probability
        double l0 = (1.0 - pstep) * exp(-0.5 * r * r / Sinnov) / sqrt(Sinnov);
        double l1 = pstep * exp(-0.5 * r * r / (Sinnov + qstep)) / sqrt(Sinnov + qstep);
        double w = l1 / (l0 + l1 + 1e-300);
        int st = w > 0.5;
        if (st) steps++;
        // Kalman update for no-step mode
        double K0 = p00 / Sinnov;
        double K1 = p01 / Sinnov;
        double Lk = L + K0 * r;
        double Sk = S + K1 * r;
        // step mode: jump to x, slope 0
        double Ls = x, Ss = 0.0;
        L = (1.0 - w) * Lk + w * Ls;
        S = (1.0 - w) * Sk + w * Ss;
        // covariance: blend no-step posterior with reset covariance
        double a00 = p00 - K0 * p00;
        double a01 = p01 - K0 * p01;
        double a11 = p11 - K1 * p01;
        p00 = (1.0 - w) * a00 + w * R;
        p01 = (1.0 - w) * a01;
        p11 = (1.0 - w) * a11 + w * qs;
        ctx_update(&cs, ri, st);
    }
    return steps;
}

// Adaptive-threshold plateau: threshold scales with local activity (EWMA of |r|).
static size_t pred_adaptive(const int16_t *s, uint32_t n, int32_t *res, int32_t *ctx,
                            int shift, int thresh_mult, int thresh_shift, int slope_shift) {
    int32_t level = s[0], slope = 0;
    int32_t act = 16 << 4; // EWMA of |r| * 16, init 16
    CtxState cs = {0, 100, 0, 0};
    size_t steps = 0;
    for (uint32_t i = 0; i < n; i++) {
        int32_t x = s[i];
        int32_t pred = level + slope;
        int32_t r = x - pred;
        res[i] = r;
        ctx[i] = ctx_of(&cs);
        int32_t thresh = ((act >> 4) * thresh_mult) >> thresh_shift;
        if (thresh < 12) thresh = 12;
        int st = (r > thresh || r < -thresh);
        if (st) { steps++; level = x; slope = 0; }
        else {
            level = pred + (r >> shift);
            slope += ((r >> slope_shift) - slope) >> 3;
        }
        int a = r < 0 ? -r : r;
        act += ((a << 4) - act) >> 3;
        ctx_update(&cs, r, st);
    }
    return steps;
}

// ---------- Adaptive Rice simulation ----------
// Context-adaptive k per context, EWMA of u per context; escape for q >= ESC.
// Returns total bits.
static double rice_bits(const int32_t *res, const int32_t *ctx, size_t n, int nctx, int esc, int esc_bits, int adapt_shift) {
    double bits = 0.0;
    int64_t mean_u[NCTX];
    for (int c = 0; c < nctx; c++) mean_u[c] = 16 << 4; // 16.0 * 16
    for (size_t i = 0; i < n; i++) {
        int c = ctx[i];
        if (c < 0) c = 0;
        if (c >= nctx) c = nctx - 1;
        int32_t r = res[i];
        uint32_t u = (uint32_t)zz(r);
        // k = floor(log2(mean_u/16 * ln2)) = floor(log2(mean_u) - 4 - 0.53)
        int64_t m = mean_u[c];
        int k = 0;
        while (k < 16 && ((int64_t)16 << (k + 1)) * 1000 <= m * 693) k++;
        if (k > 16) k = 16;
        uint32_t q = u >> k;
        if (q >= (uint32_t)esc) bits += (double)(esc + 1 + esc_bits);
        else bits += (double)(q + 1 + k);
        mean_u[c] += (((int64_t)u << 4) - mean_u[c]) >> adapt_shift;
        if (mean_u[c] < 16) mean_u[c] = 16;
    }
    return bits;
}

static double rice_bits_fixed(const int32_t *res, const int32_t *ctx, size_t n, int nctx, int esc, int esc_bits, const int *k_tab) {
    double bits = 0.0;
    for (size_t i = 0; i < n; i++) {
        int c = ctx[i];
        if (c < 0) c = 0;
        if (c >= nctx) c = nctx - 1;
        int k = k_tab[c];
        uint32_t u = (uint32_t)zz(res[i]);
        uint32_t q = u >> k;
        if (q >= (uint32_t)esc) bits += (double)(esc + 1 + esc_bits);
        else bits += (double)(q + 1 + k);
    }
    return bits;
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "corpora/signal_subset.ontr";
    Ontr o = ontr_load(path);
    size_t N = o.total_samples;
    printf("reads=%llu samples=%zu\n", (unsigned long long)o.n_reads, N);
    int32_t *res = malloc(sizeof(int32_t) * N);
    int32_t *ctx = malloc(sizeof(int32_t) * N);
    uint32_t *hist = malloc(sizeof(uint32_t) * MAXV * NCTX);
    uint32_t *tot = malloc(sizeof(uint32_t) * NCTX);

    typedef struct { const char *name; int kind; double a, b, c, d, e; } Test;
    Test tests[] = {
        {"delta", 0, 0, 0, 0, 0, 0},
        {"ewma s=2 t=40", 1, 2, 40, 0, 0, 0},
        {"ewma s=3 t=40", 1, 3, 40, 0, 0, 0},
        {"ewma s=3 t=50", 1, 3, 50, 0, 0, 0},
        {"ewma s=4 t=50", 1, 4, 50, 0, 0, 0},
        {"plateau_slope s=3 t=40 ss=4", 2, 3, 40, 4, 0, 0},
        {"plateau_slope s=3 t=50 ss=5", 2, 3, 50, 5, 0, 0},
        {"kalman2 ql=4 qs=.05 R=64 k=3.5", 3, 4, 0.05, 64, 3.5, 1.0},
        {"kalman2 ql=4 qs=.05 R=64 k=3.5 d=.98", 3, 4, 0.05, 64, 3.5, 0.98},
        {"kalman2 ql=2 qs=.02 R=64 k=3.5 d=.98", 3, 2, 0.02, 64, 3.5, 0.98},
        {"kalman2 ql=8 qs=.05 R=64 k=3.5 d=.98", 3, 8, 0.05, 64, 3.5, 0.98},
        {"kalman2 ql=4 qs=.1 R=64 k=3.5 d=.98", 3, 4, 0.1, 64, 3.5, 0.98},
        {"kalman2 ql=4 qs=.05 R=49 k=3.5 d=.98", 3, 4, 0.05, 49, 3.5, 0.98},
        {"kalman2 ql=4 qs=.05 R=81 k=3.5 d=.98", 3, 4, 0.05, 81, 3.5, 0.98},
        {"kalman2 ql=4 qs=.05 R=64 k=3.0 d=.98", 3, 4, 0.05, 64, 3.0, 0.98},
        {"kalman2 ql=4 qs=.05 R=64 k=4.0 d=.98", 3, 4, 0.05, 64, 4.0, 0.98},
        {"kalman_int kl=64 ks=16 t=40 d=3", 4, 64, 16, 40, 3, 0},
        {"kalman_int kl=48 ks=12 t=40 d=3", 4, 48, 12, 40, 3, 0},
        {"kalman_int kl=64 ks=24 t=45 d=3", 4, 64, 24, 45, 3, 0},
        {"kalman_int kl=80 ks=16 t=45 d=3", 4, 80, 16, 45, 3, 0},
        {"soft ql=4 qs=.05 R=64 p=.02 qs=4000", 5, 4, 0.05, 64, 0.02, 4000},
        {"soft ql=4 qs=.05 R=64 p=.05 qs=4000", 5, 4, 0.05, 64, 0.05, 4000},
        {"soft ql=4 qs=.05 R=64 p=.02 qs=2000", 5, 4, 0.05, 64, 0.02, 2000},
        {"soft ql=4 qs=.05 R=64 p=.01 qs=8000", 5, 4, 0.05, 64, 0.01, 8000},
        {"adaptive s=3 tm=3 ts=1 ss=4", 6, 3, 3, 1, 4, 0},
        {"adaptive s=3 tm=2 ts=1 ss=4", 6, 3, 2, 1, 4, 0},
    };
    int nt = sizeof(tests) / sizeof(tests[0]);
    for (int t = 0; t < nt; t++) {
        size_t k = 0, steps = 0;
        for (uint64_t r = 0; r < o.n_reads; r++) {
            const int16_t *s = o.reads[r].samples;
            uint32_t n = o.reads[r].n;
            switch (tests[t].kind) {
                case 0: steps += pred_delta(s, n, res + k, ctx + k); break;
                case 1: steps += pred_ewma(s, n, res + k, ctx + k, (int)tests[t].a, (int)tests[t].b); break;
                case 2: steps += pred_plateau_slope(s, n, res + k, ctx + k, (int)tests[t].a, (int)tests[t].b, (int)tests[t].c); break;
                case 3: steps += pred_kalman2(s, n, res + k, ctx + k, tests[t].a, tests[t].b, tests[t].c, tests[t].d, tests[t].e); break;
                case 4: steps += pred_kalman_int(s, n, res + k, ctx + k, (int)tests[t].a, (int)tests[t].b, (int)tests[t].c, (int)tests[t].d); break;
                case 5: steps += pred_soft(s, n, res + k, ctx + k, tests[t].a, tests[t].b, tests[t].c, tests[t].d, tests[t].e, 0.98); break;
                case 6: steps += pred_adaptive(s, n, res + k, ctx + k, (int)tests[t].a, (int)tests[t].b, (int)tests[t].c, (int)tests[t].d); break;
            }
            k += n;
        }
        memset(hist, 0, sizeof(uint32_t) * MAXV * NCTX);
        memset(tot, 0, sizeof(uint32_t) * NCTX);
        for (size_t i = 0; i < N; i++) {
            int c = ctx[i];
            if (c < 0) c = 0;
            if (c >= NCTX) c = NCTX - 1;
            int v = res[i];
            if (v < -32768) v = -32768;
            if (v > 32767) v = 32767;
            hist[c * MAXV + (v + 32768)]++;
            tot[c]++;
        }
        double h0 = 0, hc = 0;
        for (int c = 0; c < NCTX; c++) {
            if (!tot[c]) continue;
            double h = entropy_hist(hist + c * MAXV, tot[c], MAXV);
            hc += h * (double)tot[c];
            h0 += h * (double)tot[c];
        }
        // h0 is wrong: sum over contexts of H_c * tot_c / N is conditional entropy; unconditional needs global hist
        // compute global hist separately
        uint32_t *gh = calloc(MAXV, sizeof(uint32_t));
        for (int c = 0; c < NCTX; c++) for (int v = 0; v < MAXV; v++) gh[v] += hist[c * MAXV + v];
        double h0g = entropy_hist(gh, N, MAXV);
        free(gh);
        hc /= (double)N;
        double rb = rice_bits(res, ctx, N, NCTX, 24, 17, 4) / (double)N;
        double rb2 = rice_bits(res, ctx, N, NCTX, 24, 17, 5) / (double)N;
        printf("%-42s H0=%.4f H(ctx)=%.4f steps=%.4f rice=%.4f/%.4f\n",
               tests[t].name, h0g, hc, (double)steps / (double)N, rb, rb2);
        fflush(stdout);
    }
    free(res); free(ctx); free(hist); free(tot);
    ontr_free(&o);
    return 0;
}
