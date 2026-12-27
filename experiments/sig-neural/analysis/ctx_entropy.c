// Conditional entropy of SCM1 residual symbols under richer contexts.
#include "scm_pred.h"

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

static inline uint32_t b_abs(int32_t a, const int32_t *th, int n) {
    for (int i = 0; i < n; i++) if (a < th[i]) return i;
    return n;
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    Corpus c = load_corpus(path);
    size_t cap = c.total;
    int16_t *res = malloc(sizeof(int16_t) * cap);
    uint8_t *sym = malloc(cap);
    uint32_t *ctx0 = malloc(sizeof(uint32_t) * cap);
    uint8_t *age = malloc(cap), *volq = malloc(cap), *volf = malloc(cap), *vols = malloc(cap);
    uint8_t *prev2 = malloc(cap), *ps2 = malloc(cap), *readb = malloc(cap), *sqb = malloc(cap);
    uint8_t *lvl = malloc(cap), *tsince = malloc(cap), *sign2 = malloc(cap), *sum2 = malloc(cap);
    uint8_t *run = malloc(cap), *lvar = malloc(cap), *max4 = malloc(cap), *mean4 = malloc(cap);
    uint8_t *readid = malloc(cap);
    size_t pos = 0;
    for (uint64_t r = 0; r < c.n_reads; r++) {
        const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
        ReadSigma rs = read_sigma(s, n);
        SPred p = pred_init(s[0], rs.sq, rs.mean, rs.stdq);
        int32_t r1 = 0, r2 = 0, r3 = 0, r4 = 0;
        int32_t vq = 0, vf = 0, vs = 0;
        int32_t since = 1000, runlen = 0, lastsign = 0;
        int32_t hist[8] = {0};
        for (uint32_t i = 1; i < n; i++) {
            int32_t x = s[i];
            int32_t ri = x - pred_round(&p);
            uint32_t cx = ctx_of(&p);
            res[pos] = (int16_t)ri; sym[pos] = (uint8_t)sym_of(ri); ctx0[pos] = cx;
            age[pos] = (uint8_t)(p.age < 63 ? p.age : 63);
            volq[pos] = (uint8_t)b_abs(vq, (int32_t[]){20,32,48,72,112,180}, 6);
            volf[pos] = (uint8_t)b_abs(vf, (int32_t[]){16,24,36,54,80,120,180}, 7);
            vols[pos] = (uint8_t)b_abs(vs, (int32_t[]){16,24,36,54,80,120,180}, 7);
            int32_t a2 = r2 < 0 ? -r2 : r2;
            prev2[pos] = (uint8_t)b_abs(a2, (int32_t[]){6,12,24,48}, 4);
            ps2[pos] = (uint8_t)(r2 < 0 ? 1 : 0);
            readb[pos] = (uint8_t)(rs.stdq < 10 ? 0 : rs.stdq < 12 ? 1 : rs.stdq < 14 ? 2 : rs.stdq < 16 ? 3 : rs.stdq < 18 ? 4 : 5);
            sqb[pos] = (uint8_t)(rs.sq < 42 ? 0 : rs.sq < 46 ? 1 : rs.sq < 50 ? 2 : rs.sq < 54 ? 3 : rs.sq < 58 ? 4 : rs.sq < 62 ? 5 : 6);
            int32_t d = (p.level >> 8) - p.mean;
            lvl[pos] = (uint8_t)b_abs(d, (int32_t[]){-64,-32,-16,-8,0,8,16,32,64,128}, 10);
            tsince[pos] = (uint8_t)(since < 1 ? 0 : since < 2 ? 1 : since < 4 ? 2 : since < 8 ? 3 : since < 16 ? 4 : since < 32 ? 5 : since < 64 ? 6 : 7);
            sign2[pos] = (uint8_t)((r1 < 0 ? 1 : 0) * 2 + (r2 < 0 ? 1 : 0));
            int32_t s2 = r1 + r2;
            sum2[pos] = (uint8_t)b_abs(s2 < 0 ? -s2 : s2, (int32_t[]){8,16,32,64,128}, 5);
            run[pos] = (uint8_t)(runlen < 1 ? 0 : runlen < 2 ? 1 : runlen < 3 ? 2 : runlen < 5 ? 3 : runlen < 9 ? 4 : 5);
            int32_t m4 = 0; for (int k = 0; k < 4; k++) { int32_t a = hist[k] < 0 ? -hist[k] : hist[k]; if (a > m4) m4 = a; }
            max4[pos] = (uint8_t)b_abs(m4, (int32_t[]){8,16,32,64,128}, 5);
            int32_t sm4 = (hist[0]+hist[1]+hist[2]+hist[3]) / 4;
            mean4[pos] = (uint8_t)b_abs(sm4 < 0 ? -sm4 : sm4, (int32_t[]){4,8,16,32,64}, 5);
            int32_t vv = 0; for (int k = 0; k < 8; k++) { int32_t a = hist[k]; vv += a * a; }
            lvar[pos] = (uint8_t)b_abs(vv / 8, (int32_t[]){64,144,256,400,625,900,1600}, 7);
            readid[pos] = (uint8_t)(r < 255 ? r : 255);
            // update
            pred_update(&p, x, ri);
            int32_t a = ri < 0 ? -ri : ri;
            vq = (vq * 9 + a * 4 + 5) / 10;
            vf = (vf * 3 + a + 2) / 4;
            vs = (vs * 31 + a + 16) / 32;
            if (a > 48) since = 0; else if (since < 1000) since++;
            int32_t sg = ri < 0 ? -1 : 1;
            if (sg == lastsign) runlen++; else { runlen = 1; lastsign = sg; }
            r4 = r3; r3 = r2; r2 = r1; r1 = ri;
            for (int k = 7; k > 0; k--) hist[k] = hist[k-1];
            hist[0] = ri;
            pos++;
        }
    }
    size_t N = pos;
    printf("N=%zu\n", N);
    printf("base H(sym|ctx1080) = %.4f\n", cond_H(ctx0, sym, N, 1080));
    #define TEST(name, arr, nb) do { \
        uint32_t *cx = malloc(sizeof(uint32_t) * N); \
        for (size_t i = 0; i < N; i++) cx[i] = ctx0[i] * (nb) + (arr)[i]; \
        printf("%-28s H = %.4f  (delta %.4f)\n", name, cond_H(cx, sym, N, 1080 * (nb)), cond_H(cx, sym, N, 1080 * (nb)) - 5.4001); \
        free(cx); } while (0)
    TEST("ctx + volq7", volq, 7);
    TEST("ctx + volf8", volf, 8);
    TEST("ctx + vols8", vols, 8);
    TEST("ctx + prev2_5", prev2, 5);
    TEST("ctx + ps2_2", ps2, 2);
    TEST("ctx + read_stdq6", readb, 6);
    TEST("ctx + sq7", sqb, 7);
    TEST("ctx + lvl10", lvl, 10);
    TEST("ctx + tsince8", tsince, 8);
    TEST("ctx + sign2_4", sign2, 4);
    TEST("ctx + sum2_6", sum2, 6);
    TEST("ctx + run6", run, 6);
    TEST("ctx + max4_6", max4, 6);
    TEST("ctx + mean4_6", mean4, 6);
    TEST("ctx + lvar8", lvar, 8);
    TEST("ctx + age64", age, 64);
    TEST("ctx + readid", readid, 256);
    // combinations
    {
        uint32_t *cx = malloc(sizeof(uint32_t) * N);
        for (size_t i = 0; i < N; i++) cx[i] = (ctx0[i] * 8 + volf[i]) * 64 + age[i];
        printf("ctx+volf8+age64 H = %.4f\n", cond_H(cx, sym, N, 1080 * 8 * 64));
        for (size_t i = 0; i < N; i++) cx[i] = (ctx0[i] * 8 + volf[i]) * 6 + readb[i];
        printf("ctx+volf8+readstdq6 H = %.4f\n", cond_H(cx, sym, N, 1080 * 8 * 6));
        for (size_t i = 0; i < N; i++) cx[i] = (ctx0[i] * 8 + volf[i]) * 5 + prev2[i];
        printf("ctx+volf8+prev2_5 H = %.4f\n", cond_H(cx, sym, N, 1080 * 8 * 5));
        for (size_t i = 0; i < N; i++) cx[i] = (ctx0[i] * 8 + volf[i]) * 6 + max4[i];
        printf("ctx+volf8+max4_6 H = %.4f\n", cond_H(cx, sym, N, 1080 * 8 * 6));
        for (size_t i = 0; i < N; i++) cx[i] = (ctx0[i] * 8 + volf[i]) * 6 + run[i];
        printf("ctx+volf8+run6 H = %.4f\n", cond_H(cx, sym, N, 1080 * 8 * 6));
        free(cx);
    }
    return 0;
}
