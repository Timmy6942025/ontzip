// Simulate rANS code length with quantized frequency tables for candidate schemes.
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
static int32_t *res, *ctx128, *ctx64, *ctx32, *ctx16, *ctx256, *ctx512, *ctx1024;
static size_t gk;
static inline int sb_of(double s) { return s < 8 ? 0 : s < 10 ? 1 : s < 12 ? 2 : s < 14 ? 3 : s < 17 ? 4 : s < 21 ? 5 : s < 27 ? 6 : 7; }
static inline int pb_of(int a) { return a < 3 ? 0 : a < 6 ? 1 : a < 10 ? 2 : a < 16 ? 3 : a < 24 ? 4 : a < 40 ? 5 : a < 70 ? 6 : 7; }

int main() {
    Corpus c = load_corpus("/Users/Timothy/ontzip/corpora/signal_subset.ontr");
    double *sigmas = malloc(sizeof(double) * c.n_reads);
    for (uint64_t r = 0; r < c.n_reads; r++) sigmas[r] = read_sigma(c.sigs[r], c.lens[r]);
    size_t N = c.total + 16;
    res = malloc(sizeof(int32_t) * N);
    ctx128 = malloc(sizeof(int32_t) * N); ctx64 = malloc(sizeof(int32_t) * N); ctx32 = malloc(sizeof(int32_t) * N);
    ctx16 = malloc(sizeof(int32_t) * N); ctx256 = malloc(sizeof(int32_t) * N); ctx512 = malloc(sizeof(int32_t) * N); ctx1024 = malloc(sizeof(int32_t) * N);
    build_tables(16, 0.1, 49, 4);
    gk = 0;
    int32_t max_abs = 0;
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
            if (abs(e) > max_abs) max_abs = abs(e);
            int sb = sb_of(sig_est), pb = pb_of(prev_r < 0 ? -prev_r : prev_r), sgn = prev_r < 0 ? 0 : 1;
            int lvb = pred < 500 ? 0 : pred < 650 ? 1 : pred < 750 ? 2 : pred < 850 ? 3 : pred < 950 ? 4 : pred < 1100 ? 5 : 6;
            int ab = age < 1 ? 0 : age < 2 ? 1 : age < 4 ? 2 : age < 8 ? 3 : age < 16 ? 4 : age < 32 ? 5 : age < 64 ? 6 : 7;
            ctx16[gk] = (sb >> 1) * 4 + (pb >> 1);
            ctx32[gk] = sb * 4 + (pb >> 1);
            ctx64[gk] = sb * 8 + pb;
            ctx128[gk] = sb * 16 + pb * 2 + sgn;
            ctx256[gk] = sb * 32 + pb * 4 + sgn * 2 + (ab >= 4 ? 1 : 0);
            ctx512[gk] = sb * 64 + pb * 8 + sgn * 4 + (lvb >> 1);
            ctx1024[gk] = sb * 128 + pb * 16 + sgn * 8 + lvb;
            gk++;
            int64_t e2 = (int64_t)e * e;
            if (e2 > thresh_tab[age]) { level = x << 8; slope = 0; age = 0; }
            else { level = pred_q + ((K_tab[age] * e) >> 8); slope = slope + ((Ks_tab[age] * e) >> 8); if (age < MAXAGE) age++; }
            sig_est = 0.95 * sig_est + 0.05 * fabs((double)e) * 1.25;
            if (sig_est < 4) sig_est = 4;
            prev_r = e;
        }
    }
    printf("max |e| = %d\n", max_abs);
    struct { const char *name; int32_t *ctx; int nctx; } cs[] = {
        {"ctx16", ctx16, 16}, {"ctx32", ctx32, 32}, {"ctx64", ctx64, 64}, {"ctx128", ctx128, 128},
        {"ctx256", ctx256, 256}, {"ctx512", ctx512, 512}, {"ctx1024", ctx1024, 1024},
    };
    for (int ci = 0; ci < 7; ci++) {
        int nctx = cs[ci].nctx; int32_t *ctx = cs[ci].ctx;
        printf("%s: Hfull=%.4f\n", cs[ci].name, cond_entropy_i32(res, ctx, gk, nctx));
        // schemes: main alphabet M_sym (zigzag < M_sym-1 else escape), tail model 256 symbols (t = az-(M_sym-1), <255 else escape), raw 17 bits
        int mains[3] = {256, 512, 1024};
        for (int mi = 0; mi < 3; mi++) {
            int MS = mains[mi];
            for (int prec = 10; prec <= 12; prec += 2) {
                int P = 1 << prec;
                // count main symbols per context
                uint32_t *cnt = calloc((size_t)nctx * MS, sizeof(uint32_t));
                uint32_t *tot = calloc(nctx, sizeof(uint32_t));
                uint32_t tcnt[256] = {0}; size_t ttot = 0, raw = 0;
                for (size_t i = 0; i < gk; i++) {
                    int32_t e = res[i]; int az = e >= 0 ? 2*e : -2*e - 1;
                    int sym = az < MS - 1 ? az : MS - 1;
                    int cc = ctx[i];
                    cnt[(size_t)cc * MS + sym]++; tot[cc]++;
                    if (sym == MS - 1) {
                        int t = az - (MS - 1);
                        int ts = t < 255 ? t : 255;
                        tcnt[ts]++; ttot++;
                        if (ts == 255) raw++;
                    }
                }
                // quantize main frequencies to P with simple method: f = max(1, round(c*P/tot)), adjust sum to P
                double bits = 0; size_t table_bytes = 0;
                for (int cc = 0; cc < nctx; cc++) {
                    if (!tot[cc]) continue;
                    uint32_t *f = calloc(MS, sizeof(uint32_t));
                    int64_t sum = 0; int nz = 0;
                    for (int s = 0; s < MS; s++) {
                        uint32_t c0 = cnt[(size_t)cc * MS + s];
                        if (c0) { int64_t v = ((int64_t)c0 * P + tot[cc]/2) / tot[cc]; if (v < 1) v = 1; f[s] = (uint32_t)v; sum += v; nz++; }
                    }
                    // adjust
                    while (sum > P) { int best = -1; uint32_t bf = 1; for (int s = 0; s < MS; s++) if (f[s] > bf) { bf = f[s]; best = s; } if (best < 0) break; f[best]--; sum--; }
                    while (sum < P) { int best = 0; uint32_t bc = 0; for (int s = 0; s < MS; s++) if (cnt[(size_t)cc*MS+s] > bc) { bc = cnt[(size_t)cc*MS+s]; best = s; } f[best]++; sum++; }
                    for (int s = 0; s < MS; s++) if (cnt[(size_t)cc*MS+s]) bits += (double)cnt[(size_t)cc*MS+s] * -log2((double)f[s] / P);
                    table_bytes += (size_t)nz * 2; // store (sym delta, freq) ~ 2 bytes per nonzero
                    free(f);
                }
                // tail model: 256 symbols global, quantize to P
                {
                    uint32_t f[256] = {0}; int64_t sum = 0; int nz = 0;
                    for (int s = 0; s < 256; s++) if (tcnt[s]) { int64_t v = ((int64_t)tcnt[s] * P + ttot/2) / (ttot ? ttot : 1); if (v < 1) v = 1; f[s] = (uint32_t)v; sum += v; nz++; }
                    while (sum > P) { int best = -1; uint32_t bf = 1; for (int s = 0; s < 256; s++) if (f[s] > bf) { bf = f[s]; best = s; } if (best < 0) break; f[best]--; sum--; }
                    while (sum < P) { int best = 0; uint32_t bc = 0; for (int s = 0; s < 256; s++) if (tcnt[s] > bc) { bc = tcnt[s]; best = s; } f[best]++; sum++; }
                    for (int s = 0; s < 256; s++) if (tcnt[s]) bits += (double)tcnt[s] * -log2((double)f[s] / P);
                    table_bytes += (size_t)nz * 2;
                }
                bits += (double)raw * 17.0;
                double bps = bits / gk;
                // table overhead for a 16MB block (8.4M samples): table_bytes*8 / 8.4M
                double table_bps = (double)table_bytes * 8.0 / 8388608.0;
                printf("  main=%4d prec=%2d: data=%.4f tail=%.4f%% raw=%.4f%% table=%zuB (+%.4f b/s @16MB) total=%.4f\n",
                       MS, prec, bps, 100.0*ttot/gk, 100.0*raw/gk, table_bytes, table_bps, bps + table_bps);
                free(cnt); free(tot);
            }
        }
    }
    return 0;
}
