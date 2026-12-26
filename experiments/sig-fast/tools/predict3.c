// Integer soft-Kalman predictor tuning + valid contexts + Rice/rANS model analysis (Track D).
// Build: clang -O3 -o experiments/sig-fast/tools/predict3 experiments/sig-fast/tools/predict3.c -lm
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
    uint16_t age;
    uint16_t act;      // EWMA |r| * 16
    uint16_t sig;      // EWMA r^2, sqrt * 16
    int8_t prev_sign;
    uint16_t prev_abs;
    uint8_t wprev;     // lagged step weight (valid context)
} Sample;

// Integer soft-Kalman 2-state. wtab has 64 entries (0..256) indexed by min(|ri|,63).
static size_t pred_int_soft(const int16_t *s, uint32_t n, Sample *out,
                            int K0, int K1, int damp, const uint16_t *wtab, int wmax) {
    int32_t level = (int32_t)s[0] << 8, slope = 0;
    int age = 100;
    int act = 16 << 4, var = 16 * 16 * 16; // var*16? use sig = sqrt(var)*16
    int prev_sign = 0, prev_abs = 16;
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
        // Kalman-like update
        int32_t g = K0 + ((w * (256 - K0)) >> 8);
        level = pred + ((r * g) >> 8);
        int32_t sk = slope + ((r * K1) >> 8);
        slope = (sk * (256 - w)) >> 8;
        slope -= (slope * damp) >> 8;
        // store
        out[i].res = ri;
        out[i].age = (uint16_t)(age > 65535 ? 65535 : age);
        out[i].act = (uint16_t)clampi(act, 0, 65535);
        out[i].sig = (uint16_t)clampi(var >> 4, 0, 65535);
        out[i].prev_sign = (int8_t)prev_sign;
        out[i].prev_abs = (uint16_t)clampi(prev_abs, 0, 65535);
        out[i].wprev = wprev;
        int st = w > 128;
        if (st) steps++;
        act += ((a << 4) - act) >> 3;
        var += ((ri * ri) - var) >> 4;
        if (st) age = 0; else if (age < 65535) age++;
        prev_sign = ri < 0 ? -1 : (ri > 0 ? 1 : 0);
        prev_abs = a;
        wprev = (uint8_t)(w > 255 ? 255 : w);
    }
    return steps;
}

