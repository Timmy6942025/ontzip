// Signal F analysis: baseline replication + Phase 2 recipe measurements + floor.
// Build: clang -O3 -fwrapv -o analyze analyze.c -lm
#include "common.h"

#define NCTX 156
#define NSYM 144
#define RBASE 8192
#define RRANGE 16385

static int32_t *g_ri;      // residuals for all samples (per-read concatenated, index via offsets)
static uint64_t *g_off;    // per-read start offset in g_ri (n samples, ri[0]=0)
static uint32_t *g_ctx;    // Signal A context per sample

static void run_baseline(const Corpus *c) {
    uint64_t N = c->total_samples;
    g_ri = malloc(sizeof(int32_t) * N);
    g_off = malloc(sizeof(uint64_t) * (size_t)c->n_reads);
    g_ctx = malloc(sizeof(uint32_t) * N);
    uint32_t *cnt_ri = calloc(RRANGE, sizeof(uint32_t));
    uint32_t *cnt_sym = calloc((size_t)NCTX * NSYM, sizeof(uint32_t));
    uint32_t *cnt_ri_ctx = calloc((size_t)NCTX * RRANGE, sizeof(uint32_t));
    uint32_t *cnt_ctx = calloc(NCTX, sizeof(uint32_t));
    uint64_t extra_bits = 0;
    uint64_t off = 0;
    for (int r = 0; r < c->n_reads; r++) {
        uint32_t n = c->n[r];
        g_off[r] = off;
        if (n == 0) continue;
        const int16_t *s = c->sig[r];
        PredA p;
        predA_init(&p, s, n);
        g_ri[off] = 0;
        g_ctx[off] = 0;
        cnt_ri[RBASE]++;
        for (uint32_t i = 1; i < n; i++) {
            int32_t ctx = predA_ctx(&p);
            int32_t ri = predA_step(&p, s[i]);
            g_ri[off + i] = ri;
            g_ctx[off + i] = (uint32_t)ctx;
            uint64_t pk = sym_of(ri);
            uint32_t sym = (uint32_t)(pk & 255);
            uint32_t eb = (uint32_t)((pk >> 8) & 255);
            extra_bits += eb;
            cnt_sym[(size_t)ctx * NSYM + sym]++;
            cnt_ctx[ctx]++;
            int32_t idx = ri + RBASE;
            if (idx < 0) idx = 0;
            if (idx >= RRANGE) idx = RRANGE - 1;
            cnt_ri[idx]++;
            cnt_ri_ctx[(size_t)ctx * RRANGE + idx]++;
        }
        off += n;
    }
    double h0 = entropy_counts(cnt_ri, RRANGE, N);
    // H(sym|ctx) + extra bits
    double hsym = 0.0;
    for (int c = 0; c < NCTX; c++) {
        if (!cnt_ctx[c]) continue;
        hsym += entropy_counts(&cnt_sym[(size_t)c * NSYM], NSYM, cnt_ctx[c]) * (double)cnt_ctx[c];
    }
    hsym = hsym / (double)N + (double)extra_bits / (double)N;
    // H(ri|ctx)
    double hric = 0.0;
    for (int c = 0; c < NCTX; c++) {
        if (!cnt_ctx[c]) continue;
        hric += entropy_counts(&cnt_ri_ctx[(size_t)c * RRANGE], RRANGE, cnt_ctx[c]) * (double)cnt_ctx[c];
    }
    hric = hric / (double)N;
    // rANS quantized cost (12-bit) + table bytes
    double rans_bits = 0.0, table_bytes = 0.0;
    for (int c = 0; c < NCTX; c++) {
        double tb = 0;
        rans_bits += rans_ctx_cost(&cnt_sym[(size_t)c * NSYM], NSYM, 12, &tb);
        table_bytes += tb;
    }
    double total_bits = rans_bits + (double)extra_bits;
    double bytes_est = total_bits / 8.0 + table_bytes + 4096; // + header/meta approx
    printf("BASELINE sig-kalman predictor (N=%llu):\n", (unsigned long long)N);
    printf("  H0(ri)            = %.4f bits/sample\n", h0);
    printf("  H(sym|ctx)+extra  = %.4f bits/sample (extra=%.4f)\n", hsym, (double)extra_bits / (double)N);
    printf("  H(ri|ctx)         = %.4f bits/sample  (bucket loss = %.4f)\n", hric, hric - hsym);
    printf("  rANS12+extra      = %.4f bits/sample  table=%.0f B  est=%.0f B (%.4f bits/sample incl table)\n",
           total_bits / (double)N, table_bytes, bytes_est, bytes_est * 8.0 / (double)N);
    printf("  (reference: sig-kalman single-block 56,266,923 B = 6.514 bits/sample)\n");
    free(cnt_ri); free(cnt_sym); free(cnt_ri_ctx); free(cnt_ctx);
}

// ---------- Experiment 1: edge mask + jump delta + plateau residual ----------
static double hist_entropy_i32(const int32_t *v, size_t n, int lo, int hi) {
    int range = hi - lo + 2;
    uint32_t *cnt = calloc((size_t)range, sizeof(uint32_t));
    for (size_t i = 0; i < n; i++) {
        int idx = v[i] - lo;
        if (idx < 0) idx = 0;
        if (idx >= range) idx = range - 1;
        cnt[idx]++;
    }
    double h = entropy_counts(cnt, range, n);
    free(cnt);
    return h;
}

