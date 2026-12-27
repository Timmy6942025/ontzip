// Public API implementation: ONTR (SF01) and pod5 (ONTZ + SFMD/P5SG) containers.
#include "sf_codec.h"
#include "pod5_reader.h"
#include <sys/resource.h>
#include <time.h>

extern uint32_t ontzip_crc32c_hw(uint32_t crc, const uint8_t *buf, size_t len);

static double now_sec(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec + ts.tv_nsec * 1e-9; }
static double rss_mb(void) { struct rusage ru; getrusage(RUSAGE_SELF, &ru); return ru.ru_maxrss / 1048576.0; }

static void select_cfgs(const Corpus *c, ReadSigma *rs, uint8_t *cfgs) {
    uint32_t *counts = calloc((size_t)NCTX * NSYM, sizeof(uint32_t));
    uint16_t *freq = calloc((size_t)NCTX * NSYM, sizeof(uint16_t));
    uint16_t *log2t = calloc(8193, sizeof(uint16_t));
    for (int f = 2; f <= 8192; f++) log2t[f] = log2_fix(f);
    for (uint64_t r = 0; r < c->n_reads; r++) collect(c->sigs[r], c->lens[r], rs[r], 0, counts);
    normalize(counts, NCTX, NSYM, freq);
    for (int it = 0; it < 2; it++) {
        for (uint64_t r = 0; r < c->n_reads; r++) {
            uint32_t n = c->lens[r]; if (n <= 1) continue;
            uint32_t nn = n > SUB ? SUB : n; uint64_t best = ~0ULL; int bc = 0;
            for (int ci = 0; ci < NCFG; ci++) { uint64_t cost = eval_cfg(c->sigs[r], nn, rs[r], ci, freq, log2t); if (cost < best) { best = cost; bc = ci; } }
            cfgs[r] = (uint8_t)bc;
        }
        memset(counts, 0, (size_t)NCTX * NSYM * sizeof(uint32_t));
        for (uint64_t r = 0; r < c->n_reads; r++) collect(c->sigs[r], c->lens[r], rs[r], cfgs[r], counts);
        normalize(counts, NCTX, NSYM, freq);
    }
    free(counts); free(freq); free(log2t);
}

static void run_encode_mt(const Corpus *c, const Model *m, const ReadSigma *rs, const uint8_t *cfgs, ReadOut *outs, int threads) {
    EncCtx ec = { c, m, rs, cfgs, outs, 0, PTHREAD_MUTEX_INITIALIZER };
    if (threads <= 1) {
        for (uint64_t r = 0; r < c->n_reads; r++) encode_read(c, m, &rs[r], cfgs[r], r, (uint32_t)r, &outs[r]);
        return;
    }
    if (threads > MAX_THREADS) threads = MAX_THREADS;
    pthread_t th[MAX_THREADS];
    for (int t = 0; t < threads; t++) pthread_create(&th[t], NULL, enc_worker, &ec);
    for (int t = 0; t < threads; t++) pthread_join(th[t], NULL);
}

int sf_encode_ontr(const char *in_path, const char *model_path, const char *out_path, int threads, double lr, double decay, SfStats *st) {
    g_lr = (float)lr; g_decay = (float)decay;
    Model m; if (model_load(&m, model_path) != 0) return -1;
    Corpus c = load_corpus(in_path);
    ReadSigma *rs = malloc(sizeof(ReadSigma) * c.n_reads);
    uint8_t *cfgs = calloc(c.n_reads, 1);
    for (uint64_t r = 0; r < c.n_reads; r++) rs[r] = read_sigma(c.sigs[r], c.lens[r]);
    select_cfgs(&c, rs, cfgs);
    ReadOut *outs = calloc(c.n_reads, sizeof(ReadOut));
    double t0 = now_sec();
    run_encode_mt(&c, &m, rs, cfgs, outs, threads);
    double t1 = now_sec();
    FILE *f = fopen(out_path, "wb"); if (!f) return -1;
    fwrite("SF01", 1, 4, f);
    uint32_t ver = 1; fwrite(&ver, 4, 1, f);
    uint64_t nreads = c.n_reads; fwrite(&nreads, 8, 1, f);
    uint32_t mlen = (uint32_t)m.raw_len; fwrite(&mlen, 4, 1, f);
    fwrite(m.raw, 1, m.raw_len, f);
    for (uint64_t r = 0; r < c.n_reads; r++) fwrite((const uint8_t *)c.sigs[r] - 54, 1, 54, f);
    for (uint64_t r = 0; r < c.n_reads; r++) {
        uint8_t p8[8]; p8[0] = cfgs[r]; p8[1] = rs[r].sq; memcpy(p8 + 2, &rs[r].mean, 4); memcpy(p8 + 6, &rs[r].stdq, 2);
        fwrite(p8, 1, 8, f);
    }
    uint64_t total_rc = 0, total_eb = 0, total_x0 = 0;
    for (uint64_t r = 0; r < c.n_reads; r++) { uint32_t l = (uint32_t)outs[r].rc_len; fwrite(&l, 4, 1, f); total_rc += l; }
    for (uint64_t r = 0; r < c.n_reads; r++) { uint32_t l = (uint32_t)outs[r].eb_len; fwrite(&l, 4, 1, f); total_eb += l; }
    for (uint64_t r = 0; r < c.n_reads; r++) { uint32_t l = (uint32_t)outs[r].x0_len; fwrite(&l, 4, 1, f); total_x0 += l; }
    for (uint64_t r = 0; r < c.n_reads; r++) fwrite(outs[r].rc, 1, outs[r].rc_len, f);
    for (uint64_t r = 0; r < c.n_reads; r++) fwrite(outs[r].eb, 1, outs[r].eb_len, f);
    for (uint64_t r = 0; r < c.n_reads; r++) fwrite(outs[r].x0, 1, outs[r].x0_len, f);
    long fsize = ftell(f); fclose(f);
    if (st) {
        memset(st, 0, sizeof(*st));
        st->bytes = (uint64_t)fsize; st->samples = c.total; st->rc = total_rc; st->eb = total_eb;
        st->model = m.raw_len; st->meta = 54 * c.n_reads; st->x0 = total_x0;
        st->enc_s = t1 - t0; st->rss_mb = rss_mb(); st->ok = 1;
    }
    return 0;
}

