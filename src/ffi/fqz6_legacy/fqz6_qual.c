// FQZ6 legacy neural quality decoder (decode-only; FQZ6 archives embed their model).
// Trimmed from f6dad5d src/ffi/fqz6_qual.c; exported as fqz6_legacy_qual_decode_mt.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <pthread.h>
#include "rc.h"
#include "model.h"
#include "featstate.h"

#define QTOT 65536

static inline uint32_t base_code(uint8_t c) { return c == 'A' ? 0 : c == 'C' ? 1 : c == 'G' ? 2 : 3; }

static void build_exp_table(uint32_t *t) {
    for (int d = 0; d < 4096; d++) {
        double v = exp(-(double)d / 256.0) * 65536.0;
        t[d] = (uint32_t)(v + 0.5);
    }
}

static void logits_to_freq(const float *logits, int n, const uint32_t *exp_table, uint32_t *freq, uint32_t *cum) {
    float mx = logits[0];
    for (int k = 1; k < n; k++) if (logits[k] > mx) mx = logits[k];
    uint64_t W = 0;
    uint32_t w[256];
    for (int k = 0; k < n; k++) {
        float d = (mx - logits[k]) * 256.0f;
        int di = (int)d; if (di < 0) di = 0; if (di > 4095) di = 4095;
        w[k] = exp_table[di]; if (w[k] == 0) w[k] = 1;
        W += w[k];
    }
    uint64_t invW = (1ULL << 32) / W;
    uint32_t sum = 0; int kmax = 0; uint32_t fmax = 0;
    for (int k = 0; k < n; k++) {
        uint32_t f = (uint32_t)(((uint64_t)w[k] * invW) >> 16);
        if (f < 1) f = 1;
        freq[k] = f; sum += f;
        if (f > fmax) { fmax = f; kmax = k; }
    }
    if (sum < QTOT) freq[kmax] += QTOT - sum;
    else if (sum > QTOT) {
        uint32_t excess = sum - QTOT;
        if (freq[kmax] > excess + 1) freq[kmax] -= excess;
        else {
            for (int k = 0; k < n && excess > 0; k++) {
                if (k != kmax && freq[k] > 1) {
                    uint32_t d = freq[k] - 1; if (d > excess) d = excess;
                    freq[k] -= d; excess -= d;
                }
            }
        }
    }
    uint32_t c = 0;
    for (int k = 0; k < n; k++) { cum[k] = c; c += freq[k]; }
}

typedef struct {
    uint32_t exp_table[4096];
    int8_t *xbuf, *h1buf, *h2buf;
    float logits[256];
    uint32_t freq[256], cum[256];
} QCtx;

static int qctx_init(QCtx *q, const Model *m) {
    build_exp_table(q->exp_table);
    q->xbuf = (int8_t*)malloc((size_t)m->Dpad);
    q->h1buf = (int8_t*)malloc((size_t)m->H1pad);
    q->h2buf = (int8_t*)malloc((size_t)(m->H2pad > 0 ? m->H2pad : 16));
    return q->xbuf && q->h1buf && q->h2buf;
}
static void qctx_free(QCtx *q) { free(q->xbuf); free(q->h1buf); free(q->h2buf); }

static int64_t decode_range(const uint8_t *seqs, const uint64_t *lens, const uint32_t *chs,
                            size_t r0, size_t r1, uint64_t base_off, const Model *model, const uint8_t *alphabet,
                            const uint8_t *stream, size_t stream_len, uint8_t *out) {
    QCtx qc;
    if (!qctx_init(&qc, model)) { qctx_free(&qc); return -5; }
    RangeDec d; rc_dec_init(&d, stream, stream_len);
    FeatState st;
    int64_t global_last88 = -1000000;
    uint16_t fv[NFEAT];
    uint8_t *sbuf = NULL; int sbuf_cap = 0;
    int K = model->nout;
    for (size_t r = r0; r < r1; r++) {
        int L = (int)lens[r];
        if (L <= 0) { free(sbuf); qctx_free(&qc); return -2; }
        if (L > sbuf_cap) { sbuf_cap = L; sbuf = (uint8_t*)realloc(sbuf, (size_t)L); if (!sbuf) { qctx_free(&qc); return -5; } }
        const uint8_t *seq = seqs + base_off;
        for (int i = 0; i < L; i++) sbuf[i] = (uint8_t)base_code(seq[i]);
        int ch = (int)chs[r];
        int l88 = (global_last88 < 0) ? 1000000 : (int)(base_off - global_last88);
        fs_init(&st, sbuf, L, ch, model->gmean5, model->gmean7, -l88, K);
        for (int t = 0; t < L; t++) {
            fs_compute(&st, fv);
            model_forward(model, fv, qc.logits, qc.xbuf, qc.h1buf, qc.h2buf);
            logits_to_freq(qc.logits, model->nout, qc.exp_table, qc.freq, qc.cum);
            uint32_t y = rc_decode_freq(&d, QTOT, qc.cum, qc.freq, model->nout);
            out[base_off + t] = alphabet[y];
            fs_update(&st, (uint8_t)y);
        }
        if (st.last88 >= 0) global_last88 = base_off + st.last88;
        base_off += L;
    }
    free(sbuf);
    qctx_free(&qc);
    if (d.over != 0) return -6;
    return 0;
}

