// C API for the Blood experiment package (sig-neural).
#include "nscm_core.h"
#include "pod5_load.h"

static double now_sec(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec + ts.tv_nsec * 1e-9; }
static int64_t g_last_bytes = 0, g_last_samples = 0, g_last_enc_ms = 0, g_last_dec_ms = 0;
static int64_t g_last_rc = 0, g_last_eb = 0, g_last_model = 0;

int64_t nscm_last_bytes(void) { return g_last_bytes; }
int64_t nscm_last_samples(void) { return g_last_samples; }
int64_t nscm_last_enc_ms(void) { return g_last_enc_ms; }
int64_t nscm_last_dec_ms(void) { return g_last_dec_ms; }
int64_t nscm_last_rc(void) { return g_last_rc; }
int64_t nscm_last_eb(void) { return g_last_eb; }
int64_t nscm_last_model(void) { return g_last_model; }

static int verify_ontr(const Corpus *c, const uint8_t *dec, size_t dec_len) {
    if (dec_len != 16 + c->n_reads * 54 + c->total * 2) return 0;
    size_t pos = 16;
    for (uint64_t r = 0; r < c->n_reads; r++) {
        const uint8_t *mref = c->meta_contig ? (c->buf + 16 + r * 54) : (c->buf + pos);
        if (memcmp(dec + pos, mref, 54) != 0) return 0;
        pos += 54;
        if (memcmp(dec + pos, c->sigs[r], (size_t)c->lens[r] * 2) != 0) return 0;
        pos += (size_t)c->lens[r] * 2;
    }
    return 1;
}

static int64_t roundtrip_corpus(const Corpus *c, const char *model_path, int threads) {
    init_tabs();
    Model m; model_load(&m, model_path);
    Stream st; memset(&st, 0, sizeof(st));
    double t0 = now_sec();
    encode_corpus_mt(c, &m, threads, &st);
    double t1 = now_sec();
    uint8_t *dec = NULL; size_t dec_len = 0;
    double t2 = now_sec();
    decode_corpus_mt(&st, &m, threads, &dec, &dec_len);
    double t3 = now_sec();
    int ok = verify_ontr(c, dec, dec_len);
    g_last_bytes = (int64_t)st.total;
    g_last_samples = (int64_t)c->total;
    g_last_enc_ms = (int64_t)((t1 - t0) * 1000.0);
    g_last_dec_ms = (int64_t)((t3 - t2) * 1000.0);
    g_last_rc = (int64_t)st.rc_len; g_last_eb = (int64_t)st.eb_len; g_last_model = (int64_t)st.model_len;
    free(dec);
    return ok ? (int64_t)st.total : -1;
}

int64_t nscm_roundtrip_ontr(const char *ontr_path, const char *model_path, int threads) {
    Corpus c = load_corpus(ontr_path);
    return roundtrip_corpus(&c, model_path, threads);
}

int64_t nscm_roundtrip_pod5(const char *pod5_path, const char *model_path, int threads) {
    Corpus c = load_pod5_corpus(pod5_path);
    return roundtrip_corpus(&c, model_path, threads);
}

int64_t nscm_encode_file(const char *in_path, const char *model_path, const char *out_path, int threads) {
    init_tabs();
    Corpus c = (strstr(in_path, ".pod5") ? load_pod5_corpus(in_path) : load_corpus(in_path));
    Model m; model_load(&m, model_path);
    Stream st; memset(&st, 0, sizeof(st));
    double t0 = now_sec();
    encode_corpus_mt(&c, &m, threads, &st);
    double t1 = now_sec();
    int rc = stream_write(&st, out_path);
    g_last_bytes = (int64_t)st.total; g_last_samples = (int64_t)c.total;
    g_last_enc_ms = (int64_t)((t1 - t0) * 1000.0);
    g_last_rc = (int64_t)st.rc_len; g_last_eb = (int64_t)st.eb_len; g_last_model = (int64_t)st.model_len;
    return rc == 0 ? (int64_t)st.total : -1;
}

int64_t nscm_decode_file(const char *stream_path, const char *model_path, const char *out_path, int threads) {
    init_tabs();
    Model m; model_load(&m, model_path);
    Stream st; memset(&st, 0, sizeof(st));
    if (stream_read(&st, stream_path) != 0) return -1;
    uint8_t *dec = NULL; size_t dec_len = 0;
    double t0 = now_sec();
    decode_corpus_mt(&st, &m, threads, &dec, &dec_len);
    double t1 = now_sec();
    FILE *f = fopen(out_path, "wb"); if (!f) return -1;
    fwrite(dec, 1, dec_len, f); fclose(f);
    g_last_dec_ms = (int64_t)((t1 - t0) * 1000.0);
    return (int64_t)dec_len;
}

// Synthetic self-test: 2 reads of 4096 samples with steps + deterministic noise.
int nscm_selftest(const char *model_path) {
    init_tabs();
    const int n = 4096, nr = 2;
    size_t raw_len = 16 + (size_t)nr * 54 + (size_t)nr * n * 2;
    uint8_t *buf = calloc(raw_len, 1);
    memcpy(buf, "ONTR", 4); uint32_t ver = 1; memcpy(buf + 4, &ver, 4); uint64_t nreads = nr; memcpy(buf + 8, &nreads, 8);
    Corpus c; memset(&c, 0, sizeof(c));
    c.n_reads = nr; c.total = (size_t)nr * n; c.buf = buf; c.meta_contig = 0;
    c.sigs = malloc(sizeof(int16_t *) * nr); c.lens = malloc(sizeof(uint32_t) * nr);
    size_t pos = 16;
    uint32_t seed = 12345;
    for (int r = 0; r < nr; r++) {
        uint32_t ns = n; memcpy(buf + pos + 50, &ns, 4);
        pos += 54;
        int16_t *s = (int16_t *)(buf + pos);
        c.sigs[r] = s; c.lens[r] = n;
        int32_t lvl = 500 + r * 100;
        for (int i = 0; i < n; i++) {
            if (i > 0 && (i % 37) == 0) lvl += ((i / 37) % 2 ? 1 : -1) * (40 + (i % 23));
            seed = seed * 1664525u + 1013904223u;
            int noise = (int)((seed >> 16) % 25) - 12;
            s[i] = (int16_t)(lvl + noise);
        }
        pos += (size_t)n * 2;
    }
    Model m; model_load(&m, model_path);
    Stream st; memset(&st, 0, sizeof(st));
    encode_corpus_mt(&c, &m, 1, &st);
    uint8_t *dec = NULL; size_t dec_len = 0;
    decode_corpus_mt(&st, &m, 1, &dec, &dec_len);
    int ok = verify_ontr(&c, dec, dec_len);
    free(dec); free(buf); free(c.sigs); free(c.lens);
    return ok ? 0 : -1;
}
