#include "sf_codec.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int usage(void) {
    fprintf(stderr, "usage: sfx enc-ontr|dec-ontr|enc-pod5|dec-pod5|selftest ...\n");
    return 2;
}
int main(int argc, char **argv) {
    if (argc < 2) return usage();
    const char *cmd = argv[1];
    SfStats st; memset(&st, 0, sizeof(st));
    if (!strcmp(cmd, "test-sme")) {
        const char *model = argc > 2 ? argv[2] : "../../src/signal/sf/models/model_plasmid_v3.sfm";
        int iters = argc > 3 ? atoi(argv[3]) : 100;
        return sf_sme_test(model, iters);
    }
    if (!strcmp(cmd, "selftest")) {
        const char *model = argc > 2 ? argv[2] : "../../src/signal/sf/models/model_plasmid_v3.sfm";
        return sf_selftest(model) == 0 ? 0 : 1;
    }
    if (!strcmp(cmd, "enc-ontr") || !strcmp(cmd, "enc-pod5")) {
        if (argc < 8) return usage();
        const char *in = argv[2], *model = argv[3], *out = argv[4];
        int threads = atoi(argv[5]);
        double lr = atof(argv[6]), decay = atof(argv[7]);
        unsigned block = argc > 8 ? (unsigned)strtoul(argv[8], NULL, 0) : 0;
        double ad_lr = argc > 9 ? atof(argv[9]) : 0.0;
        int ad_group = argc > 10 ? atoi(argv[10]) : -1;
        int bias = argc > 11 ? atoi(argv[11]) : 0;
        sf_set_bias_mode(bias);
        sf_set_adapter_lr_w(ad_lr);
        sf_set_adapter_group_mode(ad_group);
        int r = !strcmp(cmd, "enc-ontr") ? sf_encode_ontr(in, model, out, threads, lr, decay, block, &st)
                                          : sf_encode_pod5(in, model, out, threads, lr, decay, block, &st);
        if (r != 0) { fprintf(stderr, "encode failed\n"); return 1; }
        fprintf(stderr, "enc bytes=%llu samples=%llu rc=%llu eb=%llu model=%llu x0=%llu s=%.3f rss=%.1f\n",
               (unsigned long long)st.bytes, (unsigned long long)st.samples, (unsigned long long)st.rc,
               (unsigned long long)st.eb, (unsigned long long)st.model, (unsigned long long)st.x0, st.enc_s, st.rss_mb);
        return 0;
    }
    if (!strcmp(cmd, "dec-ontr") || !strcmp(cmd, "dec-pod5")) {
        if (argc < 5) return usage();
        const char *in = argv[2], *out = argv[3]; int threads = atoi(argv[4]);
        int r = !strcmp(cmd, "dec-ontr") ? sf_decode_ontr(in, out, threads, &st) : sf_decode_pod5(in, out, threads, &st);
        if (r != 0) { fprintf(stderr, "decode failed\n"); return 1; }
        fprintf(stderr, "dec bytes=%llu out=%llu samples=%llu s=%.3f rss=%.1f\n",
               (unsigned long long)st.bytes, (unsigned long long)st.out_bytes,
               (unsigned long long)st.samples, st.dec_s, st.rss_mb);
        return 0;
    }
    return usage();
}
