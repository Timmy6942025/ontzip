#ifndef SF_CODEC_H
#define SF_CODEC_H
#include <stdint.h>
#include <stddef.h>

typedef struct {
    uint64_t bytes, out_bytes, samples, rc, eb, model, meta, x0;
    double enc_s, dec_s;
    double rss_mb;
    int ok;
} SfStats;

int sf_encode_ontr(const char *in_path, const char *model_path, const char *out_path, int threads, double lr, double decay, uint32_t block_size, SfStats *st);
int sf_decode_ontr(const char *in_path, const char *out_path, int threads, SfStats *st);
int sf_encode_pod5(const char *in_path, const char *model_path, const char *out_path, int threads, double lr, double decay, uint32_t block_size, SfStats *st);
int sf_decode_pod5(const char *in_path, const char *out_path, int threads, SfStats *st);
int sf_decode_ontr_block(const uint8_t *comp, size_t comp_len, uint32_t raw_len, uint8_t *out, size_t out_cap);
int sf_selftest(const char *model_path);
int sf_sme_test(const char *model_path, int iters);
void sf_set_bias_mode(int mode);
void sf_set_adapter_lr_w(double lr_w);
void sf_set_adapter_group_mode(int mode);
#endif
