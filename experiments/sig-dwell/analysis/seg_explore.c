// Offline dwell segmentation + entropy accounting for explicit side info vs residuals.
#include "common.h"

typedef struct {
    uint32_t len;
    int32_t level;
    double mean;
    double slope;
    double intercept;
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

// prefix sums for O(1) interval SSE
static double *ps1, *ps2;
static inline double sse_range(uint32_t a, uint32_t b) {
    double s = ps1[b] - ps1[a], ss = ps2[b] - ps2[a];
    double n = (double)(b - a);
    return ss - s * s / n;
}

static size_t segment_read(const int16_t *s, uint32_t n, double sigma, double k, int m, int min_len,
                           double merge_k, Dwell *out, int refine) {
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
                    out[nd].len = ns - start;
                    out[nd].mean = sum / cnt;
                    out[nd].level = (int32_t)llround(out[nd].mean);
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
        out[nd].len = n - start;
        out[nd].mean = sum / cnt;
        out[nd].level = (int32_t)llround(out[nd].mean);
        nd++;
    }
    if (refine) {
        for (int it = 0; it < 2; it++) {
            uint32_t pos = 0;
            for (size_t d = 0; d + 1 < nd; d++) {
                uint32_t l1 = out[d].len, l2 = out[d+1].len;
                uint32_t b = pos + l1;
                int best_shift = 0;
                double best_cost = 1e300;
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
            double sm = ps1[pos + out[d].len] - ps1[pos];
            out[d].mean = sm / out[d].len; out[d].level = (int32_t)llround(out[d].mean);
            pos += out[d].len;
        }
    }
    if (merge_k > 0 || min_len > 0) {
        size_t w = 0;
        for (size_t d = 0; d < nd; d++) {
            if (w > 0) {
                double m1 = out[w-1].mean, m2 = out[d].mean;
                double diff = fabs(m1 - m2);
                double se = sigma * sqrt(1.0 / out[w-1].len + 1.0 / out[d].len);
                if (diff < merge_k * se || out[w-1].len < (uint32_t)min_len || out[d].len < (uint32_t)min_len) {
                    uint32_t nl = out[w-1].len + out[d].len;
                    out[w-1].mean = (out[w-1].mean * out[w-1].len + out[d].mean * out[d].len) / nl;
                    out[w-1].len = nl;
                    out[w-1].level = (int32_t)llround(out[w-1].mean);
                    continue;
                }
            }
            out[w++] = out[d];
        }
        nd = w;
    }
    // linear fit per dwell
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
            pos += L;
        }
    }
    return nd;
}

