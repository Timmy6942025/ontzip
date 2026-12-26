// Phase 2 experiments: physical floor, dwell/edge separation, LPC + bit-plane, per-read MAD.
#include "common.h"

static int32_t *res, *ctxs, *azs, *xs, *es;
static size_t gk;
static int32_t *read_id;
static uint32_t *read_off; // start index per read
static uint32_t *read_len;

static inline int32_t zigzag(int32_t e) { return e >= 0 ? e * 2 : -e * 2 - 1; }

static double entropy_u32(const uint32_t *v, size_t n, int maxv) {
    uint32_t *cnt = calloc(maxv, sizeof(uint32_t));
    for (size_t i = 0; i < n; i++) { uint32_t x = v[i]; if (x >= (uint32_t)maxv) x = maxv - 1; cnt[x]++; }
    double h = 0;
    for (int i = 0; i < maxv; i++) if (cnt[i]) { double p = (double)cnt[i] / n; h -= p * log2(p); }
    free(cnt);
    return h;
}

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

static double binary_entropy(double p) {
    if (p <= 0 || p >= 1) return 0;
    return -p * log2(p) - (1 - p) * log2(1 - p);
}

// Current codec predictor: K=28248, T=1377, EWMA shift 4 mult 1.25, ctx32.
static void run_codec_pred(const Corpus *c) {
    gk = 0;
    for (uint64_t r = 0; r < c->n_reads; r++) {
        const int16_t *s = c->sigs[r]; uint32_t n = c->lens[r];
        if (n == 0) continue;
        read_off[r] = (uint32_t)gk; read_len[r] = n;
        // sigma est: median |diff| over first 512 samples, Q2
        uint32_t hist[256]; memset(hist, 0, sizeof(hist));
        uint32_t lim = n < 512 ? n : 512;
        for (uint32_t i = 1; i < lim; i++) { int d = (int)s[i] - (int)s[i-1]; if (d < 0) d = -d; int b = d >> 1; if (b > 255) b = 255; hist[b]++; }
        int med = 0; if (lim >= 2) { uint32_t acc = 0, target = (lim - 1) / 2; for (int k = 0; k < 256; k++) { acc += hist[k]; if (acc > target) { med = k; break; } } }
        int sig4 = (med * 2 + 1) * 1048 * 4 / 1000; if (sig4 < 4) sig4 = 4; if (sig4 > 255) sig4 = 255;
        int32_t level = (int32_t)s[0] << 8;
        int32_t sig_q = sig4 * 64;
        int32_t prev_r = 0;
        for (uint32_t i = 0; i < n; i++) {
            int32_t x = s[i];
            int32_t pred = (level + 128) >> 8;
            int32_t e = x - pred;
            int sigi = sig_q >> 8; if (sigi > 63) sigi = 63;
            int a = prev_r < 0 ? -prev_r : prev_r; if (a > 63) a = 63;
            int sb = sigi < 10 ? 0 : sigi < 14 ? 1 : sigi < 21 ? 2 : 3;
            int pb = a < 6 ? 0 : a < 16 ? 1 : a < 40 ? 2 : 3;
            int sgn = prev_r < 0 ? 0 : 1;
            res[gk] = e; ctxs[gk] = sb * 8 + pb * 2 + sgn; azs[gk] = zigzag(e); xs[gk] = x; read_id[gk] = (int32_t)r;
            gk++;
            int32_t e2 = (uint32_t)(e * e);
            if (e2 > 1377) level = x << 8;
            else level = level + ((28248 * e) >> 8);
            int ae = e < 0 ? -e : e;
            sig_q = (sig_q * 15 + ae * 320) >> 4;
            prev_r = e;
        }
    }
}