// Causal plateau tracker: running mean over plateau with weight W (EWMA shift or mean).
// Returns total bits/sample estimate and stream breakdown.
typedef struct {
    double total, mask_bits, delta_bits, res_bits;
    double rate;
    double h_mask, h_delta, h_res;
} EdgeResult;

static EdgeResult run_edge(const Corpus *c, int T, int W, int mode, int lookahead) {
    // mode 0: running mean (count capped at W), mode 1: EWMA shift W
    // lookahead 0: causal; lookahead 2: mask confirmed by next 2 samples (transmitted mask stream)
    uint64_t N = c->total_samples;
    uint8_t *mask = calloc(N, 1);
    int32_t *delta = malloc(sizeof(int32_t) * N);
    int32_t *res = malloc(sizeof(int32_t) * N);
    uint8_t *rctx = calloc(N, 1);
    uint64_t n_edges = 0, n_res = 0;
    uint64_t off = 0;
    for (int r = 0; r < c->n_reads; r++) {
        uint32_t n = c->n[r];
        if (n == 0) continue;
        const int16_t *s = c->sig[r];
        // per-read sigma from median |d2| (same as sig-kalman) for T scaling? T is absolute here.
        int32_t p = s[0]; // plateau level (integer)
        int32_t cnt = 1;
        int32_t prev_res = 0;
        uint32_t age = 0;
        for (uint32_t i = 1; i < n; i++) {
            int32_t x = s[i];
            int32_t d = x - p;
            int is_edge = (d > T || d < -T);
            if (lookahead > 0 && is_edge) {
                // confirm: require next sample to stay away from old plateau (step) rather than spike
                int ok = 1;
                for (int k = 1; k <= lookahead && i + k < n; k++) {
                    int32_t dk = (int32_t)s[i + k] - p;
                    if (dk <= T && dk >= -T) { ok = 0; break; }
                }
                if (!ok) is_edge = 0;
            }
            if (is_edge) {
                mask[off + i] = 1;
                delta[off + i] = d;
                n_edges++;
                p = x;
                cnt = 1;
                prev_res = 0;
                age = 0;
                rctx[off + i] = 0;
            } else {
                mask[off + i] = 0;
                res[off + i] = d;
                n_res++;
                if (mode == 0) {
                    if (cnt < W) cnt++;
                    p += (x - p) / cnt;
                } else {
                    int sh = W > 30 ? 30 : W;
                    p += (x - p) >> sh;
                }
                int32_t pa = prev_res < 0 ? -prev_res : prev_res;
                int ab = pa < 4 ? 0 : pa < 8 ? 1 : pa < 16 ? 2 : pa < 32 ? 3 : 4;
                int ag = age < 2 ? 0 : age < 4 ? 1 : age < 8 ? 2 : 3;
                rctx[off + i] = (uint8_t)(ag * 5 + ab);
                prev_res = d;
                age++;
            }
        }
        off += n;
    }
    // mask entropy: H0 and H(mask | prev mask, age bucket)
    uint32_t mcnt[2] = {0, 0};
    uint32_t mctx[10][2];
    memset(mctx, 0, sizeof(mctx));
    for (int r = 0; r < c->n_reads; r++) {
        uint32_t n = c->n[r];
        uint64_t o = g_off[r];
        int prev = 0, age = 0;
        for (uint32_t i = 1; i < n; i++) {
            int m = mask[o + i];
            mcnt[m]++;
            int ag = age < 2 ? age : age < 4 ? 2 : age < 8 ? 3 : 4;
            int cidx = ag * 2 + prev;
            mctx[cidx][m]++;
            prev = m;
            age = m ? 0 : age + 1;
        }
    }
    double hm0 = entropy_counts(mcnt, 2, n_edges + n_res);
    double hmc = 0.0;
    for (int k = 0; k < 10; k++) {
        uint32_t tot = mctx[k][0] + mctx[k][1];
        if (tot) hmc += entropy_counts(mctx[k], 2, tot) * (double)tot;
    }
    hmc /= (double)(n_edges + n_res);
    // delta entropy: H0 and H(delta | |delta| bucket? no: H(delta | prev delta sign/mag bucket))
    // collect deltas
    int32_t *dl = malloc(sizeof(int32_t) * (n_edges ? n_edges : 1));
    uint64_t di = 0;
    for (int r = 0; r < c->n_reads; r++) {
        uint32_t n = c->n[r];
        uint64_t o = g_off[r];
        for (uint32_t i = 1; i < n; i++) if (mask[o + i]) dl[di++] = delta[o + i];
    }
    double hd0 = hist_entropy_i32(dl, di, -8192, 8191);
    // residual entropy: H0 and H(res | rctx)
    int32_t *rl = malloc(sizeof(int32_t) * (n_res ? n_res : 1));
    uint64_t ri_idx = 0;
    uint32_t *rcnt = calloc(20 * RRANGE, sizeof(uint32_t));
    uint32_t rtot[20];
    memset(rtot, 0, sizeof(rtot));
    for (int r = 0; r < c->n_reads; r++) {
        uint32_t n = c->n[r];
        uint64_t o = g_off[r];
        for (uint32_t i = 1; i < n; i++) {
            if (!mask[o + i]) {
                int32_t v = res[o + i];
                rl[ri_idx++] = v;
                int cidx = rctx[o + i];
                int idx = v + RBASE;
                if (idx < 0) idx = 0;
                if (idx >= RRANGE) idx = RRANGE - 1;
                rcnt[(size_t)cidx * RRANGE + idx]++;
                rtot[cidx]++;
            }
        }
    }
    double hr0 = hist_entropy_i32(rl, ri_idx, -8192, 8191);
    double hrc = 0.0;
    for (int k = 0; k < 20; k++) {
        if (rtot[k]) hrc += entropy_counts(&rcnt[(size_t)k * RRANGE], RRANGE, rtot[k]) * (double)rtot[k];
    }
    hrc /= (double)(n_res ? n_res : 1);
    EdgeResult er;
    er.rate = (double)n_edges / (double)N;
    er.h_mask = hmc;
    er.h_delta = hd0;
    er.h_res = hrc;
    er.mask_bits = hmc; // per sample
    er.delta_bits = er.rate * hd0;
    er.res_bits = (1.0 - er.rate) * hrc;
    er.total = er.mask_bits + er.delta_bits + er.res_bits;
    free(mask); free(delta); free(res); free(rctx); free(dl); free(rl); free(rcnt);
    return er;
}

