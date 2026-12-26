// Signal F predictor exploration: compare causal predictors by H0 and H(ctx156).
// Build: clang -O3 -fwrapv -o pred pred.c -lm
#include "common.h"

#define RBASE 8192
#define RRANGE 16385

static double h0_of(const int32_t *ri, uint64_t N) {
    uint32_t *cnt = calloc(RRANGE, sizeof(uint32_t));
    for (uint64_t i = 0; i < N; i++) {
        int idx = ri[i] + RBASE;
        if (idx < 0) idx = 0;
        if (idx >= RRANGE) idx = RRANGE - 1;
        cnt[idx]++;
    }
    double h = entropy_counts(cnt, RRANGE, N);
    free(cnt);
    return h;
}

// ctx156 from features (same as sig-kalman)
static double hctx_of(const int32_t *ri, const uint8_t *ctx, uint64_t N) {
    uint32_t *cnt = calloc((size_t)156 * RRANGE, sizeof(uint32_t));
    uint32_t tot[156]; memset(tot, 0, sizeof(tot));
    for (uint64_t i = 0; i < N; i++) {
        int c = ctx[i];
        int idx = ri[i] + RBASE;
        if (idx < 0) idx = 0;
        if (idx >= RRANGE) idx = RRANGE - 1;
        cnt[(size_t)c * RRANGE + idx]++;
        tot[c]++;
    }
    double h = 0;
    for (int c = 0; c < 156; c++) if (tot[c]) h += entropy_counts(&cnt[(size_t)c * RRANGE], RRANGE, tot[c]) * (double)tot[c];
    free(cnt);
    return h / (double)N;
}

static inline int ctx156(uint32_t age, int32_t level, int32_t mean16, int32_t prev, int32_t stepsign, int32_t inv_std) {
    int64_t d = (int64_t)((level >> 8) - mean16);
    int64_t dn = (d * 16 * (int64_t)inv_std) >> 20;
    int64_t dnc = dn < -17 ? -17 : dn > 16 ? 16 : dn;
    uint64_t lv = LVL_TAB[(dnc + 17) & 63];
    uint64_t base;
    if (age < 2) base = (uint64_t)age * 6 + lv;
    else if (age < 4) base = 12 + lv;
    else {
        uint64_t ao = age < 16 ? 0 : 1;
        int32_t a = prev < 0 ? -prev : prev;
        int32_t ac = a > 63 ? 63 : a;
        uint64_t mag = MAG_TAB[ac & 63];
        base = 18 + (ao * 5 + mag) * 6 + lv;
    }
    return (int32_t)(base * 2 + (stepsign < 0 ? 1 : 0));
}

typedef struct { int32_t *ri; uint8_t *ctx; uint64_t N; } Out;

static Out alloc_out(const Corpus *c) {
    Out o;
    o.N = c->total_samples;
    o.ri = malloc(sizeof(int32_t) * o.N);
    o.ctx = malloc(o.N);
    return o;
}

// 1) Plateau running mean: reset when |x-p| > T; p = mean of samples since reset (cap W)
static void pred_plateau_mean(const Corpus *c, Out *o, int T, int W) {
    uint64_t off = 0;
    for (int r = 0; r < c->n_reads; r++) {
        uint32_t n = c->n[r];
        if (n == 0) continue;
        const int16_t *s = c->sig[r];
        int32_t p = s[0];
        int32_t cnt = 1;
        int32_t prev = 0;
        uint32_t age = 0;
        int32_t stepsign = 1;
        // per-read mean/std for ctx
        int64_t sum = 0; uint64_t sum2 = 0;
        for (uint32_t i = 0; i < n; i++) { sum += s[i]; sum2 += (uint64_t)((int64_t)s[i] * s[i]); }
        int64_t mean = sum / n;
        uint64_t var = sum2 / n > (uint64_t)(mean * mean) ? sum2 / n - (uint64_t)(mean * mean) : 0;
        int32_t stdq = (int32_t)isqrt64(var); if (stdq < 1) stdq = 1;
        int32_t inv_std = 1048576 / stdq;
        for (uint32_t i = 0; i < n; i++) {
            int32_t x = s[i];
            int32_t pred = p;
            int32_t ri = i == 0 ? 0 : x - pred;
            int32_t level_q8 = pred << 8;
            o->ctx[off + i] = (uint8_t)ctx156(age, level_q8, (int32_t)mean, prev, stepsign, inv_std);
            o->ri[off + i] = ri;
            if (i > 0) {
                int32_t a = ri < 0 ? -ri : ri;
                if (a > T) {
                    p = x; cnt = 1; age = 0; prev = 0; stepsign = ri < 0 ? -1 : 1;
                } else {
                    if (cnt < W) cnt++;
                    p += (x - p) / cnt;
                    age++; prev = ri;
                }
            }
        }
        off += n;
    }
}

