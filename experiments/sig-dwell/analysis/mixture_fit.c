// Fit Gaussian mixture models per context and measure cross-entropy.
#include "common.h"

static double read_sigma(const int16_t *s, uint32_t n) {
    static uint32_t hist[1024]; memset(hist, 0, sizeof(hist));
    size_t tot = 0;
    for (uint32_t i = 1; i < n; i++) { int d = (int)s[i] - (int)s[i-1]; if (d < 0) d = -d; if (d < 1023) { hist[d]++; tot++; } }
    size_t acc = 0, target = tot / 2; int med = 0;
    for (int i = 0; i < 1023; i++) { acc += hist[i]; if (acc >= target) { med = i; break; } }
    double sig = med / 0.6745 / sqrt(2.0); if (sig < 3.0) sig = 3.0; return sig;
}
#define MAXAGE 512
static int64_t K_tab[MAXAGE+1], Ks_tab[MAXAGE+1], thresh_tab[MAXAGE+1];
static void build_tables(double ql, double qs, double R, double k) {
    double P = R, Ps = 0.01;
    for (int age = 0; age <= MAXAGE; age++) {
        double Pp = P + 2*Ps + Ps + ql, Psp = Ps + qs, S = Pp + R;
        double K = Pp / S, Ks = Psp / S;
        K_tab[age] = (int64_t)llround(K * 65536.0); Ks_tab[age] = (int64_t)llround(Ks * 65536.0);
        thresh_tab[age] = (int64_t)floor(k * k * S);
        P = (1 - K) * Pp; Ps = (1 - K) * Psp;
    }
}
static int32_t *res, *ctx;
static size_t gk;
static inline int sb_of(double s) { return s < 8 ? 0 : s < 10 ? 1 : s < 12 ? 2 : s < 14 ? 3 : s < 17 ? 4 : s < 21 ? 5 : s < 27 ? 6 : 7; }
static inline int pb_of(int a) { return a < 3 ? 0 : a < 6 ? 1 : a < 10 ? 2 : a < 16 ? 3 : a < 24 ? 4 : a < 40 ? 5 : a < 70 ? 6 : 7; }