static void experiment_edge(const Corpus *c) {
    printf("\n=== Experiment 1: edge mask + jump delta + plateau residual ===\n");
    printf("T   W mode look  rate    Hmask  Hdelta  Hres    mask_b  delta_b res_b   TOTAL bits/sample\n");
    int Ts[] = {30, 45, 60, 80, 100};
    int Ws[] = {8, 16, 32, 64};
    for (int ti = 0; ti < 5; ti++) {
        for (int wi = 0; wi < 4; wi++) {
            for (int mode = 0; mode < 2; mode++) {
                for (int look = 0; look <= 2; look += 2) {
                    EdgeResult e = run_edge(c, Ts[ti], Ws[wi], mode, look);
                    printf("%3d %2d %4s %4d  %.4f  %.4f  %.4f  %.4f  %.4f  %.4f  %.4f  %.4f\n",
                           Ts[ti], Ws[wi], mode == 0 ? "mean" : "ewma", look, e.rate, e.h_mask, e.h_delta, e.h_res,
                           e.mask_bits, e.delta_bits, e.res_bits, e.total);
                }
            }
        }
    }
}

// ---------- Experiment 2: multi-tap integer LPC with step reset ----------
// Fit AR(p) on read signal (or differences) via autocorrelation + Levinson-Durbin, Q12.
static void fit_ar(const int16_t *s, uint32_t n, int p, int on_diff, int32_t *aq) {
    double *x = malloc(sizeof(double) * n);
    if (on_diff) {
        x[0] = 0;
        for (uint32_t i = 1; i < n; i++) x[i] = (double)s[i] - (double)s[i - 1];
    } else {
        for (uint32_t i = 0; i < n; i++) x[i] = (double)s[i];
    }
    double ac[8] = {0};
    for (int lag = 0; lag <= p; lag++) {
        double acc = 0;
        for (uint32_t i = (uint32_t)lag; i < n; i++) acc += x[i] * x[i - lag];
        ac[lag] = acc;
    }
    double a[8] = {0}, an[8] = {0};
    a[0] = 1.0;
    double e = ac[0];
    if (e > 1e-9) {
        for (int i = 1; i <= p; i++) {
            double t = ac[i];
            for (int j = 1; j < i; j++) t += a[j] * ac[i - j];
            double kk = -t / e;
            for (int j = 0; j <= p; j++) an[j] = a[j];
            for (int j = 1; j < i; j++) an[j] = a[j] + kk * a[i - j];
            an[i] = kk;
            for (int j = 0; j <= p; j++) a[j] = an[j];
            e *= (1.0 - kk * kk);
            if (e <= 1e-9) break;
        }
    }
    for (int j = 0; j < p; j++) {
        double c = -a[j + 1];
        long q = lrint(c * 4096.0);
        if (q > 32767) q = 32767;
        if (q < -32768) q = -32768;
        aq[j] = (int)q;
    }
    free(x);
}

// Evaluate LPC predictor with step reset. Returns H0, H(ctx) using Signal A-like context
// (age since reset, |prev residual| bucket, read sigma bucket) and rANS12 cost.
typedef struct {
    double h0, hctx, rans_bits, table_bytes;
    uint64_t n;
} LpcResult;