// ---------- Idea 1: dwell/edge separation ----------
static void idea1(const Corpus *c) {
    // Using the codec residuals: edge = e^2 > T (the predictor's own step decision).
    for (int ti = 0; ti < 4; ti++) {
        int T = (int[]){400, 900, 1377, 2500}[ti];
        size_t nedge = 0, nplat = 0;
        uint32_t *edge_az = malloc(sizeof(uint32_t) * gk);
        uint32_t *plat_az = malloc(sizeof(uint32_t) * gk);
        uint32_t *plat_ctx = malloc(sizeof(uint32_t) * gk);
        uint32_t *mask = malloc(sizeof(uint32_t) * gk);
        for (size_t i = 0; i < gk; i++) {
            int32_t e = res[i];
            int is_edge = (uint32_t)(e * e) > (uint32_t)T;
            mask[i] = is_edge ? 1 : 0;
            if (is_edge) edge_az[nedge++] = zigzag(e);
            else { plat_az[nplat] = zigzag(e); plat_ctx[nplat] = ctxs[i]; nplat++; }
        }
        double p = (double)nedge / gk;
        double Hmask = binary_entropy(p);
        double Hedge = entropy_u32(edge_az, nedge, 65536);
        double Hplat = cond_entropy_u32(plat_az, plat_ctx, nplat, 32, 65536);
        double Hplat0 = entropy_u32(plat_az, nplat, 65536);
        double total = Hmask + p * Hedge + (1 - p) * Hplat;
        double total0 = Hmask + p * Hedge + (1 - p) * Hplat0;
        printf("IDEA1 edge-sep T=%d: edge_rate=%.5f Hmask=%.4f Hedge=%.3f Hplat=%.4f Hplat0=%.4f total_ctx=%.4f total0=%.4f bits/sample\n",
               T, p, Hmask, Hedge, Hplat, Hplat0, total, total0);
        free(edge_az); free(plat_az); free(plat_ctx); free(mask);
    }
    // Oracle plateau segmentation: detect steps by comparing 16-sample means before/after.
    // For each read, mark step at i if |mean(x[i..i+15]) - mean(x[i-16..i-1])| > T.
    for (int ti = 0; ti < 3; ti++) {
        double T = (double[]){30.0, 45.0, 60.0}[ti];
        size_t nstep = 0, nplat = 0;
        uint32_t *plat_az = malloc(sizeof(uint32_t) * gk);
        uint32_t *plat_ctx = malloc(sizeof(uint32_t) * gk);
        uint32_t *step_az = malloc(sizeof(uint32_t) * gk);
        uint32_t *mask = malloc(sizeof(uint32_t) * gk);
        size_t gpos = 0;
        for (uint64_t r = 0; r < c->n_reads; r++) {
            const int16_t *s = c->sigs[r]; uint32_t n = c->lens[r];
            if (n == 0) continue;
            // plateau level = running mean of current plateau (causal, reset on step)
            double level = s[0]; int plen = 1;
            int32_t sig_q = 48 * 64;
            for (uint32_t i = 0; i < n; i++) {
                int32_t x = s[i];
                int is_step = 0;
                if (i >= 16 && i + 16 <= n) {
                    double a = 0, b = 0;
                    for (int k = 0; k < 16; k++) { a += s[i - 16 + k]; b += s[i + k]; }
                    if (fabs(b - a) / 16.0 > T) is_step = 1;
                }
                int32_t pred = (int32_t)llround(level);
                int32_t e = x - pred;
                mask[gpos] = is_step;
                if (is_step) { step_az[nstep++] = zigzag(e); level = x; plen = 1; }
                else {
                    int sigi = sig_q >> 8; if (sigi > 63) sigi = 63;
                    int sb = sigi < 10 ? 0 : sigi < 14 ? 1 : sigi < 21 ? 2 : 3;
                    plat_az[nplat] = zigzag(e); plat_ctx[nplat] = sb; nplat++;
                    level = level + (x - level) / (plen + 1); if (plen < 64) plen++;
                }
                int ae = e < 0 ? -e : e;
                sig_q = (sig_q * 15 + ae * 320) >> 4;
                gpos++;
            }
        }
        double p = (double)nstep / gpos;
        double Hmask = binary_entropy(p);
        double Hstep = entropy_u32(step_az, nstep, 65536);
        double Hplat = cond_entropy_u32(plat_az, plat_ctx, nplat, 4, 65536);
        double total = Hmask + p * Hstep + (1 - p) * Hplat;
        printf("IDEA1 oracle-plateau T=%.0f: step_rate=%.5f Hmask=%.4f Hstep=%.3f Hplat=%.4f total=%.4f bits/sample\n",
               T, p, Hmask, Hstep, Hplat, total);
        free(plat_az); free(plat_ctx); free(step_az); free(mask);
    }
}