int sf_decode_ontr(const char *in_path, const char *out_path, int threads, double lr, double decay, SfStats *st) {
    g_lr = (float)lr; g_decay = (float)decay;
    FILE *f = fopen(in_path, "rb"); if (!f) return -1;
    fseek(f, 0, SEEK_END); long flen = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = malloc(flen); if (fread(buf, 1, flen, f) != (size_t)flen) { fclose(f); return -1; } fclose(f);
    uint8_t *p = buf;
    if (memcmp(p, "SF01", 4) != 0) return -1;
    p += 4; uint32_t ver; memcpy(&ver, p, 4); p += 4;
    uint64_t nreads; memcpy(&nreads, p, 8); p += 8;
    uint32_t mlen; memcpy(&mlen, p, 4); p += 4;
    Model m; if (model_load_mem(&m, p, mlen) != 0) return -1;
    p += mlen;
    const uint8_t *meta = p; p += 54 * nreads;
    const uint8_t *params = p; p += 8 * nreads;
    uint32_t *rc_lens = malloc(4 * nreads); memcpy(rc_lens, p, 4 * nreads); p += 4 * nreads;
    uint32_t *eb_lens = malloc(4 * nreads); memcpy(eb_lens, p, 4 * nreads); p += 4 * nreads;
    uint32_t *x0_lens = malloc(4 * nreads); memcpy(x0_lens, p, 4 * nreads); p += 4 * nreads;
    uint64_t *rc_offs = malloc(8 * nreads), *eb_offs = malloc(8 * nreads), *x0_offs = malloc(8 * nreads);
    uint64_t off = (uint64_t)(p - buf);
    for (uint64_t r = 0; r < nreads; r++) { rc_offs[r] = off; off += rc_lens[r]; }
    for (uint64_t r = 0; r < nreads; r++) { eb_offs[r] = off; off += eb_lens[r]; }
    for (uint64_t r = 0; r < nreads; r++) { x0_offs[r] = off; off += x0_lens[r]; }
    uint8_t **outs = calloc(nreads, sizeof(uint8_t *)); uint32_t *lens = calloc(nreads, 4);
    DecCtx dc; memset(&dc, 0, sizeof(dc));
    dc.m = &m; dc.stream = buf; dc.stream_len = flen; dc.meta = meta; dc.params = params;
    dc.rc_lens = rc_lens; dc.eb_lens = eb_lens; dc.rc_offs = rc_offs; dc.eb_offs = eb_offs; dc.x0 = buf; dc.x0_offs = x0_offs;
    dc.outs = outs; dc.lens = lens; dc.nreads = (int)nreads; pthread_mutex_init(&dc.mu, NULL);
    double t0 = now_sec();
    if (threads <= 1) { for (uint64_t r = 0; r < nreads; r++) decode_read(&dc, r, (uint32_t)r); }
    else {
        if (threads > MAX_THREADS) threads = MAX_THREADS;
        pthread_t th[MAX_THREADS];
        for (int t = 0; t < threads; t++) pthread_create(&th[t], NULL, dec_worker, &dc);
        for (int t = 0; t < threads; t++) pthread_join(th[t], NULL);
    }
    double t1 = now_sec();
    FILE *of = fopen(out_path, "wb"); if (!of) return -1;
    fwrite("ONTR", 1, 4, of); uint32_t v1 = 1; fwrite(&v1, 4, 1, of); fwrite(&nreads, 8, 1, of);
    uint64_t total = 0;
    for (uint64_t r = 0; r < nreads; r++) { fwrite(meta + r * 54, 1, 54, of); fwrite(outs[r], 2, lens[r], of); total += lens[r]; }
    fclose(of);
    if (st) {
        memset(st, 0, sizeof(*st));
        st->bytes = (uint64_t)flen; st->samples = total; st->model = mlen; st->meta = 54 * nreads;
        st->dec_s = t1 - t0; st->rss_mb = rss_mb(); st->ok = 1;
    }
    return 0;
}

// ---------------- pod5 container (ONTZ + SFMD model block + P5SG neural blocks) ----------------
static inline uint32_t rd_u32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static inline uint64_t rd_u64(const uint8_t *p) { return (uint64_t)rd_u32(p) | ((uint64_t)rd_u32(p + 4) << 32); }
static inline void wr_u32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static inline void wr_u64(uint8_t *p, uint64_t v) { wr_u32(p, (uint32_t)v); wr_u32(p + 4, (uint32_t)(v >> 32)); }
static inline void wr_u16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

static inline uint64_t sf_rotl(uint64_t x, int r) { return (x << r) | (x >> (64 - r)); }
static uint64_t sf_xxh64(const uint8_t *p, size_t len) {
    const uint64_t P1 = 0x9E3779B185EBCA87ULL, P2 = 0xC2B2AE3D27D4EB4FULL, P3 = 0x165667B19E3779F9ULL, P4 = 0x85EBCA77C2B2AE63ULL, P5 = 0x27D4EB2F165667C5ULL;
    const uint8_t *end = p + len; uint64_t h;
    if (len >= 32) {
        uint64_t v1 = P1 + P2, v2 = P2, v3 = 0, v4 = (uint64_t)0 - P1;
        const uint8_t *lim = end - 32;
        do {
            v1 = sf_rotl(v1 + rd_u64(p) * P2, 31) * P1;
            v2 = sf_rotl(v2 + rd_u64(p + 8) * P2, 31) * P1;
            v3 = sf_rotl(v3 + rd_u64(p + 16) * P2, 31) * P1;
            v4 = sf_rotl(v4 + rd_u64(p + 24) * P2, 31) * P1;
            p += 32;
        } while (p <= lim);
        h = sf_rotl(v1, 1) + sf_rotl(v2, 7) + sf_rotl(v3, 12) + sf_rotl(v4, 18);
        uint64_t vs[4] = {v1, v2, v3, v4};
        for (int i = 0; i < 4; i++) h = (h ^ (sf_rotl(vs[i] * P2, 31) * P1)) * P1 + P4;
    } else h = P5;
    h += (uint64_t)len;
    while (p + 8 <= end) { h = (sf_rotl(h ^ (sf_rotl(rd_u64(p) * P2, 31) * P1), 27) * P1) + P4; p += 8; }
    if (p + 4 <= end) { h = (sf_rotl(h ^ ((uint64_t)rd_u32(p) * P1), 23) * P2) + P3; p += 4; }
    while (p < end) { h = sf_rotl(h ^ ((uint64_t)(*p) * P5), 11) * P1; p++; }
    h ^= h >> 33; h *= P2; h ^= h >> 29; h *= P3; h ^= h >> 32;
    return h;
}

typedef struct { uint8_t *data; size_t len, cap; uint8_t *idx; size_t n_idx; uint64_t total; } OutBuf;

static int ob_reserve(OutBuf *o, size_t need) {
    if (o->len + need <= o->cap) return 0;
    size_t nc = o->cap ? o->cap * 2 : (1 << 20);
    while (nc < o->len + need) nc *= 2;
    uint8_t *nd = realloc(o->data, nc); if (!nd) return -1;
    o->data = nd; o->cap = nc; return 0;
}
static int ob_append(OutBuf *o, const uint8_t *p, size_t n) { if (ob_reserve(o, n) != 0) return -1; memcpy(o->data + o->len, p, n); o->len += n; return 0; }
static int ob_byte(OutBuf *o, uint8_t b) { if (ob_reserve(o, 1) != 0) return -1; o->data[o->len++] = b; return 0; }