static LpcResult eval_lpc(const Corpus *c, int p, int on_diff, int fixed_mode, int Treset) {
    // fixed_mode: 0 = per-read LS, 1 = fixed linear extrap (2,-1), 2 = fixed (1.5,-0.5), 3 = delta (1,0)
    uint64_t N = c->total_samples;
    int32_t *res = malloc(sizeof(int32_t) * N);
    uint8_t *ctx = malloc(N);
    uint64_t off = 0;
    for (int r = 0; r < c->n_reads; r++) {
        uint32_t n = c->n[r];
        if (n == 0) continue;
        const int16_t *s = c->sig[r];
        int32_t aq[4] = {0, 0, 0, 0};
        if (fixed_mode == 0) {
            fit_ar(s, n, p, on_diff, aq);
        } else if (fixed_mode == 1) {
            aq[0] = 8192; aq[1] = -4096;
        } else if (fixed_mode == 2) {
            aq[0] = 6144; aq[1] = -2048;
        } else {
            aq[0] = 4096; aq[1] = 0;
        }
        // per-read sigma for context
        int64_t sum = 0; uint64_t sum2 = 0;
        for (uint32_t i = 0; i < n; i++) { sum += s[i]; sum2 += (uint64_t)((int64_t)s[i] * s[i]); }
        int64_t mean = sum / n;
        uint64_t var = sum2 / n > (uint64_t)(mean * mean) ? sum2 / n - (uint64_t)(mean * mean) : 0;
        int32_t stdq = (int32_t)isqrt64(var);
        if (stdq < 1) stdq = 1;
        int32_t inv_std = 1048576 / stdq;
        int32_t hist[4] = {0, 0, 0, 0};
        int32_t age = 0;
        int32_t prev = 0;
        for (uint32_t i = 0; i < n; i++) {
            int32_t x = s[i];
            int32_t pred;
            if (i == 0) {
                pred = x;
            } else if (on_diff) {
                // predict d[i] from past d's, x[i] = x[i-1] + pred_d
                int32_t pd = 0;
                for (int j = 0; j < p; j++) {
                    int idx = (int)i - 1 - j;
                    int32_t dj = idx <= 0 ? 0 : (int32_t)s[idx] - (int32_t)s[idx - 1];
                    pd += (int32_t)(((int64_t)aq[j] * dj) >> 12);
                }
                pred = (int32_t)s[i - 1] + pd;
            } else {
                int32_t acc = 0;
                for (int j = 0; j < p; j++) {
                    int idx = (int)i - 1 - j;
                    int32_t xj = idx < 0 ? (int32_t)s[0] : (int32_t)s[idx];
                    acc += (int32_t)(((int64_t)aq[j] * xj) >> 12);
                }
                pred = acc;
            }
            int32_t ri = x - pred;
            res[off + i] = ri;
            int32_t a = ri < 0 ? -ri : ri;
            int32_t pa = prev < 0 ? -prev : prev;
            int ab = pa < 4 ? 0 : pa < 8 ? 1 : pa < 16 ? 2 : pa < 32 ? 3 : 4;
            int ag = age < 2 ? 0 : age < 4 ? 1 : age < 8 ? 2 : 3;
            // level bucket from pred vs mean
            int32_t d = pred - (int32_t)mean;
            int32_t dn = (int32_t)(((int64_t)d * 16 * inv_std) >> 20);
            int lv = dn < -17 ? 0 : dn > 16 ? 5 : LVL_TAB[(dn + 17) & 63];
            ctx[off + i] = (uint8_t)(((ag * 5 + ab) * 6 + lv) & 255);
            if (a > Treset) { age = 0; prev = 0; } else { age++; prev = ri; }
        }
        off += n;
    }
    // H0
    uint32_t *cnt0 = calloc(RRANGE, sizeof(uint32_t));
    uint32_t *cntc = calloc(256 * RRANGE, sizeof(uint32_t));
    uint32_t totc[256];
    memset(totc, 0, sizeof(totc));
    for (uint64_t i = 0; i < N; i++) {
        int32_t v = res[i];
        int idx = v + RBASE;
        if (idx < 0) idx = 0;
        if (idx >= RRANGE) idx = RRANGE - 1;
        cnt0[idx]++;
        cntc[(size_t)ctx[i] * RRANGE + idx]++;
        totc[ctx[i]]++;
    }
    double h0 = entropy_counts(cnt0, RRANGE, N);
    double hc = 0.0;
    for (int k = 0; k < 256; k++) if (totc[k]) hc += entropy_counts(&cntc[(size_t)k * RRANGE], RRANGE, totc[k]) * (double)totc[k];
    hc /= (double)N;
    // rANS cost on 144-symbol alphabet using same ctx (map ctx to 156? use 256 ctx)
    uint32_t *csym = calloc(256 * NSYM, sizeof(uint32_t));
    uint64_t extra = 0;
    for (uint64_t i = 0; i < N; i++) {
        uint64_t pk = sym_of(res[i]);
        csym[(size_t)ctx[i] * NSYM + (pk & 255)]++;
        extra += (pk >> 8) & 255;
    }
    double rb = 0, tb = 0;
    for (int k = 0; k < 256; k++) {
        double t = 0;
        rb += rans_ctx_cost(&csym[(size_t)k * NSYM], NSYM, 12, &t);
        tb += t;
    }
    LpcResult lr;
    lr.h0 = h0; lr.hctx = hc; lr.rans_bits = (rb + (double)extra) / (double)N; lr.table_bytes = tb; lr.n = N;
    free(res); free(ctx); free(cnt0); free(cntc); free(csym);
    return lr;
}

static void experiment_lpc(const Corpus *c) {
    printf("\n=== Experiment 2: multi-tap integer LPC with step reset ===\n");
    printf("variant                          H0      H(ctx)  rANS12+extra  table_B  est_B\n");
    struct { const char *name; int p; int diff; int fixed; int T; } cases[] = {
        {"AR2 LS raw  T=40", 2, 0, 0, 40},
        {"AR4 LS raw  T=40", 4, 0, 0, 40},
        {"AR2 LS diff T=40", 2, 1, 0, 40},
        {"AR4 LS diff T=40", 4, 1, 0, 40},
        {"AR2 LS raw  T=80", 2, 0, 0, 80},
        {"AR4 LS raw  T=80", 4, 0, 0, 80},
        {"fixed (2,-1) T=40", 2, 0, 1, 40},
        {"fixed (1.5,-0.5) T=40", 2, 0, 2, 40},
        {"fixed delta T=40", 1, 0, 3, 40},
        {"AR2 LS raw  T=1000000 (no reset)", 2, 0, 0, 1000000},
        {"AR4 LS raw  T=1000000 (no reset)", 4, 0, 0, 1000000},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        LpcResult r = eval_lpc(c, cases[i].p, cases[i].diff, cases[i].fixed, cases[i].T);
        double est = r.rans_bits * (double)r.n / 8.0 + r.table_bytes + 4096;
        printf("%-32s %.4f  %.4f  %.4f        %.0f   %.0f\n", cases[i].name, r.h0, r.hctx, r.rans_bits, r.table_bytes, est);
    }
}