// ---------- Idea 2: LPC on residuals + bit-plane split ----------
static void idea2(const Corpus *c) {
    // AR(p) on residuals e[i] predicted from e[i-1..i-p] (within read, causal).
    for (int p = 0; p <= 4; p++) {
        double coef[4] = {0.1349, 0.0537, 0.0308, 0.0195};
        if (p == 1) coef[0] = 0.1462;
        if (p == 2) { coef[0] = 0.1375; coef[1] = 0.0594; }
        if (p == 3) { coef[0] = 0.1356; coef[1] = 0.0548; coef[2] = 0.0335; }
        uint32_t *v = malloc(sizeof(uint32_t) * gk);
        uint32_t *vc = malloc(sizeof(uint32_t) * gk);
        size_t m = 0;
        for (uint64_t r = 0; r < c->n_reads; r++) {
            uint32_t off = read_off[r], len = read_len[r];
            for (uint32_t i = 0; i < len; i++) {
                int32_t e = res[off + i];
                double pr = 0;
                for (int k = 0; k < p; k++) if (i > (uint32_t)k) pr += coef[k] * res[off + i - 1 - k];
                int32_t ep = e - (int32_t)llround(pr);
                v[m] = zigzag(ep); vc[m] = ctxs[off + i]; m++;
            }
        }
        double H = cond_entropy_u32(v, vc, m, 32, 65536);
        printf("IDEA2 LPC p=%d (float coefs): Hc32=%.4f bits/sample (delta vs p=0: %+.4f)\n", p, H, H - 6.5469);
        free(v); free(vc);
    }
    // Integer AR(1): pred = (a * e[i-1]) >> 8, a in {0, 16, 24, 32, 38, 48, 64}
    for (int ai = 0; ai < 7; ai++) {
        int a = (int[]){0, 16, 24, 32, 38, 48, 64}[ai];
        uint32_t *v = malloc(sizeof(uint32_t) * gk);
        uint32_t *vc = malloc(sizeof(uint32_t) * gk);
        size_t m = 0;
        for (uint64_t r = 0; r < c->n_reads; r++) {
            uint32_t off = read_off[r], len = read_len[r];
            for (uint32_t i = 0; i < len; i++) {
                int32_t e = res[off + i];
                int32_t pr = i > 0 ? (a * res[off + i - 1]) >> 8 : 0;
                v[m] = zigzag(e - pr); vc[m] = ctxs[off + i]; m++;
            }
        }
        double H = cond_entropy_u32(v, vc, m, 32, 65536);
        printf("IDEA2 int-AR1 a=%d/256: Hc32=%.4f bits/sample\n", a, H);
        free(v); free(vc);
    }
    // Bit-plane split of zigzag residuals: low byte, high byte, and conditional.
    {
        uint32_t *lo = malloc(sizeof(uint32_t) * gk);
        uint32_t *hi = malloc(sizeof(uint32_t) * gk);
        uint32_t *hic = malloc(sizeof(uint32_t) * gk);
        for (size_t i = 0; i < gk; i++) { lo[i] = azs[i] & 0xff; hi[i] = azs[i] >> 8; hic[i] = ctxs[i]; }
        double Hlo = entropy_u32(lo, gk, 256);
        double Hhi = entropy_u32(hi, gk, 256);
        double Hlo_c = cond_entropy_u32(lo, hic, gk, 32, 256);
        double Hhi_c = cond_entropy_u32(hi, hic, gk, 32, 256);
        double Hjoint = cond_entropy_u32(azs, hic, gk, 32, 65536);
        // high-byte-zero flag as context for low byte
        uint32_t *zflag = malloc(sizeof(uint32_t) * gk);
        for (size_t i = 0; i < gk; i++) zflag[i] = (hi[i] == 0) ? 0 : 1;
        double Hlo_z = cond_entropy_u32(lo, zflag, gk, 2, 256);
        printf("IDEA2 bitplane: Hlo=%.4f Hhi=%.4f Hlo|ctx=%.4f Hhi|ctx=%.4f Hlo|hizero=%.4f sum=%.4f vs Hjoint=%.4f bits/sample\n",
               Hlo, Hhi, Hlo_c, Hhi_c, Hlo_z, Hlo_z + Hhi_c, Hjoint);
        free(lo); free(hi); free(hic); free(zflag);
    }
}

