// Oracle dwell segmentation + residual/step/dwell statistics for signal noise-floor analysis.
#include "common.h"

typedef struct {
    uint32_t len;
    int32_t level;
    double mean, slope, intercept, sigma_lin, sigma_const;
    uint32_t start;
} Dwell;

static double read_sigma(const int16_t *s, uint32_t n) {
    static uint32_t hist[1024];
    memset(hist, 0, sizeof(hist));
    size_t tot = 0;
    for (uint32_t i = 1; i < n; i++) {
        int d = (int)s[i] - (int)s[i-1];
        if (d < 0) d = -d;
        if (d < 1023) { hist[d]++; tot++; }
    }
    size_t acc = 0, target = tot / 2;
    int med = 0;
    for (int i = 0; i < 1023; i++) { acc += hist[i]; if (acc >= target) { med = i; break; } }
    double sig = med / 0.6745 / sqrt(2.0);
    if (sig < 3.0) sig = 3.0;
    return sig;
}

static double *ps1, *ps2;
static inline double sse_range(uint32_t a, uint32_t b) {
    double s = ps1[b] - ps1[a], ss = ps2[b] - ps2[a];
    double n = (double)(b - a);
    return ss - s * s / n;
}

static size_t segment_read(const int16_t *s, uint32_t n, double sigma, double k, int m,
                           Dwell *out, int refine) {
    ps1[0] = 0; ps2[0] = 0;
    for (uint32_t i = 0; i < n; i++) { double x = s[i]; ps1[i+1] = ps1[i] + x; ps2[i+1] = ps2[i] + x*x; }
    size_t nd = 0;
    uint32_t start = 0;
    double sum = s[0]; uint32_t cnt = 1; int out_cnt = 0;
    for (uint32_t i = 1; i < n; i++) {
        double mean = sum / cnt;
        if (fabs((double)s[i] - mean) > k * sigma) {
            out_cnt++;
            if (out_cnt >= m) {
                uint32_t ns = i - out_cnt + 1;
                if (ns > start) {
                    out[nd].len = ns - start; out[nd].start = start;
                    out[nd].mean = sum / cnt; out[nd].level = (int32_t)llround(out[nd].mean);
                    nd++;
                }
                start = ns; sum = 0; cnt = 0;
                for (uint32_t j = ns; j <= i; j++) { sum += s[j]; cnt++; }
                out_cnt = 0;
                continue;
            }
        } else out_cnt = 0;
        sum += s[i]; cnt++;
    }
    if (cnt > 0) {
        out[nd].len = n - start; out[nd].start = start;
        out[nd].mean = sum / cnt; out[nd].level = (int32_t)llround(out[nd].mean);
        nd++;
    }
    if (refine) {
        for (int it = 0; it < 2; it++) {
            uint32_t pos = 0;
            for (size_t d = 0; d + 1 < nd; d++) {
                uint32_t l1 = out[d].len, l2 = out[d+1].len;
                uint32_t b = pos + l1;
                int best_shift = 0; double best_cost = 1e300;
                for (int sh = -6; sh <= 6; sh++) {
                    int nb = (int)b + sh;
                    if (nb <= (int)pos + 1 || nb >= (int)(pos + l1 + l2) - 1) continue;
                    double cost = sse_range(pos, (uint32_t)nb) + sse_range((uint32_t)nb, pos + l1 + l2);
                    if (cost < best_cost) { best_cost = cost; best_shift = sh; }
                }
                if (best_shift != 0) {
                    out[d].len = (uint32_t)((int)l1 + best_shift);
                    out[d+1].len = (uint32_t)((int)l2 - best_shift);
                }
                pos += out[d].len;
            }
        }
    }
    {
        uint32_t pos = 0;
        for (size_t d = 0; d < nd; d++) {
            out[d].start = pos;
            double sm = ps1[pos + out[d].len] - ps1[pos];
            out[d].mean = sm / out[d].len; out[d].level = (int32_t)llround(out[d].mean);
            pos += out[d].len;
        }
    }
    // linear fit + sigma per dwell
    {
        uint32_t pos = 0;
        for (size_t d = 0; d < nd; d++) {
            uint32_t L = out[d].len;
            double sx = 0, sy = 0, sxx = 0, sxy = 0;
            for (uint32_t j = 0; j < L; j++) { double x = j, y = s[pos + j]; sx += x; sy += y; sxx += x*x; sxy += x*y; }
            double denom = L * sxx - sx * sx;
            double slope = denom > 0 ? (L * sxy - sx * sy) / denom : 0.0;
            double inter = (sy - slope * sx) / L;
            out[d].slope = slope; out[d].intercept = inter;
            double ss = 0, sc = 0;
            for (uint32_t j = 0; j < L; j++) {
                double e = s[pos + j] - (inter + slope * j);
                double c = s[pos + j] - out[d].mean;
                ss += e * e; sc += c * c;
            }
            out[d].sigma_lin = sqrt(ss / (L > 2 ? L - 2 : 1));
            out[d].sigma_const = sqrt(sc / (L > 1 ? L - 1 : 1));
            pos += L;
        }
    }
    return nd;
}