// ---------- Experiment 3: bit-plane splitting ----------
static void experiment_bitplane(const Corpus *c) {
    printf("\n=== Experiment 3: bit-plane splitting of residuals (sig-kalman predictor) ===\n");
    uint64_t N = c->total_samples;
    // streams: zigzag lo/hi; signed lo/hi
    uint32_t *lo_z = malloc(sizeof(uint32_t) * N), *hi_z = malloc(sizeof(uint32_t) * N);
    uint32_t *lo_s = malloc(sizeof(uint32_t) * N), *hi_s = malloc(sizeof(uint32_t) * N);
    uint64_t n = 0;
    for (int r = 0; r < c->n_reads; r++) {
        uint32_t m = c->n[r];
        uint64_t o = g_off[r];
        for (uint32_t i = 0; i < m; i++) {
            int32_t ri = g_ri[o + i];
            uint32_t u = (uint32_t)((ri << 1) ^ (ri >> 31));
            lo_z[n] = u & 255;
            hi_z[n] = u >> 8;
            lo_s[n] = (uint32_t)(ri & 255);
            hi_s[n] = (uint32_t)((ri >> 8) & 255);
            n++;
        }
    }
    uint32_t c1[256], c2[256];
    memset(c1, 0, sizeof(c1)); memset(c2, 0, sizeof(c2));
    for (uint64_t i = 0; i < N; i++) { c1[lo_z[i]]++; c2[hi_z[i] & 255]++; }
    double hlo = entropy_counts(c1, 256, N), hhi = entropy_counts(c2, 256, N);
    memset(c1, 0, sizeof(c1)); memset(c2, 0, sizeof(c2));
    for (uint64_t i = 0; i < N; i++) { c1[lo_s[i]]++; c2[hi_s[i] & 255]++; }
    double hlo_s = entropy_counts(c1, 256, N), hhi_s = entropy_counts(c2, 256, N);
    // conditional: H(lo | ctx), H(hi | ctx), H(lo|hi), H(hi|lo)
    uint32_t *cl = calloc((size_t)NCTX * 256, sizeof(uint32_t));
    uint32_t *ch = calloc((size_t)NCTX * 256, sizeof(uint32_t));
    uint32_t *clh = calloc(256 * 256, sizeof(uint32_t));
    uint32_t *chl = calloc(256 * 256, sizeof(uint32_t));
    uint32_t totc[NCTX]; memset(totc, 0, sizeof(totc));
    uint32_t toth[256]; memset(toth, 0, sizeof(toth));
    uint32_t totl[256]; memset(totl, 0, sizeof(totl));
    uint64_t hi_zero = 0, hi_s_zero = 0;
    for (int r = 0; r < c->n_reads; r++) {
        uint32_t m = c->n[r];
        uint64_t o = g_off[r];
        for (uint32_t i = 0; i < m; i++) {
            uint64_t idx = o + i;
            int32_t ri = g_ri[idx];
            uint32_t u = (uint32_t)((ri << 1) ^ (ri >> 31));
            uint32_t lz = u & 255, hzr = u >> 8;
            uint32_t hz = hzr > 255 ? 255 : hzr;
            uint32_t ls = (uint32_t)(ri & 255), hs = (uint32_t)((ri >> 8) & 255);
            uint32_t cx = g_ctx[idx];
            cl[(size_t)cx * 256 + lz]++;
            ch[(size_t)cx * 256 + hz]++;
            totc[cx]++;
            clh[(size_t)hz * 256 + lz]++;
            toth[hz]++;
            chl[(size_t)hs * 256 + ls]++;
            totl[ls]++;
            if (hzr == 0) hi_zero++;
            if (hs == 0) hi_s_zero++;
        }
    }
    double hlo_c = 0, hhi_c = 0;
    for (int k = 0; k < NCTX; k++) if (totc[k]) {
        hlo_c += entropy_counts(&cl[(size_t)k * 256], 256, totc[k]) * (double)totc[k];
        hhi_c += entropy_counts(&ch[(size_t)k * 256], 256, totc[k]) * (double)totc[k];
    }
    hlo_c /= (double)N; hhi_c /= (double)N;
    double hlo_h = 0, hhi_l = 0;
    for (int k = 0; k < 256; k++) {
        if (toth[k]) hlo_h += entropy_counts(&clh[(size_t)k * 256], 256, toth[k]) * (double)toth[k];
        if (totl[k]) hhi_l += entropy_counts(&chl[(size_t)k * 256], 256, totl[k]) * (double)totl[k];
    }
    hlo_h /= (double)N; hhi_l /= (double)N;
    // joint H(u|ctx) for comparison
    uint32_t *cj = calloc((size_t)NCTX * RRANGE, sizeof(uint32_t));
    for (int r = 0; r < c->n_reads; r++) {
        uint32_t m = c->n[r];
        uint64_t o = g_off[r];
        for (uint32_t i = 0; i < m; i++) {
            uint64_t idx = o + i;
            int32_t ri = g_ri[idx];
            int j = ri + RBASE; if (j < 0) j = 0; if (j >= RRANGE) j = RRANGE - 1;
            cj[(size_t)g_ctx[idx] * RRANGE + j]++;
        }
    }
    double hjoint = 0;
    for (int k = 0; k < NCTX; k++) if (totc[k]) hjoint += entropy_counts(&cj[(size_t)k * RRANGE], RRANGE, totc[k]) * (double)totc[k];
    hjoint /= (double)N;
    printf("zigzag split:  H(lo)=%.4f H(hi)=%.4f  H(lo|ctx)=%.4f H(hi|ctx)=%.4f  sum(ctx)=%.4f  H(lo|hi)=%.4f  P(hi=0)=%.4f\n",
           hlo, hhi, hlo_c, hhi_c, hlo_c + hhi_c, hlo_h, (double)hi_zero / (double)N);
    printf("signed split:  H(lo)=%.4f H(hi)=%.4f  H(hi|lo)=%.4f  P(hi=0)=%.4f\n", hlo_s, hhi_s, hhi_l, (double)hi_s_zero / (double)N);
    printf("joint H(ri|ctx)=%.4f  (split loses %.4f bits/sample)\n", hjoint, hlo_c + hhi_c - hjoint);
    // RLE of high byte (zigzag): count runs of zero hi
    uint64_t runs = 0, zeros = 0;
    int in_run = 0;
    for (uint64_t i = 0; i < N; i++) {
        uint32_t hz = hi_z[i];
        if (hz == 0) { zeros++; if (!in_run) { runs++; in_run = 1; } }
        else in_run = 0;
    }
    printf("hi==0 fraction=%.4f, zero runs=%llu (%.4f/sample)\n", (double)zeros / (double)N, (unsigned long long)runs, (double)runs / (double)N);
    free(lo_z); free(hi_z); free(lo_s); free(hi_s); free(cl); free(ch); free(clh); free(chl); free(cj);
}

