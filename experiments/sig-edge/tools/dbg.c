#include "common.h"
int main() {
    Corpus c = load_ontr("/Users/Timothy/ontzip/corpora/signal_subset.ontr");
    uint32_t n = c.n[0];
    const int16_t *s = c.sig[0];
    PredA p; predA_init(&p, s, n);
    printf("read0 n=%u sigq=%d T=%d ramp=%d mean=%d stdq=%d\n", n, p.sigq, p.T, p.ramp, p.mean16, p.stdq);
    for (uint32_t i = 1; i < 12; i++) {
        int32_t ctx = predA_ctx(&p);
        int32_t ri = predA_step(&p, s[i]);
        printf("i=%u x=%d ctx=%d ri=%d\n", i, s[i], ctx, ri);
    }
    return 0;
}
