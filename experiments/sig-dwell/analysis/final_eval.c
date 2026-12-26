// Evaluate final candidate configs: fixed-point predictor with integer EWMA, contexts, 3-level tail, u8 tables.
#include "common.h"
static double read_sigma(const int16_t *s, uint32_t n) {
    static uint32_t hist[1024]; memset(hist, 0, sizeof(hist));
    size_t tot = 0;
    for (uint32_t i = 1; i < n; i++) { int d = (int)s[i] - (int)s[i-1]; if (d < 0) d = -d; if (d < 1023) { hist[d]++; tot++; } }
    size_t acc = 0, target = tot / 2; int med = 0;
    for (int i = 0; i < 1023; i++) { acc += hist[i]; if (acc >= target) { med = i; break; } }
    double sig = med / 0.6745 / sqrt(2.0); if (sig < 3.0) sig = 3.0; return sig;
}
#define MAXAGE 256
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
static int32_t *res, *ctx[8];
static size_t gk;
static inline int sb_of(double s) { return s < 8 ? 0 : s < 10 ? 1 : s < 12 ? 2 : s < 14 ? 3 : s < 17 ? 4 : s < 21 ? 5 : s < 27 ? 6 : 7; }
static inline int pb_of(int a) { return a < 3 ? 0 : a < 6 ? 1 : a < 10 ? 2 : a < 16 ? 3 : a < 24 ? 4 : a < 40 ? 5 : a < 70 ? 6 : 7; }

static double quantize_bits(const uint32_t *cnt, const uint32_t *tot, int nctx, int MS, int P, size_t *table_bytes) {
    double bits = 0; size_t tb = 0;
    for (int cc = 0; cc < nctx; cc++) {
        if (!tot[cc]) continue;
        uint32_t *f = calloc(MS, sizeof(uint32_t));
        int64_t sum = 0; int nz = 0;
        for (int s = 0; s < MS; s++) {
            uint32_t c0 = cnt[(size_t)cc * MS + s];
            if (c0) { int64_t v = ((int64_t)c0 * P + tot[cc]/2) / tot[cc]; if (v < 1) v = 1; f[s] = (uint32_t)v; sum += v; nz++; }
        }
        while (sum > P) { int best = -1; uint32_t bf = 1; for (int s = 0; s < MS; s++) if (f[s] > bf) { bf = f[s]; best = s; } if (best < 0) break; f[best]--; sum--; }
        while (sum < P) { int best = 0; uint32_t bc = 0; for (int s = 0; s < MS; s++) if (cnt[(size_t)cc*MS+s] > bc) { bc = cnt[(size_t)cc*MS+s]; best = s; } f[best]++; sum++; }
        for (int s = 0; s < MS; s++) if (cnt[(size_t)cc*MS+s]) bits += (double)cnt[(size_t)cc*MS+s] * -log2((double)f[s] / P);
        // u8 table: nz prefix + 2 bytes header (nz u16) + optional scale u16
        int last = 0; for (int s = 0; s < MS; s++) if (f[s]) last = s;
        uint32_t mx = 0; for (int s = 0; s <= last; s++) if (f[s] > mx) mx = f[s];
        tb += 2 + (last + 1) + (mx > 255 ? 2 : 0);
        free(f);
    }
    *table_bytes = tb;
    return bits;
}