static int emit_block(OutBuf *o, uint32_t seq, uint8_t codec, uint8_t flags, const uint8_t *raw, uint32_t raw_len, const uint8_t *comp, uint32_t comp_len) {
    uint8_t hdr[40];
    memcpy(hdr, "OBLK", 4); hdr[4] = codec; hdr[5] = flags; wr_u16(hdr + 6, 40);
    wr_u32(hdr + 8, seq); wr_u32(hdr + 12, raw_len); wr_u32(hdr + 16, comp_len);
    uint32_t raw_crc = ontzip_crc32c_hw(0, raw, raw_len);
    uint32_t comp_crc = ontzip_crc32c_hw(0, comp, comp_len);
    uint64_t raw_xxh = sf_xxh64(raw, raw_len);
    wr_u32(hdr + 20, raw_crc); wr_u32(hdr + 24, comp_crc); wr_u64(hdr + 28, raw_xxh);
    wr_u32(hdr + 36, ontzip_crc32c_hw(0, hdr, 36));
    uint64_t offset = o->total;
    if (ob_append(o, hdr, 40) != 0) return -1;
    if (ob_append(o, comp, comp_len) != 0) return -1;
    o->total += 40 + comp_len;
    uint8_t *ni = realloc(o->idx, (o->n_idx + 1) * 24); if (!ni) return -1;
    o->idx = ni;
    uint8_t *e = o->idx + o->n_idx * 24;
    wr_u64(e, offset); wr_u32(e + 8, comp_len); wr_u32(e + 12, raw_len); wr_u32(e + 16, raw_crc);
    e[20] = codec; e[21] = flags; wr_u16(e + 22, 0);
    o->n_idx++;
    return 0;
}

static int write_footer(OutBuf *o) {
    size_t flen = 32 + 24 * o->n_idx;
    uint64_t total_len = o->total + flen;
    uint8_t *f = malloc(flen); if (!f) return -1;
    memcpy(f, "OIDX", 4); wr_u64(f + 4, o->n_idx);
    memcpy(f + 12, o->idx, 24 * o->n_idx);
    uint32_t crc = ontzip_crc32c_hw(0, f, 12 + 24 * o->n_idx);
    wr_u32(f + 12 + 24 * o->n_idx, crc);
    wr_u64(f + 16 + 24 * o->n_idx, total_len);
    memcpy(f + 24 + 24 * o->n_idx, "ONTZEND1", 8);
    int rc = ob_append(o, f, flen);
    free(f);
    return rc;
}

typedef struct { uint32_t read_id; const int16_t *samples; uint32_t nsamples; uint32_t rec_idx; } RecRef;

typedef struct { uint32_t n_recs; uint32_t *recs; } BlockDesc;
typedef struct { uint8_t *raw; uint32_t raw_len; uint8_t *comp; uint32_t comp_len; uint64_t rc, eb, x0; } BlockResult;

static void encode_block_work(const BlockDesc *bd, const RecRef *recs, const Model *m, const ReadSigma *rs, const uint8_t *cfgs, BlockResult *res) {
    uint32_t n_recs = bd->n_recs;
    size_t raw_len = 16;
    for (uint32_t j = 0; j < n_recs; j++) raw_len += 54 + (size_t)recs[bd->recs[j]].nsamples * 2;
    uint8_t *raw = malloc(raw_len);
    memcpy(raw, "ONTR", 4); wr_u32(raw + 4, 1); wr_u64(raw + 8, n_recs);
    size_t pos = 16;
    for (uint32_t j = 0; j < n_recs; j++) {
        const RecRef *rr = &recs[bd->recs[j]];
        memset(raw + pos, 0, 54); wr_u32(raw + pos + 50, rr->nsamples);
        memcpy(raw + pos + 54, rr->samples, (size_t)rr->nsamples * 2);
        pos += 54 + (size_t)rr->nsamples * 2;
    }
    Corpus cb; memset(&cb, 0, sizeof(cb));
    cb.n_reads = n_recs;
    cb.sigs = malloc(sizeof(int16_t *) * n_recs);
    cb.lens = malloc(sizeof(uint32_t) * n_recs);
    for (uint32_t j = 0; j < n_recs; j++) { const RecRef *rr = &recs[bd->recs[j]]; cb.sigs[j] = (int16_t *)rr->samples; cb.lens[j] = rr->nsamples; }
    ReadOut *outs = calloc(n_recs, sizeof(ReadOut));
    for (uint32_t j = 0; j < n_recs; j++) {
        const RecRef *rr = &recs[bd->recs[j]];
        uint32_t ri = rr->rec_idx;
        encode_read(&cb, m, &rs[ri], cfgs[ri], j, rr->read_id, &outs[j]);
    }
    size_t sfb_len = 8 + 28 * (size_t)n_recs;
    for (uint32_t j = 0; j < n_recs; j++) sfb_len += outs[j].rc_len + outs[j].eb_len + outs[j].x0_len;
    uint8_t *sfb = malloc(sfb_len);
    memcpy(sfb, "SFB1", 4); wr_u32(sfb + 4, n_recs);
    size_t mp = 8;
    for (uint32_t j = 0; j < n_recs; j++) {
        const RecRef *rr = &recs[bd->recs[j]]; uint32_t ri = rr->rec_idx;
        wr_u32(sfb + mp, rr->nsamples); wr_u32(sfb + mp + 4, rr->read_id);
        sfb[mp + 8] = cfgs[ri]; sfb[mp + 9] = rs[ri].sq;
        memcpy(sfb + mp + 10, &rs[ri].mean, 4); memcpy(sfb + mp + 14, &rs[ri].stdq, 2);
        wr_u32(sfb + mp + 16, (uint32_t)outs[j].rc_len); wr_u32(sfb + mp + 20, (uint32_t)outs[j].eb_len); wr_u32(sfb + mp + 24, (uint32_t)outs[j].x0_len);
        mp += 28;
    }
    for (uint32_t j = 0; j < n_recs; j++) { memcpy(sfb + mp, outs[j].rc, outs[j].rc_len); mp += outs[j].rc_len; }
    for (uint32_t j = 0; j < n_recs; j++) { memcpy(sfb + mp, outs[j].eb, outs[j].eb_len); mp += outs[j].eb_len; }
    for (uint32_t j = 0; j < n_recs; j++) { memcpy(sfb + mp, outs[j].x0, outs[j].x0_len); mp += outs[j].x0_len; }
    uint32_t comp_len = (uint32_t)(8 + sfb_len);
    uint8_t *comp = malloc(comp_len);
    memcpy(comp, "P5SG", 4); comp[4] = 1; comp[5] = 0; comp[6] = 0; comp[7] = 0;
    memcpy(comp + 8, sfb, sfb_len);
    res->raw = raw; res->raw_len = (uint32_t)raw_len; res->comp = comp; res->comp_len = comp_len;
    res->rc = 0; res->eb = 0; res->x0 = 0;
    for (uint32_t j = 0; j < n_recs; j++) {
        res->rc += outs[j].rc_len; res->eb += outs[j].eb_len; res->x0 += outs[j].x0_len;
        free(outs[j].rc); free(outs[j].eb); free(outs[j].x0);
    }
    free(outs); free(cb.sigs); free(cb.lens); free(sfb);
}

typedef struct { const BlockDesc *blocks; uint32_t n_blocks; const RecRef *recs; const Model *m; const ReadSigma *rs; const uint8_t *cfgs; BlockResult *results; uint32_t next; pthread_mutex_t mu; } Pod5EncCtx;
static void *pod5_enc_worker(void *arg) {
    Pod5EncCtx *ec = (Pod5EncCtx *)arg;
    for (;;) {
        pthread_mutex_lock(&ec->mu); uint32_t b = ec->next; if (b < ec->n_blocks) ec->next++; pthread_mutex_unlock(&ec->mu);
        if (b >= ec->n_blocks) break;
        encode_block_work(&ec->blocks[b], ec->recs, ec->m, ec->rs, ec->cfgs, &ec->results[b]);
    }
    return NULL;
}