// 2) Plateau least-squares line over last W samples since reset (reset when |x-pred|>T)
static void pred_plateau_line(const Corpus *c, Out *o, int T, int W) {
    uint64_t off = 0;
    for (int r = 0; r < c->n_reads; r++) {
        uint32_t n = c->n[r];
        if (n == 0) continue;
        const int16_t *s = c->sig[r];
        int32_t buf[64];
        int cnt = 0;
        int32_t prev = 0;
        uint32_t age = 0;
        int32_t stepsign = 1;
        int64_t sum = 0; uint64_t sum2 = 0;
        for (uint32_t i = 0; i < n; i++) { sum += s[i]; sum2 += (uint64_t)((int64_t)s[i] * s[i]); }
        int64_t mean = sum / n;
        uint64_t var = sum2 / n > (uint64_t)(mean * mean) ? sum2 / n - (uint64_t)(mean * mean) : 0;
        int32_t stdq = (int32_t)isqrt64(var); if (stdq < 1) stdq = 1;
        int32_t inv_std = 1048576 / stdq;
        for (uint32_t i = 0; i < n; i++) {
            int32_t x = s[i];
            int32_t pred;
            if (cnt == 0) pred = x;
            else if (cnt == 1) pred = buf[0];
            else {
                // least squares line over buf[0..cnt-1] (time indices 0..cnt-1), predict at cnt
                double sx = 0, sy = 0, sxx = 0, sxy = 0;
                for (int k = 0; k < cnt; k++) { sx += k; sy += buf[k]; sxx += (double)k * k; sxy += (double)k * buf[k]; }
                double den = cnt * sxx - sx * sx;
                double slope = den != 0 ? (cnt * sxy - sx * sy) / den : 0;
                double intercept = (sy - slope * sx) / cnt;
                pred = (int32_t)lrint(intercept + slope * cnt);
            }
            int32_t ri = i == 0 ? 0 : x - pred;
            o->ctx[off + i] = (uint8_t)ctx156(age, pred << 8, (int32_t)mean, prev, stepsign, inv_std);
            o->ri[off + i] = ri;
            if (i > 0) {
                int32_t a = ri < 0 ? -ri : ri;
                if (a > T) {
                    cnt = 0; age = 0; prev = 0; stepsign = ri < 0 ? -1 : 1;
                } else {
                    age++; prev = ri;
                }
            }
            if (cnt < W) buf[cnt++] = x;
            else { for (int k = 1; k < W; k++) buf[k - 1] = buf[k]; buf[W - 1] = x; }
        }
        off += n;
    }
}

