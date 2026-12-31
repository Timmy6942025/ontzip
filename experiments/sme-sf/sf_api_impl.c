// Public API implementation: ONTR (SF01) and pod5 (ONTZ + SFMD/P5SG) containers.
#include "sf_codec.h"
#include "sf_lzma.h"
#include "pod5_reader.h"
#include <zstd.h>
#include <sys/resource.h>
#include <time.h>

extern uint32_t ontzip_crc32c_hw(uint32_t crc, const uint8_t *buf, size_t len);

static inline uint32_t mp_rd_u32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static inline uint64_t mp_rd_u64(const uint8_t *p) { return (uint64_t)mp_rd_u32(p) | ((uint64_t)mp_rd_u32(p + 4) << 32); }
static inline void mp_wr_u32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
// Model storage: u8 codec (0=raw, 1=zstd, 2=LZMA_Alone) | u32 raw_len | u32 stored_len | bytes
static int model_pack(const uint8_t *raw, size_t raw_len, uint8_t **out, size_t *out_len) {
    size_t zbound = ZSTD_compressBound(raw_len);
    size_t lbound = raw_len + raw_len / 3 + 256;
    size_t bound = zbound > lbound ? zbound : lbound;
    uint8_t *buf = malloc(9 + bound);
    if (!buf) return -1;
    size_t c = ZSTD_compress(buf + 9, zbound, raw, raw_len, 19);
    uint8_t codec = 1;
    if (ZSTD_isError(c) || c >= raw_len) { c = raw_len; codec = 0; memcpy(buf + 9, raw, raw_len); }
    uint8_t *xbuf = malloc(lbound);
    if (xbuf) {
        size_t xlen = 0;
        if (sf_lzma_alone_compress(raw, raw_len, xbuf, lbound, &xlen) == 0 && xlen < c) {
            memcpy(buf + 9, xbuf, xlen); c = xlen; codec = 2;
        }
        free(xbuf);
    }
    buf[0] = codec; mp_wr_u32(buf + 1, (uint32_t)raw_len); mp_wr_u32(buf + 5, (uint32_t)c);
    *out = buf; *out_len = 9 + c; return 0;
}
static int model_unpack(const uint8_t *stored, size_t stored_len, uint8_t **raw, size_t *raw_len) {
    if (stored_len < 9) return -1;
    uint8_t codec = stored[0];
    uint32_t rl = mp_rd_u32(stored + 1), sl = mp_rd_u32(stored + 5);
    if (9 + (size_t)sl != stored_len) return -1;
    if (codec == 0) {
        if (sl != rl) return -1;
        uint8_t *b = malloc(rl); if (!b) return -1;
        memcpy(b, stored + 9, rl); *raw = b; *raw_len = rl; return 0;
    }
    uint8_t *b = malloc(rl); if (!b) return -1;
    if (codec == 1) {
        size_t got = ZSTD_decompress(b, rl, stored + 9, sl);
        if (ZSTD_isError(got) || got != rl) { free(b); return -1; }
        *raw = b; *raw_len = rl; return 0;
    }
    if (codec == 2) {
        if (sf_lzma_alone_decompress(stored + 9, sl, b, rl) != 0) { free(b); return -1; }
        *raw = b; *raw_len = rl; return 0;
    }
    free(b); return -1;
}

static double now_sec(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec + ts.tv_nsec * 1e-9; }
static double rss_mb(void) { struct rusage ru; getrusage(RUSAGE_SELF, &ru); return ru.ru_maxrss / 1048576.0; }

typedef struct { const Corpus *c; ReadSigma *rs; uint8_t *cfgs; const uint16_t *freq; const uint16_t *log2t; uint64_t r0, r1; } SelJob;
static void *sel_worker(void *arg) {
    SelJob *j = (SelJob *)arg;
    for (uint64_t r = j->r0; r < j->r1; r++) {
        uint32_t n = j->c->lens[r]; if (n <= 1) continue;
        uint32_t nn = n > SUB ? SUB : n; uint64_t best = ~0ULL; int bc = 0;
        for (int ci = 0; ci < NCFG; ci++) { uint64_t cost = eval_cfg(j->c->sigs[r], nn, j->rs[r], ci, j->freq, j->log2t); if (cost < best) { best = cost; bc = ci; } }
        j->cfgs[r] = (uint8_t)bc;
    }
    return NULL;
}
typedef struct { const Corpus *c; ReadSigma *rs; const uint8_t *cfgs; uint32_t *counts; uint64_t r0, r1; } ColJob;
static void *col_worker(void *arg) {
    ColJob *j = (ColJob *)arg;
    for (uint64_t r = j->r0; r < j->r1; r++) collect(j->c->sigs[r], j->c->lens[r], j->rs[r], j->cfgs[r], j->counts);
    return NULL;
}
static void select_cfgs(const Corpus *c, ReadSigma *rs, uint8_t *cfgs, int threads) {
    sf_tables_init();
    int nt = threads <= 1 ? 1 : (threads > MAX_THREADS ? MAX_THREADS : threads);
    if ((uint64_t)nt > c->n_reads) nt = (int)c->n_reads;
    if (nt < 1) nt = 1;
    size_t ncell = (size_t)NCTX * NSYM;
    uint32_t *counts = calloc(ncell, sizeof(uint32_t));
    uint16_t *freq = calloc(ncell, sizeof(uint16_t));
    uint16_t *log2t = calloc(8193, sizeof(uint16_t));
    for (int f = 2; f <= 8192; f++) log2t[f] = log2_fix(f);
    uint32_t *tcounts = malloc((size_t)nt * ncell * sizeof(uint32_t));
    uint8_t *zcfgs = calloc(c->n_reads, 1);
    for (int pass = 0; pass < 3; pass++) {
        if (pass > 0) memset(counts, 0, ncell * sizeof(uint32_t));
        pthread_t th[MAX_THREADS]; ColJob jobs[MAX_THREADS];
        for (int t = 0; t < nt; t++) {
            uint64_t r0 = (uint64_t)c->n_reads * t / nt, r1 = (uint64_t)c->n_reads * (t + 1) / nt;
            jobs[t].c = c; jobs[t].rs = rs; jobs[t].cfgs = pass == 0 ? zcfgs : cfgs; jobs[t].counts = tcounts + (size_t)t * ncell; jobs[t].r0 = r0; jobs[t].r1 = r1;
            memset(jobs[t].counts, 0, ncell * sizeof(uint32_t));
            if (nt > 1) pthread_create(&th[t], NULL, col_worker, &jobs[t]); else col_worker(&jobs[t]);
        }
        if (nt > 1) for (int t = 0; t < nt; t++) pthread_join(th[t], NULL);
        for (int t = 0; t < nt; t++) { const uint32_t *tc = tcounts + (size_t)t * ncell; for (size_t k = 0; k < ncell; k++) counts[k] += tc[k]; }
        normalize(counts, NCTX, NSYM, freq);
        if (pass == 2) break;
        pthread_t th2[MAX_THREADS]; SelJob sj[MAX_THREADS];
        for (int t = 0; t < nt; t++) {
            uint64_t r0 = (uint64_t)c->n_reads * t / nt, r1 = (uint64_t)c->n_reads * (t + 1) / nt;
            sj[t].c = c; sj[t].rs = rs; sj[t].cfgs = cfgs; sj[t].freq = freq; sj[t].log2t = log2t; sj[t].r0 = r0; sj[t].r1 = r1;
            if (nt > 1) pthread_create(&th2[t], NULL, sel_worker, &sj[t]); else sel_worker(&sj[t]);
        }
        if (nt > 1) for (int t = 0; t < nt; t++) pthread_join(th2[t], NULL);
    }
    free(zcfgs); free(tcounts); free(counts); free(freq); free(log2t);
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

// ---------------- ONTR container (ONTZ codec 13 + SF01 blocks) ----------------
static int read_all_file(const char *path, uint8_t **out, size_t *out_len) {
    FILE *f = (strcmp(path, "-") == 0) ? stdin : fopen(path, "rb");
    if (!f) return -1;
    size_t cap = 1 << 20, len = 0;
    uint8_t *buf = malloc(cap);
    if (!buf) { if (f != stdin) fclose(f); return -1; }
    for (;;) {
        if (len == cap) {
            cap *= 2;
            uint8_t *nb = realloc(buf, cap);
            if (!nb) { free(buf); if (f != stdin) fclose(f); return -1; }
            buf = nb;
        }
        size_t got = fread(buf + len, 1, cap - len, f);
        len += got;
        if (got == 0) break;
    }
    if (f != stdin) fclose(f);
    *out = buf; *out_len = len;
    return 0;
}

static int write_out_file(const char *path, const uint8_t *data, size_t len) {
    if (strcmp(path, "-") == 0) {
        if (len && fwrite(data, 1, len, stdout) != len) return -1;
        fflush(stdout);
        return 0;
    }
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    int ok = (len == 0 || fwrite(data, 1, len, f) == len);
    if (fclose(f) != 0) ok = 0;
    return ok ? 0 : -1;
}

static int load_ontr_safe(const char *path, Corpus *c) {
    memset(c, 0, sizeof(*c));
    uint8_t *buf = NULL; size_t len = 0;
    if (read_all_file(path, &buf, &len) != 0) return -1;
    if (len < 16 || memcmp(buf, "ONTR", 4) != 0) { free(buf); return -1; }
    uint32_t ver; memcpy(&ver, buf + 4, 4);
    if (ver != 1) { free(buf); return -1; }
    uint64_t n_reads; memcpy(&n_reads, buf + 8, 8);
    if (n_reads > (len - 16) / 54 + 1) { free(buf); return -1; }
    c->buf = buf; c->n_reads = n_reads;
    c->sigs = malloc(sizeof(int16_t *) * (n_reads ? n_reads : 1));
    c->lens = malloc(sizeof(uint32_t) * (n_reads ? n_reads : 1));
    if (!c->sigs || !c->lens) { free(buf); free(c->sigs); free(c->lens); memset(c, 0, sizeof(*c)); return -1; }
    size_t pos = 16; uint64_t total = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        if (pos + 54 > len) { free(buf); free(c->sigs); free(c->lens); memset(c, 0, sizeof(*c)); return -1; }
        uint32_t ns; memcpy(&ns, buf + pos + 50, 4);
        size_t rec_len = 54 + (size_t)ns * 2;
        if (rec_len > len - pos) { free(buf); free(c->sigs); free(c->lens); memset(c, 0, sizeof(*c)); return -1; }
        c->sigs[r] = (int16_t *)(buf + pos + 54);
        c->lens[r] = ns;
        pos += rec_len; total += ns;
    }
    if (pos != len) { free(buf); free(c->sigs); free(c->lens); memset(c, 0, sizeof(*c)); return -1; }
    c->total = total;
    return 0;
}

