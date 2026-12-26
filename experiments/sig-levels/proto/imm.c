// Signal E: IMM (2-model switching Kalman) predictive NLL exploration.
// Build: clang -O3 -o imm imm.c -lm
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

typedef struct {
    double ql, qs, damp, R, qstep, lam, s0;
    int adaptR; double Rmin, Rmax, Ralpha;
} Params;

// 2x2 symmetric covariance helpers
typedef struct { double a, b, c; } Cov; // [[a,b],[b,c]]

static inline Cov cov_add(Cov x, Cov y) { return (Cov){x.a+y.a, x.b+y.b, x.c+y.c}; }
static inline Cov cov_F(Cov P, double f01, double f11) {
    // F = [[1, f01],[0, f11]]; F P F^T
    double a = P.a + 2.0*f01*P.b + f01*f01*P.c;
    double b = f11*(P.b + f01*P.c);
    double c = f11*f11*P.c;
    return (Cov){a, b, c};
}

static double run_read(const int16_t *s, uint32_t n, const Params *p, double *out_nll, double *out_nll_single,
                       int32_t *res, int32_t *ctx, int *ctxn, int *age_out, double *sd_out) {
    double ql = p->ql, qs = p->qs, damp = p->damp, R = p->R, qstep = p->qstep, lam = p->lam;
    // model states: 0 = continue, 1 = step
    double mL[2], mS[2];
    Cov P[2];
    double mu[2] = {1.0 - lam, lam};
    // init from first sample
    mL[0] = mL[1] = s[0]; mS[0] = mS[1] = 0.0;
    P[0] = (Cov){R, 0.0, p->s0 * p->s0};
    P[1] = (Cov){R, 0.0, p->s0 * p->s0};
    double nll = 0.0, nll_single = 0.0;
    int age = 0;
    double Rcur = R;
    double e2 = R; // EWMA of squared innovation for adaptive R
    for (uint32_t t = 0; t < n; t++) {
        double x = (double)s[t];
        // combined prior state from previous posterior
        double cL = mu[0]*mL[0] + mu[1]*mL[1];
        double cS = mu[0]*mS[0] + mu[1]*mS[1];
        Cov cP = (Cov){0,0,0};
        for (int j = 0; j < 2; j++) {
            double dL = mL[j] - cL, dS = mS[j] - cS;
            cP.a += mu[j] * (P[j].a + dL*dL);
            cP.b += mu[j] * (P[j].b + dL*dS);
            cP.c += mu[j] * (P[j].c + dS*dS);
        }
        // predict each model
        double pmL[2], pmS[2]; Cov pP[2];
        // model 0: F0 = [[1,1],[0,damp]], Q0 = diag(ql, qs)
        pmL[0] = cL + cS; pmS[0] = damp * cS;
        pP[0] = cov_F(cP, 1.0, damp); pP[0].a += ql; pP[0].c += qs;
        // model 1: step: L' = L (jump noise qstep), S' = 0 (slope reset noise qs)
        pmL[1] = cL; pmS[1] = 0.0;
        pP[1] = (Cov){cP.a + qstep, 0.0, qs};
        // predictive mixture
        double S0 = pP[0].a + Rcur, S1 = pP[1].a + Rcur;
        double nu0 = x - pmL[0], nu1 = x - pmL[1];
        double l0 = exp(-0.5*nu0*nu0/S0) / sqrt(2.0*M_PI*S0);
        double l1 = exp(-0.5*nu1*nu1/S1) / sqrt(2.0*M_PI*S1);
        double mix = (1.0 - lam) * l0 + lam * l1;
        if (mix < 1e-300) mix = 1e-300;
        nll += -log2(mix);
        // single Gaussian with combined predictive moments
        double pm = (1.0-lam)*pmL[0] + lam*pmL[1];
        double pv = (1.0-lam)*(pP[0].a + (pmL[0]-pm)*(pmL[0]-pm)) + lam*(pP[1].a + (pmL[1]-pm)*(pmL[1]-pm)) + Rcur;
        double ls = exp(-0.5*(x-pm)*(x-pm)/pv) / sqrt(2.0*M_PI*pv);
        if (ls < 1e-300) ls = 1e-300;
        nll_single += -log2(ls);
        // posterior model probs
        double w0 = (1.0-lam)*l0, w1 = lam*l1;
        double ws = w0 + w1;
        double m0 = w0/ws, m1 = w1/ws;
        // update each model
        double K0 = pP[0].a / S0;
        double nmL0 = pmL[0] + K0*nu0;
        double nmS0 = pmS[0] + (pP[0].b / S0) * nu0;
        Cov nP0 = (Cov){ (1.0-K0)*pP[0].a, (1.0-K0)*pP[0].b, pP[0].c - (pP[0].b*pP[0].b)/S0 };
        double K1 = pP[1].a / S1;
        double nmL1 = pmL[1] + K1*nu1;
        double nmS1 = pmS[1] + (pP[1].b / S1) * nu1;
        Cov nP1 = (Cov){ (1.0-K1)*pP[1].a, (1.0-K1)*pP[1].b, pP[1].c - (pP[1].b*pP[1].b)/S1 };
        mL[0]=nmL0; mS[0]=nmS0; P[0]=nP0;
        mL[1]=nmL1; mS[1]=nmS1; P[1]=nP1;
        mu[0]=m0; mu[1]=m1;
        // combined estimate for residual/context
        double est = m0*nmL0 + m1*nmL1;
        double var = m0*(nP0.a + (nmL0-est)*(nmL0-est)) + m1*(nP1.a + (nmL1-est)*(nmL1-est));
        int32_t r = (int32_t)llround(x - est);
        if (res) res[t] = r;
        if (age_out) age_out[t] = age;
        if (sd_out) sd_out[t] = sqrt(var + Rcur);
        if (ctx) {
            // context: quantized predictive sd (8) * age bucket (8)
            double sd = sqrt(var + Rcur);
            int sb = sd < 8 ? 0 : sd < 11 ? 1 : sd < 14 ? 2 : sd < 18 ? 3 : sd < 24 ? 4 : sd < 34 ? 5 : sd < 50 ? 6 : 7;
            int ab = age < 1 ? 0 : age < 2 ? 1 : age < 4 ? 2 : age < 8 ? 3 : age < 16 ? 4 : age < 32 ? 5 : age < 64 ? 6 : 7;
            ctx[t] = sb * 8 + ab;
        }
        if (ctxn) ctxn[t] = (m1 > 0.5) ? 1 : 0;
        // age since step: posterior step prob > 0.5
        if (m1 > 0.5) age = 0; else age++;
        // adaptive R: EWMA of squared innovation of model 0 (continue) when not step
        if (p->adaptR) {
            double inn = nu0;
            e2 = (1.0 - p->Ralpha) * e2 + p->Ralpha * inn * inn;
            Rcur = e2;
            if (Rcur < p->Rmin) Rcur = p->Rmin;
            if (Rcur > p->Rmax) Rcur = p->Rmax;
        }
    }
    *out_nll = nll; *out_nll_single = nll_single;
    return nll;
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
    static uint32_t cnt[256][MAXV]; static uint32_t tot[256];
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

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "corpora/signal_subset.ontr";
    uint64_t max_reads = argc > 2 ? (uint64_t)atoll(argv[2]) : 0;
    size_t len; uint8_t *buf = read_file(path, &len);
    uint64_t n_reads; memcpy(&n_reads, buf + 8, 8);
    size_t pos = 16;
    int16_t **sigs = malloc(sizeof(void*) * n_reads); uint32_t *lens = malloc(sizeof(uint32_t) * n_reads);
    size_t total = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        pos += 50;
        uint32_t ns; memcpy(&ns, buf + pos, 4); pos += 4;
        sigs[r] = (int16_t *)(buf + pos); lens[r] = ns; pos += (size_t)ns * 2; total += ns;
    }
    if (max_reads && max_reads < n_reads) { n_reads = max_reads; total = 0; for (uint64_t r = 0; r < n_reads; r++) total += lens[r]; }
    printf("reads=%llu samples=%zu\n", (unsigned long long)n_reads, total);
    int32_t *res = malloc(sizeof(int32_t) * (total + 16));
    int32_t *ctx = malloc(sizeof(int32_t) * (total + 16));
    int32_t *ctxn = malloc(sizeof(int32_t) * (total + 16));
    int *age = malloc(sizeof(int) * (total + 16));
    double *sd = malloc(sizeof(double) * (total + 16));
    Params tests[] = {
        // ql, qs, damp, R, qstep, lam, s0, adaptR, Rmin, Rmax, Ralpha
        {4, 0.05, 1.0, 64, 2500, 0.1, 4, 0, 0, 0, 0},
        {4, 0.05, 1.0, 144, 2500, 0.1, 4, 0, 0, 0, 0},
        {4, 0.05, 1.0, 100, 2500, 0.1, 4, 0, 0, 0, 0},
        {1, 0.02, 0.98, 100, 2500, 0.1, 4, 0, 0, 0, 0},
        {0.5, 0.01, 0.98, 100, 2500, 0.1, 4, 0, 0, 0, 0},
        {0.25, 0.005, 0.98, 100, 2500, 0.1, 4, 0, 0, 0, 0},
        {4, 0.05, 0.98, 100, 2500, 0.05, 4, 0, 0, 0, 0},
        {4, 0.05, 0.98, 100, 2500, 0.15, 4, 0, 0, 0, 0},
        {4, 0.05, 0.98, 100, 10000, 0.1, 4, 0, 0, 0, 0},
        {4, 0.05, 0.98, 100, 2500, 0.1, 4, 1, 25, 400, 0.02},
        {1, 0.02, 0.98, 100, 2500, 0.1, 4, 1, 25, 400, 0.02},
        {0.5, 0.01, 0.98, 100, 2500, 0.1, 4, 1, 25, 400, 0.02},
    };
    int nt = sizeof(tests)/sizeof(tests[0]);
    for (int t = 0; t < nt; t++) {
        double nll = 0, nlls = 0; size_t k = 0;
        for (uint64_t r = 0; r < n_reads; r++) {
            double a, b;
            run_read(sigs[r], lens[r], &tests[t], &a, &b, res + k, ctx + k, ctxn + k, age + k, sd + k);
            nll += a; nlls += b; k += lens[r];
        }
        printf("ql=%.2f qs=%.3f d=%.2f R=%.0f qstep=%.0f lam=%.2f adapt=%d | NLLmix=%.4f NLLsingle=%.4f H0=%.4f H(ctx)=%.4f\n",
            tests[t].ql, tests[t].qs, tests[t].damp, tests[t].R, tests[t].qstep, tests[t].lam, tests[t].adaptR,
            nll/total, nlls/total, entropy_i32(res, total), cond_entropy(res, ctx, total, 64));
    }
    return 0;
}
