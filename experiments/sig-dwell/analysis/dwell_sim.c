// Dwell/edge separation simulation: causal step reset + slow EWMA plateau predictor,
// plus transmitted-mask variant. Measures Hc32 of residuals (zigzag) and mask/delta costs.
#include "common.h"

static int32_t *res, *ctxs;
static size_t gk;

static inline int32_t zigzag(int32_t e) { return e >= 0 ? e * 2 : -e * 2 - 1; }

static double cond_entropy_u32(const uint32_t *v, const uint32_t *ctx, size_t n, int nctx, int maxv) {
    uint32_t *cnt = calloc((size_t)nctx * maxv, sizeof(uint32_t));
    uint32_t *tot = calloc(nctx, sizeof(uint32_t));
    for (size_t i = 0; i < n; i++) {
        int c = ctx[i]; if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        uint32_t x = v[i]; if (x >= (uint32_t)maxv) x = maxv - 1;
        cnt[(size_t)c * maxv + x]++; tot[c]++;
    }
    double h = 0;
    for (int c = 0; c < nctx; c++) if (tot[c]) {
        double hc = 0;
        for (int i = 0; i < maxv; i++) if (cnt[(size_t)c * maxv + i]) { double p = (double)cnt[(size_t)c * maxv + i] / tot[c]; hc -= p * log2(p); }
        h += hc * tot[c];
    }
    free(cnt); free(tot);
    return h / n;
}

static double entropy_u32(const uint32_t *v, size_t n, int maxv) {
    uint32_t *cnt = calloc(maxv, sizeof(uint32_t));
    for (size_t i = 0; i < n; i++) { uint32_t x = v[i]; if (x >= (uint32_t)maxv) x = maxv - 1; cnt[x]++; }
    double h = 0;
    for (int i = 0; i < maxv; i++) if (cnt[i]) { double p = (double)cnt[i] / n; h -= p * log2(p); }
    free(cnt);
    return h;
}

// Causal variant: step if |e| > T (reset level to x<<8), else EWMA level += ((x<<8)-level) >> s.
static void causal_variant(const Corpus *c, int T, int s) {
    gk = 0;
    for (uint64_t r = 0; r < c->n_reads; r++) {
        const int16_t *s_ = c->sigs[r]; uint32_t n = c->lens[r];
        if (n == 0) continue;
        uint32_t hist[256]; memset(hist, 0, sizeof(hist));
        uint32_t lim = n < 512 ? n : 512;
        for (uint32_t i = 1; i < lim; i++) { int d = (int)s_[i] - (int)s_[i-1]; if (d < 0) d = -d; int b = d >> 1; if (b > 255) b = 255; hist[b]++; }
        int med = 0; if (lim >= 2) { uint32_t acc = 0, target = (lim - 1) / 2; for (int k = 0; k < 256; k++) { acc += hist[k]; if (acc > target) { med = k; break; } } }
        int sig4 = (med * 2 + 1) * 1048 * 4 / 1000; if (sig4 < 4) sig4 = 4; if (sig4 > 255) sig4 = 255;
        int32_t level = (int32_t)s_[0] << 8;
        int32_t sig_q = sig4 * 64;
        int32_t prev_r = 0;
        for (uint32_t i = 0; i < n; i++) {
            int32_t x = s_[i];
            int32_t pred = (level + 128) >> 8;
            int32_t e = x - pred;
            int sigi = sig_q >> 8; if (sigi > 63) sigi = 63;
            int a = prev_r < 0 ? -prev_r : prev_r; if (a > 63) a = 63;
            int sb = sigi < 10 ? 0 : sigi < 14 ? 1 : sigi < 21 ? 2 : 3;
            int pb = a < 6 ? 0 : a < 16 ? 1 : a < 40 ? 2 : 3;
            int sgn = prev_r < 0 ? 0 : 1;
            res[gk] = zigzag(e); ctxs[gk] = sb * 8 + pb * 2 + sgn; gk++;
            if ((uint32_t)(e * e) > (uint32_t)T) level = x << 8;
            else level = level + (((x << 8) - level) >> s);
            int ae = e < 0 ? -e : e;
            sig_q = (sig_q * 15 + ae * 320) >> 4;
            prev_r = e;
        }
    }
    double H = cond_entropy_u32((uint32_t*)res, ctxs, gk, 32, 65536);
    double H0 = entropy_u32((uint32_t*)res, gk, 65536);
    printf("CAUSAL T=%d s=%d: H0=%.4f Hc32=%.4f bits/sample\n", T, s, H0, H);
}

