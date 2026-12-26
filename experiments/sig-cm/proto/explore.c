// Signal Track C exploration: predictors, contexts, bitplanes, adaptive coding estimates.
// Build: clang -O3 -o explore explore.c -lm
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

static uint8_t *read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(n); if (fread(b, 1, (size_t)n, f) != (size_t)n) exit(1);
    fclose(f); *out_len = (size_t)n; return b;
}
#define MAXV 65536
static double entropy_i32(const int32_t *v, size_t n) {
    static uint32_t cnt[MAXV]; memset(cnt, 0, sizeof(cnt));
    for (size_t i = 0; i < n; i++) { int32_t x = v[i] + 32768; if (x < 0) x = 0; if (x >= MAXV) x = MAXV - 1; cnt[x]++; }
    double h = 0;
    for (int i = 0; i < MAXV; i++) if (cnt[i]) { double p = (double)cnt[i] / n; h -= p * log2(p); }
    return h;
}
// conditional entropy with nctx contexts
static double cond_entropy(const int32_t *v, const int32_t *ctx, size_t n, int nctx) {
    static uint32_t *cnt = NULL; static uint32_t *tot = NULL;
    if (!cnt) { cnt = malloc(sizeof(uint32_t) * 256 * MAXV); tot = malloc(sizeof(uint32_t) * 256); }
    memset(cnt, 0, sizeof(uint32_t) * nctx * MAXV); memset(tot, 0, sizeof(uint32_t) * nctx);
    for (size_t i = 0; i < n; i++) {
        int c = ctx[i]; if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        int32_t x = v[i] + 32768; if (x < 0) x = 0; if (x >= MAXV) x = MAXV - 1;
        cnt[(size_t)c * MAXV + x]++; tot[c]++;
    }
    double h = 0;
    for (int c = 0; c < nctx; c++) if (tot[c]) {
        double hc = 0;
        for (int i = 0; i < MAXV; i++) if (cnt[(size_t)c * MAXV + i]) { double p = (double)cnt[(size_t)c * MAXV + i] / tot[c]; hc -= p * log2(p); }
        h += hc * tot[c];
    }
    return h / n;
}

typedef struct { int16_t *s; uint32_t n; } Read;

// Kalman local-linear-trend (float), returns residual and contexts
static void pred_kalman(const int16_t *s, uint32_t n, int32_t *res, int32_t *ctx,
                        double ql, double qs, double R, double kstep, int use_slope) {
    double lvl = s[0], slp = 0.0;
    double p00 = R, p01 = 0.0, p11 = qs;
    int dwell = 0; int prev_ab = 0;
    for (uint32_t i = 0; i < n; i++) {
        double x = s[i];
        // predict
        double lvl_p = lvl + (use_slope ? slp : 0.0);
        double p00_p = p00 + 2.0 * p01 + p11 + ql;
        double p01_p = p01 + p11;
        double p11_p = p11 + qs;
        double r = x - lvl_p;
        int32_t ri = (int32_t)llround(r);
        res[i] = ri;
        int db = dwell < 1 ? 0 : dwell < 2 ? 1 : dwell < 4 ? 2 : dwell < 8 ? 3 : dwell < 16 ? 4 : dwell < 32 ? 5 : dwell < 64 ? 6 : 7;
        ctx[i] = db * 4 + prev_ab;
        int ab = ri < 0 ? -ri : ri; ab = ab < 6 ? 0 : ab < 12 ? 1 : ab < 24 ? 2 : 3;
        prev_ab = ab;
        double S = p00_p + R;
        if (fabs(r) > kstep * sqrt(S)) {
            lvl = x; slp = 0.0; p00 = R; p01 = 0.0; p11 = qs; dwell = 0;
        } else {
            double k0 = p00_p / S, k1 = p01_p / S;
            lvl = lvl_p + k0 * r;
            slp = (use_slope ? slp : 0.0) + k1 * r;
            double n00 = (1.0 - k0) * p00_p;
            double n01 = (1.0 - k0) * p01_p;
            double n11 = p11_p - k1 * p01_p;
            p00 = n00; p01 = n01; p11 = n11;
            dwell++;
        }
    }
}

