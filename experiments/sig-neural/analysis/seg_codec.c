// Explicit two-pass segmentation: transmit dwell lengths + levels (+ optional slope), code residuals.
#include "scm_pred.h"

typedef struct { uint32_t len; int32_t level; double mean, slope, intercept, sigma_lin, sigma_const; uint32_t start; } Dwell;

static double read_sigma_robust(const int16_t *s, uint32_t n) {
    uint32_t hist[1024]; memset(hist, 0, sizeof(hist));
    size_t tot = 0;
    for (uint32_t i = 1; i < n; i++) {
        int d = (int)s[i] - (int)s[i-1]; if (d < 0) d = -d;
        if (d < 1023) { hist[d]++; tot++; }
    }
    size_t acc = 0, target = tot / 2; int med = 0;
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
    uint32_t start = 0; double sum = s[0]; uint32_t cnt = 1; int out_cnt = 0;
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
                out_cnt = 0; continue;
            }
        } else out_cnt = 0;
        sum += s[i]; cnt++;
    }
    if (cnt > 0) { out[nd].len = n - start; out[nd].start = start; out[nd].mean = sum / cnt; out[nd].level = (int32_t)llround(out[nd].mean); nd++; }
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
                if (best_shift != 0) { out[d].len = (uint32_t)((int)l1 + best_shift); out[d+1].len = (uint32_t)((int)l2 - best_shift); }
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
            pos += L;
        }
    }
    return nd;
}

