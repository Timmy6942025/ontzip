// Bounds v2: pre-decode state contexts (no leakage), AR correction, adaptive coding estimates.
// Build: clang -O3 -o bounds2 bounds2.c -lm
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

static uint8_t *read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)n); if (fread(b, 1, (size_t)n, f) != (size_t)n) exit(1);
    fclose(f); *out_len = (size_t)n; return b;
}
typedef struct { int16_t *s; uint32_t n; } Read;
#define MAXV 65536
static double entropy_i32(const int32_t *v, size_t n) {
    static uint32_t cnt[MAXV]; memset(cnt, 0, sizeof(cnt));
    for (size_t i = 0; i < n; i++) { int32_t x = v[i] + 32768; if (x < 0) x = 0; if (x >= MAXV) x = MAXV - 1; cnt[x]++; }
    double h = 0;
    for (int i = 0; i < MAXV; i++) if (cnt[i]) { double p = (double)cnt[i] / n; h -= p * log2(p); }
    return h;
}
static double cond_entropy(const int32_t *v, const int32_t *ctx, size_t n, int nctx) {
    uint32_t *cnt = malloc(sizeof(uint32_t) * (size_t)nctx * MAXV); uint32_t *tot = malloc(sizeof(uint32_t) * nctx);
    memset(cnt, 0, sizeof(uint32_t) * (size_t)nctx * MAXV); memset(tot, 0, sizeof(uint32_t) * nctx);
    for (size_t i = 0; i < n; i++) {
        int c = ctx[i]; if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        int32_t x = v[i] + 32768; if (x < 0) x = 0; if (x >= MAXV) x = MAXV - 1;
        cnt[(size_t)c * MAXV + x]++; tot[c]++;
    }
    double h = 0;
    for (int c = 0; c < nctx; c++) if (tot[c]) {
        double hc = 0;
        for (int i = 0; i < MAXV; i++) if (cnt[(size_t)c * MAXV + i]) { double p = (double)cnt[(size_t)c * MAXV + i] / tot[c]; hc -= p * log2(p); }
        h += hc * tot[c];
    }
    free(cnt); free(tot);
    return h / n;
}
typedef struct {
    int32_t res;
    int32_t dwell_pre;
    int32_t prev_res;
    int32_t vol_pre_q;   // EWMA |res| * 4 before update
    int32_t s_q;         // sqrt(S) * 4 quantized (prediction std before seeing x)
    int32_t p00_q;       // sqrt(p00_p) * 4
    int32_t step_pre;    // previous sample was step
} Sample;

