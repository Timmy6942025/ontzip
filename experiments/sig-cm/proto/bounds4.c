// Tree coder variants: shift rates, count-based limits, 5-bit tree, CM mixing.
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
typedef struct { int32_t res; int32_t dwell_pre; int32_t prev_res; int32_t vol_pre_q; int32_t s_q; } Sample;
static void pred_soft(const int16_t *s, uint32_t n, Sample *out, double ql, double qs, double R, double hazard, double jump_var) {
    double lvl = s[0], slp = 0.0;
    double p00 = R, p01 = 0.0, p11 = qs;
    int dwell = 0; int prev_res = 0; double vol = 0.0;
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
        out[i].vol_pre_q = (int32_t)(vol * 4.0); out[i].s_q = (int32_t)(sqrt(S) * 4.0);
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
        if (w_st > 0.5) dwell = 0; else dwell++;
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
// shift-based binary tree
static double sim_tree_shift(const int32_t *h, const int32_t *ctx, size_t n, int nctx, int bits, int rate, int init_p) {
    int nodes = 1 << bits;
    uint16_t *m = malloc(sizeof(uint16_t) * (size_t)nodes * nctx);
    for (size_t i = 0; i < (size_t)nodes * nctx; i++) m[i] = (uint16_t)init_p;
    double cost = 0.0;
    for (size_t i = 0; i < n; i++) {
        int c = ctx[i]; if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        int node = 1, v = h[i];
        for (int bp = bits - 1; bp >= 0; bp--) {
            int b = (v >> bp) & 1;
            uint16_t *mm = &m[(size_t)c * nodes + node];
            int p = *mm; if (p < 1) p = 1; if (p > 4095) p = 4095;
            double prob = b ? (double)p / 4096.0 : 1.0 - (double)p / 4096.0;
            cost -= log2(prob);
            int target = b ? 4096 : 0;
            *mm = (uint16_t)(p + ((target - p) >> rate));
            node = (node << 1) | b;
        }
    }
    free(m);
    return cost;
}
// count-based binary tree with limit
static double sim_tree_cnt(const int32_t *h, const int32_t *ctx, size_t n, int nctx, int bits, int limit) {
    int nodes = 1 << bits;
    uint16_t *m = calloc((size_t)nodes * nctx * 2, sizeof(uint16_t));
    double cost = 0.0;
    for (size_t i = 0; i < n; i++) {
        int c = ctx[i]; if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        int node = 1, v = h[i];
        for (int bp = bits - 1; bp >= 0; bp--) {
            int b = (v >> bp) & 1;
            uint16_t *mm = &m[((size_t)c * nodes + node) * 2];
            double p = ((double)mm[1] + 0.5) / ((double)mm[0] + (double)mm[1] + 1.0);
            cost -= log2(b ? p : 1.0 - p);
            mm[b]++;
            if ((int)mm[0] + (int)mm[1] >= limit) { mm[0] = (mm[0] + 1) >> 1; mm[1] = (mm[1] + 1) >> 1; }
            node = (node << 1) | b;
        }
    }
    free(m);
    return cost;
}
static inline double stretch(double p) { if (p < 1e-6) p = 1e-6; if (p > 1 - 1e-6) p = 1 - 1e-6; return log(p / (1 - p)); }
static inline double squash(double x) { if (x > 12) return 1 - 1e-6; if (x < -12) return 1e-6; return 1.0 / (1.0 + exp(-x)); }
// CM: models with shift-based probs (rate), mixer weights per node
static double sim_cm(const int32_t *h, const int32_t *cp, const int32_t *cs, const int32_t *cd, size_t n, int bits, int rate, double lr, int nmodel, int wperctx) {
    int nodes = 1 << bits;
    int nctxs[4] = {1, 15, 10, 9};
    const int32_t *ctxs[4] = {NULL, cp, cs, cd};
    uint16_t *m[4];
    for (int j = 0; j < nmodel; j++) {
        m[j] = malloc(sizeof(uint16_t) * (size_t)nodes * nctxs[j]);
        for (size_t i = 0; i < (size_t)nodes * nctxs[j]; i++) m[j][i] = 2048;
    }
    int nw = wperctx ? 64 * 10 : 64;
    double *w = malloc(sizeof(double) * nw * nmodel);
    for (int i = 0; i < nw * nmodel; i++) w[i] = 0.0;
    double cost = 0.0;
    for (size_t i = 0; i < n; i++) {
        int node = 1, v = h[i];
        int sb = cs[i];
        for (int bp = bits - 1; bp >= 0; bp--) {
            int b = (v >> bp) & 1;
            double xs[4];
            for (int j = 0; j < nmodel; j++) {
                int c = j == 0 ? 0 : ctxs[j][i];
                uint16_t *mm = &m[j][(size_t)c * nodes + node];
                int p = *mm; if (p < 1) p = 1; if (p > 4095) p = 4095;
                xs[j] = stretch((double)p / 4096.0);
            }
            int wi = (wperctx ? sb * 64 : 0) + node;
            double z = 0.0;
            for (int j = 0; j < nmodel; j++) z += w[wi * nmodel + j] * xs[j];
            double p = squash(z);
            cost -= log2(b ? p : 1.0 - p);
            double err = (double)b - p;
            for (int j = 0; j < nmodel; j++) {
                w[wi * nmodel + j] += lr * err * xs[j];
                int c = j == 0 ? 0 : ctxs[j][i];
                uint16_t *mm = &m[j][(size_t)c * nodes + node];
                int pp = *mm; if (pp < 1) pp = 1; if (pp > 4095) pp = 4095;
                int target = b ? 4096 : 0;
                *mm = (uint16_t)(pp + ((target - pp) >> rate));
            }
            node = (node << 1) | b;
        }
    }
    for (int j = 0; j < nmodel; j++) free(m[j]);
    free(w);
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
    size_t k = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        pred_soft(reads[r].s, reads[r].n, smp + k, 4, 0.05, 64, 0.05, 400);
        for (uint32_t i = 0; i < reads[r].n; i++) res[k+i] = smp[k+i].res;
        k += reads[r].n;
    }
    int32_t *u = malloc(sizeof(int32_t) * total);
    for (size_t i = 0; i < total; i++) { int32_t r = res[i]; u[i] = (r << 1) ^ (r >> 31); }
    int32_t *h = malloc(sizeof(int32_t) * total);
    int32_t *c = malloc(sizeof(int32_t) * total);
    int32_t *cp = malloc(sizeof(int32_t) * total), *cs = malloc(sizeof(int32_t) * total), *cd = malloc(sizeof(int32_t) * total);
    for (size_t i = 0; i < total; i++) {
        uint32_t v = u[i] >> 4; h[i] = v >= 63 ? 63 : (int32_t)v;
        cp[i] = bucket_abs(smp[i].prev_res, 15); cs[i] = bucket_s(smp[i].s_q); cd[i] = bucket_dwell(smp[i].dwell_pre);
    }
    for (size_t i = 0; i < total; i++) c[i] = (cs[i] * 15 + cp[i]) * 7 + bucket_vol(smp[i].vol_pre_q);
    for (int rate = 4; rate <= 8; rate++) {
        double ab = sim_tree_shift(h, c, total, 1050, 6, rate, 2048);
        printf("tree6 shift rate=%d: %.4f + 4 = %.4f\n", rate, ab/total, ab/total + 4); fflush(stdout);
    }
    for (int li = 0; li < 3; li++) {
        int lim = li == 0 ? 256 : li == 1 ? 1024 : 4096;
        double ab = sim_tree_cnt(h, c, total, 1050, 6, lim);
        printf("tree6 count limit=%d: %.4f + 4 = %.4f\n", lim, ab/total, ab/total + 4); fflush(stdout);
    }
    // 5-bit tree: h5 = min(u>>4, 31), escape 31 -> raw 12 bits? Actually h>=31 rare; code h5=31 then raw 16 bits for u
    {
        int32_t *h5 = malloc(sizeof(int32_t) * total);
        size_t esc = 0;
        for (size_t i = 0; i < total; i++) { uint32_t v = u[i] >> 4; if (v >= 31) { h5[i] = 31; esc++; } else h5[i] = (int32_t)v; }
        double ab = sim_tree_cnt(h5, c, total, 1050, 5, 1024);
        double extra = (double)esc * 16.0;
        printf("tree5 count limit=1024: %.4f + esc %.4f + 4 = %.4f (esc %zu)\n", ab/total, extra/total, (ab+extra)/total + 4, esc); fflush(stdout);
        free(h5);
    }
    // CM variants
    for (int nm = 2; nm <= 4; nm++) {
        for (int li = 0; li < 2; li++) {
            double lr = li == 0 ? 0.002 : 0.01;
            double ab = sim_cm(h, cp, cs, cd, total, 6, 5, lr, nm, 0);
            printf("CM nmodel=%d rate=5 lr=%.3f: %.4f + 4 = %.4f\n", nm, lr, ab/total, ab/total + 4); fflush(stdout);
        }
    }
    {
        double ab = sim_cm(h, cp, cs, cd, total, 6, 5, 0.002, 3, 1);
        printf("CM nmodel=3 rate=5 lr=0.002 wperctx: %.4f + 4 = %.4f\n", ab/total, ab/total + 4); fflush(stdout);
    }
    return 0;
}
