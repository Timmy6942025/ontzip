// Thin C API for the root SF neural signal codec (codec 13).
#include "sf_codec.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int64_t g_last_bytes = 0, g_last_out_bytes = 0, g_last_samples = 0, g_last_rc = 0, g_last_eb = 0, g_last_model = 0;
static int64_t g_last_meta = 0, g_last_x0 = 0;
static int64_t g_last_enc_ms = 0, g_last_dec_ms = 0, g_last_rss_x10 = 0;

int64_t sf_last_bytes(void) { return g_last_bytes; }
int64_t sf_last_out_bytes(void) { return g_last_out_bytes; }
int64_t sf_last_samples(void) { return g_last_samples; }
int64_t sf_last_rc(void) { return g_last_rc; }
int64_t sf_last_eb(void) { return g_last_eb; }
int64_t sf_last_model(void) { return g_last_model; }
int64_t sf_last_meta(void) { return g_last_meta; }
int64_t sf_last_x0(void) { return g_last_x0; }
int64_t sf_last_enc_ms(void) { return g_last_enc_ms; }
int64_t sf_last_dec_ms(void) { return g_last_dec_ms; }
int64_t sf_last_rss_x10(void) { return g_last_rss_x10; }

static void record_stats(const SfStats *st) {
    g_last_bytes = (int64_t)st->bytes;
    g_last_out_bytes = (int64_t)st->out_bytes;
    g_last_samples = (int64_t)st->samples;
    g_last_rc = (int64_t)st->rc;
    g_last_eb = (int64_t)st->eb;
    g_last_model = (int64_t)st->model;
    g_last_meta = (int64_t)st->meta;
    g_last_x0 = (int64_t)st->x0;
    g_last_enc_ms = (int64_t)(st->enc_s * 1000.0);
    g_last_dec_ms = (int64_t)(st->dec_s * 1000.0);
    g_last_rss_x10 = (int64_t)(st->rss_mb * 10.0);
}

int64_t sf_set_bias_mode_ffi(int mode) { sf_set_bias_mode(mode); return 0; }

int64_t sf_selftest_run(const char *model_path) {
    return sf_selftest(model_path) == 0 ? 0 : -1;
}

int64_t sf_encode_ontr_file(const char *in_path, const char *model_path, const char *out_path, int threads, int lr_x100000, int decay_x100000, int bias_mode, int block_size, int ad_lr_w_x1e9, int ad_group_mode) {
    double lr = lr_x100000 / 100000.0, decay = decay_x100000 / 100000.0;
    sf_set_bias_mode(bias_mode);
    sf_set_adapter_lr_w(ad_lr_w_x1e9 / 1000000000.0);
    sf_set_adapter_group_mode(ad_group_mode);
    SfStats st; memset(&st, 0, sizeof(st));
    if (sf_encode_ontr(in_path, model_path, out_path, threads, lr, decay, (uint32_t)(block_size > 0 ? block_size : 0), &st) != 0) return -1;
    record_stats(&st);
    return (int64_t)st.bytes;
}

int64_t sf_decode_ontr_file(const char *in_path, const char *out_path, int threads) {
    SfStats st; memset(&st, 0, sizeof(st));
    if (sf_decode_ontr(in_path, out_path, threads, &st) != 0) return -1;
    record_stats(&st);
    return (int64_t)st.bytes;
}

int64_t sf_encode_pod5_file(const char *in_path, const char *model_path, const char *out_path, int threads, int lr_x100000, int decay_x100000, int bias_mode, int block_size, int ad_lr_w_x1e9, int ad_group_mode) {
    double lr = lr_x100000 / 100000.0, decay = decay_x100000 / 100000.0;
    sf_set_bias_mode(bias_mode);
    sf_set_adapter_lr_w(ad_lr_w_x1e9 / 1000000000.0);
    sf_set_adapter_group_mode(ad_group_mode);
    SfStats st; memset(&st, 0, sizeof(st));
    if (sf_encode_pod5(in_path, model_path, out_path, threads, lr, decay, (uint32_t)(block_size > 0 ? block_size : 0), &st) != 0) return -1;
    record_stats(&st);
    return (int64_t)st.bytes;
}

int64_t sf_decode_pod5_file(const char *in_path, const char *out_path, int threads) {
    SfStats st; memset(&st, 0, sizeof(st));
    if (sf_decode_pod5(in_path, out_path, threads, &st) != 0) return -1;
    record_stats(&st);
    return (int64_t)st.bytes;
}

int64_t sf_decode_ontr_block_ffi(const uint8_t *comp, size_t comp_len, uint32_t raw_len, uint8_t *out, size_t out_cap) {
    if (sf_decode_ontr_block(comp, comp_len, raw_len, out, out_cap) != 0) return -1;
    return (int64_t)raw_len;
}