int sf_encode_pod5(const char *in_path, const char *model_path, const char *out_path, int threads, double lr, double decay, SfStats *st) {
    g_lr = (float)lr; g_decay = (float)decay;
    Model m; if (model_load(&m, model_path) != 0) return -1;
    char err[256] = {0};
    pod5_layout *l = pod5_layout_open_path(in_path, err, sizeof(err));
    if (!l) { fprintf(stderr, "pod5 open: %s\n", err); return -1; }
    uint64_t n_blobs = pod5_layout_num_blobs(l);
    uint64_t total_samples = pod5_layout_total_samples(l);
    uint64_t skeleton_len = pod5_layout_skeleton_len(l);
    pod5_blob_info *bi = malloc(sizeof(pod5_blob_info) * n_blobs);
    for (uint64_t i = 0; i < n_blobs; i++) if (pod5_layout_blob_info(l, i, &bi[i], err, sizeof(err)) != 0) return -1;
    // read metadata
    pod5_reader *rd = pod5_open(in_path, err, sizeof(err));
    if (!rd) { fprintf(stderr, "pod5 reader open: %s\n", err); return -1; }
    uint64_t n_reads = pod5_num_reads(rd);
    uint64_t *read_rows = malloc(sizeof(uint64_t) * n_reads);
    uint64_t row_sum = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        pod5_read_meta rm; if (pod5_read_meta_at(rd, r, &rm, err, sizeof(err)) != 0) return -1;
        read_rows[r] = rm.signal_rows; row_sum += rm.signal_rows;
    }
    if (row_sum != n_blobs) { fprintf(stderr, "row sum mismatch %llu != %llu\n", (unsigned long long)row_sum, (unsigned long long)n_blobs); return -1; }
    // build per-read non-fallback sample buffers
    uint8_t **read_buf = calloc(n_reads, sizeof(uint8_t *));
    uint64_t *read_len = calloc(n_reads, sizeof(uint64_t));
    uint64_t *read_cap = calloc(n_reads, sizeof(uint64_t));
    uint64_t blob_cursor = 0;
    uint64_t max_read_samples = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        uint64_t rows = read_rows[r];
        uint64_t cap = 0;
        for (uint64_t k = 0; k < rows; k++) { uint64_t b = blob_cursor + k; if (bi[b].samples > 0 && bi[b].kind == 0 && bi[b].fallback == 0) cap += (uint64_t)bi[b].samples * 2; }
        read_buf[r] = malloc(cap ? cap : 1); read_cap[r] = cap; read_len[r] = 0;
        for (uint64_t k = 0; k < rows; k++) {
            uint64_t b = blob_cursor + k;
            if (bi[b].samples == 0 || bi[b].kind != 0 || bi[b].fallback != 0) continue;
            int64_t got = pod5_layout_blob_samples_bytes(l, b, read_buf[r] + read_len[r], cap - read_len[r], err, sizeof(err));
            if (got < 0) { fprintf(stderr, "blob samples: %s\n", err); return -1; }
            read_len[r] += (uint64_t)got;
        }
        blob_cursor += rows;
        if (read_len[r] / 2 > max_read_samples) max_read_samples = read_len[r] / 2;
    }
    pod5_close(rd);
    // build record list (split at 33M samples like container.blood)
    uint64_t n_recs = 0;
    for (uint64_t r = 0; r < n_reads; r++) { uint64_t ns = read_len[r] / 2; n_recs += ns == 0 ? 1 : (ns + 32999999) / 33000000; }
    RecRef *recs = malloc(sizeof(RecRef) * n_recs);
    uint64_t rc_i = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        uint64_t ns = read_len[r] / 2, off = 0;
        if (ns == 0) { recs[rc_i].read_id = (uint32_t)r; recs[rc_i].samples = (const int16_t *)read_buf[r]; recs[rc_i].nsamples = 0; recs[rc_i].rec_idx = (uint32_t)rc_i; rc_i++; continue; }
        while (off < ns) {
            uint64_t chunk = ns - off; if (chunk > 33000000) chunk = 33000000;
            recs[rc_i].read_id = (uint32_t)r; recs[rc_i].samples = (const int16_t *)(read_buf[r] + off * 2); recs[rc_i].nsamples = (uint32_t)chunk; recs[rc_i].rec_idx = (uint32_t)rc_i; rc_i++;
            off += chunk;
        }
    }
    n_recs = rc_i;
    Corpus c; memset(&c, 0, sizeof(c));
    c.n_reads = n_recs;
    c.sigs = malloc(sizeof(int16_t *) * n_recs); c.lens = malloc(sizeof(uint32_t) * n_recs);
    uint64_t total_rec_samples = 0;
    for (uint64_t i = 0; i < n_recs; i++) { c.sigs[i] = (int16_t *)recs[i].samples; c.lens[i] = recs[i].nsamples; total_rec_samples += recs[i].nsamples; }
    c.total = total_rec_samples;
    ReadSigma *rs = malloc(sizeof(ReadSigma) * n_recs);
    uint8_t *cfgs = calloc(n_recs, 1);
    for (uint64_t i = 0; i < n_recs; i++) rs[i] = read_sigma(c.sigs[i], c.lens[i]);
    select_cfgs(&c, rs, cfgs);
    // build P5MD payload
    size_t md_len = 32 + skeleton_len + n_blobs * 20;
    uint8_t *md = malloc(md_len);
    memcpy(md, "P5MD", 4); md[4] = 1; md[5] = 0; wr_u16(md + 6, 0);
    wr_u64(md + 8, skeleton_len); wr_u64(md + 16, n_blobs); wr_u64(md + 24, total_samples);
    if (pod5_layout_skeleton(l, md + 32, skeleton_len, err, sizeof(err)) != 0) { fprintf(stderr, "skeleton: %s\n", err); return -1; }
    size_t mp = 32 + skeleton_len;
    for (uint64_t i = 0; i < n_blobs; i++) {
        wr_u64(md + mp, bi[i].orig_offset); wr_u32(md + mp + 8, bi[i].orig_len); wr_u32(md + mp + 12, bi[i].samples);
        md[mp + 16] = bi[i].kind; md[mp + 17] = bi[i].fallback; wr_u16(md + mp + 18, 0); mp += 20;
    }
    uint64_t block_size = 8 * 1024 * 1024;
    uint64_t max_rec_raw = 54 + max_read_samples * 2;
    uint64_t eff_bs = block_size;
    if (md_len > eff_bs) eff_bs = md_len;
    if (16 + max_rec_raw > eff_bs) eff_bs = 16 + max_rec_raw;
    if (2097152 + 24 > eff_bs) eff_bs = 2097152 + 24;
    OutBuf o; memset(&o, 0, sizeof(o));
    uint8_t fh[16]; memcpy(fh, "ONTZ", 4); fh[4] = 1; fh[5] = 1; wr_u16(fh + 6, 1); wr_u32(fh + 8, (uint32_t)eff_bs); wr_u32(fh + 12, ontzip_crc32c_hw(0, fh, 12));
    ob_append(&o, fh, 16); o.total = 16;
    uint32_t seq = 0;
    double t0 = now_sec();
    if (emit_block(&o, seq++, 1, 1, md, (uint32_t)md_len, md, (uint32_t)md_len) != 0) return -1;
    // fallback blobs
    for (uint64_t i = 0; i < n_blobs; i++) {
        if (bi[i].fallback == 0) continue;
        uint64_t orig_len = bi[i].orig_len;
        uint8_t *fb = malloc(orig_len);
        int64_t got = pod5_layout_blob_bytes(l, i, fb, orig_len, err, sizeof(err));
        if (got != (int64_t)orig_len) { fprintf(stderr, "fallback blob: %s\n", err); return -1; }
        uint64_t off = 0;
        while (off < orig_len) {
            uint64_t chunk = orig_len - off; if (chunk > 2097152) chunk = 2097152;
            size_t plen = 24 + chunk;
            uint8_t *pl = malloc(plen);
            memcpy(pl, "P5FB", 4); pl[4] = 1; pl[5] = 0; wr_u16(pl + 6, 0);
            wr_u32(pl + 8, (uint32_t)i); wr_u32(pl + 12, (uint32_t)orig_len); wr_u32(pl + 16, (uint32_t)off); wr_u32(pl + 20, (uint32_t)chunk);
            memcpy(pl + 24, fb + off, chunk);
            if (emit_block(&o, seq++, 1, 1, pl, (uint32_t)plen, pl, (uint32_t)plen) != 0) return -1;
            free(pl); off += chunk;
        }
        free(fb);
    }
    // model block
    {
        size_t plen = 12 + m.raw_len;
        uint8_t *pl = malloc(plen);
        memcpy(pl, "SFMD", 4); pl[4] = 1; pl[5] = 0; wr_u16(pl + 6, 0); wr_u32(pl + 8, (uint32_t)m.raw_len);
        memcpy(pl + 12, m.raw, m.raw_len);
        if (emit_block(&o, seq++, 1, 1, pl, (uint32_t)plen, pl, (uint32_t)plen) != 0) return -1;
        free(pl);
    }
    // signal blocks: pack records like container.blood, encode blocks in parallel
    uint64_t total_rc = 0, total_eb = 0, total_x0 = 0;
    BlockDesc *blocks = malloc(sizeof(BlockDesc) * (n_recs + 1));
    uint32_t n_blocks = 0;
    uint32_t *cur_recs = malloc(sizeof(uint32_t) * (n_recs + 1));
    uint32_t nb = 0; uint64_t cur_len = 16;
    for (uint64_t i = 0; i < n_recs; i++) {
        uint64_t rec_len = 54 + (uint64_t)recs[i].nsamples * 2;
        if (nb > 0 && cur_len + rec_len > eff_bs) {
            blocks[n_blocks].n_recs = nb; blocks[n_blocks].recs = malloc(sizeof(uint32_t) * nb); memcpy(blocks[n_blocks].recs, cur_recs, sizeof(uint32_t) * nb); n_blocks++;
            nb = 0; cur_len = 16;
        }
        cur_recs[nb++] = (uint32_t)i; cur_len += rec_len;
        if (cur_len >= block_size) {
            blocks[n_blocks].n_recs = nb; blocks[n_blocks].recs = malloc(sizeof(uint32_t) * nb); memcpy(blocks[n_blocks].recs, cur_recs, sizeof(uint32_t) * nb); n_blocks++;
            nb = 0; cur_len = 16;
        }
    }
    if (nb > 0) { blocks[n_blocks].n_recs = nb; blocks[n_blocks].recs = malloc(sizeof(uint32_t) * nb); memcpy(blocks[n_blocks].recs, cur_recs, sizeof(uint32_t) * nb); n_blocks++; }
    free(cur_recs);
    BlockResult *results = calloc(n_blocks, sizeof(BlockResult));
    Pod5EncCtx ec = { blocks, n_blocks, recs, &m, rs, cfgs, results, 0, PTHREAD_MUTEX_INITIALIZER };
    int nt = threads <= 1 ? 1 : (threads > MAX_THREADS ? MAX_THREADS : threads);
    if (nt <= 1) { for (uint32_t b = 0; b < n_blocks; b++) encode_block_work(&blocks[b], recs, &m, rs, cfgs, &results[b]); }
    else { pthread_t th[MAX_THREADS]; for (int t = 0; t < nt; t++) pthread_create(&th[t], NULL, pod5_enc_worker, &ec); for (int t = 0; t < nt; t++) pthread_join(th[t], NULL); }
    for (uint32_t b = 0; b < n_blocks; b++) {
        if (emit_block(&o, seq++, 1, 1, results[b].raw, results[b].raw_len, results[b].comp, results[b].comp_len) != 0) return -1;
        total_rc += results[b].rc; total_eb += results[b].eb; total_x0 += results[b].x0;
        free(results[b].raw); free(results[b].comp); free(blocks[b].recs);
    }
    free(results); free(blocks);
    if (write_footer(&o) != 0) return -1;
    double t1 = now_sec();
    FILE *f = fopen(out_path, "wb"); if (!f) return -1;
    fwrite(o.data, 1, o.len, f); fclose(f);
    if (st) {
        memset(st, 0, sizeof(*st));
        st->bytes = o.len; st->samples = total_samples; st->rc = total_rc; st->eb = total_eb; st->model = m.raw_len; st->x0 = total_x0;
        st->enc_s = t1 - t0; st->rss_mb = rss_mb(); st->ok = 1;
    }
    pod5_layout_close(l);
    return 0;
}

