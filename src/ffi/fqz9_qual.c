// FQZ9 neural quality coder: learned embedding-MLP quality model over causal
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
#include "fqz9_model.h"

#define QTOT (1u << 20)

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
    uint64_t invW = (1ULL << 52) / W;
    uint32_t sum = 0; int kmax = 0; uint32_t fmax = 0;
    for (int k = 0; k < n; k++) {
        uint32_t f = (uint32_t)(((uint64_t)w[k] * invW) >> 32);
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
    int8_t *scratch;
    float logits[256];
    uint32_t freq[256], cum[256];
} QCtx;

static int qctx_init(QCtx *q, const Model *m) {
    build_exp_table(q->exp_table);
    q->scratch = (int8_t*)malloc((size_t)m->scratch_size);
    return q->scratch != NULL;
}
static void qctx_free(QCtx *q) { free(q->scratch); }

static int model_alphabet(const Model *m, uint8_t *alphabet, uint8_t *qmap) {
    if (!m->has_alphabet) return 0;
    int K = m->nout;
    memset(qmap, 255, 256);
    for (int i = 0; i < K; i++) { alphabet[i] = m->alphabet[i]; qmap[m->alphabet[i]] = (uint8_t)i; }
    return K;
}

int64_t fqz9_model_nout(const uint8_t *model_buf, size_t model_len) {
    Model m;
    if (!model_load_buf(&m, model_buf, model_len)) return -1;
    int64_t nout = (int64_t)m.nout;
    model_free(&m);
    return nout;
}

int64_t fqz9_default_model_len(void) {
    return (int64_t)sizeof(fqz9_default_model_data);
}

int64_t fqz9_default_model_copy(uint8_t *dst, size_t cap) {
    size_t n = sizeof(fqz9_default_model_data);
    if (!dst || cap < n) return -1;
    memcpy(dst, fqz9_default_model_data, n);
    return (int64_t)n;
}

