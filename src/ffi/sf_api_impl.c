// Public API implementation: ONTR (SF01) and pod5 (ONTZ + SFMD/P5SG) containers.
#include "sf_codec.h"
#include "sf_lzma.h"
#include "pod5_reader.h"
#include <zstd.h>
#include <sys/resource.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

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
    if (threads <= 1 || nr <= 1) {
        for (uint32_t j = 0; j < nr; j++) decode_read(&dc, j, rid_base + j);
    } else {
        int nt = threads > MAX_THREADS ? MAX_THREADS : threads;
        if ((uint32_t)nt > nr) nt = (int)nr;
        pthread_t th[MAX_THREADS];
        for (int t = 0; t < nt; t++) pthread_create(&th[t], NULL, dec_worker, &dc);
        for (int t = 0; t < nt; t++) pthread_join(th[t], NULL);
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

typedef struct { uint32_t read_id; uint32_t nsamples; uint64_t sample_off; uint32_t rec_idx; } SRec;
typedef struct { uint32_t n_recs; uint32_t *recs; } SBlockDesc;
typedef struct { uint8_t *comp; uint32_t comp_len, raw_len, raw_crc; uint64_t raw_xxh; uint64_t rc, eb, x0; } SBlockRes;

typedef struct {
    FILE *f;
    uint64_t total;
    uint8_t *idx;
    size_t n_idx, cap_idx;
    int err;
} SfStreamOut;

static int sso_idx_reserve(SfStreamOut *o) {
    if (o->n_idx < o->cap_idx) return 0;
    size_t nc = o->cap_idx ? o->cap_idx * 2 : 256;
    uint8_t *ni = (uint8_t *)realloc(o->idx, nc * 24);
    if (!ni) return -1;
    o->idx = ni; o->cap_idx = nc;
    return 0;
}

static int sso_emit(SfStreamOut *o, uint32_t seq, uint8_t codec, uint8_t flags, uint32_t raw_len, uint32_t raw_crc, uint64_t raw_xxh, const uint8_t *comp, uint32_t comp_len) {
    uint8_t hdr[40];
    memcpy(hdr, "OBLK", 4); hdr[4] = codec; hdr[5] = flags; wr_u16(hdr + 6, 40);
    wr_u32(hdr + 8, seq); wr_u32(hdr + 12, raw_len); wr_u32(hdr + 16, comp_len);
    uint32_t comp_crc = ontzip_crc32c_hw(0, comp, comp_len);
    wr_u32(hdr + 20, raw_crc); wr_u32(hdr + 24, comp_crc); wr_u64(hdr + 28, raw_xxh);
    wr_u32(hdr + 36, ontzip_crc32c_hw(0, hdr, 36));
    if (fwrite(hdr, 1, 40, o->f) != 40 || (comp_len && fwrite(comp, 1, comp_len, o->f) != comp_len)) { o->err = 1; return -1; }
    if (sso_idx_reserve(o) != 0) { o->err = 1; return -1; }
    uint8_t *e = o->idx + o->n_idx * 24;
    wr_u64(e, o->total); wr_u32(e + 8, comp_len); wr_u32(e + 12, raw_len); wr_u32(e + 16, raw_crc);
    e[20] = codec; e[21] = flags; wr_u16(e + 22, 0);
    o->n_idx++;
    o->total += 40 + comp_len;
    return 0;
}

static int sso_emit_raw(SfStreamOut *o, uint32_t seq, const uint8_t *raw, uint32_t raw_len, const uint8_t *comp, uint32_t comp_len) {
    uint32_t raw_crc = ontzip_crc32c_hw(0, raw, raw_len);
    uint64_t raw_xxh = sf_xxh64(raw, raw_len);
    return sso_emit(o, seq, 13, 1, raw_len, raw_crc, raw_xxh, comp, comp_len);
}

static int sso_write_footer(SfStreamOut *o) {
    size_t flen = 32 + 24 * o->n_idx;
    uint64_t total_len = o->total + flen;
    uint8_t *f = (uint8_t *)malloc(flen);
    if (!f) return -1;
    memcpy(f, "OIDX", 4); wr_u64(f + 4, o->n_idx);
    if (o->n_idx) memcpy(f + 12, o->idx, 24 * o->n_idx);
    uint32_t crc = ontzip_crc32c_hw(0, f, 12 + 24 * o->n_idx);
    wr_u32(f + 12 + 24 * o->n_idx, crc);
    wr_u64(f + 16 + 24 * o->n_idx, total_len);
    memcpy(f + 24 + 24 * o->n_idx, "ONTZEND1", 8);
    int rc = (fwrite(f, 1, flen, o->f) == flen) ? 0 : -1;
    free(f);
    if (rc == 0) o->total = total_len;
    return rc;
}

static int load_read_samples(const pod5_layout *l, const pod5_blob_info *bi, const uint64_t *read_rows, const uint64_t *read_blob_start, uint64_t r, uint8_t *out, size_t out_cap, size_t *out_len) {
    uint64_t rows = read_rows[r], b0 = read_blob_start[r];
    size_t pos = 0;
    for (uint64_t k = 0; k < rows; k++) {
        uint64_t b = b0 + k;
        if (bi[b].samples == 0 || bi[b].fallback != 0) continue;
        size_t need = (size_t)bi[b].samples * 2;
        if (pos + need > out_cap) return -1;
        char err[256] = {0};
        int64_t got = pod5_layout_blob_samples_bytes(l, b, out + pos, out_cap - pos, err, sizeof(err));
        if (got < 0) return -1;
        pos += (size_t)got;
    }
    *out_len = pos;
    return 0;
}

static int fill_rec_samples(const pod5_layout *l, const pod5_blob_info *bi, const uint64_t *read_rows, const uint64_t *read_blob_start, const uint64_t *read_nsamples, const SRec *rec, uint8_t *dst, size_t dst_cap, pthread_mutex_t *mu, uint8_t *tmp_blob, size_t tmp_cap) {
    uint64_t r = rec->read_id;
    size_t need = (size_t)rec->nsamples * 2;
    if (need > dst_cap) return -1;
    char err[256] = {0};
    if (rec->sample_off == 0 && rec->nsamples == read_nsamples[r]) {
        pthread_mutex_lock(mu);
        size_t pos = 0;
        int ok = 1;
        for (uint64_t k = 0; k < read_rows[r]; k++) {
            uint64_t b = read_blob_start[r] + k;
            if (bi[b].samples == 0 || bi[b].fallback != 0) continue;
            int64_t got = pod5_layout_blob_samples_bytes(l, b, dst + pos, need - pos, err, sizeof(err));
            if (got < 0) { ok = 0; break; }
            pos += (size_t)got;
        }
        pthread_mutex_unlock(mu);
        return (ok && pos == need) ? 0 : -1;
    }
    uint64_t rec_start = rec->sample_off, rec_end = rec->sample_off + rec->nsamples;
    uint64_t cur = 0;
    size_t out_pos = 0;
    int ok = 1;
    pthread_mutex_lock(mu);
    for (uint64_t k = 0; k < read_rows[r]; k++) {
        uint64_t b = read_blob_start[r] + k;
        if (bi[b].samples == 0 || bi[b].fallback != 0) continue;
        size_t need_b = (size_t)bi[b].samples * 2;
        if (need_b > tmp_cap) { ok = 0; break; }
        int64_t got = pod5_layout_blob_samples_bytes(l, b, tmp_blob, tmp_cap, err, sizeof(err));
        if (got < 0 || (size_t)got != need_b) { ok = 0; break; }
        uint64_t blob_start = cur, blob_end = cur + bi[b].samples;
        uint64_t ov_s = rec_start > blob_start ? rec_start : blob_start;
        uint64_t ov_e = rec_end < blob_end ? rec_end : blob_end;
        if (ov_s < ov_e) {
            size_t copy = (size_t)(ov_e - ov_s) * 2;
            memcpy(dst + out_pos, tmp_blob + (size_t)(ov_s - blob_start) * 2, copy);
            out_pos += copy;
        }
        cur = blob_end;
        if (cur >= rec_end) break;
    }
    pthread_mutex_unlock(mu);
    return (ok && out_pos == need) ? 0 : -1;
}

static int encode_block_stream(const SBlockDesc *bd, const SRec *recs, const Model *m, const ReadSigma *rs, const uint8_t *cfgs,
                               const pod5_layout *l, const pod5_blob_info *bi, const uint64_t *read_rows, const uint64_t *read_blob_start, const uint64_t *read_nsamples,
                               pthread_mutex_t *mu, uint8_t *tmp_blob, size_t tmp_blob_cap, SBlockRes *res) {
    uint32_t n_recs = bd->n_recs;
    size_t raw_len = 16;
    for (uint32_t j = 0; j < n_recs; j++) raw_len += 54 + (size_t)recs[bd->recs[j]].nsamples * 2;
    uint8_t *raw = (uint8_t *)malloc(raw_len);
    if (!raw) return -1;
    memcpy(raw, "ONTR", 4); wr_u32(raw + 4, 1); wr_u64(raw + 8, n_recs);
    size_t pos = 16;
    for (uint32_t j = 0; j < n_recs; j++) {
        const SRec *rr = &recs[bd->recs[j]];
        memset(raw + pos, 0, 54); wr_u32(raw + pos + 50, rr->nsamples);
        if (fill_rec_samples(l, bi, read_rows, read_blob_start, read_nsamples, rr, raw + pos + 54, (size_t)rr->nsamples * 2, mu, tmp_blob, tmp_blob_cap) != 0) { free(raw); return -1; }
        pos += 54 + (size_t)rr->nsamples * 2;
    }
    uint32_t raw_crc = ontzip_crc32c_hw(0, raw, raw_len);
    uint64_t raw_xxh = sf_xxh64(raw, raw_len);
    Corpus cb; memset(&cb, 0, sizeof(cb));
    cb.n_reads = n_recs;
    cb.sigs = (int16_t **)malloc(sizeof(int16_t *) * n_recs);
    cb.lens = (uint32_t *)malloc(sizeof(uint32_t) * n_recs);
    if (!cb.sigs || !cb.lens) { free(raw); free(cb.sigs); free(cb.lens); return -1; }
    size_t sp = 16;
    for (uint32_t j = 0; j < n_recs; j++) {
        const SRec *rr = &recs[bd->recs[j]];
        cb.sigs[j] = (int16_t *)(raw + sp + 54); cb.lens[j] = rr->nsamples;
        sp += 54 + (size_t)rr->nsamples * 2;
    }
    ReadOut *outs = (ReadOut *)calloc(n_recs, sizeof(ReadOut));
    if (!outs) { free(raw); free(cb.sigs); free(cb.lens); return -1; }
    for (uint32_t j = 0; j < n_recs; j++) {
        uint32_t ri = bd->recs[j];
        encode_read(&cb, m, &rs[ri], cfgs[ri], j, recs[ri].read_id, &outs[j]);
    }
    free(raw); free(cb.sigs); free(cb.lens);
    size_t sfb_len = 8 + 28 * (size_t)n_recs;
    for (uint32_t j = 0; j < n_recs; j++) sfb_len += outs[j].rc_len + outs[j].eb_len + outs[j].x0_len;
    uint8_t *sfb = (uint8_t *)malloc(sfb_len);
    if (!sfb) { for (uint32_t j = 0; j < n_recs; j++) { free(outs[j].rc); free(outs[j].eb); free(outs[j].x0); } free(outs); return -1; }
    memcpy(sfb, "SFB1", 4); wr_u32(sfb + 4, n_recs);
    size_t mp = 8;
    for (uint32_t j = 0; j < n_recs; j++) {
        const SRec *rr = &recs[bd->recs[j]]; uint32_t ri = bd->recs[j];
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
    uint8_t *hc = (uint8_t *)malloc(hbound);
    if (!hc) { free(sfb); for (uint32_t j = 0; j < n_recs; j++) { free(outs[j].rc); free(outs[j].eb); free(outs[j].x0); } free(outs); return -1; }
    size_t hc_len = ZSTD_compress(hc, hbound, sfb, hdr_len, 19);
    uint32_t comp_len;
    uint8_t *comp;
    if (ZSTD_isError(hc_len) || hc_len >= hdr_len) {
        comp_len = (uint32_t)(8 + sfb_len);
        comp = (uint8_t *)malloc(comp_len);
        if (comp) { memcpy(comp, "P5SG", 4); comp[4] = 1; comp[5] = 0; comp[6] = 0; comp[7] = 0; memcpy(comp + 8, sfb, sfb_len); }
    } else {
        comp_len = (uint32_t)(16 + hc_len + streams_len);
        comp = (uint8_t *)malloc(comp_len);
        if (comp) {
            memcpy(comp, "P5SG", 4); comp[4] = 2; comp[5] = 0; comp[6] = 0; comp[7] = 0;
            wr_u32(comp + 8, (uint32_t)hdr_len); wr_u32(comp + 12, (uint32_t)hc_len);
            memcpy(comp + 16, hc, hc_len);
            memcpy(comp + 16 + hc_len, sfb + hdr_len, streams_len);
        }
    }
    free(hc); free(sfb);
    if (!comp) { for (uint32_t j = 0; j < n_recs; j++) { free(outs[j].rc); free(outs[j].eb); free(outs[j].x0); } free(outs); return -1; }
    res->comp = comp; res->comp_len = comp_len; res->raw_len = (uint32_t)raw_len; res->raw_crc = raw_crc; res->raw_xxh = raw_xxh;
    res->rc = 0; res->eb = 0; res->x0 = 0;
    for (uint32_t j = 0; j < n_recs; j++) {
        res->rc += outs[j].rc_len; res->eb += outs[j].eb_len; res->x0 += outs[j].x0_len;
        free(outs[j].rc); free(outs[j].eb); free(outs[j].x0);
    }
    free(outs);
    return 0;
}

static void eb_train_rec(const int16_t *s, uint32_t n, ReadSigma rsv, uint8_t cfg, uint64_t c0[144][8], uint64_t c1[144][8]) {
    uint32_t cstart = 0;
    while (cstart < n) {
        uint32_t cn = (n - cstart < CHUNK) ? (n - cstart) : CHUNK;
        int16_t x0 = s[cstart];
        Pred p = pred_init(x0, rsv.sq, rsv.mean, rsv.stdq, cfg);
        for (uint32_t i = 1; i < cn; i++) {
            int32_t x = s[cstart + i];
            int32_t ri = x - pred_round(&p);
            int32_t ri_sym = p.ar1 ? ri - ((p.prev_ri * p.ar1) >> 8) : ri;
            int e; uint32_t sym = sym_of(ri_sym, &e);
            if (e > 0 && e <= 8) {
                int32_t a = ri_sym < 0 ? -ri_sym : ri_sym;
                uint32_t ev = (uint32_t)(a - S2_BASE[sym]);
                for (int b = e - 1; b >= 0; b--) { if ((ev >> b) & 1) c1[sym][b]++; else c0[sym][b]++; }
            }
            pred_update(&p, x, ri);
        }
        cstart += cn;
    }
}

static uint64_t stream_chunk_end(const uint64_t *read_nsamples, uint64_t n_reads, uint64_t r0, size_t budget, size_t *out_bytes) {
    uint64_t r1 = r0;
    size_t bytes = 0;
    while (r1 < n_reads) {
        size_t rb = (size_t)read_nsamples[r1] * 2;
        if (r1 > r0 && bytes + rb > budget) break;
        bytes += rb; r1++;
    }
    *out_bytes = bytes;
    return r1;
}

static int stream_load_chunk(const pod5_layout *l, const pod5_blob_info *bi, const uint64_t *read_rows, const uint64_t *read_blob_start, const uint64_t *read_nsamples, uint64_t r0, uint64_t r1, uint8_t *buf, size_t buf_cap, size_t *out_bytes) {
    size_t off = 0;
    for (uint64_t r = r0; r < r1; r++) {
        size_t need = (size_t)read_nsamples[r] * 2;
        if (off + need > buf_cap) return -1;
        size_t got = 0;
        if (load_read_samples(l, bi, read_rows, read_blob_start, r, buf + off, buf_cap - off, &got) != 0) return -1;
        if (got != need) return -1;
        off += got;
    }
    *out_bytes = off;
    return 0;
}

static int stream_select_cfgs(const pod5_layout *l, const pod5_blob_info *bi, const uint64_t *read_rows, const uint64_t *read_blob_start, const uint64_t *read_nsamples, uint64_t n_reads,
                              const SRec *recs, uint32_t n_recs, const uint32_t *rec_first, const uint32_t *rec_count,
                              const ReadSigma *rs, uint8_t *cfgs, int threads, uint8_t *buf, size_t buf_cap) {
    sf_tables_init();
    int nt = threads <= 1 ? 1 : (threads > MAX_THREADS ? MAX_THREADS : threads);
    if ((uint32_t)nt > n_recs) nt = (int)n_recs;
    if (nt < 1) nt = 1;
    size_t ncell = (size_t)NCTX * NSYM;
    uint32_t *counts = (uint32_t *)calloc(ncell, sizeof(uint32_t));
    uint16_t *freq = (uint16_t *)calloc(ncell, sizeof(uint16_t));
    uint16_t *log2t = (uint16_t *)calloc(8193, sizeof(uint16_t));
    uint32_t *tcounts = (uint32_t *)malloc((size_t)nt * ncell * sizeof(uint32_t));
    uint8_t *zcfgs = (uint8_t *)calloc(n_recs ? n_recs : 1, 1);
    int16_t **csigs = (int16_t **)malloc(sizeof(int16_t *) * (n_recs ? n_recs : 1));
    uint32_t *clens = (uint32_t *)malloc(sizeof(uint32_t) * (n_recs ? n_recs : 1));
    int err = 0;
    if (!counts || !freq || !log2t || !tcounts || !zcfgs || !csigs || !clens) err = 1;
    if (!err) {
        for (int f = 2; f <= 8192; f++) log2t[f] = log2_fix(f);
        for (int pass = 0; pass < 3 && !err; pass++) {
            if (pass > 0) memset(counts, 0, ncell * sizeof(uint32_t));
            uint64_t r0 = 0;
            while (r0 < n_reads && !err) {
                size_t bytes = 0;
                uint64_t r1 = stream_chunk_end(read_nsamples, n_reads, r0, buf_cap, &bytes);
                if (stream_load_chunk(l, bi, read_rows, read_blob_start, read_nsamples, r0, r1, buf, buf_cap, &bytes) != 0) { err = 1; break; }
                uint32_t i0 = rec_first[r0], i1 = rec_first[r1], nchunk = i1 - i0;
                size_t roff = 0;
                for (uint64_t r = r0; r < r1; r++) {
                    for (uint32_t k = 0; k < rec_count[r]; k++) {
                        uint32_t i = rec_first[r] + k;
                        csigs[i - i0] = (int16_t *)(buf + roff + recs[i].sample_off * 2);
                        clens[i - i0] = recs[i].nsamples;
                    }
                    roff += (size_t)read_nsamples[r] * 2;
                }
                Corpus cc; memset(&cc, 0, sizeof(cc)); cc.n_reads = nchunk; cc.sigs = csigs; cc.lens = clens;
                int use_nt = nt; if ((uint32_t)use_nt > nchunk) use_nt = (int)nchunk; if (use_nt < 1) use_nt = 1;
                ColJob jobs[MAX_THREADS]; pthread_t th[MAX_THREADS];
                for (int t = 0; t < use_nt; t++) {
                    jobs[t].c = &cc; jobs[t].rs = (ReadSigma *)(rs + i0);
                    jobs[t].cfgs = pass == 0 ? (zcfgs + i0) : (cfgs + i0);
                    jobs[t].counts = tcounts + (size_t)t * ncell;
                    jobs[t].r0 = (uint64_t)nchunk * t / use_nt; jobs[t].r1 = (uint64_t)nchunk * (t + 1) / use_nt;
                    memset(jobs[t].counts, 0, ncell * sizeof(uint32_t));
                    if (use_nt > 1) pthread_create(&th[t], NULL, col_worker, &jobs[t]); else col_worker(&jobs[t]);
                }
                if (use_nt > 1) for (int t = 0; t < use_nt; t++) pthread_join(th[t], NULL);
                for (int t = 0; t < use_nt; t++) {
                    const uint32_t *tc = tcounts + (size_t)t * ncell;
                    for (size_t k = 0; k < ncell; k++) counts[k] += tc[k];
                }
                r0 = r1;
            }
            if (err) break;
            normalize(counts, NCTX, NSYM, freq);
            if (pass == 2) break;
            r0 = 0;
            while (r0 < n_reads && !err) {
                size_t bytes = 0;
                uint64_t r1 = stream_chunk_end(read_nsamples, n_reads, r0, buf_cap, &bytes);
                if (stream_load_chunk(l, bi, read_rows, read_blob_start, read_nsamples, r0, r1, buf, buf_cap, &bytes) != 0) { err = 1; break; }
                uint32_t i0 = rec_first[r0], i1 = rec_first[r1], nchunk = i1 - i0;
                size_t roff = 0;
                for (uint64_t r = r0; r < r1; r++) {
                    for (uint32_t k = 0; k < rec_count[r]; k++) {
                        uint32_t i = rec_first[r] + k;
                        csigs[i - i0] = (int16_t *)(buf + roff + recs[i].sample_off * 2);
                        clens[i - i0] = recs[i].nsamples;
                    }
                    roff += (size_t)read_nsamples[r] * 2;
                }
                Corpus cc; memset(&cc, 0, sizeof(cc)); cc.n_reads = nchunk; cc.sigs = csigs; cc.lens = clens;
                int use_nt = nt; if ((uint32_t)use_nt > nchunk) use_nt = (int)nchunk; if (use_nt < 1) use_nt = 1;
                SelJob sj[MAX_THREADS]; pthread_t th2[MAX_THREADS];
                for (int t = 0; t < use_nt; t++) {
                    sj[t].c = &cc; sj[t].rs = (ReadSigma *)(rs + i0); sj[t].cfgs = cfgs + i0;
                    sj[t].freq = freq; sj[t].log2t = log2t;
                    sj[t].r0 = (uint64_t)nchunk * t / use_nt; sj[t].r1 = (uint64_t)nchunk * (t + 1) / use_nt;
                    if (use_nt > 1) pthread_create(&th2[t], NULL, sel_worker, &sj[t]); else sel_worker(&sj[t]);
                }
                if (use_nt > 1) for (int t = 0; t < use_nt; t++) pthread_join(th2[t], NULL);
                r0 = r1;
            }
        }
    }
    free(counts); free(freq); free(log2t); free(tcounts); free(zcfgs); free(csigs); free(clens);
    return err ? -1 : 0;
}

typedef struct {
    const SBlockDesc *blocks; uint32_t n_blocks;
    const SRec *recs; const Model *m; const ReadSigma *rs; const uint8_t *cfgs;
    const pod5_layout *l; const pod5_blob_info *bi;
    const uint64_t *read_rows, *read_blob_start, *read_nsamples;
    SBlockRes *results; uint8_t *done;
    pthread_mutex_t *load_mu; uint8_t *tmp_blob; size_t tmp_blob_cap;
    uint32_t *next_block, *next_write; uint32_t window;
    int err;
    pthread_mutex_t *mu; pthread_cond_t *cv;
} SEncCtx;

static void *senc_worker(void *arg) {
    SEncCtx *ec = (SEncCtx *)arg;
    for (;;) {
        pthread_mutex_lock(ec->mu);
        while (!ec->err && *ec->next_block < ec->n_blocks && *ec->next_block >= *ec->next_write + ec->window) pthread_cond_wait(ec->cv, ec->mu);
        if (ec->err || *ec->next_block >= ec->n_blocks) { pthread_mutex_unlock(ec->mu); break; }
        uint32_t b = (*ec->next_block)++;
        pthread_mutex_unlock(ec->mu);
        int r = encode_block_stream(&ec->blocks[b], ec->recs, ec->m, ec->rs, ec->cfgs, ec->l, ec->bi, ec->read_rows, ec->read_blob_start, ec->read_nsamples, ec->load_mu, ec->tmp_blob, ec->tmp_blob_cap, &ec->results[b]);
        pthread_mutex_lock(ec->mu);
        if (r != 0) ec->err = 1; else ec->done[b] = 1;
        pthread_cond_broadcast(ec->cv);
        pthread_mutex_unlock(ec->mu);
        if (r != 0) break;
    }
    return NULL;
}

int sf_encode_pod5(const char *in_path, const char *model_path, const char *out_path, int threads, double lr, double decay, uint32_t block_size_arg, SfStats *st) {
    g_lr = (float)lr; g_decay = (float)decay;
    sf_eb_table_clear();
    Model m;
    if (model_load(&m, model_path) != 0) return -1;
    char err[256] = {0};
    pod5_layout *l = pod5_layout_open_path(in_path, err, sizeof(err));
    if (!l) { fprintf(stderr, "pod5 open: %s\n", err); model_free(&m); return -1; }
    uint64_t n_blobs = pod5_layout_num_blobs(l);
    uint64_t total_samples = pod5_layout_total_samples(l);
    uint64_t skeleton_len = pod5_layout_skeleton_len(l);
    pod5_blob_info *bi = (pod5_blob_info *)malloc(sizeof(pod5_blob_info) * n_blobs);
    if (!bi) { pod5_layout_close(l); model_free(&m); return -1; }
    for (uint64_t i = 0; i < n_blobs; i++) if (pod5_layout_blob_info(l, i, &bi[i], err, sizeof(err)) != 0) { free(bi); pod5_layout_close(l); model_free(&m); return -1; }
    pod5_reader *rd = pod5_open(in_path, err, sizeof(err));
    if (!rd) { fprintf(stderr, "pod5 reader open: %s\n", err); free(bi); pod5_layout_close(l); model_free(&m); return -1; }
    uint64_t n_reads = pod5_num_reads(rd);
    uint64_t *read_rows = (uint64_t *)malloc(sizeof(uint64_t) * (n_reads ? n_reads : 1));
    uint64_t row_sum = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        pod5_read_meta rm;
        if (pod5_read_meta_at(rd, r, &rm, err, sizeof(err)) != 0) { pod5_close(rd); free(read_rows); free(bi); pod5_layout_close(l); model_free(&m); return -1; }
        read_rows[r] = rm.signal_rows; row_sum += rm.signal_rows;
    }
    if (row_sum != n_blobs) { fprintf(stderr, "row sum mismatch %llu != %llu\n", (unsigned long long)row_sum, (unsigned long long)n_blobs); pod5_close(rd); free(read_rows); free(bi); pod5_layout_close(l); model_free(&m); return -1; }
    pod5_close(rd);
    uint64_t *read_blob_start = (uint64_t *)malloc(sizeof(uint64_t) * (n_reads ? n_reads : 1));
    uint64_t *read_nsamples = (uint64_t *)calloc(n_reads ? n_reads : 1, sizeof(uint64_t));
    if (!read_blob_start || !read_nsamples) { free(read_blob_start); free(read_nsamples); free(read_rows); free(bi); pod5_layout_close(l); model_free(&m); return -1; }
    uint64_t blob_cursor = 0, max_read_samples = 0, max_blob_samples = 0;
    for (uint64_t i = 0; i < n_blobs; i++) if ((uint64_t)bi[i].samples > max_blob_samples) max_blob_samples = bi[i].samples;
    for (uint64_t r = 0; r < n_reads; r++) {
        uint64_t rows = read_rows[r];
        read_blob_start[r] = blob_cursor;
        uint64_t ns = 0;
        for (uint64_t k = 0; k < rows; k++) { uint64_t b = blob_cursor + k; if (bi[b].samples > 0 && bi[b].fallback == 0) ns += bi[b].samples; }
        read_nsamples[r] = ns;
        if (ns > max_read_samples) max_read_samples = ns;
        blob_cursor += rows;
    }
    uint64_t n_recs = 0;
    for (uint64_t r = 0; r < n_reads; r++) { uint64_t ns = read_nsamples[r]; n_recs += ns == 0 ? 1 : (ns + 32999999) / 33000000; }
    SRec *recs = (SRec *)malloc(sizeof(SRec) * (n_recs ? n_recs : 1));
    uint32_t *rec_first = (uint32_t *)malloc(sizeof(uint32_t) * (n_reads + 1));
    uint32_t *rec_count = (uint32_t *)malloc(sizeof(uint32_t) * (n_reads ? n_reads : 1));
    if (!recs || !rec_first || !rec_count) { free(recs); free(rec_first); free(rec_count); free(read_blob_start); free(read_nsamples); free(read_rows); free(bi); pod5_layout_close(l); model_free(&m); return -1; }
    uint64_t rc_i = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        rec_first[r] = (uint32_t)rc_i;
        uint64_t ns = read_nsamples[r], off = 0;
        if (ns == 0) { recs[rc_i].read_id = (uint32_t)r; recs[rc_i].nsamples = 0; recs[rc_i].sample_off = 0; recs[rc_i].rec_idx = (uint32_t)rc_i; rc_i++; }
        else {
            while (off < ns) {
                uint64_t chunk = ns - off; if (chunk > 33000000) chunk = 33000000;
                recs[rc_i].read_id = (uint32_t)r; recs[rc_i].nsamples = (uint32_t)chunk; recs[rc_i].sample_off = off; recs[rc_i].rec_idx = (uint32_t)rc_i;
                rc_i++; off += chunk;
            }
        }
        rec_count[r] = (uint32_t)(rc_i - rec_first[r]);
    }
    rec_first[n_reads] = (uint32_t)rc_i;
    n_recs = rc_i;
    size_t buf_cap = 64 * 1024 * 1024;
    if (max_read_samples * 2 > buf_cap) buf_cap = (size_t)max_read_samples * 2;
    if (buf_cap == 0) buf_cap = 1;
    uint8_t *buf = (uint8_t *)malloc(buf_cap);
    ReadSigma *rs = (ReadSigma *)malloc(sizeof(ReadSigma) * (n_recs ? n_recs : 1));
    uint8_t *cfgs = (uint8_t *)calloc(n_recs ? n_recs : 1, 1);
    if (!buf || !rs || !cfgs) { free(buf); free(rs); free(cfgs); free(recs); free(rec_first); free(rec_count); free(read_blob_start); free(read_nsamples); free(read_rows); free(bi); pod5_layout_close(l); model_free(&m); return -1; }
    int fail = 0;
    for (uint64_t r = 0; r < n_reads && !fail; r++) {
        size_t need = (size_t)read_nsamples[r] * 2;
        if (need > buf_cap) { fail = 1; break; }
        size_t got = 0;
        if (load_read_samples(l, bi, read_rows, read_blob_start, r, buf, buf_cap, &got) != 0 || got != need) { fail = 1; break; }
        for (uint32_t k = 0; k < rec_count[r]; k++) {
            uint32_t i = rec_first[r] + k;
            rs[i] = read_sigma((int16_t *)(buf + recs[i].sample_off * 2), recs[i].nsamples);
        }
    }
    if (!fail && stream_select_cfgs(l, bi, read_rows, read_blob_start, read_nsamples, n_reads, recs, (uint32_t)n_recs, rec_first, rec_count, rs, cfgs, threads, buf, buf_cap) != 0) fail = 1;
    uint16_t ebtab[144 * 8];
    if (!fail) {
        sf_tables_init();
        uint64_t c0[144][8], c1[144][8];
        memset(c0, 0, sizeof(c0)); memset(c1, 0, sizeof(c1));
        uint64_t r0 = 0;
        while (r0 < n_reads && !fail) {
            size_t bytes = 0;
            uint64_t r1 = stream_chunk_end(read_nsamples, n_reads, r0, buf_cap, &bytes);
            if (stream_load_chunk(l, bi, read_rows, read_blob_start, read_nsamples, r0, r1, buf, buf_cap, &bytes) != 0) { fail = 1; break; }
            size_t roff = 0;
            for (uint64_t r = r0; r < r1; r++) {
                for (uint32_t k = 0; k < rec_count[r]; k++) {
                    uint32_t i = rec_first[r] + k;
                    eb_train_rec((int16_t *)(buf + roff + recs[i].sample_off * 2), recs[i].nsamples, rs[i], cfgs[i], c0, c1);
                }
                roff += (size_t)read_nsamples[r] * 2;
            }
            r0 = r1;
        }
        for (int sym = 0; sym < 144; sym++) for (int b = 0; b < 8; b++) {
            double p0 = (c0[sym][b] + 0.5) / (double)(c0[sym][b] + c1[sym][b] + 1.0);
            int v = (int)(p0 * 4096.0 + 0.5);
            if (v < 1) v = 1; if (v > 4095) v = 4095;
            ebtab[sym * 8 + b] = (uint16_t)v;
        }
    }
    uint32_t n_blocks = 0;
    SBlockDesc *blocks = NULL;
    SBlockRes *results = NULL;
    uint8_t *done = NULL;
    uint8_t *md = NULL, *mpack = NULL;
    uint8_t *tmp_blob = NULL;
    size_t tmp_blob_cap = (size_t)max_blob_samples * 2; if (tmp_blob_cap == 0) tmp_blob_cap = 1;
    SfStreamOut o; memset(&o, 0, sizeof(o));
    uint64_t model_stored = 0;
    double t0 = 0, t1 = 0;
    if (fail) goto fail_enc;
    {
        sf_eb_table_set(ebtab);
        uint64_t md_len = 32 + skeleton_len + n_blobs * 20;
        md = (uint8_t *)malloc(md_len);
        if (!md) { fail = 1; goto fail_enc; }
        memcpy(md, "P5MD", 4); md[4] = 1; md[5] = 0; wr_u16(md + 6, 0);
        wr_u64(md + 8, skeleton_len); wr_u64(md + 16, n_blobs); wr_u64(md + 24, total_samples);
        if (pod5_layout_skeleton(l, md + 32, skeleton_len, err, sizeof(err)) != 0) { fprintf(stderr, "skeleton: %s\n", err); fail = 1; goto fail_enc; }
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
        o.f = (strcmp(out_path, "-") == 0) ? stdout : fopen(out_path, "wb");
        if (!o.f) { fail = 1; goto fail_enc; }
        uint8_t fh[16]; memcpy(fh, "ONTZ", 4); fh[4] = 1; fh[5] = 13; wr_u16(fh + 6, 1); wr_u32(fh + 8, (uint32_t)eff_bs); wr_u32(fh + 12, ontzip_crc32c_hw(0, fh, 12));
        if (fwrite(fh, 1, 16, o.f) != 16) { fail = 1; goto fail_enc; }
        o.total = 16;
        uint32_t seq = 0;
        t0 = now_sec();
        {
            size_t mdb = ZSTD_compressBound(md_len);
            uint8_t *mdc = (uint8_t *)malloc(mdb);
            if (!mdc) { fail = 1; goto fail_enc; }
            size_t mdc_len = ZSTD_compress(mdc, mdb, md, md_len, 19);
            if (ZSTD_isError(mdc_len) || mdc_len >= md_len) {
                if (sso_emit_raw(&o, seq++, md, (uint32_t)md_len, md, (uint32_t)md_len) != 0) { free(mdc); fail = 1; goto fail_enc; }
            } else {
                size_t plen = 16 + mdc_len;
                uint8_t *pl = (uint8_t *)malloc(plen);
                if (!pl) { free(mdc); fail = 1; goto fail_enc; }
                memcpy(pl, "P5MD", 4); pl[4] = 2; pl[5] = 0; wr_u16(pl + 6, 0);
                wr_u32(pl + 8, (uint32_t)md_len); wr_u32(pl + 12, (uint32_t)mdc_len);
                memcpy(pl + 16, mdc, mdc_len);
                int er = sso_emit_raw(&o, seq++, md, (uint32_t)md_len, pl, (uint32_t)plen);
                free(pl);
                if (er != 0) { free(mdc); fail = 1; goto fail_enc; }
            }
            free(mdc);
        }
        for (uint64_t i = 0; i < n_blobs; i++) {
            if (bi[i].fallback == 0) continue;
            uint64_t orig_len = bi[i].orig_len;
            uint8_t *fb = (uint8_t *)malloc(orig_len ? orig_len : 1);
            if (!fb) { fail = 1; goto fail_enc; }
            int64_t got = pod5_layout_blob_bytes(l, i, fb, orig_len, err, sizeof(err));
            if (got != (int64_t)orig_len) { fprintf(stderr, "fallback blob: %s\n", err); free(fb); fail = 1; goto fail_enc; }
            uint64_t off = 0;
            while (off < orig_len) {
                uint64_t chunk = orig_len - off; if (chunk > 2097152) chunk = 2097152;
                size_t plen = 24 + chunk;
                uint8_t *pl = (uint8_t *)malloc(plen);
                if (!pl) { free(fb); fail = 1; goto fail_enc; }
                memcpy(pl, "P5FB", 4); pl[4] = 1; pl[5] = 0; wr_u16(pl + 6, 0);
                wr_u32(pl + 8, (uint32_t)i); wr_u32(pl + 12, (uint32_t)orig_len); wr_u32(pl + 16, (uint32_t)off); wr_u32(pl + 20, (uint32_t)chunk);
                memcpy(pl + 24, fb + off, chunk);
                int er = sso_emit_raw(&o, seq++, pl, (uint32_t)plen, pl, (uint32_t)plen);
                free(pl);
                if (er != 0) { free(fb); fail = 1; goto fail_enc; }
                off += chunk;
            }
            free(fb);
        }
        {
            size_t mplen = 0;
            if (model_pack(m.raw, m.raw_len, &mpack, &mplen) != 0) { fail = 1; goto fail_enc; }
            model_stored = mplen;
            size_t plen = 32 + mplen;
            uint8_t *pl = (uint8_t *)malloc(plen);
            if (!pl) { fail = 1; goto fail_enc; }
            memcpy(pl, "SFMD", 4); pl[4] = 3; pl[5] = 0; wr_u16(pl + 6, 0); wr_u32(pl + 8, (uint32_t)mplen);
            int32_t lr_x = (int32_t)llround(lr * 100000.0);
            int32_t decay_x = (int32_t)llround(decay * 100000.0);
            wr_u32(pl + 12, (uint32_t)lr_x); wr_u32(pl + 16, (uint32_t)decay_x);
            pl[20] = (uint8_t)g_bias_mode; pl[21] = 0; pl[22] = 0; pl[23] = 0;
            int32_t ad_lr_w_x1e9 = (int32_t)llround((double)g_ad_lr_w * 1000000000.0);
            wr_u32(pl + 24, (uint32_t)ad_lr_w_x1e9);
            pl[28] = (uint8_t)(int8_t)g_ad_group_mode; pl[29] = 0; pl[30] = 0; pl[31] = 0;
            memcpy(pl + 32, mpack, mplen);
            int er = sso_emit_raw(&o, seq++, pl, (uint32_t)plen, pl, (uint32_t)plen);
            free(pl);
            if (er != 0) { fail = 1; goto fail_enc; }
        }
        {
            size_t plen = 12 + sizeof(ebtab);
            uint8_t *pl = (uint8_t *)malloc(plen);
            if (!pl) { fail = 1; goto fail_enc; }
            memcpy(pl, "SFEB", 4); pl[4] = 1; pl[5] = 0; wr_u16(pl + 6, 0); wr_u32(pl + 8, (uint32_t)sizeof(ebtab));
            memcpy(pl + 12, ebtab, sizeof(ebtab));
            int er = sso_emit_raw(&o, seq++, pl, (uint32_t)plen, pl, (uint32_t)plen);
            free(pl);
            if (er != 0) { fail = 1; goto fail_enc; }
        }
        blocks = (SBlockDesc *)calloc(n_recs + 1, sizeof(SBlockDesc));
        uint32_t *cur_recs = (uint32_t *)malloc(sizeof(uint32_t) * (n_recs + 1));
        if (!blocks || !cur_recs) { free(cur_recs); fail = 1; goto fail_enc; }
        uint32_t nb = 0;
        uint64_t cur_len = 16;
        for (uint64_t i = 0; i < n_recs; i++) {
            uint64_t rec_len = 54 + (uint64_t)recs[i].nsamples * 2;
            if (nb > 0 && cur_len + rec_len > eff_bs) {
                blocks[n_blocks].n_recs = nb; blocks[n_blocks].recs = (uint32_t *)malloc(sizeof(uint32_t) * nb); memcpy(blocks[n_blocks].recs, cur_recs, sizeof(uint32_t) * nb); n_blocks++;
                nb = 0; cur_len = 16;
            }
            cur_recs[nb++] = (uint32_t)i; cur_len += rec_len;
            if (cur_len >= block_size) {
                blocks[n_blocks].n_recs = nb; blocks[n_blocks].recs = (uint32_t *)malloc(sizeof(uint32_t) * nb); memcpy(blocks[n_blocks].recs, cur_recs, sizeof(uint32_t) * nb); n_blocks++;
                nb = 0; cur_len = 16;
            }
        }
        if (nb > 0) { blocks[n_blocks].n_recs = nb; blocks[n_blocks].recs = (uint32_t *)malloc(sizeof(uint32_t) * nb); memcpy(blocks[n_blocks].recs, cur_recs, sizeof(uint32_t) * nb); n_blocks++; }
        free(cur_recs);
        results = (SBlockRes *)calloc(n_blocks, sizeof(SBlockRes));
        done = (uint8_t *)calloc(n_blocks, 1);
        tmp_blob = (uint8_t *)malloc(tmp_blob_cap);
        if (!results || !done || !tmp_blob) { fail = 1; goto fail_enc; }
        int nt = threads <= 1 ? 1 : (threads > MAX_THREADS ? MAX_THREADS : threads);
        pthread_mutex_t load_mu = PTHREAD_MUTEX_INITIALIZER;
        pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
        pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
        uint32_t next_block = 0, next_write = 0;
        uint32_t window = (uint32_t)(nt * 2); if (window < 2) window = 2;
        SEncCtx ec; memset(&ec, 0, sizeof(ec));
        ec.blocks = blocks; ec.n_blocks = n_blocks; ec.recs = recs; ec.m = &m; ec.rs = rs; ec.cfgs = cfgs;
        ec.l = l; ec.bi = bi; ec.read_rows = read_rows; ec.read_blob_start = read_blob_start; ec.read_nsamples = read_nsamples;
        ec.results = results; ec.done = done; ec.load_mu = &load_mu; ec.tmp_blob = tmp_blob; ec.tmp_blob_cap = tmp_blob_cap;
        ec.next_block = &next_block; ec.next_write = &next_write; ec.window = window; ec.err = 0; ec.mu = &mu; ec.cv = &cv;
        uint64_t total_rc = 0, total_eb = 0, total_x0 = 0;
        if (nt == 1) {
            for (uint32_t b = 0; b < n_blocks && !fail; b++) {
                if (encode_block_stream(&blocks[b], recs, &m, rs, cfgs, l, bi, read_rows, read_blob_start, read_nsamples, &load_mu, tmp_blob, tmp_blob_cap, &results[b]) != 0) { fail = 1; break; }
                if (sso_emit(&o, seq++, 13, 1, results[b].raw_len, results[b].raw_crc, results[b].raw_xxh, results[b].comp, results[b].comp_len) != 0) { fail = 1; break; }
                total_rc += results[b].rc; total_eb += results[b].eb; total_x0 += results[b].x0;
                free(results[b].comp); results[b].comp = NULL;
            }
        } else {
            pthread_t th[MAX_THREADS];
            for (int t = 0; t < nt; t++) pthread_create(&th[t], NULL, senc_worker, &ec);
            for (uint32_t b = 0; b < n_blocks && !fail; b++) {
                pthread_mutex_lock(&mu);
                while (!done[b] && !ec.err) pthread_cond_wait(&cv, &mu);
                int failed = ec.err;
                pthread_mutex_unlock(&mu);
                if (failed) { fail = 1; break; }
                if (sso_emit(&o, seq++, 13, 1, results[b].raw_len, results[b].raw_crc, results[b].raw_xxh, results[b].comp, results[b].comp_len) != 0) { fail = 1; break; }
                total_rc += results[b].rc; total_eb += results[b].eb; total_x0 += results[b].x0;
                free(results[b].comp); results[b].comp = NULL;
                pthread_mutex_lock(&mu); next_write = b + 1; pthread_cond_broadcast(&cv); pthread_mutex_unlock(&mu);
            }
            if (fail) { pthread_mutex_lock(&mu); ec.err = 1; pthread_cond_broadcast(&cv); pthread_mutex_unlock(&mu); }
            for (int t = 0; t < nt; t++) pthread_join(th[t], NULL);
        }
        if (!fail && sso_write_footer(&o) != 0) fail = 1;
        if (!fail && o.f != stdout && fflush(o.f) != 0) fail = 1;
        t1 = now_sec();
        if (!fail && o.f != stdout && fclose(o.f) != 0) fail = 1;
        if (o.f == stdout) fflush(stdout);
        o.f = NULL;
        sf_eb_table_clear();
        if (st && !fail) {
            memset(st, 0, sizeof(*st));
            st->bytes = o.total; st->samples = total_samples; st->rc = total_rc; st->eb = total_eb;
            st->model = model_stored; st->x0 = total_x0;
            st->enc_s = t1 - t0; st->rss_mb = rss_mb(); st->ok = 1;
        }
        goto enc_done;
    }
fail_enc:
    sf_eb_table_clear();
enc_done:
    if (o.f && o.f != stdout) fclose(o.f);
    free(o.idx);
    free(tmp_blob);
    free(done);
    if (results) { for (uint32_t b = 0; b < n_blocks; b++) free(results[b].comp); }
    free(results);
    if (blocks) { for (uint32_t b = 0; b < n_blocks; b++) free(blocks[b].recs); free(blocks); }
    free(md); free(mpack);
    free(cfgs); free(rs); free(buf);
    free(rec_count); free(rec_first); free(recs);
    free(read_nsamples); free(read_blob_start); free(read_rows);
    free(bi);
    pod5_layout_close(l);
    model_free(&m);
    return fail ? -1 : 0;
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
    uint64_t offset;
    uint32_t comp_len, raw_len, raw_crc;
    uint64_t raw_xxh;
    uint8_t codec, flags;
    int kind;
} SfBlkDesc;