// Soft Bayesian step: mixture of no-step Kalman update and step hypothesis (level=x, slope=0)
static void pred_soft(const int16_t *s, uint32_t n, int32_t *res, int32_t *ctx,
                      double ql, double qs, double R, double hazard, double jump_var, int use_slope) {
    double lvl = s[0], slp = 0.0;
    double p00 = R, p01 = 0.0, p11 = qs;
    int dwell = 0; int prev_ab = 0;
    for (uint32_t i = 0; i < n; i++) {
        double x = s[i];
        double lvl_p = lvl + (use_slope ? slp : 0.0);
        double p00_p = p00 + 2.0 * p01 + p11 + ql;
        double p01_p = p01 + p11;
        double p11_p = p11 + qs;
        double r = x - lvl_p;
        int32_t ri = (int32_t)llround(r);
        res[i] = ri;
        int db = dwell < 1 ? 0 : dwell < 2 ? 1 : dwell < 4 ? 2 : dwell < 8 ? 3 : dwell < 16 ? 4 : dwell < 32 ? 5 : dwell < 64 ? 6 : 7;
        ctx[i] = db * 4 + prev_ab;
        int ab = ri < 0 ? -ri : ri; ab = ab < 6 ? 0 : ab < 12 ? 1 : ab < 24 ? 2 : 3;
        prev_ab = ab;
        double S = p00_p + R;
        // likelihood of no-step vs step
        double l_no = exp(-0.5 * r * r / S) / sqrt(S);
        double S_st = R + jump_var;
        double l_st = exp(-0.5 * r * r / S_st) / sqrt(S_st);
        double w_st = hazard * l_st / ((1.0 - hazard) * l_no + hazard * l_st + 1e-300);
        // no-step posterior
        double k0 = p00_p / S, k1 = p01_p / S;
        double lvl_no = lvl_p + k0 * r;
        double slp_no = (use_slope ? slp : 0.0) + k1 * r;
        double n00 = (1.0 - k0) * p00_p;
        double n01 = (1.0 - k0) * p01_p;
        double n11 = p11_p - k1 * p01_p;
        // step posterior: level = x, slope = 0, covariance = R (level), qs (slope)
        double lvl_st = x, slp_st = 0.0;
        double s00 = R, s01 = 0.0, s11 = qs;
        // moment match mixture
        lvl = (1.0 - w_st) * lvl_no + w_st * lvl_st;
        slp = (1.0 - w_st) * slp_no + w_st * slp_st;
        double d0n = lvl_no - lvl, d1n = slp_no - slp;
        double d0s = lvl_st - lvl, d1s = slp_st - slp;
        p00 = (1.0 - w_st) * (n00 + d0n * d0n) + w_st * (s00 + d0s * d0s);
        p01 = (1.0 - w_st) * (n01 + d0n * d1n) + w_st * (s01 + d0s * d1s);
        p11 = (1.0 - w_st) * (n11 + d1n * d1n) + w_st * (s11 + d1s * d1s);
        if (w_st > 0.5) dwell = 0; else dwell++;
    }
}

