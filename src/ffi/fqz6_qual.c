// FQZ6 neural quality coder: learned embedding-MLP quality model over causal
// features, range-coded with a 65536-total frequency table.  Alphabet-general
// (K symbols, model nout must equal K).  Multi-threaded variant splits reads
// into T balanced groups, each with its own range-coded stream (independent
// feature state per group).  Exported to Blood via FFI.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <pthread.h>
#include "rc.h"
#include "model.h"
#include "featstate.h"
#include "fqz6_model.h"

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

static int model_alphabet(const Model *m, uint8_t *alphabet, uint8_t *qmap) {
    if (!m->has_alphabet) return 0;
    int K = m->nout;
    if (K <= 0 || K > 255) return 0;
    memset(qmap, 255, 256);
    for (int i = 0; i < K; i++) { alphabet[i] = m->alphabet[i]; qmap[m->alphabet[i]] = (uint8_t)i; }
    return K;
}

int64_t fqz6_model_nout(const uint8_t *model_buf, size_t model_len) {
    Model m;
    if (!model_load_buf(&m, model_buf, model_len)) return -1;
    int64_t nout = (int64_t)m.nout;
    model_free(&m);
    return nout;
}

int64_t fqz6_default_model_len(void) {
    return (int64_t)sizeof(fqz6_default_model_data);
}

int64_t fqz6_default_model_copy(uint8_t *dst, size_t cap) {
    size_t n = sizeof(fqz6_default_model_data);
    if (!dst || cap < n) return -1;
    memcpy(dst, fqz6_default_model_data, n);
    return (int64_t)n;
}

// Encode reads [r0, r1) starting at base offset base_off into a fresh range stream.
static int64_t encode_range(const uint8_t *seqs, const uint8_t *quals, const uint64_t *lens, const uint32_t *chs,
                            size_t r0, size_t r1, uint64_t base_off, const Model *model, const uint8_t *qmap,
                            uint8_t *out, size_t out_cap) {
    QCtx qc;
    if (!qctx_init(&qc, model)) { qctx_free(&qc); return -4; }
    RangeEnc e; rc_enc_init(&e, 1 << 20);
    FeatState st;
    int64_t global_last88 = -1000000;
    uint16_t fv[NFEAT];
    uint8_t *sbuf = NULL; int sbuf_cap = 0;
    int K = model->nout;
    for (size_t r = r0; r < r1; r++) {
        int L = (int)lens[r];
        if (L <= 0) { free(sbuf); qctx_free(&qc); free(e.out); return -2; }
        if (L > sbuf_cap) { sbuf_cap = L; sbuf = (uint8_t*)realloc(sbuf, (size_t)L); if (!sbuf) { qctx_free(&qc); free(e.out); return -4; } }
        const uint8_t *seq = seqs + base_off;
        const uint8_t *qual = quals + base_off;
        for (int i = 0; i < L; i++) sbuf[i] = (uint8_t)base_code(seq[i]);
        int ch = (int)chs[r];
        int l88 = (global_last88 < 0) ? 1000000 : (int)(base_off - global_last88);
        fs_init(&st, sbuf, L, ch, model->gmean5, model->gmean7, -l88, K);
        for (int t = 0; t < L; t++) {
            fs_compute(&st, fv);
            model_forward(model, fv, qc.logits, qc.xbuf, qc.h1buf, qc.h2buf);
            logits_to_freq(qc.logits, model->nout, qc.exp_table, qc.freq, qc.cum);
            int y = qmap[qual[t]];
            rc_encode_freq(&e, qc.cum[y], qc.freq[y], QTOT);
            fs_update(&st, (uint8_t)y);
        }
        if (st.last88 >= 0) global_last88 = base_off + st.last88;
        base_off += L;
    }
    rc_enc_finish(&e);
    free(sbuf);
    qctx_free(&qc);
    if (e.len > out_cap) { free(e.out); return -5; }
    memcpy(out, e.out, e.len);
    int64_t len = (int64_t)e.len;
    free(e.out);
    return len;
}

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

static void *enc_thread(void *arg) {
    Job *j = (Job *)arg;
    j->result = encode_range(j->seqs, j->quals, j->lens, j->chs, j->r0, j->r1, j->base_off, j->model, j->qmap, j->out, j->out_cap);
    return NULL;
}
static void *dec_thread(void *arg) {
    Job *j = (Job *)arg;
    j->result = decode_range(j->seqs, j->lens, j->chs, j->r0, j->r1, j->base_off, j->model, j->alphabet, j->stream, j->stream_len, j->out);
    return NULL;
}

