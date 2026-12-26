// Predictor tuning: per-read sigma scaling, BOCPD subset, hard vs soft, slope damping.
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
static void pred_soft(const int16_t *s, uint32_t n, int32_t *res,
                      double ql, double qs, double R, double hazard, double jump_var, int use_slope, double damp) {
    double lvl = s[0], slp = 0.0;
    double p00 = R, p01 = 0.0, p11 = qs;
    for (uint32_t i = 0; i < n; i++) {
        double x = s[i];
        double lvl_p = lvl + (use_slope ? slp : 0.0);
        double p00_p = p00 + 2.0 * p01 + p11 + ql;
        double p01_p = p01 + p11;
        double p11_p = p11 + qs;
        double r = x - lvl_p;
        res[i] = (int32_t)llround(r);
        double S = p00_p + R;
        double l_no = exp(-0.5 * r * r / S) / sqrt(S);
        double S_st = R + jump_var;
        double l_st = exp(-0.5 * r * r / S_st) / sqrt(S_st);
        double w_st = hazard * l_st / ((1.0 - hazard) * l_no + hazard * l_st + 1e-300);
        double k0 = p00_p / S, k1 = p01_p / S;
        double lvl_no = lvl_p + k0 * r;
        double slp_no = (use_slope ? slp : 0.0) + k1 * r;
        double n00 = (1.0 - k0) * p00_p;
        double n01 = (1.0 - k0) * p01_p;
        double n11 = p11_p - k1 * p01_p;
        double lvl_st = x, slp_st = 0.0;
        double s00 = R, s01 = 0.0, s11 = qs;
        lvl = (1.0 - w_st) * lvl_no + w_st * lvl_st;
        slp = ((1.0 - w_st) * slp_no + w_st * slp_st) * damp;
        double d0n = lvl_no - lvl, d1n = slp_no - slp;
        double d0s = lvl_st - lvl, d1s = slp_st - slp;
        p00 = (1.0 - w_st) * (n00 + d0n * d0n) + w_st * (s00 + d0s * d0s);
        p01 = (1.0 - w_st) * (n01 + d0n * d1n) + w_st * (s01 + d0s * d1s);
        p11 = (1.0 - w_st) * (n11 + d1n * d1n) + w_st * (s11 + d1s * d1s);
    }
}
// BOCPD with K hypotheses, optimized (log-domain weights)
#define KMAX 64
static void pred_bocpd(const int16_t *s, uint32_t n, int32_t *res, double R, double hazard, double ql, double qs, int use_slope, int K) {
    double w[KMAX], mu[KMAX], sl[KMAX], v00[KMAX], v01[KMAX], v11[KMAX];
    int cnt = 1;
    w[0] = 1.0; mu[0] = s[0]; sl[0] = 0.0; v00[0] = R; v01[0] = 0.0; v11[0] = qs;
    for (uint32_t i = 0; i < n; i++) {
        double x = s[i];
        double pred = 0.0;
        for (int k = 0; k < cnt; k++) pred += w[k] * (mu[k] + (use_slope ? sl[k] : 0.0));
        res[i] = (int32_t)llround(x - pred);
        double nw[KMAX], nmu[KMAX], nsl[KMAX], nv00[KMAX], nv01[KMAX], nv11[KMAX];
        double wsum = 0.0;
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
        double wnew = hazard / sqrt(R + 1.0);
        wsum += wnew;
        for (int k = 0; k < cnt; k++) { w[k] = nw[k] / wsum; mu[k] = nmu[k]; sl[k] = nsl[k]; v00[k] = nv00[k]; v01[k] = nv01[k]; v11[k] = nv11[k]; }
        if (cnt < K) { w[cnt] = wnew / wsum; mu[cnt] = x; sl[cnt] = 0.0; v00[cnt] = R; v01[cnt] = 0.0; v11[cnt] = qs; cnt++; }
        else {
            int mi = 0; double mw = w[0];
            for (int k = 1; k < cnt; k++) if (w[k] < mw) { mw = w[k]; mi = k; }
            w[mi] = wnew / wsum; mu[mi] = x; sl[mi] = 0.0; v00[mi] = R; v01[mi] = 0.0; v11[mi] = qs;
        }
        double ws = 0.0; for (int k = 0; k < cnt; k++) ws += w[k];
        for (int k = 0; k < cnt; k++) w[k] /= ws;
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
    int32_t *res = malloc(sizeof(int32_t) * total);
    // per-read sigma
    double *sig = malloc(sizeof(double) * n_reads);
    for (uint64_t r = 0; r < n_reads; r++) {
        int16_t *s = reads[r].s; uint32_t n = reads[r].n;
        double ad = 0; for (uint32_t i = 1; i < n; i++) ad += fabs((double)s[i] - s[i-1]);
        ad /= (n - 1);
        sig[r] = ad * 1.2533 / sqrt(2.0);
    }
    // R scaling test: R = R0 * (sig/12.13)^2, ql scaled similarly
    for (int mode = 0; mode < 5; mode++) {
        double R0s[5] = {64, 64, 64, 49, 81};
        double scale_pow[5] = {0, 1, 2, 1, 1};
        size_t k = 0;
        for (uint64_t r = 0; r < n_reads; r++) {
            double sc = pow(sig[r] / 12.13, scale_pow[mode]);
            double R = R0s[mode] * sc;
            pred_soft(reads[r].s, reads[r].n, res + k, 4 * sc, 0.05 * sc, R, 0.05, 400 * sc, 1, 1.0);
            k += reads[r].n;
        }
        printf("Rscale mode=%d (R0=%.0f pow=%.0f) H0=%.4f\n", mode, R0s[mode], scale_pow[mode], entropy_i32(res, total)); fflush(stdout);
    }
    // damping test
    for (int di = 0; di < 4; di++) {
        double damp = 1.0 - di * 0.02;
        size_t k = 0;
        for (uint64_t r = 0; r < n_reads; r++) { pred_soft(reads[r].s, reads[r].n, res + k, 4, 0.05, 64, 0.05, 400, 1, damp); k += reads[r].n; }
        printf("damp=%.2f H0=%.4f\n", damp, entropy_i32(res, total)); fflush(stdout);
    }
    // BOCPD on subset of 8 reads
    size_t sub = 0; for (int r = 0; r < 8; r++) sub += reads[r].n;
    int32_t *rsub = malloc(sizeof(int32_t) * sub);
    size_t k = 0; for (int r = 0; r < 8; r++) { pred_soft(reads[r].s, reads[r].n, rsub + k, 4, 0.05, 64, 0.05, 400, 1, 1.0); k += reads[r].n; }
    printf("subset8 soft H0=%.4f\n", entropy_i32(rsub, sub)); fflush(stdout);
    struct { const char *name; double R, h, ql, qs; int slope, K; } bt[] = {
        {"bocpd R=64 h=0.05 ql=4 qs=0.05 K=16", 64, 0.05, 4, 0.05, 1, 16},
        {"bocpd R=64 h=0.05 ql=4 qs=0.05 K=32", 64, 0.05, 4, 0.05, 1, 32},
        {"bocpd R=64 h=0.1 ql=4 qs=0.05 K=16", 64, 0.1, 4, 0.05, 1, 16},
        {"bocpd R=64 h=0.02 ql=4 qs=0.05 K=16", 64, 0.02, 4, 0.05, 1, 16},
        {"bocpd R=64 h=0.05 ql=4 qs=0.05 K=16 noslope", 64, 0.05, 4, 0.05, 0, 16},
    };
    for (size_t t = 0; t < sizeof(bt)/sizeof(bt[0]); t++) {
        size_t kk = 0;
        for (int r = 0; r < 8; r++) { pred_bocpd(reads[r].s, reads[r].n, rsub + kk, bt[t].R, bt[t].h, bt[t].ql, bt[t].qs, bt[t].slope, bt[t].K); kk += reads[r].n; }
        printf("%-44s H0=%.4f\n", bt[t].name, entropy_i32(rsub, sub)); fflush(stdout);
    }
    return 0;
}
