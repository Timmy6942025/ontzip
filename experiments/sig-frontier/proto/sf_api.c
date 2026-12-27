// Thin C API for the Blood experiment package (sig-frontier).
#include "sf_codec.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

static int64_t g_last_bytes = 0, g_last_samples = 0, g_last_rc = 0, g_last_eb = 0, g_last_model = 0;
static int64_t g_last_enc_ms = 0, g_last_dec_ms = 0, g_last_rss_x10 = 0;

int64_t sf_last_bytes(void) { return g_last_bytes; }
int64_t sf_last_samples(void) { return g_last_samples; }
int64_t sf_last_rc(void) { return g_last_rc; }
int64_t sf_last_eb(void) { return g_last_eb; }
int64_t sf_last_model(void) { return g_last_model; }
int64_t sf_last_enc_ms(void) { return g_last_enc_ms; }
int64_t sf_last_dec_ms(void) { return g_last_dec_ms; }
int64_t sf_last_rss_x10(void) { return g_last_rss_x10; }

static double now_sec(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec + ts.tv_nsec * 1e-9; }

static void record_stats(const SfStats *st, double wall_s) {
    g_last_bytes = (int64_t)st->bytes;
    g_last_samples = (int64_t)st->samples;
    g_last_rc = (int64_t)st->rc;
    g_last_eb = (int64_t)st->eb;
    g_last_model = (int64_t)st->model;
    g_last_enc_ms = (int64_t)(st->enc_s * 1000.0);
    g_last_dec_ms = (int64_t)(st->dec_s * 1000.0);
    g_last_rss_x10 = (int64_t)(st->rss_mb * 10.0);
    (void)wall_s;
}

int64_t sf_selftest_run(const char *model_path) {
    return sf_selftest(model_path) == 0 ? 0 : -1;
}

int64_t sf_encode_ontr_file(const char *in_path, const char *model_path, const char *out_path, int threads, int lr_x100000, int decay_x100000) {
    double lr = lr_x100000 / 100000.0, decay = decay_x100000 / 100000.0;
    SfStats st; memset(&st, 0, sizeof(st));
    double t0 = now_sec();
    if (sf_encode_ontr(in_path, model_path, out_path, threads, lr, decay, &st) != 0) return -1;
    record_stats(&st, now_sec() - t0);
    return (int64_t)st.bytes;
}

int64_t sf_decode_ontr_file(const char *in_path, const char *out_path, int threads, int lr_x100000, int decay_x100000) {
    double lr = lr_x100000 / 100000.0, decay = decay_x100000 / 100000.0;
    SfStats st; memset(&st, 0, sizeof(st));
    double t0 = now_sec();
    if (sf_decode_ontr(in_path, out_path, threads, lr, decay, &st) != 0) return -1;
    record_stats(&st, now_sec() - t0);
    return (int64_t)st.bytes;
}

int64_t sf_encode_pod5_file(const char *in_path, const char *model_path, const char *out_path, int threads, int lr_x100000, int decay_x100000) {
    double lr = lr_x100000 / 100000.0, decay = decay_x100000 / 100000.0;
    SfStats st; memset(&st, 0, sizeof(st));
    double t0 = now_sec();
    if (sf_encode_pod5(in_path, model_path, out_path, threads, lr, decay, &st) != 0) return -1;
    record_stats(&st, now_sec() - t0);
    return (int64_t)st.bytes;
}

int64_t sf_decode_pod5_file(const char *in_path, const char *out_path, int threads, int lr_x100000, int decay_x100000) {
    double lr = lr_x100000 / 100000.0, decay = decay_x100000 / 100000.0;
    SfStats st; memset(&st, 0, sizeof(st));
    double t0 = now_sec();
    if (sf_decode_pod5(in_path, out_path, threads, lr, decay, &st) != 0) return -1;
    record_stats(&st, now_sec() - t0);
    return (int64_t)st.bytes;
}

