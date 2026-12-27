// Generate extended causal features + SCM1 residual symbols for neural training.
#include "scm_pred.h"

#define NF 85

static inline float clipf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

static void write_file(const char *path, const void *data, size_t bytes) {
    FILE *f = fopen(path, "wb"); if (!f) { perror(path); exit(1); }
    if (fwrite(data, 1, bytes, f) != bytes) { perror("write"); exit(1); }
    fclose(f);
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "/Users/Timothy/ontzip/corpora/signal_subset.ontr";
    const char *prefix = argc > 2 ? argv[2] : "/tmp/sig_neural/train";
    int r0 = argc > 3 ? atoi(argv[3]) : 0;
    int r1 = argc > 4 ? atoi(argv[4]) : 40;
    Corpus c = load_corpus(path);
    if (r1 > (int)c.n_reads) r1 = (int)c.n_reads;
    size_t cap = 0;
    for (int r = r0; r < r1; r++) cap += c.lens[r] > 1 ? c.lens[r] - 1 : 0;
    float *feat = malloc(sizeof(float) * cap * NF);
    uint8_t *sym = malloc(cap), *psym = malloc(cap);
    int16_t *res = malloc(sizeof(int16_t) * cap);
    uint16_t *ctx = malloc(sizeof(uint16_t) * cap);
    size_t pos = 0;
    for (int r = r0; r < r1; r++) {
        const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
        if (n <= 1) continue;
        ReadSigma rs = read_sigma(s, n);
        SPred p = pred_init(s[0], rs.sq, rs.mean, rs.stdq);
        int32_t rh[16] = {0}, xh[16];
        for (int k = 0; k < 16; k++) xh[k] = s[0];
        int32_t vq = 0, vf = 0, vs = 0, vvf = 0;
        int32_t since48 = 1000, since32 = 1000, since64 = 1000, since96 = 1000;
        int32_t runlen = 0, lastsign = 0;
        double ema_f = s[0], ema_m = s[0], ema_s = s[0];
        uint8_t prev_sy = 0;
        for (uint32_t i = 1; i < n; i++) {
            int32_t x = s[i];
            int32_t pred = pred_round(&p);
            int32_t ri = x - pred;
            uint32_t sy = sym_of(ri);
            float *f = &feat[pos * NF];
            double lvl = (double)(p.level >> 8);
            double dn = ((lvl - p.mean) * 16.0 * p.inv_std) / 1048576.0;
            int fi = 0;
            f[fi++] = clipf((float)((lvl - p.mean) / 64.0), -8, 8);
            for (int k = 0; k < 16; k++) f[fi++] = clipf(rh[k] / 64.0f, -8, 8);
            f[fi++] = (float)(log2(p.age + 1.0) / 6.0);
            f[fi++] = p.sq / 64.0f;
            f[fi++] = rs.stdq / 128.0f;
            f[fi++] = clipf(vq / 64.0f, 0, 8);
            f[fi++] = clipf(vf / 64.0f, 0, 8);
            f[fi++] = clipf(vs / 64.0f, 0, 8);
            f[fi++] = clipf(vvf / 64.0f, 0, 8);
            f[fi++] = clipf((rh[0] < 0 ? -rh[0] : rh[0]) / 64.0f, 0, 8);
            f[fi++] = rh[0] < 0 ? 1.0f : 0.0f;
            f[fi++] = clipf((rh[0] - rh[1]) / 64.0f, -8, 8);
            for (int k = 0; k < 16; k++) f[fi++] = clipf((xh[k] - pred) / 64.0f, -8, 8);
            f[fi++] = clipf((rh[0] + rh[1] + rh[2] + rh[3]) / 256.0f, -8, 8);
            int32_t m4 = 0; for (int k = 0; k < 4; k++) { int32_t a = rh[k] < 0 ? -rh[k] : rh[k]; if (a > m4) m4 = a; }
            f[fi++] = clipf(m4 / 64.0f, 0, 8);
            double ms8 = 0, ms16 = 0, ms32 = 0;
            for (int k = 0; k < 8; k++) ms8 += (double)rh[k] * rh[k];
            for (int k = 0; k < 16; k++) ms16 += (double)rh[k] * rh[k];
            for (int k = 0; k < 16; k++) ms32 += (double)rh[k] * rh[k];
            f[fi++] = clipf((float)(sqrt(ms8 / 8.0) / 64.0), 0, 8);
            f[fi++] = clipf((float)(sqrt(ms16 / 16.0) / 64.0), 0, 8);
            f[fi++] = (float)(log2(since48 + 1.0) / 6.0);
            f[fi++] = (float)(log2(since32 + 1.0) / 6.0);
            f[fi++] = (float)(log2(since64 + 1.0) / 6.0);
            f[fi++] = (float)(log2(since96 + 1.0) / 6.0);
            f[fi++] = runlen / 8.0f;
            f[fi++] = clipf((float)(dn / 32.0), -2, 2);
            f[fi++] = p.T / 64.0f;
            f[fi++] = p.ramp / 32.0f;
            f[fi++] = p.kmult / 256.0f;
            for (int k = 0; k < 8; k++) f[fi++] = clipf((xh[k] - (float)ema_s) / 64.0f, -8, 8);
            f[fi++] = clipf(((float)ema_s - p.mean) / 64.0f, -8, 8);
            f[fi++] = clipf(((float)ema_f - pred) / 64.0f, -8, 8);
            f[fi++] = clipf(((float)ema_m - pred) / 64.0f, -8, 8);
            f[fi++] = clipf(((float)ema_s - pred) / 64.0f, -8, 8);
            f[fi++] = clipf((rh[0] * rh[1]) / 4096.0f, -8, 8);
            f[fi++] = clipf((float)((xh[0] - xh[1]) / 64.0), -8, 8);
            f[fi++] = clipf((float)((xh[0] - 2 * xh[1] + xh[2]) / 64.0), -8, 8);
            f[fi++] = (p.age == 0) ? 1.0f : 0.0f;
            // local counts of large residuals
            int c32 = 0, c64 = 0, c96 = 0;
            for (int k = 0; k < 16; k++) { int32_t a = rh[k] < 0 ? -rh[k] : rh[k]; if (a > 32) c32++; if (a > 64) c64++; if (a > 96) c96++; }
            f[fi++] = c32 / 16.0f; f[fi++] = c64 / 16.0f; f[fi++] = c96 / 16.0f;
            // SCM1 context components
            uint32_t agb = p.age < 1 ? 0 : p.age < 2 ? 1 : p.age < 3 ? 2 : p.age < 4 ? 3 : p.age < 8 ? 4 : p.age < 16 ? 5 : p.age < 32 ? 6 : p.age < 64 ? 7 : 8;
            int64_t dc = dn < -32 ? -32 : dn > 31 ? 31 : (int64_t)dn;
            uint32_t lvb = ST_LV_TAB[(dc + 32) & 63];
            int32_t pa = p.prev < 0 ? -p.prev : p.prev;
            uint32_t pab = pa < 6 ? 0 : pa < 12 ? 1 : pa < 24 ? 2 : pa < 48 ? 3 : 4;
            f[fi++] = agb / 8.0f; f[fi++] = lvb / 5.0f; f[fi++] = pab / 4.0f;
            f[fi++] = p.prev < 0 ? 1.0f : 0.0f; f[fi++] = p.sq < 54 ? 1.0f : 0.0f;
            f[fi++] = clipf((float)((lvl - ema_s) / 64.0), -8, 8);
            f[fi++] = clipf((float)((ema_f - ema_m) / 64.0), -8, 8);
            f[fi++] = clipf((float)((ema_m - ema_s) / 64.0), -8, 8);
            f[fi++] = (float)(i % 4) / 4.0f; // ADC phase hint (comb)
            f[fi++] = (float)(i % 8) / 8.0f;
            if (fi != NF) { fprintf(stderr, "feature count mismatch %d != %d\n", fi, NF); exit(1); }
            sym[pos] = (uint8_t)sy;
            psym[pos] = prev_sy;
            res[pos] = (int16_t)ri;
            ctx[pos] = (uint16_t)ctx_of(&p);
            pos++;
            prev_sy = (uint8_t)sy;
            pred_update(&p, x, ri);
            int32_t a = ri < 0 ? -ri : ri;
            vq = (vq * 9 + a * 4 + 5) / 10;
            vf = (vf * 3 + a + 2) / 4;
            vs = (vs * 31 + a + 16) / 32;
            vvf = (vvf * 15 + a + 8) / 16;
            if (a > 48) since48 = 0; else if (since48 < 1000) since48++;
            if (a > 32) since32 = 0; else if (since32 < 1000) since32++;
            if (a > 64) since64 = 0; else if (since64 < 1000) since64++;
            if (a > 96) since96 = 0; else if (since96 < 1000) since96++;
            int32_t sg = ri < 0 ? -1 : 1;
            if (sg == lastsign) runlen++; else { runlen = 1; lastsign = sg; }
            for (int k = 15; k > 0; k--) rh[k] = rh[k-1];
            rh[0] = ri;
            for (int k = 15; k > 0; k--) xh[k] = xh[k-1];
            xh[0] = x;
            ema_f = ema_f * 0.8 + x * 0.2;
            ema_m = ema_m * 0.95 + x * 0.05;
            ema_s = ema_s * 0.99 + x * 0.01;
        }
    }
    char fn[512];
    snprintf(fn, sizeof(fn), "%s_feat.bin", prefix); write_file(fn, feat, sizeof(float) * pos * NF);
    snprintf(fn, sizeof(fn), "%s_sym.bin", prefix); write_file(fn, sym, pos);
    snprintf(fn, sizeof(fn), "%s_psym.bin", prefix); write_file(fn, psym, pos);
    snprintf(fn, sizeof(fn), "%s_res.bin", prefix); write_file(fn, res, sizeof(int16_t) * pos);
    snprintf(fn, sizeof(fn), "%s_ctx.bin", prefix); write_file(fn, ctx, sizeof(uint16_t) * pos);
    printf("wrote %zu samples x %d features to %s_*.bin\n", pos, NF, prefix);
    return 0;
}