// Bayesian online change-point detection with run-length hypotheses (Gaussian level, known R, optional slope)
// K hypotheses: each has weight, mean level, mean slope, variance of level, variance of slope, cov
#define KMAX 64
static void pred_bocpd(const int16_t *s, uint32_t n, int32_t *res, int32_t *ctx,
                       double R, double hazard, double ql, double qs, int use_slope, int K) {
    double w[KMAX], mu[KMAX], sl[KMAX], v00[KMAX], v01[KMAX], v11[KMAX];
    int cnt = 1;
    w[0] = 1.0; mu[0] = s[0]; sl[0] = 0.0; v00[0] = R; v01[0] = 0.0; v11[0] = qs;
    int dwell = 0; int prev_ab = 0;
    for (uint32_t i = 0; i < n; i++) {
        double x = s[i];
        // predict: mixture mean
        double pred = 0.0;
        for (int k = 0; k < cnt; k++) pred += w[k] * (mu[k] + (use_slope ? sl[k] : 0.0));
        int32_t ri = (int32_t)llround(x - pred);
        res[i] = ri;
        int db = dwell < 1 ? 0 : dwell < 2 ? 1 : dwell < 4 ? 2 : dwell < 8 ? 3 : dwell < 16 ? 4 : dwell < 32 ? 5 : dwell < 64 ? 6 : 7;
        ctx[i] = db * 4 + prev_ab;
        int ab = ri < 0 ? -ri : ri; ab = ab < 6 ? 0 : ab < 12 ? 1 : ab < 24 ? 2 : 3;
        prev_ab = ab;
        // update each hypothesis: predictive N(x; mu+sl, v00 + R)
        double wsum = 0.0;
        double nmu[KMAX], nsl[KMAX], nv00[KMAX], nv01[KMAX], nv11[KMAX], nw[KMAX];
        for (int k = 0; k < cnt; k++) {
            double mp = mu[k] + (use_slope ? sl[k] : 0.0);
            double vp00 = v00[k] + 2.0 * v01[k] + v11[k] + ql;
            double vp01 = v01[k] + v11[k];
            double vp11 = v11[k] + qs;
            double S = vp00 + R;
            double r = x - mp;
            double lik = exp(-0.5 * r * r / S) / sqrt(S);
            double k0 = vp00 / S, k1 = vp01 / S;
            nmu[k] = mp + k0 * r;
            nsl[k] = (use_slope ? sl[k] : 0.0) + k1 * r;
            nv00[k] = (1.0 - k0) * vp00;
            nv01[k] = (1.0 - k0) * vp01;
            nv11[k] = vp11 - k1 * vp01;
            nw[k] = w[k] * (1.0 - hazard) * lik;
            wsum += nw[k];
        }
        // new hypothesis: step at i (level = x, slope = 0, var = R)
        double lik_new = 1.0 / sqrt(R + 1.0); // broad prior? use N(x; x, R) = 1/sqrt(2pi R) constant
        double wnew = hazard * lik_new;
        wsum += wnew;
        // normalize and copy
        for (int k = 0; k < cnt; k++) { w[k] = nw[k] / wsum; mu[k] = nmu[k]; sl[k] = nsl[k]; v00[k] = nv00[k]; v01[k] = nv01[k]; v11[k] = nv11[k]; }
        if (cnt < K) {
            w[cnt] = wnew / wsum; mu[cnt] = x; sl[cnt] = 0.0; v00[cnt] = R; v01[cnt] = 0.0; v11[cnt] = qs; cnt++;
        } else {
            // merge two lowest-weight adjacent hypotheses (or drop smallest)
            int mi = 0; double mw = w[0];
            for (int k = 1; k < cnt; k++) if (w[k] < mw) { mw = w[k]; mi = k; }
            w[mi] = wnew / wsum; mu[mi] = x; sl[mi] = 0.0; v00[mi] = R; v01[mi] = 0.0; v11[mi] = qs;
        }
        // renormalize
        double ws = 0.0; for (int k = 0; k < cnt; k++) ws += w[k];
        for (int k = 0; k < cnt; k++) w[k] /= ws;
        // dwell: weight of newest hypothesis
        dwell = (w[cnt-1] > 0.5) ? 0 : dwell + 1;
    }
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    size_t len; uint8_t *buf = read_file(path, &len);
    uint64_t n_reads; memcpy(&n_reads, buf + 8, 8);
    size_t pos = 16;
    Read *reads = malloc(sizeof(Read) * n_reads);
    size_t total = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        pos += 16 + 34;
        uint32_t ns; memcpy(&ns, buf + pos, 4); pos += 4;
        reads[r].s = (int16_t *)(buf + pos); reads[r].n = ns; pos += (size_t)ns * 2; total += ns;
    }
    printf("reads=%llu samples=%zu\n", (unsigned long long)n_reads, total);
    int32_t *res = malloc(sizeof(int32_t) * (total + 16));
    int32_t *ctx = malloc(sizeof(int32_t) * (total + 16));
    int32_t *ctx2 = malloc(sizeof(int32_t) * (total + 16));

    const char *mode = argc > 2 ? argv[2] : "all";
    // 1) Kalman grid
    if (strcmp(mode, "all") == 0 || strcmp(mode, "kalman") == 0) {
    struct { const char *name; double ql, qs, R, k; int slope; } kt[] = {
        {"kalman ql=4 qs=0.05 R=64 k=3.5", 4, 0.05, 64, 3.5, 1},
        {"kalman ql=2 qs=0.05 R=64 k=3.5", 2, 0.05, 64, 3.5, 1},
        {"kalman ql=8 qs=0.05 R=64 k=3.5", 8, 0.05, 64, 3.5, 1},
        {"kalman ql=4 qs=0.1 R=64 k=3.5", 4, 0.1, 64, 3.5, 1},
        {"kalman ql=4 qs=0.2 R=64 k=3.5", 4, 0.2, 64, 3.5, 1},
        {"kalman ql=4 qs=0.05 R=49 k=3.5", 4, 0.05, 49, 3.5, 1},
        {"kalman ql=4 qs=0.05 R=81 k=3.5", 4, 0.05, 81, 3.5, 1},
        {"kalman ql=4 qs=0.05 R=64 k=3.0", 4, 0.05, 64, 3.0, 1},
        {"kalman ql=4 qs=0.05 R=64 k=4.0", 4, 0.05, 64, 4.0, 1},
        {"kalman ql=4 qs=0.05 R=64 k=4.5", 4, 0.05, 64, 4.5, 1},
        {"kalman ql=1 qs=0.02 R=64 k=3.5", 1, 0.02, 64, 3.5, 1},
        {"kalman ql=4 qs=0.05 R=64 k=3.5 noslope", 4, 0.05, 64, 3.5, 0},
    };
    for (size_t t = 0; t < sizeof(kt)/sizeof(kt[0]); t++) {
        size_t k = 0;
        for (uint64_t r = 0; r < n_reads; r++) { pred_kalman(reads[r].s, reads[r].n, res + k, ctx + k, kt[t].ql, kt[t].qs, kt[t].R, kt[t].k, kt[t].slope); k += reads[r].n; }
        printf("%-40s H0=%.4f  H(ctx)=%.4f\n", kt[t].name, entropy_i32(res, total), cond_entropy(res, ctx, total, 32)); fflush(stdout);
    }
    }
    // 2) Soft Bayesian step grid
    if (strcmp(mode, "all") == 0 || strcmp(mode, "soft") == 0) {
    struct { const char *name; double ql, qs, R, h, jv; int slope; } st[] = {
        {"soft ql=4 qs=0.05 R=64 h=0.1 jv=100", 4, 0.05, 64, 0.1, 100, 1},
        {"soft ql=4 qs=0.05 R=64 h=0.1 jv=400", 4, 0.05, 64, 0.1, 400, 1},
        {"soft ql=4 qs=0.05 R=64 h=0.1 jv=1600", 4, 0.05, 64, 0.1, 1600, 1},
        {"soft ql=4 qs=0.05 R=64 h=0.05 jv=400", 4, 0.05, 64, 0.05, 400, 1},
        {"soft ql=4 qs=0.05 R=64 h=0.2 jv=400", 4, 0.05, 64, 0.2, 400, 1},
        {"soft ql=2 qs=0.05 R=64 h=0.1 jv=400", 2, 0.05, 64, 0.1, 400, 1},
        {"soft ql=8 qs=0.05 R=64 h=0.1 jv=400", 8, 0.05, 64, 0.1, 400, 1},
        {"soft ql=4 qs=0.05 R=49 h=0.1 jv=400", 4, 0.05, 49, 0.1, 400, 1},
        {"soft ql=4 qs=0.05 R=64 h=0.1 jv=400 noslope", 4, 0.05, 64, 0.1, 400, 0},
    };
    for (size_t t = 0; t < sizeof(st)/sizeof(st[0]); t++) {
        size_t k = 0;
        for (uint64_t r = 0; r < n_reads; r++) { pred_soft(reads[r].s, reads[r].n, res + k, ctx + k, st[t].ql, st[t].qs, st[t].R, st[t].h, st[t].jv, st[t].slope); k += reads[r].n; }
        printf("%-44s H0=%.4f  H(ctx)=%.4f\n", st[t].name, entropy_i32(res, total), cond_entropy(res, ctx, total, 32)); fflush(stdout);
    }
    }
    // 3) BOCPD
    if (strcmp(mode, "all") == 0 || strcmp(mode, "bocpd") == 0) {
    struct { const char *name; double R, h, ql, qs; int slope, K; } bt[] = {
        {"bocpd R=64 h=0.1 ql=4 qs=0.05 K=32", 64, 0.1, 4, 0.05, 1, 32},
        {"bocpd R=64 h=0.1 ql=4 qs=0.05 K=64", 64, 0.1, 4, 0.05, 1, 64},
        {"bocpd R=64 h=0.05 ql=4 qs=0.05 K=32", 64, 0.05, 4, 0.05, 1, 32},
        {"bocpd R=64 h=0.2 ql=4 qs=0.05 K=32", 64, 0.2, 4, 0.05, 1, 32},
        {"bocpd R=64 h=0.1 ql=2 qs=0.05 K=32", 64, 0.1, 2, 0.05, 1, 32},
        {"bocpd R=64 h=0.1 ql=4 qs=0.05 K=32 noslope", 64, 0.1, 4, 0.05, 0, 32},
        {"bocpd R=49 h=0.1 ql=4 qs=0.05 K=32", 49, 0.1, 4, 0.05, 1, 32},
    };
    for (size_t t = 0; t < sizeof(bt)/sizeof(bt[0]); t++) {
        size_t k = 0;
        for (uint64_t r = 0; r < 24 && r < n_reads; r++) { pred_bocpd(reads[r].s, reads[r].n, res + k, ctx + k, bt[t].R, bt[t].h, bt[t].ql, bt[t].qs, bt[t].slope, bt[t].K); k += reads[r].n; }
        printf("%-44s H0=%.4f  H(ctx)=%.4f (subset k=%zu)\n", bt[t].name, entropy_i32(res, k), cond_entropy(res, ctx, k, 32), k); fflush(stdout);
    }
    }
    return 0;
}
