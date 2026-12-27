#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <lzma.h>
#include "rc.h"
#include "hdr.h"
#include "smix.h"
#include "model.h"
#include "featstate.h"

static inline uint32_t base_code(uint8_t c) { return c=='A'?0:c=='C'?1:c=='G'?2:3; }
static inline uint8_t base_char(uint32_t s) { return s==0?'A':s==1?'C':s==2?'G':'T'; }

static uint8_t *read_all(FILE *f, size_t *len) {
    size_t cap = 1<<20, n = 0; uint8_t *buf = (uint8_t*)malloc(cap);
    for (;;) {
        if (n == cap) { cap *= 2; buf = (uint8_t*)realloc(buf, cap); }
        size_t r = fread(buf + n, 1, cap - n, f);
        if (r == 0) break;
        n += r;
    }
    *len = n; return buf;
}
static uint8_t *read_file(const char *path, size_t *len) {
    if (strcmp(path, "-") == 0) return read_all(stdin, len);
    FILE *f = fopen(path, "rb"); if (!f) { fprintf(stderr, "cannot open %s\n", path); exit(1); }
    uint8_t *b = read_all(f, len); fclose(f); return b;
}
static void write_file(const char *path, const uint8_t *buf, size_t len) {
    if (strcmp(path, "-") == 0) { fwrite(buf, 1, len, stdout); fflush(stdout); return; }
    FILE *f = fopen(path, "wb"); if (!f) { fprintf(stderr, "cannot write %s\n", path); exit(1); }
    fwrite(buf, 1, len, f); fclose(f);
}

static uint8_t *xz_compress_buf(const uint8_t *in, size_t in_len, size_t *out_len) {
    size_t bound = lzma_stream_buffer_bound(in_len);
    uint8_t *out = (uint8_t*)malloc(bound);
    size_t out_pos = 0;
    lzma_ret r = lzma_easy_buffer_encode(9 | LZMA_PRESET_EXTREME, LZMA_CHECK_CRC64, NULL, in, in_len, out, &out_pos, bound);
    if (r != LZMA_OK) { free(out); return NULL; }
    *out_len = out_pos; return out;
}
static uint8_t *xz_decompress_buf(const uint8_t *in, size_t in_len, size_t raw_len) {
    uint8_t *out = (uint8_t*)malloc(raw_len);
    uint64_t memlimit = UINT64_MAX;
    size_t in_pos = 0, out_pos = 0;
    lzma_ret r = lzma_stream_buffer_decode(&memlimit, 0, NULL, in, &in_pos, in_len, out, &out_pos, raw_len);
    if (r != LZMA_OK || out_pos != raw_len) { free(out); return NULL; }
    return out;
}
static double now_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