static void free_corpus(Corpus *c) {
    free(c->buf); free(c->sigs); free(c->lens);
    memset(c, 0, sizeof(*c));
}

static int build_sf01_block(const Corpus *c, uint32_t start, uint32_t n_recs, const ReadSigma *rs, const uint8_t *cfgs, const ReadOut *outs,
                            int has_model, const uint8_t *mpack, size_t mplen, const uint16_t *ebtab, int has_header, const uint8_t *ontr_hdr,
                            int32_t lr_x, int32_t decay_x, uint8_t bias_mode, int32_t ad_lr_w_x1e9, int32_t ad_group_mode,
                            uint8_t **out_pay, size_t *out_pay_len, uint8_t **out_raw, size_t *out_raw_len) {
    size_t raw_len = has_header ? 16 : 0;
    for (uint32_t j = 0; j < n_recs; j++) raw_len += 54 + (size_t)c->lens[start + j] * 2;
    uint8_t *raw = malloc(raw_len ? raw_len : 1);
    if (!raw) return -1;
    size_t rp = 0;
    if (has_header) { memcpy(raw, ontr_hdr, 16); rp += 16; }
    for (uint32_t j = 0; j < n_recs; j++) {
        uint64_t r = start + j;
        memcpy(raw + rp, (const uint8_t *)c->sigs[r] - 54, 54);
        memcpy(raw + rp + 54, c->sigs[r], (size_t)c->lens[r] * 2);
        rp += 54 + (size_t)c->lens[r] * 2;
    }
    size_t pay_len = 36 + (has_model ? mplen : 0) + (ebtab ? 144 * 8 * 2 : 0) + (has_header ? 16 : 0) + 54 * (size_t)n_recs + 8 * (size_t)n_recs + 12 * (size_t)n_recs;
    for (uint32_t j = 0; j < n_recs; j++) {
        uint64_t r = start + j;
        pay_len += outs[r].rc_len + outs[r].eb_len + outs[r].x0_len;
    }
    uint8_t *pay = malloc(pay_len ? pay_len : 1);
    if (!pay) { free(raw); return -1; }
    size_t p = 0;
    memcpy(pay + p, "SF01", 4); p += 4;
    pay[p++] = 2;
    pay[p++] = (uint8_t)((has_model ? 1 : 0) | (has_header ? 2 : 0) | (ebtab ? 4 : 0));
    pay[p++] = 0; pay[p++] = 0;
    mp_wr_u32(pay + p, n_recs); p += 4;
    mp_wr_u32(pay + p, (uint32_t)(has_model ? mplen : 0)); p += 4;
    mp_wr_u32(pay + p, (uint32_t)lr_x); p += 4;
    mp_wr_u32(pay + p, (uint32_t)decay_x); p += 4;
    pay[p++] = bias_mode; pay[p++] = 0; pay[p++] = 0; pay[p++] = 0;
    mp_wr_u32(pay + p, (uint32_t)ad_lr_w_x1e9); p += 4;
    pay[p++] = (uint8_t)(int8_t)ad_group_mode; pay[p++] = 0; pay[p++] = 0; pay[p++] = 0;
    if (has_model) { memcpy(pay + p, mpack, mplen); p += mplen; }
    if (ebtab) { memcpy(pay + p, ebtab, 144 * 8 * 2); p += 144 * 8 * 2; }
    if (has_header) { memcpy(pay + p, ontr_hdr, 16); p += 16; }
    for (uint32_t j = 0; j < n_recs; j++) { uint64_t r = start + j; memcpy(pay + p, (const uint8_t *)c->sigs[r] - 54, 54); p += 54; }
    for (uint32_t j = 0; j < n_recs; j++) {
        uint64_t r = start + j;
        pay[p++] = cfgs[r]; pay[p++] = rs[r].sq;
        memcpy(pay + p, &rs[r].mean, 4); p += 4;
        memcpy(pay + p, &rs[r].stdq, 2); p += 2;
    }
    for (uint32_t j = 0; j < n_recs; j++) { uint64_t r = start + j; mp_wr_u32(pay + p, (uint32_t)outs[r].rc_len); p += 4; }
    for (uint32_t j = 0; j < n_recs; j++) { uint64_t r = start + j; mp_wr_u32(pay + p, (uint32_t)outs[r].eb_len); p += 4; }
    for (uint32_t j = 0; j < n_recs; j++) { uint64_t r = start + j; mp_wr_u32(pay + p, (uint32_t)outs[r].x0_len); p += 4; }
    for (uint32_t j = 0; j < n_recs; j++) { uint64_t r = start + j; memcpy(pay + p, outs[r].rc, outs[r].rc_len); p += outs[r].rc_len; }
    for (uint32_t j = 0; j < n_recs; j++) { uint64_t r = start + j; memcpy(pay + p, outs[r].eb, outs[r].eb_len); p += outs[r].eb_len; }
    for (uint32_t j = 0; j < n_recs; j++) { uint64_t r = start + j; memcpy(pay + p, outs[r].x0, outs[r].x0_len); p += outs[r].x0_len; }
    *out_pay = pay; *out_pay_len = p; *out_raw = raw; *out_raw_len = raw_len;
    return 0;
}

typedef struct {
    uint32_t n_reads, model_len;
    int32_t lr_x, decay_x;
    uint8_t bias_mode;
    int32_t ad_lr_w_x1e9, ad_group_mode;
    int has_model, has_header, has_eb_table;
    const uint8_t *model_pack;
    const uint8_t *eb_table;
    const uint8_t *ontr_hdr;
    const uint8_t *meta;
    const uint8_t *params;
    const uint8_t *rc_lens_b, *eb_lens_b, *x0_lens_b;
    const uint8_t *rc_stream, *eb_stream, *x0_stream;
    uint64_t rc_total, eb_total, x0_total;
} Sf01View;

static int parse_sf01(const uint8_t *pay, size_t pay_len, Sf01View *v) {
    memset(v, 0, sizeof(*v));
    if (pay_len < 28 || memcmp(pay, "SF01", 4) != 0) return -1;
    uint8_t ver = pay[4];
    if (ver != 1 && ver != 2) return -1;
    uint8_t flags = pay[5];
    if (flags & ~7) return -1;
    if (ver == 1 && (flags & 4)) return -1;
    if (pay[6] != 0 || pay[7] != 0) return -1;
    v->n_reads = mp_rd_u32(pay + 8);
    v->model_len = mp_rd_u32(pay + 12);
    v->lr_x = (int32_t)mp_rd_u32(pay + 16);
    v->decay_x = (int32_t)mp_rd_u32(pay + 20);
    v->bias_mode = pay[24];
    if (pay[25] || pay[26] || pay[27]) return -1;
    size_t pos = 28;
    if (ver == 2) {
        if (pay_len < 36) return -1;
        v->ad_lr_w_x1e9 = (int32_t)mp_rd_u32(pay + 28);
        v->ad_group_mode = (int32_t)(int8_t)pay[32];
        if (pay[33] || pay[34] || pay[35]) return -1;
        if (v->ad_lr_w_x1e9 < 0 || v->ad_group_mode < -1 || v->ad_group_mode > 23) return -1;
        pos = 36;
    } else {
        v->ad_lr_w_x1e9 = 0;
        v->ad_group_mode = -1;
    }
    v->has_model = flags & 1; v->has_header = (flags >> 1) & 1; v->has_eb_table = (flags >> 2) & 1;
    if (v->has_model) {
        if (v->model_len > pay_len - pos) return -1;
        v->model_pack = pay + pos; pos += v->model_len;
    } else if (v->model_len != 0) return -1;
    if (v->has_eb_table) {
        if (pay_len - pos < 144 * 8 * 2) return -1;
        v->eb_table = pay + pos; pos += 144 * 8 * 2;
    }
    if (v->has_header) {
        if (pay_len - pos < 16) return -1;
        v->ontr_hdr = pay + pos; pos += 16;
    }
    uint64_t nr = v->n_reads;
    if (nr > (pay_len - pos) / 54) return -1;
    v->meta = pay + pos; pos += 54 * (size_t)nr;
    if (nr > (pay_len - pos) / 8) return -1;
    v->params = pay + pos; pos += 8 * (size_t)nr;
    if (nr > (pay_len - pos) / 12) return -1;
    v->rc_lens_b = pay + pos; pos += 4 * (size_t)nr;
    v->eb_lens_b = pay + pos; pos += 4 * (size_t)nr;
    v->x0_lens_b = pay + pos; pos += 4 * (size_t)nr;
    uint64_t sum_rc = 0, sum_eb = 0, sum_x0 = 0;
    for (uint64_t j = 0; j < nr; j++) {
        uint32_t a = mp_rd_u32(v->rc_lens_b + 4 * j);
        uint32_t b = mp_rd_u32(v->eb_lens_b + 4 * j);
        uint32_t c = mp_rd_u32(v->x0_lens_b + 4 * j);
        if ((uint64_t)a > pay_len || (uint64_t)b > pay_len || (uint64_t)c > pay_len) return -1;
        sum_rc += a; sum_eb += b; sum_x0 += c;
        if (sum_rc + sum_eb + sum_x0 > pay_len - pos) return -1;
    }
    if (pos + sum_rc + sum_eb + sum_x0 != pay_len) return -1;
    v->rc_stream = pay + pos; pos += sum_rc;
    v->eb_stream = pay + pos; pos += sum_eb;
    v->x0_stream = pay + pos; pos += sum_x0;
    v->rc_total = sum_rc; v->eb_total = sum_eb; v->x0_total = sum_x0;
    return 0;
}

