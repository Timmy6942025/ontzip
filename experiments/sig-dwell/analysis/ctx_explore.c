// Context feature exploration on fixed-point Kalman-LLT residuals.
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
static int32_t *res, *ctx[16];
static size_t gk;
static inline int sb_of(double s) { return s < 8 ? 0 : s < 10 ? 1 : s < 12 ? 2 : s < 14 ? 3 : s < 17 ? 4 : s < 21 ? 5 : s < 27 ? 6 : 7; }
static inline int sb16_of(double s) { return s < 7 ? 0 : s < 8 ? 1 : s < 9 ? 2 : s < 10 ? 3 : s < 11 ? 4 : s < 12 ? 5 : s < 13 ? 6 : s < 14 ? 7 : s < 15.5 ? 8 : s < 17 ? 9 : s < 19 ? 10 : s < 21 ? 11 : s < 24 ? 12 : s < 27 ? 13 : s < 32 ? 14 : 15; }
static inline int pb_of(int a) { return a < 3 ? 0 : a < 6 ? 1 : a < 10 ? 2 : a < 16 ? 3 : a < 24 ? 4 : a < 40 ? 5 : a < 70 ? 6 : 7; }
static inline int pb16_of(int a) { return a < 2 ? 0 : a < 4 ? 1 : a < 6 ? 2 : a < 8 ? 3 : a < 10 ? 4 : a < 13 ? 5 : a < 16 ? 6 : a < 20 ? 7 : a < 24 ? 8 : a < 30 ? 9 : a < 40 ? 10 : a < 55 ? 11 : a < 70 ? 12 : a < 100 ? 13 : a < 150 ? 14 : 15; }
static inline int ab_of(int a) { return a < 1 ? 0 : a < 2 ? 1 : a < 4 ? 2 : a < 8 ? 3 : a < 16 ? 4 : a < 32 ? 5 : a < 64 ? 6 : 7; }

