// LPC order 1-4 with per-read quantized Q12 coefficients (integer-exact predictor), H0 + context entropy.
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
    uint32_t *cnt = calloc((size_t)nctx * MAXV, sizeof(uint32_t)); uint32_t *tot = calloc(nctx, sizeof(uint32_t));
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
static int bucket_abs(int32_t r, int nb) {
    int a = r < 0 ? -r : r;
    static const int th[16] = {0,1,2,3,5,8,12,18,27,40,60,90,135,200,300,100000};
    int b = 0; while (b < nb - 1 && a >= th[b+1]) b++;
    return b;
}
static int bucket_vol(int v) {
    if (v < 20) return 0; if (v < 32) return 1; if (v < 48) return 2; if (v < 72) return 3; if (v < 112) return 4; if (v < 180) return 5; return 6;
}
static int bucket_lvl(int d) {
    if (d < -64) return 0; if (d < -16) return 1; if (d < 0) return 2; if (d < 16) return 3; if (d < 64) return 4; return 5;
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
    int32_t *ctx = malloc(sizeof(int32_t) * total);
    for (int p = 1; p <= 4; p++) {
        for (int center = 0; center <= 1; center++) {
            size_t k = 0;
            for (uint64_t r = 0; r < n_reads; r++) {
                int16_t *s = reads[r].s; uint32_t n = reads[r].n;
                if (n == 0) continue;
                int64_t sum = 0; for (uint32_t i = 0; i < n; i++) sum += s[i];
                int mean = (int)(sum / n);
                double x[2000000]; // too big for stack; use malloc
                double *xx = malloc(sizeof(double) * n);
                for (uint32_t i = 0; i < n; i++) xx[i] = (double)s[i] - (center ? mean : 0);
                double ac[8] = {0};
                for (int lag = 0; lag <= p; lag++) {
                    double acc = 0;
                    for (uint32_t i = lag; i < n; i++) acc += xx[i] * xx[i - lag];
                    ac[lag] = acc;
                }
                double a[8] = {0}; a[0] = 1.0; double e = ac[0];
                if (e > 1e-9) {
                    for (int i = 1; i <= p; i++) {
                        double kk = -(ac[i] + (i > 1 ? ({ double t = 0; for (int j = 1; j < i; j++) t += a[j] * ac[i - j]; t; }) : 0.0)) / e;
                        double an[8]; for (int j = 0; j <= p; j++) an[j] = a[j];
                        for (int j = 1; j < i; j++) an[j] = a[j] + kk * a[i - j];
                        an[i] = kk;
                        for (int j = 0; j <= p; j++) a[j] = an[j];
                        e *= (1.0 - kk * kk);
                        if (e <= 1e-9) break;
                    }
                }
                int aq[4];
                for (int j = 0; j < p; j++) {
                    double c = -a[j + 1];
                    long q = lrint(c * 4096.0);
                    if (q > 32767) q = 32767; if (q < -32768) q = -32768;
                    aq[j] = (int)q;
                }
                int vol_q = 0;
                for (uint32_t i = 0; i < n; i++) {
                    int xv = s[i];
                    int pred;
                    if (i < (uint32_t)p) {
                        pred = (i == 0) ? 0 : s[i - 1];
                    } else {
                        int64_t acc = 0;
                        for (int j = 0; j < p; j++) {
                            int sv = (int)s[i - 1 - j] - (center ? mean : 0);
                            acc += (int64_t)aq[j] * sv;
                        }
                        int pv = (int)((acc + 2048) >> 12) + (center ? mean : 0);
                        if (pv < -32768) pv = -32768; if (pv > 32767) pv = 32767;
                        pred = pv;
                    }
                    int ri = xv - pred;
                    res[k + i] = ri;
                    int pb = bucket_abs(i == 0 ? 0 : res[k + i - 1], 15);
                    int vb = bucket_vol(vol_q);
                    int lb = bucket_lvl((pred) - mean);
                    ctx[k + i] = (pb * 7 + vb) * 6 + lb;
                    int a = ri < 0 ? -ri : ri;
                    vol_q = (vol_q * 9 + a * 4 + 5) / 10;
                }
                free(xx);
                k += n;
            }
            printf("LPC p=%d center=%d H0=%.4f H(ctx3150)=%.4f\n", p, center, entropy_i32(res, total), cond_entropy(res, ctx, total, 15*7*6)); fflush(stdout);
        }
    }
    return 0;
}
