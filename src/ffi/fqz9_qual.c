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
#include <stdatomic.h>
#include <sched.h>
#include <unistd.h>
#include "rc.h"
#include "model.h"
#include "featstate.h"
#include "featstate_split.h"
#include "fast_split.h"
#include "fqz9_model.h"

#define QTOT (1u << 20)
#define SPLIT_MIN_BASES 4096

static inline uint32_t base_code(uint8_t c) { return c == 'A' ? 0 : c == 'C' ? 1 : c == 'G' ? 2 : 3; }

// exp(-d/256)*65536+0.5 is 0 for all d >= 3017, so the table only needs 3017
// entries; storing w-1 in uint16 keeps w=65536 for d=0 and w=1 for d>=3017.
#define EXP_TABLE_N 3017
static void build_exp_table(uint16_t *t) {
    for (int d = 0; d < EXP_TABLE_N; d++) {
        double v = exp(-(double)d / 256.0) * 65536.0;
        uint32_t w = (uint32_t)(v + 0.5);
        if (w < 1) w = 1;
        t[d] = (uint16_t)(w - 1);
    }
}

static void logits_to_freq(const float *logits, int n, const uint16_t *exp_table, uint32_t *freq, uint32_t *cum) {
    float mx = logits[0];
#ifdef __ARM_NEON
    if (n >= 8) {
        float32x4_t vm = vld1q_f32(logits);
        for (int k = 4; k + 4 <= n; k += 4) vm = vmaxq_f32(vm, vld1q_f32(logits + k));
        mx = vmaxvq_f32(vm);
        for (int k = n - (n & 3); k < n; k++) if (logits[k] > mx) mx = logits[k];
    } else {
        for (int k = 1; k < n; k++) if (logits[k] > mx) mx = logits[k];
    }
#else
    for (int k = 1; k < n; k++) if (logits[k] > mx) mx = logits[k];
#endif
    uint32_t w[256];
    int32_t di[256];
#ifdef __ARM_NEON
    float32x4_t vmx = vdupq_n_f32(mx);
    float32x4_t v256 = vdupq_n_f32(256.0f);
    int32x4_t vzero = vdupq_n_s32(0), vmax = vdupq_n_s32(EXP_TABLE_N - 1);
    int k = 0;
    for (; k + 4 <= n; k += 4) {
        float32x4_t l = vld1q_f32(logits + k);
        float32x4_t d = vmulq_f32(vsubq_f32(vmx, l), v256);
        int32x4_t i = vcvtq_s32_f32(d);
        i = vminq_s32(vmaxq_s32(i, vzero), vmax);
        vst1q_s32(di + k, i);
    }
    for (; k < n; k++) {
        float d = (mx - logits[k]) * 256.0f;
        int v = (int)d; if (v < 0) v = 0; if (v > EXP_TABLE_N - 1) v = EXP_TABLE_N - 1;
        di[k] = v;
    }
#else
    for (int k = 0; k < n; k++) {
        float d = (mx - logits[k]) * 256.0f;
        int v = (int)d; if (v < 0) v = 0; if (v > EXP_TABLE_N - 1) v = EXP_TABLE_N - 1;
        di[k] = v;
    }
#endif
    uint64_t W0 = 0, W1 = 0, W2 = 0, W3 = 0;
    int j = 0;
    for (; j + 4 <= n; j += 4) {
        uint32_t w0 = (uint32_t)exp_table[di[j]] + 1;
        uint32_t w1 = (uint32_t)exp_table[di[j + 1]] + 1;
        uint32_t w2 = (uint32_t)exp_table[di[j + 2]] + 1;
        uint32_t w3 = (uint32_t)exp_table[di[j + 3]] + 1;
        w[j] = w0; w[j + 1] = w1; w[j + 2] = w2; w[j + 3] = w3;
        W0 += w0; W1 += w1; W2 += w2; W3 += w3;
    }
    for (; j < n; j++) { w[j] = (uint32_t)exp_table[di[j]] + 1; W0 += w[j]; }
    uint64_t W = (W0 + W1) + (W2 + W3);
    uint64_t invW = (1ULL << 52) / W;
    uint32_t sum = 0; int kmax = 0; uint32_t fmax = 0;
    j = 0;
    for (; j + 4 <= n; j += 4) {
        uint32_t f0 = (uint32_t)(((uint64_t)w[j] * invW) >> 32); if (f0 < 1) f0 = 1;
        uint32_t f1 = (uint32_t)(((uint64_t)w[j + 1] * invW) >> 32); if (f1 < 1) f1 = 1;
        uint32_t f2 = (uint32_t)(((uint64_t)w[j + 2] * invW) >> 32); if (f2 < 1) f2 = 1;
        uint32_t f3 = (uint32_t)(((uint64_t)w[j + 3] * invW) >> 32); if (f3 < 1) f3 = 1;
        freq[j] = f0; freq[j + 1] = f1; freq[j + 2] = f2; freq[j + 3] = f3;
        uint32_t a = f0 + f1, b = f2 + f3;
        uint32_t s1 = sum + f0, s2 = sum + a, s3 = s2 + f2;
        cum[j] = sum; cum[j + 1] = s1; cum[j + 2] = s2; cum[j + 3] = s3;
        sum = s2 + b;
        uint32_t m0 = f0; int k0 = j;
        if (f1 > m0) { m0 = f1; k0 = j + 1; }
        if (f2 > m0) { m0 = f2; k0 = j + 2; }
        if (f3 > m0) { m0 = f3; k0 = j + 3; }
        if (m0 > fmax) { fmax = m0; kmax = k0; }
    }
    for (; j < n; j++) {
        uint32_t f = (uint32_t)(((uint64_t)w[j] * invW) >> 32);
        if (f < 1) f = 1;
        freq[j] = f; cum[j] = sum; sum += f;
        if (f > fmax) { fmax = f; kmax = j; }
    }
    if (sum < QTOT) {
        uint32_t delta = QTOT - sum;
        freq[kmax] += delta;
        for (int k = kmax + 1; k < n; k++) cum[k] += delta;
    } else if (sum > QTOT) {
        uint32_t excess = sum - QTOT;
        if (freq[kmax] > excess + 1) {
            freq[kmax] -= excess;
            for (int k = kmax + 1; k < n; k++) cum[k] -= excess;
        } else {
            for (int k = 0; k < n && excess > 0; k++) {
                if (k != kmax && freq[k] > 1) {
                    uint32_t d = freq[k] - 1; if (d > excess) d = excess;
                    freq[k] -= d; excess -= d;
                }
            }
            uint32_t c = 0;
            for (int k = 0; k < n; k++) { cum[k] = c; c += freq[k]; }
        }
    }
}