int main() {
    Corpus c = load_corpus("/Users/Timothy/ontzip/corpora/signal_subset.ontr");
    double *sigmas = malloc(sizeof(double) * c.n_reads);
    for (uint64_t r = 0; r < c.n_reads; r++) sigmas[r] = read_sigma(c.sigs[r], c.lens[r]);
    size_t N = c.total + 16;
    res = malloc(sizeof(int32_t) * N);
    for (int i = 0; i < 16; i++) ctx[i] = malloc(sizeof(int32_t) * N);
    build_tables(16, 0.1, 49, 4);
    gk = 0;
    for (uint64_t r = 0; r < c.n_reads; r++) {
        const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
        double sig_est = sigmas[r];
        int64_t level = (int64_t)s[0] << 8, slope = 0;
        int age = 0; int32_t prev_r = 0, prev2_r = 0;
        for (uint32_t i = 0; i < n; i++) {
            int64_t x = s[i];
            int64_t pred_q = level + slope;
            int64_t pred = (pred_q + 128) >> 8;
            int32_t e = (int32_t)(x - pred);
            res[gk] = e;
            int sb = sb_of(sig_est), pb = pb_of(prev_r < 0 ? -prev_r : prev_r), ab = ab_of(age);
            int pb2 = pb_of(prev2_r < 0 ? -prev2_r : prev2_r);
            int sgn = prev_r < 0 ? 0 : 1;
            int lvb = pred < 500 ? 0 : pred < 650 ? 1 : pred < 750 ? 2 : pred < 850 ? 3 : pred < 950 ? 4 : pred < 1100 ? 5 : 6;
            int slb = slope > 0 ? 1 : 0;
            ctx[0][gk] = sb * 16 + pb * 2 + sgn;                 // 128
            ctx[1][gk] = sb * 32 + pb * 4 + sgn * 2 + (ab >= 4 ? 1 : 0); // 256
            ctx[2][gk] = sb * 64 + pb * 8 + sgn * 4 + (ab >> 1); // 512
            ctx[3][gk] = sb * 64 + pb * 8 + (pb2 >> 1) * 2 + sgn; // 512
            ctx[4][gk] = sb * 64 + pb * 8 + sgn * 4 + (lvb >> 1); // 512
            ctx[5][gk] = sb * 32 + pb * 4 + sgn * 2 + slb;       // 256
            ctx[6][gk] = sb16_of(sig_est) * 16 + pb * 2 + sgn;   // 256
            ctx[7][gk] = sb * 32 + pb16_of(prev_r < 0 ? -prev_r : prev_r) * 2 + sgn; // 256
            ctx[8][gk] = sb * 32 + pb * 4 + sgn * 2 + (pb2 >= 4 ? 1 : 0); // 256
            ctx[9][gk] = sb * 64 + pb * 8 + sgn * 4 + (ab >= 2 ? (ab >= 5 ? 2 : 1) : 0); // 512
            ctx[10][gk] = sb * 128 + pb * 16 + sgn * 8 + (lvb); // 1024
            ctx[11][gk] = sb * 128 + pb * 16 + sgn * 8 + (lvb >> 1) * 2 + (pb2 >= 4 ? 1 : 0); // 1024
            ctx[12][gk] = sb * 64 + pb * 8 + sgn * 4 + (lvb >> 1); // dup of 4
            ctx[13][gk] = sb * 16 + pb * 2 + sgn; // dup
            ctx[14][gk] = sb * 16 + pb * 2 + sgn; // dup
            ctx[15][gk] = sb * 16 + pb * 2 + sgn; // dup
            gk++;
            int64_t e2 = (int64_t)e * e;
            if (e2 > thresh_tab[age]) { level = x << 8; slope = 0; age = 0; }
            else { level = pred_q + ((K_tab[age] * e) >> 8); slope = slope + ((Ks_tab[age] * e) >> 8); if (age < MAXAGE) age++; }
            sig_est = 0.95 * sig_est + 0.05 * fabs((double)e) * 1.25;
            if (sig_est < 4) sig_est = 4;
            prev2_r = prev_r; prev_r = e;
        }
    }
    printf("H0=%.4f\n", entropy_i32(res, gk));
    const char *names[12] = {"sb8*pb8*sign=128", "sb8*pb8*sign*age2=256", "sb8*pb8*sign*age4=512", "sb8*pb8*pb2_4*sign=512", "sb8*pb8*sign*lv4=512", "sb8*pb8*sign*slope2=256", "sb16*pb8*sign=256", "sb8*pb16*sign=256", "sb8*pb8*sign*pb2_2=256", "sb8*pb8*sign*age3=512", "sb8*pb8*sign*lv8=1024", "sb8*pb8*sign*lv4*pb2_2=1024"};
    int nctxs[12] = {128, 256, 512, 512, 512, 256, 256, 256, 256, 512, 1024, 1024};
    for (int i = 0; i < 12; i++) printf("%-28s H=%.4f\n", names[i], cond_entropy_i32(res, ctx[i], gk, nctxs[i]));
    // per-level-bucket residual stats (using pred bucket)
    double sum[7]={0}, sq[7]={0}, abss[7]={0}; size_t cnt[7]={0};
    // recompute pred bucket? we didn't store it; approximate using ctx[4] lvb = (ctx[4] & 3) -> lvb>>1
    for (size_t i = 0; i < gk; i++) { int b = ctx[4][i] & 3; double v = res[i]; sum[b]+=v; sq[b]+=v*v; abss[b]+=fabs(v); cnt[b]++; }
    for (int b = 0; b < 4; b++) printf("lv4 bucket %d: n=%zu mean=%.3f std=%.3f mad=%.3f\n", b, cnt[b], sum[b]/cnt[b], sqrt(sq[b]/cnt[b]-(sum[b]/cnt[b])*(sum[b]/cnt[b])), abss[b]/cnt[b]);
    return 0;
}