static int decode_sf01_block(const uint8_t *pay, size_t pay_len, const Model *m, int threads, uint32_t rid_base,
                             uint8_t **out_raw, size_t *out_raw_len, uint64_t *out_rc, uint64_t *out_eb, uint64_t *out_x0, uint64_t *out_samples) {
    Sf01View v;
    if (parse_sf01(pay, pay_len, &v) != 0) return -1;
    uint32_t nr = v.n_reads;
    size_t nalloc = nr ? nr : 1;
    uint32_t *rc_lens = malloc(4 * nalloc), *eb_lens = malloc(4 * nalloc), *x0_lens = malloc(4 * nalloc);
    uint64_t *rc_offs = malloc(8 * nalloc), *eb_offs = malloc(8 * nalloc), *x0_offs = malloc(8 * nalloc);
    uint8_t *meta = malloc(54 * nalloc), *params = malloc(8 * nalloc);
    uint8_t **outs = calloc(nalloc, sizeof(uint8_t *));
    uint32_t *lens = calloc(nalloc, 4);
    int rc = -1;
    if (!rc_lens || !eb_lens || !x0_lens || !rc_offs || !eb_offs || !x0_offs || !meta || !params || !outs || !lens) goto done;
    if (nr) {
        memcpy(meta, v.meta, 54 * (size_t)nr);
        memcpy(params, v.params, 8 * (size_t)nr);
    }
    uint64_t off = 0;
    for (uint32_t j = 0; j < nr; j++) { rc_lens[j] = mp_rd_u32(v.rc_lens_b + 4 * j); rc_offs[j] = off; off += rc_lens[j]; }
    for (uint32_t j = 0; j < nr; j++) { eb_lens[j] = mp_rd_u32(v.eb_lens_b + 4 * j); eb_offs[j] = off; off += eb_lens[j]; }
    for (uint32_t j = 0; j < nr; j++) { x0_lens[j] = mp_rd_u32(v.x0_lens_b + 4 * j); x0_offs[j] = off; off += x0_lens[j]; }
    DecCtx dc; memset(&dc, 0, sizeof(dc));
    dc.m = m; dc.stream = v.rc_stream; dc.stream_len = v.rc_total + v.eb_total + v.x0_total;
    dc.meta = meta; dc.params = params;
    dc.rc_lens = rc_lens; dc.eb_lens = eb_lens; dc.rc_offs = rc_offs; dc.eb_offs = eb_offs;
    dc.x0 = v.rc_stream; dc.x0_offs = x0_offs;
    dc.outs = outs; dc.lens = lens; dc.nreads = (int)nr; dc.rid_base = rid_base;
    pthread_mutex_init(&dc.mu, NULL);
    int used_batch = 0;
    if (nr > 0 && sf_sme_available() && m->sme_ok) {
        TaskRef *tasks = (TaskRef *)malloc(sizeof(TaskRef) * nr);
        if (tasks) {
            for (uint32_t j = 0; j < nr; j++) { tasks[j].dc = &dc; tasks[j].r = j; tasks[j].rid = rid_base + j; tasks[j].out_dst = NULL; }
            used_batch = sf_decode_tasks_batch_mt(tasks, (int)nr, m, threads, sf_sme_threshold());
            free(tasks);
        }
    }
    if (!used_batch) {
        if (threads <= 1 || nr <= 1) {
            for (uint32_t j = 0; j < nr; j++) decode_read(&dc, j, rid_base + j);
        } else {
            int nt = threads > MAX_THREADS ? MAX_THREADS : threads;
            if ((uint32_t)nt > nr) nt = (int)nr;
            pthread_t th[MAX_THREADS];
            for (int t = 0; t < nt; t++) pthread_create(&th[t], NULL, dec_worker, &dc);
            for (int t = 0; t < nt; t++) pthread_join(th[t], NULL);
        }
    }
    size_t raw_len = v.has_header ? 16 : 0;
    uint64_t samples = 0;
    for (uint32_t j = 0; j < nr; j++) { raw_len += 54 + (size_t)lens[j] * 2; samples += lens[j]; }
    uint8_t *raw = malloc(raw_len ? raw_len : 1);
    if (!raw) goto done;
    size_t rp = 0;
    if (v.has_header) { memcpy(raw, v.ontr_hdr, 16); rp += 16; }
    for (uint32_t j = 0; j < nr; j++) {
        memcpy(raw + rp, meta + 54 * (size_t)j, 54);
        memcpy(raw + rp + 54, outs[j], (size_t)lens[j] * 2);
        rp += 54 + (size_t)lens[j] * 2;
    }
    *out_raw = raw; *out_raw_len = raw_len;
    *out_rc = v.rc_total; *out_eb = v.eb_total; *out_x0 = v.x0_total; *out_samples = samples;
    rc = 0;
done:
    if (outs) { for (uint32_t j = 0; j < nr; j++) free(outs[j]); free(outs); }
    free(lens); free(rc_lens); free(eb_lens); free(x0_lens); free(rc_offs); free(eb_offs); free(x0_offs); free(meta); free(params);
    return rc;
}