typedef struct {
    uint16_t exp_table[EXP_TABLE_N];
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
            rc_encode_freq_20(&e, qc.cum[y], qc.freq[y]);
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
            uint32_t y = rc_decode_freq_20(&d, qc.cum, qc.freq, model->nout);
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

#if FAST_SPLIT_AVAILABLE
// Split pipeline: a helper thread computes sequence-only features and the
// W0_seq half of layer 0 into a ring; the main thread computes quality
// features, the W0_qual half, layers 1/2, logits_to_freq and the range coder.
// Each stream uses one helper, so T streams use up to 2T worker threads.
#define SPLIT_RING_SIZE 1024

// Enable the two-thread pipeline only when the host has idle cores for it
// (load average + 2T <= online CPUs); otherwise keep the original path so a
// concurrent workload is not starved. ONTZIP_SPLIT=1/0 forces the choice.
static int split_should_use(int T) {
    const char *env = getenv("ONTZIP_SPLIT");
    if (env) {
        if (env[0] == '1') return 1;
        if (env[0] == '0') return 0;
    }
    long ncpu = sysconf(_SC_NPROCESSORS_ONLN);
    if (ncpu < 1) ncpu = 1;
    double load = 0.0;
    if (getloadavg(&load, 1) != 1) load = 0.0;
    return (load + 2.0 * (double)T <= (double)ncpu) ? 1 : 0;
}

typedef struct {
    int32_t acc[192];
    int32_t match_prev_t;
    int32_t pad[15];
} SplitEntry;

typedef struct {
    SplitEntry entries[SPLIT_RING_SIZE];
    _Alignas(64) _Atomic uint32_t head;
    _Alignas(64) _Atomic uint32_t req;
    _Alignas(64) _Atomic uint32_t done;
    _Alignas(64) _Atomic uint32_t stop;
    _Alignas(64) _Atomic int main_waiting;
    _Alignas(64) int8_t res[64];
    pthread_mutex_t mu;
    pthread_cond_t cond_data;
    const Model *model;
    const FastModel *fm;
    const uint8_t *seqs, *raw;
    const uint64_t *seq_off;
    int use_off;
    const uint64_t *lens;
    const uint32_t *chs;
    size_t r0, r1;
    uint64_t base_off;
    uint64_t total_bases;
    int K;
    const int8_t *xq;
    uint8_t *hsbuf;
    int8_t *hxseq;
} SplitRing;

static inline void split_cpu_relax(void) {
#if defined(__aarch64__)
    __asm__ volatile("yield" ::: "memory");
#elif defined(__x86_64__)
    __builtin_ia32_pause();
#else
    __asm__ volatile("" ::: "memory");
#endif
}

// Short spin first (low latency when the peer is running), then sleep on a
// condition variable so a descheduled peer does not cause spin storms.
static void split_main_wait(SplitRing *rg, uint32_t tail, uint32_t *head_cached) {
    for (int i = 0; i < 256; i++) {
        uint32_t h = atomic_load_explicit(&rg->head, memory_order_acquire);
        if (h != tail) { *head_cached = h; return; }
        split_cpu_relax();
    }
    pthread_mutex_lock(&rg->mu);
    atomic_store_explicit(&rg->main_waiting, 1, memory_order_seq_cst);
    for (;;) {
        uint32_t h = atomic_load_explicit(&rg->head, memory_order_acquire);
        if (h != tail) { *head_cached = h; break; }
        pthread_cond_wait(&rg->cond_data, &rg->mu);
    }
    atomic_store_explicit(&rg->main_waiting, 0, memory_order_seq_cst);
    pthread_mutex_unlock(&rg->mu);
}

static void *split_helper(void *arg) {
    SplitRing *rg = (SplitRing *)arg;
    const Model *m = rg->model;
    const FastModel *fm = rg->fm;
    int K = rg->K;
    uint8_t *sbuf = rg->hsbuf;
    int8_t *xseq = rg->hxseq;
    uint16_t fvs[FS_NFEAT];
    uint32_t head = 0;
    uint32_t req_seen = 0;
    uint64_t produced = 0;
    uint64_t total = rg->total_bases;
    uint64_t boff = rg->base_off;
    size_t r = rg->r0;
    int t = 0, L = 0;
    int in_read = 0;
    SeqState ss;
    for (;;) {
        uint32_t rq = atomic_load_explicit(&rg->req, memory_order_acquire);
        if (rq != req_seen) {
            SplitEntry *e = &rg->entries[req_seen & (SPLIT_RING_SIZE - 1)];
            l0_qual_t_tail64_dispatch(fm, rg->xq, e->acc, m->sW[0], m->b[0], m->inv_h[0], rg->res);
            req_seen++;
            atomic_store_explicit(&rg->done, req_seen, memory_order_release);
            continue;
        }
        if (atomic_load_explicit(&rg->stop, memory_order_acquire)) break;
        if (produced < total && head - req_seen < 2) {
            while (!in_read && r < rg->r1) {
                L = (int)rg->lens[r];
                if (L == 0) { r++; continue; }
                const uint8_t *seq = rg->use_off ? rg->raw + rg->seq_off[r] : rg->seqs + boff;
                memset(sbuf, 4, 16); memset(sbuf + 16 + L, 4, 16);
                for (int i = 0; i < L; i++) sbuf[16 + i] = (uint8_t)base_code(seq[i]);
                seq_init(&ss, sbuf + 16, L, (int)rg->chs[r], m->gmean5, m->gmean7, K);
                t = 0; in_read = 1;
            }
            if (!in_read) { produced = total; continue; }
            SplitEntry *e = &rg->entries[head & (SPLIT_RING_SIZE - 1)];
            int mpt = -1;
            seq_compute(&ss, fvs, &mpt);
            build_x_seq(m, fm, fvs, xseq);
            l0_seq_t_dispatch(fm, xseq, e->acc);
            e->match_prev_t = mpt;
            head++;
            atomic_store_explicit(&rg->head, head, memory_order_seq_cst);
            if (atomic_load_explicit(&rg->main_waiting, memory_order_seq_cst)) {
                pthread_mutex_lock(&rg->mu);
                pthread_cond_signal(&rg->cond_data);
                pthread_mutex_unlock(&rg->mu);
            }
            seq_update(&ss);
            produced++;
            t++;
            if (t == L) { boff += (uint64_t)L; r++; in_read = 0; }
            continue;
        }
        split_cpu_relax();
    }
    return NULL;
}

static int encode_range_split(const uint8_t *seqs, const uint8_t *quals, const uint8_t *raw,
                              const uint64_t *seq_off, const uint64_t *qual_off, int use_off,
                              const uint64_t *lens, const uint32_t *chs,
                              size_t r0, size_t r1, uint64_t base_off, const Model *model,
                              const FastModel *fm, const uint8_t *qmap,
                              uint8_t **out_ptr, size_t *out_len) {
    QCtx qc;
    if (!qctx_init(&qc, model)) return -4;
    int maxL = 0;
    for (size_t r = r0; r < r1; r++) if ((int)lens[r] > maxL) maxL = (int)lens[r];
    uint8_t *hsbuf = (uint8_t*)malloc((size_t)maxL + 32);
    uint8_t *sbuf = (uint8_t*)malloc((size_t)maxL + 32);
    int8_t *hxseq = (int8_t*)calloc((size_t)fm->D_seq_pad, 1);
    int8_t *xqual = (int8_t*)calloc((size_t)fm->D_qual_pad, 1);
    SplitRing *rg = (SplitRing*)calloc(1, sizeof(SplitRing));
    if (!hsbuf || !sbuf || !hxseq || !xqual || !rg) {
        free(hsbuf); free(sbuf); free(hxseq); free(xqual); free(rg); qctx_free(&qc); return -4;
    }
    pthread_mutex_init(&rg->mu, NULL);
    pthread_cond_init(&rg->cond_data, NULL);
    rg->model = model; rg->fm = fm; rg->seqs = seqs; rg->raw = raw; rg->seq_off = seq_off;
    rg->use_off = use_off; rg->lens = lens; rg->chs = chs; rg->r0 = r0; rg->r1 = r1;
    rg->base_off = base_off; rg->K = model->nout; rg->hsbuf = hsbuf; rg->hxseq = hxseq;
    rg->xq = xqual;
    uint64_t total_bases = 0;
    for (size_t r = r0; r < r1; r++) total_bases += lens[r];
    rg->total_bases = total_bases;
    pthread_t th;
    if (pthread_create(&th, NULL, split_helper, rg) != 0) {
        pthread_mutex_destroy(&rg->mu); pthread_cond_destroy(&rg->cond_data);
        free(hsbuf); free(sbuf); free(hxseq); free(xqual); free(rg); qctx_free(&qc); return -4;
    }
    RangeEnc e; rc_enc_init(&e, 1 << 20);
    QualState qs;
    int64_t global_last88 = -1000000;
    uint16_t fvq[FS_NFEAT];
    int8_t *h0 = qc.scratch + model->Dpad;
    int8_t *h1 = h0 + model->Hpad[0];
    int K = model->nout;
    uint32_t tail = 0, head_cached = 0, req_cnt = 0;
    uint64_t boff = base_off;
    for (size_t r = r0; r < r1; r++) {
        int L = (int)lens[r];
        const uint8_t *seq = use_off ? raw + seq_off[r] : seqs + boff;
        const uint8_t *qual = use_off ? raw + qual_off[r] : quals + boff;
        memset(sbuf, 4, 16); memset(sbuf + 16 + L, 4, 16);
        for (int i = 0; i < L; i++) sbuf[16 + i] = (uint8_t)base_code(seq[i]);
        const uint8_t *sp = sbuf + 16;
        int l88 = (global_last88 < 0) ? 1000000 : (int)(boff - global_last88);
        qual_init(&qs, sp, L, K, -l88, model->gmean5, model->gmean7);
        for (int t = 0; t < L; t++) {
            if (tail == head_cached) split_main_wait(rg, tail, &head_cached);
            SplitEntry *en = &rg->entries[tail & (SPLIT_RING_SIZE - 1)];
            qual_compute(&qs, fvq, en->match_prev_t);
            build_x_qual(model, fm, fvq, xqual);
            atomic_store_explicit(&rg->req, req_cnt + 1, memory_order_release);
            l0_qual_t_main128_dispatch(fm, xqual, en->acc, model->sW[0], model->b[0], model->inv_h[0], h0);
            while (atomic_load_explicit(&rg->done, memory_order_acquire) != req_cnt + 1) split_cpu_relax();
            memcpy(h0 + 128, rg->res, 64);
            req_cnt++;
            tail++;
            if (fm->t_ok) l0_192_t(fm->W1_t, h0, model->sW[1], model->b[1], model->inv_h[1], h1);
            else l0_192(model->W[1], h0, 192, model->sW[1], model->b[1], model->inv_h[1], h1);
            out_rows8_192(model->Wout, h1, model->nout, model->s_Wout, model->bout, qc.logits);
            logits_to_freq(qc.logits, model->nout, qc.exp_table, qc.freq, qc.cum);
            int y = qmap[qual[t]];
            rc_encode_freq_20(&e, qc.cum[y], qc.freq[y]);
            qual_update(&qs, (uint8_t)y);
        }
        if (qs.last88 >= 0) global_last88 = boff + qs.last88;
        boff += L;
    }
    rc_enc_finish(&e);
    atomic_store_explicit(&rg->stop, 1, memory_order_release);
    pthread_join(th, NULL);
    pthread_mutex_destroy(&rg->mu); pthread_cond_destroy(&rg->cond_data);
    free(sbuf); free(hsbuf); free(hxseq); free(xqual); free(rg);
    qctx_free(&qc);
    *out_ptr = e.out;
    *out_len = e.len;
    return 0;
}

static int decode_range_split(const uint8_t *seqs, const uint8_t *raw,
                              const uint64_t *seq_off, const uint64_t *qual_off, int use_off,
                              const uint64_t *lens, const uint32_t *chs,
                              size_t r0, size_t r1, uint64_t base_off, const Model *model,
                              const FastModel *fm, const uint8_t *alphabet,
                              const uint8_t *stream, size_t stream_len, uint8_t *out) {
    QCtx qc;
    if (!qctx_init(&qc, model)) return -5;
    int maxL = 0;
    for (size_t r = r0; r < r1; r++) if ((int)lens[r] > maxL) maxL = (int)lens[r];
    uint8_t *hsbuf = (uint8_t*)malloc((size_t)maxL + 32);
    uint8_t *sbuf = (uint8_t*)malloc((size_t)maxL + 32);
    int8_t *hxseq = (int8_t*)calloc((size_t)fm->D_seq_pad, 1);
    int8_t *xqual = (int8_t*)calloc((size_t)fm->D_qual_pad, 1);
    SplitRing *rg = (SplitRing*)calloc(1, sizeof(SplitRing));
    if (!hsbuf || !sbuf || !hxseq || !xqual || !rg) {
        free(hsbuf); free(sbuf); free(hxseq); free(xqual); free(rg); qctx_free(&qc); return -5;
    }
    pthread_mutex_init(&rg->mu, NULL);
    pthread_cond_init(&rg->cond_data, NULL);
    rg->model = model; rg->fm = fm; rg->seqs = seqs; rg->raw = raw; rg->seq_off = seq_off;
    rg->use_off = use_off; rg->lens = lens; rg->chs = chs; rg->r0 = r0; rg->r1 = r1;
    rg->base_off = base_off; rg->K = model->nout; rg->hsbuf = hsbuf; rg->hxseq = hxseq;
    rg->xq = xqual;
    uint64_t total_bases = 0;
    for (size_t r = r0; r < r1; r++) total_bases += lens[r];
    rg->total_bases = total_bases;
    pthread_t th;
    if (pthread_create(&th, NULL, split_helper, rg) != 0) {
        pthread_mutex_destroy(&rg->mu); pthread_cond_destroy(&rg->cond_data);
        free(hsbuf); free(sbuf); free(hxseq); free(xqual); free(rg); qctx_free(&qc); return -5;
    }
    RangeDec d; rc_dec_init(&d, stream, stream_len);
    QualState qs;
    int64_t global_last88 = -1000000;
    uint16_t fvq[FS_NFEAT];
    int8_t *h0 = qc.scratch + model->Dpad;
    int8_t *h1 = h0 + model->Hpad[0];
    int K = model->nout;
    uint32_t tail = 0, head_cached = 0, req_cnt = 0;
    uint64_t boff = base_off;
    for (size_t r = r0; r < r1; r++) {
        int L = (int)lens[r];
        const uint8_t *seq = use_off ? raw + seq_off[r] : seqs + boff;
        uint8_t *dst = use_off ? out + qual_off[r] : out + boff;
        memset(sbuf, 4, 16); memset(sbuf + 16 + L, 4, 16);
        for (int i = 0; i < L; i++) sbuf[16 + i] = (uint8_t)base_code(seq[i]);
        const uint8_t *sp = sbuf + 16;
        int l88 = (global_last88 < 0) ? 1000000 : (int)(boff - global_last88);
        qual_init(&qs, sp, L, K, -l88, model->gmean5, model->gmean7);
        for (int t = 0; t < L; t++) {
            if (tail == head_cached) split_main_wait(rg, tail, &head_cached);
            SplitEntry *en = &rg->entries[tail & (SPLIT_RING_SIZE - 1)];
            qual_compute(&qs, fvq, en->match_prev_t);
            build_x_qual(model, fm, fvq, xqual);
            atomic_store_explicit(&rg->req, req_cnt + 1, memory_order_release);
            l0_qual_t_main128_dispatch(fm, xqual, en->acc, model->sW[0], model->b[0], model->inv_h[0], h0);
            while (atomic_load_explicit(&rg->done, memory_order_acquire) != req_cnt + 1) split_cpu_relax();
            memcpy(h0 + 128, rg->res, 64);
            req_cnt++;
            tail++;
            if (fm->t_ok) l0_192_t(fm->W1_t, h0, model->sW[1], model->b[1], model->inv_h[1], h1);
            else l0_192(model->W[1], h0, 192, model->sW[1], model->b[1], model->inv_h[1], h1);
            out_rows8_192(model->Wout, h1, model->nout, model->s_Wout, model->bout, qc.logits);
            logits_to_freq(qc.logits, model->nout, qc.exp_table, qc.freq, qc.cum);
            uint32_t y = rc_decode_freq_20(&d, qc.cum, qc.freq, model->nout);
            dst[t] = alphabet[y];
            qual_update(&qs, (uint8_t)y);
        }
        if (qs.last88 >= 0) global_last88 = boff + qs.last88;
        boff += L;
    }
    atomic_store_explicit(&rg->stop, 1, memory_order_release);
    pthread_join(th, NULL);
    pthread_mutex_destroy(&rg->mu); pthread_cond_destroy(&rg->cond_data);
    free(sbuf); free(hsbuf); free(hxseq); free(xqual); free(rg);
    qctx_free(&qc);
    if (d.over != 0) return -6;
    return 0;
}
#endif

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
    const FastModel *fm;
    int use_split;
    int64_t result;
} Job;