// ---------------- pod5 container decode ----------------
typedef struct {
    const uint8_t *skel; uint64_t skel_len, skeleton_pos, file_pos, blob_idx, expected_out_len;
    pod5_blob_info *blobs; uint64_t n_blobs;
    uint8_t **fallback; uint64_t *fallback_len;
    FILE *out;
    uint8_t *out_buf; size_t out_cap;
    uint8_t *scratch; size_t scratch_cap;
} Pod5DecState;

static int flush_fallback_blobs(Pod5DecState *st) {
    while (st->blob_idx < st->n_blobs && st->blobs[st->blob_idx].fallback != 0) {
        const pod5_blob_info *bi = &st->blobs[st->blob_idx];
        if (bi->orig_offset < st->file_pos) return -1;
        uint64_t gap = bi->orig_offset - st->file_pos;
        if (st->skeleton_pos > st->skel_len || gap > st->skel_len - st->skeleton_pos) return -1;
        if (gap > 0) fwrite(st->skel + st->skeleton_pos, 1, gap, st->out);
        st->skeleton_pos += gap;
        if (st->fallback_len[st->blob_idx] != bi->orig_len) return -1;
        fwrite(st->fallback[st->blob_idx], 1, bi->orig_len, st->out);
        st->file_pos = bi->orig_offset + bi->orig_len;
        st->blob_idx++;
    }
    return 0;
}

