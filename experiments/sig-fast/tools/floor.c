// Entropy floor analysis for ONT raw signal (Track D).
// Build: clang -O3 -o experiments/sig-fast/tools/floor experiments/sig-fast/tools/floor.c -lm
// Usage: floor corpora/signal_subset.ontr
#include "ontr.h"
#include <math.h>

#define MAXV 65536
#define NBUCK 8

static double entropy_hist(const uint32_t *cnt, size_t n, int nbins) {
    double h = 0.0;
    for (int i = 0; i < nbins; i++) {
        if (cnt[i]) {
            double p = (double)cnt[i] / (double)n;
            h -= p * log2(p);
        }
    }
    return h;
}

static int cmp_double(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

typedef struct { double s; double l; } SL;

static int cmp_sl(const void *pa, const void *pb) {
    double x = ((const SL *)pa)->s, y = ((const SL *)pb)->s;
    return (x > y) - (x < y);
}

static double pct(const double *sorted, size_t n, double p) {
    if (n == 0) return 0.0;
    double idx = p * (double)(n - 1);
    size_t lo = (size_t)idx;
    size_t hi = lo + 1 < n ? lo + 1 : lo;
    double f = idx - (double)lo;
    return sorted[lo] * (1.0 - f) + sorted[hi] * f;
}

// Per-dwell stats accumulated over all reads.
typedef struct {
    size_t ndwells;
    size_t total_samples;
    double sum_len, sum_len2;
    double *lens;
    double *sigmas;       // detrended std per dwell
    double *sigmas_const; // constant-mean std per dwell
    double *slopes;
    double *levels;
    size_t cap;
    // residual histograms
    uint32_t hist_const[MAXV];
    uint32_t hist_lin[MAXV];
    uint32_t hist_lin_b[NBUCK][MAXV];
    uint32_t tot_b[NBUCK];
    uint32_t hist_len[4096];
    uint32_t hist_step[65536];
    uint32_t hist_slope[4096];
    uint32_t hist_level[65536];
    size_t nsteps;
    double sum_abs_step;
    double sum_step2;
    // moments of standardized detrended residuals
    double sum_z2, sum_z4, sum_z3;
    size_t nz;
    // autocorr within dwells
    double ac1_num, ac1_den, ac2_num, ac2_den;
    size_t nac;
    // theoretical gaussian bits
    double gauss_bits_lin, gauss_bits_const, gauss_bits_global;
    double sum_log_sigma;
    double sum_sigma;
    size_t n_sigma;
    double *sigmas_mad;
    double sum_sigma_mad;
    double *sigmas_long;
    size_t n_long;
} Stats;

static void push_double(double **arr, size_t *n, size_t *cap, double v) {
    if (*n >= *cap) {
        *cap = *cap ? *cap * 2 : 1024;
        *arr = realloc(*arr, *cap * sizeof(double));
    }
    (*arr)[(*n)++] = v;
}

static inline int clamp_i32(int32_t x, int32_t lo, int32_t hi) {
    return x < lo ? lo : (x > hi ? hi : x);
}

// Segment one read into piecewise-linear dwells.
// Greedy step detection (|x - running mean| > k*sigma for m consecutive samples),
// then boundary refinement by local SSE search, then merge pass by BIC-like penalty.
// Returns number of segments; fills seg_start/seg_end arrays (caller provides capacity).
static size_t segment_read(const int16_t *s, uint32_t n, double sigma, double k, int m, double merge_mult,
                           int32_t *seg_start, int32_t *seg_end, size_t cap) {
    size_t ns = 0;
    // Pass 1: greedy scan with running mean of current segment.
    int32_t start = 0;
    double sum = s[0];
    int64_t cnt = 1;
    int out = 0;
    for (uint32_t i = 1; i < n; i++) {
        double mean = sum / (double)cnt;
        double r = (double)s[i] - mean;
        if (fabs(r) > k * sigma) {
            out++;
            if (out >= m) {
                int32_t new_start = (int32_t)i - out + 1;
                if (new_start > start && ns < cap) {
                    seg_start[ns] = start;
                    seg_end[ns] = new_start;
                    ns++;
                }
                start = new_start;
                sum = 0;
                cnt = 0;
                for (int32_t j = new_start; j <= (int32_t)i; j++) {
                    sum += s[j];
                    cnt++;
                }
                out = 0;
            }
        } else {
            out = 0;
            sum += s[i];
            cnt++;
        }
    }
    if (n > (uint32_t)start && ns < cap) {
        seg_start[ns] = start;
        seg_end[ns] = (int32_t)n;
        ns++;
    }
    if (ns == 0) {
        seg_start[0] = 0;
        seg_end[0] = (int32_t)n;
        ns = 1;
    }
    // Pass 2: refine each interior boundary by searching +-4 samples to minimize SSE (const model).
    for (int iter = 0; iter < 2; iter++) {
        for (size_t d = 0; d + 1 < ns; d++) {
            int32_t a = seg_start[d], b = seg_end[d];
            int32_t c = seg_end[d + 1];
            if (b - a < 4 || c - b < 4) continue;
            int32_t best = b;
            double best_cost = 1e300;
            int32_t lo = b - 4 < a + 2 ? a + 2 : b - 4;
            int32_t hi = b + 4 > c - 2 ? c - 2 : b + 4;
            for (int32_t cand = lo; cand <= hi; cand++) {
                double s1 = 0, s2 = 0;
                for (int32_t j = a; j < cand; j++) s1 += s[j];
                for (int32_t j = cand; j < c; j++) s2 += s[j];
                double m1 = s1 / (double)(cand - a), m2 = s2 / (double)(c - cand);
                double cost = 0;
                for (int32_t j = a; j < cand; j++) { double e = s[j] - m1; cost += e * e; }
                for (int32_t j = cand; j < c; j++) { double e = s[j] - m2; cost += e * e; }
                if (cost < best_cost) { best_cost = cost; best = cand; }
            }
            seg_end[d] = best;
            seg_start[d + 1] = best;
        }
    }
    // Pass 3: merge adjacent segments when the merged constant/linear fit is not much worse.
    // Use a simple penalty: merging is rejected if the step between means is > 1.5*sigma and
    // both segments are long enough; otherwise merge if SSE increase < 2*log(n)*sigma^2.
    int merged = merge_mult > 0.0 ? 1 : 0;
    while (merged && ns > 1) {
        merged = 0;
        size_t out_i = 0;
        for (size_t d = 0; d < ns; d++) {
            if (out_i > 0) {
                int32_t a = seg_start[out_i - 1], b = seg_end[out_i - 1], c = seg_end[d];
                double s1 = 0, s2 = 0;
                for (int32_t j = a; j < b; j++) s1 += s[j];
                for (int32_t j = b; j < c; j++) s2 += s[j];
                double m1 = s1 / (double)(b - a), m2 = s2 / (double)(c - b);
                double sm = (s1 + s2) / (double)(c - a);
                double sse1 = 0, sse2 = 0, ssem = 0;
                for (int32_t j = a; j < b; j++) { double e = s[j] - m1; sse1 += e * e; }
                for (int32_t j = b; j < c; j++) { double e = s[j] - m2; sse2 += e * e; }
                for (int32_t j = a; j < c; j++) { double e = s[j] - sm; ssem += e * e; }
                double delta = ssem - (sse1 + sse2);
                double penalty = merge_mult * log((double)n) * sigma * sigma;
                if (delta < penalty) {
                    seg_end[out_i - 1] = c;
                    merged = 1;
                    continue;
                }
            }
            seg_start[out_i] = seg_start[d];
            seg_end[out_i] = seg_end[d];
            out_i++;
        }
        ns = out_i;
    }
    return ns;
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "corpora/signal_subset.ontr";
    Ontr o = ontr_load(path);
    printf("reads=%llu samples=%zu raw_bytes=%zu\n", (unsigned long long)o.n_reads, o.total_samples, o.total_samples * 2);

    // Global robust sigma estimate (median |d2| / (0.6745*sqrt(6))).
    double *d2s = malloc(sizeof(double) * o.total_samples);
    size_t nd2 = 0;
    for (uint64_t r = 0; r < o.n_reads; r++) {
        const int16_t *s = o.reads[r].samples;
        uint32_t n = o.reads[r].n;
        for (uint32_t i = 1; i + 1 < n; i++) {
            double d2 = (double)s[i - 1] - 2.0 * (double)s[i] + (double)s[i + 1];
            d2s[nd2++] = fabs(d2);
        }
    }
    qsort(d2s, nd2, sizeof(double), cmp_double);
    double med_d2 = pct(d2s, nd2, 0.5);
    double sigma_global = med_d2 / (0.6745 * sqrt(6.0));
    printf("global robust sigma (median|d2|): %.4f (median|d2|=%.4f)\n", sigma_global, med_d2);
    free(d2s);

    Stats st;
    memset(&st, 0, sizeof(st));
    st.total_samples = o.total_samples;
    size_t cap = 1 << 20;
    st.lens = malloc(sizeof(double) * cap);
    st.sigmas = malloc(sizeof(double) * cap);
    st.sigmas_const = malloc(sizeof(double) * cap);
    st.slopes = malloc(sizeof(double) * cap);
    st.levels = malloc(sizeof(double) * cap);
    st.sigmas_mad = malloc(sizeof(double) * cap);
    st.sigmas_long = malloc(sizeof(double) * cap);
    size_t ncap = cap;

    int32_t *seg_start = malloc(sizeof(int32_t) * (1 << 20));
    int32_t *seg_end = malloc(sizeof(int32_t) * (1 << 20));
    size_t seg_cap = 1 << 20;

    double k = argc > 2 ? atof(argv[2]) : 2.0;
    int m = argc > 3 ? atoi(argv[3]) : 2;
    double merge_mult = argc > 4 ? atof(argv[4]) : 2.0;
    double sigma_seg = sigma_global;

    for (uint64_t r = 0; r < o.n_reads; r++) {
        const int16_t *s = o.reads[r].samples;
        uint32_t n = o.reads[r].n;
        size_t ns = segment_read(s, n, sigma_seg, k, m, merge_mult, seg_start, seg_end, seg_cap);
        for (size_t d = 0; d < ns; d++) {
            int32_t a = seg_start[d], b = seg_end[d];
            int32_t L = b - a;
            if (L <= 0) continue;
            // constant mean
            double sum = 0;
            for (int32_t j = a; j < b; j++) sum += s[j];
            double mean = sum / (double)L;
            double sse_c = 0;
            for (int32_t j = a; j < b; j++) { double e = s[j] - mean; sse_c += e * e; }
            // linear fit
            double sx = 0, sy = 0, sxx = 0, sxy = 0;
            for (int32_t j = 0; j < L; j++) {
                double x = (double)j;
                double y = (double)s[a + j];
                sx += x; sy += y; sxx += x * x; sxy += x * y;
            }
            double denom = (double)L * sxx - sx * sx;
            double slope = 0.0, intercept = mean;
            if (L >= 3 && denom > 0) {
                slope = ((double)L * sxy - sx * sy) / denom;
                intercept = (sy - slope * sx) / (double)L;
            }
            double sse_l = 0;
            for (int32_t j = 0; j < L; j++) {
                double pred = intercept + slope * (double)j;
                double e = (double)s[a + j] - pred;
                sse_l += e * e;
            }
            double sig_c = L > 1 ? sqrt(sse_c / (double)L) : 0.0;
            double sig_l = L > 2 ? sqrt(sse_l / (double)(L - 2)) : sig_c;
            double mad_sum = 0.0;
            for (int32_t j = 0; j < L; j++) {
                double pred = intercept + slope * (double)j;
                double e = (double)s[a + j] - pred;
                mad_sum += fabs(e);
            }
            double sig_mad = (mad_sum / (double)L) * 1.2533;

            // accumulate
            if (st.ndwells >= ncap) {
                ncap *= 2;
                st.lens = realloc(st.lens, sizeof(double) * ncap);
                st.sigmas = realloc(st.sigmas, sizeof(double) * ncap);
                st.sigmas_const = realloc(st.sigmas_const, sizeof(double) * ncap);
                st.slopes = realloc(st.slopes, sizeof(double) * ncap);
                st.levels = realloc(st.levels, sizeof(double) * ncap);
                st.sigmas_mad = realloc(st.sigmas_mad, sizeof(double) * ncap);
                st.sigmas_long = realloc(st.sigmas_long, sizeof(double) * ncap);
            }
            st.lens[st.ndwells] = (double)L;
            st.sigmas[st.ndwells] = sig_l;
            st.sigmas_const[st.ndwells] = sig_c;
            st.slopes[st.ndwells] = slope;
            st.levels[st.ndwells] = mean;
            st.sigmas_mad[st.ndwells] = sig_mad;
            if (L >= 8) st.sigmas_long[st.n_long++] = sig_l;
            st.ndwells++;
            st.sum_len += (double)L;
            st.sum_len2 += (double)L * (double)L;
            st.sum_log_sigma += log2(sig_l > 0.5 ? sig_l : 0.5);
            st.sum_sigma += sig_l;
            st.sum_sigma_mad += sig_mad;
            st.n_sigma++;
            if (L < 4096) st.hist_len[L]++;
            int32_t lv = clamp_i32((int32_t)llround(mean), -32768, 32767);
            st.hist_level[lv + 32768]++;
            int32_t sl = clamp_i32((int32_t)llround(slope * 16.0), -2048, 2047);
            st.hist_slope[sl + 2048]++;

            // sigma bucket by detrended sigma
            int buck = 0;
            if (sig_l < 6) buck = 0;
            else if (sig_l < 8) buck = 1;
            else if (sig_l < 10) buck = 2;
            else if (sig_l < 12) buck = 3;
            else if (sig_l < 15) buck = 4;
            else if (sig_l < 20) buck = 5;
            else if (sig_l < 30) buck = 6;
            else buck = 7;

            double sse_z = 0;
            for (int32_t j = 0; j < L; j++) {
                double pred = intercept + slope * (double)j;
                double e = (double)s[a + j] - pred;
                int32_t ri = (int32_t)llround(e);
                st.hist_lin[clamp_i32(ri, -32768, 32767) + 32768]++;
                st.hist_lin_b[buck][clamp_i32(ri, -32768, 32767) + 32768]++;
                st.tot_b[buck]++;
                double ec = (double)s[a + j] - mean;
                int32_t rc = (int32_t)llround(ec);
                st.hist_const[clamp_i32(rc, -32768, 32767) + 32768]++;
                if (sig_l > 1.0) {
                    double z = e / sig_l;
                    st.sum_z2 += z * z;
                    st.sum_z3 += z * z * z;
                    st.sum_z4 += z * z * z * z;
                    st.nz++;
                }
                sse_z += e * e;
            }
            // autocorrelation of detrended residuals within dwell (lag 1, 2)
            if (L >= 4) {
                double prev1 = 0, prev2 = 0;
                for (int32_t j = 0; j < L; j++) {
                    double pred = intercept + slope * (double)j;
                    double e = (double)s[a + j] - pred;
                    if (j >= 1) { st.ac1_num += e * prev1; st.ac1_den += e * e; }
                    if (j >= 2) { st.ac2_num += e * prev2; st.ac2_den += e * e; }
                    prev2 = prev1;
                    prev1 = e;
                }
                st.nac += (size_t)L;
            }
            // Gaussian entropy of this dwell: L * 0.5*log2(2*pi*e*sigma^2)
            double sl2 = sig_l > 0.5 ? sig_l : 0.5;
            st.gauss_bits_lin += (double)L * 0.5 * log2(2.0 * M_PI * M_E * sl2 * sl2);
            double sc2 = sig_c > 0.5 ? sig_c : 0.5;
            st.gauss_bits_const += (double)L * 0.5 * log2(2.0 * M_PI * M_E * sc2 * sc2);
        }
        // step sizes between adjacent dwell means
        for (size_t d = 1; d < ns; d++) {
            double jump = st.levels[st.ndwells - ns + d] - st.levels[st.ndwells - ns + d - 1];
            double aj = fabs(jump);
            st.nsteps++;
            st.sum_abs_step += aj;
            st.sum_step2 += jump * jump;
            int32_t ji = clamp_i32((int32_t)llround(aj), 0, 65535);
            st.hist_step[ji]++;
        }
    }

    double N = (double)o.total_samples;
    printf("\n=== Oracle segmentation (k=%.2f, m=%d, sigma=%.3f) ===\n", k, m, sigma_seg);
    printf("dwells=%zu  dwells/sample=%.5f  mean_len=%.3f  median_len=%.1f\n",
           st.ndwells, (double)st.ndwells / N, st.sum_len / (double)st.ndwells, pct(st.lens, st.ndwells, 0.5));
    // sort copies for percentiles
    double *tmp = malloc(sizeof(double) * st.ndwells);
    memcpy(tmp, st.lens, sizeof(double) * st.ndwells);
    qsort(tmp, st.ndwells, sizeof(double), cmp_double);
    printf("dwell len p5=%.0f p10=%.0f p25=%.0f p50=%.0f p75=%.0f p90=%.0f p95=%.0f p99=%.0f max=%.0f\n",
           pct(tmp, st.ndwells, 0.05), pct(tmp, st.ndwells, 0.10), pct(tmp, st.ndwells, 0.25),
           pct(tmp, st.ndwells, 0.50), pct(tmp, st.ndwells, 0.75), pct(tmp, st.ndwells, 0.90),
           pct(tmp, st.ndwells, 0.95), pct(tmp, st.ndwells, 0.99), pct(tmp, st.ndwells, 1.0));
    memcpy(tmp, st.sigmas, sizeof(double) * st.ndwells);
    qsort(tmp, st.ndwells, sizeof(double), cmp_double);
    printf("sigma_lin (per-dwell, unweighted) p5=%.2f p10=%.2f p25=%.2f p50=%.2f p75=%.2f p90=%.2f p95=%.2f mean=%.2f\n",
           pct(tmp, st.ndwells, 0.05), pct(tmp, st.ndwells, 0.10), pct(tmp, st.ndwells, 0.25),
           pct(tmp, st.ndwells, 0.50), pct(tmp, st.ndwells, 0.75), pct(tmp, st.ndwells, 0.90),
           pct(tmp, st.ndwells, 0.95), st.sum_sigma / (double)st.n_sigma);
    memcpy(tmp, st.sigmas_mad, sizeof(double) * st.ndwells);
    qsort(tmp, st.ndwells, sizeof(double), cmp_double);
    printf("sigma_mad (per-dwell, unweighted) p5=%.2f p10=%.2f p25=%.2f p50=%.2f p75=%.2f p90=%.2f p95=%.2f mean=%.2f\n",
           pct(tmp, st.ndwells, 0.05), pct(tmp, st.ndwells, 0.10), pct(tmp, st.ndwells, 0.25),
           pct(tmp, st.ndwells, 0.50), pct(tmp, st.ndwells, 0.75), pct(tmp, st.ndwells, 0.90),
           pct(tmp, st.ndwells, 0.95), st.sum_sigma_mad / (double)st.n_sigma);
    if (st.n_long > 0) {
        qsort(st.sigmas_long, st.n_long, sizeof(double), cmp_double);
        printf("sigma_lin (L>=8, n=%zu) p10=%.2f p25=%.2f p50=%.2f p75=%.2f p90=%.2f\n", st.n_long,
               pct(st.sigmas_long, st.n_long, 0.10), pct(st.sigmas_long, st.n_long, 0.25),
               pct(st.sigmas_long, st.n_long, 0.50), pct(st.sigmas_long, st.n_long, 0.75),
               pct(st.sigmas_long, st.n_long, 0.90));
    }
    // sample-weighted sigma stats: weight by dwell length
    double *w = malloc(sizeof(double) * st.ndwells);
    for (size_t i = 0; i < st.ndwells; i++) w[i] = st.sigmas[i];
    // weighted percentiles by sorting pairs (simple: sort indices by sigma, accumulate len)
    size_t *idx = malloc(sizeof(size_t) * st.ndwells);
    for (size_t i = 0; i < st.ndwells; i++) idx[i] = i;
    // simple qsort on a struct array
    SL *sl = malloc(sizeof(SL) * st.ndwells);
    for (size_t i = 0; i < st.ndwells; i++) { sl[i].s = st.sigmas[i]; sl[i].l = st.lens[i]; }
    qsort(sl, st.ndwells, sizeof(SL), cmp_sl);
    double cum = 0;
    double wp[5] = {0.05, 0.25, 0.50, 0.75, 0.95};
    int wi = 0;
    double wmean = 0;
    for (size_t i = 0; i < st.ndwells; i++) {
        cum += sl[i].l;
        wmean += sl[i].s * sl[i].l;
        while (wi < 5 && cum >= wp[wi] * N) {
            printf("sigma_lin sample-weighted p%.0f=%.2f\n", wp[wi] * 100, sl[i].s);
            wi++;
        }
    }
    printf("sigma_lin sample-weighted mean=%.3f\n", wmean / N);
    free(sl); free(idx); free(w); free(tmp);

    // residual entropy
    double h_const = entropy_hist(st.hist_const, (size_t)N, MAXV);
    double h_lin = entropy_hist(st.hist_lin, (size_t)N, MAXV);
    double h_lin_cond = 0;
    for (int b = 0; b < NBUCK; b++) {
        if (st.tot_b[b]) h_lin_cond += entropy_hist(st.hist_lin_b[b], st.tot_b[b], MAXV) * (double)st.tot_b[b];
    }
    h_lin_cond /= N;
    printf("\n=== Residual entropy (bits/sample) ===\n");
    printf("H0 constant-mean residual: %.4f\n", h_const);
    printf("H0 linear-detrended residual: %.4f\n", h_lin);
    printf("H0 linear-detrended | sigma bucket (8): %.4f\n", h_lin_cond);
    printf("Gaussian entropy with per-dwell sigma_lin: %.4f\n", st.gauss_bits_lin / N);
    printf("Gaussian entropy with per-dwell sigma_const: %.4f\n", st.gauss_bits_const / N);
    printf("Gaussian entropy with global sigma %.3f: %.4f\n", sigma_global, 0.5 * log2(2.0 * M_PI * M_E * sigma_global * sigma_global));

    // residual shape
    double z2 = st.sum_z2 / (double)st.nz;
    double z3 = st.sum_z3 / (double)st.nz;
    double z4 = st.sum_z4 / (double)st.nz;
    printf("\n=== Standardized detrended residual shape ===\n");
    printf("E[z^2]=%.4f E[z^3]=%.4f E[z^4]=%.4f kurtosis=%.4f excess=%.4f\n", z2, z3, z4, z4 / (z2 * z2), z4 / (z2 * z2) - 3.0);
    printf("autocorr lag1=%.4f lag2=%.4f\n", st.ac1_num / st.ac1_den, st.ac2_num / st.ac2_den);

    // fraction of large residuals
    size_t tot = 0, gt2 = 0, gt3 = 0, gt4 = 0, gt6 = 0, gt8 = 0, gt16 = 0, gt32 = 0;
    for (int i = 0; i < MAXV; i++) {
        uint32_t c = st.hist_lin[i];
        if (!c) continue;
        int v = i - 32768;
        int a = v < 0 ? -v : v;
        tot += c;
        if (a > 2 * 10) gt2 += c;
        if (a > 3 * 10) gt3 += c;
        if (a > 4 * 10) gt4 += c;
        if (a > 6 * 10) gt6 += c;
        if (a > 8 * 10) gt8 += c;
        if (a > 16) gt16 += c;
        if (a > 32) gt32 += c;
    }
    printf("residual |r|>20: %.4f  >30: %.4f  >40: %.4f  >60: %.4f  >80: %.4f  >16: %.4f  >32: %.4f\n",
           (double)gt2 / tot, (double)gt3 / tot, (double)gt4 / tot, (double)gt6 / tot,
           (double)gt8 / tot, (double)gt16 / tot, (double)gt32 / tot);

    // side info entropy
    double h_len = entropy_hist(st.hist_len, st.ndwells, 4096);
    double h_level = entropy_hist(st.hist_level, st.ndwells, MAXV);
    double h_slope = entropy_hist(st.hist_slope, st.ndwells, 4096);
    double h_step = entropy_hist(st.hist_step, st.nsteps, MAXV);
    uint32_t *hist_dlevel = calloc(MAXV, sizeof(uint32_t));
    for (size_t d = 1; d < st.ndwells; d++) {
        int32_t dl = (int32_t)llround(st.levels[d] - st.levels[d - 1]);
        hist_dlevel[clamp_i32(dl, -32768, 32767) + 32768]++;
    }
    double h_dlevel = entropy_hist(hist_dlevel, st.ndwells - 1, MAXV);
    free(hist_dlevel);
    double mean_len = st.sum_len / (double)st.ndwells;
    printf("\n=== Side information (per dwell) ===\n");
    printf("H(dwell length)=%.3f bits/dwell -> %.4f bits/sample\n", h_len, h_len / mean_len);
    printf("H(dwell level)=%.3f bits/dwell -> %.4f bits/sample\n", h_level, h_level / mean_len);
    printf("H(delta level)=%.3f bits/dwell -> %.4f bits/sample\n", h_dlevel, h_dlevel / mean_len);
    printf("H(slope*16)=%.3f bits/dwell -> %.4f bits/sample\n", h_slope, h_slope / mean_len);
    printf("H(step |jump|)=%.3f bits/step, steps/sample=%.5f -> %.4f bits/sample\n",
           h_step, (double)st.nsteps / N, h_step * (double)st.nsteps / N);
    printf("mean |step|=%.2f  rms step=%.2f\n", st.sum_abs_step / (double)st.nsteps, sqrt(st.sum_step2 / (double)st.nsteps));
    printf("side info total (len+level+slope): %.4f bits/sample\n", (h_len + h_level + h_slope) / mean_len);
    printf("side info total (len+dlevel+slope): %.4f bits/sample\n", (h_len + h_dlevel + h_slope) / mean_len);
    printf("side info total (len+level+slope+step): %.4f bits/sample\n",
           (h_len + h_level + h_slope) / mean_len + h_step * (double)st.nsteps / N);
    printf("\n=== Totals (bits/sample) ===\n");
    printf("oracle const-mean + side(len+level): %.4f\n", h_const + (h_len + h_level) / mean_len);
    printf("oracle linear + side(len+level+slope): %.4f\n", h_lin + (h_len + h_level + h_slope) / mean_len);
    printf("oracle linear + side(len+level+slope) + sigma-cond residual: %.4f\n",
           h_lin_cond + (h_len + h_level + h_slope) / mean_len);
    printf("Gaussian floor (per-dwell sigma_lin) + side(len+level+slope): %.4f\n",
           st.gauss_bits_lin / N + (h_len + h_level + h_slope) / mean_len);
    printf("Gaussian floor (per-dwell sigma_lin) alone: %.4f\n", st.gauss_bits_lin / N);

    // sigma bucket table
    printf("\n=== Sigma buckets (detrended) ===\n");
    const char *names[NBUCK] = {"<6", "6-8", "8-10", "10-12", "12-15", "15-20", "20-30", ">=30"};
    for (int b = 0; b < NBUCK; b++) {
        if (st.tot_b[b]) {
            double hb = entropy_hist(st.hist_lin_b[b], st.tot_b[b], MAXV);
            printf("bucket %-6s samples=%9u (%.3f) H0=%.4f\n", names[b], st.tot_b[b], (double)st.tot_b[b] / N, hb);
        }
    }

    free(st.lens); free(st.sigmas); free(st.sigmas_const); free(st.slopes); free(st.levels); free(st.sigmas_mad); free(st.sigmas_long);
    free(seg_start); free(seg_end);
    ontr_free(&o);
    return 0;
}