// ---------- Experiment 4: per-read MAD adaptation ----------
static int cmp_i32(const void *a, const void *b) {
    int32_t x = *(const int32_t *)a, y = *(const int32_t *)b;
    return x < y ? -1 : x > y ? 1 : 0;
}

static void experiment_mad(const Corpus *c) {
    printf("\n=== Experiment 4: per-read MAD noise adaptation ===\n");
    uint64_t N = c->total_samples;
    int nr = c->n_reads;
    int32_t *mad = malloc(sizeof(int32_t) * nr);
    // per-read residual buffers for Rice and table tests
    double rice_bits_total = 0, rice_global_bits = 0;
    // global Rice k histogram over all residuals
    uint32_t *glob_hist = calloc(65536, sizeof(uint32_t));
    uint64_t *glob_u = malloc(sizeof(uint64_t) * N);
    uint64_t gu = 0;
    // per-read residual arrays (pointers into g_ri)
    for (int r = 0; r < nr; r++) {
        uint32_t n = c->n[r];
        uint64_t o = g_off[r];
        if (n == 0) { mad[r] = 0; continue; }
        int32_t *tmp = malloc(sizeof(int32_t) * n);
        for (uint32_t i = 0; i < n; i++) {
            int32_t ri = g_ri[o + i];
            tmp[i] = ri < 0 ? -ri : ri;
            uint32_t u = (uint32_t)((ri << 1) ^ (ri >> 31));
            glob_u[gu++] = u;
            glob_hist[u >> 3 < 65535 ? u >> 3 : 65535]++;
        }
        qsort(tmp, n, sizeof(int32_t), cmp_i32);
        mad[r] = tmp[n / 2];
        free(tmp);
    }
    // global Rice k: choose k minimizing exact bits with escape q>=32, 17-bit raw
    int best_k = 0; double best_cost = 1e30;
    for (int k = 0; k <= 16; k++) {
        double cost = 0;
        for (uint64_t i = 0; i < gu; i++) {
            uint64_t u = glob_u[i];
            uint64_t q = u >> k;
            if (q >= 32) cost += 32 + 1 + 17;
            else cost += (double)q + 1 + k;
        }
        if (cost < best_cost) { best_cost = cost; best_k = k; }
    }
    rice_global_bits = best_cost;
    // per-read Rice k
    uint64_t per_read_k_bits = 0;
    int khist[17]; memset(khist, 0, sizeof(khist));
    for (int r = 0; r < nr; r++) {
        uint32_t n = c->n[r];
        if (n == 0) continue;
        uint64_t o = g_off[r];
        int bk = 0; double bc = 1e30;
        for (int k = 0; k <= 16; k++) {
            double cost = 0;
            for (uint32_t i = 0; i < n; i++) {
                int32_t ri = g_ri[o + i];
                uint32_t u = (uint32_t)((ri << 1) ^ (ri >> 31));
                uint64_t q = u >> k;
                if (q >= 32) cost += 32 + 1 + 17;
                else cost += (double)q + 1 + k;
            }
            if (cost < bc) { bc = cost; bk = k; }
        }
        per_read_k_bits += (uint64_t)bc + 4; // 4-bit k id per read
        khist[bk]++;
    }
    printf("Rice: global k=%d -> %.4f bits/sample; per-read k -> %.4f bits/sample (+4b/read), k hist:",
           best_k, rice_global_bits / (double)N, (double)per_read_k_bits / (double)N);
    for (int k = 0; k <= 16; k++) if (khist[k]) printf(" k%d:%d", k, khist[k]);
    printf("\n");
    // per-read MAD distribution
    int32_t *ms = malloc(sizeof(int32_t) * nr);
    memcpy(ms, mad, sizeof(int32_t) * nr);
    qsort(ms, nr, sizeof(int32_t), cmp_i32);
    printf("per-read MAD(|ri|): p10=%d p25=%d p50=%d p75=%d p90=%d min=%d max=%d\n",
           ms[nr / 10], ms[nr / 4], ms[nr / 2], ms[3 * nr / 4], ms[9 * nr / 10], ms[0], ms[nr - 1]);
    // per-read rANS table from MAD bucket: K=8 tables trained on MAD octiles, cross-entropy per read
    // Use 144-symbol alphabet of Signal A (sym_of), no context (per-read table only).
    int K = 8;
    uint32_t *tab_cnt = calloc((size_t)K * NSYM, sizeof(uint32_t));
    uint64_t *tab_tot = calloc(K, sizeof(uint64_t));
    int *rbucket = malloc(sizeof(int) * nr);
    // assign MAD buckets by octile
    for (int r = 0; r < nr; r++) {
        int b = 0;
        while (b < K - 1 && mad[r] > ms[(b + 1) * nr / K]) b++;
        rbucket[r] = b;
    }
    for (int r = 0; r < nr; r++) {
        uint32_t n = c->n[r];
        uint64_t o = g_off[r];
        int b = rbucket[r];
        for (uint32_t i = 0; i < n; i++) {
            uint64_t pk = sym_of(g_ri[o + i]);
            tab_cnt[(size_t)b * NSYM + (pk & 255)]++;
            tab_tot[b]++;
        }
    }
    // quantize each table to 12 bits, compute cross-entropy on its own bucket reads + extra bits
    double per_read_tab_bits = 0, tab_bytes = 0;
    uint32_t *freq = calloc((size_t)K * NSYM, sizeof(uint32_t));
    for (int b = 0; b < K; b++) {
        uint64_t total = tab_tot[b];
        if (!total) continue;
        int nz = 0;
        for (int s = 0; s < NSYM; s++) if (tab_cnt[(size_t)b * NSYM + s]) nz++;
        uint64_t T = 4096, R = T - (uint64_t)nz, sum = 0;
        uint64_t *rem = calloc(NSYM, sizeof(uint64_t));
        for (int s = 0; s < NSYM; s++) {
            uint32_t cnt = tab_cnt[(size_t)b * NSYM + s];
            if (cnt) {
                uint64_t prod = (uint64_t)cnt * R;
                uint64_t fl = prod / total;
                freq[(size_t)b * NSYM + s] = (uint32_t)(1 + fl);
                rem[s] = prod - fl * total;
                sum += 1 + fl;
            }
        }
        uint64_t left = T - sum;
        while (left > 0) {
            int best = -1; uint64_t bv = 0;
            for (int s = 0; s < NSYM; s++) if (tab_cnt[(size_t)b * NSYM + s] && rem[s] > bv) { bv = rem[s]; best = s; }
            if (best < 0) break;
            freq[(size_t)b * NSYM + best]++;
            rem[best] = 0;
            left--;
        }
        free(rem);
        for (int s = 0; s < NSYM; s++) if (freq[(size_t)b * NSYM + s]) tab_bytes += freq[(size_t)b * NSYM + s] >= 255 ? 3 : 1;
        tab_bytes += 18;
    }
    uint64_t extra_bits = 0;
    for (int r = 0; r < nr; r++) {
        uint32_t n = c->n[r];
        uint64_t o = g_off[r];
        int b = rbucket[r];
        for (uint32_t i = 0; i < n; i++) {
            uint64_t pk = sym_of(g_ri[o + i]);
            uint32_t sym = (uint32_t)(pk & 255);
            uint32_t eb = (uint32_t)((pk >> 8) & 255);
            extra_bits += eb;
            uint32_t f = freq[(size_t)b * NSYM + sym];
            if (f) per_read_tab_bits += -log2((double)f / 4096.0);
            else per_read_tab_bits += 20.0; // unseen symbol penalty
        }
    }
    double total_bits = per_read_tab_bits + (double)extra_bits + (double)tab_bytes * 8.0 + (double)nr * 3.0;
    printf("per-read rANS table (K=%d MAD buckets, 144 sym): %.4f bits/sample (table %.0f B, id 3b/read)\n",
           K, total_bits / (double)N, tab_bytes);
    // per-read own table (upper bound, table cost included)
    double own_bits = 0, own_tab_bytes = 0;
    for (int r = 0; r < nr; r++) {
        uint32_t n = c->n[r];
        if (n == 0) continue;
        uint64_t o = g_off[r];
        uint32_t cnt[NSYM]; memset(cnt, 0, sizeof(cnt));
        for (uint32_t i = 0; i < n; i++) {
            uint64_t pk = sym_of(g_ri[o + i]);
            cnt[pk & 255]++;
        }
        double tb = 0;
        own_bits += rans_ctx_cost(cnt, NSYM, 12, &tb);
        own_tab_bytes += tb;
    }
    own_bits += (double)extra_bits;
    printf("per-read own rANS table (upper bound): %.4f bits/sample payload + %.0f B tables = %.4f bits/sample\n",
           own_bits / (double)N, own_tab_bytes, (own_bits + own_tab_bytes * 8.0) / (double)N);
    free(mad); free(glob_hist); free(glob_u); free(ms); free(tab_cnt); free(tab_tot); free(rbucket); free(freq);
}