static int process_ontr_block(Pod5DecState *st, const uint8_t *raw, size_t raw_len) {
    if (raw_len < 16 || memcmp(raw, "ONTR", 4) != 0 || rd_u32(raw + 4) != 1) return -1;
    uint64_t n_reads = rd_u64(raw + 8);
    uint64_t pos = 16;
    for (uint64_t rr = 0; rr < n_reads; rr++) {
        if (pos + 54 > raw_len) return -1;
        uint64_t ns = rd_u32(raw + pos + 50);
        uint64_t rec_len = 54 + ns * 2;
        if (rec_len > raw_len - pos) return -1;
        uint64_t spos = pos + 54, remaining = ns; int first = 1;
        while (remaining > 0 || first) {
            if (flush_fallback_blobs(st) != 0) return -1;
            if (st->blob_idx >= st->n_blobs) return -1;
            const pod5_blob_info *bi = &st->blobs[st->blob_idx];
            uint64_t bns = bi->samples;
            if (bns > remaining) return -1;
            if (bi->orig_offset < st->file_pos) return -1;
            uint64_t gap = bi->orig_offset - st->file_pos;
            if (st->skeleton_pos > st->skel_len || gap > st->skel_len - st->skeleton_pos) return -1;
            if (gap > 0) fwrite(st->skel + st->skeleton_pos, 1, gap, st->out);
            st->skeleton_pos += gap;
            if (bi->kind == 0) {
                int64_t got = vbz_compress_le_into(raw + spos, (size_t)bns * 2, st->out_buf, st->out_cap, st->scratch, st->scratch_cap);
                if (got < 0 || (uint64_t)got != bi->orig_len) return -1;
                fwrite(st->out_buf, 1, (size_t)got, st->out);
            } else {
                if (bns * 2 != bi->orig_len) return -1;
                fwrite(raw + spos, 1, (size_t)bns * 2, st->out);
            }
            st->file_pos = bi->orig_offset + bi->orig_len;
            st->blob_idx++;
            spos += bns * 2; remaining -= bns; first = 0;
            if (bns == 0 && remaining == 0) break;
        }
        pos += rec_len;
    }
    if (pos != raw_len) return -1;
    return 0;
}

typedef struct { const uint8_t *comp; uint32_t comp_len, raw_len, raw_crc; uint64_t raw_xxh; uint8_t *raw; uint64_t rc, eb, x0; int kind; } DecBlock;

static int decode_signal_block(const uint8_t *comp, uint32_t comp_len, uint32_t raw_len, uint32_t raw_crc, uint64_t raw_xxh, const Model *m, uint8_t **out_raw, uint64_t *out_rc, uint64_t *out_eb, uint64_t *out_x0) {
    if (comp_len < 8 || memcmp(comp, "P5SG", 4) != 0 || comp[4] != 1) return -1;
    const uint8_t *sfb = comp + 8; size_t sfb_len = comp_len - 8;
    if (sfb_len < 8 || memcmp(sfb, "SFB1", 4) != 0) return -1;
    uint32_t n_recs = rd_u32(sfb + 4);
    if (8 + 28 * (size_t)n_recs > sfb_len) return -1;
    const uint8_t *mp = sfb + 8;
    uint32_t *ns = malloc(4 * n_recs), *rid = malloc(4 * n_recs), *rc_lens = malloc(4 * n_recs), *eb_lens = malloc(4 * n_recs), *x0_lens = malloc(4 * n_recs);
    uint8_t *meta = calloc(54 * (size_t)n_recs, 1), *params = calloc(8 * (size_t)n_recs, 1);
    uint64_t sum_rc = 0, sum_eb = 0, sum_x0 = 0;
    for (uint32_t j = 0; j < n_recs; j++) {
        ns[j] = rd_u32(mp); rid[j] = rd_u32(mp + 4);
        params[j * 8] = mp[8]; params[j * 8 + 1] = mp[9];
        memcpy(params + j * 8 + 2, mp + 10, 4); memcpy(params + j * 8 + 6, mp + 14, 2);
        rc_lens[j] = rd_u32(mp + 16); eb_lens[j] = rd_u32(mp + 20); x0_lens[j] = rd_u32(mp + 24);
        wr_u32(meta + j * 54 + 50, ns[j]);
        sum_rc += rc_lens[j]; sum_eb += eb_lens[j]; sum_x0 += x0_lens[j];
        mp += 28;
    }
    const uint8_t *streams = sfb + 8 + 28 * (size_t)n_recs;
    if ((size_t)(streams - sfb) + sum_rc + sum_eb + sum_x0 != sfb_len) return -1;
    uint64_t *rc_offs = malloc(8 * n_recs), *eb_offs = malloc(8 * n_recs), *x0_offs = malloc(8 * n_recs);
    uint64_t off = 0;
    for (uint32_t j = 0; j < n_recs; j++) { rc_offs[j] = off; off += rc_lens[j]; }
    for (uint32_t j = 0; j < n_recs; j++) { eb_offs[j] = off; off += eb_lens[j]; }
    for (uint32_t j = 0; j < n_recs; j++) { x0_offs[j] = off; off += x0_lens[j]; }
    uint8_t **outs = calloc(n_recs, sizeof(uint8_t *)); uint32_t *lens = calloc(n_recs, 4);
    DecCtx dc; memset(&dc, 0, sizeof(dc));
    dc.m = m; dc.stream = streams; dc.stream_len = sfb_len; dc.meta = meta; dc.params = params;
    dc.rc_lens = rc_lens; dc.eb_lens = eb_lens; dc.rc_offs = rc_offs; dc.eb_offs = eb_offs; dc.x0 = streams; dc.x0_offs = x0_offs;
    dc.outs = outs; dc.lens = lens; dc.nreads = (int)n_recs;
    for (uint32_t j = 0; j < n_recs; j++) decode_read(&dc, j, rid[j]);
    size_t rlen = 16;
    for (uint32_t j = 0; j < n_recs; j++) rlen += 54 + (size_t)lens[j] * 2;
    if (rlen != raw_len) return -1;
    uint8_t *raw = malloc(rlen);
    memcpy(raw, "ONTR", 4); wr_u32(raw + 4, 1); wr_u64(raw + 8, n_recs);
    size_t rp = 16;
    for (uint32_t j = 0; j < n_recs; j++) {
        memset(raw + rp, 0, 54); wr_u32(raw + rp + 50, lens[j]);
        memcpy(raw + rp + 54, outs[j], (size_t)lens[j] * 2);
        rp += 54 + (size_t)lens[j] * 2;
    }
    if (ontzip_crc32c_hw(0, raw, raw_len) != raw_crc || sf_xxh64(raw, raw_len) != raw_xxh) return -1;
    for (uint32_t j = 0; j < n_recs; j++) free(outs[j]);
    free(outs); free(lens); free(meta); free(params); free(ns); free(rid); free(rc_lens); free(eb_lens); free(x0_lens); free(rc_offs); free(eb_offs); free(x0_offs);
    *out_raw = raw; *out_rc = sum_rc; *out_eb = sum_eb; *out_x0 = sum_x0;
    return 0;
}