int64_t fqz6_qual_encode_mt(const uint8_t *seqs, size_t seqs_len, const uint8_t *quals, size_t quals_len,
                            const uint64_t *lens, size_t lens_len, const uint32_t *chs, size_t chs_len,
                            uint64_t n, const uint8_t *model_buf, size_t model_len, int64_t nthreads,
                            uint8_t *out, size_t out_cap) {
    (void)seqs_len; (void)quals_len; (void)lens_len; (void)chs_len;
    if (!seqs || !quals || !lens || !chs || !model_buf || !out || n == 0) return -2;
    Model model;
    if (!model_load_buf(&model, model_buf, model_len)) return -1;
    uint64_t total = 0;
    for (size_t r = 0; r < n; r++) {
        if (lens[r] == 0 || lens[r] > 0x7FFFFFFFULL) { model_free(&model); return -2; }
        if (lens[r] > UINT64_MAX - total) { model_free(&model); return -2; }
        total += lens[r];
    }
    uint8_t alphabet[256], qmap[256];
    int K = model_alphabet(&model, alphabet, qmap);
    if (K <= 0 || K > 255) { model_free(&model); return -2; }
    for (uint64_t i = 0; i < total; i++) if (qmap[quals[i]] == 255) { model_free(&model); return -7; }
    int T = (int)nthreads;
    if (T < 1) T = 1;
    if (T > 16) T = 16;
    if ((uint64_t)T > n) T = (int)n;
    size_t bounds[17];
    split_reads(lens, (size_t)n, T, bounds);
    size_t hdr = (size_t)(1 + K + 1 + 4 * T);
    if (out_cap < hdr) { model_free(&model); return -3; }
    out[0] = (uint8_t)K;
    memcpy(out + 1, alphabet, (size_t)K);
    out[1 + K] = (uint8_t)T;
    Job jobs[16];
    pthread_t th[16];
    uint8_t *bufs[16];
    size_t caps[16];
    size_t pos = hdr;
    int err = 0;
    for (int t = 0; t < T; t++) {
        uint64_t boff = 0;
        for (size_t r = 0; r < bounds[t]; r++) boff += lens[r];
        caps[t] = (size_t)((total / (uint64_t)T) * 2 + 65536);
        bufs[t] = (uint8_t *)malloc(caps[t]);
        if (!bufs[t]) { err = 1; break; }
        jobs[t].seqs = seqs; jobs[t].quals = quals; jobs[t].lens = lens; jobs[t].chs = chs;
        jobs[t].model = &model; jobs[t].qmap = qmap; jobs[t].alphabet = alphabet;
        jobs[t].r0 = bounds[t]; jobs[t].r1 = bounds[t + 1]; jobs[t].base_off = boff;
        jobs[t].out = bufs[t]; jobs[t].out_cap = caps[t]; jobs[t].result = -99;
    }
    if (err) { for (int t = 0; t < T; t++) free(bufs[t]); model_free(&model); return -8; }
    if (T == 1) {
        enc_thread(&jobs[0]);
    } else {
        for (int t = 0; t < T; t++) pthread_create(&th[t], NULL, enc_thread, &jobs[t]);
        for (int t = 0; t < T; t++) pthread_join(th[t], NULL);
    }
    for (int t = 0; t < T; t++) {
        if (jobs[t].result < 0) { err = 1; break; }
        if (pos + (size_t)jobs[t].result > out_cap) { err = 1; break; }
        uint32_t l = (uint32_t)jobs[t].result;
        memcpy(out + 1 + K + 1 + 4 * t, &l, 4);
        memcpy(out + pos, bufs[t], (size_t)jobs[t].result);
        pos += (size_t)jobs[t].result;
    }
    for (int t = 0; t < T; t++) free(bufs[t]);
    model_free(&model);
    if (err) return -9;
    return (int64_t)pos;
}

int64_t fqz6_qual_decode_mt(const uint8_t *seqs, size_t seqs_len, const uint64_t *lens, size_t lens_len,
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

// Single-stream compatibility wrappers (T=1).
int64_t fqz6_qual_encode(const uint8_t *seqs, size_t seqs_len, const uint8_t *quals, size_t quals_len,
                         const uint64_t *lens, size_t lens_len, const uint32_t *chs, size_t chs_len,
                         uint64_t n, const uint8_t *model_buf, size_t model_len, uint8_t *out, size_t out_cap) {
    return fqz6_qual_encode_mt(seqs, seqs_len, quals, quals_len, lens, lens_len, chs, chs_len, n, model_buf, model_len, 1, out, out_cap);
}
int64_t fqz6_qual_decode(const uint8_t *seqs, size_t seqs_len, const uint64_t *lens, size_t lens_len,
                         const uint32_t *chs, size_t chs_len, uint64_t n,
                         const uint8_t *sec, size_t sec_len,
                         const uint8_t *model_buf, size_t model_len, uint8_t *out, size_t out_cap) {
    return fqz6_qual_decode_mt(seqs, seqs_len, lens, lens_len, chs, chs_len, n, sec, sec_len, model_buf, model_len, 1, out, out_cap);
}