int sf_encode_ontr(const char *in_path, const char *model_path, const char *out_path, int threads, double lr, double decay, uint32_t block_size, SfStats *st) {
    g_lr = (float)lr; g_decay = (float)decay;
    sf_eb_table_clear();
    Model m; if (model_load(&m, model_path) != 0) return -1;
    Corpus c; if (load_ontr_safe(in_path, &c) != 0) { model_free(&m); return -1; }
    size_t nalloc = c.n_reads ? (size_t)c.n_reads : 1;
    ReadSigma *rs = malloc(sizeof(ReadSigma) * nalloc);
    uint8_t *cfgs = calloc(nalloc, 1);
    ReadOut *outs = calloc(nalloc, sizeof(ReadOut));
    if (!rs || !cfgs || !outs) { free(rs); free(cfgs); free(outs); free_corpus(&c); model_free(&m); return -1; }
    for (uint64_t r = 0; r < c.n_reads; r++) rs[r] = read_sigma(c.sigs[r], c.lens[r]);
    select_cfgs(&c, rs, cfgs, threads);
    uint16_t ebtab[144 * 8];
    sf_eb_train(&c, rs, cfgs, ebtab);
    sf_eb_table_set(ebtab);
    double t0 = now_sec();
    run_encode_mt(&c, &m, rs, cfgs, outs, threads);
    double t1 = now_sec();
    sf_eb_table_clear();
    uint8_t *mpack = NULL; size_t mplen = 0;
    if (model_pack(m.raw, m.raw_len, &mpack, &mplen) != 0) { free(rs); free(cfgs); free(outs); free_corpus(&c); model_free(&m); return -1; }
    uint32_t bs = block_size ? block_size : 67108864u;
    if (bs > 67108864u) bs = 67108864u;
    if (bs < 1024u) bs = 1024u;
    uint32_t *blk_start = malloc(sizeof(uint32_t) * (c.n_reads + 2));
    uint32_t *blk_n = malloc(sizeof(uint32_t) * (c.n_reads + 2));
    if (!blk_start || !blk_n) { free(blk_start); free(blk_n); free(mpack); free(rs); free(cfgs); free(outs); free_corpus(&c); model_free(&m); return -1; }
    uint32_t nblocks = 0;
    {
        uint32_t start = 0; uint64_t cur = 16;
        for (uint64_t r = 0; r < c.n_reads; r++) {
            uint64_t rec_len = 54 + (uint64_t)c.lens[r] * 2;
            if (r > start && cur + rec_len > bs) {
                blk_start[nblocks] = start; blk_n[nblocks] = (uint32_t)(r - start); nblocks++;
                start = (uint32_t)r; cur = 0;
            }
            cur += rec_len;
        }
        blk_start[nblocks] = start; blk_n[nblocks] = (uint32_t)(c.n_reads - start); nblocks++;
    }
    OutBuf o; memset(&o, 0, sizeof(o));
    uint8_t fh[16]; memcpy(fh, "ONTZ", 4); fh[4] = 1; fh[5] = 13; wr_u16(fh + 6, 1); wr_u32(fh + 8, bs); wr_u32(fh + 12, ontzip_crc32c_hw(0, fh, 12));
    if (ob_append(&o, fh, 16) != 0) { free(blk_start); free(blk_n); free(mpack); free(rs); free(cfgs); free(outs); free_corpus(&c); model_free(&m); return -1; }
    o.total = 16;
    int32_t lr_x = (int32_t)llround(lr * 100000.0);
    int32_t decay_x = (int32_t)llround(decay * 100000.0);
    int32_t ad_lr_w_x1e9 = (int32_t)llround((double)g_ad_lr_w * 1000000000.0);
    int32_t ad_group_mode = g_ad_group_mode;
    uint8_t bias_mode = (uint8_t)g_bias_mode;
    uint64_t total_rc = 0, total_eb = 0, total_x0 = 0;
    int err = 0;
    for (uint32_t b = 0; b < nblocks && !err; b++) {
        uint32_t start = blk_start[b], nrecs = blk_n[b];
        uint8_t *pay = NULL, *raw = NULL; size_t pay_len = 0, raw_len = 0;
        if (build_sf01_block(&c, start, nrecs, rs, cfgs, outs, b == 0, mpack, mplen, b == 0 ? ebtab : NULL, b == 0, c.buf, lr_x, decay_x, bias_mode, ad_lr_w_x1e9, ad_group_mode, &pay, &pay_len, &raw, &raw_len) != 0) { err = 1; break; }
        if (emit_block(&o, b, 13, 1, raw, (uint32_t)raw_len, pay, (uint32_t)pay_len) != 0) err = 1;
        for (uint32_t j = 0; j < nrecs; j++) { uint64_t r = start + j; total_rc += outs[r].rc_len; total_eb += outs[r].eb_len; total_x0 += outs[r].x0_len; }
        free(pay); free(raw);
    }
    if (!err && write_footer(&o) != 0) err = 1;
    if (!err && write_out_file(out_path, o.data, o.len) != 0) err = 1;
    double t2 = now_sec();
    if (st && !err) {
        memset(st, 0, sizeof(*st));
        st->bytes = o.len; st->samples = c.total; st->rc = total_rc; st->eb = total_eb;
        st->model = mplen; st->meta = 54 * c.n_reads; st->x0 = total_x0;
        st->enc_s = t1 - t0; st->rss_mb = rss_mb(); st->ok = 1;
    }
    (void)t2;
    free(o.data); free(o.idx);
    free(blk_start); free(blk_n); free(mpack);
    for (uint64_t r = 0; r < c.n_reads; r++) { free(outs[r].rc); free(outs[r].eb); free(outs[r].x0); }
    free(outs); free(rs); free(cfgs); free_corpus(&c); model_free(&m);
    return err ? -1 : 0;
}

typedef struct { const uint8_t *comp; uint32_t comp_len, raw_len, raw_crc; uint64_t raw_xxh; uint64_t offset; } OntrBlk;

int sf_decode_ontr(const char *in_path, const char *out_path, int threads, SfStats *st) {
    sf_eb_table_clear();
    sf_set_adapter_lr_w(0.0);
    sf_set_adapter_group_mode(-1);
    uint8_t *buf = NULL; size_t flen = 0;
    if (read_all_file(in_path, &buf, &flen) != 0) return -1;
    if (flen < 16 || memcmp(buf, "ONTZ", 4) != 0 || buf[4] != 1 || buf[5] != 13) { free(buf); return -1; }
    if (mp_rd_u32(buf + 12) != ontzip_crc32c_hw(0, buf, 12)) { free(buf); return -1; }
    size_t pos = 16;
    uint32_t cap_blocks = 256, n_blocks = 0;
    OntrBlk *blocks = calloc(cap_blocks, sizeof(OntrBlk));
    if (!blocks) { free(buf); return -1; }
    while (pos + 4 <= flen && memcmp(buf + pos, "OBLK", 4) == 0) {
        if (pos + 40 > flen) { free(blocks); free(buf); return -1; }
        const uint8_t *h = buf + pos;
        if (mp_rd_u32(h + 36) != ontzip_crc32c_hw(0, h, 36)) { free(blocks); free(buf); return -1; }
        if (h[4] != 13 || h[5] != 1) { free(blocks); free(buf); return -1; }
        uint32_t raw_len = mp_rd_u32(h + 12), comp_len = mp_rd_u32(h + 16);
        if (pos + 40 + (size_t)comp_len > flen) { free(blocks); free(buf); return -1; }
        const uint8_t *comp = buf + pos + 40;
        if (ontzip_crc32c_hw(0, comp, comp_len) != mp_rd_u32(h + 24)) { free(blocks); free(buf); return -1; }
        if (n_blocks == cap_blocks) { cap_blocks *= 2; OntrBlk *nb = realloc(blocks, sizeof(OntrBlk) * cap_blocks); if (!nb) { free(blocks); free(buf); return -1; } blocks = nb; }
        OntrBlk *db = &blocks[n_blocks++];
        memset(db, 0, sizeof(*db));
        db->comp = comp; db->comp_len = comp_len; db->raw_len = raw_len; db->raw_crc = mp_rd_u32(h + 20); db->raw_xxh = mp_rd_u64(h + 28); db->offset = pos;
        pos += 40 + (size_t)comp_len;
    }
    if (n_blocks == 0 || pos + 32 > flen || memcmp(buf + pos, "OIDX", 4) != 0) { free(blocks); free(buf); return -1; }
    uint64_t f_nb = mp_rd_u64(buf + pos + 4);
    size_t flen_exp = 32 + 24 * (size_t)f_nb;
    if (pos + flen_exp != flen || f_nb != n_blocks) { free(blocks); free(buf); return -1; }
    if (mp_rd_u32(buf + pos + 12 + 24 * (size_t)f_nb) != ontzip_crc32c_hw(0, buf + pos, 12 + 24 * (size_t)f_nb)) { free(blocks); free(buf); return -1; }
    if (mp_rd_u64(buf + pos + 16 + 24 * (size_t)f_nb) != (uint64_t)flen) { free(blocks); free(buf); return -1; }
    if (memcmp(buf + pos + 24 + 24 * (size_t)f_nb, "ONTZEND1", 8) != 0) { free(blocks); free(buf); return -1; }
    for (uint32_t b = 0; b < n_blocks; b++) {
        const uint8_t *e = buf + pos + 12 + 24 * (size_t)b;
        if (mp_rd_u64(e) != blocks[b].offset || mp_rd_u32(e + 8) != blocks[b].comp_len || mp_rd_u32(e + 12) != blocks[b].raw_len ||
            mp_rd_u32(e + 16) != blocks[b].raw_crc || e[20] != 13 || e[21] != 1) { free(blocks); free(buf); return -1; }
    }
    Sf01View v0;
    if (parse_sf01(blocks[0].comp, blocks[0].comp_len, &v0) != 0 || !v0.has_model || !v0.has_header) { free(blocks); free(buf); return -1; }
    uint8_t *mraw = NULL; size_t mraw_len = 0;
    if (model_unpack(v0.model_pack, v0.model_len, &mraw, &mraw_len) != 0) { free(blocks); free(buf); return -1; }
    Model m;
    if (model_load_mem(&m, mraw, mraw_len) != 0) { free(mraw); free(blocks); free(buf); return -1; }
    free(mraw);
    g_lr = (float)v0.lr_x / 100000.0f; g_decay = (float)v0.decay_x / 100000.0f;
    sf_set_bias_mode(v0.bias_mode);
    sf_set_adapter_lr_w((double)v0.ad_lr_w_x1e9 / 1000000000.0);
    sf_set_adapter_group_mode(v0.ad_group_mode);
    if (v0.has_eb_table) sf_eb_table_set((const uint16_t *)v0.eb_table); else sf_eb_table_clear();
    FILE *of = (strcmp(out_path, "-") == 0) ? stdout : fopen(out_path, "wb");
    if (!of) { model_free(&m); free(blocks); free(buf); return -1; }
    double t0 = now_sec();
    uint64_t total_rc = 0, total_eb = 0, total_x0 = 0, total_samples = 0, total_reads = 0, total_out = 0;
    uint32_t rid_base = 0;
    int err = 0;
    for (uint32_t b = 0; b < n_blocks && !err; b++) {
        Sf01View v;
        if (parse_sf01(blocks[b].comp, blocks[b].comp_len, &v) != 0) { err = 1; break; }
        if (b == 0) {
            if (!v.has_model || !v.has_header) { err = 1; break; }
        } else {
            if (v.has_model || v.has_header || v.has_eb_table || v.model_len != 0 || v.lr_x != v0.lr_x || v.decay_x != v0.decay_x || v.bias_mode != v0.bias_mode || v.ad_lr_w_x1e9 != v0.ad_lr_w_x1e9 || v.ad_group_mode != v0.ad_group_mode) { err = 1; break; }
        }
        uint64_t expect_raw = v.has_header ? 16 : 0;
        for (uint32_t j = 0; j < v.n_reads; j++) {
            uint32_t ns = mp_rd_u32(v.meta + 54 * (size_t)j + 50);
            expect_raw += 54 + (uint64_t)ns * 2;
        }
        if (expect_raw != blocks[b].raw_len) { err = 1; break; }
        uint8_t *raw = NULL; size_t raw_len = 0; uint64_t rc = 0, eb = 0, x0 = 0, samples = 0;
        if (decode_sf01_block(blocks[b].comp, blocks[b].comp_len, &m, threads, rid_base, &raw, &raw_len, &rc, &eb, &x0, &samples) != 0) { err = 1; break; }
        if (raw_len != blocks[b].raw_len || ontzip_crc32c_hw(0, raw, raw_len) != blocks[b].raw_crc || sf_xxh64(raw, raw_len) != blocks[b].raw_xxh) { free(raw); err = 1; break; }
        if (raw_len && fwrite(raw, 1, raw_len, of) != raw_len) { free(raw); err = 1; break; }
        total_out += raw_len;
        free(raw);
        total_rc += rc; total_eb += eb; total_x0 += x0; total_samples += samples; total_reads += v.n_reads;
        rid_base += v.n_reads;
    }
    if (of != stdout) { if (fclose(of) != 0) err = 1; } else fflush(stdout);
    double t1 = now_sec();
    if (st && !err) {
        memset(st, 0, sizeof(*st));
        st->bytes = (uint64_t)flen; st->out_bytes = total_out; st->samples = total_samples; st->model = v0.model_len; st->meta = 54 * total_reads;
        st->rc = total_rc; st->eb = total_eb; st->x0 = total_x0;
        st->dec_s = t1 - t0; st->rss_mb = rss_mb(); st->ok = 1;
    }
    sf_eb_table_clear();
    sf_set_adapter_lr_w(0.0);
    sf_set_adapter_group_mode(-1);
    model_free(&m); free(blocks); free(buf);
    return err ? -1 : 0;
}

