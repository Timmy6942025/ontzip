// Signal E: 2-state Kalman (float) + soft reset, H0/H(ctx40) tuning.
// Build: clang -O3 -o kalman2 kalman2.c -lm
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
static uint8_t *read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(n); if (fread(b, 1, n, f) != (size_t)n) exit(1);
    fclose(f); *out_len = n; return b;
}
static const uint8_t CTX_TAB[320] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,0,0,0,0,0,0,1,1,1,1,1,1,2,2,2,2,2,2,2,2,2,2,2,2,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,0,0,0,0,15,15,15,15,20,20,20,20,20,20,20,20,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,35,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
static inline int32_t ctx_of(uint32_t age, int32_t level, int32_t read_mean, int32_t prev) {
    int32_t d = (level >> 8) - read_mean;
    int32_t dc = d < -64 ? -64 : d > 63 ? 63 : d;
    uint64_t lv = CTX_TAB[(dc + 64) & 127];
    if (age <= 1) return (int32_t)(age * 6 + lv);
    else if (age <= 3) return (int32_t)(12 + (lv >> 1));
    else {
        uint32_t ag32 = age < 64 ? age : 64;
        int32_t a = prev < 0 ? -prev : prev;
        int32_t ac = a > 63 ? 63 : a;
        return (int32_t)(CTX_TAB[192 + (ag32 & 127)] + CTX_TAB[128 + (ac & 63)]);
    }
}
#define MAXV 1024
#define NCTX 64
static uint32_t cnt[NCTX][MAXV]; static uint32_t tot[NCTX];
static double cond_ent(int nctx, size_t n) {
    double h = 0;
    for (int c = 0; c < nctx; c++) if (tot[c]) {
        double hc = 0;
        for (int i = 0; i < MAXV; i++) if (cnt[c][i]) { double p = (double)cnt[c][i]/tot[c]; hc -= p*log2(p); }
        h += hc * tot[c];
    }
    return h / n;
}
int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "corpora/signal_subset.ontr";
    size_t len; uint8_t *buf = read_file(path, &len);
    uint64_t n_reads; memcpy(&n_reads, buf + 8, 8);
    size_t pos = 16;
    int16_t **sigs = malloc(sizeof(void*) * n_reads); uint32_t *lens = malloc(sizeof(uint32_t) * n_reads);
    for (uint64_t r = 0; r < n_reads; r++) { pos += 50; uint32_t ns; memcpy(&ns, buf + pos, 4); pos += 4; sigs[r] = (int16_t *)(buf + pos); lens[r] = ns; pos += (size_t)ns * 2; }
    // args: ql qs damp Rscale Tscale rampscale (6 per config)
    int a = 2;
    while (a + 5 < argc) {
        double ql = atof(argv[a]), qs = atof(argv[a+1]), damp = atof(argv[a+2]), Rscale = atof(argv[a+3]), Tscale = atof(argv[a+4]), rampscale = atof(argv[a+5]);
        memset(cnt, 0, sizeof(cnt)); memset(tot, 0, sizeof(tot));
        static uint32_t h0[MAXV]; memset(h0, 0, sizeof(h0)); size_t n0 = 0;
        for (uint64_t r = 0; r < n_reads; r++) {
            int16_t *s = sigs[r]; uint32_t n = lens[r];
            if (n == 0) continue;
            int16_t s0 = s[0];
            int64_t sum = 0; for (uint32_t i = 0; i < n; i++) sum += s[i];
            int64_t mean_i = sum / (int64_t)n;
            int32_t mean32 = (int32_t)(mean_i < -32768 ? -32768 : mean_i > 32767 ? 32767 : mean_i);
            static uint32_t hist[1024]; memset(hist, 0, sizeof(hist)); uint32_t total_d2 = 0;
            if (n >= 3) {
                uint64_t span = n - 2; uint64_t step = span > 8192 ? span / 8192 : 1;
                for (uint64_t j = 2; j < n; j += step) {
                    int32_t d2 = (int32_t)s[j] - 2*(int32_t)s[j-1] + (int32_t)s[j-2];
                    int32_t aa = d2 < 0 ? -d2 : d2; uint64_t b = aa > 1023 ? 1023 : (uint64_t)aa;
                    hist[b]++; total_d2++;
                }
            }
            uint32_t med = 0;
            if (total_d2 > 0) { uint32_t half = (total_d2 + 1) / 2, cum = 0; for (int b = 0; b < 1024; b++) { cum += hist[b]; if (cum >= half) { med = b; break; } } }
            double sig_est = (med / 0.6745 / sqrt(6.0));
            double R = Rscale * sig_est * sig_est;
            double T = Tscale * sig_est;
            double ramp = rampscale * sig_est; if (ramp < 1) ramp = 1;
            double level = (double)s0, slope = 0.0;
            double Pa = R, Pb = 0.0, Pc = 4.0;
            uint32_t age = 0; int32_t prev = 0;
            for (uint32_t k = 1; k < n; k++) {
                int32_t x = s[k];
                // predict
                double mL = level + slope, mS = damp * slope;
                double a00 = Pa + 2*Pb + Pc + ql;
                double a01 = damp * (Pb + Pc);
                double a11 = damp * damp * Pc + qs;
                double Sv = a00 + R;
                double e = x - mL;
                int32_t ri = (int32_t)llround(e);
                int32_t lvl8 = (int32_t)llround(level * 256.0);
                int32_t ctx = ctx_of(age, lvl8, mean32, prev);
                int v = ri + 512; if (v < 0) v = 0; if (v >= MAXV) v = MAXV - 1;
                h0[v]++; n0++;
                cnt[ctx][v]++; tot[ctx]++;
                double K0 = a00 / Sv, K1 = a01 / Sv;
                double uL = mL + K0 * e, uS = mS + K1 * e;
                double uPa = (1 - K0) * a00, uPb = (1 - K0) * a01, uPc = a11 - a01 * a01 / Sv;
                double aa = fabs(e);
                double w = (aa - (T - ramp)) / (2 * ramp);
                if (w < 0) w = 0; if (w > 1) w = 1;
                level = uL + w * (x - uL);
                slope = uS * (1 - w);
                Pa = uPa; Pb = uPb; Pc = uPc;
                int reset = w > 0.5;
                age = reset ? 0 : age + 1;
                prev = reset ? 0 : ri;
            }
        }
        double h0e = 0; for (int i = 0; i < MAXV; i++) if (h0[i]) { double p = (double)h0[i]/n0; h0e -= p*log2(p); }
        printf("ql=%.2f qs=%.4f damp=%.2f Rscale=%.2f T=%.2f ramp=%.2f | H0=%.4f H(ctx40)=%.4f\n", ql, qs, damp, Rscale, Tscale, rampscale, h0e, cond_ent(40, n0));
        a += 6;
    }
    return 0;
}
