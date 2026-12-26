// Coding scheme bounds: low-bit entropy, adaptive multisym variants, binary tree, CM simulation.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
static uint8_t *read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)n); if (fread(b, 1, (size_t)n, f) != (size_t)n) exit(1);
    fclose(f); *out_len = (size_t)n; return b;
}
typedef struct { int16_t *s; uint32_t n; } Read;
#define MAXV 65536
static double entropy_i32(const int32_t *v, size_t n) {
    static uint32_t cnt[MAXV]; memset(cnt, 0, sizeof(cnt));
    for (size_t i = 0; i < n; i++) { int32_t x = v[i] + 32768; if (x < 0) x = 0; if (x >= MAXV) x = MAXV - 1; cnt[x]++; }
    double h = 0;
    for (int i = 0; i < MAXV; i++) if (cnt[i]) { double p = (double)cnt[i] / n; h -= p * log2(p); }
    return h;
}
static double cond_entropy(const int32_t *v, const int32_t *ctx, size_t n, int nctx) {
    uint32_t *cnt = malloc(sizeof(uint32_t) * (size_t)nctx * MAXV); uint32_t *tot = malloc(sizeof(uint32_t) * nctx);
    memset(cnt, 0, sizeof(uint32_t) * (size_t)nctx * MAXV); memset(tot, 0, sizeof(uint32_t) * nctx);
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
    free(cnt); free(tot);
    return h / n;
}
typedef struct {
    int32_t res; int32_t dwell_pre; int32_t prev_res; int32_t vol_pre_q; int32_t s_q; int32_t step_pre;
} Sample;
static void pred_soft(const int16_t *s, uint32_t n, Sample *out, double ql, double qs, double R, double hazard, double jump_var) {
    double lvl = s[0], slp = 0.0;
    double p00 = R, p01 = 0.0, p11 = qs;
    int dwell = 0; int prev_res = 0; double vol = 0.0; int step_pre = 0;
    for (uint32_t i = 0; i < n; i++) {
        double x = s[i];
        double lvl_p = lvl + slp;
        double p00_p = p00 + 2.0 * p01 + p11 + ql;
        double p01_p = p01 + p11;
        double p11_p = p11 + qs;
        double r = x - lvl_p;
        int32_t ri = (int32_t)llround(r);
        double S = p00_p + R;
        out[i].res = ri; out[i].dwell_pre = dwell; out[i].prev_res = prev_res;
        out[i].vol_pre_q = (int32_t)(vol * 4.0); out[i].s_q = (int32_t)(sqrt(S) * 4.0); out[i].step_pre = step_pre;
        double l_no = exp(-0.5 * r * r / S) / sqrt(S);
        double S_st = R + jump_var;
        double l_st = exp(-0.5 * r * r / S_st) / sqrt(S_st);
        double w_st = hazard * l_st / ((1.0 - hazard) * l_no + hazard * l_st + 1e-300);
        double k0 = p00_p / S, k1 = p01_p / S;
        double lvl_no = lvl_p + k0 * r;
        double slp_no = slp + k1 * r;
        double n00 = (1.0 - k0) * p00_p, n01 = (1.0 - k0) * p01_p, n11 = p11_p - k1 * p01_p;
        double lvl_st = x, slp_st = 0.0, s00 = R, s01 = 0.0, s11 = qs;
        lvl = (1.0 - w_st) * lvl_no + w_st * lvl_st;
        slp = (1.0 - w_st) * slp_no + w_st * slp_st;
        double d0n = lvl_no - lvl, d1n = slp_no - slp, d0s = lvl_st - lvl, d1s = slp_st - slp;
        p00 = (1.0 - w_st) * (n00 + d0n * d0n) + w_st * (s00 + d0s * d0s);
        p01 = (1.0 - w_st) * (n01 + d0n * d1n) + w_st * (s01 + d0s * d1s);
        p11 = (1.0 - w_st) * (n11 + d1n * d1n) + w_st * (s11 + d1s * d1s);
        step_pre = w_st > 0.5 ? 1 : 0;
        if (step_pre) dwell = 0; else dwell++;
        vol = 0.9 * vol + 0.1 * fabs(r);
        prev_res = ri;
    }
}
static int bucket_abs(int32_t r, int nb) {
    int a = r < 0 ? -r : r;
    static const int th[16] = {0,1,2,3,5,8,12,18,27,40,60,90,135,200,300,100000};
    int b = 0; while (b < nb - 1 && a >= th[b+1]) b++;
    return b;
}
static int bucket_dwell(int d) {
    if (d < 1) return 0; if (d < 2) return 1; if (d < 4) return 2; if (d < 8) return 3;
    if (d < 16) return 4; if (d < 32) return 5; if (d < 64) return 6; if (d < 128) return 7; return 8;
}
static int bucket_sigma(double sig) {
    if (sig < 10.5) return 0; if (sig < 11.5) return 1; if (sig < 12.5) return 2; if (sig < 14.0) return 3; return 4;
}
static int bucket_vol(int v) {
    if (v < 20) return 0; if (v < 32) return 1; if (v < 48) return 2; if (v < 72) return 3; if (v < 112) return 4; if (v < 180) return 5; return 6;
}
static int bucket_s(int q) {
    if (q < 40) return 0; if (q < 48) return 1; if (q < 56) return 2; if (q < 64) return 3; if (q < 72) return 4;
    if (q < 84) return 5; if (q < 100) return 6; if (q < 128) return 7; if (q < 180) return 8; return 9;
}
static double sim_multisym(const int32_t *sym, const int32_t *ctx, size_t n, int nctx, int A, int limit, int inc) {
    uint16_t *f = malloc(sizeof(uint16_t) * (size_t)nctx * A);
    uint32_t *tot = malloc(sizeof(uint32_t) * nctx);
    for (size_t i = 0; i < (size_t)nctx * A; i++) f[i] = 1;
    for (int c = 0; c < nctx; c++) tot[c] = A;
    double cost = 0.0;
    for (size_t i = 0; i < n; i++) {
        int c = ctx[i]; if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        int s = sym[i]; if (s < 0) s = 0; if (s >= A) s = A - 1;
        uint16_t *fc = f + (size_t)c * A;
        cost -= log2((double)fc[s] / (double)tot[c]);
        fc[s] += inc; tot[c] += inc;
        if (tot[c] >= (uint32_t)limit) {
            uint32_t t = 0;
            for (int j = 0; j < A; j++) { fc[j] = (fc[j] + 1) >> 1; t += fc[j]; }
            tot[c] = t;
        }
    }
    free(f); free(tot);
    return cost;
}
// count-based binary model: p = (n1 + 0.5)/(n0+n1+1), counts halved at limit
typedef struct { uint16_t n0, n1; } CntModel;
static inline double cm_prob(CntModel *m) { return ((double)m->n1 + 0.5) / ((double)m->n0 + (double)m->n1 + 1.0); }
static inline void cm_update(CntModel *m, int b, int limit) {
    if (b) m->n1++; else m->n0++;
    if ((int)m->n0 + (int)m->n1 >= limit) { m->n0 = (m->n0 + 1) >> 1; m->n1 = (m->n1 + 1) >> 1; }
}
// binary tree coding of h (6 bits) with count-based models, context = (node, extra ctx)
static double sim_tree(const int32_t *h, const int32_t *ctx, size_t n, int nctx, int bits, int limit) {
    int nodes = 1 << bits;
    CntModel *m = calloc((size_t)nodes * nctx, sizeof(CntModel));
    double cost = 0.0;
    for (size_t i = 0; i < n; i++) {
        int c = ctx[i]; if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        int node = 1;
        int v = h[i];
        for (int bp = bits - 1; bp >= 0; bp--) {
            int b = (v >> bp) & 1;
            CntModel *mm = &m[(size_t)c * nodes + node];
            double p = cm_prob(mm);
            cost -= log2(b ? p : 1.0 - p);
            cm_update(mm, b, limit);
            node = (node << 1) | b;
        }
    }
    free(m);
    return cost;
}
// CM: logistic mixing of models for 6-bit tree of h
static inline double stretch(double p) { if (p < 1e-6) p = 1e-6; if (p > 1 - 1e-6) p = 1 - 1e-6; return log(p / (1 - p)); }
static inline double squash(double x) { if (x > 12) return 1 - 1e-6; if (x < -12) return 1e-6; return 1.0 / (1.0 + exp(-x)); }
static double sim_cm_tree(const int32_t *h, const int32_t *c_prev, const int32_t *c_s, const int32_t *c_dwell, const int32_t *c_sig,
                          size_t n, int bits, int limit, double lr, int nmodel) {
    int nodes = 1 << bits;
    int nctxs[5] = {1, 15, 10, 9, 5};
    const int32_t *ctxs[5] = {NULL, c_prev, c_s, c_dwell, c_sig};
    CntModel *m[5];
    for (int j = 0; j < nmodel; j++) m[j] = calloc((size_t)nodes * nctxs[j], sizeof(CntModel));
    double w[5][64]; // weights per node
    for (int j = 0; j < nmodel; j++) for (int k = 0; k < 64; k++) w[j][k] = 1.0 / nmodel;
    double cost = 0.0;
    for (size_t i = 0; i < n; i++) {
        int node = 1;
        int v = h[i];
        for (int bp = bits - 1; bp >= 0; bp--) {
            int b = (v >> bp) & 1;
            double xs[5];
            for (int j = 0; j < nmodel; j++) {
                int c = j == 0 ? 0 : ctxs[j][i];
                CntModel *mm = &m[j][(size_t)c * nodes + node];
                double p = cm_prob(mm);
                xs[j] = stretch(p);
            }
            double z = 0.0;
            for (int j = 0; j < nmodel; j++) z += w[j][node] * xs[j];
            double p = squash(z);
            cost -= log2(b ? p : 1.0 - p);
            double err = (double)b - p;
            for (int j = 0; j < nmodel; j++) {
                w[j][node] += lr * err * xs[j];
                int c = j == 0 ? 0 : ctxs[j][i];
                CntModel *mm = &m[j][(size_t)c * nodes + node];
                cm_update(mm, b, limit);
            }
            node = (node << 1) | b;
        }
    }
    for (int j = 0; j < nmodel; j++) free(m[j]);
    return cost;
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
    Sample *smp = malloc(sizeof(Sample) * total);
    int32_t *res = malloc(sizeof(int32_t) * total);
    int32_t *sigq = malloc(sizeof(int32_t) * total);
    size_t k = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        int16_t *s = reads[r].s; uint32_t n = reads[r].n;
        double ad = 0; for (uint32_t i = 1; i < n; i++) ad += fabs((double)s[i] - s[i-1]);
        ad /= (n - 1);
        double sig = ad * 1.2533 / sqrt(2.0);
        pred_soft(s, n, smp + k, 4, 0.05, 64, 0.05, 400);
        int sq = bucket_sigma(sig);
        for (uint32_t i = 0; i < n; i++) { res[k+i] = smp[k+i].res; sigq[k+i] = sq; }
        k += n;
    }
    int32_t *u = malloc(sizeof(int32_t) * total);
    for (size_t i = 0; i < total; i++) { int32_t r = res[i]; u[i] = (r << 1) ^ (r >> 31); }
    printf("H0=%.4f\n", entropy_i32(u, total)); fflush(stdout);
    // low bits conditional entropy
    for (int kb = 2; kb <= 5; kb++) {
        int32_t *low = malloc(sizeof(int32_t) * total);
        int32_t *hi = malloc(sizeof(int32_t) * total);
        int32_t *c = malloc(sizeof(int32_t) * total);
        for (size_t i = 0; i < total; i++) { low[i] = u[i] & ((1 << kb) - 1); hi[i] = u[i] >> kb; c[i] = hi[i] < 63 ? hi[i] : 63; }
        double h1 = cond_entropy(low, c, total, 64);
        for (size_t i = 0; i < total; i++) c[i] = (bucket_s(smp[i].s_q) * 15 + bucket_abs(smp[i].prev_res, 15)) * 5 + sigq[i];
        double h2 = cond_entropy(low, c, total, 750);
        printf("k=%d: H(low|hi)=%.4f (vs %d), H(low|ctx)=%.4f\n", kb, h1, kb, h2); fflush(stdout);
        free(low); free(hi); free(c);
    }
    // adaptive multisym variants
    {
        int32_t *sym = malloc(sizeof(int32_t) * total);
        int32_t *c = malloc(sizeof(int32_t) * total);
        for (int kb = 3; kb <= 5; kb++) {
            for (int mode = 0; mode < 3; mode++) {
                size_t esc = 0;
                for (size_t i = 0; i < total; i++) {
                    int pb = bucket_abs(smp[i].prev_res, 15), sb = bucket_s(smp[i].s_q), db = bucket_dwell(smp[i].dwell_pre), vb = bucket_vol(smp[i].vol_pre_q);
                    if (mode == 0) c[i] = (sb * 15 + pb) * 5 + sigq[i];
                    else if (mode == 1) c[i] = (sb * 15 + pb) * 7 + vb;
                    else c[i] = ((db * 7 + vb) * 15 + pb) * 5 + sigq[i];
                    uint32_t b = u[i] >> kb;
                    if (b >= 63) { sym[i] = 63; esc++; } else sym[i] = (int32_t)b;
                }
                int nctx = mode == 0 ? 750 : mode == 1 ? 1050 : 4725;
                double ab = sim_multisym(sym, c, total, nctx, 64, 4096, 1);
                double extra = (double)esc * (16.0 - kb);
                printf("multisym k=%d mode=%d nctx=%d: %.4f + esc %.4f + low %d = %.4f bits\n", kb, mode, nctx, ab/total, extra/total, kb, (ab+extra)/total + kb); fflush(stdout);
            }
        }
        free(sym); free(c);
    }
    // binary tree of h (6 bits) with count-based models
    {
        int32_t *h = malloc(sizeof(int32_t) * total);
        int32_t *c = malloc(sizeof(int32_t) * total);
        for (size_t i = 0; i < total; i++) { uint32_t v = u[i] >> 4; h[i] = v >= 63 ? 63 : (int32_t)v; }
        for (int mode = 0; mode < 4; mode++) {
            for (size_t i = 0; i < total; i++) {
                int pb = bucket_abs(smp[i].prev_res, 15), sb = bucket_s(smp[i].s_q), db = bucket_dwell(smp[i].dwell_pre), vb = bucket_vol(smp[i].vol_pre_q);
                if (mode == 0) c[i] = (sb * 15 + pb) * 5 + sigq[i];
                else if (mode == 1) c[i] = (sb * 15 + pb) * 7 + vb;
                else if (mode == 2) c[i] = ((db * 7 + vb) * 15 + pb) * 5 + sigq[i];
                else c[i] = 0;
            }
            int nctx = mode == 0 ? 750 : mode == 1 ? 1050 : mode == 2 ? 4725 : 1;
            double ab = sim_tree(h, c, total, nctx, 6, 1024);
            printf("tree6 k=4 mode=%d nctx=%d: %.4f + low 4 = %.4f bits\n", mode, nctx, ab/total, ab/total + 4); fflush(stdout);
        }
        // CM mixing
        int32_t *cp = malloc(sizeof(int32_t) * total), *cs = malloc(sizeof(int32_t) * total), *cd = malloc(sizeof(int32_t) * total), *csg = malloc(sizeof(int32_t) * total);
        for (size_t i = 0; i < total; i++) {
            cp[i] = bucket_abs(smp[i].prev_res, 15); cs[i] = bucket_s(smp[i].s_q); cd[i] = bucket_dwell(smp[i].dwell_pre); csg[i] = sigq[i];
        }
        for (int nm = 2; nm <= 5; nm++) {
            for (int li = 0; li < 3; li++) {
                double lr = 0.01 * (li + 1);
                double ab = sim_cm_tree(h, cp, cs, cd, csg, total, 6, 1024, lr, nm);
                printf("CM tree6 k=4 nmodel=%d lr=%.2f: %.4f + low 4 = %.4f bits\n", nm, lr, ab/total, ab/total + 4); fflush(stdout);
            }
        }
        free(h); free(c); free(cp); free(cs); free(cd); free(csg);
    }
    return 0;
}
