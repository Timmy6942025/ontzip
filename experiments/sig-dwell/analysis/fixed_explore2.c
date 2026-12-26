// Fixed-point table-driven Kalman-LLT: context and alphabet analysis.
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
        K_tab[age] = (int64_t)llround(K * 65536.0);
        Ks_tab[age] = (int64_t)llround(Ks * 65536.0);
        thresh_tab[age] = (int64_t)floor(k * k * S);
        P = (1 - K) * Pp; Ps = (1 - K) * Psp;
    }
}

static int32_t *res, *ctx[12];
static size_t gk;
static inline int sb_of(double s) { return s < 8 ? 0 : s < 10 ? 1 : s < 12 ? 2 : s < 14 ? 3 : s < 17 ? 4 : s < 21 ? 5 : s < 27 ? 6 : 7; }
static inline int pb_of(int a) { return a < 3 ? 0 : a < 6 ? 1 : a < 10 ? 2 : a < 16 ? 3 : a < 24 ? 4 : a < 40 ? 5 : a < 70 ? 6 : 7; }
static inline int ab_of(int a) { return a < 1 ? 0 : a < 2 ? 1 : a < 4 ? 2 : a < 8 ? 3 : a < 16 ? 4 : a < 32 ? 5 : a < 64 ? 6 : 7; }

static void run_fixed(const Corpus *c, const double *sigmas, double ql, double qs, double R, double k, double ewma_alpha, double ewma_mult) {
    build_tables(ql, qs, R, k);
    gk = 0;
    for (uint64_t r = 0; r < c->n_reads; r++) {
        const int16_t *s = c->sigs[r]; uint32_t n = c->lens[r];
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
            ctx[0][gk] = sb * 8 + pb;                        // 64
            ctx[1][gk] = sb * 16 + pb * 2 + sgn;             // 128
            ctx[2][gk] = sb * 16 + pb * 2 + (ab >> 2);       // 128
            ctx[3][gk] = sb * 32 + pb * 4 + (ab >> 1);       // 256
            ctx[4][gk] = (sb >> 1) * 16 + (pb >> 1) * 4 + (ab >> 1); // 64
            ctx[5][gk] = sb * 16 + (pb >> 1) * 4 + (ab >> 1); // 128
            ctx[6][gk] = sb * 32 + pb * 4 + (ab >> 1);       // 256 (same as 3)
            ctx[7][gk] = (sb >> 1) * 32 + (pb >> 1) * 8 + (ab >> 1) * 2 + sgn; // 128
            ctx[8][gk] = sb * 32 + (pb >> 1) * 8 + (pb2 >> 1); // 256
            ctx[9][gk] = (sb >> 1) * 16 + (pb >> 1) * 4 + (pb2 >> 1); // 64
            ctx[10][gk] = sb * 8 + pb; // dup
            ctx[11][gk] = sb * 16 + pb * 2 + (age < 1 ? 0 : 1); // 128
            gk++;
            int64_t e2 = (int64_t)e * e;
            if (e2 > thresh_tab[age]) { level = x << 8; slope = 0; age = 0; }
            else {
                level = pred_q + ((K_tab[age] * e) >> 8);
                slope = slope + ((Ks_tab[age] * e) >> 8);
                if (age < MAXAGE) age++;
            }
            sig_est = (1.0 - ewma_alpha) * sig_est + ewma_alpha * fabs((double)e) * ewma_mult;
            if (sig_est < 4) sig_est = 4;
            prev2_r = prev_r; prev_r = e;
        }
    }
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c = load_corpus(path);
    printf("reads=%llu samples=%zu\n", (unsigned long long)c.n_reads, c.total); fflush(stdout);
    double *sigmas = malloc(sizeof(double) * c.n_reads);
    for (uint64_t r = 0; r < c.n_reads; r++) sigmas[r] = read_sigma(c.sigs[r], c.lens[r]);
    size_t N = c.total + 16;
    res = malloc(sizeof(int32_t) * N);
    for (int i = 0; i < 12; i++) ctx[i] = malloc(sizeof(int32_t) * N);
    run_fixed(&c, sigmas, 16, 0.1, 49, 4, 0.05, 1.25);
    printf("H0=%.4f\n", entropy_i32(res, gk));
    const char *names[12] = {"sb8*pb8=64", "sb8*pb8*sign=128", "sb8*pb8*age2=128", "sb8*pb8*age4=256", "sb4*pb4*age4=64", "sb8*pb4*age4=128", "dup", "sb4*pb4*age4*sign=128", "sb8*pb4*pb2_4=256", "sb4*pb4*pb2_4=64", "dup", "sb8*pb8*age1=128"};
    int nctxs[12] = {64, 128, 128, 256, 64, 128, 256, 128, 256, 64, 64, 128};
    for (int i = 0; i < 12; i++) {
        if (i == 6 || i == 10) continue;
        printf("%-26s H=%.4f\n", names[i], cond_entropy_i32(res, ctx[i], gk, nctxs[i]));
    }
    // alphabet analysis for ctx0
    for (int alpha_bits = 8; alpha_bits <= 12; alpha_bits++) {
        int lim = 1 << alpha_bits;
        // map zigzag < lim-1 to symbol, else escape (lim-1) + raw 17 bits
        size_t tail = 0; double tail_bits = 0;
        // compute entropy of mapped symbols per ctx0 + tail bits
        static uint32_t cnt[64][4096]; static uint32_t tot[64];
        memset(cnt, 0, sizeof(cnt)); memset(tot, 0, sizeof(tot));
        for (size_t i = 0; i < gk; i++) {
            int32_t e = res[i]; int az = e >= 0 ? 2*e : -2*e - 1;
            int sym = az < lim - 1 ? az : lim - 1;
            if (sym == lim - 1) { tail++; tail_bits += 17; }
            int cc = ctx[0][i]; cnt[cc][sym]++; tot[cc]++;
        }
        double h = 0;
        for (int cc = 0; cc < 64; cc++) if (tot[cc]) {
            double hc = 0;
            for (int s = 0; s < lim; s++) if (cnt[cc][s]) { double p = (double)cnt[cc][s] / tot[cc]; hc -= p * log2(p); }
            h += hc * tot[cc];
        }
        h /= gk;
        printf("alphabet %d: H_sym=%.4f tail=%.4f%% tail_bits/sample=%.4f total=%.4f\n", lim, h, 100.0*tail/gk, tail_bits/gk, h + tail_bits/gk);
    }
    return 0;
}