int main() {
    Corpus c = load_corpus("/Users/Timothy/ontzip/corpora/signal_subset.ontr");
    double *sigmas = malloc(sizeof(double) * c.n_reads);
    for (uint64_t r = 0; r < c.n_reads; r++) sigmas[r] = read_sigma(c.sigs[r], c.lens[r]);
    size_t N = c.total + 16;
    res = malloc(sizeof(int32_t) * N);
    for (int i = 0; i < 8; i++) ctx[i] = malloc(sizeof(int32_t) * N);
    build_tables(16, 0.1, 49, 4);
    // test integer EWMA alpha shifts: shift=4 (1/16), 5 (1/32), 6 (1/64); mult=320 (1.25 in Q8)
    int shifts[3] = {4, 5, 6};
    for (int si = 0; si < 3; si++) {
        int shift = shifts[si];
        gk = 0;
        for (uint64_t r = 0; r < c.n_reads; r++) {
            const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
            int32_t sig_q = (int32_t)(sigmas[r] * 256.0);
            int64_t level = (int64_t)s[0] << 8, slope = 0;
            int age = 0; int32_t prev_r = 0;
            for (uint32_t i = 0; i < n; i++) {
                int64_t x = s[i];
                int64_t pred_q = level + slope;
                int64_t pred = (pred_q + 128) >> 8;
                int32_t e = (int32_t)(x - pred);
                res[gk] = e;
                int sigi = sig_q >> 8; if (sigi < 0) sigi = 0; if (sigi > 63) sigi = 63;
                int sb = sb_of((double)sigi);
                int pb = pb_of(prev_r < 0 ? -prev_r : prev_r);
                int sgn = prev_r < 0 ? 0 : 1;
                int lvb = pred < 500 ? 0 : pred < 650 ? 1 : pred < 750 ? 2 : pred < 850 ? 3 : pred < 950 ? 4 : pred < 1100 ? 5 : 6;
                int ab = age < 1 ? 0 : age < 2 ? 1 : age < 4 ? 2 : age < 8 ? 3 : age < 16 ? 4 : age < 32 ? 5 : age < 64 ? 6 : 7;
                ctx[0][gk] = (sb >> 1) * 4 + (pb >> 1); // 16
                ctx[1][gk] = sb * 4 + (pb >> 1); // 32
                ctx[2][gk] = sb * 8 + pb; // 64
                ctx[3][gk] = sb * 16 + pb * 2 + sgn; // 128
                ctx[4][gk] = sb * 64 + pb * 8 + sgn * 4 + (lvb >> 1); // 512
                ctx[5][gk] = sb * 128 + pb * 16 + sgn * 8 + lvb; // 1024
                ctx[6][gk] = sb * 32 + pb * 4 + sgn * 2 + (ab >= 4 ? 1 : 0); // 256
                ctx[7][gk] = sb * 16 + pb * 2 + sgn; // dup
                gk++;
                int64_t e2 = (int64_t)e * e;
                if (e2 > thresh_tab[age]) { level = x << 8; slope = 0; age = 0; }
                else { level = pred_q + ((K_tab[age] * e) >> 8); slope = slope + ((Ks_tab[age] * e) >> 8); if (age < MAXAGE) age++; }
                int32_t ae = e < 0 ? -e : e;
                sig_q += ((ae * 320) - sig_q) >> shift;
                if (sig_q < 1024) sig_q = 1024;
                prev_r = e;
            }
        }
        printf("EWMA shift=%d: H0=%.4f Hc32=%.4f Hc64=%.4f Hc128=%.4f Hc512=%.4f Hc1024=%.4f\n", shift, entropy_i32(res, gk),
               cond_entropy_i32(res, ctx[1], gk, 32), cond_entropy_i32(res, ctx[2], gk, 64), cond_entropy_i32(res, ctx[3], gk, 128),
               cond_entropy_i32(res, ctx[4], gk, 512), cond_entropy_i32(res, ctx[5], gk, 1024));
    }
    // 3-level scheme for ctx32, ctx64, ctx128 with u8 table overhead
    const char *names[4] = {"ctx32", "ctx64", "ctx128", "ctx512"};
    int idxs[4] = {1, 2, 3, 4};
    int nctxs[4] = {32, 64, 128, 512};
    for (int ci = 0; ci < 4; ci++) {
        int nctx = nctxs[ci]; int32_t *cc = ctx[idxs[ci]];
        uint32_t *cnt = calloc((size_t)nctx * 256, sizeof(uint32_t));
        uint32_t *tot = calloc(nctx, sizeof(uint32_t));
        uint32_t t1[256] = {0}, t2[256] = {0}; size_t n1 = 0, n2 = 0, raw = 0;
        for (size_t i = 0; i < gk; i++) {
            int32_t e = res[i]; int az = e >= 0 ? 2*e : -2*e - 1;
            int sym = az < 255 ? az : 255;
            int c0 = cc[i]; cnt[(size_t)c0 * 256 + sym]++; tot[c0]++;
            if (sym == 255) {
                int t = az - 255;
                if (t < 255) { t1[t]++; n1++; }
                else { int u = t - 255; if (u < 255) { t2[u]++; n2++; } else raw++; }
            }
        }
        size_t tb1, tb2, tb3;
        double bits = quantize_bits(cnt, tot, nctx, 256, 4096, &tb1);
        uint32_t tot1[1] = {(uint32_t)n1}, tot2[1] = {(uint32_t)n2};
        bits += quantize_bits(t1, tot1, 1, 256, 4096, &tb2);
        bits += quantize_bits(t2, tot2, 1, 256, 4096, &tb3);
        bits += (double)raw * 17.0;
        double bps = bits / gk;
        double table_bps = (double)(tb1 + tb2 + tb3) * 8.0 / 8388608.0;
        printf("%s 3-level u8 tables: data=%.4f table=%zuB (+%.4f @16MB) total=%.4f bits/sample = %.4f B/sample\n",
               names[ci], bps, tb1+tb2+tb3, table_bps, bps + table_bps, (bps + table_bps)/8.0);
        free(cnt); free(tot);
    }
    return 0;
}
