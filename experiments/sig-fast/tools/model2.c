// Codec model: integer soft predictor + contexts + Rice (exact k) + rANS empirical tables.
// Build: clang -O3 -o experiments/sig-fast/tools/model2 experiments/sig-fast/tools/model2.c -lm
#include "ontr.h"
#include <math.h>

#define MAXV 65536
#define NCTX 64
#define MAXSYM 4096
#ifndef PROB_BITS
#define PROB_BITS 12
#endif
#define PROB_SCALE (1 << PROB_BITS)

static inline int32_t zz(int32_t x) { return x >= 0 ? x * 2 : -x * 2 - 1; }
static inline int clampi(int x, int lo, int hi) { return x < lo ? lo : (x > hi ? hi : x); }

typedef struct {
    int32_t res;
    uint16_t age;
    uint16_t act;
    int8_t prev_sign;
    uint16_t prev_abs;
} Sample;

static const uint16_t WTAB[64] = {
    2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 4, 4, 5, 5, 6,
    7, 8, 9, 11, 13, 16, 19, 23, 29, 35, 43, 53, 64, 78, 94, 112,
    130, 150, 169, 186, 202, 215, 226, 234, 241, 245, 249, 251, 253, 254, 255, 255,
    255, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256
};

static size_t pred_int_soft(const int16_t *s, uint32_t n, Sample *out) {
    int32_t level = (int32_t)s[0] << 8, slope = 0;
    int age = 100, act = 16 << 4, prev_sign = 0, prev_abs = 16;
    size_t steps = 0;
    for (uint32_t i = 0; i < n; i++) {
        int32_t x = (int32_t)s[i] << 8;
        int32_t pred = level + slope;
        int32_t ri = (int32_t)s[i] - ((pred + 128) >> 8);
        int32_t r = x - pred;
        int a = ri < 0 ? -ri : ri;
        int wi = a < 63 ? a : 63;
        int w = WTAB[wi];
        int32_t g = 96 + ((w * 160) >> 8);
        level = pred + (int32_t)(((int64_t)r * g) >> 8);
        int32_t sk = slope + ((r * 2) >> 8);
        slope = (sk * (256 - w)) >> 8;
        slope -= (slope * 5) >> 8;
        out[i].res = ri;
        out[i].age = (uint16_t)(age > 65535 ? 65535 : age);
        out[i].act = (uint16_t)clampi(act, 0, 65535);
        out[i].prev_sign = (int8_t)prev_sign;
        out[i].prev_abs = (uint16_t)clampi(prev_abs, 0, 65535);
        int st = w > 128;
        if (st) steps++;
        act += ((a << 4) - act) >> 3;
        if (st) age = 0; else if (age < 65535) age++;
        prev_sign = ri < 0 ? -1 : (ri > 0 ? 1 : 0);
        prev_abs = a;
    }
    return steps;
}

static inline int ctx_act_age4(const Sample *s) {
    int ab = s->act >> 4;
    int b = ab < 4 ? 0 : ab < 8 ? 1 : ab < 12 ? 2 : ab < 16 ? 3 : ab < 24 ? 4 : ab < 32 ? 5 : ab < 48 ? 6 : 7;
    int ageb = s->age < 1 ? 0 : s->age < 2 ? 1 : s->age < 4 ? 2 : 3;
    return b * 4 + ageb;
}
static inline int ctx_act_age2(const Sample *s) {
    int ab = s->act >> 4;
    int b = ab < 4 ? 0 : ab < 8 ? 1 : ab < 12 ? 2 : ab < 16 ? 3 : ab < 24 ? 4 : ab < 32 ? 5 : ab < 48 ? 6 : 7;
    int ageb = s->age < 2 ? 0 : 1;
    return b * 2 + ageb;
}
static inline int ctx_act_sign(const Sample *s) {
    int ab = s->act >> 4;
    int b = ab < 4 ? 0 : ab < 8 ? 1 : ab < 12 ? 2 : ab < 16 ? 3 : ab < 24 ? 4 : ab < 32 ? 5 : ab < 48 ? 6 : 7;
    int sb = s->prev_sign < 0 ? 0 : s->prev_sign > 0 ? 1 : 2;
    return b * 3 + sb;
}
static inline int ctx_act_only(const Sample *s) {
    int ab = s->act >> 4;
    return ab < 4 ? 0 : ab < 8 ? 1 : ab < 12 ? 2 : ab < 16 ? 3 : ab < 24 ? 4 : ab < 32 ? 5 : ab < 48 ? 6 : 7;
}
typedef int (*CtxFn)(const Sample *);