int main() {
    Corpus c = load_corpus("/Users/Timothy/ontzip/corpora/signal_subset.ontr");
    double *sigmas = malloc(sizeof(double) * c.n_reads);
    for (uint64_t r = 0; r < c.n_reads; r++) sigmas[r] = read_sigma(c.sigs[r], c.lens[r]);
    size_t N = c.total + 16;
    res = malloc(sizeof(int32_t) * N); ctx = malloc(sizeof(int32_t) * N);
    build_tables(16, 0.1, 49, 4);
    gk = 0;
    for (uint64_t r = 0; r < c.n_reads; r++) {
        const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
        double sig_est = sigmas[r];
        int64_t level = (int64_t)s[0] << 8, slope = 0;
        int age = 0; int32_t prev_r = 0;
        for (uint32_t i = 0; i < n; i++) {
            int64_t x = s[i];
            int64_t pred_q = level + slope;
            int64_t pred = (pred_q + 128) >> 8;
            int32_t e = (int32_t)(x - pred);
            res[gk] = e;
            int sb = sb_of(sig_est), pb = pb_of(prev_r < 0 ? -prev_r : prev_r), sgn = prev_r < 0 ? 0 : 1;
            ctx[gk] = sb * 16 + pb * 2 + sgn;
            gk++;
            int64_t e2 = (int64_t)e * e;
            if (e2 > thresh_tab[age]) { level = x << 8; slope = 0; age = 0; }
            else { level = pred_q + ((K_tab[age] * e) >> 8); slope = slope + ((Ks_tab[age] * e) >> 8); if (age < MAXAGE) age++; }
            sig_est = 0.95 * sig_est + 0.05 * fabs((double)e) * 1.25;
            if (sig_est < 4) sig_est = 4;
            prev_r = e;
        }
    }
    // 2-component Gaussian mixture per context, means 0, EM
    double w[128], s1[128], s2[128];
    for (int cc = 0; cc < 128; cc++) { w[cc] = 0.9; s1[cc] = 10.0; s2[cc] = 50.0; }
    // initialize with per-context std
    double var[128] = {0}; size_t cnt[128] = {0};
    for (size_t i = 0; i < gk; i++) { int cc = ctx[i]; var[cc] += (double)res[i]*res[i]; cnt[cc]++; }
    for (int cc = 0; cc < 128; cc++) { double sd = cnt[cc] ? sqrt(var[cc]/cnt[cc]) : 12.0; s1[cc] = sd * 0.8; s2[cc] = sd * 3.0; w[cc] = 0.9; }
    for (int it = 0; it < 12; it++) {
        double nw[128] = {0}, nv1[128] = {0}, nv2[128] = {0}, nc[128] = {0};
        for (size_t i = 0; i < gk; i++) {
            int cc = ctx[i]; double e = res[i];
            double p1 = w[cc] * exp(-0.5*e*e/(s1[cc]*s1[cc])) / s1[cc];
            double p2 = (1-w[cc]) * exp(-0.5*e*e/(s2[cc]*s2[cc])) / s2[cc];
            double r1 = p1 / (p1 + p2 + 1e-300);
            nw[cc] += r1; nv1[cc] += r1 * e * e; nv2[cc] += (1-r1) * e * e; nc[cc] += 1;
        }
        for (int cc = 0; cc < 128; cc++) if (nc[cc] > 0) {
            w[cc] = (nw[cc] + 0.5) / (nc[cc] + 1.0);
            s1[cc] = sqrt((nv1[cc] + 1.0) / (nw[cc] + 0.1)); if (s1[cc] < 1.0) s1[cc] = 1.0;
            s2[cc] = sqrt((nv2[cc] + 1.0) / (nc[cc] - nw[cc] + 0.1)); if (s2[cc] < 1.0) s2[cc] = 1.0;
        }
    }
    double ce2 = 0;
    for (size_t i = 0; i < gk; i++) {
        int cc = ctx[i]; double e = res[i];
        double p = w[cc] * exp(-0.5*e*e/(s1[cc]*s1[cc])) / (sqrt(2*M_PI)*s1[cc]) + (1-w[cc]) * exp(-0.5*e*e/(s2[cc]*s2[cc])) / (sqrt(2*M_PI)*s2[cc]);
        ce2 += -log2(p);
    }
    printf("2-comp Gaussian mixture (means 0) CE=%.4f bits/sample\n", ce2/gk);
    // 3-component mixture
    double w3[128][3], s3[128][3];
    for (int cc = 0; cc < 128; cc++) { w3[cc][0]=0.85; w3[cc][1]=0.12; w3[cc][2]=0.03; s3[cc][0]=s1[cc]; s3[cc][1]=s1[cc]*2.5; s3[cc][2]=s1[cc]*8; }
    for (int it = 0; it < 12; it++) {
        double nw[128][3] = {{0}}, nv[128][3] = {{0}}, nc[128] = {0};
        for (size_t i = 0; i < gk; i++) {
            int cc = ctx[i]; double e = res[i];
            double p[3], ps = 0;
            for (int k = 0; k < 3; k++) { p[k] = w3[cc][k] * exp(-0.5*e*e/(s3[cc][k]*s3[cc][k])) / s3[cc][k]; ps += p[k]; }
            for (int k = 0; k < 3; k++) { double r = p[k] / (ps + 1e-300); nw[cc][k] += r; nv[cc][k] += r*e*e; }
            nc[cc] += 1;
        }
        for (int cc = 0; cc < 128; cc++) if (nc[cc] > 0) for (int k = 0; k < 3; k++) {
            w3[cc][k] = (nw[cc][k] + 0.1) / (nc[cc] + 0.3);
            s3[cc][k] = sqrt((nv[cc][k] + 1.0) / (nw[cc][k] + 0.1)); if (s3[cc][k] < 1.0) s3[cc][k] = 1.0;
        }
    }
    double ce3 = 0;
    for (size_t i = 0; i < gk; i++) {
        int cc = ctx[i]; double e = res[i]; double p = 0;
        for (int k = 0; k < 3; k++) p += w3[cc][k] * exp(-0.5*e*e/(s3[cc][k]*s3[cc][k])) / (sqrt(2*M_PI)*s3[cc][k]);
        ce3 += -log2(p);
    }
    printf("3-comp Gaussian mixture (means 0) CE=%.4f bits/sample\n", ce3/gk);
    // print fitted params for a few contexts
    for (int cc = 0; cc < 128; cc += 16) printf("ctx %d: w=%.3f s1=%.2f s2=%.2f | w3=%.3f/%.3f/%.3f s3=%.2f/%.2f/%.2f\n", cc, w[cc], s1[cc], s2[cc], w3[cc][0], w3[cc][1], w3[cc][2], s3[cc][0], s3[cc][1], s3[cc][2]);
    // shared shape: z = e / s_c, histogram with bin width 0.1, cross-entropy
    double scale[128];
    for (int cc = 0; cc < 128; cc++) scale[cc] = s1[cc];
    // use per-context std as scale
    double sd[128] = {0}; size_t cn[128] = {0};
    for (size_t i = 0; i < gk; i++) { int cc = ctx[i]; sd[cc] += (double)res[i]*res[i]; cn[cc]++; }
    for (int cc = 0; cc < 128; cc++) sd[cc] = cn[cc] ? sqrt(sd[cc]/cn[cc]) : 12.0;
    // histogram of z = e / sd[ctx] with bin width 0.05 from -10 to 10, plus tails
    int nb = 400; double bw = 0.05; double lo = -10.0;
    uint32_t *h = calloc(nb, sizeof(uint32_t)); size_t under = 0, over = 0;
    for (size_t i = 0; i < gk; i++) { double z = res[i] / sd[ctx[i]]; int b = (int)floor((z - lo)/bw); if (b < 0) under++; else if (b >= nb) over++; else h[b]++; }
    double ce_shape = 0;
    for (size_t i = 0; i < gk; i++) {
        double z = res[i] / sd[ctx[i]]; int b = (int)floor((z - lo)/bw);
        double p;
        if (b < 0) p = (double)under / gk / 0.5; // rough
        else if (b >= nb) p = (double)over / gk / 0.5;
        else p = (double)h[b] / gk / bw;
        ce_shape += -log2(p / sd[ctx[i]]);
    }
    printf("shared shape (z=e/std, bw=0.05) CE=%.4f bits/sample (under=%zu over=%zu)\n", ce_shape/gk, under, over);
    return 0;
}