static void pred_soft(const int16_t *s, uint32_t n, Sample *out,
                      double ql, double qs, double R, double hazard, double jump_var, int use_slope, double ar) {
    double lvl = s[0], slp = 0.0;
    double p00 = R, p01 = 0.0, p11 = qs;
    int dwell = 0; int prev_res = 0; double vol = 0.0; int step_pre = 0;
    for (uint32_t i = 0; i < n; i++) {
        double x = s[i];
        double lvl_p = lvl + (use_slope ? slp : 0.0) + ar * prev_res;
        double p00_p = p00 + 2.0 * p01 + p11 + ql;
        double p01_p = p01 + p11;
        double p11_p = p11 + qs;
        double r = x - lvl_p;
        int32_t ri = (int32_t)llround(r);
        double S = p00_p + R;
        out[i].res = ri;
        out[i].dwell_pre = dwell;
        out[i].prev_res = prev_res;
        out[i].vol_pre_q = (int32_t)(vol * 4.0);
        out[i].s_q = (int32_t)(sqrt(S) * 4.0);
        out[i].p00_q = (int32_t)(sqrt(p00_p) * 4.0);
        out[i].step_pre = step_pre;
        double l_no = exp(-0.5 * r * r / S) / sqrt(S);
        double S_st = R + jump_var;
        double l_st = exp(-0.5 * r * r / S_st) / sqrt(S_st);
        double w_st = hazard * l_st / ((1.0 - hazard) * l_no + hazard * l_st + 1e-300);
        double k0 = p00_p / S, k1 = p01_p / S;
        double lvl_no = lvl_p + k0 * r;
        double slp_no = (use_slope ? slp : 0.0) + k1 * r;
        double n00 = (1.0 - k0) * p00_p;
        double n01 = (1.0 - k0) * p01_p;
        double n11 = p11_p - k1 * p01_p;
        double lvl_st = x, slp_st = 0.0;
        double s00 = R, s01 = 0.0, s11 = qs;
        lvl = (1.0 - w_st) * lvl_no + w_st * lvl_st;
        slp = (1.0 - w_st) * slp_no + w_st * slp_st;
        double d0n = lvl_no - lvl, d1n = slp_no - slp;
        double d0s = lvl_st - lvl, d1s = slp_st - slp;
        p00 = (1.0 - w_st) * (n00 + d0n * d0n) + w_st * (s00 + d0s * d0s);
        p01 = (1.0 - w_st) * (n01 + d0n * d1n) + w_st * (s01 + d0s * d1s);
        p11 = (1.0 - w_st) * (n11 + d1n * d1n) + w_st * (s11 + d1s * d1s);
        step_pre = w_st > 0.5 ? 1 : 0;
        if (step_pre) dwell = 0; else dwell++;
        vol = 0.9 * vol + 0.1 * fabs(r);
        prev_res = ri;
    }
}
static int bucket_abs(int32_t r, int nb) {
    int a = r < 0 ? -r : r;
    static const int th[16] = {0,1,2,3,5,8,12,18,27,40,60,90,135,200,300,100000};
    int b = 0; while (b < nb - 1 && a >= th[b+1]) b++;
    return b;
}
static int bucket_dwell(int d) {
    if (d < 1) return 0; if (d < 2) return 1; if (d < 4) return 2; if (d < 8) return 3;
    if (d < 16) return 4; if (d < 32) return 5; if (d < 64) return 6; if (d < 128) return 7; return 8;
}
static int bucket_sigma(double sig) {
    if (sig < 10.5) return 0; if (sig < 11.5) return 1; if (sig < 12.5) return 2; if (sig < 14.0) return 3; return 4;
}
static int bucket_vol(int v) {
    if (v < 20) return 0; if (v < 32) return 1; if (v < 48) return 2; if (v < 72) return 3; if (v < 112) return 4; if (v < 180) return 5; return 6;
}
static int bucket_s(int q) { // q = sqrt(S)*4
    if (q < 40) return 0; if (q < 48) return 1; if (q < 56) return 2; if (q < 64) return 3; if (q < 72) return 4;
    if (q < 84) return 5; if (q < 100) return 6; if (q < 128) return 7; if (q < 180) return 8; return 9;
}
static int bucket_p00(int q) {
    if (q < 4) return 0; if (q < 8) return 1; if (q < 12) return 2; if (q < 16) return 3; if (q < 24) return 4; if (q < 40) return 5; return 6;
}
typedef struct { uint16_t p; } BinModel;
static double sim_binary_bits(const uint8_t *bits, const int32_t *ctx, size_t n, int nctx, int rate, int init_p) {
    BinModel *m = malloc(sizeof(BinModel) * nctx);
    for (int i = 0; i < nctx; i++) m[i].p = (uint16_t)init_p;
    double cost = 0.0;
    for (size_t i = 0; i < n; i++) {
        int c = ctx[i]; if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        int p = m[c].p; if (p < 1) p = 1; if (p > 4095) p = 4095;
        int b = bits[i];
        double prob = b ? (double)p / 4096.0 : 1.0 - (double)p / 4096.0;
        cost -= log2(prob);
        int target = b ? 4096 : 0;
        m[c].p = (uint16_t)(p + ((target - p) >> rate));
    }
    free(m);
    return cost;
}
static double sim_multisym(const int32_t *sym, const int32_t *ctx, size_t n, int nctx, int A, int limit, int inc) {
    uint16_t *f = malloc(sizeof(uint16_t) * (size_t)nctx * A);
    uint32_t *tot = malloc(sizeof(uint32_t) * nctx);
    for (size_t i = 0; i < (size_t)nctx * A; i++) f[i] = 1;
    for (int c = 0; c < nctx; c++) tot[c] = A;
    double cost = 0.0;
    for (size_t i = 0; i < n; i++) {
        int c = ctx[i]; if (c < 0) c = 0; if (c >= nctx) c = nctx - 1;
        int s = sym[i]; if (s < 0) s = 0; if (s >= A) s = A - 1;
        uint16_t *fc = f + (size_t)c * A;
        cost -= log2((double)fc[s] / (double)tot[c]);
        fc[s] += inc; tot[c] += inc;
        if (tot[c] >= (uint32_t)limit) {
            uint32_t t = 0;
            for (int j = 0; j < A; j++) { fc[j] = (fc[j] + 1) >> 1; t += fc[j]; }
            tot[c] = t;
        }
    }
    free(f); free(tot);
    return cost;
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    size_t len; uint8_t *buf = read_file(path, &len);
    uint64_t n_reads; memcpy(&n_reads, buf + 8, 8);
    size_t pos = 16;
    Read *reads = malloc(sizeof(Read) * n_reads);
    size_t total = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        pos += 16 + 34;
        uint32_t ns; memcpy(&ns, buf + pos, 4); pos += 4;
        reads[r].s = (int16_t *)(buf + pos); reads[r].n = ns; pos += (size_t)ns * 2; total += ns;
    }
    printf("reads=%llu samples=%zu\n", (unsigned long long)n_reads, total); fflush(stdout);
    Sample *smp = malloc(sizeof(Sample) * total);
    int32_t *res = malloc(sizeof(int32_t) * total);
    int32_t *ctx = malloc(sizeof(int32_t) * total);
    int32_t *sigq = malloc(sizeof(int32_t) * total);
    size_t k = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        int16_t *s = reads[r].s; uint32_t n = reads[r].n;
        double ad = 0; for (uint32_t i = 1; i < n; i++) ad += fabs((double)s[i] - s[i-1]);
        ad /= (n - 1);
        double sig = ad * 1.2533 / sqrt(2.0);
        pred_soft(s, n, smp + k, 4, 0.05, 64, 0.05, 400, 1, 0.0);
        int sq = bucket_sigma(sig);
        for (uint32_t i = 0; i < n; i++) { res[k+i] = smp[k+i].res; sigq[k+i] = sq; }
        k += n;
    }
    printf("soft H0=%.4f\n", entropy_i32(res, total)); fflush(stdout);
    // individual pre-state contexts
    {
        int32_t *tmp = malloc(sizeof(int32_t) * total);
        for (size_t i = 0; i < total; i++) tmp[i] = bucket_dwell(smp[i].dwell_pre);
        printf("H(res | dwell_pre)=%.4f\n", cond_entropy(res, tmp, total, 9)); fflush(stdout);
        for (size_t i = 0; i < total; i++) tmp[i] = bucket_s(smp[i].s_q);
        printf("H(res | sqrt(S)_pre)=%.4f\n", cond_entropy(res, tmp, total, 10)); fflush(stdout);
        for (size_t i = 0; i < total; i++) tmp[i] = bucket_p00(smp[i].p00_q);
        printf("H(res | sqrt(p00)_pre)=%.4f\n", cond_entropy(res, tmp, total, 7)); fflush(stdout);
        for (size_t i = 0; i < total; i++) tmp[i] = bucket_vol(smp[i].vol_pre_q);
        printf("H(res | vol_pre)=%.4f\n", cond_entropy(res, tmp, total, 7)); fflush(stdout);
        for (size_t i = 0; i < total; i++) tmp[i] = bucket_abs(smp[i].prev_res, 15);
        printf("H(res | prevres_bucket)=%.4f\n", cond_entropy(res, tmp, total, 15)); fflush(stdout);
        for (size_t i = 0; i < total; i++) tmp[i] = sigq[i];
        printf("H(res | sigma)=%.4f\n", cond_entropy(res, tmp, total, 5)); fflush(stdout);
        for (size_t i = 0; i < total; i++) tmp[i] = smp[i].step_pre;
        printf("H(res | step_pre)=%.4f\n", cond_entropy(res, tmp, total, 2)); fflush(stdout);
        free(tmp);
    }
    // combinations
    struct { const char *name; int nctx; } dummy;
    // (dwell_pre, prevres) = 9*15 = 135
    for (size_t i = 0; i < total; i++) ctx[i] = bucket_dwell(smp[i].dwell_pre) * 15 + bucket_abs(smp[i].prev_res, 15);
    printf("H(dwell_pre, prevres)=%.4f (135)\n", cond_entropy(res, ctx, total, 135)); fflush(stdout);
    // (sqrt(S), prevres) = 10*15 = 150
    for (size_t i = 0; i < total; i++) ctx[i] = bucket_s(smp[i].s_q) * 15 + bucket_abs(smp[i].prev_res, 15);
    printf("H(sqrt(S), prevres)=%.4f (150)\n", cond_entropy(res, ctx, total, 150)); fflush(stdout);
    // (sqrt(S), dwell_pre) = 10*9 = 90
    for (size_t i = 0; i < total; i++) ctx[i] = bucket_s(smp[i].s_q) * 9 + bucket_dwell(smp[i].dwell_pre);
    printf("H(sqrt(S), dwell_pre)=%.4f (90)\n", cond_entropy(res, ctx, total, 90)); fflush(stdout);
    // (sqrt(S), prevres, sigma) = 10*15*5 = 750
    for (size_t i = 0; i < total; i++) ctx[i] = (bucket_s(smp[i].s_q) * 15 + bucket_abs(smp[i].prev_res, 15)) * 5 + sigq[i];
    printf("H(sqrt(S), prevres, sigma)=%.4f (750)\n", cond_entropy(res, ctx, total, 750)); fflush(stdout);
    // (sqrt(S), vol_pre, prevres) = 10*7*15 = 1050
    for (size_t i = 0; i < total; i++) ctx[i] = (bucket_s(smp[i].s_q) * 7 + bucket_vol(smp[i].vol_pre_q)) * 15 + bucket_abs(smp[i].prev_res, 15);
    printf("H(sqrt(S), vol_pre, prevres)=%.4f (1050)\n", cond_entropy(res, ctx, total, 1050)); fflush(stdout);
    // (dwell_pre, vol_pre, prevres, sigma) = 9*7*15*5 = 4725
    for (size_t i = 0; i < total; i++) ctx[i] = ((bucket_dwell(smp[i].dwell_pre) * 7 + bucket_vol(smp[i].vol_pre_q)) * 15 + bucket_abs(smp[i].prev_res, 15)) * 5 + sigq[i];
    printf("H(dwell_pre, vol_pre, prevres, sigma)=%.4f (4725)\n", cond_entropy(res, ctx, total, 4725)); fflush(stdout);

    // AR correction test: rerun predictor with ar = 0.1, 0.15, 0.2
    for (int ai = 1; ai <= 3; ai++) {
        double ar = ai * 0.05;
        size_t kk = 0;
        for (uint64_t r = 0; r < n_reads; r++) { pred_soft(reads[r].s, reads[r].n, smp + kk, 4, 0.05, 64, 0.05, 400, 1, ar); for (uint32_t i = 0; i < reads[r].n; i++) res[kk+i] = smp[kk+i].res; kk += reads[r].n; }
        printf("soft+AR(%.2f) H0=%.4f\n", ar, entropy_i32(res, total)); fflush(stdout);
    }
    // restore ar=0
    k = 0;
    for (uint64_t r = 0; r < n_reads; r++) { pred_soft(reads[r].s, reads[r].n, smp + k, 4, 0.05, 64, 0.05, 400, 1, 0.0); for (uint32_t i = 0; i < reads[r].n; i++) res[k+i] = smp[k+i].res; k += reads[r].n; }

    // Bitplane with pre-state contexts
    int32_t *u = malloc(sizeof(int32_t) * total);
    for (size_t i = 0; i < total; i++) { int32_t r = res[i]; u[i] = (r << 1) ^ (r >> 31); }
    for (int kb = 2; kb <= 5; kb++) {
        int32_t *hi = malloc(sizeof(int32_t) * total);
        for (size_t i = 0; i < total; i++) hi[i] = u[i] >> kb;
        for (size_t i = 0; i < total; i++) ctx[i] = (bucket_s(smp[i].s_q) * 15 + bucket_abs(smp[i].prev_res, 15)) * 5 + sigq[i];
        double hc = cond_entropy(hi, ctx, total, 10*15*5);
        printf("bitplane k=%d: H(u>>k | sqrtS,prev,sigma)=%.4f + k = %.4f bits\n", kb, hc, hc + kb); fflush(stdout);
        free(hi);
    }
    // Adaptive binary unary-len+mantissa with pre-state contexts
    {
        size_t cap = total * 20;
        uint8_t *bits = malloc(cap);
        int32_t *bctx = malloc(sizeof(int32_t) * cap);
        size_t t = 0;
        for (size_t i = 0; i < total; i++) {
            uint32_t v = (uint32_t)u[i];
            int pb = bucket_abs(smp[i].prev_res, 15);
            int sb = bucket_s(smp[i].s_q);
            int len = 0; uint32_t tmp = v; while (tmp) { len++; tmp >>= 1; }
            for (int j = 0; j < len && j < 15; j++) { bits[t] = 1; bctx[t] = (j * 15 + pb) * 10 + sb; t++; }
            if (len < 15) { bits[t] = 0; bctx[t] = (len * 15 + pb) * 10 + sb; t++; }
            for (int j = len - 2; j >= 0; j--) {
                int b = (v >> j) & 1;
                bits[t] = (uint8_t)b;
                bctx[t] = (16 + (len - 2 - j)) * 15 * 10 + pb * 10 + sb;
                t++;
            }
        }
        double ab = sim_binary_bits(bits, bctx, t, 32 * 15 * 10, 5, 2048);
        printf("adaptive binary unary-len+mantissa ctx(prevbucket,sqrtS): %.4f bits/sample (avg bits %.2f)\n", ab / total, (double)t / total); fflush(stdout);
        free(bits); free(bctx);
    }
    // Adaptive multisym with pre-state contexts + low k bits
    for (int kb = 2; kb <= 5; kb++) {
        int A = 64;
        int32_t *sym = malloc(sizeof(int32_t) * total);
        int32_t *sctx = malloc(sizeof(int32_t) * total);
        size_t esc = 0;
        for (size_t i = 0; i < total; i++) {
            int pb = bucket_abs(smp[i].prev_res, 15);
            int sb = bucket_s(smp[i].s_q);
            sctx[i] = (sb * 15 + pb) * 5 + sigq[i];
            uint32_t b = u[i] >> kb;
            if (b >= (uint32_t)(A - 1)) { sym[i] = A - 1; esc++; } else sym[i] = (int32_t)b;
        }
        double ab = sim_multisym(sym, sctx, total, 10*15*5, A, 4096, 1);
        double extra = (double)esc * (16.0 - kb);
        printf("adaptive multisym k=%d A=%d ctx(sqrtS,prev,sigma): %.4f + esc %.4f + low %d = %.4f bits/sample (esc %zu)\n", kb, A, ab/total, extra/total, kb, (ab+extra)/total + kb, esc); fflush(stdout);
        free(sym); free(sctx);
    }
    return 0;
}