static void eval(const Sample *samples, size_t N, CtxFn fn, int nctx, const char *name, int half, int table_bytes_per_ctx) {
    int nsym = 2 * half + 2; // symbols 0..2*half = r+half, last = escape
    int esc = nsym - 1;
    uint32_t *cnt = calloc((size_t)nctx * nsym, sizeof(uint32_t));
    uint64_t *cnt_c = calloc(nctx, sizeof(uint64_t));
    for (size_t i = 0; i < N; i++) {
        int c = fn(&samples[i]); if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        int r = samples[i].res;
        int sym = (r >= -half && r <= half) ? (r + half) : esc;
        cnt[(size_t)c * nsym + sym]++;
        cnt_c[c]++;
    }
    // H(ctx) with this alphabet (escape as a symbol, no raw bits)
    double h_ctx = 0.0;
    for (int c = 0; c < nctx; c++) {
        if (!cnt_c[c]) continue;
        double hc = 0.0;
        for (int s = 0; s < nsym; s++) {
            uint32_t cc = cnt[(size_t)c * nsym + s];
            if (cc) { double p = (double)cc / (double)cnt_c[c]; hc -= p * log2(p); }
        }
        h_ctx += hc * (double)cnt_c[c];
    }
    h_ctx /= (double)N;
    // rANS empirical table cross-entropy (normalized to 4096) + 17 raw bits for escape
    double rans_bits = 0.0;
    size_t esc_total = 0;
    for (int c = 0; c < nctx; c++) {
        if (!cnt_c[c]) continue;
        uint32_t *freq = calloc(nsym, sizeof(uint32_t));
        uint64_t total = cnt_c[c];
        uint32_t sum = 0;
        for (int s = 0; s < nsym; s++) {
            uint32_t cc = cnt[(size_t)c * nsym + s];
            if (!cc) { freq[s] = 0; continue; }
            uint32_t f = (uint32_t)(((uint64_t)cc * PROB_SCALE + total / 2) / total);
            if (f == 0) f = 1;
            freq[s] = f;
            sum += f;
        }
        while (sum > PROB_SCALE) {
            int best = -1; uint32_t bf = 1;
            for (int s = 0; s < nsym; s++) if (freq[s] > bf) { bf = freq[s]; best = s; }
            freq[best]--; sum--;
        }
        while (sum < PROB_SCALE) {
            int best = -1; uint32_t bc = 0;
            for (int s = 0; s < nsym; s++) if (cnt[(size_t)c * nsym + s] > bc) { bc = cnt[(size_t)c * nsym + s]; best = s; }
            freq[best]++; sum++;
        }
        for (int s = 0; s < nsym; s++) {
            uint32_t cc = cnt[(size_t)c * nsym + s];
            if (!cc) continue;
            rans_bits += (double)cc * (-log2((double)freq[s] / (double)PROB_SCALE));
            if (s == esc) { rans_bits += (double)cc * 17.0; esc_total += cc; }
        }
        free(freq);
    }
    double table_bits = (double)nctx * (double)table_bytes_per_ctx * 8.0 / (double)N;
    printf("%-11s n=%2d half=%4d  H(ctx)=%.4f  rans=%.4f  +table=%.4f  esc=%.5f\n",
           name, nctx, half, h_ctx, rans_bits / (double)N, rans_bits / (double)N + table_bits,
           (double)esc_total / (double)N);
    free(cnt); free(cnt_c);
}