// ---------- Physical floor ----------
static void floor_measure(const Corpus *c) {
    printf("\n=== Physical floor: noise entropy + step cost ===\n");
    uint64_t N = c->total_samples;
    // 1) Flat windows: window length 8, range <= 45
    uint64_t flat_n = 0, flat_w = 0;
    double sum2 = 0;
    uint32_t *h2 = calloc(65536, sizeof(uint32_t));
    uint64_t h2n = 0;
    for (int r = 0; r < c->n_reads; r++) {
        uint32_t n = c->n[r];
        const int16_t *s = c->sig[r];
        for (uint32_t i = 0; i + 8 <= n; i += 8) {
            int mn = s[i], mx = s[i];
            for (int k = 1; k < 8; k++) { if (s[i + k] < mn) mn = s[i + k]; if (s[i + k] > mx) mx = s[i + k]; }
            if (mx - mn <= 45) {
                flat_w++;
                double mean = 0;
                for (int k = 0; k < 8; k++) mean += s[i + k];
                mean /= 8.0;
                for (int k = 0; k < 8; k++) {
                    double d = s[i + k] - mean;
                    sum2 += d * d;
                    flat_n++;
                    int idx = (int)lrint(d * 8.0) + 32768;
                    if (idx < 0) idx = 0;
                    if (idx >= 65536) idx = 65535;
                    h2[idx]++;
                    h2n++;
                }
            }
        }
    }
    double sigma_flat = sqrt(sum2 / (double)flat_n);
    double h_flat = entropy_counts(h2, 65536, h2n) - log2(8.0); // quantized at 1/8
    printf("flat windows (L=8, range<=45): windows=%llu samples=%llu (%.4f of N) sigma=%.3f H_noise=%.4f bits/sample (Gaussian %.4f)\n",
           (unsigned long long)flat_w, (unsigned long long)flat_n, (double)flat_n / (double)N, sigma_flat, h_flat, 0.5 * log2(2 * M_PI * M_E * sigma_flat * sigma_flat));
    // 2) local 64-window highpass sigma: d2 = x[i] - (x[i-1]+x[i+1])/2, sigma = sqrt(mean d2^2 / 1.5)
    double log2sig_sum = 0; uint64_t nwin = 0;
    double sig_all_sum2 = 0; uint64_t sig_all_n = 0;
    for (int r = 0; r < c->n_reads; r++) {
        uint32_t n = c->n[r];
        const int16_t *s = c->sig[r];
        for (uint32_t i = 1; i + 1 < n; i++) {
            double d2 = (double)s[i] - 0.5 * ((double)s[i - 1] + (double)s[i + 1]);
            sig_all_sum2 += d2 * d2;
            sig_all_n++;
        }
        for (uint32_t i = 32; i + 32 < n; i += 64) {
            double ss = 0;
            for (int k = -32; k < 32; k++) {
                uint32_t j = i + k;
                double d2 = (double)s[j] - 0.5 * ((double)s[j - 1] + (double)s[j + 1]);
                ss += d2 * d2;
            }
            double sig = sqrt(ss / 64.0 / 1.5);
            if (sig < 1) sig = 1;
            log2sig_sum += log2(sig);
            nwin++;
        }
    }
    double sig_all = sqrt(sig_all_sum2 / (double)sig_all_n / 1.5);
    double mean_log2sig = log2sig_sum / (double)nwin;
    double h_local = 0.5 * log2(2 * M_PI * M_E) + mean_log2sig;
    printf("local 64-window highpass: mean log2 sigma=%.4f -> avg Gaussian H=%.4f bits/sample; all-sample highpass sigma=%.3f H=%.4f\n",
           mean_log2sig, h_local, sig_all, 0.5 * log2(2 * M_PI * M_E * sig_all * sig_all));
    // 3) step cost: robust detector T=45, 2-sample confirm, running-mean level (window 16)
    int Ts[] = {45, 60, 80};
    for (int ti = 0; ti < 3; ti++) {
        int T = Ts[ti];
        uint64_t steps = 0, total = 0;
        uint32_t mcnt[2] = {0, 0};
        int32_t *deltas = malloc(sizeof(int32_t) * N);
        uint64_t nd = 0;
        for (int r = 0; r < c->n_reads; r++) {
            uint32_t n = c->n[r];
            const int16_t *s = c->sig[r];
            if (n == 0) continue;
            double level = s[0];
            int cnt = 1;
            for (uint32_t i = 1; i < n; i++) {
                double d = (double)s[i] - level;
                int edge = (d > T || d < -T);
                if (edge && i + 1 < n) {
                    double d2 = (double)s[i + 1] - level;
                    if (d2 <= T && d2 >= -T) edge = 0;
                }
                total++;
                if (edge) {
                    steps++;
                    mcnt[1]++;
                    deltas[nd++] = (int32_t)lrint(d);
                    level = s[i];
                    cnt = 1;
                } else {
                    mcnt[0]++;
                    if (cnt < 16) cnt++;
                    level += ((double)s[i] - level) / cnt;
                }
            }
        }
        double hm = entropy_counts(mcnt, 2, total);
        double hd = hist_entropy_i32(deltas, nd, -8192, 8191);
        double rate = (double)steps / (double)total;
        printf("step detector T=%d: rate=%.4f Hmask=%.4f Hdelta=%.4f -> step cost %.4f bits/sample\n",
               T, rate, hm, hd, hm + rate * hd);
        free(deltas);
    }
    free(h2);
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c = load_ontr(path);
    printf("corpus: reads=%d samples=%llu\n", c.n_reads, (unsigned long long)c.total_samples);
    run_baseline(&c);
    int quick = argc > 2 && strcmp(argv[2], "quick") == 0;
    if (!quick) experiment_edge(&c);
    experiment_lpc(&c);
    experiment_bitplane(&c);
    experiment_mad(&c);
    floor_measure(&c);
    return 0;
}
