#ifndef SF_CODEC_H
#define SF_CODEC_H
#include <stdint.h>
#include <stddef.h>

typedef struct {
    uint64_t bytes, samples, rc, eb, model, meta, x0;
    double enc_s, dec_s;
    double rss_mb;
    int ok;
} SfStats;

int sf_encode_ontr(const char *in_path, const char *model_path, const char *out_path, int threads, double lr, double decay, SfStats *st);
int sf_decode_ontr(const char *in_path, const char *out_path, int threads, double lr, double decay, SfStats *st);
int sf_encode_pod5(const char *in_path, const char *model_path, const char *out_path, int threads, double lr, double decay, SfStats *st);
int sf_decode_pod5(const char *in_path, const char *out_path, int threads, double lr, double decay, SfStats *st);
int sf_selftest(const char *model_path);
#endif