// Transmitted-mask variant: encoder uses lookahead confirmation (2 consecutive |e| > T),
// decoder follows mask. Mask entropy + delta entropy + plateau residual entropy (32 ctx).
static void mask_variant(const Corpus *c, int T, int s) {
    size_t ntot = 0, nstep = 0, nplat = 0;
    uint32_t *mask = malloc(sizeof(uint32_t) * c->total);
    uint32_t *mctx = malloc(sizeof(uint32_t) * c->total);
    uint32_t *deltas = malloc(sizeof(uint32_t) * c->total);
    uint32_t *dctx = malloc(sizeof(uint32_t) * c->total);
    uint32_t *pres = malloc(sizeof(uint32_t) * c->total);
    uint32_t *pctx = malloc(sizeof(uint32_t) * c->total);
    size_t mi = 0;
    for (uint64_t r = 0; r < c->n_reads; r++) {
        const int16_t *s_ = c->sigs[r]; uint32_t n = c->lens[r];
        if (n == 0) continue;
        uint32_t hist[256]; memset(hist, 0, sizeof(hist));
        uint32_t lim = n < 512 ? n : 512;
        for (uint32_t i = 1; i < lim; i++) { int d = (int)s_[i] - (int)s_[i-1]; if (d < 0) d = -d; int b = d >> 1; if (b > 255) b = 255; hist[b]++; }
        int med = 0; if (lim >= 2) { uint32_t acc = 0, target = (lim - 1) / 2; for (int k = 0; k < 256; k++) { acc += hist[k]; if (acc > target) { med = k; break; } } }
        int sig4 = (med * 2 + 1) * 1048 * 4 / 1000; if (sig4 < 4) sig4 = 4; if (sig4 > 255) sig4 = 255;
        int32_t level = (int32_t)s_[0] << 8;
        int32_t sig_q = sig4 * 64;
        int32_t prev_r = 0;
        int prev_mask = 0;
        for (uint32_t i = 0; i < n; i++) {
            int32_t x = s_[i];
            int32_t pred = (level + 128) >> 8;
            int32_t e = x - pred;
            int sigi = sig_q >> 8; if (sigi > 63) sigi = 63;
            int sb = sigi < 10 ? 0 : sigi < 14 ? 1 : sigi < 21 ? 2 : 3;
            int is_step = 0;
            if ((uint32_t)(e * e) > (uint32_t)T) {
                if (i + 1 < n) {
                    int32_t e2 = (int32_t)s_[i + 1] - pred;
                    if ((uint32_t)(e2 * e2) > (uint32_t)T) is_step = 1;
                } else is_step = 1;
            }
            mask[mi] = is_step; mctx[mi] = prev_mask * 4 + sb; mi++;
            if (is_step) {
                deltas[nstep] = zigzag(e); dctx[nstep] = sb; nstep++;
                level = x << 8;
                prev_mask = 1;
            } else {
                int a = prev_r < 0 ? -prev_r : prev_r; if (a > 63) a = 63;
                int pb = a < 6 ? 0 : a < 16 ? 1 : a < 40 ? 2 : 3;
                int sgn = prev_r < 0 ? 0 : 1;
                pres[nplat] = zigzag(e); pctx[nplat] = sb * 8 + pb * 2 + sgn; nplat++;
                level = level + (((x << 8) - level) >> s);
                prev_mask = 0;
            }
            int ae = e < 0 ? -e : e;
            sig_q = (sig_q * 15 + ae * 320) >> 4;
            prev_r = e;
            ntot++;
        }
    }
    double Hmask = cond_entropy_u32(mask, mctx, mi, 8, 2);
    double Hmask0 = entropy_u32(mask, mi, 2);
    double Hdelta = cond_entropy_u32(deltas, dctx, nstep, 4, 65536);
    double Hdelta0 = entropy_u32(deltas, nstep, 65536);
    double Hplat = cond_entropy_u32(pres, pctx, nplat, 32, 65536);
    double p = (double)nstep / ntot;
    double total = Hmask + p * Hdelta + (1 - p) * Hplat;
    double total0 = Hmask0 + p * Hdelta0 + (1 - p) * Hplat;
    printf("MASK T=%d s=%d: step_rate=%.5f Hmask=%.4f(0:%.4f) Hdelta=%.3f(0:%.3f) Hplat=%.4f total=%.4f(0:%.4f) bits/sample\n",
           T, s, p, Hmask, Hmask0, Hdelta, Hdelta0, Hplat, total, total0);
    free(mask); free(mctx); free(deltas); free(dctx); free(pres); free(pctx);
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c = load_corpus(path);
    res = malloc(sizeof(int32_t) * c.total); ctxs = malloc(sizeof(int32_t) * c.total);
    printf("corpus samples=%zu\n", c.total);
    int Ts[] = {900, 1377, 2000, 3000, 4500};
    int ss[] = {3, 4, 5, 6};
    for (int ti = 0; ti < 5; ti++) for (int si = 0; si < 4; si++) causal_variant(&c, Ts[ti], ss[si]);
    printf("---\n");
    for (int ti = 0; ti < 4; ti++) for (int si = 0; si < 3; si++) mask_variant(&c, (int[]){900, 1377, 2000, 3000}[ti], (int[]){4, 5, 6}[si]);
    return 0;
}
