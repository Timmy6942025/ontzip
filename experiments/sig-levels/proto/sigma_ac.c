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
typedef struct { uint32_t start, len; } Dwell;
static size_t segment_read(const int16_t *s, uint32_t n, double sigma, double k, int m, Dwell *out, size_t cap) {
    size_t nd = 0; uint32_t start = 0; double sum = s[0]; uint32_t cnt = 1; int outn = 0;
    for (uint32_t i = 1; i < n; i++) {
        double mean = sum / cnt; double r = s[i] - mean;
        if (fabs(r) > k * sigma) { outn++; if (outn >= m) { uint32_t ns = i - outn + 1; if (nd < cap) out[nd++] = (Dwell){start, ns - start}; start = ns; sum = 0; cnt = 0; for (uint32_t j = ns; j <= i; j++) { sum += s[j]; cnt++; } outn = 0; } }
        else { outn = 0; sum += s[i]; cnt++; }
    }
    if (nd < cap) out[nd++] = (Dwell){start, n - start};
    return nd;
}
int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "corpora/signal_subset.ontr";
    size_t len; uint8_t *buf = read_file(path, &len);
    uint64_t n_reads; memcpy(&n_reads, buf + 8, 8);
    size_t pos = 16;
    int16_t **sigs = malloc(sizeof(void*) * n_reads); uint32_t *lens = malloc(sizeof(uint32_t) * n_reads);
    for (uint64_t r = 0; r < n_reads; r++) { pos += 50; uint32_t ns; memcpy(&ns, buf + pos, 4); pos += 4; sigs[r] = (int16_t *)(buf + pos); lens[r] = ns; pos += (size_t)ns * 2; }
    double *rsig = malloc(sizeof(double) * n_reads);
    for (uint64_t r = 0; r < n_reads; r++) {
        int16_t *s = sigs[r]; uint32_t n = lens[r];
        static uint32_t hist[65536]; memset(hist, 0, sizeof(hist)); uint32_t cnt = 0;
        for (uint32_t i = 2; i < n; i++) { int d = abs((int)s[i] - 2*(int)s[i-1] + (int)s[i-2]); if (d < 65536) { hist[d]++; cnt++; } }
        uint32_t acc = 0, med = 0; for (int i = 0; i < 65536; i++) { acc += hist[i]; if (acc >= cnt/2) { med = i; break; } }
        rsig[r] = med / 0.6745 / sqrt(6.0);
    }
    // For each read, compute log sigma per dwell (L>=8), then autocorr at lags 1..16 over consecutive dwells (only pairs where both L>=8)
    double num[17]={0}, den=0; size_t cnt[17]={0};
    double mean_all=0, sq_all=0; size_t nall=0;
    // also: correlation of log sigma with sample position within read (time trend)
    double t_num=0, t_den=0, t_mean=0, t_sq=0; size_t tn=0;
    static Dwell dw[200000];
    for (uint64_t r = 0; r < n_reads; r++) {
        int16_t *s = sigs[r]; uint32_t n = lens[r];
        size_t nd = segment_read(s, n, rsig[r], 2.0, 2, dw, 200000);
        double *ls = malloc(sizeof(double) * nd); int *ok = malloc(sizeof(int) * nd);
        for (size_t d = 0; d < nd; d++) {
            uint32_t st = dw[d].start, L = dw[d].len;
            ok[d] = 0; ls[d] = 0;
            if (L >= 8) {
                double sx=0, sy=0, sxx=0, sxy=0;
                for (uint32_t j = 0; j < L; j++) { double y = s[st+j]; sx += j; sy += y; sxx += (double)j*j; sxy += j*y; }
                double den2 = L*sxx - sx*sx;
                double slope = den2 > 0 ? (L*sxy - sx*sy)/den2 : 0;
                double intercept = (sy - slope*sx)/L;
                double ss = 0; for (uint32_t j = 0; j < L; j++) { double e = s[st+j] - (intercept + slope*j); ss += e*e; }
                double sig = sqrt(ss/(L-2));
                if (sig > 1) { ls[d] = log2(sig); ok[d] = 1; mean_all += ls[d]; sq_all += ls[d]*ls[d]; nall++; }
            }
        }
        // autocorr: for lag k, pairs (d, d+k) both ok
        for (int lag = 1; lag <= 16; lag++) {
            for (size_t d = 0; d + lag < nd; d++) if (ok[d] && ok[d+lag]) {
                num[lag] += (ls[d]-3.5)*(ls[d+lag]-3.5); cnt[lag]++;
            }
        }
        // time trend: correlation with dwell index
        for (size_t d = 0; d < nd; d++) if (ok[d]) { double t = (double)d / nd; t_num += (t-0.5)*(ls[d]-3.5); t_mean += t; t_sq += t*t; tn++; }
        free(ls); free(ok);
    }
    double var = sq_all/nall - (mean_all/nall)*(mean_all/nall);
    printf("log2 sigma: mean=%.4f var=%.4f sd=%.4f n=%zu\n", mean_all/nall, var, sqrt(var), nall);
    for (int lag = 1; lag <= 16; lag++) printf("lag %d: corr=%.4f (n=%zu)\n", lag, num[lag]/(cnt[lag]*var), cnt[lag]);
    return 0;
}