typedef struct { int fd; const uint8_t *mem; size_t len; } SfInput;

static int sf_in_read(const SfInput *in, uint64_t off, void *dst, size_t len) {
    if (off > in->len || len > in->len - off) return -1;
    if (in->fd >= 0) {
        uint8_t *d = (uint8_t *)dst; size_t done = 0;
        while (done < len) {
            ssize_t got = pread(in->fd, d + done, len - done, (off_t)(off + done));
            if (got <= 0) return -1;
            done += (size_t)got;
        }
    } else if (len) {
        memcpy(dst, in->mem + off, len);
    }
    return 0;
}

typedef struct {
    const SfInput *in;
    const SfBlkDesc *descs;
    const uint32_t *sig_idx;
    uint32_t n_sig;
    const Model *m;
    uint8_t **raws;
    uint64_t *rcs, *ebs, *x0s;
    uint8_t *done;
    int err;
    uint32_t next_fetch, next_write, window;
    pthread_mutex_t mu;
    pthread_cond_t cv;
} StreamDecCtx;

static void *sf_stream_dec_worker(void *arg) {
    StreamDecCtx *dc = (StreamDecCtx *)arg;
    for (;;) {
        pthread_mutex_lock(&dc->mu);
        while (!dc->err && dc->next_fetch < dc->n_sig && dc->next_fetch >= dc->next_write + dc->window) pthread_cond_wait(&dc->cv, &dc->mu);
        if (dc->err || dc->next_fetch >= dc->n_sig) { pthread_mutex_unlock(&dc->mu); break; }
        uint32_t b = dc->next_fetch++;
        pthread_mutex_unlock(&dc->mu);
        const SfBlkDesc *d = &dc->descs[dc->sig_idx[b]];
        uint8_t *comp = (uint8_t *)malloc(d->comp_len ? d->comp_len : 1);
        if (!comp || sf_in_read(dc->in, d->offset + 40, comp, d->comp_len) != 0) {
            free(comp);
            pthread_mutex_lock(&dc->mu); dc->err = 1; pthread_cond_broadcast(&dc->cv); pthread_mutex_unlock(&dc->mu);
            break;
        }
        uint8_t *raw = NULL; uint64_t rc = 0, eb = 0, x0 = 0;
        int r = decode_signal_block(comp, d->comp_len, d->raw_len, d->raw_crc, d->raw_xxh, dc->m, &raw, &rc, &eb, &x0);
        free(comp);
        if (r != 0) {
            free(raw);
            pthread_mutex_lock(&dc->mu); dc->err = 1; pthread_cond_broadcast(&dc->cv); pthread_mutex_unlock(&dc->mu);
            break;
        }
        pthread_mutex_lock(&dc->mu);
        dc->raws[b] = raw; dc->rcs[b] = rc; dc->ebs[b] = eb; dc->x0s[b] = x0; dc->done[b] = 1;
        pthread_cond_broadcast(&dc->cv);
        pthread_mutex_unlock(&dc->mu);
    }
    return NULL;
}