typedef struct { DecBlock *blocks; uint32_t n_blocks; const Model *m; uint32_t next; pthread_mutex_t mu; int err; } Pod5DecCtx;
static void *pod5_dec_worker(void *arg) {
    Pod5DecCtx *dc = (Pod5DecCtx *)arg;
    for (;;) {
        pthread_mutex_lock(&dc->mu); uint32_t b = dc->next; if (b < dc->n_blocks) dc->next++; pthread_mutex_unlock(&dc->mu);
        if (b >= dc->n_blocks) break;
        DecBlock *db = &dc->blocks[b];
        if (decode_signal_block(db->comp, db->comp_len, db->raw_len, db->raw_crc, db->raw_xxh, dc->m, &db->raw, &db->rc, &db->eb, &db->x0) != 0) { dc->err = 1; break; }
    }
    return NULL;
}

int sf_decode_pod5(const char *in_path, const char *out_path, int threads, double lr, double decay, SfStats *st) {
    g_lr = (float)lr; g_decay = (float)decay;
    FILE *f = fopen(in_path, "rb"); if (!f) return -1;
    fseek(f, 0, SEEK_END); long flen = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = malloc(flen); if (fread(buf, 1, flen, f) != (size_t)flen) { fclose(f); return -1; } fclose(f);
    if (flen < 16 || memcmp(buf, "ONTZ", 4) != 0 || buf[4] != 1 || buf[5] != 1) return -1;
    if (rd_u32(buf + 12) != ontzip_crc32c_hw(0, buf, 12)) return -1;
    // pass 1: parse block headers
    size_t pos = 16;
    uint32_t cap_blocks = 256, n_blocks = 0;
    DecBlock *blocks = calloc(cap_blocks, sizeof(DecBlock));
    while (pos + 4 <= (size_t)flen && memcmp(buf + pos, "OBLK", 4) == 0) {
        if (pos + 40 > (size_t)flen) return -1;
        const uint8_t *h = buf + pos;
        if (rd_u32(h + 36) != ontzip_crc32c_hw(0, h, 36)) return -1;
        if (h[4] != 1 || h[5] != 1) return -1;
        uint32_t raw_len = rd_u32(h + 12), comp_len = rd_u32(h + 16);
        if (pos + 40 + comp_len > (size_t)flen) return -1;
        const uint8_t *comp = buf + pos + 40;
        if (ontzip_crc32c_hw(0, comp, comp_len) != rd_u32(h + 24)) return -1;
        if (n_blocks == cap_blocks) { cap_blocks *= 2; blocks = realloc(blocks, sizeof(DecBlock) * cap_blocks); }
        DecBlock *db = &blocks[n_blocks++];
        memset(db, 0, sizeof(*db));
        db->comp = comp; db->comp_len = comp_len; db->raw_len = raw_len; db->raw_crc = rd_u32(h + 20); db->raw_xxh = rd_u64(h + 28);
        pos += 40 + comp_len;
    }
    if (n_blocks == 0) return -1;
    Pod5DecState stt; memset(&stt, 0, sizeof(stt));
    Model m; memset(&m, 0, sizeof(m)); int have_model = 0, have_meta = 0;
    double t0 = now_sec();
    FILE *of = fopen(out_path, "wb"); if (!of) return -1;
    stt.out = of;
    uint64_t total_rc = 0, total_eb = 0, total_x0 = 0, total_samples = 0;
    // block 0: P5MD
    {
        const uint8_t *comp = blocks[0].comp; uint32_t comp_len = blocks[0].comp_len;
        if (comp_len < 32 || memcmp(comp, "P5MD", 4) != 0 || comp[4] != 1) return -1;
        uint64_t skel_len = rd_u64(comp + 8), nb = rd_u64(comp + 16);
        total_samples = rd_u64(comp + 24);
        if (32 + skel_len + nb * 20 != comp_len) return -1;
        stt.skel = comp + 32; stt.skel_len = skel_len;
        stt.blobs = malloc(sizeof(pod5_blob_info) * nb); stt.n_blobs = nb;
        stt.fallback = calloc(nb, sizeof(uint8_t *)); stt.fallback_len = calloc(nb, sizeof(uint64_t));
        uint64_t sum_orig = 0, max_samples = 0;
        for (uint64_t i = 0; i < nb; i++) {
            const uint8_t *e = comp + 32 + skel_len + i * 20;
            stt.blobs[i].orig_offset = rd_u64(e); stt.blobs[i].orig_len = rd_u32(e + 8); stt.blobs[i].samples = rd_u32(e + 12);
            stt.blobs[i].kind = e[16]; stt.blobs[i].fallback = e[17]; stt.blobs[i].reserved = 0;
            sum_orig += stt.blobs[i].orig_len;
            if (stt.blobs[i].samples > max_samples) max_samples = stt.blobs[i].samples;
        }
        stt.expected_out_len = skel_len + sum_orig;
        size_t key_len = (max_samples + 7) / 8;
        stt.scratch_cap = key_len + 2 * max_samples; if (stt.scratch_cap == 0) stt.scratch_cap = 1;
        stt.scratch = malloc(stt.scratch_cap);
        stt.out_cap = (size_t)vbz_compress_bound(max_samples); if (stt.out_cap == 0) stt.out_cap = 1;
        stt.out_buf = malloc(stt.out_cap);
        have_meta = 1;
    }
    // pass 2: model, fallback, collect P5SG blocks
    uint32_t *sig_idx = malloc(sizeof(uint32_t) * n_blocks); uint32_t n_sig = 0;
    for (uint32_t b = 1; b < n_blocks; b++) {
        const uint8_t *comp = blocks[b].comp; uint32_t comp_len = blocks[b].comp_len;
        if (comp_len >= 4 && memcmp(comp, "SFMD", 4) == 0) {
            if (comp_len < 12 || comp[4] != 1) return -1;
            uint32_t mlen = rd_u32(comp + 8);
            if (12 + (size_t)mlen != comp_len) return -1;
            if (model_load_mem(&m, comp + 12, mlen) != 0) return -1;
            have_model = 1;
        } else if (comp_len >= 4 && memcmp(comp, "P5FB", 4) == 0) {
            if (comp_len < 24 || comp[4] != 1) return -1;
            uint32_t row = rd_u32(comp + 8), total_len = rd_u32(comp + 12), chunk_off = rd_u32(comp + 16), chunk_len = rd_u32(comp + 20);
            if (row >= stt.n_blobs || stt.blobs[row].fallback == 0 || total_len != stt.blobs[row].orig_len) return -1;
            if (chunk_off != stt.fallback_len[row]) return -1;
            if (24 + (size_t)chunk_len != comp_len) return -1;
            stt.fallback[row] = realloc(stt.fallback[row], chunk_off + chunk_len);
            memcpy(stt.fallback[row] + chunk_off, comp + 24, chunk_len);
            stt.fallback_len[row] = chunk_off + chunk_len;
        } else if (comp_len >= 8 && memcmp(comp, "P5SG", 4) == 0) {
            sig_idx[n_sig++] = b;
        } else return -1;
    }
    if (!have_meta || !have_model) return -1;
    // pass 3: decode signal blocks in parallel
    DecBlock *sig_blocks = malloc(sizeof(DecBlock) * n_sig);
    for (uint32_t i = 0; i < n_sig; i++) sig_blocks[i] = blocks[sig_idx[i]];
    Pod5DecCtx dc = { sig_blocks, n_sig, &m, 0, PTHREAD_MUTEX_INITIALIZER, 0 };
    int nt = threads <= 1 ? 1 : (threads > MAX_THREADS ? MAX_THREADS : threads);
    if (nt <= 1) { for (uint32_t i = 0; i < n_sig; i++) { DecBlock *db = &sig_blocks[i]; if (decode_signal_block(db->comp, db->comp_len, db->raw_len, db->raw_crc, db->raw_xxh, &m, &db->raw, &db->rc, &db->eb, &db->x0) != 0) return -1; } }
    else { pthread_t th[MAX_THREADS]; for (int t = 0; t < nt; t++) pthread_create(&th[t], NULL, pod5_dec_worker, &dc); for (int t = 0; t < nt; t++) pthread_join(th[t], NULL); if (dc.err) return -1; }
    // pass 4: write output in order
    for (uint32_t i = 0; i < n_sig; i++) {
        DecBlock *db = &sig_blocks[i];
        if (process_ontr_block(&stt, db->raw, db->raw_len) != 0) return -1;
        total_rc += db->rc; total_eb += db->eb; total_x0 += db->x0;
        free(db->raw);
    }
    if (flush_fallback_blobs(&stt) != 0) return -1;
    if (stt.blob_idx != stt.n_blobs) return -1;
    if (stt.skeleton_pos > stt.skel_len) return -1;
    uint64_t rem = stt.skel_len - stt.skeleton_pos;
    if (rem > 0) fwrite(stt.skel + stt.skeleton_pos, 1, rem, stt.out);
    stt.file_pos += rem;
    if (stt.file_pos != stt.expected_out_len) return -1;
    if (pos + 32 > (size_t)flen || memcmp(buf + pos, "OIDX", 4) != 0) return -1;
    uint64_t f_nb = rd_u64(buf + pos + 4);
    size_t flen_exp = 32 + 24 * (size_t)f_nb;
    if (pos + flen_exp != (size_t)flen || f_nb != n_blocks) return -1;
    if (rd_u32(buf + pos + 12 + 24 * f_nb) != ontzip_crc32c_hw(0, buf + pos, 12 + 24 * (size_t)f_nb)) return -1;
    if (rd_u64(buf + pos + 16 + 24 * f_nb) != (uint64_t)flen) return -1;
    if (memcmp(buf + pos + 24 + 24 * f_nb, "ONTZEND1", 8) != 0) return -1;
    fclose(of);
    double t1 = now_sec();
    if (st) {
        memset(st, 0, sizeof(*st));
        st->bytes = (uint64_t)flen; st->samples = total_samples; st->rc = total_rc; st->eb = total_eb; st->model = m.raw_len; st->x0 = total_x0;
        st->dec_s = t1 - t0; st->rss_mb = rss_mb(); st->ok = 1;
    }
    return 0;
}