int sf_decode_ontr_block(const uint8_t *comp, size_t comp_len, uint32_t expected_raw_len, uint8_t *out, size_t out_cap) {
    sf_eb_table_clear();
    sf_set_adapter_lr_w(0.0);
    sf_set_adapter_group_mode(-1);
    Sf01View v;
    if (parse_sf01(comp, comp_len, &v) != 0 || !v.has_model || !v.has_header) return -1;
    uint8_t *mraw = NULL; size_t mraw_len = 0;
    if (model_unpack(v.model_pack, v.model_len, &mraw, &mraw_len) != 0) return -1;
    Model m;
    if (model_load_mem(&m, mraw, mraw_len) != 0) { free(mraw); return -1; }
    free(mraw);
    g_lr = (float)v.lr_x / 100000.0f; g_decay = (float)v.decay_x / 100000.0f;
    sf_set_bias_mode(v.bias_mode);
    sf_set_adapter_lr_w((double)v.ad_lr_w_x1e9 / 1000000000.0);
    sf_set_adapter_group_mode(v.ad_group_mode);
    if (v.has_eb_table) sf_eb_table_set((const uint16_t *)v.eb_table); else sf_eb_table_clear();
    uint8_t *raw = NULL; size_t raw_len = 0; uint64_t rc = 0, eb = 0, x0 = 0, samples = 0;
    int r = decode_sf01_block(comp, comp_len, &m, 1, 0, &raw, &raw_len, &rc, &eb, &x0, &samples);
    sf_eb_table_clear();
    sf_set_adapter_lr_w(0.0);
    sf_set_adapter_group_mode(-1);
    model_free(&m);
    if (r != 0) return -1;
    if (raw_len != expected_raw_len || raw_len > out_cap) { free(raw); return -1; }
    if (raw_len) memcpy(out, raw, raw_len);
    free(raw);
    return 0;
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
    size_t hdr_len = 8 + 28 * (size_t)n_recs;
    size_t streams_len = sfb_len - hdr_len;
    size_t hbound = ZSTD_compressBound(hdr_len);
    uint8_t *hc = malloc(hbound);
    size_t hc_len = ZSTD_compress(hc, hbound, sfb, hdr_len, 19);
    uint32_t comp_len;
    uint8_t *comp;
    if (ZSTD_isError(hc_len) || hc_len >= hdr_len) {
        comp_len = (uint32_t)(8 + sfb_len);
        comp = malloc(comp_len);
        memcpy(comp, "P5SG", 4); comp[4] = 1; comp[5] = 0; comp[6] = 0; comp[7] = 0;
        memcpy(comp + 8, sfb, sfb_len);
    } else {
        comp_len = (uint32_t)(16 + hc_len + streams_len);
        comp = malloc(comp_len);
        memcpy(comp, "P5SG", 4); comp[4] = 2; comp[5] = 0; comp[6] = 0; comp[7] = 0;
        wr_u32(comp + 8, (uint32_t)hdr_len); wr_u32(comp + 12, (uint32_t)hc_len);
        memcpy(comp + 16, hc, hc_len);
        memcpy(comp + 16 + hc_len, sfb + hdr_len, streams_len);
    }
    free(hc);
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

int sf_encode_pod5(const char *in_path, const char *model_path, const char *out_path, int threads, double lr, double decay, uint32_t block_size_arg, SfStats *st) {
    g_lr = (float)lr; g_decay = (float)decay;
    sf_eb_table_clear();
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
        for (uint64_t k = 0; k < rows; k++) { uint64_t b = blob_cursor + k; if (bi[b].samples > 0 && bi[b].fallback == 0) cap += (uint64_t)bi[b].samples * 2; }
        read_buf[r] = malloc(cap ? cap : 1); read_cap[r] = cap; read_len[r] = 0;
        for (uint64_t k = 0; k < rows; k++) {
            uint64_t b = blob_cursor + k;
            if (bi[b].samples == 0 || bi[b].fallback != 0) continue;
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
    select_cfgs(&c, rs, cfgs, threads);
    uint16_t ebtab[144 * 8];
    sf_eb_train(&c, rs, cfgs, ebtab);
    sf_eb_table_set(ebtab);
    // build P5MD payload
    size_t md_len = 32 + skeleton_len + n_blobs * 20;
    uint8_t *md = malloc(md_len);
    memcpy(md, "P5MD", 4); md[4] = 1; md[5] = 0; wr_u16(md + 6, 0);
    wr_u64(md + 8, skeleton_len); wr_u64(md + 16, n_blobs); wr_u64(md + 24, total_samples);
    if (pod5_layout_skeleton(l, md + 32, skeleton_len, err, sizeof(err)) != 0) { fprintf(stderr, "skeleton: %s\n", err); return -1; }
    size_t mp = 32 + skeleton_len;
    for (uint64_t i = 0; i < n_blobs; i++) {
        wr_u64(md + mp, bi[i].orig_offset); wr_u32(md + mp + 8, bi[i].orig_len); wr_u32(md + mp + 12, bi[i].samples);
        md[mp + 16] = bi[i].kind; md[mp + 17] = bi[i].fallback; wr_u16(md + mp + 18, bi[i].reserved); mp += 20;
    }
    uint64_t block_size = block_size_arg ? block_size_arg : 8 * 1024 * 1024;
    if (block_size > 67108864) block_size = 67108864;
    if (block_size < 1024) block_size = 1024;
    uint64_t max_rec_raw = 54 + max_read_samples * 2;
    uint64_t eff_bs = block_size;
    if (md_len > eff_bs) eff_bs = md_len;
    if (16 + max_rec_raw > eff_bs) eff_bs = 16 + max_rec_raw;
    if (2097152 + 24 > eff_bs) eff_bs = 2097152 + 24;
    OutBuf o; memset(&o, 0, sizeof(o));
    uint8_t fh[16]; memcpy(fh, "ONTZ", 4); fh[4] = 1; fh[5] = 13; wr_u16(fh + 6, 1); wr_u32(fh + 8, (uint32_t)eff_bs); wr_u32(fh + 12, ontzip_crc32c_hw(0, fh, 12));
    ob_append(&o, fh, 16); o.total = 16;
    uint32_t seq = 0;
    double t0 = now_sec();
    {
        size_t mdb = ZSTD_compressBound(md_len);
        uint8_t *mdc = malloc(mdb);
        size_t mdc_len = ZSTD_compress(mdc, mdb, md, md_len, 19);
        if (ZSTD_isError(mdc_len) || mdc_len >= md_len) {
            if (emit_block(&o, seq++, 13, 1, md, (uint32_t)md_len, md, (uint32_t)md_len) != 0) return -1;
        } else {
            size_t plen = 16 + mdc_len;
            uint8_t *pl = malloc(plen);
            if (!pl) { free(mdc); return -1; }
            memcpy(pl, "P5MD", 4); pl[4] = 2; pl[5] = 0; wr_u16(pl + 6, 0);
            wr_u32(pl + 8, (uint32_t)md_len); wr_u32(pl + 12, (uint32_t)mdc_len);
            memcpy(pl + 16, mdc, mdc_len);
            int er = emit_block(&o, seq++, 13, 1, md, (uint32_t)md_len, pl, (uint32_t)plen);
            free(pl);
            if (er != 0) { free(mdc); return -1; }
        }
        free(mdc);
    }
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
            if (emit_block(&o, seq++, 13, 1, pl, (uint32_t)plen, pl, (uint32_t)plen) != 0) return -1;
            free(pl); off += chunk;
        }
        free(fb);
    }
    // model block
    uint64_t model_stored = 0;
    {
        uint8_t *mpack = NULL; size_t mplen = 0;
        if (model_pack(m.raw, m.raw_len, &mpack, &mplen) != 0) return -1;
        model_stored = mplen;
        size_t plen = 32 + mplen;
        uint8_t *pl = malloc(plen);
        if (!pl) { free(mpack); return -1; }
        memcpy(pl, "SFMD", 4); pl[4] = 3; pl[5] = 0; wr_u16(pl + 6, 0); wr_u32(pl + 8, (uint32_t)mplen);
        int32_t lr_x = (int32_t)llround(lr * 100000.0);
        int32_t decay_x = (int32_t)llround(decay * 100000.0);
        wr_u32(pl + 12, (uint32_t)lr_x); wr_u32(pl + 16, (uint32_t)decay_x);
        pl[20] = (uint8_t)g_bias_mode; pl[21] = 0; pl[22] = 0; pl[23] = 0;
        int32_t ad_lr_w_x1e9 = (int32_t)llround((double)g_ad_lr_w * 1000000000.0);
        wr_u32(pl + 24, (uint32_t)ad_lr_w_x1e9);
        pl[28] = (uint8_t)(int8_t)g_ad_group_mode; pl[29] = 0; pl[30] = 0; pl[31] = 0;
        memcpy(pl + 32, mpack, mplen);
        if (emit_block(&o, seq++, 13, 1, pl, (uint32_t)plen, pl, (uint32_t)plen) != 0) { free(pl); free(mpack); return -1; }
        free(pl); free(mpack);
    }
    // eb table block
    {
        size_t plen = 12 + sizeof(ebtab);
        uint8_t *pl = malloc(plen);
        if (!pl) return -1;
        memcpy(pl, "SFEB", 4); pl[4] = 1; pl[5] = 0; wr_u16(pl + 6, 0); wr_u32(pl + 8, (uint32_t)sizeof(ebtab));
        memcpy(pl + 12, ebtab, sizeof(ebtab));
        if (emit_block(&o, seq++, 13, 1, pl, (uint32_t)plen, pl, (uint32_t)plen) != 0) { free(pl); return -1; }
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
    sf_eb_table_clear();
    for (uint32_t b = 0; b < n_blocks; b++) {
        if (emit_block(&o, seq++, 13, 1, results[b].raw, results[b].raw_len, results[b].comp, results[b].comp_len) != 0) return -1;
        total_rc += results[b].rc; total_eb += results[b].eb; total_x0 += results[b].x0;
        free(results[b].raw); free(results[b].comp); free(blocks[b].recs);
    }
    free(results); free(blocks);
    if (write_footer(&o) != 0) return -1;
    double t1 = now_sec();
    int wr_err = write_out_file(out_path, o.data, o.len);
    if (st && !wr_err) {
        memset(st, 0, sizeof(*st));
        st->bytes = o.len; st->samples = total_samples; st->rc = total_rc; st->eb = total_eb; st->model = model_stored; st->x0 = total_x0;
        st->enc_s = t1 - t0; st->rss_mb = rss_mb(); st->ok = 1;
    }
    free(o.data); free(o.idx);
    for (uint64_t r = 0; r < n_reads; r++) free(read_buf[r]);
    free(read_buf); free(read_len); free(read_cap); free(read_rows); free(recs); free(rs); free(cfgs); free(bi);
    free(c.sigs); free(c.lens);
    pod5_layout_close(l);
    model_free(&m);
    return wr_err ? -1 : 0;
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
        if (ns == 0) { pos += rec_len; continue; }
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
                int64_t got = (bi->reserved == 1)
                    ? vbz_compress_legacy_le_into(raw + spos, (size_t)bns * 2, st->out_buf, st->out_cap, st->scratch, st->scratch_cap)
                    : vbz_compress_le_into(raw + spos, (size_t)bns * 2, st->out_buf, st->out_cap, st->scratch, st->scratch_cap);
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

typedef struct { const uint8_t *comp; uint32_t comp_len, raw_len, raw_crc; uint64_t raw_xxh; uint8_t *raw; uint8_t *owned; uint64_t rc, eb, x0; int kind; } DecBlock;

static int decode_signal_block(const uint8_t *comp, uint32_t comp_len, uint32_t raw_len, uint32_t raw_crc, uint64_t raw_xxh, const Model *m, uint8_t **out_raw, uint64_t *out_rc, uint64_t *out_eb, uint64_t *out_x0) {
    if (comp_len < 8 || memcmp(comp, "P5SG", 4) != 0 || (comp[4] != 1 && comp[4] != 2)) return -1;
    uint8_t *hdrbuf = NULL;
    const uint8_t *sfb; size_t sfb_len; const uint8_t *streams; size_t streams_len;
    if (comp[4] == 1) {
        sfb = comp + 8; sfb_len = comp_len - 8;
        if (sfb_len < 8 || memcmp(sfb, "SFB1", 4) != 0) return -1;
        uint32_t nr = rd_u32(sfb + 4);
        if (8 + 28 * (size_t)nr > sfb_len) return -1;
        streams = sfb + 8 + 28 * (size_t)nr;
        streams_len = sfb_len - (8 + 28 * (size_t)nr);
    } else {
        if (comp_len < 16) return -1;
        uint32_t hdr_len = rd_u32(comp + 8), hc_len = rd_u32(comp + 12);
        if (16 + (size_t)hc_len > comp_len) return -1;
        hdrbuf = malloc(hdr_len ? hdr_len : 1);
        if (!hdrbuf) return -1;
        size_t got = ZSTD_decompress(hdrbuf, hdr_len, comp + 16, hc_len);
        if (ZSTD_isError(got) || got != hdr_len) { free(hdrbuf); return -1; }
        sfb = hdrbuf; sfb_len = hdr_len;
        if (hdr_len < 8 || memcmp(sfb, "SFB1", 4) != 0) { free(hdrbuf); return -1; }
        uint32_t nr = rd_u32(sfb + 4);
        if (8 + 28 * (size_t)nr != hdr_len) { free(hdrbuf); return -1; }
        streams = comp + 16 + hc_len;
        streams_len = comp_len - 16 - hc_len;
    }
    uint32_t n_recs = rd_u32(sfb + 4);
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
    if (sum_rc + sum_eb + sum_x0 != streams_len) { free(hdrbuf); return -1; }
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
    free(outs); free(lens); free(meta); free(params); free(ns); free(rid); free(rc_lens); free(eb_lens); free(x0_lens); free(rc_offs); free(eb_offs); free(x0_offs); free(hdrbuf);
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

typedef struct {
    DecBlock *db;
    uint32_t n_recs;
    uint32_t *ns, *rid, *rc_lens, *eb_lens, *x0_lens;
    uint64_t *rc_offs, *eb_offs, *x0_offs;
    uint8_t *meta, *params;
    uint8_t **outs;
    uint32_t *lens;
    DecCtx dc;
    uint8_t *raw;
    uint32_t raw_len;
    uint64_t sum_rc, sum_eb, sum_x0;
} P5Block;

static void p5block_free(P5Block *pb) {
    free(pb->ns); free(pb->rid); free(pb->rc_lens); free(pb->eb_lens); free(pb->x0_lens);
    free(pb->rc_offs); free(pb->eb_offs); free(pb->x0_offs); free(pb->meta); free(pb->params);
    free(pb->outs); free(pb->lens);
    memset(pb, 0, sizeof(*pb));
}

static int decode_signal_blocks_batch(DecBlock *sig_blocks, uint32_t n_sig, const Model *m, int threads, uint64_t thresh) {
    if (!sf_sme_available() || !m->sme_ok) return 0;
    P5Block *pbs = (P5Block *)calloc(n_sig ? n_sig : 1, sizeof(P5Block));
    if (!pbs) return -1;
    int cap_tasks = 64, ntasks = 0;
    TaskRef *tasks = (TaskRef *)malloc(sizeof(TaskRef) * cap_tasks);
    if (!tasks) { free(pbs); return -1; }
    int ok = 1;
    for (uint32_t bi = 0; bi < n_sig && ok; bi++) {
        DecBlock *db = &sig_blocks[bi];
        P5Block *pb = &pbs[bi];
        pb->db = db; pb->raw_len = db->raw_len;
        const uint8_t *comp = db->comp; uint32_t comp_len = db->comp_len;
        uint8_t *hdrbuf = NULL;
        const uint8_t *sfb; size_t sfb_len; const uint8_t *streams; size_t streams_len;
        if (comp_len < 8 || memcmp(comp, "P5SG", 4) != 0 || (comp[4] != 1 && comp[4] != 2)) { ok = 0; break; }
        if (comp[4] == 1) {
            sfb = comp + 8; sfb_len = comp_len - 8;
            if (sfb_len < 8 || memcmp(sfb, "SFB1", 4) != 0) { ok = 0; break; }
            uint32_t nr = rd_u32(sfb + 4);
            if (8 + 28 * (size_t)nr > sfb_len) { ok = 0; break; }
            streams = sfb + 8 + 28 * (size_t)nr;
            streams_len = sfb_len - (8 + 28 * (size_t)nr);
        } else {
            if (comp_len < 16) { ok = 0; break; }
            uint32_t hdr_len = rd_u32(comp + 8), hc_len = rd_u32(comp + 12);
            if (16 + (size_t)hc_len > comp_len) { ok = 0; break; }
            hdrbuf = (uint8_t *)malloc(hdr_len ? hdr_len : 1);
            if (!hdrbuf) { ok = 0; break; }
            size_t got = ZSTD_decompress(hdrbuf, hdr_len, comp + 16, hc_len);
            if (ZSTD_isError(got) || got != hdr_len) { free(hdrbuf); ok = 0; break; }
            sfb = hdrbuf; sfb_len = hdr_len;
            if (hdr_len < 8 || memcmp(sfb, "SFB1", 4) != 0) { free(hdrbuf); ok = 0; break; }
            uint32_t nr = rd_u32(sfb + 4);
            if (8 + 28 * (size_t)nr != hdr_len) { free(hdrbuf); ok = 0; break; }
            streams = comp + 16 + hc_len;
            streams_len = comp_len - 16 - hc_len;
        }
        uint32_t n_recs = rd_u32(sfb + 4);
        const uint8_t *mp = sfb + 8;
        pb->n_recs = n_recs;
        size_t na = n_recs ? n_recs : 1;
        pb->ns = (uint32_t *)malloc(4 * na); pb->rid = (uint32_t *)malloc(4 * na);
        pb->rc_lens = (uint32_t *)malloc(4 * na); pb->eb_lens = (uint32_t *)malloc(4 * na); pb->x0_lens = (uint32_t *)malloc(4 * na);
        pb->meta = (uint8_t *)calloc(54 * na, 1); pb->params = (uint8_t *)calloc(8 * na, 1);
        pb->rc_offs = (uint64_t *)malloc(8 * na); pb->eb_offs = (uint64_t *)malloc(8 * na); pb->x0_offs = (uint64_t *)malloc(8 * na);
        pb->outs = (uint8_t **)calloc(na, sizeof(uint8_t *)); pb->lens = (uint32_t *)calloc(na, 4);
        if (!pb->ns || !pb->rid || !pb->rc_lens || !pb->eb_lens || !pb->x0_lens || !pb->meta || !pb->params || !pb->rc_offs || !pb->eb_offs || !pb->x0_offs || !pb->outs || !pb->lens) { free(hdrbuf); ok = 0; break; }
        uint64_t sum_rc = 0, sum_eb = 0, sum_x0 = 0;
        for (uint32_t j = 0; j < n_recs; j++) {
            pb->ns[j] = rd_u32(mp); pb->rid[j] = rd_u32(mp + 4);
            pb->params[j * 8] = mp[8]; pb->params[j * 8 + 1] = mp[9];
            memcpy(pb->params + j * 8 + 2, mp + 10, 4); memcpy(pb->params + j * 8 + 6, mp + 14, 2);
            pb->rc_lens[j] = rd_u32(mp + 16); pb->eb_lens[j] = rd_u32(mp + 20); pb->x0_lens[j] = rd_u32(mp + 24);
            wr_u32(pb->meta + j * 54 + 50, pb->ns[j]);
            sum_rc += pb->rc_lens[j]; sum_eb += pb->eb_lens[j]; sum_x0 += pb->x0_lens[j];
            mp += 28;
        }
        free(hdrbuf);
        if (sum_rc + sum_eb + sum_x0 != streams_len) { ok = 0; break; }
        uint64_t off = 0;
        for (uint32_t j = 0; j < n_recs; j++) { pb->rc_offs[j] = off; off += pb->rc_lens[j]; }
        for (uint32_t j = 0; j < n_recs; j++) { pb->eb_offs[j] = off; off += pb->eb_lens[j]; }
        for (uint32_t j = 0; j < n_recs; j++) { pb->x0_offs[j] = off; off += pb->x0_lens[j]; }
        size_t rlen = 16;
        for (uint32_t j = 0; j < n_recs; j++) rlen += 54 + (size_t)pb->ns[j] * 2;
        if (rlen != db->raw_len) { ok = 0; break; }
        uint8_t *raw = (uint8_t *)malloc(rlen ? rlen : 1);
        if (!raw) { ok = 0; break; }
        pb->raw = raw;
        memcpy(raw, "ONTR", 4); wr_u32(raw + 4, 1); wr_u64(raw + 8, n_recs);
        size_t rp = 16;
        for (uint32_t j = 0; j < n_recs; j++) {
            memset(raw + rp, 0, 54); wr_u32(raw + rp + 50, pb->ns[j]);
            int16_t *dst = (int16_t *)(raw + rp + 54);
            if (ntasks == cap_tasks) { cap_tasks *= 2; TaskRef *nt = (TaskRef *)realloc(tasks, sizeof(TaskRef) * cap_tasks); if (!nt) { ok = 0; break; } tasks = nt; }
            tasks[ntasks].dc = &pb->dc; tasks[ntasks].r = j; tasks[ntasks].rid = pb->rid[j]; tasks[ntasks].out_dst = dst;
            ntasks++;
            rp += 54 + (size_t)pb->ns[j] * 2;
        }
        pb->dc.m = m; pb->dc.stream = streams; pb->dc.stream_len = streams_len;
        pb->dc.meta = pb->meta; pb->dc.params = pb->params;
        pb->dc.rc_lens = pb->rc_lens; pb->dc.eb_lens = pb->eb_lens; pb->dc.rc_offs = pb->rc_offs; pb->dc.eb_offs = pb->eb_offs;
        pb->dc.x0 = streams; pb->dc.x0_offs = pb->x0_offs; pb->dc.outs = pb->outs; pb->dc.lens = pb->lens;
        pb->dc.nreads = (int)n_recs; pb->dc.rid_base = 0;
        pb->sum_rc = sum_rc; pb->sum_eb = sum_eb; pb->sum_x0 = sum_x0;
    }
    int used = 0;
    if (ok) {
        used = sf_decode_tasks_batch_mt(tasks, ntasks, m, threads, thresh);
        if (used) {
            for (uint32_t bi = 0; bi < n_sig; bi++) {
                P5Block *pb = &pbs[bi]; DecBlock *db = pb->db;
                if (ontzip_crc32c_hw(0, pb->raw, pb->raw_len) != db->raw_crc || sf_xxh64(pb->raw, pb->raw_len) != db->raw_xxh) { ok = 0; break; }
                db->raw = pb->raw; pb->raw = NULL;
                db->rc = pb->sum_rc; db->eb = pb->sum_eb; db->x0 = pb->sum_x0;
            }
        }
    }
    if (!ok) {
        for (uint32_t bi = 0; bi < n_sig; bi++) { if (pbs[bi].raw) free(pbs[bi].raw); }
        used = -1;
    } else if (!used) {
        for (uint32_t bi = 0; bi < n_sig; bi++) { if (pbs[bi].raw) free(pbs[bi].raw); }
    }
    for (uint32_t bi = 0; bi < n_sig; bi++) p5block_free(&pbs[bi]);
    free(pbs); free(tasks);
    return used;
}

int sf_decode_pod5(const char *in_path, const char *out_path, int threads, SfStats *st) {
    sf_eb_table_clear();
    sf_set_adapter_lr_w(0.0);
    sf_set_adapter_group_mode(-1);
    uint8_t *buf = NULL; size_t flen = 0;
    if (read_all_file(in_path, &buf, &flen) != 0) return -1;
    if (flen < 16 || memcmp(buf, "ONTZ", 4) != 0 || buf[4] != 1 || buf[5] != 13) { free(buf); return -1; }
    if (rd_u32(buf + 12) != ontzip_crc32c_hw(0, buf, 12)) { free(buf); return -1; }
    // pass 1: parse block headers
    size_t pos = 16;
    uint32_t cap_blocks = 256, n_blocks = 0;
    DecBlock *blocks = calloc(cap_blocks, sizeof(DecBlock));
    while (pos + 4 <= (size_t)flen && memcmp(buf + pos, "OBLK", 4) == 0) {
        if (pos + 40 > (size_t)flen) return -1;
        const uint8_t *h = buf + pos;
        if (rd_u32(h + 36) != ontzip_crc32c_hw(0, h, 36)) return -1;
        if (h[4] != 13 || h[5] != 1) return -1;
        uint32_t raw_len = rd_u32(h + 12), comp_len = rd_u32(h + 16);
        if (pos + 40 + (size_t)comp_len > flen) return -1;
        const uint8_t *comp = buf + pos + 40;
        if (ontzip_crc32c_hw(0, comp, comp_len) != rd_u32(h + 24)) return -1;
        if (n_blocks == cap_blocks) { cap_blocks *= 2; DecBlock *nb = realloc(blocks, sizeof(DecBlock) * cap_blocks); if (!nb) return -1; blocks = nb; }
        DecBlock *db = &blocks[n_blocks++];
        memset(db, 0, sizeof(*db));
        db->comp = comp; db->comp_len = comp_len; db->raw_len = raw_len; db->raw_crc = rd_u32(h + 20); db->raw_xxh = rd_u64(h + 28);
        pos += 40 + (size_t)comp_len;
    }
    if (n_blocks == 0) return -1;
    Pod5DecState stt; memset(&stt, 0, sizeof(stt));
    Model m; memset(&m, 0, sizeof(m)); int have_model = 0, have_meta = 0;
    uint64_t model_stored = 0;
    double t0 = now_sec();
    FILE *of = (strcmp(out_path, "-") == 0) ? stdout : fopen(out_path, "wb"); if (!of) return -1;
    stt.out = of;
    uint64_t total_rc = 0, total_eb = 0, total_x0 = 0, total_samples = 0;
    // block 0: P5MD (ver 1 raw or ver 2 zstd wrapper)
    {
        const uint8_t *comp = blocks[0].comp; uint32_t comp_len = blocks[0].comp_len;
        if (comp_len < 32 || memcmp(comp, "P5MD", 4) != 0) return -1;
        const uint8_t *md = comp; uint32_t md_len = comp_len;
        if (comp[4] == 2) {
            if (comp_len < 16) return -1;
            uint32_t raw_len = rd_u32(comp + 8), clen = rd_u32(comp + 12);
            if (16 + (size_t)clen != comp_len) return -1;
            uint8_t *owned = malloc(raw_len ? raw_len : 1);
            if (!owned) return -1;
            size_t got = ZSTD_decompress(owned, raw_len, comp + 16, clen);
            if (ZSTD_isError(got) || got != raw_len) { free(owned); return -1; }
            if (raw_len != blocks[0].raw_len || ontzip_crc32c_hw(0, owned, raw_len) != blocks[0].raw_crc || sf_xxh64(owned, raw_len) != blocks[0].raw_xxh) { free(owned); return -1; }
            blocks[0].owned = owned;
            md = owned; md_len = raw_len;
        } else if (comp[4] == 1) {
            if (comp_len != blocks[0].raw_len || ontzip_crc32c_hw(0, comp, comp_len) != blocks[0].raw_crc || sf_xxh64(comp, comp_len) != blocks[0].raw_xxh) return -1;
        } else return -1;
        if (md_len < 32 || memcmp(md, "P5MD", 4) != 0 || md[4] != 1) return -1;
        uint64_t skel_len = rd_u64(md + 8), nb = rd_u64(md + 16);
        total_samples = rd_u64(md + 24);
        if (32 + skel_len + nb * 20 != md_len) return -1;
        stt.skel = md + 32; stt.skel_len = skel_len;
        stt.blobs = malloc(sizeof(pod5_blob_info) * nb); stt.n_blobs = nb;
        stt.fallback = calloc(nb, sizeof(uint8_t *)); stt.fallback_len = calloc(nb, sizeof(uint64_t));
        uint64_t sum_orig = 0, max_samples = 0;
        for (uint64_t i = 0; i < nb; i++) {
            const uint8_t *e = md + 32 + skel_len + i * 20;
            stt.blobs[i].orig_offset = rd_u64(e); stt.blobs[i].orig_len = rd_u32(e + 8); stt.blobs[i].samples = rd_u32(e + 12);
            stt.blobs[i].kind = e[16]; stt.blobs[i].fallback = e[17]; stt.blobs[i].reserved = (uint16_t)(e[18] | (e[19] << 8));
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
            if (comp_len < 12 || (comp[4] != 1 && comp[4] != 2 && comp[4] != 3)) return -1;
            uint32_t mlen = rd_u32(comp + 8);
            if (comp[4] == 1) {
                if (12 + (size_t)mlen != comp_len) return -1;
                if (model_load_mem(&m, comp + 12, mlen) != 0) return -1;
                model_stored = mlen;
            } else {
                size_t hdr = comp[4] == 3 ? 32 : 24;
                if (comp_len < hdr) return -1;
                int32_t lr_x = (int32_t)rd_u32(comp + 12), decay_x = (int32_t)rd_u32(comp + 16);
                uint8_t bm = comp[20];
                if (comp[21] || comp[22] || comp[23]) return -1;
                int32_t ad_lr_w_x1e9 = 0, ad_group_mode = -1;
                if (comp[4] == 3) {
                    ad_lr_w_x1e9 = (int32_t)rd_u32(comp + 24);
                    ad_group_mode = (int32_t)(int8_t)comp[28];
                    if (comp[29] || comp[30] || comp[31]) return -1;
                    if (ad_lr_w_x1e9 < 0 || ad_group_mode < -1 || ad_group_mode > 23) return -1;
                }
                if (hdr + (size_t)mlen != comp_len) return -1;
                uint8_t *mraw = NULL; size_t mraw_len = 0;
                if (model_unpack(comp + hdr, mlen, &mraw, &mraw_len) != 0) return -1;
                if (model_load_mem(&m, mraw, mraw_len) != 0) { free(mraw); return -1; }
                free(mraw);
                g_lr = (float)lr_x / 100000.0f; g_decay = (float)decay_x / 100000.0f;
                sf_set_bias_mode(bm);
                sf_set_adapter_lr_w((double)ad_lr_w_x1e9 / 1000000000.0);
                sf_set_adapter_group_mode(ad_group_mode);
                model_stored = mlen;
            }
            have_model = 1;
        } else if (comp_len >= 12 && memcmp(comp, "SFEB", 4) == 0) {
            if (comp[4] != 1 || rd_u32(comp + 8) != 144 * 8 * 2 || comp_len != 12 + 144 * 8 * 2) return -1;
            sf_eb_table_set((const uint16_t *)(comp + 12));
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
    double tp3 = now_sec();
    DecBlock *sig_blocks = malloc(sizeof(DecBlock) * n_sig);
    for (uint32_t i = 0; i < n_sig; i++) sig_blocks[i] = blocks[sig_idx[i]];
    int batch_used = decode_signal_blocks_batch(sig_blocks, n_sig, &m, threads, sf_sme_threshold());
    if (batch_used < 0) return -1;
    if (!batch_used) {
        Pod5DecCtx dc = { sig_blocks, n_sig, &m, 0, PTHREAD_MUTEX_INITIALIZER, 0 };
        int nt = threads <= 1 ? 1 : (threads > MAX_THREADS ? MAX_THREADS : threads);
        if (nt <= 1) { for (uint32_t i = 0; i < n_sig; i++) { DecBlock *db = &sig_blocks[i]; if (decode_signal_block(db->comp, db->comp_len, db->raw_len, db->raw_crc, db->raw_xxh, &m, &db->raw, &db->rc, &db->eb, &db->x0) != 0) return -1; } }
        else { pthread_t th[MAX_THREADS]; for (int t = 0; t < nt; t++) pthread_create(&th[t], NULL, pod5_dec_worker, &dc); for (int t = 0; t < nt; t++) pthread_join(th[t], NULL); if (dc.err) return -1; }
    }
    sf_eb_table_clear();
    sf_set_adapter_lr_w(0.0);
    sf_set_adapter_group_mode(-1);
    double tp4 = now_sec();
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
    if (pos + 32 > flen || memcmp(buf + pos, "OIDX", 4) != 0) return -1;
    uint64_t f_nb = rd_u64(buf + pos + 4);
    size_t flen_exp = 32 + 24 * (size_t)f_nb;
    if (pos + flen_exp != flen || f_nb != n_blocks) return -1;
    if (rd_u32(buf + pos + 12 + 24 * f_nb) != ontzip_crc32c_hw(0, buf + pos, 12 + 24 * (size_t)f_nb)) return -1;
    if (rd_u64(buf + pos + 16 + 24 * f_nb) != (uint64_t)flen) return -1;
    if (memcmp(buf + pos + 24 + 24 * f_nb, "ONTZEND1", 8) != 0) return -1;
    if (of != stdout) { if (fclose(of) != 0) return -1; } else fflush(stdout);
    for (uint32_t b = 0; b < n_blocks; b++) free(blocks[b].owned);
    double t1 = now_sec();
    if (getenv("SF_TIMING")) fprintf(stderr, "timing pass3=%.3f pass4=%.3f total=%.3f batch=%d\n", tp4 - tp3, t1 - tp4, t1 - t0, batch_used);
    if (st) {
        memset(st, 0, sizeof(*st));
        st->bytes = (uint64_t)flen; st->out_bytes = stt.file_pos; st->samples = total_samples; st->rc = total_rc; st->eb = total_eb; st->model = model_stored; st->x0 = total_x0;
        st->dec_s = t1 - t0; st->rss_mb = rss_mb(); st->ok = 1;
    }
    model_free(&m);
    free(sig_blocks); free(sig_idx); free(blocks); free(buf);
    if (stt.blobs) free(stt.blobs);
    if (stt.fallback) { for (uint64_t i = 0; i < stt.n_blobs; i++) free(stt.fallback[i]); free(stt.fallback); free(stt.fallback_len); }
    free(stt.scratch); free(stt.out_buf);
    return 0;
}

// ---------------- selftest ----------------
int sf_selftest(const char *model_path) {
    sf_eb_table_clear();
    sf_set_adapter_lr_w(0.0);
    sf_set_adapter_group_mode(-1);
    sf_set_bias_mode(0);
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
    model_free(&m);
    return ok ? 0 : -1;
}

#include "sf_block_impl.c"