int sf_decode_pod5(const char *in_path, const char *out_path, int threads, SfStats *st) {
    sf_eb_table_clear();
    sf_set_adapter_lr_w(0.0);
    sf_set_adapter_group_mode(-1);
    SfInput inf; memset(&inf, 0, sizeof(inf)); inf.fd = -1;
    uint8_t *stdin_buf = NULL;
    if (strcmp(in_path, "-") == 0) {
        size_t l = 0;
        if (read_all_file("-", &stdin_buf, &l) != 0) return -1;
        inf.mem = stdin_buf; inf.len = l;
    } else {
        inf.fd = open(in_path, O_RDONLY);
        if (inf.fd < 0) return -1;
        struct stat sb;
        if (fstat(inf.fd, &sb) != 0) { close(inf.fd); return -1; }
        inf.len = (size_t)sb.st_size;
    }
    uint8_t fh[16];
    if (inf.len < 16 || sf_in_read(&inf, 0, fh, 16) != 0) goto fail;
    if (memcmp(fh, "ONTZ", 4) != 0 || fh[4] != 1 || fh[5] != 13) goto fail;
    if (rd_u32(fh + 12) != ontzip_crc32c_hw(0, fh, 12)) goto fail;
    uint32_t cap_blocks = 256, n_blocks = 0;
    SfBlkDesc *descs = (SfBlkDesc *)calloc(cap_blocks, sizeof(SfBlkDesc));
    uint8_t *crcbuf = (uint8_t *)malloc(1 << 20);
    if (!descs || !crcbuf) goto fail;
    uint64_t pos = 16;
    for (;;) {
        uint8_t magic[4];
        if (pos + 4 > inf.len || sf_in_read(&inf, pos, magic, 4) != 0) goto fail;
        if (memcmp(magic, "OBLK", 4) != 0) break;
        uint8_t h[40];
        if (pos + 40 > inf.len || sf_in_read(&inf, pos, h, 40) != 0) goto fail;
        if (rd_u32(h + 36) != ontzip_crc32c_hw(0, h, 36)) goto fail;
        if (h[4] != 13 || h[5] != 1) goto fail;
        uint32_t raw_len = rd_u32(h + 12), comp_len = rd_u32(h + 16);
        if (pos + 40 + (size_t)comp_len > inf.len) goto fail;
        uint32_t crc = 0; size_t off = 0;
        while (off < comp_len) {
            size_t ch = comp_len - off; if (ch > (1 << 20)) ch = 1 << 20;
            if (sf_in_read(&inf, pos + 40 + off, crcbuf, ch) != 0) goto fail;
            crc = ontzip_crc32c_hw(crc, crcbuf, ch);
            off += ch;
        }
        if (crc != rd_u32(h + 24)) goto fail;
        if (n_blocks == cap_blocks) {
            cap_blocks *= 2;
            SfBlkDesc *nd = (SfBlkDesc *)realloc(descs, sizeof(SfBlkDesc) * cap_blocks);
            if (!nd) goto fail;
            descs = nd;
        }
        SfBlkDesc *d = &descs[n_blocks];
        memset(d, 0, sizeof(*d));
        d->offset = pos; d->comp_len = comp_len; d->raw_len = raw_len;
        d->raw_crc = rd_u32(h + 20); d->raw_xxh = rd_u64(h + 28); d->codec = h[4]; d->flags = h[5];
        uint8_t pm[12]; memset(pm, 0, sizeof(pm));
        size_t pl = comp_len < 12 ? comp_len : 12;
        if (pl && sf_in_read(&inf, pos + 40, pm, pl) != 0) goto fail;
        if (pl >= 4 && memcmp(pm, "P5MD", 4) == 0) d->kind = 1;
        else if (pl >= 4 && memcmp(pm, "SFMD", 4) == 0) d->kind = 2;
        else if (pl >= 4 && memcmp(pm, "SFEB", 4) == 0) d->kind = 3;
        else if (pl >= 4 && memcmp(pm, "P5FB", 4) == 0) d->kind = 4;
        else if (pl >= 4 && memcmp(pm, "P5SG", 4) == 0) d->kind = 5;
        else d->kind = 0;
        n_blocks++;
        pos += 40 + (size_t)comp_len;
    }
    if (n_blocks == 0) goto fail;
    {
        uint8_t f4[4];
        if (pos + 32 > inf.len || sf_in_read(&inf, pos, f4, 4) != 0 || memcmp(f4, "OIDX", 4) != 0) goto fail;
        uint8_t fb[8];
        if (sf_in_read(&inf, pos + 4, fb, 8) != 0) goto fail;
        uint64_t f_nb = rd_u64(fb);
        size_t flen_exp = 32 + 24 * (size_t)f_nb;
        if (pos + flen_exp != inf.len || f_nb != n_blocks) goto fail;
        uint8_t *foot = (uint8_t *)malloc(flen_exp);
        if (!foot || sf_in_read(&inf, pos, foot, flen_exp) != 0) { free(foot); goto fail; }
        if (rd_u32(foot + 12 + 24 * (size_t)f_nb) != ontzip_crc32c_hw(0, foot, 12 + 24 * (size_t)f_nb)) { free(foot); goto fail; }
        if (rd_u64(foot + 16 + 24 * (size_t)f_nb) != (uint64_t)inf.len) { free(foot); goto fail; }
        if (memcmp(foot + 24 + 24 * (size_t)f_nb, "ONTZEND1", 8) != 0) { free(foot); goto fail; }
        for (uint32_t b = 0; b < n_blocks; b++) {
            const uint8_t *e = foot + 12 + 24 * (size_t)b;
            if (rd_u64(e) != descs[b].offset || rd_u32(e + 8) != descs[b].comp_len || rd_u32(e + 12) != descs[b].raw_len ||
                rd_u32(e + 16) != descs[b].raw_crc || e[20] != 13 || e[21] != 1) { free(foot); goto fail; }
        }
        free(foot);
    }
    double t0 = now_sec();
    Pod5DecState stt; memset(&stt, 0, sizeof(stt));
    Model m; memset(&m, 0, sizeof(m)); int have_model = 0, have_meta = 0;
    uint64_t model_stored = 0, total_samples = 0;
    uint8_t *p5md_owned = NULL;
    uint32_t *sig_idx = (uint32_t *)malloc(sizeof(uint32_t) * n_blocks);
    uint32_t n_sig = 0;
    if (!sig_idx) goto fail;
    {
        if (descs[0].kind != 1) goto fail;
        const SfBlkDesc *d = &descs[0];
        uint8_t *comp = (uint8_t *)malloc(d->comp_len ? d->comp_len : 1);
        if (!comp || sf_in_read(&inf, d->offset + 40, comp, d->comp_len) != 0) { free(comp); goto fail; }
        if (d->comp_len < 32 || memcmp(comp, "P5MD", 4) != 0) { free(comp); goto fail; }
        const uint8_t *md = comp; uint32_t md_len = d->comp_len;
        if (comp[4] == 2) {
            if (d->comp_len < 16) { free(comp); goto fail; }
            uint32_t raw_len = rd_u32(comp + 8), clen = rd_u32(comp + 12);
            if (16 + (size_t)clen != d->comp_len) { free(comp); goto fail; }
            uint8_t *owned = (uint8_t *)malloc(raw_len ? raw_len : 1);
            if (!owned) { free(comp); goto fail; }
            size_t got = ZSTD_decompress(owned, raw_len, comp + 16, clen);
            free(comp);
            if (ZSTD_isError(got) || got != raw_len || raw_len != d->raw_len ||
                ontzip_crc32c_hw(0, owned, raw_len) != d->raw_crc || sf_xxh64(owned, raw_len) != d->raw_xxh) { free(owned); goto fail; }
            p5md_owned = owned; md = owned; md_len = raw_len;
        } else if (comp[4] == 1) {
            if (d->comp_len != d->raw_len || ontzip_crc32c_hw(0, comp, d->comp_len) != d->raw_crc || sf_xxh64(comp, d->comp_len) != d->raw_xxh) { free(comp); goto fail; }
            p5md_owned = comp; md = comp; md_len = d->comp_len;
        } else { free(comp); goto fail; }
        if (md_len < 32 || memcmp(md, "P5MD", 4) != 0 || md[4] != 1) goto fail;
        uint64_t skel_len = rd_u64(md + 8), nb = rd_u64(md + 16);
        total_samples = rd_u64(md + 24);
        if (32 + skel_len + nb * 20 != md_len) goto fail;
        stt.skel = md + 32; stt.skel_len = skel_len;
        stt.blobs = (pod5_blob_info *)malloc(sizeof(pod5_blob_info) * nb); stt.n_blobs = nb;
        stt.fallback = (uint8_t **)calloc(nb, sizeof(uint8_t *)); stt.fallback_len = (uint64_t *)calloc(nb, sizeof(uint64_t));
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
        stt.scratch = (uint8_t *)malloc(stt.scratch_cap);
        stt.out_cap = (size_t)vbz_compress_bound(max_samples); if (stt.out_cap == 0) stt.out_cap = 1;
        stt.out_buf = (uint8_t *)malloc(stt.out_cap);
        have_meta = 1;
    }
    for (uint32_t b = 1; b < n_blocks; b++) {
        const SfBlkDesc *d = &descs[b];
        if (d->kind == 5) { sig_idx[n_sig++] = b; continue; }
        if (d->kind == 0) goto fail;
        uint8_t *comp = (uint8_t *)malloc(d->comp_len ? d->comp_len : 1);
        if (!comp || sf_in_read(&inf, d->offset + 40, comp, d->comp_len) != 0) { free(comp); goto fail; }
        uint32_t comp_len = d->comp_len;
        if (d->kind == 2) {
            if (comp_len < 12 || (comp[4] != 1 && comp[4] != 2 && comp[4] != 3)) { free(comp); goto fail; }
            uint32_t mlen = rd_u32(comp + 8);
            if (comp[4] == 1) {
                if (12 + (size_t)mlen != comp_len) { free(comp); goto fail; }
                if (model_load_mem(&m, comp + 12, mlen) != 0) { free(comp); goto fail; }
                model_stored = mlen;
            } else {
                size_t hdr = comp[4] == 3 ? 32 : 24;
                if (comp_len < hdr) { free(comp); goto fail; }
                int32_t lr_x = (int32_t)rd_u32(comp + 12), decay_x = (int32_t)rd_u32(comp + 16);
                uint8_t bm = comp[20];
                if (comp[21] || comp[22] || comp[23]) { free(comp); goto fail; }
                int32_t ad_lr_w_x1e9 = 0, ad_group_mode = -1;
                if (comp[4] == 3) {
                    ad_lr_w_x1e9 = (int32_t)rd_u32(comp + 24);
                    ad_group_mode = (int32_t)(int8_t)comp[28];
                    if (comp[29] || comp[30] || comp[31]) { free(comp); goto fail; }
                    if (ad_lr_w_x1e9 < 0 || ad_group_mode < -1 || ad_group_mode > 23) { free(comp); goto fail; }
                }
                if (hdr + (size_t)mlen != comp_len) { free(comp); goto fail; }
                uint8_t *mraw = NULL; size_t mraw_len = 0;
                if (model_unpack(comp + hdr, mlen, &mraw, &mraw_len) != 0) { free(comp); goto fail; }
                if (model_load_mem(&m, mraw, mraw_len) != 0) { free(mraw); free(comp); goto fail; }
                free(mraw);
                g_lr = (float)lr_x / 100000.0f; g_decay = (float)decay_x / 100000.0f;
                sf_set_bias_mode(bm);
                sf_set_adapter_lr_w((double)ad_lr_w_x1e9 / 1000000000.0);
                sf_set_adapter_group_mode(ad_group_mode);
                model_stored = mlen;
            }
            free(comp);
            have_model = 1;
        } else if (d->kind == 3) {
            if (comp_len < 12 || comp[4] != 1 || rd_u32(comp + 8) != 144 * 8 * 2 || comp_len != 12 + 144 * 8 * 2) { free(comp); goto fail; }
            sf_eb_table_set((const uint16_t *)(comp + 12));
            free(comp);
        } else if (d->kind == 4) {
            if (comp_len < 24 || comp[4] != 1) { free(comp); goto fail; }
            uint32_t row = rd_u32(comp + 8), total_len = rd_u32(comp + 12), chunk_off = rd_u32(comp + 16), chunk_len = rd_u32(comp + 20);
            if (row >= stt.n_blobs || stt.blobs[row].fallback == 0 || total_len != stt.blobs[row].orig_len) { free(comp); goto fail; }
            if (chunk_off != stt.fallback_len[row]) { free(comp); goto fail; }
            if (24 + (size_t)chunk_len != comp_len) { free(comp); goto fail; }
            uint8_t *nb = (uint8_t *)realloc(stt.fallback[row], chunk_off + chunk_len);
            if (!nb) { free(comp); goto fail; }
            stt.fallback[row] = nb;
            memcpy(stt.fallback[row] + chunk_off, comp + 24, chunk_len);
            stt.fallback_len[row] = chunk_off + chunk_len;
            free(comp);
        } else { free(comp); goto fail; }
    }
    if (!have_meta || !have_model) goto fail;
    {
        FILE *of = (strcmp(out_path, "-") == 0) ? stdout : fopen(out_path, "wb");
        if (!of) goto fail;
        stt.out = of;
        int nt = threads <= 1 ? 1 : (threads > MAX_THREADS ? MAX_THREADS : threads);
        uint32_t window = (uint32_t)(nt * 2); if (window < 2) window = 2;
        uint64_t total_rc = 0, total_eb = 0, total_x0 = 0;
        int err = 0;
        if (nt == 1) {
            for (uint32_t b = 0; b < n_sig && !err; b++) {
                const SfBlkDesc *d = &descs[sig_idx[b]];
                uint8_t *comp = (uint8_t *)malloc(d->comp_len ? d->comp_len : 1);
                if (!comp || sf_in_read(&inf, d->offset + 40, comp, d->comp_len) != 0) { free(comp); err = 1; break; }
                uint8_t *raw = NULL; uint64_t rc = 0, eb = 0, x0 = 0;
                int r = decode_signal_block(comp, d->comp_len, d->raw_len, d->raw_crc, d->raw_xxh, &m, &raw, &rc, &eb, &x0);
                free(comp);
                if (r != 0) { free(raw); err = 1; break; }
                if (process_ontr_block(&stt, raw, d->raw_len) != 0) { free(raw); err = 1; break; }
                total_rc += rc; total_eb += eb; total_x0 += x0;
                free(raw);
            }
        } else {
            StreamDecCtx dc; memset(&dc, 0, sizeof(dc));
            dc.in = &inf; dc.descs = descs; dc.sig_idx = sig_idx; dc.n_sig = n_sig; dc.m = &m; dc.window = window;
            size_t na = n_sig ? n_sig : 1;
            dc.raws = (uint8_t **)calloc(na, sizeof(uint8_t *));
            dc.rcs = (uint64_t *)calloc(na, sizeof(uint64_t));
            dc.ebs = (uint64_t *)calloc(na, sizeof(uint64_t));
            dc.x0s = (uint64_t *)calloc(na, sizeof(uint64_t));
            dc.done = (uint8_t *)calloc(na, 1);
            pthread_mutex_init(&dc.mu, NULL);
            pthread_cond_init(&dc.cv, NULL);
            if (!dc.raws || !dc.rcs || !dc.ebs || !dc.x0s || !dc.done) { err = 1; }
            pthread_t th[MAX_THREADS];
            if (!err) { for (int t = 0; t < nt; t++) pthread_create(&th[t], NULL, sf_stream_dec_worker, &dc); }
            for (uint32_t b = 0; b < n_sig && !err; b++) {
                pthread_mutex_lock(&dc.mu);
                while (!dc.done[b] && !dc.err) pthread_cond_wait(&dc.cv, &dc.mu);
                int failed = dc.err;
                pthread_mutex_unlock(&dc.mu);
                if (failed) { err = 1; break; }
                const SfBlkDesc *d = &descs[sig_idx[b]];
                uint8_t *raw = dc.raws[b];
                if (process_ontr_block(&stt, raw, d->raw_len) != 0) err = 1;
                if (!err) { total_rc += dc.rcs[b]; total_eb += dc.ebs[b]; total_x0 += dc.x0s[b]; }
                free(raw); dc.raws[b] = NULL;
                pthread_mutex_lock(&dc.mu); dc.next_write = b + 1; pthread_cond_broadcast(&dc.cv); pthread_mutex_unlock(&dc.mu);
            }
            if (err) { pthread_mutex_lock(&dc.mu); dc.err = 1; pthread_cond_broadcast(&dc.cv); pthread_mutex_unlock(&dc.mu); }
            if (!err || dc.next_fetch > 0) { for (int t = 0; t < nt; t++) pthread_join(th[t], NULL); }
            for (uint32_t b = 0; b < n_sig; b++) if (dc.raws[b]) free(dc.raws[b]);
            free(dc.raws); free(dc.rcs); free(dc.ebs); free(dc.x0s); free(dc.done);
            pthread_mutex_destroy(&dc.mu); pthread_cond_destroy(&dc.cv);
        }
        if (!err) {
            if (flush_fallback_blobs(&stt) != 0) err = 1;
            if (!err && stt.blob_idx != stt.n_blobs) err = 1;
            if (!err && stt.skeleton_pos > stt.skel_len) err = 1;
            if (!err) {
                uint64_t rem = stt.skel_len - stt.skeleton_pos;
                if (rem > 0) {
                    if (fwrite(stt.skel + stt.skeleton_pos, 1, rem, stt.out) != rem) err = 1;
                    stt.skeleton_pos += rem; stt.file_pos += rem;
                }
                if (!err && stt.file_pos != stt.expected_out_len) err = 1;
            }
        }
        if (of != stdout) { if (fclose(of) != 0) err = 1; } else fflush(stdout);
        double t1 = now_sec();
        if (st) {
            memset(st, 0, sizeof(*st));
            st->bytes = (uint64_t)inf.len; st->out_bytes = stt.file_pos; st->samples = total_samples;
            st->rc = total_rc; st->eb = total_eb; st->model = model_stored; st->x0 = total_x0;
            st->dec_s = t1 - t0; st->rss_mb = rss_mb(); st->ok = !err;
        }
        if (err) { /* fall through to cleanup */ }
        sf_eb_table_clear();
        sf_set_adapter_lr_w(0.0);
        sf_set_adapter_group_mode(-1);
        model_free(&m);
        free(p5md_owned); free(sig_idx); free(descs); free(crcbuf);
        if (stt.blobs) free(stt.blobs);
        if (stt.fallback) { for (uint64_t i = 0; i < stt.n_blobs; i++) free(stt.fallback[i]); free(stt.fallback); free(stt.fallback_len); }
        free(stt.scratch); free(stt.out_buf);
        if (inf.fd >= 0) close(inf.fd); else free(stdin_buf);
        return err ? -1 : 0;
    }
fail:
    if (inf.fd >= 0) close(inf.fd); else free(stdin_buf);
    return -1;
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