// Encode reads [r0, r1) starting at base offset base_off into a fresh range stream.
// With use_off, seq/qual bytes are read from raw at seq_off[r]/qual_off[r]; otherwise
// from contiguous seqs/quals at base_off. On success returns 0 and stores the malloc'd
// stream in *out_ptr / *out_len (caller frees).
static int encode_range(const uint8_t *seqs, const uint8_t *quals, const uint8_t *raw,
                        const uint64_t *seq_off, const uint64_t *qual_off, int use_off,
                        const uint64_t *lens, const uint32_t *chs,
                        size_t r0, size_t r1, uint64_t base_off, const Model *model, const uint8_t *qmap,
                        uint8_t **out_ptr, size_t *out_len) {
    QCtx qc;
    if (!qctx_init(&qc, model)) return -4;
    RangeEnc e; rc_enc_init(&e, 1 << 20);
    FeatState st;
    int64_t global_last88 = -1000000;
    uint16_t fv[NFEAT];
    uint8_t *sbuf = NULL; int sbuf_cap = 0;
    int K = model->nout;
    for (size_t r = r0; r < r1; r++) {
        int L = (int)lens[r];
        if (L > sbuf_cap) { sbuf_cap = L; sbuf = (uint8_t*)realloc(sbuf, (size_t)L); }
        const uint8_t *seq = use_off ? raw + seq_off[r] : seqs + base_off;
        const uint8_t *qual = use_off ? raw + qual_off[r] : quals + base_off;
        for (int i = 0; i < L; i++) sbuf[i] = (uint8_t)base_code(seq[i]);
        int ch = (int)chs[r];
        int l88 = (global_last88 < 0) ? 1000000 : (int)(base_off - global_last88);
        fs_init(&st, sbuf, L, ch, model->gmean5, model->gmean7, -l88, K);
        for (int t = 0; t < L; t++) {
            fs_compute(&st, fv);
            model_forward(model, fv, qc.logits, qc.scratch);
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
    *out_ptr = e.out;
    *out_len = e.len;
    return 0;
}

static int decode_range(const uint8_t *seqs, const uint8_t *raw,
                        const uint64_t *seq_off, const uint64_t *qual_off, int use_off,
                        const uint64_t *lens, const uint32_t *chs,
                        size_t r0, size_t r1, uint64_t base_off, const Model *model, const uint8_t *alphabet,
                        const uint8_t *stream, size_t stream_len, uint8_t *out) {
    QCtx qc;
    if (!qctx_init(&qc, model)) return -5;
    RangeDec d; rc_dec_init(&d, stream, stream_len);
    FeatState st;
    int64_t global_last88 = -1000000;
    uint16_t fv[NFEAT];
    uint8_t *sbuf = NULL; int sbuf_cap = 0;
    int K = model->nout;
    for (size_t r = r0; r < r1; r++) {
        int L = (int)lens[r];
        if (L > sbuf_cap) { sbuf_cap = L; sbuf = (uint8_t*)realloc(sbuf, (size_t)L); }
        const uint8_t *seq = use_off ? raw + seq_off[r] : seqs + base_off;
        uint8_t *dst = use_off ? out + qual_off[r] : out + base_off;
        for (int i = 0; i < L; i++) sbuf[i] = (uint8_t)base_code(seq[i]);
        int ch = (int)chs[r];
        int l88 = (global_last88 < 0) ? 1000000 : (int)(base_off - global_last88);
        fs_init(&st, sbuf, L, ch, model->gmean5, model->gmean7, -l88, K);
        for (int t = 0; t < L; t++) {
            fs_compute(&st, fv);
            model_forward(model, fv, qc.logits, qc.scratch);
            logits_to_freq(qc.logits, model->nout, qc.exp_table, qc.freq, qc.cum);
            uint32_t y = rc_decode_freq(&d, QTOT, qc.cum, qc.freq, model->nout);
            dst[t] = alphabet[y];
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
    const uint8_t *seqs, *quals, *raw;
    const uint64_t *seq_off, *qual_off;
    int use_off;
    const uint64_t *lens;
    const uint32_t *chs;
    const Model *model;
    const uint8_t *qmap;
    const uint8_t *alphabet;
    size_t r0, r1;
    uint64_t base_off;
    uint8_t *out;
    size_t out_cap;
    uint8_t *alloc_out;
    size_t alloc_len;
    const uint8_t *stream;
    size_t stream_len;
    int64_t result;
} Job;

static void *enc_thread(void *arg) {
    Job *j = (Job *)arg;
    j->alloc_out = NULL; j->alloc_len = 0;
    j->result = encode_range(j->seqs, j->quals, j->raw, j->seq_off, j->qual_off, j->use_off,
                             j->lens, j->chs, j->r0, j->r1, j->base_off, j->model, j->qmap,
                             &j->alloc_out, &j->alloc_len);
    return NULL;
}
static void *dec_thread(void *arg) {
    Job *j = (Job *)arg;
    j->result = decode_range(j->seqs, j->raw, j->seq_off, j->qual_off, j->use_off,
                             j->lens, j->chs, j->r0, j->r1, j->base_off, j->model, j->alphabet,
                             j->stream, j->stream_len, j->out);
    return NULL;
}

static int64_t fqz9_qual_encode_common(const uint8_t *seqs, const uint8_t *quals, const uint8_t *raw,
                                       const uint64_t *seq_off, const uint64_t *qual_off, int use_off,
                                       const uint64_t *lens, const uint32_t *chs, uint64_t n,
                                       const uint8_t *model_buf, size_t model_len, int64_t nthreads,
                                       uint8_t *out, size_t out_cap) {
    Model model;
    if (!model_load_buf(&model, model_buf, model_len)) return -1;
    uint64_t total = 0;
    for (size_t r = 0; r < n; r++) total += lens[r];
    uint8_t alphabet[256], qmap[256];
    int K = model_alphabet(&model, alphabet, qmap);
    if (K <= 0 || K > 255) { model_free(&model); return -2; }
    if (use_off) {
        for (uint64_t r = 0; r < n; r++) {
            const uint8_t *q = raw + qual_off[r];
            uint64_t L = lens[r];
            for (uint64_t i = 0; i < L; i++) if (qmap[q[i]] == 255) { model_free(&model); return -7; }
        }
    } else {
        for (uint64_t i = 0; i < total; i++) if (qmap[quals[i]] == 255) { model_free(&model); return -7; }
    }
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
    for (int t = 0; t < T; t++) {
        uint64_t boff = 0;
        for (size_t r = 0; r < bounds[t]; r++) boff += lens[r];
        jobs[t].seqs = seqs; jobs[t].quals = quals; jobs[t].raw = raw;
        jobs[t].seq_off = seq_off; jobs[t].qual_off = qual_off; jobs[t].use_off = use_off;
        jobs[t].lens = lens; jobs[t].chs = chs;
        jobs[t].model = &model; jobs[t].qmap = qmap; jobs[t].alphabet = alphabet;
        jobs[t].r0 = bounds[t]; jobs[t].r1 = bounds[t + 1]; jobs[t].base_off = boff;
        jobs[t].out = out; jobs[t].out_cap = out_cap;
        jobs[t].alloc_out = NULL; jobs[t].alloc_len = 0;
        jobs[t].stream = NULL; jobs[t].stream_len = 0; jobs[t].result = -99;
    }
    if (T == 1) {
        enc_thread(&jobs[0]);
    } else {
        for (int t = 0; t < T; t++) pthread_create(&th[t], NULL, enc_thread, &jobs[t]);
        for (int t = 0; t < T; t++) pthread_join(th[t], NULL);
    }
    int err = 0;
    size_t pos = hdr;
    for (int t = 0; t < T; t++) {
        if (jobs[t].result < 0) { err = 1; break; }
        if (pos + jobs[t].alloc_len > out_cap) { err = 2; break; }
        pos += jobs[t].alloc_len;
    }
    if (err == 0) {
        pos = hdr;
        for (int t = 0; t < T; t++) {
            uint32_t l = (uint32_t)jobs[t].alloc_len;
            memcpy(out + 1 + K + 1 + 4 * t, &l, 4);
            if (jobs[t].alloc_len) memcpy(out + pos, jobs[t].alloc_out, jobs[t].alloc_len);
            pos += jobs[t].alloc_len;
        }
    }
    for (int t = 0; t < T; t++) free(jobs[t].alloc_out);
    model_free(&model);
    if (err == 1) return -9;
    if (err == 2) return -5;
    return (int64_t)pos;
}

static int64_t fqz9_qual_decode_common(const uint8_t *seqs, uint8_t *raw,
                                       const uint64_t *seq_off, const uint64_t *qual_off, int use_off,
                                       const uint64_t *lens, const uint32_t *chs, uint64_t n,
                                       const uint8_t *sec, size_t sec_len,
                                       const uint8_t *model_buf, size_t model_len, int64_t nthreads,
                                       uint8_t *out, size_t out_cap) {
    (void)nthreads;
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
    for (size_t r = 0; r < n; r++) total += lens[r];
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
        jobs[t].seqs = seqs; jobs[t].quals = NULL; jobs[t].raw = raw;
        jobs[t].seq_off = seq_off; jobs[t].qual_off = qual_off; jobs[t].use_off = use_off;
        jobs[t].lens = lens; jobs[t].chs = chs;
        jobs[t].model = &model; jobs[t].qmap = NULL; jobs[t].alphabet = alphabet;
        jobs[t].r0 = bounds[t]; jobs[t].r1 = bounds[t + 1]; jobs[t].base_off = boff;
        jobs[t].stream = sec + pos; jobs[t].stream_len = l;
        jobs[t].out = out; jobs[t].out_cap = out_cap;
        jobs[t].alloc_out = NULL; jobs[t].alloc_len = 0; jobs[t].result = -99;
        pos += l;
    }
    if (pos != sec_len) { model_free(&model); return -2; }
    if (T == 1) {
        dec_thread(&jobs[0]);
    } else {
        for (int t = 0; t < T; t++) pthread_create(&th[t], NULL, dec_thread, &jobs[t]);
        for (int t = 0; t < T; t++) pthread_join(th[t], NULL);
    }
    model_free(&model);
    for (int t = 0; t < T; t++) if (jobs[t].result != 0) return -6;
    return (int64_t)total;
}

int64_t fqz9_qual_encode_mt(const uint8_t *seqs, size_t seqs_len, const uint8_t *quals, size_t quals_len,
                            const uint64_t *lens, size_t lens_len, const uint32_t *chs, size_t chs_len,
                            uint64_t n, const uint8_t *model_buf, size_t model_len, int64_t nthreads,
                            uint8_t *out, size_t out_cap) {
    (void)seqs_len; (void)quals_len; (void)lens_len; (void)chs_len;
    return fqz9_qual_encode_common(seqs, quals, NULL, NULL, NULL, 0, lens, chs, n,
                                   model_buf, model_len, nthreads, out, out_cap);
}

int64_t fqz9_qual_encode_mt_off(const uint8_t *raw, size_t raw_len,
                                const uint64_t *seq_off, size_t seq_off_len,
                                const uint64_t *qual_off, size_t qual_off_len,
                                const uint64_t *lens, size_t lens_len,
                                const uint32_t *chs, size_t chs_len,
                                uint64_t n, const uint8_t *model_buf, size_t model_len,
                                int64_t nthreads, uint8_t *out, size_t out_cap) {
    (void)raw_len; (void)seq_off_len; (void)qual_off_len; (void)lens_len; (void)chs_len;
    return fqz9_qual_encode_common(NULL, NULL, raw, seq_off, qual_off, 1, lens, chs, n,
                                   model_buf, model_len, nthreads, out, out_cap);
}

int64_t fqz9_qual_decode_mt(const uint8_t *seqs, size_t seqs_len, const uint64_t *lens, size_t lens_len,
                            const uint32_t *chs, size_t chs_len, uint64_t n,
                            const uint8_t *sec, size_t sec_len,
                            const uint8_t *model_buf, size_t model_len, int64_t nthreads,
                            uint8_t *out, size_t out_cap) {
    (void)seqs_len; (void)lens_len; (void)chs_len;
    return fqz9_qual_decode_common(seqs, NULL, NULL, NULL, 0, lens, chs, n,
                                   sec, sec_len, model_buf, model_len, nthreads, out, out_cap);
}

int64_t fqz9_qual_decode_mt_off(uint8_t *buf, size_t buf_len,
                                const uint64_t *seq_off, size_t seq_off_len,
                                const uint64_t *qual_off, size_t qual_off_len,
                                const uint64_t *lens, size_t lens_len,
                                const uint32_t *chs, size_t chs_len,
                                uint64_t n, const uint8_t *sec, size_t sec_len,
                                const uint8_t *model_buf, size_t model_len, int64_t nthreads) {
    (void)buf_len; (void)seq_off_len; (void)qual_off_len; (void)lens_len; (void)chs_len;
    return fqz9_qual_decode_common(NULL, buf, seq_off, qual_off, 1, lens, chs, n,
                                   sec, sec_len, model_buf, model_len, nthreads, buf, buf_len);
}

// Single-stream compatibility wrappers (T=1).
int64_t fqz9_qual_encode(const uint8_t *seqs, size_t seqs_len, const uint8_t *quals, size_t quals_len,
                         const uint64_t *lens, size_t lens_len, const uint32_t *chs, size_t chs_len,
                         uint64_t n, const uint8_t *model_buf, size_t model_len, uint8_t *out, size_t out_cap) {
    return fqz9_qual_encode_mt(seqs, seqs_len, quals, quals_len, lens, lens_len, chs, chs_len, n, model_buf, model_len, 1, out, out_cap);
}
int64_t fqz9_qual_decode(const uint8_t *seqs, size_t seqs_len, const uint64_t *lens, size_t lens_len,
                         const uint32_t *chs, size_t chs_len, uint64_t n,
                         const uint8_t *sec, size_t sec_len,
                         const uint8_t *model_buf, size_t model_len, uint8_t *out, size_t out_cap) {
    return fqz9_qual_decode_mt(seqs, seqs_len, lens, lens_len, chs, chs_len, n, sec, sec_len, model_buf, model_len, 1, out, out_cap);
}