static double cond_H(const uint32_t *ctx, const uint8_t *sym, size_t N, uint32_t nctx) {
    uint32_t *cnt = calloc((size_t)nctx * 144, sizeof(uint32_t));
    uint32_t *tot = calloc(nctx, sizeof(uint32_t));
    for (size_t i = 0; i < N; i++) { uint32_t c = ctx[i]; cnt[(size_t)c * 144 + sym[i]]++; tot[c]++; }
    double h = 0;
    for (uint32_t c = 0; c < nctx; c++) if (tot[c]) {
        double hc = 0;
        for (int s = 0; s < 144; s++) if (cnt[(size_t)c * 144 + s]) { double p = (double)cnt[(size_t)c * 144 + s] / tot[c]; hc -= p * log2(p); }
        h += hc * tot[c];
    }
    free(cnt); free(tot);
    return h / N;
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    double k = argc > 2 ? atof(argv[2]) : 2.0;
    int mode = argc > 3 ? atoi(argv[3]) : 0; // 0: const level=round(mean); 1: linear level (intercept+slope*j); 2: const level=round(median)
    int use_sigma_ctx = argc > 4 ? atoi(argv[4]) : 1;
    Corpus c = load_corpus(path);
    size_t cap = c.total;
    uint32_t *ctx = malloc(sizeof(uint32_t) * cap);
    uint8_t *sym = malloc(cap), *eb = malloc(cap);
    size_t pos = 0;
    size_t maxn = 0; for (uint64_t r = 0; r < c.n_reads; r++) if (c.lens[r] > maxn) maxn = c.lens[r];
    ps1 = malloc(sizeof(double) * (maxn + 2)); ps2 = malloc(sizeof(double) * (maxn + 2));
    Dwell *dw = malloc(sizeof(Dwell) * (maxn + 8));
    uint32_t lenhist[8192]; memset(lenhist, 0, sizeof(lenhist));
    int32_t *deltas = malloc(sizeof(int32_t) * 15000000);
    int32_t *slopes = malloc(sizeof(int32_t) * 15000000);
    size_t n_dwells = 0, n_deltas = 0, n_slopes = 0;
    double extra_bits = 0;
    for (uint64_t r = 0; r < c.n_reads; r++) {
        const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
        double sig = read_sigma_robust(s, n);
        size_t nd = segment_read(s, n, sig, k, 2, dw, 1);
        int32_t prev_level = 0;
        for (size_t d = 0; d < nd; d++) {
            uint32_t L = dw[d].len;
            lenhist[L < 8191 ? L : 8191]++; n_dwells++;
            int32_t lv;
            if (mode == 1) lv = (int32_t)llround(dw[d].intercept);
            else lv = dw[d].level;
            if (d > 0) { deltas[n_deltas++] = lv - prev_level; }
            prev_level = lv;
            if (mode == 1) slopes[n_slopes++] = (int32_t)llround(dw[d].slope * 16.0);
            int sb = (int)(dw[d].sigma_lin / 2.0); if (sb > 7) sb = 7; if (sb < 0) sb = 0;
            int lb = (int)((L <= 2) ? 0 : (L <= 4) ? 1 : (L <= 8) ? 2 : (L <= 16) ? 3 : (L <= 32) ? 4 : (L <= 64) ? 5 : 6);
            int vb = (lv - 250) / 100; if (vb < 0) vb = 0; if (vb > 7) vb = 7;
            int32_t prev_r = 0;
            for (uint32_t j = 0; j < L; j++) {
                double pred = (mode == 1) ? (dw[d].intercept + dw[d].slope * j) : (double)lv;
                int32_t ri = (int32_t)llround((double)s[dw[d].start + j] - pred);
                uint32_t sy = sym_of(ri);
                int a = prev_r < 0 ? -prev_r : prev_r;
                int pb = a < 6 ? 0 : a < 12 ? 1 : a < 24 ? 2 : a < 48 ? 3 : 4;
                int ab = j < 1 ? 0 : j < 2 ? 1 : j < 3 ? 2 : j < 4 ? 3 : j < 8 ? 4 : j < 16 ? 5 : j < 32 ? 6 : 7;
                uint32_t cx;
                if (use_sigma_ctx) cx = (((sb * 7 + lb) * 5 + pb) * 8 + ab) * 8 + vb;
                else cx = ((lb * 5 + pb) * 8 + ab) * 8 + vb;
                ctx[pos] = cx; sym[pos] = (uint8_t)sy; eb[pos] = (uint8_t)eb_of(sy);
                extra_bits += eb[pos];
                pos++; prev_r = ri;
            }
        }
    }
    size_t N = pos;
    double hlen = 0;
    for (int i = 0; i < 8192; i++) if (lenhist[i]) { double p = (double)lenhist[i] / n_dwells; hlen -= p * log2(p); }
    // delta entropy
    double hdelta = 0;
    {
        // range -32768..32767
        uint32_t *cnt = calloc(65536, sizeof(uint32_t));
        for (size_t i = 0; i < n_deltas; i++) cnt[(uint16_t)(int16_t)deltas[i]]++;
        for (int i = 0; i < 65536; i++) if (cnt[i]) { double p = (double)cnt[i] / n_deltas; hdelta -= p * log2(p); }
        free(cnt);
    }
    double hslope = 0;
    if (mode == 1) {
        uint32_t *cnt = calloc(65536, sizeof(uint32_t));
        for (size_t i = 0; i < n_slopes; i++) { int v = slopes[i]; if (v < -32768) v = -32768; if (v > 32767) v = 32767; cnt[(uint16_t)(int16_t)v]++; }
        for (int i = 0; i < 65536; i++) if (cnt[i]) { double p = (double)cnt[i] / n_slopes; hslope -= p * log2(p); }
        free(cnt);
    }
    double mask_bps = hlen * n_dwells / N;
    double delta_bps = hdelta * n_deltas / N;
    double slope_bps = hslope * n_slopes / N;
    double hsym = cond_H(ctx, sym, N, use_sigma_ctx ? 8 * 7 * 5 * 8 * 8 : 7 * 5 * 8 * 8);
    double eb_bps = extra_bits / N;
    printf("k=%.2f mode=%d sigctx=%d: dwells=%zu mean_len=%.2f | mask=%.4f delta=%.4f slope=%.4f | H(sym|ctx)=%.4f extra=%.4f | TOTAL=%.4f b/s\n",
           k, mode, use_sigma_ctx, n_dwells, (double)N / n_dwells, mask_bps, delta_bps, slope_bps, hsym, eb_bps, mask_bps + delta_bps + slope_bps + hsym + eb_bps);
    return 0;
}