// Rice exact-k evaluation using histogram of u>>3 per context (exact for k>=3).
static void eval_rice(const Sample *samples, size_t N, CtxFn fn, int nctx, const char *name) {
    const int HB = 16384; // u>>3 up to 16383
    uint32_t *hist = calloc((size_t)nctx * HB, sizeof(uint32_t));
    uint64_t *sum_u = calloc(nctx, sizeof(uint64_t));
    uint64_t *cnt_c = calloc(nctx, sizeof(uint64_t));
    for (size_t i = 0; i < N; i++) {
        int c = fn(&samples[i]); if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        uint32_t u = (uint32_t)zz(samples[i].res);
        hist[(size_t)c * HB + (u >> 3)]++;
        sum_u[c] += u;
        cnt_c[c]++;
    }
    double bits_mean = 0.0, bits_oracle = 0.0;
    for (int c = 0; c < nctx; c++) {
        if (!cnt_c[c]) continue;
        uint64_t target = (sum_u[c] * 693) / (cnt_c[c] * 1000);
        int km = 0;
        while (km < 16 && ((uint64_t)1 << (km + 1)) <= target) km++;
        double best = 1e30;
        for (int k = 0; k <= 16; k++) {
            double b = 0.0;
            if (k >= 3) {
                for (int h = 0; h < HB; h++) {
                    uint32_t cc = hist[(size_t)c * HB + h];
                    if (!cc) continue;
                    uint32_t q = (uint32_t)h >> (k - 3);
                    b += (double)cc * (q >= 32 ? (32 + 1 + 17) : (double)(q + 1 + k));
                }
            } else {
                // approximate using mean (rare)
                b = (double)cnt_c[c] * ((double)sum_u[c] / (double)cnt_c[c] / (double)(1 << k) + 1.0 + k);
            }
            if (k == km) bits_mean += b;
            if (b < best) best = b;
        }
        bits_oracle += best;
    }
    printf("rice %-11s n=%2d  mean_k=%.4f  oracle_k=%.4f\n", name, nctx, bits_mean / (double)N, bits_oracle / (double)N);
    free(hist); free(sum_u); free(cnt_c);
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "corpora/signal_subset.ontr";
    Ontr o = ontr_load(path);
    size_t N = o.total_samples;
    Sample *samples = malloc(sizeof(Sample) * N);
    size_t k = 0, steps = 0;
    for (uint64_t r = 0; r < o.n_reads; r++) {
        steps += pred_int_soft(o.reads[r].samples, o.reads[r].n, samples + k);
        k += o.reads[r].n;
    }
    uint32_t *gh = calloc(MAXV, sizeof(uint32_t));
    for (size_t i = 0; i < N; i++) { int v = clampi(samples[i].res, -32768, 32767); gh[v + 32768]++; }
    double h0 = 0;
    for (int i = 0; i < MAXV; i++) if (gh[i]) { double p = (double)gh[i] / (double)N; h0 -= p * log2(p); }
    printf("samples=%zu H0=%.4f steps=%.4f\n", N, h0, (double)steps / (double)N);
    free(gh);
    eval(samples, N, ctx_act_only, 8, "act_only", 255, 512 * 2);
    eval(samples, N, ctx_act_age2, 16, "act_age2", 255, 512 * 2);
    eval(samples, N, ctx_act_age4, 32, "act_age4", 255, 512 * 2);
    eval(samples, N, ctx_act_age2, 16, "act_age2", 511, 1024 * 2);
    eval(samples, N, ctx_act_age4, 32, "act_age4", 511, 1024 * 2);
    eval(samples, N, ctx_act_age2, 16, "act_age2", 1023, 2048 * 2);
    eval(samples, N, ctx_act_age4, 32, "act_age4", 1023, 2048 * 2);
    eval(samples, N, ctx_act_age2, 16, "act_age2", 2047, 4096 * 2);
    eval(samples, N, ctx_act_age4, 32, "act_age4", 2047, 4096 * 2);
    eval_rice(samples, N, ctx_act_age2, 16, "act_age2");
    eval_rice(samples, N, ctx_act_age4, 32, "act_age4");
    eval_rice(samples, N, ctx_act_sign, 24, "act_sign");
    free(samples);
    ontr_free(&o);
    return 0;
}
