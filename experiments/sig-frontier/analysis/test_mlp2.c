#include "feat.h"
#define main sf_codec_main
#include "sf_codec.c"
#undef main
int main(int argc, char **argv) {
    Model m; model_load(&m, argv[1]);
    const char *prefix = argv[2]; int row = atoi(argv[3]);
    char fn[512]; snprintf(fn, sizeof(fn), "%s_feat.bin", prefix);
    FILE *f = fopen(fn, "rb"); fseek(f, (long)row * NF * 2, SEEK_SET);
    _Float16 hf[NF]; fread(hf, 2, NF, f); fclose(f);
    float fv[NF]; for (int i = 0; i < NF; i++) fv[i] = (float)hf[i];
    snprintf(fn, sizeof(fn), "%s_ctx.bin", prefix); f = fopen(fn, "rb"); fseek(f, (long)row * 2, SEEK_SET); uint16_t ctx; fread(&ctx, 2, 1, f); fclose(f);
    snprintf(fn, sizeof(fn), "%s_psym.bin", prefix); f = fopen(fn, "rb"); fseek(f, (long)row, SEEK_SET); uint8_t psym; fread(&psym, 1, 1, f); fclose(f);
    snprintf(fn, sizeof(fn), "%s_rid.bin", prefix); f = fopen(fn, "rb"); fseek(f, (long)row * 2, SEEK_SET); uint16_t rid; fread(&rid, 2, 1, f); fclose(f);
    int8_t xq[256];
    for (uint32_t j = 0; j < m.nf; j++) { int v = (int)(fv[j] * 16.0f + (fv[j] >= 0 ? 0.5f : -0.5f)); if (v < -127) v = -127; if (v > 127) v = 127; xq[j] = (int8_t)v; }
    const int8_t *eq = m.Eq + (size_t)ctx * m.edim; for (uint32_t d = 0; d < m.edim; d++) xq[m.nf + d] = eq[d];
    const int8_t *pq = m.Pq + (size_t)psym * m.pdim; for (uint32_t d = 0; d < m.pdim; d++) xq[m.nf + m.edim + d] = pq[d];
    const int8_t *rq = m.Rq + (size_t)rid * m.rdim; for (uint32_t d = 0; d < m.rdim; d++) xq[m.nf + m.edim + m.pdim + d] = rq[d];
    for (uint32_t j = m.nin; j < m.nin_pad; j++) xq[j] = 0;
    int8_t h1q[256], h2q[256];
    for (uint32_t r = 0; r < m.h1; r++) { int32_t acc = dot_i8(xq, m.W1q + (size_t)r * m.nin_pad, (int)m.nin_pad); int64_t v = ((int64_t)acc * m.mult1[r] + m.bias1[r] + 32768) >> 16; if (v < 0) v = 0; if (v > 127) v = 127; h1q[r] = (int8_t)v; }
    for (uint32_t j = m.h1; j < m.h1_pad; j++) h1q[j] = 0;
    for (uint32_t r = 0; r < m.h2; r++) { int32_t acc = dot_i8(h1q, m.W2q + (size_t)r * m.h1_pad, (int)m.h1_pad); int64_t v = ((int64_t)acc * m.mult2[r] + m.bias2[r] + 32768) >> 16; if (v < 0) v = 0; if (v > 127) v = 127; h2q[r] = (int8_t)v; }
    for (uint32_t j = m.h2; j < m.h2_pad; j++) h2q[j] = 0;
    printf("h1q:"); for (int i = 0; i < 8; i++) printf(" %d", h1q[i]); printf("\n");
    printf("h2q:"); for (int i = 0; i < 8; i++) printf(" %d", h2q[i]); printf("\n");
    printf("logits:"); for (int r = 0; r < 8; r++) { int32_t acc = dot_i8(h2q, m.W3q + (size_t)r * m.h2_pad, (int)m.h2_pad); float lg = (float)acc * m.sw3[r] + m.b3[r]; printf(" %.5f", lg); } printf("\n");
    return 0;
}