static double entropy_u32(const uint32_t *v, size_t n, uint32_t maxv) {
    uint32_t *cnt = calloc(maxv, sizeof(uint32_t));
    for (size_t i = 0; i < n; i++) { uint32_t x = v[i]; if (x >= maxv) x = maxv - 1; cnt[x]++; }
    double h = 0;
    for (uint32_t i = 0; i < maxv; i++) if (cnt[i]) { double p = (double)cnt[i] / n; h -= p * log2(p); }
    free(cnt);
    return h;
}
static double cond_entropy_u32(const uint32_t *v, const uint32_t *ctx, size_t n, uint32_t maxv, int nctx) {
    uint32_t *cnt = calloc((size_t)nctx * maxv, sizeof(uint32_t));
    uint32_t *tot = calloc(nctx, sizeof(uint32_t));
    for (size_t i = 0; i < n; i++) {
        int c = ctx[i]; if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        uint32_t x = v[i]; if (x >= maxv) x = maxv - 1;
        cnt[(size_t)c * maxv + x]++; tot[c]++;
    }
    double h = 0;
    for (int c = 0; c < nctx; c++) if (tot[c]) {
        double hc = 0;
        for (uint32_t i = 0; i < maxv; i++) if (cnt[(size_t)c * maxv + i]) { double p = (double)cnt[(size_t)c * maxv + i] / tot[c]; hc -= p * log2(p); }
        h += hc * tot[c];
    }
    free(cnt); free(tot);
    return h / n;
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c = load_corpus(path);
    printf("reads=%llu samples=%zu\n", (unsigned long long)c.n_reads, c.total); fflush(stdout);
    double *sigmas = malloc(sizeof(double) * c.n_reads);
    for (uint64_t r = 0; r < c.n_reads; r++) sigmas[r] = read_sigma(c.sigs[r], c.lens[r]);
    size_t maxn = 0; for (uint64_t r = 0; r < c.n_reads; r++) if (c.lens[r] > maxn) maxn = c.lens[r];
    ps1 = malloc(sizeof(double) * (maxn + 2)); ps2 = malloc(sizeof(double) * (maxn + 2));
    Dwell *dw = malloc(sizeof(Dwell) * (maxn / 2 + 8));
    int32_t *res = malloc(sizeof(int32_t) * (c.total + 16));
    int32_t *res_lin = malloc(sizeof(int32_t) * (c.total + 16));
    uint32_t *ctx_len = malloc(sizeof(uint32_t) * (c.total + 16));
    uint32_t *ctx_sig = malloc(sizeof(uint32_t) * (c.total + 16));
    uint32_t *ctx_prev = malloc(sizeof(uint32_t) * (c.total + 16));
    uint32_t *ctx_age = malloc(sizeof(uint32_t) * (c.total + 16));
    uint32_t *ctx_comb = malloc(sizeof(uint32_t) * (c.total + 16));
    size_t cap_d = 12000000;
    uint32_t *lens_all = malloc(sizeof(uint32_t) * cap_d);
    int32_t *dlevel = malloc(sizeof(int32_t) * cap_d);
    int32_t *level_all = malloc(sizeof(int32_t) * cap_d);
    int32_t *slope_q = malloc(sizeof(int32_t) * cap_d);
    struct { double k; int m; int min_len; double merge_k; int refine; } cfgs[] = {
        {2.0, 2, 0, 0, 0}, {2.0, 2, 0, 0, 1}, {2.5, 2, 0, 0, 1}, {3.0, 2, 0, 0, 1}, {3.5, 2, 0, 0, 1}, {4.0, 2, 0, 0, 1},
        {3.0, 2, 4, 0, 1}, {3.0, 2, 8, 0, 1}, {3.0, 2, 16, 0, 1}, {3.0, 2, 0, 2.0, 1}, {3.0, 2, 0, 3.0, 1}, {3.0, 2, 0, 4.0, 1},
        {2.5, 2, 8, 2.5, 1}, {3.0, 2, 8, 2.5, 1}, {3.5, 2, 8, 2.5, 1}, {4.0, 2, 8, 2.5, 1},
    };
    int ncfg = sizeof(cfgs)/sizeof(cfgs[0]);
    for (int ci = 0; ci < ncfg; ci++) {
        size_t nd_tot = 0, kk = 0;
        for (uint64_t r = 0; r < c.n_reads; r++) {
            int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
            size_t nd = segment_read(s, n, sigmas[r], cfgs[ci].k, cfgs[ci].m, cfgs[ci].min_len, cfgs[ci].merge_k, dw, cfgs[ci].refine);
            if (nd_tot + nd > cap_d) { fprintf(stderr, "cap overflow\n"); exit(1); }
            uint32_t pos = 0;
            int32_t prev_level = 0;
            for (size_t d = 0; d < nd; d++) {
                uint32_t L = dw[d].len;
                int32_t lv = dw[d].level;
                lens_all[nd_tot] = L;
                level_all[nd_tot] = lv;
                dlevel[nd_tot] = lv - prev_level;
                slope_q[nd_tot] = (int32_t)llround(dw[d].slope * 16.0);
                prev_level = lv;
                nd_tot++;
                int lb = L < 2 ? 0 : L < 4 ? 1 : L < 8 ? 2 : L < 16 ? 3 : L < 32 ? 4 : L < 64 ? 5 : L < 128 ? 6 : 7;
                int sb = sigmas[r] < 10.5 ? 0 : sigmas[r] < 11.5 ? 1 : sigmas[r] < 12.5 ? 2 : sigmas[r] < 14 ? 3 : 4;
                int32_t prev_r = 0;
                for (uint32_t j = 0; j < L; j++) {
                    int32_t x = s[pos + j];
                    int32_t e = x - lv;
                    res[kk] = e;
                    res_lin[kk] = (int32_t)llround(x - (dw[d].intercept + dw[d].slope * j));
                    ctx_len[kk] = lb;
                    ctx_sig[kk] = sb;
                    int ab = prev_r < 0 ? -prev_r : prev_r; ab = ab < 4 ? 0 : ab < 8 ? 1 : ab < 12 ? 2 : ab < 16 ? 3 : ab < 24 ? 4 : ab < 32 ? 5 : ab < 48 ? 6 : 7;
                    ctx_prev[kk] = ab;
                    ctx_age[kk] = j < 2 ? 0 : j < 4 ? 1 : j < 8 ? 2 : j < 16 ? 3 : j < 32 ? 4 : j < 64 ? 5 : 6;
                    ctx_comb[kk] = lb * 8 + ab;
                    prev_r = e;
                    kk++;
                }
                pos += L;
            }
        }
        double H_len = entropy_u32(lens_all, nd_tot, 4096);
        uint32_t *lctx = malloc(sizeof(uint32_t) * nd_tot);
        for (size_t i = 0; i < nd_tot; i++) { uint32_t L = i > 0 ? lens_all[i-1] : 0; lctx[i] = L < 4 ? 0 : L < 8 ? 1 : L < 16 ? 2 : L < 32 ? 3 : L < 64 ? 4 : 5; }
        double H_len_c = cond_entropy_u32(lens_all, lctx, nd_tot, 4096, 6);
        free(lctx);
        uint32_t *dl_u = malloc(sizeof(uint32_t) * nd_tot);
        uint32_t *lv_u = malloc(sizeof(uint32_t) * nd_tot);
        for (size_t i = 0; i < nd_tot; i++) {
            int32_t d = dlevel[i]; dl_u[i] = (uint32_t)((d >= 0 ? 2*d : -2*d - 1) & 0xffff);
            lv_u[i] = (uint32_t)(level_all[i] + 32768);
        }
        double H_dl = entropy_u32(dl_u, nd_tot, 65536);
        double H_lv = entropy_u32(lv_u, nd_tot, 65536);
        free(dl_u); free(lv_u);
        double H_res = entropy_i32(res, kk);
        double H_res_lin = entropy_i32(res_lin, kk);
        double H_res_len = cond_entropy_i32(res, (int32_t*)ctx_len, kk, 8);
        double H_res_sig = cond_entropy_i32(res, (int32_t*)ctx_sig, kk, 5);
        double H_res_prev = cond_entropy_i32(res, (int32_t*)ctx_prev, kk, 8);
        double H_res_age = cond_entropy_i32(res, (int32_t*)ctx_age, kk, 7);
        double H_res_comb = cond_entropy_i32(res, (int32_t*)ctx_comb, kk, 64);
        double side = (H_len_c * nd_tot + H_dl * nd_tot) / kk;
        printf("k=%.1f m=%d min=%d merge=%.1f ref=%d | dw=%.4f/s Hlen=%.2f Hlen_c=%.2f Hdl=%.2f Hlv=%.2f | res H0=%.3f Hlin=%.3f Hlen=%.3f Hsig=%.3f Hprev=%.3f Hage=%.3f Hcomb=%.3f | side=%.3f tot=%.3f\n",
               cfgs[ci].k, cfgs[ci].m, cfgs[ci].min_len, cfgs[ci].merge_k, cfgs[ci].refine,
               (double)nd_tot / kk, H_len, H_len_c, H_dl, H_lv, H_res, H_res_lin, H_res_len, H_res_sig, H_res_prev, H_res_age, H_res_comb,
               side, side + H_res_comb);
        fflush(stdout);
    }
    return 0;
}