// ---------- Idea 3: per-read MAD adaptation ----------
static void idea3(const Corpus *c) {
    // Per-read optimal Rice k on zigzag residuals.
    double total_bits = 0; size_t total_n = 0;
    double total_bits_ctx = 0;
    int khist[16]; memset(khist, 0, sizeof(khist));
    double *read_sig = malloc(sizeof(double) * c->n_reads);
    for (uint64_t r = 0; r < c->n_reads; r++) {
        uint32_t off = read_off[r], len = read_len[r];
        if (len == 0) continue;
        // MAD sigma of diffs
        double sum_abs = 0; uint32_t cnt = 0;
        for (uint32_t i = 1; i < len; i++) { int d = (int)c->sigs[r][i] - (int)c->sigs[r][i-1]; if (d < 0) d = -d; sum_abs += d; cnt++; }
        double mad = cnt ? sum_abs / cnt : 1.0;
        read_sig[r] = mad;
        double best = 1e18; int bestk = 0;
        for (int k = 0; k < 16; k++) {
            double bits = 0;
            for (uint32_t i = 0; i < len; i++) {
                uint32_t u = azs[off + i];
                uint32_t q = u >> k;
                bits += (double)(q + 1 + k);
                if (q > 64) { bits += 16; } // cap runaway unary
            }
            if (bits < best) { best = bits; bestk = k; }
        }
        total_bits += best; total_n += len; khist[bestk]++;
    }
    printf("IDEA3 per-read Rice: %.4f bits/sample (%.0f B), k histogram:", total_bits / total_n, total_bits / 8);
    for (int k = 0; k < 16; k++) if (khist[k]) printf(" k%d:%d", k, khist[k]);
    printf("\n");
    // Per-read rANS table: H(residual | read) + table cost. Table cost estimate: 256 symbols * 1 byte + 4 = 260 B per read (u8 quantized), or 34*256*2.
    {
        double Hsum = 0; size_t n = 0;
        for (uint64_t r = 0; r < c->n_reads; r++) {
            uint32_t off = read_off[r], len = read_len[r];
            if (len == 0) continue;
            uint32_t *cnt = calloc(65536, sizeof(uint32_t));
            for (uint32_t i = 0; i < len; i++) { uint32_t u = azs[off + i]; if (u >= 65536) u = 65535; cnt[u]++; }
            double h = 0;
            for (int i = 0; i < 65536; i++) if (cnt[i]) { double p = (double)cnt[i] / len; h -= p * log2(p); }
            Hsum += h * len; n += len;
            free(cnt);
        }
        double H = Hsum / n;
        double table_bytes = c->n_reads * 260.0;
        printf("IDEA3 per-read table: H=%.4f bits/sample + table %.0f B (%.4f bits/sample) = %.4f bits/sample\n",
               H, table_bytes, table_bytes * 8 / n, H + table_bytes * 8 / n);
    }
    // Per-read MAD as context: does read sigma bucket add over local sigma EWMA?
    {
        uint32_t *ctx2 = malloc(sizeof(uint32_t) * gk);
        for (size_t i = 0; i < gk; i++) {
            double m = read_sig[read_id[i]];
            int rb = m < 12 ? 0 : m < 18 ? 1 : m < 26 ? 2 : 3;
            ctx2[i] = ctxs[i] * 4 + rb;
        }
        double H = cond_entropy_u32(azs, ctx2, gk, 128, 65536);
        printf("IDEA3 ctx32 + read-MAD bucket (128 ctx): H=%.4f bits/sample (vs ctx32 %.4f)\n", H, 6.5469);
        free(ctx2);
    }
    free(read_sig);
}