// Deterministic balanced split of reads into T groups (same on encode and decode).
static void split_reads(const uint64_t *lens, size_t n, int T, size_t *bounds) {
    uint64_t total = 0;
    for (size_t r = 0; r < n; r++) total += lens[r];
    bounds[0] = 0;
    size_t r = 0;
    uint64_t cum = 0;
    for (int t = 1; t < T; t++) {
        uint64_t target = (total * (uint64_t)t) / (uint64_t)T;
        while (r < n && cum < target) { cum += lens[r]; r++; }
        bounds[t] = r;
    }
    bounds[T] = n;
}

typedef struct {
    const uint8_t *seqs, *quals;
    const uint64_t *lens;
    const uint32_t *chs;
    const Model *model;
    const uint8_t *qmap;
    const uint8_t *alphabet;
    size_t r0, r1;
    uint64_t base_off;
    uint8_t *out;
    size_t out_cap;
    const uint8_t *stream;
    size_t stream_len;
    int64_t result;
} Job;

static void *dec_thread(void *arg) {
    Job *j = (Job *)arg;
    j->result = decode_range(j->seqs, j->lens, j->chs, j->r0, j->r1, j->base_off, j->model, j->alphabet, j->stream, j->stream_len, j->out);
    return NULL;
}

int64_t fqz6_legacy_qual_decode_mt(const uint8_t *seqs, size_t seqs_len, const uint64_t *lens, size_t lens_len,
                            const uint32_t *chs, size_t chs_len, uint64_t n,
                            const uint8_t *sec, size_t sec_len,
                            const uint8_t *model_buf, size_t model_len, int64_t nthreads,
                            uint8_t *out, size_t out_cap) {
    (void)seqs_len; (void)lens_len; (void)chs_len; (void)nthreads;
    if (!seqs || !lens || !chs || !sec || !model_buf || !out || n == 0) return -2;
    Model model;
    if (!model_load_buf(&model, model_buf, model_len)) return -1;
    if (sec_len < 2) { model_free(&model); return -2; }
    int K = (int)sec[0];
    if (K <= 0 || K > 255 || model.nout != K) { model_free(&model); return -3; }
    if (sec_len < (size_t)(1 + K + 1)) { model_free(&model); return -2; }
    const uint8_t *alphabet = sec + 1;
    int T = (int)sec[1 + K];
    if (T < 1 || T > 16) { model_free(&model); return -2; }
    size_t hdr = (size_t)(1 + K + 1 + 4 * T);
    if (sec_len < hdr) { model_free(&model); return -2; }
    uint64_t total = 0;
    for (size_t r = 0; r < n; r++) {
        if (lens[r] == 0 || lens[r] > 0x7FFFFFFFULL) { model_free(&model); return -2; }
        if (lens[r] > UINT64_MAX - total) { model_free(&model); return -2; }
        total += lens[r];
    }
    if (total > out_cap) { model_free(&model); return -4; }
    size_t bounds[17];
    split_reads(lens, (size_t)n, T, bounds);
    Job jobs[16];
    pthread_t th[16];
    size_t pos = hdr;
    for (int t = 0; t < T; t++) {
        uint32_t l = 0;
        memcpy(&l, sec + 1 + K + 1 + 4 * t, 4);
        if (pos + l > sec_len) { model_free(&model); return -2; }
        uint64_t boff = 0;
        for (size_t r = 0; r < bounds[t]; r++) boff += lens[r];
        jobs[t].seqs = seqs; jobs[t].lens = lens; jobs[t].chs = chs;
        jobs[t].model = &model; jobs[t].alphabet = alphabet;
        jobs[t].r0 = bounds[t]; jobs[t].r1 = bounds[t + 1]; jobs[t].base_off = boff;
        jobs[t].stream = sec + pos; jobs[t].stream_len = l;
        jobs[t].out = out; jobs[t].result = -99;
        pos += l;
    }
    if (pos != sec_len) { model_free(&model); return -2; }
    if (T == 1) {
        dec_thread(&jobs[0]);
    } else {
        for (int t = 0; t < T; t++) pthread_create(&th[t], NULL, dec_thread, &jobs[t]);
        for (int t = 0; t < T; t++) pthread_join(th[t], NULL);
    }
    for (int t = 0; t < T; t++) if (jobs[t].result != 0) { model_free(&model); return -6; }
    model_free(&model);
    return (int64_t)total;
}
