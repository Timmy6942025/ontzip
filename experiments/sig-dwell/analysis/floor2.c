// Refined physical floor: empirical noise entropy (no Gaussian assumption), robust step rate/cost,
// and a robust dwell/edge separation test.
#include "common.h"

static double entropy_i32_range(const int32_t *v, size_t n, int lo, int hi) {
    int m = hi - lo + 1;
    uint32_t *cnt = calloc(m, sizeof(uint32_t));
    size_t out = 0;
    for (size_t i = 0; i < n; i++) { int x = v[i]; if (x < lo || x > hi) continue; cnt[x - lo]++; out++; }
    double h = 0;
    for (int i = 0; i < m; i++) if (cnt[i]) { double p = (double)cnt[i] / out; h -= p * log2(p); }
    free(cnt);
    return h;
}

static int cmp_dbl(const void *a, const void *b) { double x = *(const double*)a, y = *(const double*)b; return x < y ? -1 : x > y ? 1 : 0; }

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c = load_corpus(path);
    // ---- 1) Empirical noise entropy on flat windows (range <= 45) ----
    // h[i] = x[i] - 0.5*(x[i-1]+x[i+1]) = x[i] - (x[i-1]+x[i+1])/2; for white noise var(h) = 1.5 sigma^2.
    // Use integer 2*h = 2*x[i] - x[i-1] - x[i+1].
    {
        int32_t *h2 = malloc(sizeof(int32_t) * c.total);
        size_t nh = 0;
        double s2 = 0, s4 = 0, s1 = 0;
        for (uint64_t r = 0; r < c.n_reads; r++) {
            const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
            for (uint32_t i = 0; i + 64 <= n; i += 16) {
                int mn = 32767, mx = -32768;
                for (int k = 0; k < 64; k++) { int v = s[i + k]; if (v < mn) mn = v; if (v > mx) mx = v; }
                if (mx - mn > 45) continue;
                for (int k = 1; k < 63; k++) {
                    int v = 2 * (int)s[i + k] - (int)s[i + k - 1] - (int)s[i + k + 1];
                    h2[nh++] = v;
                    double d = v; s1 += d; s2 += d * d; s4 += d * d * d * d;
                }
            }
        }
        double mean = s1 / nh, var = s2 / nh - mean * mean;
        double kurt = (s4 / nh) / (var * var);
        // empirical entropy of h2 (integer, range -200..200)
        double H2 = entropy_i32_range(h2, nh, -400, 400);
        // h2 = 2*h, so H(h) = H(h2) (bijective scaling by 2? no: h2 takes even/odd values; H(h2) is the entropy of the integer h2)
        // For a continuous variable scaled by 2, differential entropy shifts by log2(2)=1 bit. Empirical discrete entropy of h2
        // vs h: h = h2/2 may be half-integer. The noise entropy per sample for white noise: H(x) = H(h) - 0.5*log2(1.5).
        // H(h2) = H(h) + 1 (scaling by 2). So H_noise = H(h2) - 1 - 0.5*log2(1.5).
        double Hnoise = H2 - 1.0 - 0.5 * log2(1.5);
        printf("NOISE flat windows: n=%zu mean=%.3f var=%.3f sigma=%.3f kurtosis=%.3f\n", nh, mean, var, sqrt(var / 1.5), kurt);
        printf("NOISE empirical H(h2)=%.4f bits -> H_noise=H(h2)-1-0.5log2(1.5)=%.4f bits/sample\n", H2, Hnoise);
        // Gaussian entropy with same sigma:
        double sig = sqrt(var / 1.5);
        printf("NOISE Gaussian entropy at sigma=%.3f: %.4f bits/sample (excess %.4f)\n", sig, 2.0471 + log2(sig), Hnoise - (2.0471 + log2(sig)));
        free(h2);
    }
    // ---- 2) Robust step detection: plateau level = running median of last 8 samples (or EWMA),
    // step when |x[i] - level| > T for 2 consecutive samples; measure step rate, delta entropy, plateau residual entropy.
    for (int ti = 0; ti < 4; ti++) {
        double T = (double[]){45.0, 60.0, 80.0, 100.0}[ti];
        size_t nstep = 0, ntot = 0;
        int32_t *deltas = malloc(sizeof(int32_t) * c.total);
        int32_t *pres = malloc(sizeof(int32_t) * c.total);
        uint32_t *pctx = malloc(sizeof(uint32_t) * c.total);
        size_t np = 0;
        for (uint64_t r = 0; r < c.n_reads; r++) {
            const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
            if (n < 32) continue;
            ntot += n;
            // causal plateau level: mean of samples since last step (capped window 32)
            double level = s[0]; int plen = 1;
            int32_t sig_q = 48 * 64;
            int pending = 0; int32_t pend_x = 0;
            for (uint32_t i = 0; i < n; i++) {
                int32_t x = s[i];
                double dev = fabs(x - level);
                int is_step = 0;
                if (pending) {
                    // confirm step if second sample also deviates
                    if (fabs(x - level) > T) { is_step = 1; pending = 0; }
                    else pending = 0;
                } else if (dev > T && i + 1 < n && fabs(s[i + 1] - level) > T) {
                    is_step = 1;
                }
                if (is_step) {
                    int32_t d = (int32_t)llround(x - level);
                    deltas[nstep++] = d;
                    level = x; plen = 1;
                    pres[np] = 0; pctx[np] = 0; np++;
                } else {
                    int32_t e = (int32_t)llround(x - level);
                    int sigi = sig_q >> 8; if (sigi > 63) sigi = 63;
                    int sb = sigi < 10 ? 0 : sigi < 14 ? 1 : sigi < 21 ? 2 : 3;
                    pres[np] = e; pctx[np] = sb; np++;
                    level = level + (x - level) / (plen + 1); if (plen < 32) plen++;
                }
                int ae = (int)llround(fabs(x - level));
                sig_q = (sig_q * 15 + ae * 320) >> 4;
            }
        }
        // entropy of deltas (zigzag)
        int32_t *dz = malloc(sizeof(int32_t) * nstep);
        for (size_t i = 0; i < nstep; i++) dz[i] = deltas[i] >= 0 ? deltas[i] * 2 : -deltas[i] * 2 - 1;
        double Hd = entropy_i32_range(dz, nstep, 0, 65535);
        // plateau residual entropy with sigma4 context
        double Hp = 0;
        for (int sb = 0; sb < 4; sb++) {
            size_t cnt = 0;
            for (size_t i = 0; i < np; i++) if (pctx[i] == sb) cnt++;
            if (!cnt) continue;
            int32_t *tmp = malloc(sizeof(int32_t) * cnt);
            size_t j = 0;
            for (size_t i = 0; i < np; i++) if (pctx[i] == sb) tmp[j++] = pres[i];
            Hp += entropy_i32_range(tmp, cnt, -400, 400) * (double)cnt / np;
            free(tmp);
        }
        double p = (double)nstep / ntot;
        double Hmask = p > 0 && p < 1 ? -p * log2(p) - (1 - p) * log2(1 - p) : 0;
        printf("STEP T=%.0f: rate=%.5f Hmask=%.4f H(delta)=%.3f H(plateau res|sig4)=%.4f total=%.4f bits/sample\n",
               T, p, Hmask, Hd, Hp, Hmask + p * Hd + (1 - p) * Hp);
        free(deltas); free(pres); free(pctx); free(dz);
    }
    // ---- 3) Step count via codec's own hard-reset events (|e| > 37) ----
    {
        size_t nstep = 0, ntot = 0;
        int32_t *deltas = malloc(sizeof(int32_t) * c.total);
        for (uint64_t r = 0; r < c.n_reads; r++) {
            const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
            if (n == 0) continue;
            ntot += n;
            int32_t level = (int32_t)s[0] << 8;
            for (uint32_t i = 0; i < n; i++) {
                int32_t x = s[i];
                int32_t pred = (level + 128) >> 8;
                int32_t e = x - pred;
                if ((uint32_t)(e * e) > 1377) { deltas[nstep++] = e; level = x << 8; }
                else level = level + ((28248 * e) >> 8);
            }
        }
        int32_t *dz = malloc(sizeof(int32_t) * nstep);
        for (size_t i = 0; i < nstep; i++) dz[i] = deltas[i] >= 0 ? deltas[i] * 2 : -deltas[i] * 2 - 1;
        double Hd = entropy_i32_range(dz, nstep, 0, 65535);
        double p = (double)nstep / ntot;
        double Hmask = -p * log2(p) - (1 - p) * log2(1 - p);
        printf("STEP codec-reset (|e|>37): rate=%.5f Hmask=%.4f H(delta)=%.3f -> mask+delta=%.4f bits/sample\n",
               p, Hmask, Hd, Hmask + p * Hd);
        free(deltas); free(dz);
    }
    return 0;
}