// 1-state soft EWMA: level += (r * gtab[|ri|]) >> 8.
static size_t pred_int_soft1(const int16_t *s, uint32_t n, Sample *out, const uint16_t *gtab, int gmax) {
    int32_t level = (int32_t)s[0] << 8;
    int age = 100;
    int act = 16 << 4, var = 16 * 16 * 16;
    int prev_sign = 0, prev_abs = 16;
    uint8_t wprev = 0;
    size_t steps = 0;
    for (uint32_t i = 0; i < n; i++) {
        int32_t x = (int32_t)s[i] << 8;
        int32_t r = x - level;
        int32_t ri = (r + (r >= 0 ? 128 : -128)) >> 8;
        int a = ri < 0 ? -ri : ri;
        int wi = a < gmax ? a : gmax;
        int g = gtab[wi];
        level += (r * g) >> 8;
        out[i].res = ri;
        out[i].age = (uint16_t)(age > 65535 ? 65535 : age);
        out[i].act = (uint16_t)clampi(act, 0, 65535);
        out[i].sig = (uint16_t)clampi(var >> 4, 0, 65535);
        out[i].prev_sign = (int8_t)prev_sign;
        out[i].prev_abs = (uint16_t)clampi(prev_abs, 0, 65535);
        out[i].wprev = wprev;
        int st = g > 128;
        if (st) steps++;
        act += ((a << 4) - act) >> 3;
        var += ((ri * ri) - var) >> 4;
        if (st) age = 0; else if (age < 65535) age++;
        prev_sign = ri < 0 ? -1 : (ri > 0 ? 1 : 0);
        prev_abs = a;
        wprev = (uint8_t)(g > 255 ? 255 : g);
    }
    return steps;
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
static inline int ctx_wprev_age(const Sample *s) {
    int wb = s->wprev >> 5;
    int ageb = s->age < 1 ? 0 : s->age < 2 ? 1 : s->age < 4 ? 2 : s->age < 8 ? 3 : s->age < 16 ? 4 : s->age < 32 ? 5 : 6;
    return wb * 7 + ageb;
}
static inline int ctx_wprev_act(const Sample *s) {
    int wb = s->wprev >> 5;
    int ab = s->act >> 4;
    int b = ab < 4 ? 0 : ab < 8 ? 1 : ab < 12 ? 2 : ab < 16 ? 3 : ab < 24 ? 4 : ab < 32 ? 5 : ab < 48 ? 6 : 7;
    return wb * 8 + b;
}

static inline int ctx_act_only(const Sample *s) {
    int ab = s->act >> 4;
    return ab < 4 ? 0 : ab < 8 ? 1 : ab < 12 ? 2 : ab < 16 ? 3 : ab < 24 ? 4 : ab < 32 ? 5 : ab < 48 ? 6 : 7;
}
static inline int ctx_act_age4(const Sample *s) {
    int ab = s->act >> 4;
    int b = ab < 4 ? 0 : ab < 8 ? 1 : ab < 12 ? 2 : ab < 16 ? 3 : ab < 24 ? 4 : ab < 32 ? 5 : ab < 48 ? 6 : 7;
    int ageb = s->age < 1 ? 0 : s->age < 2 ? 1 : s->age < 4 ? 2 : 3;
    return b * 4 + ageb;
}
static inline int ctx_act_sign(const Sample *s) {
    int ab = s->act >> 4;
    int b = ab < 4 ? 0 : ab < 8 ? 1 : ab < 12 ? 2 : ab < 16 ? 3 : ab < 24 ? 4 : ab < 32 ? 5 : ab < 48 ? 6 : 7;
    int sb = s->prev_sign < 0 ? 0 : s->prev_sign > 0 ? 1 : 2;
    return b * 3 + sb;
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
    // oracle fixed-k Rice per context (escape q>=32 -> 17-bit raw)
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
    // bit-length + raw bits model: code b = bit_length(u) (0..17) with empirical H(b), then b-1 raw bits
    uint32_t bhist[18] = {0};
    double rawbits = 0.0;
    for (int v = 0; v < MAXV; v++) {
        uint32_t cnt = 0;
        for (int c = 0; c < nctx; c++) cnt += hist[(size_t)c * MAXV + v];
        if (!cnt) continue;
        uint32_t u = (uint32_t)zz(v - 32768);
        int b = 0;
        uint32_t t = u;
        while (t) { b++; t >>= 1; }
        bhist[b] += cnt;
        if (b > 1) rawbits += (double)(b - 1) * (double)cnt;
    }
    double hb = entropy_hist(bhist, N, 18);
    double bl_model = hb + rawbits / (double)N;
    // conditional bit-length model: H(b|ctx) + E[b-1]
    double hb_cond = 0.0;
    for (int c = 0; c < nctx; c++) {
        if (!tot[c]) continue;
        uint32_t bh[18] = {0};
        for (int v = 0; v < MAXV; v++) {
            uint32_t cnt = hist[(size_t)c * MAXV + v];
            if (!cnt) continue;
            uint32_t u = (uint32_t)zz(v - 32768);
            int b = 0; uint32_t t = u;
            while (t) { b++; t >>= 1; }
            bh[b] += cnt;
        }
        hb_cond += entropy_hist(bh, tot[c], 18) * (double)tot[c];
    }
    hb_cond /= (double)N;
    double bl_cond = hb_cond + rawbits / (double)N;
    printf("  ctx %-14s n=%3d H(ctx)=%.4f rice_or=%.4f(k=%.2f) bl=%.4f bl_cond=%.4f\n",
           name, nctx, hc, rice_oracle, (double)ksum / (double)kn, bl_model, bl_cond);
    free(hist); free(tot);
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

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "corpora/signal_subset.ontr";
    Ontr o = ontr_load(path);
    size_t N = o.total_samples;
    printf("reads=%llu samples=%zu\n", (unsigned long long)o.n_reads, N);
    Sample *samples = malloc(sizeof(Sample) * N);

    uint16_t wtab[256];
    make_wtab(wtab, 63, 80.0, 4000.0, 0.05);
    printf("wtab[0..63]:");
    for (int i = 0; i < 64; i += 4) printf(" %d", wtab[i]);
    printf("\n");

    typedef struct { const char *name; int kind; int K0, K1, damp, wmax; double S, qstep, pstep; } Test;
    Test tests[] = {
        {"int_soft K0=96 K1=2 d=5 S=103.5", 0, 96, 2, 5, 63, 103.5, 4000, 0.05},
    };
    int nt = sizeof(tests) / sizeof(tests[0]);
    for (int t = 0; t < nt; t++) {
        uint16_t wt[256];
        make_wtab(wt, 63, tests[t].S, tests[t].qstep, tests[t].pstep);
        size_t k = 0, steps = 0;
        for (uint64_t r = 0; r < o.n_reads; r++) {
            steps += pred_int_soft(o.reads[r].samples, o.reads[r].n, samples + k,
                                   tests[t].K0, tests[t].K1, tests[t].damp, wt, tests[t].wmax);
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
        printf("%-46s H0=%.4f steps=%.4f\n", tests[t].name, h0, (double)steps / (double)N);
        if (t == 0) {
            eval_context(samples, N, ctx_act_only, 8, "act_only");
            eval_context(samples, N, ctx_act_sign, 24, "act_sign");
            eval_context(samples, N, ctx_act_age4, 32, "act_age4");
            eval_context(samples, N, ctx_act_age, 56, "act_age");
            eval_context(samples, N, ctx_prevsign_age, 120, "prevsign_age");
            eval_context(samples, N, ctx_wprev_age, 56, "wprev_age");
            eval_context(samples, N, ctx_wprev_act, 64, "wprev_act");
        }
        fflush(stdout);
    }
    // SIMD fast-path stats on the last predictor: fraction of 16-sample blocks with all |r| < T
    for (int T = 8; T <= 64; T *= 2) {
        size_t blocks = 0, allsmall = 0, allsmall32 = 0;
        for (size_t i = 0; i + 16 <= N; i += 16) {
            int ok = 1, ok32 = 1;
            for (int j = 0; j < 16; j++) {
                int a = samples[i + j].res;
                if (a < 0) a = -a;
                if (a >= T) ok = 0;
                if (a >= 32) ok32 = 0;
            }
            blocks++;
            if (ok) allsmall++;
            if (ok32) allsmall32++;
        }
        printf("16-sample blocks all |r|<%d: %.4f (all<32: %.4f)\n", T, (double)allsmall / (double)blocks, (double)allsmall32 / (double)blocks);
    }
    free(samples);
    ontr_free(&o);
    return 0;
}
