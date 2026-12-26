// Additional structure analysis: quadratic detrending, standardized kurtosis, long-dwell autocorr,
// step indicator, level distribution, slope stats, comb conditional entropy, per-channel/well.
#include "common.h"

typedef struct {
    uint32_t len;
    int32_t level;
    double mean, slope, intercept, sigma_lin, sigma_const, sigma_quad;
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

static size_t segment_read(const int16_t *s, uint32_t n, double sigma, double k, int m, Dwell *out, int refine) {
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
            // quadratic fit: y = a + b*j + c*j^2 via centered x = j - (L-1)/2
            double mx = (L - 1) * 0.5;
            double S0 = L, S2 = 0, S4 = 0, T0 = 0, T1 = 0, T2 = 0;
            for (uint32_t j = 0; j < L; j++) {
                double x = j - mx, y = s[pos + j];
                double x2 = x * x;
                S2 += x2; S4 += x2 * x2; T0 += y; T1 += x * y; T2 += x2 * y;
            }
            double a = T0 / S0;
            double det = S2 * S4 - S2 * S2; // S2*S4 - (S2)^2? need S2*S4 - S2*S2 for even terms
            // solve [S0 0 S2; 0 S2 0; S2 0 S4] [a b c] = [T0 T1 T2]
            double c2 = 0, a2 = 0, b2 = 0;
            if (L >= 4) {
                c2 = (T2 * S0 - T0 * S2) / (S4 * S0 - S2 * S2);
                a2 = (T0 - S2 * c2) / S0;
                b2 = (S2 > 0) ? T1 / S2 : 0.0;
            } else {
                a2 = out[d].mean; b2 = out[d].slope; c2 = 0;
            }
            (void)det; (void)a;
            double sq = 0;
            for (uint32_t j = 0; j < L; j++) {
                double x = j - mx;
                double e = s[pos + j] - (a2 + b2 * x + c2 * x * x);
                sq += e * e;
            }
            out[d].sigma_quad = sqrt(sq / (L > 3 ? L - 3 : 1));
            pos += L;
        }
    }
    return nd;
}

