#include "feat.h"
// reuse model code by including sf_codec.c? simpler: compile with -Dmain=... trick
#define main sf_codec_main
#include "sf_codec.c"
#undef main
int main(int argc, char **argv) {
    Model m; model_load(&m, argv[1]);
    const char *prefix = argv[2];
    int row = argc > 3 ? atoi(argv[3]) : 0;
    char fn[512];
    snprintf(fn, sizeof(fn), "%s_feat.bin", prefix);
    FILE *f = fopen(fn, "rb"); fseek(f, (long)row * NF * 2, SEEK_SET);
    _Float16 hf[NF]; if (fread(hf, 2, NF, f) != NF) return 1; fclose(f);
    float fv[NF]; for (int i = 0; i < NF; i++) fv[i] = (float)hf[i];
    snprintf(fn, sizeof(fn), "%s_ctx.bin", prefix); f = fopen(fn, "rb"); fseek(f, (long)row * 2, SEEK_SET); uint16_t ctx; fread(&ctx, 2, 1, f); fclose(f);
    snprintf(fn, sizeof(fn), "%s_psym.bin", prefix); f = fopen(fn, "rb"); fseek(f, (long)row, SEEK_SET); uint8_t psym; fread(&psym, 1, 1, f); fclose(f);
    snprintf(fn, sizeof(fn), "%s_rid.bin", prefix); f = fopen(fn, "rb"); fseek(f, (long)row * 2, SEEK_SET); uint16_t rid; fread(&rid, 2, 1, f); fclose(f);
    snprintf(fn, sizeof(fn), "%s_sym.bin", prefix); f = fopen(fn, "rb"); fseek(f, (long)row, SEEK_SET); uint8_t sym; fread(&sym, 1, 1, f); fclose(f);
    uint32_t freq[256], cum[257];
    mlp_freqs(&m, fv, ctx, psym, rid, freq, cum);
    printf("row %d ctx %u psym %u rid %u sym %u freq[sym]=%u p=%.6f\n", row, ctx, psym, rid, sym, freq[sym], freq[sym] / (double)TOT);
    // print first 8 features
    printf("feat:"); for (int i = 0; i < 8; i++) printf(" %.5f", fv[i]); printf("\n");
    return 0;
}