static void build_exp_table(uint32_t *t) {
    for (int d = 0; d < 4096; d++) {
        double v = exp(-(double)d / 256.0) * 65536.0;
        t[d] = (uint32_t)(v + 0.5);
    }
}
#define QTOT 65536
static void logits_to_freq(const float *logits, int n, const uint32_t *exp_table, uint32_t *freq, uint32_t *cum) {
    float mx = logits[0];
    for (int k = 1; k < n; k++) if (logits[k] > mx) mx = logits[k];
    uint64_t W = 0;
    uint32_t w[128];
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
static inline int get_ch(const uint8_t *raw, uint64_t hs, uint64_t he) {
    HdrFields f;
    if (parse_hdr(raw, hs, he, &f)) return (int)f.ch_val;
    return 0;
}

typedef struct {
    uint32_t exp_table[4096];
    int8_t *xbuf, *h1buf, *h2buf;
    float logits[128];
    uint32_t freq[128], cum[128];
} QCtx;

static void qctx_init(QCtx *q, const Model *m) {
    build_exp_table(q->exp_table);
    q->xbuf = (int8_t*)malloc(m->Dpad);
    q->h1buf = (int8_t*)malloc(m->H1pad);
    q->h2buf = (int8_t*)malloc(m->H2pad > 0 ? m->H2pad : 16);
}

static uint8_t *enc_quality(const Fastq *fq, const uint8_t *raw, const Model *model, QCtx *q, size_t *out_len) {
    RangeEnc e; rc_enc_init(&e, 1<<20);
    FeatState st;
    int64_t global_last88 = -1000000;
    int64_t base_off = 0;
    uint16_t fv[NFEAT];
    for (int r = 0; r < fq->n; r++) {
        int L = (int)fq->len[r];
        const uint8_t *seq = raw + fq->seq_start[r];
        const uint8_t *qual = raw + fq->qual_start[r];
        uint8_t *sbuf = (uint8_t*)malloc(L);
        for (int i = 0; i < L; i++) sbuf[i] = (uint8_t)base_code(seq[i]);
        int ch = get_ch(raw, fq->hdr_start[r], fq->hdr_end[r]);
        int l88 = (global_last88 < 0) ? 1000000 : (int)(base_off - global_last88);
        fs_init(&st, sbuf, L, ch, model->gmean5, model->gmean7, -l88);
        for (int t = 0; t < L; t++) {
            fs_compute(&st, fv);
            model_forward(model, fv, q->logits, q->xbuf, q->h1buf, q->h2buf);
            logits_to_freq(q->logits, model->nout, q->exp_table, q->freq, q->cum);
            uint8_t qb = qual[t];
            int y = (qb < 122) ? (qb - 34) : (qb - 35);
            rc_encode_freq(&e, q->cum[y], q->freq[y], QTOT);
            fs_update(&st, (uint8_t)y);
        }
        if (st.last88 >= 0) global_last88 = base_off + st.last88;
        base_off += L;
        free(sbuf);
    }
    rc_enc_finish(&e);
    *out_len = e.len;
    return e.out;
}

static uint8_t *dec_quality(const DecodedHdr *dh, const uint8_t *seq_all, const uint64_t *seq_off, const uint8_t *qsrc, size_t qlen, const Model *model, QCtx *q, size_t *out_len) {
    RangeDec d; rc_dec_init(&d, qsrc, qlen);
    FeatState st;
    int64_t global_last88 = -1000000;
    uint16_t fv[NFEAT];
    size_t total = 0;
    for (int r = 0; r < dh->n; r++) total += dh->lens[r];
    uint8_t *out = (uint8_t*)malloc(total);
    size_t pos = 0;
    for (int r = 0; r < dh->n; r++) {
        int L = (int)dh->lens[r];
        const uint8_t *seq = seq_all + seq_off[r];
        uint8_t *sbuf = (uint8_t*)malloc(L);
        for (int i = 0; i < L; i++) sbuf[i] = (uint8_t)base_code(seq[i]);
        int ch = 0;
        {
            const uint8_t *hp = dh->hdrs.p + dh->hdr_off[r];
            HdrFields f;
            if (parse_hdr(hp, 0, dh->hdr_len[r], &f)) ch = (int)f.ch_val;
        }
        int l88 = (global_last88 < 0) ? 1000000 : (int)(seq_off[r] - global_last88);
        fs_init(&st, sbuf, L, ch, model->gmean5, model->gmean7, -l88);
        for (int t = 0; t < L; t++) {
            fs_compute(&st, fv);
            model_forward(model, fv, q->logits, q->xbuf, q->h1buf, q->h2buf);
            logits_to_freq(q->logits, model->nout, q->exp_table, q->freq, q->cum);
            uint32_t y = rc_decode_freq(&d, QTOT, q->cum, q->freq, model->nout);
            out[pos++] = (y < 88) ? (uint8_t)(y + 34) : 123;
            fs_update(&st, (uint8_t)y);
        }
        if (st.last88 >= 0) global_last88 = (int64_t)seq_off[r] + st.last88;
        free(sbuf);
    }
    *out_len = total;
    return out;
}

static void put_u32(Buf *b, uint32_t v) { buf_bytes(b, (const uint8_t*)&v, 4); }
static void put_u64(Buf *b, uint64_t v) { buf_bytes(b, (const uint8_t*)&v, 8); }
static uint32_t get_u32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t get_u64(const uint8_t *p) { uint64_t v; memcpy(&v, p, 8); return v; }


typedef struct { size_t hdr, seq, qual, model, total, raw, reads, bases; double enc_ms, dec_ms, hdr_ms, seq_ms, qual_ms; } R3Stats;
static R3Stats g_stats;

static uint8_t *r3_encode_buf(const uint8_t *raw, size_t raw_len, const uint8_t *model_buf, size_t model_len, size_t *out_len, R3Stats *st) {
    Model model; if (!model_load_buf(&model, model_buf, model_len)) return NULL;
    Fastq fq; if (!parse_fastq(raw, raw_len, &fq)) return NULL;
    uint64_t total = 0; for (int i = 0; i < fq.n; i++) total += fq.len[i];
    double t0 = now_s();
    Buf hdr; buf_init(&hdr, 1<<20);
    uint8_t flags = enc_headers(&fq, &hdr);
    double t1 = now_s();
    RangeEnc se; rc_enc_init(&se, 1<<20);
    SMix sm; smix_init(&sm, total);
    for (int r = 0; r < fq.n; r++) {
        uint64_t hist = 0, prevb = 0;
        sm_reset_read(&sm);
        const uint8_t *seq = raw + fq.seq_start[r];
        for (uint64_t i = 0; i < fq.len[r]; i++) {
            uint32_t sym = base_code(seq[i]);
            smix_enc_base(&se, &sm, hist, prevb, sym);
            hist = ((hist << 2) | sym) & 0xFFFFFFFFFFULL;
            prevb = sym;
        }
    }
    rc_enc_finish(&se);
    double t2 = now_s();
    QCtx qc; qctx_init(&qc, &model);
    size_t qlen = 0;
    uint8_t *qout = enc_quality(&fq, raw, &model, &qc, &qlen);
    double t3 = now_s();
    size_t mcomp_len = 0;
    uint8_t *mcomp = xz_compress_buf(model_buf, model_len, &mcomp_len);
    size_t msec_len = model_len;
    if (mcomp) { flags |= 4; msec_len = mcomp_len + 4; }
    Buf out; buf_init(&out, 1<<20);
    buf_bytes(&out, (const uint8_t*)"R3Q1", 4);
    buf_push(&out, 1); buf_push(&out, flags);
    put_u32(&out, (uint32_t)fq.n); put_u64(&out, total);
    put_u32(&out, (uint32_t)hdr.len); put_u32(&out, (uint32_t)se.len);
    put_u32(&out, (uint32_t)qlen); put_u32(&out, (uint32_t)msec_len);
    buf_bytes(&out, hdr.p, hdr.len);
    buf_bytes(&out, se.out, se.len);
    buf_bytes(&out, qout, qlen);
    if (mcomp) { put_u32(&out, (uint32_t)model_len); buf_bytes(&out, mcomp, mcomp_len); }
    else buf_bytes(&out, model_buf, model_len);
    if (st) { st->hdr = hdr.len; st->seq = se.len; st->qual = qlen; st->model = msec_len; st->total = out.len; st->raw = raw_len; st->reads = (size_t)fq.n; st->bases = (size_t)total; st->enc_ms = (t3 - t0) * 1000.0; st->hdr_ms = (t1 - t0) * 1000.0; st->seq_ms = (t2 - t1) * 1000.0; st->qual_ms = (t3 - t2) * 1000.0; }
    *out_len = out.len;
    return out.p;
}

static uint8_t *r3_decode_buf(const uint8_t *in, size_t in_len, size_t *out_len, R3Stats *st) {
    if (in_len < 40 || memcmp(in, "R3Q1", 4) != 0) return NULL;
    uint8_t flags = in[5];
    uint32_t n = get_u32(in + 6); uint64_t total = get_u64(in + 10);
    uint32_t hl = get_u32(in + 18), sl = get_u32(in + 22), ql = get_u32(in + 26), ml = get_u32(in + 30);
    size_t pos = 34;
    if (pos + hl + sl + ql + ml != in_len) return NULL;
    const uint8_t *hdr = in + pos; pos += hl;
    const uint8_t *seqc = in + pos; pos += sl;
    const uint8_t *qualc = in + pos; pos += ql;
    const uint8_t *model_sec = in + pos; pos += ml;
    uint8_t *model_raw = NULL;
    const uint8_t *model_buf = model_sec; size_t model_len = ml;
    if (flags & 4) {
        if (ml < 4) return NULL;
        size_t raw_len = get_u32(model_sec);
        model_raw = xz_decompress_buf(model_sec + 4, ml - 4, raw_len);
        if (!model_raw) return NULL;
        model_buf = model_raw; model_len = raw_len;
    }
    Model model; if (!model_load_buf(&model, model_buf, model_len)) { free(model_raw); return NULL; }
    double t0 = now_s();
    DecodedHdr dh; size_t hpos = 0;
    if (!dec_headers(hdr, hl, &hpos, (int)n, flags, &dh)) return NULL;
    double t1 = now_s();
    RangeDec sd; rc_dec_init(&sd, seqc, sl);
    SMix sm; smix_init(&sm, total);
    uint8_t *seq_all = (uint8_t*)malloc(total);
    uint64_t *seq_off = (uint64_t*)malloc(sizeof(uint64_t) * n);
    uint64_t sp = 0;
    for (uint32_t r = 0; r < n; r++) {
        seq_off[r] = sp;
        uint64_t hist = 0, prevb = 0;
        sm_reset_read(&sm);
        for (uint64_t i = 0; i < dh.lens[r]; i++) {
            uint32_t sym = smix_dec_base(&sd, &sm, hist, prevb);
            seq_all[sp++] = base_char(sym);
            hist = ((hist << 2) | sym) & 0xFFFFFFFFFFULL;
            prevb = sym;
        }
    }
    double t2 = now_s();
    QCtx qc; qctx_init(&qc, &model);
    size_t qout_len = 0;
    uint8_t *qual_all = dec_quality(&dh, seq_all, seq_off, qualc, ql, &model, &qc, &qout_len);
    double t3 = now_s();
    Buf out; buf_init(&out, total * 2 + (1<<20));
    uint64_t qp = 0;
    for (uint32_t r = 0; r < n; r++) {
        buf_bytes(&out, dh.hdrs.p + dh.hdr_off[r], dh.hdr_len[r]); buf_push(&out, '\n');
        buf_bytes(&out, seq_all + seq_off[r], dh.lens[r]); buf_push(&out, '\n');
        if (flags & 2) buf_bytes(&out, (const uint8_t*)"+\n", 2);
        else { buf_bytes(&out, dh.pluses.p + dh.plus_off[r], dh.plus_len[r]); buf_push(&out, '\n'); }
        buf_bytes(&out, qual_all + qp, dh.lens[r]); buf_push(&out, '\n');
        qp += dh.lens[r];
    }
    if (st) { st->dec_ms = (t3 - t0) * 1000.0; }
    *out_len = out.len;
    return out.p;
}

int r3_selftest(const char *model_path, const char *fastq_path) {
    size_t ml; uint8_t *mb = read_file(model_path, &ml);
    size_t rl; uint8_t *raw = read_file(fastq_path, &rl);
    size_t cl; uint8_t *comp = r3_encode_buf(raw, rl, mb, ml, &cl, &g_stats);
    if (!comp) { free(mb); free(raw); return 1; }
    size_t dl; uint8_t *dec = r3_decode_buf(comp, cl, &dl, &g_stats);
    if (!dec) { free(mb); free(raw); free(comp); return 2; }
    int ok = (dl == rl && memcmp(dec, raw, rl) == 0);
    free(mb); free(raw); free(comp); free(dec);
    return ok ? 0 : 3;
}
long long r3_roundtrip(const char *fastq_path, const char *model_path) {
    int rc = r3_selftest(model_path, fastq_path);
    if (rc != 0) return -1;
    return (long long)g_stats.total;
}
long long r3_last_bytes(void) { return (long long)g_stats.total; }
long long r3_last_hdr(void) { return (long long)g_stats.hdr; }
long long r3_last_seq(void) { return (long long)g_stats.seq; }
long long r3_last_qual(void) { return (long long)g_stats.qual; }
long long r3_last_model(void) { return (long long)g_stats.model; }
long long r3_last_enc_ms(void) { return (long long)g_stats.enc_ms; }
long long r3_last_dec_ms(void) { return (long long)g_stats.dec_ms; }

#ifndef R3_LIB
int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: r3codec enc <fastq> <model_q.bin> <out> | dec <in> <out>\n"); return 1; }
    if (strcmp(argv[1], "enc") == 0) {
        size_t raw_len; uint8_t *raw = read_file(argv[2], &raw_len);
        size_t model_len; uint8_t *model_buf = read_file(argv[3], &model_len);
        R3Stats st;
        size_t out_len = 0;
        uint8_t *out = r3_encode_buf(raw, raw_len, model_buf, model_len, &out_len, &st);
        if (!out) { fprintf(stderr, "encode fail\n"); return 1; }
        write_file(argv[4], out, out_len);
        printf("raw %zu reads %zu bases %zu\n", st.raw, st.reads, st.bases);
        printf("hdr %zu seq %zu qual %zu model %zu total %zu\n", st.hdr, st.seq, st.qual, st.model, st.total);
        printf("bits/qual %.4f bits/base %.4f\n", (double)st.qual*8.0/(double)st.bases, (double)st.total*8.0/(double)st.bases);
        printf("time hdr %.2f seq %.2f qual %.2f total %.2f\n", st.hdr_ms/1000.0, st.seq_ms/1000.0, st.qual_ms/1000.0, st.enc_ms/1000.0);
        return 0;
    }
    if (strcmp(argv[1], "dec") == 0) {
        size_t in_len; uint8_t *in = read_file(argv[2], &in_len);
        R3Stats st;
        size_t out_len = 0;
        uint8_t *out = r3_decode_buf(in, in_len, &out_len, &st);
        if (!out) { fprintf(stderr, "decode fail\n"); return 1; }
        write_file(argv[3], out, out_len);
        fprintf(stderr, "decoded raw %zu\n", out_len);
        fprintf(stderr, "time total %.2f\n", st.dec_ms / 1000.0);
        return 0;
    }
    return 1;
}
#endif
