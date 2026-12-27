// Generate causal features + SCM1 residual symbols for neural training.
#include "scm_pred.h"
#include "pod5_load.h"

#define NF 44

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
    int stride = argc > 5 ? atoi(argv[5]) : 1;
    Corpus c = (strstr(path, ".pod5") ? load_pod5_corpus(path) : load_corpus(path));
    if (r1 > (int)c.n_reads) r1 = (int)c.n_reads;
    size_t cap = 0;
    for (int r = r0; r < r1; r += stride) cap += c.lens[r] > 1 ? c.lens[r] - 1 : 0;
    float *feat = malloc(sizeof(float) * cap * NF);
    uint8_t *sym = malloc(cap);
    int16_t *res = malloc(sizeof(int16_t) * cap);
    uint16_t *ctx = malloc(sizeof(uint16_t) * cap);
    size_t pos = 0;
    for (int r = r0; r < r1; r += stride) {
        const int16_t *s = c.sigs[r]; uint32_t n = c.lens[r];
        if (n <= 1) continue;
        ReadSigma rs = read_sigma(s, n);
        SPred p = pred_init(s[0], rs.sq, rs.mean, rs.stdq);
        int32_t r1h = 0, r2h = 0, r3h = 0, r4h = 0, r5h = 0, r6h = 0, r7h = 0, r8h = 0;
        int32_t x1h = s[0], x2h = s[0], x3h = s[0], x4h = s[0], x5h = s[0], x6h = s[0], x7h = s[0], x8h = s[0];
        int32_t vq = 0, vf = 0, vs = 0;
        int32_t since = 1000, runlen = 0, lastsign = 0;
        double ema_slow = s[0];
        for (uint32_t i = 1; i < n; i++) {
            int32_t x = s[i];
            int32_t pred = pred_round(&p);
            int32_t ri = x - pred;
            uint32_t sy = sym_of(ri);
            float *f = &feat[pos * NF];
            double lvl = (double)(p.level >> 8);
            double dn = ((lvl - p.mean) * 16.0 * p.inv_std) / 1048576.0;
            f[0] = clipf((float)((lvl - p.mean) / 64.0), -8, 8);
            f[1] = clipf(r1h / 64.0f, -8, 8);
            f[2] = clipf(r2h / 64.0f, -8, 8);
            f[3] = clipf(r3h / 64.0f, -8, 8);
            f[4] = clipf(r4h / 64.0f, -8, 8);
            f[5] = clipf(r5h / 64.0f, -8, 8);
            f[6] = clipf(r6h / 64.0f, -8, 8);
            f[7] = clipf(r7h / 64.0f, -8, 8);
            f[8] = clipf(r8h / 64.0f, -8, 8);
            f[9] = (float)(log2(p.age + 1.0) / 6.0);
            f[10] = p.sq / 64.0f;
            f[11] = rs.stdq / 128.0f;
            f[12] = clipf(vq / 64.0f, 0, 8);
            f[13] = clipf(vf / 64.0f, 0, 8);
            f[14] = clipf(vs / 64.0f, 0, 8);
            f[15] = clipf((r1h < 0 ? -r1h : r1h) / 64.0f, 0, 8);
            f[16] = r1h < 0 ? 1.0f : 0.0f;
            f[17] = clipf((r1h - r2h) / 64.0f, -8, 8);
            f[18] = clipf((x1h - pred) / 64.0f, -8, 8);
            f[19] = clipf((x2h - pred) / 64.0f, -8, 8);
            f[20] = clipf((x3h - pred) / 64.0f, -8, 8);
            f[21] = clipf((x4h - pred) / 64.0f, -8, 8);
            f[22] = clipf((x5h - pred) / 64.0f, -8, 8);
            f[23] = clipf((x6h - pred) / 64.0f, -8, 8);
            f[24] = clipf((x7h - pred) / 64.0f, -8, 8);
            f[25] = clipf((x8h - pred) / 64.0f, -8, 8);
            f[26] = clipf((r1h + r2h + r3h + r4h) / 256.0f, -8, 8);
            int32_t m4 = 0; int32_t arr[4] = {r1h, r2h, r3h, r4h};
            for (int k = 0; k < 4; k++) { int32_t a = arr[k] < 0 ? -arr[k] : arr[k]; if (a > m4) m4 = a; }
            f[27] = clipf(m4 / 64.0f, 0, 8);
            double ms = 0; int32_t arr8[8] = {r1h, r2h, r3h, r4h, r5h, r6h, r7h, r8h};
            for (int k = 0; k < 8; k++) ms += (double)arr8[k] * arr8[k];
            f[28] = clipf((float)(sqrt(ms / 8.0) / 64.0), 0, 8);
            f[29] = (float)(log2(since + 1.0) / 6.0);
            f[30] = runlen / 8.0f;
            f[31] = clipf((float)(dn / 32.0), -2, 2);
            f[32] = p.T / 64.0f;
            f[33] = p.ramp / 32.0f;
            f[34] = p.kmult / 256.0f;
            f[35] = clipf((x1h - (float)ema_slow) / 64.0f, -8, 8);
            f[36] = clipf((x2h - (float)ema_slow) / 64.0f, -8, 8);
            f[37] = clipf((x3h - (float)ema_slow) / 64.0f, -8, 8);
            f[38] = clipf((x4h - (float)ema_slow) / 64.0f, -8, 8);
            f[39] = clipf(((float)ema_slow - p.mean) / 64.0f, -8, 8);
            f[40] = clipf((r1h * r2h) / 4096.0f, -8, 8);
            f[41] = clipf((float)((x1h - x2h) / 64.0), -8, 8);
            f[42] = clipf((float)((x1h - 2 * x2h + x3h) / 64.0), -8, 8);
            f[43] = (p.age == 0) ? 1.0f : 0.0f;
            sym[pos] = (uint8_t)sy;
            res[pos] = (int16_t)ri;
            ctx[pos] = (uint16_t)ctx_of(&p);
            pos++;
            // update
            pred_update(&p, x, ri);
            int32_t a = ri < 0 ? -ri : ri;
            vq = (vq * 9 + a * 4 + 5) / 10;
            vf = (vf * 3 + a + 2) / 4;
            vs = (vs * 31 + a + 16) / 32;
            if (a > 48) since = 0; else if (since < 1000) since++;
            int32_t sg = ri < 0 ? -1 : 1;
            if (sg == lastsign) runlen++; else { runlen = 1; lastsign = sg; }
            r8h = r7h; r7h = r6h; r6h = r5h; r5h = r4h; r4h = r3h; r3h = r2h; r2h = r1h; r1h = ri;
            x8h = x7h; x7h = x6h; x6h = x5h; x5h = x4h; x4h = x3h; x3h = x2h; x2h = x1h; x1h = x;
            ema_slow = ema_slow * 0.98 + x * 0.02;
        }
    }
    char fn[512];
    snprintf(fn, sizeof(fn), "%s_feat.bin", prefix); write_file(fn, feat, sizeof(float) * pos * NF);
    snprintf(fn, sizeof(fn), "%s_sym.bin", prefix); write_file(fn, sym, pos);
    snprintf(fn, sizeof(fn), "%s_res.bin", prefix); write_file(fn, res, sizeof(int16_t) * pos);
    snprintf(fn, sizeof(fn), "%s_ctx.bin", prefix); write_file(fn, ctx, sizeof(uint16_t) * pos);
    printf("wrote %zu samples x %d features to %s_*.bin\n", pos, NF, prefix);
    return 0;
}
