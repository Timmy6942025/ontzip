// Adaptive residual prediction experiments on top of SCM1 predictor.
#include "scm_pred.h"

static double cond_H(const uint32_t *ctx, const uint8_t *sym, size_t N, uint32_t nctx) {
    uint32_t *cnt = calloc((size_t)nctx * 144, sizeof(uint32_t));
    uint32_t *tot = calloc(nctx, sizeof(uint32_t));
    for (size_t i = 0; i < N; i++) { uint32_t c = ctx[i]; cnt[(size_t)c * 144 + sym[i]]++; tot[c]++; }
    double h = 0;
    for (uint32_t c = 0; c < nctx; c++) if (tot[c]) {
        double hc = 0;
        for (int s = 0; s < 144; s++) if (cnt[(size_t)c * 144 + s]) { double p = (double)cnt[(size_t)c * 144 + s] / tot[c]; hc -= p * log2(p); }
        h += hc * tot[c];
    }
    free(cnt); free(tot);
    return h / N;
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c = load_corpus(path);
    size_t cap = c.total;
    int16_t *res = malloc(sizeof(int16_t) * cap);
    uint32_t *ctx = malloc(sizeof(uint32_t) * cap);
    uint8_t *age = malloc(cap);
    size_t pos = 0;
    for (uint64_t r = 0; r < c.n_reads; r++) {
        const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
        ReadSigma rs = read_sigma(s, n);
        SPred p = pred_init(s[0], rs.sq, rs.mean, rs.stdq);
        for (uint32_t i = 1; i < n; i++) {
            int32_t x = s[i];
            int32_t ri = x - pred_round(&p);
            res[pos] = (int16_t)ri; ctx[pos] = (uint32_t)ctx_of(&p); age[pos] = (uint8_t)(p.age < 255 ? p.age : 255);
            pos++;
            pred_update(&p, x, ri);
        }
    }
    size_t N = pos;
    // compute read boundaries
    uint64_t *roff = malloc(sizeof(uint64_t) * (c.n_reads + 1));
    roff[0] = 0;
    for (uint64_t r = 0; r < c.n_reads; r++) roff[r+1] = roff[r] + (c.lens[r] > 1 ? c.lens[r] - 1 : 0);
    int16_t *p1 = calloc(N, sizeof(int16_t)), *p2 = calloc(N, sizeof(int16_t)), *p3 = calloc(N, sizeof(int16_t)), *p4 = calloc(N, sizeof(int16_t));
    for (uint64_t r = 0; r < c.n_reads; r++) {
        for (uint64_t i = roff[r] + 1; i < roff[r+1]; i++) p1[i] = res[i-1];
        for (uint64_t i = roff[r] + 2; i < roff[r+1]; i++) p2[i] = res[i-2];
        for (uint64_t i = roff[r] + 3; i < roff[r+1]; i++) p3[i] = res[i-3];
        for (uint64_t i = roff[r] + 4; i < roff[r+1]; i++) p4[i] = res[i-4];
    }
    // fit global AR(1) on reads 0..39
    double num = 0, den = 0;
    for (uint64_t r = 0; r < 40; r++) for (uint64_t i = roff[r] + 1; i < roff[r+1]; i++) { num += (double)res[i] * res[i-1]; den += (double)res[i-1] * res[i-1]; }
    double a1 = num / den;
    printf("global AR(1) coeff = %.5f\n", a1);
    // fit global AR(4) via normal equations on reads 0..39
    double A[4][4] = {{0}}, b[4] = {0};
    for (uint64_t r = 0; r < 40; r++) for (uint64_t i = roff[r] + 4; i < roff[r+1]; i++) {
        double x[4] = { (double)res[i-1], (double)res[i-2], (double)res[i-3], (double)res[i-4] };
        for (int p = 0; p < 4; p++) { b[p] += x[p] * res[i]; for (int q = 0; q < 4; q++) A[p][q] += x[p] * x[q]; }
    }
    // solve 4x4 Gaussian elimination
    double M[4][5];
    for (int p = 0; p < 4; p++) { for (int q = 0; q < 4; q++) M[p][q] = A[p][q]; M[p][4] = b[p]; }
    for (int col = 0; col < 4; col++) {
        int piv = col; for (int rr = col + 1; rr < 4; rr++) if (fabs(M[rr][col]) > fabs(M[piv][col])) piv = rr;
        for (int q = col; q < 5; q++) { double t = M[col][q]; M[col][q] = M[piv][q]; M[piv][q] = t; }
        double d = M[col][col];
        for (int q = col; q < 5; q++) M[col][q] /= d;
        for (int rr = 0; rr < 4; rr++) if (rr != col) { double f = M[rr][col]; for (int q = col; q < 5; q++) M[rr][q] -= f * M[col][q]; }
    }
    double ar4[4]; for (int p = 0; p < 4; p++) ar4[p] = M[p][4];
    printf("global AR(4) coeffs = %.5f %.5f %.5f %.5f\n", ar4[0], ar4[1], ar4[2], ar4[3]);

    // helper to evaluate corrected residual
    #define EVAL(name, corr_expr) do { \
        uint8_t *sym = malloc(N); double eb = 0; \
        for (size_t i = 0; i < N; i++) { \
            int32_t r0 = res[i]; double corr = (corr_expr); \
            int32_t rc = (int32_t)llround((double)r0 - corr); \
            if (rc > 32767) rc = 32767; if (rc < -32768) rc = -32768; \
            uint32_t sy = sym_of(rc); sym[i] = (uint8_t)sy; eb += eb_of(sy); \
        } \
        double h = cond_H(ctx, sym, N, 1080); \
        printf("%-34s H(sym|ctx)=%.4f extra=%.4f total=%.4f\n", name, h, eb / N, h + eb / N); \
        free(sym); \
    } while (0)

    EVAL("baseline", 0.0);
    EVAL("global AR(1)", a1 * p1[i]);
    EVAL("global AR(4)", ar4[0]*p1[i] + ar4[1]*p2[i] + ar4[2]*p3[i] + ar4[3]*p4[i]);
    // per-read AR(1) quantized
    {
        uint8_t *sym = malloc(N); double eb = 0;
        for (uint64_t r = 0; r < c.n_reads; r++) {
            double num2 = 0, den2 = 0;
            for (uint64_t i = roff[r] + 1; i < roff[r+1]; i++) { num2 += (double)res[i] * res[i-1]; den2 += (double)res[i-1] * res[i-1]; }
            double a = den2 > 0 ? num2 / den2 : 0;
            int aq = (int)llround(a * 128.0); if (aq < -127) aq = -127; if (aq > 127) aq = 127;
            double a_use = aq / 128.0;
            for (uint64_t i = roff[r]; i < roff[r+1]; i++) {
                double corr = a_use * p1[i];
                int32_t rc = (int32_t)llround((double)res[i] - corr);
                uint32_t sy = sym_of(rc); sym[i] = (uint8_t)sy; eb += eb_of(sy);
            }
        }
        double h = cond_H(ctx, sym, N, 1080);
        printf("%-34s H(sym|ctx)=%.4f extra=%.4f total=%.4f\n", "per-read AR(1) q7", h, eb / N, h + eb / N);
        free(sym);
    }
    // LMS AR(4) per read
    {
        uint8_t *sym = malloc(N); double eb = 0;
        for (uint64_t r = 0; r < c.n_reads; r++) {
            double w[4] = {0,0,0,0};
            for (uint64_t i = roff[r]; i < roff[r+1]; i++) {
                double x[4] = {0,0,0,0};
                if (i >= roff[r] + 4) { x[0] = res[i-1]; x[1] = res[i-2]; x[2] = res[i-3]; x[3] = res[i-4]; }
                double pred = w[0]*x[0] + w[1]*x[1] + w[2]*x[2] + w[3]*x[3];
                int32_t rc = (int32_t)llround((double)res[i] - pred);
                uint32_t sy = sym_of(rc); sym[i] = (uint8_t)sy; eb += eb_of(sy);
                double e = (double)res[i] - pred;
                double norm = x[0]*x[0] + x[1]*x[1] + x[2]*x[2] + x[3]*x[3] + 100.0;
                for (int k = 0; k < 4; k++) w[k] += 0.002 * e * x[k] / norm * 100.0;
            }
        }
        double h = cond_H(ctx, sym, N, 1080);
        printf("%-34s H(sym|ctx)=%.4f extra=%.4f total=%.4f\n", "LMS AR(4) per read", h, eb / N, h + eb / N);
        free(sym);
    }
    // age-dependent global AR(1): separate coeff for age 0, 1-3, 4+
    {
        double num2[3] = {0}, den2[3] = {0};
        for (uint64_t r = 0; r < 40; r++) for (uint64_t i = roff[r] + 1; i < roff[r+1]; i++) {
            int k = age[i] == 0 ? 0 : age[i] < 4 ? 1 : 2;
            num2[k] += (double)res[i] * res[i-1]; den2[k] += (double)res[i-1] * res[i-1];
        }
        double ak[3]; for (int k = 0; k < 3; k++) ak[k] = num2[k] / den2[k];
        printf("age AR(1) coeffs: %.4f %.4f %.4f\n", ak[0], ak[1], ak[2]);
        uint8_t *sym = malloc(N); double eb = 0;
        for (size_t i = 0; i < N; i++) {
            int k = age[i] == 0 ? 0 : age[i] < 4 ? 1 : 2;
            double corr = ak[k] * p1[i];
            int32_t rc = (int32_t)llround((double)res[i] - corr);
            uint32_t sy = sym_of(rc); sym[i] = (uint8_t)sy; eb += eb_of(sy);
        }
        double h = cond_H(ctx, sym, N, 1080);
        printf("%-34s H(sym|ctx)=%.4f extra=%.4f total=%.4f\n", "age-dependent AR(1)", h, eb / N, h + eb / N);
        free(sym);
    }
    return 0;
}