// ---------- Physical floor ----------
static void floor_measure(const Corpus *c) {
    // 1) Oracle plateau residual: use a causal change-point detector with threshold 45 (16-sample means),
    //    then compute residual vs plateau mean and its entropy with local sigma context.
    // 2) Ideal Gaussian floor: per 64-sample window, sigma from median |highpass|, sum 0.5*log2(2*pi*e*sigma^2).
    double gauss_bits = 0; size_t gauss_n = 0;
    double gauss_bits_med = 0;
    for (uint64_t r = 0; r < c->n_reads; r++) {
        const int16_t *s = c->sigs[r]; uint32_t n = c->lens[r];
        if (n < 64) continue;
        for (uint32_t i = 0; i + 64 <= n; i += 32) {
            double a[64];
            for (int k = 0; k < 64; k++) {
                int j = (int)i + k;
                double hp = (j > 0 && j + 1 < (int)n) ? (double)s[j] - 0.5 * ((double)s[j-1] + (double)s[j+1]) : 0;
                a[k] = fabs(hp);
            }
            // median of 64
            for (int x = 0; x < 64; x++) for (int y = x + 1; y < 64; y++) if (a[y] < a[x]) { double t = a[x]; a[x] = a[y]; a[y] = t; }
            double med = 0.5 * (a[31] + a[32]);
            double sig = med / 0.6745 / sqrt(1.5);
            if (sig < 1.0) sig = 1.0;
            gauss_bits += (2.0471 + log2(sig)) * 64;
            gauss_n += 64;
        }
    }
    printf("FLOOR ideal Gaussian (64-win highpass sigma): %.4f bits/sample (n=%zu)\n", gauss_bits / gauss_n, gauss_n);
    // 3) Step cost estimate: count steps with the 16-sample mean detector at T=45, estimate delta entropy.
    {
        double T = 45.0;
        size_t nstep = 0, ntot = 0;
        uint32_t *deltas = malloc(sizeof(uint32_t) * gk);
        for (uint64_t r = 0; r < c->n_reads; r++) {
            const int16_t *s = c->sigs[r]; uint32_t n = c->lens[r];
            if (n == 0) continue;
            ntot += n;
            for (uint32_t i = 16; i + 16 <= n; i++) {
                double a = 0, b = 0;
                for (int k = 0; k < 16; k++) { a += s[i - 16 + k]; b += s[i + k]; }
                if (fabs(b - a) / 16.0 > T) {
                    // jump delta: mean after - mean before, quantized to int
                    int d = (int)llround((b - a) / 16.0);
                    deltas[nstep++] = zigzag(d);
                }
            }
        }
        double Hd = entropy_u32(deltas, nstep, 65536);
        double p = (double)nstep / ntot;
        printf("FLOOR step cost (16-mean T=45): steps=%zu rate=%.5f H(delta)=%.3f bits/step -> %.4f bits/sample + mask %.4f = %.4f bits/sample\n",
               nstep, p, Hd, p * Hd, binary_entropy(p), p * Hd + binary_entropy(p));
        free(deltas);
    }
    // 4) Oracle plateau residual entropy: segment with T=45, residual vs plateau mean (oracle: mean of whole plateau), local sigma context.
    {
        double T = 45.0;
        uint32_t *v = malloc(sizeof(uint32_t) * gk);
        uint32_t *vc = malloc(sizeof(uint32_t) * gk);
        size_t m = 0;
        for (uint64_t r = 0; r < c->n_reads; r++) {
            const int16_t *s = c->sigs[r]; uint32_t n = c->lens[r];
            if (n == 0) continue;
            // find step positions
            uint32_t *starts = malloc(sizeof(uint32_t) * (n + 1));
            uint32_t ns = 0; starts[ns++] = 0;
            for (uint32_t i = 16; i + 16 <= n; i++) {
                double a = 0, b = 0;
                for (int k = 0; k < 16; k++) { a += s[i - 16 + k]; b += s[i + k]; }
                if (fabs(b - a) / 16.0 > T) { starts[ns++] = i; }
            }
            starts[ns] = n;
            int32_t sig_q = 48 * 64;
            for (uint32_t si = 0; si < ns; si++) {
                uint32_t a = starts[si], b = starts[si + 1];
                double mean = 0; for (uint32_t i = a; i < b; i++) mean += s[i]; mean /= (b - a);
                for (uint32_t i = a; i < b; i++) {
                    int32_t e = (int32_t)llround(s[i] - mean);
                    int sigi = sig_q >> 8; if (sigi > 63) sigi = 63;
                    int sb = sigi < 10 ? 0 : sigi < 14 ? 1 : sigi < 21 ? 2 : 3;
                    v[m] = zigzag(e); vc[m] = sb; m++;
                    int ae = e < 0 ? -e : e;
                    sig_q = (sig_q * 15 + ae * 320) >> 4;
                }
            }
            free(starts);
        }
        double H = cond_entropy_u32(v, vc, m, 4, 65536);
        double H0 = entropy_u32(v, m, 65536);
        printf("FLOOR oracle plateau residual (T=45): H0=%.4f H|sigma4=%.4f bits/sample (n=%zu)\n", H0, H, m);
        free(v); free(vc);
    }
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c = load_corpus(path);
    res = malloc(sizeof(int32_t) * c.total); ctxs = malloc(sizeof(int32_t) * c.total);
    azs = malloc(sizeof(int32_t) * c.total); xs = malloc(sizeof(int32_t) * c.total);
    es = malloc(sizeof(int32_t) * c.total); read_id = malloc(sizeof(int32_t) * c.total);
    read_off = malloc(sizeof(uint32_t) * c.n_reads); read_len = malloc(sizeof(uint32_t) * c.n_reads);
    run_codec_pred(&c);
    printf("corpus: reads=%llu samples=%zu\n", (unsigned long long)c.n_reads, gk);
    printf("BASELINE codec pred: H0=%.4f Hc32=%.4f bits/sample\n", entropy_u32(azs, gk, 65536), cond_entropy_u32(azs, ctxs, gk, 32, 65536));
    idea1(&c);
    idea2(&c);
    idea3(&c);
    floor_measure(&c);
    return 0;
}