static int cmp_dbl(const void *a, const void *b) { double x = *(const double*)a, y = *(const double*)b; return x < y ? -1 : x > y ? 1 : 0; }
static int cmp_i32(const void *a, const void *b) { int32_t x = *(const int32_t*)a, y = *(const int32_t*)b; return x < y ? -1 : x > y ? 1 : 0; }

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    double k = argc > 2 ? atof(argv[2]) : 2.0;
    Corpus c = load_corpus(path);
    printf("structure: reads=%llu samples=%zu k=%.2f\n", (unsigned long long)c.n_reads, c.total, k);
    double *sigmas = malloc(sizeof(double) * c.n_reads);
    for (uint64_t r = 0; r < c.n_reads; r++) sigmas[r] = read_sigma(c.sigs[r], c.lens[r]);
    size_t maxn = 0; for (uint64_t r = 0; r < c.n_reads; r++) if (c.lens[r] > maxn) maxn = c.lens[r];
    ps1 = malloc(sizeof(double) * (maxn + 2)); ps2 = malloc(sizeof(double) * (maxn + 2));
    Dwell *dw = malloc(sizeof(Dwell) * (maxn + 8));
    int16_t *res_lin = malloc(sizeof(int16_t) * (c.total + 16));
    int16_t *res_quad = malloc(sizeof(int16_t) * (c.total + 16));
    int16_t *res_cubic = malloc(sizeof(int16_t) * (c.total + 16));
    int32_t *ctx_sig = malloc(sizeof(int32_t) * (c.total + 16));
    int32_t *ctx_predmod4 = malloc(sizeof(int32_t) * (c.total + 16));
    int32_t *ctx_predmod8 = malloc(sizeof(int32_t) * (c.total + 16));
    int32_t *ctx_predmod16 = malloc(sizeof(int32_t) * (c.total + 16));
    int32_t *ctx_predmod4_sig = malloc(sizeof(int32_t) * (c.total + 16));
    int32_t *ctx_read = malloc(sizeof(int32_t) * (c.total + 16));
    size_t cap_d = 14000000;
    uint32_t *lens_all = malloc(sizeof(uint32_t) * cap_d);
    int32_t *level_all = malloc(sizeof(int32_t) * cap_d);
    int32_t *slope_q = malloc(sizeof(int32_t) * cap_d);
    double *siglin_all = malloc(sizeof(double) * cap_d);
    double *sigquad_all = malloc(sizeof(double) * cap_d);
    uint8_t *dwell_newread = malloc(cap_d);
    size_t nd_tot = 0, npos = 0;
    double gauss_quad = 0, gauss_lin = 0, gauss_cubic = 0;
    double z2 = 0, z4 = 0; size_t nz = 0;
    double z2_16 = 0, z4_16 = 0; size_t nz16 = 0;
    double s_quad2 = 0, s_quad4 = 0, s_quad1 = 0;
    // step indicator positions (sample index within read) and inter-step intervals
    size_t nstep = 0;
    int32_t *step_pos = malloc(sizeof(int32_t) * cap_d);
    int32_t *step_delta = malloc(sizeof(int32_t) * cap_d);
    for (uint64_t r = 0; r < c.n_reads; r++) {
        const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
        size_t nd = segment_read(s, n, sigmas[r], k, 2, dw, 1);
        if (nd_tot + nd > cap_d) { fprintf(stderr, "cap overflow\n"); exit(1); }
        uint32_t pos = 0;
        for (size_t d = 0; d < nd; d++) {
            uint32_t L = dw[d].len;
            int32_t lv = dw[d].level;
            lens_all[nd_tot] = L; level_all[nd_tot] = lv;
            slope_q[nd_tot] = (int32_t)llround(dw[d].slope * 16.0);
            siglin_all[nd_tot] = dw[d].sigma_lin;
            sigquad_all[nd_tot] = dw[d].sigma_quad;
            dwell_newread[nd_tot] = (d == 0) ? 1 : 0;
            if (d > 0) { step_pos[nstep] = (int32_t)pos; step_delta[nstep] = lv - dw[d-1].level; nstep++; }
            nd_tot++;
            int sb = (int)(dw[d].sigma_lin / 2.0); if (sb > 7) sb = 7; if (sb < 0) sb = 0;
            double mx = (L - 1) * 0.5;
            double S0 = L, S2 = 0, S4 = 0, T0 = 0, T1 = 0, T2 = 0;
            for (uint32_t j = 0; j < L; j++) {
                double x = j - mx, y = s[pos + j];
                double x2 = x * x;
                S2 += x2; S4 += x2 * x2; T0 += y; T1 += x * y; T2 += x2 * y;
            }
            double c2 = 0, a2 = 0, b2 = 0;
            if (L >= 4) {
                c2 = (T2 * S0 - T0 * S2) / (S4 * S0 - S2 * S2);
                a2 = (T0 - S2 * c2) / S0;
                b2 = (S2 > 0) ? T1 / S2 : 0.0;
            } else {
                a2 = dw[d].mean; b2 = dw[d].slope; c2 = 0;
            }
            double S6 = 0, T3 = 0;
            if (L >= 64) {
                for (uint32_t j = 0; j < L; j++) {
                    double x = j - mx, y = s[pos + j];
                    double x2 = x * x, x3 = x2 * x;
                    S6 += x3 * x3; T3 += x3 * y;
                }
            }
            double ca = 0, cb = 0, cc = 0, cd = 0;
            if (L >= 64) {
                double det_e = S0 * S4 - S2 * S2;
                cc = (T2 * S0 - T0 * S2) / det_e;
                ca = (T0 - S2 * cc) / S0;
                double det_o = S2 * S6 - S4 * S4;
                cd = (T3 * S2 - T1 * S4) / det_o;
                cb = (T1 - S4 * cd) / S2;
            }
            double sq3 = 0;
            for (uint32_t j = 0; j < L; j++) {
                double e = s[pos + j] - (dw[d].intercept + dw[d].slope * j);
                double x = j - mx;
                double eq = s[pos + j] - (a2 + b2 * x + c2 * x * x);
                double ec = (L >= 64) ? (s[pos + j] - (ca + cb * x + cc * x * x + cd * x * x * x)) : e;
                int32_t ri = (int32_t)llround(e);
                int32_t rq = (int32_t)llround(eq);
                int32_t rc3 = (int32_t)llround(ec);
                if (ri > 32767) ri = 32767; if (ri < -32768) ri = -32768;
                if (rq > 32767) rq = 32767; if (rq < -32768) rq = -32768;
                if (rc3 > 32767) rc3 = 32767; if (rc3 < -32768) rc3 = -32768;
                res_lin[npos] = (int16_t)ri; res_quad[npos] = (int16_t)rq; res_cubic[npos] = (int16_t)rc3;
                if (L >= 64) sq3 += ec * ec;
                int32_t pred = (int32_t)llround(dw[d].intercept + dw[d].slope * j);
                int pm4 = pred % 4; if (pm4 < 0) pm4 += 4;
                int pm8 = pred % 8; if (pm8 < 0) pm8 += 8;
                int pm16 = pred % 16; if (pm16 < 0) pm16 += 16;
                ctx_sig[npos] = sb;
                ctx_predmod4[npos] = pm4; ctx_predmod8[npos] = pm8; ctx_predmod16[npos] = pm16;
                ctx_predmod4_sig[npos] = sb * 4 + pm4;
                ctx_read[npos] = (int32_t)r;
                if (dw[d].sigma_lin > 0.5) {
                    double z = e / dw[d].sigma_lin;
                    z2 += z * z; z4 += z * z * z * z; nz++;
                    if (L >= 16) { z2_16 += z * z; z4_16 += z * z * z * z; nz16++; }
                }
                s_quad1 += eq; s_quad2 += eq * eq; s_quad4 += eq * eq * eq * eq;
                npos++;
            }
            double sq = dw[d].sigma_quad; if (sq < 0.5) sq = 0.5;
            gauss_quad += L * 0.5 * log2(2 * M_PI * M_E * sq * sq);
            if (L >= 64) {
                double s3 = sqrt(sq3 / (L > 4 ? L - 4 : 1)); if (s3 < 0.5) s3 = 0.5;
                gauss_cubic += L * 0.5 * log2(2 * M_PI * M_E * s3 * s3);
            }
            double sl = dw[d].sigma_lin; if (sl < 0.5) sl = 0.5;
            gauss_lin += L * 0.5 * log2(2 * M_PI * M_E * sl * sl);
            pos += L;
        }
    }
    printf("dwells=%zu steps=%zu\n", nd_tot, nstep);
    // quadratic residual stats
    {
        double mean = s_quad1 / npos, var = s_quad2 / npos - mean * mean;
        double kurt = (s_quad4 / npos) / (var * var);
        uint32_t *cnt = calloc(65536, sizeof(uint32_t));
        for (size_t i = 0; i < npos; i++) cnt[(uint16_t)(res_quad[i] + 32768)]++;
        double h = 0;
        for (int i = 0; i < 65536; i++) if (cnt[i]) { double p = (double)cnt[i] / npos; h -= p * log2(p); }
        printf("res_quad: sigma=%.4f kurt=%.4f H0=%.4f bits/sample; Gaussian per-dwell sigma_quad avg=%.4f (linear avg=%.4f)\n",
               sqrt(var), kurt, h, gauss_quad / c.total, gauss_lin / c.total);
        free(cnt);
    }
    // standardized kurtosis
    printf("standardized residual z=e/sigma_lin: E[z^2]=%.4f E[z^4]=%.4f kurt=%.4f (n=%zu); L>=16: E[z^2]=%.4f E[z^4]=%.4f kurt=%.4f (n=%zu)\n",
           z2 / nz, z4 / nz, (z4 / nz) / ((z2 / nz) * (z2 / nz)), nz,
           z2_16 / nz16, z4_16 / nz16, (z4_16 / nz16) / ((z2_16 / nz16) * (z2_16 / nz16)), nz16);
    // autocorrelation for long dwells
    for (int li = 0; li < 3; li++) {
        uint32_t minL = (uint32_t[]){32, 64, 128}[li];
        int maxlag = 16;
        double num[17] = {0}, den = 0; size_t cnt = 0, pos = 0;
        for (size_t d = 0; d < nd_tot; d++) {
            uint32_t L = lens_all[d];
            if (L >= minL) {
                for (uint32_t j = 0; j < L; j++) { double e = res_lin[pos + j]; den += e * e; }
                for (int lag = 1; lag <= maxlag; lag++) for (uint32_t j = 0; j + lag < L; j++) num[lag] += (double)res_lin[pos + j] * res_lin[pos + j + lag];
                cnt++;
            }
            pos += L;
        }
        printf("autocorr res_lin (L>=%u, n=%zu): ", minL, cnt);
        for (int lag = 1; lag <= maxlag; lag++) printf("%d:%.4f ", lag, num[lag] / den);
        printf("\n");
    }
    // autocorrelation of quadratic residuals for L>=32
    {
        int maxlag = 16;
        double num[17] = {0}, den = 0; size_t cnt = 0, pos = 0;
        for (size_t d = 0; d < nd_tot; d++) {
            uint32_t L = lens_all[d];
            if (L >= 32) {
                for (uint32_t j = 0; j < L; j++) { double e = res_quad[pos + j]; den += e * e; }
                for (int lag = 1; lag <= maxlag; lag++) for (uint32_t j = 0; j + lag < L; j++) num[lag] += (double)res_quad[pos + j] * res_quad[pos + j + lag];
                cnt++;
            }
            pos += L;
        }
        printf("autocorr res_quad (L>=32, n=%zu): ", cnt);
        for (int lag = 1; lag <= maxlag; lag++) printf("%d:%.4f ", lag, num[lag] / den);
        printf("\n");
    }
    // cubic residual autocorr for L>=64 and L>=128
    for (int li = 0; li < 2; li++) {
        uint32_t minL = (uint32_t[]){64, 128}[li];
        int maxlag = 16;
        double num[17] = {0}, den = 0; size_t cnt = 0, pos = 0;
        for (size_t d = 0; d < nd_tot; d++) {
            uint32_t L = lens_all[d];
            if (L >= minL) {
                for (uint32_t j = 0; j < L; j++) { double e = res_cubic[pos + j]; den += e * e; }
                for (int lag = 1; lag <= maxlag; lag++) for (uint32_t j = 0; j + lag < L; j++) num[lag] += (double)res_cubic[pos + j] * res_cubic[pos + j + lag];
                cnt++;
            }
            pos += L;
        }
        printf("autocorr res_cubic (L>=%u, n=%zu): ", minL, cnt);
        for (int lag = 1; lag <= maxlag; lag++) printf("%d:%.4f ", lag, num[lag] / den);
        printf("\n");
    }
    printf("Gaussian per-dwell sigma_cubic avg (L>=64 only, not all samples)=%.4f\n", gauss_cubic / c.total);
    // step indicator pair correlation at lags 1..64 (within reads)
    {
        // build a byte array of step indicator per sample? 69M bytes, fine
        uint8_t *ind = calloc(c.total + 16, 1);
        size_t pos = 0, nsteps = 0;
        for (uint64_t r = 0; r < c.n_reads; r++) {
            uint32_t n = c.lens[r];
            // step_pos are global sample positions? we stored pos within read; need global offset
            pos += n;
        }
        (void)ind; (void)pos; (void)nsteps;
        // simpler: recompute step positions globally from dwell_newread and lens_all
        size_t gpos = 0;
        uint8_t *ind2 = calloc(c.total + 16, 1);
        for (size_t d = 0; d < nd_tot; d++) {
            if (!dwell_newread[d]) { ind2[gpos] = 1; }
            gpos += lens_all[d];
        }
        double p = (double)nstep / c.total;
        printf("step indicator: rate=%.5f; pair corr P(step at t+k | step at t)/P(step): ", p);
        for (int lag = 1; lag <= 32; lag++) {
            size_t both = 0, tot = 0;
            // iterate over step positions? use ind2
            for (size_t i = 0; i + lag < c.total; i++) { if (ind2[i]) { tot++; if (ind2[i + lag]) both++; } }
            printf("%d:%.3f ", lag, tot ? (double)both / tot / p : 0.0);
        }
        printf("\n");
        free(ind); free(ind2);
    }
    // inter-step interval distribution
    {
        // intervals in samples between consecutive steps within a read
        size_t nint = 0;
        uint32_t *ints = malloc(sizeof(uint32_t) * nstep);
        size_t gpos = 0; size_t last = 0; int have = 0;
        for (size_t d = 0; d < nd_tot; d++) {
            if (!dwell_newread[d]) {
                if (have) ints[nint++] = (uint32_t)(gpos - last);
                last = gpos; have = 1;
            } else { have = 0; }
            gpos += lens_all[d];
        }
        uint32_t *cnt = calloc(200000, sizeof(uint32_t));
        for (size_t i = 0; i < nint; i++) { uint32_t v = ints[i]; if (v < 200000) cnt[v]++; }
        double H = 0;
        for (int i = 1; i < 200000; i++) if (cnt[i]) { double pp = (double)cnt[i] / nint; H -= pp * log2(pp); }
        printf("inter-step interval: n=%zu H=%.4f bits/interval = %.4f bits/sample; top: ", nint, H, H * nint / c.total);
        for (int i = 1; i < 30; i++) if (cnt[i]) printf("%d:%u ", i, cnt[i]);
        printf("\n");
        free(ints); free(cnt);
    }
    // level distribution
    {
        int32_t *lv = malloc(sizeof(int32_t) * nd_tot);
        for (size_t d = 0; d < nd_tot; d++) lv[d] = level_all[d];
        qsort(lv, nd_tot, sizeof(int32_t), cmp_i32);
        size_t distinct = 1;
        for (size_t d = 1; d < nd_tot; d++) if (lv[d] != lv[d-1]) distinct++;
        printf("levels: distinct=%zu (of %zu dwells), min=%d max=%d\n", distinct, nd_tot, lv[0], lv[nd_tot-1]);
        // histogram of levels in bins of 1, smoothness KL
        int lo = lv[0], hi = lv[nd_tot-1];
        int nb = hi - lo + 1;
        uint32_t *cnt = calloc(nb, sizeof(uint32_t));
        for (size_t d = 0; d < nd_tot; d++) cnt[lv[d] - lo]++;
        double H = 0;
        for (int i = 0; i < nb; i++) if (cnt[i]) { double pp = (double)cnt[i] / nd_tot; H -= pp * log2(pp); }
        printf("H(level bin=1)=%.4f bits/dwell = %.4f bits/sample\n", H, H * nd_tot / c.total);
        // smooth KL over dense region 400..1000
        int a = 400 - lo, b = 1000 - lo; if (a < 0) a = 0; if (b > nb) b = nb;
        int kk = 32; double kl = 0; double tot = 0;
        for (int i = a; i < b; i++) tot += cnt[i];
        for (int i = a; i < b; i++) {
            if (!cnt[i]) continue;
            double sm = 0; int nsm = 0;
            for (int j = i - kk/2; j <= i + kk/2; j++) if (j >= a && j < b) { sm += cnt[j]; nsm++; }
            sm /= nsm;
            double pp = cnt[i] / tot, qq = sm / tot;
            if (qq > 0) kl += pp * log2(pp / qq);
        }
        printf("level histogram KL from smooth (400..1000, k=32): %.5f bits/dwell = %.5f bits/sample\n", kl, kl * nd_tot / c.total);
        free(cnt); free(lv);
    }
    // slope stats
    {
        double *sl = malloc(sizeof(double) * nd_tot);
        double sum = 0, sum2 = 0;
        for (size_t d = 0; d < nd_tot; d++) { sl[d] = slope_q[d] / 16.0; sum += sl[d]; sum2 += sl[d] * sl[d]; }
        qsort(sl, nd_tot, sizeof(double), cmp_dbl);
        printf("slope (units/sample): mean=%.4f std=%.4f p10=%.3f p25=%.3f p50=%.3f p75=%.3f p90=%.3f\n",
               sum / nd_tot, sqrt(sum2 / nd_tot - (sum / nd_tot) * (sum / nd_tot)),
               sl[nd_tot/10], sl[nd_tot/4], sl[nd_tot/2], sl[3*nd_tot/4], sl[9*nd_tot/10]);
        free(sl);
        for (int qi = 0; qi < 5; qi++) {
            double q = (double[]){16.0, 8.0, 4.0, 2.0, 1.0}[qi];
            uint32_t *cnt = calloc(65536, sizeof(uint32_t));
            for (size_t d = 0; d < nd_tot; d++) { int x = (int)llround(slope_q[d] * q / 16.0) + 32768; if (x < 0) x = 0; if (x > 65535) x = 65535; cnt[x]++; }
            double H = 0;
            for (int i = 0; i < 65536; i++) if (cnt[i]) { double pp = (double)cnt[i] / nd_tot; H -= pp * log2(pp); }
            printf("H(slope q=1/%.0f)=%.4f bits/dwell = %.4f bits/sample\n", q, H, H * nd_tot / c.total);
            free(cnt);
        }
    }
    // comb conditional entropy
    #define COND_ENT2(name, ctxarr, nctx) do { \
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
    COND_ENT2("H(res_lin | pred mod 4)", ctx_predmod4, 4);
    COND_ENT2("H(res_lin | pred mod 8)", ctx_predmod8, 8);
    COND_ENT2("H(res_lin | pred mod 16)", ctx_predmod16, 16);
    COND_ENT2("H(res_lin | sigma bucket 8)", ctx_sig, 8);
    COND_ENT2("H(res_lin | sigma bucket 8 x pred mod 4)", ctx_predmod4_sig, 32);
    // per-channel / per-well stats
    {
        double *ch_sig = calloc(1024, sizeof(double)); int *ch_n = calloc(1024, sizeof(int));
        double *well_sig = calloc(8, sizeof(double)); int *well_n = calloc(8, sizeof(int));
        for (uint64_t r = 0; r < c.n_reads; r++) {
            int ch = c.channels[r]; if (ch < 1024) { ch_sig[ch] += sigmas[r]; ch_n[ch]++; }
            int w = c.wells[r]; if (w < 8) { well_sig[w] += sigmas[r]; well_n[w]++; }
        }
        printf("per-well mean sigma: ");
        for (int w = 0; w < 8; w++) if (well_n[w]) printf("well%d(n=%d)=%.2f ", w, well_n[w], well_sig[w] / well_n[w]);
        printf("\n");
        printf("channels with >1 read: ");
        for (int ch = 0; ch < 1024; ch++) if (ch_n[ch] > 1) printf("ch%d(n=%d,mean=%.2f) ", ch, ch_n[ch], ch_sig[ch] / ch_n[ch]);
        printf("\n");
        // cross-read overlap for channels with 2 reads
        for (uint64_t r1 = 0; r1 < c.n_reads; r1++) {
            for (uint64_t r2 = r1 + 1; r2 < c.n_reads; r2++) {
                if (c.channels[r1] != c.channels[r2]) continue;
                int64_t a1 = c.start_samples[r1], b1 = a1 + c.lens[r1];
                int64_t a2 = c.start_samples[r2], b2 = a2 + c.lens[r2];
                int64_t ov = (b1 < b2 ? b1 : b2) - (a1 > a2 ? a1 : a2);
                printf("  channel %u reads %llu,%llu start %lld,%lld len %u,%u overlap=%lld\n",
                       c.channels[r1], (unsigned long long)r1, (unsigned long long)r2,
                       (long long)a1, (long long)a2, c.lens[r1], c.lens[r2], (long long)ov);
            }
        }
        free(ch_sig); free(ch_n); free(well_sig); free(well_n);
    }
    // H(res | sigma_lin quantized to 0.5 and 1.0)
    {
        for (int qi = 0; qi < 2; qi++) {
            double q = qi == 0 ? 0.5 : 1.0;
            int nb = (int)(40.0 / q) + 2;
            int m = 801, lo = -400;
            uint32_t *cnt = calloc((size_t)nb * m, sizeof(uint32_t));
            uint32_t *tot = calloc(nb, sizeof(uint32_t));
            size_t pos = 0;
            for (size_t d = 0; d < nd_tot; d++) {
                int b = (int)(siglin_all[d] / q); if (b < 0) b = 0; if (b >= nb) b = nb - 1;
                for (uint32_t j = 0; j < lens_all[d]; j++) {
                    int x = res_lin[pos + j]; if (x < lo || x > lo + m - 1) continue;
                    cnt[(size_t)b * m + (x - lo)]++; tot[b]++;
                }
                pos += lens_all[d];
            }
            double h = 0; size_t N = 0;
            for (int b = 0; b < nb; b++) { if (!tot[b]) continue; double hc = 0;
                for (int i = 0; i < m; i++) if (cnt[(size_t)b * m + i]) { double p = (double)cnt[(size_t)b * m + i] / tot[b]; hc -= p * log2(p); }
                h += hc * tot[b]; N += tot[b]; }
            printf("H(res_lin | sigma_lin q=%.1f, %d buckets)=%.4f bits/sample (n=%zu)\n", q, nb, h / N, N);
            free(cnt); free(tot);
        }
    }
    // step sign entropy and conditional entropy
    {
        // build step sign sequence with read boundaries
        int32_t *signs = malloc(sizeof(int32_t) * nstep);
        size_t ns = 0;
        for (size_t d = 0; d + 1 < nd_tot; d++) {
            if (dwell_newread[d+1]) continue;
            int32_t dl = level_all[d+1] - level_all[d];
            signs[ns++] = dl > 0 ? 1 : (dl < 0 ? 0 : 2);
        }
        // H(sign), H(sign | prev), H(sign | prev2)
        uint32_t c0[3] = {0}, c1[3][3] = {{0}}, c2[9][3] = {{0}};
        for (size_t i = 0; i < ns; i++) {
            c0[signs[i]]++;
            if (i >= 1) c1[signs[i-1]][signs[i]]++;
            if (i >= 2) c2[signs[i-2] * 3 + signs[i-1]][signs[i]]++;
        }
        double H0 = 0, H1 = 0, H2 = 0; size_t N1 = 0, N2 = 0;
        for (int i = 0; i < 3; i++) if (c0[i]) { double p = (double)c0[i] / ns; H0 -= p * log2(p); }
        for (int a = 0; a < 3; a++) { uint32_t t = c1[a][0] + c1[a][1] + c1[a][2]; if (!t) continue;
            for (int b = 0; b < 3; b++) if (c1[a][b]) { double p = (double)c1[a][b] / t; H1 -= p * log2(p) * t / ns; } N1 += t; }
        for (int a = 0; a < 9; a++) { uint32_t t = c2[a][0] + c2[a][1] + c2[a][2]; if (!t) continue;
            for (int b = 0; b < 3; b++) if (c2[a][b]) { double p = (double)c2[a][b] / t; H2 -= p * log2(p) * t / ns; } N2 += t; }
        printf("step sign: H(sign)=%.4f H(sign|prev)=%.4f H(sign|prev2)=%.4f bits/step (gain %.4f/%.4f bits/step = %.4f/%.4f bits/sample)\n",
               H0, H1, H2, H0 - H1, H0 - H2, (H0 - H1) * ns / c.total, (H0 - H2) * ns / c.total);
        // sign autocorr
        for (int lag = 1; lag <= 6; lag++) {
            double num = 0, den = 0; size_t cnt = 0;
            for (size_t i = 0; i + lag < ns; i++) {
                double a = signs[i] == 1 ? 1.0 : (signs[i] == 0 ? -1.0 : 0.0);
                double b = signs[i+lag] == 1 ? 1.0 : (signs[i+lag] == 0 ? -1.0 : 0.0);
                num += a * b; den += a * a; cnt++;
            }
            printf("step sign autocorr lag %d: %.4f (n=%zu)\n", lag, num / den, cnt);
        }
        free(signs);
    }
    // level sequence autocorrelation and prev2 Markov
    {
        for (int lag = 1; lag <= 8; lag++) {
            double num = 0, den = 0; size_t cnt = 0;
            for (size_t d = 0; d + lag < nd_tot; d++) {
                // ensure same read: check no newread in d+1..d+lag
                int ok = 1; for (int k = 1; k <= lag; k++) if (dwell_newread[d+k]) { ok = 0; break; }
                if (!ok) continue;
                double a = level_all[d], b = level_all[d+lag];
                num += a * b; den += a * a; cnt++;
            }
            printf("level autocorr lag %d: %.4f (n=%zu)\n", lag, num / den, cnt);
        }
        // H(level | prev, prev2) at bin 5
        int bw = 5, nb = 1200 / bw + 2;
        uint32_t *cnt = calloc((size_t)nb * nb * nb, sizeof(uint32_t));
        uint32_t *tot = calloc((size_t)nb * nb, sizeof(uint32_t));
        size_t ntr = 0;
        for (size_t d = 0; d + 2 < nd_tot; d++) {
            if (dwell_newread[d+1] || dwell_newread[d+2]) continue;
            int a = (level_all[d] - 250) / bw; if (a < 0) a = 0; if (a >= nb) a = nb - 1;
            int b = (level_all[d+1] - 250) / bw; if (b < 0) b = 0; if (b >= nb) b = nb - 1;
            int c = (level_all[d+2] - 250) / bw; if (c < 0) c = 0; if (c >= nb) c = nb - 1;
            cnt[((size_t)a * nb + b) * nb + c]++; tot[(size_t)a * nb + b]++; ntr++;
        }
        double H2 = 0;
        for (size_t ab = 0; ab < (size_t)nb * nb; ab++) if (tot[ab]) {
            for (int c = 0; c < nb; c++) if (cnt[ab * nb + c]) { double p = (double)cnt[ab * nb + c] / tot[ab]; H2 -= p * log2(p) * tot[ab] / ntr; }
        }
        printf("level Markov bin=5: H(level|prev,prev2)=%.4f bits/dwell = %.4f bits/sample (n=%zu)\n", H2, H2 * nd_tot / c.total, ntr);
        free(cnt); free(tot);
    }
    // sigma bucket tradeoff: H(R|B) + H(B)/sample for various bucket counts
    {
        int m = 801, lo = -400;
        double maxsig = 40.0;
        for (int bi = 0; bi < 6; bi++) {
            int nb = (int[]){4, 8, 16, 32, 64, 128}[bi];
            uint32_t *cnt = calloc((size_t)nb * m, sizeof(uint32_t));
            uint32_t *tot = calloc(nb, sizeof(uint32_t));
            uint64_t *bsamp = calloc(nb, sizeof(uint64_t));
            uint32_t *bdw = calloc(nb, sizeof(uint32_t));
            size_t pos = 0;
            for (size_t d = 0; d < nd_tot; d++) {
                double q = siglin_all[d] / maxsig * nb;
                int b = (int)q; if (b < 0) b = 0; if (b >= nb) b = nb - 1;
                bdw[b]++; bsamp[b] += lens_all[d];
                for (uint32_t j = 0; j < lens_all[d]; j++) {
                    int x = res_lin[pos + j]; if (x < lo || x > lo + m - 1) continue;
                    cnt[(size_t)b * m + (x - lo)]++; tot[b]++;
                }
                pos += lens_all[d];
            }
            double h = 0; size_t N = 0;
            for (int b = 0; b < nb; b++) { if (!tot[b]) continue; double hc = 0;
                for (int i = 0; i < m; i++) if (cnt[(size_t)b * m + i]) { double p = (double)cnt[(size_t)b * m + i] / tot[b]; hc -= p * log2(p); }
                h += hc * tot[b]; N += tot[b]; }
            double HB = 0;
            for (int b = 0; b < nb; b++) if (bdw[b]) { double p = (double)bdw[b] / nd_tot; HB -= p * log2(p); }
            printf("sigma buckets=%d: H(R|B)=%.4f + H(B)=%.4f bits/sample = %.4f total\n", nb, h / N, HB * nd_tot / c.total, h / N + HB * nd_tot / c.total);
            free(cnt); free(tot); free(bsamp); free(bdw);
        }
    }
    // held-out cross-entropy: train even reads, test odd reads
    {
        int m = 801, lo = -400;
        uint32_t *tr0 = calloc(m, sizeof(uint32_t)); size_t ntr0 = 0;
        uint32_t *trb = calloc((size_t)8 * m, sizeof(uint32_t)); uint32_t *trbt = calloc(8, sizeof(uint32_t));
        for (size_t i = 0; i < npos; i++) {
            if (ctx_read[i] % 2 != 0) continue;
            int x = res_lin[i]; if (x < lo || x > lo + m - 1) continue;
            tr0[x - lo]++; ntr0++;
            int b = ctx_sig[i]; trb[(size_t)b * m + (x - lo)]++; trbt[b]++;
        }
        double ce0 = 0, ceb = 0; size_t nte = 0;
        for (size_t i = 0; i < npos; i++) {
            if (ctx_read[i] % 2 != 1) continue;
            int x = res_lin[i]; if (x < lo || x > lo + m - 1) continue;
            double p0 = ((double)tr0[x - lo] + 1.0) / (ntr0 + m);
            int b = ctx_sig[i];
            double pb = ((double)trb[(size_t)b * m + (x - lo)] + 1.0) / (trbt[b] + m);
            ce0 -= log2(p0); ceb -= log2(pb); nte++;
        }
        printf("held-out cross-entropy (train even reads, test odd reads, n=%zu): H0=%.4f bits/sample; H|sigma bucket 8=%.4f bits/sample\n", nte, ce0 / nte, ceb / nte);
        free(tr0); free(trb); free(trbt);
    }
    return 0;
}
