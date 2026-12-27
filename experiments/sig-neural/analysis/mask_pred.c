// Two-pass step-mask side info experiment: transmit dwell boundaries, reset predictor at mask.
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
    { uint32_t pos = 0; for (size_t d = 0; d < nd; d++) { out[d].start = pos; pos += out[d].len; } }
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
    int reset_mode = argc > 3 ? atoi(argv[3]) : 0; // 0: level=x<<8, prev=0, age=0; 1: level=x<<8, prev=ri, age=0; 2: soft reset w=256
    Corpus c = load_corpus(path);
    size_t cap = c.total;
    uint32_t *ctx = malloc(sizeof(uint32_t) * cap);
    uint8_t *sym = malloc(cap), *eb = malloc(cap);
    size_t pos = 0;
    double mask_bits = 0; size_t n_dwells = 0;
    // dwell length histogram for entropy
    uint32_t lenhist[4096]; memset(lenhist, 0, sizeof(lenhist));
    size_t maxn = 0; for (uint64_t r = 0; r < c.n_reads; r++) if (c.lens[r] > maxn) maxn = c.lens[r];
    ps1 = malloc(sizeof(double) * (maxn + 2)); ps2 = malloc(sizeof(double) * (maxn + 2));
    Dwell *dw = malloc(sizeof(Dwell) * (maxn + 8));
    uint8_t *mask = malloc(maxn + 8);
    double extra_bits = 0;
    for (uint64_t r = 0; r < c.n_reads; r++) {
        const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
        double sig = read_sigma_robust(s, n);
        size_t nd = segment_read(s, n, sig, k, 2, dw, 1);
        memset(mask, 0, n);
        for (size_t d = 1; d < nd; d++) mask[dw[d].start] = 1;
        for (size_t d = 0; d < nd; d++) { uint32_t L = dw[d].len; lenhist[L < 4095 ? L : 4095]++; n_dwells++; }
        ReadSigma rs = read_sigma(s, n);
        SPred p = pred_init(s[0], rs.sq, rs.mean, rs.stdq);
        for (uint32_t i = 1; i < n; i++) {
            int32_t x = s[i];
            int32_t ri = x - pred_round(&p);
            ctx[pos] = ctx_of(&p);
            uint32_t sy = sym_of(ri);
            sym[pos] = (uint8_t)sy;
            eb[pos] = (uint8_t)eb_of(sy);
            extra_bits += eb[pos];
            pos++;
            if (mask[i]) {
                if (reset_mode == 0) { p.level = x << 8; p.prev = 0; p.age = 0; }
                else if (reset_mode == 1) { p.level = x << 8; p.prev = ri; p.age = 0; }
                else { p.level = x << 8; p.prev = ri; p.age = 0; }
            } else {
                pred_update(&p, x, ri);
            }
        }
    }
    size_t N = pos;
    double hlen = 0;
    for (int i = 0; i < 4096; i++) if (lenhist[i]) { double p = (double)lenhist[i] / n_dwells; hlen -= p * log2(p); }
    double mask_bps = hlen * n_dwells / N;
    double hsym = cond_H(ctx, sym, N, 1080);
    double eb_bps = extra_bits / N;
    printf("k=%.2f reset=%d: dwells=%zu mean_len=%.2f H(len)=%.4f bits/dwell mask=%.4f b/s | H(sym|ctx)=%.4f extra=%.4f | TOTAL=%.4f b/s\n",
           k, reset_mode, n_dwells, (double)N / n_dwells, hlen, mask_bps, hsym, eb_bps, mask_bps + hsym + eb_bps);
    return 0;
}