static int files_equal(const char *a, const char *b) {
    FILE *fa = fopen(a, "rb"), *fb = fopen(b, "rb");
    if (!fa || !fb) { if (fa) fclose(fa); if (fb) fclose(fb); return 0; }
    int ok = 1;
    uint8_t ba[65536], bb[65536];
    for (;;) {
        size_t na = fread(ba, 1, sizeof(ba), fa), nb = fread(bb, 1, sizeof(bb), fb);
        if (na != nb || memcmp(ba, bb, na) != 0) { ok = 0; break; }
        if (na == 0) break;
    }
    fclose(fa); fclose(fb);
    return ok;
}

int64_t sf_roundtrip_ontr(const char *ontr_path, const char *model_path, int threads, int lr_x100000, int decay_x100000) {
    double lr = lr_x100000 / 100000.0, decay = decay_x100000 / 100000.0;
    char enc[256], dec[256];
    snprintf(enc, sizeof(enc), "/tmp/sf_rt_%d.sf", (int)getpid());
    snprintf(dec, sizeof(dec), "/tmp/sf_rt_%d.ontr", (int)getpid());
    SfStats st; memset(&st, 0, sizeof(st));
    double t0 = now_sec();
    if (sf_encode_ontr(ontr_path, model_path, enc, threads, lr, decay, &st) != 0) { remove(enc); return -1; }
    double t1 = now_sec();
    SfStats ds; memset(&ds, 0, sizeof(ds));
    if (sf_decode_ontr(enc, dec, threads, lr, decay, &ds) != 0) { remove(enc); remove(dec); return -1; }
    double t2 = now_sec();
    int ok = files_equal(ontr_path, dec);
    remove(enc); remove(dec);
    if (!ok) return -1;
    g_last_bytes = (int64_t)st.bytes; g_last_samples = (int64_t)st.samples; g_last_rc = (int64_t)st.rc; g_last_eb = (int64_t)st.eb; g_last_model = (int64_t)st.model;
    g_last_enc_ms = (int64_t)((t1 - t0) * 1000.0); g_last_dec_ms = (int64_t)((t2 - t1) * 1000.0); g_last_rss_x10 = (int64_t)(st.rss_mb * 10.0);
    return (int64_t)st.bytes;
}

int64_t sf_roundtrip_pod5(const char *pod5_path, const char *model_path, int threads, int lr_x100000, int decay_x100000) {
    double lr = lr_x100000 / 100000.0, decay = decay_x100000 / 100000.0;
    char enc[256], dec[256];
    snprintf(enc, sizeof(enc), "/tmp/sf_rt_%d.ontz", (int)getpid());
    snprintf(dec, sizeof(dec), "/tmp/sf_rt_%d.pod5", (int)getpid());
    SfStats st; memset(&st, 0, sizeof(st));
    double t0 = now_sec();
    if (sf_encode_pod5(pod5_path, model_path, enc, threads, lr, decay, &st) != 0) { remove(enc); return -1; }
    double t1 = now_sec();
    SfStats ds; memset(&ds, 0, sizeof(ds));
    if (sf_decode_pod5(enc, dec, threads, lr, decay, &ds) != 0) { remove(enc); remove(dec); return -1; }
    double t2 = now_sec();
    int ok = files_equal(pod5_path, dec);
    remove(enc); remove(dec);
    if (!ok) return -1;
    g_last_bytes = (int64_t)st.bytes; g_last_samples = (int64_t)st.samples; g_last_rc = (int64_t)st.rc; g_last_eb = (int64_t)st.eb; g_last_model = (int64_t)st.model;
    g_last_enc_ms = (int64_t)((t1 - t0) * 1000.0); g_last_dec_ms = (int64_t)((t2 - t1) * 1000.0); g_last_rss_x10 = (int64_t)(st.rss_mb * 10.0);
    return (int64_t)st.bytes;
}
