// Fit parametric residual models and two-level alphabet entropy for the fixed-point predictor.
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
            ctx[gk] = sb * 16 + pb * 2 + sgn; // 128
            gk++;
            int64_t e2 = (int64_t)e * e;
            if (e2 > thresh_tab[age]) { level = x << 8; slope = 0; age = 0; }
            else { level = pred_q + ((K_tab[age] * e) >> 8); slope = slope + ((Ks_tab[age] * e) >> 8); if (age < MAXAGE) age++; }
            sig_est = 0.95 * sig_est + 0.05 * fabs((double)e) * 1.25;
            if (sig_est < 4) sig_est = 4;
            prev_r = e;
        }
    }
    // full histogram entropy per context
    double Hfull = cond_entropy_i32(res, ctx, gk, 128);
    printf("Hfull(128 ctx)=%.4f\n", Hfull);
    // per-context stats: mean, std, mean abs
    double mu[128] = {0}, sd[128] = {0}, mad[128] = {0}; size_t cnt[128] = {0};
    for (size_t i = 0; i < gk; i++) { int c = ctx[i]; double v = res[i]; mu[c] += v; sd[c] += v*v; mad[c] += fabs(v); cnt[c]++; }
    for (int c = 0; c < 128; c++) if (cnt[c]) { mu[c] /= cnt[c]; sd[c] = sqrt(sd[c]/cnt[c] - mu[c]*mu[c]); mad[c] /= cnt[c]; if (sd[c] < 1.0) sd[c] = 1.0; } else { sd[c] = 10.0; }
    // cross-entropy under discrete Gaussian with per-context mean/std (no table transmission cost)
    double ce_gauss = 0, ce_laplace = 0, ce_t3 = 0, ce_t4 = 0, ce_t5 = 0;
    for (size_t i = 0; i < gk; i++) {
        int c = ctx[i]; double e = res[i] - mu[c]; double s = sd[c]; if (s < 1.0) s = 1.0;
        double pg = exp(-0.5*e*e/(s*s)) / (sqrt(2*M_PI)*s);
        double pl = exp(-fabs(e)*sqrt(2.0)/s) / (s*sqrt(2.0));
        // Student-t with nu=4, scale s (std = s): pdf = Gamma((nu+1)/2)/(sqrt(nu*pi)*Gamma(nu/2)*s) * (1 + (e/s)^2/nu)^(-(nu+1)/2)
        double t4 = (3.0/(8.0*s)) * pow(1.0 + e*e/(4.0*s*s), -2.5); // nu=4: Gamma(2.5)/(sqrt(4pi)*Gamma(2)*s) = 1.32934/(3.5449*s)=0.375/s
        double t5 = (8.0/(3.0*M_PI*sqrt(5.0)*s)) * pow(1.0 + e*e/(5.0*s*s), -3.0);
        double t3 = (2.0/(M_PI*sqrt(3.0)*s)) * pow(1.0 + e*e/(3.0*s*s), -2.0);
        ce_gauss += -log2(pg); ce_laplace += -log2(pl); ce_t4 += -log2(t4); ce_t5 += -log2(t5); ce_t3 += -log2(t3);
    }
    printf("CE gauss=%.4f laplace=%.4f t3=%.4f t4=%.4f t5=%.4f (bits/sample)\n", ce_gauss/gk, ce_laplace/gk, ce_t3/gk, ce_t4/gk, ce_t5/gk);
    // two-level alphabet: main 256 symbols (zigzag 0..254, escape 255), tail model 256 symbols (az-255 if <255 else escape), raw 17 bits
    // compute entropy of main symbols per ctx + tail entropy (global) + raw bits
    static uint32_t mcnt[128][256]; static uint32_t mtot[128];
    memset(mcnt, 0, sizeof(mcnt)); memset(mtot, 0, sizeof(mtot));
    uint32_t tcnt[256] = {0}; size_t ttot = 0, raw = 0;
    for (size_t i = 0; i < gk; i++) {
        int32_t e = res[i]; int az = e >= 0 ? 2*e : -2*e - 1;
        int sym = az < 255 ? az : 255;
        mcnt[ctx[i]][sym]++; mtot[ctx[i]]++;
        if (sym == 255) {
            int t = az - 255;
            int ts = t < 255 ? t : 255;
            tcnt[ts]++; ttot++;
            if (ts == 255) raw++;
        }
    }
    double Hmain = 0;
    for (int c = 0; c < 128; c++) if (mtot[c]) { double hc = 0; for (int s = 0; s < 256; s++) if (mcnt[c][s]) { double p = (double)mcnt[c][s]/mtot[c]; hc -= p*log2(p); } Hmain += hc*mtot[c]; }
    Hmain /= gk;
    double Htail = 0;
    for (int s = 0; s < 256; s++) if (tcnt[s]) { double p = (double)tcnt[s]/ttot; Htail -= p*log2(p); }
    double tail_bits = Htail * ttot / gk + (double)raw * 17 / gk;
    printf("two-level: Hmain=%.4f tail_frac=%.5f Htail=%.4f raw=%.5f%% total=%.4f\n", Hmain, (double)ttot/gk, Htail, 100.0*raw/gk, Hmain + tail_bits);
    // tail distribution details
    printf("tail az percentiles: ");
    size_t acc = 0; int ps[5] = {50, 75, 90, 95, 99}; int pi = 0;
    for (int s = 0; s < 256; s++) { acc += tcnt[s]; while (pi < 5 && acc >= (size_t)(ttot * ps[pi] / 100.0)) { printf("p%d=%d ", ps[pi], s + 255); pi++; } }
    printf("max_tail_bucket=%d raw=%zu\n", 255+255, raw);
    return 0;
}