static int cmp_dbl(const void *a, const void *b) { double x = *(const double*)a, y = *(const double*)b; return x < y ? -1 : x > y ? 1 : 0; }

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    double k = argc > 2 ? atof(argv[2]) : 2.0;
    Corpus c = load_corpus(path);
    printf("corpus reads=%llu samples=%zu k=%.2f\n", (unsigned long long)c.n_reads, c.total, k); fflush(stdout);
    double *sigmas = malloc(sizeof(double) * c.n_reads);
    for (uint64_t r = 0; r < c.n_reads; r++) sigmas[r] = read_sigma(c.sigs[r], c.lens[r]);
    size_t maxn = 0; for (uint64_t r = 0; r < c.n_reads; r++) if (c.lens[r] > maxn) maxn = c.lens[r];
    ps1 = malloc(sizeof(double) * (maxn + 2)); ps2 = malloc(sizeof(double) * (maxn + 2));
    Dwell *dw = malloc(sizeof(Dwell) * (maxn + 8));
    int16_t *res_lin = malloc(sizeof(int16_t) * (c.total + 16));
    int16_t *res_const = malloc(sizeof(int16_t) * (c.total + 16));
    int32_t *ctx_sig = malloc(sizeof(int32_t) * (c.total + 16));
    int32_t *ctx_len = malloc(sizeof(int32_t) * (c.total + 16));
    int32_t *ctx_lvl = malloc(sizeof(int32_t) * (c.total + 16));
    int32_t *ctx_slp = malloc(sizeof(int32_t) * (c.total + 16));
    int32_t *ctx_age = malloc(sizeof(int32_t) * (c.total + 16));
    int32_t *ctx_read = malloc(sizeof(int32_t) * (c.total + 16));
    int32_t *ctx_rsig = malloc(sizeof(int32_t) * (c.total + 16));
    size_t cap_d = 14000000;
    uint32_t *lens_all = malloc(sizeof(uint32_t) * cap_d);
    int32_t *level_all = malloc(sizeof(int32_t) * cap_d);
    int32_t *slope_q = malloc(sizeof(int32_t) * cap_d);
    double *siglin_all = malloc(sizeof(double) * cap_d);
    uint8_t *dwell_newread = malloc(cap_d);
    size_t nd_tot = 0, npos = 0;
    double s2 = 0, s4 = 0, s1 = 0, s3 = 0;
    double gauss_lin = 0, gauss_const = 0;
    // per-read residual entropy
    double read_H[512]; size_t read_n[512];
    for (uint64_t r = 0; r < c.n_reads; r++) {
        const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
        size_t nd = segment_read(s, n, sigmas[r], k, 2, dw, 1);
        if (getenv("ORACLE_DEBUG")) { fprintf(stderr, "read %llu n=%u nd=%zu nd_tot=%zu npos=%zu\n", (unsigned long long)r, n, nd, nd_tot, npos); fflush(stderr); }
        if (nd_tot + nd > cap_d) { fprintf(stderr, "cap overflow\n"); exit(1); }
        uint32_t pos = 0;
        int32_t prev_level = 0;
        double rsum = 0, rsum2 = 0;
        for (size_t d = 0; d < nd; d++) {
            uint32_t L = dw[d].len;
            int32_t lv = dw[d].level;
            lens_all[nd_tot] = L; level_all[nd_tot] = lv;
            slope_q[nd_tot] = (int32_t)llround(dw[d].slope * 16.0);
            siglin_all[nd_tot] = dw[d].sigma_lin;
            dwell_newread[nd_tot] = (d == 0) ? 1 : 0;
            nd_tot++;
            int sb = (int)(dw[d].sigma_lin / 2.0); if (sb > 7) sb = 7; if (sb < 0) sb = 0;
            int lb = (int)((L <= 2) ? 0 : (L <= 4) ? 1 : (L <= 8) ? 2 : (L <= 16) ? 3 : (L <= 32) ? 4 : (L <= 64) ? 5 : 6);
            int vb = (lv - 250) / 100; if (vb < 0) vb = 0; if (vb > 7) vb = 7;
            int pb = (int)((dw[d].slope + 2.0) * 2.0); if (pb < 0) pb = 0; if (pb > 7) pb = 7;
            int rsb = (int)(sigmas[r] / 2.0); if (rsb < 0) rsb = 0; if (rsb > 7) rsb = 7;
            for (uint32_t j = 0; j < L; j++) {
                double e = s[pos + j] - (dw[d].intercept + dw[d].slope * j);
                double ec = s[pos + j] - dw[d].mean;
                int32_t ri = (int32_t)llround(e);
                int32_t rc = (int32_t)llround(ec);
                if (ri > 32767) ri = 32767; if (ri < -32768) ri = -32768;
                if (rc > 32767) rc = 32767; if (rc < -32768) rc = -32768;
                res_lin[npos] = (int16_t)ri; res_const[npos] = (int16_t)rc;
                ctx_sig[npos] = sb; ctx_len[npos] = lb; ctx_lvl[npos] = vb; ctx_slp[npos] = pb;
                ctx_age[npos] = (int)(j < 16 ? j : 16);
                ctx_read[npos] = (int32_t)r; ctx_rsig[npos] = rsb;
                double ed = e;
                s1 += ed; s2 += ed * ed; s3 += ed * ed * ed; s4 += ed * ed * ed * ed;
                rsum += ed; rsum2 += ed * ed;
                npos++;
            }
            double sl = dw[d].sigma_lin; if (sl < 0.5) sl = 0.5;
            gauss_lin += L * 0.5 * log2(2 * M_PI * M_E * sl * sl);
            double sc = dw[d].sigma_const; if (sc < 0.5) sc = 0.5;
            gauss_const += L * 0.5 * log2(2 * M_PI * M_E * sc * sc);
            prev_level = lv;
            pos += L;
        }
        (void)prev_level;
        read_n[r] = n;
        read_H[r] = 0; // computed below
        (void)rsum; (void)rsum2;
        if (getenv("ORACLE_DEBUG")) { fprintf(stderr, "read %llu done npos=%zu\n", (unsigned long long)r, npos); fflush(stderr); }
    }
    printf("dwells=%zu rate=%.5f mean_len=%.3f\n", nd_tot, (double)nd_tot / c.total, (double)c.total / nd_tot);
    // length histogram / entropy
    {
        uint32_t *lcnt = calloc(200000, sizeof(uint32_t));
        size_t maxl = 0;
        for (size_t d = 0; d < nd_tot; d++) { uint32_t L = lens_all[d]; if (L < 200000) lcnt[L]++; if (L > maxl) maxl = L; }
        double H = 0;
        for (int i = 1; i < 200000; i++) if (lcnt[i]) { double p = (double)lcnt[i] / nd_tot; H -= p * log2(p); }
        printf("H(len)=%.4f bits/dwell = %.4f bits/sample; max_len=%zu\n", H, H * nd_tot / c.total, maxl);
        printf("len percentiles: ");
        size_t acc = 0; int pct[] = {10, 25, 50, 75, 90, 99};
        int pi = 0;
        for (int i = 1; i < 200000 && pi < 6; i++) {
            acc += lcnt[i];
            while (pi < 6 && acc >= (size_t)((double)nd_tot * pct[pi] / 100.0)) { printf("p%d=%d ", pct[pi], i); pi++; }
        }
        printf("\n");
        // hazard rate
        printf("hazard P(L=a|L>=a): ");
        size_t rem = nd_tot;
        for (int a = 1; a <= 30; a++) {
            printf("%d:%.3f ", a, rem ? (double)lcnt[a] / rem : 0.0);
            rem -= lcnt[a];
        }
        printf("\n");
        free(lcnt);
    }
    // residual stats
    double mean = s1 / npos, var = s2 / npos - mean * mean;
    double kurt = (s4 / npos) / (var * var);
    double skew = (s3 / npos) / pow(var, 1.5);
    printf("res_lin: mean=%.4f var=%.4f sigma=%.4f kurt=%.4f skew=%.4f\n", mean, var, sqrt(var), kurt, skew);
    printf("Gaussian entropy: global sigma=%.4f -> %.4f bits/sample; per-dwell sigma_lin avg=%.4f bits/sample; per-dwell sigma_const avg=%.4f\n",
           2.0471 + log2(sqrt(var)), 2.0471 + log2(sqrt(var)), gauss_lin / c.total, gauss_const / c.total);
    // entropy of rounded residuals
    // compute H0 via int16 arrays
    {
        uint32_t *cnt = calloc(65536, sizeof(uint32_t));
        for (size_t i = 0; i < npos; i++) cnt[(uint16_t)(res_lin[i] + 32768)]++;
        double h = 0;
        for (int i = 0; i < 65536; i++) if (cnt[i]) { double p = (double)cnt[i] / npos; h -= p * log2(p); }
        printf("H0(res_lin rounded)=%.4f bits/sample\n", h);
        memset(cnt, 0, 65536 * sizeof(uint32_t));
        for (size_t i = 0; i < npos; i++) cnt[(uint16_t)(res_const[i] + 32768)]++;
        h = 0;
        for (int i = 0; i < 65536; i++) if (cnt[i]) { double p = (double)cnt[i] / npos; h -= p * log2(p); }
        printf("H0(res_const rounded)=%.4f bits/sample\n", h);
        free(cnt);
    }
    // conditional entropies (convert int16 to int32 arrays? use a helper on int16)
    // helper macro: compute cond entropy of int16 residuals given ctx
    #define COND_ENT(name, ctxarr, nctx) do { \
        int m = 801; int lo = -400; \
        uint32_t *cnt = calloc((size_t)(nctx) * m, sizeof(uint32_t)); \
        uint32_t *tot = calloc(nctx, sizeof(uint32_t)); \
        for (size_t i = 0; i < npos; i++) { int cc = (ctxarr)[i]; if (cc < 0) cc = 0; if (cc >= (nctx)) cc = (nctx) - 1; \
            int x = res_lin[i]; if (x < lo || x > lo + m - 1) continue; cnt[(size_t)cc * m + (x - lo)]++; tot[cc]++; } \
        double h = 0; size_t N = 0; \
        for (int cc = 0; cc < (nctx); cc++) { if (!tot[cc]) continue; double hc = 0; \
            for (int i = 0; i < m; i++) if (cnt[(size_t)cc * m + i]) { double p = (double)cnt[(size_t)cc * m + i] / tot[cc]; hc -= p * log2(p); } \
            h += hc * tot[cc]; N += tot[cc]; } \
        printf("%s: H=%.4f bits/sample (n=%zu)\n", name, N ? h / N : 0.0, N); \
        free(cnt); free(tot); } while (0)
    COND_ENT("H(res_lin | sigma_lin bucket 8)", ctx_sig, 8);
    COND_ENT("H(res_lin | len bucket 7)", ctx_len, 7);
    COND_ENT("H(res_lin | level bucket 8)", ctx_lvl, 8);
    COND_ENT("H(res_lin | slope bucket 8)", ctx_slp, 8);
    COND_ENT("H(res_lin | age bucket 17)", ctx_age, 17);
    COND_ENT("H(res_lin | read sigma bucket 8)", ctx_rsig, 8);
    // per-read entropy: compute H0 per read and average weighted
    {
        double Hsum = 0; size_t N = 0;
        uint32_t *cnt = calloc(65536, sizeof(uint32_t));
        size_t pos = 0;
        for (uint64_t r = 0; r < c.n_reads; r++) {
            uint32_t n = c.lens[r];
            memset(cnt, 0, 65536 * sizeof(uint32_t));
            for (uint32_t i = 0; i < n; i++) cnt[(uint16_t)(res_lin[pos + i] + 32768)]++;
            double h = 0;
            for (int i = 0; i < 65536; i++) if (cnt[i]) { double p = (double)cnt[i] / n; h -= p * log2(p); }
            Hsum += h * n; N += n; pos += n;
        }
        printf("H0 per-read (weighted)=%.4f bits/sample\n", Hsum / N);
        free(cnt);
    }
    // autocorrelation of residuals within dwells (linear detrended, no demeaning)
    {
        int maxlag = 16;
        double num[17] = {0}, den = 0;
        size_t cnt = 0;
        size_t pos = 0;
        for (size_t d = 0; d < nd_tot; d++) {
            uint32_t L = lens_all[d];
            if (L >= 8) {
                for (uint32_t j = 0; j < L; j++) { double e = res_lin[pos + j]; den += e * e; }
                for (int lag = 1; lag <= maxlag; lag++) {
                    if (L > (uint32_t)lag) for (uint32_t j = 0; j + lag < L; j++) num[lag] += (double)res_lin[pos + j] * res_lin[pos + j + lag];
                }
                cnt++;
            }
            pos += L;
        }
        printf("autocorr res_lin (dwells L>=8, n=%zu): ", cnt);
        for (int lag = 1; lag <= maxlag; lag++) printf("%d:%.4f ", lag, num[lag] / den);
        printf("\n");
        // L>=32
        memset(num, 0, sizeof(num)); den = 0; cnt = 0; pos = 0;
        for (size_t d = 0; d < nd_tot; d++) {
            uint32_t L = lens_all[d];
            if (L >= 32) {
                for (uint32_t j = 0; j < L; j++) { double e = res_lin[pos + j]; den += e * e; }
                for (int lag = 1; lag <= maxlag; lag++) for (uint32_t j = 0; j + lag < L; j++) num[lag] += (double)res_lin[pos + j] * res_lin[pos + j + lag];
                cnt++;
            }
            pos += L;
        }
        printf("autocorr res_lin (dwells L>=32, n=%zu): ", cnt);
        for (int lag = 1; lag <= maxlag; lag++) printf("%d:%.4f ", lag, num[lag] / den);
        printf("\n");
        // constant-mean residuals with demeaning, L>=32
        memset(num, 0, sizeof(num)); den = 0; cnt = 0; pos = 0;
        for (size_t d = 0; d < nd_tot; d++) {
            uint32_t L = lens_all[d];
            if (L >= 32) {
                double mu = 0; for (uint32_t j = 0; j < L; j++) mu += res_const[pos + j]; mu /= L;
                for (uint32_t j = 0; j < L; j++) { double e = res_const[pos + j] - mu; den += e * e; }
                for (int lag = 1; lag <= maxlag; lag++) for (uint32_t j = 0; j + lag < L; j++) num[lag] += (double)(res_const[pos + j] - mu) * (res_const[pos + j + lag] - mu);
                cnt++;
            }
            pos += L;
        }
        printf("autocorr res_const demeaned (L>=32, n=%zu): ", cnt);
        for (int lag = 1; lag <= maxlag; lag++) printf("%d:%.4f ", lag, num[lag] / den);
        printf("\n");
    }
    // step stats
    {
        size_t nstep = 0;
        int32_t *steps = malloc(sizeof(int32_t) * nd_tot);
        size_t pos = 0;
        for (size_t d = 0; d + 1 < nd_tot; d++) {
            if (!dwell_newread[d+1]) {
                int32_t dl = level_all[d+1] - level_all[d];
                steps[nstep++] = dl;
            }
            pos += lens_all[d];
        }
        (void)pos;
        double sabs = 0, srms = 0; double Hst = 0;
        uint32_t *cnt = calloc(65536, sizeof(uint32_t));
        for (size_t i = 0; i < nstep; i++) { int x = steps[i] + 32768; if (x < 0) x = 0; if (x > 65535) x = 65535; cnt[x]++; sabs += fabs((double)steps[i]); srms += (double)steps[i] * steps[i]; }
        for (int i = 0; i < 65536; i++) if (cnt[i]) { double p = (double)cnt[i] / nstep; Hst -= p * log2(p); }
        printf("steps=%zu rate=%.5f mean|d|=%.2f rms=%.2f H(step)=%.4f bits/step = %.4f bits/sample\n",
               nstep, (double)nstep / c.total, sabs / nstep, sqrt(srms / nstep), Hst, Hst * nstep / c.total);
        // step autocorr
        for (int lag = 1; lag <= 4; lag++) {
            double num = 0, den = 0;
            for (size_t i = 0; i + lag < nstep; i++) { num += (double)steps[i] * steps[i + lag]; den += (double)steps[i] * steps[i]; }
            printf("step autocorr lag %d: %.4f\n", lag, num / den);
        }
        // step mod 8
        uint32_t m8[8] = {0};
        for (size_t i = 0; i < nstep; i++) { int r = steps[i] % 8; if (r < 0) r += 8; m8[r]++; }
        printf("step mod 8: "); for (int i = 0; i < 8; i++) printf("%u ", m8[i]); printf("\n");
        free(cnt); free(steps);
    }
    // level Markov at bin widths 1, 2, 5, 10
    for (int bi = 0; bi < 4; bi++) {
        int bw = (int[]){1, 2, 5, 10}[bi];
        int nb = 1200 / bw + 2;
        uint32_t *cnt = calloc((size_t)nb * nb, sizeof(uint32_t));
        uint32_t *tot = calloc(nb, sizeof(uint32_t));
        uint32_t *cnt1 = calloc(nb, sizeof(uint32_t));
        size_t ntrans = 0;
        for (size_t d = 0; d + 1 < nd_tot; d++) {
            if (dwell_newread[d+1]) continue;
            int a = (level_all[d] - 250) / bw; if (a < 0) a = 0; if (a >= nb) a = nb - 1;
            int b = (level_all[d+1] - 250) / bw; if (b < 0) b = 0; if (b >= nb) b = nb - 1;
            cnt[(size_t)a * nb + b]++; tot[a]++; cnt1[b]++; ntrans++;
        }
        double H0 = 0, Hc = 0;
        for (int i = 0; i < nb; i++) if (cnt1[i]) { double p = (double)cnt1[i] / ntrans; H0 -= p * log2(p); }
        for (int a = 0; a < nb; a++) if (tot[a]) {
            for (int b = 0; b < nb; b++) if (cnt[(size_t)a * nb + b]) { double p = (double)cnt[(size_t)a * nb + b] / tot[a]; Hc -= p * log2(p) * tot[a] / ntrans; }
        }
        printf("level Markov bin=%d: H(level)=%.4f H(level|prev)=%.4f bits/dwell (gain %.4f bits/dwell = %.4f bits/sample)\n",
               bw, H0, Hc, H0 - Hc, (H0 - Hc) * nd_tot / c.total);
        free(cnt); free(tot); free(cnt1);
    }
    // side info: H(len) + H(level delta) + H(slope)
    {
        // slope entropy at 1/16 units/sample
        uint32_t *cnt = calloc(65536, sizeof(uint32_t));
        for (size_t d = 0; d < nd_tot; d++) { int x = slope_q[d] + 32768; if (x < 0) x = 0; if (x > 65535) x = 65535; cnt[x]++; }
        double H = 0;
        for (int i = 0; i < 65536; i++) if (cnt[i]) { double p = (double)cnt[i] / nd_tot; H -= p * log2(p); }
        printf("H(slope q=1/16)=%.4f bits/dwell = %.4f bits/sample\n", H, H * nd_tot / c.total);
        free(cnt);
    }
    // level-dependent noise: correlation of |res_lin| with level, and sigma by level bucket
    {
        double sxy = 0, sx = 0, sy = 0, sxx = 0, syy = 0; size_t N = 0;
        size_t pos = 0;
        double sum_abs[8] = {0}, sum_sq[8] = {0}; size_t cntb[8] = {0};
        for (size_t d = 0; d < nd_tot; d++) {
            uint32_t L = lens_all[d];
            int vb = (level_all[d] - 250) / 100; if (vb < 0) vb = 0; if (vb > 7) vb = 7;
            for (uint32_t j = 0; j < L; j++) {
                double e = fabs((double)res_lin[pos + j]);
                sxy += e * level_all[d]; sx += level_all[d]; sy += e; sxx += (double)level_all[d] * level_all[d]; syy += e * e; N++;
                sum_abs[vb] += e; sum_sq[vb] += e * e; cntb[vb]++;
            }
            pos += L;
        }
        double corr = (N * sxy - sx * sy) / sqrt((N * sxx - sx * sx) * (N * syy - sy * sy));
        printf("corr(|res|, level)=%.4f\n", corr);
        for (int b = 0; b < 8; b++) if (cntb[b]) printf("  level bucket %d (%d..%d): n=%zu mean|res|=%.3f rms=%.3f\n", b, 250 + b * 100, 350 + b * 100, cntb[b], sum_abs[b] / cntb[b], sqrt(sum_sq[b] / cntb[b]));
    }
    // per-read sigma distribution
    {
        double *ss = malloc(sizeof(double) * c.n_reads);
        for (uint64_t r = 0; r < c.n_reads; r++) ss[r] = sigmas[r];
        qsort(ss, c.n_reads, sizeof(double), cmp_dbl);
        double smean = 0; for (uint64_t r = 0; r < c.n_reads; r++) smean += sigmas[r]; smean /= c.n_reads;
        printf("per-read sigma: min=%.2f p10=%.2f p25=%.2f p50=%.2f p75=%.2f p90=%.2f max=%.2f mean=%.2f\n",
               ss[0], ss[c.n_reads/10], ss[c.n_reads/4], ss[c.n_reads/2], ss[3*c.n_reads/4], ss[9*c.n_reads/10], ss[c.n_reads-1], smean);
        // mixture penalty: 0.5*log2(E[sigma^2]) - E[log2 sigma]
        double es2 = 0, elog = 0;
        for (uint64_t r = 0; r < c.n_reads; r++) { es2 += sigmas[r] * sigmas[r]; elog += log2(sigmas[r]); }
        es2 /= c.n_reads; elog /= c.n_reads;
        printf("per-read sigma mixture penalty: 0.5*log2(E[s^2]) - E[log2 s] = %.4f bits/sample\n", 0.5 * log2(es2) - elog);
        free(ss);
    }
    // per-dwell sigma_lin distribution (sample-weighted)
    {
        double *sl = malloc(sizeof(double) * nd_tot);
        for (size_t d = 0; d < nd_tot; d++) sl[d] = siglin_all[d];
        qsort(sl, nd_tot, sizeof(double), cmp_dbl);
        printf("per-dwell sigma_lin: p10=%.2f p25=%.2f p50=%.2f p75=%.2f p90=%.2f\n",
               sl[nd_tot/10], sl[nd_tot/4], sl[nd_tot/2], sl[3*nd_tot/4], sl[9*nd_tot/10]);
        free(sl);
    }
    // chain rule check: H0(R) = H(B) + H(R|B) with wide range
    {
        uint32_t *bcnt = calloc(8, sizeof(uint32_t));
        uint64_t *bsamp = calloc(8, sizeof(uint64_t));
        for (size_t d = 0; d < nd_tot; d++) {
            int sb = (int)(siglin_all[d] / 2.0); if (sb > 7) sb = 7; if (sb < 0) sb = 0;
            bcnt[sb]++; bsamp[sb] += lens_all[d];
        }
        double HB = 0, HBs = 0;
        for (int i = 0; i < 8; i++) if (bcnt[i]) { double p = (double)bcnt[i] / nd_tot; HB -= p * log2(p); }
        for (int i = 0; i < 8; i++) if (bsamp[i]) { double p = (double)bsamp[i] / c.total; HBs -= p * log2(p); }
        printf("H(sigma bucket 8): dwell-weighted=%.4f bits/dwell = %.4f bits/sample; sample-weighted=%.4f bits/sample\n", HB, HB * nd_tot / c.total, HBs);
        free(bcnt); free(bsamp);
        int m = 4001, lo = -2000;
        uint32_t *cnt = calloc((size_t)8 * m, sizeof(uint32_t));
        uint32_t *tot = calloc(8, sizeof(uint32_t));
        size_t out = 0;
        for (size_t i = 0; i < npos; i++) {
            int cc = ctx_sig[i]; if (cc < 0) cc = 0; if (cc >= 8) cc = 7;
            int x = res_lin[i]; if (x < lo || x > lo + m - 1) { out++; continue; }
            cnt[(size_t)cc * m + (x - lo)]++; tot[cc]++;
        }
        double h = 0; size_t N = 0;
        for (int cc = 0; cc < 8; cc++) { if (!tot[cc]) continue; double hc = 0;
            for (int i = 0; i < m; i++) if (cnt[(size_t)cc * m + i]) { double p = (double)cnt[(size_t)cc * m + i] / tot[cc]; hc -= p * log2(p); }
            h += hc * tot[cc]; N += tot[cc]; }
        printf("H(res_lin | sigma bucket 8, wide range)=%.4f bits/sample (n=%zu, outliers=%zu = %.6f%%)\n", h / N, N, out, 100.0 * out / npos);
        free(cnt); free(tot);
        // H0 wide range
        uint32_t *c0 = calloc(m, sizeof(uint32_t));
        size_t out0 = 0;
        for (size_t i = 0; i < npos; i++) { int x = res_lin[i]; if (x < lo || x > lo + m - 1) { out0++; continue; } c0[x - lo]++; }
        double h0 = 0;
        for (int i = 0; i < m; i++) if (c0[i]) { double p = (double)c0[i] / (npos - out0); h0 -= p * log2(p); }
        printf("H0(res_lin wide range)=%.4f bits/sample (outliers=%zu = %.6f%%)\n", h0, out0, 100.0 * out0 / npos);
        free(c0);
    }
    return 0;
}