static void *enc_thread(void *arg) {
    Job *j = (Job *)arg;
    j->alloc_out = NULL; j->alloc_len = 0;
#if FAST_SPLIT_AVAILABLE
    if (j->use_split) {
        j->result = encode_range_split(j->seqs, j->quals, j->raw, j->seq_off, j->qual_off, j->use_off,
                                       j->lens, j->chs, j->r0, j->r1, j->base_off, j->model, j->fm, j->qmap,
                                       &j->alloc_out, &j->alloc_len);
        return NULL;
    }
#endif
    j->result = encode_range(j->seqs, j->quals, j->raw, j->seq_off, j->qual_off, j->use_off,
                             j->lens, j->chs, j->r0, j->r1, j->base_off, j->model, j->qmap,
                             &j->alloc_out, &j->alloc_len);
    return NULL;
}
static void *dec_thread(void *arg) {
    Job *j = (Job *)arg;
#if FAST_SPLIT_AVAILABLE
    if (j->use_split) {
        j->result = decode_range_split(j->seqs, j->raw, j->seq_off, j->qual_off, j->use_off,
                                       j->lens, j->chs, j->r0, j->r1, j->base_off, j->model, j->fm, j->alphabet,
                                       j->stream, j->stream_len, j->out);
        return NULL;
    }
#endif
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
    FastModel fm;
#if FAST_SPLIT_AVAILABLE
    int split_ok = split_should_use(T);
#else
    int split_ok = 0;
#endif
    int fm_ok = (total >= SPLIT_MIN_BASES && split_ok) ? fast_model_init(&fm, &model) : 0;
    out[0] = (uint8_t)K;
    memcpy(out + 1, alphabet, (size_t)K);
    out[1 + K] = (uint8_t)T;
    Job jobs[16];
    pthread_t th[16];
    for (int t = 0; t < T; t++) {
        uint64_t boff = 0;
        for (size_t r = 0; r < bounds[t]; r++) boff += lens[r];
        uint64_t sbases = 0;
        for (size_t r = bounds[t]; r < bounds[t + 1]; r++) sbases += lens[r];
        jobs[t].seqs = seqs; jobs[t].quals = quals; jobs[t].raw = raw;
        jobs[t].seq_off = seq_off; jobs[t].qual_off = qual_off; jobs[t].use_off = use_off;
        jobs[t].lens = lens; jobs[t].chs = chs;
        jobs[t].model = &model; jobs[t].qmap = qmap; jobs[t].alphabet = alphabet;
        jobs[t].r0 = bounds[t]; jobs[t].r1 = bounds[t + 1]; jobs[t].base_off = boff;
        jobs[t].out = out; jobs[t].out_cap = out_cap;
        jobs[t].alloc_out = NULL; jobs[t].alloc_len = 0;
        jobs[t].stream = NULL; jobs[t].stream_len = 0; jobs[t].result = -99;
        jobs[t].fm = fm_ok ? &fm : NULL;
        jobs[t].use_split = (fm_ok && fm.split && sbases >= SPLIT_MIN_BASES);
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
    if (fm_ok) fast_model_free(&fm);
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
    FastModel fm;
#if FAST_SPLIT_AVAILABLE
    int split_ok = split_should_use(T);
#else
    int split_ok = 0;
#endif
    int fm_ok = (total >= SPLIT_MIN_BASES && split_ok) ? fast_model_init(&fm, &model) : 0;
    Job jobs[16];
    pthread_t th[16];
    size_t pos = hdr;
    for (int t = 0; t < T; t++) {
        uint32_t l = 0;
        memcpy(&l, sec + 1 + K + 1 + 4 * t, 4);
        if (pos + l > sec_len) { if (fm_ok) fast_model_free(&fm); model_free(&model); return -2; }
        uint64_t boff = 0;
        for (size_t r = 0; r < bounds[t]; r++) boff += lens[r];
        uint64_t sbases = 0;
        for (size_t r = bounds[t]; r < bounds[t + 1]; r++) sbases += lens[r];
        jobs[t].seqs = seqs; jobs[t].quals = NULL; jobs[t].raw = raw;
        jobs[t].seq_off = seq_off; jobs[t].qual_off = qual_off; jobs[t].use_off = use_off;
        jobs[t].lens = lens; jobs[t].chs = chs;
        jobs[t].model = &model; jobs[t].qmap = NULL; jobs[t].alphabet = alphabet;
        jobs[t].r0 = bounds[t]; jobs[t].r1 = bounds[t + 1]; jobs[t].base_off = boff;
        jobs[t].stream = sec + pos; jobs[t].stream_len = l;
        jobs[t].out = out; jobs[t].out_cap = out_cap;
        jobs[t].alloc_out = NULL; jobs[t].alloc_len = 0; jobs[t].result = -99;
        jobs[t].fm = fm_ok ? &fm : NULL;
        jobs[t].use_split = (fm_ok && fm.split && sbases >= SPLIT_MIN_BASES);
        pos += l;
    }
    if (pos != sec_len) { if (fm_ok) fast_model_free(&fm); model_free(&model); return -2; }
    if (T == 1) {
        dec_thread(&jobs[0]);
    } else {
        for (int t = 0; t < T; t++) pthread_create(&th[t], NULL, dec_thread, &jobs[t]);
        for (int t = 0; t < T; t++) pthread_join(th[t], NULL);
    }
    if (fm_ok) fast_model_free(&fm);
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
