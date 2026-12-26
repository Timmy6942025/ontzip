// Signal E: causal NLL with oracle dwell boundaries (perfect step timing).
// Build: clang -O3 -o oracle_causal oracle_causal.c -lm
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
        if (fabs(r) > k * sigma) {
            outn++;
            if (outn >= m) {
                uint32_t ns = i - outn + 1;
                if (nd < cap) out[nd++] = (Dwell){start, ns - start};
                start = ns; sum = 0; cnt = 0;
                for (uint32_t j = ns; j <= i; j++) { sum += s[j]; cnt++; }
                outn = 0;
            }
        } else { outn = 0; sum += s[i]; cnt++; }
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
    size_t total = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        pos += 50; uint32_t ns; memcpy(&ns, buf + pos, 4); pos += 4;
        sigs[r] = (int16_t *)(buf + pos); lens[r] = ns; pos += (size_t)ns * 2; total += ns;
    }
    double *rsig = malloc(sizeof(double) * n_reads);
    for (uint64_t r = 0; r < n_reads; r++) {
        int16_t *s = sigs[r]; uint32_t n = lens[r];
        static uint32_t hist[65536]; memset(hist, 0, sizeof(hist)); uint32_t cnt = 0;
        for (uint32_t i = 2; i < n; i++) { int d = abs((int)s[i] - 2*(int)s[i-1] + (int)s[i-2]); if (d < 65536) { hist[d]++; cnt++; } }
        uint32_t acc = 0, med = 0;
        for (int i = 0; i < 65536; i++) { acc += hist[i]; if (acc >= cnt/2) { med = i; break; } }
        rsig[r] = med / 0.6745 / sqrt(6.0);
    }
    // Oracle causal: within each dwell, constant-mean predictor with variance R*(1+1/k), R = per-read sigma^2
    // First sample of dwell: variance R + qstep.
    double qsteps[] = {1000, 2500, 5000, 10000, 20000};
    for (int qi = 0; qi < 5; qi++) {
        double nll = 0; size_t nsamp = 0;
        for (uint64_t r = 0; r < n_reads; r++) {
            int16_t *s = sigs[r]; uint32_t n = lens[r];
            static Dwell dw[200000];
            size_t nd = segment_read(s, n, rsig[r], 2.0, 2, dw, 200000);
            double R = rsig[r] * rsig[r];
            double prev_level = s[0];
            for (size_t d = 0; d < nd; d++) {
                uint32_t st = dw[d].start, L = dw[d].len;
                double sum = 0;
                for (uint32_t j = 0; j < L; j++) {
                    double x = s[st+j];
                    double var, mu;
                    if (j == 0) { var = R + qsteps[qi]; mu = prev_level; }
                    else { mu = sum / j; var = R * (1.0 + 1.0/j); }
                    double e = x - mu;
                    nll += 0.5 * log2(2.0 * M_PI * var) + 0.5 * e * e / var / log(2.0);
                    sum += x;
                }
                prev_level = sum / L;
                nsamp += L;
            }
        }
        printf("oracle-causal const-mean qstep=%.0f: NLL=%.4f bits/sample\n", qsteps[qi], nll/nsamp);
    }
    // Oracle causal: Kalman local-linear-trend within each dwell (reset at boundary), first sample variance R+qstep.
    struct { double ql, qs, damp, qstep; } kt[] = {
        {4, 0.05, 0.98, 5000}, {1, 0.02, 0.98, 5000}, {0.5, 0.01, 0.98, 5000}, {0.25, 0.005, 0.98, 5000},
        {4, 0.05, 0.98, 10000}, {1, 0.02, 0.98, 10000}, {0.5, 0.01, 0.98, 10000},
        {4, 0.05, 0.98, 2500}, {1, 0.02, 0.98, 2500},
    };
    int nk = sizeof(kt)/sizeof(kt[0]);
    for (int ki = 0; ki < nk; ki++) {
        double nll = 0; size_t nsamp = 0;
        for (uint64_t r = 0; r < n_reads; r++) {
            int16_t *s = sigs[r]; uint32_t n = lens[r];
            static Dwell dw[200000];
            size_t nd = segment_read(s, n, rsig[r], 2.0, 2, dw, 200000);
            double R = rsig[r] * rsig[r];
            double prev_level = s[0];
            for (size_t d = 0; d < nd; d++) {
                uint32_t st = dw[d].start, L = dw[d].len;
                double Lm = s[st], Sm = 0, Pa = R, Pb = 0, Pc = 4.0;
                for (uint32_t j = 0; j < L; j++) {
                    double x = s[st+j];
                    double var, mu;
                    if (j == 0) { var = R + kt[ki].qstep; mu = prev_level; }
                    else {
                        // predict
                        double a = Pa + 2.0*Pb + Pc + kt[ki].ql;
                        double b = kt[ki].damp*(Pb + Pc);
                        double c = kt[ki].damp*kt[ki].damp*Pc + kt[ki].qs;
                        double mL = Lm + Sm, mS = kt[ki].damp*Sm;
                        var = a + R; mu = mL;
                        double e = x - mu;
                        nll += 0.5 * log2(2.0 * M_PI * var) + 0.5 * e * e / var / log(2.0);
                        // update
                        double K = a / var;
                        Lm = mL + K * e; Sm = mS + (b/var)*e;
                        Pa = (1.0-K)*a; Pb = (1.0-K)*b; Pc = c - b*b/var;
                        nsamp++;
                        continue;
                    }
                    double e = x - mu;
                    nll += 0.5 * log2(2.0 * M_PI * var) + 0.5 * e * e / var / log(2.0);
                    nsamp++;
                    // init state at first sample
                    Lm = x; Sm = 0; Pa = R; Pb = 0; Pc = 4.0;
                }
                prev_level = Lm;
            }
        }
        printf("oracle-causal kalman ql=%.2f qs=%.3f d=%.2f qstep=%.0f: NLL=%.4f bits/sample\n",
            kt[ki].ql, kt[ki].qs, kt[ki].damp, kt[ki].qstep, nll/nsamp);
    }
    return 0;
}