// ---------------- selftest ----------------
int sf_selftest(const char *model_path) {
    Model m; if (model_load(&m, model_path) != 0) return -1;
    const int n = 4096, nr = 2;
    size_t raw_len = 16 + (size_t)nr * 54 + (size_t)nr * n * 2;
    uint8_t *buf = calloc(raw_len, 1);
    memcpy(buf, "ONTR", 4); wr_u32(buf + 4, 1); wr_u64(buf + 8, nr);
    Corpus c; memset(&c, 0, sizeof(c));
    c.n_reads = nr; c.total = (size_t)nr * n; c.buf = buf; c.meta_contig = 0;
    c.sigs = malloc(sizeof(int16_t *) * nr); c.lens = malloc(sizeof(uint32_t) * nr);
    size_t pos = 16; uint32_t seed = 12345;
    for (int r = 0; r < nr; r++) {
        wr_u32(buf + pos + 50, n); pos += 54;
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
    ReadSigma rs[2]; uint8_t cfgs[2] = {0, 0};
    for (int r = 0; r < nr; r++) rs[r] = read_sigma(c.sigs[r], c.lens[r]);
    ReadOut outs[2]; memset(outs, 0, sizeof(outs));
    g_lr = 0.003f; g_decay = 0.0f;
    for (int r = 0; r < nr; r++) encode_read(&c, &m, &rs[r], cfgs[r], r, (uint32_t)r, &outs[r]);
    // decode via DecCtx
    uint8_t meta[2 * 54]; memset(meta, 0, sizeof(meta));
    uint8_t params[2 * 8]; memset(params, 0, sizeof(params));
    uint32_t rc_lens[2], eb_lens[2], x0_lens[2];
    for (int r = 0; r < nr; r++) {
        memcpy(meta + r * 54, buf + 16 + r * (54 + n * 2), 54);
        params[r * 8] = cfgs[r]; params[r * 8 + 1] = rs[r].sq; memcpy(params + r * 8 + 2, &rs[r].mean, 4); memcpy(params + r * 8 + 6, &rs[r].stdq, 2);
        rc_lens[r] = (uint32_t)outs[r].rc_len; eb_lens[r] = (uint32_t)outs[r].eb_len; x0_lens[r] = (uint32_t)outs[r].x0_len;
    }
    size_t slen = 0; for (int r = 0; r < nr; r++) slen += outs[r].rc_len + outs[r].eb_len + outs[r].x0_len;
    uint8_t *stream = malloc(slen); size_t sp = 0;
    uint64_t rc_offs[2], eb_offs[2], x0_offs[2];
    for (int r = 0; r < nr; r++) { rc_offs[r] = sp; memcpy(stream + sp, outs[r].rc, outs[r].rc_len); sp += outs[r].rc_len; }
    for (int r = 0; r < nr; r++) { eb_offs[r] = sp; memcpy(stream + sp, outs[r].eb, outs[r].eb_len); sp += outs[r].eb_len; }
    for (int r = 0; r < nr; r++) { x0_offs[r] = sp; memcpy(stream + sp, outs[r].x0, outs[r].x0_len); sp += outs[r].x0_len; }
    uint8_t *douts[2] = {0, 0}; uint32_t dlens[2] = {0, 0};
    DecCtx dc; memset(&dc, 0, sizeof(dc));
    dc.m = &m; dc.stream = stream; dc.stream_len = slen; dc.meta = meta; dc.params = params;
    dc.rc_lens = rc_lens; dc.eb_lens = eb_lens; dc.rc_offs = rc_offs; dc.eb_offs = eb_offs; dc.x0 = stream; dc.x0_offs = x0_offs;
    dc.outs = douts; dc.lens = dlens; dc.nreads = nr;
    for (int r = 0; r < nr; r++) decode_read(&dc, r, (uint32_t)r);
    int ok = 1;
    for (int r = 0; r < nr; r++) {
        if (dlens[r] != c.lens[r] || memcmp(douts[r], c.sigs[r], (size_t)c.lens[r] * 2) != 0) ok = 0;
        free(douts[r]); free(outs[r].rc); free(outs[r].eb); free(outs[r].x0);
    }
    free(stream); free(buf); free(c.sigs); free(c.lens);
    return ok ? 0 : -1;
}