// 3) Median of last 3 or 5 samples with reset
static void pred_median(const Corpus *c, Out *o, int T, int W) {
    uint64_t off = 0;
    for (int r = 0; r < c->n_reads; r++) {
        uint32_t n = c->n[r];
        if (n == 0) continue;
        const int16_t *s = c->sig[r];
        int32_t buf[16];
        int cnt = 0;
        int32_t prev = 0; uint32_t age = 0; int32_t stepsign = 1;
        int64_t sum = 0; uint64_t sum2 = 0;
        for (uint32_t i = 0; i < n; i++) { sum += s[i]; sum2 += (uint64_t)((int64_t)s[i] * s[i]); }
        int64_t mean = sum / n;
        uint64_t var = sum2 / n > (uint64_t)(mean * mean) ? sum2 / n - (uint64_t)(mean * mean) : 0;
        int32_t stdq = (int32_t)isqrt64(var); if (stdq < 1) stdq = 1;
        int32_t inv_std = 1048576 / stdq;
        for (uint32_t i = 0; i < n; i++) {
            int32_t x = s[i];
            int32_t pred;
            if (cnt == 0) pred = x;
            else {
                int32_t tmp[16];
                for (int k = 0; k < cnt; k++) tmp[k] = buf[k];
                for (int a = 1; a < cnt; a++) { int32_t v = tmp[a]; int b = a - 1; while (b >= 0 && tmp[b] > v) { tmp[b + 1] = tmp[b]; b--; } tmp[b + 1] = v; }
                pred = tmp[cnt / 2];
            }
            int32_t ri = i == 0 ? 0 : x - pred;
            o->ctx[off + i] = (uint8_t)ctx156(age, pred << 8, (int32_t)mean, prev, stepsign, inv_std);
            o->ri[off + i] = ri;
            if (i > 0) {
                int32_t a = ri < 0 ? -ri : ri;
                if (a > T) { cnt = 0; age = 0; prev = 0; stepsign = ri < 0 ? -1 : 1; }
                else { age++; prev = ri; }
            }
            if (cnt < W) buf[cnt++] = x;
            else { for (int k = 1; k < W; k++) buf[k - 1] = buf[k]; buf[W - 1] = x; }
        }
        off += n;
    }
}

// 4) Holt double exponential smoothing with reset
static void pred_holt(const Corpus *c, Out *o, double alpha, double beta, int T) {
    uint64_t off = 0;
    for (int r = 0; r < c->n_reads; r++) {
        uint32_t n = c->n[r];
        if (n == 0) continue;
        const int16_t *s = c->sig[r];
        double lvl = s[0], slp = 0;
        int32_t prev = 0; uint32_t age = 0; int32_t stepsign = 1;
        int64_t sum = 0; uint64_t sum2 = 0;
        for (uint32_t i = 0; i < n; i++) { sum += s[i]; sum2 += (uint64_t)((int64_t)s[i] * s[i]); }
        int64_t mean = sum / n;
        uint64_t var = sum2 / n > (uint64_t)(mean * mean) ? sum2 / n - (uint64_t)(mean * mean) : 0;
        int32_t stdq = (int32_t)isqrt64(var); if (stdq < 1) stdq = 1;
        int32_t inv_std = 1048576 / stdq;
        for (uint32_t i = 0; i < n; i++) {
            int32_t x = s[i];
            int32_t pred = (int32_t)lrint(lvl + slp);
            int32_t ri = i == 0 ? 0 : x - pred;
            o->ctx[off + i] = (uint8_t)ctx156(age, pred << 8, (int32_t)mean, prev, stepsign, inv_std);
            o->ri[off + i] = ri;
            if (i > 0) {
                int32_t a = ri < 0 ? -ri : ri;
                if (a > T) {
                    lvl = x; slp = 0; age = 0; prev = 0; stepsign = ri < 0 ? -1 : 1;
                } else {
                    double nl = alpha * x + (1 - alpha) * (lvl + slp);
                    slp = beta * (nl - lvl) + (1 - beta) * slp;
                    lvl = nl;
                    age++; prev = ri;
                }
            }
        }
        off += n;
    }
}

