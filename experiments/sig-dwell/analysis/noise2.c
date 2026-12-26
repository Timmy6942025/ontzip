// Within-dwell residual statistics: distribution shape, autocorrelation, conditional entropy.
#include "common.h"

static double read_sigma(const int16_t *s, uint32_t n) {
    static uint32_t hist[1024]; memset(hist, 0, sizeof(hist));
    size_t tot = 0;
    for (uint32_t i = 1; i < n; i++) { int d = (int)s[i] - (int)s[i-1]; if (d < 0) d = -d; if (d < 1023) { hist[d]++; tot++; } }
    size_t acc = 0, target = tot / 2; int med = 0;
    for (int i = 0; i < 1023; i++) { acc += hist[i]; if (acc >= target) { med = i; break; } }
    double sig = med / 0.6745 / sqrt(2.0); if (sig < 3.0) sig = 3.0; return sig;
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c = load_corpus(path);
    double *sigmas = malloc(sizeof(double) * c.n_reads);
    for (uint64_t r = 0; r < c.n_reads; r++) sigmas[r] = read_sigma(c.sigs[r], c.lens[r]);
    // Collect residuals from dwells with L >= 32 (linear detrended) and L>=32 constant mean
    size_t cap = c.total;
    int32_t *rlin = malloc(sizeof(int32_t) * cap);
    int32_t *rcon = malloc(sizeof(int32_t) * cap);
    uint32_t *ctx_prev = malloc(sizeof(uint32_t) * cap);
    uint32_t *ctx_sig = malloc(sizeof(uint32_t) * cap);
    uint32_t *ctx_age = malloc(sizeof(uint32_t) * cap);
    size_t n = 0;
    double sum = 0, sum2 = 0, sum4 = 0;
    double ac[5] = {0}, ac0 = 0;
    for (uint64_t r = 0; r < c.n_reads; r++) {
        int16_t *s = c.sigs[r]; uint32_t len = c.lens[r]; double sigma = sigmas[r];
        // simple greedy k=3.0 m=2
        uint32_t start = 0; double sm = s[0]; uint32_t cnt = 1; int out = 0;
        for (uint32_t i = 1; i <= len; i++) {
            int close = (i == len);
            if (!close) {
                double mean = sm / cnt;
                if (fabs((double)s[i] - mean) > 3.0 * sigma) { out++; if (out >= 2) close = 1; } else out = 0;
            }
            if (close) {
                uint32_t end = (i == len) ? len : i - out + 1;
                uint32_t L = end - start;
                if (L >= 32) {
                    // linear fit
                    double sx = 0, sy = 0, sxx = 0, sxy = 0;
                    for (uint32_t j = 0; j < L; j++) { double x = j, y = s[start + j]; sx += x; sy += y; sxx += x*x; sxy += x*y; }
                    double denom = L * sxx - sx * sx;
                    double slope = denom > 0 ? (L * sxy - sx * sy) / denom : 0.0;
                    double inter = (sy - slope * sx) / L;
                    double mean = sy / L;
                    int32_t prev = 0;
                    for (uint32_t j = 0; j < L; j++) {
                        int32_t e = (int32_t)llround(s[start + j] - (inter + slope * j));
                        int32_t ec = (int32_t)llround(s[start + j] - mean);
                        rlin[n] = e; rcon[n] = ec;
                        int ab = prev < 0 ? -prev : prev; ab = ab < 4 ? 0 : ab < 8 ? 1 : ab < 12 ? 2 : ab < 16 ? 3 : ab < 24 ? 4 : ab < 32 ? 5 : ab < 48 ? 6 : 7;
                        ctx_prev[n] = ab;
                        ctx_sig[n] = sigma < 10.5 ? 0 : sigma < 11.5 ? 1 : sigma < 12.5 ? 2 : sigma < 14 ? 3 : 4;
                        ctx_age[n] = j < 4 ? 0 : j < 8 ? 1 : j < 16 ? 2 : j < 32 ? 3 : j < 64 ? 4 : 5;
                        prev = e;
                        double v = e; sum += v; sum2 += v*v; sum4 += v*v*v*v;
                        n++;
                    }
                    // autocorr within dwell (linear residual)
                    for (uint32_t j = 0; j < L; j++) {
                        double v = rlin[n - L + j];
                        ac0 += v*v;
                        for (int lag = 1; lag <= 4; lag++) if (j >= (uint32_t)lag) ac[lag] += v * rlin[n - L + j - lag];
                    }
                }
                if (i == len) break;
                start = end; sm = 0; cnt = 0;
                for (uint32_t j = start; j <= i; j++) { sm += s[j]; cnt++; }
                out = 0; continue;
            }
            sm += s[i]; cnt++;
        }
    }
    double mean = sum / n, var = sum2 / n - mean*mean;
    printf("long dwells (L>=32): n=%zu mean=%.3f std=%.3f kurt=%.3f\n", n, mean, sqrt(var), (sum4/n)/(var*var));
    printf("H0 lin=%.4f H0 const=%.4f\n", entropy_i32(rlin, n), entropy_i32(rcon, n));
    printf("H(lin|prev)=%.4f H(lin|sig)=%.4f H(lin|age)=%.4f\n",
           cond_entropy_i32(rlin, (int32_t*)ctx_prev, n, 8),
           cond_entropy_i32(rlin, (int32_t*)ctx_sig, n, 5),
           cond_entropy_i32(rlin, (int32_t*)ctx_age, n, 6));
    for (int lag = 1; lag <= 4; lag++) printf("autocorr lag%d = %.4f\n", lag, ac[lag]/ac0);
    // histogram of rlin around 0
    static uint32_t hist[65536]; memset(hist, 0, sizeof(hist));
    for (size_t i = 0; i < n; i++) { int32_t x = rlin[i] + 32768; if (x < 0) x = 0; if (x >= 65536) x = 65535; hist[x]++; }
    printf("hist rlin (value: count):\n");
    for (int v = -40; v <= 40; v++) printf("%d:%u ", v, hist[v + 32768]);
    printf("\n");
    // Gaussian entropy at std
    printf("Gaussian H at std %.3f = %.4f bits\n", sqrt(var), 0.5*log2(2*M_PI*M_E*var));
    // conditional on sigma bucket: compute per-bucket std and entropy
    for (int b = 0; b < 5; b++) {
        size_t nb = 0; double s1 = 0, s2 = 0;
        for (size_t i = 0; i < n; i++) if (ctx_sig[i] == (uint32_t)b) { double v = rlin[i]; s1 += v; s2 += v*v; nb++; }
        if (nb) printf("sig bucket %d: n=%zu std=%.3f\n", b, nb, sqrt(s2/nb - (s1/nb)*(s1/nb)));
    }
    return 0;
}