// 5) Kalman + AR(1) on residual (a/256)
static void pred_kalman_ar(const Corpus *c, Out *o, int a256) {
    uint64_t off = 0;
    for (int r = 0; r < c->n_reads; r++) {
        uint32_t n = c->n[r];
        if (n == 0) continue;
        const int16_t *s = c->sig[r];
        PredA p; predA_init(&p, s, n);
        int32_t prev_ri = 0;
        for (uint32_t i = 0; i < n; i++) {
            int32_t ctx = i == 0 ? 0 : predA_ctx(&p);
            int32_t pred_extra = (int32_t)(((int64_t)prev_ri * a256) >> 8);
            int32_t x = s[i];
            int32_t ri = 0;
            if (i > 0) {
                // run predictor with x adjusted? We want residual relative to kalman pred + AR correction.
                // Compute kalman residual first, then subtract AR prediction.
                int32_t rk = predA_step(&p, x);
                ri = rk - pred_extra;
                prev_ri = rk;
            }
            o->ctx[off + i] = (uint8_t)ctx;
            o->ri[off + i] = ri;
        }
        off += n;
    }
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c = load_ontr(path);
    Out o = alloc_out(&c);
    // baseline kalman
    {
        uint64_t off = 0;
        for (int r = 0; r < c.n_reads; r++) {
            uint32_t n = c.n[r];
            if (n == 0) continue;
            const int16_t *s = c.sig[r];
            PredA p; predA_init(&p, s, n);
            for (uint32_t i = 0; i < n; i++) {
                int32_t ctx = i == 0 ? 0 : predA_ctx(&p);
                int32_t ri = i == 0 ? 0 : predA_step(&p, s[i]);
                o.ctx[off + i] = (uint8_t)ctx;
                o.ri[off + i] = ri;
            }
            off += n;
        }
        printf("kalman baseline: H0=%.4f Hctx=%.4f\n", h0_of(o.ri, o.N), hctx_of(o.ri, o.ctx, o.N));
    }
    int Ts[] = {30, 45, 60};
    int Ws[] = {4, 8, 16};
    for (int ti = 0; ti < 3; ti++) for (int wi = 0; wi < 3; wi++) {
        pred_plateau_mean(&c, &o, Ts[ti], Ws[wi]);
        printf("plateau mean T=%d W=%d: H0=%.4f Hctx=%.4f\n", Ts[ti], Ws[wi], h0_of(o.ri, o.N), hctx_of(o.ri, o.ctx, o.N));
    }
    for (int ti = 0; ti < 2; ti++) for (int wi = 0; wi < 2; wi++) {
        pred_plateau_line(&c, &o, Ts[ti], Ws[wi]);
        printf("plateau line T=%d W=%d: H0=%.4f Hctx=%.4f\n", Ts[ti], Ws[wi], h0_of(o.ri, o.N), hctx_of(o.ri, o.ctx, o.N));
    }
    for (int ti = 0; ti < 2; ti++) for (int wi = 0; wi < 2; wi++) {
        int W = wi == 0 ? 3 : 5;
        pred_median(&c, &o, Ts[ti], W);
        printf("median T=%d W=%d: H0=%.4f Hctx=%.4f\n", Ts[ti], W, h0_of(o.ri, o.N), hctx_of(o.ri, o.ctx, o.N));
    }
    double alphas[] = {0.25, 0.4, 0.55};
    double betas[] = {0.05, 0.15, 0.3};
    for (int ai = 0; ai < 3; ai++) for (int bi = 0; bi < 3; bi++) {
        pred_holt(&c, &o, alphas[ai], betas[bi], 30);
        printf("holt a=%.2f b=%.2f T=30: H0=%.4f Hctx=%.4f\n", alphas[ai], betas[bi], h0_of(o.ri, o.N), hctx_of(o.ri, o.ctx, o.N));
    }
    int ars[] = {16, 32, 48};
    for (int ai = 0; ai < 3; ai++) {
        pred_kalman_ar(&c, &o, ars[ai]);
        printf("kalman+AR1 a=%d/256: H0=%.4f Hctx=%.4f\n", ars[ai], h0_of(o.ri, o.N), hctx_of(o.ri, o.ctx, o.N));
    }
    return 0;
}
